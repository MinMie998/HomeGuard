export const BAUD_RATE = 115200;
export const PROTOCOL_VERSION = 1;

const SYNC_FIRST = 0xa5;
const SYNC_SECOND = 0x5a;
const HEADER_SIZE = 11;
const FRAME_OVERHEAD = HEADER_SIZE + 2;
const MAX_PAYLOAD_SIZE = 32;

export const Message = {
  Event: 0x01,
  Range: 0x02,
  Imu: 0x03,
  ImuBias: 0x04,
  TouchCalibration: 0x05,
  Security: 6,
  Card: 7,
} as const;

export const DeviceEvent = {
  Boot: 1,
  BoardReady: 2,
  TickFailed: 3,
  LcdReady: 4,
  TouchReady: 5,
  TouchFailed: 6,
  ImuFound: 7,
  ImuZeroRequested: 8,
  ImuUnavailable: 9,
  ImuReadFailed: 10,
  ClockFailed: 11,
} as const;

const eventNames: Readonly<Record<number, string>> = {
  [DeviceEvent.Boot]: "boot",
  [DeviceEvent.BoardReady]: "board_ready",
  [DeviceEvent.TickFailed]: "tick_failed",
  [DeviceEvent.LcdReady]: "lcd_ready",
  [DeviceEvent.TouchReady]: "touch_ready",
  [DeviceEvent.TouchFailed]: "touch_failed",
  [DeviceEvent.ImuFound]: "imu_found",
  [DeviceEvent.ImuZeroRequested]: "imu_zero_requested",
  [DeviceEvent.ImuUnavailable]: "imu_unavailable",
  [DeviceEvent.ImuReadFailed]: "imu_read_failed",
  [DeviceEvent.ClockFailed]: "clock_failed",
};

const PAYLOAD_SIZES: Readonly<Record<number, number>> = {
  [Message.Event]: 1,
  [Message.Range]: 3,
  [Message.Imu]: 26,
  [Message.ImuBias]: 12,
  [Message.TouchCalibration]: 5,
  [Message.Security]: 3,
  [Message.Card]: 2,
};

export interface Axis3 {
  x: number;
  y: number;
  z: number;
}

export interface RangeReading {
  status: "valid" | "no_echo" | "out_of_range";
  distanceMm: number | null;
}

export interface ImuReading {
  calibrated: boolean;
  stationary: boolean | null;
  calibrationPercent: number;
  accelRaw: Axis3;
  gyroRaw: Axis3;
  anglesDeg: { roll: number; pitch: number; turn: number } | null;
}

export interface TouchCalibration {
  source: "default" | "measured";
  leftX: number;
  rightX: number;
}

export interface SecurityReading {
  doorState: "unknown" | "closed" | "authorized" | "forced";
  nearAlarm: boolean;
  doorAlarm: boolean;
  buzzerActive: boolean;
  needsReference: boolean;
  rfidOnline: boolean;
  authorizationSeconds: number;
}

export interface CardReading {
  source: "physical" | "hce";
  allowed: boolean;
  result: "denied" | "unknown" | "granted" | "no_reference" | "not_closed" | "alarm";
}

type Payload =
  | { kind: "security"; reading: SecurityReading }
  | { kind: "card"; reading: CardReading }
  | { kind: "event"; code: number; name: string }
  | { kind: "range"; reading: RangeReading }
  | { kind: "imu"; reading: ImuReading }
  | { kind: "imu_bias"; biasMdps: Axis3 }
  | { kind: "touch_calibration"; calibration: TouchCalibration }
  | { kind: "unknown"; type: number };

export type TelemetryFrame = Payload & {
  sequence: number;
  uptimeMs: number;
};

export interface DecoderStats {
  badFrames: number;
  discardedBytes: number;
}

export function crc16CcittFalse(bytes: Uint8Array): number {
  let crc = 0xffff;
  for (const byte of bytes) {
    crc ^= byte << 8;
    for (let bit = 0; bit < 8; bit++) {
      crc = ((crc << 1) ^ (crc & 0x8000 ? 0x1021 : 0)) & 0xffff;
    }
  }
  return crc;
}

function decodePayload(type: number, data: DataView): Payload | null {
  switch (type) {
    case Message.Event: {
      const code = data.getUint8(0);
      return { kind: "event", code, name: eventNames[code] ?? "unknown" };
    }
    case Message.Range: {
      const status = (["valid", "no_echo", "out_of_range"] as const)[data.getUint8(0)];
      if (status === undefined) return null;
      return {
        kind: "range",
        reading: { status, distanceMm: status === "valid" ? data.getUint16(1, true) : null },
      };
    }
    case Message.Imu: {
      const flags = data.getUint8(0);
      const calibrationPercent = data.getUint8(1);
      if (![0, 1, 3].includes(flags) || calibrationPercent > 100) return null;
      const calibrated = (flags & 1) !== 0;
      return {
        kind: "imu",
        reading: {
          calibrated, calibrationPercent,
          stationary: calibrated ? (flags & 2) !== 0 : null,
          accelRaw: {
            x: data.getInt16(2, true), y: data.getInt16(4, true), z: data.getInt16(6, true),
          },
          gyroRaw: {
            x: data.getInt16(8, true), y: data.getInt16(10, true), z: data.getInt16(12, true),
          },
          anglesDeg: calibrated ? {
            roll: data.getInt32(14, true) / 10,
            pitch: data.getInt32(18, true) / 10,
            turn: data.getInt32(22, true) / 10,
          } : null,
        },
      };
    }
    case Message.ImuBias:
      return {
        kind: "imu_bias",
        biasMdps: {
          x: data.getInt32(0, true), y: data.getInt32(4, true), z: data.getInt32(8, true),
        },
      };
    case Message.Security: {
      const door = data.getUint8(0), flags = data.getUint8(1), seconds = data.getUint8(2);
      const doorState = (["unknown", "closed", "authorized", "forced"] as const)[door];
      if (!doorState || flags > 31 || seconds > 4) return null;
      return { kind: "security", reading: {
        doorState, nearAlarm: !!(flags & 1), doorAlarm: !!(flags & 2),
        buzzerActive: !!(flags & 4), needsReference: !!(flags & 8),
        rfidOnline: !!(flags & 16), authorizationSeconds: seconds
      } };
    }
    case Message.Card: {
      const source = data.getUint8(0), result = data.getUint8(1);
      if ((source !== 1 && source !== 2) || result > 5) return null;
      return { kind: "card", reading: { source: source === 1 ? "physical" : "hce", allowed: !!result,
        result: (["denied", "unknown", "granted", "no_reference", "not_closed", "alarm"] as const)[result] } };
    }
    case Message.TouchCalibration: {
      const source = (["default", "measured"] as const)[data.getUint8(0)];
      if (source === undefined) return null;
      return {
        kind: "touch_calibration",
        calibration: { source, leftX: data.getUint16(1, true), rightX: data.getUint16(3, true) },
      };
    }
    default:
      return { kind: "unknown", type };
  }
}

export class FrameDecoder {
  private pending = new Uint8Array(0);
  private badFrames = 0;
  private discardedBytes = 0;

  get diagnostics(): DecoderStats {
    return { badFrames: this.badFrames, discardedBytes: this.discardedBytes };
  }

  discardPartialFrame(): void {
    this.discardedBytes += this.pending.length;
    this.pending = new Uint8Array(0);
  }

  push(chunk: Uint8Array): TelemetryFrame[] {
    const bytes = new Uint8Array(this.pending.length + chunk.length);
    bytes.set(this.pending);
    bytes.set(chunk, this.pending.length);
    const view = new DataView(bytes.buffer);
    const frames: TelemetryFrame[] = [];
    let offset = 0;

    while (offset < bytes.length) {
      const sync = bytes.indexOf(SYNC_FIRST, offset);
      if (sync === -1) {
        this.discardedBytes += bytes.length - offset;
        offset = bytes.length;
        break;
      }
      this.discardedBytes += sync - offset;
      offset = sync;
      if (bytes.length - offset < 2) break;
      if (bytes[offset + 1] !== SYNC_SECOND) {
        this.discardedBytes++;
        offset++;
        continue;
      }
      if (bytes.length - offset < HEADER_SIZE) break;

      const type = bytes[offset + 3];
      const length = bytes[offset + 4];
      const expectedSize = PAYLOAD_SIZES[type];
      const size = FRAME_OVERHEAD + length;
      const invalidHeader = bytes[offset + 2] !== PROTOCOL_VERSION || length > MAX_PAYLOAD_SIZE ||
        (expectedSize !== undefined && length !== expectedSize);
      if (!invalidHeader && bytes.length - offset < size) break;

      const crcOffset = offset + HEADER_SIZE + length;
      if (invalidHeader || view.getUint16(crcOffset, true) !==
          crc16CcittFalse(bytes.subarray(offset + 2, crcOffset))) {
        // 只跳过一个字节，从剩余缓存中继续找下一帧。
        this.badFrames++;
        this.discardedBytes++;
        offset++;
        continue;
      }

      const payload = decodePayload(type, new DataView(bytes.buffer, offset + HEADER_SIZE, length));
      if (payload === null) {
        this.badFrames++;
        this.discardedBytes += size;
      } else {
        frames.push({
          ...payload,
          sequence: view.getUint16(offset + 5, true),
          uptimeMs: view.getUint32(offset + 7, true),
        });
      }
      offset += size;
    }

    this.pending = bytes.slice(offset);
    return frames;
  }
}

/** 生成演示帧，经过和实体串口相同的解码路径。 */
export function encodeFrame(type: number, sequence: number, uptimeMs: number, payload: Uint8Array): Uint8Array {
  if (payload.length > MAX_PAYLOAD_SIZE) throw new RangeError("Payload exceeds 32 bytes");
  const bytes = new Uint8Array(FRAME_OVERHEAD + payload.length);
  const view = new DataView(bytes.buffer);
  bytes.set([SYNC_FIRST, SYNC_SECOND, PROTOCOL_VERSION, type, payload.length]);
  view.setUint16(5, sequence, true);
  view.setUint32(7, uptimeMs, true);
  bytes.set(payload, HEADER_SIZE);
  const crcOffset = HEADER_SIZE + payload.length;
  view.setUint16(crcOffset, crc16CcittFalse(bytes.subarray(2, crcOffset)), true);
  return bytes;
}
