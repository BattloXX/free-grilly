const test = require("node:test");
const assert = require("node:assert/strict");
const Controls = require("../js/controls.js");

test("roundToStep rounds to the step's own decimals, avoiding float noise", () => {
  assert.equal(Controls.roundToStep(1.5, 0.1), 1.5);
  assert.equal(Controls.roundToStep(0.1 + 0.2, 0.1), 0.3);
  assert.equal(Controls.roundToStep(-10.05, 0.1), -10);
  assert.equal(Controls.roundToStep(1.24, 0.1), 1.2);
  assert.equal(Controls.roundToStep(1.26, 0.1), 1.3);
  assert.equal(Controls.roundToStep(7, 1), 7);
  assert.equal(Controls.roundToStep(7.4, 1), 7);
});

// The shared message line above the tab bar, in a fake DOM
const FakeDom = require("./fakedom.js");

function fakeTimer() {
  const timers = [];
  return {
    set: (fn, ms) => { timers.push({ fn, ms }); return timers.length - 1; },
    clear: (id) => { if (timers[id]) timers[id].fn = null; },
    run(index) { const t = timers[index]; if (t && t.fn) t.fn(); },
    timers,
  };
}

function line() {
  FakeDom.install();
  const el = document.createElement("div");
  document.body.append(el);
  const timer = fakeTimer();
  return { el, timer, show: Controls.messageLine(el, timer) };
}

test("the message line shows a text with its kind and clears itself", () => {
  const { el, timer, show } = line();
  show("Saved", "saved");
  assert.equal(el.textContent, "Saved");
  assert.ok(el.classList.contains("saved"));
  assert.equal(timer.timers[0].ms, 2000);
  timer.run(0);
  assert.equal(el.textContent, "");
});

test("an error stays longer, and a newer message replaces the old one and its timer", () => {
  const { el, timer, show } = line();
  show("Not saved: no answer", "error");
  assert.ok(el.classList.contains("error"));
  assert.ok(timer.timers[0].ms > 5000);
  show("Saved", "saved");
  assert.ok(!el.classList.contains("error"));
  timer.run(0);      // the error's timer was cancelled
  assert.equal(el.textContent, "Saved");
});

test("an action button runs once and closes the message", () => {
  const { el, show } = line();
  let runs = 0;
  show("Alarm off.", "info", { label: "Undo", run: () => { runs++; } });
  const button = el.querySelector("button");
  assert.equal(button.textContent, "Undo");
  button.dispatch("click");
  assert.equal(runs, 1);
  assert.equal(el.textContent, "");
});

test("showNote also reports Saved and errors to the message line", () => {
  FakeDom.install();
  const reported = [];
  Controls.onNote((text, kind) => reported.push([text, kind]));
  const note = document.createElement("span");
  Controls.showNote(note, "saving");
  Controls.showNote(note, "saved");
  Controls.showNote(note, "error", new Error("Could not deserialize json"));
  assert.equal(note.textContent, "Could not deserialize json");
  assert.deepEqual(reported, [["Saved", "saved"], ["Not saved: Could not deserialize json", "error"]]);
  Controls.onNote(null);
});

test("the show/hide button names the field it belongs to", () => {
  assert.equal(Controls.revealLabel(false, "topic URL"), "Show topic URL");
  assert.equal(Controls.revealLabel(true, "topic URL"), "Hide topic URL");
  assert.equal(Controls.revealLabel(false, ""), "Show password");
  assert.equal(Controls.revealLabel(true), "Hide password");
});
