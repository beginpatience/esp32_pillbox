function parseByType(rawValue, dataType) {
  if (rawValue === undefined || rawValue === null) return rawValue;

  if (dataType === "bool") {
    return rawValue === true || rawValue === "true" || rawValue === "1";
  }

  if (dataType === "int32" || dataType === "int64") {
    const parsed = parseInt(rawValue, 10);
    return Number.isNaN(parsed) ? rawValue : parsed;
  }

  if (dataType === "float" || dataType === "double") {
    const parsed = parseFloat(rawValue);
    return Number.isNaN(parsed) ? rawValue : parsed;
  }

  if (dataType === "struct" && typeof rawValue === "string") {
    try {
      return JSON.parse(rawValue);
    } catch (error) {
      return rawValue;
    }
  }

  return rawValue;
}

function formatTimestampParts(timestamp) {
  if (!timestamp) {
    return {
      date: "--",
      time: "--",
      dateTime: "--",
    };
  }

  const numeric = Number(timestamp);
  if (!Number.isFinite(numeric) || numeric <= 0) {
    return {
      date: "--",
      time: "--",
      dateTime: "--",
    };
  }

  const date = new Date(numeric);
  const year = date.getFullYear();
  const month = String(date.getMonth() + 1).padStart(2, "0");
  const day = String(date.getDate()).padStart(2, "0");
  const hour = String(date.getHours()).padStart(2, "0");
  const minute = String(date.getMinutes()).padStart(2, "0");
  const second = String(date.getSeconds()).padStart(2, "0");

  return {
    date: `${year}-${month}-${day}`,
    time: `${hour}:${minute}:${second}`,
    dateTime: `${year}-${month}-${day} ${hour}:${minute}:${second}`,
  };
}

function getDefaultSnapshot() {
  return {
    online: false,
    currentStatus: "idle",
    currentSlotId: "1",
    currentMedicineName: "--",
    temperature: "--",
    humidity: "--",
    networkStatus: "unknown",
    lightEnabled: true,
    vibrationEnabled: true,
    voiceEnabled: false,
    slot1AlarmEnabled: true,
    slot1AlarmTime: "08:00",
    slot2AlarmEnabled: true,
    slot2AlarmTime: "12:00",
    slot3AlarmEnabled: true,
    slot3AlarmTime: "20:00",
    slot1MedicineName: "Vitamin A",
    slot2MedicineName: "Vitamin B",
    slot3MedicineName: "Vitamin C",
    boxOpenAlert: false,
    boxOpenSlotId: "",
    alertMessage: "",
    reminderEvent: null,
    reminderEventTime: 0,
    currentStatusTime: 0,
  };
}

function createMockSnapshot() {
  return {
    ...getDefaultSnapshot(),
    online: true,
    currentMedicineName: "Vitamin A",
    temperature: 28.5,
    humidity: 54,
    networkStatus: "connected",
  };
}

function mapPropertyListToSnapshot(list) {
  const snapshot = getDefaultSnapshot();

  list.forEach((item) => {
    const identifier = item.identifier;
    const value = parseByType(item.value, item.data_type);
    const itemTime = Number(item.time || 0);

    if (identifier === "online") snapshot.online = value === true;
    if (identifier === "currentStatus") {
      snapshot.currentStatus = value || "idle";
      snapshot.currentStatusTime = itemTime;
    }
    if (identifier === "currentSlotId") snapshot.currentSlotId = value || "1";
    if (identifier === "currentMedicineName") snapshot.currentMedicineName = value || "--";
    if (identifier === "temperature") snapshot.temperature = value;
    if (identifier === "humidity") snapshot.humidity = value;
    if (identifier === "boxOpenAlert") snapshot.boxOpenAlert = value === true;
    if (identifier === "boxOpenSlotId") snapshot.boxOpenSlotId = value || "";
    if (identifier === "networkStatus") snapshot.networkStatus = value || "unknown";
    if (identifier === "lightEnabled") snapshot.lightEnabled = value === true;
    if (identifier === "vibrationEnabled") snapshot.vibrationEnabled = value === true;
    if (identifier === "voiceEnabled") snapshot.voiceEnabled = value === true;
    if (identifier === "slot1AlarmEnabled") snapshot.slot1AlarmEnabled = value === true;
    if (identifier === "slot1AlarmTime") snapshot.slot1AlarmTime = value || "08:00";
    if (identifier === "slot2AlarmEnabled") snapshot.slot2AlarmEnabled = value === true;
    if (identifier === "slot2AlarmTime") snapshot.slot2AlarmTime = value || "12:00";
    if (identifier === "slot3AlarmEnabled") snapshot.slot3AlarmEnabled = value === true;
    if (identifier === "slot3AlarmTime") snapshot.slot3AlarmTime = value || "20:00";
    if (identifier === "slot1MedicineName") snapshot.slot1MedicineName = value || "Vitamin A";
    if (identifier === "slot2MedicineName") snapshot.slot2MedicineName = value || "Vitamin B";
    if (identifier === "slot3MedicineName") snapshot.slot3MedicineName = value || "Vitamin C";
    if (identifier === "reminder_event" && typeof value === "object") {
      snapshot.reminderEvent = value;
      snapshot.reminderEventTime = itemTime;
    }
  });

  if (snapshot.boxOpenAlert) {
    snapshot.alertMessage = `${snapshot.boxOpenSlotId || snapshot.currentSlotId}号仓未闭合`;
  } else if (snapshot.reminderEvent && snapshot.reminderEvent.alertLevel === "warning") {
    snapshot.alertMessage = "存在用药告警，请检查最近一次提醒结果";
  }

  snapshot.currentStatusTimeParts = formatTimestampParts(snapshot.currentStatusTime);
  snapshot.reminderEventTimeParts = formatTimestampParts(snapshot.reminderEventTime);

  return snapshot;
}

function isFinalHistoryStatus(status) {
  return status === "taken" || status === "missed";
}

function buildLatestHistoryRecord(snapshot) {
  if (!snapshot) {
    return null;
  }

  if (snapshot.reminderEvent && isFinalHistoryStatus(snapshot.reminderEvent.status)) {
    return {
      date: snapshot.reminderEventTimeParts.date,
      time: snapshot.reminderEventTimeParts.time,
      dateTime: snapshot.reminderEventTimeParts.dateTime,
      slot: snapshot.reminderEvent.slotId || snapshot.currentSlotId,
      medicineName: snapshot.reminderEvent.medicineName || snapshot.currentMedicineName,
      status: snapshot.reminderEvent.status || snapshot.currentStatus,
      source: "最近一次",
    };
  }

  if (isFinalHistoryStatus(snapshot.currentStatus)) {
    return {
      date: snapshot.currentStatusTimeParts.date,
      time: snapshot.currentStatusTimeParts.time,
      dateTime: snapshot.currentStatusTimeParts.dateTime,
      slot: snapshot.currentSlotId,
      medicineName: snapshot.currentMedicineName,
      status: snapshot.currentStatus,
      source: "最近一次",
    };
  }

  return null;
}

module.exports = {
  getDefaultSnapshot,
  createMockSnapshot,
  mapPropertyListToSnapshot,
  buildLatestHistoryRecord,
};
