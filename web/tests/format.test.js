const test = require("node:test");
const assert = require("node:assert/strict");
const Format = require("../js/format.js");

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
  assert.deepEqual(Format.probeStatus(probe(71.4, 95)), { kind: "to-go", text: "+23.6° to go", progress: 71.4 / 95 });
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
  assert.equal(Format.offDrain(0, 1), "0 µA over 1.0 h — good (needs ≥ 12 h off to be meaningful)");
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
