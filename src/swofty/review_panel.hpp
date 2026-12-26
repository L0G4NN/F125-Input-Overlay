#pragma once
#include "perf_probes.hpp"
#include "dominance_panel.hpp"
#include "core/review_plot.hpp"
#include "core/multi_review.hpp"
// Included by the Windows adapter. All methods are called by its render owner.
namespace input_trace::review {
// RRGGBBAA palette shared by every review control and trace.
struct Theme {
    static constexpr std::uint32_t background=0x191c20f5, surface=0x202327fa,
        control=0x20262eff, hover=0x303944ff, border=0x515a65ff,
        muted=0xaeb7c2ff, foreground=0xf2f4f7ff,
        x=0x23dceaff, y=0xffbd59ff, grid=0xffffff20;
};
class Panel {
public:
    void close(const SwoftyOverlay* ov) {
        if(open_) ov->focus(0);
        open_=false; dragging_=false; dropdown_=-1;
    }
    bool open() const { return open_; }
    void paint(const SwoftyApi* api,SwoftyPaint* paint,const MultiRecorder& r,
               bool safe,bool active_window,int hotkey,bool supported,
               const PerfProbes& perf = {},Diagnostics* debug=nullptr,int axis=0) {
        if(!supported) return; // Never access v3 fields without runtime feature detection.
        const bool debug_available=debug!=nullptr;
        if(!debug_available || generation_!=r.generation()) debug_hidden_=false;
        if(debug_hidden_) debug=nullptr;
        auto ov=api->overlay;
        if(generation_!=r.generation()) { close(ov); map_.clear(); generation_=r.generation(); x_=y_=-1; xd_=yd_=r.player_index(); scroll_=0; view_end_=0; }
        if(!safe || !active_window || !r.available()) { close(ov); return; }
        SwoftyInput in{}; in.size=sizeof in;
        if(ov->input(paint,&in)!=SWOFTY_ASSET_OK) { close(ov); return; }
        if(open_ && !in.focused) { close(ov); return; } // Another addon owns focus; never reclaim it.
        if(key(in,hotkey)) {
            if(open_) { close(ov); return; }
            int result=ov->focus(1);
            if(result!=SWOFTY_ASSET_OK) { ov->focus(0); return; } // LATE can still grant ownership.
            open_=true;
            if(x_<0) {
                const auto& driver=r.driver(xd_);
                for(int i=int(driver.size())-1;i>=0;--i) {
                    if(!driver.lap(i).limited) { x_=i; break; }
                }
            }
            return; // Wait for our own focused snapshot before interacting.
        }
        if(!open_) return;
        if(key(in,VK_ESCAPE)) { if(dropdown_>=0) dropdown_=-1; else close(ov); return; }
        const PerfProbes::Scope paint_timing(perf, perf.review);
        float sw=0,sh=0; ov->size(paint,&sw,&sh);
        float scale=std::min(sw/1920,sh/1080);
        if(scale<=0) { close(ov); return; }
        // All following coordinates are in a 1920x1080 design, centred on screen.
        float ox=(sw-1800*scale)/2, oy=(sh-940*scale)/2;
        if(debug) oy+=60*scale;
        ReviewDraw draw{ov,paint,ox,oy,scale};
        const double started=debug?review_seconds():0.;
        bool rebuilt=false;
        float mx=(in.x-ox)/scale, my=(in.y-oy)/scale;
        bool click=(in.pressed&SWOFTY_MOUSE_LEFT)!=0;
        auto inside=[&](float x,float y,float w,float h){return mx>=x && mx<x+w && my>=y && my<y+h;};
        auto rect=[&](float x,float y,float w,float h,std::uint32_t c){draw.rect(x,y,w,h,c);};
        auto text=[&](float x,float y,const char* s,std::uint32_t c=0xffffffff){draw.text(x,y,18,c,s);};
        auto button=[&](float x,float y,float w,const char* label,std::uint32_t accent=Theme::border){
            rect(x,y,w,32,accent);
            rect(x+1,y+1,w-2,30,inside(x,y,w,32)?Theme::hover:Theme::control);
            text(x+8,y+4,label,Theme::foreground);
            return click&&inside(x,y,w,32);
        };
        rect(0,0,1800,940,Theme::background);
        rect(0,0,1800,1,Theme::border);
        rect(20,54,1760,1,Theme::border);
        rect(20,112,1760,1,Theme::border);
        rect(20,878,1760,1,Theme::border);
        char key_label[16];
        std::snprintf(key_label,sizeof key_label,"F%d",hotkey-0x6f);
        rect(20,10,62,32,Theme::border);rect(21,11,60,30,Theme::control);
        text(30,14,key_label);
        draw.text(96,6,30,Theme::foreground,"Lap review");
        const auto* circuit=r.circuit();
        if(circuit) text(320,16,circuit->name,Theme::muted);
        else if(r.track_key().id) {
            char track[52];
            std::snprintf(track,sizeof track,"%.43s",r.track_key().key);
            text(320,16,track,Theme::muted);
        }
        const bool popup_was_open=dropdown_>=0;
        const bool pressed=click;
        if(popup_was_open) click=false;
        // Apply visibility on the next paint so this click uses the current layout.
        if(debug_available && button(1520,12,138,debug_hidden_?"Debug OFF":"Debug ON",
                                     debug_hidden_?Theme::border:Theme::x))
            debug_hidden_=!debug_hidden_;
        if(button(1670,12,110,"Close")) {close(ov);return;}
        const char* pages[]={"Speed","Inputs","Gear","ERS","Wheel slip","Aero height","Dominance"};
        for(int i=0;i<7;++i) {
            const float tx=20+i*126.f;
            if(button(tx,68,121,pages[i],i==page_?Theme::foreground:Theme::border)) {
                page_=i;
            }
            if(page_==i) rect(tx,97,121,3,Theme::foreground);
        }
        std::optional<DominanceColours> colours;
        if(page_==6) colours.emplace(r);
        unsigned accents[]={Theme::x,Theme::y};
        if(colours && xd_!=yd_ && colours->driver[xd_] && colours->driver[yd_] &&
           colours->driver[xd_]!=colours->driver[yd_]) {
            accents[0]=colours->driver[xd_];accents[1]=colours->driver[yd_];
        }
        const auto& rx=r.driver(xd_);const auto& ry=r.driver(yd_);
        for(int side=0;side<2;++side) {
            const auto& driver=side?ry:rx;
            const int selected=side?y_:x_;
            const auto car=side?yd_:xd_;
            const float x=side?1348:908;
            const auto colour=accents[side];
            char label[96];
            if(selected>=0 && std::size_t(selected)<driver.size())
                std::snprintf(label,sizeof label,"%c: %.20s / lap %u",side?'Y':'X',r.driver_name(car),driver.lap(selected).number);
            else std::snprintf(label,sizeof label,"%c: %.20s / no lap",side?'Y':'X',r.driver_name(car));
            if(selected>=0 && std::size_t(selected)<driver.size()) {
                const auto ms=driver.lap(selected).time_ms;
                char time[40];
                if(ms) std::snprintf(time,sizeof time,"%c lap time   %u:%02u.%03u",side?'Y':'X',ms/60000,(ms/1000)%60,ms%1000);
                else std::snprintf(time,sizeof time,"%c lap time   --:--.---",side?'Y':'X');
                text(side && debug_available ? 1214.f : x,16,time,colour);
            }
            rect(x,64,428,40,Theme::border);
            rect(x+1,65,426,38,inside(x,64,428,40)?Theme::hover:Theme::control);
            rect(x+12,82,30,4,colour);text(x+52,72,label);text(x+400,72,"v",Theme::muted);
            if(pressed && inside(x,64,428,40)) {
                dropdown_=dropdown_==side?-1:side;
                choosing_driver_=false;scroll_=std::max(0,selected-5);dragging_=false;
            }
        }
        const bool modal=popup_was_open || dropdown_>=0;
        const auto menu_wheel=in.wheel;
        if(modal) {click=false;in.wheel=0;dragging_=false;}
        if(button(1190,890,180,"Clear comparison")) {y_=-1;}
        if(page_==6) {
            rebuilt=map_.paint(draw,r,xd_,x_,yd_,y_,*colours,accents[0],accents[1],button,mx,my,click,modal,debug);
        } else {
            if(button(1390,890,150,"Reset view")) {view_begin_=0;view_end_=r.length();}
            if(page_!=0 && button(1560,890,220,split_?"View: separate":"View: overlay")) split_=!split_;
            if(view_end_<=view_begin_ || view_end_>r.length()) {view_begin_=0;view_end_=r.length();}
            if(page_==4 && button(930,890,250,wheel_names_[wheel_])) {wheel_=(wheel_+1)%4;}
            int channel0=-1,channel1=-1;
            const bool speed=page_==0, pedals=page_==1;
            const bool separate=split_ && !speed;
            const char* title0="Throttle (%)",*title1="Brake (%)";
            if(page_==2) {channel0=0;channel1=1;title0="Speed (km/h)";title1="Gear (-1 reverse, 0 neutral)";}
            if(page_==3) {channel0=2;channel1=3;title0="MGU-K power (kW)";title1="Energy deployed this lap (MJ)";}
            if(page_==4) {channel0=4+wheel_;channel1=8+wheel_;title0="Wheel slip ratio (signed)";title1="Wheel slip angle (raw)";}
            if(page_==5) {channel0=12;channel1=13;title0="Front plank height (raw)";title1="Rear plank height (raw)";}
            const float gx=90,gw=1660,gy=180,gh=speed?360:250,gy2=speed?630:520,lower_h=speed?140:250;
            rect(20,gy-44,1760,gh+80,Theme::surface);
            rect(20,gy2-44,1760,lower_h+80,Theme::surface);
            if(speed) {
                // Handle the header button before building the plot so the title,
                // button and data all change on the same frame.
                constexpr float toggle_x=320, toggle_w=200;
                const float toggle_y=gy2-39;
                if(click && inside(toggle_x,toggle_y,toggle_w,32)) timing_=!timing_;
                button(toggle_x,toggle_y,toggle_w,timing_?"Show speed diff.":"Show lap delta (s)",Theme::x);
                title0="Speed (km/h)";
                title1=timing_?"Lap delta (X - Y, s)":"Speed difference (X - Y, km/h)";
                if(timing_) text(toggle_x+toggle_w+24,gy2-36,"Negative = X ahead     Positive = Y ahead",Theme::muted);
            }
            if(page_==3) {
                constexpr const char* labels[]={"Deployed","Stored MJ","Charge %"};
                constexpr int channels[]={3,int(store_mj),int(native_soc)};
                constexpr const char* titles[]={"Energy deployed this lap (MJ)","Battery energy (MJ)","Battery charge (%)"};
                for(int i=0;i<3;++i)
                    if(button(368+136*i,gy2-39,128,labels[i],ers_view_==i?Theme::x:Theme::border)) ers_view_=i;
                channel1=channels[ers_view_];title1=titles[ers_view_];
                if(ers_view_==2) text(807,gy2-36,"Local player only   /   Requires Swofty Live ERS",Theme::muted);
            }
            const bool over=!modal && (inside(gx,gy,gw,gh) || inside(gx,gy2,gw,lower_h));
            float fraction=std::clamp((mx-gx)/gw,0.f,1.f);
            if(in.wheel && over && r.length()>0) {
                float span=view_end_-view_begin_, centre=view_begin_+fraction*span;
                span=std::clamp(span*(in.wheel>0?.8f:1.25f),std::min(20.f,r.length()),r.length());
                view_begin_=std::clamp(centre-fraction*span,0.f,r.length()-span); view_end_=view_begin_+span;
            }
            if(click && over) { dragging_=true; drag_x_=mx; drag_begin_=view_begin_; }
            if(!(in.buttons&SWOFTY_MOUSE_LEFT)) dragging_=false;
            if(dragging_) {
                float span=view_end_-view_begin_;
                view_begin_=std::clamp(drag_begin_-(mx-drag_x_)/gw*span,0.f,std::max(0.f,r.length()-span));
                view_end_=view_begin_+span;
            }
            auto finish_time=[&](const Recorder& recorder,int selected) {
                return timing_ && speed && selected>=0 && std::size_t(selected)<recorder.size()?
                    recorder.lap(selected).time_ms:0u;
            };
            const PlotView view{generation_,xd_,yd_,x_,y_,page_,channel0,channel1,view_begin_,view_end_,timing_,
                                finish_time(rx,x_),finish_time(ry,y_)};
            if(view!=plotted_) {
                rebuilt=true;
                const double start=debug?review_seconds():0.;
                const PerfProbes::Scope rebuild_timing(perf, perf.rebuild);
                if(speed) plot_.build_speed(rx,x_,ry,y_,view_begin_,view_end_,timing_);
                else plot_.build(rx,x_,ry,y_,view_begin_,view_end_,channel0,channel1);
                plot_.fit_geometry(speed,page_==2);
                if(speed || page_==2) {
                    const float step=tick_step(std::max(1.f,plot_.high[0]/7));
                    speed_intervals_=std::max(1,int(std::ceil(plot_.high[0]/step)));
                    plot_.high[0]=speed_intervals_*step;
                }
                if(speed) {
                    const float units=timing_?1000.f:1.f;
                    plot_.high[1]=2*tick_step(std::max(1.f,plot_.high[1]*units/2))/units;
                    plot_.low[1]=-plot_.high[1];
                    paired_speed_=std::any_of(std::begin(plot_.series[1]),plot_.series[1]+plot_.width,
                        [](const Column& c){return c.valid;});
                }
                if(page_>=3) for(unsigned c=0;c<2;++c) {
                    auto& lo=plot_.low[c];
                    auto& hi=plot_.high[c];
                    const float step=tick_step((hi-lo)/6);
                    lo=std::floor(lo/step)*step;
                    hi=std::ceil(hi/step)*step;
                    intervals_[c]=std::max(1,int(std::round((hi-lo)/step)));
                }
                plotted_=view;
                if(debug) debug->rebuild=float((review_seconds()-start)*1000);
            }
            auto height=[&](unsigned channel){return channel?lower_h:gh;};
            auto lane_top=[&](unsigned series){
                const unsigned channel=series%2;
                return (channel?gy2:gy)+(separate && series>=2?height(channel)/2+12:0);
            };
            auto lane_height=[&](unsigned channel){return separate?height(channel)/2-12:height(channel);};
            for(unsigned channel=0;channel<2;++channel) {
                const float top=channel?gy2:gy;
                text(32,top-36,channel?title1:title0);
            }
            for(unsigned s=0;s<(separate?4u:2u);++s) {
                const unsigned channel=s%2;
                const float top=lane_top(s),lane=lane_height(channel);
                if(separate) text(gx-65,top+lane/2,s<2?"X":"Y",s<2?Theme::x:Theme::y);
                const float range=plot_.high[channel]-plot_.low[channel];
                const int intervals=speed?(channel?4:speed_intervals_):pedals?4:
                    page_==2?(channel?9:speed_intervals_):intervals_[channel];
                const int stride=separate && intervals>4?(intervals+2)/3:1;
                for(int tick=0;tick<=intervals;++tick) {
                    if(tick%stride && tick!=intervals) continue;
                    if(tick!=intervals && (intervals-tick)*lane/intervals<20) continue;
                    float value=plot_.high[channel]-range*tick/intervals;
                    if(page_==2 && channel==1) value=std::round(value);
                    if(std::abs(value)<range*.00001f) value=0;
                    const float y=top+(plot_.high[channel]-value)/range*lane;
                    const auto colour=speed && channel && tick==intervals/2?Theme::muted:Theme::grid;
                    draw.line(gx,y,gx+gw,y,1,colour);
                    char label[24];
                    if(pedals) std::snprintf(label,sizeof label,"%.0f%%",value*100);
                    else if(channel && channel1==int(native_soc)) std::snprintf(label,sizeof label,"%.0f%%",value);
                    else if(speed && timing_ && channel)
                        std::snprintf(label,sizeof label,value>0?"+%.3g":"%.3g",tick==2?0.f:value);
                    else if(speed) std::snprintf(label,sizeof label,channel && value>0?"+%.0f":"%.0f",value);
                    else std::snprintf(label,sizeof label,"%.6g",value);
                    draw.text(gx-(speed && timing_ && channel?66:48),y-8,14,Theme::muted,label);
                }
            }
            auto norm=[&](float value,unsigned channel) {return std::clamp((value-plot_.low[channel])/(plot_.high[channel]-plot_.low[channel]),0.f,1.f);};
            // Geometry and resolution are fixed until the next cached view rebuild.
            for(unsigned s=0;s<4;++s) for(unsigned c=0;c<plot_.width;++c) {
                const auto& v=plot_.series[s][c];
                if(!v.valid) continue;
                const auto colour=speed && s==1?Theme::foreground:s<2?Theme::x:Theme::y;
                const float top=lane_top(s),lane=lane_height(s%2);
                float xx=gx+gw*(float(c)+.5f)/plot_.width;
                // The opaque selector covers this slice and needs its own glyph budget.
                if(dropdown_>=0 && xx<575) continue;
                if(v.previous>=0 && !v.broken) {
                    const auto& prev=plot_.series[s][v.previous];
                    if(!prev.broken) {
                        float px=gx+gw*(float(v.previous)+.5f)/plot_.width;
                        draw.line(px,top+lane*(1-norm(prev.last,s%2)),
                                 xx,top+lane*(1-norm(channel1==1 && s%2?prev.last:v.first,s%2)),2,colour);
                    }
                }
                // Extrema preserve brief pedal spikes; connections follow the upper
                // envelope, with no smoothing or interpolation over an input gap.
                float lo=v.lo,hi=v.hi;
                if(channel1==1 && s%2 && v.previous>=0 && !v.broken && !plot_.series[s][v.previous].broken) {
                    lo=std::min(lo,plot_.series[s][v.previous].last);hi=std::max(hi,plot_.series[s][v.previous].last);
                }
                float y0=top+lane*(1-norm(hi,s%2)), y1=top+lane*(1-norm(lo,s%2));
                if(y0==y1) {
                    if(v.previous<0 || v.broken || plot_.series[s][v.previous].broken)
                        rect(xx-1,y0-1,2,2,colour);
                } else draw.line(xx,y0,xx,y1,2,colour);
            }
            // Sector locations come from Session data, never inferred from thirds.
            for(unsigned sector=0;sector<2;++sector) {
                float distance=r.sector(sector);
                if(distance<=0 || distance<view_begin_ || distance>view_end_) continue;
                float xx=gx+gw*(distance-view_begin_)/(view_end_-view_begin_);
                for(float top:{gy,gy2}) for(float dy=0;dy<(top==gy?gh:lower_h);dy+=16)
                    draw.line(xx,top+dy,xx,top+std::min(dy+8,top==gy?gh:lower_h),1,0xffffff80);
                text(xx+4,gy+4,sector?"S3":"S2");
            }
            char info[200];
            bool have_turns=false;
            if(circuit && axis!=1 && view_end_>view_begin_) {
                float last=-100;
                for(unsigned i=0;i<circuit->turns;++i) {
                    float d=circuit->markers[i]*.001f*r.length();
                    if(d<view_begin_ || d>view_end_) continue;
                    float xx=gx+gw*(d-view_begin_)/(view_end_-view_begin_);
                    // Keep the tick at the measured distance. Nudge close labels
                    // apart within half a label width before hiding a collision.
                    const float label_x=std::max(xx,last+28);
                    if(label_x-xx>14 || label_x>gx+gw+1) continue;
                    last=label_x;have_turns=true;
                    std::snprintf(info,sizeof info,"T%u",i+1);
                    for(float yy:{gy+gh,gy2+lower_h}) {
                        draw.line(xx,yy,xx,yy+5,1,Theme::muted);
                        draw.text(label_x-10,yy+5,14,Theme::foreground,info);
                    }
                }
                if(have_turns) draw.text(540,19,14,Theme::muted,"Approx. turns");
            }
            for(int tick=0;tick<=4;++tick) {
                const float xx=gx+gw*float(tick)/4;
                const float distance=view_begin_+(view_end_-view_begin_)*float(tick)/4;
                std::snprintf(info,sizeof info,"%.0f m",distance);
                for(float top:{gy,gy2}) {
                    const float h=top==gy?gh:lower_h;
                    draw.line(xx,top,xx,top+h,1,Theme::grid);
                    if(!have_turns || axis==2) draw.text(xx-(tick==4?65:0),top+h+(have_turns?20:8),14,Theme::muted,info);
                    else if(tick==4) for(int a=0;a<4;++a) for(int b=0;b<4;++b)
                        draw.rect(xx+8+a*3,top+h+7+b*3,3,3,(a+b)%2?Theme::foreground:Theme::border);
                }
            }
            if(speed && !paired_speed_) {
                const char* hint=x_<0 || y_<0?"Choose two laps to compare.":timing_?
                    "No shared lap timing in this range.":"No shared speed coverage in this range.";
                text(gx+70,gy2+12,hint,Theme::muted);
            }
            if(over) {
                for(float top:{gy,gy2}) draw.line(gx+fraction*gw,top,gx+fraction*gw,top+(top==gy?gh:lower_h),1,0xffffff90);
                float d=view_begin_+fraction*(view_end_-view_begin_);
                if(speed) {
                    std::snprintf(info,sizeof info,"%.0f m",d);
                    text(gx+350,816,info,Theme::foreground);
                    const auto bin=unsigned(std::min(d,std::max(0.f,r.length()-.001f))/16);
                    std::optional<ExtraBlock::Sample> x;
                    if(x_>=0 && std::size_t(x_)<rx.size()) x=rx.extra(rx.lap(x_),0,bin);
                    std::optional<ExtraBlock::Sample> y;
                    if(y_>=0 && std::size_t(y_)<ry.size()) y=ry.extra(ry.lap(y_),0,bin);
                    const float cursor=gx+fraction*gw;
                    const float tooltip=cursor+174<=gx+gw?cursor+8:cursor-166;
                    auto readout=[&](float top,const char* label,std::uint32_t colour) {
                        rect(tooltip,top,158,28,Theme::control);
                        text(tooltip+8,top+2,label,colour);
                    };
                    if(x) std::snprintf(info,sizeof info,"X  %.0f km/h",x->hi);
                    else std::snprintf(info,sizeof info,"X  --");
                    readout(gy+12,info,Theme::x);
                    if(y) std::snprintf(info,sizeof info,"Y  %.0f km/h",y->hi);
                    else std::snprintf(info,sizeof info,"Y  --");
                    readout(gy+40,info,Theme::y);
                    if(timing_) {
                        // Snap the time readout to the closest visible timing marker.
                        const float end=rx.section_end(bin);
                        const unsigned marker=bin && bin*16.f>view_begin_ &&
                            (end>view_end_ || d-bin*16.f<end-d)?bin-1:bin;
                        const auto tx=x_>=0 && std::size_t(x_)<rx.size()?rx.elapsed(rx.lap(x_),marker):std::nullopt;
                        const auto ty=y_>=0 && std::size_t(y_)<ry.size()?ry.elapsed(ry.lap(y_),marker):std::nullopt;
                        std::snprintf(info,sizeof info,"Delta at %.0f m",rx.section_end(marker));
                        text(gx+500,816,info,Theme::muted);
                        if(tx && ty && rx.section_end(marker)<=view_end_)
                            std::snprintf(info,sizeof info,"%+.3f s",(tx->hi-ty->hi)/1000.f);
                        else std::snprintf(info,sizeof info,"--");
                    } else if(x && y) std::snprintf(info,sizeof info,"%+.0f km/h",x->hi-y->hi);
                    else std::snprintf(info,sizeof info,"--");
                    readout(gy2+8,info,Theme::foreground);
                } else {
                    auto bi=std::size_t(std::max(0.f,d/2));
                    for(int which=0;which<2;++which) {
                        const auto& selected=which?ry:rx;
                        int sel=which?y_:x_;
                        if(pedals) {
                            const auto b=sel>=0 && std::size_t(sel)<selected.size()?selected.bin(selected.lap(std::size_t(sel)),bi):std::nullopt;
                            if(b) std::snprintf(info,sizeof info,"%c @ %.0f m: throttle %.0f-%.0f%%  brake %.0f-%.0f%%",which?'Y':'X',d,b->throttle_min*100,b->throttle_max*100,b->brake_min*100,b->brake_max*100);
                            else std::snprintf(info,sizeof info,"%c @ %.0f m: -- (no coverage)",which?'Y':'X',d);
                        } else {
                            std::optional<ExtraBlock::Sample> a;
                            if(sel>=0 && std::size_t(sel)<selected.size()) a=selected.extra(selected.lap(std::size_t(sel)),unsigned(channel0),unsigned(d/16));
                            std::optional<ExtraBlock::Sample> b;
                            if(sel>=0 && std::size_t(sel)<selected.size()) b=selected.extra(selected.lap(std::size_t(sel)),unsigned(channel1),unsigned(d/16));
                            char av[48]="--",bv[48]="--";
                            if(a && page_==2) std::snprintf(av,sizeof av,"%.0f km/h",a->hi);
                            else if(a) std::snprintf(av,sizeof av,"%.4f to %.4f",a->lo,a->hi);
                            if(b && channel1==int(native_soc)) std::snprintf(bv,sizeof bv,"%.1f to %.1f%%",b->lo,b->hi);
                            else if(b) std::snprintf(bv,sizeof bv,"%.4f to %.4f",b->lo,b->hi);
                            std::snprintf(info,sizeof info,"%c @ %.0f m: upper %s | lower %s",which?'Y':'X',d,av,bv);
                        }
                        text(gx,810+which*26.f,info,which?Theme::y:Theme::x);
                    }
                }
            }
            const int hint_page=speed?1:page_==1?0:page_-1;
            for(unsigned side=0;side<2;++side) {
                const char* hint=r.driver_hint(side?yd_:xd_,hint_page);
                if(*hint) {
                    char note[128];std::snprintf(note,sizeof note,"%c: %s",side?'Y':'X',hint);
                    text(920,812+side*24.f,note,Theme::muted);
                }
            }
            char shortcut[48];
            std::snprintf(shortcut,sizeof shortcut,"F%d / Esc  Close review",hotkey-0x6f);
            text(20,894,shortcut,Theme::muted);
            text(315,894,"Wheel to zoom   Drag to pan",Theme::muted);
            if(page_!=4) text(610,894,"Controllers/wheels still reach the game.",Theme::muted);
            if(speed) text(32,816,timing_?"Lap delta every 16 m":"Peak speed per 16 m bin",Theme::muted);
        }
        if(dropdown_>=0) {
            // Draw the selector last so it owns all pointer input above the plots.
            const int side=dropdown_;
            const unsigned car=side?yd_:xd_;
            const auto& driver=r.driver(car);
            const int chosen=side?y_:x_;
            const int count=choosing_driver_?int(r.driver_count()):int(driver.size());
            constexpr int rows=12;
            const int last=std::max(0,count-rows);
            scroll_=std::clamp(scroll_,0,last);
            rect(12,126,565,734,Theme::border);
            rect(13,127,563,732,Theme::surface);
            if(menu_wheel && inside(12,126,565,734)) scroll_=std::clamp(scroll_-(menu_wheel>0?3:-3),0,last);
            click=pressed && popup_was_open;
            if(button(20,145,235,choosing_driver_?"Back to laps":"Change driver")) {
                choosing_driver_=!choosing_driver_;
                scroll_=0;
                if(choosing_driver_) for(unsigned i=0;i<r.driver_count();++i) {
                    if(r.driver_index(i)==car) {scroll_=std::clamp(int(i)-5,0,std::max(0,int(r.driver_count())-rows));break;}
                }
                return;
            }
            if(button(285,145,125,"Previous")) scroll_=std::max(0,scroll_-rows);
            if(button(430,145,125,"Next")) scroll_=std::min(last,scroll_+rows);
            for(int row=0;row<rows && scroll_+row<count;++row) {
                const int i=scroll_+row;
                const float yy=200+row*48.f;
                char label[112];
                const auto option=choosing_driver_?r.driver_index(unsigned(i)):car;
                const bool selected=choosing_driver_?car==option:i==chosen;
                if(choosing_driver_) std::snprintf(label,sizeof label,"%02u  %.32s",option+1,r.driver_name(option));
                else {
                    const auto& lap=driver.lap(i);
                    char time[24]="Time unknown";
                    if(lap.time_ms) std::snprintf(time,sizeof time,"%u:%02u.%03u",lap.time_ms/60000,(lap.time_ms/1000)%60,lap.time_ms%1000);
                    std::snprintf(label,sizeof label,"Lap %u   %s   %s%s%s",lap.number,time,
                        lap.invalid?"Invalid ":"",lap.partial?"Partial ":"",lap.limited?"No trace":lap.out?"Out lap":lap.in?"In lap":"");
                }
                if(button(20,yy,535,label,selected?accents[side]:Theme::border)) {
                    if(choosing_driver_) {
                        if(side) {if(yd_!=option) y_=-1;yd_=option;}
                        else {if(xd_!=option) x_=-1;xd_=option;}
                        choosing_driver_=false;scroll_=0;
                    } else {
                        if(side) y_=i;else x_=i;
                        dropdown_=-1;
                    }
                    break;
                }
            }
            if(!count) text(20,205,!r.recording()?"Recording disabled.":!r.session_ready()?"Waiting for session data.":"No completed laps for this driver.",Theme::muted);
            char capacity[110];
            std::snprintf(capacity,sizeof capacity,"%u detailed laps per driver; later laps: timing only.",r.detailed_lap_capacity());
            if(r.session_ready()) text(20,818,r.metadata_limit()?"Lap metadata limit reached.":capacity,Theme::muted);
            if(click && !inside(12,126,565,734) && !inside(908,64,868,40)) dropdown_=-1;
        }
        if(debug) {
            draw.debug(r,*debug,page_==6?map_.data.count:plot_.width,page_==6,rebuilt);
            debug->cost=float((review_seconds()-started)*1000);
        }
    }
private:
    MapPanel map_{};
    static float tick_step(float desired) {
        const float unit=std::pow(10.f,std::floor(std::log10(std::max(.000001f,desired))));
        if(desired<=unit) return unit;
        if(desired<=2*unit) return 2*unit;
        if(desired<=5*unit) return 5*unit;
        return 10*unit;
    }
    static bool key(const SwoftyInput& i,int vk) { return vk>0 && vk<256 && (i.keys_pressed[vk/8]&(1u<<(vk%8))); }
    static constexpr const char* wheel_names_[4]={"Wheel: rear left","Wheel: rear right","Wheel: front left","Wheel: front right"};
    int page_{},ers_view_{},wheel_{},dropdown_{-1};
    struct PlotView {
        unsigned generation,driver_x,driver_y;
        int lap_x,lap_y,page,channel0,channel1;
        float begin,end; bool timing;
        unsigned finish_x,finish_y;
        bool operator==(const PlotView&) const = default;
    };
    std::optional<PlotView> plotted_;
    Plot plot_{};
    unsigned generation_{},xd_{},yd_{};
    int speed_intervals_{1},intervals_[2]{1,1};
    bool choosing_driver_{},paired_speed_{},timing_{};
    int x_{-1},y_{-1},scroll_{};
    float view_begin_{},view_end_{},drag_x_{},drag_begin_{};
    bool debug_hidden_{},open_{},dragging_{},split_{};
};
}
