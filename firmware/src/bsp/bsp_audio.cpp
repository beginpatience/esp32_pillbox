#include "bsp/bsp_audio.h"

#include <Arduino.h>

#include "app_config.h"
#include "pins.h"

namespace bsp {

namespace {
bool tryBeginDfPlayer(HardwareSerial& serial, DFRobotDFPlayerMini& player, int rxPin, int txPin,
                      bool doReset, const char* label) {
  Serial.printf("[DFPlayer][提示] 尝试初始化: %s, RX=%d, TX=%d, reset=%s\n", label, rxPin, txPin,
                doReset ? "true" : "false");
  serial.end();
  delay(100);
  serial.begin(9600, SERIAL_8N1, rxPin, txPin);
  delay(1200);
  player.setTimeOut(1500);
  return player.begin(serial, true, doReset);
}

void logDfPlayerDetail(uint8_t type, int value) {
  switch (type) {
    case TimeOut:
      Serial.println("[DFPlayer][警告] 通信超时");
      break;
    case WrongStack:
      Serial.println("[DFPlayer][警告] 协议栈错误");
      break;
    case DFPlayerCardInserted:
      Serial.println("[DFPlayer][提示] TF 卡已插入");
      break;
    case DFPlayerCardRemoved:
      Serial.println("[DFPlayer][警告] TF 卡已移除");
      break;
    case DFPlayerCardOnline:
      Serial.println("[DFPlayer][成功] TF 卡在线");
      break;
    case DFPlayerUSBInserted:
      Serial.println("[DFPlayer][提示] USB 设备已插入");
      break;
    case DFPlayerUSBRemoved:
      Serial.println("[DFPlayer][提示] USB 设备已移除");
      break;
    case DFPlayerPlayFinished:
      Serial.printf("[DFPlayer][提示] 音轨 %d 播放完成\n", value);
      break;
    case DFPlayerError:
      Serial.printf("[DFPlayer][失败] 错误码=%d\n", value);
      break;
    default:
      break;
  }
}
}  // namespace

common::ErrorCode Audio::init() {
  if (!config::kUseDfPlayer) {
    ready_ = false;
    return common::ErrorCode::Ok;
  }

  Serial.println("[DFPlayer][提示] 初始化开始");
  Serial.println("[DFPlayer][提示] 正确接线: GPIO17(TX2)->DFPlayer RX, GPIO16(RX2)<-DFPlayer TX, GND 共地, VCC 建议 5V");

  bool initOk = tryBeginDfPlayer(serial_, player_, pins::DFPLAYER_RX, pins::DFPLAYER_TX, true,
                                 "标准映射");
  if (!initOk) {
    initOk = tryBeginDfPlayer(serial_, player_, pins::DFPLAYER_RX, pins::DFPLAYER_TX, false,
                              "标准映射-不复位");
  }
  if (!initOk) {
    initOk = tryBeginDfPlayer(serial_, player_, pins::DFPLAYER_TX, pins::DFPLAYER_RX, true,
                              "反向映射");
  }
  if (!initOk) {
    initOk = tryBeginDfPlayer(serial_, player_, pins::DFPLAYER_TX, pins::DFPLAYER_RX, false,
                              "反向映射-不复位");
  }

  if (!initOk) {
    Serial.println("[DFPlayer][失败] 初始化失败，请检查 5V 供电、共地、RX/TX 是否交叉、TF 卡是否插好、音箱是否接 SPK_1/SPK_2");
    ready_ = false;
    return common::ErrorCode::AudioInitFailed;
  }

  player_.volume(config::kDfPlayerVolume);
  player_.EQ(DFPLAYER_EQ_NORMAL);
  player_.outputDevice(DFPLAYER_DEVICE_SD);
  readyAfterMs_ = millis() + 1500;
  ready_ = true;

  Serial.printf("[DFPlayer][成功] 初始化完成，音量=%d\n", config::kDfPlayerVolume);
  Serial.println("[DFPlayer][提示] 等待 TF 卡与解码器稳定 1.5 秒");
  return common::ErrorCode::Ok;
}

bool Audio::isReady() const {
  return ready_;
}

bool Audio::isPlaying() const {
  if (!playing_) {
    return false;
  }
  const uint32_t elapsedMs = millis() - playStartedMs_;
  return elapsedMs < config::kDfPlayerMaxTrackPlayMs;
}

common::ErrorCode Audio::playTrack(int trackNumber) {
  if (!config::kUseDfPlayer) {
    return common::ErrorCode::Ok;
  }
  if (!ready_) {
    Serial.println("[DFPlayer][失败] 播放前未初始化");
    return common::ErrorCode::NotInitialized;
  }
  if (trackNumber <= 0) {
    return common::ErrorCode::InvalidArgument;
  }
  if (isPlaying() && (millis() - playStartedMs_) < config::kDfPlayerMinTrackPlayMs) {
    Serial.printf("[DFPlayer][提示] 音轨 %d 仍在播放保护期，跳过新的播放请求\n", currentTrack_);
    return common::ErrorCode::Ok;
  }

  if (readyAfterMs_ != 0 && millis() < readyAfterMs_) {
    const uint32_t waitMs = readyAfterMs_ - millis();
    Serial.printf("[DFPlayer][提示] 首次播放前等待模块稳定 %lu ms\n",
                  static_cast<unsigned long>(waitMs));
    delay(waitMs);
  }

  Serial.printf("[DFPlayer][关键] 播放 MP3/%04d.mp3\n", trackNumber);
  player_.playMp3Folder(trackNumber);
  currentTrack_ = trackNumber;
  playStartedMs_ = millis();
  playing_ = true;
  return common::ErrorCode::Ok;
}

void Audio::update() {
  if (!ready_) {
    return;
  }

  while (player_.available()) {
    const uint8_t type = player_.readType();
    const int value = player_.read();
    if (type == DFPlayerPlayFinished) {
      playing_ = false;
      currentTrack_ = 0;
      playStartedMs_ = 0;
    }
    logDfPlayerDetail(type, value);
  }

  if (playing_ && (millis() - playStartedMs_) >= config::kDfPlayerMaxTrackPlayMs) {
    Serial.println("[DFPlayer][提示] 超过最大播放保护时间，自动释放播放状态");
    playing_ = false;
    currentTrack_ = 0;
    playStartedMs_ = 0;
  }
}

}  // namespace bsp
