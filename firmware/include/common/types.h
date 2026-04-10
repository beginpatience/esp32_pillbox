#pragma once

#include <Arduino.h>

namespace common {

// 传感器数据快照 - 一次读取的所有传感器数据
struct SensorSnapshot {
  float temperatureC = NAN;         // 温度(℃)
  float humidityPct = NAN;          // 湿度(%)
  int lightRaw1 = 0;                // 光线1 ADC值(0-4095)
  int lightRaw2 = 0;                // 光线2 ADC值(已停用)
  bool irMorningTriggered = false;  // 早间红外
  bool irNoonTriggered = false;     // 午间红外
  bool irEveningTriggered = false;  // 晚间红外
};

// 按钮状态结构
struct ButtonState {
  bool stableLevelHigh = true;     // 按钮当前稳定电平
  bool pressedEvent = false;       // 本次调用是否检测到按下事件
};

// 提醒状态机的各个状态
enum class ReminderState {
  Idle,              // 空闲
  Reminding,         // 提醒中
  ConfirmedWaitTake, // 已确认，等待取药
  Taken,             // 已取药
  Missed,            // 已超时
};

const char* reminderStateToString(ReminderState state);

}  // namespace common
