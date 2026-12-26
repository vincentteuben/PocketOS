//
//   #### ##### #     #   #
//  #       #   #     #  #
//   ###    #   #     ###
//      #   #   #     #  #
//  ####  ##### ##### #   #
//
//  PocketOS - silk
//

// Includes
#include "pocketos/internal.h"
#include "pocketos/gui.h"
#include "pocketos/display_profile.h"
#include "pocketos/game.h"
#include "silk/home_sound.h"
#include "runtime/contract_file_scope.h"
#if !defined( POCKET_OS_FREESTANDING )
#include "resources/images/crown_vector.h"
#endif
#if !defined( POCKET_OS_FREESTANDING )
#include "apps/launcher/vector_icons.h"
#endif

#if defined( POCKET_OS_FREESTANDING )
#include "pocketos/freestanding_runtime.h"
#else
#include <stdio.h>
#include <stdlib.h>
#endif

namespace pocketos {
namespace {

constexpr int MAX_VISIBLE_QUICK_ACTIONS = 4;
constexpr int GLOBAL_QUICK_ACTION_SLOTS = 2;
constexpr int APP_QUICK_ACTIONS_PER_PAGE = MAX_VISIBLE_QUICK_ACTIONS - GLOBAL_QUICK_ACTION_SLOTS;
constexpr int QUICK_COLUMNS = 2;
constexpr PocketOSTextSize SHELL_TEXT = PocketOSTextSize::Small;

struct ShellQuickAction {
    PocketOSQuickAction* action = nullptr;
    const char* owner_id = nullptr;
};

void fit_shell_text( Graphics& graphics, const char* value, int max_width, char* output, size_t output_size,
    PocketOSTextSize size = SHELL_TEXT, int text_height = 0 ) {
    const auto measure = [&]( const char* text ) {
        return text_height > 0 ? graphics.text_width_at_height( text, size, text_height )
                               : graphics.text_width( text, size );
    };
    str_copy( output, output_size, value );
    if ( measure( output ) <= max_width ) return;

    constexpr const char* ELLIPSIS = "...";
    const int ellipsis_width = measure( ELLIPSIS );
    size_t length = strlen( output );

    while ( length > 0 ) {
        output[--length] = 0;
        if ( measure( output ) + ellipsis_width <= max_width ) {
            strncat( output, ELLIPSIS, output_size - strlen( output ) - 1 );
            return;
        }
    }

    output[0] = 0;
}

float quick_action_value( PocketOSAppContext& context, PocketOSQuickAction& action ) {
    return action.value ? action.value( context ) : action.minimum;
}

void global_home( PocketOSAppContext& context ) {
    context.launch_app( "LAUNCHER" );
}

void global_restart( PocketOSAppContext& context ) {
    context.restart();
}

PocketOSQuickAction GLOBAL_HOME = { "HOME", "Launcher", {}, global_home };
PocketOSQuickAction GLOBAL_RESTART = { "RESTART", "Restart PocketOS", {}, global_restart };

class QuickActionIcon final : public PocketGUIObject {
public:

    void configure( PocketGUIRect bounds, PocketOS& os, const ShellQuickAction& entry, int screen_width,
        int screen_height, float* feedback, int* feedback_x, int* feedback_y, int y_offset = 0,
        int x_offset = 0 ) {
        set_bounds( bounds );
        os_ = &os;
        action_ = entry.action;
        owner_id_ = entry.owner_id;
        screen_width_ = screen_width;
        screen_height_ = screen_height;
        y_offset_ = y_offset;
        x_offset_ = x_offset;
        feedback_ = feedback;
        feedback_x_ = feedback_x;
        feedback_y_ = feedback_y;
    }

    void render( PocketOSAppContext& context ) override {
        if ( !visible_ || !action_ ) return;

        const float value = action_value( context );

        if ( compact() ) {
            const auto r =
                PocketGUIRect{ bounds_.x + x_offset_, bounds_.y + y_offset_, bounds_.w, bounds_.h };
            const bool active = action_->kind == PocketOSQuickActionKind::Toggle && value >= 0.5f;
            const auto base =
                context.theme_color( active ? PocketOSThemeColor::Accent : PocketOSThemeColor::Surface );
            const auto fg =
                active ? context.rgb565( 255, 255, 255 ) : context.theme_color( PocketOSThemeColor::Text );

            context.fill_rect( r.x, r.y, r.w, r.h, 3, base );

            auto& g = S( os_ )->graphics;
            const int font = clamp_int( r.h / 2, 1, 16 );
            char label[32];

            if ( action_->kind == PocketOSQuickActionKind::Slider ) {
                snprintf( label, sizeof( label ), "%s %.0f", action_->id, value );

                const float range = action_->maximum - action_->minimum;
                const int fill = range > 0
                    ? clamp_int( int( ( r.w - 4 ) * ( value - action_->minimum ) / range ), 0, r.w - 4 )
                    : 0;

                context.fill_rect( r.x + 2, r.y + r.h - 3, fill, 2, 0,
                    context.theme_color( PocketOSThemeColor::AccentBright ) );
            } else
                snprintf( label, sizeof( label ), "%s", action_->id );

            char fitted[32];
            fit_shell_text( g, label, r.w - 4, fitted, sizeof fitted, SHELL_TEXT, font );
            g.text_at_height( r.x + ( r.w - g.text_width_at_height( fitted, SHELL_TEXT, font ) ) / 2,
                r.y + ( r.h - font ) / 2, SHELL_TEXT, font, fg, fitted );
            return;
        }

        const bool active = action_->kind == PocketOSQuickActionKind::Toggle && value >= 0.5f;
        game::Transform polish;

        polish.x = static_cast<float>( bounds_.x + bounds_.w / 2 + x_offset_ );
        polish.y = static_cast<float>( bounds_.y + 36 + y_offset_ );

        if ( feedback_ && feedback_x_ && feedback_y_ && bounds_.contains( *feedback_x_, *feedback_y_ ) &&
            *feedback_ < 1.0f ) {
            const float pressed = POCKETOS_SILK_PRESS_SCALE_PERCENT / 100.0f;
            polish.scale = pressed + ( 1.0f - pressed ) * ( *feedback_ );
        }

        const int center_x = static_cast<int>( polish.x );
        const int center_y = static_cast<int>( polish.y );
        const int shell_radius = static_cast<int>( 36.0f * polish.scale );
        const uint16_t base = active ? context.theme_color( PocketOSThemeColor::Accent )
                                     : context.theme_color( PocketOSThemeColor::Surface );
        const uint16_t accent = context.theme_color( PocketOSThemeColor::AccentBright );

        context.fill_circle( center_x + 2, center_y + 3, shell_radius + 2,
            context.theme_color( PocketOSThemeColor::Surface ) );
        context.fill_circle( center_x, center_y, shell_radius, base );
        context.circle( center_x, center_y, shell_radius, accent );

        if ( action_->kind == PocketOSQuickActionKind::Toggle ) {
            const char* state = active ? "ON" : "OFF";
            context.text( center_x - context.text_width( state, SHELL_TEXT ) / 2,
                center_y - context.text_height( SHELL_TEXT ) / 2, SHELL_TEXT,
                active ? context.rgb565( 255, 255, 255 ) : context.theme_color( PocketOSThemeColor::Text ),
                state );
        } else if ( action_->kind == PocketOSQuickActionKind::Slider ) {
            char number[12];
            snprintf( number, sizeof( number ), "%.0f%%", value );
            context.text( center_x - context.text_width( number, SHELL_TEXT ) / 2,
                center_y - context.text_height( SHELL_TEXT ) / 2, SHELL_TEXT,
                context.theme_color( PocketOSThemeColor::Text ), number );
        } else if ( action_->icon.surface ) {
            context.draw_icon_chip( action_->icon, center_x, center_y, 28, base,
                context.theme_color( PocketOSThemeColor::Background ), 28 );
            context.circle( center_x, center_y, shell_radius, accent );
        } else {
            const char symbol[2] = { action_->id[0], 0 };
            context.text( center_x - context.text_width( symbol, SHELL_TEXT ) / 2,
                center_y - context.text_height( SHELL_TEXT ) / 2, SHELL_TEXT,
                context.theme_color( PocketOSThemeColor::Text ), symbol );
        }

        char label[16];
        snprintf( label, sizeof( label ), "%s", action_->id );

        char fitted[16];
        fit_shell_text( S( os_ )->graphics, label, bounds_.w, fitted, sizeof fitted );
        context.text( center_x - context.text_width( fitted, SHELL_TEXT ) / 2, bounds_.y + 76 + y_offset_,
            SHELL_TEXT, context.theme_color( PocketOSThemeColor::Text ), fitted );

        if ( action_->kind == PocketOSQuickActionKind::Slider ) {
            PocketGUISlider slider(
                slider_bounds(), value, action_->minimum, action_->maximum, action_->step, set_value, this );
            slider.render( context );
        }
    }

    bool event( PocketOSAppContext& context, const PocketOSEvent& event ) override {
        if ( !visible_ || !action_ ) return false;

        if ( action_->kind == PocketOSQuickActionKind::Slider ) {
            if ( compact() ) {
                if ( !bounds_.contains( event.x, event.y ) ||
                    ( event.type != PocketOSEventType::Tap && event.type != PocketOSEventType::DragStart &&
                        event.type != PocketOSEventType::Drag ) )
                    return false;

                const float ratio = float( event.x - bounds_.x ) / float( bounds_.w > 1 ? bounds_.w - 1 : 1 );
                float value = action_->minimum + ratio * ( action_->maximum - action_->minimum );

                if ( action_->step > 0 )
                    value = action_->minimum +
                        int( ( value - action_->minimum ) / action_->step + 0.5f ) * action_->step;

                if ( value > action_->maximum ) value = action_->maximum;
                set_action_value( context, value );
                context.invalidate();
                return true;
            }

            PocketGUISlider slider( slider_bounds(), action_value( context ), action_->minimum,
                action_->maximum, action_->step, set_value, this );

            if ( slider.event( context, event ) ) {
                start_feedback( context, event.x, event.y );
                return true;
            }
        }

        if ( event.type != PocketOSEventType::Tap || !bounds_.contains( event.x, event.y ) ) return false;

        if ( action_->kind == PocketOSQuickActionKind::Toggle ) {
            if ( action_->set_value ) {
                const bool enabled = action_value( context ) >= 0.5f;
                set_action_value( context, enabled ? 0.0f : 1.0f );
            }
        } else if ( action_->kind == PocketOSQuickActionKind::Button && action_->invoke ) {
            invoke( context );
        }

        start_feedback( context, event.x, event.y );
        context.beep( 820, 18 );
        context.invalidate();
        return true;
    }

private:

    bool compact() const { return screen_width_ < 200 || screen_height_ < 320; }

    static void set_value( PocketOSAppContext& context, float value, void* user ) {
        auto* icon = static_cast<QuickActionIcon*>( user );
        if ( icon ) icon->set_action_value( context, value );
        context.beep( 820, 18 );
        context.invalidate();
    }

    float action_value( PocketOSAppContext& shell_context ) const {
        if ( !owner_id_ || !os_ ) {
            return quick_action_value( shell_context, *action_ );
        }

        PocketOSAppContext owner_context( os_, owner_id_ );
        return quick_action_value( owner_context, *action_ );
    }

    void set_action_value( PocketOSAppContext& shell_context, float value ) {
        if ( !action_ || !action_->set_value ) return;

        if ( !owner_id_ || !os_ ) {
            action_->set_value( shell_context, value );
            return;
        }

        PocketOSAppContext owner_context( os_, owner_id_ );
        action_->set_value( owner_context, value );
    }

    void invoke( PocketOSAppContext& shell_context ) {
        if ( !action_ || !action_->invoke ) return;

        if ( !owner_id_ || !os_ ) {
            action_->invoke( shell_context );
            return;
        }

        PocketOSAppContext owner_context( os_, owner_id_ );
        action_->invoke( owner_context );
    }

    PocketGUIRect slider_bounds() const {
        constexpr int height = 54;
        int y = bounds_.y + bounds_.h + 16;

        if ( y + height > screen_height_ - 10 ) y = screen_height_ - height - 10;
        if ( y < 0 ) y = 0;
        return { 18 + x_offset_, y + y_offset_, screen_width_ - 36, height };
    }

    void start_feedback( PocketOSAppContext& context, int x, int y ) {
        if ( !feedback_ || !feedback_x_ || !feedback_y_ ) return;
        *feedback_x_ = x;
        *feedback_y_ = y;
        *feedback_ = 0.0f;
        context.animate( *feedback_, 1.0f, 220 );
    }

    PocketOS* os_ = nullptr;
    PocketOSQuickAction* action_ = nullptr;
    const char* owner_id_ = nullptr;
    int screen_width_ = 0;
    int screen_height_ = 0;
    int y_offset_ = 0;
    int x_offset_ = 0;
    float* feedback_ = nullptr;
    int* feedback_x_ = nullptr;
    int* feedback_y_ = nullptr;
};

int append_global_quick_actions( PocketOS& os, ShellQuickAction* actions ) {
    auto* state = S( &os );
    int count = 0;
    bool has_launcher = false;

    for ( size_t i = 0; i < state->app_count; ++i ) {
        if ( str_eq( state->apps[i].id, "LAUNCHER" ) ) has_launcher = true;
    }

    if ( has_launcher && count < MAX_VISIBLE_QUICK_ACTIONS ) {
        GLOBAL_HOME.icon = pocket_os_icon( PocketOSIcon::Launcher );
        actions[count++] = { &GLOBAL_HOME, nullptr };
    }

    GLOBAL_RESTART.icon = pocket_os_icon( PocketOSIcon::Restart );
    actions[count++] = { &GLOBAL_RESTART, nullptr };
    return count;
}

int app_quick_action_page_count( const PocketOSApp& app ) {
    if ( !app.quick_actions || !app.quick_action_count ) return 0;

    int pages = 1;
    int count = 0;
    bool has_slider = false;

    for ( int i = 0; i < app.quick_action_count; ++i ) {
        const bool slider = app.quick_actions[i].kind == PocketOSQuickActionKind::Slider;

        if ( count >= APP_QUICK_ACTIONS_PER_PAGE || ( slider && has_slider ) ) {
            ++pages;
            count = 0;
            has_slider = false;
        }

        ++count;
        has_slider = has_slider || slider;
    }

    return pages;
}

int append_app_quick_action_page( PocketOSApp& app, int wanted_page, ShellQuickAction* actions, int count ) {
    int page = 0;
    int page_count = 0;
    bool has_slider = false;

    for ( int i = 0; i < app.quick_action_count; ++i ) {
        const bool slider = app.quick_actions[i].kind == PocketOSQuickActionKind::Slider;

        if ( page_count >= APP_QUICK_ACTIONS_PER_PAGE || ( slider && has_slider ) ) {
            ++page;
            page_count = 0;
            has_slider = false;
        }

        if ( page == wanted_page && count < MAX_VISIBLE_QUICK_ACTIONS ) {
            actions[count++] = { &app.quick_actions[i], app.id };
        }

        ++page_count;
        has_slider = has_slider || slider;
    }

    return count;
}

// TEXT uses the existing ordered text queue directly while its fullscreen
// document is active. Single-line filename edits retain the SILK field path.
bool native_document( const PocketOS::State* state ) {
    return POCKET_OS_APP_TEXT && state->app_count && !state->boot_active &&
        str_eq( state->apps[state->current_app].id, "TEXT" );
}

int quick_action_page_count( PocketOS& os ) {
    auto* state = S( &os );
    int pages = 1;

    for ( size_t i = 0; i < state->app_count; ++i ) {
        pages += app_quick_action_page_count( state->apps[i] );
    }

    return pages;
}

int build_quick_action_page(
    PocketOS& os, int requested_page, ShellQuickAction* actions, const char*& page_title ) {
    auto* state = S( &os );
    int count = append_global_quick_actions( os, actions );

    page_title = "SYSTEM";
    if ( requested_page <= 0 ) return count;

    int page = 1;

    for ( size_t i = 0; i < state->app_count; ++i ) {
        PocketOSApp& app = state->apps[i];
        const int app_pages = app_quick_action_page_count( app );

        if ( requested_page >= page && requested_page < page + app_pages ) {
            page_title = app.manifest.display_name ? app.manifest.display_name : app.id;
            return append_app_quick_action_page( app, requested_page - page, actions, count );
        }

        page += app_pages;
    }

    return count;
}

void build_quick_action_view( PocketOSAppContext& context, PocketOS& os, ShellQuickAction* actions, int count,
    PocketGUIContainer& root, QuickActionIcon* icons, SilkState& silk, int y_offset = 0, int x_offset = 0 ) {
    const bool compact = context.width() < 200 || context.height() < 320;
    const int margin = compact ? 4 : 18;
    const int gap = compact ? 4 : 16;
    const int top = compact ? ( context.height() < 200 ? 20 : 70 ) : 72;
    const int row_height = compact ? ( context.height() - top - gap * 2 ) / 2 : 108;
    const int cell_width = ( context.width() - 2 * margin - gap ) / QUICK_COLUMNS;

    for ( int i = 0; i < count; ++i ) {
        const int column = i % QUICK_COLUMNS;
        const int row = i / QUICK_COLUMNS;
        const int x = margin + column * ( cell_width + gap );
        const int y = top + row * ( compact ? row_height + gap : 122 );

        icons[i].configure( { 0, 0, cell_width, row_height }, os, actions[i], context.width(),
            context.height(), &silk.control_feedback, &silk.feedback_x, &silk.feedback_y, y_offset,
            x_offset );
        root.add_child( icons[i], x, y, PocketGUIAlign::NorthWest );
    }
}

void sample_shell_motion( PocketOS& os, SilkState& silk ) {
    const auto previous = silk.pulse_slide.position();
    const auto position = silk.pulse_slide.sample( os.clock_millis(), os.animations_enabled() );

    silk.quick_actions_progress = float( position ) / motion_one;
    if ( position != previous ) os.invalidate();

    const auto* core = S( &os );

    if ( ( silk.home_reveal || silk.launcher_departure ) &&
        ( !os.animations_enabled() || core->graphics.width() != silk.home_width ||
            core->graphics.height() != silk.home_height ||
            core->display_orientation != silk.home_orientation ||
            os.clock_millis() - ( silk.home_reveal ? silk.home_started_ms : silk.launch_started_ms ) >=
                ( silk.home_reveal ? home_reveal_ms : launch_reveal_ms ) ) ) {
        silk.home_reveal = silk.launcher_departure = false;
        animate( os, &silk.app_transition, 1.0f, 0 );
    }

    if ( silk.app_reveal &&
        ( !os.animations_enabled() || os.clock_millis() - silk.app_started_ms >= app_reveal_ms ) ) {
        silk.app_reveal = false;
        animate( os, &silk.app_transition, 1.0f, 0 );
    }

    if ( silk.theme_reveal &&
        ( !os.animations_enabled() || os.clock_millis() - silk.theme_started_ms >= theme_reveal_ms ) )
        silk.theme_reveal = false;
}

// PULSE is opaque. Open and at rest it hides the app and the title bar.
bool pulse_covers( const SilkState& silk ) {
    return silk.pulse_slide.position() == motion_one && !silk.pulse_slide.moving();
}

PocketOSPageSlide sample_pulse_pages( PocketOS& os, SilkState& silk ) {
    if ( !silk.pulse_pages.moving() ) return {};

    auto& g = S( &os )->graphics;
    return silk.pulse_pages.sample( os.clock_millis(), os.animations_enabled(), g.width(), g.height(),
        quick_action_page_count( os ), silk.quick_actions_page );
}

void set_quick_actions_open( PocketOS& os, SilkState& silk, bool open ) {
    sample_shell_motion( os, silk );
    if ( silk.quick_actions_open == open ) return;

    if ( open && silk.launcher_departure ) {
        silk.launcher_departure = false;
        animate( os, &silk.app_transition, 1.0f, 0 );
    }

    if ( open && silk.pulse_slide.position() == 0 ) {
        silk.quick_actions_page = 0;
        silk.pulse_pages.cancel();

        // Start on Text's file actions, not the global dashboard.
        const auto* state = S( &os );
        if ( native_document( state ) ) {
            int page = 1;
            for ( int i = 0; i < state->current_app; ++i )
                page += app_quick_action_page_count( state->apps[i] );

            silk.quick_actions_page = page;
        }
    }

    silk.quick_actions_open = open;
    if ( native_document( S( &os ) ) ) {
        S( &os )->hw.field_text_focus = false;
        S( &os )->hw.document_text_focus = false;
    }

    silk.pulse_slide.set( os.clock_millis(), os.animations_enabled(), open );
    silk.quick_actions_progress = float( silk.pulse_slide.position() ) / motion_one;
    animate( os, &silk.control_feedback, 1.0f, 0 );
    os.invalidate();
    os.app_beep( open ? 900 : 680, 18 );
}

void move_quick_action_page( PocketOS& os, SilkState& silk, int delta ) {
    const int last_page = quick_action_page_count( os ) - 1;
    const int next = clamp_int( silk.quick_actions_page + delta, 0, last_page );

    if ( next == silk.quick_actions_page ) return;

    auto& g = S( &os )->graphics;
    silk.pulse_pages.start( os.clock_millis(), os.animations_enabled(), g.width(), g.height(), last_page + 1,
        silk.quick_actions_page, next, -1, delta );
    silk.quick_actions_page = next;
    animate( os, &silk.control_feedback, 1.0f, 0 );
    os.invalidate();
    os.app_beep( delta > 0 ? 820 : 720, 14 );
}

bool switch_app( PocketOS& os, SilkState& silk, int next ) {
    auto* state = S( &os );
    if ( !state->app_count ) return false;
    if ( next < 0 ) next = static_cast<int>( state->app_count ) - 1;
    if ( next >= static_cast<int>( state->app_count ) ) next = 0;
    if ( next == state->current_app ) return true;

    // Native callbacks cannot interrupt a guest or another app transition.
    if ( state->app_switching || ( state->contract_file_scope && state->contract_file_scope->active ) )
        return false;

    state->app_switching = true;

    const bool home = str_eq( state->apps[next].id, "LAUNCHER" );
    const bool animate_frame = os.animations_enabled() && state->graphics.ready() && !state->boot_active;
    const bool depart = !home && str_eq( state->apps[state->current_app].id, "LAUNCHER" ) && animate_frame;

    silk.launcher_source = state->current_app;
    silk.home_offset = 0;
    silk.home_width = state->graphics.width();
    silk.home_height = state->graphics.height();
    silk.home_orientation = state->display_orientation;
    state->silk.forget_text_edit( os );
    state->silk.cancel_page_slide();

    PocketOSAppContext old_context( &os, state->apps[state->current_app].id );

    if ( state->apps[state->current_app].exit ) {
        state->apps[state->current_app].exit( old_context );
    }

    // Give the native owner its ordinary Exit first. If it did not stop the
    // foreground VM, abandon it without executing any more guest bytecode.
    if ( auto* scope = state->contract_file_scope ) {
        if ( scope->abandon_owner ) scope->abandon_owner( scope->owner );
    }

    if ( ( state->apps[state->current_app].permissions & PocketOSPermissionPeripherals ) &&
        state->peripherals.release )
        state->peripherals.release( state->peripherals.user );

    if ( POCKET_OS_SERVICE_INPUT )
        os.app_service_set( "INPUT", "text_focus", PocketOSValue::boolean( false ) );

    silk.quick_actions_open = false;
    silk.quick_actions_progress = 0.0f;
    silk.pulse_slide.reset();
    silk.pulse_pages.cancel();
    animate( os, &silk.control_feedback, 1.0f, 0 );
    state->current_app = next;

    PocketOSAppContext new_context( &os, state->apps[next].id );
    if ( state->apps[next].init ) state->apps[next].init( new_context );
    silk.home_reveal = home && animate_frame;
    silk.launcher_departure = depart;
    silk.app_reveal = !home && !depart && os.animations_enabled();
    silk.home_started_ms = silk.launch_started_ms = silk.app_started_ms = os.clock_millis();
    silk.theme_reveal = false;
    silk.app_transition = 0.0f;
    animate( os, &silk.app_transition, 1.0f,
        home         ? home_reveal_ms
            : depart ? launch_reveal_ms
                     : app_reveal_ms );
    os.invalidate();

    // The pair is available even with visual motion disabled. The platform
    // audio contract still owns mute, volume and the immutable PCM lifetime.
    if ( !state->hw.audio_ready || state->audio_muted ||
        !os.app_play_pcm( transition_sound( !home ).samples, home_sound_frames, home_sound_sample_rate, 1 ) )
        os.app_beep( home ? 540 : 820, 36 );

    state->app_switching = false;
    return true;
}

void shell_button( PocketOS& os, Silk& owner, SilkState& silk, bool right ) {
    auto* state = S( &os );

    if ( silk.quick_actions_open || silk.pulse_slide.moving() ) {
        set_quick_actions_open( os, silk, false );
        return;
    }

    // Desktop arrow keys are delivered as physical button counters, not
    // touch swipes. HOME uses the same page handler for both input paths.
    // Preserve the existing two-app hardware shortcut on the compact target.
    if ( state->app_count > 2 && str_eq( state->apps[state->current_app].id, "LAUNCHER" ) ) {
        PocketOSEvent event{};
        event.type = right ? PocketOSEventType::SwipeLeft : PocketOSEventType::SwipeRight;
        owner.dispatch( os, event );
        return;
    }

    switch_app( os, silk, state->current_app + ( right ? 1 : -1 ) );
}


// PULSE system dashboard: shared theme, original icons, proportional layout.
struct PulseLayout {
    int w, h, m, top, row, gap, cell, slider_h, left;

    explicit PulseLayout( PocketOSAppContext& c, int y_offset = 0, int x_offset = 0 )
        : w( c.width() ), h( c.height() ), left( x_offset ) {
        m = w < 320 ? 6 : 18;
        gap = w < 320 ? 4 : 12;
        top = h < 200 ? 20 : 70;
        row = ( h - top - 3 * gap ) / 4;
        cell = ( w - 2 * m - 2 * gap ) / 3;
        slider_h = row;
        top += y_offset;
    }

    PocketGUIRect slider( int i ) const { return { left + m, top + i * ( row + gap ), w - 2 * m, row }; }

    PocketGUIRect tile( int i ) const {
        return { left + m + ( i % 3 ) * ( cell + gap ), top + ( 2 + i / 3 ) * ( row + gap ), cell, row };
    }
};

void pulse_label( PocketOSAppContext& c, const PocketGUIRect& r, const char* label, uint16_t color ) {
    if ( r.h <= 0 || r.w <= 0 ) return;

    const int natural = c.text_height( SHELL_TEXT );

    if ( natural <= r.h && c.text_width( label, SHELL_TEXT ) <= r.w ) {
        c.text( r.x + ( r.w - c.text_width( label, SHELL_TEXT ) ) / 2, r.y + ( r.h - natural ) / 2,
            SHELL_TEXT, color, label );
        return;
    }

    // Compact displays must not draw text beyond the translated panel edge.
    int font = natural < r.h ? natural : r.h;

    while ( font > 1 && c.text_width_at_height( label, SHELL_TEXT, font ) > r.w )
        --font;

    if ( c.text_width_at_height( label, SHELL_TEXT, font ) <= r.w )
        c.text_at_height( r.x + ( r.w - c.text_width_at_height( label, SHELL_TEXT, font ) ) / 2,
            r.y + ( r.h - font ) / 2, SHELL_TEXT, font, color, label );
}

void render_pulse_system( PocketOS& os, PocketOSAppContext& c, int y_offset, int x_offset ) {
    auto* s = S( &os );
    PulseLayout l( c, y_offset, x_offset );
    const auto bg = c.theme_color( PocketOSThemeColor::Background );
    const auto fg = c.theme_color( PocketOSThemeColor::Text );
    const auto surface = c.theme_color( PocketOSThemeColor::Surface );
    const auto accent = c.theme_color( PocketOSThemeColor::Accent );

    s->graphics.fill_rect(
        x_offset, y_offset, l.w, l.h, l.h >= 200 ? os.theme_color( ThemeBackgroundLow ) : bg );

    char status[40];
    snprintf( status, sizeof( status ), "%s  |  1/%d",
        s->service_registry.get_string( "/DATETIME/hhmm", "--:--" ), quick_action_page_count( os ) );

    if ( l.h >= 200 )
        gui_page_header( os, "PULSE", status, y_offset, x_offset );
    else {
        c.text( l.m + x_offset, 2 + y_offset, SHELL_TEXT, fg, "PULSE" );
    }

    for ( int i = 0; i < 2; ++i ) {
        const auto r = l.slider( i );
        const int value = i == 0 ? s->service_registry.get_int( "/AUDIO/volume", 70 )
                                 : s->service_registry.get_int( "/VIDEO/brightness", 80 );

        c.fill_rect( r.x, r.y, r.w, r.h, l.h < 200 ? 4 : 12, surface );

        const int bar_y = r.y + r.h - ( l.h < 200 ? 4 : 12 );
        const int bar_h = l.h < 200 ? 3 : 7;

        c.fill_rect( r.x + 5, bar_y, r.w - 10, bar_h, bar_h / 2, bg );

        const int fill = ( r.w - 10 ) * clamp_int( value, 0, 100 ) / 100;
        if ( fill > 0 ) c.fill_rect( r.x + 5, bar_y, fill, bar_h, bar_h / 2, accent );

        char label[32];
        snprintf( label, sizeof( label ), "%s  %d%%", i == 0 ? "VOLUME" : "BRIGHTNESS", value );

        PocketGUIRect text_r = { r.x, r.y, r.w, r.h - bar_h - 2 };
        pulse_label( c, text_r, label, fg );
    }

    const bool muted = s->service_registry.get_bool( "/AUDIO/muted", false );
    const bool dark = s->theme_dark;
    const bool net = s->service_registry.get_int( "/NETWORK/count", 0 ) > 0;
    const char* labels[] = { muted ? "UNMUTE" : "MUTE", dark ? "LIGHT" : "DARK",
        net ? "NET READY" : "NET OFF", "HOME", "RESTART", "CLOSE" };

    for ( int i = 0; i < 6; ++i ) {
        const auto r = l.tile( i );
        const bool active = ( i == 0 && muted ) || ( i == 1 && dark ) || ( i == 2 && net );

        c.fill_rect( r.x, r.y, r.w, r.h, l.h < 200 ? 4 : 12, active ? accent : surface );
        pulse_label( c, r, labels[i], active ? c.rgb565( 255, 255, 255 ) : fg );
    }
}

bool event_pulse_system( PocketOS& os, SilkState& silk, PocketOSAppContext& c, const PocketOSEvent& e ) {
    auto* s = S( &os );
    PulseLayout l( c );

    if ( e.type == PocketOSEventType::Tap || e.type == PocketOSEventType::DragStart ||
        e.type == PocketOSEventType::Drag ) {
        for ( int i = 0; i < 2; ++i ) {
            const auto r = l.slider( i );
            if ( !r.contains( e.x, e.y ) ) continue;

            const int v = clamp_int( ( e.x - r.x - 5 ) * 100 / ( r.w - 10 ), i ? 5 : 0, 100 );
            c.service_set_int( i ? "VIDEO" : "AUDIO", i ? "brightness" : "volume", v );
            c.invalidate();
            return true;
        }
    }

    if ( e.type != PocketOSEventType::Tap ) return false;

    for ( int i = 0; i < 6; ++i ) {
        if ( !l.tile( i ).contains( e.x, e.y ) ) continue;

        switch ( i ) {
        case 0:
            c.service_set_bool( "AUDIO", "muted", !s->service_registry.get_bool( "/AUDIO/muted", false ) );
            break;
        case 1:
            c.service_set_bool( "THEME", "toggle", true );
            break;
        case 2:
            break; // Read-only connectivity status; no implied radio control.
        case 3:
            set_quick_actions_open( os, silk, false );
            c.launch_app( "LAUNCHER" );
            break;
        case 4:
            c.restart();
            break;
        case 5:
            set_quick_actions_open( os, silk, false );
            break;
        }

        c.invalidate();
        return true;
    }

    return false;
}

void render_quick_actions( PocketOS& os, SilkState& silk, int page, int y_offset, int x_offset = 0 ) {
    auto* state = S( &os );
    PocketOSApp& app = state->apps[state->current_app];
    PocketOSAppContext context( &os, app.id );
    const int pages = quick_action_page_count( os );

    page = clamp_int( page, 0, pages - 1 );

    if ( page == 0 ) {
        render_pulse_system( os, context, y_offset, x_offset );
        return;
    }

    ShellQuickAction actions[MAX_VISIBLE_QUICK_ACTIONS] = {};
    const char* page_title = "SYSTEM";
    const int count = build_quick_action_page( os, page, actions, page_title );
    char subtitle[32];

    snprintf( subtitle, sizeof( subtitle ), "%s %d/%d", page_title, page + 1, pages );
    state->graphics.fill_rect(
        x_offset, y_offset, context.width(), context.height(), os.theme_color( ThemeBackgroundLow ) );

    if ( context.height() >= 200 )
        gui_page_header( os, "PULSE", subtitle, y_offset, x_offset );
    else
        context.text( 4 + x_offset, y_offset + 2, SHELL_TEXT, context.theme_color( PocketOSThemeColor::Text ),
            "PULSE" );

    PocketGUIContainer root( { 0, 0, context.width(), context.height() } );
    QuickActionIcon icons[MAX_VISIBLE_QUICK_ACTIONS];

    build_quick_action_view( context, os, actions, count, root, icons, silk, y_offset, x_offset );
    root.render( context );
}

bool dispatch_quick_action_event( PocketOS& os, SilkState& silk, const PocketOSEvent& event ) {
    auto* state = S( &os );
    PocketOSApp& app = state->apps[state->current_app];
    PocketOSAppContext context( &os, app.id );
    const int pages = quick_action_page_count( os );

    silk.quick_actions_page = clamp_int( silk.quick_actions_page, 0, pages - 1 );
    if ( silk.quick_actions_page == 0 ) return event_pulse_system( os, silk, context, event );

    ShellQuickAction actions[MAX_VISIBLE_QUICK_ACTIONS] = {};
    const char* page_title = nullptr;
    const int count = build_quick_action_page( os, silk.quick_actions_page, actions, page_title );
    PocketGUIContainer root( { 0, 0, context.width(), context.height() } );
    QuickActionIcon icons[MAX_VISIBLE_QUICK_ACTIONS];

    build_quick_action_view( context, os, actions, count, root, icons, silk );
    return root.event( context, event );
}

// Reuse the launcher design language; four independent slots avoid
// rerasterizing the status icons whenever the app icon changes.
bool title_vector_icon( Graphics& g, int slot, const char* id, int x, int y, int size, uint16_t ink ) {
// Compact 18px title bars cannot reach Raster::min_size (24). Avoid four
// unused 120px mask buffers while preserving the original image fallback.
#if !defined( POCKET_OS_FREESTANDING ) && !defined( POCKETOS_COMPACT_TITLEBAR )
    static POCKETOS_LARGE_BSS pocketos_launcher_icons::Raster cache[4];
    auto& mask = cache[slot];
    if ( !mask.render( id, size ) ) return false;
    const PocketOSSurface surface{ PocketOSSurfaceFormat::Mask4Bpp, static_cast<uint16_t>( size ),
        static_cast<uint16_t>( size ), static_cast<size_t>( ( size * size + 1 ) / 2 ), mask.pixels };
    const PocketOSImage image{ PocketOSImageType::Mask, &surface };
    g.image( image, x, y, 1, ink );
    return true;
#else
    (void)g;
    (void)slot;
    (void)id;
    (void)x;
    (void)y;
    (void)size;
    (void)ink;
    return false;
#endif
}

bool title_crown( Graphics& g, int x, int y, int size, uint16_t gold ) {
#if !defined( POCKET_OS_FREESTANDING )
    (void)gold;
#if defined( POCKETOS_COMPACT_TITLEBAR )
    static_assert( display_tokens( 240, 135 ).titlebar * 3 / 5 <= 12, "compact crown capacity" );
    static POCKETOS_LARGE_BSS pocketos_crown::CacheOf<12> cache;
#else
    static POCKETOS_LARGE_BSS pocketos_crown::Cache cache;
#endif
    if ( !cache.render( size ) ) return false;
    const uint16_t colors[] = {
        rgb565( 0, 0, 0 ), rgb565( 147, 22, 22 ), rgb565( 153, 99, 41 ), rgb565( 56, 133, 34 ) };
    for ( int i = 0; i < 4; ++i ) {
        const PocketOSSurface surface{ PocketOSSurfaceFormat::Mask8Bpp, static_cast<uint16_t>( size ),
            static_cast<uint16_t>( size ), static_cast<size_t>( size * size ), cache.masks[i] };
        const PocketOSImage image{ PocketOSImageType::Mask, &surface };

        g.image( image, x, y, 1, colors[i] );
    }
    return true;
#else
    (void)g;
    (void)x;
    (void)y;
    (void)size;
    (void)gold;
    return false;
#endif
}

// Opening a regular app retains its short downward icon-and-name reveal.
// Application input can settle the effect immediately.
void render_app_reveal( PocketOS& os, int visible ) {
    auto* s = S( &os );
    auto& g = s->graphics;

    if ( visible <= 0 || !s->app_count ) return;

    const auto& app = s->apps[s->current_app];
    const int w = g.width(), h = g.height(), y = h - visible;
    const int side = w < h ? w : h;
    const uint16_t bg = os.theme_color( ThemeBackgroundHigh );
    const uint16_t fg = os.theme_color( ThemeStandardHigh );
    const uint16_t accent = app.accent ? app.accent : os.theme_color( ThemeAccentHigh );

    g.fill_rect( 0, y, w, visible, bg );

    const int edge = clamp_int( h / 160, 1, 4 );
    g.fill_rect( 0, y, w, edge, accent );

    const int icon = clamp_int( side / 5, 1, 64 );
    const int font = clamp_int( side / 15, 1, 34 );
    const auto style = PocketOSTextSize::Normal;
    char name[64];

    fit_shell_text( g, app.manifest.display_name ? app.manifest.display_name : app.id, w - 4, name,
        sizeof name, style, font );

    const bool label = name[0] && icon + font + 4 <= h;
    const int gap = label ? clamp_int( side / 40, 2, 12 ) : 0;
    const int iy = y + ( h - icon - ( label ? font + gap : 0 ) ) / 2;

    if ( iy < h ) {
        g.image_scaled( app.icon, ( w - icon ) / 2, iy, icon, icon, accent );
    }

    if ( label && iy + icon + gap < h )
        g.text_at_height(
            ( w - g.text_width_at_height( name, style, font ) ) / 2, iy + icon + gap, style, font, fg, name );
}

void render_theme_reveal( PocketOS& os, const SilkState& silk ) {
    auto& g = S( &os )->graphics;
    const int w = g.width(), h = g.height();
    const int remaining =
        w - motion_pixels( w, smoothstep_q10( os.clock_millis() - silk.theme_started_ms, theme_reveal_ms ) );

    if ( remaining <= 0 ) return;

    const int x = silk.theme_to_dark ? w - remaining : 0;
    g.fill_rect( x, 0, remaining, h, silk.theme_previous_bg );

    const int edge = clamp_int( w / 240, 1, remaining < 4 ? remaining : 4 );
    g.fill_rect(
        silk.theme_to_dark ? x : x + remaining - edge, 0, edge, h, os.theme_color( ThemeAccentHigh ) );
}

void render_title_bar( PocketOS& os, const SilkState& silk, int app_index ) {
    auto* state = S( &os );

    if ( !state->service_registry.get_bool( "/SILK/titlebar", silk.title_bar_on ) || !state->app_count ||
        state->apps[app_index].fullscreen )
        return;

    Graphics& graphics = state->graphics;
    const int width = graphics.width();
    PocketOSApp& app = state->apps[app_index];
    const bool home = str_eq( app.id, "LAUNCHER" );
    const auto tokens = home ? launcher_display_tokens( width, graphics.height() )
                             : display_tokens( width, graphics.height() );
    const int bar_height = tokens.titlebar;

    // Silk follows the exact active theme, including custom palette edits.
    const uint16_t background = os.theme_color( ThemeBackgroundLow );
    const uint16_t foreground = os.theme_color( ThemeStandardHigh );
    const uint16_t dim = os.theme_color( ThemeStandardLow );
    const uint16_t gold = rgb565( 242, 192, 52 );

    graphics.fill_rect( 0, 0, width, bar_height, background );

    const char* hhmm = state->service_registry.get_string( "/DATETIME/hhmm", "--:--" );
    const auto title_size = bar_height >= 24 ? PocketOSTextSize::Normal : SHELL_TEXT;
    const int title_height = title_size == PocketOSTextSize::Normal ? tokens.normal_font : tokens.small_font;
    const auto title_width = [&]( const char* text ) {
        return graphics.text_width_at_height( text, title_size, title_height );
    };
    const int text_y = ( bar_height - title_height ) / 2;
    const int pad = bar_height / 5 > 1 ? bar_height / 5 : 1;

    graphics.text_at_height( pad, text_y, title_size, title_height, foreground, hhmm );

    const char* name = home ? state->core_registry.get_string( "/root/os_name", "PocketOS" )
                            : ( app.manifest.display_name ? app.manifest.display_name : app.id );
    const PocketOSImage& logo = home ? pocket_os_crown_image() : app.icon;
    const int logo_size = bar_height * 3 / 5;
    const int status_size = bar_height * 2 / 5;
    const int pitch = status_size + pad;
    const int left = title_width( hhmm ) + 2 * pad;
    const int right = width - 3 * pitch - pad;
    const int available = right - left;

    // Keep the center group inside the free area on narrow devices.
    if ( available >= logo_size ) {
        char fitted[64] = {};
        fit_shell_text(
            graphics, name, available - logo_size - pad, fitted, sizeof fitted, title_size, title_height );

        const int name_width = title_width( fitted );
        const int group_width = logo_size + ( fitted[0] ? pad + name_width : 0 );
        const int group_x = clamp_int( ( width - group_width ) / 2, left, right - group_width );
        const int logo_y = ( bar_height - logo_size ) / 2;
        const bool vector = home
            ? title_crown( graphics, group_x, logo_y, logo_size, gold )
            : title_vector_icon( graphics, 0, app.id, group_x, logo_y, logo_size, foreground );

        if ( !vector )
            graphics.image_scaled( logo, group_x, ( bar_height - logo_size ) / 2, logo_size, logo_size,
                home ? gold : foreground );

        if ( fitted[0] )
            graphics.text_at_height(
                group_x + logo_size + pad, text_y, title_size, title_height, foreground, fitted );
    }

    const bool wifi = state->service_registry.get_int( "/NETWORK/count", 0 ) > 0;
    const bool usb = state->service_registry.get_bool( "/POWER/usb", false );
    const bool muted = state->service_registry.get_bool( "/AUDIO/muted", false );
    const PocketOSImage icons[] = { pocket_os_icon( PocketOSIcon::DateTime ),
        pocket_os_icon( PocketOSIcon::Network ), pocket_os_icon( PocketOSIcon::Power ) };

    for ( int index = 0; index < 3; ++index ) {
        const int x = width - 3 * pitch + index * pitch;
        const int y = ( bar_height - status_size ) / 2;
        const uint16_t ink = ( index == 0 && muted ) || ( index == 1 && !wifi ) ? dim : foreground;
        const char* ids[] = { "TIME", "AIR", "POWER" };

        if ( !title_vector_icon( graphics, index + 1, ids[index], x, y, status_size, ink ) )
            graphics.image_scaled( icons[index], x, y, status_size, status_size, ink );

        if ( ( index == 0 && muted ) || ( index == 1 && !wifi ) ) {
            graphics.line(
                x, y + status_size - 1, x + status_size - 1, y, os.theme_color( ThemeAccentHigh ) );
        }
    }

    if ( usb ) {
        const int x = width - pitch;
        const int y = ( bar_height - status_size ) / 2;

        graphics.line( x + status_size / 3, y - 1, x + status_size / 3, y + status_size / 3, foreground );
        graphics.line(
            x + 2 * status_size / 3, y - 1, x + 2 * status_size / 3, y + status_size / 3, foreground );
    }
}

} // namespace


bool Silk::begin_text_edit(
    PocketOS& os, PocketGUIRect bounds, const char* initial, const char* placeholder, size_t capacity ) {
    auto* s = S( &os );

    if ( text_editing() || s->boot_active || state_.quick_actions_open || !capacity || bounds.x < 0 ||
        bounds.y < 0 || bounds.w < 8 || bounds.h < 6 || bounds.x > s->graphics.width() - bounds.w ||
        bounds.y > s->graphics.height() - bounds.h )
        return false;

    text_field_.set_bounds( bounds );
    text_field_.begin( initial, placeholder, capacity );
    keyboard_.reset( !text_field_.value()[0] );
    s->hw.field_text_focus = true;
    s->hw.document_text_focus = false;
    previous_hardware_keyboard_ = s->hw.hardware_keyboard;
    os.invalidate();
    return true;
}

void Silk::forget_text_edit( PocketOS& os ) {
    text_field_.begin( "", "", 1 );
    text_field_.finish();
    keyboard_.reset();
    S( &os )->hw.field_text_focus = false;
    S( &os )->hw.document_text_focus = false;
}

bool Silk::onscreen_keyboard( PocketOS& os ) const {
    return text_editing() && !S( &os )->hw.hardware_keyboard;
}

PocketGUIRect Silk::keyboard_bounds( PocketOS& os ) const {
    auto& g = S( &os )->graphics;
    const int top = g.height() > 200 ? 56 : 0;
    return { 0, top, g.width(), g.height() - top };
}

bool Silk::launch( PocketOS& os, const char* app_id ) {
    auto& silk = state_;
    auto* state = S( &os );

    for ( size_t i = 0; i < state->app_count; ++i ) {
        if ( str_eq( state->apps[i].id, app_id ) ) {
            return switch_app( os, silk, static_cast<int>( i ) );
        }
    }

    return false;
}

void Silk::home( PocketOS& os ) {
    auto& silk = state_;
    auto* state = S( &os );

    if ( !state->app_count || state->boot_active || state->app_switching ||
        ( state->contract_file_scope && state->contract_file_scope->active ) )
        return;

    // If already on HOME, close PULSE normally. On an app exit switch_app
    // resets PULSE itself, leaving only the HOME chime (no second beep).
    if ( silk.quick_actions_open && str_eq( state->apps[state->current_app].id, "LAUNCHER" ) )
        set_quick_actions_open( os, silk, false );

    launch( os, "LAUNCHER" );
}

void Silk::toggle_pulse( PocketOS& os ) {
    auto& silk = state_;
    auto* state = S( &os );

    if ( state->app_switching || ( state->contract_file_scope && state->contract_file_scope->active ) )
        return;

    if ( text_editing() ) dispatch( os, { PocketOSEventType::TextCancel } );

    if ( state->app_count && !state->boot_active )
        set_quick_actions_open( os, silk, !silk.quick_actions_open );
}

bool Silk::escape( PocketOS& os ) {
    PocketOSEvent event{};
    event.type = PocketOSEventType::KeyEscape;
    return dispatch( os, event ) == SilkDispatchResult::ExitHost;
}

SilkDispatchResult Silk::dispatch(
    PocketOS& os, const PocketOSEvent& event, const SilkNotification* notification ) {
    auto& silk = state_;
    auto* state = S( &os );
    using Result = SilkDispatchResult;

    // Notifications only enter the bounded toast queue; no app callback or
    // drawing. Preserve these during boot and native transitions.
    if ( event.type == PocketOSEventType::Notification )
        return notification ? enqueue_notification( os, *notification ) : Result::Ignored;
    if ( event.type > PocketOSEventType::TextCancel ) return Result::Ignored;
    if ( state->app_switching || ( state->contract_file_scope && state->contract_file_scope->active ) )
        return Result::Ignored;

    using Type = PocketOSEventType;
    sample_shell_motion( os, silk );

    const bool pulse_moving = silk.pulse_slide.moving();
    const bool page_moving = sample_pulse_pages( os, silk ).active();
    const bool moving = pulse_moving || page_moving || silk.home_reveal || silk.launcher_departure;

    if ( event.type == Type::DragStart || event.type == Type::Tap ||
        ( event.type >= Type::KeyLeft && event.type <= Type::KeyEscape ) ) {
        if ( silk.app_reveal ) {
            silk.app_reveal = false;
            animate( os, &silk.app_transition, 1.0f, 0 );
        }
        if ( silk.theme_reveal ) {
            silk.theme_reveal = false;
            os.invalidate();
        }
    }

    if ( event.type == Type::DragStart )
        transition_touch_ = moving;
    else if ( event.type == Type::Drag && moving )
        transition_touch_ = true;

    if ( event.type == Type::DragEnd && transition_touch_ ) {
        transition_touch_ = false;
        return Result::Handled;
    }

    // HOME owns the whole visual transition; do not move or select tiles
    // while the empty launcher or flying grid is being presented.
    if ( ( silk.home_reveal || silk.launcher_departure ) &&
        ( event.type == Type::SwipeLeft || event.type == Type::SwipeRight ||
            ( event.type >= Type::KeyLeft && event.type <= Type::KeyPreviousPage ) ) )
        return Result::Handled;
    if ( ( moving || transition_touch_ ) &&
        ( event.type == Type::Tap || event.type == Type::DragStart || event.type == Type::Drag ||
            event.type == Type::KeyActivate ) )
        return Result::Handled;
    if ( text_editing() && event.type == Type::KeyEscape ) return dispatch( os, { Type::TextCancel } );

    if ( event.type >= Type::TextInsert ) {
        if ( state->boot_active || silk.quick_actions_open || !state->app_count )
            return Result::Ignored;

        if ( !text_editing() ) {
            if ( !native_document( state ) || pulse_moving || silk.launcher_departure )
                return Result::Ignored;

            auto& document_app = state->apps[state->current_app];
            PocketOSAppContext document_context( &os, document_app.id );
            if ( document_app.event && document_app.event( document_context, event ) ) {
                os.invalidate();
                return Result::Handled;
            }

            // Escape keeps the normal system HOME route.
            if ( event.type == Type::TextCancel )
                return dispatch( os, { Type::KeyEscape } );

            return Result::Ignored;
        }

        PocketOSApp& app = state->apps[state->current_app];
        PocketOSAppContext context( &os, app.id );

        if ( event.type == Type::TextSubmit || event.type == Type::TextCancel ) {
            if ( event.type == Type::TextCancel ) text_field_.begin( "", "", 1 );
            text_field_.finish();
            keyboard_.reset();
            state->hw.field_text_focus = false;
            if ( app.event ) app.event( context, event );
            os.invalidate();
            return Result::Handled;
        }

        text_field_.event( context, event );
        return Result::Handled;
    }

    if ( text_editing() && ( event.type == Type::KeyLeft || event.type == Type::KeyRight ) ) {
        PocketOSAppContext context( &os, state->apps[state->current_app].id );
        text_field_.event( context, event );
        return Result::Handled;
    }

    if ( text_editing() && event.type == Type::Tap ) {
        PocketOSAppContext context( &os, "SILK" );
        const auto rect =
            onscreen_keyboard( os ) ? keyboard_.field( keyboard_bounds( os ) ) : text_field_.bounds();

        if ( text_field_.move_cursor_to( context, rect, event.x, event.y ) ) return Result::Handled;
    }

    if ( onscreen_keyboard( os ) &&
        ( event.type == Type::Tap || event.type == Type::DragStart || event.type == Type::Drag ||
            event.type == Type::DragEnd ) ) {
        const auto bounds = keyboard_bounds( os );
        if ( bounds.contains( event.x, event.y ) || event.type == Type::DragEnd ) {
            const auto code = keyboard_.event( bounds, event, os.clock_millis() );
            os.invalidate();

            PocketOSEvent generated{};

            if ( code == PocketGUIOnScreenKeyboard::Erase )
                generated.type = Type::TextErase;
            else if ( code == PocketGUIOnScreenKeyboard::Submit )
                generated.type = Type::TextSubmit;
            else if ( code == PocketGUIOnScreenKeyboard::Cancel )
                generated.type = Type::TextCancel;
            else if ( code >= 32 && code <= 126 ) {
                generated.type = Type::TextInsert;
                generated.character = code;
            } else
                return Result::Handled;

            return dispatch( os, generated );
        }
    }

    // Escape is a system event even during boot or while PULSE is open.
    // Only the desktop host consumes ExitHost; queued device input cannot quit.
    if ( event.type == PocketOSEventType::KeyEscape ) {
        if ( !state->app_count || state->boot_active ) return Result::ExitHost;

        if ( str_eq( state->apps[state->current_app].id, "LAUNCHER" ) ) {
            if ( silk.quick_actions_open || pulse_moving ) {
                set_quick_actions_open( os, silk, false );
                return Result::Handled;
            }
            return Result::ExitHost;
        }

        // Normal lifecycle; leaving an app must not open PULSE.
        return launch( os, "LAUNCHER" ) ? Result::Handled : Result::Ignored;
    }

    if ( !state->app_count || state->boot_active ) return Result::Ignored;

    if ( !silk.quick_actions_open && pulse_moving ) {
        if ( event.type == Type::SwipeDown && silk_vertical_edge( event, state->graphics.height() ) )
            set_quick_actions_open( os, silk, true );
        return Result::Handled;
    }

    if ( silk.quick_actions_open ) {
        if ( event.type == PocketOSEventType::SwipeUp ) {
            set_quick_actions_open( os, silk, false );
        } else if ( !pulse_moving &&
            ( event.type == PocketOSEventType::SwipeLeft || event.type == PocketOSEventType::SwipeRight ) ) {
            if ( !page_moving && silk.quick_actions_page == 0 ) {
                PocketOSAppContext c( &os, state->apps[state->current_app].id );
                PulseLayout l( c );

                if ( l.slider( 0 ).contains( event.x - event.dx, event.y - event.dy ) ||
                    l.slider( 1 ).contains( event.x - event.dx, event.y - event.dy ) )
                    return Result::Handled;
            }
            if ( page_moving || !dispatch_quick_action_event( os, silk, event ) ) {
                move_quick_action_page( os, silk, event.type == PocketOSEventType::SwipeLeft ? 1 : -1 );
            }
        } else if ( !pulse_moving && !page_moving ) {
            dispatch_quick_action_event( os, silk, event );
        }
        return Result::Handled;
    }

    // Configuration is independent of gesture recognition and physical buttons.
    const char* key = nullptr;
    int fallback = 0;

    switch ( event.type ) {
    case PocketOSEventType::SwipeDown:
        key = "/SILK/swipe_down";
        fallback = 2;
        break;
    case PocketOSEventType::SwipeUp:
        key = "/SILK/swipe_up";
        fallback = 1;
        break;
    case PocketOSEventType::SwipeLeft:
        key = "/SILK/swipe_left";
        fallback = 0;
        break;
    case PocketOSEventType::SwipeRight:
        key = "/SILK/swipe_right";
        fallback = 0;
        break;
    default:
        break;
    }

    const char* app_id = state->apps[state->current_app].id;
    const bool at_home = str_eq( app_id, "LAUNCHER" );

    // RIDDIM owns vertical swipes for the workstation. PULSE and Escape
    // have already taken precedence; explicit host HOME is not an event.
    const bool app_owns_vertical = str_eq( app_id, "RIDDIM" );
    const int action = key ? state->service_registry.get_int( key, fallback ) : 0;

    switch ( silk_route( event.type, at_home, action, app_owns_vertical,
        silk_vertical_edge( event, state->graphics.height() ) ) ) {
    case SilkRoute::Home:
        return launch( os, "LAUNCHER" ) ? Result::Handled : Result::Ignored;
    case SilkRoute::Pulse:
        if ( text_editing() ) dispatch( os, { Type::TextCancel } );
        set_quick_actions_open( os, silk, true );
        return Result::Handled;
    case SilkRoute::ActiveApp:
        break;
    }

    if ( silk.launcher_departure ) return Result::Handled;

    PocketOSApp& app = state->apps[state->current_app];
    PocketOSAppContext context( &os, app.id );

    if ( app.event && app.event( context, event ) ) {
        os.invalidate();
        return Result::Handled;
    }

    return Result::Ignored;
}

void Silk::update( PocketOS& os ) {
    auto* state = S( &os );
    sample_shell_motion( os, state_ );

    if ( previous_hardware_keyboard_ != state->hw.hardware_keyboard ) {
        previous_hardware_keyboard_ = state->hw.hardware_keyboard;
        keyboard_.reset( !text_field_.value()[0] );
        os.invalidate();
    }

    const bool document_focus = native_document( state ) && !text_editing() &&
        !state_.quick_actions_open && !state_.pulse_slide.moving() && !state_.launcher_departure;

    if ( native_document( state ) && !text_editing() ) {
        state->hw.field_text_focus = document_focus;
        state->hw.document_text_focus = document_focus;
    }

    const unsigned text_count = state->hw.text_key_count < 32 ? state->hw.text_key_count : 32;
    state->hw.text_key_count = 0;

    for ( unsigned i = 0; i < text_count && ( text_editing() || document_focus ); ++i ) {
        PocketOSEvent e{};
        const auto key = state->hw.text_keys[i];

        if ( key >= 32 && key <= 126 ) {
            e.type = PocketOSEventType::TextInsert;
            e.character = key;
        } else if ( key == TextKeyErase )
            e.type = PocketOSEventType::TextErase;
        else if ( key == TextKeySubmit )
            e.type = PocketOSEventType::TextSubmit;
        else if ( key == TextKeyCancel )
            e.type = PocketOSEventType::TextCancel;
        else if ( key == TextKeyLeft )
            e.type = PocketOSEventType::KeyLeft;
        else if ( key == TextKeyRight )
            e.type = PocketOSEventType::KeyRight;
        else if ( key == TextKeyUp && document_focus )
            e.type = PocketOSEventType::KeyUp;
        else if ( key == TextKeyDown && document_focus )
            e.type = PocketOSEventType::KeyDown;
        else
            continue;

        dispatch( os, e );
        if ( e.type == PocketOSEventType::TextCancel ||
            ( e.type == PocketOSEventType::TextSubmit && !document_focus ) )
            break;
    }

    const auto batch = input_.sample(
        state->hw.touching, state->hw.touch_x, state->hw.touch_y, os.clock_millis(), state->boot_active );

    for ( size_t i = 0; i < batch.count; ++i )
        dispatch( os, batch.events[i] );

    const unsigned key_count = state->hw.navigation_count < sizeof( state->hw.navigation_keys )
        ? state->hw.navigation_count
        : sizeof( state->hw.navigation_keys );
    state->hw.navigation_count = 0;

    for ( unsigned i = 0; i < key_count; ++i ) {
        const auto type = static_cast<PocketOSEventType>( state->hw.navigation_keys[i] );
        if ( type < PocketOSEventType::KeyLeft || type > PocketOSEventType::KeyEscape ) continue;

        PocketOSEvent event{};
        event.type = type;

        // Device input has no host-exit consumer.
        dispatch( os, event );
    }

    if ( state->boot_active ) {
        old_left_count_ = state->hw.button_left_count;
        old_right_count_ = state->hw.button_right_count;
        return;
    }

    if ( state->hw.button_left_count != old_left_count_ ) {
        old_left_count_ = state->hw.button_left_count;
        shell_button( os, *this, state_, false );
    }

    if ( state->hw.button_right_count != old_right_count_ ) {
        old_right_count_ = state->hw.button_right_count;
        shell_button( os, *this, state_, true );
    }
}

bool Silk::app_touches( const PocketGUIRect& bounds ) const {
    int x = 0, y = 0;
    return !transition_touch_ && !state_.quick_actions_open && !state_.pulse_slide.moving() &&
        !state_.home_reveal && !state_.launcher_departure && input_.tap_pending( x, y ) &&
        bounds.contains( x, y );
}

// Group opacity is shared by the same launcher grid in either direction.
static void fade_launcher( PocketOS& os, uint32_t progress ) {
    if ( progress > 0 && progress < motion_one )
        S( &os )->graphics.fade_to( os.theme_color( ThemeBackgroundLow ),
            static_cast<uint8_t>( ( ( motion_one - progress ) * 255u + 512u ) / motion_one ) );
}

bool Silk::render_before_app( PocketOS& os ) {
    if ( !state_.home_reveal && !state_.launcher_departure ) {
        if ( pulse_covers( state_ ) ) S( &os )->graphics.cover();
        return false;
    }

    sample_shell_motion( os, state_ );

    if ( state_.launcher_departure ) {
        const auto elapsed = os.clock_millis() - state_.launch_started_ms;
        if ( elapsed >= launch_flight_ms + launch_empty_ms ) return false;

        const auto progress = launch_icon_progress( elapsed );
        if ( progress == motion_one ) return true; // exact last visible launcher frame

        auto* core = S( &os );
        auto& launcher = core->apps[state_.launcher_source];

        // Its own page/focus and private memory survive the lifecycle switch.
        // The destination is already the logical app; do not activate it again.
        PocketOSAppContext context( &os, launcher.id );

        if ( launcher.update ) launcher.update( context );
        fade_launcher( os, progress );
        render_title_bar( os, state_, state_.launcher_source );
        return true;
    }

    if ( !state_.home_reveal ) return false;

    const uint32_t elapsed = os.clock_millis() - state_.home_started_ms;
    if ( elapsed >= home_slide_ms ) return false;

    auto& graphics = S( &os )->graphics;
    const int offset = home_slide_offset( graphics.height(), elapsed );

    // Incremental translation gives exactly the same pixels as translating
    // the original frame, without retaining an extra full-size framebuffer.
    if ( offset > state_.home_offset ) {
        graphics.slide_up( offset - state_.home_offset, os.theme_color( ThemeBackgroundLow ) );
        state_.home_offset = offset;
    }

    return true;
}

uint32_t Silk::home_icon_progress( PocketOS& os ) const {
    if ( os.animations_enabled() ) {
        if ( state_.launcher_departure )
            return launch_icon_progress( os.clock_millis() - state_.launch_started_ms );
        if ( state_.home_reveal )
            return pocketos::home_icon_progress( os.clock_millis() - state_.home_started_ms );
    }
    return motion_one;
}

void Silk::render( PocketOS& os ) {
    auto& silk = state_;
    auto* state = S( &os );

    sample_shell_motion( os, silk );

    const int h = state->graphics.height();
    const int pulse_visible = motion_pixels( h, silk.pulse_slide.position() );
    const bool controls_visible = silk.quick_actions_open || pulse_visible > 0;
    const int w = state->graphics.width();
    const bool launcher = state->app_count && str_eq( state->apps[state->current_app].id, "LAUNCHER" );
    const int bar_height = ( launcher ? launcher_display_tokens( w, h ) : display_tokens( w, h ) ).titlebar;

    // Fade the moving launcher grid onto its own background. The title
    // bar and shell overlays are not part of this icon-only fade.
    if ( silk.home_reveal ) fade_launcher( os, home_icon_progress( os ) );
    if ( pulse_visible < bar_height ) render_title_bar( os, silk, state->current_app );
    render_console_overlay( os );

    if ( silk.app_reveal ) {
        const int remaining =
            h - motion_pixels( h, smoothstep_q10( os.clock_millis() - silk.app_started_ms, app_reveal_ms ) );
        render_app_reveal( os, remaining );
    } else if ( !silk.home_reveal && !silk.launcher_departure && silk.app_transition < 0.999f &&
        !controls_visible ) {
        state->graphics.fade_to( os.theme_color( ThemeBackgroundLow ),
            static_cast<uint8_t>( ( 1.0f - silk.app_transition ) * 255.0f ) );
    }

    if ( state->graphics.covered() ) {
        state->graphics.uncover();
        // The hidden app itself may have closed PULSE, by launching an app.
        if ( !pulse_covers( silk ) ) state->graphics.clear( os.theme_color( ThemeBackgroundLow ) );
    }

    const auto pages = sample_pulse_pages( os, silk );

    if ( pulse_visible > 0 ) {
        if ( pages.active() ) {
            render_quick_actions( os, silk, pages.source, pulse_visible - h, pages.source_x );
            render_quick_actions( os, silk, silk.quick_actions_page, pulse_visible - h, pages.target_x );
        } else
            render_quick_actions( os, silk, silk.quick_actions_page, pulse_visible - h );
    }

    if ( silk.control_feedback < 0.999f && silk.quick_actions_open && !silk.pulse_slide.moving() &&
        !pages.active() ) {
        const int radius = 10 + static_cast<int>( silk.control_feedback * 28.0f );
        const uint16_t feedback = mix565( os.theme_color( ThemeAccentHigh ),
            os.theme_color( ThemeBackgroundLow ), static_cast<uint8_t>( silk.control_feedback * 255.0f ) );

        state->graphics.circle( silk.feedback_x, silk.feedback_y, radius, feedback );
    }

    if ( text_editing() && !controls_visible ) {
        PocketOSAppContext keyboard_context( &os, "SILK" );
        if ( onscreen_keyboard( os ) )
            keyboard_.render( keyboard_context, keyboard_bounds( os ), text_field_ );
        else
            text_field_.render( keyboard_context );
    }

    if ( silk.theme_reveal ) render_theme_reveal( os, silk );
    advance_notification( os );

    if ( silk.alert_active ) {
        PocketOSAppContext context( &os, "SILK" );
        toast_.render( context,
            PocketGUIToast::screen_bounds( context.width(), context.height(), controls_visible ),
            silk.alert_message, silk.alert_accent, os.clock_millis() - silk.alert_start,
            silk.alert_duration );
        os.invalidate();
    }
#ifdef POCKETOS_RAITH_LINUX
    if ( state->host_perf_visible ) {
        auto& g = state->graphics;
        char line[96];

        if ( state->host_cpu_percent >= 0 )
            snprintf( line, sizeof( line ), "FPS %.1f  CPU %.1f%%", state->fps, state->host_cpu_percent );
        else
            snprintf( line, sizeof( line ), "FPS %.1f  CPU --", state->fps );

        const auto size = PocketOSTextSize::Small;
        const int h = g.text_height( size ) + 4;
        const int w = g.width() < 350 ? g.width() - 8 : 342;

        g.round_rect( 4, 56, w, 2 * h + 8, 6, rgb565( 17, 21, 24 ), true );
        g.text( 10, 60, size, 0xffff, line );

        if ( state->host_rss_kib )
            snprintf( line, sizeof( line ), "RAM %.1f MiB (RSS)", state->host_rss_kib / 1024.0 );
        else
            snprintf( line, sizeof( line ), "RAM -- (RSS)" );

        g.text( 10, 60 + h, size, 0xffff, line );
    }
#endif
    // A real, complete app frame is drawn normally before translating it
    // down into view from above. Reuse the exact HOME RGB565 compositor:
    // offscreen distance decreases to zero, so no frame copy is retained.
    if ( silk.launcher_departure )
        state->graphics.slide_up( launch_slide_offset( h, os.clock_millis() - silk.launch_started_ms ),
            os.theme_color( ThemeBackgroundLow ) );
}

void Silk::begin_page_slide( PocketOS& os, int from, int to, int source_focus, int direction, int total ) {
    auto& graphics = S( &os )->graphics;
    page_slide_.start( os.clock_millis(), os.animations_enabled(), graphics.width(), graphics.height(), total,
        from, to, source_focus, direction );
    os.invalidate();
}

PocketOSPageSlide Silk::page_slide( PocketOS& os, int destination, int total ) {
    auto& graphics = S( &os )->graphics;
    return page_slide_.sample(
        os.clock_millis(), os.animations_enabled(), graphics.width(), graphics.height(), total, destination );
}

void Silk::begin_transition( PocketOS& os ) {
    state_.home_reveal = state_.launcher_departure = false;
    state_.app_reveal = false;
    state_.app_transition = 0.0f;
    animate( os, &state_.app_transition, 1.0f, 220 );
}

void Silk::begin_theme_transition( PocketOS& os, uint16_t old_background, bool to_dark ) {
    if ( state_.home_reveal || state_.launcher_departure ) {
        state_.home_reveal = state_.launcher_departure = false;
        animate( os, &state_.app_transition, 1.0f, 0 );
    }

    state_.theme_reveal = os.animations_enabled() && !S( &os )->boot_active;
    state_.theme_previous_bg = old_background;
    state_.theme_to_dark = to_dark;
    state_.theme_started_ms = os.clock_millis();
    animate( os, &state_.control_feedback, 1.0f, 0 );
    os.invalidate();
}

void Silk::finish_motion( PocketOS& os ) {
    // All Silk-owned effects stop synchronously, including reversible pages.
    page_slide_.cancel();
    state_.pulse_pages.cancel();
    state_.pulse_slide.sample( os.clock_millis(), false );
    state_.quick_actions_progress = float( state_.pulse_slide.position() ) / motion_one;
    state_.home_reveal = state_.launcher_departure = state_.app_reveal = state_.theme_reveal = false;
    animate( os, &state_.app_transition, 1.0f, 0 );
    animate( os, &state_.control_feedback, 1.0f, 0 );
}

void Silk::start_notification( PocketOS& os, const QueuedNotification& item ) {
    str_copy( state_.alert_source, sizeof( state_.alert_source ), item.source );
    str_copy( state_.alert_title, sizeof( state_.alert_title ), item.title );
    str_copy( state_.alert_message, sizeof( state_.alert_message ), item.message );
    state_.alert_start = os.clock_millis();
    state_.alert_duration = item.duration;
    state_.alert_accent = item.accent;
    state_.alert_active = true;
    os.invalidate();
}

void Silk::advance_notification( PocketOS& os ) {
    if ( state_.alert_active && os.clock_millis() - state_.alert_start < state_.alert_duration ) return;
    if ( state_.alert_pending ) {
        // Start the next display interval now, not at the previous deadline:
        // a slow frame must not consume the next notification's display time.
        start_notification( os, notifications_[notification_head_] );
        notification_head_ = ( notification_head_ + 1 ) % notification_capacity;
        --state_.alert_pending;
    } else if ( state_.alert_active ) {
        state_.alert_active = false;
        os.invalidate();
    }
}

SilkDispatchResult Silk::enqueue_notification( PocketOS& os, const SilkNotification& request ) {
    if ( state_.alert_active && state_.alert_pending == notification_capacity ) {
        // Drop the newest request; never overwrite a visible or queued toast.
        if ( state_.alert_dropped != UINT32_MAX ) ++state_.alert_dropped;
        return SilkDispatchResult::Ignored;
    }

    QueuedNotification item{};
    str_copy( item.source, sizeof( item.source ), request.source );
    str_copy( item.title, sizeof( item.title ), request.title );
    str_copy( item.message, sizeof( item.message ), request.message );
    item.duration = request.duration ? request.duration : 1;
    item.accent = request.accent ? request.accent : os.theme_color( ThemeAccentHigh );

    if ( !state_.alert_active ) {
        start_notification( os, item );
    } else {
        const auto tail = ( notification_head_ + state_.alert_pending ) % notification_capacity;
        notifications_[tail] = item;
        ++state_.alert_pending;
    }

    return SilkDispatchResult::Handled;
}

// Existing internal platform/acceptance entry points use the same instance.
void update_shell( PocketOS& os ) {
    S( &os )->silk.update( os );
}

SilkDispatchResult dispatch_shell_event( PocketOS& os, const PocketOSEvent& event ) {
    return S( &os )->silk.dispatch( os, event );
}

void render_shell_overlay( PocketOS& os ) {
    S( &os )->silk.render( os );
}

bool shell_launch_app( PocketOS& os, const char* id ) {
    return S( &os )->silk.launch( os, id );
}

bool shell_escape( PocketOS& os ) {
    return S( &os )->silk.escape( os );
}

void shell_host_home( PocketOS& os ) {
    S( &os )->silk.home( os );
}

void shell_toggle_pulse( PocketOS& os ) {
    S( &os )->silk.toggle_pulse( os );
}

} // namespace pocketos
