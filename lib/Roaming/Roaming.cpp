#include "Roaming.h"

bool Roaming::scan_due(uint32_t now_ms, bool connected, int rssi, bool busy){
    if(!connected){
        connected_ = false;
        return false;
    }
    if(!connected_){
        connected_  = true;
        since_ms_   = now_ms;
        wait_ms_    = SETTLE_MS;
        backoff_ms_ = SCAN_MIN_MS;
        average_x8_ = rssi * 8;
        scan_rssi_  = 0;
        return false;
    }
    average_x8_ += rssi - average_x8_ / 8;
    const int average = average_x8_ / 8;

    if(now_ms - since_ms_ < SETTLE_MS || average >= GOOD_RSSI || busy){ return false; }

    const bool worse = scan_rssi_ != 0 && average <= scan_rssi_ - WORSE_DB;
    if(worse){ backoff_ms_ = SCAN_MIN_MS; }
    else if(now_ms - since_ms_ < wait_ms_){ return false; }

    since_ms_  = now_ms;
    scan_rssi_ = average;
    // The next one, when this scan finds nothing better
    wait_ms_ = average < WEAK_RSSI ? backoff_ms_ : SCAN_MAX_MS;
    backoff_ms_ = backoff_ms_ * 2 > SCAN_MAX_MS ? SCAN_MAX_MS : backoff_ms_ * 2;
    return true;
}

bool Roaming::should_move(int current_rssi, int best_other_rssi){
    if(best_other_rssi <= NO_SIGNAL){ return false; }
    return best_other_rssi >= current_rssi + (current_rssi < WEAK_RSSI ? GAIN_WEAK_DB : GAIN_DB);
}
