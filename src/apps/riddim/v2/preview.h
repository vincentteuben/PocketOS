//
//  ####  ##### ####  ####  ##### #   #
//  #   #   #   #   # #   #   #   ## ##
//  ####    #   #   # #   #   #   # # #
//  #  #    #   #   # #   #   #   #   #
//  #   # ##### ####  ####  ##### #   #
//
//  PocketOS - riddim - v2 - preview
//

#pragma once
// Includes
#include "song_store.h"
#include "synth_runtime.h"
#include "sample_runtime.h"

namespace riddim::v2 {
// Original local approximations, not a General MIDI soundfont or hardware bank.
inline constexpr const char* local_bank_key = "RIDDIM.INTERNAL.V1";
inline constexpr const char* preset_names[] = {
    "Soft Keys", "Bright Keys", "Organ", "Pluck", "Bass", "Strings", "Lead", "Noise" };
inline constexpr unsigned preset_count = sizeof( preset_names ) / sizeof( preset_names[0] );

inline bool sameText( const char* a, const char* b ) {
    if ( !a || !b ) return false;

    while ( *a && *a == *b ) {
        ++a;
        ++b;
    }

    return *a == *b;
}

// A second, GM-numbered procedural bank, not a GM-compliant soundfont.
// The original bank key and program numbers remain stable.
inline constexpr const char* mapped_bank_key = "RIDDIM.GM_MAP.V1";
inline constexpr const char* bank_groups[] = { "Piano", "Chromatic Percussion", "Organ", "Guitar", "Bass",
    "Strings", "Ensemble", "Brass", "Reed", "Pipe", "Synth Lead", "Synth Pad", "Synth FX", "Ethnic",
    "Percussive", "Sound FX" };
inline constexpr const char* mapped_names[] = { "Acoustic Grand Piano", "Bright Acoustic Piano",
    "Electric Grand Piano", "Honky-tonk Piano", "Electric Piano 1", "Electric Piano 2", "Harpsichord",
    "Clavinet", "Celesta", "Glockenspiel", "Music Box", "Vibraphone", "Marimba", "Xylophone", "Tubular Bells",
    "Dulcimer", "Drawbar Organ", "Percussive Organ", "Rock Organ", "Church Organ", "Reed Organ", "Accordion",
    "Harmonica", "Tango Accordion", "Nylon Guitar", "Steel Guitar", "Jazz Guitar", "Clean Guitar",
    "Muted Guitar", "Overdriven Guitar", "Distortion Guitar", "Guitar Harmonics", "Acoustic Bass",
    "Finger Bass", "Pick Bass", "Fretless Bass", "Slap Bass 1", "Slap Bass 2", "Synth Bass 1", "Synth Bass 2",
    "Violin", "Viola", "Cello", "Contrabass", "Tremolo Strings", "Pizzicato Strings", "Orchestral Harp",
    "Timpani", "String Ensemble 1", "String Ensemble 2", "Synth Strings 1", "Synth Strings 2", "Choir Aahs",
    "Voice Oohs", "Synth Voice", "Orchestra Hit", "Trumpet", "Trombone", "Tuba", "Muted Trumpet",
    "French Horn", "Brass Section", "Synth Brass 1", "Synth Brass 2", "Soprano Sax", "Alto Sax", "Tenor Sax",
    "Baritone Sax", "Oboe", "English Horn", "Bassoon", "Clarinet", "Piccolo", "Flute", "Recorder",
    "Pan Flute", "Blown Bottle", "Shakuhachi", "Whistle", "Ocarina", "Square Lead", "Saw Lead",
    "Calliope Lead", "Chiff Lead", "Charang Lead", "Voice Lead", "Fifths Lead", "Bass + Lead", "New Age Pad",
    "Warm Pad", "Polysynth Pad", "Choir Pad", "Bowed Pad", "Metallic Pad", "Halo Pad", "Sweep Pad", "Rain",
    "Soundtrack", "Crystal", "Atmosphere", "Brightness", "Goblins", "Echoes", "Sci-Fi", "Sitar", "Banjo",
    "Shamisen", "Koto", "Kalimba", "Bagpipe", "Fiddle", "Shanai", "Tinkle Bell", "Agogo", "Steel Drums",
    "Woodblock", "Taiko Drum", "Melodic Tom", "Synth Drum", "Reverse Cymbal", "Guitar Fret Noise",
    "Breath Noise", "Seashore", "Bird Tweet", "Telephone Ring", "Helicopter", "Applause", "Gunshot" };
static_assert( sizeof( mapped_names ) / sizeof( *mapped_names ) == 128, "program count" );

inline unsigned bankCount( const BankPatch& b ) {
    if ( !b.bank.valid() || b.bank_msb || b.bank_lsb || b.percussion ) return 0;
    return sameText( b.bank.value, mapped_bank_key ) ? 128u
        : sameText( b.bank.value, local_bank_key )   ? preset_count
                                                     : 0u;
}

inline const char* bankName( const BankPatch& b ) {
    const unsigned count = bankCount( b );
    return b.program < count ? ( count == 128 ? mapped_names[b.program] : preset_names[b.program] )
                             : "UNAVAILABLE";
}

inline bool mappedPreset( uint8_t program, SynthPatch& out ) {
    if ( program >= 128 ) return false;

    static constexpr SynthPatch groups[] = { { Waveform::Triangle, 3300, 80, { 2, 350, 240, 200 } },
        { Waveform::Sine, 6500, 90, { 1, 550, 60, 350 } },
        { Waveform::Square, 3500, 100, { 5, 80, 900, 100 } },
        { Waveform::Triangle, 3000, 150, { 2, 180, 120, 100 } },
        { Waveform::Saw, 550, 160, { 3, 150, 650, 90 } },
        { Waveform::Saw, 2100, 180, { 130, 350, 720, 420 } },
        { Waveform::Triangle, 2400, 90, { 180, 500, 700, 600 } },
        { Waveform::Saw, 2500, 350, { 25, 180, 750, 180 } },
        { Waveform::Square, 1700, 220, { 20, 120, 750, 170 } },
        { Waveform::Sine, 4200, 100, { 25, 170, 850, 180 } },
        { Waveform::Saw, 6500, 400, { 4, 100, 850, 180 } },
        { Waveform::Triangle, 1700, 200, { 500, 600, 700, 1100 } },
        { Waveform::Noise, 3200, 350, { 350, 650, 500, 800 } },
        { Waveform::Triangle, 2400, 260, { 3, 170, 200, 280 } },
        { Waveform::Sine, 950, 180, { 1, 130, 0, 180 } },
        { Waveform::Noise, 4800, 180, { 50, 250, 300, 450 } } };
    const unsigned g = program / 8, v = program % 8;

    out = groups[g];

    // Distinct per-program timbres within each family, deterministic and bounded.
    out.cutoff_hz = uint16_t( out.cutoff_hz + v * ( g == 4 ? 90 : 270 ) );
    out.resonance_permille = uint16_t( out.resonance_permille + v * 45 );
    out.envelope.decay_ms = uint16_t( out.envelope.decay_ms + v * 23 );
    out.envelope.release_ms = uint16_t( out.envelope.release_ms + v * 31 );
    if ( g == 10 && v == 0 ) out.waveform = Waveform::Square;
    if ( g == 0 && v >= 4 ) out.waveform = v == 4 ? Waveform::Sine : Waveform::Square;
    if ( g == 14 && v >= 5 ) out.waveform = Waveform::Noise;
    return true;
}

inline bool bankPreset( const BankPatch& bank, SynthPatch& out ) {
    const unsigned count = bankCount( bank );
    if ( bank.program >= count ) return false;
    if ( count == 128 ) return mappedPreset( bank.program, out );

    static constexpr SynthPatch presets[] = {
        { Waveform::Triangle, 3500, 100, { 2, 180, 250, 180 } },
        { Waveform::Square, 5200, 150, { 3, 180, 400, 120 } },
        { Waveform::Sine, 6500, 0, { 5, 40, 950, 90 } },
        { Waveform::Triangle, 2200, 400, { 1, 100, 100, 80 } },
        { Waveform::Saw, 500, 450, { 3, 140, 600, 90 } },
        { Waveform::Saw, 1800, 150, { 180, 500, 650, 500 } },
        { Waveform::Square, 6500, 400, { 5, 80, 850, 180 } },
        { Waveform::Noise, 5500, 100, { 0, 85, 0, 60 } },
    };
    out = presets[bank.program];
    return true;
}

using SampleResolver = bool ( * )( void*, SampleId, PcmAsset& );

struct PreviewReport {
    size_t frames = 0;
    Level channels[SongStore::channel_capacity]{};
    Level master{};
};

// Temporary bounded clip adapter for the EXISTING PCM submission API. Not the
// production V2 Player or a continuous stream. All scheduling uses exact
// frame boundaries, with distinct voice IDs and stereo mixing. For a loop
// preview first warm up one cycle, then emit the second; the device repeats
// that fixed clip, so future cross-cycle state is not continuous.
class PreviewRenderer {
public:
    static constexpr uint32_t rate = 16000;
    static constexpr size_t max_frames = 64000;
    static constexpr size_t max_schedule = 1024;

    Result render( const SongView& song, PatternId pattern, bool arrangement, bool loop, int16_t* out,
        size_t capacity, PreviewReport& report, SampleResolver resolve = nullptr, void* user = nullptr ) {
        if ( !out || !capacity || capacity > max_frames || validateSong( song ) != Result::Ok )
            return Result::Invalid;
        if ( song.channelCount() > SongStore::channel_capacity ) return Result::Capacity;
        if ( arrangement && loop ) return Result::Unsupported;

        uint64_t ticks = 0;
        Pattern p{};

        if ( arrangement ) {
            if ( !song.orderCount() ) return Result::NotFound;
            const auto r = orderTicks( song, ticks );
            if ( r != Result::Ok ) return r;
        } else {
            if ( findPattern( song, pattern, p ) != Result::Ok ) return Result::NotFound;
            ticks = p.lengthTicks();
        }

        Frame total = 0, skip = 0;

        if ( !frameAtTick( ticks * ( loop ? 2u : 1u ), rate, song.bpm(), total ) ||
            ( loop && !frameAtTick( ticks, rate, song.bpm(), skip ) ) || total <= skip ||
            total - skip > capacity )
            return Result::Capacity;

        const auto count = unsigned( song.channelCount() );
        bool solo = false;

        for ( unsigned c = 0; c < count; ++c ) {
            if ( song.channelAt( c, channels_[c] ) != Result::Ok ) return Result::Invalid;
            solo |= channels_[c].mix.solo;

            Instrument inst{};
            if ( findInstrument( song, channels_[c].instrument, inst ) != Result::Ok ) return Result::Invalid;
            synths_[c].panic( 0 );
            samples_[c].panic( 0 );

            if ( inst.type == InstrumentType::Sample ) {
                Sample meta{};
                PcmAsset asset{};

                if ( findSample( song, inst.sample.sample, meta ) != Result::Ok || !resolve ||
                    !resolve( user, meta.id, asset ) )
                    return Result::Unavailable;

                const auto r = samples_[c].prepare( { rate }, inst.sample, meta, asset, 4 );
                if ( r != Result::Ok ) return r;
                runtime_[c] = &samples_[c];
            } else {
                SynthPatch patch = inst.synth;

                if ( inst.type == InstrumentType::Bank && !bankPreset( inst.bank, patch ) )
                    return Result::Unavailable;

                const auto r = synths_[c].prepare( { rate }, patch, 4 );
                if ( r != Result::Ok ) return r;
                runtime_[c] = &synths_[c];
            }
        }

        schedule_count_ = 0;
        serial_ = 0;

        uint64_t base = 0;

        if ( arrangement ) {
            for ( size_t n = 0; n < song.orderCount(); ++n ) {
                OrderEntry entry{};
                song.orderAt( n, entry );
                findPattern( song, entry.pattern, p );

                for ( unsigned rep = 0; rep < entry.repeats; ++rep ) {
                    const auto r = append( song, p, base, total, count );
                    if ( r != Result::Ok ) return r;
                    base += p.lengthTicks();
                }
            }
        } else {
            const auto r = append( song, p, 0, total, count );
            if ( r != Result::Ok ) return r;

            if ( loop ) {
                const auto r2 = append( song, p, ticks, total, count );
                if ( r2 != Result::Ok ) return r2;
            }
        }

        for ( size_t i = 1; i < schedule_count_; ++i ) {
            const auto x = schedule_[i];
            size_t j = i;

            while ( j && before( x, schedule_[j - 1] ) ) {
                schedule_[j] = schedule_[j - 1];
                --j;
            }

            schedule_[j] = x;
        }

        float left[SongStore::channel_capacity]{}, right[SongStore::channel_capacity]{};

        for ( unsigned c = 0; c < count; ++c ) {
            const auto m = channels_[c].mix;
            const float gain = m.mute || ( solo && !m.solo ) ? 0.0f : powf( 10.0f, m.gain_centidb / 2000.0f );

            left[c] = gain * ( m.pan_permille > 0 ? 1 - m.pan_permille / 1000.0f : 1 );
            right[c] = gain * ( m.pan_permille < 0 ? 1 + m.pan_permille / 1000.0f : 1 );
        }

        const float master = song.master().mute ? 0 : powf( 10.0f, song.master().gain_centidb / 2000.0f );
        PreviewReport result{};

        result.frames = size_t( total - skip );
        result.master.available = true;

        for ( unsigned c = 0; c < count; ++c )
            result.channels[c].available = true;

        int64_t peaks[SongStore::channel_capacity + 1][2]{};
        size_t next = 0, at = 0;
        Frame frame = 0;

        while ( frame < total ) {
            while ( next < schedule_count_ && schedule_[next].frame == frame ) {
                const auto& e = schedule_[next++];
                auto* r = runtime_[e.channel];

                if ( e.kind == On ) {
                    const auto status = r->noteOn( e.voice, e.pitch, e.velocity, frame );
                    if ( status != Result::Ok ) return status;
                } else if ( e.kind == Off )
                    r->noteOff( e.voice, frame );
                else
                    r->releaseAll( frame );
            }

            Frame end = frame + 64;
            if ( end > total ) end = total;
            if ( frame < skip && end > skip ) end = skip;
            if ( next < schedule_count_ && schedule_[next].frame < end ) end = schedule_[next].frame;

            const size_t n = size_t( end - frame );
            int64_t mix[64][2]{};

            for ( unsigned c = 0; c < count; ++c ) {
                StereoFrame block[64];
                runtime_[c]->render( block, n );

                for ( size_t i = 0; i < n; ++i ) {
                    const int64_t l = int64_t( double( block[i].left ) * left[c] ),
                                  r = int64_t( double( block[i].right ) * right[c] );
                    mix[i][0] += l;
                    mix[i][1] += r;

                    if ( frame >= skip ) {
                        peak( peaks[c][0], l );
                        peak( peaks[c][1], r );
                    }
                }
            }

            if ( frame >= skip )
                for ( size_t i = 0; i < n; ++i ) {
                    const int64_t l = int64_t( double( mix[i][0] ) * master ),
                                  r = int64_t( double( mix[i][1] ) * master );
                    peak( peaks[count][0], l );
                    peak( peaks[count][1], r );
                    out[at++] = pcm( l );
                    out[at++] = pcm( r );
                }

            frame = end;
        }

        for ( unsigned c = 0; c < count; ++c )
            levels( result.channels[c], peaks[c] );

        levels( result.master, peaks[count] );

        for ( unsigned c = 0; c < count; ++c )
            runtime_[c]->panic( total );

        report = result;
        return Result::Ok;
    }

private:

    enum Kind : uint8_t { Off, Release, On };

    struct Scheduled {
        Frame frame = 0;
        VoiceId voice{};
        uint8_t channel = 0;
        Kind kind = Off;
        uint8_t pitch = 0, velocity = 0;
    };

    static bool before( const Scheduled& a, const Scheduled& b ) {
        return a.frame < b.frame ||
            ( a.frame == b.frame && ( a.kind < b.kind || ( a.kind == b.kind && a.channel < b.channel ) ) );
    }

    Result append( const SongView& song, const Pattern& p, uint64_t base, Frame total, unsigned count ) {
        size_t n = 0;
        if ( song.eventCount( p.id, n ) != Result::Ok ) return Result::Invalid;

        for ( size_t j = 0; j < n; ++j ) {
            Event e{};
            if ( song.eventAt( p.id, j, e ) != Result::Ok ) return Result::Invalid;

            unsigned c = 0;

            while ( c < count && channels_[c].id != e.channel )
                ++c;

            if ( c == count ) return Result::Invalid;

            Frame start = 0, end = 0;
            if ( !frameAtTick( base + e.tick, rate, song.bpm(), start ) ) return Result::Invalid;
            if ( start >= total ) continue;

            if ( e.type == EventType::Release ) {
                if ( schedule_count_ == max_schedule ) return Result::Capacity;
                schedule_[schedule_count_++] = { start, {}, uint8_t( c ), Release };
                continue;
            }

            if ( !frameAtTick( base + e.tick + e.duration, rate, song.bpm(), end ) ) return Result::Invalid;
            if ( end <= start ) end = start + 1;
            if ( schedule_count_ == max_schedule ) return Result::Capacity;

            const VoiceId id{ ++serial_ };
            schedule_[schedule_count_++] = { start, id, uint8_t( c ), On, e.pitch, e.velocity };

            if ( end < total ) {
                if ( schedule_count_ == max_schedule ) return Result::Capacity;
                schedule_[schedule_count_++] = { end, id, uint8_t( c ), Off };
            }
        }

        return Result::Ok;
    }

    static void peak( int64_t& p, int64_t x ) {
        if ( x < 0 ) x = -x;
        if ( x > p ) p = x;
    }

    static int16_t pcm( int64_t x ) {
        x /= 32768;
        return int16_t( x > 32767 ? 32767 : x < -32768 ? -32768 : x );
    }

    static int16_t db( int64_t x ) {
        if ( !x ) return -9600;
        const float v = 2000 * log10f( float( x ) / 1073741824.0f );
        return v < -9600 ? -9600 : v > 32767 ? 32767 : int16_t( v );
    }

    static void levels( Level& level, const int64_t* p ) {
        level.peak_left_centidbfs = db( p[0] );
        level.peak_right_centidbfs = db( p[1] );
        level.clipped = p[0] >= 1073741824 || p[1] >= 1073741824;
    }

    Channel channels_[SongStore::channel_capacity]{};
    SynthRuntime synths_[SongStore::channel_capacity]{};
    SampleRuntime samples_[SongStore::channel_capacity]{};
    InstrumentRuntime* runtime_[SongStore::channel_capacity]{};
    Scheduled schedule_[max_schedule]{};
    size_t schedule_count_ = 0;
    uint32_t serial_ = 0;
};
} // namespace riddim::v2
