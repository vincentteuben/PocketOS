//
//  ####  ##### ####  ####  ##### #   #
//  #   #   #   #   # #   #   #   ## ##
//  ####    #   #   # #   #   #   # # #
//  #  #    #   #   # #   #   #   #   #
//  #   # ##### ####  ####  ##### #   #
//
//  PocketOS - riddim - v2 - player
//

#pragma once
// Includes
#include "preview.h"

// Continuous, bounded local PCM player. No whole-song buffers. One control
// producer and one audio consumer; all shared queue/ownership words are
// lock-free 32-bit atomics on supported targets. Resource memory is immutable
// for the lifetime of an accepted snapshot. External MIDI is not a provider.
namespace riddim::v2 {
namespace player_detail {
#if defined( POCKETOS_WASM_AUDIO )
inline uint32_t load( const uint32_t& x ) {
    return x;
}

inline void store( uint32_t& x, uint32_t v ) {
    x = v;
}

inline uint32_t exchange( uint32_t& x, uint32_t v ) {
    const auto previous = x;
    x = v;
    return previous;
}

inline bool claim( uint32_t& x, uint32_t old, uint32_t value ) {
    if ( x != old ) return false;
    x = value;
    return true;
}

inline uint32_t seqLoad( const uint32_t& x ) {
    return x;
}

inline void seqStore( uint32_t& x, uint32_t v ) {
    x = v;
}

inline void seqIncrement( uint32_t& x ) {
    ++x;
}
#else
inline uint32_t load( const uint32_t& x ) {
    return __atomic_load_n( &x, __ATOMIC_ACQUIRE );
}

inline void store( uint32_t& x, uint32_t v ) {
    __atomic_store_n( &x, v, __ATOMIC_RELEASE );
}

inline uint32_t exchange( uint32_t& x, uint32_t v ) {
    return __atomic_exchange_n( &x, v, __ATOMIC_ACQ_REL );
}

inline bool claim( uint32_t& x, uint32_t old, uint32_t value ) {
    return __atomic_compare_exchange_n( &x, &old, value, false, __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE );
}

static_assert(
    __atomic_always_lock_free( sizeof( uint32_t ), nullptr ), "RIDDIM needs lock-free 32-bit atomics" );

inline uint32_t seqLoad( const uint32_t& x ) {
    return __atomic_load_n( &x, __ATOMIC_SEQ_CST );
}

inline void seqStore( uint32_t& x, uint32_t v ) {
    __atomic_store_n( &x, v, __ATOMIC_SEQ_CST );
}

inline void seqIncrement( uint32_t& x ) {
    __atomic_add_fetch( &x, 1, __ATOMIC_SEQ_CST );
}
#endif
template <class T, unsigned N> struct Queue {
    T items[N]{};
    uint32_t read = 0, write = 0;

    bool push( const T& t, unsigned capacity ) {
        const auto w = load( write );
        if ( w - load( read ) >= capacity ) return false;
        items[w % N] = t;
        store( write, w + 1 );
        return true;
    }

    bool pop( T& t ) {
        const auto r = load( read );
        if ( r == load( write ) ) return false;
        t = items[r % N];
        store( read, r + 1 );
        return true;
    }

    void discard() { store( read, load( write ) ); }

    void reset() {
        store( read, 0 );
        store( write, 0 );
    }
};

inline float gain( int16_t db ) {
    return powf( 10.f, db / 2000.f );
}

inline int16_t pcm( int64_t v ) {
    v /= 32768;
    return int16_t( v > 32767 ? 32767 : v < -32768 ? -32768 : v );
}

inline void peak( int64_t& p, int64_t x ) {
    if ( x < 0 ) x = -x;
    if ( x > p ) p = x;
}

inline int16_t db( int64_t x ) {
    if ( !x ) return -9600;
    const float d = 2000 * log10f( float( x ) / 1073741824.f );
    return int16_t( d < -9600 ? -9600 : d > 32767 ? 32767 : d );
}

inline Level level( const int64_t* p ) {
    return { db( p[0] ), db( p[1] ), p[0] >= 1073741824 || p[1] >= 1073741824, true };
}

inline bool eq( const ADSR& a, const ADSR& b ) {
    return a.attack_ms == b.attack_ms && a.decay_ms == b.decay_ms &&
        a.sustain_permille == b.sustain_permille && a.release_ms == b.release_ms;
}

inline bool eq( const SynthPatch& a, const SynthPatch& b ) {
    return a.waveform == b.waveform && a.cutoff_hz == b.cutoff_hz &&
        a.resonance_permille == b.resonance_permille && eq( a.envelope, b.envelope );
}

inline bool eq( const SamplePatch& a, const SamplePatch& b ) {
    return a.sample == b.sample && a.start_frame == b.start_frame && a.end_frame == b.end_frame &&
        a.root_note == b.root_note && a.pitch_semitones == b.pitch_semitones &&
        a.gain_centidb == b.gain_centidb && a.release_ms == b.release_ms && a.mode == b.mode;
}
}


class ContinuousPlayer final : public Player {
    static constexpr unsigned channels = SongStore::channel_capacity, patterns = SongStore::pattern_capacity,
                              events = SongStore::event_capacity, orders = SongStore::order_capacity,
                              voices = 8, commands = 64, records = 64;
    static constexpr unsigned none = 2;
    using Clock = uint64_t;

    enum class Kind : uint8_t { Transport, Mix, Master, On, Off };

    struct Command {
        Kind kind = Kind::Transport;
        TransportCommand transport{};
        ChannelId channel{};
        Mix mix{};
        Master master{};
        LiveNote note{};
        VoiceId token{};
    };

    struct Gate {
        VoiceId id{}, token{};
        Frame start = 0, off = 0;
        RecordedNote recorded{};
        uint16_t bpm = 0;
        bool capture = false;
    };

    struct Track {
        Channel channel{};
        Instrument instrument{};
        SynthPatch synth_patch{};
        PcmAsset asset{};
        SynthRuntime synth;
        SampleRuntime sample;
        Gate gates[voices]{};
        float gain = 1;

        InstrumentRuntime& runtime() {
            return instrument.type == InstrumentType::Sample ? static_cast<InstrumentRuntime&>( sample )
                                                             : static_cast<InstrumentRuntime&>( synth );
        }

        bool same( const Track& other ) const {
            if ( channel.instrument != other.channel.instrument || instrument.type != other.instrument.type )
                return false;
            if ( instrument.type == InstrumentType::Sample )
                return player_detail::eq( instrument.sample, other.instrument.sample ) &&
                    asset.samples == other.asset.samples && asset.frames == other.asset.frames &&
                    asset.rate == other.asset.rate && asset.channels == other.asset.channels;

            return player_detail::eq( synth_patch, other.synth_patch );
        }
    };

    struct Part {
        Pattern pattern{};
        size_t count = 0;
        Event event[events]{};
    };

    struct Snapshot {
        uint32_t owner = 0; // 0 free, 1 control-owned, 2 published/consumer-owned
        uint64_t generation = 0;
        uint16_t bpm = 150;
        unsigned count = 0, part_count = 0, order_count = 0;
        Master master{};
        float master_gain = 1;
        Track track[channels]{};
        Part part[patterns]{};
        OrderEntry order[orders]{};

        int channelIndex( ChannelId id ) const {
            for ( unsigned i = 0; i < count; ++i )
                if ( track[i].channel.id == id ) return int( i );
            return -1;
        }

        int patternIndex( PatternId id ) const {
            for ( unsigned i = 0; i < part_count; ++i )
                if ( part[i].pattern.id == id ) return int( i );
            return -1;
        }
    };

    struct Status {
        TransportState state{};
        ChannelId id[channels]{};
        Level levels[channels]{}, master{};
    };

    // Atomic words + sequence count publish coherent status without a data
    // race, even when control reads while render writes. Writer never waits.
    static constexpr unsigned status_words = ( sizeof( Status ) + 3 ) / 4;
    uint32_t status_seq_ = 0, status_data_[status_words]{};

public:

    void setSampleResolver( SampleResolver resolve, void* user ) {
        resolver_ = resolve;
        user_ = user;
    }

    Result prepare( AudioFormat format, const Limits& limits, const EngineLimits& engine ) override {
        if ( !validRate( format.sample_rate ) || !validLimits( limits ) || !validEngineLimits( engine ) )
            return Result::Invalid;
        if ( limits.channels > channels || limits.instruments > SongStore::instrument_capacity ||
            limits.samples > SongStore::sample_capacity || limits.patterns > patterns ||
            limits.events_per_pattern > events || limits.order_entries > orders ||
            engine.max_block_frames > 256 || engine.voices_per_channel > voices ||
            engine.command_capacity > commands || engine.recorded_capacity > records )
            return Result::Capacity;

        // prepare requires a quiescent, stopped consumer.
        if ( prepared_ && state().mode != TransportMode::Stopped ) return Result::Busy;
        format_ = format;
        limits_ = limits;
        engine_ = engine;
        active_ = none;

        for ( auto& s : snap_ ) {
            for ( auto& t : s.track ) {
                t.synth.panic( 0 );
                t.sample.panic( 0 );

                for ( auto& g : t.gates )
                    g = {};
            }
            player_detail::store( s.owner, 0 );
        }

        player_detail::store( pending_, none );
        player_detail::store( panic_, 0 );
        queue_.reset();
        record_.reset();
        generation_ = 0;
        cursor_ = origin_ = base_tick_ = 0;
        next_event_ = 0;
        voice_ = 0;
        pos_ = {};
        prepared_ = true;
        report( {} );
        return Result::Ok;
    }

    Result publish( const SongView& view, uint64_t generation ) override {
        if ( !prepared_ ) return Result::Unavailable;
        if ( !generation || generation <= generation_ ) return Result::Invalid;
        if ( player_detail::load( pending_ ) != none ) return Result::Busy;
        if ( view.channelCount() > limits_.channels || view.instrumentCount() > limits_.instruments ||
            view.sampleCount() > limits_.samples || view.patternCount() > limits_.patterns ||
            view.orderCount() > limits_.order_entries )
            return Result::Capacity;

        auto r = validateSong( view );
        if ( r != Result::Ok ) return r;

        unsigned i = 0;

        while ( i < none && !player_detail::claim( snap_[i].owner, 0, 1 ) )
            ++i;

        if ( i == none ) return Result::Busy;

        auto& s = snap_[i];
        r = copy( s, view, generation );

        if ( r != Result::Ok ) {
            player_detail::store( s.owner, 0 );
            return r;
        }

        generation_ = generation;
        player_detail::store( s.owner, 2 );
        player_detail::store( pending_, i );
        return Result::Ok;
    }

    Result request( const TransportCommand& t ) override {
        if ( t.type > CommandType::RecordOff || ( t.type == CommandType::PlayPattern && !t.pattern ) )
            return Result::Invalid;

        Command c{};
        c.transport = t;
        return send( c );
    }

    Result setChannelMix( ChannelId id, const Mix& m ) override {
        if ( !id || !validMix( m ) ) return Result::Invalid;

        Command c{};
        c.kind = Kind::Mix;
        c.channel = id;
        c.mix = m;
        return send( c );
    }

    Result setMasterMix( const Master& m ) override {
        if ( !validGain( m.gain_centidb ) ) return Result::Invalid;

        Command c{};
        c.kind = Kind::Master;
        c.master = m;
        return send( c );
    }

    Result liveNoteOn( const LiveNote& note ) override {
        if ( !note.channel || !note.voice || note.pitch > 127 || !note.velocity || note.velocity > 127 )
            return Result::Invalid;

        Command c{};
        c.kind = Kind::On;
        c.note = note;
        return send( c );
    }

    Result liveNoteOff( ChannelId channel, VoiceId token ) override {
        if ( !channel || !token ) return Result::Invalid;

        Command c{};
        c.kind = Kind::Off;
        c.channel = channel;
        c.token = token;
        return send( c );
    }

    void panic() override { player_detail::store( panic_, 1 ); }

    TransportState state() const override { return readStatus().state; }

    Result level( ChannelId id, Level& out ) const override {
        if ( !id ) return Result::Invalid;

        const auto s = readStatus();

        for ( unsigned i = 0; i < channels; ++i )
            if ( s.id[i] == id ) {
                out = s.levels[i];
                return Result::Ok;
            }

        return Result::NotFound;
    }

    Level masterLevel() const override { return readStatus().master; }

    Result popRecorded( RecordedNote& out ) override {
        return record_.pop( out ) ? Result::Ok : Result::NotFound;
    }

    void render( int16_t* output, size_t frames ) override {
        if ( !prepared_ || frames > engine_.max_block_frames || ( !output && frames ) ) return;

        if ( player_detail::exchange( panic_, 0 ) ) {
            queue_.discard();
            stop();
        }

        if ( pos_.mode == TransportMode::Stopped ) apply( false );

        if ( active_ != none ) {
            expire( snap_[active_] );
            if ( sequencing() && cursor_ >= boundary() ) advance();
        }

        Command c{};

        for ( unsigned i = 0; i < engine_.command_capacity && queue_.pop( c ); ++i )
            command( c );

        int64_t peaks[channels + 1][2]{};
        size_t written = 0;

        while ( written < frames ) {
            if ( active_ == none ) {
                for ( ; written < frames; ++written ) {
                    output[written * 2] = 0;
                    output[written * 2 + 1] = 0;
                    ++cursor_;
                }
                break;
            }

            auto& current = snap_[active_];
            expire( current );
            if ( sequencing() && cursor_ >= boundary() ) advance();

            // advance may swap snapshots.
            auto& s = snap_[active_];
            if ( sequencing() ) dispatch( s );

            if ( pos_.mode == TransportMode::Finishing && ( cursor_ >= tail_end_ || !hasVoices( s ) ) )
                stop();

            Frame end = cursor_ + ( frames - written > 64 ? 64 : frames - written );

            if ( sequencing() ) {
                end = min( end, boundary() );
                auto& p = s.part[part_];
                if ( next_event_ < p.count ) end = min( end, at( base_tick_ + p.event[next_event_].tick ) );
            }

            if ( pos_.mode == TransportMode::Finishing ) end = min( end, tail_end_ );

            for ( unsigned i = 0; i < s.count; ++i )
                for ( auto& g : s.track[i].gates )
                    if ( g.id && !g.token && g.off > cursor_ ) end = min( end, g.off );

            if ( end <= cursor_ ) end = cursor_ + 1; // defensive, no infinite loop

            const size_t count = size_t( end - cursor_ );
            mix( s, output + written * 2, count, peaks );
            cursor_ = end;
            written += count;
        }

        pos_.frame = cursor_;

        if ( sequencing() ) {
            auto& p = snap_[active_].part[part_].pattern;
            const auto local = tickFrom( cursor_ - origin_, snap_[active_].bpm );

            pos_.local_tick = Tick( local > base_tick_ ? local - base_tick_ : 0 );
            if ( pos_.local_tick >= p.lengthTicks() ) pos_.local_tick = p.lengthTicks() - 1;
        }

        Status status{};
        status.state = pos_;

        if ( active_ != none ) {
            auto& s = snap_[active_];

            for ( unsigned i = 0; i < s.count; ++i ) {
                status.id[i] = s.track[i].channel.id;
                status.levels[i] = player_detail::level( peaks[i] );
            }

            status.master = player_detail::level( peaks[channels] );
        }

        report( status );
    }

private:

    static Frame min( Frame a, Frame b ) { return a < b ? a : b; }

    Result send( const Command& c ) {
        return !prepared_                                ? Result::Unavailable
            : queue_.push( c, engine_.command_capacity ) ? Result::Ok
                                                         : Result::Busy;
    }

    Result copy( Snapshot& s, const SongView& view, uint64_t generation ) {
        s.generation = generation;
        s.bpm = view.bpm();
        s.master = view.master();
        s.master_gain = player_detail::gain( s.master.gain_centidb );
        s.count = unsigned( view.channelCount() );
        s.part_count = unsigned( view.patternCount() );
        s.order_count = unsigned( view.orderCount() );

        for ( unsigned i = 0; i < s.count; ++i ) {
            auto& t = s.track[i];
            t.synth.panic( 0 );
            t.sample.panic( 0 );

            for ( auto& g : t.gates )
                g = {};

            if ( view.channelAt( i, t.channel ) != Result::Ok ||
                findInstrument( view, t.channel.instrument, t.instrument ) != Result::Ok )
                return Result::Invalid;

            t.gain = player_detail::gain( t.channel.mix.gain_centidb );

            Result r;

            if ( t.instrument.type == InstrumentType::Sample ) {
                Sample meta{};
                t.asset = {};

                if ( findSample( view, t.instrument.sample.sample, meta ) != Result::Ok || !resolver_ ||
                    !resolver_( user_, meta.id, t.asset ) )
                    return Result::Unavailable;

                r = t.sample.prepare(
                    format_, t.instrument.sample, meta, t.asset, engine_.voices_per_channel );
            } else {
                t.synth_patch = t.instrument.synth;

                if ( t.instrument.type == InstrumentType::Bank &&
                    !bankPreset( t.instrument.bank, t.synth_patch ) )
                    return Result::Unavailable;

                r = t.synth.prepare( format_, t.synth_patch, engine_.voices_per_channel );
            }

            if ( r != Result::Ok ) return r;
        }

        for ( unsigned i = 0; i < s.part_count; ++i ) {
            auto& p = s.part[i];

            if ( view.patternAt( i, p.pattern ) != Result::Ok ||
                view.eventCount( p.pattern.id, p.count ) != Result::Ok )
                return Result::Invalid;
            if ( p.count > limits_.events_per_pattern ) return Result::Capacity;

            for ( size_t j = 0; j < p.count; ++j )
                if ( view.eventAt( p.pattern.id, j, p.event[j] ) != Result::Ok ) return Result::Invalid;
        }

        for ( unsigned i = 0; i < s.order_count; ++i )
            if ( view.orderAt( i, s.order[i] ) != Result::Ok ) return Result::Invalid;

        return Result::Ok;
    }

    void report( const Status& s ) {
        uint32_t words[status_words]{};
        __builtin_memcpy( words, &s, sizeof s );

        // Sequential consistency across status words is intentional; a read
        // cannot observe words from a different completed sequence.
        player_detail::seqIncrement( status_seq_ );

        for ( unsigned i = 0; i < status_words; ++i )
            player_detail::seqStore( status_data_[i], words[i] );

        player_detail::seqIncrement( status_seq_ );
    }

    Status readStatus() const {
        uint32_t words[status_words], seq;

        do {
            seq = player_detail::seqLoad( status_seq_ );
            for ( unsigned i = 0; i < status_words; ++i )
                words[i] = player_detail::seqLoad( status_data_[i] );
        } while ( ( seq & 1u ) || seq != player_detail::seqLoad( status_seq_ ) );

        Status s{};
        __builtin_memcpy( &s, words, sizeof s );
        return s;
    }

    bool sequencing() const {
        return pos_.mode == TransportMode::Song || pos_.mode == TransportMode::Pattern;
    }

    Frame at( uint64_t tick ) const {
        Frame f = 0;
        frameAtTick( tick, format_.sample_rate, snap_[active_].bpm, f );
        return origin_ + f;
    }

    uint64_t tickFrom( Frame frame, uint16_t bpm ) const {
        const uint64_t den = uint64_t( format_.sample_rate ) * 60, num = uint64_t( bpm ) * ticks_per_quarter;

        // Inverse of floor(frameAtTick); exact tick boundaries count now.
        const uint64_t next = frame + 1, q = next / den, r = next % den;
        const uint64_t result = q * num + ( r * num + den - 1 ) / den;

        return result ? result - 1 : 0;
    }

    Frame boundary() const { return at( base_tick_ + snap_[active_].part[part_].pattern.lengthTicks() ); }

    bool hasVoices( Snapshot& s ) {
        for ( unsigned i = 0; i < s.count; ++i )
            if ( s.track[i].runtime().active() ) return true;
        return false;
    }

    void finishRecord( Gate& g ) {
        if ( !g.capture ) return;

        const auto dt = tickFrom( cursor_ - g.start, g.bpm );
        uint64_t length = ( ( dt + ticks_per_step - 1 ) / ticks_per_step ) * ticks_per_step;

        if ( length < ticks_per_step ) length = ticks_per_step;
        if ( length > max_steps * ticks_per_step ) length = max_steps * ticks_per_step;
        g.recorded.event.duration = Tick( length );

        if ( !record_.push( g.recorded, engine_.recorded_capacity ) && pos_.record_dropped != UINT32_MAX )
            ++pos_.record_dropped;

        g.capture = false;
    }

    void release( Track& t, Gate& g ) {
        if ( g.id ) {
            t.runtime().noteOff( g.id, cursor_ );
            finishRecord( g );
            g = {};
        }
    }

    void clear( Track& t, bool hard ) {
        for ( auto& g : t.gates ) {
            finishRecord( g );
            g = {};
        }
        if ( hard )
            t.runtime().panic( cursor_ );
        else
            t.runtime().releaseAll( cursor_ );
    }

    void stop() {
        if ( active_ != none ) {
            auto& s = snap_[active_];
            for ( unsigned i = 0; i < s.count; ++i )
                clear( s.track[i], true );
        }

        pos_.mode = TransportMode::Stopped;
        pos_.recording = false;
        pos_.pattern = {};
        pos_.local_tick = 0;
        pos_.order_index = 0;
        pos_.repeat_index = 0;
    }

    void apply( bool boundary_swap ) {
        const unsigned n = player_detail::exchange( pending_, none );
        if ( n == none ) return;

        auto& replacement = snap_[n];

        if ( active_ != none ) {
            auto& old = snap_[active_];

            for ( unsigned i = 0; i < old.count; ++i ) {
                auto& t = old.track[i];
                const int k = replacement.channelIndex( t.channel.id );

                if ( k >= 0 && t.same( replacement.track[k] ) ) {
                    auto& target = replacement.track[k];
                    target.synth = t.synth;
                    target.sample = t.sample;

                    for ( unsigned j = 0; j < voices; ++j ) {
                        target.gates[j] = t.gates[j];
                        t.gates[j] = {};
                    }
                }

                clear( t, true );
            }

            player_detail::store( old.owner, 0 );
        }

        active_ = n;
        pos_.generation = replacement.generation;

        if ( boundary_swap ) {
            origin_ = cursor_;
            base_tick_ = 0;
        }
    }

    bool startPart( PatternId id ) {
        const int i = snap_[active_].patternIndex( id );

        if ( i < 0 ) {
            stop();
            pos_.last_error = Result::NotFound;
            return false;
        }

        part_ = unsigned( i );
        pos_.pattern = id;
        pos_.local_tick = 0;
        next_event_ = 0;
        return true;
    }

    void advance() {
        auto& old = snap_[active_];
        const auto previous = pos_.pattern;
        const uint16_t order = pos_.order_index;
        const uint8_t repeat = pos_.repeat_index;
        const auto old_repeats = pos_.mode == TransportMode::Song ? old.order[order].repeats : 0;

        base_tick_ += old.part[part_].pattern.lengthTicks();

        // Compute next ordinal against the old snapshot, then validate it
        // against the replacement; no stale pattern/entry indexing.
        unsigned next_order = order, next_repeat = repeat + 1;

        if ( pos_.mode == TransportMode::Song && next_repeat >= unsigned( old_repeats ) ) {
            ++next_order;
            next_repeat = 0;
        }

        apply( true );

        auto& s = snap_[active_];

        if ( pos_.mode == TransportMode::Pattern ) {
            startPart( previous );
            return;
        }

        if ( s.patternIndex( previous ) < 0 || order >= s.order_count ||
            s.order[order].pattern != previous ) {
            stop();
            pos_.last_error = Result::NotFound;
            return;
        }

        if ( next_order >= s.order_count ) {
            for ( unsigned i = 0; i < s.count; ++i )
                clear( s.track[i], false );

            pos_.mode = TransportMode::Finishing;
            pos_.recording = false;
            tail_end_ = cursor_ + uint64_t( engine_.max_tail_ms ) * format_.sample_rate / 1000;
            return;
        }

        if ( next_order >= s.order_count || next_repeat >= s.order[next_order].repeats ) {
            stop();
            pos_.last_error = Result::NotFound;
            return;
        }

        pos_.order_index = uint16_t( next_order );
        pos_.repeat_index = uint8_t( next_repeat );
        startPart( s.order[next_order].pattern );
    }

    void expire( Snapshot& s ) {
        for ( unsigned i = 0; i < s.count; ++i )
            for ( auto& g : s.track[i].gates )
                if ( g.id && !g.token && g.off <= cursor_ ) release( s.track[i], g );
    }

    Gate* gate( Track& t ) {
        Gate* oldest = &t.gates[0];

        for ( unsigned i = 0; i < engine_.voices_per_channel; ++i ) {
            auto& g = t.gates[i];
            if ( !g.id ) return &g;

            if ( g.start < oldest->start || ( g.start == oldest->start && g.id.value < oldest->id.value ) )
                oldest = &g;
        }

        release( t, *oldest );
        return oldest;
    }

    void noteOn( Track& t, uint8_t pitch, uint8_t velocity, Frame off, VoiceId token = {} ) {
        if ( token )
            for ( auto& g : t.gates )
                if ( g.id && g.token == token ) {
                    pos_.last_error = Result::InUse;
                    return;
                }

        Gate* g = gate( t );
        if ( !++voice_ ) ++voice_;

        const VoiceId id{ voice_ };
        auto r = t.runtime().noteOn( id, pitch, velocity, cursor_ );

        if ( r != Result::Ok ) {
            pos_.last_error = r;
            return;
        }

        *g = {};
        g->id = id;
        g->token = token;
        g->start = cursor_;
        g->off = off;

        if ( token && sequencing() && pos_.recording ) {
            auto& s = snap_[active_];
            auto& p = s.part[part_].pattern;
            const auto absolute = tickFrom( cursor_ - origin_, s.bpm );
            uint64_t local = absolute > base_tick_ ? absolute - base_tick_ : 0;

            if ( local >= p.lengthTicks() ) local = p.lengthTicks() - 1;

            const Tick tick = Tick( local / ticks_per_step * ticks_per_step );
            g->capture = true;
            g->bpm = s.bpm;
            g->recorded = { p.id, { t.channel.id, tick, EventType::Note, pitch, velocity, ticks_per_step } };
        }
    }

    void dispatch( Snapshot& s ) {
        auto& p = s.part[part_];
        size_t first = next_event_;

        while ( next_event_ < p.count && at( base_tick_ + p.event[next_event_].tick ) <= cursor_ )
            ++next_event_;

        // Release events before any note-on at the same sample frame.
        for ( size_t i = first; i < next_event_; ++i ) {
            auto& e = p.event[i];
            if ( e.type == EventType::Release ) {
                int k = s.channelIndex( e.channel );
                if ( k >= 0 ) clear( s.track[k], false );
            }
        }

        for ( size_t i = first; i < next_event_; ++i ) {
            auto& e = p.event[i];
            if ( e.type == EventType::Note ) {
                int k = s.channelIndex( e.channel );
                if ( k >= 0 )
                    noteOn( s.track[k], e.pitch, e.velocity, at( base_tick_ + e.tick + e.duration ) );
            }
        }
    }

    void doMix( Snapshot& s, const Command& c ) {
        if ( c.kind == Kind::Master ) {
            s.master = c.master;
            s.master_gain = player_detail::gain( c.master.gain_centidb );
            return;
        }

        const int k = s.channelIndex( c.channel );
        if ( k < 0 ) return;
        s.track[k].channel.mix = c.mix;
        s.track[k].gain = player_detail::gain( c.mix.gain_centidb );
    }

    void command( const Command& c ) {
        pos_.last_error = Result::Ok;

        if ( c.kind == Kind::Transport ) {
            switch ( c.transport.type ) {
            case CommandType::Stop:
                stop();
                apply( false );
                return;
            case CommandType::RecordOn:
                pos_.recording = true;
                return;
            case CommandType::RecordOff:
                pos_.recording = false;
                return;
            default:
                break;
            }

            const bool armed = pos_.recording;
            stop();
            apply( false );
            pos_.recording = armed;

            if ( active_ == none ) {
                pos_.last_error = Result::Unavailable;
                return;
            }

            auto& s = snap_[active_];
            origin_ = cursor_;
            base_tick_ = 0;
            next_event_ = 0;

            if ( c.transport.type == CommandType::PlayPattern ) {
                pos_.mode = TransportMode::Pattern;
                startPart( c.transport.pattern );
            } else if ( !s.order_count ) {
                pos_.last_error = Result::NotFound;
            } else {
                pos_.mode = TransportMode::Song;
                startPart( s.order[0].pattern );
            }

            return;
        }

        if ( c.kind == Kind::Mix || c.kind == Kind::Master ) {
            if ( active_ != none ) doMix( snap_[active_], c );

            const auto p = player_detail::load( pending_ );
            if ( p != none ) doMix( snap_[p], c );

            if ( c.kind == Kind::Mix && ( active_ == none || snap_[active_].channelIndex( c.channel ) < 0 ) )
                pos_.last_error = Result::NotFound;

            return;
        }

        if ( active_ == none ) {
            pos_.last_error = Result::Unavailable;
            return;
        }

        auto& s = snap_[active_];
        const int k = s.channelIndex( c.kind == Kind::On ? c.note.channel : c.channel );

        if ( k < 0 ) {
            pos_.last_error = Result::NotFound;
            return;
        }

        auto& t = s.track[k];

        if ( c.kind == Kind::On )
            noteOn( t, c.note.pitch, c.note.velocity, 0, c.note.voice );
        else
            for ( auto& g : t.gates )
                if ( g.id && g.token == c.token ) {
                    release( t, g );
                    return;
                }
    }

    void mix( Snapshot& s, int16_t* out, size_t n, int64_t peaks[channels + 1][2] ) {
        int64_t accum[64][2]{};
        bool solo = false;

        for ( unsigned c = 0; c < s.count; ++c )
            solo |= s.track[c].channel.mix.solo;

        for ( unsigned c = 0; c < s.count; ++c ) {
            auto& t = s.track[c];
            auto& m = t.channel.mix;
            StereoFrame block[64];

            t.runtime().render( block, n );

            const float g = m.mute || ( solo && !m.solo ) ? 0 : t.gain;
            const float l = g * ( m.pan_permille > 0 ? 1 - m.pan_permille / 1000.f : 1.f ),
                        r = g * ( m.pan_permille < 0 ? 1 + m.pan_permille / 1000.f : 1.f );

            for ( size_t i = 0; i < n; ++i ) {
                const int64_t a = int64_t( double( block[i].left ) * l ),
                              b = int64_t( double( block[i].right ) * r );
                player_detail::peak( peaks[c][0], a );
                player_detail::peak( peaks[c][1], b );
                accum[i][0] += a;
                accum[i][1] += b;
            }
        }

        const float master = s.master.mute ? 0 : s.master_gain;

        for ( size_t i = 0; i < n; ++i ) {
            const int64_t l = int64_t( double( accum[i][0] ) * master ),
                          r = int64_t( double( accum[i][1] ) * master );
            player_detail::peak( peaks[channels][0], l );
            player_detail::peak( peaks[channels][1], r );
            out[2 * i] = player_detail::pcm( l );
            out[2 * i + 1] = player_detail::pcm( r );
        }
    }

    AudioFormat format_{};
    Limits limits_{};
    EngineLimits engine_{};
    bool prepared_ = false;
    Snapshot snap_[2]{};
    uint32_t pending_ = none, panic_ = 0;
    unsigned active_ = none;
    player_detail::Queue<Command, commands> queue_;
    player_detail::Queue<RecordedNote, records> record_;
    SampleResolver resolver_ = nullptr;
    void* user_ = nullptr;
    uint64_t generation_ = 0;
    TransportState pos_{};
    Frame cursor_ = 0, origin_ = 0, tail_end_ = 0;
    Clock base_tick_ = 0;
    size_t next_event_ = 0;
    unsigned part_ = 0;
    uint32_t voice_ = 0;
};
} // namespace riddim::v2
