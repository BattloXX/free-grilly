#pragma once
#include <cstdint>
#include <string>
#include <vector>
struct Snapshot {
    int battery=0; bool charging=false, alarm=false;
    int auto_off_in=-1, off_drain_ua=-1; float off_hours=0;
    std::string off_reason; bool online=true;
    struct Probe { bool connected=false; float temp=0, target=0; int eta_min=-1; bool alarm=false; } probes[8];
};
struct FlatValue { std::string key, loxone, value; float threshold; };
class FlatState {
    uint32_t heartbeat, last_full=0; bool initialized=false;
    std::vector<FlatValue> previous;
public:
    explicit FlatState(uint32_t heartbeat_ms=300000): heartbeat(heartbeat_ms) {}
    void reset() { initialized=false; previous.clear(); }
    static std::vector<FlatValue> values(const Snapshot& snapshot);
    std::vector<FlatValue> changed(const Snapshot& snapshot, uint32_t now_ms);
};
std::string to_loxone_text(const Snapshot& snapshot, char separator='\n');
