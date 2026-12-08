import { BAUD_RATE } from "./protocol.js";
import { TelemetryStore } from "./telemetry.js";

interface BrowserSerialPort {
  readonly readable: ReadableStream<Uint8Array> | null;
  open(options: {
    baudRate: number; dataBits: 8; stopBits: 1; parity: "none"; flowControl: "none";
  }): Promise<void>;
  close(): Promise<void>;
}

interface BrowserSerialApi {
  requestPort(): Promise<BrowserSerialPort>;
}

type SerialNavigator = Navigator & { serial?: BrowserSerialApi };
const busyStores = new WeakSet<TelemetryStore>();

function browserSerial(): BrowserSerialApi | undefined {
  return typeof navigator === "undefined" ? undefined : (navigator as SerialNavigator).serial;
}

export function hasWebSerial(): boolean {
  return browserSerial() !== undefined;
}

export interface WebSerialConnection {
  store: TelemetryStore;
  disconnect(): Promise<void>;
}

/** 必须从用户点击处理函数直接调用，以便浏览器打开串口选择框。 */
export async function connectWebSerial(
  store = new TelemetryStore("web_serial"),
): Promise<WebSerialConnection> {
  const serial = browserSerial();
  if (serial === undefined) throw new Error("Web Serial is unavailable. Use Chrome or Edge on localhost or HTTPS.");
  if (busyStores.has(store) || store.snapshot.connection.connected) {
    throw new Error("Serial port is already connected or opening.");
  }
  busyStores.add(store);
  let port: BrowserSerialPort | undefined;
  let opened = false;
  let reader: ReadableStreamDefaultReader<Uint8Array>;
  try {
    port = await serial.requestPort();
    await port.open({ baudRate: BAUD_RATE, dataBits: 8, stopBits: 1, parity: "none", flowControl: "none" });
    opened = true;
    if (port.readable === null) throw new Error("Serial port has no readable stream.");
    reader = port.readable.getReader();
  } catch (error) {
    if (opened) await port?.close().catch(() => undefined);
    busyStores.delete(store);
    throw error;
  }
  const activePort = port;
  let requestedClose = false;
  store.setConnection(true);
  const reading = (async () => {
    let error: string | null = null;
    try {
      while (!requestedClose) {
        const result = await reader.read();
        if (result.done) break;
        store.push(result.value);
      }
    } catch (cause) {
      if (!requestedClose) error = String(cause);
    } finally {
      reader.releaseLock();
      try {
        await activePort.close();
      } catch (cause) {
        if (!requestedClose) error ??= String(cause);
      }
      busyStores.delete(store);
      store.setConnection(false, error);
    }
  })();

  return {
    store,
    async disconnect() {
      if (!requestedClose) {
        requestedClose = true;
        await reader.cancel().catch(() => undefined);
      }
      await reading;
    },
  };
}
