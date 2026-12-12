import type { Monitor } from "./model.js";

// 外部串口、文件、网络文本不能向控制台写入控制序列。
export function safe(value: unknown) {
  return String(value ?? "—").replace(/[\x00-\x1f\x7f-\x9f\u2028-\u202e]/g, " ");
}
function clip(line: string, width: number) {
  let out = "";
  for (const c of safe(line)) {
    width -= c.charCodeAt(0) > 255 ? 2 : 1;
    if (width < 0) break;
    out += c;
  }
  return out;
}
function chart(values: number[]) {
  const high = Math.max(1, ...values);
  return values.map((x) => "▁▂▃▄▅▆▇█"[Math.round((x / high) * 7)]).join("") || "—";
}
const flag = (v?: boolean) => (v == null ? "—" : v ? "ON" : "OFF");
const num = (v?: number | null) => (typeof v === "number" ? v.toFixed(1) : "—");
export function view(m: Monitor, ms: number, tab: number, badge: string, width = 86, height = 26) {
  const live = ms - m.last < 1500;
  const s = live ? m.state : undefined,
    d = m.state?.diagnostics;
  const sec = s?.security,
    a = s?.imu?.anglesDeg,
    r = s?.range;
  const status = live ? "接收中" : "等待有效数据 / 已离线";
  const title = ["总览", "任务与刷新", "通信", "事件"];
  const body = [
    ...(m.rows
      ? [
          "IMU 间隔 ms    " + (m.gaps.at(-1) ?? "—") + "   最近观测",
          chart(m.gaps),
          "",
          ...m.summary().slice(0, 6),
        ]
      : [
          "距离    " +
            (typeof r?.distanceMm === "number" ? num(r.distanceMm / 10) + " cm" : (r?.status ?? "—")),
          chart(m.distances) + "   距离历史",
          "",
          "IMU     " + (s?.device?.imuStatus ?? s?.imuStatus ?? "—"),
          "角度    Roll " +
            num(a?.roll) +
            "    Pitch " +
            num(a?.pitch) +
            "    Turn " +
            num(a?.turn) +
            " deg",
          "",
          "门      " +
            (sec?.doorState ?? "—") +
            "    授权剩余 " +
            (sec?.authorizationSeconds ?? "—") +
            " s",
          "告警    接近 " +
            flag(sec?.nearAlarm) +
            "    门 " +
            flag(sec?.doorAlarm) +
            "    蜂鸣器 " +
            flag(sec?.buzzerActive),
          "RFID    在线 " + flag(sec?.rfidOnline) + "    最近结果 " + (s?.lastCard?.result ?? "—"),
        ]),
    "",
    ...m.log.slice(0, 3),
  ];
  const pages = [
    body,
    m.rows
      ? [...m.summary(), "", "各峰值独立统计。序号缺口可能放大 IMU 间隔。"]
      : ["需要 Debug 固件和 RTT 数据。", "可用 demo-rtt 预览，或从启动菜单选择 ST-LINK。"],
    [
      "STM32 运行时间 ms    " + (s?.lastFrame?.uptimeMs ?? "—"),
      "最近序号    " + (s?.lastFrame?.sequence ?? "—"),
      "累计帧 / 坏帧 / 未知帧    " + [d?.frames, d?.badFrames, d?.unknownFrames].map(safe).join(" / "),
      "丢弃字节    " + safe(d?.discardedBytes) + "    网关估计缺帧    " + safe(d?.missingFrames),
      "Wi-Fi    " + safe(s?.wifi?.mode) + "    RSSI " + safe(s?.wifi?.rssiDbm) + " dBm",
      "网关运行 s    " + safe(d?.gatewayUptimeSec) + "    最小空闲堆 B    " + safe(d?.minFreeHeapBytes),
      "RTT 记录 / 缺口    " + m.rows + " / " + m.lost,
      "",
      ...m.log.slice(0, 4),
    ],
    m.log.length ? m.log : ["暂无事件"],
  ];
  const lines = [
    "  HOMEGUARD    " +
      (m.state?.connection.source === "demo" && !m.source.startsWith("模拟") ? "模拟 " : "") +
      m.source +
      "    " +
      badge +
      "    +" +
      (ms / 1000).toFixed(1) +
      " s",
    "  " + status + "    " + (m.link || m.state?.connection.error || ""),
    "",
    "  " +
      title
        .map((t, i) => (i === tab ? "[" + (i + 1) + " " + t + "]" : " " + (i + 1) + " " + t + " "))
        .join("  "),
    "  " + "─".repeat(35),
    ...pages[tab].slice(0, Math.max(1, height - 8)).map((x) => "  " + x),
    "",
    "  1-4 切页   空格 冻结画面   F8 标记   Q 退出    标记 " + m.marks.length,
  ];
  return (
    lines
      .map((l, i) => {
        const color =
          i === 0
            ? 45
            : i === 1
              ? live
                ? 42
                : 215
              : i === 3
                ? 117
                : i === 4 || i === lines.length - 1
                  ? 110
                  : 252;
        return "\x1b[2K\x1b[38;5;" + color + "m" + clip(l, width - 1) + "\x1b[0m";
      })
      .join("\r\n") + "\x1b[J"
  );
}
