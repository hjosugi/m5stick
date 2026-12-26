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
  watch.mode = Watch::Apps;
  for (unsigned i = 0; i < Watch::AppCount; ++i) {
    watch.app = i;
    paint(i == Watch::WeatherApp ? 2 : -1);
  }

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
  watch.mode = Watch::Battery;
  watch.millivolts = 4160;
  watch.battery = 100;
  paint(0);
  watch.mode = Watch::Voice;
  paint(1);
  watch.mode = Watch::Recording;
  paint(2);
  save("usb");

  watch = Watch{};
  watch.mode = Watch::Weather;
  paint();
  assert(watch.weather.update("WC WX Tokyo 224 52 1 300", 45296000));
  paint(0);
  assert(watch.weather.update("WC WX Hiroshima -345 100 5 3540", 45296000));
  paint();
  watch.mode = Watch::Room;
  paint();
  watch.room = {241, 65, true};
  paint(1);
  watch.mode = Watch::Tilt;
  watch.tilt = 12;
  paint(2);
  save("sensors");

  watch = Watch{};
  watch.mode = Watch::Notices;
  paint();
  assert(watch.notify("WC NOTE 4275696c64 e38393e383abe38389e5ae8ce4ba86", 45296000));
  watch.mode = Watch::Detail;
  paint(0);
  watch.mode = Watch::Clock;
  watch.sync(0, 0);
  assert(watch.notify("WC CODE 012345", 45296000));
  paint();
  watch.mode = Watch::Notices;
  paint(1);
  watch.mode = Watch::Detail;
  paint(2);
  save("inbox");
  watch.mode = Watch::Clock;
  assert(watch.notify("WC CODE 01234567", 45296000));
  watch.mode = Watch::Detail;
  paint();
}

int main() {
  check(160, 80);
  check(240, 135);
}
