#if POCKET_OS_APP_EVENTRX
constexpr uint16_t EVENTRX_ACCENT = 0x07E0;
static uint32_t EVENTRX_SEQUENCE = 0;
static char EVENTRX_MESSAGE[48] = "Waiting for HelloEvent";
static void eventrx_update(PocketOSAppContext& c) {
    PocketOSIPCMessage message;
    while(c.read_message(EVENTRX_SEQUENCE,message)) {
        EVENTRX_SEQUENCE=message.sequence;
        snprintf(EVENTRX_MESSAGE,sizeof(EVENTRX_MESSAGE),"%s",message.payload);
    }
    c.gui_page("EVENT RX", "IPC CONSUMER");
    c.gui_panel(24, 112, c.width()-48, 190, 28, true);
    c.center_text(EVENTRX_MESSAGE, 188, PocketOSTextSize::Small,
                  EVENTRX_ACCENT);
    char sequence[32];snprintf(sequence,sizeof(sequence),"sequence %u",
        (unsigned)EVENTRX_SEQUENCE);
    c.center_text(sequence, 330, PocketOSTextSize::Small,c.theme_color(STD0));
}
#endif
