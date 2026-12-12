import assert from "node:assert/strict";
import { readFile } from "node:fs/promises";
import { test } from "node:test";
import vm from "node:vm";

const host = new URL("../desktop/frontend/js/", import.meta.url);
const scripts = Object.fromEntries(await Promise.all(["app", "store", "transport"].map(async (name) =>
  [name, await readFile(new URL(name + ".js", host), "utf8")])));
const online = {
  connection: { source: "serial", connected: true, port: "COM8" },
  device: { ready: true, imuStatus: "ready" },
  lastFrame: { sequence: 2, uptimeMs: 120 },
  range: { status: "valid", distanceMm: 245, sequence: 1, uptimeMs: 100 },
  imu: {
    calibrated: true, anglesDeg: { roll: 0, pitch: 0, turn: 25 },
    sequence: 2, uptimeMs: 120
  }, diagnostics: { frames: 2 },
};

function load(names, extensions = {}) {
  const window = { location: { protocol: "http:" } };
  const context = vm.createContext({ window, performance, ...extensions });
  for (const name of names) vm.runInContext(scripts[name], context, { filename: name + ".js" });
  return { window, context };
}

test("SSE uses the initial stream snapshot and releases the connection", () => {
  let connection;
  class EventSource {
    constructor(url) { this.url = url; connection = this; }
    addEventListener(type, listener) { assert.equal(type, "telemetry"); this.listener = listener; }
    close() { this.closed = true; }
  }
  const { window } = load(["transport"], { EventSource, fetch() { assert.fail("Parallel HTTP fetch"); } });
  const snapshots = [];
  const handle = window.HomeGuardTransport.connectBackendSSE("http://localhost:8787/",
    (snapshot) => snapshots.push(snapshot));
  assert.equal(connection.url, "http://localhost:8787/api/events");
  connection.listener({ data: '{"revision":5}' });
  connection.listener({ data: '{"revision":6}' });
  handle.disconnect();
  connection.listener({ data: '{"revision":7}' });
  assert.deepEqual(snapshots.map((item) => item.revision), [5, 6]);
  assert.ok(connection.closed);
});

test("disconnect clears measurements and bounds the event deduplication cache", () => {
  const { window } = load(["store", "transport"]);
  const transportStore = new window.HomeGuardTransport.LocalTelemetryStore("web_serial");
  transportStore.setConnection(true);
  transportStore.push(Buffer.from("a55a010203050078000000001e01adc6", "hex"));
  assert.equal(transportStore.data.range.distanceMm, 286);
  transportStore.setConnection(false, "unplugged");
  assert.equal(transportStore.data.range, null);

  const { state, setMode, applyTelemetrySnapshot } = window.HomeGuardStore;
  setMode("backend_sse");
  applyTelemetrySnapshot(online, 10);
  assert.equal(state.imu.turnDeg, 25);
  assert.equal(state.derived.doorOpen, true);
  applyTelemetrySnapshot({ ...online, connection: { ...online.connection, connected: false } }, 0);
  assert.equal(state.rangeStatus, "pending");
  assert.equal(state.imu.ready, false);
  assert.equal(state.imu.turnDeg, 0);
  assert.equal(state.derived.ledGreen, false);

  applyTelemetrySnapshot({ ...online, device: { ready: false }, imu: null, range: null }, 0);
  assert.equal(state.derived.headline, "STM32 初始化失败");

  for (let i = 0; i < 160; i++) {
    applyTelemetrySnapshot({ ...online, events: [{ sequence: i, uptimeMs: i, code: 2, name: "board_ready" }] }, 10);
  }
  assert.ok(state.live._seenEventKeys.size <= 112);
});

test("a late Web Serial chooser cannot replace a newer SSE connection", async () => {
  const nodes = new Map();
  const element = (id) => {
    if (!nodes.has(id)) {
      const events = {};
      nodes.set(id, {
        events, classList: { toggle() {}, remove() {} }, setAttribute() {},
        addEventListener(type, callback) { events[type] = callback; },
      });
    }
    return nodes.get(id);
  };
  const document = { getElementById: element, querySelectorAll: () => [], body: element("body") };
  const { window, context } = load(["store"], { document });
  let completeSerial, staleClosed = 0, sseSnapshot;
  const stub = function () {};
  window.Simulator = { state: { targetDistCm: 0, targetTurnDeg: 0, targetRollDeg: 0, targetPitchDeg: 0 } };
  window.Radar25DRenderer = window.Imu3DRenderer = window.ChartsRenderer = stub;
  window.requestAnimationFrame = stub;
  window.HomeGuardTransport = {
    FrameRateTracker: function () { this.reset = stub; this.record = () => 0; },
    hasWebSerial: () => true,
    connectWebSerial: () => new Promise((resolve) => { completeSerial = resolve; }),
    connectBackendSSE: (_url, onSnapshot) => { sseSnapshot = onSnapshot; return { disconnect: stub }; },
  };
  vm.runInContext(scripts.app, context, { filename: "app.js" });
  element("btn-connect-serial").events.click();
  element("btn-connect-sse").events.click();
  await Promise.resolve();
  sseSnapshot(online);
  completeSerial({ store: { data: online }, disconnect: async () => { staleClosed++; } });
  await new Promise((resolve) => setImmediate(resolve));
  assert.equal(window.HomeGuardStore.state.mode, "backend_sse");
  assert.equal(staleClosed, 1);
  assert.equal(element("btn-connect-serial").disabled, false);
});

test("RTOS 安防与刷卡分片、非法枚举、状态过期及重启", () => {
  const { window } = load(["transport", "store"]);
  const store = new window.HomeGuardTransport.LocalTelemetryStore("web_serial");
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
  const ui = window.HomeGuardStore;
  ui.setMode("web_serial");
  ui.applyTelemetrySnapshot(snap, 10);
  assert.equal(ui.state.derived.doorState, "forced_open");
  assert.equal(ui.state.derived.buzzerOn, true);
  assert.equal(ui.state.rfidState, "invalid");
  store.push(Buffer.from("a55a0102030500f005000001000095ba", "hex"));
  assert.equal((store.snapshot || store.data).security, null);
  store.push(Buffer.from("a55a01010100000000000001ad32", "hex"));
  assert.equal((store.snapshot || store.data).lastCard, null);
});

test("名单命中不等于授权，蜂鸣器停顿仍显示告警模式", () => {
  const { window } = load(["transport", "store"]);
  const store = new window.HomeGuardTransport.LocalTelemetryStore("web_serial");
  const ui = window.HomeGuardStore;
  store.setConnection(true);
  ui.setMode("web_serial");
  function update(hex) {
    store.push(Buffer.from(hex, "hex"));
    const snap = store.snapshot || store.data;
    ui.applyTelemetrySnapshot(snap, 10);
    return snap.lastCard;
  }
  const blocked = update("a55a010603010001000000011200d4c6a55a0107020200020000000105a9b1");
  assert.equal(blocked.allowed, true);
  assert.equal(blocked.result, "alarm");
  assert.equal(ui.state.derived.buzzerOn, true);
  assert.notEqual(ui.state.rfidState, "valid");
  assert.equal(update("a55a01070203000300000002010da6").result, "unknown");
  assert.notEqual(ui.state.rfidState, "valid");
  assert.equal(update("a55a01060304000400000001100459eea55a0107020500050000000202449b").result, "granted");
  assert.equal(ui.state.rfidState, "valid");
  assert.equal(ui.state.derived.buzzerOn, false);
});
