# HomeGuard RC522 ↔ Android NFC HCE 对接交接文档

本文档定义 **STM32F429（MFRC522 SPI4）** 与 **HomeGuard Android App（`HomeGuardHceService`）** 之间的近场门禁卡通信契约，确保 STM32 固件一次到位同时兼容 **实体 MIFARE 白卡** 与 **Android 免 Root 虚拟门禁卡**。

---

## 1. 为什么不能只读手机 UID

未 Root 的 Android 手机在 ISO 14443-3 阶段返回的是**随机 UID**（通常以 `0x08` 开头，每次贴卡都会变化）。  
因此 HomeGuard 手机端使用标准 **Android HCE（ISO/IEC 14443-4 / ISO-DEP）**，在一次 `SELECT AID` 往返里直接返回固定的 4 字节虚拟卡号 `VirtualUID`。

---

## 2. 应用层 APDU 协议（单次往返最简设计）

* **自定义 AID（7 字节）**：
  ```text
  F0 48 47 44 4F 4F 52
  ```
  （`F0` 为 ISO 7816-4 私有前缀，后 6 字节为 ASCII `"HGDOOR"`）

### 2.1 读卡器发送（`SELECT AID`）

标准 13 字节（带 `Le = 0x00`），手机端也兼容省略 `Le` 的 12 字节形式：

```text
00 A4 04 00 07 F0 48 47 44 4F 4F 52 00
```

> 备选二次读取指令（可选）：若读卡器先 `SELECT` 后再单独读卡，也可发送 `80 CA 00 00 00`，手机会返回相同载荷。建议优先使用单次 `SELECT AID` 一步取回，速度最快、最不易超时。

### 2.2 手机端返回（8 字节）

```text
[0] Version    = 0x01
[1] CardType   = 0x01 业主主卡 / 0x02 备用卡 / 0x03 访客卡 / 0x00 未注册测试卡（仅日志提示，鉴权仍以 UID 白名单为准）
[2..5] UID     = 4 字节固定虚拟卡号（大端顺序，例如 A1 B2 C3 01）
[6..7] SW1 SW2 = 90 00（成功）
```

**成功返回示例（业主主卡）**：

```text
01 01 A1 B2 C3 01 90 00
```

**App 内置 3 张默认演示卡（建议 STM32 白名单直接预置前两张）**：

| 卡片名称 | 虚拟 UID（4B） | 建议权限 |
| --- | --- | --- |
| 业主主卡 | `A1 B2 C3 01` | 合法（触发 `Security_GrantDoorAuthorization`） |
| 备用门卡 | `A1 B2 C3 02` | 合法（触发 `Security_GrantDoorAuthorization`） |
| 访客测试卡 | `DE AD BE 01` | 非法（拒绝授权，可用于演示非法刷卡） |

---

## 3. STM32 MFRC522 双兼容读卡流程

现有 SPI4 底层已封装在 `stm32/Projects/HomeGuard_F429/BSP/rfid_spi.c`。新增 MFRC522 协议驱动时，按以下 4 步即可同时兼容实体卡和手机 App：

1. **ISO 14443-3 选卡**：完成 `REQA (0x26)` → `Anticollision CL1 (0x93 0x20)` → `Select CL1 (0x93 0x70)`，得到 4 字节物理 `UID` 和 1 字节 `SAK`。
2. **判断是否为手机 HCE / ISO-DEP 卡片**：检查 `SAK & 0x20`：
   * **`(SAK & 0x20) == 0`（实体 MIFARE 白卡 / 钥匙扣）**：  
     直接使用物理 4 字节 `UID` 进入白名单比对。
   * **`(SAK & 0x20) != 0`（支持 ISO 14443-4，如 Android 手机 HCE）**：  
     继续执行第 3、4 步。
3. **激活 ISO-DEP（`RATS`）**：
   * 发送 2 字节 `E0 50`（FSD=64 字节，CID=0）+ MFRC522 硬件 `CRC_A`（`0xBC 0xA5`）。
   * 收到有效的 `ATS` 响应（首字节为长度 `TL`）即激活成功。
4. **用 ISO 14443-4 I-Block 发送 `SELECT AID`**：
   * 构造帧：`[PCB = 0x02] + [00 A4 04 00 07 F0 48 47 44 4F 4F 52 00]`（共 14 字节）+ 硬件 `CRC_A`。
   * 若需要发第二帧，将 `PCB` 在 `0x02` 与 `0x03` 之间翻转（Block Number toggle）。
   * 若手机因处理耗时返回 `S-Block WTX`（首字节 `0xF2`，如 `F2 01`），按 ISO 14443-4 原样回发 `F2 <WTXM>` + `CRC_A` 并继续等待响应。
   * 收到 I-Block 响应：`[PCB]` + `[01 CardType UID0 UID1 UID2 UID3 90 00]`（总计 9 字节，不含 CRC）。
   * 校验 `resp[1] == 0x01` 且末尾两字节为 `0x90 0x00`，提取 `resp[3..6]` 作为 4 字节 `UID`。
5. **接入现有安防状态机**：
   * 命中白名单后调用 `stm32/Projects/HomeGuard_F429/App/security.h` 中的 `Security_GrantDoorAuthorization(now)`（已有 4 秒合法开门窗口）。
   * 建议刷卡成功/失败后做 1–1.5 秒同卡防抖，避免手机停在天线前重复触发。

---

## 4. MFRC522 调优建议（手机耦合关键）

* **拉高接收增益**：初始化时将 `RFCfgReg (0x26)` 设为 `0x70`（48 dB 最大接收增益），明显改善手机 NFC 线圈的感应距离。
* **放宽通信超时**：手机 HCE 首次唤醒比实体卡慢（通常 15–60 ms），将 MFRC522 定时器超时设为 **60–100 ms**，不要用读白卡的 15 ms 短超时。
* **联调利器**：打开手机 App 的 **「联调」→「NFC APDU 原始字节监视器」**，手机贴近 RC522 时会实时显示收到的 `RX` 与发出的 `TX` 十六进制字节，可直接确认 `RATS` 和 `I-Block` 是否成功打通。
