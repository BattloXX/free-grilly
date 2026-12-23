#pragma once
#include <stddef.h>

// German texts for the grill's screen. Plain C++ without Arduino, so test/test_display_text runs on
// the host. Built with GRILLY_LANG=en the texts stay English.
namespace display_text {

// The translation of a text Display.cpp draws, or the text itself when there is none. Umlauts, also those
// in the names of probes and timers, are written out (ae, oe, ue, ss): the screen's fonts are ASCII only.
// Written to out, cut off at size. No heap: a failed allocation in the screen task restarts the grill.
// Returns out.
const char* translate(const char* text, char* out, size_t size);

// More than fits on the 128 pixels of the screen in its smallest font
constexpr size_t TEXT_SIZE = 96;

}
