//
//  ####  ##### ####  ####  ##### #   #
//  #   #   #   #   # #   #   #   ## ##
//  ####    #   #   # #   #   #   # # #
//  #  #    #   #   # #   #   #   #   #
//  #   # ##### ####  ####  ##### #   #
//
//  PocketOS - riddim - v2 - project codec
//

#pragma once
// Includes
#include "song_store.h"
namespace riddim::v2 {
// Versioned little-endian local project, independent of C++ layout. The
// supported workspace packages one generated kick and one optional PCM16
// import; unknown external assets are rejected rather than silently remapped.
class ProjectCodec {
public:
    static constexpr size_t max_bytes = 110000, max_pcm = 32768;

    struct Assets {
        SampleId kick{}, import{};
        size_t pcm_offset = 0, pcm_count = 0;
        uint32_t rate = 0, frames = 0;
        uint8_t channels = 0;
    };

    static uint32_t crc( const uint8_t* data, size_t n ) {
        uint32_t v = 0xffffffffu;

        for ( size_t i = 0; i < n; ++i ) {
            v ^= data[i];
            for ( unsigned j = 0; j < 8; ++j )
                v = ( v >> 1 ) ^ ( ( v & 1 ) ? 0xedb88320u : 0 );
        }

        return ~v;
    }

    static Result encode( const SongStore& s, SampleId kick, SampleId imported, const int16_t* pcm,
        size_t count, uint8_t* output, size_t capacity, size_t& size ) {
        if ( !output || capacity < 16 || count > max_pcm || ( count && !pcm ) ||
            validateSong( s ) != Result::Ok )
            return Result::Invalid;

        Assets a{};
        if ( !assets( s, kick, imported, count, a ) ) return Result::Invalid;

        Writer w{ output, capacity };
        w.u32( 0x50325652u );
        w.u16( 1 );
        w.u16( 0 );
        w.u32( kick.value );
        w.u32( imported.value );
        w.u32( uint32_t( count ) );
        w.text( s.name_ );
        w.u16( s.bpm_ );
        w.u16( uint16_t( s.master_.gain_centidb ) );
        w.u8( s.master_.mute );
        w.u32( s.next_sample_ );
        w.u32( s.next_instrument_ );
        w.u32( s.next_channel_ );
        w.u32( s.next_pattern_ );
        w.u16( uint16_t( s.samples_.count ) );
        w.u16( uint16_t( s.instruments_.count ) );
        w.u16( uint16_t( s.channels_.count ) );
        w.u16( uint16_t( s.patterns_.count ) );
        w.u16( uint16_t( s.orders_.count ) );

        for ( size_t i = 0; i < s.samples_.count; ++i ) {
            auto& x = s.samples_.items[i];
            w.u32( x.id.value );
            w.text( x.name );
            w.text( x.asset );
            w.u32( x.frames );
            w.u32( x.sample_rate );
            w.u8( x.channels );
        }

        for ( size_t n = 0; n < s.instruments_.count; ++n ) {
            auto& x = s.instruments_.items[n];
            w.u32( x.id.value );
            w.text( x.name );
            w.u8( uint8_t( x.type ) );

            if ( x.type == InstrumentType::Synth ) {
                auto& p = x.synth;
                w.u8( uint8_t( p.waveform ) );
                w.u16( p.cutoff_hz );
                w.u16( p.resonance_permille );
                w.u16( p.envelope.attack_ms );
                w.u16( p.envelope.decay_ms );
                w.u16( p.envelope.sustain_permille );
                w.u16( p.envelope.release_ms );
            } else if ( x.type == InstrumentType::Bank ) {
                auto& p = x.bank;
                w.text( p.bank );
                w.u8( p.bank_msb );
                w.u8( p.bank_lsb );
                w.u8( p.program );
                w.u8( p.percussion );
            } else {
                auto& p = x.sample;
                w.u32( p.sample.value );
                w.u32( p.start_frame );
                w.u32( p.end_frame );
                w.u8( p.root_note );
                w.u8( uint8_t( p.pitch_semitones ) );
                w.u16( uint16_t( p.gain_centidb ) );
                w.u16( p.release_ms );
                w.u8( uint8_t( p.mode ) );
            }
        }

        for ( size_t i = 0; i < s.channels_.count; ++i ) {
            auto& x = s.channels_.items[i];
            w.u32( x.id.value );
            w.text( x.name );
            w.u32( x.instrument.value );
            w.u16( uint16_t( x.mix.gain_centidb ) );
            w.u16( uint16_t( x.mix.pan_permille ) );
            w.u8( x.mix.mute );
            w.u8( x.mix.solo );
        }

        for ( size_t i = 0; i < s.patterns_.count; ++i ) {
            auto& p = s.patterns_.items[i];
            w.u32( p.pattern.id.value );
            w.text( p.pattern.name );
            w.u16( p.pattern.steps );
            w.u16( uint16_t( p.events.count ) );

            for ( size_t j = 0; j < p.events.count; ++j ) {
                auto& e = p.events.items[j];
                w.u32( e.channel.value );
                w.u32( e.tick );
                w.u8( uint8_t( e.type ) );
                w.u8( e.pitch );
                w.u8( e.velocity );
                w.u32( e.duration );
            }
        }

        for ( size_t i = 0; i < s.orders_.count; ++i ) {
            auto& x = s.orders_.items[i];
            w.u32( x.pattern.value );
            w.u8( x.repeats );
        }

        for ( size_t i = 0; i < count; ++i )
            w.u16( uint16_t( pcm[i] ) );

        if ( !w.ok || w.pos > max_bytes - 4 ) return Result::Capacity;
        w.u32( crc( output, w.pos ) );
        if ( !w.ok ) return Result::Capacity;
        size = w.pos;
        return Result::Ok;
    }

    // scratch is caller-owned and may change on error. The live song and PCM
    // are not touched. On success a.pcm_offset locates verified packed PCM.
    static Result decode( const uint8_t* data, size_t bytes, SongStore& scratch, Assets& out ) {
        if ( !data || bytes < 24 || bytes > max_bytes ) return Result::Invalid;

        Reader check{ data + bytes - 4, 4 };
        if ( check.u32() != crc( data, bytes - 4 ) ) return Result::Invalid;

        Reader r{ data, bytes - 4 };
        if ( r.u32() != 0x50325652u || r.u16() != 1 || r.u16() != 0 ) return Result::Unsupported;

        const SampleId kick{ r.u32() }, imported{ r.u32() };
        const size_t count = r.u32();

        if ( count > max_pcm ) return Result::Capacity;

        auto& s = scratch;
        r.text( s.name_ );
        s.bpm_ = r.u16();
        s.master_.gain_centidb = r.i16();
        s.master_.mute = r.boolean();
        s.next_sample_ = r.u32();
        s.next_instrument_ = r.u32();
        s.next_channel_ = r.u32();
        s.next_pattern_ = r.u32();

        const size_t ns = r.u16(), ni = r.u16(), nc = r.u16(), np = r.u16(), no = r.u16();

        if ( ns > SongStore::sample_capacity || ni > SongStore::instrument_capacity ||
            nc > SongStore::channel_capacity || np > SongStore::pattern_capacity ||
            no > SongStore::order_capacity )
            return Result::Capacity;

        s.samples_.count = ns;
        s.instruments_.count = ni;
        s.channels_.count = nc;
        s.patterns_.count = np;
        s.orders_.count = no;

        for ( size_t i = 0; i < ns; ++i ) {
            auto& x = s.samples_.items[i];
            x = {};
            x.id = { r.u32() };
            r.text( x.name );
            r.text( x.asset );
            x.frames = r.u32();
            x.sample_rate = r.u32();
            x.channels = r.u8();
            if ( s.next_sample_ && x.id.value >= s.next_sample_ ) return Result::Invalid;
        }

        for ( size_t n = 0; n < ni; ++n ) {
            auto& x = s.instruments_.items[n];
            x = {};
            x.id = { r.u32() };
            r.text( x.name );
            x.type = InstrumentType( r.u8() );

            if ( x.type == InstrumentType::Synth ) {
                auto& p = x.synth;
                p.waveform = Waveform( r.u8() );
                p.cutoff_hz = r.u16();
                p.resonance_permille = r.u16();
                p.envelope = { r.u16(), r.u16(), r.u16(), r.u16() };
            } else if ( x.type == InstrumentType::Bank ) {
                auto& p = x.bank;
                r.text( p.bank );
                p.bank_msb = r.u8();
                p.bank_lsb = r.u8();
                p.program = r.u8();
                p.percussion = r.boolean();
            } else if ( x.type == InstrumentType::Sample ) {
                auto& p = x.sample;
                p.sample = { r.u32() };
                p.start_frame = r.u32();
                p.end_frame = r.u32();
                p.root_note = r.u8();
                p.pitch_semitones = r.i8();
                p.gain_centidb = r.i16();
                p.release_ms = r.u16();
                p.mode = SampleMode( r.u8() );
            } else
                return Result::Invalid;

            if ( s.next_instrument_ && x.id.value >= s.next_instrument_ ) return Result::Invalid;
        }

        for ( size_t i = 0; i < nc; ++i ) {
            auto& x = s.channels_.items[i];
            x = {};
            x.id = { r.u32() };
            r.text( x.name );
            x.instrument = { r.u32() };
            x.mix.gain_centidb = r.i16();
            x.mix.pan_permille = r.i16();
            x.mix.mute = r.boolean();
            x.mix.solo = r.boolean();
            if ( s.next_channel_ && x.id.value >= s.next_channel_ ) return Result::Invalid;
        }

        for ( size_t i = 0; i < np; ++i ) {
            auto& p = s.patterns_.items[i];
            p.pattern = {};
            p.pattern.id = { r.u32() };
            r.text( p.pattern.name );
            p.pattern.steps = r.u16();
            p.events.count = r.u16();
            if ( p.events.count > SongStore::event_capacity ) return Result::Capacity;
            if ( s.next_pattern_ && p.pattern.id.value >= s.next_pattern_ ) return Result::Invalid;

            for ( size_t j = 0; j < p.events.count; ++j ) {
                auto& e = p.events.items[j];
                e = { { r.u32() }, r.u32(), EventType( r.u8() ), r.u8(), r.u8(), r.u32() };
            }
        }

        for ( size_t i = 0; i < no; ++i )
            s.orders_.items[i] = { { r.u32() }, r.u8() };

        Assets a{};

        if ( !r.ok || r.pos > r.size || r.size - r.pos != count * 2 || validateSong( s ) != Result::Ok ||
            !assets( s, kick, imported, count, a ) )
            return Result::Invalid;

        a.pcm_offset = r.pos;
        out = a;
        return Result::Ok;
    }

    static void copyPcm( const uint8_t* data, const Assets& a, int16_t* out ) {
        Reader r{ data + a.pcm_offset, a.pcm_count * 2 };
        for ( size_t i = 0; i < a.pcm_count; ++i )
            out[i] = r.i16();
    }

private:

    struct Writer {
        uint8_t* data;
        size_t size, pos = 0;
        bool ok = true;

        void u8( uint8_t n ) {
            if ( pos >= size ) {
                ok = false;
                return;
            }
            data[pos++] = n;
        }

        void u16( uint16_t n ) {
            u8( uint8_t( n ) );
            u8( uint8_t( n >> 8 ) );
        }

        void u32( uint32_t n ) {
            u16( uint16_t( n ) );
            u16( uint16_t( n >> 16 ) );
        }

        template <size_t N> void text( const Text<N>& s ) {
            size_t n = 0;

            while ( n < N && s.value[n] )
                ++n;

            u8( uint8_t( n ) );

            for ( size_t i = 0; i < n; ++i )
                u8( uint8_t( s.value[i] ) );
        }
    };

    struct Reader {
        const uint8_t* data;
        size_t size, pos = 0;
        bool ok = true;

        uint8_t u8() {
            if ( pos >= size ) {
                ok = false;
                return 0;
            }
            return data[pos++];
        }

        uint16_t u16() {
            const uint16_t a = u8(), b = u8();
            return a | ( b << 8 );
        }

        uint32_t u32() {
            const uint32_t a = u16(), b = u16();
            return a | ( b << 16 );
        }

        int16_t i16() {
            const uint16_t n = u16();
            return int16_t( n < 32768 ? int32_t( n ) : int32_t( n ) - 65536 );
        }

        int8_t i8() {
            const uint8_t n = u8();
            return int8_t( n < 128 ? int( n ) : int( n ) - 256 );
        }

        bool boolean() {
            auto n = u8();
            if ( n > 1 ) ok = false;
            return n != 0;
        }

        template <size_t N> void text( Text<N>& s ) {
            const size_t n = u8();

            if ( !n || n >= N ) {
                ok = false;
                s = {};
                return;
            }

            s = {};

            for ( size_t i = 0; i < n; ++i ) {
                auto c = u8();
                if ( !c ) ok = false;
                s.value[i] = char( c );
            }
        }
    };

    static bool equal( const char* a, const char* b ) {
        while ( *a && *a == *b ) {
            ++a;
            ++b;
        }
        return *a == *b;
    }

    static bool assets( const SongStore& s, SampleId kick, SampleId imported, size_t count, Assets& a ) {
        Sample k{}, i{};

        if ( !kick || findSample( s, kick, k ) != Result::Ok || !equal( k.asset.value, "builtin:kick" ) ||
            k.frames != 7680 || k.sample_rate != 16000 || k.channels != 1 ||
            s.sampleCount() != ( imported ? 2u : 1u ) )
            return false;

        if ( imported ) {
            if ( imported == kick || findSample( s, imported, i ) != Result::Ok ||
                !equal( i.asset.value, "apps/riddim-sample.wav" ) ||
                uint64_t( i.frames ) * i.channels != count || !count )
                return false;
        } else if ( count )
            return false;

        a.kick = kick;
        a.import = imported;
        a.pcm_count = count;
        a.frames = i.frames;
        a.rate = i.sample_rate;
        a.channels = i.channels;
        return true;
    }
};
}
