# PocketOS Registry

The four bounded registries remain the canonical typed runtime values. Their
layer plus path is the identity: DRIVER /VIDEO/brightness and SERVICE
/VIDEO/brightness are distinct. See the [complete generated key inventory](REGISTRY_KEYS.md).

* Public service writes pass through the [typed control schema](../src/pocketos/registry_schema.h).
  Unknown paths, wrong types, disabled services and invalid ranges are rejected;
  they cannot allocate registry entries. Producers alone publish read-only
  telemetry. The editor exposes only stable controls, not mailbox commands.
  Legacy SILK gesture integers continue to forward unknown actions as documented
  in CONTROLS.md; the editor only offers 0..2. Log offsets are service-clamped.
* Each service owns its keys; driver keys stay in the driver layer. The Core
  Bridge supplies SYSINFO, device identity, application descriptors and a bounded
  read-only peripheral availability snapshot (on targets with a provider).
* Values and timestamps are copied out, not exposed by pointer. The integrated
  and standalone registry views show layer, type, value and RO/RW status.
  Legacy SYSREG/count, view_start and row0..6_* are provided on demand; they are
  **not** counted in registry usage. Static app metadata is published once.
* Core FPS and animation settings remain authoritative Core properties; writes
  through SYSINFO update both the value and the property. Theme palette editing
  remains in THEME. Runtime settings are not automatically persisted across reset.
* The Memory meter describes the reserved OS state, not silicon RAM. Optional
  heap telemetry is reported in bytes (unknown -1); the native Tab5 supplies
  measured allocatable 8-bit heap totals/free, not all physical memory.
* On a browser, network online is a browser hint, not proof of Internet access;
  Wi-Fi scanning is disabled. Browser battery charging does not imply USB.
* The typed producers and control table are the source of the generated
  inventory; the FAST check verifies literal application reads/writes against
  them. Dynamic families are deliberately bounded, e.g. theme c0..5 and app
  metadata index. Runtime tests verify real producers plus rejected writes.

## Contract-oriented telemetry

The canonical contracts define types and behavior, not registry paths. See
[the contract audit](CONTRACTS.md) for per-method coverage and unsupported or
target-dependent operations. Existing application bindings retain their
original units: `ORIENT/ax,ay,az` are in g. The new read-only
`ORIENT/ax_mps2,ay_mps2,az_mps2` aliases convert to m/s² on sensor updates;
read them only while `ORIENT/ready` is true. Platform axis conventions still
need target-specific qualification against the contract. `DATETIME/calendar_ready`
separately marks a valid calendar date (not a guarantee of UTC).
`NETWORK/ready` represents driver availability, not association. The native
peripheral snapshot supplies `connection_known`, `connected` and
`ip_address` when an actual Wi-Fi provider is available. If readiness or the
snapshot is lost these become unknown/false/empty; read `connection_known`
first. Browser online hints are never treated as proven association.

No passwords, handles, native pointers or bulk data are published. The 64-bit
Timer contract has separate, size-gated System ABI calls rather than changing
existing Int registry entries or the v1.0 service-value layout. The legacy
`SYSINFO/uptime_ms` and 32-bit app callbacks retain their original semantics.
