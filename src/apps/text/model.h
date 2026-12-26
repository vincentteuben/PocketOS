//
//  ##### ##### #   # #####
//    #   #      # #    #
//    #   ####    #     #
//    #   #      # #    #
//    #   ##### #   #   #
//
//  PocketOS - Text document
//
#pragma once

// Includes
#include <stddef.h>
#include <stdint.h>

namespace pocketos_text {

constexpr size_t capacity = 4096;
constexpr size_t name_capacity = 32;

// The current PocketOS font and input transport support printable ASCII and LF.
inline bool printable( uint32_t ch ) {
    return ch == '\n' || ( ch >= 32 && ch <= 126 );
}

// Names are deliberately relative, with no separators or dot components.
inline bool valid_name( const char* name ) {
    if ( !name || !*name ) return false;

    size_t i = 0;
    for ( ; name[i] && i < name_capacity - 1; ++i ) {
        const char ch = name[i];
        if ( !( ( ch >= 'a' && ch <= 'z' ) || ( ch >= 'A' && ch <= 'Z' ) ||
                ( ch >= '0' && ch <= '9' ) || ch == '-' || ch == '_' ) )
            return false;
    }

    return !name[i];
}

struct Document {
    char bytes[capacity + 1] = {};
    char name[name_capacity] = {};
    size_t length = 0;
    size_t cursor = 0;
    bool dirty = false;

    bool insert( uint32_t ch ) {
        if ( !printable( ch ) || length == capacity ) return false;

        for ( size_t i = length + 1; i > cursor; --i )
            bytes[i] = bytes[i - 1];

        bytes[cursor++] = char( ch );
        ++length;
        dirty = true;
        return true;
    }

    bool erase() {
        if ( !cursor ) return false;

        --cursor;
        for ( size_t i = cursor; i < length; ++i )
            bytes[i] = bytes[i + 1];

        --length;
        dirty = true;
        return true;
    }

    void move( int direction ) {
        if ( direction < 0 && cursor ) --cursor;
        if ( direction > 0 && cursor < length ) ++cursor;
    }

    void named( const char* value ) {
        size_t i = 0;
        for ( ; value[i] && i + 1 < sizeof name; ++i )
            name[i] = value[i];

        name[i] = 0;
        dirty = false;
    }

    // Validate before touching the document. Failed opens never lose the draft.
    bool load( const char* value, size_t size, const char* filename ) {
        if ( !value || size > capacity || !valid_name( filename ) ) return false;

        for ( size_t i = 0; i < size; ++i )
            if ( !printable( static_cast<unsigned char>( value[i] ) ) ) return false;

        for ( size_t i = 0; i < size; ++i )
            bytes[i] = value[i];

        bytes[size] = 0;
        length = size;
        cursor = 0;
        named( filename );
        return true;
    }

    bool clear() {
        if ( dirty ) return false;

        bytes[0] = name[0] = 0;
        length = cursor = 0;
        return true;
    }
};

} // namespace pocketos_text
