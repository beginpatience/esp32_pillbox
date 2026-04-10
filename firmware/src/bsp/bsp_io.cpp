#include "bsp/bsp_io.h"

#include <Arduino.h>

#include "app_config.h"
#include "pins.h"

namespace bsp {

namespace {

uint8_t ledLevel(bool enabled, bool activeLow) {
  if (activeLow) {
    return enabled ? LOW : HIGH;
  }
  return enabled ? HIGH : LOW;
}

}  // namespace

common::ErrorCode Io::init() {
  pinMode(pins::REMINDER_LED, OUTPUT);
  pinMode(pins::VIBRATION_IN, OUTPUT);
  if (config::kUseBuzzerModule && pins::BUZZER_IN >= 0) {
    pinMode(pins::BUZZER_IN, OUTPUT);
  }
  if (config::kUseFillLight && pins::FILL_LED >= 0) {
    pinMode(pins::FILL_LED, OUTPUT);
  }
  // Current test rig uses a 3-wire touch module on GPIO27.
  // The module outputs HIGH when touched, so we use plain INPUT.
  pinMode(pins::CONFIRM_BUTTON, INPUT);
  pinMode(pins::IR_MORNING, INPUT);
  pinMode(pins::IR_NOON, INPUT);
  pinMode(pins::IR_EVENING, INPUT);

  digitalWrite(pins::REMINDER_LED, ledLevel(false, config::kReminderLedActiveLow));
  digitalWrite(pins::VIBRATION_IN, LOW);
  if (config::kUseBuzzerModule && pins::BUZZER_IN >= 0) {
    digitalWrite(pins::BUZZER_IN, HIGH);  // low-active buzzer off by default
  }
  if (config::kUseFillLight && pins::FILL_LED >= 0) {
    digitalWrite(pins::FILL_LED, ledLevel(false, config::kFillLedActiveLow));
  }

  lastButtonReading_ = LOW;
  stableButtonState_ = LOW;
  lastDebounceMs_ = millis();
  fillLedState_ = false;
  return common::ErrorCode::Ok;
}

common::ErrorCode Io::updateButton(common::ButtonState* state) {
  if (state == nullptr) {
    return common::ErrorCode::InvalidArgument;
  }

  const bool reading = digitalRead(pins::CONFIRM_BUTTON);
  if (reading != lastButtonReading_) {
    lastDebounceMs_ = millis();
  }

  bool pressedEvent = false;
  if ((millis() - lastDebounceMs_) > config::kButtonDebounceMs && reading != stableButtonState_) {
    stableButtonState_ = reading;
    pressedEvent = (stableButtonState_ == HIGH);
  }

  lastButtonReading_ = reading;
  state->stableLevelHigh = stableButtonState_;
  state->pressedEvent = pressedEvent;
  return common::ErrorCode::Ok;
}

void Io::setReminderLed(bool enabled) {
  digitalWrite(pins::REMINDER_LED, ledLevel(enabled, config::kReminderLedActiveLow));
}

void Io::setBuzzer(bool enabled) {
  if (config::kUseBuzzerModule) {
    digitalWrite(pins::BUZZER_IN, enabled ? LOW : HIGH);
  }
}

void Io::setFillLed(bool enabled) {
  fillLedState_ = enabled;
  if (config::kUseFillLight && pins::FILL_LED >= 0) {
    digitalWrite(pins::FILL_LED, ledLevel(enabled, config::kFillLedActiveLow));
  }
}

void Io::setVibration(bool enabled) {
  if (config::kUseVibrationModule) {
    digitalWrite(pins::VIBRATION_IN, enabled ? HIGH : LOW);
  }
}

bool Io::isNightAssistLightEnabled() const {
  return fillLedState_;
}

}  // namespace bsp
