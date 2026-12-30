"""Mock grill API for tools/dev_server.py --mock: realistic data for development and screenshots."""
import base64
import json
import re
import time
import urllib.parse

START = time.time()

# Mock-only: set True to make /api/grill report alarm_sounding, cleared by /api/alarm/mute.
# POST /api/_mock/alarm sets it True, for testing the web app's mute control without real hardware.
ALARM_SOUNDING = False
# Mock-only: probe_id that /api/grill reports as the cause of the sounding alarm, cleared with it.
ALARM_PROBE_ID = None

# Timers like the grill keeps them: {"id", "name", "length_s", "started", "probe", "done_at"}.
# POST /api/timers starts one (a length in seconds is allowed with "seconds", mock-only, for testing).
TIMERS = []
TIMER_IDS = [0]


def timers_status():
    """Runs out the timers that are due (and sounds the alarm for them), drops ones done for 10 minutes."""
    global ALARM_SOUNDING
    now = time.time()
    for timer in list(TIMERS):
        if timer["done_at"] is None and now - timer["started"] >= timer["length_s"]:
            timer["done_at"] = now
            ALARM_SOUNDING = True
        elif timer["done_at"] is not None and now - timer["done_at"] >= 600:
            TIMERS.remove(timer)
    return [{"id": t["id"], "name": t["name"], "probe": t["probe"], "length_s": t["length_s"],
             "remaining_s": 0 if t["done_at"] is not None else int(t["length_s"] - (now - t["started"]) + 0.999),
             "done": t["done_at"] is not None} for t in TIMERS]


def start_timer(body):
    try:
        parsed = json.loads(body or "")
    except ValueError:
        parsed = None
    if not isinstance(parsed, dict) or not (isinstance(parsed.get("minutes"), int) or isinstance(parsed.get("seconds"), int)):
        return 400, {"error": "Send a name and whole minutes"}
    name = parsed.get("name") or ""
    if not isinstance(name, str) or len(name.encode("utf-8")) > 24:
        return 400, {"error": "name should be at most 24 characters"}
    seconds = parsed["seconds"] if isinstance(parsed.get("seconds"), int) else parsed["minutes"] * 60
    if "seconds" not in parsed and not 1 <= parsed["minutes"] <= 1440:
        return 400, {"error": "minutes should be 1 to 1440"}
    timers_status()
    if len(TIMERS) >= 6:
        return 409, {"error": "At most 6 timers"}
    TIMER_IDS[0] = TIMER_IDS[0] % 255 + 1
    TIMERS.append({"id": TIMER_IDS[0], "name": name or "Timer", "length_s": seconds, "started": time.time(),
                   "probe": 0, "done_at": None})
    return 201, next(t for t in timers_status() if t["id"] == TIMER_IDS[0])


SETTINGS = {
    "name": "Big Green Egg", "uuid": "43c62ed2-4dc0-41a5-8f71-16db60155739", "firmware_version": "26.09.27",
    "temperature_unit": "celcius", "beep_enabled": True, "beep_volume": 4, "beep_degrees_before": 5, "beep_at_step": True, "lid_pause_minutes": 5,
    "telegram_token_set": False, "telegram_chat_id": "",
    "ntfy_url_set": False, "ntfy_server": "", "ntfy_token_set": False,
    "pushover_user_set": False, "pushover_token_set": False, "webhook_url_set": False, "webhook_server": "", "notify_ready": True, "notify_almost": True,
    "notify_outside": True, "notify_stall": True, "notify_battery": True, "notify_timer": True, "notify_step": True,
    "beep_outside_target": True, "beep_on_ready": True, "cucaracha_enabled": False,
    "screen_timeout_minutes": 0, "backlight_timeout_minutes": 5, "backlight_brightness": 4,
    "power_saving": False,
    "loxone_host": "", "loxone_udp_port": 7000,
    "opengrill_server": "", "mqtt_broker": "192.168.1.10", "mqtt_port": 1883, "mqtt_topic": "grilly-plus",
    "mqtt_user": "grill", "mqtt_password_set": True, "mqtt_ha_discovery": True,
    "wifi_ssid": "HomeNet", "wifi_ip": "0.0.0.0", "wifi_subnet": "0.0.0.0", "wifi_gateway": "0.0.0.0",
    "wifi_dns": "0.0.0.0", "wifi_password_set": True,
    "local_ap_ssid": "GrillyPlus_A1B2C3", "local_ap_ip": "192.168.200.10", "local_ap_subnet": "255.255.255.0",
    "local_ap_gateway": "192.168.200.10", "local_ap_password_set": True, "admin_password_set": False,
}

# Mock-only: the update offered by "GitHub". check flips state to "checking" for 3 s; install "finishes" after 20 s.
UPDATE_LATEST = "26.10.03"
UPDATE_CHECKED_AT = time.time() - 2 * 3600
UPDATE_CHECKING_UNTIL = 0.0
LAST_CHECK_REQUEST = 0.0
INSTALL_DONE_AT = None
MOCK_START_VERSION = SETTINGS["firmware_version"]


def reset_update():
    global UPDATE_CHECKED_AT, UPDATE_CHECKING_UNTIL, LAST_CHECK_REQUEST, INSTALL_DONE_AT
    UPDATE_CHECKED_AT = time.time() - 2 * 3600
    UPDATE_CHECKING_UNTIL = 0.0
    LAST_CHECK_REQUEST = 0.0
    INSTALL_DONE_AT = None
    SETTINGS["firmware_version"] = MOCK_START_VERSION


def finish_install_when_due():
    if INSTALL_DONE_AT is not None and time.time() >= INSTALL_DONE_AT:
        SETTINGS["firmware_version"] = UPDATE_LATEST


def update_available():
    finish_install_when_due()
    return UPDATE_LATEST if SETTINGS["firmware_version"] != UPDATE_LATEST else ""


def update_latest():
    available = update_available() != ""
    return {
        "current": SETTINGS["firmware_version"], "latest": UPDATE_LATEST, "available": available,
        "checked_seconds_ago": int(time.time() - UPDATE_CHECKED_AT),
        "state": "checking" if time.time() < UPDATE_CHECKING_UNTIL else "idle", "error": "",
        "size": 1262368, "last_install_error": "",
    }


PROBES = [
    {"probe_id": 1, "name": "Brisket", "target_temperature": 95.0, "minimum_temperature": 0.0, "connected": True,
     "type_icon": "beef", "probe_type": "grilleye_iris", "reference_kohm": 100, "reference_celcius": 25, "reference_beta": 4250,
     "offset_celcius": 0.0, "rest_minutes": 60, "steps": [{"action": "Wrap", "temperature": 74}]},
    {"probe_id": 2, "name": "Ribs", "target_temperature": 93.0, "minimum_temperature": 88.0, "connected": True,
     "type_icon": "pork", "probe_type": "grilleye_iris", "reference_kohm": 100, "reference_celcius": 25, "reference_beta": 4250,
     "offset_celcius": 0.0, "rest_minutes": 0, "steps": []},
    {"probe_id": 3, "name": "Grill", "target_temperature": 0.0, "minimum_temperature": 0.0, "connected": True,
     "type_icon": "pit", "probe_type": "maverick_et733", "reference_kohm": 200, "reference_celcius": 25, "reference_beta": 4250,
     "offset_celcius": 0.0, "rest_minutes": 0, "steps": []},
] + [
    {"probe_id": n, "name": "Probe %d" % n, "target_temperature": 0.0, "minimum_temperature": 0.0, "connected": False,
     "type_icon": "", "probe_type": "grilleye_iris", "reference_kohm": 100, "reference_celcius": 25, "reference_beta": 4250,
     "offset_celcius": 0.0, "rest_minutes": 0, "steps": []}
    for n in range(4, 9)
]

CONNECTED_AT = {1: START - 18720, 2: START - 13200, 3: START - 19200}
BASE_TEMPERATURE = {1: 71.4, 2: 90.2, 3: 118.0}

# Own food presets and hidden built-in ids, like the grill keeps them
PRESETS = {"presets": [{"name": "Pit, low and slow", "type": "pit", "c": 121, "f": 250, "min_c": 107, "min_f": 225}],
           "hidden": []}


def clean_presets(value):
    """The grill's checks (lib/Presets), returns (clean list, error)."""
    if not isinstance(value, list):
        return None, "presets should be a list"
    if len(value) > 30:
        return None, "At most 30 presets"
    out = []
    number = lambda v: isinstance(v, (int, float)) and not isinstance(v, bool)
    for i, item in enumerate(value, 1):
        name = item.get("name") if isinstance(item, dict) else None
        if not isinstance(name, str) or not 1 <= len(name.encode()) <= 24:
            return None, "name should be 1 to 24 characters (preset %d)" % i
        if item.get("type", "") not in FOOD_TYPES:
            return None, "type should be empty or a food type (preset %d)" % i
        if not (number(item.get("c")) and 1 <= item["c"] <= 300 and number(item.get("f")) and 34 <= item["f"] <= 572):
            return None, "c should be 1 to 300 and f 34 to 572 (preset %d)" % i
        rest = item.get("rest", 0)
        if rest is None:
            rest = 0
        if not isinstance(rest, int) or isinstance(rest, bool) or not 0 <= rest <= 180:
            return None, "rest should be 0 to 180 minutes (preset %d)" % i
        clean = {k: item[k] for k in ("name", "group", "type", "c", "f", "min_c", "min_f", "rest") if item.get(k) not in (None, "", 0)}
        if ("min_c" in clean) != ("min_f" in clean):
            return None, "min_c and min_f go together (preset %d)" % i
        if "min_c" in clean and not (clean["min_c"] < clean["c"] and clean["min_f"] < clean["f"]):
            return None, "min_c and min_f should be below c and f (preset %d)" % i
        steps, error = clean_preset_steps(item.get("steps"), item["c"], item["f"], i)
        if error:
            return None, error
        if steps and "min_c" not in clean:
            clean["steps"] = steps
        out.append(clean)
    return out, ""


def clean_preset_steps(steps, c, f, i):
    """A preset's steps as the grill checks them (lib/Presets): (sorted copy, error)."""
    if steps is None:
        return [], ""
    if not isinstance(steps, list) or len(steps) > 3:
        return None, "steps: at most 3 (preset %d)" % i
    out = []
    whole = lambda v: isinstance(v, int) and not isinstance(v, bool)
    for step in steps:
        action = step.get("action") if isinstance(step, dict) else None
        if (not isinstance(action, str) or not 1 <= len(action.encode()) <= 16
                or any(ord(ch) < 0x20 or ch in "|:" for ch in action)):
            return None, "steps need an action of 1 to 16 characters (preset %d)" % i
        if not (whole(step.get("c")) and 1 <= step["c"] < c and whole(step.get("f")) and 1 <= step["f"] < f):
            return None, "steps should be below c and f (preset %d)" % i
        out.append({"action": action, "c": step["c"], "f": step["f"]})
    return sorted(out, key=lambda s: s["c"]), ""


FOOD_TYPES = ("", "beef", "lamb", "pork", "poultry", "fish", "sausage", "vegetables", "pit", "other")

# Mock-only: probe_id -> time.time() when its history was cleared via /api/history/clear
CLEARED_AT = {}


def temperature(probe):
    if not probe["connected"]:
        return 0.0
    drift = (time.time() - START) / 600.0
    return round(BASE_TEMPERATURE[probe["probe_id"]] + drift + probe.get("offset_celcius", 0.0), 1)


def history_values(probe, interval, count_limit):
    """Tenths of a degree, oldest first, every `interval` seconds up to now."""
    started = max(CONNECTED_AT[probe["probe_id"]], CLEARED_AT.get(probe["probe_id"], 0))
    now = time.time()
    count = min(int((now - started) // interval), count_limit)
    values = []
    for i in range(count):
        taken = now - (count - i) * interval
        # A warm-up from room temperature over the first 40 minutes, then the same drift as temperature()
        warmup = min(1.0, (taken - started) / 2400.0)
        base = 20.0 + (BASE_TEMPERATURE[probe["probe_id"]] - 20.0) * warmup
        values.append(round((base + (taken - START) / 600.0 + probe.get("offset_celcius", 0.0)) * 10))
    return values


def history(only_probe=None):
    result = []
    for p in PROBES:
        if not p["connected"] or (only_probe and p["probe_id"] != only_probe):
            continue
        coarse_values = history_values(p, 60, 119)
        entry = {"probe_id": p["probe_id"],
                  "coarse": {"interval": 60, "age": 20 if coarse_values else 0, "values": coarse_values}}
        if only_probe:
            fine_values = history_values(p, 10, 180)
            entry["fine"] = {"interval": 10, "age": 3 if fine_values else 0, "values": fine_values}
        result.append(entry)
    return {"probes": result}


# The saved ntfy topic URL, only ntfy_url_set and ntfy_server are in SETTINGS (like the grill)
NTFY_URL = ""


def ntfy_server(value):
    match = re.match(r"^(https?://[^\s?#@/]+(?:/[^\s?#@]*)?)/[A-Za-z0-9_-]{1,64}$", (value or "").strip())
    return match.group(1).lower() if match else ""


# The saved webhook URL, only webhook_url_set and webhook_server are in SETTINGS (like the grill)
WEBHOOK_URL = ""


def url_server(value):
    match = re.match(r"^(https?://[^\s/?#@\\]+)(/\S*)?$", (value or "").strip())
    return match.group(1).lower() if match else ""


# The last notification per service: {"at": seconds, "error": "", "test": bool}, sent 2 s after it was queued
NOTIFY_LAST = {}


def notify_set_up():
    return {"telegram": bool(SETTINGS["telegram_token_set"] and SETTINGS["telegram_chat_id"]),
            "ntfy": bool(NTFY_URL),
            "pushover": bool(SETTINGS["pushover_user_set"] and SETTINGS["pushover_token_set"]),
            "webhook": bool(WEBHOOK_URL)}


def notify_status():
    now = time.time()
    result = {"sending": any(now < last["at"] for last in NOTIFY_LAST.values())}
    for service, set_up in notify_set_up().items():
        last = NOTIFY_LAST.get(service)
        if last is None or now < last["at"]:
            result[service] = {"set_up": set_up, "last": None}
        else:
            result[service] = {"set_up": set_up, "last": {"ok": last["error"] == "", "error": last["error"],
                                                          "seconds_ago": int(now - last["at"]), "test": last["test"]}}
    return result


def notify_error(service):
    """Mock: Telegram chat ID "0" and an ntfy topic ending in "-denied" play a refused message."""
    if service == "telegram" and SETTINGS["telegram_chat_id"] == "0":
        return "Telegram: Bad Request: chat not found, check the chat ID and send the bot a message first"
    if service == "ntfy" and NTFY_URL.endswith("-denied"):
        return "ntfy: forbidden, check the access token"
    if service == "webhook" and WEBHOOK_URL.endswith("/missing"):
        return "The webhook answered 404"
    return ""


# Mock-only: probe_ids that report stalled, toggled with POST /api/_mock/stall {"probe_id": n}
STALLED = set()


def eta_seconds(probe):
    """The mock's curve rises 0.1 degree per minute; only target mode below the target has an eta."""
    if not probe["connected"] or probe["target_temperature"] <= 0 or probe["minimum_temperature"] > 0:
        return -1
    remaining = probe["target_temperature"] - temperature(probe)
    if remaining <= 0:
        return -1
    eta = int(remaining / 0.1 * 60)
    return -1 if eta > 86400 else eta


def eta_rough(probe):
    """Like the firmware for a cook that started at 5 degrees: rough until 70 % of the way, 85 % for low and slow."""
    if eta_seconds(probe) < 0:
        return False
    target = probe["target_temperature"]
    return (temperature(probe) - 5) / (target - 5) < (0.85 if target >= 87.5 else 0.70)


# The grill's clock (NTP or the app's), and how long it was off when it carried on a cook
CLOCK_KNOWN = False     # like a grill on its hotspot: the app sends its clock
RESUMED_OFF_S = 1380    # -1 not resumed, -2 resumed with an unknown gap, else seconds


def grill():
    return {
        "name": SETTINGS["name"], "unique_id": SETTINGS["uuid"], "firmware_version": SETTINGS["firmware_version"],
        "update_available": update_available(),
        "hostname": "grilly-plus-%s.local" % SETTINGS["uuid"].replace("-", "")[:8].lower(),
        "battery_percentage": 82, "battery_charging": True, "battery_millivolts": 3950,
        "heap_free": 63488, "heap_largest": 45056, "heap_min_free": 38912,
        "last_reset_reason": "software", "last_off_reason": "update", "sleep_wakes": 3, "sleep_wakes_ignored": 1,
        "off_drain_ua": 3200, "off_hours": 18.5, "off_capacity_drop_mah": 59,
        "off_wakes_ignored": 1, "battery_remaining_mah": 1541,
        "uptime_seconds": int(time.time() - START), "cook_session": {"id": "c-1a2b3c4d-0001"},
        "clock_known": CLOCK_KNOWN, "resumed_off_s": RESUMED_OFF_S,
        "wifi_connected": True, "wifi_ssid": SETTINGS["wifi_ssid"],
        "wifi_ip": "192.168.1.50", "wifi_signal": -58, "wifi_bssid": "A4:2B:B0:12:34:56",
        "local_ap_ssid": SETTINGS["local_ap_ssid"], "local_ap_ip": SETTINGS["local_ap_ip"], "temperature_unit": SETTINGS["temperature_unit"],
        "timers": timers_status(),
        "alarm_sounding": ALARM_SOUNDING,
        "alarm_timers": sum(1 << i for i, t in enumerate(TIMERS) if t["done_at"] is not None) if ALARM_SOUNDING else 0,
        "probes": [
            {"probe_id": p["probe_id"], "name": p["name"], "temperature": temperature(p),
             "minimum_temperature": p["minimum_temperature"], "target_temperature": p["target_temperature"],
             "connected": p["connected"],
             "connected_seconds": int(time.time() - CONNECTED_AT[p["probe_id"]]) if p["connected"] else 0,
             "alarm": p["probe_id"] == ALARM_PROBE_ID, "eta_seconds": eta_seconds(p), "eta_rough": eta_rough(p),
             "stalled": p["probe_id"] in STALLED, "lid_open": False, "type_icon": p["type_icon"],
             "rest_minutes": p["rest_minutes"], "next_step": next_step(p), "step_alert": -1, "step_alert_action": ""}
            for p in PROBES
        ],
    }


def sse_frame(obj):
    """Format one JSON object as an SSE data frame."""
    return "data: " + json.dumps(obj, separators=(",", ":")) + "\n\n"


def check_steps(steps, target, kept=()):
    """The grill's checks (lib/ProbeSteps), returns the error or "". A temperature in kept (the
    stored steps) may stay at or above the target: it was below it when it was set."""
    if not isinstance(steps, list):
        return "steps should be a list"
    if len(steps) > 3:
        return "At most 3 steps"
    for step in steps:
        action = step.get("action") if isinstance(step, dict) else None
        if (not isinstance(action, str) or not 1 <= len(action.encode()) <= 16
                or any(ord(c) < 0x20 or c in "|:" for c in action)):
            return "A step needs an action of 1 to 16 characters"
        temperature = step.get("temperature")
        if not isinstance(temperature, int) or isinstance(temperature, bool) or temperature < 1:
            return "A step should be 1 or more degrees"
        if temperature >= target and temperature not in kept:
            return "A step should be below the target"
    return ""


def step_list(p):
    """The steps as /api/probes shows them; done = the temperature is past it (good enough for a mock)."""
    now = temperature(p)
    return [{"action": s["action"], "temperature": s["temperature"],
             "done": now >= s["temperature"], "ignored": s["temperature"] >= p["target_temperature"]}
            for s in p["steps"]]


def next_step(p):
    if not (p["target_temperature"] > 0 and p["minimum_temperature"] <= 0):
        return None
    return next(({"action": s["action"], "temperature": s["temperature"]}
                 for s in step_list(p) if not s["done"] and not s["ignored"]), None)


def probes():
    return [dict(p, temperature=temperature(p), eta_seconds=eta_seconds(p), eta_rough=eta_rough(p), stalled=p["probe_id"] in STALLED, lid_open=False,
                 steps=step_list(p), step_alert=-1)
            for p in PROBES]


# Kept here because SETTINGS only says whether it is set, like the firmware
ADMIN_PASSWORD = ""

# Mock-only: the "code on the grill's screen" for resetting the admin password is always 123456.
# Same rules as the firmware (lib/AdminReset): 5 minutes, 5 tries, a new code a minute after the last.
RESET_CODE = "123456"
RESET_STARTED_AT = None
RESET_ACTIVE = False
RESET_ATTEMPTS = 0
RESET_WRONG_TOTAL = 0   # wrong tries over all codes; 15 lock the reset until a restart

# Same limits as the firmware (lib/JsonUtilities)
NUMBER_LIMITS = {"beep_volume": (0, 5), "backlight_brightness": (0, 5), "mqtt_port": (1, 65535)}


def admin_authorized(headers):
    """True when no admin password is set, or the request has it as Basic auth with user admin."""
    if ADMIN_PASSWORD == "":
        return True
    expected = "Basic " + base64.b64encode(("admin:" + ADMIN_PASSWORD).encode("utf-8")).decode("ascii")
    return (headers or {}).get("Authorization") == expected


WIFI_SCAN = [
    {"ssid": "HomeNet", "signal_strength": -52, "auth_method": "wpa2_psk"},
    {"ssid": "HomeNet-Guest", "signal_strength": -61, "auth_method": "wpa2_psk"},
    {"ssid": "Neighbours", "signal_strength": -78, "auth_method": "wpa2_wpa3_psk"},
    {"ssid": "Cafe Free WiFi", "signal_strength": -86, "auth_method": "open"},
]


def handle(method, path, body, headers=None, query=""):
    """Returns (status, json_body) for an /api request."""
    global ADMIN_PASSWORD, ALARM_SOUNDING, ALARM_PROBE_ID, NTFY_URL, WEBHOOK_URL, CLOCK_KNOWN
    global UPDATE_CHECKED_AT, UPDATE_CHECKING_UNTIL, LAST_CHECK_REQUEST, INSTALL_DONE_AT
    global RESET_STARTED_AT, RESET_ACTIVE, RESET_ATTEMPTS, RESET_WRONG_TOTAL
    headers = headers or {}
    finish_install_when_due()
    if INSTALL_DONE_AT is not None and SETTINGS["firmware_version"] != UPDATE_LATEST and path in ("/api/grill", "/api/info"):
        return 503, {"error": "The grill is updating"}   # the real grill doesn't answer while it restarts
    if method == "POST" and path in ("/api/admin/reset/start", "/api/admin/reset/cancel", "/api/admin/reset"):
        if "json" not in headers.get("Content-Type", ""):
            return 415, {"error": "Content-Type should be application/json"}
        now = time.time()
        active = RESET_ACTIVE and now - RESET_STARTED_AT < 300
        if path == "/api/admin/reset/cancel":
            RESET_ACTIVE = False
            return 200, {"success": True}
        if path == "/api/admin/reset/start":
            if ADMIN_PASSWORD == "":
                return 409, {"error": "No admin password is set"}
            if not active:
                if RESET_WRONG_TOTAL >= 15:
                    return 423, {"error": "Too many wrong codes. Restart the grill to try again"}
                if RESET_STARTED_AT is not None and now - RESET_STARTED_AT < 60:
                    return 429, {"error": "Wait a minute before asking for a new code"}
                RESET_STARTED_AT, RESET_ACTIVE, RESET_ATTEMPTS = now, True, 0
            return 202, {"seconds_left": int(300 - (now - RESET_STARTED_AT))}
        try:
            data = json.loads(body or b"{}")
        except ValueError:
            data = None
        if not isinstance(data, dict) or not isinstance(data.get("code"), str):
            return 400, {"error": "Body should be json with the code"}
        password = data.get("admin_password") or ""
        if len(password) > 64:
            return 400, {"error": "admin_password can be at most 64 characters"}
        if not active:
            return 410, {"error": "The code is no longer valid, ask for a new one"}
        if data["code"] != RESET_CODE:
            RESET_ATTEMPTS += 1
            RESET_WRONG_TOTAL += 1
            left = min(5 - RESET_ATTEMPTS, 15 - RESET_WRONG_TOTAL)
            if left <= 0:
                RESET_ACTIVE = False
                return 403, {"error": "Wrong code. That was the last try, ask for a new one", "attempts_left": 0}
            return 403, {"error": "Wrong code", "attempts_left": left}
        RESET_ACTIVE = False
        ADMIN_PASSWORD = password
        SETTINGS["admin_password_set"] = password != ""
        return 200, {"success": True}
    if method == "GET" and path == "/api/update/latest":
        return 200, update_latest()
    if method == "POST" and path == "/api/update/check":
        if time.time() - LAST_CHECK_REQUEST < 60:
            return 429, {"error": "Checked less than a minute ago"}
        LAST_CHECK_REQUEST = time.time()
        UPDATE_CHECKING_UNTIL = LAST_CHECK_REQUEST + 3
        UPDATE_CHECKED_AT = UPDATE_CHECKING_UNTIL
        return 202, {"success": True}
    if method == "POST" and path == "/api/update/install":
        if "json" not in headers.get("Content-Type", ""):
            return 415, {"error": "Content-Type should be application/json"}
        if not admin_authorized(headers):
            return 401, {"error": "Wrong admin password"}
        try:
            version = json.loads(body or b"{}").get("version")
        except (ValueError, AttributeError):
            return 400, {"error": "Could not deserialize json"}
        if update_available() == "" or version != UPDATE_LATEST:
            return 409, {"error": "That version isn't on offer, check for updates first"}
        INSTALL_DONE_AT = time.time() + 20
        return 202, {"success": True}
    if method == "GET" and path == "/api/grill":
        return 200, grill()
    if method == "GET" and path == "/api/history":
        params = urllib.parse.parse_qs(query)
        if "probe" in params:
            probe_id = int(params["probe"][0]) if params["probe"][0].isdigit() else 0
            if not 1 <= probe_id <= 8:
                return 400, {"error": "probe should be 1 to 8"}
            return 200, history(probe_id)
        return 200, history()
    if method == "POST" and path == "/api/history/clear":
        if not (headers or {}).get("Content-Type", "").startswith("application/json"):
            return 415, {"error": "Content-Type should be application/json"}
        try:
            parsed = json.loads(body or b"{}")
            if not isinstance(parsed, dict):
                raise ValueError("not an object")
        except ValueError:
            return 400, {"error": "Could not deserialize json"}
        probe_id = int(parsed.get("probe_id", 0))
        if not 1 <= probe_id <= 8:
            return 400, {"error": "probe_id should be between 1 and 8"}
        CLEARED_AT[probe_id] = time.time()
        return 200, {"success": True}
    if method == "POST" and path == "/api/time":
        if not headers.get("Content-Type", "").startswith("application/json"):
            return 415, {"error": "Content-Type should be application/json"}
        try:
            epoch = json.loads(body or "{}").get("epoch")
        except (ValueError, AttributeError):
            epoch = None
        if not isinstance(epoch, int) or isinstance(epoch, bool) or epoch <= 1700000000:
            return 400, {"error": "epoch should be the seconds since 1970"}
        if CLOCK_KNOWN:
            return 409, {"error": "The grill already knows the time"}
        CLOCK_KNOWN = True
        return 200, {"success": True}
    if method == "POST" and path == "/api/alarm/mute":
        if not (headers or {}).get("Content-Type", "").startswith("application/json"):
            return 415, {"error": "Content-Type should be application/json"}
        ALARM_SOUNDING = False
        ALARM_PROBE_ID = None
        TIMERS[:] = [t for t in TIMERS if t["done_at"] is None]
        return 200, {"success": True}
    probe_alarm_mute = re.fullmatch(r"/api/probes/(\d+)/alarm/mute", path)
    if method == "POST" and probe_alarm_mute:
        if not (headers or {}).get("Content-Type", "").startswith("application/json"):
            return 415, {"error": "Content-Type should be application/json"}
        probe_id = int(probe_alarm_mute.group(1))
        if not 1 <= probe_id <= 8:
            return 400, {"error": "probe should be 1 to 8"}
        if ALARM_PROBE_ID == probe_id:
            ALARM_PROBE_ID = None
            ALARM_SOUNDING = False
        return 200, {"success": True}
    if method == "POST" and path == "/api/timers":
        if not headers.get("Content-Type", "").startswith("application/json"):
            return 415, {"error": "Content-Type should be application/json"}
        return start_timer(body)
    if method == "POST" and path == "/api/timers/cancel":
        if not headers.get("Content-Type", "").startswith("application/json"):
            return 415, {"error": "Content-Type should be application/json"}
        try:
            timer_id = json.loads(body or "{}").get("id")
        except (ValueError, AttributeError):
            timer_id = None
        if not isinstance(timer_id, int):
            return 400, {"error": "Send the id of a timer"}
        for timer in TIMERS:
            if timer["id"] == timer_id:
                TIMERS.remove(timer)
                return 200, {"success": True}
        return 404, {"error": "No timer with that id"}
    if method == "POST" and path == "/api/_mock/stall":
        # Mock-only helper: switches the stall on or off for a probe
        try:
            probe_id = int(json.loads(body or "{}").get("probe_id", 0))
        except (ValueError, AttributeError):
            return 400, {"error": "Could not deserialize json"}
        STALLED.symmetric_difference_update({probe_id})
        return 200, {"stalled": sorted(STALLED)}
    if method == "POST" and path == "/api/_mock/alarm":
        # Mock-only helper, not part of the real firmware API: lets the web app be tested without hardware.
        ALARM_SOUNDING = True
        ALARM_PROBE_ID = 1
        return 200, {"success": True}
    if method == "GET" and path == "/api/probes":
        return 200, probes()
    if method == "POST" and path == "/api/probes":
        updates = json.loads(body or b"[]")
        for update in updates:
            probe = next((p for p in PROBES if p["probe_id"] == int(update["probe_id"])), None)
            if probe is None:
                return 400, {"error": "probe_id should be between 1 and 8"}
            if "offset_celcius" in update and update["offset_celcius"] is not None:
                offset = float(update["offset_celcius"])
                if not -10.0 <= offset <= 10.0:
                    return 400, {"error": "offset_celcius should be between -10.0 and 10.0"}
            rest = update.get("rest_minutes", 0)
            if not isinstance(rest, int) or isinstance(rest, bool) or not 0 <= rest <= 180:
                return 400, {"error": "rest_minutes should be between 0 and 180"}
            if "steps" in update:
                target = update.get("target_temperature", probe["target_temperature"])
                error = check_steps(update["steps"], target, [s["temperature"] for s in probe.get("steps", [])])
                if error:
                    return 400, {"error": error}
            if "type_icon" in update and update["type_icon"] not in FOOD_TYPES:
                return 400, {"error": "type_icon should be empty or one of beef, lamb, pork, poultry, fish, sausage, vegetables, pit, other"}
        for update in updates:
            probe = next((p for p in PROBES if p["probe_id"] == int(update["probe_id"])), None)
            probe.update({k: v for k, v in update.items() if k not in ("probe_id", "steps")})
            if "steps" in update:
                probe["steps"] = sorted(({"action": s["action"], "temperature": s["temperature"]} for s in update["steps"]),
                                        key=lambda s: s["temperature"])
        return 200, probes()
    if method == "GET" and path == "/api/presets":
        return 200, PRESETS
    if method == "POST" and path == "/api/presets":
        update = json.loads(body or b"{}")
        if not isinstance(update, dict) or ("presets" not in update and "hidden" not in update):
            return 400, {"error": "Send presets and/or hidden"}
        if "presets" in update:
            clean, error = clean_presets(update["presets"])
            if error:
                return 400, {"error": error}
        if "hidden" in update:
            hidden = update["hidden"]
            if not isinstance(hidden, list) or len(hidden) > 30 or not all(isinstance(h, str) and re.match(r"^[a-z0-9-]{1,24}$", h) for h in hidden):
                return 400, {"error": "hidden should hold preset ids"}
            PRESETS["hidden"] = hidden
        if "presets" in update:
            PRESETS["presets"] = clean
        return 200, PRESETS
    if method == "GET" and path == "/api/notify":
        return 200, notify_status()
    if method == "POST" and path == "/api/notify/test":
        set_up = [service for service, ok in notify_set_up().items() if ok]
        if not set_up:
            return 400, {"error": "No notifications are set up yet: save a service first"}
        for delay, service in enumerate(set_up):
            NOTIFY_LAST[service] = {"at": time.time() + 2 + delay, "error": notify_error(service), "test": True}
        return 202, {"success": True}
    if method == "GET" and path == "/api/settings":
        return 200, SETTINGS
    if method == "POST" and path == "/api/settings":
        update = json.loads(body or b"{}")
        if "power_saving" in update and not isinstance(update["power_saving"], bool):
            return 400, {"error": "power_saving should be true or false"}
        password = update.get("local_ap_password")
        if password and len(password) < 8:
            return 400, {"error": "local_ap_password should be empty or at least 8 characters"}
        hook = update.get("webhook_url")
        if hook and not url_server(hook):
            return 400, {"error": "webhook_url should be empty or an http(s):// URL without spaces or user:password@"}
        url = update.get("ntfy_url")
        if url and not ntfy_server(url):
            return 400, {"error": "ntfy_url should be empty or look like https://ntfy.sh/your-topic"}
        for key, (low, high) in NUMBER_LIMITS.items():
            if key in update and not low <= int(update[key] or 0) <= high:
                return 400, {"error": "%s should be between %d and %d" % (key, low, high)}
        if "admin_password" in update and not admin_authorized(headers):
            return 401, {"error": "The current admin password is needed to change it"}
        # Like the grill: an ntfy token is tied to its server
        if "ntfy_url" in update:
            if "ntfy_token" not in update and ntfy_server(update["ntfy_url"]) != ntfy_server(NTFY_URL):
                SETTINGS["ntfy_token_set"] = False
            NTFY_URL = (update.pop("ntfy_url") or "").strip()
            SETTINGS["ntfy_url_set"] = NTFY_URL != ""
            SETTINGS["ntfy_server"] = ntfy_server(NTFY_URL)
        if "webhook_url" in update:
            WEBHOOK_URL = (update.pop("webhook_url") or "").strip()
            SETTINGS["webhook_url_set"] = WEBHOOK_URL != ""
            SETTINGS["webhook_server"] = url_server(WEBHOOK_URL)
        for key, value in update.items():
            if key == "admin_password":
                ADMIN_PASSWORD = value
            if key.endswith("_password") or key in ("telegram_token", "ntfy_token", "pushover_user", "pushover_token"):
                SETTINGS[key + "_set"] = value != ""
            else:
                SETTINGS[key] = value
        return 200, SETTINGS
    if method == "GET" and path == "/api/crash":
        return 200, {"crash": False}
    if method == "GET" and path == "/api/info":
        capabilities = ["history", "eta", "clear_history", "alarm_mute", "alarm_probes",
                        "alarm_probe_mute", "calibration_offset", "diagnostics", "ota_upload", "cook_session", "power_saving",
                        "admin_reset", "timers", "steps"]
        if ADMIN_PASSWORD:
            capabilities.append("ota_auth")
        return 200, {
            "firmware": "grilly-plus", "firmware_version": SETTINGS["firmware_version"], "api_version": 1,
            "unique_id": SETTINGS["uuid"],
            "hostname": "grilly-plus-%s.local" % SETTINGS["uuid"].replace("-", "")[:8].lower(),
            "probe_count": 8,
            "capabilities": capabilities,
        }
    if method == "GET" and path == "/api/wifiscan":
        time.sleep(1.5)
        return 200, WIFI_SCAN
    if method == "POST" and path == "/api/update":
        if headers.get("X-Grilly-Update") != "1":
            return 403, {"error": "Missing X-Grilly-Update header"}
        if not admin_authorized(headers):
            return 401, {"error": "Wrong admin password"}
        time.sleep(2)
        return 200, {"success": True}
    return 404, {"error": "Not found"}
