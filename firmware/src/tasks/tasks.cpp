#include "tasks/tasks.h"

#include <Arduino.h>
#include <cstring>

#include "application/pillbox_domain.h"
#include "app_config.h"
#include "common/error_code.h"
#include "network.h"

namespace tasks {

// =============================================
// 全局变量定义 (与 tasks.h 中的 extern 对应)
// =============================================
TaskHandle_t sensorTaskHandle = nullptr;
TaskHandle_t displayTaskHandle = nullptr;
TaskHandle_t ioTaskHandle = nullptr;
TaskHandle_t networkTaskHandle = nullptr;

// 传感器数据队列 (用于任务间通信)
QueueHandle_t sensorQueue = nullptr;

// 全局BSP实例 (各任务共享访问同一硬件)
bsp::Display g_display;
bsp::Sensors g_sensors;
bsp::Io g_io;
bsp::Audio g_audio;

// 传感器数据缓存 (供 displayTask 读取)
SensorData g_currentSensorData = {0};

// MQTT连接标志 (传感器任务等待此标志)
bool g_mqttConnected = false;

// 提醒状态机上下文
ReminderContext g_reminderContext;
DeviceControlState g_deviceControlState;
AlarmScheduleConfig g_alarmScheduleConfig;
MedicineConfig g_medicineConfig;

// =============================================
// 提醒状态机辅助函数
// =============================================
namespace {
bool isCurrentSlotBoxClosed();
const char* getSlotDisplayStringFromSlotId(const char* slotId);
void publishCurrentSnapshotNow();
int getReminderTrackForSlot(const char* slotId);
bool hasReminderTimedOut();
String getOutputModeFlags();
String getAlarmEnabledFlags();
int getNextScheduledAlarmIndex();
const char* getUnexpectedOpenSlotId();
void copyTextField(char* dest, size_t destSize, const char* src, const char* fallback);
void applyDefaultRuntimeConfig();
void resetReminderRuntimeToIdle();
}

const char* getReminderStateString() {
  switch (g_reminderContext.state) {
    case common::ReminderState::Idle:           return "IDLE";
    case common::ReminderState::Reminding:      return "REMIND";
    case common::ReminderState::ConfirmedWaitTake: return "WAIT";
    case common::ReminderState::Taken:         return isCurrentSlotBoxClosed() ? "TAKEN" : "CLOSE";
    case common::ReminderState::Missed:        return "MISSED";
    default:                                    return "UNKNOWN";
  }
}

const char* getReminderStateCode() {
  switch (g_reminderContext.state) {
    case common::ReminderState::Idle: return "idle";
    case common::ReminderState::Reminding: return "reminding";
    case common::ReminderState::ConfirmedWaitTake: return "confirmed";
    case common::ReminderState::Taken: return isCurrentSlotBoxClosed() ? "taken" : "waiting_close";
    case common::ReminderState::Missed: return "missed";
    default: return "unknown";
  }
}

const char* getSlotDisplayString() {
  return getSlotDisplayStringFromSlotId(g_reminderContext.slotId);
}

const DeviceControlState& getDeviceControlState() {
  return g_deviceControlState;
}

const AlarmScheduleConfig& getAlarmScheduleConfig() {
  return g_alarmScheduleConfig;
}

const MedicineConfig& getMedicineConfig() {
  return g_medicineConfig;
}

namespace {
void logIfError(const char* module, common::ErrorCode code) {
  if (code != common::ErrorCode::Ok) {
    common::logError(module, code);
  }
}

uint32_t g_anyBoxOpenStartMs = 0;
bool g_anyBoxOpenAlertActive = false;
char g_anyBoxOpenSlotId[16] = "";
uint32_t g_lastAnyBoxAlertVoiceMs = 0;
uint32_t g_lastReminderTriggerMs = 0;
char g_lastReminderSlotId[16] = "";
constexpr uint32_t kReminderDuplicateGuardMs = 65 * 1000;
bool g_nightAssistLightState = false;

String getOutputModeFlags() {
  const DeviceControlState& control = getDeviceControlState();
  String flags;
  flags.reserve(3);
  flags += control.lightEnabled ? "L" : "-";
  flags += control.vibrationEnabled ? "V" : "-";
  flags += control.voiceEnabled ? "A" : "-";
  return flags;
}

String getAlarmEnabledFlags() {
  String flags;
  flags.reserve(4);
  flags += "A";
  flags += g_alarmScheduleConfig.slot1Enabled ? "1" : "-";
  flags += g_alarmScheduleConfig.slot2Enabled ? "2" : "-";
  flags += g_alarmScheduleConfig.slot3Enabled ? "3" : "-";
  return flags;
}

int getNextScheduledAlarmIndex() {
  time_t now;
  struct tm timeinfo;
  time(&now);
  localtime_r(&now, &timeinfo);

  if (timeinfo.tm_year < 100) {
    return -1;
  }

  const int currentMinuteOfDay = timeinfo.tm_hour * 60 + timeinfo.tm_min;
  const char* alarmTimes[application::pillbox::kSlotCount] = {
      g_alarmScheduleConfig.slot1AlarmTime,
      g_alarmScheduleConfig.slot2AlarmTime,
      g_alarmScheduleConfig.slot3AlarmTime,
  };
  const bool alarmEnabled[application::pillbox::kSlotCount] = {
      g_alarmScheduleConfig.slot1Enabled,
      g_alarmScheduleConfig.slot2Enabled,
      g_alarmScheduleConfig.slot3Enabled,
  };

  int bestIndex = -1;
  int bestDelta = 24 * 60 + 1;
  for (size_t i = 0; i < application::pillbox::kSlotCount; ++i) {
    if (!alarmEnabled[i] || !application::pillbox::isValidAlarmTime(alarmTimes[i])) {
      continue;
    }

    const char* alarmTime = alarmTimes[i];
    const int hour = (alarmTime[0] - '0') * 10 + (alarmTime[1] - '0');
    const int minute = (alarmTime[3] - '0') * 10 + (alarmTime[4] - '0');
    const int targetMinuteOfDay = hour * 60 + minute;
    int delta = targetMinuteOfDay - currentMinuteOfDay;
    if (delta < 0) {
      delta += 24 * 60;
    }

    if (delta < bestDelta) {
      bestDelta = delta;
      bestIndex = static_cast<int>(i);
    }
  }

  return bestIndex;
}

void copyTextField(char* dest, size_t destSize, const char* src, const char* fallback) {
  if (dest == nullptr || destSize == 0) {
    return;
  }

  const char* value = (src && src[0] != '\0') ? src : fallback;
  strncpy(dest, value, destSize - 1);
  dest[destSize - 1] = '\0';
}

void resetReminderRuntimeToIdle() {
  g_reminderContext.state = common::ReminderState::Idle;
  g_reminderContext.reminderStartMs = 0;
  g_reminderContext.confirmStartMs = 0;
  g_reminderContext.boxOpenStartMs = 0;
  g_reminderContext.lastVoicePromptMs = 0;
  g_reminderContext.retryCount = 0;
  g_reminderContext.blinkState = false;
  g_reminderContext.boxCloseAlertActive = false;
}

void applyDefaultRuntimeConfig() {
  g_deviceControlState.lightEnabled = true;
  g_deviceControlState.vibrationEnabled = config::kUseVibrationModule;
  g_deviceControlState.voiceEnabled = config::kUseDfPlayer;

  g_alarmScheduleConfig.slot1Enabled = true;
  g_alarmScheduleConfig.slot2Enabled = true;
  g_alarmScheduleConfig.slot3Enabled = true;
  copyTextField(g_alarmScheduleConfig.slot1AlarmTime, sizeof(g_alarmScheduleConfig.slot1AlarmTime),
                config::kDefaultAlarmTimeSlot1, config::kDefaultAlarmTimeSlot1);
  copyTextField(g_alarmScheduleConfig.slot2AlarmTime, sizeof(g_alarmScheduleConfig.slot2AlarmTime),
                config::kDefaultAlarmTimeSlot2, config::kDefaultAlarmTimeSlot2);
  copyTextField(g_alarmScheduleConfig.slot3AlarmTime, sizeof(g_alarmScheduleConfig.slot3AlarmTime),
                config::kDefaultAlarmTimeSlot3, config::kDefaultAlarmTimeSlot3);

  copyTextField(g_medicineConfig.slot1MedicineName, sizeof(g_medicineConfig.slot1MedicineName),
                config::kMedicineMorning, "Medicine");
  copyTextField(g_medicineConfig.slot2MedicineName, sizeof(g_medicineConfig.slot2MedicineName),
                config::kMedicineNoon, "Medicine");
  copyTextField(g_medicineConfig.slot3MedicineName, sizeof(g_medicineConfig.slot3MedicineName),
                config::kMedicineEvening, "Medicine");

  copyTextField(g_reminderContext.slotId, sizeof(g_reminderContext.slotId),
                application::pillbox::defaultSlotId(),
                application::pillbox::defaultSlotId());
  copyTextField(g_reminderContext.medicineName, sizeof(g_reminderContext.medicineName),
                g_medicineConfig.slot1MedicineName, "Medicine");
  resetReminderRuntimeToIdle();
}

bool isCurrentSlotInfraredTriggered() {
  const bool slotInfraredStates[application::pillbox::kSlotCount] = {
      g_currentSensorData.irMorningTriggered,
      g_currentSensorData.irNoonTriggered,
      g_currentSensorData.irEveningTriggered,
  };
  const int slotIndex = application::pillbox::slotIndexOf(g_reminderContext.slotId);
  if (slotIndex >= 0) {
    return slotInfraredStates[slotIndex];
  }
  return false;
}

bool isCurrentSlotBoxClosed() {
  return isCurrentSlotInfraredTriggered();
}

const char* getAnyOpenSlotId() {
  const bool slotInfraredStates[application::pillbox::kSlotCount] = {
      g_currentSensorData.irMorningTriggered,
      g_currentSensorData.irNoonTriggered,
      g_currentSensorData.irEveningTriggered,
  };

  for (size_t i = 0; i < application::pillbox::kSlotCount; ++i) {
    if (!slotInfraredStates[i]) {
      return application::pillbox::slotIdAt(i);
    }
  }
  return nullptr;
}

const char* getUnexpectedOpenSlotId() {
  if (g_reminderContext.state == common::ReminderState::Idle) {
    return nullptr;
  }

  const char* openSlotId = getAnyOpenSlotId();
  if (openSlotId == nullptr || g_reminderContext.slotId[0] == '\0') {
    return nullptr;
  }

  if (strcmp(openSlotId, g_reminderContext.slotId) == 0) {
    return nullptr;
  }

  return openSlotId;
}

const char* getSlotDisplayStringFromSlotId(const char* slotId) {
  return application::pillbox::slotDisplayLabel(slotId);
}

const char* getMedicineNameFromConfigBySlotId(const char* slotId) {
  const char* medicineNames[application::pillbox::kSlotCount] = {
      g_medicineConfig.slot1MedicineName,
      g_medicineConfig.slot2MedicineName,
      g_medicineConfig.slot3MedicineName,
  };

  const int slotIndex = application::pillbox::slotIndexOf(slotId);
  if (slotIndex >= 0) {
    return medicineNames[slotIndex];
  }
  return medicineNames[0];
}

void updateAnyBoxOpenAlertState() {
  const char* openSlotId = getAnyOpenSlotId();
  if (openSlotId == nullptr) {
    if (g_anyBoxOpenAlertActive) {
      Serial.println("[IO][提示] 药盒已闭合，未闭合报警解除");
      g_anyBoxOpenAlertActive = false;
      g_anyBoxOpenStartMs = 0;
      g_anyBoxOpenSlotId[0] = '\0';
      g_lastAnyBoxAlertVoiceMs = 0;
      publishCurrentSnapshotNow();
      return;
    }
    g_anyBoxOpenStartMs = 0;
    g_anyBoxOpenAlertActive = false;
    g_anyBoxOpenSlotId[0] = '\0';
    g_lastAnyBoxAlertVoiceMs = 0;
    return;
  }

  if (g_anyBoxOpenSlotId[0] == '\0' || strcmp(g_anyBoxOpenSlotId, openSlotId) != 0) {
    strncpy(g_anyBoxOpenSlotId, openSlotId, sizeof(g_anyBoxOpenSlotId) - 1);
    g_anyBoxOpenSlotId[sizeof(g_anyBoxOpenSlotId) - 1] = '\0';
    g_anyBoxOpenStartMs = millis();
    g_anyBoxOpenAlertActive = false;
    return;
  }

  if (!g_anyBoxOpenAlertActive &&
      g_anyBoxOpenStartMs != 0 &&
      millis() - g_anyBoxOpenStartMs >= config::kBoxCloseAlertDelayMs) {
    g_anyBoxOpenAlertActive = true;
    Serial.printf("[IO][警告] %s 号仓持续未闭合，开始本地报警\n",
                  getSlotDisplayStringFromSlotId(g_anyBoxOpenSlotId));
    publishCurrentSnapshotNow();
  }
}

bool shouldAlertCloseBox() {
  return g_anyBoxOpenAlertActive;
}

void syncReminderOutputs() {
  const bool reminderActive = g_reminderContext.state == common::ReminderState::Reminding &&
                              g_reminderContext.blinkState;
  g_io.setReminderLed(reminderActive && g_deviceControlState.lightEnabled);
  g_io.setVibration(reminderActive && g_deviceControlState.vibrationEnabled);
}

void syncBoxCloseAlertOutputs() {
  if (shouldAlertCloseBox()) {
    g_io.setReminderLed(g_deviceControlState.lightEnabled);
    g_io.setVibration(false);
    return;
  }

  if (g_reminderContext.state != common::ReminderState::Reminding) {
    g_io.setReminderLed(false);
    g_io.setVibration(false);
  }
}

void updateNightAssistLight() {
  const bool reminderRelatedState =
      g_reminderContext.state == common::ReminderState::Reminding ||
      g_reminderContext.state == common::ReminderState::ConfirmedWaitTake ||
      (g_reminderContext.state == common::ReminderState::Taken && !isCurrentSlotBoxClosed());
  const bool darkEnough = config::isDarkEnvironment(g_currentSensorData.lightRaw1);
  const bool shouldEnable = reminderRelatedState && darkEnough;

  if (shouldEnable == g_nightAssistLightState) {
    return;
  }

  g_nightAssistLightState = shouldEnable;
  g_io.setFillLed(shouldEnable);

  if (config::kUseFillLight) {
    Serial.printf("[Light][提示] 夜间取药辅助灯%s，当前光敏=%lu，判定=%s%u\n",
                  shouldEnable ? "开启" : "关闭",
                  static_cast<unsigned long>(g_currentSensorData.lightRaw1),
                  config::kLightAdcHigherMeansDarker ? ">" : "<",
                  static_cast<unsigned>(config::kLightThreshold));
  }
}

int getReminderTrackForSlot(const char* slotId) {
  return application::pillbox::reminderTrackForSlot(slotId);
}

bool hasReminderTimedOut() {
  if (g_reminderContext.state == common::ReminderState::Idle ||
      g_reminderContext.state == common::ReminderState::Taken ||
      g_reminderContext.state == common::ReminderState::Missed ||
      g_reminderContext.reminderStartMs == 0) {
    return false;
  }
  return millis() - g_reminderContext.reminderStartMs >= config::kReminderCompletionTimeoutMs;
}

void playReminderVoiceOnce() {
  if (!g_deviceControlState.voiceEnabled) {
    return;
  }
  if (g_audio.isPlaying()) {
    Serial.println("[DFPlayer][提示] 当前语音未播完，顺延本次提醒播报");
    g_reminderContext.lastVoicePromptMs = millis();
    return;
  }
  const int track = getReminderTrackForSlot(g_reminderContext.slotId);
  const common::ErrorCode code = g_audio.playTrack(track);
  if (code != common::ErrorCode::Ok) {
    logIfError("triggerReminder::playTrack", code);
    return;
  }
  g_reminderContext.lastVoicePromptMs = millis();
}

void playTakenCloseBoxVoiceOnce() {
  if (!g_deviceControlState.voiceEnabled) {
    return;
  }
  if (g_audio.isPlaying()) {
    Serial.println("[DFPlayer][提示] 当前语音未播完，顺延本次关仓提示");
    g_reminderContext.lastVoicePromptMs = millis();
    return;
  }
  const common::ErrorCode code = g_audio.playTrack(config::kTakenCloseBoxTrack);
  if (code != common::ErrorCode::Ok) {
    logIfError("takenCloseBox::playTrack", code);
    return;
  }
  g_reminderContext.lastVoicePromptMs = millis();
}

void playCloseBoxVoiceOnce() {
  if (!g_deviceControlState.voiceEnabled) {
    return;
  }
  if (g_audio.isPlaying()) {
    Serial.println("[DFPlayer][提示] 当前语音未播完，顺延本次关闭药仓提示");
    g_reminderContext.lastVoicePromptMs = millis();
    return;
  }
  const common::ErrorCode code = g_audio.playTrack(config::kBoxOpenAlertTrack);
  if (code != common::ErrorCode::Ok) {
    logIfError("closeBox::playTrack", code);
    return;
  }
  g_reminderContext.lastVoicePromptMs = millis();
}

void playAnyBoxAlertVoiceOnce() {
  if (!g_deviceControlState.voiceEnabled) {
    return;
  }
  if (g_audio.isPlaying()) {
    Serial.println("[DFPlayer][提示] 当前语音未播完，顺延本次未闭合告警提示");
    g_lastAnyBoxAlertVoiceMs = millis();
    return;
  }
  const common::ErrorCode code = g_audio.playTrack(config::kBoxOpenAlertTrack);
  if (code != common::ErrorCode::Ok) {
    logIfError("anyBoxAlert::playTrack", code);
    return;
  }
  g_lastAnyBoxAlertVoiceMs = millis();
}
}  // namespace

bool getBoxOpenAlertActive() {
  return g_anyBoxOpenAlertActive;
}

const char* getBoxOpenAlertSlotId() {
  return g_anyBoxOpenSlotId;
}

const char* getMedicineNameForSlot(const char* slotId) {
  return getMedicineNameFromConfigBySlotId(slotId);
}

bool updateAlarmSchedule(const char* slot1AlarmTime,
                         bool slot1Enabled,
                         const char* slot2AlarmTime,
                         bool slot2Enabled,
                         const char* slot3AlarmTime,
                         bool slot3Enabled) {
  if (!application::pillbox::isValidAlarmTime(slot1AlarmTime) ||
      !application::pillbox::isValidAlarmTime(slot2AlarmTime) ||
      !application::pillbox::isValidAlarmTime(slot3AlarmTime)) {
    Serial.println("[Alarm][失败] 闹钟时间格式无效，应为 HH:MM");
    return false;
  }

  strncpy(g_alarmScheduleConfig.slot1AlarmTime, slot1AlarmTime,
          sizeof(g_alarmScheduleConfig.slot1AlarmTime) - 1);
  g_alarmScheduleConfig.slot1AlarmTime[sizeof(g_alarmScheduleConfig.slot1AlarmTime) - 1] = '\0';

  strncpy(g_alarmScheduleConfig.slot2AlarmTime, slot2AlarmTime,
          sizeof(g_alarmScheduleConfig.slot2AlarmTime) - 1);
  g_alarmScheduleConfig.slot2AlarmTime[sizeof(g_alarmScheduleConfig.slot2AlarmTime) - 1] = '\0';

  strncpy(g_alarmScheduleConfig.slot3AlarmTime, slot3AlarmTime,
          sizeof(g_alarmScheduleConfig.slot3AlarmTime) - 1);
  g_alarmScheduleConfig.slot3AlarmTime[sizeof(g_alarmScheduleConfig.slot3AlarmTime) - 1] = '\0';
  g_alarmScheduleConfig.slot1Enabled = slot1Enabled;
  g_alarmScheduleConfig.slot2Enabled = slot2Enabled;
  g_alarmScheduleConfig.slot3Enabled = slot3Enabled;

  Serial.printf("[Alarm][成功] 更新闹钟: 1=%s(%d) 2=%s(%d) 3=%s(%d)\n",
                g_alarmScheduleConfig.slot1AlarmTime,
                g_alarmScheduleConfig.slot1Enabled,
                g_alarmScheduleConfig.slot2AlarmTime,
                g_alarmScheduleConfig.slot2Enabled,
                g_alarmScheduleConfig.slot3AlarmTime,
                g_alarmScheduleConfig.slot3Enabled);
  return true;
}

bool updateMedicineConfig(const char* slot1MedicineName,
                          const char* slot2MedicineName,
                          const char* slot3MedicineName) {
  copyTextField(g_medicineConfig.slot1MedicineName, sizeof(g_medicineConfig.slot1MedicineName),
                slot1MedicineName, "Medicine");
  copyTextField(g_medicineConfig.slot2MedicineName, sizeof(g_medicineConfig.slot2MedicineName),
                slot2MedicineName, "Medicine");
  copyTextField(g_medicineConfig.slot3MedicineName, sizeof(g_medicineConfig.slot3MedicineName),
                slot3MedicineName, "Medicine");

  Serial.printf("[Medicine][成功] 更新药名: 1=%s 2=%s 3=%s\n",
                g_medicineConfig.slot1MedicineName,
                g_medicineConfig.slot2MedicineName,
                g_medicineConfig.slot3MedicineName);
  return true;
}

namespace {
void publishCurrentSnapshotNow() {
  if (!g_mqttConnected) {
    return;
  }

  network::publishData(g_currentSensorData.temperatureC,
                       g_currentSensorData.humidityPct,
                       g_currentSensorData.lightRaw1,
                       getReminderStateCode(),
                       g_reminderContext.slotId,
                       g_reminderContext.medicineName,
                       g_reminderContext.retryCount,
                       g_currentSensorData.irMorningTriggered,
                       g_currentSensorData.irNoonTriggered,
                       g_currentSensorData.irEveningTriggered,
                       getBoxOpenAlertActive(),
                       getBoxOpenAlertSlotId());
}
}

bool triggerReminder(const char* slotId, const char* medicineName) {
  if (slotId != nullptr &&
      slotId[0] != '\0' &&
      strcmp(g_lastReminderSlotId, slotId) == 0 &&
      g_lastReminderTriggerMs != 0 &&
      millis() - g_lastReminderTriggerMs < kReminderDuplicateGuardMs) {
    Serial.printf("[Reminder][警告] %s 号仓在 %lu 秒内重复触发，已忽略\n",
                  getSlotDisplayStringFromSlotId(slotId),
                  static_cast<unsigned long>((millis() - g_lastReminderTriggerMs) / 1000));
    return false;
  }

  if (g_reminderContext.state != common::ReminderState::Idle) {
    Serial.printf("[Reminder][提示] 当前已有提醒进行中，忽略新的触发\n");
    return false;
  }

  g_reminderContext.state = common::ReminderState::Reminding;
  strncpy(g_reminderContext.slotId, slotId, sizeof(g_reminderContext.slotId) - 1);
  g_reminderContext.slotId[sizeof(g_reminderContext.slotId) - 1] = '\0';
  strncpy(g_reminderContext.medicineName, medicineName, sizeof(g_reminderContext.medicineName) - 1);
  g_reminderContext.medicineName[sizeof(g_reminderContext.medicineName) - 1] = '\0';
  g_reminderContext.reminderStartMs = millis();
  g_reminderContext.retryCount = 0;
  g_reminderContext.boxOpenStartMs = 0;
  g_reminderContext.boxCloseAlertActive = false;
  g_reminderContext.lastVoicePromptMs = 0;
  g_lastReminderTriggerMs = millis();
  strncpy(g_lastReminderSlotId, slotId, sizeof(g_lastReminderSlotId) - 1);
  g_lastReminderSlotId[sizeof(g_lastReminderSlotId) - 1] = '\0';

  Serial.printf("[Reminder][关键] 提醒已开始：%s (%s)\n",
                g_reminderContext.medicineName,
                g_reminderContext.slotId);

  // 启动提醒输出 (LED闪烁、震动、语音)
  g_reminderContext.blinkState = true;
  syncReminderOutputs();
  updateNightAssistLight();
  playReminderVoiceOnce();

  // 上报事件到云端
  if (g_mqttConnected) {
    network::publishReminderEvent(g_reminderContext.slotId,
                                  g_reminderContext.medicineName,
                                  "reminding", 0, false, false);
  }
  publishCurrentSnapshotNow();
  return true;
}

void stopReminderOutputs() {
  g_reminderContext.blinkState = false;
  syncReminderOutputs();
  updateNightAssistLight();
}

void finishReminderAsMissed() {
  Serial.println("[Reminder][关键] 1 分钟内未开仓取药，记为未取药，本次提醒结束");
  stopReminderOutputs();
  g_reminderContext.state = common::ReminderState::Missed;

  if (g_mqttConnected) {
    network::publishReminderEvent(g_reminderContext.slotId,
                                  g_reminderContext.medicineName,
                                  "missed", g_reminderContext.retryCount,
                                  false, false);
  }

  publishCurrentSnapshotNow();

  // 自动回到空闲，保证后续闹钟还能继续触发。
  resetReminderRuntimeToIdle();
  updateNightAssistLight();
  syncBoxCloseAlertOutputs();
  publishCurrentSnapshotNow();
}

void updateDeviceControl(bool lightEnabled, bool vibrationEnabled, bool voiceEnabled) {
  g_deviceControlState.lightEnabled = lightEnabled;
  g_deviceControlState.vibrationEnabled = vibrationEnabled && config::kUseVibrationModule;
  g_deviceControlState.voiceEnabled = voiceEnabled && config::kUseDfPlayer;
  syncReminderOutputs();
}

// =============================================
// 传感器任务 (核心0)
// =============================================
// 职责: 按配置周期读取一次传感器数据
//       1. 等待 MQTT 连接成功
//       2. 读取 DHT11 (温度/湿度)
//       3. 读取光感ADC (光照强度)
//       4. 读取红外传感器状态
//       5. 通过队列发送给 displayTask
// 注意: MQTT未连接前，任务会一直等待，不读取数据
void sensorTask(void* param) {
  (void)param;
  Serial.println("[Sensor] Task started");

  while (true) {
    vTaskDelay(pdMS_TO_TICKS(config::kSensorReadIntervalMs));

    // 读取传感器 (调用底层BSP)
    common::SensorSnapshot snapshot;
    const common::ErrorCode code = g_sensors.read(&snapshot);

    if (code == common::ErrorCode::Ok) {
      // 更新缓存数据 (供 displayTask 读取)
      g_currentSensorData.temperatureC = snapshot.temperatureC;
      g_currentSensorData.humidityPct = snapshot.humidityPct;
      g_currentSensorData.lightRaw1 = snapshot.lightRaw1;
      // lightRaw2 已优化掉
      g_currentSensorData.irMorningTriggered = snapshot.irMorningTriggered;
      g_currentSensorData.irNoonTriggered = snapshot.irNoonTriggered;
      g_currentSensorData.irEveningTriggered = snapshot.irEveningTriggered;

      // 发送数据到队列
      SensorData data = g_currentSensorData;
      xQueueSend(sensorQueue, &data, 0);

      // 串口日志输出
      Serial.printf("[Sensor] T:%.1fC H:%d%% L1:%u IR:%d%d%d\n",
                    snapshot.temperatureC,
                    (int)snapshot.humidityPct,
                    snapshot.lightRaw1,
                    snapshot.irMorningTriggered,
                    snapshot.irNoonTriggered,
                    snapshot.irEveningTriggered);
    } else {
      logIfError("sensorTask::read", code);
    }
  }
}

// =============================================
// 显示任务 (核心0)
// =============================================
// 职责: 每1秒从队列接收传感器数据，刷新OLED屏幕
// 注意: 与 sensorTask 同一核心，错开执行时间(每2秒交错)
//       实际项目建议 sensor 降低频率 或 移到核心1
void displayTask(void* param) {
  (void)param;
  Serial.println("[Display] Task started");

  // 等待传感器任务先初始化完成
  vTaskDelay(pdMS_TO_TICKS(500));

  while (true) {
    // 1秒周期刷新OLED
    vTaskDelay(pdMS_TO_TICKS(1000));

    if (!g_display.isReady()) {
      continue;  // OLED未就绪，跳过本次
    }

    // 构建显示内容 (英文)
    // 第一行: 网络状态优先，温湿度次之
    String line1;
    String line2;
    String line3;
    String line4;

    // 根据连接状态决定显示内容
    switch (network::getConnectionState()) {
      case network::ConnectionState::kDisconnected:
        line1 = "Net: Disconnected";
        line2 = "Check WiFi";
        line3 = "";
        line4 = "";
        break;
      case network::ConnectionState::kWifiConnecting:
        line1 = "WiFi: Connecting";
        line2 = "Please wait...";
        line3 = "";
        line4 = "";
        break;
      case network::ConnectionState::kWifiConnected:
        line1 = "WiFi: OK";
        line2 = "Sync NTP...";
        line3 = "";
        line4 = "";
        break;
      case network::ConnectionState::kMqttConnecting:
        line1 = "WiFi: OK";
        line2 = "MQTT: Connecting";
        line3 = "";
        line4 = "";
        break;
      case network::ConnectionState::kMqttConnected:
        // 连接成功，显示正常页面
        line1 = String(network::getDateTimeStr()) + "\t" + getAlarmEnabledFlags();
        line2 = "T:" + String(g_currentSensorData.temperatureC, 1) + "C H:" +
                String(g_currentSensorData.humidityPct, 0) + "%\t" + getOutputModeFlags();
        // 显示提醒状态
        if (g_reminderContext.state == common::ReminderState::Idle) {
          const int nextAlarmIndex = getNextScheduledAlarmIndex();
          if (nextAlarmIndex >= 0) {
            const char* nextSlotId = application::pillbox::slotIdAt(static_cast<size_t>(nextAlarmIndex));
            String medicine = String(getMedicineNameForSlot(nextSlotId));
            if (medicine.length() > 12) {
              medicine = medicine.substring(0, 12);
            }
            line3 = "Next:" + medicine;
          } else {
            line3 = "Next: --";
          }
          line4 = shouldAlertCloseBox()
                      ? "Close:" + String(getSlotDisplayStringFromSlotId(g_anyBoxOpenSlotId))
                      : "";
        } else {
          String medicine = String(g_reminderContext.medicineName);
          if (medicine.length() > 10) {
            medicine = medicine.substring(0, 10);
          }

          line3 = "Take:S" + String(getSlotDisplayString()) + " " + medicine;

          const char* unexpectedOpenSlotId = getUnexpectedOpenSlotId();
          if (unexpectedOpenSlotId != nullptr) {
            line4 = "Wrong:S" + String(getSlotDisplayStringFromSlotId(unexpectedOpenSlotId)) + " close";
          } else if (shouldAlertCloseBox()) {
            line4 = "Close:S" + String(getSlotDisplayStringFromSlotId(g_anyBoxOpenSlotId));
          } else if (g_reminderContext.state == common::ReminderState::Taken) {
            line4 = "Taken:" + String(getReminderStateString());
          } else {
            line4 = "State:" + String(getReminderStateString());
          }
        }
        break;
      case network::ConnectionState::kFailed:
        line1 = "Net: Failed";
        line2 = "Check WiFi/Token";
        line3 = "";
        line4 = "";
        break;
    }

    g_display.showLines(line1, line2, line3, line4);
  }
}

// =============================================
// IO任务 (核心1) - 提醒状态机
// =============================================
// 职责: 高频率轮询IO状态，管理提醒状态机
//       1. 每50ms读取按钮状态 (消抖处理)
//       2. 检测到按钮按下 → 确认提醒
//       3. 控制LED/振动/语音提醒输出
//       4. 检测红外传感器判断取药
//       5. 处理超时重试逻辑
void ioTask(void* param) {
  (void)param;
  Serial.println("[IO] Task started");

  // 按钮状态 (消抖后会更新 pressedEvent)
  common::ButtonState buttonState{};
  uint32_t blinkMs = 0;
  uint32_t lastSensorReadMs = 0;
  uint32_t lastAlarmCheckMs = 0;
  int lastAlarmDayOfYear[3] = {-1, -1, -1};
  int lastAlarmMinuteOfDay[3] = {-1, -1, -1};

  while (true) {
    // 50ms周期 = 20Hz轮询频率
    vTaskDelay(pdMS_TO_TICKS(50));

    // 更新按钮状态 (BSP层做消抖)
    const common::ErrorCode code = g_io.updateButton(&buttonState);
    if (code != common::ErrorCode::Ok) {
      logIfError("ioTask::updateButton", code);
    }

    g_audio.update();

    // 每200ms读取一次传感器
    if (millis() - lastSensorReadMs >= 200) {
      lastSensorReadMs = millis();
      common::SensorSnapshot snapshot;
      if (g_sensors.read(&snapshot) == common::ErrorCode::Ok) {
        // 更新全局传感器数据
        g_currentSensorData.lightRaw1 = snapshot.lightRaw1;
        g_currentSensorData.irMorningTriggered = snapshot.irMorningTriggered;
        g_currentSensorData.irNoonTriggered = snapshot.irNoonTriggered;
        g_currentSensorData.irEveningTriggered = snapshot.irEveningTriggered;
        updateNightAssistLight();
      }
    }

    if (millis() - lastAlarmCheckMs >= 1000) {
      lastAlarmCheckMs = millis();
      time_t now;
      struct tm timeinfo;
      time(&now);
      localtime_r(&now, &timeinfo);

      if (timeinfo.tm_year >= 100 && g_reminderContext.state == common::ReminderState::Idle) {
        const int minuteOfDay = timeinfo.tm_hour * 60 + timeinfo.tm_min;
        const int dayOfYear = timeinfo.tm_yday;
        const char* alarmTimes[3] = {
            g_alarmScheduleConfig.slot1AlarmTime,
            g_alarmScheduleConfig.slot2AlarmTime,
            g_alarmScheduleConfig.slot3AlarmTime,
        };
        const bool alarmEnabled[3] = {
            g_alarmScheduleConfig.slot1Enabled,
            g_alarmScheduleConfig.slot2Enabled,
            g_alarmScheduleConfig.slot3Enabled,
        };
        const char* alarmSlots[3] = {
            application::pillbox::slotIdAt(0),
            application::pillbox::slotIdAt(1),
            application::pillbox::slotIdAt(2),
        };

        for (int i = 0; i < 3; ++i) {
          if (!alarmEnabled[i]) {
            continue;
          }

          const char* alarmTime = alarmTimes[i];
          const int hour = (alarmTime[0] - '0') * 10 + (alarmTime[1] - '0');
          const int minute = (alarmTime[3] - '0') * 10 + (alarmTime[4] - '0');
          const int targetMinuteOfDay = hour * 60 + minute;

          if (targetMinuteOfDay != minuteOfDay) {
            continue;
          }

          if (lastAlarmDayOfYear[i] == dayOfYear &&
              lastAlarmMinuteOfDay[i] == minuteOfDay) {
            continue;
          }

          lastAlarmDayOfYear[i] = dayOfYear;
          lastAlarmMinuteOfDay[i] = minuteOfDay;

          Serial.printf("[Alarm][关键] 到点触发: %s (%s)\n",
                        alarmSlots[i], alarmTime);
          triggerReminder(alarmSlots[i], getMedicineNameForSlot(alarmSlots[i]));
        }
      }
    }

    updateAnyBoxOpenAlertState();
    if (shouldAlertCloseBox()) {
      syncBoxCloseAlertOutputs();
      if (millis() - g_lastAnyBoxAlertVoiceMs >= config::kCloseBoxVoiceRepeatMs) {
        Serial.println("[IO][警告] 未闭合告警语音提醒");
        playAnyBoxAlertVoiceOnce();
      }
    }

    if (hasReminderTimedOut()) {
      finishReminderAsMissed();
      continue;
    }

    // 提醒状态机
    switch (g_reminderContext.state) {
      case common::ReminderState::Idle: {
        if (config::kAppMode != config::AppMode::LocalReminderDemo) {
          break;
        }

        // 空闲状态 - 演示模式自动触发提醒
        static uint32_t lastDemoTriggerMs = 0;
        static uint8_t demoSlotIndex = 0;  // 0=morning, 1=noon, 2=evening

        // 获取当前药仓信息
        const char* demoSlots[] = {
            application::pillbox::slotIdAt(0),
            application::pillbox::slotIdAt(1),
            application::pillbox::slotIdAt(2),
        };
        // 启动后首次触发延迟
        uint32_t elapsed = millis();
        if (lastDemoTriggerMs == 0) {
          lastDemoTriggerMs = elapsed;
        }

        // 检查是否需要触发下一个提醒
        uint32_t triggerDelay = (demoSlotIndex == 0) ?
            config::kDemoFirstReminderDelayMs : config::kDemoReminderIntervalMs;

        if (elapsed - lastDemoTriggerMs >= triggerDelay) {
          const char* slotId = demoSlots[demoSlotIndex];
          const char* medicineName = getMedicineNameForSlot(slotId);

          Serial.printf("[IO] Demo trigger: %s (%s)\n", medicineName, slotId);
          triggerReminder(slotId, medicineName);

          // 移动到下一个药仓
          demoSlotIndex = (demoSlotIndex + 1) % 3;
          lastDemoTriggerMs = elapsed;
        }
        break;
      }

      case common::ReminderState::Reminding: {
        // 提醒中 - LED闪烁、震动
        if (millis() - blinkMs >= config::kBlinkIntervalMs) {
          blinkMs = millis();
          g_reminderContext.blinkState = !g_reminderContext.blinkState;
          syncReminderOutputs();
        }

        if (millis() - g_reminderContext.lastVoicePromptMs >= config::kReminderVoiceRepeatMs) {
          Serial.println("[Reminder][提示] 未确认，重复语音提醒");
          playReminderVoiceOnce();
        }

        // 按钮按下 -> 确认提醒
        if (buttonState.pressedEvent) {
          Serial.println("[IO][关键] 已确认提醒");
          stopReminderOutputs();
          g_reminderContext.state = common::ReminderState::ConfirmedWaitTake;
          g_reminderContext.confirmStartMs = millis();
          g_reminderContext.lastVoicePromptMs = 0;
          updateNightAssistLight();

          // 上报确认事件
          if (g_mqttConnected) {
            network::publishReminderEvent(g_reminderContext.slotId,
                                         g_reminderContext.medicineName,
                                         "confirmed", g_reminderContext.retryCount,
                                         true, false);
          }
          publishCurrentSnapshotNow();
        }
        break;
      }

      case common::ReminderState::ConfirmedWaitTake: {
        // 已确认等待取药:
        // 不再做自动二次提醒，直到目标药仓红外检测到开盖/取药。
        const bool slotInfraredTriggered = isCurrentSlotInfraredTriggered();
        const char* unexpectedOpenSlotId = getUnexpectedOpenSlotId();
        bool touchTaken = false;

        if (config::kUseTouchAsTaken && buttonState.pressedEvent) {
          touchTaken = true;
          Serial.println("[IO][关键] 触摸确认代替取药");
        }

        // Current IR modules stay triggered while the box is closed,
        // and become untriggered after opening/taking. Therefore, a
        // transition to "not triggered" is treated as taking medicine.
        const bool medicineTakenDetected = (!slotInfraredTriggered) || touchTaken;

        if (unexpectedOpenSlotId != nullptr) {
          // 开错仓时不算取药，也不恢复为重复提醒。
          // 用户需要先关闭错误打开的仓门，目标仓仍保持待取药。
          g_reminderContext.confirmStartMs = millis();
          if (millis() - g_reminderContext.lastVoicePromptMs >= config::kCloseBoxVoiceRepeatMs) {
            Serial.printf("[IO][警告] 开错药仓：当前应取 %s 号仓，已打开 %s 号仓\n",
                          getSlotDisplayString(),
                          getSlotDisplayStringFromSlotId(unexpectedOpenSlotId));
            playReminderVoiceOnce();
          }
        } else if (medicineTakenDetected) {
          // 取药完成
          Serial.println("[IO][关键] 已检测到取药");
          g_reminderContext.state = common::ReminderState::Taken;
          stopReminderOutputs();
          g_reminderContext.lastVoicePromptMs = 0;
          updateNightAssistLight();
          syncBoxCloseAlertOutputs();
          playTakenCloseBoxVoiceOnce();

          // 上报完成事件
          if (g_mqttConnected) {
            network::publishReminderEvent(g_reminderContext.slotId,
                                         g_reminderContext.medicineName,
                                         "taken", g_reminderContext.retryCount,
                                         true, true);
          }
          publishCurrentSnapshotNow();

        } else if (millis() - g_reminderContext.confirmStartMs >= config::kConfirmTimeoutMs) {
          Serial.println("[IO][关键] 确认后 10 秒未开仓，恢复提醒");
          ++g_reminderContext.retryCount;
          g_reminderContext.state = common::ReminderState::Reminding;
          blinkMs = millis();
          g_reminderContext.blinkState = true;
          g_reminderContext.lastVoicePromptMs = 0;
          syncReminderOutputs();
          updateNightAssistLight();
          playReminderVoiceOnce();

          if (g_mqttConnected) {
            network::publishReminderEvent(g_reminderContext.slotId,
                                         g_reminderContext.medicineName,
                                         "reminding", g_reminderContext.retryCount,
                                         false, false);
          }
          publishCurrentSnapshotNow();
        }
        break;
      }

      case common::ReminderState::Taken:
      case common::ReminderState::Missed: {
        syncBoxCloseAlertOutputs();
        if (g_reminderContext.state == common::ReminderState::Taken) {
          if (isCurrentSlotBoxClosed()) {
            Serial.println("[IO][提示] 药盒已关闭，本次提醒自动结束");
            resetReminderRuntimeToIdle();
            updateNightAssistLight();
            syncBoxCloseAlertOutputs();
            publishCurrentSnapshotNow();
          }
          break;
        }

        if (buttonState.pressedEvent) {
          if (!shouldAlertCloseBox() && isCurrentSlotBoxClosed()) {
            Serial.println("[IO][提示] 药盒已关闭，状态重置为空闲");
            resetReminderRuntimeToIdle();
            updateNightAssistLight();
            syncBoxCloseAlertOutputs();
            publishCurrentSnapshotNow();
          } else {
            Serial.println("[IO][警告] 药盒未关闭，禁止复位为空闲");
          }
        }
        break;
      }
    }
  }
}

// =============================================
// 网络任务 (核心1)
// =============================================
// 职责: WiFi连接 + MQTT保活 + 数据上报
//       1. WiFi 连接 (一次性)
//       2. 持续尝试 MQTT 连接，直到成功
//       3. MQTT 心跳保持
//       4. 上报传感器数据到 OneNET (每60秒)
// 注意: 高优先级，确保传输不被阻塞
void networkTask(void* param) {
  (void)param;
  Serial.println("[Network][提示] 网络任务启动");

  // 等待其他任务先初始化
  vTaskDelay(pdMS_TO_TICKS(1000));

  // ----------------------------------------------------
  // 第一步: WiFi 连接 (一次性)
  // ----------------------------------------------------
  network::init();

  // ----------------------------------------------------
  // 第二步: 持续尝试 MQTT 连接，直到成功
  // ----------------------------------------------------
  while (!network::isConnected()) {
    Serial.println("[Network][提示] 等待 MQTT 连接成功");
    vTaskDelay(pdMS_TO_TICKS(3000));  // 每3秒重试一次
  }

  // MQTT 连接成功，更新标志
  g_mqttConnected = true;
  Serial.println("[Network][成功] MQTT 已连接");
  const DeviceControlState& initialControl = getDeviceControlState();
  network::publishDeviceState(initialControl.lightEnabled,
                              initialControl.vibrationEnabled,
                              initialControl.voiceEnabled);
  network::publishData(g_currentSensorData.temperatureC,
                       g_currentSensorData.humidityPct,
                       g_currentSensorData.lightRaw1,
                       getReminderStateCode(),
                       g_reminderContext.slotId,
                       g_reminderContext.medicineName,
                       g_reminderContext.retryCount,
                       g_currentSensorData.irMorningTriggered,
                       g_currentSensorData.irNoonTriggered,
                       g_currentSensorData.irEveningTriggered,
                       getBoxOpenAlertActive(),
                       getBoxOpenAlertSlotId());

  // ----------------------------------------------------
  // 第三步: MQTT 心跳 + 数据上报
  // ----------------------------------------------------
  uint32_t lastPublishMs = millis();
  constexpr uint32_t kPublishIntervalMs = 60000;  // 每60秒上报一次

  while (true) {
    // 保持 MQTT 连接 (非阻塞)
    network::loop();

    // 检查 MQTT 连接状态
    bool mqttConnected = network::isConnected();
    if (mqttConnected != g_mqttConnected) {
      g_mqttConnected = mqttConnected;
      if (!mqttConnected) {
        Serial.println("[Network][失败] MQTT 已断开");
      } else {
        Serial.println("[Network][成功] MQTT 已重连");
        const DeviceControlState& control = getDeviceControlState();
        network::publishDeviceState(control.lightEnabled,
                                    control.vibrationEnabled,
                                    control.voiceEnabled);
      }
    }

    // 上报传感器数据 (每60秒一次)
    if (g_mqttConnected && (millis() - lastPublishMs > kPublishIntervalMs)) {
      lastPublishMs = millis();
      network::publishData(g_currentSensorData.temperatureC,
                           g_currentSensorData.humidityPct,
                           g_currentSensorData.lightRaw1,
                           getReminderStateCode(),
                           g_reminderContext.slotId,
                           g_reminderContext.medicineName,
                           g_reminderContext.retryCount,
                           g_currentSensorData.irMorningTriggered,
                           g_currentSensorData.irNoonTriggered,
                           g_currentSensorData.irEveningTriggered,
                           getBoxOpenAlertActive(),
                           getBoxOpenAlertSlotId());
      Serial.println("[Network][成功] 周期属性已上报到 OneNET");
    }

    // 每2秒检查一次
    vTaskDelay(pdMS_TO_TICKS(2000));
  }
}

// =============================================
// 初始化入口
// =============================================
// 在 main.cpp setup() 中调用
// 执行顺序:
//   1. 初始化所有BSP硬件 (IO/显示/传感器/音频)
//   2. 创建任务间队列
//   3. 创建并启动所有FreeRTOS任务
void initAllTasks() {
  Serial.println("[Tasks] Initializing BSP hardware...");
  applyDefaultRuntimeConfig();

  // 初始化BSP层 (各模块独立初始化)
  common::ErrorCode code = g_io.init();
  logIfError("bsp::Io::init", code);

  code = g_display.init();
  logIfError("bsp::Display::init", code);

  code = g_sensors.init();
  logIfError("bsp::Sensors::init", code);

  code = g_audio.init();
  logIfError("bsp::Audio::init", code);

  // ----------------------------------------------------
  // 创建队列 (任务间通信核心)
  // 参数: 队列长度, 每个元素大小(字节)
  // 长度为2，允许最多缓存2组传感器数据
  // ----------------------------------------------------
  sensorQueue = xQueueCreate(2, sizeof(SensorData));
  if (sensorQueue == nullptr) {
    Serial.println("[Tasks] ERROR: Failed to create sensorQueue");
    return;
  }
  Serial.println("[Tasks] Queue created");

  // ----------------------------------------------------
  // 创建FreeRTOS任务
  // xTaskCreatePinnedToCore 参数:
  //   1. 任务函数 (必须是 void func(void*))
  //   2. 任务名称 (用于调试)
  //   3. 栈大小 (字, 4096=4KB)
  //   4. 参数指针 (通常为nullptr)
  //   5. 优先级 (数值越高越优先)
  //   6. 任务句柄 (输出)
  //   7. 运行核心 (0或1)
  // ----------------------------------------------------

  // 传感器任务 - 低优先级，核心0
  xTaskCreatePinnedToCore(
      sensorTask,
      "Sensor",           // 任务名
      kStackSizeSmall,    // 4KB栈
      nullptr,            // 无参数
      kPriorityLow,       // 低优先级
      &sensorTaskHandle,  // 句柄输出
      0);                 // 核心0

  // 显示任务 - 低优先级，核心0
  xTaskCreatePinnedToCore(
      displayTask,
      "Display",
      kStackSizeSmall,
      nullptr,
      kPriorityLow,
      &displayTaskHandle,
      0);

  // IO任务 - 中优先级，核心1
  // 核心1专门用于实时IO，不会被传感器阻塞
  xTaskCreatePinnedToCore(
      ioTask,
      "IO",
      kStackSizeSmall,
      nullptr,
      kPriorityMedium,
      &ioTaskHandle,
      1);

  // 网络任务 - 高优先级，核心1
  // WiFi/MQTT 需要及时处理，不被 IO 阻塞
  xTaskCreatePinnedToCore(
      networkTask,
      "Network",
      kStackSizeMedium,  // 网络任务需要较大栈空间
      nullptr,
      kPriorityHigh,
      &networkTaskHandle,
      1);

  Serial.println("[Tasks] All tasks started successfully");
}

}  // namespace tasks
