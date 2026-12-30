#include "AutoOff.h"

AutoOffAction AutoOff::update(uint32_t now, uint32_t minutes, const AutoOffInputs& in) {
    bool active = in.probe_connected || in.timer_running || in.alarm || in.charging || in.button_activity;
    timeout_ms_ = minutes * 60000u;
    if (!initialized_ || active || !minutes) {
        initialized_ = true;
        idle_start_ = now;
        warning_ = false;
        return AutoOffAction::None;
    }
    if (warning_) {
        return uint32_t(now - warning_start_) >= 60000u ? AutoOffAction::Off : AutoOffAction::None;
    }
    if (uint32_t(now - idle_start_) >= timeout_ms_) {
        warning_ = true;
        warning_start_ = now;
        return AutoOffAction::Warn;
    }
    return AutoOffAction::None;
}

int32_t AutoOff::seconds_left(uint32_t now) const {
    if (!initialized_ || !timeout_ms_) return -1;
    uint32_t elapsed = warning_ ? uint32_t(now - warning_start_) : uint32_t(now - idle_start_);
    uint32_t duration = warning_ ? 60000u : timeout_ms_ + 60000u;
    return elapsed >= duration ? 0 : (duration - elapsed + 999u) / 1000u;
}
