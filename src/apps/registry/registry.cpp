//
//  ####  #####  #### #####  #### ##### ####  #   #
//  #   # #     #       #   #       #   #   #  # #
//  ####  ####  #  ##   #    ###    #   ####    #
//  #  #  #     #   #   #       #   #   #  #    #
//  #   # #####  #### ##### ####    #   #   #   #
//
//  PocketOS - registry
//

// Includes
#include "apps/list_state.h"
#include "apps/registry/runtime.h"
#include "apps/registry/editor.h"

#if POCKET_OS_APP_REGISTRY
namespace {
using namespace pocketos_app;
using namespace pocketos_registry_ui;

struct State {
    PocketOSListViewState list{};
    Editor editor{};
    bool settings = false;
    int top = 0, bottom = 0;
};

void registry_init( PocketOSAppContext& c ) {
    ScopedAppState<State> s( c );
    if ( s ) s.value = {};
}

void registry_settings( PocketOSAppContext& c ) {
    ScopedAppState<State> s( c );
    if ( s ) {
        s.value.settings = !s.value.settings;
        s.value.list = {};
        s.value.editor = {};
        c.invalidate();
    }
}

void registry_update( PocketOSAppContext& c ) {
    ScopedAppState<State> s( c );
    if ( !s ) return;

    if ( s.value.editor.spec >= 0 ) {
        c.clear( c.theme_color( PocketOSThemeColor::Background ) );
        draw_editor( c, Layout( c.width(), c.height() ), s.value.editor );
        return;
    }

    const int n = count( c, s.value.settings );
    auto view =
        c.gui_list_begin( s.value.list, "REGISTRY", s.value.settings ? "SETTINGS" : "ALL KEYS", n, 76 );

    s.value.top = view.top;
    s.value.bottom = view.bottom;

    for ( int i = view.first; i <= view.last && i < n; ++i ) {
        PocketOSRegistryRow r{};
        if ( !read( c, s.value.settings, i, r ) ) continue;

        char info[40], v[48];
        snprintf( info, sizeof( info ), "%s | %s | %s", group( r.layer ), type_name( r.value.type ),
            spec_index( r ) >= 0 ? "RW" : "RO" );
        format( r.value, v, sizeof( v ) );
        c.gui_list_item( view, i, r.path, info, v, false );
    }

    c.gui_list_end( view, s.value.list );
}

bool registry_event( PocketOSAppContext& c, const PocketOSEvent& event ) {
    ScopedAppState<State> s( c );
    if ( !s ) return false;
    if ( s.value.editor.spec >= 0 )
        return edit_event( c, Layout( c.width(), c.height() ), s.value.editor, event );

    if ( event.type == PocketOSEventType::KeyActivate ) {
        PocketOSRegistryRow r{};

        if ( read( c, s.value.settings, s.value.list.selected, r ) && begin( s.value.editor, r ) ) {
            c.invalidate();
            return true;
        }

        s.value.settings = !s.value.settings;
        s.value.list = {};
        c.invalidate();
        return true;
    }

    const int n = count( c, s.value.settings );

    if ( ( event.type == PocketOSEventType::KeyUp || event.type == PocketOSEventType::KeyDown ) && n > 0 ) {
        PocketOSEvent scroll = event;
        scroll.type = event.type == PocketOSEventType::KeyUp ? PocketOSEventType::SwipeDown
                                                             : PocketOSEventType::SwipeUp;
        scroll.dy = 0;
        return c.gui_list_event( s.value.list, scroll, n );
    }

    const bool handled = c.gui_list_event( s.value.list, event, n );

    if ( event.type == PocketOSEventType::Tap && event.y >= s.value.top && event.y < s.value.bottom ) {
        PocketOSRegistryRow r{};
        if ( read( c, s.value.settings, s.value.list.selected, r ) && begin( s.value.editor, r ) ) {
            c.invalidate();
            return true;
        }
    }

    return handled;
}

PocketOSQuickAction actions[] = {
    { "FILTER", "ALL / SETTINGS", pocket_os_icon( PocketOSIcon::Registry ), registry_settings } };
}


PocketOSApp pocket_os_registry_app() {
    return pocketos_app::make_descriptor( "REGISTRY", "Registry editor", pocket_os_app_icon( "REGISTRY" ),
        registry_init, registry_update, nullptr, registry_event, actions, 1, nullptr, 0, 0x07ff, false,
        true );
}
#endif
