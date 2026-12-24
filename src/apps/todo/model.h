//
//  #####  ###  ####   ###
//    #   #   # #   # #   #
//    #   #   # #   # #   #
//    #   #   # #   # #   #
//    #    ###  ####   ###
//
//  PocketOS - todo - model
//

#pragma once
// Includes
#include <stdint.h>
#include <stddef.h>

namespace pocketos_todo {
constexpr int capacity = 48, text_bytes = 64, who_bytes = 28;
constexpr uint32_t magic = 0x31445447u;
constexpr uint16_t version = 2;

enum class Bucket : uint8_t { Inbox, Today, Delegated, Memory, Finished };

struct Item {
    uint8_t used = 0;
    Bucket bucket = Bucket::Inbox;
    uint16_t reminder_days = 0;
    // Encoded as civil day + 1; zero is unarmed until a valid calendar exists.
    uint32_t deadline = 0;
    char text[text_bytes] = {};
    char waiting_for[who_bytes] = {};
};

struct Database {
    Item items[capacity] = {};
};

constexpr size_t record_bytes = 8 + text_bytes + who_bytes;
constexpr size_t encoded_bytes = 8 + capacity * record_bytes + 4;

inline uint32_t read32( const uint8_t* b ) {
    return uint32_t( b[0] ) | ( uint32_t( b[1] ) << 8 ) | ( uint32_t( b[2] ) << 16 ) |
        ( uint32_t( b[3] ) << 24 );
}

inline void write32( uint8_t* b, uint32_t v ) {
    for ( unsigned i = 0; i < 4; ++i )
        b[i] = static_cast<uint8_t>( v >> ( 8 * i ) );
}

inline uint32_t checksum( const uint8_t* b ) {
    uint32_t hash = 2166136261u;

    for ( size_t i = 0; i < encoded_bytes - 4; ++i ) {
        hash ^= b[i];
        hash *= 16777619u;
    }

    return hash;
}

inline bool terminated( const uint8_t* b, size_t n ) {
    for ( size_t i = 0; i < n; ++i )
        if ( !b[i] ) return true;
    return false;
}

inline bool decode( Database& db, const uint8_t* b, size_t n ) {
    if ( !b || n != encoded_bytes || read32( b ) != magic || b[5] != 0 || b[6] || b[7] ||
        ( b[4] != 1 && b[4] != version ) || read32( b + n - 4 ) != checksum( b ) )
        return false;

    for ( int i = 0; i < capacity; ++i ) {
        const auto* p = b + 8 + i * record_bytes;
        if ( p[0] > 1 || p[1] > 4 || p[3] || p[2] > 30 || !terminated( p + 8, text_bytes ) ||
            !terminated( p + 8 + text_bytes, who_bytes ) ||
            ( b[4] == version && read32( p + 4 ) > 3000000u ) )
            return false;
    }

    for ( int i = 0; i < capacity; ++i ) {
        const auto* p = b + 8 + i * record_bytes;
        auto& item = db.items[i];

        item.used = p[0];
        item.bucket = static_cast<Bucket>( p[1] );
        item.reminder_days = p[2];

        // V1 stored uptime, not a calendar date: never interpret it as one.
        item.deadline = b[4] == version ? read32( p + 4 ) : 0;

        for ( int j = 0; j < text_bytes; ++j )
            item.text[j] = static_cast<char>( p[8 + j] );

        for ( int j = 0; j < who_bytes; ++j )
            item.waiting_for[j] = static_cast<char>( p[8 + text_bytes + j] );
    }

    return true;
}

inline void encode( const Database& db, uint8_t* b ) {
    for ( size_t i = 0; i < encoded_bytes; ++i )
        b[i] = 0;

    write32( b, magic );
    b[4] = version;

    for ( int i = 0; i < capacity; ++i ) {
        auto* p = b + 8 + i * record_bytes;
        const auto& item = db.items[i];

        p[0] = item.used;
        p[1] = static_cast<uint8_t>( item.bucket );
        p[2] = static_cast<uint8_t>( item.reminder_days );
        write32( p + 4, item.deadline );

        for ( int j = 0; j < text_bytes; ++j )
            p[8 + j] = static_cast<uint8_t>( item.text[j] );

        for ( int j = 0; j < who_bytes; ++j )
            p[8 + text_bytes + j] = static_cast<uint8_t>( item.waiting_for[j] );
    }

    write32( b + encoded_bytes - 4, checksum( b ) );
}

inline bool delegated( const Item& item ) {
    return item.used && item.bucket == Bucket::Delegated && item.reminder_days;
}

inline bool arm( Item& item, int day ) {
    if ( day < 0 || !delegated( item ) || item.deadline ) return false;
    item.deadline = static_cast<uint32_t>( day ) + 1u + item.reminder_days;
    return true;
}

inline bool due( const Item& item, int day ) {
    return day >= 0 && delegated( item ) && item.deadline &&
        static_cast<uint32_t>( day ) + 1 >= item.deadline;
}

inline int remaining( const Item& item, int day ) {
    if ( day < 0 || !item.deadline ) return -1;
    return due( item, day ) ? 0 : static_cast<int>( item.deadline ) - day - 1;
}
}
