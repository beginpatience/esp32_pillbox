#pragma once

#include <DHT.h>

#include "common/error_code.h"
#include "common/types.h"

namespace bsp {

// 传感器硬件驱动类 - DHT、光线、红外
class Sensors {
 public:
  Sensors();
  common::ErrorCode init();
  common::ErrorCode read(common::SensorSnapshot* snapshot);  // 读取所有传感器数据

 private:
  DHT dht_;
  bool ready_ = false;
};

}  // namespace bsp
