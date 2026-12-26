#include <cassert>
#include <cstring>
#include <initializer_list>
#include "../examples/WristClock/Watch.h"
#include "../examples/WristClock/Usb.h"

static const char* note = "WC NOTE 4d61696c e696b0e79d80";

void testInbox() {
  Watch w;
  w.idle(15000);
  assert(w.dark && w.notify(note, 16000) && !w.dark);
  assert(w.mode == Watch::Clock && w.inbox.count == 1);
  assert(!strcmp(w.inbox.current().source, "Mail"));
  assert(!strcmp(w.inbox.current().text, "新着"));
  for (auto bad : {"WC CODE ", "WC CODE 123", "WC CODE 12ab", "WC CODE 123456789",
                   "WC NOTE 1 20", "WC NOTE 00 20", "WC NOTE 20 e3", "WC NOTE 20 0a",
                   "WC NOTE 20 eda080", "WC NOTE 20 c0ab", "WC NOTE 20 abcdef",
                   "WC NOTE 20 31323334353637383930313233343536373839"}) {
    assert(!w.notify(bad, 17000));
  }
  assert(w.inbox.count == 1);
  assert(w.notify("WC CODE 0000", 18000));
  assert(w.notify("WC CODE 00123456", 18001));
  assert(w.inbox.count == 2 && w.mode == Watch::Clock);
  w.press(Watch::TapB, 18002);
  assert(w.mode == Watch::Notices && w.inbox.current().code);
  w.press(Watch::TapA, 18003);
  assert(w.mode == Watch::Detail && !strcmp(w.inbox.current().text,"00123456"));
  assert(!w.notify(note, 18004));
  w.idle(28003);
  assert(w.mode == Watch::Clock && w.inbox.count == 1 && !w.inbox.current().code);
  w.press(Watch::TapB, 28004);
  w.press(Watch::TapA, 28005);
  assert(w.mode == Watch::Detail && w.notify("WC CODE 4321", 28006));
  assert(w.mode == Watch::Notices);
  w.press(Watch::TapA, 28007);
  w.press(Watch::TapB, 28008);
  assert(w.mode == Watch::Clock && w.inbox.count == 1);
  assert(w.notify("WC CODE 012345", 29000));
  w.idle(89000);
  assert(w.inbox.count == 1 && w.dark);
  for (unsigned i = 0; i < 5; ++i) assert(w.notify(note, 90000 + i));
  assert(w.inbox.count == 4);
  w.press(Watch::TapB, 90006);
  w.press(Watch::TapB, 90007);
  assert(w.inbox.index == 1);
  w.press(Watch::HoldA, 90008);
  assert(w.inbox.count == 3);
  w.idle(390005);
  assert(w.inbox.count == 0 && w.mode == Watch::Clock);
  assert(w.notify(note, 400000));
  assert(w.notify("WC CLEAR", 400001) && !w.inbox.count);
}

void testReadings() {
  Forecast f;
  assert(f.update("WC WX Tokyo -1 100 2 3599", 50));
  assert(f.current(1049) && !f.current(1050) && f.tenths == -1);
  for (auto bad : {"WC WX Tokyo 33 101 0 0", "WC WX Tokyo 33 3 6 0", "WC WX foo 0 0 0 3600",
                   "WC WX foo 900 10 1 0", "WC WX foo 0 0 0 1x", "WC WX bad-1 0 5 2 1"})
    assert(!f.update(bad, 500));
  assert(!strcmp(f.city, "Tokyo"));
  Climate room;
  uint8_t raw[6] = {0xbe, 0xef, 0x92, 0x80, 0, 0};
  assert(Climate::crc(raw) == 0x92);
  raw[5] = Climate::crc(raw + 3);
  assert(room.sample(raw) && room.humidity == 57 && room.tenths == 855);
  raw[5] ^= 1;
  assert(!room.sample(raw) && !room.valid);
  assert(tiltDegrees(0,0,-1) == 0 && tiltDegrees(1,0,0) == 90);
  assert(tiltDegrees(0.707f,0,0.707f) == 45 && tiltDegrees(0,0,0) == -1);
}

void testApps() {
  Watch::Mode target[] = {Watch::Notices, Watch::Weather, Watch::Phrases, Watch::Battery,
                          Watch::Tilt, Watch::Room, Watch::Hours, Watch::Clock, Watch::Clock};
  for (unsigned i = 0; i < Watch::AppCount; ++i) {
    Watch w;
    w.press(Watch::TapA, 10);
    for (unsigned j = 0; j < i; ++j) w.press(Watch::TapB, 20+j);
    assert(w.mode == Watch::Apps && w.app == i);
    w.press(Watch::TapA, 100);
    assert(w.mode == target[i] && w.flipped == (i == Watch::Rotate));
    if (w.mode == Watch::Room) {
      assert(!w.readRoom);
      w.press(Watch::TapA, 101);
      assert(w.readRoom);
    }
    w.idle(16000);
    assert(w.dark && w.mode == Watch::Clock);
  }
}

void testUsb() {
  assert(UsbLine::seconds("WC TIME 000000") == 0);
  assert(UsbLine::seconds("WC TIME 235959") == 86399);
  for (auto bad : {"", "WC TIME 240000", "WC TIME 126000", "WC TIME 000060",
                   "WC TIME 1200", "WC TIME 120000x", "WC TIME 0-0000"})
    assert(UsbLine::seconds(bad) == -1);
  UsbLine usb;
  for (int i = 0; i < 130; ++i) assert(!usb.feed('a'));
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
}

int main() {
  testInbox();
  testApps();
  testReadings();
  testUsb();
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
  w.press(Watch::TapA, 37000); // consume idle wake
  w.press(Watch::TapA, 37001);
  w.press(Watch::TapB, 37002);
  w.press(Watch::TapB, 37003);
  w.press(Watch::TapA, 37004);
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
