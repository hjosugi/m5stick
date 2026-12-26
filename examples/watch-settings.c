#include "gadget.h"

GADGET_MANIFEST("{\"api\":\"1.5\",\"name\":\"watch-settings\",\"title\":\"Watch Settings\",\"requires\":[\"rect\"]}");

// Only the four opt-in desktop names and weather choice cross the USB bridge.
// No chat, microphone or filesystem access is requested.
static const char *cities[] = {
    "Off", "Tokyo", "Sapporo", "Sendai", "Yokohama", "Niigata", "Kanazawa",
    "Nagoya", "Kyoto", "Osaka", "Kobe", "Hiroshima", "Takamatsu", "Fukuoka",
    "Kagoshima", "Naha"
};
static const char *fields[] = {"Weather", "Build", "Calendar", "Slack", "Discord", "Send to PC"};
static int32_t heading, value, hint;
static unsigned row, city = 1, mask;
static int exported, touch, half, pressed;

static int32_t label(int y, int font, int color) {
    int32_t id = ui_create(W_LABEL, UI_ROOT);
    ui_set(id, P_TEXT_FONT, font);
    ui_set(id, P_TEXT_COLOR, color);
    ui_set(id, P_ALIGN, ALIGN_CENTER);
    ui_set(id, P_Y, y);
    return id;
}

static void draw(void) {
    ui_set_text(heading, P_TEXT, fields[row]);
    const char *status = row == 0 ? cities[city] :
        row == 5 ? (exported ? "Ready" : "Export") : (mask & (1u << (row - 1)) ? "On" : "Off");
    ui_set_text(value, P_TEXT, status);
    const char *help = row == 5 ? "A:export B:next" : "A:change B:next";
    if (touch) help = row == 5 ? "< Export   Next >" : "< Change   Next >";
    ui_set_text(hint, P_TEXT, help);
}

GADGET_EXPORT(on_start) void on_start(void) {
    row = mask = 0;
    pressed = exported = 0;
    city = 1;
    touch = sys_info(INFO_TOUCH) == 1;
    half = sys_info(INFO_SCREEN_WIDTH) / 2;
    ui_set(UI_ROOT, P_BG_COLOR, 0x080d13);
    heading = label(-42, FONT_14, 0x9ceae0);
    value = label(0, FONT_20, 0xffffff);
    hint = label(42, FONT_14, 0xffffff);
    sys_log("WCSET pending");
    draw();
}

GADGET_EXPORT(on_event) void on_event(int32_t type, int32_t a, int32_t b) {
    if (touch && type == EV_TOUCH_DOWN) {
        pressed = a < half ? BUTTON_PRIMARY : BUTTON_SECONDARY;
        return;
    }
    if (touch && type == EV_TOUCH_UP) {
        int button = a < half ? BUTTON_PRIMARY : BUTTON_SECONDARY;
        int start = pressed;
        pressed = 0;
        if (button != start) return;
        a = button;
    } else if (type != EV_BUTTON || b != BTN_UP) {
        return;
    }
    if (a == BUTTON_SECONDARY) {
        row = (row + 1) % 6;
    } else if (a == BUTTON_PRIMARY) {
        if (row == 5) {
            char settings[] = "WCSET 00 0000";
            settings[6] += city / 10;
            settings[7] += city % 10;
            for (int i = 0; i < 4; i++) settings[9+i] += (mask >> i) & 1u;
            sys_log(settings);
            exported = 1;
        } else {
            if (exported) sys_log("WCSET pending");
            exported = 0;
            if (row == 0) city = (city + 1) % (sizeof cities / sizeof cities[0]);
            else mask ^= 1u << (row - 1);
        }
    }
    draw();
}

GADGET_EXPORT(on_stop) void on_stop(int32_t reason) { (void)reason; }
