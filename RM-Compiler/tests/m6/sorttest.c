/* M6：qsort + strcmp + 函数指针回调 + puts 输出（libc-lite 差分） */
extern void qsort(void *base, unsigned long n, unsigned long sz,
                  int (*cmp)(const void *, const void *));
extern int strcmp(const char *a, const char *b);
extern void puts(const char *s);
extern void print_int(long v);
extern void print_str(const char *s);

static int cmp_str(const void *a, const void *b) {
  return strcmp(*(const char *const *)a, *(const char *const *)b);
}
static int cmp_ul(const void *a, const void *b) {
  unsigned long x = *(const unsigned long *)a;
  unsigned long y = *(const unsigned long *)b;
  return x < y ? -1 : (x > y ? 1 : 0);
}

static const char *words[] = {
  "pear", "apple", "zebra", "mango", "kiwi", "banana",
  "cherry", "apricot", "fig", "date"
};
static unsigned long nums[] = { 42, 7, 19, 3, 88, 1, 56, 23, 9, 100, 4, 77 };

int main(void) {
  unsigned long i;
  qsort((void *)words, sizeof(words) / sizeof(words[0]), sizeof(words[0]), cmp_str);
  for (i = 0; i < sizeof(words) / sizeof(words[0]); i++) puts(words[i]);
  qsort((void *)nums, sizeof(nums) / sizeof(nums[0]), sizeof(nums[0]), cmp_ul);
  print_str("nums:");
  for (i = 0; i < sizeof(nums) / sizeof(nums[0]); i++) { print_str(" "); print_int((long)nums[i]); }
  puts("");
  return 0;
}
