#pragma once
#include <swofty_api.h>
#include "core/multi_review.hpp"

namespace input_trace::review {
// Use the version 1 prefix of SwoftyCoreLive. These snapshots have a
// different clock from UDP. Never use one to fill a missing UDP packet.
struct LiveCharge {
    std::uint64_t sequence{};
    unsigned session{},samples{},pairs{};
    double total_error_kj{};
    bool seen{};
    void read(const SwoftyLive* live,MultiRecorder& recorder,double now) {
        if(session!=recorder.sessions()) {*this={};session=recorder.sessions();}
        if(!live || live->version<1 || !live->seq || !live->session || !live->car ||
           !recorder.recording() || !recorder.on_track(now)) return;
        std::uint64_t before{},after{};
        SwoftyLiveSession s{};
        SwoftyLiveCar c{};
        if(live->seq(&before)!=SWOFTY_ASSET_OK || (seen && before==sequence) ||
           live->session(&s)!=SWOFTY_ASSET_OK || s.size<sizeof s ||
           !(s.have&SWOFTY_LIVE_SHAVE_PLAYER) || s.player<0 || s.player>=SWOFTY_LIVE_MAX_CARS)
            return;
        if(!(s.have&SWOFTY_LIVE_SHAVE_TRACK_LENGTH) || !std::isfinite(s.track_length_m) ||
           std::abs(s.track_length_m-recorder.length())>10) return;
        if(live->car(unsigned(s.player),&c)!=SWOFTY_ASSET_OK ||
           live->seq(&after)!=SWOFTY_ASSET_OK || before!=after) return;
        sequence=before;seen=true;
        constexpr auto required=SWOFTY_LIVE_HAVE_ERS_STORE|SWOFTY_LIVE_HAVE_PROGRESS;
        if(c.size<sizeof c || c.vehicle!=unsigned(s.player) || !(c.flags&SWOFTY_LIVE_CAR_PLAYER) ||
           (c.have&required)!=required || c.lap<0 || c.lap>=255 ||
           !std::isfinite(c.ers_store) || !std::isfinite(c.ers_capacity) ||
           c.ers_capacity<=0 || c.ers_capacity>1.e8f || c.ers_store<0 || c.ers_store>c.ers_capacity)
            return;
        float udp_kj=-1;
        if(!recorder.charge(unsigned(c.lap)+1,c.lap_m,100.f*(c.ers_store/c.ers_capacity),now,udp_kj)) return;
        ++samples;
        if(udp_kj>=0) {
            ++pairs;
            total_error_kj+=std::abs(udp_kj-c.ers_store/1000.f);
        }
    }
};
}
