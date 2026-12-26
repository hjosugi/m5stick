#include <cassert>
#include <cstdio>
#include <cstdlib>
#include "../examples/WristClock/Face.h"

// Measure each line with the same font engine and sprite as the device.
class CheckedCanvas : public M5Canvas {
 public:
  int bottom = 0;

  void drawString(const char* text, int x, int y) {
    int w = textWidth(text);
    int h = fontHeight();
    int top = y - h / 2;
    if (x < w / 2 || x + (w + 1) / 2 > width() || top < bottom || top + h > height()) {
      fprintf(stderr, "Does not fit: %s (%dx%d on %dx%d)\n", text, w, h, width(), height());
      abort();
    }
    bottom = top + h;
    M5Canvas::drawString(text, x, y);
  }
};

void check(int width, int height) {
  CheckedCanvas screen;
  screen.setColorDepth(8);
  assert(screen.createSprite(width, height));
  M5Canvas strip;
  strip.setColorDepth(8);
  assert(strip.createSprite(3 * width + 16, height));
  strip.fillScreen(0x333333U);
  Watch watch;
  auto paint = [&](int col = -1) {
    screen.bottom = 0;
    renderFace(screen, watch, true, 45296000);
    if (col >= 0) screen.pushSprite(&strip, col * (width + 8), 0);
  };

  paint();
  watch.sync(0, 0);
  watch.battery = 100;
  paint(0);
  watch.mode = Watch::Hours;
  paint();
  watch.mode = Watch::Minutes;
  paint();
  watch.mode = Watch::Phrases;
  for (unsigned i = 0; i < Watch::count; i++) {
    watch.card = i;
    watch.japanese = false;
    paint();
    watch.japanese = true;
    paint(i == 0 ? 1 : -1);
  }
  watch.mode = Watch::Stopwatch;
  paint();
  watch.wake(45000000);
  watch.press(Watch::TapA, 45000000);
  paint(2);
  watch.press(Watch::TapA, 45296000);
  paint();

  auto save = [&](const char* name) {
    char path[64];
    snprintf(path, sizeof path, "build/%s-%d.png", name, width);
    size_t len = 0;
    void* png = strip.createPng(&len, 0, 0, strip.width(), strip.height());
    assert(png && len);
    FILE* out = fopen(path, "wb");
    assert(out && fwrite(png, 1, len, out) == len);
    fclose(out);
    free(png);
  };
  save("watch");

  watch = Watch{};
  watch.mode = Watch::Timer;
  paint();
  watch.wake(45280000);
  watch.press(Watch::TapA, 45280000);
  paint(0);
  watch.press(Watch::TapA, 45290000);
  paint();
  watch.mode = Watch::Alarm;
  paint();
  watch.mode = Watch::Voice;
  paint(1);
  watch.mode = Watch::Recording;
  paint(2);
  save("usb");

  watch = Watch{};
  assert(watch.armVoice(45290000, true));
  paint();
  watch.press(Watch::HoldA, 45291000);
  paint();
  watch.finishVoice(true, 45292000);
  paint(0);
  assert(watch.propose(180, 45293000));
  paint(1);
  watch.press(Watch::TapA, 45294000);
  paint(2);
  save("timer");
}

int main() {
  check(160, 80);
  check(240, 135);
}
