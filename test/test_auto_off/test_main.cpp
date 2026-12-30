#include <unity.h>
#include "AutoOff.h"
void setUp() {}
void tearDown() {}
void test_idle_and_button() {
    AutoOff a; AutoOffInputs in{};
    TEST_ASSERT_EQUAL(-1, a.seconds_left(0));
    TEST_ASSERT_TRUE(a.update(0, 1, in) == AutoOffAction::None);
    TEST_ASSERT_EQUAL(120, a.seconds_left(0));
    TEST_ASSERT_TRUE(a.update(60000, 1, in) == AutoOffAction::Warn);
    TEST_ASSERT_EQUAL(60, a.seconds_left(60000));
    TEST_ASSERT_TRUE(a.update(61000, 1, in) == AutoOffAction::None);
    in.button_activity = true;
    TEST_ASSERT_TRUE(a.update(90000, 1, in) == AutoOffAction::None);
    TEST_ASSERT_EQUAL(120, a.seconds_left(90000));
    in.button_activity = false;
    TEST_ASSERT_TRUE(a.update(150000, 1, in) == AutoOffAction::Warn);
    TEST_ASSERT_TRUE(a.update(209999, 1, in) == AutoOffAction::None);
    TEST_ASSERT_TRUE(a.update(210000, 1, in) == AutoOffAction::Off);
}
void test_activity() {
    for (int kind=0; kind<4; ++kind) {
        AutoOff a; AutoOffInputs in{};
        in.probe_connected = kind == 0; in.timer_running = kind == 1;
        in.alarm = kind == 2; in.charging = kind == 3;
        for (uint32_t t=0; t<300000; t+=1000) {
            TEST_ASSERT_TRUE(a.update(t, 1, in) == AutoOffAction::None);
        }
        // The full time starts once the last reason to stay on is gone
        in = AutoOffInputs{};
        TEST_ASSERT_TRUE(a.update(300000, 1, in) == AutoOffAction::None);
        TEST_ASSERT_TRUE(a.update(358999, 1, in) == AutoOffAction::None);
        TEST_ASSERT_TRUE(a.update(359000, 1, in) == AutoOffAction::Warn);
        TEST_ASSERT_TRUE(a.update(419000, 1, in) == AutoOffAction::Off);
    }
}
void test_probe_cancels_warning() {
    AutoOff a; AutoOffInputs in{};
    a.update(0,1,in);
    TEST_ASSERT_TRUE(a.update(60000,1,in)==AutoOffAction::Warn);
    in.probe_connected=true;
    TEST_ASSERT_TRUE(a.update(61000,1,in)==AutoOffAction::None);
    TEST_ASSERT_EQUAL(120,a.seconds_left(61000));
}
void test_disabled_and_wrap() {
    AutoOff a; AutoOffInputs in{};
    for (uint32_t t=0;t<1000000;t+=1000) {
        TEST_ASSERT_TRUE(a.update(t,0,in)==AutoOffAction::None);
        TEST_ASSERT_EQUAL(-1,a.seconds_left(t));
    }
    uint32_t start=0xffff8000u;
    a=AutoOff(); a.update(start,1,in);
    TEST_ASSERT_TRUE(a.update(start+60000u,1,in)==AutoOffAction::Warn);
    TEST_ASSERT_EQUAL(1,a.seconds_left(start+119000u));
    TEST_ASSERT_TRUE(a.update(start+120000u,1,in)==AutoOffAction::Off);
}
int main() {
    UNITY_BEGIN(); RUN_TEST(test_idle_and_button); RUN_TEST(test_activity);
    RUN_TEST(test_probe_cancels_warning); RUN_TEST(test_disabled_and_wrap); return UNITY_END();
}
