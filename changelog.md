# Changelog (firmware only)

## 26.12.31
Fixes a restart caused by other devices on the network. Install it from Settings > Firmware updates with the `-ota.bin` file, or with the Android app.

### Fixes
- The grill no longer restarts when an mDNS packet (used to find devices by name) confirms the same answer twice while the grill still waits to send it. The framework's mDNS library read an empty list there; the grill now builds that library itself with the missing check

## 26.12.30.1

### Changes
- The grill stays on while a probe is connected or a timer runs. Auto-off used to count a probe below 40 °C that barely changed as idle and ignored running timers. A forgotten probe now drains the battery down to the low-battery cutoff

## 26.12.30
Fixes restarts that also kept the screen on. Install it from Settings > Firmware updates with the `-ota.bin` file, or with the Android app.

### New
- Loxone and MQTT expose each probe's minimum and range status, including lid-open detection
- Loxone and MQTT can set the minimum and maximum separately in either order
- `GET /api/crash` tells where the last crash happened, also after an update or switching off. Only addresses, no memory contents

### Fixes
- The screen no longer stays on because the grill keeps restarting. After a crash it starts dark, as if its timeouts had run out, until a press or an alarm. A timeout of 0 (always on) stays on
- Running out of memory for a moment no longer restarts the grill in two places: an mDNS packet that arrives then is dropped, and the Home Assistant discovery is sent later
- WiFi takes at most 16 sending and 16 receiving buffers from memory instead of 32 each. Those could use up nearly everything that is free
- The Loxone card (Miniserver address and UDP port) shows in Settings. It was built but never put on the page

## 26.12.23.2
Fixes restarts with MQTT in 26.12.23 and 26.12.23.1. **On those versions install this update from a file** (`-ota.bin`) or with the Android app.

### New
- The web app and the grill's screen are in German. The sources stay English: the texts are translated at build time from `i18n/de.json` and `lib/DisplayText`. `GRILLY_LANG=en` builds the English firmware
- With several access points for the same WiFi network, the grill moves to the strongest one. It used to stay on the first one it found until the connection broke. With a weak signal it looks after a minute and then less and less often (at most every 10 minutes), with a good signal not at all, and it only moves for a clear gain. Moving takes a few seconds; it waits while an alarm sounds, a notification is being sent or someone is on the hotspot. `wifi_bssid` in `/api/grill` shows the access point

### Fixes
- With MQTT set up, the grill no longer restarts when memory is short, like during the update check 30 seconds after connecting. The flat MQTT and Loxone values asked for several KB every second and a refused request ended in a restart; they no longer use the heap
- Notifications get about 16 KB more memory for their secure connection: MQTT gives its message buffers back while one is open, and a task that only logged to serial is gone

### Changes
- Updating from GitHub on the grill itself is taken out (card in Settings, daily check, `/api/update/latest`, `/check` and `/install`). The connection needs more memory than the grill has left. Installing a file and updating with the Android app work as before

## 26.12.23.1
Fixes a crash in 26.12.23. Install it from Settings > Firmware updates.

### Fixes
- `GET /api/events` no longer crashes the grill: the status outgrew the stream's fixed 3000 byte buffer in 26.12.23. The buffer now follows the size of the status buffer
- Settings no longer shows every hint twice
- About counts a drain-while-off measurement as meaningful from 10 hours off instead of 12

## 26.12.23
Merged with upstream Grilly+ 2026-12-21.1. Not yet hardware-tested. Install it from Settings > Firmware updates with the `-ota.bin` file.

### Firmware
- Merged upstream bardesss/grilly-plus up to 2026-12-21.1: updating from GitHub, timers and steps, a cook that carries on after a restart, notifications (Telegram, ntfy, Pushover, webhook), Home Assistant discovery, admin password reset, a minified web page and the UI review. Updates and the About links now point at BattloXX/free-grilly
- A cook that was saved is also saved before auto-off and a remote power off

### App
- Back closes the probe editor and stays on the Grill page. It used to change the page behind the open editor

## 26.12.22
Not yet hardware-tested.

### Fixes
- Drain while off no longer mistakes the fuel gauge's state right after waking for charging
- About says why there is no drain reading (off too short, charging, or the gauge reads higher than before) instead of always "need ≥ 1 h off, not charging"
- Switching off for less than an hour keeps the last valid drain measurement

## 2026-12-21.1
A better time to target, and a saved cook that a wrong clock can't throw away. Grills on 2026-11-22 or later install it under Settings > Firmware updates with one tap.

### Firmware
- A wrong time from a device on your WiFi can no longer make the grill throw away a saved cook. On home WiFi only the time from the internet can say a cook is older than 12 hours; without home WiFi a phone on the grill's hotspot can
- On home WiFi without internet, the grill takes the app's time after 2 minutes, so saved timers can still carry on
- When the time arrives late, the hours the grill has been on no longer count as time it was off, which could drop a running cook as too old
- Waking the screen no longer sends a command in the middle of a screen update, which could garble the picture or leave the screen off. A button press during an update shows its page right after it
- Better time to target: it compares the cook with how a typical roast or low and slow cook goes, instead of only looking at the last 10 minutes. It also has an estimate in the stall, and doesn't need a pit probe. Early estimates are marked as rough (`eta_rough` in the API and over MQTT). It comes from simulated cooks and has not been checked against real ones yet
- Install this update between cooks: a cook that was saved by an older version can't be carried on

### App
- The app sends its time again every 30 seconds while the grill doesn't know it, instead of only once
- The page the grill sends is minified: 40 KB instead of 49 KB. Building the firmware now needs Node.js and one `npm ci`

## 26.12.20
### New
- Loxone HTTP/UDP and retained MQTT flat state, MQTT commands, optional full JSON, and authenticated remote power off with offline announcements
- Auto-off after 30 idle minutes by default, with a 60-second audible/display warning, configurable timeout and API countdown
- Configurable MQTT/Opengrill publishing interval (default 5 seconds)
- About rates off-state battery drain and marks measurements shorter than 12 hours

### Fixes
- Enable power saving by default and once for existing installations; default backlight timeout is 2 minutes
- Alarms and early warnings wake the screen and backlight

## 2026-12-21
Fixes for a cook that carries on after a restart: a cleared graph stays cleared, and a factory reset really forgets the old cook. Grills on 2026-11-22 or later install it under Settings > Firmware updates with one tap.

### Firmware
- Clear history in the first 2 minutes after a restart now sticks. The cleared graph used to come back when the grill carried on the saved cook
- After a factory reset the old cook can no longer come back: a save that ran at the same moment could write it again
- `POST /api/time` refuses a time from 2038 on, which the grill's clock can't count to
- Connecting to WiFi no longer waits for a lookup of an internet address, which could take a while on a network without internet
- Two screen updates at the same moment can no longer draw over each other
- The serial log says when saved timers are dropped because the clock is behind the time of the save or that time is unknown, counts only the timers that really carried on, and no longer repeats "saving the cook failed" when the storage can't be used

## 2026-12-05.1
An app that is easier to use next to the grill: clearer messages, a probe editor that starts with what you need, bigger text and touch targets, and better contrast in sunlight. Firmware unchanged apart from the app it serves. Grills on 2026-11-22 or later install it under Settings > Firmware updates with one tap.

### App
- When the grill can't be reached, a failed save in the probe editor now puts the control back to the last value it loaded, instead of keeping what you typed as if it were saved
- The Preset list in the probe editor now says "Pick a preset to set the target" instead of mentioning a food
- A refused save now says what happened in plain words ("Wrong admin password", "The grill is busy, try again", "Could not save") instead of showing the grill's technical message or a status number
- Card details say what they mean: "plugged in 3h 41m" instead of a bare duration, "23.4° to go" without the plus sign, "low 106° · high 118°" under the graph of a probe without an alarm, and the ready time follows your phone's clock style (6:05 PM or 18:05)
- Screen readers: Grill and About now have a heading, the eye button next to a secret says what it shows ("Show topic URL"), the page behind the probe editor can no longer be reached while it is open, and a probe card is no longer announced again every second. The ntfy and webhook URL fields no longer trigger password-manager prompts
- The probe editor title now reads "1 · Brisket" like the card and follows the name as you type. The food list is called "Preset", and "Save as preset" moved down next to Download CSV so it no longer looks like part of that list
- "Send test" in Notifications now says "Set up a service first" under the button while it is greyed out, instead of only in a tooltip
- Both firmware buttons in Settings are now called "Install", the fold-outs (Static IP, Hotspot address, Built-in presets) have a chevron like the other fold-outs, and the Network "Remove saved password" option says it takes effect when you tap Apply
- The icon picker in the probe editor now shows the name of the chosen icon ("Icon: Beef"), and the preset lists in Settings show the same line icons as the cards instead of emoji
- A finished timer chip now has dark text in dark mode, so it is readable on the light red
- The small hotspot icon now shows next to "Hotspot" in the header when the grill is not on WiFi
- Easier to read in sunlight: a disabled main button (Apply, Update) turns grey instead of faded orange, a switch that is off has a dark outline, and input fields have a clearer edge
- Settings: Lid open pause, Early warning, Cucaracha tune, Screen off after, Backlight off after and Opengrill now say in a line what they do. Volume and Brightness show "of 5", and the beep rows are dimmed while Beeps is off
- The bottom tab bar on phones is solid instead of see-through, so Settings switches and labels no longer show through it
- Grill cards: the status and ready time are bigger (15 px), the next-step line is 14 px in the normal text colour instead of grey, and the tab labels are 12 px
- Stopping a timer: the cross is a bigger touch target, a running timer asks "Tap again to stop" before it is cancelled, and a stop that fails says why in the timer. A timer that has finished still goes with one tap
- New timer: the keyboard no longer opens by itself. The quick buttons say "5 min", "10 min" and so on, and tapping one starts the timer right away (with the name if you typed one). Minutes and Name sit below them
- Settings is shorter: Network, MQTT, Opengrill and This browser start folded (tap the title to open). When a firmware update is available, a line at the top of Settings says so and jumps to the update card
- Switching a probe's alarm to Range now starts from a band 10 degrees (18 F) under the target instead of 1 degree. Switching the alarm to Off shows "Alarm off. Undo" for 5 seconds, and Undo puts the target and minimum back
- While the grill restarts after a firmware install or applied network settings, the top bar says "The grill is restarting…" in a neutral colour instead of the red "Can't reach the grill"
- The Grill page says "Connecting to the grill…" until the first answer, and shows the "Can't reach the grill" bar after one failed try when the grill never answered
- The red mute bar now says what is alarming ("Brisket is ready. Tap to mute", "2 alarms. Tap to mute") and stays in the top bar on every page, above the offline bar
- "Saved" and a failed save now show in a line just above the tabs, where you are looking, and a setting that did not save goes back to what the grill has
- After you hide the alarm popup, a new alarm (another probe or a timer) opens it again. Its buttons now say "Mute alarm" and "Hide"
- The probe editor opens with that probe's name, icon and alarm right away instead of the last probe's, looks greyed out until its settings have loaded, and says so with a "Try again" button when they could not be loaded
- When the grill stops answering, the "Can't reach the grill" bar stays at the top of the screen and says when the last reading came in, it shows up sooner, and the temperatures say "old" instead of °C or °F
- The probe editor starts with the alarm, food and target, so you can set a target without scrolling; name, icon, graph and probe type come after. The title, "Saved" and the close button stay at the top while you scroll

## 2026-12-05
More free memory for notifications and the update check, a firmware about 200 KB smaller, and the free memory on the About page. Grills on 2026-11-22 or later install it under Settings > Firmware updates with one tap.

### Changes
- The firmware is about 200 KB smaller (flash 83% to 72% full), which leaves room for new features, and uses about 5 KB less memory
- About > Diagnostics shows the free memory, its largest block and the lowest it has been since the grill started. A secure connection (notifications, the update check) needs about 40 KB free with a 17 KB block
- A grill without MQTT or Opengrill no longer keeps their message buffers: about 24 KB more free memory. With MQTT or Opengrill on, the buffers are set aside once the server is set
- Saving the cook for a restart no longer keeps a second 6 KB copy of it in memory

### Fixes
- A notification and an update check no longer open their secure connections at the same time, and each waits up to 30 seconds for enough free memory instead of failing at once. The serial log shows the free memory before each secure connection
- An update that finishes just after the 5 minute limit is no longer reported as "The update took too long" on the next start; the grill already boots the new firmware
- "Last 30 min" on a probe's graph no longer stays empty after you switch to another probe or clear the history while it was still loading
- The graph of a probe that keeps dropping off no longer grows past its 12 hour limit, which made the app slower over a long cook
- One failed graph load no longer leads to an extra load 5 seconds later when the next one already worked

## 2026-12-03
Fixes for a cook that carries on after a restart, and an honest message when the grill runs out of memory while it sends. Grills on 2026-11-22 or later install it under Settings > Firmware updates with one tap.

### Fixes
- After a restart a timer that ran out just before it (a crash within about 20 seconds) no longer sounds TIME'S UP a second time: the grill saves the cook right after a timer runs out
- A probe that was unplugged when the grill saved no longer fires a step when it's plugged in after the restart; steps it's already past are marked done quietly, like any plug-in
- A probe in the stall keeps "In the stall" through a restart, without a second stall notification
- "Too cold" waits its 30 seconds again after a restart, instead of going off at once
- The first start after this update ignores a cook saved by 2026-11-23 (the saved format changed)
- A test notification or an update check that fails because the grill is low on memory says so, instead of "connection refused". The message carries what was free and the biggest free block, so a report shows how much headroom is missing (#85)

## 2026-11-23
Timers and rest timers, steps like "Wrap at 74 °C", and a cook that carries on after a restart or an empty battery. Grills on 2026-11-22 or later install it under Settings > Firmware updates with one tap.

### New
- Timers: start one on the Grill page with **+ Timer**, a name and the minutes (quick picks 5, 10, 15, 30 and 60). Up to 6 run at once on the grill itself, so they keep going with the app closed. The grill's top bar shows the one that ends first. When one runs out the grill beeps like a probe alarm and shows TIME'S UP with its name until you press the button or mute it; the app shows it in the alarm popup. Timers carry on after a restart
- Rest timer: give a probe a rest time in its editor (Target mode) and a timer "Rest: Brisket" starts by itself when it reaches the target. Picking a food fills in a usual rest time (brisket 60 minutes, steak 5, whole chicken 15); your own presets can have one too
- Phone notifications for timers: "⏰ Flip the ribs: time's up", and for a rest timer "⏰ Brisket: time to slice", with its own switch (**A timer runs out**, on by default). ntfy and Pushover send it with the priority of a probe that is ready
- Home Assistant: a **Next timer** sensor, the time the first running timer ends
- Steps: up to 3 moments before the target per probe, like "Wrap at 74 °C". Add them under the target in the probe editor. When the probe climbs through a step the grill beeps once (switch: **Beep at a step**) and shows it on its screen; the card says "Wrap now". Each step fires once, also when the temperature dips while you wrap
- Steps in presets: brisket, short ribs, pulled pork, pulled lamb shoulder and spare ribs come with "Wrap at 74 °C". Picking a food sets its steps, **Save as preset** keeps them, and the preset form under Settings has them too
- Phone notifications for steps: "🔔 Brisket: time to wrap (74 °C)", with its own switch (**A step is reached**, on by default). ntfy sends it with high priority, Pushover with normal
- The cook carries on after a restart: an empty battery, the button, a crash or a firmware update. The grill saves the graph and what it already beeped about every 5 minutes and right before it switches itself off; started again within 12 hours, the graph goes on with a gap for the time it was off, and a probe that was already ready doesn't beep again. About says "Carried on the cook, off for 23 min". The grill gets the time from the internet on WiFi, or from the app on its hotspot. Timers keep running through the restart; one that ran out while the grill was off sounds TIME'S UP when it's back

### API and MQTT
- `timers` (`id`, `name`, `remaining_s`, `length_s`, `done`, `probe`) and `alarm_timers` in `/api/grill` and the MQTT `grill` topic; `POST /api/timers` and `POST /api/timers/cancel`; a mute also clears the timers that ran out; `timers` in the capabilities
- `rest_minutes` (0 to 180) on each probe in `/api/grill`, `/api/probes` and the MQTT topics, settable through `POST /api/probes` and `/config/probes`; presets can have `rest`
- Presets can have `steps` (`action`, `c`, `f`, at most 3, below the target)
- `steps` (`action`, `temperature`, `done`, `ignored`) and `step_alert` per probe in `/api/probes` and the MQTT `probes` topic, settable through `POST /api/probes` and `/config/probes`; `next_step`, `step_alert` and `step_alert_action` per probe in `/api/grill` and the MQTT `grill` topic; `beep_at_step` in the settings; `steps` in the capabilities
- `notify_step` in the settings; the webhook gets `step` with a `step` object (`action`, `temperature`)
- `notify_timer` in the settings; the webhook gets `timer_done` with a `timer` object (`name`, `probe`); Home Assistant discovery adds `next_timer`
- `clock_known` and `resumed_off_s` in `/api/grill`; `POST /api/time` (`{"epoch": …}`) sets the grill's clock while it doesn't know the time

### Changes
- The API and MQTT buffers for the grill status, probes and settings grew from 4 to 6 KB, so 8 probes with steps and 6 timers fit
- Settings > Notifications is a lot shorter: each service (Telegram, ntfy, Pushover, Webhook) is one row that folds open, with "Set up", "Not finished" or "Not set up" on it. Opening one closes the others

## 2026-11-22.3
Fixes for updating from GitHub and for dialogs with Bitwarden. Grills on 2026-11-22 or later install it under Settings > Firmware updates with one tap.

### Fixes
- Checking for updates could fail with "GitHub's answer couldn't be read (NoMemory)" when a release had long notes. The grill no longer reads the release notes; **What's new in this release** links to them on GitHub instead
- **Check now** gave no feedback: the status stayed as it was until the check was done, and often the app stopped waiting before then. It now says "Checking GitHub…" right away and shows the result when it's in
- With Bitwarden in Firefox or Waterfox, the confirmation dialogs (like Install) and the alarm popup flashed away the moment they opened: Bitwarden moves whatever comes after its own elements at the end of the page, and a moved dialog loses its place on top. The dialogs now go at the start of the page, and come back on top if something moves them anyway

### API
- `notes` is gone from `GET /api/update/latest`

## 2026-11-22.2
Phone notifications (Telegram, ntfy, Pushover, a webhook), Home Assistant discovery, stall and lid-open detection, a forecast on the graph, food icons on the grill screen and your own food presets. Grills on 2026-11-22 or later find this release under Settings > Firmware updates and install it with one tap; older versions install the `-ota.bin` file there.

### Cooking
- The graph on a probe card shows where the cook is going: with a time to target, a dotted forecast runs from the current reading to the target and ends at the clock time it'll be ready ("now … 18:05"). A dot marks the current reading, and the target line has its temperature on it. The lowest-highest label under the graph only stays for probes without an alarm
- Stall detection: when a probe in target mode stays within 1.5° for 20 minutes somewhere between 60 and 80 °C, with the target at least 5° higher, the app shows "In the stall" where the time to target goes and the grill's screen shows STALL. It ends by itself once the temperature climbs again
- Lid open: in range mode, a drop of 8° or more within a minute (opening the lid) holds back the "too low" alarm until the temperature is back within 2° of where it was, or until the lid pause is over. Meanwhile the app says "Lid open" and the grill shows LID instead of LOW. Settings > Alarms > Lid open pause sets the minutes (default 5, 0 = off). With it on, "too low" also has to last 30 seconds before it beeps; "too high" isn't held back

### Notifications and smart home
- Telegram notifications: the grill sends a message when a probe is ready, almost ready (the early warning), too hot or too cold, or goes into the stall, and when the battery drops to 20 % and 10 %. They also go out when the beeper is off or the alarm was muted. Set it up under Settings > Notifications with a bot token from @BotFather and your chat ID, pick the events, and use Send test. A failed message is tried 3 times and the card says why it failed. HTTPS to Telegram is checked against the Mozilla root certificates
- ntfy notifications, next to Telegram: fill in a topic URL (`https://ntfy.sh/your-topic`, or your own ntfy server, also over plain http on your home network) and subscribe to the topic in the ntfy app. An access token is optional; it is tied to the server, so changing the URL to another server without a new token removes it. The topic URL is kept secret like a password, because anyone who knows a topic on ntfy.sh can read along. Ready and outside-the-range messages come with high priority. Send test tries every service that is set up and shows a line for each
- Pushover notifications: paste your user key and the API token of an application you create on pushover.net. Ready and outside-the-range messages come with high priority
- Webhook: every notification also goes as a JSON POST to a URL of your choice, for Home Assistant, Node-RED and the like. The body has the event (`ready`, `almost_ready`, `too_hot`, `too_cold`, `stall`, `battery_low`, `test`), the grill, the message, the unit, the probe (id, name, temperature, target, minimum) and the battery. The URL is kept secret like a password, because a Home Assistant webhook URL is its own key
- Home Assistant discovery: with MQTT set up, the grill shows up in Home Assistant by itself as one device, with the temperature, target, time to target, stall and alarm of every probe, the battery, charging, WiFi signal, alarm, update available and a Mute alarm button. Probes that aren't plugged in show as unavailable, and the whole device when the grill is off. Switch it off under Settings > MQTT to remove the device

### Food icons and presets
- Food icons: every probe can have an icon for what's on it (beef, lamb, pork, poultry, fish, sausage, vegetables, pit or smoker, other). Picking a food sets it, or pick one in the probe editor. The grill shows it on its screen: next to the temperature with one probe, between the probe number and the name with two to four, after the temperature with five to eight. Beef and lamb are now separate groups in the food list
- Your own food presets: Save as preset in the probe editor, or add, edit and delete them under Settings > Food presets. They can be a target or a range, have an icon and a group, and show on top of the Food list. Built-in presets can be switched off or copied. Up to 30, kept on the grill so every phone and browser has the same list

### API and MQTT
- `GET /api/notify` (per service: `{"sending", "telegram": {"set_up", "last"}, "ntfy": {...}, "pushover": {...}, "webhook": {...}}`) and `POST /api/notify/test`; `telegram_token` (write-only, `telegram_token_set`), `telegram_chat_id`, `ntfy_url` (write-only, `ntfy_url_set` and `ntfy_server`), `ntfy_token` (write-only, `ntfy_token_set`), `pushover_user` and `pushover_token` (write-only, `pushover_user_set` and `pushover_token_set`), `webhook_url` (write-only, `webhook_url_set` and `webhook_server`) and `notify_ready`, `notify_almost`, `notify_outside`, `notify_stall`, `notify_battery` in the settings
- `stalled` and `lid_open` for every probe in `/api/grill`, `/api/probes` and the MQTT `grill` and `probes` topics; `lid_pause_minutes` in the settings (0 to 30)
- `mqtt_ha_discovery` in the settings (default on); the retained `<prefix>/<uuid>/status` topic (`online`, or `offline` as the last will); discovery configs under `homeassistant/`
- `type_icon` for every probe in `/api/grill`, `/api/probes` and the MQTT `grill` and `probes` topics, settable through `POST /api/probes` and `/config/probes`
- `GET` and `POST /api/presets`: your own presets and the hidden built-in ones

### Fixes
- With the lid pause on, "too low" could beep right away instead of after 30 seconds below the minimum (about half the time)
- Install from GitHub with an admin password set but not filled in: the confirmation closed and only a small line said why. The app now asks for the password before the confirmation, and scrolls to the field
- When the browser closed the confirmation by itself (Android's back gesture, Escape twice), Install and Apply did nothing until the page was reloaded

## 2026-11-22.1
Alarm dialog, food presets, CSV export and a reset for a forgotten admin password. Grills on 2026-11-22 find this release under Settings > Firmware updates and install it with one tap; older versions install the `-ota.bin` file there.

### Web app
- When an alarm goes off, the app opens a dialog on every page that says which probe and why ("Pulled pork is ready · 95.2°C · target 95°"), with Mute and Close. Close hides it until the next alarm and leaves the grill beeping
- While the page is open it beeps along with the grill, vibrates on Android and shows a bell in the tab title. Settings > This browser switches the sound off for that browser and has a test sound. With the sound on, the page keeps checking every 5 seconds when it's in the background
- Food presets in the probe editor: pick a food, such as steak medium-rare, brisket or chicken breast, and the target temperature fills in, in °C or °F. A probe that still has its default name gets the food's name
- Download CSV in the probe editor saves the whole cook as a spreadsheet file: time and temperature, named after the probe, for example grilly-plus-pulled-pork-2026-11-22-1405.csv

### Updates and security
- Forgot the admin password? Settings > Firmware updates has a link that makes the grill show a 6-digit code on its screen for 5 minutes. Entering it in the app sets a new admin password, or removes it, and keeps every other setting
- A code works once and ends after 5 wrong tries; after 15 wrong tries in total no new code is given until the grill restarts; Cancel in the app or a short press on the button takes the code off the screen

### Grill screen
- Probe names are cut to their space with a ".": the 1-probe screen stops before the target bar, the 2-probe screen before the timer, the 4-probe screen inside its cell
- The 2-probe screen shows the time to target ("in 1:23") right of the temperature
- The 5-8 probe screen shows one decimal like the other screens
- An update error wraps over three lines instead of being cut at 25 characters
- The Info screen cuts long grill names, WiFi names and hotspot passwords at the edge

### API
- `POST /api/admin/reset/start` (shows the code; 409 without an admin password, 429 within a minute of the last code, 423 after too many wrong codes) and `POST /api/admin/reset` with `{"code": "…", "admin_password": "…"}` (403 wrong code with `attempts_left`, 410 no valid code), `POST /api/admin/reset/cancel`; `admin_reset` in the `/api/info` capabilities. Not over MQTT

## 2026-11-22
Update from GitHub. Install this release from Settings > Firmware updates with the `-ota.bin` file; from then on the grill finds and installs new releases itself.

### New
- Update from GitHub: the grill checks the Grilly+ releases once a day and when you tap "Check now". The web app shows "*version* is available" with the release notes, a dot on the Settings tab, and an Install button
- Install restarts the grill into an update mode (WiFi only, dimmed screen, progress bar), downloads the release over HTTPS, checks its size and SHA-256 checksum and restarts into the new version in about a minute. On any failure it keeps the old version and the app shows the reason
- Installing needs at least 30 % battery or the charger, and the admin password when one is set
- The firmware updates card is ordered by the steps: current admin password, update from GitHub, install from a file, and the admin password settings at the bottom
- Confirmations (installing an update, applying network settings) use the app's own dialog instead of the browser's
- Edge no longer shows a second show/hide button in password fields

### API and MQTT
- `GET /api/update/latest`, `POST /api/update/check` (202, 429 when asked again within a minute) and `POST /api/update/install` with `{"version": "…"}` (admin password; 409 when it isn't the offered version, 412 when the battery is too low)
- `update_available` in `/api/grill` and the MQTT `grill` topic; `github_update` in the `/api/info` capabilities

### Other
- Version comparison, release parsing and the battery check have unit tests that run in CI

## 2026-11-17
Battery fix for a grill that is empty after a few weeks switched off. Install it from Settings > Firmware updates with the `-ota.bin` file. Not yet hardware-tested.

### Fixes
- Accidental wakes while switched off (noise on the power button) are filtered by a deep-sleep wake stub before the bootloader or app runs, keeping the power rails held off; they still count in `sleep_wakes_ignored`
- Defined LCD idle levels, released I2C/UART, and isolated probe pins reduce leakage while switched off

### New
- About shows the battery drain while switched off and the ignored wakes during that time, measured by the fuel gauge after at least one hour off; the last result survives restarts and firmware updates
- `/api/grill` reports `off_drain_ua`, `off_hours`, `off_capacity_drop_mah`, `off_wakes_ignored`, and `battery_remaining_mah`

## 2026-10-07.2
Battery fixes. Install it from Settings > Firmware updates with the `-ota.bin` file.

### Fixes
- Less battery drain while switched off: the LCD controller is put to sleep, the buzzer pin is held low, and the display pins are no longer frozen in their active state during deep sleep
- Switching off waits until the power button is released, so the grill can't wake straight back up
- A wake from deep sleep without the button pressed goes straight back to sleep; About and `/api/grill` show how often that happened (`sleep_wakes`, `sleep_wakes_ignored`)

### New
- Power saving (Settings > Power, off by default, also in the Android app): Wi-Fi sleeps between beacons, the CPU runs at 80 MHz, probes are read every second, and the setup hotspot turns off once the home network is connected (it comes back after 60 s without it)
- MQTT and Opengrill wake up less often when no server is set

## 2026-10-07
Compatibility with the Free-Grilly Android app (BattloXX build). Install it from Settings > Firmware updates with the `-ota.bin` file.

### API and MQTT
- `GET /api/events` streams the same status as `/api/grill` as Server-Sent Events once per second (one client; not advertised as the `events` capability yet)
- `GET /api/grill` now reports `uptime_seconds` and a boot-unique `cook_session.id` once history data starts
- `GET /api/info` advertises `cook_session`, `alarm_probe_mute`, and conditional `ota_auth` capabilities
- `POST /api/probes/N/alarm/mute` mutes one sounding probe without stopping other probe alarms

## 2026-09-28.2
Temperature graphs and time to target. Install it from Settings > Firmware updates with the `-ota.bin` file.

### New
- Temperature graph on every probe card: the whole cook, with the target line or range band, and under it the time span and the temperature range
- Large chart in the probe editor (tap a card): temperature labels and grid, a "30 min / Whole cook" switch, and "Clear history" (two taps)
- Time to target: "ready in ~1h 20m" on the card and in the editor, "in 1:20" on the grill's probe screen, and `eta_seconds` in `/api/grill`, `/api/probes` and MQTT. Worked out from the last 10 minutes in target mode; after a sharp drop (lid opened, probe taken out) it's back after about 3 minutes of climbing
- The grill keeps a temperature history per probe: the last 30 minutes at 10-second steps plus the whole cook at a coarser step, in a fixed ~5 KB. It's kept until a restart, until a probe has been unplugged for more than 10 minutes, or until you clear it
- On the grill's screen, the label of a probe whose alarm is sounding blinks
- Low-battery protection: at 5 % or 3.2 V (not charging, confirmed for 15 seconds) the grill beeps three times and switches off cleanly; About shows "Battery empty"
- Settings in two fixed columns on desktops, so a tall card no longer leaves a gap
- The probe editor explains that the calibration offset belongs to the socket, not to the probe

### API and MQTT
- `GET /api/history` (whole cook of all connected probes) and `GET /api/history?probe=N` (plus the last 30 minutes), streamed
- `POST /api/history/clear` with `{"probe_id": N}`, and MQTT `<prefix>/<uuid>/config/clear_history`
- `GET /api/info`: firmware, version, API version and `capabilities`, for apps and integrations
- `last_off_reason` can be `low_battery`

### Other
- Firmware logic (history, time to target, low battery) has unit tests that run in CI
- README: new screenshots, the new features, and a note that Grilly+ is built with AI coding agents

## 2026-09-28.1
Hotfix for 2026-09-28. Everyone who installed 2026-09-28 should update: install it from Settings > Firmware updates with the `-ota.bin` file.

### Fixes
- After upgrading to 2026-09-28 from an older version, all probes showed as unplugged. The new calibration offset was missing from the stored settings and was read as "not a number", which made every reading invalid. A missing or invalid offset now counts as 0, and the stored settings repair themselves on the next save

## 2026-09-28
Tested on a real Grilleye Max. Install it from Settings > Firmware updates with the `-ota.bin` file.

### New
- Reach the grill by name: `http://grilly-plus-xxxxxxxx.local` (mDNS), on your home WiFi and on its own hotspot. The name is on the device's Info screen and the About page, and your router shows it too
- Mute a sounding alarm from the web app (a bar on every page) or over MQTT (`<prefix>/<uuid>/config/mute`)
- The card of the probe that triggered an alarm is highlighted, and `/api/grill` reports `alarm_sounding` and a per-probe `alarm`
- Calibration offset per probe (-10 to +10 °C) in the probe editor, for probes that read a little high or low
- Diagnostics on the About page: why the grill last restarted or switched off, and the battery voltage (`last_reset_reason`, `last_off_reason`, `battery_millivolts` in `/api/grill`)
- Show/hide button on every password field
- The About page shows the hotspot name and address as well as the WiFi address
- Favicon and iPhone home screen icon
- Probe cards are shown two per row on tablets and desktops, so up to 8 probes always fill whole rows

### Fixes
- A failed battery reading is detected and ignored instead of showing 65535 %, so the low battery warning works again
- The early warning beep ("degrees before") no longer pauses probe readings for 2.4 seconds or cuts off other beeps
- The power button is debounced, so electrical noise can't cut a long press short or fake a press
- Data shared between the firmware's tasks (settings, probe names, IP address) is locked while it's changed, preventing rare crashes
- More stack for the probes, alarm and battery tasks
- After a wrong current admin password, correcting it retries the change without typing the new password again

### Other
- Every pull request is built and tested automatically (GitHub Actions)

## 2026-09-27
First Grilly+ release, a fork of Free-Grilly 2026-04-18. Settings are kept when upgrading from Free-Grilly (same settings storage), and the first update can be installed through Free-Grilly's existing /update page.

### New web app
- New web app, built for phones and desktops alike, replacing the Bootstrap pages
    - One dashboard with a card per connected probe: temperature, target or range, progress, "to go" / ready / in range / too low / too high, and how long the probe has been connected
    - Tap a probe card to edit its name, alarm (off, target or range) and probe type, with large steppers; reference values are only shown for custom probes
    - Settings save themselves; network changes (WiFi and hotspot) are collected and applied together with one button after a confirmation
    - WiFi scan in the Network card, sorted by signal
    - Battery (with charging) and WiFi signal indicators with icons, and a banner when the grill can't be reached
    - Dark and light theme following your device, floating navigation bar on phones
    - About view with firmware and connection details and credits to Free-Grilly
    - One compressed page of about 19 KB instead of about 311 KB, cached by the browser until the next firmware update; frees about 290 KB of flash
    - Old page urls (/probes, /settings, /about, /update) redirect into the app
- Save errors are shown instead of "saved successfully", and the entered values are kept

### Firmware updates and security
- Firmware updates are installed from the Settings view (Firmware updates card) with upload progress; the grill restarts by itself and the page reloads. ElegantOTA is removed
- Optional admin password protects firmware updates; changing or removing it needs the current one, and it can't be changed over MQTT
- Only real OTA firmware files are accepted, a -full.bin is refused
- New and factory-reset devices get a generated hotspot password, shown on the device's Info screen; upgraded devices keep their current hotspot password
- Passwords are never returned by the api or published over MQTT
- Web pages on other sites can no longer change settings or install firmware (json-only posts, no CORS for writes, required update header)

### Fixes
- The grill boots straight back up after an update, a factory reset or a crash instead of shutting down
- The backlight switches off at shutdown and the power rails stay off while asleep
- Fixed a crash when a probe is unplugged while its details page is shown on the device
- Empty probe sockets no longer flicker between connected and disconnected or show "nan"
- Alarms no longer replay when a probe is saved (for example after renaming it or an MQTT reconnect)
- "Beep when ready" and "Beep outside target" are respected
- Range alarms of 4 degrees or less re-arm again; a minimum of 0 or below means target mode
- The overview for 5 to 8 probes on the device shows the configured unit instead of always Celsius
- Disabling beeps no longer wipes the saved volume
- The Cucaracha alarm setting is saved
- The settings page no longer saves the DHCP address as a static IP; an incomplete static IP falls back to DHCP
- Switching from a static IP back to DHCP works without a reboot
- The gateway is used as DNS fallback for a static IP
- Restart the display timeouts when settings are saved, so a new brightness stays visible
- Missing keys in api and MQTT updates keep their current value instead of being stored as "null" or 0; values are validated before anything is saved
- The api, MQTT and Opengrill tasks no longer share one json document, which could garble messages or crash the device
- WiFi scan lists at most 20 networks so the response always fits

### MQTT and Opengrill
- Changing the MQTT broker, port, topic or credentials takes effect right away and subscribes to the new config topics
- Reconnects back off from 5 seconds to a minute and stop when MQTT or Opengrill is disabled
- Rejected MQTT config messages are reported on `<prefix>/<uuid>/error`
- Saving probes publishes the probes topic
- Opengrill connects on the Opengrill port instead of the MQTT port

### Api
- `/api/grill` returns `connected_seconds` per probe
- `/api/settings` returns `<name>_password_set` instead of passwords
- New `POST /api/update` for firmware updates

### Other
- Renamed to Grilly+: new defaults for fresh installs (name `Grilly+`, mqtt prefix `grilly-plus`, AP name `GrillyPlus_xxxxxx`), MQTT and Opengrill client ids start with `grilly-plus-`
- Firmware release files are named `grilly-plus-yyyy-mm-dd-*.bin`
- The build platform version is pinned so builds are reproducible
- The release script works on Linux, macOS and Windows and stops on errors
- Development tools: a dev server with mock data, and unit tests for the web app and the build script

## 2026-04-18
- Cleaned up MQTT code
- Cleaned up network code
- Applied tweaks and fixes to wifi init in main to drastically improve connection to wifi on cold boot
- Updated mqtt connect/reconnect behavior with better handling
- Added Opengrill settings to
    - Web settings
    - Api
    - Api documentation
    - Config storage management
- Added opengrill handlers in jsonutilities
- Added opengrill task runner in main loop
- Cleaned up mqtt reconnect code in main loop
- Main loop blocks less for mqtt/opengrill receive loop
- Fixed issue with dns lookups failing
- cleaned up wifi/dns code
- added extra checks that mqtt/opengrill can only connect if wifi connected
- mqtt data is now sent properly when updating probes
- opengrill update is sent when changing the grill name
- opengrill update is sent when probes are updates
- for opengrill we correctly send nullptr for probes that have no minimum temperature

## 2026-03-30
- Fix settings not being able to be updated - #25
- Added easter egg in settings

## 2026-03-22
- Fix display update lock on screen timeout - PR #24 - Thanks @ctrochalakis!
- Fix typo in probe 8 calibration settings loading - PR #23 - Thanks @ctrochalakis!

## 2025-12-27
- Mqtt settings now get applied when changed via api/mqtt/web interface without needing a reload (Enhancement for issue #22)

## 2025-12-22
- Added the option to set the brightness for the backlight of the screen (Enhancement for issue #10)
- The mqtt code now first checks for retained messages from external systems in case of disconnects
- Fixed openapi spec to correctly show probes under the grill endpoint
- Merged Display beta branch (full release notes available under releases)

## 2025-08-26
- Updated the web interface to show the mqtt topics when setting up mqtt
- Updated the documentation with a guide on how to use mqtt

## 2025-08-05
- bugfix for issue #16 due to incorrect buffer sizes

## 2025-08-04 - Deprecated due to bug
- Enhancement for issue #14 to be able to set names for probes
- Fixed but with labels not showing correctly on the main page

## 2025-07-27
- Fix for issue #12 where you could only set custom values for probe 1
- Added support for i-grill probes (Thanks @Robbie1983)

## 2025-07-17
- Fix for issue #7 where Fahrenheit was not displayed on the lcd

## 2025-06-14
- Added the option to set the timeout for the backlight and/or the screen (Enhancement for issue #2)
- Web interface
    - You can now toggle to only view connected probes in the webinterface - Thanks @Bardesss!
    - Added inputs for mqtt and backlight enhancements
- MQTT
    - Fixed bug with string literal used in the wrong location
    - Fixed bug where we forgot to cast to the correct data type
    - Added the option to set a mqtt username and password (Enhancement for issue #4)
- API
    - Added documentation and fields for mqtt user/pass and screen/backlight enhancements

## 2025-06-01
- Fixed bug where stacksize was not big enough to run the factory reset
- Added a config flag that checks if Free-Grilly has internet access

## 2025-05-30

- Internal code refactoring
    - Json data is now in a seperate class for re-use
    - Tweaked heap/stack usage for a more responsive experience
    - And many more
- Added mqtt support
    - free grilly can be configured to use a mqtt broker
- Sending mqtt data
    - send the grill status (wifi/temps) every second `<prefix>/<uuid>/grill`
    - sends a message when probes have been changed `<prefix>/<uuid>/probes`
    - sends a message when settings have been changed `<prefix>/<uuid>/settings`
    - On bootup a message with the retain flag will be published to `probes` and `settings`
- Configurable via mqtt
    - probes configuration can be changed via `<prefix>/<uuid>/config/probes`
    - settings configuration can be changed via `<prefix>/<uuid>/config/settings`
    - Probes and settings will check for a retained mqtt message and apply this if found. Afterwards the retained message will be cleared.
- Mqtt data is sent in json and follows the `openapi` spec
- Web ui has been updated to allow configuring the mqtt broker via the web ui
- API has been updated to allow configuring the mqtt broker via api
- Updated the openapi spec to include the new mqtt data (mqtt topic)

## 2025-05-18

- added support for Maverick ET733 probes (web/backend/api)
- added support for setting a port for the mqtt broker
- Added the mqtt broker url and port to the api + api spec

## 2025-05-16

- firmware version bump to 2025-05-16
- current info screen (wifi/version/..) is now shown after pressing and holding the button for 1 second
- fixed the bug where an alarm sounds when booting or connecting a new probe for probes without a target temperature
