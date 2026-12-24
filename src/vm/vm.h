//
//  #   # #   #
//  #   # ## ##
//  #   # # # #
//   # #  #   #
//    #   #   #
//
//  PocketOS - vm
//

#pragma once

// Includes
#include <stddef.h>
#include <stdint.h>

#include "abi/application.h"

constexpr size_t POCKETOS_VM_MEMORY_BYTES = 512;
// Historical name: this limit includes the 16-byte PVM1 package header.
constexpr size_t POCKETOS_VM_CODE_BYTES = 768;
constexpr size_t POCKETOS_VM_HEADER_BYTES = 16;
constexpr size_t POCKETOS_VM_BODY_BYTES = POCKETOS_VM_CODE_BYTES - POCKETOS_VM_HEADER_BYTES;
constexpr size_t POCKETOS_VM_VALUE_BYTES = 44;
constexpr uint32_t POCKETOS_VM_DEFAULT_BUDGET = 256;

enum class PocketOSVmStatus : uint8_t {
    Empty,
    Ready,
    Running,
    Halted,
    InvalidPackage,
    InvalidInstruction,
    MemoryBounds,
    BudgetExceeded,
    HostFailure,
    InvalidValue
};

enum class PocketOSVmLifecycle : uint8_t { Init = 0, Update = 1, Event = 2, Exit = 3 };

// The bytecode cannot supply or alter this trusted host policy. A missing
// policy denies all service operations (including reads). Keys are counted
// byte strings; the callback must not assume NUL termination.
using PocketOSVmServicePolicy = bool ( * )(
    void* user, bool write, const char* service, size_t service_length, const char* key, size_t key_length );

// Contract operations have their own explicit allowlist. It is not derived
// from the service policy and never overrides a privileged operation denial.
using PocketOSVmContractPolicy = bool ( * )( void* user, uint16_t operation );

constexpr size_t POCKETOS_VM_CONTRACT_RESULT_BYTES = 8;

struct PocketOSVm {
    // Owned, relocatable code and memory. No borrowed package pointer.
    uint8_t code[POCKETOS_VM_BODY_BYTES] = {};
    size_t code_size = 0;
    size_t entry[4] = {};
    uint8_t memory[POCKETOS_VM_MEMORY_BYTES] = {};
    size_t memory_size = 0;
    uint32_t budget = POCKETOS_VM_DEFAULT_BUDGET;
    PocketOSVmStatus status = PocketOSVmStatus::Empty;
    PocketOSAbiStatus host_status = POCKETOS_ABI_OK;
    PocketOSVmServicePolicy service_policy = nullptr;
    void* service_policy_user = nullptr;
    PocketOSVmContractPolicy contract_policy = nullptr;
    void* contract_policy_user = nullptr;
    uint8_t instruction_starts[( POCKETOS_VM_BODY_BYTES + 7 ) / 8] = {};
};

bool pocket_os_vm_load( PocketOSVm& vm, const void* package, size_t size );
bool pocket_os_vm_validate( PocketOSVm& vm );
bool pocket_os_vm_instantiate( PocketOSVm& vm );
PocketOSVmStatus pocket_os_vm_run( PocketOSVm& vm, PocketOSApplicationAbi& host,
    PocketOSVmLifecycle lifecycle, const PocketOSAbiEvent* event = nullptr );
