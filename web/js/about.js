// About view: firmware and connection details, the repository, and credits.
(() => {
  const fields = {};

  function fill(status) {
    fields.name.textContent = status.name;
    fields.version.textContent = status.firmware_version;
    fields.wifi.textContent = status.wifi_connected
      ? "Connected to " + status.wifi_ssid
      : "Not connected to WiFi, reachable through the grill's hotspot";
    fields.ip.textContent = status.wifi_connected && status.wifi_ip ? status.wifi_ip : "Not on WiFi";
    // The hotspot is always on, so the grill can always be reached at this address
    fields.hotspot.textContent = status.local_ap_ssid + ", " + status.local_ap_ip;
    // Some Android browsers don't resolve .local names; the IP above still works there
    fields.address.href = "http://" + status.hostname;
    fields.address.textContent = "http://" + status.hostname;
    fields.uuid.textContent = status.unique_id;

    fields.battery.textContent = Format.batteryDiagnostics(status.battery_percentage, status.battery_charging, status.battery_millivolts);
    fields.memory.textContent = Format.memoryText(status.heap_free, status.heap_largest, status.heap_min_free);
    fields.restart.textContent = Format.resetReasonText(status.last_reset_reason);
    fields.off.textContent = Format.offReasonText(status.last_off_reason);
    fields["sleep-wakes"].textContent = status.sleep_wakes;
    fields["sleep-wakes-ignored"].textContent = status.sleep_wakes_ignored;
    fields["off-drain"].textContent = Format.offDrain(status.off_drain_ua, status.off_hours, status.off_capacity_drop_mah);
    fields["off-wakes-ignored"].textContent = status.off_wakes_ignored;
    const resumed = Format.resumeText(status.resumed_off_s);
    fields.resumed.textContent = resumed;
    fields.resumed.hidden = !resumed;
    fields.resumedLabel.hidden = !resumed;
  }

  function mount(el) {
    el.innerHTML =
      '<div class="about">' +
      '  <h1 class="visually-hidden">About</h1>' +
      '  <div class="wordmark about-wordmark">Grilly<b>+</b></div>' +
      '  <dl class="card about-list">' +
      '    <dt>Grill</dt><dd data-about="name"></dd>' +
      '    <dt>Firmware</dt><dd data-about="version"></dd>' +
      '    <dt>WiFi</dt><dd data-about="wifi"></dd>' +
      '    <dt>IP address</dt><dd data-about="ip"></dd>' +
      '    <dt>Address</dt><dd><a data-about="address" target="_blank" rel="noopener"></a></dd>' +
      '    <dt>Hotspot</dt><dd data-about="hotspot"></dd>' +
      '    <dt>UUID</dt><dd data-about="uuid"></dd>' +
      '  </dl>' +
      '  <h2 class="card-title"><span>Diagnostics</span></h2>' +
      '  <dl class="card about-list">' +
      '    <dt>Battery</dt><dd data-about="battery"></dd>' +
      '    <dt>Memory</dt><dd data-about="memory"></dd>' +
      '    <dt>Last restart</dt><dd data-about="restart"></dd>' +
      '    <dt>Last switched off</dt><dd data-about="off"></dd>' +
      '    <dt>Deep-sleep wakes</dt><dd data-about="sleep-wakes"></dd>' +
      '    <dt>Ignored wakes</dt><dd data-about="sleep-wakes-ignored"></dd>' +
      '    <dt>Drain while off</dt><dd data-about="off-drain"></dd>' +
      '    <dt>Ignored wakes while off</dt><dd data-about="off-wakes-ignored"></dd>' +
      '    <dt data-about="resumedLabel" hidden>Last start</dt><dd data-about="resumed" hidden></dd>' +
      '  </dl>' +
      '  <p><a class="button" href="https://github.com/BattloXX/free-grilly" target="_blank" rel="noopener">Grilly+ on GitHub</a></p>' +
      '  <p class="hint">Grilly+ is a fork of <a href="https://github.com/epiecs/free-grilly" target="_blank" rel="noopener">Free-Grilly</a> ' +
      'by <a href="https://github.com/epiecs" target="_blank" rel="noopener">Epiecs</a> and ' +
      '<a href="https://questum.be" target="_blank" rel="noopener">Questum</a>.</p>' +
      '</div>';
    el.querySelectorAll("[data-about]").forEach((dd) => { fields[dd.dataset.about] = dd; });
    App.onStatus(fill);
  }

  App.register("about", { mount });
})();
