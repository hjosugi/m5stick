#pragma once

#include <stdint.h>
#include "WatchConfig.h"

struct DisplayOptions {
  enum Rotation { Manual, OnWake, WhileLit };
  enum Style { Digital, Inline, Analog };
  uint8_t rotation = WC_ROTATION;
  uint8_t style = WC_FACE;
  bool seconds = WC_SECONDS;
  bool hour12 = WC_HOUR12;
  bool charge = WC_CHARGE;
  bool lift = WC_LIFT && WC_BACKGROUND;
  bool steps = WC_STEPS && WC_BACKGROUND;
  static constexpr unsigned count = 5 + WC_LIFT;

  void change(unsigned field) {
    switch (field) {
      case 0: rotation = (rotation + 1) % 3; break;
      case 1: style = (style + 1) % 3; break;
      case 2: seconds = !seconds; break;
      case 3: hour12 = !hour12; break;
      case 4: charge = !charge; break;
      case 5: if (WC_LIFT) lift = !lift; break;
    }
  }

  unsigned hour(unsigned h) const { return hour12 ? (h + 11) % 12 + 1 : h; }

  uint16_t bits() const {
    return rotation | (style << 2) | (seconds << 4) | (hour12 << 5) |
           (charge << 6) | (lift << 7) | (steps << 8);
  }

  // Keep the firmware defaults together with the user's override in one NVS word.
  // A changed build profile takes precedence; rebooting the same build keeps edits.
  static uint32_t prefix() {
    return 0x57000000u | (WC_LIFT << 21) | (WC_STEPS << 20) |
           (uint32_t(DisplayOptions{}.bits()) << 10);
  }
  uint32_t packed() const { return prefix() | bits(); }
  static DisplayOptions restore(uint32_t word) {
    DisplayOptions result;
    if ((word & ~511u) != prefix() || (word & 3) == 3 || ((word >> 2) & 3) == 3) return result;
    result.rotation = word & 3;
    result.style = (word >> 2) & 3;
    result.seconds = word & 16;
    result.hour12 = word & 32;
    result.charge = word & 64;
    result.lift = WC_LIFT && (word & 128);
    result.steps = WC_STEPS && (word & 256);
    return result;
  }
};
