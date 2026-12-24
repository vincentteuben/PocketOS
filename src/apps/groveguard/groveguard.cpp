//
//   #### ####   ###  #   # #####  #### #   #  ###  ####  ####
//  #     #   # #   # #   # #     #     #   # #   # #   # #   #
//  #  ## ####  #   # #   # ####  #  ## #   # ##### ####  #   #
//  #   # #  #  #   #  # #  #     #   # #   # #   # #  #  #   #
//   #### #   #  ###    #   #####  ####  ###  #   # #   # ####
//
//  PocketOS - groveguard
//

// Includes
#include "apps/app_support.h"
#include "apps/groveguard/runtime.h"

#if POCKET_OS_APP_GROVEGUARD

namespace {
using namespace pocketos_app;

#include "apps/groveguard/assets/groveguard_key_art_rgb565.h"
#include "apps/groveguard/assets/groveguard_visuals_rgb565.h"

// Groveguard is a compact, deterministic tower-defense showcase. All mutable
// state is bounded so the same game loop runs on desktop and embedded targets.
constexpr int GG_MAX_TOWERS = 10;
constexpr int GG_MAX_ENEMIES = 20;
constexpr int GG_MAX_PROJECTILES = 28;
constexpr int GG_MAX_PARTICLES = 36;
constexpr int GG_FINAL_WAVE = 5;
constexpr uint16_t GROVEGUARD_ACCENT = 0x4F4D;

enum class GGPhase : uint8_t { Title, Playing, Defeat, Victory };

struct GGTower {
    bool active = false;
    float x = 0.0f;
    float y = 0.0f;
    float cooldown = 0.0f;
    float appear = 0.0f;
    float recoil = 0.0f;
    uint8_t type = 0;
    uint8_t level = 1;
};

struct GGEnemy {
    bool active = false;
    float progress = 0.0f;
    float hp = 0.0f;
    float max_hp = 0.0f;
    float speed = 0.0f;
    float slow_time = 0.0f;
    float appear = 0.0f;
    float hit_flash = 0.0f;
    uint16_t serial = 0;
    uint8_t kind = 0;
};

struct GGProjectile {
    bool active = false;
    float x = 0.0f;
    float y = 0.0f;
    float previous_x = 0.0f;
    float previous_y = 0.0f;
    float damage = 0.0f;
    float life = 0.0f;
    int8_t target = -1;
    uint16_t target_serial = 0;
    uint8_t type = 0;
};

struct GGParticle {
    bool active = false;
    float x = 0.0f;
    float y = 0.0f;
    float vx = 0.0f;
    float vy = 0.0f;
    float life = 0.0f;
    uint16_t color = 0;
};

static GGTower GG_TOWERS[GG_MAX_TOWERS];
static GGEnemy GG_ENEMIES[GG_MAX_ENEMIES];
static GGProjectile GG_PROJECTILES[GG_MAX_PROJECTILES];
static GGParticle GG_PARTICLES[GG_MAX_PARTICLES];
static GGPhase GG_PHASE = GGPhase::Title;
static int GG_CREDITS = 240;
static int GG_LIVES = 10;
static int GG_WAVE = 0;
static int GG_TO_SPAWN = 0;
static int GG_SELECTED_TYPE = 0;
static int GG_SELECTED_TOWER = -1;
static int GG_OLD_FPS = 30;
static int GG_KILLS = 0;
static bool GG_WAVE_ACTIVE = false;
static uint16_t GG_NEXT_SERIAL = 1;
static uint32_t GG_LAST_MS = 0;
static uint32_t GG_NEXT_SPAWN_MS = 0;
static uint32_t GG_NEXT_WAVE_MS = 0;
static uint32_t GG_MESSAGE_UNTIL = 0;
static uint32_t GG_RANDOM = 0x6A09E667u;
static char GG_MESSAGE[32] = {};

static const PocketOSSurface GG_KEY_ART_SURFACE = { PocketOSSurfaceFormat::RGB565,
    groveguard_art::KEY_ART_WIDTH, groveguard_art::KEY_ART_HEIGHT, sizeof( groveguard_art::KEY_ART_RGB565 ),
    groveguard_art::KEY_ART_RGB565 };
static const PocketOSImage GG_KEY_ART = { PocketOSImageType::RGB565, &GG_KEY_ART_SURFACE };

#define GG_VISUAL_RESOURCE( name )                                           \
    static const PocketOSSurface GG_##name##_SURFACE = {                  \
        PocketOSSurfaceFormat::RGB565,                                    \
        groveguard_visuals::name##_WIDTH,                                 \
        groveguard_visuals::name##_HEIGHT,                                \
        sizeof(groveguard_visuals::name##_RGB565),                        \
        groveguard_visuals::name##_RGB565                                 \
    };                                                                     \
    static const PocketOSImage GG_##name##_IMAGE = {                      \
        PocketOSImageType::RGB565, &GG_##name##_SURFACE                   \
    }

GG_VISUAL_RESOURCE( FIELD );
GG_VISUAL_RESOURCE( SUN );
GG_VISUAL_RESOURCE( SPORE );
GG_VISUAL_RESOURCE( ACORN );
GG_VISUAL_RESOURCE( BEETLE );
GG_VISUAL_RESOURCE( STAG );
GG_VISUAL_RESOURCE( SANCTUARY );
#undef GG_VISUAL_RESOURCE

// A sprouting shield: a custom launcher glyph with the standard 32x32 mask
// contract. Keeping it local lets Groveguard retain its own visual identity.
static constexpr char GG_ICON_SOURCE[32][33] = { "................................",
    "..............####..............", "............########............",
    "...........####..####...........", "..........####....####..........",
    "...........####..####...........", "............########............",
    "..............####..............", "..............####..............",
    "......####################......", ".....######################.....",
    ".....###................###.....", ".....###......####......###.....",
    ".....###.....######.....###.....", ".....###....########....###.....",
    ".....###...####..####...###.....", ".....###...###....###...###.....",
    ".....###...####..####...###.....", ".....###....########....###.....",
    ".....###.....######.....###.....", ".....###......####......###.....",
    ".....###.......##.......###.....", "......###......##......###......",
    "......####.....##.....####......", ".......####....##....####.......",
    "........####...##...####........", ".........####..##..####.........",
    "..........####.##.####..........", "...........##########...........",
    "............########............", "..............####..............",
    "................................" };

struct GGPackedIcon {
    uint8_t pixels[128] = {};
};

static constexpr GGPackedIcon gg_pack_icon() {
    GGPackedIcon packed = {};

    for ( int y = 0; y < 32; ++y ) {
        for ( int x = 0; x < 32; ++x ) {
            if ( GG_ICON_SOURCE[y][x] == '#' )
                packed.pixels[y * 4 + x / 8] |= static_cast<uint8_t>( 0x80u >> ( x & 7 ) );
        }
    }

    return packed;
}

static constexpr GGPackedIcon GG_ICON_PACKED = gg_pack_icon();
static const PocketOSSurface GG_ICON_SURFACE = {
    PocketOSSurfaceFormat::Mask1Bpp, 32, 32, sizeof( GG_ICON_PACKED.pixels ), GG_ICON_PACKED.pixels };
static const PocketOSImage GG_ICON = { PocketOSImageType::Mask, &GG_ICON_SURFACE };

static bool gg_due( uint32_t now, uint32_t deadline ) {
    return static_cast<int32_t>( now - deadline ) >= 0;
}

static float gg_min( float a, float b ) {
    return a < b ? a : b;
}

static float gg_max( float a, float b ) {
    return a > b ? a : b;
}

static float gg_random_unit() {
    GG_RANDOM ^= GG_RANDOM << 13;
    GG_RANDOM ^= GG_RANDOM >> 17;
    GG_RANDOM ^= GG_RANDOM << 5;
    return static_cast<float>( GG_RANDOM & 0xFFFFu ) / 65535.0f;
}

static int gg_hud_height( const PocketOSAppContext& c ) {
    return c.height() < 390 ? 38 : 44;
}

static int gg_dock_height( const PocketOSAppContext& c ) {
    return c.height() < 390 ? 58 : 66;
}

static void gg_path_point( const PocketOSAppContext& c, float progress, float& x, float& y ) {
    static constexpr float POINTS[9][2] = { { -0.04f, 0.27f }, { 0.12f, 0.24f }, { 0.20f, 0.59f },
        { 0.36f, 0.66f }, { 0.47f, 0.34f }, { 0.63f, 0.29f }, { 0.72f, 0.62f }, { 0.88f, 0.65f },
        { 1.04f, 0.43f } };
    const float p = gg_max( 0.0f, gg_min( 0.9999f, progress ) ) * 8.0f;
    int segment = static_cast<int>( p );

    if ( segment > 7 ) segment = 7;

    const float local = p - static_cast<float>( segment );
    const float field_top = static_cast<float>( gg_hud_height( c ) );
    const float field_height = static_cast<float>( c.height() - gg_hud_height( c ) - gg_dock_height( c ) );
    const float nx = POINTS[segment][0] + ( POINTS[segment + 1][0] - POINTS[segment][0] ) * local;
    const float ny = POINTS[segment][1] + ( POINTS[segment + 1][1] - POINTS[segment][1] ) * local;

    x = nx * c.width();
    y = field_top + ny * field_height;
}

static float gg_distance_squared( float ax, float ay, float bx, float by ) {
    const float dx = ax - bx;
    const float dy = ay - by;
    return dx * dx + dy * dy;
}

static float gg_segment_distance_squared( float px, float py, float ax, float ay, float bx, float by ) {
    const float dx = bx - ax;
    const float dy = by - ay;
    const float length = dx * dx + dy * dy;
    float t = length > 0.001f ? ( ( px - ax ) * dx + ( py - ay ) * dy ) / length : 0.0f;

    t = gg_max( 0.0f, gg_min( 1.0f, t ) );
    return gg_distance_squared( px, py, ax + dx * t, ay + dy * t );
}

static bool gg_valid_placement( const PocketOSAppContext& c, int x, int y ) {
    if ( y < gg_hud_height( c ) + 12 || y > c.height() - gg_dock_height( c ) - 12 ) return false;

    for ( int i = 0; i < 8; ++i ) {
        float ax, ay, bx, by;
        gg_path_point( c, i / 8.0f, ax, ay );
        gg_path_point( c, ( i + 1 ) / 8.0f, bx, by );

        if ( gg_segment_distance_squared( static_cast<float>( x ), static_cast<float>( y ), ax, ay, bx, by ) <
            31.0f * 31.0f )
            return false;
    }

    for ( const auto& tower : GG_TOWERS ) {
        if ( tower.active &&
            gg_distance_squared( tower.x, tower.y, static_cast<float>( x ), static_cast<float>( y ) ) <
                34.0f * 34.0f )
            return false;
    }

    return true;
}

static int gg_tower_cost( int type ) {
    static constexpr int COSTS[3] = { 70, 95, 125 };
    return COSTS[type < 0 ? 0 : ( type > 2 ? 2 : type )];
}

static void gg_message( const char* message, uint32_t now ) {
    snprintf( GG_MESSAGE, sizeof( GG_MESSAGE ), "%.*s", int( sizeof( GG_MESSAGE ) - 1 ), message );
    GG_MESSAGE_UNTIL = now + 1200;
}

static void gg_emit( float x, float y, uint16_t color, int count ) {
    for ( int made = 0; made < count; ++made ) {
        for ( auto& particle : GG_PARTICLES ) {
            if ( particle.active ) continue;

            const float angle = gg_random_unit() * 6.2831853f;
            const float speed = 18.0f + gg_random_unit() * 45.0f;

            particle.active = true;
            particle.x = x;
            particle.y = y;
            particle.vx = cosf( angle ) * speed;
            particle.vy = sinf( angle ) * speed;
            particle.life = 0.35f + gg_random_unit() * 0.4f;
            particle.color = color;
            break;
        }
    }
}

static int gg_alive_enemies() {
    int count = 0;

    for ( const auto& enemy : GG_ENEMIES )
        if ( enemy.active ) ++count;

    return count;
}

static void gg_spawn_enemy( PocketOSAppContext& c, uint32_t now ) {
    for ( auto& enemy : GG_ENEMIES ) {
        if ( enemy.active ) continue;

        const bool boss = GG_WAVE == GG_FINAL_WAVE && GG_TO_SPAWN == 1;
        const bool bruiser = !boss && GG_WAVE >= 3 && GG_TO_SPAWN % 5 == 0;

        enemy = GGEnemy{};
        enemy.active = true;
        enemy.kind = boss ? 2 : ( bruiser ? 1 : 0 );
        enemy.max_hp = 25.0f + GG_WAVE * 12.0f;
        enemy.speed = 0.037f + GG_WAVE * 0.0028f;

        if ( bruiser ) {
            enemy.max_hp *= 2.25f;
            enemy.speed *= 0.72f;
        }

        if ( boss ) {
            enemy.max_hp *= 5.2f;
            enemy.speed *= 0.52f;
        }

        enemy.hp = enemy.max_hp;
        enemy.serial = GG_NEXT_SERIAL++;
        if ( !GG_NEXT_SERIAL ) GG_NEXT_SERIAL = 1;
        --GG_TO_SPAWN;

        const int delay = gg_max( 290.0f, 720.0f - GG_WAVE * 55.0f );
        GG_NEXT_SPAWN_MS = now + static_cast<uint32_t>( delay );

        if ( boss ) {
            gg_message( "THE IRON STAG ARRIVES", now );
            c.beep( 185, 90 );
        }

        return;
    }
}

static void gg_begin_wave( PocketOSAppContext& c, uint32_t now ) {
    if ( GG_WAVE_ACTIVE || GG_WAVE >= GG_FINAL_WAVE ) return;
    ++GG_WAVE;
    GG_TO_SPAWN = 4 + GG_WAVE * 2;
    GG_WAVE_ACTIVE = true;
    GG_NEXT_SPAWN_MS = now;

    char message[40];
    snprintf( message, sizeof( message ), "WAVE %d  HOLD THE TRAIL", GG_WAVE );
    gg_message( message, now );
    c.beep( 520 + GG_WAVE * 45, 45 );
}

static void gg_reset( PocketOSAppContext& c ) {
    for ( auto& tower : GG_TOWERS )
        tower = GGTower{};

    for ( auto& enemy : GG_ENEMIES )
        enemy = GGEnemy{};

    for ( auto& projectile : GG_PROJECTILES )
        projectile = GGProjectile{};

    for ( auto& particle : GG_PARTICLES )
        particle = GGParticle{};

    GG_PHASE = GGPhase::Playing;
    GG_CREDITS = 240;
    GG_LIVES = 10;
    GG_WAVE = 0;
    GG_TO_SPAWN = 0;
    GG_SELECTED_TYPE = 0;
    GG_SELECTED_TOWER = -1;
    GG_KILLS = 0;
    GG_WAVE_ACTIVE = false;
    GG_NEXT_SERIAL = 1;
    GG_LAST_MS = c.millis();
    GG_NEXT_WAVE_MS = GG_LAST_MS + 5500;
    GG_NEXT_SPAWN_MS = GG_LAST_MS;
    GG_MESSAGE_UNTIL = 0;
    GG_RANDOM = 0x6A09E667u;
    c.beep( 760, 35 );
}

static void gg_init( PocketOSAppContext& c ) {
    GG_PHASE = GGPhase::Title;
    GG_LAST_MS = c.millis();
    GG_OLD_FPS = c.target_fps();
    c.set_target_fps( 30 );
    c.set_core_mode( PocketOSCoreMode::NoBrakes );
}

static void gg_exit( PocketOSAppContext& c ) {
    c.set_target_fps( GG_OLD_FPS );
    c.set_core_mode( PocketOSCoreMode::SleepyCore );
}

static float gg_tower_range( const GGTower& tower ) {
    static constexpr float RANGES[3] = { 94.0f, 82.0f, 116.0f };
    return RANGES[tower.type] + ( tower.level - 1 ) * 12.0f;
}

static float gg_tower_damage( const GGTower& tower ) {
    static constexpr float DAMAGE[3] = { 10.0f, 6.0f, 25.0f };
    return DAMAGE[tower.type] * ( 1.0f + ( tower.level - 1 ) * 0.55f );
}

static float gg_tower_reload( const GGTower& tower ) {
    static constexpr float RELOAD[3] = { 0.54f, 0.86f, 1.30f };
    return RELOAD[tower.type] * ( 1.0f - ( tower.level - 1 ) * 0.10f );
}

static bool gg_launch_projectile( const GGTower& tower, int target ) {
    for ( auto& projectile : GG_PROJECTILES ) {
        if ( projectile.active ) continue;
        projectile.active = true;
        projectile.x = tower.x;
        projectile.y = tower.y - 7.0f;
        projectile.previous_x = projectile.x;
        projectile.previous_y = projectile.y;
        projectile.damage = gg_tower_damage( tower );
        projectile.life = 1.2f;
        projectile.target = static_cast<int8_t>( target );
        projectile.target_serial = GG_ENEMIES[target].serial;
        projectile.type = tower.type;
        return true;
    }
    return false;
}

static void gg_damage_enemy(
    PocketOSAppContext& c, int index, float damage, uint8_t projectile_type, float hit_x, float hit_y ) {
    if ( index < 0 || index >= GG_MAX_ENEMIES || !GG_ENEMIES[index].active ) return;

    auto& enemy = GG_ENEMIES[index];
    enemy.hp -= damage;
    enemy.hit_flash = 0.16f;
    if ( projectile_type == 1 ) enemy.slow_time = 1.25f;

    const uint16_t burst = projectile_type == 0
        ? c.rgb565( 255, 220, 72 )
        : ( projectile_type == 1 ? c.rgb565( 89, 236, 213 ) : c.rgb565( 255, 142, 67 ) );
    gg_emit( hit_x, hit_y, burst, projectile_type == 2 ? 7 : 4 );
    if ( enemy.hp > 0.0f ) return;

    const int reward = enemy.kind == 2 ? 140 : ( enemy.kind == 1 ? 24 : 12 );
    gg_emit( hit_x, hit_y, c.rgb565( 255, 203, 89 ), enemy.kind == 2 ? 24 : 10 );
    enemy.active = false;
    GG_CREDITS += reward;
    ++GG_KILLS;

    if ( enemy.kind == 2 ) {
        gg_message( "IRON STAG SHATTERED!", c.millis() );
        c.beep( 980, 80 );
    }
}

static void gg_simulate( PocketOSAppContext& c, float dt, uint32_t now ) {
    if ( !GG_WAVE_ACTIVE && GG_WAVE < GG_FINAL_WAVE && gg_due( now, GG_NEXT_WAVE_MS ) )
        gg_begin_wave( c, now );

    if ( GG_WAVE_ACTIVE && GG_TO_SPAWN > 0 && gg_due( now, GG_NEXT_SPAWN_MS ) ) gg_spawn_enemy( c, now );

    for ( auto& enemy : GG_ENEMIES ) {
        if ( !enemy.active ) continue;
        enemy.appear = gg_min( 1.0f, enemy.appear + dt * 4.8f );
        enemy.hit_flash = gg_max( 0.0f, enemy.hit_flash - dt );
        enemy.slow_time = gg_max( 0.0f, enemy.slow_time - dt );
        enemy.progress += enemy.speed * dt * ( enemy.slow_time > 0.0f ? 0.56f : 1.0f );
        if ( enemy.progress < 1.0f ) continue;
        enemy.active = false;

        float sanctuary_x, sanctuary_y;
        gg_path_point( c, 0.91f, sanctuary_x, sanctuary_y );
        gg_emit( sanctuary_x, sanctuary_y, c.rgb565( 255, 121, 75 ), 12 );
        GG_LIVES -= enemy.kind == 2 ? 3 : 1;
        if ( GG_LIVES < 0 ) GG_LIVES = 0;
        c.beep( 145, 60 );
        gg_message( "THE SANCTUARY WAS HIT", now );
        if ( !GG_LIVES ) GG_PHASE = GGPhase::Defeat;
    }

    for ( auto& tower : GG_TOWERS ) {
        if ( !tower.active ) continue;
        tower.appear = gg_min( 1.0f, tower.appear + dt * 5.5f );
        tower.recoil = gg_max( 0.0f, tower.recoil - dt );
        tower.cooldown -= dt;
        if ( tower.cooldown > 0.0f ) continue;

        const float range = gg_tower_range( tower );
        const float range_squared = range * range;
        int target = -1;
        float best_progress = -1.0f;

        for ( int index = 0; index < GG_MAX_ENEMIES; ++index ) {
            const auto& enemy = GG_ENEMIES[index];
            if ( !enemy.active ) continue;

            float ex, ey;
            gg_path_point( c, enemy.progress, ex, ey );

            if ( gg_distance_squared( tower.x, tower.y, ex, ey ) <= range_squared &&
                enemy.progress > best_progress ) {
                best_progress = enemy.progress;
                target = index;
            }
        }

        if ( target >= 0 && gg_launch_projectile( tower, target ) ) {
            tower.cooldown = gg_tower_reload( tower );
            tower.recoil = 0.18f;
        }
    }

    for ( auto& projectile : GG_PROJECTILES ) {
        if ( !projectile.active ) continue;
        projectile.life -= dt;

        if ( projectile.life <= 0.0f || projectile.target < 0 || projectile.target >= GG_MAX_ENEMIES ) {
            projectile.active = false;
            continue;
        }

        auto& target = GG_ENEMIES[projectile.target];

        if ( !target.active || target.serial != projectile.target_serial ) {
            projectile.active = false;
            continue;
        }

        float target_x, target_y;
        gg_path_point( c, target.progress, target_x, target_y );

        const float dx = target_x - projectile.x;
        const float dy = target_y - projectile.y;
        const float distance_squared = dx * dx + dy * dy;

        if ( distance_squared < 8.0f * 8.0f ) {
            const uint8_t type = projectile.type;
            const float damage = projectile.damage;
            const int target_index = projectile.target;

            projectile.active = false;
            gg_damage_enemy( c, target_index, damage, type, target_x, target_y );

            if ( type == 2 ) {
                for ( int index = 0; index < GG_MAX_ENEMIES; ++index ) {
                    if ( index == target_index || !GG_ENEMIES[index].active ) continue;

                    float ex, ey;
                    gg_path_point( c, GG_ENEMIES[index].progress, ex, ey );

                    if ( gg_distance_squared( target_x, target_y, ex, ey ) < 34.0f * 34.0f )
                        gg_damage_enemy( c, index, damage * 0.45f, type, ex, ey );
                }
            }

            continue;
        }

        const float distance = sqrtf( distance_squared );
        const float travel = gg_min( distance, ( projectile.type == 2 ? 220.0f : 285.0f ) * dt );

        projectile.previous_x = projectile.x;
        projectile.previous_y = projectile.y;
        projectile.x += dx / distance * travel;
        projectile.y += dy / distance * travel;
    }

    for ( auto& particle : GG_PARTICLES ) {
        if ( !particle.active ) continue;
        particle.life -= dt;

        if ( particle.life <= 0.0f ) {
            particle.active = false;
            continue;
        }

        particle.x += particle.vx * dt;
        particle.y += particle.vy * dt;
        particle.vy += 42.0f * dt;
    }

    if ( GG_WAVE_ACTIVE && GG_TO_SPAWN == 0 && gg_alive_enemies() == 0 ) {
        GG_WAVE_ACTIVE = false;
        GG_CREDITS += 28 + GG_WAVE * 4;

        if ( GG_WAVE >= GG_FINAL_WAVE ) {
            GG_PHASE = GGPhase::Victory;

            float sanctuary_x, sanctuary_y;
            gg_path_point( c, 0.91f, sanctuary_x, sanctuary_y );
            gg_emit( sanctuary_x, sanctuary_y, c.rgb565( 151, 255, 195 ), 30 );
            c.beep( 1040, 120 );
        } else {
            GG_NEXT_WAVE_MS = now + 4200;
            gg_message( "CLEAR!  GROW YOUR GROVE", now );
        }
    }
}

static void gg_draw_path( PocketOSAppContext& c ) {
    const uint16_t shadow = c.rgb565( 24, 54, 35 );
    const uint16_t edge = c.rgb565( 133, 86, 43 );
    const uint16_t trail = c.rgb565( 205, 147, 70 );
    const uint16_t light = c.rgb565( 238, 185, 99 );

    for ( int segment = 0; segment < 8; ++segment ) {
        float ax, ay, bx, by;
        gg_path_point( c, segment / 8.0f, ax, ay );
        gg_path_point( c, ( segment + 1 ) / 8.0f, bx, by );

        const float dx = bx - ax;
        const float dy = by - ay;
        const float length = sqrtf( dx * dx + dy * dy );
        const float nx = length > 0.1f ? -dy / length : 0.0f;
        const float ny = length > 0.1f ? dx / length : 1.0f;

        for ( int offset = -16; offset <= 16; ++offset ) {
            const int ox = static_cast<int>( nx * offset );
            const int oy = static_cast<int>( ny * offset ) + 3;

            c.line( static_cast<int>( ax ) + ox, static_cast<int>( ay ) + oy, static_cast<int>( bx ) + ox,
                static_cast<int>( by ) + oy, shadow );
        }

        for ( int offset = -12; offset <= 12; ++offset ) {
            const int ox = static_cast<int>( nx * offset );
            const int oy = static_cast<int>( ny * offset );

            c.line( static_cast<int>( ax ) + ox, static_cast<int>( ay ) + oy, static_cast<int>( bx ) + ox,
                static_cast<int>( by ) + oy, offset < -9 || offset > 9 ? edge : trail );
        }

        c.fill_circle( static_cast<int>( bx ), static_cast<int>( by ) + 3, 16, shadow );
        c.fill_circle( static_cast<int>( bx ), static_cast<int>( by ), 12, trail );
    }

    for ( int stone = 1; stone < 25; ++stone ) {
        float x, y;
        gg_path_point( c, stone / 25.0f, x, y );

        const int side = stone % 2 ? -6 : 6;
        c.fill_circle( static_cast<int>( x ), static_cast<int>( y ) + side, stone % 3 ? 2 : 3,
            stone % 3 ? edge : light );
    }
}

static void gg_draw_sanctuary( PocketOSAppContext& c, uint32_t now ) {
    if ( !c.animations_enabled() ) now = 0;

    float x, y;
    gg_path_point( c, 0.91f, x, y );

    const float breath = 1.0f + sinf( now * 0.0045f ) * 0.045f;
    const int size = static_cast<int>( 62.0f * breath );

    c.fill_circle( static_cast<int>( x ), static_cast<int>( y ) + 7, 27, c.rgb565( 20, 57, 38 ) );
    c.circle( static_cast<int>( x ), static_cast<int>( y ), 34, c.rgb565( 72, 230, 195 ) );
    c.circle( static_cast<int>( x ), static_cast<int>( y ),
        38 + static_cast<int>( sinf( now * 0.006f ) * 2.0f ), c.rgb565( 181, 244, 171 ) );
    c.draw_sprite( GG_SANCTUARY_IMAGE, static_cast<int>( x ) - size / 2, static_cast<int>( y ) - size / 2,
        size, size, groveguard_visuals::ALPHA_KEY );
}

static const PocketOSImage& gg_tower_image( uint8_t type ) {
    return type == 0 ? GG_SUN_IMAGE : ( type == 1 ? GG_SPORE_IMAGE : GG_ACORN_IMAGE );
}

static void gg_draw_tower( PocketOSAppContext& c, const GGTower& tower, int index, uint32_t now ) {
    const int x = static_cast<int>( tower.x );
    const int y = static_cast<int>( tower.y );

    if ( GG_SELECTED_TOWER == index ) {
        c.circle( x, y, static_cast<int>( gg_tower_range( tower ) ), c.rgb565( 105, 238, 197 ) );
        c.circle( x, y, static_cast<int>( gg_tower_range( tower ) ) - 2, c.rgb565( 215, 252, 193 ) );
    }

    static constexpr int WIDTHS[3] = { 46, 45, 53 };
    static constexpr int HEIGHTS[3] = { 46, 45, 46 };
    const bool animate = c.animations_enabled();
    const float pop = animate ? 0.58f + 0.42f * tower.appear : 1.0f;
    const float level_scale = 1.0f + ( tower.level - 1 ) * 0.055f;
    const float bob = animate ? sinf( now * 0.0052f + index * 1.7f ) * 1.5f : 0.0f;
    const float kick = animate && tower.recoil > 0.0f ? tower.recoil * 25.0f : 0.0f;
    const int width = static_cast<int>( WIDTHS[tower.type] * pop * level_scale );
    const int height = static_cast<int>( HEIGHTS[tower.type] * pop * level_scale );

    c.fill_rect( x - width / 3, y + 10, width * 2 / 3, 8, 4, c.rgb565( 18, 54, 35 ) );

    const int rotation =
        static_cast<int>( animate ? sinf( now * 0.0037f + index ) * 2.0f - kick * 0.18f : 0.0f );
    c.draw_sprite( gg_tower_image( tower.type ), x - width / 2 - static_cast<int>( kick ),
        y - height / 2 + static_cast<int>( bob ), width, height, groveguard_visuals::ALPHA_KEY, false, false,
        rotation );

    for ( int level = 0; level < tower.level; ++level )
        c.fill_circle( x - 7 + level * 7, y + 19, 3, c.rgb565( 255, 226, 102 ) );
}

static void gg_draw_enemy( PocketOSAppContext& c, const GGEnemy& enemy, uint32_t now ) {
    float fx, fy;
    gg_path_point( c, enemy.progress, fx, fy );

    const int x = static_cast<int>( fx );
    const bool animate = c.animations_enabled();
    const int y = static_cast<int>( fy + ( animate ? sinf( now * 0.009f + enemy.serial ) * 2.0f : 0.0f ) );
    const float pop = animate ? 0.45f + 0.55f * enemy.appear : 1.0f;
    const int width = static_cast<int>( ( enemy.kind == 2 ? 72 : ( enemy.kind == 1 ? 50 : 39 ) ) * pop );
    const int height = static_cast<int>( ( enemy.kind == 2 ? 56 : ( enemy.kind == 1 ? 45 : 35 ) ) * pop );

    c.fill_rect(
        x - width / 3, y + height / 4, width * 2 / 3, enemy.kind == 2 ? 10 : 7, 5, c.rgb565( 45, 44, 28 ) );

    const int rotation = static_cast<int>(
        animate ? sinf( now * 0.012f + enemy.serial * 0.8f ) * ( enemy.kind == 2 ? 2.0f : 5.0f ) : 0.0f );
    c.draw_sprite( enemy.kind == 2 ? GG_STAG_IMAGE : GG_BEETLE_IMAGE, x - width / 2, y - height / 2, width,
        height, groveguard_visuals::ALPHA_KEY, false, false, rotation );

    if ( enemy.slow_time > 0.0f ) {
        for ( int mote = 0; mote < 3; ++mote ) {
            const float angle = ( animate ? now : 0 ) * 0.006f + mote * 2.094f + enemy.serial;
            c.fill_circle( x + static_cast<int>( cosf( angle ) * width * 0.42f ),
                y + static_cast<int>( sinf( angle ) * height * 0.42f ), 2, c.rgb565( 102, 248, 230 ) );
        }
    }

    if ( enemy.hit_flash > 0.0f ) {
        c.circle( x, y, width / 2 + 3, c.rgb565( 255, 247, 196 ) );
        c.fill_circle( x + width / 3, y - height / 3, 3, c.rgb565( 255, 255, 224 ) );
    }

    const int bar_width = width;
    c.fill_rect( x - width / 2 - 1, y - height / 2 - 10, bar_width + 2, 7, 3, c.rgb565( 24, 37, 28 ) );
    c.fill_rect( x - width / 2, y - height / 2 - 9,
        static_cast<int>( bar_width * gg_max( 0.0f, enemy.hp ) / enemy.max_hp ), 5, 2,
        enemy.kind == 2 ? c.rgb565( 255, 173, 66 ) : c.rgb565( 112, 235, 135 ) );
}

static void gg_draw_hud( PocketOSAppContext& c, uint32_t now ) {
    const int hud = gg_hud_height( c );
    c.fill_rect( 0, 0, c.width(), hud, 0, c.rgb565( 8, 31, 27 ) );
    c.fill_rect( 0, hud - 3, c.width(), 3, 0, c.rgb565( 87, 177, 105 ) );
    c.fill_rect( 7, 5, 59, hud - 11, 12, c.rgb565( 22, 66, 48 ) );
    c.fill_circle( 20, hud / 2, 9, c.rgb565( 255, 211, 77 ) );
    c.fill_triangle( 20, hud / 2 + 7, 13, hud / 2 - 2, 22, hud / 2 - 12, c.rgb565( 255, 245, 166 ) );

    char value[32];
    snprintf( value, sizeof( value ), "%d", GG_LIVES );
    c.text( 35, ( hud - c.text_height( PocketOSTextSize::Small ) ) / 2, PocketOSTextSize::Small,
        c.rgb565( 245, 250, 226 ), value );
    c.fill_rect( 72, 5, 82, hud - 11, 12, c.rgb565( 22, 66, 48 ) );
    c.fill_circle( 85, hud / 2, 8, c.rgb565( 103, 239, 206 ) );
    snprintf( value, sizeof( value ), "%d", GG_CREDITS );
    c.text( 98, ( hud - c.text_height( PocketOSTextSize::Small ) ) / 2, PocketOSTextSize::Small,
        c.rgb565( 245, 250, 226 ), value );
    snprintf( value, sizeof( value ), "WAVE %d/%d", GG_WAVE, GG_FINAL_WAVE );

    const int wave_width = c.text_width( value, PocketOSTextSize::Small ) + 22;
    c.fill_rect( c.width() - wave_width - 7, 5, wave_width, hud - 11, 12,
        GG_WAVE == GG_FINAL_WAVE ? c.rgb565( 105, 55, 36 ) : c.rgb565( 22, 66, 48 ) );
    c.text( c.width() - c.text_width( value, PocketOSTextSize::Small ) - 18,
        ( hud - c.text_height( PocketOSTextSize::Small ) ) / 2, PocketOSTextSize::Small,
        c.rgb565( 245, 250, 226 ), value );

    if ( GG_MESSAGE[0] && !gg_due( now, GG_MESSAGE_UNTIL ) ) {
        const int width = c.text_width( GG_MESSAGE, PocketOSTextSize::Small ) + 22;
        c.fill_rect( ( c.width() - width ) / 2, hud + 6, width, 25, 12, c.rgb565( 18, 55, 44 ) );
        c.text( ( c.width() - c.text_width( GG_MESSAGE, PocketOSTextSize::Small ) ) / 2, hud + 10,
            PocketOSTextSize::Small, c.rgb565( 255, 240, 157 ), GG_MESSAGE );
    }
}

static void gg_draw_dock( PocketOSAppContext& c, uint32_t now ) {
    const int dock = gg_dock_height( c );
    const int top = c.height() - dock;
    const int card_width = c.width() / 4;
    static constexpr const char* NAMES[3] = { "SUN", "SPORE", "ACORN" };

    c.fill_rect( 0, top, c.width(), dock, 0, c.rgb565( 7, 29, 25 ) );
    c.fill_rect( 0, top, c.width(), 2, 0, c.rgb565( 80, 164, 96 ) );

    for ( int type = 0; type < 3; ++type ) {
        const int x = type * card_width + 4;
        const bool selected = GG_SELECTED_TYPE == type && GG_SELECTED_TOWER < 0;

        c.fill_rect( x + 2, top + 7, card_width - 8, dock - 10, 11, c.rgb565( 3, 20, 17 ) );
        c.fill_rect( x, top + 5, card_width - 8, dock - 10, 11,
            selected ? c.rgb565( 55, 124, 78 ) : c.rgb565( 19, 58, 43 ) );
        if ( selected ) c.fill_rect( x + 8, top + 5, card_width - 24, 3, 1, c.rgb565( 145, 244, 157 ) );

        char label[24];
        snprintf( label, sizeof( label ), "%s %d", NAMES[type], gg_tower_cost( type ) );

        const uint16_t color =
            GG_CREDITS >= gg_tower_cost( type ) ? c.rgb565( 246, 246, 214 ) : c.rgb565( 124, 142, 125 );
        const int icon_size = c.width() < 500 ? 27 : 34;

        c.draw_sprite( gg_tower_image( static_cast<uint8_t>( type ) ), x + 4, top + ( dock - icon_size ) / 2,
            icon_size, icon_size, groveguard_visuals::ALPHA_KEY );
        c.text( x + icon_size + 7, top + ( dock - c.text_height( PocketOSTextSize::Small ) ) / 2,
            PocketOSTextSize::Small, color, label );
    }

    const int call_x = card_width * 3 + 4;
    const int pulse = c.animations_enabled() && !GG_WAVE_ACTIVE
        ? static_cast<int>( ( sinf( now * 0.007f ) + 1.0f ) * 8.0f )
        : 0;

    c.fill_rect( call_x + 2, top + 7, card_width - 8, dock - 10, 11, c.rgb565( 3, 20, 17 ) );
    c.fill_rect( call_x, top + 5, card_width - 8, dock - 10, 11,
        GG_WAVE_ACTIVE ? c.rgb565( 35, 61, 52 ) : c.rgb565( 205 + pulse, 105 + pulse, 37 ) );

    char call[24];

    if ( GG_WAVE_ACTIVE ) {
        snprintf( call, sizeof( call ), "%d LEFT", GG_TO_SPAWN + gg_alive_enemies() );
    } else if ( GG_WAVE >= GG_FINAL_WAVE ) {
        snprintf( call, sizeof( call ), "FINAL" );
    } else {
        const int seconds =
            gg_due( now, GG_NEXT_WAVE_MS ) ? 0 : static_cast<int>( ( GG_NEXT_WAVE_MS - now + 999 ) / 1000 );
        snprintf( call, sizeof( call ), "CALL %d", seconds );
    }

    c.text( call_x + ( card_width - 8 - c.text_width( call, PocketOSTextSize::Small ) ) / 2,
        top + ( dock - c.text_height( PocketOSTextSize::Small ) ) / 2, PocketOSTextSize::Small,
        c.rgb565( 255, 248, 219 ), call );
}

static void gg_draw_game( PocketOSAppContext& c, uint32_t now ) {
    c.draw_image_scaled( GG_FIELD_IMAGE, 0, 0, c.width(), c.height() );

    const int field_top = gg_hud_height( c );
    const int field_bottom = c.height() - gg_dock_height( c );
    const int field_width = c.width() > 48 ? c.width() - 48 : 1;

    for ( int mote = 0; mote < 9; ++mote ) {
        const float phase =
            ( c.animations_enabled() ? now : 0 ) * ( 0.0007f + mote * 0.00003f ) + mote * 2.31f;
        const int x = 24 + ( mote * 83 % field_width ) + static_cast<int>( sinf( phase ) * 10.0f );
        const int y = field_top + 14 + ( mote * 47 % ( field_bottom - field_top - 28 ) ) +
            static_cast<int>( cosf( phase * 1.7f ) * 7.0f );

        c.fill_circle( x, y, 4, c.rgb565( 40, 111, 82 ) );
        c.fill_circle( x, y, 1 + ( mote % 2 ), c.rgb565( 140, 255, 211 ) );
    }

    gg_draw_path( c );
    gg_draw_sanctuary( c, now );

    for ( int index = 0; index < GG_MAX_TOWERS; ++index )
        if ( GG_TOWERS[index].active ) gg_draw_tower( c, GG_TOWERS[index], index, now );

    for ( const auto& enemy : GG_ENEMIES )
        if ( enemy.active ) gg_draw_enemy( c, enemy, now );

    for ( const auto& projectile : GG_PROJECTILES ) {
        if ( !projectile.active ) continue;

        const uint16_t color = projectile.type == 0
            ? c.rgb565( 255, 230, 83 )
            : ( projectile.type == 1 ? c.rgb565( 91, 246, 220 ) : c.rgb565( 255, 143, 55 ) );
        const int radius = projectile.type == 2 ? 5 : 3;

        c.line( static_cast<int>( projectile.previous_x ), static_cast<int>( projectile.previous_y ),
            static_cast<int>( projectile.x ), static_cast<int>( projectile.y ), color );
        c.fill_circle( static_cast<int>( projectile.x ), static_cast<int>( projectile.y ), radius, color );
        c.fill_circle( static_cast<int>( projectile.x ), static_cast<int>( projectile.y ), 1,
            c.rgb565( 255, 255, 224 ) );
    }

    for ( const auto& particle : GG_PARTICLES )
        if ( particle.active )
            c.fill_circle( static_cast<int>( particle.x ), static_cast<int>( particle.y ),
                particle.life > 0.35f ? 2 : 1, particle.color );

    if ( GG_SELECTED_TOWER < 0 && c.service_bool( "INPUT", "touching", false ) ) {
        const int touch_x = c.service_int( "INPUT", "x", -1 );
        const int touch_y = c.service_int( "INPUT", "y", -1 );

        if ( touch_y > field_top && touch_y < field_bottom ) {
            const bool valid = gg_valid_placement( c, touch_x, touch_y );
            GGTower ghost;

            ghost.active = true;
            ghost.x = static_cast<float>( touch_x );
            ghost.y = static_cast<float>( touch_y );
            ghost.appear = 1.0f;
            ghost.type = static_cast<uint8_t>( GG_SELECTED_TYPE );
            c.circle( touch_x, touch_y, static_cast<int>( gg_tower_range( ghost ) ),
                valid ? c.rgb565( 143, 244, 163 ) : c.rgb565( 255, 104, 79 ) );
            gg_draw_tower( c, ghost, -1, now );
        }
    }

    gg_draw_hud( c, now );
    gg_draw_dock( c, now );
}

static void gg_draw_title( PocketOSAppContext& c, uint32_t now ) {
    if ( !c.animations_enabled() ) now = 0;
    c.draw_image_scaled( GG_KEY_ART, 0, 0, c.width(), c.height() );

    const int button_width = gg_min( 250.0f, c.width() - 40.0f );
    const int button_x = ( c.width() - button_width ) / 2;
    const int button_y = c.height() - 58 + static_cast<int>( sinf( now * 0.005f ) * 2.0f );

    c.fill_rect( button_x + 3, button_y + 4, button_width, 42, 21, c.rgb565( 19, 48, 35 ) );
    c.fill_rect( button_x, button_y, button_width, 42, 21, c.rgb565( 239, 145, 52 ) );

    const char* label = "TAP TO DEFEND";
    c.text( ( c.width() - c.text_width( label, PocketOSTextSize::Small ) ) / 2, button_y + 11,
        PocketOSTextSize::Small, c.rgb565( 255, 251, 222 ), label );

    for ( int mote = 0; mote < 6; ++mote ) {
        const float phase = now * 0.0012f + mote * 1.73f;
        c.fill_circle( static_cast<int>( c.width() * ( 0.12f + mote * 0.15f ) + sinf( phase ) * 9.0f ),
            static_cast<int>( c.height() * 0.68f + cosf( phase * 1.3f ) * 20.0f ), 2,
            c.rgb565( 122, 255, 213 ) );
    }
}

static void gg_draw_ending( PocketOSAppContext& c, uint32_t now ) {
    gg_draw_game( c, now );

    const int width = c.width() - 54;
    const int height = 150;
    const int x = 27;
    const int y = ( c.height() - height ) / 2;

    c.fill_rect( x, y, width, height, 22, c.rgb565( 13, 45, 37 ) );

    const bool won = GG_PHASE == GGPhase::Victory;
    c.center_text( won ? "GROVE SAVED!" : "SEED DIMMED", y + 20, PocketOSTextSize::Normal,
        won ? c.rgb565( 126, 246, 180 ) : c.rgb565( 255, 135, 96 ) );

    char score[48];
    snprintf( score, sizeof( score ), "%d pests cleared  -  wave %d", GG_KILLS, GG_WAVE );
    c.center_text( score, y + 66, PocketOSTextSize::Small, c.rgb565( 224, 235, 207 ) );
    c.center_text( "TAP TO PLAY AGAIN", y + 107, PocketOSTextSize::Small, c.rgb565( 255, 226, 125 ) );
}

static void gg_update( PocketOSAppContext& c ) {
    const uint32_t now = c.millis();
    float dt = static_cast<float>( now - GG_LAST_MS ) / 1000.0f;

    if ( dt > 0.05f ) dt = 0.05f;
    GG_LAST_MS = now;

    if ( GG_PHASE == GGPhase::Title ) {
        gg_draw_title( c, now );
    } else {
        if ( GG_PHASE == GGPhase::Playing ) gg_simulate( c, dt, now );
        if ( GG_PHASE == GGPhase::Playing )
            gg_draw_game( c, now );
        else
            gg_draw_ending( c, now );
    }

    c.invalidate();
}

static int gg_tower_at( int x, int y ) {
    for ( int index = 0; index < GG_MAX_TOWERS; ++index ) {
        if ( GG_TOWERS[index].active &&
            gg_distance_squared( GG_TOWERS[index].x, GG_TOWERS[index].y, static_cast<float>( x ),
                static_cast<float>( y ) ) < 21.0f * 21.0f )
            return index;
    }
    return -1;
}

static bool gg_place_tower( PocketOSAppContext& c, int x, int y, uint32_t now ) {
    const int cost = gg_tower_cost( GG_SELECTED_TYPE );

    if ( GG_CREDITS < cost ) {
        gg_message( "NEED MORE DEWDROPS", now );
        c.beep( 190, 30 );
        return true;
    }

    if ( !gg_valid_placement( c, x, y ) ) {
        gg_message( "KEEP THE TRAIL CLEAR", now );
        c.beep( 210, 24 );
        return true;
    }

    for ( int index = 0; index < GG_MAX_TOWERS; ++index ) {
        auto& tower = GG_TOWERS[index];
        if ( tower.active ) continue;
        tower.active = true;
        tower.x = static_cast<float>( x );
        tower.y = static_cast<float>( y );
        tower.type = static_cast<uint8_t>( GG_SELECTED_TYPE );
        tower.level = 1;
        tower.cooldown = 0.15f;
        GG_CREDITS -= cost;
        GG_SELECTED_TOWER = index;
        gg_emit( tower.x, tower.y, c.rgb565( 151, 246, 161 ), 10 );
        c.beep( 680 + GG_SELECTED_TYPE * 90, 38 );
        return true;
    }

    gg_message( "THE GROVE IS FULL", now );
    return true;
}

static bool gg_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    if ( event.type != PocketOSEventType::Tap ) return false;

    const uint32_t now = c.millis();

    if ( GG_PHASE == GGPhase::Title ) {
        gg_reset( c );
        return true;
    }

    if ( GG_PHASE == GGPhase::Defeat || GG_PHASE == GGPhase::Victory ) {
        gg_reset( c );
        return true;
    }

    const int dock_top = c.height() - gg_dock_height( c );

    if ( event.y >= dock_top ) {
        const int card = event.x * 4 / c.width();

        if ( card >= 0 && card < 3 ) {
            GG_SELECTED_TYPE = card;
            GG_SELECTED_TOWER = -1;
            c.beep( 440 + card * 90, 18 );
        } else if ( card == 3 && !GG_WAVE_ACTIVE && GG_WAVE < GG_FINAL_WAVE ) {
            gg_begin_wave( c, now );
        }

        return true;
    }

    const int tower_index = gg_tower_at( event.x, event.y );

    if ( tower_index >= 0 ) {
        auto& tower = GG_TOWERS[tower_index];
        GG_SELECTED_TOWER = tower_index;

        const int cost = 65 + tower.level * 45;

        if ( tower.level < 3 && GG_CREDITS >= cost ) {
            GG_CREDITS -= cost;
            ++tower.level;
            gg_message( "DEFENDER BLOOMED!", now );
            gg_emit( tower.x, tower.y, c.rgb565( 255, 235, 118 ), 12 );
            c.beep( 880, 44 );
        } else if ( tower.level >= 3 ) {
            gg_message( "FULLY BLOOMED", now );
        } else {
            gg_message( "MORE DEWDROPS TO BLOOM", now );
        }

        return true;
    }

    GG_SELECTED_TOWER = -1;
    return gg_place_tower( c, event.x, event.y, now );
}

} // namespace


PocketOSApp pocket_os_groveguard_app() {
    return pocketos_app::make_descriptor( "GROVEGUARD", "Touch-first botanical tower defense", GG_ICON,
        gg_init, gg_update, gg_exit, gg_event, nullptr, 0, nullptr, 0, GROVEGUARD_ACCENT, true, true );
}
#endif
