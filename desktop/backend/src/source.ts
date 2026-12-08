import { setTimeout as delay } from "node:timers/promises";
import { SerialPort } from "serialport";
import { BAUD_RATE, DeviceEvent, encodeFrame, Message } from "./protocol.js";
import type { TelemetryStore } from "./telemetry.js";

type Port = Pick<SerialPort, "open" | "close" | "isOpen" | "on" | "off">;
type PortFactory = (path: string) => Port;

function createPort(path: string): Port {
  return new SerialPort({
    path, baudRate: BAUD_RATE, dataBits: 8, stopBits: 1, parity: "none", autoOpen: false,
  });
}

function serialSession(port: Port, store: TelemetryStore, signal: AbortSignal): Promise<void> {
  return new Promise((resolve, reject) => {
    let closing = false;
    let cause: Error | undefined;

    const finish = (error?: Error) => {
      port.off("data", onData);
      port.off("close", onClose);
      port.off("error", onError);
      signal.removeEventListener("abort", onAbort);
      if (error !== undefined) reject(error);
      else resolve();
    };
    const onData = (bytes: Buffer) => {
      if (!signal.aborted && !closing) store.push(bytes);
    };
    const onClose = (error?: Error) => {
      finish(cause ?? error ?? (signal.aborted ? undefined : new Error("Serial port disconnected.")));
    };
    const closePort = (error?: Error) => {
      cause ??= error;
      if (closing) return;
      if (port.isOpen) {
        closing = true;
        port.close((closeError) => {
          if (closeError) finish(cause ?? closeError);
        });
      }
    };
    const onError = (error: Error) => {
      if (port.isOpen || closing) closePort(error);
      else finish(error);
    };
    const onAbort = () => closePort();

    port.on("data", onData);
    port.on("close", onClose);
    port.on("error", onError);
    signal.addEventListener("abort", onAbort, { once: true });
    port.open((error) => {
      if (error) finish(error);
      else if (signal.aborted) closePort();
      else store.setConnection(true);
    });
  });
}

/** 串口拔出或打开失败时，每秒尝试重新打开用户指定的端口。 */
export function startSerial(store: TelemetryStore, path: string, factory: PortFactory = createPort): () => Promise<void> {
  const controller = new AbortController();
  const { signal } = controller;
  const running = (async () => {
    while (!signal.aborted) {
      try {
        await serialSession(factory(path), store, signal);
      } catch (error) {
        if (!signal.aborted) store.setConnection(false, error instanceof Error ? error.message : String(error));
      }
      if (!signal.aborted) {
        await delay(1000, undefined, { signal }).catch(() => undefined);
      }
    }
    store.setConnection(false);
  })();

  return async () => {
    controller.abort();
    await running;
  };
}

export function startDemo(store: TelemetryStore): () => void {
  const start = performance.now();
  let sequence = 0;
  let biasReported = false;
  function send(type: number, payload: Uint8Array): void {
    const time = Math.floor(performance.now() - start);
    store.push(encodeFrame(type, sequence++, time, payload));
  }

  store.setConnection(true);
  for (const event of [
    DeviceEvent.Boot, DeviceEvent.LcdReady, DeviceEvent.TouchReady, DeviceEvent.BoardReady, DeviceEvent.ImuFound,
  ]) {
    send(Message.Event, Uint8Array.of(event));
  }
  send(Message.TouchCalibration, Uint8Array.of(0, 79, 0, 160, 0));

  const rangeTimer = setInterval(() => {
    const elapsed = performance.now() - start;
    const payload = new Uint8Array(3);
    if (elapsed % 12000 > 10500) {
      payload[0] = 1;
    } else {
      new DataView(payload.buffer).setUint16(1, Math.round(380 + 220 * Math.sin(elapsed / 1500)), true);
    }
    send(Message.Range, payload);
  }, 120);

  const imuTimer = setInterval(() => {
    const elapsed = performance.now() - start;
    const progress = Math.min(100, Math.floor(elapsed / 20));
    const payload = new Uint8Array(26);
    const view = new DataView(payload.buffer);
    payload[0] = progress === 100 ? 1 : 0;
    payload[1] = progress;
    view.setInt16(6, 16384, true);
    view.setInt16(12, 132, true);
    if (progress === 100) {
      if (!biasReported) {
        send(Message.ImuBias, new Uint8Array(12));
        biasReported = true;
      }
      view.setInt32(14, Math.round(100 * Math.sin(elapsed / 2200)), true);
      view.setInt32(18, Math.round(-70 * Math.sin(elapsed / 1500)), true);
      view.setInt32(22, Math.round(600 * Math.sin(elapsed / 2000)), true);
    }
    send(Message.Imu, payload);
  }, 200);

  return () => {
    clearInterval(rangeTimer);
    clearInterval(imuTimer);
    store.setConnection(false);
  };
}
