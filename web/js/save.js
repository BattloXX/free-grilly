// Auto-save queue: collects changed fields, sends them after a short pause (or right away), and only
// ever has one request in flight. The request and the timers are passed in, so it can be unit tested.
function createSaver({
  send,
  delay = 500,
  timer = { set: (fn, ms) => setTimeout(fn, ms), clear: (id) => clearTimeout(id) },
  onStatus = () => {},
}) {
  let pending = {};
  let waiting = null;
  let chain = Promise.resolve();
  let unsent = 0;   // requests queued or in flight

  function flush() {
    if (waiting !== null) {
      timer.clear(waiting);
      waiting = null;
    }
    const fields = pending;
    pending = {};
    if (Object.keys(fields).length === 0) return chain;

    onStatus("saving");
    unsent++;
    chain = chain
      .then(() => send(fields))
      .then((result) => { unsent--; onStatus("saved", result); }, (error) => { unsent--; onStatus("error", error); });
    return chain;
  }

  function change(fields, { immediate = false } = {}) {
    Object.assign(pending, fields);
    if (waiting !== null) timer.clear(waiting);
    waiting = null;
    if (immediate) return flush();
    waiting = timer.set(flush, delay);
    return chain;
  }

  // True while there are changes the grill hasn't confirmed yet: waiting for the pause, or a request
  // queued or in flight. Inside onStatus the request it reports on no longer counts.
  function hasPending() {
    return Object.keys(pending).length > 0 || unsent > 0;
  }

  return { change, flush, hasPending };
}

// After a refused save, puts the controls back on what the grill has. When the grill can't be reached
// there is nothing newer, so it goes back to the probe as last loaded: the typed value was not saved.
// load() gets the probe from the grill, last is the last probe loaded, apply(probe) fills the controls.
// Returns where the values came from: "grill", "last", "none" or "skipped".
async function restoreProbe({ load, last, apply, stillWanted = () => true }) {
  let probe;
  try {
    probe = await load();
  } catch (error) {
    probe = undefined;
  }
  if (!stillWanted()) return "skipped";
  if (probe) { apply(probe); return "grill"; }
  if (last) { apply(last); return "last"; }
  return "none";
}

if (typeof module === "object" && module.exports) module.exports = { createSaver, restoreProbe };
