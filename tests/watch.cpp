#include <cassert>
#include <cstring>
#include <initializer_list>
#include "../examples/WristClock/Watch.h"
#include "../examples/WristClock/Usb.h"

void testTimer() {
  Watch w;
  w.press(Watch::TapB, 0);
  w.press(Watch::TapA, 100);
  w.press(Watch::HoldB, 900);
  assert(w.mode == Watch::Timer && w.remaining(900) == 180000);
  for (unsigned minutes : {5u, 10u, 25u, 1u}) {
    w.press(Watch::HoldB, 1000);
    assert(w.remaining(1000) == minutes * 60000);
  }
  w.press(Watch::TapA, 2000);
  w.press(Watch::HoldB, 3000);
  assert(w.mode == Watch::Stopwatch && w.remaining(3000) == 59000);
  w.press(Watch::HoldB, 3800);
  w.press(Watch::TapA, 4000);
  w.press(Watch::TapB, 5000);
  w.idle(20000);
  assert(w.dark && w.mode == Watch::Clock && w.remaining(20000) == 58000);
  w.press(Watch::TapB, 21000);
  w.press(Watch::TapB, 22000);
  assert(w.mode == Watch::Timer);
  w.press(Watch::TapA, 23000);
  w.sync(86399, 23000);
  w.press(Watch::TapB, 23200);
  w.idle(80999);
  assert(w.dark && w.remaining(80999) == 1);
  w.idle(81000);
  assert(!w.dark && w.mode == Watch::Alarm && !w.deadline && !w.paused);
  assert(w.elapsed(81000) == 80900 && w.seconds(81000) == 57);
  w.press(Watch::TapA, 82000);
  assert(w.mode == Watch::Clock);
  w.press(Watch::TapB, 83000);
  w.press(Watch::HoldB, 84000);
  w.press(Watch::TapA, 85000);
  w.press(Watch::HoldA, 86000);
  assert(!w.deadline && !w.paused && w.remaining(87000) == 60000);
  w.press(Watch::TapA, 88000);
  w.press(Watch::TapB, 148000);
  assert(w.mode == Watch::Alarm);
}

void testUsb() {
  assert(UsbLine::timerSeconds("WC TIMER 3599") == 3599);
  assert(UsbLine::timerSeconds("WC TIMER 1") == 1);
  for (auto bad : {"", "WC TIMER ", "WC TIMER -1", "WC TIMER 0", "WC TIMER 01",
                   "WC TIMER 3600", "WC TIMER 00001", "WC TIMER 3s", "WC START 3"})
    assert(UsbLine::timerSeconds(bad) == 0);
  assert(UsbLine::seconds("WC TIME 000000") == 0);
  assert(UsbLine::seconds("WC TIME 235959") == 86399);
  for (auto bad : {"", "WC TIME 240000", "WC TIME 126000", "WC TIME 000060",
                   "WC TIME 1200", "WC TIME 120000x", "WC TIME 0-0000"})
    assert(UsbLine::seconds(bad) == -1);
  UsbLine usb;
  for (int i = 0; i < 30; ++i) assert(!usb.feed('a'));
  assert(!usb.feed('\n'));
  assert(!usb.feed(0));
  assert(!usb.feed('\n'));
  for (const char* p = "WC VOICE"; *p; ++p) assert(!usb.feed(*p));
  assert(!strcmp(usb.feed('\n'), "WC VOICE"));

  Watch w;
  assert(w.armVoice(100) && !w.armVoice(200));
  w.press(Watch::TapB, 300);
  assert(w.mode == Watch::Clock);
  assert(w.armVoice(400));
  w.press(Watch::HoldA, 15400);
  assert(w.mode == Watch::Clock);
  w.press(Watch::HoldA, 16400);
  assert(w.editing() && !w.armVoice(16500));
  w.press(Watch::HoldA, 17400);
  w.idle(33000);
  assert(w.dark && w.armVoice(34000) && !w.dark);
  w.press(Watch::HoldA, 35000);
  assert(w.mode == Watch::Recording);
  w.finishVoice(true, 36000);
  assert(w.mode == Watch::Clock && !w.propose(60, 36001));
}

void testVoiceTimer() {
  Watch w;
  const auto speak = [&](uint64_t now) {
    assert(w.armVoice(now, true));
    w.press(Watch::HoldA, now + 1000);
    assert(w.mode == Watch::Recording);
    w.finishVoice(true, now + 2000);
    assert(w.mode == Watch::Recognizing && !w.deadline);
  };
  // A stalled recognizer must not block other uses indefinitely.
  Watch timeout;
  assert(timeout.armVoice(0, true));
  timeout.press(Watch::HoldA, 1000);
  timeout.finishVoice(true, 2000);
  assert(!timeout.propose(1, 2000 + Watch::recognitionMs));
  timeout.idle(2000 + Watch::recognitionMs);
  assert(!timeout.deadline && timeout.mode == Watch::Clock);
  speak(0);
  assert(!w.propose(0, 3000) && !w.propose(3600, 3500));
  w.idle(32000);
  assert(w.propose(1, 32001));
  w.press(Watch::TapB, 32500);
  speak(33000);
  assert(w.propose(180, 36000));
  assert(!w.propose(300, 36001));
  w.press(Watch::TapA, 51000);
  assert(!w.deadline && w.mode == Watch::Clock);
  speak(52000);
  assert(w.propose(180, 55000));
  w.press(Watch::TapB, 56000);
  assert(!w.deadline && w.mode == Watch::Clock);
  speak(57000);
  assert(w.propose(90, 60000));
  assert(w.mode == Watch::Confirm && !w.deadline);
  w.press(Watch::TapA, 61000);
  assert(w.mode == Watch::Timer && w.remaining(62000) == 89000);
  w.press(Watch::TapB, 63000);
  assert(!w.armVoice(64000, true));
  w.press(Watch::TapB, 65000);
  w.press(Watch::TapA, 66000);
  w.press(Watch::TapB, 67000);
  assert(!w.armVoice(68000, true) && w.paused == 85000);
  assert(w.armVoice(69000));  // An ordinary voice memo is independent.
}

int main() {
  testTimer();
  testUsb();
  testVoiceTimer();
  Watch w;
  assert(!w.valid);
  w.sync(86400, 0);
  assert(!w.valid);
  w.sync(86399, 100);
  assert(w.seconds(1099) == 86399);
  assert(w.seconds(1100) == 0);
  assert(w.seconds(100 + 50000ULL * 86400000) == 86399);

  w.press(Watch::HoldA, 200);
  assert(w.hour == 23 && w.minute == 59);
  w.press(Watch::TapB, 210);
  assert(!w.press(Watch::TapA, 220));
  w.press(Watch::HoldB, 230);
  assert(w.hour == 0 && w.minute == 0);
  assert(w.press(Watch::TapA, 240));
  assert(w.seconds(240) == 0);
  w.press(Watch::HoldA, 250);
  w.press(Watch::HoldB, 260);
  assert(!w.press(Watch::HoldA, 270));
  assert(w.mode == Watch::Clock && w.seconds(270) == 0);

  w.press(Watch::HoldB, 300);
  assert(w.flipped);
  w.press(Watch::TapB, 350);
  w.press(Watch::TapA, 400);
  assert(w.running);
  w.press(Watch::TapB, 450);
  w.idle(15450);
  assert(w.dark && w.mode == Watch::Clock);
  w.press(Watch::TapB, 15500);
  assert(!w.dark && w.mode == Watch::Clock);
  w.press(Watch::TapB, 15600);
  w.press(Watch::HoldA, 15700);
  w.press(Watch::TapA, 15800);
  assert(!w.running && w.elapsed(16000) == 15400);
  w.press(Watch::TapA, 17000);
  assert(w.elapsed(17500) == 15900);
  w.press(Watch::TapA, 18000);
  w.press(Watch::HoldA, 18500);
  assert(w.elapsed(19000) == 0);
  w.press(Watch::TapB, 20000);
  w.press(Watch::HoldA, 21000);
  w.idle(36000);
  assert(w.dark && w.mode == Watch::Clock && w.seconds(36000) == 35);

  w.press(Watch::TapA, 37000);
  w.press(Watch::TapA, 38000);
  assert(w.mode == Watch::Phrases && !w.japanese);
  for (unsigned i = 0; i < Watch::count; ++i) {
    const auto& p = Watch::phrases[i];
    // The smallest screen is 160 px. Allow 8 px for ASCII, 16 for fullwidth.
    assert(strlen(p.english) <= 19 && strlen(p.japanese) <= 9 * 3);
    assert(w.card == i && !w.japanese);
    w.press(Watch::TapA, 38100 + i * 200);
    assert(w.japanese);
    w.press(Watch::TapB, 38200 + i * 200);
  }
  assert(w.card == 0);
  w.press(Watch::HoldA, 40000);
  assert(w.mode == Watch::Clock);
  w.press(Watch::TapA, 40500);
  w.idle(55500);
  assert(w.dark && w.mode == Watch::Clock);
}
