#include <string.h>
#include <unity.h>
#include "DisplayText.h"

using display_text::translate;

void setUp(void) {}
void tearDown(void) {}

static void check(const char* english, const char* expected){
    TEST_ASSERT_EQUAL_STRING(expected, translate(english).c_str());
}

void test_texts(void){
    check("TIME'S UP", "ZEIT UM");
    check("(open)", "(offen)");
}

void test_texts_that_go_on(void){
    check("Valid for 4:59", "Gueltig: 4:59");
    check("Auto-off in 60s", "Auto-Aus in 60s");
    check("Rest: H\xC3\xA4hnchen", "Ruhe: Haehnchen");
}

void test_unknown_text_stays(void){
    check("Brisket", "Brisket");
    check("in 1:20", "in 1:20");
    check("", "");
    TEST_ASSERT_EQUAL_STRING("", translate(nullptr).c_str());
}

void test_umlauts(void){
    check("F\xC3\xBC\xC3\x9F" "e \xC3\x96l", "Fuesse Oel");
    check("caf\xC3\xA9", "caf\xC3\xA9");
    check("cut \xC3", "cut \xC3");     // fit() can cut a letter in half
}

// Display.cpp draws boxes with a fixed width around these
void test_labels_keep_their_width(void){
    for(const char* label : {"READY", "HIGH", "LOW", "LID", "No probes", "Detected"}){
        TEST_ASSERT_EQUAL_MESSAGE(strlen(label), translate(label).size(), label);
        TEST_ASSERT_FALSE_MESSAGE(translate(label) == label, label);
    }
}

int main(int, char**){
    UNITY_BEGIN();
    RUN_TEST(test_texts);
    RUN_TEST(test_texts_that_go_on);
    RUN_TEST(test_unknown_text_stays);
    RUN_TEST(test_umlauts);
    RUN_TEST(test_labels_keep_their_width);
    return UNITY_END();
}
