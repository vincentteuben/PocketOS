//
//   ####  ###  ####  #####
//  #     #   # #   # #
//  #     #   # ####  ####
//  #     #   # #  #  #
//   ####  ###  #   # #####
//
//  PocketOS - core - boot
//

// Includes
#include "pocketos/internal.h"

#include "core/boot_logo_filter.h"
#if defined( POCKETOS_NATIVE_BOOT_SVG )
#include "pocketos_boot_native.h"
#endif

namespace pocketos {
namespace {

constexpr uint32_t BOOT_ANIMATION_MS = 3450;
constexpr uint32_t BOOT_HANDOFF_MS = 260;
constexpr uint32_t STATUS_START_MS = 1220;
constexpr uint32_t STATUS_ITEM_MS = 54;

namespace Timeline {
constexpr uint32_t PORTAL_START_MS = 820;
constexpr float PORTAL_START = PORTAL_START_MS * 0.001f;
constexpr float PORTAL_DURATION = 0.62f;
constexpr float WORD_START = 1.28f;
constexpr float LETTER_STAGGER = 0.055f;
constexpr float LETTER_DURATION = 0.34f;
constexpr float CLEAN_LOGO_START = WORD_START + 7.0f * LETTER_STAGGER + LETTER_DURATION;
constexpr float FLY_START = 2.68f;
constexpr float FLY_DURATION = 0.58f;
} // namespace Timeline

constexpr int PARTICLE_COUNT = 34;
constexpr int HUD_NODE_COUNT = 16;
constexpr int DIRECTION_COUNT = 16;
constexpr int8_t DIRECTIONS[DIRECTION_COUNT][2] = { { 100, 0 }, { 92, 38 }, { 71, 71 }, { 38, 92 },
    { 0, 100 }, { -38, 92 }, { -71, 71 }, { -92, 38 }, { -100, 0 }, { -92, -38 }, { -71, -71 }, { -38, -92 },
    { 0, -100 }, { 38, -92 }, { 71, -71 }, { 92, -38 } };

size_t boot_item_count( const PocketOS::State& state ) {
    return state.driver_count + state.service_count;
}

bool boot_item_ok( const PocketOS::State& state, size_t index ) {
    if ( index < state.driver_count ) return state.driver_init_ok[index];
    return state.service_init_ok[index - state.driver_count];
}

uint32_t hash32( uint32_t value ) {
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    return value ^ ( value >> 16 );
}

float hash_unit( uint32_t value ) {
    return ( hash32( value ) & 0xffffu ) * ( 1.0f / 65535.0f );
}

float clamp01( float value ) {
    return clamp_float( value, 0.0f, 1.0f );
}

float smooth_step( float value ) {
    value = clamp01( value );
    return value * value * ( 3.0f - 2.0f * value );
}

// Silk's overshooting arrival curve: fast enough to feel immediate, with a
// restrained settle that remains legible on low-refresh embedded panels.
float spring_out( float value ) {
    value = clamp01( value ) - 1.0f;
    constexpr float overshoot = 1.70158f;
    return 1.0f + ( overshoot + 1.0f ) * value * value * value + overshoot * value * value;
}

int rounded( float value ) {
    return static_cast<int>( value + ( value < 0.0f ? -0.5f : 0.5f ) );
}

uint16_t scale_color( uint16_t color, float brightness ) {
    brightness = clamp01( brightness );

    const int red = static_cast<int>( ( ( color >> 11 ) & 31 ) * brightness );
    const int green = static_cast<int>( ( ( color >> 5 ) & 63 ) * brightness );
    const int blue = static_cast<int>( ( color & 31 ) * brightness );

    return static_cast<uint16_t>( ( red << 11 ) | ( green << 5 ) | blue );
}

bool logo_color_is_blue( uint8_t index ) {
    return index == 1 || index == 3 || index == 5 || index == 7 || index == 8 || index == 10 || index == 11 ||
        index == 14;
}

uint16_t logo_color( uint8_t index, float black_treatment, float fade_to_white ) {
    const uint16_t paper = rgb565( 253, 253, 253 );
    const uint16_t bright_blue = rgb565( 38, 151, 255 );
    const uint16_t original = boot_logo::PALETTE[index & 15u];
    const float coverage = 1.0f - ( ( original >> 11 ) & 31 ) * ( 1.0f / 31.0f );
    const uint16_t neon_base = logo_color_is_blue( index ) ? bright_blue : paper;
    const uint16_t neon = scale_color( neon_base, coverage );
    const uint16_t treated =
        mix565( neon, original, static_cast<uint8_t>( clamp01( 1.0f - black_treatment ) * 255.0f ) );

    return mix565( treated, paper, static_cast<uint8_t>( clamp01( fade_to_white ) * 255.0f ) );
}

void draw_logo_slice( Graphics& graphics, const boot_logo::Slice& slice, float center_x, float center_y,
    float scale, float fade_to_white = 0.0f, float black_treatment = 0.0f ) {
    if ( scale < 0.02f || slice.left >= slice.right ) return;

    const int source_width = slice.right - slice.left;
    const int draw_width = clamp_int( rounded( source_width * scale ), 1, graphics.width() * 3 );
    const int draw_height = clamp_int( rounded( boot_logo::HEIGHT * scale ), 1, graphics.height() * 3 );
    const int left = rounded( center_x - draw_width * 0.5f );
    const int top = rounded( center_y - draw_height * 0.5f );
    uint16_t colors[16];

    for ( int i = 0; i < 16; ++i ) {
        colors[i] = logo_color( static_cast<uint8_t>( i ), black_treatment, fade_to_white );
    }

    // Enlarging the original wordmark must use the same filtered RGB565
    // palette on every target, not a Linux-only special case.
    if ( scale > 1.0f &&
        boot_logo::draw_filtered( graphics, slice.runs, slice.run_count, source_width, boot_logo::HEIGHT,
            left, top, draw_width, draw_height, colors ) )
        return;

    size_t source_position = 0;

    for ( size_t run_index = 0; run_index < slice.run_count; ++run_index ) {
        const uint16_t packed = slice.runs[run_index];
        int remaining = packed >> 4;
        const uint8_t palette_index = packed & 15u;

        while ( remaining > 0 ) {
            const int source_x = static_cast<int>( source_position % source_width );
            const int source_y = static_cast<int>( source_position / source_width );
            const int row_count = clamp_int( remaining, 1, source_width - source_x );

            if ( palette_index != boot_logo::BACKGROUND_INDEX ) {
                const int x0 = left + source_x * draw_width / source_width;
                const int x1 = left + ( source_x + row_count ) * draw_width / source_width;
                const int y0 = top + source_y * draw_height / boot_logo::HEIGHT;
                const int y1 = top + ( source_y + 1 ) * draw_height / boot_logo::HEIGHT;

                if ( x1 > x0 && y1 > y0 ) {
                    graphics.fill_rect( x0, y0, x1 - x0, y1 - y0, colors[palette_index] );
                }
            }

            source_position += static_cast<size_t>( row_count );
            remaining -= row_count;
        }
    }
}

void draw_wordmark(
    Graphics& graphics, float center_x, float center_y, float scale, float fade_to_white = 0.0f ) {
    const float origin_x = center_x - boot_logo::WIDTH * scale * 0.5f;
    for ( size_t i = 0; i < boot_logo::SLICE_COUNT; ++i ) {
        const auto& slice = boot_logo::SLICES[i];
        const float slice_center = origin_x + ( slice.left + slice.right ) * scale * 0.5f;
        draw_logo_slice( graphics, slice, slice_center, center_y, scale, fade_to_white );
    }
}

void thick_line( Graphics& graphics, int x0, int y0, int x1, int y1, int thickness, uint16_t color ) {
    graphics.line( x0, y0, x1, y1, color );
    if ( thickness < 2 ) return;

    if ( x0 == x1 )
        graphics.line( x0 + 1, y0, x1 + 1, y1, color );
    else
        graphics.line( x0, y0 + 1, x1, y1 + 1, color );
}

void draw_circuit_trace( Graphics& graphics, int index, float progress, float opacity, float center_y ) {
    const bool from_left = ( index & 1 ) == 0;
    const int width = graphics.width();
    const int height = graphics.height();
    const int margin = clamp_int( height / 11, 12, 58 );
    const int start_x = from_left ? 0 : width - 1;
    const int start_y = margin + static_cast<int>( hash_unit( index * 73u + 3u ) * ( height - margin * 2 ) );
    const int elbow_x = width / 2 +
        ( from_left ? -1 : 1 ) *
            ( width * ( 22 + static_cast<int>( hash_unit( index * 31u + 17u ) * 15.0f ) ) / 100 );
    const int target_y = rounded( center_y ) + ( ( index % 7 ) - 3 ) * clamp_int( height / 40, 5, 18 );
    const int end_x = width / 2 + ( from_left ? -1 : 1 ) * clamp_int( width / 52, 5, 24 );
    const uint16_t bright_blue = rgb565( 38, 151, 255 );
    const uint16_t track = scale_color( bright_blue, opacity * 0.34f );
    const int thickness = width >= 600 ? 2 : 1;

    thick_line( graphics, start_x, start_y, elbow_x, start_y, thickness, track );
    thick_line( graphics, elbow_x, start_y, elbow_x, target_y, thickness, track );
    thick_line( graphics, elbow_x, target_y, end_x, target_y, thickness, track );

    const int first_length = abs( elbow_x - start_x );
    const int second_length = abs( target_y - start_y );
    const int third_length = abs( end_x - elbow_x );
    const int total_length = first_length + second_length + third_length;
    int distance = static_cast<int>( clamp01( progress ) * total_length );
    int pulse_x = start_x;
    int pulse_y = start_y;

    if ( distance < first_length ) {
        pulse_x += ( elbow_x >= start_x ? distance : -distance );
    } else if ( ( distance -= first_length ) < second_length ) {
        pulse_x = elbow_x;
        pulse_y += ( target_y >= start_y ? distance : -distance );
    } else {
        distance -= second_length;
        pulse_x = elbow_x + ( end_x >= elbow_x ? 1 : -1 ) * clamp_int( distance, 0, third_length );
        pulse_y = target_y;
    }

    const int pulse_radius = clamp_int( graphics.width() / 210, 2, 5 );
    graphics.fill_circle( pulse_x, pulse_y, index % 5 == 0 ? pulse_radius + 1 : pulse_radius,
        scale_color( bright_blue, opacity ) );
}

void draw_status_rail( PocketOS& os, uint32_t elapsed, float center_y, float logo_height ) {
    auto* state = S( &os );
    Graphics& graphics = state->graphics;
    const size_t count = boot_item_count( *state );

    if ( !count || elapsed < STATUS_START_MS || elapsed >= 2660 ) return;

    const float elapsed_float = static_cast<float>( elapsed );
    const float appear = smooth_step( ( elapsed_float - static_cast<float>( STATUS_START_MS ) ) / 180.0f );
    const float disappear = 1.0f - smooth_step( ( elapsed_float - 2380.0f ) / 260.0f );
    const float opacity = appear * disappear;
    const int dot = clamp_int( graphics.width() / 125, 2, 5 );
    const int gap = clamp_int( dot, 2, 5 );
    const int total_width = static_cast<int>( count ) * dot + static_cast<int>( count - 1 ) * gap;
    const int start_x = ( graphics.width() - total_width ) / 2;
    const int y =
        clamp_int( rounded( center_y + logo_height * 0.5f ) + clamp_int( graphics.height() / 22, 8, 18 ), 0,
            graphics.height() - dot );
    size_t complete_count = ( elapsed - STATUS_START_MS ) / STATUS_ITEM_MS;

    if ( complete_count > count ) complete_count = count;

    const uint16_t paper = rgb565( 253, 253, 253 );
    const uint16_t faint = mix565( paper, rgb565( 112, 112, 112 ), static_cast<uint8_t>( 70 * opacity ) );
    const uint16_t complete = mix565( paper, rgb565( 69, 126, 177 ), static_cast<uint8_t>( 210 * opacity ) );
    const uint16_t starting = mix565( paper, rgb565( 38, 151, 255 ), static_cast<uint8_t>( 255 * opacity ) );
    const uint16_t failed = mix565( paper, rgb565( 220, 65, 55 ), static_cast<uint8_t>( 230 * opacity ) );

    for ( size_t i = 0; i < count; ++i ) {
        uint16_t color = faint;

        if ( i < complete_count )
            color = boot_item_ok( *state, i ) ? complete : failed;
        else if ( i == complete_count )
            color = starting;

        graphics.round_rect(
            start_x + static_cast<int>( i ) * ( dot + gap ), y, dot, dot, dot / 2, color, true );
    }
}

void render_startup( PocketOS& os, float time ) {
    auto* state = S( &os );
    Graphics& graphics = state->graphics;
    const int width = graphics.width();
    const int height = graphics.height();
    const int minimum = width < height ? width : height;
    const uint16_t black = rgb565( 0, 0, 0 );
    const uint16_t paper = rgb565( 253, 253, 253 );
    const uint16_t bright_blue = rgb565( 38, 151, 255 );
    const float width_scale = width * 0.80f / boot_logo::WIDTH;
    const float height_scale = height * 0.32f / boot_logo::HEIGHT;
    const float logo_scale = width_scale < height_scale ? width_scale : height_scale;
    const float logo_width = boot_logo::WIDTH * logo_scale;
    const float logo_height = boot_logo::HEIGHT * logo_scale;
    const float center_x = width * 0.5f;
    const float center_y = height * ( height > width ? 0.44f : 0.50f );
    const float origin_x = center_x - logo_width * 0.5f;

    const float white_wipe = smooth_step( ( time - Timeline::PORTAL_START ) / Timeline::PORTAL_DURATION );

    graphics.clear( white_wipe >= 1.0f ? paper : black );

    if ( white_wipe > 0.0f && white_wipe < 1.0f ) {
        const int white_width = rounded( width * white_wipe );
        const int white_left = ( width - white_width ) / 2;
        graphics.fill_rect( white_left, 0, white_width, height, paper );
    }

    const float circuit_opacity =
        smooth_step( ( time - 0.02f ) / 0.16f ) * ( 1.0f - smooth_step( ( time - 0.70f ) / 0.36f ) );

    if ( circuit_opacity > 0.0f ) {
        for ( int i = 0; i < 12; ++i ) {
            const float arrival =
                ( time - 0.03f - ( i % 4 ) * 0.018f ) / ( 0.43f + hash_unit( i * 19u ) * 0.13f );
            draw_circuit_trace( graphics, i, smooth_step( arrival ), circuit_opacity, center_y );
        }
    }

    if ( time > 0.04f && time < 1.16f ) {
        const float burst = clamp01( ( time - 0.04f ) / 0.74f );
        const float particle_fade = 1.0f - smooth_step( ( time - 0.58f ) / 0.55f );

        for ( int i = 0; i < PARTICLE_COUNT; ++i ) {
            const int direction = static_cast<int>( hash32( i * 37u + 11u ) % DIRECTION_COUNT );
            const float speed = minimum * ( 0.22f + hash_unit( i * 71u + 19u ) * 0.40f );
            const float radius = minimum * 0.015f + burst * speed;
            const int x = rounded( center_x + DIRECTIONS[direction][0] * radius / 100.0f );
            const int y = rounded( center_y + DIRECTIONS[direction][1] * radius * 0.62f / 100.0f );
            const float energy = 0.38f + hash_unit( i * 13u + 7u ) * 0.62f;

            graphics.fill_circle( x, y, ( i % 11 == 0 && minimum >= 300 ) ? 3 : 2,
                scale_color( bright_blue, particle_fade * energy ) );
        }

        for ( int ring = 0; ring < 2; ++ring ) {
            const float travel = clamp01( ( time - 0.10f - ring * 0.075f ) / 0.62f );
            if ( travel > 0.0f && travel < 1.0f ) {
                const int radius = rounded( minimum * ( 0.055f + travel * ( 0.29f + ring * 0.055f ) ) );
                graphics.circle( rounded( center_x ), rounded( center_y ), radius,
                    scale_color( bright_blue, ( 1.0f - travel ) * ( 0.88f - ring * 0.18f ) ) );
            }
        }
    }

    const float hud_opacity =
        smooth_step( ( time - 0.13f ) / 0.22f ) * ( 1.0f - smooth_step( ( time - 0.78f ) / 0.38f ) );

    if ( hud_opacity > 0.0f ) {
        const float angle = time * 2.8f;
        const float rotation_cos = cosf( angle );
        const float rotation_sin = sinf( angle );

        for ( int node = 0; node < HUD_NODE_COUNT; ++node ) {
            const float direction_x = DIRECTIONS[node][0] * 0.01f;
            const float direction_y = DIRECTIONS[node][1] * 0.01f;
            const float radius = minimum * ( node & 1 ? 0.245f : 0.215f );
            const float cosine = rotation_cos * direction_x - rotation_sin * direction_y;
            const float sine = rotation_sin * direction_x + rotation_cos * direction_y;

            graphics.fill_circle( rounded( center_x + cosine * radius ), rounded( center_y + sine * radius ),
                node % 4 == 0 && minimum >= 300 ? 3 : 2,
                scale_color( bright_blue, hud_opacity * ( node & 1 ? 0.32f : 0.72f ) ) );
        }
    }

    if ( white_wipe > 0.0f && white_wipe < 1.0f ) {
        const int white_width = rounded( width * white_wipe );
        const int white_left = ( width - white_width ) / 2;
        const int edge = clamp_int( width / 150, 2, 5 );
        const uint16_t edge_color = mix565( bright_blue, paper, static_cast<uint8_t>( white_wipe * 132.0f ) );

        graphics.fill_rect( white_left - edge, 0, edge, height, edge_color );
        graphics.fill_rect( white_left + white_width, 0, edge, height, edge_color );

        for ( int shard = 0; shard < 12; ++shard ) {
            const int y = height / 20 + static_cast<int>( hash_unit( shard * 47u + 2u ) * height * 0.90f );
            const int length = clamp_int( width / 100, 3, 8 ) +
                static_cast<int>( hash_unit( shard * 23u ) * width * 0.027f );
            const int portal_edge = shard & 1 ? white_left : white_left + white_width;
            const int direction = shard & 1 ? -1 : 1;

            graphics.fill_rect( portal_edge + direction * ( edge * 2 + shard * edge ), y, length,
                shard % 3 == 0 ? 3 : 2,
                mix565( bright_blue, paper, static_cast<uint8_t>( white_wipe * 115.0f ) ) );
        }
    }

    const float fly = smooth_step( ( time - Timeline::FLY_START ) / Timeline::FLY_DURATION );
#if defined( POCKETOS_NATIVE_BOOT_SVG )
    // The settled banner is a native-size SVG export, not an enlarged bitmap.
    // Keep the existing per-letter arrival and warp phases unchanged.
    if ( time >= Timeline::CLEAN_LOGO_START && fly <= 0.0f &&
        pocketos_native_boot::width <= graphics.width() &&
        pocketos_native_boot::height <= graphics.height() ) {
        const int x0 = rounded( center_x - pocketos_native_boot::width * 0.5f );
        const int y0 = rounded( center_y - pocketos_native_boot::height * 0.5f );
        int x = 0, y = 0;

        for ( const auto run : pocketos_native_boot::runs ) {
            const int n = static_cast<int>( run >> 16 );
            const uint16_t color = static_cast<uint16_t>( run );

            if ( color != paper ) graphics.fill_rect( x0 + x, y0 + y, n, 1, color );
            x += n;

            if ( x == pocketos_native_boot::width ) {
                x = 0;
                ++y;
            }
        }

        draw_status_rail( os, static_cast<uint32_t>( time * 1000.0f ), center_y,
            static_cast<float>( pocketos_native_boot::height ) );
        return;
    }
#endif
    if ( fly <= 0.0f ) {
        const auto& mark = boot_logo::SLICES[0];
        const float pop = spring_out( ( time - 0.08f ) / 0.58f );
        const float slide = smooth_step( ( time - 0.90f ) / 0.55f );
        const float final_mark_x = origin_x + ( mark.left + mark.right ) * logo_scale * 0.5f;
        const float mark_x = center_x + ( final_mark_x - center_x ) * slide;
        const float bounce_y = sinf( slide * 7.8539816f ) * ( 1.0f - slide ) * height * 0.025f;
        const float black_treatment = 1.0f - smooth_step( ( white_wipe - 0.08f ) / 0.64f );

        draw_logo_slice(
            graphics, mark, mark_x, center_y - bounce_y, logo_scale * pop, 0.0f, black_treatment );

        for ( size_t i = 1; i < boot_logo::SLICE_COUNT; ++i ) {
            const auto& letter = boot_logo::SLICES[i];
            const float local = ( time - Timeline::WORD_START - ( i - 1 ) * Timeline::LETTER_STAGGER ) /
                Timeline::LETTER_DURATION;

            if ( local <= 0.0f ) continue;

            const float settle = smooth_step( local );
            const float letter_spring = spring_out( local );
            const float letter_x = origin_x + ( letter.left + letter.right ) * logo_scale * 0.5f;
            const float direction = i & 1u ? 1.0f : -1.0f;

            draw_logo_slice( graphics, letter, letter_x,
                center_y + direction * ( 1.0f - settle ) * height * 0.10f,
                logo_scale * ( 0.76f + 0.24f * letter_spring ) );
        }

        if ( time > 1.24f && time < Timeline::CLEAN_LOGO_START ) {
            for ( int i = 0; i < 24; ++i ) {
                const float born = 1.24f + hash_unit( i * 29u + 5u ) * 0.42f;
                const float life = clamp01( ( time - born ) / 0.30f );

                if ( time < born || life >= 1.0f ) continue;

                const int x =
                    rounded( origin_x + logo_width * ( 0.28f + hash_unit( i * 43u + 3u ) * 0.68f ) );
                const float direction = i & 1 ? -1.0f : 1.0f;
                const int y = rounded( center_y +
                    direction *
                        ( logo_height * 0.30f +
                            life * logo_height * ( 0.33f + hash_unit( i * 17u ) * 0.48f ) ) );

                graphics.fill_circle( x, y, i % 7 == 0 && minimum >= 300 ? 3 : 2,
                    mix565( bright_blue, paper, static_cast<uint8_t>( life * 255.0f ) ) );
            }
        }
    } else if ( fly < 1.0f ) {
        const float warp_envelope = sinf( fly * 3.1415927f );

        for ( int lane = 0; lane < 18; ++lane ) {
            const float seed = hash_unit( lane * 67u + 4u );
            float travel = seed + fly * ( 0.72f + hash_unit( lane * 31u + 8u ) * 0.74f );

            while ( travel > 1.0f )
                travel -= 1.0f;

            const int head_x = rounded( width - travel * ( width + width / 5 ) );
            const int lane_y =
                height / 28 + static_cast<int>( hash_unit( lane * 89u + 1u ) * height * 0.93f );
            const int length = rounded( ( width * 0.027f + seed * width * 0.18f ) * warp_envelope );

            graphics.fill_rect( head_x, lane_y, length, lane % 6 == 0 ? 3 : 2,
                mix565( bright_blue, paper,
                    static_cast<uint8_t>(
                        clamp01( 1.0f - warp_envelope * ( 0.28f + seed * 0.42f ) ) * 255.0f ) ) );
        }

        for ( int streak = 0; streak < 7; ++streak ) {
            const float random = hash_unit( streak * 41u + 9u );
            const int length = rounded( ( width * 0.12f + random * width * 0.26f ) * ( 1.0f - fly ) );
            const int x = rounded( origin_x - length + fly * width * 0.77f );
            const int y = rounded( center_y - logo_height * 0.45f + streak * logo_height * 0.15f );

            graphics.fill_rect( x, y, length, streak % 3 == 0 ? 3 : 2,
                mix565( bright_blue, paper, static_cast<uint8_t>( ( 0.42f + fly * 0.58f ) * 255.0f ) ) );
        }

        if ( fly < 0.72f ) {
            graphics.circle(
                rounded( origin_x + boot_logo::SLICES[0].right * logo_scale * 0.5f + fly * width * 0.20f ),
                rounded( center_y ), rounded( minimum * ( 0.21f + fly * 0.35f ) ),
                mix565( bright_blue, paper, static_cast<uint8_t>( ( 0.22f + fly * 0.78f ) * 255.0f ) ) );
        }

        draw_wordmark( graphics, center_x + fly * width * 0.98f, center_y - fly * height * 0.033f,
            logo_scale * ( 1.0f + fly * 0.08f ), smooth_step( ( fly - 0.38f ) / 0.52f ) );
    }

    draw_status_rail( os, static_cast<uint32_t>( time * 1000.0f ), center_y, logo_height );
}

} // namespace


void update_boot( PocketOS& os ) {
    auto* state = S( &os );
    if ( !state->boot_active ) return;

    const uint32_t elapsed = os.clock_millis() - state->boot_started_ms;

    if ( !state->boot_sound_played && ( elapsed >= Timeline::PORTAL_START_MS || !os.animations_enabled() ) ) {
        state->boot_sound_played = true;
        if ( !state->audio_muted && os.platform_.audio_play_pcm_s16 ) {
            const PocketOSAudioClip& sound = pocket_os_boot_sound();
            os.platform_.audio_play_pcm_s16(
                os.platform_.user, sound.samples, sound.frame_count, sound.sample_rate, sound.channels );
        }
    }

    if ( !os.animations_enabled() ) {
        animate( os, &state->boot_fade, 1.0f, 0 );
        state->boot_active = false;
        state->silk.begin_transition( os );
        os.invalidate();
        return;
    }

    if ( elapsed < BOOT_ANIMATION_MS ) {
        os.invalidate();
        return;
    }

    if ( !state->boot_fade_started ) {
        state->boot_fade_started = true;
        animate( os, &state->boot_fade, 1.0f, BOOT_HANDOFF_MS );
    }

    if ( state->boot_fade >= 0.999f ) {
        state->boot_active = false;
        state->silk.begin_transition( os );
    }
}

void render_boot( PocketOS& os ) {
    auto* state = S( &os );
    const uint32_t elapsed = os.clock_millis() - state->boot_started_ms;
    const float time =
        clamp_float( elapsed * ( 1.0f / 1000.0f ), 0.0f, BOOT_ANIMATION_MS * ( 1.0f / 1000.0f ) );

    render_startup( os, time );

    if ( state->boot_fade > 0.0f ) {
        state->graphics.fade_to( os.theme_color( ThemeBackgroundLow ),
            static_cast<uint8_t>( clamp01( state->boot_fade ) * 255.0f ) );
    }
}

} // namespace pocketos
