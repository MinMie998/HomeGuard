import { spawnSync } from "node:child_process";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { join } from "node:path";
import { emitKeypressEvents, type Key } from "node:readline";
import { fileURLToPath } from "node:url";
import { SerialPort } from "serialport";
import { fit, measure, safe, themes } from "./view.js";

export const root = fileURLToPath(new URL("../../sessions/", import.meta.url));
const preference = join(root, "theme.txt");
export function loadTheme() {
  try {
    const saved = readFileSync(preference, "utf8").trim();
    return Math.max(
      0,
      themes.findIndex((t) => t.name === saved),
    );
  } catch {
    return 0;
  }
}
export function saveTheme(index: number) {
  try {
    mkdirSync(root, { recursive: true });
    writeFileSync(preference, themes[index].name);
  } catch {
    /* 只读目录仍允许本次会话切换。 */
  }
}

const items = [
  ["传感器模拟", "距离、姿态与门禁"],
  ["性能模拟", "RTT 采样与刷新"],
  ["ST-LINK 诊断", "Debug 固件 · 自动录制"],
  ["二进制串口", "Release 固件 · 自动录制"],
  ["网络监控", "本机后端或 ESP32"],
  ["回放最近记录", "按原速查看"],
  ["查看最近报告", "统计与操作标记"],
  ["打开记录目录", "在资源管理器中查看"],
];
type Screen = "home" | "port" | "address" | "report";
export class Menu {
  screen: Screen = "home";
  index = 0;
  theme = loadTheme();
  status = "";
  address = "";
  ports: string[] = [];
  report: string[] = [];
  offset = 0;

  render(width: number, height: number) {
    const { bg, accent, sub, dim, frame, name, labels } = themes[this.theme];
    const cols = Math.min(84, width - 1),
      inner = cols - 4;
    if (width < 38 || height < 16)
      return "\x1b[2K" + fit("窗口至少 38 列 × 16 行   Q 退出", cols) + "\x1b[J";
    const margin = " ".repeat(Math.floor((width - cols) / 2));
    const lines: string[] = [];
    const paint = (text: string, fg: number, fill = bg) =>
      "\x1b[38;5;" + fg + ";48;5;" + fill + "m" + text;
    const edge = frame[5] || " ";
    const row = (text = "", color = dim, active = false) => {
      const fill = active ? accent : bg;
      lines.push(
        paint(edge + " ", sub) +
          paint(fit(text, inner), active ? 16 : color, fill) +
          paint(" " + edge, sub),
      );
    };
    const title = this.theme === 3 ? "HG://  " : "HOMEGUARD  ";
    const label = { home: "主菜单", port: "串口", address: "网络", report: "报告" }[this.screen];
    const tag = name + " " + (this.theme + 1) + "/4";
    row(fit(title + label, inner - measure(tag)) + tag, accent);
    if (frame) lines.push(paint(frame[0] + frame[4].repeat(cols - 2) + frame[1], sub));
    else row("─".repeat(inner), sub);
    const home = this.screen === "home",
      editing = this.screen === "address" || this.screen === "port";
    if (home) {
      const roomy = height >= 22;
      if (roomy) row();
      items.forEach(([name, desc], i) => {
        if ([0, 2, 5].includes(i) && (height >= 17 || i !== 0)) {
          if (roomy && i) row();
          row(
            ["体验", "", "设备", "", "", "记录"][i],
            this.theme === 0 ? labels[i === 0 ? 0 : i === 2 ? 1 : 3] : sub,
          );
        }
        const left = (i === this.index ? "> " : "  ") + (i + 1) + "   " + name;
        if (this.theme === 0 && i !== this.index) {
          const tone = labels[i < 2 ? 0 : i < 5 ? 1 : 3];
          const detail = inner >= 49 ? fit(desc, inner - 26) : "";
          lines.push(
            paint("  " + left.slice(0, 6), tone) +
              paint(fit(left.slice(6), inner - 6 - measure(detail)), 255) +
              paint(detail + "  ", dim),
          );
        } else row(inner >= 49 ? fit(left, 26) + desc : left, 255, i === this.index);
      });
      if (roomy) row();
      row(this.status || "按数字直接进入，或用上下键选择", dim);
    } else if (editing) {
      row();
      row(this.screen === "port" ? "选择串口或输入 COM 编号" : "输入网关 IP 或主机和端口", sub);
      row();
      row("> " + (this.address || (this.screen === "address" ? "127.0.0.1:8787" : "")) + "_", 255);
      row();
      if (this.screen === "port") {
        const start = Math.max(0, this.ports.indexOf(this.address) - 3);
        if (!this.ports.length) row("未检测到串口，可手动输入", 221);
        for (const port of this.ports.slice(start, start + 4))
          row("  " + port, dim, this.address === port);
      } else row("留空连接本机后端", dim);
      if (this.status) row(this.status, 221);
    } else {
      const visible = height - 6;
      const wrapped: string[] = [];
      for (const line of this.report) {
        let part = "";
        for (const c of safe(line)) {
          if (measure(part + c) > inner) {
            wrapped.push(part);
            part = "";
          }
          part += c;
        }
        wrapped.push(part);
      }
      this.offset = Math.max(0, Math.min(this.offset, wrapped.length - visible));
      for (const line of wrapped.slice(this.offset, this.offset + visible))
        row(line, line.startsWith("#") ? accent : 255);
    }
    if (frame) lines.push(paint(frame[2] + frame[4].repeat(cols - 2) + frame[3], sub));
    else row();
    row(
      home
        ? inner >= 48
          ? "上下 选择    Enter 进入    T 主题    Q 退出"
          : "上下选择  Enter进入  T主题  Q退出"
        : editing
          ? "Enter 连接    Esc 返回"
          : "上下 滚动    T 主题    Esc 返回",
      accent,
    );
    return lines.map((l) => "\x1b[2K" + margin + l + "\x1b[0m").join("\r\n") + "\x1b[J";
  }

  key(text: string, key: Key): string | undefined {
    const k = key.name ?? "";
    if (key.ctrl && k === "c") return "quit";
    if (k === "escape" || (k === "q" && this.screen !== "address")) {
      if (this.screen === "home") return "quit";
      this.screen = "home";
      this.status = "";
      return;
    }
    if (k === "tab" || (k === "t" && this.screen !== "address")) {
      this.theme = (this.theme + 1) % themes.length;
      saveTheme(this.theme);
      return;
    }
    const dir = k === "up" ? -1 : k === "down" ? 1 : 0;
    if (this.screen === "report") {
      this.offset += dir || (k === "pageup" ? -10 : k === "pagedown" ? 10 : 0);
      return;
    }
    if (this.screen === "home") {
      if (dir) {
        this.index = (this.index + dir + items.length) % items.length;
        this.status = "";
      }
      if (/^[1-8]$/.test(k)) this.index = Number(k) - 1;
      else if (k !== "return") return;
      return String(this.index + 1);
    }
    if (this.screen === "port" && dir && this.ports.length) {
      this.address =
        this.ports[(this.ports.indexOf(this.address) + dir + this.ports.length) % this.ports.length];
    } else if (k === "return") return "connect";
    else if (k === "backspace") this.address = this.address.slice(0, -1);
    else if (text && /^[a-z0-9.:/-]+$/i.test(text)) this.address = (this.address + text).slice(0, 128);
  }
}

// 进入仪表盘前归还终端输入，避免两套快捷键同时响应。
async function choose(menu: Menu) {
  const input = process.stdin,
    output = process.stdout;
  const draw = () => output.write("\x1b[H" + menu.render(output.columns, output.rows));

  output.write("\x1b[?25l");
  draw();
  return new Promise<string>((resolve) => {
    function press(text: string, key: Key) {
      const action = menu.key(text, key);
      if (!action) {
        draw();
        return;
      }
      input.off("keypress", press);
      output.off("resize", draw);

      resolve(action);
    }
    output.on("resize", draw);
    input.on("keypress", press);
    input.resume();
  });
}

export async function launch(run: (args: string[]) => Promise<string | void>) {
  if (!process.stdin.isTTY || !process.stdout.isTTY) throw Error("请在交互式终端运行菜单");
  const menu = new Menu();
  emitKeypressEvents(process.stdin);
  process.stdin.setRawMode(true);
  process.stdout.write("\x1b[2J\x1b[H");
  try {
    while (true) {
      const action = await choose(menu);
      if (action === "quit") break;
      menu.status = "";
      try {
        if (action === "4" || action === "5") {
          menu.screen = action === "4" ? "port" : "address";
          menu.address = "";
          if (action === "4") {
            menu.ports = [];
            menu.ports = (await SerialPort.list()).map((p) => p.path);
          }
          continue;
        }
        if (action === "7") {
          const report = await run(["analyze", "last"]);
          menu.report = (report || "暂无记录").split("\n");
          menu.offset = 0;
          menu.screen = "report";
          continue;
        }
        if (action === "8") {
          mkdirSync(root, { recursive: true });
          const result = spawnSync("explorer.exe", [root], { windowsHide: true });
          if (result.error) throw result.error;
          menu.status = "已打开记录目录";
          continue;
        }
        if (action === "3") {
          menu.status = "正在连接 ST-LINK …";
          process.stdout.write("\x1b[H" + menu.render(process.stdout.columns, process.stdout.rows));
          const script = fileURLToPath(new URL("../../../../tools/rtt/start.ps1", import.meta.url));
          process.stdin.pause();
          process.stdin.setRawMode(false);
          const result = spawnSync("pwsh.exe", ["-NoProfile", "-File", script, "-Tui"], {
            stdio: ["inherit", "inherit", "pipe"],
          });
          process.stdin.setRawMode(true);
          process.stdin.resume();
          if (result.error) throw result.error;
          menu.status =
            result.status === 0 ? "诊断结束，按 7 查看报告" : "连接失败，请检查 ST-LINK 和 Debug 固件";
        } else {
          const port = menu.screen === "port";
          let target = menu.address.trim();
          if (port) {
            if (/^\d+$/.test(target)) target = "COM" + target;
            if (!/^COM\d+$/i.test(target)) throw Error("请输入 COM 编号，例如 COM5");
          } else if (target && !/^http:\/\//i.test(target)) target = "http://" + target;
          const args =
            action === "connect"
              ? port
                ? ["serial", target, "--record"]
                : ["http", target]
              : action === "6"
                ? ["replay", "last"]
                : [action === "1" ? "demo" : "demo-rtt", "--record"];
          menu.status = (await run(args)) || "已返回主菜单";
        }
        menu.screen = "home";
        menu.theme = loadTheme();
      } catch (err) {
        menu.status = safe(err instanceof Error ? err.message : err);
      }
    }
  } finally {
    process.stdin.setRawMode(false);
    process.stdin.pause();
    process.stdout.write("\x1b[0m\x1b[?25h\x1b[H\x1b[J");
  }
}
