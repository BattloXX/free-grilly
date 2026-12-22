#include <unity.h>

#include "TlsBudget.h"

using namespace tls;

void setUp(){}
void tearDown(){}

// Two 16 KB mbedTLS buffers in separate blocks, plus the handshake's own allocations
void test_fits_with_room_for_both_buffers(){
    TEST_ASSERT_TRUE(heap_fits(60 * 1024, 30 * 1024));
    TEST_ASSERT_TRUE(heap_fits(MIN_FREE, MIN_BLOCK));
}

void test_too_little_free_memory(){
    TEST_ASSERT_FALSE(heap_fits(MIN_FREE - 1, 30 * 1024));
    TEST_ASSERT_FALSE(heap_fits(20 * 1024, 20 * 1024));
}

// Enough in total, but cut up: no single 16 KB buffer fits
void test_fragmented_heap_does_not_fit(){
    TEST_ASSERT_FALSE(heap_fits(80 * 1024, MIN_BLOCK - 1));
    TEST_ASSERT_FALSE(heap_fits(80 * 1024, 12 * 1024));
}

void test_limits_cover_one_16_kb_buffer(){
    TEST_ASSERT_TRUE(MIN_BLOCK > 16384);
    TEST_ASSERT_TRUE(MIN_FREE > 2 * 16384);
}

int main(int argc, char** argv){
    UNITY_BEGIN();
    RUN_TEST(test_fits_with_room_for_both_buffers);
    RUN_TEST(test_too_little_free_memory);
    RUN_TEST(test_fragmented_heap_does_not_fit);
    RUN_TEST(test_limits_cover_one_16_kb_buffer);
    return UNITY_END();
}
