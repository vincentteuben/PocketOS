//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - riddim knob
//

// Includes
#include "../src/pocketos/knob_model.h"
#include <cassert>
#include <cstdio>
int main() {
    pocketos::PocketGUIKnobModel knob;
    knob.set( 0.5f );
    knob.begin( 100 );
    knob.drag( 125 );
    assert( knob.value() == 0.75f );
    knob.drag( 300 );
    assert( knob.value() == 1 );
    knob.drag( 0 );
    assert( knob.value() == 0 );
    knob.end();
    knob.drag( 150 );
    assert( knob.value() == 0 );
    knob.tap();
    assert( knob.value() > 0.09f && knob.value() < 0.11f );
    knob.set( 1 );
    knob.tap();
    assert( knob.value() == 0 );
    knob.set( -1 );
    assert( knob.value() == 0 );
    knob.set( 2 );
    assert( knob.value() == 1 );
    std::puts( "POCKETGUI KNOB MODEL PASS" );
}
