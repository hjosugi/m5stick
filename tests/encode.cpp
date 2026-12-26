#include <cstdio>
#include "../examples/WristClock/Voice.h"

// Pipe signed 16-bit native-endian mono PCM through the firmware codec.
int main() {
  using V = VoiceEncoder;
  V encoder;
  int16_t samples[V::samples];
  uint8_t data[V::bytes];
  unsigned frames = 0;
  puts("WC REC");
  while (frames < V::limit && fread(samples, sizeof samples, 1, stdin) == 1) {
    encoder.encode(samples, data);
    printf("D %u %u\n", frames++, unsigned(V::crc(data)));
    if (fwrite(data, sizeof data, 1, stdout) != 1) return 1;
  }
  printf("WC END %u\n", frames);
}
