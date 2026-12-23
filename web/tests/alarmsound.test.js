const test = require("node:test");
const assert = require("node:assert/strict");
const AlarmSound = require("../js/alarmsound.js");

const status = (probes, timers) => ({
  alarm_sounding: true,
  probes: probes.map(([id, alarm, connected = true]) => ({ probe_id: id, alarm, connected })),
  timers: timers.map(([id, done]) => ({ id, done })),
});

test("alarmIds lists the alarming probes and the finished timers", () => {
  assert.deepEqual(AlarmSound.alarmIds(status([[1, true], [2, false], [3, true, false]], [[7, true], [8, false]])), ["p1", "t7"]);
  assert.deepEqual(AlarmSound.alarmIds({ probes: [] }), []);
});

test("a hidden dialog comes back only for an alarm that was not hidden", () => {
  const hidden = ["t7"];
  assert.equal(AlarmSound.hasNew(["t7"], null), true);          // nothing hidden yet
  assert.equal(AlarmSound.hasNew(["t7"], hidden), false);        // same alarm
  assert.equal(AlarmSound.hasNew([], hidden), false);            // it cleared
  assert.equal(AlarmSound.hasNew(["t7", "p1"], hidden), true);   // probe 1 went off after the timer
  assert.equal(AlarmSound.hasNew(["p1"], hidden), true);
  assert.equal(AlarmSound.hasNew(["p1"], ["t7", "p1"]), false);  // one of two cleared
});
