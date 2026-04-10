#pragma once

#include "app_config.h"
#include "bsp/bsp_audio.h"
#include "bsp/bsp_display.h"
#include "bsp/bsp_io.h"
#include "bsp/bsp_sensors.h"
#include "common/error_code.h"
#include "common/types.h"

namespace application {

// 单体应用控制器 - 协调所有硬件模块和应用逻辑
class AppController {
 public:
  common::ErrorCode setup();  // 初始化所有硬件
  common::ErrorCode loop();   // 主循环，根据模式执行相应功能

 private:
  // 各个应用模式对应的测试/演示函数
  common::ErrorCode runOledDhtLightTest();
  common::ErrorCode runActuatorTest();
  common::ErrorCode runIrSensorTest();
  common::ErrorCode runLocalReminderDemo();

  // 提醒流程相关方法
  common::ErrorCode refreshReminderDisplay();
  void updateFillLightFromSnapshot();
  void startReminder();
  void stopReminderOutputs();
  bool isAnyIrTriggered() const;

  // 硬件模块实例
  bsp::Display display_;
  bsp::Sensors sensors_;
  bsp::Io io_;
  bsp::Audio audio_;

  // 应用状态
  common::SensorSnapshot snapshot_;
  common::ButtonState buttonState_;
  common::ReminderState reminderState_ = common::ReminderState::Idle;

  // 时间戳
  uint32_t bootMs_ = 0;
  uint32_t lastSensorReadMs_ = 0;
  uint32_t lastDisplayRefreshMs_ = 0;
  uint32_t lastBlinkMs_ = 0;
  uint32_t confirmStartedMs_ = 0;

  // 状态标志
  bool blinkState_ = false;
  bool reminderTriggered_ = false;
  uint8_t retryCount_ = 0;

  // 提醒信息
  const char* medicineName_ = "Vitamin C";
  const char* nextReminderTime_ = "08:00";
};

}  // namespace application
