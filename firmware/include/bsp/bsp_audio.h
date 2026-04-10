#pragma once

#include <Arduino.h>
#include <DFRobotDFPlayerMini.h>

#include "common/error_code.h"

namespace bsp {

// DFPlayer Mini MP3音频模块驱动
class Audio {
 public:
  common::ErrorCode init();
  bool isReady() const;
  bool isPlaying() const;
  common::ErrorCode playTrack(int trackNumber);  // 播放指定音轨(文件号)
  void update();  // 处理DFPlayer反馈

 private:
  HardwareSerial serial_{2};
  DFRobotDFPlayerMini player_;
  bool ready_ = false;
  uint32_t readyAfterMs_ = 0;
  bool playing_ = false;
  uint32_t playStartedMs_ = 0;  // 播放开始时间戳
  int currentTrack_ = 0;
};

}  // namespace bsp
