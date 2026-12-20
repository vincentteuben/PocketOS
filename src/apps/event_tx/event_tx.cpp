#if POCKET_OS_APP_EVENTTX
constexpr uint16_t EVENTTX_ACCENT = 0xFFE0;
static uint32_t EVENTTX_COUNT = 0;
static void eventtx_update(PocketOSAppContext& c) {
    c.gui_page("EVENT TX", "IPC PRODUCER");
    c.draw_icon_chip(pocket_os_icon(PocketOSIcon::Hello), c.width()/2, 150,
                     56, EVENTTX_ACCENT, c.theme_color(BG0), 54);
    c.gui_button(50, 250, c.width()-100, 70, "SEND HELLO", false, true);
    char count[32];snprintf(count,sizeof(count),"%u sent",(unsigned)EVENTTX_COUNT);
    c.center_text(count, 348, PocketOSTextSize::Small, c.theme_color(STD0));
}
static bool eventtx_event(PocketOSAppContext& c,const PocketOSEvent&e) {
    if(e.type!=PocketOSEventType::Tap||e.y<230||e.y>340)return false;
    char payload[40];snprintf(payload,sizeof(payload),"HelloEvent #%u",
        (unsigned)++EVENTTX_COUNT);
    const bool sent=c.publish("EVENTRX","hello",payload);
    c.alert("IPC",sent?"HelloEvent sent":"Permission denied",1800,EVENTTX_ACCENT);
    c.invalidate();return true;
}
#endif
