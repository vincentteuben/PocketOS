#pragma once
#include "tab5_logic.h"

namespace tab5 {
// Exact RGB565 comparison against the last *fenced* logical image. A tile
// is work granularity, not a hash or an approximation of pixel equality.
struct RotationTiles {
    static constexpr int Side=32, Rows=(PH+Side-1)/Side;
    uint64_t row[Rows]={};
    void mark(int x,int y){row[y/Side]|=uint64_t(1)<<(x/Side);}
    bool has(int x,int y)const{return (row[y]&(uint64_t(1)<<x))!=0;}
    void merge(const RotationTiles& b){for(int y=0;y<Rows;++y)row[y]|=b.row[y];}
    template<class Visit> void runs(int w,int h,Visit visit)const {
        const int nx=(w+Side-1)/Side,ny=(h+Side-1)/Side;
        for(int ty=0;ty<ny;++ty)for(int tx=0;tx<nx;){
            if(!has(tx,ty)){++tx;continue;}
            const int start=tx++;
            while(tx<nx&&has(tx,ty))++tx;
            const int x=start*Side,y=ty*Side;
            const int right=tx*Side<w?tx*Side:w,bottom=y+Side<h?y+Side:h;
            visit(Rect{x,y,right-x,bottom-y});
        }
    }
    size_t area(int w,int h)const{
        size_t n=0;runs(w,h,[&](Rect a){n+=size_t(a.w)*a.h;});return n;
    }
};

enum class RotationWork { Skip, Partial, Full };
struct RotationPlan {
    RotationWork work=RotationWork::Full;
    RotationTiles changed{},repair{};
    int32_t changed_pixels=-1; // exact only after a complete comparison
    size_t rotated_pixels=Pixels;
    bool rebase=false, dense=false;
};

// Both scanout pages can be a generation apart. The current back page needs
// the union of new changes and the changes that only reached the front page
// at the previous fence. Never write the current front page.
class RotatedScanout {
    RotationTiles stale_{};
    bool valid_=false,back_unknown_=true;
    unsigned cooldown_=0;
public:
    static constexpr size_t PartialBudget=Pixels/4;
    static constexpr unsigned DenseCooldown=8;
    void reset(){*this={};}
    RotationPlan plan(int r,Rect damage,const uint16_t* frame,const uint16_t* shadow,bool force)const{
        RotationPlan p{};
        if(!rotation_ok(r)||!r||!frame||!shadow||!logical_valid(r,damage))return p;
        if(force){p.rebase=true;return p;}
        if(cooldown_)return p;
        if(!valid_){p.rebase=true;return p;}
        const int w=width(r),h=height(r),end=damage.x+damage.w;
        int32_t changed=0;size_t area=0;
        // First compare contiguous rows; only inspect differing tile spans.
        // Bail out on dense animation before spending a whole frame comparing.
        for(int y=damage.y;y<damage.y+damage.h;++y){
            const auto* a=frame+size_t(y)*w;const auto* b=shadow+size_t(y)*w;
            if(memcmp(a+damage.x,b+damage.x,size_t(damage.w)*2)==0)continue;
            for(int x=damage.x;x<end;){
                const int edge=(x/RotationTiles::Side+1)*RotationTiles::Side;
                const int right=edge<end?edge:end;
                if(memcmp(a+x,b+x,size_t(right-x)*2)!=0){
                    if(!p.changed.has(x/RotationTiles::Side,y/RotationTiles::Side)){
                        p.changed.mark(x,y);
                        const int tx=x/RotationTiles::Side*RotationTiles::Side;
                        const int ty=y/RotationTiles::Side*RotationTiles::Side;
                        area+=size_t(w-tx<RotationTiles::Side?w-tx:RotationTiles::Side)*
                              size_t(h-ty<RotationTiles::Side?h-ty:RotationTiles::Side);
                        if(area>PartialBudget){p.dense=true;return p;}
                    }
                    for(int i=x;i<right;++i)if(a[i]!=b[i])++changed;
                }
                x=right;
            }
        }
        p.changed_pixels=changed;
        if(!changed){p.work=RotationWork::Skip;p.rotated_pixels=0;return p;}
        p.repair=p.changed;p.repair.merge(stale_);
        const size_t repair_area=p.repair.area(w,h);
        if(!back_unknown_&&repair_area<=PartialBudget){
            p.work=RotationWork::Partial;p.rotated_pixels=repair_area;
        }
        return p;
    }
    // Called only for a valid partial plan and the fenced writable page.
    bool rotate_partial(const RotationPlan& p,int r,uint16_t* dst,const uint16_t* frame)const{
        if(p.work!=RotationWork::Partial||!dst||!frame||!rotation_ok(r)||!r)return false;
        bool ok=true;const int w=width(r);
        p.repair.runs(w,height(r),[&](Rect a){
            const size_t off=size_t(a.y)*w+a.x;Rect out{};
            if(!copy_damage(dst,Pixels,r,a,frame+off,Pixels-off,w,out))ok=false;
        });return ok;
    }
    // Advance the history only after the hardware fence succeeds. During
    // dense animation avoid repeated full-shadow copies; probe again later.
    void commit(const RotationPlan& p,int r,const uint16_t* frame,uint16_t* shadow){
        if(p.work==RotationWork::Skip)return;
        if(p.dense){valid_=false;back_unknown_=true;cooldown_=DenseCooldown;return;}
        if(cooldown_&&!p.rebase){--cooldown_;return;}
        const int w=width(r),h=height(r);
        if(p.rebase){memcpy(shadow,frame,Pixels*2);valid_=true;back_unknown_=true;cooldown_=0;stale_={};return;}
        if(p.changed_pixels<0){reset();return;}
        p.changed.runs(w,h,[&](Rect a){
            for(int y=a.y;y<a.y+a.h;++y)
                memcpy(shadow+size_t(y)*w+a.x,frame+size_t(y)*w+a.x,size_t(a.w)*2);
        });
        stale_=p.changed;back_unknown_=false;valid_=true;
    }
};
}
