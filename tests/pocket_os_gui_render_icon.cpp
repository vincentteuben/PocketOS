#include "test.h"
#include "fixture.h"
TEST(Graphics_Mono1Bpp32x32ReadableExpectedImage){
    using namespace pocketos;
    // Expected 32x32 icon. Reading the test shows the exact expected pixels:
    static const char* EXPECTED[32]={
        "................................",
        "................................",
        "................................",
        "................................",
        "...............##...............",
        "..............####..............",
        ".............######.............",
        "............########............",
        "...........###....###...........",
        "..........###......###..........",
        ".........###........###.........",
        "........###..........###........",
        ".......###............###.......",
        "......###..............###......",
        ".....###................###.....",
        "....########################....",
        "....########################....",
        ".....###................###.....",
        "......###..............###......",
        ".......###............###.......",
        "........###..........###........",
        ".........###........###.........",
        "..........###......###..........",
        "...........###....###...........",
        "............########............",
        ".............######.............",
        "..............####..............",
        "...............##...............",
        "................................",
        "................................",
        "................................",
        "................................"
    };
    uint8_t bits[32*32/8]={};
    for(int y=0;y<32;++y)for(int x=0;x<32;++x)if(EXPECTED[y][x]=='#'){
        const int bit=y*32+x;bits[bit/8]|=static_cast<uint8_t>(1u<<(7-(bit&7)));
    }
    const PocketOSSurface surface{PocketOSSurfaceFormat::Mask1Bpp,32,32,sizeof(bits),bits};
    const PocketOSImage image{PocketOSImageType::Mask,&surface};
    uint16_t fb[32*32]={};Graphics g;g.attach(fb,32*32,32,32);g.image(image,0,0,1,0xFFFF);
    for(int y=0;y<32;++y)for(int x=0;x<32;++x)EXPECT_EQ(fb[y*32+x],EXPECTED[y][x]=='#'?0xFFFF:0x0000);
}

TEST(GUI_RenderIconChipSupportsCutoutIcons){
    static const uint8_t BITS[32*32/8]={
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x80,0x01,0x00,0x03,0xC0,0x03,0x00,0x07,0xE0,0x07,0x00,0x0F,0xF0,0x0F,
        0x00,0x1F,0xF8,0x1F,0x00,0x3F,0xFC,0x3F,0x00,0x7F,0xFE,0x7F,0x00,0xFF,0xFF,0xFF,
        0x00,0xFF,0xFF,0xFF,0x00,0x7F,0xFE,0x7F,0x00,0x3F,0xFC,0x3F,0x00,0x1F,0xF8,0x1F,
        0x00,0x0F,0xF0,0x0F,0x00,0x07,0xE0,0x07,0x00,0x03,0xC0,0x03,0x00,0x01,0x80,0x01
    };
    const PocketOSSurface surface{PocketOSSurfaceFormat::Mask1Bpp,32,32,sizeof(BITS),BITS};
    const PocketOSImage image{PocketOSImageType::Mask,&surface};

    TestPlatformState platform;
    auto os=make_os(platform);
    PocketOSAppContext context(os.get(),"TEST");
    context.clear(0x0123);
    context.draw_icon_chip(image,32,32,20,0xF800,0x0123,24);
    auto* pixels=os->state_->graphics.pixels();
    const int stride=os->state_->graphics.stride();

    EXPECT_EQ(pixels[0],0x0123);
    EXPECT_EQ(pixels[32*stride+32],0x0123);
    EXPECT_EQ(pixels[32*stride+16],0xF800);
}
