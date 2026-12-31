#pragma once

#include <math.h>
#include <stdint.h>

// One accepted sample every 40 ms. Do not switch on a single acceleration spike.
struct Motion {
  int direction = 0;
  unsigned stable = 0;
  unsigned lowered = 0, raised = 0;
  bool armed = false;
  bool trough = false;
  uint64_t lowAt = 0, stepAt = 0;
  unsigned steps = 0;

  void resetFilters() {
    stable = lowered = raised = 0;
    armed = trough = false;
  }

  bool orient(float x, float y, float z, bool& flipped) {
    const float g2 = x*x + y*y + z*z;
    if (!(g2 > 0.75f && g2 < 1.25f && fabsf(x) > 0.38f && fabsf(x) > fabsf(y))) {
      stable = 0;
      return false;
    }
    int sign = x < 0 ? -1 : 1;
    if (direction != sign) { stable = 0; direction = sign; }
    if (stable < 4) ++stable;
    if (stable < 4) return false;
    flipped = sign < 0;
    return true;
  }

  // Arm with the display turned away, then require sustained face-up readings.
  bool lift(float g2, float z) {
    if (!(g2 > 0.65f && g2 < 1.4f)) { raised = lowered = 0; return false; }
    if (z < 0.2f) {
      if (lowered < 5) ++lowered;
      if (lowered == 5) armed = true;
    } else lowered = 0;
    if (!armed || z < 0.6f) { raised = 0; return false; }
    if (++raised < 4) return false;
    armed = false;
    raised = 0;
    return true;
  }

  // Require both phases of a stride. The counter is an estimate for this session.
  void walk(float g2, uint64_t now) {
    if (!(g2 > 0.2f && g2 < 4.f)) { trough = false; return; }
    if (g2 < 0.79f) { trough = true; lowAt = now; }
    if (!trough || g2 < 1.32f) return;
    trough = false;
    if (now - lowAt <= 520 && now - stepAt >= 280) {
      stepAt = now;
      if (steps < 999999) ++steps;
    }
  }
};

struct Maze {
  static constexpr int cols = 11, rows = 5;
  static constexpr const char* walls[rows] = {
    "...#...#...", "##.#.#.#.#.", "...#.#...#.", ".###.#####.", ".....#....."
  };
  int x = 0, y = 0;
  uint64_t next = 0;
  bool won() const { return x == cols - 1 && y == rows - 1; }
  void move(float across, float down, uint64_t now) {
    if (won() || now < next) return;
    int dx = (across > .22f) - (across < -.22f);
    int dy = (down > .22f) - (down < -.22f);
    if (fabsf(across) > fabsf(down)) dy = 0;
    else dx = 0;
    if (!(dx || dy) || x+dx < 0 || x+dx >= cols || y+dy < 0 || y+dy >= rows ||
        walls[y+dy][x+dx] == '#') return;
    x += dx;
    y += dy;
    next = now + 160;
  }
};

inline unsigned soundPeak(const int16_t* samples, unsigned count) {
  if (!count) return 0;
  int lo = samples[0], hi = samples[0];
  for (unsigned i = 1; i < count; ++i) {
    if (samples[i] < lo) lo = samples[i];
    if (samples[i] > hi) hi = samples[i];
  }
  return unsigned(hi - lo) * 100 / 65535;
}
