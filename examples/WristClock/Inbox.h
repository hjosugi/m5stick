#pragma once

#include <stdint.h>
#include <string.h>

// One line fits both displays in the 16 px Japanese font.
struct Notice {
  char source[28]{};
  char text[28]{};
  uint64_t expires = 0;
  bool code = false;
};

class Inbox {
 public:
  static constexpr unsigned capacity = 4;
  unsigned count = 0;
  unsigned index = 0;

  const Notice& current() const { return items[index]; }

  void remove(unsigned i) {
    if (i >= count) return;
    for (; i + 1 < count; ++i) items[i] = items[i + 1];
    items[--count] = {};
    if (index >= count) index = 0;
  }

  void clear() {
    while (count) remove(count - 1);
  }

  // Only one temporary number can be pending. Never copy it to the source.
  bool push(const char* command, uint64_t now) {
    Notice n;
    if (!strncmp(command, "WC CODE ", 8)) {
      const char* digits = command + 8;
      size_t len = strlen(digits);
      if (len < 4 || len > 8 || strspn(digits, "0123456789") != len) return false;
      strcpy(n.source, "確認コード");
      memcpy(n.text, digits, len);
      n.expires = now + 60000;
      n.code = true;
      for (unsigned i = 0; i < count; ++i) {
        if (items[i].code) { remove(i); break; }
      }
    } else if (!strncmp(command, "WC NOTE ", 8)) {
      const char* start = command + 8;
      const char* space = strchr(start, ' ');
      if (!space || !decode(n.source, start, space) ||
          !decode(n.text, space + 1, space + 1 + strlen(space + 1))) return false;
      n.expires = now + 300000;
    } else {
      return false;
    }
    if (count < capacity) ++count;
    for (unsigned i = count - 1; i; --i) items[i] = items[i - 1];
    items[0] = n;
    index = 0;
    return true;
  }

  // Keep the selected item stable if another item expires first.
  bool expire(uint64_t now) {
    bool selected = false;
    for (unsigned i = count; i > 0; --i) {
      if (now < items[i - 1].expires) continue;
      if (index == i - 1) selected = true;
      if (index > i - 1) --index;
      remove(i - 1);
    }
    return selected;
  }

 private:
  Notice items[capacity]{};

  static int nibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
  }

  // Hex keeps the serial line ASCII. Accept printable ASCII and Japanese
  // ranges only, rejecting invalid UTF-8, controls and partial characters.
  static bool decode(char (&out)[28], const char* p, const char* end) {
    const size_t len = end - p;
    if (!len || len % 2 || len > 54) return false;
    for (size_t i = 0; i < len / 2; ++i) {
      int hi = nibble(*p++), lo = nibble(*p++);
      if (hi < 0 || lo < 0) return false;
      out[i] = static_cast<char>((hi << 4) | lo);
    }
    unsigned width = 0;
    const auto* bytes = reinterpret_cast<const uint8_t*>(out);
    for (size_t i = 0; i < len / 2;) {
      unsigned ch = bytes[i++];
      if (ch >= 32 && ch <= 126) {
        ++width;
      } else {
        if (ch < 0xe3 || ch > 0xef || i + 2 > len / 2 ||
            (bytes[i] & 0xc0) != 0x80 || (bytes[i+1] & 0xc0) != 0x80) return false;
        unsigned cp = ((ch & 15) << 12) | ((bytes[i] & 63) << 6) | (bytes[i+1] & 63);
        if (!((cp >= 0x3000 && cp <= 0x30ff) || (cp >= 0x4e00 && cp <= 0x9fff) ||
              (cp >= 0xff01 && cp <= 0xff5e))) return false;
        width += 2;
        i += 2;
      }
    }
    return width <= 18;
  }
};
