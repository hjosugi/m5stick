#pragma once

#include <M5GFX.h>
#include "Watch.h"

template <class Canvas>
void renderFace(Canvas& face, const Watch& watch, bool useRtc, uint64_t now) {
  const bool wide = face.width() >= 240;
  const int small = wide ? 2 : 1;
  char value[16] = "--:--";
  char label[24] = "SET TIME";
  const char* hint = "Hold A: set";
  const char* message = nullptr;
  char actions[24]{};
  int scale = wide ? 7 : 5;
  if (watch.mode == Watch::Apps) {
    snprintf(label, sizeof label, "APPS %u/%u", watch.app + 1, unsigned(Watch::AppCount));
    hint = "A:open  B:next";
  } else if (watch.mode == Watch::Weather || watch.mode == Watch::Room) {
    const bool outside = watch.mode == Watch::Weather;
    const auto& wx = watch.weather;
    const Climate& data = outside ? static_cast<const Climate&>(wx) : watch.room;
    const bool ready = outside ? wx.current(now) : data.valid;
    hint = outside ? "USB:weather" : "A:read  B:clock";
    if (!ready) {
      snprintf(label, sizeof label, "%s", outside ? "WEATHER" : "ENV IV");
      message = outside ? (wx.valid ? "更新が必要です" : "データなし") :
                watch.attempted ? "センサー未確認" : "センサーを接続";
    } else {
      snprintf(label, sizeof label, "%s  %u%%", outside ? wx.city : "ROOM", data.humidity);
      const unsigned t = data.tenths < 0 ? -data.tenths : data.tenths;
      snprintf(value, sizeof value, "%s%u.%uC", data.tenths < 0 ? "-" : "", t / 10, t % 10);
      scale = wide ? 6 : 4;
      if (outside) {
        snprintf(actions, sizeof actions, "%s  %um ago", Forecast::sky[wx.kind],
                 unsigned(wx.secondsOld(now) / 60));
        hint = actions;
      }
    }
  } else if (watch.mode == Watch::Tilt) {
    snprintf(label, sizeof label, "TILT (deg)");
    hint = "A or B:clock";
    if (watch.tilt < 0) message = "静止して測定";
    else snprintf(value, sizeof value, "%d", watch.tilt);
  } else if (watch.mode == Watch::Battery) {
    if (watch.millivolts > 0) snprintf(label, sizeof label, "BATTERY %d mV", watch.millivolts);
    else snprintf(label, sizeof label, "BATTERY");
    if (watch.battery >= 0 && watch.battery <= 100) snprintf(value, sizeof value, "%d%%", watch.battery);
    else snprintf(value, sizeof value, "--%%");
    hint = "A or B:clock";
  } else if (watch.mode == Watch::Voice || watch.mode == Watch::Recording) {
    const bool recording = watch.mode == Watch::Recording;
    snprintf(label, sizeof label, "USB MIC");
    snprintf(value, sizeof value, "%s", recording ? "REC" : "READY");
    hint = recording ? "Release A to end" : "Hold A   B:cancel";
  } else if (watch.mode == Watch::Phrases) {
    snprintf(label, sizeof label, "%s  %u/%u", watch.japanese ? "JP" : "EN",
             watch.card + 1, Watch::count);
    hint = "A:flip  B:next";
  } else if (watch.editing()) {
    snprintf(label, sizeof label, "SET %s", watch.mode == Watch::Hours ? "HOUR" : "MINUTE");
    snprintf(value, sizeof value, "%02u:%02u", watch.hour, watch.minute);
    hint = watch.mode == Watch::Hours ? "A:next  B:+" : "A:save  B:+";
  } else if (watch.mode == Watch::Notices) {
    if (!watch.inbox.count) {
      snprintf(label, sizeof label, "INBOX");
      message = "通知なし";
      hint = "B:clock";
    } else {
      snprintf(label, sizeof label, "INBOX %u/%u", watch.inbox.index + 1, watch.inbox.count);
      message = watch.inbox.current().source;
      hint = watch.inbox.index + 1 == watch.inbox.count ? "A:read  B:clock" : "A:read  B:next";
    }
  } else if (watch.mode == Watch::Detail) {
    const auto& item = watch.inbox.current();
    if (item.code) {
      snprintf(label, sizeof label, "CODE");
      snprintf(value, sizeof value, "%.8s", item.text);
      scale = strlen(value) > 6 ? (wide ? 4 : 3) : (wide ? 6 : 4);
      hint = "A or B:erase";
    } else {
      snprintf(label, sizeof label, "MESSAGE");
      message = item.text;
      hint = "A or B:clock";
    }
  } else if (watch.valid) {
    const unsigned s = watch.seconds(now);
    snprintf(label, sizeof label, "%s    %02us", useRtc ? "RTC" : "RAM", s % 60);
    snprintf(value, sizeof value, "%02u:%02u", s / 3600, s / 60 % 60);
    if (watch.battery >= 0 && watch.battery <= 100) {
      snprintf(label, sizeof label, "%s   %02us   %d%%", useRtc ? "RTC" : "RAM", s % 60, watch.battery);
    }
    hint = "A:apps  B:inbox";
  }
  if (watch.mode == Watch::Clock && watch.inbox.count) {
    snprintf(actions, sizeof actions, "A:apps  B:inbox %u", watch.inbox.count);
    hint = actions;
  }
  face.fillScreen(TFT_BLACK);
  face.setTextDatum(lgfx::textdatum_t::middle_center);
  face.setTextColor(TFT_CYAN);
  face.setTextSize(small);
  face.drawString(label, face.width() / 2, face.height() / 8);
  face.setTextColor(TFT_WHITE);
  if (watch.mode == Watch::Apps) {
    // Show one page of three choices. A marker also conveys selection without colour.
    face.setFont(&fonts::lgfxJapanGothic_16);
    face.setTextSize(1);
    const int step = wide ? 24 : 16;
    for (int row = 0; row < 3; ++row) {
      unsigned item = (watch.app / 3) * 3 + row;
      char choice[32];
      snprintf(choice, sizeof choice, "%s%s", item == watch.app ? "> " : "  ", Watch::apps[item]);
      face.setTextColor(item == watch.app ? TFT_CYAN : TFT_WHITE);
      face.drawString(choice, face.width() / 2, face.height() / 2 + (row - 1) * step);
    }
    face.setFont(&fonts::Font0);
    face.setTextColor(TFT_WHITE);
  } else if (watch.mode == Watch::Phrases) {
    const auto& p = Watch::phrases[watch.card];
    message = watch.japanese ? p.japanese : p.english;
  }
  if (message) {
    face.setFont(&fonts::lgfxJapanGothic_16);
    face.setTextSize(1);
    face.drawString(message, face.width() / 2, face.height() / 2);
    face.setFont(&fonts::Font0);
  } else if (watch.mode != Watch::Apps) {
    face.setTextSize(scale);
    face.drawString(value, face.width() / 2, face.height() / 2);
  }
  face.setTextSize(small);
  face.drawString(hint, face.width() / 2, face.height() * 7 / 8);
}
