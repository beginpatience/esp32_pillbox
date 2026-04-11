const STORAGE_KEY = "pillbox_alarm_config_v1";
const MEDICINE_STORAGE_KEY = "pillbox_medicine_config_v1";

const DEFAULT_ALARMS = {
  slot1Enabled: true,
  slot2Enabled: true,
  slot3Enabled: true,
  slot1: "08:00",
  slot2: "12:00",
  slot3: "20:00",
};

const DEFAULT_MEDICINES = {
  slot1Medicine: "Vitamin A",
  slot2Medicine: "Vitamin B",
  slot3Medicine: "Vitamin C",
};
const MEDICINE_ALLOWED_PATTERN = /[^A-Za-z0-9 .,'()\-+/]/g;

function getDefaultAlarms() {
  return {
    slot1Enabled: DEFAULT_ALARMS.slot1Enabled,
    slot2Enabled: DEFAULT_ALARMS.slot2Enabled,
    slot3Enabled: DEFAULT_ALARMS.slot3Enabled,
    slot1: DEFAULT_ALARMS.slot1,
    slot2: DEFAULT_ALARMS.slot2,
    slot3: DEFAULT_ALARMS.slot3,
  };
}

function getDefaultMedicines() {
  return {
    slot1Medicine: DEFAULT_MEDICINES.slot1Medicine,
    slot2Medicine: DEFAULT_MEDICINES.slot2Medicine,
    slot3Medicine: DEFAULT_MEDICINES.slot3Medicine,
  };
}

function loadAlarmConfig() {
  try {
    const stored = wx.getStorageSync(STORAGE_KEY);
    if (!stored) return getDefaultAlarms();
    return {
      ...getDefaultAlarms(),
      ...stored,
    };
  } catch (error) {
    return getDefaultAlarms();
  }
}

function saveAlarmConfig(config) {
  const normalized = {
    ...getDefaultAlarms(),
    ...config,
  };
  wx.setStorageSync(STORAGE_KEY, normalized);
  return normalized;
}

function loadMedicineConfig() {
  try {
    const stored = wx.getStorageSync(MEDICINE_STORAGE_KEY);
    if (!stored) return getDefaultMedicines();
    return {
      ...getDefaultMedicines(),
      ...stored,
    };
  } catch (error) {
    return getDefaultMedicines();
  }
}

function saveMedicineConfig(config) {
  const normalized = {
    ...getDefaultMedicines(),
    ...config,
  };
  wx.setStorageSync(MEDICINE_STORAGE_KEY, normalized);
  return normalized;
}

function getMedicineNameBySlotId(slotId, medicineConfig) {
  const config = medicineConfig || getDefaultMedicines();
  if (slotId === "1" || slotId === "morning") return config.slot1Medicine;
  if (slotId === "2" || slotId === "noon") return config.slot2Medicine;
  if (slotId === "3" || slotId === "evening") return config.slot3Medicine;
  return "--";
}

function sanitizeMedicineName(value) {
  return String(value || "")
    .replace(MEDICINE_ALLOWED_PATTERN, "")
    .replace(/\s+/g, " ")
    .trim();
}

function isValidMedicineName(value) {
  const normalized = sanitizeMedicineName(value);
  return normalized.length > 0 && normalized.length <= 32;
}

module.exports = {
  getDefaultAlarms,
  getDefaultMedicines,
  loadAlarmConfig,
  saveAlarmConfig,
  loadMedicineConfig,
  saveMedicineConfig,
  getMedicineNameBySlotId,
  sanitizeMedicineName,
  isValidMedicineName,
};
