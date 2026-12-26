#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <windows.h>
#include <swofty_api.h>
#include "core/udp.hpp"
#include "core/layout.hpp"
#include "core/hud_visibility.hpp"
#include "core/receive_gate.hpp"
#include "perf_probes.hpp"
#include "review_panel.hpp"
#include "live_charge.hpp"
#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>

namespace {
const SwoftyApi* api{};
std::atomic<bool> enabled{true}, bars{true}, paused{false}, reset_requested{false}, recording{true}, hide_in_menus{true};
std::atomic<int> history{5}, width{420}, height{160}, opacity{25}, anchor{0}, horizontal{0}, vertical{0}, review_key{6};
SOCKET sock=INVALID_SOCKET;
input_trace::Feed feed;
input_trace::ReceiveGate receive_gate;
input_trace::review::MultiRecorder recorder;
input_trace::review::Panel review_panel;
input_trace::PerfProbes registered_probes;
std::atomic<bool> profiling{false},debug_enabled{false};
std::atomic<int> graph_axis{0};
input_trace::review::Diagnostics diagnostics;
bool review_supported{};
using PauseQuery=std::uint32_t (*)();
PauseQuery pause_query{};
bool socket_error{}, was_enabled=true;
input_trace::Retry retry;
const SwoftyLive* live{};
input_trace::review::LiveCharge charge;
std::atomic<unsigned> end_reason{0};
unsigned last_end{};
void watch_settings() {
    auto watch=[](const char* id,unsigned type,SwoftySettingFn callback,void* target) {
        SwoftySettingValue value{};
        if(api->setting && api->setting(id,type,&value)) callback(id,&value,target);
        if(api->watch_setting) api->watch_setting(id,callback,target);
    };
    struct Toggle { const char* id; std::atomic<bool>& value; };
    for(auto [id,value]: {Toggle{"enabled",enabled},{"bars",bars},{"profiling",profiling},{"debug",debug_enabled},
                          {"recording",recording},{"hide_in_menus",hide_in_menus}}) {
        watch(id,SWOFTY_SETTING_TOGGLE,[](const char*,const SwoftySettingValue* v,void* target) {
            if(v && v->type==SWOFTY_SETTING_TOGGLE) *static_cast<std::atomic<bool>*>(target)=v->toggle!=0;
        },&value);
    }
    struct Slider { const char* id; std::atomic<int>& value; double low,high; };
    static Slider sliders[]={{"graph_axis",graph_axis,0,2},{"review_key",review_key,6,12},{"history",history,2,15},{"width",width,280,900},
        {"height",height,120,360},{"opacity",opacity,0,100},{"anchor",anchor,0,3},
        {"horizontal",horizontal,0,100},{"vertical",vertical,0,100}};
    for(auto& slider:sliders) {
        watch(slider.id,SWOFTY_SETTING_SLIDER,[](const char*,const SwoftySettingValue* v,void* target) {
            auto& setting=*static_cast<Slider*>(target);
            if(v && v->type==SWOFTY_SETTING_SLIDER && std::isfinite(v->slider))
                setting.value=int(std::clamp(v->slider,setting.low,setting.high));
        },&slider);
    }
}
void reset_event(const SwoftyEvent* e,void*) {
    if(!std::strcmp(e->name,SWOFTY_EVENT_SESSION_END))
        end_reason=e->a==1?2u:e->a==2?3u:1u;
    paused=false;
    reset_requested=true;
}
void pause_event(const SwoftyEvent* e,void*) {
    paused=std::strcmp(e->name,SWOFTY_EVENT_PAUSE)==0;
}
void disconnect() {
    if(sock!=INVALID_SOCKET) {closesocket(sock);sock=INVALID_SOCKET;WSACleanup();}
}
void socket_failed(double now,int error) {
    if(!socket_error) api->log("[input-overlay] UDP 20777 unavailable (%d). Retrying.",error);
    socket_error=true;
    disconnect();
    retry.fail(now);
    feed.trace.unavailable();recorder.transport_gap();
    receive_gate.exhausted();
}
void open_socket(double now) {
    WSADATA w{};
    const int result=WSAStartup(MAKEWORD(2,2),&w);
    if(result!=0) {socket_failed(now,result);return;}
    sock=socket(AF_INET,SOCK_DGRAM,IPPROTO_UDP);
    BOOL exclusive=TRUE;
    u_long nonblock=1;
    sockaddr_in address{}; address.sin_family=AF_INET;
    address.sin_addr.s_addr=htonl(INADDR_LOOPBACK); address.sin_port=htons(20777);
    if(sock==INVALID_SOCKET || setsockopt(sock,SOL_SOCKET,SO_EXCLUSIVEADDRUSE,
       reinterpret_cast<const char*>(&exclusive),sizeof exclusive)==SOCKET_ERROR ||
       ioctlsocket(sock,FIONBIO,&nonblock)==SOCKET_ERROR ||
       bind(sock,reinterpret_cast<sockaddr*>(&address),sizeof address)==SOCKET_ERROR) {
        const int error=WSAGetLastError();
        if(sock==INVALID_SOCKET) WSACleanup();
        socket_failed(now,error);
        return;
    }
    if(socket_error) api->log("[input-overlay] UDP 20777 recovered");
    socket_error=false;retry={};
    receive_gate.exhausted();
}
void paint(SwoftyPaint* p,void*) {
    const bool debug=debug_enabled.load() && review_supported;
    const auto received_before=recorder.received();
    const bool reset=reset_requested.exchange(false);
    if(reset || !was_enabled || (!debug && diagnostics.previous)) diagnostics={};
    if(reset) {
        feed.clear();recorder.reset();charge={};
        if(auto reason=end_reason.exchange(0)) last_end=reason;
        if(review_supported) review_panel.close(api->overlay);
    }
    bool on=enabled.load();
    if(!on) {
        disconnect();
        if(!was_enabled) return;
        retry={};socket_error=false;feed.clear();charge={};
        recorder.set_recording(false); recorder.transport_gap();
        if(review_supported) review_panel.close(api->overlay);
        was_enabled=false; return;
    }
    const auto& perf = registered_probes.for_frame(profiling.load(std::memory_order_relaxed));
    const double now=double(GetTickCount64())/1000;
    if(sock==INVALID_SOCKET && retry.due(now)) open_socket(now);
    if(on!=was_enabled) {feed.clear(); recorder.reset(); receive_gate=input_trace::ReceiveGate{}; was_enabled=on;}
    recorder.set_recording(recording.load());
    feed.trace.set_history(history.load());
    const bool is_paused=pause_query?pause_query()!=0:paused.load();
    if(is_paused) feed.trace.pause(); else feed.trace.resume();
    if(receive_gate.begin(now,reset,is_paused)) { recorder.transport_gap(); if(!is_paused) feed.trace.unavailable(); }
    if(sock!=INVALID_SOCKET) {
        const input_trace::PerfProbes::Scope timing(perf, perf.udp);
        unsigned char packet[2048];
        bool drained=false;
        // Fixed receive budget: no blocking or unbounded drain in render callback.
        for(int n=0;n<128;++n) {
            int got=recv(sock,reinterpret_cast<char*>(packet),sizeof packet,0);
            if(got==SOCKET_ERROR) {
                const int error=WSAGetLastError();
                if(error==WSAEMSGSIZE) { feed.trace.unavailable(); recorder.transport_gap(); continue; }
                if(error==WSAEWOULDBLOCK) { receive_gate.drained(); drained=true; }
                else socket_failed(now,error);
                break;
            }
            const std::span<const unsigned char> bytes{packet,std::size_t(got)};
            if(!is_paused && receive_gate.accept()) {
                recorder.accept(bytes,now,&feed);
            } else if(is_paused && bytes.size()>=29 && (bytes[6]==8 || bytes[6]==11)) {
                recorder.accept(bytes,now);
            }
        }
        if(!drained) { receive_gate.exhausted(); feed.trace.unavailable(); recorder.transport_gap(); }
    }
    feed.tick(now);
    if(!is_paused) charge.read(live,recorder,now);
    float sw=0,sh=0; auto ov=api->overlay; ov->size(p,&sw,&sh);
    if(sw<1 || sh<1) { if(review_supported) review_panel.close(ov); return; }
    const bool review_safe=input_trace::review_interactive(is_paused,recorder.garage(now));
    DWORD foreground_pid=0;
    if(review_supported && review_safe) GetWindowThreadProcessId(GetForegroundWindow(),&foreground_pid);
    if(debug) {
        diagnostics.frame(input_trace::review::review_seconds(),!is_paused && recorder.on_track(now),
                          recorder.received()-received_before);
        diagnostics.status=socket_error?"Retrying":!recorder.session_ready()?"No session":
            is_paused?"Paused":!recorder.fresh_lap(now)?"No lap data":
            feed.trace.state()==input_trace::State::live?"Live":"No pedals";
        diagnostics.last_end=last_end;
        diagnostics.charge_pairs=charge.pairs;
        diagnostics.mean_kj=charge.pairs?charge.total_error_kj/charge.pairs:0;
        diagnostics.native_samples=charge.samples;
    }
    review_panel.paint(api,p,recorder,review_safe,
                       foreground_pid==GetCurrentProcessId(),VK_F1+review_key.load()-1,review_supported,perf,debug?&diagnostics:nullptr,graph_axis.load());
    if(review_panel.open()) return;
    const auto panel=input_trace::layout(sw,sh,width.load(),height.load(),anchor.load(),horizontal.load(),vertical.load());
    const float x=panel.x,y=panel.y,w=panel.w,h=panel.h,scale=panel.scale;
    // Missing telemetry is a text-only state, never an empty or stale graph.
    if(socket_error || feed.trace.state()!=input_trace::State::live) {
        if(input_trace::show_waiting_hud(is_paused,recorder.garage(now)))
            ov->text(p,x+8*scale,y+6*scale,14*scale,0xffffffff,
                     socket_error?"UDP 20777 unavailable - retrying":
                      recorder.session_ready()?"Waiting for UDP pedals":"Waiting for UDP session");
        return;
    }
    if(!input_trace::show_live_hud(hide_in_menus.load(),is_paused,recorder.on_track(now))) return;
    const input_trace::PerfProbes::Scope timing(perf, perf.live_hud);
    ov->rect(p,x,y,w,h,std::uint32_t(opacity.load()*255/100));
    const float gx=x+36*scale, gy=y+48*scale, gw=w-100*scale, gh=h-68*scale;
    for(int i=0;i<3;++i) {
        float yy=gy+gh*i/2;
        ov->line(p,gx,yy,gx+gw,yy,scale,0xffffff30);
    }
    ov->text(p,x+4*scale,gy,12*scale,0xffffffb0,"100");
    ov->text(p,x+12*scale,gy+gh-12*scale,12*scale,0xffffffb0,"0");
    ov->text(p,x+8*scale,y+6*scale,14*scale,0xffffffff,"Throttle / Brake");
    float steering_angle=0;char steering_text[80];
    if(!is_paused && recorder.steering(now,steering_angle))
        std::snprintf(steering_text,sizeof steering_text,"Front-wheel angle: %+.1f deg",steering_angle);
    else std::snprintf(steering_text,sizeof steering_text,"Front-wheel angle: --");
    ov->text(p,x+8*scale,y+24*scale,12*scale,0xb7dfffff,steering_text);
    feed.trace.for_each_segment([&](const auto& from,const auto& to) {
        for(bool brake:{false,true}) {
            auto a=feed.trace.point(from,brake,gw,gh), b=feed.trace.point(to,brake,gw,gh);
            ov->line(p,gx+float(a.x),gy+float(a.y),gx+float(b.x),gy+float(b.y),2*scale,brake?0xff4545ff:0x32e875ff);
        }
    });
    auto last=feed.trace.latest();
    for(int i=0;i<2;++i) {
        const float bx=gx+gw+(8+26*i)*scale;
        const auto colour=i?0xff4545ff:0x32e875ff;
        const float value=last?(i?last->brake:last->throttle):0;
        if(bars.load()) {
            ov->rect(p,bx,gy,16*scale,gh,0xffffff18);
            if(last) ov->rect(p,bx,gy+gh*(1-value),16*scale,gh*value,colour);
        }
        char label[16];
        if(last) std::snprintf(label,sizeof label,"%d",int(std::lround(value*100)));
        else std::snprintf(label,sizeof label,"--");
        ov->text(p,bx,gy+gh+3*scale,11*scale,colour,label);
    }
}
bool registered=false;
void register_overlay(double,void*) {
    if(!registered && api->overlay->available()) {
        registered=api->overlay->on_paint(paint,nullptr,nullptr)==SWOFTY_ASSET_OK;
        if(registered) api->log("[input-overlay] overlay registered");
    }
}
void* allocate_review_pages(std::size_t bytes) {
    auto* memory=VirtualAlloc(nullptr,bytes,MEM_RESERVE|MEM_COMMIT,PAGE_READWRITE);
    if(!memory) return nullptr;
    // Commit charge alone does not populate a working set. Take the initial
    // demand-zero faults during addon load, before registering the paint callback.
    SYSTEM_INFO system{};
    GetSystemInfo(&system);
    auto* pages=static_cast<volatile unsigned char*>(memory);
    for(std::size_t offset=0;offset<bytes;offset+=system.dwPageSize)
        pages[offset]=0;
    return memory;
}
void release_review_pages(void* pages) { VirtualFree(pages,0,MEM_RELEASE); }
void start() {
    HMODULE core=GetModuleHandleW(L"swofty_core.dll");
    if (core) {
        auto get_live=std::bit_cast<SwoftyCoreLiveFn>(GetProcAddress(core,"SwoftyCoreLive"));
        if(get_live) live=get_live();
        using Probes = input_trace::PerfProbes;
        registered_probes = Probes::create(
            std::bit_cast<Probes::Register>(GetProcAddress(core, "SwoftyPerfProbe")),
            std::bit_cast<Probes::Enter>(GetProcAddress(core, "SwoftyPerfEnter")),
            std::bit_cast<Probes::Leave>(GetProcAddress(core, "SwoftyPerfLeave")));
    }
    using VersionQuery=std::uint32_t (*)();
    auto version=core?std::bit_cast<VersionQuery>(GetProcAddress(core,"SwoftyCoreOverlayVersion")):nullptr;
    pause_query=core?std::bit_cast<PauseQuery>(GetProcAddress(core,"SwoftyCorePauseReasons")):nullptr;
    review_supported=version && version()>=3;
    if(review_supported && !recorder.initialize(allocate_review_pages,release_review_pages)) { review_supported=false; api->log("[input-overlay] review pool allocation failed; live overlay remains enabled"); }
    if(!review_supported) api->log("[input-overlay] lap review needs overlay input v3; live overlay remains enabled");
    watch_settings();
    api->log("[input-overlay] live HUD hidden in menus by default; requires fresh UDP lap data while driving");
    for(auto event:{SWOFTY_EVENT_SESSION_START,SWOFTY_EVENT_SESSION_END})
        api->events->subscribe(event,reset_event,nullptr,nullptr);
    for(auto event:{SWOFTY_EVENT_PAUSE,SWOFTY_EVENT_RESUME})
        api->events->subscribe(event,pause_event,nullptr,nullptr);
    int result=api->events->on_frame(register_overlay,nullptr,nullptr);
    api->log("[input-overlay] overlay registration %d; enable UDP 2025 or 2026 to 127.0.0.1:20777",result);
}
}
extern "C" __declspec(dllexport) const uint32_t SwoftyAddonApi=5;
extern "C" __declspec(dllexport) int SwoftyAddonInit(const SwoftyApi* a) {
    if(!a || a->version<5 || !a->overlay || !a->events || !a->register_mixins || !a->log) return 0;
    api=a;
    static const SwoftyMixin load={nullptr,SWOFTY_MIXIN_ON_LOAD,0,reinterpret_cast<void*>(&start),nullptr};
    return a->register_mixins(&load,1);
}
