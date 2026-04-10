#pragma once

#include <Arduino.h>
#include <U8g2lib.h>

#include "common/error_code.h"

namespace bsp {

// OLED屏幕(128x64)显示驱动 - 支持中文
class Display {
 public:
  // 初始化 OLED 屏幕 (I2C, SSD1306 128x64)
  common::ErrorCode init();

  // 检查屏幕是否就绪
  bool isReady() const;

  // 显示多行文字 (最多6行，支持中文)
  // line1~line6: 要显示的文字，空白字符串表示不显示该行
  common::ErrorCode showLines(const String& line1, const String& line2 = "",
                              const String& line3 = "", const String& line4 = "",
                              const String& line5 = "", const String& line6 = "");

  // 设置默认字体字号
  // size: 1=小(8px高), 2=中(12px高), 3=大(16px高), 4=特大(20px高)
  void setFontSize(uint8_t size);

 private:
  // 使用 U8g2 库，硬件 I2C 通信，无复位引脚
  U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2_{U8G2_R0, U8X8_PIN_NONE};

  bool ready_ = false;
  uint8_t fontHeight_ = 8;  // 当前字体高度
};

}  // namespace bsp
