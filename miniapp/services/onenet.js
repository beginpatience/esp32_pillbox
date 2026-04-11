const MOCK_DELAY_MS = 200;
const QUERY_DEVICE_PROPERTY_PATH = "/thingmodel/query-device-property";
const SET_DEVICE_PROPERTY_PATH = "/thingmodel/set-device-property";
const HISTORY_STORAGE_KEY = "pillbox_history_records_v1";
const MAX_HISTORY_COUNT = 10;
const {
  createMockSnapshot,
  mapPropertyListToSnapshot,
  buildLatestHistoryRecord,
} = require("../adapters/pillbox");

function wait(ms) {
  return new Promise((resolve) => setTimeout(resolve, ms));
}

function loadHistoryRecords() {
  try {
    const stored = wx.getStorageSync(HISTORY_STORAGE_KEY);
    if (!Array.isArray(stored)) {
      return [];
    }
    return stored.slice(0, MAX_HISTORY_COUNT);
  } catch (error) {
    return [];
  }
}

function buildHistoryKey(record) {
  return [
    record.dateTime || "",
    record.slot || "",
    record.medicineName || "",
    record.status || "",
    record.source || "",
  ].join("|");
}

function saveLatestHistoryRecord(record) {
  if (!record) {
    return loadHistoryRecords();
  }

  const nextRecord = {
    ...record,
    key: record.key || buildHistoryKey(record),
  };

  const existing = loadHistoryRecords().filter((item) => item && item.key !== nextRecord.key);
  const merged = [nextRecord, ...existing].slice(0, MAX_HISTORY_COUNT);
  wx.setStorageSync(HISTORY_STORAGE_KEY, merged);
  return merged;
}

function getAppConfig() {
  const app = getApp();
  return app.globalData || {};
}

function getOneNetConfig() {
  const { oneNet = {} } = getAppConfig();
  return oneNet;
}

function assertRealHttpConfig() {
  const { apiBaseUrl = "", authorization = "" } = getOneNetConfig();
  const { product_id, device_name } = getDeviceIdentity();

  if (!apiBaseUrl) {
    throw new Error("app.js 缺少 oneNet.apiBaseUrl");
  }
  if (!authorization) {
    throw new Error("app.js 缺少 oneNet.authorization");
  }
  if (!product_id || !device_name) {
    throw new Error("app.js 缺少 productId 或 deviceName");
  }
}

function buildHeaders() {
  const { authorization = "" } = getOneNetConfig();
  return {
    "Content-Type": "application/json",
    Authorization: authorization,
  };
}

function buildUrl(path) {
  const { apiBaseUrl = "" } = getOneNetConfig();
  return `${apiBaseUrl}${path}`;
}

function getDeviceIdentity() {
  const { deviceInfo = {} } = getAppConfig();
  return {
    product_id: deviceInfo.productId || "",
    device_name: deviceInfo.deviceName || "",
  };
}

function request(options) {
  return new Promise((resolve, reject) => {
    wx.request({
      ...options,
      success: (response) => {
        if (response.statusCode >= 200 && response.statusCode < 300) {
          resolve(response.data);
          return;
        }
        reject(new Error(`HTTP ${response.statusCode}`));
      },
      fail: (error) => reject(error),
    });
  });
}

async function withMock(data) {
  await wait(MOCK_DELAY_MS);
  return data;
}

async function fetchDeviceSnapshot() {
  const { useMock } = getAppConfig();
  if (useMock) {
    return withMock(createMockSnapshot());
  }

  assertRealHttpConfig();
  const data = await request({
    url: buildUrl(QUERY_DEVICE_PROPERTY_PATH),
    method: "GET",
    header: buildHeaders(),
    data: getDeviceIdentity(),
  });

  if (data.code !== 0) {
    throw new Error(data.msg || "查询设备属性失败");
  }

  return mapPropertyListToSnapshot(data.data || []);
}

async function sendDeviceControl(params) {
  const { useMock } = getAppConfig();
  if (useMock) {
    return withMock({
      code: 0,
      data: {
        code: 200,
        message: "success",
      },
      sent: params,
    });
  }

  assertRealHttpConfig();
  const data = await request({
    url: buildUrl(SET_DEVICE_PROPERTY_PATH),
    method: "POST",
    header: buildHeaders(),
    data: {
      ...getDeviceIdentity(),
      params,
    },
  });

  if (data.code !== 0) {
    throw new Error(data.msg || "下发控制失败");
  }

  if (!data.data || data.data.code !== 200) {
    throw new Error((data.data && (data.data.message || data.data.msg)) || "设备未确认执行");
  }

  return data;
}

async function fetchHistoryList() {
  const { useMock } = getAppConfig();
  if (useMock) {
    const latestRecord = {
      date: "2026-03-20",
      time: "08:00:00",
      dateTime: "2026-03-20 08:00:00",
      slot: "1",
      medicineName: "Vitamin A",
      status: "taken",
      source: "最近一次",
    };
    return withMock({
      latestRecord,
      historyRecords: saveLatestHistoryRecord(latestRecord),
      currentAlert: "",
    });
  }

  assertRealHttpConfig();
  const snapshot = await fetchDeviceSnapshot();
  const latestRecord = buildLatestHistoryRecord(snapshot);

  const historyRecords = latestRecord
    ? saveLatestHistoryRecord(latestRecord)
    : loadHistoryRecords();

  return {
    latestRecord,
    historyRecords,
    currentAlert: snapshot.alertMessage || "",
  };
}

module.exports = {
  fetchDeviceSnapshot,
  sendDeviceControl,
  fetchHistoryList,
};
