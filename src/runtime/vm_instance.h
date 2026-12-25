//
//  ####  #   # #   # ##### ##### #   # #####
//  #   # #   # ##  #   #     #   ## ## #
//  ####  #   # # # #   #     #   # # # ####
//  #  #  #   # #  ##   #     #   #   # #
//  #   #  ###  #   #   #   ##### #   # #####
//
//  PocketOS - runtime - vm instance
//

#pragma once

// Includes
#include "runtime/app_instance.h"
#include "runtime/contract_file_scope.h"
#include "vm/vm.h"

class PocketOS;

enum class PocketOSVmInstanceState : uint8_t { Empty, Loaded, Active, Exited, Faulted };

// A native, single-threaded lifecycle adapter for a registered PocketOS app.
// The owner must outlive the adapter, schedule it only while that app owns the
// frame, and call exit before switching away. Core abandons an adapter that
// remains active at an app switch. Bytecode never chooses an ID.
// The VM owns its validated code and memory; no heap or borrowed package bytes.
class PocketOSVmInstance final {
public:

    PocketOSVmInstance() = default;

    ~PocketOSVmInstance();

    PocketOSVmInstance( const PocketOSVmInstance& ) = delete;

    PocketOSVmInstance& operator=( const PocketOSVmInstance& ) = delete;

    PocketOSVmInstance( PocketOSVmInstance&& ) = delete;

    PocketOSVmInstance& operator=( PocketOSVmInstance&& ) = delete;

    // Only the trusted native integrator supplies the registered application ID
    // and optional explicit service policy. The default admits only selected
    // telemetry reads; custom policies must independently authorize every key.
    // Contract instruction access is separately denied by default. A trusted
    // contract policy may authorize specific operations, never privileged ones.
    // Reject replacement while active. Any failed inactive load leaves no
    // previously loaded executable instance.
    bool load( PocketOS& os, const char* registered_app_id, const void* package, size_t size,
        PocketOSVmServicePolicy policy = nullptr, void* policy_user = nullptr,
        PocketOSVmContractPolicy contract_policy = nullptr, void* contract_user = nullptr );
    bool start();
    bool update();
    bool event( const PocketOSAbiEvent& event );
    bool stop();

    // Stop without invoking untrusted Exit, even if the app no longer owns
    // its frame. Release all leases. Refuse reentrant abandonment.
    bool abandon();

    PocketOSVmInstanceState state() const { return state_; }

    const PocketOSVm& vm() const { return vm_; }

    // Generic runtime entrypoints; the supplied host must be the same bound
    // identity and actual ABI tables. Retain the adapter at a stable address.
    PocketOSAppInstance& instance() { return instance_; }

    PocketOSApplicationAbi abi() const { return host_; }

private:
    void release_file_scope();
    bool active_identity() const;
    bool run( PocketOSVmLifecycle lifecycle, const PocketOSAbiEvent* event = nullptr );
    bool matches( const PocketOSAppInstance& instance, const PocketOSApplicationAbi& host ) const;
    static PocketOSVmInstance* checked( PocketOSAppInstance& instance, const PocketOSApplicationAbi& host );
    static bool init_callback( PocketOSAppInstance&, PocketOSApplicationAbi& );
    static bool tick_callback( PocketOSAppInstance&, PocketOSApplicationAbi& );
    static bool event_callback( PocketOSAppInstance&, PocketOSApplicationAbi&, const PocketOSAbiEvent& );
    static void exit_callback( PocketOSAppInstance&, PocketOSApplicationAbi& );

    PocketOSContractFileScope file_scope_{};
    PocketOSVm vm_{};
    PocketOSAppInstance instance_{};
    PocketOSApplicationAbi host_{};
    PocketOSVmInstanceState state_ = PocketOSVmInstanceState::Empty;
    bool executing_ = false;
};
