#pragma once

#include <Arduino.h>

namespace network {

// =============================================
// WiFi 配置 (请填写你的 WiFi 信息)
// =============================================
constexpr const char* kWifiSsid = "test";       // WiFi 名称
constexpr const char* kWifiPassword = "12345678"; // WiFi 密码

// =============================================
// OneNET MQTT 服务器配置
// =============================================
constexpr const char* kOneNetServer = "183.230.40.96";      // OneNET MQTT 服务器地址(官方非TLS地址)
constexpr int kOneNetPort = 1883;                            // MQTT 端口 (非TLS)

// =============================================
// OneNET 设备信息 (所有认证方式共用)
// =============================================
// 替换 OneNET 测试目标时，优先只修改这两个值。
// 所有 MQTT Topic 都会基于这两个标识动态拼接，不要在其他代码处手改 Topic 字符串。
constexpr const char* kProductId = "yp991B99vS";  // 产品ID
constexpr const char* kDeviceId = "DV1";          // 设备名称(当前连接时作为 ClientID 使用)

// Topic 文档占位符（仅用于说明，不参与实际连接）
constexpr const char* kTopicProductIdPlaceholder = "{product-id}";
constexpr const char* kTopicDeviceNamePlaceholder = "{device-name}";

// =============================================
// =============================================
// 选择认证方式: 取消注释你要使用的方式
// =============================================
//
// 方式一: APIKey 认证 (最简单)
//   - Username: 设备ID (kDeviceId)
//   - Password: 设备APIKey
//   - 获取: OneNET控制台 -> 设备详情 -> 设备APIKey
//
// #define USE_APIKEY_AUTH
// constexpr const char* kApiKey = "YOUR_DEVICE_APIKEY";  // 设备APIKey


//
// 方式二: Token 认证 (推荐，有时效性)
//
#define USE_TOKEN_AUTH
constexpr const char* kToken = "version=2018-10-31&res=products%2Fyp991B99vS%2Fdevices%2FDV1&et=1956499200&method=md5&sign=1RMGvag6aE9xkG3sZRWnXQ%3D%3D";  // 从OneNET控制台生成的Token


//
// 方式三: 一机一密 (设备独立密钥)
//
 // #define USE_DeviceAuth
 // constexpr const char* kDeviceSecret = "YOUR_DEVICE_SECRET";  // 设备密钥


//
// 方式四: 一型一密 (产品级密钥)
//
 // #define USE_ProductAuth
 // constexpr const char* kProductSecret = "YOUR_PRODUCT_SECRET";  // 产品密钥


// =============================================
// 主题定义 (无需修改)
// =============================================
// 属性上报: $sys/{pid}/{device-id}/thing/property/post
// 命令下发: $sys/{pid}/{device-id}/thing/command/query/
// 属性设置: $sys/{pid}/{device-id}/thing/property/set

// =============================================
// 连接状态
// =============================================

enum class ConnectionState {
  kDisconnected,
  kWifiConnecting,
  kWifiConnected,
  kMqttConnecting,
  kMqttConnected,
  kFailed,
};

// 获取当前连接状态
ConnectionState getConnectionState();

// 初始化网络 (WiFi + MQTT)
bool init();

// 检查是否已连接
bool isConnected();

// 获取 WiFi 信号强度 RSSI
int getWifiRssi();

// 保持 MQTT 连接 (每2秒调用一次)
void loop();

// 上报传感器数据到 OneNET
void publishData(float temp, float humi, uint32_t lightRaw,
                 const char* currentStatus, const char* slotId,
                 const char* medicineName, uint8_t retryCount,
                 bool irMorning, bool irNoon, bool irEvening,
                 bool boxOpenAlert, const char* boxOpenSlotId);

// 上报设备控制状态
void publishDeviceState(bool lightEnabled, bool vibrationEnabled, bool voiceEnabled);

// 上报提醒事件到 OneNET
void publishReminderEvent(const char* slotId, const char* medicineName,
                         const char* status, int retryCount,
                         bool confirmed, bool taken);

// =============================================
// NTP 时间同步
// =============================================
const char* getTimeStr();      // 格式: HH:MM:SS
const char* getDateTimeStr();  // 格式: MM-DD HH:MM

}  // namespace network


