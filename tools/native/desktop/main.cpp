#include "window.h"
#include "../runtime_hooks.h"
#include "../map_preview.h"
#include <chrono>

namespace {
desktop::Window* display;
bool failed = false;
bool verbose = false;

struct Desktop : NativeRuntimeBinding {
  static uint64_t timeUs() {
    using namespace std::chrono;
    return duration_cast<microseconds>(steady_clock::now().time_since_epoch()).count();
  }
  static uint64_t clockNowMs() { return timeUs()/1000; }
  static uint32_t millis() { return clockNowMs(); }
  static uint32_t metricsTime() { return timeUs(); }
  static void pollRenderer() {
    if (!frames.take(activeFrame)) return;
    const auto result = display->present(activeFrame.state, activeFrame.request);
    failed = !result.complete || result.id != activeFrame.request.id;
    if (!failed) shell::acknowledgeCallControls(state(), activeFrame.request, shell::FrameResult::complete);
    if (!failed && !activeFrame.request.statusOnly && activeFrame.request.terminal == shell::PowerAction::none)
      state().displayed = shell::displayedMessages(activeFrame.state);
    if (failed) std::cerr << "Presentation failed for frame " << result.id << '\n';
    if (verbose)
      std::cout << shell::pageName(activeFrame.state) << " selection=" << activeFrame.state.selection
                << " contacts=" << activeFrame.state.contactBook.count << " frame=" << result.id
                << " complete=" << result.complete
                << " voice=" << activeFrame.state.voiceAvailable
                << " wifi=" << radio::label(activeFrame.state.preferences.wifi)
                << " bluetooth=" << radio::label(activeFrame.state.preferences.bluetooth)
                << " battery=" << activeFrame.state.battery.percent << std::endl;
  }
};

void tick() {
  runtime::tick<Desktop>();
  Desktop::pollRenderer();
  trace.clear();
}

void key(char value) {
  for (bool down : {true,false}) {
    inputDispatcher.pushKey(Desktop::clockNowMs(), uint8_t(value), value, down, Desktop::metricsTime(),
                            Desktop::state().phone.controlsEpoch());
    tick();
  }
}

struct Input {
  bool pressed = false;
  int x = 0, y = 0;
  void pointer(bool down) {
    pressed = down;
    inputDispatcher.pushTouch(Desktop::clockNowMs(), x, y, down, Desktop::metricsTime(),
                              Desktop::state().phone.displayedEpoch());
    tick();
  }
  bool process(const SDL_Event& event) {
    switch (event.type) {
      case SDL_QUIT: return false;
      case SDL_WINDOWEVENT:
        switch (event.window.event) {
          case SDL_WINDOWEVENT_CLOSE: return false;
          case SDL_WINDOWEVENT_FOCUS_LOST:
            if (pressed) {
              // A synthetic release must not launch a Home row.
              state.homePress.pending = false;
              pointer(false);
            }
            break;
          case SDL_WINDOWEVENT_SIZE_CHANGED:
          case SDL_WINDOWEVENT_EXPOSED:
            renderScreen(true);
            Desktop::pollRenderer();
            break;
        }
        break;
      case SDL_KEYDOWN:
        if (event.key.repeat) break;
        switch (event.key.keysym.sym) {
          case SDLK_F12: return false;
          case SDLK_RETURN: case SDLK_KP_ENTER:
            key(state.notebook.typing() && state.notebook.field == notes::Field::body &&
                (event.key.keysym.mod & KMOD_SHIFT) ? '\r' : '\n');
            break;
          case SDLK_ESCAPE:
            key(state.map.typing || state.map.screen == maps::Screen::editor ||
                        state.notebook.typing() || state.page == shell::Page::composeMessage
                    ? '\x1b' : '\b');
            break;
          case SDLK_BACKSPACE: key('\b'); break;
          case SDLK_LEFT: if (state.notebook.typing()) key(notes::left); break;
          case SDLK_RIGHT: if (state.notebook.typing()) key(notes::right); break;
          case SDLK_UP:
          case SDLK_DOWN:
            if (!state.notebook.typing() && !state.compose.focused && !state.map.typing &&
                state.map.screen != maps::Screen::editor)
              key(event.key.keysym.sym == SDLK_UP ? 'w' : 's');
            break;
        }
        break;
      case SDL_TEXTINPUT:
        for (const char* p = event.text.text; *p; ++p)
          if (*p >= 32 && *p <= 126) key(*p);
        break;
      case SDL_MOUSEBUTTONDOWN:
        if (!pressed && event.button.button == SDL_BUTTON_LEFT) {
          x = event.button.x;
          y = event.button.y;
          if (display->map(x,y)) pointer(true);
        }
        break;
      case SDL_MOUSEBUTTONUP:
        if (pressed && event.button.button == SDL_BUTTON_LEFT) pointer(false);
        break;
    }
    return !failed;
  }
};

int run(char** paths, int lw, int lh) {
  hoststorage::PrivateFiles blobs(paths[0]), files(paths[1]);
  if (files.ready() != records::Status::ok || !hoststorage::bindBlobFiles(&blobs)) {
    std::cerr << "Private storage unavailable\n";
    return 1;
  }
  records::MessageStore messages(files);
  records::Tombstones tombstones(files);
  records::LittleFsSmsRecords adapter(messages, &tombstones);
  store = &messages;
  recordsAdapter = &adapter;
  desktop::Window window(480,640,lw,lh);
  if (!window.ready()) {
    std::cerr << SDL_GetError() << '\n';
    hoststorage::bindBlobFiles(nullptr);
    return 1;
  }
  display = &window;
  std::cerr << "Jstn OS desktop preview. Modem, voice, Wi-Fi, Bluetooth, battery and system power unavailable. F12 exits.\n";
  preview::MapPort mapPreview;
  maps::port() = &mapPreview;
  runtime::start<Desktop>();
  Desktop::pollRenderer();
  SDL_StartTextInput();
  Input input;
  SDL_Event event;
  while (!failed) {
    if (SDL_WaitEventTimeout(&event, 10) && !input.process(event)) break;
    tick();
  }
  SDL_StopTextInput();
  hoststorage::bindBlobFiles(nullptr);
  return failed ? 1 : 0;
}

int extent(const char* s) {
  char* end;
  long value = std::strtol(s, &end, 10);
  return !*end && value > 0 && value <= 4096 ? int(value) : 0;
}
}

int main(int argc, char** argv) {
  if (argc != 3 && argc != 5) {
    std::cerr << "Usage: atlas_desktop PRIVATE_BLOBS PRIVATE_RECORDS [WIDTH HEIGHT]\n";
    return 2;
  }
  int lw = argc == 5 ? extent(argv[3]) : 240;
  int lh = argc == 5 ? extent(argv[4]) : 320;
  if (!shell::Viewport::fit(lw,lh,240,320).width || !shell::Viewport::fit(lw,lh,240,320).height)
    return 2;
  verbose = std::getenv("ATLAS_PREVIEW_TRACE") != nullptr;
  SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
  if (SDL_Init(SDL_INIT_VIDEO)) {
    std::cerr << SDL_GetError() << '\n';
    return 1;
  }
  int status = run(argv+1,lw,lh);
  SDL_Quit();
  return status;
}
