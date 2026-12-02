long fib(long n) { if (n < 2) return n; return fib(n-1) + fib(n-2); }
long abs2(long x) { return x < 0 ? -x : x; }
long sum(long *a, long n) { long s=0; for (long i=0;i<n;i++) s += a[i]; return s; }
int vsum(int *a, int n) { int s=0; for (int i=0;i<n;i++) s += a[i]; return s; }
