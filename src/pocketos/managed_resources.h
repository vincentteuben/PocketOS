//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - managed resources
//

#pragma once

// Includes
#include "pocketos/resource.h"
#include "pocketos/contracts/ResourceManager.h"
#include "Filesystem.h"
#include <memory>
#include <new>
#include <utility>

namespace pocketos {

// Kernel-owned allowlisted catalogue. Entries and embedded payloads must
// outlive the manager. No eviction: the contract guarantees pointer
// stability until the manager is destroyed. Serialize calls.
class ManagedResources final : public ResourceManager {
public:

    struct Entry {
        uint32_t id;
        Resource::Type type;
        const Resource* embedded;
        const char* path;
    };

    ManagedResources( Filesystem& fs, const Entry* catalogue, uint32_t count, uint32_t byte_budget )
        : fs_( fs ), catalogue_( catalogue ), count_( count ), budget_( byte_budget ) {}

    ManagedResources( const ManagedResources& ) = delete;

    ManagedResources& operator=( const ManagedResources& ) = delete;

    const Resource* retrieve( uint32_t id ) override {
        for ( uint32_t i = 0; i < used_slots_; ++i )
            if ( slots_[i].resource.id == id ) return &slots_[i].resource;

        const Entry* entry = nullptr;

        for ( uint32_t i = 0; i < count_; ++i )
            if ( catalogue_[i].id == id ) {
                entry = &catalogue_[i];
                break;
            }

        if ( !entry ) return nullptr;

        if ( entry->embedded ) {
            const auto* r = entry->embedded;
            return r->id == id && r->type == entry->type && ( !r->size || r->data ) ? r : nullptr;
        }

        if ( !entry->path || used_slots_ == MAX_SLOTS ||
            ( entry->type != Resource::Type::Binary && entry->type != Resource::Type::Texture ) )
            return nullptr;

        File* raw = nullptr;
        if ( fs_.open( entry->path, File::Mode::Read, raw ) != File::Result::Ok || !raw ) return nullptr;

        std::unique_ptr<File> f( raw );
        uint32_t bytes = 0;

        if ( f->size( bytes ) != File::Result::Ok ) {
            f->close();
            return nullptr;
        }

        auto& slot = slots_[used_slots_];
        bool ok = false;
        uint32_t charge = 0;

        if ( entry->type == Resource::Type::Texture )
            ok = load_texture( *f, bytes, slot, charge );
        else
            ok = load_binary( *f, bytes, slot, charge );

        const auto closed = f->close();

        if ( !ok || closed != File::Result::Ok ) {
            slot = Slot{};
            return nullptr;
        }

        slot.resource.id = id;
        used_bytes_ += charge;
        ++used_slots_;
        return &slot.resource;
    }

private:
    static constexpr uint32_t MAX_SLOTS = 16;
    static constexpr uint32_t MAX_TEXTURE_DIMENSION = 1024;

    struct Slot {
        Resource resource{};
        std::unique_ptr<uint8_t[]> payload;
        std::unique_ptr<uint16_t[]> pixels;
        PocketOSSurface surface{};
        PocketOSImage image{};
    };

    Filesystem& fs_;
    const Entry* catalogue_;
    uint32_t count_;
    uint32_t budget_;
    uint32_t used_bytes_ = 0;
    uint32_t used_slots_ = 0;
    Slot slots_[MAX_SLOTS];

    static bool read_exact( File& f, uint8_t* output, uint32_t bytes ) {
        while ( bytes ) {
            uint32_t got = 0;
            const auto request = bytes > 512 ? 512u : bytes;

            if ( f.read( output, request, got ) != File::Result::Ok || !got || got > request ) return false;
            output += got;
            bytes -= got;
        }
        return true;
    }

    bool load_binary( File& f, uint32_t bytes, Slot& slot, uint32_t& charge ) {
        if ( bytes > budget_ - used_bytes_ ) return false;

        if ( bytes ) {
            slot.payload.reset( new ( std::nothrow ) uint8_t[bytes] );
            if ( !slot.payload || !read_exact( f, slot.payload.get(), bytes ) ) return false;
        }

        slot.resource = { 0, Resource::Type::Binary, bytes, slot.payload.get() };
        charge = bytes;
        return true;
    }

    // P565 v1: ASCII magic P565, LE16 width, LE16 height, then exactly
    // width*height LE16 RGB565 pixels. Decode to aligned native words.
    bool load_texture( File& f, uint32_t bytes, Slot& slot, uint32_t& charge ) {
        uint8_t header[8];

        if ( bytes < sizeof header || !read_exact( f, header, sizeof header ) || header[0] != 'P' ||
            header[1] != '5' || header[2] != '6' || header[3] != '5' )
            return false;

        const uint32_t w = uint32_t( header[4] ) | ( uint32_t( header[5] ) << 8 );
        const uint32_t h = uint32_t( header[6] ) | ( uint32_t( header[7] ) << 8 );

        if ( !w || !h || w > MAX_TEXTURE_DIMENSION || h > MAX_TEXTURE_DIMENSION ) return false;

        const uint32_t count = w * h;
        const uint32_t pixel_bytes = count * 2u;

        if ( bytes != sizeof header + pixel_bytes || pixel_bytes > budget_ - used_bytes_ ) return false;
        slot.pixels.reset( new ( std::nothrow ) uint16_t[count] );
        if ( !slot.pixels ) return false;

        uint8_t block[512];
        uint32_t offset = 0;

        while ( offset < count ) {
            const auto words = ( count - offset ) > 256 ? 256u : count - offset;
            if ( !read_exact( f, block, words * 2u ) ) return false;

            for ( uint32_t i = 0; i < words; ++i )
                slot.pixels[offset + i] =
                    static_cast<uint16_t>( uint16_t( block[2 * i] ) | ( uint16_t( block[2 * i + 1] ) << 8 ) );

            offset += words;
        }

        slot.surface = { PocketOSSurfaceFormat::RGB565, static_cast<uint16_t>( w ),
            static_cast<uint16_t>( h ), pixel_bytes, slot.pixels.get() };
        slot.image = { PocketOSImageType::RGB565, &slot.surface };
        slot.resource = {
            0, Resource::Type::Texture, static_cast<uint32_t>( sizeof( PocketOSImage ) ), &slot.image };
        charge = pixel_bytes;
        return true;
    }
};
}
