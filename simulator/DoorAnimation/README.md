# HomeGuard 开门告警动效预览

[打开 240×320 GIF](HomeGuard_Door_Animation.gif)

动画从门关闭、已布防开始。门角达到 15° 后显示破门告警，打开时不能消警。门回到关闭位置后，红色告警保持，Clear 按钮可用。循环结束时模拟点击 Clear，回到已布防画面。门角和 42.6 cm 距离为演示数据。

玄关背景由内置 imagegen 根据概念稿生成。提示词要求保留暖色壁灯、木地板和斜视玄关，门框保持固定，开口留空用于叠加门扇。门扇、灯光和状态文字由 [build_preview.py](build_preview.py) 分别绘制，底图为 [entryway-background.png](entryway-background.png)。后续可直接用这些图层重新采样门角、裁剪变化区并生成板端资源。

在 Windows 上装有 Pillow 的 Python 环境中运行 `python build_preview.py` 可重新生成 GIF。

## 完整联动 GIF

[打开完整联动动效](HomeGuard_System_Animation.gif)。画布为 240×320，循环 16.8 秒。演示距离从 68 cm 变到 18 cm 再恢复、RFID 有效卡 4 秒倒计时、授权开门、Wi‑Fi 离线后的未授权开门，以及关门后手动消警。蜂鸣器用 Off、BEEP、Pause 表示输出状态。每次 BEEP 120 ms，两声之间停 1000 ms。告警横幅在停响阶段仍保留。

`python -B build_system_preview.py` 复用原有玄关底图、门扇投影和告警光效，新增 Wi‑Fi、RFID、距离刻度和蜂鸣器图层。动效用演示数据，后续可以按同一绘制逻辑导出局部资源。

## 像素风布局

[打开像素风联动 GIF](HomeGuard_Pixel_Animation.gif)。画布仍为 240×320，循环 16.8 秒，沿用完整联动版的演示数据和蜂鸣器节奏。顶部只放安防状态和 Wi‑Fi。玄关下沿的左侧显示 RFID 或可执行的 Clear，右侧显示蜂鸣器。超声波距离与刻度集中在底部。

玄关像素图由 [build_pixel_preview.py](build_pixel_preview.py) 分层绘制。Windows 上运行 `python -B build_pixel_preview.py` 可生成 GIF。原 GIF 可在上文打开。

## 像素风简洁版

[打开简洁联动 GIF](HomeGuard_Pixel_Minimal.gif)。顶部保留主要安防状态，Wi-Fi 用带斜杠图标表示离线。刷卡反馈显示在读卡器旁，平时不占一行。喇叭用静音、声波和停顿标识区分关、响和暂停。距离只留数值、刻度和 30 cm 区间。

运行 `python -B build_pixel_minimal_preview.py` 可重建这一版。旧像素风 GIF 保留用于对照。

## 暖光玄关简洁版

[打开暖光玄关联动 GIF](HomeGuard_Warm_Minimal.gif)。沿用简洁版的状态栏、图标、倒计时、距离刻度和消警按钮，玄关复用完整联动版的暖光底图、门扇和局部告警光效。画布为 240×320，循环 16.8 秒。

运行 `python -B build_warm_minimal_preview.py` 可重新生成。
