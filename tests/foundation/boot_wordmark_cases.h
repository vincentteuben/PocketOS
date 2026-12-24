//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - foundation - boot wordmark cases
//

#pragma once
// Includes
#include "core/boot_logo_filter.h"
#include "resources/images/pocketos_boot_logo_compact_rle.h"

// Hand-authored 2x2 palette RLE: one red pixel, three transparent pixels.
// On enlargement, centre samples interpolate each axis at 0,64,192,256.
// The RGB565 red channel is 31; intermediate levels are 23,7 then 17,5,1.
// Full framebuffer, guard words and independent damage assertions included.
TEST( BootWordmark_FilteredRGB565AndClipping ) {
    constexpr uint16_t colors[16] = { 0xFFFF, 0xF800 };
    constexpr uint16_t runs[] = { 17, 48 };
    PrimitiveFrame<4, 4> f;
    pocketos::boot_logo::FilterWork work;

    EXPECT_EQ( pocketos::boot_logo::filter_scratch_bytes, 1024u );
    EXPECT_TRUE( pocketos::boot_logo::draw_filtered( f.graphics, runs, 2, 2, 2, 0, 0, 4, 4, colors, &work ) );
    EXPECT_EQ( work.decoded_pixels, 4u );
    EXPECT_EQ( work.destination_samples, 16u );

    constexpr uint16_t expected[] = {
        0xF800, 0xB800, 0x3800, 0, 0xB800, 0x8800, 0x2800, 0, 0x3800, 0x2800, 0x0800, 0, 0, 0, 0, 0 };
    f.expect( expected );

    auto damage = f.graphics.damage();
    EXPECT_TRUE( damage.valid );
    EXPECT_EQ( damage.x, 0 );
    EXPECT_EQ( damage.y, 0 );
    EXPECT_EQ( damage.w, 3 );
    EXPECT_EQ( damage.h, 3 );

    PrimitiveFrame<3, 3> clipped;
    EXPECT_TRUE(
        pocketos::boot_logo::draw_filtered( clipped.graphics, runs, 2, 2, 2, -1, -1, 4, 4, colors, &work ) );
    EXPECT_EQ( work.decoded_pixels, 4u );
    EXPECT_EQ( work.destination_samples, 9u );

    constexpr uint16_t crop[] = { 0x8800, 0x2800, 0, 0x2800, 0x0800, 0, 0, 0, 0 };
    clipped.expect( crop );
    damage = clipped.graphics.damage();
    EXPECT_TRUE( damage.valid );
    EXPECT_EQ( damage.w, 2 );
    EXPECT_EQ( damage.h, 2 );
}

TEST( BootWordmark_TransparentPaletteAndMalformedRuns ) {
    constexpr uint16_t colors[16] = { 0xFFFF, 0xF800 };

    // Two pixels horizontally on blue: source index zero must use actual
    // destination RGB565, never the palette's white background.
    constexpr uint16_t runs[] = { 16, 17 };
    PrimitiveFrame<4, 2> f;

    f.graphics.clear( 0x001F );
    f.graphics.begin_frame();
    EXPECT_TRUE( pocketos::boot_logo::draw_filtered( f.graphics, runs, 2, 2, 1, 0, 0, 4, 2, colors ) );

    constexpr uint16_t expected[] = { 0x001F, 0x3817, 0xB807, 0xF800, 0x001F, 0x3817, 0xB807, 0xF800 };
    f.expect( expected );

    f.graphics.begin_frame();

    constexpr uint16_t transparent[] = { 32 };
    EXPECT_TRUE( pocketos::boot_logo::draw_filtered( f.graphics, transparent, 1, 2, 1, 0, 0, 4, 2, colors ) );

    constexpr uint16_t truncated[] = { 17 };
    constexpr uint16_t too_long[] = { 49 };
    constexpr uint16_t zero_run[] = { 0, 32 };

    EXPECT_FALSE( pocketos::boot_logo::draw_filtered( f.graphics, truncated, 1, 2, 1, 0, 0, 4, 2, colors ) );
    EXPECT_FALSE( pocketos::boot_logo::draw_filtered( f.graphics, too_long, 1, 2, 1, 0, 0, 4, 2, colors ) );
    EXPECT_FALSE( pocketos::boot_logo::draw_filtered( f.graphics, zero_run, 2, 2, 1, 0, 0, 4, 2, colors ) );

    pocketos::boot_logo::FilterWork work;
    EXPECT_TRUE(
        pocketos::boot_logo::draw_filtered( f.graphics, runs, 2, 2, 1, -10, 0, 4, 2, colors, &work ) );
    EXPECT_EQ( work.decoded_pixels, 0u );
    EXPECT_EQ( work.destination_samples, 0u );
    EXPECT_FALSE( f.graphics.damage().valid );
    f.expect( expected );
}

TEST( BootWordmark_ApprovedRleWorkBudget ) {
    // All approved slices remain valid and require only a single decode of
    // their RLE rows, no matter how much the original asset is enlarged.
    using namespace pocketos;
    const int w = 1600, h = 960;
    std::vector<uint16_t> fb( size_t( w ) * h, 0x001F );
    Graphics g;

    g.attach( fb.data(), fb.size(), w, h );

    for ( const auto& slice : boot_logo::SLICES ) {
        const int sw = slice.right - slice.left;
        const int dw = sw * 2, dh = boot_logo::HEIGHT * 2;
        boot_logo::FilterWork work;

        EXPECT_TRUE( boot_logo::draw_filtered( g, slice.runs, slice.run_count, sw, boot_logo::HEIGHT,
            slice.left * 2, 20, dw, dh, boot_logo::PALETTE, &work ) );
        EXPECT_EQ( work.decoded_pixels, size_t( sw ) * boot_logo::HEIGHT );
        EXPECT_EQ( work.destination_samples, size_t( dw ) * dh );
    }
}

TEST( BootWordmark_CompactInteractiveAssetBudgetAndSlices ) {
    // The browser build selects the compact resource; native targets retain
    // the approved full-resolution wordmark. Verify all nine animated slices
    // still render and honor the exact original palette and transparent gaps.
    using namespace pocketos;
    namespace small = boot_logo_compact;
    EXPECT_EQ( small::WIDTH, 160 );
    EXPECT_EQ( small::HEIGHT, 36 );
    EXPECT_EQ( small::SLICE_COUNT, 9u );
    EXPECT_TRUE( small::RLE_BYTES <= 3100u );

    for ( size_t i = 0; i < 16; ++i )
        EXPECT_EQ( small::PALETTE[i], boot_logo::PALETTE[i] );

    constexpr int w = small::WIDTH * 4, h = small::HEIGHT * 4;
    constexpr uint16_t bg = 0x07e0;
    std::vector<uint16_t> fb( size_t( w ) * h, bg );
    Graphics g;

    g.attach( fb.data(), fb.size(), w, h );

    size_t bytes = 0;
    int previous_right = 0;

    for ( const auto& slice : small::SLICES ) {
        EXPECT_TRUE(
            slice.left >= previous_right && slice.right > slice.left && slice.right <= small::WIDTH );

        const auto sw = slice.right - slice.left;
        size_t length = 0;
        bool ink = false;

        for ( size_t i = 0; i < slice.run_count; ++i ) {
            EXPECT_TRUE( ( slice.runs[i] >> 4 ) > 0 );
            length += slice.runs[i] >> 4;
            ink |= ( slice.runs[i] & 15 ) != small::BACKGROUND_INDEX;
        }

        EXPECT_EQ( length, size_t( sw ) * small::HEIGHT );
        EXPECT_TRUE( ink );
        bytes += slice.run_count * sizeof( uint16_t );
        EXPECT_TRUE( boot_logo::draw_filtered( g, slice.runs, slice.run_count, sw, small::HEIGHT,
            slice.left * 4, 0, sw * 4, h, small::PALETTE ) );

        bool non_background = false;

        for ( int y = 0; y < h; ++y )
            for ( int x = slice.left * 4; x < slice.right * 4; ++x )
                non_background |= fb[size_t( y ) * w + x] != bg;

        EXPECT_TRUE( non_background );

        bool gap_unchanged = true;

        for ( int y = 0; y < h; ++y )
            for ( int x = previous_right * 4; x < slice.left * 4; ++x )
                gap_unchanged &= fb[size_t( y ) * w + x] == bg;

        EXPECT_TRUE( gap_unchanged );
        previous_right = slice.right;
    }

    EXPECT_EQ( bytes, small::RLE_BYTES );
    EXPECT_EQ( previous_right, small::WIDTH );
}
