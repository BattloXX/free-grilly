#pragma once
#include <string>

// German texts for the grill's screen. Plain C++ without Arduino, so test/test_display_text runs on
// the host. Built with GRILLY_LANG=en the texts stay English.
namespace display_text {

// The translation of a text Display.cpp draws, or the text itself when there is none. Umlauts, also those
// in the names of probes and timers, are written out (ae, oe, ue, ss): the screen's fonts are ASCII only.
std::string translate(const char* text);

}
