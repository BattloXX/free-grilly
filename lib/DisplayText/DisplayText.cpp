#include <string.h>
#include "DisplayText.h"

namespace display_text {

namespace {
    struct Entry { const char* english; const char* translated; };

#ifndef GRILLY_LANG_EN
    const Entry TEXTS[] = {
        // Status labels: Display.cpp draws a box with a fixed width around them, so a translation has
        // exactly as many characters (test/test_display_text checks it)
        {"READY", " GAR "},
        {"HIGH",  "MAX "},      // above the range
        {"LOW",   "MIN"},       // below the range
        {"LID",   "AUF"},       // lid open
        // Two lines at a fixed place, also the same width
        {"No probes", "  Keine  "},
        {"Detected",  "Fuehler "},

        {"Timer",               "Timer"},
        {"Rest timer",          "Ruhezeit"},
        {"TIME'S UP",           "ZEIT UM"},
        {"Press to stop",       "Druecken = Stopp"},
        {"Step",                "Schritt"},
        {"Press to close",      "Druecken = weiter"},
        {"Password reset",      "Passwort-Reset"},
        {"Enter it in the app", "In der App eingeben"},
        {"Updating",            "Update"},
        {"Downloading",         "Lade herunter"},
        {"Connecting",          "Verbinde"},
        {"Restarting",          "Neustart"},
        {"(open)",              "(offen)"},
    };

    // Texts that go on with a value or a name
    const Entry PREFIXES[] = {
        {"Valid for ",   "Gueltig: "},
        {"Auto-off in ", "Auto-Aus in "},
        {"Rest: ",       "Ruhe: "},     // the name of a rest timer
    };
#endif

    // UTF-8 umlauts to ASCII
    std::string ascii(const char* text){
        static const Entry LETTERS[] = {
            {"\xC3\xA4", "ae"}, {"\xC3\xB6", "oe"}, {"\xC3\xBC", "ue"}, {"\xC3\x9F", "ss"},
            {"\xC3\x84", "Ae"}, {"\xC3\x96", "Oe"}, {"\xC3\x9C", "Ue"},
        };
        std::string out;
        while(*text){
            const char* letter = nullptr;
            if((unsigned char)*text == 0xC3){
                for(const Entry& entry : LETTERS){
                    if(strncmp(text, entry.english, 2) == 0){ letter = entry.translated; break; }
                }
            }
            if(letter){ out += letter; text += 2; }
            else { out += *text++; }
        }
        return out;
    }
}

std::string translate(const char* text){
    if(text == nullptr){ return ""; }
#ifndef GRILLY_LANG_EN
    for(const Entry& entry : TEXTS){
        if(strcmp(text, entry.english) == 0){ return entry.translated; }
    }
    for(const Entry& entry : PREFIXES){
        size_t length = strlen(entry.english);
        if(strncmp(text, entry.english, length) == 0){ return entry.translated + ascii(text + length); }
    }
#endif
    return ascii(text);
}

}
