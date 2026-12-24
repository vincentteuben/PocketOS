//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - resource
//

#pragma once

// Includes
#include <stddef.h>
#include <stdint.h>
#include "pocketos/contracts/Resource.h"
#include "pocketos/resource_ids.h"

// Packed mask samples are stored most-significant sample first. RGB565 surfaces
// store one native-endian uint16_t per pixel.
enum class PocketOSSurfaceFormat : uint8_t {
    Mask1Bpp = 1,
    Mask2Bpp = 2,
    Mask4Bpp = 4,
    Mask8Bpp = 8,
    RGB565 = 16
};

struct PocketOSSurface {
    PocketOSSurfaceFormat format = PocketOSSurfaceFormat::Mask1Bpp;
    uint16_t width = 0;
    uint16_t height = 0;
    size_t data_size = 0;
    const void* data = nullptr;
};

struct PocketOSFont {
    uint8_t char_start = 0;
    uint8_t char_end = 0;
    uint8_t atlas_columns = 0;
    uint8_t atlas_rows = 0;
    uint16_t cell_width = 0;
    uint16_t cell_height = 0;
    const uint8_t* advances = nullptr;
    const PocketOSSurface* atlas = nullptr;
};

// PocketOS deliberately exposes three semantic text sizes. Small uses the
// stored 16 px face, Normal uses the stored 32 px face, and Big scales the
// 32 px face by 2. The renderer's explicit-font overload remains generic so
// generated or application-owned 1/2/4/8 bpp fonts can still be drawn.
enum class PocketOSTextSize : uint8_t { Small, Normal, Big };

struct PocketOSTextStyle {
    const PocketOSFont* font = nullptr;
    uint8_t scale = 1;
};

enum class PocketOSImageType : uint8_t { Mask = 1, RGB565 = 2 };

// Images deliberately keep the small descriptor -> surface -> pixel-data
// hierarchy used by generated resource headers.
struct PocketOSImage {
    PocketOSImageType type = PocketOSImageType::Mask;
    const PocketOSSurface* surface = nullptr;
};

// System sounds use signed, interleaved 16-bit PCM. frame_count counts sample
// frames rather than individual values, so stereo data contains twice as many
// int16_t values as frame_count.
struct PocketOSAudioClip {
    uint32_t sample_rate = 0;
    uint8_t channels = 0;
    size_t frame_count = 0;
    const int16_t* samples = nullptr;
};

// Stable semantic icon names. Every registered driver, service and default
// application resolves to one of these 32x32 1 bpp mask resources.
enum class PocketOSIcon : uint8_t {
    Launcher,
    Video,
    Audio,
    Input,
    Sensors,
    Storage,
    Network,
    Serial,
    DateTime,
    Orientation,
    Power,
    Theme,
    Log,
    Performance,
    Registry,
    AppManager,
    Animation,
    Hello,
    Restart,
    Count
};

PocketOSTextStyle pocket_os_text_style( PocketOSTextSize size );
const PocketOSFont& pocket_os_system_font( PocketOSTextSize size = PocketOSTextSize::Normal );
uint8_t pocket_os_system_font_scale( PocketOSTextSize size );

const PocketOSImage& pocket_os_icon( PocketOSIcon icon );
const PocketOSImage& pocket_os_driver_icon( const char* id );
const PocketOSImage& pocket_os_service_icon( const char* id );
const PocketOSImage& pocket_os_app_icon( const char* id );
const PocketOSImage& pocket_os_crown_image();
const PocketOSAudioClip& pocket_os_boot_sound();

// Immutable embedded system assets, shared by every target. No heap allocation.
const Resource* pocket_os_builtin_resource( uint32_t id );
