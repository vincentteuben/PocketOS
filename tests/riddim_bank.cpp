//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - riddim bank
//

// Includes
#include "../src/apps/riddim/bank.h"
#include <array>
#include <cassert>
#include <cstdio>
int main() {
    riddim::Bank a, b;
    assert( a.patterns[0].pads[0] != 0 && a.patterns[1].pads[0] == 0 );
    a.selected = 15;
    a.active().pads[7] = 0x8001;
    a.active().bpm = 137;
    a.active().pitch[7] = 150;
    a.active().decay[7] = 25;
    a.active().wave[7] = 4;
    a.active().melody[0] = 60;
    a.active().melody[15] = 96;
    a.active().melody_wave = 3;
    a.active().level[3] = 72;
    a.active().muted = 2;
    a.active().solo = 8;

    std::array<uint8_t, riddim::Bank::bytes> data{}, copy{};
    assert( a.encode( data.data(), data.size() ) );
    assert( b.decode( data.data(), data.size() ) );
    assert( b.encode( copy.data(), copy.size() ) && data == copy );
    assert( b.selected == 15 && b.active().pads[7] == 0x8001 && b.active().bpm == 137 );
    assert( b.active().pitch[7] == 150 && b.active().decay[7] == 25 && b.active().wave[7] == 4 );
    assert( b.active().melody[0] == 60 && b.active().melody[15] == 96 && b.active().melody_wave == 3 );
    data[8] ^= 1;
    assert( !b.decode( data.data(), data.size() ) );
    assert( b.encode( data.data(), data.size() ) && data == copy );
    assert( !b.decode( data.data(), data.size() - 1 ) );
    data[5] = 16;

    const auto h = riddim::Bank::hash( data.data(), data.size() - 4 );

    for ( unsigned i = 0; i < 4; ++i )
        data[data.size() - 4 + i] = uint8_t( h >> ( 8 * i ) );

    assert( !b.decode( data.data(), data.size() ) );
    b.active().level[0] = 101;
    assert( !b.encode( data.data(), data.size() ) );

    // Construct a genuine v1 fixture from the common prefix of each v2 record.
    std::array<uint8_t, riddim::Bank::legacy_bytes> legacy{};

    for ( unsigned i = 0; i < 6; ++i )
        legacy[i] = copy[i];

    legacy[4] = 1;

    for ( unsigned i = 0; i < 16; ++i )
        for ( unsigned j = 0; j < 28; ++j )
            legacy[6 + i * 28 + j] = copy[6 + i * 69 + j];

    const auto old_hash = riddim::Bank::hash( legacy.data(), legacy.size() - 4 );

    for ( unsigned i = 0; i < 4; ++i )
        legacy[legacy.size() - 4 + i] = uint8_t( old_hash >> ( 8 * i ) );

    assert( b.decode( legacy.data(), legacy.size() ) );
    assert( b.selected == 15 && b.active().pads[7] == 0x8001 );
    assert( b.active().pitch[7] == 100 && b.active().decay[7] == 100 && b.active().wave[7] == 0 );
    assert( b.active().melody[0] == 0 && b.active().melody_wave == 1 );

    std::array<uint8_t, riddim::Bank::v2_bytes> v2{};

    for ( unsigned i = 0; i < 6; ++i )
        v2[i] = copy[i];

    v2[4] = 2;

    for ( unsigned i = 0; i < 16; ++i )
        for ( unsigned j = 0; j < 52; ++j )
            v2[6 + i * 52 + j] = copy[6 + i * 69 + j];

    const auto h2 = riddim::Bank::hash( v2.data(), v2.size() - 4 );

    for ( unsigned i = 0; i < 4; ++i )
        v2[v2.size() - 4 + i] = uint8_t( h2 >> ( 8 * i ) );

    assert( b.decode( v2.data(), v2.size() ) );
    assert( b.active().pitch[7] == 150 && b.active().melody[0] == 0 );
    b.active().melody[0] = 35;
    assert( !b.encode( data.data(), data.size() ) );
    std::puts( "RIDDIM bank PASS" );
}
