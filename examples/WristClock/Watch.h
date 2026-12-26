#pragma once

#include <stdint.h>

// Times are monotonic milliseconds since boot. Only saving minutes requests
// an RTC write. Waking the display consumes the first button gesture.
class Watch {
 public:
  enum Mode { Clock, Hours, Minutes, Stopwatch, Phrases };
  enum Key { TapA, HoldA, TapB, HoldB };
  Mode mode = Clock;
  bool valid = false;
  bool dark = false;
  bool flipped = false;
  bool running = false;
  unsigned hour = 0;
  unsigned minute = 0;
  unsigned card = 0;
  bool japanese = false;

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

  uint64_t elapsed(uint64_t now) const {
    return total + (running ? now - started : 0);
  }

  bool editing() const { return mode == Hours || mode == Minutes; }

  void idle(uint64_t now) {
    if (now - activity >= 15000) {
      if (editing() || mode == Phrases) mode = Clock;
      dark = true;
    }
  }

  bool press(Key key, uint64_t now) {
    activity = now;
    if (dark) {
      dark = false;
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
      if (key == HoldA) mode = Clock;
    } else if (mode == Clock) {
      if (key == HoldA) {
        unsigned current = valid ? seconds(now) : 0;
        hour = current / 3600;
        minute = current / 60 % 60;
        mode = Hours;
      } else if (key == TapA) {
        mode = Phrases;
        japanese = false;
      } else if (key == TapB) {
        mode = Stopwatch;
      } else if (key == HoldB) {
        flipped = !flipped;
      }
    } else if (key == TapA) {
      if (running) total += now - started;
      else started = now;
      running = !running;
    } else if (key == HoldA && !running) {
      total = 0;
    } else if (key == TapB) {
      mode = Clock;
    }
    return false;
  }

 private:
  uint64_t origin = 0;
  uint64_t activity = 0;
  uint64_t started = 0;
  uint64_t total = 0;
  unsigned base = 0;
};
