#pragma once
#include "lap_review.hpp"
#include "circuit.hpp"
#include <cstdlib>
#include <cstdio>
#include <cstring>
#include <type_traits>
#include <memory>

namespace input_trace::review {
struct Participant {
    bool active{},ai{},public_{};
    unsigned driver{},network{},team{},number{};
    char name[33]{};
    // Cosmetic changes must not invalidate recorded laps or selections.
    struct RGB {unsigned char r,g,b;};
    std::array<RGB,4> livery{};
    unsigned colour_count{};
    bool same_identity(const Participant& p) const {
        return active==p.active && ai==p.ai && driver==p.driver && network==p.network &&
               team==p.team && number==p.number && std::strcmp(name,p.name)==0;
    }
};
constexpr unsigned field_size=season.cars;
// 2026 widens three IDs before the name. The rest is unchanged.
inline bool decode_participants(std::span<const unsigned char> p,
                                std::array<Participant,field_size>& out) {
    const auto& layout=layout_of(p);
    if(p[29]>layout.cars) return false;
    const bool wide=layout.format==2026;
    out={};
    for(unsigned i=0;i<p[29];++i) {
        const auto* ids=p.data()+30+layout.participant*i;
        const auto* c=ids+(wide?3:0);
        if(ids[0]>1 || c[39]>1 || c[40]>1 || c[44]>4) return false;
        auto& d=out[i];d.active=true;d.ai=ids[0]!=0;d.public_=c[39]!=0;
        d.driver=wide?u16(ids+1):ids[1];d.network=wide?u16(ids+3):ids[2];
        d.team=wide?u16(ids+5):ids[3];d.number=c[5];
        d.colour_count=c[44];
        for(unsigned j=0;j<d.colour_count;++j)
            d.livery[j]={c[45+3*j],c[46+3*j],c[47+3*j]};
        // Bound untrusted labels and remove controls. The SDK's default font is ASCII.
        unsigned n=0;
        for(;n<32 && c[7+n];++n) d.name[n]=c[7+n]>=32 && c[7+n]<127?char(c[7+n]):'?';
        d.name[n]=0;
        if(!n) std::snprintf(d.name,sizeof d.name,"Car %u",i+1);
    }
    return true;
}
// Reserve zero-backed storage at load. Each session partitions it into
// distance-sized, independent driver slices, with one extra slot per active lap.
constexpr std::size_t telemetry_budget=192u*1024*1024;
// Leave room for per-driver metadata, allocator rounding and split arenas.
constexpr std::size_t history_budget=189u*1024*1024;
struct TrackHistory {
    unsigned cars, pedals, extended, slots;
    constexpr explicit TrackHistory(unsigned length,unsigned grid=standard.cars)
        : cars(grid),pedals((length+1)/2),extended((length+15)/16),
          slots(unsigned(std::min<std::size_t>(race_lap_limit+1,
              history_budget/(cars*block_count(pedals)*sizeof(PedalBlock)+
                  (extra_channels+(cars-1)*opponent_channels)*block_count(extended)*sizeof(ExtraBlock))))) {}
    constexpr std::size_t pedal_blocks() const {return std::size_t(cars)*block_count(pedals)*slots;}
    constexpr std::size_t extra_blocks() const {
        return std::size_t(extra_channels+(cars-1)*opponent_channels)*block_count(extended)*slots;
    }
};
constexpr auto history_backing=[] {
    std::array<std::size_t,2> sizes{};
    // The rounded block counts can only change at a 64 m boundary.
    for(unsigned grid:{standard.cars,season.cars}) for(unsigned length=1;length<=2*bins_per_lap;length+=2*block_width) {
        const TrackHistory layout(length,grid);
        sizes[0]=std::max(sizes[0],layout.pedal_blocks());
        sizes[1]=std::max(sizes[1],layout.extra_blocks());
    }
    return sizes;
}();

struct TrackKey {
    std::uint64_t uid{};
    unsigned frame{},player{},id{};
    char key[64]{};
    bool matches(const Pedals& h) const {
        return id && h.session==uid && h.player==player && h.frame==frame;
    }
    static TrackKey read(std::span<const unsigned char> p,const Pedals& h) {
        TrackKey t{h.session,h.frame,h.player,u32(p.data()+29)};
        if(t.id<256) return {};
        for(unsigned i=0;i<sizeof t.key;++i) {
            auto c=p[34+i];
            if(!c) {
                const char* slash=std::strchr(t.key,'/');
                return slash && slash!=t.key && slash[1]?t:TrackKey{};
            }
            if(c<32 || c>126) return {};
            t.key[i]=char(c);
        }
        return {};
    }
};

class MultiRecorder {
    static void* zero_allocate(std::size_t bytes) {return std::calloc(1,bytes);}
    template<class T>
    static T* init_array(void* zeroed,std::size_t size) {
        // Start the lifetime of trivial bins without writing over zero pages.
        static_assert(std::is_trivially_default_constructible_v<T>);
        return zeroed?::new(zeroed) T[size]:nullptr;
    }
public:
    using Allocate=void* (*)(std::size_t);
    using Release=void (*)(void*);
    // The allocator returns aligned, zero-backed storage or nullptr.
    bool initialize(Allocate allocate=zero_allocate,Release release=std::free) {
        if(available()) return true;
        std::unique_ptr<PedalBlock,Release> pedals(
            init_array<PedalBlock>(allocate(history_backing[0]*sizeof(PedalBlock)),history_backing[0]),release);
        if(!pedals) return false;
        std::unique_ptr<ExtraBlock,Release> extra(
            init_array<ExtraBlock>(allocate(history_backing[1]*sizeof(ExtraBlock)),history_backing[1]),release);
        if(!extra) return false;
        pool_=std::move(pedals);extra_=std::move(extra);
        return true;
    }
    void reset() {
        for(auto& r:cars_) r.reset();
        line_={};track_key_={};pending_track_={};
        roster_={};present_={};roster_seen_=false;session_=false;opponents_fresh_=false;
        identity_known_={};length_=0;sectors_={};capacity_=0;active_storage_=0;
        ++generation_;
    }
    void transport_gap() {line_.gap();for(auto& r:cars_) r.transport_gap();}
    void set_recording(bool on) {
        if(recording()==on) return;
        line_.gap();
        for(auto& r:cars_) r.set_recording(on);
    }
    bool available() const {return bool(pool_) && bool(extra_);}
    bool recording() const {return local().recording();}
    bool session_ready() const {return session_;}
    unsigned format() const {return session_?format_:0;}
    unsigned sessions() const {return sessions_;}
    unsigned rejected() const {return rejected_;}
    unsigned received() const {return received_;}
    const TrackKey& track_key() const {return track_key_;}
    bool fresh_lap(double now) const {return local().fresh_lap(now);}
    bool charge(unsigned lap,float distance,float percent,double now,float& udp_kj) {
        return session_ && cars_[player_].receive_charge(lap,distance,percent,now,udp_kj);
    }
    bool garage(double now) const {return local().garage(now);}
    bool on_track(double now) const {return local().on_track(now);}
    bool steering(double now,float& value) const {return local().steering(now,value);}
    const Participant& participant(unsigned car) const {return roster_[car];}
    const Circuit* circuit() const {return session_?circuit_for(track_,length_):nullptr;}
    const RacingLine& racing_line() const {return line_;}
    std::size_t occupied_bytes() const {
        std::size_t bytes=0;
        for(unsigned i=0;i<field_size;++i)
            bytes+=cars_[i].occupied_bytes(i==player_?extra_channels:opponent_channels);
        return bytes;
    }
    float length() const {return length_;}
    float sector(unsigned i) const {return i<2?sectors_[i]:0;}
    unsigned generation() const {return generation_;}
    unsigned player_index() const {return player_;}
    const Recorder& driver(unsigned i) const {return cars_[i<field_size?i:player_];}
    unsigned driver_count() const {
        unsigned n=0;for(unsigned i=0;i<field_size;++i) if(i==player_ || roster_[i].active) ++n;
        return n;
    }
    unsigned driver_index(unsigned ordinal) const {
        for(unsigned i=0;i<field_size;++i) if(i==player_ || roster_[i].active) {
            if(!ordinal) return i;
            --ordinal;
        }
        return player_;
    }
    const char* driver_name(unsigned i) const {
        return i<field_size && roster_[i].active?roster_[i].name:i==player_?"Player":"Unknown";
    }
    const char* driver_hint(unsigned i,int page) const {
        if(i>=field_size) return "Unknown driver.";
        if(i==player_) return "";
        if(page>=3) return "Player-only channel: unavailable for this car.";
        if(!roster_seen_ || !opponents_fresh_) return "Participant data stale: recording suspended.";
        if(page==2 && !roster_[i].public_) return "ERS restricted: unavailable for this car.";
        return "";
    }
    bool metadata_limit() const {
        for(const auto& r:cars_) if(r.metadata_limit()) return true;
        return false;
    }
    unsigned detailed_lap_capacity() const {return capacity_;}
    std::size_t active_storage_bytes() const {return active_storage_;}
    static constexpr std::size_t storage_bytes() {
        return history_backing[0]*sizeof(PedalBlock)+history_backing[1]*sizeof(ExtraBlock);
    }
    void accept(std::span<const unsigned char> p,double wall,Feed* hud=nullptr) {
        Pedals h{};
        if(!std::isfinite(wall) || !decode_review_header(p,h)) {
            if(p.size()>6 && (p[6]==6 || p[6]==1)) ++rejected_;
            return;
        }
        const auto& layout=layout_of(p);
        // Packet 200 can arrive either side of its companion Session.
        // Never let a track hint create a session or replace its identity.
        if(p[6]==200) {
            auto key=TrackKey::read(p,h);
            if(!key.id || retired_.contains(h.session)) return;
            if(session_ && h.session==uid_ && h.player==player_ && h.frame==session_frame_) {
                if(format_==2025 && track_>=64 && !track_key_.id) track_key_=key;
            } else pending_track_=key;
            return;
        }
        if(p[6]==1) {
            const unsigned len=unsigned(p[33])|unsigned(p[34])<<8;
            if(len<100 || len>bins_per_lap*2 || p[44]!=0 || p[154]!=0) {++rejected_;return;}
            if(retired_.contains(h.session)) {++rejected_;return;}
            if(session_ && h.session==uid_ && !newer(h.frame,session_frame_)) return;
            // Keep the previous UID across a lifecycle reset until the next
            // Session identifies whether this is a restart or a different race.
            if(uid_ && h.session!=*uid_) retired_.add(*uid_);
            const auto hint=pending_track_;
            if(session_ && (format_!=layout.format || h.session!=uid_ || h.player!=player_ || p[36]!=track_ || len!=length_))
                reset();
            if(!session_) {
                first_session_frame_=h.frame;
                for(auto& car:cars_) car.length_=float(len);
                configure_history(len,h.player,layout.cars);
                if(hud) hud->begin_session();
                ++sessions_;
                format_=layout.format;
                ++generation_;
            }
            session_=true;uid_=h.session;player_=h.player;track_=p[36];length_=len;session_frame_=h.frame;
            if(format_==2025 && track_>=64 && !track_key_.id && hint.matches(h))
                track_key_=hint;
            const float s2=f32(p.data()+745),s3=f32(p.data()+749);
            sectors_={};
            if(s2>0 && s3>s2 && s3<len) sectors_={s2,s3};
            return;
        }
        if(!session_ || format_!=layout.format || h.player!=player_ || h.session!=uid_ ||
           newer(first_session_frame_,h.frame)) {++rejected_;return;}
        // Only a validated Session selects the HUD source. Delayed pedals
        // cannot switch the HUD independently of the lap recorder.
        if(hud && p[6]==6) {
            if(hud->accept_telemetry(p,h,wall)) ++received_;
            else ++rejected_;
        }
        if(available() && recording() && (p[6]==0 || p[6]==2)) line_.accept(p,h,length_);
        if(p[6]==0) return;
        if(p[6]==4) {
            std::array<Participant,field_size> next{};
            if(!decode_participants(p,next) ||
               (roster_seen_ && !newer(h.frame,roster_frame_))) return;
            bool changed=!roster_seen_;
            for(unsigned i=0;i<field_size;++i) {
                // Never join two occupants of the same car slot or retain private ERS.
                const bool returning=next[i].active && !present_[i];
                if(next[i].active && roster_[i].active &&
                   (!next[i].same_identity(roster_[i]) || (i!=player_ && next[i].public_!=roster_[i].public_))) {
                    cars_[i].reset();changed=true;identity_known_[i]=true;identity_frame_[i]=h.frame;
                }
                if(i!=player_ && present_[i] && !next[i].active) cars_[i].gap();
                if(i!=player_ && returning) {
                    identity_known_[i]=true;identity_frame_[i]=h.frame;
                    changed|=!roster_[i].active;
                }
                present_[i]=next[i].active;
                if(next[i].active) roster_[i]=next[i];
            }
            roster_seen_=true;roster_frame_=h.frame;roster_wall_=wall;opponents_fresh_=true;
            if(changed) ++generation_;
            return;
        }
        // Race-end updates apply to previously identified cars even after
        // periodic participant updates stop. Session History targets one car.
        if(p[6]==8) {
            for(unsigned i=0;i<field_size;++i) if(i==player_ || roster_[i].active) dispatch(i,p,wall,h);
            return;
        }
        if(p[6]==11) {
            if(p[29]<layout.cars && (p[29]==player_ || roster_[p[29]].active))
                dispatch(p[29],p,wall,h);
            return;
        }
        const bool fresh=roster_seen_ && wall>=roster_wall_ && wall-roster_wall_<=10;
        if(!fresh && opponents_fresh_) for(unsigned i=0;i<field_size;++i) if(i!=player_) cars_[i].gap();
        opponents_fresh_=fresh;
        dispatch(player_,p,wall,h);
        if(!fresh || p[6]==13) return;
        for(unsigned i=0;i<field_size;++i) if(i!=player_ && present_[i]) {
            if(p[6]==7 && !roster_[i].public_) continue;
            dispatch(i,p,wall,h);
        }
    }
private:
    void configure_history(unsigned length,unsigned player,unsigned grid) {
        if(!available()) return;
        const TrackHistory layout(length,grid);
        capacity_=layout.slots-1;
        active_storage_=layout.pedal_blocks()*sizeof(PedalBlock)+layout.extra_blocks()*sizeof(ExtraBlock);
        auto* pedals=pool_.get();
        auto* extra=extra_.get();
        for(unsigned i=0;i<grid;++i) {
            const unsigned channels=i==player?extra_channels:opponent_channels;
            cars_[i].attach(pedals,extra,stamp_,layout.slots,channels,layout.pedals,layout.extended);
            pedals+=layout.slots*block_count(layout.pedals);
            extra+=layout.slots*channels*block_count(layout.extended);
        }
    }
    static bool newer(std::uint32_t a,std::uint32_t b) {return a!=b && std::uint32_t(a-b)<0x80000000u;}
    const Recorder& local() const {return cars_[player_];}
    void dispatch(unsigned i,std::span<const unsigned char> p,double wall,Pedals h) {
        const auto frame=h.frame;
        h.player=i;
        if(identity_known_[i] && frame!=identity_frame_[i] && !newer(frame,identity_frame_[i])) return;
        auto before=cars_[i].generation();cars_[i].accept(p,wall,h);
        if(cars_[i].generation()!=before) {
            line_.gap();
            // Per-car validation has established a real rewind. All other cars
            // must await their own target metadata, including missing/inactive cars.
            for(unsigned j=0;j<field_size;++j) if(j!=i) cars_[j].request_rewind(h);
            ++generation_;
        }
    }
    std::unique_ptr<PedalBlock,Release> pool_{nullptr,std::free};
    std::unique_ptr<ExtraBlock,Release> extra_{nullptr,std::free};
    std::array<Recorder,field_size> cars_{};
    std::array<std::uint32_t,field_size> identity_frame_{};
    std::array<bool,field_size> identity_known_{},present_{};
    std::array<Participant,field_size> roster_{};
    std::array<float,2> sectors_{};
    RacingLine line_{};
    TrackKey track_key_{},pending_track_{};
    unsigned format_{},sessions_{},received_{},rejected_{};
    RetiredSessions retired_;
    std::optional<std::uint64_t> uid_;
    std::uint32_t session_frame_{},first_session_frame_{},roster_frame_{};
    std::size_t active_storage_{};
    unsigned player_{},generation_{},track_{},length_{},stamp_{},capacity_{};
    double roster_wall_{};
    bool session_{},roster_seen_{},opponents_fresh_{};
};
static_assert(MultiRecorder::storage_bytes()+sizeof(MultiRecorder)<telemetry_budget);
}
