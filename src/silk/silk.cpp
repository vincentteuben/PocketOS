#include "pocketos/internal.h"
#include "pocketos/gui.h"
#include "pocketos/display_profile.h"
#include "pocketos/game.h"
#if !defined(POCKET_OS_FREESTANDING)
#include "resources/images/crown_vector.h"
#endif
#if !defined(POCKET_OS_FREESTANDING)
#include "apps/launcher/vector_icons.h"
#endif

#if defined(POCKET_OS_FREESTANDING)
#include "pocketos/freestanding_runtime.h"
#else
#include <stdio.h>
#include <stdlib.h>
#endif

namespace pocketos {
namespace {

constexpr int MAX_VISIBLE_QUICK_ACTIONS = 4;
constexpr int GLOBAL_QUICK_ACTION_SLOTS = 2;
constexpr int APP_QUICK_ACTIONS_PER_PAGE =
    MAX_VISIBLE_QUICK_ACTIONS - GLOBAL_QUICK_ACTION_SLOTS;
constexpr int QUICK_COLUMNS = 2;
constexpr PocketOSTextSize SHELL_TEXT = PocketOSTextSize::Small;

struct ShellQuickAction {
    PocketOSQuickAction* action = nullptr;
    const char* owner_id = nullptr;
};

void fit_shell_text(Graphics& graphics, const char* value, int max_width,
                    char* output, size_t output_size, PocketOSTextSize size=SHELL_TEXT, int text_height=0) {
    const auto measure = [&](const char* text) {
        return text_height > 0 ? graphics.text_width_at_height(text,size,text_height) : graphics.text_width(text,size);
    };
    str_copy(output, output_size, value);
    if (measure(output) <= max_width) return;
    constexpr const char* ELLIPSIS = "...";
    const int ellipsis_width = measure(ELLIPSIS);
    size_t length = strlen(output);
    while (length > 0) {
        output[--length] = 0;
        if (measure(output) + ellipsis_width <= max_width) {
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
    void configure(PocketGUIRect bounds, PocketOS& os,
                   const ShellQuickAction& entry,
                   int screen_width, int screen_height, float* feedback,
                   int* feedback_x, int* feedback_y) {
        set_bounds(bounds);
        os_ = &os;
        action_ = entry.action;
        owner_id_ = entry.owner_id;
        screen_width_ = screen_width;
        screen_height_ = screen_height;
        feedback_ = feedback;
        feedback_x_ = feedback_x;
        feedback_y_ = feedback_y;
    }

    void render(PocketOSAppContext& context) override {
        if (!visible_ || !action_) return;
        const float value = action_value(context);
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
                                   action_->step, set_value, this);
            slider.render(context);
        }
    }

    bool event(PocketOSAppContext& context,
               const PocketOSEvent& event) override {
        if (!visible_ || !action_) return false;
        if (action_->kind == PocketOSQuickActionKind::Slider) {
            PocketGUISlider slider(slider_bounds(),
                                   action_value(context),
                                   action_->minimum, action_->maximum,
                                   action_->step, set_value, this);
            if (slider.event(context, event)) {
                start_feedback(context, event.x, event.y);
                return true;
            }
        }
        if (event.type != PocketOSEventType::Tap ||
            !bounds_.contains(event.x, event.y)) return false;
        if (action_->kind == PocketOSQuickActionKind::Toggle) {
            if (action_->set_value) {
                const bool enabled = action_value(context) >= 0.5f;
                set_action_value(context, enabled ? 0.0f : 1.0f);
            }
        } else if (action_->kind == PocketOSQuickActionKind::Button &&
                   action_->invoke) {
            invoke(context);
        }
        start_feedback(context, event.x, event.y);
        context.beep(820, 18);
        context.invalidate();
        return true;
    }

private:
    static void set_value(PocketOSAppContext& context, float value, void* user) {
        auto* icon = static_cast<QuickActionIcon*>(user);
        if (icon) icon->set_action_value(context, value);
        context.beep(820, 18);
        context.invalidate();
    }

    float action_value(PocketOSAppContext& shell_context) const {
        if (!owner_id_ || !os_) {
            return quick_action_value(shell_context, *action_);
        }
        PocketOSAppContext owner_context(os_, owner_id_);
        return quick_action_value(owner_context, *action_);
    }

    void set_action_value(PocketOSAppContext& shell_context, float value) {
        if (!action_ || !action_->set_value) return;
        if (!owner_id_ || !os_) {
            action_->set_value(shell_context, value);
            return;
        }
        PocketOSAppContext owner_context(os_, owner_id_);
        action_->set_value(owner_context, value);
    }

    void invoke(PocketOSAppContext& shell_context) {
        if (!action_ || !action_->invoke) return;
        if (!owner_id_ || !os_) {
            action_->invoke(shell_context);
            return;
        }
        PocketOSAppContext owner_context(os_, owner_id_);
        action_->invoke(owner_context);
    }

    PocketGUIRect slider_bounds() const {
        constexpr int height = 54;
        int y = bounds_.y + bounds_.h + 16;
        if (y + height > screen_height_ - 10) y = screen_height_ - height - 10;
        if (y < 0) y = 0;
        return {18, y, screen_width_ - 36, height};
    }

    void start_feedback(PocketOSAppContext& context, int x, int y) {
        if (!feedback_ || !feedback_x_ || !feedback_y_) return;
        *feedback_x_ = x;
        *feedback_y_ = y;
        *feedback_ = 0.0f;
        context.animate(*feedback_, 1.0f, 220);
    }

    PocketOS* os_ = nullptr;
    PocketOSQuickAction* action_ = nullptr;
    const char* owner_id_ = nullptr;
    int screen_width_ = 0;
    int screen_height_ = 0;
    float* feedback_ = nullptr;
    int* feedback_x_ = nullptr;
    int* feedback_y_ = nullptr;
};

int append_global_quick_actions(PocketOS& os, ShellQuickAction* actions) {
    auto* state = S(&os);
    int count = 0;
    bool has_launcher = false;
    for (size_t i = 0; i < state->app_count; ++i) {
        if (str_eq(state->apps[i].id, "LAUNCHER")) has_launcher = true;
    }
    if (has_launcher && count < MAX_VISIBLE_QUICK_ACTIONS) {
        GLOBAL_HOME.icon = pocket_os_icon(PocketOSIcon::Launcher);
        actions[count++] = {&GLOBAL_HOME, nullptr};
    }
    GLOBAL_RESTART.icon = pocket_os_icon(PocketOSIcon::Restart);
    actions[count++] = {&GLOBAL_RESTART, nullptr};
    return count;
}

int app_quick_action_page_count(const PocketOSApp& app) {
    if (!app.quick_actions || !app.quick_action_count) return 0;
    int pages = 1;
    int count = 0;
    bool has_slider = false;
    for (int i = 0; i < app.quick_action_count; ++i) {
        const bool slider = app.quick_actions[i].kind ==
                            PocketOSQuickActionKind::Slider;
        if (count >= APP_QUICK_ACTIONS_PER_PAGE || (slider && has_slider)) {
            ++pages;
            count = 0;
            has_slider = false;
        }
        ++count;
        has_slider = has_slider || slider;
    }
    return pages;
}

int append_app_quick_action_page(PocketOSApp& app, int wanted_page,
                                 ShellQuickAction* actions, int count) {
    int page = 0;
    int page_count = 0;
    bool has_slider = false;
    for (int i = 0; i < app.quick_action_count; ++i) {
        const bool slider = app.quick_actions[i].kind ==
                            PocketOSQuickActionKind::Slider;
        if (page_count >= APP_QUICK_ACTIONS_PER_PAGE ||
            (slider && has_slider)) {
            ++page;
            page_count = 0;
            has_slider = false;
        }
        if (page == wanted_page && count < MAX_VISIBLE_QUICK_ACTIONS) {
            actions[count++] = {&app.quick_actions[i], app.id};
        }
        ++page_count;
        has_slider = has_slider || slider;
    }
    return count;
}

int quick_action_page_count(PocketOS& os) {
    auto* state = S(&os);
    int pages = 1;
    for (size_t i = 0; i < state->app_count; ++i) {
        pages += app_quick_action_page_count(state->apps[i]);
    }
    return pages;
}

int build_quick_action_page(PocketOS& os, int requested_page,
                            ShellQuickAction* actions,
                            const char*& page_title) {
    auto* state = S(&os);
    int count = append_global_quick_actions(os, actions);
    page_title = "SYSTEM";
    if (requested_page <= 0) return count;

    int page = 1;
    for (size_t i = 0; i < state->app_count; ++i) {
        PocketOSApp& app = state->apps[i];
        const int app_pages = app_quick_action_page_count(app);
        if (requested_page >= page && requested_page < page + app_pages) {
            page_title = app.manifest.display_name
                ? app.manifest.display_name : app.id;
            return append_app_quick_action_page(
                app, requested_page - page, actions, count);
        }
        page += app_pages;
    }
    return count;
}

void build_quick_action_view(PocketOSAppContext& context,
                             PocketOS& os, ShellQuickAction* actions, int count,
                             PocketGUIContainer& root,
                             QuickActionIcon* icons,
                             SilkState& silk) {
    const int cell_width = (context.width() - 52) / QUICK_COLUMNS;
    for (int i = 0; i < count; ++i) {
        const int column = i % QUICK_COLUMNS;
        const int row = i / QUICK_COLUMNS;
        const int x = 18 + column * (cell_width + 16);
        const int y = 72 + row * 122;
        icons[i].configure({0, 0, cell_width, 108}, os,
                           actions[i], context.width(), context.height(),
                           &silk.control_feedback,
                           &silk.feedback_x, &silk.feedback_y);
        root.add_child(icons[i], x, y, PocketGUIAlign::NorthWest);
    }
}

void set_quick_actions_open(PocketOS& os, SilkState& silk, bool open) {
    if (silk.quick_actions_open == open) return;
    if (open) {
        silk.quick_actions_page = 0;
    }
    silk.quick_actions_open = open;
    animate(os, &silk.quick_actions_progress, open ? 1.0f : 0.0f, 190);
    os.invalidate();
    os.app_beep(open ? 900 : 680, 18);
}

void move_quick_action_page(PocketOS& os, SilkState& silk, int delta) {
    const int last_page = quick_action_page_count(os) - 1;
    const int next = clamp_int(silk.quick_actions_page + delta,
                               0, last_page);
    if (next == silk.quick_actions_page) return;
    silk.quick_actions_page = next;
    os.invalidate();
    os.app_beep(delta > 0 ? 820 : 720, 14);
}

void switch_app(PocketOS& os, SilkState& silk, int next) {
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
    silk.quick_actions_open = false;
    silk.quick_actions_progress = 0.0f;
    state->current_app = next;
    PocketOSAppContext new_context(&os, state->apps[next].id);
    if (state->apps[next].init) state->apps[next].init(new_context);
    silk.app_transition = 0.0f;
    animate(os, &silk.app_transition, 1.0f, 220);
    os.invalidate();
    os.app_beep(820, 16);
}

void shell_button(PocketOS& os, Silk& owner, SilkState& silk, bool right) {
    auto* state = S(&os);
    if (silk.quick_actions_open) {
        set_quick_actions_open(os, silk, false);
        return;
    }
    // Desktop arrow keys are delivered as physical button counters, not
    // touch swipes. HOME uses the same page handler for both input paths.
    // Preserve the existing two-app hardware shortcut on the compact target.
    if (state->app_count > 2 && str_eq(state->apps[state->current_app].id, "LAUNCHER")) {
        PocketOSEvent event{};
        event.type = right ? PocketOSEventType::SwipeLeft : PocketOSEventType::SwipeRight;
        owner.dispatch(os, event);
        return;
    }
    switch_app(os, silk, state->current_app + (right ? 1 : -1));
}

// PULSE system dashboard: shared theme, original icons, proportional layout.
struct PulseLayout {
    int w,h,m,top,row,gap,cell,slider_h;
    explicit PulseLayout(PocketOSAppContext& c):w(c.width()),h(c.height()) {
        m=w<320?6:18; gap=w<320?4:12; top=h<200?20:70;
        row=(h-top-3*gap)/4; cell=(w-2*m-2*gap)/3;
        slider_h=row;
    }
    PocketGUIRect slider(int i) const {return {m,top+i*(row+gap),w-2*m,row};}
    PocketGUIRect tile(int i) const {return {m+(i%3)*(cell+gap),top+(2+i/3)*(row+gap),cell,row};}
};
void pulse_label(PocketOSAppContext& c,const PocketGUIRect& r,const char* label,uint16_t color) {
    c.text(r.x+(r.w-c.text_width(label,SHELL_TEXT))/2,
           r.y+(r.h-c.text_height(SHELL_TEXT))/2,SHELL_TEXT,color,label);
}
void render_pulse_system(PocketOS& os,PocketOSAppContext& c) {
    auto* s=S(&os); PulseLayout l(c);
    const auto bg=c.theme_color(PocketOSThemeColor::Background);
    const auto fg=c.theme_color(PocketOSThemeColor::Text);
    const auto surface=c.theme_color(PocketOSThemeColor::Surface);
    const auto accent=c.theme_color(PocketOSThemeColor::Accent);
    c.clear(bg);
    char status[40];
    snprintf(status,sizeof(status),"%s  |  1/%d",s->service_registry.get_string("/DATETIME/hhmm","--:--"),quick_action_page_count(os));
    if(l.h>=200) c.gui_page("PULSE",status);
    else {c.text(l.m,2,SHELL_TEXT,fg,"PULSE");}
    for(int i=0;i<2;++i) {
        const auto r=l.slider(i);
        const int value=i==0?s->service_registry.get_int("/AUDIO/volume",70):s->service_registry.get_int("/VIDEO/brightness",80);
        c.fill_rect(r.x,r.y,r.w,r.h,l.h<200?4:12,surface);
        const int bar_y=r.y+r.h- (l.h<200?4:12);
        const int bar_h=l.h<200?3:7;
        c.fill_rect(r.x+5,bar_y,r.w-10,bar_h,bar_h/2,bg);
        const int fill=(r.w-10)*clamp_int(value,0,100)/100;
        if(fill>0)c.fill_rect(r.x+5,bar_y,fill,bar_h,bar_h/2,accent);
        char label[32];snprintf(label,sizeof(label),"%s  %d%%",i==0?"VOLUME":"BRIGHTNESS",value);
        PocketGUIRect text_r={r.x,r.y,r.w,r.h-bar_h-2};
        pulse_label(c,text_r,label,fg);
    }
    const bool muted=s->service_registry.get_bool("/AUDIO/muted",false);
    const bool dark=s->theme_dark;
    const bool net=s->service_registry.get_int("/NETWORK/count",0)>0;
    const char* labels[]={muted?"UNMUTE":"MUTE",dark?"LIGHT":"DARK",net?"NET READY":"NET OFF","HOME","RESTART","CLOSE"};
    for(int i=0;i<6;++i) {
        const auto r=l.tile(i);
        const bool active=(i==0&&muted)||(i==1&&dark)||(i==2&&net);
        c.fill_rect(r.x,r.y,r.w,r.h,l.h<200?4:12,active?accent:surface);
        pulse_label(c,r,labels[i],active?c.rgb565(255,255,255):fg);
    }
}
bool event_pulse_system(PocketOS& os,SilkState& silk,PocketOSAppContext& c,const PocketOSEvent& e) {
    auto* s=S(&os);PulseLayout l(c);
    if(e.type==PocketOSEventType::Tap||e.type==PocketOSEventType::DragStart||e.type==PocketOSEventType::Drag) {
        for(int i=0;i<2;++i) {
            const auto r=l.slider(i);
            if(!r.contains(e.x,e.y))continue;
            const int v=clamp_int((e.x-r.x-5)*100/(r.w-10),i?5:0,100);
            c.service_set_int(i?"VIDEO":"AUDIO",i?"brightness":"volume",v);
            c.invalidate();return true;
        }
    }
    if(e.type!=PocketOSEventType::Tap)return false;
    for(int i=0;i<6;++i) {
        if(!l.tile(i).contains(e.x,e.y))continue;
        switch(i) {
            case 0:c.service_set_bool("AUDIO","muted",!s->service_registry.get_bool("/AUDIO/muted",false));break;
            case 1:c.service_set_bool("THEME","toggle",true);break;
            case 2:break; // Read-only connectivity status; no implied radio control.
            case 3:set_quick_actions_open(os,silk,false);c.launch_app("LAUNCHER");break;
            case 4:c.restart();break;
            case 5:set_quick_actions_open(os,silk,false);break;
        }
        c.invalidate();return true;
    }
    return false;
}

void render_quick_actions(PocketOS& os, SilkState& silk) {
    auto* state = S(&os);
    PocketOSApp& app = state->apps[state->current_app];
    PocketOSAppContext context(&os, app.id);
    const int pages = quick_action_page_count(os);
    silk.quick_actions_page = clamp_int(silk.quick_actions_page, 0,
                                          pages - 1);
    if (silk.quick_actions_page == 0) { render_pulse_system(os, context); return; }
    ShellQuickAction actions[MAX_VISIBLE_QUICK_ACTIONS] = {};
    const char* page_title = "SYSTEM";
    const int count = build_quick_action_page(
        os, silk.quick_actions_page, actions, page_title);
    char subtitle[32];
    snprintf(subtitle, sizeof(subtitle), "%s %d/%d", page_title,
             silk.quick_actions_page + 1, pages);
    context.gui_page("PULSE", subtitle);
    PocketGUIContainer root({0, 0, context.width(), context.height()});
    QuickActionIcon icons[MAX_VISIBLE_QUICK_ACTIONS];
    build_quick_action_view(context, os, actions, count, root, icons, silk);
    root.render(context);
}

bool dispatch_quick_action_event(PocketOS& os, SilkState& silk, const PocketOSEvent& event) {
    auto* state = S(&os);
    PocketOSApp& app = state->apps[state->current_app];
    PocketOSAppContext context(&os, app.id);
    const int pages = quick_action_page_count(os);
    silk.quick_actions_page = clamp_int(silk.quick_actions_page, 0,
                                          pages - 1);
    if (silk.quick_actions_page == 0) return event_pulse_system(os, silk, context, event);
    ShellQuickAction actions[MAX_VISIBLE_QUICK_ACTIONS] = {};
    const char* page_title = nullptr;
    const int count = build_quick_action_page(
        os, silk.quick_actions_page, actions, page_title);
    PocketGUIContainer root({0, 0, context.width(), context.height()});
    QuickActionIcon icons[MAX_VISIBLE_QUICK_ACTIONS];
    build_quick_action_view(context, os, actions, count, root, icons, silk);
    return root.event(context, event);
}

void render_notification(PocketOS& os, SilkState& silk, bool below_actions) {
    auto* state = S(&os);
    if (!silk.alert_active) return;
    const uint32_t age = os.clock_millis() - silk.alert_start;
    if (age >= silk.alert_duration) {
        silk.alert_active = false;
        return;
    }

    const uint32_t fade_length = silk.alert_duration < 1000
        ? silk.alert_duration : 1000;
    const uint32_t fade_start = silk.alert_duration - fade_length;
    float opacity = 1.0f;
    if (age > fade_start && fade_length) {
        opacity = 1.0f - (age - fade_start) / static_cast<float>(fade_length);
    }
    Graphics& graphics = state->graphics;
    const int height = 58;
    const int y = below_actions ? graphics.height() - height - 8
                                : (graphics.height() - height) / 2;
    const uint16_t base = os.theme_color(ThemeBackgroundHigh);
    const uint16_t accent = silk.alert_accent
        ? silk.alert_accent : os.theme_color(ThemeAccentHigh);
    const uint8_t strength = static_cast<uint8_t>(
        clamp_float(opacity, 0.0f, 1.0f) * 150.0f);
    graphics.round_rect(18, y, graphics.width() - 36, height, height / 2,
                        mix565(base, accent, strength), true);
    char message[64];
    fit_shell_text(graphics, silk.alert_message, graphics.width() - 76,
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

// Reuse the launcher design language; four independent slots avoid
// rerasterizing the status icons whenever the app icon changes.
bool title_vector_icon(Graphics& g,int slot,const char* id,int x,int y,int size,uint16_t ink) {
#if !defined(POCKET_OS_FREESTANDING)
    static POCKETOS_LARGE_BSS pocketos_launcher_icons::Raster cache[4];
    auto& mask=cache[slot];
    if(!mask.render(id,size))return false;
    const PocketOSSurface surface{PocketOSSurfaceFormat::Mask4Bpp,
        static_cast<uint16_t>(size),static_cast<uint16_t>(size),
        static_cast<size_t>((size*size+1)/2),mask.pixels};
    const PocketOSImage image{PocketOSImageType::Mask,&surface};
    g.image(image,x,y,1,ink);
    return true;
#else
    (void)g;(void)slot;(void)id;(void)x;(void)y;(void)size;(void)ink;
    return false;
#endif
}
bool title_crown(Graphics& g,int x,int y,int size,uint16_t gold) {
#if !defined(POCKET_OS_FREESTANDING)
    (void)gold;
    static POCKETOS_LARGE_BSS pocketos_crown::Cache cache;
    if(!cache.render(size))return false;
    const uint16_t colors[]={rgb565(0,0,0),rgb565(147,22,22),rgb565(153,99,41),rgb565(56,133,34)};
    for(int i=0;i<4;++i){
        const PocketOSSurface surface{PocketOSSurfaceFormat::Mask8Bpp,
            static_cast<uint16_t>(size),static_cast<uint16_t>(size),
            static_cast<size_t>(size*size),cache.masks[i]};
        const PocketOSImage image{PocketOSImageType::Mask,&surface};
        g.image(image,x,y,1,colors[i]);
    }
    return true;
#else
    (void)g;(void)x;(void)y;(void)size;(void)gold;
    return false;
#endif
}
void render_title_bar(PocketOS& os, const SilkState& silk) {
    auto* state = S(&os);
    if (!state->service_registry.get_bool("/SILK/titlebar",
                                          silk.title_bar_on) ||
        !state->app_count ||
        state->apps[state->current_app].fullscreen) return;
    Graphics& graphics = state->graphics;
    const int width = graphics.width();
    PocketOSApp& app = state->apps[state->current_app];
    const bool home = str_eq(app.id, "LAUNCHER");
    const auto tokens = home ? launcher_display_tokens(width,graphics.height()) :
                               display_tokens(width,graphics.height());
    const int bar_height = tokens.titlebar;
    // Silk follows the exact active theme, including custom palette edits.
    const uint16_t background = os.theme_color(ThemeBackgroundLow);
    const uint16_t foreground = os.theme_color(ThemeStandardHigh);
    const uint16_t dim = os.theme_color(ThemeStandardLow);
    const uint16_t gold = rgb565(242,192,52);
    graphics.fill_rect(0, 0, width, bar_height, background);

    const char* hhmm = state->service_registry.get_string(
        "/DATETIME/hhmm", "--:--");
    const auto title_size=bar_height>=24?PocketOSTextSize::Normal:SHELL_TEXT;
    const int title_height = title_size == PocketOSTextSize::Normal ? tokens.normal_font : tokens.small_font;
    const auto title_width = [&](const char* text) {
        return graphics.text_width_at_height(text,title_size,title_height);
    };
    const int text_y = (bar_height - title_height)/2;
    const int pad = bar_height/5 > 1 ? bar_height/5 : 1;
    graphics.text_at_height(pad, text_y, title_size, title_height, foreground, hhmm);

    const char* name = home
        ? state->core_registry.get_string("/root/os_name", "PocketOS")
        : (app.manifest.display_name ? app.manifest.display_name : app.id);
    const PocketOSImage& logo = home ? pocket_os_crown_image() : app.icon;
    const int logo_size = bar_height* 3/5;
    const int status_size = bar_height*2/5;
    const int pitch = status_size + pad;
    const int left = title_width(hhmm)+2*pad;
    const int right = width-3*pitch-pad;
    const int available = right-left;
    // Keep the center group inside the free area on narrow devices.
    if(available>=logo_size){
        char fitted[64]={};
        fit_shell_text(graphics,name,available-logo_size-pad,fitted,sizeof fitted,title_size,title_height);
        const int name_width=title_width(fitted);
        const int group_width=logo_size+(fitted[0]?pad+name_width:0);
        const int group_x=clamp_int((width-group_width)/2,left,right-group_width);
        const int logo_y=(bar_height-logo_size)/2;
        const bool vector=home?title_crown(graphics,group_x,logo_y,logo_size,gold):
            title_vector_icon(graphics,0,app.id,group_x,logo_y,logo_size,foreground);
        if(!vector)
            graphics.image_scaled(logo,group_x,(bar_height-logo_size)/2,
                                  logo_size,logo_size,home?gold:foreground);
        if(fitted[0])graphics.text_at_height(group_x+logo_size+pad,text_y,title_size,title_height,foreground,fitted);
    }

    const bool wifi = state->service_registry.get_int("/NETWORK/count", 0) > 0;
    const bool usb = state->service_registry.get_bool("/POWER/usb", false);
    const bool muted = state->service_registry.get_bool("/AUDIO/muted", false);
    const PocketOSImage icons[] = {
        pocket_os_icon(PocketOSIcon::DateTime),
        pocket_os_icon(PocketOSIcon::Network),
        pocket_os_icon(PocketOSIcon::Power)
    };
    for (int index = 0; index < 3; ++index) {
        const int x = width - 3*pitch + index*pitch;
        const int y = (bar_height-status_size)/2;
        const uint16_t ink=(index == 0 && muted) || (index == 1 && !wifi) ? dim : foreground;
        const char* ids[]={"TIME","AIR","POWER"};
        if(!title_vector_icon(graphics,index+1,ids[index],x,y,status_size,ink))
            graphics.image_scaled(icons[index],x,y,status_size,status_size,ink);
        if ((index == 0 && muted) || (index == 1 && !wifi)) {
            graphics.line(x, y+status_size-1, x+status_size-1, y, os.theme_color(ThemeAccentHigh));
        }
    }
    if (usb) {
        const int x = width-pitch;
        const int y = (bar_height-status_size)/2;
        graphics.line(x+status_size/3, y-1, x+status_size/3, y+status_size/3, foreground);
        graphics.line(x+2*status_size/3, y-1, x+2*status_size/3, y+status_size/3, foreground);
    }
}

} // namespace

bool Silk::launch(PocketOS& os, const char* app_id) {
    auto& silk = state_;
    auto* state = S(&os);
    for (size_t i = 0; i < state->app_count; ++i) {
        if (str_eq(state->apps[i].id, app_id)) {
            switch_app(os, silk, static_cast<int>(i));
            return true;
        }
    }
    return false;
}

void Silk::home(PocketOS& os) {
    auto& silk = state_;
    auto* state = S(&os);
    if (!state->app_count || state->boot_active) return;
    if (silk.quick_actions_open) set_quick_actions_open(os, silk, false);
    launch(os, "LAUNCHER");
}
void Silk::toggle_pulse(PocketOS& os) {
    auto& silk = state_;
    auto* state = S(&os);
    if (state->app_count && !state->boot_active)
        set_quick_actions_open(os, silk, !silk.quick_actions_open);
}

bool Silk::escape(PocketOS& os) {
    PocketOSEvent event{};
    event.type = PocketOSEventType::KeyEscape;
    return dispatch(os, event) == SilkDispatchResult::ExitHost;
}

SilkDispatchResult Silk::dispatch(PocketOS& os, const PocketOSEvent& event) {
    auto& silk = state_;
    auto* state = S(&os);
    using Result = SilkDispatchResult;
    if (event.type > PocketOSEventType::KeyEscape) return Result::Ignored;
    // Escape is a system event even during boot or while PULSE is open.
    // Only the desktop host consumes ExitHost; queued device input cannot quit.
    if (event.type == PocketOSEventType::KeyEscape) {
        if (!state->app_count || state->boot_active) return Result::ExitHost;
        if (str_eq(state->apps[state->current_app].id, "LAUNCHER")) {
            if (silk.quick_actions_open) {
                set_quick_actions_open(os, silk, false);
                return Result::Handled;
            }
            return Result::ExitHost;
        }
        // Normal lifecycle; leaving an app must not open PULSE.
        return launch(os, "LAUNCHER") ? Result::Handled : Result::Ignored;
    }
    if (!state->app_count || state->boot_active) return Result::Ignored;
    if (silk.quick_actions_open) {
        if (event.type == PocketOSEventType::SwipeUp) {
            set_quick_actions_open(os, silk, false);
        } else if (event.type == PocketOSEventType::SwipeLeft ||
                   event.type == PocketOSEventType::SwipeRight) {
            if (silk.quick_actions_page == 0) {
                PocketOSAppContext c(&os,state->apps[state->current_app].id);
                PulseLayout l(c);
                if (l.slider(0).contains(event.x-event.dx,event.y-event.dy) ||
                    l.slider(1).contains(event.x-event.dx,event.y-event.dy)) return Result::Handled;
            }
            if (!dispatch_quick_action_event(os, silk, event)) {
                move_quick_action_page(
                    os, silk, event.type == PocketOSEventType::SwipeLeft ? 1 : -1);
            }
        } else {
            dispatch_quick_action_event(os, silk, event);
        }
        return Result::Handled;
    }
    // Configuration is independent of gesture recognition and physical buttons.
    const char* key = nullptr;
    int fallback = 0;
    switch (event.type) {
        case PocketOSEventType::SwipeDown: key = "/SILK/swipe_down"; fallback = 2; break;
        case PocketOSEventType::SwipeUp: key = "/SILK/swipe_up"; fallback = 1; break;
        case PocketOSEventType::SwipeLeft: key = "/SILK/swipe_left"; fallback = 0; break;
        case PocketOSEventType::SwipeRight: key = "/SILK/swipe_right"; fallback = 0; break;
        default: break;
    }
    const char* app_id = state->apps[state->current_app].id;
    const bool at_home = str_eq(app_id, "LAUNCHER");
    // RIDDIM owns vertical swipes for the workstation. PULSE and Escape
    // have already taken precedence; explicit host HOME is not an event.
    const bool app_owns_vertical = str_eq(app_id, "RIDDIM");
    const int action = key ? state->service_registry.get_int(key, fallback) : 0;
    switch (silk_route(event.type, at_home, action, app_owns_vertical)) {
        case SilkRoute::Home: return launch(os, "LAUNCHER") ? Result::Handled : Result::Ignored;
        case SilkRoute::Pulse: set_quick_actions_open(os, silk, true); return Result::Handled;
        case SilkRoute::ActiveApp: break;
    }

    PocketOSApp& app = state->apps[state->current_app];
    PocketOSAppContext context(&os, app.id);
    if (app.event && app.event(context, event)) {
        os.invalidate();
        return Result::Handled;
    }
    return Result::Ignored;
}

void Silk::update(PocketOS& os) {
    auto* state = S(&os);
    const auto batch = input_.sample(state->hw.touching, state->hw.touch_x,
                                     state->hw.touch_y, os.clock_millis(),
                                     state->boot_active);
    for (size_t i = 0; i < batch.count; ++i) dispatch(os, batch.events[i]);

    const unsigned key_count = state->hw.navigation_count < sizeof(state->hw.navigation_keys)
        ? state->hw.navigation_count : sizeof(state->hw.navigation_keys);
    state->hw.navigation_count = 0;
    for (unsigned i=0;i<key_count;++i) {
        const auto type=static_cast<PocketOSEventType>(state->hw.navigation_keys[i]);
        if(type<PocketOSEventType::KeyLeft || type>PocketOSEventType::KeyEscape) continue;
        PocketOSEvent event{}; event.type=type;
        // Device input has no host-exit consumer.
        dispatch(os,event);
    }
    if (state->boot_active) {
        old_left_count_ = state->hw.button_left_count;
        old_right_count_ = state->hw.button_right_count;
        return;
    }
    if (state->hw.button_left_count != old_left_count_) {
        old_left_count_ = state->hw.button_left_count;
        shell_button(os, *this, state_, false);
    }
    if (state->hw.button_right_count != old_right_count_) {
        old_right_count_ = state->hw.button_right_count;
        shell_button(os, *this, state_, true);
    }
}

void Silk::render(PocketOS& os) {
    auto& silk = state_;
    auto* state = S(&os);
    render_title_bar(os, silk);
    render_console_overlay(os);
    const bool controls_visible = silk.quick_actions_open ||
                                  silk.quick_actions_progress > 0.01f;
    if (silk.app_transition < 0.999f && !controls_visible) {
        state->graphics.fade_to(os.theme_color(ThemeBackgroundLow),
            static_cast<uint8_t>((1.0f - silk.app_transition) * 255.0f));
    }
    if (controls_visible) {
        render_quick_actions(os, silk);
        if (silk.quick_actions_progress < 0.999f) {
            state->graphics.fade_to(os.theme_color(ThemeBackgroundLow),
                static_cast<uint8_t>((1.0f - silk.quick_actions_progress) *
                                     255.0f));
        }
    }
    if (silk.control_feedback < 0.999f) {
        const int radius = 10 + static_cast<int>(silk.control_feedback * 28.0f);
        const uint16_t feedback = mix565(
            os.theme_color(ThemeAccentHigh),
            os.theme_color(ThemeBackgroundLow),
            static_cast<uint8_t>(silk.control_feedback * 255.0f));
        state->graphics.circle(silk.feedback_x, silk.feedback_y,
                               radius, feedback);
    }
    render_notification(os, silk, controls_visible);
#ifdef POCKETOS_RAITH_LINUX
    if (state->host_perf_visible) {
        auto& g=state->graphics;
        char line[96];
        if(state->host_cpu_percent>=0)
            snprintf(line,sizeof(line),"FPS %.1f  CPU %.1f%%",state->fps,state->host_cpu_percent);
        else snprintf(line,sizeof(line),"FPS %.1f  CPU --",state->fps);
        const auto size=PocketOSTextSize::Small;
        const int h=g.text_height(size)+4;
        const int w=g.width()<350?g.width()-8:342;
        g.round_rect(4,56,w,2*h+8,6,rgb565(17,21,24),true);
        g.text(10,60,size,0xffff,line);
        if(state->host_rss_kib)
            snprintf(line,sizeof(line),"RAM %.1f MiB (RSS)",state->host_rss_kib/1024.0);
        else snprintf(line,sizeof(line),"RAM -- (RSS)");
        g.text(10,60+h,size,0xffff,line);
    }
#endif
}

void Silk::begin_transition(PocketOS& os) {
    state_.app_transition = 0.0f;
    animate(os, &state_.app_transition, 1.0f, 220);
}

void Silk::notify(PocketOS& os, const char* source, const char* title,
                  const char* message, uint32_t duration, uint16_t accent) {
    str_copy(state_.alert_source, sizeof(state_.alert_source), source);
    str_copy(state_.alert_title, sizeof(state_.alert_title), title);
    str_copy(state_.alert_message, sizeof(state_.alert_message), message);
    state_.alert_start = os.clock_millis();
    state_.alert_duration = duration ? duration : 1;
    state_.alert_accent = accent ? accent : os.theme_color(ThemeAccentHigh);
    state_.alert_active = true;
    os.invalidate();
}

// Existing internal platform/acceptance entry points use the same instance.
void update_shell(PocketOS& os) { S(&os)->silk.update(os); }
SilkDispatchResult dispatch_shell_event(PocketOS& os, const PocketOSEvent& event) { return S(&os)->silk.dispatch(os, event); }
void render_shell_overlay(PocketOS& os) { S(&os)->silk.render(os); }
bool shell_launch_app(PocketOS& os, const char* id) { return S(&os)->silk.launch(os, id); }
bool shell_escape(PocketOS& os) { return S(&os)->silk.escape(os); }
void shell_host_home(PocketOS& os) { S(&os)->silk.home(os); }
void shell_toggle_pulse(PocketOS& os) { S(&os)->silk.toggle_pulse(os); }

} // namespace pocketos
