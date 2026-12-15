(function () {
  "use strict";

  function $(id) {
    return document.getElementById(id);
  }

  var Store = window.HomeGuardStore;
  var Sim = window.Simulator;
  var Transport = window.HomeGuardTransport;

  var dom = {
    body: document.body,
    connDot: $("conn-dot"),
    connLabel: $("conn-label"),
    fpsBadge: $("fps-badge"),
    hbDot: $("hb-dot"),

    globalTitle: $("global-status-title"),
    globalSub: $("global-status-sub"),

    btnAutoDemo: $("btn-auto-demo"),
    btnSound: $("btn-sound"),
    btnFullscreen: $("btn-fullscreen"),
    btnDrawer: $("btn-drawer"),
    btnCloseDrawer: $("btn-close-drawer"),
    drawerBackdrop: $("drawer-backdrop"),
    controlDrawer: $("control-drawer"),

    rangeBadge: $("range-badge"),
    distValue: $("dist-value"),
    rangeThreshLabel: $("range-thresh-label"),
    distBarFill: $("dist-bar-fill"),
    distThresholdMark: $("dist-threshold-mark"),

    pirBadge: $("pir-badge"),
    gateRowDist: $("gate-row-dist"),
    gateValDist: $("gate-val-dist"),
    gateRowPir: $("gate-row-pir"),
    gateValPir: $("gate-val-pir"),
    fusionVerdict: $("fusion-verdict"),

    rfidCard: $("rfid-card"),
    rfidStamp: $("rfid-status-stamp"),
    rfidUid: $("rfid-uid"),
    rfidOwner: $("rfid-owner"),
    disarmTimeText: $("disarm-time-text"),
    disarmBarFill: $("disarm-bar-fill"),

    doorStateBadge: $("door-state-badge"),
    btnToggleGuides: $("btn-toggle-guides"),
    demoCaption: $("demo-caption"),
    scenarioDock: $("scenario-dock"),
    btnToggleDock: $("btn-toggle-dock"),

    eventList: $("event-list"),
    btnClearEvents: $("btn-clear-events"),

    imuMotionBadge: $("imu-motion-badge"),
    imuRoll: $("imu-roll"),
    imuPitch: $("imu-pitch"),
    imuTurn: $("imu-turn"),
    imuCalText: $("imu-cal-text"),
    imuCalFill: $("imu-cal-fill"),
    btnImuZero: $("btn-imu-zero"),

    hwLedRed: $("hw-led-red"),
    hwLedGreen: $("hw-led-green"),
    hwBuzzer: $("hw-buzzer"),
    sliderDistThresh: $("slider-dist-thresh"),
    valDistThresh: $("val-dist-thresh"),
    sliderDoorThresh: $("slider-door-thresh"),
    valDoorThresh: $("val-door-thresh"),

    btnModeSandbox: $("btn-mode-sandbox"),
    btnModeSse: $("btn-mode-sse"),
    btnModeSerial: $("btn-mode-serial"),
    sseConfigBox: $("sse-config-box"),
    serialConfigBox: $("serial-config-box"),
    inputBackendUrl: $("input-backend-url"),
    btnConnectSse: $("btn-connect-sse"),
    serialNote: $("serial-support-note"),
    btnConnectSerial: $("btn-connect-serial"),

    diagSource: $("diag-source"),
    diagRate: $("diag-rate"),
    diagFrames: $("diag-frames"),
    diagBad: $("diag-bad"),
    diagDevice: $("diag-device"),
    diagTouchCal: $("diag-touch-cal"),
    diagImuBias: $("diag-imu-bias"),

    manualModeTag: $("manual-mode-tag"),
    sbDist: $("sb-dist"),
    sbDistVal: $("sb-dist-val"),
    sbTurn: $("sb-turn"),
    sbTurnVal: $("sb-turn-val"),
    sbRoll: $("sb-roll"),
    sbRollVal: $("sb-roll-val"),
    sbPitch: $("sb-pitch"),
    sbPitchVal: $("sb-pitch-val"),
    sbPir: $("sb-pir"),
    sbRfidValid: $("sb-rfid-valid"),
    sbRfidInvalid: $("sb-rfid-invalid"),
    sbImuRecal: $("sb-imu-recal"),
    sbResetAlarm: $("sb-reset-alarm")
  };

  var radar = new window.Radar25DRenderer($("canvas-radar"));
  var imu3d = new window.Imu3DRenderer($("canvas-imu3d"));
  var charts = new window.ChartsRenderer($("chart-distance"), $("canvas-scope"), $("scope-legend"));

  var activeTransport = null;
  var transportRequest = 0;
  var sourceGeneration = 0;
  var rateTracker = new Transport.FrameRateTracker(2000);
  var lastEventRenderKey = "";

  function setDrawerOpen(open) {
    dom.controlDrawer.classList.toggle("open", open);
    dom.drawerBackdrop.classList.toggle("open", open);
    dom.controlDrawer.setAttribute("aria-hidden", open ? "false" : "true");
  }

  function disconnectActiveTransport() {
    sourceGeneration++;
    rateTracker.reset();
    if (!activeTransport) return Promise.resolve();
    var handle = activeTransport;
    activeTransport = null;
    return Promise.resolve(handle.disconnect()).catch(function () {});
  }

  function updateModeTabs(selectedTab) {
    dom.btnModeSandbox.classList.toggle("active", selectedTab === "sandbox");
    dom.btnModeSse.classList.toggle("active", selectedTab === "backend_sse");
    dom.btnModeSerial.classList.toggle("active", selectedTab === "web_serial");
    dom.sseConfigBox.classList.toggle("hidden", selectedTab !== "backend_sse");
    dom.serialConfigBox.classList.toggle("hidden", selectedTab !== "web_serial");
  }

  function switchToSandbox() {
    var request = ++transportRequest;
    disconnectActiveTransport().then(function () {
      if (request !== transportRequest) return;
      Store.setMode("sandbox");
      updateModeTabs("sandbox");
      dom.btnConnectSse.textContent = "连接后端遥测流";
      dom.btnConnectSerial.textContent = "选择串口连接 (115200 8N1)";
      updateScenarioButtons();
    });
  }

  function handleIncomingSnapshot(snapshot) {
    if (!snapshot.connection || !snapshot.connection.connected) rateTracker.reset();
    var hz = snapshot.connection && snapshot.connection.connected ? rateTracker.record(
      snapshot.diagnostics ? snapshot.diagnostics.frames : 0,
      performance.now()
    ) : 0;
    Store.applyTelemetrySnapshot(snapshot, hz);
  }

  function syncSandboxSlidersFromSim() {
    dom.sbDist.value = String(Sim.state.targetDistCm);
    dom.sbDistVal.textContent = Sim.state.targetDistCm.toFixed(1) + " cm";
    dom.sbTurn.value = String(Sim.state.targetTurnDeg);
    dom.sbTurnVal.textContent = (Sim.state.targetTurnDeg >= 0 ? "+" : "") + Sim.state.targetTurnDeg.toFixed(1) + "°";
    dom.sbRoll.value = String(Sim.state.targetRollDeg);
    dom.sbRollVal.textContent = (Sim.state.targetRollDeg >= 0 ? "+" : "") + Sim.state.targetRollDeg.toFixed(1) + "°";
    dom.sbPitch.value = String(Sim.state.targetPitchDeg);
    dom.sbPitchVal.textContent = (Sim.state.targetPitchDeg >= 0 ? "+" : "") + Sim.state.targetPitchDeg.toFixed(1) + "°";
    dom.sbPir.checked = Sim.state.targetPir;
  }

  function updateScenarioButtons() {
    var inSandbox = Store.state.mode === "sandbox";
    document.querySelectorAll("[data-scenario]").forEach(function (btn) {
      var sc = btn.getAttribute("data-scenario");
      btn.classList.toggle("active", inSandbox && !Sim.state.manualMode && sc === Sim.state.activeScenario);
    });
  }

  function ensureSandboxMode() {
    transportRequest++;
    if (Store.state.mode !== "sandbox") {
      disconnectActiveTransport();
      Store.setMode("sandbox");
      updateModeTabs("sandbox");
      dom.btnConnectSse.textContent = "连接后端遥测流";
      dom.btnConnectSerial.textContent = "选择串口连接 (115200 8N1)";
      Store.logEvent("info", "system", "已切换回本地沙盒演练模式");
    }
  }

  function bindEvents() {
    dom.btnDrawer.addEventListener("click", function () {
      setDrawerOpen(true);
    });
    dom.btnCloseDrawer.addEventListener("click", function () {
      setDrawerOpen(false);
    });
    dom.drawerBackdrop.addEventListener("click", function () {
      setDrawerOpen(false);
    });

    /* 数据源模式切换 */
    dom.btnModeSandbox.addEventListener("click", function () {
      switchToSandbox();
    });
    dom.btnModeSse.addEventListener("click", function () {
      updateModeTabs("backend_sse");
    });
    dom.btnModeSerial.addEventListener("click", function () {
      updateModeTabs("web_serial");
    });

    dom.btnConnectSse.addEventListener("click", function () {
      if (Store.state.mode === "backend_sse" && activeTransport) {
        switchToSandbox();
        return;
      }
      var request = ++transportRequest;
      disconnectActiveTransport().then(function () {
        if (request !== transportRequest) return;
        var source = sourceGeneration;
        Sim.state.autoTour = false;
        dom.btnAutoDemo.classList.remove("active");
        Store.setMode("backend_sse");
        updateModeTabs("backend_sse");
        updateScenarioButtons();

        var url = dom.inputBackendUrl.value;
        dom.btnConnectSse.textContent = "断开后端 SSE";
        Store.logEvent("info", "system", "正在连接后端 SSE：" + url);

        function reportError(errMsg) {
          if (source !== sourceGeneration) return;
          var live = Store.state.live;
          var repeated = live.error === errMsg;
          handleIncomingSnapshot({
            connection: { source: live.source, port: live.port, connected: false, error: errMsg },
            diagnostics: live.diagnostics
          });
          if (!repeated) Store.logEvent("alarm", "system", errMsg);
        }
        try {
          activeTransport = Transport.connectBackendSSE(url, function (snapshot) {
            if (source === sourceGeneration) handleIncomingSnapshot(snapshot);
          }, reportError);
        } catch (error) {
          reportError(String(error));
          dom.btnConnectSse.textContent = "连接后端遥测流";
        }
      });
    });

    dom.btnConnectSerial.addEventListener("click", function () {
      if (Store.state.mode === "web_serial" && activeTransport) {
        switchToSandbox();
        return;
      }

      /* 必须从用户点击处理器同步触发 requestPort() */
      var request = ++transportRequest;
      var source = null;
      dom.btnConnectSerial.disabled = true;
      Sim.state.autoTour = false;
      dom.btnAutoDemo.classList.remove("active");

      Transport.connectWebSerial(
        function (snapshot) {
          if (source === sourceGeneration) handleIncomingSnapshot(snapshot);
        },
        function (errMsg) {
          if (source === sourceGeneration) Store.logEvent("alarm", "system", "Web Serial 读取异常：" + errMsg);
        }
      )
        .then(function (conn) {
          if (request !== transportRequest) return conn.disconnect();
          return disconnectActiveTransport().then(function () {
            if (request !== transportRequest) return conn.disconnect();
            source = sourceGeneration;
            activeTransport = conn;
            Store.setMode("web_serial");
            updateModeTabs("web_serial");
            updateScenarioButtons();
            dom.btnConnectSerial.textContent = "断开串口连接";
            Store.logEvent("ok", "system", "浏览器 Web Serial 已打开 (115200 8N1)，等待 A5 5A 二进制遥测帧");
            handleIncomingSnapshot(conn.store.data);
          });
        })
        .catch(function (err) {
          if (request === transportRequest) {
            Store.logEvent("warn", "system", "未建立串口连接：" + String(err.message || err));
          }
        })
        .finally(function () {
          dom.btnConnectSerial.disabled = false;
        });
    });

    dom.btnAutoDemo.addEventListener("click", function () {
      ensureSandboxMode();
      var active = Sim.toggleAutoTour();
      dom.btnAutoDemo.classList.toggle("active", active);
      syncSandboxSlidersFromSim();
      updateScenarioButtons();
    });

    dom.btnSound.addEventListener("click", function () {
      var on = window.SoundFX.setEnabled(!window.SoundFX.isEnabled());
      dom.btnSound.classList.toggle("active", on);
      dom.btnSound.querySelector("span").textContent = on ? "音效: 开" : "音效: 关";
    });

    dom.btnFullscreen.addEventListener("click", function () {
      if (!document.fullscreenElement) {
        document.documentElement.requestFullscreen().catch(function () {});
      } else {
        document.exitFullscreen().catch(function () {});
      }
    });

    dom.btnToggleDock.addEventListener("click", function () {
      var collapsed = dom.scenarioDock.classList.toggle("is-collapsed");
      dom.btnToggleDock.textContent = collapsed ? "演示栏" : "收起";
    });

    document.querySelectorAll("[data-radar-range]").forEach(function (btn) {
      btn.addEventListener("click", function () {
        document.querySelectorAll("[data-radar-range]").forEach(function (b) {
          b.classList.remove("active");
        });
        btn.classList.add("active");
        Store.state.radarMaxCm = Number(btn.getAttribute("data-radar-range"));
      });
    });

    dom.btnToggleGuides.addEventListener("click", function () {
      Store.state.showGuides = !Store.state.showGuides;
      dom.btnToggleGuides.classList.toggle("active", Store.state.showGuides);
    });

    document.querySelectorAll("[data-scenario]").forEach(function (btn) {
      btn.addEventListener("click", function () {
        ensureSandboxMode();
        Sim.state.autoTour = false;
        dom.btnAutoDemo.classList.remove("active");
        Sim.setScenario(btn.getAttribute("data-scenario"));
        syncSandboxSlidersFromSim();
        updateScenarioButtons();
      });
    });

    document.querySelectorAll("[data-event-filter]").forEach(function (btn) {
      btn.addEventListener("click", function () {
        document.querySelectorAll("[data-event-filter]").forEach(function (b) {
          b.classList.remove("active");
        });
        btn.classList.add("active");
        Store.state.eventFilter = btn.getAttribute("data-event-filter");
        lastEventRenderKey = "";
      });
    });

    dom.btnClearEvents.addEventListener("click", function () {
      Store.clearEvents();
      lastEventRenderKey = "";
    });

    document.querySelectorAll("[data-scope-tab]").forEach(function (btn) {
      btn.addEventListener("click", function () {
        document.querySelectorAll("[data-scope-tab]").forEach(function (b) {
          b.classList.remove("active");
        });
        btn.classList.add("active");
        Store.state.scopeTab = btn.getAttribute("data-scope-tab");
      });
    });

    dom.btnImuZero.addEventListener("click", function () {
      if (Store.state.mode === "sandbox") {
        Sim.state.targetTurnDeg = 0;
        Sim.state.targetRollDeg = 0;
        Sim.state.targetPitchDeg = 0;
        Sim.state.curTurnDeg = 0;
        Sim.state.curRollDeg = 0;
        Sim.state.curPitchDeg = 0;
        syncSandboxSlidersFromSim();
      }
      Store.startImuZero();
    });

    dom.sliderDistThresh.addEventListener("input", function () {
      var val = Number(dom.sliderDistThresh.value);
      Store.setThreshold("intrusionCm", val);
      dom.valDistThresh.textContent = val + " cm";
      dom.rangeThreshLabel.textContent = "≤ " + val.toFixed(1) + " cm";
      dom.distThresholdMark.style.left = Math.min(96, (val / 100) * 100) + "%";
      dom.distThresholdMark.querySelector("span").textContent = String(val);
    });

    dom.sliderDoorThresh.addEventListener("input", function () {
      var val = Number(dom.sliderDoorThresh.value);
      Store.setThreshold("doorOpenDeg", val);
      dom.valDoorThresh.textContent = val + "°";
    });

    function readSlidersToManual() {
      ensureSandboxMode();
      dom.btnAutoDemo.classList.remove("active");
      Sim.setManualValues({
        distCm: Number(dom.sbDist.value),
        turnDeg: Number(dom.sbTurn.value),
        rollDeg: Number(dom.sbRoll.value),
        pitchDeg: Number(dom.sbPitch.value),
        pir: dom.sbPir.checked
      });
      syncSandboxSlidersFromSim();
      updateScenarioButtons();
    }

    [dom.sbDist, dom.sbTurn, dom.sbRoll, dom.sbPitch].forEach(function (el) {
      el.addEventListener("input", readSlidersToManual);
    });
    dom.sbPir.addEventListener("change", readSlidersToManual);

    document.querySelectorAll("[data-range-status]").forEach(function (btn) {
      btn.addEventListener("click", function () {
        ensureSandboxMode();
        document.querySelectorAll("[data-range-status]").forEach(function (b) {
          b.classList.remove("active");
        });
        btn.classList.add("active");
        Sim.setManualValues({ rangeStatus: btn.getAttribute("data-range-status") });
      });
    });

    dom.sbRfidValid.addEventListener("click", function () {
      ensureSandboxMode();
      Store.triggerRfid(true, "A3 4F 19 8C", "家人门禁卡 #01");
    });

    dom.sbRfidInvalid.addEventListener("click", function () {
      ensureSandboxMode();
      Store.triggerRfid(false, "FF 12 09 7E", "未授权陌生卡");
    });

    dom.sbImuRecal.addEventListener("click", function () {
      dom.btnImuZero.click();
    });

    dom.sbResetAlarm.addEventListener("click", function () {
      ensureSandboxMode();
      Sim.setScenario("reset");
      dom.btnAutoDemo.classList.remove("active");
      syncSandboxSlidersFromSim();
      updateScenarioButtons();
    });

    if (Transport.hasWebSerial()) {
      dom.serialNote.textContent = "浏览器支持 Web Serial API，可直接选择 USB 转串口 (115200 8N1) 解码 A5 5A 二进制帧。";
      dom.btnConnectSerial.disabled = false;
    } else {
      dom.serialNote.textContent = "当前环境不可用 Web Serial（需 Chrome/Edge 且通过 localhost 或 HTTPS 打开，可用 start_ui.bat 启动）。";
      dom.btnConnectSerial.disabled = true;
    }
  }

  function updateAnnunciators(state) {
    var d = state.derived;

    if (state.mode !== "sandbox") {
      dom.pirBadge.textContent = "未启用";
      dom.pirBadge.className = "status-chip";
      dom.gateRowDist.className = "ann-row" + (d.distClose ? " is-amber" : "");
      dom.gateValDist.textContent = d.distClose ? "LOCAL<" + state.thresholds.intrusionCm : "SAFE";
      dom.gateRowPir.className = "ann-row";
      dom.gateValPir.textContent = "RESERVED";
      dom.fusionVerdict.className = "verdict-strip" + (d.distClose ? " is-filtered" : "");
      if (state.live.security) {
        dom.gateValDist.textContent = state.live.security.nearAlarm ? "ALARM" : "—";
        dom.fusionVerdict.textContent = d.headline;
        dom.fusionVerdict.className = "verdict-strip" + (d.ledRed ? " is-alarm" : "");
        return;
      }
      dom.fusionVerdict.textContent = d.distClose
        ? "本地阈值越限预览 · PIR 传感器固件待接入"
        : "PIR 红外接口预留中 · 待后续联动固件接入";
      return;
    }

    var distOn = d.distClose;
    var pirOn = state.pirDetected;
    var bothOn = distOn && pirOn;
    var disarmed = state.disarmRemainMs > 0;

    dom.pirBadge.textContent = state.pirDetected ? "检测到人体" : "待机静默";
    dom.pirBadge.className = "status-chip " + (state.pirDetected ? (state.disarmRemainMs > 0 ? "is-blue" : "is-danger") : "");

    if (distOn) {
      dom.gateRowDist.className = "ann-row " + (pirOn ? (disarmed ? "is-blue" : "is-red") : "is-amber");
      dom.gateValDist.textContent = "BREACH";
    } else {
      dom.gateRowDist.className = "ann-row";
      dom.gateValDist.textContent = "SAFE";
    }

    if (pirOn) {
      dom.gateRowPir.className = "ann-row " + (disarmed ? "is-blue" : "is-red");
      dom.gateValPir.textContent = "HUMAN";
    } else {
      dom.gateRowPir.className = "ann-row";
      dom.gateValPir.textContent = "IDLE";
    }

    if (disarmed) {
      dom.fusionVerdict.className = "verdict-strip is-disarmed";
      dom.fusionVerdict.textContent = "合法刷卡屏蔽中 · 暂不触发红外入侵告警";
    } else if (bothOn) {
      dom.fusionVerdict.className = "verdict-strip is-alarm";
      dom.fusionVerdict.textContent = "双通道命中 -> 确认人体入侵，红灯告警！";
    } else if (distOn && !pirOn) {
      dom.fusionVerdict.className = "verdict-strip is-filtered";
      dom.fusionVerdict.textContent = "仅距越限无红外热源 -> 判定为异物，已过滤";
    } else {
      dom.fusionVerdict.className = "verdict-strip";
      dom.fusionVerdict.textContent = "双通道静默 · 门前防区安全";
    }
  }

  function renderEvents(state) {
    var filter = state.eventFilter;
    var filtered = state.events.filter(function (ev) {
      if (filter === "all") return true;
      return ev.category === filter;
    });

    var key = state.eventSeq + ":" + filter + ":" + filtered.length;
    if (key === lastEventRenderKey) return;
    lastEventRenderKey = key;

    if (filtered.length === 0) {
      dom.eventList.innerHTML = '<div class="event-empty">暂无匹配的安防事件记录</div>';
      return;
    }

    var html = "";
    for (var i = 0; i < Math.min(filtered.length, 30); i++) {
      var ev = filtered[i];
      html +=
        '<div class="event-item lvl-' + ev.level + '">' +
        '<span class="event-time mono">' + ev.time + "</span>" +
        '<span class="event-text">' + ev.text + "</span>" +
        "</div>";
    }
    dom.eventList.innerHTML = html;
  }

  function syncDiagnostics(state) {
    var live = state.live;
    if (state.mode === "sandbox") {
      dom.diagSource.textContent = "沙盒仿真";
      dom.diagSource.className = "status-chip";
      dom.diagRate.textContent = "-- 帧/s";
      dom.diagFrames.textContent = "--";
      dom.diagBad.textContent = "--";
      dom.diagDevice.textContent = "SIM / SIM / SIM";
      dom.diagTouchCal.textContent = "沙盒模式无触摸校准帧";
      dom.diagImuBias.textContent = "沙盒模式无零偏帧";
      return;
    }

    dom.diagSource.textContent = live.connected ? state.connectionLabel : "未连接/异常";
    dom.diagSource.className = "status-chip " + (live.connected ? "is-ok" : "is-danger");
    dom.diagRate.textContent = live.diagnostics.frameRateHz.toFixed(1) + " 帧/s";
    dom.diagFrames.textContent = String(live.diagnostics.frames);
    dom.diagBad.textContent = live.diagnostics.badFrames + " / " + live.diagnostics.discardedBytes + "B";

    function tri(v) {
      return v === true ? "OK" : v === false ? "ERR" : "--";
    }
    dom.diagDevice.textContent =
      tri(live.device.ready) + " / " + tri(live.device.lcdReady) + " / " + tri(live.device.touchReady);

    if (live.touchCalibration) {
      dom.diagTouchCal.textContent =
        live.touchCalibration.source +
        " (L:" + live.touchCalibration.leftX + ", R:" + live.touchCalibration.rightX + ")";
    } else {
      dom.diagTouchCal.textContent = "等待 CMD 0x05";
    }

    if (live.imuBias) {
      dom.diagImuBias.textContent =
        live.imuBias.x + ", " + live.imuBias.y + ", " + live.imuBias.z;
    } else {
      dom.diagImuBias.textContent = "等待校准完成 (CMD 0x04)";
    }
  }

  function syncDom(state, nowMs, renderFps) {
    var d = state.derived;

    if (dom.body.getAttribute("data-theme-state") !== d.themeState) {
      dom.body.setAttribute("data-theme-state", d.themeState);
    }

    dom.globalTitle.textContent = d.headline;
    dom.globalSub.textContent = d.subline;

    /* 顶部连接状态胶囊 */
    dom.connLabel.textContent = state.connectionLabel;
    if (state.mode === "sandbox") {
      dom.connDot.className = "live-dot";
      dom.fpsBadge.textContent = renderFps + " FPS";
    } else {
      dom.connDot.className = "live-dot " + (state.live.connected ? "is-live" : "is-error");
      dom.fpsBadge.textContent = state.live.diagnostics.frameRateHz.toFixed(1) + " 帧/s";
    }
    dom.hbDot.classList.toggle("is-beat", nowMs - state.lastHeartbeatAt < 220);

    /* 超声波读数 */
    if (state.rangeStatus === "valid") {
      var distCm = state.distanceMm / 10;
      dom.distValue.textContent = distCm.toFixed(1);
      dom.rangeBadge.textContent = d.distClose ? "近距触发" : "回波正常";
      dom.rangeBadge.className = "status-chip " + (d.distClose ? (state.pirDetected ? "is-danger" : "is-warn") : "is-ok");
      dom.distBarFill.style.width = Math.min(100, (distCm / 100) * 100).toFixed(1) + "%";
      dom.distBarFill.classList.toggle("is-close", d.distClose);
    } else {
      dom.distValue.textContent = "--.-";
      dom.rangeBadge.textContent =
        state.rangeStatus === "pending" ? "等待首帧" : state.rangeStatus === "no_echo" ? "无回波" : "超量程";
      dom.rangeBadge.className = "status-chip " + (state.rangeStatus === "pending" ? "is-blue" : "is-warn");
      dom.distBarFill.style.width = "0%";
    }

    updateAnnunciators(state);

    /* RFID 门禁卡 */
    dom.rfidCard.setAttribute("data-rfid-state", state.rfidState);
    dom.rfidStamp.textContent =
      state.rfidState === "reserved"
        ? (state.live.security ? "离线" : "暂无数据")
        : state.rfidState === "valid"
          ? "合法放行"
          : state.rfidState === "invalid"
            ? "非法拒绝"
            : state.rfidState === "unconfirmed" ? "已读卡" : "待刷卡";
    dom.rfidUid.textContent = state.rfidUid;
    dom.rfidOwner.textContent = state.rfidOwner;
    dom.disarmTimeText.textContent =
      state.mode === "sandbox" || state.live.security ? (state.disarmRemainMs / 1000).toFixed(1) + " s" : "待接入";
    dom.disarmBarFill.style.width =
      state.mode === "sandbox" || state.live.security ? Math.min(100, (state.disarmRemainMs / state.disarmDurationMs) * 100).toFixed(1) + "%" : "0%";

    /* 门体状态徽章 */
    var sign = state.imu.turnDeg >= 0 ? "+" : "";
    if (state.mode !== "sandbox" && (!state.imu.ready || d.doorState === "unknown")) {
      dom.doorStateBadge.className = "door-pill";
      dom.doorStateBadge.textContent = "ATTITUDE · --";
    } else if (d.doorState === "forced_open") {
      dom.doorStateBadge.className = "door-pill is-forced";
      dom.doorStateBadge.textContent = "FORCED ENTRY · " + sign + state.imu.turnDeg.toFixed(1) + "°";
    } else if (d.doorState === "legal_open") {
      dom.doorStateBadge.className = "door-pill is-legal";
      dom.doorStateBadge.textContent = "LEGAL OPEN · " + sign + state.imu.turnDeg.toFixed(1) + "°";
    } else if (d.doorState === "open_preview") {
      dom.doorStateBadge.className = "door-pill is-preview";
      dom.doorStateBadge.textContent = "DOOR DEFLECT · " + sign + state.imu.turnDeg.toFixed(1) + "°";
    } else {
      dom.doorStateBadge.className = "door-pill is-closed";
      dom.doorStateBadge.textContent =
        (state.mode === "sandbox" ? "DOOR LOCKED · " : state.live.security ? "CLOSED · " : "ATTITUDE · ") + sign + state.imu.turnDeg.toFixed(1) + "°";
    }

    /* 3D IMU 数值与校准 */
    var needsZero = state.mode !== "sandbox" && state.live.device.imuStatus === "needs_reference";
    if (state.imu.unavailable) {
      dom.imuMotionBadge.textContent = "OFFLINE";
      dom.imuMotionBadge.className = "status-chip is-danger";
      dom.imuRoll.textContent = "--";
      dom.imuPitch.textContent = "--";
      dom.imuTurn.textContent = "--";
    } else {
      dom.imuMotionBadge.textContent = state.imu.ready
        ? state.imu.stationary === false
          ? "MOVING"
          : "STILL"
        : needsZero ? "需归零" : "CAL " + state.imu.calPercent + "%";
      dom.imuMotionBadge.className = "status-chip " + (!state.imu.ready ? "is-blue" : state.imu.stationary === false ? "is-warn" : "is-ok");
      dom.imuRoll.textContent = state.imu.ready ? (state.imu.rollDeg >= 0 ? "+" : "") + state.imu.rollDeg.toFixed(1) + "°" : "--";
      dom.imuPitch.textContent = state.imu.ready ? (state.imu.pitchDeg >= 0 ? "+" : "") + state.imu.pitchDeg.toFixed(1) + "°" : "--";
      dom.imuTurn.textContent = state.imu.ready ? (state.imu.turnDeg >= 0 ? "+" : "") + state.imu.turnDeg.toFixed(1) + "°" : "--";
    }
    dom.imuCalText.textContent = needsZero ? "需归零" : state.imu.calPercent + "%";
    dom.imuCalFill.style.width = state.imu.calPercent + "%";

    /* 硬件外设镜像 */
    if (state.mode === "sandbox" || state.live.security) {
      dom.hwLedRed.className = "hw-bezel" + (d.ledRed ? " is-active" : "");
      dom.hwLedRed.querySelector(".bezel-copy span").textContent = d.ledRed ? "ALARM" : "OFF";
      dom.hwLedGreen.className = "hw-bezel" + (d.ledGreen ? " is-active" : "");
      dom.hwLedGreen.querySelector(".bezel-copy span").textContent =
        state.mode === "sandbox" ? (d.ledGreen ? "ON" : "OFF") : (d.ledGreen ? "READY" : "—");
      dom.hwBuzzer.className = "hw-bezel" + (d.buzzerOn ? " is-active" : "");
      dom.hwBuzzer.querySelector(".bezel-copy span").textContent = d.buzzerOn ? "ACTIVE" : "MUTE";
    } else {
      dom.hwLedRed.className = "hw-bezel is-reserved";
      dom.hwLedRed.querySelector(".bezel-copy span").textContent = "RESERVED";
      dom.hwLedGreen.className = "hw-bezel" + (d.ledGreen ? " is-active" : "");
      dom.hwLedGreen.querySelector(".bezel-copy span").textContent = d.ledGreen ? "READY" : "WAIT";
      dom.hwBuzzer.className = "hw-bezel is-reserved";
      dom.hwBuzzer.querySelector(".bezel-copy span").textContent = "RESERVED";
    }

    if (Sim.state.autoTour && state.mode === "sandbox") {
      dom.demoCaption.classList.remove("hidden");
      dom.demoCaption.textContent = Sim.getTourCaption();
    } else {
      dom.demoCaption.classList.add("hidden");
    }

    dom.manualModeTag.textContent =
      state.mode !== "sandbox"
        ? "遥测接入中"
        : Sim.state.manualMode
          ? "手工注入"
          : Sim.state.autoTour
            ? "自动演示"
            : "场景模式";
    dom.manualModeTag.className =
      "status-chip " + (state.mode !== "sandbox" ? "is-ok" : Sim.state.manualMode ? "is-warn" : "is-blue");

    syncDiagnostics(state);
    renderEvents(state);
  }

  function startLoop() {
    var lastTime = performance.now();
    var fpsCounter = 0;
    var fpsAccMs = 0;
    var currentFps = 60;

    function frame(now) {
      var dtMs = Math.min(60, Math.max(4, now - lastTime));
      lastTime = now;

      fpsCounter += 1;
      fpsAccMs += dtMs;
      if (fpsAccMs >= 500) {
        currentFps = Math.round((fpsCounter * 1000) / fpsAccMs);
        fpsCounter = 0;
        fpsAccMs = 0;
      }

      Sim.step(dtMs);
      var state = Store.state;

      radar.render(state, now);
      imu3d.render(state, now);
      charts.renderDistance(state);
      charts.renderScope(state);
      syncDom(state, now, currentFps);

      window.requestAnimationFrame(frame);
    }

    window.requestAnimationFrame(frame);
  }

  bindEvents();
  updateModeTabs("sandbox");
  syncSandboxSlidersFromSim();
  updateScenarioButtons();
  startLoop();
})();
