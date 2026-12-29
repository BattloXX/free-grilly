#include <climits>
#include <cstdlib>
#include <cstring>
#include <limits>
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
    s.probes[0].target=30; s.probes[0].min=20;
    auto t=to_loxone_text(s);
    TEST_ASSERT_TRUE(t.find("p1_temp=23.4")!=std::string::npos);
    TEST_ASSERT_TRUE(t.find("p2_temp=")==std::string::npos);
    TEST_ASSERT_TRUE(t.find("off_hours=1.2")!=std::string::npos);
    TEST_ASSERT_TRUE(t.find("off_reason=button")!=std::string::npos);
    TEST_ASSERT_TRUE(t.find("p1_min=20.0\np1_state=3")!=std::string::npos);
    TEST_ASSERT_TRUE(to_loxone_text(s,';').find(';')!=std::string::npos);
}

void test_mqtt_keys(){
    Snapshot s; s.probes[7].connected=true; FlatValue v;
    TEST_ASSERT_TRUE(FlatState::value(s,0,v)); TEST_ASSERT_EQUAL_STRING("battery",v.key);
    TEST_ASSERT_TRUE(FlatState::value(s,FlatState::COUNT-6,v)); TEST_ASSERT_EQUAL_STRING("probe/8/connected",v.key); TEST_ASSERT_EQUAL_STRING("p8_conn",v.loxone);
    TEST_ASSERT_TRUE(FlatState::value(s,FlatState::COUNT-2,v)); TEST_ASSERT_EQUAL_STRING("probe/8/min",v.key); TEST_ASSERT_EQUAL_STRING("p8_min",v.loxone);
    TEST_ASSERT_TRUE(FlatState::value(s,FlatState::COUNT-1,v)); TEST_ASSERT_EQUAL_STRING("probe/8/state",v.key); TEST_ASSERT_EQUAL_STRING("p8_state",v.loxone);
    TEST_ASSERT_FALSE(FlatState::value(s,FlatState::COUNT,v));
}

void test_probe_state(){
    Snapshot s; auto& p=s.probes[7]; p.target=130; p.temp=120;
    TEST_ASSERT_EQUAL(0,probe_state(p));
    p.connected=true;
    TEST_ASSERT_EQUAL(1,probe_state(p));
    p.temp=130; TEST_ASSERT_EQUAL(2,probe_state(p));
    p.temp=131; TEST_ASSERT_EQUAL(2,probe_state(p));
    p.min=80;
    TEST_ASSERT_EQUAL(5,probe_state(p));
    p.lid_open=true; TEST_ASSERT_EQUAL(5,probe_state(p));
    p.temp=130; TEST_ASSERT_EQUAL(3,probe_state(p));
    p.temp=100; TEST_ASSERT_EQUAL(3,probe_state(p));
    p.temp=80; TEST_ASSERT_EQUAL(3,probe_state(p));
    p.temp=79; TEST_ASSERT_EQUAL(6,probe_state(p));
    p.lid_open=false; TEST_ASSERT_EQUAL(4,probe_state(p));
    p.target=-1; TEST_ASSERT_EQUAL(0,probe_state(p));
    p.target=0; TEST_ASSERT_EQUAL(0,probe_state(p));
    FlatValue v;
    TEST_ASSERT_TRUE(FlatState::value(s,FlatState::COUNT-2,v)); TEST_ASSERT_EQUAL_STRING("0.0",v.value);
    TEST_ASSERT_TRUE(FlatState::value(s,FlatState::COUNT-1,v)); TEST_ASSERT_EQUAL_STRING("0",v.value);
}

void test_changes(){
    Snapshot s; s.probes[0].connected=true; s.probes[0].temp=20; FlatState f(1000);
    TEST_ASSERT_EQUAL(FlatState::COUNT-7,count(f,s,0)); TEST_ASSERT_EQUAL(0,count(f,s,1));
    s.probes[0].temp=20.4; TEST_ASSERT_EQUAL(0,count(f,s,2));
    s.probes[0].temp=20.5; TEST_ASSERT_EQUAL(1,count(f,s,3));
    s.probes[0].eta_min=1; TEST_ASSERT_EQUAL(1,count(f,s,4));
    TEST_ASSERT_EQUAL(FlatState::COUNT-7,count(f,s,1000)); f.reset(); TEST_ASSERT_EQUAL(FlatState::COUNT-7,count(f,s,1001));
    s.probes[0].connected=false; TEST_ASSERT_EQUAL(1,count(f,s,1002));
    s.probes[0].connected=true; TEST_ASSERT_EQUAL(2,count(f,s,1003));
}

void test_wrap(){ Snapshot s; FlatState f(100); count(f,s,UINT32_MAX-49); TEST_ASSERT_EQUAL(0,count(f,s,49)); TEST_ASSERT_EQUAL(FlatState::COUNT-8,count(f,s,50)); }

void test_failed_send_sends_all_again(){
    Snapshot s; FlatState f(1000); int calls=0;
    f.changed(s,0,[&](const FlatValue&){ return ++calls<3; }); TEST_ASSERT_EQUAL(3,calls);
    TEST_ASSERT_EQUAL(FlatState::COUNT-8,count(f,s,1));
}

// Running out of memory here restarted the grill
void test_no_heap(){
    Snapshot s; for(auto& p:s.probes){ p.connected=true; p.temp=123.4; p.min=80; p.target=130; } strcpy(s.off_reason,"factory_reset");
    FlatState f(1000); const int before=allocations;
    TEST_ASSERT_EQUAL(FlatState::COUNT,count(f,s,0)); s.battery=50; TEST_ASSERT_EQUAL(1,count(f,s,1));
    s.probes[0].temp=130; TEST_ASSERT_EQUAL(1,count(f,s,2));
    s.probes[0].temp=130.1; TEST_ASSERT_EQUAL(1,count(f,s,3));
    s.probes[0].min=90; TEST_ASSERT_EQUAL(1,count(f,s,4));
    TEST_ASSERT_EQUAL(before,allocations);
}

void test_longest_text(){
    Snapshot s; s.battery=s.auto_off_in=s.off_drain_ua=INT_MIN;
    s.alarm=s.charging=true; s.off_hours=999.9; strcpy(s.off_reason,"123456789012345");
    for(auto& p:s.probes){ p.connected=p.alarm=p.lid_open=true; p.temp=-999.9; p.min=998.9; p.target=999.9; p.eta_min=INT_MIN; }
    int before=allocations;
    auto wide=to_loxone_text(s);
    TEST_ASSERT_EQUAL(before+1,allocations);
    TEST_ASSERT_TRUE(wide.find("p8_temp=-999.9")!=std::string::npos);

    s.off_hours=std::numeric_limits<float>::max();
    for(auto& p:s.probes){ p.temp=-s.off_hours; p.min=p.target=s.off_hours; }
    before=allocations;
    auto longest=to_loxone_text(s);
    TEST_ASSERT_EQUAL(before+1,allocations);
    TEST_ASSERT_EQUAL(1141,longest.size());
}

int main(){
    UNITY_BEGIN();
    RUN_TEST(test_formats); RUN_TEST(test_mqtt_keys); RUN_TEST(test_probe_state); RUN_TEST(test_changes); RUN_TEST(test_wrap);
    RUN_TEST(test_failed_send_sends_all_again); RUN_TEST(test_no_heap); RUN_TEST(test_longest_text);
    return UNITY_END();
}
