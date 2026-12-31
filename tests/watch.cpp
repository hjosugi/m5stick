#include <cassert>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <random>
#include "../examples/WristClock/Watch.h"
#include "../examples/WristClock/Usb.h"

#if WC_INBOX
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
  w.press(Watch::TapA, 90009);
  w.press(Watch::TapA, 90010);
  assert(w.mode == Watch::Notices && w.inbox.index == 1);
  w.idle(390005);
  assert(w.inbox.count == 0 && w.mode == Watch::Clock);
  assert(w.notify(note, 400000));
  assert(w.notify("WC CLEAR", 400001) && !w.inbox.count);
}
#endif

void testReadings() {
  Forecast f;
  assert(f.update("WC WX Hiroshima -900 0 5 0", 0) && f.tenths == -900);
  assert(f.update("WC WX A 650 100 0 0", 0) && f.tenths == 650);
  assert(f.update("WC WX Tokyo 0 0 0 0", 0) && f.tenths == 0);
  assert(f.update("WC WX Tokyo -1 100 2 3599", 50));
  assert(f.current(1049) && !f.current(1050) && f.tenths == -1);
  for (auto bad : {"WC WX Tokyo 33 101 0 0", "WC WX Tokyo 33 3 6 0", "WC WX foo 0 0 0 3600",
                   "WC WX foo 651 10 1 0", "WC WX foo 0 0 0 1x", "WC WX bad-1 0 5 2 1",
                   "WC WX foo -901 0 0 0", "WC WX foo -0 0 0 0", "WC WX foo +1 0 0 0",
                   "WC WX foo  1 0 0 0", "WC WX foo 1 02 0 0", "WC WX foo 1 2 3 4 ",
                   "WC WX  1 2 3 4", "WC WX abcdefghij 1 2 3 4", "WC WX X 0 0 0 ",
                   "WC WX X 0 0 0 4294967296", "WC WX foo 0 0 0", "WC WX X -"})
    assert(!f.update(bad, 500));
  assert(!strcmp(f.city, "Tokyo") && f.tenths == -1 && f.received == 50);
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
  constexpr Watch::Mode target[] = {Watch::Notices, Watch::Weather, Watch::Battery,
      Watch::Tilt, Watch::Room, Watch::Steps, Watch::Sound, Watch::MotionData, Watch::MazeGame,
      Watch::Pressure, Watch::PhoneTime, Watch::Hours, Watch::DisplayMenu, Watch::Clock};
  constexpr bool installed[] = {WC_INBOX, WC_WEATHER, WC_BATTERY, WC_TILT, WC_ROOM, WC_STEPS,
                                WC_SOUND, WC_MOTION, WC_MAZE, WC_PRESSURE, WC_BLE, true, true, true};
  unsigned next = 0;
  for (unsigned i = 0; i < Watch::AppCount; ++i) {
    while (next < std::size(installed) && !installed[next]) ++next;
    assert(next < std::size(installed) && Watch::apps[i].id == next);
    Watch w;
    w.press(Watch::TapA, 10);
    for (unsigned j = 0; j < i; ++j) w.press(Watch::TapB, 20+j);
    assert(w.mode == Watch::Apps && w.app == i);
    w.press(Watch::TapA, 100);
    assert(w.mode == target[next] && !w.flipped);
    if (next == Watch::Home) {
      w.press(Watch::TapA, 101);
      assert(w.mode == Watch::Apps && w.app == 0);
    }
    ++next;
    if (w.mode == Watch::Room) {
      assert(!w.readRoom);
      w.press(Watch::TapA, 101);
      assert(w.readRoom);
    }
    if (w.mode == Watch::PhoneTime) {
      w.idle(60099);
      assert(!w.dark);
    }
    w.idle(90100);
    assert(w.dark && w.mode == Watch::Clock);
  }
  assert(next == std::size(installed));
  Watch w;
  w.press(Watch::TapB, 1);
  assert(w.mode == target[Watch::shortcut]);
  w.press(Watch::TapB, 2);
  assert(w.mode == Watch::Clock);
  w.press(Watch::TapA, 3);
  for (unsigned i = 0; i < Watch::AppCount; ++i) w.press(Watch::TapB, 4+i);
  assert(w.app == 0);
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
  if (!WC_VOICE) {
    assert(!w.armVoice(100) && w.mode == Watch::Clock);
    return;
  }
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

void testOptions() {
  Watch w;
  auto original = w.display.packed();
  w.app = Watch::AppCount - 2;
  w.press(Watch::TapA, 10);
  w.press(Watch::TapA, 20);
  for (unsigned i=0; i<DisplayOptions::count; ++i) {
    assert(w.field == i);
    w.press(Watch::TapA, 30+i*2);
    w.press(Watch::TapB, 31+i*2);
  }
  assert(w.field == 0 && w.draft.packed() != original);
  w.press(Watch::HoldB, 50);
  assert(w.display.packed() == original);
  for (int i : {100, 70000}) {
    w.wake(i);
    w.press(Watch::TapA, i+1);
    w.press(Watch::TapA, i+2);
    assert(w.draft.packed() == original);
    w.press(Watch::TapA, i+3);
    if (i == 100) {
      w.idle(i+15003);
      assert(!w.dark && w.mode == Watch::DisplayMenu);
      w.idle(i+60003);
      assert(w.dark && w.display.packed()==original);
    }
    else w.press(Watch::HoldA, i+4);
  }
  assert(w.display.packed() != original);
  assert(DisplayOptions::restore(w.display.packed()).packed() == w.display.packed());
  for (auto invalid : {0u, 0xffffffffu, original | 3u, original | 12u, original ^ 1024u})
    assert(DisplayOptions::restore(invalid).packed() == original);
  for (unsigned flags=0;flags<512;++flags) {
    auto restored = DisplayOptions::restore(DisplayOptions::prefix() | flags);
    assert(restored.rotation <= DisplayOptions::WhileLit && restored.style <= DisplayOptions::Analog);
    assert((WC_LIFT || !restored.lift) && (WC_STEPS || !restored.steps));
    assert(DisplayOptions::restore(restored.packed()).packed()==restored.packed());
  }
  w = Watch{};
  w.display.hour12 = true;
  assert(w.display.hour(0)==12 && w.display.hour(12)==12 && w.display.hour(23)==11);
  w.display.rotation = DisplayOptions::OnWake;
  w.display.lift = w.display.steps = false;
  w.wake(21000);
  w.startOrientation(21000);
  for (int i=0; i<3; ++i) w.feedAccel(-1,0,0,21000+i*40);
  w.feedAccel(NAN,0,0,21120);
  assert(!w.imuValid && !w.flipped);
  for (int i=0; i<4; ++i) w.feedAccel(-1,0,0,21200+i*40);
  assert(w.flipped && !w.needsImu(21400));
  w.startOrientation(21500);
  for (int i=0; i<20; ++i) w.feedAccel(0,0,1,21500+i*40);
  assert(w.flipped && !w.needsImu(22700));
  w.display.rotation = DisplayOptions::WhileLit;
  for (int i=0; i<4; ++i) w.feedAccel(1,0,0,22800+i*40);
  assert(!w.flipped);
  w.press(Watch::HoldB, 23000);
  for (int i=0; i<4; ++i) w.feedAccel(1,0,0,23100+i*40);
  assert(w.flipped && !w.needsImu(23300));
  w.idle(38000);
  assert(!w.needsImu(38000));
  if (WC_LIFT) {
    w.display.lift = true;
    assert(w.needsImu(38000));
    for (int i=0; i<8; ++i) w.feedAccel(0,0,1,38000+i*40);
    assert(w.dark);
    for (int i=0; i<5; ++i) w.feedAccel(1,0,0,38400+i*40);
    for (int i=0; i<4; ++i) w.feedAccel(0,0,1,38600+i*40);
    assert(!w.dark && w.orienting(38800));
  }
}

void testSensors() {
  int16_t samples[] = {-32768, 32767};
  assert(soundPeak(samples, 0)==0 && soundPeak(samples, 1)==0 && soundPeak(samples, 2)==100);
  Motion m;
  for (int i=0; i<2000; i+=40) m.walk(1, i);
  m.walk(.7,2000); m.walk(1.4,2040);
  m.walk(.7,2080); m.walk(1.4,2120);
  m.walk(.7,2160); m.walk(1.4,3000);
  assert(m.steps==1);
  m.steps = 999999;
  m.walk(.7,3100); m.walk(1.4,3200);
  assert(m.steps==999999);
  if (WC_STEPS) {
    Watch w;
    w.mode=Watch::Steps;
    w.display.steps=false;
    w.motion.steps=111;
    w.press(Watch::TapA,1);
    assert(w.display.steps && w.needsImu(10));
    w.press(Watch::HoldA,2);
    assert(w.motion.steps==0 && w.display.steps);
    w.idle(15002);
    w.feedAccel(0,0,.8,15040);
    w.feedAccel(0,0,1.2,15080);
    assert(w.motion.steps==1 && w.dark);
  }
  Maze maze;
  int now = 0;
  for (char c : "rrddllddrrrruuuurrddrruurrdddd") {
    if (!c) break;
    maze.move((c=='r')-(c=='l'), (c=='d')-(c=='u'), now+=160);
  }
  assert(maze.won());
  const int coefficients[] = {27504,26435,-1000,36477,-10685,3024,2855,140,-7,15500,-14600,6000};
  uint8_t cal[24]{}, raw[] = {0x65,0x5a,0xc0,0x7e,0xed,0x00};
  assert(pressureHpa(cal,raw)==0);
  for (int i=0;i<12;++i) {
    cal[2*i] = coefficients[i];
    cal[2*i+1] = coefficients[i] >> 8;
  }
  assert(pressureHpa(cal,raw)==1007);
  raw[0]=0x80; raw[1]=raw[2]=0;
  assert(!pressureHpa(cal,raw));
}

void testPhone() {
  Watch w;
  assert(!w.offerTime(123,10));
  if (!WC_BLE) return;
  w.mode = Watch::PhoneTime;
  assert(!w.offerTime(-1,11) && !w.offerTime(86400,12));
  assert(w.offerTime(500,20) && !w.offerTime(100,21));
  assert(!w.press(Watch::TapB,30) && !w.valid);
  w.app = Watch::AppCount-4;
  w.press(Watch::TapA,40); w.press(Watch::TapA,50);
  assert(w.offerTime(86399,60));
  assert(w.press(Watch::TapA,1060) && w.seconds(1060)==0);
  w.press(Watch::TapA,1070); w.press(Watch::TapA,1080);
  assert(w.offerTime(43200,1100));
  assert(!w.press(Watch::TapA,16100) && w.seconds(16100)==15);
}

void testRandomUse() {
  std::minstd_rand rng(20261231);
  Watch w;
  uint64_t now = 0;
  for (int i = 0; i < 20000; ++i) {
    now += rng() % 1800;
    switch (rng() % 12) {
      case 0: now += 15000; break;
      case 1: w.sync(rng() % 86400, now); break;
      case 2: w.armVoice(now); break;
#if WC_INBOX
      case 3: w.notify(note, now); break;
      case 4: w.notify("WC CODE 12345678", now); break;
      case 5: w.notify("WC CLEAR", now); break;
#endif
      default: w.press(static_cast<Watch::Key>(rng() % 4), now);
    }
    // The sketch returns to the clock on release or cancellation.
    if (w.mode == Watch::Recording) w.mode = Watch::Clock;
    w.idle(now);
    if (w.needsImu(now)) w.feedAccel((int(rng()%31)-15)/10.f, 0, .7f, now);
    assert(w.maze.x>=0 && w.maze.x<Maze::cols && w.maze.y>=0 && w.maze.y<Maze::rows);
    assert(Maze::walls[w.maze.y][w.maze.x]!='#');
    assert(w.display.packed()==DisplayOptions::restore(w.display.packed()).packed());
    assert(w.field<DisplayOptions::count);
    assert((WC_MAZE || w.mode!=Watch::MazeGame) && (WC_MOTION || w.mode!=Watch::MotionData));
    assert((WC_PRESSURE || w.mode!=Watch::Pressure) && (WC_SOUND || w.mode!=Watch::Sound));
    assert((WC_STEPS || !w.display.steps) && (WC_LIFT || !w.display.lift));
    assert(w.app < Watch::AppCount && w.hour < 24 && w.minute < 60);
    assert(!w.valid || w.seconds(now) < 86400);
    assert(!w.dark || w.mode == Watch::Clock);
    assert((WC_BATTERY || w.mode != Watch::Battery) && (WC_TILT || w.mode != Watch::Tilt));
    assert((WC_ROOM || w.mode != Watch::Room) && (WC_WEATHER || w.mode != Watch::Weather));
    assert(WC_VOICE || w.mode != Watch::Voice);
#if WC_INBOX
    assert(w.inbox.count <= Inbox::capacity);
    assert(!w.inbox.count || w.inbox.index < w.inbox.count);
    assert(w.mode != Watch::Detail || (w.inbox.count && w.inbox.current().expires > now));
#else
    assert(w.mode != Watch::Notices && w.mode != Watch::Detail);
#endif
  }
}

int main() {
  Watch timeSignal;
  timeSignal.press(Watch::HoldA, 0);
  timeSignal.press(Watch::TapA, 1);
  timeSignal.press(Watch::TapB, 2);
  timeSignal.idle(60002);
  assert(timeSignal.mode==Watch::Minutes && !timeSignal.dark);
  assert(timeSignal.press(Watch::TapA, 61000) && timeSignal.seconds(61000)==60);
  timeSignal.press(Watch::HoldA, 61001);
  timeSignal.idle(151001);
  assert(timeSignal.dark);
  testSensors();
  testOptions();
  testPhone();
  testRandomUse();
#if WC_INBOX
  testInbox();
#endif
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
  assert(!w.dark && w.mode == Watch::Clock);
  w.press(Watch::TapA, 37001);
  assert(w.mode == Watch::Apps);
  w.press(Watch::HoldA, 40000);
  assert(w.mode==Watch::DisplayMenu);
  w.press(Watch::HoldB, 40100);
  assert(w.mode == Watch::Clock);
  w.press(Watch::TapA, 40500);
  w.idle(55500);
  assert(w.dark && w.mode == Watch::Clock);
}
