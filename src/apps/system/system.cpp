//
//   #### #   #  #### ##### ##### #   #
//  #      # #  #       #   #     ## ##
//   ###    #    ###    #   ####  # # #
//      #   #       #   #   #     #   #
//  ####    #   ####    #   ##### #   #
//
//  PocketOS - system
//

// Includes
#include "apps/app_state.h"
#include "apps/system/runtime.h"
#include "apps/system/layout.h"
#include "apps/system/video_profile.h"
#include "apps/registry/editor.h"

#if POCKET_OS_APP_SYSTEM
namespace {
using namespace pocketos_app;
using namespace pocketos_system;

// +----------------------------------------------------------------------+
// |  P O C K E T O S   /   S Y S T E M                                   |
// |  One application, one local carousel, live snapshots from services.   |
// |  No hardware register access in the renderer.                        |
// +----------------------------------------------------------------------+
constexpr uint16_t POWER_GREEN = 0x2488;
constexpr uint16_t WARNING_RED = 0xB904;

struct State {
    Page page = Page::Core;
    uint32_t page_mask = 0;
    int list_start = 0;
    pocketos_registry_ui::Editor editor{};
    bool registry_settings = false;
    bool core_detail = false;
    VideoHistory video_history{};
    VideoView video_view = VideoView::Overview;
    VideoView previous_video_view = VideoView::Overview;
    uint32_t benchmark_phase = 0;
    bool benchmark_running = true, benchmark_sparse = false;
    uint32_t benchmark_sample_ms = 0;
    int32_t benchmark_app = -1, benchmark_present = -1, benchmark_rotate = -1;
    bool benchmark_sampled = false;
};

Capabilities available( PocketOSAppContext& c ) {
    constexpr uint32_t cap = pocket_os_target_capabilities();
    Capabilities a{};

    a.power = POCKET_OS_SERVICE_POWER
        ? ( cap & PocketOSCapabilityPower ) != 0 && c.service_bool( "POWER", "ready" )
        : false;

    // Removable media is distinct from an absent driver: keep the Storage
    // page for an empty slot and show No media until a card is mounted.
    a.storage = POCKET_OS_SERVICE_STORAGE ? ( cap & PocketOSCapabilityStorage ) != 0 : false;
    a.video = POCKET_OS_SERVICE_VIDEO ? ( cap & PocketOSCapabilityVideo ) != 0 : false;
    a.audio = POCKET_OS_SERVICE_AUDIO
        ? ( cap & ( PocketOSCapabilityAudioOut | PocketOSCapabilityAudioIn ) ) != 0
        : false;
    a.input = POCKET_OS_SERVICE_INPUT ? ( cap & ( PocketOSCapabilityTouch | PocketOSCapabilityButtons ) ) != 0
                                      : false;
    a.orientation = POCKET_OS_SERVICE_ORIENTATION
        ? ( cap & PocketOSCapabilityOrientation ) != 0 && c.service_bool( "ORIENT", "ready" )
        : false;
    a.network = POCKET_OS_SERVICE_NETWORK ? ( cap & PocketOSCapabilityNetwork ) != 0 : false;
    a.rtc = POCKET_OS_SERVICE_DATETIME
        ? ( cap & PocketOSCapabilityRTC ) != 0 && c.service_bool( "DATETIME", "ready" )
        : false;
    a.hardware = POCKET_OS_APP_HARDWARE;
    a.performance = POCKET_OS_APP_PERF;
    a.registry = true;
    a.log = POCKET_OS_SERVICE_LOGGING;
    a.applications = POCKET_OS_APP_APPMGR;
    a.theme = POCKET_OS_SERVICE_THEME;
    return a;
}

Catalogue refresh( PocketOSAppContext& c, State& s ) {
    const Catalogue pages = catalogue( available( c ) );
    uint32_t mask = 0;

    for ( int i = 0; i < pages.count; ++i )
        mask |= uint32_t( 1 ) << static_cast<unsigned>( pages.at( i ) );

    if ( mask != s.page_mask ) {
        c.cancel_page_slide();
        s.page_mask = mask;

        if ( pages.index( s.page ) < 0 ) {
            s.page = Page::Core;
            s.list_start = 0;
        }
    }

    return pages;
}

const char* title( Page page ) {
    constexpr const char* names[] = { "Core", "Memory", "Power", "Storage", "Video", "Audio", "Input",
        "Orientation", "Gyroscope", "Accelerometer", "Network", "RTC", "Hardware", "Performance", "Registry",
        "Log", "Applications", "Theme" };
    const unsigned i = static_cast<unsigned>( page );

    return i < sizeof( names ) / sizeof( names[0] ) ? names[i] : "Core";
}

uint16_t bg( PocketOSAppContext& c ) {
    return c.theme_color( BG0 );
}

uint16_t surface( PocketOSAppContext& c ) {
    return c.theme_color( BG1 );
}

uint16_t ink( PocketOSAppContext& c ) {
    return c.theme_color( STD1 );
}

uint16_t muted( PocketOSAppContext& c ) {
    return c.theme_color( STD0 );
}

uint16_t accent( PocketOSAppContext& c ) {
    return c.theme_color( ACC1 );
}

void paint( PocketOSAppContext& c, Rect r, int radius, uint16_t color ) {
    if ( r.w <= 0 || r.h <= 0 ) return;
    c.ui_round_rect( r.x, r.y, r.w, r.h, clamp( radius, 0, smaller( r.w, r.h ) / 2 ), color );
}

void flat( PocketOSAppContext& c, Rect r, uint16_t color ) {
    if ( r.w > 0 && r.h > 0 ) c.fill_rect( r.x, r.y, r.w, r.h, 0, color );
}

// Height and width fit are local to the same layout on all target resolutions.
// A list row is left-aligned while the oversized instruments are centred.
void label( PocketOSAppContext& c, Rect box, const char* text, int height, uint16_t color, bool center = true,
    bool right = false ) {
    if ( box.w <= 0 || box.h <= 0 ) return;
    height = clamp( height, 1, box.h );

    char fitted[96];
    snprintf( fitted, sizeof( fitted ), "%s", text ? text : "" );

    // The dedicated clock outlines are not the PocketOS UI face. Normal
    // uses the canonical 32px atlas at every requested height.
    const auto size = PocketOSTextSize::Normal;
    size_t n = strlen( fitted );

    // Avoid tiny type on long values. Reduce moderately, then clip to width.
    const int min_height = larger( 1, height / 2 );

    // Width at a scaled height is monotonic for the Normal atlas. The
    // binary search chooses exactly the same largest fitting height as the
    // old decrement loop, without a long walk on high-resolution screens.
    int width = c.text_width_at_height( fitted, size, height );

    if ( width > box.w && height > min_height ) {
        int low = min_height, high = height;

        while ( low < high ) {
            const int mid = low + ( high - low + 1 ) / 2;
            if ( c.text_width_at_height( fitted, size, mid ) <= box.w )
                low = mid;
            else
                high = mid - 1;
        }

        height = low;
        width = c.text_width_at_height( fitted, size, height );
    }

    while ( n && width > box.w ) {
        fitted[--n] = 0;
        width = c.text_width_at_height( fitted, size, height );
    }

    if ( !n ) return;

    const int spare = box.w - width;
    const int x = box.x + ( center ? spare / 2 : right ? spare : 0 );

    c.text_at_height( x, box.y + ( box.h - height ) / 2, size, height, color, fitted );
}

void button( PocketOSAppContext& c, Rect box, const char* text, int height, bool active ) {
    paint( c, box, larger( 1, box.h / 6 ), surface( c ) );
    label( c, box.inset( 2 ), text, height, active ? ink( c ) : muted( c ) );
}

Rect row( Rect b, int i, int count ) {
    const int a = b.h * i / count, d = b.h * ( i + 1 ) / count;
    return { b.x, b.y + a, b.w, d - a };
}

Rect column( Rect b, int i, int count ) {
    const int a = b.w * i / count, d = b.w * ( i + 1 ) / count;
    return { b.x + a, b.y, d - a, b.h };
}

void metric( PocketOSAppContext& c, Rect box, const char* label_text, const char* value, int font ) {
    label( c, row( box, 0, 3 ), label_text, font, muted( c ) );
    const Rect val{ box.x, box.y + box.h / 3, box.w, box.h - box.h / 3 };
    label( c, val, value, smaller( val.h * 3 / 4, font * 3 ), ink( c ) );
}

void hbar( PocketOSAppContext& c, Rect box, int pct, uint16_t color ) {
    paint( c, box, box.h / 2, surface( c ) );
    if ( pct <= 0 ) return;

    const int fill = box.w * clamp( pct, 0, 100 ) / 100;
    paint( c, { box.x, box.y, fill, box.h }, smaller( box.h, fill ) / 2, color );
}

void meter( PocketOSAppContext& c, const Layout& l, MeterKind kind, int percent, const char* caption,
    uint16_t color ) {
    const MeterLayout m = meter_layout( l.body, kind );
    const Rect b = m.shell;

    if ( b.w < 4 || b.h < 4 ) return;

    const int r = larger( 1, b.w / 12 );

    // V1.0 chip: side contacts; the battery and SD card use the same well.
    if ( kind == MeterKind::Battery ) paint( c, m.terminal, r, ink( c ) );

    if ( kind == MeterKind::Chip ) {
        for ( int i = 0; i < 7; ++i ) {
            const int y = b.y + ( 2 * i + 1 ) * b.h / 14;
            const int h = larger( 1, b.h / 18 );
            flat( c, { b.x - r, y - h / 2, b.w + 2 * r, h }, muted( c ) );
        }
    }

    paint( c, b, r, ink( c ) );

    if ( kind == MeterKind::SD ) {
        const int corner = b.w / 4;

        // The SD card has a clipped outer corner, light/dark inner housing,
        // and five muted contacts above the separate free-space well.
        const Rect inside = b.inset( r );

        flat( c, inside, surface( c ) );

        for ( int y = 0; y < corner; ++y ) {
            const int cut = corner - y;
            flat( c, { b.x + b.w - cut, b.y + y, cut, 1 }, bg( c ) );
            if ( y >= r && cut + r < b.w ) flat( c, { b.x + b.w - cut - r, b.y + y, r, 1 }, ink( c ) );
        }

        const int span = larger( 1, b.w - corner - r * 2 );

        for ( int i = 0; i < 5; ++i ) {
            const int x = inside.x + i * span / 5;
            paint( c, { x, b.y + r, larger( 1, span / 9 ), larger( 1, b.h / 7 ) }, larger( 1, r / 4 ),
                muted( c ) );
        }
    }

    flat( c, m.well, surface( c ) );
    if ( percent >= 0 ) flat( c, meter_fill( m.well, percent ), color );

    char value[16];

    if ( percent >= 0 )
        snprintf( value, sizeof( value ), "%d%%", percent );
    else
        snprintf( value, sizeof( value ), "--" );

    // Neutral label background remains legible across both fill boundaries,
    // themes, custom accent colors, and low battery warning states.
    // Approved reference is a 66x29 plate within the 80px well, not
    // a square covering most of the instrument. Maintain its proportion
    // on narrow/portrait displays and centre on the shell (also for SD).
    const int number_h = smaller( m.well.h, l.scale( 29 ) );
    const int pad = larger( 1, m.well.w * 7 / 80 );
    const Rect number{ m.well.x + pad,
        clamp( b.y + ( b.h - number_h ) / 2, m.well.y, m.well.y + m.well.h - number_h ),
        larger( 0, m.well.w - 2 * pad ), number_h };

    paint( c, number, l.scale( 4 ), bg( c ) );
    label( c, number, value, l.font( 20 ), ink( c ) );
    label( c, m.label, caption, l.font( 10 ), muted( c ) );
}

void metric_card( PocketOSAppContext& c, const Layout& l, Rect box, const char* name, const char* value ) {
    paint( c, box, l.scale( 5 ), surface( c ) );

    const Rect inside = box.inset( l.scale( 7 ) );
    label( c, row( inside, 0, 3 ), name, l.font( 10 ), muted( c ), false );

    Rect digits{ inside.x, inside.y + inside.h / 3, inside.w, inside.h - inside.h / 3 };
    label( c, digits, value, l.font( 18 ), ink( c ), false );
}

void core( PocketOSAppContext& c, const Layout& l ) {
    char value[24];
    const float workload = c.service_float( "SYSINFO", "workload_pct" );

    snprintf( value, sizeof( value ), "%.1f%%", workload );
    label( c, l.ref( 18, 42, 324, 25 ), "KERNEL WORKLOAD", l.font( 12 ), muted( c ) );
    label( c, l.ref( 18, 67, 324, 54 ), value, l.font( 46 ), ink( c ) );
    hbar( c, l.ref( 22, 126, 316, 18 ), static_cast<int>( workload ), accent( c ) );

    const char* names[] = { "Drivers", "Services", "Apps", "Target FPS" };
    const int values[] = { c.service_int( "SYSINFO", "driver_count" ),
        c.service_int( "SYSINFO", "service_count" ), c.service_int( "SYSINFO", "app_count" ),
        c.service_int( "SYSINFO", "target_fps" ) };

    for ( int i = 0; i < 4; ++i ) {
        snprintf( value, sizeof( value ), "%d", values[i] );
        metric_card( c, l, column( l.ref( 18, 149, 324, 54 ), i, 4 ).inset( l.scale( 2 ) ), names[i], value );
    }
}

void core_details( PocketOSAppContext& c, const Layout& l ) {
    char values[7][80] = {};
    snprintf( values[0], sizeof( values[0] ), "PocketOS %s", c.service_string( "SYSINFO", "version", "--" ) );
    snprintf( values[1], sizeof( values[1] ), "Uptime %lu s | App %s",
        (unsigned long)( static_cast<uint32_t>( c.service_int( "SYSINFO", "uptime_ms" ) ) / 1000 ),
        c.service_string( "SYSINFO", "current_app", "--" ) );

    const int mhz = c.service_int( "SYSINFO", "cpu_mhz" );

    if ( mhz > 0 )
        snprintf( values[2], sizeof( values[2] ), "%d MHz | %d cores", mhz,
            c.service_int( "SYSINFO", "cpu_cores", 1 ) );
    else
        snprintf( values[2], sizeof( values[2] ), "CPU clock unknown" );

    const char* modes[] = { "One tick", "Sleepy core", "No brakes" };
    const int mode = clamp( c.service_int( "SYSINFO", "core_mode" ), 0, 2 );

    snprintf( values[3], sizeof( values[3] ), "%s | Animations %s", modes[mode],
        c.service_bool( "SYSINFO", "animations" ) ? "ON" : "OFF" );
    snprintf( values[4], sizeof( values[4] ), "Owner: %s", c.service_string( "IDENTITY", "owner", "--" ) );
    snprintf(
        values[5], sizeof( values[5] ), "Address: %s", c.service_string( "IDENTITY", "address", "--" ) );
    snprintf( values[6], sizeof( values[6] ), "Registry errors: %d",
        c.service_int( "SYSINFO", "registry_rejected" ) );

    for ( int i = 0; i < 7; ++i ) {
        Rect r = row( l.body, i, 7 ).inset( 1 );
        paint( c, r, l.scale( 4 ), surface( c ) );
        label( c, r.inset( l.scale( 4 ) ), values[i], l.font( 11 ), ink( c ), false );
    }
}

void memory( PocketOSAppContext& c, const Layout& l ) {
    const int used = c.service_int( "SYSINFO", "state_bytes", -1 );
    const int capacity = c.service_int( "SYSINFO", "state_capacity", -1 );
    const int framebuffer = c.service_int( "SYSINFO", "framebuffer_bytes", 0 );
    char text[64];

    if ( used < 0 || capacity <= 0 )
        snprintf( text, sizeof( text ), "PocketOS state unavailable" );
    else
        snprintf( text, sizeof( text ), "State %d/%d KiB | FB %d KiB", used / 1024, capacity / 1024,
            framebuffer / 1024 );

    meter( c, l, MeterKind::Chip, fraction_percent( used, capacity ), text, accent( c ) );

    const int heap_total = c.service_int( "SYSINFO", "heap_total_bytes", -1 ),
              heap_free = c.service_int( "SYSINFO", "heap_free_bytes", -1 );

    if ( heap_total > 0 && heap_free >= 0 && heap_free <= heap_total ) {
        snprintf(
            text, sizeof( text ), "Allocatable heap: %d/%d KiB free", heap_free / 1024, heap_total / 1024 );
        label( c, l.ref( 18, 204, 324, 9 ), text, l.font( 8 ), muted( c ) );
    }
}

void power( PocketOSAppContext& c, const Layout& l ) {
    int pct = c.service_int( "POWER", "percent", -1 );
    if ( pct < 0 || pct > 100 ) pct = -1;

    const int mv = c.service_int( "POWER", "mv", -1 );
    const char* source =
        c.service_bool( "POWER", "charging" ) ? "Charging" : c.service_string( "POWER", "source", "Unknown" );

    if ( strcmp( source, "UNKNOWN" ) == 0 ) source = "Unknown power source";

    char text[48];

    if ( mv < 0 )
        snprintf( text, sizeof( text ), "%s", source );
    else
        snprintf( text, sizeof( text ), "%d.%02d V | %s", mv / 1000, ( mv % 1000 ) / 10, source );

    meter( c, l, MeterKind::Battery, pct, text, pct >= 0 && pct < 20 ? WARNING_RED : POWER_GREEN );
}

void storage( PocketOSAppContext& c, const Layout& l ) {
    const bool ready = c.service_bool( "STORAGE", "ready" );
    const int free = c.service_int( "STORAGE", "free_mb", -1 ),
              total = c.service_int( "STORAGE", "total_mb", -1 );
    const int percent = ready ? fraction_percent( free, total ) : -1;
    char text[64];

    if ( !ready )
        snprintf( text, sizeof( text ), "No media" );
    else if ( percent < 0 && free >= 0 && total <= 0 )
        snprintf( text, sizeof( text ), "Free %d MiB | Total unknown", free );
    else if ( percent < 0 )
        snprintf( text, sizeof( text ), "Free space unavailable" );
    else
        snprintf( text, sizeof( text ), "Free %d / %d MiB", free, total );

    if ( ready && percent < 0 && total > 0 )
        snprintf( text, sizeof( text ), "%d MiB | Free space unknown", total );

    meter( c, l, MeterKind::SD, percent, text, accent( c ) );
}


// A retained scene key is a collision-free description of every visible
// value. No extra framebuffer, large app-local storage, or hardware dependency.
// Per-page retention already invalidates on overlapping SILK overlays,
// orientation changes, animation, and raw framebuffer access.
// A common immutable prefix separates each screen's chrome from its values.
// Keys are exact, never hashed, and fit in the two existing retained regions.
struct VideoChrome {
    uint32_t magic;
    uint16_t colors[5];
    uint8_t index, count;
};

VideoChrome video_chrome( PocketOSAppContext& c, int index, int count, uint32_t magic ) {
    return { magic, { bg( c ), surface( c ), ink( c ), muted( c ), accent( c ) },
        static_cast<uint8_t>( index ), static_cast<uint8_t>( count ) };
}

struct VideoRates {
    int32_t render, present, no_damage, same_pixels, failed;
};

VideoRates video_rates( PocketOSAppContext& c ) {
    return { video_tenths( c.service_float( "VIDEO", "render_fps", -1 ) ),
        video_tenths( c.service_float( "VIDEO", "present_fps", c.service_float( "VIDEO", "fps", -1 ) ) ),
        c.service_int( "VIDEO", "skipped_no_damage", -1 ),
        c.service_int( "VIDEO", "skipped_same_pixels", -1 ), c.service_int( "VIDEO", "present_failed", -1 ) };
}

struct VideoScene {
    VideoChrome chrome;
    VideoRates rates;
    int32_t frame;
    uint32_t scale;
    int32_t brightness, width, height, orientation;
    uint16_t heights[VideoHistory::length];
};

static_assert( sizeof( VideoScene ) <= 128, "retained Video overview key capacity" );

VideoScene video_scene( PocketOSAppContext& c, const Layout& l, const State& s, int index, int count ) {
    VideoScene v;
    memset( &v, 0, sizeof( v ) );
    v.chrome = video_chrome( c, index, count, 0x5359564f ); // SYVO
    v.rates = video_rates( c );
    v.frame = s.video_history.latest_known ? static_cast<int32_t>( s.video_history.latest() ) : -1;
    v.scale = s.video_history.scale();
    v.brightness = c.service_int( "VIDEO", "brightness" );
    v.width = c.service_int( "VIDEO", "width", c.width() );
    v.height = c.service_int( "VIDEO", "height", c.height() );
    v.orientation = c.service_int( "VIDEO", "orientation" );

    const Rect plot = l.ref( 18, 136, 324, 67 ).inset( l.scale( 6 ) );
    const int thickness = smaller( l.scale( 3 ), larger( 1, plot.h / 4 ) );

    for ( int i = 0; i < VideoHistory::length; ++i )
        v.heights[i] = static_cast<uint16_t>( s.video_history.offset( i, plot.h - thickness, v.scale ) );

    return v;
}

void video_rate( PocketOSAppContext& c, const Layout& l, int col, int32_t fps ) {
    const Rect r = column( l.ref( 18, 56, 324, 36 ), col, 2 );
    char value[24];

    rate_value( value, sizeof( value ), fps );
    flat( c, r, bg( c ) );
    label( c, r.inset( l.scale( 3 ) ), value, l.font( 28 ), ink( c ) );
}

bool skips_changed( const VideoRates& a, const VideoRates& b ) {
    return a.no_damage != b.no_damage || a.same_pixels != b.same_pixels || a.failed != b.failed;
}

void video_skips( PocketOSAppContext& c, const Layout& l, const VideoRates& r ) {
    const Rect box = l.ref( 18, 93, 324, 17 );
    char nd[16], same[16], failed[16], value[96];

    count_value( nd, sizeof( nd ), r.no_damage );
    count_value( same, sizeof( same ), r.same_pixels );
    count_value( failed, sizeof( failed ), r.failed );
    snprintf( value, sizeof( value ), "Skips/window %s no damage + %s same | Fail %s", nd, same, failed );
    flat( c, box, bg( c ) );
    label( c, box.inset( 1 ), value, l.font( 11 ), muted( c ) );
}

void video_interval( PocketOSAppContext& c, const Layout& l, const VideoScene& v ) {
    const Rect box = l.ref( 18, 111, 324, 12 );
    char value[80], interval[20];

    rate_value( interval, sizeof( interval ), v.frame );
    snprintf( value, sizeof( value ), "%s ms interval | %ld%% brightness", interval, (long)v.brightness );
    flat( c, box, bg( c ) );
    label( c, box, value, l.font( 10 ), muted( c ) );
}

void video_geometry( PocketOSAppContext& c, const Layout& l, const VideoScene& v ) {
    const Rect box = l.ref( 18, 123, 324, 13 );
    char value[96];

    snprintf( value, sizeof( value ), "%ldx%ld | %ld DEG | 0-%lu ms", (long)v.width, (long)v.height,
        (long)v.orientation, (unsigned long)( v.scale / 10 ) );
    flat( c, box, bg( c ) );
    label( c, box, value, l.font( 10 ), muted( c ) );
}

void video_graph( PocketOSAppContext& c, const Layout& l, const VideoScene& v ) {
    const Rect graph = l.ref( 18, 136, 324, 67 );

    // Repaint just the graph panel, including rounded AA edges. The rest of
    // the frame stays exactly as it was. Never stack AA on its old pixels.
    flat( c, graph, bg( c ) );
    paint( c, graph, l.scale( 6 ), surface( c ) );

    const Rect plot = graph.inset( l.scale( 6 ) );
    if ( plot.w < 4 || plot.h < 4 ) return;

    for ( int line = 1; line <= 3; ++line ) {
        const int y = plot.y + plot.h * line / 4;
        c.line( plot.x, y, plot.x + plot.w - 1, y, muted( c ) );
    }

    const int thickness = smaller( l.scale( 3 ), larger( 1, plot.h / 4 ) );
    const int span = plot.h - thickness;
    const auto point_y = [&]( int i ) { return larger( plot.y, plot.y + span - 1 - v.heights[i] ); };

    for ( int i = 1; i < VideoHistory::length; ++i ) {
        const int x0 = plot.x + ( i - 1 ) * ( plot.w - 1 ) / ( VideoHistory::length - 1 );
        const int x1 = plot.x + i * ( plot.w - 1 ) / ( VideoHistory::length - 1 );

        for ( int t = 0; t < thickness; ++t )
            c.ui_line( x0, point_y( i - 1 ) + t, x1, point_y( i ) + t, accent( c ) );
    }
}

void video( PocketOSAppContext& c, const Layout& l, const VideoScene& v ) {
    label( c, l.ref( 18, 42, 162, 14 ), "Render attempts FPS", l.font( 11 ), muted( c ) );
    label( c, l.ref( 180, 42, 162, 14 ), "Present FPS", l.font( 11 ), muted( c ) );
    video_rate( c, l, 0, v.rates.render );
    video_rate( c, l, 1, v.rates.present );
    video_skips( c, l, v.rates );
    video_interval( c, l, v );
    video_geometry( c, l, v );
    video_graph( c, l, v );
}

void update_video( PocketOSAppContext& c, const Layout& l, const VideoScene& old, const VideoScene& v ) {
    if ( old.rates.render != v.rates.render ) video_rate( c, l, 0, v.rates.render );
    if ( old.rates.present != v.rates.present ) video_rate( c, l, 1, v.rates.present );
    if ( skips_changed( old.rates, v.rates ) ) video_skips( c, l, v.rates );
    if ( old.frame != v.frame || old.brightness != v.brightness ) video_interval( c, l, v );

    if ( old.width != v.width || old.height != v.height || old.orientation != v.orientation ||
        old.scale != v.scale )
        video_geometry( c, l, v );

    for ( int i = 0; i < VideoHistory::length; ++i )
        if ( old.heights[i] != v.heights[i] ) {
            video_graph( c, l, v );
            break;
        }
}

struct BenchmarkScene {
    VideoChrome chrome;
    uint32_t phase;
    bool running, sparse, log_available, log_enabled;
    VideoRates rates;
    int32_t app, present, rotate;
    int32_t p99, maximum, over50;
};

static_assert( sizeof( BenchmarkScene ) <= 128, "retained benchmark key capacity" );

BenchmarkScene benchmark_scene( PocketOSAppContext& c, const State& s, int index, int count ) {
    BenchmarkScene b;
    memset( &b, 0, sizeof( b ) );
    b.chrome = video_chrome( c, index, count, 0x5359424e ); // SYBN
    b.phase = s.benchmark_phase;
    b.running = s.benchmark_running;
    b.sparse = s.benchmark_sparse;
    b.rates = video_rates( c );
    b.log_available = c.serial_logging_available();
    b.log_enabled = c.serial_logging_enabled();
    b.app = s.benchmark_app;
    b.present = s.benchmark_present;
    b.rotate = s.benchmark_rotate;
    b.p99 = c.service_int( "VIDEO", "profile_interval_p99_us", -1 );
    b.maximum = c.service_int( "VIDEO", "profile_interval_max_us", -1 );
    b.over50 = c.service_int( "VIDEO", "profile_interval_over50", -1 );
    return b;
}

void benchmark_control( PocketOSAppContext& c, const Layout& l, const BenchmarkScene& b, int which ) {
    const Rect box = which == 2 ? benchmark_log_control( l )
        : which                 ? benchmark_pattern_control( l )
                                : benchmark_toggle( l );
    const char* text = which == 2 ? ( !b.log_available      ? "Log unavailable"
                                            : b.log_enabled ? "Serial log ON"
                                                            : "Serial log OFF" )
        : which                   ? ( b.sparse ? "Sparse motion" : "Full motion" )
                                  : ( b.running ? "Pause" : "Resume" );

    flat( c, box, bg( c ) );
    button( c, box, text, l.font( 11 ), which != 2 || b.log_available );
}

void benchmark_rates( PocketOSAppContext& c, const Layout& l, const BenchmarkScene& b ) {
    const Rect box = l.ref( 18, 64, 324, 17 );
    char r[16], p[16], s[24], value[112];

    rate_value( r, sizeof( r ), b.rates.render );
    rate_value( p, sizeof( p ), b.rates.present );

    if ( b.rates.no_damage < 0 || b.rates.same_pixels < 0 )
        snprintf( s, sizeof( s ), "--" );
    else
        snprintf( s, sizeof( s ), "%ld", (long)( int64_t( b.rates.no_damage ) + b.rates.same_pixels ) );

    snprintf( value, sizeof( value ), "Render %s | Present %s FPS | Skips/window %s", r, p, s );
    flat( c, box, bg( c ) );
    label( c, box.inset( 1 ), value, l.font( 11 ), ink( c ) );
}

void benchmark_timings( PocketOSAppContext& c, const Layout& l, const BenchmarkScene& b ) {
    const Rect box = l.ref( 18, 81, 324, 15 );
    char value[112];
    char q[20], m[20], over[12];

    timing_value( q, sizeof( q ), b.p99 );
    timing_value( m, sizeof( m ), b.maximum );
    count_value( over, sizeof( over ), b.over50 );
    snprintf( value, sizeof( value ), "P99 bound %s | Max %s ms | >50: %s", q, m, over );
    flat( c, box, bg( c ) );
    label( c, box.inset( 1 ), value, l.font( 10 ), muted( c ) );
}

void benchmark_tile( PocketOSAppContext& c, Rect area, const BenchmarkScene& b, int cell ) {
    // Full motion: all cells change color every attempted frame. Sparse:
    // only the two cells occupied by the old/new marker need repainting.
    constexpr uint16_t palette[] = { 0x2cab, 0x78ed, 0x3e76, 0xdc27, 0x5b34, 0xbc4a, 0x04f5, 0x8cf1 };
    const int i = ( cell % 8 + cell / 8 + ( b.sparse ? 0 : int( b.phase % 8 ) ) ) % 8;
    const uint16_t color = b.sparse && benchmark_marker( b.phase ) == cell ? 0xffff : palette[i];

    flat( c, benchmark_cell( area, cell ), color );
}

void benchmark_pattern( PocketOSAppContext& c, const Layout& l, const BenchmarkScene& b ) {
    const Rect area = benchmark_area( l );
    for ( int i = 0; i < 64; ++i )
        benchmark_tile( c, area, b, i );
}

void video_benchmark( PocketOSAppContext& c, const Layout& l, const BenchmarkScene& b ) {
    benchmark_control( c, l, b, 0 );
    benchmark_control( c, l, b, 1 );
    benchmark_control( c, l, b, 2 );
    benchmark_rates( c, l, b );
    benchmark_timings( c, l, b );
    benchmark_pattern( c, l, b );
}

void update_benchmark(
    PocketOSAppContext& c, const Layout& l, const BenchmarkScene& old, const BenchmarkScene& b ) {
    if ( old.running != b.running ) benchmark_control( c, l, b, 0 );
    if ( old.sparse != b.sparse ) benchmark_control( c, l, b, 1 );

    if ( old.log_available != b.log_available || old.log_enabled != b.log_enabled )
        benchmark_control( c, l, b, 2 );

    if ( old.rates.render != b.rates.render || old.rates.present != b.rates.present ||
        skips_changed( old.rates, b.rates ) )
        benchmark_rates( c, l, b );

    if ( old.p99 != b.p99 || old.maximum != b.maximum || old.over50 != b.over50 )
        benchmark_timings( c, l, b );

    if ( old.sparse != b.sparse || ( !b.sparse && old.phase != b.phase ) )
        benchmark_pattern( c, l, b );
    else if ( b.sparse && benchmark_marker( old.phase ) != benchmark_marker( b.phase ) ) {
        const auto area = benchmark_area( l );
        benchmark_tile( c, area, b, benchmark_marker( old.phase ) );
        benchmark_tile( c, area, b, benchmark_marker( b.phase ) );
    }
}

struct TimingStage {
    const char* title;
    const char* key;
};

struct TimingTable {
    const char* title;
    const TimingStage* stages;
    int count;
};

constexpr TimingStage frame_stages[] = { { "Total (incl. idle)", "total" }, { "App draw/update", "app" },
    { "SILK", "silk" }, { "Present", "present" }, { "Pacing idle", "idle" }, { "Other", "other" } };
constexpr TimingStage loop_stages[] = { { "Platform", "platform" }, { "Console", "console" },
    { "Drivers", "driver" }, { "Services", "service" }, { "Pre-draw", "pre_draw" },
    { "Registry bridge", "bridge" } };
constexpr TimingStage renderer_stages[] = { { "RASTA", "rasta" }, { "KEHMRA", "kehmra" },
    { "FENIX", "fenix" }, { "Clear/copy", "clear_copy" }, { "App other", "app_other" } };
constexpr TimingStage present_stages[] = { { "Rotate", "rotate" }, { "Copy", "copy" }, { "Cache", "cache" },
    { "Submit", "submit" }, { "DMA wait", "dma_wait" }, { "Present other", "present_other" } };
constexpr TimingStage workload_stages[] = { { "P95 attempt (ms)", "" }, { "P99 attempt (ms)", "" },
    { "Changed pixels", "" }, { "Rotated pixels", "" }, { "Diff (ms)", "" }, { "Shadow (ms)", "" } };
constexpr TimingStage cadence_stages[] = { { "P95 bound (ms)", "" }, { "P99 bound (ms)", "" },
    { "Max present (ms)", "" }, { "Jitter (ms)", "" }, { "Intervals > 50 ms", "" },
    { "Intervals / seconds", "" } };
constexpr TimingStage rate_stages[] = { { "Attempt FPS", "" }, { "Present FPS", "" },
    { "Attempts / presents", "" }, { "Skipped no damage", "" }, { "Skipped same", "" },
    { "Present failures", "" } };

constexpr TimingTable timing_table( VideoView view ) {
    switch ( view ) {
    case VideoView::Frame:
        return { "Frame (ms)", frame_stages, 6 };
    case VideoView::Loop:
        return { "Loop (ms)", loop_stages, 6 };
    case VideoView::Renderer:
        return { "App (ms)", renderer_stages, 5 };
    case VideoView::Present:
        return { "Present (ms)", present_stages, 6 };
    case VideoView::Workload:
        return { "Workload", workload_stages, 6 };
    case VideoView::Cadence:
        return { "Present cadence (incl. idle)", cadence_stages, 6 };
    case VideoView::Rates:
        return { "Rates", rate_stages, 6 };
    default:
        return { "", nullptr, 0 };
    }
}


// Read the single VIDEO-service snapshot; unsupported stages remain -1, not
// zero. Values are signed microseconds, formatted losslessly as milliseconds.
struct ProfileScene {
    uint32_t magic;
    uint16_t colors[5];
    uint8_t view, index, count, mode;
    int8_t path;
    int32_t samples, orientation;
    char app[24];
    int32_t values[6][3];
};

static_assert( sizeof( ProfileScene ) <= 128, "retained profiler scene key capacity" );

ProfileScene profile_scene( PocketOSAppContext& c, VideoView view, int index, int count ) {
    ProfileScene scene;
    memset( &scene, 0, sizeof( scene ) );
    scene.magic = 0x53595650; // "SYVP"
    scene.view = static_cast<uint8_t>( view );
    scene.index = static_cast<uint8_t>( index );
    scene.count = static_cast<uint8_t>( count );
    scene.mode = static_cast<uint8_t>( clamp( c.service_int( "VIDEO", "profile_mode" ), 0, 2 ) );
    scene.samples = c.service_int( "VIDEO", "profile_samples", 0 );

    // A user mode write precedes the next VIDEO service update. Never label
    // an old mode's snapshot with the new mode during that short interval.
    const int snapshot_mode = c.service_int( "VIDEO", "profile_snapshot_mode", -1 );
    if ( snapshot_mode >= 0 && snapshot_mode != scene.mode ) scene.samples = -1;
    scene.orientation = c.service_int( "VIDEO", "profile_orientation", -1 );
    scene.path = static_cast<int8_t>( clamp( c.service_int( "VIDEO", "profile_rotate_path", -1 ), -1, 2 ) );
    snprintf( scene.app, sizeof( scene.app ), "%s", c.service_string( "VIDEO", "profile_app", "--" ) );
    scene.colors[0] = bg( c );
    scene.colors[1] = surface( c );
    scene.colors[2] = ink( c );
    scene.colors[3] = muted( c );
    scene.colors[4] = accent( c );

    const auto table = timing_table( view );

    if ( view == VideoView::Workload ) {
        // Pacing history spans the last 128 attempts even across present routes.
        if ( scene.samples >= 0 ) scene.samples = c.service_int( "VIDEO", "profile_history_samples", 0 );

        const char* keys[] = { "profile_p95_us", "profile_p99_us", "profile_changed_permille",
            "profile_rotated_permille", "profile_diff_us", "profile_shadow_us" };

        for ( int i = 0; i < 6; ++i )
            scene.values[i][0] = scene.samples > 0 ? c.service_int( "VIDEO", keys[i], -1 ) : -1;

        return scene;
    }

    if ( view == VideoView::Cadence ) {
        if ( scene.samples >= 0 ) scene.samples = c.service_int( "VIDEO", "profile_interval_count", 0 );

        const char* keys[] = { "profile_interval_p95_us", "profile_interval_p99_us",
            "profile_interval_max_us", "profile_interval_jitter_us", "profile_interval_over50",
            "profile_interval_count" };

        for ( int i = 0; i < 6; ++i )
            scene.values[i][0] = scene.samples > 0 ? c.service_int( "VIDEO", keys[i], -1 ) : -1;

        scene.values[5][1] =
            scene.samples > 0 ? c.service_int( "VIDEO", "profile_interval_elapsed_ms", -1 ) / 1000 : -1;
        return scene;
    }

    if ( view == VideoView::Rates ) {
        if ( scene.samples >= 0 ) scene.samples = c.service_int( "VIDEO", "profile_history_samples", 0 );

        const char* keys[] = { "profile_render_fps", "profile_present_fps", "profile_render_attempts",
            "profile_skipped_no_damage", "profile_skipped_same_pixels", "profile_present_failed" };

        for ( int i = 0; i < 6; ++i )
            scene.values[i][0] = scene.samples <= 0 ? -1
                : i < 2                             ? video_tenths( c.service_float( "VIDEO", keys[i], -1 ) )
                                                    : c.service_int( "VIDEO", keys[i], -1 );

        scene.values[2][1] = scene.samples <= 0 ? -1 : c.service_int( "VIDEO", "profile_present_frames", -1 );
        return scene;
    }

    constexpr const char* suffixes[] = { "_us", "_avg_us", "_peak_us" };

    for ( int i = 0; i < table.count; ++i )
        for ( int j = 0; j < 3; ++j ) {
            char key[40];
            snprintf( key, sizeof( key ), "profile_%s%s", table.stages[i].key, suffixes[j] );
            scene.values[i][j] = scene.samples > 0 ? c.service_int( "VIDEO", key, -1 ) : -1;
        }

    return scene;
}

Rect profile_column( Rect r, int index ) {
    // Left 40% for stage, remaining 60% split into three equal values.
    const int offsets[] = { 0, 2, 3, 4, 5 };
    const int x0 = r.w * offsets[index] / 5, x1 = r.w * offsets[index + 1] / 5;

    return { r.x + x0, r.y, x1 - x0, r.h };
}

void profile_caption( PocketOSAppContext& c, const Layout& l, const ProfileScene& scene ) {
    const char* modes[] = { "Live", "Last app", "Launcher" };
    char caption[80];

    if ( scene.samples < 0 )
        snprintf( caption, sizeof( caption ), "%s | Waiting", modes[scene.mode] );
    else if ( scene.samples == 0 )
        snprintf( caption, sizeof( caption ), "%s | No samples", modes[scene.mode] );
    else if ( scene.orientation < 0 )
        snprintf( caption, sizeof( caption ), "%s | %s | %ld samples", modes[scene.mode], scene.app,
            (long)scene.samples );
    else
        snprintf( caption, sizeof( caption ), "%s | %s | %ld DEG | %ld samples", modes[scene.mode], scene.app,
            (long)scene.orientation, (long)scene.samples );

    flat( c, profile_source( l ), bg( c ) ); // erase all previous label pixels
    button( c, profile_source( l ), caption, l.font( 11 ), true );
}

void profile_row( PocketOSAppContext& c, const Layout& l, const ProfileScene& scene, int i ) {
    const auto table = timing_table( static_cast<VideoView>( scene.view ) );
    const Rect r = row( l.ref( 18, 82, 324, 121 ), i, table.count ).inset( 1 );

    flat( c, r, surface( c ) );

    const char* name = table.stages[i].title;

    if ( scene.samples > 0 && scene.view == static_cast<uint8_t>( VideoView::Present ) && i == 0 ) {
        if ( scene.path == 1 )
            name = "Rotate CPU";
        else if ( scene.path == 2 )
            name = "Rotate PPA";
        else if ( scene.path == 0 )
            name = "Rotate (none)";
    }

    label( c, profile_column( r, 0 ).inset( 1 ), name, l.font( 11 ), ink( c ), false );

    if ( scene.view == static_cast<uint8_t>( VideoView::Workload ) ||
        scene.view == static_cast<uint8_t>( VideoView::Rates ) ||
        scene.view == static_cast<uint8_t>( VideoView::Cadence ) ) {
        char value[32];

        if ( scene.view == static_cast<uint8_t>( VideoView::Workload ) )
            workload_value( value, sizeof( value ), i, scene.values[i][0] );
        else if ( scene.view == static_cast<uint8_t>( VideoView::Cadence ) ) {
            if ( i < 4 )
                timing_value( value, sizeof( value ), scene.values[i][0] );
            else if ( i == 5 )
                snprintf(
                    value, sizeof( value ), "%ld / %ld", (long)scene.values[i][0], (long)scene.values[i][1] );
            else
                count_value( value, sizeof( value ), scene.values[i][0] );
        } else if ( i < 2 )
            rate_value( value, sizeof( value ), scene.values[i][0] );
        else if ( i == 2 ) {
            char attempts[12], presents[12];
            count_value( attempts, sizeof( attempts ), scene.values[i][0] );
            count_value( presents, sizeof( presents ), scene.values[i][1] );
            snprintf( value, sizeof( value ), "%s / %s", attempts, presents );
        } else
            count_value( value, sizeof( value ), scene.values[i][0] );

        const int x = profile_column( r, 1 ).x;
        label( c, Rect{ x, r.y, r.x + r.w - x, r.h }.inset( 1 ), value, l.font( 11 ),
            scene.values[i][0] < 0 ? muted( c ) : ink( c ) );
    } else
        for ( int j = 0; j < 3; ++j ) {
            char value[20];
            timing_value( value, sizeof( value ), scene.values[i][j] );
            label( c, profile_column( r, j + 1 ).inset( 1 ), value, l.font( 11 ),
                scene.values[i][j] < 0 ? muted( c ) : ink( c ) );
        }
}

void video_profile( PocketOSAppContext& c, const Layout& l, const ProfileScene& scene ) {
    const auto table = timing_table( static_cast<VideoView>( scene.view ) );
    profile_caption( c, l, scene );

    const Rect head = l.ref( 18, 64, 324, 16 );

    if ( scene.view == static_cast<uint8_t>( VideoView::Workload ) ||
        scene.view == static_cast<uint8_t>( VideoView::Rates ) ||
        scene.view == static_cast<uint8_t>( VideoView::Cadence ) ) {
        label( c, profile_column( head, 0 ).inset( 1 ), table.title, l.font( 11 ), muted( c ), false );

        const int x = profile_column( head, 1 ).x;
        label(
            c, Rect{ x, head.y, head.x + head.w - x, head.h }.inset( 1 ), "Value", l.font( 11 ), muted( c ) );
    } else {
        const char* headings[] = { table.title, "Last", "Avg", "Peak" };
        for ( int i = 0; i < 4; ++i )
            label( c, profile_column( head, i ).inset( 1 ), headings[i], l.font( 11 ), muted( c ), i != 0 );
    }

    for ( int i = 0; i < table.count; ++i )
        profile_row( c, l, scene, i );
}

void update_profile_rows(
    PocketOSAppContext& c, const Layout& l, const ProfileScene& old, const ProfileScene& scene ) {
    if ( old.samples != scene.samples || old.orientation != scene.orientation ||
        strcmp( old.app, scene.app ) )
        profile_caption( c, l, scene );

    const auto table = timing_table( static_cast<VideoView>( scene.view ) );

    for ( int i = 0; i < table.count; ++i )
        if ( ( old.values[i][0] != scene.values[i][0] || old.values[i][1] != scene.values[i][1] ||
                 old.values[i][2] != scene.values[i][2] ) ||
            ( i == 0 && scene.view == static_cast<uint8_t>( VideoView::Present ) &&
                ( ( old.samples > 0 ) != ( scene.samples > 0 ) ) ) )
            profile_row( c, l, scene, i );
}

const char* video_action( VideoView view ) {
    switch ( view ) {
    case VideoView::Overview:
        return "Profiler >";
    case VideoView::Frame:
        return "Loop >";
    case VideoView::Loop:
        return "Renderer >";
    case VideoView::Renderer:
        return "Present >";
    case VideoView::Present:
        return "Workload >";
    case VideoView::Workload:
        return "Cadence >";
    case VideoView::Cadence:
        return "Rates >";
    case VideoView::Rates:
        return "Benchmark >";
    case VideoView::Benchmark:
        return "Overview";
    default:
        return "Profiler >";
    }
}

Rect audio_volume_bar( const Layout& l ) {
    return l.ref( 36, 86, 288, 18 );
}

void audio( PocketOSAppContext& c, const Layout& l ) {
    const int volume = c.service_int( "AUDIO", "volume", 0 );
    const int mic = clamp( static_cast<int>( c.service_float( "AUDIO", "mic_level" ) * 100.0f ), 0, 100 );
    char value[32];

    snprintf( value, sizeof( value ), "Volume %d%%%s", volume,
        c.service_bool( "AUDIO", "muted" ) ? " (muted)" : "" );
    label( c, l.ref( 36, 42, 288, 40 ), value, l.font( 22 ), ink( c ) );
    hbar( c, audio_volume_bar( l ), volume, accent( c ) );

    const bool input = ( pocket_os_target_capabilities() & PocketOSCapabilityAudioIn ) != 0;

    if ( input )
        snprintf( value, sizeof( value ), "Mic %d%%", mic );
    else
        snprintf( value, sizeof( value ), "Output only" );

    label( c, l.ref( 36, 112, 288, 40 ), value, l.font( 19 ), ink( c ) );
    if ( input ) hbar( c, l.ref( 36, 158, 288, 18 ), mic, accent( c ) );
}

void input( PocketOSAppContext& c, const Layout& l ) {
    const bool touch = c.service_bool( "INPUT", "touch_ready" ),
               touching = c.service_bool( "INPUT", "touching" );
    Rect b = l.body;

    if ( touch ) {
        const Rect touchbox = l.ref( 70, 42, 220, 104 );
        paint( c, touchbox, smaller( 20, touchbox.h / 6 ), surface( c ) );

        const int radius = larger( 1, smaller( touchbox.w, touchbox.h ) / ( touching ? 15 : 30 ) );
        const int x = touchbox.x + radius +
            clamp( c.service_int( "INPUT", "x" ), 0, c.width() ) * larger( 0, touchbox.w - 1 - 2 * radius ) /
                larger( 1, c.width() );
        const int y = touchbox.y + radius +
            clamp( c.service_int( "INPUT", "y" ), 0, c.height() ) * larger( 0, touchbox.h - 1 - 2 * radius ) /
                larger( 1, c.height() );

        c.ui_fill_circle( x, y, radius, accent( c ) );
        b = l.ref( 18, 151, 324, 52 );
    }

    char value[32];
    snprintf( value, sizeof( value ), "%d", c.service_int( "INPUT", "total_presses" ) );
    metric( c, column( b, 0, 2 ), "Presses", value, l.tokens.small_font );
    snprintf( value, sizeof( value ), "%d", c.service_int( "INPUT", "button_count" ) );
    metric( c, column( b, 1, 2 ), "Buttons", value, l.tokens.small_font );
}

void orientation( PocketOSAppContext& c, const Layout& l ) {
    Rect b = l.body;
    const bool landscape = c.service_bool( "ORIENT", "landscape" );
    const int side = smaller( b.w * 3 / 4, b.h * 3 / 4 );
    const int w = landscape ? side : side * 3 / 5, h = landscape ? side * 3 / 5 : side;
    const Rect device{ b.x + ( b.w - w ) / 2, b.y + ( b.h * 3 / 4 - h ) / 2, w, h };
    const int border = larger( 1, side / 16 );

    paint( c, device, border * 2, ink( c ) );
    paint( c, device.inset( border ), border, accent( c ) );

    const int rotation = c.service_int( "ORIENT", "rotation" );
    const int radius = larger( 1, border / 3 );
    int mark_x = device.x + device.w / 2, mark_y = device.y + device.h / 2;

    if ( rotation == 90 )
        mark_x = device.x + device.w - border / 2;
    else if ( rotation == 180 )
        mark_y = device.y + device.h - border / 2;
    else if ( rotation == 270 )
        mark_x = device.x + border / 2;
    else
        mark_y = device.y + border / 2;

    c.ui_fill_circle( mark_x, mark_y, radius, bg( c ) );

    char value[48];
    snprintf( value, sizeof( value ), "%s | %d DEG | %s", c.service_string( "ORIENT", "mode", "--" ),
        rotation, c.service_bool( "ORIENT", "locked" ) ? "Locked" : "Auto" );
    label( c, row( b, 3, 4 ), value, l.tokens.normal_font, ink( c ) );
}

void axes( PocketOSAppContext& c, const Layout& l, bool gyro ) {
    const char* const rotations[] = { "gx", "gy", "gz" };
    const char* const acceleration[] = { "ax", "ay", "az" };
    const char* const axes[] = { "X", "Y", "Z" };
    const auto* const* keys = gyro ? rotations : acceleration;
    const float range = gyro ? 256.0f : 2.0f;

    for ( int i = 0; i < 3; ++i ) {
        Rect col = column( l.body, i, 3 );
        const float value = c.service_float( "ORIENT", keys[i] );

        label( c, row( col, 0, 6 ), axes[i], l.tokens.normal_font, ink( c ) );

        Rect bar{ col.x + col.w / 3, col.y + col.h / 6, larger( 1, col.w / 3 ), col.h * 2 / 3 };
        paint( c, bar, bar.w / 2, surface( c ) );

        int delta = static_cast<int>( ( value / range ) * bar.h / 2 );
        delta = clamp( delta, -bar.h / 2, bar.h / 2 );

        const int middle = bar.y + bar.h / 2;
        flat( c, { bar.x, delta >= 0 ? middle - delta : middle, bar.w, delta >= 0 ? delta : -delta },
            accent( c ) );
        c.line( bar.x, middle, bar.x + bar.w - 1, middle, muted( c ) );

        char text[28];
        snprintf( text, sizeof( text ), "%+.1f %s", value, gyro ? "deg/s" : "g" );
        label( c, row( col, 5, 6 ), text, l.tokens.small_font, ink( c ) );
    }
}

void network( PocketOSAppContext& c, const Layout& l ) {
#if POCKET_OS_WEB_NETWORK
    label( c, row( l.body, 0, 3 ),
        c.service_int( "NETWORK", "browser_online" ) == 1 ? "Browser online" : "Browser offline",
        l.tokens.large_font, ink( c ) );
    label( c, row( l.body, 1, 3 ), "Internet reachability not verified", l.tokens.normal_font, muted( c ) );
    label( c, row( l.body, 2, 3 ), "WiFi scan unavailable in browser", l.tokens.small_font, muted( c ) );
    return;
#endif
    const int count = c.service_int( "NETWORK", "count" );
    const int rssi = c.service_int( "NETWORK", "rssi" );
    const bool scanning = c.service_bool( "NETWORK", "scanning" );
    Rect b = row( l.body, 0, 2 );

    b.x += b.w / 4;
    b.w /= 2;

    for ( int i = 0; i < 4; ++i ) {
        Rect bar = column( b, i, 4 ).inset( larger( 1, b.w / 40 ) );
        const int h = bar.h * ( i + 1 ) / 4;

        bar.y += bar.h - h;
        bar.h = h;

        const bool strong = count > 0 && rssi >= -90 + i * 12;
        paint( c, bar, smaller( bar.w, bar.h ) / 5, strong ? accent( c ) : surface( c ) );
    }

    char value[50];

    if ( scanning )
        snprintf( value, sizeof( value ), "Scanning..." );
    else if ( count > 0 )
        snprintf( value, sizeof( value ), "%d networks | %d dBm", count, rssi );
    else
        snprintf( value, sizeof( value ), "No networks scanned" );

    label( c, row( l.body, 2, 4 ), value, l.tokens.normal_font, ink( c ) );
    label( c, row( l.body, 3, 4 ), count ? c.service_string( "NETWORK", "ssid", "-" ) : "WiFi",
        l.tokens.small_font, muted( c ) );
}

void rtc( PocketOSAppContext& c, const Layout& l ) {
    label( c, l.ref( 18, 49, 324, 91 ), c.service_string( "DATETIME", "hhmmss", "--:--:--" ), l.font( 55 ),
        ink( c ) );

    char date[32];
    const int year = c.service_int( "DATETIME", "year" );

    if ( year > 0 )
        snprintf( date, sizeof( date ), "%04d-%02d-%02d", year, c.service_int( "DATETIME", "month" ),
            c.service_int( "DATETIME", "day" ) );
    else
        snprintf( date, sizeof( date ), "Date unavailable" );

    label( c, l.ref( 18, 155, 324, 35 ), date, l.font( 12 ), muted( c ) );
}

unsigned bit_count( uint32_t x ) {
    unsigned n = 0;

    for ( ; x; x &= x - 1 )
        ++n;

    return n;
}

void hardware( PocketOSAppContext& c, const Layout& l ) {
    if ( !c.service_bool( "HARDWARE", "ready" ) ) {
        label( c, l.body, "Peripheral status unavailable", l.tokens.normal_font, muted( c ) );
        return;
    }

    char text[32];
    snprintf( text, sizeof( text ), "%u / %u", bit_count( c.service_int( "HARDWARE", "ready_mask" ) ),
        bit_count( c.service_int( "HARDWARE", "available_mask" ) ) );
    metric( c, row( l.body, 0, 2 ), "READY PERIPHERALS", text, l.tokens.normal_font );
    snprintf( text, sizeof( text ), "%u active", bit_count( c.service_int( "HARDWARE", "busy_mask" ) ) );
    label( c, row( l.body, 2, 4 ), text, l.tokens.normal_font, ink( c ) );
    label( c, row( l.body, 3, 4 ), "Advanced for hardware controls", l.tokens.small_font, muted( c ) );
}

void performance( PocketOSAppContext& c, const Layout& l ) {
    char value[32];
    const char* keys[] = { "loop_us", "draw_us", "blit_us" };
    const char* names[] = { "Loop", "Draw", "Scanout" };

    for ( int i = 0; i < 3; ++i ) {
        snprintf( value, sizeof( value ), "%d us", c.service_int( "SYSINFO", keys[i] ) );
        metric_card( c, l, column( l.ref( 18, 90, 324, 65 ), i, 3 ).inset( l.scale( 2 ) ), names[i], value );
    }
}

int item_count( PocketOSAppContext& c, Page page, bool settings = false ) {
    switch ( page ) {
    case Page::Registry:
        return pocketos_registry_ui::count( c, settings );
    case Page::Log:
        return c.service_int( "LOG", "count" );
    case Page::Applications:
        return c.service_int( "APPMGR", "count" );
    default:
        return 0;
    }
}

int row_count( const Layout& l ) {
    return clamp( l.body.h / larger( 1, l.tokens.normal_font * 2 + 4 ), 1, 7 );
}

void list( PocketOSAppContext& c, const Layout& l, Page page, int start, bool active, bool settings ) {
    const int count = item_count( c, page, settings );

    if ( count <= 0 ) {
        label( c, l.body, "No entries", l.tokens.normal_font, muted( c ) );
        return;
    }

    start = clamp( start, 0, count - 1 );
    if ( active && page == Page::Log ) c.service_set_int( "LOG", "view_offset", start );

    const int rows = row_count( l );

    for ( int i = 0; i < rows && i + start < count; ++i ) {
        char key[24], main[48], detail[48];

        if ( page == Page::Registry ) {
            PocketOSRegistryRow r{};
            if ( !pocketos_registry_ui::read( c, settings, start + i, r ) ) continue;

            char value[40];
            pocketos_registry_ui::format( r.value, value, sizeof( value ) );
            snprintf( main, sizeof( main ), "%.8s %.37s", pocketos_registry_ui::group( r.layer ), r.path );
            snprintf( detail, sizeof( detail ), "%s %s %.30s",
                pocketos_registry_ui::spec_index( r ) >= 0 ? "RW" : "RO",
                pocketos_registry::type_name( r.value.type ), value );
        } else if ( page == Page::Log ) {
            snprintf( key, sizeof( key ), "view%d", i );
            snprintf( main, sizeof( main ), "%s", c.service_string( "LOG", key, "" ) );
            snprintf( key, sizeof( key ), "view%d_meta", i );
            snprintf( detail, sizeof( detail ), "%s", c.service_string( "LOG", key, "" ) );
        } else {
            snprintf( key, sizeof( key ), "item%d_name", start + i );
            snprintf( main, sizeof( main ), "%s", c.service_string( "APPMGR", key, "" ) );
            snprintf( key, sizeof( key ), "item%d_id", start + i );

            const char* id = c.service_string( "APPMGR", key, "" );

            if ( strcmp( main, id ) != 0 ) {
                size_t n = strlen( main );
                snprintf( main + n, sizeof( main ) - n, " (%s)", id );
            }

            snprintf( key, sizeof( key ), "item%d_desc", start + i );
            snprintf( detail, sizeof( detail ), "%s", c.service_string( "APPMGR", key, "" ) );
        }

        Rect r = row( l.body, i, rows ).inset( 1 );
        paint( c, r, smaller( r.h / 5, 8 ), surface( c ) );

        Rect inside = r.inset( larger( 1, l.tokens.gap / 2 ) );

        if ( inside.w >= l.font( 11 ) * 15 ) {
            const int split = inside.w * 2 / 3;
            label( c, { inside.x, inside.y, split, inside.h }, main, l.font( 11 ), ink( c ), false );
            label( c, { inside.x + split, inside.y, inside.w - split, inside.h }, detail, l.font( 10 ),
                muted( c ), false, true );
        } else {
            label( c, row( inside, 0, 2 ), main, l.tokens.normal_font, ink( c ), false );
            label( c, row( inside, 1, 2 ), detail, l.tokens.small_font, muted( c ), false );
        }
    }
}

void theme( PocketOSAppContext& c, const Layout& l ) {
    label( c, row( l.body, 0, 4 ), c.service_bool( "THEME", "dark" ) ? "Dark" : "Light", l.tokens.large_font,
        ink( c ) );

    Rect palette{ l.body.x, l.body.y + l.body.h / 4, l.body.w, l.body.h * 3 / 4 };

    for ( int i = 0; i < 6; ++i ) {
        char key[8];
        snprintf( key, sizeof( key ), "c%d", i );

        const Rect box = column( row( palette, i / 3, 2 ), i % 3, 3 ).inset( larger( 1, l.tokens.gap / 2 ) );
        paint( c, box, smaller( box.w, box.h ) / 5, muted( c ) );
        paint( c, box.inset( 2 ), smaller( box.w, box.h ) / 6,
            static_cast<uint16_t>( c.service_int( "THEME", key ) ) );
    }
}

const char* action( Page page ) {
    switch ( page ) {
    case Page::Core:
        return "Details";
    case Page::Audio:
        return ( pocket_os_target_capabilities() & PocketOSCapabilityAudioOut ) ? "Test tone" : nullptr;
    case Page::Orientation:
        return "Lock / Auto";
    case Page::Accelerometer:
        return POCKET_OS_APP_LEVEL ? "Level" : nullptr;
    case Page::Network:
        return pocketos_registry::wifi_scan_supported ? "Scan WiFi" : nullptr;
    case Page::Hardware:
        return POCKET_OS_APP_HARDWARE ? "Advanced" : nullptr;
    case Page::Performance:
        return POCKET_OS_APP_PERF ? "Benchmark" : nullptr;
    case Page::Registry:
        return "Settings";
    case Page::Log:
    case Page::Applications:
        return "More";
    case Page::Theme:
        return POCKET_OS_APP_THEME ? "Edit theme" : "Toggle theme";
    default:
        return nullptr;
    }
}

void draw( PocketOSAppContext& c, const Layout& l, const Catalogue& pages, int index, const State& s,
    bool active, const VideoScene* overview = nullptr, const ProfileScene* profile = nullptr,
    const BenchmarkScene* benchmark = nullptr ) {
    const Page p = pages.at( index );

    if ( p == Page::Registry && active && s.editor.spec >= 0 ) {
        pocketos_registry_ui::draw_editor( c, l, s.editor );
        return;
    }

    char heading[64];
    snprintf( heading, sizeof( heading ), "%s  %d/%d",
        p == Page::Video && s.video_view == VideoView::Benchmark ? "Video benchmark" : title( p ), index + 1,
        pages.count );
    label( c, l.header, heading, l.tokens.large_font, ink( c ) );

    switch ( p ) {
    case Page::Core:
        if ( s.core_detail )
            core_details( c, l );
        else
            core( c, l );
        break;
    case Page::Memory:
        memory( c, l );
        break;
    case Page::Power:
        power( c, l );
        break;
    case Page::Storage:
        storage( c, l );
        break;
    case Page::Video:
        if ( s.video_view == VideoView::Overview ) {
            if ( overview )
                video( c, l, *overview );
            else
                video( c, l, video_scene( c, l, s, index, pages.count ) );
        } else if ( s.video_view == VideoView::Benchmark ) {
            if ( benchmark )
                video_benchmark( c, l, *benchmark );
            else
                video_benchmark( c, l, benchmark_scene( c, s, index, pages.count ) );
        } else {
            if ( profile )
                video_profile( c, l, *profile );
            else
                video_profile( c, l, profile_scene( c, s.video_view, index, pages.count ) );
        }
        break;
    case Page::Audio:
        audio( c, l );
        break;
    case Page::Input:
        input( c, l );
        break;
    case Page::Orientation:
        orientation( c, l );
        break;
    case Page::Gyroscope:
        axes( c, l, true );
        break;
    case Page::Accelerometer:
        axes( c, l, false );
        break;
    case Page::Network:
        network( c, l );
        break;
    case Page::RTC:
        rtc( c, l );
        break;
    case Page::Hardware:
        hardware( c, l );
        break;
    case Page::Performance:
        performance( c, l );
        break;
    case Page::Registry:
    case Page::Log:
    case Page::Applications:
        list( c, l, p, s.list_start, active, s.registry_settings );
        break;
    case Page::Theme:
        theme( c, l );
        break;
    case Page::Count:
        break;
    }

    button( c, l.previous, "<", l.font( 19 ), true );
    button( c, l.next, ">", l.font( 19 ), true );

    if ( p == Page::Video )
        button( c, l.details, video_action( s.video_view ), l.font( 11 ), true );
    else if ( const char* action_label = p == Page::Registry && s.registry_settings ? "All keys"
            : p == Page::Core && s.core_detail                                      ? "Overview"
                                                                                    : action( p ) ) {
        if ( p == Page::Accelerometer )
            button( c, l.details, action_label, l.font( 11 ), true );
        else
            label( c, l.details, action_label, l.font( 11 ), ink( c ) );
    } else {
        char count[16];
        snprintf( count, sizeof( count ), "%d / %d", index + 1, pages.count );
        label( c, l.details, count, l.font( 11 ), ink( c ) );
    }
}

void init( PocketOSAppContext& c ) {
    ScopedAppState<State> s( c );
    if ( s ) s.value = State{};
    c.cancel_page_slide();
}

void update( PocketOSAppContext& c ) {
    ScopedAppState<State> s( c );
    if ( !s ) return;

    const Catalogue pages = refresh( c, s.value );
    const int index = pages.index( s.value.page );

    if ( index < 0 ) return;

    if ( s.value.page == Page::Video )
        s.value.video_history.sample( c.millis(),
            c.service_float( "VIDEO", "present_fps", c.service_float( "VIDEO", "fps" ) ),
            c.service_float( "VIDEO", "render_frame_ms", c.service_float( "VIDEO", "frame_ms", -1 ) ) );

    const auto slide = c.page_slide( index, pages.count );

    if ( s.value.page == Page::Video && !slide.active() ) {
        const Layout layout( c.width(), c.height() );

        // Retention is an exact visual equality check; the logical snapshot
        // updates normally on every sample, even when no new pixels are needed.
        if ( s.value.video_view == VideoView::Overview ) {
            const auto v = video_scene( c, layout, s.value, index, pages.count );
            VideoScene old{};

            if ( c.reuse_opaque_region_prefix( 0, 0, c.width(), c.height(), bg( c ), &v, sizeof( v ),
                     offsetof( VideoScene, rates ), &old ) )
                update_video( c, layout, old, v );
            else {
                c.clear( bg( c ) );
                draw( c, layout, pages, index, s.value, true, &v );
            }

            c.remember_opaque_region( 0, 0, c.width(), c.height(), &v, sizeof( v ) );
        } else if ( s.value.video_view == VideoView::Benchmark ) {
            if ( s.value.benchmark_running ) ++s.value.benchmark_phase;

            // Rate labels update at the service's cadence. Likewise sample
            // stage timings only at 1 Hz to avoid timing label churn being
            // the dominant workload in sparse-motion mode.
            const uint32_t now = c.millis();

            if ( !s.value.benchmark_sampled || now - s.value.benchmark_sample_ms >= 1000u ) {
                s.value.benchmark_sampled = true;
                s.value.benchmark_sample_ms = now;

                const bool live = c.service_int( "VIDEO", "profile_snapshot_mode", -1 ) == 0;
                s.value.benchmark_app = live ? c.service_int( "VIDEO", "profile_app_us", -1 ) : -1;
                s.value.benchmark_present = live ? c.service_int( "VIDEO", "profile_present_us", -1 ) : -1;
                s.value.benchmark_rotate = live ? c.service_int( "VIDEO", "profile_rotate_us", -1 ) : -1;
            }

            const auto b = benchmark_scene( c, s.value, index, pages.count );
            BenchmarkScene old{};

            if ( c.reuse_opaque_region_prefix( 0, 0, c.width(), c.height(), bg( c ), &b, sizeof( b ),
                     offsetof( BenchmarkScene, phase ), &old ) )
                update_benchmark( c, layout, old, b );
            else {
                c.clear( bg( c ) );
                draw( c, layout, pages, index, s.value, true, nullptr, nullptr, &b );
            }

            c.remember_opaque_region( 0, 0, c.width(), c.height(), &b, sizeof( b ) );
        } else {
            const auto profile = profile_scene( c, s.value.video_view, index, pages.count );
            ProfileScene old{};

            if ( c.reuse_opaque_region_prefix( 0, 0, c.width(), c.height(), bg( c ), &profile,
                     sizeof( profile ), offsetof( ProfileScene, path ), &old ) ) {
                // Rotate path changes only the first Present row label.
                if ( old.path != profile.path && profile.view == static_cast<uint8_t>( VideoView::Present ) )
                    profile_row( c, layout, profile, 0 );
                update_profile_rows( c, layout, old, profile );
            } else {
                c.clear( bg( c ) );
                draw( c, layout, pages, index, s.value, true, nullptr, &profile );
            }

            c.remember_opaque_region( 0, 0, c.width(), c.height(), &profile, sizeof( profile ) );
        }

        return;
    }

    c.clear( bg( c ) );

    if ( slide.active() ) {
        State outgoing = s.value;
        outgoing.list_start = larger( 0, slide.source_focus );
        if ( pages.at( slide.source ) == Page::Video ) outgoing.video_view = s.value.previous_video_view;
        draw( c, Layout( c.width(), c.height(), slide.source_x ), pages, slide.source, outgoing, false );
    }

    draw( c, Layout( c.width(), c.height(), slide.target_x ), pages, index, s.value, true );
}

void move( PocketOSAppContext& c, State& s, const Catalogue& pages, int direction ) {
    const int previous = pages.index( s.page );
    const int next = ( previous + direction + pages.count ) % pages.count;
    const int old_list_start = s.list_start;

    if ( s.page == Page::Video && s.video_view == VideoView::Benchmark ) c.profile_reset_present_cadence();
    s.previous_video_view = s.video_view;
    s.video_view = VideoView::Overview;
    s.page = pages.at( next );
    s.list_start = 0;
    s.editor = {};
    s.registry_settings = false;
    s.core_detail = false;
    c.begin_page_slide( previous, next, old_list_start, direction, pages.count );
#if POCKET_OS_SERVICE_AUDIO
    if ( pocket_os_target_capabilities() & PocketOSCapabilityAudioOut )
        c.beep( direction > 0 ? 820 : 720, 14 );
#endif
    c.invalidate();
}

bool activate( PocketOSAppContext& c, State& s, const Layout& l ) {
    switch ( s.page ) {
    case Page::Core:
        s.core_detail = !s.core_detail;
        return true;
    case Page::Video:
        if ( s.video_view == VideoView::Benchmark ) c.profile_reset_present_cadence();
        s.video_view = next_video_view( s.video_view );
        if ( s.video_view == VideoView::Benchmark ) {
            s.benchmark_phase = 0;
            s.benchmark_running = true;
            s.benchmark_sampled = false;
            c.profile_reset_present_cadence();
            c.service_set_int( "VIDEO", "profile_mode", 0 );
        }
        return true;
    case Page::Audio:
        if ( !( pocket_os_target_capabilities() & PocketOSCapabilityAudioOut ) ) return false;
        c.beep( 880, 120 );
        return true;
    case Page::Orientation:
        c.service_set_bool( "ORIENT", "locked", !c.service_bool( "ORIENT", "locked" ) );
        return true;
    case Page::Accelerometer:
        return POCKET_OS_APP_LEVEL && c.launch_app( "LEVEL" );
    case Page::Network:
        if ( !pocketos_registry::wifi_scan_supported ) return false;
        c.service_set_bool( "NETWORK", "scan_request", true );
        return true;
    case Page::Hardware:
        return POCKET_OS_APP_HARDWARE && c.launch_app( "HARDWARE" );
    case Page::Performance:
        return POCKET_OS_APP_PERF && c.launch_app( "PERF" );
    case Page::Theme:
        if ( POCKET_OS_APP_THEME ) return c.launch_app( "THEME" );
        c.service_set_bool( "THEME", "toggle", true );
        return true;
    case Page::Registry:
        s.registry_settings = !s.registry_settings;
        s.list_start = 0;
        return true;
    case Page::Log:
    case Page::Applications: {
        const int count = item_count( c, s.page );
        if ( count <= 0 ) return true;
        s.list_start = larger( 0, s.list_start ) + row_count( l );
        if ( s.list_start >= count ) s.list_start = 0;
        return true;
    }
    default:
        return false;
    }
}

bool event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    ScopedAppState<State> s( c );
    if ( !s ) return false;

    const Catalogue pages = refresh( c, s.value );
    const int index = pages.index( s.value.page );

    if ( index < 0 ) return false;

    const Layout l( c.width(), c.height() );

    if ( s.value.page == Page::Registry && s.value.editor.spec >= 0 )
        return pocketos_registry_ui::edit_event( c, l, s.value.editor, e );

    if ( e.type == PocketOSEventType::SwipeLeft || e.type == PocketOSEventType::KeyRight ||
        e.type == PocketOSEventType::KeyNextPage ) {
        move( c, s.value, pages, 1 );
        return true;
    }

    if ( e.type == PocketOSEventType::SwipeRight || e.type == PocketOSEventType::KeyLeft ||
        e.type == PocketOSEventType::KeyPreviousPage ) {
        move( c, s.value, pages, -1 );
        return true;
    }

    // Input does not activate moving controls while a SILK slide is on screen.
    if ( c.page_slide( index, pages.count ).active() ) return false;

    if ( e.type == PocketOSEventType::Tap ) {
        if ( l.previous.contains( e.x, e.y ) ) {
            move( c, s.value, pages, -1 );
            return true;
        }

        if ( l.next.contains( e.x, e.y ) ) {
            move( c, s.value, pages, 1 );
            return true;
        }

        if ( l.details.contains( e.x, e.y ) ) {
            const bool handled = activate( c, s.value, l );
            if ( handled ) c.invalidate();
            return handled;
        }

        if ( s.value.page == Page::Video && s.value.video_view == VideoView::Benchmark ) {
            if ( benchmark_log_control( l ).contains( e.x, e.y ) ) {
                if ( c.serial_logging_available() ) {
                    c.console_execute( "log serial toggle" );
                    c.invalidate();
                }
                return true;
            }

            if ( benchmark_toggle( l ).contains( e.x, e.y ) ) {
                s.value.benchmark_running = !s.value.benchmark_running;
                c.profile_reset_present_cadence();
                c.invalidate();
                return true;
            }

            if ( benchmark_pattern_control( l ).contains( e.x, e.y ) ) {
                s.value.benchmark_sparse = !s.value.benchmark_sparse;
                c.profile_reset_present_cadence();
                c.invalidate();
                return true;
            }
        }

        if ( s.value.page == Page::Video && s.value.video_view != VideoView::Overview &&
            s.value.video_view != VideoView::Benchmark && profile_source( l ).contains( e.x, e.y ) ) {
            c.service_set_int(
                "VIDEO", "profile_mode", next_profile_mode( c.service_int( "VIDEO", "profile_mode" ), 1 ) );
            c.invalidate();
            return true;
        }

        if ( s.value.page == Page::Registry && l.body.contains( e.x, e.y ) ) {
            const int rows = row_count( l );
            const int n = item_count( c, Page::Registry, s.value.registry_settings );
            const int start = clamp( s.value.list_start, 0, larger( 0, n - 1 ) );
            const int index = start + clamp( ( e.y - l.body.y ) * rows / l.body.h, 0, rows - 1 );
            PocketOSRegistryRow r{};

            if ( pocketos_registry_ui::read( c, s.value.registry_settings, index, r ) &&
                pocketos_registry_ui::begin( s.value.editor, r ) ) {
                c.invalidate();
                return true;
            }

            return true;
        }
    }

    if ( e.type == PocketOSEventType::KeyActivate && s.value.page == Page::Registry &&
        s.value.registry_settings ) {
        PocketOSRegistryRow r{};
        if ( pocketos_registry_ui::read( c, true, s.value.list_start, r ) &&
            pocketos_registry_ui::begin( s.value.editor, r ) ) {
            c.invalidate();
            return true;
        }
    }

    if ( e.type == PocketOSEventType::KeyActivate ) {
        const bool handled = activate( c, s.value, l );
        if ( handled ) c.invalidate();
        return handled;
    }

    if ( s.value.page == Page::Audio &&
        ( e.type == PocketOSEventType::Tap || e.type == PocketOSEventType::Drag ) ) {
        const Rect r = audio_volume_bar( l );
        if ( r.contains( e.x, e.y ) ) {
            c.service_set_int(
                "AUDIO", "volume", clamp( ( e.x - r.x ) * 100 / larger( 1, r.w - 1 ), 0, 100 ) );
            c.invalidate();
            return true;
        }
    }

    if ( e.type == PocketOSEventType::SwipeUp || e.type == PocketOSEventType::SwipeDown ) {
        const int count = item_count( c, s.value.page, s.value.registry_settings );
        if ( count > 0 && l.body.contains( int( e.x ) - e.dx, int( e.y ) - e.dy ) ) {
            const int rows = row_count( l );
            const int travel = e.dy < 0 ? -int( e.dy ) : int( e.dy );
            const int step = larger( 1, travel / larger( 1, l.body.h / rows ) );

            s.value.list_start =
                clamp( s.value.list_start + ( e.type == PocketOSEventType::SwipeUp ? step : -step ), 0,
                    larger( 0, count - rows ) );
            c.invalidate();
            return true;
        }
    }

    if ( e.type == PocketOSEventType::KeyUp || e.type == PocketOSEventType::KeyDown ) {
        if ( s.value.page == Page::Video && s.value.video_view == VideoView::Benchmark ) {
            if ( e.type == PocketOSEventType::KeyUp ) {
                s.value.benchmark_running = !s.value.benchmark_running;
                c.profile_reset_present_cadence();
            } else {
                s.value.benchmark_sparse = !s.value.benchmark_sparse;
                c.profile_reset_present_cadence();
            }

            c.invalidate();
            return true;
        }

        if ( s.value.page == Page::Video && s.value.video_view != VideoView::Overview ) {
            c.service_set_int( "VIDEO", "profile_mode",
                next_profile_mode(
                    c.service_int( "VIDEO", "profile_mode" ), e.type == PocketOSEventType::KeyUp ? -1 : 1 ) );
            c.invalidate();
            return true;
        }

        if ( s.value.page == Page::Audio ) {
            c.service_set_int( "AUDIO", "volume",
                clamp( c.service_int( "AUDIO", "volume" ) + ( e.type == PocketOSEventType::KeyUp ? 5 : -5 ),
                    0, 100 ) );
            c.invalidate();
            return true;
        }

        const int count = item_count( c, s.value.page, s.value.registry_settings );

        if ( count > 0 ) {
            s.value.list_start =
                clamp( s.value.list_start + ( e.type == PocketOSEventType::KeyDown ? 1 : -1 ), 0, count - 1 );
            c.invalidate();
            return true;
        }
    }

    return false;
}

// The original descriptors remain in the canonical registry. SILK already
// exposes their quick actions in PULSE, so do not duplicate them here.
}


PocketOSApp pocket_os_system_app() {
    return pocketos_app::make_descriptor( "SYSTEM", "System diagnostics", pocket_os_app_icon( "SYSTEM" ),
        init, update, nullptr, event, nullptr, 0, nullptr, 0, 0x2cbd, true, true,
        POCKET_OS_APP_HARDWARE ? PocketOSPermissionPeripherals : 0 );
}
#endif
