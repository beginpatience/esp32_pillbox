#pragma once

#include <Arduino.h>

namespace config {

/**
 * @brief 应用运行模式枚举
 * 
 * 用于选择应用启动后要运行的功能模块：
 * - OledDhtLightTest: 测试OLED显示、DHT温湿度、光恒模块
 * - ActuatorTest: 测试执行器（LED、马达、蜂鸣器）
 * - IrSensorTest: 测试红外传感器
 * - LocalReminderDemo: 本地演示模式，展示完整的提醒流程
 * - CloudControlTest: 云控模式，通过MQTT接收命令控制
 */
enum class AppMode {
  OledDhtLightTest,
  ActuatorTest,
  IrSensorTest,
  LocalReminderDemo,
  CloudControlTest,
};

/**
 * @brief 当前应用运行模式
 * 
 * 修改此值即可切换应用运行的功能。建议在开发/测试时改为各个Test模式，
 * 完整演示时改为LocalReminderDemo，实际产品部署时改为CloudControlTest。
 */
constexpr AppMode kAppMode = AppMode::CloudControlTest;

constexpr uint32_t kSerialBaud = 115200;

constexpr uint8_t kDhtType = 11;  // DHT11

constexpr uint32_t kSensorReadIntervalMs = 10 * 1000;
constexpr uint32_t kDisplayRefreshIntervalMs = 500;
constexpr uint32_t kBlinkIntervalMs = 300;
constexpr uint32_t kButtonDebounceMs = 50;
constexpr uint32_t kConfirmTimeoutMs = 10 * 1000;
constexpr uint32_t kReminderCompletionTimeoutMs = 60 * 1000;
constexpr uint32_t kBoxCloseAlertDelayMs = 10 * 1000;
constexpr uint8_t kMaxRetryCount = 3;
constexpr uint32_t kReminderVoiceRepeatMs = 10 * 1000;
constexpr uint32_t kCloseBoxVoiceRepeatMs = 10 * 1000;
constexpr uint32_t kDfPlayerMinTrackPlayMs = 5 * 1000;
constexpr uint32_t kDfPlayerMaxTrackPlayMs = 12 * 1000;

constexpr int kLightThreshold = 1000;
constexpr bool kLightAdcHigherMeansDarker = true;  // 当前光敏模块实测：亮时更低，暗时更高

inline bool isDarkEnvironment(int lightRaw) {
  if (lightRaw <= 0) {
    return false;
  }
  return kLightAdcHigherMeansDarker ? (lightRaw > kLightThreshold)
                                    : (lightRaw < kLightThreshold);
}

constexpr bool kUseSecondLightSensor = false;
constexpr bool kUseFillLight = true;   // 启用白色补光 LED
constexpr bool kUseDfPlayer = true;   // 使用 DFPlayer 作为语音播报主方案
constexpr bool kUseVibrationModule = true;
constexpr bool kUseBuzzerModule = false; // 已停用蜂鸣器
constexpr bool kReminderLedActiveLow = true; // 红色提醒 LED 低电平点亮
constexpr bool kFillLedActiveLow = true;     // 白色补光 LED 低电平点亮
constexpr bool kUseTouchAsTaken = false; // 真实取药模式：仅由红外判定 taken

constexpr const char* kDefaultAlarmTimeSlot1 = "08:00";
constexpr const char* kDefaultAlarmTimeSlot2 = "12:00";
constexpr const char* kDefaultAlarmTimeSlot3 = "20:00";
constexpr uint8_t kDfPlayerVolume = 18;

// =============================================
// 演示模式配置 - 三个提醒时间（用于实物演示）
// =============================================
// 启动后按顺序触发三个提醒，方便演示
// 实际使用时由小程序下发命令触发

// 演示模式：启动后延迟多久开始第一个提醒
constexpr uint32_t kDemoReminderDelayMs = 10 * 1000;  // 10秒后
constexpr uint32_t kDemoFirstReminderDelayMs = kDemoReminderDelayMs;  // 兼容别名

// 三个药仓的提醒间隔
constexpr uint32_t kDemoReminderIntervalMs = 20 * 1000;  // 每20秒切换下一个提醒

// 演示用药名
constexpr const char* kMedicineMorning = "Vitamin A";
constexpr const char* kMedicineNoon = "Vitamin B";
constexpr const char* kMedicineEvening = "Vitamin C";

// DFPlayer track mapping on TF card.
// 0001: 请关闭药仓
// 0002: 一号仓，请取药（旧版，可保留）
// 0003: 二号仓，请取药（旧版，可保留）
// 0004: 三号仓，请取药（旧版，可保留）
// 0005: 已检测到取药，请关闭药仓
// 0006: 药盒未关闭，请及时关闭
// 0007: 请按时取药
// 0008: 请到一号仓取药
// 0009: 请到二号仓取药
// 0010: 请到三号仓取药
constexpr int kCloseBoxPromptTrack = 1;
constexpr int kReminderTrackMorning = 8;
constexpr int kReminderTrackNoon = 9;
constexpr int kReminderTrackEvening = 10;
constexpr int kTakenCloseBoxTrack = 5;
constexpr int kBoxOpenAlertTrack = 6;
constexpr int kReminderFallbackTrack = 7;

}  // namespace config
