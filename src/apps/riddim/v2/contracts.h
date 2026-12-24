//
//  ####  ##### ####  ####  ##### #   #
//  #   #   #   #   # #   #   #   ## ##
//  ####    #   #   # #   #   #   # # #
//  #  #    #   #   # #   #   #   #   #
//  #   # ##### ####  ####  ##### #   #
//
//  PocketOS - riddim - v2 - contracts
//

#pragma once

// Includes
#include <stddef.h>
#include <stdint.h>

// RIDDIM V2 application contracts. Deliberately separate from the existing
// riddim::Song/Pattern/Synth and from the PocketOS hardware ABI.
namespace riddim::v2 {

enum class Result : uint8_t { Ok, Invalid, NotFound, Capacity, InUse, Unsupported, Unavailable, Busy };

// Zero is invalid. Nonzero IDs are stable for the lifetime of a song;
// indices are enumeration positions only, not IDs.
template <class Tag> struct Id {
    uint32_t value = 0;

    constexpr explicit operator bool() const { return value != 0; }

    constexpr bool operator==( Id other ) const { return value == other.value; }

    constexpr bool operator!=( Id other ) const { return !( *this == other ); }
};

using ChannelId = Id<struct ChannelTag>;
using InstrumentId = Id<struct InstrumentTag>;
using PatternId = Id<struct PatternTag>;
using SampleId = Id<struct SampleTag>;
using VoiceId = Id<struct VoiceTag>;

template <size_t N> struct Text {
    static_assert( N > 1, "Text needs content and terminator" );
    char value[N]{};

    // Reject empty or overlong strings, never truncate and never change
    // the value on failure. Input must be a readable C string.
    bool assign( const char* source ) {
        if ( !source || !*source ) return false;

        size_t n = 0;

        while ( n < N && source[n] )
            ++n;

        if ( n == N ) return false;

        char copy[N]{};

        for ( size_t i = 0; i < n; ++i )
            copy[i] = source[i];

        for ( size_t i = 0; i < N; ++i )
            value[i] = copy[i];

        return true;
    }

    bool valid() const {
        if ( !value[0] ) return false;

        for ( char c : value )
            if ( !c ) return true;

        return false;
    }
};

using Name = Text<48>; // UTF-8 bytes + NUL
using ResourceKey = Text<96>; // logical resource identity, never an OS pointer

using Tick = uint32_t; // local pattern position or note duration
using Frame = uint64_t; // absolute audio sample-frame position
constexpr unsigned ticks_per_quarter = 96;
constexpr unsigned ticks_per_step = 24; // sixteenth note
constexpr uint16_t default_steps = 16;
constexpr uint16_t max_steps = 256;
constexpr uint16_t min_bpm = 20;
constexpr uint16_t max_bpm = 400;

// Product limits are selected before allocation and fixed for that Song.
// The reference profile is a starting point, not a hardware qualification.
struct Limits {
    uint16_t channels = 8;
    uint16_t instruments = 16;
    uint16_t samples = 16;
    uint16_t patterns = 16;
    uint16_t events_per_pattern = 256;
    uint16_t order_entries = 64;
};

enum class InstrumentType : uint8_t { Synth, Bank, Sample };

enum class Waveform : uint8_t { Sine, Triangle, Saw, Square, Noise };

struct ADSR {
    uint16_t attack_ms = 20;
    uint16_t decay_ms = 240;
    uint16_t sustain_permille = 700;
    uint16_t release_ms = 420;
};

struct SynthPatch {
    Waveform waveform = Waveform::Saw;
    uint16_t cutoff_hz = 6200;
    uint16_t resonance_permille = 650; // normalized control, not filter Q
    ADSR envelope{};
};

struct BankPatch {
    ResourceKey bank{}; // e.g. a provider-independent logical GM bank
    uint8_t bank_msb = 0;
    uint8_t bank_lsb = 0;
    uint8_t program = 0; // MIDI wire 0..127; UI presents 001..128
    bool percussion = false;
};

enum class SampleMode : uint8_t { OneShot, Loop };

// Sample-only amplification must cover a quiet PCM16 microphone recording.
// Mixer/master keep their original +12 dB limit. The project wire field is
// still the existing signed centidB integer; no extra PCM copy is required.
constexpr int16_t sample_gain_min = -9600, sample_gain_max = 9000;

struct SamplePatch {
    SampleId sample{};
    uint32_t start_frame = 0;
    uint32_t end_frame = 0; // exclusive; nonempty interval
    uint8_t root_note = 60; // MIDI middle C; display convention C-4
    int8_t pitch_semitones = 0;
    int16_t gain_centidb = 0;
    uint16_t release_ms = 80;
    SampleMode mode = SampleMode::OneShot;
};

// Persist only the active patch payload. This is a C++ model, not a wire
// record. Never serialize its memory layout, padding or inactive payloads.
struct Instrument {
    InstrumentId id{};
    Name name{};
    InstrumentType type = InstrumentType::Synth;
    SynthPatch synth{};
    BankPatch bank{};
    SamplePatch sample{};
};

struct Sample {
    SampleId id{};
    Name name{};
    ResourceKey asset{}; // stable asset key resolved outside the audio thread
    uint32_t frames = 0;
    uint32_t sample_rate = 44100;
    uint8_t channels = 1; // source PCM channels; 1 or 2
};

struct Mix {
    int16_t gain_centidb = 0; // -9600..+1200; mute is independent
    int16_t pan_permille = 0; // -1000 left, 0 center, +1000 right
    bool mute = false;
    bool solo = false;
};

struct Master {
    int16_t gain_centidb = 0;
    bool mute = false;
};

struct Channel {
    ChannelId id{};
    Name name{};
    InstrumentId instrument{}; // exactly one assignment
    Mix mix{};
};

struct Pattern {
    PatternId id{};
    Name name{};
    uint16_t steps = default_steps;

    constexpr Tick lengthTicks() const { return Tick( steps ) * ticks_per_step; }
};

enum class EventType : uint8_t { Note, Release };

struct Event {
    ChannelId channel{};
    Tick tick = 0;
    EventType type = EventType::Note;
    uint8_t pitch = 60; // MIDI 0..127, C-4 = 60
    uint8_t velocity = 100; // Note: 1..127
    Tick duration = ticks_per_step;
    // Release explicitly releases all gated voices on the channel;
    // pitch, velocity and duration must be zero for Release.
};

struct OrderEntry {
    PatternId pattern{};
    uint8_t repeats = 1; // total plays of pattern, 1..255
};

// All operations in SongView/Song are control-thread operations. Outputs
// from successful queries are value copies; no borrowed collection storage.
// Failed queries/edits leave output values and Song state unchanged.
class SongView {
public:

    virtual ~SongView() = default;

    virtual Limits limits() const = 0;
    virtual Name name() const = 0;
    virtual uint16_t bpm() const = 0;
    virtual Master master() const = 0;

    virtual size_t channelCount() const = 0;
    virtual size_t instrumentCount() const = 0;
    virtual size_t sampleCount() const = 0;
    virtual size_t patternCount() const = 0;
    virtual size_t orderCount() const = 0;

    virtual Result channelAt( size_t index, Channel& out ) const = 0;
    virtual Result instrumentAt( size_t index, Instrument& out ) const = 0;
    virtual Result sampleAt( size_t index, Sample& out ) const = 0;
    virtual Result patternAt( size_t index, Pattern& out ) const = 0;
    virtual Result orderAt( size_t index, OrderEntry& out ) const = 0;
    virtual Result eventCount( PatternId pattern, size_t& out ) const = 0;
    virtual Result eventAt( PatternId pattern, size_t index, Event& out ) const = 0;
};

// IDs in add* inputs must be zero. The implementation allocates a fresh ID
// (never reuse an ID within a song) and returns it on success; update* keeps
// the existing ID. Deleting a referenced item returns InUse, never cascades.
// Pattern events are unique by (channel, tick), sorted by tick then channel
// enumeration-independent ID. putEvent replaces an occupied cell atomically.
class Song : public SongView {
public:
    virtual Result setName( const Name& ) = 0;
    virtual Result setBpm( uint16_t ) = 0;
    virtual Result setMaster( const Master& ) = 0;
    virtual Result addInstrument( const Instrument&, InstrumentId& created ) = 0;
    virtual Result updateInstrument( const Instrument& ) = 0;
    virtual Result removeInstrument( InstrumentId ) = 0;
    virtual Result addSample( const Sample&, SampleId& created ) = 0;
    virtual Result updateSample( const Sample& ) = 0;
    virtual Result removeSample( SampleId ) = 0;
    virtual Result addChannel( const Channel&, ChannelId& created ) = 0;
    virtual Result updateChannel( const Channel& ) = 0;
    virtual Result removeChannel( ChannelId ) = 0;
    virtual Result addPattern( const Pattern&, PatternId& created ) = 0;
    virtual Result updatePattern( const Pattern& ) = 0;
    virtual Result removePattern( PatternId ) = 0;
    virtual Result putEvent( PatternId, const Event& ) = 0;
    virtual Result eraseEvent( PatternId, ChannelId, Tick ) = 0;
    virtual Result insertOrder( size_t index, const OrderEntry& ) = 0;
    virtual Result updateOrder( size_t index, const OrderEntry& ) = 0;
    virtual Result moveOrder( size_t from, size_t to ) = 0;
    virtual Result eraseOrder( size_t index ) = 0;
};

struct EngineLimits {
    uint16_t max_block_frames = 256;
    uint16_t voices_per_channel = 8;
    uint16_t command_capacity = 64;
    uint16_t recorded_capacity = 64;
    uint16_t max_tail_ms = 5000;
};

struct AudioFormat {
    uint32_t sample_rate = 44100;
    // The internal mix and PCM sink are always interleaved stereo frames.
};

struct StereoFrame {
    int32_t left = 0;
    int32_t right = 0; // signed Q1.30, nominal [-2^30, 2^30-1]
};

enum class RenderMode : uint8_t { LocalPCM, ExternalEvents };

// One prepared runtime per channel (independent voices even when two
// channels use the same persistent Instrument). Creation, loading and
// configuration happen off the render thread; calls here are nonblocking.
// Calls are serialized by the Player, not made directly by the GUI.
class InstrumentRuntime {
public:

    virtual ~InstrumentRuntime() = default;

    virtual RenderMode mode() const = 0;
    virtual Result noteOn( VoiceId voice, uint8_t pitch, uint8_t velocity, Frame when ) = 0;
    virtual void noteOff( VoiceId voice, Frame when ) = 0; // release exact voice
    virtual void releaseAll( Frame when ) = 0; // normal gated release
    virtual void panic( Frame when ) = 0; // immediate cut / external panic
    virtual bool active() const = 0; // local PCM voices/tails remain
    // Overwrite exactly frames output frames, zero when inactive or external.
    // ExternalEvents uses bounded timestamped outbound queues, not audio
    // capture; it cannot promise local mixer control or local waveform data.
    virtual void render( StereoFrame* output, size_t frames ) = 0;
};

enum class TransportMode : uint8_t { Stopped, Pattern, Song, Finishing };

enum class CommandType : uint8_t { PlayPattern, PlaySong, Stop, RecordOn, RecordOff };

struct TransportCommand {
    CommandType type = CommandType::Stop;
    PatternId pattern{}; // only for PlayPattern
};

struct TransportState {
    TransportMode mode = TransportMode::Stopped;
    bool recording = false;
    PatternId pattern{};
    uint16_t order_index = 0;
    uint8_t repeat_index = 0;
    Tick local_tick = 0;
    Frame frame = 0;
    uint64_t generation = 0; // most recent applied model snapshot
    Result last_error = Result::Ok; // asynchronous failure, not queue acceptance
    uint32_t record_dropped = 0; // observable completed-note queue overflow
};

struct Level {
    int16_t peak_left_centidbfs = -9600;
    int16_t peak_right_centidbfs = -9600;
    bool clipped = false; // measured before saturation
    bool available = false; // e.g. false for uncaptured external hardware
};

struct LiveNote {
    ChannelId channel{};
    VoiceId voice{}; // caller supplies distinct nonzero input-session token
    uint8_t pitch = 60;
    uint8_t velocity = 100;
};

struct RecordedNote {
    PatternId pattern{};
    Event event{}; // completed and quantized note, no Song mutation on RT
};

// One control producer, one render consumer. No allocations, locks, I/O,
// GUI time or platform APIs in render/voice calls. prepare is called while
// stopped; the implementation preallocates working storage for the profile.
class Player {
public:

    virtual ~Player() = default;

    virtual Result prepare( AudioFormat, const Limits&, const EngineLimits& ) = 0;
    // Synchronously copy/validate SongView into bounded owned storage off RT;
    // accepted strictly increasing nonzero generation becomes active at a safe pattern boundary (or
    // before next start while stopped). No reference retained to caller.
    // Busy leaves current and pending snapshots unchanged.
    virtual Result publish( const SongView&, uint64_t generation ) = 0;
    virtual Result request( const TransportCommand& ) = 0;
    // Applied at the next block boundary to active and already pending
    // snapshots for this ID. Caller also updates the persistent Song.
    virtual Result setChannelMix( ChannelId, const Mix& ) = 0;
    virtual Result setMasterMix( const Master& ) = 0;
    virtual Result liveNoteOn( const LiveNote& ) = 0;
    virtual Result liveNoteOff( ChannelId, VoiceId ) = 0;
    // High priority, cannot be dropped because a normal command queue is full.
    virtual void panic() = 0;
    // Consumer overwrites exactly frames*2 signed PCM16 samples. Valid only
    // after prepare; 0 <= frames <= max_block_frames; caller owns a buffer of that size. Stopped => silence
    // except explicit live audition. No whole-song PCM allocation.
    virtual void render( int16_t* interleaved_stereo, size_t frames ) = 0;
    virtual TransportState state() const = 0; // coherent control-thread copy
    virtual Result level( ChannelId, Level& out ) const = 0;
    virtual Level masterLevel() const = 0;
    virtual Result popRecorded( RecordedNote& out ) = 0; // control thread
};

} // namespace riddim::v2
