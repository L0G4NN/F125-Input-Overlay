#pragma once
#include "lap_review.hpp"
namespace input_trace::review {
struct Column {
    float lo{}, hi{}, first{}, last{};
    int previous{-1};
    bool valid{}, broken{};

    void include(float minimum,float maximum,int predecessor) {
        if(!valid) {
            lo=minimum;hi=maximum;first=maximum;previous=predecessor;valid=true;
        } else {
            lo=std::min(lo,minimum);hi=std::max(hi,maximum);
            if(predecessor<0) {broken=true;previous=-1;}
        }
        last=maximum;
    }
};
struct Plot {
    static constexpr unsigned columns=352;
    unsigned width=columns;
    Column series[4][columns]{};
    float low[2]{0,0},high[2]{1,1};
    // Reserve 980 quads for labels, selectors, sectors and cursor. On Speed
    // budget both delta modes at their maximum so toggling keeps X/Y fixed.
    void fit_geometry(bool speed,bool gear) {
        unsigned quads=speed?2*columns:0;
        for(unsigned s=0;s<4;++s) {
            if(speed && s%2) continue;
            for(const auto& v:series[s]) {
                if(!v.valid) continue;
                ++quads; // connection or isolated point
                if(v.lo!=v.hi || (gear && s%2 && v.previous>=0 &&
                   series[s][v.previous].last!=v.last)) ++quads;
            }
        }
        if(quads<=1750) return;
        // Fold adjacent columns in place, retaining extrema and gap boundaries.
        width=columns/2;
        for(auto& row:series) for(unsigned i=0;i<width;++i) {
            Column out;
            for(unsigned j=2*i;j<2*i+2;++j) {
                const auto& v=row[j];
                if(!v.valid) continue;
                if(!out.valid) {
                    out=v;
                    if(out.previous>=0) out.previous/=2;
                } else {
                    out.include(v.lo,v.hi,v.previous);
                    out.last=v.last;
                    out.broken|=v.broken;
                }
            }
            row[i]=out;
        }
    }
    // Compare measured peak speeds within the same 16 m distance bin, before
    // reducing those bins to display columns. A missing side has no delta.
    void build_speed(const Recorder& rx,int x,const Recorder& ry,int y,float begin,float end,bool timing=false) {
        *this={};
        high[1]=timing?.01f:1.f;
        low[1]=-high[1];
        if(!std::isfinite(begin) || !std::isfinite(end) || end<=begin) return;
        auto selected_lap=[](const Recorder& recorder,int index) -> const Lap* {
            if(index<0 || std::size_t(index)>=recorder.size()) return nullptr;
            const auto& lap=recorder.lap(std::size_t(index));
            return lap.limited?nullptr:&lap;
        };
        const auto* lap_x=selected_lap(rx,x);
        const auto* lap_y=selected_lap(ry,y);
        const auto first=unsigned(std::clamp(begin/16.f,0.f,float(extra_bins-1)));
        const auto last=unsigned(std::clamp(end/16.f,0.f,float(extra_bins-1)));
        int previous_bin[3]{-1,-1,-1},previous_col[3]{-1,-1,-1};
        for(unsigned i=first;i<=last;++i) {
            const float start=float(i)*16.f;
            if(start+16<=begin || start>end) continue;
            const float position=(std::max(begin,start)-begin)/(end-begin);
            auto col=std::min(unsigned(position*columns),columns-1);
            auto append=[&](unsigned slot,float speed,unsigned predecessor) {
                const bool joined=previous_bin[slot]>=0 && predecessor==unsigned(previous_bin[slot]+1);
                series[slot][col].include(speed,speed,joined?previous_col[slot]:-1);
                previous_col[slot]=int(col);previous_bin[slot]=int(i);
            };
            const auto a=lap_x?rx.extra(*lap_x,0,i):std::nullopt;
            const auto b=lap_y?ry.extra(*lap_y,0,i):std::nullopt;
            if(a) {append(0,a->hi,a->link>>1);high[0]=std::max(high[0],a->hi);}
            if(b) {append(2,b->hi,b->link>>1);high[0]=std::max(high[0],b->hi);}
            if(timing) {
                const float marker=rx.section_end(i);
                if(marker<begin || marker>end) continue;
                col=std::min(unsigned((marker-begin)/(end-begin)*columns),columns-1);
                const auto tx=lap_x?rx.elapsed(*lap_x,i):std::nullopt;
                const auto ty=lap_y?ry.elapsed(*lap_y,i):std::nullopt;
                if(tx && ty) {
                    const float delta=(tx->hi-ty->hi)/1000.f;
                    append(1,delta,tx->link==ty->link?tx->link>>1:0);
                    high[1]=std::max(high[1],std::abs(delta));
                }
            } else if(a && b) {
                const float delta=a->hi-b->hi;
                // A difference line requires uninterrupted coverage on both laps.
                append(1,delta,a->link==b->link?a->link>>1:0);
                high[1]=std::max(high[1],std::abs(delta));
            }
        }
        low[1]=-high[1];
    }
    void build(const Recorder& r,int x,int y,float begin,float end,int channel0=-1,int channel1=-1) {
        build(r,x,r,y,begin,end,channel0,channel1);
    }
    void build(const Recorder& rx,int x,const Recorder& ry,int y,float begin,float end,int channel0=-1,int channel1=-1) {
        *this={};
        if(!std::isfinite(begin) || !std::isfinite(end) || end<=begin) return;
        bool ext=channel0>=0;
        if(ext && (channel0>=int(extra_channels) || channel1<0 || channel1>=int(extra_channels))) return;
        const float spacing=ext?16.f:2.f;
        const auto count=ext?extra_bins:bins_per_lap;
        bool have[2]{};
        for(int selection=0;selection<2;++selection) {
            const auto& r=selection?ry:rx;
            int idx=selection?y:x;
            if(idx<0 || std::size_t(idx)>=r.size()) continue;
            const auto& lap=r.lap(std::size_t(idx));
            if(lap.limited) continue;
            auto first=std::size_t(std::clamp(begin/spacing,0.f,float(count-1)));
            auto last=std::size_t(std::clamp(end/spacing,0.f,float(count-1)));
            int previous_bin[2]{-1,-1},previous_col[2]{-1,-1};
            for(auto i=first;i<=last;++i) {
                // The first bin can overlap the view even if it starts offscreen.
                const float start=float(i)*spacing;
                if(start>end || start+spacing<=begin) continue;
                const float d=std::max(begin,start);
                auto col=std::min(unsigned((d-begin)/(end-begin)*columns),columns-1);
                const auto pedal=ext?std::nullopt:r.bin(lap,i);
                if(!ext && !pedal) continue;
                for(unsigned channel=0;channel<2;++channel) {
                    float lo,hi;unsigned link;
                    if(ext) {
                        auto b=r.extra(lap,unsigned(channel?channel1:channel0),unsigned(i));
                        if(!b) continue;
                        hi=b->hi;lo=(channel?channel1:channel0)==0?hi:b->lo;link=b->link;
                    } else {
                        lo=channel?pedal->brake_min:pedal->throttle_min;
                        hi=channel?pedal->brake_max:pedal->throttle_max;
                        link=pedal->link;
                    }
                    bool joined=previous_bin[channel]>=0 && (link>>1)==unsigned(previous_bin[channel]+1);
                    series[selection*2+channel][col].include(lo,hi,joined?previous_col[channel]:-1);
                    previous_bin[channel]=int(i);previous_col[channel]=int(col);
                    if(ext) {
                        if(!have[channel]) {
                            bool height=(channel?channel1:channel0)>=12 && (channel?channel1:channel0)<14;
                            low[channel]=height?lo:std::min(0.f,lo);high[channel]=height?hi:std::max(0.f,hi);have[channel]=true;
                        }
                        else {low[channel]=std::min(low[channel],lo);high[channel]=std::max(high[channel],hi);}
                    }
                }
            }
        }
        for(unsigned c=0;c<2;++c) {
            if(ext && (c?channel1:channel0)==1) {low[c]=-1;high[c]=8;}
            if(ext && (c?channel1:channel0)==int(native_soc)) {low[c]=0;high[c]=100;}
            else if(ext && (c?channel1:channel0)>=12 && (c?channel1:channel0)<14 && have[c]) {
                float magnitude=std::max(std::abs(low[c]),std::abs(high[c]));
                float margin=std::max({.0001f,magnitude*.00001f,(high[c]-low[c])*.1f});
                low[c]-=margin;high[c]+=margin;
            } else if(high[c]-low[c]<.001f) high[c]=low[c]+1;
        }
    }
};
}
