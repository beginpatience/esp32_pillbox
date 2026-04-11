const { sendDeviceControl, fetchDeviceSnapshot } = require("../../services/onenet");
const {
  loadAlarmConfig,
  saveAlarmConfig,
  loadMedicineConfig,
  saveMedicineConfig,
  sanitizeMedicineName,
  isValidMedicineName,
} = require("../../utils/alarm");

Page({
  data: {
    lightEnabled: true,
    vibrationEnabled: true,
    voiceEnabled: false,
    slot1Enabled: true,
    slot2Enabled: true,
    slot3Enabled: true,
    slot1: "08:00",
    slot2: "12:00",
    slot3: "20:00",
    slot1Medicine: "Vitamin A",
    slot2Medicine: "Vitamin B",
    slot3Medicine: "Vitamin C",
  },

  async onShow() {
    const alarmConfig = loadAlarmConfig();
    const medicineConfig = loadMedicineConfig();
    this.setData({
      ...alarmConfig,
      ...medicineConfig,
    });

    try {
      const snapshot = await fetchDeviceSnapshot();
      this.setData({
        lightEnabled: snapshot.lightEnabled,
        vibrationEnabled: snapshot.vibrationEnabled,
        voiceEnabled: snapshot.voiceEnabled,
        slot1Enabled: typeof snapshot.slot1AlarmEnabled === "boolean" ? snapshot.slot1AlarmEnabled : alarmConfig.slot1Enabled,
        slot1: snapshot.slot1AlarmTime || alarmConfig.slot1,
        slot2Enabled: typeof snapshot.slot2AlarmEnabled === "boolean" ? snapshot.slot2AlarmEnabled : alarmConfig.slot2Enabled,
        slot2: snapshot.slot2AlarmTime || alarmConfig.slot2,
        slot3Enabled: typeof snapshot.slot3AlarmEnabled === "boolean" ? snapshot.slot3AlarmEnabled : alarmConfig.slot3Enabled,
        slot3: snapshot.slot3AlarmTime || alarmConfig.slot3,
        slot1Medicine: snapshot.slot1MedicineName || medicineConfig.slot1Medicine,
        slot2Medicine: snapshot.slot2MedicineName || medicineConfig.slot2Medicine,
        slot3Medicine: snapshot.slot3MedicineName || medicineConfig.slot3Medicine,
      });
    } catch (error) {
      // Keep local defaults when snapshot fetch fails.
    }
  },

  handleSwitchChange(event) {
    const { field } = event.currentTarget.dataset;
    this.setData({
      [field]: event.detail.value,
    });
  },

  handleToggleTap(event) {
    const { field } = event.currentTarget.dataset;
    this.setData({
      [field]: !this.data[field],
    });
  },

  handleTimeChange(event) {
    const { field } = event.currentTarget.dataset;
    this.setData({
      [field]: event.detail.value,
    });
  },

  handleMedicineInput(event) {
    const { field } = event.currentTarget.dataset;
    const sanitized = sanitizeMedicineName(event.detail.value);
    this.setData({
      [field]: sanitized,
    });
  },

  async handleSaveControl() {
    const { lightEnabled, vibrationEnabled, voiceEnabled } = this.data;
    try {
      await sendDeviceControl({
        lightEnabled,
        vibrationEnabled,
        voiceEnabled,
      });
      wx.showToast({ title: "提醒方式已保存", icon: "none" });
    } catch (error) {
      wx.showToast({ title: error.message || "下发失败", icon: "none" });
    }
  },

  async handleSaveAlarms() {
    const { slot1Enabled, slot2Enabled, slot3Enabled, slot1, slot2, slot3 } = this.data;
    const enabledTimes = [];
    if (slot1Enabled) enabledTimes.push(slot1);
    if (slot2Enabled) enabledTimes.push(slot2);
    if (slot3Enabled) enabledTimes.push(slot3);
    const uniqueTimes = new Set(enabledTimes);
    if (uniqueTimes.size < enabledTimes.length) {
      wx.showToast({ title: "三个闹钟时间不能相同", icon: "none" });
      return;
    }

    try {
      await sendDeviceControl({
        slot1AlarmEnabled: slot1Enabled,
        slot1AlarmTime: slot1,
        slot2AlarmEnabled: slot2Enabled,
        slot2AlarmTime: slot2,
        slot3AlarmEnabled: slot3Enabled,
        slot3AlarmTime: slot3,
      });
      const saved = saveAlarmConfig({
        slot1Enabled,
        slot2Enabled,
        slot3Enabled,
        slot1,
        slot2,
        slot3,
      });
      getApp().updateAlarmConfig(saved);
      wx.showToast({ title: "闹钟已下发", icon: "none" });
    } catch (error) {
      wx.showToast({ title: error.message || "闹钟下发失败", icon: "none" });
    }
  },

  async handleSaveMedicines() {
    const { slot1Medicine, slot2Medicine, slot3Medicine } = this.data;
    if (!isValidMedicineName(slot1Medicine) ||
        !isValidMedicineName(slot2Medicine) ||
        !isValidMedicineName(slot3Medicine)) {
      wx.showToast({ title: "药名仅支持英文数字和常见符号", icon: "none" });
      return;
    }

    const nextConfig = {
      slot1Medicine: sanitizeMedicineName(slot1Medicine),
      slot2Medicine: sanitizeMedicineName(slot2Medicine),
      slot3Medicine: sanitizeMedicineName(slot3Medicine),
    };

    try {
      await sendDeviceControl({
        slot1MedicineName: nextConfig.slot1Medicine,
        slot2MedicineName: nextConfig.slot2Medicine,
        slot3MedicineName: nextConfig.slot3Medicine,
      });
      const saved = saveMedicineConfig(nextConfig);
      getApp().updateMedicineConfig(saved);
      this.setData(saved);
      wx.showToast({ title: "药名已下发", icon: "none" });
    } catch (error) {
      wx.showToast({ title: error.message || "药名下发失败", icon: "none" });
    }
  },
});
