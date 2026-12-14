#include "core/dominance.hpp"
#include "multi_fixture.hpp"
#include <cassert>
#include <iostream>
using namespace multi_fixture;
int main() {
    assert(std::size(circuits)==27 && !circuit_for(255,5412) && !circuit_for(3,3337));
    for(auto& c:circuits) {
        assert(circuit_for(c.id,c.length)==&c && c.turns<=32 && c.turns>0);
        for(unsigned i=0;i<c.turns;++i)
            assert(c.markers[i]<1000 && c.markers[i]>(i?c.markers[i-1]:0));
    }
    auto ptr=std::make_unique<MultiRecorder>();
    auto& r=*ptr;assert(r.initialize());
    // Pit status follows the lap number. A nonzero safety-car delta must
    // never reject a valid position or let a pit-lane position through.
    r.accept(session(0,0,4800),0);
    auto motion=header(0,1349,1,.01f),position=meta(1,0,1,.01f);
    position[29+34]=2;
    r.accept(motion,.01);r.accept(position,.01);
    assert(!r.racing_line().count);
    position=meta(1,25,2,.02f);fp(position,29+28,1.234f);
    r.accept(position,.02);r.accept(header(0,1349,2,.02f),.02);
    assert(r.racing_line().count==1);
    r.accept(header(0,1349,3,.03f),.03);r.transport_gap();
    r.accept(meta(1,50,3,.03f),.03);
    assert(r.racing_line().count==1);
    r.reset();
    auto ses=session(0,0,1536);r.accept(ses,0);
    auto roster=participants(1,.01,3);roster[30+2*57+39]=0;r.accept(roster,.01);
    assert(r.occupied_bytes()==0);
    // X has a slow first half, Y a slow second half; Z is quicker but invalid.
    for(unsigned i=0;i<=384;++i) {
        unsigned frame=i+2;
        float t=frame*.016f;
        auto m=header(2,1285,frame,t),v=header(6,1352,frame,t),s=header(7,1239,frame,t);
        auto motion=header(0,1349,frame,t);
        fp(motion,29,244.5f*std::cos(i*.01636246f));fp(motion,37,244.5f*std::sin(i*.01636246f));
        for(unsigned j=0;j<3;++j) {
            unsigned ms=j==0?std::min(i,192u)*50+(i>192?(i-192)*30:0):j==1?i*42:i*20;
            car_meta(m,j,i==384?2:1,i==384?0:i*4,ms);
            put(m,33+j*57,i==384?0:ms);
            car_pedals(v,j,.7f);
            fp(s,62+55*j,100000);fp(s,79+j*55,i*(j+1)*1000);
        }
        m[29+2*57+37]=1;
        if(i%4) r.accept(motion,t);
        r.accept(m,t);r.accept(v,t);r.accept(s,t);
        if(!(i%4)) r.accept(motion,t);
    }
    assert(r.racing_line().ready && r.occupied_bytes()>0 && r.occupied_bytes()<r.active_storage_bytes());
    Dominance d;
    for(unsigned n:{24u,48u,96u}) {
        assert(d.update(r,0,0,1,0,Mode::Time,n));
        assert(!d.update(r,0,0,1,0,Mode::Time,n));
        assert(d.count==n && d.wins[0]==n/2 && d.wins[1]==n/2);
        assert(d.sections[0].winner==1 && d.sections[n-1].winner==0);
        assert(d.sections[0].x.minimum==200);
        d.update(r,1,0,0,0,Mode::Speed,n);
        assert(d.sections[0].winner==0);
        d.update(r,0,0,0,0,Mode::Time,n);
        assert(d.sections[0].winner==-2);
        d.update(r,0,0,1,-1,Mode::Time,n);
        assert(d.sections[0].winner==-1);
        d.update(r,0,0,1,0,Mode::Energy,n);
        assert(d.wins[1]==n);
        d.update(r,0,0,2,0,Mode::Energy,n);
        assert(d.sections[0].winner==-1);
        for(unsigned i=0;i<3;++i) {
            d.update(r,0,0,1,0,Mode::Field,n);
            assert(d.pending()==(i<2));
        }
        assert(d.wins[0]==n/2 && d.wins[1]==n/2 && !d.wins[2]);
    }
    // Changing X/Y cannot invalidate an all-car comparison. A new lap
    // for one driver must update that row without restarting all 22.
    assert(!d.update(r,1,0,0,0,Mode::Field,96));
    r.accept(meta(3,0,400,6.4f),6.4);
    assert(d.update(r,1,0,0,0,Mode::Field,96) && !d.pending());
    assert(d.wins[0]==48 && d.wins[1]==48);
    Comparison close;
    close.consider(1000.49f,0,1);close.consider(1000.51f,1,1);
    assert(close.winner==0 && close.runner-close.best==1);
    Segment sample;sample.ms=1000.51f;sample.energy=.0116f;
    assert(sample.units(Mode::Time,20)==1001 && sample.units(Mode::Energy,20)==12);
    r.reset();r.accept(session(),0);
    r.accept(meta(1,3,1,.01f),.01);r.accept(car_status(1,.01f,3000,2000000),.01);
    r.accept(meta(1,6,2,.02f),.02);r.accept(car_status(2,.02f,3000,200000),.02);
    r.accept(meta(2,0,3,.03f),.03);
    const auto& local=r.driver(0);
    assert(local.size()==1 && local.extra(local.lap(0),2,0));
    assert(measure(local,selected_lap(local,0),0,1).energy<0);
    r.reset();assert(!r.racing_line().ready && !r.occupied_bytes());
    r.accept(session(0,0,1024),0);
    for(unsigned i=0;i<=256;++i) {
        float t=i*.02f;
        if(i==10) r.transport_gap();
        auto m=meta(i==256?2:1,i==256?0:i*4,i+1,t,1,10240);
        put(m,33,i*40);r.accept(m,t);r.accept(pedals(i+1,t),t);
    }
    auto& driver=r.driver(0);
    auto lap=selected_lap(driver,0);
    assert(lap && measure(driver,lap,0,4).ms<0 && measure(driver,lap,4,8).ms>0);
    std::cout<<"Dominance timing, gaps, ERS privacy, field and position checks passed\n";
}
