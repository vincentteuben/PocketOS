//
//  ####  ##### ####  ####  ##### #   #
//  #   #   #   #   # #   #   #   ## ##
//  ####    #   #   # #   #   #   # # #
//  #  #    #   #   # #   #   #   #   #
//  #   # ##### ####  ####  ##### #   #
//
//  PocketOS - riddim - v2 - validation
//

#pragma once
// Includes
#include "contracts.h"

namespace riddim::v2 {

constexpr bool validBpm( uint16_t bpm ) {
    return bpm >= min_bpm && bpm <= max_bpm;
}

constexpr bool validRate( uint32_t rate ) {
    return rate >= 8000 && rate <= 192000;
}

constexpr bool validGain( int16_t gain ) {
    return gain >= -9600 && gain <= 1200;
}

constexpr bool validMix( const Mix& mix ) {
    return validGain( mix.gain_centidb ) && mix.pan_permille >= -1000 && mix.pan_permille <= 1000;
}

constexpr bool validLimits( const Limits& p ) {
    return p.channels && p.instruments && p.patterns && p.events_per_pattern &&
        p.order_entries; // samples may be disabled
}

constexpr bool validEngineLimits( const EngineLimits& p ) {
    return p.max_block_frames && p.voices_per_channel && p.command_capacity &&
        p.recorded_capacity; // zero tail = immediate cut
}

constexpr bool validEnvelope( const ADSR& e ) {
    return e.sustain_permille <= 1000;
}

constexpr bool validSynth( const SynthPatch& p ) {
    return p.waveform <= Waveform::Noise && p.cutoff_hz >= 20 && p.cutoff_hz <= 20000 &&
        p.resonance_permille <= 1000 && validEnvelope( p.envelope );
}

inline bool validBank( const BankPatch& p ) {
    return p.bank.valid() && p.bank_msb <= 127 && p.bank_lsb <= 127 && p.program <= 127;
}

inline bool validSample( const Sample& s ) {
    return s.id && s.name.valid() && s.asset.valid() && s.frames && validRate( s.sample_rate ) &&
        ( s.channels == 1 || s.channels == 2 );
}

constexpr bool validSamplePatch( const SamplePatch& p, const Sample& s ) {
    return p.sample && p.sample == s.id && p.start_frame < p.end_frame && p.end_frame <= s.frames &&
        p.root_note <= 127 && p.pitch_semitones >= -48 && p.pitch_semitones <= 48 &&
        p.gain_centidb >= sample_gain_min && p.gain_centidb <= sample_gain_max && p.mode <= SampleMode::Loop;
}

inline bool validPattern( const Pattern& p ) {
    return p.id && p.name.valid() && p.steps && p.steps <= max_steps;
}

constexpr bool validEvent( const Event& e, const Pattern& p ) {
    if ( !e.channel || e.tick >= p.lengthTicks() ) return false;
    if ( e.type == EventType::Release ) return !e.pitch && !e.velocity && !e.duration;
    return e.type == EventType::Note && e.pitch <= 127 && e.velocity > 0 && e.velocity <= 127 &&
        e.duration > 0 && e.duration <= Tick( max_steps ) * ticks_per_step;
}

// Absolute song tick -> frame, floor of the exact rational value. Do not
// round every step/bar separately. Quotient/remainder avoids multiplication
// overflow even for adversarial uint64_t ticks. Output unchanged on failure.
inline bool frameAtTick( uint64_t tick, uint32_t rate, uint16_t bpm, Frame& out ) {
    if ( !validRate( rate ) || !validBpm( bpm ) ) return false;

    const uint64_t multiplier = uint64_t( rate ) * 60;
    const uint64_t denominator = uint64_t( bpm ) * ticks_per_quarter;
    const uint64_t q = tick / denominator;
    const uint64_t tail = ( tick % denominator ) * multiplier / denominator;

    if ( q > ( UINT64_MAX - tail ) / multiplier ) return false;
    out = q * multiplier + tail;
    return true;
}

// Small offline helpers. A SongView is immutable for the duration of a read
// or full validation; no unbounded retry or RT use. A failed query never
// yields a partially updated output.
template <class Item, class Key>
inline Result find( const SongView& song, Key key, size_t count,
    Result ( SongView::*at )( size_t, Item& ) const, Item& out ) {
    if ( !key ) return Result::Invalid;

    for ( size_t i = 0; i < count; ++i ) {
        Item candidate{};
        if ( ( song.*at )( i, candidate ) != Result::Ok ) return Result::Invalid;

        if ( candidate.id == key ) {
            out = candidate;
            return Result::Ok;
        }
    }

    return Result::NotFound;
}

inline Result findChannel( const SongView& s, ChannelId id, Channel& out ) {
    return find( s, id, s.channelCount(), &SongView::channelAt, out );
}

inline Result findInstrument( const SongView& s, InstrumentId id, Instrument& out ) {
    return find( s, id, s.instrumentCount(), &SongView::instrumentAt, out );
}

inline Result findSample( const SongView& s, SampleId id, Sample& out ) {
    return find( s, id, s.sampleCount(), &SongView::sampleAt, out );
}

inline Result findPattern( const SongView& s, PatternId id, Pattern& out ) {
    return find( s, id, s.patternCount(), &SongView::patternAt, out );
}

template <class Item>
inline bool uniqueId(
    const SongView& song, size_t index, const Item& item, Result ( SongView::*at )( size_t, Item& ) const ) {
    if ( !item.id ) return false;

    for ( size_t i = 0; i < index; ++i ) {
        Item previous{};
        if ( ( song.*at )( i, previous ) != Result::Ok || previous.id == item.id ) return false;
    }

    return true;
}

inline bool validInstrument( const SongView& song, const Instrument& i ) {
    if ( !i.id || !i.name.valid() ) return false;

    switch ( i.type ) {
    case InstrumentType::Synth:
        return validSynth( i.synth );
    case InstrumentType::Bank:
        return validBank( i.bank );
    case InstrumentType::Sample: {
        Sample sample{};
        return findSample( song, i.sample.sample, sample ) == Result::Ok &&
            validSamplePatch( i.sample, sample );
    }
    }

    return false;
}

// Validate structural integrity before publishing a model snapshot.
// This is not a resource/backend availability check. Empty songs are valid;
// PlaySong and PlayPattern must explicitly reject an empty/missing target.
inline Result validateSong( const SongView& s ) {
    const Limits p = s.limits();

    if ( !validLimits( p ) || !s.name().valid() || !validBpm( s.bpm() ) ||
        !validGain( s.master().gain_centidb ) )
        return Result::Invalid;
    if ( s.channelCount() > p.channels || s.instrumentCount() > p.instruments ||
        s.sampleCount() > p.samples || s.patternCount() > p.patterns || s.orderCount() > p.order_entries )
        return Result::Capacity;

    for ( size_t n = 0; n < s.sampleCount(); ++n ) {
        Sample sample{};
        if ( s.sampleAt( n, sample ) != Result::Ok || !validSample( sample ) ||
            !uniqueId( s, n, sample, &SongView::sampleAt ) )
            return Result::Invalid;
    }

    for ( size_t n = 0; n < s.instrumentCount(); ++n ) {
        Instrument instrument{};
        if ( s.instrumentAt( n, instrument ) != Result::Ok || !validInstrument( s, instrument ) ||
            !uniqueId( s, n, instrument, &SongView::instrumentAt ) )
            return Result::Invalid;
    }

    for ( size_t n = 0; n < s.channelCount(); ++n ) {
        Channel channel{};
        Instrument instrument{};

        if ( s.channelAt( n, channel ) != Result::Ok || !channel.name.valid() || !validMix( channel.mix ) ||
            !uniqueId( s, n, channel, &SongView::channelAt ) ||
            findInstrument( s, channel.instrument, instrument ) != Result::Ok )
            return Result::Invalid;
    }

    for ( size_t n = 0; n < s.patternCount(); ++n ) {
        Pattern pattern{};
        size_t count = 0;

        if ( s.patternAt( n, pattern ) != Result::Ok || !validPattern( pattern ) ||
            !uniqueId( s, n, pattern, &SongView::patternAt ) ||
            s.eventCount( pattern.id, count ) != Result::Ok )
            return Result::Invalid;
        if ( count > p.events_per_pattern ) return Result::Capacity;

        Event previous{};

        for ( size_t j = 0; j < count; ++j ) {
            Event event{};
            Channel channel{};

            if ( s.eventAt( pattern.id, j, event ) != Result::Ok || !validEvent( event, pattern ) ||
                findChannel( s, event.channel, channel ) != Result::Ok ||
                ( j &&
                    ( event.tick < previous.tick ||
                        ( event.tick == previous.tick && event.channel.value <= previous.channel.value ) ) ) )
                return Result::Invalid;

            previous = event;
        }
    }

    for ( size_t n = 0; n < s.orderCount(); ++n ) {
        OrderEntry order{};
        Pattern pattern{};

        if ( s.orderAt( n, order ) != Result::Ok || !order.repeats ||
            findPattern( s, order.pattern, pattern ) != Result::Ok )
            return Result::Invalid;
    }

    return Result::Ok;
}

// Duration of the nominal sequence, not including release tails.
// Called after validation. The explicit checked add protects custom views.
inline Result orderTicks( const SongView& s, uint64_t& out ) {
    if ( s.orderCount() > s.limits().order_entries || s.patternCount() > s.limits().patterns )
        return Result::Capacity;

    uint64_t total = 0;

    for ( size_t i = 0; i < s.orderCount(); ++i ) {
        OrderEntry entry{};
        Pattern pattern{};

        if ( s.orderAt( i, entry ) != Result::Ok || !entry.repeats ||
            findPattern( s, entry.pattern, pattern ) != Result::Ok || !validPattern( pattern ) )
            return Result::Invalid;

        const uint64_t ticks = uint64_t( pattern.lengthTicks() ) * entry.repeats;
        if ( ticks > UINT64_MAX - total ) return Result::Capacity;
        total += ticks;
    }

    out = total;
    return Result::Ok;
}
} // namespace riddim::v2
