//
//  ####   ###  #   #  ###  ##### #####  ####  ###
//  #   # #   # ## ## #   #   #     #   #     #   #
//  #   # #   # # # # #   #   #     #   #     #####
//  #   # #   # #   # #   #   #     #   #     #   #
//  ####   ###  #   #  ###    #   #####  #### #   #
//
//  PocketOS - domotica - scene state
//

#pragma once

namespace pocketos_app {
struct SceneResult {
    int index = -1;
    int status = 0;
    bool completed = false;
};

// Only successful HTTP completion changes the selected scene. A pending
// asynchronous request belongs to this app instance, never the process.
struct SceneState {
    static constexpr int count = 4;
    int selected = -1;
    int pending = -1;

    static bool valid( int i ) { return i >= 0 && i < count; }

    static bool success( int status ) { return status >= 200 && status < 300; }

    template <class Request> SceneResult start( int i, bool asynchronous, Request request ) {
        if ( !valid( i ) || pending >= 0 ) return {};

        if ( asynchronous ) {
            pending = i;
            return poll( request );
        }

        return finish( i, request( i ) );
    }

    template <class Request> SceneResult poll( Request request ) {
        if ( !valid( pending ) ) return {};

        const int i = pending;
        const int status = request( i );

        if ( status == -2 ) return {};
        pending = -1;
        return finish( i, status );
    }

private:

    SceneResult finish( int i, int status ) {
        if ( success( status ) ) selected = i;
        return { i, status, true };
    }
};
} // namespace pocketos_app
