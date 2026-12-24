#include "pocketos/internal.h"

namespace pocketos {

static void publish_video_telemetry(DriverContext& c) {
    auto* s = S(c.os());
    c.push("fps", PocketOSValue::real(s->fps));
    c.push("frame_ms", PocketOSValue::real(s->video_frame_ms));
}

bool driver_video_init(DriverContext& c) {
    size_t capacity = 0;
    uint16_t* framebuffer = c.platform().video_framebuffer
        ? c.platform().video_framebuffer(c.platform().user, &capacity)
        : nullptr;
    auto* s = S(c.os());
    s->graphics.attach(framebuffer, capacity,
                       c.platform().video_width, c.platform().video_height);
    const bool ready = s->graphics.ready();
    c.hw().video_ready = ready;
    c.push("ready", PocketOSValue::boolean(ready));
    c.push("width", PocketOSValue::integer(c.platform().video_width));
    c.push("height", PocketOSValue::integer(c.platform().video_height));
    c.push("format", PocketOSValue::integer(
        static_cast<int>(c.platform().video_format)));
    c.push("brightness", PocketOSValue::integer(s->display_brightness));
    c.push("orientation", PocketOSValue::integer(s->display_orientation));
    publish_video_telemetry(c);
    return ready;
}

void driver_video_update(DriverContext& c) {
    auto* s = S(c.os());
    const int brightness = clamp_int(
        c.own_int("brightness", s->display_brightness), 5, 100);
    if (brightness != s->display_brightness) {
        s->display_brightness = brightness;
        if (c.platform().video_brightness) {
            c.platform().video_brightness(c.platform().user, brightness);
        }
    }
    const int orientation = c.own_int("orientation", s->display_orientation);
    if ((orientation == 0 || orientation == 90 || orientation == 180 ||
         orientation == 270) && orientation != s->display_orientation) {
        s->display_orientation = orientation;
        const bool landscape = orientation == 90 || orientation == 270;
        const bool currently_landscape = c.platform().video_width >
                                         c.platform().video_height;
        // A page-flipping provider may switch to a logical work buffer
        // even for a 180-degree change (same dimensions). Preserve first.
        const bool switch_page=c.platform().video_unpreserved_pages;
        if(switch_page){
            (void)s->graphics.pixels();
            if(c.platform().video_orientation)c.platform().video_orientation(c.platform().user,orientation);
        }
        if (landscape != currently_landscape) {
            const uint16_t old_width = c.platform().video_width;
            c.platform().video_width = c.platform().video_height;
            c.platform().video_height = old_width;
            size_t capacity = 0;
            uint16_t* framebuffer = c.platform().video_framebuffer
                ? c.platform().video_framebuffer(c.platform().user, &capacity)
                : nullptr;
            s->graphics.attach(framebuffer, capacity, c.platform().video_width,
                               c.platform().video_height);
            c.push("width", PocketOSValue::integer(c.platform().video_width));
            c.push("height", PocketOSValue::integer(c.platform().video_height));
            c.os()->invalidate();
        }
        if(switch_page&&landscape==currently_landscape){
            size_t cap=0;
            uint16_t* next=c.platform().video_framebuffer?c.platform().video_framebuffer(c.platform().user,&cap):nullptr;
            if(next)s->graphics.attach(next,cap,c.platform().video_width,c.platform().video_height);
            c.os()->invalidate();
        }
        if (!switch_page && c.platform().video_orientation) {
            c.platform().video_orientation(c.platform().user, orientation);
            c.os()->invalidate();
        }
    }
    c.push("ready", PocketOSValue::boolean(c.hw().video_ready));
    c.push("brightness", PocketOSValue::integer(s->display_brightness));
    c.push("orientation", PocketOSValue::integer(s->display_orientation));
    c.push("blit_us", PocketOSValue::integer((int)c.hw().video_blit_us));
    c.push("bytes", PocketOSValue::integer((int)c.hw().video_bytes_last));
    c.push("regions", PocketOSValue::integer((int)c.hw().video_regions_last));
    publish_video_telemetry(c);
}

bool driver_video_present(PocketOS& os) {
    PocketOS::State* s = S(&os);
    s->render_profiler.present={};
    if (!s->hw.video_ready || !P(&os).video_blit_rgb565) return false;
    const DamageRect damage = s->graphics.damage();
    if (!damage.valid) {
        s->hw.video_blit_us=0;s->hw.video_bytes_last=0;s->hw.video_regions_last=0;
        auto& p=s->render_profiler.present;
        p.valid_mask=PocketOSPresentProfile::Rotate|PocketOSPresentProfile::Copy|PocketOSPresentProfile::Submit|
                     PocketOSPresentProfile::Fence|PocketOSPresentProfile::Diff|PocketOSPresentProfile::Shadow;
        p.rotate_path=0;p.changed_permille=0;p.rotated_permille=0;p.skipped=true;
        return false;
    }

    const uint32_t start_us = P(&os).micros
        ? P(&os).micros(P(&os).user)
        : 0;
    const uint16_t* frame=s->graphics.present_pixels();
    P(&os).video_blit_rgb565(
        P(&os).user, damage.x, damage.y, damage.w, damage.h,
        frame + (size_t)damage.y * s->graphics.stride() + damage.x,
        s->graphics.stride());
    bool presented=true;
    if(P(&os).video_present_profile){
        PocketOSPresentProfile details{};
        const bool measured=P(&os).video_present_profile(P(&os).user,&details);
        if(measured)s->render_profiler.present=details;
        presented=measured&&!details.skipped;
    }
    // A zero-copy page-flipping platform can expose a different writable
    // framebuffer after presentation. Single-buffer platforms return the
    // same address and take this branch only for the pointer comparison.
    if (P(&os).video_framebuffer) {
        size_t capacity = 0;
        uint16_t* next = P(&os).video_framebuffer(P(&os).user, &capacity);
        if (next && next != frame) {
            if(P(&os).video_unpreserved_pages)s->graphics.attach_next(next,capacity);
            else s->graphics.attach(next, capacity,
                                    P(&os).video_width, P(&os).video_height);
        }
    }
    const uint32_t end_us = P(&os).micros
        ? P(&os).micros(P(&os).user)
        : start_us;
    s->hw.video_blit_us = end_us - start_us;
    s->hw.video_bytes_last = presented?(uint32_t)damage.w * damage.h * 2u:0;
    s->hw.video_regions_last = presented?1:0;
    return presented;
}

void driver_video_frame_complete(PocketOS& os, uint32_t now_ms, bool presented) {
    auto* s = S(&os);
    const uint32_t present_us = P(&os).micros
        ? P(&os).micros(P(&os).user)
        : now_ms * 1000u;

    if(presented){
        if (s->video_frame_seen) s->video_frame_ms=(present_us-s->video_last_present_us)/1000.0f;
        s->video_frame_seen=true;s->video_last_present_us=present_us;++s->frame_count;
    }
    const bool epoch_expired=now_ms-s->fps_epoch_ms>=1000;
    if(epoch_expired) {
        const uint32_t elapsed_ms = now_ms - s->fps_epoch_ms;
        s->fps = elapsed_ms
            ? s->frame_count * 1000.0f / elapsed_ms
            : 0.0f;
        s->frame_count = 0;
        s->fps_epoch_ms = now_ms;
        core_log(os, LogLevel::Debug, "VIDEO",
                 "fps %.1f frame %.1fms", s->fps, s->video_frame_ms);
#if defined(POCKETOS_VIDEO_PROFILE_DRAW) && POCKETOS_VIDEO_PROFILE_DRAW
        core_log(os, LogLevel::Debug, "VIDEO",
                 "draw_us %lu", static_cast<unsigned long>(s->draw_us));
        core_log(os, LogLevel::Debug, "VIDEO",
                 "blit_us %lu", static_cast<unsigned long>(s->hw.video_blit_us));
#endif
    }

    if(presented||epoch_expired){
        DriverContext context(&os, "VIDEO");
        publish_video_telemetry(context);
    }
}

} // namespace pocketos
