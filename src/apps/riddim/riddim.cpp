//
//  ####  ##### ####  ####  ##### #   #
//  #   #   #   #   # #   #   #   ## ##
//  ####    #   #   # #   #   #   # # #
//  #  #    #   #   # #   #   #   #   #
//  #   # ##### ####  ####  ##### #   #
//
//  PocketOS - riddim
//

// Includes
#include "apps/app_support.h"
#include "apps/riddim/runtime.h"

#if POCKET_OS_APP_RIDDIM
#include "apps/riddim/song.h"
#include "apps/riddim/v2/player.h"
#include "apps/riddim/v2/project_codec.h"
#ifdef SPECTACLE_TAB5
#include <esp_heap_caps.h>
#endif
#include <new>

namespace {
using namespace pocketos_app;

// Hosted repeating clip transport; not an independent realtime audio callback.
static riddim::Bank riddim_bank;

static riddim::Pattern& riddim_pattern() {
    return riddim_bank.active();
}

static riddim::Synth riddim_synth;
#ifdef SPECTACLE_TAB5
// Two bar buffers total 256 KiB: allocate from PSRAM, not internal SRAM.
static int16_t* riddim_pcm[2] = { nullptr, nullptr };

static bool riddim_ensure_bar_buffers() {
    if ( riddim_pcm[0] && riddim_pcm[1] ) return true;

    for ( unsigned i = 0; i < 2; ++i ) {
        if ( !riddim_pcm[i] )
            riddim_pcm[i] = static_cast<int16_t*>( heap_caps_malloc(
                riddim::Synth::max_frames * sizeof( int16_t ), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT ) );
    }

    return riddim_pcm[0] && riddim_pcm[1];
}
#else
static int16_t riddim_pcm[2][riddim::Synth::max_frames];

static bool riddim_ensure_bar_buffers() {
    return true;
}
#endif
static unsigned riddim_buffer = 0;
static bool riddim_mixer = false;
static bool riddim_instruments = false;
static bool riddim_song_view = false;
static bool riddim_keys = false;
static bool riddim_record = false;
static bool riddim_roll = false;
static int riddim_roll_octave = 4;
static unsigned riddim_melody_step = 0;
static int riddim_octave = 4, riddim_key = -1, riddim_key_wave = 1;
static uint32_t riddim_key_time = 0;
static unsigned riddim_key_buffer = 0;
#ifdef SPECTACLE_TAB5
// Keep keyboard audition clips in external RAM as well.
static int16_t* riddim_key_pcm[2] = { nullptr, nullptr };

static bool riddim_ensure_key_buffers() {
    if ( riddim_key_pcm[0] && riddim_key_pcm[1] ) return true;

    for ( unsigned i = 0; i < 2; ++i ) {
        if ( !riddim_key_pcm[i] )
            riddim_key_pcm[i] = static_cast<int16_t*>(
                heap_caps_malloc( 6400 * sizeof( int16_t ), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT ) );
    }

    return riddim_key_pcm[0] && riddim_key_pcm[1];
}
#else
static int16_t riddim_key_pcm[2][6400];

static bool riddim_ensure_key_buffers() {
    return true;
}
#endif
// SYNTH V2: Team Dushi PR #23 editor adapted to V2 contracts and PocketGUI.
// App-local instrument editor with one-shot audition. Parameters
// live in memory only; the bank/song file formats are unchanged.
static bool riddim_synth_editor = false;
static riddim::v2::SynthRuntime riddim_sv;
static riddim::v2::SynthPatch riddim_sv_patch;
static pocketos::PocketGUIKnob riddim_sv_knobs[6];
static int riddim_sv_knob = -1;
static constexpr unsigned riddim_sv_rate = 16000;
static constexpr size_t riddim_sv_frames = riddim_sv_rate * 2;
#ifdef SPECTACLE_TAB5
static int16_t* riddim_sv_pcm[2] = { nullptr, nullptr };

static bool riddim_ensure_sv_buffers() {
    if ( riddim_sv_pcm[0] && riddim_sv_pcm[1] ) return true;

    for ( unsigned i = 0; i < 2; ++i ) {
        if ( !riddim_sv_pcm[i] )
            riddim_sv_pcm[i] = static_cast<int16_t*>( heap_caps_malloc(
                riddim_sv_frames * sizeof( int16_t ), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT ) );
    }

    return riddim_sv_pcm[0] && riddim_sv_pcm[1];
}
#else
static int16_t riddim_sv_pcm[2][riddim_sv_frames];

static bool riddim_ensure_sv_buffers() {
    return true;
}
#endif
static unsigned riddim_sv_buffer = 0;
static bool riddim_song_playing = false;
static riddim::Song riddim_song;
// One immutable arrangement buffer while playing; edits require STOP.
#ifdef SPECTACLE_TAB5
// A sixteen-bar song needs up to 2 MiB. Keep it out of internal RAM on P4.
static int16_t* riddim_song_pcm = nullptr;

static bool riddim_ensure_song_buffer() {
    if ( riddim_song_pcm ) return true;
    riddim_song_pcm = static_cast<int16_t*>( heap_caps_malloc(
        riddim::Song::max_frames * sizeof( int16_t ), MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT ) );
    return riddim_song_pcm != nullptr;
}
#else
static int16_t riddim_song_pcm[riddim::Song::max_frames];

static bool riddim_ensure_song_buffer() {
    return true;
}
#endif
static const char* const riddim_waves[] = { "AUTO", "TRI", "SQR", "SAW", "NOISE" };
static bool riddim_looping = false;
static uint32_t riddim_play_epoch = 0;
static unsigned riddim_play_bpm = 150;

static int riddim_playhead( PocketOSAppContext& c ) {
    if ( !riddim_looping || riddim_song_playing ) return -1;
    return int( ( uint64_t( c.millis() - riddim_play_epoch ) * riddim_play_bpm * 4 / 60000 ) % 16 );
}

static int riddim_knob_track = -1, riddim_knob_column = -1, riddim_knob_start_y = 0,
           riddim_knob_start_value = 0;

static int riddim_clamp( int value, int lo, int hi ) {
    return value < lo ? lo : value > hi ? hi : value;
}

static const char* riddim_status = "EDIT PADS / PREVIEW ONE BAR";
static const char* const riddim_names[] = { "KICK", "CLAP", "HAT", "OPEN", "BASS", "LEAD", "CHIP", "FX" };

static int riddim_cell( PocketOSAppContext& c ) {
    return ( int( c.width() ) - 84 ) / 16;
}

static int riddim_row( PocketOSAppContext& c ) {
    return ( int( c.height() ) - 152 ) / 8;
}

static int riddim_tab_x( PocketOSAppContext& c ) {
    return int( c.width() ) - 108;
}

static int riddim_gain_width( PocketOSAppContext& c ) {
    return int( c.width() ) - 208;
}

// RIDDIM is a compact workstation, not a standard large-text settings page.
// Keep PocketOS shell/theme untouched; use app-local compact controls.
static constexpr auto riddim_font = PocketOSTextSize::Small;

static uint16_t riddim_ink( PocketOSAppContext& c ) {
    return c.rgb565( 226, 232, 235 );
}

static uint16_t riddim_dim( PocketOSAppContext& c ) {
    return c.rgb565( 155, 169, 180 );
}

static uint16_t riddim_track_color( PocketOSAppContext& c, unsigned t ) {
    return t < 4 ? c.rgb565( 238, 75, 64 )
        : t == 4 ? c.rgb565( 242, 192, 52 )
        : t < 6  ? c.rgb565( 58, 205, 110 )
                 : c.rgb565( 54, 199, 220 );
}

static void riddim_label(
    PocketOSAppContext& c, int x, int y, int w, int h, const char* label, uint16_t ink ) {
    const int tw = c.text_width( label, riddim_font ), th = c.text_height( riddim_font );
    if ( tw <= w - 2 && th <= h ) c.text( x + ( w - tw ) / 2, y + ( h - th ) / 2, riddim_font, ink, label );
}

static void riddim_button( PocketOSAppContext& c, int x, int y, int w, int h, const char* label,
    bool pressed = false, bool selected = false ) {
    if ( w < 4 || h < 4 ) return;

    const auto fill = selected ? c.theme_color( ACC1 )
        : pressed              ? c.rgb565( 66, 78, 88 )
                               : c.rgb565( 40, 49, 58 );
    c.fill_rect( x, y, w, h, 4, fill );

    // Flat rounded controls, without the old inset rectangular border.
    riddim_label( c, x, y, w, h, label, selected ? 0xFFFF : riddim_ink( c ) );
}

// Supersampled vector transport: normalized circle, play triangle and stop
// square. The same geometry is rasterized at the actual control size.
static void riddim_transport(
    PocketOSAppContext& c, int cx, int cy, int diameter, bool playing, uint16_t accent ) {
    constexpr int max_size = 72;
    static uint8_t disc[max_size * max_size], glyph[max_size * max_size];
    static int cached_size = 0;
    static bool cached_playing = false;
    const int n = diameter > max_size ? max_size : diameter;

    if ( n < 4 ) return;

    if ( cached_size != n || cached_playing != playing ) {
        for ( int y = 0; y < n; ++y )
            for ( int x = 0; x < n; ++x ) {
                unsigned d = 0, g = 0;

                for ( int sy = 0; sy < 4; ++sy )
                    for ( int sx = 0; sx < 4; ++sx ) {
                        const float u = 2 * ( x + ( sx + 0.5f ) / 4 ) / n - 1;
                        const float v = 2 * ( y + ( sy + 0.5f ) / 4 ) / n - 1;

                        d += u * u + v * v <= 1;
                        g += playing ? ( u >= -0.31f && u <= 0.31f && v >= -0.31f && v <= 0.31f )
                                     : ( u >= -0.26f && u <= 0.47f && fabsf( v ) <= ( 0.47f - u ) * 0.63f );
                    }

                disc[y * n + x] = static_cast<uint8_t>( ( d * 255 + 8 ) / 16 );
                glyph[y * n + x] = static_cast<uint8_t>( ( g * 255 + 8 ) / 16 );
            }

        cached_size = n;
        cached_playing = playing;
    }

    const PocketOSSurface bg{ PocketOSSurfaceFormat::Mask8Bpp, static_cast<uint16_t>( n ),
        static_cast<uint16_t>( n ), static_cast<size_t>( n * n ), disc };
    const PocketOSSurface fg{ PocketOSSurfaceFormat::Mask8Bpp, static_cast<uint16_t>( n ),
        static_cast<uint16_t>( n ), static_cast<size_t>( n * n ), glyph };
    const PocketOSImage bg_image{ PocketOSImageType::Mask, &bg }, fg_image{ PocketOSImageType::Mask, &fg };

    c.draw_image( bg_image, cx - n / 2, cy - n / 2, 1, accent );
    c.draw_image( fg_image, cx - n / 2, cy - n / 2, 1, 0xFFFF );
}

// Rotary control with a 270-degree scale, track-colored value arc and pointer.
// Geometry is evaluated at the actual row height; no bitmap assets.
static void riddim_knob( PocketOSAppContext& c, int x, int y, int w, int h, const char* name, int value,
    int lo, int hi, uint16_t color ) {
    const int th = c.text_height( riddim_font );
    int r = ( h - 8 ) / 2;

    if ( r > 34 ) r = 34;
    if ( r > w / 5 ) r = w / 5;

    char label[32];
    snprintf( label, sizeof label, "%s %d%%", name, value );

    if ( r < 10 || w < 90 ) {
        riddim_button( c, x, y, w, h, label );
        return;
    }

    const int cx = x + r + 7, cy = y + h / 2;
    c.fill_rect( x, y, w, h, 7, c.rgb565( 29, 37, 44 ) );
    c.fill_circle( cx, cy, r, c.rgb565( 57, 68, 78 ) );
    c.fill_circle( cx, cy, r - 4, c.rgb565( 22, 28, 34 ) );

    const int steps = ( value - lo ) * 24 / ( hi - lo );

    for ( int i = 0; i <= 24; ++i ) {
        const float a = ( 135.0f + 270.0f * i / 24 ) * 0.01745329252f;
        const float ca = cosf( a ), sa = sinf( a );

        c.line( cx + int( ca * ( r - 3 ) ), cy + int( sa * ( r - 3 ) ), cx + int( ca * r ),
            cy + int( sa * r ), i <= steps ? color : c.rgb565( 82, 93, 104 ) );
    }

    const float a = ( 135.0f + 270.0f * ( value - lo ) / ( hi - lo ) ) * 0.01745329252f;
    const int px = cx + int( cosf( a ) * ( r - 8 ) ), py = cy + int( sinf( a ) * ( r - 8 ) );

    c.line( cx, cy, px, py, 0xFFFF );
    c.fill_circle( px, py, 2, 0xFFFF );

    const int tx = cx + r + 9;

    if ( h >= 2 * th + 4 && c.text_width( name, riddim_font ) <= x + w - tx - 2 ) {
        c.text( tx, cy - th, riddim_font, riddim_dim( c ), name );

        char number[12];
        snprintf( number, sizeof number, "%d%%", value );

        if ( c.text_width( number, riddim_font ) <= x + w - tx - 2 )
            c.text( tx, cy + 2, riddim_font, riddim_ink( c ), number );
    } else
        riddim_label( c, tx, y, x + w - tx, h, label, riddim_ink( c ) );
}

static bool riddim_submit( PocketOSAppContext& c, bool loop ) {
    const unsigned next = 1 - riddim_buffer;
    const auto n = riddim::Synth::frames_for( riddim_pattern().bpm );

    if ( !riddim_ensure_bar_buffers() ||
        !riddim_synth.render( riddim_pattern(), riddim_pcm[next], riddim::Synth::max_frames ) )
        return false;

    const bool ok = loop ? c.loop_pcm( riddim_pcm[next], n, riddim::Synth::rate, 1 )
                         : c.play_pcm( riddim_pcm[next], n, riddim::Synth::rate, 1 );

    if ( ok ) {
        riddim_buffer = next;
        riddim_looping = loop;
        riddim_song_playing = false;
        riddim_play_epoch = c.millis();
        riddim_play_bpm = riddim_pattern().bpm;
    }

    return ok;
}

// The alternate app buffer is never the active borrowed clip. The backend
// copies queued edits synchronously, so repeated edits can reuse it safely.
static void riddim_edited( PocketOSAppContext& c, const char* idle_status ) {
    if ( riddim_song_playing ) {
        riddim_status = "SONG PLAYING / EDITS ON NEXT START";
        return;
    }

    if ( !riddim_looping ) {
        riddim_status = idle_status;
        return;
    }

    const unsigned scratch = 1 - riddim_buffer;
    const auto n = riddim::Synth::frames_for( riddim_pattern().bpm );
    const bool ok = riddim_ensure_bar_buffers() &&
        riddim_synth.render( riddim_pattern(), riddim_pcm[scratch], riddim::Synth::max_frames ) &&
        c.queue_pcm_loop( riddim_pcm[scratch], n, riddim::Synth::rate, 1 );

    riddim_status = ok ? "EDIT QUEUED / NEXT BAR" : "QUEUE FAILED / LOOP UNCHANGED";
}
#include "v2/workspace.inc"
static void riddim_exit( PocketOSAppContext& c ) {
    riddim_workspace::exit( c );
    if ( riddim_looping ) c.stop_pcm_loop();
    riddim_knob_track = -1;
    riddim_knob_column = -1;
    riddim_sv_knob = -1;

    for ( auto& k : riddim_sv_knobs )
        k.cancel();

    riddim_looping = false;
    riddim_song_playing = false;
    riddim_status = "EDIT PADS / PREVIEW ONE BAR";
}
#if defined( POCKETOS_NATIVE_TOUCH_UI ) || defined( POCKETOS_WASM_AUDIO )
// Android can destroy/recreate its surface without a normal app exit.
static void riddim_reset_transport() {
    riddim_workspace::reset();
    riddim_looping = false;
    riddim_song_playing = false;
    riddim_knob_track = -1;
    riddim_knob_column = -1;
    riddim_sv_knob = -1;

    for ( auto& k : riddim_sv_knobs )
        k.cancel();

    riddim_status = "EDIT PADS / PREVIEW ONE BAR";
}
#endif
static constexpr const char* riddim_file = "apps/riddim.bank";

static bool riddim_save( PocketOSAppContext& c ) {
    uint8_t data[riddim::Bank::bytes];
    return riddim_bank.encode( data, sizeof data ) && c.write_file( riddim_file, data, sizeof data );
}

static bool riddim_load( PocketOSAppContext& c ) {
    uint8_t data[riddim::Bank::bytes];
    size_t n = 0;
    return c.read_file( riddim_file, data, sizeof data, n ) && riddim_bank.decode( data, n );
}

static constexpr const char* riddim_song_file = "apps/riddim.song";

static bool riddim_song_save( PocketOSAppContext& c ) {
    uint8_t data[riddim::Song::bytes];
    return riddim_song.encode( data, sizeof data ) && c.write_file( riddim_song_file, data, sizeof data );
}

static bool riddim_song_load( PocketOSAppContext& c ) {
    uint8_t data[riddim::Song::bytes];
    size_t n = 0;
    return c.read_file( riddim_song_file, data, sizeof data, n ) && riddim_song.decode( data, n );
}

static bool riddim_play_song( PocketOSAppContext& c ) {
    if ( riddim_song_playing ) return false;

    const auto n = riddim_song.frames( riddim_bank );

    if ( !riddim_ensure_song_buffer() ) {
        riddim_status = "SONG AUDIO MEMORY UNAVAILABLE";
        c.invalidate();
        return false;
    }

    if ( !riddim_song.render( riddim_bank, riddim_synth, riddim_song_pcm, riddim::Song::max_frames ) ) {
        riddim_status = "SONG RENDER FAILED";
        c.invalidate();
        return false;
    }

    if ( !c.loop_pcm( riddim_song_pcm, n, riddim::Synth::rate, 1 ) ) {
        riddim_status = "SONG AUDIO OUTPUT UNAVAILABLE";
        c.invalidate();
        return false;
    }

    riddim_song_playing = true;
    riddim_looping = true;
    return true;
}

// Two-octave keyboard, white keys first and black keys on top.
static constexpr int riddim_white_notes[] = { 0, 2, 4, 5, 7, 9, 11, 12, 14, 16, 17, 19, 21, 23, 24 };
static constexpr int riddim_black_after[] = { 0, 1, 3, 4, 5, 7, 8, 10, 11, 12 };

struct RiddimKeysLayout {
    int x = 12, y = 230, w, h, bw, bh;

    explicit RiddimKeysLayout( PocketOSAppContext& c )
        : w( ( int( c.width() ) - 24 ) / 15 ), h( int( c.height() ) - 282 ), bw( w * 3 / 5 ),
          bh( h * 3 / 5 ) {}

    int black_x( int i ) const { return x + ( i + 1 ) * w - bw / 2; }

    int note_at( int px, int py ) const {
        if ( w < 1 || h < 1 || px < x || px >= x + 15 * w || py < y || py >= y + h ) return -1;

        if ( py < y + bh )
            for ( int i : riddim_black_after )
                if ( px >= black_x( i ) && px < black_x( i ) + bw ) return riddim_white_notes[i] + 1;

        return riddim_white_notes[( px - x ) / w];
    }
};

static void riddim_key_play( PocketOSAppContext& c, int note ) {
    if ( riddim_record ) {
        auto& p = riddim_pattern();
        p.melody[riddim_melody_step] = static_cast<uint8_t>( 12 * ( riddim_octave + 1 ) + note );
        p.melody_wave = static_cast<uint8_t>( riddim_key_wave );
        riddim_melody_step = ( riddim_melody_step + 1 ) % 16;
        riddim_edited( c, "MELODY STEP RECORDED" );

        if ( riddim_looping ) {
            riddim_key = note;
            riddim_key_time = c.millis();
            c.invalidate();
            return;
        }
    }

    if ( riddim_looping ) {
        riddim_status = "STOP LOOP TO AUDITION KEYS";
        c.invalidate();
        return;
    }

    if ( !riddim_ensure_key_buffers() ) {
        riddim_status = "KEY AUDIO MEMORY UNAVAILABLE";
        c.invalidate();
        return;
    }

    const unsigned next = 1 - riddim_key_buffer;
    auto* out = riddim_key_pcm[next];
    const float hz = 440.0f * powf( 2.0f, ( 12 * ( riddim_octave + 1 ) + note - 69 ) / 12.0f );
    const uint32_t inc = static_cast<uint32_t>( hz * 4294967296.0f / 16000.0f );
    uint32_t phase = 0;

    for ( unsigned i = 0; i < 6400; ++i ) {
        phase += inc;

        const int32_t ramp = static_cast<int32_t>( phase >> 16 ) - 32768;
        const int32_t tri = ( ramp < 0 ? -ramp : ramp ) * 2 - 32768;
        const int32_t wave = riddim_key_wave == 1 ? tri
            : riddim_key_wave == 2                ? ( ramp < 0 ? -32768 : 32767 )
                                                  : ramp;
        const int32_t attack = i < 96 ? static_cast<int32_t>( i ) : 96;

        out[i] = static_cast<int16_t>( ( wave / 4 ) * attack / 96 * static_cast<int32_t>( 6400 - i ) / 6400 );
    }

    if ( c.play_pcm( out, 6400, 16000, 1 ) ) {
        riddim_key_buffer = next;
        riddim_key = note;
        riddim_key_time = c.millis();
        riddim_status = "KEY AUDITION / MONO SYNTH";
    } else
        riddim_status = "AUDIO UNAVAILABLE OR MUTED";

    c.invalidate();
}

static void riddim_keyboard( PocketOSAppContext& c ) {
    const RiddimKeysLayout k( c );
    if ( k.w < 1 || k.h < 1 ) return;

    const bool lit = c.millis() - riddim_key_time < 400;
    const auto accent = c.theme_color( ACC1 );

    riddim_button( c, 12, 116, 76, 40, "OCT -" );

    char oct[20];
    snprintf( oct, sizeof oct, "C%d - C%d", riddim_octave, riddim_octave + 2 );
    riddim_label( c, 92, 116, 116, 40, oct, riddim_ink( c ) );
    riddim_button( c, 212, 116, 76, 40, "OCT +" );

    for ( int i = 1; i <= 3; ++i )
        riddim_button( c, 300 + ( i - 1 ) * 76, 116, 72, 40, riddim_waves[i], false, riddim_key_wave == i );

    riddim_button( c, 540, 116, 76, 40, "REC", false, riddim_record );
    riddim_button( c, 624, 116, 44, 40, "REST" );
    if ( c.width() >= 780 ) riddim_button( c, 680, 116, 88, 40, "ROLL" );

    const int sw = ( int( c.width() ) - 24 ) / 16;

    for ( unsigned i = 0; i < 16; ++i ) {
        char note[12];
        const unsigned midi = riddim_pattern().melody[i];
        const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

        if ( midi )
            snprintf( note, sizeof note, "%s%d", names[midi % 12], int( midi / 12 ) - 1 );
        else
            snprintf( note, sizeof note, "--" );

        riddim_button( c, 12 + int( i ) * sw, 170, sw - 3, 48, note, false, i == riddim_melody_step );
    }

    for ( int i = 0; i < 15; ++i ) {
        const int x = k.x + i * k.w;
        c.fill_rect( x, k.y, k.w - 2, k.h, 4,
            lit && riddim_key == riddim_white_notes[i] ? accent : c.rgb565( 236, 239, 242 ) );

        const char* names[] = { "C", "D", "E", "F", "G", "A", "B" };
        char name[8];

        snprintf( name, sizeof name, "%s%d", names[i % 7], riddim_octave + i / 7 );
        riddim_label( c, x, k.y + k.h - 40, k.w - 2, 36, name, c.rgb565( 32, 40, 48 ) );
    }

    for ( int i : riddim_black_after )
        c.fill_rect( k.black_x( i ), k.y, k.bw, k.bh, 3,
            lit && riddim_key == riddim_white_notes[i] + 1 ? accent : c.rgb565( 32, 38, 46 ) );

    c.text( 12, int( c.height() ) - 38, riddim_font, riddim_dim( c ), riddim_status );
    if ( lit && riddim_key >= 0 ) c.invalidate();
}


// Piano roll shares the pattern's monophonic melody data; no second model.
struct RiddimRollLayout {
    int x = 90, y = 178, w, h;

    explicit RiddimRollLayout( PocketOSAppContext& c )
        : w( ( int( c.width() ) - 102 ) / 16 ), h( ( int( c.height() ) - 228 ) / 25 ) {}

    bool valid() const { return w >= 4 && h >= 3; }

    int low() const { return 12 * ( riddim_roll_octave + 1 ); }

    int midi( int row ) const { return low() + 24 - row; }
};

static void riddim_piano_roll( PocketOSAppContext& c ) {
    const RiddimRollLayout l( c );
    if ( !l.valid() ) return;
    riddim_button( c, 12, 116, 76, 40, "OCT -" );

    char range[24];
    snprintf( range, sizeof range, "C%d - C%d", riddim_roll_octave, riddim_roll_octave + 2 );
    riddim_label( c, 92, 116, 116, 40, range, riddim_ink( c ) );
    riddim_button( c, 212, 116, 76, 40, "OCT +" );
    riddim_button( c, 300, 116, 100, 40, "KEYBOARD" );
    riddim_button( c, 412, 116, 100, 40, "REST STEP" );

    const auto accent = c.theme_color( ACC1 );
    const auto& p = riddim_pattern();
    const int playhead = riddim_playhead( c );
    const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

    for ( int col = 0; col < 16; ++col ) {
        char step[8];
        snprintf( step, sizeof step, "%d", col + 1 );
        riddim_label( c, l.x + col * l.w, 156, l.w, 22, step,
            col == int( riddim_melody_step ) ? accent : riddim_dim( c ) );
    }

    for ( int row = 0; row < 25; ++row ) {
        const int midi = l.midi( row ), y = l.y + row * l.h;
        const int pitch = midi % 12;
        const bool black = pitch == 1 || pitch == 3 || pitch == 6 || pitch == 8 || pitch == 10;

        c.fill_rect(
            12, y, l.x - 15, l.h - 1, 2, black ? c.rgb565( 35, 42, 50 ) : c.rgb565( 218, 224, 230 ) );

        if ( l.h >= c.text_height( riddim_font ) ) {
            char note[12];
            snprintf( note, sizeof note, "%s%d", names[pitch], midi / 12 - 1 );
            riddim_label( c, 12, y, l.x - 15, l.h, note, black ? riddim_ink( c ) : c.rgb565( 32, 40, 48 ) );
        }

        for ( int col = 0; col < 16; ++col ) {
            const int x = l.x + col * l.w;
            const bool on = p.melody[col] == midi;
            const auto base = black ? c.rgb565( 27, 34, 41 ) : c.rgb565( 42, 51, 60 );

            c.fill_rect( x, y, l.w - 1, l.h - 1, on ? 3 : 0, on ? accent : base );
            if ( col == playhead ) c.line( x + 1, y, x + 1, y + l.h - 1, 0xFFFF );
            if ( col % 4 == 0 ) c.line( x, y, x, y + l.h - 1, c.rgb565( 78, 89, 101 ) );
        }
    }

    c.text( 12, int( c.height() ) - 38, riddim_font, riddim_dim( c ), riddim_status );
}

// SYNTH V2 editor: oscillator, resonant low-pass filter and ADSR envelope.
// Layout scales with the app surface; knobs fall back to compact buttons.
static bool riddim_sv_tab_visible( PocketOSAppContext& c ) {
    return c.width() >= 340;
}

struct RiddimSynthLayout {
    int x = 12, w, head_y = 110, osc_y = 150, osc_h, filt_y, filt_h, env_y, env_h, inner_x, inner_w;

    explicit RiddimSynthLayout( PocketOSAppContext& c ) : w( int( c.width() ) - 24 ) {
        const int avail = int( c.height() ) - 30 - osc_y;
        osc_h = avail * 24 / 100;
        filt_h = avail * 34 / 100;
        env_h = avail - osc_h - filt_h - 12;
        filt_y = osc_y + osc_h + 6;
        env_y = filt_y + filt_h + 6;
        inner_x = x + ( w >= 520 ? 112 : 8 );
        inner_w = x + w - 8 - inner_x;
    }

    bool valid() const { return w >= 240 && osc_h >= 30 && filt_h >= 40 && env_h >= 40; }

    int top( int y ) const { return y + ( w >= 520 ? 6 : 20 ); }

    int osc_w() const { return inner_w / 5; }

    int knob_w() const { return inner_w / 4; }

    int graph_w() const { return inner_w * 3 / 10; }

    int env_knob_w() const { return ( inner_w - graph_w() - 8 ) / 4; }

    // Knobs: 0 cutoff, 1 resonance, 2 attack, 3 decay, 4 sustain, 5 release.
    void knob( int i, int& kx, int& ky, int& kw, int& kh ) const {
        if ( i < 2 ) {
            kx = inner_x + i * knob_w();
            ky = top( filt_y );
            kw = knob_w() - 6;
            kh = filt_y + filt_h - 6 - ky;
            return;
        }

        kx = inner_x + graph_w() + 8 + ( i - 2 ) * env_knob_w();
        ky = top( env_y );
        kw = env_knob_w() - 6;
        kh = env_y + env_h - 6 - ky;
    }

    int audition_x() const { return x + w - 132; }
};

// UI maps normalized knob travel to the exact V2 patch units.
static float riddim_sv_value( int i ) {
    const auto& p = riddim_sv_patch;
    switch ( i ) {
    case 0:
        return logf( p.cutoff_hz / 20.0f ) / logf( 1000.0f );
    case 1:
        return p.resonance_permille / 1000.0f;
    case 2:
        return sqrtf( p.envelope.attack_ms / 5000.0f );
    case 3:
        return sqrtf( p.envelope.decay_ms / 5000.0f );
    case 4:
        return p.envelope.sustain_permille / 1000.0f;
    default:
        return sqrtf( p.envelope.release_ms / 5000.0f );
    }
}

static void riddim_sv_set( int i, float v ) {
    auto& p = riddim_sv_patch;
    const auto ms = uint16_t( v * v * 5000.0f + 0.5f );
    const auto permille = uint16_t( v * 1000.0f + 0.5f );

    switch ( i ) {
    case 0:
        p.cutoff_hz = uint16_t( 20.0f * powf( 1000.0f, v ) + 0.5f );
        break;
    case 1:
        p.resonance_permille = permille;
        break;
    case 2:
        p.envelope.attack_ms = ms;
        break;
    case 3:
        p.envelope.decay_ms = ms;
        break;
    case 4:
        p.envelope.sustain_permille = permille;
        break;
    default:
        p.envelope.release_ms = ms;
        break;
    }
}

static void riddim_sv_display( int i, char* out, size_t n ) {
    const auto& p = riddim_sv_patch;

    if ( i == 0 ) {
        snprintf( out, n, "%u Hz", unsigned( p.cutoff_hz ) );
        return;
    }

    if ( i == 1 || i == 4 ) {
        snprintf( out, n, "%.2f", double( riddim_sv_value( i ) ) );
        return;
    }

    const unsigned ms = i == 2 ? p.envelope.attack_ms : i == 3 ? p.envelope.decay_ms : p.envelope.release_ms;
    snprintf( out, n, "%u ms", ms );
}

static const char* const riddim_sv_knob_names[] = {
    "CUTOFF", "RESONANCE", "ATTACK", "DECAY", "SUSTAIN", "RELEASE" };
static const char* const riddim_sv_wave_names[] = { "SINE", "TRI", "SAW", "SQUARE", "NOISE" };

static float riddim_sv_wave_shape( unsigned wave, float t, unsigned i ) {
    switch ( wave ) {
    case 0:
        return sinf( 6.28318531f * t );
    case 1:
        return 1 - 4 * fabsf( t - 0.5f );
    case 3:
        return t < 0.5f ? 1.0f : -1.0f;
    case 4: {
        uint32_t h = ( i + 1 ) * 2654435761u;
        h ^= h >> 13;
        return float( h % 2001 ) / 1000.0f - 1.0f;
    }
    default:
        return t < 0.92f ? 2 * t / 0.92f - 1 : 1 - 2 * ( t - 0.92f ) / 0.08f;
    }
}

static void riddim_sv_dial( PocketOSAppContext& c, int i, int x, int y, int w, int h ) {
    auto& knob = riddim_sv_knobs[i];
    knob.set_bounds( { x, y, w, h } );
    knob.set_value( riddim_sv_value( i ) );

    static char display[6][24];
    riddim_sv_display( i, display[i], sizeof display[i] );
    knob.set_label( riddim_sv_knob_names[i], display[i] );
    knob.render( c );
}

static void riddim_sv_panel(
    PocketOSAppContext& c, const RiddimSynthLayout& l, int y, int h, const char* name ) {
    c.fill_rect( l.x, y, l.w, h, 7, c.theme_color( PocketOSThemeColor::Surface ) );
    c.text( l.x + 10, y + 6, riddim_font, c.theme_color( PocketOSThemeColor::Text ), name );
}

static void riddim_synth_view( PocketOSAppContext& c ) {
    const RiddimSynthLayout l( c );

    if ( !l.valid() ) {
        c.text( 12, 116, riddim_font, riddim_dim( c ), "SYNTH V2 NEEDS A LARGER SCREEN" );
        return;
    }

    c.fill_rect( 0, 106, int( c.width() ), int( c.height() ) - 106, 0,
        c.theme_color( PocketOSThemeColor::Background ) );

    const auto accent = c.theme_color( ACC1 );
    const auto& p = riddim_sv_patch;

    c.text(
        l.x, l.head_y + 12, PocketOSTextSize::Small, c.theme_color( PocketOSThemeColor::Text ), "SYNTH V2" );

    pocketos::PocketGUIButton audition( { l.audition_x(), l.head_y, 132, 36 }, "AUDITION" );
    audition.render( c );

    // Oscillator: five drawn wave icons, the active one filled with accent.
    riddim_sv_panel( c, l, l.osc_y, l.osc_h, "OSCILLATOR" );

    const int oy = l.top( l.osc_y ), oh = l.osc_y + l.osc_h - 6 - oy, ow = l.osc_w();
    const int th = c.text_height( riddim_font );

    for ( unsigned w = 0; w < 5; ++w ) {
        const int bx = l.inner_x + int( w ) * ow;
        const bool on = unsigned( p.waveform ) == w;

        c.fill_rect( bx, oy, ow - 6, oh, 6, on ? accent : c.theme_color( PocketOSThemeColor::Background ) );

        const int ix = bx + 10, iw = ow - 26, icon_h = oh - th - 12, iy = oy + 4;

        if ( iw > 8 && icon_h > 8 ) {
            constexpr unsigned n = 48;
            int px = ix, py = iy + icon_h / 2;

            for ( unsigned i = 0; i <= n; ++i ) {
                const float t = float( i ) / n;
                const float v = riddim_sv_wave_shape( w, w == 4 ? t : fmodf( t * 2, 1.0f ), i );
                const int qx = ix + int( t * iw ), qy = iy + icon_h / 2 - int( v * ( icon_h / 2 - 2 ) );

                if ( i ) c.line( px, py, qx, qy, on ? 0xFFFF : c.theme_color( PocketOSThemeColor::Text ) );
                px = qx;
                py = qy;
            }
        }

        riddim_label( c, bx, oy + oh - th - 6, ow - 6, th + 4, riddim_sv_wave_names[w],
            on ? 0xFFFF : c.theme_color( PocketOSThemeColor::Text ) );
    }

    // Filter: cutoff and resonance knobs plus the low-pass response curve.
    const auto filter_color = accent, env_color = accent;
    riddim_sv_panel( c, l, l.filt_y, l.filt_h, "FILTER" );

    for ( int i = 0; i < 2; ++i ) {
        int kx, ky, kw, kh;
        l.knob( i, kx, ky, kw, kh );
        riddim_sv_dial( c, i, kx, ky, kw, kh );
    }

    {
        const int gx = l.inner_x + 2 * l.knob_w() + 4, gy = l.top( l.filt_y ) + 2;
        const int gw = l.inner_x + l.inner_w - gx, gh = l.filt_y + l.filt_h - 10 - gy;

        if ( gw > 40 && gh > 20 ) {
            c.fill_rect( gx, gy, gw, gh, 4, c.theme_color( PocketOSThemeColor::Background ) );

            const auto axis = c.rgb565( 82, 93, 104 );
            c.line( gx + 4, gy + gh - 4, gx + gw - 4, gy + gh - 4, axis );
            c.line( gx + 4, gy + 4, gx + 4, gy + gh - 4, axis );

            // 30 Hz .. 8 kHz on a log axis, -30 dB .. +24 dB.
            int px = 0, py = 0;

            for ( int i = 0; i <= gw - 8; i += 2 ) {
                const float hz = 30.0f * powf( 8000.0f / 30.0f, float( i ) / float( gw - 8 ) );
                const float g = riddim::v2::SynthRuntime::response( p, hz, riddim_sv_rate );
                float db = 20.0f * log10f( g > 1e-4f ? g : 1e-4f );

                db = db < -30 ? -30 : db > 24 ? 24 : db;

                const int qx = gx + 4 + i, qy = gy + 4 + int( ( 24 - db ) * float( gh - 8 ) / 54.0f );
                if ( i ) c.line( px, py, qx, qy, filter_color );
                px = qx;
                py = qy;
            }
        }
    }

    // Envelope: ADSR shape on the left, four knobs on the right.
    riddim_sv_panel( c, l, l.env_y, l.env_h, "ENVELOPE" );

    for ( int i = 2; i < 6; ++i ) {
        int kx, ky, kw, kh;
        l.knob( i, kx, ky, kw, kh );
        riddim_sv_dial( c, i, kx, ky, kw, kh );
    }

    {
        const int gx = l.inner_x, gy = l.top( l.env_y ) + 2, gw = l.graph_w(),
                  gh = l.env_y + l.env_h - 10 - gy - th;
        if ( gw > 40 && gh > 20 ) {
            c.fill_rect( gx, gy, gw, gh, 4, c.theme_color( PocketOSThemeColor::Background ) );

            const float a = p.envelope.attack_ms / 1000.0f, d = p.envelope.decay_ms / 1000.0f;
            const float r = p.envelope.release_ms / 1000.0f, hold = 0.25f * ( a + d + r ) + 0.05f;
            const float total = a + d + hold + r, s = p.envelope.sustain_permille / 1000.0f;
            const float t[] = { 0, a, a + d, a + d + hold, total }, v[] = { 0, 1, s, s, 0 };
            const char* names[] = { "A", "D", "S", "R" };
            const int x0 = gx + 6, w0 = gw - 12, y0 = gy + gh - 4, h0 = gh - 10;

            for ( int i = 0; i < 4; ++i ) {
                const int ax = x0 + int( t[i] / total * w0 ), ay = y0 - int( v[i] * h0 );
                const int bx = x0 + int( t[i + 1] / total * w0 ), by = y0 - int( v[i + 1] * h0 );

                c.line( ax, ay, bx, by, env_color );

                if ( i )
                    for ( int yy = ay; yy < y0; yy += 6 )
                        c.line( ax, yy, ax, yy + 2 < y0 ? yy + 2 : y0, c.rgb565( 82, 93, 104 ) );

                riddim_label( c, ax, gy + gh, bx - ax > 16 ? bx - ax : 16, th + 2, names[i],
                    c.theme_color( PocketOSThemeColor::TextMuted ) );
            }
        }
    }

    c.text( 12, int( c.height() ) - 24, riddim_font, c.theme_color( PocketOSThemeColor::TextMuted ),
        riddim_status );
}

static bool riddim_sv_audition( PocketOSAppContext& c ) {
    if ( riddim_looping || riddim_song_playing ) {
        riddim_status = "STOP PLAYBACK TO AUDITION SYNTH";
        return false;
    }

    if ( !riddim_ensure_sv_buffers() ) {
        riddim_status = "SYNTH AUDIO MEMORY UNAVAILABLE";
        return false;
    }

    const unsigned next = 1 - riddim_sv_buffer;
    int16_t* out = riddim_sv_pcm[next];

    // A short four-note figure: C3, G3, A#3, then a held C4 and its release.
    static constexpr uint8_t notes[] = { 48, 55, 58, 60 };
    constexpr size_t step = riddim_sv_rate / 4, gate = step * 3 / 4;

    riddim_sv.panic( 0 );

    if ( riddim_sv.prepare( { riddim_sv_rate }, riddim_sv_patch, 4 ) != riddim::v2::Result::Ok ) {
        riddim_status = "SYNTH PATCH INVALID";
        return false;
    }

    size_t at = 0;
    auto render = [&]( size_t n ) {
        riddim::v2::StereoFrame block[64];
        while ( n ) {
            const size_t count = n > 64 ? 64 : n;
            riddim_sv.render( block, count );

            for ( size_t j = 0; j < count; ++j )
                out[at++] = int16_t( block[j].left / 32768 );

            n -= count;
        }
    };

    for ( unsigned i = 0; i < 4; ++i ) {
        const riddim::v2::VoiceId voice{ i + 1 };

        if ( riddim_sv.noteOn( voice, notes[i], 110, at ) != riddim::v2::Result::Ok ) {
            riddim_sv.panic( at );
            riddim_status = "SYNTH NOTE UNAVAILABLE";
            return false;
        }

        render( i == 3 ? 2 * step : gate );
        riddim_sv.noteOff( voice, at );
        if ( i < 3 ) render( step - gate );
    }

    render( riddim_sv_frames - at );
    riddim_sv.panic( at );

    // Long releases are cut at the clip end: fade out instead of clicking.
    constexpr size_t fade = 480;

    for ( size_t i = 0; i < fade; ++i ) {
        auto& v = out[riddim_sv_frames - fade + i];
        v = static_cast<int16_t>( int32_t( v ) * int32_t( fade - i ) / int32_t( fade ) );
    }

    if ( !c.play_pcm( out, riddim_sv_frames, riddim_sv_rate, 1 ) ) {
        riddim_status = "AUDIO UNAVAILABLE OR MUTED";
        return false;
    }

    riddim_sv_buffer = next;
    riddim_status = "SYNTH V2 AUDITION";
    return true;
}

static bool riddim_sv_event(
    PocketOSAppContext& c, const PocketOSEvent& e, bool tap, bool drag, bool drag_start ) {
    const RiddimSynthLayout l( c );
    if ( !l.valid() ) return false;

    if ( drag && riddim_sv_knob >= 0 ) {
        auto& knob = riddim_sv_knobs[riddim_sv_knob];
        if ( knob.event( c, e ) ) riddim_sv_set( riddim_sv_knob, knob.value() );
        return true;
    }

    if ( !tap && !drag_start ) return false;

    for ( int i = 0; i < 6; ++i ) {
        int kx, ky, kw, kh;
        l.knob( i, kx, ky, kw, kh );

        auto& knob = riddim_sv_knobs[i];
        knob.set_bounds( { kx, ky, kw, kh } );
        knob.set_value( riddim_sv_value( i ) );
        if ( !knob.event( c, e ) ) continue;

        if ( drag_start )
            riddim_sv_knob = i;
        else
            riddim_sv_set( i, knob.value() );

        riddim_status = "SYNTH V2 EDIT / AUDITION TO HEAR";
        c.invalidate();
        return true;
    }

    if ( !tap ) return false;

    if ( e.y >= l.head_y && e.y < l.head_y + 36 && e.x >= l.audition_x() && e.x < l.x + l.w ) {
        riddim_sv_audition( c );
        c.invalidate();
        return true;
    }

    const int oy = l.top( l.osc_y ), oh = l.osc_y + l.osc_h - 6 - oy, ow = l.osc_w();

    if ( ow > 0 && e.y >= oy && e.y < oy + oh && e.x >= l.inner_x && e.x < l.inner_x + 5 * ow ) {
        riddim_sv_patch.waveform = static_cast<riddim::v2::Waveform>( ( e.x - l.inner_x ) / ow );
        riddim_status = "SYNTH V2 OSCILLATOR / AUDITION TO HEAR";
        c.invalidate();
        return true;
    }

    return false;
}

static void riddim_update( PocketOSAppContext& c ) {
    if ( riddim_workspace::available( c ) ) {
        if ( riddim_workspace::active ) {
            riddim_workspace::workspace->render( c );
            return;
        }

        // A compact-to-large resize cannot leave the legacy PCM loop borrowing
        // its clip while the default workspace starts.
        if ( !riddim_looping || c.stop_pcm_loop() ) {
            riddim_looping = riddim_song_playing = false;
            if ( riddim_workspace::open( c ) ) {
                riddim_workspace::workspace->render( c );
                return;
            }
        }

        riddim_status = "WORKSPACE MEMORY UNAVAILABLE";
    } else if ( riddim_workspace::active )
        riddim_workspace::exit( c );

    const int playhead = riddim_playhead( c );
    if ( playhead >= 0 ) c.invalidate();

    // Fullscreen workstation: Silk chrome is suppressed by the catalogue.
    c.clear( c.rgb565( 18, 23, 29 ) );
    c.text( 12, 8, riddim_font, riddim_ink( c ), "RIDDIM" );

    if ( riddim_sv_tab_visible( c ) ) {
        pocketos::PocketGUIButton tab( { 104, 4, 126, 26 }, riddim_synth_editor ? "PATTERN" : "SYNTH" );
        tab.set_selected( riddim_synth_editor );
        tab.render( c );
    }

    riddim_button( c, int( c.width() ) - 88, 4, 80, 26, "HOME" );

    const int cell = riddim_cell( c ), row = riddim_row( c );

    if ( cell < 10 || row < 12 ) {
        if ( riddim_synth_editor ) riddim_synth_view( c );
        return;
    }

    c.fill_rect( 6, 28, c.width() - 12, 44, 5, c.rgb565( 28, 35, 43 ) );

    char bpm[24];
    snprintf( bpm, sizeof( bpm ), "%u BPM", riddim_pattern().bpm );
    riddim_transport( c, 32, 52, 36, false, c.rgb565( 66, 78, 88 ) );
    riddim_label( c, 53, 34, 55, 36, "PREVIEW", riddim_ink( c ) );
    riddim_button( c, 116, 34, 44, 36, "-" );
    riddim_button( c, 168, 34, 44, 36, "+" );
    c.text( 220, 44, PocketOSTextSize::Small, riddim_ink( c ), bpm );

    if ( c.width() >= 480 ) {
        riddim_transport( c, 332, 40, 64, riddim_looping, c.theme_color( ACC1 ) );
        if ( c.width() >= 560 )
            riddim_label( c, 368, 34, 76, 36, riddim_looping ? "STOP" : "LOOP", riddim_ink( c ) );
    }

    riddim_button(
        c, riddim_tab_x( c ), 34, 96, 36, riddim_mixer ? "PATTERN" : "MIXER", false, riddim_mixer );
    riddim_button( c, 12, 72, 44, 32, "<" );

    char slot[16];
    snprintf( slot, sizeof slot, "P%02u", riddim_bank.selected + 1 );
    c.text( 64, 82, PocketOSTextSize::Small, riddim_ink( c ), slot );
    riddim_button( c, 120, 72, 44, 32, ">" );
    riddim_button( c, 176, 72, 76, 32, "SAVE" );
    riddim_button( c, 260, 72, 76, 32, "LOAD" );

    if ( c.width() >= 480 )
        riddim_button(
            c, 348, 72, 100, 32, riddim_instruments ? "PATTERN" : "SYNTH", false, riddim_instruments );

    if ( c.width() >= 600 )
        riddim_button( c, 460, 72, 100, 32, riddim_song_view ? "PATTERN" : "SONG", false, riddim_song_view );

    if ( c.width() >= 680 )
        riddim_button( c, 572, 72, 100, 32, riddim_keys ? "PATTERN" : "KEYS", false, riddim_keys );

    if ( riddim_synth_editor ) {
        riddim_synth_view( c );
        return;
    }

    if ( riddim_keys ) {
        if ( riddim_roll )
            riddim_piano_roll( c );
        else
            riddim_keyboard( c );
        return;
    }

    if ( riddim_song_view ) {
        riddim_transport( c, 32, 134, 36, riddim_song_playing, c.theme_color( ACC1 ) );
        riddim_label( c, 54, 116, 50, 36, riddim_song_playing ? "STOP" : "SONG", riddim_ink( c ) );
        riddim_button( c, 112, 116, 44, 36, "-" );

        char bars[20];
        snprintf( bars, sizeof bars, "%u BARS", unsigned( riddim_song.length ) );
        c.text( 164, 128, PocketOSTextSize::Small, riddim_ink( c ), bars );
        riddim_button( c, 250, 116, 44, 36, "+" );
        riddim_button( c, 304, 116, 96, 36, "SAVE SONG" );
        riddim_button( c, 408, 116, 96, 36, "LOAD SONG" );

        const int sw = ( int( c.width() ) - 24 ) / 4, sh = ( int( c.height() ) - 206 ) / 4;
        if ( sh < 14 ) return;

        for ( unsigned i = 0; i < 16; ++i ) {
            char label[32];
            snprintf( label, sizeof label, "%02u / P%02u", i + 1, unsigned( riddim_song.slots[i] ) + 1 );
            riddim_button( c, 12 + int( i % 4 ) * sw, 160 + int( i / 4 ) * sh, sw - 4, sh - 4, label, false,
                i < riddim_song.length );
        }

        c.text( 12, int( c.height() ) - 40, PocketOSTextSize::Small, riddim_dim( c ), riddim_status );
        return;
    }

    for ( unsigned t = 0; t < 8; ++t ) {
        const int y = 108 + int( t ) * row;
        const uint16_t color = riddim_track_color( c, t );

        c.fill_rect( 8, y, 62, row - 3, 3, c.rgb565( 29, 37, 44 ) );
        c.fill_rect( 8, y, 3, row - 3, 0, color );
        riddim_label( c, 12, y, 56, row - 3, riddim_names[t], riddim_ink( c ) );

        if ( riddim_instruments ) {
            const int w = ( int( c.width() ) - 84 ) / 3;
            riddim_knob( c, 74, y, w - 4, row - 3, "PITCH", riddim_pattern().pitch[t], 50, 200, color );
            riddim_knob( c, 74 + w, y, w - 4, row - 3, "DECAY", riddim_pattern().decay[t], 25, 200, color );
            riddim_button( c, 74 + 2 * w, y, w - 4, row - 3, riddim_waves[riddim_pattern().wave[t]] );
            continue;
        }

        if ( riddim_mixer ) {
            const int gain_width = riddim_gain_width( c );
            const int gx = 74, gy = y + row / 3, gh = row / 3;

            c.fill_rect( gx, gy, gain_width, gh, 2, c.rgb565( 35, 44, 53 ) );

            const int fill = gain_width * riddim_pattern().level[t] / 100;
            if ( fill > 0 ) c.fill_rect( gx, gy, fill, gh, 2, color );

            const int thumb = gx + ( gain_width - 1 ) * riddim_pattern().level[t] / 100;
            const int knob_r = gh / 2 + 3;

            c.fill_circle( thumb, gy + gh / 2, knob_r, c.rgb565( 72, 85, 96 ) );
            c.fill_circle( thumb, gy + gh / 2, knob_r - 2, riddim_ink( c ) );

            char level[8];
            snprintf( level, sizeof( level ), "%u%%", unsigned( riddim_pattern().level[t] ) );
            c.text( gx, y + 1, PocketOSTextSize::Small, riddim_ink( c ), level );

            const int bx = int( c.width() ) - 124;
            riddim_button( c, bx, y, 52, row - 3, "M", false, ( riddim_pattern().muted & ( 1u << t ) ) != 0 );
            riddim_button(
                c, bx + 56, y, 52, row - 3, "S", false, ( riddim_pattern().solo & ( 1u << t ) ) != 0 );
            continue;
        }

        for ( unsigned s = 0; s < 16; ++s ) {
            const int x = 74 + int( s ) * cell;
            const bool on = ( riddim_pattern().pads[t] & ( 1u << s ) ) != 0;
            const int gap = s % 4 == 3 ? 5 : 3;
            const int pw = cell - gap;

            c.fill_rect( x, y, pw, row - 3, 6,
                on ? color : c.rgb565( s % 8 < 4 ? 36 : 47, s % 8 < 4 ? 45 : 56, s % 8 < 4 ? 53 : 64 ) );
            if ( int( s ) == playhead ) c.fill_rect( x, y, pw, 2, 0, 0xFFFF );

            if ( on )
                c.fill_circle( x + pw / 2, y + ( row - 3 ) / 2, pw > 20 ? 4 : 2, c.rgb565( 243, 239, 222 ) );
            else if ( s % 4 == 0 )
                c.fill_rect( x, y, 2, row - 3, 0, c.rgb565( 91, 106, 119 ) );
        }
    }

    c.text( 12, 108 + 8 * row + 5, PocketOSTextSize::Small, riddim_dim( c ), riddim_status );
}

static bool riddim_event( PocketOSAppContext& c, const PocketOSEvent& e ) {
    if ( riddim_workspace::active ) {
        auto& w = *riddim_workspace::workspace;

        if ( w.screen == riddim_workspace::Sequencer && e.type == PocketOSEventType::Tap &&
            w.rect( 8, 8, 88, 36 ).contains( e.x, e.y ) ) {
            if ( w.stop( c ) ) return c.launch_app( "LAUNCHER" );
            c.invalidate();
            return true;
        }

        return w.event( c, e );
    }

    const bool tap = e.type == PocketOSEventType::Tap;

    if ( tap && e.y >= 4 && e.y < 30 && e.x >= int( c.width() ) - 88 && e.x < int( c.width() ) - 8 )
        return c.launch_app( "LAUNCHER" );

    if ( tap && riddim_sv_tab_visible( c ) && e.y >= 4 && e.y < 30 && e.x >= 104 && e.x < 230 ) {
        for ( auto& k : riddim_sv_knobs )
            k.cancel();

        riddim_sv_knob = -1;
        riddim_synth_editor = !riddim_synth_editor;
        riddim_mixer = false;
        riddim_instruments = false;
        riddim_song_view = false;
        riddim_keys = false;
        c.invalidate();
        return true;
    }

    const bool drag = e.type == PocketOSEventType::Drag;
    const bool drag_start = e.type == PocketOSEventType::DragStart;
    const bool drag_end = e.type == PocketOSEventType::DragEnd;

    if ( drag_end && riddim_knob_track >= 0 ) {
        riddim_knob_track = -1;
        riddim_knob_column = -1;
        return true;
    }

    if ( drag_end && riddim_sv_knob >= 0 ) {
        auto& knob = riddim_sv_knobs[riddim_sv_knob];
        if ( knob.event( c, e ) ) riddim_sv_set( riddim_sv_knob, knob.value() );
        riddim_sv_knob = -1;
        return true;
    }

    if ( !tap && !( riddim_mixer && drag ) && !( riddim_instruments && ( drag || drag_start ) ) &&
        !( riddim_synth_editor && ( drag || drag_start ) ) )
        return false;
    if ( riddim_synth_editor && e.y >= 106 ) return riddim_sv_event( c, e, tap, drag, drag_start );

    const int cell = riddim_cell( c ), row = riddim_row( c );
    if ( cell < 10 || row < 12 ) return false;

    if ( tap && c.width() >= 480 && e.y >= 8 && e.y < 72 && e.x >= 300 && e.x < 364 ) {
        if ( riddim_looping ) {
            if ( c.stop_pcm_loop() ) {
                riddim_looping = false;
                riddim_song_playing = false;
                riddim_status = "LOOP STOPPED / QUEUE DRAINS";
            } else
                riddim_status = "STOP UNAVAILABLE";
        } else if ( riddim_submit( c, true ) )
            riddim_status = "LOOP PLAYING / EDITS NEXT BAR";
        else
            riddim_status = "LOOP UNAVAILABLE OR MUTED";

        c.invalidate();
        return true;
    }

    if ( tap && e.y >= 34 && e.y < 70 ) {
        if ( e.x >= riddim_tab_x( c ) && e.x < riddim_tab_x( c ) + 96 ) {
            riddim_mixer = !riddim_mixer;
            riddim_instruments = false;
            riddim_song_view = false;
            riddim_keys = false;
            riddim_synth_editor = false;
            c.invalidate();
            return true;
        }

        if ( e.x >= 12 && e.x < 108 ) {
            if ( riddim_submit( c, false ) )
                riddim_status = "ONE BAR SUBMITTED";
            else
                riddim_status = "AUDIO UNAVAILABLE OR MUTED";
        } else if ( e.x >= 116 && e.x < 160 && riddim_pattern().bpm > 60 ) {
            --riddim_pattern().bpm;
            riddim_edited( c, "TEMPO EDIT / PREVIEW TO HEAR" );
        } else if ( e.x >= 168 && e.x < 212 && riddim_pattern().bpm < 200 ) {
            ++riddim_pattern().bpm;
            riddim_edited( c, "TEMPO EDIT / PREVIEW TO HEAR" );
        } else
            return false;

        c.invalidate();
        return true;
    }

    if ( tap && e.y >= 72 && e.y < 104 ) {
        if ( c.width() >= 680 && e.x >= 572 && e.x < 672 ) {
            riddim_keys = !riddim_keys;
            riddim_roll = false;
            riddim_mixer = false;
            riddim_instruments = false;
            riddim_song_view = false;
            riddim_synth_editor = false;
            c.invalidate();
            return true;
        }

        if ( c.width() >= 600 && e.x >= 460 && e.x < 560 ) {
            riddim_song_view = !riddim_song_view;
            riddim_mixer = false;
            riddim_instruments = false;
            riddim_keys = false;
            riddim_synth_editor = false;
            c.invalidate();
            return true;
        }

        if ( c.width() >= 480 && e.x >= 348 && e.x < 448 ) {
            riddim_instruments = !riddim_instruments;
            riddim_mixer = false;
            riddim_song_view = false;
            riddim_keys = false;
            riddim_synth_editor = false;
            c.invalidate();
            return true;
        }

        if ( e.x >= 12 && e.x < 56 ) {
            riddim_bank.selected = ( riddim_bank.selected + 15 ) % 16;
            riddim_edited( c, "PATTERN SELECTED / PREVIEW TO HEAR" );
        } else if ( e.x >= 120 && e.x < 164 ) {
            riddim_bank.selected = ( riddim_bank.selected + 1 ) % 16;
            riddim_edited( c, "PATTERN SELECTED / PREVIEW TO HEAR" );
        } else if ( e.x >= 176 && e.x < 252 ) {
            riddim_status = riddim_save( c ) ? "BANK SAVED" : "BANK SAVE FAILED";
        } else if ( e.x >= 260 && e.x < 336 ) {
            if ( riddim_load( c ) )
                riddim_edited( c, "BANK LOADED / PREVIEW TO HEAR" );
            else
                riddim_status = "BANK LOAD FAILED / EDITS KEPT";
        } else
            return false;

        c.invalidate();
        return true;
    }

    if ( riddim_synth_editor ) return riddim_sv_event( c, e, tap, drag, drag_start );

    if ( riddim_keys ) {
        if ( !tap ) return false;

        if ( riddim_roll ) {
            const RiddimRollLayout l( c );

            if ( e.y >= 116 && e.y < 156 ) {
                if ( e.x >= 12 && e.x < 88 )
                    riddim_roll_octave = riddim_clamp( riddim_roll_octave - 1, 2, 5 );
                else if ( e.x >= 212 && e.x < 288 )
                    riddim_roll_octave = riddim_clamp( riddim_roll_octave + 1, 2, 5 );
                else if ( e.x >= 300 && e.x < 400 )
                    riddim_roll = false;
                else if ( e.x >= 412 && e.x < 512 ) {
                    riddim_pattern().melody[riddim_melody_step] = 0;
                    riddim_edited( c, "MELODY STEP CLEARED" );
                } else
                    return false;

                c.invalidate();
                return true;
            }

            if ( l.valid() && e.x >= l.x && e.x < l.x + 16 * l.w && e.y >= l.y && e.y < l.y + 25 * l.h ) {
                const unsigned step = static_cast<unsigned>( ( e.x - l.x ) / l.w );
                const auto note = static_cast<uint8_t>( l.midi( ( e.y - l.y ) / l.h ) );
                auto& slot = riddim_pattern().melody[step];

                slot = slot == note ? 0 : note;
                riddim_melody_step = step;
                riddim_edited( c, "PIANO ROLL / MELODY EDITED" );
                c.invalidate();
                return true;
            }

            return false;
        }

        if ( c.width() >= 780 && e.y >= 116 && e.y < 156 && e.x >= 680 && e.x < 768 ) {
            riddim_roll = true;
            riddim_roll_octave = riddim_octave;
            c.invalidate();
            return true;
        }

        if ( e.y >= 116 && e.y < 156 ) {
            if ( e.x >= 12 && e.x < 88 )
                riddim_octave = riddim_clamp( riddim_octave - 1, 2, 5 );
            else if ( e.x >= 212 && e.x < 288 )
                riddim_octave = riddim_clamp( riddim_octave + 1, 2, 5 );
            else if ( e.x >= 300 && e.x < 528 )
                riddim_key_wave = 1 + ( e.x - 300 ) / 76;
            else if ( e.x >= 540 && e.x < 616 )
                riddim_record = !riddim_record;
            else if ( e.x >= 624 && e.x < 668 ) {
                riddim_pattern().melody[riddim_melody_step] = 0;
                riddim_melody_step = ( riddim_melody_step + 1 ) % 16;
                riddim_edited( c, "MELODY REST RECORDED" );
            } else
                return false;

            c.invalidate();
            return true;
        }

        const int sw = ( int( c.width() ) - 24 ) / 16;

        if ( sw > 0 && e.y >= 170 && e.y < 218 && e.x >= 12 && e.x < 12 + 16 * sw ) {
            riddim_melody_step = static_cast<unsigned>( ( e.x - 12 ) / sw );
            c.invalidate();
            return true;
        }

        const int note = RiddimKeysLayout( c ).note_at( e.x, e.y );

        if ( note >= 0 ) {
            riddim_key_play( c, note );
            return true;
        }

        return false;
    }

    if ( riddim_song_view ) {
        if ( !tap ) return false;

        if ( e.y >= 116 && e.y < 152 ) {
            if ( e.x >= 12 && e.x < 104 ) {
                if ( riddim_song_playing ) {
                    if ( c.stop_pcm_loop() ) {
                        riddim_song_playing = false;
                        riddim_looping = false;
                        riddim_status = "SONG STOPPED";
                    } else
                        riddim_status = "STOP UNAVAILABLE";
                } else
                    riddim_status = riddim_play_song( c ) ? "SONG LOOP PLAYING" : "SONG AUDIO UNAVAILABLE";
            } else if ( e.x >= 112 && e.x < 156 && riddim_song.length > 1 )
                --riddim_song.length;
            else if ( e.x >= 250 && e.x < 294 && riddim_song.length < 16 )
                ++riddim_song.length;
            else if ( e.x >= 304 && e.x < 400 )
                riddim_status = riddim_song_save( c ) ? "SONG SAVED" : "SONG SAVE FAILED";
            else if ( e.x >= 408 && e.x < 504 )
                riddim_status =
                    riddim_song_load( c ) ? "SONG LOADED / NEXT START" : "SONG LOAD FAILED / EDITS KEPT";
            else
                return false;

            c.invalidate();
            return true;
        }

        const int sw = ( int( c.width() ) - 24 ) / 4, sh = ( int( c.height() ) - 206 ) / 4;

        if ( sh >= 14 && e.x >= 12 && e.x < 12 + 4 * sw && e.y >= 160 && e.y < 160 + 4 * sh ) {
            const unsigned i = unsigned( ( e.y - 160 ) / sh ) * 4 + unsigned( ( e.x - 12 ) / sw );
            riddim_song.slots[i] = uint8_t( ( riddim_song.slots[i] + 1 ) % 16 );
            riddim_status = "SONG EDIT / NEXT START";
            c.invalidate();
            return true;
        }

        return false;
    }

    if ( riddim_instruments && drag && riddim_knob_track >= 0 ) {
        auto& p = riddim_pattern();
        auto& value = riddim_knob_column == 0 ? p.pitch[riddim_knob_track] : p.decay[riddim_knob_track];
        const int lo = riddim_knob_column == 0 ? 50 : 25;
        const int next = riddim_clamp( riddim_knob_start_value + ( riddim_knob_start_y - e.y ) * 2, lo, 200 );

        if ( value != next ) {
            value = static_cast<uint8_t>( next );
            riddim_edited( c, "SYNTH EDIT / PREVIEW TO HEAR" );
            c.invalidate();
        }

        return true;
    }

    if ( ( tap || drag_start ) && riddim_instruments && e.y >= 108 && e.y < 108 + 8 * row ) {
        const unsigned t = unsigned( ( e.y - 108 ) / row );
        const int w = ( int( c.width() ) - 84 ) / 3;

        if ( e.x < 74 || e.x >= 74 + 3 * w ) return false;

        const int column = ( e.x - 74 ) / w;
        auto& p = riddim_pattern();

        if ( drag_start ) {
            if ( column >= 2 ) return false;
            riddim_knob_track = static_cast<int>( t );
            riddim_knob_column = column;
            riddim_knob_start_y = e.y;
            riddim_knob_start_value = column == 0 ? p.pitch[t] : p.decay[t];
            return true;
        }

        if ( column == 0 )
            p.pitch[t] = riddim::cycle_percent( p.pitch[t], 50 );
        else if ( column == 1 )
            p.decay[t] = riddim::cycle_percent( p.decay[t], 25 );
        else
            p.wave[t] = uint8_t( ( p.wave[t] + 1 ) % 5 );

        riddim_edited( c, "SYNTH EDIT / PREVIEW TO HEAR" );
        c.invalidate();
        return true;
    }

    if ( riddim_mixer && e.y >= 108 && e.y < 108 + 8 * row ) {
        const unsigned t = unsigned( ( e.y - 108 ) / row );
        const int gx = 74, gw = riddim_gain_width( c ), bx = int( c.width() ) - 124;

        if ( e.x >= gx && e.x < gx + gw ) {
            riddim_pattern().level[t] = uint8_t( ( e.x - gx ) * 100 / ( gw - 1 ) );
        } else if ( tap && e.x >= bx && e.x < bx + 52 ) {
            riddim_pattern().muted ^= uint8_t( 1u << t );
        } else if ( tap && e.x >= bx + 56 && e.x < bx + 108 ) {
            riddim_pattern().solo ^= uint8_t( 1u << t );
        } else
            return false;

        riddim_edited( c, "MIXER EDIT / PREVIEW TO HEAR" );
        c.invalidate();
        return true;
    }

    if ( tap && !riddim_mixer && !riddim_instruments && e.x >= 74 && e.x < 74 + 16 * cell && e.y >= 108 &&
        e.y < 108 + 8 * row ) {
        const unsigned t = unsigned( ( e.y - 108 ) / row ), s = unsigned( ( e.x - 74 ) / cell );
        riddim_pattern().pads[t] ^= uint16_t( 1u << s );
        riddim_edited( c, "PATTERN EDIT / PREVIEW TO HEAR" );
        c.invalidate();
        return true;
    }

    return false;
}

} // namespace


PocketOSApp pocket_os_riddim_app() {
    return pocketos_app::make_descriptor( "RIDDIM", "Eight-track groovebox preview",
        pocket_os_app_icon( "AUDIO" ), nullptr, riddim_update, riddim_exit, riddim_event, nullptr, 0, nullptr,
        0, 0xFFE0, true, true, PocketOSPermissionStorageRead | PocketOSPermissionStorageWrite );
}

#if defined( POCKETOS_NATIVE_TOUCH_UI ) || defined( POCKETOS_WASM_AUDIO )
void pocket_os_riddim_reset_transport() {
    riddim_reset_transport();
}
#endif
#endif
