// Reusable controls shared by the probe editor and the settings view.
const Controls = (() => {
  // Rounds a value to a multiple of step, avoiding float noise like 0.1 + 0.2 -> 0.30000000000000004.
  function roundToStep(value, step) {
    const decimals = (String(step).split(".")[1] || "").length;
    const rounded = Math.round(value / step) * step;
    return decimals ? Number(rounded.toFixed(decimals)) : rounded;
  }

  // Number stepper: big - and + buttons (hold to repeat) around a number you can also type in
  function stepper(el, { min = 0, max = 100, step = 1, label, suffix = "", onChange }) {
    el.classList.add("stepper");
    el.innerHTML =
      '<button type="button" class="step-btn" data-dir="-1"><svg class="icon" aria-hidden="true"><use href="#i-minus"/></svg></button>' +
      '<span class="step-value"><input type="number" inputmode="numeric"><span class="step-suffix"></span></span>' +
      '<button type="button" class="step-btn" data-dir="1"><svg class="icon" aria-hidden="true"><use href="#i-plus"/></svg></button>';

    const input = el.querySelector("input");
    const suffixEl = el.querySelector(".step-suffix");
    const [down, up] = el.querySelectorAll(".step-btn");
    input.setAttribute("aria-label", label);
    down.setAttribute("aria-label", "Lower " + label.toLowerCase());
    up.setAttribute("aria-label", "Raise " + label.toLowerCase());

    let value = min;
    let describe = typeof suffix === "function" ? suffix : () => suffix;
    let holdTimer = null;
    let repeatTimer = null;
    let held = false;

    const clampValue = (v) => Math.min(max, Math.max(min, roundToStep(v, step)));
    function render() {
      input.value = String(value);
      suffixEl.textContent = describe(value);
    }
    function set(v) {
      value = clampValue(Number(v) || 0);
      render();
    }
    function commit(v) {
      const before = value;
      set(v);
      if (value !== before) onChange(value);
    }
    function stop() {
      clearTimeout(holdTimer);
      clearInterval(repeatTimer);
      holdTimer = null;
      repeatTimer = null;
    }

    [down, up].forEach((button) => {
      const direction = Number(button.dataset.dir);
      button.addEventListener("click", () => {
        if (held) { held = false; return; }   // the hold already changed the value
        commit(value + direction * step);
      });
      button.addEventListener("pointerdown", () => {
        stop();
        held = false;
        holdTimer = setTimeout(() => {
          held = true;
          repeatTimer = setInterval(() => commit(value + direction * step), 80);
        }, 400);
      });
      ["pointerup", "pointerleave", "pointercancel"].forEach((type) => button.addEventListener(type, stop));
    });

    input.addEventListener("change", () => {
      const typed = parseFloat(input.value);
      if (isNaN(typed)) render();
      else commit(typed);
    });
    input.addEventListener("keydown", (event) => { if (event.key === "Enter") input.blur(); });

    render();
    return {
      set,
      get: () => value,
      setLimits(newMin, newMax) { min = newMin; max = newMax; set(value); },
      setSuffix(newSuffix) { describe = typeof newSuffix === "function" ? newSuffix : () => newSuffix; render(); },
      setLabel(newLabel) {
        label = newLabel;
        input.setAttribute("aria-label", label);
        down.setAttribute("aria-label", "Lower " + label.toLowerCase());
        up.setAttribute("aria-label", "Raise " + label.toLowerCase());
      },
      input,
    };
  }

  // The shared message line in el. Returns show(text, kind, action): kind "info", "saved" or "error",
  // action an optional { label, run } button. A new message replaces the old one; show("") clears.
  function messageLine(el, timer = { set: (fn, ms) => setTimeout(fn, ms), clear: (id) => clearTimeout(id) }) {
    let hideTimer = null;
    function show(text, kind = "info", action = null) {
      timer.clear(hideTimer);
      el.replaceChildren();
      el.className = "app-message " + kind;
      if (!text) return;
      const span = document.createElement("span");
      span.textContent = text;
      el.append(span);
      if (action) {
        const button = document.createElement("button");
        button.type = "button";
        button.textContent = action.label;
        button.addEventListener("click", () => { show(""); action.run(); });
        el.append(button);
      }
      hideTimer = timer.set(() => show(""), kind === "error" ? 8000 : kind === "saved" ? 2000 : 5000);
    }
    return show;
  }

  // Where showNote also reports Saved and errors: the app's message line, set by App.start
  let report = null;
  function onNote(fn) { report = fn; }

  // Status text next to a card or editor title: Saving… / Saved (fades) / the error. Saved and errors
  // also go to the message line, unless toLine is false (an error that is not about a save)
  function showNote(el, state, detail, toLine = true) {
    clearTimeout(el.fadeTimer);
    el.classList.remove("saved", "error");
    if (state === "idle") el.textContent = "";
    if (state === "saving") el.textContent = "Saving…";
    if (state === "saved") {
      el.textContent = "Saved";
      el.classList.add("saved");
      el.fadeTimer = setTimeout(() => { el.textContent = ""; el.classList.remove("saved"); }, 2000);
      if (report && toLine) report("Saved", "saved");
    }
    if (state === "error") {
      el.textContent = detail && detail.message ? detail.message : "Could not save";
      el.classList.add("error");
      if (report && toLine) report("Not saved: " + el.textContent, "error");
    }
  }

  function isEditing(el) {
    return el.contains(document.activeElement);
  }

  // "Show topic URL" / "Hide topic URL"; the word is what the field holds, "password" when unknown
  function revealLabel(show, what) {
    return (show ? "Hide " : "Show ") + (what || "password");
  }

  // Adds a show/hide button to every password field under root; data-secret on the input names it
  function addPasswordToggles(root) {
    root.querySelectorAll('input[type="password"]').forEach((input) => {
      const wrap = document.createElement("span");
      wrap.className = "password-wrap";
      input.parentNode.insertBefore(wrap, input);
      wrap.append(input);

      const button = document.createElement("button");
      button.type = "button";
      button.className = "reveal-button";
      button.innerHTML = '<svg class="icon" aria-hidden="true"><use href="#i-eye"/></svg>';
      const what = input.getAttribute("data-secret");
      button.setAttribute("aria-label", revealLabel(false, what));
      button.setAttribute("aria-pressed", "false");
      button.addEventListener("click", (event) => {
        event.preventDefault();   // the field sits inside a label, don't let the click reach it
        const show = input.type === "password";
        input.type = show ? "text" : "password";
        button.setAttribute("aria-pressed", String(show));
        button.setAttribute("aria-label", revealLabel(show, what));
        button.querySelector("use").setAttribute("href", show ? "#i-eye-off" : "#i-eye");
      });
      wrap.append(button);
    });
  }

  return { stepper, showNote, onNote, messageLine, isEditing, addPasswordToggles, revealLabel, roundToStep };
})();

if (typeof module === "object" && module.exports) module.exports = Controls;
