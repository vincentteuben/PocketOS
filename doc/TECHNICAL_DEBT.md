# Technical debt — clean-crown sprint, 2026-12-19

Baseline: `c023bcbbff5e6c1e202642e560a67d6813e1cbb7`.
The quick gate is `sh build.sh fast`; cold measurement uses `sh build.sh fast clean`.
Use the protected maintainer PR and full CI. Physical device acceptance is separate.

| Debt | Status | Acceptance / remaining work |
| --- | --- | --- |
| TD-01 Legacy HTTP request size | Fixed truncation overread | Real adapter rejects oversized authority/request before connecting. Still synchronous HTTP only; bounded asynchronous transport and TLS remain. |
| TD-02 TODO/legacy storage | Implemented, hardware pending | Checked read distinguishes proven missing from unavailable/corrupt; ambiguous legacy reads fail closed. Portable LE V2 codec validates every item and checksum, migrates V1 without interpreting uptime. Adapter test covers atomic replace and bounded read. Power-loss validation on physical storage remains. |
| TD-03 ABI handle identity | Fixed handle reuse | Per-instance registered identity, null guards, bounded ABI service strings, HTTP denial status; precise read/write storage status mapping; typed service strings use the same ABI bounds, scratch slots are per instance, and out-of-range float-to-int conversions use the caller fallback; complete service permission policy still needs review. |
| TD-04 TODO reminders | Implemented, hardware pending | Civil-day deadlines persisted; background DATETIME tick; no firing without real calendar. V1 and clock-unavailable entries start their requested interval when valid time first arrives. RTC and migration regression tests. |
| TD-05 IPC and registry | Implemented | Bounded IPC wrap, rejected overlong paths, saturation count reported by SYSINFO and Core console; ABI and console reject failed service writes. Logs retain 24 records through sequence wrap, clamp offsets, clear stale row metadata, and bound serial backlog per instance. |
| TD-06 App translation units | Implemented; app-state migration partial | All 35 built-in apps compile independently; central catalogue composes descriptors only. FAST rejects missing sources and .cpp inclusion. Launcher navigation, REGISTRY/LOG/APPMGR list state, EVENTTX/EVENTRX counters and cursors, AIR scan completion, LEVEL calibration/smoothing and THEME picker state are per instance; remaining app globals still need migration. |
| TD-07 Contracts | Snapshot drift guard implemented; provider migration open | Verified File/Resource/ResourceManager snapshots against native pin and Contracts main. Display/Touch identical across web and native pins. FAST enforces local Git blob IDs; keep offline copies and current target pins pending provider qualification. |
| TD-08 Native Store | Open | Verify package schema, trust and scoped installation; existing Store web path remains independent. |
| TD-09 DOMOTICA | Partial | Empty default endpoints; opt-in deployment configuration, unsuccessful native requests do not select a scene. Async and HTTPS remain. |
| TD-10 Responsive UI | Partial | System uses shared display tokens and one render/hit-test layout; launcher uses one filtered catalogue for navigation and painting. Remaining legacy layouts not converted. |
| TD-11 RIDDIM | Open | Preserve V1/V2 and device capability compatibility until real audio regression tests pass. |
| TD-12 Warnings and test traceability | Partial | Strict GCC fast/legacy builds. FAST also compiles and renders Alarm instead of compiling it out. Selected regression cases linked in PUBLIC_API, including app-private memory and public GUI list calls; unmapped rows remain. Browser acceptance uses the real canvas actionability checks and waits for guest input delivery, preserving the exact package RGB565 oracle. |
| TD-13 Archive | Partial | Ignore generated build directories; remove only identical duplicate design blobs, keeping originals and alternate distinct artwork; historical documentation cleanup remains. Git history retains old objects. |
| TD-14 System app | Implemented, target CI pending | System overview, memory, storage, power, registry, log and performance pages on hosted profiles with relevant capabilities; legacy detailed diagnostics remain available from Details and console. Compact embedded profiles unchanged pending qualification. |

DOMOTICA deployments must explicitly define the `POCKETOS_DOMOTICA_*_URL` macros
outside committed sources. If previously checked-in defaults were actual credentials,
rotate them; deletion from current source does not remove them from Git history.

## TODO storage migration

V2 retains the original byte offsets and file name, but encodes explicitly in
little endian with a fixed-width checksum. A V1 delegated item has no trustworthy
calendar start; retain its text and requested interval, then arm it from the
first valid civil date. No reminder is lost by interpreting an old uptime as
a date. Due alerts are delivered once per boot and spaced by five seconds.
Downgrading to a pre-Clean-Crown binary is not safe for a V2 file; keep a backup before downgrading. A missing file permits a new database; all other load failures leave persistence
read-only for the boot. In-memory edits remain available and visibly unsaved.

## Next acceptance gates

- Hardware: actual power-loss/SD behavior, RTC/timezone and audio devices.
- Native Store: agree on the native package compatibility and trust model before
  dispatching any external package; web previews are not native packages.
- Contracts: retain pinned, qualifying offline snapshots; coordinate replacement
  with ATUM/RAITH-Ports adapters.
- Networking: async cancellation, deadline and HTTPS require provider-level design.

## App-state continuation — VIDEO and DOMOTICA

- VIDEO keeps its 48 frame-time samples, cursor and sampling timestamp in
  app-private memory. The initial timestamp and unsigned clock wrap are covered
  by `VideoHistory_RealAppCallbacksAreInstanceLocal`; relaunch resets only that
  instance's graph.
- DOMOTICA keeps the selected and pending scene per instance. Failed or
  unconfigured requests never select another scene and a pending request cannot
  be replaced by another tap. `DomoticaScene_AsyncCompletionAndAppStateIsolation`
  exercises synthetic HTTP statuses and actual guest rendering. The asynchronous
  provider implementation, HTTPS and physical lighting acceptance remain open.

## Optional larger native app state

The original 256-byte private buffer is unchanged. The optional target-gated
heap-backed storage is lazy, stable, aligned and instance-owned, with exact
size/type checks and deterministic teardown. PERF now uses a typed private
object instead of its global suite, list and report flag. Further migrations
(Alarm, TODO, Store, RIDDIM and games) must handle allocation failure and
qualify their own lifecycle/audio/storage behavior; this is not a blanket
conversion or a change to the external application ABI.
