#include <unity.h>
#include "FlatState.h"
void setUp(){} void tearDown(){}
void test_formats(){ Snapshot s; s.probes[0].connected=true; s.probes[0].temp=23.4; s.off_hours=1.2; auto t=to_loxone_text(s); TEST_ASSERT_TRUE(t.find("p1_temp=23.4")!=std::string::npos); TEST_ASSERT_TRUE(t.find("p2_temp=")==std::string::npos); TEST_ASSERT_TRUE(t.find("off_hours=1.2")!=std::string::npos); TEST_ASSERT_TRUE(to_loxone_text(s,';').find(';')!=std::string::npos); }
void test_changes(){ Snapshot s; s.probes[0].connected=true; s.probes[0].temp=20; FlatState f(1000); TEST_ASSERT_FALSE(f.changed(s,0).empty()); TEST_ASSERT_TRUE(f.changed(s,1).empty()); s.probes[0].temp=20.4; TEST_ASSERT_TRUE(f.changed(s,2).empty()); s.probes[0].temp=20.5; TEST_ASSERT_EQUAL(1,f.changed(s,3).size()); s.probes[0].eta_min=1; TEST_ASSERT_EQUAL(1,f.changed(s,4).size()); TEST_ASSERT_FALSE(f.changed(s,1000).empty()); f.reset(); TEST_ASSERT_FALSE(f.changed(s,1001).empty()); s.probes[0].connected=false; TEST_ASSERT_EQUAL(1,f.changed(s,1002).size()); s.probes[0].connected=true; TEST_ASSERT_EQUAL(2,f.changed(s,1003).size()); }
void test_wrap(){Snapshot s; FlatState f(100); f.changed(s,UINT32_MAX-49); TEST_ASSERT_TRUE(f.changed(s,49).empty()); TEST_ASSERT_FALSE(f.changed(s,50).empty());}
int main(){UNITY_BEGIN(); RUN_TEST(test_formats); RUN_TEST(test_changes); RUN_TEST(test_wrap); return UNITY_END();}
