#pragma once

#include <stdint.h>
#include "WatchConfig.h"
#if WC_INBOX
#include "Inbox.h"
#endif
#include "Readings.h"
#include "DisplayOptions.h"
#include "Motion.h"

class Watch {
 public:
  enum Mode { Clock, Apps, Notices, Detail, Battery, Weather, Room, Tilt, Steps, Sound,
              MotionData, MazeGame, Pressure, PhoneTime, DisplayMenu, Hours, Minutes, Voice, Recording };
  enum Key { TapA, HoldA, TapB, HoldB };
  enum App { Mail, WeatherApp, BatteryApp, TiltApp, RoomApp, StepsApp, SoundApp,
             MotionApp, MazeApp, PressureApp, PhoneApp, SetTime, DisplayApp, Home };
  struct Entry { App id; const char* label; };
  static constexpr Entry apps[] = {
#if WC_INBOX
    {Mail, "通知"},
#endif
#if WC_WEATHER
    {WeatherApp, WC_JAPANESE ? "天気・気温" : "Weather"},
#endif
#if WC_BATTERY
    {BatteryApp, WC_JAPANESE ? "電池の詳細" : "Battery"},
#endif
#if WC_TILT
    {TiltApp, WC_JAPANESE ? "傾き" : "Tilt"},
#endif
#if WC_ROOM
    {RoomApp, WC_JAPANESE ? "室温・湿度" : "Room / ENV IV"},
#endif
#if WC_STEPS
    {StepsApp, WC_JAPANESE ? "歩数" : "Steps"},
#endif
#if WC_SOUND
    {SoundApp, WC_JAPANESE ? "音量計" : "Sound level"},
#endif
#if WC_MOTION
    {MotionApp, WC_JAPANESE ? "加速度・角速度" : "Motion / IMU"},
#endif
#if WC_MAZE
    {MazeApp, WC_JAPANESE ? "傾き迷路" : "Tilt maze"},
#endif
#if WC_PRESSURE
    {PressureApp, WC_JAPANESE ? "気圧" : "Pressure"},
#endif
#if WC_BLE
    {PhoneApp, WC_JAPANESE ? "スマホ時刻" : "Phone / BLE"},
#endif
    {SetTime, WC_JAPANESE ? "時刻合わせ" : "Set time"},
    {DisplayApp, WC_JAPANESE ? "表示設定" : "Display"},
    {Home, WC_JAPANESE ? "時計に戻る" : "Clock"}
  };
  static constexpr unsigned AppCount = sizeof apps / sizeof apps[0];
  static constexpr App shortcut = WC_INBOX ? Mail : WC_BATTERY ? BatteryApp :
                                  AppCount > 3 ? apps[0].id : Home;
  Mode mode = Clock;
  bool valid = false;
  bool dark = false;
  bool flipped = false;
  DisplayOptions display, draft;
  unsigned field = 0;
  bool saveFailed = false;
  uint64_t flippedAt = 0;
  Motion motion;
  Maze maze;
  bool imuValid = false;
  unsigned page = 0;
  float accel[3]{}, gyro[3]{}, temperature = NAN;
  bool gyroValid = false;
  int sound = -1;
  bool readPressure = false;
  int pressure = 0;
  int proposal = -1;
  uint64_t offeredAt = 0;

  bool offerTime(int seconds, uint64_t now) {
    if (!WC_BLE || mode != PhoneTime || proposal != -1 || seconds < 0 || seconds >= 86400)
      return false;
    proposal = seconds;
    offeredAt = now;
    wake(now);
    return true;
  }

  unsigned proposedTime(uint64_t now) const {
    return (proposal + (now - offeredAt)/1000) % 86400;
  }

  unsigned timeout() const {
    if (editing()) return 90000; // allow waiting for the next minute signal
    return mode == DisplayMenu || (mode == PhoneTime && proposal == -1) ? 60000 : 15000;
  }

  unsigned remaining(uint64_t now) const {
    return now - activity >= timeout() ? 0 : timeout()/1000 - unsigned((now - activity)/1000);
  }
#if WC_INBOX
  Inbox inbox;
#endif
  unsigned app = 0;
  unsigned hour = 0;
  unsigned minute = 0;
  int battery = -1;
  int millivolts = 0;
  Forecast weather;
  Climate room;
  bool readRoom = false;
  bool attempted = false;
  int tilt = -1;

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

  void startOrientation(uint64_t now) {
    flippedAt = 0;
    rotationLocked = false;
    rotateUntil = now + 1200;
    motion.stable = 0;
  }

  bool orienting(uint64_t now) const {
    return !dark && !rotationLocked && mode == Clock &&
      (display.rotation == DisplayOptions::WhileLit ||
       (display.rotation == DisplayOptions::OnWake && now < rotateUntil));
  }

  bool needsImu(uint64_t now) const {
    return (WC_STEPS && display.steps) || (WC_LIFT && dark && display.lift) ||
           (WC_TILT && mode == Tilt) || (WC_MOTION && mode == MotionData) ||
           (WC_MAZE && mode == MazeGame) || orienting(now);
  }

  void missingImu() {
    imuValid = gyroValid = false;
    temperature = NAN;
    tilt = -1;
    motion.resetFilters();
  }

  void feedAccel(float x, float y, float z, uint64_t now) {
    const float g2 = x*x + y*y + z*z;
    if (!isfinite(g2) || g2 == 0) { missingImu(); return; }
    imuValid = true;
    if (WC_STEPS && display.steps) motion.walk(g2, now);
    if (WC_LIFT && dark && display.lift && motion.lift(g2, z)) wake(now);
    if (orienting(now)) {
      if (motion.orient(x, y, z, flipped) && display.rotation == DisplayOptions::OnWake)
        rotationLocked = true;
    } else motion.stable = 0;
    if (WC_TILT && mode == Tilt) tilt = tiltDegrees(x, y, z);
    if (WC_MOTION && mode == MotionData) {
      accel[0] = x; accel[1] = y; accel[2] = z;
    }
    if (WC_MAZE && mode == MazeGame) {
      auto previous = maze.next;
      maze.move(flipped ? -y : y, flipped ? -x : x, now);
      if (previous != maze.next) wake(now);
    }
  }

  void wake(uint64_t now) {
    if (dark) startOrientation(now);
    activity = now;
    dark = false;
  }

  bool armVoice(uint64_t now) {
    if (!WC_VOICE || mode != Clock) return false;
    wake(now);
    mode = Voice;
    return true;
  }

#if WC_INBOX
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
#endif

  void idle(uint64_t now) {
#if WC_INBOX
    if (inbox.expire(now) && (mode == Detail || mode == Notices)) mode = Clock;
    if (mode == Detail && now - activity >= 10000) closeNotice();
#endif
    if (!remaining(now) && mode != Recording) {
      if (!dark) {
        motion.armed = false;
        motion.lowered = motion.raised = 0;
      }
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
    if (WC_VOICE && mode == Voice) {
      mode = key == HoldA ? Recording : Clock;
#if WC_INBOX
    } else if (mode == Detail) {
      if (key == TapA && !inbox.current().code) mode = Notices;
      else closeNotice();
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
#endif
    } else if (mode == Apps) {
      if (key == TapA) launch(apps[app].id, now);
      else if (key == TapB) app = (app + 1) % AppCount;
      else if (key == HoldA) launch(DisplayApp, now);
      else mode = Clock;
    } else if (WC_BLE && mode == PhoneTime) {
      mode = Clock;
      if (key == TapA && proposal >= 0) {
        sync(proposedTime(now), now);
        return true;
      }
    } else if (mode == DisplayMenu) {
      if (key == TapA) draft.change(field);
      else if (key == TapB) field = (field + 1) % DisplayOptions::count;
      else {
        if (key == HoldA) {
          display = draft;
          startOrientation(now);
        }
        mode = Clock;
      }
    } else if (WC_STEPS && mode == Steps) {
      if (key == TapA) {
        display.steps = !display.steps;
        motion.trough = false;
      } else if (key == HoldA) motion.steps = 0;
      else mode = Clock;
    } else if (WC_MOTION && mode == MotionData && key == TapA) {
      page = (page + 1) % 3;
    } else if (WC_MAZE && mode == MazeGame && key == TapA) {
      maze = {};
    } else if (WC_PRESSURE && mode == Pressure && key == TapA) {
      readPressure = true;
    } else if (WC_ROOM && mode == Room && key == TapA) {
      readRoom = true;
    } else if (mode == Battery || mode == Weather || mode == Room || mode == Tilt ||
               mode == Sound || mode == MotionData || mode == MazeGame || mode == Pressure) {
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
    } else if (mode == Clock) {
      if (key == HoldA) launch(SetTime, now);
      else if (key == TapA) {
        if (apps[app].id == Home) app = 0;
        mode = Apps;
      }
      else if (key == TapB && shortcut != Home) launch(shortcut, now);
      else if (key == HoldB) {
        flipped = !flipped;
        flippedAt = now;
        rotationLocked = true;
      }
    }
    return false;
  }

 private:
  void launch(App item, uint64_t now) {
    switch (item) {
#if WC_INBOX
      case Mail: inbox.index = 0; mode = Notices; break;
#endif
#if WC_WEATHER
      case WeatherApp: mode = Weather; break;
#endif
#if WC_TILT
      case TiltApp: mode = Tilt; tilt = -1; break;
#endif
#if WC_ROOM
      case RoomApp: mode = Room; room = {}; attempted = readRoom = false; break;
#endif
#if WC_BATTERY
      case BatteryApp: mode = Battery; break;
#endif
      case SetTime: {
        unsigned current = valid ? seconds(now) : 0;
        hour = current / 3600;
        minute = current / 60 % 60;
        mode = Hours;
        break;
      }
#if WC_STEPS
      case StepsApp: mode = Steps; break;
#endif
#if WC_SOUND
      case SoundApp: mode = Sound; sound = -1; break;
#endif
#if WC_MOTION
      case MotionApp: mode = MotionData; page = 0; break;
#endif
#if WC_MAZE
      case MazeApp: mode = MazeGame; maze = {}; break;
#endif
#if WC_PRESSURE
      case PressureApp: mode = Pressure; pressure = 0; attempted = readPressure = false; break;
#endif
#if WC_BLE
      case PhoneApp: mode = PhoneTime; proposal = -1; break;
#endif
      case DisplayApp: draft = display; field = 0; mode = DisplayMenu; break;
      default: mode = Clock;
    }
  }

#if WC_INBOX
  void closeNotice() {
    if (inbox.current().code) inbox.remove(inbox.index);
    mode = Clock;
  }
#endif

  uint64_t origin = 0;
  uint64_t rotateUntil = 0;
  bool rotationLocked = false;
  uint64_t activity = 0;
  unsigned base = 0;
};
