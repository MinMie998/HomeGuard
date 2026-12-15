import { createConnection } from "node:net";
import { setTimeout as wait } from "node:timers/promises";
import { startDemo, startSerial } from "../source.js";
import { TelemetryStore } from "../telemetry.js";
import { checkState, Decoder } from "./model.js";
import type { Entry } from "./model.js";

type WithoutTime<T> = T extends Entry ? Omit<T, "host_ms"> : never;
type Emit = (e: WithoutTime<Entry>) => void;
const errorText = (err: unknown) => (err instanceof Error ? err.message : String(err));

export async function input(mode: string, target: string, emit: Emit, signal: AbortSignal) {
  if (signal.aborted) return;
  if (mode === "demo" || mode === "serial") {
    const store = new TelemetryStore(mode, target || null);
    const unsubscribe = store.subscribe((data) => {
      if (mode !== "demo" || !data.lastFrame) return emit({ name: "state", data });
      const phase = data.lastFrame.uptimeMs % 12000;
      const nearAlarm = (data.range?.distanceMm ?? Infinity) < 300;
      const stamp = data.lastFrame;
      const security = {
        ...stamp,
        doorState: phase >= 6000 && phase < 9000 ? ("authorized" as const) : ("closed" as const),
        nearAlarm,
        doorAlarm: false,
        buzzerActive: false,
        needsReference: false,
        rfidOnline: true,
        authorizationSeconds: phase >= 4000 && phase < 6000 ? Math.ceil((8000 - phase) / 1000) : 0,
      };
      emit({ name: "state", data: { ...data, security } });
    });
    const stop = mode === "demo" ? startDemo(store) : startSerial(store, target);
    await new Promise<void>((resolve) =>
      signal.addEventListener("abort", () => resolve(), { once: true }),
    );
    unsubscribe();
    await stop();
    return;
  }
  if (mode === "demo-rtt") {
    let seq = 0,
      tick = 0;
    const decoder = new Decoder();
    while (!signal.aborted) {
      const sample = (kind: number, a: number, b = 0) => {
        const frame = Buffer.alloc(20);
        frame.write("HG");
        frame[2] = kind;
        frame[3] = 1;
        [seq++, tick, a, b].forEach((v, i) => frame.writeUInt32LE(v >>> 0, 4 + i * 4));
        for (const e of decoder.feed(frame)) emit(e);
      };
      for (let i = 0; i < 50 && !signal.aborted; i++) {
        tick += i === 42 ? 34 : 20;
        sample(1, tick);
        if (i === 0) {
          sample(8, 1420, 2632);
          sample(9, 860);
          sample(14, 2, 4);
          sample(15, 6);
          sample(13, 3200 + (tick % 800), 1200);
          sample(12, 18600, 153600);
          sample(6, 0);
          sample(7, 0);
        }
        await wait(20, undefined, { signal });
      }
    }
    return;
  }
  let previousError = "";
  while (!signal.aborted) {
    try {
      if (mode === "rtt") {
        const socket = createConnection({ host: "127.0.0.1", port: 9090, signal });
        const decoder = new Decoder();
        try {
          for await (const chunk of socket) {
            for (const e of decoder.feed(chunk)) {
              previousError = "";
              emit(e);
            }
          }
          throw Error("RTT 已断开");
        } finally {
          socket.destroy();
        }
      }
      const response = await fetch(new URL("/api/state", target), {
        signal: AbortSignal.any([signal, AbortSignal.timeout(1800)]),
        redirect: "error",
      });
      if (!response.ok) {
        await response.body?.cancel();
        throw Error("HTTP " + response.status);
      }
      const data = checkState(await response.json());
      // 后端从串口取数，端口打开后固件可能已经停发。首次接入也要检查时间。
      if (data.lastFrame?.receivedAt && Date.now() - Date.parse(data.lastFrame.receivedAt) >= 1500) {
        data.connection = { ...data.connection, connected: false, error: "上游遥测已超时" };
      }
      emit({ name: "state", data });
      previousError = "";
    } catch (err) {
      if (signal.aborted) return;
      const text = errorText(err);
      if (previousError !== text) emit({ name: "link", text });
      previousError = text;
    }
    await wait(previousError ? 1000 : 400, undefined, { signal });
  }
}
