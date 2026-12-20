# PocketOS 1.1.0 public API — `381af168d95a`

PocketOS is a small C++ operating-system framework with a portable Core, capability-limited applications, and replaceable hardware platforms. Include `pocketos/pocket_os.h` for the lifecycle and `pocketos/app.h` for application code. This report describes the public headers identified by checksum `381af168d95a`.

`Release suite` reports the status of the release suite as a whole; it does not claim that every row has an individual callable-to-test mapping. Calls/sec is attached to hot primitives measured by the optimized performance target; `N/A` is intentional for stateful, I/O, lifecycle, or composite calls where a synthetic call rate would be misleading.

## Application manifest and target compatibility

| Public callable | Release suite | Calls/sec |
|---|---:|---:|
| `pocket_os_target_capabilities()` | PASS | N/A (control or composite API) |
| `pocket_os_app_compatibility(manifest, target_capabilities, os_version)` | PASS | N/A (control or composite API) |
| `PocketOSAppManifest` | PASS | N/A (control or composite API) |
| `PocketOSThemeColor` | PASS | N/A (control or composite API) |

## PocketOS lifecycle

| Public callable | Release suite | Calls/sec |
|---|---:|---:|
| `PocketOS(platform)` | PASS | N/A (control or composite API) |
| `PocketOS(platform, provider)` | PASS | N/A (control or composite API) |
| `~PocketOS()` | PASS | N/A (control or composite API) |
| `init()` | PASS | N/A (control or composite API) |
| `loop()` | PASS | N/A (control or composite API) |
| `invalidate()` | PASS | N/A (control or composite API) |
| `log_info(source, message)` | PASS | N/A (control or composite API) |
| `core_mode()` | PASS | N/A (control or composite API) |
| `set_core_mode(mode)` | PASS | N/A (control or composite API) |
| `target_fps()` | PASS | N/A (control or composite API) |
| `set_target_fps(fps)` | PASS | N/A (control or composite API) |
| `animations_enabled()` | PASS | N/A (control or composite API) |
| `set_animations_enabled(enabled)` | PASS | N/A (control or composite API) |

## Application context and services

| Public callable | Release suite | Calls/sec |
|---|---:|---:|
| `service_bool(service, key, fallback)` | PASS | N/A (control or composite API) |
| `service_int(service, key, fallback)` | PASS | N/A (control or composite API) |
| `service_float(service, key, fallback)` | PASS | N/A (control or composite API) |
| `service_string(service, key, fallback)` | PASS | N/A (control or composite API) |
| `service_set_bool(service, key, value)` | PASS | N/A (control or composite API) |
| `service_set_int(service, key, value)` | PASS | N/A (control or composite API) |
| `service_set_float(service, key, value)` | PASS | N/A (control or composite API) |
| `service_set_string(service, key, value)` | PASS | N/A (control or composite API) |
| `millis()` | PASS | N/A (control or composite API) |
| `micros()` | PASS | N/A (control or composite API) |
| `width()` | PASS | N/A (control or composite API) |
| `height()` | PASS | N/A (control or composite API) |
| `text_width(value, size)` | PASS | 114000000.000 |
| `text_height(size)` | PASS | 301764160.000 |
| `theme_color(color)` | PASS | N/A (control or composite API) |
| `rgb565(r, g, b)` | PASS | 898203584.000 |
| `beep(hz, ms)` | PASS | N/A (control or composite API) |
| `alert(title, message, duration, accent)` | PASS | N/A (control or composite API) |
| `animate(property, target, duration, delay)` | PASS | N/A (control or composite API) |
| `launch_app(id)` | PASS | N/A (control or composite API) |
| `restart()` | PASS | N/A (control or composite API) |
| `invalidate()` | PASS | N/A (control or composite API) |

## Optional native peripheral service (host-validated, physical validation pending)

| Public callable | Release suite | Calls/sec |
|---|---:|---:|
| `PocketOSAppContext::peripheral(request)` | PASS | N/A (control or composite API) |
| `pocketos_peripheral::Provider` | PASS | N/A (control or composite API) |
| `pocketos_peripheral::Request` | PASS | N/A (control or composite API) |
| `pocketos_peripheral::Result` | PASS | N/A (control or composite API) |
| `pocketos_peripheral::dispatch(provider, request, allowed)` | PASS | N/A (control or composite API) |

## PocketGUI immediate API

| Public callable | Release suite | Calls/sec |
|---|---:|---:|
| `gui_page(title, subtitle)` | PASS | N/A (control or composite API) |
| `gui_panel(x, y, w, h, radius, elevated)` | PASS | N/A (control or composite API) |
| `gui_button(x, y, w, h, label, pressed, selected)` | PASS | N/A (control or composite API) |
| `gui_toggle(x, y, w, on)` | PASS | N/A (control or composite API) |
| `gui_progress(x, y, w, value, accent, knob)` | PASS | N/A (control or composite API) |
| `gui_metric(x, y, w, h, label, value, style)` | PASS | N/A (control or composite API) |
| `gui_list_row(x, y, w, left, right, selected)` | PASS | N/A (control or composite API) |
| `gui_status_chip(x, y, text, good)` | PASS | N/A (control or composite API) |
| `gui_sparkline(x, y, w, h, values, count, accent)` | PASS | N/A (control or composite API) |
| `gui_line_graph(x, y, w, h, values, count, accent)` | PASS | N/A (control or composite API) |
| `gui_gauge(cx, cy, radius, value, accent)` | PASS | N/A (control or composite API) |
| `gui_list_begin(state, title, subtitle, count, row_height)` | PASS | N/A (control or composite API) |
| `gui_list_item(layout, index, primary, secondary, badge, warning)` | PASS | N/A (control or composite API) |
| `gui_list_end(layout, state)` | PASS | N/A (control or composite API) |
| `gui_list_event(state, event, count)` | PASS | N/A (control or composite API) |

## Core graphics

| Public callable | Release suite | Calls/sec |
|---|---:|---:|
| `clear(color)` | PASS | 1739562.625 |
| `pixel(x, y, color)` | PASS | 161812288.000 |
| `line(x0, y0, x1, y1, color)` | PASS | 13998250.000 |
| `rect(x, y, w, h, color)` | PASS | 26772434.000 |
| `fill_rect(x, y, w, h, radius, color)` | PASS | 5021520.500 |
| `circle(x, y, radius, color)` | PASS | 6734006.500 |
| `fill_circle(x, y, radius, color)` | PASS | 1565295.125 |
| `triangle(x0, y0, x1, y1, x2, y2, color)` | PASS | 6859382.500 |
| `fill_triangle(x0, y0, x1, y1, x2, y2, color)` | PASS | 380662.344 |
| `text(x, y, size, color, value)` | PASS | 123982.953 |
| `center_text(value, y, size, color)` | PASS | N/A (control or composite API) |
| `draw_icon_chip(image, cx, cy, radius, background, foreground, size)` | PASS | N/A (control or composite API) |
| `draw_image(image, x, y, scale, mono_color)` | PASS | 254668.938 |
| `draw_image_scaled(image, x, y, width, height, mono_color)` | PASS | 249687.891 |
| `draw_sprite(image, x, y, width, height, alpha_key, flip_x, flip_y, rotation)` | PASS | N/A (control or composite API) |

## Network, FAT storage, permissions and IPC

| Public callable | Release suite | Calls/sec |
|---|---:|---:|
| `http_request(method, url, body, output, capacity)` | PASS | N/A (control or composite API) |
| `http_get(url, output, capacity)` | PASS | N/A (control or composite API) |
| `read_file(path, output, capacity, size)` | PASS | N/A (control or composite API) |
| `write_file(path, data, size)` | PASS | N/A (control or composite API) |
| `private_memory(requested_size)` | PASS | N/A (control or composite API) |
| `private_memory_capacity()` | PASS | N/A (control or composite API) |
| `publish(target, topic, payload)` | PASS | N/A (control or composite API) |
| `read_message(after_sequence, message)` | PASS | N/A (control or composite API) |

## REPL

| Public callable | Release suite | Calls/sec |
|---|---:|---:|
| `pocket_os_version()` | PASS | N/A (control or composite API) |
| `pocket_os_repl_command_count()` | PASS | N/A (control or composite API) |
| `pocket_os_repl_command(index)` | PASS | N/A (control or composite API) |
| `pocket_os_repl_execute(os, line)` | PASS | N/A (control or composite API) |
| `pocket_os_repl_execute_script(os, script)` | PASS | N/A (control or composite API) |
| `pocket_os_repl_execute_package(os, package, size)` | PASS | N/A (control or composite API) |
| `pocket_os_repl_write(os, text)` | PASS | N/A (control or composite API) |
| `pocket_os_repl_clear(os)` | PASS | N/A (control or composite API) |
| `pocket_os_repl_output_count(os)` | PASS | N/A (control or composite API) |
| `pocket_os_repl_output_line(os, index)` | PASS | N/A (control or composite API) |
| `pocket_os_repl_input(os)` | PASS | N/A (control or composite API) |

## Resources

| Public callable | Release suite | Calls/sec |
|---|---:|---:|
| `pocket_os_text_style(size)` | PASS | N/A (control or composite API) |
| `pocket_os_system_font(size)` | PASS | N/A (control or composite API) |
| `pocket_os_system_font_scale(size)` | PASS | N/A (control or composite API) |
| `pocket_os_icon(icon)` | PASS | N/A (control or composite API) |
| `pocket_os_driver_icon(id)` | PASS | N/A (control or composite API) |
| `pocket_os_service_icon(id)` | PASS | N/A (control or composite API) |
| `pocket_os_app_icon(id)` | PASS | N/A (control or composite API) |
| `pocket_os_crown_image()` | PASS | N/A (control or composite API) |

## Performance and game engine

| Public callable | Release suite | Calls/sec |
|---|---:|---:|
| `PocketOSPerformanceSuite::reset()` | PASS | N/A (control or composite API) |
| `PocketOSPerformanceSuite::run_next(clock, user)` | PASS | N/A (control or composite API) |
| `PocketOSPerformanceSuite::finished()` | PASS | N/A (control or composite API) |
| `PocketOSPerformanceSuite::total_count()` | PASS | N/A (control or composite API) |
| `PocketOSPerformanceSuite::result_count()` | PASS | N/A (control or composite API) |
| `PocketOSPerformanceSuite::result(index)` | PASS | N/A (control or composite API) |
| `pocket_os_performance_format(result, output, capacity)` | PASS | N/A (control or composite API) |
| `game::World::create()` | PASS | N/A (control or composite API) |
| `game::World::get(entity)` | PASS | N/A (control or composite API) |
| `game::World::clear()` | PASS | 1739562.625 |
| `game::World::update(dt)` | PASS | N/A (control or composite API) |
| `game::World::render(context)` | PASS | N/A (control or composite API) |
| `game::overlaps(a, b, padding)` | PASS | N/A (control or composite API) |

## PocketGUI objects

| Public callable | Release suite | Calls/sec |
|---|---:|---:|
| `PocketGUIObject::render(context)` | PASS | N/A (control or composite API) |
| `PocketGUIObject::event(context, event)` | PASS | N/A (control or composite API) |
| `PocketGUIObject::set_bounds(bounds)` | PASS | N/A (control or composite API) |
| `PocketGUIObject::bounds()` | PASS | N/A (control or composite API) |
| `PocketGUIObject::set_visible(visible)` | PASS | N/A (control or composite API) |
| `PocketGUIObject::visible()` | PASS | N/A (control or composite API) |
| `PocketGUIContainer::add_child(object, x_padding, y_padding, align)` | PASS | N/A (control or composite API) |
| `PocketGUIContainer::layout()` | PASS | N/A (control or composite API) |
| `PocketGUIContainer::render(context)` | PASS | N/A (control or composite API) |
| `PocketGUIContainer::event(context, event)` | PASS | N/A (control or composite API) |
| `PocketGUIContainer::child_count()` | PASS | N/A (control or composite API) |
| `PocketGUILabel::render(context)` | PASS | N/A (control or composite API) |
| `PocketGUILabel::set_text(text)` | PASS | N/A (control or composite API) |
| `PocketGUIButton::render(context)` | PASS | N/A (control or composite API) |
| `PocketGUIButton::event(context, event)` | PASS | N/A (control or composite API) |
| `PocketGUIButton::set_selected(selected)` | PASS | N/A (control or composite API) |
| `PocketGUIToggle::render(context)` | PASS | N/A (control or composite API) |
| `PocketGUIToggle::event(context, event)` | PASS | N/A (control or composite API) |
| `PocketGUIToggle::value()` | PASS | N/A (control or composite API) |
| `PocketGUIChoice::render(context)` | PASS | N/A (control or composite API) |
| `PocketGUIChoice::event(context, event)` | PASS | N/A (control or composite API) |
| `PocketGUIChoice::selected()` | PASS | N/A (control or composite API) |
| `PocketGUISlider::render(context)` | PASS | N/A (control or composite API) |
| `PocketGUISlider::event(context, event)` | PASS | N/A (control or composite API) |
| `PocketGUISlider::value()` | PASS | N/A (control or composite API) |
## Impatient developer: compile and run Hello World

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
