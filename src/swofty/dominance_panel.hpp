#pragma once
#include "review_debug.hpp"
#include "dominance_colours.hpp"
#include "core/dominance.hpp"

namespace input_trace::review {
// The layout is in logical panel coordinates. Mouse motion, lap changes,
// resizing and team colours do not change the circuit or its turn positions.
struct MapGeometry {
    struct Part {Point end;float inv;bool hairpin;};
    Point points[289]{},placed[32]{};
    Part parts[288]{};
    unsigned owners[288]{},lines{},generation{},count{};
    const Point* source{};
    void prepare(const Dominance& data,const Point* path,const Circuit* circuit,unsigned epoch) {
        unsigned n=data.count;
        if(source==path && generation==epoch && count==n) return;
        source=path;generation=epoch;count=n;lines=0;
        if(!path || !n) return;
        float left=path[0].x,right=left,top=path[0].y,bottom=top;
        for(int i=1;i<192;++i) {
            left=std::min(left,path[i].x);right=std::max(right,path[i].x);
            top=std::min(top,path[i].y);bottom=std::max(bottom,path[i].y);
        }
        bool rotate=bottom-top>right-left;
        float w=rotate?bottom-top:right-left,h=rotate?right-left:bottom-top;
        float scale=std::min(990.f/std::max(.01f,w),410.f/std::max(.01f,h));
        auto point=[&](float u) {
            unsigned k=unsigned(u);
            auto a=path[k%192],b=path[(k+1)%192];
            float px=(a.x+(b.x-a.x)*(u-k)-(left+right)/2)*scale;
            float py=(a.y+(b.y-a.y)*(u-k)-(top+bottom)/2)*scale;
            return Point{580+(rotate?-py:px),464+(rotate?px:py)};
        };

        points[0]=point(0);
        for(unsigned i=0;i<n;++i) {
            float start=data.distance(i)*192/data.length;
            float finish=i+1==n?192.f:data.distance(i+1)*192/data.length;
            for(unsigned j=unsigned(start)+1;;++j) {
                auto a=points[lines],b=point(std::min(float(j),finish));
                owners[lines]=i;points[++lines]=b;
                float dx=b.x-a.x,dy=b.y-a.y;
                const float len2=std::max(.001f,dx*dx+dy*dy);
                auto& part=parts[lines-1];
                part.inv=1.f/len2;
                float overlap=1.25f/std::max(1.f,std::sqrt(len2));
                part.end={b.x+overlap*dx,b.y+overlap*dy};
                if(j>=finish) break;
            }
        }
        for(unsigned i=0;i<lines;++i) {
            auto a=points[i],b=points[i+1],next=points[(i+2)%lines];
            parts[i].hairpin=(b.x-a.x)*(next.x-b.x)+(b.y-a.y)*(next.y-b.y)<0;
        }
        if(circuit) {
            std::fill_n(placed,32,Point{});
            for(unsigned i=0;i<circuit->turns;++i) {
                auto p=point(circuit->markers[i]*(192.f/1000));
                for(int j=0;j<8;++j) {
                    float xx=p.x+std::cos(j*.785398f)*33-11,yy=p.y+std::sin(j*.785398f)*28-8;
                    bool fits=xx>=30 && xx<=1110 && yy>=221 && yy<719;
                    for(unsigned l=0;l<i;++l)
                        if(std::abs(placed[l].x-xx)<34 && std::abs(placed[l].y-yy)<18) fits=false;
                    for(unsigned l=0;l<lines && fits;++l)
                        if(std::abs(points[l].x-xx-11)<22 && std::abs(points[l].y-yy-8)<17) fits=false;
                    if(fits) {
                        placed[i]={xx,yy};break;
                    }
                }
            }
        }
    }
    int hit(float mx,float my) const {
        float nearest=18*18;
        int hover=-1;
        for(unsigned i=0;i<lines;++i) {
            auto a=points[i],b=points[i+1];
            float dx=b.x-a.x,dy=b.y-a.y;
            float t=std::clamp(((mx-a.x)*dx+(my-a.y)*dy)*parts[i].inv,0.f,1.f);
            float ex=mx-a.x-t*dx,ey=my-a.y-t*dy;
            float d=ex*ex+ey*ey;
            if(d<nearest) {nearest=d;hover=int(owners[i]);}
        }
        return hover;
    }
};
struct MapPanel {
    MapGeometry geometry;
    Dominance data;
    Mode mode{};
    unsigned resolution=24;
    int pinned=-1;
    void clear() {pinned=-1;data.key.reset();geometry.source=nullptr;geometry.lines=0;}
    template<class Button>
    bool paint(ReviewDraw& draw,const MultiRecorder& r,unsigned xd,int x,unsigned yd,int y,
               const DominanceColours& colours,unsigned x_colour,unsigned y_colour,
               Button button,float mx,float my,bool click,bool modal,Diagnostics* debug) {
        constexpr unsigned grey=0x818891ff,
            white=0xf2f4f7ff,muted=0xaeb7c2ff,surface=0x20252bff;
        auto text=[&](float a,float b,const char* str,unsigned col=0xf2f4f7ff,int size=18) {
            draw.text(a,b,float(size),col,str);
        };
        char buf[160];
        auto label=[&](float a,float b,unsigned col,const char* fmt,auto... args) {
            std::snprintf(buf,sizeof buf,fmt,args...);text(a,b,buf,col);
        };
        constexpr const char* modes[]={"Mode: Time","Mode: Avg speed","Mode: ERS","Mode: Field"};
        if(button(490,890,215,modes[unsigned(mode)])) {mode=Mode((unsigned(mode)+1)%4);pinned=-1;}
        std::snprintf(buf,sizeof buf,"%s  /  %u",resolution==24?"Broadcast":resolution==48?"Detailed":"High resolution",resolution);
        if(button(720,890,210,buf)) {resolution=resolution==96?24:resolution*2;pinned=-1;}
        if(button(945,890,210,"Unpin section")) pinned=-1;
        text(20,894,"Esc   Close     Hover or click a mini-sector",muted);
        auto before=debug?review_seconds():0.;
        bool rebuilt=data.update(r,xd,x,yd,y,mode,resolution);
        if(debug && rebuilt) debug->rebuild=float((review_seconds()-before)*1000);
        draw.rect(20,126,1130,614,surface);draw.rect(1166,126,614,614,surface);
        text(48,148,"Track dominance",white,28);
        const bool field=mode==Mode::Field;
        const char* help[]={"Shortest elapsed time","Highest average speed","Most energy deployed (estimated)","Best valid timed section per driver"};
        text(48,190,help[unsigned(mode)],muted);
        if(!field) {text(624,156,"X",x_colour,22);text(674,156,"Y",y_colour,22);}
        else text(375,158,"Light and dark shades for teammates",muted,16);
        text(734,158,"Tie",white);text(794,158,"No comparison",grey);
        if(!data.count) {text(64,300,"Waiting for session data.",muted);return rebuilt;}
        auto colour=[&](unsigned i) {
            int w=data.sections[i].winner;
            if(data.pending() || w==-1) return grey;
            if(w==-2) return white;
            if(!field) return w?y_colour:x_colour;
            return colours.driver[w]?colours.driver[w]:fallback_shades.dark;
        };
        auto circuit=r.circuit();
        const bool measured=r.racing_line().ready;
        auto path=measured?r.racing_line().path:circuit?circuit->path:nullptr;
        const unsigned n=data.count;
        const float cell=1756.f/n;
        int hover=-1;
        if(!modal && mx>=22 && mx<1778 && my>=795 && my<=855)
            hover=std::min(int(n)-1,int((mx-22)/cell));
        geometry.prepare(data,path,circuit,r.generation());
        const auto& points=geometry.points;
        const auto& owners=geometry.owners;
        const auto lines=geometry.lines;
        if(path) {
            if(!modal && mx>=30 && mx<=1130 && my>=220 && my<=720)
                hover=geometry.hit(mx,my);
            text(623,190,measured?"Recorded racing line":"Approximate circuit outline",muted,16);
        } else {
            label(64,332,muted,"Recording racing line   %u / 192 points",r.racing_line().count);
            text(64,368,"Use the mini-sector strip until the map is complete.",muted);
        }
        if(click && hover>=0) pinned=pinned==hover?-1:hover;
        if(pinned>=int(n)) pinned=-1;
        unsigned selected=unsigned(pinned>=0?pinned:hover>=0?hover:0);
        for(int pass=0;pass<2;++pass) for(unsigned i=0;i<lines;++i) {
            auto a=points[i],b=points[i+1];
            auto& part=geometry.parts[i];
            const auto tint=pass?colour(owners[i]):owners[i]==selected?white:0x11151aff;
            draw.line(a.x,a.y,part.end.x,part.end.y,pass?13:20,tint);
            // Close gaps between line quads around tight hairpins.
            if(part.hairpin)
                draw.rect(b.x-5,b.y-5,10,10,tint);
        }
        if(path) {
            auto p=points[0];
            for(int a=0;a<4;++a) for(int b=0;b<4;++b)
                draw.rect(p.x-10+5*a,p.y-10+5*b,5,5,(a+b)%2?white:0x11151aff);
            if(circuit) for(unsigned i=0;i<circuit->turns;++i) {
                auto pos=geometry.placed[i];
                if(pos.x==0) continue;
                std::snprintf(buf,sizeof buf,"T%u",i+1);
                text(pos.x,pos.y,buf,muted,15);
            }
        }
        text(22,755,"Mini-sectors in lap order",white,20);
        text(1320,755,pinned>=0?"Pinned   /   Click again to release":"Hover to inspect   /   Click to pin",muted);
        for(unsigned i=0;i<n;++i) {
            float start=22+i*cell;
            if(i==selected) draw.rect(start,795,cell,60,white);
            draw.rect(start+2,798,cell-4,54,0x181c20ff);
            draw.rect(start+2,798,cell-4,n>48?22:7,colour(i));
            if(n<=48 || i%4==0 || i==selected) {
                std::snprintf(buf,sizeof buf,"%02u",i+1);
                text(start+cell/2-(n>48?7:10),822,buf,colour(i),n>48?12:17);
            }
        }
        auto& q=data.sections[selected];
        float from=data.distance(selected),to=data.distance(selected+1);
        text(1196,153,field?"Field dominance":"Lap comparison",white,25);
        if(data.pending()) {label(1196,206,muted,"Drivers remaining: %u",unsigned(std::popcount(data.dirty)));return rebuilt;}
        if(!field) {
            auto lx=selected_lap(r.driver(xd),x),ly=selected_lap(r.driver(yd),y);
            if(lx && ly && lx->time_ms && ly->time_ms) {
                int gap=int(lx->time_ms)-int(ly->time_ms);
                if(gap) label(1196,205,gap<0?x_colour:y_colour,"%c faster by %.3f s over the lap",gap<0?'X':'Y',std::abs(gap)*.001);
                else text(1196,205,"Identical lap times");
            } else text(1196,205,"Select two detailed laps for comparison",muted);
            label(1196,248,x_colour,"X    %u / %u",data.wins[0],n);
            label(1490,248,y_colour,"Y    %u / %u",data.wins[1],n);
            draw.rect(1196,284,550,10,grey);
            if(data.wins[0]) draw.rect(1196,284,550.f*data.wins[0]/n,10,x_colour);
            if(data.wins[1]) draw.rect(1746-550.f*data.wins[1]/n,284,550.f*data.wins[1]/n,10,y_colour);
        }
        label(1196,field?204:329,muted,"MINI-SECTOR  %02u / %u     %.0f - %.0f m",selected+1,n,from,to);
        if(field) {
            if(q.winner>=0) {
                draw.rect(1196,248,22,22,colour(selected));
                label(1232,246,white,"%.28s   /   Lap %u",r.driver_name(q.winner),q.lap);
                label(1196,288,white,"Best   %.3f s       Margin   %.3f s",q.best*.001,(q.runner-q.best)*.001);
            } else text(1196,246,q.winner==-2?"Joint fastest":"At least two timed drivers required",muted);
            label(1196,326,muted,"%u eligible drivers",q.entries);
            draw.rect(1196,370,554,1,0x515a65ff);
            text(1196,388,"MINI-SECTORS WON",muted,16);
            unsigned shown=0;
            for(unsigned i=0;i<colours.count;++i) {
                unsigned car=colours.order[i];
                // Keep a team's shades together even if only one driver won.
                if(!data.wins[car] && !data.wins[colours.mate[car]]) continue;
                float left=1196+284*(shown%2),top=422+26*(shown/2);
                if(int(car)==q.winner) draw.rect(left-5,top-2,272,25,0x38414aff);
                draw.rect(left,top+3,16,16,colours.driver[car]);
                auto number=r.participant(car).number;
                if(number && number<100) std::snprintf(buf,sizeof buf,"#%u  %.15s",number,r.driver_name(car));
                else std::snprintf(buf,sizeof buf,"%.20s",r.driver_name(car));
                text(left+26,top,buf,data.wins[car]?white:muted,16);
                label(left+226,top,data.wins[car]?white:muted,"%2u",data.wins[car]);
                ++shown;
            }
            if(!shown) text(1196,422,"No outright winners",muted);
        } else {
            const char* unit=mode==Mode::Time?"s":mode==Mode::Speed?"km/h":"MJ";
            const double unit_size=mode==Mode::Speed?.1:.001;
            double vx=q.x.units(mode,to-from),vy=q.y.units(mode,to-from);
            for(int j=0;j<2;++j) {
                double v=j?vy:vx;
                unsigned col=j?y_colour:x_colour;
                const auto& s=j?q.y:q.x;
                float yy=381+105*j;
                if(v>=0) label(1196,yy,col,"%c     %.*f %s",j?'Y':'X',mode==Mode::Speed?1:3,
                    v*unit_size,unit);
                else label(1196,yy,col,"%c     --",j?'Y':'X');
                if(s.minimum>=0) label(1196,yy+33,muted,"First peak  %.0f     Min  %.0f     Last peak  %.0f km/h",s.entry,s.minimum,s.exit);
            }
            if(q.winner<0) text(1196,604,q.winner==-2?"Equal at displayed precision":"Missing or interrupted data",muted);
            else label(1196,604,colour(selected),"%c   +%.*f %s  %s",q.winner?'Y':'X',mode==Mode::Speed?1:3,
                std::abs(vx-vy)*unit_size,unit,mode==Mode::Time?"gained":mode==Mode::Energy?"deployed":"faster");
            if(mode==Mode::Energy) text(1196,668,"From cumulative ERS samples. Restricted data stays blank.",muted,16);
        }
        return rebuilt;
    }
};
}
