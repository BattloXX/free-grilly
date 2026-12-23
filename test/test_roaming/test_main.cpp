#include <unity.h>
#include "Roaming.h"

void setUp(void) {}
void tearDown(void) {}

// Seconds until the next scan with this signal, 0 when none comes within the limit
static uint32_t next_scan(Roaming& r, uint32_t& now_s, int rssi, uint32_t limit_s = 2000, bool busy = false){
    for(uint32_t i = 1; i <= limit_s; i++){
        now_s++;
        if(r.scan_due(now_s * 1000, true, rssi, busy)){ return i; }
    }
    return 0;
}

void test_good_signal_never_scans(void){
    Roaming r; uint32_t now = 0;
    TEST_ASSERT_EQUAL(0, next_scan(r, now, -50));
}

void test_weak_signal_scans_after_a_minute_then_less_often(void){
    Roaming r; uint32_t now = 0;
    TEST_ASSERT_EQUAL(61, next_scan(r, now, -80));
    TEST_ASSERT_EQUAL(60, next_scan(r, now, -80));
    TEST_ASSERT_EQUAL(120, next_scan(r, now, -80));
    TEST_ASSERT_EQUAL(240, next_scan(r, now, -80));
    TEST_ASSERT_EQUAL(480, next_scan(r, now, -80));
    TEST_ASSERT_EQUAL(600, next_scan(r, now, -80));
    TEST_ASSERT_EQUAL(600, next_scan(r, now, -80));
}

void test_medium_signal_scans_every_ten_minutes(void){
    Roaming r; uint32_t now = 0;
    TEST_ASSERT_EQUAL(61, next_scan(r, now, -62));
    TEST_ASSERT_EQUAL(600, next_scan(r, now, -62));
}

void test_signal_that_drops_scans_soon(void){
    Roaming r; uint32_t now = 0;
    next_scan(r, now, -62);
    now += 70;      // the grill was carried away from its access point
    uint32_t wait = next_scan(r, now, -80);
    TEST_ASSERT_GREATER_THAN(0, wait);
    TEST_ASSERT_LESS_OR_EQUAL(10, wait);
}

void test_busy_waits(void){
    Roaming r; uint32_t now = 0;
    TEST_ASSERT_EQUAL(0, next_scan(r, now, -80, 200, true));
    TEST_ASSERT_EQUAL(1, next_scan(r, now, -80));
}

void test_reconnecting_starts_over(void){
    Roaming r; uint32_t now = 0;
    next_scan(r, now, -80); next_scan(r, now, -80);
    now++; TEST_ASSERT_FALSE(r.scan_due(now * 1000, false, 0, false));
    TEST_ASSERT_EQUAL(61, next_scan(r, now, -80));
}

void test_clock_wraps(void){
    Roaming r; uint32_t start = UINT32_MAX - 30000;
    r.scan_due(start, true, -80, false);
    TEST_ASSERT_FALSE(r.scan_due(start + 50000, true, -80, false));
    TEST_ASSERT_TRUE(r.scan_due(start + 60000, true, -80, false));
}

void test_moves_only_for_a_clear_gain(void){
    Roaming r;
    TEST_ASSERT_FALSE(r.should_move(-60, -51));
    TEST_ASSERT_TRUE(r.should_move(-60, -50));
    TEST_ASSERT_FALSE(r.should_move(-75, -70));
    TEST_ASSERT_TRUE(r.should_move(-75, -69));
    TEST_ASSERT_FALSE(r.should_move(-90, Roaming::NO_SIGNAL));
}

int main(int, char**){
    UNITY_BEGIN();
    RUN_TEST(test_good_signal_never_scans);
    RUN_TEST(test_weak_signal_scans_after_a_minute_then_less_often);
    RUN_TEST(test_medium_signal_scans_every_ten_minutes);
    RUN_TEST(test_signal_that_drops_scans_soon);
    RUN_TEST(test_busy_waits);
    RUN_TEST(test_reconnecting_starts_over);
    RUN_TEST(test_clock_wraps);
    RUN_TEST(test_moves_only_for_a_clear_gain);
    return UNITY_END();
}
