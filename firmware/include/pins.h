#pragma once

// IO引脚定义 - 所有外部硬件设备连接到ESP32的GPIO引脚号

namespace pins {

// OLED屏幕 I2C 接口
constexpr int OLED_SDA = 21;
constexpr int OLED_SCL = 22;

// DHT11 温湿度传感器
constexpr int DHT_DATA = 4;

// 光线传感器 (模拟ADC输入)
constexpr int LIGHT_SENSOR_1 = 32;
constexpr int LIGHT_SENSOR_2 = 33;

// 红外传感器 (数字输入，低电平表示触发)
constexpr int IR_MORNING = 34;
constexpr int IR_NOON = 35;
constexpr int IR_EVENING = 39;

// 用户交互
constexpr int CONFIRM_BUTTON = 27;

// 执行器输出 (LED、马达等)
constexpr int REMINDER_LED = 26;  // 红色提醒/告警 LED
constexpr int BUZZER_IN = -1;  // 蜂鸣器已停用
constexpr int FILL_LED = 14;   // 白色补光 LED
constexpr int VIBRATION_IN = 25;

// DFPlayer Mini 音频模块 - UART通信接口
// ESP32 UART2 pins for DFPlayer.
// Wiring:
//   ESP32 GPIO17 (TX) -> DFPlayer RX
//   ESP32 GPIO16 (RX) <- DFPlayer TX
constexpr int DFPLAYER_RX = 16;  // ESP32 RX2
constexpr int DFPLAYER_TX = 17;  // ESP32 TX2

}  // namespace pins
