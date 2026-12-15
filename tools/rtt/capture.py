"""HomeGuard RTT 诊断。仅使用 Python 标准库。"""
import argparse
import csv
import json
import socket
import struct
import time
from datetime import datetime
from pathlib import Path

FRAME = struct.Struct("<2sBBIIII")
MASK = 0xffffffff
NAMES = ("", "imu", "wait_ms", "bus_timeout", "hold_ms", "late_ms",
         "uart_drops", "queue", "stack", "comm_stack", "ui_ms",
         "command_drop", "page_us", "render_us", "sensor_parts_ms", "sensor_cycle_ms")


class Decoder:
    def __init__(self):
        self.buf = bytearray()
        self.last = None
        self.session = 0

    def feed(self, data):
        self.buf.extend(data)
        while len(self.buf) >= FRAME.size:
            magic, kind, version, seq, tick, a, b = FRAME.unpack_from(self.buf)
            if magic != b"HG" or version != 1 or not 0 < kind < len(NAMES):
                del self.buf[0]
                continue
            del self.buf[:FRAME.size]
            lost = 0
            if self.last is not None:
                s, t = self.last
                delta = (seq - s) & MASK
                if delta > 0x7fffffff or ((tick - t) & MASK) > 0x7fffffff:
                    self.session += 1
                elif delta > 1:
                    lost = delta - 1
            self.last = seq, tick
            yield dict(session=self.session, seq=seq, tick=tick, lost=lost,
                       name=NAMES[kind], a=a, b=b)


def describe(rows):
    imu = [r for r in rows if r["name"] == "imu"]
    gaps = [(y["a"] - x["a"]) & MASK for x, y in zip(imu, imu[1:])
            if x["session"] == y["session"]]
    def peak(name, key="a", op=max):
        return op((r[key] for r in rows if r["name"] == name), default="—")
    return [
        f'记录 {len(rows)} 条，序号缺口 {sum(r["lost"] for r in rows)} 条',
        f'IMU 最大观测间隔 {max(gaps, default="—")} ms，超过 30 ms 共 {sum(g > 30 for g in gaps)} 次',
        f'I²C 最长等待 {peak("wait_ms")} ms，超时 {sum(r["name"] == "bus_timeout" for r in rows)} 次',
        f'最长切页 {peak("page_us")} μs，UI 慢调用峰值 {peak("ui_ms")} ms',
        f'渲染、复制上报峰值分别为 {peak("render_us")}、{peak("render_us", "b")} μs',
        f'任务栈最小余量（字节） Sensor {peak("stack", op=min)} / LVGL {peak("stack","b",min)} / Comm {peak("comm_stack",op=min)}',
        f'Sensor 整轮峰值 {peak("sensor_cycle_ms")} ms，采集与计算 {peak("sensor_parts_ms")} ms，读卡 {peak("sensor_parts_ms","b")} ms',
        f'非周期消息累计丢弃峰值 {peak("sensor_cycle_ms","b")}，任务超期 {sum(r["name"] == "late_ms" for r in rows)} 次',
        f'串口累计丢弃峰值 PC {peak("uart_drops")} / ESP {peak("uart_drops","b")}，发送队列累计丢弃峰值 {peak("queue")}',
    ]


def report(path):
    marks, rows = [], []
    with path.open(encoding="utf8") as stream:
        for line in stream:
            r = json.loads(line)
            (marks if r["name"] == "mark" else rows).append(r)
    lines = ["# HomeGuard RTT 诊断", "", "— 表示未观测到对应记录。序号有缺口时，采样间隔可能包含日志丢失。", ""]
    def section(title, items):
        lines.extend(["## " + title, ""] + ["- " + s for s in describe(items)] + [""])
    section("全程", rows)
    for i, mark in enumerate(marks, 1):
        t = mark["host_ms"]
        window = [r for r in rows if abs(r["host_ms"] - t) <= 5000]
        section(f"标记 {i} · {t} ms 前后各 5 秒（限已采集数据）", window)
        with (path.parent / f"mark-{i:03}.csv").open("w", encoding="utf-8-sig", newline="") as f:
            writer = csv.DictWriter(f, "host_ms session seq tick lost name a b".split())
            writer.writeheader()
            writer.writerows(window)
    lines.extend(["## 最慢的五次切页", ""])
    for r in sorted((r for r in rows if r["name"] == "page_us"), key=lambda r: -r["a"])[:5]:
        lines.append(f'- 电脑时间 +{r["host_ms"]} ms，耗时 {r["a"]} μs，提交 {r["b"]} 字节')
    path.with_suffix(".md").write_text("\n".join(lines) + "\n", encoding="utf8")


def capture(port):
    import msvcrt
    decoder = Decoder()
    with socket.create_connection(("127.0.0.1", port), timeout=3) as conn:
        conn.settimeout(0.05)
        folder = Path(__file__).parent / "sessions" / datetime.now().strftime("%Y%m%d-%H%M%S-%f")
        folder.mkdir(parents=True)
        path = folder / "events.jsonl"
        print("F8 标记，Q 结束。日志保存到", path)
        start = time.monotonic()
        count = 0
        try:
            with path.open("w", encoding="utf8", buffering=1) as f:
                while True:
                    if msvcrt.kbhit():
                        key = msvcrt.getwch()
                        if key.lower() == "q":
                            break
                        if key in ("\x00", "\xe0") and msvcrt.getwch() == "B":
                            f.write(json.dumps(dict(name="mark", host_ms=int((time.monotonic()-start)*1000))) + "\n")
                            print("已标记，请再录制至少 5 秒")
                    try:
                        data = conn.recv(4096)
                    except socket.timeout:
                        continue
                    if not data:
                        print("RTT 连接已断开")
                        break
                    now = int((time.monotonic() - start) * 1000)
                    for row in decoder.feed(data):
                        f.write(json.dumps(dict(host_ms=now, **row)) + "\n")
                        count += 1
                        if count == 1:
                            print("正在接收 HomeGuard 数据")
        except KeyboardInterrupt:
            pass
        finally:
            report(path)
            print("共", count, "条，报告", path.with_suffix(".md"))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--port", type=int, default=9090)
    parser.add_argument("--replay", type=Path)
    args = parser.parse_args()
    try:
        if args.replay:
            report(args.replay)
        else:
            capture(args.port)
    except OSError as exc:
        raise SystemExit(f"采集或文件操作失败，请核对 OpenOCD 和日志路径。{exc}")
