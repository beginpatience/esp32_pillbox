#include "application/app_controller.h"

#include "common/error_code.h"

namespace application {

namespace {

void logIfError(const char* module, common::ErrorCode code) {
  if (code != common::ErrorCode::Ok) {
    common::logError(module, code);
  }
}

}  // namespace

common::ErrorCode AppController::setup() {
  bootMs_ = millis();

  common::ErrorCode code = io_.init();
  logIfError("bsp::Io::init", code);
  if (code != common::ErrorCode::Ok) return code;

  code = display_.init();
  logIfError("bsp::Display::init", code);

  common::ErrorCode sensorCode = sensors_.init();
  logIfError("bsp::Sensors::init", sensorCode);
  if (sensorCode != common::ErrorCode::Ok) return sensorCode;

  common::ErrorCode audioCode = audio_.init();
  logIfError("bsp::Audio::init", audioCode);

  common::ErrorCode readCode = sensors_.read(&snapshot_);
  logIfError("bsp::Sensors::read", readCode);

  if (display_.isReady()) {
    display_.showLines("SMART PILL BOX", "Boot ready", "Check serial log");
  }
  return common::ErrorCode::Ok;
}

common::ErrorCode AppController::loop() {
  switch (config::kAppMode) {
    case config::AppMode::OledDhtLightTest:
      return runOledDhtLightTest();
    case config::AppMode::ActuatorTest:
      return runActuatorTest();
    case config::AppMode::IrSensorTest:
      return runIrSensorTest();
    case config::AppMode::LocalReminderDemo:
      return runLocalReminderDemo();
    default:
      return common::ErrorCode::UnsupportedMode;
  }
}

common::ErrorCode AppController::runOledDhtLightTest() {
  if (millis() - lastSensorReadMs_ >= config::kSensorReadIntervalMs) {
    lastSensorReadMs_ = millis();
    const common::ErrorCode code = sensors_.read(&snapshot_);
    logIfError("app::OledDhtLightTest::read", code);
    if (code == common::ErrorCode::Ok) {
      common::logInfo("Sensor",
                      "temp=" + String(snapshot_.temperatureC, 1) + " hum=" +
                          String(snapshot_.humidityPct, 0) + " light=" + String(snapshot_.lightRaw1));
    }
  }

  if (millis() - lastDisplayRefreshMs_ >= config::kDisplayRefreshIntervalMs) {
    lastDisplayRefreshMs_ = millis();
    return display_.showLines("OLED/DHT/LIGHT",
                              "T:" + String(snapshot_.temperatureC, 1) + "C H:" +
                                  String(snapshot_.humidityPct, 0) + "%",
                              "L1:" + String(snapshot_.lightRaw1) +
                                  " L2:" + String(snapshot_.lightRaw2));
  }
  return common::ErrorCode::Ok;
}

common::ErrorCode AppController::runActuatorTest() {
  common::ErrorCode code = io_.updateButton(&buttonState_);
  logIfError("app::ActuatorTest::button", code);

  if (millis() - lastBlinkMs_ >= 1000) {
    lastBlinkMs_ = millis();
    blinkState_ = !blinkState_;
    io_.setReminderLed(blinkState_);
    io_.setVibration(blinkState_);
  }

  if (buttonState_.pressedEvent) {
    common::logInfo("ActuatorTest", "confirm button pressed");
    code = audio_.playTrack(config::kReminderFallbackTrack);
    logIfError("app::ActuatorTest::audio", code);
  }

  if (millis() - lastDisplayRefreshMs_ >= config::kDisplayRefreshIntervalMs) {
    lastDisplayRefreshMs_ = millis();
    return display_.showLines("ACTUATOR TEST",
                              "Btn:" + String(buttonState_.stableLevelHigh ? "IDLE" : "PRESSED"),
                              "LED:" + String(blinkState_ ? "ON" : "OFF"),
                              "Motor:" + String(blinkState_ ? "ON" : "OFF"),
                              "Press btn to play");
  }
  return common::ErrorCode::Ok;
}

common::ErrorCode AppController::runIrSensorTest() {
  const common::ErrorCode readCode = sensors_.read(&snapshot_);
  logIfError("app::IrSensorTest::read", readCode);

  if (millis() - lastDisplayRefreshMs_ >= config::kDisplayRefreshIntervalMs) {
    lastDisplayRefreshMs_ = millis();
    common::logInfo("IR", "M=" + String(snapshot_.irMorningTriggered) + " N=" +
                              String(snapshot_.irNoonTriggered) + " E=" +
                              String(snapshot_.irEveningTriggered));
    return display_.showLines("IR SENSOR TEST", "M:" + String(snapshot_.irMorningTriggered),
                              "N:" + String(snapshot_.irNoonTriggered),
                              "E:" + String(snapshot_.irEveningTriggered), "LOW=triggered");
  }
  return common::ErrorCode::Ok;
}

common::ErrorCode AppController::runLocalReminderDemo() {
  common::ErrorCode code = io_.updateButton(&buttonState_);
  logIfError("app::LocalReminderDemo::button", code);

  if (millis() - lastSensorReadMs_ >= config::kSensorReadIntervalMs) {
    lastSensorReadMs_ = millis();
    code = sensors_.read(&snapshot_);
    logIfError("app::LocalReminderDemo::read", code);
    updateFillLightFromSnapshot();
  }

  if (!reminderTriggered_ && millis() - bootMs_ >= config::kDemoReminderDelayMs) {
    reminderTriggered_ = true;
    startReminder();
  }

  switch (reminderState_) {
    case common::ReminderState::Idle:
      break;
    case common::ReminderState::Reminding:
      if (millis() - lastBlinkMs_ >= config::kBlinkIntervalMs) {
        lastBlinkMs_ = millis();
        blinkState_ = !blinkState_;
        io_.setReminderLed(blinkState_);
        io_.setVibration(blinkState_);
      }
      if (buttonState_.pressedEvent) {
        stopReminderOutputs();
        reminderState_ = common::ReminderState::ConfirmedWaitTake;
        confirmStartedMs_ = millis();
        common::logInfo("Reminder", "confirmed, waiting for IR trigger");
      }
      break;
    case common::ReminderState::ConfirmedWaitTake:
      if (isAnyIrTriggered()) {
        reminderState_ = common::ReminderState::Taken;
        common::logInfo("Reminder", "medicine taken");
      } else if (millis() - confirmStartedMs_ >= config::kConfirmTimeoutMs) {
        ++retryCount_;
        if (retryCount_ >= config::kMaxRetryCount) {
          reminderState_ = common::ReminderState::Missed;
          common::logInfo("Reminder", "missed after max retry");
        } else {
          common::logInfo("Reminder", "retrying reminder");
          startReminder();
        }
      }
      break;
    case common::ReminderState::Taken:
    case common::ReminderState::Missed:
      stopReminderOutputs();
      break;
  }

  if (millis() - lastDisplayRefreshMs_ >= config::kDisplayRefreshIntervalMs) {
    lastDisplayRefreshMs_ = millis();
    return refreshReminderDisplay();
  }
  return common::ErrorCode::Ok;
}

common::ErrorCode AppController::refreshReminderDisplay() {
  return display_.showLines("SMART PILL BOX",
                            "State:" + String(common::reminderStateToString(reminderState_)),
                            "Temp:" + String(snapshot_.temperatureC, 1) + "C",
                            "Hum :" + String(snapshot_.humidityPct, 0) + "%",
                            "Light:" + String(snapshot_.lightRaw1),
                            "Next:" + String(nextReminderTime_));
}

void AppController::updateFillLightFromSnapshot() {
  const bool darkEnough = config::isDarkEnvironment(snapshot_.lightRaw1);
  const bool activityDetected = isAnyIrTriggered();
  io_.setFillLed(darkEnough && activityDetected);
}

void AppController::startReminder() {
  reminderState_ = common::ReminderState::Reminding;
  confirmStartedMs_ = 0;
  blinkState_ = true;
  io_.setReminderLed(true);
  io_.setVibration(true);
  const common::ErrorCode code = audio_.playTrack(config::kReminderFallbackTrack);
  logIfError("app::Reminder::audio", code);
  common::logInfo("Reminder", "started for " + String(medicineName_));
}

void AppController::stopReminderOutputs() {
  io_.setReminderLed(false);
  io_.setVibration(false);
  blinkState_ = false;
}

bool AppController::isAnyIrTriggered() const {
  return snapshot_.irMorningTriggered || snapshot_.irNoonTriggered || snapshot_.irEveningTriggered;
}

}  // namespace application
