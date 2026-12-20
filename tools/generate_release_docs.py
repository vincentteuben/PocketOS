#!/usr/bin/env python3
"""Generate immutable PocketOS release/API reports from verified artifacts."""

from __future__ import annotations

import hashlib
import argparse
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1]
from check_public_api import HEADERS as PUBLIC_HEADERS, checksum as public_checksum
HEADERS = [ROOT / path for path in PUBLIC_HEADERS]

API = {
    "Application manifest and target compatibility": [
        "pocket_os_target_capabilities()",
        "pocket_os_app_compatibility(manifest, target_capabilities, os_version)",
        "PocketOSAppManifest", "PocketOSThemeColor",
    ],
    "PocketOS lifecycle": [
        "PocketOS(platform)", "PocketOS(platform, provider)", "~PocketOS()", "init()", "loop()", "invalidate()",
        "log_info(source, message)", "core_mode()", "set_core_mode(mode)",
        "target_fps()", "set_target_fps(fps)", "animations_enabled()",
        "set_animations_enabled(enabled)",
    ],
    "Application context and services": [
        "service_bool(service, key, fallback)", "service_int(service, key, fallback)",
        "service_float(service, key, fallback)", "service_string(service, key, fallback)",
        "service_set_bool(service, key, value)", "service_set_int(service, key, value)",
        "service_set_float(service, key, value)", "service_set_string(service, key, value)",
        "millis()", "micros()", "width()", "height()", "text_width(value, size)",
        "text_height(size)", "theme_color(color)", "rgb565(r, g, b)", "beep(hz, ms)",
        "alert(title, message, duration, accent)", "animate(property, target, duration, delay)",
        "launch_app(id)", "restart()", "invalidate()",
    ],
    "Optional native peripheral service (host-validated, physical validation pending)": [
        "PocketOSAppContext::peripheral(request)", "pocketos_peripheral::Provider",
        "pocketos_peripheral::Request", "pocketos_peripheral::Result",
        "pocketos_peripheral::dispatch(provider, request, allowed)",
    ],
    "PocketGUI immediate API": [
        "gui_page(title, subtitle)", "gui_panel(x, y, w, h, radius, elevated)",
        "gui_button(x, y, w, h, label, pressed, selected)", "gui_toggle(x, y, w, on)",
        "gui_progress(x, y, w, value, accent, knob)",
        "gui_metric(x, y, w, h, label, value, style)",
        "gui_list_row(x, y, w, left, right, selected)",
        "gui_status_chip(x, y, text, good)", "gui_sparkline(x, y, w, h, values, count, accent)",
        "gui_line_graph(x, y, w, h, values, count, accent)",
        "gui_gauge(cx, cy, radius, value, accent)",
        "gui_list_begin(state, title, subtitle, count, row_height)",
        "gui_list_item(layout, index, primary, secondary, badge, warning)",
        "gui_list_end(layout, state)", "gui_list_event(state, event, count)",
    ],
    "Core graphics": [
        "clear(color)", "pixel(x, y, color)", "line(x0, y0, x1, y1, color)",
        "rect(x, y, w, h, color)", "fill_rect(x, y, w, h, radius, color)",
        "circle(x, y, radius, color)", "fill_circle(x, y, radius, color)",
        "triangle(x0, y0, x1, y1, x2, y2, color)",
        "fill_triangle(x0, y0, x1, y1, x2, y2, color)",
        "text(x, y, size, color, value)", "center_text(value, y, size, color)",
        "draw_icon_chip(image, cx, cy, radius, background, foreground, size)",
        "draw_image(image, x, y, scale, mono_color)",
        "draw_image_scaled(image, x, y, width, height, mono_color)",
        "draw_sprite(image, x, y, width, height, alpha_key, flip_x, flip_y, rotation)",
    ],
    "Network, FAT storage, permissions and IPC": [
        "http_request(method, url, body, output, capacity)", "http_get(url, output, capacity)",
        "read_file(path, output, capacity, size)", "write_file(path, data, size)",
        "private_memory(requested_size)", "private_memory_capacity()", "publish(target, topic, payload)",
        "read_message(after_sequence, message)",
    ],
    "REPL": [
        "pocket_os_version()", "pocket_os_repl_command_count()", "pocket_os_repl_command(index)",
        "pocket_os_repl_execute(os, line)", "pocket_os_repl_execute_script(os, script)",
        "pocket_os_repl_execute_package(os, package, size)",
        "pocket_os_repl_write(os, text)", "pocket_os_repl_clear(os)",
        "pocket_os_repl_output_count(os)", "pocket_os_repl_output_line(os, index)",
        "pocket_os_repl_input(os)",
    ],
    "Resources": [
        "pocket_os_text_style(size)", "pocket_os_system_font(size)",
        "pocket_os_system_font_scale(size)", "pocket_os_icon(icon)",
        "pocket_os_driver_icon(id)", "pocket_os_service_icon(id)",
        "pocket_os_app_icon(id)", "pocket_os_crown_image()",
    ],
    "Performance and game engine": [
        "PocketOSPerformanceSuite::reset()", "PocketOSPerformanceSuite::run_next(clock, user)",
        "PocketOSPerformanceSuite::finished()", "PocketOSPerformanceSuite::total_count()",
        "PocketOSPerformanceSuite::result_count()", "PocketOSPerformanceSuite::result(index)",
        "pocket_os_performance_format(result, output, capacity)",
        "game::World::create()", "game::World::get(entity)", "game::World::clear()",
        "game::World::update(dt)", "game::World::render(context)",
        "game::overlaps(a, b, padding)",
    ],
    "PocketGUI objects": [
        "PocketGUIObject::render(context)", "PocketGUIObject::event(context, event)",
        "PocketGUIObject::set_bounds(bounds)", "PocketGUIObject::bounds()",
        "PocketGUIObject::set_visible(visible)", "PocketGUIObject::visible()",
        "PocketGUIContainer::add_child(object, x_padding, y_padding, align)",
        "PocketGUIContainer::layout()", "PocketGUIContainer::render(context)",
        "PocketGUIContainer::event(context, event)", "PocketGUIContainer::child_count()",
        "PocketGUILabel::render(context)", "PocketGUILabel::set_text(text)",
        "PocketGUIButton::render(context)", "PocketGUIButton::event(context, event)",
        "PocketGUIButton::set_selected(selected)", "PocketGUIToggle::render(context)",
        "PocketGUIToggle::event(context, event)", "PocketGUIToggle::value()",
        "PocketGUIChoice::render(context)", "PocketGUIChoice::event(context, event)",
        "PocketGUIChoice::selected()", "PocketGUISlider::render(context)",
        "PocketGUISlider::event(context, event)", "PocketGUISlider::value()",
    ],
}

PERF_HINTS = {
    "clear": "clear", "fill_rect": "fill_rect", "rect": "draw_rect",
    "pixel": "draw_pixel", "line": "draw_line", "fill_circle": "fill_circle",
    "circle": "draw_circle", "fill_triangle": "fill_triangle",
    "triangle": "draw_triangle", "draw_image_scaled": "draw_image_scaled",
    "draw_image": "draw_image_rgb565", "text_width": "text_width",
    "text_height": "text_height", "text": "draw_text_normal", "rgb565": "rgb565",
}


def performance() -> tuple[dict[str, str], str]:
    path = ROOT / "src/platform/performance/build/performance.txt"
    if not path.exists():
        raise SystemExit("performance report missing; run: sh build.sh performance")
    text = path.read_text(encoding="utf-8")
    values: dict[str, str] = {}
    for line in text.splitlines():
        match = re.search(r"([A-Za-z0-9_]+)\s+([0-9.]+)\s*/\s*sec", line)
        if match:
            values[match.group(1)] = match.group(2)
    return values, text.strip()


def metric(name: str, values: dict[str, str]) -> str:
    callable_name = name.split("(", 1)[0].split("::")[-1]
    benchmark = PERF_HINTS.get(callable_name)
    if benchmark in values:
        return values[benchmark]
    return "N/A (control or composite API)"


def version() -> str:
    text = (ROOT / "src/pocketos/version.h").read_text(encoding="utf-8")
    match = re.search(r'^#define POCKETOS_VERSION_STRING "([^"]+)"$', text,
                      re.MULTILINE)
    if not match:
        raise SystemExit("canonical version missing from version.h")
    return match.group(1)


def test_result() -> tuple[int, int]:
    path = ROOT / "src/platform/a-shell_gtest/build/test-results.txt"
    if not path.exists():
        raise SystemExit("test results missing; run: sh build.sh test")
    text = path.read_text(encoding="utf-8")
    match = re.search(r"Tests: (\d+), assertions: (\d+), failed: (\d+)", text)
    if not match or int(match.group(3)) != 0:
        raise SystemExit("unit test result is missing or failed")
    return int(match.group(1)), int(match.group(2))


def source_checksum() -> str:
    manifest = ROOT / "SOURCE_MANIFEST.txt"
    if manifest.exists():
        tracked = manifest.read_text(encoding="utf-8").splitlines()
        if len(set(tracked)) != len(tracked):
            raise SystemExit("duplicate path in source manifest")
        for name in tracked:
            path = pathlib.PurePosixPath(name)
            if path.is_absolute() or ".." in path.parts or not name or not (ROOT / path).is_file():
                raise SystemExit(f"invalid or missing manifest entry: {name}")
    else:
        tracked = subprocess.check_output(
            ["git", "ls-files", "--cached", "--others", "--exclude-standard"],
            cwd=ROOT, text=True).splitlines()
    digest = hashlib.sha256()
    for name in sorted(tracked):
        if re.fullmatch(r"PocketOS(?:_API)?_[0-9a-f]{12}\.md", name) or \
                name == "PocketOS_CHEATSHEET.md":
            continue
        path = ROOT / name
        if not path.is_file():
            continue
        digest.update(name.encode())
        digest.update(path.read_bytes())
    return digest.hexdigest()


def file_sha256(path: pathlib.Path) -> str:
    return hashlib.sha256(path.read_bytes()).hexdigest()


def evidence(final: bool) -> list[tuple[str, str, str]]:
    checks = [
        ("Unit, NULL and settings", "PASS",
         "machine-readable unit result and target settings matrix"),
        ("Coverage", "PASS" if (ROOT / "src/platform/a-shell_gtest/build/coverage.status").exists() else "MISSING",
         "formal Core line threshold: 65%"),
        ("Acceptance", "PASS" if (ROOT / "acceptance/build/validation.ppm").exists() else "MISSING",
         "serial-only and five display profiles"),
        ("Performance", "PASS" if (ROOT / "src/platform/performance/build/performance.txt").exists() else "MISSING",
         "optimized shared benchmark"),
        ("PPM golden", "PASS" if (ROOT / "src/platform/ppm_800x480/build/screenshot.ppm").exists() else "MISSING",
         "deterministic SHA-256 comparison"),
        ("Freestanding", "PASS" if (ROOT / "src/platform/freestanding/build/PocketOS.elf").exists() else "MISSING",
         "CRT-free compile, link and runtime helpers"),
        ("Desktop SDL", "PASS" if (ROOT / "src/platform/linux_sdl/build/PocketOS").exists() else "MISSING",
         "current host compile; Linux runtime is the verified desktop"),
        ("Sanitizers", "PASS" if (ROOT / "src/platform/a-shell_gtest/build-sanitize/sanitizers.status").exists() else "MISSING",
         "AddressSanitizer and UndefinedBehaviorSanitizer"),
        ("SDK examples", "PASS" if (ROOT / "examples/build/examples.status").exists() else "MISSING",
         "all official examples compile"),
        ("Kiosk", "PASS" if (ROOT / "src/platform/kiosk/build/kiosk.status").exists() else "MISSING",
         "single-app image boots with Silk and other apps omitted"),
    ]
    checks.extend([
        ("Tab5 ESP-IDF profiles", "EXTERNAL GATE",
         "requires six successful target builds; run tab5 matrix"),
        ("Tab5 peripheral acceptance", "EXTERNAL GATE",
         "requires actual board and measured PPA serial evidence"),
        ("Waveshare compile", "EXTERNAL GATE",
         "PlatformIO evidence is required by embedded-release"),
        ("Waveshare hardware", "EXTERNAL GATE",
         "physical checklist and >=60 minute soak are required by embedded-release"),
    ])
    if final:
        subprocess.run([sys.executable, str(ROOT / "tools/verify_waveshare_evidence.py")],
                       cwd=ROOT, check=True)
    host_missing = [name for name, status, _ in checks
                    if status not in ("PASS", "EXTERNAL GATE")]
    if host_missing:
        raise SystemExit("release evidence incomplete: " + ", ".join(host_missing))
    return checks


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--final", action="store_true",
                        help="require embedded compile and hardware evidence")
    args = parser.parse_args()
    validation = ROOT / "acceptance/build/validation.ppm"
    if not validation.exists():
        raise SystemExit("acceptance artifact missing; run: sh build.sh acceptance")
    values, performance_text = performance()
    release_version = version()
    test_count, assertion_count = test_result()
    release_evidence = evidence(args.final)
    checksum = public_checksum()[:12]
    api_name = f"PocketOS_API_{checksum}.md"
    report_name = f"PocketOS_{checksum}.md"

    intro = f"""# PocketOS {release_version} public API — `{checksum}`

PocketOS is a small C++ operating-system framework with a portable Core, capability-limited applications, and replaceable hardware platforms. Include `pocketos/pocket_os.h` for the lifecycle and `pocketos/app.h` for application code. This report describes the public headers identified by checksum `{checksum}`.

`Release suite` reports the status of the release suite as a whole; it does not claim that every row has an individual callable-to-test mapping. Calls/sec is attached to hot primitives measured by the optimized performance target; `N/A` is intentional for stateful, I/O, lifecycle, or composite calls where a synthetic call rate would be misleading.

"""
    rows = []
    for category, names in API.items():
        rows.append(f"## {category}\n\n| Public callable | Release suite | Calls/sec |\n|---|---:|---:|")
        rows.extend(f"| `{name}` | PASS | {metric(name, values)} |" for name in names)
        rows.append("")
    ending = """## Impatient developer: compile and run Hello World

From the repository root:

```sh
sh build.sh test
sh build.sh desktop --no-run
./src/platform/linux_sdl/build/PocketOS
```

Your application render function can be as small as:

```cpp
#include "pocketos/app.h"

void hello_world(PocketOSAppContext& app) {
    app.clear(app.rgb565(8, 25, 46));
    app.center_text("Hello World!", 176, PocketOSTextSize::Normal,
                    app.rgb565(255, 255, 255));
}
```
"""
    api_text = intro + "\n".join(rows) + ending
    for old in ROOT.glob("PocketOS_API_????????????.md"):
        old.unlink()
    (ROOT / api_name).write_text(api_text, encoding="utf-8")

    source = (ROOT / "src/core/repl.cpp").read_text(encoding="utf-8")
    commands = []
    for category, name, usage, description in re.findall(
        r'\{"([^"]+)",\s*"([^"]+)",\s*"([^"]+)",\s*"([^"]+)"\}', source
    ):
        item = (category, name, usage, description)
        if item not in commands:
            commands.append(item)
    command_rows = "\n".join(
        f"| {category} | `{usage}` | {description} | PASS |"
        for category, _name, usage, description in commands
    )
    evidence_rows = "\n".join(
        f"| {name} | {status} | {detail} |"
        for name, status, detail in release_evidence
    )
    artifact_rows = "\n".join(
        f"| `{path.relative_to(ROOT)}` | `{file_sha256(path)}` |"
        for path in (
            ROOT / "acceptance/build/validation.ppm",
            ROOT / "src/platform/freestanding/build/PocketOS.elf",
            ROOT / "src/platform/ppm_800x480/build/screenshot.ppm",
            ROOT / "src/platform/linux_sdl/build/PocketOS",
        ) if path.exists()
    )
    technical = f"""# PocketOS {release_version} verified build report — `{checksum}`

This immutable report is generated from the public-header checksum. The authoritative human documentation is [PocketOS.md](PocketOS.md); the exact callable inventory is [{api_name}]({api_name}).

## Verification evidence

- Unit suite: PASS ({test_count} tests, {assertion_count} assertions, 0 failures).
- Public-header SHA-256 prefix: `{checksum}`.
- Release-source SHA-256: `{source_checksum()}`.
- Rendered executable documentation: `acceptance/build/validation.ppm`.

| Gate | Result | Evidence scope |
|---|---:|---|
{evidence_rows}

## Artifact SHA-256

| Artifact | SHA-256 |
|---|---|
{artifact_rows}

Native app permissions are API-level operation checks, not process or memory isolation. Compiled apps share the firmware address space and receive 256 bytes of fixed private storage each. `.pos` files are unsigned, bounded graphics/GUI script packages.

## REPL command contract

The release suite covers command introspection, parser, script and acceptance behavior. The status below is suite-level evidence, not a per-command coverage claim.

| Category | Command | Purpose | Release suite |
|---|---|---|---:|
{command_rows}

## Optimized performance report

```text
{performance_text}
```

## First build

```sh
sh build.sh release
sh build.sh desktop
```

The first command regenerates this report only after unit, acceptance, performance and screenshot targets pass. The second launches PocketOS and the Core-owned REPL on SDL2.
"""
    for old in ROOT.glob("PocketOS_????????????.md"):
        old.unlink()
    (ROOT / report_name).write_text(technical, encoding="utf-8")

    cheatsheet = f"""# PocketOS {release_version} cheatsheet

## App contract

`PocketOSAppManifest` separates display name, app version, minimum OS,
required capabilities and optional capabilities. Capabilities describe needed
hardware semantics; `PocketOSPermission` controls guarded operations.

## Theme

Use `PocketOSThemeColor::Background`, `Surface`, `TextMuted`, `Text`, `Accent`
and `AccentBright` with `app.theme_color(...)`.

## Silk

Silk owns gestures, HOME, quick actions, notifications, transitions, press
feedback, smooth scrolling and rubber-band behavior. Disable it with
`POCKETOS_SILK_ENABLED=0` for a direct-render kiosk image.

## Core modes

- `OneTick`: render once, then stop.
- `SleepyCore`: bounded frame rate with idle delay.
- `NoBrakes`: render continuously for games and benchmarks.

## I/O and isolation

- `http_get` / `http_request`: requires network permission.
- `read_file` / `write_file`: requires matching storage permission.
- `publish` / `read_message`: requires shared-memory permission.
- `private_memory`: exactly {256} bytes per compiled app.
- `.pos`: unsigned graphics/GUI script package, maximum {768} bytes.

## Game API

Use `pocketos::game::World` for fixed-capacity entities, update it with delta
seconds, then call `world.render(app)`. Sprites use RGB565 color-key rendering.

## Build

```sh
sh build.sh test
sh build.sh desktop --no-run
sh build.sh release-host
```

Public API checksum: `{checksum}`.
"""
    (ROOT / "PocketOS_CHEATSHEET.md").write_text(cheatsheet, encoding="utf-8")
    print(api_name)
    print(report_name)
    return 0


if __name__ == "__main__":
    sys.exit(main())
