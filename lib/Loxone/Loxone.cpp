#include <Arduino.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include "Mqtt.h"
#include "Probe.h"
#include "Loxone.h"
#include "Config.h"
#include "Grill.h"
#include "SharedLock.h"
#include <WiFiUdp.h>
#include <atomic>
static std::atomic<bool> remote{false}, offline{false}, acknowledged{false};
void request_remote_power_off(){ remote=true; }
bool remote_power_off_requested(){ return remote.exchange(false); }
void announce_offline(){ offline=true; uint32_t start=millis(); while(!acknowledged && uint32_t(millis()-start)<300) delay(5); }
Snapshot build_snapshot(){
    SharedLock lock; Snapshot s;
    s.battery=grill::battery_percentage; s.charging=grill::battery_charging; s.alarm=grill::alarm_sounding;
    s.auto_off_in=grill::auto_off_in_seconds.load(); s.off_drain_ua=grill::off_drain_ua;
    s.off_hours=grill::off_seconds/3600.0f; s.off_reason=grill::last_off_reason; s.online=!offline;
    Probe* probes[]={&grill::probe_1,&grill::probe_2,&grill::probe_3,&grill::probe_4,&grill::probe_5,&grill::probe_6,&grill::probe_7,&grill::probe_8};
    for(int i=0;i<8;i++){ auto& p=*probes[i]; auto& d=s.probes[i]; d.connected=p.connected; d.temp=p.temperature; d.target=p.target_temperature; d.eta_min=p.eta_seconds<0?-1:p.eta_seconds/60; d.alarm=(grill::alarm_probes & (1<<i))!=0; }
    return s;
}
void integration_tick(){
    static FlatState udp_state(60000); static WiFiUDP udp; static String host; static int port=0; static IPAddress ip; static bool resolved=false; static uint32_t last=0; static uint32_t last_lookup=0; static bool looked_up=false;
    bool stopping=offline.load(); if(stopping && acknowledged) return;
    if(!stopping && uint32_t(millis()-last)<1000) return; last=millis();
    auto s=build_snapshot();
    if(config::mqtt_client.connected()) { config::mqtt_client.publish_flat(s); if(stopping) config::mqtt_client.publish_offline(); }
    String next; int next_port; { SharedLock lock; next=config::loxone_host; next_port=config::loxone_udp_port; }
    if(next!=host || next_port!=port){ host=next; port=next_port; resolved=false; looked_up=false; udp_state.reset(); }
    if(grill::wifi_connected && host.length()) {
        // A failed lookup can block for seconds and this runs in the mqtt task, so retry at most every 30 s
        if(!resolved && (!looked_up || uint32_t(millis()-last_lookup)>=30000)){
            looked_up=true; last_lookup=millis();
            resolved=WiFi.hostByName(host.c_str(),ip)==1;
        }
        if(resolved){
            std::string packet;
            auto send=[&](){ if(packet.empty()) return; udp.beginPacket(ip,port); udp.write((const uint8_t*)packet.data(),packet.size()); udp.endPacket(); packet.clear(); };
            if(stopping) packet="online=0";
            else for(auto& v:udp_state.changed(s,millis())) { auto item=v.loxone+"="+v.value; if(packet.size()+item.size()+1>=1400) send(); if(!packet.empty()) packet+=';'; packet+=item; }
            send();
        }
    }
    if(stopping) acknowledged=true;
}

bool integration_stopping(){ return offline.load(); }
