#include "common/error_code.h"

namespace common {

// 将错误码转换为可读的字符串
const char* errorCodeToString(ErrorCode code) {
  switch (code) {
    case ErrorCode::Ok:
      return "Ok";
    case ErrorCode::NotInitialized:
      return "NotInitialized";
    case ErrorCode::InvalidArgument:
      return "InvalidArgument";
    case ErrorCode::UnsupportedMode:
      return "UnsupportedMode";
    case ErrorCode::DisplayInitFailed:
      return "DisplayInitFailed";
    case ErrorCode::DisplayWriteFailed:
      return "DisplayWriteFailed";
    case ErrorCode::SensorInitFailed:
      return "SensorInitFailed";
    case ErrorCode::DhtReadFailed:
      return "DhtReadFailed";
    case ErrorCode::AudioInitFailed:
      return "AudioInitFailed";
    case ErrorCode::AudioPlayFailed:
      return "AudioPlayFailed";
    case ErrorCode::IoInitFailed:
      return "IoInitFailed";
    default:
      return "UnknownError";
  }
}

// 打印错误日志 - 格式: [ERROR] 模块 -> 错误描述
void logError(const char* module, ErrorCode code) {
  Serial.print("[ERROR] ");
  Serial.print(module);
  Serial.print(" -> ");
  Serial.println(errorCodeToString(code));
}

// 打印信息日志 - 格式: [INFO] 模块 -> 消息
void logInfo(const char* module, const String& message) {
  Serial.print("[INFO] ");
  Serial.print(module);
  Serial.print(" -> ");
  Serial.println(message);
}

}  // namespace common
