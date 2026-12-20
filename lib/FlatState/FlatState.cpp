#include "FlatState.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
static std::string decimal(float v) { char b[48]; snprintf(b,sizeof(b),"%.1f",std::isfinite(v)?v:0); return b; }
std::vector<FlatValue> FlatState::values(const Snapshot& s) {
    std::vector<FlatValue> out;
    auto add=[&](std::string k,std::string l,std::string v,float t=0) {out.push_back({k,l,v,t});};
    add("battery","battery",std::to_string(s.battery));
    add("charging","charging",s.charging?"1":"0");
    add("alarm","alarm",s.alarm?"1":"0");
    add("auto_off_in","auto_off_in",std::to_string(s.auto_off_in));
    add("off_drain_ua","off_drain_ua",std::to_string(s.off_drain_ua));
    add("off_hours","off_hours",decimal(s.off_hours));
    add("off_reason","off_reason",s.off_reason);
    add("online","online",s.online?"1":"0");
    struct Field {const char* mqtt; const char* lox;};
    static const Field fields[]={{"temp","temp"},{"connected","conn"},{"target","target"},{"eta_min","eta"},{"alarm","alarm"}};
    for(int i=0;i<8;i++) for(int f=0;f<5;f++) {
        const auto& p=s.probes[i]; if(f==0 && !p.connected) continue;
        std::string v=f==0?decimal(p.temp):f==1?(p.connected?"1":"0"):f==2?decimal(p.target):f==3?std::to_string(p.eta_min):(p.alarm?"1":"0");
        add("probe/"+std::to_string(i+1)+"/"+fields[f].mqtt,"p"+std::to_string(i+1)+"_"+fields[f].lox,v,f==0?0.5f:f==3?1.0f:0);
    }
    return out;
}
std::vector<FlatValue> FlatState::changed(const Snapshot& s,uint32_t now) {
    bool full=!initialized || uint32_t(now-last_full)>=heartbeat;
    auto current=values(s); std::vector<FlatValue> out;
    for(auto& v:current) {
        auto old=previous.begin(); for(;old!=previous.end() && old->key!=v.key;++old) {}
        bool emit=full || old==previous.end();
        if(!emit) emit=v.threshold?std::fabs(std::strtof(v.value.c_str(),nullptr)-std::strtof(old->value.c_str(),nullptr))+0.00001f>=v.threshold:v.value!=old->value;
        if(emit) out.push_back(v); else v.value=old->value;
    }
    previous=current; initialized=true; if(full) last_full=now; return out;
}
std::string to_loxone_text(const Snapshot& s,char sep) {
    std::string out; for(auto& v:FlatState::values(s)) {if(!out.empty()) out+=sep; out+=v.loxone+"="+v.value;} return out;
}
