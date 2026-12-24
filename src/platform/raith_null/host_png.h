//
//  ####   ###  ##### ##### #   # #   # #   # #     #
//  #   # #   #   #     #   #   # ##  # #   # #     #
//  ####  #####   #     #   ##### # # # #   # #     #
//  #  #  #   #   #     #   #   # #  ## #   # #     #
//  #   # #   # #####   #   #   # #   #  ###  ##### #####
//
//  PocketOS - raith null - host png
//

#pragma once
// Includes
#include <cstddef>
#include <cstdint>
#include <vector>

// Portable PNG checksum and zlib stored-block encoder. No compression DLL.
namespace host_png {
// PNG IHDR always stores dimensions in network byte order, independently
// of host byte order and the selected framebuffer profile.
inline std::vector<uint8_t> rgb8_ihdr( uint32_t width, uint32_t height ) {
    return { uint8_t( width >> 24 ), uint8_t( width >> 16 ), uint8_t( width >> 8 ), uint8_t( width ),
        uint8_t( height >> 24 ), uint8_t( height >> 16 ), uint8_t( height >> 8 ), uint8_t( height ), 8, 2, 0,
        0, 0 };
}

inline uint32_t crc_update( uint32_t crc, const uint8_t* data, size_t n ) {
    for ( size_t i = 0; i < n; ++i ) {
        crc ^= data[i];
        for ( unsigned j = 0; j < 8; ++j )
            crc = ( crc >> 1 ) ^ ( 0xedb88320u & ( 0u - ( crc & 1u ) ) );
    }
    return crc;
}

inline std::vector<uint8_t> zlib_store( const std::vector<uint8_t>& raw ) {
    std::vector<uint8_t> out;
    out.reserve( raw.size() + raw.size() / 65535 * 5 + 11 );
    out.push_back( 0x78 );
    out.push_back( 0x01 );

    size_t pos = 0;
    uint32_t a = 1, b = 0;

    do {
        const size_t remaining = raw.size() - pos;
        const uint16_t n = static_cast<uint16_t>( remaining > 65535 ? 65535 : remaining );
        const uint16_t inv = static_cast<uint16_t>( ~n );

        out.push_back( remaining <= 65535 ? 1 : 0 );
        out.push_back( uint8_t( n ) );
        out.push_back( uint8_t( n >> 8 ) );
        out.push_back( uint8_t( inv ) );
        out.push_back( uint8_t( inv >> 8 ) );

        for ( size_t i = 0; i < n; ++i ) {
            const auto v = raw[pos++];
            out.push_back( v );
            a = ( a + v ) % 65521u;
            b = ( b + a ) % 65521u;
        }
    } while ( pos < raw.size() );

    const uint32_t adler = ( b << 16 ) | a;

    for ( int shift = 24; shift >= 0; shift -= 8 )
        out.push_back( uint8_t( adler >> shift ) );

    return out;
}
}
