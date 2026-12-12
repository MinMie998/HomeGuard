import type { TelemetrySnapshot } from "../telemetry.js";

export const names = [
  "",
  "imu",
  "wait_ms",
  "bus_timeout",
  "hold_ms",
  "late_ms",
  "uart_drops",
  "queue",
  "stack",
  "comm_stack",
  "ui_ms",
  "command_drop",
  "page_us",
  "render_us",
  "sensor_parts_ms",
  "sensor_cycle_ms",
] as const;
type Trace = {
  name: (typeof names)[number];
  seq: number;
  tick: number;
  session: number;
  lost: number;
  a: number;
  b: number;
};
type Snapshot = Pick<
  TelemetrySnapshot,
  "connection" | "security" | "range" | "imu" | "lastCard" | "lastFrame" | "diagnostics"
> & {
  imuStatus?: string;
  device?: TelemetrySnapshot["device"];
  wifi?: { mode: string; rssiDbm: number | null };
  diagnostics: { missingFrames?: number; gatewayUptimeSec?: number; minFreeHeapBytes?: number };
};
export type Entry = { host_ms: number } & (
  | Trace
  | { name: "state"; data: Snapshot }
  | { name: "mark" }
  | { name: "link"; text: string }
  | { name: "source"; text: string }
);

// 与 tools/rtt/capture.py 共用 20 字节记录及 JSONL 格式。
export class Decoder {
  private tail = Buffer.alloc(0);
  private last?: Trace;
  private session = 0;
  *feed(bytes: Buffer): Generator<Trace> {
    const buf = Buffer.concat([this.tail, bytes]);
    let p = 0;
    while (p + 20 <= buf.length) {
      const name = names[buf[p + 2]];
      if (buf.readUInt16LE(p) !== 0x4748 || !name || buf[p + 3] !== 1) {
        p++;
        continue;
      }
      const seq = buf.readUInt32LE(p + 4),
        tick = buf.readUInt32LE(p + 8);
      const delta = this.last ? (seq - this.last.seq) >>> 0 : 1;
      const reset = this.last && (delta > 0x7fffffff || (tick - this.last.tick) >>> 0 > 0x7fffffff);
      if (reset) this.session++;
      this.last = {
        name,
        seq,
        tick,
        session: this.session,
        lost: reset ? 0 : Math.max(0, delta - 1),
        a: buf.readUInt32LE(p + 12),
        b: buf.readUInt32LE(p + 16),
      };
      p += 20;
      yield this.last;
    }
    this.tail = Buffer.from(buf.subarray(p));
  }
}

export function checkState(x: Snapshot) {
  if (typeof x?.connection?.connected !== "boolean" || !Number.isInteger(x.diagnostics?.frames))
    throw Error("无法识别 /api/state 数据");
  return x;
}

export function parseLine(line: string): Entry {
  const e = JSON.parse(line);
  if (!Number.isFinite(e?.host_ms) || e.host_ms < 0) throw Error("无效的记录时间");
  if (e.name === "state") checkState(e.data);
  else if (e.name === "link" || e.name === "source") {
    if (typeof e.text !== "string") throw Error("无效的来源");
  } else if (
    e.name !== "mark" &&
    !(
      e.name &&
      names.includes(e.name) &&
      [e.seq, e.tick, e.a, e.b, e.lost, e.session].every(
        (x) => Number.isInteger(x) && x >= 0 && x <= 0xffffffff,
      )
    )
  )
    throw Error("无法识别记录类型");
  return e;
}

function append(arr: number[], value: number) {
  arr.push(value);
  if (arr.length > 48) arr.shift();
}

export class Monitor {
  source = "RTT";
  link = "";
  state?: Snapshot;
  last = -Infinity;
  frame = -Infinity;
  rows = 0;
  lost = 0;
  gaps: number[] = [];
  distances: number[] = [];
  marks: number[] = [];
  log: string[] = [];
  peak: Record<string, number> = {};
  slow = 0;
  timeouts = 0;
  late = 0;
  private prev?: Trace;
  // 只保留最近五秒的 RTT 行。标记窗口仅保存聚合结果。
  private recent: (Trace & { host_ms: number })[] = [];
  private windows: { time: number; stats: Monitor }[] = [];
  constructor(private readonly captureWindows = true) {}
  private note(ms: number, msg: string) {
    this.log.unshift((ms / 1000).toFixed(2).padStart(8) + " s   " + msg);
    this.log.length = Math.min(40, this.log.length);
  }
  add(e: Entry) {
    const t = e.host_ms;
    if (e.name === "source") {
      this.source = e.text;
      return;
    }
    if (e.name === "mark") {
      this.marks.push(t);
      const stats = new Monitor(false);
      for (const row of this.recent) if (row.host_ms >= t - 5000) stats.add(row);
      this.windows.push({ time: t, stats });
      this.note(t, "操作标记 #" + this.marks.length);
      return;
    }
    if (e.name === "link") {
      this.note(t, e.text);
      this.link = e.text;
      this.last = this.frame = -Infinity;
      this.prev = undefined;
      for (const w of this.windows) w.stats.prev = undefined;
      this.recent = [];
      this.state = undefined;
      return;
    }
    this.link = "";
    if (e.name === "state") {
      const s = e.data,
        old = this.state;
      if (
        s.connection.connected !== old?.connection.connected ||
        s.connection.error !== old?.connection.error
      )
        this.note(t, s.connection.connected ? "已连接" : s.connection.error || "未连接");
      if (
        s.lastFrame &&
        (s.lastFrame.receivedAt !== old?.lastFrame?.receivedAt ||
          s.lastFrame.sequence !== old?.lastFrame?.sequence ||
          s.lastFrame.uptimeMs !== old?.lastFrame?.uptimeMs)
      ) {
        this.frame = t;
        if (typeof s.range?.distanceMm === "number") append(this.distances, s.range.distanceMm);
      }
      if (s.security && s.security.doorState !== old?.security?.doorState)
        this.note(t, "门状态 " + s.security.doorState);
      if (s.lastCard && s.lastCard.sequence !== old?.lastCard?.sequence)
        this.note(t, "RFID " + s.lastCard.result);
      this.state = s;
      if (s.connection.connected && s.lastFrame) this.last = this.frame;
      else this.last = this.frame = -Infinity;
      return;
    }
    this.last = t;
    if (this.captureWindows) {
      while (this.recent.length && (this.recent[0].host_ms < t - 5000 || this.recent.length >= 4096))
        this.recent.shift();
      this.recent.push(e);
      for (let i = this.windows.length - 1; i >= 0 && this.windows[i].time >= t - 5000; i--)
        this.windows[i].stats.add(e);
    }
    this.rows++;
    this.lost += e.lost;
    if (e.lost) this.note(t, "RTT 序号缺口 " + e.lost);
    const key = e.name;
    const extreme = (k: string, v: number, min = false) => {
      this.peak[k] = (min ? Math.min : Math.max)(this.peak[k] ?? v, v);
    };
    extreme(key, e.a, key === "stack" || key === "comm_stack");
    extreme(key + "B", e.b, key === "stack");
    if (key === "imu") {
      if (this.prev?.session === e.session) {
        const gap = (e.a - this.prev.a) >>> 0;
        append(this.gaps, gap);
        extreme("gap", gap);
        if (gap > 30) {
          this.slow++;
          this.note(t, "IMU 观测间隔 " + gap + " ms");
        }
      }
      this.prev = e;
    }
    if (key === "late_ms") this.late++;
    if (key === "bus_timeout") this.timeouts++;
    if (["bus_timeout", "command_drop", "ui_ms", "page_us", "late_ms"].includes(key))
      this.note(t, key + "  " + e.a + " / " + e.b);
  }
  highlights() {
    return this.windows.flatMap(({ time, stats }, i) =>
      stats.rows
        ? [
            "标记 #" + (i + 1) + " · " + time + " ms 前后各 5 秒（限已采集数据）",
            ...stats.summary().slice(0, -1),
          ]
        : [],
    );
  }
  summary() {
    const v = (k: string) => this.peak[k] ?? "—";
    const d = this.state?.diagnostics;
    return [
      ...(d
        ? ["末次快照累计帧 / 坏帧 / 未知帧    " + [d.frames, d.badFrames, d.unknownFrames].join(" / ")]
        : []),
      ...(this.rows
        ? [
            "RTT 记录 / 序号缺口    " + this.rows + " / " + this.lost,
            "IMU 最大观测间隔    " + v("gap") + " ms    超过 30 ms 共 " + this.slow + " 次",
            "I2C 最长等待    " + v("wait_ms") + " ms    超时记录 " + this.timeouts + " 次",
            "调度超期记录    " + this.late + " 次    最长 " + v("late_ms") + " ms",
            "栈最小余量 B    Sensor " +
              v("stack") +
              "   LVGL " +
              v("stackB") +
              "   Comm " +
              v("comm_stack"),
            "Sensor 整轮 / 采集 / 读卡峰值 ms    " +
              [v("sensor_cycle_ms"), v("sensor_parts_ms"), v("sensor_parts_msB")].join(" / "),
            "最长切页 us    " + v("page_us") + "    最大提交 B    " + v("page_usB"),
            "渲染 / 复制峰值 us    " + v("render_us") + " / " + v("render_usB"),
            "串口丢弃累计峰值 PC / ESP    " + v("uart_drops") + " / " + v("uart_dropsB"),
            "队列 / 非周期丢弃累计峰值    " + v("queue") + " / " + v("sensor_cycle_msB"),
          ]
        : []),
      ...(!d && !this.rows ? ["尚未收到数据"] : []),
      "操作标记 ms    " + (this.marks.join(", ") || "—"),
    ];
  }
}
