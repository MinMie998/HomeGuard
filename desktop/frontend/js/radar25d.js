(function () {
  "use strict";

  function Radar25DRenderer(canvas) {
    this.canvas = canvas;
    this.ctx = canvas.getContext("2d");
    this.width = 680;
    this.height = 460;
    this.dpr = window.devicePixelRatio || 1;
    this.smoothTurnDeg = 0;
    this.smoothDistCm = 86;

    /* 预生成稳定点云随机偏移，避免每帧乱闪 */
    this.pointOffsets = [];
    for (var i = 0; i < 24; i++) {
      this.pointOffsets.push({
        dx: Math.sin(i * 1.73) * 0.85,
        dy: Math.cos(i * 2.41) * 0.55,
        phase: i * 0.45
      });
    }

    var self = this;
    function resize() {
      var rect = canvas.parentElement.getBoundingClientRect();
      self.width = Math.max(260, rect.width);
      self.height = Math.max(240, rect.height);
      self.dpr = window.devicePixelRatio || 1;
      canvas.width = Math.round(self.width * self.dpr);
      canvas.height = Math.round(self.height * self.dpr);
    }

    if (typeof ResizeObserver !== "undefined") {
      this._ro = new ResizeObserver(resize);
      this._ro.observe(canvas.parentElement);
    }
    window.addEventListener("resize", resize);
    resize();
  }

  function drawCallout(ctx, anchorX, anchorY, boxX, boxY, text, borderColor, bgColor, textColor) {
    ctx.save();
    ctx.strokeStyle = borderColor;
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.moveTo(anchorX, anchorY);
    ctx.lineTo(boxX, boxY);
    ctx.stroke();

    ctx.fillStyle = borderColor;
    ctx.beginPath();
    ctx.arc(anchorX, anchorY, 2.5, 0, Math.PI * 2);
    ctx.fill();

    ctx.font = '600 10.5px "SF Mono", Consolas, "PingFang SC", sans-serif';
    var padX = 8;
    var tw = ctx.measureText(text).width;
    var bw = tw + padX * 2;
    var bh = 21;
    var rx = boxX;
    var ry = boxY - bh * 0.5;

    if (boxX < anchorX) {
      rx = boxX - bw;
    }

    ctx.fillStyle = bgColor;
    ctx.strokeStyle = borderColor;
    ctx.lineWidth = 1;
    ctx.beginPath();
    if (ctx.roundRect) {
      ctx.roundRect(rx, ry, bw, bh, 4);
    } else {
      ctx.rect(rx, ry, bw, bh);
    }
    ctx.fill();
    ctx.stroke();

    ctx.fillStyle = textColor;
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";
    ctx.fillText(text, rx + bw * 0.5, boxY + 0.5);
    ctx.restore();
  }

  /* 3D 等轴测线框立体包围盒（非人体异物） */
  function drawWireframeBoundingBox(ctx, cx, cy, nowSec, points) {
    ctx.save();
    /* 地面投影软阴影 */
    ctx.fillStyle = "rgba(20, 22, 25, 0.09)";
    ctx.beginPath();
    ctx.ellipse(cx + 3, cy + 12, 24, 9, 0, 0, Math.PI * 2);
    ctx.fill();

    var w = 18;
    var d = 10;
    var h = 22;
    var topY = cy - h;

    /* 半透明立体填充 */
    ctx.fillStyle = "rgba(217, 119, 6, 0.12)";
    ctx.beginPath();
    ctx.moveTo(cx, topY - d);
    ctx.lineTo(cx + w, topY);
    ctx.lineTo(cx + w, cy);
    ctx.lineTo(cx, cy + d);
    ctx.lineTo(cx - w, cy);
    ctx.lineTo(cx - w, topY);
    ctx.closePath();
    ctx.fill();

    /* 精密 CAD 线框 */
    ctx.strokeStyle = "#b45309";
    ctx.lineWidth = 1.4;
    ctx.beginPath();
    /* 顶面菱形 */
    ctx.moveTo(cx, topY - d);
    ctx.lineTo(cx + w, topY);
    ctx.lineTo(cx, topY + d);
    ctx.lineTo(cx - w, topY);
    ctx.closePath();
    /* 竖棱 */
    ctx.moveTo(cx - w, topY); ctx.lineTo(cx - w, cy);
    ctx.moveTo(cx, topY + d); ctx.lineTo(cx, cy + d);
    ctx.moveTo(cx + w, topY); ctx.lineTo(cx + w, cy);
    /* 底前边 */
    ctx.moveTo(cx - w, cy);
    ctx.lineTo(cx, cy + d);
    ctx.lineTo(cx + w, cy);
    ctx.stroke();

    /* 背面虚线隐藏棱 */
    ctx.strokeStyle = "rgba(180, 83, 9, 0.32)";
    ctx.setLineDash([3, 3]);
    ctx.beginPath();
    ctx.moveTo(cx, topY - d); ctx.lineTo(cx, cy - d);
    ctx.moveTo(cx - w, cy); ctx.lineTo(cx, cy - d); ctx.lineTo(cx + w, cy);
    ctx.stroke();
    ctx.setLineDash([]);

    /* 超声波前表面回波点云 */
    ctx.fillStyle = "#d97706";
    for (var i = 0; i < 10; i++) {
      var pt = points[i];
      var px = cx + pt.dx * 16;
      var py = cy - 6 + pt.dy * 12 + Math.sin(nowSec * 3 + pt.phase) * 1.2;
      ctx.beginPath();
      ctx.arc(px, py, 1.8, 0, Math.PI * 2);
      ctx.fill();
    }

    ctx.restore();
  }

  /* 3D 圆柱包络 + 热感点云（人员入侵） */
  function drawThermalCylinderTarget(ctx, cx, cy, nowSec, points) {
    ctx.save();

    /* 地面扫描扩散环 */
    for (var rIdx = 0; rIdx < 2; rIdx++) {
      var rp = (nowSec * 0.85 + rIdx * 0.5) % 1;
      ctx.strokeStyle = "rgba(224, 58, 36, " + (1 - rp) * 0.65 + ")";
      ctx.lineWidth = 1.4;
      ctx.beginPath();
      ctx.ellipse(cx, cy + 4, 16 + rp * 26, 8 + rp * 13, 0, 0, Math.PI * 2);
      ctx.stroke();
    }

    var rx = 14;
    var ry = 6;
    var h = 34;

    /* 圆柱半透明体积 */
    var cylGrad = ctx.createLinearGradient(cx - rx, cy - h, cx + rx, cy);
    cylGrad.addColorStop(0, "rgba(224, 58, 36, 0.22)");
    cylGrad.addColorStop(1, "rgba(224, 58, 36, 0.06)");
    ctx.fillStyle = cylGrad;
    ctx.beginPath();
    ctx.ellipse(cx, cy - h, rx, ry, 0, Math.PI, Math.PI * 2);
    ctx.lineTo(cx + rx, cy);
    ctx.ellipse(cx, cy, rx, ry, 0, 0, Math.PI);
    ctx.closePath();
    ctx.fill();

    /* 圆柱线框 */
    ctx.strokeStyle = "#e03a24";
    ctx.lineWidth = 1.4;
    ctx.beginPath();
    ctx.ellipse(cx, cy - h, rx, ry, 0, 0, Math.PI * 2);
    ctx.moveTo(cx - rx, cy - h); ctx.lineTo(cx - rx, cy);
    ctx.moveTo(cx + rx, cy - h); ctx.lineTo(cx + rx, cy);
    ctx.stroke();
    ctx.beginPath();
    ctx.ellipse(cx, cy, rx, ry, 0, 0, Math.PI);
    ctx.stroke();

    /* 内部红外热源点云簇 */
    for (var i = 0; i < 16; i++) {
      var pt = points[i];
      var px = cx + pt.dx * 11;
      var py = cy - h * 0.5 + pt.dy * 18 + Math.sin(nowSec * 5 + pt.phase) * 1.6;
      ctx.fillStyle = i % 3 === 0 ? "#fb923c" : "#e03a24";
      ctx.beginPath();
      ctx.arc(px, py, i % 4 === 0 ? 2.2 : 1.6, 0, Math.PI * 2);
      ctx.fill();
    }

    ctx.restore();
  }

  Radar25DRenderer.prototype.render = function (state, nowMs) {
    var ctx = this.ctx;
    var w = this.width;
    var h = this.height;
    var nowSec = nowMs * 0.001;

    ctx.setTransform(this.dpr, 0, 0, this.dpr, 0, 0);
    ctx.clearRect(0, 0, w, h);

    this.smoothTurnDeg += (state.imu.turnDeg - this.smoothTurnDeg) * 0.24;
    var targetDistCm = state.distanceMm / 10;
    this.smoothDistCm += (targetDistCm - this.smoothDistCm) * 0.22;

    var cx = w * 0.5;
    var wallY = Math.max(82, h * 0.24);
    var doorWidth = Math.min(w * 0.24, h * 0.26, 136);
    var halfDoor = doorWidth * 0.5;
    var hingeX = cx - halfDoor;
    var latchX = cx + halfDoor;

    var originR = 14;
    var maxR = Math.max(100, Math.min(w * 0.44, h - wallY - 76));
    var maxCm = state.radarMaxCm || 100;

    function cmToR(cm) {
      var clamped = Math.max(0, Math.min(cm, maxCm));
      return originR + (clamped / maxCm) * (maxR - originR);
    }

    /* 1. 建筑制图点阵背景 */
    ctx.save();
    ctx.fillStyle = "rgba(20, 22, 25, 0.14)";
    var gridStep = 24;
    for (var gx = (cx % gridStep); gx < w; gx += gridStep) {
      for (var gy = (wallY % gridStep); gy < h; gy += gridStep) {
        ctx.fillRect(gx - 0.5, gy - 0.5, 1, 1);
      }
    }

    /* 室内浅色分区底 */
    ctx.fillStyle = "rgba(255, 255, 255, 0.52)";
    ctx.fillRect(0, 0, w, wallY);

    ctx.font = '600 9.5px "SF Mono", Consolas, monospace';
    ctx.fillStyle = "#8a9099";
    ctx.textAlign = "left";
    ctx.fillText("INTERIOR / 室内布防侧", 22, wallY - 12);
    ctx.fillText("EXTERIOR PORCH / 门外探测侧", 22, wallY + 19);
    ctx.restore();

    /* 2. 精密游标同心弧与角度刻度 */
    var rings = maxCm === 100 ? [25, 50, 75, 100] : maxCm === 200 ? [50, 100, 150, 200] : [100, 200, 300, 400];
    ctx.save();
    ctx.font = '600 9.5px "SF Mono", Consolas, monospace';
    for (var rIdx = 0; rIdx < rings.length; rIdx++) {
      var ringCm = rings[rIdx];
      var rr = cmToR(ringCm);
      ctx.strokeStyle = "rgba(20, 22, 25, 0.11)";
      ctx.lineWidth = 1;
      ctx.beginPath();
      ctx.arc(cx, wallY, rr, 0.08 * Math.PI, 0.92 * Math.PI);
      ctx.stroke();

      ctx.fillStyle = "#8a9099";
      ctx.textAlign = "left";
      ctx.fillText(
        ringCm + "cm",
        cx + rr * Math.cos(0.11 * Math.PI) + 5,
        wallY + rr * Math.sin(0.11 * Math.PI)
      );
    }

    /* 外环游标角度细刻度 */
    for (var deg = 15; deg <= 165; deg += 5) {
      var rad = (deg * Math.PI) / 180;
      var isMajor = deg % 15 === 0;
      var rIn = maxR - (isMajor ? 7 : 3.5);
      ctx.strokeStyle = isMajor ? "rgba(20, 22, 25, 0.26)" : "rgba(20, 22, 25, 0.12)";
      ctx.lineWidth = isMajor ? 1.2 : 0.8;
      ctx.beginPath();
      ctx.moveTo(cx + Math.cos(rad) * rIn, wallY + Math.sin(rad) * rIn);
      ctx.lineTo(cx + Math.cos(rad) * maxR, wallY + Math.sin(rad) * maxR);
      ctx.stroke();
    }

    /* 30cm 朱红警戒弧 */
    var threshCm = state.thresholds.intrusionCm;
    var threshR = cmToR(threshCm);
    if (state.derived.distClose) {
      ctx.fillStyle = state.derived.alarmMode === "intrusion"
        ? "rgba(224, 58, 36, 0.08)"
        : "rgba(217, 119, 6, 0.07)";
      ctx.beginPath();
      ctx.moveTo(cx, wallY);
      ctx.arc(cx, wallY, threshR, 0.1 * Math.PI, 0.9 * Math.PI);
      ctx.closePath();
      ctx.fill();
    }

    ctx.strokeStyle = "rgba(224, 58, 36, 0.82)";
    ctx.lineWidth = 1.5;
    ctx.setLineDash([5, 4]);
    ctx.beginPath();
    ctx.arc(cx, wallY, threshR, 0.08 * Math.PI, 0.92 * Math.PI);
    ctx.stroke();
    ctx.setLineDash([]);

    ctx.fillStyle = "#e03a24";
    ctx.textAlign = "center";
    ctx.fillText("THRESHOLD " + threshCm + " CM", cx, wallY + threshR + 13);
    ctx.restore();

    /* 3. 声呐探测光束 */
    ctx.save();
    var sweepOffset = Math.sin(nowSec * 1.7) * 0.08;
    var coneHalf = 0.22;
    var beamGrad = ctx.createRadialGradient(cx, wallY, originR * 0.4, cx, wallY, maxR);
    if (state.derived.alarmMode !== "none") {
      beamGrad.addColorStop(0, "rgba(224, 58, 36, 0.14)");
      beamGrad.addColorStop(1, "rgba(224, 58, 36, 0)");
    } else if (state.derived.filteredObject) {
      beamGrad.addColorStop(0, "rgba(217, 119, 6, 0.12)");
      beamGrad.addColorStop(1, "rgba(217, 119, 6, 0)");
    } else {
      beamGrad.addColorStop(0, "rgba(20, 22, 25, 0.08)");
      beamGrad.addColorStop(1, "rgba(20, 22, 25, 0)");
    }

    ctx.fillStyle = beamGrad;
    ctx.beginPath();
    ctx.moveTo(cx, wallY);
    ctx.arc(cx, wallY, maxR, Math.PI * 0.5 - coneHalf + sweepOffset, Math.PI * 0.5 + coneHalf + sweepOffset);
    ctx.closePath();
    ctx.fill();

    ctx.strokeStyle = "rgba(20, 22, 25, 0.18)";
    ctx.setLineDash([3, 5]);
    ctx.lineWidth = 1;
    ctx.beginPath();
    ctx.moveTo(cx, wallY + originR);
    ctx.lineTo(cx, wallY + maxR);
    ctx.stroke();
    ctx.setLineDash([]);
    ctx.restore();

    /* 4. 2.5D 建筑实体墙体（带投影厚度） */
    ctx.save();
    var wallThick = 10;
    /* 投影 */
    ctx.fillStyle = "rgba(20, 22, 25, 0.09)";
    ctx.fillRect(22, wallY - wallThick * 0.5 + 4, hingeX - 24, wallThick);
    ctx.fillRect(latchX + 6, wallY - wallThick * 0.5 + 4, w - latchX - 26, wallThick);

    /* 左墙体 & 右墙体顶面 */
    ctx.fillStyle = "#ffffff";
    ctx.strokeStyle = "#141619";
    ctx.lineWidth = 1.4;
    ctx.beginPath();
    ctx.rect(20, wallY - wallThick * 0.5, hingeX - 24, wallThick);
    ctx.rect(latchX + 4, wallY - wallThick * 0.5, w - latchX - 26, wallThick);
    ctx.fill();
    ctx.stroke();

    /* 门洞基准线 */
    ctx.strokeStyle = "rgba(20, 22, 25, 0.22)";
    ctx.setLineDash([4, 4]);
    ctx.beginPath();
    ctx.moveTo(hingeX, wallY);
    ctx.lineTo(latchX, wallY);
    ctx.stroke();
    ctx.setLineDash([]);
    ctx.restore();

    /* 5. 智能门扇与量角器 */
    var turnRad = (this.smoothTurnDeg * Math.PI) / 180;
    var doorThreshRad = (state.thresholds.doorOpenDeg * Math.PI) / 180;

    ctx.save();
    if (state.showGuides) {
      var guideR = doorWidth * 1.08;
      ctx.strokeStyle = "rgba(224, 58, 36, 0.48)";
      ctx.lineWidth = 1;
      ctx.setLineDash([4, 4]);
      [doorThreshRad, -doorThreshRad].forEach(function (ang) {
        ctx.beginPath();
        ctx.moveTo(hingeX, wallY);
        ctx.lineTo(hingeX + Math.cos(ang) * guideR, wallY + Math.sin(ang) * guideR);
        ctx.stroke();
      });
      ctx.setLineDash([]);

      ctx.strokeStyle = "rgba(20, 22, 25, 0.16)";
      ctx.beginPath();
      ctx.arc(hingeX, wallY, doorWidth, -Math.PI * 0.42, Math.PI * 0.42);
      ctx.stroke();
    }

    /* 门扇扫过区域 */
    if (Math.abs(this.smoothTurnDeg) > 0.6) {
      ctx.fillStyle = state.derived.doorState === "forced_open"
        ? "rgba(224, 58, 36, 0.15)"
        : "rgba(13, 148, 104, 0.13)";
      ctx.beginPath();
      ctx.moveTo(hingeX, wallY);
      ctx.arc(hingeX, wallY, doorWidth, Math.min(0, turnRad), Math.max(0, turnRad));
      ctx.closePath();
      ctx.fill();
    }

    /* 破门冲击波 */
    if (state.derived.doorState === "forced_open") {
      for (var s = 0; s < 2; s++) {
        var sp = (nowSec * 1.4 + s * 0.5) % 1;
        ctx.strokeStyle = "rgba(224, 58, 36, " + (1 - sp) * 0.8 + ")";
        ctx.lineWidth = 1.6;
        ctx.beginPath();
        ctx.arc(latchX, wallY, 8 + sp * 40, 0, Math.PI * 2);
        ctx.stroke();
      }
    }

    /* 门扇实体（带阴影与厚度） */
    ctx.save();
    ctx.translate(hingeX, wallY);
    ctx.rotate(turnRad);

    ctx.fillStyle = "rgba(20, 22, 25, 0.14)";
    ctx.fillRect(0, -1, doorWidth, 7);

    var doorColor = state.derived.doorState === "forced_open"
      ? "#e03a24"
      : state.derived.doorState === "legal_open"
        ? "#0d9468"
        : state.derived.doorState === "open_preview"
          ? "#d97706"
          : "#ffffff";
    var doorStroke = state.derived.doorState === "forced_open"
      ? "#991b1b"
      : state.derived.doorState === "legal_open"
        ? "#065f46"
        : state.derived.doorState === "open_preview"
          ? "#b45309"
          : "#141619";

    ctx.fillStyle = doorColor;
    ctx.strokeStyle = doorStroke;
    ctx.lineWidth = 1.6;
    ctx.beginPath();
    ctx.rect(0, -3.5, doorWidth, 7);
    ctx.fill();
    ctx.stroke();

    /* 门轴圆柱与门把 */
    ctx.fillStyle = "#141619";
    ctx.beginPath();
    ctx.arc(0, 0, 4.5, 0, Math.PI * 2);
    ctx.fill();
    ctx.beginPath();
    ctx.arc(doorWidth - 8, 0, 2.6, 0, Math.PI * 2);
    ctx.fill();
    ctx.restore();

    if (Math.abs(this.smoothTurnDeg) > 1.5) {
      var tipX = hingeX + Math.cos(turnRad) * doorWidth;
      var tipY = wallY + Math.sin(turnRad) * doorWidth;
      var sign = this.smoothTurnDeg >= 0 ? "+" : "";
      var isForced = state.derived.doorState === "forced_open";
      var isPreview = state.derived.doorState === "open_preview";
      var labelPrefix = isForced ? "非法破门 " : isPreview ? "门体偏转 " : "合法开门 ";
      var bdCol = isForced ? "#e03a24" : isPreview ? "#d97706" : "#0d9468";
      var bgCol = isForced ? "#e03a24" : isPreview ? "#fffbeb" : "#ffffff";
      var fgCol = isForced ? "#ffffff" : isPreview ? "#b45309" : "#0d9468";
      drawCallout(
        ctx,
        tipX,
        tipY,
        tipX - 24,
        tipY + (this.smoothTurnDeg >= 0 ? 28 : -28),
        labelPrefix + sign + this.smoothTurnDeg.toFixed(1) + "°",
        bdCol,
        bgCol,
        fgCol
      );
    }
    ctx.restore();

    /* 6. 右侧 NFC 读卡区 */
    var nfcX = latchX + 26;
    var nfcY = wallY - 19;
    ctx.save();
    ctx.fillStyle = "#ffffff";
    ctx.strokeStyle = state.disarmRemainMs > 0 ? "#2563eb" : "#141619";
    ctx.lineWidth = 1.4;
    ctx.beginPath();
    ctx.arc(nfcX, nfcY, 12, 0, Math.PI * 2);
    ctx.fill();
    ctx.stroke();

    ctx.font = '700 8px "SF Mono", Consolas, monospace';
    ctx.fillStyle = state.disarmRemainMs > 0 ? "#2563eb" : "#141619";
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";
    ctx.fillText("NFC", nfcX, nfcY + 0.5);

    var pulseAge = nowMs - state.rfidPulseAt;
    if (pulseAge >= 0 && pulseAge < 1800) {
      var p = pulseAge / 1800;
      ctx.strokeStyle = state.rfidState === "invalid"
        ? "rgba(224, 58, 36, " + (1 - p) * 0.85 + ")"
        : "rgba(37, 99, 235, " + (1 - p) * 0.85 + ")";
      ctx.lineWidth = 1.6;
      ctx.beginPath();
      ctx.arc(nfcX, nfcY, 13 + p * 30, 0, Math.PI * 2);
      ctx.stroke();
    }

    if (state.disarmRemainMs > 0) {
      var ratio = Math.min(1, state.disarmRemainMs / state.disarmDurationMs);
      ctx.strokeStyle = "#2563eb";
      ctx.lineWidth = 2.6;
      ctx.beginPath();
      ctx.arc(nfcX, nfcY, 17, -Math.PI / 2, -Math.PI / 2 + Math.PI * 2 * ratio);
      ctx.stroke();

      drawCallout(
        ctx,
        nfcX + 17,
        nfcY,
        nfcX + 34,
        nfcY,
        "屏蔽 " + (state.disarmRemainMs / 1000).toFixed(1) + "s",
        "#2563eb",
        "#eff6ff",
        "#2563eb"
      );
    }
    ctx.restore();

    /* 7. 门前目标实体渲染（LiDAR 点云 + 3D 线框包围盒） */
    if (state.rangeStatus === "valid") {
      var targetR = cmToR(this.smoothDistCm);
      var tx = cx;
      var ty = wallY + targetR;

      if (state.mode !== "sandbox" && state.derived.distClose) {
        drawWireframeBoundingBox(ctx, tx, ty, nowSec, this.pointOffsets);
        drawCallout(
          ctx,
          tx + 18,
          ty - 10,
          tx + 54,
          ty - 14,
          "近距目标 · " + targetDistCm.toFixed(1) + "cm (待接入PIR)",
          "#d97706",
          "#fffbeb",
          "#b45309"
        );
      } else if (state.derived.distClose && !state.pirDetected) {
        drawWireframeBoundingBox(ctx, tx, ty, nowSec, this.pointOffsets);
        drawCallout(
          ctx,
          tx + 18,
          ty - 10,
          tx + 54,
          ty - 14,
          "NON-HUMAN · " + targetDistCm.toFixed(1) + "cm 已过滤",
          "#d97706",
          "#fffbeb",
          "#b45309"
        );
      } else if (state.derived.distClose && state.pirDetected) {
        drawThermalCylinderTarget(ctx, tx, ty, nowSec, this.pointOffsets);
        drawCallout(
          ctx,
          tx + 16,
          ty - 18,
          tx + 52,
          ty - 22,
          "INTRUSION · " + targetDistCm.toFixed(1) + "cm",
          "#e03a24",
          "#e03a24",
          "#ffffff"
        );
      } else {
        /* 远距离安全回波点云与十字准星 */
        ctx.save();
        ctx.fillStyle = "rgba(20, 22, 25, 0.35)";
        for (var k = 0; k < 8; k++) {
          var kp = this.pointOffsets[k];
          ctx.beginPath();
          ctx.arc(tx + kp.dx * 14, ty + kp.dy * 6, 1.4, 0, Math.PI * 2);
          ctx.fill();
        }
        ctx.strokeStyle = "#141619";
        ctx.lineWidth = 1.2;
        ctx.beginPath();
        ctx.moveTo(tx - 8, ty); ctx.lineTo(tx + 8, ty);
        ctx.moveTo(tx, ty - 8); ctx.lineTo(tx, ty + 8);
        ctx.stroke();

        ctx.fillStyle = "#0d9468";
        ctx.beginPath();
        ctx.arc(tx, ty, 3.5, 0, Math.PI * 2);
        ctx.fill();
        ctx.restore();

        drawCallout(
          ctx,
          tx + 10,
          ty,
          tx + 44,
          ty,
          "TARGET " + targetDistCm.toFixed(1) + " cm",
          "#141619",
          "#ffffff",
          "#141619"
        );
      }
    } else {
      var statusTag = state.rangeStatus === "pending"
        ? "HC-SR04: WAITING FOR FRAME"
        : state.rangeStatus === "no_echo"
          ? "HC-SR04: NO ECHO"
          : "HC-SR04: OUT OF RANGE";
      drawCallout(
        ctx,
        cx,
        wallY + maxR * 0.45,
        cx + 30,
        wallY + maxR * 0.45,
        statusTag,
        state.rangeStatus === "pending" ? "#2563eb" : "#d97706",
        state.rangeStatus === "pending" ? "#eff6ff" : "#fffbeb",
        state.rangeStatus === "pending" ? "#2563eb" : "#b45309"
      );
    }

    /* 8. 蜂鸣器持续鸣笛声波 */
    if (state.derived.buzzerOn) {
      ctx.save();
      var bzX = hingeX - 24;
      var bzY = wallY - 19;
      for (var bIdx = 0; bIdx < 2; bIdx++) {
        var bp = (nowSec * 2.1 + bIdx * 0.5) % 1;
        ctx.strokeStyle = "rgba(217, 119, 6, " + (1 - bp) * 0.85 + ")";
        ctx.lineWidth = 1.6;
        ctx.beginPath();
        ctx.arc(bzX, bzY, 7 + bp * 20, 0, Math.PI * 2);
        ctx.stroke();
      }
      ctx.fillStyle = "#d97706";
      ctx.beginPath();
      ctx.arc(bzX, bzY, 4.5, 0, Math.PI * 2);
      ctx.fill();
      ctx.restore();
    }
  };

  window.Radar25DRenderer = Radar25DRenderer;
})();
