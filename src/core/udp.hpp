#pragma once
#include "trace.hpp"
#include <algorithm>
#include <bit>
#include <span>
namespace input_trace {
inline unsigned u16(const unsigned char* p) { return unsigned(p[0]) | unsigned(p[1])<<8; }
inline std::uint32_t u32(const unsigned char* p) {
    return std::uint32_t(p[0]) | std::uint32_t(p[1])<<8 | std::uint32_t(p[2])<<16 | std::uint32_t(p[3])<<24;
}
inline float f32(const unsigned char* p) { return std::bit_cast<float>(u32(p)); }
struct Pedals {
    std::uint64_t session;
    std::uint32_t frame;
    unsigned player;
    double time;
    float throttle, brake;
};
// EA F1 25 and 2026 Season Pack, packet version 1. The wire format,
// not the season of the cars being driven, determines every array stride.
struct PacketLayout {
    unsigned format,cars,motion,telemetry,status,participant;
    unsigned sizes[14];
};
constexpr PacketLayout standard{2025,22,60,60,55,57,{1349,753,1285,0,1284,0,1352,1239,1042,0,0,1460,0,273}};
constexpr PacketLayout season{2026,24,54,59,59,60,{1325,926,1399,0,1470,0,1448,1445,1134,0,0,1460,0,273}};
inline const PacketLayout& layout_of(std::span<const unsigned char> p) {
    return u16(p.data())==2026?season:standard;
}
inline bool decode_review_header(std::span<const unsigned char> p, Pedals& out) {
    if(p.size()<29 || p[5]!=1 || p[28]!=255) return false;
    const auto& layout=layout_of(p);
    if(u16(p.data())!=layout.format || (p[2]!=25 && p[2]!=26) || p[27]>=layout.cars) return false;
    if(p[6]==200) {
        if(layout.format!=2025 || p.size()!=98) return false;
    } else if(p[6]>=std::size(layout.sizes) || p.size()!=layout.sizes[p[6]]) return false;
    const float t=f32(p.data()+15);
    if(!std::isfinite(t) || t<0) return false;
    out={std::uint64_t(u32(p.data()+7)) | std::uint64_t(u32(p.data()+11))<<32,
         u32(p.data()+23), p[27], t, 0, 0};
    return true;
}
inline bool decode_header(std::span<const unsigned char> p, Pedals& out) {
    return p.size()>=29 && p[6]==6 && decode_review_header(p,out);
}
// Header validation guarantees the stride and offsets used here.
inline bool decode_pedals(std::span<const unsigned char> p, Pedals& out) {
    const auto* car=p.data()+29+layout_of(p).telemetry*out.player;
    out.throttle=f32(car+2); out.brake=f32(car+10);
    return std::isfinite(out.throttle) && std::isfinite(out.brake) &&
           out.throttle>=0 && out.throttle<=1 && out.brake>=0 && out.brake<=1;
}
inline bool decode(std::span<const unsigned char> p, Pedals& out) {
    return decode_header(p,out) && decode_pedals(p,out);
}
// Session IDs are opaque, including zero. Only populated slots participate.
class RetiredSessions {
public:
    bool contains(std::uint64_t uid) const {
        const auto end=ids_.begin()+count_;
        return std::find(ids_.begin(),end,uid)!=end;
    }
    void add(std::uint64_t uid) {
        ids_[next_]=uid;
        next_=(next_+1)%ids_.size();
        count_=std::min(count_+1,ids_.size());
    }
private:
    std::array<std::uint64_t,64> ids_{};
    std::size_t next_{},count_{};
};
class Feed {
public:
    Trace<> trace;
    bool accept(std::span<const unsigned char> bytes, double wall) {
        Pedals next{};
        return decode_header(bytes,next) && accept_telemetry(bytes,next,wall);
    }
    // The shared router validates the packet header once for both consumers.
    bool accept_telemetry(std::span<const unsigned char> bytes,Pedals next,double wall) {
        if(!std::isfinite(wall) || trace.state()==State::paused) return false;
        // Validate once, before committing any identity or ordering state.
        // Only a newer packet for the established player can signal a gap.
        if(!decode_pedals(bytes,next)) {
            if(have_ && next.session==session_ && next.player==player_ &&
               next.frame!=frame_ && std::uint32_t(next.frame-frame_)<0x80000000u)
                trace.unavailable();
            return false;
        }
        if(retired_.contains(next.session)) return false;
        if(have_ && next.session==session_ &&
           (next.frame==frame_ || std::uint32_t(next.frame-frame_)>=0x80000000u)) return false;
        if(have_ && next.session!=session_) { retired_.add(session_); }
        if(!have_ || next.session!=session_ || next.player!=player_) {
            trace.clear(); have_=false;
        }
        // Overall frame counter does not rewind during flashbacks. Drop old or
        // duplicate datagrams; unsigned arithmetic also handles counter wrap.
        session_=next.session; player_=next.player; frame_=next.frame; have_=true;
        if(have_ && wall-last_>.5) trace.unavailable();
        if(trace.append(next.time,next.throttle,next.brake)) { last_=wall; return true; }
        return false;
    }
    void tick(double wall) { if(have_ && trace.state()!=State::paused && wall-last_>.5) trace.unavailable(); }
    // Keep source identity and ordering across lifecycle resets. A restart with
    // the same UID can rewind time while its overall frame continues forward.
    void clear() { trace.clear(); }
    // Called only for an accepted Session boundary. The recorder has already
    // rejected retired UIDs, even those for which no pedals ever arrived.
    void begin_session() { clear(); have_=false; retired_={}; }
private:
    RetiredSessions retired_;
    bool have_{};
    std::uint64_t session_{};
    unsigned player_{};
    std::uint32_t frame_{};
    double last_{};
};
}
