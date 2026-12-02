// RM 最小 libc：仅内存/字符串/堆。printf/puts/scanf 在 printf.s（汇编）。
#define NULL ((void*)0)
typedef unsigned long size_t;

char _out[8192];
long _outlen = 0;

void *memcpy(void *d, const void *s, size_t n) { char *dd = (char*)d; const char *ss = (const char*)s; while (n--) *dd++ = *ss++; return d; }
void *memset(void *d, int c, size_t n) { char *dd = (char*)d; while (n--) *dd++ = (char)c; return d; }
int memcmp(const void *a, const void *b, size_t n) { const unsigned char *x=(const unsigned char*)a,*y=(const unsigned char*)b; while(n--){ if(*x!=*y) return *x-*y; x++; y++; } return 0; }
size_t strlen(const char *s) { const char *p = s; while (*p) p++; return (size_t)(p - s); }
int strcmp(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return (unsigned char)*a - (unsigned char)*b; }
char *strcpy(char *d, const char *s) { char *p = d; while ((*p++ = *s++)) { } return d; }
char *strncpy(char *d, const char *s, size_t n) { char *p = d; while (n-- && (*p++ = *s++)) { } return d; }

static char _heap[65536];
static size_t _heapUsed = 0;
void *malloc(size_t n) { size_t a = (n + 7) & ~(size_t)7; if (_heapUsed + a > sizeof(_heap)) return NULL; void *p = &_heap[_heapUsed]; _heapUsed += a; return p; }
void free(void *p) { (void)p; }

// 计时类：原型返回 0（不测量真实时间）
struct tms { long a, b, c, d; };
long times(struct tms *t) { if (t) { t->a = 0; t->b = 0; t->c = 0; t->d = 0; } return 0; }
long clock(void) { return 0; }
long time(long *t) { if (t) *t = 0; return 0; }
void exit(int code) { (void)code; for (;;) { } }
