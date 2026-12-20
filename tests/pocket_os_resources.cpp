#include "test.h"
#include "fixture.h"

TEST(FontRenderer_Supports1Bpp2Bpp4BppAnd8Bpp) {
    using namespace pocketos;
    const PocketOSSurfaceFormat formats[] = {
        PocketOSSurfaceFormat::Mask1Bpp,
        PocketOSSurfaceFormat::Mask2Bpp,
        PocketOSSurfaceFormat::Mask4Bpp,
        PocketOSSurfaceFormat::Mask8Bpp
    };
    const uint8_t pixels[] = {0x80, 0xC0, 0xF0, 0xFF};
    const uint8_t advance[] = {1};
    for (int i = 0; i < 4; ++i) {
        uint16_t framebuffer[] = {0};
        Graphics graphics;
        graphics.attach(framebuffer, 1, 1, 1);
        const PocketOSSurface atlas{formats[i], 1, 1, 1, &pixels[i]};
        const PocketOSFont font{'A', 'A', 1, 1, 1, 1, advance, &atlas};
        graphics.text(font, 0, 0, 1, 0xFFFF, "A");
        EXPECT_EQ(framebuffer[0], 0xFFFF);
    }
}

TEST(FontRenderer_BlendsIntermediate2BppCoverage) {
    using namespace pocketos;
    uint16_t framebuffer[] = {0};
    const uint8_t pixel[] = {0x40};
    const uint8_t advance[] = {1};
    const PocketOSSurface atlas{PocketOSSurfaceFormat::Mask2Bpp, 1, 1,
                                sizeof(pixel), pixel};
    const PocketOSFont font{'A', 'A', 1, 1, 1, 1, advance, &atlas};
    Graphics graphics;
    graphics.attach(framebuffer, 1, 1, 1);
    graphics.text(font, 0, 0, 1, 0xFFFF, "A");
    EXPECT_EQ(framebuffer[0], mix565(0, 0xFFFF, 85));
}

TEST(Resources_SystemTypographyUsesOnly16And32Px2BppFaces) {
    using namespace pocketos;
    const PocketOSTextStyle small = pocket_os_text_style(
        PocketOSTextSize::Small);
    const PocketOSTextStyle normal = pocket_os_text_style(
        PocketOSTextSize::Normal);
    const PocketOSTextStyle big = pocket_os_text_style(PocketOSTextSize::Big);

    EXPECT_TRUE(small.font != nullptr);
    EXPECT_TRUE(normal.font != nullptr);
    EXPECT_TRUE(big.font == normal.font);
    EXPECT_EQ(static_cast<int>(small.font->atlas->format), 2);
    EXPECT_EQ(static_cast<int>(normal.font->atlas->format), 2);
    EXPECT_EQ(small.font->cell_height, 17);
    EXPECT_EQ(normal.font->cell_height, 33);
    EXPECT_EQ(small.scale, 1);
    EXPECT_EQ(normal.scale, 1);
    EXPECT_EQ(big.scale, 2);
    EXPECT_TRUE(&pocket_os_system_font(PocketOSTextSize::Small) == small.font);
    EXPECT_TRUE(&pocket_os_system_font() == normal.font);

    uint16_t framebuffer[200 * 40] = {};
    Graphics graphics;
    graphics.attach(framebuffer, 200 * 40, 200, 40);
    EXPECT_EQ(graphics.text_width("Hello World!", PocketOSTextSize::Small),
              86);
    EXPECT_EQ(graphics.text_width("Hello World!", PocketOSTextSize::Normal),
              157);
    EXPECT_EQ(graphics.text_width("Hello World!", PocketOSTextSize::Big),
              314);
    EXPECT_EQ(graphics.text_height(PocketOSTextSize::Small), 17);
    EXPECT_EQ(graphics.text_height(), 33);
    EXPECT_EQ(graphics.text_height(PocketOSTextSize::Big), 66);
    graphics.text(0, 0, PocketOSTextSize::Normal, 0xFFFF, "Hello World!");
    int colored = 0, antialiased = 0;
    for (uint16_t pixel : framebuffer) {
        if (pixel != 0) ++colored;
        if (pixel != 0 && pixel != 0xFFFF) ++antialiased;
    }
    EXPECT_TRUE(colored > 300);
    EXPECT_TRUE(antialiased > 100);
}

TEST(Resources_ComponentIconsArePacked32x32OneBppMasks) {
    constexpr size_t COUNT = static_cast<size_t>(PocketOSIcon::Count);
    const void* previous = nullptr;
    for (size_t i = 0; i < COUNT; ++i) {
        const PocketOSImage& icon = pocket_os_icon(
            static_cast<PocketOSIcon>(i));
        EXPECT_TRUE(icon.type == PocketOSImageType::Mask);
        EXPECT_TRUE(icon.surface != nullptr);
        EXPECT_TRUE(icon.surface->format == PocketOSSurfaceFormat::Mask1Bpp);
        EXPECT_EQ(icon.surface->width, 32);
        EXPECT_EQ(icon.surface->height, 32);
        EXPECT_EQ(icon.surface->data_size, 128u);
        EXPECT_TRUE(icon.surface->data != nullptr);
        EXPECT_TRUE(icon.surface->data != previous);
        previous = icon.surface->data;
    }

    EXPECT_TRUE(pocket_os_driver_icon("VIDEO").surface ==
                pocket_os_icon(PocketOSIcon::Video).surface);
    EXPECT_TRUE(pocket_os_service_icon("DATETIME").surface ==
                pocket_os_icon(PocketOSIcon::DateTime).surface);
    EXPECT_TRUE(pocket_os_app_icon("ANIMATION").surface ==
                pocket_os_icon(PocketOSIcon::Animation).surface);
    EXPECT_TRUE(pocket_os_app_icon("GYROACCEL").surface ==
                pocket_os_icon(PocketOSIcon::Sensors).surface);
    EXPECT_TRUE(pocket_os_app_icon("ORIENTATION").surface ==
                pocket_os_icon(PocketOSIcon::Orientation).surface);
    EXPECT_TRUE(pocket_os_app_icon("CORE").surface ==
                pocket_os_icon(PocketOSIcon::Performance).surface);
    EXPECT_TRUE(pocket_os_app_icon("INPUT").surface ==
                pocket_os_icon(PocketOSIcon::Input).surface);
    EXPECT_TRUE(pocket_os_app_icon("AUDIO").surface ==
                pocket_os_icon(PocketOSIcon::Audio).surface);
    EXPECT_TRUE(pocket_os_app_icon("STORAGE").surface ==
                pocket_os_icon(PocketOSIcon::Storage).surface);
    EXPECT_TRUE(pocket_os_app_icon("FOUNTAIN").surface ==
                pocket_os_icon(PocketOSIcon::Animation).surface);
}

TEST(Resources_CrownKeepsNestedRGB565SurfaceAndRenders) {
    using namespace pocketos;
    const PocketOSImage& crown = pocket_os_crown_image();
    EXPECT_TRUE(crown.type == PocketOSImageType::RGB565);
    EXPECT_TRUE(crown.surface != nullptr);
    EXPECT_EQ(crown.surface->width, 64);
    EXPECT_EQ(crown.surface->height, 64);
    EXPECT_EQ(crown.surface->data_size, 64u * 64u * sizeof(uint16_t));

    uint16_t framebuffer[64 * 64] = {};
    Graphics graphics;
    graphics.attach(framebuffer, 64 * 64, 64, 64);
    graphics.image(crown, 0, 0, 1, 0);
    EXPECT_EQ(framebuffer[0], 0xFFFF);
    bool has_artwork = false;
    for (uint16_t pixel : framebuffer) if (pixel != 0xFFFF) has_artwork = true;
    EXPECT_TRUE(has_artwork);
}
