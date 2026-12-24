//
//   #### ##### ####  #   # #####  #### #####  ####
//  #     #     #   # #   #   #   #     #     #
//   ###  ####  ####  #   #   #   #     ####   ###
//      # #     #  #   # #    #   #     #         #
//  ####  ##### #   #   #   #####  #### ##### ####
//
//  PocketOS - services - orientation
//

// Includes
#include "pocketos/internal.h"

namespace {

constexpr float RADIANS_TO_DEGREES = 57.2957795f;
constexpr float STANDARD_GRAVITY_MPS2 = 9.80665f;
constexpr float MIN_ORIENTATION_GRAVITY = 0.35f;
constexpr float ORIENTATION_HYSTERESIS = 1.15f;

struct OrientationSample {
    bool landscape = false;
    int rotation = 0;
    const char* mode = "PORTRAIT";
    const char* detail = "PORTRAIT UP";
};

OrientationSample classify_orientation( float ax, float ay, bool previous_landscape, int previous_rotation ) {
    OrientationSample sample;
    sample.landscape = previous_landscape;
    sample.rotation = previous_rotation;
    sample.mode = previous_landscape ? "LANDSCAPE" : "PORTRAIT";
    sample.detail = previous_rotation == 180 ? "PORTRAIT DOWN"
        : previous_rotation == 90            ? "LANDSCAPE RIGHT"
        : previous_rotation == 270           ? "LANDSCAPE LEFT"
                                             : "PORTRAIT UP";

    const float abs_x = fabsf( ax );
    const float abs_y = fabsf( ay );

    if ( abs_x < MIN_ORIENTATION_GRAVITY && abs_y < MIN_ORIENTATION_GRAVITY ) {
        return sample;
    }

    if ( abs_x > abs_y * ORIENTATION_HYSTERESIS ) {
        sample.landscape = true;
        sample.rotation = ax >= 0.0f ? 90 : 270;
        sample.mode = "LANDSCAPE";
        sample.detail = ax >= 0.0f ? "LANDSCAPE RIGHT" : "LANDSCAPE LEFT";
    } else if ( abs_y > abs_x * ORIENTATION_HYSTERESIS ) {
        sample.landscape = false;
        sample.rotation = ay >= 0.0f ? 0 : 180;
        sample.mode = "PORTRAIT";
        sample.detail = ay >= 0.0f ? "PORTRAIT UP" : "PORTRAIT DOWN";
    }

    return sample;
}

} // namespace


namespace pocketos {

bool service_orientation_init( ServiceContext& c ) {
    constexpr int initial_rotation = POCKETOS_DEFAULT_ORIENTATION;
    constexpr bool initial_landscape = initial_rotation == 90 || initial_rotation == 270;
    constexpr const char* initial_mode = initial_landscape ? "LANDSCAPE" : "PORTRAIT";
    constexpr const char* initial_detail = initial_rotation == 180 ? "PORTRAIT DOWN"
        : initial_rotation == 90                                   ? "LANDSCAPE RIGHT"
        : initial_rotation == 270                                  ? "LANDSCAPE LEFT"
                                                                   : "PORTRAIT UP";

    c.push( "ax", PocketOSValue::real( 0.0f ) );
    c.push( "ay", PocketOSValue::real( 0.0f ) );
    c.push( "az", PocketOSValue::real( 1.0f ) );
    c.push( "gx", PocketOSValue::real( 0.0f ) );
    c.push( "gy", PocketOSValue::real( 0.0f ) );
    c.push( "gz", PocketOSValue::real( 0.0f ) );
    c.push( "roll", PocketOSValue::real( 0.0f ) );
    c.push( "pitch", PocketOSValue::real( 0.0f ) );
    c.push( "rotation", PocketOSValue::integer( initial_rotation ) );
    c.push( "landscape", PocketOSValue::boolean( initial_landscape ) );
    c.push( "portrait", PocketOSValue::boolean( !initial_landscape ) );
    c.push( "mode", PocketOSValue::string( initial_mode ) );
    c.push( "detail", PocketOSValue::string( initial_detail ) );
    c.push( "locked", PocketOSValue::boolean( false ) );
    return true;
}

void service_orientation_update( ServiceContext& c ) {
    c.push( "ready", PocketOSValue::boolean( c.hw().imu_ready ) );
    if ( !c.hw().imu_ready ) return;

    const float raw_ax = c.driver_float( "SENSORS", "ax" );
    const float raw_ay = c.driver_float( "SENSORS", "ay" );
    const float az = c.driver_float( "SENSORS", "az", 1.0f );
    const float raw_gx = c.driver_float( "SENSORS", "gx" );
    const float raw_gy = c.driver_float( "SENSORS", "gy" );
    const float gz = c.driver_float( "SENSORS", "gz" );
#if POCKETOS_ORIENTATION_SWAP_AXES
    const float ax = raw_ay;
    const float ay = raw_ax;
    const float gx = raw_gy;
    const float gy = raw_gx;
#else
    const float ax = raw_ax;
    const float ay = raw_ay;
    const float gx = raw_gx;
    const float gy = raw_gy;
#endif
    auto* state = S( c.os() );
    const bool locked = state->service_registry.get_bool( "/ORIENT/locked" );
    const bool previous_landscape = state->service_registry.get_bool( "/ORIENT/landscape" );
    const int previous_rotation = state->service_registry.get_int( "/ORIENT/rotation", 0 );
    OrientationSample sample = classify_orientation( ax, ay, previous_landscape, previous_rotation );

    if ( locked ) {
        sample.landscape = previous_landscape;
        sample.rotation = previous_rotation;
        sample.mode = sample.landscape ? "LANDSCAPE" : "PORTRAIT";
        sample.detail = sample.rotation == 180 ? "PORTRAIT DOWN"
            : sample.rotation == 90            ? "LANDSCAPE RIGHT"
            : sample.rotation == 270           ? "LANDSCAPE LEFT"
                                               : "PORTRAIT UP";
    } else {
        c.os()->app_service_set( "VIDEO", "orientation", PocketOSValue::integer( sample.rotation ) );
    }

    c.push( "ax", PocketOSValue::real( ax ) );
    c.push( "ay", PocketOSValue::real( ay ) );
    c.push( "az", PocketOSValue::real( az ) );

    // Preserve legacy g values; these aliases match the Accelerometer contract
    // SI unit, using the same platform-normalized orientation axes.
    c.push( "ax_mps2", PocketOSValue::real( ax * STANDARD_GRAVITY_MPS2 ) );
    c.push( "ay_mps2", PocketOSValue::real( ay * STANDARD_GRAVITY_MPS2 ) );
    c.push( "az_mps2", PocketOSValue::real( az * STANDARD_GRAVITY_MPS2 ) );
    c.push( "gx", PocketOSValue::real( gx ) );
    c.push( "gy", PocketOSValue::real( gy ) );
    c.push( "gz", PocketOSValue::real( gz ) );
    c.push( "roll", PocketOSValue::real( atan2f( ay, az ) * RADIANS_TO_DEGREES ) );
    c.push( "pitch", PocketOSValue::real( atan2f( -ax, sqrtf( ay * ay + az * az ) ) * RADIANS_TO_DEGREES ) );
    c.push( "rotation", PocketOSValue::integer( sample.rotation ) );
    c.push( "landscape", PocketOSValue::boolean( sample.landscape ) );
    c.push( "portrait", PocketOSValue::boolean( !sample.landscape ) );
    c.push( "mode", PocketOSValue::string( sample.mode ) );
    c.push( "detail", PocketOSValue::string( sample.detail ) );
    c.push( "locked", PocketOSValue::boolean( locked ) );
}

} // namespace pocketos
