#include "application/pillbox_domain.h"

#include <Arduino.h>
#include <cstring>

#include "app_config.h"

namespace application::pillbox {

namespace {

// 药仓信息绑定结构 - 关联ID、显示标签和音轨号
struct SlotBinding {
  const char* slotId;        // 标准ID
  const char* slotLabel;     // 显示标签
  int reminderTrack;         // 对应音轨号
};

// 药仓绑定表 - 维护三个药仓的映射关系
constexpr SlotBinding kSlotBindings[kSlotCount] = {
    {kSlotMorning, "1", config::kReminderTrackMorning},    // 早晨 - 一号仓
    {kSlotNoon, "2", config::kReminderTrackNoon},          // 午间 - 二号仓
    {kSlotEvening, "3", config::kReminderTrackEvening},    // 晚间 - 三号仓
};

}  // namespace

// 根据索引获取药仓ID
const char* slotIdAt(size_t index) {
  return index < kSlotCount ? kSlotBindings[index].slotId : kSlotMorning;
}

// 根据ID获取索引
int slotIndexOf(const char* slotId) {
  if (slotId == nullptr || slotId[0] == '\0') {
    return -1;
  }

  for (size_t i = 0; i < kSlotCount; ++i) {
    if (strcmp(slotId, kSlotBindings[i].slotId) == 0) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

// 获取药仓显示标签 (用于OLED)
const char* slotDisplayLabel(const char* slotId) {
  const int slotIndex = slotIndexOf(slotId);
  if (slotIndex < 0) {
    return "--";
  }
  return kSlotBindings[slotIndex].slotLabel;
}

// 归一化药仓ID - 支持别名: 1/A/a->morning, 2/B/b->noon, 3/C/c->evening
bool normalizeSlotId(char* slotId, size_t slotIdSize) {
  if (!slotId || slotIdSize == 0 || slotId[0] == '\0') {
    return false;
  }

  const char* normalized = nullptr;
  // 检查数字和字母别名
  if (strcmp(slotId, "1") == 0 || strcmp(slotId, "A") == 0 || strcmp(slotId, "a") == 0) {
    normalized = kSlotMorning;
  } else if (strcmp(slotId, "2") == 0 || strcmp(slotId, "B") == 0 || strcmp(slotId, "b") == 0) {
    normalized = kSlotNoon;
  } else if (strcmp(slotId, "3") == 0 || strcmp(slotId, "C") == 0 || strcmp(slotId, "c") == 0) {
    normalized = kSlotEvening;
  } else if (strcmp(slotId, kSlotMorning) == 0 ||
             strcmp(slotId, kSlotNoon) == 0 ||
             strcmp(slotId, kSlotEvening) == 0) {
    // 已是标准格式，无需转换
    return true;
  }

  if (!normalized) {
    return false;
  }

  // 将别名转换为标准格式
  strncpy(slotId, normalized, slotIdSize - 1);
  slotId[slotIdSize - 1] = '\0';
  return true;
}

// 验证时间格式 (HH:MM) 并检查合法性
bool isValidAlarmTime(const char* value) {
  // 检查格式: 必须是5个字符，第3个是冒号
  if (value == nullptr || strlen(value) != 5 || value[2] != ':') {
    return false;
  }

  // 检查各字符是否为数字
  if (!isDigit(value[0]) || !isDigit(value[1]) || !isDigit(value[3]) || !isDigit(value[4])) {
    return false;
  }

  // 解析小时和分钟，验证范围
  const int hour = (value[0] - '0') * 10 + (value[1] - '0');
  const int minute = (value[3] - '0') * 10 + (value[4] - '0');
  return hour >= 0 && hour <= 23 && minute >= 0 && minute <= 59;
}

// 获取药仓对应的提醒音轨号
int reminderTrackForSlot(const char* slotId) {
  const int slotIndex = slotIndexOf(slotId);
  if (slotIndex < 0) {
    // 未知仓位，使用降级方案
    return config::kReminderFallbackTrack;
  }
  return kSlotBindings[slotIndex].reminderTrack;
}

// 获取默认药仓ID (早间)
const char* defaultSlotId() {
  return kSlotMorning;
}

}  // namespace application::pillbox
