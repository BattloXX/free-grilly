#pragma once
#include <stdint.h>

// Where the grill's time came from. Only a trusted time may drop a saved cook as too old (issue #161):
// the internet's, or a phone's while the grill isn't on home WiFi (resume::phone_time()).
namespace grill_clock {
    // Setup, before the tasks start. The clock runs on through a restart (not a power loss), and so
    // does what is known about it.
    void begin();

    // True once the time came from a source that may drop a saved cook
    bool trusted();

    // Call before configTime(): the time from the internet is trusted, and replaces a phone's
    void trust_ntp();

    // Sets the clock to a phone's time
    void set_from_phone(uint32_t epoch, bool trusted);
}
