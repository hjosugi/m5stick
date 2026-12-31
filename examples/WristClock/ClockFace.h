#pragma once

#include "Watch.h"

// Positions and sizes are shared by the clock and its live settings preview.
template <class Canvas>
void drawDial(Canvas& face, int x, int y, int radius, unsigned time, bool seconds) {
  constexpr float turn = 6.283185307f;
  auto line = [&](float phase, int start, int end, uint16_t color) {
    const float dx = sinf(turn * phase), dy = -cosf(turn * phase);
    face.drawLine(x + lroundf(dx * start), y + lroundf(dy * start),
                  x + lroundf(dx * end), y + lroundf(dy * end), color);
  };
  for (int i = 0; i < 12; ++i) line(i / 12.f, radius - (i%3 ? 1 : 3), radius, TFT_WHITE);
  line((time % 43200) / 43200.f, 0, radius / 2, TFT_WHITE);
  line((time % 3600) / 3600.f, 0, radius - 5, TFT_WHITE);
  if (seconds) line((time % 60) / 60.f, -2, radius - 2, TFT_CYAN);
  face.fillCircle(x, y, 1, TFT_WHITE);
}

inline const char* displayField(const DisplayOptions& o, unsigned i) {
#if WC_JAPANESE
  switch (i) {
    case 0: return o.rotation == 0 ? "回転 手動" : o.rotation == 1 ? "回転 点灯時" : "回転 点灯中";
    case 1: return o.style == 0 ? "文字盤 数字" : o.style == 1 ? "文字盤 横並び" : "文字盤 針と数字";
    case 2: return o.seconds ? "秒 あり" : "秒 なし";
    case 3: return o.hour12 ? "12時間制" : "24時間制";
    case 4: return o.charge ? "電池 あり" : "電池 なし";
    default: return o.lift ? "手首点灯 入" : "手首点灯 切";
  }
#else
  switch (i) {
    case 0: return o.rotation == 0 ? "Rotate: Manual" : o.rotation == 1 ? "Rotate: Wake" : "Rotate: Live";
    case 1: return o.style == 0 ? "Face: Digital" : o.style == 1 ? "Face: Inline" : "Face: Analog";
    case 2: return o.seconds ? "Seconds: On" : "Seconds: Off";
    case 3: return o.hour12 ? "Time: 12h" : "Time: 24h";
    case 4: return o.charge ? "Battery: On" : "Battery: Off";
    default: return o.lift ? "Raise: On" : "Raise: Off";
  }
#endif
}

template <class Canvas>
void renderClock(Canvas& face, const Watch& w, bool rtc, uint64_t now) {
  const bool preview = w.mode == Watch::DisplayMenu;
  const auto& o = preview ? w.draft : w.display;
  const bool wide = face.width() >= 240;
  const int small = wide ? 2 : 1;
  const int cx = face.width()/2, h = face.height();
  const int cy = preview ? (wide ? 64 : 38) : h/2;
  const bool analog = o.style == DisplayOptions::Analog && (w.valid || preview);
  const bool inlineSec = o.style == DisplayOptions::Inline && o.seconds;
  const unsigned t = w.valid ? w.seconds(now) : 49532; // labelled example for an unset clock
  char label[32], time[16] = "--:--", battery[8] = "  --%", seconds[8]{}, actions[32]{};
  if (w.battery >= 0 && w.battery <= 100)
    snprintf(battery, sizeof battery, "  %d%%", w.battery);
  if (!w.valid && !preview) snprintf(label, sizeof label, "Hold A:set%s", o.charge ? battery : "");
  else {
    snprintf(time, sizeof time, "%02u:%02u", o.hour(t/3600), t/60%60);
    if (inlineSec) snprintf(time+5, sizeof time-5, ":%02u", t%60);
    else if (o.seconds && !analog) snprintf(seconds, sizeof seconds, "  %02us", t%60);
    snprintf(label, sizeof label, "%s%s%s%s", !w.valid ? "DEMO" : rtc ? "" : "RAM",
             !o.hour12 ? "" : t < 43200 ? "  AM" : "  PM", seconds, o.charge ? battery : "");
  }
  face.setTextColor(TFT_CYAN);
  face.setTextSize(small);
  if (preview) {
    snprintf(actions, sizeof actions, "%u/%u %s", w.field+1, DisplayOptions::count, displayField(o, w.field));
    if (WC_JAPANESE) {
      face.setFont(&fonts::lgfxJapanGothic_16);
      face.setTextSize(1);
    }
    face.drawString(actions, cx, wide ? 11 : 8);
    face.setFont(&fonts::Font0);
    face.setTextSize(small);
    if (w.field == 0 && w.valid) snprintf(label, sizeof label, "Flip at clock:hold B");
  }
  const char* info = label;
  while (*info == ' ') ++info;
  if (*info) face.drawString(info, cx, preview ? (wide ? 32 : 21) : h/8);
  face.setTextColor(TFT_WHITE);
  int scale = preview ? (wide ? 4 : 2) : inlineSec ? (wide ? 4 : 3) : (wide ? 7 : 5);
  int x = cx;
  if (analog) {
    const int r = preview ? (wide ? 19 : 9) : (wide ? 37 : 22);
    drawDial(face, r + 5, cy, r, t, o.seconds);
    x += r + 3;
    if (!preview) scale = wide ? 4 : 3;
  }
  face.setTextSize(scale);
  face.drawString(time, x, cy);
  face.setTextSize(small);
  if (preview) {
    if (WC_JAPANESE) {
      face.setFont(&fonts::lgfxJapanGothic_16);
      face.setTextSize(1);
    }
    face.drawString(WC_JAPANESE ? "短押 A変更 B次へ" : "Tap A:change B:next", cx, wide ? 98 : 56);
    face.drawString(WC_JAPANESE ? "長押 A保存 B取消" : "Hold A:save B:cancel", cx, wide ? 121 : 72);
    face.setFont(&fonts::Font0);
    return;
  }
  const char* hint = "A:setup";
  switch (Watch::shortcut) {
    case Watch::Mail: hint = "A:apps  B:inbox"; break;
    case Watch::BatteryApp: hint = "A:apps  B:battery"; break;
    case Watch::WeatherApp: hint = "A:apps  B:weather"; break;
    case Watch::TiltApp: hint = "A:apps  B:tilt"; break;
    case Watch::RoomApp: hint = "A:apps  B:room"; break;
    case Watch::StepsApp: hint = "A:apps  B:steps"; break;
    case Watch::SoundApp: hint = "A:apps  B:sound"; break;
    case Watch::MotionApp: hint = "A:apps  B:motion"; break;
    case Watch::MazeApp: hint = "A:apps  B:maze"; break;
    case Watch::PressureApp: hint = "A:apps  B:pressure"; break;
    case Watch::PhoneApp: hint = "A:apps  B:phone"; break;
    default: break;
  }
#if WC_INBOX
  if (w.inbox.count) {
    snprintf(actions, sizeof actions, "A:apps  B:inbox %u", w.inbox.count);
    hint = actions;
  }
#else
  (void)actions;
#endif
  if (w.saveFailed) hint = "Settings not saved";
  else if (w.flippedAt && now-w.flippedAt < 2500 && o.rotation != DisplayOptions::Manual)
    hint = "Fixed until sleep";
  face.drawString(hint, cx, h*7/8);
}
