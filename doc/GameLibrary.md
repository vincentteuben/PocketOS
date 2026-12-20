# PocketOS Game Library

Native C++17 game development reference for PocketOS 1.1.0. Audited against
[`31c818f`](https://github.com/vincentteuben/PocketOS/commit/31c818f873d77a1ca0c7d356d14d93e5b176859d).
The implementation is the header-only [`pocketos/game.h`](../src/pocketos/game.h).
Include it in a native app; there is no separate engine to initialize or link.

## 1. What the library does

`pocketos::game` is a small, fixed-storage 2D entity helper for embedded games.
It provides a world, transforms, velocities, RGB565 sprites, four draw layers,
position integration and simple axis-aligned overlap tests. It does not
own a game loop, display, input device, audio device or filesystem.

| Layer | Responsibility |
| --- | --- |
| PocketOS Core | Frame cadence, graphics, time, services and app lifecycle |
| SILK | System navigation, events and overlays |
| `pocketos::game::World` | Fixed collection of entities, movement and sprite rendering |
| Game application | Rules, input mapping, collisions and their response, levels, state, assets, sound |
| PocketGUI | Optional menus, settings, HUD and other UI components |

This guide concerns built-in native C++ apps using `PocketOSAppContext`, not
RAITH web-preview apps in the Store or `.pos` packages. Those formats do not
automatically receive this C++ API; see [native Store](STORE_NATIVE.md) and
[community development](COMMUNITY.md).

## 2. Public API

```cpp
#include "pocketos/game.h"
```

All names below live in the `pocketos::game` namespace.

| Type | Fields / defaults | Meaning |
| --- | --- | --- |
| `EntityId` | `uint8_t` | Reusable index into a particular world |
| `InvalidEntity` | `0xFF` | Returned when the world cannot allocate an entity |
| `Transform` | `x=0, y=0, scale=1, rotation=0` | Centre position in logical pixels, uniform scale, rotation in degrees |
| `Velocity` | `x=0, y=0` | Movement in logical pixels per second when `dt` is in seconds |
| `Sprite` | `image=nullptr, width=0, height=0, alpha_key=0xF81F, layer=0` | Borrowed image descriptor, unscaled destination width/height, transparent RGB565 colour and draw layer |
| `Entity` | `alive=false`, `transform`, `velocity`, `sprite` | Plain data owned by a world |

| Operation | Behaviour |
| --- | --- |
| `World::MaxEntities` | 32 fixed slots; no heap allocation |
| `EntityId create()` | Resets and activates the first dead slot; returns `InvalidEntity` when all slots are occupied |
| `Entity* get(EntityId)` | Mutable borrowed pointer to an alive entity; returns `nullptr` for dead or out-of-range IDs |
| `void clear()` | Resets all slots; previously stored IDs no longer identify their original entities |
| `void update(float dt)` | For each alive entity, adds `velocity.x * dt` to `transform.x` and `velocity.y * dt` to `transform.y` |
| `void render(PocketOSAppContext&)` | Draws all alive entities with a non-null image in layers 0 through 3, lowest layer first, in slot order within a layer |
| `bool overlaps(const Entity&, const Entity&, float padding=0)` | Strict axis-aligned bounding-box overlap in logical pixels |

There is no dedicated `destroy()` method yet. To release an individual slot,
set its entity's `alive` field to `false` and discard the ID immediately.
`get()` will reject the ID while dead, but `create()` may reuse the same index
for a new entity. IDs have no generation counter. Never cache an entity pointer
or ID past a clear, removal or replacement; a pointer may still address storage
that now belongs to another entity. The world must outlive its borrowed pointers.
An entity can be invisible and still move (e.g. null image or non-rendered layer).

Use a separate world per game instance. Its array stores all 32 entities inline;
check `sizeof(World)` on the target and budget it explicitly. It is not safe to
assume it fits in the default 256-byte `PocketOSAppContext::private_memory()` slot.
Static game state is a simple option only for a deliberate single-instance app;
real multi-instance applications need separately owned state and lifetimes.

## 3. Coordinate system and sprite assets

- Origin is the top-left of the logical framebuffer; positive X goes right,
  positive Y goes down. Use `context.width()` and `context.height()` rather
  than hard-coding the display size. The platform handles physical orientation.
- `Transform::x/y` are the sprite **centre**, not its top-left.
- Destination size is `int(sprite.width * scale)` by `int(sprite.height * scale)`.
  The draw origin is `int(x) - width/2`, `int(y) - height/2`; these conversions
  truncate towards zero. Width and height need not equal the source image size.
  Avoid accidentally applying the intended scale twice.
- Use layers 0–3. Other layer values are silently skipped. Later sprites in
  the same layer cover earlier sprites where their pixels are opaque.
- The sprite path requires `PocketOSImageType::RGB565` and
  `PocketOSSurfaceFormat::RGB565`, not a 1/2/4/8-bit mask. Supply a valid
  nonzero source size and enough native-endian `uint16_t` pixel data.
- `alpha_key` (default magenta, `0xF81F`) is a transparent colour key, not an
  alpha channel. Every source pixel with this exact value is skipped. Use a
  key that does not occur in the visible art.
- The current renderer scales and rotates with nearest-neighbour sampling.
  Rotation is restricted to the destination rectangle; corners may be clipped.
  `World::render()` currently passes both flip flags as false and converts the
  rotation to integer degrees. Use `context.draw_sprite()` directly when a
  custom flip is required.
- Keep source pixel data, `PocketOSSurface`, and `PocketOSImage` alive and immutable
  while a sprite can draw them. No asset ownership, file loading or decompression
  is provided by `World`. See [resource contracts](FILESYSTEM_RESOURCES.md).
- Validate game data: finite positions, velocities, scales and rotation; positive
  sizes and scale; reasonable display-sized bounds. The helper does not sanitize
  NaNs, extreme integer conversions, zero-size images or all malformed data.

## 4. Timing and collision rules

PocketOS calls the current app's `update` callback during its frame path, not
at a guaranteed fixed timestep. Keep simulation time separate from FPS. Use
`uint32_t elapsed = now - previous` with the monotonic `context.millis()` clock
(unsigned subtraction handles normal clock wrap); convert milliseconds to
seconds before calling `World::update()`. A clamped delta (e.g. 50 ms) avoids a
large jump after a stall but discards elapsed time. For deterministic games
use a bounded fixed-step accumulator in your own game logic instead.

A frame normally does this:

1. Read input and elapsed time.
2. Apply game rules (e.g. change velocity, apply gravity or update AI).
3. Call `world.update(dt)`; resolve map limits and collisions yourself.
4. Draw/clear the background, call `world.render(context)`, then draw the HUD.

`World::render` does not clear the framebuffer or request a new OS frame.
Clear/redraw the old sprite area or the relevant background; otherwise moving
sprites can leave trails. `context.invalidate()` requests a redraw after changes
outside the render path. Normal Core frame scheduling is sufficient for simple
motion. `NoBrakes` bypasses normal frame pacing; it is not a guaranteed FPS and
can increase CPU/power use. A game that changes Core mode should restore the
previous mode on exit.

For collision, `overlaps(a,b,padding)` compares the absolute centre distance
on each axis to the sum of the half-sizes. For example, each X half-size is
`width * scale / 2 - padding`. Both comparisons use strict `<`: exactly touching
edges are not collisions. Positive padding shrinks both entities' half-sizes;
negative padding expands them. Use a nonnegative padding smaller than the
scaled half-width and half-height of both entities for ordinary hitboxes.
The function ignores rotation, transparency, draw layers, `alive` and image
availability; check entity validity and dimensions yourself. It does not
prevent tunnelling at high velocity, report collision normals or resolve
penetration. It is a predicate, not a physics engine.

## 5. Original example: Moving Beacon

This intentionally small native showcase draws a moving diamond and a fixed
beacon. Tap to reverse direction; a newly detected overlap plays a short tone
where audio is available. It keeps the normal Core pacing, uses one borrowed
RGB565 asset and tests the collision helper. It needs no external asset or
platform API.

The following is a complete example app translation unit (not part of the
built-in catalogue). It deliberately owns one static game instance, as in the
existing Flappy showcase; do not copy this storage arrangement into a
multi-instance runtime without adapting state ownership.

```cpp
#include "apps/app_support.h"
#include "pocketos/game.h"

namespace {
using namespace pocketos::game;

constexpr uint16_t Key = 0xF81F;
constexpr uint16_t Blue = 0x067F;
constexpr uint16_t White = 0xFFFF;
const uint16_t pixels[] = {
    Key,  Blue, Key,
    Blue, White, Blue,
    Key,  Blue, Key
};
const PocketOSSurface surface = {
    PocketOSSurfaceFormat::RGB565, 3, 3, sizeof(pixels), pixels
};
const PocketOSImage image = {PocketOSImageType::RGB565, &surface};

struct State {
    World world;
    EntityId mover = InvalidEntity;
    EntityId beacon = InvalidEntity;
    uint32_t previous_ms = 0;
    bool touching = false;
} game;

constexpr float Speed = 60.0f;
constexpr int Size = 18;

void init(PocketOSAppContext& c) {
    game.world.clear();
    game.mover = game.world.create();
    game.beacon = game.world.create();
    game.previous_ms = c.millis();
    game.touching = false;

    auto* a = game.world.get(game.mover);
    auto* b = game.world.get(game.beacon);
    if (!a || !b) return;
    a->transform = {c.width() * 0.25f, c.height() * 0.5f, 1, 0};
    a->velocity = {Speed, 0};
    a->sprite = {&image, Size, Size, Key, 1};
    b->transform = {c.width() * 0.75f, c.height() * 0.5f, 1, 0};
    b->sprite = {&image, Size, Size, Key, 0};
}

void update(PocketOSAppContext& c) {
    const uint32_t now = c.millis();
    const uint32_t elapsed = now - game.previous_ms;
    game.previous_ms = now;
    const float dt = (elapsed > 50u ? 50u : elapsed) * 0.001f;
    auto* a = game.world.get(game.mover);
    auto* b = game.world.get(game.beacon);
    c.clear(c.theme_color(PocketOSThemeColor::Background));
    if (!a || !b || c.width() <= Size || c.height() <= Size) return;

    game.world.update(dt);
    const float left = Size * 0.5f;
    const float right = c.width() - left;
    if (a->transform.x < left) {
        a->transform.x = left;
        a->velocity.x = Speed;
    } else if (a->transform.x > right) {
        a->transform.x = right;
        a->velocity.x = -Speed;
    }
    a->transform.y = b->transform.y = c.height() * 0.5f;
    b->transform.x = c.width() * 0.75f;
    if (b->transform.x > right) b->transform.x = right;
    if (b->transform.x < left) b->transform.x = left;

    const bool touching = overlaps(*a, *b, 2.0f);
    if (touching && !game.touching) c.beep(880, 24);
    game.touching = touching;
    game.world.render(c);
}

bool event(PocketOSAppContext& c, const PocketOSEvent& e) {
    if (e.type != PocketOSEventType::Tap &&
        e.type != PocketOSEventType::KeyActivate) return false;
    auto* a = game.world.get(game.mover);
    if (!a) return false;
    a->velocity.x = -a->velocity.x;
    c.invalidate();
    return true;
}

void exit_game(PocketOSAppContext&) {
    game.world.clear();
    game.mover = game.beacon = InvalidEntity;
    game.touching = false;
}
} // namespace

PocketOSApp pocket_os_beacon_app() {
    return pocketos_app::make_descriptor(
        "BEACON", "Moving Beacon", pocket_os_app_icon("HELLO"),
        init, update, exit_game, event, nullptr, 0, nullptr, 0,
        Blue, false, true);
}
```

The sample explicitly requests fullscreen rendering (`true` in the descriptor).
SILK still owns system navigation; fullscreen is not a way to capture all input.
The clear, update, rendering and sound paths use only the shared app API.

To integrate a real new built-in app, follow the existing
[`HELLO`](../src/apps/hello_world/hello_world.cpp) and
[`FLAPPY`](../src/apps/flappy/flappy.cpp) structure. Use a separate source and
`runtime.h` declaring the descriptor factory; add its guarded feature macro
and default in [`settings.h`](../src/pocketos/settings.h), its catalogue entry
and capability requirements in [`pocket_os_apps.cpp`](../src/apps/pocket_os_apps.cpp),
its translation unit in [`sources.sh`](../src/sources.sh) and each applicable
build manifest (e.g. [`src/CMakeLists.txt`](../src/CMakeLists.txt)). Enable only
supported target profiles; follow the [build and target guide](BUILD_AND_TARGETS.md).
Provide original art or assets with compatible licences, and use the accepted
review path for any upstream change. The example uses an existing generic icon
as a placeholder, not a new game logo.

## 6. Input, UI and sound

Use `PocketOSEvent` for app event callbacks. Return true only for handled
input. See [CONTROLS.md](../CONTROLS.md) and [SILK gestures](silk-gestures.md) for
the authoritative target-specific mappings, which must not be redefined here.

For continuous movement/look input, the optional `INPUT` service publishes
`move_x`, `move_y`, `look_x`, `look_y`, `look_dx`, `look_dy`, and `look_sequence`;
read for example `context.service_float("INPUT", "move_x", 0.0f)`.
The service also publishes action counters `jump_count`, `primary_count`,
`secondary_count`, `reset_count`, `select_count` and `selected_slot` (fallback
`-1` for no slot). Read/snapshot counters, compare with the last observed value,
and consume differences deliberately; holding or polling a single value is
not a new action. For look deltas use the sequence to avoid replaying the same
published sample on faster game frames. The service is periodically updated,
not a raw event queue; support and mappings depend on the target. For a complete
list see [`services/input.cpp`](../src/services/input.cpp).

Use [PocketGUI](PocketGUI.md) and the theme for menus or HUD controls. Core
`context.animate(property, target, duration_ms, delay_ms)` is optional for
UI or game visual effects, but its storage must remain valid while the animation
is active; it is independent of the World update and is not sprite-sheet animation.

For sound, use `context.beep(hz, duration_ms)` for simple effects, or
`context.play_pcm(samples, frames, rate, channels)` for immutable signed PCM16
assets. PCM play is nonblocking and the caller must keep assets alive during
playback. Check the boolean return; unavailable, muted, or unsupported audio
must not break the game. A game using a mandatory capability should declare it
in its app manifest; optional audio may be treated as silence. See [Audio](Audio.md)
and [`PocketOSAppContext`](../src/pocketos/app.h). RIDDIM is an app-specific
music stack, not a dependency of `World`.

## 7. Testing and performance

Run `sh build.sh fast` for the established device-free baseline. See the
[graphics test standard](GRAPHICS_TESTS.md) for deterministic RGB565 expected
images. It is important to distinguish a fast baseline pass from dedicated
Game Library coverage and physical device acceptance.

Recommended game-specific tests (not claims that all currently exist):

| Test | Expected result |
| --- | --- |
| Empty/capacity | First 32 creations succeed; 33rd returns `InvalidEntity`; invalid IDs return null |
| Clear/reuse | Dead IDs return null until reused; fresh entities have default values |
| Motion | Position changes by velocity times dt; zero dt leaves it unchanged |
| Bounds | App clamps movement and handles changed or very small display geometry |
| Collision | Separated, overlapping, exactly touching; positive padding and scaled bounds |
| Layers | 0–3 in order; dead, null-image and out-of-range layer entities not drawn |
| Pixels | Manually authored RGB565 oracle for colour-key transparency, clipping, scaling and rotation |
| Lifecycle/input | Repeated launch/exit, no stale state or duplicate input/collision sounds |
| Optional capabilities | Game remains playable with audio, controller or other optional hardware absent |

Keep the sprite destination small, avoid unnecessary full-screen damage,
benchmark on the intended target and choose an appropriate frame rate. The
current `World` scans all 32 slots for every update and all 32 slots per render
layer; there is no dynamic sort or allocation. The actual software sprite
renderer cost grows with destination pixel area. Profiling on a desktop or
headless test does not qualify FPS, latency or audio on a device.

## 8. Current limits and related examples

- No automatic physics, collision response, tilemap, pathfinding, scene graph,
  particle system, camera, entity hierarchy, sprite atlas animation, or game
  save/load API in `game.h` itself.
- No separate entity removal method with stale-handle protection; no dynamic
  entity/layer capacity, z sorting beyond four layers, or per-sprite flip fields.
- No multiplayer or networking abstraction, no independent sound engine.
- `World` does not implement a scheduler or threads. Portable native apps use
  Core and services, not platform or driver callbacks directly.
- [`Flappy`](../src/apps/flappy/flappy.cpp) uses the library for sprite movement
  and rendering and implements its own gravity, obstacles, timing and rules.
  It is an existing showcase, not a proof of complete physics or library tests.
- [`PocketCube`](../src/apps/pocket_cube/pocket_cube.cpp) and
  [`Groveguard`](../src/apps/groveguard/groveguard.cpp) are other game-style
  applications with their own rendering/game logic; do not assume all games
  are implemented through `World`.

For the engineering inventory and coverage gaps see
[Foundation C16 — Game helper API](foundation/SUBSYSTEMS.md).
