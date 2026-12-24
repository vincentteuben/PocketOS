//
//   ####  ###  ####  #####
//  #     #   # #   # #
//  #     #   # ####  ####
//  #     #   # #  #  #
//   ####  ###  #   # #####
//
//  PocketOS - core - context
//

// Includes
#include "pocketos/internal.h"
#include "pocketos/registry_schema.h"
#include "runtime/application_abi.h"

namespace {
PocketOSApplicationAbi abi_for( PocketOS* os, const char* id ) {
    return pocket_os_application_abi( *os, id );
}

size_t text_length( const char* s ) {
    size_t n = 0;

    while ( s && s[n] )
        ++n;

    return n;
}

PocketOSAbiValue abi_value( uint32_t type ) {
    PocketOSAbiValue v{};
    v.struct_size = sizeof( v );
    v.type = type;
    return v;
}
}


PocketOSAppContext::PocketOSAppContext( PocketOS* os, const char* id ) : os_( os ), app_id_( id ) {
}

bool PocketOSAppContext::play_pcm( const int16_t* samples, size_t frames, uint32_t rate, uint8_t channels ) {
    return os_->app_play_pcm( samples, frames, rate, channels );
}

bool PocketOSAppContext::loop_pcm( const int16_t* samples, size_t frames, uint32_t rate, uint8_t channels ) {
    return os_->app_loop_pcm( samples, frames, rate, channels );
}

bool PocketOSAppContext::stop_pcm_loop() {
    return os_->app_stop_pcm_loop();
}

bool PocketOSAppContext::supports_stream_pcm() const {
    return os_->app_supports_stream_pcm();
}

bool PocketOSAppContext::stream_pcm( void ( *render )( void*, int16_t*, size_t ), void* user ) {
    return os_->app_stream_pcm( render, user );
}

bool PocketOSAppContext::queue_pcm_loop(
    const int16_t* samples, size_t frames, uint32_t rate, uint8_t channels ) {
    return os_->app_queue_pcm_loop( samples, frames, rate, channels );
}

bool PocketOSAppContext::service_bool( const char* s, const char* k, bool fb ) const {
    auto a = abi_for( os_, app_id_ );
    auto v = abi_value( 0 );

    if ( a.services->get( a.handle, s, text_length( s ), k, text_length( k ), &v ) != POCKETOS_ABI_OK )
        return fb;

    return v.type == POCKETOS_ABI_VALUE_BOOL ? v.int_value != 0
                                             : ( v.type == POCKETOS_ABI_VALUE_INT ? v.int_value != 0 : fb );
}

int PocketOSAppContext::service_int( const char* s, const char* k, int fb ) const {
    auto a = abi_for( os_, app_id_ );
    auto v = abi_value( 0 );

    if ( a.services->get( a.handle, s, text_length( s ), k, text_length( k ), &v ) != POCKETOS_ABI_OK )
        return fb;
    if ( v.type == POCKETOS_ABI_VALUE_INT || v.type == POCKETOS_ABI_VALUE_BOOL ) return v.int_value;
    if ( v.type == POCKETOS_ABI_VALUE_FLOAT && v.float_value >= -2147483648.0f &&
        v.float_value < 2147483648.0f )
        return static_cast<int>( v.float_value );

    return fb;
}

float PocketOSAppContext::service_float( const char* s, const char* k, float fb ) const {
    auto a = abi_for( os_, app_id_ );
    auto v = abi_value( 0 );

    if ( a.services->get( a.handle, s, text_length( s ), k, text_length( k ), &v ) != POCKETOS_ABI_OK )
        return fb;
    if ( v.type == POCKETOS_ABI_VALUE_FLOAT ) return v.float_value;
    if ( v.type == POCKETOS_ABI_VALUE_INT ) return static_cast<float>( v.int_value );
    return fb;
}

const char* PocketOSAppContext::service_string( const char* s, const char* k, const char* fb ) const {
    auto a = abi_for( os_, app_id_ );
    auto v = abi_value( 0 );

    if ( a.services->get( a.handle, s, text_length( s ), k, text_length( k ), &v ) != POCKETOS_ABI_OK ||
        v.type != POCKETOS_ABI_VALUE_STRING )
        return fb;

    auto& state = *os_->state_;
    state.service_string_slot = ( state.service_string_slot + 1 ) & 3;

    auto& out = state.service_string_slots[state.service_string_slot];
    pocketos::str_copy( out, sizeof( out ), v.string_value );
    return out;
}

void PocketOSAppContext::service_set_bool( const char* s, const char* k, bool x ) {
    auto a = abi_for( os_, app_id_ );
    auto v = abi_value( POCKETOS_ABI_VALUE_BOOL );

    v.int_value = x ? 1 : 0;
    a.services->set( a.handle, s, text_length( s ), k, text_length( k ), &v );
}

void PocketOSAppContext::service_set_int( const char* s, const char* k, int x ) {
    auto a = abi_for( os_, app_id_ );
    auto v = abi_value( POCKETOS_ABI_VALUE_INT );

    v.int_value = x;
    a.services->set( a.handle, s, text_length( s ), k, text_length( k ), &v );
}

void PocketOSAppContext::service_set_float( const char* s, const char* k, float x ) {
    auto a = abi_for( os_, app_id_ );
    auto v = abi_value( POCKETOS_ABI_VALUE_FLOAT );

    v.float_value = x;
    a.services->set( a.handle, s, text_length( s ), k, text_length( k ), &v );
}

void PocketOSAppContext::service_set_string( const char* s, const char* k, const char* value ) {
    auto a = abi_for( os_, app_id_ );
    auto v = abi_value( POCKETOS_ABI_VALUE_STRING );

    pocketos::str_copy( v.string_value, sizeof( v.string_value ), value );
    a.services->set( a.handle, s, text_length( s ), k, text_length( k ), &v );
}

size_t PocketOSAppContext::registry_count() const {
    return pocketos::registry_count( *os_ );
}

bool PocketOSAppContext::registry_read( size_t index, PocketOSRegistryRow& out ) const {
    return pocketos::registry_read( *os_, index, out );
}

bool PocketOSAppContext::service_read( const char* s, const char* k, PocketOSValue& out ) const {
    return os_->app_service_get( s, k, out );
}

bool PocketOSAppContext::registry_write( const PocketOSRegistryRow& row, const PocketOSValue& value ) {
    if ( row.layer != PocketOSRegistryLayer::Services || row.path[0] != '/' ) return false;

    size_t length = 0;

    while ( length < sizeof( row.path ) && row.path[length] )
        ++length;

    if ( length == sizeof( row.path ) ) return false;

    const char* slash = row.path + 1;

    while ( *slash && *slash != '/' )
        ++slash;

    if ( !*slash || slash - row.path > 9 ) return false;

    char service[9] = {};
    memcpy( service, row.path + 1, slash - row.path - 1 );

    PocketOSValue current{};

    if ( !os_->app_service_get( service, slash + 1, current ) || current.type != row.value.type )
        return false;

    const auto* spec = pocketos_registry::find( service, slash + 1 );
    return spec && spec->editable && os_->app_service_set_checked( service, slash + 1, value );
}

uint32_t PocketOSAppContext::millis() const {
    auto a = abi_for( os_, app_id_ );
    return a.system->millis( a.handle );
}

uint32_t PocketOSAppContext::micros() const {
    auto a = abi_for( os_, app_id_ );
    return a.system->micros( a.handle );
}

bool PocketOSAppContext::millis64( uint64_t& value ) const {
    const auto a = abi_for( os_, app_id_ );
    value = 0;
    return a.system &&
        a.system->struct_size >= offsetof( PocketOSAbiSystemApi, millis64 ) + sizeof( a.system->millis64 ) &&
        a.system->millis64 && a.system->millis64( a.handle, &value ) == POCKETOS_ABI_OK;
}

bool PocketOSAppContext::micros64( uint64_t& value ) const {
    const auto a = abi_for( os_, app_id_ );
    value = 0;
    return a.system &&
        a.system->struct_size >= offsetof( PocketOSAbiSystemApi, micros64 ) + sizeof( a.system->micros64 ) &&
        a.system->micros64 && a.system->micros64( a.handle, &value ) == POCKETOS_ABI_OK;
}

void PocketOSAppContext::profile_reset_present_cadence() {
    if ( os_ ) pocketos::S( os_ )->render_profiler.reset_cadence = true;
}

void PocketOSAppContext::profile_render( PocketOSRenderStage stage, uint32_t elapsed_us ) {
    if ( os_->platform_.micros ) os_->state_->render_profiler.note( stage, elapsed_us );
}

uint16_t PocketOSAppContext::width() const {
    auto a = abi_for( os_, app_id_ );
    return a.system->width( a.handle );
}

uint16_t PocketOSAppContext::height() const {
    auto a = abi_for( os_, app_id_ );
    return a.system->height( a.handle );
}

int PocketOSAppContext::text_width( const char* v, PocketOSTextSize s ) const {
    return os_->state_->graphics.text_width( v, s );
}

int PocketOSAppContext::text_height( PocketOSTextSize s ) const {
    return os_->state_->graphics.text_height( s );
}

bool PocketOSAppContext::gui_retain_line_graph(
    int x, int y, int w, int h, const float* v, int n, uint16_t a ) {
    return pocketos::gui_retain_line_graph( *os_, x, y, w, h, v, n, a );
}

void PocketOSAppContext::gui_remember_line_graph(
    int x, int y, int w, int h, const float* v, int n, uint16_t a ) {
    pocketos::gui_remember_line_graph( *os_, x, y, w, h, v, n, a );
}

void PocketOSAppContext::gui_page_header( const char* a, const char* b ) {
    pocketos::gui_page_header( *os_, a, b );
}

bool PocketOSAppContext::reuse_opaque_region(
    int x, int y, int w, int h, uint16_t bg, const void* key, size_t bytes ) {
    return os_->state_->graphics.clear_retaining( x, y, w, h, bg, key, bytes );
}

bool PocketOSAppContext::reuse_opaque_region_prefix(
    int x, int y, int w, int h, uint16_t bg, const void* key, size_t bytes, size_t prefix, void* previous ) {
    return os_->state_->graphics.clear_retaining_prefix( x, y, w, h, bg, key, bytes, prefix, previous );
}

void PocketOSAppContext::remember_opaque_region( int x, int y, int w, int h, const void* key, size_t bytes ) {
    os_->state_->graphics.remember_region( x, y, w, h, key, bytes );
}

void PocketOSAppContext::gui_page( const char* a, const char* b ) {
    pocketos::gui_page( *os_, a, b );
}

void PocketOSAppContext::gui_panel( int x, int y, int w, int h, int r, bool e ) {
    pocketos::gui_panel( *os_, x, y, w, h, r, e );
}

void PocketOSAppContext::gui_button( int x, int y, int w, int h, const char* l, bool p, bool s ) {
    pocketos::gui_button( *os_, x, y, w, h, l, p, s, os_->state_->silk.app_touches( { x, y, w, h } ) );
}

void PocketOSAppContext::gui_toggle( int x, int y, int w, bool on ) {
    pocketos::gui_toggle( *os_, x, y, w, on );
}

void PocketOSAppContext::gui_progress( int x, int y, int w, float v, uint16_t a, bool k ) {
    pocketos::gui_progress( *os_, x, y, w, v, a, k );
}

void PocketOSAppContext::gui_metric( int x, int y, int w, int h, const char* l, const char* v, int s ) {
    pocketos::gui_metric( *os_, x, y, w, h, l, v, s );
}

void PocketOSAppContext::gui_list_row( int x, int y, int w, const char* l, const char* r, bool s ) {
    pocketos::gui_list_row( *os_, x, y, w, l, r, s );
}

void PocketOSAppContext::gui_status_chip( int x, int y, const char* t, bool g ) {
    pocketos::gui_status_chip( *os_, x, y, t, g );
}

void PocketOSAppContext::gui_sparkline( int x, int y, int w, int h, const float* v, int c, uint16_t a ) {
    pocketos::gui_sparkline( *os_, x, y, w, h, v, c, a );
}

void PocketOSAppContext::gui_line_graph( int x, int y, int w, int h, const float* v, int c, uint16_t a ) {
    pocketos::gui_line_graph( *os_, x, y, w, h, v, c, a );
}

void PocketOSAppContext::gui_gauge( int x, int y, int r, float v, uint16_t a ) {
    pocketos::gui_gauge( *os_, x, y, r, v, a );
}

PocketOSListViewLayout PocketOSAppContext::gui_list_begin(
    PocketOSListViewState& s, const char* t, const char* st, int n, int rh ) {
    return pocketos::gui_list_begin( *os_, s, t, st, n, rh );
}

void PocketOSAppContext::gui_list_item(
    const PocketOSListViewLayout& l, int i, const char* p, const char* s, const char* b, bool w ) {
    pocketos::gui_list_item( *os_, l, i, p, s, b, w, nullptr );
}

void PocketOSAppContext::gui_list_end( const PocketOSListViewLayout& l, const PocketOSListViewState& s ) {
    pocketos::gui_list_end( *os_, l, s );
}

bool PocketOSAppContext::gui_list_event( PocketOSListViewState& s, const PocketOSEvent& e, int n ) {
    return pocketos::gui_list_event( *os_, s, e, n );
}

void PocketOSAppContext::text_at_height(
    int x, int y, PocketOSTextSize s, int h, uint16_t c, const char* v ) {
    os_->state_->graphics.text_at_height( x, y, s, h, c, v );
}

int PocketOSAppContext::text_width_at_height( const char* v, PocketOSTextSize s, int h ) const {
    return os_->state_->graphics.text_width_at_height( v, s, h );
}

void PocketOSAppContext::ui_round_rect( int x, int y, int w, int h, int r, uint16_t c ) {
    os_->state_->graphics.ui_round_rect( x, y, w, h, r, c );
}

void PocketOSAppContext::ui_fill_circle( int x, int y, int r, uint16_t c ) {
    os_->state_->graphics.ui_fill_circle( x, y, r, c );
}

void PocketOSAppContext::ui_line( int x0, int y0, int x1, int y1, uint16_t c ) {
    os_->state_->graphics.ui_line( x0, y0, x1, y1, c );
}

void PocketOSAppContext::clear( uint16_t c ) {
    auto& profiler = os_->state_->render_profiler;

    if ( !profiler.recording_app ) {
        os_->state_->graphics.clear( c );
        return;
    }

    const uint32_t start = os_->clock_micros();
    os_->state_->graphics.clear( c );
    profile_render( PocketOSRenderStage::ClearCopy, os_->clock_micros() - start );
}

void PocketOSAppContext::pixel( int x, int y, uint16_t c ) {
    os_->state_->graphics.pixel( x, y, c );
}

void PocketOSAppContext::line( int x0, int y0, int x1, int y1, uint16_t c ) {
    os_->state_->graphics.line( x0, y0, x1, y1, c );
}

void PocketOSAppContext::rect( int x, int y, int w, int h, uint16_t c ) {
    os_->state_->graphics.rect( x, y, w, h, c );
}

void PocketOSAppContext::fill_rect( int x, int y, int w, int h, int r, uint16_t c ) {
    os_->state_->graphics.round_rect( x, y, w, h, r, c, true );
}

void PocketOSAppContext::circle( int x, int y, int r, uint16_t c ) {
    os_->state_->graphics.circle( x, y, r, c );
}

void PocketOSAppContext::fill_circle( int x, int y, int r, uint16_t c ) {
    os_->state_->graphics.fill_circle( x, y, r, c );
}

void PocketOSAppContext::triangle( int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c ) {
    os_->state_->graphics.triangle( x0, y0, x1, y1, x2, y2, c );
}

void PocketOSAppContext::fill_triangle( int x0, int y0, int x1, int y1, int x2, int y2, uint16_t c ) {
    os_->state_->graphics.fill_triangle( x0, y0, x1, y1, x2, y2, c );
}

void PocketOSAppContext::text( int x, int y, PocketOSTextSize s, uint16_t c, const char* v ) {
    os_->state_->graphics.text( x, y, s, c, v );
}

void PocketOSAppContext::center_text( const char* v, int y, PocketOSTextSize s, uint16_t c ) {
    auto& g = os_->state_->graphics;
    g.text( ( g.width() - g.text_width( v, s ) ) / 2, y, s, c, v );
}

void PocketOSAppContext::draw_icon_chip(
    const PocketOSImage& i, int cx, int cy, int r, uint16_t bg, uint16_t fg, int size ) {
    fill_circle( cx, cy, r, bg );
    if ( size < 1 ) size = 1;
    draw_image_scaled( i, cx - size / 2, cy - size / 2, size, size, fg );
}

void PocketOSAppContext::draw_image( const PocketOSImage& i, int x, int y, int s, uint16_t c ) {
    os_->state_->graphics.image( i, x, y, s, c );
}

void PocketOSAppContext::draw_image_scaled( const PocketOSImage& i, int x, int y, int w, int h, uint16_t c ) {
    os_->state_->graphics.image_scaled( i, x, y, w, h, c );
}

void PocketOSAppContext::draw_sprite(
    const PocketOSImage& i, int x, int y, int w, int h, uint16_t key, bool fx, bool fy, int rot ) {
    os_->state_->graphics.image_colorkey( i, x, y, w, h, key, fx, fy, rot );
}

uint16_t PocketOSAppContext::theme_color( PocketOSThemeColor s ) const {
    const int slot = static_cast<int>( s );

    if ( slot == pocketos::ThemeAccentLow || slot == pocketos::ThemeAccentHigh ) {
        const auto* state = pocketos::S( os_ );
        if ( state && app_id_ && !pocketos::str_eq( app_id_, "LAUNCHER" ) &&
            !pocketos::str_eq( app_id_, "THEME" ) )
            for ( size_t i = 0; i < state->app_count; ++i )
                if ( pocketos::str_eq( state->apps[i].id, app_id_ ) ) {
                    const auto accent = state->apps[i].accent;

                    if ( accent )
                        return slot == pocketos::ThemeAccentHigh ? accent : pocketos::mix565( accent, 0, 65 );

                    break;
                }
    }

    return os_->theme_color( slot );
}

uint16_t PocketOSAppContext::rgb565( uint8_t r, uint8_t g, uint8_t b ) const {
    return os_->rgb565( r, g, b );
}

void PocketOSAppContext::beep( int hz, int ms ) {
    os_->app_beep( hz, ms );
}

void PocketOSAppContext::alert( const char* t, const char* m, uint32_t ms, uint16_t a ) {
    os_->app_alert( app_id_, t, m, ms, a );
}

void PocketOSAppContext::animate( float& p, float target, uint32_t duration, uint32_t delay ) {
    os_->app_animate( &p, target, duration, delay );
}

bool PocketOSAppContext::launch_app( const char* id ) {
    return os_->app_launch( id );
}

void PocketOSAppContext::restart() {
    os_->app_restart();
}

int PocketOSAppContext::target_fps() const {
    return os_->target_fps();
}

void PocketOSAppContext::set_target_fps( int fps ) {
    os_->set_target_fps( fps );
}

PocketOSCoreMode PocketOSAppContext::core_mode() const {
    return os_->core_mode();
}

void PocketOSAppContext::set_core_mode( PocketOSCoreMode mode ) {
    os_->set_core_mode( mode );
}

bool PocketOSAppContext::animations_enabled() const {
    return os_->animations_enabled();
}

void PocketOSAppContext::set_animations_enabled( bool enabled ) {
    os_->set_animations_enabled( enabled );
}

void PocketOSAppContext::invalidate() {
    os_->invalidate();
}

bool PocketOSAppContext::begin_text_edit(
    int x, int y, int w, int h, const char* initial, const char* placeholder, size_t capacity ) {
    auto* s = pocketos::S( os_ );

    if ( !s || s->boot_active || !s->app_count || !pocketos::str_eq( app_id_, s->apps[s->current_app].id ) )
        return false;

    return s->silk.begin_text_edit( *os_, { x, y, w, h }, initial, placeholder, capacity );
}

const char* PocketOSAppContext::text_edit_value() const {
    const auto* s = pocketos::S( os_ );
    return s && s->app_count && pocketos::str_eq( app_id_, s->apps[s->current_app].id )
        ? s->silk.text_edit_value()
        : "";
}

bool PocketOSAppContext::serial_logging_available() const {
    return POCKET_OS_SERVICE_LOGGING && os_->platform_.serial_write &&
        ( !os_->platform_.diagnostic_enable || os_->state_->hw.serial_ready );
}

bool PocketOSAppContext::serial_logging_enabled() const {
    return serial_logging_available() && os_->state_->log_serial;
}

bool PocketOSAppContext::console_execute( const char* line ) {
    return pocket_os_console_execute( *os_, line );
}

bool PocketOSAppContext::console_execute_script( const char* script ) {
    return pocket_os_console_execute_script( *os_, script );
}

bool PocketOSAppContext::run_package( const char* package, size_t size ) {
    return pocket_os_console_execute_package( *os_, package, size );
}

void PocketOSAppContext::console_write( const char* line ) {
    pocket_os_console_write( *os_, line );
}

size_t PocketOSAppContext::console_output_count() const {
    return pocket_os_console_output_count( *os_ );
}

const char* PocketOSAppContext::console_output_line( size_t i ) const {
    return pocket_os_console_output_line( *os_, i );
}

const char* PocketOSAppContext::console_input() const {
    return pocket_os_console_input( *os_ );
}

void PocketOSAppContext::console_clear() {
    pocket_os_console_clear( *os_ );
}

int PocketOSAppContext::http_request(
    const char* method, const char* url, const char* body, char* out, size_t cap ) {
    return os_->app_http_request( app_id_, method, url, body, out, cap );
}

int PocketOSAppContext::http_get( const char* url, char* out, size_t cap ) {
    return http_request( "GET", url, nullptr, out, cap );
}

bool PocketOSAppContext::read_file( const char* p, void* out, size_t cap, size_t& size ) {
    return os_->app_storage_read( app_id_, p, out, cap, &size );
}

PocketOSStorageReadResult PocketOSAppContext::read_file_checked(
    const char* path, void* out, size_t cap, size_t& size ) {
    return os_->app_storage_read_checked( app_id_, path, out, cap, &size );
}

bool PocketOSAppContext::write_file( const char* p, const void* data, size_t size ) {
    return os_->app_storage_write( app_id_, p, data, size );
}

bool PocketOSAppContext::publish( const char* target, const char* topic, const char* payload ) {
    return os_->app_ipc_publish( app_id_, target, topic, payload );
}

bool PocketOSAppContext::read_message( uint32_t after, PocketOSIPCMessage& message ) {
    return os_->app_ipc_read( app_id_, after, message );
}

pocketos_peripheral::Result PocketOSAppContext::peripheral( const pocketos_peripheral::Request& r ) {
    return os_->app_peripheral( app_id_, r );
}

void* PocketOSAppContext::private_memory( size_t requested ) {
    return os_->app_private_memory( app_id_, requested );
}

void PocketOSAppContext::begin_page_slide( int from, int to, int source_focus, int direction, int total ) {
    auto* s = os_->state_;
    if ( s && s->app_count &&
        ( pocketos::str_eq( app_id_, "LAUNCHER" ) || pocketos::str_eq( app_id_, "SYSTEM" ) ) &&
        pocketos::str_eq( app_id_, s->apps[s->current_app].id ) )
        s->silk.begin_page_slide( *os_, from, to, source_focus, direction, total );
}

PocketOSPageSlide PocketOSAppContext::page_slide( int destination, int total ) {
    auto* s = os_->state_;

    if ( s && s->app_count &&
        ( pocketos::str_eq( app_id_, "LAUNCHER" ) || pocketos::str_eq( app_id_, "SYSTEM" ) ) &&
        pocketos::str_eq( app_id_, s->apps[s->current_app].id ) )
        return s->silk.page_slide( *os_, destination, total );

    return {};
}

void PocketOSAppContext::cancel_page_slide() {
    auto* s = os_->state_;
    if ( s &&
        ( pocketos::str_eq( app_id_, "LAUNCHER" ) ||
            ( s->app_count && pocketos::str_eq( app_id_, "SYSTEM" ) &&
                pocketos::str_eq( app_id_, s->apps[s->current_app].id ) ) ) )
        s->silk.cancel_page_slide();
}

uint32_t PocketOSAppContext::home_icon_progress() const {
    auto* s = os_->state_;

    if ( s && s->app_count && pocketos::str_eq( app_id_, "LAUNCHER" ) &&
        ( pocketos::str_eq( app_id_, s->apps[s->current_app].id ) || s->silk.view().launcher_departure ) )
        return s->silk.home_icon_progress( *os_ );

    return pocketos::motion_one;
}

bool PocketOSAppContext::hidden() const {
    return os_->state_->graphics.covered();
}

bool PocketOSAppContext::copy_rgb565_frame( uint16_t w, uint16_t h, uint16_t* out, size_t pixels ) const {
    const auto& g = os_->state_->graphics;
    if ( !out || !g.ready() || g.width() != w || g.height() != h || pixels < size_t( w ) * h ) return false;

    auto& profiler = os_->state_->render_profiler;

    if ( profiler.recording_app && os_->platform_.micros ) {
        const uint32_t start = os_->clock_micros();
        pocketos::copy_pixels( out, g.pixels(), size_t( w ) * h );
        profiler.note( PocketOSRenderStage::ClearCopy, os_->clock_micros() - start );
    } else
        pocketos::copy_pixels( out, g.pixels(), size_t( w ) * h );

    return true;
}

// Native full-screen app compositor: no extra framebuffer, no platform access.
bool PocketOSAppContext::draw_rgb565_frame(
    uint16_t w, uint16_t h, bool ( *render )( void*, uint16_t* ), void* user ) {
    return draw_rgb565_frame( w, h, render, user, false );
}

bool PocketOSAppContext::draw_rgb565_frame(
    uint16_t w, uint16_t h, bool ( *render )( void*, uint16_t* ), void* user, bool writes_all_pixels ) {
    auto& g = os_->state_->graphics;

    // Hidden behind PULSE: the frame counts as drawn, so the app goes on.
    if ( render && g.covered() && g.width() == w && g.height() == h ) return true;
    if ( !render || !g.ready() || g.width() != w || g.height() != h ) return false;
    if ( !writes_all_pixels ) clear( 0 );

    // Record raw writes in damage AND preserved-clear history (including
    // failed callbacks). The next same-color clear must restore this region.
    g.mark_damage( 0, 0, w, h );

    if ( !render( user, writes_all_pixels ? g.overwrite_pixels() : g.pixels() ) ) {
        clear( 0 );
        return false;
    }

    return true;
}

const Resource* PocketOSAppContext::retrieve_resource( uint32_t id ) const {
    if ( const auto* resource = pocket_os_builtin_resource( id ) ) return resource;
    auto& p = os_->platform_;
    return p.resource_retrieve ? p.resource_retrieve( p.user, id ) : nullptr;
}

uint8_t PocketOSAppContext::open_file_handle( const char* path, uint8_t mode, void*& handle ) {
    return os_->app_storage_open( app_id_, path, mode, handle );
}


bool PocketOSAppContext::supports_capture_pcm() const {
    return os_->app_supports_capture_pcm();
}

bool PocketOSAppContext::capture_pcm(
    void ( *receive )( void*, const int16_t*, size_t, uint32_t ), void* user ) {
    return os_->app_capture_pcm( receive, user );
}
