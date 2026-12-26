#pragma once
#include "core/multi_review.hpp"
#include <chrono>
#include <cstring>

namespace input_trace::review {
inline double review_seconds() {
    return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();
}
struct Diagnostics {
    float peaks[100]{};
    unsigned head{},packets{};
    double previous{},bucket{},since{};
    float hz{},cost{},rebuild{};
    bool driving{};
    const char* status="Waiting";
    unsigned last_end{},charge_pairs{},native_samples{};
    double mean_kj{};
    void frame(double now,bool track,unsigned received) {
        if(!track) {driving=false;return;}
        if(!driving || now<previous) {
            driving=true;previous=bucket=since=now;packets=0;
            head=0;std::fill_n(peaks,100,0.f);hz=0;
        }
        const double elapsed=now-bucket;
        if(elapsed>=10) {bucket=now;head=0;std::fill_n(peaks,100,0.f);}
        else if(elapsed>=.1) {
            unsigned steps=unsigned(elapsed*10);
            bucket+=steps*.1;
            while(steps--) {head=(head+1)%100;peaks[head]=0;}
        }
        peaks[head]=std::max(peaks[head],float((now-previous)*1000));
        previous=now;packets+=received;
        if(now-since>=1) {hz=float(packets/(now-since));since=now;packets=0;}
    }
};

// Count the SDK's six vertices per line, rectangle or ASCII glyph, including
// the diagnostic strip itself. Keep this bound even with a full picker open.
struct ReviewDraw {
    const SwoftyOverlay* api;
    SwoftyPaint* paint;
    float ox,oy,scale;
    unsigned quads{};
    void rect(float x,float y,float w,float h,unsigned col) {
        if(quads>=2730) return;
        ++quads;api->rect(paint,ox+x*scale,oy+y*scale,w*scale,h*scale,col);
    }
    void line(float x,float y,float a,float b,float width,unsigned col) {
        if(quads>=2730) return;
        ++quads;api->line(paint,ox+x*scale,oy+y*scale,ox+a*scale,oy+b*scale,width*scale,col);
    }
    void text(float x,float y,float size,unsigned col,const char* str) {
        const auto n=unsigned(std::strlen(str));
        if(n+quads>2730) return;
        quads+=n;api->text(paint,ox+x*scale,oy+y*scale,size*scale,col,str);
    }
    void debug(const MultiRecorder& r,const Diagnostics& stats,unsigned width,bool map,bool rebuilt) {
        constexpr unsigned cyan=0x23dceaff,muted=0xb0bbc7ff;
        constexpr float mib=1048576.f;
        const float used=r.occupied_bytes()/mib,capacity=r.active_storage_bytes()/mib;
        char buf[160];
        rect(0,-120,1800,110,0x191c20fa);rect(0,-120,4,110,cyan);
        auto label=[&](float x,float y,const char* str,unsigned col=0xf2f4f7ff) {text(x,y,16,col,str);};
        if(quads>2250) {
            std::snprintf(buf,sizeof buf,"DEBUG    %.2f / %.2f MiB occupied     Panel %.3f ms     %u review vertices",used,capacity,stats.cost,quads*6);
            label(22,-81,buf,cyan);return;
        }
        label(22,-105,"F6 DEBUG",cyan);label(22,-78,stats.status);
        std::snprintf(buf,sizeof buf,"UDP %u",r.format());label(22,-51,r.format()?buf:"UDP --");
        for(float x:{168,562,858,1170,1472}) rect(x,-105,1,80,0x414953ff);
        label(190,-108,r.recording()?"RECORDER MEMORY":"RECORDING OFF",cyan);
        float fill=capacity?used/capacity:0;
        std::snprintf(buf,sizeof buf,"Occupied    %.2f / %.2f MiB   (%.1f%%)",used,capacity,fill*100);
        label(190,-83,buf);rect(190,-60,340,4,0x414953ff);
        if(fill>0) rect(190,-60,340*fill,4,cyan);
        if(stats.charge_pairs)
            std::snprintf(buf,sizeof buf,"ERS mean gap %.1f kJ  /  %u pairs",stats.mean_kj,stats.charge_pairs);
        else std::snprintf(buf,sizeof buf,"%.2f MiB   /   %s",(r.storage_bytes()+sizeof r)/mib,
                           stats.native_samples?"Native ERS on":"No native ERS");
        label(190,-49,buf);
        const char* reason[]={"First","Exit","Restart","Unload"};
        std::snprintf(buf,sizeof buf,"SESSION %u   /   %s",r.sessions(),reason[stats.last_end]);
        label(586,-108,buf,cyan);
        unsigned laps=0;
        for(unsigned i=0;i<field_size;++i) laps+=unsigned(r.driver(i).size());
        std::snprintf(buf,sizeof buf,"Drivers  %u     Laps  %u",r.session_ready()?r.driver_count():0,laps);
        label(586,-79,buf);
        std::snprintf(buf,sizeof buf,"%.0f Hz   /   %u rejected",stats.hz,r.rejected());
        label(586,-51,buf);
        label(882,-108,"F6 CPU",cyan);
        std::snprintf(buf,sizeof buf,"Last paint    %.3f ms",stats.cost);label(882,-79,buf);
        std::snprintf(buf,sizeof buf,"Last rebuild    %.3f ms",stats.rebuild);label(882,-51,buf);
        label(1194,-108,map?"MAP DETAIL":"GRAPH DETAIL",cyan);
        std::snprintf(buf,sizeof buf,"%u %s   /   %s",width,map?"sections":"columns",rebuilt?"Rebuild":"Cache hit");
        label(1194,-79,buf);
        label(1496,-108,"ON TRACK   /   LAST 10 S",cyan);
        float peak=*std::max_element(stats.peaks,stats.peaks+100);
        if(peak>0) {
            for(unsigned i=0;i<100;++i) {
                float v=stats.peaks[(stats.head+1+i)%100];
                if(v>0) rect(1496+i*2.7f,-61-26*v/peak,2.8f,26*v/peak,v==peak?0xffbd59ff:muted);
            }
            std::snprintf(buf,sizeof buf,"Peak callback   %.2f ms",peak);label(1496,-51,buf);
        } else label(1496,-68,"No samples yet",muted);
        // Fixed-width fields include this label in the estimate.
        constexpr char format[]="%5u vertices   %5.1f%%";
        int n=std::snprintf(buf,sizeof buf,format,0u,0.);
        unsigned total=6*(quads+unsigned(n));
        std::snprintf(buf,sizeof buf,format,total,100.*total/16384);label(1194,-51,buf);
    }
};
}
