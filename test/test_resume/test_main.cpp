#include <string.h>

#include <unity.h>

#include "Resume.h"

using namespace resume;

void setUp(){}
void tearDown(){}

static Snapshot snapshot;      // big: not on the stack
static Snapshot decoded;
static uint8_t  buffer[16384];

static void fill(Snapshot& s){
    memset(&s, 0, sizeof(s));
    s.saved_epoch     = 1795400000;
    s.history_clock_s = 7200;
    for(int p = 0; p < 2; p++){
        ProbeState& state = s.probes[p];
        state.history = history::ProbeHistory();     // memset left it with a 0 s interval
        state.watch   = notify::ProbeWatch();
        for(uint32_t i = 0; i < 50; i++){ state.history.add(i * 10, true, 60.0f + i * 0.1f + p); }
        state.beep_flags = 0b101;
        state.target     = 95;
        state.minimum    = 0;
        state.step_count = 2;
        state.step_temperatures[0] = 74;
        state.step_temperatures[1] = 82;
        state.step_done  = 0b01;
        state.step_armed = 1;
    }
    s.timer_count = 2;
    strcpy(s.timers[0].name, "Flip the ribs");
    s.timers[0].length_ms    = 20 * 60000UL;
    s.timers[0].remaining_ms = 15 * 60000UL;
    strcpy(s.timers[1].name, "Rest: Brisket");
    s.timers[1].length_ms    = 60 * 60000UL;
    s.timers[1].remaining_ms = 60 * 60000UL;
    s.timers[1].probe        = 1;
}

void test_round_trip(){
    fill(snapshot);
    size_t size = encode(snapshot, buffer, sizeof(buffer));
    TEST_ASSERT_EQUAL(encoded_size(), size);
    memset(&decoded, 0xAA, sizeof(decoded));
    TEST_ASSERT_TRUE(decode(buffer, size, decoded));
    TEST_ASSERT_EQUAL_MEMORY(&snapshot, &decoded, sizeof(Snapshot));
    TEST_ASSERT_EQUAL(0, encode(snapshot, buffer, encoded_size() - 1));   // doesn't fit
}

// The file is written in three pieces (header, the snapshot as it is, the CRC) without an encoded
// copy in memory; the bytes are the same as encode() gives, so older saves stay readable
void test_pieces_match_encode(){
    fill(snapshot);
    size_t size = encode(snapshot, buffer, sizeof(buffer));
    uint8_t header[HEADER_SIZE];
    write_header(header);
    TEST_ASSERT_EQUAL_MEMORY(buffer, header, HEADER_SIZE);
    uint32_t crc = checksum(header, snapshot);
    TEST_ASSERT_EQUAL_MEMORY(buffer + size - CRC_SIZE, &crc, CRC_SIZE);
}

// Reading straight into the snapshot: check() accepts what encode() wrote and refuses a damaged
// snapshot, another version or a wrong CRC
void test_check_pieces(){
    fill(snapshot);
    uint8_t header[HEADER_SIZE];
    write_header(header);
    uint32_t crc = checksum(header, snapshot);
    TEST_ASSERT_TRUE(check(header, snapshot, crc));
    TEST_ASSERT_FALSE(check(header, snapshot, crc ^ 1));
    snapshot.history_clock_s++;
    TEST_ASSERT_FALSE(check(header, snapshot, crc));
    snapshot.history_clock_s--;
    uint16_t version = VERSION - 1;
    memcpy(header + 4, &version, 2);
    TEST_ASSERT_FALSE(check(header, snapshot, checksum(header, snapshot)));
}

// The start of the cook is saved too, or the estimate would be gone after a restart
void test_round_trip_keeps_the_estimate(){
    fill(snapshot);
    history::ProbeHistory& saved = snapshot.probes[0].history;
    saved.clear();
    for(int i = 0; i <= 360; i++){ saved.add(1000 + i * 10, true, i == 0 ? 5.0f : 7.0f + i * 0.1f); }
    int32_t before = saved.estimate(70.0f).seconds;
    TEST_ASSERT_NOT_EQUAL(history::ETA_UNKNOWN, before);
    size_t size = encode(snapshot, buffer, sizeof(buffer));
    TEST_ASSERT_TRUE(decode(buffer, size, decoded));
    TEST_ASSERT_EQUAL_INT32(before, decoded.probes[0].history.estimate(70.0f).seconds);
}

void test_round_trip_with_timers(){
    fill(snapshot);
    size_t size = encode(snapshot, buffer, sizeof(buffer));
    TEST_ASSERT_TRUE(decode(buffer, size, decoded));
    TEST_ASSERT_EQUAL_UINT8(2, decoded.timer_count);
    TEST_ASSERT_EQUAL_STRING("Rest: Brisket", decoded.timers[1].name);
    TEST_ASSERT_EQUAL_UINT32(15 * 60000UL, decoded.timers[0].remaining_ms);
    TEST_ASSERT_EQUAL_UINT8(1, decoded.timers[1].probe);
}

static void reseal(size_t size);

// A grill updated from the first version finds a snapshot without timers: it is ignored
void test_older_version_is_ignored(){
    TEST_ASSERT_EQUAL(4, VERSION);
    fill(snapshot);
    size_t size = encode(snapshot, buffer, sizeof(buffer));
    uint16_t version = VERSION - 1;
    memcpy(buffer + 4, &version, 2);
    reseal(size);
    TEST_ASSERT_FALSE(decode(buffer, size, decoded));
}

void test_decode_rejects_truncated_and_bad_crc(){
    fill(snapshot);
    size_t size = encode(snapshot, buffer, sizeof(buffer));
    for(size_t length = 0; length < size; length += 97){
        TEST_ASSERT_FALSE(decode(buffer, length, decoded));
    }
    TEST_ASSERT_FALSE(decode(buffer, size - 1, decoded));
    buffer[size / 2] ^= 0x10;
    TEST_ASSERT_FALSE(decode(buffer, size, decoded));
    TEST_ASSERT_FALSE(decode(nullptr, size, decoded));
}

// Recomputes the CRC so only the header field under test is wrong
static void reseal(size_t size){
    uint32_t crc = crc32(buffer, size - 4);
    memcpy(buffer + size - 4, &crc, 4);
}

void test_decode_rejects_other_version(){
    fill(snapshot);
    size_t size = encode(snapshot, buffer, sizeof(buffer));
    uint16_t version = VERSION + 1;
    memcpy(buffer + 4, &version, 2);
    reseal(size);
    TEST_ASSERT_FALSE(decode(buffer, size, decoded));

    size = encode(snapshot, buffer, sizeof(buffer));
    uint16_t probe_size = sizeof(ProbeState) + 4;
    memcpy(buffer + 6, &probe_size, 2);
    reseal(size);
    TEST_ASSERT_FALSE(decode(buffer, size, decoded));

    size = encode(snapshot, buffer, sizeof(buffer));
    buffer[0] ^= 0xFF;
    reseal(size);
    TEST_ASSERT_FALSE(decode(buffer, size, decoded));
}

void test_decide(){
    uint32_t gap = 12345;
    TEST_ASSERT_EQUAL(RESTORE_UNKNOWN_GAP, decide(0, 1795400000, true, &gap));
    TEST_ASSERT_EQUAL(RESTORE_UNKNOWN_GAP, decide(1795400000, 0, true, &gap));
    TEST_ASSERT_EQUAL(RESTORE_UNKNOWN_GAP, decide(1000, 999, true, &gap));     // the clock went back
    TEST_ASSERT_EQUAL(0, gap);
    TEST_ASSERT_EQUAL(RESTORE_KNOWN_GAP, decide(1000, 1600, true, &gap));
    TEST_ASSERT_EQUAL(600, gap);
    TEST_ASSERT_EQUAL(RESTORE_KNOWN_GAP, decide(1000, 1000 + MAX_AGE_S, true, &gap));
    TEST_ASSERT_EQUAL(MAX_AGE_S, gap);
    TEST_ASSERT_EQUAL(DISCARD, decide(1000, 1000 + MAX_AGE_S + 1, true, &gap));
}

// A wrong time from a phone on the network must not throw the cook away
void test_decide_keeps_an_old_cook_without_a_trusted_time(){
    uint32_t gap = 12345;
    TEST_ASSERT_EQUAL(RESTORE_UNKNOWN_GAP, decide(1000, 1000 + MAX_AGE_S + 1, false, &gap));
    TEST_ASSERT_EQUAL(0, gap);
    TEST_ASSERT_EQUAL(RESTORE_KNOWN_GAP, decide(1000, 1600, false, &gap));      // the timers can go on
    TEST_ASSERT_EQUAL(600, gap);
}

void test_phone_time(){
    TEST_ASSERT_EQUAL(PHONE_TRUSTED, phone_time(false, 0));     // only reachable through the grill's hotspot
    TEST_ASSERT_EQUAL(PHONE_TRUSTED, phone_time(false, 5000));
    TEST_ASSERT_EQUAL(PHONE_WAIT, phone_time(true, 0));         // the internet goes first
    TEST_ASSERT_EQUAL(PHONE_WAIT, phone_time(true, CLOCK_WAIT_S - 1));
    TEST_ASSERT_EQUAL(PHONE_UNSURE, phone_time(true, CLOCK_WAIT_S));
}

// epoch_unsure took a padding byte: the layout, and so a cook saved by 26.12.21, stays the same
void test_epoch_unsure_fits_in_the_padding(){
    TEST_ASSERT_EQUAL(offsetof(Snapshot, timer_count) + 1, offsetof(Snapshot, epoch_unsure));
    TEST_ASSERT_EQUAL(offsetof(Snapshot, timer_count) + 4, offsetof(Snapshot, timers));
}

void test_flags_apply_only_to_same_target(){
    ProbeState state;
    memset(&state, 0, sizeof(state));
    state.target = 95;
    state.minimum = 0;
    TEST_ASSERT_TRUE(flags_apply(state, 95, 0));
    TEST_ASSERT_FALSE(flags_apply(state, 96, 0));
    TEST_ASSERT_FALSE(flags_apply(state, 95, 80));
}

static steps::StepList list_of(const int* temperatures, size_t count){
    steps::Step list[steps::MAX_STEPS];
    for(size_t i = 0; i < count; i++){
        memset(&list[i], 0, sizeof(list[i]));
        strcpy(list[i].action, "Wrap");
        list[i].temperature = temperatures[i];
    }
    steps::StepList s;
    s.set(list, count);
    return s;
}

void test_steps_done_for(){
    ProbeState state;
    memset(&state, 0, sizeof(state));
    state.step_count = 2;
    state.step_temperatures[0] = 74;
    state.step_temperatures[1] = 82;
    state.step_done = 0b11;
    const int same[] = {74, 82}, changed[] = {74, 80}, one[] = {74};
    TEST_ASSERT_EQUAL(0b11, steps_done_for(state, list_of(same, 2)));
    TEST_ASSERT_EQUAL(0b01, steps_done_for(state, list_of(changed, 2)));
    TEST_ASSERT_EQUAL(0, steps_done_for(state, list_of(one, 1)));
}

// Clear history while the saved cook waits for the clock: only those graphs go, the rest of the cook
// stays, and the gap added when the cook carries on doesn't bring anything back
void test_clear_graphs(){
    fill(snapshot);
    clear_graphs(snapshot, 0);
    TEST_ASSERT_EQUAL_INT(50, snapshot.probes[0].history.fine_count());
    TEST_ASSERT_EQUAL_INT(50, snapshot.probes[1].history.fine_count());
    clear_graphs(snapshot, 1 << 1);
    TEST_ASSERT_EQUAL_INT(50, snapshot.probes[0].history.fine_count());
    TEST_ASSERT_EQUAL_INT(0, snapshot.probes[1].history.fine_count());
    TEST_ASSERT_EQUAL_INT(0, snapshot.probes[1].history.coarse_count());
    snapshot.probes[1].history.add_gap(8000, 600);
    TEST_ASSERT_EQUAL_INT(0, snapshot.probes[1].history.fine_count());
    TEST_ASSERT_EQUAL_UINT8(0b01, snapshot.probes[1].step_done);
    TEST_ASSERT_EQUAL_UINT8(2, snapshot.timer_count);
    TEST_ASSERT_EQUAL_UINT32(1795400000, snapshot.saved_epoch);
}

void test_plausible_epoch(){
    TEST_ASSERT_FALSE(plausible_epoch(0));
    TEST_ASSERT_FALSE(plausible_epoch(1700000000));
    TEST_ASSERT_TRUE(plausible_epoch(1700000001));
    TEST_ASSERT_TRUE(plausible_epoch(1795400000));
    TEST_ASSERT_TRUE(plausible_epoch(MAX_EPOCH - 1));
    TEST_ASSERT_FALSE(plausible_epoch(MAX_EPOCH));
    TEST_ASSERT_FALSE(plausible_epoch(0xFFFFFFFF));
}

int main(int argc, char** argv){
    UNITY_BEGIN();
    RUN_TEST(test_round_trip);
    RUN_TEST(test_decode_rejects_truncated_and_bad_crc);
    RUN_TEST(test_decode_rejects_other_version);
    RUN_TEST(test_pieces_match_encode);
    RUN_TEST(test_check_pieces);
    RUN_TEST(test_decide);
    RUN_TEST(test_decide_keeps_an_old_cook_without_a_trusted_time);
    RUN_TEST(test_phone_time);
    RUN_TEST(test_epoch_unsure_fits_in_the_padding);
    RUN_TEST(test_flags_apply_only_to_same_target);
    RUN_TEST(test_steps_done_for);
    RUN_TEST(test_round_trip_with_timers);
    RUN_TEST(test_round_trip_keeps_the_estimate);
    RUN_TEST(test_older_version_is_ignored);
    RUN_TEST(test_clear_graphs);
    RUN_TEST(test_plausible_epoch);
    return UNITY_END();
}
