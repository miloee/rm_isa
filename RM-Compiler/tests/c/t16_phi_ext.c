#include <stdint.h>

/* Multi-predecessor PHI with mixed extension facts (M1/M2 regression).
 * Path A produces zero-extended 8-bit values, path B produces sign-extended
 * 16-bit values. The old meetFacts returned a narrow Zero fact and the old
 * replaceRegWith rewrote PHI operands without a dominance check, which
 * -verify-machineinstrs could catch. */
volatile uint8_t src8[8] = {0x01, 0x80, 0x7f, 0xff, 0x02, 0x81, 0x7e, 0xfe};
volatile uint16_t src16[8] = {0x0080, 0x80ff, 0x7f01, 0xffff,
                             0x0100, 0x8100, 0x7f7f, 0xff80};

int main(void) {
  int16_t acc = 0;
  for (int i = 0; i < 8; i++) {
    if (i & 1) {
      /* sign16 path */
      int16_t v = (int16_t)src16[i];
      acc = (int16_t)(acc + v);
    } else {
      /* zero8 path */
      uint8_t v = src8[i];
      acc = (int16_t)(acc + (int16_t)v);
    }
  }
  return (int)acc & 0x7f;
}
