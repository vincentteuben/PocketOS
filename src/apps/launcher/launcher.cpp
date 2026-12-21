#include "apps/app_support.h"
#include "apps/launcher/runtime.h"

// ----------------------------------------------------------------------------
// LAUNCHER
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_LAUNCHER
#include "apps/launcher/vector_icons.h"
#include "apps/launcher/layout.h"
#include "apps/launcher/catalogue.h"

namespace {
using namespace pocketos_app;

constexpr uint16_t LAUNCHER_ACCENT = 0x259F;
// Only byte-aligned state is stored in this app's private memory. A launcher
// visit resets focus and page, while different PocketOS instances never share it.
static_assert(POCKETOS_MAX_APPS <= 255, "launcher state uses byte indices");
enum StateByte { Page, Focus, Keyboard, StateBytes };
static uint8_t* launcher_state(PocketOSAppContext& c) {
    return static_cast<uint8_t*>(c.private_memory(StateBytes));
}

static void launcher_init(PocketOSAppContext& c) {
    if (auto* state=launcher_state(c)) {
        state[Page]=0;
        state[Focus]=0;
        state[Keyboard]=0;
    }
}

static const char* launcher_label(const char* id) {
    if (!id) return "?";
    if (strcmp(id, "REGISTRY") == 0) return "REG";
    if (strcmp(id, "APPMGR") == 0) return "APPS";
    return id;
}

using LauncherLayout = pocketos_launcher::Layout;

static uint16_t launcher_icon_color(uint16_t tile) {
    // White pixel icons on the default blue in both themes. Custom bright
    // accent palettes get dark icons instead to keep them distinguishable.
    const int r = ((tile >> 11) & 31) * 255 / 31;
    const int g = ((tile >> 5) & 63) * 255 / 63;
    const int b = (tile & 31) * 255 / 31;
    return (77*r + 150*g + 29*b) / 256 >= 150 ? 0x0000 : 0xFFFF;
}

static void launcher_fit_label(PocketOSAppContext& c, const char* label,
                               PocketOSTextSize size, int height, int width,
                               char (&out)[40]) {
    snprintf(out, sizeof(out), "%s", label);
    // Presentation only: preserve the registered application name and ID.
    for (size_t i = 0; out[i]; ++i) {
        char& ch = out[i];
        if (ch >= 'A' && ch <= 'Z' && i != 0) ch += 'a' - 'A';
        else if (ch >= 'a' && ch <= 'z' && i == 0) ch -= 'a' - 'A';
    }
    if (c.text_width_at_height(out, size, height) <= width) return;
    if (c.text_width_at_height("...", size, height) > width) { out[0] = 0; return; }
    int n = (int)strlen(out);
    if (n > (int)sizeof(out) - 4) n = sizeof(out) - 4;
    for (; n >= 0; --n) {
        out[n] = '.';
        out[n + 1] = '.';
        out[n + 2] = '.';
        out[n + 3] = '\0';
        if (c.text_width_at_height(out, size, height) <= width) return;
    }
    out[0] = 0;
}

static pocketos_launcher_icons::Raster* launcher_icon_masks() {
    static POCKETOS_LARGE_BSS pocketos_launcher_icons::Raster masks[POCKETOS_LAUNCHER_ICON_CACHE_SLOTS];
    return masks;
}

// Compact single-app launcher: square tile and label, with shared hit bounds.
struct LauncherSingleTile {
    int x, y, side, label_y, hint_y;
    explicit LauncherSingleTile(PocketOSAppContext& c) {
        const int font = c.text_height(PocketOSTextSize::Normal);
        hint_y = c.height() - c.text_height(PocketOSTextSize::Small) - 2;
        const auto tokens = pocketos::display_tokens(c.width(),c.height());
        const int top = tokens.titlebar + tokens.gap;
        const int available = hint_y - top - font - 6;
        side = available < tokens.tile ? available : tokens.tile;
        if (side > c.width()) side = c.width();
        if (side < 0) side = 0;
        x = (c.width() - side) / 2;
        y = top;
        label_y = y + side + 3;
    }
    bool hit(int px, int py) const {
        return side > 0 && px >= x && px < x + side &&
               py >= y && py < y + side;
    }
};

static pocketos_launcher::VisibleCatalogue launcher_catalogue(PocketOSAppContext& c) {
    return {c.service_int("APPMGR","count"),[&](int i){
        char key[24];snprintf(key,sizeof(key),"item%d_id",i);
        return c.service_string("APPMGR",key,"");
    }};
}

#if defined(POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS) && POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS > 0
// Cache only the launcher layer, before SILK overlays. Every visual input is
// compared exactly; no hash collisions, registry pointers or app state persist.
struct LauncherScene {
    int w=0,h=0,total=0,page=0,pressed=-1,focus=-1,count=0;
    uint16_t bg=0,accent=0,std0=0,std1=0;
    struct Tile { char id[40]={},label[40]={}; uint16_t accent=0; } tiles[12];
    bool equals(const LauncherScene& b) const {
        if(w!=b.w||h!=b.h||total!=b.total||page!=b.page||pressed!=b.pressed||
           focus!=b.focus||count!=b.count||bg!=b.bg||accent!=b.accent||
           std0!=b.std0||std1!=b.std1)return false;
        for(int i=0;i<count;++i)
            if(strcmp(tiles[i].id,b.tiles[i].id)||strcmp(tiles[i].label,b.tiles[i].label)||
               tiles[i].accent!=b.tiles[i].accent)return false;
        return true;
    }
};
static POCKETOS_LARGE_BSS uint16_t launcher_layer[POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS];
static LauncherScene cached_scene;
static bool layer_valid=false;
#endif

static void launcher_update(PocketOSAppContext& c) {
    auto* state=launcher_state(c);
    if (!state) return;
    const auto catalogue=launcher_catalogue(c);
    const int total=catalogue.count;
#if POCKET_OS_APP_SPECTACLE
    const int app_count = total > 0 ? total - 1 : 0;
    // Compact two-app target: preserve the normal launcher on larger displays.
    if (pocketos::display_profile(c.width(),c.height()) == pocketos::DisplayProfile::XS && app_count == 1) {
        c.clear(c.theme_color(BG0));
        const LauncherSingleTile tile(c);
        const uint16_t accent = static_cast<uint16_t>(c.service_int("APPMGR", "item1_accent", c.theme_color(ACC1)));
        if (tile.side > 0) {
            c.fill_rect(tile.x, tile.y, tile.side, tile.side, pocketos::display_tokens(c.width(),c.height()).radius, accent);
            const int desired = pocketos::display_tokens(c.width(),c.height()).icon;
            const int icon_size = desired < tile.side ? desired : tile.side;
            const int ix = tile.x + (tile.side-icon_size)/2;
            const int iy = tile.y + (tile.side-icon_size)/2;
            auto& mask = launcher_icon_masks()[0];
            const uint16_t ink = launcher_icon_color(accent);
            if (icon_size > 0 && mask.render("SPECTACLE", icon_size)) {
                const PocketOSSurface surface{PocketOSSurfaceFormat::Mask4Bpp,
                    static_cast<uint16_t>(icon_size), static_cast<uint16_t>(icon_size),
                    static_cast<size_t>((icon_size*icon_size+1)/2), mask.pixels};
                const PocketOSImage image{PocketOSImageType::Mask, &surface};
                c.draw_image(image, ix, iy, 1, ink);
            } else if (icon_size > 0) {
                c.draw_image_scaled(pocket_os_app_icon("SPECTACLE"), ix, iy,
                                    icon_size, icon_size, ink);
            }
            c.center_text("Spectacle", tile.label_y, PocketOSTextSize::Normal, c.theme_color(STD1));
        }
        c.center_text("ENTER / SPACE", tile.hint_y, PocketOSTextSize::Small, c.theme_color(STD1));
        return;
    }
#endif
    const LauncherLayout layout(c.width(), c.height(), total);
    const int page_count = layout.page_count;
    if (state[Page] >= page_count) state[Page] = page_count - 1;
    if (!layout.valid()) { c.clear(c.theme_color(BG0)); return; }
    const bool touching = c.service_bool("INPUT", "touching");
    const int pressed_slot = touching ? layout.slot_at(
        c.service_int("INPUT", "x", -1), c.service_int("INPUT", "y", -1)) : -1;
#if defined(POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS) && POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS > 0
    LauncherScene scene{};
    const bool cacheable=size_t(c.width())*c.height()<=POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS &&
        layout.page_size<=12;
    if(cacheable){
        scene.w=c.width();scene.h=c.height();scene.total=total;scene.page=state[Page];
        scene.pressed=pressed_slot;scene.focus=state[Keyboard]?state[Focus]:-1;
        scene.bg=c.theme_color(BG0);scene.accent=c.theme_color(ACC1);
        scene.std0=c.theme_color(STD0);scene.std1=c.theme_color(STD1);
        for(int slot=0;slot<layout.page_size;++slot){
            const int item=catalogue.at(1+state[Page]*layout.page_size+slot);
            if(item<0)break;
            auto& tile=scene.tiles[scene.count++];
            char key[24];
            snprintf(key,sizeof(key),"item%d_id",item);
            snprintf(tile.id,sizeof(tile.id),"%s",c.service_string("APPMGR",key,"?"));
            snprintf(key,sizeof(key),"item%d_name",item);
            snprintf(tile.label,sizeof(tile.label),"%s",c.service_string("APPMGR",key,tile.id));
            snprintf(key,sizeof(key),"item%d_accent",item);
            tile.accent=static_cast<uint16_t>(c.service_int("APPMGR",key,scene.accent));
        }
        if(layer_valid&&cached_scene.equals(scene)){
            const PocketOSSurface surface{PocketOSSurfaceFormat::RGB565,
                static_cast<uint16_t>(scene.w),static_cast<uint16_t>(scene.h),
                size_t(scene.w)*scene.h*sizeof(uint16_t),launcher_layer};
            const PocketOSImage image{PocketOSImageType::RGB565,&surface};
            c.draw_image(image,0,0);
            return;
        }
    }
#endif
    c.clear(c.theme_color(BG0));
    for (int slot = 0; slot < layout.page_size; ++slot) {
        const int item = catalogue.at(1 + state[Page] * layout.page_size + slot);
        if (item < 0) break;
        char key[24];
        snprintf(key, sizeof(key), "item%d_id", item);
        const char* id = c.service_string("APPMGR", key, "?");
        snprintf(key, sizeof(key), "item%d_name", item);
        const char* display_name = c.service_string("APPMGR", key, id);
        const int column = slot % layout.columns;
        const int row = slot / layout.columns;
        const int tile_x = layout.x(column), tile_y = layout.y(row);
        const int tile_width = layout.tile_width, tile_height = layout.tile_height;
        const int center_x = tile_x + tile_width / 2;
        const auto size = PocketOSTextSize::Normal;
        char fitted[40];
        launcher_fit_label(c, launcher_label(display_name), size, layout.label_height, tile_width, fitted);
        const bool show_label = fitted[0] != 0;
        const int gap = layout.label_gap;
        const int radius = layout.radius;
        snprintf(key,sizeof(key),"item%d_accent",item);
        const uint16_t base=static_cast<uint16_t>(c.service_int("APPMGR",key,c.theme_color(ACC1)));
        const uint16_t accent=base?base:c.theme_color(ACC1);
        const uint16_t tile_color=slot==pressed_slot?
            static_cast<uint16_t>(((accent&0xF7DEu)>>1)+((accent&0xE79Cu)>>2)):accent;
        c.fill_rect(tile_x, tile_y, tile_width, tile_height, radius, tile_color);
        if (state[Keyboard] && slot == state[Focus])
            c.rect(tile_x, tile_y, tile_width, tile_height, c.theme_color(STD1));
        // Rasterize paths at the final physical size; no bitmap enlargement.
        // Small icons and unknown application IDs keep the original mask fallback.
        const int vector_size = layout.icon;
        // Desktop targets retain one mask per visible slot. Embedded targets
        // default to a single scratch mask, keeping their existing RAM budget.
        auto& icon_raster = launcher_icon_masks()[slot % POCKETOS_LAUNCHER_ICON_CACHE_SLOTS];
        const bool vector = icon_raster.render(id, vector_size);
        const int fallback_size = layout.icon;
        const int icon_size = vector ? vector_size : (fallback_size > 0 ? fallback_size : 1);
        const int icon_x = tile_x + (tile_width - icon_size) / 2;
        const int icon_y = tile_y + (tile_height - icon_size) / 2;
        const uint16_t ink = strcmp(id, "TODO") == 0 ? 0xFFFF : launcher_icon_color(tile_color);
        if (vector) {
            const PocketOSSurface surface{PocketOSSurfaceFormat::Mask4Bpp,
                static_cast<uint16_t>(icon_size), static_cast<uint16_t>(icon_size),
                static_cast<size_t>((icon_size * icon_size + 1) / 2), icon_raster.pixels};
            const PocketOSImage image{PocketOSImageType::Mask, &surface};
            c.draw_image(image, icon_x, icon_y, 1, ink);
        } else {
            c.draw_image_scaled(pocket_os_app_icon(id), icon_x, icon_y,
                                icon_size, icon_size, ink);
        }
        if (show_label)
            c.text_at_height(center_x - c.text_width_at_height(fitted, size, layout.label_height) / 2,
                   tile_y + tile_height + gap, size, layout.label_height, c.theme_color(STD1), fitted);
    }
    if (layout.dots > 0) {
        if (layout.direct_pages()) {
            for (int i = 0; i < layout.dot_count(); ++i) {
                c.fill_circle(layout.dot_x(i),
                              layout.bottom + layout.dots/2, i == state[Page] ? 5 : 3,
                              i == state[Page] ? c.theme_color(ACC1)
                                                  : c.theme_color(STD0));
            }
        } else if (layout.dot_pitch() >= 12) {
            const int y = layout.bottom+(layout.dots-c.text_height(PocketOSTextSize::Small))/2;
            const uint16_t ink=c.theme_color(STD1);
            c.text(layout.dot_x(0)-c.text_width("<",PocketOSTextSize::Small)/2,
                   y,PocketOSTextSize::Small,ink,"<");
            c.text(layout.dot_x(2)-c.text_width(">",PocketOSTextSize::Small)/2,
                   y,PocketOSTextSize::Small,ink,">");
            char counter[16];
            snprintf(counter,sizeof(counter),"%d/%d",state[Page]+1,page_count);
            const int counter_width=c.text_width(counter,PocketOSTextSize::Small);
            if (counter_width<=layout.dot_pitch())
                c.text(layout.dot_x(1)-counter_width/2,y,
                       PocketOSTextSize::Small,ink,counter);
            else
                c.fill_circle(layout.dot_x(1),layout.bottom + layout.dots/2,3,c.theme_color(ACC1));
        }
    }
#if defined(POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS) && POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS > 0
    if(cacheable){
        layer_valid=c.copy_rgb565_frame(static_cast<uint16_t>(scene.w),
            static_cast<uint16_t>(scene.h),launcher_layer,POCKETOS_LAUNCHER_LAYER_CACHE_PIXELS);
        if(layer_valid)cached_scene=scene;
    }
#endif
}

static bool launcher_event(PocketOSAppContext& c,
                           const PocketOSEvent& event) {
    auto* state=launcher_state(c);
    if (!state) return false;
#if POCKET_OS_APP_SPECTACLE
    if (c.width() > 160 && c.height() <= 160 && c.service_int("APPMGR", "count") == 2 &&
        event.type == PocketOSEventType::Tap) {
        if (LauncherSingleTile(c).hit(event.x, event.y))
            return c.launch_app("SPECTACLE");
        return false;
    }
#endif
    const auto catalogue=launcher_catalogue(c);
    const int total=catalogue.count;
    const LauncherLayout layout(c.width(), c.height(), total);
    const int page_count = layout.page_count;
    if (state[Page] >= page_count) state[Page] = page_count - 1;
    const int count = total > 1 ? total-1 : 0;
    if (event.type >= PocketOSEventType::KeyLeft &&
        event.type <= PocketOSEventType::KeyPreviousPage) {
        if (!count) return false;
        state[Keyboard] = true;
        int index=state[Page]*layout.page_size+state[Focus];
        if(index>=count) index=count-1;
        switch(event.type) {
            case PocketOSEventType::KeyLeft: --index; break;
            case PocketOSEventType::KeyRight: ++index; break;
            case PocketOSEventType::KeyUp: index-=layout.columns; break;
            case PocketOSEventType::KeyDown: index+=layout.columns; break;
            case PocketOSEventType::KeyNextPage:
                index=((state[Page]+1)%page_count)*layout.page_size; break;
            case PocketOSEventType::KeyPreviousPage:
                index=((state[Page]+page_count-1)%page_count)*layout.page_size; break;
            case PocketOSEventType::KeyActivate: {
                char key[24];
                snprintf(key,sizeof(key),"item%d_id",catalogue.at(index+1));
                return c.launch_app(c.service_string("APPMGR",key,""));
            }
            default: break;
        }
        index=(index%count+count)%count;
        state[Page]=index/layout.page_size;
        state[Focus]=index%layout.page_size;
        return true;
    }
    if ((event.type == PocketOSEventType::SwipeUp ||
         event.type == PocketOSEventType::SwipeLeft) && page_count > 1) {
        state[Keyboard] = false; state[Focus] = 0;
        state[Page] = (state[Page] + 1) % page_count;
        return true;
    }
    if ((event.type == PocketOSEventType::SwipeDown ||
         event.type == PocketOSEventType::SwipeRight) && page_count > 1) {
        state[Keyboard] = false; state[Focus] = 0;
        state[Page] = (state[Page] + page_count - 1) % page_count;
        return true;
    }
    if (event.type != PocketOSEventType::Tap) return false;
    const int page = layout.footer_page(event.x, event.y, state[Page]);
    if (page >= 0) {
        state[Keyboard] = false; state[Focus] = 0;
        state[Page] = page;
        return true;
    }
    const int slot = layout.slot_at(event.x, event.y);
    if (slot < 0) return false;
    const int item = catalogue.at(1 + state[Page] * layout.page_size + slot);
    if (item < 0) return false;
    char key[24];
    snprintf(key, sizeof(key), "item%d_id", item);
    return c.launch_app(c.service_string("APPMGR", key, ""));
}

} // namespace

PocketOSApp pocket_os_launcher_app() {
    return pocketos_app::make_descriptor("LAUNCHER", "Application launcher", pocket_os_app_icon("LAUNCHER"), launcher_init,
     launcher_update, nullptr, launcher_event, nullptr, 0, nullptr, 0,
     LAUNCHER_ACCENT, true);
}
#endif
