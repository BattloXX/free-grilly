#pragma once
#include <cstdint>

struct AutoOffInputs {
    bool probe_connected[8];
    float probe_celsius[8];
    bool alarm;
    bool charging;
    bool button_activity;
};
enum class AutoOffAction { None, Warn, Off };
class AutoOff {
public:
    AutoOffAction update(uint32_t now_ms, uint32_t timeout_minutes, const AutoOffInputs& inputs);
    int32_t seconds_left(uint32_t now_ms) const;
private:
    bool connected_[8]{};
    float reference_[8]{};
    bool initialized_ = false;
    bool warning_ = false;
    uint32_t idle_start_ = 0;
    uint32_t warning_start_ = 0;
    uint32_t timeout_ms_ = 0;
};
