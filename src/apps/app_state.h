//
//   ###  ####  ####   ####
//  #   # #   # #   # #
//  ##### ####  ####   ###
//  #   # #     #         #
//  #   # #     #     ####
//
//  PocketOS - apps - app state
//

#pragma once
// Includes
#include "apps/app_support.h"

namespace pocketos_app {
// The context owns an unaligned byte buffer, not a C++ object. Copy only
// trivially copyable, callback-local state in and out; never retain its address.
template <class State> class ScopedAppState {
public:

    explicit ScopedAppState( PocketOSAppContext& c )
        : bytes_( static_cast<uint8_t*>( c.private_memory( 1 + sizeof( State ) ) ) ) {
        static_assert( __is_trivially_copyable( State ), "state must be trivially copyable" );
        static_assert(
            1 + sizeof( State ) <= POCKETOS_PRIVATE_MEMORY_BYTES, "state must fit app private memory" );
        if ( bytes_ && bytes_[0] == 1 ) memcpy( &value, bytes_ + 1, sizeof( State ) );
    }

    ~ScopedAppState() {
        if ( bytes_ ) {
            memcpy( bytes_ + 1, &value, sizeof( State ) );
            bytes_[0] = 1;
        }
    }

    ScopedAppState( const ScopedAppState& ) = delete;

    ScopedAppState& operator=( const ScopedAppState& ) = delete;

    explicit operator bool() const { return bytes_ != nullptr; }

    State value{};

private:
    uint8_t* bytes_;
};
} // namespace pocketos_app
