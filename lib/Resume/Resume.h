#pragma once
#include <stddef.h>
#include <stdint.h>

#include "History.h"
#include "NotifyEvents.h"
#include "ProbeSteps.h"
#include "Timers.h"

// What the grill saves so a cook carries on after a restart: per probe the graph history and what
// it already beeped and notified about. Plain C++ without Arduino, so test/test_resume runs on the
// host: pio test -e native. lib/ResumeStore keeps the encoded snapshot in a file.
namespace resume {

constexpr uint32_t MAGIC     = 0x31535247;      // "GRS1"
constexpr uint16_t VERSION   = 4;                 // 2: the running timers, 3: step_armed, 4: the start of the cook
constexpr uint32_t MAX_AGE_S = 12 * 3600;       // an older snapshot is another cook
constexpr uint32_t CLOCK_WAIT_S = 120;          // how long after start-up a saved cook waits for a trusted time

// No default member initializers: the snapshot is copied byte for byte
struct ProbeState {
    history::ProbeHistory history;
    notify::ProbeWatch    watch;
    uint8_t beep_flags;                          // Probe::beep_flags()
    float   target;                              // what the flags belong to
    float   minimum;
    uint8_t step_count;
    int     step_temperatures[steps::MAX_STEPS];
    uint8_t step_done;                           // StepList::done_mask()
    uint8_t step_armed;                          // StepList::armed()
};

struct Snapshot {
    uint32_t   saved_epoch;                      // seconds since 1970, 0 = the clock wasn't known
    uint32_t   history_clock_s;                  // the history clock when it was saved
    ProbeState probes[8];
    uint8_t    timer_count;
    uint8_t    epoch_unsure;                     // 1 = saved_epoch is a phone's time that may not drop a cook.
                                                 // In what was padding (0), so older files still load.
    timers::TimerState timers[timers::MAX_TIMERS];   // the running ones, TimerList::export_running()
};

constexpr size_t HEADER_SIZE = 8;      // magic (4), version (2), probe_size (2)
constexpr size_t CRC_SIZE    = 4;

// The size encode() writes: header, the snapshot and a CRC-32
size_t encoded_size();

// The file in pieces, so lib/ResumeStore needs no encoded copy in memory: the header, then the
// snapshot as it is, then checksum(). encode() writes the same bytes.
void write_header(uint8_t* out);                                   // HEADER_SIZE bytes
uint32_t checksum(const uint8_t* header, const Snapshot& snapshot);
// True when the header is ours (magic, version, layout) and crc matches header and snapshot
bool check(const uint8_t* header, const Snapshot& snapshot, uint32_t crc);

// Writes the snapshot into out. Returns the size written, 0 when it doesn't fit.
size_t encode(const Snapshot& snapshot, uint8_t* out, size_t size);

// False (and out untouched) when in is too short, of another magic, version or layout, or damaged
bool decode(const uint8_t* in, size_t size, Snapshot& out);

// CRC-32 (IEEE), as stored after the snapshot
uint32_t crc32(const uint8_t* data, size_t size);

enum Decision { RESTORE_KNOWN_GAP, RESTORE_UNKNOWN_GAP, DISCARD };

// Whether to carry on with a snapshot saved at saved_epoch, now being now_epoch (0 = unknown).
// gap_s gets how long the grill was off (0 when unknown). may_discard is false when one of the two
// times isn't trusted: a cook that looks too old then carries on with an unknown gap.
Decision decide(uint32_t saved_epoch, uint32_t now_epoch, bool may_discard, uint32_t* gap_s);

// What a time from a phone (POST /api/time) is good for. Off home WiFi the phone has to be on the
// grill's own hotspot, so it is trusted. On home WiFi the internet's time goes first, and after
// CLOCK_WAIT_S without it any phone's time helps saved timers on, but can't drop the saved cook.
enum PhoneTime { PHONE_WAIT, PHONE_UNSURE, PHONE_TRUSTED };
PhoneTime phone_time(bool on_wifi, uint32_t uptime_s);

// The saved alarm flags only count for the same target and minimum
bool flags_apply(const ProbeState& state, float target, float minimum);

// The saved done flags of the steps that are still at the same temperature (by index), 0 when the
// number of steps changed
uint8_t steps_done_for(const ProbeState& state, const steps::StepList& current);

// The graphs (bit n = probe n + 1) cleared since start-up. The probes task takes them out of a saved
// cook that is still waiting for the clock, or carrying it on would bring them back. Under SharedLock.
extern uint8_t cleared_graphs;

// Empties the graphs in mask, the rest of the cook stays
void clear_graphs(Snapshot& snapshot, uint8_t mask);

// A clock an app may set: after November 2023 and before 2038. time_t is a signed 32-bit number on
// the grill, so it can't count past 19 January 2038.
constexpr uint32_t MIN_EPOCH = 1700000000;
constexpr uint32_t MAX_EPOCH = 2145916800;       // 2038-01-01 00:00 UTC
bool plausible_epoch(uint32_t epoch);

}  // namespace resume
