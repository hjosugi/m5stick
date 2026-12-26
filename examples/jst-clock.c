#include "gadget.h"

GADGET_MANIFEST("{\"api\":\"1.5\",\"name\":\"jst-clock\",\"title\":\"JST Clock\",\"requires\":[\"buttons2\",\"rect\"]}");

static int32_t time_label, status_label;
static int64_t last_minute = -1;

static int32_t label(int32_t offset, int32_t font, int32_t color, const char *text) {
    int32_t id = ui_create(W_LABEL, UI_ROOT);
    ui_set(id, P_TEXT_FONT, font);
    ui_set(id, P_TEXT_COLOR, color);
    ui_set(id, P_ALIGN, ALIGN_CENTER);
    ui_set(id, P_Y, offset);
    ui_set_text(id, P_TEXT, text);
    return id;
}

static void tick(void) {
    int64_t utc = sys_time();
    int64_t minute = utc > 0 ? utc / 60000 : 0;
    if (last_minute == minute) return;
    last_minute = minute;
    if (minute == 0) {
        ui_set_text(time_label, P_TEXT, "--:--");
        return;
    }
    int local = (int)((minute + 9 * 60) % 1440);
    int h = local / 60, m = local % 60;
    char text[] = {'0' + h / 10, '0' + h % 10, ':', '0' + m / 10, '0' + m % 10, 0};
    ui_set_text(time_label, P_TEXT, text);
}

static void status(int32_t mode) {
    const char *text = "Hold to talk";
    switch (mode) {
        case MUSE_LISTENING: text = "Listening"; break;
        case MUSE_THINKING: text = "Thinking"; break;
        case MUSE_SPEAKING: text = "Speaking"; break;
        case MUSE_ERROR: text = "Muse error"; break;
        default:
            if (sys_info(INFO_CONNECTED) != 1) text = "Offline";
    }
    ui_set_text(status_label, P_TEXT, text);
}

GADGET_EXPORT(on_start) void on_start(void) {
    ui_set(UI_ROOT, P_BG_COLOR, 0x080d13);
    label(-53, FONT_14, 0x9ceae0, "JST");
    time_label = label(-19, FONT_28, 0xffffff, "--:--");
    status_label = label(20, FONT_14, 0x9ceae0, "");
    label(53, FONT_14, 0xffffff, "Side: exit");
    tick();
    status(muse_mode());
    // Let the firmware handle the microphone. The side key still exits.
    muse_talk_key(1);
    if (sys_timer(1, 1000, 1) < 0) sys_exit();
}

GADGET_EXPORT(on_event) void on_event(int32_t type, int32_t a, int32_t b) {
    if (type == EV_TIMER && a == 1) tick();
    if (type == EV_MUSE) status(a);
    if (type == EV_CONNECTION) status(muse_mode());
    if (type == EV_BUTTON && a == BUTTON_SECONDARY && b == BTN_UP) sys_exit();
}
