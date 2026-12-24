//
//  ####  ##### ####  ####  ##### #   #
//  #   #   #   #   # #   #   #   ## ##
//  ####    #   #   # #   #   #   # # #
//  #  #    #   #   # #   #   #   #   #
//  #   # ##### ####  ####  ##### #   #
//
//  PocketOS - riddim - v2 - song store
//

#pragma once
// Includes
#include "validation.h"

namespace riddim::v2 {

// Bounded mutable model for the first native V2 workspace. Storage is owned
// by the instance; IDs are allocated monotonically, including after deletion.
// The profile is deliberately smaller than the theoretical contract envelope.
class SongStore final : public Song {
public:
    static constexpr uint16_t channel_capacity = 8, instrument_capacity = 16, sample_capacity = 4,
                              pattern_capacity = 8, event_capacity = 128, order_capacity = 32;

    SongStore() { name_.assign( "My Beat" ); }

    Limits limits() const override {
        return { channel_capacity, instrument_capacity, sample_capacity, pattern_capacity, event_capacity,
            order_capacity };
    }

    Name name() const override { return name_; }

    uint16_t bpm() const override { return bpm_; }

    Master master() const override { return master_; }

    size_t channelCount() const override { return channels_.count; }

    size_t instrumentCount() const override { return instruments_.count; }

    size_t sampleCount() const override { return samples_.count; }

    size_t patternCount() const override { return patterns_.count; }

    size_t orderCount() const override { return orders_.count; }

    Result channelAt( size_t n, Channel& out ) const override { return channels_.at( n, out ); }

    Result instrumentAt( size_t n, Instrument& out ) const override { return instruments_.at( n, out ); }

    Result sampleAt( size_t n, Sample& out ) const override { return samples_.at( n, out ); }

    Result patternAt( size_t n, Pattern& out ) const override {
        if ( n >= patterns_.count ) return Result::NotFound;
        out = patterns_.items[n].pattern;
        return Result::Ok;
    }

    Result orderAt( size_t n, OrderEntry& out ) const override { return orders_.at( n, out ); }

    Result eventCount( PatternId id, size_t& out ) const override {
        const int i = patternIndex( id );
        if ( i < 0 ) return id ? Result::NotFound : Result::Invalid;
        out = patterns_.items[i].events.count;
        return Result::Ok;
    }

    Result eventAt( PatternId id, size_t n, Event& out ) const override {
        const int i = patternIndex( id );
        if ( i < 0 ) return id ? Result::NotFound : Result::Invalid;
        return patterns_.items[i].events.at( n, out );
    }

    Result setName( const Name& n ) override {
        if ( !n.valid() ) return Result::Invalid;
        name_ = n;
        return Result::Ok;
    }

    Result setBpm( uint16_t n ) override {
        if ( !validBpm( n ) ) return Result::Invalid;
        bpm_ = n;
        return Result::Ok;
    }

    Result setMaster( const Master& m ) override {
        if ( !validGain( m.gain_centidb ) ) return Result::Invalid;
        master_ = m;
        return Result::Ok;
    }

    Result addInstrument( const Instrument& in, InstrumentId& out ) override {
        if ( in.id ) return Result::Invalid;

        Instrument x = in;
        x.id = { next_instrument_ };
        if ( !next_instrument_ ) return Result::Capacity;
        if ( !validInstrument( *this, x ) ) return Result::Invalid;
        if ( !instruments_.append( x ) ) return Result::Capacity;
        out = x.id;
        ++next_instrument_;
        return Result::Ok;
    }

    Result updateInstrument( const Instrument& x ) override {
        if ( !x.id || !validInstrument( *this, x ) ) return Result::Invalid;

        const int n = instruments_.index( x.id );
        if ( n < 0 ) return Result::NotFound;
        instruments_.items[n] = x;
        return Result::Ok;
    }

    Result removeInstrument( InstrumentId id ) override {
        if ( !id ) return Result::Invalid;

        const int n = instruments_.index( id );
        if ( n < 0 ) return Result::NotFound;

        for ( size_t i = 0; i < channels_.count; ++i )
            if ( channels_.items[i].instrument == id ) return Result::InUse;

        instruments_.erase( size_t( n ) );
        return Result::Ok;
    }

    Result addSample( const Sample& in, SampleId& out ) override {
        if ( in.id ) return Result::Invalid;
        if ( !next_sample_ ) return Result::Capacity;

        Sample x = in;
        x.id = { next_sample_ };
        if ( !validSample( x ) ) return Result::Invalid;
        if ( !samples_.append( x ) ) return Result::Capacity;
        out = x.id;
        ++next_sample_;
        return Result::Ok;
    }

    Result updateSample( const Sample& x ) override {
        if ( !validSample( x ) ) return Result::Invalid;

        const int n = samples_.index( x.id );
        if ( n < 0 ) return Result::NotFound;

        for ( size_t i = 0; i < instruments_.count; ++i ) {
            const auto& inst = instruments_.items[i];
            if ( inst.type == InstrumentType::Sample && inst.sample.sample == x.id &&
                !validSamplePatch( inst.sample, x ) )
                return Result::InUse;
        }

        samples_.items[n] = x;
        return Result::Ok;
    }

    Result removeSample( SampleId id ) override {
        if ( !id ) return Result::Invalid;

        const int n = samples_.index( id );
        if ( n < 0 ) return Result::NotFound;

        for ( size_t i = 0; i < instruments_.count; ++i ) {
            const auto& x = instruments_.items[i];
            if ( x.type == InstrumentType::Sample && x.sample.sample == id ) return Result::InUse;
        }

        samples_.erase( size_t( n ) );
        return Result::Ok;
    }

    Result addChannel( const Channel& in, ChannelId& out ) override {
        if ( in.id || !validChannel( in ) ) return Result::Invalid;
        if ( !next_channel_ ) return Result::Capacity;

        Channel x = in;
        x.id = { next_channel_ };
        if ( !channels_.append( x ) ) return Result::Capacity;
        out = x.id;
        ++next_channel_;
        return Result::Ok;
    }

    Result updateChannel( const Channel& x ) override {
        if ( !x.id || !validChannel( x ) ) return Result::Invalid;

        const int n = channels_.index( x.id );
        if ( n < 0 ) return Result::NotFound;
        channels_.items[n] = x;
        return Result::Ok;
    }

    Result removeChannel( ChannelId id ) override {
        if ( !id ) return Result::Invalid;

        const int n = channels_.index( id );
        if ( n < 0 ) return Result::NotFound;

        for ( size_t i = 0; i < patterns_.count; ++i )
            for ( size_t e = 0; e < patterns_.items[i].events.count; ++e )
                if ( patterns_.items[i].events.items[e].channel == id ) return Result::InUse;

        channels_.erase( size_t( n ) );
        return Result::Ok;
    }

    Result addPattern( const Pattern& in, PatternId& out ) override {
        if ( in.id ) return Result::Invalid;
        if ( !next_pattern_ ) return Result::Capacity;

        Pattern x = in;
        x.id = { next_pattern_ };
        if ( !validPattern( x ) ) return Result::Invalid;
        if ( patterns_.count == pattern_capacity ) return Result::Capacity;

        auto& p = patterns_.items[patterns_.count++];
        p.pattern = x;
        p.events.count = 0;
        out = x.id;
        ++next_pattern_;
        return Result::Ok;
    }

    Result updatePattern( const Pattern& p ) override {
        if ( !validPattern( p ) ) return Result::Invalid;

        const int n = patternIndex( p.id );
        if ( n < 0 ) return Result::NotFound;

        auto& slot = patterns_.items[n];

        for ( size_t e = 0; e < slot.events.count; ++e )
            if ( !validEvent( slot.events.items[e], p ) ) return Result::InUse;

        slot.pattern = p;
        return Result::Ok;
    }

    Result removePattern( PatternId id ) override {
        if ( !id ) return Result::Invalid;

        const int n = patternIndex( id );
        if ( n < 0 ) return Result::NotFound;

        for ( size_t i = 0; i < orders_.count; ++i )
            if ( orders_.items[i].pattern == id ) return Result::InUse;

        patterns_.erase( size_t( n ) );
        return Result::Ok;
    }

    Result putEvent( PatternId id, const Event& event ) override {
        if ( !id ) return Result::Invalid;

        const int n = patternIndex( id );
        if ( n < 0 ) return Result::NotFound;

        auto& slot = patterns_.items[n];

        if ( !validEvent( event, slot.pattern ) || channels_.index( event.channel ) < 0 )
            return Result::Invalid;

        auto& events = slot.events;
        size_t pos = 0;

        while ( pos < events.count && before( events.items[pos], event ) )
            ++pos;

        if ( pos < events.count && events.items[pos].channel == event.channel &&
            events.items[pos].tick == event.tick ) {
            events.items[pos] = event;
            return Result::Ok;
        }

        if ( !events.insert( pos, event ) ) return Result::Capacity;
        return Result::Ok;
    }

    Result eraseEvent( PatternId id, ChannelId channel, Tick tick ) override {
        if ( !id || !channel ) return Result::Invalid;

        const int n = patternIndex( id );
        if ( n < 0 ) return Result::NotFound;

        auto& slot = patterns_.items[n];
        if ( tick >= slot.pattern.lengthTicks() ) return Result::Invalid;

        for ( size_t i = 0; i < slot.events.count; ++i ) {
            const auto& e = slot.events.items[i];
            if ( e.channel == channel && e.tick == tick ) {
                slot.events.erase( i );
                return Result::Ok;
            }
        }

        return Result::NotFound;
    }

    Result insertOrder( size_t pos, const OrderEntry& order ) override {
        if ( pos > orders_.count || !validOrder( order ) ) return Result::Invalid;
        return orders_.insert( pos, order ) ? Result::Ok : Result::Capacity;
    }

    Result updateOrder( size_t pos, const OrderEntry& order ) override {
        if ( pos >= orders_.count ) return Result::NotFound;
        if ( !validOrder( order ) ) return Result::Invalid;
        orders_.items[pos] = order;
        return Result::Ok;
    }

    Result moveOrder( size_t from, size_t to ) override {
        if ( from >= orders_.count || to >= orders_.count ) return Result::NotFound;

        const auto x = orders_.items[from];
        orders_.erase( from );
        orders_.insert( to, x );
        return Result::Ok;
    }

    Result eraseOrder( size_t pos ) override {
        if ( pos >= orders_.count ) return Result::NotFound;
        orders_.erase( pos );
        return Result::Ok;
    }

    // Query a tracker cell by stable ID; leaves out unchanged when empty.
    Result cell( PatternId id, ChannelId channel, Tick tick, Event& out ) const {
        if ( !id || !channel ) return Result::Invalid;

        const int n = patternIndex( id );
        if ( n < 0 ) return Result::NotFound;

        const auto& events = patterns_.items[n].events;

        for ( size_t i = 0; i < events.count; ++i )
            if ( events.items[i].channel == channel && events.items[i].tick == tick ) {
                out = events.items[i];
                return Result::Ok;
            }

        return Result::NotFound;
    }

private:
    friend class ProjectCodec;

    template <class T, size_t N> struct List {
        T items[N]{};
        size_t count = 0;

        Result at( size_t n, T& out ) const {
            if ( n >= count ) return Result::NotFound;
            out = items[n];
            return Result::Ok;
        }

        bool append( const T& x ) { return insert( count, x ); }

        bool insert( size_t pos, const T& x ) {
            if ( pos > count || count == N ) return false;

            for ( size_t i = count; i > pos; --i )
                items[i] = items[i - 1];

            items[pos] = x;
            ++count;
            return true;
        }

        void erase( size_t pos ) {
            for ( size_t i = pos + 1; i < count; ++i )
                items[i - 1] = items[i];
            --count;
        }

        template <class Key> int index( Key id ) const {
            if ( !id ) return -1;

            for ( size_t i = 0; i < count; ++i )
                if ( items[i].id == id ) return int( i );

            return -1;
        }
    };

    struct PatternSlot {
        Pattern pattern{};
        List<Event, event_capacity> events{};
    };

    int patternIndex( PatternId id ) const {
        if ( !id ) return -1;

        for ( size_t i = 0; i < patterns_.count; ++i )
            if ( patterns_.items[i].pattern.id == id ) return int( i );

        return -1;
    }

    bool validChannel( const Channel& x ) const {
        return x.name.valid() && validMix( x.mix ) && instruments_.index( x.instrument ) >= 0;
    }

    bool validOrder( const OrderEntry& x ) const { return x.repeats && patternIndex( x.pattern ) >= 0; }

    static bool before( const Event& a, const Event& b ) {
        return a.tick < b.tick || ( a.tick == b.tick && a.channel.value < b.channel.value );
    }

    List<Channel, channel_capacity> channels_{};
    List<Instrument, instrument_capacity> instruments_{};
    List<Sample, sample_capacity> samples_{};
    List<PatternSlot, pattern_capacity> patterns_{};
    List<OrderEntry, order_capacity> orders_{};
    Name name_{};
    Master master_{};
    uint16_t bpm_ = 150;
    uint32_t next_instrument_ = 1, next_sample_ = 1, next_channel_ = 1, next_pattern_ = 1;
};
} // namespace riddim::v2
