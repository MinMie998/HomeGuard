import { parseArgs } from "node:util";
import { createInterface, emitKeypressEvents } from "node:readline";
import {
  createReadStream,
  createWriteStream,
  mkdirSync,
  existsSync,
  readdirSync,
  writeFileSync,
} from "node:fs";
import { finished } from "node:stream/promises";
import { root, packaged, notices } from "./platform.js";
import { launch, loadTheme, saveTheme } from "./menu.js";
import { join } from "node:path";
import { setTimeout as wait } from "node:timers/promises";
import { SerialPort } from "serialport";
import { input } from "./inputs.js";
import { Monitor, parseLine } from "./model.js";
import type { Entry } from "./model.js";
import { view, safe, themes } from "./view.js";

const help = `HomeGuard TUI   npm run tui -- <模式> [参数]
  menu             交互主菜单
  demo             模拟串口
  demo-rtt         模拟性能诊断
  devices          查看本机串口
  serial COM5      独占串口，115200 二进制
  http [地址]      共享后端或 ESP32，例如 http://192.168.4.1
  rtt              已运行的 OpenOCD 127.0.0.1:9090
  replay 文件      按原速回放 JSONL，last 表示最近一次
  analyze 文件     汇总 JSONL，省略文件时使用最近一次
  --record         记录到 sessions 并生成报告
  --duration 60    到秒数自动结束`;

function recording(path?: string) {
  if (path && path !== "last") return path;
  const id =
    existsSync(root) &&
    readdirSync(root)
      .filter((x) => /^\d{4}-.*Z$/.test(x))
      .sort()
      .at(-1);
  if (!id) throw Error("没有历史记录，请先使用 --record");
  return join(root, id, "events.jsonl");
}

async function main(args = process.argv.slice(2), embedded = false): Promise<string | void> {
  const {
    positionals: [mode = "demo", arg, ...extra],
    values,
  } = parseArgs({
    args,
    allowPositionals: true,
    options: {
      duration: { type: "string" },
      record: { type: "boolean" },
      help: { type: "boolean", short: "h" },
    },
  });
  if (values.help)
    return console.log(
      packaged
        ? help.replace("npm run tui --", "HomeGuard.exe") + "\n  licenses         第三方许可"
        : help,
    );
  if (packaged && mode === "licenses") return console.log(notices());
  if (mode === "menu") return launch((argv) => main(argv, true));
  if (mode === "devices") {
    const ports = await SerialPort.list();
    console.log(
      ports.map((p) => safe(p.path + "   " + (p.manufacturer || ""))).join("\n") || "未检测到串口",
    );
    return;
  }
  const fromFile = mode === "replay" || mode === "analyze";
  if (
    extra.length ||
    (!fromFile && !["demo", "demo-rtt", "serial", "http", "rtt"].includes(mode)) ||
    (arg !== undefined && !fromFile && !["serial", "http"].includes(mode)) ||
    (mode === "serial" && !arg) ||
    (fromFile && values.record)
  )
    throw Error(help);
  const seconds = Number(values.duration ?? 0);
  if (values.duration !== undefined && !(seconds > 0 && seconds <= 86400))
    throw Error("时长应在 0 至 86400 秒之间");
  let target = arg || "";
  if (mode === "http") {
    const url = new URL(target || "http://127.0.0.1:8787");
    if (url.protocol !== "http:" || url.username || url.password)
      throw Error("请提供不带凭据的 HTTP 地址");
    target = url.origin;
  }
  const file = fromFile ? recording(arg) : "";
  const interactive = process.stdin.isTTY && process.stdout.isTTY && mode !== "analyze";
  const monitor = new Monitor(),
    ctrl = new AbortController(),
    { signal } = ctrl;
  let theme = interactive ? loadTheme() : 0;
  let frozen: { data: Monitor; time: number } | undefined;
  let tab = 0,
    part = 0,
    at = 0;
  const start = performance.now();
  const now = () => Math.round(performance.now() - start);
  const folder = join(root, new Date().toISOString().replace(/:/g, "-"));
  if (values.record) mkdirSync(folder, { recursive: true });
  const out = values.record
    ? createWriteStream(join(folder, "events.jsonl"), { flags: "wx" })
    : undefined;
  let failure: Error | undefined;
  out?.on("error", (err) => {
    failure = err;
    ctrl.abort();
  });
  function accept(e: Entry) {
    if (signal.aborted) return;
    at = e.host_ms;
    monitor.add(e);
    if (out) {
      out.write(JSON.stringify(e) + "\n");
      if (out.writableLength > 4 * 1024 * 1024) {
        failure = Error("磁盘写入积压，停止录制");
        ctrl.abort();
      }
    }
  }
  function draw() {
    if (!interactive) return;
    const badge = fromFile ? "回放" : out ? "REC" : "实时";
    process.stdout.write(
      "\x1b[H" +
        view(
          frozen?.data ?? monitor,
          frozen?.time ?? (fromFile ? Math.max(now(), at) : now()),
          tab,
          badge,
          process.stdout.columns,
          process.stdout.rows,
          part,
          theme,
          !!frozen,
          embedded,
        ),
    );
  }
  const stop = () => ctrl.abort();
  function key(_: string, k: { name: string; ctrl: boolean }) {
    if (k.name === "escape" || k.name === "q" || (k.ctrl && k.name === "c")) stop();
    if (/^[1-4]$/.test(k.name)) {
      tab = Number(k.name) - 1;
      part = 0;
    }
    if (k.name === "left") part--;
    if (k.name === "right") part++;
    if (k.name === "f8" && !fromFile) accept({ name: "mark", host_ms: now() });
    if (k.name === "space") {
      // 仅冻结展示用的数据，记录和统计继续接收新样本。
      frozen = frozen
        ? undefined
        : { data: structuredClone(monitor), time: fromFile ? Math.max(now(), at) : now() };
    }
    if (k.name === "t" || k.name === "tab" || /^[5-8]$/.test(k.name)) {
      theme = /^[5-8]$/.test(k.name) ? Number(k.name) - 5 : (theme + 1) % themes.length;
      saveTheme(theme);
    }
    if (frozen) frozen.data.marks = monitor.marks;
    draw();
  }
  process.once("SIGINT", stop);
  process.once("SIGTERM", stop);
  const timer = seconds ? setTimeout(stop, seconds * 1000) : undefined;
  const refresh = interactive ? setInterval(draw, 250) : undefined;
  try {
    if (interactive) {
      if (!embedded) emitKeypressEvents(process.stdin);
      if (!embedded) process.stdin.setRawMode(true);
      process.stdin.on("keypress", key);
      process.stdin.resume();
      process.stdout.write("\x1b[2J\x1b[H\x1b[?25l");
    }
    if (fromFile) {
      const stream = createReadStream(file, { signal });
      const lines = createInterface({ input: stream, crlfDelay: Infinity });
      let count = 0;
      try {
        for await (const line of lines) {
          if (signal.aborted) break;
          if (!line.trim()) continue;
          const row = parseLine(line);
          count++;
          if (mode === "replay" && row.host_ms > now())
            await wait(row.host_ms - now(), undefined, { signal });
          accept(row);
        }
        if (!count && !signal.aborted) throw Error("文件没有有效记录");
      } finally {
        lines.close();
        stream.destroy();
      }
    } else {
      accept({
        name: "source",
        text: (mode.startsWith("demo") ? "模拟 " : "") + mode + " " + target,
        host_ms: 0,
      });
      await input(mode, target, (e) => accept({ ...e, host_ms: now() }), signal);
    }
  } catch (err) {
    if (!signal.aborted || !(err instanceof Error && err.name === "AbortError")) throw err;
  } finally {
    clearInterval(refresh);
    clearTimeout(timer);
    process.off("SIGINT", stop);
    process.off("SIGTERM", stop);
    if (interactive) {
      process.stdin.off("keypress", key);
      if (!embedded) {
        process.stdin.setRawMode(false);
        process.stdin.pause();
      }
      process.stdout.write("\x1b[?25h\x1b[H\x1b[J");
    }
    if (out) {
      out.end();
      await finished(out);
    }
  }
  if (failure) throw failure;
  const report = [
    "# HomeGuard · " +
      safe(monitor.source) +
      (monitor.state?.connection.source === "demo" ? " (模拟数据)" : ""),
    "",
    "最后记录位置 " + at + " ms",
    "",
    ...[...monitor.summary(), ...monitor.highlights()].map((x) => "- " + safe(x)),
    "",
    "— 表示无观测。RTT 序号缺口可能放大 IMU 间隔。",
  ].join("\n");
  if (embedded && mode === "analyze") return report;
  if (!embedded) {
    if (!interactive) console.log(report);
    else {
      console.log("\n  " + safe(monitor.source) + "    已结束\n");
      console.log("  操作标记    " + monitor.marks.length + " 次");
      if (monitor.rows) console.log("  最长采样间隔    " + (monitor.peak.gap ?? "—") + " ms");
      if (out) console.log("\n  完整报告已保存，菜单 7 可查看汇总。");
    }
  }
  if (out) {
    writeFileSync(join(folder, "report.md"), report + "\n");
    if (!embedded) console.log(folder);
  }
  if (!fromFile && !monitor.rows && !monitor.state?.lastFrame) {
    if (embedded) return "未收到有效帧，请检查连接";
    console.error(safe(monitor.link || monitor.state?.connection.error || "未收到有效帧"));
    process.exitCode = 2;
  }
  if (embedded) return out ? "已保存录制，按 7 查看报告" : fromFile ? "回放结束" : "已断开连接";
}
main(packaged && process.argv.length === 2 ? ["menu"] : process.argv.slice(2)).catch((err) => {
  console.error(safe(err.message));
  process.exitCode = 1;
});
