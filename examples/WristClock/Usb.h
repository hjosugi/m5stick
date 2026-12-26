#pragma once

#include <stddef.h>
#include <string.h>

// Ignore an entire malformed/oversized line, including a valid-looking suffix.
class UsbLine {
 public:
  const char* feed(int ch) {
    if (ch == '\n') {
      bool ok = !bad && used;
      data[used] = 0;
      used = 0;
      bad = false;
      return ok ? data : nullptr;
    }
    if (ch < 32 || ch > 126 || used >= sizeof data - 1) bad = true;
    else data[used++] = static_cast<char>(ch);
    return nullptr;
  }

  static unsigned timerSeconds(const char* command) {
    if (strncmp(command, "WC TIMER ", 9)) return 0;
    const char* digits = command + 9;
    if (*digits == '0' || strlen(digits) > 4) return 0;
    unsigned n = 0;
    for (; *digits; ++digits) {
      if (*digits < '0' || *digits > '9') return 0;
      n = n * 10 + (*digits - '0');
    }
    return n < 3600 ? n : 0;
  }

  static int seconds(const char* command) {
    if (strncmp(command, "WC TIME ", 8) || strlen(command) != 14) return -1;
    int value = 0;
    for (unsigned i = 8; i < 14; i += 2) {
      const int a = command[i] - '0', b = command[i + 1] - '0';
      if (a < 0 || a > 9 || b < 0 || b > 9) return -1;
      const int pair = a * 10 + b;
      if (pair >= (i == 8 ? 24 : 60)) return -1;
      value = value * 60 + pair;
    }
    return value;
  }

 private:
  size_t used = 0;
  bool bad = false;
  char data[24];
};
