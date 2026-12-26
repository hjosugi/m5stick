#pragma once

#include <stddef.h>
#include <stdint.h>

// IMA ADPCM, high nibble first, continuous state for one utterance.
// 16 kHz mono uses 8 kB/s, leaving room for framing at 115200 baud.
class VoiceEncoder {
 public:
  static constexpr unsigned rate = 16000;
  static constexpr unsigned samples = 640;  // 40 ms
  static constexpr unsigned bytes = samples / 2;
  static constexpr unsigned limit = 10 * rate / samples;

  void encode(const int16_t* pcm, uint8_t* data) {
    for (unsigned i = 0; i < bytes; ++i) {
      const unsigned high = nibble(pcm[i * 2]);
      data[i] = (high << 4) | nibble(pcm[i * 2 + 1]);
    }
  }

  static uint16_t crc(const uint8_t* data) {
    uint16_t sum = 0xffff;
    for (unsigned i = 0; i < bytes; ++i) {
      sum ^= data[i] << 8;
      for (unsigned bit = 0; bit < 8; ++bit)
        sum = (sum << 1) ^ ((sum & 0x8000) ? 0x1021 : 0);
    }
    return sum;
  }

 private:
  int predictor = 0;
  int index = 0;

  unsigned nibble(int sample) {
    static constexpr int stepSize[] = {
      7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,
      66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,
      371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,
      1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,
      6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,
      20350,22385,24623,27086,29794,32767
    };
    static constexpr int adjust[] = {-1, -1, -1, -1, 2, 4, 6, 8};
    int step = stepSize[index];
    const bool negative = sample < predictor;
    int delta = negative ? predictor - sample : sample - predictor;
    unsigned code = 0;
    int change = step >> 3;
    for (unsigned bit = 4; bit; bit >>= 1, step >>= 1) {
      if (delta >= step) {
        delta -= step;
        change += step;
        code |= bit;
      }
    }
    predictor += negative ? -change : change;
    if (predictor > 32767) predictor = 32767;
    if (predictor < -32768) predictor = -32768;
    index += adjust[code];
    if (index > 88) index = 88;
    if (index < 0) index = 0;
    return code | (negative ? 8 : 0);
  }
};
