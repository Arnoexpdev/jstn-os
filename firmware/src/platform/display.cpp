#include "display.h"

#include <SPI.h>

#include "board.h"
#include "../boards/t-deck-pro/buses.h"

namespace {
display::Canvas panel{GxEPD2_310_GDEQ031T10{
    board::displayCs, board::displayDc, board::displayReset, board::displayBusy}};
constexpr int16_t kFeedbackTop = 220;
constexpr int16_t kFeedbackHeight = 22;
unsigned partialRefreshes = 0;
bool recoverPanel = false;
display::FrameStatus frameStatus{};

// The pinned driver only prints its timeout. Observe each BUSY wait inside
// its callback, yielding as the default driver delay does.
constexpr uint32_t kBusyLimitUs = 10000000;
void waitForBusy(const void*) {
  frameStatus.busySeen = true;
  const uint32_t started = micros();
  uint32_t elapsed = 0;
  while (digitalRead(board::displayBusy) == LOW && elapsed < kBusyLimitUs) {
    delay(1);
    elapsed = micros() - started;
  }
  if (elapsed > frameStatus.maxBusyUs) frameStatus.maxBusyUs = elapsed;
  if (elapsed >= kBusyLimitUs) frameStatus.timedOut = true;
}

void resetPanel() {
  panel.init(115200, true, 2, false);
  panel.setRotation(0);
  panel.setTextColor(GxEPD_BLACK);
}

void holdHigh(int pin) {
  pinMode(pin, OUTPUT);
  digitalWrite(pin, HIGH);
}

struct BusGpio {
  static void high(int pin) { holdHigh(pin); }
};

void drawTarget(int16_t x, int16_t y, const char* label) {
  panel.drawCircle(x, y, 8, GxEPD_BLACK);
  panel.setCursor(x - 2, y - 3);
  panel.print(label);
}

void drawBenchInput(const char* input) {
  panel.fillRect(0, kFeedbackTop, panel.width(), kFeedbackHeight, GxEPD_WHITE);
  panel.setTextSize(1);
  panel.setCursor(26, kFeedbackTop + 5);
  panel.print(input);
}
}

namespace display {

void setup() {
  board::initializeSharedSpi<BusGpio>(SPI);
  panel.epd2.selectSPI(SPI, SPISettings(board::SpiConfig::panelClockHz, MSBFIRST, SPI_MODE0));
  resetPanel();
}

Canvas& beginFrame(bool& full, int16_t partialHeight) {
  frameStatus = {};
  panel.epd2.setBusyCallback(waitForBusy);
  if (recoverPanel) {
    resetPanel();
    full = true;
    recoverPanel = false;
  }
  full = full || partialRefreshes >= 5;
  if (full) {
    panel.setFullWindow();
    partialRefreshes = 0;
  } else {
    panel.setPartialWindow(0, 0, panel.width(), partialHeight > 0 ? partialHeight : panel.height());
    ++partialRefreshes;
  }
  panel.firstPage();
  return panel;
}

void powerOff() {
  panel.powerOff();
}

FrameStatus finishFrame() {
  recoverPanel = frameStatus.timedOut || !frameStatus.busySeen;
  return frameStatus;
}

void showBenchPattern(unsigned frame, const char* input) {
  const int16_t width = panel.width();
  const int16_t height = panel.height();
  const unsigned long started = millis();
  panel.setFullWindow();
  panel.firstPage();
  do {
    panel.fillScreen(GxEPD_WHITE);
    panel.setTextSize(1);
    drawTarget(20, 20, "1");
    drawTarget(width - 21, 20, "2");
    drawTarget(20, height - 21, "3");
    drawTarget(width - 21, height - 21, "4");
    drawTarget(width / 2, height / 2, "+");

    panel.setTextSize(2);
    panel.setCursor(26, 80);
    panel.print("Atlas OS 001");
    panel.setTextSize(1);
    panel.setCursor(26, 107);
    panel.print("Display test ");
    panel.print(frame);

    panel.setCursor(26, 197);
    panel.print("Press a key or tap a circle.");
    drawBenchInput(input);
  } while (panel.nextPage());
  panel.powerOff();
  partialRefreshes = 0;
  Serial.printf("display frame=%u size=%dx%d elapsed_ms=%lu busy=%d\n",
                frame, width, height, millis() - started,
                digitalRead(board::displayBusy));
}

void showBenchInput(unsigned frame, const char* input) {
  if (partialRefreshes >= 5) {
    showBenchPattern(frame, input);
    return;
  }
  panel.setPartialWindow(0, kFeedbackTop, panel.width(), kFeedbackHeight);
  panel.firstPage();
  do {
    drawBenchInput(input);
  } while (panel.nextPage());
  ++partialRefreshes;
}

}
