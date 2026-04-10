# Firmware 目录说明

本目录预留给 ESP32 固件代码。

## 建议结构

- `src/`：业务逻辑和入口文件
- `include/`：头文件与公共定义
- `platformio.ini`：PlatformIO 工程配置

## 当前分层

- `include/common` / `src/common`：错误码、公共类型、日志
- `include/bsp` / `src/bsp`：硬件抽象层
- `include/application` / `src/application`：项目级业务规则和轻量应用封装
- `src/main.cpp`：仅保留应用启动与主循环入口

## 开始编码前建议先确认

- 实际硬件型号
- 引脚分配
- 是否采用 Arduino
- 是否需要离线缓存
- 设备协议字段

## 当前已落地内容

- 基于 `PlatformIO + Arduino + esp32dev` 的工程配置
- 引脚定义文件：`include/pins.h`
- 运行模式配置：`include/app_config.h`
- 错误码与日志：`include/common/error_code.h`
- BSP 层：显示、传感器、IO、音频
- Application 层：项目业务规则与早期 Demo 控制层
- 入口程序：`src/main.cpp`

## 第三方库优先原则

当前固件默认遵守下面的开发原则：

- OLED：优先调用 `U8g2`
- DHT11：优先调用 `DHT sensor library`
- DFPlayer：优先调用 `DFRobotDFPlayerMini`
- GPIO 设备：直接使用 Arduino API
- WiFi / MQTT / OneNET：后续优先使用成熟库，不自写协议栈

当前 BSP 层是“对现有库做薄封装”，不是自写一套新驱动。

## 当前支持的模式

通过修改 `include/app_config.h` 中的 `kAppMode` 切换：

- `OledDhtLightTest`
- `ActuatorTest`
- `IrSensorTest`
- `LocalReminderDemo`
- `CloudControlTest`

## 推荐调试顺序

1. `OledDhtLightTest`
2. `ActuatorTest`
3. `IrSensorTest`
4. `LocalReminderDemo`

详细检查项见：

- `DEBUG_CHECKLIST.md`
- `NETWORK_DEBUG_LOG.md`

## 当前语音映射

当前 DFPlayer 使用 `playMp3Folder()` 按固定编号播放。

TF 卡目录要求：

```text
TF卡/
└─ MP3/
   ├─ 0001.mp3
   ├─ 0002.mp3
   ├─ 0003.mp3
   ├─ 0004.mp3
   ├─ 0005.mp3
   ├─ 0006.mp3
   └─ 0007.mp3
   ├─ 0008.mp3
   ├─ 0009.mp3
   └─ 0010.mp3
```

音频编号与含义：

- `0001.mp3`：请关闭药仓
- `0002.mp3`：一号仓，请取药（旧版，可保留）
- `0003.mp3`：二号仓，请取药（旧版，可保留）
- `0004.mp3`：三号仓，请取药（旧版，可保留）
- `0005.mp3`：已检测到取药，请关闭药仓
- `0006.mp3`：药盒未关闭，请及时关闭
- `0007.mp3`：请按时取药
- `0008.mp3`：请到一号仓取药
- `0009.mp3`：请到二号仓取药
- `0010.mp3`：请到三号仓取药

当前固件中的播放逻辑：

- `morning / 1号仓`：播放 `0008.mp3`
- `noon / 2号仓`：播放 `0009.mp3`
- `evening / 3号仓`：播放 `0010.mp3`
- 检测到已取药后首次提示：播放 `0005.mp3`
- 未关仓循环提示：播放 `0006.mp3`
- 旧测试模式和通用兜底提示：播放 `0007.mp3`
- 开错仓纠正提示：同样分别播放 `0008.mp3`、`0009.mp3`、`0010.mp3`

## 当前调试约定

- 每个模块初始化和关键调用都返回 `ErrorCode`
- 串口日志统一输出模块名和错误码字符串
- `main.cpp` 不再直接写业务逻辑
