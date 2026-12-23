#include <string>
#include <string.h>
#include <unity.h>
#include "DisplayText.h"

static std::string translate(const char* text, size_t size = display_text::TEXT_SIZE){
    char out[display_text::TEXT_SIZE];
    return display_text::translate(text, out, size);
}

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

void test_cut_off(void){
    TEST_ASSERT_EQUAL_STRING("Brisk", translate("Brisket", 6).c_str());
    TEST_ASSERT_EQUAL_STRING("abc", translate("abc\xC3\xBC", 5).c_str());     // no half umlaut
    TEST_ASSERT_EQUAL(display_text::TEXT_SIZE - 1, translate(std::string(300, 'x').c_str()).size());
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
    RUN_TEST(test_cut_off);
    RUN_TEST(test_labels_keep_their_width);
    return UNITY_END();
}
