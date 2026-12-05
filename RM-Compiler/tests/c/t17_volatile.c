#include <stdint.h>

/* Volatile load/store regression (H2). A volatile variable is written by a
 * helper and read multiple times; the compiler must not CSE or sink the
 * accesses. Result must match native gcc for -O0/-O1/-O2/-O3/-Os. */
volatile uint8_t v8;
volatile uint16_t v16;
volatile uint32_t v32;

static void bump(uint8_t a, uint16_t b, uint32_t c) {
  v8 = (uint8_t)(v8 + a);
  v16 = (uint16_t)(v16 + b);
  v32 = v32 + c;
}

int main(void) {
  v8 = 3; v16 = 100; v32 = 1000;
  bump(7, 33, 250);
  uint8_t a = v8;
  uint16_t b = v16;
  uint32_t c = v32;
  bump(1, 2, 3);
  a = (uint8_t)(a + v8);
  b = (uint16_t)(b + v16);
  c = c + v32;
  return (int)((a ^ (uint8_t)b) + (uint8_t)c) & 0x7f;
}
