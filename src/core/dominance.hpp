#pragma once
#include "multi_review.hpp"

namespace input_trace::review {
enum class Mode { Time, Speed, Energy, Field };
struct Segment {
    float ms=-1,energy=-1,entry=-1,minimum=-1,exit=-1;
    // Compare and subtract in display units: ms, tenths of km/h or kJ.
    // A sub-unit gap must not produce a winner with a displayed zero margin.
    double units(Mode mode,float metres) const {
        if(mode==Mode::Energy) return energy<0?-1:std::round(energy*1000.);
        if(mode==Mode::Speed && ms>0) return std::round(metres*36000./ms);
        return std::round(ms);
    }
};
inline const Lap* selected_lap(const Recorder& r,int index) {
    if(index<0 || std::size_t(index)>=r.size() || r.lap(index).limited) return nullptr;
    return &r.lap(index);
}
// Half-open block interval [first,end). Require every link inside each
// measurement. A gap in ERS must not suppress an independently valid time.
inline Segment measure(const Recorder& r,const Lap* lap,unsigned first,unsigned end,bool clocks_only=false) {
    Segment result;
    if(!lap || end<=first) return result;
    float start=0,prev=0,initial=0,last=0,minimum=601;
    bool timing=first!=0 || lap->start_clock,energy=true,speed=true;
    if(first) {
        auto t=r.elapsed(*lap,first-1);
        if(t) start=prev=t->hi; else timing=false;
    }
    for(unsigned i=first;i<end;++i) {
        if(timing) {
            auto t=r.elapsed(*lap,i);
            if(!t || unsigned(t->link>>1)!=i || t->hi<=prev) timing=false;
            else prev=t->hi;
        }
        if(clocks_only) {
            if(!timing) break;
            continue;
        }
        if(speed) {
            auto v=r.extra(*lap,0,i);
            if(!v || (i>first && unsigned(v->link>>1)!=i)) speed=false;
            else {
                if(i==first) result.entry=v->hi;
                minimum=std::min(minimum,v->lo);
                result.exit=v->hi;
            }
        }
        if(energy) {
            auto e=r.extra(*lap,3,i);
            if(!e || (i>first && (unsigned(e->link>>1)!=i || e->lo<last))) energy=false;
            else {
                if(i==first) initial=e->lo;
                last=e->hi;
            }
        }
    }
    if(timing) result.ms=prev-start;
    if(!clocks_only && energy) result.energy=last-initial;
    if(!clocks_only && speed) result.minimum=minimum;
    else result.entry=result.exit=-1;
    return result;
}
struct Comparison {
    Segment x,y;
    int winner=-1; // -1 missing, -2 tie, 0/1 X/Y, or field car index
    float best=-1,runner=-1;
    unsigned lap{},entries{};
    void consider(float ms,unsigned car,unsigned number) {
        if(ms<=0) return;
        ms=std::round(ms);
        ++entries;
        if(best<0 || ms<best) {
            runner=best;best=ms;winner=int(car);lap=number;
        } else if(runner<0 || ms<runner) runner=ms;
        if(runner>=0 && std::round(best)==std::round(runner)) winner=-2;
    }
};
struct Dominance {
    struct Key {
        unsigned generation,xd,yd;
        int x,y;
        Mode mode;
        unsigned count;
        std::array<unsigned,field_size> sizes{},revisions{};
        bool operator==(const Key&) const = default;
    };
    std::optional<Key> key;
    Comparison sections[96]{};
    struct Best {float ms{};unsigned lap{};};
    Best fastest[field_size][96]{};
    std::uint32_t dirty{};
    unsigned bounds[97]{},count{},field_car{};
    unsigned wins[field_size]{};
    float length{};
    float distance(unsigned i) const {return std::min(length,16.f*bounds[i]);}
    bool pending() const {return dirty!=0;}
    // Recompute only changed cars. A new finish elsewhere must not restart
    // the scan, nor should the X/Y selectors invalidate the whole field.
    bool update_field(const MultiRecorder& r,bool reset) {
        for(unsigned car=0;car<field_size;++car) {
            const auto& d=r.driver(car);
            if(reset || key->sizes[car]!=d.size() || key->revisions[car]!=d.results_revision()) {
                key->sizes[car]=unsigned(d.size());
                key->revisions[car]=d.results_revision();
                if(d.size()) dirty|=1u<<car;
                else dirty&=~(1u<<car);
            }
        }
        if(!dirty) return reset;
        while(!(dirty & (1u<<field_car))) field_car=(field_car+1)%field_size;
        unsigned car=field_car;
        field_car=(field_car+1)%field_size;
        dirty&=~(1u<<car);
        auto& d=r.driver(car);
        auto& row=fastest[car];
        std::fill_n(row,count,Best{});
        for(std::size_t j=0;j<d.size();++j) {
            const auto& lap=d.lap(j);
            if(lap.invalid || lap.limited || lap.out || lap.in || !lap.time_ms) continue;
            for(unsigned i=0;i<count;++i) {
                float ms=measure(d,&lap,bounds[i],bounds[i+1],true).ms;
                if(ms>0 && (!row[i].lap || ms<row[i].ms)) row[i]={ms,lap.number};
            }
        }
        if(!pending()) {
            std::fill_n(wins,field_size,0u);
            for(unsigned i=0;i<count;++i) {
                auto& q=sections[i];q={};
                for(unsigned c=0;c<field_size;++c) if(key->sizes[c]) {
                    const auto& best=fastest[c][i];
                    q.consider(best.ms,c,best.lap);
                }
                if(q.entries<2) q.winner=-1;
                if(q.winner>=0) ++wins[q.winner];
            }
        }
        return true;
    }
    bool update(const MultiRecorder& r,unsigned xd,int x,unsigned yd,int y,Mode mode,unsigned requested) {
        const unsigned bins=unsigned(std::ceil(r.length()/16));
        const unsigned n=std::min({bins,requested,96u});
        const bool field=mode==Mode::Field;
        if(field && key && key->mode==mode && key->generation==r.generation() && count==n && n)
            return update_field(r,false);
        Key view{r.generation(),xd,yd,x,y,mode,n};
        if(!field) for(auto car:{xd,yd}) {
            auto& d=r.driver(car);
            view.sizes[car]=unsigned(d.size());view.revisions[car]=d.results_revision();
        }
        const bool rebuild=view!=key;
        if(rebuild) {
            key=view;count=n;length=r.length();field_car=dirty=0;
            std::fill_n(wins,field_size,0u);
            if(!count) return true;
            for(unsigned i=0;i<=count;++i) bounds[i]=(bins*i+count/2)/count;
            if(field) {
                std::fill_n(sections,count,Comparison{});
                return update_field(r,true);
            }
            const auto& a=r.driver(xd);const auto& b=r.driver(yd);
            const auto* lx=selected_lap(a,x);
            const auto* ly=selected_lap(b,y);
            for(unsigned i=0;i<count;++i) {
                auto& q=sections[i];q={};
                q.x=measure(a,lx,bounds[i],bounds[i+1]);
                q.y=measure(b,ly,bounds[i],bounds[i+1]);
                float metres=distance(i+1)-distance(i);
                double vx=q.x.units(mode,metres),vy=q.y.units(mode,metres);
                if(vx<0 || vy<0) continue;
                double delta=vx-vy;
                if(mode==Mode::Time) delta=-delta;
                q.winner=delta==0?-2:delta>0?0:1;
                if(q.winner>=0) ++wins[q.winner];
            }
        }
        return rebuild;
    }
};
}
