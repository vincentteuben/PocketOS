#include "pocketos/internal.h"
#include "pocketos/gui.h"
#include "pocketos/game.h"

#if defined(POCKET_OS_FREESTANDING)
#include "pocketos/freestanding_runtime.h"
#else
#include <stdio.h>
#include <stdlib.h>
#endif

namespace pocketos {
namespace {

constexpr int MAX_VISIBLE_QUICK_ACTIONS = 4;
constexpr int QUICK_COLUMNS = 2;
constexpr PocketOSTextSize SHELL_TEXT = PocketOSTextSize::Small;

void fit_shell_text(Graphics& graphics, const char* value, int max_width,
                    char* output, size_t output_size) {
    str_copy(output, output_size, value);
    if (graphics.text_width(output, SHELL_TEXT) <= max_width) return;
    constexpr const char* ELLIPSIS = "...";
    const int ellipsis_width = graphics.text_width(ELLIPSIS, SHELL_TEXT);
    size_t length = strlen(output);
    while (length > 0) {
        output[--length] = 0;
        if (graphics.text_width(output, SHELL_TEXT) + ellipsis_width <= max_width) {
            strncat(output, ELLIPSIS, output_size - strlen(output) - 1);
            return;
        }
    }
    output[0] = 0;
}

float quick_action_value(PocketOSAppContext& context,
                         PocketOSQuickAction& action) {
    return action.value ? action.value(context) : action.minimum;
}

void global_home(PocketOSAppContext& context) {
    context.launch_app("LAUNCHER");
}

void global_restart(PocketOSAppContext& context) {
    context.restart();
}

PocketOSQuickAction GLOBAL_HOME = {
    "HOME", "Launcher", {}, global_home
};
PocketOSQuickAction GLOBAL_RESTART = {
    "RESTART", "Restart PocketOS", {}, global_restart
};

class QuickActionIcon final : public PocketGUIObject {
public:
    void configure(PocketGUIRect bounds, PocketOSQuickAction* action,
                   int screen_width, float* feedback,
                   int* feedback_x, int* feedback_y) {
        set_bounds(bounds);
        action_ = action;
        screen_width_ = screen_width;
        feedback_ = feedback;
        feedback_x_ = feedback_x;
        feedback_y_ = feedback_y;
    }

    void render(PocketOSAppContext& context) override {
        if (!visible_ || !action_) return;
        const float value = quick_action_value(context, *action_);
        const bool active = action_->kind == PocketOSQuickActionKind::Toggle &&
                            value >= 0.5f;
        game::Transform polish;
        polish.x = static_cast<float>(bounds_.x + bounds_.w / 2);
        polish.y = static_cast<float>(bounds_.y + 36);
        if (feedback_ && feedback_x_ && feedback_y_ &&
            bounds_.contains(*feedback_x_,*feedback_y_) && *feedback_ < 1.0f) {
            const float pressed=POCKETOS_SILK_PRESS_SCALE_PERCENT/100.0f;
            polish.scale=pressed+(1.0f-pressed)*(*feedback_);
        }
        const int center_x = static_cast<int>(polish.x);
        const int center_y = static_cast<int>(polish.y);
        const int shell_radius = static_cast<int>(36.0f*polish.scale);
        const uint16_t base = active ? context.theme_color(PocketOSThemeColor::Accent)
                                     : context.theme_color(PocketOSThemeColor::Surface);
        const uint16_t accent = context.theme_color(PocketOSThemeColor::AccentBright);
        context.fill_circle(center_x + 2, center_y + 3, shell_radius+2,
                            context.theme_color(PocketOSThemeColor::Surface));
        context.fill_circle(center_x, center_y, shell_radius, base);
        context.circle(center_x, center_y, shell_radius, accent);

        if (action_->kind == PocketOSQuickActionKind::Toggle) {
            const char* state = active ? "ON" : "OFF";
            context.text(center_x - context.text_width(state, SHELL_TEXT) / 2,
                         center_y - context.text_height(SHELL_TEXT) / 2,
                         SHELL_TEXT,
                         active ? context.rgb565(255, 255, 255)
                                : context.theme_color(PocketOSThemeColor::Text), state);
        } else if (action_->kind == PocketOSQuickActionKind::Slider) {
            char number[12];
            snprintf(number, sizeof(number), "%.0f%%", value);
            context.text(center_x - context.text_width(number, SHELL_TEXT) / 2,
                         center_y - context.text_height(SHELL_TEXT) / 2,
                         SHELL_TEXT,
                         context.theme_color(PocketOSThemeColor::Text), number);
        } else if (action_->icon.surface) {
            context.draw_icon_chip(action_->icon, center_x, center_y, 28,
                                   base, context.theme_color(PocketOSThemeColor::Background), 28);
            context.circle(center_x, center_y, shell_radius, accent);
        } else {
            const char symbol[2] = {action_->id[0], 0};
            context.text(center_x - context.text_width(symbol, SHELL_TEXT) / 2,
                         center_y - context.text_height(SHELL_TEXT) / 2,
                         SHELL_TEXT,
                         context.theme_color(PocketOSThemeColor::Text), symbol);
        }

        char label[16];
        snprintf(label, sizeof(label), "%s", action_->id);
        context.text(center_x - context.text_width(label, SHELL_TEXT) / 2,
                     bounds_.y + 76, SHELL_TEXT,
                     context.theme_color(PocketOSThemeColor::Text), label);

        if (action_->kind == PocketOSQuickActionKind::Slider) {
            PocketGUISlider slider(slider_bounds(), value,
                                   action_->minimum, action_->maximum,
                                   action_->step, set_value, action_);
            slider.render(context);
        }
    }

    bool event(PocketOSAppContext& context,
               const PocketOSEvent& event) override {
        if (!visible_ || !action_) return false;
        if (action_->kind == PocketOSQuickActionKind::Slider) {
            PocketGUISlider slider(slider_bounds(),
                                   quick_action_value(context, *action_),
                                   action_->minimum, action_->maximum,
                                   action_->step, set_value, action_);
            if (slider.event(context, event)) {
                start_feedback(context, event.x, event.y);
                return true;
            }
        }
        if (event.type != PocketOSEventType::Tap ||
            !bounds_.contains(event.x, event.y)) return false;
        if (action_->kind == PocketOSQuickActionKind::Toggle) {
            if (action_->set_value) {
                const bool enabled = quick_action_value(context, *action_) >= 0.5f;
                action_->set_value(context, enabled ? 0.0f : 1.0f);
            }
        } else if (action_->kind == PocketOSQuickActionKind::Button &&
                   action_->invoke) {
            action_->invoke(context);
        }
        start_feedback(context, event.x, event.y);
        context.beep(820, 18);
        context.invalidate();
        return true;
    }

private:
    static void set_value(PocketOSAppContext& context, float value, void* user) {
        auto* action = static_cast<PocketOSQuickAction*>(user);
        if (action && action->set_value) action->set_value(context, value);
        context.beep(820, 18);
        context.invalidate();
    }

    PocketGUIRect slider_bounds() const {
        return {18, 326, screen_width_ - 36, 54};
    }

    void start_feedback(PocketOSAppContext& context, int x, int y) {
        if (!feedback_ || !feedback_x_ || !feedback_y_) return;
        *feedback_x_ = x;
        *feedback_y_ = y;
        *feedback_ = 0.0f;
        context.animate(*feedback_, 1.0f, 220);
    }

    PocketOSQuickAction* action_ = nullptr;
    int screen_width_ = 0;
    float* feedback_ = nullptr;
    int* feedback_x_ = nullptr;
    int* feedback_y_ = nullptr;
};

int build_quick_action_list(PocketOS& os, PocketOSQuickAction** actions) {
    auto* state = S(&os);
    int count = 0;
    bool has_launcher = false;
    for (size_t i = 0; i < state->app_count; ++i) {
        if (str_eq(state->apps[i].id, "LAUNCHER")) has_launcher = true;
    }
    if (has_launcher && count < MAX_VISIBLE_QUICK_ACTIONS) {
        GLOBAL_HOME.icon = pocket_os_icon(PocketOSIcon::Launcher);
        actions[count++] = &GLOBAL_HOME;
    }
    GLOBAL_RESTART.icon = pocket_os_icon(PocketOSIcon::Restart);
    actions[count++] = &GLOBAL_RESTART;

    PocketOSApp& app = state->apps[state->current_app];
    for (int i = 0; i < app.quick_action_count &&
                    count < MAX_VISIBLE_QUICK_ACTIONS; ++i) {
        actions[count++] = &app.quick_actions[i];
    }
    return count;
}

void build_quick_action_view(PocketOSAppContext& context,
                             PocketOSQuickAction** actions, int count,
                             PocketGUIContainer& root,
                             QuickActionIcon* icons,
                             PocketOS::State& state) {
    const int cell_width = (context.width() - 52) / QUICK_COLUMNS;
    for (int i = 0; i < count; ++i) {
        const int column = i % QUICK_COLUMNS;
        const int row = i / QUICK_COLUMNS;
        const int x = 18 + column * (cell_width + 16);
        const int y = 72 + row * 122;
        icons[i].configure({0, 0, cell_width, 108},
                           actions[i], context.width(),
                           &state.control_feedback,
                           &state.feedback_x, &state.feedback_y);
        root.add_child(icons[i], x, y, PocketGUIAlign::NorthWest);
    }
}

void set_quick_actions_open(PocketOS& os, bool open) {
    auto* state = S(&os);
    if (state->quick_actions_open == open) return;
    state->quick_actions_open = open;
    animate(os, &state->quick_actions_progress, open ? 1.0f : 0.0f, 190);
    os.invalidate();
    os.app_beep(open ? 900 : 680, 18);
}

void switch_app(PocketOS& os, int next) {
    auto* state = S(&os);
    if (!state->app_count) return;
    if (next < 0) next = static_cast<int>(state->app_count) - 1;
    if (next >= static_cast<int>(state->app_count)) next = 0;
    if (next == state->current_app) return;
    PocketOSAppContext old_context(&os, state->apps[state->current_app].id);
    if (state->apps[state->current_app].exit) {
        state->apps[state->current_app].exit(old_context);
    }
    if ((state->apps[state->current_app].permissions & PocketOSPermissionPeripherals) && state->peripherals.release)
        state->peripherals.release(state->peripherals.user);
    os.app_service_set("INPUT", "text_focus", PocketOSValue::boolean(false));
    state->quick_actions_open = false;
    state->quick_actions_progress = 0.0f;
    state->current_app = next;
    PocketOSAppContext new_context(&os, state->apps[next].id);
    if (state->apps[next].init) state->apps[next].init(new_context);
    state->app_transition = 0.0f;
    animate(os, &state->app_transition, 1.0f, 220);
    os.invalidate();
    os.app_beep(820, 16);
}

void shell_button(PocketOS& os, bool right) {
    auto* state = S(&os);
    if (state->quick_actions_open) {
        set_quick_actions_open(os, false);
        return;
    }
    switch_app(os, state->current_app + (right ? 1 : -1));
}

void render_quick_actions(PocketOS& os) {
    auto* state = S(&os);
    PocketOSApp& app = state->apps[state->current_app];
    PocketOSAppContext context(&os, app.id);
    context.gui_page("CONTROLS", app.id);
    PocketOSQuickAction* actions[MAX_VISIBLE_QUICK_ACTIONS] = {};
    const int count = build_quick_action_list(os, actions);
    PocketGUIContainer root({0, 0, context.width(), context.height()});
    QuickActionIcon icons[MAX_VISIBLE_QUICK_ACTIONS];
    build_quick_action_view(context, actions, count, root, icons, *state);
    root.render(context);
}

bool dispatch_quick_action_event(PocketOS& os, const PocketOSEvent& event) {
    auto* state = S(&os);
    PocketOSApp& app = state->apps[state->current_app];
    PocketOSAppContext context(&os, app.id);
    PocketOSQuickAction* actions[MAX_VISIBLE_QUICK_ACTIONS] = {};
    const int count = build_quick_action_list(os, actions);
    PocketGUIContainer root({0, 0, context.width(), context.height()});
    QuickActionIcon icons[MAX_VISIBLE_QUICK_ACTIONS];
    build_quick_action_view(context, actions, count, root, icons, *state);
    return root.event(context, event);
}

void render_notification(PocketOS& os, bool below_actions) {
    auto* state = S(&os);
    if (!state->alert_active) return;
    const uint32_t age = os.clock_millis() - state->alert_start;
    if (age >= state->alert_duration) {
        state->alert_active = false;
        return;
    }

    const uint32_t fade_length = state->alert_duration < 1000
        ? state->alert_duration : 1000;
    const uint32_t fade_start = state->alert_duration - fade_length;
    float opacity = 1.0f;
    if (age > fade_start && fade_length) {
        opacity = 1.0f - (age - fade_start) / static_cast<float>(fade_length);
    }
    Graphics& graphics = state->graphics;
    const int height = 58;
    const int y = below_actions ? graphics.height() - height - 8
                                : (graphics.height() - height) / 2;
    const uint16_t base = os.theme_color(ThemeBackgroundHigh);
    const uint16_t accent = state->alert_accent
        ? state->alert_accent : os.theme_color(ThemeAccentHigh);
    const uint8_t strength = static_cast<uint8_t>(
        clamp_float(opacity, 0.0f, 1.0f) * 150.0f);
    graphics.round_rect(18, y, graphics.width() - 36, height, height / 2,
                        mix565(base, accent, strength), true);
    char message[64];
    fit_shell_text(graphics, state->alert_message, graphics.width() - 76,
                   message, sizeof(message));
    const uint16_t text_color = mix565(base,
        os.theme_color(ThemeStandardHigh),
        static_cast<uint8_t>(opacity * 255.0f));
    graphics.text((graphics.width() - graphics.text_width(
                      message, PocketOSTextSize::Normal)) / 2,
                  y + (height - graphics.text_height(
                      PocketOSTextSize::Normal)) / 2,
                  PocketOSTextSize::Normal,
                  text_color, message);
    os.invalidate();
}

void render_title_bar(PocketOS& os) {
    auto* state = S(&os);
    if (!state->service_registry.get_bool("/SILK/titlebar",
                                          state->title_bar_on) ||
        !state->app_count ||
        state->apps[state->current_app].fullscreen) return;
    Graphics& graphics = state->graphics;
    const int width = graphics.width();
    const int bar_height = 52;
    const uint16_t background = os.theme_color(ThemeBackgroundLow);
    const uint16_t foreground = os.theme_color(ThemeStandardHigh);
    const uint16_t dim = os.theme_color(ThemeStandardLow);
    graphics.fill_rect(0, 0, width, bar_height, background);

    const char* hhmm = state->service_registry.get_string(
        "/DATETIME/hhmm", "--:--");
    graphics.text(7, 17, PocketOSTextSize::Small, foreground, hhmm);

    PocketOSApp& app = state->apps[state->current_app];
    const bool home = str_eq(app.id, "LAUNCHER");
    const char* name = home
        ? state->core_registry.get_string("/root/os_name", "PocketOS")
        : (app.manifest.display_name ? app.manifest.display_name : app.id);
    const PocketOSImage& logo = home ? pocket_os_crown_image() : app.icon;
    const int logo_size = 32;
    const int name_width = graphics.text_width(name, PocketOSTextSize::Small);
    const int group_width = logo_size + 5 + name_width;
    const int group_x = (width - group_width) / 2;
    graphics.image_scaled(logo, group_x, 10, logo_size, logo_size, foreground);
    graphics.text(group_x + logo_size + 5, 17, PocketOSTextSize::Small,
                  foreground, name);

    const bool wifi = state->service_registry.get_int("/NETWORK/count", 0) > 0;
    const bool usb = state->service_registry.get_bool("/POWER/usb", false);
    const bool muted = state->service_registry.get_bool("/AUDIO/muted", false);
    const PocketOSImage icons[] = {
        pocket_os_icon(PocketOSIcon::DateTime),
        pocket_os_icon(PocketOSIcon::Network),
        pocket_os_icon(PocketOSIcon::Power)
    };
    for (int index = 0; index < 3; ++index) {
        const int x = width - 65 + index * 21;
        graphics.image_scaled(icons[index], x, 16, 18, 18,
            (index == 0 && muted) || (index == 1 && !wifi) ? dim : foreground);
        if ((index == 0 && muted) || (index == 1 && !wifi)) {
            graphics.line(x, 34, x + 18, 16, os.theme_color(ThemeAccentHigh));
        }
    }
    if (usb) {
        const int x = width - 22;
        graphics.line(x + 5, 12, x + 5, 20, foreground);
        graphics.line(x + 11, 12, x + 11, 20, foreground);
    }
}

} // namespace

bool shell_launch_app(PocketOS& os, const char* app_id) {
    auto* state = S(&os);
    for (size_t i = 0; i < state->app_count; ++i) {
        if (str_eq(state->apps[i].id, app_id)) {
            switch_app(os, static_cast<int>(i));
            return true;
        }
    }
    return false;
}

void dispatch_shell_event(PocketOS& os, const PocketOSEvent& event) {
    auto* state = S(&os);
    if (!state->app_count || state->boot_active) return;
    if (state->quick_actions_open) {
        if (event.type == PocketOSEventType::SwipeUp) {
            set_quick_actions_open(os, false);
        } else {
            dispatch_quick_action_event(os, event);
        }
        return;
    }
    const int gesture_start_y = event.y - event.dy;
    if (event.type == PocketOSEventType::SwipeUp &&
        gesture_start_y >= state->graphics.height() - 64) {
        shell_launch_app(os, "LAUNCHER");
        return;
    }
    if (event.type == PocketOSEventType::SwipeDown && gesture_start_y <= 56) {
        set_quick_actions_open(os, true);
        return;
    }
    if (event.type == PocketOSEventType::SwipeLeft) {
        shell_button(os, true);
        return;
    }
    if (event.type == PocketOSEventType::SwipeRight) {
        shell_button(os, false);
        return;
    }

    PocketOSApp& app = state->apps[state->current_app];
    PocketOSAppContext context(&os, app.id);
    if (app.event && app.event(context, event)) {
        os.invalidate();
        return;
    }
}

void update_shell(PocketOS& os) {
    auto* state = S(&os);
    const uint32_t now = os.clock_millis();
    const bool down = state->hw.touching;
    if (down) {
        state->last_x = state->hw.touch_x;
        state->last_y = state->hw.touch_y;
    }
    if (down && !state->previous_touch) {
        state->start_x = state->last_x;
        state->start_y = state->last_y;
        state->gesture_started_ms = now;
        state->drag_dispatch_x = state->last_x;
        state->drag_dispatch_y = state->last_y;
        PocketOSEvent drag;
        drag.type = PocketOSEventType::DragStart;
        drag.x = static_cast<int16_t>(state->last_x);
        drag.y = static_cast<int16_t>(state->last_y);
        dispatch_shell_event(os, drag);
    } else if (down && state->previous_touch &&
               (abs(state->last_x - state->drag_dispatch_x) >= 2 ||
                abs(state->last_y - state->drag_dispatch_y) >= 2)) {
        PocketOSEvent drag;
        drag.type = PocketOSEventType::Drag;
        drag.x = static_cast<int16_t>(state->last_x);
        drag.y = static_cast<int16_t>(state->last_y);
        drag.dx = static_cast<int16_t>(state->last_x - state->drag_dispatch_x);
        drag.dy = static_cast<int16_t>(state->last_y - state->drag_dispatch_y);
        state->drag_dispatch_x = state->last_x;
        state->drag_dispatch_y = state->last_y;
        dispatch_shell_event(os, drag);
    }
    if (!down && state->previous_touch && !state->boot_active) {
        const int dx = state->last_x - state->start_x;
        const int dy = state->last_y - state->start_y;
        PocketOSEvent event;
        event.x = static_cast<int16_t>(state->last_x);
        event.y = static_cast<int16_t>(state->last_y);
        event.dx = static_cast<int16_t>(dx);
        event.dy = static_cast<int16_t>(dy);
        event.duration_ms = now - state->gesture_started_ms;
        if (abs(dx) < 35 && abs(dy) < 35) {
            event.type = PocketOSEventType::Tap;
        } else if (abs(dx) > abs(dy)) {
            event.type = dx < 0 ? PocketOSEventType::SwipeLeft
                                : PocketOSEventType::SwipeRight;
        } else {
            event.type = dy < 0 ? PocketOSEventType::SwipeUp
                                : PocketOSEventType::SwipeDown;
        }
        dispatch_shell_event(os, event);
        PocketOSEvent drag_end = event;
        drag_end.type = PocketOSEventType::DragEnd;
        dispatch_shell_event(os, drag_end);
    }
    state->previous_touch = down;

    if (state->boot_active) {
        state->old_left_count = state->hw.button_left_count;
        state->old_right_count = state->hw.button_right_count;
        return;
    }
    if (state->hw.button_left_count != state->old_left_count) {
        state->old_left_count = state->hw.button_left_count;
        shell_button(os, false);
    }
    if (state->hw.button_right_count != state->old_right_count) {
        state->old_right_count = state->hw.button_right_count;
        shell_button(os, true);
    }
}

void render_shell_overlay(PocketOS& os) {
    auto* state = S(&os);
    render_title_bar(os);
    render_repl_overlay(os);
    const bool controls_visible = state->quick_actions_open ||
                                  state->quick_actions_progress > 0.01f;
    if (state->app_transition < 0.999f && !controls_visible) {
        state->graphics.fade_to(os.theme_color(ThemeBackgroundLow),
            static_cast<uint8_t>((1.0f - state->app_transition) * 255.0f));
    }
    if (controls_visible) {
        render_quick_actions(os);
        if (state->quick_actions_progress < 0.999f) {
            state->graphics.fade_to(os.theme_color(ThemeBackgroundLow),
                static_cast<uint8_t>((1.0f - state->quick_actions_progress) *
                                     255.0f));
        }
    }
    if (state->control_feedback < 0.999f) {
        const int radius = 10 + static_cast<int>(state->control_feedback * 28.0f);
        const uint16_t feedback = mix565(
            os.theme_color(ThemeAccentHigh),
            os.theme_color(ThemeBackgroundLow),
            static_cast<uint8_t>(state->control_feedback * 255.0f));
        state->graphics.circle(state->feedback_x, state->feedback_y,
                               radius, feedback);
    }
    render_notification(os, controls_visible);
}

void Silk::update(PocketOS& os) { update_shell(os); }
void Silk::dispatch(PocketOS& os, const PocketOSEvent& event) {
    dispatch_shell_event(os, event);
}
void Silk::render(PocketOS& os) { render_shell_overlay(os); }

} // namespace pocketos
