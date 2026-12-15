import {readFileSync} from 'node:fs'
import {resolve} from 'node:path'
import {fileURLToPath} from 'node:url'

const root=fileURLToPath(new URL('.',import.meta.url))
const read=f=>readFileSync(resolve(root,f),'utf8')
const quotes=s=>[...s.matchAll(/^> \*\*我(?: · \d+)?\*\*　(.+)$/gm)].map(m=>m[1].replaceAll(String.fromCharCode(96),''))
const sections=s=>s.split(/^## \d+　/gm).slice(1)
const stages=['读任务书，建立工程','点亮屏幕，确认触摸','排查下载，校准横坐标','采集传感器，接入电脑','模拟界面，连接手机','调试实板，整理发布']
const items=[
// 标题、复盘、行动、交付、延伸阅读、关联图片
['先把任务拆开','任务书里要做测距、识别、开门判断和显示。第一步是看清板上有什么，哪些模块还要外接。','把课程评分点按输入、处理和输出分组。|核对 STM32F429I-Discovery 的开发板支持包。','列出优先验证的三项板载资源：LCD、触摸和用户按键。','hardware'],
['定位到官方板卡目录','这个目录把排查范围缩到了具体板卡。LCD、SDRAM 和触摸都有可直接复用的入口。','按文件名核对 lcd.c、sdram.c 和 ioe.c 的职责。|区分板上的 L3GD20 和后来外接的 MPU6050。','显示从 LCD_Init 入手，触摸从 IOE_Config 和 IOE_TP_GetState 入手。','hardware'],
['给新工程取名 HomeGuard_F429','保留旧实验，给新项目独立的 Keil 入口。把新目录放在 Projects 下，原来的库路径仍能沿用。','对照现存模板，检查 STM32F429ZI、ARM Compiler 5 和启动汇编。|保留 CMSIS、标准外设库和板卡 BSP 的相对路径。|将目标名和输出文件与旧实验分开。','MDK-ARM/HomeGuard_F429.uvprojx 和独立的 Objects/HomeGuard_F429.hex 输出路径。最早的中间 HEX 未单独留档。','hardware'],
['让一次按压变成可见的 X、Y','先让屏幕显示固定内容，触摸按下后再更新数字。这样显示和输入可以分别验收。','初始化 LCD、图层和 LTDC。|配置 STMPE811，读取按下标志和 X、Y 坐标。','第一版坐标显示。第 06 条反馈确认已经能出数。','hardware'],
['确认官方代码和自己的代码各管什么','官方 Touch_Panel 例程读取坐标后画圆。HomeGuard 用读数做反馈，后面再加点击命中和校准。','沿 LCD_Init 核对 SPI、SDRAM、LTDC 初始化。|跟踪 IOE_TP_GetState 的输入和返回值。','留下了从 Utilities 板卡驱动到 BSP/touch.c，再到 UI/screen.c 的调用路径。','journal'],
['把延迟和偏移分开看','按下多久才显示，和显示的点离手指多远，是两个不同问题。当时只有手感反馈，没有毫秒级测量。','记录坐标显示已通过。|把下一轮验证改成有明确目标的点按，避免边按边读数字。','现存裸机代码按 10 ms 间隔轮询。这个间隔不能用作实测触摸延迟。','journal'],
['用九宫格验证落点','给每次点击一个明确编号。点中心检查落点，点缝检查误触，反复点同一格检查漏记。','排成三行三列，每格 62 像素，间距 9 像素。|TileAt 排除空隙，DrawTapCount 记录编号和次数。','留下了可以反复使用的点按测试页。下图为后续模拟器导出的界面。','journal',['06_touch.png']],
['先确认程序有没有下载成功','两张截图分别显示 Internal command error 和 Flash Download failed。编译通过也可能仍在运行旧固件。','区分构建与下载两个阶段。|复查时应核对 ST-LINK、SWD 和 Flash 算法，再以方块页确认新程序已运行。','下一条反馈确认能继续测试。没有保留具体哪一步恢复下载的证据。','journal',['keil-command.png','keil-flash.png']],
['从“偏左”回到两个参考点','如果是整屏平移，两侧应当往同一个方向修正。这块屏的读数却恰好相反。','左侧目标 40，实测 79，需要减 39。|右侧目标 199，实测 160，需要加 39。','两个十字横跨 159 px，读数只跨 81。项目增加了 X 轴两点校准。','journal',['07_calibration.png']],
['官方取点，项目负责映射','进入映射函数的是官方驱动处理过的坐标。校准逻辑和方块判断由项目自己完成。','按下时每侧最多采 32 个有效样本，抬手后取平均。|右侧比左侧多不到 79 时重新取点。|用直线映射横坐标，输出限制在 0–239。','MapTouchX 的默认映射为 40 + (X − 79) × 159 / 81，Y 保持原值。','journal'],
['把这块屏的校准值带到下次启动','用户确认手感改善后，接下来要解决重启后的复用问题。','Comm/telemetry.c 区分上电默认值和新测参考值。|UI/screen.c 用 CAL_DEFAULT_LEFT_X 和 CAL_DEFAULT_RIGHT_X 存放默认值。','默认参考值为 79 和 160。重新标定只更新运行变量，想固化另一组数需更新宏并重新编译。','journal'],
['触摸阶段收尾','这一句确认了阶段结果。下一次提问开始接入 HC-SR04 和 IMU。','把独立工程、坐标显示、方块检测、两点校准和串口输出列为后续回归项。','第一次有了观察新外设的两个窗口：板载屏幕和串口。','journal'],
['接入距离和角度','先在屏幕和串口看原始数据，再计算门相对关门位置转了多少。','PC8 触发，PA5 计时。|MPU6050 与触摸共用 I²C3。|关门静置测偏差，投影角速度后积分。','形成测距和姿态处理模块。图为模拟器的 Sensors 页。','firmware',['05_sensors.png']],
['一份代码，两种串口输出','Keil 的目标决定 PA9 输出文本还是二进制。','比较两个 Target 的 Define 设置。|使用 HOMEGUARD_BINARY_TELEMETRY 选择编码器。','串口助手和图形端分别有匹配的固件目标。','protocol'],
['Codex 与 Gemini 约定接口','Codex 负责通信和板端，Gemini 参与 Web 界面。','约定字段名称、单位、失效语义与状态归属。|用 123 mm 对照前端 12.3 cm。','接口交接文档和 Web 上位机。图为沙盒运行画面。','web',['web.png']],
['在 Windows 预演 LVGL','用 SDL2 先验证 240 × 320 画布和按键，再看图片占用了多少 Flash。','保留 Z 键切换原始尺寸。|对照复用背景前后的 Keil 输出。','RO-data 从 414412 降到 319980 字节。节省 94432 字节，不涉及帧率估算。','display',['02_security_standby.png']],
['用门扇和刻度表达传感器','门的动作表达角度，刻度上的亮点表达距离。','独立制作暖光玄关原型。|将 RFID 测试留在设置页。','暖色原型与共享板载 UI 分开维护。下图为原型。','prototype',['warm']],
['给手机留一条独立链路','电脑继续使用 PA9，PC12 单独给网关发送二进制。','USART 与网关分开。|ESP32-S3 扫描网络，提供配网页和状态接口。','手机可读网关状态。下面是用演示网络渲染的配网页，尚未验证远程开门。','wireless',['setup.png']],
['先回裸机排查','讨论过 RTOS 和动画后，实机阶段决定先把调度方式固定。','保留 Sensor、LVGL、Comm 三任务实验工程。|切回裸机，逐个恢复外设。','两套工程独立保留，不能仅凭编译结果判断哪套更快。','debug'],
['把卡顿记录带回电脑','通过 RTT 记录调试事件，用终端回放按键附近的时间段。','F8 标记操作窗口。|拆成四页，加入四套主题与快捷键。','HomeGuard.exe 独立终端。图为模拟数据的 ANSI 排版。','terminal',['terminal0.png']],
['关闭其他模块，再测触摸','停用其他模块后触摸恢复，随后调整了接线。','缩小触摸故障范围。|把开机恢复 Security 页加入验收。','恢复点按，但仅凭这些操作不能认定根因。','debug'],
['蜂鸣器从距离测试切换到门角告警','先用挡板验证低电平触发，再将声音交给门角状态机。','确认 PB7 低有效。|屏幕授权 4 秒内有效一次，静音和消警分开。','近距只亮灯，未授权开门才响。图为模拟器告警。','firmware',['03_security_alert_forced.png']],
['为什么门角又 Unknown 了？','完成简单监视器后，门角再次失效。看到了先后关系，还没有证据表明是通信引起。','加入 HG1 文本快照和网关状态帧。|短时失败重试，参考丢失后明确要求归零。','启动时实机显示 Closed 0.0°。观察约 41 秒后仍出现连续读失败，长期稳定性待测。','debug',['LCD-after-boot.png','Monitor-before-retry.png']],
['把不同阶段的产物整理给读者','复查目录后补齐其他上位机、App 和模拟器，再将教程和沙盒部署到 GitHub Pages。','按使用场景区分三款电脑软件。|把网页演示与图文手册放在同一个仓库。','已有公开教程及在线上位机。','downloads']
]
export function historyPage(){
 const first=quotes(read('pages/journal.md')).map(x=>[x])
 const later=sections(read('pages/integration.md')).map(quotes)
 const all=[...first,...later]
 if(first.length!==12||all.length!==items.length||all.some(x=>!x.length))throw Error('核对手记分段与原话')
 const posts=items.map(([title,note,act,out,link,images=[]],i)=>({
   n:i+1,stage:[3,7,12,15,18,24].findIndex(x=>i<x),title,note,act:act.split('|'),out,link,
   messages:all[i],key:[3,7,8,9,11,14,18,21,23].includes(i+1),
   images:images.map(f=>'data:image/png;base64,'+readFileSync(resolve(root,f==='warm'?'../simulator/Simulator/preview.png':'pages/images/'+f)).toString('base64'))
 }))
 return read('history-template.html').replace('/*DATA*/',()=>JSON.stringify({stages,posts}).replaceAll('<','\\u003c'))
}
