const { fetchHistoryList } = require("../../services/onenet");
const { loadMedicineConfig, getMedicineNameBySlotId } = require("../../utils/alarm");
const {
  normalizeSlotId,
  slotIdToLabel,
  statusToText,
  statusToClass,
  statusToBadgeClass,
} = require("../../utils/device");

Page({
  data: {
    historyRecords: [],
    currentAlert: "",
    error: "",
  },

  async onShow() {
    try {
      const result = await fetchHistoryList();
      const medicineConfig = loadMedicineConfig();
      const historyRecords = (result.historyRecords || [])
        .map((record) => {
            const normalizedSlotId = normalizeSlotId(record.slot);
            return {
            ...record,
            source: record.source || "最近一次",
            date: record.date || "--",
            time: record.time || "--",
            slot: slotIdToLabel(normalizedSlotId),
            medicineName: record.medicineName || getMedicineNameBySlotId(normalizedSlotId, medicineConfig),
            statusText: statusToText(record.status),
            statusClass: statusToClass(record.status),
            statusBadgeClass: statusToBadgeClass(record.status),
          };
        })
        .slice(0, 10);

      this.setData({
        historyRecords,
        currentAlert: result.currentAlert || "",
        error: "",
      });
    } catch (error) {
      this.setData({ error: error.message || "加载失败" });
    }
  },
});
