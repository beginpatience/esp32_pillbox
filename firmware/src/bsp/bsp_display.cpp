#include "bsp/bsp_display.h"

#include <Wire.h>

#include "pins.h"

namespace bsp {

common::ErrorCode Display::init() {
  // 初始化 I2C 总线 (GPIO21=SDA, GPIO22=SCL)
  Wire.begin(pins::OLED_SDA, pins::OLED_SCL);

  // 初始化 U8g2 库，SSD1306 128x64 OLED
  u8g2_.begin();

  ready_ = true;

  // 清屏并设置最小中文字体 (wqy12 12px高，支持中文)
  u8g2_.setFont(u8g2_font_wqy12_t_chinese1);
  fontHeight_ = 12;

  u8g2_.clearBuffer();
  u8g2_.sendBuffer();

  return common::ErrorCode::Ok;
}

bool Display::isReady() const { return ready_; }

void Display::setFontSize(uint8_t size) {
  // 根据 size 设置不同中文字体 (全部支持中文)
  switch (size) {
    case 1:
      u8g2_.setFont(u8g2_font_wqy12_t_chinese1);  // 12px 最小中文
      fontHeight_ = 12;
      break;
    case 2:
      u8g2_.setFont(u8g2_font_wqy13_t_chinese1);  // 13px 中文
      fontHeight_ = 13;
      break;
    case 3:
      u8g2_.setFont(u8g2_font_wqy14_t_chinese1);  // 14px 中文
      fontHeight_ = 14;
      break;
    case 4:
      u8g2_.setFont(u8g2_font_unifont_t_chinese1);  // 16px 中文
      fontHeight_ = 16;
      break;
    default:
      u8g2_.setFont(u8g2_font_wqy12_t_chinese1);
      fontHeight_ = 12;
      break;
  }
}

common::ErrorCode Display::showLines(const String& line1, const String& line2,
                                     const String& line3, const String& line4,
                                     const String& line5, const String& line6) {
  if (!ready_) {
    return common::ErrorCode::NotInitialized;
  }

  // 清空缓冲区
  u8g2_.clearBuffer();

  // 使用 wqy 中文字体，drawUTF8 支持中文 UTF-8 编码
  // 128x64 屏幕，12px 高度，最多显示 5 行
  uint8_t y = fontHeight_;  // 第一行 y 坐标

  auto drawLine = [&](const String& line, uint8_t lineY) {
    const int separatorPos = line.indexOf('\t');
    if (separatorPos < 0) {
      u8g2_.drawUTF8(0, lineY, line.c_str());
      return;
    }

    const String left = line.substring(0, separatorPos);
    const String right = line.substring(separatorPos + 1);

    if (left.length() > 0) {
      u8g2_.drawUTF8(0, lineY, left.c_str());
    }

    if (right.length() > 0) {
      const uint16_t rightWidth = u8g2_.getUTF8Width(right.c_str());
      const int16_t rightX = rightWidth >= u8g2_.getDisplayWidth()
                                 ? 0
                                 : static_cast<int16_t>(u8g2_.getDisplayWidth() - rightWidth);
      u8g2_.drawUTF8(rightX, lineY, right.c_str());
    }
  };

  if (line1.length() > 0) {
    drawLine(line1, y);
    y += fontHeight_ + 2;  // 行间距 2px
  }
  if (line2.length() > 0) {
    drawLine(line2, y);
    y += fontHeight_ + 2;
  }
  if (line3.length() > 0) {
    drawLine(line3, y);
    y += fontHeight_ + 2;
  }
  if (line4.length() > 0) {
    drawLine(line4, y);
    y += fontHeight_ + 2;
  }
  if (line5.length() > 0) {
    drawLine(line5, y);
    y += fontHeight_ + 2;
  }
  if (line6.length() > 0) {
    drawLine(line6, y);
  }

  // 发送缓冲区到屏幕
  u8g2_.sendBuffer();

  return common::ErrorCode::Ok;
}

}  // namespace bsp
