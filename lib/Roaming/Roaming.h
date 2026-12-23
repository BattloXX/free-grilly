#pragma once
#include <stdint.h>

// Decides when to look for a better access point of the home network and when to move to it. The ESP32
// stays on an access point until the connection breaks, also when one next to the grill is much stronger.
// Plain C++ without Arduino, so test/test_roaming runs on the host. lib/Network does the scan and the move.
class Roaming {
public:
    static constexpr int NO_SIGNAL = -127;              // no other access point found

    static constexpr int GOOD_RSSI      = -55;          // no need to look for anything better
    static constexpr int WEAK_RSSI      = -67;          // look often, and move for a smaller gain
    static constexpr int GAIN_WEAK_DB   = 6;
    static constexpr int GAIN_DB        = 10;           // readings vary a few dB, this keeps it from going back and forth
    static constexpr int WORSE_DB       = 6;            // this much weaker than at the last scan: look again now

    static constexpr uint32_t SETTLE_MS     = 60000;    // after connecting
    static constexpr uint32_t SCAN_MIN_MS   = 60000;    // weak signal, doubles up to SCAN_MAX_MS while nothing better shows up
    static constexpr uint32_t SCAN_MAX_MS   = 600000;

    // Call about once a second. True when a scan should start now. busy = not a good moment (an alarm, an
    // HTTPS connection, someone on the hotspot), it is asked again.
    bool scan_due(uint32_t now_ms, bool connected, int rssi, bool busy);

    // The scan is done: true when the grill should reconnect, to the strongest access point.
    // current_rssi and best_other_rssi are both from the scan.
    bool should_move(int current_rssi, int best_other_rssi);

private:
    bool     connected_  = false;
    uint32_t since_ms_   = 0;       // connected, or the last scan
    uint32_t wait_ms_    = SETTLE_MS;
    uint32_t backoff_ms_ = SCAN_MIN_MS;
    int      average_x8_ = 0;       // smoothed signal times 8
    int      scan_rssi_  = 0;       // smoothed signal at the last scan, 0 = none yet
};
