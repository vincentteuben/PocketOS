//
//  ####  #   # #   # ##### ##### #   # #####
//  #   # #   # ##  #   #     #   ## ## #
//  ####  #   # # # #   #     #   # # # ####
//  #  #  #   # #  ##   #     #   #   # #
//  #   #  ###  #   #   #   ##### #   # #####
//
//  PocketOS - runtime - vm instance
//

// Includes
#include "runtime/vm_instance.h"

#include "pocketos/internal.h"
#include "runtime/application_abi.h"
#include "pocketos/contracts/File.h"
#include "pocketos/contracts/Socket.h"

void PocketOSContractFileScope::release() {
    if ( file ) {
        (void)file->close();
        delete file;
        file = nullptr;
    }

    if ( socket && socket_handle ) socket->close( socket_handle );
    socket = nullptr;
    socket_handle = 0;
    closed = false;
    writable = false;
    active = false;
}

void PocketOSVmInstance::release_file_scope() {
    const bool leased = file_scope_.leased();
    file_scope_.release();

    if ( leased && host_.handle && host_.handle->os && host_.handle->os->state_ ) {
        auto& current = host_.handle->os->state_->contract_file_scope;
        if ( current == &file_scope_ ) current = nullptr;
    }
}

PocketOSVmInstance::~PocketOSVmInstance() {
    release_file_scope();
}


namespace {
struct ReadableKey {
    const char* service;
    const char* key;
};

// Default PVM application policy: selected non-sensitive service telemetry only.
// No registry projection (which traverses other layers), identity, logs, network
// credentials/SSID, microphone level, global input counters or writes. A new
// producer is not exposed automatically: it needs separate policy review.
constexpr ReadableKey readable[] = { { "VIDEO", "width" }, { "VIDEO", "height" }, { "VIDEO", "format" },
    { "VIDEO", "ready" }, { "VIDEO", "brightness" }, { "VIDEO", "orientation" }, { "AUDIO", "ready" },
    { "AUDIO", "volume" }, { "AUDIO", "muted" }, { "POWER", "ready" }, { "POWER", "percent" },
    { "POWER", "mv" }, { "POWER", "charging" }, { "POWER", "usb" }, { "POWER", "source" },
    { "DATETIME", "ready" }, { "DATETIME", "hour" }, { "DATETIME", "minute" }, { "DATETIME", "second" },
    { "DATETIME", "year" }, { "DATETIME", "month" }, { "DATETIME", "day" }, { "DATETIME", "calendar_day" },
    { "DATETIME", "calendar_ready" }, { "DATETIME", "hhmm" }, { "DATETIME", "hhmmss" }, { "ORIENT", "ready" },
    { "ORIENT", "rotation" }, { "ORIENT", "landscape" }, { "ORIENT", "portrait" }, { "ORIENT", "locked" },
    { "ORIENT", "roll" }, { "ORIENT", "pitch" }, { "ORIENT", "ax" }, { "ORIENT", "ay" }, { "ORIENT", "az" },
    { "ORIENT", "gx" }, { "ORIENT", "gy" }, { "ORIENT", "gz" }, { "ORIENT", "ax_mps2" },
    { "ORIENT", "ay_mps2" }, { "ORIENT", "az_mps2" }, { "STORAGE", "ready" }, { "STORAGE", "total_mb" },
    { "STORAGE", "free_mb" }, { "SYSINFO", "version" }, { "SYSINFO", "uptime_ms" },
    { "SYSINFO", "heap_total_bytes" }, { "SYSINFO", "heap_free_bytes" }, { "HARDWARE", "ready" },
    { "HARDWARE", "available_mask" }, { "HARDWARE", "ready_mask" }, { "HARDWARE", "busy_mask" } };

bool equal( const char* span, size_t length, const char* literal ) {
    if ( !span ) return false;

    for ( size_t i = 0; i < length; ++i ) {
        if ( !literal[i] || span[i] != literal[i] ) return false;
    }

    return literal[length] == 0;
}

bool public_telemetry( void*, bool write, const char* service, size_t sn, const char* key, size_t kn ) {
    if ( write ) return false;

    for ( const auto& pair : readable ) {
        if ( equal( service, sn, pair.service ) && equal( key, kn, pair.key ) ) return true;
    }

    return false;
}
}


bool PocketOSVmInstance::load( PocketOS& os, const char* registered_app_id, const void* package, size_t size,
    PocketOSVmServicePolicy policy, void* policy_user, PocketOSVmContractPolicy contract_policy,
    void* contract_user ) {
    if ( executing_ || state_ == PocketOSVmInstanceState::Active ) return false;
    release_file_scope();
    instance_ = {};
    host_ = {};
    vm_ = {};
    state_ = PocketOSVmInstanceState::Faulted;

    const auto host = pocket_os_application_abi( os, registered_app_id );

    // An unknown ID receives an unprivileged ABI handle; that is useful to
    // native callers, but never a registered app instance for PVM bytecode.
    const auto host_status = pocketos_application_abi_validate( &host );

    if ( host_status != POCKETOS_ABI_OK || !host.handle->app_id || host.handle->os != &os ) {
        vm_.status = PocketOSVmStatus::HostFailure;
        vm_.host_status = host_status != POCKETOS_ABI_OK ? host_status : POCKETOS_ABI_PERMISSION_DENIED;
        return false;
    }

    if ( !pocket_os_vm_load( vm_, package, size ) ) return false;
    vm_.service_policy = policy ? policy : public_telemetry;
    vm_.service_policy_user = policy ? policy_user : nullptr;
    vm_.contract_policy = contract_policy;
    vm_.contract_policy_user = contract_policy ? contract_user : nullptr;
    host_ = host;
    instance_.backend = PocketOSAppBackend::PvmPackage;
    instance_.definition = vm_.code;
    instance_.definition_size = vm_.code_size;
    instance_.state = this;
    instance_.init = init_callback;
    instance_.tick = tick_callback;
    instance_.event = event_callback;
    instance_.exit = exit_callback;
    state_ = PocketOSVmInstanceState::Loaded;
    return true;
}

bool PocketOSVmInstance::active_identity() const {
    // The bound OS and its app table must outlive the instance. Never schedule
    // bytecode from a background app that does not own the graphics surface.
    const auto* handle = host_.handle;
    if ( !handle || !handle->app_id || !handle->os || !handle->os->state_ ) return false;

    const auto* s = handle->os->state_;
    return s->apps && s->current_app >= 0 && static_cast<size_t>( s->current_app ) < s->app_count &&
        pocketos::str_eq( s->apps[s->current_app].id, handle->app_id );
}

bool PocketOSVmInstance::run( PocketOSVmLifecycle lifecycle, const PocketOSAbiEvent* event ) {
    if ( executing_ || !active_identity() ) return false;

    auto& scope = host_.handle->os->state_->contract_file_scope;
    if ( scope && scope != &file_scope_ ) return false; // one live file lease per Core
    executing_ = true;
    scope = &file_scope_;
    file_scope_.active = true;

    const auto status = pocket_os_vm_run( vm_, host_, lifecycle, event );
    file_scope_.active = false;
    if ( !file_scope_.leased() ) scope = nullptr;
    executing_ = false;

    if ( status != PocketOSVmStatus::Halted ) {
        release_file_scope();
        state_ = PocketOSVmInstanceState::Faulted;
        return false;
    }

    return true;
}

bool PocketOSVmInstance::start() {
    if ( executing_ || state_ != PocketOSVmInstanceState::Loaded || !active_identity() ) return false;

    if ( !pocket_os_vm_instantiate( vm_ ) ) {
        state_ = PocketOSVmInstanceState::Faulted;
        return false;
    }

    if ( !run( PocketOSVmLifecycle::Init ) ) return false;
    state_ = PocketOSVmInstanceState::Active;
    return true;
}

bool PocketOSVmInstance::update() {
    return state_ == PocketOSVmInstanceState::Active && run( PocketOSVmLifecycle::Update );
}

bool PocketOSVmInstance::event( const PocketOSAbiEvent& event ) {
    return state_ == PocketOSVmInstanceState::Active && event.struct_size >= sizeof( PocketOSAbiEvent ) &&
        run( PocketOSVmLifecycle::Event, &event );
}

bool PocketOSVmInstance::stop() {
    if ( state_ != PocketOSVmInstanceState::Active || !run( PocketOSVmLifecycle::Exit ) ) return false;
    release_file_scope(); // force release any file still open on Exit
    state_ = PocketOSVmInstanceState::Exited;
    return true;
}

bool PocketOSVmInstance::matches(
    const PocketOSAppInstance& instance, const PocketOSApplicationAbi& host ) const {
    // This is a trusted-native adapter, not an arbitrary-pointer parser. Bind
    // exactly this instance and the real host ABI, not a copied descriptor or
    // a table/handle selected by another caller. Bytecode cannot see either.
    return &instance == &instance_ && instance.state == this && pocket_os_runtime_valid( instance ) &&
        instance.backend == PocketOSAppBackend::PvmPackage && instance.definition == vm_.code &&
        instance.definition_size == vm_.code_size &&
        pocketos_application_abi_validate( &host ) == POCKETOS_ABI_OK && host.handle == host_.handle &&
        host.version == host_.version && host.system == host_.system && host.graphics == host_.graphics &&
        host.services == host_.services && host.io == host_.io &&
        pocketos_application_abi_contracts( &host ) == pocketos_application_abi_contracts( &host_ );
}

PocketOSVmInstance* PocketOSVmInstance::checked(
    PocketOSAppInstance& instance, const PocketOSApplicationAbi& host ) {
    auto* self = static_cast<PocketOSVmInstance*>( instance.state );
    return self && self->matches( instance, host ) ? self : nullptr;
}

bool PocketOSVmInstance::init_callback( PocketOSAppInstance& instance, PocketOSApplicationAbi& host ) {
    auto* self = checked( instance, host );
    return self && self->start();
}

bool PocketOSVmInstance::tick_callback( PocketOSAppInstance& instance, PocketOSApplicationAbi& host ) {
    auto* self = checked( instance, host );
    return self && self->update();
}

bool PocketOSVmInstance::event_callback(
    PocketOSAppInstance& instance, PocketOSApplicationAbi& host, const PocketOSAbiEvent& event ) {
    auto* self = checked( instance, host );
    return self && self->event( event );
}

void PocketOSVmInstance::exit_callback( PocketOSAppInstance& instance, PocketOSApplicationAbi& host ) {
    auto* self = checked( instance, host );
    if ( self ) self->stop();
}
