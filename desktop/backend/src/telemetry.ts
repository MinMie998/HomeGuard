import { DeviceEvent, FrameDecoder, PROTOCOL_VERSION } from "./protocol.js";
import type { SecurityReading, CardReading, Axis3, DecoderStats, ImuReading, RangeReading, TouchCalibration } from "./protocol.js";

export type Source = "serial" | "web_serial" | "demo";

interface Stamp {
  sequence: number;
  uptimeMs: number;
  receivedAt: string;
}

interface DeviceState {
  ready: boolean | null;
  lcdReady: boolean | null;
  touchReady: boolean | null;
  imuStatus: "unknown" | "calibrating" | "ready" | "unavailable" | "needs_reference";
}

interface Connection {
  source: Source;
  port: string | null;
  connected: boolean;
  error: string | null;
}

export interface TelemetrySnapshot {
  apiVersion: 1;
  protocolVersion: number;
  revision: number;
  connection: Connection;
  device: DeviceState;
  lastFrame: Stamp | null;
  security: (SecurityReading & Stamp) | null;
  lastCard: (CardReading & Stamp) | null;
  range: (RangeReading & Stamp) | null;
  imu: (ImuReading & Stamp) | null;
  imuBias: { biasMdps: Axis3 } & Stamp | null;
  touchCalibration: (TouchCalibration & Stamp) | null;
  events: ReadonlyArray<{ code: number; name: string } & Stamp>;
  diagnostics: DecoderStats & { frames: number; unknownFrames: number };
}

const UNKNOWN_DEVICE = {
  ready: null, lcdReady: null, touchReady: null, imuStatus: "unknown",
} as const;

type Listener = (snapshot: TelemetrySnapshot) => void;

export class TelemetryStore {
  private readonly decoder = new FrameDecoder();
  private readonly listeners = new Set<Listener>();
  private data: TelemetrySnapshot;

  constructor(source: Source, port: string | null = null) {
    this.data = {
      apiVersion: 1,
      protocolVersion: PROTOCOL_VERSION,
      revision: 0,
      connection: { source, port, connected: false, error: null },
      device: UNKNOWN_DEVICE,
      lastFrame: null,
      range: null,
      imu: null,
      imuBias: null,
      security: null, lastCard: null,
      touchCalibration: null,
      events: [],
      diagnostics: { frames: 0, unknownFrames: 0, ...this.decoder.diagnostics },
    };
  }

  get snapshot(): TelemetrySnapshot {
    return this.data;
  }

  subscribe(listener: Listener): () => void {
    this.listeners.add(listener);
    listener(this.data);
    return () => this.listeners.delete(listener);
  }

  setConnection(connected: boolean, error: string | null = null): void {
    const before = this.data.connection;
    if (before.connected === connected && before.error === error) return;
    if (before.connected !== connected) {
      this.decoder.discardPartialFrame();
      this.resetMeasurements();
    }
    this.data = {
      ...this.data,
      connection: { ...before, connected, error },
      diagnostics: { ...this.data.diagnostics, ...this.decoder.diagnostics },
    };
    this.publish();
  }

  push(bytes: Uint8Array): void {
    const frames = this.decoder.push(bytes);
    const stats = this.decoder.diagnostics;
    const diagnostics = this.data.diagnostics;
    if (frames.length === 0 &&
        stats.badFrames === diagnostics.badFrames && stats.discardedBytes === diagnostics.discardedBytes) {
      return;
    }

    const receivedAt = new Date().toISOString();
    let unknown = 0;
    for (const frame of frames) {
      const stamp = { sequence: frame.sequence, uptimeMs: frame.uptimeMs, receivedAt };
      switch (frame.kind) {
        case "security":
          this.data = { ...this.data, security: { ...frame.reading, ...stamp } };
          break;
        case "card":
          this.data = { ...this.data, lastCard: { ...frame.reading, ...stamp } };
          break;
        case "event":
          this.applyEvent(frame.code, frame.name, stamp);
          break;
        case "range":
          this.data = { ...this.data, range: { ...frame.reading, ...stamp } };
          break;
        case "imu":
          this.data = {
            ...this.data,
            device: { ...this.data.device, imuStatus: frame.reading.calibrated ? "ready" : "calibrating" },
            imu: { ...frame.reading, ...stamp },
          };
          break;
        case "imu_bias":
          this.data = { ...this.data, imuBias: { biasMdps: frame.biasMdps, ...stamp } };
          break;
        case "touch_calibration":
          this.data = { ...this.data, touchCalibration: { ...frame.calibration, ...stamp } };
          break;
        case "unknown":
          unknown++;
          break;
      }
      const security = this.data.security;
      if (security && ((frame.uptimeMs - security.uptimeMs) >>> 0) >= 1500) {
        this.data = { ...this.data, security: null };
      }
      const status = this.data.device.imuStatus;
      if (status === "calibrating" || status === "needs_reference") {
        this.data = { ...this.data, device: { ...this.data.device,
          imuStatus: this.data.security?.needsReference ? "needs_reference" : "calibrating" } };
      }
      this.data = { ...this.data, lastFrame: stamp };
    }

    this.data = {
      ...this.data,
      diagnostics: {
        ...stats,
        frames: diagnostics.frames + frames.length,
        unknownFrames: diagnostics.unknownFrames + unknown,
      },
    };
    this.publish();
  }

  private resetMeasurements(): void {
    this.data = {
      ...this.data, device: UNKNOWN_DEVICE, lastFrame: null,
      range: null, imu: null, imuBias: null, touchCalibration: null, security: null, lastCard: null,
    };
  }

  private applyEvent(code: number, name: string, stamp: Stamp): void {
    if (code === DeviceEvent.Boot) this.resetMeasurements();

    let device = { ...this.data.device };
    let imu = this.data.imu;
    let imuBias = this.data.imuBias;
    switch (code) {
      case DeviceEvent.BoardReady:
        device.ready = true;
        break;
      case DeviceEvent.TickFailed:
      case DeviceEvent.ClockFailed:
        device.ready = false;
        break;
      case DeviceEvent.LcdReady:
        device.lcdReady = true;
        break;
      case DeviceEvent.TouchReady:
      case DeviceEvent.TouchFailed:
        device.touchReady = code === DeviceEvent.TouchReady;
        break;
      case DeviceEvent.ImuFound:
      case DeviceEvent.ImuZeroRequested:
        device.imuStatus = "calibrating";
        imu = null;
        imuBias = null;
        break;
      case DeviceEvent.ImuUnavailable:
      case DeviceEvent.ImuReadFailed:
        // 延迟连接也能收到离线状态，持续重试时保留第一次故障记录。
        if (code === DeviceEvent.ImuUnavailable && device.imuStatus === "unavailable") return;
        device.imuStatus = "unavailable";
        imu = null;
        imuBias = null;
        break;
    }
    this.data = {
      ...this.data, device, imu, imuBias,
      events: [...this.data.events.slice(-31), { code, name, ...stamp }],
    };
  }

  private publish(): void {
    const snapshot = { ...this.data, revision: this.data.revision + 1 };
    this.data = snapshot;
    for (const listener of this.listeners) listener(snapshot);
  }
}
