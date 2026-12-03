int g[8];
int main(void){
  for (int i = 0; i < 8; i++) g[i] = i*i;
  int s = 0;
  for (int i = 0; i < 8; i++) s += g[i];
  return s & 0x7f;
}
