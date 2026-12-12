(function () {
  "use strict";

  var MAX_EVENTS = 80;
  var DIST_HISTORY_LEN = 180;
  var SCOPE_HISTORY_LEN = 240;

  var MCU_EVENT_TEXT = {
    boot: "MCU 启动复位，测量快照已重置",
    board_ready: "STM32F429 板级初始化完成 (SysTick / 外设就绪)",
    tick_failed: "警告：SysTick 1ms 节拍初始化失败",
    lcd_ready: "板载 LCD 显示驱动初始化完成",
    touch_ready: "STMPE811 电阻触摸初始化就绪",
    touch_failed: "警告：STMPE811 触摸初始化失败",
    imu_found: "探测到 MPU6050 (0x68)，开始零偏校准",
    imu_zero_requested: "板上触屏触发 IMU Zero 归零请求",
    imu_unavailable: "MPU6050 掉线或 I2C 无应答，进入降频重试",
    imu_read_failed: "MPU6050 运行中 I2C 读取失败",
    clock_failed: "STM32 系统时钟未就绪，屏幕和 SDRAM 未启动"
  };

  function pad2(n) {
    return n < 10 ? "0" + n : String(n);
  }

  function pad3(n) {
    if (n < 10) return "00" + n;
    if (n < 100) return "0" + n;
    return String(n);
  }

  function formatTimestamp(d) {
    return (
      pad2(d.getHours()) +
      ":" +
      pad2(d.getMinutes()) +
      ":" +
      pad2(d.getSeconds()) +
      "." +
      pad3(d.getMilliseconds())
    );
  }

  function formatIsoTime(iso) {
    var d = iso ? new Date(iso) : new Date();
    if (isNaN(d.getTime())) d = new Date();
    return formatTimestamp(d);
  }

  function pushRing(arr, value, maxLen) {
    arr.push(value);
    if (arr.length > maxLen) {
      arr.shift();
    }
  }

  var state = {
    mode: "sandbox", /* sandbox | backend_sse | web_serial */
    connected: false,
    connectionLabel: "沙盒仿真",
    lastHeartbeatAt: performance.now(),
    radarMaxCm: 100,
    showGuides: true,
    scopeTab: "turn",
    eventFilter: "all",

    /* 实时链路与协议诊断信息 */
    live: {
      source: null,
      port: null,
      connected: false,
      error: null,
      device: {
        ready: null,
        lcdReady: null,
        touchReady: null,
        imuStatus: "unknown"
      },
      imuBias: null,
      touchCalibration: null,
      lastFrame: null,
      diagnostics: {
        frames: 0,
        unknownFrames: 0,
        badFrames: 0,
        discardedBytes: 0,
        frameRateHz: 0
      },
      _lastRangeKey: null,
      _lastImuKey: null,
      _seenEventKeys: new Set()
    },

    /* 传感器原始/工程态快照 */
    distanceMm: 860,
    rangeStatus: "valid", /* valid | no_echo | out_of_range | pending */
    pirDetected: false,

    rfidState: "idle", /* idle | valid | invalid | reserved */
    rfidUid: "-- -- -- --",
    rfidOwner: "未感应卡片",
    disarmRemainMs: 0,
    disarmDurationMs: 5000,
    rfidPulseAt: -99999,

    imu: {
      ready: true,
      unavailable: false,
      stationary: true,
      calPercent: 100,
      rollDeg: 0,
      pitchDeg: 0,
      turnDeg: 0,
      ax: 0,
      ay: 0,
      az: 16384,
      gx: 0,
      gy: 0,
      gz: 0
    },

    thresholds: {
      intrusionCm: 30,
      doorOpenDeg: 15
    },

    /* 内部锁存标志 */
    _forcedLatched: false,
    _legalDoorLatch: false,
    _prevCloseFiltered: false,
    _prevAlarmMode: "none",
    _prevDoorState: "closed",
    _distSampleAccMs: 0,
    _scopeSampleAccMs: 0,
    _calProgressAccMs: 0,

    /* 派生安防状态 */
    derived: {
      distClose: false,
      filteredObject: false,
      doorOpen: false,
      doorState: "closed", /* closed | legal_open | forced_open | open_preview */
      alarmMode: "none",   /* none | intrusion | forced_entry */
      themeState: "standby", /* standby | filtered | disarmed | alarm */
      ledGreen: true,
      ledRed: false,
      buzzerOn: false,
      headline: "安全布防中",
      subline: "全传感器在线监测 · 门禁闭锁正常"
    },

    history: {
      distanceCm: [],
      turnDeg: [],
      ax: [],
      ay: [],
      az: [],
      gx: [],
      gy: [],
      gz: []
    },

    events: [],
    eventSeq: 0
  };

  function seedHistory() {
    state.history.distanceCm = [];
    state.history.turnDeg = [];
    state.history.ax = [];
    state.history.ay = [];
    state.history.az = [];
    state.history.gx = [];
    state.history.gy = [];
    state.history.gz = [];
    var i;
    for (i = 0; i < 90; i++) {
      state.history.distanceCm.push(86 + Math.sin(i * 0.15) * 1.2);
    }
    for (i = 0; i < 120; i++) {
      state.history.turnDeg.push(0);
      state.history.ax.push(0);
      state.history.ay.push(0);
      state.history.az.push(1.0);
      state.history.gx.push(0);
      state.history.gy.push(0);
      state.history.gz.push(0);
    }
  }

  function clearHistoryForLive() {
    state.history.distanceCm = [];
    state.history.turnDeg = [];
    state.history.ax = [];
    state.history.ay = [];
    state.history.az = [];
    state.history.gx = [];
    state.history.gy = [];
    state.history.gz = [];
  }

  seedHistory();

  function logEvent(level, category, text, customTime) {
    state.eventSeq += 1;
    state.events.unshift({
      id: state.eventSeq,
      time: customTime || formatTimestamp(new Date()),
      level: level,
      category: category,
      text: text
    });
    if (state.events.length > MAX_EVENTS) {
      state.events.length = MAX_EVENTS;
    }
  }

  function evaluateLivePreview() {
    var d = state.derived;
    var live = state.live;
    var distCm = state.distanceMm / 10;
    var distValid = state.rangeStatus === "valid";
    var distClose = distValid && distCm <= state.thresholds.intrusionCm;
    var absTurn = Math.abs(state.imu.turnDeg);
    var doorOpen = state.imu.ready && absTurn >= state.thresholds.doorOpenDeg;

    d.distClose = distClose;
    d.filteredObject = false;
    d.doorOpen = doorOpen;
    d.doorState = doorOpen ? "open_preview" : "closed";
    d.alarmMode = "none";
    d.ledGreen = live.device.ready === true;
    d.ledRed = false;
    d.buzzerOn = false;

    if (live.security && Date.now() - Date.parse(live.security.receivedAt) >= 1500) {
      live.security = null;
      state.rfidState = "reserved";
      state.rfidOwner = "读卡状态过期";
      if (live.device.imuStatus === "needs_reference") live.device.imuStatus = "unknown";
    }
    state.disarmRemainMs = live.security ? live.security.authorizationSeconds * 1000 : 0;
    if (!live.connected) {
      d.themeState = live.error ? "alarm" : "standby";
      d.headline = live.error ? "链路断开 / 等待重连" : "正在连接遥测源";
      d.subline = live.error || "等待后端或串口数据流就绪";
      return;
    }

    if (live.device.ready === false) {
      d.themeState = "alarm";
      d.headline = "STM32 初始化失败";
      d.subline = "查看设备事件或串口日志";
      return;
    }

    var sec = live.security;
    if (sec) {
      d.doorOpen = sec.doorState === "authorized" || sec.doorState === "forced";
      d.doorState = ({ authorized: "legal_open", forced: "forced_open" })[sec.doorState] || sec.doorState;
      d.alarmMode = sec.doorAlarm ? "forced_entry" : sec.nearAlarm ? "intrusion" : "none";
      // 轮询可能跳过短响，告警间歇仍处于工作模式。
      d.buzzerOn = sec.doorAlarm || sec.buzzerActive;
      d.ledRed = sec.nearAlarm || sec.doorAlarm;
      d.ledGreen = live.device.ready === true;
      d.themeState = d.ledRed ? "alarm" : sec.authorizationSeconds ? "disarmed" : "standby";
      d.headline = sec.doorAlarm ? "门禁告警" : sec.nearAlarm ? "近距告警" :
        sec.authorizationSeconds ? "授权剩余 " + sec.authorizationSeconds + " 秒" : "实时安防 · STM32";
      d.subline = live.device.imuStatus === "unavailable" ? "IMU 离线" : sec.needsReference ?
        "请关门后在开发板归零" : ({unknown:"门状态未知", closed:"门已关闭", authorized:"授权开门", forced:"未授权开门"})[sec.doorState];
      return;
    }
    if (distClose || doorOpen) {
      d.themeState = "filtered";
    } else if (live.device.imuStatus === "calibrating") {
      d.themeState = "disarmed";
    } else {
      d.themeState = "standby";
    }

    var srcText =
      live.source === "demo"
        ? "后端 Demo 流"
        : live.source === "serial"
          ? "串口 " + (live.port || "")
          : "浏览器 Web Serial";

    if (live.device.imuStatus === "unavailable") {
      d.headline = "实时遥测 · IMU 掉线";
      d.subline = srcText + " · MPU6050 无应答 (0x68)";
    } else if (live.device.imuStatus === "calibrating") {
      d.headline = "实时遥测 · IMU 校准中";
      d.subline = srcText + " · 零偏校准进度 " + state.imu.calPercent + "%";
    } else if (distClose || doorOpen) {
      d.headline = "实时遥测 · 本地阈值预览越限";
      d.subline =
        srcText +
        " · " +
        (distClose ? "测距 " + distCm.toFixed(1) + "cm " : "") +
        (doorOpen ? "转角 " + state.imu.turnDeg.toFixed(1) + "°" : "") +
        "（仅预览，固件联动待接入）";
    } else {
      d.headline = "实时遥测在线 (" + srcText + ")";
      if (state.rangeStatus === "pending") {
        d.subline = "端口已就绪 · 等待 MCU 首帧测距与姿态包";
      } else if (state.rangeStatus === "valid") {
        d.subline = "HC-SR04 " + distCm.toFixed(1) + " cm · MPU6050 只读遥测正常";
      } else {
        d.subline = "HC-SR04 " + state.rangeStatus + " · MPU6050 只读遥测正常";
      }
    }
  }

  function evaluateSecurity() {
    if (state.mode !== "sandbox") {
      evaluateLivePreview();
      return;
    }

    var d = state.derived;
    var distCm = state.distanceMm / 10;
    var distClose = state.rangeStatus === "valid" && distCm <= state.thresholds.intrusionCm;
    var absTurn = Math.abs(state.imu.turnDeg);
    var doorOpen = absTurn >= state.thresholds.doorOpenDeg;
    var disarmed = state.disarmRemainMs > 0;

    d.distClose = distClose;
    d.doorOpen = doorOpen;

    if (!doorOpen) {
      if (absTurn < state.thresholds.doorOpenDeg * 0.45) {
        state._legalDoorLatch = false;
      }
      if (!state._forcedLatched) {
        d.doorState = "closed";
      }
    } else {
      if (disarmed || state._legalDoorLatch) {
        state._legalDoorLatch = true;
        if (!state._forcedLatched) {
          d.doorState = "legal_open";
        }
      } else {
        state._forcedLatched = true;
        d.doorState = "forced_open";
      }
    }

    if (state._forcedLatched) {
      d.doorState = "forced_open";
      d.alarmMode = "forced_entry";
      d.filteredObject = false;
      d.themeState = "alarm";
      d.ledRed = true;
      d.ledGreen = true;
      d.buzzerOn = true;
      d.headline = "紧急：非法破门告警！";
      d.subline = "未刷卡门体转角越限 (" + state.imu.turnDeg.toFixed(1) + "°) · 声光持续报警";
    } else if (disarmed) {
      d.alarmMode = "none";
      d.filteredObject = false;
      d.themeState = "disarmed";
      d.ledRed = false;
      d.ledGreen = true;
      d.buzzerOn = false;
      d.headline = d.doorState === "legal_open" ? "合法刷卡 · 正常开门" : "合法刷卡 · 临时撤防中";
      d.subline = "告警屏蔽倒计时 " + (state.disarmRemainMs / 1000).toFixed(1) + " s · 家人通行允许";
    } else if (distClose && state.pirDetected) {
      d.alarmMode = "intrusion";
      d.filteredObject = false;
      d.themeState = "alarm";
      d.ledRed = true;
      d.ledGreen = true;
      d.buzzerOn = false;
      d.headline = "警告：近距离人员入侵";
      d.subline = "测距 " + distCm.toFixed(1) + " cm 且 HC-SR501 检测到人体活动";
    } else if (distClose && !state.pirDetected) {
      d.alarmMode = "none";
      d.filteredObject = true;
      d.themeState = "filtered";
      d.ledRed = false;
      d.ledGreen = true;
      d.buzzerOn = false;
      d.headline = "异物靠近 · 误报已拦截";
      d.subline = "测距 " + distCm.toFixed(1) + " cm 但无红外人体热源信号";
    } else if (d.doorState === "legal_open") {
      d.alarmMode = "none";
      d.filteredObject = false;
      d.themeState = "disarmed";
      d.ledRed = false;
      d.ledGreen = true;
      d.buzzerOn = false;
      d.headline = "合法开门通行中";
      d.subline = "门扇已打开 " + state.imu.turnDeg.toFixed(1) + "° · 等待门体回位闭锁";
    } else {
      d.alarmMode = "none";
      d.filteredObject = false;
      d.themeState = "standby";
      d.ledRed = false;
      d.ledGreen = true;
      d.buzzerOn = false;
      d.headline = "安全布防中";
      if (!state.imu.ready) {
        d.subline = "MPU6050 正在上电零偏校准 (" + state.imu.calPercent + "%)";
      } else if (state.rangeStatus === "no_echo") {
        d.subline = "超声波无回波 · 门禁持续警戒中";
      } else if (state.rangeStatus === "out_of_range") {
        d.subline = "超声波超出有效量程 · 门禁警戒中";
      } else {
        d.subline = "全传感器在线监测 · 当前门前 " + distCm.toFixed(1) + " cm";
      }
    }

    if (d.alarmMode !== state._prevAlarmMode) {
      if (d.alarmMode === "forced_entry") {
        logEvent("alarm", "alarm", "检测到未授权破门！门体转角 " + state.imu.turnDeg.toFixed(1) + "°，触发红灯 + 蜂鸣器告警");
        if (window.SoundFX) window.SoundFX.playForcedEntry();
      } else if (d.alarmMode === "intrusion") {
        logEvent("alarm", "alarm", "门前 " + distCm.toFixed(1) + " cm 检测到人体靠近（超声波 + PIR 双因子触发红灯）");
        if (window.SoundFX) window.SoundFX.playIntrusion();
      } else if (state._prevAlarmMode !== "none" && !disarmed) {
        logEvent("ok", "alarm", "告警条件解除，系统恢复待机警戒");
      }
      state._prevAlarmMode = d.alarmMode;
    }

    if (d.filteredObject && !state._prevCloseFiltered) {
      logEvent("warn", "alarm", "门前 " + distCm.toFixed(1) + " cm 出现近距障碍物，无人体红外信号（判定为快递箱/异物，已过滤）");
    }
    state._prevCloseFiltered = d.filteredObject;

    if (d.doorState !== state._prevDoorState) {
      if (d.doorState === "legal_open") {
        logEvent("ok", "rfid", "授权窗口内检测到开门动作 (" + state.imu.turnDeg.toFixed(1) + "°)，判定为合法开门");
      } else if (d.doorState === "closed" && state._prevDoorState === "legal_open") {
        logEvent("info", "rfid", "门体已关闭归位，恢复自动布防监控");
      }
      state._prevDoorState = d.doorState;
    }
  }

  function setMode(nextMode) {
    if (state.mode === nextMode) return;
    state.mode = nextMode;
    state.live.security = null;
    state.live.cardKey = null;
    state._forcedLatched = false;
    state._legalDoorLatch = false;
    state._prevAlarmMode = "none";
    state._prevCloseFiltered = false;
    state._prevDoorState = "closed";

    if (nextMode === "sandbox") {
      state.connected = false;
      state.connectionLabel = "沙盒仿真";
      state.live.connected = false;
      state.live.source = null;
      state.live.port = null;
      state.live.error = null;
      state.rfidState = "idle";
      state.rfidUid = "-- -- -- --";
      state.rfidOwner = "未感应卡片";
      state.imu.unavailable = false;
      seedHistory();
    } else {
      clearHistoryForLive();
      state.connected = false;
      state.live.connected = false;
      state.live.source = null;
      state.live.port = null;
      state.live.error = null;
      state.live._lastRangeKey = null;
      state.live._lastImuKey = null;
      state.live._seenEventKeys.clear();
      state.pirDetected = false;
      state.disarmRemainMs = 0;
      state.rfidState = "reserved";
      state.rfidUid = "待接入";
      state.rfidOwner = "等待后续读卡协议";
      state.rangeStatus = "pending";
      state.distanceMm = 0;
      state.imu.ready = false;
      state.imu.unavailable = false;
      state.imu.calPercent = 0;
      state.imu.rollDeg = 0;
      state.imu.pitchDeg = 0;
      state.imu.turnDeg = 0;
      state.connectionLabel = nextMode === "backend_sse" ? "后端 SSE" : "串口直连";
    }
    evaluateSecurity();
  }

  function applyTelemetrySnapshot(snapshot, frameRateHz) {
    if (!snapshot || typeof snapshot !== "object") return;
    var live = state.live;
    var conn = snapshot.connection || {};

    live.source = conn.source || null;
    live.port = conn.port || null;
    live.connected = Boolean(conn.connected);
    live.error = conn.error || null;
    state.connected = live.connected;

    if (conn.source === "demo") {
      state.connectionLabel = live.connected ? "后端 DEMO" : "后端离线";
    } else if (conn.source === "serial") {
      state.connectionLabel = live.connected ? "后端 " + (conn.port || "COM") : "串口断开";
    } else if (conn.source === "web_serial") {
      state.connectionLabel = live.connected ? "WebSerial 115200" : "串口已关闭";
    }

    live.device = Object.assign({ ready: null, lcdReady: null, touchReady: null, imuStatus: "unknown" },
      live.connected ? snapshot.device : null);
    live.imuBias = live.connected && snapshot.imuBias ? snapshot.imuBias.biasMdps : null;
    live.security = live.connected ? snapshot.security || null : null;
    var card = live.connected ? snapshot.lastCard : null;
    var verdict = card && (!card.allowed ? "denied" : card.result || "unknown");
    var detail = ({denied: "卡片不在名单", granted: "本次已授权", no_reference: "门状态未知，未授权",
      not_closed: "门未关，未授权", alarm: "告警未解除，未授权"})[verdict] || "卡片在名单，授权结果未知";
    state.rfidState = !live.security?.rfidOnline ? "reserved" : !card ? "idle" :
      verdict === "granted" ? "valid" : verdict === "denied" ? "invalid" : "unconfirmed";
    state.rfidUid = card ? (card.source === "hce" ? "手机 NFC" : "实体卡") : "--";
    state.rfidOwner = !live.security ? "暂无读卡状态" : !live.security.rfidOnline ? "读卡器离线" :
      !card ? "等待读卡" : detail;
    var cardKey = card && card.sequence + "/" + card.uptimeMs;
    if (cardKey && cardKey !== live.cardKey) {
      state.rfidPulseAt = performance.now();
      logEvent(verdict === "granted" ? "ok" : verdict === "unknown" ? "info" : "alarm", "rfid", state.rfidUid + " · " + detail);
    }
    live.cardKey = cardKey;
    live.touchCalibration = live.connected ? snapshot.touchCalibration || null : null;
    live.lastFrame = live.connected ? snapshot.lastFrame || null : null;

    if (snapshot.diagnostics) {
      live.diagnostics = {
        frames: snapshot.diagnostics.frames || 0,
        unknownFrames: snapshot.diagnostics.unknownFrames || 0,
        badFrames: snapshot.diagnostics.badFrames || 0,
        discardedBytes: snapshot.diagnostics.discardedBytes || 0,
        frameRateHz: typeof frameRateHz === "number" ? frameRateHz : live.diagnostics.frameRateHz
      };
    }

    if (live.lastFrame) {
      state.lastHeartbeatAt = performance.now();
    }

    /* 1. 映射超声波测距 */
    if (live.connected && snapshot.range) {
      var r = snapshot.range;
      state.rangeStatus = r.status;
      state.distanceMm = r.status === "valid" && typeof r.distanceMm === "number" ? r.distanceMm : 0;

      var rKey = r.sequence + ":" + r.uptimeMs + ":" + r.receivedAt;
      if (rKey !== live._lastRangeKey) {
        live._lastRangeKey = rKey;
        pushRing(
          state.history.distanceCm,
          r.status === "valid" && typeof r.distanceMm === "number" ? r.distanceMm / 10 : null,
          DIST_HISTORY_LEN
        );
      }
    } else {
      state.rangeStatus = "pending";
      state.distanceMm = 0;
    }

    /* 2. 映射 MPU6050 姿态 */
    if (live.connected && snapshot.imu && live.device.imuStatus !== "unavailable") {
      var im = snapshot.imu;
      state.imu.unavailable = false;
      state.imu.ready = Boolean(im.calibrated);
      state.imu.stationary = im.stationary;
      state.imu.calPercent = typeof im.calibrationPercent === "number" ? im.calibrationPercent : 0;
      if (im.accelRaw) {
        state.imu.ax = im.accelRaw.x;
        state.imu.ay = im.accelRaw.y;
        state.imu.az = im.accelRaw.z;
      }
      if (im.gyroRaw) {
        state.imu.gx = im.gyroRaw.x;
        state.imu.gy = im.gyroRaw.y;
        state.imu.gz = im.gyroRaw.z;
      }
      if (im.anglesDeg) {
        state.imu.rollDeg = im.anglesDeg.roll;
        state.imu.pitchDeg = im.anglesDeg.pitch;
        state.imu.turnDeg = im.anglesDeg.turn;
      } else {
        state.imu.rollDeg = 0;
        state.imu.pitchDeg = 0;
        state.imu.turnDeg = 0;
      }

      var imKey = im.sequence + ":" + im.uptimeMs + ":" + im.receivedAt;
      if (imKey !== live._lastImuKey) {
        live._lastImuKey = imKey;
        pushRing(state.history.turnDeg, state.imu.turnDeg, SCOPE_HISTORY_LEN);
        pushRing(state.history.ax, state.imu.ax / 16384, SCOPE_HISTORY_LEN);
        pushRing(state.history.ay, state.imu.ay / 16384, SCOPE_HISTORY_LEN);
        pushRing(state.history.az, state.imu.az / 16384, SCOPE_HISTORY_LEN);
        pushRing(state.history.gx, state.imu.gx / 131, SCOPE_HISTORY_LEN);
        pushRing(state.history.gy, state.imu.gy / 131, SCOPE_HISTORY_LEN);
        pushRing(state.history.gz, state.imu.gz / 131, SCOPE_HISTORY_LEN);
      }
    } else {
      Object.assign(state.imu, {
        unavailable: live.device.imuStatus === "unavailable", ready: false, stationary: null,
        calPercent: 0, rollDeg: 0, pitchDeg: 0, turnDeg: 0, ax: 0, ay: 0, az: 0, gx: 0, gy: 0, gz: 0
      });
    }

    /* 3. 映射 MCU 设备事件（按 sequence + uptimeMs + code 去重） */
    if (Array.isArray(snapshot.events)) {
      for (var i = 0; i < snapshot.events.length; i++) {
        var ev = snapshot.events[i];
        var evKey = ev.sequence + ":" + ev.uptimeMs + ":" + ev.code + ":" + ev.receivedAt;
        if (!live._seenEventKeys.has(evKey)) {
          live._seenEventKeys.add(evKey);
          if (live._seenEventKeys.size > MAX_EVENTS + 32) {
            live._seenEventKeys.delete(live._seenEventKeys.values().next().value);
          }
          var lvl =
            ev.name === "clock_failed" ||
            ev.name === "tick_failed" ||
            ev.name === "touch_failed" ||
            ev.name === "imu_unavailable" ||
            ev.name === "imu_read_failed"
              ? "alarm"
              : ev.name === "board_ready" || ev.name === "touch_ready" || ev.name === "lcd_ready"
                ? "ok"
                : "info";
          var msg = MCU_EVENT_TEXT[ev.name] || "MCU 事件 #" + ev.code + " (" + ev.name + ")";
          logEvent(lvl, "system", "[#" + ev.sequence + "] " + msg, formatIsoTime(ev.receivedAt));
        }
      }
    }

    evaluateSecurity();
  }

  function pushTelemetry(partial) {
    if (!partial || typeof partial !== "object") return;
    state.lastHeartbeatAt = performance.now();

    if (typeof partial.distanceMm === "number") state.distanceMm = Math.max(0, partial.distanceMm);
    if (typeof partial.rangeStatus === "string") state.rangeStatus = partial.rangeStatus;
    if (typeof partial.pirDetected === "boolean") state.pirDetected = partial.pirDetected;
    if (typeof partial.disarmRemainMs === "number") state.disarmRemainMs = Math.max(0, partial.disarmRemainMs);

    if (partial.imu && typeof partial.imu === "object") {
      var k;
      for (k in partial.imu) {
        if (Object.prototype.hasOwnProperty.call(partial.imu, k)) {
          state.imu[k] = partial.imu[k];
        }
      }
    }

    evaluateSecurity();
  }

  function triggerRfid(valid, uid, owner) {
    var now = performance.now();
    state.rfidPulseAt = now;
    state.lastHeartbeatAt = now;

    if (valid) {
      state.rfidState = "valid";
      state.rfidUid = uid || "A3 4F 19 8C";
      state.rfidOwner = owner || "家人门禁卡 #01";
      state.disarmRemainMs = state.disarmDurationMs;
      state._forcedLatched = false;
      logEvent(
        "ok",
        "rfid",
        "识别合法射频卡 [" + state.rfidUid + "] (" + state.rfidOwner + ")，立即消警并开启 " +
          (state.disarmDurationMs / 1000).toFixed(0) + "s 通行窗口"
      );
      if (window.SoundFX) window.SoundFX.playRfidValid();
    } else {
      state.rfidState = "invalid";
      state.rfidUid = uid || "FF 12 09 7E";
      state.rfidOwner = owner || "未授权陌生卡";
      logEvent("alarm", "rfid", "拦截非法射频卡 [" + state.rfidUid + "]，拒绝放行");
      if (window.SoundFX) window.SoundFX.playRfidInvalid();
    }

    evaluateSecurity();
  }

  function resetAlarm() {
    state._forcedLatched = false;
    state._legalDoorLatch = false;
    state.disarmRemainMs = 0;
    state.rfidState = "idle";
    state.rfidUid = "-- -- -- --";
    state.rfidOwner = "未感应卡片";
    state.pirDetected = false;
    state.rangeStatus = "valid";
    if (state.distanceMm / 10 <= state.thresholds.intrusionCm) {
      state.distanceMm = 860;
    }
    state.imu.turnDeg = 0;
    state.imu.rollDeg = 0;
    state.imu.pitchDeg = 0;
    logEvent("info", "system", "系统已复位归零，重新进入全防区布防待机");
    evaluateSecurity();
  }

  function startImuZero() {
    if (state.mode !== "sandbox") {
      logEvent("info", "system", "当前为只读遥测模式，请在 STM32 触摸屏点击 [IMU Zero] 执行归零");
      return;
    }
    state.imu.ready = false;
    state.imu.stationary = true;
    state.imu.calPercent = 0;
    state._calProgressAccMs = 0;
    state.imu.rollDeg = 0;
    state.imu.pitchDeg = 0;
    state.imu.turnDeg = 0;
    state._legalDoorLatch = false;
    state._forcedLatched = false;
    logEvent("info", "system", "触发 MPU6050 零偏重校准，请保持门体/板卡静止");
    evaluateSecurity();
  }

  function setThreshold(key, value) {
    if (key === "intrusionCm") {
      state.thresholds.intrusionCm = Number(value);
    } else if (key === "doorOpenDeg") {
      state.thresholds.doorOpenDeg = Number(value);
    }
    evaluateSecurity();
  }

  function clearEvents() {
    state.events = [];
    state.live._seenEventKeys.clear();
  }

  function step(dtMs) {
    if (state.mode !== "sandbox") {
      evaluateSecurity();
      return;
    }

    if (state.disarmRemainMs > 0) {
      state.disarmRemainMs = Math.max(0, state.disarmRemainMs - dtMs);
      if (state.disarmRemainMs === 0 && state.rfidState === "valid") {
        logEvent("info", "rfid", "刷卡临时屏蔽窗口结束，重新恢复入侵与破门监测");
      }
    }

    if (!state.imu.ready) {
      state._calProgressAccMs += dtMs;
      var pct = Math.min(100, Math.round((state._calProgressAccMs / 1600) * 100));
      state.imu.calPercent = pct;
      if (pct >= 100) {
        state.imu.ready = true;
        logEvent("ok", "system", "MPU6050 零偏校准完成，基准姿态已锁定");
      }
    }

    evaluateSecurity();

    state._distSampleAccMs += dtMs;
    if (state._distSampleAccMs >= 80) {
      state._distSampleAccMs = 0;
      var distSample = state.rangeStatus === "valid" ? state.distanceMm / 10 : null;
      pushRing(state.history.distanceCm, distSample, DIST_HISTORY_LEN);
    }

    state._scopeSampleAccMs += dtMs;
    if (state._scopeSampleAccMs >= 16) {
      state._scopeSampleAccMs = 0;
      pushRing(state.history.turnDeg, state.imu.turnDeg, SCOPE_HISTORY_LEN);
      pushRing(state.history.ax, state.imu.ax / 16384, SCOPE_HISTORY_LEN);
      pushRing(state.history.ay, state.imu.ay / 16384, SCOPE_HISTORY_LEN);
      pushRing(state.history.az, state.imu.az / 16384, SCOPE_HISTORY_LEN);
      pushRing(state.history.gx, state.imu.gx / 131, SCOPE_HISTORY_LEN);
      pushRing(state.history.gy, state.imu.gy / 131, SCOPE_HISTORY_LEN);
      pushRing(state.history.gz, state.imu.gz / 131, SCOPE_HISTORY_LEN);
    }
  }

  logEvent("ok", "system", "HomeGuard F429 工作台就绪（支持后端 SSE / Web Serial 直连 / 沙盒演练）");
  evaluateSecurity();

  window.HomeGuardStore = {
    state: state,
    setMode: setMode,
    applyTelemetrySnapshot: applyTelemetrySnapshot,
    pushTelemetry: pushTelemetry,
    triggerRfid: triggerRfid,
    resetAlarm: resetAlarm,
    startImuZero: startImuZero,
    setThreshold: setThreshold,
    logEvent: logEvent,
    clearEvents: clearEvents,
    step: step
  };
})();
