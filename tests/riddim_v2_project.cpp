//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - riddim v2 project
//

// Includes
#include "../src/apps/riddim/v2/project_codec.h"
#include <cassert>
#include <cstdio>
using namespace riddim::v2;

int main() {
    SongStore s, decoded;
    Sample sample{};

    sample.name.assign( "Kick" );
    sample.asset.assign( "builtin:kick" );
    sample.frames = 7680;
    sample.sample_rate = 16000;

    SampleId kick{}, imported{};
    assert( s.addSample( sample, kick ) == Result::Ok );
    sample.name.assign( "Imported" );
    sample.asset.assign( "apps/riddim-sample.wav" );
    sample.frames = 2;
    sample.sample_rate = 22050;
    sample.channels = 2;
    assert( s.addSample( sample, imported ) == Result::Ok );

    Instrument inst{};
    inst.name.assign( "Sample" );
    inst.type = InstrumentType::Sample;
    inst.sample = { imported, 0, 2, 60, -12, -1800, 40, SampleMode::Loop };

    InstrumentId id{}, removed{};
    assert( s.addInstrument( inst, removed ) == Result::Ok );
    assert( s.removeInstrument( removed ) == Result::Ok );
    assert( s.addInstrument( inst, id ) == Result::Ok && id.value > removed.value );

    Channel ch{};
    ch.name.assign( "Track" );
    ch.instrument = id;
    ch.mix = { -2000, -500, true, false };

    ChannelId c{};
    assert( s.addChannel( ch, c ) == Result::Ok );

    Pattern p{};
    p.name.assign( "Pattern" );

    PatternId pid{};
    assert( s.addPattern( p, pid ) == Result::Ok );
    assert( s.putEvent( pid, { c, 24, EventType::Note, 69, 100, 96 } ) == Result::Ok );
    assert( s.insertOrder( 0, { pid, 7 } ) == Result::Ok );

    int16_t pcm[] = { -32768, 123, 32767, -1 };
    static uint8_t bytes[ProjectCodec::max_bytes], other[ProjectCodec::max_bytes];
    size_t n = 0, m = 0;

    assert( ProjectCodec::encode( s, kick, imported, pcm, 4, bytes, sizeof bytes, n ) == Result::Ok );

    ProjectCodec::Assets a{};
    assert( ProjectCodec::decode( bytes, n, decoded, a ) == Result::Ok );

    int16_t out[4]{};
    ProjectCodec::copyPcm( bytes, a, out );

    for ( unsigned i = 0; i < 4; ++i )
        assert( out[i] == pcm[i] );

    assert( a.import == imported && a.kick == kick && a.rate == 22050 && a.channels == 2 );
    assert( ProjectCodec::encode( decoded, a.kick, a.import, out, 4, other, sizeof other, m ) == Result::Ok &&
        m == n );

    for ( size_t i = 0; i < n; ++i )
        assert( bytes[i] == other[i] );

    assert( decoded.removeChannel( c ) == Result::InUse );

    InstrumentId next{};
    assert( decoded.addInstrument( inst, next ) == Result::Ok && next.value > id.value );

    for ( size_t i = 0; i < n; ++i ) {
        bytes[i] ^= 1;
        assert( ProjectCodec::decode( bytes, n, decoded, a ) != Result::Ok );
        bytes[i] ^= 1;
    }

    for ( size_t i = 0; i < n; ++i )
        assert( ProjectCodec::decode( bytes, i, decoded, a ) != Result::Ok );

    puts( "RIDDIM V2 PROJECT CODEC PASS" );
}
