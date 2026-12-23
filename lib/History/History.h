#pragma once
#include <stddef.h>
#include <stdint.h>

// Temperature history of one probe, kept in RAM only (lost on restart). Plain C++ without
// Arduino, so test/test_history runs on the host: pio test -e native
//
// Two tiers: the fine tier holds the last 30 minutes at 10 s per value, the coarse tier the whole
// cook. The coarse tier starts at 60 s per value; when its 120 slots are full, neighbouring pairs
// are merged and the interval doubles, so it never runs out and never grows.
namespace history {

constexpr int      FINE_SIZE               = 180;
constexpr uint32_t FINE_INTERVAL_S         = 10;
constexpr int      COARSE_SIZE             = 120;
constexpr uint32_t COARSE_START_INTERVAL_S = 60;
constexpr uint32_t RESET_AFTER_UNPLUGGED_S = 600;        // a probe unplugged this long starts fresh
constexpr int16_t  NO_VALUE                = INT16_MIN;  // a gap: the probe was unplugged
constexpr int32_t  ETA_UNKNOWN             = -1;
constexpr uint32_t MAX_GAP_S               = 12 * 3600;  // add_gap() adds at most this much

// Tenths of a degree, NO_VALUE for NaN or infinity, clamped to the int16 range
int16_t to_tenths(float celcius);

// Time to target. rough: early in the cook, or only worked out from the current rate.
struct Estimate {
    int32_t seconds;                                     // ETA_UNKNOWN when unknown, rough is false then
    bool    rough;
};

class ProbeHistory {
public:
    // Adds one sample. Call every FINE_INTERVAL_S seconds with the seconds since boot.
    void add(uint32_t now_s, bool connected, float celcius);
    void clear();
    bool empty() const { return fine_count_ == 0 && coarse_count_ == 0; }

    // The grill was off for `seconds` (at most MAX_GAP_S): adds NO_VALUE samples for that time, the
    // last one at now_s, so the graph shows a gap. An empty history stays empty.
    void add_gap(uint32_t now_s, uint32_t seconds);

    int      fine_count() const        { return fine_count_; }
    int16_t  fine_at(int i) const;     // i = 0 is the oldest
    uint32_t fine_newest_s() const     { return fine_newest_s_; }

    int      coarse_count() const      { return coarse_count_; }
    int16_t  coarse_at(int i) const    { return coarse_[i]; }   // i = 0 is the oldest
    uint32_t coarse_interval_s() const { return coarse_interval_s_; }
    uint32_t coarse_newest_s() const   { return coarse_newest_s_; }

    // Seconds until target_celcius at the rate of the last 10 minutes, or ETA_UNKNOWN when there
    // are less than 3 minutes of readings, the temperature isn't rising by at least 0.05 degrees
    // per minute, the target is already reached, or it would take more than 24 hours.
    int32_t eta_seconds(float target_celcius) const;

    // Seconds until target_celcius, from how far the cook is and how long that took, compared with the
    // course of a typical cook: a roast, or low and slow from 87.5 degrees (190 F). Needs no pit
    // probe and has an answer in the stall. Near the target the rate of eta_seconds() takes over.
    // Unknown before 10 % of the way and in the first 10 minutes. A cook that starts above 30
    // degrees (the probe was put in late, or the history was cleared) only has the current rate.
    Estimate estimate(float target_celcius) const;

    // The stall: the last 20 minutes stayed within 1.5 degrees, somewhere between 60 and 80 degrees
    // (where brisket and pork shoulder stall), and the target is at least 5 degrees higher.
    bool stalled(float target_celcius) const;

    // A sharp drop, like opening the lid: the highest reading of the last minute is at least 8 degrees
    // above the newest. Returns that high in tenths, NO_VALUE when there is no such drop.
    int16_t sharp_drop_from() const;
    int16_t newest() const;            // the newest reading in tenths, NO_VALUE when none

private:
    int16_t  fine_[FINE_SIZE];
    int      fine_head_         = 0;     // next write position in the ring
    int      fine_count_        = 0;
    uint32_t fine_newest_s_     = 0;

    int16_t  coarse_[COARSE_SIZE];
    int      coarse_count_      = 0;
    uint32_t coarse_interval_s_ = COARSE_START_INTERVAL_S;
    uint32_t coarse_newest_s_   = 0;

    // The coarse slot being filled
    int32_t  slot_sum_          = 0;     // tenths
    int      slot_valid_        = 0;
    int      slot_samples_      = 0;

    bool     plugged_in_        = false;
    uint32_t unplugged_since_s_ = 0;

    // The start of the cook: the last reading within a degree of the lowest one, before the climb.
    // So the time the food lay waiting doesn't count. A jump starts over.
    struct Start {
        int16_t  lowest   = NO_VALUE;
        int16_t  value    = NO_VALUE;
        uint32_t at_s     = 0;
        bool     climbing = false;
    };
    Start    start_;
    Start    kept_;                      // the start before a jump, for a probe that is put back
    int16_t  kept_last_         = NO_VALUE;     // the reading before that jump
    uint32_t kept_s_            = 0;

    int16_t  last_value_        = NO_VALUE;     // the last valid reading, also after a long gap
    uint32_t last_s_            = 0;
    bool     jump_up_seen_      = false;
    uint32_t jump_up_s_         = 0;            // the last reading that was part of a jump up

    void add_value(uint32_t now_s, int16_t value);
    void track_start(uint32_t now_s, int16_t value);
    int  jump(uint32_t now_s, int16_t value) const;
};

// estimate() for a probe in target mode (target > 0, minimum <= 0), unknown otherwise.
// target and minimum are in the display unit; fahrenheit converts the target to Celsius first.
Estimate estimate_for_probe(const ProbeHistory& history, bool connected, float target, float minimum, bool fahrenheit);

// The estimate on the grill's screen: "in 1:20" (rounded up to whole minutes), or "in ~3h" and
// "in ~25m" when it is rough
void eta_text(char* out, size_t size, int32_t seconds, bool rough);

// Lid open: after a sharp drop in range mode, the "too low" alarm waits up to pause_s seconds for the
// temperature to come back. It ends when the reading is back within 2 degrees of where it dropped
// from, when the pause is over, or when the probe leaves range mode.
class LidWatch {
public:
    void update(uint32_t now_s, bool range_mode, uint32_t pause_s, int16_t drop_from, int16_t newest);
    bool open() const { return open_; }
private:
    bool     open_    = false;
    uint32_t until_s_ = 0;
    int16_t  before_  = NO_VALUE;
};

// Whether a probe in target mode is in the stall, false in any other mode. Units as estimate_for_probe.
bool stalled_for_probe(const ProbeHistory& history, bool connected, float target, float minimum, bool fahrenheit);

}
