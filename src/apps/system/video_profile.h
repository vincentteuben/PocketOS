#pragma once
#include <stdint.h>
#if defined(POCKET_OS_FREESTANDING)
#include "pocketos/freestanding_runtime.h"
#else
#include <stdio.h>
#endif
#include "apps/system/layout.h"

namespace pocketos_system {

// System displays a 6 s history, refreshed four times a second. Use tenths of
// milliseconds so a 260 ms frame is not clipped to the old fixed 40 ms axis.
struct VideoHistory {
    static constexpr int length = 24;
    static constexpr uint32_t minimum_scale = 400;
    uint32_t samples[length] = {};
    uint32_t last_ms = 0;
    uint32_t fps = 0;
    uint8_t head = 0;
    bool started = false;

    static uint32_t tenths(float value) {
        if (!(value > 0.0f)) return 0; // includes NaN / negative telemetry
        // Explicit finite conversion bound (more than a day per frame).
        if (value >= 100000000.0f) return 1000000000u;
        return static_cast<uint32_t>(value * 10.0f + 0.5f);
    }

    bool sample(uint32_t now, float frames_per_second, float frame_ms) {
        if (started && now - last_ms < 250u) return false;
        started = true;
        last_ms = now;
        fps = tenths(frames_per_second);
        samples[head] = tenths(frame_ms);
        head = static_cast<uint8_t>((head + 1) % length);
        return true;
    }

    uint32_t at(int index) const { return samples[(head + index) % length]; }
    uint32_t latest() const { return at(length - 1); }

    uint32_t scale() const {
        uint32_t peak = 0;
        for (auto sample : samples) if (sample > peak) peak = sample;
        uint32_t top = minimum_scale;
        while (top < peak) top *= 2u; // bound above ensures no overflow
        return top;
    }

    int offset(int index, int span, uint32_t top) const {
        if (span <= 0 || !top) return 0;
        const uint32_t sample = at(index);
        return static_cast<int>(uint64_t(sample < top ? sample : top) *
                                static_cast<unsigned>(span) / top);
    }
};

enum class VideoView : uint8_t { Overview, Frame, Loop, Renderer, Present, Workload, Count };

constexpr VideoView next_video_view(VideoView view) {
    return static_cast<VideoView>((static_cast<unsigned>(view)+1u) %
                                  static_cast<unsigned>(VideoView::Count));
}
constexpr int next_profile_mode(int mode, int direction) {
    return (clamp(mode,0,2)+(direction<0?2:1))%3;
}
constexpr Rect profile_source(const Layout& l) { return l.ref(18,42,324,20); }

// Format exact integral microseconds as milliseconds without floating point
// rounding. A supported zero measurement is distinct from unknown/no sample.
inline void timing_value(char* out,size_t size,int32_t us) {
    if(us<0)snprintf(out,size,"--");
    else snprintf(out,size,"%ld.%03ld",(long)(us/1000),(long)(us%1000));
}

inline void workload_value(char* out,size_t size,int row,int32_t value){
    if(value<0)snprintf(out,size,"--");
    else if(row==2||row==3)snprintf(out,size,"%ld.%ld%%",(long)(value/10),(long)(value%10));
    else timing_value(out,size,value);
}

} // namespace pocketos_system
