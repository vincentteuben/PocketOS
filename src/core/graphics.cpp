#include "pocketos/internal.h"
#if defined(POCKETOS_RAITH_LINUX)
#include "resources/fonts/clock_outlines.h"
#endif
#include "pocketos/display_profile.h"

namespace {

inline void span_fill(uint16_t* dst, int count, uint16_t color) {
    if (!dst || count <= 0) return;

    // Align once, then write two RGB565 pixels per store. This matters on
    // external RAM targets and is also cheaper for long CPU-rendered spans.
    if (reinterpret_cast<uintptr_t>(dst) & 3u) {
        *dst++ = color;
        --count;
    }
    const uint32_t pair = static_cast<uint32_t>(color) |
                          (static_cast<uint32_t>(color) << 16);
    auto* pairs = reinterpret_cast<uint32_t*>(dst);
    const int pair_count = count >> 1;
    for (int i = 0; i < pair_count; ++i) pairs[i] = pair;
    if (count & 1) dst[pair_count * 2] = color;
}

inline void hline_clipped(uint16_t* pixels, int width, int height,
                          int x0, int x1, int y, uint16_t color) {
    if (!pixels || y < 0 || y >= height) return;
    if (x0 > x1) {
        const int swap = x0;
        x0 = x1;
        x1 = swap;
    }
    if (x1 < 0 || x0 >= width) return;
    if (x0 < 0) x0 = 0;
    if (x1 >= width) x1 = width - 1;
    span_fill(pixels + static_cast<size_t>(y) * width + x0, x1 - x0 + 1, color);
}

inline void vline_clipped(uint16_t* pixels, int width, int height,
                          int x, int y0, int y1, uint16_t color) {
    if (!pixels || x < 0 || x >= width) return;
    if (y0 > y1) {
        const int swap = y0;
        y0 = y1;
        y1 = swap;
    }
    if (y1 < 0 || y0 >= height) return;
    if (y0 < 0) y0 = 0;
    if (y1 >= height) y1 = height - 1;
    uint16_t* dst = pixels + static_cast<size_t>(y0) * width + x;
    for (int y = y0; y <= y1; ++y) {
        *dst = color;
        dst += width;
    }
}

inline void plot_clipped(uint16_t* pixels, int width, int height,
                         int x, int y, uint16_t color) {
    if (!pixels || x < 0 || y < 0 || x >= width || y >= height) return;
    pixels[static_cast<size_t>(y) * width + x] = color;
}

inline uint8_t alpha_from_sample(unsigned sample, int bpp) {
    switch (bpp) {
        case 1: return static_cast<uint8_t>(sample ? 255u : 0u);
        case 2: return static_cast<uint8_t>(sample * 85u);
        case 4: return static_cast<uint8_t>(sample * 17u);
        case 8: return static_cast<uint8_t>(sample);
        default: return 0;
    }
}

// Validate the full packed surface before any sampler can read it.
// Guard bit-index arithmetic too, including on 32-bit embedded targets.
inline bool valid_mask(const PocketOSSurface& surface) {
    const int bpp = static_cast<int>(surface.format);
    if (!surface.data || !surface.width || !surface.height ||
        (bpp != 1 && bpp != 2 && bpp != 4 && bpp != 8)) return false;
    const size_t count = static_cast<size_t>(surface.width) * surface.height;
    if (count > static_cast<size_t>(-1) / static_cast<size_t>(bpp)) return false;
    const size_t bits = count * static_cast<size_t>(bpp);
    const size_t required = bits / 8u + (bits % 8u != 0);
    return surface.data_size >= required;
}

inline uint8_t mask_alpha(const uint8_t* data, int surface_width, int x, int y,
                          int bpp) {
    const size_t bit = (static_cast<size_t>(y) * surface_width + x) *
                       static_cast<size_t>(bpp);
    const uint8_t byte = data[bit >> 3u];
    const int shift = 8 - bpp - static_cast<int>(bit & 7u);
    return alpha_from_sample((byte >> shift) & ((1u << bpp) - 1u), bpp);
}

inline void blend_mask_region(uint16_t* pixels, int target_width, int target_height,
                              const PocketOSSurface& surface,
                              int src_x, int src_y, int src_w, int src_h,
                              int dst_x, int dst_y, int scale,
                              uint16_t color) {
    const int bpp = static_cast<int>(surface.format);
    if (!pixels || scale < 1 || !valid_mask(surface)) return;
    const uint8_t* data = static_cast<const uint8_t*>(surface.data);
    const bool fully_visible = dst_x >= 0 && dst_y >= 0 &&
        dst_x + src_w * scale <= target_width &&
        dst_y + src_h * scale <= target_height;

    if (scale == 1) {
        if (fully_visible) {
            for (int sy = 0; sy < src_h; ++sy) {
                size_t bit = (static_cast<size_t>(src_y + sy) *
                              surface.width + src_x) *
                             static_cast<size_t>(bpp);
                uint16_t* target = pixels +
                    static_cast<size_t>(dst_y + sy) * target_width + dst_x;
                if (bpp == 1) {
                    for (int sx = 0; sx < src_w; ++sx, ++bit) {
                        if (data[bit >> 3u] & (0x80u >> (bit & 7u))) {
                            target[sx] = color;
                        }
                    }
                } else {
                    const unsigned sample_mask = (1u << bpp) - 1u;
                    for (int sx = 0; sx < src_w;
                         ++sx, bit += static_cast<size_t>(bpp)) {
                        const int shift = 8 - bpp -
                            static_cast<int>(bit & 7u);
                        const unsigned sample =
                            (data[bit >> 3u] >> shift) & sample_mask;
                        if (!sample) continue;
                        const uint8_t alpha = alpha_from_sample(sample, bpp);
                        target[sx] = alpha == 255
                            ? color : pocketos::mix565(target[sx], color, alpha);
                    }
                }
            }
            return;
        }
        for (int sy = 0; sy < src_h; ++sy) {
            const int py = dst_y + sy;
            if (py < 0 || py >= target_height) continue;
            size_t bit = (static_cast<size_t>(src_y + sy) * surface.width + src_x) *
                         static_cast<size_t>(bpp);
            uint16_t* row = pixels + static_cast<size_t>(py) * target_width;
            for (int sx = 0; sx < src_w; ++sx, bit += static_cast<size_t>(bpp)) {
                const int px = dst_x + sx;
                if (px < 0 || px >= target_width) continue;
                const uint8_t byte = data[bit >> 3u];
                const int shift = 8 - bpp - static_cast<int>(bit & 7u);
                const uint8_t alpha =
                    alpha_from_sample((byte >> shift) & ((1u << bpp) - 1u), bpp);
                if (alpha == 0) continue;
                uint16_t& target = row[px];
                target = alpha == 255 ? color : pocketos::mix565(target, color, alpha);
            }
        }
        return;
    }

    if (fully_visible) {
        for (int sy = 0; sy < src_h; ++sy) {
            size_t bit = (static_cast<size_t>(src_y + sy) * surface.width +
                          src_x) * static_cast<size_t>(bpp);
            for (int sx = 0; sx < src_w;
                 ++sx, bit += static_cast<size_t>(bpp)) {
                const uint8_t byte = data[bit >> 3u];
                const int shift = 8 - bpp - static_cast<int>(bit & 7u);
                const uint8_t alpha = alpha_from_sample(
                    (byte >> shift) & ((1u << bpp) - 1u), bpp);
                if (alpha == 0) continue;
                const int base_x = dst_x + sx * scale;
                const int base_y = dst_y + sy * scale;
                if (scale == 2 && alpha != 255) {
                    uint16_t* top = pixels +
                        static_cast<size_t>(base_y) * target_width + base_x;
                    uint16_t* bottom = top + target_width;
                    if (top[0] == top[1] && top[0] == bottom[0] &&
                        top[0] == bottom[1]) {
                        const uint16_t blended = pocketos::mix565(
                            top[0], color, alpha);
                        top[0] = blended;
                        top[1] = blended;
                        bottom[0] = blended;
                        bottom[1] = blended;
                    } else {
                        top[0] = pocketos::mix565(top[0], color, alpha);
                        top[1] = pocketos::mix565(top[1], color, alpha);
                        bottom[0] = pocketos::mix565(bottom[0], color, alpha);
                        bottom[1] = pocketos::mix565(bottom[1], color, alpha);
                    }
                    continue;
                }
                for (int yy = 0; yy < scale; ++yy) {
                    uint16_t* target = pixels +
                        static_cast<size_t>(base_y + yy) * target_width + base_x;
                    if (alpha == 255) {
                        span_fill(target, scale, color);
                    } else {
                        for (int xx = 0; xx < scale; ++xx) {
                            target[xx] = pocketos::mix565(
                                target[xx], color, alpha);
                        }
                    }
                }
            }
        }
        return;
    }

    for (int sy = 0; sy < src_h; ++sy) {
        size_t bit = (static_cast<size_t>(src_y + sy) * surface.width + src_x) *
                     static_cast<size_t>(bpp);
        for (int sx = 0; sx < src_w; ++sx, bit += static_cast<size_t>(bpp)) {
            const uint8_t byte = data[bit >> 3u];
            const int shift = 8 - bpp - static_cast<int>(bit & 7u);
            const uint8_t alpha =
                alpha_from_sample((byte >> shift) & ((1u << bpp) - 1u), bpp);
            if (alpha == 0) continue;
            const int base_x = dst_x + sx * scale;
            const int base_y = dst_y + sy * scale;
            for (int yy = 0; yy < scale; ++yy) {
                const int py = base_y + yy;
                if (py < 0 || py >= target_height) continue;
                uint16_t* row = pixels + static_cast<size_t>(py) * target_width;
                for (int xx = 0; xx < scale; ++xx) {
                    const int px = base_x + xx;
                    if (px < 0 || px >= target_width) continue;
                    uint16_t& target = row[px];
                    target = alpha == 255 ? color
                                          : pocketos::mix565(target, color, alpha);
                }
            }
        }
    }
}

} // namespace

namespace pocketos {

void Graphics::attach(uint16_t* b, size_t cap, int w, int h) {
    pixels_ = b;
    capacity_ = cap;
    width_ = w;
    height_ = h;
    damage_ = {};
#if defined(POCKETOS_GRAPHICS_PRESERVED_CLEAR) && POCKETOS_GRAPHICS_PRESERVED_CLEAR
    clear_history_index_ = -1;
    if (b && w > 0 && h > 0) {
        for (int i = 0; i < ClearHistoryCount; ++i) {
            const ClearHistory& history = clear_history_[i];
            if (history.pixels == b && history.width == w &&
                history.height == h) {
                clear_history_index_ = i;
                break;
            }
        }
        if (clear_history_index_ < 0) {
            clear_history_index_ = next_clear_history_;
            next_clear_history_ = (next_clear_history_ + 1) %
                                  ClearHistoryCount;
            ClearHistory& history = clear_history_[clear_history_index_];
            history = {};
            history.pixels = b;
            history.width = w;
            history.height = h;
        }
    }
#endif
}

void Graphics::begin_frame() { damage_ = {}; }

void Graphics::damage(int x, int y, int w, int h) {
    if (w <= 0 || h <= 0) return;
    int x2 = x + w;
    int y2 = y + h;
    x = clamp_int(x, 0, width_);
    y = clamp_int(y, 0, height_);
    x2 = clamp_int(x2, 0, width_);
    y2 = clamp_int(y2, 0, height_);
    if (x2 <= x || y2 <= y) return;
    if (!damage_.valid) {
        damage_ = {x, y, x2 - x, y2 - y, true};
    } else {
        const int old_x2 = damage_.x + damage_.w;
        const int old_y2 = damage_.y + damage_.h;
        const int nx = x < damage_.x ? x : damage_.x;
        const int ny = y < damage_.y ? y : damage_.y;
        const int ex = x2 > old_x2 ? x2 : old_x2;
        const int ey = y2 > old_y2 ? y2 : old_y2;
        damage_ = {nx, ny, ex - nx, ey - ny, true};
    }
#if defined(POCKETOS_GRAPHICS_PRESERVED_CLEAR) && POCKETOS_GRAPHICS_PRESERVED_CLEAR
    if (clear_history_index_ >= 0) {
        ClearHistory& history = clear_history_[clear_history_index_];
        if (!history.overflow) {
            bool merged = false;
            for (int i = 0; i < history.region_count; ++i) {
                DamageRect& old = history.region[i];
                const int old_x2 = old.x + old.w;
                const int old_y2 = old.y + old.h;
                if (x > old_x2 || x2 < old.x ||
                    y > old_y2 || y2 < old.y) continue;
                const int nx = x < old.x ? x : old.x;
                const int ny = y < old.y ? y : old.y;
                const int ex = x2 > old_x2 ? x2 : old_x2;
                const int ey = y2 > old_y2 ? y2 : old_y2;
                old = {nx, ny, ex - nx, ey - ny, true};
                merged = true;
                break;
            }
            if (!merged) {
                if (history.region_count < ClearRegionCapacity) {
                    history.region[history.region_count++] =
                        {x, y, x2 - x, y2 - y, true};
                } else {
                    history.overflow = true;
                }
            }
        }
    }
#endif
}

void Graphics::clear(uint16_t c) {
    if (!ready()) return;
    uint16_t* dst = pixels_;
    const size_t total = static_cast<size_t>(width_) * height_;
#if defined(POCKETOS_GRAPHICS_PRESERVED_CLEAR) && POCKETOS_GRAPHICS_PRESERVED_CLEAR
    if (clear_history_index_ >= 0) {
        ClearHistory& history = clear_history_[clear_history_index_];
        if (history.background_valid && history.background == c &&
            !history.overflow) {
            for (int i = 0; i < history.region_count; ++i) {
                const DamageRect& region = history.region[i];
                for (int yy = 0; yy < region.h; ++yy) {
                    span_fill(dst + static_cast<size_t>(region.y + yy) * width_ +
                                  region.x,
                              region.w, c);
                }
            }
            history.region_count = 0;
            damage_ = {0, 0, width_, height_, true};
            return;
        }
        history.region_count = 0;
        history.overflow = false;
        history.background = c;
        history.background_valid = true;
    }
#endif
    // RGB565 black, white, and any other byte-uniform color can use libc's
    // highly optimized bulk fill. Other colors use paired 32-bit stores.
    if (static_cast<uint8_t>(c) == static_cast<uint8_t>(c >> 8)) {
        memset(dst, static_cast<uint8_t>(c), total * sizeof(uint16_t));
    } else {
        span_fill(dst, static_cast<int>(total), c);
    }
    damage_ = {0, 0, width_, height_, true};
}

void Graphics::pixel(int x, int y, uint16_t c) {
    if (!ready() || x < 0 || y < 0 || x >= width_ || y >= height_) return;
    pixels_[static_cast<size_t>(y) * width_ + x] = c;
    damage(x, y, 1, 1);
}

void Graphics::line(int x0, int y0, int x1, int y1, uint16_t c) {
    if (!ready()) return;
    const int min_x = x0 < x1 ? x0 : x1;
    const int max_x = x0 > x1 ? x0 : x1;
    const int min_y = y0 < y1 ? y0 : y1;
    const int max_y = y0 > y1 ? y0 : y1;

    if (y0 == y1) {
        hline_clipped(pixels_, width_, height_, x0, x1, y0, c);
        damage(min_x, min_y, max_x - min_x + 1, 1);
        return;
    }
    if (x0 == x1) {
        vline_clipped(pixels_, width_, height_, x0, y0, y1, c);
        damage(min_x, min_y, 1, max_y - min_y + 1);
        return;
    }

    int dx = abs(x1 - x0);
    int sx = x0 < x1 ? 1 : -1;
    int dy = -abs(y1 - y0);
    int sy = y0 < y1 ? 1 : -1;
    int err = dx + dy;
    for (;;) {
        plot_clipped(pixels_, width_, height_, x0, y0, c);
        if (x0 == x1 && y0 == y1) break;
        const int e2 = err * 2;
        if (e2 >= dy) {
            err += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            err += dx;
            y0 += sy;
        }
    }
    damage(min_x, min_y, max_x - min_x + 1, max_y - min_y + 1);
}

void Graphics::rect(int x, int y, int w, int h, uint16_t c) {
    if (!ready() || w <= 0 || h <= 0) return;
    hline_clipped(pixels_, width_, height_, x, x + w - 1, y, c);
    hline_clipped(pixels_, width_, height_, x, x + w - 1, y + h - 1, c);
    vline_clipped(pixels_, width_, height_, x, y, y + h - 1, c);
    vline_clipped(pixels_, width_, height_, x + w - 1, y, y + h - 1, c);
    damage(x, y, w, h);
}

void Graphics::fill_rect(int x, int y, int w, int h, uint16_t c) {
    if (!ready() || w <= 0 || h <= 0) return;
    const int x0 = clamp_int(x, 0, width_);
    const int y0 = clamp_int(y, 0, height_);
    const int x1 = clamp_int(x + w, 0, width_);
    const int y1 = clamp_int(y + h, 0, height_);
    if (x1 <= x0 || y1 <= y0) return;
    const int span = x1 - x0;
    for (int yy = y0; yy < y1; ++yy) {
        span_fill(pixels_ + static_cast<size_t>(yy) * width_ + x0, span, c);
    }
    damage(x0, y0, span, y1 - y0);
}

void Graphics::round_rect(int x, int y, int w, int h, int r, uint16_t c, bool fill) {
    if (!ready() || w <= 0 || h <= 0) return;
    if (r <= 0) {
        fill ? fill_rect(x, y, w, h, c) : rect(x, y, w, h, c);
        return;
    }

    r = clamp_int(r, 1, (w < h ? w : h) / 2);
    if (fill) {
        const int left_center = x + r;
        const int right_center = x + w - r - 1;
        const int top_center = y + r;
        const int bottom_center = y + h - r - 1;
        for (int row = top_center; row <= bottom_center; ++row) {
            hline_clipped(pixels_, width_, height_, x, x + w - 1, row, c);
        }
        const int radius_squared = r * r;
        int extent = r;
        for (int offset = 1; offset <= r; ++offset) {
            while (extent > 0 &&
                   extent * extent + offset * offset > radius_squared) {
                --extent;
            }
            hline_clipped(pixels_, width_, height_, left_center - extent,
                          right_center + extent, top_center - offset, c);
            hline_clipped(pixels_, width_, height_, left_center - extent,
                          right_center + extent, bottom_center + offset, c);
        }
    } else {
        const int left_center = x + r;
        const int right_center = x + w - r - 1;
        const int top_center = y + r;
        const int bottom_center = y + h - r - 1;
        int dx = r;
        int dy = 0;
        int error = 1 - r;
        while (dx >= dy) {
            plot_clipped(pixels_, width_, height_, left_center - dx,
                         top_center - dy, c);
            plot_clipped(pixels_, width_, height_, left_center - dy,
                         top_center - dx, c);
            plot_clipped(pixels_, width_, height_, right_center + dx,
                         top_center - dy, c);
            plot_clipped(pixels_, width_, height_, right_center + dy,
                         top_center - dx, c);
            plot_clipped(pixels_, width_, height_, left_center - dx,
                         bottom_center + dy, c);
            plot_clipped(pixels_, width_, height_, left_center - dy,
                         bottom_center + dx, c);
            plot_clipped(pixels_, width_, height_, right_center + dx,
                         bottom_center + dy, c);
            plot_clipped(pixels_, width_, height_, right_center + dy,
                         bottom_center + dx, c);
            ++dy;
            if (error < 0) {
                error += 2 * dy + 1;
            } else {
                --dx;
                error += 2 * (dy - dx) + 1;
            }
        }
        hline_clipped(pixels_, width_, height_, x + r, x + w - r - 1, y, c);
        hline_clipped(pixels_, width_, height_, x + r, x + w - r - 1, y + h - 1, c);
        vline_clipped(pixels_, width_, height_, x, y + r, y + h - r - 1, c);
        vline_clipped(pixels_, width_, height_, x + w - 1, y + r, y + h - r - 1, c);
    }
    damage(x, y, w, h);
}

void Graphics::circle(int cx, int cy, int r, uint16_t c) {
    if (!ready() || r < 0) return;
    int x = r;
    int y = 0;
    int err = 0;
    while (x >= y) {
        plot_clipped(pixels_, width_, height_, cx + x, cy + y, c);
        plot_clipped(pixels_, width_, height_, cx + y, cy + x, c);
        plot_clipped(pixels_, width_, height_, cx - y, cy + x, c);
        plot_clipped(pixels_, width_, height_, cx - x, cy + y, c);
        plot_clipped(pixels_, width_, height_, cx - x, cy - y, c);
        plot_clipped(pixels_, width_, height_, cx - y, cy - x, c);
        plot_clipped(pixels_, width_, height_, cx + y, cy - x, c);
        plot_clipped(pixels_, width_, height_, cx + x, cy - y, c);
        ++y;
        if (err <= 0) err += 2 * y + 1;
        if (err > 0) {
            --x;
            err -= 2 * x + 1;
        }
    }
    damage(cx - r, cy - r, r * 2 + 1, r * 2 + 1);
}

void Graphics::fill_circle(int cx, int cy, int r, uint16_t c) {
    if (!ready() || r < 0) return;
    const int radius_squared = r * r;
    int extent = r;
    for (int offset = 0; offset <= r; ++offset) {
        while (extent > 0 &&
               extent * extent + offset * offset > radius_squared) {
            --extent;
        }
        hline_clipped(pixels_, width_, height_, cx - extent, cx + extent,
                      cy + offset, c);
        if (offset) {
            hline_clipped(pixels_, width_, height_, cx - extent, cx + extent,
                          cy - offset, c);
        }
    }
    damage(cx - r, cy - r, r * 2 + 1, r * 2 + 1);
}

void Graphics::triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
    line(x0, y0, x1, y1, c);
    line(x1, y1, x2, y2, c);
    line(x2, y2, x0, y0, c);
}

void Graphics::fill_triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
    if (!ready()) return;
    struct Point { int x; int y; } points[3] = {
        {x0, y0}, {x1, y1}, {x2, y2}
    };
    if (points[1].y < points[0].y) {
        const Point swap = points[0]; points[0] = points[1]; points[1] = swap;
    }
    if (points[2].y < points[0].y) {
        const Point swap = points[0]; points[0] = points[2]; points[2] = swap;
    }
    if (points[2].y < points[1].y) {
        const Point swap = points[1]; points[1] = points[2]; points[2] = swap;
    }

    const int min_x = x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2);
    const int max_x = x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2);
    if (points[0].y == points[2].y) {
        hline_clipped(pixels_, width_, height_, min_x, max_x, points[0].y, c);
        damage(min_x, points[0].y, max_x - min_x + 1, 1);
        return;
    }

    auto draw_half = [&](const Point& a, const Point& b, bool include_last) {
        if (a.y == b.y) return;
        const int y_end = include_last ? b.y : b.y - 1;
        const int long_step = ((points[2].x - points[0].x) * 65536) /
                              (points[2].y - points[0].y);
        const int short_step = ((b.x - a.x) * 65536) / (b.y - a.y);
        int long_x = points[0].x * 65536 +
                     long_step * (a.y - points[0].y);
        int short_x = a.x * 65536;
        for (int yy = a.y; yy <= y_end; ++yy) {
            const int lx = long_x >> 16;
            const int sx = short_x >> 16;
            hline_clipped(pixels_, width_, height_, lx, sx, yy, c);
            long_x += long_step;
            short_x += short_step;
        }
    };
    draw_half(points[0], points[1], false);
    draw_half(points[1], points[2], true);
    damage(min_x, points[0].y, max_x - min_x + 1,
           points[2].y - points[0].y + 1);
}

uint8_t Graphics::mask_sample(const PocketOSSurface& surface, int x, int y) {
    const int bpp = static_cast<int>(surface.format);
    if (!valid_mask(surface) || x < 0 || y < 0 ||
        x >= surface.width || y >= surface.height) return 0;
    return mask_alpha(static_cast<const uint8_t*>(surface.data), surface.width, x, y, bpp);
}

void Graphics::glyph(const PocketOSFont& font, int x, int y, int scale, uint16_t c, uint8_t ch) {
    if (!ready() || !font.atlas || font.atlas_columns == 0 || font.atlas_rows == 0 ||
        ch < font.char_start || ch > font.char_end || scale < 1) {
        return;
    }
    const int index = ch - font.char_start;
    if (index >= font.atlas_columns * font.atlas_rows) return;
    const int cell_x = (index % font.atlas_columns) * font.cell_width;
    const int cell_y = (index / font.atlas_columns) * font.cell_height;
    if (cell_x + font.cell_width > font.atlas->width ||
        cell_y + font.cell_height > font.atlas->height) {
        return;
    }
    blend_mask_region(pixels_, width_, height_, *font.atlas,
                      cell_x, cell_y, font.cell_width, font.cell_height,
                      x, y, scale, c);
}

void Graphics::text(const PocketOSFont& font, int x, int y, int scale, uint16_t c,
                    const char* t) {
    if (!t || !font.atlas || !valid_mask(*font.atlas)) return;
    if (scale < 1) scale = 1;

    const int origin_x = x;
    const int origin_y = y;
    int line_width = 0;
    int max_width = 0;
    int line_count = 1;

    for (; *t; ++t) {
        uint8_t ch = static_cast<uint8_t>(*t);
        if (ch == '\n') {
            if (line_width > max_width) max_width = line_width;
            line_width = 0;
            x = origin_x;
            y += font.cell_height * scale;
            ++line_count;
            continue;
        }
        if (ch < font.char_start || ch > font.char_end) {
            ch = ('?' >= font.char_start && '?' <= font.char_end)
                ? '?'
                : font.char_start;
        }
        glyph(font, x, y, scale, c, ch);
        const int advance = font.advances
            ? font.advances[ch - font.char_start]
            : font.cell_width;
        line_width += advance * scale;
        x += advance * scale;
    }

    if (line_width > max_width) max_width = line_width;
    if (max_width > 0) damage(origin_x, origin_y, max_width, line_count * font.cell_height * scale);
}

namespace {
int profile_text_height(int w, int h, PocketOSTextSize size) {
    const auto t = pocketos::display_tokens(w,h);
    return size == PocketOSTextSize::Small ? t.small_font :
           size == PocketOSTextSize::Big ? t.large_font : t.normal_font;
}
int profile_advance(const PocketOSFont& font, uint8_t ch, int height) {
    const int a = font.advances ? font.advances[ch-font.char_start] : font.cell_width;
    const int scaled = (a*height + font.cell_height/2)/font.cell_height;
    return scaled > 0 ? scaled : 1;
}
uint8_t profile_char(const PocketOSFont& font, uint8_t ch) {
    return ch >= font.char_start && ch <= font.char_end ? ch :
        ('?' >= font.char_start && '?' <= font.char_end ? '?' : font.char_start);
}
}
void Graphics::text(int x, int y, PocketOSTextSize size, uint16_t c, const char* t) {
    text_at_height(x,y,size,profile_text_height(width_,height_,size),c,t);
}

void Graphics::text_at_height(int x,int y,PocketOSTextSize size,int h,uint16_t c,const char* t) {
#if defined(POCKETOS_RAITH_LINUX)
    if(ready() && size==PocketOSTextSize::Big && h>=64 && h<=pocketos_clock_font::Cache::max_h && pocketos_clock_font::supported(t)){
        static pocketos_clock_font::Cache cache;
        for(;*t;++t){
            const int i=pocketos_clock_font::index(*t),w=pocketos_clock_font::advance(i,h);
            const auto* mask=cache.get(i,h);
            const PocketOSSurface surface{PocketOSSurfaceFormat::Mask8Bpp,static_cast<uint16_t>(w),static_cast<uint16_t>(h),static_cast<size_t>(w*h),mask};
            const PocketOSImage image{PocketOSImageType::Mask,&surface};
            this->image(image,x,y,1,c);
            x+=w;
        }
        return;
    }
#endif
    const PocketOSTextStyle style = pocket_os_text_style(size);
    if (h<1 || !ready() || !t || !style.font || !style.font->atlas) return;
    const auto& f = *style.font;
    if (!f.cell_height || !f.cell_width || !f.atlas_columns || !valid_mask(*f.atlas)) return;
    const int w = (f.cell_width*h + f.cell_height-1)/f.cell_height;
    const int origin = x;
#if defined(POCKETOS_RAITH_LINUX) || (defined(POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS) && POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS > 0)
    // Keep the approved FreeSans metrics, but cache the filtered coverage.
    // UI text normally uses only a few physical heights; no per-frame resampling.
#if defined(POCKETOS_RAITH_LINUX)
    static constexpr unsigned cache_slots=128, cache_edge=64;
#else
    static constexpr unsigned cache_slots=POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS;
    static constexpr unsigned cache_edge=POCKETOS_GRAPHICS_GLYPH_CACHE_EDGE;
    static_assert(cache_slots <= 128 && cache_edge > 0 && cache_edge <= 64,
                  "bounded filtered glyph cache");
#endif
    struct FilteredGlyph {
        const PocketOSFont* font=nullptr;
        int height=0;
        uint8_t character=0;
        uint8_t alpha[cache_edge*cache_edge]={};
    };
    static POCKETOS_LARGE_BSS FilteredGlyph glyph_cache[cache_slots];
#endif
    const int bpp = static_cast<int>(f.atlas->format);
    const auto* data = static_cast<const uint8_t*>(f.atlas->data);
    for (; *t; ++t) {
        if (*t == '\n') { x=origin; y+=h; continue; }
        const uint8_t ch = profile_char(f, static_cast<uint8_t>(*t));
        const int i=ch-f.char_start;
        const int sx=(i%f.atlas_columns)*f.cell_width, sy=(i/f.atlas_columns)*f.cell_height;
        if (i < f.atlas_columns*f.atlas_rows && sx+f.cell_width<=f.atlas->width &&
            sy+f.cell_height<=f.atlas->height) {
#if defined(POCKETOS_RAITH_LINUX) || (defined(POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS) && POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS > 0)
            FilteredGlyph* cached=nullptr;
            bool hit=false;
            if(w<=int(cache_edge) && h<=int(cache_edge)){
                const unsigned key=(unsigned(ch)*37u+unsigned(h)*17u+unsigned(f.cell_height))%cache_slots;
                cached=&glyph_cache[key];
                hit=cached->font==&f && cached->height==h && cached->character==ch;
                if(!hit){
                    cached->font=&f;cached->height=h;cached->character=ch;
                }
            }
#endif
            for(int dy=0;dy<h;++dy) for(int dx=0;dx<w;++dx) {
                const int px=x+dx, py=y+dy;
                uint8_t alpha=0;
#if defined(POCKETOS_RAITH_LINUX) || (defined(POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS) && POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS > 0)
                if(hit)alpha=cached->alpha[dy*w+dx];
                else {
#endif
                const int xx=dx*f.cell_width/w, yy=dy*f.cell_height/h;
                alpha=mask_alpha(data,f.atlas->width,sx+xx,sy+yy,bpp);
                // Area-filter coverage when shrinking a glyph atlas. Nearest
                // sampling drops thin strokes and makes diagonal edges jagged.
                if (w < f.cell_width || h < f.cell_height) {
                    const int x0=dx*f.cell_width, x1=(dx+1)*f.cell_width;
                    const int y0=dy*f.cell_height, y1=(dy+1)*f.cell_height;
                    uint32_t sum=0;
                    for(int ay=y0/h;ay<=(y1-1)/h;++ay) {
                        const int bottom=(ay+1)*h, top=ay*h;
                        const int wy=(y1<bottom?y1:bottom)-(y0>top?y0:top);
                        for(int ax=x0/w;ax<=(x1-1)/w;++ax) {
                            const int right=(ax+1)*w, left=ax*w;
                            const int wx=(x1<right?x1:right)-(x0>left?x0:left);
                            sum+=uint32_t(wx*wy)*mask_alpha(data,f.atlas->width,sx+ax,sy+ay,bpp);
                        }
                    }
                    const uint32_t area=uint32_t(f.cell_width)*f.cell_height;
                    alpha=static_cast<uint8_t>((sum+area/2)/area);
                }
                if (w >= f.cell_width && h >= f.cell_height && (w > f.cell_width || h > f.cell_height)) {
                    const int fx=dx*f.cell_width*256/w, fy=dy*f.cell_height*256/h;
                    const int ax=fx/256, ay=fy/256;
                    const int bx=ax+1<f.cell_width?ax+1:ax, by=ay+1<f.cell_height?ay+1:ay;
                    const unsigned wx=fx%256, wy=fy%256;
                    const unsigned top=mask_alpha(data,f.atlas->width,sx+ax,sy+ay,bpp)*(256-wx)+mask_alpha(data,f.atlas->width,sx+bx,sy+ay,bpp)*wx;
                    const unsigned bottom=mask_alpha(data,f.atlas->width,sx+ax,sy+by,bpp)*(256-wx)+mask_alpha(data,f.atlas->width,sx+bx,sy+by,bpp)*wx;
                    alpha=static_cast<uint8_t>((top*(256-wy)+bottom*wy+32768)/65536);
                }
#if defined(POCKETOS_RAITH_LINUX) || (defined(POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS) && POCKETOS_GRAPHICS_GLYPH_CACHE_SLOTS > 0)
                    if(cached)cached->alpha[dy*w+dx]=alpha;
                }
#endif
                if(px<0 || py<0 || px>=width_ || py>=height_) continue;
                if(alpha) {
                    auto& dst=pixels_[static_cast<size_t>(py)*width_+px];
                    dst=alpha==255 ? c : pocketos::mix565(dst,c,alpha);
                }
            }
            damage(x,y,w,h);
        }
        x+=profile_advance(f,ch,h);
    }
}

int Graphics::text_width(const PocketOSFont& font, const char* t, int scale) const {
    if (!t) return 0;
    if (scale < 1) scale = 1;
    int line = 0;
    int maximum = 0;
    for (; *t; ++t) {
        uint8_t ch = static_cast<uint8_t>(*t);
        if (ch == '\n') {
            if (line > maximum) maximum = line;
            line = 0;
            continue;
        }
        if (ch < font.char_start || ch > font.char_end) {
            ch = ('?' >= font.char_start && '?' <= font.char_end)
                ? '?'
                : font.char_start;
        }
        const int advance = font.advances
            ? font.advances[ch - font.char_start]
            : font.cell_width;
        line += advance * scale;
    }
    return line > maximum ? line : maximum;
}

int Graphics::text_width(const char* t, PocketOSTextSize size) const {
    return text_width_at_height(t,size,profile_text_height(width_,height_,size));
}

int Graphics::text_width_at_height(const char* t,PocketOSTextSize size,int h) const {
#if defined(POCKETOS_RAITH_LINUX)
    if(size==PocketOSTextSize::Big && h>=64 && h<=pocketos_clock_font::Cache::max_h && pocketos_clock_font::supported(t))
        return pocketos_clock_font::width(t,h);
#endif
    const PocketOSTextStyle style = pocket_os_text_style(size);
    if (h<1 || !style.font || !style.font->cell_height || !t) return 0;
    const auto& f=*style.font;
    int line=0, maximum=0;
    for (;*t;++t) {
        if (*t=='\n') { if(line>maximum) maximum=line; line=0; }
        else line+=profile_advance(f,profile_char(f,static_cast<uint8_t>(*t)),h);
    }
    return line>maximum?line:maximum;
}

int Graphics::text_height(const PocketOSFont& font, int scale) const {
    return font.cell_height * (scale < 1 ? 1 : scale);
}

int Graphics::text_height(PocketOSTextSize size) const {
    const PocketOSTextStyle style = pocket_os_text_style(size);
    return style.font ? profile_text_height(width_,height_,size) : 0;
}

void Graphics::image(const PocketOSImage& img, int x, int y, int scale, uint16_t mono) {
    const PocketOSSurface* surface = img.surface;
    if (!ready() || !surface || !surface->data || scale < 1) return;
    if (x >= width_ || y >= height_ ||
        x + surface->width * scale <= 0 || y + surface->height * scale <= 0) {
        return;
    }

    if (surface->format == PocketOSSurfaceFormat::RGB565) {
        if (img.type != PocketOSImageType::RGB565) return;
        const size_t required = static_cast<size_t>(surface->width) *
                                surface->height * sizeof(uint16_t);
        if (surface->data_size < required) return;
        const uint16_t* source = static_cast<const uint16_t*>(surface->data);
        if (scale == 1) {
            if (x==0 && y==0 && surface->width==width_ && surface->height==height_) {
                memmove(pixels_,source,required);
                damage(0,0,width_,height_);
                return;
            }
            const int source_x = x < 0 ? -x : 0;
            const int source_y = y < 0 ? -y : 0;
            const int copy_width = clamp_int(
                surface->width - source_x, 0, width_ - (x + source_x));
            const int copy_height = clamp_int(
                surface->height - source_y, 0, height_ - (y + source_y));
            for (int row = 0; row < copy_height; ++row) {
                memcpy(pixels_ + static_cast<size_t>(y + source_y + row) *
                                   width_ + x + source_x,
                       source + static_cast<size_t>(source_y + row) *
                                    surface->width + source_x,
                       static_cast<size_t>(copy_width) * sizeof(uint16_t));
            }
            damage(x, y, surface->width, surface->height);
            return;
        }
        for (int sy = 0; sy < surface->height; ++sy) {
            for (int yy = 0; yy < scale; ++yy) {
                const int py = y + sy * scale + yy;
                if (py < 0 || py >= height_) continue;
                uint16_t* row = pixels_ + static_cast<size_t>(py) * width_;
                for (int sx = 0; sx < surface->width; ++sx) {
                    const uint16_t src = source[static_cast<size_t>(sy) * surface->width + sx];
                    const int base_x = x + sx * scale;
                    for (int xx = 0; xx < scale; ++xx) {
                        const int px = base_x + xx;
                        if (px < 0 || px >= width_) continue;
                        row[px] = src;
                    }
                }
            }
        }
        damage(x, y, surface->width * scale, surface->height * scale);
        return;
    }

    if (img.type != PocketOSImageType::Mask || !valid_mask(*surface)) return;
    blend_mask_region(pixels_, width_, height_, *surface,
                      0, 0, surface->width, surface->height,
                      x, y, scale, mono);
    damage(x, y, surface->width * scale, surface->height * scale);
}

void Graphics::image_scaled(const PocketOSImage& img, int x, int y, int w, int h,
                            uint16_t mono) {
    const PocketOSSurface* surface = img.surface;
    if (!ready() || !surface || !surface->data || !surface->width ||
        !surface->height || w <= 0 || h <= 0) return;
    const bool rgb = surface->format == PocketOSSurfaceFormat::RGB565 &&
                     img.type == PocketOSImageType::RGB565;
    const bool mask = surface->format != PocketOSSurfaceFormat::RGB565 &&
                      img.type == PocketOSImageType::Mask;
    if ((!rgb && !mask) || (mask && !valid_mask(*surface))) return;
    if (x >= width_ || y >= height_ || x + w <= 0 || y + h <= 0) return;

    const uint16_t* source = rgb ? static_cast<const uint16_t*>(surface->data) : nullptr;
    if (rgb &&
        surface->data_size < static_cast<size_t>(surface->width) * surface->height *
                                 sizeof(uint16_t)) {
        return;
    }

    const int first_dy = y < 0 ? -y : 0;
    const int last_dy = clamp_int(height_ - y, 0, h);
    const int first_dx = x < 0 ? -x : 0;
    const int last_dx = clamp_int(width_ - x, 0, w);
    const int source_x_step = surface->width / w;
    const int source_x_remainder = surface->width % w;
    const int source_y_step = surface->height / h;
    const int source_y_remainder = surface->height % h;
    int source_y = first_dy * surface->height / h;
    int source_y_error = first_dy * surface->height % h;
    for (int dy = first_dy; dy < last_dy; ++dy) {
        const int py = y + dy;
        uint16_t* row = pixels_ + static_cast<size_t>(py) * width_;
        int source_x = first_dx * surface->width / w;
        int source_x_error = first_dx * surface->width % w;
        for (int dx = first_dx; dx < last_dx; ++dx) {
            const int px = x + dx;
            if (rgb) {
                row[px] = source[static_cast<size_t>(source_y) *
                                 surface->width + source_x];
            } else {
                const uint8_t alpha =
                    mask_alpha(static_cast<const uint8_t*>(surface->data),
                               surface->width, source_x, source_y,
                               static_cast<int>(surface->format));
                if (alpha != 0) {
                    row[px] = alpha == 255
                        ? mono : mix565(row[px], mono, alpha);
                }
            }
            source_x += source_x_step;
            source_x_error += source_x_remainder;
            if (source_x_error >= w) {
                ++source_x;
                source_x_error -= w;
            }
        }
        source_y += source_y_step;
        source_y_error += source_y_remainder;
        if (source_y_error >= h) {
            ++source_y;
            source_y_error -= h;
        }
    }
    damage(x, y, w, h);
}

void Graphics::image_colorkey(const PocketOSImage& img, int x, int y,
                              int w, int h, uint16_t alpha_key,
                              bool flip_x, bool flip_y,
                              int rotation_degrees) {
    const PocketOSSurface* surface = img.surface;
    if (!ready() || !surface || !surface->data || w <= 0 || h <= 0) return;
    if (img.type != PocketOSImageType::RGB565 ||
        surface->format != PocketOSSurfaceFormat::RGB565) return;
    const size_t required = static_cast<size_t>(surface->width) *
                            surface->height * sizeof(uint16_t);
    if (surface->data_size < required || x >= width_ || y >= height_ ||
        x + w <= 0 || y + h <= 0) return;
    const uint16_t* source = static_cast<const uint16_t*>(surface->data);
    const float angle = -rotation_degrees * 0.0174532925f;
    const float cosine = cosf(angle);
    const float sine = sinf(angle);
    for (int dy = 0; dy < h; ++dy) {
        const int py = y + dy;
        if (py < 0 || py >= height_) continue;
        uint16_t* row = pixels_ + static_cast<size_t>(py) * width_;
        for (int dx = 0; dx < w; ++dx) {
            const int px = x + dx;
            if (px < 0 || px >= width_) continue;
            const float centered_x = dx - (w - 1) * 0.5f;
            const float centered_y = dy - (h - 1) * 0.5f;
            const float source_x = cosine * centered_x - sine * centered_y +
                                   (w - 1) * 0.5f;
            const float source_y = sine * centered_x + cosine * centered_y +
                                   (h - 1) * 0.5f;
            if (source_x < 0.0f || source_y < 0.0f ||
                source_x >= w || source_y >= h) continue;
            int sx = static_cast<int>(source_x) * surface->width / w;
            int sy = static_cast<int>(source_y) * surface->height / h;
            if (flip_x) sx = surface->width - 1 - sx;
            if (flip_y) sy = surface->height - 1 - sy;
            const uint16_t sample = source[static_cast<size_t>(sy) *
                                           surface->width + sx];
            if (sample != alpha_key) row[px] = sample;
        }
    }
    damage(x, y, w, h);
}

void Graphics::fade_to(uint16_t color, uint8_t amount) {
    if (!ready() || amount == 0) return;
    uint16_t* dst = pixels_;
    const size_t total = static_cast<size_t>(width_) * height_;
    for (size_t i = 0; i < total; ++i) dst[i] = mix565(dst[i], color, amount);
    damage(0, 0, width_, height_);
}

} // namespace pocketos
