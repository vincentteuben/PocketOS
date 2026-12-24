//
//   ####  ###  ####  #####
//  #     #   # #   # #
//  #     #   # ####  ####
//  #     #   # #  #  #
//   ####  ###  #   # #####
//
//  PocketOS - core - animation
//

// Includes
#include "pocketos/internal.h"

namespace pocketos {

void animate( PocketOS& os, float* property, float target, uint32_t duration_ms, uint32_t delay_ms ) {
    if ( !property ) return;

    auto* state = S( &os );

    if ( duration_ms == 0 || !state->animations ) {
        for ( auto& animation : state->animation_slots ) {
            if ( animation.active && animation.property == property ) {
                animation.active = false;
                animation.property = nullptr;
            }
        }

        *property = target;
        os.invalidate();
        return;
    }

    Animation* slot = nullptr;

    for ( auto& animation : state->animation_slots ) {
        if ( animation.active && animation.property == property ) {
            slot = &animation;
            break;
        }
        if ( !slot && !animation.active ) slot = &animation;
    }

    if ( !slot ) {
        *property = target;
        os.invalidate();
        return;
    }

    slot->property = property;
    slot->from = *property;
    slot->to = target;
    slot->starts_ms = os.clock_millis() + delay_ms;
    slot->duration_ms = duration_ms ? duration_ms : 1;
    slot->active = true;
    os.invalidate();
}

void update_animations( PocketOS& os ) {
    auto* state = S( &os );
    const uint32_t now = os.clock_millis();

    for ( auto& animation : state->animation_slots ) {
        if ( !animation.active || !animation.property ) continue;

        // Disabling motion must settle even delayed or previously active slots.
        if ( !state->animations ) {
            *animation.property = animation.to;
            animation.active = false;
            animation.property = nullptr;
            os.invalidate();
            continue;
        }

        if ( static_cast<int32_t>( now - animation.starts_ms ) < 0 ) continue;

        const uint32_t elapsed = now - animation.starts_ms;
        float progress = elapsed / static_cast<float>( animation.duration_ms );

        if ( progress >= 1.0f ) progress = 1.0f;
        *animation.property = animation.from + ( animation.to - animation.from ) * progress;
        os.invalidate();
        if ( progress >= 1.0f ) animation.active = false;
    }
}

} // namespace pocketos


void PocketOS::app_animate( float* property, float target, uint32_t duration_ms, uint32_t delay_ms ) {
    pocketos::animate( *this, property, target, duration_ms, delay_ms );
}

bool PocketOS::app_launch( const char* app_id ) {
    return pocketos::shell_launch_app( *this, app_id );
}

void PocketOS::app_restart() {
    if ( platform_.restart ) platform_.restart( platform_.user );
}
