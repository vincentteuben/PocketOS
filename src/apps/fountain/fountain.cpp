//
//  #####  ###  #   # #   # #####  ###  ##### #   #
//  #     #   # #   # ##  #   #   #   #   #   ##  #
//  ####  #   # #   # # # #   #   #####   #   # # #
//  #     #   # #   # #  ##   #   #   #   #   #  ##
//  #      ###   ###  #   #   #   #   # ##### #   #
//
//  PocketOS - fountain
//

// Includes
#include "apps/app_support.h"
#include "apps/fountain/runtime.h"

// ----------------------------------------------------------------------------
// FOUNTAIN
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_FOUNTAIN
namespace {
using namespace pocketos_app;

#if defined( ARDUINO_ARCH_ESP32 )
constexpr int FOUNTAIN_PARTICLE_COUNT = 20;
#else
constexpr int FOUNTAIN_PARTICLE_COUNT = 28;
#endif
constexpr float FOUNTAIN_GRAVITY = 0.14f;
constexpr float FOUNTAIN_MIN_LAUNCH_VY = 8.6f;
constexpr float FOUNTAIN_MAX_LAUNCH_VY = 12.0f;

struct FountainParticle {
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    int radius = 14;
    int icon_size = 18;
    int icon_index = 0;
    uint16_t circle = 0;
    uint16_t icon = 0;
};

static FountainParticle FOUNTAIN_PARTICLES[FOUNTAIN_PARTICLE_COUNT] = {};
static uint32_t FOUNTAIN_LAST_MS = 0;
static uint32_t FOUNTAIN_TICK = 0;

static const PocketOSIcon FOUNTAIN_ICONS[] = { PocketOSIcon::Video, PocketOSIcon::Audio, PocketOSIcon::Input,
    PocketOSIcon::Sensors, PocketOSIcon::Storage, PocketOSIcon::Network, PocketOSIcon::DateTime,
    PocketOSIcon::Orientation, PocketOSIcon::Power, PocketOSIcon::Performance, PocketOSIcon::Registry,
    PocketOSIcon::Theme, PocketOSIcon::Animation, PocketOSIcon::Hello };

static uint32_t fountain_hash( uint32_t value ) {
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    value *= 0x846ca68bu;
    value ^= value >> 16;
    return value;
}

static void fountain_reset_particle( PocketOSAppContext& c, int index, uint32_t tick, bool staggered ) {
    FountainParticle& particle = FOUNTAIN_PARTICLES[index];
    const uint32_t seed = fountain_hash( tick * 131u + static_cast<uint32_t>( index * 17 + 3 ) );

    particle.x = c.width() * 0.5f + static_cast<float>( static_cast<int>( seed % 121u ) - 60 );
    particle.y =
        static_cast<float>( c.height() + ( staggered ? static_cast<int>( ( seed >> 8 ) % 140u ) : 0 ) );
    particle.vx = static_cast<float>( static_cast<int>( ( seed >> 9 ) % 81u ) - 40 ) * 0.20f;
    particle.vy = -FOUNTAIN_MIN_LAUNCH_VY -
        static_cast<float>( ( seed >> 18 ) % 58u ) *
            ( ( FOUNTAIN_MAX_LAUNCH_VY - FOUNTAIN_MIN_LAUNCH_VY ) / 58.0f );
#if defined( ARDUINO_ARCH_ESP32 )
    particle.radius = 11 + static_cast<int>( ( seed >> 23 ) % 7u );
    particle.icon_size = particle.radius + 5;
#else
    particle.radius = 13 + static_cast<int>( ( seed >> 23 ) % 9u );
    particle.icon_size = particle.radius + 7;
#endif
    particle.icon_index =
        static_cast<int>( seed % ( sizeof( FOUNTAIN_ICONS ) / sizeof( FOUNTAIN_ICONS[0] ) ) );
    particle.circle = c.rgb565( static_cast<uint8_t>( 70 + ( seed & 0x7Fu ) ),
        static_cast<uint8_t>( 70 + ( ( seed >> 7 ) & 0x7Fu ) ),
        static_cast<uint8_t>( 70 + ( ( seed >> 14 ) & 0x7Fu ) ) );
    particle.icon = ( ( seed >> 22 ) & 1u ) ? c.theme_color( BG0 ) : c.rgb565( 255, 255, 255 );
}

static void fountain_init( PocketOSAppContext& c ) {
    FOUNTAIN_LAST_MS = c.millis();
    FOUNTAIN_TICK = 1;

    for ( int i = 0; i < FOUNTAIN_PARTICLE_COUNT; ++i ) {
        fountain_reset_particle( c, i, FOUNTAIN_TICK + static_cast<uint32_t>( i ), true );
    }
}

static void fountain_update( PocketOSAppContext& c ) {
    c.clear( c.theme_color( BG0 ) );

    const uint32_t now = c.millis();
    float dt = static_cast<float>( now - FOUNTAIN_LAST_MS ) / 16.0f;

    if ( dt < 0.25f ) dt = 0.25f;
    if ( dt > 2.5f ) dt = 2.5f;
    FOUNTAIN_LAST_MS = now;

    if ( c.animations_enabled() )
        ++FOUNTAIN_TICK;
    else
        dt = 0.0f;

    char fps[20];
    snprintf( fps, sizeof( fps ), "%.1f FPS", c.service_float( "VIDEO", "fps" ) );
    c.text( 8, 8, PocketOSTextSize::Small, c.theme_color( STD1 ), fps );

    for ( int i = 0; i < FOUNTAIN_PARTICLE_COUNT; ++i ) {
        FountainParticle& particle = FOUNTAIN_PARTICLES[i];
        particle.x += particle.vx * dt;
        particle.y += particle.vy * dt;
        particle.vy += FOUNTAIN_GRAVITY * dt;

        if ( dt > 0.0f &&
            ( particle.y < -44.0f || particle.x < -44.0f || particle.x > c.width() + 44.0f ||
                particle.y > c.height() + 12.0f ) ) {
            fountain_reset_particle( c, i, FOUNTAIN_TICK + static_cast<uint32_t>( i ), false );
        }

        const auto icon = FOUNTAIN_ICONS[particle.icon_index];
        const auto* asset =
            c.retrieve_resource( pocket_os_icon_resource_id( static_cast<uint32_t>( icon ) ) );
        const auto& image = asset && asset->type == Resource::Type::Image &&
                asset->size == sizeof( PocketOSImage ) && asset->data
            ? *static_cast<const PocketOSImage*>( asset->data )
            : pocket_os_icon( icon );

        c.draw_icon_chip( image, static_cast<int>( particle.x ), static_cast<int>( particle.y ),
            particle.radius, particle.circle, particle.icon, particle.icon_size );
    }
}

} // namespace


PocketOSApp pocket_os_fountain_app() {
    return pocketos_app::make_descriptor( "FOUNTAIN", "Icon fountain performance demo",
        pocket_os_app_icon( "FOUNTAIN" ), fountain_init, fountain_update, nullptr, nullptr, nullptr, 0,
        nullptr, 0, 0x3DD7, false );
}
#endif
