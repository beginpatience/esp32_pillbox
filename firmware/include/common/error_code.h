#pragma once

#include <Arduino.h>

namespace common {

// 应用错误码枚举
enum class ErrorCode : int {
  Ok = 0,
  NotInitialized,   // 模块未初始化
  InvalidArgument,  // 参数不合法
  UnsupportedMode,  // 不支持的应用模式

  DisplayInitFailed,   // OLED初始化失败
  DisplayWriteFailed,  // OLED写入失败

  SensorInitFailed,  // 传感器初始化失败
  DhtReadFailed,     // DHT读取失败

  AudioInitFailed,  // 音频模块初始化失败
  AudioPlayFailed,  // 音频播放失败

  IoInitFailed,  // IO模块初始化失败
};

// 将错误码转换为字符串描述
const char* errorCodeToString(ErrorCode code);
// 打印错误日志到Serial
void logError(const char* module, ErrorCode code);
// 打印信息日志到Serial
void logInfo(const char* module, const String& message);

}  // namespace common
