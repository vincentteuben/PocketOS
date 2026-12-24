//
//   ####  ###  ####  #####
//  #     #   # #   # #
//  #     #   # ####  ####
//  #     #   # #  #  #
//   ####  ###  #   # #####
//
//  PocketOS - core - contexts
//

// Includes
#include "pocketos/internal.h"
namespace pocketos {
void DriverContext::push( const char* k, const PocketOSValue& v ) {
    char p[64];
    make_path( p, sizeof( p ), id_, k );
    S( os_ )->driver_registry.set( p, v, os_->clock_millis() );
}

bool DriverContext::own_bool( const char* k, bool fb ) const {
    char p[64];
    make_path( p, sizeof( p ), id_, k );
    return S( os_ )->driver_registry.get_bool( p, fb );
}

int DriverContext::own_int( const char* k, int fb ) const {
    char p[64];
    make_path( p, sizeof( p ), id_, k );
    return S( os_ )->driver_registry.get_int( p, fb );
}

const char* DriverContext::own_string( const char* k, const char* fb ) const {
    char p[64];
    make_path( p, sizeof( p ), id_, k );
    return S( os_ )->driver_registry.get_string( p, fb );
}

PocketOSPlatformState& DriverContext::hw() {
    return S( os_ )->hw;
}

PocketOSPlatform& DriverContext::platform() {
    return P( os_ );
}

bool ServiceContext::driver_bool( const char* d, const char* k, bool fb ) const {
    char p[64];
    make_path( p, sizeof( p ), d, k );
    return S( os_ )->driver_registry.get_bool( p, fb );
}

int ServiceContext::driver_int( const char* d, const char* k, int fb ) const {
    char p[64];
    make_path( p, sizeof( p ), d, k );
    return S( os_ )->driver_registry.get_int( p, fb );
}

float ServiceContext::driver_float( const char* d, const char* k, float fb ) const {
    char p[64];
    make_path( p, sizeof( p ), d, k );
    return S( os_ )->driver_registry.get_float( p, fb );
}

const char* ServiceContext::driver_string( const char* d, const char* k, const char* fb ) const {
    char p[64];
    make_path( p, sizeof( p ), d, k );
    return S( os_ )->driver_registry.get_string( p, fb );
}

void ServiceContext::driver_push( const char* d, const char* k, const PocketOSValue& v ) {
    char p[64];
    make_path( p, sizeof( p ), d, k );
    S( os_ )->driver_registry.set( p, v, os_->clock_millis() );
}

void ServiceContext::push( const char* k, const PocketOSValue& v ) {
    char p[64];
    make_path( p, sizeof( p ), id_, k );
    S( os_ )->service_registry.set( p, v, os_->clock_millis() );
}

PocketOSPlatformState& ServiceContext::hw() {
    return S( os_ )->hw;
}

PocketOSPlatform& ServiceContext::platform() {
    return P( os_ );
}
}
