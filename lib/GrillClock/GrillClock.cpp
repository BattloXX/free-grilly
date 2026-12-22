#include "GrillClock.h"

#include <Arduino.h>
#include <esp_sntp.h>
#include <sys/time.h>

#include "Grill.h"

namespace grill_clock {

namespace {
    constexpr uint32_t TRUSTED = 0x54525354;    // "TRST"
    constexpr uint32_t UNSURE  = 0x53525553;    // "SURS"

    // Survives a restart like the clock itself. Only UNSURE counts against the time: after an update
    // from older firmware there is noise in here, and that time was always trusted.
    RTC_NOINIT_ATTR volatile uint32_t mark;

    void on_ntp(struct timeval*){ mark = TRUSTED; }
}

void begin(){
    if(!grill::clock_known()){ mark = UNSURE; }
}

bool trusted(){
    return grill::clock_known() && mark != UNSURE;
}

void trust_ntp(){
    sntp_set_time_sync_notification_cb(on_ntp);
}

void set_from_phone(uint32_t epoch, bool trusted){
    mark = trusted ? TRUSTED : UNSURE;       // before the time, so the time is never known with an old mark
    struct timeval now = { (time_t)epoch, 0 };
    settimeofday(&now, nullptr);
}

}  // namespace grill_clock
