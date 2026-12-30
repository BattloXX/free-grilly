#include <unity.h>
#include "ProbeLimits.h"

void setUp(){} void tearDown(){}

static void check(ProbeLimits limits,float target,float minimum){
    TEST_ASSERT_EQUAL_FLOAT(target,limits.target);
    TEST_ASSERT_EQUAL_FLOAT(minimum,limits.minimum);
}

void test_both_or_neither_given(){
    check(adjust_probe_limits(80,100,true,true),80,100);
    check(adjust_probe_limits(0,100,true,true),0,100);
    check(adjust_probe_limits(80,100,false,false),80,100);
    check(adjust_probe_limits(0,100,false,false),0,100);
}

void test_target_only(){
    check(adjust_probe_limits(0,80,true,false),0,0);
    check(adjust_probe_limits(-1,80,true,false),-1,0);
    check(adjust_probe_limits(70.5f,80,true,false),70.5f,69.5f);
    check(adjust_probe_limits(80,80,true,false),80,79);
    check(adjust_probe_limits(1,80,true,false),1,0);
    check(adjust_probe_limits(0.5f,80,true,false),0.5f,0);
    check(adjust_probe_limits(130,80,true,false),130,80);
    check(adjust_probe_limits(130,0,true,false),130,0);
}

void test_minimum_only(){
    check(adjust_probe_limits(100,110.5f,false,true),111.5f,110.5f);
    check(adjust_probe_limits(100,100,false,true),101,100);
    check(adjust_probe_limits(100,80,false,true),100,80);
    check(adjust_probe_limits(100,0,false,true),100,0);
    check(adjust_probe_limits(100,-1,false,true),100,-1);
    check(adjust_probe_limits(-1,80,false,true),-1,80);
    const auto stored=adjust_probe_limits(0,80,false,true);
    check(stored,0,80);
    check(adjust_probe_limits(130,stored.minimum,true,false),130,80);
}

static void check_sequence(float old_target,float old_minimum,float target,float minimum){
    const auto min_first=adjust_probe_limits(old_target,minimum,false,true);
    check(adjust_probe_limits(target,min_first.minimum,true,false),target,minimum);
    const auto max_first=adjust_probe_limits(target,old_minimum,true,false);
    check(adjust_probe_limits(max_first.target,minimum,false,true),target,minimum);
}

void test_move_range_in_either_order(){
    check_sequence(130,80,160,140);
    check_sequence(160,140,130,80);
}

int main(){
    UNITY_BEGIN();
    RUN_TEST(test_both_or_neither_given); RUN_TEST(test_target_only); RUN_TEST(test_minimum_only);
    RUN_TEST(test_move_range_in_either_order);
    return UNITY_END();
}
