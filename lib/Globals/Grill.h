#pragma once

#include <Arduino.h>
#include <atomic>
#include <time.h>
#include "esp_timer.h"
#include "History.h"
#include "CookSession.h"
#include "Timers.h"
#include "ProbeSteps.h"

class Probe;
class Buzzer;

namespace grill {

    // Battery
    extern int battery_percentage;
    extern std::atomic<uint32_t> last_button_ms;
    extern std::atomic<bool> auto_off_warning;
    extern std::atomic<int32_t> auto_off_in_seconds;
    extern bool battery_charging;
    // Cell voltage in millivolts, read alongside the percentage. 0 = unknown (fuel gauge read failed).
    extern int battery_millivolts;
    // Latest remaining-capacity read, -1 when unavailable. Atomic for the power-button task.
    extern std::atomic<int> battery_remaining_mah;

    // Buzzer
    extern Buzzer buzzer;
    // True while an alarm is actively beeping, written only by task_alarm
    extern volatile bool alarm_sounding;
    // Bitmask of probes that caused the current alarm, bit (n-1) for probe n. Written only by
    // task_alarm, cleared with alarm_sounding once the alarm is finished or muted.
    extern volatile uint8_t alarm_probes;
    // Bitmask of timer slots that caused the current alarm, bit n for slot n. Like alarm_probes.
    extern volatile uint8_t alarm_timers;

    // Countdown timers. Started from the API, run out in task_alarm, read by the screen, the API and
    // mqtt: only touch them under the SharedLock.
    extern timers::TimerList timer_list;
    extern steps::StepAlerts step_alerts;   // under SharedLock

    // Wifi
    extern bool wifi_connected;
    // Current ip, config::wifi_ip is the static ip setting. A fixed buffer instead of a String: it is
    // written by the wifi event task and read by others without a lock, a String could be freed mid-read.
    extern char wifi_ip[16];
    extern int wifi_signal;
    // "grilly-plus-" + first 8 hex chars of config::grill_uuid, computed once at boot (Settings.h)
    // after load_settings and before WiFi starts. Read-only after that, so no lock is needed.
    extern char hostname[32];

    // Diagnostics
    // Short stable code for esp_reset_reason(), set once at boot from a string literal so the
    // pointer stays valid for the life of the program. See main.cpp setup().
    extern const char* last_reset_reason;
    extern bool restarted_after_crash;       // set once in setup(): a panic or a watchdog restarted the grill
    // Reason the device was last switched off deliberately, loaded from NVS at boot and kept until
    // the next deliberate off. "" = unknown. See GrillConfig::save_off_reason.
    extern char last_off_reason[16];
    // Set before preparing the pins for deep sleep, so other tasks leave the display alone.
    extern std::atomic<bool> shutting_down;
    // Retained across deep sleep; reset on a real power-on reset.
    extern uint32_t sleep_wakes;
    extern uint32_t sleep_wakes_ignored;
    extern uint32_t off_drain_magic;
    extern uint16_t capacity_off_mah;
    extern int64_t time_off;
    extern uint32_t sleep_wakes_ignored_at_off;
    extern int32_t off_drain_ua;
    extern uint32_t off_seconds;
    extern int32_t off_capacity_drop_mah;
    extern uint32_t off_wakes_ignored;

    extern Probe probe_1;
    extern Probe probe_2;
    extern Probe probe_3;
    extern Probe probe_4;
    extern Probe probe_5;
    extern Probe probe_6;
    extern Probe probe_7;
    extern Probe probe_8;

    // Temperature history per probe, index = probe_id - 1. Written by the probes task, read by the
    // webserver and mqtt tasks, so only touch it under the SharedLock.
    extern history::ProbeHistory probe_history[8];
    extern history::CookSession cook_session;

    // The history's clock: seconds since start-up plus history_base_s. A cook that carries on after a
    // restart moves the base on, so the saved samples and the new ones share one time axis. Set once
    // by the probes task. esp_timer_get_time() instead of millis(), which wraps at ~49.7 days.
    extern volatile uint32_t history_base_s;
    inline uint32_t history_now_s(){ return (uint32_t)(esp_timer_get_time() / 1000000ULL) + history_base_s; }

    // -1 = this start didn't carry on a cook, -2 = it did but how long the grill was off is unknown,
    // else the seconds it was off
    extern volatile int32_t resumed_off_s;
    // Set by Clear history so the probes task saves the cook soon
    extern volatile bool resume_save_requested;

    // True once NTP or the app (POST /api/time) set the clock
    inline bool clock_known(){ return time(nullptr) > 1700000000; }
}

// Saves the cook right away (main.cpp), before the grill switches itself off or restarts for an update
void save_resume_now();
