import { once } from "node:events";
import { parseArgs } from "node:util";
import { SerialPort } from "serialport";
import { createTelemetryServer } from "./http.js";
import { startDemo, startSerial } from "./source.js";
import { TelemetryStore } from "./telemetry.js";

const HELP = `HomeGuard 遥测后端
  npm start -- --port COM8
  npm start -- --demo
  npm start -- --list
选项
  --http-port 8787                  HTTP 端口，默认监听 127.0.0.1
  --origin http://localhost:5173    允许的前端来源，可重复
`;

function parseOrigin(value: string): string {
  const url = new URL(value);
  if (!["http:", "https:"].includes(url.protocol) || value !== url.origin) {
    throw new Error(`Invalid origin: ${value}. Use scheme://host[:port].`);
  }
  return url.origin;
}

async function main(): Promise<void> {
  const { values } = parseArgs({
    options: {
      port: { type: "string" },
      demo: { type: "boolean" },
      list: { type: "boolean" },
      help: { type: "boolean", short: "h" },
      "http-port": { type: "string", default: "8787" },
      origin: { type: "string", multiple: true, default: [] },
    },
  });

  if (values.help) {
    console.log(HELP);
    return;
  }
  if (values.list) {
    const ports = await SerialPort.list();
    if (ports.length === 0) console.log("未检测到串口。");
    else for (const port of ports) console.log([port.path, port.manufacturer].filter(Boolean).join("  "));
    return;
  }

  if (Boolean(values.demo) === Boolean(values.port)) throw new Error("Specify exactly one of --demo or --port.");
  const httpPort = Number(values["http-port"]);
  if (!Number.isInteger(httpPort) || httpPort < 1 || httpPort > 65535) throw new Error("Invalid HTTP port.");
  const origins = new Set(values.origin.map(parseOrigin));
  const port = values.port ?? null;
  const store = new TelemetryStore(port === null ? "demo" : "serial", port);
  const server = createTelemetryServer(store, origins);
  server.listen(httpPort, "127.0.0.1");
  await once(server, "listening");
  console.log(`HomeGuard ${port ?? "demo"} · http://127.0.0.1:${httpPort}/api/state`);
  const stop = port === null ? startDemo(store) : startSerial(store, port);

  const shutdown = () => {
    server.close();
    server.closeAllConnections();
    void stop();
  };
  process.once("SIGINT", shutdown);
  process.once("SIGTERM", shutdown);
}

main().catch((error: unknown) => {
  console.error(error instanceof Error ? error.message : String(error));
  process.exitCode = 1;
});
