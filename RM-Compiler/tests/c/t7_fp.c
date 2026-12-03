double f(double a, double b){ return a*b + a/b; }
int main(void){ return ((int)f(1.5, 2.25)) & 0x7f; }
