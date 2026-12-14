#include "review_fixture.hpp"
#include "core/review_plot.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>
using namespace input_trace::review;
using namespace fixture;
void check(bool ok,const char* why) { if(!ok) {std::cerr<<why<<'\n'; std::abort();} }
int main() {
    {
        Plot dense;
        for(auto& row:dense.series) for(int i=0;i<int(Plot::columns);++i)
            row[i].include(0,1,i==3?-1:i-1);
        dense.series[0][0].include(0,5,0);
        dense.fit_geometry(false,false);
        check(dense.width==176 && dense.series[0][0].hi==5 && dense.series[0][0].last==1,
              "dense fallback keeps transient peaks and exit values");
        check(dense.series[0][1].broken && dense.series[0][2].previous==1,
              "collapsed gaps stay broken and subsequent links use the reduced width");
        Plot flat;
        for(auto& row:flat.series) for(int i=0;i<int(Plot::columns);++i) row[i].include(1,1,i-1);
        flat.fit_geometry(false,false);
        check(flat.width==352,"full resolution fits four continuous flat traces");
    }
    MultiRecorder r; const auto& player=r.driver(0); check(r.initialize(),"pool init"); r.accept(session(),0);
    pair(r,1,0,1,.01f); pair(r,1,1,2,.02f,true,.1f,1); pair(r,1,1.5f,3,.03f,false,1,0);
    // Advance all the way to the line without a source gap.
    for(unsigned i=4;i<=502;++i) pair(r,1,float(i-3)*2, i,float(i)*.01f);
    r.accept(meta(2,0,504,5.04f),5.04);
    check(player.size()==1,"one completed lap"); auto l=player.lap(0);
    check(l.number==1 && l.time_ms==90000 && !l.partial,"lap timing/full coverage");
    auto bin=player.bin(l,0); check(bin && bin->throttle_min==.1f && bin->throttle_max==1 && bin->brake_max==1,"retain spike and overlap");
    r.accept(meta(2,0,504,5.04f),5.04); check(player.size()==1,"no duplicate completion");
    Plot plot; plot.build(player,0,-1,0,1000); check(plot.series[0][0].valid,"plot data");
    {
        MultiRecorder timed; check(timed.initialize(),"timing pool"); timed.accept(session(),0);
        const auto& car=timed.driver(0);
        unsigned frame=0;
        auto sample=[&](unsigned lap,float distance,unsigned ms,unsigned last=90000) {
            const float t=float(++frame)*.02f;
            auto p=meta(lap,distance,frame,t,1,last);
            put(p,33,ms);
            timed.accept(p,t); timed.accept(pedals(frame,t),t);
        };
        sample(1,15,400); sample(1,17,440);
        sample(1,31,520); timed.transport_gap(); sample(1,33,560);
        sample(2,14,500,89900); sample(2,18,580); sample(2,32,660);
        sample(3,0,0,90100);
        Plot q;
        q.build_speed(car,0,car,1,0,Plot::columns,true);
        check(q.series[1][16].valid && q.series[1][16].hi==-.120f,"compare elapsed clocks at 16 m");
        check(!q.series[1][32].valid,"never interpolate a transport gap");
        q.build_speed(car,1,car,0,0,Plot::columns,true);
        check(q.series[1][16].hi==.120f,"swapping laps reverses the timing sign");
        q.build_speed(car,0,car,0,0,Plot::columns,true);
        check(q.series[1][16].valid && q.series[1][16].hi==0,"same lap has a real zero");
        q.build_speed(car,0,car,1,980,1000,true);
        check(q.series[1][Plot::columns-1].valid && q.series[1][Plot::columns-1].hi==-.2f,"use final lap times at the line");
    }
    // Sparse 2 m bins at racing speed still form a connected trace, but a
    // real telemetry gap cannot be bridged.
    {
        MultiRecorder sparse; const auto& sparse_player=sparse.driver(0); check(sparse.initialize(),"sparse init"); sparse.accept(session(),0);
        pair(sparse,1,0,1,.01f); pair(sparse,1,10,2,.02f,false,.6f,.4f);
        sparse.transport_gap(); pair(sparse,1,20,3,.03f); pair(sparse,1,30,4,.04f);
        sparse.accept(meta(2,0,5,.05f),.05);
        Plot q; q.build(sparse_player,0,-1,0,100);
        const unsigned c10=unsigned(10.f/100*Plot::columns),c20=unsigned(20.f/100*Plot::columns),c30=unsigned(30.f/100*Plot::columns);
        check(q.series[0][c10].previous==0,"sparse samples connect");
        check(q.series[0][c20].previous==-1,"gap not connected");
        check(q.series[0][c30].previous==int(c20),"connection resumes after gap");
        check(q.series[2][0].valid==false,"unselected laps not drawn");
        q.build(sparse_player,0,-1,0,16384); // gap folds into one pixel: no through-line
        check(q.series[0][0].broken,"subpixel discontinuity retained");
        q.build(sparse_player,0,-1,10,30);
        check(q.series[0][0].previous==-1,"zoom edge cannot reference offscreen data");
    }
    {
        MultiRecorder speeds;const auto& driver=speeds.driver(0);check(speeds.initialize(),"speed recorder init");speeds.accept(session(),0);
        unsigned frame=0;
        auto speed=[&](unsigned lap,float distance,unsigned kmh) {
            ++frame;const float time=float(frame)*.01f;
            auto packet=pedals(frame,time);
            packet[29]=kmh&255;packet[30]=kmh>>8;
            speeds.accept(meta(lap,distance,frame,time),time);speeds.accept(packet,time);
        };
        speed(1,0,310);speed(1,4,335);speed(1,16,300);speed(1,32,200);
        speed(1,48,120);speed(1,64,0);
        speed(2,0,325);speed(2,16,315);speed(2,48,130);speed(2,64,0);
        speed(3,0,0);
        Plot q;q.build_speed(driver,0,driver,1,0,Plot::columns);
        check(q.series[0][0].first==335 && q.series[2][0].first==325,"individual bin peaks");
        check(q.series[1][0].first==10 && q.series[1][16].first==-15,"signed peak differences");
        check(q.low[0]==0 && q.high[0]==335 && q.low[1]==-15 && q.high[1]==15,"zero-based speed and symmetric delta axes");
        check(q.series[1][16].previous==0 && !q.series[1][32].valid && q.series[1][48].previous==-1,
              "missing opponent bin breaks only delta coverage");
        check(q.series[1][64].valid && q.series[1][64].first==0,"both stopped gives a measured zero");
        q.build_speed(driver,0,driver,1,0,32768);
        check(q.series[1][0].lo==-15 && q.series[1][0].hi==10 && q.series[1][0].broken,
              "screen aggregation retains actual paired differences and gaps");
        q.build(driver,0,1,0,Plot::columns,0,1);
        check(q.series[0][0].lo==335 && q.series[0][0].hi==335,"Gear uses the same speed peaks");
        q.build_speed(driver,0,driver,-1,0,Plot::columns);
        check(q.series[0][0].valid && !q.series[1][0].valid && !q.series[2][0].valid,
              "primary lap alone has no difference");
    }
    // Garage gating expires and is never inferred from silence.
    r.accept(meta(2,10,505,5.05f,0),5.05); check(r.garage(5.1),"fresh garage"); check(!r.garage(6),"stale garage");
    // Exact-frame pairing only; unmatched and delayed values never inherit cached distance.
    r.accept(meta(2,100,506,5.06f),5.06); r.accept(pedals(507,5.07f),5.07);
    r.accept(meta(3,0,508,5.08f),5.08); check(player.size()==2 && player.lap(1).partial,"missing pairs marked partial");
    check(!player.bin(player.lap(1),50),"no invented pedal sample");
    // Rewind invalidates the generation and all comparison handles; delayed old stream rejected.
    auto gen=r.generation(); r.accept(meta(2,500,509,3),5.09);
    check(player.size()==1 && r.generation()!=gen,"rewind retains earlier lap");
    r.accept(pedals(508,5.08f),5.1); r.accept(pedals(509,3),5.1);
    check(player.size()==1,"delayed frame cannot restore laps");
    // Truncation and hostile fields do not change tracked identity or finalize laps.
    auto bad=session(510,3,1000,99); bad.resize(100); r.accept(bad,5.2);
    bad=meta(255,std::numeric_limits<float>::quiet_NaN(),511,3.1f); r.accept(bad,5.3);
    bad=session(512,3.2f,65535,99); r.accept(bad,5.4); check(player.size()==1,"reject malformed metadata");
    // Rewind into a completed lap: keep its prefix and earlier laps, replace
    // the boundary bin and all later data, even if pedals arrive before metadata.
    {
        MultiRecorder t; const auto& t_player=t.driver(0);check(t.initialize(),"rewind init");t.accept(session(),0);
        pair(t,1,0,1,.01f);pair(t,1,998,2,.02f);
        pair(t,2,0,3,.03f,false,.2f,0);pair(t,2,100,4,.04f,false,.3f,0);
        t.accept(motion_extra(5,.05f,.9f),.05);pair(t,2,200,5,.05f,false,.9f,1);
        pair(t,3,0,6,.06f);pair(t,3,500,7,.07f);
        check(t_player.size()==2,"two complete before rewind");auto old=t_player.lap(1);
        check(t_player.extra(old,4,12).has_value(),"extended abandoned sample exists before rollback");
        t.accept(pedals(8,.035f,.4f,0),.08); // rewind without distance yet
        t.accept(meta(2,100,8,.035f),.08);
        check(t_player.size()==1 && t_player.bin(t_player.lap(0),0),"earlier lap preserved");
        check(t_player.bin(old,0) && t_player.bin(old,50) && t_player.bin(old,50)->throttle_min==.4f && !t_player.bin(old,100),"prefix retained; boundary contains only the new sample");
        check(!t_player.extra(old,4,12),"extended future discarded");
        pair(t,2,100,9,.045f,false,.4f,0);pair(t,2,200,10,.055f,false,.5f,0);
        pair(t,3,0,11,.065f);
        check(t_player.size()==2 && t_player.lap(1).partial,"rewritten lap finalized once");
        auto b=t_player.bin(t_player.lap(1),100);check(b && b->throttle_max==.5f && b->brake_max==0,"old peak absent");
        pair(t,2,0,12,.02f);check(t_player.size()==1,"second rewind removes completed suffix");
        pair(t,3,0,13,.03f);check(t_player.size()==2,"slot reusable after second rewind");
    }
    // Flashback telemetry can arrive before the Lap Data identifying its bin.
    for(bool metadata_first : {true,false}) {
        MultiRecorder t; const auto& t_player=t.driver(0);check(t.initialize(),"rewind order init");t.accept(session(),0);
        pair(t,1,0,1,.01f);pair(t,1,160,2,.20f);pair(t,2,0,3,.30f);
        t.accept(motion_extra(3,.30f),.30);
        auto target=meta(1,64,4,.10f);
        if(metadata_first) t.accept(target,.40);
        t.accept(pedals(4,.10f,.42f,0),.40);
        t.accept(motion_extra(4,.10f),.40);
        if(!metadata_first) t.accept(target,.40);
        t.accept(meta(2,0,5,.12f),.42);
        auto at_target=t_player.bin(t_player.lap(0),32);
        check(at_target && at_target->throttle_max==.42f && t_player.extra(t_player.lap(0),12,4),
              "rewind target pedal and aero samples survive either order");
    }
    // A late pedal for the finished lap cannot clear the new lap's pending metadata.
    {
        MultiRecorder t; const auto& t_player=t.driver(0);check(t.initialize(),"late pedal init");t.accept(session(),0);
        pair(t,1,0,1,.01f);t.accept(meta(1,990,2,.02f),.02);
        t.accept(meta(2,0,3,.03f),.03);t.accept(pedals(2,.02f),.04);
        t.accept(pedals(3,.03f),.05);t.accept(meta(3,0,4,.06f),.06);
        check(t_player.size()==2 && t_player.bin(t_player.lap(1),0),"keep new lap start after late old pedal");
    }
    // A flashback while recording is off trims the abandoned result. A final
    // classification cannot publish the old attempt as a newly recorded lap.
    {
        MultiRecorder t; const auto& t_player=t.driver(0);check(t.initialize(),"disabled rewind init");t.accept(session(),0);
        pair(t,1,0,1,.01f);pair(t,2,0,2,.02f);pair(t,3,0,3,.03f);
        t.set_recording(false);
        t.accept(meta(2,0,4,.015f),.04);
        auto final=header(8,1042,5,.05f);final[29]=1;final[31]=2;final[35]=3;
        t.accept(final,.05);
        check(t_player.size()==1 && t_player.lap(0).number==1,"disabled rollback keeps earlier completed laps only");
    }
    // Fill the production detail quota, then retain metadata without touching selected traces.
    r.reset(); r.accept(session(),0); std::uint32_t frame=1; float time=0;
    for(unsigned lap=1;lap<=201;++lap) { time+=.02f; pair(r,lap,0,frame++,time); }
    check(player.size()==200,"high lap count metadata");
    check(!player.lap(77).limited && player.lap(78).limited,"78 detail limit");
    check(player.bin(player.lap(0),0) && player.bin(player.lap(77),0) && !player.bin(player.lap(78),0),"stable retained storage");
    std::cout<<"Review lifecycle/bounds checks passed; pool="<<MultiRecorder::storage_bytes()<<" bytes, recorder="<<sizeof(MultiRecorder)<<" bytes\n";
    r.set_recording(false); pair(r,202,0,frame++,time+=.02f); check(player.size()==200,"recording disabled");
    r.set_recording(true); pair(r,202,0,frame++,time+=.02f); pair(r,203,0,frame++,time+=.02f);
    check(player.size()==201,"recording resumed");
    // Final classification confirms a final lap even if Lap Data never increments.
    auto final=header(8,1042,frame++,time+=.02f); final[29]=22;final[31]=203;final[35]=3;
    r.accept(final,time);check(player.size()==202 && player.lap(201).number==203 && player.lap(201).time_ms==0,"final lap with unknown time");
    r.accept(final,time);check(player.size()==202,"no duplicate classification");
    auto oldest=player.lap(0);
    pair(r,78,0,frame++,1.f);
    check(player.size()==77 && player.bin(oldest,0),"cap rollback retains older slots");
    pair(r,78,100,frame++,1.02f,false,.25f,0);
    pair(r,79,0,frame++,1.04f);
    check(player.size()==78 && !player.lap(77).limited,"reclaimed detailed slot");
    auto rebuilt=player.bin(player.lap(77),50);check(rebuilt && rebuilt->throttle_max==.25f,"reclaimed slot fresh values");
    // A changed session clears selections/data; an old retired session cannot take over.
    auto oldsession=session(1,0);r.accept(session(frame++,time,1000,99),time);
    check(player.size()==0,"new session resets");r.accept(oldsession,time+.01);check(player.size()==0,"retired source ignored");
    // Invalid packets for other sessions must not change generation.
    auto generation=r.generation();auto other=session(frame++,time,0,123);r.accept(other,time);
    check(r.generation()==generation,"invalid session cannot change generation");
    r.reset(); check(player.size()==0 && !r.garage(time),"session cleanup");
}
