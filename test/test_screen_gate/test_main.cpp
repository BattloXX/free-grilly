#include <unity.h>

#include "ScreenGate.h"

void setUp(){}
void tearDown(){}

void test_closed_until_opened(){
    ScreenGate gate;
    TEST_ASSERT_FALSE(gate.enter());
    gate.open();
    TEST_ASSERT_TRUE(gate.enter());
}

void test_one_at_a_time(){
    ScreenGate gate;
    gate.open();
    TEST_ASSERT_TRUE(gate.enter());
    TEST_ASSERT_FALSE(gate.enter());
}

void test_nobody_waiting_leaves_at_once(){
    ScreenGate gate;
    gate.open();
    TEST_ASSERT_TRUE(gate.enter());
    TEST_ASSERT_FALSE(gate.leave());
    TEST_ASSERT_TRUE(gate.enter());     // free again
}

// A button press during an update: the running update draws once more, however many came
void test_turned_away_means_draw_again_once(){
    ScreenGate gate;
    gate.open();
    TEST_ASSERT_TRUE(gate.enter());
    TEST_ASSERT_FALSE(gate.enter());
    TEST_ASSERT_FALSE(gate.enter());
    TEST_ASSERT_TRUE(gate.leave());
    TEST_ASSERT_FALSE(gate.enter());    // still held for the second drawing
    TEST_ASSERT_TRUE(gate.leave());
    TEST_ASSERT_FALSE(gate.leave());
    TEST_ASSERT_TRUE(gate.enter());
}

int main(int argc, char** argv){
    UNITY_BEGIN();
    RUN_TEST(test_closed_until_opened);
    RUN_TEST(test_one_at_a_time);
    RUN_TEST(test_nobody_waiting_leaves_at_once);
    RUN_TEST(test_turned_away_means_draw_again_once);
    return UNITY_END();
}
