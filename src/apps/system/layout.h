//
//   #### #   #  #### ##### ##### #   #
//  #      # #  #       #   #     ## ##
//   ###    #    ###    #   ####  # # #
//      #   #       #   #   #     #   #
//  ####    #   ####    #   ##### #   #
//
//  PocketOS - system - layout
//

#pragma once
// Includes
#include <stdint.h>
#include "pocketos/display_profile.h"

namespace pocketos_system {

// The page identity is independent of its position in the capability-filtered
// carousel. A hot-plugged sensor can add pages without selecting a new one.
enum class Page : uint8_t {
    Core,
    Memory,
    Power,
    Storage,
    Video,
    Audio,
    Input,
    Orientation,
    Gyroscope,
    Accelerometer,
    Network,
    RTC,
    Hardware,
    Performance,
    Registry,
    Log,
    Applications,
    Theme,
    Count
};

struct Capabilities {
    bool power = false, storage = false, video = false, audio = false, input = false;
    bool orientation = false, network = false, rtc = false, hardware = false;
    bool performance = false, registry = false, log = false, applications = false, theme = false;
};

struct Catalogue {
    Page pages[static_cast<unsigned>( Page::Count )] = {};
    int count = 0;

    constexpr void add( Page page ) { pages[count++] = page; }

    constexpr int index( Page page ) const {
        for ( int i = 0; i < count; ++i )
            if ( pages[i] == page ) return i;
        return -1;
    }

    constexpr Page at( int index ) const { return index >= 0 && index < count ? pages[index] : Page::Core; }
};

constexpr Catalogue catalogue( Capabilities caps ) {
    Catalogue result{};
    result.add( Page::Core );
    result.add( Page::Memory );
    if ( caps.power ) result.add( Page::Power );
    if ( caps.storage ) result.add( Page::Storage );
    if ( caps.video ) result.add( Page::Video );
    if ( caps.audio ) result.add( Page::Audio );
    if ( caps.input ) result.add( Page::Input );

    if ( caps.orientation ) {
        result.add( Page::Orientation );
        result.add( Page::Gyroscope );
        result.add( Page::Accelerometer );
    }

    if ( caps.network ) result.add( Page::Network );
    if ( caps.rtc ) result.add( Page::RTC );
    if ( caps.hardware ) result.add( Page::Hardware );
    if ( caps.performance ) result.add( Page::Performance );
    if ( caps.registry ) result.add( Page::Registry );
    if ( caps.log ) result.add( Page::Log );
    if ( caps.applications ) result.add( Page::Applications );
    if ( caps.theme ) result.add( Page::Theme );
    return result;
}

constexpr int smaller( int a, int b ) {
    return a < b ? a : b;
}

constexpr int larger( int a, int b ) {
    return a > b ? a : b;
}

constexpr int clamp( int value, int lo, int hi ) {
    return value < lo ? lo : value > hi ? hi : value;
}

struct Rect {
    int x, y, w, h;

    constexpr bool contains( int px, int py ) const {
        return w > 0 && h > 0 && px >= x && py >= y && px - x < w && py - y < h;
    }

    constexpr Rect shifted( int dx ) const { return { x + dx, y, w, h }; }

    constexpr Rect inset( int margin ) const {
        return { x + margin, y + margin, larger( 0, w - 2 * margin ), larger( 0, h - 2 * margin ) };
    }
};

// The accepted System reference sheet uses a 360 x 250 logical frame.
// Placement scales per axis; font and icon thickness scale uniformly.
struct Layout {
    int width, height, origin;
    pocketos::DisplayTokens tokens;
    Rect header, body, previous, details, next;

    constexpr int scale( int nominal ) const {
        return larger( 1, smaller( ( width * nominal + 180 ) / 360, ( height * nominal + 125 ) / 250 ) );
    }

    constexpr int font( int nominal ) const { return larger( 5, scale( nominal ) ); }

    constexpr Rect ref( int x, int y, int w, int h ) const {
        const int x0 = width * x / 360, y0 = height * y / 250;
        return { origin + x0, y0, larger( 1, width * ( x + w ) / 360 - x0 ),
            larger( 1, height * ( y + h ) / 250 - y0 ) };
    }

    explicit constexpr Layout( int w, int h, int offset = 0 )
        : width( w ), height( h ), origin( offset ), tokens( pocketos::display_tokens( w, h ) ), header{},
          body{}, previous{}, details{}, next{} {
        tokens.small_font = font( 11 );
        tokens.normal_font = font( 13 );
        tokens.large_font = font( 16 );
        tokens.gap = scale( 6 );
        tokens.radius = scale( 6 );
        header = ref( 10, 8, 340, 26 );
        body = ref( 18, 42, 324, 161 );
        previous = ref( 10, 213, 68, 27 );
        next = ref( 282, 213, 68, 27 );
        details = ref( 88, 213, 184, 27 );
    }
};

//                    __________
//      pin -----   |          |    +-----------+
//                  |   meter  |    | full      |
//                  |          |    |-----------|
//                  |~~~~~~~~~~|    |   live    |
//      pin -----   |__________|    +-----------+
// Fill is vertical and strictly contained in the rectangular well. Empty,
// full and partial fills share one geometry with the independent NULL tests.
enum class MeterKind : uint8_t { Battery, Chip, SD };

struct MeterLayout {
    Rect shell, well, label, terminal;
};

constexpr MeterLayout meter_layout( Rect body, MeterKind kind ) {
    const int label_h = larger( 0, body.h / 6 );
    const int height = larger( 0, body.h - label_h );
    const int top = kind == MeterKind::Battery ? height / 9 : 0;
    const int shell_h = height - top;
    const int shell_w = smaller( body.w * 3 / 4, shell_h * 2 / 3 );
    const int border = larger( 1, shell_w / 12 );
    const int x = body.x + ( body.w - shell_w ) / 2;
    const int y = body.y + top;
    const Rect shell{ x, y, shell_w, shell_h };
    Rect well = shell.inset( border );

    if ( kind == MeterKind::SD ) {
        const int contacts = shell_h / 4;
        well.y += contacts;
        well.h = larger( 0, well.h - contacts );
    }

    const Rect terminal{ x + shell_w / 3, body.y, shell_w / 3, top };
    const Rect label{ body.x, body.y + height, body.w, label_h };

    return { shell, well, label, terminal };
}

constexpr Rect meter_fill( Rect well, int percent ) {
    const int height =
        well.h > 0 ? static_cast<int>( static_cast<int64_t>( well.h ) * clamp( percent, 0, 100 ) / 100 ) : 0;
    return { well.x, well.y + well.h - height, larger( 0, well.w ), height };
}

constexpr int fraction_percent( int numerator, int denominator ) {
    if ( numerator < 0 || denominator <= 0 || numerator > denominator ) return -1;
    return static_cast<int>( static_cast<int64_t>( numerator ) * 100 / denominator );
}
}
