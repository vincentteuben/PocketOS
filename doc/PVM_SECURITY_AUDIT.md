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

## Follow-up: verification and build integrity (baseline PR #113)

PR #113 (`1b0ec09`) passed all 14 PR and all 14 post-merge workflows.
The post-merge foundation sanitizer job reported 234 foundation tests and 18
VM tests passing, and 28,609,890 seeded cases. A review of that job log found
no ASan/UBSan diagnostics. The original three Core findings are closed in
that baseline, subject to the trust and hardware limits above.

| ID | Defensive finding | Correction / qualification |
| --- | --- | --- |
| PVM-SEC-04 | Some sanitizer build scripts relied on runtime environment configuration for stopping on undefined behavior. | Compile all affected Foundation, standalone, Linux Console and TAB5 host sanitizer targets with `-fno-sanitize-recover=all`. Preserve existing normal builds and local leak-detection accommodations. |
| PVM-SEC-05 | Foundation's sanitizer matrix did not compile the extended native contract fixtures or execute the 87 generated examples. | Enable the existing optional backends in Foundation and run the complete generated example suite in both Foundation modes. FAST retains its default fixture and real console checks. |
| BUILD-SEC-01 | Some test workflows had implicit token permissions and retained checkout credentials; mutable action tags could also change the selected third-party code. | Explicit read-only defaults; disable checkout credential persistence; resolve existing tags to immutable commits, including the SDL release checkout. The separately gated main-only Pages deployment retains its necessary job-scoped permissions. A dependency-free FAST policy check and three unit tests guard the repository's workflow block style. |

No PVM1 instruction, native contract interface, guest permissions, or runtime
algorithm changes are part of this verification follow-up. Pinning the existing
workflow versions reduces unintended changes; it is not an independent audit of
those third-party dependencies. CI policy checking is limited to the project's
workflow conventions, not a general YAML security validator. Native providers,
package distribution/provenance, hardware acceptance, and the independent review
limitations described above remain explicit scope boundaries. Do not equate
passing tests and closing the documented findings with proof of absence of bugs.

Local follow-up qualification (before PR):

- FAST: 236 foundation tests (6,084,589 assertions), 18 VM tests, 87 contract
  examples, 36,864 seeded cases, RGB565 fixtures, Linux Console, 18 workflow
  definitions and three policy tests passed.
- Strict local ASan/UBSan Foundation: 236 foundation tests (6,084,568
  assertions), 18 VM tests (2,807 assertions), all 87 generated examples
  (6,049 assertions), 11,244,762 seeded cases, time display, legacy adapter,
  PocketGUI and RIDDIM workspace passed. Local leak detection was disabled;
  the existing CI Foundation sanitizer configuration retains its normal behavior.
- All 18 workflow YAML files parsed locally; existing triggers, job names,
  permissions for the Pages deployment, and run commands were preserved.
  The action SHAs were resolved from the corresponding existing tags.
