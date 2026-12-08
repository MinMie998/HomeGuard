(function () {
  "use strict";

  var ctx = null;
  var enabled = false;

  function ensureContext() {
    if (!enabled) return null;
    if (!ctx) {
      var AudioCtx = window.AudioContext || window.webkitAudioContext;
      if (!AudioCtx) return null;
      ctx = new AudioCtx();
    }
    if (ctx.state === "suspended") {
      ctx.resume();
    }
    return ctx;
  }

  function tone(freq, duration, type, gainVal, delaySec) {
    var audio = ensureContext();
    if (!audio) return;
    var startAt = audio.currentTime + (delaySec || 0);
    var osc = audio.createOscillator();
    var gain = audio.createGain();
    osc.type = type || "sine";
    osc.frequency.setValueAtTime(freq, startAt);

    gain.gain.setValueAtTime(0.0001, startAt);
    gain.gain.exponentialRampToValueAtTime(gainVal || 0.08, startAt + 0.015);
    gain.gain.exponentialRampToValueAtTime(0.0001, startAt + duration);

    osc.connect(gain);
    gain.connect(audio.destination);
    osc.start(startAt);
    osc.stop(startAt + duration + 0.02);
  }

  function setEnabled(next) {
    enabled = Boolean(next);
    if (enabled) {
      ensureContext();
      tone(660, 0.09, "triangle", 0.05, 0);
    }
    return enabled;
  }

  function isEnabled() {
    return enabled;
  }

  function playRfidValid() {
    tone(784, 0.1, "sine", 0.07, 0);
    tone(1046.5, 0.16, "sine", 0.08, 0.09);
  }

  function playRfidInvalid() {
    tone(220, 0.14, "sawtooth", 0.06, 0);
    tone(185, 0.18, "sawtooth", 0.06, 0.15);
  }

  function playIntrusion() {
    tone(587, 0.14, "triangle", 0.07, 0);
    tone(440, 0.18, "triangle", 0.07, 0.16);
  }

  function playForcedEntry() {
    tone(880, 0.16, "square", 0.05, 0);
    tone(660, 0.16, "square", 0.05, 0.18);
    tone(880, 0.18, "square", 0.055, 0.36);
  }

  window.SoundFX = {
    setEnabled: setEnabled,
    isEnabled: isEnabled,
    playRfidValid: playRfidValid,
    playRfidInvalid: playRfidInvalid,
    playIntrusion: playIntrusion,
    playForcedEntry: playForcedEntry
  };
})();
