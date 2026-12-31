#pragma once

#include <stdio.h>
#include <M5GFX.h>
#include "ClockFace.h"

template <class Canvas>
void renderFace(Canvas& face, const Watch& watch, bool useRtc, uint64_t now) {
  const bool wide = face.width() >= 240;
  const int small = wide ? 2 : 1;
  char value[16] = "--:--";
  char label[24] = "SET TIME";
  const char* hint = "Hold A: set";
  const char* message = nullptr;
  [[maybe_unused]] char actions[24]{};
  int scale = wide ? 7 : 5;
  if (watch.mode == Watch::Apps) {
    snprintf(label, sizeof label, "%u/%u A:open B:next", watch.app + 1, Watch::AppCount);
    hint = "Hold A:Display B:end";
  } else if ((WC_WEATHER && watch.mode == Watch::Weather) || (WC_ROOM && watch.mode == Watch::Room)) {
    const bool outside = WC_WEATHER && watch.mode == Watch::Weather;
    const auto& wx = watch.weather;
    const Climate& data = outside ? static_cast<const Climate&>(wx) : watch.room;
    const bool ready = outside ? wx.current(now) : data.valid;
    hint = outside ? "USB data  B:clock" : "A:read  B:clock";
    if (!ready) {
      snprintf(label, sizeof label, "%s", outside ? "WEATHER" : "ENV IV");
      if (outside) {
        message = wx.valid ? (WC_JAPANESE ? "更新が必要です" : "Refresh weather")
                           : (WC_JAPANESE ? "データなし" : "No data");
      } else {
        message = watch.attempted ? (WC_JAPANESE ? "測定失敗" : "Read failed")
                                  : (WC_JAPANESE ? "接続して A で測定" : "Connect ENV IV");
        if (watch.attempted) hint = "A:retry  B:clock";
      }
    } else {
      snprintf(label, sizeof label, "%s  RH %u%%", outside ? wx.city : "ROOM", data.humidity);
      const unsigned t = data.tenths < 0 ? -data.tenths : data.tenths;
      snprintf(value, sizeof value, "%s%u.%uC", data.tenths < 0 ? "-" : "", t / 10, t % 10);
      scale = wide ? 6 : 4;
      if (outside) {
        snprintf(actions, sizeof actions, "%s %um B:clock", Forecast::sky[wx.kind],
                 unsigned(wx.secondsOld(now) / 60));
        hint = actions;
      }
    }
  } else if (WC_BLE && watch.mode == Watch::PhoneTime) {
    snprintf(label, sizeof label, "Bluetooth  %us", watch.remaining(now));
    hint = "A or B:cancel";
    if (watch.proposal == -1) message = "WristClock";
    else if (watch.proposal < 0) {
      snprintf(label, sizeof label, "Bluetooth");
      message = WC_JAPANESE ? "接続失敗" : "BLE failed";
      hint = "B:exit, reopen app";
    }
    else {
      const unsigned t = watch.proposedTime(now);
      snprintf(label, sizeof label, "Set watch?  %us", watch.remaining(now));
      snprintf(value, sizeof value, "%02u:%02u:%02u", t/3600, t/60%60, t%60);
      scale = wide ? 4 : 3;
      hint = "A:set  B:cancel";
    }
  } else if (WC_PRESSURE && watch.mode == Watch::Pressure) {
    snprintf(label, sizeof label, "ENV IV  hPa");
    hint = "A:read  B:clock";
    if (watch.pressure) snprintf(value, sizeof value, "%d", watch.pressure);
    else if (watch.attempted) {
      message = WC_JAPANESE ? "測定失敗" : "Read failed";
      hint = "A:retry  B:clock";
    } else message = WC_JAPANESE ? "接続して A で測定" : "Connect ENV IV";
  } else if (WC_STEPS && watch.mode == Watch::Steps) {
    snprintf(label, sizeof label, "STEPS %s Hold A:0", !watch.display.steps ? "OFF" : watch.imuValid ? "ON" : "--");
    if (watch.display.steps && !watch.imuValid)
      message = WC_JAPANESE ? "計測できません" : "No IMU";
    else snprintf(value, sizeof value, "%u", watch.motion.steps);
    scale = wide ? 6 : 4;
    hint = watch.display.steps ? "A:pause  B:clock" : "A:start  B:clock";
  } else if (WC_SOUND && watch.mode == Watch::Sound) {
    snprintf(label, sizeof label, "MIC  Peak level");
    hint = "A or B:stop";
    if (watch.sound >= 0) snprintf(value, sizeof value, "%d%%", watch.sound);
    else message = watch.sound == -1 ? "..." : "Mic unavailable";
  } else if (WC_MOTION && watch.mode == Watch::MotionData) {
    const bool temp = watch.page == 2, gyro = watch.page == 1;
    snprintf(label, sizeof label, "%s", temp ? "IMU chip (C)" : gyro ? "Gyro (deg/s)" : "Acceleration (mg)");
    hint = temp ? "A:accel  B:clock" : gyro ? "A:chip temp  B:clock" : "A:gyro  B:clock";
    if (!watch.imuValid) message = "No IMU";
    else if (temp) {
      if (isfinite(watch.temperature))
        snprintf(value, sizeof value, "%ldC", lroundf(watch.temperature));
      else message = "No temperature";
      scale = wide ? 5 : 3;
    } else if (gyro && !watch.gyroValid) message = "No gyro";
  } else if (WC_MAZE && watch.mode == Watch::MazeGame) {
    snprintf(label, sizeof label, "TILT MAZE");
    hint = "A:reset  B:clock";
    if (watch.maze.won()) message = WC_JAPANESE ? "ゴール！" : "Finished!";
    else if (!watch.imuValid) message = "No IMU";
  } else if (WC_TILT && watch.mode == Watch::Tilt) {
    snprintf(label, sizeof label, "TILT (deg)");
    hint = "A or B:clock";
    if (!watch.imuValid) message = "No IMU";
    else if (watch.tilt < 0) message = WC_JAPANESE ? "静止して測定" : "Hold still";
    else snprintf(value, sizeof value, "%d", watch.tilt);
  } else if (WC_BATTERY && watch.mode == Watch::Battery) {
    if (watch.millivolts > 0) snprintf(label, sizeof label, "BATTERY %d mV", watch.millivolts);
    else snprintf(label, sizeof label, "BATTERY N/A");
    if (watch.battery >= 0 && watch.battery <= 100) snprintf(value, sizeof value, "%d%%", watch.battery);
    else snprintf(value, sizeof value, "--%%");
    hint = "A or B:clock";
  } else if (WC_VOICE && (watch.mode == Watch::Voice || watch.mode == Watch::Recording)) {
    const bool recording = watch.mode == Watch::Recording;
    snprintf(label, sizeof label, "USB MIC");
    snprintf(value, sizeof value, "%s", recording ? "REC" : "READY");
    hint = recording ? "A:release B:cancel" : "Hold A   B:cancel";
  } else if (watch.editing()) {
    snprintf(label, sizeof label, "%s24h Hold A:cancel", watch.mode == Watch::Hours ? "HR" : "MIN");
    snprintf(value, sizeof value, "%02u:%02u", watch.hour, watch.minute);
    hint = watch.mode == Watch::Hours ? "A:next B:+ Hold B:++" : "A:save B:+ Hold B:++";
#if WC_INBOX
  } else if (watch.mode == Watch::Notices) {
    if (!watch.inbox.count) {
      snprintf(label, sizeof label, "INBOX");
      message = "通知なし";
      hint = "B:clock";
    } else {
      const auto& n = watch.inbox.current();
      const unsigned left = n.expires > now ? unsigned((n.expires-now+999)/1000) : 0;
      snprintf(label, sizeof label, "%u/%u -%us Hold A:del", watch.inbox.index + 1, watch.inbox.count, left);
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
      hint = "A:list  B:clock";
    }
#endif
  }
  face.fillScreen(TFT_BLACK);
  face.setTextDatum(lgfx::textdatum_t::middle_center);
  if (watch.mode == Watch::Clock || watch.mode == Watch::DisplayMenu) {
    renderClock(face, watch, useRtc, now);
    return;
  }
  face.setTextColor(TFT_CYAN);
  face.setTextSize(small);
  face.drawString(label, face.width() / 2, face.height() / 8);
  face.setTextColor(TFT_WHITE);
  if (watch.mode == Watch::Apps) {
    // Keep the last selection in context even when the final page is incomplete.
    if (WC_JAPANESE) face.setFont(&fonts::lgfxJapanGothic_16);
    face.setTextSize(WC_JAPANESE ? 1 : small);
    const int step = wide ? 24 : 16;
    const int left = (face.width() - (WC_JAPANESE ? 112 : 90 * small)) / 2;
    unsigned first = (watch.app / 3) * 3;
    if (first + 3 > Watch::AppCount) first = Watch::AppCount - 3;
    for (int row = 0; row < 3; ++row) {
      unsigned item = first + row;
      char choice[32];
      snprintf(choice, sizeof choice, "%s%s", item == watch.app ? "> " : "  ", Watch::apps[item].label);
      face.setTextColor(item == watch.app ? TFT_CYAN : TFT_WHITE);
      face.drawString(choice, left + face.textWidth(choice) / 2, face.height() / 2 + (row - 1) * step);
    }
    face.setFont(&fonts::Font0);
    face.setTextColor(TFT_WHITE);
  }
  if (message) {
    if (WC_JAPANESE) face.setFont(&fonts::lgfxJapanGothic_16);
    face.setTextSize(WC_JAPANESE ? 1 : small);
    face.drawString(message, face.width() / 2, face.height() / 2);
    face.setFont(&fonts::Font0);
  } else if (WC_MOTION && watch.mode == Watch::MotionData && watch.page < 2) {
    for (int i = 0; i < 3; ++i) {
      const float v = watch.page ? watch.gyro[i] : 1000 * watch.accel[i];
      snprintf(value, sizeof value, "%c  %+6ld", 'X'+i, lroundf(v));
      face.drawString(value, face.width()/2, face.height()/2 + (i-1)*(wide ? 21 : 14));
    }
  } else if (WC_MAZE && watch.mode == Watch::MazeGame) {
    const int cell = wide ? 14 : 9;
    int left = (face.width() - cell * Maze::cols)/2;
    int top = (face.height() - cell * Maze::rows)/2;
    face.drawRect(left-1, top-1, cell*Maze::cols+2, cell*Maze::rows+2, TFT_WHITE);
    for (int y = 0; y < Maze::rows; ++y)
      for (int x = 0; x < Maze::cols; ++x) {
        int px = left + cell*x, py = top + cell*y;
        if (Maze::walls[y][x] == '#') face.fillRect(px, py, cell, cell, TFT_WHITE);
        if (x == Maze::cols-1 && y == Maze::rows-1)
          face.drawRect(px+1, py+1, cell-2, cell-2, TFT_CYAN);
        if (x == watch.maze.x && y == watch.maze.y)
          face.fillCircle(px+cell/2, py+cell/2, cell/2-1, TFT_CYAN);
      }
  } else if (watch.mode != Watch::Apps) {
    face.setTextSize(scale);
    face.drawString(value, face.width() / 2, face.height() / 2);
  }
  if (watch.mode == Watch::Apps && WC_JAPANESE) {
    face.setFont(&fonts::lgfxJapanGothic_16);
    face.setTextSize(1);
    face.drawString("長押 A表示 B戻る", face.width()/2, wide ? face.height()*7/8 : 72);
    face.setFont(&fonts::Font0);
    return;
  }
  face.setTextSize(small);
  face.drawString(hint, face.width() / 2, face.height() * 7 / 8);
}
