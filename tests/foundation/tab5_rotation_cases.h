#include "platform/tab5_native/rotated_scanout.h"
#include "platform/tab5_native/tab5_present_profile.h"

TEST(Tab5_RotatedScanoutTwoPagesExactSkipRepairAndDenseFallback){
    using namespace tab5;
    constexpr uint16_t BG=0x1234, A=0xf800, B=0x07e0, C=0x001f, Guard=0xa55a;
    for(int r:{90,180,270}){
        const int w=width(r),h=height(r);const Rect full{0,0,w,h};
        std::vector<uint16_t> logical(Pixels,BG),shadow(Pixels,Guard);
        std::vector<uint16_t> a(Pixels+2,Guard),b(Pixels+2,Guard),expected(Pixels,BG);
        RotatedScanout tracker;ScanoutPages pages;FrameAccelerator accel{};
        EXPECT_TRUE(pages.init(a.data()+1,b.data()+1));
        auto physical_index=[r](int x,int y)->size_t{
            // Independent, explicit panel row-major oracle.
            if(r==90)return size_t(x)*720+719-y;
            if(r==180)return size_t(1279-y)*720+719-x;
            return size_t(1279-x)*720+y;
        };
        auto paint=[&](int x,int y,uint16_t c){logical[size_t(y)*w+x]=c;expected[physical_index(x,y)]=c;};
        auto draw=[&](const RotationPlan& p){
            auto* dst=pages.writable();EXPECT_TRUE(dst!=nullptr);
            if(p.work==RotationWork::Partial)EXPECT_TRUE(tracker.rotate_partial(p,r,dst,logical.data()));
            else {Rect out{};EXPECT_EQ(present(accel,dst,Pixels,r,full,logical.data(),Pixels,w,out),PresentPath::Software);}
            EXPECT_TRUE(std::equal(dst,dst+Pixels,expected.begin()));
            EXPECT_TRUE(pages.submit(dst));EXPECT_TRUE(pages.writable()==nullptr);
            EXPECT_TRUE(pages.complete());tracker.commit(p,r,logical.data(),shadow.data());
            EXPECT_EQ(a.front(),Guard);EXPECT_EQ(a.back(),Guard);EXPECT_EQ(b.front(),Guard);EXPECT_EQ(b.back(),Guard);
        };
        auto p=tracker.plan(r,full,logical.data(),shadow.data(),true);
        EXPECT_TRUE(p.work==RotationWork::Full&&p.rebase);draw(p);
        auto* front=pages.front();
        p=tracker.plan(r,full,logical.data(),shadow.data(),false);
        EXPECT_EQ(p.work,RotationWork::Skip);EXPECT_EQ(p.changed_pixels,0);EXPECT_EQ(p.rotated_pixels,0u);
        EXPECT_TRUE(front==pages.front()); // no swap or write on skip
        paint(1,2,A);
        p=tracker.plan(r,{1,2,1,1},logical.data(),shadow.data(),false);
        EXPECT_EQ(p.work,RotationWork::Full);EXPECT_EQ(p.changed_pixels,1);draw(p);
        paint(w-1,h-1,B);
        p=tracker.plan(r,{w-1,h-1,1,1},logical.data(),shadow.data(),false);
        EXPECT_EQ(p.work,RotationWork::Partial);EXPECT_EQ(p.changed_pixels,1);
        EXPECT_TRUE(p.rotated_pixels>0&&p.rotated_pixels<4096);draw(p);
        // Old back page missed the blue corner; an unrelated edit must
        // repair both the missing corner and this current edit.
        paint(65,67,C);
        p=tracker.plan(r,{65,67,1,1},logical.data(),shadow.data(),false);
        EXPECT_EQ(p.work,RotationWork::Partial);EXPECT_EQ(p.changed_pixels,1);draw(p);
        paint(65,67,BG); // erase a changed pixel, not only drawing nonzero
        p=tracker.plan(r,full,logical.data(),shadow.data(),false);
        EXPECT_EQ(p.work,RotationWork::Partial);EXPECT_EQ(p.changed_pixels,1);draw(p);
        std::fill(logical.begin(),logical.end(),C);std::fill(expected.begin(),expected.end(),C);
        p=tracker.plan(r,full,logical.data(),shadow.data(),false);
        EXPECT_TRUE(p.work==RotationWork::Full&&p.dense);EXPECT_EQ(p.changed_pixels,-1);draw(p);
        for(unsigned i=0;i<RotatedScanout::DenseCooldown;++i){
            p=tracker.plan(r,full,logical.data(),shadow.data(),false);
            EXPECT_TRUE(p.work==RotationWork::Full&&!p.rebase);draw(p);
        }
        p=tracker.plan(r,full,logical.data(),shadow.data(),false);
        EXPECT_TRUE(p.rebase&&p.work==RotationWork::Full);draw(p);
        p=tracker.plan(r,full,logical.data(),shadow.data(),false);
        EXPECT_EQ(p.work,RotationWork::Skip);
        tracker.reset();EXPECT_TRUE(tracker.plan(r,full,logical.data(),shadow.data(),true).rebase);
        pages.fault();EXPECT_TRUE(pages.writable()==nullptr);
    }
}
TEST(Tab5_RotationCostUsesAllPreparationAndCalibratesAngleChoice){
    using namespace tab5;
    RotationCosts landscape, portrait_upside_down;
    landscape.full(PresentPath::Software,100000);landscape.full(PresentPath::Accelerated,30000);
    portrait_upside_down.full(PresentPath::Software,12000);portrait_upside_down.full(PresentPath::Accelerated,30000);
    EXPECT_TRUE(landscape.prefer_ppa(true));EXPECT_TRUE(!portrait_upside_down.prefer_ppa(true));
    EXPECT_TRUE(!landscape.prefer_ppa(false));
    const size_t sparse_budget=landscape.budget(Pixels,true);
    landscape.compare(30000,Pixels);
    EXPECT_EQ(landscape.budget(Pixels,true),0u);
    EXPECT_TRUE(landscape.budget(Pixels/16,true)>0);
    EXPECT_TRUE(sparse_budget>0&&sparse_budget<=Pixels/4);
}
TEST(RenderProfiler_FramePercentilesAndSkippedWork){
    using namespace pocketos;using P=ProfileStage;
    FrameHistory history;int32_t p95,p99;history.percentile(p95,p99);
    EXPECT_EQ(p95,-1);EXPECT_EQ(p99,-1);
    for(int i=1;i<=128;++i)history.add(i);
    history.percentile(p95,p99);EXPECT_EQ(p95,122);EXPECT_EQ(p99,127);
    history.add(1000);history.percentile(p95,p99);EXPECT_EQ(p95,123);EXPECT_EQ(p99,128);
    ProfileWindow w;ProfileSample sample;sample[P::Total]=100;sample.rotate_path=2;
    w.add("FENIX",90,0,sample,true,1);
    sample.rotate_path=1;sample[P::Total]=200;
    w.add("FENIX",90,10,sample,false,2);EXPECT_EQ(w.history.count,2u);
    EXPECT_EQ(w.samples,1u);w.history.percentile(p95,p99);EXPECT_EQ(p95,200);
    w.add("FENIX",270,20,sample,false,3);EXPECT_EQ(w.history.count,1u);
    tab5::PresentTelemetry t;PocketOSPresentProfile pp{};t.skip(17);
    EXPECT_TRUE(t.take(&pp));EXPECT_TRUE(pp.skipped);EXPECT_EQ(pp.changed_permille,0);EXPECT_EQ(pp.rotated_permille,0);
    ProfileSample skipped;skipped[P::Present]=20;skipped.present(pp);
    EXPECT_EQ(skipped[P::Diff],17);EXPECT_EQ(skipped[P::PresentOther],3);
    EXPECT_EQ(skipped[P::Rotate],0);EXPECT_EQ(skipped[P::Shadow],0);
}
