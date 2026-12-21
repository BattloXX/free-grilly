// App shell: registers views, switches them on the url hash, and polls /api/grill for the header
// and every view that wants live data.
const App = (() => {
  const views = {};
  const listeners = [];
  let current = null;
  let status = null;
  let failures = 0;
  let restartUntil = 0;                // a restart the user asked for: the bar says restarting, not unreachable
  let lastReadingAt = null;            // when /api/grill last answered, for the offline bar
  let pollTimer = null;
  let polling = false;
  let inBackground = () => false;   // whether to keep polling while the page is hidden
  const BACKGROUND_POLL_MS = 5000;

  function expectRestart(seconds) { restartUntil = Date.now() + seconds * 1000; }

  function register(name, view) { views[name] = view; }
  function onStatus(listener) { listeners.push(listener); }
  function getStatus() { return status; }
  function pollInBackground(predicate) { inBackground = predicate; }

  // One short message just above the tab bar, where the user is looking: Saved, a refused save, or
  // something with an action such as Undo. message(text, kind = "info", action = { label, run })
  let showMessage = () => {};
  function message(text, kind, action) { showMessage(text, kind, action); }

  function route() {
    const requested = (location.hash || "#grill").slice(1);
    const name = document.getElementById("view-" + requested) ? requested : "grill";

    document.querySelectorAll("main > .view").forEach((el) => { el.hidden = el.dataset.view !== name; });
    document.querySelectorAll(".tabs a").forEach((link) => {
      if (link.dataset.view === name) link.setAttribute("aria-current", "page");
      else link.removeAttribute("aria-current");
    });

    if (current !== name) {
      if (current && views[current] && views[current].hide) views[current].hide();
      current = name;
      if (views[name] && views[name].show) views[name].show();
    }
  }

  // Suppress re-showing the mute control for a bit after a successful mute: the alarm task takes
  // up to ~2s to actually clear alarm_sounding, and we don't want it to flicker back in the meantime.
  let muteSuppressedUntil = 0;
  let muteText = "Alarm. Tap to mute";   // what the bar says; a failed mute shows its error for a moment instead
  let muteError = false;

  function renderAlarmMute(s) {
    const wrap = document.getElementById("alarm-mute-wrap");
    const showing = Date.now() < muteSuppressedUntil ? false : !!s.alarm_sounding;
    wrap.hidden = !showing;
    if (showing) {
      muteText = Format.muteText(s);
      if (!muteError) document.getElementById("alarm-mute-text").textContent = muteText;
    }
  }

  function renderHeader(s) {
    document.getElementById("grill-subtitle").textContent = s.name + " · " + Format.unitSymbol(s.temperature_unit);

    const battery = Format.battery(s.battery_percentage);
    const batteryPill = document.getElementById("battery-pill");
    batteryPill.hidden = false;
    batteryPill.className = "pill level-" + battery.level;
    document.getElementById("battery-fill").setAttribute("width", String(18 * battery.pct / 100));
    document.getElementById("battery-bolt").style.display = s.battery_charging ? "" : "none";
    document.getElementById("battery-text").textContent = battery.pct + "%";
    batteryPill.setAttribute("aria-label", "Battery " + battery.pct + "%" + (s.battery_charging ? ", charging" : ""));

    const signal = Format.signal(s.wifi_signal, s.wifi_connected);
    const signalPill = document.getElementById("signal-pill");
    signalPill.hidden = false;
    signalPill.className = "pill " + (signal.hotspot ? "" : "level-" + (signal.bars >= 3 ? "good" : signal.bars === 2 ? "warn" : "bad"));
    document.getElementById("signal-bars").style.display = signal.hotspot ? "none" : "";
    document.getElementById("signal-hotspot").toggleAttribute("hidden", !signal.hotspot);   // svg elements have no .hidden property
    document.querySelectorAll("#signal-bars .signal-bar").forEach((bar, index) => {
      bar.classList.toggle("on", index < signal.bars);
    });
    document.getElementById("signal-text").textContent = signal.label;
    const settingsTab = document.querySelector('.tabs a[data-view="settings"]');
    settingsTab.classList.toggle("has-update", !!s.update_available);
    if (typeof Settings !== "undefined") Settings.setUpdate(s.update_available);
    if (s.update_available) settingsTab.setAttribute("aria-label", "Settings, update available");
    else settingsTab.removeAttribute("aria-label");
    signalPill.setAttribute("aria-label", signal.hotspot ? "Using the grill's hotspot" : "WiFi signal " + signal.label.toLowerCase());
  }

  async function poll() {
    pollTimer = null;
    polling = true;
    try {
      status = await Api.get("/api/grill", 3000);
      failures = 0;
      restartUntil = 0;
      lastReadingAt = Date.now();
      document.body.classList.remove("offline");
      document.getElementById("offline-banner").hidden = true;
      renderHeader(status);
      renderAlarmMute(status);
      sendClock(status);
      listeners.forEach((listener) => listener(status));
    } catch (error) {
      failures += 1;
      if (Format.isOffline(failures, lastReadingAt !== null)) {
        document.body.classList.add("offline");
        const banner = document.getElementById("offline-banner");
        const restarting = Format.restartExpected(restartUntil, Date.now());
        const text = Format.offlineText(lastReadingAt, restarting);
        banner.classList.toggle("restarting", restarting);
        if (banner.textContent !== text) banner.textContent = text;   // no repeat announcement per poll
        banner.hidden = false;
      }
    } finally {
      polling = false;
      schedule(document.hidden ? BACKGROUND_POLL_MS : 1000);
    }
  }

  // A grill without internet (on its hotspot) doesn't know the time; it needs it to tell how long it was
  // off when a cook carries on after a restart. Sent again every 30 seconds while it doesn't: on home
  // WiFi the grill waits for the internet's time first and answers 409.
  let clockSentAt = -Infinity;
  function sendClock(s) {
    if (!Format.clockDue(s.clock_known, clockSentAt, Date.now())) return;
    clockSentAt = Date.now();
    Api.post("/api/time", { epoch: Math.floor(Date.now() / 1000) }).catch(() => {});
  }

  // One request at a time: the next poll is only planned after the previous one finished
  function schedule(delay) {
    if ((document.hidden && !inBackground()) || pollTimer !== null || polling) return;
    pollTimer = setTimeout(poll, delay);
  }

  function setupAlarmMute() {
    const wrap = document.getElementById("alarm-mute-wrap");
    const button = document.getElementById("alarm-mute-btn");
    const text = document.getElementById("alarm-mute-text");
    let resetTimer = null;

    button.addEventListener("click", async () => {
      button.disabled = true;
      try {
        await Api.post("/api/alarm/mute", {});
        muteSuppressedUntil = Date.now() + 3000;
        wrap.hidden = true;
      } catch (error) {
        clearTimeout(resetTimer);
        muteError = true;
        text.textContent = error.message || "Couldn't mute the alarm";
        resetTimer = setTimeout(() => { muteError = false; text.textContent = muteText; }, 2500);
      } finally {
        button.disabled = false;
      }
    });
  }

  function start() {
    showMessage = Controls.messageLine(document.getElementById("app-message"));
    Controls.onNote(message);
    Object.entries(views).forEach(([name, view]) => {
      if (view.mount) view.mount(document.getElementById("view-" + name));
    });
    setupAlarmMute();
    window.addEventListener("hashchange", route);
    document.addEventListener("visibilitychange", () => {
      if (document.hidden) {
        if (inBackground()) return;   // the running poll plans the next one at the slower pace
        clearTimeout(pollTimer);
        pollTimer = null;
      } else {
        clearTimeout(pollTimer);       // a slow background poll may be waiting
        pollTimer = null;
        schedule(0);
      }
    });
    route();
    schedule(0);
  }

  return { register, onStatus, getStatus, pollInBackground, expectRestart, message, start };
})();
