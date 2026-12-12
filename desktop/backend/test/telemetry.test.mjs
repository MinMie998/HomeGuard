import assert from "node:assert/strict";
import { once } from "node:events";
import { setTimeout as delay } from "node:timers/promises";
import { test } from "node:test";
import { SerialPortMock } from "serialport";
import { createTelemetryServer } from "../dist/http.js";
import { DeviceEvent, FrameDecoder, Message, crc16CcittFalse, encodeFrame } from "../dist/protocol.js";
import { startDemo, startSerial } from "../dist/source.js";
import { TelemetryStore } from "../dist/telemetry.js";
import { connectWebSerial } from "../dist/web-serial.js";

// 由固件 Comm/telemetry.c 实际生成，覆盖有符号量、无效读数及帧头出现在帧内。
const firmware = [
  "a55a01010100000000000001ad32",
  "a55a0101010100000000000469da",
  "a55a01010102000000000005ca12",
  "a55a010505030000000000004f00a0009243",
  "a55a0101010400000000000208c3",
  "a55a010203050078000000001e01adc6",
  "a55a0102030600f0000000010000d0d4",
  "a55a0102030700680100000100007c75",
  "a55a01031a080030070000002a85ffc8010040bffe00017bff00000000000000000000000064e3",
  "a55a01040c0900e00b00007fffffff2a000000e903000009e0",
  "a55a01031a0a00e00b0000036485ffc8010040bffe00017bff85ffffffc8010000840300001a78",
  "a55a0101010b00a80c00000a92af",
  "a55a0101010c009010000009e3dc",
  "a55a0101010d0078140000095297",
  "a55a0105050e00a55a3412015200a3002489",
].map((hex) => Buffer.from(hex, "hex"));

test("STM32 二进制帧兼容任意切分和连续帧", () => {
  assert.equal(crc16CcittFalse(Buffer.from("123456789")), 0x29b1);
  const stream = Buffer.concat(firmware);
  const decoder = new FrameDecoder();
  const frames = decoder.push(stream);
  assert.equal(frames.length, firmware.length);
  assert.deepEqual(frames.map((f) => f.sequence), [...firmware.keys()]);
  assert.deepEqual(frames[5].reading, { status: "valid", distanceMm: 286 });
  assert.deepEqual(frames[6].reading, { status: "no_echo", distanceMm: null });
  assert.equal(frames[8].reading.calibrationPercent, 42);
  assert.equal(frames[8].reading.anglesDeg, null);
  assert.deepEqual(frames[9].biasMdps, { x: -129, y: 42, z: 1001 });
  assert.deepEqual(frames[10].reading.anglesDeg, { roll: -12.3, pitch: 45.6, turn: 90 });
  assert.deepEqual(frames[10].reading.accelRaw, { x: -123, y: 456, z: 16384 });
  assert.deepEqual(frames[10].reading.gyroRaw, { x: -321, y: 256, z: -133 });
  assert.equal(frames[10].reading.stationary, true);
  assert.equal(frames[14].uptimeMs, 0x12345aa5);
  for (let i = 0; i <= stream.length; i++) {
    const split = new FrameDecoder();
    assert.deepEqual([...split.push(stream.subarray(0, i)), ...split.push(stream.subarray(i))], frames);
    assert.deepEqual(split.diagnostics, { badFrames: 0, discardedBytes: 0 });
  }
});

test("错误长度、CRC 错误、噪声后恢复并跳过未知消息", () => {
  const parser = new FrameDecoder();
  const badCrc = Buffer.from(firmware[5]);
  badCrc[badCrc.length - 1] ^= 1;
  const oversized = Buffer.from(firmware[1]);
  oversized[4] = 100;
  const unknown = encodeFrame(0xf0, 0xfffe, 20, Uint8Array.of(0xa5, 0x5a));
  const noise = Buffer.from([0x66, 0x77, 0xa5]);
  assert.deepEqual(parser.push(noise), []);
  const result = parser.push(Buffer.concat([badCrc, oversized, firmware[5], unknown, firmware[14]]));
  assert.deepEqual(result.map((f) => f.kind), ["range", "unknown", "touch_calibration"]);
  assert.equal(result[1].sequence, 0xfffe);
  assert.equal(parser.diagnostics.badFrames, 2);
  assert.equal(parser.diagnostics.discardedBytes, noise.length + badCrc.length + oversized.length);
});

test("快照清除掉线 IMU 的姿态和零偏，并抑制重复故障记录", () => {
  const store = new TelemetryStore("serial", "COM8");
  store.setConnection(true);
  store.push(Buffer.concat(firmware.slice(0, 11)));
  assert.equal(store.snapshot.device.ready, true);
  assert.equal(store.snapshot.device.imuStatus, "ready");
  assert.equal(store.snapshot.imu.anglesDeg.turn, 90);
  store.push(Buffer.concat(firmware.slice(11)));
  assert.equal(store.snapshot.device.imuStatus, "unavailable");
  assert.equal(store.snapshot.imu, null);
  assert.equal(store.snapshot.imuBias, null);
  assert.equal(store.snapshot.events.at(-1).name, "imu_read_failed");
  assert.equal(store.snapshot.touchCalibration.rightX, 163);
  store.push(firmware[0]);
  assert.equal(store.snapshot.device.imuStatus, "unknown");
  assert.equal(store.snapshot.range, null);
  assert.equal(store.snapshot.touchCalibration, null);
  assert.equal(store.snapshot.diagnostics.frames, 16);
});

test("串口断开立即撤下测量值，保留事件和统计", () => {
  const store = new TelemetryStore("serial", "COM8");
  store.setConnection(true);
  store.push(Buffer.concat(firmware.slice(0, 11)));
  assert.equal(store.snapshot.imu.anglesDeg.turn, 90);
  store.push(firmware[14].subarray(0, 3));
  store.setConnection(false, "unplugged");
  for (const name of ["range", "imu", "imuBias", "touchCalibration", "lastFrame"]) {
    assert.equal(store.snapshot[name], null);
  }
  assert.equal(store.snapshot.device.ready, null);
  assert.equal(store.snapshot.connection.error, "unplugged");
  assert.equal(store.snapshot.diagnostics.frames, 11);
  assert.equal(store.snapshot.diagnostics.discardedBytes, 3);
  assert.ok(store.snapshot.events.some((event) => event.name === "board_ready"));
});

test("主时钟失败使用 V1 事件 11，并将设备标为未就绪", () => {
  const store = new TelemetryStore("serial");
  store.setConnection(true);
  store.push(encodeFrame(Message.Event, 1, 0, Uint8Array.of(11)));
  assert.equal(store.snapshot.device.ready, false);
  assert.equal(store.snapshot.events.at(-1).name, "clock_failed");
});

test("Web Serial 适配器打开 115200 8N1、读帧且释放串口", async () => {
  let controller;
  const stream = new ReadableStream({ start(value) { controller = value; } });
  let closeCount = 0;
  const port = {
    readable: stream,
    async open(options) {
      assert.deepEqual(options, {
        baudRate: 115200, dataBits: 8, stopBits: 1, parity: "none", flowControl: "none",
      });
    },
    async close() {
      assert.equal(stream.locked, false);
      closeCount++;
    },
  };
  const original = Object.getOwnPropertyDescriptor(globalThis, "navigator");
  Object.defineProperty(globalThis, "navigator", {
    configurable: true,
    value: { serial: { requestPort: async () => port } },
  });
  try {
    const serialStore = new TelemetryStore("web_serial");
    const pending = connectWebSerial(serialStore);
    await assert.rejects(connectWebSerial(serialStore), /already connected or opening/);
    const { store, disconnect } = await pending;
    controller.enqueue(firmware[5].subarray(0, 3));
    controller.enqueue(firmware[5].subarray(3));
    await waitFor(() => store.snapshot.range?.distanceMm === 286);
    await disconnect();
    assert.equal(closeCount, 1);
    assert.equal(store.snapshot.connection.connected, false);
    assert.equal(store.snapshot.range, null);
  } finally {
    if (original) Object.defineProperty(globalThis, "navigator", original);
    else delete globalThis.navigator;
  }
});

async function waitFor(predicate, timeout = 1500) {
  const deadline = performance.now() + timeout;
  while (!predicate() && performance.now() < deadline) await delay(10);
  assert.ok(predicate(), "Timed out waiting for state");
}

test("Node 串口适配器使用串口模拟器验证掉线和重连", async () => {
  const path = "/HOMEGUARD-TEST";
  SerialPortMock.binding.createPort(path);
  const store = new TelemetryStore("serial", path);
  const ports = [];
  const stop = startSerial(store, path, (devicePath) => {
    const port = new SerialPortMock({ path: devicePath, baudRate: 115200, autoOpen: false });
    ports.push(port);
    return port;
  });
  try {
    await waitFor(() => store.snapshot.connection.connected);
    ports[0].port.emitData(firmware[5]);
    await waitFor(() => store.snapshot.range?.distanceMm === 286);
    await new Promise((resolve, reject) => ports[0].close((err) => err ? reject(err) : resolve()));
    await waitFor(() => !store.snapshot.connection.connected);
    assert.ok(store.snapshot.connection.error);
    await waitFor(() => store.snapshot.connection.connected, 3000);
    assert.equal(ports.length, 2);
    assert.equal(store.snapshot.range, null);
    ports[1].port.emitData(firmware[6]);
    await waitFor(() => store.snapshot.range?.status === "no_echo");
  } finally {
    await stop();
  }
});

test("演示数据通过同一解码器进入 HTTP 快照和 SSE", async () => {
  const origin = "http://localhost:5173";
  const store = new TelemetryStore("demo");
  const stop = startDemo(store);
  const server = createTelemetryServer(store, new Set([origin])).listen(0, "127.0.0.1");
  await once(server, "listening");
  const base = `http://127.0.0.1:${server.address().port}`;
  try {
    const denied = await fetch(`${base}/api/state`, { headers: { Origin: "http://localhost:3000" } });
    assert.equal(denied.status, 403);
    const first = await fetch(`${base}/api/state`, { headers: { Origin: origin } });
    assert.equal(first.headers.get("access-control-allow-origin"), origin);
    const snapshot = await first.json();
    assert.equal(snapshot.connection.source, "demo");
    assert.equal(snapshot.device.ready, true);
    assert.equal(snapshot.events[0].code, DeviceEvent.Boot);

    const sse = await fetch(`${base}/api/events`, { signal: AbortSignal.timeout(3000) });
    assert.match(sse.headers.get("content-type"), /^text\/event-stream/);
    const reader = sse.body.getReader();
    const decode = new TextDecoder();
    let text = "";
    while (!text.includes("\n\n")) {
      const { done, value } = await reader.read();
      assert.equal(done, false);
      text += decode.decode(value, { stream: true });
    }
    assert.match(text, /^id: [0-9]+\nevent: telemetry\ndata: /);
    assert.equal(JSON.parse(text.split("\n")[2].slice(6)).apiVersion, 1);
    await waitFor(() => store.snapshot.range?.status === "valid");
    await reader.cancel();
  } finally {
    stop();
    server.close();
    server.closeAllConnections();
  }
});

test("RTOS 安防与刷卡分片、非法枚举、状态过期及重启", () => {
  const store = new TelemetryStore("serial");
  store.setConnection(true);
  const bytes = Buffer.from("a55a01031a01000a00000000000000000000000000000000000000000000000000000000000d35a55a010603020014000000031e00418ea55a01070203001e0000000200ebe2a55a010603040028000000040000c37a", "hex");
  store.push(bytes.subarray(0, 48));
  store.push(bytes.subarray(48));
  const snap = store.snapshot || store.data;
  assert.equal(snap.device.imuStatus, "needs_reference");
  assert.equal(snap.security.doorState, "forced");
  assert.equal(snap.lastCard.source, "hce");
  assert.equal(snap.lastCard.allowed, false);
  assert.equal(snap.diagnostics.badFrames, 1);
  store.push(Buffer.from("a55a0102030500f005000001000095ba", "hex"));
  assert.equal((store.snapshot || store.data).security, null);
  store.push(Buffer.from("a55a01010100000000000001ad32", "hex"));
  assert.equal((store.snapshot || store.data).lastCard, null);
});

test("card results distinguish legacy allowlist, grant and rejection", () => {
  const store = new TelemetryStore("serial");
  store.setConnection(true);
  const results = ["denied", "unknown", "granted", "no_reference", "not_closed", "alarm"];
  results.forEach((result, code) => {
    store.push(encodeFrame(Message.Card, code, code, Uint8Array.of(1, code)));
    assert.equal(store.snapshot.lastCard.result, result);
    assert.equal(store.snapshot.lastCard.allowed, code !== 0);
  });
  store.push(encodeFrame(Message.Card, 6, 6, Uint8Array.of(1, 6)));
  assert.equal(store.snapshot.diagnostics.badFrames, 1);
  assert.equal(store.snapshot.lastCard.result, "alarm");
});
