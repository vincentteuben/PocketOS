//
//   #### ##### #     #   #
//  #       #   #     #  #
//   ###    #   #     ###
//      #   #   #     #  #
//  ####  ##### ##### #   #
//
//  PocketOS - silk
//

#pragma once

// Includes
#include <stdint.h>
#include "silk/silk_input.h"
#include "silk/page_slide.h"
#include "pocketos/keyboard.h"

class PocketOS;

namespace pocketos {

// Borrowed only for the synchronous Notification dispatch call. Silk copies
// strings before returning; this payload must never enter a raw input queue.
struct SilkNotification {
    const char* source;
    const char* title;
    const char* message;
    uint32_t duration;
    uint16_t accent;
};

// Internal, per-instance shell state. Read-only inspection is available to
// the core's acceptance/diagnostic adapters; all writes belong to Silk.
struct SilkState {
    float app_transition = 1.0f;
    float quick_actions_progress = 0.0f;
    OverlaySlide pulse_slide{};
    PageSlide pulse_pages{};
    bool app_reveal = false, theme_reveal = false;
    uint32_t app_started_ms = 0, theme_started_ms = 0;
    uint16_t theme_previous_bg = 0;
    bool theme_to_dark = false;
    bool home_reveal = false, launcher_departure = false;
    uint32_t launch_started_ms = 0;
    int launcher_source = 0;
    uint32_t home_started_ms = 0;
    int home_offset = 0, home_width = 0, home_height = 0, home_orientation = 0;
    float control_feedback = 1.0f;
    int feedback_x = 0, feedback_y = 0;
    bool quick_actions_open = false;
    int quick_actions_page = 0;
    bool title_bar_on = true;
    bool silk_enabled = true;
    char alert_source[12] = {}, alert_title[32] = {}, alert_message[64] = {};
    uint32_t alert_start = 0, alert_duration = 0;
    uint16_t alert_accent = 0;
    bool alert_active = false;
    uint8_t alert_pending = 0;
    uint32_t alert_dropped = 0;
};

// Only the host adapter may act on ExitHost; dispatch never shuts down PocketOS.
enum class SilkDispatchResult : uint8_t { Ignored, Handled, ExitHost };

// One Silk per PocketOS. No allocation; animation properties remain at
// stable addresses for the Core animation scheduler. The PocketOS reference
// is still the host adapter; pure input policy has no Core dependency.
class Silk final {
public:

    explicit Silk( bool title_bar_on = true, bool enabled = true ) {
        state_.title_bar_on = title_bar_on;
        state_.silk_enabled = enabled;
    }

    Silk( const Silk& ) = delete;

    Silk& operator=( const Silk& ) = delete;

    void update( PocketOS& os );
    SilkDispatchResult dispatch(
        PocketOS& os, const PocketOSEvent& event, const SilkNotification* notification = nullptr );
    static constexpr uint8_t notification_capacity = 8; // waiting, plus the active toast
    // Before the active app draws: present the outgoing HOME or launcher phase,
    // or cover the canvas when PULSE will hide everything the app draws.
    bool render_before_app( PocketOS& os );
    uint32_t home_icon_progress( PocketOS& os ) const;
    void render( PocketOS& os );
    bool launch( PocketOS& os, const char* app_id );
    bool escape( PocketOS& os );
    void home( PocketOS& os );
    void toggle_pulse( PocketOS& os );
    void begin_transition( PocketOS& os );
    void begin_theme_transition( PocketOS& os, uint16_t old_background, bool to_dark );
    void finish_motion( PocketOS& os );
    void begin_page_slide( PocketOS& os, int from, int to, int source_focus, int direction, int total );
    PocketOSPageSlide page_slide( PocketOS& os, int destination, int total );

    void cancel_page_slide() { page_slide_.cancel(); }

    // Read-only observation of structural shell transitions after a guest frame.
    // Continuous app motion, control feedback and notifications are not a gate.
    bool transition_active() const {
        return state_.home_reveal || state_.launcher_departure || state_.app_reveal || state_.theme_reveal ||
            state_.app_transition < 0.999f || state_.pulse_slide.moving() || state_.pulse_pages.moving() ||
            page_slide_.moving();
    }

    // A finger rests on this part of the active app, and lifting it now taps
    // there. The same rules as for the Tap itself: not after a drag, not for
    // a touch that belongs to PULSE or to a transition.
    bool app_touches( const PocketGUIRect& bounds ) const;

    const SilkState& view() const { return state_; }

    bool begin_text_edit(
        PocketOS& os, PocketGUIRect bounds, const char* initial, const char* placeholder, size_t capacity );
    void forget_text_edit( PocketOS& os );

    bool text_editing() const { return text_field_.focused(); }

    bool onscreen_keyboard( PocketOS& os ) const;

    const char* text_edit_value() const { return text_field_.value(); }

    PocketGUIRect keyboard_bounds( PocketOS& os ) const;

private:

    struct QueuedNotification {
        char source[12] = {}, title[32] = {}, message[64] = {};
        uint32_t duration = 0;
        uint16_t accent = 0;
    };

    void start_notification( PocketOS& os, const QueuedNotification& item );
    void advance_notification( PocketOS& os );
    SilkDispatchResult enqueue_notification( PocketOS& os, const SilkNotification& request );

    SilkState state_{};
    QueuedNotification notifications_[notification_capacity]{};
    uint8_t notification_head_ = 0;
    PocketGUIToast toast_{};
    SilkInput input_{};
    PageSlide page_slide_{};
    PocketGUITextField text_field_{};
    PocketGUIOnScreenKeyboard keyboard_{};
    bool previous_hardware_keyboard_ = false;
    bool transition_touch_ = false;
    uint32_t old_left_count_ = 0, old_right_count_ = 0;
};

// Internal host/acceptance entry points delegate to the per-OS Silk instance.
// Translate raw platform input into shell/app events and draw shell overlays.
void update_shell( PocketOS& os );
SilkDispatchResult dispatch_shell_event( PocketOS& os, const PocketOSEvent& event );
void render_shell_overlay( PocketOS& os );
bool shell_launch_app( PocketOS& os, const char* app_id );
// Host Escape: true requests a normal simulator exit.
bool shell_escape( PocketOS& os );
void shell_host_home( PocketOS& os );
void shell_toggle_pulse( PocketOS& os );

} // namespace pocketos
