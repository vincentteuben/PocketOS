#include "pocketos/internal.h"
#include "pocketos/repl.h"

namespace {

constexpr int MAX_TOKENS = 10;
constexpr int TOKEN_BYTES = 64;

struct Tokens {
    char value[MAX_TOKENS][TOKEN_BYTES] = {};
    int count = 0;
};

char lower_ascii(char value) {
    return value >= 'A' && value <= 'Z' ? static_cast<char>(value + 'a' - 'A')
                                        : value;
}

bool equal_ci(const char* left, const char* right) {
    if (!left || !right) return false;
    while (*left && *right && lower_ascii(*left) == lower_ascii(*right)) {
        ++left;
        ++right;
    }
    return *left == 0 && *right == 0;
}

bool starts_ci(const char* value, const char* prefix) {
    if (!value || !prefix) return false;
    while (*prefix) {
        if (!*value || lower_ascii(*value++) != lower_ascii(*prefix++)) {
            return false;
        }
    }
    return true;
}

bool is_hex(char value) {
    value = lower_ascii(value);
    return (value >= '0' && value <= '9') || (value >= 'a' && value <= 'f');
}

#if POCKET_OS_DRIVER_VIDEO
int hex_value(char value) {
    value = lower_ascii(value);
    return value <= '9' ? value - '0' : value - 'a' + 10;
}

bool is_color_token(const char* value) {
    if (!value || value[0] != '#') return false;
    int digits = 0;
    while (value[digits + 1] && is_hex(value[digits + 1])) ++digits;
    return value[digits + 1] == 0 &&
           (digits == 3 || digits == 4 || digits == 6 || digits == 8);
}
#endif

bool is_color_at(const char* value) {
    if (!value || value[0] != '#') return false;
    int digits = 0;
    while (is_hex(value[digits + 1])) ++digits;
    const char next = value[digits + 1];
    return (next == 0 || next == ' ' || next == '\t') &&
           (digits == 3 || digits == 4 || digits == 6 || digits == 8);
}

bool tokenize(const char* line, Tokens& tokens) {
    if (!line) return true;
    size_t position = 0;
    while (line[position]) {
        while (line[position] == ' ' || line[position] == '\t') ++position;
        if (!line[position]) break;
        if (line[position] == '#' && !is_color_at(line + position)) break;
        if (tokens.count >= MAX_TOKENS) return false;

        char* output = tokens.value[tokens.count++];
        size_t length = 0;
        const char quote = line[position] == '\'' || line[position] == '"'
            ? line[position++] : 0;
        bool quote_closed = !quote;
        while (line[position]) {
            if (quote) {
                if (line[position] == quote) {
                    ++position;
                    quote_closed = true;
                    break;
                }
            } else {
                if (line[position] == ' ' || line[position] == '\t') break;
                if (line[position] == '#' &&
                    !is_color_at(line + position)) break;
            }
            if (line[position] == '\\' && quote && line[position + 1]) {
                ++position;
            }
            if (length + 1 < TOKEN_BYTES) output[length++] = line[position];
            ++position;
        }
        output[length] = 0;
        if (!quote_closed) return false;
        if (!quote && line[position] == '#' &&
            !is_color_at(line + position)) break;
    }
    return true;
}

bool parse_int(const char* text, int& output) {
    if (!text || !*text) return false;
    int sign = 1;
    if (*text == '-') {
        sign = -1;
        ++text;
    } else if (*text == '+') {
        ++text;
    }
    if (!*text) return false;
    int value = 0;
    while (*text) {
        if (*text < '0' || *text > '9') return false;
        value = value * 10 + (*text++ - '0');
    }
    output = value * sign;
    return true;
}

bool parse_float(const char* text, float& output) {
    if (!text || !*text) return false;
    float sign = 1.0f;
    if (*text == '-') {
        sign = -1.0f;
        ++text;
    } else if (*text == '+') {
        ++text;
    }
    if (!*text) return false;
    float value = 0.0f;
    float scale = 0.0f;
    while (*text) {
        if (*text == '.' && scale == 0.0f) {
            scale = 1.0f;
            ++text;
            continue;
        }
        if (*text < '0' || *text > '9') return false;
        if (scale == 0.0f) {
            value = value * 10.0f + (*text - '0');
        } else {
            scale *= 0.1f;
            value += (*text - '0') * scale;
        }
        ++text;
    }
    output = value * sign;
    return true;
}

bool parse_bool(const char* text, bool& output) {
    if (equal_ci(text, "on") || equal_ci(text, "true") ||
        equal_ci(text, "yes") || equal_ci(text, "1")) {
        output = true;
        return true;
    }
    if (equal_ci(text, "off") || equal_ci(text, "false") ||
        equal_ci(text, "no") || equal_ci(text, "0")) {
        output = false;
        return true;
    }
    return false;
}

PocketOSValue parse_public_value(const char* text) {
    bool boolean = false;
    if (parse_bool(text, boolean)) return PocketOSValue::boolean(boolean);
    int integer = 0;
    if (parse_int(text, integer)) return PocketOSValue::integer(integer);
    bool decimal = false;
    for (const char* cursor = text; cursor && *cursor; ++cursor) {
        if (*cursor == '.') decimal = true;
    }
    float real = 0.0f;
    if (decimal && parse_float(text, real)) return PocketOSValue::real(real);
    return PocketOSValue::string(text);
}

#if POCKET_OS_DRIVER_VIDEO
bool parse_color(const char* text, uint16_t& output) {
    if (!is_color_token(text)) return false;
    int digits = 0;
    uint32_t value = 0;
    while (text[digits + 1]) {
        value = (value << 4) | static_cast<uint32_t>(hex_value(text[digits + 1]));
        ++digits;
    }
    if (digits == 4) {
        output = static_cast<uint16_t>(value);
    } else if (digits == 3) {
        const uint8_t r = static_cast<uint8_t>(((value >> 8) & 0xF) * 17);
        const uint8_t g = static_cast<uint8_t>(((value >> 4) & 0xF) * 17);
        const uint8_t b = static_cast<uint8_t>((value & 0xF) * 17);
        output = pocketos::rgb565(r, g, b);
    } else {
        if (digits == 8) value >>= 8; // Ignore CSS alpha on an opaque RGB565 target.
        output = pocketos::rgb565(static_cast<uint8_t>(value >> 16),
                                  static_cast<uint8_t>(value >> 8),
                                  static_cast<uint8_t>(value));
    }
    return true;
}
#endif

const PocketOSReplCommandInfo COMMANDS[] = {
    {"Core", "reset", "reset", "Resets PocketOS."},
    {"Core", "version", "version", "Shows PocketOS version"},
    {"Core", "help", "help [prefix]", "Shows compiled commands."},
    {"Core", "clear", "clear", "Clears REPL output."},
    {"Core", "core status", "core status", "Shows scheduler and memory telemetry."},
    {"Core", "core fps", "core fps [10-60]", "Gets or sets the target frame rate."},
    {"Core", "core mode", "core mode [one_tick|sleepy|no_brakes]", "Gets or sets scheduling/power mode."},
    {"Core", "core animations", "core animations [on|off|toggle]", "Gets or sets animations."},
    {"Applications", "app list", "app list", "Lists compiled applications."},
    {"Applications", "app launch", "app launch <id>", "Launches an application."},
    {"Applications", "app next", "app next", "Launches the next application."},
    {"Applications", "app previous", "app previous", "Launches the previous application."},
    {"Applications", "app quick", "app quick <app> [action] [value]", "Lists or invokes quick actions."},
    {"Applications", "app settings", "app settings <app>", "Lists application settings."},
    {"Applications", "app setting", "app setting <app> <key> [value]", "Gets or sets an application setting."},
    {"Drivers", "driver list", "driver list", "Lists loaded drivers."},
    {"Drivers", "driver status", "driver status <id>", "Shows driver registry values."},
    {"Services", "service list", "service list", "Lists loaded services."},
    {"Services", "service status", "service status <id>", "Shows service registry values."},
    {"Services", "service set", "service set <id> <key> <value>", "Writes a public service value."},
    {"Registry", "registry get", "registry get <path>", "Reads a public registry value."},
#if POCKET_OS_SERVICE_VIDEO
    {"Video", "video status", "video status", "Shows FPS and frame timing."},
    {"Video", "video brightness", "video brightness [5-100]", "Gets or sets display brightness."},
    {"Video", "video orientation", "video orientation [0|90|180|270]", "Gets or sets screen orientation."},
#endif
#if POCKET_OS_DRIVER_VIDEO
    {"Graphics", "gfx reset", "gfx reset", "Removes the REPL drawing overlay."},
    {"Graphics", "gfx clear", "gfx clear <color>", "Clears the drawing overlay."},
    {"Graphics", "gfx pixel", "gfx pixel <x> <y> <color>", "Draws a pixel."},
    {"Graphics", "gfx line", "gfx line <x0> <y0> <x1> <y1> <color>", "Draws a line."},
    {"Graphics", "gfx rect", "gfx rect <x> <y> <w> <h> <color>", "Draws a rectangle."},
    {"Graphics", "gfx fill_rect", "gfx fill_rect <x> <y> <w> <h> <color>", "Draws a filled rectangle."},
    {"Graphics", "gfx round_rect", "gfx round_rect <x> <y> <w> <h> <r> <color>", "Draws a rounded rectangle."},
    {"Graphics", "gfx fill_round_rect", "gfx fill_round_rect <x> <y> <w> <h> <r> <color>", "Draws a filled rounded rectangle."},
    {"Graphics", "gfx circle", "gfx circle <x> <y> <r> <color>", "Draws a circle."},
    {"Graphics", "gfx fill_circle", "gfx fill_circle <x> <y> <r> <color>", "Draws a filled circle."},
    {"Graphics", "gfx triangle", "gfx triangle <x0> <y0> <x1> <y1> <x2> <y2> <color>", "Draws a triangle."},
    {"Graphics", "gfx fill_triangle", "gfx fill_triangle <x0> <y0> <x1> <y1> <x2> <y2> <color>", "Draws a filled triangle."},
    {"Graphics", "gfx crown", "gfx crown <x> <y> [scale]", "Draws the system image."},
    {"Graphics", "gfx icon", "gfx icon <name> <x> <y> [size] [color]", "Draws a semantic system icon."},
    {"GUI", "gui label", "gui label [x y small|normal|big color] <text>", "Draws a label."},
    {"GUI", "gui panel", "gui panel <x> <y> <w> <h>", "Draws a themed panel."},
    {"GUI", "gui button", "gui button <x> <y> <w> <h> <text> [pressed|selected]", "Draws any button state."},
    {"GUI", "gui progress", "gui progress <x> <y> <w> <0-100>", "Draws a progress control."},
#endif
#if POCKET_OS_SERVICE_AUDIO
    {"Audio", "audio beep", "audio beep [hz] [ms]", "Plays a tone."},
    {"Audio", "audio mute", "audio mute [on|off|toggle]", "Gets or sets mute."},
    {"Audio", "audio volume", "audio volume [0-100]", "Gets or sets output volume."},
#endif
#if POCKET_OS_SERVICE_INPUT
    {"Input", "input status", "input status", "Shows touch and button state."},
#endif
#if POCKET_OS_SERVICE_THEME
    {"Theme", "theme", "theme [light|dark|toggle]", "Gets or sets the GUI theme."},
#endif
#if POCKET_OS_SERVICE_NETWORK
    {"Network", "network status", "network status", "Shows network status."},
    {"Network", "network scan", "network scan", "Starts a network scan."},
#endif
#if POCKET_OS_SERVICE_STORAGE
    {"Storage", "storage status", "storage status", "Shows storage status."},
#endif
#if POCKET_OS_SERVICE_POWER
    {"Power", "power status", "power status", "Shows battery status."},
#endif
#if POCKET_OS_SERVICE_DATETIME
    {"Date/time", "time get", "time get", "Shows the current time."},
#endif
#if POCKET_OS_SERVICE_ORIENTATION
    {"Motion", "motion get", "motion get", "Shows raw gyro and accelerometer values."},
    {"Orientation", "orientation get", "orientation get", "Shows mode, lock, roll and pitch."},
    {"Orientation", "orientation lock", "orientation lock [on|off|toggle]", "Gets or sets orientation lock."},
#endif
#if POCKET_OS_SERVICE_LOGGING
    {"Logging", "log tail", "log tail [count]", "Shows recent kernel log entries."},
    {"Logging", "log level", "log level [trace|debug|info|warn|error]", "Gets or sets serial log filtering."},
    {"Logging", "log serial", "log serial [on|off|toggle]", "Gets or sets serial log output."},
#endif
};

PocketOSApp* find_app(PocketOS& os, const char* id) {
    auto* state = os.state_;
    for (size_t index = 0; index < state->app_count; ++index) {
        if (equal_ci(state->apps[index].id, id)) return &state->apps[index];
    }
    return nullptr;
}

void value_text(const PocketOSValue& value, char* output, size_t capacity) {
    switch (value.type) {
        case PocketOSValueType::Bool:
            snprintf(output, capacity, "%s", value.b ? "true" : "false");
            break;
        case PocketOSValueType::Int:
            snprintf(output, capacity, "%ld", static_cast<long>(value.i));
            break;
        case PocketOSValueType::Float:
            snprintf(output, capacity, "%.3f", value.f);
            break;
        case PocketOSValueType::String:
            snprintf(output, capacity, "%s", value.s);
            break;
        default:
            snprintf(output, capacity, "-");
            break;
    }
}

void write_format(PocketOS& os, const char* format, ...) {
    char line[PocketOS::State::REPL_LINE_BYTES];
    va_list arguments;
    va_start(arguments, format);
    vsnprintf(line, sizeof(line), format, arguments);
    va_end(arguments);
    pocket_os_repl_write(os, line);
}

int command_words(const char* command) {
    int words = 0;
    bool in_word = false;
    while (command && *command) {
        if (*command == ' ') {
            in_word = false;
        } else if (!in_word) {
            ++words;
            in_word = true;
        }
        ++command;
    }
    return words;
}

bool command_matches(const PocketOSReplCommandInfo& command,
                     const Tokens& tokens) {
    int token = 0;
    size_t position = 0;
    while (command.name[position]) {
        char word[TOKEN_BYTES] = {};
        size_t length = 0;
        while (command.name[position] == ' ') ++position;
        while (command.name[position] && command.name[position] != ' ') {
            if (length + 1 < sizeof(word)) word[length++] = command.name[position];
            ++position;
        }
        if (token >= tokens.count || !equal_ci(word, tokens.value[token++])) {
            return false;
        }
    }
    return token == command_words(command.name);
}

const PocketOSReplCommandInfo* find_command(const Tokens& tokens) {
    const PocketOSReplCommandInfo* found = nullptr;
    int best_words = 0;
    for (const auto& command : COMMANDS) {
        const int words = command_words(command.name);
        if (words > best_words && command_matches(command, tokens)) {
            found = &command;
            best_words = words;
        }
    }
    return found;
}

void show_help(PocketOS& os, const char* filter) {
    const char* category = nullptr;
    char line[PocketOS::State::REPL_LINE_BYTES];
    for (const auto& command : COMMANDS) {
        if (filter && *filter && !starts_ci(command.category, filter) &&
            !starts_ci(command.name, filter)) continue;
        if (!category || !equal_ci(category, command.category)) {
            category = command.category;
            snprintf(line, sizeof(line), "%s commands:", category);
            pocket_os_repl_write(os, line);
        }
        snprintf(line, sizeof(line), "%s - %s", command.usage,
                 command.description);
        pocket_os_repl_write(os, line);
    }
}

void show_registry(PocketOS& os, const char* group, const char* id,
                   const pocketos::FixedRegistry<96>* driver,
                   const pocketos::FixedRegistry<240>* service) {
    char prefix[24];
    snprintf(prefix, sizeof(prefix), "/%s/", id);
    bool any = false;
    const size_t count = driver ? driver->size() : service->size();
    for (size_t index = 0; index < count; ++index) {
        const pocketos::RegistryEntry* entry = driver ? driver->nth(index)
                                                       : service->nth(index);
        if (!entry || !starts_ci(entry->path, prefix)) continue;
        char value[48];
        value_text(entry->value, value, sizeof(value));
        write_format(os, "%s %s = %s", group,
                     entry->path + pocketos::str_len(prefix), value);
        any = true;
    }
    if (!any) pocket_os_repl_write(os, "No values.");
}

#if POCKET_OS_DRIVER_VIDEO
void append_draw(PocketOS& os, const pocketos::ReplDrawOp& operation) {
    auto* state = os.state_;
    if (state->repl_draw_count ==
        sizeof(state->repl_draw_ops) / sizeof(state->repl_draw_ops[0])) {
        memmove(&state->repl_draw_ops[0], &state->repl_draw_ops[1],
                sizeof(state->repl_draw_ops) - sizeof(state->repl_draw_ops[0]));
        --state->repl_draw_count;
    }
    state->repl_draw_ops[state->repl_draw_count++] = operation;
    state->repl_canvas_enabled = true;
    os.invalidate();
}

bool parse_draw_numbers(const Tokens& tokens, int first, int count,
                        int* values, uint16_t& color) {
    if (tokens.count != first + count + 1) return false;
    for (int index = 0; index < count; ++index) {
        if (!parse_int(tokens.value[first + index], values[index])) return false;
    }
    return parse_color(tokens.value[first + count], color);
}
#endif

bool setting_value(PocketOSSetting& setting, const char* text) {
    if (!setting.storage || !text) return false;
    switch (setting.type) {
        case PocketOSSettingType::Bool: {
            bool value = false;
            if (!parse_bool(text, value)) return false;
            *static_cast<bool*>(setting.storage) = value;
            return true;
        }
        case PocketOSSettingType::Int: {
            int value = 0;
            if (!parse_int(text, value)) return false;
            value = pocketos::clamp_int(value, static_cast<int>(setting.minimum),
                                        static_cast<int>(setting.maximum));
            *static_cast<int*>(setting.storage) = value;
            return true;
        }
        case PocketOSSettingType::Float: {
            float value = 0.0f;
            if (!parse_float(text, value)) return false;
            *static_cast<float*>(setting.storage) = pocketos::clamp_float(
                value, setting.minimum, setting.maximum);
            return true;
        }
    }
    return false;
}

void print_setting(PocketOS& os, const PocketOSSetting& setting) {
    if (!setting.storage) return;
    switch (setting.type) {
        case PocketOSSettingType::Bool:
            write_format(os, "%s = %s", setting.key,
                         *static_cast<bool*>(setting.storage) ? "on" : "off");
            break;
        case PocketOSSettingType::Int:
            write_format(os, "%s = %d%s", setting.key,
                         *static_cast<int*>(setting.storage), setting.units);
            break;
        case PocketOSSettingType::Float:
            write_format(os, "%s = %.2f%s", setting.key,
                         *static_cast<float*>(setting.storage), setting.units);
            break;
    }
}

bool execute_command(PocketOS& os, const PocketOSReplCommandInfo& command,
                     const Tokens& tokens) {
    auto* state = os.state_;
    const char* name = command.name;
    if (equal_ci(name, "reset")) {
        pocket_os_repl_write(os, "Resetting PocketOS...");
        os.app_restart();
        return true;
    }
    if (equal_ci(name, "version")) {
        write_format(os, "PocketOS %s", pocket_os_version());
        return true;
    }
    if (equal_ci(name, "help")) {
        show_help(os, tokens.count > 1 ? tokens.value[1] : nullptr);
        return true;
    }
    if (equal_ci(name, "clear")) {
        pocket_os_repl_clear(os);
        return true;
    }
    if (equal_ci(name, "core status")) {
        pocketos::publish_core_bridge(os);
        write_format(os, "drivers %d, services %d, apps %d",
                     state->service_registry.get_int("/SYSINFO/driver_count"),
                     state->service_registry.get_int("/SYSINFO/service_count"),
                     state->service_registry.get_int("/SYSINFO/app_count"));
        write_format(os, "workload %d%%, loop %d us, draw %d us",
                     state->service_registry.get_int("/SYSINFO/workload_pct"),
                     state->service_registry.get_int("/SYSINFO/loop_us"),
                     state->service_registry.get_int("/SYSINFO/draw_us"));
        write_format(os, "state %d/%d bytes, framebuffer %d bytes",
                     state->service_registry.get_int("/SYSINFO/state_bytes"),
                     state->service_registry.get_int("/SYSINFO/state_capacity"),
                     state->service_registry.get_int("/SYSINFO/framebuffer_bytes"));
        write_format(os, "app %s, target %d FPS, animations %s",
                     state->service_registry.get_string("/SYSINFO/current_app"),
                     os.target_fps(), os.animations_enabled() ? "on" : "off");
        write_format(os, "CPU %d MHz, %d core(s), %.1f%% load",
                     state->service_registry.get_int("/SYSINFO/cpu_mhz"),
                     state->service_registry.get_int("/SYSINFO/cpu_cores", 1),
                     state->service_registry.get_float("/SYSINFO/cpu_load_pct"));
        return true;
    }
    if (equal_ci(name, "core fps")) {
        if (tokens.count > 2) {
            int fps = 0;
            if (tokens.count != 3 || !parse_int(tokens.value[2], fps) ||
                fps < 10 || fps > 60) return false;
            os.set_target_fps(fps);
        }
        write_format(os, "%d FPS", os.target_fps());
        return true;
    }
    if (equal_ci(name, "core animations")) {
        bool enabled = os.animations_enabled();
        if (tokens.count > 2) {
            if (tokens.count != 3) return false;
            if (equal_ci(tokens.value[2], "toggle")) enabled = !enabled;
            else if (!parse_bool(tokens.value[2], enabled)) return false;
            os.set_animations_enabled(enabled);
        }
        pocket_os_repl_write(os, enabled ? "on" : "off");
        return true;
    }
    if (equal_ci(name, "core mode")) {
        PocketOSCoreMode mode = os.core_mode();
        if (tokens.count > 2) {
            if (tokens.count != 3) return false;
            if (equal_ci(tokens.value[2], "one_tick")) {
                mode = PocketOSCoreMode::OneTick;
            } else if (equal_ci(tokens.value[2], "sleepy")) {
                mode = PocketOSCoreMode::SleepyCore;
            } else if (equal_ci(tokens.value[2], "no_brakes")) {
                mode = PocketOSCoreMode::NoBrakes;
            } else return false;
            os.set_core_mode(mode);
        }
        pocket_os_repl_write(os, mode == PocketOSCoreMode::OneTick
            ? "ONE_TICK" : (mode == PocketOSCoreMode::NoBrakes
                ? "NO_BRAKES" : "SLEEPY_CORE"));
        return true;
    }
    if (equal_ci(name, "app list")) {
        for (size_t index = 0; index < state->app_count; ++index) {
            write_format(os, "%s - %s", state->apps[index].id,
                         state->apps[index].description);
        }
        return true;
    }
    if (equal_ci(name, "app launch")) {
        if (tokens.count != 3 || !os.app_launch(tokens.value[2])) return false;
        pocket_os_repl_write(os, "OK.");
        return true;
    }
    if (equal_ci(name, "app next") || equal_ci(name, "app previous")) {
        if (tokens.count != 2 || !state->app_count) return false;
        const int count = static_cast<int>(state->app_count);
        const int delta = equal_ci(name, "app next") ? 1 : -1;
        const int next = (state->current_app + delta + count) % count;
        if (!os.app_launch(state->apps[next].id)) return false;
        write_format(os, "%s", state->apps[state->current_app].id);
        return true;
    }
    if (equal_ci(name, "app quick")) {
        if (tokens.count < 3) return false;
        PocketOSApp* app = find_app(os, tokens.value[2]);
        if (!app) return false;
        if (tokens.count == 3) {
            if (!app->quick_action_count) pocket_os_repl_write(os, "No quick actions.");
            for (uint8_t index = 0; index < app->quick_action_count; ++index) {
                write_format(os, "%s - %s", app->quick_actions[index].id,
                             app->quick_actions[index].description);
            }
            return true;
        }
        PocketOSQuickAction* action = nullptr;
        for (uint8_t index = 0; index < app->quick_action_count; ++index) {
            if (equal_ci(app->quick_actions[index].id, tokens.value[3])) {
                action = &app->quick_actions[index];
                break;
            }
        }
        if (!action) return false;
        PocketOSAppContext context(&os, app->id);
        if (action->kind == PocketOSQuickActionKind::Button) {
            if (action->invoke) action->invoke(context);
        } else if (action->kind == PocketOSQuickActionKind::Toggle) {
            float value = action->value ? action->value(context) : 0.0f;
            if (tokens.count > 4) {
                bool boolean = false;
                if (!parse_bool(tokens.value[4], boolean)) return false;
                value = boolean ? 1.0f : 0.0f;
            } else {
                value = value >= 0.5f ? 0.0f : 1.0f;
            }
            if (action->set_value) action->set_value(context, value);
        } else {
            float value = 0.0f;
            if (tokens.count < 5 || !parse_float(tokens.value[4], value)) return false;
            value = pocketos::clamp_float(value, action->minimum, action->maximum);
            if (action->set_value) action->set_value(context, value);
        }
        os.invalidate();
        pocket_os_repl_write(os, "OK.");
        return true;
    }
    if (equal_ci(name, "app settings") || equal_ci(name, "app setting")) {
        if (tokens.count < 3) return false;
        PocketOSApp* app = find_app(os, tokens.value[2]);
        if (!app) return false;
        if (equal_ci(name, "app settings")) {
            if (!app->setting_count) pocket_os_repl_write(os, "No settings.");
            for (uint8_t index = 0; index < app->setting_count; ++index) {
                print_setting(os, app->settings[index]);
            }
            return true;
        }
        if (tokens.count < 4) return false;
        for (uint8_t index = 0; index < app->setting_count; ++index) {
            PocketOSSetting& setting = app->settings[index];
            if (!equal_ci(setting.key, tokens.value[3])) continue;
            if (tokens.count > 4 && !setting_value(setting, tokens.value[4])) return false;
            print_setting(os, setting);
            os.invalidate();
            return true;
        }
        return false;
    }
    if (equal_ci(name, "driver list")) {
        for (size_t index = 0; index < state->driver_count; ++index) {
            write_format(os, "%s - %s", state->drivers[index].id,
                         state->drivers[index].description);
        }
        return true;
    }
    if (equal_ci(name, "driver status")) {
        if (tokens.count != 3) return false;
        show_registry(os, "DRIVER", tokens.value[2], &state->driver_registry,
                      nullptr);
        return true;
    }
    if (equal_ci(name, "service list")) {
        for (size_t index = 0; index < state->service_count; ++index) {
            write_format(os, "%s - %s", state->services[index].id,
                         state->services[index].description);
        }
        return true;
    }
    if (equal_ci(name, "service status")) {
        if (tokens.count != 3) return false;
        show_registry(os, "SERVICE", tokens.value[2], nullptr,
                      &state->service_registry);
        return true;
    }
    if (equal_ci(name, "service set")) {
        if (tokens.count != 5) return false;
        const char* service_id = nullptr;
        for (size_t index = 0; index < state->service_count; ++index) {
            if (equal_ci(state->services[index].id, tokens.value[2])) {
                service_id = state->services[index].id;
                break;
            }
        }
        if (!service_id) return false;
        os.app_service_set(service_id, tokens.value[3],
                           parse_public_value(tokens.value[4]));
        pocket_os_repl_write(os, "OK.");
        return true;
    }
    if (equal_ci(name, "registry get")) {
        if (tokens.count != 3) return false;
        PocketOSValue value;
        bool found = state->core_registry.get(tokens.value[2], value) ||
                     state->driver_registry.get(tokens.value[2], value) ||
                     state->service_registry.get(tokens.value[2], value) ||
                     state->app_registry.get(tokens.value[2], value);
        if (!found) return false;
        char output[48];
        value_text(value, output, sizeof(output));
        write_format(os, "%s = %s", tokens.value[2], output);
        return true;
    }
#if POCKET_OS_SERVICE_VIDEO
    if (equal_ci(name, "video status")) {
        write_format(os, "FPS %.1f", state->service_registry.get_float("/VIDEO/fps"));
        write_format(os, "Last frame %.1f ms",
                     state->service_registry.get_float("/VIDEO/frame_ms"));
        write_format(os, "Brightness %d%%",
                     state->service_registry.get_int("/VIDEO/brightness", 80));
        write_format(os, "Orientation %d degrees",
                     state->service_registry.get_int("/VIDEO/orientation", 0));
        return true;
    }
    if (equal_ci(name, "video brightness")) {
        if (tokens.count > 2) {
            int value = 0;
            if (!parse_int(tokens.value[2], value) || value < 5 || value > 100) return false;
            os.app_service_set("VIDEO", "brightness", PocketOSValue::integer(value));
        }
        write_format(os, "%d%%", state->service_registry.get_int(
            "/VIDEO/brightness", state->display_brightness));
        return true;
    }
    if (equal_ci(name, "video orientation")) {
        if (tokens.count > 2) {
            int value = 0;
            if (!parse_int(tokens.value[2], value) ||
                (value != 0 && value != 90 && value != 180 && value != 270)) {
                return false;
            }
            os.app_service_set("VIDEO", "orientation", PocketOSValue::integer(value));
        }
        write_format(os, "%d degrees", state->service_registry.get_int(
            "/VIDEO/orientation", state->display_orientation));
        return true;
    }
#endif
#if POCKET_OS_DRIVER_VIDEO
    if (equal_ci(name, "gfx reset")) {
        state->repl_canvas_enabled = false;
        state->repl_canvas_clear = false;
        state->repl_draw_count = 0;
        os.invalidate();
        pocket_os_repl_write(os, "OK.");
        return true;
    }
    if (equal_ci(name, "gfx clear")) {
        uint16_t color = 0;
        if (tokens.count != 3 || !parse_color(tokens.value[2], color)) return false;
        state->repl_canvas_enabled = true;
        state->repl_canvas_clear = true;
        state->repl_canvas_color = color;
        state->repl_draw_count = 0;
        os.invalidate();
        pocket_os_repl_write(os, "OK.");
        return true;
    }
    if (equal_ci(name, "gfx crown")) {
        int x = 0;
        int y = 0;
        int scale = 1;
        if ((tokens.count != 4 && tokens.count != 5) ||
            !parse_int(tokens.value[2], x) ||
            !parse_int(tokens.value[3], y) ||
            (tokens.count == 5 && !parse_int(tokens.value[4], scale)) ||
            scale < 1 || scale > 8) return false;
        pocketos::ReplDrawOp operation;
        operation.type = pocketos::ReplDrawType::Crown;
        operation.a = static_cast<int16_t>(x);
        operation.b = static_cast<int16_t>(y);
        operation.c = static_cast<int16_t>(scale);
        append_draw(os, operation);
        pocket_os_repl_write(os, "OK.");
        return true;
    }
    if (equal_ci(name, "gfx icon")) {
        if (tokens.count < 5 || tokens.count > 7) return false;
        int x=0,y=0,size=32;uint16_t color=0xFFFF;
        if(!parse_int(tokens.value[3],x)||!parse_int(tokens.value[4],y)||
           (tokens.count>5&&!parse_int(tokens.value[5],size))||
           (tokens.count>6&&!parse_color(tokens.value[6],color))||
           size<1||size>256)return false;
        pocketos::ReplDrawOp operation;operation.type=pocketos::ReplDrawType::Icon;
        operation.a=(int16_t)x;operation.b=(int16_t)y;operation.c=(int16_t)size;
        operation.color=color;pocketos::str_copy(operation.text,sizeof(operation.text),tokens.value[2]);
        append_draw(os,operation);pocket_os_repl_write(os,"OK.");return true;
    }
    if (starts_ci(name, "gfx ")) {
        pocketos::ReplDrawOp operation;
        int values[6] = {};
        uint16_t color = 0;
        if (equal_ci(name, "gfx pixel")) {
            if (!parse_draw_numbers(tokens, 2, 2, values, color)) return false;
            operation.type = pocketos::ReplDrawType::Pixel;
        } else if (equal_ci(name, "gfx line")) {
            if (!parse_draw_numbers(tokens, 2, 4, values, color)) return false;
            operation.type = pocketos::ReplDrawType::Line;
        } else if (equal_ci(name, "gfx rect") || equal_ci(name, "gfx fill_rect")) {
            if (!parse_draw_numbers(tokens, 2, 4, values, color)) return false;
            operation.type = equal_ci(name, "gfx rect")
                ? pocketos::ReplDrawType::Rect : pocketos::ReplDrawType::FillRect;
        } else if (equal_ci(name, "gfx round_rect") ||
                   equal_ci(name, "gfx fill_round_rect")) {
            if (!parse_draw_numbers(tokens, 2, 5, values, color)) return false;
            operation.type = equal_ci(name, "gfx round_rect")
                ? pocketos::ReplDrawType::RoundRect
                : pocketos::ReplDrawType::FillRoundRect;
        } else if (equal_ci(name, "gfx circle") || equal_ci(name, "gfx fill_circle")) {
            if (!parse_draw_numbers(tokens, 2, 3, values, color)) return false;
            operation.type = equal_ci(name, "gfx circle")
                ? pocketos::ReplDrawType::Circle : pocketos::ReplDrawType::FillCircle;
        } else if (equal_ci(name, "gfx triangle") ||
                   equal_ci(name, "gfx fill_triangle")) {
            if (!parse_draw_numbers(tokens, 2, 6, values, color)) return false;
            operation.type = equal_ci(name, "gfx triangle")
                ? pocketos::ReplDrawType::Triangle
                : pocketos::ReplDrawType::FillTriangle;
        } else {
            return false;
        }
        operation.a = static_cast<int16_t>(values[0]);
        operation.b = static_cast<int16_t>(values[1]);
        operation.c = static_cast<int16_t>(values[2]);
        operation.d = static_cast<int16_t>(values[3]);
        operation.e = static_cast<int16_t>(values[4]);
        operation.f = static_cast<int16_t>(values[5]);
        operation.color = color;
        append_draw(os, operation);
        pocket_os_repl_write(os, "OK.");
        return true;
    }
    if (equal_ci(name, "gui label")) {
        pocketos::ReplDrawOp operation;
        operation.type = pocketos::ReplDrawType::Text;
        operation.color = 0xFFFF;
        operation.text_size = PocketOSTextSize::Normal;
        if (tokens.count == 3) {
            operation.a = -1;
            operation.b = static_cast<int16_t>((state->graphics.height() - 32) / 2);
            pocketos::str_copy(operation.text, sizeof(operation.text), tokens.value[2]);
        } else if (tokens.count == 7) {
            int x = 0;
            int y = 0;
            if (!parse_int(tokens.value[2], x) || !parse_int(tokens.value[3], y) ||
                !parse_color(tokens.value[5], operation.color)) return false;
            if (equal_ci(tokens.value[4], "small")) operation.text_size = PocketOSTextSize::Small;
            else if (equal_ci(tokens.value[4], "normal")) operation.text_size = PocketOSTextSize::Normal;
            else if (equal_ci(tokens.value[4], "big")) operation.text_size = PocketOSTextSize::Big;
            else return false;
            operation.a = static_cast<int16_t>(x);
            operation.b = static_cast<int16_t>(y);
            pocketos::str_copy(operation.text, sizeof(operation.text), tokens.value[6]);
        } else {
            return false;
        }
        append_draw(os, operation);
        pocket_os_repl_write(os, "OK.");
        return true;
    }
    if (equal_ci(name, "gui panel") || equal_ci(name, "gui button")) {
        const bool button = equal_ci(name, "gui button");
        if ((!button && tokens.count != 6) ||
            (button && tokens.count != 7 && tokens.count != 8)) return false;
        int values[4] = {};
        for (int index = 0; index < 4; ++index) {
            if (!parse_int(tokens.value[index + 2], values[index])) return false;
        }
        pocketos::ReplDrawOp operation;
        operation.type = button ? pocketos::ReplDrawType::Button
                                : pocketos::ReplDrawType::Panel;
        operation.a = static_cast<int16_t>(values[0]);
        operation.b = static_cast<int16_t>(values[1]);
        operation.c = static_cast<int16_t>(values[2]);
        operation.d = static_cast<int16_t>(values[3]);
        if (button) {
            pocketos::str_copy(operation.text, sizeof(operation.text),
                               tokens.value[6]);
            if(tokens.count==8){if(equal_ci(tokens.value[7],"pressed"))operation.e=1;else if(equal_ci(tokens.value[7],"selected"))operation.e=2;else return false;}
        }
        append_draw(os, operation);
        pocket_os_repl_write(os, "OK.");
        return true;
    }
    if (equal_ci(name, "gui progress")) {
        if (tokens.count != 6) return false;
        int values[4] = {};
        for (int index = 0; index < 4; ++index) {
            if (!parse_int(tokens.value[index + 2], values[index])) return false;
        }
        if (values[3] < 0 || values[3] > 100) return false;
        pocketos::ReplDrawOp operation;
        operation.type = pocketos::ReplDrawType::Progress;
        operation.a = static_cast<int16_t>(values[0]);
        operation.b = static_cast<int16_t>(values[1]);
        operation.c = static_cast<int16_t>(values[2]);
        operation.d = static_cast<int16_t>(values[3]);
        append_draw(os, operation);
        pocket_os_repl_write(os, "OK.");
        return true;
    }
#endif
#if POCKET_OS_SERVICE_AUDIO
    if (equal_ci(name, "audio beep")) {
        int hz = state->ui_beep_hz;
        int duration = 24;
        if (tokens.count > 2 && !parse_int(tokens.value[2], hz)) return false;
        if (tokens.count > 3 && !parse_int(tokens.value[3], duration)) return false;
        if (tokens.count > 4 || hz <= 0 || duration <= 0) return false;
        os.app_beep(hz, duration);
        pocket_os_repl_write(os, "OK.");
        return true;
    }
    if (equal_ci(name, "audio mute")) {
        bool muted = state->service_registry.get_bool("/AUDIO/muted",
                                                       state->audio_muted);
        if (tokens.count > 2) {
            if (equal_ci(tokens.value[2], "toggle")) muted = !muted;
            else if (!parse_bool(tokens.value[2], muted)) return false;
            os.app_service_set("AUDIO", "muted", PocketOSValue::boolean(muted));
        }
        write_format(os, "%s", muted ? "muted" : "unmuted");
        return true;
    }
    if (equal_ci(name, "audio volume")) {
        int volume = state->service_registry.get_int("/AUDIO/volume",
                                                      state->audio_volume);
        if (tokens.count > 2) {
            if (tokens.count != 3 || !parse_int(tokens.value[2], volume) ||
                volume < 0 || volume > 100) return false;
            os.app_service_set("AUDIO", "volume", PocketOSValue::integer(volume));
        }
        write_format(os, "%d%%", volume);
        return true;
    }
#endif
#if POCKET_OS_SERVICE_INPUT
    if (equal_ci(name, "input status")) {
        write_format(os, "touch %s at %d,%d",
                     state->service_registry.get_bool("/INPUT/touching")
                         ? "down" : "up",
                     state->service_registry.get_int("/INPUT/x"),
                     state->service_registry.get_int("/INPUT/y"));
        write_format(os, "%d button(s), %d press(es)",
                     state->service_registry.get_int("/INPUT/button_count"),
                     state->service_registry.get_int("/INPUT/total_presses"));
        return true;
    }
#endif
#if POCKET_OS_SERVICE_THEME
    if (equal_ci(name, "theme")) {
        bool dark = state->theme_dark;
        if (tokens.count > 1) {
            if (equal_ci(tokens.value[1], "toggle")) dark = !dark;
            else if (equal_ci(tokens.value[1], "dark")) dark = true;
            else if (equal_ci(tokens.value[1], "light")) dark = false;
            else return false;
            if (dark != state->theme_dark) {
                os.app_service_set("THEME", "toggle", PocketOSValue::boolean(true));
            }
        }
        write_format(os, "%s", dark ? "DARK" : "LIGHT");
        return true;
    }
#endif
#if POCKET_OS_SERVICE_NETWORK
    if (equal_ci(name, "network status")) {
        write_format(os, "%s, %d network(s), %s (%d dBm)",
                     state->service_registry.get_bool("/NETWORK/scanning") ? "scanning" : "idle",
                     state->service_registry.get_int("/NETWORK/count"),
                     state->service_registry.get_string("/NETWORK/ssid", "-"),
                     state->service_registry.get_int("/NETWORK/rssi"));
        return true;
    }
    if (equal_ci(name, "network scan")) {
        os.app_service_set("NETWORK", "scan_request", PocketOSValue::boolean(true));
        pocket_os_repl_write(os, "Scan requested.");
        return true;
    }
#endif
#if POCKET_OS_SERVICE_STORAGE
    if (equal_ci(name, "storage status")) {
        write_format(os, "%s, %d MB available",
                     state->service_registry.get_bool("/STORAGE/ready") ? "ready" : "unavailable",
                     state->service_registry.get_int("/STORAGE/mb"));
        return true;
    }
#endif
#if POCKET_OS_SERVICE_POWER
    if (equal_ci(name, "power status")) {
        write_format(os, "%d%%, %d mV%s",
                     state->service_registry.get_int("/POWER/percent"),
                     state->service_registry.get_int("/POWER/mv"),
                     state->service_registry.get_bool("/POWER/charging") ? ", charging" : "");
        return true;
    }
#endif
#if POCKET_OS_SERVICE_DATETIME
    if (equal_ci(name, "time get")) {
        pocket_os_repl_write(os, state->service_registry.get_string(
            "/DATETIME/hhmm", "--:--"));
        return true;
    }
#endif
#if POCKET_OS_SERVICE_ORIENTATION
    if (equal_ci(name, "motion get")) {
        write_format(os, "gyro %.1f %.1f %.1f deg/s",
                     state->service_registry.get_float("/ORIENT/gx"),
                     state->service_registry.get_float("/ORIENT/gy"),
                     state->service_registry.get_float("/ORIENT/gz"));
        write_format(os, "accel %.2f %.2f %.2f g",
                     state->service_registry.get_float("/ORIENT/ax"),
                     state->service_registry.get_float("/ORIENT/ay"),
                     state->service_registry.get_float("/ORIENT/az"));
        return true;
    }
    if (equal_ci(name, "orientation get")) {
        write_format(os, "%s, %s, %d deg, roll %.1f, pitch %.1f",
                     state->service_registry.get_string(
                         "/ORIENT/detail", "PORTRAIT UP"),
                     state->service_registry.get_bool("/ORIENT/locked")
                         ? "locked" : "auto",
                     state->service_registry.get_int("/ORIENT/rotation", 0),
                     state->service_registry.get_float("/ORIENT/roll"),
                     state->service_registry.get_float("/ORIENT/pitch"));
        return true;
    }
    if (equal_ci(name, "orientation lock")) {
        bool locked = state->service_registry.get_bool("/ORIENT/locked");
        if (tokens.count > 2) {
            if (equal_ci(tokens.value[2], "toggle")) {
                locked = !locked;
            } else if (!parse_bool(tokens.value[2], locked)) {
                return false;
            }
            os.app_service_set("ORIENT", "locked",
                               PocketOSValue::boolean(locked));
        }
        pocket_os_repl_write(os, locked ? "LOCKED" : "AUTO");
        return true;
    }
#endif
#if POCKET_OS_SERVICE_LOGGING
    if (equal_ci(name, "log tail")) {
        int count = 8;
        if (tokens.count > 2 && !parse_int(tokens.value[2], count)) return false;
        count = pocketos::clamp_int(count, 1, 24);
        const int available = static_cast<int>(state->log_write_seq > 24
            ? 24 : state->log_write_seq);
        if (count > available) count = available;
        static const char* LEVELS[] = {"TRC", "DBG", "INF", "WRN", "ERR"};
        for (int age = count - 1; age >= 0; --age) {
            const uint32_t sequence = state->log_write_seq - static_cast<uint32_t>(age);
            const auto& record = state->logs[(sequence - 1) % 24];
            if (record.seq == sequence) {
                write_format(os, "%s %-8s %s", LEVELS[static_cast<int>(record.level)],
                             record.source, record.message);
            }
        }
        return true;
    }
    if (equal_ci(name, "log level")) {
        static const char* LEVELS[] = {"trace", "debug", "info", "warn", "error"};
        if (tokens.count > 2) {
            if (tokens.count != 3) return false;
            int level = -1;
            for (int index = 0; index < 5; ++index) {
                if (equal_ci(tokens.value[2], LEVELS[index])) level = index;
            }
            if (level < 0) return false;
            state->log_min_level = level;
        }
        pocket_os_repl_write(os, LEVELS[pocketos::clamp_int(
            state->log_min_level, 0, 4)]);
        return true;
    }
    if (equal_ci(name, "log serial")) {
        bool enabled = state->log_serial;
        if (tokens.count > 2) {
            if (tokens.count != 3) return false;
            if (equal_ci(tokens.value[2], "toggle")) enabled = !enabled;
            else if (!parse_bool(tokens.value[2], enabled)) return false;
            state->log_serial = enabled;
        }
        pocket_os_repl_write(os, enabled ? "on" : "off");
        return true;
    }
#endif
    return false;
}

} // namespace

const char* pocket_os_version() {
    return POCKETOS_VERSION_STRING;
}

size_t pocket_os_repl_command_count() {
    return sizeof(COMMANDS) / sizeof(COMMANDS[0]);
}

const PocketOSReplCommandInfo* pocket_os_repl_command(size_t index) {
    return index < pocket_os_repl_command_count() ? &COMMANDS[index] : nullptr;
}

void pocket_os_repl_clear(PocketOS& os) {
    auto* state = os.state_;
    state->repl_output_head = 0;
    state->repl_output_count = 0;
    memset(state->repl_output, 0, sizeof(state->repl_output));
    state->repl_dirty = true;
}

void pocket_os_repl_write(PocketOS& os, const char* text) {
    auto* state = os.state_;
    if (!text) text = "";
    do {
        char line[PocketOS::State::REPL_LINE_BYTES] = {};
        size_t length = 0;
        while (*text && *text != '\n') {
            if (length + 1 < sizeof(line)) line[length++] = *text;
            ++text;
        }
        if (*text == '\n') ++text;
        pocketos::str_copy(state->repl_output[state->repl_output_head],
                           PocketOS::State::REPL_LINE_BYTES, line);
        state->repl_output_head = (state->repl_output_head + 1) %
                                  PocketOS::State::REPL_OUTPUT_LINES;
        if (state->repl_output_count < PocketOS::State::REPL_OUTPUT_LINES) {
            ++state->repl_output_count;
        }
        if (os.platform_.repl_write) {
            os.platform_.repl_write(os.platform_.user, line);
        }
        state->repl_dirty = true;
    } while (*text);
}

size_t pocket_os_repl_output_count(const PocketOS& os) {
    return os.state_ ? os.state_->repl_output_count : 0;
}

const char* pocket_os_repl_output_line(const PocketOS& os, size_t index) {
    if (!os.state_ || index >= os.state_->repl_output_count) return nullptr;
    const size_t oldest = (os.state_->repl_output_head +
        PocketOS::State::REPL_OUTPUT_LINES - os.state_->repl_output_count) %
        PocketOS::State::REPL_OUTPUT_LINES;
    return os.state_->repl_output[(oldest + index) %
                                  PocketOS::State::REPL_OUTPUT_LINES];
}

const char* pocket_os_repl_input(const PocketOS& os) {
    return os.state_ ? os.state_->repl_input : "";
}

bool pocket_os_repl_execute(PocketOS& os, const char* line) {
    Tokens tokens;
    if (!tokenize(line, tokens)) {
        pocket_os_repl_write(os, "ERROR: invalid quoting or too many arguments.");
        return false;
    }
    if (!tokens.count) return true;
    write_format(os, "> %s", line);
    if (tokens.count == 1 && equal_ci(tokens.value[0], "?")) {
        show_help(os, nullptr);
        return true;
    }
    const PocketOSReplCommandInfo* command = find_command(tokens);
    if (!command || !execute_command(os, *command, tokens)) {
        pocket_os_repl_write(os, "ERROR: invalid command or arguments. Type ? for help.");
        return false;
    }
    return true;
}

bool pocket_os_repl_execute_script(PocketOS& os, const char* script) {
    if (!script) return false;
    while (*script) {
        char line[PocketOS::State::REPL_LINE_BYTES] = {};
        size_t length = 0;
        bool overflow = false;
        while (*script && *script != '\n') {
            if (*script != '\r') {
                if (length + 1 < sizeof(line)) line[length++] = *script;
                else overflow = true;
            }
            ++script;
        }
        if (*script == '\n') ++script;
        if (overflow) {
            pocket_os_repl_write(os, "ERROR: script line is too long.");
            return false;
        }
        if (!pocket_os_repl_execute(os, line)) return false;
    }
    return true;
}

bool pocket_os_repl_execute_package(PocketOS& os, const char* package,
                                    size_t size) {
    if (!package || size == 0 || size > POCKETOS_POS_MAX_BYTES) {
        pocket_os_repl_write(os, "ERROR: invalid or oversized .pos package.");
        return false;
    }
    char bounded[POCKETOS_POS_MAX_BYTES + 1] = {};
    for (size_t i = 0; i < size; ++i) {
        if (package[i] == 0) {
            pocket_os_repl_write(os, "ERROR: malformed .pos package.");
            return false;
        }
        bounded[i] = package[i];
    }

    const char* cursor = bounded;
    while (*cursor) {
        char line[PocketOS::State::REPL_LINE_BYTES] = {};
        size_t length = 0;
        bool overflow = false;
        while (*cursor && *cursor != '\n') {
            if (*cursor != '\r') {
                if (length + 1 < sizeof(line)) line[length++] = *cursor;
                else overflow = true;
            }
            ++cursor;
        }
        if (*cursor == '\n') ++cursor;
        if (overflow) {
            pocket_os_repl_write(os, "ERROR: .pos line is too long.");
            return false;
        }
        const char* command = line;
        while (*command == ' ' || *command == '\t') ++command;
        if (!*command || *command == '#') continue;
        const bool graphics = command[0] == 'g' && command[1] == 'f' &&
            command[2] == 'x' && (command[3] == ' ' || command[3] == '\t');
        const bool gui = command[0] == 'g' && command[1] == 'u' &&
            command[2] == 'i' && (command[3] == ' ' || command[3] == '\t');
        if (!graphics && !gui) {
            pocket_os_repl_write(os,
                "ERROR: .pos command is outside the graphics/GUI subset.");
            return false;
        }
        if (!pocket_os_repl_execute(os, line)) return false;
    }
    return true;
}

namespace pocketos {

void init_repl(PocketOS& os) {
    auto* state = S(&os);
    if (P(&os).repl_framebuffer && P(&os).repl_width && P(&os).repl_height) {
        size_t capacity = 0;
        uint16_t* framebuffer = P(&os).repl_framebuffer(P(&os).user, &capacity);
        state->repl_graphics.attach(framebuffer, capacity, P(&os).repl_width,
                                    P(&os).repl_height);
    }
    pocket_os_repl_clear(os);
    pocket_os_repl_write(os, "OK.");
}

void update_repl(PocketOS& os) {
    auto* state = S(&os);
    if (state->hw.repl_history_delta && state->repl_history_count) {
        if (state->repl_history_cursor < 0) {
            state->repl_history_cursor =
                static_cast<int>(state->repl_history_count);
        }
        state->repl_history_cursor = clamp_int(
            state->repl_history_cursor + state->hw.repl_history_delta,
            0, static_cast<int>(state->repl_history_count));
        if (state->repl_history_cursor ==
            static_cast<int>(state->repl_history_count)) {
            state->repl_input[0] = 0;
        } else {
            str_copy(state->repl_input, sizeof(state->repl_input),
                     state->repl_history[state->repl_history_cursor]);
        }
        state->repl_input_length = strlen(state->repl_input);
        state->repl_dirty = true;
    }
    for (uint8_t count = 0; count < state->hw.repl_backspace_count; ++count) {
        if (state->repl_input_length) {
            state->repl_input[--state->repl_input_length] = 0;
            state->repl_dirty = true;
        }
    }
    for (uint8_t index = 0; index < state->hw.repl_text_length; ++index) {
        const char value = state->hw.repl_text[index];
        if (value >= 32 && state->repl_input_length + 1 < sizeof(state->repl_input)) {
            state->repl_input[state->repl_input_length++] = value;
            state->repl_input[state->repl_input_length] = 0;
            state->repl_dirty = true;
        }
    }
    for (uint8_t count = 0; count < state->hw.repl_submit_count; ++count) {
        if (state->repl_input_length) {
            if (state->repl_history_count == POCKETOS_REPL_HISTORY_CAPACITY) {
                memmove(state->repl_history[0], state->repl_history[1],
                        sizeof(state->repl_history) -
                        sizeof(state->repl_history[0]));
                --state->repl_history_count;
            }
            str_copy(state->repl_history[state->repl_history_count++],
                     PocketOS::State::REPL_LINE_BYTES, state->repl_input);
            pocket_os_repl_execute(os, state->repl_input);
        }
        state->repl_history_cursor = -1;
        state->repl_input_length = 0;
        state->repl_input[0] = 0;
        state->repl_dirty = true;
    }
    state->hw.repl_backspace_count = 0;
    state->hw.repl_text_length = 0;
    state->hw.repl_text[0] = 0;
    state->hw.repl_submit_count = 0;
    state->hw.repl_history_delta = 0;
    render_repl_console(os);
}

void render_repl_console(PocketOS& os) {
    auto* state = S(&os);
    if (!state->repl_dirty || !state->repl_graphics.ready() ||
        !P(&os).repl_blit_rgb565) return;

    Graphics& graphics = state->repl_graphics;
    const int width = graphics.width();
    const int height = graphics.height();
    const uint16_t background = rgb565(17, 21, 24);
    const uint16_t panel = rgb565(27, 33, 37);
    const uint16_t border = rgb565(67, 79, 85);
    const uint16_t foreground = rgb565(226, 236, 232);
    const uint16_t accent = rgb565(54, 201, 142);
    const int margin = 12;
    const int input_height = 50;
    const int output_height = height - margin * 3 - input_height;

    graphics.begin_frame();
    graphics.clear(background);
    graphics.round_rect(margin, margin, width - margin * 2, output_height,
                        8, panel, true);
    graphics.round_rect(margin, margin, width - margin * 2, output_height,
                        8, border, false);
    graphics.round_rect(margin, height - margin - input_height,
                        width - margin * 2, input_height, 8, panel, true);
    graphics.round_rect(margin, height - margin - input_height,
                        width - margin * 2, input_height, 8, accent, false);

    const int line_height = graphics.text_height(PocketOSTextSize::Small) + 3;
    const int visible = (output_height - 20) / line_height;
    const int count = static_cast<int>(state->repl_output_count);
    const int first = count > visible ? count - visible : 0;
    int y = margin + 10;
    for (int index = first; index < count; ++index) {
        graphics.text(margin + 10, y, PocketOSTextSize::Small, foreground,
                      pocket_os_repl_output_line(os, static_cast<size_t>(index)));
        y += line_height;
    }
    graphics.text(margin + 10, height - margin - input_height + 13,
                  PocketOSTextSize::Small, accent, ">");
    graphics.text(margin + 30, height - margin - input_height + 13,
                  PocketOSTextSize::Small, foreground, state->repl_input);
    const int cursor_x = margin + 30 +
        graphics.text_width(state->repl_input, PocketOSTextSize::Small);
    graphics.fill_rect(cursor_x, height - margin - input_height + 12,
                       2, graphics.text_height(PocketOSTextSize::Small), accent);

    P(&os).repl_blit_rgb565(P(&os).user, graphics.pixels(), width, height);
    state->repl_dirty = false;
}

void render_repl_overlay(PocketOS& os) {
    auto* state = S(&os);
    if (!state->repl_canvas_enabled) return;
    Graphics& graphics = state->graphics;
    if (state->repl_canvas_clear) graphics.clear(state->repl_canvas_color);
    for (size_t index = 0; index < state->repl_draw_count; ++index) {
        const ReplDrawOp& operation = state->repl_draw_ops[index];
        switch (operation.type) {
            case ReplDrawType::Pixel:
                graphics.pixel(operation.a, operation.b, operation.color);
                break;
            case ReplDrawType::Line:
                graphics.line(operation.a, operation.b, operation.c, operation.d,
                              operation.color);
                break;
            case ReplDrawType::Rect:
                graphics.rect(operation.a, operation.b, operation.c, operation.d,
                              operation.color);
                break;
            case ReplDrawType::FillRect:
                graphics.fill_rect(operation.a, operation.b, operation.c, operation.d,
                                   operation.color);
                break;
            case ReplDrawType::RoundRect:
                graphics.round_rect(operation.a, operation.b, operation.c,
                                    operation.d, operation.e, operation.color,
                                    false);
                break;
            case ReplDrawType::FillRoundRect:
                graphics.round_rect(operation.a, operation.b, operation.c,
                                    operation.d, operation.e, operation.color,
                                    true);
                break;
            case ReplDrawType::Circle:
                graphics.circle(operation.a, operation.b, operation.c, operation.color);
                break;
            case ReplDrawType::FillCircle:
                graphics.fill_circle(operation.a, operation.b, operation.c,
                                     operation.color);
                break;
            case ReplDrawType::Triangle:
                graphics.triangle(operation.a, operation.b, operation.c,
                                  operation.d, operation.e, operation.f,
                                  operation.color);
                break;
            case ReplDrawType::FillTriangle:
                graphics.fill_triangle(operation.a, operation.b, operation.c,
                                       operation.d, operation.e, operation.f,
                                       operation.color);
                break;
            case ReplDrawType::Text: {
                int x = operation.a;
                if (x < 0) {
                    x = (graphics.width() - graphics.text_width(
                        operation.text, operation.text_size)) / 2;
                }
                graphics.text(x, operation.b, operation.text_size,
                              operation.color, operation.text);
                break;
            }
            case ReplDrawType::Crown:
                graphics.image(pocket_os_crown_image(), operation.a,
                               operation.b, operation.c, 0xFFFF);
                break;
            case ReplDrawType::Icon:
                graphics.image_scaled(pocket_os_app_icon(operation.text),
                    operation.a,operation.b,operation.c,operation.c,operation.color);
                break;
            case ReplDrawType::Panel:
                gui_panel(os, operation.a, operation.b, operation.c,
                          operation.d, 20, true);
                break;
            case ReplDrawType::Button:
                gui_button(os, operation.a, operation.b, operation.c,
                           operation.d, operation.text, operation.e==1,
                           operation.e==2);
                break;
            case ReplDrawType::Progress:
                gui_progress(os, operation.a, operation.b, operation.c,
                             operation.d / 100.0f,
                             os.theme_color(ThemeAccentHigh), true);
                break;
        }
    }
}

} // namespace pocketos
