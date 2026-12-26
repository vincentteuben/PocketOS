//
//  ####  #####  ####  ###  #   # ####   #### #####  ####
//  #   # #     #     #   # #   # #   # #     #     #
//  ####  ####   ###  #   # #   # ####  #     ####   ###
//  #  #  #         # #   # #   # #  #  #     #         #
//  #   # ##### ####   ###   ###  #   #  #### ##### ####
//
//  PocketOS - resources
//

// Includes
#include "pocketos/resource.h"

#include "resources/fonts/font_freesans_2bpp_16px.h"
#include "resources/fonts/font_freesans_2bpp_32px.h"
#include "resources/icons/icons_32x32_1bpp.h"
#include "resources/audio/sound_pocketos.h"
#include "resources/images/texture_crown_64x64.h"

namespace {

bool id_is( const char* value, const char* expected ) {
    if ( !value || !expected ) return false;

    while ( *value && *expected && *value == *expected ) {
        ++value;
        ++expected;
    }

    return *value == *expected;
}

} // namespace


PocketOSTextStyle pocket_os_text_style( PocketOSTextSize size ) {
    switch ( size ) {
    case PocketOSTextSize::Small:
        return { &font_freesans_2bpp_16px, 1 };
    case PocketOSTextSize::Big:
        return { &font_freesans_2bpp_32px, 2 };
    case PocketOSTextSize::Normal:
    default:
        return { &font_freesans_2bpp_32px, 1 };
    }
}

const PocketOSFont& pocket_os_system_font( PocketOSTextSize size ) {
    return *pocket_os_text_style( size ).font;
}

uint8_t pocket_os_system_font_scale( PocketOSTextSize size ) {
    return pocket_os_text_style( size ).scale;
}

const PocketOSImage& pocket_os_icon( PocketOSIcon icon ) {
    size_t index = static_cast<size_t>( icon );

    if ( index >= pocketos::resources::ICON_COUNT ) {
        index = static_cast<size_t>( PocketOSIcon::Launcher );
    }

    return pocketos::resources::ICON_IMAGES[index];
}

const PocketOSImage& pocket_os_driver_icon( const char* id ) {
    if ( id_is( id, "VIDEO" ) ) return pocket_os_icon( PocketOSIcon::Video );
    if ( id_is( id, "AUDIO" ) ) return pocket_os_icon( PocketOSIcon::Audio );
    if ( id_is( id, "INPUT" ) ) return pocket_os_icon( PocketOSIcon::Input );
    if ( id_is( id, "SENSORS" ) ) return pocket_os_icon( PocketOSIcon::Sensors );
    if ( id_is( id, "STORAGE" ) ) return pocket_os_icon( PocketOSIcon::Storage );
    if ( id_is( id, "NETWORK" ) ) return pocket_os_icon( PocketOSIcon::Network );
    if ( id_is( id, "SERIAL" ) ) return pocket_os_icon( PocketOSIcon::Serial );
    return pocket_os_icon( PocketOSIcon::Launcher );
}

const PocketOSImage& pocket_os_service_icon( const char* id ) {
    if ( id_is( id, "VIDEO" ) ) return pocket_os_icon( PocketOSIcon::Video );
    if ( id_is( id, "DATETIME" ) ) return pocket_os_icon( PocketOSIcon::DateTime );
    if ( id_is( id, "ORIENT" ) ) return pocket_os_icon( PocketOSIcon::Orientation );
    if ( id_is( id, "POWER" ) ) return pocket_os_icon( PocketOSIcon::Power );
    if ( id_is( id, "STORAGE" ) ) return pocket_os_icon( PocketOSIcon::Storage );
    if ( id_is( id, "NETWORK" ) ) return pocket_os_icon( PocketOSIcon::Network );
    if ( id_is( id, "AUDIO" ) ) return pocket_os_icon( PocketOSIcon::Audio );
    if ( id_is( id, "THEME" ) ) return pocket_os_icon( PocketOSIcon::Theme );
    if ( id_is( id, "LOG" ) ) return pocket_os_icon( PocketOSIcon::Log );
    if ( id_is( id, "INPUT" ) ) return pocket_os_icon( PocketOSIcon::Input );
    return pocket_os_icon( PocketOSIcon::Launcher );
}

const PocketOSImage& pocket_os_app_icon( const char* id ) {
    if ( id_is( id, "LAUNCHER" ) ) return pocket_os_icon( PocketOSIcon::Launcher );
    if ( id_is( id, "CORE" ) || id_is( id, "SYSTEM" ) ) return pocket_os_icon( PocketOSIcon::Performance );
    if ( id_is( id, "VIDEO" ) ) return pocket_os_icon( PocketOSIcon::Video );
    if ( id_is( id, "INPUT" ) ) return pocket_os_icon( PocketOSIcon::Input );
    if ( id_is( id, "AUDIO" ) ) return pocket_os_icon( PocketOSIcon::Audio );
    if ( id_is( id, "STORAGE" ) ) return pocket_os_icon( PocketOSIcon::Storage );
    if ( id_is( id, "TIME" ) || id_is( id, "ALARM" ) ) return pocket_os_icon( PocketOSIcon::DateTime );
    if ( id_is( id, "LEVEL" ) ) return pocket_os_icon( PocketOSIcon::Orientation );
    if ( id_is( id, "GYROACCEL" ) ) return pocket_os_icon( PocketOSIcon::Sensors );
    if ( id_is( id, "ORIENTATION" ) ) return pocket_os_icon( PocketOSIcon::Orientation );
    if ( id_is( id, "POWER" ) ) return pocket_os_icon( PocketOSIcon::Power );
    if ( id_is( id, "AIR" ) ) return pocket_os_icon( PocketOSIcon::Network );
    if ( id_is( id, "PERF" ) ) return pocket_os_icon( PocketOSIcon::Performance );
    if ( id_is( id, "REGISTRY" ) ) return pocket_os_icon( PocketOSIcon::Registry );
    if ( id_is( id, "TEXT" ) || id_is( id, "LOG" ) ) return pocket_os_icon( PocketOSIcon::Log );
    if ( id_is( id, "APPMGR" ) ) return pocket_os_icon( PocketOSIcon::AppManager );
    if ( id_is( id, "THEME" ) ) return pocket_os_icon( PocketOSIcon::Theme );
    if ( id_is( id, "ANIMATION" ) ) return pocket_os_icon( PocketOSIcon::Animation );
    if ( id_is( id, "FENIX" ) ) return pocket_os_icon( PocketOSIcon::Animation );
    if ( id_is( id, "SPECTACLE" ) ) return pocket_os_icon( PocketOSIcon::Animation );
    if ( id_is( id, "FOUNTAIN" ) ) return pocket_os_icon( PocketOSIcon::Animation );
    if ( id_is( id, "CONSOLE" ) ) return pocket_os_icon( PocketOSIcon::Serial );
    if ( id_is( id, "HELLO" ) ) return pocket_os_icon( PocketOSIcon::Hello );
    if ( id_is( id, "RAM" ) ) return pocket_os_icon( PocketOSIcon::Performance );
    if ( id_is( id, "FULLSCREEN" ) ) return pocket_os_icon( PocketOSIcon::Video );
    if ( id_is( id, "DOMOTICA" ) ) return pocket_os_icon( PocketOSIcon::Power );
    if ( id_is( id, "APPSTORE" ) ) return pocket_os_icon( PocketOSIcon::AppManager );
    if ( id_is( id, "FLAPPY" ) ) return pocket_os_icon( PocketOSIcon::Animation );
    if ( id_is( id, "EVENTTX" ) || id_is( id, "EVENTRX" ) ) return pocket_os_icon( PocketOSIcon::Hello );
    return pocket_os_icon( PocketOSIcon::Launcher );
}

const PocketOSImage& pocket_os_crown_image() {
    return texture_crown;
}

const PocketOSAudioClip& pocket_os_boot_sound() {
    return pocketos::resources::sound_pocketos;
}


namespace {
using ResourceId = PocketOSResourceId;
constexpr Resource system_resources[] = {
    { static_cast<uint32_t>( ResourceId::Crown ), Resource::Type::Texture,
        static_cast<uint32_t>( sizeof( PocketOSImage ) ), &texture_crown },
    { static_cast<uint32_t>( ResourceId::FontSmall ), Resource::Type::Font,
        static_cast<uint32_t>( sizeof( PocketOSFont ) ), &font_freesans_2bpp_16px },
    { static_cast<uint32_t>( ResourceId::FontNormal ), Resource::Type::Font,
        static_cast<uint32_t>( sizeof( PocketOSFont ) ), &font_freesans_2bpp_32px },
    { static_cast<uint32_t>( ResourceId::BootSound ), Resource::Type::Audio,
        static_cast<uint32_t>( sizeof( PocketOSAudioClip ) ), &pocketos::resources::sound_pocketos } };

struct IconResources {
    Resource items[pocketos::resources::ICON_COUNT];
};

constexpr IconResources make_icon_resources() {
    IconResources result{};

    for ( uint32_t i = 0; i < pocketos::resources::ICON_COUNT; ++i ) {
        result.items[i] = { pocket_os_icon_resource_id( i ), Resource::Type::Image,
            static_cast<uint32_t>( sizeof( PocketOSImage ) ), &pocketos::resources::ICON_IMAGES[i] };
    }

    return result;
}

constexpr IconResources icon_resources = make_icon_resources();
}


const Resource* pocket_os_builtin_resource( uint32_t id ) {
    for ( const auto& item : system_resources )
        if ( item.id == id ) return &item;

    constexpr uint32_t base = static_cast<uint32_t>( ResourceId::IconBase );
    if ( id >= base && id - base < pocketos::resources::ICON_COUNT ) return &icon_resources.items[id - base];
    return nullptr;
}
