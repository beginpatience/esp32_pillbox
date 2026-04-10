#pragma once

#include <stddef.h>

namespace application::pillbox {

// 药盒领域模型常量和辅助函数库

constexpr size_t kSlotCount = 3;

// 标准药仓ID
constexpr const char* kSlotMorning = "morning";   // 早间(一号仓)
constexpr const char* kSlotNoon = "noon";         // 午间(二号仓)
constexpr const char* kSlotEvening = "evening";   // 晚间(三号仓)

// 根据索引获取药仓ID (0->morning, 1->noon, 2->evening)
const char* slotIdAt(size_t index);

// 根据药仓ID获取索引 (morning->0, noon->1, evening->2, 其他->-1)
int slotIndexOf(const char* slotId);

// 获取药仓显示标签 (morning->"1", noon->"2", evening->"3")
const char* slotDisplayLabel(const char* slotId);

// 归一化药仓ID (支持别名: 1/A/a->morning, 2/B/b->noon, 3/C/c->evening)
bool normalizeSlotId(char* slotId, size_t slotIdSize);

// 验证时间格式 (HH:MM)
bool isValidAlarmTime(const char* value);

// 获取药仓对应的提醒音轨号
int reminderTrackForSlot(const char* slotId);

// 获取默认药仓ID (早间)
const char* defaultSlotId();

}  // namespace application::pillbox
