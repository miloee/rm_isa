int scanf(const char *fmt, ...);
long t(void) { int n; scanf("%d", &n); return n; }
int t2(void) { int m = 7; int *p = &m; *p = 42; return m; }
