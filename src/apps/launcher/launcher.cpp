//
//  #      ###  #   # #   #  #### #   # ##### ####
//  #     #   # #   # ##  # #     #   # #     #   #
//  #     ##### #   # # # # #     ##### ####  ####
//  #     #   # #   # #  ## #     #   # #     #  #
//  ##### #   #  ###  #   #  #### #   # ##### #   #
//
//  PocketOS - launcher
//

// Includes
#include "apps/app_support.h"
#include "apps/launcher/runtime.h"

// ----------------------------------------------------------------------------
// LAUNCHER
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_LAUNCHER
#include "apps/launcher/vector_icons.h"
#include "apps/launcher/layout.h"
#include "apps/launcher/catalogue.h"

namespace {
using namespace pocketos_app;

constexpr uint16_t LAUNCHER_ACCENT = 0x259F;
// Only byte-aligned state is stored in this app's private memory. A launcher
// visit resets focus and page, while different PocketOS instances never share it.
static_assert( POCKETOS_MAX_APPS <= 255, "launcher state uses byte indices" );

enum StateByte { Page, Focus, Keyboard, IgnoreTap, StateBytes };

static uint8_t* launcher_state( PocketOSAppContext& c ) {
    return static_cast<uint8_t*>( c.private_memory( StateBytes ) );
}

static void launcher_init( PocketOSAppContext& c ) {
    c.cancel_page_slide();
    if ( auto* state = launcher_state( c ) ) {
        state[Page] = 0;
        state[Focus] = 0;
        // Keyboard-only devices always have an obvious first selection.
#if defined( SPECTACLE_CARDPUTER )
        state[Keyboard] = 1;
#else
        state[Keyboard] = 0;
#endif
        state[IgnoreTap] = 0;
    }
}

static const char* launcher_label( const char* id ) {
    if ( !id ) return "?";
    if ( strcmp( id, "REGISTRY" ) == 0 ) return "REG";
    if ( strcmp( id, "APPMGR" ) == 0 ) return "APPS";
    return id;
}

using LauncherLayout = pocketos_launcher::Layout;

static uint16_t launcher_icon_color( uint16_t tile ) {
    // White pixel icons on the default blue in both themes. Custom bright
    // accent palettes get dark icons instead to keep them distinguishable.
    const int r = ( ( tile >> 11 ) & 31 ) * 255 / 31;
    const int g = ( ( tile >> 5 ) & 63 ) * 255 / 63;
    const int b = ( tile & 31 ) * 255 / 31;

    return ( 77 * r + 150 * g + 29 * b ) / 256 >= 150 ? 0x0000 : 0xFFFF;
}

static void launcher_fit_label( PocketOSAppContext& c, const char* label, PocketOSTextSize size, int& height,
    int min_height, int width, char ( &out )[40] ) {
    snprintf( out, sizeof( out ), "%s", label );

    // Presentation only: preserve the registered application name and ID.
    for ( size_t i = 0; out[i]; ++i ) {
        char& ch = out[i];
        if ( ch >= 'A' && ch <= 'Z' && i != 0 )
            ch += 'a' - 'A';
        else if ( ch >= 'a' && ch <= 'z' && i == 0 )
            ch -= 'a' - 'A';
    }

    // Only the compact grid can reduce a long caption a little before
    // resorting to ellipsis. Short labels keep the full normal height.
    while ( height > min_height && c.text_width_at_height( out, size, height ) > width )
        --height;

    if ( c.text_width_at_height( out, size, height ) <= width ) return;

    if ( c.text_width_at_height( "...", size, height ) > width ) {
        out[0] = 0;
        return;
    }

    int n = (int)strlen( out );
    if ( n > (int)sizeof( out ) - 4 ) n = sizeof( out ) - 4;

    for ( ; n >= 0; --n ) {
        out[n] = '.';
        out[n + 1] = '.';
        out[n + 2] = '.';
        out[n + 3] = '\0';
        if ( c.text_width_at_height( out, size, height ) <= width ) return;
    }

    out[0] = 0;
}

static pocketos_launcher_icons::Raster* launcher_icon_masks() {
    static POCKETOS_LARGE_BSS pocketos_launcher_icons::Raster masks[POCKETOS_LAUNCHER_ICON_CACHE_SLOTS];
    return masks;
}

// Compact single-app launcher: square tile and label, with shared hit bounds.
struct LauncherSingleTile {
    int x, y, side, label_y, hint_y;

    explicit LauncherSingleTile( PocketOSAppContext& c ) {
        const int font = c.text_height( PocketOSTextSize::Normal );
        hint_y = c.height() - c.text_height( PocketOSTextSize::Small ) - 2;

        const auto tokens = pocketos::display_tokens( c.width(), c.height() );
        const int top = tokens.titlebar + tokens.gap;
        const int available = hint_y - top - font - 6;

        side = available < tokens.tile ? available : tokens.tile;
        if ( side > c.width() ) side = c.width();
        if ( side < 0 ) side = 0;
        x = ( c.width() - side ) / 2;
        y = top;
        label_y = y + side + 3;
    }

    bool hit( int px, int py ) const {
        return side > 0 && px >= x && px < x + side && py >= y && py < y + side;
    }
};

static pocketos_launcher::VisibleCatalogue launcher_catalogue( PocketOSAppContext& c ) {
    return { c.service_int( "APPMGR", "count" ), [&]( int i ) {
                char key[24];
                snprintf( key, sizeof( key ), "item%d_id", i );
                return c.service_string( "APPMGR", key, "" );
            } };
}

#if defined( POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS ) && POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS > 0
// Cache only the launcher layer, before SILK overlays. Every visual input is
// compared exactly; no hash collisions, registry pointers or app state persist.
struct LauncherScene {
    int w = 0, h = 0, total = 0, page = 0, pressed = -1, focus = -1, count = 0;
    uint16_t bg = 0, accent = 0, std0 = 0, std1 = 0;

    struct Tile {
        char id[40] = {}, label[40] = {};
        uint16_t accent = 0;
    } tiles[12];

    bool equals( const LauncherScene& b ) const {
        if ( w != b.w || h != b.h || total != b.total || page != b.page || pressed != b.pressed ||
            focus != b.focus || count != b.count || bg != b.bg || accent != b.accent || std0 != b.std0 ||
            std1 != b.std1 )
            return false;

        for ( int i = 0; i < count; ++i )
            if ( strcmp( tiles[i].id, b.tiles[i].id ) || strcmp( tiles[i].label, b.tiles[i].label ) ||
                tiles[i].accent != b.tiles[i].accent )
                return false;

        return true;
    }
};

static POCKETOS_LARGE_BSS uint16_t launcher_layer[POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS];
static LauncherScene cached_scene;
static bool layer_valid = false;
// Every exact scene change gets a new identity. No hash or pixel comparison.
static uint64_t layer_generation = 0;

static void remember_launcher_body( PocketOSAppContext& c, int top ) {
    const uint64_t key[] = { 0x4c41554e43484552ULL, layer_generation };
    c.remember_opaque_region( 0, top, c.width(), c.height() - top, key, sizeof( key ) );
}
#endif

// HOME arrival: enlarge the grid about the centre of its content area,
// then let each icon converge radially on its exact normal hit rectangle.
// A common scale keeps the tiles and labels from colliding during flight.
// Progress (already eased by Silk) is fixed point, with 1024 as identity.
struct LauncherFlight {
    uint32_t progress;
    int origin_x, origin_y;

    bool active() const { return progress < 1024; }

    int scaled( int n ) const {
        if ( !active() ) return n;
        const int product = n * ( 2048 - static_cast<int>( progress ) );
        return ( product + ( product >= 0 ? 512 : -512 ) ) / 1024;
    }

    int x( int center ) const { return origin_x + scaled( center - origin_x ); }

    int y( int center ) const { return origin_y + scaled( center - origin_y ); }

    int raster_size( int normal ) const {
        // Render a fixed, bounded master mask during the short animation;
        // avoid rerasterizing paths at each changing physical size. The
        // settled path still rasterizes exactly at the final physical size.
        // The web/compact single-slot targets cannot retain every icon's
        // master between frames. Reuse normal-sized masks on those targets
        // rather than increasing their transient path rasterization cost.
        if ( POCKETOS_LAUNCHER_ICON_CACHE_SLOTS == 1 || !active() ||
            normal < pocketos_launcher_icons::min_size || normal > pocketos_launcher_icons::max_size )
            return normal;

        const int doubled = normal * 2;
        return doubled < pocketos_launcher_icons::max_size ? doubled : pocketos_launcher_icons::max_size;
    }
};

static void draw_page( PocketOSAppContext& c, const LauncherLayout& layout,
    const pocketos_launcher::VisibleCatalogue& catalogue, int page, int focus, int pressed_slot, int offset,
    uint32_t progress = 1024 ) {
    const LauncherFlight flight{ progress, layout.width / 2, ( layout.top + layout.bottom ) / 2 };
    if ( offset <= -layout.width || offset >= layout.width ) return;

    const int page_count = layout.page_count;

    for ( int slot = 0; slot < layout.page_size; ++slot ) {
        const int column = slot % layout.columns, row = slot / layout.columns;
        const int tile_width = flight.scaled( layout.tile_width ),
                  tile_height = flight.scaled( layout.tile_height );
        const int center_x = flight.x( layout.x( column ) + offset + layout.tile_width / 2 );
        const int center_y = flight.y( layout.y( row ) + layout.tile_height / 2 );
        const int tile_x = center_x - tile_width / 2, tile_y = center_y - tile_height / 2;

        if ( tile_x >= layout.width || tile_x + tile_width <= 0 ) continue;
        if ( flight.active() &&
            ( tile_y >= layout.height ||
                tile_y + tile_height + flight.scaled( layout.label_gap ) +
                        flight.scaled( layout.label_height ) <=
                    0 ) )
            continue;

        const int item = catalogue.at( 1 + page * layout.page_size + slot );
        if ( item < 0 ) break;

        char key[24];
        snprintf( key, sizeof( key ), "item%d_id", item );

        const char* id = c.service_string( "APPMGR", key, "?" );
        snprintf( key, sizeof( key ), "item%d_name", item );

        const char* display_name = c.service_string( "APPMGR", key, id );
        const auto size = PocketOSTextSize::Normal;
        char fitted[40];

        // Fit using settled dimensions; keep exactly the same label as the
        // tile shrinks (no text popping in or out due to integer rounding).
        int fitted_height = layout.label_height;

        launcher_fit_label( c, launcher_label( display_name ), size, fitted_height,
            layout.compact_tiles ? 10 : layout.label_height, layout.label_width(), fitted );

        const bool show_label = fitted[0] != 0;
        const int gap = flight.scaled( layout.label_gap );
        const int radius = flight.scaled( layout.radius );
        const int label_height = flight.scaled( layout.label_height );

        snprintf( key, sizeof( key ), "item%d_accent", item );

        const uint16_t base = static_cast<uint16_t>( c.service_int( "APPMGR", key, c.theme_color( ACC1 ) ) );
        const uint16_t accent = base ? base : c.theme_color( ACC1 );
        const uint16_t tile_color = slot == pressed_slot
            ? static_cast<uint16_t>( ( ( accent & 0xF7DEu ) >> 1 ) + ( ( accent & 0xE79Cu ) >> 2 ) )
            : accent;
        const bool selected = slot == focus;

        // Focus is a filled card, never a one-pixel outline. Keep the app's
        // original icon accent while giving its label a contrasting ink.
        const uint16_t focus_bg = c.theme_color( ACC1 );
        const uint16_t label_ink = selected ? launcher_icon_color( focus_bg ) : c.theme_color( STD1 );
        const int pad = flight.scaled( layout.gap );

        if ( selected ) {
            const int inset = pad / 3;
            c.ui_round_rect( tile_x - inset, tile_y - inset, tile_width + 2 * inset,
                tile_height + gap + label_height + 2 * inset, radius, focus_bg );
        }

        c.ui_round_rect( tile_x, tile_y, tile_width, tile_height, radius, tile_color );

        // Settled paths rasterize at their final physical size. Flight uses a
        // fixed master mask; small icons and unknown IDs keep the fallback.
        const int vector_size = flight.raster_size( layout.icon );

        // Desktop targets retain one mask per visible slot. Embedded targets
        // default to a single scratch mask, keeping their existing RAM budget.
        auto& icon_raster = launcher_icon_masks()[slot % POCKETOS_LAUNCHER_ICON_CACHE_SLOTS];
        const bool vector = icon_raster.render( id, vector_size );
        const int desired_size = flight.scaled( layout.icon );
        const int icon_size = desired_size > 0 ? desired_size : 1;
        const int icon_x = tile_x + ( tile_width - icon_size ) / 2;
        const int icon_y = tile_y + ( tile_height - icon_size ) / 2;
        const uint16_t ink = strcmp( id, "TODO" ) == 0 ? 0xFFFF : launcher_icon_color( tile_color );

        if ( vector ) {
            const PocketOSSurface surface{ PocketOSSurfaceFormat::Mask4Bpp,
                static_cast<uint16_t>( vector_size ), static_cast<uint16_t>( vector_size ),
                static_cast<size_t>( ( vector_size * vector_size + 1 ) / 2 ), icon_raster.pixels };
            const PocketOSImage image{ PocketOSImageType::Mask, &surface };

            if ( vector_size == icon_size )
                c.draw_image( image, icon_x, icon_y, 1, ink );
            else
                c.draw_image_scaled( image, icon_x, icon_y, icon_size, icon_size, ink );
        } else {
            c.draw_image_scaled( pocket_os_app_icon( id ), icon_x, icon_y, icon_size, icon_size, ink );
        }

        if ( show_label ) {
            const int ink_height = flight.scaled( fitted_height );
            const int text_x = center_x - c.text_width_at_height( fitted, size, ink_height ) / 2;
            const int text_y = tile_y + tile_height + gap + ( label_height - ink_height ) / 2;

            c.text_at_height( text_x, text_y, size, ink_height, label_ink, fitted );
        }
    }

    if ( layout.dots > 0 ) {
        if ( layout.direct_pages() ) {
            for ( int i = 0; i < layout.dot_count(); ++i ) {
                c.fill_circle( layout.dot_x( i ) + offset, layout.bottom + layout.dots / 2, i == page ? 5 : 3,
                    i == page ? c.theme_color( ACC1 ) : c.theme_color( STD0 ) );
            }
        } else if ( layout.dot_pitch() >= 12 ) {
            const int y = layout.bottom + ( layout.dots - c.text_height( PocketOSTextSize::Small ) ) / 2;
            const uint16_t ink = c.theme_color( STD1 );

            c.text( layout.dot_x( 0 ) + offset - c.text_width( "<", PocketOSTextSize::Small ) / 2, y,
                PocketOSTextSize::Small, ink, "<" );
            c.text( layout.dot_x( 2 ) + offset - c.text_width( ">", PocketOSTextSize::Small ) / 2, y,
                PocketOSTextSize::Small, ink, ">" );

            char counter[16];
            snprintf( counter, sizeof( counter ), "%d/%d", page + 1, page_count );

            const int counter_width = c.text_width( counter, PocketOSTextSize::Small );

            if ( counter_width <= layout.dot_pitch() )
                c.text( layout.dot_x( 1 ) + offset - counter_width / 2, y, PocketOSTextSize::Small, ink,
                    counter );
            else
                c.fill_circle(
                    layout.dot_x( 1 ) + offset, layout.bottom + layout.dots / 2, 3, c.theme_color( ACC1 ) );
        }
    }
}

static void launcher_update( PocketOSAppContext& c ) {
    auto* state = launcher_state( c );
    if ( !state ) return;

    const uint32_t progress = c.home_icon_progress();

    // The titlebar is drawn afterward by Silk. At zero, the launcher body is
    // deliberately empty; no cache or transient tile drawing is performed.
    if ( progress == 0 ) {
        c.clear( c.theme_color( BG0 ) );
        return;
    }

    const auto catalogue = launcher_catalogue( c );
    const int total = catalogue.count;
#if POCKET_OS_APP_SPECTACLE
    const int app_count = total > 0 ? total - 1 : 0;
    // Compact two-app target: preserve the normal launcher on larger displays.
    if ( pocketos::display_profile( c.width(), c.height() ) == pocketos::DisplayProfile::XS &&
        app_count == 1 ) {
        c.clear( c.theme_color( BG0 ) );

        const LauncherSingleTile tile( c );
        const uint16_t accent =
            static_cast<uint16_t>( c.service_int( "APPMGR", "item1_accent", c.theme_color( ACC1 ) ) );

        if ( tile.side > 0 ) {
            const LauncherFlight flight{ progress, c.width() / 2, c.height() / 2 };
            const int side = flight.scaled( tile.side );
            const int x = flight.x( tile.x + tile.side / 2 ) - side / 2;
            const int y = flight.y( tile.y + tile.side / 2 ) - side / 2;
            const auto tokens = pocketos::display_tokens( c.width(), c.height() );

            c.fill_rect( x, y, side, side, flight.scaled( tokens.radius ), accent );

            const int desired = tokens.icon;
            const int normal_icon_size = desired < tile.side ? desired : tile.side;
            const int icon_size = flight.scaled( normal_icon_size );
            const int raster_size = flight.raster_size( normal_icon_size );
            const int ix = x + ( side - icon_size ) / 2;
            const int iy = y + ( side - icon_size ) / 2;
            auto& mask = launcher_icon_masks()[0];
            const uint16_t ink = launcher_icon_color( accent );

            if ( icon_size > 0 && mask.render( "SPECTACLE", raster_size ) ) {
                const PocketOSSurface surface{ PocketOSSurfaceFormat::Mask4Bpp,
                    static_cast<uint16_t>( raster_size ), static_cast<uint16_t>( raster_size ),
                    static_cast<size_t>( ( raster_size * raster_size + 1 ) / 2 ), mask.pixels };
                const PocketOSImage image{ PocketOSImageType::Mask, &surface };

                if ( raster_size == icon_size )
                    c.draw_image( image, ix, iy, 1, ink );
                else
                    c.draw_image_scaled( image, ix, iy, icon_size, icon_size, ink );
            } else if ( icon_size > 0 ) {
                c.draw_image_scaled( pocket_os_app_icon( "SPECTACLE" ), ix, iy, icon_size, icon_size, ink );
            }

            if ( flight.active() ) {
                const auto size = PocketOSTextSize::Normal;
                const int height = flight.scaled( c.text_height( size ) );

                c.text_at_height( ( c.width() - c.text_width_at_height( "Spectacle", size, height ) ) / 2,
                    y + side + flight.scaled( 3 ), size, height, c.theme_color( STD1 ), "Spectacle" );
            } else {
                c.center_text( "Spectacle", tile.label_y, PocketOSTextSize::Normal, c.theme_color( STD1 ) );
            }
        }

        c.center_text( "ENTER / SPACE", tile.hint_y, PocketOSTextSize::Small, c.theme_color( STD1 ) );
        return;
    }
#endif
    const LauncherLayout layout( c.width(), c.height(), total );
    const int page_count = layout.page_count;

    if ( state[Page] >= page_count ) state[Page] = page_count - 1;

    if ( !layout.valid() ) {
        c.cancel_page_slide();
        c.clear( c.theme_color( BG0 ) );
        return;
    }

    if ( progress < 1024 ) {
        c.clear( c.theme_color( BG0 ) );
        draw_page( c, layout, catalogue, state[Page], -1, -1, 0, progress );

        // The animated body must never become, or reuse, a settled layer.
        return;
    }

    const auto slide = c.page_slide( state[Page], total );

    if ( slide.active() ) {
        c.clear( c.theme_color( BG0 ) );
        draw_page( c, layout, catalogue, slide.source, slide.source_focus, -1, slide.source_x );
        draw_page(
            c, layout, catalogue, state[Page], state[Keyboard] ? state[Focus] : -1, -1, slide.target_x );

        // No cache capture during motion; the settled-path cache remains unchanged.
        return;
    }

    const bool touching = !state[IgnoreTap] && c.service_bool( "INPUT", "touching" );
    const int pressed_slot = touching
        ? layout.slot_at( c.service_int( "INPUT", "x", -1 ), c.service_int( "INPUT", "y", -1 ) )
        : -1;
#if defined( POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS ) && POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS > 0
    LauncherScene scene{};
    const bool cacheable =
        size_t( c.width() ) * c.height() <= POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS && layout.page_size <= 12;
    if ( cacheable ) {
        scene.w = c.width();
        scene.h = c.height();
        scene.total = total;
        scene.page = state[Page];
        scene.pressed = pressed_slot;
        scene.focus = state[Keyboard] ? state[Focus] : -1;
        scene.bg = c.theme_color( BG0 );
        scene.accent = c.theme_color( ACC1 );
        scene.std0 = c.theme_color( STD0 );
        scene.std1 = c.theme_color( STD1 );

        for ( int slot = 0; slot < layout.page_size; ++slot ) {
            const int item = catalogue.at( 1 + state[Page] * layout.page_size + slot );
            if ( item < 0 ) break;

            auto& tile = scene.tiles[scene.count++];
            char key[24];

            snprintf( key, sizeof( key ), "item%d_id", item );
            snprintf( tile.id, sizeof( tile.id ), "%s", c.service_string( "APPMGR", key, "?" ) );
            snprintf( key, sizeof( key ), "item%d_name", item );
            snprintf( tile.label, sizeof( tile.label ), "%s", c.service_string( "APPMGR", key, tile.id ) );
            snprintf( key, sizeof( key ), "item%d_accent", item );
            tile.accent = static_cast<uint16_t>( c.service_int( "APPMGR", key, scene.accent ) );
        }

        if ( layer_valid && cached_scene.equals( scene ) ) {
            const int top = pocketos::launcher_display_tokens( c.width(), c.height() ).titlebar;
            const uint64_t key[] = { 0x4c41554e43484552ULL, layer_generation };

            if ( c.reuse_opaque_region( 0, top, c.width(), c.height() - top, scene.bg, key, sizeof( key ) ) )
                return;

            const PocketOSSurface surface{ PocketOSSurfaceFormat::RGB565, static_cast<uint16_t>( scene.w ),
                static_cast<uint16_t>( scene.h ), size_t( scene.w ) * scene.h * sizeof( uint16_t ),
                launcher_layer };
            const PocketOSImage image{ PocketOSImageType::RGB565, &surface };

            c.draw_image( image, 0, 0 );
            remember_launcher_body( c, top );
            return;
        }
    }
#endif
    c.clear( c.theme_color( BG0 ) );
    draw_page( c, layout, catalogue, state[Page], state[Keyboard] ? state[Focus] : -1, pressed_slot, 0 );
#if defined( POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS ) && POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS > 0
    if ( cacheable ) {
        layer_valid = c.copy_rgb565_frame( static_cast<uint16_t>( scene.w ), static_cast<uint16_t>( scene.h ),
            launcher_layer, POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS );
        if ( layer_valid ) {
            cached_scene = scene;
            ++layer_generation;
            remember_launcher_body( c, pocketos::launcher_display_tokens( c.width(), c.height() ).titlebar );
        }
    }
#endif
}

static bool launcher_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    auto* state = launcher_state( c );
    if ( !state ) return false;
#if POCKET_OS_APP_SPECTACLE
    if ( c.width() > 160 && c.height() <= 160 && c.service_int( "APPMGR", "count" ) == 2 &&
        event.type == PocketOSEventType::Tap ) {
        if ( LauncherSingleTile( c ).hit( event.x, event.y ) ) return c.launch_app( "SPECTACLE" );
        return false;
    }
#endif
    const auto catalogue = launcher_catalogue( c );
    const int total = catalogue.count;
    const LauncherLayout layout( c.width(), c.height(), total );
    const int page_count = layout.page_count;

    if ( state[Page] >= page_count ) state[Page] = page_count - 1;

    const int count = total > 1 ? total - 1 : 0;
    const auto slide = c.page_slide( state[Page], total );

    if ( event.type == PocketOSEventType::DragStart ) {
        state[IgnoreTap] = slide.active();
        return slide.active();
    }

    if ( event.type == PocketOSEventType::DragEnd ) {
        state[IgnoreTap] = false;
        return false;
    }

    if ( ( event.type == PocketOSEventType::Tap && ( slide.active() || state[IgnoreTap] ) ) ||
        ( event.type == PocketOSEventType::KeyActivate && slide.active() ) )
        return true;

    const int previous = state[Page];
    const int previous_focus = state[Keyboard] ? state[Focus] : -1;
    auto change_page = [&]( int page, int direction ) {
        if ( page != previous ) c.begin_page_slide( previous, page, previous_focus, direction, total );
        state[Page] = page;
    };

    if ( event.type >= PocketOSEventType::KeyLeft && event.type <= PocketOSEventType::KeyPreviousPage ) {
        if ( !count ) return false;
        state[Keyboard] = true;

        int index = state[Page] * layout.page_size + state[Focus];
        if ( index >= count ) index = count - 1;

        switch ( event.type ) {
        case PocketOSEventType::KeyLeft:
            --index;
            break;
        case PocketOSEventType::KeyRight:
            ++index;
            break;
        case PocketOSEventType::KeyUp:
            index -= layout.columns;
            break;
        case PocketOSEventType::KeyDown:
            index += layout.columns;
            break;
        case PocketOSEventType::KeyNextPage:
            index = ( ( state[Page] + 1 ) % page_count ) * layout.page_size;
            break;
        case PocketOSEventType::KeyPreviousPage:
            index = ( ( state[Page] + page_count - 1 ) % page_count ) * layout.page_size;
            break;
        case PocketOSEventType::KeyActivate: {
            char key[24];
            snprintf( key, sizeof( key ), "item%d_id", catalogue.at( index + 1 ) );
            return c.launch_app( c.service_string( "APPMGR", key, "" ) );
        }
        default:
            break;
        }

        index = ( index % count + count ) % count;

        const bool backwards = event.type == PocketOSEventType::KeyLeft ||
            event.type == PocketOSEventType::KeyUp || event.type == PocketOSEventType::KeyPreviousPage;
        change_page( index / layout.page_size, backwards ? -1 : 1 );
        state[Focus] = index % layout.page_size;
        return true;
    }

    if ( ( event.type == PocketOSEventType::SwipeUp || event.type == PocketOSEventType::SwipeLeft ) &&
        page_count > 1 ) {
        state[Keyboard] = false;
        state[Focus] = 0;
        change_page( ( previous + 1 ) % page_count, 1 );
        return true;
    }

    if ( ( event.type == PocketOSEventType::SwipeDown || event.type == PocketOSEventType::SwipeRight ) &&
        page_count > 1 ) {
        state[Keyboard] = false;
        state[Focus] = 0;
        change_page( ( previous + page_count - 1 ) % page_count, -1 );
        return true;
    }

    if ( event.type != PocketOSEventType::Tap ) return false;

    const int page = layout.footer_page( event.x, event.y, state[Page] );

    if ( page >= 0 ) {
        state[Keyboard] = false;
        state[Focus] = 0;

        const int direction =
            layout.direct_pages() ? ( page > previous ? 1 : -1 ) : ( event.x < layout.dot_x( 1 ) ? -1 : 1 );
        change_page( page, direction );
        return true;
    }

    const int slot = layout.slot_at( event.x, event.y );
    if ( slot < 0 ) return false;

    const int item = catalogue.at( 1 + state[Page] * layout.page_size + slot );
    if ( item < 0 ) return false;

    char key[24];
    snprintf( key, sizeof( key ), "item%d_id", item );
    return c.launch_app( c.service_string( "APPMGR", key, "" ) );
}

} // namespace


PocketOSApp pocket_os_launcher_app() {
    return pocketos_app::make_descriptor( "LAUNCHER", "Application launcher",
        pocket_os_app_icon( "LAUNCHER" ), launcher_init, launcher_update, nullptr, launcher_event, nullptr, 0,
        nullptr, 0, LAUNCHER_ACCENT, true );
}
#endif
