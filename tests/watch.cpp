#include <cassert>
#include <cstring>
#include "../examples/WristClock/Watch.h"

int main() {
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
