import * as sea from "node:sea";
import { mkdirSync, readFileSync, writeFileSync } from "node:fs";
import { createHash } from "node:crypto";
import { join } from "node:path";
import { homedir } from "node:os";
import { fileURLToPath } from "node:url";

// EXE 可放在只读目录，录制与主题按 Windows 用户保存。
export const packaged = sea.isSea();
export const home = join(process.env.LOCALAPPDATA || join(homedir(), "AppData", "Local"), "HomeGuard");
export const root = packaged
  ? join(home, "sessions")
  : fileURLToPath(new URL("../../sessions/", import.meta.url));

export function notices() {
  return Buffer.from(sea.getAsset("NOTICE.txt")).toString("utf8");
}

export function rttArgs() {
  const script = packaged
    ? extract("start.ps1")
    : fileURLToPath(new URL("../../../../tools/rtt/start.ps1", import.meta.url));
  const args = ["-NoProfile", "-File", script, "-Tui"];
  if (packaged) args.push("-Executable", process.execPath);
  return args;
}

// Windows 原生串口扩展与 PowerShell 脚本需要真实文件路径。
export function extract(name: string) {
  const body = Buffer.from(sea.getAsset(name));
  const id = createHash("sha256").update(body).digest("hex").slice(0, 20);
  const dir = join(home, "runtime", id);
  const path = join(dir, name);
  mkdirSync(dir, { recursive: true });
  try {
    writeFileSync(path, body, { flag: "wx" });
  } catch (err) {
    if ((err as NodeJS.ErrnoException).code !== "EEXIST" || !readFileSync(path).equals(body)) throw err;
  }
  return path;
}
