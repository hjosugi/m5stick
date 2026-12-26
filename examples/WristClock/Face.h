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
  if (watch.mode == Watch::Recognizing) {
    snprintf(label, sizeof label, "VOICE TIMER");
    snprintf(value, sizeof value, "WAIT");
    hint = "B:cancel";
  } else if (watch.mode == Watch::Confirm) {
    snprintf(label, sizeof label, "SET TIMER?");
    snprintf(value, sizeof value, "%02u:%02u", watch.proposed / 60, watch.proposed % 60);
    hint = "A:start  B:cancel";
  } else if (watch.mode == Watch::Voice || watch.mode == Watch::Recording) {
    const bool recording = watch.mode == Watch::Recording;
    snprintf(label, sizeof label, "%s", watch.voiceTimer ? "VOICE TIMER" : "USB MIC");
    snprintf(value, sizeof value, "%s", recording ? "REC" : "READY");
    hint = recording ? "Release A to end" : "Hold A   B:cancel";
  } else if (watch.mode == Watch::Timer || watch.mode == Watch::Alarm) {
    const bool done = watch.mode == Watch::Alarm;
    unsigned s = done ? 0 : (watch.remaining(now) + 999) / 1000;
    snprintf(label, sizeof label, "%s", done ? "TIME UP" : watch.deadline ? "COUNTDOWN" :
             watch.paused ? "PAUSED" : "TIMER");
    snprintf(value, sizeof value, "%02u:%02u", s / 60, s % 60);
    hint = done ? "A or B to dismiss" : watch.deadline ? "A:pause  B:clock" :
           watch.paused ? "A:go  Hold A:reset" : "A:go  Hold B:mins";
  } else if (watch.mode == Watch::Phrases) {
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
    hint = watch.running ? "A:stop  B:clock" :
           elapsed ? "A:go  Hold A:reset" : "A:go  Hold B:timer";
  } else if (watch.valid) {
    const unsigned s = watch.seconds(now);
    snprintf(label, sizeof label, "%s    %02us", useRtc ? "RTC" : "RAM", s % 60);
    snprintf(value, sizeof value, "%02u:%02u", s / 3600, s / 60 % 60);
    if (watch.battery >= 0 && watch.battery <= 100) {
      snprintf(label, sizeof label, "%s   %02us   %d%%", useRtc ? "RTC" : "RAM", s % 60, watch.battery);
    }
    hint = watch.deadline ? "A:EN  B:timer" : watch.paused ? "A:EN  B:paused" :
           watch.running ? "A:EN  B:running" : "A:EN  B:stopwatch";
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
