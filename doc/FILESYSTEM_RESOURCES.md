# Files, filesystems and resources

RAITH implements the storage mechanism through the PocketOS-Contracts File and
Filesystem interfaces. PocketOS owns application storage policy and the resource
catalogue. RAITH never depends on PocketOS. ATUM boot storage remains separate.

First hosted slice: NULL, Linux and Windows pin the same RAITH and contract
revisions. Existing whole-file callbacks and app permission checks are retained.
The kernel's ManagedResources catalogue exposes the crown, fonts and boot sound
by stable system IDs, and can lazily load allowlisted binary assets through File.
The fixed cache has 16 slots and a configurable byte budget; returned pointers
cannot be evicted during provider lifetime. Existing graphics and audio callers
are not migrated yet. No arbitrary path is exposed by the resource API. External RGB565 textures use a validated P565 format; other typed external assets
remain unsupported.

The guest disk is still a bounded in-memory image with whole-image persistence
on each successful write; this is not physical SD streaming or an unbounded
filesystem. Native ESP32 and Web targets retain existing storage callbacks.
Built-in resources are resolved in the kernel for every target without heap
allocation; the optional platform callback is only for additional IDs. The application
C ABI is unchanged. The legacy whole-file API retains its existing paths and permissions.

## Shared built-in catalogue

The four original IDs plus the 19 semantic icons are available through
PocketOSAppContext::retrieve_resource on all target builds. The entries point
to existing const descriptors, not copies of pixels, fonts or PCM data.
FOUNTAIN now uses the shared icon IDs. Built-ins take precedence over extension
providers; unknown IDs still return null if no extension resolves them.

Resource.h and ResourceManager.h are exact snapshots from Contracts commit
4fc27a97f209f231f355785defb20fee5df6c1d3, vendored under
src/pocketos/contracts for offline/freestanding builds. Hosted NULL acceptance
compares them byte for byte to the pinned upstream headers. FAST now also checks
the three snapshots against recorded upstream Git blob IDs without network access.
On 2026-12-19, File, Resource and ResourceManager matched both the native
pin and Contracts main 5fdc23a027acb16101d76d2e4ae0c22376bbabcb; Display and
Touch were unchanged between the web and native pins and that same main.
The differing upstream commit adds Store contracts; target pins remain
unchanged until all provider adapters qualify the new Store contract.
Keep offline snapshots for standalone/freestanding builds.

Windows PlatformIO uses the same pinned RAITH and contract revisions as the
hosted shell builds and checks the resource header snapshots (normalizing
Windows line endings).

## Scoped application streams

C++ applications can include pocketos/app_file.h and call
pocket_os_open_file(context, relative_path, mode, file). The kernel validates
the mode, checks app read/write permissions and prefixes canonical relative
ASCII paths with appdata/<APP-ID>/. The hosted RAITH adapter forwards to
Filesystem::open; other targets return NotSupported until a backend is added.
Close/check/delete each handle before leaving an app or resetting the OS.
This scopes the new API only, not a complete security boundary: the legacy
whole-file API still allows its previous paths and native apps are trusted.
The C application ABI remains unchanged. File.h is also an exact upstream
snapshot, used for offline builds without adding a global SDK File declaration
to every PocketOS platform header.

## Active stream protection

Hosted targets pin RAITH ecade94f47cfa7d60a996b05a2577bf8e372f041.
RAITH rejects a second open or a whole-file mutation of an active stream's
path with AccessDenied. Close or destruction releases the path lease.
This preserves the existing serialization requirement; it does not add
thread synchronization. The Cardputer host acceptance also checks the exact
nine-app catalogue and FOUNTAIN's shared icon resources.

## Hosted external resource provider

Two reserved IDs are resolved on demand through RAITH guest storage:
- ExternalTexture (0x10000): resources/texture.p565
- ExternalBinary (0x10001): resources/data.bin

These are fixed, shared system paths, not application-supplied filenames.
The hosted provider has a 64 KiB payload budget and a 16-slot implementation
limit. Successful results are immutable until the provider is destroyed;
missing or malformed assets are not cached and can be retried. The embedded
catalogue always takes precedence. There is no hot reload of successful entries.

P565 is a PocketOS-owned little-endian format: 4 bytes ASCII "P565", 2 bytes
width, 2 bytes height, followed by exactly width*height 16-bit RGB565 words
in row-major order. Dimensions must be 1..1024 each, and decoded bytes must
fit the cache budget. The loader converts to aligned native-endian pixels
and returns a PocketOSImage descriptor, identical in shape to a built-in
texture. File input is read in at most 512-byte chunks. No format detection,
compressed assets or file installation UI is included. This validates
structure and bounds, not authenticity. The hosted acceptance injects
malformed and valid fixtures and verifies native pixels and cache stability.

## Offline asset installation (hosted Linux/Windows)

Stop PocketOS before maintenance. Run from the directory containing the guest
disk, with the path to the executable if needed:

    ./PocketOS-RAITH --import-resource texture /path/to/texture.p565
    ./PocketOS-RAITH --import-resource binary /path/to/data.bin
    ./PocketOS-RAITH --check-resource texture
    ./PocketOS-RAITH --check-resource binary

On Windows use PocketOS.exe or the PlatformIO program.exe instead.
The import explicitly replaces the selected fixed resource path only; other
guest files are retained. The candidate is validated with the runtime resource
loader before disk modification. The two assets must fit the combined 64 KiB
decoded payload budget. RAITH handles persistent image publication; ATUM
boot storage is not opened. A missing guest disk is created only on successful
import. Exit 2 indicates unknown resource kind, 3 invalid/oversize/missing
asset, 4 filesystem or maintenance failure. Concurrent guest writers are
not supported; this is an offline operation, not a live resource installer.
The shell-based hosted acceptance runs a separate temporary-disk import
regression before ordinary boot tests.

## Asset authoring

Convert an 8-bit RGB binary PPM (P6, maxval 255) to P565 using only Python 3:

    python3 tools/ppm_to_p565.py image.ppm texture.p565

Then import the result with the hosted executable as above. The converter
preserves row order, quantizes RGB888 to RGB565, writes little-endian words,
and rejects invalid dimensions, malformed raster lengths and decoded payloads
larger than 64 KiB. It refuses to overwrite an existing output. No Pillow or
other external Python package is required. PNG/JPEG and resizing are not
supported directly; export a suitably sized P6 image from your graphics tool.
CI exercises converter output against independently specified RGB565 words
and imports the generated file through the actual hosted executable on Linux
and native Windows PlatformIO.

## Application preview

STORAGE displays the optional installed texture on wide screens (at least
720x440). It preserves the compact layout and the original embedded crown.
The preview retrieves once on entry, keeps the immutable descriptor during the
visit and clears its pointer on exit. Missing assets are retried on re-entry.
Hosted smoke acceptance checks the four exact RGB565 quadrants in the actual
framebuffer and captures resource-preview.ppm. No new application or contract
changes are needed.

## Native mounted-media first slice

RAITH MountedReadOnlyFilesystem provides stdio-based reads and seeks on a
trusted mounted volume, without writes or directory listing. The experimental
Tab5 SD build wires it to the same ResourceManager and optional app stream
callback. The standard Tab5 build remains unchanged. This is read-only
resource access, not a writable native filesystem. The SD candidate needs
CI cross-compilation and physical acceptance. The dedicated TAB5 SD qualification
workflow builds the experimental environment on relevant source changes, independently
of the standard TAB5 first-light workflow.


The STORAGE telemetry capacity is the mounted filesystem's total size in MiB,
not its available space. The SD SPI pin mapping is verified against the vendor
[Tab5 microSD example](https://docs.m5stack.com/en/arduino/m5tab5/microsd).
Generate independent valid, corrupt and missing-texture fixtures using
`python3 tools/make_tab5_sd_fixture.py tab5-sd-fixtures`.
The script creates a new local directory only. See [physical acceptance](TAB5_SD_ACCEPTANCE.md).
