#include <ArduinoJson.h>
#include <string>
#include <WiFi.h>
#include <Update.h>
#include <uri/UriBraces.h>
#include "esp_timer.h"
#include <sys/time.h>

#include "Probe.h"
#include "Buzzer.h"
#include "GrillConfig.h"

#include "Api.h"
#include "Config.h"
#include "Display.h"
#include <esp_random.h>
#include "Grill.h"
#include "GrillClock.h"
#include "JsonUtilities.h"
#include "Notify.h"
#include "Presets.h"
#include "Resume.h"
#include "SharedLock.h"
#include "Updater.h"
#include "Web.h"
#include "Loxone.h"
#include <esp_core_dump.h>
void allow_cross_origin_read();
String current_admin_password();
bool is_json_request();

// Set this to config::json_buffer_size, cant do this dynamically
char api_json_buffer[6144];

void setup_api_routes()
{
    web::webserver.on("/api/loxone", HTTP_GET, [](){ allow_cross_origin_read(); web::webserver.send(200,"text/plain",to_loxone_text(build_snapshot()).c_str()); });
    web::webserver.on("/api/power/off", HTTP_OPTIONS, [](){ web::webserver.send(204); });
    web::webserver.on("/api/power/off", HTTP_POST, [](){
        if(!is_json_request()) return;
        String pw=current_admin_password();
        if(!pw.isEmpty() && !web::webserver.authenticate("admin",pw.c_str())) { web::webserver.send(401,"application/json","{\"error\":\"Unauthorized\"}"); return; }
        web::webserver.send(200,"application/json","{\"success\":true}"); request_remote_power_off();
    });
    web::webserver.on("/api/grill", HTTP_GET, get_api_grill);
    web::webserver.on("/api/crash", HTTP_GET, get_api_crash);
    web::webserver.on("/api/events", HTTP_GET, get_api_events);
    web::webserver.on("/api/info", HTTP_GET, get_api_info);

    web::webserver.on("/api/probes", HTTP_GET, get_api_probes);
    web::webserver.on("/api/probes", HTTP_POST, post_api_probes);
    web::webserver.on("/api/probes", HTTP_OPTIONS, cors_api_probes);
    
    web::webserver.on("/api/settings", HTTP_GET, get_api_settings);
    web::webserver.on("/api/settings", HTTP_POST, post_api_settings);
    web::webserver.on("/api/settings", HTTP_OPTIONS, cors_api_settings);
    
    web::webserver.on("/api/wifiscan", HTTP_GET, get_api_wifiscan);

    web::webserver.on("/api/alarm/mute", HTTP_POST, post_api_alarm_mute);
    web::webserver.on("/api/alarm/mute", HTTP_OPTIONS, cors_api_alarm_mute);
    web::webserver.on(UriBraces("/api/probes/{}/alarm/mute"), HTTP_POST, post_api_probe_alarm_mute);
    web::webserver.on(UriBraces("/api/probes/{}/alarm/mute"), HTTP_OPTIONS, cors_api_probe_alarm_mute);

    web::webserver.on("/api/time", HTTP_POST, post_api_time);
    web::webserver.on("/api/time", HTTP_OPTIONS, cors_api_alarm_mute);

    web::webserver.on("/api/history", HTTP_GET, get_api_history);
    web::webserver.on("/api/history/clear", HTTP_POST, post_api_history_clear);
    web::webserver.on("/api/history/clear", HTTP_OPTIONS, cors_api_history_clear);


    web::webserver.on("/api/timers", HTTP_POST, post_api_timers);
    web::webserver.on("/api/timers", HTTP_OPTIONS, cors_api_timers);
    web::webserver.on("/api/timers/cancel", HTTP_POST, post_api_timers_cancel);
    web::webserver.on("/api/timers/cancel", HTTP_OPTIONS, cors_api_timers);

    web::webserver.on("/api/presets", HTTP_GET, get_api_presets);
    web::webserver.on("/api/presets", HTTP_POST, post_api_presets);
    web::webserver.on("/api/presets", HTTP_OPTIONS, cors_api_presets);

    web::webserver.on("/api/notify", HTTP_GET, get_api_notify);
    web::webserver.on("/api/notify/test", HTTP_POST, post_api_notify_test);
    web::webserver.on("/api/notify/test", HTTP_OPTIONS, cors_api_notify_test);

    web::webserver.on("/api/admin/reset/start", HTTP_POST, post_api_admin_reset_start);
    web::webserver.on("/api/admin/reset/start", HTTP_OPTIONS, cors_api_admin_reset);
    web::webserver.on("/api/admin/reset/cancel", HTTP_POST, post_api_admin_reset_cancel);
    web::webserver.on("/api/admin/reset/cancel", HTTP_OPTIONS, cors_api_admin_reset);
    web::webserver.on("/api/admin/reset", HTTP_POST, post_api_admin_reset);
    web::webserver.on("/api/admin/reset", HTTP_OPTIONS, cors_api_admin_reset);

    web::webserver.on("/api/update", HTTP_POST, post_api_update, upload_api_update);
}

// Read-only endpoints may be read from other origins. Write endpoints get no CORS headers, and
// only accept a json content type. A json post from another origin needs a CORS preflight, which
// fails without those headers, so a web page on another site can't change settings.
void allow_cross_origin_read(){
    web::webserver.sendHeader("Access-Control-Allow-Origin", "*");
}

// A copy taken under the shared lock, authenticate() reads it while talking to the client
String current_admin_password(){
    SharedLock lock;
    return config::admin_password;
}

bool is_json_request(){
    if(web::webserver.header("Content-Type").startsWith("application/json")){ return true; }

    web::webserver.send(415, "application/json", "{\"error\": \"Content-Type should be application/json\"}");
    return false;
}

void get_api_grill()
{
    config::json_handler.load_json_status(api_json_buffer);
    allow_cross_origin_read();
    web::webserver.send(200, "application/json", api_json_buffer);
}

void get_api_info(){
    config::json_handler.load_json_info(api_json_buffer);
    allow_cross_origin_read();
    web::webserver.send(200, "application/json", api_json_buffer);
}

void get_api_probes(){
    config::json_handler.load_json_probes(api_json_buffer);
    allow_cross_origin_read();
    web::webserver.send(200, "application/json", api_json_buffer);
}

void post_api_probes()
{
    if(!is_json_request()) { return; }
    if(web::webserver.hasArg("plain") == false) { web::webserver.send(400, "application/json", "{\"error\": \"empty body\"}"); return;}

    web::webserver.arg("plain").toCharArray(api_json_buffer, config::json_buffer_size);
    jsonResult result = config::json_handler.save_json_probes(api_json_buffer);
    
    if(!result.success){
        web::webserver.send(400, "application/json", "{\"error\": \"" + result.message + "\"}");
        return;
    }
    
    get_api_probes(); //Return current data if ok
}

// Preflight for a cross-origin write. Answered without CORS headers, so the browser blocks it.
void cors_api_probes(){
    web::webserver.send(204);
    return;
}

void get_api_settings(){
    config::json_handler.load_json_settings(api_json_buffer);
    allow_cross_origin_read();
    web::webserver.send(200, "application/json", api_json_buffer);
}

void post_api_settings(){
    if(!is_json_request()) { return; }
    if(web::webserver.hasArg("plain") == false) { web::webserver.send(400, "application/json", "{\"error\": \"empty body\"}"); return;}

    web::webserver.arg("plain").toCharArray(api_json_buffer, config::json_buffer_size);
    // Basic auth with user admin. No WWW-Authenticate header is sent, so browsers show no login popup.
    String admin_password = current_admin_password();
    bool admin_authorized = admin_password.isEmpty()
                         || web::webserver.authenticate("admin", admin_password.c_str());
    jsonResult result = config::json_handler.save_json_settings(api_json_buffer, admin_authorized);

    if(!result.success){
        web::webserver.send(result.unauthorized ? 401 : 400, "application/json", "{\"error\": \"" + result.message + "\"}");
        return;
    }

    get_api_settings(); //Return current data if ok
}

void cors_api_settings(){
    web::webserver.send(204);
    return;
}

void get_api_wifiscan(){
    config::json_handler.load_json_wifiscan(api_json_buffer);
    allow_cross_origin_read();
    web::webserver.send(200, "application/json", api_json_buffer);
    return;
}

// Muting is harmless (same effect as pressing the grill's button), so this needs no admin auth,
// just the json content type check to keep cross-site pages from triggering it.
void post_api_alarm_mute(){
    if(!is_json_request()) { return; }

    {
        SharedLock lock;
        grill::step_alerts.clear();     // "Wrap now" goes; the grill's button only closes the page
    }
    config::alarm_mute = true;
    web::webserver.send(200, "application/json", "{\"success\": true}");
}

// The app's clock, for a grill without internet (hotspot mode): {"epoch": 1795400000}. Only taken
// while the grill doesn't know the time, so it needs no admin auth. What the time is good for depends on
// where the grill is, see resume::phone_time().
void post_api_time(){
    if(!is_json_request()) { return; }
    JsonDocument body;
    if(deserializeJson(body, web::webserver.arg("plain")) || !body["epoch"].is<uint32_t>()
       || !resume::plausible_epoch(body["epoch"].as<uint32_t>())){
        web::webserver.send(400, "application/json", "{\"error\": \"epoch should be the seconds since 1970\"}");
        return;
    }
    if(grill::clock_known()){
        web::webserver.send(409, "application/json", "{\"error\": \"The grill already knows the time\"}");
        return;
    }
    resume::PhoneTime use = resume::phone_time(grill::wifi_connected, (uint32_t)(esp_timer_get_time() / 1000000ULL));
    if(use == resume::PHONE_WAIT){
        web::webserver.send(409, "application/json", "{\"error\": \"The grill is still waiting for the time from the internet\"}");
        return;
    }
    grill_clock::set_from_phone(body["epoch"].as<uint32_t>(), use == resume::PHONE_TRUSTED);
    web::webserver.send(200, "application/json", "{\"success\": true}");
}

// Preflight for a cross-origin write. Answered without CORS headers, so the browser blocks it.
void cors_api_alarm_mute(){
    web::webserver.send(204);
    return;
}

void post_api_probe_alarm_mute(){
    if(!is_json_request()) { return; }

    String path_probe = web::webserver.pathArg(0);
    bool valid_probe = !path_probe.isEmpty();
    for(size_t i = 0; valid_probe && i < path_probe.length(); i++){
        valid_probe = path_probe[i] >= '0' && path_probe[i] <= '9';
    }
    int probe_id = valid_probe ? path_probe.toInt() : 0;
    if(probe_id < 1 || probe_id > 8){
        web::webserver.send(400, "application/json", "{\"error\": \"probe should be 1 to 8\"}");
        return;
    }
    config::alarm_mute_probes.fetch_or(1 << (probe_id - 1));
    web::webserver.send(200, "application/json", "{\"success\": true}");
}

void cors_api_probe_alarm_mute(){
    web::webserver.send(204);
    return;
}

// Timers need no admin auth either, like setting up probes: {"name": "Flip the ribs", "minutes": 20}
void post_api_timers(){
    if(!is_json_request()) { return; }
    JsonDocument in;
    if(deserializeJson(in, web::webserver.arg("plain")) != DeserializationError::Ok || !in.is<JsonObject>()
       || !in["minutes"].is<long>() || (!in["name"].isNull() && !in["name"].is<const char*>())){
        web::webserver.send(400, "application/json", "{\"error\": \"Send a name and whole minutes\"}");
        return;
    }
    const char* name = in["name"] | "";
    long minutes = in["minutes"].as<long>();
    const char* error = timers::check_start(name, minutes);
    if(error){ web::webserver.send(400, "application/json", String("{\"error\": \"") + error + "\"}"); return; }

    JsonDocument out;
    {
        SharedLock lock;    // the timers
        uint32_t now_ms = millis();
        int slot = grill::timer_list.start(name, (uint32_t)minutes * 60000UL, 0, now_ms);
        if(slot < 0){
            web::webserver.send(409, "application/json", "{\"error\": \"At most 6 timers\"}");
            return;
        }
        add_timer_json(out.to<JsonObject>(), slot, now_ms);
    }
    serializeJson(out, api_json_buffer, sizeof(api_json_buffer));
    web::webserver.send(201, "application/json", api_json_buffer);
}

// {"id": 3}
void post_api_timers_cancel(){
    if(!is_json_request()) { return; }
    JsonDocument in;
    if(deserializeJson(in, web::webserver.arg("plain")) != DeserializationError::Ok || !in["id"].is<int>()){
        web::webserver.send(400, "application/json", "{\"error\": \"Send the id of a timer\"}");
        return;
    }
    int id = in["id"].as<int>();
    bool cancelled;
    {
        SharedLock lock;    // the timers
        cancelled = id > 0 && id < 256 && grill::timer_list.cancel((uint8_t)id);
    }
    if(!cancelled){ web::webserver.send(404, "application/json", "{\"error\": \"No timer with that id\"}"); return; }
    web::webserver.send(200, "application/json", "{\"success\": true}");
}

// Preflight for a cross-origin write. Answered without CORS headers, so the browser blocks it.
void cors_api_timers(){
    web::webserver.send(204);
}

// Updating from GitHub releases: not used in this fork, the routes are not registered. The TLS connection
// needs more memory than the grill has left. Kept so that upstream merges stay simple. The check runs in the background, installing restarts into an update mode.
void get_api_update_latest(){
    JsonDocument jsondoc;
    updater::status_json(jsondoc.to<JsonObject>());
    serializeJson(jsondoc, api_json_buffer, sizeof(api_json_buffer));
    allow_cross_origin_read();
    web::webserver.send(200, "application/json", api_json_buffer);
}

// Own food presets and hidden built-in ones, kept in NVS as JSON text
// Both lists go out in one answer through the 6144 byte buffer (and an NVS string holds about 4000)
const size_t PRESETS_STORE_MAX = 3000;
const size_t HIDDEN_STORE_MAX  = 900;

void get_api_presets(){
    String saved, hidden;
    {
        SharedLock lock;    // the settings storage is also written by other tasks
        saved  = config::settings_storage.isKey("presets") ? config::settings_storage.getString("presets") : "[]";
        hidden = config::settings_storage.isKey("presets_hid") ? config::settings_storage.getString("presets_hid") : "[]";
    }
    JsonDocument doc, list;
    JsonArray out_presets = doc["presets"].to<JsonArray>();
    JsonArray out_hidden  = doc["hidden"].to<JsonArray>();
    // Whatever was stored went through the same checks; anything unreadable shows as empty
    if(deserializeJson(list, saved) != DeserializationError::Ok
       || !presets::clean_presets(list.as<JsonVariantConst>(), out_presets).empty()){ out_presets.clear(); }
    if(deserializeJson(list, hidden) != DeserializationError::Ok
       || !presets::clean_hidden(list.as<JsonVariantConst>(), out_hidden).empty()){ out_hidden.clear(); }
    serializeJson(doc, api_json_buffer, sizeof(api_json_buffer));
    allow_cross_origin_read();
    web::webserver.send(200, "application/json", api_json_buffer);
}

// {"presets": [...]} and/or {"hidden": [...]}: replaces the list(s) sent
void post_api_presets(){
    if(!is_json_request()) { return; }
    if(web::webserver.hasArg("plain") == false) { web::webserver.send(400, "application/json", "{\"error\": \"empty body\"}"); return;}
    const String& body = web::webserver.arg("plain");
    if(body.length() >= sizeof(api_json_buffer)){
        web::webserver.send(413, "application/json", "{\"error\": \"Too much to store, remove a few presets\"}");
        return;
    }

    JsonDocument in;
    if(deserializeJson(in, body) != DeserializationError::Ok || !in.is<JsonObject>()
       || (in["presets"].isNull() && in["hidden"].isNull())){
        web::webserver.send(400, "application/json", "{\"error\": \"Send presets and/or hidden\"}");
        return;
    }

    String presets_text, hidden_text;
    if(!in["presets"].isNull()){
        JsonDocument clean;
        std::string error = presets::clean_presets(in["presets"].as<JsonVariantConst>(), clean.to<JsonArray>());
        if(!error.empty()){ web::webserver.send(400, "application/json", String("{\"error\": \"") + error.c_str() + "\"}"); return; }
        serializeJson(clean, presets_text);
    }
    if(!in["hidden"].isNull()){
        JsonDocument clean;
        std::string error = presets::clean_hidden(in["hidden"].as<JsonVariantConst>(), clean.to<JsonArray>());
        if(!error.empty()){ web::webserver.send(400, "application/json", String("{\"error\": \"") + error.c_str() + "\"}"); return; }
        serializeJson(clean, hidden_text);
    }
    if(presets_text.length() > PRESETS_STORE_MAX || hidden_text.length() > HIDDEN_STORE_MAX){
        web::webserver.send(413, "application/json", "{\"error\": \"Too much to store, remove a few presets\"}");
        return;
    }

    bool stored = true;
    {
        SharedLock lock;
        if(!presets_text.isEmpty()){ stored = config::settings_storage.putString("presets", presets_text) > 0 && stored; }
        if(!hidden_text.isEmpty()){ stored = config::settings_storage.putString("presets_hid", hidden_text) > 0 && stored; }
    }
    if(!stored){
        web::webserver.send(500, "application/json", "{\"error\": \"Couldn't store the presets\"}");
        return;
    }
    get_api_presets();
}

void cors_api_presets(){
    web::webserver.send(204);
}

void get_api_notify(){
    JsonDocument jsondoc;
    notify::status_json(jsondoc.to<JsonObject>());
    serializeJson(jsondoc, api_json_buffer, sizeof(api_json_buffer));
    allow_cross_origin_read();
    web::webserver.send(200, "application/json", api_json_buffer);
}

// Sends a test message to the services that are set up. Like muting it needs no admin password: it
// only goes to the chat the owner configured.
void post_api_notify_test(){
    if(!is_json_request()) { return; }

    int status = notify::request_test();
    if(status == 400){
        web::webserver.send(400, "application/json", "{\"error\": \"No notifications are set up yet: save a service first\"}");
        return;
    }
    if(status == 409){
        web::webserver.send(409, "application/json", "{\"error\": \"The grill isn't connected to WiFi\"}");
        return;
    }
    if(status == 429){
        web::webserver.send(429, "application/json", "{\"error\": \"Sent a test less than 10 seconds ago\"}");
        return;
    }
    web::webserver.send(202, "application/json", "{\"success\": true}");
}

void cors_api_notify_test(){
    web::webserver.send(204);
}

void post_api_update_check(){
    if(!is_json_request()) { return; }

    int status = updater::request_check();
    if(status == 409){
        web::webserver.send(409, "application/json", "{\"error\": \"The grill isn't connected to WiFi\"}");
        return;
    }
    if(status != 202){
        web::webserver.send(429, "application/json", "{\"error\": \"Checked less than a minute ago\"}");
        return;
    }
    web::webserver.send(202, "application/json", "{\"success\": true}");
}

void cors_api_update_check(){
    web::webserver.send(204);
}

void post_api_update_install(){
    if(!is_json_request()) { return; }

    // Same admin check as post_api_settings
    String admin_password = current_admin_password();
    bool admin_authorized = admin_password.isEmpty()
                         || web::webserver.authenticate("admin", admin_password.c_str());
    if(!admin_authorized){
        web::webserver.send(401, "application/json", "{\"error\": \"Wrong admin password\"}");
        return;
    }

    JsonDocument jsondoc;
    DeserializationError parse_error = deserializeJson(jsondoc, web::webserver.arg("plain"));
    const char* version = jsondoc["version"] | "";
    if(parse_error || version[0] == '\0'){
        web::webserver.send(400, "application/json", "{\"error\": \"Body should be json with a version\"}");
        return;
    }

    String error;
    int status = updater::request_install(String(version), error);
    if(status != 202){
        JsonDocument reply;
        reply["error"] = error;
        String body;
        serializeJson(reply, body);
        web::webserver.send(status, "application/json", body);
        return;
    }

    web::webserver.send(202, "application/json", "{\"success\": true}");
    delay(1000);    // let the response go out before restarting into the update mode
    ESP.restart();
}

void cors_api_update_install(){
    web::webserver.send(204);
}

// Where the last crash happened. The framework saves it in the flash's core dump partition, which survives
// updates and switching off. Only addresses, no memory contents: decode them with the firmware.elf of the
// build that crashed ("elf" is the start of its SHA-256).
void get_api_crash(){
    allow_cross_origin_read();
    JsonDocument doc;
    esp_core_dump_summary_t* dump = (esp_core_dump_summary_t*)calloc(1, sizeof(esp_core_dump_summary_t));
    if(dump == nullptr){
        web::webserver.send(503, "application/json", "{\"error\": \"Not enough memory\"}");
        return;
    }
    const bool found = esp_core_dump_get_summary(dump) == ESP_OK;
    doc["crash"] = found;
    if(found){
        char text[2 * sizeof(dump->app_elf_sha256) + 1];
        snprintf(text, sizeof(text), "%.*s", (int)sizeof(dump->exc_task), dump->exc_task);
        doc["task"] = text;     // char arrays are copied into the document
        snprintf(text, sizeof(text), "%.*s", (int)sizeof(dump->app_elf_sha256), (const char*)dump->app_elf_sha256);
        doc["elf"] = text;
        doc["cause"] = dump->ex_info.exc_cause;
        snprintf(text, sizeof(text), "0x%08x", (unsigned)dump->exc_pc);
        doc["pc"] = text;
        JsonArray backtrace = doc["backtrace"].to<JsonArray>();
        for(uint32_t i = 0; i < dump->exc_bt_info.depth && i < 16; i++){
            snprintf(text, sizeof(text), "0x%08x", (unsigned)dump->exc_bt_info.bt[i]);
            backtrace.add(text);
        }
    }
    free(dump);
    String body;
    serializeJson(doc, body);
    web::webserver.send(200, "application/json", body);
}

// Resetting a forgotten admin password. Starting shows a code on the grill's screen for 5 minutes;
// sending that code with a new password (or none) replaces the admin password and keeps every other
// setting. Reading the code needs someone at the grill, so neither call needs the old password.
// Not available over MQTT.
void post_api_admin_reset_start(){
    if(!is_json_request()) { return; }

    AdminReset::Start result;
    uint32_t seconds_left = 0;
    {
        SharedLock lock;
        if(config::admin_password.isEmpty()){
            web::webserver.send(409, "application/json", "{\"error\": \"No admin password is set\"}");
            return;
        }
        result = config::admin_reset.start(millis(), esp_random());
        seconds_left = config::admin_reset.seconds_left(millis());
    }
    if(result == AdminReset::Start::LOCKED){
        web::webserver.send(423, "application/json", "{\"error\": \"Too many wrong codes. Restart the grill to try again\"}");
        return;
    }
    if(result == AdminReset::Start::TOO_SOON){
        web::webserver.send(429, "application/json", "{\"error\": \"Wait a minute before asking for a new code\"}");
        return;
    }

    display.wake();
    if(result == AdminReset::Start::STARTED){ grill::buzzer.beep(1, 100); }
    web::webserver.send(202, "application/json", "{\"seconds_left\": " + String(seconds_left) + "}");
}

void post_api_admin_reset(){
    if(!is_json_request()) { return; }

    JsonDocument jsondoc;
    DeserializationError parse_error = deserializeJson(jsondoc, web::webserver.arg("plain"));
    if(parse_error || !jsondoc["code"].is<const char*>()){
        web::webserver.send(400, "application/json", "{\"error\": \"Body should be json with the code\"}");
        return;
    }
    if(!jsondoc["admin_password"].isNull() && !jsondoc["admin_password"].is<const char*>()){
        web::webserver.send(400, "application/json", "{\"error\": \"admin_password should be text\"}");
        return;
    }
    String new_password = jsondoc["admin_password"] | "";
    if(new_password.length() > 64){
        web::webserver.send(400, "application/json", "{\"error\": \"admin_password can be at most 64 characters\"}");
        return;
    }

    AdminReset::Check result;
    int attempts_left;
    {
        SharedLock lock;
        result = config::admin_reset.check(jsondoc["code"].as<const char*>(), millis());
        attempts_left = config::admin_reset.active(millis()) ? config::admin_reset.attempts_left() : 0;
        if(result == AdminReset::Check::OK){ config::admin_password = new_password; }
    }

    if(result == AdminReset::Check::NOT_ACTIVE){
        web::webserver.send(410, "application/json", "{\"error\": \"The code is no longer valid, ask for a new one\"}");
        return;
    }
    if(result == AdminReset::Check::WRONG){
        String error = attempts_left > 0 ? "Wrong code" : "Wrong code. That was the last try, ask for a new one";
        web::webserver.send(403, "application/json",
                            "{\"error\": \"" + error + "\", \"attempts_left\": " + String(attempts_left) + "}");
        return;
    }

    // Not under the lock, it takes the lock itself for the NVS writes
    config::config_helper.save_settings();
    Serial.println(new_password.isEmpty() ? "Admin password removed with a reset code" : "Admin password reset with a code");
    web::webserver.send(200, "application/json", "{\"success\": true}");
}

// Takes the code off the screen, like a short press on the button. Harmless, so no password needed.
void post_api_admin_reset_cancel(){
    if(!is_json_request()) { return; }
    {
        SharedLock lock;
        config::admin_reset.cancel();
    }
    web::webserver.send(200, "application/json", "{\"success\": true}");
}

void cors_api_admin_reset(){
    web::webserver.send(204);
}

// Firmware updates, replaces ElegantOTA. upload_api_update runs for every chunk while the file comes
// in, post_api_update once the upload is done. The new firmware goes to the other app slot, so a
// failed or rejected update leaves the running firmware untouched.
namespace {
    bool update_rejected = false;
    bool update_installed = false;
    int update_status = 400;
    String update_error = "";

    void reject_update(int status, const String& error){
        if(!update_rejected){
            update_rejected = true;
            update_status = status;
            update_error = error;
            Serial.printf("Firmware update rejected: %s\n", error.c_str());
        }
        if(Update.isRunning()){ Update.abort(); }
    }
}

void upload_api_update(){
    HTTPUpload& upload = web::webserver.upload();

    if(upload.status == UPLOAD_FILE_START){
        if(Update.isRunning()){ Update.abort(); }   // A stale update from an earlier, broken off upload
        update_rejected = false;
        update_installed = false;
        update_status = 400;
        update_error = "";

        // A custom header forces a CORS preflight, so a web page on another site can't post a firmware
        if(web::webserver.header("X-Grilly-Update") != "1"){
            reject_update(403, "Missing X-Grilly-Update header");
            return;
        }
        String admin_password = current_admin_password();
        if(!admin_password.isEmpty() && !web::webserver.authenticate("admin", admin_password.c_str())){
            reject_update(401, "Wrong admin password");
            return;
        }
        Serial.printf("Firmware update: %s\n", upload.filename.c_str());
        return;     // Update.begin waits for the first chunk, so the image can be checked first
    }

    if(update_rejected){ return; }

    if(upload.status == UPLOAD_FILE_WRITE){
        if(!Update.isRunning()){
            // An app image starts with 0xE9. The -full.bin for usb flashing starts with 0xFF padding.
            if(upload.currentSize == 0 || upload.buf[0] != 0xE9){
                reject_update(400, "This is not an OTA firmware file. Use the -ota.bin file.");
                return;
            }
            if(!Update.begin(UPDATE_SIZE_UNKNOWN)){
                reject_update(400, Update.errorString());
                return;
            }
        }
        if(Update.write(upload.buf, upload.currentSize) != upload.currentSize){
            reject_update(400, Update.errorString());
        }
        return;
    }

    if(upload.status == UPLOAD_FILE_END){
        if(!Update.isRunning()){
            reject_update(400, "The file is empty");
            return;
        }
        if(Update.end(true)){
            update_installed = true;
        } else {
            reject_update(400, Update.errorString());
        }
        return;
    }

    if(upload.status == UPLOAD_FILE_ABORTED){
        reject_update(400, "The upload was interrupted");
    }
}

void post_api_update(){
    bool installed = !update_rejected && update_installed;
    int status = update_status;
    String error = update_error.isEmpty() ? String("No firmware file received") : update_error;

    // Ready for the next attempt
    update_rejected = false;
    update_installed = false;
    update_status = 400;
    update_error = "";

    // A request with no (or a rejected) file part never reaches upload_api_update's header check,
    // so it must be repeated here or a header-less POST would be treated as "nothing to report".
    if(web::webserver.header("X-Grilly-Update") != "1"){
        web::webserver.send(403, "application/json", "{\"error\": \"Missing X-Grilly-Update header\"}");
        return;
    }

    if(!installed){
        web::webserver.send(status, "application/json", "{\"error\": \"" + error + "\"}");
        return;
    }

    web::webserver.send(200, "application/json", "{\"success\": true}");
    Serial.println("Firmware update installed, restarting");
    config::settings_storage.remove("upd_err");     // a manual update clears an old GitHub install error
    save_resume_now();
    config::config_helper.save_off_reason("update");
    delay(1000);    // Let the response reach the browser
    ESP.restart();
}

// The history is streamed with chunked transfer instead of built in api_json_buffer: the whole cook
// of 8 probes is several kB. Each probe is copied under the lock and sent without it, so a slow
// client never holds up the probes task.
static history::ProbeHistory history_snapshot;  // only used by the webserver task
static char   history_chunk[1460];  // one TCP segment, so each chunk goes out in a single packet
static size_t history_chunk_length = 0;

static void history_flush(){
    if(history_chunk_length == 0){ return; }
    web::webserver.sendContent(history_chunk, history_chunk_length);
    history_chunk_length = 0;
}

static void history_add(const char* text){
    size_t length = strlen(text);
    if(history_chunk_length + length > sizeof(history_chunk)){ history_flush(); }
    memcpy(history_chunk + history_chunk_length, text, length);
    history_chunk_length += length;
}

// "name":{"interval":..,"age":..,"values":[..]}
static void history_add_tier(const char* name, bool fine, uint32_t now_s){
    int count          = fine ? history_snapshot.fine_count()     : history_snapshot.coarse_count();
    uint32_t interval  = fine ? history::FINE_INTERVAL_S          : history_snapshot.coarse_interval_s();
    uint32_t newest_s  = fine ? history_snapshot.fine_newest_s()  : history_snapshot.coarse_newest_s();
    uint32_t age       = count > 0 ? now_s - newest_s : 0;

    char text[64];
    snprintf(text, sizeof(text), "\"%s\":{\"interval\":%lu,\"age\":%lu,\"values\":[", name, (unsigned long)interval, (unsigned long)age);
    history_add(text);
    for(int i = 0; i < count; i++){
        int16_t value = fine ? history_snapshot.fine_at(i) : history_snapshot.coarse_at(i);
        if(value == history::NO_VALUE){
            snprintf(text, sizeof(text), "%snull", i ? "," : "");
        } else {
            snprintf(text, sizeof(text), "%s%d", i ? "," : "", value);
        }
        history_add(text);
    }
    history_add("]}");
}

void get_api_history(){
    allow_cross_origin_read();

    int only_probe = 0;
    if(web::webserver.hasArg("probe")){
        only_probe = web::webserver.arg("probe").toInt();
        if(probe_by_id(only_probe) == nullptr){
            web::webserver.send(400, "application/json", "{\"error\": \"probe should be 1 to 8\"}");
            return;
        }
    }

    web::webserver.setContentLength(CONTENT_LENGTH_UNKNOWN);
    web::webserver.send(200, "application/json", "");
    history_chunk_length = 0;
    history_add("{\"probes\":[");

    bool first = true;
    for(int probe_id = 1; probe_id <= 8; probe_id++){
        if(only_probe != 0 && probe_id != only_probe){ continue; }

        bool connected;
        uint32_t now_s;
        {
            SharedLock lock;    // the probes task writes the history
            connected        = probe_by_id(probe_id)->connected;
            history_snapshot = grill::probe_history[probe_id - 1];
            now_s            = grill::history_now_s();     // same clock as record_history()
        }
        if(!connected){ continue; }

        char text[32];
        snprintf(text, sizeof(text), "%s{\"probe_id\":%d,", first ? "" : ",", probe_id);
        history_add(text);
        first = false;

        history_add_tier("coarse", false, now_s);
        if(only_probe != 0){
            history_add(",");
            history_add_tier("fine", true, now_s);
        }
        history_add("}");
    }

    history_add("]}");
    history_flush();
    web::webserver.sendContent("");  // ends the chunked response
}

// Clearing the history is harmless like muting, so no admin auth, just the json content type check
void post_api_history_clear(){
    if(!is_json_request()) { return; }
    if(web::webserver.hasArg("plain") == false) { web::webserver.send(400, "application/json", "{\"error\": \"empty body\"}"); return;}

    web::webserver.arg("plain").toCharArray(api_json_buffer, config::json_buffer_size);
    jsonResult result = config::json_handler.clear_json_history(api_json_buffer);
    if(!result.success){
        web::webserver.send(400, "application/json", "{\"error\": \"" + result.message + "\"}");
        return;
    }
    web::webserver.send(200, "application/json", "{\"success\": true}");
}

void cors_api_history_clear(){
    web::webserver.send(204);
    return;
}
