#include "bsp/bsp_sensors.h"

#include <Arduino.h>

#include "app_config.h"
#include "pins.h"

namespace bsp {

// 构造函数 - 初始化DHT对象
Sensors::Sensors() : dht_(pins::DHT_DATA, config::kDhtType) {}

// 初始化传感器硬件
common::ErrorCode Sensors::init() {
  dht_.begin();
  ready_ = true;
  return common::ErrorCode::Ok;
}

// 读取所有传感器数据：DHT(温湿度)、光线ADC、红外IO
common::ErrorCode Sensors::read(common::SensorSnapshot* snapshot) {
  if (!ready_) {
    return common::ErrorCode::NotInitialized;
  }
  if (snapshot == nullptr) {
    return common::ErrorCode::InvalidArgument;
  }

  // 读取DHT温湿度
  snapshot->temperatureC = dht_.readTemperature();
  snapshot->humidityPct = dht_.readHumidity();
  
  // 读取光线传感器ADC值
  snapshot->lightRaw1 = analogRead(pins::LIGHT_SENSOR_1);
  // lightRaw2 未使用，已优化掉
  
  // 读取三个红外传感器状态 (低电平表示触发)
  snapshot->irMorningTriggered = digitalRead(pins::IR_MORNING) == LOW;
  snapshot->irNoonTriggered = digitalRead(pins::IR_NOON) == LOW;
  snapshot->irEveningTriggered = digitalRead(pins::IR_EVENING) == LOW;

  // 检查DHT读取是否失败
  if (isnan(snapshot->temperatureC) || isnan(snapshot->humidityPct)) {
    return common::ErrorCode::DhtReadFailed;
  }

  return common::ErrorCode::Ok;
}

}  // namespace bsp
