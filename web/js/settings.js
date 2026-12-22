// Settings view: grouped cards that save themselves. Network and firmware updates are separate
// cards (network.js, updater.js) that register through Settings.addCard.
const Settings = (() => {
  const CARDS = [
    { id: "loxone", title: "Loxone", fields: [
      { key: "loxone_host", label: "Host", type: "text", placeholder: "Miniserver IP, empty = off" },
      { key: "loxone_udp_port", label: "UDP port", type: "number", min: 1, max: 65535 },
    ] },
    { id: "grill", title: "Grill", fields: [
      { key: "name", label: "Name", type: "text", maxlength: 32 },
      { key: "temperature_unit", label: "Unit", type: "segmented", options: [["celcius", "°C"], ["fahrenheit", "°F"]] },
    ] },
    { id: "alarms", title: "Alarms", fields: [
      { key: "beep_enabled", label: "Beeps", type: "toggle" },
      { key: "beep_volume", label: "Volume", type: "stepper", min: 0, max: 5, dim: true,
        suffix: (v) => (v === 0 ? "mute" : "of 5") },
      { key: "beep_on_ready", label: "Beep when ready", type: "toggle", dim: true },
      { key: "beep_outside_target", label: "Beep outside range", type: "toggle", dim: true },
      { key: "beep_degrees_before", label: "Early warning", type: "stepper", min: 0, max: 100, dim: true,
        suffix: (v) => (v === 0 ? "off" : "° before"),
        hint: "Target mode: beep this many degrees before the target, and send the almost ready notification." },
      { key: "beep_at_step", label: "Beep at a step", type: "toggle", dim: true },
      { key: "lid_pause_minutes", label: "Lid open pause", type: "stepper", min: 0, max: 30,
        suffix: (v) => (v === 0 ? "off" : "min"),
        hint: "Range mode: no too-cold alarm for this long after the temperature drops suddenly, like when the lid is opened." },
      { key: "cucaracha_enabled", label: "Cucaracha tune", type: "toggle", dim: true,
        hint: "Plays La Cucaracha instead of the normal alarm beep." },
    ] },
    { id: "display", title: "Display", fields: [
      { key: "backlight_brightness", label: "Brightness", type: "stepper", min: 0, max: 5, suffix: (v) => (v === 0 ? "off" : "of 5") },
      { key: "screen_timeout_minutes", label: "Screen off after", type: "stepper", min: 0, max: 10000,
        suffix: (v) => (v === 0 ? "never" : "min"), hint: "The grill's screen goes blank." },
      { key: "backlight_timeout_minutes", label: "Backlight off after", type: "stepper", min: 0, max: 10000,
        suffix: (v) => (v === 0 ? "never" : "min"), hint: "The light goes out, the screen stays on." },
    ] },
    { id: "notify", title: "Notifications", fields: [
      { type: "group", label: "Telegram", ready: (s) => s.telegram_token_set && !!s.telegram_chat_id,
        started: (s) => s.telegram_token_set || !!s.telegram_chat_id, fields: [
      { key: "telegram_token", label: "Telegram bot token", type: "password", saved: "token",
        hint: "Create a bot with @BotFather in Telegram and paste the token it gives you." },
      { key: "telegram_chat_id", label: "Chat ID", type: "text", placeholder: "Like 123456789",
        hint: "Send your bot a message first. @userinfobot tells you your chat ID." },
      ] },
      { type: "group", label: "ntfy", ready: (s) => s.ntfy_url_set, started: (s) => s.ntfy_url_set || s.ntfy_token_set, fields: [
      { key: "ntfy_url", label: "Topic URL", type: "password", url: true, saved: "topic URL", newPlaceholder: "https://ntfy.sh/your-topic",
        hint: "Pick a hard-to-guess topic and subscribe to it in the ntfy app. Your own ntfy server works too." },
      { key: "ntfy_token", label: "Access token", type: "password", saved: "token",
        hint: "Only for a protected topic or your own server." },
      ] },
      { type: "group", label: "Pushover", ready: (s) => s.pushover_user_set && s.pushover_token_set,
        started: (s) => s.pushover_user_set || s.pushover_token_set, fields: [
      { key: "pushover_user", label: "User key", type: "password", saved: "user key",
        hint: "Your user key (or a group key) from pushover.net." },
      { key: "pushover_token", label: "App token", type: "password", saved: "token",
        hint: "Create an application on pushover.net and paste its API token." },
      ] },
      { type: "group", label: "Webhook", ready: (s) => s.webhook_url_set, started: (s) => s.webhook_url_set, fields: [
      { key: "webhook_url", label: "URL", type: "password", url: true, saved: "webhook URL", newPlaceholder: "https://…/api/webhook/grill",
        hint: "Gets a JSON POST for every notification, for Home Assistant, Node-RED and the like." },
      ] },
      { type: "heading", label: "Notify me when" },
      { key: "notify_ready", label: "Ready", type: "toggle" },
      { key: "notify_almost", label: "Almost ready (early warning)", type: "toggle" },
      { key: "notify_outside", label: "Too hot or too cold", type: "toggle" },
      { key: "notify_stall", label: "In the stall", type: "toggle" },
      { key: "notify_step", label: "A step is reached", type: "toggle" },
      { key: "notify_battery", label: "Battery at 20 % and 10 %", type: "toggle" },
      { key: "notify_timer", label: "A timer runs out", type: "toggle" },
    ] },
    { id: "power", title: "Power", fields: [
      { key: "auto_off_minutes", label: "Auto off after", type: "stepper", min: 0, max: 1440, hint: "0 = never", suffix: () => "min" },
      { key: "power_saving", label: "Power saving", type: "toggle",
        hint: "Longer battery life: Wi-Fi sleeps between beacons and the setup hotspot turns off once connected. The device may respond a little slower." },
    ] },
    { id: "mqtt", title: "MQTT", fields: [
      { key: "publish_interval_seconds", label: "MQTT / Opengrill publish interval", type: "stepper", min: 1, max: 60, suffix: () => "s" },
      { key: "mqtt_json", label: "Publish full JSON every interval", type: "toggle" },
      { key: "mqtt_broker", label: "Broker", type: "text", placeholder: "Not used when empty" },
      { key: "mqtt_port", label: "Port", type: "number", min: 1, max: 65535 },
      { key: "mqtt_topic", label: "Topic", type: "text" },
      { key: "mqtt_user", label: "User", type: "text" },
      { key: "mqtt_password", label: "Password", type: "password" },
      { key: "mqtt_ha_discovery", label: "Home Assistant discovery", type: "toggle" },
    ] },
    { id: "opengrill", title: "Opengrill", fields: [
      { key: "opengrill_server", label: "Server", type: "text", placeholder: "Not used when empty",
        hint: "Address of the upcoming Opengrill server by Epiecs. It is not public yet, so leave this empty." },
    ] },
  ];

  const controls = [];      // { set(settings), saver } for every auto-saved field
  const extraCards = [];    // cards added by other scripts
  const savers = [];
  const dimmable = [];      // setting rows that only matter while Beeps is on
  let settings = null;
  let loadError;
  let updateLine;
  let updatesCard;
  let updateVersion = "";   // from the grill status, which the poll keeps current

  // Card ids per desktop column, and the single-column order on phones
  const LAYOUT = [["grill", "alarms", "notify", "display", "power", "updates"], ["presets", "network", "browser", "mqtt", "opengrill"]];
  const PHONE_ORDER = ["grill", "alarms", "presets", "notify", "browser", "display", "power", "network", "mqtt", "opengrill", "updates"];
  const FOLDED = ["network", "mqtt", "opengrill", "browser"];   // fold shut on every visit, to keep the page short
  const footers = {};       // card id -> { build(), fill(settings) }, below the card's fields

  // card: { id, build(), fill(settings) }, id as used in LAYOUT
  function addCard(card) { extraCards.push(card); }
  function addFooter(id, footer) { footers[id] = footer; }
  function current() { return settings; }
  function renderUpdateLine() {
    if (!updateLine) return;
    const text = Format.settingsUpdateLine(updateVersion);
    updateLine.hidden = !text;
    updateLine.querySelector("span").textContent = text;
  }
  function setUpdate(version) { updateVersion = version || ""; renderUpdateLine(); }

  function fill(newSettings) {
    settings = newSettings;
    // A field whose card still has unsaved changes keeps what the user entered
    controls.forEach((control) => { if (!control.saver.hasPending()) control.set(settings); });
    extraCards.forEach((card) => card.fill(settings));
    Object.values(footers).forEach((footer) => footer.fill(settings));
  }

  function labelled(field, input) {
    const wrapper = document.createElement("label");
    wrapper.className = "field";
    const text = document.createElement("span");
    text.textContent = field.label;
    wrapper.append(text, input);
    return wrapper;
  }

  function row(field, control) {
    const wrapper = document.createElement("div");
    wrapper.className = "setting-row";
    const text = document.createElement(control.tagName === "INPUT" ? "label" : "span");
    text.className = "field-label";
    text.textContent = field.label;
    if (control.tagName === "INPUT") {
      control.id = "setting-" + field.key;
      text.htmlFor = control.id;
    }
    wrapper.append(text, control);
    if (field.hint) addHint(wrapper, field.hint);   // wraps onto its own line under the label and control
    if (field.dim) dimmable.push(wrapper);
    return wrapper;
  }

  // The beep rows do nothing while Beeps is off, so they are dimmed (they stay usable)
  function dimBeepRows(beepsOn) {
    dimmable.forEach((wrapper) => wrapper.classList.toggle("dimmed", !beepsOn));
  }

  function addHint(wrapper, text) {
    const hint = document.createElement("p");
    hint.className = "hint";
    hint.textContent = text;
    wrapper.append(hint);
    return hint;
  }

  // A part of a card that folds open, like one notification service: the label and how far it is
  // set up on the row, its fields underneath. Opening one closes the others in the same card.
  function buildGroup(field, saver) {
    const group = document.createElement("details");
    group.className = "settings-group";
    const summary = document.createElement("summary");
    summary.innerHTML = '<span class="settings-group-label"></span><span class="settings-group-state"></span>' +
      '<svg class="icon settings-group-chevron" aria-hidden="true"><use href="#i-chevron"/></svg>';
    summary.querySelector(".settings-group-label").textContent = field.label;
    const state = summary.querySelector(".settings-group-state");
    const body = document.createElement("div");
    body.className = "settings-group-body";
    field.fields.forEach((inner) => body.append(buildField(inner, saver)));
    group.append(summary, body);
    group.addEventListener("toggle", () => {
      if (!group.open || !group.parentElement) return;
      group.parentElement.querySelectorAll(":scope > details.settings-group[open]").forEach((other) => {
        if (other !== group) other.open = false;
      });
    });
    controls.push({ set: (s) => {
      const ready = !!field.ready(s);
      const started = !ready && !!field.started(s);
      state.textContent = ready ? "Set up" : started ? "Not finished" : "Not set up";
      state.dataset.state = ready ? "ready" : started ? "started" : "off";
    }, saver });
    return group;
  }

  function buildField(field, saver) {
    const send = (value, options) => saver.change({ [field.key]: value }, options);

    if (field.type === "group") return buildGroup(field, saver);

    if (field.type === "heading") {
      const heading = document.createElement("h3");
      heading.className = "settings-subtitle";
      heading.textContent = field.label;
      return heading;
    }

    if (field.type === "text" || field.type === "number") {
      const input = document.createElement("input");
      input.type = field.type === "number" ? "number" : "text";
      if (field.maxlength) input.maxLength = field.maxlength;
      if (field.placeholder) input.placeholder = field.placeholder;
      if (field.type === "number") { input.min = field.min; input.max = field.max; input.inputMode = "numeric"; }
      input.addEventListener("change", () => {
        if (field.type === "number") {
          const value = parseInt(input.value, 10);
          if (isNaN(value) || value < field.min || value > field.max) { input.value = settings[field.key]; return; }
          send(value, { immediate: true });
        } else {
          send(input.value.trim(), { immediate: true });
        }
      });
      input.addEventListener("keydown", (event) => { if (event.key === "Enter") input.blur(); });
      const wrapper = labelled(field, input);
      let hint = null;
      if (field.key === "mqtt_topic") hint = addHint(wrapper, "");
      else if (field.hint) addHint(wrapper, field.hint);
      controls.push({ set: (s, force) => {
        if (force || document.activeElement !== input) input.value = s[field.key] ?? "";
        if (hint) hint.textContent = "Topics: " + (s.mqtt_topic || "grilly-plus") + "/" + s.uuid + "/…";
      }, saver });
      return wrapper;
    }

    if (field.type === "password") {
      const input = document.createElement("input");
      input.type = "password";
      input.autocomplete = field.url ? "off" : "new-password";
      input.setAttribute("data-secret", field.saved || "password");
      input.addEventListener("change", () => {
        if (input.value !== "") send(input.value, { immediate: true });
      });
      const wrapper = labelled(field, input);
      const saved = field.saved || "password";     // what the field holds, for the texts
      if (field.hint) addHint(wrapper, field.hint);
      const remove = document.createElement("button");
      remove.type = "button";
      remove.className = "link-button";
      remove.textContent = "Remove saved " + saved;
      remove.addEventListener("click", () => send("", { immediate: true }));
      wrapper.append(remove);
      controls.push({ set: (s) => {
        const isSet = !!s[field.key + "_set"];
        input.placeholder = isSet ? "Saved, type to change" : (field.newPlaceholder || "Not set");
        if (document.activeElement !== input) input.value = "";
        remove.hidden = !isSet;
      }, saver });
      return wrapper;
    }

    if (field.type === "toggle") {
      const input = document.createElement("input");
      input.type = "checkbox";
      input.className = "switch";
      input.setAttribute("role", "switch");
      input.addEventListener("change", () => { send(input.checked); if (field.key === "beep_enabled") dimBeepRows(input.checked); });
      controls.push({ set: (s, force) => {
        if (force || document.activeElement !== input) input.checked = !!s[field.key];
        if (field.key === "beep_enabled") dimBeepRows(input.checked);
      }, saver });
      const wrapper = row(field, input);
      if (field.hint) {
        const hint = document.createElement("p");
        hint.className = "hint";
        hint.textContent = field.hint;
        wrapper.append(hint);
      }
      return wrapper;
    }

    if (field.type === "stepper") {
      const holder = document.createElement("div");
      const stepper = Controls.stepper(holder, {
        min: field.min, max: field.max, label: field.label, suffix: field.suffix || "", onChange: (value) => send(value),
      });
      controls.push({ set: (s, force) => { if (force || !Controls.isEditing(holder)) stepper.set(s[field.key]); }, saver });
      const wrapper = row(field, holder);
      if (field.hint) {
        const hint = document.createElement("p");
        hint.className = "hint";
        hint.textContent = field.hint;
        wrapper.append(hint);
      }
      return wrapper;
    }

    // segmented
    const group = document.createElement("fieldset");
    group.className = "segmented";
    const legend = document.createElement("legend");
    legend.textContent = field.label;
    const options = document.createElement("div");
    options.className = "options";
    field.options.forEach(([value, text]) => {
      const label = document.createElement("label");
      const input = document.createElement("input");
      input.type = "radio";
      input.name = "setting-" + field.key;
      input.value = value;
      input.addEventListener("change", () => send(value));
      const span = document.createElement("span");
      span.textContent = text;
      label.append(input, span);
      options.append(label);
    });
    group.append(legend, options);
    controls.push({ set: (s, force) => {
      if (!force && Controls.isEditing(group)) return;
      group.querySelectorAll("input").forEach((input) => { input.checked = input.value === s[field.key]; });
    }, saver });
    return group;
  }

  function buildCard(def) {
    const card = document.createElement("section");
    card.className = "card settings-card";
    card.innerHTML = '<h2 class="card-title"><span></span><span class="save-note" role="status"></span></h2>';
    card.querySelector(".card-title span").textContent = def.title;
    const note = card.querySelector(".save-note");
    const saver = createSaver({
      send: (fields) => Api.post("/api/settings", fields),
      onStatus: (state, detail) => {
        Controls.showNote(note, state, detail);
        if (state === "saved" && detail) fill(detail);
        // A refused change isn't on the grill: put this card's fields back to what the grill has
        if (state === "error" && settings && !saver.hasPending()) {
          controls.forEach((control) => { if (control.saver === saver) control.set(settings, true); });
        }
      },
    });
    savers.push(saver);
    def.fields.forEach((field) => card.append(buildField(field, saver)));
    if (footers[def.id]) card.append(footers[def.id].build());
    return card;
  }

  // A card that folds shut: its title is the summary, the rest of the card the body
  function fold(card) {
    const details = document.createElement("details");
    details.className = card.className + " settings-fold";
    const summary = document.createElement("summary");
    summary.append(card.children[0]);
    summary.insertAdjacentHTML("beforeend", '<svg class="icon settings-group-chevron" aria-hidden="true"><use href="#i-chevron"/></svg>');
    details.append(summary);
    [...card.children].forEach((child) => details.append(child));
    return details;
  }

  async function show() {
    try {
      fill(await Api.get("/api/settings", 5000));
      loadError.hidden = true;
    } catch (error) {
      loadError.textContent = "Couldn't load the settings: " + error.message;
      loadError.hidden = false;
    }
  }

  function hide() {
    savers.forEach((saver) => saver.flush());
  }

  function mount(el) {
    el.innerHTML = '<h1 class="view-title">Settings</h1><p class="banner" hidden></p>' +
      '<p class="update-line" hidden><span></span><button type="button" class="link-button">Show</button></p>' +
      '<div class="settings-grid"><div class="settings-column"></div><div class="settings-column"></div></div>';
    loadError = el.querySelector(".banner");
    updateLine = el.querySelector(".update-line");
    updateLine.querySelector("button").addEventListener("click", () => {
      if (updatesCard) updatesCard.scrollIntoView({ block: "start", behavior: "smooth" });
    });
    const grid = el.querySelector(".settings-grid");
    const columns = grid.querySelectorAll(".settings-column");
    const cards = {};
    CARDS.forEach((def) => { cards[def.id] = buildCard(def); });
    extraCards.forEach((card) => { cards[card.id] = card.build(); });
    FOLDED.forEach((id) => { if (cards[id]) cards[id] = fold(cards[id]); });
    updatesCard = cards.updates;
    renderUpdateLine();
    // Two fixed columns on wide screens, so a tall card doesn't leave a gap next to it. On phones the
    // columns dissolve and the cards follow PHONE_ORDER.
    LAYOUT.forEach((ids, index) => ids.forEach((id) => {
      cards[id].style.order = String(PHONE_ORDER.indexOf(id));
      columns[index].append(cards[id]);
    }));
    Controls.addPasswordToggles(grid);
  }

  App.register("settings", { mount, show, hide });

  return { addCard, addFooter, fill, current, setUpdate };
})();
