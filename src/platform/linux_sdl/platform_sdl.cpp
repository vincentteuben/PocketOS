//
//  #     ##### #   # #   # #   #  #### ####  #
//  #       #   ##  # #   #  # #  #     #   # #
//  #       #   # # # #   #   #    ###  #   # #
//  #       #   #  ## #   #  # #      # #   # #
//  ##### ##### #   #  ###  #   # ####  ####  #####
//
//  PocketOS - linux sdl - platform sdl
//

// Includes
#include "pocketos/platform.h"
#include "pocketos/settings.h"

#if !defined( ARDUINO_ARCH_ESP32 ) && !defined( POCKET_OS_PLATFORM_GTEST )

// ============================================================================
// PocketOS portable desktop / SDL2 platform (Linux, macOS and Windows)
// ============================================================================
// Deliberately does not include SDL headers.  The tiny ABI subset below is
// sufficient for PocketOS and SDL2 is loaded dynamically at runtime.
//
// Why?  A normal Ubuntu desktop often already has the SDL2 runtime installed
// even when libsdl2-dev is not.  This target therefore compiles with plain
// clang++ and only needs libSDL2-2.0.so.0 at runtime.
// ============================================================================

#include <algorithm>
#include <chrono>
#include <csignal>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cerrno>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <thread>
#include <string>
#include <vector>
#if defined( _WIN32 )
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <dlfcn.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <netdb.h>
#include <unistd.h>
#endif

namespace {

using Uint8 = unsigned char;
using Uint16 = unsigned short;
using Uint32 = unsigned int;
using Sint32 = int;
using Sint64 = long long;
using SDL_AudioDeviceID = Uint32;
using SDL_AudioFormat = Uint16;

struct SDL_Window;
struct SDL_Renderer;
struct SDL_Texture;

struct SDL_Rect {
    int x, y, w, h;
};

struct SDL_DisplayMode {
    Uint32 format;
    int w, h, refresh_rate;
    void* driverdata;
};

struct SDL_Keysym {
    int scancode;
    Sint32 sym;
    Uint16 mod;
    Uint32 unused;
};

struct SDL_KeyboardEvent {
    Uint32 type, timestamp, windowID;
    Uint8 state, repeat, padding2, padding3;
    SDL_Keysym keysym;
};

struct SDL_TextInputEvent {
    Uint32 type, timestamp, windowID;
    char text[32];
};

struct SDL_WindowEvent {
    Uint32 type, timestamp, windowID;
    Uint8 event, padding1, padding2, padding3;
    Sint32 data1, data2;
};

struct SDL_MouseMotionEvent {
    Uint32 type, timestamp, windowID, which, state;
    Sint32 x, y, xrel, yrel;
};

struct SDL_MouseButtonEvent {
    Uint32 type, timestamp, windowID, which;
    Uint8 button, state, clicks, padding1;
    Sint32 x, y;
};

struct SDL_TouchFingerEvent {
    Uint32 type, timestamp;
    Sint64 touchId, fingerId;
    float x, y, dx, dy, pressure;
    Uint32 windowID;
};

union SDL_Event {
    Uint32 type;
    SDL_KeyboardEvent key;
    SDL_TextInputEvent text;
    SDL_WindowEvent window;
    SDL_MouseMotionEvent motion;
    SDL_MouseButtonEvent button;
    SDL_TouchFingerEvent tfinger;
    Uint8 padding[56];
};

static_assert( sizeof( SDL_Event ) == 56, "SDL2 event ABI mismatch" );

using SDL_AudioCallback = void ( * )( void*, Uint8*, int );

struct SDL_AudioSpec {
    int freq;
    SDL_AudioFormat format;
    Uint8 channels;
    Uint8 silence;
    Uint16 samples;
    Uint16 padding;
    Uint32 size;
    SDL_AudioCallback callback;
    void* userdata;
};

constexpr Uint32 SDL_INIT_AUDIO = 0x00000010u;
constexpr Uint32 SDL_INIT_VIDEO = 0x00000020u;
constexpr Uint32 SDL_INIT_EVENTS = 0x00004000u;
constexpr Uint32 SDL_WINDOW_SHOWN = 0x00000004u;
constexpr int SDL_WINDOWPOS_CENTERED = 0x2FFF0000;
constexpr Uint32 SDL_RENDERER_ACCELERATED = 0x00000002u;
constexpr Uint32 SDL_RENDERER_PRESENTVSYNC = 0x00000004u;
constexpr Uint32 SDL_PIXELFORMAT_RGB565 = 0x15151002u;
constexpr int SDL_TEXTUREACCESS_STREAMING = 1;
constexpr SDL_AudioFormat AUDIO_S16SYS = 0x8010u;
constexpr int SDL_AUDIO_ALLOW_FREQUENCY_CHANGE = 0x00000001;

constexpr Uint32 SDL_QUIT = 0x100;
constexpr Uint32 SDL_WINDOWEVENT = 0x200;
constexpr Uint32 SDL_KEYDOWN = 0x300;
constexpr Uint32 SDL_KEYUP = 0x301;
constexpr Uint32 SDL_TEXTINPUT = 0x303;
constexpr Uint32 SDL_MOUSEMOTION = 0x400;
constexpr Uint32 SDL_MOUSEBUTTONDOWN = 0x401;
constexpr Uint32 SDL_MOUSEBUTTONUP = 0x402;
constexpr Uint32 SDL_FINGERDOWN = 0x700;
constexpr Uint32 SDL_FINGERUP = 0x701;
constexpr Uint32 SDL_FINGERMOTION = 0x702;
constexpr Uint8 SDL_BUTTON_LEFT = 1;
constexpr Uint8 SDL_BUTTON_RIGHT = 3;
constexpr Uint8 SDL_WINDOWEVENT_CLOSE = 14;

constexpr Sint32 SDLK_ESCAPE = 27;
constexpr Sint32 SDLK_BACKSPACE = 8;
constexpr Sint32 SDLK_RETURN = 13;
constexpr Sint32 SDLK_q = 'q';
constexpr Sint32 SDLK_LEFT = 1073741904;
constexpr Sint32 SDLK_RIGHT = 1073741903;
constexpr Sint32 SDLK_DOWN = 1073741905;
constexpr Sint32 SDLK_UP = 1073741906;
constexpr Sint32 SDLK_i = 'i';
constexpr Sint32 SDLK_j = 'j';
constexpr Sint32 SDLK_k = 'k';
constexpr Sint32 SDLK_l = 'l';
constexpr Sint32 SDLK_w = 'w';
constexpr Sint32 SDLK_a = 'a';
constexpr Sint32 SDLK_s = 's';
constexpr Sint32 SDLK_d = 'd';
constexpr Sint32 SDLK_e = 'e';
constexpr Sint32 SDLK_f = 'f';
constexpr Sint32 SDLK_r = 'r';
constexpr Sint32 SDLK_SPACE = ' ';

struct SDLApi {
#if defined( _WIN32 )
    HMODULE library = nullptr;
#else
    void* library = nullptr;
#endif

    int ( *Init )( Uint32 ) = nullptr;
    void ( *Quit )() = nullptr;
    const char* ( *GetError )() = nullptr;
    void ( *Delay )( Uint32 ) = nullptr;

    SDL_Window* ( *CreateWindow )( const char*, int, int, int, int, Uint32 ) = nullptr;
    Uint32 ( *GetWindowID )( SDL_Window* ) = nullptr;
    void ( *SetWindowSize )( SDL_Window*, int, int ) = nullptr;
    void ( *SetWindowTitle )( SDL_Window*, const char* ) = nullptr;
    int ( *GetCurrentDisplayMode )( int, SDL_DisplayMode* ) = nullptr;
    void ( *DestroyWindow )( SDL_Window* ) = nullptr;
    SDL_Renderer* ( *CreateRenderer )( SDL_Window*, int, Uint32 ) = nullptr;
    void ( *DestroyRenderer )( SDL_Renderer* ) = nullptr;
    SDL_Texture* ( *CreateTexture )( SDL_Renderer*, Uint32, int, int, int ) = nullptr;
    void ( *DestroyTexture )( SDL_Texture* ) = nullptr;
    int ( *UpdateTexture )( SDL_Texture*, const SDL_Rect*, const void*, int ) = nullptr;
    int ( *SetTextureColorMod )( SDL_Texture*, Uint8, Uint8, Uint8 ) = nullptr;
    int ( *RenderClear )( SDL_Renderer* ) = nullptr;
    int ( *RenderCopy )( SDL_Renderer*, SDL_Texture*, const SDL_Rect*, const SDL_Rect* ) = nullptr;
    int ( *RenderCopyEx )(
        SDL_Renderer*, SDL_Texture*, const SDL_Rect*, const SDL_Rect*, double, const void*, int ) = nullptr;
    void ( *RenderPresent )( SDL_Renderer* ) = nullptr;
    int ( *PollEvent )( SDL_Event* ) = nullptr;
    void ( *StartTextInput )() = nullptr;
    void ( *StopTextInput )() = nullptr;

    SDL_AudioDeviceID ( *OpenAudioDevice )(
        const char*, int, const SDL_AudioSpec*, SDL_AudioSpec*, int ) = nullptr;
    void ( *CloseAudioDevice )( SDL_AudioDeviceID ) = nullptr;
    void ( *PauseAudioDevice )( SDL_AudioDeviceID, int ) = nullptr;
    int ( *QueueAudio )( SDL_AudioDeviceID, const void*, Uint32 ) = nullptr;
    Uint32 ( *DequeueAudio )( SDL_AudioDeviceID, void*, Uint32 ) = nullptr;
    Uint32 ( *GetQueuedAudioSize )( SDL_AudioDeviceID ) = nullptr;
    void ( *ClearQueuedAudio )( SDL_AudioDeviceID ) = nullptr;

    bool load() {
#if defined( _WIN32 )
        const char* candidates[] = { "SDL2.dll", nullptr };
        for ( int i = 0; candidates[i] && !library; ++i )
            library = LoadLibraryA( candidates[i] );
#elif defined( __APPLE__ )
        const char* candidates[] = {
            "libSDL2-2.0.0.dylib", "libSDL2.dylib", "/Library/Frameworks/SDL2.framework/SDL2", nullptr };
        for ( int i = 0; candidates[i] && !library; ++i )
            library = dlopen( candidates[i], RTLD_NOW | RTLD_LOCAL );
#else
        const char* candidates[] = { "libSDL2-2.0.so.0", "libSDL2.so", nullptr };
        for ( int i = 0; candidates[i] && !library; ++i )
            library = dlopen( candidates[i], RTLD_NOW | RTLD_LOCAL );
#endif
        if ( !library ) return false;

#if defined( _WIN32 )
#define LOAD_SDL( field, name ) do { field=reinterpret_cast<decltype(field)>(GetProcAddress(library,name)); if(!field)return false; } while(0)
#else
#define LOAD_SDL( field, name ) do { field=reinterpret_cast<decltype(field)>(dlsym(library,name)); if(!field)return false; } while(0)
#endif
        LOAD_SDL( Init, "SDL_Init" );
        LOAD_SDL( Quit, "SDL_Quit" );
        LOAD_SDL( GetError, "SDL_GetError" );
        LOAD_SDL( Delay, "SDL_Delay" );
        LOAD_SDL( CreateWindow, "SDL_CreateWindow" );
        LOAD_SDL( GetWindowID, "SDL_GetWindowID" );
        LOAD_SDL( SetWindowSize, "SDL_SetWindowSize" );
        LOAD_SDL( SetWindowTitle, "SDL_SetWindowTitle" );
        LOAD_SDL( GetCurrentDisplayMode, "SDL_GetCurrentDisplayMode" );
        LOAD_SDL( DestroyWindow, "SDL_DestroyWindow" );
        LOAD_SDL( CreateRenderer, "SDL_CreateRenderer" );
        LOAD_SDL( DestroyRenderer, "SDL_DestroyRenderer" );
        LOAD_SDL( CreateTexture, "SDL_CreateTexture" );
        LOAD_SDL( DestroyTexture, "SDL_DestroyTexture" );
        LOAD_SDL( UpdateTexture, "SDL_UpdateTexture" );
        LOAD_SDL( SetTextureColorMod, "SDL_SetTextureColorMod" );
        LOAD_SDL( RenderClear, "SDL_RenderClear" );
        LOAD_SDL( RenderCopy, "SDL_RenderCopy" );
        LOAD_SDL( RenderCopyEx, "SDL_RenderCopyEx" );
        LOAD_SDL( RenderPresent, "SDL_RenderPresent" );
        LOAD_SDL( PollEvent, "SDL_PollEvent" );
        LOAD_SDL( StartTextInput, "SDL_StartTextInput" );
        LOAD_SDL( StopTextInput, "SDL_StopTextInput" );
        LOAD_SDL( OpenAudioDevice, "SDL_OpenAudioDevice" );
        LOAD_SDL( CloseAudioDevice, "SDL_CloseAudioDevice" );
        LOAD_SDL( PauseAudioDevice, "SDL_PauseAudioDevice" );
        LOAD_SDL( QueueAudio, "SDL_QueueAudio" );
        LOAD_SDL( DequeueAudio, "SDL_DequeueAudio" );
        LOAD_SDL( GetQueuedAudioSize, "SDL_GetQueuedAudioSize" );
        LOAD_SDL( ClearQueuedAudio, "SDL_ClearQueuedAudio" );
#undef LOAD_SDL
        return true;
    }

    ~SDLApi() {
#if defined( _WIN32 )
        if ( library ) FreeLibrary( library );
#else
        if ( library ) dlclose( library );
#endif
    }
};

// Native portrait dimensions; a landscape target starts at orientation 90.
#ifndef POCKETOS_SDL_PORTRAIT_WIDTH
#define POCKETOS_SDL_PORTRAIT_WIDTH 368
#define POCKETOS_SDL_PORTRAIT_HEIGHT 448
#endif
constexpr int portrait_width = POCKETOS_SDL_PORTRAIT_WIDTH;
constexpr int portrait_height = POCKETOS_SDL_PORTRAIT_HEIGHT;

constexpr int device_width( int orientation ) {
    return orientation % 180 ? portrait_height : portrait_width;
}

constexpr int device_height( int orientation ) {
    return orientation % 180 ? portrait_width : portrait_height;
}

struct LinuxSDLState {
    static constexpr int CONSOLE_WIDTH = 720;
    static constexpr int CONSOLE_HEIGHT = 560;
    SDLApi sdl;
    SDL_Window* window = nullptr;
    SDL_Renderer* renderer = nullptr;
    SDL_Texture* texture = nullptr;
    SDL_Window* console_window = nullptr;
    SDL_Renderer* console_renderer = nullptr;
    SDL_Texture* console_texture = nullptr;
    Uint32 window_id = 0;
    Uint32 console_window_id = 0;
    SDL_AudioDeviceID audio_out = 0;
    SDL_AudioDeviceID audio_in = 0;
    int audio_rate = 44100, capture_rate = 16000;
    void ( *stream_render )( void*, int16_t*, size_t ) = nullptr;
    void* stream_user = nullptr;
    const int16_t* loop_samples = nullptr;
    size_t loop_frames = 0;
    uint64_t loop_pos = 0;
    uint32_t loop_rate = 0;
    uint8_t loop_channels = 0;
    void ( *capture_receive )( void*, const int16_t*, size_t, uint32_t ) = nullptr;
    void* capture_user = nullptr;
    int volume = 70;
    int brightness = 80;
    int orientation = POCKETOS_DEFAULT_ORIENTATION;
    bool quit = false;
    bool key_i = false, key_j = false, key_k = false, key_l = false;
    bool key_w = false, key_a = false, key_s = false, key_d = false;
    bool right_mouse = false, right_mouse_dragged = false;
    uint32_t scan_finish_ms = 0;
    uint32_t title_epoch_ms = 0;
    uint32_t title_frame_count = 0;
    PocketOSPlatformState* state = nullptr;
    std::vector<uint16_t> framebuffer;
    std::vector<uint16_t> console_framebuffer;

    using Clock = std::chrono::steady_clock;
    Clock::time_point start = Clock::now();

    uint32_t ms() const {
        return (uint32_t)std::chrono::duration_cast<std::chrono::milliseconds>( Clock::now() - start )
            .count();
    }

    uint32_t us() const {
        return (uint32_t)std::chrono::duration_cast<std::chrono::microseconds>( Clock::now() - start )
            .count();
    }
};

LinuxSDLState PLATFORM;
volatile std::sig_atomic_t STOP_REQUESTED = 0;

void request_stop( int ) {
    STOP_REQUESTED = 1;
}

void platform_shutdown( void* ) {
    auto& s = PLATFORM;
    if ( s.audio_in && s.sdl.CloseAudioDevice ) s.sdl.CloseAudioDevice( s.audio_in );
    if ( s.audio_out && s.sdl.CloseAudioDevice ) s.sdl.CloseAudioDevice( s.audio_out );
    if ( s.texture && s.sdl.DestroyTexture ) s.sdl.DestroyTexture( s.texture );
    if ( s.console_texture && s.sdl.DestroyTexture ) s.sdl.DestroyTexture( s.console_texture );
    if ( s.renderer && s.sdl.DestroyRenderer ) s.sdl.DestroyRenderer( s.renderer );
    if ( s.console_renderer && s.sdl.DestroyRenderer ) s.sdl.DestroyRenderer( s.console_renderer );
    if ( s.window && s.sdl.DestroyWindow ) s.sdl.DestroyWindow( s.window );
    if ( s.console_window && s.sdl.DestroyWindow ) s.sdl.DestroyWindow( s.console_window );
    if ( s.sdl.StopTextInput ) s.sdl.StopTextInput();
    if ( s.sdl.Quit ) s.sdl.Quit();
#if defined( _WIN32 )
    WSACleanup();
#endif
    s.audio_in = 0;
    s.audio_out = 0;
    s.texture = nullptr;
    s.renderer = nullptr;
    s.window = nullptr;
    s.console_texture = nullptr;
    s.console_renderer = nullptr;
    s.console_window = nullptr;
}

void set_touch( PocketOSPlatformState& st, int x, int y, bool down ) {
    auto& s = PLATFORM;
    const int width = device_width( s.orientation );
    const int height = device_height( s.orientation );

    if ( s.orientation == 180 ) {
        x = width - 1 - x;
        y = height - 1 - y;
    }

    st.touch_x = (uint16_t)std::clamp( x, 0, width - 1 );
    st.touch_y = (uint16_t)std::clamp( y, 0, height - 1 );
    st.touching = down;
}

bool platform_init( void*, PocketOSPlatformState* state ) {
    auto& s = PLATFORM;
    s.state = state;
    s.quit = false;
    STOP_REQUESTED = 0;
    std::signal( SIGINT, request_stop );
    std::signal( SIGTERM, request_stop );
    s.start = LinuxSDLState::Clock::now();
    s.title_epoch_ms = 0;
    s.title_frame_count = 0;
    s.framebuffer.assign( static_cast<size_t>( portrait_width ) * portrait_height, 0 );
    s.console_framebuffer.assign(
        static_cast<size_t>( LinuxSDLState::CONSOLE_WIDTH ) * LinuxSDLState::CONSOLE_HEIGHT, 0 );
#if defined( _WIN32 )
    WSADATA winsock{};
    if ( WSAStartup( MAKEWORD( 2, 2 ), &winsock ) != 0 ) return false;
#endif

    if ( !s.sdl.load() ) {
        std::fprintf(
            stderr, "PocketOS SDL: SDL2 runtime not found (SDL2.dll, dylib/framework, or libSDL2.so).\n" );
        return false;
    }

    if ( s.sdl.Init( SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_EVENTS ) != 0 ) {
        std::fprintf( stderr, "PocketOS SDL: SDL_Init failed: %s\n", s.sdl.GetError() );
        return false;
    }

    int window_x = SDL_WINDOWPOS_CENTERED;
    int window_y = SDL_WINDOWPOS_CENTERED;
    int console_x = SDL_WINDOWPOS_CENTERED;
    int console_y = SDL_WINDOWPOS_CENTERED;
    SDL_DisplayMode display{};

    if ( s.sdl.GetCurrentDisplayMode( 0, &display ) == 0 &&
        display.w >= LinuxSDLState::CONSOLE_WIDTH + 32 + device_width( s.orientation ) + 40 ) {
        const int total_width = LinuxSDLState::CONSOLE_WIDTH + 32 + device_width( s.orientation );
        console_x = std::max( 24, ( display.w - total_width ) / 2 );
        console_y = std::max( 24, ( display.h - LinuxSDLState::CONSOLE_HEIGHT ) / 2 );
        window_x = console_x + LinuxSDLState::CONSOLE_WIDTH + 32;
        window_y = std::max( 24, ( display.h - device_height( s.orientation ) ) / 2 );
    }

    s.window = s.sdl.CreateWindow( "PocketOS - Desktop SDL", window_x, window_y,
        device_width( s.orientation ), device_height( s.orientation ), SDL_WINDOW_SHOWN );

    if ( !s.window ) {
        std::fprintf( stderr, "PocketOS SDL: CreateWindow failed: %s\n", s.sdl.GetError() );
        return false;
    }

    s.renderer = s.sdl.CreateRenderer( s.window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC );
    if ( !s.renderer ) s.renderer = s.sdl.CreateRenderer( s.window, -1, 0 );

    if ( !s.renderer ) {
        std::fprintf( stderr, "PocketOS SDL: CreateRenderer failed: %s\n", s.sdl.GetError() );
        return false;
    }

    s.texture = s.sdl.CreateTexture( s.renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING,
        device_width( s.orientation ), device_height( s.orientation ) );

    if ( !s.texture ) {
        std::fprintf( stderr, "PocketOS SDL: CreateTexture RGB565 failed: %s\n", s.sdl.GetError() );
        return false;
    }

    s.console_window = s.sdl.CreateWindow( "PocketOS Console", console_x, console_y,
        LinuxSDLState::CONSOLE_WIDTH, LinuxSDLState::CONSOLE_HEIGHT, SDL_WINDOW_SHOWN );

    if ( !s.console_window ) {
        std::fprintf( stderr, "PocketOS SDL: Create CONSOLE window failed: %s\n", s.sdl.GetError() );
        return false;
    }

    s.console_renderer =
        s.sdl.CreateRenderer( s.console_window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC );
    if ( !s.console_renderer ) s.console_renderer = s.sdl.CreateRenderer( s.console_window, -1, 0 );

    if ( !s.console_renderer ) {
        std::fprintf( stderr, "PocketOS SDL: Create CONSOLE renderer failed: %s\n", s.sdl.GetError() );
        return false;
    }

    s.console_texture = s.sdl.CreateTexture( s.console_renderer, SDL_PIXELFORMAT_RGB565,
        SDL_TEXTUREACCESS_STREAMING, LinuxSDLState::CONSOLE_WIDTH, LinuxSDLState::CONSOLE_HEIGHT );

    if ( !s.console_texture ) {
        std::fprintf( stderr, "PocketOS SDL: Create CONSOLE texture failed: %s\n", s.sdl.GetError() );
        return false;
    }

    s.window_id = s.sdl.GetWindowID( s.window );
    s.console_window_id = s.sdl.GetWindowID( s.console_window );
    s.sdl.StartTextInput();

    state->video_ready = true;
    state->touch_ready = true;
    state->buttons_ready = true;
    state->imu_ready = true;
    state->rtc_ready = true;
    state->power_ready = true;
    state->storage_ready = true;
    state->network_ready = true;
    state->serial_ready = true;
    state->battery_percent = 100;
    state->battery_mv = 4200;
    state->usb_power = true;
    state->charging = false;

    const unsigned cores = std::thread::hardware_concurrency();
    state->cpu_cores = (uint8_t)std::clamp<unsigned>( cores ? cores : 1, 1, 255 );

    std::error_code storage_error;
    const auto space = std::filesystem::space( ".", storage_error );

    if ( !storage_error ) {
        state->storage_mb = (uint32_t)( space.available / ( 1024ull * 1024ull ) );
        state->storage_total_mb = pocket_os_storage_mib( space.capacity );
        state->storage_free_mb = pocket_os_storage_mib( space.available );
    }

    SDL_AudioSpec wanted{};
    SDL_AudioSpec got{};

    wanted.freq = 44100;
    wanted.format = AUDIO_S16SYS;
    wanted.channels = 2;
    wanted.samples = 512;
    s.audio_out = s.sdl.OpenAudioDevice( nullptr, 0, &wanted, &got, 0 );

    if ( s.audio_out ) {
        s.audio_rate = got.freq ? got.freq : wanted.freq;
        s.sdl.PauseAudioDevice( s.audio_out, 0 );
        state->audio_ready = true;
    }

    SDL_AudioSpec capture_got{};
    wanted.channels = 1;
    wanted.freq = 16000;
    s.audio_in = s.sdl.OpenAudioDevice( nullptr, 1, &wanted, &capture_got, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE );

    if ( s.audio_in ) {
        s.capture_rate = capture_got.freq;
        s.sdl.PauseAudioDevice( s.audio_in, 0 );
    }

    std::puts( "PocketOS Desktop SDL controls:" );
    std::puts( "  mouse / touch     = touchscreen" );
    std::puts( "  LEFT / RIGHT      = hardware buttons" );
    std::puts( "  I J K L           = simulated IMU motion" );
    std::puts( "  W A S D           = semantic movement axes" );
    std::puts( "  right-mouse drag  = semantic look" );
    std::puts( "  Space / F / E     = jump / break / place" );
    std::puts( "  1..6 / R          = select block / new world" );
    std::puts( "  ESC / Q           = quit" );
    std::puts( "  CONSOLE window       = type commands, Enter executes" );
    std::puts( "" );
    return true;
}

void update_rtc( PocketOSPlatformState& st ) {
    const std::time_t now = std::time( nullptr );
    std::tm local{};
#if defined( _WIN32 )
    localtime_s( &local, &now );
#else
    localtime_r( &now, &local );
#endif
    st.rtc_year = static_cast<uint16_t>( local.tm_year + 1900 );
    st.rtc_month = static_cast<uint8_t>( local.tm_mon + 1 );
    st.rtc_day = static_cast<uint8_t>( local.tm_mday );
    st.rtc_hour = local.tm_hour;
    st.rtc_minute = local.tm_min;
    st.rtc_second = local.tm_sec;
}

void update_imu( PocketOSPlatformState& st ) {
    auto& s = PLATFORM;
    const float step = 0.55f;

    st.accel_x = ( s.key_l ? step : 0.0f ) - ( s.key_j ? step : 0.0f );
    st.accel_y = ( s.key_k ? step : 0.0f ) - ( s.key_i ? step : 0.0f );

    const float horizontal = st.accel_x * st.accel_x + st.accel_y * st.accel_y;
    st.accel_z = std::sqrt( std::max( 0.05f, 1.0f - horizontal ) );

    const float gyro_step = 90.0f;
    st.gyro_x = ( s.key_k ? gyro_step : 0.0f ) - ( s.key_i ? gyro_step : 0.0f );
    st.gyro_y = ( s.key_l ? gyro_step : 0.0f ) - ( s.key_j ? gyro_step : 0.0f );
    st.gyro_z = ( ( s.key_i && s.key_l ) ? gyro_step : 0.0f ) - ( ( s.key_k && s.key_j ) ? gyro_step : 0.0f );
}

void update_microphone( PocketOSPlatformState& st ) {
    auto& s = PLATFORM;

    if ( !s.audio_in ) {
        st.microphone_level *= 0.9f;
        return;
    }

    int peak = 0;

    for ( unsigned block = 0; block < 16; ++block ) {
        const Uint32 queued = s.sdl.GetQueuedAudioSize( s.audio_in );
        if ( queued < sizeof( short ) ) break;

        int16_t samples[512];
        const Uint32 got =
            s.sdl.DequeueAudio( s.audio_in, samples, std::min<Uint32>( queued, sizeof( samples ) ) );

        if ( !got ) break;

        for ( Uint32 i = 0; i < got / sizeof( short ); ++i )
            peak = std::max( peak, std::abs( (int)samples[i] ) );

        if ( s.capture_receive )
            s.capture_receive( s.capture_user, samples, got / sizeof( short ), uint32_t( s.capture_rate ) );
    }

    const float level = std::min( 1.0f, peak / 32768.0f );
    st.microphone_level = st.microphone_level * 0.72f + level * 0.28f;
}

bool stream_pcm( void*, void ( *render )( void*, int16_t*, size_t ), void* user ) {
    auto& s = PLATFORM;
    if ( render && !s.audio_out ) return false;
    s.stream_render = render;
    s.stream_user = render ? user : nullptr;
    s.loop_samples = nullptr;
    if ( s.audio_out ) s.sdl.ClearQueuedAudio( s.audio_out );
    return true;
}

bool capture_pcm( void*, void ( *receive )( void*, const int16_t*, size_t, uint32_t ), void* user ) {
    auto& s = PLATFORM;
    if ( receive && !s.audio_in ) return false;
    if ( s.audio_in ) s.sdl.ClearQueuedAudio( s.audio_in );
    s.capture_receive = receive;
    s.capture_user = receive ? user : nullptr;
    return true;
}

bool loop_pcm( void*, const int16_t* samples, size_t frames, uint32_t rate, uint8_t channels ) {
    auto& s = PLATFORM;

    if ( samples &&
        ( !s.audio_out || s.stream_render || !frames || frames > 1048576 || rate < 8000 || rate > 192000 ||
            ( channels != 1 && channels != 2 ) ) )
        return false;

    s.loop_samples = samples;
    s.loop_frames = frames;
    s.loop_pos = 0;
    s.loop_rate = rate;
    s.loop_channels = channels;
    if ( s.audio_out ) s.sdl.ClearQueuedAudio( s.audio_out );
    return true;
}

void pump_stream() {
    auto& s = PLATFORM;
    if ( ( !s.stream_render && !s.loop_samples ) || !s.audio_out ) return;

    for ( unsigned i = 0; i < 8 && s.sdl.GetQueuedAudioSize( s.audio_out ) < 2048u * 4u; ++i ) {
        int16_t pcm[512];

        if ( s.stream_render )
            s.stream_render( s.stream_user, pcm, 256 );
        else
            for ( unsigned f = 0; f < 256; ++f ) {
                const auto idx = ( s.loop_pos / 44100 ) * s.loop_channels;
                pcm[f * 2] = s.loop_samples[idx];
                pcm[f * 2 + 1] = s.loop_samples[idx + ( s.loop_channels == 2 )];
                s.loop_pos = ( s.loop_pos + s.loop_rate ) % ( uint64_t( s.loop_frames ) * 44100 );
            }

        for ( auto& v : pcm )
            v = int16_t( int( v ) * s.volume / 100 );

        if ( s.sdl.QueueAudio( s.audio_out, pcm, sizeof pcm ) != 0 ) break;
    }
}

void platform_update( void*, PocketOSPlatformState* state ) {
    auto& s = PLATFORM;
    state->hardware_keyboard = true; // desktop SDL2 backend has no presence API
    state->console_text_length = 0;
    state->console_text[0] = 0;
    state->console_backspace_count = 0;
    state->console_submit_count = 0;
    state->console_history_delta = 0;

    SDL_Event e{};

    while ( s.sdl.PollEvent( &e ) ) {
        switch ( e.type ) {
        case SDL_QUIT:
            s.quit = true;
            break;
        case SDL_WINDOWEVENT:
            if ( e.window.event == SDL_WINDOWEVENT_CLOSE ) s.quit = true;
            break;
        case SDL_MOUSEBUTTONDOWN:
            if ( e.button.windowID == s.window_id && e.button.button == SDL_BUTTON_LEFT ) {
                set_touch( *state, e.button.x, e.button.y, true );
            } else if ( e.button.windowID == s.window_id && e.button.button == SDL_BUTTON_RIGHT ) {
                s.right_mouse = true;
                s.right_mouse_dragged = false;
            }
            break;
        case SDL_MOUSEBUTTONUP:
            if ( e.button.windowID == s.window_id && e.button.button == SDL_BUTTON_LEFT ) {
                set_touch( *state, e.button.x, e.button.y, false );
            } else if ( e.button.windowID == s.window_id && e.button.button == SDL_BUTTON_RIGHT ) {
                if ( s.right_mouse && !s.right_mouse_dragged ) ++state->secondary_count;
                s.right_mouse = false;
            }
            break;
        case SDL_MOUSEMOTION:
            if ( e.motion.windowID == s.window_id && state->touching )
                set_touch( *state, e.motion.x, e.motion.y, true );
            if ( e.motion.windowID == s.window_id && s.right_mouse ) {
                const int dx = std::clamp( (int)state->look_delta_x + e.motion.xrel, -32767, 32767 );
                const int dy = std::clamp( (int)state->look_delta_y + e.motion.yrel, -32767, 32767 );

                state->look_delta_x = (int16_t)dx;
                state->look_delta_y = (int16_t)dy;
                s.right_mouse_dragged =
                    s.right_mouse_dragged || std::abs( e.motion.xrel ) + std::abs( e.motion.yrel ) > 1;
                ++state->look_sequence;
            }
            break;
        case SDL_FINGERDOWN:
        case SDL_FINGERMOTION:
            set_touch( *state, (int)( e.tfinger.x * ( device_width( s.orientation ) ) ),
                (int)( e.tfinger.y * ( device_height( s.orientation ) ) ), true );
            break;
        case SDL_FINGERUP:
            set_touch( *state, (int)( e.tfinger.x * ( device_width( s.orientation ) ) ),
                (int)( e.tfinger.y * ( device_height( s.orientation ) ) ), false );
            break;
        case SDL_KEYDOWN:
            if ( e.key.windowID == s.window_id && state->field_text_focus ) {
                switch ( e.key.keysym.sym ) {
                case SDLK_BACKSPACE:
                    state->enqueue_text_key( TextKeyErase );
                    break;
                case SDLK_RETURN:
                    state->enqueue_text_key( TextKeySubmit );
                    break;
                case SDLK_ESCAPE:
                    state->enqueue_text_key( TextKeyCancel );
                    break;
                case SDLK_LEFT:
                    state->enqueue_text_key( TextKeyLeft );
                    break;
                case SDLK_RIGHT:
                    state->enqueue_text_key( TextKeyRight );
                    break;
                case SDLK_UP:
                    state->enqueue_text_key( TextKeyUp );
                    break;
                case SDLK_DOWN:
                    state->enqueue_text_key( TextKeyDown );
                    break;
                default:
                    break;
                }
                break;
            }
            if ( e.key.repeat ) break;
            if ( e.key.windowID == s.console_window_id || state->text_input_focus ) {
                if ( e.key.keysym.sym == SDLK_BACKSPACE && state->console_backspace_count < 255 )
                    ++state->console_backspace_count;
                else if ( e.key.keysym.sym == SDLK_RETURN && state->console_submit_count < 255 )
                    ++state->console_submit_count;
                else if ( e.key.keysym.sym == SDLK_UP )
                    state->console_history_delta = -1;
                else if ( e.key.keysym.sym == SDLK_DOWN )
                    state->console_history_delta = 1;
                else if ( e.key.keysym.sym == SDLK_ESCAPE ) {
                    state->console_text_length = 0;
                    state->console_text[0] = 0;
                }
                break;
            }
            if ( e.key.keysym.sym == SDLK_ESCAPE || e.key.keysym.sym == SDLK_q )
                s.quit = true;
            else if ( e.key.keysym.sym == SDLK_LEFT )
                ++state->button_left_count;
            else if ( e.key.keysym.sym == SDLK_RIGHT )
                ++state->button_right_count;
            else if ( e.key.keysym.sym == SDLK_i )
                s.key_i = true;
            else if ( e.key.keysym.sym == SDLK_j )
                s.key_j = true;
            else if ( e.key.keysym.sym == SDLK_k )
                s.key_k = true;
            else if ( e.key.keysym.sym == SDLK_l )
                s.key_l = true;
            else if ( e.key.keysym.sym == SDLK_w )
                s.key_w = true;
            else if ( e.key.keysym.sym == SDLK_a )
                s.key_a = true;
            else if ( e.key.keysym.sym == SDLK_s )
                s.key_s = true;
            else if ( e.key.keysym.sym == SDLK_d )
                s.key_d = true;
            else if ( e.key.keysym.sym == SDLK_SPACE )
                ++state->jump_count;
            else if ( e.key.keysym.sym == SDLK_f )
                ++state->primary_count;
            else if ( e.key.keysym.sym == SDLK_e )
                ++state->secondary_count;
            else if ( e.key.keysym.sym == SDLK_r )
                ++state->reset_count;
            else if ( e.key.keysym.sym >= '1' && e.key.keysym.sym <= '6' ) {
                state->selected_slot = (int8_t)( e.key.keysym.sym - '1' );
                ++state->select_count;
            }
            break;
        case SDL_TEXTINPUT:
            if ( e.text.windowID == s.window_id && state->field_text_focus ) {
                for ( size_t i = 0; e.text.text[i]; ++i )
                    if ( e.text.text[i] >= 32 && e.text.text[i] <= 126 )
                        state->enqueue_text_key( e.text.text[i] );
                break;
            }
            if ( e.text.windowID == s.console_window_id || state->text_input_focus ) {
                for ( size_t i = 0; e.text.text[i] &&
                      static_cast<size_t>( state->console_text_length ) + 1 < sizeof( state->console_text );
                      ++i ) {
                    state->console_text[state->console_text_length++] = e.text.text[i];
                }
                state->console_text[state->console_text_length] = 0;
            }
            break;
        case SDL_KEYUP:
            if ( e.key.keysym.sym == SDLK_i )
                s.key_i = false;
            else if ( e.key.keysym.sym == SDLK_j )
                s.key_j = false;
            else if ( e.key.keysym.sym == SDLK_k )
                s.key_k = false;
            else if ( e.key.keysym.sym == SDLK_l )
                s.key_l = false;
            else if ( e.key.keysym.sym == SDLK_w )
                s.key_w = false;
            else if ( e.key.keysym.sym == SDLK_a )
                s.key_a = false;
            else if ( e.key.keysym.sym == SDLK_s )
                s.key_s = false;
            else if ( e.key.keysym.sym == SDLK_d )
                s.key_d = false;
            break;
        default:
            break;
        }
    }

    update_rtc( *state );
    update_imu( *state );
    update_microphone( *state );
    pump_stream();
    state->move_x = ( s.key_d ? 1.0f : 0.0f ) - ( s.key_a ? 1.0f : 0.0f );
    state->move_y = ( s.key_w ? 1.0f : 0.0f ) - ( s.key_s ? 1.0f : 0.0f );
    state->look_x = ( s.key_l ? 1.0f : 0.0f ) - ( s.key_j ? 1.0f : 0.0f );
    state->look_y = ( s.key_k ? 1.0f : 0.0f ) - ( s.key_i ? 1.0f : 0.0f );

    if ( state->wifi_scanning && s.scan_finish_ms && s.ms() >= s.scan_finish_ms ) {
        state->wifi_scanning = false;
        state->wifi_count = 3;
        state->wifi_rssi = -42;
        std::strncpy( state->wifi_ssid, "PocketOS-Lab", sizeof( state->wifi_ssid ) - 1 );
        state->wifi_ssid[sizeof( state->wifi_ssid ) - 1] = 0;
        s.scan_finish_ms = 0;
    }
}

uint16_t* video_framebuffer( void*, size_t* capacity ) {
    auto& s = PLATFORM;
    if ( capacity ) *capacity = s.framebuffer.size();
    return s.framebuffer.data();
}

uint16_t* console_framebuffer( void*, size_t* capacity ) {
    auto& s = PLATFORM;
    if ( capacity ) *capacity = s.console_framebuffer.size();
    return s.console_framebuffer.data();
}

void video_blit_rgb565( void*, int x, int y, int w, int h, const uint16_t* pixels, int stride ) {
    auto& s = PLATFORM;
    if ( !s.texture || !s.renderer || !pixels || w <= 0 || h <= 0 ) return;

    SDL_Rect rect{ x, y, w, h };
    const uint32_t t0 = s.us();

    s.sdl.UpdateTexture( s.texture, &rect, pixels, stride * (int)sizeof( uint16_t ) );
    s.sdl.RenderClear( s.renderer );

    if ( s.orientation != 180 ) {
        s.sdl.RenderCopy( s.renderer, s.texture, nullptr, nullptr );
    } else {
        s.sdl.RenderCopyEx( s.renderer, s.texture, nullptr, nullptr, (double)s.orientation, nullptr, 0 );
    }

    s.sdl.RenderPresent( s.renderer );
    ++s.title_frame_count;

    const uint32_t now = s.ms();
    const uint32_t title_elapsed = now - s.title_epoch_ms;

    if ( title_elapsed >= 1000 && s.sdl.SetWindowTitle ) {
        char title[64];
        const float fps = s.title_frame_count * 1000.0f / title_elapsed;

        std::snprintf( title, sizeof( title ), "PocketOS - %.1f FPS", fps );
        s.sdl.SetWindowTitle( s.window, title );
        s.title_epoch_ms = now;
        s.title_frame_count = 0;
    }

    if ( s.state ) {
        s.state->video_blit_us = s.us() - t0;
        s.state->video_bytes_last = (uint32_t)w * (uint32_t)h * 2u;
        s.state->video_regions_last = 1;
    }
}

void video_brightness( void*, int percent ) {
    auto& s = PLATFORM;
    s.brightness = std::clamp( percent, 5, 100 );

    if ( s.texture && s.sdl.SetTextureColorMod ) {
        const Uint8 v = (Uint8)( 255 * s.brightness / 100 );
        s.sdl.SetTextureColorMod( s.texture, v, v, v );
    }
}

void video_orientation( void*, int degrees ) {
    auto& s = PLATFORM;
    s.orientation = degrees;

    if ( s.window && s.sdl.SetWindowSize ) {
        s.sdl.SetWindowSize( s.window, device_width( degrees ), device_height( degrees ) );
    }

    if ( s.renderer && s.sdl.DestroyTexture && s.sdl.CreateTexture ) {
        if ( s.texture ) s.sdl.DestroyTexture( s.texture );

        const int width = device_width( degrees );
        const int height = device_height( degrees );

        s.texture = s.sdl.CreateTexture(
            s.renderer, SDL_PIXELFORMAT_RGB565, SDL_TEXTUREACCESS_STREAMING, width, height );
    }
}

void console_blit_rgb565( void*, const uint16_t* pixels, int width, int height ) {
    auto& s = PLATFORM;

    if ( !s.console_texture || !s.console_renderer || !pixels || width != LinuxSDLState::CONSOLE_WIDTH ||
        height != LinuxSDLState::CONSOLE_HEIGHT )
        return;

    s.sdl.UpdateTexture( s.console_texture, nullptr, pixels, width * (int)sizeof( uint16_t ) );
    s.sdl.RenderClear( s.console_renderer );
    s.sdl.RenderCopy( s.console_renderer, s.console_texture, nullptr, nullptr );
    s.sdl.RenderPresent( s.console_renderer );
}

void audio_volume( void*, int percent ) {
    PLATFORM.volume = std::clamp( percent, 0, 100 );
}

void audio_tone( void*, int hz, int duration_ms ) {
    auto& s = PLATFORM;
    if ( s.stream_render || s.loop_samples || !s.audio_out || hz <= 0 || duration_ms <= 0 ) return;

    const int frames = std::max( 1, s.audio_rate * duration_ms / 1000 );
    std::vector<short> pcm( (size_t)frames * 2 );
    const double step = 6.28318530717958647692 * (double)hz / (double)s.audio_rate;
    const double amp = 11000.0 * (double)s.volume / 100.0;

    for ( int i = 0; i < frames; ++i ) {
        const double envelope = std::min( 1.0, std::min( i / 120.0, ( frames - i ) / 160.0 ) );
        pcm[(size_t)i * 2] = pcm[(size_t)i * 2 + 1] =
            (short)( std::sin( step * i ) * amp * std::max( 0.0, envelope ) );
    }

    s.sdl.ClearQueuedAudio( s.audio_out );
    s.sdl.QueueAudio( s.audio_out, pcm.data(), (Uint32)( pcm.size() * sizeof( short ) ) );
}

bool audio_play_pcm_s16(
    void*, const int16_t* samples, size_t frame_count, uint32_t sample_rate, uint8_t channels ) {
    auto& s = PLATFORM;

    if ( s.stream_render || s.loop_samples || !s.audio_out || !samples || !frame_count || !sample_rate ||
        ( channels != 1 && channels != 2 ) )
        return false;

    const size_t output_frames =
        std::max<size_t>( 1, (size_t)( (uint64_t)frame_count * (uint32_t)s.audio_rate / sample_rate ) );
    std::vector<short> pcm( output_frames * 2 );
    auto source_sample = [&]( size_t frame, unsigned channel ) {
        if ( frame >= frame_count ) frame = frame_count - 1;
        if ( channels == 1 ) return (int)samples[frame];
        return int( samples[frame * 2 + channel] );
    };

    for ( size_t i = 0; i < output_frames; ++i ) {
        const uint64_t position = (uint64_t)i * sample_rate;
        const size_t source = (size_t)( position / (uint32_t)s.audio_rate );
        const uint32_t fraction = (uint32_t)( position % (uint32_t)s.audio_rate );

        for ( unsigned ch = 0; ch < 2; ++ch ) {
            const int first = source_sample( source, ch );
            const int second = source_sample( source + 1, ch );
            const int interpolated =
                first + (int)( ( (int64_t)( second - first ) * fraction ) / (uint32_t)s.audio_rate );

            pcm[i * 2 + ch] = (short)( interpolated * s.volume / 100 );
        }
    }

    s.sdl.ClearQueuedAudio( s.audio_out );
    return s.sdl.QueueAudio( s.audio_out, pcm.data(), (Uint32)( pcm.size() * sizeof( short ) ) ) == 0;
}

void network_scan( void* ) {
    auto& s = PLATFORM;
    if ( !s.state ) return;
    s.state->wifi_scanning = true;
    s.state->wifi_count = 0;
    s.scan_finish_ms = s.ms() + 650;
}

bool safe_storage_path( const char* path ) {
    return path && path[0] && path[0] != '/' && !std::strstr( path, ".." );
}

bool storage_read( void*, const char* path, void* out, size_t capacity, size_t* size ) {
    if ( size ) *size = 0;
    if ( !safe_storage_path( path ) || !out ) return false;

    FILE* f = std::fopen( path, "rb" );
    if ( !f ) return false;

    const size_t got = std::fread( out, 1, capacity, f );
    const bool ok = !std::ferror( f );

    std::fclose( f );
    if ( size ) *size = got;
    return ok;
}

PocketOSStorageReadResult storage_read_checked( void*, const char* path, void* out, size_t cap, size_t* n ) {
    using R = PocketOSStorageReadResult;
    if ( n ) *n = 0;
    if ( !safe_storage_path( path ) || !out || !n || !cap ) return R::InvalidArgument;

    FILE* f = std::fopen( path, "rb" );
    if ( !f ) return errno == ENOENT ? R::Missing : R::IoError;
    *n = std::fread( out, 1, cap, f );

    const int next = std::fgetc( f );
    const bool error = std::ferror( f );

    std::fclose( f );
    return error ? R::IoError : next != EOF ? R::BufferTooSmall : R::Ok;
}

bool storage_write( void*, const char* path, const void* data, size_t size ) {
    if ( !safe_storage_path( path ) || ( !data && size ) ) return false;

    std::error_code error;
    std::filesystem::create_directories( "apps", error );
    if ( error ) return false;
        // Create a unique temp file in the same directory; the previous file
        // remains intact until the complete new content has been closed.
#if defined( _WIN32 )
    auto directory = std::filesystem::path( path ).parent_path().string();
    if ( directory.empty() ) directory = ".";
    char temporary[MAX_PATH] = {};
    if ( !GetTempFileNameA( directory.c_str(), "pos", 0, temporary ) ) return false;
    FILE* f = std::fopen( temporary, "wb" );
#else
    std::string pattern = std::string( path ) + ".tmp.XXXXXX";
    char* temporary = pattern.data();
    const int fd = mkstemp( temporary );
    if ( fd < 0 ) return false;
    FILE* f = fdopen( fd, "wb" );
    if ( !f ) close( fd );
#endif
    bool ok = false;

    if ( f ) {
        ok = ( !size || std::fwrite( data, 1, size, f ) == size ) && std::fflush( f ) == 0;
#if !defined( _WIN32 )
        if ( ok ) ok = fsync( fileno( f ) ) == 0;
#endif
        if ( std::fclose( f ) != 0 ) ok = false;
    }
#if defined( _WIN32 )
    if ( ok ) ok = MoveFileExA( temporary, path, MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH ) != 0;
#else
    if ( ok ) ok = std::rename( temporary, path ) == 0;
#endif
    if ( !ok ) std::remove( temporary );
    return ok;
}

void basic64( const char* input, char* out, size_t capacity ) {
    static const char t[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    size_t used = 0;
    const size_t n = std::strlen( input );

    for ( size_t i = 0; i < n && used + 4 < capacity; i += 3 ) {
        const unsigned a = (unsigned char)input[i];
        const unsigned b = i + 1 < n ? (unsigned char)input[i + 1] : 0;
        const unsigned c = i + 2 < n ? (unsigned char)input[i + 2] : 0;
        const unsigned v = ( a << 16 ) | ( b << 8 ) | c;

        out[used++] = t[( v >> 18 ) & 63];
        out[used++] = t[( v >> 12 ) & 63];
        out[used++] = i + 1 < n ? t[( v >> 6 ) & 63] : '=';
        out[used++] = i + 2 < n ? t[v & 63] : '=';
    }

    if ( capacity ) out[std::min( used, capacity - 1 )] = 0;
}

int network_http( void*, const char* method, const char* url, const char* body, char* out, size_t capacity ) {
    if ( out && capacity ) out[0] = 0;
    if ( !method || !url || std::strncmp( url, "http://", 7 ) != 0 ) return -2;

    char authority[128] = {}, path[512] = "/", credentials[96] = {};
    const char* start = url + 7;
    const char* slash = std::strchr( start, '/' );
    const size_t authority_len = slash ? static_cast<size_t>( slash - start ) : std::strlen( start );

    if ( authority_len == 0 || authority_len >= sizeof( authority ) ||
        ( slash && std::strlen( slash ) >= sizeof( path ) ) )
        return -2;

    std::memcpy( authority, start, authority_len );
    if ( slash ) std::snprintf( path, sizeof( path ), "%s", slash );

    char* at = std::strchr( authority, '@' );
    char* host = authority;

    if ( at ) {
        *at = 0;

        const size_t n = std::strlen( authority );
        if ( n >= sizeof( credentials ) ) return -2;
        std::memcpy( credentials, authority, n + 1 );
        host = at + 1;
    }

    char port[8] = "80";
    char* colon = std::strrchr( host, ':' );

    if ( colon ) {
        *colon = 0;
        if ( std::strlen( colon + 1 ) >= sizeof( port ) ) return -2;
        std::memcpy( port, colon + 1, std::strlen( colon + 1 ) + 1 );
    }

    char auth[160] = {};

    if ( credentials[0] ) {
        char encoded[132];
        basic64( credentials, encoded, sizeof( encoded ) );
        std::snprintf( auth, sizeof( auth ), "Authorization: Basic %s\r\n", encoded );
    }

    char request[1024];
    const size_t body_size = body ? std::strlen( body ) : 0;
    const int request_size = std::snprintf( request, sizeof( request ),
        "%s %s HTTP/1.0\r\nHost: %s\r\n%sContent-Length: %zu\r\nConnection: close\r\n\r\n%s", method, path,
        host, auth, body_size, body ? body : "" );

    if ( request_size <= 0 || static_cast<size_t>( request_size ) >= sizeof( request ) ) return -5;

    addrinfo hints{};
    hints.ai_socktype = SOCK_STREAM;

    addrinfo* addresses = nullptr;
    if ( getaddrinfo( host, port, &hints, &addresses ) != 0 ) return -3;
#if defined( _WIN32 )
    SOCKET fd = INVALID_SOCKET;
    for ( addrinfo* a = addresses; a; a = a->ai_next ) {
        fd = socket( a->ai_family, a->ai_socktype, a->ai_protocol );
        if ( fd != INVALID_SOCKET && connect( fd, a->ai_addr, (int)a->ai_addrlen ) == 0 ) break;
        if ( fd != INVALID_SOCKET ) closesocket( fd );
        fd = INVALID_SOCKET;
    }
#else
    int fd = -1;
    for ( addrinfo* a = addresses; a; a = a->ai_next ) {
        fd = socket( a->ai_family, a->ai_socktype, a->ai_protocol );
        if ( fd >= 0 && connect( fd, a->ai_addr, a->ai_addrlen ) == 0 ) break;
        if ( fd >= 0 ) close( fd );
        fd = -1;
    }
#endif
    freeaddrinfo( addresses );
#if defined( _WIN32 )
    if ( fd == INVALID_SOCKET ) return -4;
    DWORD timeout = 3000;
    setsockopt( fd, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char*>( &timeout ), sizeof( timeout ) );
#else
    if ( fd < 0 ) return -4;
    timeval timeout{ 3, 0 };
    setsockopt( fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof( timeout ) );
#endif
    if ( send( fd, request, request_size, 0 ) != request_size ) {
#if defined( _WIN32 )
        closesocket( fd );
#else
        close( fd );
#endif
        return -5;
    }

    char response[4096];
    size_t total = 0;

    while ( total + 1 < sizeof( response ) ) {
        const int got = recv( fd, response + total, (int)( sizeof( response ) - total - 1 ), 0 );
        if ( got <= 0 ) break;
        total += (size_t)got;
    }
#if defined( _WIN32 )
    closesocket( fd );
#else
    close( fd );
#endif
    response[total] = 0;

    int status = 0;
    std::sscanf( response, "HTTP/%*s %d", &status );

    const char* payload = std::strstr( response, "\r\n\r\n" );
    payload = payload ? payload + 4 : "";
    if ( out && capacity ) std::snprintf( out, capacity, "%s", payload );
    return status ? status : -6;
}

void serial_write( void*, const char* text ) {
    if ( text && *text ) {
        std::printf( "%s\n", text );
        std::fflush( stdout );
    }
}

void restart( void* ) {
#if defined( __linux__ )
    char exe[4096];
    const ssize_t n = readlink( "/proc/self/exe", exe, sizeof( exe ) - 1 );
    if ( n > 0 ) {
        exe[n] = 0;
        platform_shutdown( nullptr );
        execl( exe, exe, (char*)nullptr );
    }
#endif
    std::exit( 0 );
}

bool should_quit( void* ) {
    return PLATFORM.quit || STOP_REQUESTED != 0;
}

uint32_t milliseconds( void* ) {
    return PLATFORM.ms();
}

uint32_t microseconds( void* ) {
    return PLATFORM.us();
}

uint64_t microseconds64( void* ) {
    return static_cast<uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>( LinuxSDLState::Clock::now() - PLATFORM.start )
            .count() );
}

void delay_ms( void*, uint32_t ms ) {
    if ( PLATFORM.sdl.Delay ) PLATFORM.sdl.Delay( ms );
}

} // namespace


PocketOSPlatform pocket_os_platform_default() {
    PocketOSPlatform p;
    p.video_width = device_width( POCKETOS_DEFAULT_ORIENTATION );
    p.video_height = device_height( POCKETOS_DEFAULT_ORIENTATION );
    p.init = platform_init;
    p.shutdown = platform_shutdown;
    p.update = platform_update;
    p.millis = milliseconds;
    p.micros = microseconds;
    p.monotonic_micros = microseconds64;
    p.delay_ms = delay_ms;
    p.video_framebuffer = video_framebuffer;
    p.video_blit_rgb565 = video_blit_rgb565;
    p.video_brightness = video_brightness;
    p.video_orientation = video_orientation;
    p.console_width = LinuxSDLState::CONSOLE_WIDTH;
    p.console_height = LinuxSDLState::CONSOLE_HEIGHT;
    p.console_framebuffer = console_framebuffer;
    p.console_blit_rgb565 = console_blit_rgb565;
    p.audio_tone = audio_tone;
    p.audio_play_pcm_s16 = audio_play_pcm_s16;
    p.audio_loop_pcm_s16 = loop_pcm;
    p.audio_stream_pcm_s16 = stream_pcm;
    p.audio_capture_pcm_s16 = capture_pcm;
    p.audio_volume = audio_volume;
    p.network_scan = network_scan;
    p.network_http = network_http;
    p.storage_read = storage_read;
    p.storage_read_checked = storage_read_checked;
    p.storage_write = storage_write;
    p.serial_write = serial_write;
    p.restart = restart;
    p.should_quit = should_quit;
    return p;
}

#endif
