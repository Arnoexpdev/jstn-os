#include <Arduino.h>
#include "platform/i2c_bus.h"

#include "platform/board.h"
#include "platform/display.h"
#include "platform/keyboard.h"
#include "platform/touch.h"

namespace {
constexpr char kBuildId[] = "Atlas OS 001 display-input 0.4";
unsigned framesDrawn = 0;
unsigned long firstFrameAt = 0;
char inputFeedback[36] = "";
bool feedbackPending = false;
}

void setup() {
  Serial.begin(115200);
  board::initializeI2c(board_bus::i2c());
  Serial.printf("keyboard %s\n", keyboard::setup() ? "ready" : "unavailable");
  Serial.printf("touch %s\n", touch::setup() ? "ready" : "unavailable");
  display::setup();
}

void loop() {
  if (framesDrawn == 0 || (framesDrawn == 1 && millis() - firstFrameAt >= 4000)) {
    display::showBenchPattern(++framesDrawn, inputFeedback);
    firstFrameAt = millis();
  }

  keyboard::Event key;
  for (unsigned i = 0; i < 10 && keyboard::read(key); ++i) {
    Serial.printf("key %s code=%u hint='%c' value=%u uptime_ms=%lu\n",
                  key.pressed ? "down" : "up", static_cast<unsigned>(key.code),
                  key.characterHint, static_cast<unsigned>(static_cast<uint8_t>(key.value)), millis());
    if (key.pressed) {
      const char shown = key.value >= ' ' ? key.value : key.characterHint;
      snprintf(inputFeedback, sizeof(inputFeedback), "Key %c (code %u)",
               shown, static_cast<unsigned>(key.code));
      feedbackPending = true;
    }
  }

  static bool wasTouched = false;
  static touch::Point lastPoint{};
  touch::Point point{};
  bool touched = false;
  if (touch::read(point, touched)) {
    if (touched && (!wasTouched || point.x != lastPoint.x || point.y != lastPoint.y)) {
      Serial.printf("touch %s x=%d y=%d uptime_ms=%lu\n", wasTouched ? "move" : "down",
                    point.x, point.y, millis());
      if (!wasTouched) {
        snprintf(inputFeedback, sizeof(inputFeedback), "Touch x=%d y=%d", point.x, point.y);
        feedbackPending = true;
      }
      lastPoint = point;
    } else if (!touched && wasTouched) {
      Serial.printf("touch up x=%d y=%d uptime_ms=%lu\n", lastPoint.x, lastPoint.y, millis());
    }
    wasTouched = touched;
  }

  if (feedbackPending) {
    display::showBenchInput(framesDrawn, inputFeedback);
    feedbackPending = false;
  }

  static unsigned long lastHeartbeat = 0;
  if (millis() - lastHeartbeat >= 1000) {
    lastHeartbeat = millis();
    Serial.printf("%s | uptime_ms=%lu | frame=%u\n", kBuildId, lastHeartbeat, framesDrawn);
  }
  delay(10);
}
