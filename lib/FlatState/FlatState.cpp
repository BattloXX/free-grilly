#include "FlatState.h"
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
    void number(FlatValue& out, int v)   { snprintf(out.value,sizeof(out.value),"%d",v); }
    void decimal(FlatValue& out, float v){ snprintf(out.value,sizeof(out.value),"%.1f",std::isfinite(v)?v:0); }
    void flag(FlatValue& out, bool v)    { snprintf(out.value,sizeof(out.value),"%s",v?"1":"0"); }
}

int probe_state(const Snapshot::Probe& p) {
    if(!p.connected || !(p.target>0)) return 0;
    if(p.min>0) {
        if(p.temp<p.min) return p.lid_open?6:4;
        if(p.temp>p.target) return 5;
        return 3;
    }
    return p.temp>=p.target?2:1;
}

bool FlatState::value(const Snapshot& s, size_t index, FlatValue& out) {
    out.threshold=0;
    if(index<8) {
        static const char* const NAMES[]={"battery","charging","alarm","auto_off_in","off_drain_ua","off_hours","off_reason","online"};
        snprintf(out.key,sizeof(out.key),"%s",NAMES[index]);
        snprintf(out.loxone,sizeof(out.loxone),"%s",NAMES[index]);
        switch(index) {
            case 0: number(out,s.battery); break;
            case 1: flag(out,s.charging); break;
            case 2: flag(out,s.alarm); break;
            case 3: number(out,s.auto_off_in); break;
            case 4: number(out,s.off_drain_ua); break;
            case 5: decimal(out,s.off_hours); break;
            case 6: snprintf(out.value,sizeof(out.value),"%s",s.off_reason); break;
            case 7: flag(out,s.online); break;
        }
        return true;
    }
    if(index>=COUNT) return false;

    struct Field {const char* mqtt; const char* lox; float threshold;};
    static const Field FIELDS[]={{"temp","temp",0.5f},{"connected","conn",0},{"target","target",0},{"eta_min","eta",1.0f},{"alarm","alarm",0},{"min","min",0},{"state","state",0}};
    const int probe=(index-8)/FIELDS_PER_PROBE, field=(index-8)%FIELDS_PER_PROBE;
    const auto& p=s.probes[probe];
    if(field==0 && !p.connected) return false;
    snprintf(out.key,sizeof(out.key),"probe/%d/%s",probe+1,FIELDS[field].mqtt);
    snprintf(out.loxone,sizeof(out.loxone),"p%d_%s",probe+1,FIELDS[field].lox);
    out.threshold=FIELDS[field].threshold;
    switch(field) {
        case 0: decimal(out,p.temp); break;
        case 1: flag(out,p.connected); break;
        case 2: decimal(out,p.target); break;
        case 3: number(out,p.eta_min); break;
        case 4: flag(out,p.alarm); break;
        case 5: decimal(out,p.target>0?p.min:0); break;
        case 6: number(out,probe_state(p)); break;
    }
    return true;
}

bool FlatState::differs(const FlatValue& v, const char* before) {
    if(before[0]=='\0') return v.value[0]!='\0';
    if(v.threshold>0) return std::fabs(std::strtof(v.value,nullptr)-std::strtof(before,nullptr))+0.00001f>=v.threshold;
    return std::strcmp(v.value,before)!=0;
}

void FlatState::copy(char (&to)[16], const char (&from)[16]) { std::memcpy(to,from,sizeof(to)); }

std::string to_loxone_text(const Snapshot& s,char sep) {
    std::string out; out.reserve(1200);    // Up to 1141 bytes with all formatted values at full width
    FlatValue v;
    for(size_t i=0;i<FlatState::COUNT;i++) {
        if(!FlatState::value(s,i,v)) continue;
        if(!out.empty()) out+=sep;
        out+=v.loxone; out+='='; out+=v.value;
    }
    return out;
}
