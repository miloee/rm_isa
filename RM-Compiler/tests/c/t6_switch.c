int main(void){
  int s = 0;
  for (int i = 0; i < 12; i++) {
    switch (i % 5) {
      case 0: s += 1; break;
      case 1: s += 3; break;
      case 2: s += 5; break;
      default: s += 7; break;
    }
  }
  return s & 0x7f;
}
