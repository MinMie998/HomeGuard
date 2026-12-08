(function () {
  "use strict";

  function Imu3DRenderer(canvas) {
    this.canvas = canvas;
    this.ctx = canvas.getContext("2d");
    this.width = 280;
    this.height = 190;
    this.dpr = window.devicePixelRatio || 1;
    this.camYaw = 0.56;
    this.camPitch = 0.34;
    this.dragging = false;
    this.lastPtrX = 0;
    this.lastPtrY = 0;

    var self = this;
    function resize() {
      var rect = canvas.parentElement.getBoundingClientRect();
      self.width = Math.max(180, rect.width);
      self.height = Math.max(140, rect.height);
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

    canvas.addEventListener("pointerdown", function (e) {
      self.dragging = true;
      self.lastPtrX = e.clientX;
      self.lastPtrY = e.clientY;
      canvas.setPointerCapture(e.pointerId);
    });

    canvas.addEventListener("pointermove", function (e) {
      if (!self.dragging) return;
      var dx = e.clientX - self.lastPtrX;
      var dy = e.clientY - self.lastPtrY;
      self.lastPtrX = e.clientX;
      self.lastPtrY = e.clientY;
      self.camYaw += dx * 0.012;
      self.camPitch = Math.max(-1.05, Math.min(1.15, self.camPitch + dy * 0.012));
    });

    canvas.addEventListener("pointerup", function () {
      self.dragging = false;
    });
    canvas.addEventListener("pointercancel", function () {
      self.dragging = false;
    });
    canvas.addEventListener("dblclick", function () {
      self.camYaw = 0.56;
      self.camPitch = 0.34;
    });
  }

  function rotX(v, a) {
    var c = Math.cos(a), s = Math.sin(a);
    return [v[0], v[1] * c - v[2] * s, v[1] * s + v[2] * c];
  }

  function rotY(v, a) {
    var c = Math.cos(a), s = Math.sin(a);
    return [v[0] * c + v[2] * s, v[1], -v[0] * s + v[2] * c];
  }

  function rotZ(v, a) {
    var c = Math.cos(a), s = Math.sin(a);
    return [v[0] * c - v[1] * s, v[0] * s + v[1] * c, v[2]];
  }

  function degToRad(d) {
    return (d * Math.PI) / 180;
  }

  Imu3DRenderer.prototype.render = function (state, nowMs) {
    var ctx = this.ctx;
    var w = this.width;
    var h = this.height;
    var imu = state.imu;
    var isForced = state.derived.doorState === "forced_open";
    var isLegal = state.derived.doorState === "legal_open";

    ctx.setTransform(this.dpr, 0, 0, this.dpr, 0, 0);
    ctx.clearRect(0, 0, w, h);

    var cx = w * 0.5;
    var cy = h * 0.52;
    var scale = Math.min(w, h) * 1.15;
    var camDist = 4.1;
    var camYaw = this.camYaw;
    var camPitch = this.camPitch;

    function toCamera(v) {
      var p = rotY(v, camYaw);
      p = rotX(p, camPitch);
      return p;
    }

    function project(vCam) {
      var z = camDist + vCam[2];
      var f = scale / Math.max(0.6, z);
      return [cx + vCam[0] * f, cy - vCam[1] * f, z];
    }

    /* 1. 浅色工作室地面网格 */
    ctx.save();
    ctx.strokeStyle = "rgba(20, 22, 25, 0.08)";
    ctx.lineWidth = 1;
    var gY = -0.84;
    var gSpan = 1.35;
    var gStep = 0.45;
    for (var i = -gSpan; i <= gSpan + 0.001; i += gStep) {
      var p1 = project(toCamera([i, gY, -gSpan]));
      var p2 = project(toCamera([i, gY, gSpan]));
      ctx.beginPath();
      ctx.moveTo(p1[0], p1[1]);
      ctx.lineTo(p2[0], p2[1]);
      ctx.stroke();

      var p3 = project(toCamera([-gSpan, gY, i]));
      var p4 = project(toCamera([gSpan, gY, i]));
      ctx.beginPath();
      ctx.moveTo(p3[0], p3[1]);
      ctx.lineTo(p4[0], p4[1]);
      ctx.stroke();
    }
    ctx.restore();

    /* 2. 固定基准门框参考虚线（对比出真实偏转角） */
    var hx = 0.54;
    var hy = 0.78;
    var hz = 0.065;
    var framePts = [
      [-hx - 0.04, gY, 0],
      [-hx - 0.04, hy + 0.04, 0],
      [hx + 0.04, hy + 0.04, 0],
      [hx + 0.04, gY, 0]
    ].map(function (pt) {
      return project(toCamera(pt));
    });

    ctx.save();
    ctx.strokeStyle = "rgba(20, 22, 25, 0.24)";
    ctx.setLineDash([4, 3]);
    ctx.lineWidth = 1.2;
    ctx.beginPath();
    ctx.moveTo(framePts[0][0], framePts[0][1]);
    ctx.lineTo(framePts[1][0], framePts[1][1]);
    ctx.lineTo(framePts[2][0], framePts[2][1]);
    ctx.lineTo(framePts[3][0], framePts[3][1]);
    ctx.stroke();
    ctx.setLineDash([]);
    ctx.restore();

    /* 3. 门体旋转变换 */
    var rollR = degToRad(imu.rollDeg);
    var pitchR = degToRad(imu.pitchDeg);
    var turnR = degToRad(imu.turnDeg);
    var jitter = isForced ? Math.sin(nowMs * 0.06) * 0.032 : 0;

    function transformBody(v) {
      var p = rotZ(v, rollR + jitter);
      p = rotX(p, pitchR);
      p = rotY(p, -turnR);
      return toCamera(p);
    }

    /* 门扇地面接触阴影 */
    var shadowCorners = [
      [-hx, -hy, -hz],
      [hx, -hy, -hz],
      [hx, -hy, hz],
      [-hx, -hy, hz]
    ].map(function (v) {
      var p = rotZ(v, rollR);
      p = rotX(p, pitchR);
      p = rotY(p, -turnR);
      return project(toCamera([p[0], gY, p[2]]));
    });
    ctx.save();
    ctx.fillStyle = "rgba(20, 22, 25, 0.13)";
    ctx.beginPath();
    ctx.moveTo(shadowCorners[0][0], shadowCorners[0][1]);
    for (var sc = 1; sc < 4; sc++) {
      ctx.lineTo(shadowCorners[sc][0], shadowCorners[sc][1]);
    }
    ctx.closePath();
    ctx.fill();
    ctx.restore();

    /* 门体实体六面体 */
    var vertsLocal = [
      [-hx, -hy, -hz],
      [ hx, -hy, -hz],
      [ hx,  hy, -hz],
      [-hx,  hy, -hz],
      [-hx, -hy,  hz],
      [ hx, -hy,  hz],
      [ hx,  hy,  hz],
      [-hx,  hy,  hz]
    ];
    var vertsCam = vertsLocal.map(transformBody);
    var verts2d = vertsCam.map(project);

    var faces = [
      { idx: [4, 5, 6, 7], label: "front" },
      { idx: [1, 0, 3, 2], label: "back" },
      { idx: [0, 4, 7, 3], label: "left" },
      { idx: [5, 1, 2, 6], label: "right" },
      { idx: [3, 7, 6, 2], label: "top" },
      { idx: [0, 1, 5, 4], label: "bottom" }
    ];

    faces.sort(function (a, b) {
      var za = 0, zb = 0, k;
      for (k = 0; k < 4; k++) {
        za += vertsCam[a.idx[k]][2];
        zb += vertsCam[b.idx[k]][2];
      }
      return zb - za;
    });

    var edgeColor = isForced ? "#e03a24" : isLegal ? "#0d9468" : "#272b33";

    ctx.save();
    for (var fIdx = 0; fIdx < faces.length; fIdx++) {
      var f = faces[fIdx];
      var a = vertsCam[f.idx[0]];
      var b = vertsCam[f.idx[1]];
      var c = vertsCam[f.idx[2]];

      var u = [b[0] - a[0], b[1] - a[1], b[2] - a[2]];
      var v = [c[0] - a[0], c[1] - a[1], c[2] - a[2]];
      var nx = u[1] * v[2] - u[2] * v[1];
      var ny = u[2] * v[0] - u[0] * v[2];
      var nz = u[0] * v[1] - u[1] * v[0];
      var nLen = Math.hypot(nx, ny, nz) || 1;
      var light = Math.max(0.25, Math.min(1, (-nx * 0.35 + ny * 0.55 - nz * 0.72) / nLen));

      if (isForced) {
        var r = Math.round(232 + light * 22);
        var g = Math.round(188 + light * 32);
        var bl = Math.round(184 + light * 32);
        ctx.fillStyle = "rgba(" + r + "," + g + "," + bl + ",0.92)";
      } else if (isLegal) {
        ctx.fillStyle = "rgba(" + Math.round(215 + light * 28) + "," + Math.round(240 + light * 14) + "," + Math.round(230 + light * 20) + ",0.92)";
      } else {
        var shade = Math.round(214 + light * 40);
        ctx.fillStyle = "rgba(" + shade + "," + (shade + 1) + "," + (shade - 2) + ",0.95)";
      }

      ctx.beginPath();
      ctx.moveTo(verts2d[f.idx[0]][0], verts2d[f.idx[0]][1]);
      for (var pIdx = 1; pIdx < 4; pIdx++) {
        ctx.lineTo(verts2d[f.idx[pIdx]][0], verts2d[f.idx[pIdx]][1]);
      }
      ctx.closePath();
      ctx.fill();

      ctx.strokeStyle = edgeColor;
      ctx.lineWidth = f.label === "front" ? 1.5 : 1.0;
      ctx.stroke();
    }

    /* 门把手装饰点 */
    var handle2d = project(transformBody([hx * 0.72, 0, hz + 0.02]));
    ctx.fillStyle = isForced ? "#e03a24" : isLegal ? "#0d9468" : "#141619";
    ctx.beginPath();
    ctx.arc(handle2d[0], handle2d[1], 3.3, 0, Math.PI * 2);
    ctx.fill();

    /* 4. 左下角紧凑姿态方向仪（不遮挡门体） */
    var gx = 32;
    var gy = h - 28;
    var triadScale = 18;
    function projectTriad(vec) {
      var p = rotZ(vec, rollR);
      p = rotX(p, pitchR);
      p = rotY(p, -turnR);
      p = toCamera(p);
      return [gx + p[0] * triadScale, gy - p[1] * triadScale];
    }

    var triadAxes = [
      { v: [1, 0, 0], c: "#e03a24", l: "X" },
      { v: [0, 1, 0], c: "#0d9468", l: "Y" },
      { v: [0, 0, 1], c: "#2563eb", l: "Z" }
    ];
    ctx.font = '700 8.5px "SF Mono", Consolas, monospace';
    ctx.textAlign = "center";
    ctx.textBaseline = "middle";
    for (var t = 0; t < triadAxes.length; t++) {
      var tip = projectTriad(triadAxes[t].v);
      ctx.strokeStyle = triadAxes[t].c;
      ctx.lineWidth = 1.4;
      ctx.beginPath();
      ctx.moveTo(gx, gy);
      ctx.lineTo(tip[0], tip[1]);
      ctx.stroke();
      ctx.fillStyle = triadAxes[t].c;
      ctx.fillText(triadAxes[t].l, tip[0] + (tip[0] - gx) * 0.25, tip[1] + (tip[1] - gy) * 0.25);
    }

    /* 5. 零偏校准扫描环 / 掉线提示 */
    if (imu.unavailable) {
      ctx.fillStyle = "rgba(224, 58, 36, 0.9)";
      ctx.font = '700 11px "SF Mono", Consolas, sans-serif';
      ctx.textAlign = "center";
      ctx.textBaseline = "middle";
      ctx.fillText("MPU6050 UNAVAILABLE (0x68)", cx, cy);
    } else if (!imu.ready) {
      var calPct = imu.calPercent / 100;
      ctx.strokeStyle = "#2563eb";
      ctx.lineWidth = 2.6;
      ctx.beginPath();
      ctx.arc(cx, cy, Math.min(w, h) * 0.36, -Math.PI / 2, -Math.PI / 2 + Math.PI * 2 * calPct);
      ctx.stroke();
    }

    ctx.restore();
  };

  window.Imu3DRenderer = Imu3DRenderer;
})();
