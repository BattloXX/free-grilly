#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "History.h"

namespace history {

namespace {
    constexpr int   ETA_WINDOW_SAMPLES    = 60;          // 10 minutes of fine samples
    constexpr int   ETA_MIN_SAMPLES       = 18;          // 3 minutes
    constexpr float ETA_MIN_SLOPE_PER_MIN = 0.05f;
    constexpr int32_t ETA_MAX_S           = 24 * 3600;

    constexpr int     START_JUMP_SAMPLES   = 6;          // the minute before a reading
    constexpr int     START_JUMP           = 80;         // tenths: 8 degrees within that minute is not cooking
    constexpr int     START_SPREAD         = 10;         // tenths: 1 degree
    constexpr uint32_t GAP_RISE_S          = 3;          // a tenth per 3 s, 2 degrees a minute, can be cooking
    constexpr uint32_t KEEP_START_S        = 600;        // how long a pulled probe can carry on its cook
    constexpr int     KEEP_START_WITHIN    = 50;         // tenths: when it is back within 5 degrees
    constexpr uint32_t JUMP_SETTLE_S       = 60;         // the sensor still creeps to the food's temperature

    constexpr float   SHAPE_MIN_PROGRESS   = 0.10f;
    constexpr uint32_t SHAPE_MIN_ELAPSED_S = 600;        // a small step into the food looks like a fast cook
    constexpr int16_t SHAPE_MAX_START      = 300;        // tenths: 30 degrees
    constexpr float   SLOW_FROM            = 87.5f;      // a target of 190 F (87.8 C) is low and slow
    constexpr float   BLEND_FROM           = 0.60f;      // from here on the current rate counts too
    constexpr float   ROAST_ROUGH_UNTIL    = 0.70f;
    constexpr float   SLOW_ROUGH_UNTIL     = 0.85f;      // past the stall
    constexpr double  LINE_MAX_RATIO       = 3.0;        // a rate that says more than this is a stall

    // The share of the cooking time that has passed at 0, 5, 10 ... 100 % of the way from the start
    // temperature to the target. From simulated cooks.
    constexpr int   SHAPE_STEPS = 20;
    constexpr float ROAST_SHAPE[SHAPE_STEPS + 1] = {
        0, .086f, .139f, .185f, .222f, .263f, .303f, .338f, .378f, .418f, .460f,
        .500f, .543f, .591f, .635f, .689f, .743f, .803f, .863f, .929f, 1};
    constexpr float SLOW_SHAPE[SHAPE_STEPS + 1] = {
        0, .026f, .042f, .056f, .071f, .085f, .102f, .119f, .138f, .160f, .188f,
        .221f, .260f, .316f, .406f, .563f, .712f, .811f, .880f, .944f, 1};

    constexpr int     STALL_WINDOW_SAMPLES = 120;        // 20 minutes of fine samples
    constexpr int     STALL_MIN_VALID      = 108;        // 90 % of them, a short unplug is fine
    constexpr int16_t STALL_MAX_SPREAD     = 15;         // tenths: 1.5 degrees
    constexpr int16_t STALL_LOW            = 600;        // tenths: 60 degrees
    constexpr int16_t STALL_HIGH           = 800;        // tenths: 80 degrees
    constexpr float   STALL_TARGET_ABOVE   = 5.0f;       // degrees between the reading and the target

    constexpr int     DROP_WINDOW_SAMPLES  = 7;          // the newest reading and the minute before it
    constexpr int16_t DROP_MIN             = 80;         // tenths: 8 degrees
    constexpr int16_t LID_RECOVERED_WITHIN = 20;         // tenths: back within 2 degrees of the high

    int16_t average(int16_t a, int16_t b){
        if(a == NO_VALUE){ return b; }
        if(b == NO_VALUE){ return a; }
        return (int16_t)(((int32_t)a + b) / 2);
    }
}

int16_t to_tenths(float celcius){
    if(!isfinite(celcius)){ return NO_VALUE; }
    long tenths = lroundf(celcius * 10.0f);
    if(tenths >  32767){ return  32767; }
    if(tenths < -32767){ return -32767; }
    return (int16_t)tenths;
}

// Field by field: `*this = ProbeHistory()` would put a 600 byte temporary on the caller's stack
void ProbeHistory::clear(){
    fine_head_ = 0; fine_count_ = 0; fine_newest_s_ = 0;
    coarse_count_ = 0; coarse_interval_s_ = COARSE_START_INTERVAL_S; coarse_newest_s_ = 0;
    slot_sum_ = 0; slot_valid_ = 0; slot_samples_ = 0;
    plugged_in_ = false; unplugged_since_s_ = 0;
    start_.lowest = NO_VALUE; start_.value = NO_VALUE; start_.at_s = 0; start_.climbing = false;
    kept_.value = NO_VALUE; kept_last_ = NO_VALUE; kept_s_ = 0;
    last_value_ = NO_VALUE; last_s_ = 0;
    jump_up_seen_ = false; jump_up_s_ = 0;
}

void ProbeHistory::add(uint32_t now_s, bool connected, float celcius){
    if(connected){
        plugged_in_ = true;
        add_value(now_s, to_tenths(celcius));
        return;
    }

    bool empty = fine_count_ == 0 && coarse_count_ == 0 && slot_samples_ == 0;
    if(empty){ return; }

    if(plugged_in_){
        plugged_in_        = false;
        unplugged_since_s_ = now_s;
    }
    if(now_s - unplugged_since_s_ > RESET_AFTER_UNPLUGGED_S){
        clear();
        return;
    }
    add_value(now_s, NO_VALUE);
}

void ProbeHistory::add_gap(uint32_t now_s, uint32_t seconds){
    bool empty = fine_count_ == 0 && coarse_count_ == 0 && slot_samples_ == 0;
    if(empty){ return; }
    uint32_t samples = (seconds < MAX_GAP_S ? seconds : MAX_GAP_S) / FINE_INTERVAL_S;
    for(uint32_t k = samples; k > 0; k--){
        add_value(now_s - (k - 1) * FINE_INTERVAL_S, NO_VALUE);
    }
}

// Whether the reading can't come from cooking on: the probe went from the air into the food, into
// another piece, or out of it. 1 for a jump up, -1 for one down, 0 for none.
int ProbeHistory::jump(uint32_t now_s, int16_t value) const {
    bool recent = false;
    int first = fine_count_ > START_JUMP_SAMPLES ? fine_count_ - START_JUMP_SAMPLES : 0;
    for(int i = first; i < fine_count_; i++){
        int16_t before = fine_at(i);
        if(before == NO_VALUE){ continue; }
        recent = true;
        if(value - before >  START_JUMP){ return  1; }
        if(value - before < -START_JUMP){ return -1; }
    }
    if(recent || last_value_ == NO_VALUE){ return 0; }

    // After a gap (unplugged, or the grill was off) the food may have cooked on
    int32_t rise = value - last_value_;
    if(rise < -START_JUMP){ return -1; }
    return rise > START_JUMP + (int32_t)((now_s - last_s_) / GAP_RISE_S) ? 1 : 0;
}

// Call before the value goes into the fine tier
void ProbeHistory::track_start(uint32_t now_s, int16_t value){
    if(kept_.value != NO_VALUE && now_s - kept_s_ > KEEP_START_S){ kept_.value = NO_VALUE; }
    int direction = jump(now_s, value);
    if(direction != 0){
        // Remember a cook that was under way: the probe may come back, after wrapping for example
        if(kept_.value == NO_VALUE && start_.climbing && last_value_ - start_.value > START_JUMP){
            kept_       = start_;
            kept_last_  = last_value_;
            kept_s_     = now_s;
        }
        start_.lowest = NO_VALUE;
        if(direction > 0){ jump_up_s_ = now_s; jump_up_seen_ = true; }
    }
    last_value_ = value;
    last_s_     = now_s;

    if(kept_.value != NO_VALUE && abs(value - kept_last_) <= KEEP_START_WITHIN){
        start_ = kept_;
        return;
    }
    if(start_.lowest == NO_VALUE || value < start_.lowest){
        start_.lowest   = value;
        start_.climbing = false;
    } else if(start_.climbing || value - start_.lowest > START_SPREAD){
        start_.climbing = true;
        return;
    }
    start_.value = value;
    start_.at_s  = now_s;
}

void ProbeHistory::add_value(uint32_t now_s, int16_t value){
    if(value != NO_VALUE){ track_start(now_s, value); }
    fine_[fine_head_] = value;
    fine_head_        = (fine_head_ + 1) % FINE_SIZE;
    if(fine_count_ < FINE_SIZE){ fine_count_++; }
    fine_newest_s_    = now_s;

    slot_samples_++;
    if(value != NO_VALUE){
        slot_sum_ += value;
        slot_valid_++;
    }
    if(slot_samples_ * FINE_INTERVAL_S < coarse_interval_s_){ return; }

    coarse_[coarse_count_++] = slot_valid_ ? (int16_t)(slot_sum_ / slot_valid_) : NO_VALUE;
    coarse_newest_s_ = now_s;
    slot_sum_ = 0; slot_valid_ = 0; slot_samples_ = 0;

    // Full: merge neighbouring pairs right away, so every value in the tier has the same interval
    if(coarse_count_ == COARSE_SIZE){
        for(int i = 0; i < COARSE_SIZE / 2; i++){
            coarse_[i] = average(coarse_[2 * i], coarse_[2 * i + 1]);
        }
        coarse_count_       = COARSE_SIZE / 2;
        coarse_interval_s_ *= 2;
    }
}

int16_t ProbeHistory::fine_at(int i) const {
    return fine_[(fine_head_ - fine_count_ + i + FINE_SIZE) % FINE_SIZE];
}

int32_t ProbeHistory::eta_seconds(float target_celcius) const {
    int first = fine_count_ > ETA_WINDOW_SAMPLES ? fine_count_ - ETA_WINDOW_SAMPLES : 0;

    // Not through a jump up: the step from the air into the food is no cooking rate. After a drop
    // the fit starts at the lowest point, see below.
    if(jump_up_seen_ && fine_count_ > 0){
        uint32_t since = fine_newest_s_ - jump_up_s_;
        int usable = since > JUMP_SETTLE_S ? (int)((since - JUMP_SETTLE_S) / FINE_INTERVAL_S) : 0;
        if(fine_count_ - usable > first){ first = fine_count_ - usable; }
    }

    // A pulled probe or an opened lid can put a sharp dip in the window; fitting across it
    // drags the slope negative and hides a real recovery for up to 10 minutes. If the window's
    // lowest point fell at least 2 degrees from an earlier high, fit only from that low point on.
    {
        int16_t running_max = NO_VALUE, min_value = NO_VALUE, max_before_min = NO_VALUE;
        int min_index = first;
        for(int i = first; i < fine_count_; i++){
            int16_t value = fine_at(i);
            if(value == NO_VALUE){ continue; }
            if(min_value == NO_VALUE || value < min_value){
                min_value = value; min_index = i; max_before_min = running_max;
            }
            if(running_max == NO_VALUE || value > running_max){ running_max = value; }
        }
        if(max_before_min != NO_VALUE && max_before_min - min_value >= 20){ first = min_index; }
    }

    // Least squares line through the valid samples: x in seconds, y in degrees
    double n = 0, sum_x = 0, sum_y = 0, sum_xx = 0, sum_xy = 0;
    int16_t newest = NO_VALUE;
    for(int i = first; i < fine_count_; i++){
        int16_t value = fine_at(i);
        if(value == NO_VALUE){ continue; }
        double x = (double)(i - first) * FINE_INTERVAL_S;
        double y = value / 10.0;
        n++; sum_x += x; sum_y += y; sum_xx += x * x; sum_xy += x * y;
        newest = value;
    }
    if(n < ETA_MIN_SAMPLES){ return ETA_UNKNOWN; }

    double denominator = n * sum_xx - sum_x * sum_x;
    if(denominator <= 0){ return ETA_UNKNOWN; }
    double slope_per_s = (n * sum_xy - sum_x * sum_y) / denominator;
    if(slope_per_s * 60.0 < ETA_MIN_SLOPE_PER_MIN){ return ETA_UNKNOWN; }

    double remaining = target_celcius - newest / 10.0;
    if(remaining <= 0){ return ETA_UNKNOWN; }

    double eta = remaining / slope_per_s;
    if(eta > ETA_MAX_S){ return ETA_UNKNOWN; }
    return (int32_t)(eta + 0.5);
}

Estimate ProbeHistory::estimate(float target_celcius) const {
    const Estimate unknown = {ETA_UNKNOWN, false};

    int last = fine_count_ - 1;
    while(last >= 0 && fine_at(last) == NO_VALUE){ last--; }
    if(last < 0 || start_.value == NO_VALUE){ return unknown; }
    float now = fine_at(last) / 10.0f;
    if(now >= target_celcius){ return unknown; }

    int32_t line = eta_seconds(target_celcius);
    if(start_.value > SHAPE_MAX_START){
        return line == ETA_UNKNOWN ? unknown : Estimate{line, true};
    }

    float start    = start_.value / 10.0f;
    float progress = (now - start) / (target_celcius - start);
    uint32_t now_s   = fine_newest_s_ - (uint32_t)(fine_count_ - 1 - last) * FINE_INTERVAL_S;
    uint32_t elapsed = now_s - start_.at_s;
    if(progress < SHAPE_MIN_PROGRESS || elapsed < SHAPE_MIN_ELAPSED_S){ return unknown; }

    bool slow = target_celcius >= SLOW_FROM;
    const float* shape = slow ? SLOW_SHAPE : ROAST_SHAPE;
    float position = progress * SHAPE_STEPS;
    int   step     = position < SHAPE_STEPS - 1 ? (int)position : SHAPE_STEPS - 1;
    float share    = shape[step] + (shape[step + 1] - shape[step]) * (position - step);

    double eta = elapsed * (1.0 - share) / share;
    if(line != ETA_UNKNOWN && line <= LINE_MAX_RATIO * eta && progress > BLEND_FROM){
        double weight = (progress - BLEND_FROM) / (1.0 - BLEND_FROM);
        eta = eta * (1.0 - weight) + line * weight;
    }
    if(eta > ETA_MAX_S){ return unknown; }
    // How long a stall takes varies too much for a precise time
    bool rough = progress < (slow ? SLOW_ROUGH_UNTIL : ROAST_ROUGH_UNTIL) || stalled(target_celcius);
    return {(int32_t)(eta + 0.5), rough};
}

bool ProbeHistory::stalled(float target_celcius) const {
    if(fine_count_ < STALL_WINDOW_SAMPLES){ return false; }
    int16_t low = NO_VALUE, high = NO_VALUE, newest = NO_VALUE;
    int valid = 0;
    for(int i = fine_count_ - STALL_WINDOW_SAMPLES; i < fine_count_; i++){
        int16_t value = fine_at(i);
        if(value == NO_VALUE){ continue; }
        valid++;
        if(low == NO_VALUE || value < low){ low = value; }
        if(high == NO_VALUE || value > high){ high = value; }
        newest = value;
    }
    if(valid < STALL_MIN_VALID){ return false; }
    if(high - low > STALL_MAX_SPREAD){ return false; }
    if(newest < STALL_LOW || newest > STALL_HIGH){ return false; }
    return target_celcius - newest / 10.0f >= STALL_TARGET_ABOVE;
}

int16_t ProbeHistory::newest() const {
    return fine_count_ > 0 ? fine_at(fine_count_ - 1) : NO_VALUE;
}

int16_t ProbeHistory::sharp_drop_from() const {
    int16_t now = newest();
    if(now == NO_VALUE){ return NO_VALUE; }
    int first = fine_count_ > DROP_WINDOW_SAMPLES ? fine_count_ - DROP_WINDOW_SAMPLES : 0;
    int16_t high = NO_VALUE;
    for(int i = first; i < fine_count_; i++){
        int16_t value = fine_at(i);
        if(value != NO_VALUE && (high == NO_VALUE || value > high)){ high = value; }
    }
    return high - now >= DROP_MIN ? high : NO_VALUE;
}

void LidWatch::update(uint32_t now_s, bool range_mode, uint32_t pause_s, int16_t drop_from, int16_t newest){
    if(!range_mode || pause_s == 0){ open_ = false; return; }
    if(!open_){
        if(drop_from != NO_VALUE){ open_ = true; until_s_ = now_s + pause_s; before_ = drop_from; }
        return;
    }
    bool recovered = newest != NO_VALUE && newest >= before_ - LID_RECOVERED_WITHIN;
    if(now_s >= until_s_ || recovered){ open_ = false; }
}

bool stalled_for_probe(const ProbeHistory& history, bool connected, float target, float minimum, bool fahrenheit){
    bool target_mode = connected && target > 0 && minimum <= 0;
    if(!target_mode){ return false; }
    float target_celcius = fahrenheit ? (target - 32) / 1.8f : target;
    return history.stalled(target_celcius);
}

Estimate estimate_for_probe(const ProbeHistory& history, bool connected, float target, float minimum, bool fahrenheit){
    // Only target mode has something to count down to. The target is in the display unit.
    bool target_mode = connected && target > 0 && minimum <= 0;
    if(!target_mode){ return {ETA_UNKNOWN, false}; }

    return history.estimate(fahrenheit ? (target - 32) / 1.8f : target);
}

void eta_text(char* out, size_t size, int32_t seconds, bool rough){
    if(!rough){
        int minutes = (seconds + 59) / 60;
        snprintf(out, size, "in %d:%02d", minutes / 60, minutes % 60);
        return;
    }
    int minutes = (seconds + 150) / 300 * 5;     // to 5 minutes
    if(minutes < 5){ minutes = 5; }
    if(minutes < 60){ snprintf(out, size, "in ~%dm", minutes); return; }
    int hours = (seconds + 1800) / 3600;
    snprintf(out, size, "in ~%dh", hours);
}

}
