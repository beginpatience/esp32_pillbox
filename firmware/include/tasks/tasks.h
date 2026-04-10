#pragma once

// =============================================
// FreeRTOS 核心头文件 (ESP32 Arduino 内置)
// =============================================
// FreeRTOS.h        - 核心API: xTaskCreatePinnedToCore, vTaskDelay
// queue.h           - 队列API: xQueueCreate, xQueueSend, xQueueReceive
// semphr.h          - 信号量API: 用于任务同步 (暂未使用)
// task.h            - 任务API: TaskHandle_t, pdMS_TO_TICKS
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <freertos/task.h>

#include "bsp/bsp_audio.h"
#include "bsp/bsp_display.h"
#include "bsp/bsp_io.h"
#include "bsp/bsp_sensors.h"
#include "common/types.h"

namespace tasks {

// =============================================
// 任务优先级配置
// =============================================
// 优先级范围: 0 ~ configMAX_PRIORITIES-1 (ESP32默认最大25级)
// 高优先级任务会抢占低优先级任务
constexpr UBaseType_t kPriorityHigh = 3;     // 高优先级: 通信任务(WiFi/BLE) - 优先处理传输数据
constexpr UBaseType_t kPriorityMedium = 2;   // 中优先级: IO任务/音频任务 - 实时响应用户操作
constexpr UBaseType_t kPriorityLow = 1;       // 低优先级: 传感器/显示任务 - 后台定期刷新

// =============================================
// 任务栈大小配置
// =============================================
// 单位: 字(4字节)，不是字节
// 栈太小会导致溢出死机，太大会浪费内存
constexpr uint32_t kStackSizeSmall = 4096;   // 4KB: 足够轻量任务
constexpr uint32_t kStackSizeMedium = 8192;  // 8KB: 复杂任务或深度调用

// =============================================
// 任务句柄 (用于任务间通信/控制)
// =============================================
// 创建任务时会输出到这些句柄
// 可用于: vTaskDelete(), vTaskSuspend(), vTaskResume()
extern TaskHandle_t sensorTaskHandle;
extern TaskHandle_t displayTaskHandle;
extern TaskHandle_t ioTaskHandle;
extern TaskHandle_t networkTaskHandle;  // 网络任务句柄

// =============================================
// 任务间通信队列
// =============================================
// 队列用于任务间传递数据，比全局变量更安全
// xQueueCreate(队列长度, 每个元素大小)
// sensorQueue: 传感器数据从 sensorTask 传递到 displayTask
extern QueueHandle_t sensorQueue;

// =============================================
// 传感器数据结构 (队列中传递的数据类型)
// =============================================
struct SensorData {
  float temperatureC;      // 温度(摄氏度)
  float humidityPct;       // 湿度(百分比)
  uint32_t lightRaw1;      // 光感1原始值 (ADC 0-4095)
  bool irMorningTriggered; // 早间红外检测
  bool irNoonTriggered;    // 午间红外检测
  bool irEveningTriggered; // 晚间红外检测
};

// =============================================
// 提醒状态机相关类型 (复用 common::ReminderState)
// =============================================
// 使用 common::ReminderState 中的状态定义:
//   Idle, Reminding, ConfirmedWaitTake, Taken, Missed

// 提醒上下文 (存储提醒状态机所有变量)
struct ReminderContext {
  common::ReminderState state = common::ReminderState::Idle;
  char medicineName[64] = "Vitamin C";       // 当前提醒药名
  char slotId[16] = "morning";               // 当前药仓ID
  uint32_t reminderStartMs = 0;              // 本次提醒整体开始时间
  uint32_t confirmStartMs = 0;               // 确认后等待取药的开始时间
  uint32_t boxOpenStartMs = 0;               // 取药后药盒持续未闭合的起始时间
  uint32_t lastVoicePromptMs = 0;            // 最近一次语音播报时间
  uint8_t retryCount = 0;                    // 当前重试次数
  bool blinkState = false;
  bool boxCloseAlertActive = false;          // 当前是否已进入未闭合报警
};

struct DeviceControlState {
  bool lightEnabled = true;
  bool vibrationEnabled = true;
  bool voiceEnabled = false;
};

struct AlarmScheduleConfig {
  bool slot1Enabled = true;
  bool slot2Enabled = true;
  bool slot3Enabled = true;
  char slot1AlarmTime[6] = "08:00";
  char slot2AlarmTime[6] = "12:00";
  char slot3AlarmTime[6] = "20:00";
};

struct MedicineConfig {
  char slot1MedicineName[64] = "Vitamin A";
  char slot2MedicineName[64] = "Vitamin B";
  char slot3MedicineName[64] = "Vitamin C";
};

// 全局提醒上下文 (供各任务访问)
extern ReminderContext g_reminderContext;
extern DeviceControlState g_deviceControlState;
extern AlarmScheduleConfig g_alarmScheduleConfig;
extern MedicineConfig g_medicineConfig;

// 触发提醒 (供 mqttCallback 或其他任务调用)
bool triggerReminder(const char* slotId, const char* medicineName);

// 获取当前提醒状态字符串
const char* getReminderStateString();
const char* getReminderStateCode();
const DeviceControlState& getDeviceControlState();
const AlarmScheduleConfig& getAlarmScheduleConfig();
const MedicineConfig& getMedicineConfig();
const char* getMedicineNameForSlot(const char* slotId);
bool getBoxOpenAlertActive();
const char* getBoxOpenAlertSlotId();
void updateDeviceControl(bool lightEnabled, bool vibrationEnabled, bool voiceEnabled);
bool updateAlarmSchedule(const char* slot1AlarmTime,
                         bool slot1Enabled,
                         const char* slot2AlarmTime,
                         bool slot2Enabled,
                         const char* slot3AlarmTime,
                         bool slot3Enabled);
bool updateMedicineConfig(const char* slot1MedicineName,
                          const char* slot2MedicineName,
                          const char* slot3MedicineName);

// =============================================
// 任务函数声明 (必须为 void func(void* param) 签名)
// =============================================
// sensorTask   - 核心0: 每2秒读取DHT11/光感/IR，通过队列发送给displayTask
// displayTask  - 核心0: 每1秒从队列接收传感器数据，刷新OLED屏幕
// ioTask       - 核心1: 每50ms轮询按钮状态，控制LED/振动 (预留通信接口)
// networkTask  - 核心1: WiFi连接 + MQTT保活 (高优先级，不阻塞传输)
void sensorTask(void* param);
void displayTask(void* param);
void ioTask(void* param);
void networkTask(void* param);

// =============================================
// 全局BSP实例 (跨任务共享)
// =============================================
// 注意: 这些对象在 tasks.cpp 中定义，在各任务函数中使用
// 设计成全局单例，避免频繁传递指针
extern bsp::Display g_display;
extern bsp::Sensors g_sensors;
extern bsp::Io g_io;
extern bsp::Audio g_audio;

// =============================================
// 任务初始化入口
// =============================================
// 在 main.cpp setup() 中调用
// 顺序: 初始化BSP硬件 → 创建队列 → 创建并启动所有任务
void initAllTasks();

}  // namespace tasks
