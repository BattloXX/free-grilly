const test = require("node:test");
const assert = require("node:assert/strict");
const Timers = require("../js/timers.js");

function setup({ done = false, post } = {}) {
  const log = [];
  const clocks = [];
  const stopper = Timers.stopper({
    id: 7,
    done,
    post: post || (async () => ({})),
    set: (fn, ms) => { clocks.push({ fn, ms }); return clocks.length - 1; },
    clear: (i) => { if (clocks[i]) clocks[i].fn = null; },
    onChange: (state, text) => log.push([state, text]),
  });
  return { stopper, log, clocks };
}

test("a running timer needs a second tap, and the first one disarms itself", async () => {
  const { stopper, log, clocks } = setup();
  await stopper.tap();
  assert.deepEqual(log, [["armed", "Tap again to stop"]]);
  assert.equal(clocks[0].ms, 4000);
  clocks[0].fn();
  assert.deepEqual(log[1], ["idle", ""]);
});

test("the second tap stops the timer", async () => {
  const calls = [];
  const { stopper, log } = setup({ post: async (path, body) => { calls.push([path, body]); } });
  await stopper.tap();
  await stopper.tap();
  assert.deepEqual(calls, [["/api/timers/cancel", { id: 7 }]]);
  assert.deepEqual(log.map((l) => l[0]), ["armed", "stopping", "stopped"]);
});

test("a finished timer is dismissed with one tap", async () => {
  const { stopper, log } = setup({ done: true });
  await stopper.tap();
  assert.deepEqual(log.map((l) => l[0]), ["stopping", "stopped"]);
});

test("a failed stop says why and can be tried again", async () => {
  let fail = true;
  const { stopper, log } = setup({
    done: true,
    post: async () => { if (fail) throw new Error("Can't reach the grill"); },
  });
  await stopper.tap();
  assert.deepEqual(log[1], ["failed", "Not stopped: Can't reach the grill"]);
  fail = false;
  await stopper.tap();
  assert.equal(log[log.length - 1][0], "stopped");
});

test("a timer the grill no longer has counts as stopped", async () => {
  const { stopper, log } = setup({
    done: true,
    post: async () => { const e = new Error("no such timer"); e.status = 404; throw e; },
  });
  await stopper.tap();
  assert.equal(log[log.length - 1][0], "stopped");
});
