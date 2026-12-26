#include "gadget.h"

GADGET_MANIFEST("{\"api\":\"1.5\",\"name\":\"watch-settings\",\"title\":\"Watch Settings\",\"requires\":[\"rect\"]}");

// Only the four opt-in desktop names and weather choice cross the USB bridge.
// Voice mode uses the firmware talk button. No chat history is requested.
static const char *cities[] = {
    "Off", "Tokyo", "Sapporo", "Sendai", "Yokohama", "Niigata", "Kanazawa",
    "Nagoya", "Kyoto", "Osaka", "Kobe", "Hiroshima", "Takamatsu", "Fukuoka",
    "Kagoshima", "Naha"
};
static const char *fields[] = {"Weather", "Build", "Calendar", "Slack", "Discord", "Send to PC"};
static int32_t heading, value, hint;
static unsigned row, city = 1, mask;
static int exported, touch, half, pressed;

// Parse only an exact, short phrase from the live push-to-talk caption.
// Neither the caption nor an assistant reply belongs in the exported record.
enum { VOICE = 6 };
enum { NORMAL, ARMED, LISTENING, CONFIRM, RETRY };
static int phase, can_talk, candidate, choice;
static const char *places[] = {
    "天気オフ", "東京", "札幌", "仙台", "横浜", "新潟", "金沢", "名古屋",
    "京都", "大阪", "神戸", "広島", "高松", "福岡", "鹿児島", "那覇"
};
static const char *names[] = {"ビルド", "カレンダー", "スラック", "ディスコード"};

static const char *after(const char *s, const char *word) {
    while (*word) {
        char a = *s++, b = *word++;
        if (a >= 'A' && a <= 'Z') a += 'a' - 'A';
        if (b >= 'A' && b <= 'Z') b += 'a' - 'A';
        if (a != b) return 0;
    }
    return s;
}

static int ends(const char *s, const char *word) {
    const char *rest = after(s, word);
    return rest && !*rest;
}

static void sample_caption(void) {
    char text[96];
    int n = muse_caption(text, sizeof text);
    candidate = -1;
    if (n <= 0 || n >= (int)sizeof text) return;
    // Spaces and final punctuation are common in the live transcript.
    int j = 0;
    for (int i = 0; i < n; ++i) if (text[i] != ' ') text[j++] = text[i];
    text[j] = 0;
    if (j >= 3 && ends(text + j - 3, "。")) text[j-3] = 0;
    else if (j && text[j-1] == '.') text[j-1] = 0;
    for (int i = 0; i < (int)(sizeof places / sizeof places[0]); ++i) {
        const char *rest = after(text, places[i]);
        if (ends(text, cities[i]) || (rest && (!*rest || (i && ends(rest, "の天気"))))) {
            candidate = 0;
            choice = i;
            return;
        }
    }
    for (int i = 0; i < 4; ++i) {
        const char *rest = after(text, names[i]);
        if (!rest) rest = after(text, fields[i+1]);
        if (!rest) continue;
        const char *suffix = after(rest, "を");
        if (suffix) rest = suffix;
        int on = ends(rest, "オン") || ends(rest, "on");
        if (on || ends(rest, "オフ") || ends(rest, "off")) {
            candidate = i + 1;
            choice = on;
        }
        return;
    }
}

static void invalidate(void) {
    if (exported) sys_log("WCSET pending");
    exported = 0;
}

static void cancel_voice(void) {
    sys_timer_stop(1);
    muse_talk_key(0);
    phase = NORMAL;
    candidate = -1;
}

static int32_t label(int y, int font, int color) {
    int32_t id = ui_create(W_LABEL, UI_ROOT);
    ui_set(id, P_TEXT_FONT, font);
    ui_set(id, P_TEXT_COLOR, color);
    ui_set(id, P_ALIGN, ALIGN_CENTER);
    ui_set(id, P_Y, y);
    return id;
}

static void draw(void) {
    if (row == VOICE) {
        const char *title = "Voice input";
        const char *action = "Enable";
        const char *help = touch ? "< Start   Next >" : "A:start B:next";
        if (phase == ARMED || phase == LISTENING) {
            action = phase == ARMED ? "Hold A to talk" : "Listening";
            help = touch ? "Tap to cancel" : "B:cancel";
        } else if (phase == CONFIRM) {
            title = fields[candidate];
            action = candidate == 0 ? cities[choice] : choice ? "On" : "Off";
            help = touch ? "< Set   Cancel >" : "A:set B:cancel";
        } else if (phase == RETRY) {
            action = "Try again";
            help = touch ? "< Retry   Back >" : "A:retry B:back";
        }
        ui_set_text(heading, P_TEXT, title);
        ui_set_text(value, P_TEXT, action);
        ui_set_text(hint, P_TEXT, help);
        return;
    }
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
    phase = NORMAL;
    candidate = -1;
    int buttons = sys_info(INFO_BUTTONS);
    can_talk = buttons > 0 && (buttons & (1 << BUTTON_PRIMARY))
               && (touch || (buttons & (1 << BUTTON_SECONDARY)));
    ui_set(UI_ROOT, P_BG_COLOR, 0x080d13);
    heading = label(-42, FONT_14, 0x9ceae0);
    value = label(0, FONT_20, 0xffffff);
    hint = label(42, FONT_14, 0xffffff);
    sys_log("WCSET pending");
    draw();
}

GADGET_EXPORT(on_event) void on_event(int32_t type, int32_t a, int32_t b) {
    if (type == EV_TIMER && a == 1 && phase == LISTENING) {
        if (muse_mode() == MUSE_LISTENING) sample_caption();
        return;
    }
    if (type == EV_MUSE) {
        if (phase == ARMED && a == MUSE_LISTENING) {
            phase = LISTENING;
            candidate = -1;
            sys_timer(1, 100, 1);
        } else if ((phase == ARMED || phase == LISTENING) && a == MUSE_ERROR) {
            cancel_voice();
            phase = RETRY;
        } else if (phase == LISTENING && a != MUSE_LISTENING) {
            sys_timer_stop(1);
            muse_talk_key(0);
            phase = candidate < 0 ? RETRY : CONFIRM;
        }
        draw();
        return;
    }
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
    if (a != BUTTON_PRIMARY && a != BUTTON_SECONDARY) return;
    if (phase == ARMED || phase == LISTENING) {
        cancel_voice();
    } else if (phase == CONFIRM) {
        if (a == BUTTON_PRIMARY) {
            row = (unsigned)candidate;
            if (!row) city = (unsigned)choice;
            else if (choice) mask |= 1u << (row - 1);
            else mask &= ~(1u << (row - 1));
            invalidate();
        }
        cancel_voice();
    } else if (phase == RETRY && a == BUTTON_SECONDARY) {
        cancel_voice();
    } else if (a == BUTTON_SECONDARY) {
        row = (row + 1) % (can_talk ? 7 : 6);
    } else if (a == BUTTON_PRIMARY) {
        if (row == VOICE) {
            phase = ARMED;
            candidate = -1;
            muse_talk_key(1);
        } else if (row == 5) {
            char settings[] = "WCSET 00 0000";
            settings[6] += city / 10;
            settings[7] += city % 10;
            for (int i = 0; i < 4; i++) settings[9+i] += (mask >> i) & 1u;
            sys_log(settings);
            exported = 1;
        } else {
            invalidate();
            if (row == 0) city = (city + 1) % (sizeof cities / sizeof cities[0]);
            else mask ^= 1u << (row - 1);
        }
    }
    draw();
}

GADGET_EXPORT(on_stop) void on_stop(int32_t reason) {
    (void)reason;
    if (phase == ARMED || phase == LISTENING) cancel_voice();
}
