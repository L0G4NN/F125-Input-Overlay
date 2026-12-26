#pragma once
#include "udp.hpp"
#include "bin_block.hpp"
#include <algorithm>
namespace input_trace::review {
constexpr unsigned store_mj=14, native_soc=15, extra_channels=16, extra_bins=1024;
constexpr unsigned opponent_channels=5; // speed/gear, power, deployed, stored, timing
struct ExtraExtrema {
    float lo,hi;
    void include(ExtraExtrema sample) {
        lo=std::min(lo,sample.lo);hi=std::max(hi,sample.hi);
    }
};
using ExtraBlock = BinBlock<ExtraExtrema>;
static_assert(sizeof(ExtraBlock)==328 && 2*extra_bins<=UINT16_MAX);
struct ExtraPacket { double time{}; float values[extra_channels]{}; unsigned group{}; float steering{}; bool steering_valid{}; };
// Both formats use packed little-endian fields. Read each value without unaligned casts.
inline bool decode_extra_values(std::span<const unsigned char> p,unsigned car,ExtraPacket& out) {
    if(p[6]==6) {
        auto c=p.data()+29+layout_of(p).telemetry*car;
        out.values[0]=float(unsigned(c[0])|unsigned(c[1])<<8);
        out.values[1]=float(std::bit_cast<std::int8_t>(c[15]));
        if(out.values[0]>600 || out.values[1]<-1 || out.values[1]>8) return false;
        out.group=0;
    } else if(p[6]==7) {
        auto c=p.data()+29+layout_of(p).status*car;
        out.values[2]=f32(c+33)/1000.f; // MGU-K power W -> kW
        out.values[store_mj]=f32(c+37)/1000000.f;
        out.values[3]=f32(c+layout_of(p).status-5)/1000000.f; // cumulative deployed energy J -> MJ
        if(!std::isfinite(out.values[2]) || std::abs(out.values[2])>1000 ||
           !std::isfinite(out.values[3]) || out.values[3]<0 || out.values[3]>100) return false;
        out.group=1;
    } else if(p[6]==13) {
        for(unsigned i=0;i<4;++i) {
            out.values[4+i]=f32(p.data()+93+4*i); // signed slip ratio
            out.values[8+i]=f32(p.data()+109+4*i);
        }
        out.values[12]=f32(p.data()+217); // preserve raw height units: EA field comment gives no unit
        out.values[13]=f32(p.data()+221);
        for(unsigned i=4;i<14;++i)
            if(!std::isfinite(out.values[i]) || std::abs(out.values[i])>(i<8?1000.f:i<12?360.f:10000.f)) return false;
        out.steering=f32(p.data()+197)*57.295779513f;
        out.steering_valid=std::isfinite(out.steering) && std::abs(out.steering)<=180;
        out.group=2;
    } else return false;
    return true;
}
// Extra channels use 16 m extrema bins; the existing pedals retain 2 m bins.
// Speed and gear always share packet validity and continuity. Their integer
// extrema fit losslessly in one block lane, leaving one channel for timing.
// Speed occupies 10 bits and gear + 1 occupies 4. All codes are exact floats.
struct SpeedGear {
    static float pack(float speed,float gear) { return speed*16+(gear+1); }
    static float speed(float code) { return float(unsigned(code)>>4); }
    static float gear(float code) { return float(int(unsigned(code)&15)-1); }
    void operator()(ExtraExtrema& v,ExtraExtrema sample) const {
        v.lo=pack(std::min(speed(v.lo),speed(sample.lo)),std::min(gear(v.lo),gear(sample.lo)));
        v.hi=pack(std::max(speed(v.hi),speed(sample.hi)),std::max(gear(v.hi),gear(sample.hi)));
    }
};
class ExtraStore {
    struct Meta { unsigned slot{},stamp{}; float distance{},length{}; double time{},wall{}; bool valid{}; };
    struct Pending { std::uint32_t frame{}; bool used{}; Meta meta{}; ExtraPacket packets[3]{}; double wall[3]{}; unsigned queued{}; };
    struct Previous { unsigned stamp{},bin{}; double time{}; float distance{}; bool valid{}; float deployed{}; };
public:
    void attach(ExtraBlock* bins,unsigned slots,unsigned channels,unsigned distance_bins) {
        bins_=bins;slots_=slots;channels_=channels-1;distance_bins_=distance_bins;blocks_per_channel_=block_count(distance_bins);
    }
    bool has_samples(unsigned stamp) const { return last_sample_stamp_==stamp && visible_samples_>0; }
    void gap() { for(auto& q:pending_) q.used=false; previous_={}; steering_valid_=false; store_valid_=false; }
    void truncate(unsigned slot,unsigned stamp,float distance) {
        if(!bins_ || slot>=slots_) return;
        last_sample_stamp_=stamp;
        visible_samples_=0;
        const auto first=unsigned(std::clamp(distance/16.f,0.f,float(distance_bins_)));
        for(unsigned c=0;c<channels_;++c)
            visible_samples_+=ExtraBlock::truncate(channel_blocks(slot,c),blocks_per_channel_,stamp,first);
    }
    // Completed laps are immutable so the cached review cannot miss late writes.
    void seal(unsigned stamp) {
        for(auto& q:pending_) if(q.used && q.meta.valid && q.meta.stamp<=stamp) q.used=false;
    }
    void metadata(std::uint32_t frame,unsigned slot,unsigned stamp,float distance,float length,double time,double wall) {
        auto& q=pending(frame);
        q.meta={slot,stamp,distance,length,time,wall,true};
        for(unsigned g=0;g<3;++g)
            if(q.queued & (1u<<g)) store(q.meta,q.packets[g],q.wall[g]);
        q.queued=0;
    }
    void packet(std::uint32_t frame,const ExtraPacket& p,double wall,bool record) {
        if(p.group==2) {steering_=p.steering;steering_valid_=p.steering_valid;steering_wall_=wall;}
        if(!record) return;
        auto& q=pending(frame);
        if(q.meta.valid) store(q.meta,p,wall);
        else {
            q.packets[p.group]=p; q.wall[p.group]=wall;
            q.queued |= 1u<<p.group;
        }
    }
    bool steering(double now,float& degrees) const {
        if(!std::isfinite(now) || !steering_valid_ || now<steering_wall_ || now-steering_wall_>.5) return false;
        degrees=steering_;return true;
    }
    std::optional<ExtraBlock::Sample> bin(unsigned slot,unsigned stamp,unsigned channel,unsigned index) const {
        if(!bins_ || slot>=slots_ || index>=distance_bins_ || channel>=extra_channels) return std::nullopt;
        // Keep the same first four lanes on every car. Slip, height and
        // native battery percentage are player-only.
        const unsigned stored=lane(channel);
        if(stored>=channels_) return std::nullopt;
        auto sample=channel_blocks(slot,stored)[index/block_width].read(stamp,index);
        if(sample && !stored) {
            const auto unpack=channel?SpeedGear::gear:SpeedGear::speed;
            sample->lo=unpack(sample->lo);
            sample->hi=unpack(sample->hi);
        }
        return sample;
    }
    float recent_store(unsigned stamp,double now,float distance) const {
        return store_valid_ && stamp==previous_[1].stamp && now>=store_wall_ && now-store_wall_<=.05 &&
               std::abs(distance-previous_[1].distance)<=8?store_kj_:-1;
    }
    void native(unsigned slot,unsigned stamp,float distance,float percent,double wall) {
        if(!bins_ || slot>=slots_ || lane(native_soc)>=channels_ || !std::isfinite(distance) ||
           distance<0 || distance>=distance_bins_*16.f) return;
        auto& prev=previous_[3];
        const unsigned index=unsigned(distance/16);
        const bool joined=prev.valid && prev.stamp==stamp && wall>=prev.time && wall-prev.time<=.1 &&
                          distance>=prev.distance && distance-prev.distance<=100;
        const unsigned link=joined && prev.bin<index?(prev.bin+1)<<1:0;
        if(last_sample_stamp_!=stamp) {last_sample_stamp_=stamp;visible_samples_=0;}
        auto& block=channel_blocks(slot,lane(native_soc))[index/block_width];
        visible_samples_+=block.record(stamp,index,{percent,percent},link,!joined);
        prev={stamp,index,wall,distance,true,0};
    }
private:
    static unsigned lane(unsigned c) {
        if(c==store_mj) return 3;
        if(c==native_soc) return 14;
        return c>=4?c:c?c-1:0;
    }
    ExtraBlock* channel_blocks(unsigned slot,unsigned channel) const {
        return bins_+(std::size_t(slot)*channels_+channel)*blocks_per_channel_;
    }
    Pending& pending(std::uint32_t frame) {
        auto& q=pending_[frame%pending_.size()];
        if(!q.used || q.frame!=frame) {
            q.frame=frame; q.used=true; q.meta.valid=false; q.queued=0;
        }
        return q;
    }
    void store(const Meta& m,const ExtraPacket& p,double wall) {
        if(m.distance<0 || m.distance>=m.length || std::abs(p.time-m.time)>.1 ||
           std::abs(wall-m.wall)>.1) return;
        const unsigned index=unsigned(m.distance/16);
        // A packet group validates and records all of its channels together.
        auto& prev=previous_[p.group];
        if(prev.valid && (m.stamp<prev.stamp || (m.stamp==prev.stamp && m.time<=prev.time))) return;
        const bool linked=prev.valid && prev.stamp==m.stamp && m.time-prev.time<=.1 &&
                          m.distance>=prev.distance && m.distance-prev.distance<=100;
        const unsigned link=linked && prev.bin<index?(prev.bin+1)<<1:0;
        if(last_sample_stamp_!=m.stamp) { last_sample_stamp_=m.stamp; visible_samples_=0; }
        constexpr unsigned first_channel[]{0,2,4,14};
        if(p.group==0) {
            const float code=SpeedGear::pack(p.values[0],p.values[1]);
            auto& block=channel_blocks(m.slot,0)[index/block_width];
            visible_samples_+=block.record(m.stamp,index,{code,code},link,!linked,SpeedGear{});
        } else for(unsigned c=first_channel[p.group];c<first_channel[p.group+1];++c) {
            auto& block=channel_blocks(m.slot,lane(c))[index/block_width];
            // Extrema lose sample order within a bin. Mark counter rollback
            // before merging or it would look like positive deployment.
            const bool rollback=c==3 && linked && p.values[c]<prev.deployed;
            visible_samples_+=block.record(m.stamp,index,{p.values[c],p.values[c]},
                                           rollback?0:link,!linked || rollback);
        }
        if(p.group==1) {
            const float mj=p.values[store_mj];
            if(std::isfinite(mj) && mj>=0 && mj<=100) {
                auto& block=channel_blocks(m.slot,lane(store_mj))[index/block_width];
                visible_samples_+=block.record(m.stamp,index,{mj,mj},link,!linked || !store_valid_);
                store_wall_=wall;store_kj_=mj*1000;store_valid_=true;
            } else store_valid_=false;
        }
        prev={m.stamp,index,m.time,m.distance,true,p.values[3]};
    }
    unsigned last_sample_stamp_{};
    int visible_samples_{};
    ExtraBlock* bins_{};
    std::size_t blocks_per_channel_{};
    unsigned slots_{},channels_{},distance_bins_{};
    std::array<Pending,8> pending_{};
    std::array<Previous,4> previous_{};
    bool store_valid_{};
    float store_kj_{};
    double store_wall_{};
    double steering_wall_{};float steering_{};bool steering_valid_{};
};
}
