const { loadAlarmConfig, loadMedicineConfig } = require("./utils/alarm");

App({
  globalData: {
    // Development flow:
    // 1. Keep useMock=true until the three pages render correctly.
    // 2. Fill oneNet.authorization with your real OneNET HTTP token.
    // 3. Switch useMock to false to start real HTTP integration.
    useMock: false,
    deviceInfo: {
      productId: "yp991B99vS",
      deviceName: "DV1",
    },
    oneNet: {
      apiBaseUrl: "https://iot-api.heclouds.com",
      authorization: "version=2018-10-31&res=products%2Fyp991B99vS%2Fdevices%2FDV1&et=1956499200&method=md5&sign=1RMGvag6aE9xkG3sZRWnXQ%3D%3D",
    },
    alarmConfig: loadAlarmConfig(),
    medicineConfig: loadMedicineConfig(),
  },

  onLaunch() {
    this.globalData.alarmConfig = loadAlarmConfig();
    this.globalData.medicineConfig = loadMedicineConfig();
  },

  updateAlarmConfig(nextConfig) {
    this.globalData.alarmConfig = nextConfig;
  },

  updateMedicineConfig(nextConfig) {
    this.globalData.medicineConfig = nextConfig;
  },
});

