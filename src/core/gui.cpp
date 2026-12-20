#include "pocketos/internal.h"

#if defined(POCKET_OS_FREESTANDING)
#include "pocketos/freestanding_runtime.h"
#else
#include <stdio.h>
#include <string.h>
#endif

namespace pocketos {
namespace {

constexpr int PAGE_MARGIN = 18;
constexpr int PAGE_HEADER_Y = 14;
constexpr int PAGE_SEPARATOR_Y = 61;
constexpr int LIST_TOP = 78;
constexpr int LIST_FOOTER_HEIGHT = 45;
constexpr PocketOSTextSize TEXT_SMALL = PocketOSTextSize::Small;
constexpr PocketOSTextSize TEXT_NORMAL = PocketOSTextSize::Normal;

Graphics& graphics(PocketOS& os) {
    return os.state_->graphics;
}

uint16_t color(PocketOS& os, int slot) {
    return os.theme_color(slot);
}

void fit_text(Graphics& target, const char* value, PocketOSTextSize size,
              int max_width,
              char* output, size_t output_size) {
    str_copy(output, output_size, value);
    if (!output[0]) {
        return;
    }
    if (max_width <= 0) {
        output[0] = 0;
        return;
    }
    if (target.text_width(output, size) <= max_width) return;

    constexpr const char* ELLIPSIS = "...";
    const int ellipsis_width = target.text_width(ELLIPSIS, size);
    if (ellipsis_width > max_width) {
        output[0] = 0;
        return;
    }

    size_t length = strlen(output);
    while (length > 0) {
        output[--length] = 0;
        if (target.text_width(output, size) + ellipsis_width <= max_width) {
            strncat(output, ELLIPSIS, output_size - strlen(output) - 1);
            return;
        }
    }
    str_copy(output, output_size, ELLIPSIS);
}

void draw_fitted(Graphics& target, int x, int y, int max_width,
                 uint16_t text_color, const char* value,
                 PocketOSTextSize size = TEXT_NORMAL) {
    char fitted[64];
    fit_text(target, value, size, max_width, fitted, sizeof(fitted));
    target.text(x, y, size, text_color, fitted);
}

} // namespace

void gui_page(PocketOS& os, const char* title, const char* subtitle) {
    Graphics& target = graphics(os);
    target.clear(color(os, ThemeBackgroundLow));

    int title_max_width = target.width() - PAGE_MARGIN * 2;
    if (subtitle && subtitle[0]) {
        char fitted_subtitle[32];
        fit_text(target, subtitle, TEXT_SMALL, target.width() / 2,
                 fitted_subtitle, sizeof(fitted_subtitle));
        const int subtitle_width = target.text_width(fitted_subtitle,
                                                     TEXT_SMALL);
        const int subtitle_x = target.width() - PAGE_MARGIN - subtitle_width;
        const int subtitle_y = PAGE_HEADER_Y +
            (target.text_height(TEXT_NORMAL) - target.text_height(TEXT_SMALL)) / 2;
        target.text(subtitle_x, subtitle_y, TEXT_SMALL,
                    color(os, ThemeStandardLow), fitted_subtitle);
        title_max_width = subtitle_x - PAGE_MARGIN - 10;
    }
    draw_fitted(target, PAGE_MARGIN, PAGE_HEADER_Y, title_max_width,
                color(os, ThemeStandardHigh), title);

    target.fill_rect(PAGE_MARGIN, PAGE_SEPARATOR_Y,
                     target.width() - PAGE_MARGIN * 2, 1,
                     color(os, ThemeStandardLow));
}

void gui_panel(PocketOS& os, int x, int y, int w, int h, int radius,
               bool elevated) {
    Graphics& target = graphics(os);
    const uint16_t base = elevated
        ? color(os, ThemeBackgroundHigh)
        : mix565(color(os, ThemeBackgroundLow),
                 color(os, ThemeBackgroundHigh), 200);
    target.round_rect(x, y, w, h, radius, base, true);
}

void gui_button(PocketOS& os, int x, int y, int w, int h, const char* label,
                bool pressed, bool selected) {
    Graphics& target = graphics(os);
    const uint16_t fill = selected
        ? color(os, ThemeAccentLow)
        : (pressed ? color(os, ThemeAccentHigh)
                   : color(os, ThemeBackgroundHigh));
    target.round_rect(x, y, w, h, 12, fill, true);

    char fitted[40];
    fit_text(target, label, TEXT_NORMAL, w - 20, fitted,
             sizeof(fitted));
    const uint16_t foreground = (pressed || selected)
        ? rgb565(255, 255, 255)
        : color(os, ThemeStandardHigh);
    target.text(x + (w - target.text_width(fitted, TEXT_NORMAL)) / 2,
                y + (h - target.text_height(TEXT_NORMAL)) / 2,
                TEXT_NORMAL, foreground, fitted);
}

void gui_toggle(PocketOS& os, int x, int y, int w, bool on) {
    Graphics& target = graphics(os);
    constexpr int height = 36;
    const int half = w / 2;
    const uint16_t base = mix565(color(os, ThemeBackgroundHigh),
                                 color(os, ThemeStandardLow), 70);
    const uint16_t selected = on ? color(os, ThemeAccentLow)
                                 : color(os, ThemeStandardLow);
    target.round_rect(x, y, w, height, 18, base, true);
    target.round_rect(on ? x + half - 2 : x, y, half + 2, height, 18,
                      selected, true);

    const uint16_t white = rgb565(255, 255, 255);
    char off[8];
    char enabled[8];
    fit_text(target, "OFF", TEXT_SMALL, half - 8, off, sizeof(off));
    fit_text(target, "ON", TEXT_SMALL, w - half - 8, enabled,
             sizeof(enabled));
    const int text_y = y + (height - target.text_height(TEXT_SMALL)) / 2;
    target.text(x + (half - target.text_width(off, TEXT_SMALL)) / 2,
                text_y, TEXT_SMALL,
                on ? color(os, ThemeStandardLow) : white, off);
    target.text(x + half +
                    (w - half - target.text_width(enabled, TEXT_SMALL)) / 2,
                text_y, TEXT_SMALL,
                on ? white : color(os, ThemeStandardLow), enabled);
}

void gui_progress(PocketOS& os, int x, int y, int w, float value,
                  uint16_t accent, bool knob) {
    Graphics& target = graphics(os);
    value = clamp_float(value, 0.0f, 1.0f);
    if (!accent) accent = color(os, ThemeAccentHigh);
    target.round_rect(x, y, w, 14, 7, color(os, ThemeBackgroundHigh), true);
    const int filled_width = static_cast<int>(w * value);
    if (filled_width > 0) {
        target.round_rect(x, y, filled_width, 14, 7, accent, true);
    }
    if (knob) {
        target.fill_circle(x + clamp_int(filled_width, 7, w - 7), y + 7,
                           12, accent);
    }
}

void gui_metric(PocketOS& os, int x, int y, int w, int h,
                const char* label, const char* value, int style) {
    Graphics& target = graphics(os);
    gui_panel(os, x, y, w, h, 22, true);

    uint16_t value_color = color(os, ThemeStandardHigh);
    if (style == 1) value_color = color(os, ThemeAccentHigh);
    else if (style == 2) value_color = rgb565(35, 190, 95);
    else if (style == 3) value_color = rgb565(235, 165, 40);

    draw_fitted(target, x + 14, y + 9, w - 28,
                color(os, ThemeStandardLow), label, TEXT_SMALL);
    char fitted[40];
    fit_text(target, value, TEXT_NORMAL, w - 28, fitted,
             sizeof(fitted));
    const int value_y = y + h - target.text_height(TEXT_NORMAL) - 10;
    target.text(x + (w - target.text_width(fitted, TEXT_NORMAL)) / 2,
                value_y, TEXT_NORMAL, value_color, fitted);
}

void gui_list_row(PocketOS& os, int x, int y, int w, const char* left,
                  const char* right, bool selected) {
    Graphics& target = graphics(os);
    constexpr int height = 58;
    const uint16_t background = selected
        ? mix565(color(os, ThemeBackgroundHigh), color(os, ThemeAccentLow), 120)
        : color(os, ThemeBackgroundHigh);
    const uint16_t foreground = selected
        ? rgb565(255, 255, 255)
        : color(os, ThemeStandardHigh);
    const uint16_t secondary = selected
        ? rgb565(255, 255, 255)
        : color(os, ThemeStandardLow);
    target.round_rect(x, y, w, height, 16, background, true);

    const int text_y = y + (height - target.text_height(TEXT_NORMAL)) / 2;
    int left_width = w - 28;
    if (right && right[0]) {
        char fitted_right[24];
        fit_text(target, right, TEXT_SMALL, w / 2, fitted_right,
                 sizeof(fitted_right));
        const int right_width = target.text_width(fitted_right, TEXT_SMALL);
        target.text(x + w - 14 - right_width,
                    y + (height - target.text_height(TEXT_SMALL)) / 2,
                    TEXT_SMALL,
                    secondary, fitted_right);
        left_width -= right_width + 12;
    }
    draw_fitted(target, x + 14, text_y, left_width, foreground, left);
}

void gui_status_chip(PocketOS& os, int x, int y, const char* text,
                     bool good) {
    Graphics& target = graphics(os);
    constexpr int horizontal_padding = 11;
    constexpr int height = 39;
    const int width = target.text_width(text, TEXT_SMALL) +
                      horizontal_padding * 2;
    const uint16_t accent = good ? rgb565(35, 180, 100)
                                 : rgb565(220, 70, 70);
    target.round_rect(x, y, width, height, height / 2,
                      mix565(color(os, ThemeBackgroundHigh), accent, 90), true);
    target.text(x + horizontal_padding,
                y + (height - target.text_height(TEXT_SMALL)) / 2,
                TEXT_SMALL, accent, text);
}

void gui_sparkline(PocketOS& os, int x, int y, int w, int h,
                   const float* values, int count, uint16_t accent) {
    gui_line_graph(os, x, y, w, h, values, count, accent);
}

void gui_line_graph(PocketOS& os, int x, int y, int w, int h,
                    const float* values, int count, uint16_t accent) {
    if (!values || count < 2) return;
    Graphics& target = graphics(os);
    if (!accent) accent = color(os, ThemeAccentHigh);
    gui_panel(os, x, y, w, h, 18, false);
    // A compact vertical gradient under every segment. Drawing vertical lines
    // avoids heap-backed paths and keeps the result deterministic on MCUs.
    for (int i = 1; i < count; ++i) {
        const int x0 = x + 10 + (i - 1) * (w - 20) / (count - 1);
        const int x1 = x + 10 + i * (w - 20) / (count - 1);
        const int y0 = y + h - 10 - static_cast<int>(
            clamp_float(values[i - 1], 0.0f, 1.0f) * (h - 20));
        const int y1 = y + h - 10 - static_cast<int>(
            clamp_float(values[i], 0.0f, 1.0f) * (h - 20));
        const int left = x0 < x1 ? x0 : x1;
        const int right = x0 < x1 ? x1 : x0;
        for (int px = left; px <= right; ++px) {
            const float t = right == left ? 0.0f
                : (px - left) / static_cast<float>(right - left);
            const int curve_y = static_cast<int>(y0 + (y1 - y0) * t);
            const int floor = y + h - 9;
            for (int py = curve_y + 1; py < floor; py += 2) {
                const uint8_t amount = static_cast<uint8_t>(
                    70.0f * (floor - py) / (floor - curve_y + 1));
                target.pixel(px, py, mix565(color(os, ThemeBackgroundHigh),
                                             accent, amount));
            }
        }
        target.line(x0, y0, x1, y1, accent);
    }
}

void gui_gauge(PocketOS& os, int cx, int cy, int radius, float value,
               uint16_t accent) {
    Graphics& target = graphics(os);
    value = clamp_float(value, 0.0f, 1.0f);
    if (!accent) accent = color(os, ThemeAccentHigh);
    for (int degrees = -140; degrees <= 140; degrees += 8) {
        const float angle = degrees * 0.0174532925f;
        const int x1 = cx + static_cast<int>(cosf(angle) * (radius - 7));
        const int y1 = cy + static_cast<int>(sinf(angle) * (radius - 7));
        const int x2 = cx + static_cast<int>(cosf(angle) * radius);
        const int y2 = cy + static_cast<int>(sinf(angle) * radius);
        const float fraction = (degrees + 140) / 280.0f;
        target.line(x1, y1, x2, y2,
                    fraction <= value ? accent
                                      : color(os, ThemeBackgroundHigh));
    }
}

PocketOSListViewLayout gui_list_begin(PocketOS& os,
                                      PocketOSListViewState& state,
                                      const char* title,
                                      const char* subtitle, int count,
                                      int row_height) {
    Graphics& target = graphics(os);
    gui_page(os, title, subtitle);

    PocketOSListViewLayout layout;
    layout.top = LIST_TOP;
    layout.bottom = target.height() - LIST_FOOTER_HEIGHT;
    layout.row_height = row_height < 74 ? 74 : row_height;
    layout.item_count = count < 0 ? 0 : count;
    state.row_height = layout.row_height;
    if (layout.item_count <= 0) {
        state.selected = 0;
        state.scroll = 0.0f;
        state.target_scroll = 0.0f;
        const char* empty = "EMPTY";
        target.text((target.width() - target.text_width(empty, TEXT_NORMAL)) / 2,
                    (layout.top + layout.bottom -
                     target.text_height(TEXT_NORMAL)) / 2,
                    TEXT_NORMAL, color(os, ThemeStandardLow), empty);
        return layout;
    }

    state.selected = clamp_int(state.selected, 0, layout.item_count - 1);
    const int viewport = layout.bottom - layout.top;
    const int selected_top = state.selected * layout.row_height;
    const int selected_bottom = selected_top + layout.row_height;
    float target_scroll = state.target_scroll;
    if (!state.dragging && fabsf(state.velocity) < 0.15f) {
        if (selected_top < target_scroll) {
            target_scroll = static_cast<float>(selected_top);
        }
        if (selected_bottom > target_scroll + viewport) {
            target_scroll = static_cast<float>(selected_bottom - viewport);
        }
    }
    const int content = layout.item_count * layout.row_height;
    const int max_scroll = content > viewport ? content - viewport : 0;
    if (!state.dragging && fabsf(state.velocity) > 0.15f) {
        target_scroll += state.velocity;
        state.velocity *= POCKETOS_SILK_SCROLL_FRICTION / 100.0f;
        os.invalidate();
    }
#if POCKETOS_SILK_RUBBER_BAND
    if (state.dragging) {
        target_scroll = clamp_float(target_scroll, -viewport * 0.12f,
                                    max_scroll + viewport * 0.12f);
    } else
#endif
    {
        target_scroll = clamp_float(target_scroll, 0.0f,
                                    static_cast<float>(max_scroll));
    }
    state.target_scroll = target_scroll;
    const float delta = state.target_scroll - state.scroll;
    if (fabsf(delta) > 0.35f) {
        state.scroll += delta * 0.34f;
        os.invalidate();
    } else {
        state.scroll = state.target_scroll;
    }

    layout.scroll = state.scroll;
    layout.first = clamp_int(static_cast<int>(state.scroll /
                                              layout.row_height) - 1,
                             0, layout.item_count - 1);
    layout.last = clamp_int(
        static_cast<int>((state.scroll + viewport) / layout.row_height) + 1,
        0, layout.item_count - 1);
    return layout;
}

void gui_list_item(PocketOS& os, const PocketOSListViewLayout& layout,
                   int index, const char* primary, const char* secondary,
                   const char* badge, bool warning,
                   const PocketOSListViewState*) {
    if (index < layout.first || index > layout.last) return;
    Graphics& target = graphics(os);
    const int y = layout.top + index * layout.row_height -
                  static_cast<int>(layout.scroll);
    const int height = layout.row_height - 8;
    if (y < layout.top || y + height > layout.bottom) return;

    const uint16_t background = color(os, ThemeBackgroundHigh);
    const uint16_t foreground = color(os, ThemeStandardHigh);
    const uint16_t dim = color(os, ThemeStandardLow);
    const uint16_t accent = warning ? rgb565(220, 75, 65)
                                    : color(os, ThemeAccentHigh);
    target.round_rect(15, y + 3, target.width() - 34, height, 16,
                      mix565(color(os, ThemeBackgroundLow), dim, 18), true);
    target.round_rect(12, y, target.width() - 34, height, 16, background,
                      true);
    target.fill_rect(12, y, 4, height, accent);

    int badge_width = 0;
    char fitted_badge[24] = {};
    if (badge && badge[0]) {
        fit_text(target, badge, TEXT_SMALL, 116, fitted_badge,
                 sizeof(fitted_badge));
        badge_width = target.text_width(fitted_badge, TEXT_SMALL) + 16;
        const int badge_height = 27;
        const int badge_x = target.width() - 24 - badge_width;
        const int badge_y = y + (height - badge_height) / 2;
        target.round_rect(badge_x, badge_y, badge_width, badge_height,
                          badge_height / 2,
                          mix565(background, accent, 72), true);
        target.text(badge_x + 8,
                    badge_y + (badge_height - target.text_height(TEXT_SMALL)) / 2,
                    TEXT_SMALL, accent, fitted_badge);
    }

    const int text_right = target.width() - 24 -
                           (badge_width ? badge_width + 10 : 0);
    const int text_width = text_right - 28;
    if (secondary && secondary[0]) {
        draw_fitted(target, 28, y + 4, text_width, foreground, primary,
                    TEXT_NORMAL);
        draw_fitted(target, 28,
                    y + height - target.text_height(TEXT_SMALL) - 5,
                    text_width, dim, secondary, TEXT_SMALL);
    } else {
        draw_fitted(target, 28,
                    y + (height - target.text_height(TEXT_NORMAL)) / 2,
                    text_width, foreground, primary, TEXT_NORMAL);
    }
}

void gui_list_end(PocketOS& os, const PocketOSListViewLayout& layout,
                  const PocketOSListViewState& state) {
    if (layout.item_count <= 0) return;
    Graphics& target = graphics(os);
    const int selected_y = layout.top + state.selected * layout.row_height -
                           static_cast<int>(layout.scroll);
    const int selected_height = layout.row_height - 8;
    if (selected_y >= layout.top &&
        selected_y + selected_height <= layout.bottom) {
        target.round_rect(10, selected_y - 2, target.width() - 30,
                          selected_height + 4, 18,
                          color(os, ThemeAccentHigh), false);
    }

    const int viewport = layout.bottom - layout.top;
    const int content = layout.item_count * layout.row_height;
    if (content > viewport) {
        const int x = target.width() - 7;
        target.fill_rect(x, layout.top, 3, viewport,
                         mix565(color(os, ThemeBackgroundHigh),
                                color(os, ThemeStandardLow), 45));
        int thumb_height = (viewport * viewport) / content;
        thumb_height = clamp_int(thumb_height, 28, viewport);
        const int max_scroll = content - viewport;
        const int travel = viewport - thumb_height;
        const int thumb_y = layout.top + (max_scroll > 0
            ? static_cast<int>(travel * (state.scroll / max_scroll))
            : 0);
        target.round_rect(x - 1, thumb_y, 5, thumb_height, 3,
                          color(os, ThemeAccentHigh), true);
    }

    char position[24];
    snprintf(position, sizeof(position), "%d / %d", state.selected + 1,
             layout.item_count);
    target.text(PAGE_MARGIN,
                target.height() - target.text_height(TEXT_SMALL) - 8,
                TEXT_SMALL, color(os, ThemeStandardLow), position);
}

bool gui_list_event(PocketOS& os, PocketOSListViewState& state,
                    const PocketOSEvent& event, int count) {
    if (count <= 0) return false;
    state.selected = clamp_int(state.selected, 0, count - 1);
    if (event.type == PocketOSEventType::DragStart) {
        state.dragging = true;
        state.last_drag_y = event.y;
        state.velocity = 0.0f;
        return true;
    }
    if (event.type == PocketOSEventType::Drag && state.dragging) {
        const int delta = event.y - state.last_drag_y;
        state.last_drag_y = event.y;
        state.target_scroll -= delta;
        state.velocity = -delta * 1.35f;
        os.invalidate();
        return true;
    }
    if (event.type == PocketOSEventType::DragEnd && state.dragging) {
        state.dragging = false;
        state.velocity = -event.dy * 0.12f;
        os.invalidate();
        return true;
    }
    if (event.type == PocketOSEventType::SwipeUp) {
        if (event.dy >= -1) {
            state.selected = clamp_int(state.selected + 1, 0, count - 1);
            state.target_scroll = static_cast<float>(
                state.selected * state.row_height);
            os.invalidate();
            return true;
        }
        const float travel = event.dy < -1 ? -event.dy * 1.8f
                                           : state.row_height * 1.5f;
        state.target_scroll += travel;
        state.velocity = travel * 0.22f;
        state.selected = clamp_int(static_cast<int>(
            (state.target_scroll + state.row_height * 0.5f) /
            state.row_height), 0, count - 1);
        os.invalidate();
        return true;
    }
    if (event.type == PocketOSEventType::SwipeDown) {
        if (event.dy <= 1) {
            state.selected = clamp_int(state.selected - 1, 0, count - 1);
            state.target_scroll = static_cast<float>(
                state.selected * state.row_height);
            os.invalidate();
            return true;
        }
        const float travel = event.dy > 1 ? event.dy * 1.8f
                                          : state.row_height * 1.5f;
        state.target_scroll -= travel;
        state.velocity = -travel * 0.22f;
        state.selected = clamp_int(static_cast<int>(
            (state.target_scroll + state.row_height * 0.5f) /
            state.row_height), 0, count - 1);
        os.invalidate();
        return true;
    }
    if (event.type == PocketOSEventType::Tap && event.y >= LIST_TOP) {
        const int row = clamp_int(static_cast<int>(
            (event.y - LIST_TOP + state.scroll) / state.row_height),
            0, count - 1);
        if (row != state.selected) {
            state.selected = row;
            os.invalidate();
            return true;
        }
        return false;
    }
    return false;
}

} // namespace pocketos
