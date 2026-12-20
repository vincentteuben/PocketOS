#include "pocketos/internal.h"

namespace {

inline void span_fill(uint16_t* dst, int count, uint16_t color) {
    for (int i = 0; i < count; ++i) dst[i] = color;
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
    if (!pixels || !surface.data || scale < 1) return;
    if (bpp != 1 && bpp != 2 && bpp != 4 && bpp != 8) return;
    const uint8_t* data = static_cast<const uint8_t*>(surface.data);

    if (scale == 1) {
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
        return;
    }
    const int old_x2 = damage_.x + damage_.w;
    const int old_y2 = damage_.y + damage_.h;
    const int nx = x < damage_.x ? x : damage_.x;
    const int ny = y < damage_.y ? y : damage_.y;
    const int ex = x2 > old_x2 ? x2 : old_x2;
    const int ey = y2 > old_y2 ? y2 : old_y2;
    damage_ = {nx, ny, ex - nx, ey - ny, true};
}

void Graphics::clear(uint16_t c) {
    if (!ready()) return;
    uint16_t* dst = pixels_;
    const size_t total = static_cast<size_t>(width_) * height_;
    for (size_t i = 0; i < total; ++i) dst[i] = c;
    damage(0, 0, width_, height_);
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
        const int radius_squared = r * r;
        for (int row = 0; row < h; ++row) {
            int inset = 0;
            if (row < r) {
                const int dy = r - row - 1;
                inset = r - static_cast<int>(
                    sqrtf(static_cast<float>(radius_squared - dy * dy)));
            } else if (row >= h - r) {
                const int dy = row - (h - r);
                inset = r - static_cast<int>(
                    sqrtf(static_cast<float>(radius_squared - dy * dy)));
            }
            hline_clipped(pixels_, width_, height_, x + inset,
                          x + w - inset - 1, y + row, c);
        }
    } else {
        for (int a = 0; a <= 90; ++a) {
            const float q = a * 0.0174532925f;
            const int dx = static_cast<int>(cosf(q) * r);
            const int dy = static_cast<int>(sinf(q) * r);
            plot_clipped(pixels_, width_, height_, x + r - dx, y + r - dy, c);
            plot_clipped(pixels_, width_, height_, x + w - r - 1 + dx, y + r - dy, c);
            plot_clipped(pixels_, width_, height_, x + r - dx, y + h - r - 1 + dy, c);
            plot_clipped(pixels_, width_, height_, x + w - r - 1 + dx,
                         y + h - r - 1 + dy, c);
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
    for (int y = -r; y <= r; ++y) {
        const int x = static_cast<int>(sqrtf(static_cast<float>(r * r - y * y)));
        hline_clipped(pixels_, width_, height_, cx - x, cx + x, cy + y, c);
    }
    damage(cx - r, cy - r, r * 2 + 1, r * 2 + 1);
}

void Graphics::triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
    line(x0, y0, x1, y1, c);
    line(x1, y1, x2, y2, c);
    line(x2, y2, x0, y0, c);
}

static int edge(int ax, int ay, int bx, int by, int cx, int cy) {
    return (cx - ax) * (by - ay) - (cy - ay) * (bx - ax);
}

void Graphics::fill_triangle(int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c) {
    if (!ready()) return;
    int minx = x0 < x1 ? (x0 < x2 ? x0 : x2) : (x1 < x2 ? x1 : x2);
    int maxx = x0 > x1 ? (x0 > x2 ? x0 : x2) : (x1 > x2 ? x1 : x2);
    int miny = y0 < y1 ? (y0 < y2 ? y0 : y2) : (y1 < y2 ? y1 : y2);
    int maxy = y0 > y1 ? (y0 > y2 ? y0 : y2) : (y1 > y2 ? y1 : y2);
    const int area = edge(x0, y0, x1, y1, x2, y2);

    minx = clamp_int(minx, 0, width_ - 1);
    maxx = clamp_int(maxx, 0, width_ - 1);
    miny = clamp_int(miny, 0, height_ - 1);
    maxy = clamp_int(maxy, 0, height_ - 1);
    if (minx > maxx || miny > maxy) return;

    int row_w0 = edge(x1, y1, x2, y2, minx, miny);
    int row_w1 = edge(x2, y2, x0, y0, minx, miny);
    int row_w2 = edge(x0, y0, x1, y1, minx, miny);
    const int step_x_w0 = y2 - y1;
    const int step_x_w1 = y0 - y2;
    const int step_x_w2 = y1 - y0;
    const int step_y_w0 = x1 - x2;
    const int step_y_w1 = x2 - x0;
    const int step_y_w2 = x0 - x1;

    for (int y = miny; y <= maxy; ++y) {
        uint16_t* row = pixels_ + static_cast<size_t>(y) * width_;
        int w0 = row_w0;
        int w1 = row_w1;
        int w2 = row_w2;
        for (int x = minx; x <= maxx; ++x) {
            if ((area >= 0 && w0 >= 0 && w1 >= 0 && w2 >= 0) ||
                (area < 0 && w0 <= 0 && w1 <= 0 && w2 <= 0)) {
                row[x] = c;
            }
            w0 += step_x_w0;
            w1 += step_x_w1;
            w2 += step_x_w2;
        }
        row_w0 += step_y_w0;
        row_w1 += step_y_w1;
        row_w2 += step_y_w2;
    }
    damage(minx, miny, maxx - minx + 1, maxy - miny + 1);
}

uint8_t Graphics::mask_sample(const PocketOSSurface& surface, int x, int y) {
    const int bpp = static_cast<int>(surface.format);
    if (!surface.data || x < 0 || y < 0 || x >= surface.width || y >= surface.height ||
        (bpp != 1 && bpp != 2 && bpp != 4 && bpp != 8)) {
        return 0;
    }
    const size_t bit = (static_cast<size_t>(y) * surface.width + x) *
                       static_cast<size_t>(bpp);
    if (bit + static_cast<size_t>(bpp) > surface.data_size * 8u) return 0;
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
    if (!t || !font.atlas) return;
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

void Graphics::text(int x, int y, PocketOSTextSize size, uint16_t c, const char* t) {
    const PocketOSTextStyle style = pocket_os_text_style(size);
    if (style.font) text(*style.font, x, y, style.scale, c, t);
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
    const PocketOSTextStyle style = pocket_os_text_style(size);
    return style.font ? text_width(*style.font, t, style.scale) : 0;
}

int Graphics::text_height(const PocketOSFont& font, int scale) const {
    return font.cell_height * (scale < 1 ? 1 : scale);
}

int Graphics::text_height(PocketOSTextSize size) const {
    const PocketOSTextStyle style = pocket_os_text_style(size);
    return style.font ? text_height(*style.font, style.scale) : 0;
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

    if (img.type != PocketOSImageType::Mask) return;
    blend_mask_region(pixels_, width_, height_, *surface,
                      0, 0, surface->width, surface->height,
                      x, y, scale, mono);
    damage(x, y, surface->width * scale, surface->height * scale);
}

void Graphics::image_scaled(const PocketOSImage& img, int x, int y, int w, int h,
                            uint16_t mono) {
    const PocketOSSurface* surface = img.surface;
    if (!ready() || !surface || !surface->data || w <= 0 || h <= 0) return;
    const bool rgb = surface->format == PocketOSSurfaceFormat::RGB565 &&
                     img.type == PocketOSImageType::RGB565;
    const bool mask = surface->format != PocketOSSurfaceFormat::RGB565 &&
                      img.type == PocketOSImageType::Mask;
    if (!rgb && !mask) return;
    if (x >= width_ || y >= height_ || x + w <= 0 || y + h <= 0) return;

    const uint16_t* source = rgb ? static_cast<const uint16_t*>(surface->data) : nullptr;
    if (rgb &&
        surface->data_size < static_cast<size_t>(surface->width) * surface->height *
                                 sizeof(uint16_t)) {
        return;
    }

    for (int dy = 0; dy < h; ++dy) {
        const int py = y + dy;
        if (py < 0 || py >= height_) continue;
        uint16_t* row = pixels_ + static_cast<size_t>(py) * width_;
        const int sy = dy * surface->height / h;
        for (int dx = 0; dx < w; ++dx) {
            const int px = x + dx;
            if (px < 0 || px >= width_) continue;
            const int sx = dx * surface->width / w;
            if (rgb) {
                row[px] = source[static_cast<size_t>(sy) * surface->width + sx];
            } else {
                const uint8_t alpha =
                    mask_alpha(static_cast<const uint8_t*>(surface->data),
                               surface->width, sx, sy,
                               static_cast<int>(surface->format));
                if (alpha == 0) continue;
                row[px] = alpha == 255 ? mono : mix565(row[px], mono, alpha);
            }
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
