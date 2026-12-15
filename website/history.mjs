import { readFileSync } from 'node:fs'
import { resolve } from 'node:path'
import { fileURLToPath } from 'node:url'

const root = fileURLToPath(new URL('.', import.meta.url))
const read = (f) => readFileSync(resolve(root, f), 'utf8')
const img = (f) => {
  const mime = f.endsWith('.jpg') || f.endsWith('.jpeg') ? 'image/jpeg' : 'image/png'
  return (
    `data:${mime};base64,` +
    readFileSync(
      resolve(root, f === 'warm' ? '../simulator/Simulator/preview.png' : 'pages/images/' + f)
    ).toString('base64')
  )
}

const PHASES = [
  { id: 1, name: '阶段 1 · STM32 起步：建工程、点亮屏幕与触摸校准', span: '12-02 起步' },
  { id: 2, name: '阶段 2 · 传感器接入、双目标通信与 Web 上位机联调', span: '12-02 – 12-08' },
  { id: 3, name: '阶段 3 · LVGL 桌面仿真、暖色玄关原型与仓库规范化', span: '12-08 10:48 – 17:45' },
  { id: 4, name: '阶段 4 · ESP32-S3 无线网关与 Android NFC 手机端全链路', span: '12-08 17:45 – 22:07' },
  { id: 5, name: '阶段 5 · RTT 诊断终端、实机验收与项目架构文档体系', span: '12-11 – 12-15' }
]

const ROUNDS = [
  {
    id: 'r01',
    phase: 1,
    time: '12-02 起步',
    tool: 'Codex',
    title: '拆解课程任务书，盘点 STM32F429I-Discovery 官方 BSP 资源',
    is_key: false,
    attachments: ['📎 课程任务书', '📁 Utilities/STM32F429I-Discovery'],
    user_quote: '请你查看一下这个任务，梳理一下要完成的任务，然后查看……看一下 bsp 支持的外部设备；`STM32F429I-Discovery_FW_V1.0.1\\Utilities\\STM32F429I-Discovery`',
    reply_lead: '已对照课程任务书和官方固件包盘点完板载外设：LCD、SDRAM 和 STMPE811 触摸芯片已有现成 BSP 驱动可直接复用，HC-SR04、MPU6050、蜂鸣器则需按外接总线单独编写驱动。',
    actions: [
      '将任务书拆解为「超声波测距 + 串口上报 + 红灯告警」「门角检测 + 屏幕显示 + 无线拓展」等阶段目标',
      '逐一核对官方 `Utilities/STM32F429I-Discovery/` 下的 `lcd.c`、`sdram.c`、`ioe.c`、`discovery.c` 接口入口',
      '明确区分板载陀螺仪 `L3GD20` 与后续外接的 `MPU6050`'
    ],
    artifacts: ['形成第一版硬件资源与官方驱动复用清单，确定先验证显示与触控链路']
  },
  {
    id: 'r02',
    phase: 1,
    time: '12-02 起步',
    tool: 'Codex',
    title: '参考旧实验模板，独立创建 HomeGuard_F429 Keil 工程',
    is_key: true,
    attachments: ['📁 ex_template'],
    user_quote: '那你先参考之前的工程，创建一个新的工程，然后你想一下名字',
    reply_lead: '新工程已命名为 `HomeGuard_F429` 并放在 `Projects/` 同级目录下，完全保留原有课程实验，沿用 3 层相对路径引用 CMSIS、标准外设库与板卡 BSP，并独立输出 `HomeGuard_F429.hex`。',
    actions: [
      '对照旧实验 `Template.uvprojx`，核对器件 `STM32F429ZI`、ARM Compiler 5 与启动汇编 `startup_stm32f429_439xx.s`',
      '规划清晰的代码分组：`App`、`Core`、`BSP`、`UI`、`Comm`，避免把业务代码堆在 `User` 里',
      '分离目标名称与 `Objects/HomeGuard_F429.hex` 输出目录'
    ],
    artifacts: ['可独立打开、编译和烧录的 `MDK-ARM/HomeGuard_F429.uvprojx` 工程骨架']
  },
  {
    id: 'r03',
    phase: 1,
    time: '12-02 起步',
    tool: 'Codex',
    title: '点亮板载 LCD 并在触摸按下时实时显示 X/Y 坐标',
    is_key: false,
    attachments: [],
    user_quote: '先把屏幕和触摸驱动了吧……你是参考官方 `Utilities` 这里的吗',
    reply_lead: '已复用官方 `LCD_Init()`、`IOE_Config()` 和 `IOE_TP_GetState()` 打通显示与触摸，上电后屏幕显示状态并在手指按下时实时刷新 X/Y 坐标，同时经串口输出初始化状态。',
    actions: [
      '完成 SPI、SDRAM 帧缓冲、LTDC 图层初始化与清屏文字绘制',
      '封装 `BSP/touch.c` 对接 STMPE811 触摸状态读取，把官方驱动与业务显示解耦',
      '补充串口启动日志区分 `LCD ready` 与 `STMPE811 touch ready`'
    ],
    artifacts: ['第一版屏幕点亮 + 触摸坐标显示固件，实机确认能正常出数']
  },
  {
    id: 'r04',
    phase: 1,
    time: '12-02 起步',
    tool: 'Codex',
    title: '将坐标数字升级为 3×3 九宫格点击测试页',
    is_key: false,
    attachments: [],
    user_quote: '按下屏幕时显示 X/Y 坐标这个可以但是延迟比较高正常吗？你搞一些方块让我点击测试一下，这个感觉测试起来不方便',
    reply_lead: '已把屏幕改成 3×3 九宫格试纸：每格 62×62 px、间距 9 px，命中方块立即高亮并累加点击次数，点在缝隙不误触发，一眼就能分清偏移、误触还是漏记。',
    actions: [
      '在 240×320 屏幕上排布 3×3 方块阵列（X=18 起、Y=106 起，步进 71 px）',
      '编写 `TileAt()` 精准过滤区域外与 9 px 缝隙，并用 `DrawTapCount()` 刷新编号与计数'
    ],
    artifacts: ['可反复回归使用的 3×3 触摸点击测试页（后续迁移到 LVGL 模拟器的 Touch 页）'],
    images: ['06_touch.png']
  },
  {
    id: 'r05',
    phase: 1,
    time: '12-02 起步',
    tool: 'Codex',
    title: '发现横向跨度缩放偏差，实现 X 轴两点校准并固化默认参数',
    is_key: true,
    attachments: [],
    user_quote: '测试感觉触摸定位有点偏左，是电阻屏问题吗……这下可以了，那要不要串口返回一下参数，你固定一下……好了',
    reply_lead: '实测左十字目标 40 读数 79、右十字目标 199 读数 160，说明不是固定平移而是横向跨度压缩。已实现 B1 按键触发的两点采样均值校准、串口打印参考值，并将 `79 / 160` 固化为默认宏。',
    actions: [
      '新增 B1 按键进入两点校准：左右十字各采最多 32 个有效样本求平均，拦截间距过近的误触',
      '实现线性映射 `MapTouchX()`：`40 + (X - 79) × 159 / 81`，输出限幅 `0–239`',
      '在 `Comm/telemetry.c` 输出校准参考值，并在 `UI/screen.c` 固化 `CAL_DEFAULT_LEFT_X = 79`、`CAL_DEFAULT_RIGHT_X = 160`'
    ],
    artifacts: ['实机点准 9 个方块，触摸起步阶段完成验收'],
    extra_title: '本块屏幕实测两点标定参数',
    extra_rows: [
      ['左侧目标十字', '目标 X = `40` · 实测读数 = `79`（需修正 `-39 px`）'],
      ['右侧目标十字', '目标 X = `199` · 实测读数 = `160`（需修正 `+39 px`）'],
      ['映射公式', '`x = 40 + (measured - 79) * 159 / 81`，上电默认加载宏参数']
    ],
    images: ['07_calibration.png']
  },
  {
    id: 'r06',
    phase: 2,
    time: '12-02 – 12-08',
    tool: 'Codex',
    title: '接入 HC-SR04 超声波测距与 MPU6050 相对门角解算',
    is_key: false,
    attachments: [],
    user_quote: '然后我接下去要测试 HC-SR04 和 IMU，其中 IMU 通过 IIC 读取，告诉我连线……直接在屏幕上显示，把滤波和零飘调好',
    reply_lead: '已完成 HC-SR04（PC8 触发 / PA5 回波）与 MPU6050（PA8 / PC9 与触摸共用 I²C3）驱动，将底层读数与门角解算拆分：关门静置自动估计陀螺仪零偏，再按竖直重力方向投影积分求相对门角。',
    actions: [
      '编写 `BSP/hc_sr04.c` 与 `BSP/mpu6050.c`，明确区分有效距离、无回波与超量程状态',
      '编写 `App/imu_motion.c` 完成静置零偏校准、重力轴投影角速度积分与异常值保护',
      '在板载屏幕与串口同步展示实时距离、TURN 相对门角与六轴原始值'
    ],
    artifacts: ['传感器采集与门角解算模块就绪，为安防告警与多端遥测提供数据源'],
    images: ['05_sensors.png']
  },
  {
    id: 'r07',
    phase: 2,
    time: '12-02 – 12-08',
    tool: 'Codex',
    title: '一份代码双 Keil 目标：条件编译支持文本与二进制两种串口协议',
    is_key: true,
    attachments: [],
    user_quote: '我后续可能打算搞个上位机，可以通过条件编译支持 2 种通讯方式……那这两个目标是怎么判断对应代码的？',
    reply_lead: '已用单个 Keil 工程管理两个 Target，完全共用传感器和业务逻辑，仅通过预处理宏 `HOMEGUARD_BINARY_TELEMETRY` 切换 PA9 串口编码：文本目标兼容串口助手，二进制目标面向高速图形上位机。',
    actions: [
      '保留 `HomeGuard_LVGL`（文本日志 + `HG1` 快照）与 `HomeGuard_LVGL_Binary`（`A5 5A` v1 帧 + CRC16）双目标',
      '设计 v1 帧格式：帧头 `A5 5A`、版本号、消息类型（测距 `02` / IMU `03` / 安防 `06` / 刷卡 `07`）、序号、板端时间戳与 CRC16-CCITT-FALSE'
    ],
    artifacts: ['确立 `Comm/PROTOCOL.md` 协议规范与双目标并行构建机制'],
    extra_title: 'Keil 双目标串口输出对照',
    extra_rows: [
      ['HomeGuard_LVGL', 'PA9 输出文本日志与 `HG1` 快照 → 串口助手 / C# 监视器'],
      ['HomeGuard_LVGL_Binary', 'PA9 输出 `A5 5A` 二进制 v1 帧 → Web 上位机 / Node 后端 / 彩色终端'],
      ['PC12 (UART5)', '两个目标均向 ESP32-S3 网关发送二进制 v1 帧']
    ]
  },
  {
    id: 'r08',
    phase: 2,
    time: '12-02 – 12-08',
    tool: 'Codex',
    title: '输出跨工具交接规范并搭建 Node/TypeScript 共用后端',
    is_key: false,
    attachments: ['📄 docs/BACKEND_HANDOFF.md'],
    user_quote: '那你完成后端部分和单片机的部分？前端部分我交给 Gemini 了，后面再对接，你给个交接文档',
    reply_lead: '已编写 `docs/BACKEND_HANDOFF.md` 锁定全部字段名、单位（距离 mm、角度 0.1°）、失效语义与状态归属，并搭好 `desktop/backend/` TypeScript 后端，通过 HTTP `/api/state` 和 SSE `/api/events` 对外分发遥测。',
    actions: [
      '在 `desktop/backend/src/` 实现 `protocol.ts`（v1 拆帧与 CRC16）、`source.ts`（串口自动重连）、`telemetry.ts`（按帧类型合并快照）和 `http.ts`（HTTP/SSE）',
      '明确 123 mm 在前端显示 12.3 cm、无回波不得误画为 0 cm 等关键语义'
    ],
    artifacts: ['`docs/BACKEND_HANDOFF.md` 跨端交接文档', '`desktop/backend/` Node 共用后端核心与 HTTP/SSE 服务']
  },
  {
    id: 'r09',
    phase: 2,
    time: '12-02 – 12-08',
    tool: 'Antigravity',
    title: 'Antigravity 接棒：打造零编译工业实验室风 Web 图形端上位机',
    is_key: true,
    attachments: ['📄 docs/BACKEND_HANDOFF.md'],
    user_quote: '按交接文档完成电脑端 Web 图形上位机，能直观展示超声波雷达、3D 门体姿态、实时波形和事件流，并支持无硬件演示',
    reply_lead: '已完成 `desktop/frontend/` 纯静态原生 Web 上位机（无需编译打包），集成 2.5D 超声波雷达、3D 门体姿态投影、多通道高频示波器与告警音效，同时支持本地沙盒、浏览器 Web Serial 直连和 Node 后端 SSE 三种模式。',
    actions: [
      '采用纯原生 HTML/CSS/Canvas/JS 构建，拆分为 `store.js`、`audio.js`、`transport.js`、`radar25d.js`、`imu3d.js`、`charts.js`、`simulator.js`、`app.js` 共 8 个模块',
      '内置独立浏览器端 v1 二进制拆帧器与 `EventSource` SSE 订阅客户端，支持一键切换数据源',
      '提供 `start_ui.bat` 一键启动本地静态服务并补齐 `tests/host_ui.test.mjs` 前端逻辑回归测试'
    ],
    artifacts: ['`desktop/frontend/` 完整 Web 图形端上位机（已同步部署为 GitHub Pages 在线沙盒）'],
    images: ['web.png']
  },
  {
    id: 'r10',
    phase: 3,
    time: '12-08 10:48 – 11:10',
    tool: 'Codex',
    title: '搭建 Windows SDL2 LVGL 模拟器并复用背景图省下 94 KB Flash',
    is_key: false,
    attachments: [],
    user_quote: '我需要基于 Windows 的 SDL2 模拟器，不要随便放大很糊……启动图和主界面背景共用的吧',
    reply_lead: '已用 CMake + SDL2 搭好 240×320 整数倍缩放的 Windows 模拟器（按 `Z` 切 1×/2×），直接编译板端共享的 `homeguard_ui.c`；合并启动图与主界面共用背景后，Keil RO-data 直降 94,432 字节。',
    actions: [
      '在 `stm32/Projects/HomeGuard_F429/PcSimulator/` 编写 `windows_widgets.c` 情景状态机与 `1–9/O/C/Z` 键盘热键',
      '通过 `tools/gen_lvgl_assets.py` 生成原生 LVGL 位图资源并消除重复背景数组'
    ],
    artifacts: ['可脱离开发板调试 240×320 界面的 `HomeGuard_LVGL_SDL2.exe`', 'RO-data 由 `414,412` 字节降至 `319,980` 字节'],
    extra_title: '复用背景资源前后 Keil 存储占用对比',
    extra_rows: [
      ['RO-data（只读图片/常量）', '`414,412 B` → **`319,980 B`**（直省 `94,432 B`）'],
      ['Code（指令区）', '`154,248 B` → `154,288 B`（仅 +40 B）']
    ],
    images: ['02_security_standby.png']
  },
  {
    id: 'r11',
    phase: 3,
    time: '12-08 11:14 – 11:51',
    tool: 'Codex',
    title: '设计暖色玄关动效与 7 页交互原型，超声波改雷达刻度条',
    is_key: false,
    attachments: [],
    user_quote: '感觉没必要显示过多文字，超声波做成类似 `||||||||·|||||` 雷达刻度，主界面不要改，RFID 放测试页里',
    reply_lead: '已独立构建暖光玄关动效与 7 页 SDL2 交互原型：用门扇开合表达角度、刻度亮点表达距离，并把 RFID 测试收敛到设置页，与板载共享 UI 工程清晰分轨维护。',
    actions: [
      '在 `simulator/DoorAnimation/` 产出暖色玄关开门动图并分离背景与门扇图层',
      '在 `simulator/Simulator/` 完成 7 页交互验证原型，将 RFID 与触摸、蜂鸣器测试并列放入测试页'
    ],
    artifacts: ['`simulator/DoorAnimation/HomeGuard_Door_Animation.gif`', '`simulator/Simulator/` 独立暖色交互原型'],
    images: ['warm']
  },
  {
    id: 'r12',
    phase: 3,
    time: '12-08 16:18 – 17:45',
    tool: 'Codex',
    title: '归档 OTA 实验，将全栈工程规范迁移至 HomeGuard 独立仓库',
    is_key: false,
    attachments: [],
    user_quote: '感觉没必要做 OTA，先归档……把项目迁移到 `D:\\.workspace\\HomeGuard`，目录按 `stm32/ esp32/ desktop/ app/` 整理并上传 GitHub',
    reply_lead: '已将 OTA 原型归档到 `experiments/ota/`，把 STM32、ESP32、桌面上位机、模拟器与文档统一整理进 `D:\\.workspace\\HomeGuard` 并初始化 Git 推送到 `MinMie998/HomeGuard`。',
    actions: [
      '规划顶层多端目录：`stm32/`、`esp32/`、`desktop/`、`app/`、`simulator/`、`docs/`、`tools/`、`tests/`',
      '清理构建临时产物与本机凭据配置，完成 Git 初始化并推送至 GitHub 仓库'
    ],
    artifacts: ['统一的 `MinMie998/HomeGuard` 全栈仓库结构']
  },
  {
    id: 'r13',
    phase: 4,
    time: '12-08 17:45 – 18:30',
    tool: 'Codex',
    title: '独立 PC12 接入 ESP32-S3 网关，实现自动弹页扫描配网',
    is_key: true,
    attachments: [],
    user_quote: 'ESP32 写一个配网界面不是更好吗？`menuconfig` 不现实，能不能自动搜 Wi-Fi 且连上热点后自动弹页？',
    reply_lead: '已用 STM32 的 PC12 (UART5) 单独对接 ESP32-S3，实现首次启动开热点、Captive Portal 拦截自动弹页、扫描 2.4 GHz Wi-Fi 按信号排序、试连成功后再保存，并对外暴露 `/api/state` JSON 接口。',
    actions: [
      '实现 `esp32/main/wifi_setup.c`、`setup_http.c` 与 `setup.html` 移动端配网页',
      '响应手机系统联网探测实现连接热点自动弹页，简化热点密码并补充 `homeguard://connect?ip=` 回填链接',
      '实机烧录 ESP32-S3 并验证配网与局域网状态输出'
    ],
    artifacts: ['`esp32/` 无线网关固件（支持 Captive Portal 配网 + `GET /api/state`）'],
    images: ['setup.png']
  },
  {
    id: 'r14',
    phase: 4,
    time: '12-08 18:30 – 21:20',
    tool: 'Antigravity',
    title: 'Antigravity 从零构建 Android App：NFC HCE 门卡 + 2.5D/3D 双视图 + 自动签名发版',
    is_key: true,
    attachments: ['📄 app/README.md', '📄 docs/RFID_HCE_HANDOFF.md'],
    user_quote: '完成 Android 手机端：支持零 Root NFC 门卡模拟、局域网看门与超声波标尺，并配好 GitHub Actions 自动签名发布和应用内更新',
    reply_lead: '已用 Kotlin 2.2 + Jetpack Compose 从零交付 Light Matte Aluminum 浅铝实验室风 Android App：内置 ISO 14443-4 NFC HCE 虚拟门卡、2.5D 暖色玄关门/3D 交互门双视图与自动签名 CI，R8 裁剪后 Release APK 从 18.5 MB 瘦身到约 2.2 MB。',
    actions: [
      '实现 `HomeGuardHceService` + `ApduProtocol`（AID `F04847444F4F52`）及 APDU 十六进制实时监视器，编写 `docs/RFID_HCE_HANDOFF.md`',
      '移植暖色玄关门 `EntrywayDoorCanvas` 并支持一键切换 3D 交互门 `Door3DCanvas` 与 HC-SR04 标尺',
      '配置 `.github/workflows/android-release.yml` 固定 Keystore 签名、生成 `latest.json` 与 `SHA256SUMS.txt`，启用 R8 代码与资源裁剪并增加后台保活开关'
    ],
    artifacts: ['`app/` Android 原生工程与 GitHub Releases 自动化发版流水线（`v1.0.1` → `v1.0.7` 连续通过）'],
    images: ['app-cards.jpg', 'app-monitor-alert.jpg', 'app-monitor-near.jpg']
  },
  {
    id: 'r15',
    phase: 4,
    time: '12-08 21:30 – 21:48',
    tool: 'Antigravity',
    title: 'v1.0.8：零固件改动 48 线程局域网 / 热点 ESP32 自动搜索发现',
    is_key: false,
    attachments: [],
    user_quote: '我发现 ESP32 配网后连到手机并不是原来那个 IP 地址，导致手机 App 找不到设备，你搞个自动搜索吧',
    reply_lead: '已推出 `v1.0.8` 零固件改动自动发现功能：App 端自动枚举当前 Wi-Fi / 手机热点网段，48 线程并发探测 `/api/state` 指纹，搜到 HomeGuard 网关后立即自动切换 IP 并重连。',
    actions: [
      '新增 `GatewayDiscovery.kt` 与 `GatewayDiscoveryController.kt`，支持网段自动识别、48 线程并发扫描与进度条取消',
      '在监控页、离线报错条与联调页均接入一键「自动搜索设备」入口，并新增 `GatewayDiscoveryTest.kt` 单测',
      '通过 19/19 单元测试与 R8 Release 编译，云端发布 `app-v1.0.8` 并实机验证搜索成功'
    ],
    artifacts: ['`HomeGuard-v1.0.8.apk` 正式发布，实机确认无需手动查 IP 即可搜到 ESP32'],
    images: ['app-discovery.jpg']
  },
  {
    id: 'r16',
    phase: 4,
    time: '12-08 21:53 – 22:07',
    tool: 'Antigravity',
    title: 'v1.0.9：内置 6 条镜像/直连多线路并发测速与低速自动切源下载器',
    is_key: true,
    attachments: [],
    user_quote: '搜索设备可以了，但是下载没速度非常慢，能不能弄多个线路检查、内置几个镜像线路并支持自己切换？',
    reply_lead: '已重构 `AppUpdater` 与联调更新面板并发布 `v1.0.9`：内置 6 条直连/镜像线路支持一键并发测速与自由切换，去掉小包冗余 `Range` 探测，下载超 5 秒低速（< 25 KB/s）自动熔断切源，同时支持下载中手动切源、取消与浏览器兜底。',
    actions: [
      '内置 GitHub 直连、`gh-proxy 主线`、`ghfast 镜像`、`gh-proxy 香港`、`gh-proxy.org`、`GitMirror` 共 6 条线路及自动择优模式，持久化所选线路',
      '实现多线路并发测速（直连加 `?_ts=` 防缓存，镜像用 `Cache-Control: no-cache` 规避代理拒参）与低速熔断切源',
      '补充 3 项路由与熔断单测（总计 22/22 通过），云端发布 `app-v1.0.9`'
    ],
    artifacts: ['`HomeGuard-v1.0.9.apk`（`2.21 MiB`）与 6 线路多源测速更新体系'],
    extra_title: '内置 6 条可切换下载线路',
    extra_rows: [
      ['自动择优', '按测速结果优先最新版本且最低延迟线路，遇慢速自动顺序回退'],
      ['内置节点', 'GitHub 直连 · `gh-proxy.com` · `ghfast.top` · `hk.gh-proxy.com` · `gh-proxy.org` · `hub.gitmirror.com`'],
      ['兜底能力', '支持自定义镜像前缀自动去重加入、下载中一键「切下一线路」/「取消」及「浏览器下载 ↗」']
    ],
    images: ['app-updater.jpg']
  },
  {
    id: 'r17',
    phase: 5,
    time: '12-11 21:41 – 12-12 12:30',
    tool: 'Codex',
    title: '整理总交接文档，落地 FreeRTOS 三任务实验工程与 ST-LINK RTT 诊断流',
    is_key: false,
    attachments: ['📄 docs/HANDOFF.md'],
    user_quote: '整理项目交接文档方便后续交接……能不能用 ST-LINK 的 RTT 做诊断采集，专门抓哪里延迟高、会卡住？',
    reply_lead: '已完成 `docs/HANDOFF.md` 与 `docs/dependencies.md`，在 `Experimental/FreeRTOS/` 拆分 Sensor / LVGL / Comm 三任务，并建立基于 OpenOCD + ST-LINK RTT 的 20 字节事件采集、F8 前后 5 秒窗口标记与本地 JSONL 录制回放链路。',
    actions: [
      '统一梳理各子模块构建命令、验证状态与待测清单写入 `docs/HANDOFF.md`',
      '实现 `tools/rtt/start.ps1` 启动脚本与 RTT 二进制记录拆包、慢样本（> 30 ms）统计模型'
    ],
    artifacts: ['`docs/HANDOFF.md` 总交接文档', 'FreeRTOS + RTT 性能诊断实验链路']
  },
  {
    id: 'r18',
    phase: 5,
    time: '12-12 17:21 – 20:41',
    tool: 'Codex',
    title: '与后端共用工程打造多主题彩色终端 TUI，并打包单文件 HomeGuard.exe',
    is_key: true,
    attachments: [],
    user_quote: '用 Node.js 写一个终端形式的上位机，终端特色就是 DOS 样式配丰富色彩，多做几套主题让我切，能打包成 EXE 吗？',
    reply_lead: '已在 `desktop/backend/src/cli/` 完成与 Node 后端共用同一工程的彩色终端 TUI：拆成 4 页清爽视图与 4 套实时切换主题，支持 8 个模式入口（模拟 / RTT / 串口 / HTTP / 回放 / 分析），并通过 `esbuild` + Node SEA 打包成免环境单文件 `HomeGuard.exe`。',
    actions: [
      '复用上层 `protocol.ts`、`source.ts`、`telemetry.ts`，在 `src/cli/` 编写 `main.ts`、`menu.ts`、`inputs.ts`、`model.ts`、`view.ts`、`platform.ts`',
      '按反馈优化信息密度与 4 套高对比配色主题（`5–8` 直选、`Space` 冻结画面、`F8` 标记卡顿）',
      '编写 `packaging/build.mjs` 将 JS 产物、`serialport.node` 原生插件与 `start.ps1` 封装为 `desktop/dist/HomeGuard.exe`'
    ],
    artifacts: ['`desktop/HomeGuard.cmd` 源码入口与 `desktop/dist/HomeGuard.exe` 单文件独立终端'],
    images: ['terminal0.png', 'terminal3.png']
  },
  {
    id: 'r19',
    phase: 5,
    time: '12-15 08:40 – 09:25',
    tool: 'Codex',
    title: '实机回归裸机主线：蜂鸣器门角告警、4 秒屏幕授权与独立 C# 监视器',
    is_key: false,
    attachments: [],
    user_quote: '先不要上 RTOS，蜂鸣器低电平触发改为异常开门角度响、屏幕点击授权 4 秒合法开门并可静音；再写个简单的串口上位机，把 ESP32 部分补好',
    reply_lead: '已回归裸机主线完成实机联调：近距 30 cm 仅亮红灯、未授权开门触发 PB7 蜂鸣器并弹出静音/消警按钮、屏幕点 Allow Open 授权 4 秒；同时交付零依赖单文件 C# 监视器 `HomeGuardMonitor.exe` 读取 `HG1` 文本快照。',
    actions: [
      '分离距离告警与门角告警、静音与消警逻辑，移除未接入的 RC522 阻塞，加入 IMU 短时读失败重试保护',
      '在 PA9 补充 `HG1` 文本快照、在 PC12 同步安防状态帧给 ESP32 网关',
      '编写 `desktop/monitor/Monitor.cs` + `build.ps1`（系统 `csc.exe` 单文件直编，无 `.sln`/`.csproj`）及离线自测样例 `sample.txt`'
    ],
    artifacts: ['裸机实机开机与门角/蜂鸣器演示链路', '`desktop/monitor/Monitor.cs` → `desktop/dist/HomeGuardMonitor.exe`'],
    images: ['LCD-after-boot.png', '03_security_alert_forced.png', 'Monitor-before-retry.png']
  },
  {
    id: 'r20',
    phase: 5,
    time: '12-15 16:50 – 18:46',
    tool: 'Codex',
    title: '搭建 VitePress 图文文档站并通过 GitHub Pages 上线公网版',
    is_key: false,
    attachments: [],
    user_quote: '我需要分享给别人，GitHub 正好可以部署网页，把图文文档、上位机源码和在线沙盒一起部署上去',
    reply_lead: '已用 VitePress 1.6 搭建 `website/` 静态文档站并配置 `.github/workflows/pages.yml` 自动部署，将全部 3 款上位机源码与 Node 后端同步至公开 `main` 分支，在线内置 Web 沙盒与协议实验室。',
    actions: [
      '配置 VitePress 侧边栏、本地搜索、在线 `/demo/index.html` 沙盒打包与 `check.mjs` 全站链接校验',
      '将 `desktop/monitor/`、彩色终端 TUI 与配套 Node 后端统一合入 `main` 并上线 GitHub Pages'
    ],
    artifacts: ['公网在线文档站 `https://minmie998.github.io/HomeGuard/` 与在线沙盒']
  },
  {
    id: 'r21',
    phase: 5,
    time: '12-15 18:56 – 19:15',
    tool: 'Antigravity',
    title: 'Antigravity 收口重构：补齐项目总览、3+1 上位机架构/编译清单与双视图演进实录',
    is_key: true,
    attachments: ['📄 项目演进与对话历史.html（参考模板）'],
    user_quote: '就算是共用后端也要写好项目架构和目录结构，比如 C# 上位机用了哪些文件编译的；报错相关的删掉不管，把你这边的对话也补充进来，做成双视图完整实录',
    reply_lead: '已全面重写项目总览（`start.md`）、电脑端总架构（`desktop.md` / `desktop/README.md`）与 4 篇上位机独立架构/编译清单页，并按同款双视图模板升级本演进实录，完整串联 Codex 与 Antigravity 21 轮核心协作线并同步上线。',
    actions: [
      '砍掉冗余的逐行代码解读与零碎 Keil 报错段落，补齐全系统架构图、`desktop/` 完整目录树和各端编译/打包文件清单',
      '重写 `website/history-template.html` 与 `website/history.mjs`，整合 Codex + Antigravity 真实时间线、双工具分工弹窗与全屏架构深解视图',
      '通过 `vitepress build && node check.mjs` 全站校验并仅将文档改动安全同步至 `main` 与 GitHub Pages'
    ],
    artifacts: ['重构后的全站架构与上位机编译文档体系', '新版双视图 `HomeGuard · 项目演进与双工具协作实录`（`history.html`）']
  }
]

export function historyPage() {
  const payload = {
    phases: PHASES,
    rounds: ROUNDS.map((r) => ({
      ...r,
      images: (r.images || []).map(img)
    }))
  }
  return read('history-template.html').replace(
    '/*DATA*/',
    () => JSON.stringify(payload).replaceAll('<', '\\u003c')
  )
}
