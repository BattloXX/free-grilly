#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

// The grill's state as flat values for MQTT (state/...) and Loxone. None of this uses the heap: it runs
// every second next to a TLS connection that leaves only a few KB free, and a failed std::vector or
// std::string allocation there restarts the grill (26.12.23).
struct Snapshot {
    int battery=0; bool charging=false, alarm=false;
    int auto_off_in=-1, off_drain_ua=-1; float off_hours=0;
    char off_reason[16]=""; bool online=true;
    struct Probe { bool connected=false; float temp=0, target=0; int eta_min=-1; bool alarm=false; float min=0; bool lid_open=false; } probes[8];
};

// 0 = disconnected or off, 1 = heating, 2 = ready, 3 = in range, 4 = too cold, 5 = too hot, 6 = lid open.
int probe_state(const Snapshot::Probe& probe);

struct FlatValue { char key[20]; char loxone[14]; char value[16]; float threshold; };

class FlatState {
public:
    static constexpr size_t FIELDS_PER_PROBE = 7;
    static constexpr size_t COUNT = 8 + 8 * FIELDS_PER_PROBE;

    explicit FlatState(uint32_t heartbeat_ms=300000): heartbeat(heartbeat_ms) {}
    void reset() { initialized=false; }

    // Value number index (0..COUNT-1). False when it has none now: the temperature of an empty socket.
    static bool value(const Snapshot& snapshot, size_t index, FlatValue& out);

    // Calls send(const FlatValue&) for every value that changed enough since it was last sent, or for all
    // of them once per heartbeat. When send returns false the rest is skipped and the next call sends all.
    template <class Send>
    void changed(const Snapshot& snapshot, uint32_t now_ms, Send send) {
        const bool full=!initialized || uint32_t(now_ms-last_full)>=heartbeat;
        if(full) last_full=now_ms;
        initialized=true;
        FlatValue v;
        for(size_t i=0;i<COUNT;i++) {
            if(!value(snapshot,i,v)) { sent[i][0]='\0'; continue; }
            if(!full && !differs(v,sent[i])) continue;
            copy(sent[i],v.value);
            if(!send(v)) { reset(); return; }
        }
    }

private:
    uint32_t heartbeat, last_full=0; bool initialized=false;
    char sent[COUNT][16]={};    // the value last sent, "" = none

    static bool differs(const FlatValue& v, const char* before);
    static void copy(char (&to)[16], const char (&from)[16]);
};

// All values as "key=value", for GET /api/loxone
std::string to_loxone_text(const Snapshot& snapshot, char separator='\n');
