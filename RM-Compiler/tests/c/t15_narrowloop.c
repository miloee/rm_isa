#include <stdint.h>
volatile uint8_t in[16] = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16};
int main(void) {
  uint8_t acc8 = 0;
  int16_t acc16 = 0;
  for (int i = 0; i < 16; i++) {
    uint8_t v = in[i];
    acc8 = (uint8_t)(acc8 + v);
    acc16 = (int16_t)(acc16 + (int16_t)v - 3);
  }
  return (int)acc8 * 31 + (int)acc16;
}
