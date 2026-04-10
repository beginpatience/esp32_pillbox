#include "common/types.h"

namespace common {

// 将提醒状态转换为字符串表示 (用于日志、屏幕显示)
const char* reminderStateToString(ReminderState state) {
  switch (state) {
    case ReminderState::Idle:
      return "IDLE";
    case ReminderState::Reminding:
      return "REMIND";
    case ReminderState::ConfirmedWaitTake:
      return "CONFIRM";
    case ReminderState::Taken:
      return "TAKEN";
    case ReminderState::Missed:
      return "MISSED";
    default:
      return "UNKNOWN";
  }
}

}  // namespace common
