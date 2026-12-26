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
  int scale = wide ? 7 : 5;
  if (watch.mode == Watch::Phrases) {
    snprintf(label, sizeof label, "%s  %u/%u", watch.japanese ? "JP" : "EN",
             watch.card + 1, Watch::count);
    hint = "A:flip  B:next";
  } else if (watch.editing()) {
    snprintf(label, sizeof label, "SET %s", watch.mode == Watch::Hours ? "HOUR" : "MINUTE");
    snprintf(value, sizeof value, "%02u:%02u", watch.hour, watch.minute);
    hint = watch.mode == Watch::Hours ? "A:next  B:+" : "A:save  B:+";
  } else if (watch.mode == Watch::Stopwatch) {
    const uint64_t elapsed = watch.elapsed(now) / 1000;
    snprintf(label, sizeof label, "%s", watch.running ? "RUN" : "STOP");
    if (elapsed < 360000) {
      unsigned s = elapsed;
      snprintf(value, sizeof value, "%02u:%02u:%02u", s / 3600, s / 60 % 60, s % 60);
      scale = wide ? 4 : 3;
    } else {
      snprintf(value, sizeof value, "100h+");
    }
    hint = watch.running ? "A:stop  B:clock" : "A:go  Hold A:reset";
  } else if (watch.valid) {
    const unsigned s = watch.seconds(now);
    snprintf(label, sizeof label, "%s    %02us", useRtc ? "RTC" : "RAM", s % 60);
    snprintf(value, sizeof value, "%02u:%02u", s / 3600, s / 60 % 60);
    hint = watch.running ? "A:EN  B:running" : "A:EN  B:stopwatch";
  }
  face.fillScreen(TFT_BLACK);
  face.setTextDatum(lgfx::textdatum_t::middle_center);
  face.setTextColor(TFT_CYAN);
  face.setTextSize(small);
  face.drawString(label, face.width() / 2, face.height() / 8);
  face.setTextColor(TFT_WHITE);
  if (watch.mode == Watch::Phrases) {
    const auto& p = Watch::phrases[watch.card];
    face.setFont(&fonts::lgfxJapanGothic_16);
    face.setTextSize(1);
    face.drawString(watch.japanese ? p.japanese : p.english, face.width() / 2, face.height() / 2);
    face.setFont(&fonts::Font0);
  } else {
    face.setTextSize(scale);
    face.drawString(value, face.width() / 2, face.height() / 2);
  }
  face.setTextSize(small);
  face.drawString(hint, face.width() / 2, face.height() * 7 / 8);
}
