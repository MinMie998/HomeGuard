(function () {
  "use strict";

  var BAUD_RATE = 115200;
  var PROTOCOL_VERSION = 1;
  var SYNC_FIRST = 0xa5;
  var SYNC_SECOND = 0x5a;
  var HEADER_SIZE = 11;
  var FRAME_OVERHEAD = HEADER_SIZE + 2;
  var MAX_PAYLOAD_SIZE = 32;

  var Message = {
    Event: 0x01,
    Range: 0x02,
    Imu: 0x03,
    ImuBias: 0x04,
    TouchCalibration: 0x05,
    Security: 6, Card: 7
  };

  var DeviceEvent = {
    Boot: 1,
    BoardReady: 2,
    TickFailed: 3,
    LcdReady: 4,
    TouchReady: 5,
    TouchFailed: 6,
    ImuFound: 7,
    ImuZeroRequested: 8,
    ImuUnavailable: 9,
    ImuReadFailed: 10,
    ClockFailed: 11
  };

  var EVENT_NAMES = {
    1: "boot",
    2: "board_ready",
    3: "tick_failed",
    4: "lcd_ready",
    5: "touch_ready",
    6: "touch_failed",
    7: "imu_found",
    8: "imu_zero_requested",
    9: "imu_unavailable",
    10: "imu_read_failed",
    11: "clock_failed"
  };

  var PAYLOAD_SIZES = {
    1: 1,
    2: 3,
    3: 26,
    4: 12,
    5: 5, 6: 3, 7: 2
  };

  var RANGE_STATUSES = ["valid", "no_echo", "out_of_range"];
  var TOUCH_SOURCES = ["default", "measured"];

  function crc16CcittFalse(bytes) {
    var crc = 0xffff;
    for (var i = 0; i < bytes.length; i++) {
      crc ^= bytes[i] << 8;
      for (var bit = 0; bit < 8; bit++) {
        crc = ((crc << 1) ^ (crc & 0x8000 ? 0x1021 : 0)) & 0xffff;
      }
    }
    return crc;
  }

  function decodePayload(type, data) {
    if (type === Message.Event) {
      var code = data.getUint8(0);
      return {
        kind: "event",
        code: code,
        name: EVENT_NAMES[code] || "unknown"
      };
    }

    if (type === Message.Range) {
      var status = RANGE_STATUSES[data.getUint8(0)];
      if (status === undefined) return null;
      return {
        kind: "range",
        reading: {
          status: status,
          distanceMm: status === "valid" ? data.getUint16(1, true) : null
        }
      };
    }

    if (type === Message.Imu) {
      var flags = data.getUint8(0);
      var calibrationPercent = data.getUint8(1);
      if ((flags !== 0 && flags !== 1 && flags !== 3) || calibrationPercent > 100) {
        return null;
      }
      var calibrated = (flags & 1) !== 0;
      return {
        kind: "imu",
        reading: {
          calibrated: calibrated,
          calibrationPercent: calibrationPercent,
          stationary: calibrated ? (flags & 2) !== 0 : null,
          accelRaw: {
            x: data.getInt16(2, true),
            y: data.getInt16(4, true),
            z: data.getInt16(6, true)
          },
          gyroRaw: {
            x: data.getInt16(8, true),
            y: data.getInt16(10, true),
            z: data.getInt16(12, true)
          },
          anglesDeg: calibrated
            ? {
                roll: data.getInt32(14, true) / 10,
                pitch: data.getInt32(18, true) / 10,
                turn: data.getInt32(22, true) / 10
              }
            : null
        }
      };
    }

    if (type === Message.ImuBias) {
      return {
        kind: "imu_bias",
        biasMdps: {
          x: data.getInt32(0, true),
          y: data.getInt32(4, true),
          z: data.getInt32(8, true)
        }
      };
    }

    if (type === Message.Security) {
      const door = data.getUint8(0), flags = data.getUint8(1), seconds = data.getUint8(2);
      const doorState = (["unknown", "closed", "authorized", "forced"])[door];
      if (!doorState || flags > 31 || seconds > 4) return null;
      return { kind: "security", reading: {
        doorState, nearAlarm: !!(flags & 1), doorAlarm: !!(flags & 2),
        buzzerActive: !!(flags & 4), needsReference: !!(flags & 8),
        rfidOnline: !!(flags & 16), authorizationSeconds: seconds
      } };
    }
    if (type === Message.Card) {
      const source = data.getUint8(0), result = data.getUint8(1);
      if ((source !== 1 && source !== 2) || result > 5) return null;
      return { kind: "card", reading: { source: source === 1 ? "physical" : "hce", allowed: !!result,
        result: (["denied", "unknown", "granted", "no_reference", "not_closed", "alarm"])[result] } };
    }
    if (type === Message.TouchCalibration) {
      var source = TOUCH_SOURCES[data.getUint8(0)];
      if (source === undefined) return null;
      return {
        kind: "touch_calibration",
        calibration: {
          source: source,
          leftX: data.getUint16(1, true),
          rightX: data.getUint16(3, true)
        }
      };
    }

    return { kind: "unknown", type: type };
  }

  function FrameDecoder() {
    this.pending = new Uint8Array(0);
    this.badFrames = 0;
    this.discardedBytes = 0;
  }

  FrameDecoder.prototype.getDiagnostics = function () {
    return {
      badFrames: this.badFrames,
      discardedBytes: this.discardedBytes
    };
  };

  FrameDecoder.prototype.discardPartialFrame = function () {
    this.discardedBytes += this.pending.length;
    this.pending = new Uint8Array(0);
  };

  FrameDecoder.prototype.push = function (chunk) {
    var bytes = new Uint8Array(this.pending.length + chunk.length);
    bytes.set(this.pending);
    bytes.set(chunk, this.pending.length);
    var view = new DataView(bytes.buffer, bytes.byteOffset, bytes.byteLength);
    var frames = [];
    var offset = 0;

    while (offset < bytes.length) {
      var sync = bytes.indexOf(SYNC_FIRST, offset);
      if (sync === -1) {
        this.discardedBytes += bytes.length - offset;
        offset = bytes.length;
        break;
      }
      this.discardedBytes += sync - offset;
      offset = sync;

      if (bytes.length - offset < 2) break;
      if (bytes[offset + 1] !== SYNC_SECOND) {
        this.discardedBytes += 1;
        offset += 1;
        continue;
      }
      if (bytes.length - offset < HEADER_SIZE) break;

      var type = bytes[offset + 3];
      var length = bytes[offset + 4];
      var expectedSize = PAYLOAD_SIZES[type];
      var size = FRAME_OVERHEAD + length;
      var invalidHeader =
        bytes[offset + 2] !== PROTOCOL_VERSION ||
        length > MAX_PAYLOAD_SIZE ||
        (expectedSize !== undefined && length !== expectedSize);

      if (!invalidHeader && bytes.length - offset < size) break;

      var crcOffset = offset + HEADER_SIZE + length;
      if (
        invalidHeader ||
        view.getUint16(crcOffset, true) !== crc16CcittFalse(bytes.subarray(offset + 2, crcOffset))
      ) {
        this.badFrames += 1;
        this.discardedBytes += 1;
        offset += 1;
        continue;
      }

      var payload = decodePayload(type, new DataView(bytes.buffer, bytes.byteOffset + offset + HEADER_SIZE, length));
      if (payload === null) {
        this.badFrames += 1;
        this.discardedBytes += size;
      } else {
        payload.sequence = view.getUint16(offset + 5, true);
        payload.uptimeMs = view.getUint32(offset + 7, true);
        frames.push(payload);
      }
      offset += size;
    }

    this.pending = bytes.slice(offset);
    return frames;
  };

  function emptyDevice() {
    return {
      ready: null,
      lcdReady: null,
      touchReady: null,
      imuStatus: "unknown"
    };
  }

  function LocalTelemetryStore(source, port) {
    this.decoder = new FrameDecoder();
    this.listeners = [];
    this.data = {
      apiVersion: 1,
      protocolVersion: PROTOCOL_VERSION,
      revision: 0,
      connection: {
        source: source || "web_serial",
        port: port || null,
        connected: false,
        error: null
      },
      device: emptyDevice(),
      lastFrame: null,
      range: null,
      imu: null,
      imuBias: null,
      security: null, lastCard: null,
      touchCalibration: null,
      events: [],
      diagnostics: {
        frames: 0,
        unknownFrames: 0,
        badFrames: 0,
        discardedBytes: 0
      }
    };
  }

  LocalTelemetryStore.prototype.subscribe = function (listener) {
    this.listeners.push(listener);
    listener(this.data);
    var self = this;
    return function () {
      self.listeners = self.listeners.filter(function (fn) {
        return fn !== listener;
      });
    };
  };

  LocalTelemetryStore.prototype.publish = function () {
    this.data = Object.assign({}, this.data, { revision: this.data.revision + 1 });
    for (var i = 0; i < this.listeners.length; i++) {
      this.listeners[i](this.data);
    }
  };

  LocalTelemetryStore.prototype.resetMeasurements = function () {
    this.data = Object.assign({}, this.data, {
      device: emptyDevice(),
      lastFrame: null,
      range: null,
      imu: null,
      imuBias: null,
      security: null, lastCard: null,
      touchCalibration: null
    });
  };

  LocalTelemetryStore.prototype.setConnection = function (connected, error) {
    var err = error === undefined ? null : error;
    var before = this.data.connection;
    if (before.connected === connected && before.error === err) return;
    if (before.connected !== connected) {
      this.decoder.discardPartialFrame();
      this.resetMeasurements();
    }
    var stats = this.decoder.getDiagnostics();
    this.data = Object.assign({}, this.data, {
      connection: Object.assign({}, before, { connected: connected, error: err }),
      diagnostics: Object.assign({}, this.data.diagnostics, stats)
    });
    this.publish();
  };

  LocalTelemetryStore.prototype.applyEvent = function (code, name, stamp) {
    if (code === DeviceEvent.Boot) {
      this.resetMeasurements();
    }
    var device = Object.assign({}, this.data.device);
    var imu = this.data.imu;
    var imuBias = this.data.imuBias;

    if (code === DeviceEvent.BoardReady) {
      device.ready = true;
    } else if (code === DeviceEvent.TickFailed || code === DeviceEvent.ClockFailed) {
      device.ready = false;
    } else if (code === DeviceEvent.LcdReady) {
      device.lcdReady = true;
    } else if (code === DeviceEvent.TouchReady || code === DeviceEvent.TouchFailed) {
      device.touchReady = code === DeviceEvent.TouchReady;
    } else if (code === DeviceEvent.ImuFound || code === DeviceEvent.ImuZeroRequested) {
      device.imuStatus = "calibrating";
      imu = null;
      imuBias = null;
    } else if (code === DeviceEvent.ImuUnavailable || code === DeviceEvent.ImuReadFailed) {
      if (code === DeviceEvent.ImuUnavailable && device.imuStatus === "unavailable") return;
      device.imuStatus = "unavailable";
      imu = null;
      imuBias = null;
    }

    var nextEvents = this.data.events.slice(-31);
    nextEvents.push(Object.assign({ code: code, name: name }, stamp));
    this.data = Object.assign({}, this.data, {
      device: device,
      imu: imu,
      imuBias: imuBias,
      events: nextEvents
    });
  };

  LocalTelemetryStore.prototype.push = function (bytes) {
    var frames = this.decoder.push(bytes);
    var stats = this.decoder.getDiagnostics();
    var diag = this.data.diagnostics;
    if (frames.length === 0 && stats.badFrames === diag.badFrames && stats.discardedBytes === diag.discardedBytes) {
      return;
    }

    var receivedAt = new Date().toISOString();
    var unknown = 0;

    for (var i = 0; i < frames.length; i++) {
      var frame = frames[i];
      var stamp = {
        sequence: frame.sequence,
        uptimeMs: frame.uptimeMs,
        receivedAt: receivedAt
      };

      if (frame.kind === "event") {
        this.applyEvent(frame.code, frame.name, stamp);
      } else if (frame.kind === "range") {
        this.data = Object.assign({}, this.data, {
          range: Object.assign({}, frame.reading, stamp)
        });
      } else if (frame.kind === "imu") {
        this.data = Object.assign({}, this.data, {
          device: Object.assign({}, this.data.device, {
            imuStatus: frame.reading.calibrated ? "ready" : "calibrating"
          }),
          imu: Object.assign({}, frame.reading, stamp)
        });
      } else if (frame.kind === "imu_bias") {
        this.data = Object.assign({}, this.data, {
          imuBias: Object.assign({ biasMdps: frame.biasMdps }, stamp)
        });
      } else if (frame.kind === "touch_calibration") {
        this.data = Object.assign({}, this.data, {
          touchCalibration: Object.assign({}, frame.calibration, stamp)
        });
      } else if (frame.kind === "security") {
        this.data = { ...this.data, security: { ...frame.reading, ...stamp } };
      } else if (frame.kind === "card") {
        this.data = { ...this.data, lastCard: { ...frame.reading, ...stamp } };
      } else if (frame.kind === "unknown") {
        unknown += 1;
      }

      const security = this.data.security;
      if (security && ((frame.uptimeMs - security.uptimeMs) >>> 0) >= 1500) {
        this.data = { ...this.data, security: null };
      }
      const status = this.data.device.imuStatus;
      if (status === "calibrating" || status === "needs_reference") {
        this.data = { ...this.data, device: { ...this.data.device,
          imuStatus: this.data.security?.needsReference ? "needs_reference" : "calibrating" } };
      }
      this.data = Object.assign({}, this.data, { lastFrame: stamp });
    }

    this.data = Object.assign({}, this.data, {
      diagnostics: {
        frames: diag.frames + frames.length,
        unknownFrames: diag.unknownFrames + unknown,
        badFrames: stats.badFrames,
        discardedBytes: stats.discardedBytes
      }
    });
    this.publish();
  };

  function hasWebSerial() {
    return typeof navigator !== "undefined" && navigator.serial !== undefined;
  }

  function normalizeBaseUrl(rawUrl) {
    var trimmed = String(rawUrl || "http://127.0.0.1:8787").trim();
    return trimmed.replace(/\/+$/, "");
  }

  function connectBackendSSE(baseUrl, onSnapshot, onError) {
    var url = normalizeBaseUrl(baseUrl);
    var closed = false;
    /* SSE 首条消息就是完整快照。初始化和更新使用同一条有序连接。 */
    var eventSource = new EventSource(url + "/api/events");
    eventSource.addEventListener("telemetry", function (evt) {
      if (closed) return;
      try {
        var snapshot = JSON.parse(evt.data);
        onSnapshot(snapshot);
      } catch (parseErr) {
        if (onError) onError("SSE JSON 解析失败: " + String(parseErr));
      }
    });

    eventSource.onerror = function () {
      if (closed) return;
      if (onError) {
        var hint = window.location.protocol === "file:"
          ? "请用 start_ui.bat 启动，并把实际页面地址加入后端 --origin"
          : "请检查后端连接和跨域配置";
        onError("SSE 连接中断 (" + url + ")，" + hint);
      }
    };

    return {
      disconnect: function () {
        closed = true;
        if (eventSource) {
          eventSource.close();
          eventSource = null;
        }
      }
    };
  }

  function connectWebSerial(onSnapshot, onError) {
    if (!hasWebSerial()) {
      return Promise.reject(
        new Error("当前环境不可用 Web Serial API，请使用 Chrome/Edge 并通过 localhost 或 HTTPS 打开页面。")
      );
    }

    var store = new LocalTelemetryStore("web_serial", null);
    var unsubscribe = store.subscribe(onSnapshot);

    return navigator.serial
      .requestPort()
      .then(function (port) {
        return port
          .open({
            baudRate: BAUD_RATE,
            dataBits: 8,
            stopBits: 1,
            parity: "none",
            flowControl: "none"
          })
          .then(function () {
            if (!port.readable) {
              return port.close().then(function () {
                throw new Error("串口无可读数据流");
              });
            }

            var reader = port.readable.getReader();
            var requestedClose = false;
            var readError = null;
            store.setConnection(true);

            var reading = (function readLoop() {
              return reader
                .read()
                .then(function (result) {
                  if (requestedClose || result.done) return;
                  if (result.value) {
                    store.push(result.value);
                  }
                  return readLoop();
                })
                .catch(function (cause) {
                  if (!requestedClose) {
                    readError = String(cause);
                    if (onError) onError(readError);
                  }
                });
            })().finally(function () {
              try {
                reader.releaseLock();
              } catch (e) {
                /* ignore */
              }
              return port
                .close()
                .catch(function () {})
                .then(function () {
                  store.setConnection(false, readError);
                });
            });

            return {
              store: store,
              disconnect: function () {
                if (!requestedClose) {
                  requestedClose = true;
                  return reader
                    .cancel()
                    .catch(function () {})
                    .then(function () {
                      return reading;
                    })
                    .then(function () {
                      unsubscribe();
                    });
                }
                return reading.then(function () {
                  unsubscribe();
                });
              }
            };
          });
      });
  }

  /* 滑动时间窗接收帧率估算（帧/s） */
  function FrameRateTracker(windowMs) {
    this.windowMs = windowMs || 2000;
    this.samples = [];
  }

  FrameRateTracker.prototype.reset = function () {
    this.samples = [];
  };

  FrameRateTracker.prototype.record = function (totalFrames, nowMs) {
    if (typeof totalFrames !== "number") return 0;
    this.samples.push({ t: nowMs, frames: totalFrames });
    while (this.samples.length > 2 && nowMs - this.samples[0].t > this.windowMs) {
      this.samples.shift();
    }
    if (this.samples.length < 2) return 0;
    var first = this.samples[0];
    var last = this.samples[this.samples.length - 1];
    var dtSec = (last.t - first.t) / 1000;
    var df = last.frames - first.frames;
    if (dtSec <= 0.1 || df < 0) return 0;
    return df / dtSec;
  };

  window.HomeGuardTransport = {
    BAUD_RATE: BAUD_RATE,
    crc16CcittFalse: crc16CcittFalse,
    FrameDecoder: FrameDecoder,
    LocalTelemetryStore: LocalTelemetryStore,
    hasWebSerial: hasWebSerial,
    connectBackendSSE: connectBackendSSE,
    connectWebSerial: connectWebSerial,
    FrameRateTracker: FrameRateTracker
  };
})();
