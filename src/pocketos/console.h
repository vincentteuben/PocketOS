//
//  ####   ###   #### #   # ##### #####  ###   ####
//  #   # #   # #     #  #  #       #   #   # #
//  ####  #   # #     ###   ####    #   #   #  ###
//  #     #   # #     #  #  #       #   #   #     #
//  #      ###   #### #   # #####   #    ###  ####
//
//  PocketOS - pocketos - console
//

#pragma once

// Includes
#include <stddef.h>

#include "pocketos/version.h"

class PocketOS;

constexpr size_t POCKETOS_CONSOLE_HISTORY_CAPACITY = 16;
constexpr size_t POCKETOS_CONSOLE_LINE_BYTES = 96;

// ============================================================================
// PocketOS kernel CONSOLE
// ============================================================================
// The CONSOLE is owned by Core. Platforms transport keystrokes and, optionally,
// provide a second RGB565 framebuffer; applications can inspect the same state.
// Commands are registered at compile time beside their owning capability:
// disabled drivers/services/apps are therefore absent from generated help.
//
//   keyboard / serial              Core                   displays
//          |                        |                         |
//          +--> PlatformState --> parse/execute --> history -+
//                                      |                     |
//                                      +--> registries       +--> SDL CONSOLE
//                                      +--> draw overlay     +--> CONSOLE app
//
// Parsing is allocation-free and supports quoted arguments and shell-style
// comments. A hexadecimal color such as #00ff80 or #ffff is a value, not a
// comment. This is intentionally suitable for future line-oriented scripts.
// ============================================================================

struct PocketOSConsoleCommandInfo {
    const char* category = nullptr;
    const char* name = nullptr;
    const char* usage = nullptr;
    const char* description = nullptr;
};

const char* pocket_os_version();
size_t pocket_os_console_command_count();
const PocketOSConsoleCommandInfo* pocket_os_console_command( size_t index );

bool pocket_os_console_execute( PocketOS& os, const char* line );
// Executes newline-separated commands through the exact interactive parser.
// Execution stops on the first malformed line and never allocates memory.
bool pocket_os_console_execute_script( PocketOS& os, const char* script );
// .pos packages are bounded runtime scripts restricted to graphics and GUI
// commands. They are not native applications and carry no signature in 1.0.
bool pocket_os_console_execute_package( PocketOS& os, const char* package, size_t size );
void pocket_os_console_write( PocketOS& os, const char* text );
void pocket_os_console_clear( PocketOS& os );
size_t pocket_os_console_output_count( const PocketOS& os );
const char* pocket_os_console_output_line( const PocketOS& os, size_t index );
const char* pocket_os_console_input( const PocketOS& os );
