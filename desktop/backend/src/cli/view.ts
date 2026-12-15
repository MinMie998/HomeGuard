import type { Monitor } from "./model.js";

// 外部串口、文件、网络文本不能向控制台写入控制序列。
export function safe(value: unknown) {
  return String(value ?? "—").replace(/[\x00-\x1f\x7f-\x9f\u2028-\u202e]/g, " ");
}

// 终端以列计宽，边框和块字符按单列绘制。
function cells(c: string) {
  return /[\u2500-\u259f\u2190\u2192]/.test(c) || c.codePointAt(0)! < 256 ? 1 : 2;
}
export const measure = (s: string) => Array.from(s).reduce((n, c) => n + cells(c), 0);
export function fit(text: string, width: number) {
  let result = "";
  for (const c of safe(text)) {
    if (cells(c) > width) break;
    result += c;
    width -= cells(c);
  }
  return result + " ".repeat(Math.max(0, width));
}

export const themes = [
  { name: "彩色监控", bg: 16, accent: 75, sub: 183, dim: 250, labels: [81, 215, 177, 212], frame: "" },
  {
    name: "字符仪表",
    bg: 234,
    accent: 221,
    sub: 114,
    dim: 250,
    labels: [221, 222, 223, 229],
    frame: "++++-|",
  },
  {
    name: "现代面板",
    bg: 233,
    accent: 117,
    sub: 151,
    dim: 250,
    labels: [252, 252, 252, 252],
    frame: "╭╮╰╯─│",
  },
  { name: "霓虹终端", bg: 16, accent: 51, sub: 207, dim: 189, labels: [213, 141, 213, 141], frame: "" },
];
const white = 255,
  cyan = 81,
  normal = 117,
  amber = 221,
  red = 203;
function unit(value: unknown, suffix: string) {
  return typeof value === "number" ? value + " " + suffix : "—";
}
function label(key: unknown, labels: Record<string, string>) {
  return typeof key === "string" && Object.hasOwn(labels, key) ? labels[key] : "—";
}
type Metric = [string, unknown, number?];
type Group = [string, Metric[]];

export function view(
  m: Monitor,
  ms: number,
  tab: number,
  badge: string,
  width = 86,
  height = 26,
  part = 0,
  themeIndex = 0,
  paused = false,
  inMenu = false,
) {
  const live = ms - m.last < 1500;
  const s = live ? m.state : undefined;
  const sec = s?.security,
    a = s?.imu?.anglesDeg,
    r = s?.range;
  const d = m.state?.diagnostics,
    p = m.peak;
  const rtt = !!m.rows || /^(模拟 )?rtt$|^模拟 demo-rtt$/i.test(m.source.trim());
  const demo = m.source.startsWith("模拟") || m.state?.connection.source === "demo";
  const distance =
    typeof r?.distanceMm === "number"
      ? (r.distanceMm / 10).toFixed(1) + " cm"
      : label(r?.status, { no_echo: "无回波", out_of_range: "超量程" });
  const door = label(sec?.doorState, {
    closed: "已关门",
    authorized: "授权开门",
    forced: "异常开门",
    unknown: "未知",
  });
  const imu = s?.device?.imuStatus ?? s?.imuStatus;
  const imuText = label(imu, {
    ready: "就绪",
    calibrating: "校准中",
    unavailable: "离线",
    needs_reference: "等待归零",
  });
  const card = label(s?.lastCard?.result, {
    denied: "拒绝",
    unknown: "授权结果未知",
    granted: "已授权",
    no_reference: "未归零",
    not_closed: "门未关",
    alarm: "告警中",
  });
  const online = sec ? (sec.rfidOnline ? "在线" : "离线") : "—";
  const gap = live ? m.gaps.at(-1) : undefined;
  const angle = (x?: number) => (typeof x === "number" ? x.toFixed(1) + "°" : "—");

  // 首页只突出一条信息。累计异常和当前告警分开描述。
  let focus: [string, number] = ["正在接收数据", cyan];
  if (!live)
    focus = [
      m.link || m.state?.connection.error || m.last > -Infinity
        ? "连接中断，等待新数据"
        : "等待设备数据",
      amber,
    ];
  else if (rtt) {
    if (m.lost) focus = ["本次记录有缺口，间隔可能偏大", amber];
    else if (m.timeouts) focus = ["本次出现过 I2C 超时", amber];
    else if (m.slow) focus = ["采样间隔曾超过 30 ms", amber];
    else if (m.late) focus = ["本次出现过任务超期", amber];
    else if (gap !== undefined) focus = ["采样间隔尚未超过 30 ms", normal];
  } else if (sec?.doorAlarm || sec?.doorState === "forced") focus = ["门异常，请检查门状态", red];
  else if (sec?.nearAlarm) focus = ["接近告警，请查看距离", red];
  else if (imu === "unavailable") focus = ["姿态传感器离线", amber];
  else if (sec?.needsReference || imu === "needs_reference") focus = ["请关门后归零", amber];
  else if (sec && !sec.rfidOnline) focus = ["读卡器离线", amber];
  else if (sec?.authorizationSeconds) focus = ["已授权，剩余 " + sec.authorizationSeconds + " 秒", cyan];
  else if (sec) focus = ["当前无告警", normal];

  const overview: Group = !live
    ? [
        "连接",
        [
          ["数据来源", m.source],
          ["连接提示", m.link || m.state?.connection.error || "等待有效帧"],
        ],
      ]
    : rtt
      ? [
          "采样",
          [
            ["最近间隔", unit(gap, "ms"), cyan],
            ["最长间隔", unit(p.gap, "ms")],
            ["超过 30 ms", unit(m.slow, "次")],
            ["总线超时", unit(m.timeouts, "次")],
          ],
        ]
      : [
          "现场",
          [
            ["物体距离", distance, sec?.nearAlarm ? red : cyan],
            ["门状态", door, sec?.doorAlarm ? red : white],
            ["读卡器", online],
            ["蜂鸣器", sec ? (sec.buzzerActive ? "响铃中" : sec.doorAlarm ? "间歇响铃" : "未响") : "—"],
          ],
        ];
  const details: Group[] = rtt
    ? [
        [
          "任务耗时峰值",
          [
            ["整轮工作", unit(p.sensor_cycle_ms, "ms")],
            ["采集计算", unit(p.sensor_parts_ms, "ms")],
            ["读卡授权", unit(p.sensor_parts_msB, "ms")],
            ["总线等待", unit(p.wait_ms, "ms")],
            ["调度超期", unit(m.late, "次")],
          ],
        ],
        [
          "屏幕刷新峰值",
          [
            ["页面切换", unit(p.page_us, "μs")],
            ["渲染", unit(p.render_us, "μs")],
            ["复制", unit(p.render_usB, "μs")],
            ["提交数据", unit(p.page_usB, "B")],
          ],
        ],
        [
          "任务栈最小余量",
          [
            ["传感器", unit(p.stack, "B")],
            ["界面", unit(p.stackB, "B")],
            ["通信", unit(p.comm_stack, "B")],
          ],
        ],
      ]
    : [
        [
          "姿态传感器",
          [
            ["传感器", imuText],
            ["横滚角", angle(a?.roll)],
            ["俯仰角", angle(a?.pitch)],
            ["转角", angle(a?.turn)],
          ],
        ],
        [
          "门禁",
          [
            ["读卡器", online],
            ["最近刷卡", card],
            ["授权剩余", unit(sec?.authorizationSeconds, "s")],
            ["接近告警", sec ? (sec.nearAlarm ? "有" : "无") : "—"],
            ["门告警", sec ? (sec.doorAlarm ? "有" : "无") : "—"],
          ],
        ],
      ];
  const comm: Group[] = rtt
    ? [
        [
          "诊断记录",
          [
            ["记录数", m.rows],
            ["序号缺口", m.lost],
            ["队列丢弃", p.queue],
            ["非周期丢弃", p.sensor_cycle_msB],
          ],
        ],
        [
          "串口累计丢弃峰值",
          [
            ["电脑端", p.uart_drops],
            ["网关端", p.uart_dropsB],
          ],
        ],
      ]
    : [
        [
          "帧统计",
          [
            ["累计接收", d?.frames],
            ["坏帧", d?.badFrames],
            ["未知帧", d?.unknownFrames],
            ["丢弃字节", d?.discardedBytes],
            ["最近序号", s?.lastFrame?.sequence],
          ],
        ],
        [
          "设备",
          [
            ["数据来源", m.source],
            ["主控运行", unit(s?.lastFrame?.uptimeMs, "ms")],
            ["网关运行", unit(d?.gatewayUptimeSec, "s")],
            ["无线信号", unit(s?.wifi?.rssiDbm, "dBm")],
            ["网关缺帧", d?.missingFrames],
            ["最小空闲堆", unit(d?.minFreeHeapBytes, "B")],
          ],
        ],
      ];
  const groups: Group[] = [[overview], details, comm, [["最近事件", []] as Group]][tab];
  const page = ((part % groups.length) + groups.length) % groups.length;
  const [heading, metrics] = groups[page];

  const theme = themes[themeIndex] ?? themes[0];
  const { accent, dim, sub, bg, frame } = theme;
  const colorful = themeIndex === 0;
  const ascii = themeIndex === 1,
    neon = themeIndex === 3;
  const narrow = width < 58;
  const cols = Math.min(84, width - 1);
  const margin = " ".repeat(Math.max(0, Math.floor((width - cols) / 2)));
  const paint = (text: string, fg: number, fill = bg, bold = false) =>
    "\x1b[" + (bold ? "1;" : "22;") + "38;5;" + fg + ";48;5;" + fill + "m" + text;
  const length = (s: string) => measure(s.replace(/\x1b\[[0-9;]+m/g, ""));
  if (width < 38 || height < 16)
    return "\x1b[2K" + fit("窗口至少 38 列 × 16 行   Q 退出", width - 1) + "\x1b[J";
  const inset = narrow ? 1 : 3;
  const inner = cols - 2 * inset;
  const lines: string[] = [];
  function row(content = "", boxed = false) {
    const edge = boxed && frame ? frame[5] : " ";
    const padding = " ".repeat(inset - 1);
    lines.push(
      paint(edge + padding, sub) +
        content +
        paint(" ".repeat(Math.max(0, inner - length(content))) + padding + edge, sub),
    );
  }
  const mode = paused ? "已冻结" : badge === "REC" ? "录制中" : badge;
  const head = (demo ? "模拟 " : "") + (rtt ? "RTT" : m.source.includes("http") ? "HTTP" : "串口");
  const tag = theme.name + " " + (themeIndex + 1) + "/4";
  const title = (narrow ? "" : neon ? "HG:// " : "HOMEGUARD   ") + tag;
  const right = head + "  " + mode + (narrow ? "" : "   " + Math.floor(ms / 1000) + " s");
  row(
    paint(fit(title, inner - measure(right)), accent, bg, true) +
      paint(right, paused ? amber : colorful ? 222 : dim),
  );
  if (height >= 21) row();
  const tabs = ["概览", rtt ? "性能" : "详情", "通信", "事件"].map((name, i) => {
    const txt = i + 1 + " " + name;
    if (i !== tab) return paint(txt, colorful ? theme.labels[i] : dim);
    if (ascii) return paint("[" + txt + "]", accent, bg, true);
    if (neon) return paint(">" + txt + "_", accent, bg, true);
    return paint(" " + txt + " ", 16, colorful ? theme.labels[i] : accent, true);
  });
  row(tabs.join(paint(narrow ? "  " : "     ", dim)));
  row();
  const prefix = neon ? ">> " : ascii ? "* " : "";
  row(paint(fit(prefix + focus[0], inner), focus[1], bg, true));
  if (height >= 20) row();

  const hint =
    groups.length > 1 ? "  " + (page + 1) + "/" + groups.length + (narrow ? "  < >" : "  左右切换") : "";
  const cap = " " + heading + hint + " ";
  if (frame)
    lines.push(
      paint(
        frame[0] + frame[4].repeat(2) + cap + frame[4].repeat(cols - 4 - measure(cap)) + frame[1],
        sub,
      ),
    );
  else row(paint((neon ? "// " : "") + cap.trim(), sub, bg, true));
  const count = tab === 3 ? Math.max(1, Math.min(6, m.log.length)) : metrics.length;
  const available = Math.min(height - 1, 26) - lines.length - 2;
  const history = rtt ? m.gaps : m.distances;
  const showChart = live && tab === 0 && history.length > 0 && available >= count * 2 + 3;
  const spaced = available >= count * 2;
  for (let i = 0; i < count; i++) {
    if (spaced || (i === 0 && available > count)) row("", true);
    if (tab === 3) {
      row(paint(fit(m.log[i]?.trim() ?? "暂无事件", inner), i === 0 ? white : dim), true);
      continue;
    }
    const [key, value, color] = metrics[i];
    const col = narrow ? 14 : 22;
    const labelPrefix = narrow
      ? ""
      : colorful
        ? "▌  "
        : neon
          ? "0" + (i + 1) + " / "
          : ascii
            ? ":: "
            : "";
    const text = safe(value);
    const valueColor =
      color === red
        ? red
        : text === "—"
          ? dim
          : colorful
            ? theme.labels[i % 4]
            : neon || color === cyan
              ? accent
              : white;
    const label = paint(fit(labelPrefix + key, col), theme.labels[i % 4]);
    const dots = ascii ? " . . " : neon ? " > " : "";
    row(
      label + paint(dots, sub) + paint(fit(text, inner - col - dots.length), valueColor, bg, true),
      true,
    );
  }
  if (showChart && ascii) {
    const upper = rtt ? 50 : 100;
    const current = rtt ? gap : typeof r?.distanceMm === "number" ? r.distanceMm / 10 : undefined;
    const size = Math.min(inner - 16, 44);
    if (current !== undefined) {
      const index = Math.round(Math.min(1, Math.max(0, current / upper)) * (size - 1));
      row("", true);
      row(
        paint("0 [", dim) +
          paint("=".repeat(index) + "|", accent) +
          paint(".".repeat(size - 1 - index) + "] " + upper + (rtt ? " ms" : " cm"), dim),
        true,
      );
    }
  } else if (showChart) {
    row("", true);
    const data = history.slice(-Math.min(48, inner - 12));
    const symbols = "▁▂▃▄▅▆▇█";
    const peak = Math.max(1, ...data);
    // 渐变只代表时间顺序，告警由上方提示单独标红。
    const gradient = [75, 81, 111, 141, 177, 213, 211, 215];
    const plot = data
      .map((x, i) => {
        const bar = symbols[Math.round((x / peak) * (symbols.length - 1))];
        return colorful ? paint(bar, gradient[Math.floor((i * gradient.length) / data.length)]) : bar;
      })
      .join("");
    row(paint(rtt ? "间隔走势  " : "距离走势  ", dim) + (colorful ? plot : paint(plot, accent)), true);
  }
  if (lines.length < Math.min(height - 1, 26) - 2) row("", true);
  if (frame) lines.push(paint(frame[2] + frame[4].repeat(cols - 2) + frame[3], sub));
  else row();
  if (lines.length < Math.min(height - 1, 26) - 1) row();
  const keys = [
    ["T", "主题"],
    ["空格", paused ? "恢复" : "冻结"],
    ...(badge === "回放" ? [] : [["F8", "标记" + m.marks.length]]),
    inMenu ? ["Esc", "返回"] : ["Q", "退出"],
  ];
  if (width >= 70) keys.splice(1, 0, ["5-8", "直选"]);
  const footer = keys
    .map(
      ([k, v], i) => paint(k, colorful ? theme.labels[i % 4] : accent, bg, true) + paint(" " + v, dim),
    )
    .join(paint(narrow ? " " : "   ", dim));
  row(
    length(footer) <= inner
      ? footer
      : paint(inMenu ? "T 主题  空格 冻结  Esc 返回" : "T 主题  空格 冻结  Q 退出", accent),
  );
  return lines.map((l) => "\x1b[2K" + margin + l + "\x1b[0m").join("\r\n") + "\x1b[J";
}
