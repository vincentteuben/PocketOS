//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - knob model
//

#pragma once
#if defined( POCKET_OS_FREESTANDING )
// Includes
#include "pocketos/freestanding_runtime.h"
#else
#include <math.h>
#endif

namespace pocketos {
enum class KnobMapping { Linear, Logarithmic };

// A normalized rotary position with an optional numeric domain. The default
// is the original continuous 0..1 control, including its tap/drag semantics.
class PocketGUIKnobModel {
public:

    float value() const { return value_; }

    float domain_value() const { return configured_ ? domain_ : value_; }

    // Reject invalid ranges without changing position, default or gesture.
    // Quantization is in domain units, anchored to minimum; both endpoints
    // are always selectable, including a partial final step.
    bool configure(
        float minimum, float maximum, float step, float initial, KnobMapping mapping = KnobMapping::Linear ) {
        const float span = maximum - minimum;

        if ( !finite( minimum ) || !finite( maximum ) || !finite( span ) || span <= 0 || !finite( step ) ||
            step < 0 || step > span || !finite( initial ) || initial < minimum || initial > maximum ||
            ( step > 0 &&
                ( span / step > 1000000 || minimum + step <= minimum || maximum - step >= maximum ) ) )
            return false;

        float log_min = 0, log_span = 0;

        if ( mapping == KnobMapping::Logarithmic ) {
            if ( minimum <= 0 ) return false;
            log_min = logf( minimum );
            log_span = logf( maximum ) - log_min;
            if ( !finite( log_span ) || log_span <= 0 ) return false;
        } else if ( mapping != KnobMapping::Linear )
            return false;

        minimum_ = minimum;
        maximum_ = maximum;
        step_ = step;
        mapping_ = mapping;
        log_min_ = log_min;
        log_span_ = log_span;
        configured_ = true;
        end();
        set_domain( initial );
        default_ = domain_;
        return true;
    }

    void set( float value ) {
        value = !( value >= 0 ) ? 0 : value > 1 ? 1 : value;

        if ( !configured_ ) {
            value_ = value;
            return;
        }

        if ( value == 0 ) {
            set_domain( minimum_ );
            return;
        }

        if ( value == 1 ) {
            set_domain( maximum_ );
            return;
        }

        set_domain( mapping_ == KnobMapping::Logarithmic ? expf( log_min_ + value * log_span_ )
                                                         : minimum_ + value * ( maximum_ - minimum_ ) );
    }

    void set_domain( float value ) {
        if ( !configured_ ) {
            set( value );
            return;
        }

        if ( !finite( value ) ) return;

        if ( value <= minimum_ )
            value = minimum_;
        else if ( value >= maximum_ )
            value = maximum_;
        else if ( step_ > 0 ) {
            value = minimum_ + roundf( ( value - minimum_ ) / step_ ) * step_;
            if ( value < minimum_ ) value = minimum_;
            if ( value > maximum_ ) value = maximum_;
        }

        domain_ = value;

        if ( value == minimum_ )
            value_ = 0;
        else if ( value == maximum_ )
            value_ = 1;
        else
            value_ = mapping_ == KnobMapping::Logarithmic ? ( logf( value ) - log_min_ ) / log_span_
                                                          : ( value - minimum_ ) / ( maximum_ - minimum_ );
    }

    void reset() {
        end();
        set_domain( default_ );
    }

    void adjust( int direction ) {
        end();
        if ( !direction ) return;

        if ( configured_ && step_ > 0 ) {
            if ( direction < 0 && domain_ == maximum_ ) {
                const float last = minimum_ + floorf( ( maximum_ - minimum_ ) / step_ ) * step_;
                set_domain( last < maximum_ ? last : maximum_ - step_ );
            } else {
                set_domain( domain_ + ( direction > 0 ? step_ : -step_ ) );
            }
        } else
            set( value_ + ( direction > 0 ? 0.1f : -0.1f ) );
    }

    void begin( int x ) {
        dragging_ = true;
        start_x_ = x;
        start_ = value_;
    }

    bool dragging() const { return dragging_; }

    void drag( int x ) {
        if ( dragging_ ) set( start_ + ( float( x ) - float( start_x_ ) ) / 100.0f );
    }

    void end() { dragging_ = false; }

    void tap() {
        if ( configured_ && step_ > 0 ) {
            if ( domain_ == maximum_ )
                set_domain( minimum_ );
            else
                adjust( 1 );
        } else
            set( value_ >= 0.999f ? 0 : value_ + 0.1f );
    }

    // SILK emits Tap before DragEnd even on a stationary touch. End the
    // gesture here so DragEnd cannot undo the increment. A moved short
    // gesture remains a fine drag instead of adding a second increment.
    void tap_at( int x ) {
        if ( dragging_ ) {
            const float distance = float( x ) - float( start_x_ );

            if ( distance >= 2 || distance <= -2 ) {
                drag( x );
                end();
                return;
            }

            end();
        }
        tap();
    }

private:

    static bool finite( float v ) { return __builtin_isfinite( v ); }

    float value_ = 0, start_ = 0;
    int start_x_ = 0;
    bool dragging_ = false;
    bool configured_ = false;
    KnobMapping mapping_ = KnobMapping::Linear;
    float minimum_ = 0, maximum_ = 1, step_ = 0, default_ = 0, domain_ = 0, log_min_ = 0, log_span_ = 0;
};
}
