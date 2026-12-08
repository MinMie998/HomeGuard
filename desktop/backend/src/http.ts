import { createServer } from "node:http";
import type { ServerResponse } from "node:http";
import type { TelemetrySnapshot, TelemetryStore } from "./telemetry.js";

function json(response: ServerResponse, status: number, body: unknown): void {
  response.writeHead(status, {
    "Content-Type": "application/json; charset=utf-8",
    "Cache-Control": "no-store",
  });
  response.end(JSON.stringify(body));
}

function streamSnapshots(response: ServerResponse, store: TelemetryStore): void {
  response.writeHead(200, {
    "Content-Type": "text/event-stream; charset=utf-8",
    "Cache-Control": "no-cache, no-transform",
    "X-Accel-Buffering": "no",
  });
  response.flushHeaders();

  let pending: TelemetrySnapshot | undefined;
  const flush = () => {
    if (pending === undefined || response.destroyed || response.writableNeedDrain) return;
    const snapshot = pending;
    pending = undefined;
    response.write(
      `id: ${snapshot.revision}\nevent: telemetry\ndata: ${JSON.stringify(snapshot)}\n\n`,
    );
  };

  response.on("drain", flush);
  const unsubscribe = store.subscribe((snapshot) => {
    // 客户端消费较慢时只保留最新快照，避免堆积。
    pending = snapshot;
    flush();
  });
  const heartbeat = setInterval(() => {
    if (!response.destroyed && !response.writableNeedDrain) response.write(": heartbeat\n\n");
  }, 15000);
  response.once("close", () => {
    clearInterval(heartbeat);
    unsubscribe();
  });
}

export function createTelemetryServer(store: TelemetryStore, allowedOrigins: ReadonlySet<string> = new Set()) {
  return createServer((request, response) => {
    const path = request.url?.split("?", 1)[0];
    if (path !== "/api/state" && path !== "/api/events") {
      json(response, 404, { error: "not_found" });
      return;
    }

    const origin = request.headers.origin;
    response.setHeader("Vary", "Origin");
    if (origin !== undefined) {
      const sameOrigin = origin === `http://${request.headers.host}`;
      if (!sameOrigin && !allowedOrigins.has(origin)) {
        json(response, 403, { error: "origin_not_allowed" });
        return;
      }
      response.setHeader("Access-Control-Allow-Origin", origin);
    }

    if (request.method === "OPTIONS") {
      response.writeHead(204, { "Access-Control-Allow-Methods": "GET, OPTIONS" }).end();
    } else if (request.method !== "GET") {
      response.setHeader("Allow", "GET, OPTIONS");
      json(response, 405, { error: "method_not_allowed" });
    } else if (path === "/api/state") {
      json(response, 200, store.snapshot);
    } else {
      streamSnapshots(response, store);
    }
  });
}
