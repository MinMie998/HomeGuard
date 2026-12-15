import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { test } from "node:test";
import vm from "node:vm";
import { TelemetryStore } from "../dist/telemetry.js";
import { Monitor } from "../dist/cli/model.js";
import { view } from "../dist/cli/view.js";

// 固定向量与文档一致。校验值独立计算，避免用被测编码器来验证自己。
const range = Buffer.from("a55a01020301004c040000007b005620", "hex");
const security = Buffer.from("a55a0106030200b004000001010004f1", "hex");
const noEcho = Buffer.from("a55a0102030300140500000100003839", "hex");
const card = Buffer.from("a55a01070204007805000001024ca1", "hex");

test("123 mm walkthrough: browser, backend and TUI agree across chunk boundaries", () => {
  const window = {};
  const context = vm.createContext({window, performance});
  for (const file of ["transport", "store"]) {
    const url = new URL("../../frontend/js/" + file + ".js", import.meta.url);
    vm.runInContext(readFileSync(url, "utf8"), context);
  }
  const browser = new window.HomeGuardTransport.LocalTelemetryStore("web_serial");
  const backend = new TelemetryStore("serial");
  const tui = new Monitor();
  tui.add({name:"source", host_ms:0, text:"serial"});
  const ui = window.HomeGuardStore;
  browser.setConnection(true);
  backend.setConnection(true);
  function send(chunk) {
    browser.push(chunk);
    backend.push(chunk);
    ui.applyTelemetrySnapshot(browser.data, 10);
    tui.add({name:"state", host_ms:100, data:backend.snapshot});
    return view(tui, 100, 0, "TEST");
  }
  send(range.subarray(0, 8));
  assert.equal(backend.snapshot.range, null);
  assert.equal(browser.data.range, null);
  const text = send(Buffer.concat([range.subarray(8), security]));
  for (const s of [browser.data, backend.snapshot]) {
    assert.equal(s.range.distanceMm, 123);
    assert.equal(s.security.doorState, "closed");
    assert.equal(s.security.nearAlarm, true);
    assert.equal(s.security.buzzerActive, false);
  }
  assert.equal(ui.state.distanceMm, 123);
  assert.match(text, /12\.3 cm/);
  assert.match(send(noEcho), /无回波/);
  assert.equal(ui.state.rangeStatus, "no_echo");
  const broken = Buffer.from(card);
  broken[14] ^= 1; // 修改 CRC，后接完整帧，验证重新同步
  send(Buffer.concat([broken, card]));
  for (const s of [browser.data, backend.snapshot]) {
    assert.equal(s.range.distanceMm, null);
    assert.equal(s.diagnostics.badFrames, 1);
    assert.equal(s.lastCard.result, "granted");
  }
});
