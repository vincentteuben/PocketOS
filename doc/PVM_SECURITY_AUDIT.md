# PVM1 defensive security audit

Baseline: main `cefae666` (PR #112). All 14 post-merge workflows on that
baseline were successful. This is the follow-up local defensive audit, not a
claim that the new changes have passed remote CI.

Scope: adversarial package bytes, native VM lifecycle, invocation ownership,
Core and Silk scheduling, Registry policy, and existing contract boundaries.
Test only PocketOS-owned code, fixtures, and mock providers. No external
systems or third-party penetration testing were used.

## Defect log

| ID | Finding | Correction and regression |
| --- | --- | --- |
| PVM-SEC-01 | A trusted synchronous provider/policy could re-enter Core.loop or Silk input routing during an active VM invocation even though app switching was already denied. This can nest native scheduling or drawing while the VM holds the foreground lease. | Reject nested Core loops and Core/input/home/PULSE entry during a guest invocation or app transition. `VmInstance_RejectsReentrantCoreAndInputDuringPolicy` checks platform update and event counters, guarded RGB565 pixels, and recovery after the call. |
| PVM-SEC-02 | Native Exit/Init callbacks could recursively switch the foreground app during a transition, giving old/new app lifecycle and peripheral ownership ambiguous order. | Guard a complete switch transaction through native callbacks and transition feedback. Same-app launches remain idempotent. `VmInstance_NativeTransitionRejectsNestedAppSwitch` checks both Exit and Init attempts, single callback execution, and a subsequent legitimate switch. |
| PVM-SEC-03 | Orderly Core destruction did not retire an idle foreground adapter lease before provider teardown. A remaining adapter could retain a pointer to the dead Core. | Mark Core as shutting down, abandon the idle VM before releasing native providers, and reject new VM entry. Do not execute guest Exit as part of forced cleanup. `VmInstance_CoreShutdownAbandonsForegroundWithoutGuestExit` checks retirement, no subsequent VM entry, and unchanged guarded pixels. |

These are defense-in-depth fixes for reentrant trusted host callbacks and
orderly teardown. PVM1 does not expose a raw Core pointer or an unrestricted
native callback. Boot notifications and notifications during native transitions
remain supported: notifications enter a bounded toast queue, without immediate
drawing or app event dispatch. Valid native Exit/Init callbacks may still
stop/start their own VM. Boot, cold-start and the application's ordinary
synchronous lifecycle remain unchanged.

## Privacy and contract boundary checks

- The default Registry telemetry allowlist stays exact, finite, read-only, and
  independent of opt-in contract permissions. New regression
  `VmInstance_DefaultTelemetryDeniesPrivateAndLookalikeKeys` checks twelve
  private and non-matching counted names, denied result, unchanged value cell,
  and released foreground scope. Existing positive read and restricted explicit
  write tests remain in place.
- Frozen contract interfaces and their operation IDs are unchanged. Existing
  identity and descriptor substitution, sticky faults, lease lifetime, scoped
  File/Socket, policy revocation and pixel guard tests remain applicable.
- No claims of third-party red-team testing, hardware security certification,
  or comprehensive absence of defects are made.

## Remaining trust and acceptance limits

The native integrator and provider remain trusted. The runtime is synchronous,
single-threaded and cooperatively time-budgeted; a blocked/faulty native
provider cannot be preempted by PVM1. The native owner is still required to
keep Core and providers alive while an adapter is bound or executing. The
shutdown guard is best-effort retirement of an idle foreground lease, not
support for destroying Core in an executing callback, or using a loaded
adapter after its host's lifetime. Native C++ code is not sandboxed. Physical
TAB5, peripheral and power-loss behavior require separate acceptance testing.

## Local qualification

- Three independently seeded streams use the existing interpreter regression
  harness. Local AddressSanitizer/UndefinedBehaviorSanitizer run: 9,793,716
  completed cases, no sanitizer failures. Leak detection was disabled locally
  because of the execution environment; the CI sanitizer configuration is unchanged.
- FAST runs 12,288 cases per seed (36,864 total), with seed and completed-case
  diagnostics for reproducibility. The foundation sanitizer job runs all three
  streams for 20 seconds each.
- Two planned independent specialist reviews could not be completed. This
  qualification is limited to the local regression and native integration scope
  above; it is not a comprehensive security certification.
- Integrated local FAST: 236 foundation tests (6,084,589 assertions), 18 VM
  tests (2,807 assertions), all 87 contract examples (6,049 assertions),
  36,864 seeded cases, RGB565 fixtures and Linux console checker: PASS.
  All four additional foundation regression tests passed.
