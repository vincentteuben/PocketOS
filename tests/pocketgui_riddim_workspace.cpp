//
//  ##### #####  #### #####
//    #   #     #       #
//    #   ####   ###    #
//    #   #         #   #
//    #   ##### ####    #
//
//  PocketOS - test - pocketgui riddim workspace
//

// Includes
#include "pocketos/gui.h"
#include "graphics_fixture.h"
#include <cassert>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <vector>

// Real PocketGUI component code, linked against a deterministic drawing/input
// recorder rather than a device or audio backend. All draw primitives must
// stay inside the selected viewport. This is not a hardware/visual test.
namespace {
int sw = 0, sh = 0, draws = 0, invalidations = 0;
std::vector<uint16_t> pixels;

void point( int x, int y, uint16_t color ) {
    assert( x >= 0 && y >= 0 && x < sw && y < sh );
    pixels[size_t( y ) * sw + x] = color;
}

void box( int x, int y, int w, int h, uint16_t color ) {
    assert( w >= 0 && h >= 0 );
    if ( !w || !h ) return;
    assert( x >= 0 && y >= 0 && x + w <= sw && y + h <= sh );
    ++draws;

    for ( int j = y; j < y + h; ++j )
        for ( int i = x; i < x + w; ++i )
            point( i, j, color );
}

void screen( int w, int h ) {
    sw = w;
    sh = h;
    pixels.assign( size_t( w ) * h, 0 );
    draws = 0;
}
}


PocketOSAppContext::PocketOSAppContext( PocketOS* os, const char* id ) : os_( os ), app_id_( id ) {
}

uint16_t PocketOSAppContext::rgb565( uint8_t r, uint8_t g, uint8_t b ) const {
    return uint16_t( ( ( r & 248 ) << 8 ) | ( ( g & 252 ) << 3 ) | ( b >> 3 ) );
}

uint16_t PocketOSAppContext::theme_color( PocketOSThemeColor slot ) const {
    const uint16_t colors[] = { 0xffff, 0xdefb, 0x7bef, 0x18e3, 0x041f, 0x051f };
    return colors[unsigned( slot )];
}

int PocketOSAppContext::text_width( const char* s, PocketOSTextSize ) const {
    return s ? int( std::strlen( s ) ) * 6 : 0;
}

int PocketOSAppContext::text_height( PocketOSTextSize ) const {
    return 8;
}

void PocketOSAppContext::text( int x, int y, PocketOSTextSize z, uint16_t ink, const char* s ) {
    box( x, y, text_width( s, z ), text_height( z ), ink );
}

void PocketOSAppContext::fill_rect( int x, int y, int w, int h, int, uint16_t ink ) {
    box( x, y, w, h, ink );
}

void PocketOSAppContext::ui_round_rect( int x, int y, int w, int h, int, uint16_t ink ) {
    box( x, y, w, h, ink );
}

void PocketOSAppContext::rect( int x, int y, int w, int h, uint16_t ink ) {
    if ( w && h ) {
        box( x, y, w, 1, ink );
        box( x, y + h - 1, w, 1, ink );
        box( x, y, 1, h, ink );
        box( x + w - 1, y, 1, h, ink );
    }
}

void PocketOSAppContext::line( int x, int y, int x1, int y1, uint16_t color ) {
    ++draws;
    point( x, y, color );
    point( x1, y1, color );
}

void PocketOSAppContext::fill_circle( int x, int y, int r, uint16_t color ) {
    box( x - r, y - r, 2 * r + 1, 2 * r + 1, color );
}

void PocketOSAppContext::ui_fill_circle( int x, int y, int r, uint16_t color ) {
    fill_circle( x, y, r, color );
}

void PocketOSAppContext::ui_line( int x0, int y0, int x1, int y1, uint16_t color ) {
    line( x0, y0, x1, y1, color );
}

void PocketOSAppContext::gui_button( int x, int y, int w, int h, const char*, bool, bool ) {
    box( x, y, w, h, 0x2222 );
}

void PocketOSAppContext::pixel( int x, int y, uint16_t ink ) {
    point( x, y, ink );
}

bool PocketOSAppContext::animations_enabled() const {
    return true;
}

void PocketOSAppContext::invalidate() {
    ++invalidations;
}

#include "apps/riddim/v2/player.h"
#include "apps/riddim/v2/project_codec.h"
#include <new>
#include <cmath>

namespace {
const int16_t* borrowed = nullptr;
size_t borrowed_frames = 0;
bool stop_available = true, stream_available = false, queue_available = true;
std::vector<int16_t> queued;
void ( *pull )( void*, int16_t*, size_t ) = nullptr;
void* pull_user = nullptr;
std::vector<uint8_t> saved_project;
bool capture_available = false;
void ( *receive_pcm )( void*, const int16_t*, size_t, uint32_t ) = nullptr;
void* capture_user = nullptr;
}


uint16_t PocketOSAppContext::width() const {
    return uint16_t( sw );
}

uint16_t PocketOSAppContext::height() const {
    return uint16_t( sh );
}

uint32_t PocketOSAppContext::millis() const {
    return 1234;
}

void PocketOSAppContext::clear( uint16_t color ) {
    box( 0, 0, sw, sh, color );
}

bool PocketOSAppContext::loop_pcm( const int16_t* p, size_t n, uint32_t rate, uint8_t channels ) {
    assert( p && n && rate == 16000 && channels == 2 && p != borrowed );
    borrowed = p;
    borrowed_frames = n;
    queued.clear();
    return true;
}

bool PocketOSAppContext::queue_pcm_loop( const int16_t* p, size_t n, uint32_t rate, uint8_t channels ) {
    assert( p && p != borrowed && n == borrowed_frames && rate == 16000 && channels == 2 );
    if ( !queue_available ) return false;
    queued.assign( p, p + 2 * n );
    return true;
}

bool PocketOSAppContext::supports_stream_pcm() const {
    return stream_available;
}

bool PocketOSAppContext::stream_pcm( void ( *render )( void*, int16_t*, size_t ), void* user ) {
    if ( !stream_available || ( !render && !stop_available ) ) return false;
    pull = render;
    pull_user = user;
    return true;
}

bool PocketOSAppContext::supports_capture_pcm() const {
    return capture_available;
}

bool PocketOSAppContext::capture_pcm(
    void ( *receive )( void*, const int16_t*, size_t, uint32_t ), void* user ) {
    if ( receive && !capture_available ) return false;
    receive_pcm = receive;
    capture_user = user;
    return true;
}

bool PocketOSAppContext::stop_pcm_loop() {
    if ( !stop_available ) return false;
    borrowed = nullptr;
    borrowed_frames = 0;
    queued.clear();
    return true;
}

bool PocketOSAppContext::write_file( const char* path, const void* bytes, size_t n ) {
    if ( std::strcmp( path, "apps/riddim-v2.project" ) ) return false;

    const auto* p = static_cast<const uint8_t*>( bytes );
    saved_project.assign( p, p + n );
    return true;
}

bool PocketOSAppContext::read_file( const char* path, void* out, size_t cap, size_t& n ) {
    if ( !std::strcmp( path, "apps/riddim-v2.project" ) ) {
        if ( saved_project.empty() || saved_project.size() > cap ) return false;
        std::memcpy( out, saved_project.data(), saved_project.size() );
        n = saved_project.size();
        return true;
    }

    const uint8_t wav[] = { 'R', 'I', 'F', 'F', 40, 0, 0, 0, 'W', 'A', 'V', 'E', 'f', 'm', 't', ' ', 16, 0, 0,
        0, 1, 0, 1, 0, 0x80, 0x3e, 0, 0, 0, 0x7d, 0, 0, 2, 0, 16, 0, 'd', 'a', 't', 'a', 4, 0, 0, 0, 0, 64, 0,
        192 };
    if ( std::strcmp( path, "apps/riddim-sample.wav" ) || cap < sizeof wav ) return false;
    std::memcpy( out, wav, sizeof wav );
    n = sizeof wav;
    return true;
}


namespace {
static int riddim_clamp( int value, int lo, int hi ) {
    return value < lo ? lo : value > hi ? hi : value;
}

static void riddim_label( PocketOSAppContext& c, int x, int y, int w, int h, const char* s, uint16_t ink ) {
    const auto z = PocketOSTextSize::Small;
    const int tw = c.text_width( s, z ), th = c.text_height( z );
    if ( tw <= w - 2 && th <= h ) c.text( x + ( w - tw ) / 2, y + ( h - th ) / 2, z, ink, s );
}
#include "apps/riddim/v2/workspace.inc"
using namespace riddim_workspace;
using namespace riddim::v2;

static void tap( PocketOSAppContext& c, int x, int y ) {
    auto& w = *workspace;
    w.render( c );

    auto r = w.rect( x, y, 1, 1 );
    PocketOSEvent e{};

    e.type = PocketOSEventType::Tap;
    e.x = int16_t( r.x );
    e.y = int16_t( r.y );
    assert( w.event( c, e ) );
    w.render( c );
}

// Isolate the actual workspace primitive composition in a tiny recorder
// viewport at a fixed 1:1 design scale. Deliberately too small for text; the
// fixture tests button/panel color, placement, overlap and action hit geometry,
// not rounded corners or real glyph rasterization.
static void test_button_fixture( PocketOSAppContext& c, Workspace& w ) {
    constexpr uint16_t U = 0xa55a, P = 0xe75d, B = 0x047f;
    screen( 8, 5 );
    pixels.assign( 40, U );
    w.button_count = 0;
    w.panel( c, 1, 1, 6, 3 );
    w.button( c, 3, 2, 3, 2, "PLAY", Play, B, 0xffff );

    const uint16_t expected[] = {
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        P,
        P,
        P,
        P,
        P,
        P,
        U,
        U,
        P,
        P,
        B,
        B,
        B,
        P,
        U,
        U,
        P,
        P,
        B,
        B,
        B,
        P,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
    };
    assert( graphics_test::matches_rgb565( pixels.data(), pixels.size(), sw, sh, sw, expected ) );
    assert( w.button_count == 1 && w.buttons[0].action == Play );
    assert( w.buttons[0].r.contains( 3, 2 ) && w.buttons[0].r.contains( 5, 3 ) );
    assert( !w.buttons[0].r.contains( 6, 3 ) && !w.buttons[0].r.contains( 3, 4 ) );
}

static void test_pads( PocketOSAppContext& c, Workspace& w ) {
    // Exact fixture independently specifies inactive pad, selected underline,
    // active playhead and the untouched guard pixels.
    constexpr uint16_t U = 0xa55a, G = 0xe75d, B = 0x047f;
    screen( 10, 8 );
    pixels.assign( 80, U );
    w.paintPad( c, { 1, 1, 8, 6 }, 0, false, false, true, true );

    const uint16_t expected[] = {
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        G,
        G,
        G,
        G,
        G,
        G,
        G,
        G,
        U,
        U,
        G,
        G,
        G,
        G,
        G,
        G,
        G,
        G,
        U,
        U,
        G,
        G,
        B,
        B,
        B,
        B,
        G,
        G,
        U,
        U,
        G,
        G,
        B,
        B,
        B,
        B,
        G,
        G,
        U,
        U,
        G,
        G,
        G,
        G,
        G,
        G,
        G,
        G,
        U,
        U,
        G,
        G,
        G,
        G,
        G,
        G,
        G,
        G,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
        U,
    };

    // In this tiny fixture the playhead overlaps the selection underline.
    assert( graphics_test::matches_rgb565( pixels.data(), pixels.size(), sw, sh, sw, expected ) );
    screen( 800, 480 );
    w.render( c );

    size_t n = 0;
    assert( w.song.eventCount( w.pattern_id, n ) == Result::Ok );

    const auto original = n;
    tap( c, 190, 170 );
    assert( w.selection.selection() == ( DataGridCell{ 1, 0 } ) );
    assert( w.song.eventCount( w.pattern_id, n ) == Result::Ok && n == original + 1 );
    assert( pixels[160 * 800 + 180] == B );
    tap( c, 190, 170 );
    assert( w.song.eventCount( w.pattern_id, n ) == Result::Ok && n == original );
    assert( pixels[160 * 800 + 180] == G );
    tap( c, 148, 170 );
    assert( w.song.eventCount( w.pattern_id, n ) == Result::Ok && n == original - 1 );
    tap( c, 148, 170 );
    assert( w.song.eventCount( w.pattern_id, n ) == Result::Ok && n == original );
    tap( c, 55, 240 );
    assert( w.selection.selection().column == 1 );
    w.selection.select( { 0, 0 } );

    // Existing longer V2 projects keep access to all pages, not only bar 1.
    auto pat = w.pattern();
    pat.steps = 32;
    assert( w.song.updatePattern( pat ) == Result::Ok );
    tap( c, 95, 132 );
    assert( w.pageStart() == 16 );
    tap( c, 190, 170 );
    assert( w.selection.selection() == ( DataGridCell{ 17, 0 } ) );
    assert( w.song.eventCount( w.pattern_id, n ) == Result::Ok && n == original + 1 );
    tap( c, 190, 170 );
    assert( w.song.eventCount( w.pattern_id, n ) == Result::Ok && n == original );
    tap( c, 30, 132 );
    assert( w.pageStart() == 0 );
    pat.steps = 16;
    assert( w.song.updatePattern( pat ) == Result::Ok );
    w.selection.select( { 0, 0 } );
}

static unsigned nonzero() {
    unsigned sum = 0;

    for ( size_t i = 0; i < borrowed_frames * 2; ++i )
        sum += borrowed[i] != 0;

    return sum;
}
}


int main() {
    PocketOSAppContext c( nullptr, "RIDDIM" );
    screen( 799, 480 );
    assert( !open( c ) );
    screen( 800, 480 );
    assert( open( c ) );

    auto& w = *workspace;
    assert( validateSong( w.song ) == Result::Ok && w.song.channelCount() == 3 );
    test_button_fixture( c, w );
    test_pads( c, w );
    screen( 800, 480 );
    w.render( c );
    tap( c, 716, 25 );
    assert( w.playing && borrowed_frames == 25600 && nonzero() > 100 );

    const auto n = nonzero();
    tap( c, 772, 84 );
    assert( w.song.bpm() == 150 && nonzero() == n );
    stop_available = false;
    tap( c, 716, 25 );
    assert( w.playing && borrowed && nonzero() == n );
    stop_available = true;
    tap( c, 716, 25 );
    assert( !w.playing && !borrowed );
    tap( c, 216, 83 );
    assert( w.screen == SynthScreen );
    tap( c, 330, 88 );
    assert( w.draft.synth.waveform == Waveform::Triangle );
    tap( c, 710, 25 );
    assert( w.playing && nonzero() > 0 );

    const auto* original = borrowed;
    const std::vector<int16_t> initial( borrowed, borrowed + 2 * borrowed_frames );
    const auto cutoff = w.draft.synth.cutoff_hz;

    tap( c, 210, 190 );
    assert( w.draft.synth.cutoff_hz != cutoff && w.playing && borrowed == original );
    assert( !queued.empty() && queued != initial && std::equal( initial.begin(), initial.end(), borrowed ) );

    // All remaining knobs respond while the loop is running.
    const auto beforePatch = w.draft.synth;
    tap( c, 360, 190 );
    tap( c, 190, 325 );
    tap( c, 350, 325 );
    tap( c, 510, 325 );
    tap( c, 680, 325 );
    assert( w.playing && w.draft.synth.resonance_permille != beforePatch.resonance_permille );
    assert( w.draft.synth.envelope.attack_ms != beforePatch.envelope.attack_ms );
    assert( w.draft.synth.envelope.decay_ms != beforePatch.envelope.decay_ms );
    assert( w.draft.synth.envelope.sustain_permille != beforePatch.envelope.sustain_permille );
    assert( w.draft.synth.envelope.release_ms != beforePatch.envelope.release_ms );
    assert( std::equal( initial.begin(), initial.end(), borrowed ) );

    const auto latest = queued;
    tap( c, 460, 88 );
    assert( w.draft.synth.waveform == Waveform::Saw && w.playing && queued != latest );
    assert( std::equal( initial.begin(), initial.end(), borrowed ) );

    // No queue support: safely replace with the other immutable slot.
    queue_available = false;
    tap( c, 210, 190 );
    assert( w.playing && borrowed != original );
    queue_available = true;

    const auto* replacement = borrowed;
    const std::vector<int16_t> replaced( borrowed, borrowed + 2 * borrowed_frames );

    tap( c, 210, 190 );
    assert( w.playing && borrowed == replacement && queued != replaced );
    assert( std::equal( replaced.begin(), replaced.end(), borrowed ) );
    stop_available = false;
    tap( c, 400, 423 );
    assert( w.playing && w.screen == SynthScreen );
    stop_available = true; // Apply stops the audition before returning to the sequencer.
    tap( c, 400, 423 );
    assert( w.screen == Sequencer && w.song.channelCount() == 4 && !w.playing && !borrowed );
    tap( c, 370, 83 );
    assert( w.screen == BankScreen );
    tap( c, 590, 125 );
    assert( w.draft.bank.program == 1 );

    for ( int i = 0; i < 15; ++i ) {
        tap( c, 752, 70 );
    }

    tap( c, 590, 345 );
    assert( w.draft.bank.program == 127 );
    tap( c, 120, 70 );
    assert( bankCount( w.draft.bank ) == 8 );
    tap( c, 120, 70 );
    assert( bankCount( w.draft.bank ) == 128 );

    // A project may name a valid but unsupported external bank. Do not
    // advertise audition/select, mutate the track, or silently substitute.
    w.draft.bank.bank.assign( "EXTERNAL" );
    w.render( c );
    assert( bankCount( w.draft.bank ) == 0 );

    for ( unsigned i = 0; i < w.button_count; ++i )
        assert( w.buttons[i].action != Audition && w.buttons[i].action != Apply );

    w.action( c, Apply );
    assert( w.screen == BankScreen && w.song.channelCount() == 4 );
    tap( c, 120, 70 );
    assert( bankCount( w.draft.bank ) == 128 && w.draft.bank.program == 0 );
    tap( c, 720, 26 );
    assert( w.playing && borrowed && borrowed_frames == w.audition_frames );
    assert( std::any_of( borrowed, borrowed + 2 * borrowed_frames, []( int16_t v ) { return v != 0; } ) );
    assert( w.liveDraftAudition() && borrowed[0] == 0 && borrowed[2 * borrowed_frames - 1] == 0 );

    // Rapid bank browsing replaces the sounding immutable slot immediately;
    // no Stop, no deferred one-second boundary, no song edit until Select.
    const std::vector<int16_t> bankInitial( borrowed, borrowed + 2 * borrowed_frames );
    const auto* bankPtr = borrowed;

    tap( c, 590, 125 );
    assert( w.playing && w.draft.bank.program == 1 && borrowed != bankPtr && queued.empty() );
    assert( !std::equal( bankInitial.begin(), bankInitial.end(), borrowed ) );
    bankPtr = borrowed;
    tap( c, 752, 70 );
    assert( w.bank_page == 1 && borrowed == bankPtr );
    tap( c, 200, 125 );
    assert( w.playing && w.draft.bank.program == 8 && borrowed != bankPtr );
    tap( c, 120, 70 );
    assert( w.playing && bankCount( w.draft.bank ) == 8 && w.draft.bank.program == 0 );

    for ( unsigned j = 0; j < 4; ++j ) {
        const auto* old = borrowed;
        tap( c, ( j % 2 ) ? 200 : 590, 198 );
        assert( w.playing && borrowed != old && queued.empty() );
    }

    assert( w.song.channelCount() == 4 );
    stop_available = false;
    tap( c, 400, 423 );
    assert( w.screen == BankScreen && w.playing );
    stop_available = true;
    tap( c, 720, 26 );
    assert( !w.playing && !borrowed );
    tap( c, 400, 423 );
    assert( w.song.channelCount() == 5 );
    tap( c, 530, 83 );
    assert( w.screen == SampleScreen && w.waveform.model().available() );

    // Actual plot width is 784 pixels at M, 1254 at L, 1568 at 2x M.
    // The sample (7680 frames) is large enough to have one exact bin per pixel.
    assert( w.waveform.model().peak_count() == 784 );
    static_assert( sizeof w.bins <= 8192, "bounded peak cache" );

    auto verify_peaks = [&]( size_t expected ) {
        assert( w.waveform.model().peak_count() == expected );
        for ( size_t x = 0; x < expected; ++x ) {
            int16_t lo = 32767, hi = -32768;

            for ( size_t f = x * 7680 / expected; f < ( x + 1 ) * 7680 / expected; ++f ) {
                lo = std::min( lo, w.kick[f] );
                hi = std::max( hi, w.kick[f] );
            }

            WaveformPeak peak{};
            assert( w.waveform.model().peak_at( int( x ), int( expected ), peak ) );
            assert( peak.low == lo && peak.high == hi );
        }
    };
    verify_peaks( 784 );
    screen( 1280, 720 );
    w.render( c );
    verify_peaks( 1254 );
    screen( 1600, 960 );
    w.render( c );
    verify_peaks( 1568 );

    // Very large geometry is deliberately capped (no heap growth).
    w.width = 3200;
    w.refreshWave();
    verify_peaks( Workspace::max_wave_bins );
    screen( 800, 480 );
    w.render( c );
    verify_peaks( 784 );

    // Geometry unchanged: refresh does not rebuild bins (or cancel an active
    // trim gesture); the original sample remains available for transport.
    PocketOSEvent drag{};
    drag.type = PocketOSEventType::DragStart;
    drag.x = 8;
    drag.y = 170;
    assert( w.waveform.event( c, drag ) );
    w.render( c );
    drag.type = PocketOSEventType::DragEnd;
    assert( w.waveform.event( c, drag ) );
    tap( c, 710, 25 );
    assert( w.playing && nonzero() > 0 );

    const auto* sampleOriginal = borrowed;
    const std::vector<int16_t> sampleInitial( borrowed, borrowed + 2 * borrowed_frames );
    const auto sampleBefore = w.draft.sample;

    // Test a drag of the pitch knob during playback, not just taps.
    for ( const auto type :
        { PocketOSEventType::DragStart, PocketOSEventType::Drag, PocketOSEventType::DragEnd } ) {
        PocketOSEvent e{};
        e.type = type;
        e.x = type == PocketOSEventType::DragStart ? 140 : 205;
        e.y = 350;
        assert( w.event( c, e ) );
        w.render( c );
    }

    assert( w.playing && w.draft.sample.pitch_semitones != sampleBefore.pitch_semitones &&
        queued != sampleInitial && !queued.empty() );

    const auto pitched = queued;
    tap( c, 400, 350 );
    assert( w.playing && w.draft.sample.gain_centidb != sampleBefore.gain_centidb && queued != pitched );
    tap( c, 400, 280 );
    assert( w.playing && w.draft.sample.mode == SampleMode::Loop );

    const auto beforeRelease = queued;
    tap( c, 660, 350 );
    assert( w.playing && w.draft.sample.release_ms != sampleBefore.release_ms && queued != beforeRelease );

    const auto beforeTrim = queued;
    tap( c, 80, 170 );
    assert( w.playing && w.draft.sample.start_frame > 0 && queued != beforeTrim );
    assert(
        borrowed == sampleOriginal && std::equal( sampleInitial.begin(), sampleInitial.end(), borrowed ) );

    // Import remains blocked during playback; SELECT must detach before commit.
    tap( c, 520, 75 );
    assert( !w.import_id && w.playing );
    stop_available = false;
    tap( c, 400, 423 );
    assert( w.screen == SampleScreen && w.playing );
    stop_available = true;
    tap( c, 48, 25 );
    assert( w.screen == Sequencer && !w.playing && !borrowed );
    tap( c, 530, 83 );
    assert( w.screen == SampleScreen );
    tap( c, 520, 75 );
    assert( w.import_id && w.draft.sample.end_frame == 2 && w.waveform.model().peak_count() == 2 );
    tap( c, 400, 280 );
    assert( w.draft.sample.mode == SampleMode::Loop );
    tap( c, 400, 423 );
    assert( w.song.channelCount() == 6 );
    tap( c, 660, 420 );
    assert( w.screen == Keyboard );

    auto cell = w.selection.selection();
    tap( c, 28, 345 );
    assert( w.selection.selection().row == cell.row + 1 );
    tap( c, 710, 404 );
    assert( w.screen == Sequencer );
    tap( c, 386, 420 );
    assert( w.screen == Mixer );
    tap( c, 90, 302 );
    assert( w.channel().mix.mute );
    tap( c, 48, 25 );
    tap( c, 214, 420 );
    assert( w.song.patternCount() == 2 );
    tap( c, 482, 420 );
    assert( w.screen == Arrangement );
    tap( c, 68, 370 );
    assert( w.song.orderCount() == 2 );
    tap( c, 310, 370 );

    OrderEntry o{};
    assert( w.song.orderAt( 0, o ) == Result::Ok && o.pattern == w.pattern_id );
    tap( c, 700, 370 );
    assert( w.song.orderAt( 0, o ) == Result::Ok && o.repeats == 2 );
    tap( c, 48, 25 );
    tap( c, 68, 83 );
    assert( w.screen == Project );
    tap( c, 160, 300 );
    assert( !saved_project.empty() );

    const auto saved_bpm = w.song.bpm();
    w.song.setBpm( 199 );
    tap( c, 600, 300 );
    assert( w.song.bpm() == saved_bpm && w.import_id );
    saved_project[5] ^= 1;
    w.song.setBpm( 201 );
    tap( c, 600, 300 );
    assert( w.song.bpm() == 201 );
    w.song.setBpm( saved_bpm );
    screen( 1280, 720 );
    w.render( c );
    tap( c, 48, 25 );
    tap( c, 216, 83 );
    w.render( c );
    tap( c, 48, 25 );
    assert( validateSong( w.song ) == Result::Ok );
    stream_available = true;
    screen( 800, 480 );
    w.render( c );

    // New pattern has no events; choose earlier seeded pattern.
    tap( c, 35, 420 );
    tap( c, 716, 25 );
    assert( w.streaming && w.playing && pull );

    int16_t block[512]{};
    bool sound = false;

    for ( unsigned i = 0; i < 20; ++i ) {
        pull( pull_user, block, 256 );
        for ( auto x : block )
            sound |= x != 0;
    }

    assert( sound && w.player.state().mode == riddim::v2::TransportMode::Pattern );
    tap( c, 386, 420 );
    assert( w.screen == Mixer );
    tap( c, 90, 302 );
    pull( pull_user, block, 256 );
    w.render( c );
    assert( w.player.level( w.channel().id, w.report.master ) == riddim::v2::Result::Ok );
    tap( c, 48, 25 );
    tap( c, 572, 25 );
    tap( c, 660, 420 );
    assert( w.screen == Keyboard );
    tap( c, 28, 345 );

    for ( unsigned i = 0; i < 10; ++i ) {
        pull( pull_user, block, 256 );
        w.render( c );
    }

    assert( w.player.state().recording );
    tap( c, 710, 25 );
    assert( !w.playing && !w.streaming && !pull );
    exit( c );
    assert( !active && !borrowed );

    // Hosted test owns the state and can release it; device retains buffers.
    delete workspace;
    workspace = nullptr;
    capture_available = true;
    assert( open( c ) );

    auto& rec = *workspace;
    tap( c, 530, 83 );
    tap( c, 705, 75 );
    assert( rec.capturing && receive_pcm );

    int16_t captured[512];

    for ( unsigned j = 0; j < 512; ++j )
        captured[j] = int16_t( j - 256 );

    receive_pcm( capture_user, captured, 512, 16000 );
    tap( c, 705, 75 );
    assert( !rec.capturing && !receive_pcm && rec.import_id && rec.import_asset.frames == 512 );
    assert( rec.import_asset.samples[0] == -256 && rec.import_asset.samples[511] == 255 &&
        rec.waveform.model().available() );

    // Selection excludes louder samples elsewhere; normalize quietly recorded
    // PCM far beyond the old +12 dB bound while retaining original samples.
    rec.waveform.set_trim( { 246, 267 } );
    Workspace::trim( &rec, { 246, 267 } );
    assert( rec.selected_peak == 10 );
    tap( c, 710, 25 );
    assert( rec.playing );

    const std::vector<int16_t> quiet( borrowed, borrowed + 2 * borrowed_frames );
    tap( c, 660, 280 );

    const auto normalized = rec.draft.sample.gain_centidb;
    assert( normalized > 1200 && normalized < sample_gain_max && rec.playing );
    assert( rec.draft.sample.start_frame == 246 && rec.draft.sample.end_frame == 267 );
    assert( rec.waveform.model().trim().start == 246 && rec.waveform.model().trim().end == 267 );
    assert( rec.import_asset.samples[246] == -10 && rec.import_asset.samples[266] == 10 );
    assert( rec.import_asset.samples[0] == -256 && rec.import_asset.samples[511] == 255 );

    WaveformPeak amplified{};
    assert( rec.waveform.model().peak_at( 246, 512, amplified ) );
    assert( amplified.low <= -29170 && amplified.low >= -29204 && amplified.high == amplified.low );
    assert( !queued.empty() && queued != quiet && std::equal( quiet.begin(), quiet.end(), borrowed ) );

    // Silent single-frame selection does not generate infinite gain or PCM.
    tap( c, 710, 25 );
    rec.waveform.set_trim( { 256, 257 } );
    Workspace::trim( &rec, { 256, 257 } );
    tap( c, 660, 280 );
    assert( rec.draft.sample.gain_centidb == normalized && rec.selected_peak == 0 );
    rec.waveform.set_trim( { 246, 267 } );
    Workspace::trim( &rec, { 246, 267 } );
    tap( c, 660, 280 );
    tap( c, 400, 423 );
    tap( c, 68, 83 );
    tap( c, 160, 300 );
    assert( !saved_project.empty() );
    tap( c, 600, 300 );
    assert( rec.import_asset.frames == 512 && rec.import_asset.samples[511] == 255 );

    Channel savedChannel{};
    Instrument saved{};

    assert( rec.song.channelAt( rec.song.channelCount() - 1, savedChannel ) == Result::Ok );
    assert( findInstrument( rec.song, savedChannel.instrument, saved ) == Result::Ok );
    assert( saved.sample.gain_centidb == normalized && saved.sample.start_frame == 246 &&
        saved.sample.end_frame == 267 );

    // Stereo peak sees both channels and the negative full-scale sentinel.
    const int16_t stereo[] = { 100, -32768, -25, 40, 1200, 5 };
    const PcmAsset pcm{ stereo, 3, 16000, 2 };

    assert( samplePeak( pcm, 0, 1 ) == 32768 && samplePeak( pcm, 1, 2 ) == 40 &&
        samplePeak( pcm, 2, 3 ) == 1200 );
    assert( samplePeak( pcm, 2, 4 ) == 0 && sampleGainForPeak( 0, 29204 ) == 0 );
    assert( sampleGainForPeak( 32768, 29204 ) == -101 || sampleGainForPeak( 32768, 29204 ) == -100 );
    exit( c );
    delete workspace;
    workspace = nullptr;
    assert( open( c ) );
    tap( c, 530, 83 );
    tap( c, 705, 75 );
    assert( receive_pcm );

    for ( unsigned j = 0; j < 64; ++j )
        receive_pcm( capture_user, captured, 512, 16000 );

    workspace->render( c );
    assert( !receive_pcm && workspace->import_asset.frames == 32768 );
    exit( c );
    delete workspace;
    workspace = nullptr;
    puts( "RIDDIM V2 NATIVE WORKSPACE PASS" );
}
