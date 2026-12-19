#include "apps/time/display.h"
#include <cassert>
#include <cstdio>
#include <vector>
#include <cstring>

static std::vector<uint16_t> frame(int w,int h,const char* t,bool dark){
    std::vector<uint16_t> pixels(size_t(w)*h,dark?0:0xffff);
    pocketos_time::render(w,h,t,[&](int x,int y,int n,unsigned a){
        assert(x>=0&&y>=0&&x+n<=w&&y<h&&n>0&&a>0&&a<=255);
        for(int k=0;k<n;++k)pixels[size_t(y)*w+x+k]=pocketos_time::color(dark,a);
    });
    return pixels;
}

int main(){
    using namespace pocketos_time;
    assert(valid_time("00:00")&&valid_time("23:59")&&valid_time("12:48"));
    assert(!valid_time(nullptr)&&!valid_time("")&&!valid_time("1")&&!valid_time("12:48:00"));
    assert(!valid_time("24:00")&&!valid_time("12:60")&&!valid_time("1x:11"));
    assert(color(false,0)==0xffff&&color(true,0)==0&&color(false,255)==0&&color(true,255)==0xffff);
    const int sizes[][2]={{64,32},{128,64},{240,135},{320,240},{368,448},{448,368},{720,1280},{800,480},{1280,720},{1920,1080},{2560,1440},{1920,240}};
    const char* times[]={"00:00","01:11","07:37","12:48","23:59"};
    for(const auto& sz:sizes){
        const int w=sz[0],h=sz[1];
        for(const auto* t:times){
            const auto black=frame(w,h,t,true);
            const auto white=frame(w,h,t,false);
            int minx=w,miny=h,maxx=-1,maxy=-1;
            unsigned opaque=0,partial=0;
            for(int y=0;y<h;++y)for(int x=0;x<w;++x){
                const auto p=black[size_t(y)*w+x];
                assert(uint16_t(p^0xffff)==white[size_t(y)*w+x]);
                if(!p)continue;
                if(p==0xffff)++opaque;else ++partial;
                if(x<minx)minx=x;
                if(x>maxx)maxx=x;
                if(y<miny)miny=y;
                if(y>maxy)maxy=y;
            }
            assert(opaque&&partial&&minx>0&&miny>0&&maxx<w-1&&maxy<h-1);
            assert(minx-(w-1-maxx)<=2&&(w-1-maxx)-minx<=2);
            assert(miny-(h-1-maxy)<=2&&(h-1-maxy)-miny<=2);
            const int ink_w=maxx-minx+1,ink_h=maxy-miny+1;
            // Ultra-wide profiles are height-limited; all others fill 90%.
            assert(ink_w<=w*0.92f+2&&ink_h<=h*0.92f+2);
            assert(ink_w>=w*0.88f-2||ink_h>=h*0.88f-2);
        }
    }
    assert(frame(368,448,"12:48",true)!=frame(368,448,"12:49",true));
    assert(frame(368,448,"--:--",true)==frame(368,448,"24:99",true));
    std::puts("Time display: themes, ink centering, fitting, 12 resolutions and minute changes PASS");
}
