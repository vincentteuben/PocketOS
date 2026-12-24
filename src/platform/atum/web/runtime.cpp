//
//   ###  ##### #   # #   #
//  #   #   #   #   # ## ##
//  #####   #   #   # # # #
//  #   #   #   #   # #   #
//  #   #   #    ###  #   #
//
//  PocketOS - atum - web - runtime
//

// Includes
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

extern "C" {

void* memset( void* destination, int value, size_t count ) {
    auto* output = static_cast<unsigned char*>( destination );

    for ( size_t i = 0; i < count; ++i )
        output[i] = static_cast<unsigned char>( value );

    return destination;
}

void* memcpy( void* destination, const void* source, size_t count ) {
    auto* output = static_cast<unsigned char*>( destination );
    const auto* input = static_cast<const unsigned char*>( source );

    for ( size_t i = 0; i < count; ++i )
        output[i] = input[i];

    return destination;
}

void* memmove( void* destination, const void* source, size_t count ) {
    auto* output = static_cast<unsigned char*>( destination );
    const auto* input = static_cast<const unsigned char*>( source );

    if ( output < input ) {
        for ( size_t i = 0; i < count; ++i )
            output[i] = input[i];
    } else if ( output > input ) {
        for ( size_t i = count; i > 0; --i )
            output[i - 1] = input[i - 1];
    }

    return destination;
}

size_t strlen( const char* text ) {
    size_t length = 0;

    while ( text && text[length] )
        ++length;

    return length;
}

int strcmp( const char* left, const char* right ) {
    while ( *left && *left == *right ) {
        ++left;
        ++right;
    }
    return static_cast<unsigned char>( *left ) - static_cast<unsigned char>( *right );
}

char* strncat( char* destination, const char* source, size_t count ) {
    char* output = destination + strlen( destination );
    size_t i = 0;

    while ( i < count && source[i] ) {
        output[i] = source[i];
        ++i;
    }

    output[i] = 0;
    return destination;
}

int abs( int value ) {
    return value < 0 ? -value : value;
}

float fabsf( float value ) {
    return value < 0.0f ? -value : value;
}

float fminf( float left, float right ) {
    return left < right ? left : right;
}

float fmaxf( float left, float right ) {
    return left > right ? left : right;
}

float floorf( float value ) {
    return __builtin_floorf( value );
}

float roundf( float value ) {
    return static_cast<float>( static_cast<int>( value + ( value < 0.0f ? -0.5f : 0.5f ) ) );
}

float sqrtf( float value ) {
    if ( value <= 0.0f ) return 0.0f;

    float estimate = value > 1.0f ? value : 1.0f;

    for ( int i = 0; i < 10; ++i )
        estimate = 0.5f * ( estimate + value / estimate );

    return estimate;
}

float sinf( float value ) {
    constexpr float PI = 3.14159265358979323846f;

    while ( value > PI )
        value -= 2.0f * PI;

    while ( value < -PI )
        value += 2.0f * PI;

    const float squared = value * value;
    return value *
        ( 1.0f - squared / 6.0f + squared * squared / 120.0f - squared * squared * squared / 5040.0f );
}

float cosf( float value ) {
    constexpr float HALF_PI = 1.57079632679489661923f;
    return sinf( value + HALF_PI );
}

} // extern "C"

namespace {

class Output {
public:

    Output( char* buffer, size_t capacity ) : buffer_( buffer ), capacity_( capacity ) {}

    void put( char value ) {
        if ( capacity_ && length_ + 1 < capacity_ ) buffer_[length_] = value;
        ++length_;
    }

    void text( const char* value, int maximum = -1 ) {
        for ( int i = 0; value && value[i] && ( maximum < 0 || i < maximum ); ++i ) {
            put( value[i] );
        }
    }

    void finish() {
        if ( !capacity_ ) return;
        const size_t end = length_ < capacity_ ? length_ : capacity_ - 1;
        buffer_[end] = 0;
    }

    size_t length() const { return length_; }

private:
    char* buffer_ = nullptr;
    size_t capacity_ = 0;
    size_t length_ = 0;
};

int unsigned_text( uint64_t value, char* output ) {
    char reverse[24];
    int length = 0;

    do {
        reverse[length++] = static_cast<char>( '0' + value % 10u );
        value /= 10u;
    } while ( value );

    for ( int i = 0; i < length; ++i )
        output[i] = reverse[length - i - 1];

    output[length] = 0;
    return length;
}

int float_text( double value, int precision, bool force_sign, char* output ) {
    int position = 0;

    if ( value < 0.0 ) {
        output[position++] = '-';
        value = -value;
    } else if ( force_sign ) {
        output[position++] = '+';
    }

    uint64_t scale = 1;

    for ( int i = 0; i < precision; ++i )
        scale *= 10u;

    uint64_t rounded = static_cast<uint64_t>( value * scale + 0.5 );
    const uint64_t integer = scale ? rounded / scale : rounded;
    const uint64_t fraction = scale ? rounded % scale : 0;

    position += unsigned_text( integer, output + position );

    if ( precision > 0 ) {
        output[position++] = '.';

        uint64_t divisor = scale / 10u;

        while ( divisor ) {
            output[position++] = static_cast<char>( '0' + ( fraction / divisor ) % 10u );
            divisor /= 10u;
        }

        output[position] = 0;
    }

    return position;
}

void padded( Output& output, const char* text, int length, int width, bool left, char fill ) {
    const int padding = width > length ? width - length : 0;

    if ( !left )
        for ( int i = 0; i < padding; ++i )
            output.put( fill );

    for ( int i = 0; i < length; ++i )
        output.put( text[i] );

    if ( left )
        for ( int i = 0; i < padding; ++i )
            output.put( ' ' );
}

} // namespace


extern "C" int vsnprintf( char* buffer, size_t capacity, const char* format, va_list arguments ) {
    Output output( buffer, capacity );
    while ( format && *format ) {
        if ( *format != '%' ) {
            output.put( *format++ );
            continue;
        }
        ++format;
        if ( *format == '%' ) {
            output.put( *format++ );
            continue;
        }

        bool left = false;
        bool force_sign = false;
        bool zero = false;
        while ( *format == '-' || *format == '+' || *format == '0' ) {
            if ( *format == '-' ) left = true;
            if ( *format == '+' ) force_sign = true;
            if ( *format == '0' ) zero = true;
            ++format;
        }
        int width = 0;
        while ( *format >= '0' && *format <= '9' ) {
            width = width * 10 + ( *format++ - '0' );
        }
        int precision = -1;
        if ( *format == '.' ) {
            ++format;
            precision = 0;

            while ( *format >= '0' && *format <= '9' ) {
                precision = precision * 10 + ( *format++ - '0' );
            }
        }
        const bool is_long = *format == 'l';
        if ( is_long ) ++format;

        char value[96] = {};
        int length = 0;
        switch ( *format ? *format++ : 0 ) {
        case 's': {
            const char* text = va_arg( arguments, const char* );
            if ( !text ) text = "(null)";
            length = static_cast<int>( strlen( text ) );
            if ( precision >= 0 && length > precision ) length = precision;
            padded( output, text, length, width, left, ' ' );
            continue;
        }
        case 'd':
        case 'i': {
            const long number = is_long ? va_arg( arguments, long ) : va_arg( arguments, int );
            uint64_t magnitude =
                number < 0 ? static_cast<uint64_t>( -( number + 1 ) ) + 1u : static_cast<uint64_t>( number );
            if ( number < 0 )
                value[length++] = '-';
            else if ( force_sign )
                value[length++] = '+';
            length += unsigned_text( magnitude, value + length );
            break;
        }
        case 'u': {
            const uint64_t number =
                is_long ? va_arg( arguments, unsigned long ) : va_arg( arguments, unsigned int );
            length = unsigned_text( number, value );
            break;
        }
        case 'f':
            length =
                float_text( va_arg( arguments, double ), precision >= 0 ? precision : 6, force_sign, value );
            break;
        case 'c':
            value[0] = static_cast<char>( va_arg( arguments, int ) );
            value[1] = 0;
            length = 1;
            break;
        default:
            output.put( '?' );
            continue;
        }
        padded( output, value, length, width, left, zero ? '0' : ' ' );
    }
    output.finish();
    return static_cast<int>( output.length() );
}

extern "C" int snprintf( char* buffer, size_t capacity, const char* format, ... ) {
    va_list arguments;
    va_start( arguments, format );

    const int length = vsnprintf( buffer, capacity, format, arguments );
    va_end( arguments );
    return length;
}

extern "C" [[noreturn]] void __cxa_pure_virtual() {
    for ( ;; ) {
    }
}

void operator delete( void* ) noexcept {
}

void operator delete( void*, size_t ) noexcept {
}
