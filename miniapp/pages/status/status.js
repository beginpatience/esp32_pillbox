const { fetchDeviceSnapshot } = require("../../services/onenet");
const { loadMedicineConfig, getMedicineNameBySlotId } = require("../../utils/alarm");
const {
  isDeviceOnline,
  normalizeSlotId,
  slotIdToLabel,
  statusToText,
  statusToClass,
} = require("../../utils/device");

Page({
  data: {
    loading: true,
    snapshot: null,
    error: "",
  },

  refreshTimer: null,

  async onShow() {
    await this.loadSnapshot();
    this.startAutoRefresh();
  },

  onHide() {
    this.stopAutoRefresh();
  },

  onUnload() {
    this.stopAutoRefresh();
  },

  startAutoRefresh() {
    this.stopAutoRefresh();
    this.refreshTimer = setInterval(() => {
      this.loadSnapshotSilently();
    }, 3000);
  },

  stopAutoRefresh() {
    if (this.refreshTimer) {
      clearInterval(this.refreshTimer);
      this.refreshTimer = null;
    }
  },

  async loadSnapshotSilently() {
    try {
      const snapshot = await fetchDeviceSnapshot();
      const localMedicineConfig = loadMedicineConfig();
      const medicineConfig = {
        slot1Medicine: snapshot.slot1MedicineName || localMedicineConfig.slot1Medicine,
        slot2Medicine: snapshot.slot2MedicineName || localMedicineConfig.slot2Medicine,
        slot3Medicine: snapshot.slot3MedicineName || localMedicineConfig.slot3Medicine,
      };
      const currentSlotId = normalizeSlotId(snapshot.currentSlotId);
      const currentMedicineName = getMedicineNameBySlotId(currentSlotId, medicineConfig) || snapshot.currentMedicineName;
      this.setData({
        error: "",
        snapshot: {
          ...snapshot,
          online: isDeviceOnline(snapshot),
          currentSlotId,
          currentSlotLabel: slotIdToLabel(snapshot.currentSlotId),
          currentMedicineName,
          currentStatusText: statusToText(snapshot.currentStatus),
          currentStatusClass: statusToClass(snapshot.currentStatus),
          alertMessage: snapshot.alertMessage || "",
          slotMedicines: [
            { slotLabel: "1号仓", medicineName: medicineConfig.slot1Medicine },
            { slotLabel: "2号仓", medicineName: medicineConfig.slot2Medicine },
            { slotLabel: "3号仓", medicineName: medicineConfig.slot3Medicine },
          ],
        },
      });
    } catch (error) {
      this.setData({
        error: error.message || "加载失败",
      });
    }
  },

  async loadSnapshot() {
    this.setData({ loading: true, error: "" });
    try {
      const snapshot = await fetchDeviceSnapshot();
      const localMedicineConfig = loadMedicineConfig();
      const medicineConfig = {
        slot1Medicine: snapshot.slot1MedicineName || localMedicineConfig.slot1Medicine,
        slot2Medicine: snapshot.slot2MedicineName || localMedicineConfig.slot2Medicine,
        slot3Medicine: snapshot.slot3MedicineName || localMedicineConfig.slot3Medicine,
      };
      const currentSlotId = normalizeSlotId(snapshot.currentSlotId);
      const currentMedicineName = getMedicineNameBySlotId(currentSlotId, medicineConfig) || snapshot.currentMedicineName;
      this.setData({
        loading: false,
        snapshot: {
          ...snapshot,
          online: isDeviceOnline(snapshot),
          currentSlotId,
          currentSlotLabel: slotIdToLabel(snapshot.currentSlotId),
          currentMedicineName,
          currentStatusText: statusToText(snapshot.currentStatus),
          currentStatusClass: statusToClass(snapshot.currentStatus),
          alertMessage: snapshot.alertMessage || "",
          slotMedicines: [
            { slotLabel: "1号仓", medicineName: medicineConfig.slot1Medicine },
            { slotLabel: "2号仓", medicineName: medicineConfig.slot2Medicine },
            { slotLabel: "3号仓", medicineName: medicineConfig.slot3Medicine },
          ],
        },
      });
    } catch (error) {
      this.setData({
        loading: false,
        error: error.message || "加载失败",
      });
    }
  },

});
