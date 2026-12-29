#include <Arduino.h>
#include "platform/i2c_bus.h"
#include <driver/gpio.h>
#include <esp_sleep.h>

#include "cellular/bench_observation.h"
#include "cellular/live_fixture.h"
#include "platform/board.h"
#include "platform/keyboard.h"

// This passive fixture needs no NVS. Skip startup's recovery format path.
extern "C" esp_err_t __wrap_nvs_flash_init() { return ESP_OK; }

namespace {
constexpr auto riPin = static_cast<gpio_num_t>(board::cellularRi);
constexpr auto keypadPin = static_cast<gpio_num_t>(board::keyboardInterrupt);
constexpr uint64_t rescueUs = 5000000;
portMUX_TYPE edgeLock = portMUX_INITIALIZER_UNLOCKED;
volatile uint32_t riEdges = 0;
volatile uint32_t keypadEdges = 0;
bool keypadReady = false;
char consoleLine[128];
size_t consoleSize = 0;
bool consoleOverflow = false;

void IRAM_ATTR countRi() {
  portENTER_CRITICAL_ISR(&edgeLock);
  ++riEdges;
  portEXIT_CRITICAL_ISR(&edgeLock);
}

void IRAM_ATTR countKey() {
  portENTER_CRITICAL_ISR(&edgeLock);
  ++keypadEdges;
  portEXIT_CRITICAL_ISR(&edgeLock);
}

cellular::WakeSample sample(bool riHigh) {
  cellular::WakeSample state;
  portENTER_CRITICAL(&edgeLock);
  state.riEdges = riEdges;
  state.keypadEdges = keypadEdges;
  portEXIT_CRITICAL(&edgeLock);
  state.riActive = digitalRead(board::cellularRi) == (riHigh ? HIGH : LOW);
  state.keypadActive = keypadReady && digitalRead(board::keyboardInterrupt) == LOW;
  return state;
}

void checkPins() {
  const auto state = sample(true);
  Serial.printf("pins ri=%d dtr=%d key=%d ri_edges=%lu key_edges=%lu\n",
                state.riActive, digitalRead(board::cellularDtr), !state.keypadActive,
                static_cast<unsigned long>(state.riEdges),
                static_cast<unsigned long>(state.keypadEdges));
}

struct WakeResult {
  bool valid = false;
  int status = 0;
  unsigned cause = 0;
  unsigned observed = 0;
  unsigned long elapsedUs = 0;
};

WakeResult lastWake;

void reportWake() {
  if (!lastWake.valid) {
    Serial.println("wake sample=unavailable");
    return;
  }
  Serial.printf("wake status=%d cause=%u edges_or_levels=%u elapsed_us=%lu\n",
                lastWake.status, lastWake.cause, lastWake.observed, lastWake.elapsedUs);
}

void attemptSleep(bool riHigh) {
  const auto before = sample(riHigh);
  const bool keypadArmed = keypadReady && keyboard::armWake();
  // The S3 shares interrupt type configuration between GPIO interrupts
  // and level wake. Disable the edge ISRs before arming the wake levels.
  gpio_intr_disable(riPin);
  if (keypadReady) gpio_intr_disable(keypadPin);
  const auto level = riHigh ? GPIO_INTR_HIGH_LEVEL : GPIO_INTR_LOW_LEVEL;
  const bool riArmed = gpio_wakeup_enable(riPin, level) == ESP_OK;
  const bool keyWake = keypadArmed && gpio_wakeup_enable(keypadPin, GPIO_INTR_LOW_LEVEL) == ESP_OK;
  const auto setupResult = riArmed && (!keypadReady || keyWake)
                               ? esp_sleep_enable_gpio_wakeup() : ESP_FAIL;
  const bool registeredTrial = cellular_fixture::standbyReady();
  const auto timerResult = esp_sleep_enable_timer_wakeup(registeredTrial ? 45000000 : rescueUs);
  const auto pending = cellular::wakeActivity(before, sample(riHigh));
  if (setupResult == ESP_OK && timerResult == ESP_OK && !pending) {
    if (registeredTrial) {
      Serial.println("standby armed");
      Serial.flush();
      cellular_fixture::permitSleep(true);
    }
    const auto started = micros();
    const auto status = esp_light_sleep_start();
    if (registeredTrial) cellular_fixture::permitSleep(false);
    const auto duration = micros() - started;
    const auto cause = status == ESP_OK ? esp_sleep_get_wakeup_cause() : ESP_SLEEP_WAKEUP_UNDEFINED;
    const auto signals = cellular::wakeActivity(before, sample(riHigh));
    lastWake.valid = true;
    lastWake.status = status;
    lastWake.cause = cause;
    lastWake.observed = signals;
    lastWake.elapsedUs = duration;
    reportWake();
  } else {
    Serial.printf("sleep skipped pending=%u gpio_setup=%d timer_setup=%d\n",
                  static_cast<unsigned>(pending), static_cast<int>(setupResult),
                  static_cast<int>(timerResult));
  }

  if (riArmed) gpio_wakeup_disable(riPin);
  if (keyWake) gpio_wakeup_disable(keypadPin);
  if (setupResult == ESP_OK) esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
  if (timerResult == ESP_OK) esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
  if (keypadArmed) {
    const bool pressed = keyboard::takeWakePress();
    Serial.printf("key_fifo press=%d\n", pressed);
    keyboard::disarmWake();
  }
  gpio_set_intr_type(riPin, GPIO_INTR_ANYEDGE);
  gpio_intr_enable(riPin);
  if (keypadReady) {
    gpio_set_intr_type(keypadPin, GPIO_INTR_NEGEDGE);
    gpio_intr_enable(keypadPin);
  }
}

void command(const char* line) {
  if (strcmp(line, "?") == 0) {
    Serial.println("cellular probe: p pins, W last wake, l/h sleep, m register, v firmware, w operator, n inbound SMS, D DTR setup, a answer, x hang up, s call status, u mute query, G gain query, q restore/stop, : replay");
  } else if (strcmp(line, "p") == 0) {
    checkPins();
  } else if (strcmp(line, "W") == 0) {
    reportWake();
  } else if (strcmp(line, "l") == 0 || strcmp(line, "h") == 0) {
    attemptSleep(line[0] == 'h');
  } else if (cellular_fixture::command(line)) {
    return;
  } else if (line[0] == ':') {
    const auto result = cellular::classifyVoice(line + 1);
    Serial.printf("voice event=%u call_index=%u inbound=%d\n", static_cast<unsigned>(result.event),
                  static_cast<unsigned>(result.index), result.incoming);
  }
}
}

void setup() {
  Serial.begin(115200);
  cellular_fixture::setup();
  pinMode(board::cellularRi, INPUT);
  pinMode(board::cellularDtr, INPUT);
  board::initializeI2c(board_bus::i2c());
  keypadReady = keyboard::setup();
  attachInterrupt(board::cellularRi, countRi, CHANGE);
  if (keypadReady) attachInterrupt(board::keyboardInterrupt, countKey, FALLING);
}

void loop() {
  cellular_fixture::poll();
  for (unsigned i = 0; i < 128 && Serial.available(); ++i) {
    const char byte = static_cast<char>(Serial.read());
    if (byte == '\r' || byte == '\n') {
      if (consoleSize && !consoleOverflow) {
        consoleLine[consoleSize] = '\0';
        command(consoleLine);
      }
      consoleSize = 0;
      consoleOverflow = false;
    } else if (consoleSize < sizeof(consoleLine) - 1) {
      consoleLine[consoleSize++] = byte;
    } else {
      consoleOverflow = true;
    }
  }
  delay(5);
}
