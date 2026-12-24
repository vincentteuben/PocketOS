//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - riddim v2 bank
//

// Includes
#include "../src/apps/riddim/v2/preview.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
using namespace riddim::v2;

int main() {
    BankPatch b{};
    b.bank.assign( mapped_bank_key );
    assert( bankCount( b ) == 128 );

    // Every named program must actually produce local PCM through the same
    // runtime used by audition and Player, not merely have a valid label.
    // No PCM bank assets or allocations are required.
    SynthRuntime runtime;
    StereoFrame frames[64]{};

    for ( unsigned i = 0; i < 128; ++i ) {
        b.program = uint8_t( i );

        SynthPatch patch{};
        assert( bankPreset( b, patch ) && validSynth( patch ) );
        assert( bankName( b )[0] && !sameText( bankName( b ), "UNAVAILABLE" ) );

        for ( uint32_t rate : { 16000u, 44100u } ) {
            assert( runtime.prepare( { rate }, patch, 4 ) == Result::Ok );
            assert( runtime.noteOn( { 1 }, 60, 100, 0 ) == Result::Ok );

            bool audible = false;

            for ( unsigned n = 0; n < 32; ++n ) {
                runtime.render( frames, 64 );
                for ( const auto& frame : frames )
                    audible |= frame.left != 0 || frame.right != 0;
            }

            assert( audible );
            runtime.noteOff( { 1 }, 2048 );
            runtime.panic( 2048 );
            assert( !runtime.active() );
            runtime.render( frames, 64 );

            for ( const auto& frame : frames )
                assert( frame.left == 0 && frame.right == 0 );
        }
    }

    b.bank.assign( local_bank_key );
    assert( bankCount( b ) == 8 );

    SynthPatch patch{};
    assert( !bankPreset( b, patch ) );
    b.program = 0;
    assert( bankPreset( b, patch ) );
    b.percussion = true;
    assert( !bankPreset( b, patch ) && bankCount( b ) == 0 && sameText( bankName( b ), "UNAVAILABLE" ) );
    b.percussion = false;
    b.bank_msb = 1;
    assert( !bankPreset( b, patch ) && bankCount( b ) == 0 );
    b.bank_msb = 0;
    b.bank_lsb = 1;
    assert( !bankPreset( b, patch ) && sameText( bankName( b ), "UNAVAILABLE" ) );
    b.bank_lsb = 0;

    for ( auto& c : b.bank.value )
        c = 'X';

    assert( !bankPreset( b, patch ) && bankCount( b ) == 0 );
    b.bank.assign( "UNKNOWN" );
    assert( !bankPreset( b, patch ) && bankCount( b ) == 0 );
    std::printf( "RIDDIM V2 BANK PASS (128 programs, 2 sample rates; SynthRuntime %zu bytes)\n",
        sizeof( SynthRuntime ) );
}
