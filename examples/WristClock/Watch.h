#pragma once

#include <stdint.h>

// Only the wall clock changes on sync. Both timers use monotonic milliseconds.
class Watch {
 public:
  enum Mode { Clock, Hours, Minutes, Stopwatch, Phrases, Timer, Alarm, Voice, Recording,
              Recognizing, Confirm };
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
  int battery = -1;
  static constexpr unsigned presets[] = {1, 3, 5, 10, 25};
  unsigned preset = 1;
  uint64_t deadline = 0;
  uint64_t paused = 0;
  // A CPU-only recognizer can take over a minute under load.
  static constexpr unsigned recognitionMs = 120000;
  bool voiceTimer = false;
  unsigned proposed = 0;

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

  uint64_t remaining(uint64_t now) const {
    if (deadline) return now < deadline ? deadline - now : 0;
    return paused ? paused : presets[preset] * 60000;
  }

  void wake(uint64_t now) {
    activity = now;
    dark = false;
  }

  bool armVoice(uint64_t now, bool timer = false) {
    if (mode != Clock || (timer && (deadline || paused))) return false;
    wake(now);
    voiceTimer = timer;
    mode = Voice;
    return true;
  }

  void finishVoice(bool success, uint64_t now) {
    wake(now);
    mode = success && voiceTimer ? Recognizing : Clock;
    voiceTimer = false;
  }

  bool propose(unsigned seconds, uint64_t now) {
    if (mode != Recognizing || now - activity >= recognitionMs || seconds == 0 ||
        seconds >= 3600 || deadline || paused) return false;
    wake(now);
    proposed = seconds;
    mode = Confirm;
    return true;
  }

  bool awaitingInput() const { return mode == Voice || mode == Recognizing || mode == Confirm; }

  void idle(uint64_t now) {
    if (deadline && now >= deadline) {
      deadline = 0;
      mode = Alarm;
      wake(now);
    }
    if (now - activity >= (mode == Recognizing ? recognitionMs : 15000)) {
      if (editing() || mode == Phrases || awaitingInput()) mode = Clock;
      dark = true;
    }
  }

  bool press(Key key, uint64_t now) {
    const bool due = deadline && now >= deadline;
    idle(now);
    const bool waking = dark;
    wake(now);
    if (waking || due) return false;
    if (mode == Voice) {
      mode = key == HoldA ? Recording : Clock;
    } else if (mode == Confirm && key == TapA) {
      deadline = now + proposed * 1000;
      mode = Timer;
    } else if (mode == Recognizing || mode == Confirm) {
      mode = Clock;
    } else if (mode == Alarm) {
      mode = Clock;
    } else if (mode == Timer) {
      if (key == TapA) {
        if (deadline) {
          paused = remaining(now);
          deadline = 0;
        } else {
          deadline = now + remaining(now);
          paused = 0;
        }
      } else if (key == TapB) {
        mode = Clock;
      } else if (key == HoldA) {
        paused = deadline = 0;
      } else if (deadline) {
        mode = Stopwatch;
      } else {
        paused = 0;
        preset = (preset + 1) % (sizeof presets / sizeof presets[0]);
      }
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
        mode = (deadline || paused) ? Timer : Stopwatch;
      } else if (key == HoldB) {
        flipped = !flipped;
      }
    } else if (mode != Stopwatch) {
      return false;
    } else if (key == TapA) {
      if (running) total += now - started;
      else started = now;
      running = !running;
    } else if (key == HoldA && !running) {
      total = 0;
    } else if (key == TapB) {
      mode = Clock;
    } else if (key == HoldB) {
      mode = Timer;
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
