#pragma once

#include "common/error_code.h"
#include "common/types.h"

namespace bsp {

// 按钮输入和LED/马达输出控制
class Io {
 public:
  common::ErrorCode init();
  common::ErrorCode updateButton(common::ButtonState* state);  // 读取按钮状态(含去抖)

  void setReminderLed(bool enabled);    // 控制红色提醒LED
  void setBuzzer(bool enabled);         // 控制蜂鸣器
  void setFillLed(bool enabled);        // 控制白色补光LED
  void setVibration(bool enabled);      // 控制振动马达
  bool isNightAssistLightEnabled() const;

 private:
  bool lastButtonReading_ = true;
  bool stableButtonState_ = true;
  uint32_t lastDebounceMs_ = 0;  // 按钮防抖计时器
  bool fillLedState_ = false;
};

}  // namespace bsp
