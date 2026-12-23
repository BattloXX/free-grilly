#pragma once
#include <Arduino.h>
#include "DisplayText.h"

// The screen with every text translated on its way out (lib/DisplayText). Display.cpp keeps drawing the
// English texts, so it stays the same as upstream. Widths are those of the translation, which keeps
// centered and right-aligned texts in place.
template <class Screen>
class TranslatedScreen : public Screen {
public:
    using Screen::Screen;
    using Screen::print;

    u8g2_uint_t drawStr(u8g2_uint_t x, u8g2_uint_t y, const char* text){
        return Screen::drawStr(x, y, display_text::translate(text).c_str());
    }
    u8g2_uint_t getStrWidth(const char* text){
        return Screen::getStrWidth(display_text::translate(text).c_str());
    }
    size_t print(const String& text){ return Screen::print(display_text::translate(text.c_str()).c_str()); }
    size_t print(const char* text)  { return Screen::print(display_text::translate(text).c_str()); }
};
