//
//  #      ###  #   # #   #  #### #   # ##### ####
//  #     #   # #   # ##  # #     #   # #     #   #
//  #     ##### #   # # # # #     ##### ####  ####
//  #     #   # #   # #  ## #     #   # #     #  #
//  ##### #   #  ###  #   #  #### #   # ##### #   #
//
//  PocketOS - launcher - catalogue
//

#pragma once

namespace pocketos_launcher {
inline bool equal_id( const char* a, const char* b ) {
    if ( !a || !b ) return false;

    while ( *a && *a == *b ) {
        ++a;
        ++b;
    }

    return *a == *b;
}

inline bool in_system( const char* id ) {
    // Keep diagnostics callable by ID; HOME presents the single System entry.
    return equal_id( id, "CORE" ) || equal_id( id, "RAM" ) || equal_id( id, "STORAGE" ) ||
        equal_id( id, "POWER" ) || equal_id( id, "REGISTRY" ) || equal_id( id, "LOG" ) ||
        equal_id( id, "PERF" ) || equal_id( id, "VIDEO" ) || equal_id( id, "INPUT" ) ||
        equal_id( id, "AUDIO" ) || equal_id( id, "GYROACCEL" ) || equal_id( id, "ORIENTATION" ) ||
        equal_id( id, "LEVEL" ) || equal_id( id, "AIR" ) || equal_id( id, "APPMGR" ) ||
        equal_id( id, "HARDWARE" ) || equal_id( id, "THEME" );
}


// Original registry indices remain canonical. Only launcher presentation is
// filtered, and TODO retains its first slot. Must be used by render AND hit tests.
struct VisibleCatalogue {
    int indices[64] = {};
    int count = 1;

    template <class IdAt> VisibleCatalogue( int total, IdAt id_at ) {
        if ( total < 1 ) {
            count = 0;
            return;
        }

        if ( total > 64 ) total = 64;

        int todo = -1, system = -1;

        for ( int i = 1; i < total; ++i ) {
            const auto* id = id_at( i );
            if ( equal_id( id, "TODO" ) ) todo = i;
            if ( equal_id( id, "SYSTEM" ) ) system = i;
        }

        if ( todo >= 0 ) indices[count++] = todo;

        bool inserted = false;

        for ( int i = 1; i < total; ++i ) {
            if ( i == todo || i == system ) continue;
            if ( system >= 0 && in_system( id_at( i ) ) ) {
                if ( !inserted ) {
                    indices[count++] = system;
                    inserted = true;
                }
            } else
                indices[count++] = i;
        }

        if ( system >= 0 && !inserted ) indices[count++] = system;
    }

    int at( int slot ) const { return slot >= 0 && slot < count ? indices[slot] : -1; }
};
}
