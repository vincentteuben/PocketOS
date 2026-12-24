//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - riddim v2 song store
//

// Includes
#include "../src/apps/riddim/v2/song_store.h"
#include <cassert>
#include <cstdio>
using namespace riddim::v2;

int main() {
    SongStore s;
    assert( validateSong( s ) == Result::Ok );

    Instrument i{};
    i.name.assign( "Bass" );

    InstrumentId inst{};
    assert( s.addInstrument( i, inst ) == Result::Ok );

    Channel c{};
    c.name.assign( "Bass" );
    c.instrument = inst;

    ChannelId a{}, b{};
    assert( s.addChannel( c, a ) == Result::Ok );
    assert( s.addChannel( c, b ) == Result::Ok );

    Pattern p{};
    p.name.assign( "P01" );

    PatternId pid{};
    assert( s.addPattern( p, pid ) == Result::Ok );
    assert( s.putEvent( pid, { b, 24, EventType::Note, 62, 90, 48 } ) == Result::Ok );
    assert( s.putEvent( pid, { a, 24, EventType::Note, 60, 90, 24 } ) == Result::Ok );
    assert( s.putEvent( pid, { a, 0, EventType::Note, 48, 100, 24 } ) == Result::Ok );

    Event e{};
    assert( s.eventAt( pid, 0, e ) == Result::Ok && e.tick == 0 );
    assert( s.eventAt( pid, 1, e ) == Result::Ok && e.channel == a );
    assert( s.putEvent( pid, { a, 0, EventType::Note, 64, 100, 24 } ) == Result::Ok );

    size_t n = 0;
    assert( s.eventCount( pid, n ) == Result::Ok && n == 3 );
    assert( s.cell( pid, a, 0, e ) == Result::Ok && e.pitch == 64 );
    assert( s.removeChannel( a ) == Result::InUse && s.removeInstrument( inst ) == Result::InUse );
    assert( s.insertOrder( 0, { pid, 2 } ) == Result::Ok );
    assert( s.removePattern( pid ) == Result::InUse );

    Pattern update{};
    assert( s.patternAt( 0, update ) == Result::Ok );
    update.steps = 1;
    assert( s.updatePattern( update ) == Result::InUse );
    assert( validateSong( s ) == Result::Ok );
    assert( s.eraseEvent( pid, b, 24 ) == Result::Ok );
    assert( s.removeChannel( b ) == Result::Ok );

    ChannelId new_id{};
    assert( s.addChannel( c, new_id ) == Result::Ok && new_id != b );
    assert( s.eraseOrder( 0 ) == Result::Ok && s.removePattern( pid ) == Result::Ok );

    PatternId other{};
    assert( s.addPattern( p, other ) == Result::Ok && other != pid );

    Sample sample{};
    sample.name.assign( "Kick" );
    sample.asset.assign( "kick" );
    sample.frames = 16;
    sample.sample_rate = 16000;

    SampleId sid{};
    assert( s.addSample( sample, sid ) == Result::Ok );

    Instrument sampler{};
    sampler.name.assign( "Kick" );
    sampler.type = InstrumentType::Sample;
    sampler.sample.sample = sid;
    sampler.sample.end_frame = 16;

    InstrumentId si{};
    assert( s.addInstrument( sampler, si ) == Result::Ok );
    assert( s.removeSample( sid ) == Result::InUse );
    assert( s.sampleAt( 0, sample ) == Result::Ok );
    sample.frames = 8;
    assert( s.updateSample( sample ) == Result::InUse );
    assert( s.removeInstrument( si ) == Result::Ok && s.removeSample( sid ) == Result::Ok );
    assert(
        s.insertOrder( 0, { other, 1 } ) == Result::Ok && s.insertOrder( 1, { other, 2 } ) == Result::Ok );
    assert( s.moveOrder( 0, 1 ) == Result::Ok );

    OrderEntry order{};
    assert( s.orderAt( 0, order ) == Result::Ok && order.repeats == 2 );

    for ( unsigned row = 0; row < 16; ++row )
        assert( s.putEvent( other, { a, row * 24, EventType::Note, 60, 100, 24 } ) == Result::Ok );

    assert( validateSong( s ) == Result::Ok );
    std::puts( "RIDDIM V2 SONG STORE PASS" );
}
