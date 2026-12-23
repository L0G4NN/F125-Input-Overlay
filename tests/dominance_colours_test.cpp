#include <swofty_api.h>
#include "swofty/dominance_panel.hpp"
#include "multi_fixture.hpp"
#include <cassert>
#include <set>
#include <iostream>

using namespace multi_fixture;
namespace {
double luminance(unsigned colour) {
    auto linear=[](unsigned byte) {
        double c=(byte&255)/255.;
        return c<=.04045?c/12.92:std::pow((c+.055)/1.055,2.4);
    };
    return .2126*linear(colour>>24)+.7152*linear(colour>>16)+.0722*linear(colour>>8);
}

std::set<unsigned> track,strip,legend;
unsigned selected;
void rect(SwoftyPaint*,float,float y,float w,float h,unsigned colour) {
    if(y==798 && (h==7 || h==22)) strip.insert(colour);
    if(w==16 && h==16) legend.insert(colour);
    if(w==22 && h==22) selected=colour;
}
void line(SwoftyPaint*,float,float,float,float,float width,unsigned colour) {
    if(width==13) track.insert(colour);
}
void text(SwoftyPaint*,float,float,float,unsigned,const char*) {}
}

int main() {
    auto ptr=std::make_unique<MultiRecorder>();
    auto& r=*ptr;
    assert(r.initialize());
    r.accept(session(),0);
    auto grid=participants(1,.01f,22);
    // Separate teammates by ten slots, with the lower race number second.
    for(unsigned i=0;i<20;++i) {
        grid[33+i*57]=i%10;
        grid[35+i*57]=50-i;
    }
    grid[33+20*57]=grid[33+21*57]=104;
    r.accept(grid,.01);
    DominanceColours colours(r);
    std::set<unsigned> unique;
    for(unsigned i=0;i<10;++i) {
        auto light=colours.driver[i],dark=colours.driver[i+10];
        assert(colours.mate[i]==i+10 && colours.mate[i+10]==i);
        assert((luminance(light)+.05)/(luminance(dark)+.05)>1.7);
        assert((luminance(dark)+.05)/(luminance(0x20252bff)+.05)>4.5);
        unique.insert(light);unique.insert(dark);
    }
    assert(unique.size()==20 && !unique.contains(0x818891ff) && !unique.contains(0xf2f4f7ff));
    assert(!unique.contains(colours.driver[20]) && colours.driver[20]!=colours.driver[21]);
    // Only one teammate supplies a livery. Its green accent follows black paint.
    const unsigned custom=30+21*57;
    grid[custom+44]=2;grid[custom+49]=220;
    const auto epoch=r.generation();
    put(grid,23,2);r.accept(grid,.02);
    DominanceColours updated(r);
    assert(r.generation()==epoch);
    for(unsigned i:{20u,21u}) {
        auto c=updated.driver[i];
        assert(((c>>16)&255)>(c>>24) && ((c>>16)&255)>((c>>8)&255));
    }
    assert(updated.driver[20]!=updated.driver[21]);
    for(unsigned i=0;i<20;++i) grid[33+57*i]+=185;
    put(grid,23,3);r.accept(grid,.03);
    DominanceColours historic(r);
    for(unsigned i=0;i<20;++i) assert(colours.driver[i]==historic.driver[i]);

    // Two Ferraris with the same slot parity win opposite halves of a lap.
    r.reset();
    auto race=session(0,0,5412);race[36]=3;r.accept(race,0);
    auto pair=participants();
    pair[33]=pair[33+2*57]=1;
    pair[35]=44;pair[35+2*57]=16;
    r.accept(pair,.01);
    for(unsigned i=0;i<=1353;++i) {
        unsigned frame=i+2;
        float t=frame*.005f;
        auto m=header(2,1285,frame,t),v=header(6,1352,frame,t);
        for(unsigned car=0;car<3;++car) {
            unsigned ms=car==0?60*i:car==1?75*i:50*std::min(i,676u)+70*(i>676?i-676:0);
            bool finish=i==1353;
            car_meta(m,car,finish?2:1,finish?0:4*i,ms);
            put(m,33+57*car,finish?0:ms);
            car_pedals(v,car,.8f);
        }
        r.accept(m,t);r.accept(v,t);
    }
    SwoftyOverlay ov{};ov.rect=rect;ov.line=line;ov.text=text;
    DominanceColours race_colours(r);
    unsigned red=race_colours.driver[2],light_red=race_colours.driver[0];
    assert((red>>24)==255 && ((red>>16)&255)<100 && luminance(light_red)>luminance(red));
    const std::set<unsigned> ferrari{red,light_red};
    MapPanel panel;
    auto paint=[&](unsigned x,unsigned y) {
        ReviewDraw draw{&ov,nullptr,0,0,1};
        track.clear();strip.clear();legend.clear();selected=0;
        panel.paint(draw,r,x,0,y,0,race_colours,race_colours.driver[x],race_colours.driver[y],
                    [](float,float,float,const char*){return false;},0,0,false,false,nullptr);
        assert(draw.quads<2730);
    };
    for(unsigned n:{24u,48u,96u}) {
        panel.resolution=n;panel.mode=Mode::Field;
        paint(0,2);
        assert(panel.data.pending() && legend.empty() && track==std::set<unsigned>{0x818891ff});
        paint(0,2);paint(0,2);
        assert(track==ferrari && strip==track && legend==track && selected==red);
        panel.pinned=int(n)-1;
        paint(2,0);
        assert(selected==light_red && legend==ferrari);
        panel.pinned=-1;
        panel.mode=Mode::Time;
        paint(0,2);assert(track==ferrari && strip==track);
        paint(2,0);assert(track==ferrari && strip==track);
        paint(0,0);assert(track==std::set<unsigned>{0xf2f4f7ff});
    }
    std::cout<<"Dominance palette, teammate contrast, map, strip and legend checks passed\n";
}
