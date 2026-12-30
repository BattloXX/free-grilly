#include <Arduino.h>
#include <esp_log.h>
#include <ArduinoJson.h>
#include <SPI.h>
#include <WebServer.h>
#include <Wire.h>
#include <string>

#include "Api.h"
#include "Buzzer.h"
#include "Grill.h"
#include "GrillClock.h"
#include "GrillConfig.h"
#include "History.h"
#include "CookSession.h"
#include "JsonUtilities.h"
#include "Mqtt.h"
#include "Network.h"
#include "Opengrill.h"
#include "Power.h"
#include "Resume.h"
#include "ResumeStore.h"
#include "LowBattery.h"
#include "AutoOff.h"
#include "Preferences.h"
#include "Website.h"
#include "Web.h"
#include "Display.h"
#include "SharedLock.h"
#include "Updater.h"
#include "TlsGate.h"
#include "Util.h"

#include "esp_heap_caps.h"
#include "esp_system.h"
#include "esp_timer.h"

// ************************************
// * Config.h initializes variables
// ************************************
#include "Settings.h"

// Task functions
void task_alarm(void* pvParameters);
void task_battery(void* pvParameters);
void task_opengrill(void* pvParameters);
#include "Loxone.h"
void task_mqtt(void* pvParameters);
void task_powerbutton(void* pvParameters);
void task_probes(void* pvParameters);
void task_screen(void* pvParameters);
void prepare_error_log();
void task_webserver(void* pvParameters);
void task_stackmonitor(void* pvParameters);

void restore_resume_flags();
void save_resume_now();

void setup() {

    // ***********************************
    // * Serial
    // ***********************************

    Serial.begin(115200); // Initialize serial communication at 115200 bits per second
    // delay(5000);          // Give serial monitor time to catch up

    //* Power button pin is set early so an accidental deep-sleep wake can return to sleep before
    //* touching NVS, WiFi, or the display.
    pinMode(gpio::power_button, INPUT);

    esp_reset_reason_t reset_reason = esp_reset_reason();
    Serial.printf("Reset reason: %d\n", reset_reason);

    // A stable short code for the About page and the api, kept in a global since esp_reset_reason()
    // can only be read once, right after boot.
    switch (reset_reason){
        case ESP_RST_POWERON:    grill::last_reset_reason = "power_on";            break;
        case ESP_RST_SW:         grill::last_reset_reason = "software";            break;
        case ESP_RST_PANIC:      grill::last_reset_reason = "panic";               break;
        case ESP_RST_INT_WDT:    grill::last_reset_reason = "interrupt_watchdog";  break;
        case ESP_RST_TASK_WDT:   grill::last_reset_reason = "task_watchdog";       break;
        case ESP_RST_WDT:        grill::last_reset_reason = "watchdog";            break;
        case ESP_RST_DEEPSLEEP:  grill::last_reset_reason = "deep_sleep_wake";     break;
        case ESP_RST_BROWNOUT:   grill::last_reset_reason = "brownout";            break;
        case ESP_RST_EXT:        grill::last_reset_reason = "external";            break;
        default:                 grill::last_reset_reason = "unknown";             break;
    }
    grill::restarted_after_crash = reset_reason == ESP_RST_PANIC || reset_reason == ESP_RST_INT_WDT
                                || reset_reason == ESP_RST_TASK_WDT || reset_reason == ESP_RST_WDT;

    prepare_error_log();

    if (reset_reason == ESP_RST_POWERON) {
        wake_stub_take_ignored();
        grill::off_drain_magic = 0;
        grill::sleep_wakes = 0;
        grill::sleep_wakes_ignored = 0;
    } else if (reset_reason == ESP_RST_DEEPSLEEP) {
        const uint32_t n = wake_stub_take_ignored();
        grill::sleep_wakes += n;
        grill::sleep_wakes_ignored += n;
        grill::sleep_wakes++;
        if (digitalRead(gpio::power_button) != LOW) {
            grill::sleep_wakes_ignored++;
            power.shutdown();
        }
    }

    // Keep the rail pins held through the ignored-wake fallback above. Release the holds
    // before the boot-gate beep so the buzzer is available before any LEDC code uses it.
    power.release_holds();

    // Guards the Strings shared between tasks, must exist before the first task starts
    create_shared_lock();
    grill::cook_session.set_salt(esp_random());

    // ***********************************
    // * Load nvram settings and init
    // ***********************************
    config::settings_storage.begin("free-grilly", false); // Kept from Free-Grilly so settings survive an upgrade
    config::config_helper.load_settings();
    config::config_helper.load_probes();
    set_power_saving_cpu_frequency();

    // Computed once here, right after the uuid is loaded from NVS and before WiFi starts, so both
    // WiFi.setHostname() and the mDNS responder can use it.
    strlcpy(grill::hostname, compute_grill_hostname(config::grill_uuid).c_str(), sizeof(grill::hostname));

    // ***********************************
    // * Power button bootup
    // ***********************************

    unsigned long millis_pressed        = 0;
    unsigned long millis_button_start   = 0;

    int bootup_press_time   = config::press_seconds_startup * 1000;

    // Only a power-on or a wake from deep sleep needs the button held. A restart of a running
    // device (ota update, factory reset, crash, watchdog) boots straight back up, otherwise a crash
    // during a cook would silently switch the thermometer off. A brownout still needs the button
    // so an empty battery can't get stuck in a reboot loop.
    // Loaded once at boot and kept until the next deliberate off, so it stays available for the
    // whole run even though it was written just before the previous off/restart.
    strlcpy(grill::last_off_reason, config::settings_storage.getString("off_reason", "").c_str(), sizeof(grill::last_off_reason));
    grill::off_drain_ua = config::settings_storage.getInt("od_ua", -1);
    grill::off_seconds = config::settings_storage.getUInt("od_s", 0);
    grill::off_capacity_drop_mah = config::settings_storage.getInt("od_mah", 0);
    grill::off_wakes_ignored = config::settings_storage.getUInt("od_wk", 0);

    bool require_button_press = true;
    switch (reset_reason){
        case ESP_RST_SW:
        case ESP_RST_PANIC:
        case ESP_RST_INT_WDT:
        case ESP_RST_TASK_WDT:
        case ESP_RST_WDT:
            require_button_press = false;
            break;
        default:
            break;
    }

    if(require_button_press){
        if(digitalRead(gpio::power_button) == LOW){
            millis_button_start = millis();
        }

        while(digitalRead(gpio::power_button) == LOW){
            millis_pressed = millis() - millis_button_start;

            // beep if the button is held long enough
            if(millis_pressed > bootup_press_time){
                grill::buzzer.beep(1, 200);
                break;
            }
        }

        if(millis_pressed < bootup_press_time){
            if (reset_reason == ESP_RST_DEEPSLEEP) {
                grill::sleep_wakes_ignored++;
            }
            power.shutdown();
        }
    }

    // A cook that was going before the restart: its alarm flags come back now, its graph once the
    // probes task knows how long the grill was off (see decide_resume())
    grill_clock::begin();
    restore_resume_flags();

    // ***********************************
    // * Startup Buzzer
    // ***********************************

    grill::buzzer.beep(2, 100);

    // ***********************************
    // * SPI for probes
    // ***********************************

    SPISettings spiSettings(config::hspi_probes_clockspeed, MSBFIRST, SPI_MODE0);
    SPI.begin(gpio::hspi_probes_sclk, gpio::hspi_probes_miso, -1, gpio::hspi_probes_cs);
    SPI.beginTransaction(spiSettings);

    pinMode(gpio::hspi_probes_cs, OUTPUT); // Prep CS line for data reading

    // ***********************************
    // * Launch DEVICE tasks
    // ***********************************

    delay(100); //Needed to give the power rail time to adjust
    tls::setup();       // one HTTPS connection at a time, for notifications and the update check
    notify::setup();    // before the battery and probes tasks, which queue notifications
    xTaskCreatePinnedToCore(task_battery, "Battery", task::batteryStackSize, NULL, 1, &task::batteryTask, 1);
    delay(100); //Needed to give the power rail time to adjust
    xTaskCreatePinnedToCore(task_screen, "Screen", task::screenStackSize, NULL, 1, &task::screenTask, 1);
    delay(1000); //Needed to give the power rail time to adjust
    xTaskCreatePinnedToCore(task_powerbutton, "PowerButton", task::powerbuttonStackSize, NULL, 1, &task::powerbuttonTask, 1);
    delay(100); //Needed to give the power rail time to adjust
    xTaskCreatePinnedToCore(task_probes, "Probes", task::probesStackSize, NULL, 1, &task::probesTask, 1);
    xTaskCreatePinnedToCore(task_alarm, "Alarm", task::alarmStackSize, NULL, 1, &task::alarmTask, 1);

    // ***********************************
    // * WIFI
    // ***********************************

    // Event handlers
    WiFi.onEvent(event_wifi_connected, WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_CONNECTED);
    WiFi.onEvent(event_wifi_ip_acquired, WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_GOT_IP);
    WiFi.onEvent(event_wifi_disconnected, WiFiEvent_t::ARDUINO_EVENT_WIFI_STA_DISCONNECTED);

    WiFi.disconnect(true);  // Remove stale settings
    delay(100);             // Delay for stability
    WiFi.mode(WIFI_AP_STA); // AP + STATION
    WiFi.setSleep(config::power_saving);
    WiFi.setHostname(grill::hostname); // Must precede WiFi.begin() (in connect_to_wifi) to take effect

    start_local_ap();
    start_mdns(); // Works on both the AP and STA interfaces, and follows STA connects/reconnects on its own
    delay(1000);            //Needed to give the power rail time to adjust

    if(config::wifi_ssid != ""){
        Serial.println("Waiting a bit before STA connect...");
        delay(800);         // Extra breathing room for the power rail on cold boot
        connect_to_wifi();
    }

    // ***********************************
    // * Launch NETWORK tasks
    // ***********************************
    xTaskCreatePinnedToCore(task_webserver, "Webserver", task::webserverStackSize, NULL, 1, &task::webserverTask, 1);
    xTaskCreatePinnedToCore(task_mqtt, "Mqtt", task::mqttStackSize, NULL, 1, &task::mqttTask, 1);
    xTaskCreatePinnedToCore(task_opengrill, "Opengrill", task::opengrillStackSize, NULL, 1, &task::opengrillTask, 1);
#ifdef GRILLY_STACK_MONITOR     // only logs to serial, and its stack is 4 KB the HTTPS connections need
    xTaskCreatePinnedToCore(task_stackmonitor, "StackMonitor", task::stackmonitorStackSize, NULL, 1, &task::stackmonitorTask, 1);
#endif
}

// The framework's libraries log errors with esp_log. Its locks and the output buffer are only created by the
// first message, and that is often "out of memory": then the lock can't be created either, which restarts
// the grill (seen with an mDNS packet that would otherwise just have been dropped). So log one line now.
void prepare_error_log() {
    esp_log_write(ESP_LOG_ERROR, "grill", "Error log ready\n");
    fflush(stdout);
}

// ***********************************
// * TASKS
// ***********************************

// ***********************************
// * API / WEB
// ***********************************

void task_webserver(void* pvParameters) {
    Serial.println("Launching task :: WEBSERVER / API");
    delay(5);   //Give FreeRtos a chance to properly schedule the task

    setup_api_routes();
    setup_web_routes();

    // CORS headers are set per endpoint in Api.cpp, reads are allowed cross-origin but writes are not
    const char* collected_headers[] = {"Content-Type", "If-None-Match", "X-Grilly-Update"};
    web::webserver.collectHeaders(collected_headers, 3);
    web::webserver.onNotFound(not_found);
    web::webserver.begin();

    while (true){
        web::webserver.handleClient();
        loop_api_events();
        static unsigned long last_power_saving_check = 0;
        if(millis() - last_power_saving_check >= 1000){
            last_power_saving_check = millis();
            loop_power_saving();
        }
        loop_wifi_roaming();
        delay(2);
    }
}

// ***********************************
// * Opengrill
// ***********************************

// Connection attempts back off from 5 seconds up to a minute while the server can't be reached
constexpr unsigned long RECONNECT_DELAY_MIN_MS = 5000;
constexpr unsigned long RECONNECT_DELAY_MAX_MS = 60000;

void task_opengrill(void* pvParameters) {
    Serial.println("Launching task :: Opengrill");
    delay(5);   //Give FreeRtos a chance to properly schedule the task

    String opengrill_server = "";
    int opengrill_port = 1883;
    String opengrill_user = "";
    String opengrill_password = "";
    bool first_run = true;

    unsigned long last_publish_time = 0;
    unsigned long publish_interval_ms = 5000;

    bool connect_now = true;
    unsigned long last_connect_attempt = 0;
    unsigned long reconnect_delay_ms = RECONNECT_DELAY_MIN_MS;

    while (true){

        bool settings_changed = false;
        {
            SharedLock lock;    // Only compare and copy under the lock, the reconnect below is network I/O
            publish_interval_ms = static_cast<unsigned long>(config::publish_interval_seconds) * 1000;
            if(first_run || opengrill_server != config::opengrill_server || opengrill_port != config::opengrill_port
               || opengrill_user != config::opengrill_user || opengrill_password != config::opengrill_password){
                settings_changed = true;
                opengrill_server = config::opengrill_server;
                opengrill_port = config::opengrill_port;
                opengrill_user = config::opengrill_user;
                opengrill_password = config::opengrill_password;
            }
        }

        if(settings_changed){
            Serial.println("(Re)loaded Opengrill Settings");
            // Settings have changed. Drop the current connection so the new settings are used.
            first_run = false;

            if(config::opengrill_client.connected()){
                config::opengrill_client.disconnect();
            }
            config::opengrill_client.setup(opengrill_server, opengrill_port);

            connect_now = true;
            reconnect_delay_ms = RECONNECT_DELAY_MIN_MS;

            if(opengrill_server == ""){
                Serial.println("Opengrill server not set, skipping Opengrill connection");
            }
        }

        if(opengrill_server != "" && config::opengrill_client.connected()){
            config::opengrill_client.loop();
            config::opengrill_client.publish_requested();

            unsigned long now = millis();
            if (now - last_publish_time >= publish_interval_ms) {
                last_publish_time = now;
                config::opengrill_client.publish_grill();
            }
        } else if(opengrill_server != "" && grill::wifi_connected
                  && (connect_now || millis() - last_connect_attempt >= reconnect_delay_ms)){
            connect_now = false;
            last_connect_attempt = millis();

            if(config::opengrill_client.connect_once()){
                reconnect_delay_ms = RECONNECT_DELAY_MIN_MS;
            } else {
                reconnect_delay_ms = std::min(reconnect_delay_ms * 2, RECONNECT_DELAY_MAX_MS);
                Serial.printf("Opengrill retrying in %lu seconds\n", reconnect_delay_ms / 1000);
            }
        }

        delay(opengrill_server == "" ? 1000 : 50);
    }
}

// ***********************************
// * MQTT
// ***********************************

void task_mqtt(void* pvParameters) {
    Serial.println("Launching task :: MQTT");
    delay(5);   //Give FreeRtos a chance to properly schedule the task

    String mqtt_broker = "";
    int mqtt_port = 1883;
    String mqtt_topic = "";
    String mqtt_user = "";
    String mqtt_password = "";
    String discovery_key = "";     // what the discovery messages depend on, besides the connection
    bool first_run = true;

    unsigned long last_mqtt_publish_time = 0;
    unsigned long mqtt_publish_interval_ms = 5000;

    bool connect_now = true;
    unsigned long last_connect_attempt = 0;
    unsigned long reconnect_delay_ms = RECONNECT_DELAY_MIN_MS;

    while (true){

        bool settings_changed = false;
        {
            SharedLock lock;    // Only compare and copy under the lock, the reconnect below is network I/O
            mqtt_publish_interval_ms = static_cast<unsigned long>(config::publish_interval_seconds) * 1000;
            if(first_run || mqtt_broker != config::mqtt_broker || mqtt_port != config::mqtt_port || mqtt_topic != config::mqtt_topic
               || mqtt_user != config::mqtt_user || mqtt_password != config::mqtt_password){
                settings_changed = true;
                mqtt_broker = config::mqtt_broker;
                mqtt_port = config::mqtt_port;
                mqtt_topic = config::mqtt_topic;
                mqtt_user = config::mqtt_user;
                mqtt_password = config::mqtt_password;
            }
            String key = String(config::mqtt_ha_discovery) + "|" + config::temperature_unit + "|" + config::grill_name;
            if(key.length() > 0 && key != discovery_key){     // empty: no memory for it right now
                // The first time is covered by connecting
                if(discovery_key != ""){ config::mqtt_client.request_publish_discovery(); }
                discovery_key = key;
            }
        }

        if(settings_changed){
            Serial.println("(Re)loaded MQTT Settings");
            // Settings have changed. Drop the current connection so the new broker, credentials and
            // topics are used, reconnecting also subscribes to the new config topics.
            first_run = false;

            if(config::mqtt_client.connected()){
                config::mqtt_client.disconnect();
            }
            config::mqtt_client.setup(mqtt_broker, mqtt_port);

            connect_now = true;
            reconnect_delay_ms = RECONNECT_DELAY_MIN_MS;

            if(mqtt_broker == ""){
                Serial.println("MQTT broker not set, skipping MQTT connection");
            }
        }

        if(integration_stopping()){ integration_tick(); delay(10); continue; }
        const bool low_memory = tls::busy();    // an HTTPS connection needs what the messages use
        if(mqtt_broker != ""){ config::mqtt_client.set_low_memory(low_memory); }
        if(mqtt_broker != "" && config::mqtt_client.connected()){
            config::mqtt_client.loop();
            if(!low_memory){ config::mqtt_client.publish_requested(); }

            unsigned long now = millis();
            if (now - last_mqtt_publish_time >= mqtt_publish_interval_ms && !low_memory) {
                last_mqtt_publish_time = now;
                config::mqtt_client.publish_grill();
            }
        } else if(mqtt_broker != "" && grill::wifi_connected && !low_memory
                  && (connect_now || millis() - last_connect_attempt >= reconnect_delay_ms)){
            connect_now = false;
            last_connect_attempt = millis();

            if(config::mqtt_client.connect_once()){
                reconnect_delay_ms = RECONNECT_DELAY_MIN_MS;
            } else {
                reconnect_delay_ms = std::min(reconnect_delay_ms * 2, RECONNECT_DELAY_MAX_MS);
                Serial.printf("MQTT retrying in %lu seconds\n", reconnect_delay_ms / 1000);
            }
        }

        integration_tick();
        delay(50);
    }
}

// ***********************************
// * Buzzer alarm
// ***********************************

void task_alarm(void* pvParameters) {
    Serial.println("Launching task :: Alarm");
    delay(5);   //Give FreeRtos a chance to properly schedule the task

    int alarm_beep_todo = 0;  // The amount of beeps remaining when sounding the alarm

    while (true){

        int alarm = 0;          // Counter for easy checks to see if there is an alarm
        bool warn_before = false;   // A probe is getting close to its target
        bool step = false;          // A probe reached one of its steps

        //* Check for alarms and early warnings
        Probe* probes[] = {&grill::probe_1, &grill::probe_2, &grill::probe_3, &grill::probe_4,
                           &grill::probe_5, &grill::probe_6, &grill::probe_7, &grill::probe_8};
        for (size_t i = 0; i < 8; i++){
            Probe* probe = probes[i];
            if(probe->alarm){
                alarm++;
                grill::alarm_probes |= (1 << i);
            }
            if(probe->warn_before){
                probe->warn_before = false;
                warn_before = true;
            }
            if(probe->step_fired){
                probe->step_fired = 0;
                step = true;
            }
        }

        //* Timers that ran out just now sound like a probe that reached its target
        uint8_t finished;
        timers::Timer done[timers::MAX_TIMERS];
        {
            SharedLock lock;    // the timers
            finished = grill::timer_list.update(millis());
            for(size_t i = 0; i < timers::MAX_TIMERS; i++){
                if(finished & (1 << i)){
                    done[i] = grill::timer_list.at(i);
                    Serial.printf("Timer done: %s\n", done[i].name);
                }
            }
        }
        for(size_t i = 0; i < timers::MAX_TIMERS; i++){
            if(finished & (1 << i)){ notify::timer_done(done[i].name, done[i].probe); }
        }
        if(finished){
            alarm++;
            grill::alarm_timers |= finished;
            grill::resume_save_requested = true;    // or a crash now would sound it again after the restart
            display.wake();     // the TIME'S UP page should be seen
        }

        //* Trigger alarms if needed
        if(alarm > 0 && alarm_beep_todo == 0){
            display.wake();
            alarm_beep_todo = config::alarm_beep_amount;
        }

        uint8_t muted_probes = config::alarm_mute_probes.exchange(0);
        if(muted_probes){
            grill::alarm_probes &= ~muted_probes;
            // With every sounding probe muted, stop the beep cycle like the global mute does.
            if(grill::alarm_probes == 0){
                alarm_beep_todo = 0;
                warn_before = false;
            }
        }

        //* Mute alarms if needed
        if(config::alarm_mute == true){
            // When we need to mute we remove all needed alarms and wait
            // for 2 seconds for the probes and other devices to catch up
            delay(2000);

            alarm_beep_todo = 0;
            warn_before = false;
            step = false;
            config::alarm_mute = false;
            {
                // Step alerts stay: a press only closes the step page (the button task), a mute from
                // the app or MQTT clears them itself. Clearing them here would also close a step page
                // waiting behind TIME'S UP when the press that stopped the timer lands.
                SharedLock lock;
                grill::timer_list.clear_done();
            }
        }

        //* Early warning and steps, skipped while an alarm is sounding. A step sounds like the early warning.
        if((warn_before || (step && config::beep_at_step)) && alarm_beep_todo == 0){
            display.wake();
            grill::buzzer.beep(3, 400);
        }

        if(alarm_beep_todo > 0){
            alarm_beep_todo--;
            if(config::cucaracha_enabled)
                grill::buzzer.play_cucaracha();
            else
                grill::buzzer.beep(1, config::alarm_beep_duration_ms);
        }

        grill::alarm_sounding = alarm_beep_todo > 0;
        if(!grill::alarm_sounding){ grill::alarm_probes = 0; grill::alarm_timers = 0; }

        delay(100);
    }

}
// ***********************************
// * Power Button
// ***********************************

// The power button pin (GPIO35) is input-only without a pull resistor, so electrical noise can look
// like a press or a release, and one false release ends a long press early (shutdown instead of the
// settings page, or the other way round). A change only counts when 5 readings over 40 ms agree.
bool read_button_down(bool current_down){
    bool raw_down = digitalRead(gpio::power_button) == LOW;
    if(raw_down == current_down){ return current_down; }

    for(int sample = 0; sample < 4; sample++){
        delay(10);
        if((digitalRead(gpio::power_button) == LOW) != raw_down){ return current_down; }
    }
    return raw_down;
}

void task_powerbutton(void* pvParameters) {
    Serial.println("Launching task :: POWER BUTTON");
    delay(5);   //Give FreeRtos a chance to properly schedule the task

    // Reference timers
    unsigned long millis_pressed        = 0;
    unsigned long millis_current        = 0;
    unsigned long millis_button_start   = 0;

    // Time in ms that defines each button press breakpoint
    int short_press_time   = 1000;
    int medium_press_time  = config::press_seconds_shutdown * 1000;
    int long_press_time    = config::press_seconds_factory_reset * 1000;

    bool button_pressed    = false;
    bool button_down       = false;     // Debounced state of the button
    bool buzzed_short      = false;
    bool buzzed_medium     = false;
    bool buzzed_long       = false;

    if(digitalRead(gpio::power_button) == LOW){
        millis_button_start = millis();
    }

    while(true){
        button_down = read_button_down(button_down);

        if(button_down && not button_pressed) {
            // Initialize millis counter
            button_pressed = true;
            grill::last_button_ms.store(millis());
            millis_button_start = millis();
        } else if(button_down){
            millis_pressed = millis() - millis_button_start;

            // beep if the button is held long enough to indicate the action
            if(millis_pressed > short_press_time && buzzed_short == false){
                buzzed_short = true;
                grill::buzzer.beep(2, 100);
            }
            if(millis_pressed > medium_press_time && buzzed_medium == false){
                buzzed_medium = true;
                grill::buzzer.beep(3, 100);
            }
            if(millis_pressed > long_press_time && buzzed_long == false){
                buzzed_long = true;
                grill::buzzer.beep(3, 500);
            }
        }
        else if (!button_down && button_pressed)
        {
            button_pressed    = false;
            buzzed_short      = false;
            buzzed_medium     = false;
            buzzed_long       = false;

            millis_pressed = millis() - millis_button_start;

            // Serial.print("Button pressed for: ");
            // Serial.println(millis_pressed);

            if(millis_pressed < short_press_time) {
                Serial.println("Button pressed for less than 1 second");

                // Interrupts all running beeps
                config::alarm_mute = true;
                grill::buzzer.beep(1, 100);

                // A short press while a password reset code shows cancels it, so a code asked for by
                // someone else on the network doesn't cover the temperatures for 5 minutes
                // A short press on the TIME'S UP page stops the finished timers and goes back to the page
                // that was showing, instead of also moving on to the next page
                // A short press on a step page closes it (all waiting step pages), the same way
                bool cancelled_reset, stopped_timers, closed_steps;
                {
                    SharedLock lock;
                    cancelled_reset = config::admin_reset.active(millis());
                    if(cancelled_reset){ config::admin_reset.cancel(); }
                    stopped_timers = !cancelled_reset && grill::timer_list.done_mask() != 0;
                    if(stopped_timers){ grill::timer_list.clear_done(); }
                    uint8_t probe, step;
                    int more;
                    closed_steps = !cancelled_reset && !stopped_timers && grill::step_alerts.page(millis(), &probe, &step, &more);
                    if(closed_steps){ grill::step_alerts.close_page(); }
                }
                if(cancelled_reset || stopped_timers || closed_steps){ display.wake(); display.display_update(); }
                else { display.switch_page(); }
            }
            else if (millis_pressed < medium_press_time) {
                Serial.println("Button pressed 1-3 seconds");
                display.show_settings_page();
            }
            else if (millis_pressed < long_press_time) {
                Serial.println("Button pressed 3-10 seconds");
                save_resume_now();
                config::config_helper.save_off_reason("button");
                power.record_off_drain();
                announce_offline();
                power.shutdown();
            }
            else if (millis_pressed > long_press_time) {
                Serial.println("Button pressed for more than 10 seconds");
                config::config_helper.factory_reset();
            }
        }

        delay(100);
    }
}

// ***********************************
// * Probes
// ***********************************

history::LidWatch lid_watch[8];   // only used by record_history(), in the probes task

// ***********************************
// * Resume a cook after a restart
// ***********************************

// The probes, by index 0-7
Probe* resume_probe(int i){
    static Probe* probes[] = {&grill::probe_1, &grill::probe_2, &grill::probe_3, &grill::probe_4,
                              &grill::probe_5, &grill::probe_6, &grill::probe_7, &grill::probe_8};
    return probes[i];
}

constexpr uint32_t SAVE_EVERY_S   = 300;   // while a probe is connected or a timer runs: at most 5 minutes lost after a crash
constexpr uint32_t SAVE_MIN_GAP_S = 10;    // a change of alarm state is saved, but not more often than this
constexpr uint32_t TIMER_WAIT_S   = 600;   // saved timers wait longer: their time left depends on the time off

// The snapshot read at start-up, kept until decide_resume(); after that the copy each save takes.
// Too big for a stack. resume_mutex guards it and the file: the button, battery, web and probes
// tasks all save.
resume::Snapshot  resume_snapshot;
SemaphoreHandle_t resume_mutex    = nullptr;
volatile bool     resume_decided  = true;   // false while a loaded snapshot waits for decide_resume()
uint32_t          last_save_s     = 0;      // probes task only, uptime seconds
uint32_t          saved_signature = 0;      // probes task only
uint32_t          recheck_epoch   = 0;      // probes task only: saved_epoch of a cook carried on without a trusted time
// Saved timers waiting for the clock (probes task only), with the time they were saved
timers::TimerState pending_timers[timers::MAX_TIMERS];
uint8_t           pending_timer_count = 0;
uint32_t          pending_timer_epoch = 0;

uint32_t uptime_s(){ return (uint32_t)(esp_timer_get_time() / 1000000ULL); }

// Setup, before the tasks start: mounts the store and puts back what a saved cook already beeped and
// notified about, where the probe still has the same target. The steps keep their done flags.
void restore_resume_flags(){
    resume_mutex = xSemaphoreCreateMutex();
    if(!resume_store::begin()){ return; }
    if(!resume_store::load(resume_snapshot)){ return; }

    resume_decided = false;
    for(int i = 0; i < 8; i++){
        const resume::ProbeState& state = resume_snapshot.probes[i];
        Probe* probe = resume_probe(i);
        if(!resume::flags_apply(state, probe->target_temperature, probe->minimum_temperature)){ continue; }
        probe->restore_beep_flags(state.beep_flags);
        notify::restore_watch(i, state.watch);
        probe->stalled = state.watch.stalled();    // until the history is back, or the stall would be news again
        probe->steps.restore(resume::steps_done_for(state, probe->steps), state.step_armed != 0);
    }
    Serial.println("Resume: found a saved cook");
}

// Probes task: undoes restore_resume_flags() (and the graph) for a saved cook that turns out to be
// another, older one. Without it yesterday's steps would stay done on today's cook.
void forget_resume(){
    SharedLock lock;
    for(int i = 0; i < 8; i++){
        Probe* probe = resume_probe(i);
        probe->steps.rearm();
        probe->restore_beep_flags(0);
        notify::restore_watch(i, notify::ProbeWatch());
        grill::probe_history[i].clear();
        probe->eta_seconds = history::ETA_UNKNOWN;
        probe->eta_rough   = false;
        probe->stalled     = false;
    }
    grill::resumed_off_s = -1;
    pending_timer_count  = 0;
}

// Starts saved timers again, gap_s after they were saved. One that ran out in the meantime sounds
// TIME'S UP (and notifies) once, through the alarm task.
void restore_timers(const timers::TimerState* saved, uint8_t count, uint32_t gap_s){
    SharedLock lock;
    uint8_t restored = 0;
    for(uint8_t t = 0; t < count; t++){
        if(grill::timer_list.restore(saved[t], millis(), gap_s * 1000UL) >= 0){ restored++; }
        else { Serial.printf("Resume: no room for timer %s, 6 timers run\n", saved[t].name); }
    }
    if(restored > 0){ Serial.printf("Resume: %u timer(s) carried on, %u s later\n", restored, gap_s); }
}

// Probes task: timers carried on without knowing the time wait for the clock, up to TIMER_WAIT_S
void restore_pending_timers(){
    if(pending_timer_count == 0){ return; }
    uint32_t gap;
    uint32_t now = grill::clock_known() ? (uint32_t)time(nullptr) : 0;
    if(resume::decide(pending_timer_epoch, now, false, &gap) == resume::RESTORE_KNOWN_GAP){
        restore_timers(pending_timers, pending_timer_count, gap);
        pending_timer_count = 0;
    } else if(grill_clock::trusted()){      // a better time won't come
        Serial.printf("Resume: the clock doesn't fit the time of the save, %u saved timer(s) dropped\n", pending_timer_count);
        pending_timer_count = 0;
    } else if(uptime_s() >= TIMER_WAIT_S){
        Serial.println("Resume: the time is still unknown, the saved timers are dropped");
        pending_timer_count = 0;
    }
}

// Probes task: a cook carried on without a trusted time is checked again once there is one
void recheck_resume(){
    if(recheck_epoch == 0 || !grill_clock::trusted()){ return; }
    uint32_t gap;
    // Its age when the grill started: the time since then is part of this cook, however late the clock came
    uint32_t started = (uint32_t)time(nullptr) - uptime_s();
    bool older = resume::decide(recheck_epoch, started, true, &gap) == resume::DISCARD;
    recheck_epoch = 0;
    if(!older){ return; }
    Serial.println("Resume: the cook carried on was older than 12 hours, starting fresh");
    forget_resume();
    grill::resume_save_requested = true;    // the file holds the old cook too
}

// Probes task: Clear history while the saved cook waits for the clock takes the graph out of that cook,
// in the file too, or it would come back after another restart in the meantime
void clear_waiting_graphs(){
    uint8_t mask;
    {
        SharedLock lock;
        mask = resume::cleared_graphs;
        resume::cleared_graphs = 0;
    }
    if(mask == 0){ return; }
    xSemaphoreTake(resume_mutex, portMAX_DELAY);
    resume::clear_graphs(resume_snapshot, mask);
    bool saved = resume_store::save(resume_snapshot);
    xSemaphoreGive(resume_mutex);
    if(!saved){ Serial.println("Resume: saving the cleared graph failed"); }
}

// Probes task: once there is a trusted time, or after CLOCK_WAIT_S without it, the saved graph comes back
// with a gap for the time the grill was off. A snapshot older than 12 hours is another cook.
void decide_resume(){
    uint32_t uptime = uptime_s();
    bool trusted = grill_clock::trusted();
    if(!trusted && uptime < resume::CLOCK_WAIT_S){ return; }

    uint32_t gap = 0;
    uint32_t now = grill::clock_known() ? (uint32_t)time(nullptr) : 0;
    bool may_discard = trusted && !resume_snapshot.epoch_unsure;
    resume::Decision decision = resume::decide(resume_snapshot.saved_epoch, now, may_discard, &gap);
    if(decision == resume::DISCARD){
        Serial.println("Resume: the saved cook is older than 12 hours, starting fresh");
        resume_store::erase();
        forget_resume();
    } else {
        // At least the time since start-up passed. With an unknown gap that is all there is, which
        // still leaves a visible break in the graph.
        uint32_t off = gap > uptime ? gap : uptime;
        SharedLock lock;
        resume::clear_graphs(resume_snapshot, resume::cleared_graphs);   // cleared since clear_waiting_graphs()
        grill::history_base_s = resume_snapshot.history_clock_s + off - uptime;
        uint32_t now_s = grill::history_now_s();
        for(int i = 0; i < 8; i++){
            grill::probe_history[i] = resume_snapshot.probes[i].history;
            grill::probe_history[i].add_gap(now_s, off);
        }
        grill::resumed_off_s = decision == resume::RESTORE_KNOWN_GAP ? (int32_t)gap : -2;
        if(!trusted && !resume_snapshot.epoch_unsure){ recheck_epoch = resume_snapshot.saved_epoch; }
    }
    // Timers need the real time off. Saved without a clock, it can't be known.
    uint8_t timer_count = resume_snapshot.timer_count <= timers::MAX_TIMERS ? resume_snapshot.timer_count : 0;
    if(decision == resume::RESTORE_KNOWN_GAP){
        restore_timers(resume_snapshot.timers, timer_count, gap);
    } else if(decision == resume::RESTORE_UNKNOWN_GAP && resume_snapshot.saved_epoch != 0){
        memcpy(pending_timers, resume_snapshot.timers, sizeof(pending_timers));
        pending_timer_count = timer_count;
        pending_timer_epoch = resume_snapshot.saved_epoch;
    } else if(decision == resume::RESTORE_UNKNOWN_GAP && timer_count > 0){
        Serial.printf("Resume: the time of the save is unknown, %u saved timer(s) dropped\n", timer_count);
    }
    if(decision != resume::DISCARD){
        Serial.printf("Resume: carried on the cook, off for %d s\n", (int)grill::resumed_off_s);
    }
    last_save_s    = uptime;
    resume_decided = true;
}

// Copies the cook into resume_snapshot. Holding resume_mutex.
void capture_resume(){
    SharedLock lock;    // the history and the steps
    resume_snapshot.saved_epoch     = grill::clock_known() ? (uint32_t)time(nullptr) : 0;
    resume_snapshot.epoch_unsure    = resume_snapshot.saved_epoch != 0 && !grill_clock::trusted() ? 1 : 0;
    resume_snapshot.history_clock_s = grill::history_now_s();
    for(int i = 0; i < 8; i++){
        resume::ProbeState& state = resume_snapshot.probes[i];
        Probe* probe = resume_probe(i);
        state.history    = grill::probe_history[i];
        state.watch      = notify::watch(i);
        state.beep_flags = probe->beep_flags();
        state.target     = probe->target_temperature;
        state.minimum    = probe->minimum_temperature;
        state.step_count = (uint8_t)probe->steps.count();
        for(size_t s = 0; s < steps::MAX_STEPS; s++){
            state.step_temperatures[s] = s < probe->steps.count() ? probe->steps.at(s).temperature : 0;
        }
        state.step_done  = probe->steps.done_mask();
        state.step_armed = probe->steps.armed() ? 1 : 0;
    }
    memset(resume_snapshot.timers, 0, sizeof(resume_snapshot.timers));
    resume_snapshot.timer_count = (uint8_t)grill::timer_list.export_running(resume_snapshot.timers, millis());
}

void save_resume_now(){
    // Not before decide_resume(): the file still holds the cook that may come back
    if(!resume_decided || resume_mutex == nullptr){ return; }
    // Missing storage is logged once, at start-up; after a factory reset nothing may be saved
    if(!resume_store::available()){ return; }
    xSemaphoreTake(resume_mutex, portMAX_DELAY);
    capture_resume();                                   // under the SharedLock
    bool saved = resume_store::save(resume_snapshot);   // the file write outside it
    xSemaphoreGive(resume_mutex);
    if(!saved){ Serial.println("Resume: saving the cook failed"); }
}

// Changes when something worth saving soon changes: the alarm flags, step done flags, notify state
// and which timers run
uint32_t resume_signature(){
    uint8_t bytes[8 * (2 + sizeof(notify::ProbeWatch)) + timers::MAX_TIMERS];
    size_t n = 0;
    SharedLock lock;    // the steps
    for(int i = 0; i < 8; i++){
        Probe* probe = resume_probe(i);
        bytes[n++] = probe->beep_flags();
        bytes[n++] = probe->steps.done_mask();
        notify::ProbeWatch watch = notify::watch(i);
        memcpy(bytes + n, &watch, sizeof(watch));
        n += sizeof(watch);
    }
    for(size_t t = 0; t < timers::MAX_TIMERS; t++){
        const timers::Timer& timer = grill::timer_list.at((int)t);
        bytes[n++] = timer.done ? 0 : timer.id;
    }
    return resume::crc32(bytes, n);
}

// Probes task, every loop: every SAVE_EVERY_S while a probe is connected or a timer runs, at most
// SAVE_MIN_GAP_S after the alarm state or the timers changed, and right away when asked (a timer ran
// out, the history was cleared)
void save_resume_when_due(){
    uint32_t now = uptime_s();
    uint32_t signature = resume_signature();
    bool cooking = false;       // a probe is connected or a timer runs
    for(int i = 0; i < 8; i++){ cooking = cooking || resume_probe(i)->connected; }
    {
        SharedLock lock;    // the timers
        cooking = cooking || grill::timer_list.first_running(millis()) >= 0;
    }

    bool periodic = cooking && now - last_save_s >= SAVE_EVERY_S;
    bool changed  = signature != saved_signature && now - last_save_s >= SAVE_MIN_GAP_S;
    bool asked    = grill::resume_save_requested;
    if(!periodic && !changed && !asked){ return; }

    grill::resume_save_requested = false;
    saved_signature = signature;
    last_save_s     = now;
    save_resume_now();
}

// Adds a history sample for every probe and refreshes its time-to-target estimate, the stall and the lid
void record_history(){
    Probe* probes[] = {&grill::probe_1, &grill::probe_2, &grill::probe_3, &grill::probe_4,
                       &grill::probe_5, &grill::probe_6, &grill::probe_7, &grill::probe_8};
    uint32_t now_s = grill::history_now_s();    // must match get_api_history()'s clock

    SharedLock lock;    // the history is read by the webserver and mqtt tasks, temperature_unit can change
    bool fahrenheit = config::temperature_unit == "fahrenheit";
    bool any_history_before = false;
    for(int i = 0; i < 8; i++){ any_history_before |= !grill::probe_history[i].empty(); }

    for(int i = 0; i < 8; i++){
        Probe& probe = *probes[i];
        grill::probe_history[i].add(now_s, probe.connected, probe.celcius);
        history::Estimate estimate = history::estimate_for_probe(grill::probe_history[i], probe.connected,
                                                     probe.target_temperature, probe.minimum_temperature, fahrenheit);
        probe.eta_seconds = estimate.seconds;
        probe.eta_rough   = estimate.rough;
        probe.stalled = history::stalled_for_probe(grill::probe_history[i], probe.connected,
                                                   probe.target_temperature, probe.minimum_temperature, fahrenheit);
        bool range_mode = probe.connected && probe.target_temperature > 0 && probe.minimum_temperature > 0;
        lid_watch[i].update(now_s, range_mode, (uint32_t)std::max(config::lid_pause_minutes, 0) * 60,
                            grill::probe_history[i].sharp_drop_from(), grill::probe_history[i].newest());
        probe.lid_open = lid_watch[i].open();
    }
    bool any_history_after = false;
    for(int i = 0; i < 8; i++){ any_history_after |= !grill::probe_history[i].empty(); }
    grill::cook_session.update(any_history_before, any_history_after);
}

// A probe that just reached its target starts its rest timer ("Rest: Brisket"), unless it has no rest
// time or its rest timer already runs
void start_rest_timers(){
    Probe* probes[] = {&grill::probe_1, &grill::probe_2, &grill::probe_3, &grill::probe_4,
                       &grill::probe_5, &grill::probe_6, &grill::probe_7, &grill::probe_8};
    for(uint8_t i = 0; i < 8; i++){
        Probe* probe = probes[i];
        if(!probe->reached_target){ continue; }
        probe->reached_target = false;
        SharedLock lock;    // the timers and the probe name
        if(probe->rest_minutes <= 0 || probe->minimum_temperature > 0 || grill::timer_list.has_rest_for(i + 1)){ continue; }
        String name = "Rest: " + probe->name;
        if(grill::timer_list.start(name.c_str(), (uint32_t)probe->rest_minutes * 60000UL, i + 1, millis()) < 0){
            Serial.printf("No room for the rest timer of probe %u, 6 timers run\n", i + 1);
        }
    }
}

// Steps that the probes just climbed through: the alarm task beeps, the screen shows a page
void check_steps(){
    Probe* probes[] = {&grill::probe_1, &grill::probe_2, &grill::probe_3, &grill::probe_4,
                       &grill::probe_5, &grill::probe_6, &grill::probe_7, &grill::probe_8};
    bool wake = false;
    for(uint8_t i = 0; i < 8; i++){
        Probe* probe = probes[i];
        steps::Step fired_steps[steps::MAX_STEPS];   // copied under the lock, sent and printed after it
        size_t fired_count = 0;
        float temperature, target;
        {
            SharedLock lock;    // the steps are also changed by the web and mqtt tasks
            bool target_mode = probe->target_temperature > 0 && probe->minimum_temperature <= 0;
            uint8_t fired = probe->steps.update(probe->connected, target_mode, probe->temperature, probe->target_temperature);
            if(!fired){ continue; }
            uint8_t highest = 0;
            for(uint8_t s = 0; s < steps::MAX_STEPS; s++){
                if(fired & (1 << s)){ highest = s; fired_steps[fired_count++] = probe->steps.at(s); }
            }
            temperature = probe->temperature;
            target      = probe->target_temperature;
            probe->step_fired |= fired;
            grill::step_alerts.add(i, highest, millis());
        }
        // One notification per step: two passed in one reading are two messages
        for(size_t s = 0; s < fired_count; s++){
            Serial.printf("Step on probe %u: %s at %d\n", i + 1, fired_steps[s].action, fired_steps[s].temperature);
            notify::step_reached(i, fired_steps[s].action, fired_steps[s].temperature, temperature, target);
        }
        wake = true;
    }
    if(wake){ display.wake(); }    // the step page should be seen
}

void task_probes(void* pvParameters) {
    Serial.println("Launching task :: PROBES");
    delay(5);   //Give FreeRtos a chance to properly schedule the task

    pinMode(gpio::mux_selector_a, OUTPUT);
    pinMode(gpio::mux_selector_b, OUTPUT);
    pinMode(gpio::mux_selector_c, OUTPUT);

    // Samples every FINE_INTERVAL_S. Advanced by the interval instead of set to millis(), so the loop's
    // own run time doesn't stretch the history's time axis.
    unsigned long next_history_ms = millis();

    for (;;) {
        // Read probes and also check if beeps/alarms/.. are needed
        grill::probe_1.calculate_temperature(); grill::probe_1.check_temperature_status();
        grill::probe_2.calculate_temperature(); grill::probe_2.check_temperature_status();
        grill::probe_3.calculate_temperature(); grill::probe_3.check_temperature_status();
        grill::probe_4.calculate_temperature(); grill::probe_4.check_temperature_status();
        grill::probe_5.calculate_temperature(); grill::probe_5.check_temperature_status();
        grill::probe_6.calculate_temperature(); grill::probe_6.check_temperature_status();
        grill::probe_7.calculate_temperature(); grill::probe_7.check_temperature_status();
        grill::probe_8.calculate_temperature(); grill::probe_8.check_temperature_status();
        start_rest_timers();
        check_steps();
        notify::check_probes();

        if(!resume_decided){ clear_waiting_graphs(); decide_resume(); }
        else { recheck_resume(); restore_pending_timers(); }

        // No samples until a saved cook is back in, or they would land before its history
        if(resume_decided && (long)(millis() - next_history_ms) >= 0){
            record_history();
            next_history_ms += history::FINE_INTERVAL_S * 1000;
            // Fell behind by more than one sample (should not happen): resync instead of catching up
            if((long)(millis() - next_history_ms) >= 0){ next_history_ms = millis() + history::FINE_INTERVAL_S * 1000; }
        }

        if(resume_decided){ save_resume_when_due(); }

        delay(config::power_saving ? 1000 : 500);
    }
}

// ***********************************
// * Battery
// ***********************************

constexpr int OFF_DRAIN_CHARGING_READS = 15;

void task_battery(void* pvParameters) {
    Serial.println("Launching task :: BATTERY");
    delay(5);   //Give FreeRtos a chance to properly schedule the task

    if (!battery.init()) {
        Serial.println("Battery: fuel gauge not found, battery level can't be read");
    }
    power.startup();

    bool evaluate_off_drain = esp_reset_reason() == ESP_RST_DEEPSLEEP;
    int off_drain_reads = 0;
    LowBattery low_battery;
    AutoOff auto_off;
    uint32_t last_button = grill::last_button_ms.load();
    for (;;) {
        if(remote_power_off_requested()){ save_resume_now(); config::config_helper.save_off_reason("remote"); power.record_off_drain(); announce_offline(); power.shutdown(); }
        bool read_ok = battery.read_battery();
        if (evaluate_off_drain && read_ok && grill::battery_remaining_mah.load() > 0) {
            // Right after waking the fuel gauge may not have detected the discharge yet, which reads as
            // charging. Only believe "charging" once it has lasted for several reads (1 per second).
            if (!grill::battery_charging || ++off_drain_reads >= OFF_DRAIN_CHARGING_READS) {
                power.evaluate_off_drain();
                evaluate_off_drain = false;
            }
        }
        notify::check_battery(read_ok, grill::battery_percentage, grill::battery_charging);

        // Switch off cleanly before an empty battery causes brownouts and reboot loops
        if (low_battery.update(read_ok, grill::battery_percentage, grill::battery_millivolts, grill::battery_charging)) {
            Serial.printf("Battery empty (%d%%, %d mV), switching off\n", grill::battery_percentage, grill::battery_millivolts);
            grill::buzzer.beep(3, 300);
            save_resume_now();
            config::config_helper.save_off_reason("low_battery");
            power.record_off_drain();
            announce_offline();
            power.shutdown();
        }

        AutoOffInputs inputs{};
        uint32_t timeout;
        {
            SharedLock lock;
            Probe* probes[] = {&grill::probe_1, &grill::probe_2, &grill::probe_3, &grill::probe_4,
                               &grill::probe_5, &grill::probe_6, &grill::probe_7, &grill::probe_8};
            for (int i = 0; i < 8; ++i) {
                inputs.probe_connected = inputs.probe_connected || probes[i]->connected;
            }
            inputs.timer_running = grill::timer_list.first_running(millis()) >= 0;
            timeout = config::auto_off_minutes;
        }
        inputs.alarm = grill::alarm_sounding;
        inputs.charging = grill::battery_charging;
        uint32_t button = grill::last_button_ms.load();
        inputs.button_activity = button != last_button;
        last_button = button;
        uint32_t now = millis();
        AutoOffAction action = auto_off.update(now, timeout, inputs);
        int32_t remaining = auto_off.seconds_left(now);
        grill::auto_off_in_seconds.store(remaining);
        if (action == AutoOffAction::Warn) {
            grill::auto_off_warning.store(true);
            grill::buzzer.beep(3, 300);
            display.wake();
        } else if (remaining < 0 || remaining > 60) {
            grill::auto_off_warning.store(false);
        }
        if (action == AutoOffAction::Off) {
            Serial.println("Auto-off: idle, switching off");
            save_resume_now();
            config::config_helper.save_off_reason("idle");
            power.record_off_drain();
            announce_offline();
            power.shutdown();
        }

        delay(1000);
    }
}

// ***********************************
// * Screen
// ***********************************

void task_screen(void* pvParameters) {
    Serial.println("Launching task :: SCREEN");
    delay(5);   //Give FreeRtos a chance to properly schedule the task

    //pinMode(gpio::power_screen_backlight, OUTPUT);
    //digitalWrite(gpio::power_screen_backlight, HIGH);

    display.init();

    for (;;) {
        if (!grill::shutting_down.load()) {
            display.display_update();
        }
        // Serial.println("screen update");

        delay(1000);
    }
}

// ***********************************
// * Stack monitor
// ***********************************

void check_heap() {
    multi_heap_info_t info;
    heap_caps_get_info(&info, MALLOC_CAP_8BIT);

    size_t used  = info.total_allocated_bytes;
    size_t free  = info.total_free_bytes;
    size_t total = used + free;

    printf("Heap: used=%u free=%u total=%u min_free=%u\n",
           used, free, total, info.minimum_free_bytes);
}

size_t get_task_stack_used(TaskHandle_t handle, size_t stackSizeBytes) {
    size_t freeBytes = uxTaskGetStackHighWaterMark(handle) * sizeof(StackType_t);
    return stackSizeBytes - freeBytes;
}

void task_stackmonitor(void* pvParameters) {
    Serial.println("Launching task :: STACK MONITOR");
    delay(5);   //Give FreeRtos a chance to properly schedule the task

    size_t used = 0;

    for (;;) {
        // https://www.freertos.org/Why-FreeRTOS/FAQs/Memory-usage-boot-times-context#how-big-should-the-stack-be

        Serial.println("|++++++++++++++ HEAP  +++++++++++++++|");
        check_heap();

        Serial.println("|++++++++++++++ STACK +++++++++++++++|");

        used = get_task_stack_used(task::alarmTask, task::alarmStackSize);
        printf("ALARM stack used: %u/%u\n", used, task::alarmStackSize);

        used = get_task_stack_used(task::batteryTask, task::batteryStackSize);
        printf("BATTERY stack used: %u/%u\n", used, task::batteryStackSize);

        used = get_task_stack_used(task::mqttTask, task::mqttStackSize);
        printf("MQTT stack used: %u/%u\n", used, task::mqttStackSize);

        used = get_task_stack_used(task::powerbuttonTask, task::powerbuttonStackSize);
        printf("POWERBUTTON stack used: %u/%u\n", used, task::powerbuttonStackSize);

        used = get_task_stack_used(task::probesTask, task::probesStackSize);
        printf("PROBES stack used: %u/%u\n", used, task::probesStackSize);

        used = get_task_stack_used(task::screenTask, task::screenStackSize);
        printf("SCREEN stack used: %u/%u\n", used, task::screenStackSize);

        used = get_task_stack_used(task::webserverTask, task::webserverStackSize);
        printf("WEBSERVER stack used: %u/%u\n", used, task::webserverStackSize);

        used = get_task_stack_used(task::stackmonitorTask, task::stackmonitorStackSize);
        printf("STACKMONITOR stack used: %u/%u\n", used, task::stackmonitorStackSize);

        delay(5000);
    }
}



void loop() {
    // To make sure that the loop idle does not block freeRTOS
    delay(10000);
}
