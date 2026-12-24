//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - standalone - null test
//

// RC1 null smoke, REPL renamed CONSOLE.
// Includes
#include "pocketos/pocket_os.h"
#include "pocketos/console.h"
#include <memory>
#include <cstring>
PocketOSPlatform pocket_os_platform_null();

int main() {
    auto os = std::make_unique<PocketOS>( pocket_os_platform_null() );
    if ( !os->init() ) return 1;

    const char* line = pocket_os_console_output_line( *os, 0 );
    if ( !line || std::strcmp( line, "OK." ) != 0 ) return 2;

    bool video = false, network = false;

    for ( size_t i = 0; i < pocket_os_console_command_count(); ++i ) {
        const auto* c = pocket_os_console_command( i );
        if ( std::strcmp( c->name, "video status" ) == 0 ) video = true;
        if ( std::strcmp( c->name, "network status" ) == 0 ) network = true;
    }

    if ( !video || network ) return 3;

    PocketOSAppContext ctx( os.get(), "HELLO" );
    const auto id = static_cast<uint32_t>( PocketOSResourceId::Crown );
    const auto* crown = ctx.retrieve_resource( id );

    if ( !crown || crown->type != Resource::Type::Texture || crown->size != sizeof( PocketOSImage ) ||
        crown->data != &pocket_os_crown_image() || ctx.retrieve_resource( id ) != crown ||
        ctx.retrieve_resource( UINT32_MAX ) )
        return 4;

    for ( uint32_t i = 0; i < static_cast<uint32_t>( PocketOSIcon::Count ); ++i ) {
        const auto icon_id = pocket_os_icon_resource_id( i );
        const auto* icon = ctx.retrieve_resource( icon_id );

        if ( !icon || icon->type != Resource::Type::Image || icon->size != sizeof( PocketOSImage ) ||
            icon->data != &pocket_os_icon( static_cast<PocketOSIcon>( i ) ) ||
            ctx.retrieve_resource( icon_id ) != icon )
            return 5;
    }

    if ( ctx.retrieve_resource( pocket_os_icon_resource_id( static_cast<uint32_t>( PocketOSIcon::Count ) ) ) )
        return 6;

    for ( int i = 0; i < 100; ++i )
        os->loop();

    return 0;
}
