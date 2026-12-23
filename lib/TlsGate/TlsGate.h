#pragma once
#include <stdint.h>

// One HTTPS connection at a time. Each wants about 32 KB of heap (lib/TlsBudget), and a notification
// and an update check opening theirs together could ask for 64 KB (issue #113).
namespace tls {

// Creates the lock. Call once in setup(), before any task can connect.
void setup();

// True while an HTTPS connection has its turn. Work that needs several KB can wait for it to finish.
bool busy();

// Held for the life of one HTTPS connection: waits up to wait_ms for another connection to finish,
// then up to HEAP_WAIT_MS for enough memory, and logs the heap it got. Declare it before the
// WiFiClientSecure, so the connection is closed before the turn is given back.
class Turn {
public:
    static constexpr uint32_t HEAP_WAIT_MS = 30000;

    Turn(const char* who, uint32_t wait_ms);
    ~Turn();
    Turn(const Turn&) = delete;
    Turn& operator=(const Turn&) = delete;

private:
    bool held_ = false;
};

}  // namespace tls
