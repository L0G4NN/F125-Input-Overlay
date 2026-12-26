#include "multi_fixture.hpp"
#include "swofty/live_charge.hpp"
#include "swofty/dominance_colours.hpp"
#include "core/dominance.hpp"
#include <cassert>
#include <iostream>
using namespace multi_fixture;
namespace {
Bytes packet(unsigned id,unsigned frame) {
    constexpr unsigned sizes[]={1325,926,1399,0,1470,0,1448,1445,1134,0,0,1460,0,273};
    auto p=header(id,sizes[id],frame,frame*.01f,23);
    p[0]=2026&255;p[1]=2026>>8;p[2]=26;return p;
}
std::uint64_t seq=1;
bool torn=false;
SwoftyLiveCar car{};
int get_session(SwoftyLiveSession* s) {
    s->size=sizeof *s;s->player=7;s->have=SWOFTY_LIVE_SHAVE_PLAYER|SWOFTY_LIVE_SHAVE_TRACK_LENGTH;
    s->track_length_m=8192;
    return SWOFTY_ASSET_OK;
}
int get_car(unsigned id,SwoftyLiveCar* out) {
    assert(id==7);*out=car;if(torn) ++seq;
    return SWOFTY_ASSET_OK;
}
}
int main() {
    auto owner=std::make_unique<MultiRecorder>();auto& r=*owner;assert(r.initialize());
    input_trace::Feed hud;
    for(auto id:{0,1,2,4,6,7,8,11,13}) {
        auto p=packet(id,0);input_trace::Pedals h{};
        for(unsigned n=0;n<p.size();++n)
            assert(!input_trace::decode_review_header(std::span(p.data(),n),h));
        assert(input_trace::decode_review_header(p,h));
        p[27]=24;assert(!input_trace::decode_review_header(p,h));
        p[27]=23;p.push_back(0);assert(!input_trace::decode_review_header(p,h));
    }
    auto s=packet(1,0);s[33]=0;s[34]=32;s[36]=255;
    fp(s,745,3000);fp(s,749,6000);r.accept(s,0,&hud);
    assert(r.format()==2026 && r.player_index()==23 && r.sector(1)==6000);
    assert(r.detailed_lap_capacity()==78);
    auto grid=packet(4,1);grid[29]=25;
    r.accept(grid,.01);assert(r.driver_count()==1);grid[29]=24;
    for(unsigned i=0;i<24;++i) {
        unsigned o=30+60*i;
        grid[o]=i!=23;grid[o+1]=i;grid[o+2]=2;grid[o+4]=1;
        grid[o+5]=486-256;grid[o+6]=1;grid[o+8]=i+1;grid[o+42]=i!=22;
        std::snprintf(reinterpret_cast<char*>(grid.data()+o+10),32,"Driver %u",i+1);
    }
    r.accept(grid,.01);assert(r.driver_count()==24 && r.participant(23).team==486);
    assert(r.participant(23).driver==535 && r.participant(23).network==256);
    assert(!std::strcmp(r.driver_name(23),"Driver 24") && r.participant(23).number==24);
    assert(team_id(477)==1 && team_id(484)==8);
    auto drive=[&](unsigned frame,unsigned lap,float d) {
        auto m=packet(2,frame),p=packet(6,frame),status=packet(7,frame);
        for(unsigned i=0;i<24;++i) {
            car_meta(m,i,lap,d);
            unsigned a=29+59*i;p[a]=210+i;p[a+15]=7;
            fp(p,a+2,float(i+1)/24);fp(p,a+10,.25f);
            fp(status,a+33,1000*(i+1));fp(status,a+37,2000000);fp(status,a+54,1750000);
        }
        auto extra=packet(13,frame);fp(extra,217,.1f);
        auto motion=packet(0,frame);fp(motion,29+54*23,100);fp(motion,37+54*23,77);
        for(auto bytes:{&p,&status,&motion,&extra,&m}) r.accept(*bytes,frame*.01,&hud);
    };
    drive(2,1,0);assert(hud.trace.latest() && hud.trace.latest()->throttle==1);
    assert(r.racing_line().count==1 && r.racing_line().path[0].y==77);
    SwoftyLive live{};live.version=1;live.session=get_session;live.car=get_car;
    live.seq=+[](uint64_t* v)->int {*v=seq;return SWOFTY_ASSET_OK;};
    LiveCharge sample;
    car.size=sizeof car;car.vehicle=7;car.flags=SWOFTY_LIVE_CAR_PLAYER;
    car.have=SWOFTY_LIVE_HAVE_PROGRESS|SWOFTY_LIVE_HAVE_ERS_STORE;
    car.ers_store=2003000;car.ers_capacity=4000000;
    sample.read(&live,r,.02);sample.read(&live,r,.021);
    assert(sample.samples==1 && sample.pairs==1 && sample.total_error_kj==3);
    drive(3,1,32);car.lap_m=32;car.lap=1;++seq;sample.read(&live,r,.03);
    car.lap=0;car.ers_capacity=0;++seq;sample.read(&live,r,.031);
    car.ers_capacity=4000000;torn=true;++seq;sample.read(&live,r,.032);torn=false;
    car.have=0;++seq;sample.read(&live,r,.033);
    assert(sample.samples==1);
    drive(4,1,8190);drive(5,2,0);
    for(unsigned i=0;i<24;++i) {
        auto& d=r.driver(i);assert(d.size()==1);
        auto& l=d.lap(0);assert(!l.limited && d.bin(l,4095));
        assert(d.extra(l,0,0)->hi==210+i && d.extra(l,1,0)->hi==7);
        if(i!=22) {
            assert(d.extra(l,2,0)->hi==i+1 && d.extra(l,3,0)->hi==1.75f);
            assert(d.extra(l,store_mj,0)->hi==2);
        } else assert(!d.extra(l,store_mj,0) && !d.extra(l,2,0));
        assert(bool(d.extra(l,12,0))==(i==23) && bool(d.extra(l,native_soc,0))==(i==23));
        assert(!d.extra(l,native_soc,2));
    }
    auto& local=r.driver(23);
    assert(std::abs(local.extra(local.lap(0),native_soc,0)->hi-50.075f)<.001f);
    auto final=packet(8,6);final[29]=24;final[30+46*23+1]=2;final[30+46*23+5]=3;
    r.accept(final,.06);
    auto history=packet(11,7);history[29]=23;history[30]=2;put(history,50,92345);r.accept(history,.07);
    assert(local.size()==2 && local.lap(1).time_ms==92345);
    // A narrower format must never index or display the last two old cars.
    auto next=session(8,.08,7004,99);r.accept(next,.08,&hud);
    assert(r.driver_count()==1 && local.size()==0 && r.format()==2025);
    auto wrong=packet(6,10);put(wrong,7,99);wrong[27]=0;r.accept(wrong,.1,&hud);
    assert(!hud.trace.latest());
    std::cout<<"2026 formats, last car, private ERS, native charge and format changes passed\n";
}
