int main(void){
  int a = 7, b = 3;
  int c = a*b + a/b - (a%b);
  return c & 0x7f;
}
