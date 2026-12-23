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
  // The gauge counts whole mAh, so 10 h off resolves about 100 µA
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
      (hours < 10 ? " (needs ≥ 10 h off to be meaningful)" : "");
  }

  // Free heap, its largest block and the lowest free heap since the start, in bytes. A secure
  // connection needs about 40 KB free with a 17 KB block.
  function memoryText(free, largest, lowest) {
    if (!isNumber(free) || !isNumber(largest)) return "";
    const kb = (bytes) => Math.floor(bytes / 1024) + " KB";
    const parts = [kb(free) + " free", "largest block " + kb(largest)];
    if (isNumber(lowest)) parts.push("lowest " + kb(lowest));
    return parts.join(", ");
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

  // The About page's "Last start": whether the grill carried on a cook after a restart, and how long
  // it was off (resumed_off_s: -1 not resumed, -2 the time off is unknown, else seconds)
  function resumeText(seconds) {
    if (!(seconds >= -2) || seconds === -1) return "";
    if (seconds === -2) return "Carried on the cook";
    const minutes = Math.round(seconds / 60);
    const off = minutes >= 60 ? Math.floor(minutes / 60) + " h " + (minutes % 60) + " min" : minutes + " min";
    return "Carried on the cook, off for " + off;
  }

  // A minimum above 0 means range mode, a target above 0 without a minimum means target mode
  function alarmMode(probe) {
    if (!(probe.target_temperature > 0)) return "off";
    return probe.minimum_temperature > 0 ? "range" : "target";
  }

  // Where a new range starts when none is saved: a band under the target, 10 degrees C or 18 F
  function rangeStart(target, unit) {
    return Math.max(1, Math.round(target - (unit === "fahrenheit" ? 18 : 10)));
  }

  function probeStatus(probe) {
    const t = probe.temperature;
    const target = probe.target_temperature;
    const mode = alarmMode(probe);

    if (mode === "off") return { kind: "none", text: "", progress: null };
    if (mode === "range") {
      if (t < probe.minimum_temperature && probe.lid_open) return { kind: "lid", text: "Lid open", progress: clamp(t / target) };
      if (t < probe.minimum_temperature) return { kind: "low", text: "Too low", progress: clamp(t / target) };
      if (t > target) return { kind: "high", text: "Too high", progress: 1 };
      return { kind: "in-range", text: "In range", progress: 1 };
    }
    if (t >= target) return { kind: "ready", text: "Ready", progress: 1 };
    return { kind: "to-go", text: (target - t).toFixed(1) + "° to go", progress: clamp(t / target) };
  }

  function alarmLabel(probe) {
    const mode = alarmMode(probe);
    if (mode === "target") return "→ " + Math.round(probe.target_temperature) + "°";
    if (mode === "range") return Math.round(probe.minimum_temperature) + "–" + Math.round(probe.target_temperature) + "°";
    return "";
  }

  // The clock time the target is reached, "18:05", for the end of the forecast
  function readyAt(etaSeconds, nowMs = Date.now(), locale) {
    if (!(etaSeconds > 0)) return "";
    return clock(nowMs + etaSeconds * 1000, locale);
  }

  // In the phone's own style: "6:05 PM" or "18:05"
  function clock(ms, locale) {
    return new Date(ms).toLocaleTimeString(locale || [], { hour: "numeric", minute: "2-digit" });
  }

  // The offline bar: how old the readings on screen are, or just the problem before the first answer
  function offlineText(lastReadingMs, restarting, locale) {
    if (restarting) return "The grill is restarting…";
    return "Can't reach the grill" + (lastReadingMs ? ". Last reading " + clock(lastReadingMs, locale) : "");
  }

  // One lost poll is normal on weak WiFi, so two in a row; but with nothing on screen yet, one is enough
  function isOffline(failures, answeredBefore) {
    return failures >= (answeredBefore ? 2 : 1);
  }

  // Whether the app should send its clock: the grill says it doesn't know the time, and the last try
  // was 30 seconds ago
  function clockDue(known, sentAt, now) {
    return known === false && now - sentAt >= 30000;
  }

  // A restart the user asked for (firmware install, applied network settings) lasts until this deadline
  function restartExpected(untilMs, nowMs) {
    return nowMs < untilMs;
  }

  // What goes where the time to target is shown: "ready in ~1h 20m", "In the stall · ready in ..." or ""
  function progressNote(probe) {
    const ready = eta(probe.eta_seconds, probe.eta_rough);
    if (probe.stalled) return "In the stall" + (ready ? " · " + ready : "");
    return ready;
  }

  // What the alarm dialog says about one alarming probe: { title, detail }
  function alarmMessage(probe, unit) {
    const now = temperature(probe.temperature, unit);
    const name = probe.name || "Probe " + probe.probe_id;
    const status = probeStatus(probe);
    const range = alarmLabel(probe);
    if (status.kind === "ready") return { title: name + " is ready", detail: now + " · target " + range.replace("→ ", "") };
    if (status.kind === "high") return { title: name + " is too hot", detail: now + " · range " + range };
    if (status.kind === "low") return { title: name + " is too cold", detail: now + " · range " + range };
    return { title: name, detail: now };
  }

  // Every alarm that sounds now (probes, then finished timers), as the dialog and the mute bar list them
  function alarmMessages(status) {
    return status.probes.filter((probe) => probe.alarm && probe.connected).map((probe) => alarmMessage(probe, status.temperature_unit))
      .concat((status.timers || []).filter((timer) => timer.done).map(timerMessage));
  }

  // The mute bar's text: "Brisket is ready. Tap to mute" or "2 alarms. Tap to mute"
  function muteText(status) {
    const messages = alarmMessages(status);
    const what = messages.length === 1 ? messages[0].title : messages.length > 1 ? messages.length + " alarms" : "Alarm";
    return what + ". Tap to mute";
  }

  // Time left on a timer: m:ss under an hour, h:mm:ss from an hour up
  function timerLeft(seconds) {
    const s = Math.max(0, Math.round(seconds));
    const two = (n) => String(n).padStart(2, "0");
    if (s < 3600) return Math.floor(s / 60) + ":" + two(s % 60);
    return Math.floor(s / 3600) + ":" + two(Math.floor(s / 60) % 60) + ":" + two(s % 60);
  }

  // The alarm popup's line for a finished timer; a rest timer is named "Rest: <probe>"
  function timerMessage(timer) {
    if (timer.probe > 0 && timer.name.startsWith("Rest: ")) return { title: timer.name.slice(6) + ": time to slice", detail: "Rest timer" };
    return { title: timer.name + ": time's up", detail: "Timer" };
  }

  // The card's step line: "Wrap now" while the grill alerts a step, else "Next: wrap at 74°"
  function stepNote(probe) {
    if (probe.step_alert >= 0 && probe.step_alert_action) {
      return probe.step_alert_action.charAt(0).toUpperCase() + probe.step_alert_action.slice(1) + " now";
    }
    if (probe.next_step) return "Next: " + probe.next_step.action.toLowerCase() + " at " + probe.next_step.temperature + "°";
    return "";
  }

  function duration(seconds) {
    if (!(seconds > 0)) return "";
    if (seconds < 60) return "<1m";
    const hours = Math.floor(seconds / 3600);
    const minutes = Math.floor((seconds % 3600) / 60);
    return hours > 0 ? hours + "h " + minutes + "m" : minutes + "m";
  }

  // The bare time under a card without an ETA: how long the probe has been in
  function pluggedIn(seconds) {
    const text = duration(seconds);
    return text ? "plugged in " + text : "";
  }

  // The lowest and highest reading under the graph of a probe without an alarm
  function lowHigh(lowest, highest) {
    const low = Math.round(lowest);
    const high = Math.round(highest);
    return low === high ? high + "°" : "low " + low + "° · high " + high + "°";
  }

  // How long ago something happened, for the graph's start label. "now" under a minute.
  function ago(seconds) {
    if (seconds < 60) return "now";
    return duration(seconds) + " ago";
  }

  // Time until the target from the grill's eta_seconds. "" when the grill doesn't know (-1).
  // A rough one is a range in half hours, or to 5 minutes when it is under an hour.
  function eta(seconds, rough) {
    if (!(seconds >= 0)) return "";
    if (rough && seconds >= 3600) {
      const halfHours = (factor) => Math.round(seconds * factor / 1800) / 2;
      return "ready in " + halfHours(0.75) + "–" + halfHours(1.5) + " h";
    }
    if (rough) seconds = Math.max(1, Math.round(seconds / 300)) * 300;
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

  // What the editor can show from /api/grill while /api/probes loads; no steps (only the next is there)
  // and no probe type, so nothing of the probe opened before stays on screen
  function editorPreview(status, id) {
    const probe = status && status.probes.find((p) => p.probe_id === id);
    if (!probe) return null;
    return { probe_id: id, name: probe.name, type_icon: probe.type_icon || "", target_temperature: probe.target_temperature,
             minimum_temperature: probe.minimum_temperature, rest_minutes: probe.rest_minutes || 0, steps: [] };
  }

  function checkedAgo(seconds) {
    if (!(seconds >= 0)) return "Never checked";
    if (seconds < 60) return "checked just now";
    if (seconds < 3600) return "checked " + Math.floor(seconds / 60) + " min ago";
    if (seconds < 86400) return "checked " + Math.floor(seconds / 3600) + " h ago";
    const days = Math.floor(seconds / 86400);
    return "checked " + days + (days === 1 ? " day ago" : " days ago");
  }

  // Status line of the "Update from GitHub" section, from /api/update/latest
  function updateStatus(latest) {
    if (latest.state === "checking") return { kind: "checking", text: "Checking GitHub…" };
    if (latest.state === "error") return { kind: "error", text: "Couldn't check: " + (latest.error || "unknown error") };
    if (latest.available && latest.latest) return { kind: "available", text: latest.latest + " is available" };
    if (latest.latest) return { kind: "current", text: "You have the newest version · " + checkedAgo(latest.checked_seconds_ago) };
    return { kind: "unknown", text: "Not checked yet" };
  }

  // The line at the top of Settings when the grill knows about a newer firmware
  function settingsUpdateLine(version) { return version ? "Update " + version + " is available" : ""; }

  // Seconds as m:ss, for the password reset code countdown
  function countdown(seconds) {
    const left = Math.max(0, Math.ceil(seconds));
    return Math.floor(left / 60) + ":" + String(left % 60).padStart(2, "0");
  }

  return { readyAt, offlineText, isOffline, restartExpected, clockDue, progressNote, alarmMessage, alarmMessages, muteText, timerLeft, timerMessage, stepNote, countdown, checkedAgo, updateStatus, settingsUpdateLine, unitSymbol, number, temperature, signal, battery, batteryDiagnostics, memoryText, resetReasonText,
           offReasonText, offDrain, resumeText, alarmMode, rangeStart, probeStatus, alarmLabel, duration, pluggedIn, lowHigh, ago, eta, emptySockets, changedFields, editorPreview };
})();

if (typeof module === "object" && module.exports) module.exports = Format;
