#pragma once
#include "core/multi_review.hpp"
#include <tuple>

namespace input_trace::review {
struct TeamShades {unsigned dark,light;};

// EA UDP 2025 team IDs, including the 2024 variants. Keep the darker
// swatches legible as small text and reserve white and grey for map states.
inline unsigned team_id(unsigned id) {if(id>=476 && id<=484) return id-476;
    return id>=185 && id<=194?id-185:id;}
inline constexpr TeamShades team_shades[]={
    {0x00b1a9ff,0x68fff4ff}, // Mercedes
    {0xff4351ff,0xffa2a8ff}, // Ferrari
    {0x5086ffff,0x99bdffff}, // Red Bull
    {0x139eccff,0x70deffff}, // Williams
    {0x129f69ff,0x55e7a7ff}, // Aston Martin
    {0xe35ba9ff,0xffb3e5ff}, // Alpine
    {0x907bf4ff,0xc8beffff}, // Racing Bulls
    {0xa29995ff,0xe0dad7ff}, // Haas
    {0xf47b06ff,0xffc576ff}, // McLaren
    {0x66a828ff,0xb1f95eff}, // Sauber
};

inline constexpr TeamShades fallback_shades{0xc9971aff,0xffe576ff};
inline TeamShades livery_shades(const Participant& p) {
    if(!p.colour_count) return fallback_shades;
    // Prefer a coloured accent over black or white paint. Blend towards
    // black/white to keep both shades visible, even for very dark liveries.
    auto chroma=[](Participant::RGB c) {
        return std::max({c.r,c.g,c.b})-std::min({c.r,c.g,c.b});
    };
    auto c=p.livery[0];
    for(unsigned i=1;i<p.colour_count;++i)
        if(chroma(p.livery[i])>chroma(c)) c=p.livery[i];
    const unsigned luma=(3u*c.r+6u*c.g+c.b)/10;
    auto shade=[&](unsigned target) {
        auto channel=[&](unsigned v) {
            return luma>=target?v*target/luma:255-(255-v)*(255-target)/(255-luma);
        };
        return channel(c.r)<<24 | channel(c.g)<<16 | channel(c.b)<<8 | 255u;
    };
    return {shade(145),shade(211)};
}

struct DominanceColours {
    unsigned driver[field_size]{},order[field_size]{},count{};
    unsigned mate[field_size]{};
    explicit DominanceColours(const MultiRecorder& r) {
        // Include both teammates even if one has no valid laps or wins.
        for(unsigned i=0;i<field_size;++i) {
            mate[i]=i;
            if(r.participant(i).active) order[count++]=i;
        }
        auto key=[&](unsigned i) {
            const auto& p=r.participant(i);
            return std::tuple{team_id(p.team),p.number,i};
        };
        std::sort(order,order+count,[&](unsigned a,unsigned b){return key(a)<key(b);});
        for(unsigned first=0;first<count;) {
            const auto id=team_id(r.participant(order[first]).team);
            unsigned end=first+1,source=order[first];
            while(end<count && team_id(r.participant(order[end]).team)==id) {
                if(!r.participant(source).colour_count) source=order[end];
                ++end;
            }
            auto pair=id<std::size(team_shades)?team_shades[id]:livery_shades(r.participant(source));
            if(id==485) pair={0xe4432bff,0xff9386ff}; // Audi
            if(id==486) pair={0x98a2b3ff,0xe1ecffff}; // Cadillac
            for(unsigned i=first;i<end;++i) driver[order[i]]=(i-first)%2?pair.light:pair.dark;
            if(end-first==2) {
                mate[order[first]]=order[first+1];
                mate[order[first+1]]=order[first];
            }
            first=end;
        }
    }
};
}
