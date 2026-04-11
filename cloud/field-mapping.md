# OneNET 字段映射草案

本文档用于把 OneNET 子模型字段与当前固件实现、协议草案做对齐。

## 1. 当前固件已上报的属性

当前固件在 `C:\work\bysj_esp32_pillbox\03_firmware\firmware\src\network.cpp` 中已经上报以下属性：

| 字段名 | 类型建议 | 说明 |
| --- | --- | --- |
| `temperature` | float | 温度 |
| `humidity` | float | 湿度 |
| `light` | int | 光照原始值 |
| `online` | bool | 在线标记 |
| `currentStatus` | string | 当前提醒状态：`idle/reminding/confirmed/taken/missed` |
| `currentSlotId` | string | 当前药仓：`morning/noon/evening` |
| `currentMedicineName` | string | 当前提醒药名 |
| `retryCount` | int | 当前重试次数 |
| `irMorning` | bool | 早间红外状态 |
| `irNoon` | bool | 午间红外状态 |
| `irEvening` | bool | 晚间红外状态 |
| `boxOpenAlert` | bool | 是否存在未闭合告警 |
| `boxOpenSlotId` | string | 当前触发未闭合告警的药仓 |
| `rssi` | int | WiFi 信号强度 |
| `lightEnabled` | bool | 提醒灯开关 |
| `vibrationEnabled` | bool | 震动开关 |
| `voiceEnabled` | bool | 语音开关 |
| `slot1AlarmEnabled` | bool | 一号仓闹钟是否启用 |
| `slot1AlarmTime` | string | 闹钟1时间，固定对应1号仓 |
| `slot2AlarmEnabled` | bool | 二号仓闹钟是否启用 |
| `slot2AlarmTime` | string | 闹钟2时间，固定对应2号仓 |
| `slot3AlarmEnabled` | bool | 三号仓闹钟是否启用 |
| `slot3AlarmTime` | string | 闹钟3时间，固定对应3号仓 |
| `slot1MedicineName` | string | 1号仓药名，建议英文 |
| `slot2MedicineName` | string | 2号仓药名，建议英文 |
| `slot3MedicineName` | string | 3号仓药名，建议英文 |
| `networkStatus` | string | 网络状态：`connecting/wifi_only/connected/failed` |

## 2. 当前固件已上报的事件对象

| 字段名 | 类型建议 | 说明 |
| --- | --- | --- |
| `reminder_event.slotId` | string | 药仓 ID |
| `reminder_event.medicineName` | string | 药名 |
| `reminder_event.status` | string | 事件状态 |
| `reminder_event.retryCount` | int | 当前重试次数 |
| `reminder_event.alertLevel` | string | `normal/warning` |
| `reminder_event.confirmed` | bool | 是否已确认 |
| `reminder_event.taken` | bool | 是否已取药 |

## 3. 当前固件已支持的下行控制字段

当前设备可在 `thing/property/set` 中处理这些字段：

| 字段名 | 类型建议 | 说明 |
| --- | --- | --- |
| `slotId` | string | 远程触发提醒的药仓 |
| `targetSlotId` | string | 远程测试时指定固定药仓编号，`1=morning`、`2=noon`、`3=evening` |
| `medicineName` | string | 远程触发提醒的药名 |
| `triggerTestReminder` | bool | 触发一次测试提醒 |
| `lightEnabled` | bool | 设置提醒灯开关 |
| `vibrationEnabled` | bool | 设置震动开关 |
| `voiceEnabled` | bool | 设置语音开关 |
| `slot1AlarmEnabled` | bool | 设置1号仓闹钟是否启用 |
| `slot1AlarmTime` | string | 设置1号仓闹钟时间，格式 `HH:MM` |
| `slot2AlarmEnabled` | bool | 设置2号仓闹钟是否启用 |
| `slot2AlarmTime` | string | 设置2号仓闹钟时间，格式 `HH:MM` |
| `slot3AlarmEnabled` | bool | 设置3号仓闹钟是否启用 |
| `slot3AlarmTime` | string | 设置3号仓闹钟时间，格式 `HH:MM` |
| `slot1MedicineName` | string | 设置1号仓药名，建议英文 |
| `slot2MedicineName` | string | 设置2号仓药名，建议英文 |
| `slot3MedicineName` | string | 设置3号仓药名，建议英文 |
| `command` | string | 当前支持 `trigger_reminder` |

补充说明：

- 3 个闹钟固定绑定 `1号仓 / 2号仓 / 3号仓`
- 允许关闭任意闹钟
- 只有“已启用”的闹钟时间需要互不相同

## 4. 子模型建议

### 4.1 v1 适用范围

`pillbox_submodel_v1.json` 适合最小联调用途，优先覆盖：

1. `temperature`
2. `humidity`
3. `light`
4. `currentStatus`
5. `currentSlotId`
6. `currentMedicineName`
7. `retryCount`
8. `lightEnabled`
9. `vibrationEnabled`
10. `voiceEnabled`
11. `networkStatus`

### 4.2 v2 推荐范围

`pillbox_submodel_v2.json` 为当前推荐版本，除 `v1` 基础属性外，还补齐了当前固件已经实际会上报但 `v1` 中未定义的字段：

1. `online`
2. `irMorning`
3. `irNoon`
4. `irEvening`
5. `boxOpenAlert`
6. `boxOpenSlotId`
7. `rssi`
8. `reminder_event`

因此如果你已经在串口中看到：

```text
identifier not exist:identifier:reminder_event
```

或者后续看到：

- `online`
- `irMorning`
- `irNoon`
- `irEvening`
- `rssi`

的 `identifier not exist`，应优先导入：

- `C:\work\bysj_esp32_pillbox\01_方案设计\cloud\onenet\pillbox_submodel_v2.json`

