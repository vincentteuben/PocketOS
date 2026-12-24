//
//  ##### #      ###  ####  ####  #   #
//  #     #     #   # #   # #   #  # #
//  ####  #     ##### ####  ####    #
//  #     #     #   # #     #       #
//  #     ##### #   # #     #       #
//
//  PocketOS - flappy
//

// Includes
#include "apps/app_support.h"
#include "apps/flappy/runtime.h"

#if POCKET_OS_APP_FLAPPY
#include "pocketos/game.h"

namespace {
using namespace pocketos_app;

constexpr uint16_t FLAPPY_KEY = 0xF81F;
static const uint16_t FLAPPY_BIRD_PIXELS[120] = { FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, 0xFFE0,
    0xFFE0, 0xFFE0, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY,
    0xFFE0, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFFF, 0xFFFF, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY,
    0xFFE0, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFFF, 0x0000, 0xFFFF, FLAPPY_KEY, 0xF800,
    0xF800, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFFF, 0xFFFF, 0xFD20, 0xFD20, 0xF800, 0xF800,
    0xF800, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFE0, 0xFD20, 0xFD20, 0xFD20, FLAPPY_KEY, FLAPPY_KEY, 0xF800,
    0xF800, 0xF800, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFE0, 0xFD20, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY,
    FLAPPY_KEY, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFE0, 0xFFE0, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY,
    FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, 0x0000, 0x0000, 0x0000, 0x0000, FLAPPY_KEY, FLAPPY_KEY,
    FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY,
    FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY,
    FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY,
    FLAPPY_KEY, FLAPPY_KEY, FLAPPY_KEY };
static const PocketOSSurface FLAPPY_BIRD_SURFACE = {
    PocketOSSurfaceFormat::RGB565, 12, 10, sizeof( FLAPPY_BIRD_PIXELS ), FLAPPY_BIRD_PIXELS };
static const PocketOSImage FLAPPY_BIRD = { PocketOSImageType::RGB565, &FLAPPY_BIRD_SURFACE };
static pocketos::game::World FLAPPY_WORLD;
static pocketos::game::EntityId FLAPPY_BIRD_ID = pocketos::game::InvalidEntity;
static float FLAPPY_PIPE_X = 0, FLAPPY_GAP_Y = 210;
static int FLAPPY_SCORE = 0;
static uint32_t FLAPPY_LAST = 0;

static void flappy_init( PocketOSAppContext& c ) {
    FLAPPY_WORLD.clear();
    FLAPPY_BIRD_ID = FLAPPY_WORLD.create();

    auto* bird = FLAPPY_WORLD.get( FLAPPY_BIRD_ID );
    if ( !bird ) return;
    bird->transform = { c.width() * .3f, c.height() * .45f, 3.0f, 0 };
    bird->velocity = { 0, 0 };
    bird->sprite = { &FLAPPY_BIRD, 36, 30, FLAPPY_KEY, 2 };
    FLAPPY_PIPE_X = (float)c.width() + 60;
    FLAPPY_GAP_Y = c.height() * .48f;
    FLAPPY_SCORE = 0;
    FLAPPY_LAST = c.millis();
    c.set_core_mode( PocketOSCoreMode::NoBrakes );
}

static void flappy_exit( PocketOSAppContext& c ) {
    c.set_core_mode( PocketOSCoreMode::SleepyCore );
}

static void flappy_update( PocketOSAppContext& c ) {
    const uint32_t now = c.millis();
    float dt = ( now - FLAPPY_LAST ) / 1000.0f;

    if ( dt > .05f ) dt = .05f;
    FLAPPY_LAST = now;

    auto* bird = FLAPPY_WORLD.get( FLAPPY_BIRD_ID );
    if ( !bird ) return;
    bird->velocity.y += 520 * dt;
    bird->transform.scale = 2.8f + ( c.animations_enabled() ? sinf( now * .008f ) * .18f : 0.0f );
    bird->transform.rotation = fmaxf( -28.0f, fminf( 75.0f, bird->velocity.y * .12f ) );
    FLAPPY_WORLD.update( dt );
    FLAPPY_PIPE_X -= 145 * dt;

    if ( FLAPPY_PIPE_X < -70 ) {
        FLAPPY_PIPE_X = c.width() + 70;

        const int range = c.height() > 300 ? c.height() - 280 : 20;
        FLAPPY_GAP_Y = 145 + ( FLAPPY_SCORE * 47 % range );
        ++FLAPPY_SCORE;
    }

    if ( bird->transform.y > c.height() + 30 || bird->transform.y < -30 ) flappy_init( c );
    c.clear( c.rgb565( 80, 190, 245 ) );

    const int drift = c.animations_enabled() ? (int)( now / 90 % 140 ) : 0;

    for ( int x = -drift; x < c.width() + 140; x += 140 )
        c.fill_triangle( x, c.height() - 105, x + 70, c.height() - 210, x + 140, c.height() - 105,
            c.rgb565( 80, 145, 125 ) );

    c.fill_rect( 0, c.height() - 105, c.width(), 105, 0, c.rgb565( 70, 175, 80 ) );

    const int gap = 120;
    const int pipe_x = (int)FLAPPY_PIPE_X;

    c.fill_rect( pipe_x, 0, 62, (int)FLAPPY_GAP_Y - gap / 2, 8, c.rgb565( 45, 190, 70 ) );
    c.fill_rect( pipe_x, (int)FLAPPY_GAP_Y + gap / 2, 62, c.height(), 8, c.rgb565( 45, 190, 70 ) );
    FLAPPY_WORLD.render( c );

    char score[16];
    snprintf( score, sizeof( score ), "%d", FLAPPY_SCORE );
    c.center_text( score, 58, PocketOSTextSize::Big, c.rgb565( 255, 255, 255 ) );
    c.invalidate();
}

static bool flappy_event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( e.type != PocketOSEventType::Tap ) return false;

    auto* bird = FLAPPY_WORLD.get( FLAPPY_BIRD_ID );
    if ( bird ) bird->velocity.y = -245;
    c.beep( 920, 18 );
    return true;
}

} // namespace


PocketOSApp pocket_os_flappy_app() {
    return pocketos_app::make_descriptor( "FLAPPY", "PocketOS game-engine showcase",
        pocket_os_app_icon( "FLAPPY" ), flappy_init, flappy_update, flappy_exit, flappy_event, nullptr, 0,
        nullptr, 0, 0xFFE0, false, true );
}
#endif
