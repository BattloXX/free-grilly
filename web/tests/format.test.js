const test = require("node:test");
const assert = require("node:assert/strict");
const Format = require("../js/format.js");

test("the editor opens with what the live status knows about the probe, not the last probe's settings", () => {
  const status = { probes: [
    { probe_id: 1, name: "Ribs", type_icon: "pork", target_temperature: 95, minimum_temperature: 0, rest_minutes: 30,
      temperature: 60, connected: true, next_step: { action: "Wrap", temperature: 74 } },
    { probe_id: 2, name: "Pit", type_icon: "pit", target_temperature: 120, minimum_temperature: 100 },
  ] };
  assert.deepEqual(Format.editorPreview(status, 1),
    { probe_id: 1, name: "Ribs", type_icon: "pork", target_temperature: 95, minimum_temperature: 0, rest_minutes: 30, steps: [] });
  assert.equal(Format.editorPreview(status, 2).minimum_temperature, 100);
  assert.equal(Format.editorPreview(status, 2).rest_minutes, 0);
  assert.equal(Format.editorPreview(status, 3), null);
  assert.equal(Format.editorPreview(null, 1), null);
});

const probe = (temperature, target, minimum = 0) =>
  ({ temperature, target_temperature: target, minimum_temperature: minimum });

test("temperature has one decimal and the unit", () => {
  assert.equal(Format.temperature(71.44, "celcius"), "71.4°C");
  assert.equal(Format.temperature(160, "fahrenheit"), "160.0°F");
  assert.equal(Format.temperature(NaN, "celcius"), "–");
  assert.equal(Format.temperature(null, "celcius"), "–");
  assert.equal(Format.number(3), "3.0");
});

test("signal maps rssi to bars and a label", () => {
  assert.deepEqual(Format.signal(-50, true), { bars: 4, label: "Good", hotspot: false });
  assert.deepEqual(Format.signal(-60, true), { bars: 3, label: "Good", hotspot: false });
  assert.deepEqual(Format.signal(-70, true), { bars: 2, label: "Fair", hotspot: false });
  assert.deepEqual(Format.signal(-80, true), { bars: 1, label: "Weak", hotspot: false });
  assert.deepEqual(Format.signal(-95, true), { bars: 0, label: "Weak", hotspot: false });
  assert.deepEqual(Format.signal(-50, false), { bars: 0, label: "Hotspot", hotspot: true });
});

test("battery clamps the percentage and picks a level", () => {
  assert.deepEqual(Format.battery(82), { pct: 82, level: "good" });
  assert.deepEqual(Format.battery(50), { pct: 50, level: "warn" });
  assert.deepEqual(Format.battery(20), { pct: 20, level: "warn" });
  assert.deepEqual(Format.battery(19), { pct: 19, level: "bad" });
  assert.deepEqual(Format.battery(65535), { pct: 100, level: "good" });
  assert.deepEqual(Format.battery(-3), { pct: 0, level: "bad" });
});

test("probe status for no alarm, target and range", () => {
  assert.deepEqual(Format.probeStatus(probe(71.4, 0)), { kind: "none", text: "", progress: null });
  assert.deepEqual(Format.probeStatus(probe(71.4, 95)), { kind: "to-go", text: "23.6° to go", progress: 71.4 / 95 });
  assert.deepEqual(Format.probeStatus(probe(95.2, 95)), { kind: "ready", text: "Ready", progress: 1 });
  assert.deepEqual(Format.probeStatus(probe(90, 93, 88)), { kind: "in-range", text: "In range", progress: 1 });
  assert.equal(Format.probeStatus(probe(80, 93, 88)).text, "Too low");
  assert.equal(Format.probeStatus(probe(99, 93, 88)).text, "Too high");
  assert.equal(Format.probeStatus(probe(-5, 95)).progress, 0);
});

test("alarm mode and label", () => {
  assert.equal(Format.alarmMode(probe(20, 0)), "off");
  assert.equal(Format.alarmMode(probe(20, 95)), "target");
  assert.equal(Format.alarmMode(probe(20, 93, 88)), "range");
  assert.equal(Format.alarmLabel(probe(20, 0)), "");
  assert.equal(Format.alarmLabel(probe(20, 95)), "→ 95°");
  assert.equal(Format.alarmLabel(probe(20, 93, 88)), "88–93°");
});

test("duration", () => {
  assert.equal(Format.duration(0), "");
  assert.equal(Format.duration(30), "<1m");
  assert.equal(Format.duration(720), "12m");
  assert.equal(Format.duration(18720), "5h 12m");
});

test("ago formats now and durations in the past", () => {
  assert.equal(Format.ago(0), "now");
  assert.equal(Format.ago(59), "now");
  assert.equal(Format.ago(250), "4m ago");
  assert.equal(Format.ago(7800), "2h 10m ago");
});

test("empty sockets are grouped into ranges", () => {
  assert.equal(Format.emptySockets([]), "");
  assert.equal(Format.emptySockets([8]), "Socket 8 empty");
  assert.equal(Format.emptySockets([4, 5, 6, 7, 8]), "Sockets 4–8 empty");
  assert.equal(Format.emptySockets([2, 4, 5, 6, 7, 8]), "Sockets 2, 4–8 empty");
  assert.equal(Format.emptySockets([1, 3]), "Sockets 1, 3 empty");
});

test("eta formats the time to target and hides unknown", () => {
  assert.equal(Format.eta(-1), "");
  assert.equal(Format.eta(undefined), "");
  assert.equal(Format.eta(30), "ready in <1m");
  assert.equal(Format.eta(600), "ready in ~10m");
  assert.equal(Format.eta(4800), "ready in ~1h 20m");
  assert.equal(Format.eta(3599), "ready in ~1h 0m");
});

test("a rough eta is a range, or a time on 5 minutes when it is under an hour", () => {
  assert.equal(Format.eta(10800, true), "ready in 2.5–4.5 h");
  assert.equal(Format.eta(3600, true), "ready in 1–1.5 h");
  assert.equal(Format.eta(1500, true), "ready in ~25m");
  assert.equal(Format.eta(3540, true), "ready in ~1h 0m");
  assert.equal(Format.eta(60, true), "ready in ~5m");
  assert.equal(Format.eta(-1, true), "");
  assert.equal(Format.eta(4800, false), "ready in ~1h 20m");
});

test("changed fields", () => {
  assert.deepEqual(Format.changedFields({ a: 1, b: "x" }, { a: 1, b: "y", c: true }), { b: "y", c: true });
  assert.deepEqual(Format.changedFields({ a: 1 }, { a: 1 }), {});
});

test("off reason labels include the low battery switch-off", () => {
  assert.equal(Format.offReasonText("low_battery"), "Battery empty");
  assert.equal(Format.offReasonText("something_new"), "Unknown");
});


test("off drain formats milliamps, microamps, zero and unknown readings", () => {
  assert.equal(Format.offDrain(150, 12), "150 µA over 12.0 h — elevated");
  assert.equal(Format.offDrain(149, 12), "149 µA over 12.0 h — good");
  assert.equal(Format.offDrain(1001, 12), "1.0 mA over 12.0 h — check hardware");
  assert.equal(Format.offDrain(3200, 18.5), "3.2 mA over 18.5 h — check hardware");
  assert.equal(Format.offDrain(45, 30), "45 µA over 30.0 h — good");
  assert.equal(Format.offDrain(0, 1), "0 µA over 1.0 h — good (needs ≥ 10 h off to be meaningful)");
  assert.equal(Format.offDrain(979, 11.2), "979 µA over 11.2 h — elevated");
  assert.equal(Format.offDrain(979, 9.9), "979 µA over 9.9 h — elevated (needs ≥ 10 h off to be meaningful)");
  assert.equal(Format.offDrain(1000, 24), "1.0 mA over 24.0 h — elevated");
});

test("off drain explains why there is no reading", () => {
  assert.equal(Format.offDrain(-1, 0.5, 1), "unknown — off for 0.5 h, needs ≥ 1 h");
  assert.equal(Format.offDrain(-1, 10.1, -3), "not measurable — gauge reads 3 mAh more after 10.1 h off (charged, or drain too small)");
  assert.equal(Format.offDrain(-1, 10.1, 2), "unknown — charging when switched on after 10.1 h off");
  assert.equal(Format.offDrain(-1, 0, 0), "not measured yet");
  assert.equal(Format.offDrain(undefined, undefined), "not measured yet");
  assert.equal(Format.offDrain(NaN, 24), "not measured yet");
});

test("resumeText says how long the grill was off", () => {
  assert.equal(Format.resumeText(-1), "");
  assert.equal(Format.resumeText(undefined), "");
  assert.equal(Format.resumeText(-2), "Carried on the cook");
  assert.equal(Format.resumeText(0), "Carried on the cook, off for 0 min");
  assert.equal(Format.resumeText(120), "Carried on the cook, off for 2 min");
  assert.equal(Format.resumeText(150), "Carried on the cook, off for 3 min");
  assert.equal(Format.resumeText(3600), "Carried on the cook, off for 1 h 0 min");
  assert.equal(Format.resumeText(3900), "Carried on the cook, off for 1 h 5 min");
});

test("checkedAgo words", () => {
  assert.equal(Format.checkedAgo(-1), "Never checked");
  assert.equal(Format.checkedAgo(undefined), "Never checked");
  assert.equal(Format.checkedAgo(5), "checked just now");
  assert.equal(Format.checkedAgo(59), "checked just now");
  assert.equal(Format.checkedAgo(300), "checked 5 min ago");
  assert.equal(Format.checkedAgo(7300), "checked 2 h ago");
  assert.equal(Format.checkedAgo(3 * 86400 + 100), "checked 3 days ago");
});

test("updateStatus kinds and texts", () => {
  assert.deepEqual(Format.updateStatus({ state: "checking" }), { kind: "checking", text: "Checking GitHub…" });
  assert.deepEqual(Format.updateStatus({ state: "error", error: "No network" }), { kind: "error", text: "Couldn't check: No network" });
  assert.deepEqual(Format.updateStatus({ state: "idle", available: true, latest: "26.10.03" }), { kind: "available", text: "26.10.03 is available" });
  assert.deepEqual(Format.updateStatus({ state: "idle", available: false, latest: "26.09.28", checked_seconds_ago: 7300 }),
    { kind: "current", text: "You have the newest version · checked 2 h ago" });
  assert.deepEqual(Format.updateStatus({ state: "idle", latest: "", checked_seconds_ago: -1 }), { kind: "unknown", text: "Not checked yet" });
});

test("countdown shows minutes and seconds", () => {
  assert.equal(Format.countdown(300), "5:00");
  assert.equal(Format.countdown(61.2), "1:02");
  assert.equal(Format.countdown(9), "0:09");
  assert.equal(Format.countdown(-3), "0:00");
});

test("alarmMessage says which probe and why", () => {
  const p = (temperature, target, minimum, name = "Brisket") =>
    ({ probe_id: 2, name, temperature, target_temperature: target, minimum_temperature: minimum });
  assert.deepEqual(Format.alarmMessage(p(95.2, 95, 0), "celcius"), { title: "Brisket is ready", detail: "95.2°C · target 95°" });
  assert.deepEqual(Format.alarmMessage(p(125, 120, 110, "Grill"), "celcius"), { title: "Grill is too hot", detail: "125.0°C · range 110–120°" });
  assert.deepEqual(Format.alarmMessage(p(104, 120, 110, "Grill"), "fahrenheit"), { title: "Grill is too cold", detail: "104.0°F · range 110–120°" });
  assert.deepEqual(Format.alarmMessage(p(60, 0, 0, ""), "celcius"), { title: "Probe 2", detail: "60.0°C" });
});

test("progressNote shows the stall with the time to target", () => {
  assert.equal(Format.progressNote({ stalled: true, eta_seconds: -1 }), "In the stall");
  assert.equal(Format.progressNote({ stalled: true, eta_seconds: 10800, eta_rough: true }), "In the stall · ready in 2.5–4.5 h");
  assert.equal(Format.progressNote({ stalled: false, eta_seconds: 10800, eta_rough: true }), "ready in 2.5–4.5 h");
  assert.equal(Format.progressNote({ stalled: false, eta_seconds: -1 }), "");
  assert.equal(Format.progressNote({ stalled: false, eta_seconds: 4800 }), Format.eta(4800));
});

test("readyAt is the clock time the target is reached", () => {
  const now = new Date(2026, 10, 22, 17, 30, 0).getTime();
  assert.equal(Format.readyAt(2100, now, "nl-NL"), "18:05");
  assert.equal(Format.readyAt(5 * 3600, now, "nl-NL"), "22:30");
  assert.equal(Format.readyAt(-1, now, "nl-NL"), "");
});

test("readyAt follows the 12-hour style of the locale", () => {
  const now = new Date(2026, 10, 22, 17, 30, 0).getTime();
  assert.match(Format.readyAt(2100, now, "en-US"), /^6:05\s?PM$/);
});

test("pluggedIn says what the bare duration means", () => {
  assert.equal(Format.pluggedIn(13260), "plugged in 3h 41m");
  assert.equal(Format.pluggedIn(30), "plugged in <1m");
  assert.equal(Format.pluggedIn(0), "");
});

test("lowHigh labels the readings of a probe without an alarm", () => {
  assert.equal(Format.lowHigh(105.6, 117.8), "low 106° · high 118°");
  assert.equal(Format.lowHigh(106.2, 105.9), "106°");
});

test("probeStatus says Lid open instead of Too low while the lid watch waits", () => {
  const pit = { temperature: 101, target_temperature: 120, minimum_temperature: 110 };
  assert.equal(Format.probeStatus({ ...pit, lid_open: true }).text, "Lid open");
  assert.equal(Format.probeStatus({ ...pit, lid_open: false }).text, "Too low");
  assert.equal(Format.probeStatus({ ...pit, temperature: 115, lid_open: true }).text, "In range");
});

test("timerLeft counts down in m:ss, and h:mm:ss from an hour", () => {
  assert.equal(Format.timerLeft(0), "0:00");
  assert.equal(Format.timerLeft(-5), "0:00");
  assert.equal(Format.timerLeft(59), "0:59");
  assert.equal(Format.timerLeft(20 * 60), "20:00");
  assert.equal(Format.timerLeft(3599), "59:59");
  assert.equal(Format.timerLeft(3600), "1:00:00");
  assert.equal(Format.timerLeft(24 * 3600 - 1), "23:59:59");
});

test("timerMessage says time's up, or time to slice for a rest timer", () => {
  assert.deepEqual(Format.timerMessage({ name: "Flip the ribs", probe: 0 }), { title: "Flip the ribs: time's up", detail: "Timer" });
  assert.deepEqual(Format.timerMessage({ name: "Rest: Brisket", probe: 2 }), { title: "Brisket: time to slice", detail: "Rest timer" });
});

test("stepNote shows the next step, or the step to do now", () => {
  assert.equal(Format.stepNote({ next_step: { action: "Wrap", temperature: 74 }, step_alert: -1 }), "Next: wrap at 74°");
  assert.equal(Format.stepNote({ next_step: null, step_alert: 0, step_alert_action: "Wrap" }), "Wrap now");
  assert.equal(Format.stepNote({ next_step: null, step_alert: 1, step_alert_action: "spritz" }), "Spritz now");
  assert.equal(Format.stepNote({ next_step: { action: "Sauce", temperature: 88 }, step_alert: 0, step_alert_action: "Wrap" }), "Wrap now");
  assert.equal(Format.stepNote({ next_step: null, step_alert: -1, step_alert_action: "" }), "");
  assert.equal(Format.stepNote({}), "");     // an older grill without steps
});

test("memoryText shows free memory, the largest block and the lowest point in KB", () => {
  assert.equal(Format.memoryText(63488, 45056, 38912), "62 KB free, largest block 44 KB, lowest 38 KB");
  assert.equal(Format.memoryText(63488, 45056, undefined), "62 KB free, largest block 44 KB");
  assert.equal(Format.memoryText(undefined, undefined, undefined), "");
});

test("offlineText says how old the last reading is, as a clock time", () => {
  const at = new Date(2026, 11, 5, 14, 2, 30).getTime();
  assert.equal(Format.offlineText(at, false, "nl-NL"), "Can't reach the grill. Last reading 14:02");
  assert.equal(Format.offlineText(new Date(2026, 11, 5, 9, 5).getTime(), false, "nl-NL"), "Can't reach the grill. Last reading 9:05");
  assert.equal(Format.offlineText(null), "Can't reach the grill");
});

test("offlineText says the grill is restarting while a restart is expected", () => {
  const at = new Date(2026, 11, 5, 14, 2).getTime();
  assert.equal(Format.offlineText(at, true), "The grill is restarting…");
  assert.equal(Format.offlineText(null, true), "The grill is restarting…");
  assert.equal(Format.offlineText(at, false, "nl-NL"), "Can't reach the grill. Last reading 14:02");
});

test("restartExpected is true until the deadline", () => {
  assert.equal(Format.restartExpected(0, 1000), false);
  assert.equal(Format.restartExpected(5000, 1000), true);
  assert.equal(Format.restartExpected(5000, 5000), false);
  assert.equal(Format.restartExpected(5000, 9000), false);
});

test("clockDue only while the grill doesn't know the time, every 30 seconds", () => {
  assert.equal(Format.clockDue(false, -Infinity, 1000), true);
  assert.equal(Format.clockDue(false, 1000, 30999), false);
  assert.equal(Format.clockDue(false, 1000, 31000), true);
  assert.equal(Format.clockDue(true, -Infinity, 1000), false);
  assert.equal(Format.clockDue(undefined, -Infinity, 1000), false);   // older firmware
});

test("isOffline needs two failures, or one when there has never been an answer", () => {
  assert.equal(Format.isOffline(0, false), false);
  assert.equal(Format.isOffline(1, false), true);
  assert.equal(Format.isOffline(1, true), false);
  assert.equal(Format.isOffline(2, true), true);
});

test("alarmMessages lists probes and finished timers, muteText sums them up", () => {
  const status = {
    temperature_unit: "celcius",
    probes: [
      { probe_id: 2, name: "Brisket", connected: true, alarm: true, temperature: 95.2, target_temperature: 95, minimum_temperature: 0 },
      { probe_id: 3, name: "Pork", connected: true, alarm: false, temperature: 60, target_temperature: 95, minimum_temperature: 0 },
    ],
    timers: [{ id: 1, probe: 0, name: "Wrap", done: true }, { id: 2, probe: 0, name: "Other", done: false }],
  };
  assert.deepEqual(Format.alarmMessages(status).map((m) => m.title), ["Brisket is ready", "Wrap: time's up"]);
  assert.equal(Format.muteText(status), "2 alarms. Tap to mute");
  status.timers = [];
  assert.equal(Format.muteText(status), "Brisket is ready. Tap to mute");
  status.probes[0].alarm = false;
  assert.equal(Format.muteText(status), "Alarm. Tap to mute");
});

test("a new range starts 10 degrees (18 in Fahrenheit) under the target, never below 1", () => {
  assert.equal(Format.rangeStart(95, "celcius"), 85);
  assert.equal(Format.rangeStart(160, "fahrenheit"), 142);
  assert.equal(Format.rangeStart(8, "celcius"), 1);
});

test("settingsUpdateLine names the version, and is empty without an update", () => {
  assert.equal(Format.settingsUpdateLine("26.10.03"), "Update 26.10.03 is available");
  assert.equal(Format.settingsUpdateLine(""), "");
  assert.equal(Format.settingsUpdateLine(undefined), "");
});
