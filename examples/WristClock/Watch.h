#pragma once

#include <stdint.h>
#include "Inbox.h"
#include "Readings.h"

class Watch {
 public:
  enum Mode { Clock, Apps, Notices, Detail, Phrases, Battery, Weather, Room, Tilt, Hours, Minutes, Voice, Recording };
  enum Key { TapA, HoldA, TapB, HoldB };
  enum App { Mail, WeatherApp, PhrasesApp, BatteryApp, TiltApp, RoomApp, SetTime, Rotate, Home, AppCount };
  static constexpr const char* apps[AppCount] = {
    "通知", "天気・気温", "日英フレーズ",
    "電池残量", "傾き", "室温・湿度",
    "時刻合わせ", "画面反転", "時計に戻る"
  };
  Mode mode = Clock;
  bool valid = false;
  bool dark = false;
  bool flipped = false;
  Inbox inbox;
  unsigned app = Mail;
  unsigned hour = 0;
  unsigned minute = 0;
  unsigned card = 0;
  bool japanese = false;
  int battery = -1;
  int millivolts = 0;
  Forecast weather;
  Climate room;
  bool readRoom = false;
  bool attempted = false;
  int tilt = -1;

  struct Phrase { const char* english; const char* japanese; };
  static constexpr Phrase phrases[] = {
    {"Which platform?", "何番線ですか"},
    {"Is this seat free?", "ここは空いてますか"},
    {"How much?", "いくらですか"},
    {"Can I pay by card?", "カードは使えますか"},
    {"A receipt, please.", "領収書をください"},
    {"Could you repeat?", "もう一度お願い"},
  };
  static constexpr unsigned count = sizeof(phrases) / sizeof(phrases[0]);

  void sync(unsigned seconds, uint64_t now) {
    if (seconds >= 86400) return;
    base = seconds;
    origin = now;
    valid = true;
  }

  unsigned seconds(uint64_t now) const {
    return (base + (now - origin) / 1000) % 86400;
  }

  bool editing() const { return mode == Hours || mode == Minutes; }

  void wake(uint64_t now) {
    activity = now;
    dark = false;
  }

  bool armVoice(uint64_t now) {
    if (mode != Clock) return false;
    wake(now);
    mode = Voice;
    return true;
  }

  bool notify(const char* line, uint64_t now) {
    if (!strcmp(line, "WC CLEAR")) {
      inbox.clear();
      if (mode == Notices || mode == Detail) mode = Clock;
      return true;
    }
    if (mode == Detail && inbox.current().code) return false;
    if (!inbox.push(line, now)) return false;
    if (mode == Detail) mode = Notices;
    if (mode == Clock || mode == Notices) wake(now);
    return true;
  }

  void idle(uint64_t now) {
    if (inbox.expire(now) && (mode == Detail || mode == Notices)) mode = Clock;
    if (mode == Detail && now - activity >= 10000) closeNotice();
    if (now - activity >= 15000 && mode != Recording) {
      mode = Clock;
      dark = true;
    }
  }

  bool press(Key key, uint64_t now) {
    const Mode before = mode;
    idle(now);
    const bool waking = dark;
    wake(now);
    if (waking || before != mode) return false;
    if (mode == Voice) {
      mode = key == HoldA ? Recording : Clock;
    } else if (mode == Detail) {
      closeNotice();
    } else if (mode == Notices) {
      if (!inbox.count || key == HoldB) mode = Clock;
      else if (key == TapA) mode = Detail;
      else if (key == HoldA) {
        inbox.remove(inbox.index);
        if (!inbox.count) mode = Clock;
      } else if (++inbox.index >= inbox.count) {
        inbox.index = 0;
        mode = Clock;
      }
    } else if (mode == Apps) {
      if (key == TapA) launch(app, now);
      else if (key == TapB) app = (app + 1) % AppCount;
      else mode = Clock;
    } else if (mode == Room && key == TapA) {
      readRoom = true;
    } else if (mode == Battery || mode == Weather || mode == Room || mode == Tilt) {
      mode = Clock;
    } else if (editing()) {
      if (key == HoldA) {
        mode = Clock;
      } else if (key == TapA) {
        if (mode == Hours) {
          mode = Minutes;
        } else {
          sync(hour * 3600 + minute * 60, now);
          mode = Clock;
          return true;
        }
      } else if (mode == Hours) {
        hour = (hour + 1) % 24;
      } else {
        minute = (minute + 1) % 60;
      }
    } else if (mode == Phrases) {
      if (key == TapA) japanese = !japanese;
      if (key == TapB) {
        card = (card + 1) % count;
        japanese = false;
      }
      if (key == HoldA || key == HoldB) mode = Clock;
    } else if (mode == Clock) {
      if (key == HoldA) launch(SetTime, now);
      else if (key == TapA) mode = Apps;
      else if (key == TapB) launch(Mail, now);
      else if (key == HoldB) launch(Rotate, now);
    }
    return false;
  }

 private:
  void launch(unsigned item, uint64_t now) {
    switch (item) {
      case Mail: inbox.index = 0; mode = Notices; break;
      case PhrasesApp: mode = Phrases; japanese = false; break;
      case WeatherApp: mode = Weather; break;
      case TiltApp: mode = Tilt; tilt = -1; break;
      case RoomApp: mode = Room; room = {}; attempted = readRoom = false; break;
      case BatteryApp: mode = Battery; break;
      case SetTime: {
        unsigned current = valid ? seconds(now) : 0;
        hour = current / 3600;
        minute = current / 60 % 60;
        mode = Hours;
        break;
      }
      case Rotate: flipped = !flipped; mode = Clock; break;
      default: mode = Clock;
    }
  }

  void closeNotice() {
    if (inbox.current().code) inbox.remove(inbox.index);
    mode = Clock;
  }

  uint64_t origin = 0;
  uint64_t activity = 0;
  unsigned base = 0;
};
