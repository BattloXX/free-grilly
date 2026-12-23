#include <cstdlib>
#include <cstring>
#include <new>
#include <string>
#include <unity.h>
#include "FlatState.h"

static int allocations=0;
void* operator new(size_t size) { allocations++; void* p=std::malloc(size); if(!p) std::abort(); return p; }
void operator delete(void* p) noexcept { std::free(p); }
void operator delete(void* p, size_t) noexcept { std::free(p); }

void setUp(){} void tearDown(){}

static size_t count(FlatState& f,const Snapshot& s,uint32_t now){ size_t n=0; f.changed(s,now,[&](const FlatValue&){ n++; return true; }); return n; }

void test_formats(){
    Snapshot s; s.probes[0].connected=true; s.probes[0].temp=23.4; s.off_hours=1.2; strcpy(s.off_reason,"button");
    auto t=to_loxone_text(s);
    TEST_ASSERT_TRUE(t.find("p1_temp=23.4")!=std::string::npos);
    TEST_ASSERT_TRUE(t.find("p2_temp=")==std::string::npos);
    TEST_ASSERT_TRUE(t.find("off_hours=1.2")!=std::string::npos);
    TEST_ASSERT_TRUE(t.find("off_reason=button")!=std::string::npos);
    TEST_ASSERT_TRUE(to_loxone_text(s,';').find(';')!=std::string::npos);
}

void test_mqtt_keys(){
    Snapshot s; s.probes[7].connected=true; FlatValue v;
    TEST_ASSERT_TRUE(FlatState::value(s,0,v)); TEST_ASSERT_EQUAL_STRING("battery",v.key);
    TEST_ASSERT_TRUE(FlatState::value(s,FlatState::COUNT-4,v)); TEST_ASSERT_EQUAL_STRING("probe/8/connected",v.key); TEST_ASSERT_EQUAL_STRING("p8_conn",v.loxone);
    TEST_ASSERT_FALSE(FlatState::value(s,FlatState::COUNT,v));
}

void test_changes(){
    Snapshot s; s.probes[0].connected=true; s.probes[0].temp=20; FlatState f(1000);
    TEST_ASSERT_EQUAL(41,count(f,s,0)); TEST_ASSERT_EQUAL(0,count(f,s,1));
    s.probes[0].temp=20.4; TEST_ASSERT_EQUAL(0,count(f,s,2));
    s.probes[0].temp=20.5; TEST_ASSERT_EQUAL(1,count(f,s,3));
    s.probes[0].eta_min=1; TEST_ASSERT_EQUAL(1,count(f,s,4));
    TEST_ASSERT_EQUAL(41,count(f,s,1000)); f.reset(); TEST_ASSERT_EQUAL(41,count(f,s,1001));
    s.probes[0].connected=false; TEST_ASSERT_EQUAL(1,count(f,s,1002));
    s.probes[0].connected=true; TEST_ASSERT_EQUAL(2,count(f,s,1003));
}

void test_wrap(){ Snapshot s; FlatState f(100); count(f,s,UINT32_MAX-49); TEST_ASSERT_EQUAL(0,count(f,s,49)); TEST_ASSERT_EQUAL(40,count(f,s,50)); }

void test_failed_send_sends_all_again(){
    Snapshot s; FlatState f(1000); int calls=0;
    f.changed(s,0,[&](const FlatValue&){ return ++calls<3; }); TEST_ASSERT_EQUAL(3,calls);
    TEST_ASSERT_EQUAL(40,count(f,s,1));
}

// Running out of memory here restarted the grill
void test_no_heap(){
    Snapshot s; for(auto& p:s.probes){ p.connected=true; p.temp=123.4; } strcpy(s.off_reason,"factory_reset");
    FlatState f(1000); const int before=allocations;
    TEST_ASSERT_EQUAL(48,count(f,s,0)); s.battery=50; TEST_ASSERT_EQUAL(1,count(f,s,1));
    TEST_ASSERT_EQUAL(before,allocations);
}

int main(){
    UNITY_BEGIN();
    RUN_TEST(test_formats); RUN_TEST(test_mqtt_keys); RUN_TEST(test_changes); RUN_TEST(test_wrap);
    RUN_TEST(test_failed_send_sends_all_again); RUN_TEST(test_no_heap);
    return UNITY_END();
}
