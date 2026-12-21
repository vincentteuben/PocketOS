# Foundation unit recovery

Source: supplied PocketOS V1.1 RC1 archive, SHA-256 34dd87daac107ba950442b1ad41ddcc9da6b2f3d5df4a19e7791ca31db1911b2 (matches supplied checksum).

The RC1 combined suite contains 58 TEST declarations across 22 source files.
The Clean Crown suite contains 79 TEST declarations, including historical
cases, VM boundaries, ABI/IPC, calendar/TODO storage, System and registry
regressions. This is a count of cases, not API or line coverage. The performance test clocks are synthetic and
must not be interpreted as measured hardware speed.

Run: sh tests/foundation/build.sh or sh tests/foundation/build.sh sanitize.
Fast local feedback: sh build.sh fast (Foundation, Time display, clock outlines,
PocketGUI components, RIDDIM workspace, WASM bounded allocator and the separate
heap-disabled Core/context regression, with Alarm enabled).
See [the graphical unit-test standard](../../doc/GRAPHICS_TESTS.md).
CI executes both. The deterministic per-instance platform fixture uses the
current CONSOLE API. Historical app order/count, Silk boot appearance and
timing, custom icon resources and target identity have documented baseline
migrations in unit.cpp and Git history. No physical target acceptance implied.

Display/serial profiles are separate under acceptance/; standalone and target
acceptance run in their own workflows. Selected API-to-test links are recorded
in doc/foundation/PUBLIC_API.md. Full API mapping and measured coverage remain
open. Refer to the exact commit CI for release acceptance.

Packed mask regression: 1/2/4/8bpp image, scaled image and font
paths reject truncated, invalid-format, null, zero-sized and oversized
short-buffer descriptors without changing framebuffer pixels or damage.
Odd-sized valid masks retain their last packed sample. This checks descriptor
consistency; callers still own the validity and lifetime of backing pointers.
