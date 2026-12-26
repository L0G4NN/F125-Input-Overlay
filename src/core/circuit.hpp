#pragma once
#include "udp.hpp"

namespace input_trace::review {
struct Point { float x{},y{}; };
struct Circuit {
    unsigned id;
    const char* name;
    unsigned length, turns, markers[32];
    Point path[192];
};
inline constexpr Circuit circuits[]{
#include "circuits.inc"
};
inline const Circuit* circuit_for(unsigned id,float length) {
    for(const auto& c:circuits)
        if(c.id==id && std::abs(length-c.length)<=c.length*.02f) return &c;
    return nullptr;
}

// One session-wide local racing line. Pair Motion and Lap Data by overall
// frame, in either order. Keep no per-driver or per-lap position history.
struct RacingLine {
    struct Pair {
        unsigned frame{};
        Point pos{};
        float d{},mt{},lt{};
        bool motion{},lap{};
    };
    Pair pairs[8]{};
    Point path[192]{};
    bool seen[192]{},ready{};
    unsigned count{};
    void gap() {for(auto& a:pairs) a={};}
    void accept(std::span<const unsigned char> p,const Pedals& h,unsigned length) {
        if(ready || length<100) return;
        auto& a=pairs[h.frame%8];
        if(a.frame!=h.frame) {a={};a.frame=h.frame;}
        if(p[6]==0) {
            auto b=p.data()+29+layout_of(p).motion*h.player;
            a.pos={f32(b),f32(b+8)};
            a.motion=std::abs(a.pos.x)<100000 && std::abs(a.pos.y)<100000;
            a.mt=float(h.time);
        } else {
            auto b=p.data()+29+57*h.player;
            a.d=f32(b+20);
            // LapData +28..31 is safety-car delta. Pit status follows lap number.
            a.lap=a.d>=0 && a.d<length && b[34]==0 && b[44]!=0 && b[44]<=4 &&
                b[45]>=2 && b[45]<=7 && b[33]!=0;
            a.lt=float(h.time);
        }
        if(!a.motion || !a.lap || std::abs(a.mt-a.lt)>.1f) return;
        a.motion=a.lap=false;
        const float step=length/192.f;
        const unsigned nearest=unsigned(a.d/step+.5f);
        if(std::abs(a.d-nearest*step)>std::min(5.f,step*.32f)) return;
        const unsigned i=nearest%192;
        path[i]=a.pos;
        if(!seen[i]) {seen[i]=true;++count;}
        if(count!=192) return;
        // Reject jumps, including at the finish, and collapsed/bogus geometry.
        float total=0;
        for(unsigned j=0;j<192;++j) {
            auto b=path[(j+1)%192];
            float d=std::hypot(path[j].x-b.x,path[j].y-b.y);
            if(d>step*2 || d<step*.1f) return;
            total+=d;
        }
        ready=total>.84f*length && total<1.16f*length;
    }
};
}
