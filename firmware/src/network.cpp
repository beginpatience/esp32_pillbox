#include "network.h"

#include <Arduino.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <cstring>
#include <time.h>

#include "application/pillbox_domain.h"
#include "app_config.h"
#include "tasks/tasks.h"

namespace {

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);

network::ConnectionState g_connectionState = network::ConnectionState::kDisconnected;

uint32_t g_lastReconnectAttempt = 0;
constexpr uint32_t kReconnectIntervalMs = 5000;
constexpr uint16_t kMqttBufferSize = 1024;

const char* getMqttClientId() {
  return network::kDeviceId;
}

const char* mqttStateToString(int state) {
  switch (state) {
    case MQTT_CONNECTION_TIMEOUT:
      return "Connection timeout";
    case MQTT_CONNECTION_LOST:
      return "Connection lost";
    case MQTT_CONNECT_FAILED:
      return "Connect failed";
    case MQTT_DISCONNECTED:
      return "Disconnected";
    case MQTT_CONNECTED:
      return "Connected";
    case MQTT_CONNECT_BAD_PROTOCOL:
      return "Bad protocol";
    case MQTT_CONNECT_BAD_CLIENT_ID:
      return "Bad client id";
    case MQTT_CONNECT_UNAVAILABLE:
      return "Server unavailable";
    case MQTT_CONNECT_BAD_CREDENTIALS:
      return "Bad credentials";
    case MQTT_CONNECT_UNAUTHORIZED:
      return "Unauthorized";
    default:
      return "Unknown";
  }
}

const char* boolToJson(bool value) {
  return value ? "true" : "false";
}

const char* connectionStateToProtocolString() {
  switch (g_connectionState) {
    case network::ConnectionState::kDisconnected:
      return "disconnected";
    case network::ConnectionState::kWifiConnecting:
    case network::ConnectionState::kMqttConnecting:
      return "connecting";
    case network::ConnectionState::kWifiConnected:
      return "wifi_only";
    case network::ConnectionState::kMqttConnected:
      return "connected";
    case network::ConnectionState::kFailed:
      return "failed";
    default:
      return "unknown";
  }
}

enum class TopicKind {
  PropertyPost,
  PropertyPostReply,
  PropertySet,
  PropertySetReply,
};

void buildTopic(TopicKind kind, char* topic, size_t topicSize) {
  const char* suffix = "";
  switch (kind) {
    case TopicKind::PropertyPost:
      suffix = "property/post";
      break;
    case TopicKind::PropertyPostReply:
      suffix = "property/post/reply";
      break;
    case TopicKind::PropertySet:
      suffix = "property/set";
      break;
    case TopicKind::PropertySetReply:
      suffix = "property/set_reply";
      break;
  }

  snprintf(topic, topicSize, "$sys/%s/%s/thing/%s",
           network::kProductId, network::kDeviceId, suffix);
}

void buildSetReplyTopic(char* topic, size_t topicSize) {
  buildTopic(TopicKind::PropertySetReply, topic, topicSize);
}

bool publishToTopic(const char* topic, const char* payload, const char* label) {
  const size_t payloadLen = strlen(payload);
  if (mqttClient.publish(topic, payload)) {
    Serial.printf("[MQTT][成功] %s(len=%u): %s\n", label, static_cast<unsigned>(payloadLen), payload);
    return true;
  }
  Serial.printf("[MQTT][失败] %s failed, payloadLen=%u\n",
                label, static_cast<unsigned>(payloadLen));
  return false;
}

bool publishPropertyPayload(const char* payload, const char* label) {
  char topic[128];
  buildTopic(TopicKind::PropertyPost, topic, sizeof(topic));
  return publishToTopic(topic, payload, label);
}

const char* skipWhitespace(const char* ptr) {
  while (ptr && (*ptr == ' ' || *ptr == '\r' || *ptr == '\n' || *ptr == '\t')) {
    ++ptr;
  }
  return ptr;
}

const char* findJsonValueStart(const char* json, const char* key) {
  char pattern[48];
  snprintf(pattern, sizeof(pattern), "\"%s\"", key);

  const char* keyPtr = strstr(json, pattern);
  if (!keyPtr) {
    return nullptr;
  }

  const char* colon = strchr(keyPtr + strlen(pattern), ':');
  if (!colon) {
    return nullptr;
  }

  const char* value = skipWhitespace(colon + 1);
  if (!value) {
    return nullptr;
  }

  if (*value == '{') {
    const char* objectEnd = strchr(value, '}');
    const char* valueKey = strstr(value, "\"value\"");
    if (valueKey && (!objectEnd || valueKey < objectEnd)) {
      const char* valueColon = strchr(valueKey + 7, ':');
      if (!valueColon) {
        return nullptr;
      }
      value = skipWhitespace(valueColon + 1);
    }
  }

  return value;
}

bool extractStringValue(const char* json, const char* key, char* out, size_t outSize) {
  if (!json || !key || !out || outSize == 0) {
    return false;
  }

  const char* value = findJsonValueStart(json, key);
  if (!value || *value != '"') {
    return false;
  }

  ++value;
  const char* end = strchr(value, '"');
  if (!end) {
    return false;
  }

  size_t len = static_cast<size_t>(end - value);
  if (len >= outSize) {
    len = outSize - 1;
  }
  memcpy(out, value, len);
  out[len] = '\0';
  return true;
}

bool extractBoolValue(const char* json, const char* key, bool* out) {
  if (!json || !key || !out) {
    return false;
  }

  const char* value = findJsonValueStart(json, key);
  if (!value) {
    return false;
  }

  if (*value == '"') {
    ++value;
  }

  if (strncmp(value, "true", 4) == 0 || *value == '1') {
    *out = true;
    return true;
  }
  if (strncmp(value, "false", 5) == 0 || *value == '0') {
    *out = false;
    return true;
  }

  return false;
}

const char* getDefaultMedicineForSlot(const char* slotId) {
  return tasks::getMedicineNameForSlot(slotId);
}

void publishSensorData(float temp, float humi, uint32_t lightRaw,
                       const char* currentStatus, const char* slotId,
                       const char* medicineName, uint8_t retryCount,
                       bool irMorning, bool irNoon, bool irEvening,
                       bool boxOpenAlert, const char* boxOpenSlotId) {
  char payload[768];
  snprintf(payload, sizeof(payload),
           "{\"id\":\"1\",\"params\":{"
           "\"temperature\":{\"value\":%.1f},"
           "\"humidity\":{\"value\":%.0f},"
           "\"light\":{\"value\":%lu},"
           "\"online\":{\"value\":true},"
           "\"currentStatus\":{\"value\":\"%s\"},"
           "\"currentSlotId\":{\"value\":\"%s\"},"
           "\"currentMedicineName\":{\"value\":\"%s\"},"
           "\"retryCount\":{\"value\":%u},"
           "\"irMorning\":{\"value\":%s},"
           "\"irNoon\":{\"value\":%s},"
           "\"irEvening\":{\"value\":%s},"
           "\"boxOpenAlert\":{\"value\":%s},"
           "\"boxOpenSlotId\":{\"value\":\"%s\"},"
           "\"rssi\":{\"value\":%d}"
           "}}",
           temp,
           humi,
           static_cast<unsigned long>(lightRaw),
           currentStatus ? currentStatus : "unknown",
           slotId ? slotId : "",
           medicineName ? medicineName : "",
           retryCount,
           boolToJson(irMorning),
           boolToJson(irNoon),
           boolToJson(irEvening),
           boolToJson(boxOpenAlert),
           boxOpenSlotId ? boxOpenSlotId : "",
           WiFi.RSSI());

  publishPropertyPayload(payload, "Telemetry published");
}

void publishDeviceStateInternal(bool lightEnabled, bool vibrationEnabled, bool voiceEnabled) {
  const tasks::AlarmScheduleConfig& schedule = tasks::getAlarmScheduleConfig();
  const tasks::MedicineConfig& medicines = tasks::getMedicineConfig();
  char payload[768];
  snprintf(payload, sizeof(payload),
           "{\"id\":\"3\",\"params\":{"
           "\"lightEnabled\":{\"value\":%s},"
           "\"vibrationEnabled\":{\"value\":%s},"
           "\"voiceEnabled\":{\"value\":%s},"
           "\"slot1AlarmEnabled\":{\"value\":%s},"
           "\"slot1AlarmTime\":{\"value\":\"%s\"},"
           "\"slot2AlarmEnabled\":{\"value\":%s},"
           "\"slot2AlarmTime\":{\"value\":\"%s\"},"
           "\"slot3AlarmEnabled\":{\"value\":%s},"
           "\"slot3AlarmTime\":{\"value\":\"%s\"},"
           "\"slot1MedicineName\":{\"value\":\"%s\"},"
           "\"slot2MedicineName\":{\"value\":\"%s\"},"
           "\"slot3MedicineName\":{\"value\":\"%s\"},"
           "\"networkStatus\":{\"value\":\"%s\"}"
           "}}",
           boolToJson(lightEnabled),
           boolToJson(vibrationEnabled),
           boolToJson(voiceEnabled),
           boolToJson(schedule.slot1Enabled),
           schedule.slot1AlarmTime,
           boolToJson(schedule.slot2Enabled),
           schedule.slot2AlarmTime,
           boolToJson(schedule.slot3Enabled),
           schedule.slot3AlarmTime,
           medicines.slot1MedicineName,
           medicines.slot2MedicineName,
           medicines.slot3MedicineName,
           connectionStateToProtocolString());

  publishPropertyPayload(payload, "Device state published");
}

void publishReminderEventInternal(const char* slotId, const char* medicineName,
                                  const char* status, int retryCount,
                                  bool confirmed, bool taken) {
  const bool alerting = strcmp(status, "missed") == 0;

  char payload[512];
  snprintf(payload, sizeof(payload),
           "{\"id\":\"2\",\"params\":{"
           "\"reminder_event\":{\"value\":{"
           "\"slotId\":\"%s\","
           "\"medicineName\":\"%s\","
           "\"status\":\"%s\","
           "\"retryCount\":%d,"
           "\"alertLevel\":\"%s\","
           "\"confirmed\":%s,"
           "\"taken\":%s"
           "}}}}",
           slotId ? slotId : "",
           medicineName ? medicineName : "",
           status ? status : "unknown",
           retryCount,
           alerting ? "warning" : "normal",
           boolToJson(confirmed),
           boolToJson(taken));

  publishPropertyPayload(payload, "Reminder event published");
}

void sendSetReply(const char* messageId, int code, const char* message) {
  if (!messageId || messageId[0] == '\0') {
    Serial.println("[MQTT][警告] 跳过 set_reply：未解析到消息 id");
    return;
  }

  char topic[128];
  char payload[256];
  buildSetReplyTopic(topic, sizeof(topic));
  snprintf(payload, sizeof(payload),
           "{\"id\":\"%s\",\"code\":%d,\"message\":\"%s\",\"data\":{}}",
           messageId, code, message);
  Serial.printf("[MQTT][关键] set_reply 主题: %s\n", topic);
  publishToTopic(topic, payload, "Reply sent");
}

void mqttCallback(char* topic, byte* payload, unsigned int length) {
  Serial.printf("[MQTT][关键] 收到消息 Topic=[%s]\n", topic);
  Serial.print("[MQTT][关键] 消息内容: ");
  for (unsigned int i = 0; i < length; ++i) {
    Serial.print(static_cast<char>(payload[i]));
  }
  Serial.println();

  char cmdStr[512];
  const size_t copyLen = (length < sizeof(cmdStr) - 1) ? length : sizeof(cmdStr) - 1;
  memcpy(cmdStr, payload, copyLen);
  cmdStr[copyLen] = '\0';

  char propertySetTopic[128];
  char propertyPostReplyTopic[128];
  buildTopic(TopicKind::PropertySet, propertySetTopic, sizeof(propertySetTopic));
  buildTopic(TopicKind::PropertyPostReply, propertyPostReplyTopic, sizeof(propertyPostReplyTopic));

  if (strcmp(topic, propertyPostReplyTopic) == 0) {
    Serial.println("[MQTT][关键] 收到 OneNET 属性上报响应");
    Serial.printf("[MQTT][关键] property/post/reply: %s\n", cmdStr);
    return;
  }

  if (strcmp(topic, propertySetTopic) != 0) {
    Serial.println("[MQTT][提示] 忽略未处理的 Topic");
    return;
  }

  char messageId[64] = "";
  if (!extractStringValue(cmdStr, "id", messageId, sizeof(messageId))) {
    extractStringValue(cmdStr, "request_id", messageId, sizeof(messageId));
  }
  if (messageId[0] != '\0') {
    Serial.printf("[MQTT][关键] 解析到消息 id: %s\n", messageId);
  } else {
    Serial.println("[MQTT][警告] 未找到消息 id");
  }

  char slotId[32] = "";
  char medicineName[64] = "";
  char command[32] = "";
  char targetSlotId[32] = "";

  const bool hasSlotId = extractStringValue(cmdStr, "slotId", slotId, sizeof(slotId));
  const bool hasMedicineName =
      extractStringValue(cmdStr, "medicineName", medicineName, sizeof(medicineName));
  const bool hasCommand = extractStringValue(cmdStr, "command", command, sizeof(command));
  const bool hasTargetSlotId =
      extractStringValue(cmdStr, "targetSlotId", targetSlotId, sizeof(targetSlotId));
  bool hasEffectiveSlotId = hasSlotId;

  if (!hasSlotId && hasTargetSlotId) {
    strncpy(slotId, targetSlotId, sizeof(slotId) - 1);
    slotId[sizeof(slotId) - 1] = '\0';
    hasEffectiveSlotId = true;
  }
  application::pillbox::normalizeSlotId(slotId, sizeof(slotId));
  if (slotId[0] != '\0') {
    Serial.printf("[MQTT][提示] 当前目标药仓与时段绑定: %s\n", slotId);
  }

  bool triggerTestReminder = false;
  bool hasTriggerFlag = extractBoolValue(cmdStr, "triggerTestReminder", &triggerTestReminder);

  bool lightEnabled = false;
  bool vibrationEnabled = false;
  bool voiceEnabled = false;
  bool slot1AlarmEnabled = false;
  bool slot2AlarmEnabled = false;
  bool slot3AlarmEnabled = false;
  char slot1AlarmTime[8] = "";
  char slot2AlarmTime[8] = "";
  char slot3AlarmTime[8] = "";
  char slot1MedicineName[64] = "";
  char slot2MedicineName[64] = "";
  char slot3MedicineName[64] = "";
  const bool hasLightEnabled = extractBoolValue(cmdStr, "lightEnabled", &lightEnabled);
  const bool hasVibrationEnabled = extractBoolValue(cmdStr, "vibrationEnabled", &vibrationEnabled);
  const bool hasVoiceEnabled = extractBoolValue(cmdStr, "voiceEnabled", &voiceEnabled);
  const bool hasSlot1AlarmEnabled =
      extractBoolValue(cmdStr, "slot1AlarmEnabled", &slot1AlarmEnabled);
  const bool hasSlot2AlarmEnabled =
      extractBoolValue(cmdStr, "slot2AlarmEnabled", &slot2AlarmEnabled);
  const bool hasSlot3AlarmEnabled =
      extractBoolValue(cmdStr, "slot3AlarmEnabled", &slot3AlarmEnabled);
  const bool hasSlot1AlarmTime =
      extractStringValue(cmdStr, "slot1AlarmTime", slot1AlarmTime, sizeof(slot1AlarmTime));
  const bool hasSlot2AlarmTime =
      extractStringValue(cmdStr, "slot2AlarmTime", slot2AlarmTime, sizeof(slot2AlarmTime));
  const bool hasSlot3AlarmTime =
      extractStringValue(cmdStr, "slot3AlarmTime", slot3AlarmTime, sizeof(slot3AlarmTime));
  const bool hasSlot1MedicineName =
      extractStringValue(cmdStr, "slot1MedicineName", slot1MedicineName, sizeof(slot1MedicineName));
  const bool hasSlot2MedicineName =
      extractStringValue(cmdStr, "slot2MedicineName", slot2MedicineName, sizeof(slot2MedicineName));
  const bool hasSlot3MedicineName =
      extractStringValue(cmdStr, "slot3MedicineName", slot3MedicineName, sizeof(slot3MedicineName));

  bool success = false;
  int replyCode = 400;
  const char* replyMessage = "invalid_params";

  if (hasLightEnabled || hasVibrationEnabled || hasVoiceEnabled) {
    const tasks::DeviceControlState& current = tasks::getDeviceControlState();
    tasks::updateDeviceControl(hasLightEnabled ? lightEnabled : current.lightEnabled,
                               hasVibrationEnabled ? vibrationEnabled : current.vibrationEnabled,
                               hasVoiceEnabled ? voiceEnabled : current.voiceEnabled);

    const tasks::DeviceControlState& updated = tasks::getDeviceControlState();
    publishDeviceStateInternal(updated.lightEnabled,
                               updated.vibrationEnabled,
                               updated.voiceEnabled);
    success = true;
    replyCode = 200;
    replyMessage = "success";
  }

  if (hasSlot1AlarmEnabled || hasSlot2AlarmEnabled || hasSlot3AlarmEnabled ||
      hasSlot1AlarmTime || hasSlot2AlarmTime || hasSlot3AlarmTime) {
    const tasks::AlarmScheduleConfig& currentSchedule = tasks::getAlarmScheduleConfig();
    const bool updated = tasks::updateAlarmSchedule(
        hasSlot1AlarmTime ? slot1AlarmTime : currentSchedule.slot1AlarmTime,
        hasSlot1AlarmEnabled ? slot1AlarmEnabled : currentSchedule.slot1Enabled,
        hasSlot2AlarmTime ? slot2AlarmTime : currentSchedule.slot2AlarmTime,
        hasSlot2AlarmEnabled ? slot2AlarmEnabled : currentSchedule.slot2Enabled,
        hasSlot3AlarmTime ? slot3AlarmTime : currentSchedule.slot3AlarmTime,
        hasSlot3AlarmEnabled ? slot3AlarmEnabled : currentSchedule.slot3Enabled);
    if (updated) {
      const tasks::DeviceControlState& control = tasks::getDeviceControlState();
      publishDeviceStateInternal(control.lightEnabled,
                                 control.vibrationEnabled,
                                 control.voiceEnabled);
      success = true;
      replyCode = 200;
      replyMessage = "success";
    } else if (!success) {
      replyCode = 400;
      replyMessage = "invalid_alarm_time";
    }
  }

  if (hasSlot1MedicineName || hasSlot2MedicineName || hasSlot3MedicineName) {
    const tasks::MedicineConfig& currentMedicines = tasks::getMedicineConfig();
    const bool updated = tasks::updateMedicineConfig(
        hasSlot1MedicineName ? slot1MedicineName : currentMedicines.slot1MedicineName,
        hasSlot2MedicineName ? slot2MedicineName : currentMedicines.slot2MedicineName,
        hasSlot3MedicineName ? slot3MedicineName : currentMedicines.slot3MedicineName);
    if (updated) {
      const tasks::DeviceControlState& control = tasks::getDeviceControlState();
      publishDeviceStateInternal(control.lightEnabled,
                                 control.vibrationEnabled,
                                 control.voiceEnabled);
      success = true;
      replyCode = 200;
      replyMessage = "success";
    } else if (!success) {
      replyCode = 400;
      replyMessage = "invalid_medicine_name";
    }
  }

  const bool shouldTrigger =
      (hasCommand && strcmp(command, "trigger_reminder") == 0) ||
      (hasTriggerFlag && triggerTestReminder) ||
      (hasEffectiveSlotId && hasMedicineName);

  if (shouldTrigger) {
    if (!hasEffectiveSlotId) {
      strncpy(slotId, application::pillbox::defaultSlotId(), sizeof(slotId) - 1);
      slotId[sizeof(slotId) - 1] = '\0';
    }
    if (!hasMedicineName) {
      strncpy(medicineName, getDefaultMedicineForSlot(slotId), sizeof(medicineName) - 1);
      medicineName[sizeof(medicineName) - 1] = '\0';
    }

    if (tasks::triggerReminder(slotId, medicineName)) {
      success = true;
      replyCode = 200;
      replyMessage = "success";
      const tasks::DeviceControlState& updated = tasks::getDeviceControlState();
      publishDeviceStateInternal(updated.lightEnabled,
                                 updated.vibrationEnabled,
                                 updated.voiceEnabled);
    } else if (!success) {
      replyCode = 409;
      replyMessage = "reminder_busy";
    }
  }

  if (!success) {
    Serial.println("[MQTT][失败] 命令未执行：未识别可处理属性或触发失败");
  }

  sendSetReply(messageId, replyCode, replyMessage);
}

void connectWifi() {
  g_connectionState = network::ConnectionState::kWifiConnecting;
  Serial.printf("[WiFi] Connecting to SSID: %s\n", network::kWifiSsid);

  WiFi.mode(WIFI_STA);
  WiFi.begin(network::kWifiSsid, network::kWifiPassword);

  int attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 30) {
    delay(500);
    Serial.print(".");
    ++attempts;
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    g_connectionState = network::ConnectionState::kWifiConnected;
    Serial.printf("[WiFi] Connected! IP: %s\n", WiFi.localIP().toString().c_str());
    Serial.printf("[WiFi] RSSI: %d dBm\n", WiFi.RSSI());

    Serial.println("[NTP] Syncing time...");
    configTime(8 * 3600, 0, "ntp.aliyun.com", "ntp1.aliyun.com", "ntp2.aliyun.com");

    time_t now = 0;
    for (int i = 0; i < 10; ++i) {
      time(&now);
      if (now > 8 * 3600 * 24 * 365) {
        break;
      }
      delay(500);
    }

    if (now > 8 * 3600 * 24 * 365) {
      Serial.printf("[NTP] Time synced: %s", ctime(&now));
    } else {
      Serial.println("[NTP] Sync failed!");
    }
  } else {
    g_connectionState = network::ConnectionState::kFailed;
    Serial.println("[WiFi] Connection failed!");
  }
}

void connectMqtt() {
  if (g_connectionState != network::ConnectionState::kWifiConnected) {
    return;
  }

  g_connectionState = network::ConnectionState::kMqttConnecting;

  mqttClient.setServer(network::kOneNetServer, network::kOneNetPort);
  mqttClient.setCallback(mqttCallback);
  mqttClient.setKeepAlive(30);
  mqttClient.setSocketTimeout(10);
  const bool bufferReady = mqttClient.setBufferSize(kMqttBufferSize);
  Serial.printf("[MQTT][%s] 设置报文缓冲区=%u\n",
                bufferReady ? "成功" : "失败",
                static_cast<unsigned>(kMqttBufferSize));

  bool connected = false;

#ifdef USE_APIKEY_AUTH
  Serial.println("[MQTT][提示] 使用 APIKey 方式连接");
  connected = mqttClient.connect(getMqttClientId(),
                                 network::kDeviceId,
                                 network::kApiKey);
#elif defined(USE_TOKEN_AUTH)
  Serial.println("[MQTT][提示] 使用 Token 方式连接");
  Serial.printf("[MQTT][提示] Server: %s:%d\n", network::kOneNetServer, network::kOneNetPort);
  Serial.printf("[MQTT][提示] ClientID(DeviceName): %s\n", network::kDeviceId);
  Serial.printf("[MQTT][提示] Username(ProductId): %s\n", network::kProductId);
  Serial.printf("[MQTT][提示] Token length: %d\n", strlen(network::kToken));
  connected = mqttClient.connect(network::kDeviceId,
                                 network::kProductId,
                                 network::kToken);
#elif defined(USE_DeviceAuth)
  Serial.println("[MQTT][提示] 使用 DeviceAuth 方式连接");
  connected = mqttClient.connect(getMqttClientId(),
                                 network::kDeviceId,
                                 network::kDeviceSecret);
#elif defined(USE_ProductAuth)
  Serial.println("[MQTT][提示] 使用 ProductAuth 方式连接");
  connected = mqttClient.connect(getMqttClientId(),
                                 network::kProductId,
                                 network::kProductSecret);
#else
  Serial.println("[MQTT][失败] 未定义认证方式，请检查 network.h");
  g_connectionState = network::ConnectionState::kFailed;
  return;
#endif

  if (connected) {
    g_connectionState = network::ConnectionState::kMqttConnected;
    Serial.println("[MQTT][成功] 已连接 OneNET");

    char propertySetTopic[128];
    char propertyPostReplyTopic[128];
    buildTopic(TopicKind::PropertySet, propertySetTopic, sizeof(propertySetTopic));
    buildTopic(TopicKind::PropertyPostReply, propertyPostReplyTopic,
               sizeof(propertyPostReplyTopic));

    const bool subscribedSet = mqttClient.subscribe(propertySetTopic);
    Serial.printf("[MQTT][%s] 订阅属性设置 Topic: %s\n",
                  subscribedSet ? "成功" : "失败",
                  propertySetTopic);

    const bool subscribedPostReply = mqttClient.subscribe(propertyPostReplyTopic);
    Serial.printf("[MQTT][%s] 订阅属性上报响应 Topic: %s\n",
                  subscribedPostReply ? "成功" : "失败",
                  propertyPostReplyTopic);
  } else {
    g_connectionState = network::ConnectionState::kWifiConnected;
    const int state = mqttClient.state();
    Serial.printf("[MQTT][失败] 连接失败 rc=%d\n", state);
    Serial.printf("[MQTT][失败] 错误信息: %s\n", mqttStateToString(state));
    if (state == MQTT_CONNECT_FAILED) {
      Serial.println("[MQTT][提示] TCP/MQTT CONNECT 在 CONNACK 前失败，请检查服务器地址、端口、Token、ClientID、ProductID。");
    } else if (state == MQTT_CONNECT_BAD_CREDENTIALS ||
               state == MQTT_CONNECT_UNAUTHORIZED) {
      Serial.println("[MQTT][提示] Token 或产品/设备身份无效。");
    }
  }
}

}  // namespace

namespace network {

ConnectionState getConnectionState() {
  return g_connectionState;
}

bool init() {
  Serial.println("[Network][提示] 初始化网络模块");
  connectWifi();

  if (g_connectionState == ConnectionState::kWifiConnected) {
    connectMqtt();
  }

  return true;
}

bool isConnected() {
  return g_connectionState == ConnectionState::kMqttConnected && mqttClient.connected();
}

int getWifiRssi() {
  return WiFi.RSSI();
}

void loop() {
  if (!mqttClient.connected()) {
    if (millis() - g_lastReconnectAttempt > kReconnectIntervalMs) {
      g_lastReconnectAttempt = millis();
      Serial.println("[MQTT][提示] 尝试重新连接");
      connectMqtt();
    }
  } else {
    mqttClient.loop();
  }
}

PubSubClient* getMqttClient() {
  return &mqttClient;
}

void publishData(float temp, float humi, uint32_t lightRaw,
                 const char* currentStatus, const char* slotId,
                 const char* medicineName, uint8_t retryCount,
                 bool irMorning, bool irNoon, bool irEvening,
                 bool boxOpenAlert, const char* boxOpenSlotId) {
  if (isConnected()) {
    publishSensorData(temp, humi, lightRaw, currentStatus, slotId, medicineName,
                      retryCount, irMorning, irNoon, irEvening,
                      boxOpenAlert, boxOpenSlotId);
  }
}

void publishDeviceState(bool lightEnabled, bool vibrationEnabled, bool voiceEnabled) {
  if (isConnected()) {
    publishDeviceStateInternal(lightEnabled, vibrationEnabled, voiceEnabled);
  }
}

void publishReminderEvent(const char* slotId, const char* medicineName,
                          const char* status, int retryCount,
                          bool confirmed, bool taken) {
  if (isConnected()) {
    publishReminderEventInternal(slotId, medicineName, status, retryCount, confirmed, taken);
  }
}

const char* getTimeStr() {
  static char timeStr[16] = "--:--:--";

  if (g_connectionState != ConnectionState::kWifiConnected &&
      g_connectionState != ConnectionState::kMqttConnected) {
    return timeStr;
  }

  time_t now;
  struct tm timeinfo;
  time(&now);
  localtime_r(&now, &timeinfo);

  if (timeinfo.tm_year < 100) {
    return timeStr;
  }

  snprintf(timeStr, sizeof(timeStr), "%02d:%02d:%02d",
           timeinfo.tm_hour, timeinfo.tm_min, timeinfo.tm_sec);
  return timeStr;
}

const char* getDateTimeStr() {
  static char dtStr[16] = "-- --:--";

  if (g_connectionState != ConnectionState::kWifiConnected &&
      g_connectionState != ConnectionState::kMqttConnected) {
    return dtStr;
  }

  time_t now;
  struct tm timeinfo;
  time(&now);
  localtime_r(&now, &timeinfo);

  if (timeinfo.tm_year < 100) {
    return dtStr;
  }

  snprintf(dtStr, sizeof(dtStr), "%02d-%02d %02d:%02d",
           timeinfo.tm_mon + 1, timeinfo.tm_mday,
           timeinfo.tm_hour, timeinfo.tm_min);
  return dtStr;
}

}  // namespace network
