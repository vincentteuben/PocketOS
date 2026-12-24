//
//  ####   ###   #### #   # ##### #####  #### #   # ####  #####
//  #   # #   # #     #  #  #       #   #     #   # #   # #
//  ####  #   # #     ###   ####    #   #     #   # ####  ####
//  #     #   # #     #  #  #       #   #     #   # #   # #
//  #      ###   #### #   # #####   #    ####  ###  ####  #####
//
//  PocketOS - pocket cube
//

// Includes
#include "apps/app_support.h"
#include "apps/pocket_cube/runtime.h"

#if POCKET_OS_APP_POCKETCUBE

namespace {
using namespace pocketos_app;


#include "settings.h"

// ============================================================================
// PocketCube -- compact first-person voxel world
// ============================================================================
// The renderer is a true 3D voxel DDA ray caster. It renders into a small
// application-owned RGB565 surface and asks PocketOS Graphics to scale that
// surface to the device. There are no triangles, z-buffer, heap allocations,
// SDL calls or platform dependencies in this application.
// ============================================================================

constexpr uint16_t POCKETCUBE_ACCENT = 0x5E49;
constexpr int PC_WORLD_X = 48;
constexpr int PC_WORLD_Y = 24;
constexpr int PC_WORLD_Z = 48;
constexpr int PC_WORLD_CELLS = PC_WORLD_X * PC_WORLD_Y * PC_WORLD_Z;
constexpr int PC_RENDER_W = POCKETCUBE_RENDER_WIDTH;
constexpr int PC_RENDER_H = POCKETCUBE_RENDER_HEIGHT;
constexpr float PC_PLAYER_RADIUS = 0.28f;
constexpr float PC_PLAYER_HEIGHT = 1.76f;
constexpr float PC_EYE_HEIGHT = 1.55f;
constexpr uint32_t PC_SAVE_MAGIC = 0x50435542u; // "PCUB"
constexpr uint16_t PC_SAVE_VERSION = 1;

static_assert( PC_WORLD_CELLS < 65536, "PocketCube save header uses a 16-bit world size" );
static_assert( PC_RENDER_W > 0 && PC_RENDER_H > 0, "PocketCube render dimensions must be positive" );

enum PocketCubeBlock : uint8_t {
    PC_AIR = 0,
    PC_GRASS,
    PC_DIRT,
    PC_STONE,
    PC_SAND,
    PC_WOOD,
    PC_LEAVES,
    PC_BRICK,
    PC_BEDROCK
};

struct PocketCubeVec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct PocketCubeRayHit {
    bool hit = false;
    int x = 0, y = 0, z = 0;
    int previous_x = 0, previous_y = 0, previous_z = 0;
    int normal_x = 0, normal_y = 0, normal_z = 0;
    uint8_t block = PC_AIR;
    float distance = 0.0f;
    float u = 0.0f, v = 0.0f;
};

struct PocketCubeSave {
    uint32_t magic = 0;
    uint16_t version = 0;
    uint16_t world_bytes = 0;
    uint32_t seed = 0;
    float player_x = 0.0f;
    float player_y = 0.0f;
    float player_z = 0.0f;
    float yaw = 0.0f;
    float pitch = 0.0f;
    uint32_t blocks_changed = 0;
    uint8_t selected = 0;
    uint8_t reserved[3] = {};
    uint32_t checksum = 0;
    uint8_t blocks[PC_WORLD_CELLS] = {};
};

struct PocketCubeRuntime {
    PocketCubeSave save;
    uint16_t frame[PC_RENDER_W * PC_RENDER_H] = {};
    PocketCubeRayHit target;
    float vertical_velocity = 0.0f;
    float touch_move_x = 0.0f;
    float touch_move_y = 0.0f;
    float touch_look_x = 0.0f;
    float touch_look_y = 0.0f;
    int touch_zone = 0;
    int touch_origin_x = 0;
    int touch_origin_y = 0;
    uint32_t last_ms = 0;
    uint32_t render_us = 0;
    uint32_t rays = 0;
    uint32_t last_look_sequence = 0;
    uint32_t last_jump_count = 0;
    uint32_t last_primary_count = 0;
    uint32_t last_secondary_count = 0;
    uint32_t last_reset_count = 0;
    uint32_t last_select_count = 0;
    PocketOSCoreMode old_core_mode = PocketOSCoreMode::SleepyCore;
    int old_target_fps = 50;
    bool grounded = false;
    bool dirty = false;
};

static PocketCubeRuntime PC;

// Keep the destination untyped so GCC does not reject an intentional bytewise
// reset of these C-style aggregate state blocks.
static void pc_zero_storage( void* destination, size_t bytes ) {
    memset( destination, 0, bytes );
}

static PocketOSSurface PC_FRAME_SURFACE = { PocketOSSurfaceFormat::RGB565,
    static_cast<uint16_t>( PC_RENDER_W ), static_cast<uint16_t>( PC_RENDER_H ), sizeof( PC.frame ),
    PC.frame };
static const PocketOSImage PC_FRAME_IMAGE = { PocketOSImageType::RGB565, &PC_FRAME_SURFACE };

// Compact isometric cube for the launcher, scaled to PocketOS's standard
// 32x32 app-icon contract from the original PocketCube 16x16 artwork.
static const uint8_t PC_ICON_BITS[128] = { 0x00, 0x03, 0xC0, 0x00, 0x00, 0x03, 0xC0, 0x00, 0x00, 0x3C, 0x3C,
    0x00, 0x00, 0x3C, 0x3C, 0x00, 0x03, 0xC0, 0x03, 0xC0, 0x03, 0xC0, 0x03, 0xC0, 0x3C, 0x00, 0x00, 0x3C,
    0x3C, 0x00, 0x00, 0x3C, 0xC0, 0x00, 0x00, 0x03, 0xC0, 0x00, 0x00, 0x03, 0xC0, 0x00, 0x00, 0x03, 0xC0,
    0x00, 0x00, 0x03, 0xC0, 0x00, 0x00, 0x03, 0xC0, 0x00, 0x00, 0x03, 0xC0, 0x03, 0xC0, 0x03, 0xC0, 0x03,
    0xC0, 0x03, 0xC0, 0x03, 0xC0, 0x03, 0xC0, 0x03, 0xC0, 0x03, 0xC0, 0x03, 0xC0, 0x03, 0xC0, 0x03, 0xC0,
    0x03, 0xC0, 0x03, 0xC0, 0x03, 0xC0, 0x03, 0xC0, 0x03, 0xC0, 0x00, 0x00, 0x03, 0xC0, 0x00, 0x00, 0x03,
    0xC0, 0x00, 0x00, 0x03, 0xC0, 0x00, 0x00, 0x03, 0x3C, 0x00, 0x00, 0x3C, 0x3C, 0x00, 0x00, 0x3C, 0x03,
    0xC0, 0x03, 0xC0, 0x03, 0xC0, 0x03, 0xC0, 0x00, 0x3C, 0x3C, 0x00, 0x00, 0x3C, 0x3C, 0x00 };
static const PocketOSSurface PC_ICON_SURFACE = {
    PocketOSSurfaceFormat::Mask1Bpp, 32, 32, sizeof( PC_ICON_BITS ), PC_ICON_BITS };
static const PocketOSImage PC_ICON = { PocketOSImageType::Mask, &PC_ICON_SURFACE };

static int pc_clamp_int( int value, int low, int high ) {
    return value < low ? low : ( value > high ? high : value );
}

static float pc_clamp_float( float value, float low, float high ) {
    return value < low ? low : ( value > high ? high : value );
}

static float pc_abs( float value ) {
    return value < 0.0f ? -value : value;
}

static int pc_index( int x, int y, int z ) {
    return x + z * PC_WORLD_X + y * PC_WORLD_X * PC_WORLD_Z;
}

static bool pc_inside( int x, int y, int z ) {
    return x >= 0 && x < PC_WORLD_X && y >= 0 && y < PC_WORLD_Y && z >= 0 && z < PC_WORLD_Z;
}

static uint8_t pc_block( int x, int y, int z ) {
    return pc_inside( x, y, z ) ? PC.save.blocks[pc_index( x, y, z )] : static_cast<uint8_t>( PC_AIR );
}

static void pc_set_block( int x, int y, int z, uint8_t block ) {
    if ( pc_inside( x, y, z ) ) PC.save.blocks[pc_index( x, y, z )] = block;
}

static uint32_t pc_hash( int x, int y, int z ) {
    uint32_t h = static_cast<uint32_t>( x ) * 0x8da6b343u;
    h ^= static_cast<uint32_t>( y ) * 0xd8163841u;
    h ^= static_cast<uint32_t>( z ) * 0xcb1ab31fu;
    h ^= PC.save.seed;
    h ^= h >> 13;
    h *= 0x85ebca6bu;
    h ^= h >> 16;
    return h;
}

static int pc_surface_height( int x, int z ) {
    if ( x < 0 || x >= PC_WORLD_X || z < 0 || z >= PC_WORLD_Z ) return 0;

    for ( int y = PC_WORLD_Y - 1; y >= 0; --y ) {
        const uint8_t block = pc_block( x, y, z );
        if ( block != PC_AIR && block != PC_LEAVES && block != PC_WOOD ) return y;
    }

    return 0;
}

static uint32_t pc_world_checksum( const PocketCubeSave& save ) {
    uint32_t hash = 2166136261u ^ save.seed;

    for ( int i = 0; i < PC_WORLD_CELLS; ++i ) {
        hash ^= save.blocks[i];
        hash *= 16777619u;
    }

    return hash;
}

static void pc_add_tree( int x, int ground_y, int z ) {
    if ( x < 3 || x >= PC_WORLD_X - 3 || z < 3 || z >= PC_WORLD_Z - 3 || ground_y < 5 ||
        ground_y + 6 >= PC_WORLD_Y )
        return;

    const int trunk_height = 3 + static_cast<int>( pc_hash( x, ground_y, z ) & 1u );

    for ( int y = 1; y <= trunk_height; ++y ) {
        pc_set_block( x, ground_y + y, z, PC_WOOD );
    }

    const int crown_y = ground_y + trunk_height;

    for ( int dy = -1; dy <= 2; ++dy ) {
        const int radius = dy == 2 ? 1 : 2;
        for ( int dz = -radius; dz <= radius; ++dz ) {
            for ( int dx = -radius; dx <= radius; ++dx ) {
                if ( pc_abs( static_cast<float>( dx ) ) + pc_abs( static_cast<float>( dz ) ) > radius * 1.7f )
                    continue;
                if ( pc_block( x + dx, crown_y + dy, z + dz ) == PC_AIR ) {
                    pc_set_block( x + dx, crown_y + dy, z + dz, PC_LEAVES );
                }
            }
        }
    }
}

static void pc_generate_world( uint32_t seed ) {
    // Do not assign a value-initialized PocketCubeSave here. Xtensa GCC may
    // materialize that 55 KiB object on Arduino's small loopTask stack before
    // copying it, which trips the stack canary on the ESP32-S3.
    pc_zero_storage( &PC.save, sizeof( PC.save ) );
    PC.save.magic = PC_SAVE_MAGIC;
    PC.save.version = PC_SAVE_VERSION;
    PC.save.world_bytes = static_cast<uint16_t>( PC_WORLD_CELLS );
    PC.save.seed = seed;

    for ( int z = 0; z < PC_WORLD_Z; ++z ) {
        for ( int x = 0; x < PC_WORLD_X; ++x ) {
            const float waves = sinf( ( x + 3 ) * 0.27f ) * 1.55f + cosf( ( z - 5 ) * 0.23f ) * 1.35f +
                sinf( ( x + z ) * 0.115f ) * 1.1f;
            const int edge = pc_clamp_int( ( pc_abs( x - PC_WORLD_X * 0.5f ) > 19.0f ? 1 : 0 ) +
                    ( pc_abs( z - PC_WORLD_Z * 0.5f ) > 19.0f ? 1 : 0 ),
                0, 2 );
            const int top = pc_clamp_int( 7 + static_cast<int>( waves ) - edge, 3, 11 );
            const bool beach = top <= 5;

            for ( int y = 0; y <= top; ++y ) {
                uint8_t block = PC_STONE;

                if ( y == 0 )
                    block = PC_BEDROCK;
                else if ( beach && y >= top - 2 )
                    block = PC_SAND;
                else if ( y == top )
                    block = PC_GRASS;
                else if ( y >= top - 2 )
                    block = PC_DIRT;

                pc_set_block( x, y, z, block );
            }
        }
    }

    for ( int z = 3; z < PC_WORLD_Z - 3; ++z ) {
        for ( int x = 3; x < PC_WORLD_X - 3; ++x ) {
            const int top = pc_surface_height( x, z );
            if ( pc_block( x, top, z ) == PC_GRASS && pc_hash( x, top, z ) % 109u == 0u &&
                ( pc_abs( x - 24.0f ) > 5.0f || pc_abs( z - 24.0f ) > 5.0f ) ) {
                pc_add_tree( x, top, z );
            }
        }
    }

    // A tiny brick ruin makes the initial view immediately communicate scale.
    const int ruin_x = 29;
    const int ruin_z = 29;
    const int ruin_y = pc_surface_height( ruin_x, ruin_z ) + 1;

    for ( int y = 0; y < 5; ++y ) {
        pc_set_block( ruin_x, ruin_y + y, ruin_z, PC_BRICK );
        pc_set_block( ruin_x + 4, ruin_y + y, ruin_z, PC_BRICK );
        pc_set_block( ruin_x, ruin_y + y, ruin_z + 4, PC_BRICK );
        pc_set_block( ruin_x + 4, ruin_y + y, ruin_z + 4, PC_BRICK );
    }

    for ( int x = ruin_x; x <= ruin_x + 4; ++x ) {
        pc_set_block( x, ruin_y + 4, ruin_z, PC_BRICK );
        pc_set_block( x, ruin_y + 4, ruin_z + 4, PC_BRICK );
    }

    const int spawn_x = PC_WORLD_X / 2;
    const int spawn_z = PC_WORLD_Z / 2;
    const int spawn_y = pc_surface_height( spawn_x, spawn_z ) + 1;

    for ( int y = spawn_y; y < spawn_y + 3; ++y ) {
        pc_set_block( spawn_x, y, spawn_z, PC_AIR );
    }

    PC.save.player_x = spawn_x + 0.5f;
    PC.save.player_y = spawn_y + 0.01f;
    PC.save.player_z = spawn_z + 0.5f;
    PC.save.yaw = 0.72f;
    PC.save.pitch = -0.12f;
    PC.save.selected = 0;
    PC.save.checksum = pc_world_checksum( PC.save );
    PC.dirty = true;
}

static bool pc_save_valid( const PocketCubeSave& save, size_t bytes ) {
    return bytes == sizeof( PocketCubeSave ) && save.magic == PC_SAVE_MAGIC &&
        save.version == PC_SAVE_VERSION && save.world_bytes == PC_WORLD_CELLS && save.selected < 6 &&
        save.player_x > 1.0f && save.player_x < PC_WORLD_X - 1.0f && save.player_y > 1.0f &&
        save.player_y < PC_WORLD_Y - 2.0f && save.player_z > 1.0f && save.player_z < PC_WORLD_Z - 1.0f &&
        save.checksum == pc_world_checksum( save );
}

static void pc_save_world( PocketOSAppContext& c ) {
    if ( !PC.dirty ) return;
    PC.save.checksum = pc_world_checksum( PC.save );

    if ( c.write_file( "apps/pocketcube.world", &PC.save, sizeof( PC.save ) ) ) {
        PC.dirty = false;
    }
}

static bool pc_collides( float x, float feet, float z ) {
    if ( x - PC_PLAYER_RADIUS < 1.0f || x + PC_PLAYER_RADIUS >= PC_WORLD_X - 1 ||
        z - PC_PLAYER_RADIUS < 1.0f || z + PC_PLAYER_RADIUS >= PC_WORLD_Z - 1 || feet < 1.0f ||
        feet + PC_PLAYER_HEIGHT >= PC_WORLD_Y - 1 )
        return true;

    const int x0 = static_cast<int>( floorf( x - PC_PLAYER_RADIUS ) );
    const int x1 = static_cast<int>( floorf( x + PC_PLAYER_RADIUS ) );
    const int y0 = static_cast<int>( floorf( feet + 0.001f ) );
    const int y1 = static_cast<int>( floorf( feet + PC_PLAYER_HEIGHT - 0.001f ) );
    const int z0 = static_cast<int>( floorf( z - PC_PLAYER_RADIUS ) );
    const int z1 = static_cast<int>( floorf( z + PC_PLAYER_RADIUS ) );

    for ( int y = y0; y <= y1; ++y ) {
        for ( int zc = z0; zc <= z1; ++zc ) {
            for ( int xc = x0; xc <= x1; ++xc ) {
                if ( pc_block( xc, y, zc ) != PC_AIR ) return true;
            }
        }
    }

    return false;
}

static void pc_move_player( float dx, float dy, float dz ) {
    float maximum = pc_abs( dx );
    if ( pc_abs( dy ) > maximum ) maximum = pc_abs( dy );
    if ( pc_abs( dz ) > maximum ) maximum = pc_abs( dz );

    int steps = 1 + static_cast<int>( maximum / 0.16f );
    dx /= steps;
    dy /= steps;
    dz /= steps;
    PC.grounded = false;

    for ( int step = 0; step < steps; ++step ) {
        if ( !pc_collides( PC.save.player_x + dx, PC.save.player_y, PC.save.player_z ) )
            PC.save.player_x += dx;

        if ( !pc_collides( PC.save.player_x, PC.save.player_y, PC.save.player_z + dz ) )
            PC.save.player_z += dz;

        if ( !pc_collides( PC.save.player_x, PC.save.player_y + dy, PC.save.player_z ) ) {
            PC.save.player_y += dy;
        } else {
            if ( dy < 0.0f ) PC.grounded = true;
            PC.vertical_velocity = 0.0f;
        }
    }

    if ( pc_collides( PC.save.player_x, PC.save.player_y - 0.035f, PC.save.player_z ) ) PC.grounded = true;
}

static PocketCubeVec3 pc_camera_forward() {
    const float cosine_pitch = cosf( PC.save.pitch );
    return { sinf( PC.save.yaw ) * cosine_pitch, sinf( PC.save.pitch ), cosf( PC.save.yaw ) * cosine_pitch };
}

static PocketCubeRayHit pc_cast_ray(
    const PocketCubeVec3& origin, const PocketCubeVec3& direction, float maximum_distance ) {
    PocketCubeRayHit hit;
    int x = static_cast<int>( floorf( origin.x ) );
    int y = static_cast<int>( floorf( origin.y ) );
    int z = static_cast<int>( floorf( origin.z ) );
    const int step_x = direction.x < 0.0f ? -1 : 1;
    const int step_y = direction.y < 0.0f ? -1 : 1;
    const int step_z = direction.z < 0.0f ? -1 : 1;
    const float inf = 1.0e30f;
    const float delta_x = pc_abs( direction.x ) > 0.00001f ? pc_abs( 1.0f / direction.x ) : inf;
    const float delta_y = pc_abs( direction.y ) > 0.00001f ? pc_abs( 1.0f / direction.y ) : inf;
    const float delta_z = pc_abs( direction.z ) > 0.00001f ? pc_abs( 1.0f / direction.z ) : inf;
    float max_x = direction.x < 0.0f ? ( origin.x - x ) * delta_x : ( x + 1.0f - origin.x ) * delta_x;
    float max_y = direction.y < 0.0f ? ( origin.y - y ) * delta_y : ( y + 1.0f - origin.y ) * delta_y;
    float max_z = direction.z < 0.0f ? ( origin.z - z ) * delta_z : ( z + 1.0f - origin.z ) * delta_z;

    for ( int iteration = 0; iteration < 128; ++iteration ) {
        const int previous_x = x;
        const int previous_y = y;
        const int previous_z = z;
        int normal_x = 0, normal_y = 0, normal_z = 0;
        float distance = 0.0f;

        if ( max_x < max_y && max_x < max_z ) {
            distance = max_x;
            max_x += delta_x;
            x += step_x;
            normal_x = -step_x;
        } else if ( max_y < max_z ) {
            distance = max_y;
            max_y += delta_y;
            y += step_y;
            normal_y = -step_y;
        } else {
            distance = max_z;
            max_z += delta_z;
            z += step_z;
            normal_z = -step_z;
        }

        if ( distance > maximum_distance ) break;

        if ( !pc_inside( x, y, z ) ) {
            if ( ( x < 0 && step_x < 0 ) || ( x >= PC_WORLD_X && step_x > 0 ) || ( y < 0 && step_y < 0 ) ||
                ( y >= PC_WORLD_Y && step_y > 0 ) || ( z < 0 && step_z < 0 ) ||
                ( z >= PC_WORLD_Z && step_z > 0 ) )
                break;
            continue;
        }

        const uint8_t block = pc_block( x, y, z );
        if ( block == PC_AIR ) continue;
        hit.hit = true;
        hit.x = x;
        hit.y = y;
        hit.z = z;
        hit.previous_x = previous_x;
        hit.previous_y = previous_y;
        hit.previous_z = previous_z;
        hit.normal_x = normal_x;
        hit.normal_y = normal_y;
        hit.normal_z = normal_z;
        hit.block = block;
        hit.distance = distance;

        const float hx = origin.x + direction.x * distance;
        const float hy = origin.y + direction.y * distance;
        const float hz = origin.z + direction.z * distance;

        if ( normal_x ) {
            hit.u = hz - floorf( hz );
            hit.v = hy - floorf( hy );
        } else if ( normal_y ) {
            hit.u = hx - floorf( hx );
            hit.v = hz - floorf( hz );
        } else {
            hit.u = hx - floorf( hx );
            hit.v = hy - floorf( hy );
        }

        return hit;
    }

    return hit;
}

static uint16_t pc_pack_rgb( int red, int green, int blue ) {
    red = pc_clamp_int( red, 0, 255 );
    green = pc_clamp_int( green, 0, 255 );
    blue = pc_clamp_int( blue, 0, 255 );
    return static_cast<uint16_t>( ( ( red & 0xF8 ) << 8 ) | ( ( green & 0xFC ) << 3 ) | ( blue >> 3 ) );
}

static uint16_t pc_mix( uint16_t from, uint16_t to, int amount ) {
    amount = pc_clamp_int( amount, 0, 255 );

    const int inverse = 255 - amount;
    const int fr = ( from >> 11 ) & 31;
    const int fg = ( from >> 5 ) & 63;
    const int fb = from & 31;
    const int tr = ( to >> 11 ) & 31;
    const int tg = ( to >> 5 ) & 63;
    const int tb = to & 31;

    return static_cast<uint16_t>( ( ( ( fr * inverse + tr * amount ) / 255 ) << 11 ) |
        ( ( ( fg * inverse + tg * amount ) / 255 ) << 5 ) | ( ( fb * inverse + tb * amount ) / 255 ) );
}

static uint16_t pc_sky( const PocketCubeVec3& direction, int screen_y ) {
    const int horizon = pc_clamp_int( 80 + ( PC_RENDER_H - screen_y ) * 85 / PC_RENDER_H, 70, 180 );
    int red = 66 + horizon / 5;
    int green = 118 + horizon / 4;
    int blue = 180 + horizon / 3;

    if ( direction.y > 0.08f ) {
        const float cloud_distance = ( 19.0f - ( PC.save.player_y + PC_EYE_HEIGHT ) ) / direction.y;
        if ( cloud_distance > 0.0f && cloud_distance < 90.0f ) {
            const int cloud_x =
                static_cast<int>( floorf( ( PC.save.player_x + direction.x * cloud_distance ) * 0.38f ) );
            const int cloud_z =
                static_cast<int>( floorf( ( PC.save.player_z + direction.z * cloud_distance ) * 0.38f ) );

            if ( ( pc_hash( cloud_x, 19, cloud_z ) & 15u ) < 5u ) {
                red = 232;
                green = 239;
                blue = 240;
            }
        }
    }

    return pc_pack_rgb( red, green, blue );
}

static uint16_t pc_texture( const PocketCubeRayHit& hit, uint16_t sky_color ) {
    const int iu = pc_clamp_int( static_cast<int>( hit.u * 16.0f ), 0, 15 );
    const int iv = pc_clamp_int( static_cast<int>( hit.v * 16.0f ), 0, 15 );
    const int noise = static_cast<int>( pc_hash( hit.x * 17 + iu, hit.y * 19 + iv, hit.z * 23 ) & 31u ) - 15;
    int red = 120, green = 120, blue = 120;

    switch ( hit.block ) {
    case PC_GRASS:
        if ( hit.normal_y > 0 || ( hit.normal_y == 0 && iv >= 12 ) ) {
            red = 72 + noise / 3;
            green = 154 + noise;
            blue = 66 + noise / 4;
        } else {
            red = 116 + noise;
            green = 82 + noise / 2;
            blue = 48 + noise / 3;
        }
        break;
    case PC_DIRT:
        red = 118 + noise;
        green = 80 + noise / 2;
        blue = 47 + noise / 3;
        break;
    case PC_STONE:
        red = 126 + noise;
        green = 132 + noise;
        blue = 136 + noise;
        if ( ( iu + iv * 3 + hit.x ) % 11 == 0 ) red -= 25, green -= 25, blue -= 25;
        break;
    case PC_SAND:
        red = 224 + noise / 2;
        green = 204 + noise / 2;
        blue = 133 + noise / 3;
        break;
    case PC_WOOD:
        if ( hit.normal_y ) {
            const int ring = ( ( iu - 8 ) * ( iu - 8 ) + ( iv - 8 ) * ( iv - 8 ) ) / 8;
            red = 153 + ( ring & 1 ) * 24;
            green = 112 + ( ring & 1 ) * 18;
            blue = 58;
        } else {
            red = 126 + noise / 2;
            green = 86 + noise / 3;
            blue = 43;
            if ( ( iu + hit.x ) % 5 == 0 ) red -= 28, green -= 20;
        }
        break;
    case PC_LEAVES:
        red = 48 + noise / 3;
        green = 128 + noise;
        blue = 54 + noise / 3;
        if ( ( iu * 3 + iv * 5 + hit.x + hit.z ) % 13 == 0 ) green += 35;
        break;
    case PC_BRICK: {
        const bool mortar_y = ( iv & 3 ) == 0;
        const bool offset = ( ( iv >> 2 ) & 1 ) != 0;
        const bool mortar_x = ( ( iu + ( offset ? 4 : 0 ) ) & 7 ) == 0;

        if ( mortar_x || mortar_y ) {
            red = 188;
            green = 170;
            blue = 148;
        } else {
            red = 172 + noise;
            green = 71 + noise / 3;
            blue = 52 + noise / 4;
        }

        break;
    }
    case PC_BEDROCK:
        red = green = blue = 58 + noise;
        break;
    default:
        break;
    }

    int light = hit.normal_y > 0 ? 255 : ( hit.normal_y < 0 ? 112 : ( hit.normal_x ? 205 : 174 ) );
    light = pc_clamp_int( light - static_cast<int>( hit.distance * 2.1f ), 58, 255 );
    red = red * light / 255;
    green = green * light / 255;
    blue = blue * light / 255;

    uint16_t color = pc_pack_rgb( red, green, blue );
    const int fog = pc_clamp_int(
        static_cast<int>( ( hit.distance - 17.0f ) * 255.0f / ( POCKETCUBE_VIEW_DISTANCE - 17.0f ) ), 0,
        220 );

    color = pc_mix( color, sky_color, fog );

    if ( PC.target.hit && hit.x == PC.target.x && hit.y == PC.target.y && hit.z == PC.target.z &&
        ( hit.u < 0.045f || hit.u > 0.955f || hit.v < 0.045f || hit.v > 0.955f ) ) {
        color = pc_mix( color, 0xFFFF, 190 );
    }

    return color;
}

static void pc_update_target() {
    const PocketCubeVec3 origin = { PC.save.player_x, PC.save.player_y + PC_EYE_HEIGHT, PC.save.player_z };
    PC.target = pc_cast_ray( origin, pc_camera_forward(), 6.0f );
}

static void pc_render_world( PocketOSAppContext& c ) {
    const uint32_t started = c.micros();
    const PocketCubeVec3 forward = pc_camera_forward();
    const PocketCubeVec3 right = { cosf( PC.save.yaw ), 0.0f, -sinf( PC.save.yaw ) };
    const PocketCubeVec3 up = { -sinf( PC.save.yaw ) * sinf( PC.save.pitch ), cosf( PC.save.pitch ),
        -cosf( PC.save.yaw ) * sinf( PC.save.pitch ) };
    const PocketCubeVec3 origin = { PC.save.player_x, PC.save.player_y + PC_EYE_HEIGHT, PC.save.player_z };
    constexpr float field = 0.67f;
    const float aspect = static_cast<float>( PC_RENDER_W ) / PC_RENDER_H;

    for ( int y = 0; y < PC_RENDER_H; ++y ) {
        const float camera_y = ( 1.0f - ( 2.0f * y + 1.0f ) / PC_RENDER_H ) * field;
        const PocketCubeVec3 row = {
            forward.x + up.x * camera_y, forward.y + up.y * camera_y, forward.z + up.z * camera_y };

        for ( int x = 0; x < PC_RENDER_W; ++x ) {
            const float camera_x = ( ( 2.0f * x + 1.0f ) / PC_RENDER_W - 1.0f ) * field * aspect;
            const PocketCubeVec3 direction = {
                row.x + right.x * camera_x, row.y + right.y * camera_x, row.z + right.z * camera_x };
            const uint16_t sky = pc_sky( direction, y );
            const PocketCubeRayHit hit =
                pc_cast_ray( origin, direction, static_cast<float>( POCKETCUBE_VIEW_DISTANCE ) );

            PC.frame[y * PC_RENDER_W + x] = hit.hit ? pc_texture( hit, sky ) : sky;
        }
    }

    PC.rays = static_cast<uint32_t>( PC_RENDER_W * PC_RENDER_H );
    PC.render_us = c.micros() - started;
}

static const uint8_t PC_HOTBAR[6] = { PC_GRASS, PC_DIRT, PC_STONE, PC_SAND, PC_WOOD, PC_BRICK };
static const char* const PC_BLOCK_NAMES[6] = { "GRASS", "DIRT", "STONE", "SAND", "WOOD", "BRICK" };

static uint16_t pc_block_swatch( uint8_t block ) {
    switch ( block ) {
    case PC_GRASS:
        return pc_pack_rgb( 76, 166, 70 );
    case PC_DIRT:
        return pc_pack_rgb( 125, 83, 49 );
    case PC_STONE:
        return pc_pack_rgb( 134, 139, 143 );
    case PC_SAND:
        return pc_pack_rgb( 225, 205, 137 );
    case PC_WOOD:
        return pc_pack_rgb( 139, 94, 46 );
    case PC_BRICK:
        return pc_pack_rgb( 177, 70, 51 );
    default:
        return 0xFFFF;
    }
}

static void pc_draw_hud( PocketOSAppContext& c ) {
    const uint16_t white = c.rgb565( 255, 255, 255 );
    const uint16_t dark = c.rgb565( 6, 15, 19 );
    const uint16_t dim = c.rgb565( 113, 137, 142 );
    const int center_x = c.width() / 2;
    const int center_y = c.height() / 2;

    c.line( center_x - 8, center_y, center_x - 2, center_y, dark );
    c.line( center_x + 2, center_y, center_x + 8, center_y, dark );
    c.line( center_x, center_y - 8, center_x, center_y - 2, dark );
    c.line( center_x, center_y + 2, center_x, center_y + 8, dark );
    c.line( center_x - 7, center_y - 1, center_x - 2, center_y - 1, white );
    c.line( center_x + 2, center_y - 1, center_x + 7, center_y - 1, white );
    c.line( center_x - 1, center_y - 7, center_x - 1, center_y - 2, white );
    c.line( center_x - 1, center_y + 2, center_x - 1, center_y + 7, white );

    char performance[40];
    snprintf( performance, sizeof( performance ), "%.0f FPS  %lu us", c.service_float( "VIDEO", "fps" ),
        static_cast<unsigned long>( PC.render_us ) );
    c.fill_rect( 6, 6, 154, 25, 8, dark );
    c.text( 13, 10, PocketOSTextSize::Small, white, performance );
    c.fill_rect( c.width() - 138, 6, 132, 25, 8, dark );
    c.text( c.width() - 131, 10, PocketOSTextSize::Small, c.rgb565( 123, 224, 112 ), "POCKETCUBE" );

    // Two deliberately identical, high-contrast touch sticks: WALK on the
    // left and LOOK on the right. This keeps PocketCube usable on the
    // touchscreen-only Waveshare target without introducing platform code.
    const int move_x = 62;
    const int move_y = c.height() - 104;
    const int look_x = c.width() - 86;
    const int look_y = c.height() - 230;

    c.circle( move_x, move_y, 42, dim );
    c.circle( move_x, move_y, 24, dim );
    c.fill_circle( move_x + static_cast<int>( PC.touch_move_x * 20.0f ),
        move_y - static_cast<int>( PC.touch_move_y * 20.0f ), 7, white );
    c.circle( look_x, look_y, 42, dim );
    c.circle( look_x, look_y, 24, dim );
    c.fill_circle( look_x + static_cast<int>( PC.touch_look_x * 20.0f ),
        look_y + static_cast<int>( PC.touch_look_y * 20.0f ), 7, white );

    const int action_x = c.width() - 49;
    const int action_y[3] = { c.height() - 163, c.height() - 113, c.height() - 63 };
    const char* action_label[3] = { "J", "-", "+" };

    for ( int i = 0; i < 3; ++i ) {
        c.fill_circle( action_x, action_y[i], 20, dark );
        c.circle( action_x, action_y[i], 20, white );
        c.text( action_x - c.text_width( action_label[i], PocketOSTextSize::Small ) / 2, action_y[i] - 8,
            PocketOSTextSize::Small, white, action_label[i] );
    }

    const int bar_y = c.height() - 41;
    const int slot_w = c.width() / 6;

    for ( int slot = 0; slot < 6; ++slot ) {
        const int x = slot * slot_w + 3;
        const int width = slot_w - 6;
        const bool selected = slot == PC.save.selected;

        c.fill_rect( x, bar_y, width, 38, 7, selected ? white : dark );
        c.fill_rect( x + 4, bar_y + 4, width - 8, 30, 4, pc_block_swatch( PC_HOTBAR[slot] ) );

        char digit[2] = { static_cast<char>( '1' + slot ), 0 };
        c.text( x + 6, bar_y + 8, PocketOSTextSize::Small, selected ? dark : white, digit );
    }

    const char* selected_name = PC_BLOCK_NAMES[PC.save.selected];
    c.fill_rect( ( c.width() - 92 ) / 2, bar_y - 24, 92, 21, 7, dark );
    c.text( ( c.width() - c.text_width( selected_name, PocketOSTextSize::Small ) ) / 2, bar_y - 22,
        PocketOSTextSize::Small, white, selected_name );
}

static bool pc_player_overlaps_cell( int x, int y, int z ) {
    return x + 1.0f > PC.save.player_x - PC_PLAYER_RADIUS && x < PC.save.player_x + PC_PLAYER_RADIUS &&
        y + 1.0f > PC.save.player_y && y < PC.save.player_y + PC_PLAYER_HEIGHT &&
        z + 1.0f > PC.save.player_z - PC_PLAYER_RADIUS && z < PC.save.player_z + PC_PLAYER_RADIUS;
}

static void pc_break_block( PocketOSAppContext& c ) {
    if ( !PC.target.hit || PC.target.block == PC_BEDROCK ) return;
    pc_set_block( PC.target.x, PC.target.y, PC.target.z, PC_AIR );
    ++PC.save.blocks_changed;
    PC.dirty = true;
    c.beep( 290, 18 );
    pc_update_target();
}

static void pc_place_block( PocketOSAppContext& c ) {
    if ( !PC.target.hit || !pc_inside( PC.target.previous_x, PC.target.previous_y, PC.target.previous_z ) ||
        pc_block( PC.target.previous_x, PC.target.previous_y, PC.target.previous_z ) != PC_AIR ||
        pc_player_overlaps_cell( PC.target.previous_x, PC.target.previous_y, PC.target.previous_z ) )
        return;

    pc_set_block(
        PC.target.previous_x, PC.target.previous_y, PC.target.previous_z, PC_HOTBAR[PC.save.selected] );
    ++PC.save.blocks_changed;
    PC.dirty = true;
    c.beep( 520, 18 );
    pc_update_target();
}

static void pocketcube_init( PocketOSAppContext& c ) {
    const PocketOSCoreMode old_mode = c.core_mode();
    const int old_fps = c.target_fps();

    // PocketCubeRuntime is roughly 75 KiB. Clearing its static storage in
    // place is essential on ESP32; aggregate assignment can create a giant
    // temporary on loopTask's stack and corrupt the return address.
    pc_zero_storage( &PC, sizeof( PC ) );
    PC.old_core_mode = old_mode;
    PC.old_target_fps = old_fps;

    size_t loaded_bytes = 0;
    const bool loaded = c.read_file( "apps/pocketcube.world", &PC.save, sizeof( PC.save ), loaded_bytes ) &&
        pc_save_valid( PC.save, loaded_bytes );

    if ( !loaded ) pc_generate_world( 0xC0FEBABEu );
    PC.save.selected = static_cast<uint8_t>( pc_clamp_int( PC.save.selected, 0, 5 ) );
    PC.last_ms = c.millis();
    PC.last_look_sequence = static_cast<uint32_t>( c.service_int( "INPUT", "look_sequence" ) );
    PC.last_jump_count = static_cast<uint32_t>( c.service_int( "INPUT", "jump_count" ) );
    PC.last_primary_count = static_cast<uint32_t>( c.service_int( "INPUT", "primary_count" ) );
    PC.last_secondary_count = static_cast<uint32_t>( c.service_int( "INPUT", "secondary_count" ) );
    PC.last_reset_count = static_cast<uint32_t>( c.service_int( "INPUT", "reset_count" ) );
    PC.last_select_count = static_cast<uint32_t>( c.service_int( "INPUT", "select_count" ) );
    pc_update_target();
    c.set_target_fps( 60 );
    c.set_core_mode( PocketOSCoreMode::NoBrakes );
}

static void pocketcube_exit( PocketOSAppContext& c ) {
    pc_save_world( c );
    c.set_target_fps( PC.old_target_fps );
    c.set_core_mode( PC.old_core_mode );
}

static void pocketcube_update( PocketOSAppContext& c ) {
    const uint32_t now = c.millis();
    float dt = ( now - PC.last_ms ) * 0.001f;

    PC.last_ms = now;
    dt = pc_clamp_float( dt, 0.001f, 0.05f );

    PC.save.yaw += c.service_float( "INPUT", "look_x" ) * 1.7f * dt;
    PC.save.pitch -= c.service_float( "INPUT", "look_y" ) * 1.45f * dt;

    const uint32_t look_sequence = static_cast<uint32_t>( c.service_int( "INPUT", "look_sequence" ) );
    const bool look_changed = look_sequence != PC.last_look_sequence;

    if ( look_changed ) {
        PC.last_look_sequence = look_sequence;
        PC.save.yaw += c.service_int( "INPUT", "look_dx" ) * 0.0045f;
        PC.save.pitch -= c.service_int( "INPUT", "look_dy" ) * 0.0045f;
    }

    PC.save.pitch = pc_clamp_float( PC.save.pitch, -1.35f, 1.35f );
    if ( PC.save.yaw > 6.2831853f ) PC.save.yaw -= 6.2831853f;
    if ( PC.save.yaw < 0.0f ) PC.save.yaw += 6.2831853f;

    float move_x = c.service_float( "INPUT", "move_x" ) + PC.touch_move_x;
    float move_y = c.service_float( "INPUT", "move_y" ) + PC.touch_move_y;
    const float magnitude = sqrtf( move_x * move_x + move_y * move_y );

    if ( magnitude > 1.0f ) {
        move_x /= magnitude;
        move_y /= magnitude;
    }

    const float sine = sinf( PC.save.yaw );
    const float cosine = cosf( PC.save.yaw );
    const float speed = 4.4f;
    const float dx = ( cosine * move_x + sine * move_y ) * speed * dt;
    const float dz = ( -sine * move_x + cosine * move_y ) * speed * dt;

    if ( magnitude > 0.001f || c.service_float( "INPUT", "look_x" ) != 0.0f ||
        c.service_float( "INPUT", "look_y" ) != 0.0f || look_changed )
        PC.dirty = true;

    const uint32_t jump_count = static_cast<uint32_t>( c.service_int( "INPUT", "jump_count" ) );

    if ( jump_count != PC.last_jump_count ) {
        PC.last_jump_count = jump_count;
        if ( PC.grounded ) PC.vertical_velocity = 7.1f;
    }

    PC.vertical_velocity -= 18.5f * dt;
    pc_move_player( dx, PC.vertical_velocity * dt, dz );

    const uint32_t primary_count = static_cast<uint32_t>( c.service_int( "INPUT", "primary_count" ) );

    if ( primary_count != PC.last_primary_count ) {
        PC.last_primary_count = primary_count;
        pc_break_block( c );
    }

    const uint32_t secondary_count = static_cast<uint32_t>( c.service_int( "INPUT", "secondary_count" ) );

    if ( secondary_count != PC.last_secondary_count ) {
        PC.last_secondary_count = secondary_count;
        pc_place_block( c );
    }

    const uint32_t reset_count = static_cast<uint32_t>( c.service_int( "INPUT", "reset_count" ) );

    if ( reset_count != PC.last_reset_count ) {
        PC.last_reset_count = reset_count;
        pc_generate_world( PC.save.seed + 0x9e3779b9u );
        c.alert( "POCKETCUBE", "New world generated", 1400, POCKETCUBE_ACCENT );
    }

    const uint32_t select_count = static_cast<uint32_t>( c.service_int( "INPUT", "select_count" ) );

    if ( select_count != PC.last_select_count ) {
        PC.last_select_count = select_count;
        PC.save.selected =
            static_cast<uint8_t>( pc_clamp_int( c.service_int( "INPUT", "selected_slot" ), 0, 5 ) );
        PC.dirty = true;
    }

    pc_update_target();
    pc_render_world( c );

    const int scale_x = c.width() / PC_RENDER_W;
    const int scale_y = c.height() / PC_RENDER_H;

    if ( scale_x >= 1 && scale_x == scale_y && PC_RENDER_W * scale_x == c.width() &&
        PC_RENDER_H * scale_y == c.height() ) {
        // Integer scaling avoids a division for every destination pixel.
        c.draw_image( PC_FRAME_IMAGE, 0, 0, scale_x );
    } else {
        c.draw_image_scaled( PC_FRAME_IMAGE, 0, 0, c.width(), c.height() );
    }

    pc_draw_hud( c );
    c.invalidate();
}

static bool pc_in_circle( int x, int y, int cx, int cy, int radius ) {
    const int dx = x - cx;
    const int dy = y - cy;
    return dx * dx + dy * dy <= radius * radius;
}

static bool pocketcube_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    const int action_x = c.width() - 49;
    const int jump_y = c.height() - 163;
    const int break_y = c.height() - 113;
    const int place_y = c.height() - 63;
    const int bar_y = c.height() - 41;

    if ( event.type == PocketOSEventType::Tap ) {
        if ( event.y >= bar_y ) {
            PC.save.selected = static_cast<uint8_t>( pc_clamp_int( event.x * 6 / c.width(), 0, 5 ) );
            PC.dirty = true;
        } else if ( pc_in_circle( event.x, event.y, action_x, jump_y, 25 ) ) {
            if ( PC.grounded ) PC.vertical_velocity = 7.1f;
        } else if ( pc_in_circle( event.x, event.y, action_x, break_y, 25 ) ) {
            pc_break_block( c );
        } else if ( pc_in_circle( event.x, event.y, action_x, place_y, 25 ) ) {
            pc_place_block( c );
        } else if ( event.y < c.height() - 185 ) {
            pc_break_block( c );
        }
        return true;
    }

    if ( event.type == PocketOSEventType::DragStart ) {
        PC.touch_origin_x = event.x;
        PC.touch_origin_y = event.y;

        const int move_x = 62;
        const int move_y = c.height() - 104;
        const int look_x = c.width() - 86;
        const int look_y = c.height() - 230;

        PC.touch_zone = pc_in_circle( event.x, event.y, move_x, move_y, 58 )
            ? 1
            : ( pc_in_circle( event.x, event.y, look_x, look_y, 58 ) ? 2 : 0 );
        return PC.touch_zone != 0;
    }

    if ( event.type == PocketOSEventType::Drag ) {
        if ( PC.touch_zone == 1 ) {
            PC.touch_move_x = pc_clamp_float( ( event.x - PC.touch_origin_x ) / 42.0f, -1.0f, 1.0f );
            PC.touch_move_y = pc_clamp_float( ( PC.touch_origin_y - event.y ) / 42.0f, -1.0f, 1.0f );
            return true;
        }
        if ( PC.touch_zone == 2 ) {
            PC.touch_look_x = pc_clamp_float( ( event.x - PC.touch_origin_x ) / 42.0f, -1.0f, 1.0f );
            PC.touch_look_y = pc_clamp_float( ( event.y - PC.touch_origin_y ) / 42.0f, -1.0f, 1.0f );
            PC.save.yaw += event.dx * 0.011f;
            PC.save.pitch = pc_clamp_float( PC.save.pitch - event.dy * 0.010f, -1.35f, 1.35f );
            return true;
        }
    }

    if ( event.type == PocketOSEventType::DragEnd ) {
        PC.touch_move_x = 0.0f;
        PC.touch_move_y = 0.0f;
        PC.touch_look_x = 0.0f;
        PC.touch_look_y = 0.0f;
        PC.touch_zone = 0;
        return true;
    }

    if ( event.type == PocketOSEventType::SwipeLeft || event.type == PocketOSEventType::SwipeRight ||
        event.type == PocketOSEventType::SwipeUp || event.type == PocketOSEventType::SwipeDown )
        return PC.touch_zone != 0;

    return false;
}


} // namespace


PocketOSApp pocket_os_pocket_cube_app() {
    return POCKET_OS_POCKET_CUBE_CATALOGUE_ENTRY;
}
#endif
