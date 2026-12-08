(function () {
  "use strict";

  function attachHiDpiCanvas(canvas, minW, minH) {
    var metrics = { width: minW, height: minH, dpr: window.devicePixelRatio || 1 };
    function resize() {
      var rect = canvas.parentElement.getBoundingClientRect();
      metrics.width = Math.max(minW, rect.width);
      metrics.height = Math.max(minH, rect.height);
      metrics.dpr = window.devicePixelRatio || 1;
      canvas.width = Math.round(metrics.width * metrics.dpr);
      canvas.height = Math.round(metrics.height * metrics.dpr);
    }
    if (typeof ResizeObserver !== "undefined") {
      var ro = new ResizeObserver(resize);
      ro.observe(canvas.parentElement);
    }
    window.addEventListener("resize", resize);
    resize();
    return metrics;
  }

  function ChartsRenderer(distCanvas, scopeCanvas, legendEl) {
    this.distCanvas = distCanvas;
    this.distCtx = distCanvas.getContext("2d");
    this.distBox = attachHiDpiCanvas(distCanvas, 180, 52);

    this.scopeCanvas = scopeCanvas;
    this.scopeCtx = scopeCanvas.getContext("2d");
    this.scopeBox = attachHiDpiCanvas(scopeCanvas, 180, 74);
    this.legendEl = legendEl;
    this._lastTab = null;
  }

  ChartsRenderer.prototype.renderDistance = function (state) {
    var ctx = this.distCtx;
    var w = this.distBox.width;
    var h = this.distBox.height;
    var data = state.history.distanceCm;
    var thresh = state.thresholds.intrusionCm;
    var maxY = Math.max(120, thresh + 40);

    ctx.setTransform(this.distBox.dpr, 0, 0, this.distBox.dpr, 0, 0);
    ctx.clearRect(0, 0, w, h);

    var padT = 8;
    var padB = 8;
    var plotH = Math.max(20, h - padT - padB);

    function yOf(cm) {
      var clamped = Math.max(0, Math.min(cm, maxY));
      return padT + plotH * (1 - clamped / maxY);
    }

    /* 浅色工程图纸网格线 */
    ctx.strokeStyle = "#e4e6e0";
    ctx.lineWidth = 1;
    [30, 60, 90].forEach(function (v) {
      if (v < maxY) {
        var yy = yOf(v);
        ctx.beginPath();
        ctx.moveTo(0, yy);
        ctx.lineTo(w, yy);
        ctx.stroke();
      }
    });

    /* 朱红阈值线 */
    var yThresh = yOf(thresh);
    ctx.strokeStyle = "rgba(224, 58, 36, 0.72)";
    ctx.lineWidth = 1.1;
    ctx.setLineDash([4, 3]);
    ctx.beginPath();
    ctx.moveTo(0, yThresh);
    ctx.lineTo(w, yThresh);
    ctx.stroke();
    ctx.setLineDash([]);

    if (data.length < 2) return;

    var stepX = w / (data.length - 1);
    var latest = data[data.length - 1];
    var isClose = latest !== null && latest <= thresh;
    var lineColor = isClose ? "#e03a24" : "#141619";

    /* 面积微润填充 */
    ctx.beginPath();
    var started = false;
    var lastValidX = 0;
    var lastValidY = h;
    for (var i = 0; i < data.length; i++) {
      var val = data[i];
      if (val === null) continue;
      var x = i * stepX;
      var y = yOf(val);
      if (!started) {
        ctx.moveTo(x, h);
        ctx.lineTo(x, y);
        started = true;
      } else {
        ctx.lineTo(x, y);
      }
      lastValidX = x;
      lastValidY = y;
    }
    if (started) {
      ctx.lineTo(lastValidX, h);
      ctx.closePath();
      var grad = ctx.createLinearGradient(0, padT, 0, h);
      grad.addColorStop(0, isClose ? "rgba(224, 58, 36, 0.16)" : "rgba(20, 22, 25, 0.08)");
      grad.addColorStop(1, "rgba(246, 247, 244, 0)");
      ctx.fillStyle = grad;
      ctx.fill();
    }

    /* 主折线 */
    ctx.strokeStyle = lineColor;
    ctx.lineWidth = 1.6;
    ctx.beginPath();
    started = false;
    for (var j = 0; j < data.length; j++) {
      var v2 = data[j];
      if (v2 === null) {
        started = false;
        continue;
      }
      var x2 = j * stepX;
      var y2 = yOf(v2);
      if (!started) {
        ctx.moveTo(x2, y2);
        started = true;
      } else {
        ctx.lineTo(x2, y2);
      }
    }
    ctx.stroke();

    if (latest !== null) {
      ctx.fillStyle = lineColor;
      ctx.beginPath();
      ctx.arc(lastValidX, lastValidY, 2.8, 0, Math.PI * 2);
      ctx.fill();
    }
  };

  ChartsRenderer.prototype.updateLegend = function (tab) {
    if (this._lastTab === tab || !this.legendEl) return;
    this._lastTab = tab;

    var items;
    if (tab === "turn") {
      items = [
        { name: "Turn 开门角 (°)", color: "#141619" },
        { name: "破门阈值 (±°)", color: "#e03a24" }
      ];
    } else if (tab === "accel") {
      items = [
        { name: "Ax (g)", color: "#141619" },
        { name: "Ay (g)", color: "#0d9468" },
        { name: "Az (g)", color: "#2563eb" }
      ];
    } else {
      items = [
        { name: "Gx (°/s)", color: "#141619" },
        { name: "Gy (°/s)", color: "#d97706" },
        { name: "Gz (°/s)", color: "#2563eb" }
      ];
    }

    this.legendEl.innerHTML = items
      .map(function (it) {
        return (
          '<span class="legend-item">' +
          '<i class="legend-swatch" style="background:' + it.color + '"></i>' +
          it.name +
          "</span>"
        );
      })
      .join("");
  };

  ChartsRenderer.prototype.renderScope = function (state) {
    var tab = state.scopeTab || "turn";
    this.updateLegend(tab);

    var ctx = this.scopeCtx;
    var w = this.scopeBox.width;
    var h = this.scopeBox.height;

    ctx.setTransform(this.scopeBox.dpr, 0, 0, this.scopeBox.dpr, 0, 0);
    ctx.clearRect(0, 0, w, h);

    var padT = 8;
    var padB = 8;
    var midY = h * 0.5;
    var halfH = (h - padT - padB) * 0.5;

    /* 示波器精密图纸网格 */
    ctx.strokeStyle = "#e4e6e0";
    ctx.lineWidth = 1;
    [0.25, 0.5, 0.75].forEach(function (f) {
      var gy = h * f;
      ctx.beginPath();
      ctx.moveTo(0, gy);
      ctx.lineTo(w, gy);
      ctx.stroke();
    });
    for (var vx = w * 0.25; vx < w; vx += w * 0.25) {
      ctx.beginPath();
      ctx.moveTo(vx, 0);
      ctx.lineTo(vx, h);
      ctx.stroke();
    }

    function drawSeries(arr, rangeAbs, color, lineWidth) {
      if (!arr || arr.length < 2) return;
      var stepX = w / (arr.length - 1);
      ctx.strokeStyle = color;
      ctx.lineWidth = lineWidth || 1.5;
      ctx.beginPath();
      for (var i = 0; i < arr.length; i++) {
        var norm = Math.max(-1, Math.min(1, arr[i] / rangeAbs));
        var x = i * stepX;
        var y = midY - norm * halfH;
        if (i === 0) ctx.moveTo(x, y);
        else ctx.lineTo(x, y);
      }
      ctx.stroke();
    }

    if (tab === "turn") {
      var maxDeg = 75;
      var th = state.thresholds.doorOpenDeg;
      var thNorm = Math.min(1, th / maxDeg);
      ctx.strokeStyle = "rgba(224, 58, 36, 0.65)";
      ctx.setLineDash([4, 3]);
      ctx.lineWidth = 1.1;
      [midY - thNorm * halfH, midY + thNorm * halfH].forEach(function (ly) {
        ctx.beginPath();
        ctx.moveTo(0, ly);
        ctx.lineTo(w, ly);
        ctx.stroke();
      });
      ctx.setLineDash([]);

      var turnColor = state.derived.doorState === "forced_open"
        ? "#e03a24"
        : state.derived.doorState === "legal_open"
          ? "#0d9468"
          : "#141619";
      drawSeries(state.history.turnDeg, maxDeg, turnColor, 1.8);
    } else if (tab === "accel") {
      drawSeries(state.history.ax, 2.0, "#141619", 1.4);
      drawSeries(state.history.ay, 2.0, "#0d9468", 1.4);
      drawSeries(state.history.az, 2.0, "#2563eb", 1.4);
    } else {
      drawSeries(state.history.gx, 120, "#141619", 1.4);
      drawSeries(state.history.gy, 120, "#d97706", 1.4);
      drawSeries(state.history.gz, 120, "#2563eb", 1.4);
    }
  };

  window.ChartsRenderer = ChartsRenderer;
})();
