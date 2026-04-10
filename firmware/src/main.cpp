/**
 * ESP32 Smart Pill Box - IO Pin Connections
 * =========================================
 * OLED Display (I2C):
 *   - OLED_SDA  -> GPIO21
 *   - OLED_SCL  -> GPIO22
 *
 * DHT11 Temperature/Humidity Sensor:
 *   - DHT_DATA  -> GPIO4
 *
 * Light Sensor (ADC):
 *   - LIGHT_SENSOR_1 -> GPIO32 (仅使用1个)
 *
 * IR Motion Sensors:
 *   - IR_MORNING -> GPIO34 
 *   - IR_NOON    -> GPIO35
 *   - IR_EVENING -> GPIO39
 *
 * Actuators:
 *   - REMINDER_LED   -> GPIO26 (红色提醒/告警灯)
 *   - FILL_LED       -> GPIO14 (白色补光灯)
 *   - VIBRATION_IN   -> GPIO25
 *   - CONFIRM_BUTTON -> GPIO27
 *
 * DFPlayer Mini (UART):
 *   - ESP32 GPIO17 (TX2) -> DFPlayer RX
 *   - ESP32 GPIO16 (RX2) <- DFPlayer TX
 */

#include <Arduino.h>

#include "app_config.h"
#include "tasks/tasks.h"

void setup() {
  Serial.begin(config::kSerialBaud);
  delay(300);
  Serial.println();
  Serial.println("===========================================");
  Serial.println("ESP32 Smart Pill Box - FreeRTOS Mode");
  Serial.println("===========================================");

  // 初始化 FreeRTOS 多任务
  tasks::initAllTasks();

  // loop() 留空，所有逻辑在任务中运行
}

void loop() {
  // FreeRTOS 调度器接管，无需在 loop 中做任何事
  // 任务在各自的核心上并行运行
  vTaskDelay(pdMS_TO_TICKS(10000));  // 10s 后进入深度睡眠演示

  // 如果需要进入深度睡眠，可以在这里实现
  // esp_deep_sleep_start();
}
