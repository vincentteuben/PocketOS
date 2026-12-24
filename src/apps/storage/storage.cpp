//
//   #### #####  ###  ####   ###   #### #####
//  #       #   #   # #   # #   # #     #
//   ###    #   #   # ####  ##### #  ## ####
//      #   #   #   # #  #  #   # #   # #
//  ####    #    ###  #   # #   #  #### #####
//
//  PocketOS - storage
//

// Includes
#include "apps/app_support.h"
#include "apps/storage/runtime.h"

// ----------------------------------------------------------------------------
// STORAGE
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_STORAGE
namespace {
using namespace pocketos_app;

constexpr uint16_t STORAGE_ACCENT = 0x07FF;

// The provider owns immutable descriptors until OS teardown. Retain the
// pointer only for the lifetime of this app visit; missing assets are retried
// on the next visit, never on every frame.
static const PocketOSImage* STORAGE_PREVIEW = nullptr;

static void storage_init( PocketOSAppContext& c ) {
    STORAGE_PREVIEW = nullptr;

    const auto* asset = c.retrieve_resource( static_cast<uint32_t>( PocketOSResourceId::ExternalTexture ) );

    if ( !asset || asset->type != Resource::Type::Texture || asset->size != sizeof( PocketOSImage ) ||
        !asset->data )
        return;

    const auto* image = static_cast<const PocketOSImage*>( asset->data );
    const auto* surface = image->surface;

    if ( image->type != PocketOSImageType::RGB565 || !surface ||
        surface->format != PocketOSSurfaceFormat::RGB565 || !surface->data || !surface->width ||
        !surface->height || surface->width > 1024 || surface->height > 1024 ||
        surface->data_size != size_t( surface->width ) * surface->height * 2u )
        return;

    STORAGE_PREVIEW = image;
}

static void storage_exit( PocketOSAppContext& ) {
    STORAGE_PREVIEW = nullptr;
}

static void storage_update( PocketOSAppContext& c ) {
    c.gui_page( "STORAGE", "DRIVER / SERVICE" );

    const bool ready = c.service_bool( "STORAGE", "ready" );
    const int megabytes = c.service_int( "STORAGE", "mb" );
    char value[20];

    snprintf( value, sizeof( value ), "%d MB", megabytes );

    c.gui_panel( 30, 96, c.width() - 60, 242, 30, true );
    c.fill_rect( 84, 140, 200, 142, 20, ready ? STORAGE_ACCENT : c.theme_color( STD0 ) );
    c.fill_rect( 112, 122, 88, 30, 8, ready ? STORAGE_ACCENT : c.theme_color( STD0 ) );
    c.center_text( ready ? value : "NO MEDIA", 195, PocketOSTextSize::Normal, c.rgb565( 255, 255, 255 ) );

    // Wide displays have room for a preview beside the existing storage
    // telemetry. Preserve the existing compact-target layout.
    if ( c.width() >= 720 && c.height() >= 440 ) {
        const int x = c.width() - 200;
        if ( STORAGE_PREVIEW ) {
            const auto& surface = *STORAGE_PREVIEW->surface;
            int w = 128, h = 128;

            if ( surface.width >= surface.height ) {
                h = 128 * surface.height / surface.width;
                if ( h < 1 ) h = 1;
            } else {
                w = 128 * surface.width / surface.height;
                if ( w < 1 ) w = 1;
            }

            c.draw_image_scaled( *STORAGE_PREVIEW, x + ( 128 - w ) / 2, 145 + ( 128 - h ) / 2, w, h );
            c.text( x, 283, PocketOSTextSize::Small, c.theme_color( STD1 ), "EXTERNAL ASSET" );
        } else {
            c.text( x, 195, PocketOSTextSize::Small, c.theme_color( STD1 ), "NO ASSET" );
        }
    }

    c.gui_status_chip( 30, 354, ready ? "MOUNTED" : "UNAVAILABLE", ready );
    c.gui_list_row( 30, 384, c.width() - 60, "CAPACITY", ready ? value : "--", false );
}

} // namespace


PocketOSApp pocket_os_storage_app() {
    return pocketos_app::make_descriptor( "STORAGE", "Storage state", pocket_os_app_icon( "STORAGE" ),
        storage_init, storage_update, storage_exit, nullptr, nullptr, 0, nullptr, 0, STORAGE_ACCENT, true );
}
#endif
