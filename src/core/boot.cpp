#include "pocketos/internal.h"

namespace pocketos {
namespace {

constexpr uint32_t BOOT_ITEM_MS = 85;
constexpr uint32_t BOOT_HOLD_MS = 220;
constexpr uint32_t BOOT_FADE_MS = 420;

size_t boot_item_count(const PocketOS::State& state) {
    return state.driver_count + state.service_count;
}

bool boot_item_ok(const PocketOS::State& state, size_t index) {
    if (index < state.driver_count) return state.driver_init_ok[index];
    return state.service_init_ok[index - state.driver_count];
}

const PocketOSImage& boot_item_icon(const PocketOS::State& state,
                                    size_t index) {
    if (index < state.driver_count) return state.drivers[index].icon;
    return state.services[index - state.driver_count].icon;
}

} // namespace

void update_boot(PocketOS& os) {
    auto* state = S(&os);
    if (!state->boot_active) return;
    const uint32_t elapsed = os.clock_millis() - state->boot_started_ms;
    const uint32_t sequence_ms = static_cast<uint32_t>(boot_item_count(*state)) *
                                 BOOT_ITEM_MS;
    if (elapsed < sequence_ms + BOOT_HOLD_MS) {
        os.invalidate();
        return;
    }
    if (!state->boot_fade_started) {
        state->boot_fade_started = true;
        animate(os, &state->boot_fade, 1.0f, BOOT_FADE_MS);
    }
    if (state->boot_fade >= 0.999f) {
        state->boot_active = false;
        state->app_transition = 0.0f;
        animate(os, &state->app_transition, 1.0f, 220);
    }
}

void render_boot(PocketOS& os) {
    auto* state = S(&os);
    Graphics& graphics = state->graphics;
    const uint16_t background = os.theme_color(ThemeBackgroundLow);
    const uint16_t faint = mix565(background,
                                  os.theme_color(ThemeStandardLow), 45);
    const uint16_t starting = os.theme_color(ThemeAccentHigh);
    const uint16_t complete = os.theme_color(ThemeStandardHigh);
    const uint16_t failed = rgb565(220, 65, 55);
    graphics.clear(background);

    const int crown_x = (graphics.width() - 64) / 2;
    const int crown_y = graphics.height() > 500 ? 70 : 34;
    graphics.image(pocket_os_crown_image(), crown_x, crown_y, 1, 0xFFFF);

    const size_t count = boot_item_count(*state);
    const uint32_t elapsed = os.clock_millis() - state->boot_started_ms;
    size_t complete_count = elapsed / BOOT_ITEM_MS;
    if (complete_count > count) complete_count = count;
    const int columns = graphics.width() >= 600 ? 8 : 6;
    const int pitch = 46;
    const int rows = static_cast<int>((count + columns - 1) / columns);
    const int grid_width = columns * pitch - (pitch - 32);
    const int grid_x = (graphics.width() - grid_width) / 2;
    const int grid_y = crown_y + 104 + (graphics.height() > 500 ? 40 : 0);

    for (size_t i = 0; i < count; ++i) {
        const int column = static_cast<int>(i % columns);
        const int row = static_cast<int>(i / columns);
        const int x = grid_x + column * pitch;
        const int y = grid_y + row * pitch;
        uint16_t status = faint;
        if (i < complete_count) status = boot_item_ok(*state, i) ? complete : failed;
        else if (i == complete_count && complete_count < count) status = starting;
        graphics.round_rect(x, y, 32, 32, 10, status, true);
        graphics.image_scaled(boot_item_icon(*state, i), x + 7, y + 7,
                              18, 18, 0xFFFF);
    }

    if (rows > 0) {
        const int progress_y = grid_y + rows * pitch + 12;
        const int progress_width = graphics.width() - 96;
        graphics.round_rect(48, progress_y, progress_width, 8, 4, faint, true);
        const int fill = count ? static_cast<int>(progress_width * complete_count / count) : progress_width;
        if (fill > 0) graphics.round_rect(48, progress_y, fill, 8, 4, starting, true);
    }

    if (state->boot_fade > 0.0f) {
        graphics.fade_to(background, static_cast<uint8_t>(
            clamp_float(state->boot_fade, 0.0f, 1.0f) * 255.0f));
    }
}

} // namespace pocketos
