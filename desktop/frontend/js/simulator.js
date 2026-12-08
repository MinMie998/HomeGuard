(function () {
  "use strict";

  var TOUR_STEPS = [
    {
      scenario: "standby",
      durationMs: 3600,
      caption: "场景 1/6：安全布防待机 · 超声波正常监测门外 85 cm，门体闭锁 0.0°"
    },
    {
      scenario: "package",
      durationMs: 4400,
      caption: "场景 2/6（任务二）：门前 18 cm 发现快递箱，无 PIR 人体红外 -> 误报已拦截"
    },
    {
      scenario: "intruder",
      durationMs: 4400,
      caption: "场景 3/6（任务一/二）：人员靠近至 21 cm 且 PIR 触发 -> 逻辑门全亮，触发红灯告警"
    },
    {
      scenario: "rfid_ok",
      durationMs: 3800,
      caption: "场景 4/6（任务三）：家人刷合法 RFID 卡 -> 立即消警并开启 5.0 s 临时屏蔽窗口"
    },
    {
      scenario: "legal_open",
      durationMs: 4600,
      caption: "场景 5/6（任务四）：屏蔽窗口内推门至 +36° -> 判定为合法开门，无声光告警"
    },
    {
      scenario: "forced_entry",
      durationMs: 4800,
      caption: "场景 6/6（任务四）：未刷卡直接撬门越限 -> 判定非法破门，红灯 + 蜂鸣器声光告警！"
    }
  ];

  var sim = {
    manualMode: false,
    autoTour: false,
    activeScenario: "standby",
    tourIndex: 0,
    tourElapsedMs: 0,

    targetDistCm: 86,
    targetTurnDeg: 0,
    targetRollDeg: 0,
    targetPitchDeg: 0,
    targetPir: false,
    targetRangeStatus: "valid",

    curDistCm: 86,
    curTurnDeg: 0,
    curRollDeg: 0,
    curPitchDeg: 0,
    prevTurnDeg: 0,
    elapsedSec: 0
  };

  function setScenario(name) {
    var Store = window.HomeGuardStore;
    sim.manualMode = false;
    sim.activeScenario = name;

    if (name === "reset") {
      sim.autoTour = false;
      sim.activeScenario = "standby";
      sim.targetDistCm = 86;
      sim.targetTurnDeg = 0;
      sim.targetRollDeg = 0;
      sim.targetPitchDeg = 0;
      sim.targetPir = false;
      sim.targetRangeStatus = "valid";
      sim.curDistCm = 86;
      sim.curTurnDeg = 0;
      sim.curRollDeg = 0;
      sim.curPitchDeg = 0;
      Store.resetAlarm();
      return;
    }

    if (name === "standby") {
      Store.resetAlarm();
      sim.targetDistCm = 86;
      sim.targetTurnDeg = 0;
      sim.targetRollDeg = 0;
      sim.targetPitchDeg = 0;
      sim.targetPir = false;
      sim.targetRangeStatus = "valid";
    } else if (name === "package") {
      Store.resetAlarm();
      sim.targetDistCm = 18.2;
      sim.targetTurnDeg = 0;
      sim.targetRollDeg = 0;
      sim.targetPitchDeg = 0;
      sim.targetPir = false;
      sim.targetRangeStatus = "valid";
    } else if (name === "intruder") {
      if (Store.state._forcedLatched) {
        Store.resetAlarm();
      }
      Store.state.disarmRemainMs = 0;
      sim.targetDistCm = 21.4;
      sim.targetTurnDeg = 0;
      sim.targetRollDeg = 0;
      sim.targetPitchDeg = 0;
      sim.targetPir = true;
      sim.targetRangeStatus = "valid";
    } else if (name === "rfid_ok") {
      sim.targetDistCm = 24.0;
      sim.targetTurnDeg = 0;
      sim.targetRollDeg = 0;
      sim.targetPitchDeg = 0;
      sim.targetPir = true;
      sim.targetRangeStatus = "valid";
      Store.triggerRfid(true, "A3 4F 19 8C", "家人门禁卡 #01");
    } else if (name === "legal_open") {
      if (Store.state.disarmRemainMs < 2000) {
        Store.triggerRfid(true, "A3 4F 19 8C", "家人门禁卡 #01");
      }
      sim.targetDistCm = 28.0;
      sim.targetTurnDeg = 36.5;
      sim.targetRollDeg = 1.8;
      sim.targetPitchDeg = -1.2;
      sim.targetPir = true;
      sim.targetRangeStatus = "valid";
    } else if (name === "forced_entry") {
      Store.resetAlarm();
      sim.targetDistCm = 25.0;
      sim.targetTurnDeg = 32.0;
      sim.targetRollDeg = 4.2;
      sim.targetPitchDeg = -3.4;
      sim.targetPir = true;
      sim.targetRangeStatus = "valid";
    }
  }

  function toggleAutoTour(force) {
    var next = typeof force === "boolean" ? force : !sim.autoTour;
    sim.autoTour = next;
    sim.manualMode = false;
    if (next) {
      sim.tourIndex = 0;
      sim.tourElapsedMs = 0;
      setScenario(TOUR_STEPS[0].scenario);
      window.HomeGuardStore.logEvent("info", "system", "开启自动剧情演示模式");
    }
    return sim.autoTour;
  }

  function getTourCaption() {
    if (!sim.autoTour) return "";
    return TOUR_STEPS[sim.tourIndex].caption;
  }

  function setManualValues(patch) {
    sim.manualMode = true;
    sim.autoTour = false;
    if (typeof patch.distCm === "number") {
      sim.targetDistCm = patch.distCm;
      sim.curDistCm = patch.distCm;
    }
    if (typeof patch.turnDeg === "number") {
      sim.targetTurnDeg = patch.turnDeg;
    }
    if (typeof patch.rollDeg === "number") {
      sim.targetRollDeg = patch.rollDeg;
    }
    if (typeof patch.pitchDeg === "number") {
      sim.targetPitchDeg = patch.pitchDeg;
    }
    if (typeof patch.pir === "boolean") {
      sim.targetPir = patch.pir;
    }
    if (typeof patch.rangeStatus === "string") {
      sim.targetRangeStatus = patch.rangeStatus;
    }
  }

  function step(dtMs) {
    var Store = window.HomeGuardStore;
    var dtSec = Math.max(0.001, dtMs * 0.001);
    sim.elapsedSec += dtSec;

    if (sim.autoTour) {
      sim.tourElapsedMs += dtMs;
      if (sim.tourElapsedMs >= TOUR_STEPS[sim.tourIndex].durationMs) {
        sim.tourElapsedMs = 0;
        sim.tourIndex = (sim.tourIndex + 1) % TOUR_STEPS.length;
        setScenario(TOUR_STEPS[sim.tourIndex].scenario);
      }
    }

    if (!sim.manualMode) {
      var distSmooth = Math.min(1, dtSec * 4.5);
      var angleSmooth = Math.min(1, dtSec * 5.0);
      sim.curDistCm += (sim.targetDistCm - sim.curDistCm) * distSmooth;
      sim.curTurnDeg += (sim.targetTurnDeg - sim.curTurnDeg) * angleSmooth;
      sim.curRollDeg += (sim.targetRollDeg - sim.curRollDeg) * angleSmooth;
      sim.curPitchDeg += (sim.targetPitchDeg - sim.curPitchDeg) * angleSmooth;
    } else {
      var mSmooth = Math.min(1, dtSec * 14);
      sim.curTurnDeg += (sim.targetTurnDeg - sim.curTurnDeg) * mSmooth;
      sim.curRollDeg += (sim.targetRollDeg - sim.curRollDeg) * mSmooth;
      sim.curPitchDeg += (sim.targetPitchDeg - sim.curPitchDeg) * mSmooth;
    }

    var noiseDist = sim.manualMode ? 0 : Math.sin(sim.elapsedSec * 4.3) * 0.35;
    var distMm = Math.max(20, Math.round((sim.curDistCm + noiseDist) * 10));

    var gzDps = (sim.curTurnDeg - sim.prevTurnDeg) / dtSec;
    sim.prevTurnDeg = sim.curTurnDeg;
    var gxDps = Math.sin(sim.elapsedSec * 7.2) * (Math.abs(gzDps) > 1.5 ? 6 : 0.12);
    var gyDps = Math.cos(sim.elapsedSec * 5.8) * (Math.abs(gzDps) > 1.5 ? 4 : 0.1);
    var moving = Math.abs(gzDps) > 1.2 || Store.state.derived.doorState === "forced_open";

    var rollRad = (sim.curRollDeg * Math.PI) / 180;
    var pitchRad = (sim.curPitchDeg * Math.PI) / 180;
    var axG = -Math.sin(pitchRad);
    var ayG = Math.sin(rollRad) * Math.cos(pitchRad);
    var azG = Math.cos(rollRad) * Math.cos(pitchRad);

    if (Store.state.imu.ready) {
      Store.pushTelemetry({
        distanceMm: distMm,
        rangeStatus: sim.targetRangeStatus,
        pirDetected: sim.targetPir,
        imu: {
          stationary: !moving,
          rollDeg: sim.curRollDeg,
          pitchDeg: sim.curPitchDeg,
          turnDeg: sim.curTurnDeg,
          ax: Math.round(axG * 16384),
          ay: Math.round(ayG * 16384),
          az: Math.round(azG * 16384),
          gx: Math.round(gxDps * 131),
          gy: Math.round(gyDps * 131),
          gz: Math.round(gzDps * 131)
        }
      });
    } else {
      Store.pushTelemetry({
        distanceMm: distMm,
        rangeStatus: sim.targetRangeStatus,
        pirDetected: sim.targetPir
      });
    }

    Store.step(dtMs);
  }

  window.Simulator = {
    state: sim,
    setScenario: setScenario,
    toggleAutoTour: toggleAutoTour,
    getTourCaption: getTourCaption,
    setManualValues: setManualValues,
    step: step
  };
})();
