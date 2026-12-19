// ----------------------------------------------------------------------------
// TIME
// ----------------------------------------------------------------------------
#if POCKET_OS_APP_TIME
constexpr uint16_t TIME_ACCENT = 0x07FF;

static void time_update(PocketOSAppContext& c) {
    const bool dark=c.service_bool("THEME","dark",false);
    c.clear(dark?0x0000:0xffff);
    const char* t=c.service_bool("DATETIME","ready",false)
        ?c.service_string("DATETIME","hhmm","--:--"):"--:--";
    pocketos_time::render(c.width(),c.height(),t,[&](int x,int y,int w,unsigned coverage){
        c.fill_rect(x,y,w,1,0,pocketos_time::color(dark,coverage));
    });
}
#endif
