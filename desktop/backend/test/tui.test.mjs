import test from "node:test";
import assert from "node:assert/strict";
import { createServer } from "node:http";
import { once } from "node:events";
import { spawnSync } from "node:child_process";
import { Decoder, Monitor, parseLine } from "../dist/cli/model.js";
import { view } from "../dist/cli/view.js";
import { input } from "../dist/cli/inputs.js";
import { TelemetryStore } from "../dist/telemetry.js";

function frame(seq, tick, kind = 1, b = 0) {
  const data = Buffer.alloc(20);
  data.write("HG");
  data[2] = kind;
  data[3] = 1;
  [seq, tick, tick, b].forEach((v, i) => data.writeUInt32LE(v, 4 + i * 4));
  return data;
}

test("RTT resync, fragmented records, wrap, missing records and restart", () => {
  const dec = new Decoder();
  const data = Buffer.concat([
    Buffer.of(3, 4, 5),
    frame(1, 0, 18),
    frame(0xffffffff, 0xfffffff8),
    frame(0, 12),
    frame(3, 50),
    frame(0, 2),
  ]);
  const rows = [];
  for (const b of data) rows.push(...dec.feed(Buffer.of(b)));
  assert.deepEqual(
    rows.map((r) => r.lost),
    [0, 0, 2, 0],
  );
  assert.equal(rows.at(-1).session, 1);
  const m = new Monitor();
  rows.forEach((r, i) => m.add(parseLine(JSON.stringify({ ...r, host_ms: i }))));
  assert.deepEqual(m.gaps, [20, 38]);
  assert.equal(m.slow, 1);
  assert.equal(m.lost, 2);
});

test("F8 window limits and disconnect boundary", () => {
  const m = new Monitor();
  const dec = new Decoder();
  let seq = 0;
  function add(t) {
    m.add({ ...Array.from(dec.feed(frame(seq++, t)))[0], host_ms: t });
  }
  add(1);
  add(1000);
  add(1020);
  m.add({ name: "mark", host_ms: 6000 });
  m.add({ name: "link", text: "lost", host_ms: 6100 });
  add(10980);
  add(11000);
  add(11001);
  assert.match(m.highlights().join("\n"), /4 \/ 0/);
  assert.match(m.highlights().join("\n"), /20 ms/);
});

test("stale snapshots hide live measurements, terminal control characters are stripped", () => {
  const m = new Monitor();
  const data = new TelemetryStore("serial").snapshot;
  data.connection.connected = true;
  data.lastFrame = { uptimeMs: 2, sequence: 3, receivedAt: "time" };
  data.range = { ...data.lastFrame, distanceMm: 489, status: "valid" };
  m.add({ name: "source", text: "\x1b]bad\x07", host_ms: 0 });
  m.add({ name: "state", data, host_ms: 0 });
  m.add({ name: "state", data, host_ms: 1400 });
  assert.match(view(m, 100, 0, ""), /48.9 cm/);
  assert.doesNotMatch(view(m, 1600, 0, ""), /48.9 cm|\x1b\]bad/);
  assert.throws(() => parseLine('{"name":"imu","host_ms":0}'));
});

test("HTTP input recovers after gateway outage without concurrent requests", async () => {
  let n = 0;
  const server = createServer((req, res) => {
    if (!n++) return res.writeHead(503).end();
    res.end(JSON.stringify({ connection: { connected: true }, diagnostics: { frames: 3 } }));
  });
  server.listen(0, "127.0.0.1");
  await once(server, "listening");
  const ctrl = new AbortController();
  const timer = setTimeout(() => ctrl.abort(), 3500);
  const events = [];
  try {
    await input(
      "http",
      "http://127.0.0.1:" + server.address().port,
      (e) => {
        events.push(e.name);
        if (e.name === "state") ctrl.abort();
      },
      ctrl.signal,
    ).catch((e) => {
      if (e.name !== "AbortError") throw e;
    });
    assert.deepEqual(events, ["link", "state"]);
  } finally {
    clearTimeout(timer);
    server.close();
  }
});

test("CLI rejects ambiguous inputs and exits on timed demo", () => {
  const run = (...args) =>
    spawnSync(process.execPath, ["dist/cli/main.js", ...args], { encoding: "utf8", timeout: 5000 });
  assert.equal(run("serial").status, 1);
  assert.equal(run("http", "http://user:pw@localhost").status, 1);
  assert.equal(run("replay", "missing.jsonl").status, 1);
  const demo = run("demo-rtt", "--duration", "0.15");
  assert.equal(demo.status, 0, demo.stderr);
  assert.match(demo.stdout, /1420/);
});
