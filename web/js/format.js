// Pure formatting and status helpers. No DOM access, so the unit tests can run them in Node.
const Format = (() => {
  const clamp = (value, min = 0, max = 1) => Math.min(max, Math.max(min, value));
  const isNumber = (value) => typeof value === "number" && isFinite(value);

  function unitSymbol(unit) {
    return unit === "fahrenheit" ? "°F" : "°C";
  }

  function number(value) {
    return isNumber(value) ? value.toFixed(1) : "–";
  }

  function temperature(value, unit) {
    return isNumber(value) ? value.toFixed(1) + unitSymbol(unit) : "–";
  }

  function signal(rssi, connected) {
    if (!connected) return { bars: 0, label: "Hotspot", hotspot: true };
    let bars = 0;
    if (rssi >= -55) bars = 4;
    else if (rssi >= -67) bars = 3;
    else if (rssi >= -75) bars = 2;
    else if (rssi >= -85) bars = 1;
    const label = bars >= 3 ? "Good" : bars === 2 ? "Fair" : "Weak";
    return { bars, label, hotspot: false };
  }

  function battery(percentage) {
    const pct = Math.round(clamp(Number(percentage) || 0, 0, 100));
    const level = pct > 50 ? "good" : pct >= 20 ? "warn" : "bad";
    return { pct, level };
  }

  // "82 %, charging, 3.95 V" - millivolts is omitted when 0 (fuel gauge read failed)
  function batteryDiagnostics(percentage, charging, millivolts) {
    const pct = Math.round(clamp(Number(percentage) || 0, 0, 100));
    const parts = [pct + " %"];
    if (charging) parts.push("charging");
    if (isNumber(millivolts) && millivolts > 0) parts.push((millivolts / 1000).toFixed(2) + " V");
    return parts.join(", ");
  }

  // The firmware reports -1 when it can't work out a current; the other two values tell why
  function offDrain(drainUa, hours, dropMah) {
    if (!isNumber(drainUa) || !isNumber(hours) || hours <= 0) return "not measured yet";
    if (hours < 1) return "unknown — off for " + hours.toFixed(1) + " h, needs ≥ 1 h";
    if (drainUa < 0) {
      const after = " after " + hours.toFixed(1) + " h off";
      if (isNumber(dropMah) && dropMah < 0) {
        return "not measurable — gauge reads " + -dropMah + " mAh more" + after + " (charged, or drain too small)";
      }
      return "unknown — charging when switched on" + after;
    }
    const current = drainUa >= 1000 ? (drainUa / 1000).toFixed(1) + " mA" : Math.round(drainUa) + " µA";
    const rating = drainUa < 150 ? "good" : drainUa <= 1000 ? "elevated" : "check hardware";
    return current + " over " + hours.toFixed(1) + " h — " + rating +
      (hours < 12 ? " (needs ≥ 12 h off to be meaningful)" : "");
  }

  const RESET_REASON_LABELS = {
    power_on: "Power on",
    software: "After an update or restart",
    panic: "Crash (panic)",
    interrupt_watchdog: "Watchdog",
    task_watchdog: "Watchdog",
    watchdog: "Watchdog",
    deep_sleep_wake: "Woken with the button",
    brownout: "Low power (brownout)",
    external: "Reset button",
  };

  function resetReasonText(code) {
    return RESET_REASON_LABELS[code] || "Unknown";
  }

  const OFF_REASON_LABELS = {
    button: "With the button",
    factory_reset: "Factory reset",
    update: "Firmware update",
    low_battery: "Battery empty",
    idle: "Idle auto-off",
  };

  function offReasonText(code) {
    return OFF_REASON_LABELS[code] || "Unknown";
  }

  // A minimum above 0 means range mode, a target above 0 without a minimum means target mode
  function alarmMode(probe) {
    if (!(probe.target_temperature > 0)) return "off";
    return probe.minimum_temperature > 0 ? "range" : "target";
  }

  function probeStatus(probe) {
    const t = probe.temperature;
    const target = probe.target_temperature;
    const mode = alarmMode(probe);

    if (mode === "off") return { kind: "none", text: "", progress: null };
    if (mode === "range") {
      if (t < probe.minimum_temperature) return { kind: "low", text: "Too low", progress: clamp(t / target) };
      if (t > target) return { kind: "high", text: "Too high", progress: 1 };
      return { kind: "in-range", text: "In range", progress: 1 };
    }
    if (t >= target) return { kind: "ready", text: "Ready", progress: 1 };
    return { kind: "to-go", text: "+" + (target - t).toFixed(1) + "° to go", progress: clamp(t / target) };
  }

  function alarmLabel(probe) {
    const mode = alarmMode(probe);
    if (mode === "target") return "→ " + Math.round(probe.target_temperature) + "°";
    if (mode === "range") return Math.round(probe.minimum_temperature) + "–" + Math.round(probe.target_temperature) + "°";
    return "";
  }

  function duration(seconds) {
    if (!(seconds > 0)) return "";
    if (seconds < 60) return "<1m";
    const hours = Math.floor(seconds / 3600);
    const minutes = Math.floor((seconds % 3600) / 60);
    return hours > 0 ? hours + "h " + minutes + "m" : minutes + "m";
  }

  // How long ago something happened, for the graph's start label. "now" under a minute.
  function ago(seconds) {
    if (seconds < 60) return "now";
    return duration(seconds) + " ago";
  }

  // Time until the target from the grill's eta_seconds. "" when the grill doesn't know (-1).
  function eta(seconds) {
    if (!(seconds >= 0)) return "";
    if (seconds < 60) return "ready in <1m";
    const minutes = Math.round(seconds / 60);
    const hours = Math.floor(minutes / 60);
    return "ready in ~" + (hours > 0 ? hours + "h " + (minutes % 60) + "m" : minutes + "m");
  }

  function emptySockets(ids) {
    if (ids.length === 0) return "";
    const sorted = [...ids].sort((a, b) => a - b);
    const parts = [];
    let start = sorted[0];
    let previous = sorted[0];
    for (const id of sorted.slice(1).concat([null])) {
      if (id === previous + 1) { previous = id; continue; }
      parts.push(start === previous ? String(start) : start + "–" + previous);
      start = previous = id;
    }
    return (ids.length === 1 ? "Socket " : "Sockets ") + parts.join(", ") + " empty";
  }

  function changedFields(original, current) {
    const changed = {};
    for (const key of Object.keys(current)) {
      if (original[key] !== current[key]) changed[key] = current[key];
    }
    return changed;
  }

  return { unitSymbol, number, temperature, signal, battery, batteryDiagnostics, resetReasonText,
           offReasonText, offDrain, alarmMode, probeStatus, alarmLabel, duration, ago, eta, emptySockets, changedFields };
})();

if (typeof module === "object" && module.exports) module.exports = Format;
