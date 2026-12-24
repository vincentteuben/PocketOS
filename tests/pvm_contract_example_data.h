//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - pvm contract example data
//

#pragma once

// Shared generated package data. Used by the low-level transport fixture and
// the real Core/ABI fixture that verifies unavailable and privileged paths.
namespace pvm_contract_example_data {
struct Example {
    uint16_t operation;
    const char* name;
    const uint8_t* input;
    size_t input_size;
    size_t output_capacity;
    const uint8_t* package;
    size_t package_size;
    bool privileged;
    bool native_bridge;
};
// Includes
#include "pvm_contract_examples.inc"
}
