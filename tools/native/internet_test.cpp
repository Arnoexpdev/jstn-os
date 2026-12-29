#include "online/http.h"
#include "platform/chat_account.h"
#include "online/wifi_service.h"
#include "apps/telephony.h"
#include "framebuffer.h"
#include "headless/fixture_storage.h"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace {
using namespace online;
namespace account = internet_board::account;
struct Files final : records::Files {
  using Status = records::Status;
  std::map<std::string,std::vector<uint8_t>> content;
  std::string name;
  size_t cursor = 0;
  bool fail = false;
  Status open(const char* file, bool writing, int& fd) override {
    name = file;
    cursor = 0;
    fd = 1;
    if (writing) content[file].clear();
    return content.count(file) ? Status::ok : Status::missing;
  }
  Status read(int, uint8_t* data, size_t n, size_t& got) override {
    auto& f = content[name];
    got = std::min(n, f.size() - cursor);
    if (got) std::memcpy(data, f.data()+cursor, got);
    cursor += got;
    return Status::ok;
  }
  Status write(int, const uint8_t* data, size_t n) override {
    auto& v = content[name];
    v.insert(v.end(), data, data+n);
    return Status::ok;
  }
  Status close(int, bool) override { return Status::ok; }
  void discard(const char* path) override { content.erase(path); }
  Status publish(const char* staged, const char* dest) override {
    if (fail) return Status::full;
    content[dest] = content[staged];
    discard(staged);
    return Status::ok;
  }
};
struct Fake final : Port {
  Route last = Route::offline;
  Provider sentTo = Provider::openai;
  char scratch[257]{};
  Reply reply;
  unsigned requests = 0, cancelled = 0, prior = 0;
  uint32_t month = 202612;
  bool ready = false, active = false;
  void start(Model& m) override { account::load(m, account::preferred(), scratch); }
  bool selectProvider(Model& m, Provider p) override {
    assert(!active);
    return account::select(m,p,scratch);
  }
  bool pump(Model&,Action,uint32_t,bool) override { return false; }
  const char* submit(Provider provider, Route route, const Thread& t, const char* prompt) override {
    assert(!active && *prompt);
    sentTo = provider;
    active = true;
    prior = t.count;
    last = route;
    ++requests;
    return nullptr;
  }
  void cancel() override { ++cancelled; }
  const Reply* result() override { return ready ? &reply : nullptr; }
  void release() override { active = ready = false; reply = {}; }
  bool idle() const override { return !active; }
  bool saveUsage(Provider p, const Usage& u) override { return account::saveUsage(p, u); }
  uint32_t period() const override { return month; }
};

void render(const shell::State& s, const char* id, const char* dir) {
  raster::Framebuffer fb(240,320,240,320);
  shell::FrameRequest frame;
  frame.full = true;
  frame.id = 1;
  const shell::Capabilities mode{240,320,"e-paper",true,true};
  assert(fb.render(s,frame,mode).complete);
  if (dir) {
    std::ofstream f(std::string(dir)+"/"+id+".pbm", std::ios::binary);
    f << "P4\n240 320\n";
    f.write(reinterpret_cast<const char*>(fb.pixels().data()), fb.pixels().size());
    assert(f.good());
  }
}
void session(const char* dir) {
  shell::State s;
  Files files;
  Fake fake;
  Service service(files, fake);
  auto& m = s.internet;
  std::strcpy(s.status.time, "12:30");
  s.status.battery = 85;
  s.status.signal = 4;
  s.status.cellular = shell::LinkState::connected;
  s.status.wifi = shell::LinkState::off;
  s.status.bluetooth = shell::LinkState::off;
  service.start(m);
  auto tick = [&]() { service.poll(m, 5, false, false); };
  assert(shell::homeCount(s)==8);
  assert(shell::key(s,'w') && s.selection==shell::extrasApp && s.homeFirst==2);
  assert(shell::key(s,'w') && s.selection==shell::chatApp);
  render(s,"home",dir);
  assert(shell::key(s,'\n') && m.screen==Screen::chat);
  tick();
  m.configured = true;
  render(s,"empty",dir);
  std::strcpy(m.draft,"Why is the sky blue?");
  assert(shell::key(s,'\n'));
  tick();
  assert(!fake.requests && m.notice && *m.draft && !m.count);
  s.status.wifi = shell::LinkState::connected;
  m.cellular = m.registered = m.dataOn = m.wifiConnected = m.wifiOn = true;
  assert(shell::key(s,'\n'));
  tick();
  assert(fake.last == Route::wifi && fake.prior==0 && m.busy);
  assert(!shell::key(s,'\n'));
  auto complete = [&]() {
    fake.reply.accounted = true;
    fake.reply.tokens.input = 120;
    fake.reply.tokens.output = 42;
    std::strcpy(fake.reply.answer,"Air molecules scatter short blue wavelengths more than long red ones. "
                "That scattered blue light reaches your eyes from all directions.");
    fake.ready = true;
    tick();
    assert(!m.busy);
  };
  complete();
  assert(m.count == 1 && !*m.draft && m.pages && m.usage.month.input == 120);
  render(s,"reply",dir);
  m.wifiConnected = false;
  s.status.wifi = shell::LinkState::disconnected;
  std::strcpy(m.draft,"And at sunset?");
  assert(shell::tap(s,200,292));
  tick();
  assert(fake.last == Route::mobile && fake.prior == 1);
  service.poll(m,6,false,true);
  tick();
  assert(fake.cancelled==1 && fake.requests==2);
  complete();
  assert(m.count==1 && *m.draft && m.usage.all.requests==2);
  assert(shell::key(s,'\n'));
  tick();
  fake.reply.error = "Rate limit";
  fake.ready = true;
  tick();
  assert(*m.draft && m.notice && fake.requests == 3 && m.count == 1);
  for (unsigned i=2; i<=5; ++i) {
    assert(shell::tap(s,180,45) && shell::tap(s,40,87));
    tick();
    std::snprintf(m.draft,sizeof m.draft,"Question %u",i);
    assert(shell::key(s,'\n'));
    tick();
    assert(!fake.prior);
    complete();
  }
  assert(shell::key(s,'\b') && m.count==5 && m.screen == Screen::recent);
  render(s,"history",dir);
  assert(shell::tap(s,16,276));
  tick();
  assert(m.screen==Screen::chat && m.pages);
  std::strcpy(m.draft,"Continue");
  assert(shell::key(s,'\n'));
  tick();
  assert(fake.prior==1);
  complete();
  assert(!std::strcmp(m.recent[0].title,"Why is the sky blue?"));
  fresh(m); tick();
  m.wifiOn = false;
  std::strcpy(m.draft,"Sixth");
  assert(shell::key(s,'\n'));
  tick();
  fake.ready = true; fake.reply.error = "Offline";
  tick();
  assert(m.count==5 && !std::strcmp(m.recent[4].title,"Question 2"));
  assert(shell::key(s,'\n')); tick(); complete();
  assert(m.count==5 && !std::strcmp(m.recent[4].title,"Question 3"));
  Service restored(files,fake);
  Model copy;
  restored.start(copy);
  fresh(copy);
  restored.poll(copy,1,false,false);
  assert(copy.count==5 && !std::strcmp(copy.recent[0].title,"Sixth"));
  assert(copy.usage.all.requests==8 && copy.usage.all.output==336);
  copy.go(Screen::recent);
  assert(activate(copy,1,true) && copy.screen==Screen::confirm);
  assert(activate(copy,0) && copy.count==5);
  assert(activate(copy,1,true) && activate(copy,1));
  restored.poll(copy,2,false,false);
  assert(copy.count==4 && copy.usage.month.requests==8);
  fake.month=202701;
  restored.poll(copy,3,false,false);
  assert(!copy.usage.month.requests && copy.usage.all.requests==8);
  History test(files);
  assert(test.list(copy) && copy.count==4);
  assert(test.open(copy,0));
  for (unsigned i=0;i<6;++i) {
    std::strcpy(copy.draft,"One more");
    assert(test.append(copy,std::string(1300,'x').c_str()));
    assert(copy.pages>copy.page+1);
    assert(key(copy,'\n') && copy.reading && key(copy,'s') && copy.pending==Action::next);
    copy.pending=Action::none;
    assert(key(copy,'\n') && !copy.reading);
  }
  assert(test.thread().count==turns);
  std::strcpy(copy.draft,"AI");
  assert(test.append(copy,"YOU"));
  assert(copy.heading[0] && !copy.heading[1] && copy.heading[2] && !copy.heading[3]);
  const auto original=files.content;
  files.fail=true;
  std::strcpy(copy.draft,"Failed");
  assert(!test.append(copy,"Answer") && files.content==original);
  assert(test.list(copy) && !test.remove(copy,0) && files.content==original);
  files.content.begin()->second.resize(17);
  assert(!test.list(copy) && copy.historyError);
}
void geminiOnly() {
  Files files;
  Fake fake;
  Service service(files,fake);
  Model m;
  service.start(m);
  assert(!m.configured && m.provider==Provider::openai && !fixture::blobCount());
  m.go(Screen::ai);
  assert(choices(m)==3 && key(m,'\n') && key(m,'s') && key(m,'\n'));
  service.poll(m,1,false,false);
  assert(m.screen==Screen::ai && m.provider==Provider::gemini && !m.configured);
  assert(account::importKey(m.provider,("ATLAS-GEM1 AQ."+std::string(37,'g')).c_str()));
  assert(!account::readKey(Provider::openai,fake.scratch));
  Model reboot;
  Service restarted(files,fake);
  restarted.start(reboot);
  assert(reboot.provider==Provider::gemini && reboot.configured);
  fresh(reboot);
  reboot.wifiOn=reboot.wifiConnected=true;
  restarted.poll(reboot,2,false,false);
  std::strcpy(reboot.draft,"Gemini only");
  assert(key(reboot,'\n'));
  restarted.poll(reboot,3,false,false);
  assert(fake.sentTo==Provider::gemini && !fake.prior && fake.requests==1);
  std::strcpy(fake.reply.answer,"OK");
  fake.ready=true;
  restarted.poll(reboot,4,false,false);
  assert(files.content.count("gem1_0") && !files.content.count("chat1_0"));
  assert(account::clearKey(Provider::gemini));
  assert(account::select(reboot,Provider::openai,fake.scratch) && !reboot.configured);
}
void providerSwitching(const char* dir) {
  const auto openai = Provider::openai, google = Provider::gemini;
  const auto legacy = "sk-" + std::string(30,'a');
  const auto gemini = "AQ." + std::string(37,'b');
  assert(storage::write("ai_key1",legacy.c_str(),legacy.size()+1));
  assert(!account::importKey(google,("ATLAS-KEY1 " + legacy).c_str()));
  assert(!account::importKey(google,("ATLAS-GEM1 " + legacy).c_str()));
  assert(!account::importKey(openai,("ATLAS-KEY1 " + gemini).c_str()));
  shell::State s;
  auto& m = s.internet;
  std::strcpy(s.status.time, "12:30");
  s.status.battery = 85;
  s.status.signal = 4;
  s.status.cellular = shell::LinkState::connected;
  s.status.wifi = shell::LinkState::connected;
  s.status.bluetooth = shell::LinkState::off;
  Files files;
  Fake fake;
  Service service(files, fake);
  service.start(m);
  assert(m.provider==openai && m.configured && !std::strcmp(fake.scratch,legacy.c_str()));
  const auto before = m.usage.all.requests;
  m.wifiOn = m.wifiConnected = true;
  assert(shell::key(s,'w') && shell::key(s,'w') && shell::key(s,'\n'));
  auto tick = [&]() { service.poll(m,7,false,false); };
  tick();
  std::strcpy(m.draft,"OpenAI only");
  assert(shell::key(s,'\n')); tick();
  assert(m.busy && fake.sentTo==openai && !shell::tap(s,105,47));
  std::strcpy(fake.reply.answer,"One");
  std::strcpy(fake.reply.limits.tokens,"42");
  fake.reply.accounted = fake.ready = true;
  tick();
  assert(m.count==1 && m.pages && files.content.count("chat1_0") && *m.limits.tokens);
  assert(m.usage.all.requests == before+1);
  const char* draft = "How can I save battery on a trip?";
  std::strcpy(m.draft,draft);
  assert(shell::key(s,'\n')); tick();
  fake.reply.error = "No API credits";
  fake.ready = true; tick(); tick();
  assert(!m.busy && fake.requests==2 && !std::strcmp(m.draft,draft));
  assert(shell::tap(s,105,47) && m.screen==Screen::providers && !m.focus);
  assert(shell::key(s,'\b') && m.screen==Screen::chat && m.pages);
  assert(shell::tap(s,105,47) && shell::key(s,'s'));
  render(s,"providers",dir);
  fixture::failWrites(true);
  assert(shell::key(s,'\n')); tick();
  assert(m.notice && m.screen==Screen::providers && m.provider==openai && m.configured);
  assert(account::preferred()==openai && m.count==1 && m.pages && *m.draft);
  fixture::failWrites(false);
  assert(shell::tap(s,90,164)); tick();
  assert(account::preferred()==google && m.provider==google && !m.configured);
  assert(!m.count && !m.pages && !*m.recent[0].title && !*m.lines[0] && !*m.limits.tokens);
  assert(m.screen==Screen::chat && !std::strcmp(m.draft,draft) && fake.requests==2);
  assert(shell::key(s,'\n')); tick();
  assert(m.notice && !m.busy && fake.requests==2 && !m.usage.all.requests);
  assert(account::importKey(google,("ATLAS-GEM1 " + gemini).c_str()));
  service.start(m);
  assert(m.provider==google && m.configured && !std::strcmp(fake.scratch,gemini.c_str()));
  assert(shell::key(s,'\n')); tick();
  assert(fake.sentTo==google && !fake.prior && fake.requests==3);
  std::strcpy(fake.reply.answer,"Download maps before you leave. Turn off Wi-Fi when you're away "
              "from a hotspot and put the phone to sleep between stops.");
  fake.reply.accounted = fake.ready = true;
  fake.reply.tokens.input = 100;
  fake.reply.tokens.output = 21;
  tick();
  assert(m.count==1 && m.pages && files.content.count("gem1_0") && m.usage.all.requests==1);
  render(s,"gemini-reply",dir);
  m.wifiConnected=false;
  m.cellular=m.registered=m.dataOn=true;
  std::strcpy(m.draft,"What about mobile data?");
  assert(shell::key(s,'\n')); tick();
  assert(fake.sentTo==google && fake.last==Route::mobile && fake.prior==1);
  fake.reply.error="Gemini quota. Check AI Studio.";
  fake.ready=true; tick(); tick();
  assert(fake.requests==4 && m.notice && *m.draft && m.usage.all.requests==1);
  m.wifiConnected=true;
  assert(shell::tap(s,105,47) && shell::tap(s,90,120)); tick();
  assert(m.provider==openai && m.configured && !m.pages && m.usage.all.requests==before+1);
  assert(m.count==1 && !std::strcmp(m.recent[0].title,"OpenAI only"));
  assert(shell::tap(s,190,47) && shell::tap(s,40,125)); tick();
  assert(m.pages && !std::strcmp(m.lines[1],"OpenAI only"));
  assert(shell::tap(s,15,48) && !m.active());
  assert(s.homeFirst==2 && shell::tap(s,30,88) && shell::tap(s,30,280) && m.screen==Screen::ai);
  assert(shell::tap(s,100,90) && m.screen==Screen::providers && shell::tap(s,80,163)); tick();
  assert(m.provider==google && m.screen==Screen::ai && m.usage.all.input==100);
  render(s,"gemini-usage",dir);
  assert(shell::tap(s,80,212) && m.screen==Screen::limits);
  render(s,"gemini-limits",dir);
  assert(shell::key(s,'\b') && shell::tap(s,90,248) && m.screen==Screen::importKey);
  render(s,"gemini-usb",dir);
  tick();
  assert(shell::key(s,'\b') && shell::tap(s,90,287) && m.screen==Screen::clearKey);
  assert(shell::key(s,'\n') && m.screen==Screen::ai && m.configured);
  assert(account::clearKey(google) && !account::readKey(google,fake.scratch));
  assert(account::readKey(openai,fake.scratch) && !std::strcmp(fake.scratch,legacy.c_str()));
  Model reboot;
  Service restarted(files,fake);
  restarted.start(reboot);
  fresh(reboot);
  restarted.poll(reboot,10,false,false);
  assert(reboot.provider==google && !reboot.configured && reboot.usage.all.requests==1);
  assert(reboot.count==1 && !std::strncmp(reboot.recent[0].title,draft,25));
  assert(files.content.size()==2);
  auto previous = files.content.at("chat1_0");
  History history(files);
  assert(history.list(reboot) && history.open(reboot,0));
  reboot.provider = openai;
  assert(!history.open(reboot,0) && !history.remove(reboot,0));
  reboot.provider = google;
  assert(history.remove(reboot,0) && !reboot.count && files.content.at("chat1_0")==previous);
  assert(account::importKey(openai,("ATLAS-KEY1 " + legacy).c_str()));
  assert(account::importKey(google,("ATLAS-GEM1 AIza" + std::string(35,'g')).c_str()));
  fixture::failWrites(true);
  assert(!account::clearKey(google) && !account::select(reboot,openai,fake.scratch));
  fixture::failWrites(false);
  assert(account::preferred()==google && account::readKey(google,fake.scratch));
  assert(storage::write("gem_usage1","bad",3));
  restarted.start(reboot);
  assert(reboot.configured && reboot.usageError && !reboot.usage.all.requests);
  assert(account::select(reboot,openai,fake.scratch));
  assert(!reboot.usageError && reboot.configured && reboot.usage.all.requests==before+1);
}
void checkWifi(shell::State& s, const char* dir) {
  auto& m=s.internet;
  s.preferences.wifi=s.preferences.bluetooth=radio::State::off;
  s.status.wifi=shell::LinkState::off;
  render(s,"radios",dir);
  assert(shell::tap(s,32,90) && m.screen==Screen::wifi && !m.waiting());
  render(s,"wifi-off",dir);
  assert(shell::tap(s,210,49) && m.pending==Action::toggleWifi);
  m.pending=Action::none;
  m.wifiOn=true;
  s.status.wifi=shell::LinkState::disconnected;
  m.scanning=true;
  render(s,"wifi-scan",dir);
  assert(!shell::tap(s,40,107));
  m.scanning=false;
  wifi::order(m);
  render(s,"wifi-empty",dir);
  assert(shell::key(s,'\n') && m.pending==Action::scan);
  m.pending=Action::none;
  wifi::observe(m,"Home Studio",Security::personal,0,true);
  wifi::observe(m,"Offline hotspot",Security::personal,0,true);
  wifi::observe(m,"Library",Security::personal,0,true);
  wifi::observe(m,"Home Studio",Security::personal,-63,false);
  wifi::observe(m,"Home Studio",Security::personal,-49,false);
  wifi::observe(m,"Library",Security::personal,-65,false);
  wifi::observe(m,"Paper Plane",Security::personal,-48,false);
  wifi::observe(m,"Cafe Guest",Security::open,-73,false);
  wifi::observe(m,"Office",Security::unsupported,-82,false);
  wifi::observe(m,"0123456789abcdefghijklmnopqrstuv",Security::personal,-76,false);
  wifi::observe(m,"bad\nname",Security::open,-36,false);
  m.wifiConnected=true;
  s.status.wifi=shell::LinkState::connected;
  std::strcpy(m.connected,"Home Studio");
  wifi::order(m);
  assert(m.networks==7 && m.current(0) && m.network[0].rssi==-49 && m.network[0].saved);
  assert(!m.network[6].rssi && m.network[6].saved);
  render(s,"wifi",dir);
  assert(shell::tap(s,35,110) && m.screen==Screen::network);
  render(s,"wifi-connected",dir);
  assert(shell::tap(s,33,286) && m.screen==Screen::forget && !m.focus);
  render(s,"wifi-forget",dir);
  assert(shell::key(s,'\n') && m.screen==Screen::network && !m.waiting());
  assert(shell::key(s,'\b') && m.focus==1);
  assert(shell::tap(s,35,160) && m.screen==Screen::network);
  render(s,"wifi-saved",dir);
  assert(shell::tap(s,60,243) && m.screen==Screen::password && !m.password.size);
  assert(shell::tap(s,54,285) && m.screen==Screen::network);
  assert(shell::key(s,'\b') && m.focus==2);
  assert(!shell::touchEvent(s,35,170,true));
  assert(shell::touchEvent(s,35,120,true));
  assert(!shell::touchEvent(s,0,0,false) && m.focus==5);
  render(s,"wifi-more",dir);
  assert(shell::key(s,'\n') && m.screen==Screen::password);
  render(s,"wifi-long",dir);
  assert(shell::tap(s,20,51) && m.screen==Screen::wifi && m.focus==5);
  assert(!shell::tap(s,210,290) && !shell::tap(s,60,250));
  assert(shell::tap(s,136,291) && m.focus==1);
  assert(shell::tap(s,33,241) && m.screen==Screen::network);
  render(s,"wifi-open",dir);
  assert(shell::key(s,'\n') && m.pending==Action::join);
  m.pending=Action::none;
  assert(shell::key(s,'\b') && m.screen==Screen::wifi && m.focus==4);
  assert(shell::tap(s,33,200) && m.screen==Screen::password);
  assert(!shell::tap(s,10,5) && !s.shade.open);
  render(s,"wifi-join",dir);
  wifi::Draft draft;
  uint32_t now=5;
  auto type=[&](char c) {
    assert(shell::key(s,c) && m.passwordKey);
    draft.update(m,++now);
    m.passwordKey=0;
  };
  assert(shell::tap(s,50,212) && m.password.caps);
  type('q');
  assert(shell::tap(s,50,212) && !m.password.caps);
  type('w'); type('s'); type('d');
  assert(shell::key(s,'\n') && m.notice && !m.waiting());
  render(s,"wifi-short",dir);
  assert(shell::tap(s,180,221) && m.password.symbols);
  assert(shell::tap(s,14,197) && m.passwordKey=='!');
  draft.update(m,++now);
  m.passwordKey=0;
  render(s,"wifi-symbols",dir);
  assert(shell::tap(s,42,296) && !m.password.symbols);
  type('1'); type('2'); type('3');
  assert(m.password.valid() && !std::strcmp(draft.value(),"Qwsd!123"));
  assert(!m.password.visible && !*m.password.preview);
  render(s,"password",dir);
  assert(shell::tap(s,185,116) && m.password.visible);
  draft.update(m,++now);
  assert(!std::strcmp(m.password.preview,draft.value()));
  assert(shell::tap(s,47,143) && m.password.cursor==2);
  type('\b'); type('a');
  assert(!std::strcmp(draft.value(),"Qasd!123"));
  render(s,"wifi-visible",dir);
  assert(draft.update(m,now+12000) && !m.password.visible && !*m.password.preview);
  assert(shell::tap(s,199,163) && m.password.cursor==8);
  for (unsigned i=8; i<63; ++i) type('x');
  assert(shell::key(s,'p') && !m.waiting() && m.password.size==63 && m.notice);
  render(s,"wifi-max",dir);
  assert(shell::tap(s,22,142) && !m.password.cursor);
  assert(shell::key(s,'\b') && m.screen==Screen::password && !m.waiting());
  assert(shell::tap(s,170,295) && m.pending==Action::join && !m.password.visible);
  m.pending=Action::none;
  assert(shell::tap(s,42,296) && m.screen==Screen::wifi && m.focus==3);
  draft.update(m,++now);
  assert(!*draft.value() && !m.password.size && !m.password.caps && !m.password.symbols);
  std::strcpy(m.connecting,m.network[2].name);
  m.wifiConnected=false;
  s.status.wifi=shell::LinkState::disconnected;
  m.focus=1;
  render(s,"wifi-connecting",dir);
  assert(!shell::tap(s,35,143) && shell::tap(s,108,291) && m.pending==Action::cancelJoin);
  m.pending=Action::none;
  m.connecting[0]=0;
  m.go(Screen::password);
  draft.restore(m,"Example9");
  m.notice="Could not join. Check password.";
  assert(!m.password.visible && !*m.password.preview && m.password.size==8);
  render(s,"wifi-retry",dir);
  assert(shell::tap(s,32,285) && m.screen==Screen::wifi);
  s.status.wifi=shell::LinkState::connected;
  assert(shell::tap(s,15,48) && shell::tap(s,15,48));
}

void wifiPrivacyAndBounds() {
  shell::State s;
  auto& m = s.internet;
  Fake port;
  Files files;
  Service service(files, port);
  service.start(m);
  m.wifiOn = true;
  m.go(Screen::wifi);
  wifi::observe(m, "Mismatch", Security::personal, 0, true);
  wifi::observe(m, "Mismatch", Security::open, -40, false);
  assert(m.networks == 1 && m.network[0].security == Security::unsupported);
  assert(activate(m, 1) && m.screen == Screen::network);
  assert(key(m, '\n') && !m.waiting() && m.screen == Screen::wifi);
  assert(activate(m, 1) && activate(m, 1) && m.screen == Screen::forget);
  assert(activate(m, 1) && m.pending == Action::forget);
  m.pending = Action::none;
  m.go(Screen::wifi);
  for (unsigned i=0; i<20; ++i) {
    char name[12];
    std::snprintf(name, sizeof name, "Test %u", i);
    wifi::observe(m, name, Security::personal, -70, false);
  }
  assert(m.networks == maxNetworks);
  wifi::order(m);
  assert(pageNetworks(m,true) && pageNetworks(m,true) && !pageNetworks(m,true));
  assert(key(m, 's') && key(m,'\n') && m.screen == Screen::password);
  wifi::Draft draft;
  draft.restore(m, "Synthetic only");
  assert(tap(m, 199, 116));
  draft.update(m, 100);
  assert(m.password.visible && *m.password.preview);
  shell::FrameRequest frame;
  shell::FrameSnapshot snapshot;
  frame.statusOnly = true;
  snapshot.capture(s,frame);
  assert(!snapshot.state.internet.password.visible && !*snapshot.state.internet.password.preview);
  frame.statusOnly = false;
  frame.terminal = shell::PowerAction::sleep;
  snapshot.capture(s,frame);
  assert(!snapshot.state.internet.password.visible && !*snapshot.state.internet.password.preview);
  frame.terminal = shell::PowerAction::none;
  s.phone.setRing();
  snapshot.capture(s,frame);
  assert(!snapshot.state.internet.password.visible && !*snapshot.state.internet.password.preview);
  assert(service.poll(m, 110, false, true));
  assert(!m.password.visible && !*m.password.preview && m.password.size == 14);
  s.phone.setEnded(true);
  assert(tap(m, 199, 116));
  draft.update(m, 200);
  assert(key(m, '\n') && m.pending == Action::join);
  assert(!m.password.visible && !*m.password.preview);
  m.pending = Action::none;
  assert(back(m) && m.focus == 10 && !m.password.size);
  draft.update(m, 201);
  assert(!*draft.value() && key(m, 'r') && m.pending == Action::scan);
}

void checkSettings(const char* dir) {
  shell::State s;
  auto& m=s.internet;
  m.enabled=true;
  assert(shell::tap(s,30,170));
  assert(shell::tap(s,30,280) && m.screen==Screen::ai);
  m.configured=true;
  std::strcpy(s.status.time, "12:30");
  s.status.battery = 85;
  s.status.signal = 4;
  s.status.cellular = shell::LinkState::connected;
  s.status.wifi = shell::LinkState::connected;
  s.status.bluetooth = shell::LinkState::off;
  m.usage.period=202612;
  m.usage.month.requests=142;
  m.usage.month.input=48210;
  m.usage.month.output=12340;
  render(s,"usage",dir);
  assert(shell::tap(s,32,203) && m.screen==Screen::limits);
  std::strcpy(m.limits.requests, "42");
  std::strcpy(m.limits.requestMax, "50");
  std::strcpy(m.limits.resetRequests, "10s");
  std::strcpy(m.limits.tokens, "12500");
  std::strcpy(m.limits.tokenMax, "20000");
  std::strcpy(m.limits.resetTokens, "1m");
  m.usage.all = m.usage.month;
  render(s,"limits",dir);
  assert(shell::tap(s,15,48) && shell::tap(s,15,48) && !m.active());
  render(s,"settings",dir);
  assert(shell::tap(s,32,115) && s.page==shell::Page::radios);
  checkWifi(s,dir);
  assert(shell::tap(s,32,85) && s.page==shell::Page::cellularSettings);
  assert(shell::tap(s,32,272) && m.screen==Screen::data);
  m.cellular = m.registered = true;
  render(s,"data",dir);
  assert(shell::tap(s,32,90) && m.pending==Action::toggleData);
  assert(validApn("example.net-2") && !validApn("bad\rAT") && !validApn("bad\""));
  m.pending=Action::none;
  s.preferences.cellularEnabled=true;
  s.automaticTime=false;
  m.dataOn=true;
  apps::RegistrationPolicy reg;
  auto intent=reg.evaluate(s,0,false,false,false,true);
  assert(intent.open && !intent.sms);
  s.preferences.cellularEnabled=false;
  assert(!reg.evaluate(s,0,false,false,false,true).open);
  assert(shell::tap(s,18,12) && s.shade.open);
  assert(shell::tap(s,18,250) && m.pending==Action::toggleData);
  s.preferences.cellularEnabled = true;
  s.preferences.wifi = radio::State::on;
  s.preferences.bluetooth = radio::State::off;
  s.cellular.modem=cellular::Modem::ready;
  s.cellular.sim=cellular::Sim::ready;
  s.cellular.network=cellular::Network::home;
  render(s,"shade",dir);
}

void certificateDates() {
  struct Date { int year, mon, day, hour, min, sec; };
  struct Certificate { Date valid_from, valid_to; const Certificate* next; };
  Certificate issuer{{2025,1,1,0,0,0}, {2027,1,1,0,0,0}, nullptr};
  Certificate leaf{{2026,1,1,0,0,0}, {2026,12,31,23,59,59}, &issuer};
  std::tm now{};
  assert(!validDates(&leaf, now));
  now.tm_year = 126;
  now.tm_mday = 1;
  assert(validDates(&leaf, now));
  assert(!validDates<Certificate>(nullptr, now));
  leaf.valid_from.sec = 1;
  assert(!validDates(&leaf, now));
  now.tm_sec = 1;
  assert(validDates(&leaf, now));
  issuer.valid_to = {2026,1,1,0,0,0};
  assert(!validDates(&leaf, now));
  issuer.valid_to.sec = 1;
  assert(validDates(&leaf, now));
}

void http() {
  static char body[bodyCapacity];
  Thread t{};
  assert(requestBody(body,Provider::openai,t,"A \"question\"\n\\end") && std::strstr(body,"\"store\":false"));
  assert(std::strstr(body,"\"model\":\"gpt-6-luna\"") && std::strstr(body,"\"max_output_tokens\":256"));
  assert(std::strstr(body,"\"effort\":\"none\""));
  assert(std::strstr(body,"\\\"question\\\"\\n\\\\end"));
  assert(!validKey(Provider::openai,"sk-short") && !validKey(Provider::openai,"sk-this-is-a-fake-key\r\nInjected"));
  auto decode=[](std::string wire, Limits& limits) {
    size_t pos=0;
    return receive([&](char* dest,size_t n) {
      if (pos>=wire.size()) return -1;
      *dest=wire[pos++];
      return n?1:0;
    },body,limits);
  };
  Limits l;
  assert(decode("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\nX-RateLimit-Remaining-tokens: 100\r\n"
                "x-ratelimit-reset-requests: 1m20s\r\n\r\n1\r\n{\r\n1\r\n}\r\n0\r\n\r\n",l)==200);
  assert(!std::strcmp(body,"{}") && !std::strcmp(l.tokens,"100") && !std::strcmp(l.resetRequests,"1m20s"));
  assert(decode("HTTP/1.1 429 Limit\r\nContent-Length: 2\r\n\r\n{}",l)==429);
  assert(!decode("HTTP/1.1 200 OK\r\nContent-Length: 2\r\n\r\n{",l));
  assert(!decode("HTTP/1.1 200 OK\r\nContent-Length: 2\r\nTransfer-Encoding: chunked\r\n\r\n{}",l));
  assert(!decode("HTTP/1.1 200 OK\r\nContent-Length: 30000\r\n\r\n",l));
}
}
int main(int argc,char** argv) {
  fixture::failReads(false);
  const char* dir=argc==2?argv[1]:nullptr;
  geminiOnly();
  session(dir);
  checkSettings(dir);
  wifiPrivacyAndBounds();
  certificateDates();
  http();
  providerSwitching(dir);
}
