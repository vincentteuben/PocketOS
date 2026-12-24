//
//   ####  ###  ####  #####
//  #     #   # #   # #
//  #     #   # ####  ####
//  #     #   # #  #  #
//   ####  ###  #   # #####
//
//  PocketOS - core - registry
//

// Includes
#include "pocketos/internal.h"
namespace pocketos {
uint32_t registry_hash( const char* s ) {
    uint32_t h = 2166136261u;

    while ( s && *s ) {
        h ^= (uint8_t)*s++;
        h *= 16777619u;
    }

    return h;
}

bool value_equal( const PocketOSValue& a, const PocketOSValue& b ) {
    if ( a.type != b.type ) return false;
    switch ( a.type ) {
    case PocketOSValueType::Bool:
        return a.b == b.b;
    case PocketOSValueType::Int:
        return a.i == b.i;
    case PocketOSValueType::Float:
        return fabsf( a.f - b.f ) < 0.0001f;
    case PocketOSValueType::String:
        return str_eq( a.s, b.s );
    default:
        return true;
    }
}
}


PocketOSValue PocketOSValue::boolean( bool x ) {
    PocketOSValue v;
    v.type = PocketOSValueType::Bool;
    v.b = x;
    return v;
}

PocketOSValue PocketOSValue::integer( int32_t x ) {
    PocketOSValue v;
    v.type = PocketOSValueType::Int;
    v.i = x;
    return v;
}

PocketOSValue PocketOSValue::real( float x ) {
    PocketOSValue v;
    v.type = PocketOSValueType::Float;
    v.f = x;
    return v;
}

PocketOSValue PocketOSValue::string( const char* x ) {
    PocketOSValue v;
    v.type = PocketOSValueType::String;
    pocketos::str_copy( v.s, sizeof( v.s ), x );
    return v;
}
