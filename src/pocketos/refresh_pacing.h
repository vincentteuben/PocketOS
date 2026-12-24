#pragma once
#include <stdint.h>

namespace pocketos {

// ISR supplies a coherent sequence/timestamp pair. All estimation and
// scheduling run on the existing render task, never in the interrupt.
struct RefreshStamp { uint32_t sequence=0, us=0; };
struct RefreshPacing {
    RefreshStamp latest{};
    uint32_t period=0, target=0, inflight=0;
    uint32_t missed_frames=0, missed_refreshes=0, late_starts=0;
    unsigned samples=0, stride=0, rate=0;
    bool seen=false, planned=false, active=false;

    void observe(RefreshStamp stamp) {
        if(!seen){latest=stamp;seen=true;return;}
        const uint32_t ticks=stamp.sequence-latest.sequence;
        if(!ticks)return;
        const uint32_t elapsed=stamp.us-latest.us;
        latest=stamp;
        const uint32_t measured=elapsed/ticks;
        // Reject stale/discontinuous callbacks rather than invent a phase.
        if(ticks>16||measured<8000||measured>40000){
            period=0;samples=0;reset_plan();return;
        }
        if(period&&(measured>period+period/8||measured<period-period/8)){
            period=measured;samples=1;reset_plan();return;
        }
        period=period?(7*period+measured+4)/8:measured;
        if(samples<3)++samples;
    }
    void reset_plan(){planned=false;active=false;stride=0;rate=0;}
    bool ready(uint32_t now) const {
        return samples>=3&&uint32_t(now-latest.us)<=2*period;
    }
    bool deadline(uint32_t now,unsigned hz,uint32_t& start) {
        if(!hz||!ready(now)){reset_plan();return false;}
        // Integer refresh divisions avoid alternating short/long presents.
        // On a 57.8 Hz panel, target 30 yields ~28.9 actual FPS.
        const uint32_t unit=period*hz;
        const unsigned divisor=(1000000u+unit/2)/unit;
        const unsigned chosen=divisor?divisor:1;
        // Keep the divisor stable for a rate until a phase discontinuity
        // resets the plan. Small measured jitter near a rounding boundary
        // must not toggle the divisor and restart the epoch each frame.
        if(!planned||rate!=hz){
            rate=hz;stride=chosen;target=latest.sequence+1;
            planned=true;active=false;
        }
        // If a task blocked across the target, render at the next available
        // refresh, not a burst of outdated frames.
        const int32_t ahead=int32_t(target-latest.sequence);
        if(ahead<=0){
            ++late_starts;
            target=latest.sequence+1;
        }
        start=latest.us+uint32_t(target-latest.sequence-1)*period;
        return true;
    }
    void begin(){
        if(!planned)return;
        inflight=target;active=true;target+=stride;
    }
    bool before_submit(RefreshStamp stamp) const {
        return active&&int32_t(stamp.sequence-(inflight-1))<0;
    }
    void presented(RefreshStamp stamp) {
        if(!active)return;
        const int32_t late=int32_t(stamp.sequence-inflight);
        if(late>0){++missed_frames;missed_refreshes+=uint32_t(late);}
        // Prefer actual fenced phase, including after a missed refresh.
        target=stamp.sequence+stride;active=false;
    }
    void finish_attempt(){active=false;}
};
} // namespace pocketos
