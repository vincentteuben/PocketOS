//
//  ####   ###   #   # ##### ####   ###   ###  #####  ####
//  #     #   #  ##  #   #   #   # #   # #       #   #
//  #     #   #  # # #   #   ####  ##### #       #    ###
//  #     #   #  #  ##   #   #  #  #   # #       #       #
//  ####   ###   #   #   #   #   # #   #  ###    #   ####
//
//  PocketOS - native contract wire dispatch
//

#pragma once

// Included inside contract_dispatch after Request. All backend pointers are
// trusted native objects. Only packed, bounded, pointer-free data reaches PVM.
Status backend_call( PocketOSAbiAppHandle* h, uint16_t op, const Request& r, uint16_t permissions ) {
    const auto* b = h->os->platform_.contract_backends;
    if ( !b ) return POCKETOS_ABI_CAPABILITY_MISSING;

    const auto bad = POCKETOS_ABI_INVALID_ARGUMENT;
    const auto missing = POCKETOS_ABI_CAPABILITY_MISSING;
    const auto failed = POCKETOS_ABI_BACKEND_FAILURE;
    const auto small = POCKETOS_ABI_BUFFER_TOO_SMALL;
    const auto ok = POCKETOS_ABI_OK;
    const auto denied = POCKETOS_ABI_PERMISSION_DENIED;
    const bool peripheral = ( permissions & PocketOSPermissionPeripherals ) != 0;
    const bool network = ( permissions & PocketOSPermissionNetwork ) != 0;
    auto u16 = []( const uint8_t* p ) { return uint16_t( uint16_t( p[0] ) | uint16_t( p[1] ) << 8 ); };
    auto pcm16 = [&]( const uint8_t* p ) {
        const auto n = u16( p );
        return int16_t( n < 32768 ? int32_t( n ) : int32_t( n ) - 65536 );
    };
    auto finite = []( float f ) {
        static_assert( sizeof( float ) == 4, "PVM binary32" );

        uint32_t bits = 0;
        auto* dst = reinterpret_cast<uint8_t*>( &bits );
        const auto* src = reinterpret_cast<const uint8_t*>( &f );

        for ( size_t i = 0; i < 4; ++i )
            dst[i] = src[i];

        return ( bits & 0x7f800000u ) != 0x7f800000u;
    };
    auto put_float = [&]( size_t at, float f ) {
        uint32_t bits = 0;
        auto* dst = reinterpret_cast<uint8_t*>( &bits );
        const auto* src = reinterpret_cast<const uint8_t*>( &f );

        for ( size_t i = 0; i < 4; ++i )
            dst[i] = src[i];

        write_le( r.output + at, bits, 4 );
    };
    auto date_valid = []( Clock::Date d ) {
        if ( !d.year || d.month < 1 || d.month > 12 || !d.day ) return false;

        const unsigned days[] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
        const bool leap = d.year % 4 == 0 && ( d.year % 100 != 0 || d.year % 400 == 0 );

        return d.day <= days[d.month - 1] + ( d.month == 2 && leap );
    };
    auto time_valid = []( Clock::Time t ) { return t.hour < 24 && t.minute < 60 && t.second < 60; };
    // Validate shape and preflight output capacity before invoking a provider.
#define REQUIRE_PROVIDER( p, permitted ) do { if (!(p)) return missing; if (!(permitted)) return denied; } while (false)
#define SHAPE( in_bytes, out_bytes ) do { const auto status = r.check(in_bytes,out_bytes); if (status != ok) return status; } while (false)
    switch ( op ) {
    case POCKETOS_CONTRACT_ACCELEROMETER_GET:
    case POCKETOS_CONTRACT_GYROSCOPE_GET: {
        const bool accel = op == POCKETOS_CONTRACT_ACCELEROMETER_GET;
        if ( accel ? !b->accelerometer : !b->gyroscope ) return missing;
        if ( !peripheral ) return denied;
        SHAPE( 0, 12 );

        float x = 0, y = 0, z = 0;
        if ( !( accel ? b->accelerometer->get( x, y, z ) : b->gyroscope->get( x, y, z ) ) ) return missing;
        if ( !finite( x ) || !finite( y ) || !finite( z ) ) return failed;
        put_float( 0, x );
        put_float( 4, y );
        put_float( 8, z );
        r.size = 12;
        return ok;
    }
    case POCKETOS_CONTRACT_AUDIO_AVAILABLE:
        REQUIRE_PROVIDER( b->audio, peripheral );
        SHAPE( 0, 4 );
        return r.number( b->audio->available(), 4 );
    case POCKETOS_CONTRACT_AUDIO_WRITE: {
        REQUIRE_PROVIDER( b->audio, peripheral );
        if ( r.in % 4 ) return bad;
        if ( r.cap < 4 ) return small;

        int16_t samples[256];

        for ( size_t i = 0; i < r.in / 2; ++i )
            samples[i] = pcm16( r.input + 2 * i );

        const auto wrote = b->audio->write( samples, uint32_t( r.in / 4 ) );
        return wrote <= r.in / 4 ? r.number( wrote, 4 ) : failed;
    }
    case POCKETOS_CONTRACT_AUDIO_CLEAR:
        REQUIRE_PROVIDER( b->audio, peripheral );
        SHAPE( 0, 0 );
        b->audio->clear();
        return ok;
    case POCKETOS_CONTRACT_CAMERA_GET_RESOLUTION_X:
    case POCKETOS_CONTRACT_CAMERA_GET_RESOLUTION_Y:
        REQUIRE_PROVIDER( b->camera, peripheral );
        SHAPE( 0, 4 );
        return r.number( op == POCKETOS_CONTRACT_CAMERA_GET_RESOLUTION_X ? b->camera->get_resolution_x()
                                                                         : b->camera->get_resolution_y(),
            4 );
    case POCKETOS_CONTRACT_CAMERA_CAPTURE: {
        REQUIRE_PROVIDER( b->camera, peripheral );
        SHAPE( 0, 0 );

        const auto w = b->camera->get_resolution_x(), ht = b->camera->get_resolution_y();
        if ( !w || !ht ) return missing;
        if ( w > r.cap / 3 / ht ) return small;

        const auto bytes = uint32_t( w * ht * 3 );
        if ( !b->camera->capture( r.output, bytes ) ) return missing;
        r.size = bytes;
        return ok;
    }
    case POCKETOS_CONTRACT_CLOCK_GET_TIME:
    case POCKETOS_CONTRACT_CLOCK_GET_DATE:
    case POCKETOS_CONTRACT_CLOCK_GET: {
        REQUIRE_PROVIDER( b->clock, true );

        const size_t n = op == POCKETOS_CONTRACT_CLOCK_GET_TIME ? 3
            : op == POCKETOS_CONTRACT_CLOCK_GET_DATE            ? 4
                                                                : 7;
        SHAPE( 0, n );

        Clock::DateTime dt{};
        const bool got = n == 3 ? b->clock->get_time( dt.time )
            : n == 4            ? b->clock->get_date( dt.date )
                                : b->clock->get( dt );

        if ( !got ) return missing;
        if ( ( n != 3 && !date_valid( dt.date ) ) || ( n != 4 && !time_valid( dt.time ) ) ) return failed;

        if ( n != 3 ) {
            write_le( r.output, dt.date.year, 2 );
            r.output[2] = dt.date.month;
            r.output[3] = dt.date.day;
        }

        if ( n != 4 ) {
            const size_t at = n == 3 ? 0 : 4;
            r.output[at] = dt.time.hour;
            r.output[at + 1] = dt.time.minute;
            r.output[at + 2] = dt.time.second;
        }

        r.size = n;
        return ok;
    }
    case POCKETOS_CONTRACT_CLOCK_NOW: {
        REQUIRE_PROVIDER( b->clock, true );
        SHAPE( 0, 8 );

        const auto value = b->clock->now();
        return value < 0 ? missing : r.number( uint64_t( value ), 8 );
    }
    case POCKETOS_CONTRACT_CLOCK_SET_TIME:
    case POCKETOS_CONTRACT_CLOCK_SET_DATE:
    case POCKETOS_CONTRACT_CLOCK_SET: {
        REQUIRE_PROVIDER( b->clock, peripheral );

        const size_t n = op == POCKETOS_CONTRACT_CLOCK_SET_TIME ? 3
            : op == POCKETOS_CONTRACT_CLOCK_SET_DATE            ? 4
                                                                : 7;
        SHAPE( n, 0 );

        Clock::DateTime dt{};

        if ( n != 3 ) {
            dt.date = { u16( r.input ), r.input[2], r.input[3] };
            if ( !date_valid( dt.date ) ) return bad;
        }

        if ( n != 4 ) {
            const size_t at = n == 3 ? 0 : 4;
            dt.time = { r.input[at], r.input[at + 1], r.input[at + 2] };
            if ( !time_valid( dt.time ) ) return bad;
        }

        return ( n == 3         ? b->clock->set_time( dt.time )
                       : n == 4 ? b->clock->set_date( dt.date )
                                : b->clock->set( dt ) )
            ? ok
            : failed;
    }
    case POCKETOS_CONTRACT_CONSOLE_AVAILABLE:
        REQUIRE_PROVIDER( b->console, peripheral );
        SHAPE( 0, 4 );
        return r.number( b->console->available(), 4 );
    case POCKETOS_CONTRACT_CONSOLE_READ: {
        REQUIRE_PROVIDER( b->console, peripheral );
        SHAPE( 4, 4 );

        const auto want = read32( r.input );
        if ( want > r.cap - 4 ) return small;

        const auto got = b->console->read( r.output + 4, want );
        if ( got > want ) return failed;
        write_le( r.output, got, 4 );
        r.size = 4 + got;
        return ok;
    }
    case POCKETOS_CONTRACT_CONSOLE_WRITE: {
        REQUIRE_PROVIDER( b->console, peripheral );
        if ( r.cap < 4 ) return small;

        const auto got = b->console->write( r.input, uint32_t( r.in ) );
        return got <= r.in ? r.number( got, 4 ) : failed;
    }
    case POCKETOS_CONTRACT_GPIO_SET_MODE:
        REQUIRE_PROVIDER( b->gpio, peripheral );
        SHAPE( 5, 0 );
        if ( r.input[4] > 3 ) return bad;
        return b->gpio->set_mode( read32( r.input ), static_cast<GPIO::Mode>( r.input[4] ) ) ? ok : failed;
    case POCKETOS_CONTRACT_GPIO_DIGITAL_WRITE:
        REQUIRE_PROVIDER( b->gpio, peripheral );
        SHAPE( 5, 0 );
        if ( r.input[4] > 1 ) return bad;
        return b->gpio->digital_write( read32( r.input ), r.input[4] != 0 ) ? ok : failed;
    case POCKETOS_CONTRACT_GPIO_DIGITAL_READ: {
        REQUIRE_PROVIDER( b->gpio, peripheral );
        SHAPE( 4, 1 );

        bool value = false;
        return b->gpio->digital_read( read32( r.input ), value ) ? r.number( value, 1 ) : missing;
    }
    case POCKETOS_CONTRACT_GPIO_ANALOG_READ: {
        REQUIRE_PROVIDER( b->gpio, peripheral );
        SHAPE( 4, 4 );

        uint32_t mv = 0;
        return b->gpio->analog_read( read32( r.input ), mv ) ? r.number( mv, 4 ) : missing;
    }
    case POCKETOS_CONTRACT_GAMEPAD_GET: {
        REQUIRE_PROVIDER( b->gamepad, peripheral );
        SHAPE( 0, 16 );

        Gamepad::State s{};
        if ( !b->gamepad->get( s ) ) return missing;
        if ( s.buttons & ~0x3fffu || s.left_x == -32768 || s.left_y == -32768 || s.right_x == -32768 ||
            s.right_y == -32768 )
            return failed;

        write_le( r.output, s.buttons, 4 );

        const uint16_t values[] = { uint16_t( s.left_x ), uint16_t( s.left_y ), uint16_t( s.right_x ),
            uint16_t( s.right_y ), s.left_trigger, s.right_trigger };

        for ( size_t i = 0; i < 6; ++i )
            write_le( r.output + 4 + 2 * i, values[i], 2 );

        r.size = 16;
        return ok;
    }
    case POCKETOS_CONTRACT_HTTP_GET: {
        REQUIRE_PROVIDER( b->http, network );
        if ( r.in < 6 || r.in > 260 || r.cap < 6 ) return r.cap < 6 ? small : bad;

        const auto timeout = read32( r.input );
        if ( !timeout || timeout > 1000 ) return bad;

        char url[257] = {};

        for ( size_t i = 4; i < r.in; ++i ) {
            if ( r.input[i] <= 32 || r.input[i] >= 127 ) return bad;
            url[i - 4] = char( r.input[i] );
        }

        auto starts = [&]( const char* prefix ) {
            size_t i = 0;

            while ( prefix[i] && url[i] == prefix[i] )
                ++i;

            return prefix[i] == 0 && url[i] != 0;
        };
        if ( !starts( "http://" ) && !starts( "https://" ) ) return bad;

        uint32_t n = 0;
        uint16_t status = 0;

        if ( !b->http->get( url, r.output + 6, uint32_t( r.cap - 6 ), n, status, timeout ) ) return failed;
        if ( n > r.cap - 6 || status < 100 || status > 599 ) return failed;
        write_le( r.output, status, 2 );
        write_le( r.output + 2, n, 4 );
        r.size = 6 + n;
        return ok;
    }
    case POCKETOS_CONTRACT_KEYBOARD_IS_DOWN:
        REQUIRE_PROVIDER( b->keyboard, peripheral );
        SHAPE( 2, 1 );
        return r.number( b->keyboard->is_down( u16( r.input ) ), 1 );
    case POCKETOS_CONTRACT_KEYBOARD_READ: {
        REQUIRE_PROVIDER( b->keyboard, peripheral );
        SHAPE( 0, 3 );

        Keyboard::Event e{};
        if ( !b->keyboard->read( e ) ) return POCKETOS_ABI_NOT_FOUND;
        write_le( r.output, e.key, 2 );
        r.output[2] = e.pressed ? 1 : 0;
        r.size = 3;
        return ok;
    }
    case POCKETOS_CONTRACT_LIGHT_SENSOR_GET: {
        REQUIRE_PROVIDER( b->light, peripheral );
        SHAPE( 0, 4 );

        float lux = 0;
        if ( !b->light->get( lux ) ) return missing;
        if ( !finite( lux ) || lux < 0 ) return failed;
        put_float( 0, lux );
        r.size = 4;
        return ok;
    }
    case POCKETOS_CONTRACT_MEMORY_GET_TOTAL:
    case POCKETOS_CONTRACT_MEMORY_GET_FREE:
        REQUIRE_PROVIDER( b->memory, true );
        SHAPE( 0, 8 );
        if ( op == POCKETOS_CONTRACT_MEMORY_GET_TOTAL ) return r.number( b->memory->get_total(), 8 );
        {
            const auto free = b->memory->get_free();
            return free <= b->memory->get_total() ? r.number( free, 8 ) : failed;
        }
    case POCKETOS_CONTRACT_MICROPHONE_AVAILABLE:
        REQUIRE_PROVIDER( b->microphone, peripheral );
        SHAPE( 0, 4 );
        return r.number( b->microphone->available(), 4 );
    case POCKETOS_CONTRACT_MICROPHONE_READ: {
        REQUIRE_PROVIDER( b->microphone, peripheral );
        SHAPE( 4, 4 );

        const auto want = read32( r.input );
        if ( want > ( r.cap - 4 ) / 2 ) return small;

        int16_t samples[254] = {};
        const auto got = b->microphone->read( samples, want );

        if ( got > want ) return failed;
        write_le( r.output, got, 4 );

        for ( size_t i = 0; i < got; ++i )
            write_le( r.output + 4 + 2 * i, uint16_t( samples[i] ), 2 );

        r.size = 4 + 2 * got;
        return ok;
    }
    case POCKETOS_CONTRACT_MOUSE_GET: {
        REQUIRE_PROVIDER( b->mouse, peripheral );
        SHAPE( 0, 9 );

        Mouse::State s{};
        if ( !b->mouse->get( s ) ) return missing;
        if ( s.buttons & ~7u ) return failed;
        write_le( r.output, uint32_t( s.x ), 4 );
        write_le( r.output + 4, uint32_t( s.y ), 4 );
        r.output[8] = s.buttons;
        r.size = 9;
        return ok;
    }
    case POCKETOS_CONTRACT_TOUCH_GET: {
        REQUIRE_PROVIDER( b->touch, peripheral );
        SHAPE( 4, 4 );

        const auto want = read32( r.input );
        if ( want > ( r.cap - 4 ) / 12 ) return small;

        Touch::Contact contacts[42] = {};
        const auto got = b->touch->get( contacts, want );

        if ( got > want ) return failed;
        write_le( r.output, got, 4 );

        for ( size_t i = 0; i < got; ++i ) {
            auto* p = r.output + 4 + 12 * i;
            write_le( p, contacts[i].id, 4 );
            write_le( p + 4, uint32_t( contacts[i].x ), 4 );
            write_le( p + 8, uint32_t( contacts[i].y ), 4 );
        }

        r.size = 4 + 12 * got;
        return ok;
    }
    case POCKETOS_CONTRACT_VIBRATION_START:
        REQUIRE_PROVIDER( b->vibration, peripheral );
        SHAPE( 5, 0 );
        if ( r.input[0] > 100 ) return bad;
        return b->vibration->start( r.input[0], read32( r.input + 1 ) ) ? ok : failed;
    case POCKETOS_CONTRACT_VIBRATION_STOP:
        REQUIRE_PROVIDER( b->vibration, peripheral );
        SHAPE( 0, 0 );
        b->vibration->stop();
        return ok;
    case POCKETOS_CONTRACT_SOCKET_OPEN:
    case POCKETOS_CONTRACT_SOCKET_CONNECT:
    case POCKETOS_CONTRACT_SOCKET_WRITE:
    case POCKETOS_CONTRACT_SOCKET_READ:
    case POCKETOS_CONTRACT_SOCKET_CLOSE: {
        REQUIRE_PROVIDER( b->socket, network );

        auto* scope = h->os->state_->contract_file_scope;
        if ( !scope || !scope->active ) return missing;

        if ( op == POCKETOS_CONTRACT_SOCKET_OPEN ) {
            SHAPE( 1, 4 );
            if ( r.input[0] > 1 ) return bad;
            if ( scope->socket_handle || scope->socket_token == UINT32_MAX ) return failed;

            const auto handle = b->socket->open( static_cast<Socket::Protocol>( r.input[0] ) );
            if ( !handle ) return failed;
            scope->socket = b->socket;
            scope->socket_handle = handle;
            ++scope->socket_token;
            return r.number( scope->socket_token, 4 );
        }

        if ( r.in < 4 ) return bad;
        if ( !scope->socket_handle || scope->socket != b->socket || read32( r.input ) != scope->socket_token )
            return denied;

        if ( op == POCKETOS_CONTRACT_SOCKET_CLOSE ) {
            SHAPE( 4, 0 );
            scope->socket->close( scope->socket_handle );
            scope->socket_handle = 0;
            scope->socket = nullptr;
            return ok;
        }

        Socket::Result result = Socket::Result::Error;
        uint32_t got = 0, want = 0;

        if ( op == POCKETOS_CONTRACT_SOCKET_CONNECT ) {
            if ( r.in < 7 || r.in > 51 ) return bad;
            if ( r.cap < 1 ) return small;

            char address[46] = {};

            for ( size_t i = 6; i < r.in; ++i ) {
                const char c = char( r.input[i] );

                if ( !( ( c >= '0' && c <= '9' ) || ( c >= 'a' && c <= 'f' ) || ( c >= 'A' && c <= 'F' ) ||
                         c == ':' || c == '.' ) )
                    return bad;

                address[i - 6] = c;
            }

            if ( !u16( r.input + 4 ) ) return bad;
            result = scope->socket->connect( scope->socket_handle, address, u16( r.input + 4 ) );
            if ( uint8_t( result ) > 3 ) return failed;
            return r.number( uint8_t( result ), 1 );
        }

        if ( r.cap < 5 ) return small;

        if ( op == POCKETOS_CONTRACT_SOCKET_WRITE ) {
            want = uint32_t( r.in - 4 );
            result = scope->socket->write( scope->socket_handle, r.input + 4, want, got );
        } else {
            if ( r.in != 8 ) return bad;
            want = read32( r.input + 4 );
            if ( want > r.cap - 5 ) return small;
            result = scope->socket->read( scope->socket_handle, r.output + 5, want, got );
        }

        if ( uint8_t( result ) > 3 || got > want || ( result != Socket::Result::Ok && got ) ) return failed;
        r.output[0] = uint8_t( result );
        write_le( r.output + 1, got, 4 );
        r.size = 5 + ( op == POCKETOS_CONTRACT_SOCKET_READ ? got : 0 );
        return ok;
    }
    default:
        return missing;
    }
#undef SHAPE
#undef REQUIRE_PROVIDER
}
