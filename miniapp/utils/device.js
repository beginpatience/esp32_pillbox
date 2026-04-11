function slotIdToLabel(slotId) {
  if (slotId === "1" || slotId === "morning") return "1号仓";
  if (slotId === "2" || slotId === "noon") return "2号仓";
  if (slotId === "3" || slotId === "evening") return "3号仓";
  return "--";
}

function normalizeSlotId(slotId) {
  if (slotId === "morning") return "1";
  if (slotId === "noon") return "2";
  if (slotId === "evening") return "3";
  return slotId || "1";
}

function statusToText(status) {
  if (status === "idle") return "空闲";
  if (status === "reminding") return "提醒中";
  if (status === "confirmed") return "已确认";
  if (status === "waiting_close") return "待关仓";
  if (status === "taken") return "已取药";
  if (status === "missed") return "未取药";
  return status || "--";
}

function statusToClass(status) {
  if (status === "missed") return "status-text status-text--danger";
  if (status === "waiting_close") return "status-text status-text--warning";
  return "status-text";
}

function statusToBadgeClass(status) {
  if (status === "taken") return "status-badge status-badge--success";
  if (status === "missed") return "status-badge status-badge--danger";
  if (status === "waiting_close") return "status-badge status-badge--warning";
  return "status-badge";
}

function isDeviceOnline(snapshot) {
  if (!snapshot) return false;
  if (typeof snapshot.online === "boolean") return snapshot.online;
  return snapshot.networkStatus === "connected";
}

module.exports = {
  slotIdToLabel,
  normalizeSlotId,
  statusToText,
  statusToClass,
  statusToBadgeClass,
  isDeviceOnline,
};
