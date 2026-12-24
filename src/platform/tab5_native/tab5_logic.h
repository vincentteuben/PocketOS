//
//  #####  ###  ####  ##### #   #  ###  ##### ##### #   # #####
//    #   #   # #   # #     ##  # #   #   #     #   #   # #
//    #   ##### ####  ####  # # # #####   #     #   #   # ####
//    #   #   # #   #     # #  ## #   #   #     #    # #  #
//    #   #   # ####  ####  #   # #   #   #   #####   #   #####
//
//  PocketOS - tab5 native - tab5 logic
//

#pragma once
// Includes
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <atomic>

// Keep the board driver at IDF's debug-friendly level; optimize only these
// exact integer RGB565 hot functions for the pinned native GCC toolchain.
// Host tests use their own compiler flags and Clang needs no GCC attribute.
#if defined( ESP_PLATFORM ) && defined( __GNUC__ ) && !defined( __clang__ )
#define POCKETOS_TAB5_ROTATION_HOT __attribute__((optimize("O3")))
#else
#define POCKETOS_TAB5_ROTATION_HOT
#endif

namespace tab5 {
constexpr int PW = 720, PH = 1280;
constexpr size_t Pixels = size_t( PW ) * PH;

struct Point {
    int x, y;
};

struct Rect {
    int x, y, w, h;
};

inline bool rotation_ok( int r ) {
    return r == 0 || r == 90 || r == 180 || r == 270;
}

// ST7123 on the Tab5: logical landscape RIGHT/LEFT are opposite the
// portrait-native panel's rotation convention. Keep portrait and 180 exact.
constexpr int panel_rotation( int r ) {
    return r == 90 ? 270 : r == 270 ? 90 : r;
}

inline int width( int r ) {
    return r == 90 || r == 270 ? PH : PW;
}

inline int height( int r ) {
    return r == 90 || r == 270 ? PW : PH;
}

inline Point physical( int r, Point p ) {
    switch ( r ) {
    case 90:
        return { PW - 1 - p.y, p.x };
    case 180:
        return { PW - 1 - p.x, PH - 1 - p.y };
    case 270:
        return { p.y, PH - 1 - p.x };
    default:
        return p;
    }
}

inline Point logical( int r, Point p ) {
    switch ( r ) {
    case 90:
        return { p.y, PW - 1 - p.x };
    case 180:
        return { PW - 1 - p.x, PH - 1 - p.y };
    case 270:
        return { PH - 1 - p.y, p.x };
    default:
        return p;
    }
}

inline bool logical_valid( int r, Rect a ) {
    return rotation_ok( r ) && a.x >= 0 && a.y >= 0 && a.w > 0 && a.h > 0 && a.x < width( r ) &&
        a.y < height( r ) && a.w <= width( r ) - a.x && a.h <= height( r ) - a.y;
}

inline bool touch( int r, Point raw, Point& result ) {
    if ( !rotation_ok( r ) || raw.x < 0 || raw.y < 0 || raw.x >= PW || raw.y >= PH ) return false;
    result = logical( r, raw );
    return true;
}

// ST7123 firmware info at 0x0005: X, Y, and maximum touch count.
// Compare the whole descriptor at both bus speeds before changing IO.
inline bool st7123_info_matches( const uint8_t ( &slow )[5], const uint8_t ( &fast )[5] ) {
    const unsigned x = ( unsigned( slow[0] ) << 8 ) | slow[1], y = ( unsigned( slow[2] ) << 8 ) | slow[3];
    if ( x != PW || y != PH || slow[4] == 0 || slow[4] > 10 ) return false;
    for ( int i = 0; i < 5; ++i )
        if ( slow[i] != fast[i] ) return false;
    return true;
}

// A failed fast read permanently returns to the original BSP IO for the
// rest of this boot. Retry once in the same polling loop; no extra worker.
template <class Read, class Restore> bool read_touch_with_fallback( bool& fast, Read read, Restore restore ) {
    if ( read() ) return true;
    if ( !fast ) return false;
    fast = false;
    restore();
    return read();
}

// Preserve the original per-loop poll until a real IRQ has arrived.
// Active touches/releases and failed reads always get the original cadence;
// the bounded heartbeat recovers even if an interrupt is missed.
struct TouchPollPolicy {
    static constexpr uint32_t IdleHeartbeatMs = 120;
    uint32_t last_ms = 0;
    bool irq_verified = false, healthy = false, pressed = false;

    bool due( uint32_t now, bool irq, bool line_active ) {
        irq_verified = irq_verified || irq;
        return !irq_verified || irq || line_active || pressed || !healthy ||
            uint32_t( now - last_ms ) >= IdleHeartbeatMs;
    }

    void sampled( uint32_t now, bool ok, bool touching ) {
        last_ms = now;
        healthy = ok;
        pressed = ok && touching;
    }
};

inline Rect physical_rect( int r, Rect a ) {
    switch ( r ) {
    case 90:
        return { PW - a.y - a.h, a.x, a.h, a.w };
    case 180:
        return { PW - a.x - a.w, PH - a.y - a.h, a.w, a.h };
    case 270:
        return { a.y, PH - a.x - a.w, a.h, a.w };
    default:
        return a;
    }
}


// Equivalent SRM encodings: a half turn plus two mirrors is identity.
enum class CropEncoding : uint8_t { Native, Rebased, Mirrored, RebasedMirrored };

struct CropGeometry {
    Rect in, out;
    int ccw, source_rows, dest_rows;
    bool mirror;
};

inline CropGeometry crop_geometry( int r, Rect a, CropEncoding encoding ) {
    const bool mirror = encoding == CropEncoding::Mirrored || encoding == CropEncoding::RebasedMirrored;
    const bool rebase = encoding == CropEncoding::Rebased || encoding == CropEncoding::RebasedMirrored;
    Rect out = physical_rect( r, a );

    // A multiple of eight RGB565 rows preserves 128-byte address alignment
    // for both native pitches (720 and 1280 pixels).
    const int source_rows = rebase ? ( a.y / 8 ) * 8 : 0, dest_rows = rebase ? ( out.y / 8 ) * 8 : 0;

    a.y -= source_rows;
    out.y -= dest_rows;
    return { a, out, ( 360 - r + ( mirror ? 180 : 0 ) ) % 360, source_rows, dest_rows, mirror };
}

// dst is the complete portrait staging frame, src points at the logical damage origin.
// A false return never changes the destination. Strides and lengths are pixels.
POCKETOS_TAB5_ROTATION_HOT inline bool copy_damage(
    uint16_t* dst, size_t dn, int r, Rect a, const uint16_t* src, size_t sn, int stride, Rect& out ) {
    if ( !dst || !src || dn < Pixels || !logical_valid( r, a ) || stride < a.w || stride > width( r ) )
        return false;
    if ( sn < size_t( a.h - 1 ) * size_t( stride ) + size_t( a.w ) ) return false;

    if ( r == 0 ) {
        for ( int y = 0; y < a.h; ++y )
            memcpy( dst + size_t( a.y + y ) * PW + a.x, src + size_t( y ) * stride, size_t( a.w ) * 2 );
    } else if ( r == 180 ) {
        // Reverse a complete row, avoiding a per-pixel transform.
        for ( int y = 0; y < a.h; ++y ) {
            uint16_t* out = dst + size_t( PH - 1 - a.y - y ) * PW + PW - a.x - a.w;
            const uint16_t* in = src + size_t( y ) * stride;

            for ( int x = a.w; x > 0; --x )
                *out++ = in[x - 1];
        }
    } else {
        // Tile the transpose: the destination rows are written contiguously,
        // and successive rows reuse the source cache lines. In particular,
        // the PSRAM-backed CPU fallback avoids one strided write per pixel.
        constexpr int Tile = 16;
        for ( int y0 = 0; y0 < a.h; y0 += Tile ) {
            const int y1 = y0 + Tile < a.h ? y0 + Tile : a.h;
            for ( int x0 = 0; x0 < a.w; x0 += Tile ) {
                const int x1 = x0 + Tile < a.w ? x0 + Tile : a.w;
                if ( r == 90 ) {
                    for ( int x = x0; x < x1; ++x ) {
                        uint16_t* out = dst + size_t( a.x + x ) * PW + PW - a.y - y1;
                        for ( int y = y1; y > y0; --y )
                            *out++ = src[size_t( y - 1 ) * stride + x];
                    }
                } else { // 270 degrees
                    for ( int x = x0; x < x1; ++x ) {
                        uint16_t* out = dst + size_t( PH - 1 - a.x - x ) * PW + a.y + y0;
                        for ( int y = y0; y < y1; ++y )
                            *out++ = src[size_t( y ) * stride + x];
                    }
                }
            }
        }
    }

    out = physical_rect( r, a );
    return true;
}


// Board-neutral optional accelerator. Full frame only; successful completion
// is synchronous and bit-exact RGB565. A false result may have partially
// modified dst; software MUST overwrite the complete frame before scanout.
struct FrameAccelerator {
    void* user = nullptr;
    bool ( *rotate )( void*, uint16_t* dst, const uint16_t* src, int rotation ) = nullptr;
    uint8_t verified = 0;
    bool disabled = false;
};

enum class PresentPath { Rejected, Software, Accelerated };

inline PresentPath present( FrameAccelerator& accelerator, uint16_t* dst, size_t dn, int r, Rect a,
    const uint16_t* src, size_t sn, int stride, Rect& out, bool prefer_accelerator = true ) {
    if ( !dst || !src || dn < Pixels || !logical_valid( r, a ) || stride < a.w || stride > width( r ) ||
        sn < size_t( a.h - 1 ) * size_t( stride ) + size_t( a.w ) )
        return PresentPath::Rejected;

    if ( r != 0 && a.x == 0 && a.y == 0 && a.w == width( r ) && a.h == height( r ) && stride == a.w &&
        prefer_accelerator && accelerator.rotate && !accelerator.disabled ) {
        const unsigned bit = 1u << unsigned( r / 90 );

        if ( accelerator.rotate( accelerator.user, dst, src, r ) ) {
            bool same = true;

            if ( !( accelerator.verified & bit ) ) {
                for ( int y = 0; y < a.h && same; ++y )
                    for ( int x = 0; x < a.w; ++x ) {
                        const Point p = physical( r, { x, y } );
                        if ( dst[size_t( p.y ) * PW + p.x] != src[size_t( y ) * stride + x] ) {
                            same = false;
                            break;
                        }
                    }
            }

            if ( same ) {
                accelerator.verified |= uint8_t( bit );
                out = { 0, 0, PW, PH };
                return PresentPath::Accelerated;
            }
        }

        accelerator.disabled = true;
    }

    return copy_damage( dst, dn, r, a, src, sn, stride, out ) ? PresentPath::Software : PresentPath::Rejected;
}

// Native portrait: the entire logical row is already in panel order. Submit
// the complete band directly from the registered frame, even for narrow damage.
// Rotated modes continue to use persistent physical staging.
inline const uint16_t* portrait_band( const uint16_t* frame, size_t count, int r, Rect damage, Rect& out ) {
    if ( !frame || count < Pixels || r != 0 || !logical_valid( r, damage ) ) return nullptr;
    out = { 0, damage.y, PW, damage.h };
    return frame + size_t( damage.y ) * PW;
}

// Two driver-owned scanout pages. A submitted page and the old front are
// both immutable until a post-submit DMA refresh completes. On timeout
// neither is writable; the platform must use a separate scratch buffer.
class ScanoutPages {
    uint16_t* pages_[2] = {};
    unsigned front_ = 0;
    bool pending_ = false, failed_ = false;

public:

    bool init( uint16_t* a, uint16_t* b ) {
        if ( !a || !b || a == b ) return false;
        pages_[0] = a;
        pages_[1] = b;
        front_ = 0;
        pending_ = failed_ = false;
        return true;
    }

    bool ready() const { return pages_[0] && !failed_; }

    uint16_t* writable() const { return ready() && !pending_ ? pages_[front_ ^ 1u] : nullptr; }

    const uint16_t* front() const { return ready() ? pages_[front_] : nullptr; }

    bool submit( const uint16_t* page ) {
        if ( !page || page != writable() ) return false;
        pending_ = true;
        return true;
    }

    bool complete() {
        if ( !ready() || !pending_ ) return false;
        front_ ^= 1u;
        pending_ = false;
        return true;
    }

    void fault() {
        failed_ = true;
        pending_ = false;
    }
};

// RTC RX8130CE: seconds, minutes, hours BCD; VLF marks invalid clock.
struct Clock {
    int h, m, s;
};

inline bool bcd( uint8_t raw, int max, int& out ) {
    if ( ( raw & 15 ) > 9 || ( raw >> 4 ) > 9 ) return false;

    const int n = ( raw >> 4 ) * 10 + ( raw & 15 );
    if ( n > max ) return false;
    out = n;
    return true;
}

inline bool clock_decode( const uint8_t* v, uint8_t flag, Clock& out ) {
    Clock c{};

    if ( !v || ( flag & 2 ) || ( v[0] & 0x80 ) || ( v[1] & 0x80 ) || ( v[2] & 0xc0 ) ||
        !bcd( v[0], 59, c.s ) || !bcd( v[1], 59, c.m ) || !bcd( v[2], 23, c.h ) )
        return false;

    out = c;
    return true;
}

// INA226 raw bus voltage LSB 1.25mV; shunt LSB 2.5uV (board 5mOhm, if verified).
inline int bus_mv( uint16_t raw ) {
    return ( int( raw ) * 5 + 2 ) / 4;
}

inline int shunt_uv( uint16_t raw ) {
    const int v = int16_t( raw );
    return v * 5 / 2;
}

inline uint32_t capacity_mib( uint64_t blocks, uint32_t sector ) {
    if ( !sector || blocks > UINT64_MAX / sector ) return 0;
    uint64_t n = blocks * sector / 1048576u;
    return n > UINT32_MAX ? UINT32_MAX : uint32_t( n );
}

// Card I/O is confined to a dedicated directory, no absolute paths or traversal.
inline bool storage_path( const char* root, const char* path, char* out, size_t cap ) {
    if ( !root || !path || !out || !cap ) return false;

    // The existing ABI uses absolute-looking virtual paths. Strip exactly one slash.
    if ( *path == '/' ) ++path;
    if ( !*path ) return false;

    const char* segment = path;

    for ( const char* p = path;; ++p ) {
        const unsigned char ch = *p;
        if ( ch == '/' || ch == 0 ) {
            size_t n = size_t( p - segment );
            if ( !n || p[-1] == '.' || p[-1] == ' ' ) return false;
            if ( !ch ) break;
            segment = p + 1;
        } else if ( ch < 32 || ch == 127 || ch == '\\' || ch == ':' || ch == '*' || ch == '?' || ch == '"' ||
            ch == '<' || ch == '>' || ch == '|' )
            return false;
    }

    const int n = snprintf( out, cap, "%s/%s", root, path );
    return n >= 0 && size_t( n ) < cap;
}

inline float peak( const int16_t* s, size_t count ) {
    int32_t p = 0;

    for ( size_t i = 0; s && i < count; ++i ) {
        int32_t a = s[i];
        if ( a < 0 ) a = -a;
        if ( a > p ) p = a;
    }

    return float( p ) / 32768.0f;
}

struct Tone {
    uint32_t phase = 0, step = 0, remaining = 0;
};

constexpr int AudioRate = 16000;

inline bool tone_begin( Tone& t, int hz, int ms ) {
    if ( hz < 20 || hz > AudioRate / 2 || ms <= 0 || ms > 5000 ) return false;
    t = { 0, uint32_t( ( uint64_t( hz ) << 32 ) / AudioRate ), uint32_t( ms ) * AudioRate / 1000 };
    return true;
}

// A low-amplitude triangle wave, stereo interleaved, bounded for codec task.
inline size_t tone_pcm( Tone& t, int16_t* dst, size_t frames ) {
    if ( !dst ) return 0;
    if ( frames > t.remaining ) frames = t.remaining;

    for ( size_t i = 0; i < frames; ++i ) {
        int32_t x = int32_t( t.phase >> 20 );
        int16_t v = int16_t( x < 2048 ? 2 * x - 2048 : 6144 - 2 * x );

        dst[i * 2] = v;
        dst[i * 2 + 1] = v;
        t.phase += t.step;
    }

    t.remaining -= uint32_t( frames );
    return frames;
}


// Clock/power data are only reported when a real read succeeded.
struct Readiness {
    bool video = false, touch = false, imu = false, rtc = false, power = false, sd = false, speaker = false,
         mic = false, wifi = false, camera = false, usb = false, rs485 = false;
};

// A runtime transport fault is sticky until the owner reboots. Driver event
// tasks can signal it, but late Wi-Fi/BLE callbacks cannot re-enable the link.
class RadioGate {
    std::atomic<bool> failed_{ false };

public:

    void fail() { failed_.store( true ); }

    bool failed() const { return failed_.load(); }

    bool ready( bool initialized ) const { return initialized && !failed(); }
};

enum class SharedPort : uint8_t { Idle, UsbHost, Rs485 };

inline bool claim( SharedPort& state, SharedPort wanted ) {
    if ( wanted == SharedPort::Idle || state != SharedPort::Idle ) return false;
    state = wanted;
    return true;
}
}
