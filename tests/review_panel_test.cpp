#include <swofty_api.h>
#include <cstdio>
#define VK_ESCAPE 27
#include "swofty/review_panel.hpp"
#include "review_fixture.hpp"
#include "multi_fixture.hpp"
#include <cstdlib>
#include <cstring>
#include <set>
#include <string>
#include <iostream>
#include <source_location>
using namespace input_trace::review;
namespace {
constexpr int default_hotkey=117; // Win32 VK_F6
int bound_hotkey=default_hotkey;
std::set<std::string> upper_ticks, lower_ticks, labels;
char rendered_key_hint[64]{}, x_summary[96]{};
bool opponent_selected=false,unavailable_hint=false,last_driver_visible=false,last_driver_selected=false;
SwoftyInput input{}; int sectors=0; int glyphs=0; bool amber=false,cyan=false; int focus_calls=0, lines=0, texts=0,rects=0, input_calls=0; bool focused=false; int focus_result=SWOFTY_ASSET_OK;
int read_input(const SwoftyPaint*,SwoftyInput* out) { ++input_calls; *out=input; out->focused=focused; return SWOFTY_ASSET_OK; }
int focus(int on) { ++focus_calls; if(focus_result==SWOFTY_ASSET_OK || focus_result==SWOFTY_ASSET_LATE || !on) focused=on!=0; return focus_result; }
void size(const SwoftyPaint*,float* w,float* h) {*w=1920;*h=1080;}
void rect(SwoftyPaint*,float,float,float w,float h,uint32_t colour) {
    ++rects;
    if(w==2 && h==2) {
        amber|=colour==Theme::y;
        cyan|=colour==Theme::x;
    }
}
void line(SwoftyPaint*,float x,float y,float a,float b,float,uint32_t colour) {if(colour==0xffffff80) ++sectors;if(colour==Theme::y) amber=true;if(colour==Theme::x) cyan=true;if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(a)||!std::isfinite(b))std::abort();++lines;}
void text(SwoftyPaint*,float x,float y,float font,uint32_t,const char* str) {
    if((x==102 || x==84) && font==14) (y<570?upper_ticks:lower_ticks).insert(str);
    labels.insert(str);
    ++texts;
    glyphs+=int(std::strlen(str));
    if(std::strncmp(str,"X: ",3)==0) std::snprintf(x_summary,sizeof x_summary,"%s",str);
    if(std::strstr(str,"22  Driver 22")) last_driver_visible=true;
    if(std::strstr(str,"Y: Driver 22 / no lap")) last_driver_selected=true;
    if(std::strstr(str,"Y: Driver 2 / lap 1")) opponent_selected=true;
    if(std::strstr(str,"Player-only")) unavailable_hint=true;
    if(std::strstr(str," / Esc  Close review"))
        std::snprintf(rendered_key_hint,sizeof rendered_key_hint,"%s",str);
}
void check(bool ok,std::source_location where=std::source_location::current()) {
    if(!ok) {std::cerr << where.file_name() << ":" << where.line() << "\n";std::abort();}
}
}
int main() {
    // Exercise all circuit/resolution combinations and both ends of the strip.
    MapGeometry geometry;
    Dominance layout;
    unsigned epoch=0;
    for(const auto& circuit:circuits) for(unsigned n:{24u,48u,96u}) {
        layout.length=float(circuit.length);layout.count=n;
        unsigned bins=(circuit.length+15)/16;
        for(unsigned i=0;i<=n;++i) layout.bounds[i]=(bins*i+n/2)/n;
        geometry.prepare(layout,circuit.path,&circuit,++epoch);
        check(geometry.lines<=288 && geometry.lines>=192);
        check(geometry.owners[0]==0 && geometry.owners[geometry.lines-1]==n-1);
        check(geometry.hit(geometry.points[0].x,geometry.points[0].y)==0);
        check(geometry.hit(-500,-500)==-1);
    }
    geometry.prepare(layout,nullptr,nullptr,epoch);
    check(geometry.lines==0);
    MultiRecorder r;check(r.initialize());r.accept(fixture::session(),0);
    fixture::pair(r,1,0,1,.01f);fixture::pair(r,1,998,2,.02f);r.accept(fixture::meta(2,0,3,.03f),.03);
    SwoftyOverlay ov{};ov.input=read_input;ov.focus=focus;ov.size=size;ov.rect=rect;ov.line=line;ov.text=text;
    SwoftyApi api{};api.overlay=&ov;Panel p;
    using input_trace::PerfProbes;
    static unsigned entries[5]{}, exits=0, registered=0;
    auto register_probe = +[](const char*,const char*) -> std::uint32_t { return ++registered; };
    auto enter = +[](std::uint32_t id) { check(id>0 && id<5); ++entries[id]; };
    auto leave = +[] { ++exits; };
    const auto missing=PerfProbes::create(register_probe,enter,nullptr);
    { PerfProbes::Scope ignored(missing,missing.review); }
    check(!registered && !exits);
    const auto perf=PerfProbes::create(register_probe,enter,leave);
    { PerfProbes::Scope skipped(perf,0); }
    check(!exits);
    bool profiling_enabled = false;
    auto paint=[&](bool safe=true,bool active=true,bool supported=true){p.paint(&api,nullptr,r,safe,active,bound_hotkey,supported,perf.for_frame(profiling_enabled));};
    paint();check(!p.open() && !texts && !lines && !rects);
    check(!entries[perf.review] && !entries[perf.rebuild] && !exits);
    // F8 must not open a new F6-default panel or acquire input focus.
    input.keys_pressed[119/8]|=1u<<(119%8);paint();check(!p.open() && !focus_calls);input={};
    input.keys_pressed[default_hotkey/8]|=1u<<(default_hotkey%8);paint(false);check(!p.open()); auto reads=input_calls;paint(false);check(input_calls==reads);
    paint(true,true,false);check(!p.open() && !focus_calls); // old cores: never touch v3
    paint();check(p.open() && focused);input={};paint();
    check(lines<=2060 && texts>0 && std::strcmp(rendered_key_hint,"F6 / Esc  Close review")==0);
    check(!entries[perf.review] && !entries[perf.rebuild] && !exits);
    // Rebuild the visible plot with timing on, then off, then on again.
    input.x=238; input.y=142; input.pressed=SWOFTY_MOUSE_LEFT; // Switch from Speed to Inputs
    profiling_enabled=true; paint();
    check(entries[perf.review]==1 && entries[perf.rebuild]==1 && exits==2);
    profiling_enabled=false; paint();
    check(p.open() && focused && entries[perf.review]==1 && entries[perf.rebuild]==1 && exits==2);
    profiling_enabled=true; input={};
    bound_hotkey=118;paint();check(std::strcmp(rendered_key_hint,"F7 / Esc  Close review")==0);
    check(entries[perf.review]==2 && entries[perf.rebuild]==1 && exits==3);
    input.x=1000;input.y=300;input.pressed=input.buttons=SWOFTY_MOUSE_LEFT;
    paint();input.pressed=0;paint();
    check(entries[perf.rebuild]==1); // Stationary drag reuses the plotted view.
    input={};
    bound_hotkey=default_hotkey;
    // Another overlay takes focus: close without reclaiming it.
    focused=false;paint();check(!p.open() && !focused);
    input.keys_pressed[default_hotkey/8]|=1u<<(default_hotkey%8);paint();check(p.open());input={};paint(true,false);check(!p.open() && !focused);
    focus_result=SWOFTY_ASSET_LATE;input.keys_pressed[default_hotkey/8]|=1u<<(default_hotkey%8);paint();check(!p.open() && !focused);
    focus_result=SWOFTY_ASSET_OK;paint();check(p.open());input={};input.keys_pressed[27/8]|=1u<<(27%8);paint();check(!p.open() && !focused);
    // F6 must open and remain open despite held controls, drift and unrelated input.
    for(int kind=0;kind<6;++kind) {
        input={};input.keys_pressed[default_hotkey/8]|=1u<<(default_hotkey%8);
        if(kind==0) input.keys_down[87/8]|=1u<<(87%8);
        if(kind==1) input.pad_buttons=SWOFTY_PAD_A;
        if(kind==2) input.pad_rt=.8f;
        if(kind==3) input.pad_ly=.7f;
        if(kind==4) {input.char_count=1;input.chars[0]='S';}
        if(kind==5) input.keys_pressed[13/8]|=1u<<(13%8);
        paint();check(p.open() && focused);
        input.keys_pressed[default_hotkey/8]=0;paint();check(p.open());
        input={};input.keys_pressed[27/8]|=1u<<(27%8);paint();check(!p.open() && !focused);
    }
    // Losing the allowed context (e.g. resume on track) closes without an input read.
    input={};input.keys_pressed[default_hotkey/8]|=1u<<(default_hotkey%8);paint();check(p.open());
    auto before=input_calls;input={};paint(false);check(!p.open() && !focused && input_calls==before);
    // Fill the lap picker and plots, then count real draw calls against the
    // 16,384-vertex budget (six vertices per glyph, quad or line).
    r.reset();auto session=fixture::session(0,0,6000);session[36]=20;fixture::fp(session,745,300);fixture::fp(session,749,700);r.accept(session,0);unsigned frame=1;float time=0;
    for(unsigned lap=1;lap<=13;++lap) {
        time+=.01f;r.accept(fixture::meta(lap,0,frame++,time,3,90000,true),time);
        if(lap==13) break;
        for(unsigned d=2;d<6000;d+=6) {
            if(d==10) r.transport_gap();
            time+=.01f;
            r.accept(fixture::motion_extra(frame,time,float(d%100)/100),time);
            r.accept(fixture::car_status(frame,time,float(d%100)*1200,float(d)*2500),time);
            auto telemetry=fixture::pedals(frame,time,float(d%100)/100,float((d+30)%100)/100);
            const unsigned speed=100+(d*lap)%220;
            telemetry[29]=speed&255;telemetry[30]=speed>>8;
            telemetry[44]=1+(d/20)%8;
            auto data=fixture::meta(lap,float(d),frame++,time);
            fixture::put(data,33,10*d+lap*10);
            r.accept(data,time);
            r.accept(telemetry,time);
        }
    }
    input={};input.keys_pressed[default_hotkey/8]|=1u<<(default_hotkey%8);paint();check(p.open());
    // The mock host uses the production panel offset on a 1920 x 1080 framebuffer.
    auto click=[&](float x,float y,const auto& draw) {
        input={};input.x=60+x;input.y=70+y;input.pressed=SWOFTY_MOUSE_LEFT;draw();
    };
    auto inspect=[&](float x,float y,const auto& draw) {
        input={};input.x=60+x;input.y=70+y;
        labels.clear();upper_ticks.clear();lower_ticks.clear();
        lines=rects=glyphs=sectors=0;amber=cyan=false;draw();
        check(6*(lines+rects+glyphs)<16384);
    };
    click(1360,72,paint); // open Y's lap picker
    inspect(50,210,paint);
    click(40,210,paint);   // first completed lap
    inspect(900,260,paint);
    check(amber && cyan);
    // Exercise every tab, with both cars, sectors and cursor in view.
    for(int page=0;page<6;++page) {
        click(30+page*126,72,paint);
        inspect(900,260,paint);
        if(page==0) {
            click(1600,905,paint); // Former footer location is inactive on Speed.
            inspect(900,660,paint);
            check(labels.contains("Show lap delta (s)"));
            click(380,606,paint);
            inspect(900,660,paint);
            check(labels.contains("Lap delta (X - Y, s)") && labels.contains("Show speed diff."));
            check(amber && cyan && labels.contains("+0.110 s") && lower_ticks.contains("+0.1"));
            click(380,606,paint);
            inspect(900,660,paint);
            check(labels.contains("Speed difference (X - Y, km/h)") && !labels.contains("+0.110 s"));
        }
        if(page==1) {
            check(upper_ticks.contains("25%") && lower_ticks.contains("75%"));
            click(1600,905,paint); // separate driver lanes
            inspect(900,260,paint);
            check(amber && cyan);
            click(1600,905,paint); // back to overlay
            inspect(900,260,paint);
        }
        check(amber && cyan && sectors>0);
        if(page!=0) {
            click(1600,905,paint);
            inspect(900,660,paint);
            click(1360,72,paint);
            inspect(50,210,paint);
            click(800,300,paint);
            click(1600,905,paint);
            inspect(900,260,paint);
        }
        if(page==2) check(lower_ticks==std::set<std::string>{"-1","0","1","2","3","4","5","6","7","8"});
        if(page==3) {
            click(520,492,paint);inspect(900,660,paint);
            check(labels.contains("Battery energy (MJ)") && labels.contains("Charge %"));
            click(660,492,paint);inspect(900,660,paint);
            check(labels.contains("Battery charge (%)") && labels.contains("Local player only   /   Requires Swofty Live ERS"));
            click(390,492,paint);inspect(900,660,paint);
            check(labels.contains("Energy deployed this lap (MJ)"));
        }
        if(page==5) check(upper_ticks.size()>=4 && lower_ticks.size()>=4);
    }
    Diagnostics stats;
    for(int i=0;i<1200;++i) stats.frame(i*.01,true,i%2);
    auto peak=stats.peaks[stats.head];
    stats.frame(16,false,0);
    check(peak>0 && stats.peaks[stats.head]==peak && stats.hz>=49 && stats.hz<=51);
    int axis=0;
    auto diagnostics=[&]{p.paint(&api,nullptr,r,true,true,bound_hotkey,true,{},&stats,axis);};
    click(1550,24,paint);
    inspect(900,320,paint);
    check(!labels.contains("Debug ON") && !labels.contains("Debug OFF") && !labels.contains("F6 DEBUG"));
    inspect(900,320,diagnostics);
    check(labels.contains("Debug ON") && labels.contains("F6 DEBUG"));
    click(1550,84,diagnostics);
    inspect(900,320,diagnostics);
    check(labels.contains("Debug OFF") && !labels.contains("F6 DEBUG") && focused);
    click(1550,24,diagnostics);
    inspect(900,320,diagnostics);
    check(labels.contains("Debug ON") && labels.contains("F6 DEBUG"));
    for(int page=0;page<7;++page) {
        click(30+page*126,132,diagnostics);
        inspect(900,320,diagnostics);
        check(labels.contains("F6 DEBUG") && labels.contains("Baku"));
        if(page<6) {
            check(labels.contains("T1") && !labels.contains("0 m"));
            axis=1;inspect(900,320,diagnostics);
            check(!labels.contains("T1") && labels.contains("0 m"));
            axis=2;inspect(900,320,diagnostics);
            check(labels.contains("T1") && labels.contains("0 m"));
            axis=0;
        }
        click(1360,132,diagnostics);
        inspect(50,270,diagnostics);
        check(labels.contains("Change driver"));
        click(800,360,diagnostics);
    }
    inspect(900,870,diagnostics);
    check(labels.contains("Track dominance") && labels.contains("Broadcast  /  24"));
    click(900,870,diagnostics);inspect(1300,550,diagnostics);
    check(labels.contains("Pinned   /   Click again to release"));
    click(740,965,diagnostics);click(740,965,diagnostics);
    inspect(900,870,diagnostics);
    check(labels.contains("High resolution  /  96"));
    for(int mode=0;mode<3;++mode) {
        click(500,965,diagnostics);inspect(900,870,diagnostics);
    }
    for(int frame=0;frame<22;++frame) inspect(900,870,diagnostics);
    check(labels.contains("Field dominance"));
    click(30,132,diagnostics);inspect(900,320,diagnostics);
    check(labels.contains("Speed (km/h)"));
    inspect(900,260,paint);check(!labels.contains("F6 DEBUG"));
    // Drive the real independent driver selectors, then a same-number lap in
    // another car. Input policy remains the same and missing player-only data is explicit.
    p.close(&ov);
    auto grid=std::make_unique<MultiRecorder>();check(grid->initialize());
    grid->accept(fixture::session(),0);grid->accept(multi_fixture::participants(),.01);
    multi_fixture::pair_grid(*grid,2,.02f,1,0);
    multi_fixture::pair_grid(*grid,3,.03f,1,32);
    grid->accept(fixture::motion_extra(3,.03f),.03);
    multi_fixture::pair_grid(*grid,4,.04f,1,998);
    multi_fixture::pair_grid(*grid,5,.05f,2,0);
    Panel cross;
    auto draw_grid=[&]{cross.paint(&api,nullptr,*grid,true,true,bound_hotkey,true);};
    input={};input.keys_pressed[default_hotkey/8]|=1u<<(default_hotkey%8);draw_grid();check(cross.open());
    click(1360,72,draw_grid);
    click(40,155,draw_grid); // choose a different Y driver
    click(40,255,draw_grid); // choose car 2
    click(40,210,draw_grid); // select its first lap
    inspect(92,260,draw_grid); // first 16 m bin
    check(opponent_selected && amber && cyan);
    check(labels.contains("X  200 km/h") && labels.contains("Y  199 km/h") && labels.contains("+1 km/h"));
    click(380,606,draw_grid);
    inspect(1749,660,draw_grid);
    check(labels.contains("-1.000 s") && labels.contains("Delta at 1000 m"));
    inspect(920,660,draw_grid);
    check(labels.contains("--"));
    click(380,606,draw_grid);
    // At the 500 m cursor neither selected lap has any recorded speed.
    inspect(920,260,draw_grid);
    check(labels.contains("X  --") && labels.contains("Y  --") && labels.contains("--"));
    // Outside dismissal must not activate a different control under the popup.
    click(1360,72,draw_grid);
    click(1680,28,draw_grid); // Close
    inspect(900,260,draw_grid);
    check(opponent_selected && cross.open());
    click(1360,72,draw_grid);
    input={};input.keys_pressed[27/8]|=1u<<(27%8);draw_grid();check(cross.open());
    click(30+4*126,72,draw_grid);
    inspect(900,260,draw_grid);
    check(unavailable_hint && cyan && !amber);
    auto roster=multi_fixture::participants(6,.06f);grid->accept(roster,.06);draw_grid();
    check(cross.open()); // unchanged 5-second roster updates never close or reset the UI
    // A valid global rewind hides an opponent's stale future while its metadata is missing.
    auto rewind=fixture::pedals(7,.001f);grid->accept(rewind,.07);draw_grid();
    check(!cross.open() && grid->driver(1).size()==0);
    grid->reset();grid->accept(fixture::session(),0);grid->accept(multi_fixture::participants(1,.01f,22),.01);
    input={};input.keys_pressed[default_hotkey/8]|=1u<<(default_hotkey%8);draw_grid();check(cross.open());
    click(1360,72,draw_grid);
    click(40,155,draw_grid);
    for(int n=0;n<2;++n) click(445,155,draw_grid);
    inspect(510,320,draw_grid);
    check(last_driver_visible);
    click(40,210+48*11,draw_grid);
    input={};draw_grid();
    check(last_driver_selected);
    // First outside click dismisses the picker and preserves focus.
    click(1680,28,draw_grid);
    check(cross.open() && focused);
    click(1360,72,draw_grid);
    click(40,155,draw_grid);
    input={};input.x=380;input.y=300;input.wheel=1;draw_grid();
    input={};input.keys_pressed[27/8]|=1u<<(27%8);draw_grid();check(cross.open());
    input={};last_driver_selected=false;draw_grid();check(last_driver_selected);
    cross.close(&ov);
    grid->reset();grid->accept(fixture::session(),0);
    for(unsigned lap=1;lap<=81;++lap)
        multi_fixture::pair_grid(*grid,lap,lap*.02f,lap,0);
    input={};input.keys_pressed[default_hotkey/8]|=1u<<(default_hotkey%8);draw_grid();
    input={};draw_grid();
    check(std::strcmp(x_summary,"X: Player / lap 78")==0);
    std::cout<<"Panel focus, feature-gating and draw-budget checks passed\n";
}
