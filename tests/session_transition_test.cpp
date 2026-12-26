#include "multi_fixture.hpp"
#include "core/hud_visibility.hpp"
#include "core/receive_gate.hpp"
#include <cassert>
#include <iostream>
using namespace multi_fixture;
using namespace input_trace;

int main() {
    auto owner=std::make_unique<MultiRecorder>();
    auto& r=*owner;assert(r.initialize());
    Feed hud;
    double t=0;
    auto send=[&](Bytes bytes,unsigned uid) {
        put(bytes,7,uid);
        r.accept(bytes,t+=.001,&hud);
    };
    // Session 2 never produced a pedal sample. Its stale packet must not
    // evict session 3 or keep valid packets from reaching the HUD.
    send(session(),1);send(pedals(1,.1f),1);
    r.reset();hud.clear();send(session(),2);send(meta(1,0,1,.01f),2);
    r.reset();hud.clear();send(session(),3);send(meta(1,0,1,.01f),3);
    send(pedals(1,.01f,.7f),3);send(pedals(2,.02f,.1f),2);
    send(pedals(2,.02f,.8f),3);send(meta(2,0,2,.02f),3);
    assert(r.sessions()==3 && r.received()==3 && r.rejected()==1);
    assert(hud.trace.size()==2 && hud.trace.latest()->throttle==.8f && r.driver(0).size()==1);
    send(session(99),2);assert(r.sessions()==3);
    // Restart with the same UID and a new overall-frame origin.
    r.reset();hud.clear();send(session(),3);send(pedals(1,.01f),3);
    assert(hud.trace.size()==1 && !r.driver(0).size());
    auto bad=session();bad[154]=1;send(bad,4);send(pedals(3,.3f),4);
    assert(hud.trace.size()==1 && r.sessions()==4);
    for(unsigned id:{64u,127u,128u,254u,255u}) {
        const unsigned uid=500+id;
        auto s=session(1,0,4800);s[36]=id;
        auto hint=header(200,98,1,0);
        put(hint,29,0xaabbccdd);hint[33]=250;
        std::strcpy(reinterpret_cast<char*>(hint.data()+34),"mod.example/test_gp");
        if(id==254) send(hint,uid);
        send(s,uid);
        assert(r.session_ready() && !r.circuit() && !hud.trace.latest());
        if(id!=254) {
            auto broken=hint;std::memset(broken.data()+34,'x',64);
            send(broken,uid);
            broken=hint;broken[39]='\n';send(broken,uid);
            send(hint,900);send(header(200,97,1,0),uid);
            assert(!r.track_key().id);
            send(hint,uid);
        }
        assert(r.track_key().id==0xaabbccdd && std::strcmp(r.track_key().key,"mod.example/test_gp")==0);
        send(participants(1,0,22),uid);
        for(unsigned j=0;j<=192;++j) {
            const float time=j*.01f;
            auto m=header(2,1285,2+j,time),p=header(6,1352,2+j,time),motion=header(0,1349,2+j,time);
            for(unsigned i=0;i<22;++i) {
                car_meta(m,i,j==192?2:1,j==192?0:j*25);
                car_pedals(p,i,.5f);
            }
            fp(motion,29,764.f*std::cos(j*.032724924f));
            fp(motion,37,764.f*std::sin(j*.032724924f));
            send(motion,uid);send(m,uid);send(p,uid);
        }
        assert(r.racing_line().ready && r.on_track(t) && hud.trace.latest());
        assert(show_live_hud(true,false,r.on_track(t)));
        for(unsigned i=0;i<22;++i) assert(r.driver(i).size()==1 && !r.driver(i).lap(0).limited);
    }
    send(session(1),1001);assert(!r.track_key().id && !r.racing_line().ready);
    Retry retry;
    double now=0;
    for(unsigned delay:{1u,2u,4u,8u,8u,8u}) {
        assert(retry.due(now));retry.fail(now);
        now+=delay;assert(!retry.due(now-.01) && retry.due(now));
    }
    retry={};assert(retry.due(0) && retry.seconds==1);
    std::cout<<"Session authority, custom track maps, HUD recovery and socket backoff passed\n";
}
