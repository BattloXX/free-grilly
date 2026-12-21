#include <string.h>
#include <unity.h>

#include "Timers.h"

using namespace timers;

void setUp(){}
void tearDown(){}

void test_start_and_count_down(){
    TimerList list;
    int slot = list.start("Flip the ribs", 20 * 60000UL, 0, 1000);
    TEST_ASSERT_EQUAL_INT(0, slot);
    TEST_ASSERT_EQUAL_UINT8(1, list.at(slot).id);
    TEST_ASSERT_EQUAL_STRING("Flip the ribs", list.at(slot).name);
    TEST_ASSERT_EQUAL_UINT32(20 * 60000UL, list.remaining_ms(slot, 1000));
    TEST_ASSERT_EQUAL_UINT32(60000UL, list.remaining_ms(slot, 1000 + 19 * 60000UL));
    TEST_ASSERT_EQUAL_UINT8(0, list.update(1000 + 19 * 60000UL));
    TEST_ASSERT_EQUAL_UINT8(1, list.update(1000 + 20 * 60000UL));
    TEST_ASSERT_TRUE(list.at(slot).done);
    TEST_ASSERT_EQUAL_UINT8(0, list.update(1000 + 21 * 60000UL));   // only once
    TEST_ASSERT_EQUAL_UINT8(1, list.done_mask());
}

void test_at_most_six(){
    TimerList list;
    for(int i = 0; i < 6; i++){ TEST_ASSERT_EQUAL_INT(i, list.start("t", 60000, 0, 0)); }
    TEST_ASSERT_EQUAL_INT(-1, list.start("t", 60000, 0, 0));
    TEST_ASSERT_EQUAL(6, list.count());
    TEST_ASSERT_TRUE(list.cancel(list.at(2).id));
    TEST_ASSERT_EQUAL_INT(2, list.start("t", 60000, 0, 0));
}

void test_ids_are_unique_and_cancel(){
    TimerList list;
    list.start("a", 60000, 0, 0);
    list.start("b", 60000, 0, 0);
    TEST_ASSERT_NOT_EQUAL(list.at(0).id, list.at(1).id);
    TEST_ASSERT_FALSE(list.cancel(0));
    TEST_ASSERT_FALSE(list.cancel(99));
    uint8_t id = list.at(0).id;
    TEST_ASSERT_TRUE(list.cancel(id));
    TEST_ASSERT_EQUAL(1, list.count());
    TEST_ASSERT_FALSE(list.cancel(id));
}

void test_millis_wrap(){
    TimerList list;
    uint32_t start = 0xFFFFFFFFUL - 30000;   // 30 s before millis() wraps
    int slot = list.start("wrap", 60000, 0, start);
    TEST_ASSERT_EQUAL_UINT32(30000, list.remaining_ms(slot, start + 30000));   // wrapped to ~0
    TEST_ASSERT_EQUAL_UINT8(0, list.update(start + 59999));
    TEST_ASSERT_EQUAL_UINT8(1, list.update(start + 60000));
}

void test_first_running(){
    TimerList list;
    TEST_ASSERT_EQUAL_INT(-1, list.first_running(0));
    list.start("long", 600000, 0, 0);
    list.start("short", 120000, 0, 0);
    list.start("middle", 300000, 0, 0);
    TEST_ASSERT_EQUAL_INT(1, list.first_running(0));
    list.update(120000);   // "short" is done and no longer running
    TEST_ASSERT_EQUAL_INT(2, list.first_running(120000));
}

void test_done_timers_clear_and_time_out(){
    TimerList list;
    list.start("a", 60000, 0, 0);
    list.start("b", 120000, 0, 0);
    list.update(60000);
    list.clear_done();
    TEST_ASSERT_EQUAL(1, list.count());
    list.update(120000);
    TEST_ASSERT_EQUAL_UINT8(2, list.done_mask());
    list.update(120000 + DONE_TIMEOUT_MS - 1);
    TEST_ASSERT_EQUAL(1, list.count());
    list.update(120000 + DONE_TIMEOUT_MS);
    TEST_ASSERT_EQUAL(0, list.count());
}

void test_rest_for_a_probe(){
    TimerList list;
    TEST_ASSERT_FALSE(list.has_rest_for(3));
    list.start("Rest: Brisket", 3600000, 3, 0);
    TEST_ASSERT_TRUE(list.has_rest_for(3));
    TEST_ASSERT_FALSE(list.has_rest_for(2));
    TEST_ASSERT_FALSE(list.has_rest_for(0));
    list.update(3600000);
    TEST_ASSERT_FALSE(list.has_rest_for(3));   // done, a new one may start
}

void test_names(){
    char out[NAME_LENGTH + 1];
    copy_name(out, "");
    TEST_ASSERT_EQUAL_STRING("Timer", out);
    copy_name(out, nullptr);
    TEST_ASSERT_EQUAL_STRING("Timer", out);
    copy_name(out, "Rest: abcdefghijklmnopqrstuvwxyz");
    TEST_ASSERT_EQUAL_STRING("Rest: abcdefghijklmnopqr", out);
    // 23 bytes, then a two-byte character that would straddle the limit
    copy_name(out, "Rest: abcdefghijklmnopq\xc3\xa9");
    TEST_ASSERT_EQUAL_INT(23, (int)strlen(out));
}

void test_export_and_restore_keeps_remaining(){
    TimerList list;
    list.start("Flip the ribs", 20 * 60000UL, 0, 1000);
    list.start("Rest: Brisket", 60 * 60000UL, 3, 1000);
    list.start("Done", 60000UL, 0, 1000);
    list.update(1000 + 5 * 60000UL);                       // "Done" ran out: not exported
    TimerState saved[MAX_TIMERS];
    TEST_ASSERT_EQUAL(2, list.export_running(saved, 1000 + 5 * 60000UL));
    TEST_ASSERT_EQUAL_STRING("Flip the ribs", saved[0].name);
    TEST_ASSERT_EQUAL_UINT32(15 * 60000UL, saved[0].remaining_ms);
    TEST_ASSERT_EQUAL_UINT8(3, saved[1].probe);

    TimerList after;                                       // a restart: millis() starts again
    int slot = after.restore(saved[0], 50000, 3 * 60000UL);
    TEST_ASSERT_EQUAL_INT(0, slot);
    TEST_ASSERT_EQUAL_UINT32(12 * 60000UL, after.remaining_ms(slot, 50000));
    TEST_ASSERT_EQUAL_UINT32(20 * 60000UL, after.at(slot).length_ms);
    TEST_ASSERT_EQUAL_STRING("Flip the ribs", after.at(slot).name);
    after.restore(saved[1], 50000, 3 * 60000UL);
    TEST_ASSERT_TRUE(after.has_rest_for(3));               // reaching the target again starts no second one
}

void test_ran_out_while_off_fires_once(){
    TimerState saved;
    memset(&saved, 0, sizeof(saved));
    strcpy(saved.name, "Flip");
    saved.length_ms    = 10 * 60000UL;
    saved.remaining_ms = 2 * 60000UL;
    TimerList list;
    int slot = list.restore(saved, 30000, 5 * 60000UL);
    TEST_ASSERT_EQUAL_UINT32(0, list.remaining_ms(slot, 30000));
    TEST_ASSERT_EQUAL_UINT8(1 << slot, list.update(30000));
    TEST_ASSERT_EQUAL_UINT8(0, list.update(31000));
}

// The probe reached its target again right after the restart and started a fresh rest timer before
// the saved one came back: the saved one, with its real time left, replaces it
void test_restored_rest_timer_replaces_a_fresh_one(){
    TimerState saved;
    memset(&saved, 0, sizeof(saved));
    strcpy(saved.name, "Rest: Brisket");
    saved.length_ms    = 60 * 60000UL;
    saved.remaining_ms = 40 * 60000UL;
    saved.probe        = 3;
    TimerList list;
    list.start("Rest: Brisket", 60 * 60000UL, 3, 1000);
    list.start("Flip", 10 * 60000UL, 0, 1000);
    int slot = list.restore(saved, 2000, 60000UL);
    TEST_ASSERT_TRUE(slot >= 0);
    TEST_ASSERT_EQUAL(2, list.count());
    TEST_ASSERT_EQUAL_UINT32(39 * 60000UL, list.remaining_ms(slot, 2000));
    TEST_ASSERT_TRUE(list.has_rest_for(3));
}

// A damaged state never gives more time than the timer's own length
void test_restore_caps_time_left_at_the_length(){
    TimerState saved;
    memset(&saved, 0, sizeof(saved));
    strcpy(saved.name, "Flip");
    saved.length_ms    = 10 * 60000UL;
    saved.remaining_ms = 15 * 60000UL;
    TimerList list;
    int slot = list.restore(saved, 30000, 2 * 60000UL);
    TEST_ASSERT_EQUAL_INT(0, slot);
    TEST_ASSERT_EQUAL_UINT32(10 * 60000UL, list.at(slot).length_ms);
    TEST_ASSERT_EQUAL_UINT32(8 * 60000UL, list.remaining_ms(slot, 30000));
}

void test_restore_ends_a_name_without_nul(){
    TimerState saved;
    memset(&saved, 0, sizeof(saved));
    memset(saved.name, 'x', sizeof(saved.name));
    saved.length_ms    = 10 * 60000UL;
    saved.remaining_ms = 10 * 60000UL;
    TimerList list;
    int slot = list.restore(saved, 0, 0);
    TEST_ASSERT_EQUAL_INT(0, slot);
    TEST_ASSERT_EQUAL_STRING("xxxxxxxxxxxxxxxxxxxxxxxx", list.at(slot).name);   // NAME_LENGTH bytes
}

void test_restore_into_a_full_list(){
    TimerState saved;
    memset(&saved, 0, sizeof(saved));
    strcpy(saved.name, "Flip");
    saved.length_ms    = 10 * 60000UL;
    saved.remaining_ms = 5 * 60000UL;
    TimerList list;
    for(int i = 0; i < 5; i++){ list.start("t", 20 * 60000UL, 0, 0); }
    list.start("Rest: Brisket", 60 * 60000UL, 3, 0);
    TEST_ASSERT_EQUAL_INT(-1, list.restore(saved, 0, 0));
    TEST_ASSERT_EQUAL(MAX_TIMERS, list.count());
    for(int i = 0; i < 5; i++){ TEST_ASSERT_EQUAL_STRING("t", list.at(i).name); }
    // A rest timer still fits: it takes the slot of the running one of its probe
    saved.probe = 3;
    TEST_ASSERT_EQUAL_INT(5, list.restore(saved, 0, 0));
    TEST_ASSERT_EQUAL_UINT32(5 * 60000UL, list.remaining_ms(5, 0));
}

void test_check_start(){
    TEST_ASSERT_NULL(check_start("Flip", 20));
    TEST_ASSERT_NULL(check_start("", 1));
    TEST_ASSERT_NULL(check_start(nullptr, 1440));
    TEST_ASSERT_NOT_NULL(check_start("Flip", 0));
    TEST_ASSERT_NOT_NULL(check_start("Flip", 1441));
    TEST_ASSERT_NOT_NULL(check_start("abcdefghijklmnopqrstuvwxy", 5));
}

int main(int argc, char** argv){
    UNITY_BEGIN();
    RUN_TEST(test_start_and_count_down);
    RUN_TEST(test_at_most_six);
    RUN_TEST(test_ids_are_unique_and_cancel);
    RUN_TEST(test_millis_wrap);
    RUN_TEST(test_first_running);
    RUN_TEST(test_done_timers_clear_and_time_out);
    RUN_TEST(test_rest_for_a_probe);
    RUN_TEST(test_names);
    RUN_TEST(test_check_start);
    RUN_TEST(test_export_and_restore_keeps_remaining);
    RUN_TEST(test_ran_out_while_off_fires_once);
    RUN_TEST(test_restored_rest_timer_replaces_a_fresh_one);
    RUN_TEST(test_restore_caps_time_left_at_the_length);
    RUN_TEST(test_restore_ends_a_name_without_nul);
    RUN_TEST(test_restore_into_a_full_list);
    return UNITY_END();
}
