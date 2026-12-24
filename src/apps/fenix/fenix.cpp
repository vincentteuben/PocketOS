//
//  ##### ##### #   # ##### #   #
//  #     #     ##  #   #    # #
//  ####  ####  # # #   #     #
//  #     #     #  ##   #    # #
//  #     ##### #   # ##### #   #
//
//  PocketOS - fenix
//

// Includes
#include "apps/app_support.h"
#include "runtime.h"

#if POCKET_OS_APP_FENIX
#include "scene.h"
#if POCKET_OS_FENIX_ISLAND
#include "island.h"
#endif
namespace {
float x = 0.9f, y = 3.14f / 4.f;
uint32_t last = 0;

enum class View : uint8_t { Cube, Paths, Island };

View view = View::Cube;

pocketos_fenix::RenderProbe render_probe( PocketOSAppContext& c ) {
    return { &c, []( void* user ) { return static_cast<PocketOSAppContext*>( user )->micros(); },
        []( void* user, pocketos_fenix::RenderStage stage, uint32_t elapsed ) {
            auto& context = *static_cast<PocketOSAppContext*>( user );
            using S = pocketos_fenix::RenderStage;

            switch ( stage ) {
            case S::Rasta:
                context.profile_render( PocketOSRenderStage::Rasta, elapsed );
                break;
            case S::Kehmra:
                context.profile_render( PocketOSRenderStage::Kehmra, elapsed );
                break;
            case S::Fenix:
                context.profile_render( PocketOSRenderStage::Fenix, elapsed );
                break;
            case S::ClearCopy:
                context.profile_render( PocketOSRenderStage::ClearCopy, elapsed );
                break;
            }
        } };
}
#if POCKET_OS_FENIX_ISLAND
POCKETOS_LARGE_BSS pocketos_fenix::Island island;
uint32_t turned = 0; // time of last drag end
bool dragging = false, recently_turned = false;
int travel = 0; // pixels moved since the finger came down

struct IslandFrame {
    int w, h;
    pocketos_fenix::RenderProbe probe;
};

bool render_island( void* user, uint16_t* pixels ) {
    const auto& frame = *static_cast<IslandFrame*>( user );
    return island.render( pixels, frame.w, frame.h, frame.probe );
}
#endif
void init( PocketOSAppContext& c ) {
    x = .9f;
    y = 3.14f / 4.f;
    last = c.millis();
    view = View::Cube;
#if POCKET_OS_FENIX_ISLAND
    view = View::Island;
    island.yaw = .6f;
    island.restart();
    turned = 0;
    travel = 0;
    dragging = false;
    recently_turned = false;
#endif
}

void update( PocketOSAppContext& c ) {
    const uint32_t now = c.millis(), elapsed = now - last;
    last = now;

    const float dt = c.animations_enabled() ? float( elapsed > 100 ? 100 : elapsed ) * .001f : 0.0f;
#if POCKET_OS_FENIX_ISLAND
    if ( view == View::Island ) {
        IslandFrame frame{ c.width(), c.height(), render_probe( c ) };
        if ( !c.draw_rgb565_frame( c.width(), c.height(), render_island, &frame, true ) ) return;
        island.advance( dt );

        // Hold still while a finger turns the island, and briefly afterwards.
        if ( recently_turned && now - turned > 600 ) recently_turned = false;
        if ( !dragging && !recently_turned ) island.yaw += .12f * dt;
        if ( island.yaw > 6.2831853f ) island.yaw -= 6.2831853f;
        if ( island.yaw < 0 ) island.yaw += 6.2831853f;
        return;
    }
#endif
    pocketos_fenix::Scene scene{ c.width(), c.height(), x, y, view == View::Paths, render_probe( c ) };
    if ( !c.draw_rgb565_frame( c.width(), c.height(), pocketos_fenix::render, &scene, true ) ) return;

    if ( view == View::Cube ) {
        x += 1.1f * dt;
        y += 1.1f * dt;
        if ( x > 6.2831853f ) x -= 6.2831853f;
        if ( y > 6.2831853f ) y -= 6.2831853f;
    }
}

bool event( PocketOSAppContext& c, const PocketOSEvent& e ) {
#if POCKET_OS_FENIX_ISLAND
    if ( view == View::Island ) {
        // Vertical swipes stay with SILK, so only horizontal movement turns.
        switch ( e.type ) {
        case PocketOSEventType::DragStart:
            travel = 0;
            dragging = true;
            return true;
        case PocketOSEventType::Drag:
            island.yaw -= e.dx * .008f;
            travel += ( e.dx < 0 ? -e.dx : e.dx ) + ( e.dy < 0 ? -e.dy : e.dy );
            turned = c.millis();
            recently_turned = true;
            return true;
        case PocketOSEventType::DragEnd:
            dragging = false;
            turned = c.millis();
            return true;

        // SILK reports a short drag as a tap; it turned the island already.
        case PocketOSEventType::Tap:
            if ( travel >= 12 ) {
                travel = 0;
                return true;
            }
            break;
        case PocketOSEventType::SwipeLeft:
        case PocketOSEventType::SwipeRight:
            dragging = false;
            travel = 0;
            return true;
        default:
            break;
        }
    }
#endif
    (void)c;
    if ( e.type != PocketOSEventType::Tap && e.type != PocketOSEventType::KeyActivate ) return false;
#if POCKET_OS_FENIX_ISLAND
    travel = 0;
    dragging = false;
#endif
    if ( view == View::Cube )
        view = View::Paths;
    else
        view = POCKET_OS_FENIX_ISLAND && view == View::Paths ? View::Island : View::Cube;

    return true;
}
}


PocketOSApp pocket_os_fenix_app() {
    return pocketos_app::make_descriptor( "FENIX",
        POCKET_OS_FENIX_ISLAND ? "Island / crown cube / native graphics engines"
                               : "Original crown cube / native graphics engines",
        pocket_os_app_icon( "FENIX" ), init, update, nullptr, event, nullptr, 0, nullptr, 0, 0x8410, true,
        true );
}
#endif
