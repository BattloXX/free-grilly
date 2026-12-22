const test = require("node:test");
const assert = require("node:assert/strict");
const { restoreProbe } = require("../js/save.js");

const grillProbe = { probe_id: 1, target_temperature: 70 };
const loadedProbe = { probe_id: 1, target_temperature: 60 };

test("after a refused save the screen shows what the grill answers", async () => {
  const shown = [];
  const source = await restoreProbe({
    load: async () => grillProbe, last: loadedProbe, apply: (probe) => shown.push(probe),
  });
  assert.equal(source, "grill");
  assert.deepEqual(shown, [grillProbe]);
});

test("when the grill can't be reached the screen goes back to the last probe it loaded", async () => {
  const shown = [];
  const source = await restoreProbe({
    load: async () => { throw new Error("Can't reach the grill"); }, last: loadedProbe, apply: (probe) => shown.push(probe),
  });
  assert.equal(source, "last");
  assert.deepEqual(shown, [loadedProbe]);
});

test("unreachable with nothing loaded yet leaves the screen alone", async () => {
  const shown = [];
  const source = await restoreProbe({
    load: async () => { throw new Error("x"); }, last: null, apply: (probe) => shown.push(probe),
  });
  assert.equal(source, "none");
  assert.deepEqual(shown, []);
});

test("a grill answer without this probe falls back to the last one too", async () => {
  const shown = [];
  await restoreProbe({ load: async () => undefined, last: loadedProbe, apply: (probe) => shown.push(probe) });
  assert.deepEqual(shown, [loadedProbe]);
});

test("a newer save in the meantime stops the restore", async () => {
  const shown = [];
  const source = await restoreProbe({
    load: async () => grillProbe, last: loadedProbe, apply: (probe) => shown.push(probe), stillWanted: () => false,
  });
  assert.equal(source, "skipped");
  assert.deepEqual(shown, []);
});
