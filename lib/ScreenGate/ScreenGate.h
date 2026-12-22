#pragma once
#include <atomic>

// Lets one task at a time draw on the screen, without making the others wait. A task that comes while
// another one draws leaves a mark, and the one drawing then draws once more, so nothing asked for in
// the meantime is lost. Plain C++ without Arduino, so test/test_screen_gate runs on the host.
//
//     if(!gate.enter()) { return; }
//     do { draw(); } while(gate.leave());
class ScreenGate {
public:
    // Closed until the screen is set up
    void open() { busy_ = false; }

    // False while another task draws (or the gate isn't open yet): that task draws again
    bool enter() {
        again_ = true;
        if(busy_.exchange(true)) { return false; }
        again_ = false;
        return true;
    }

    // True when someone was turned away while drawing: draw again, the gate is still held
    bool leave() {
        busy_ = false;
        if(!again_ || busy_.exchange(true)) { return false; }   // or the next task is in already
        again_ = false;
        return true;
    }

private:
    std::atomic<bool> busy_{true};
    std::atomic<bool> again_{false};
};
