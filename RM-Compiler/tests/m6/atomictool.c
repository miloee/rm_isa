/* M6：C11 atomics（llc 展开为 libatomic 风格调用）——load/store/fetch_add/cmpxchg */
extern void puts(const char *s);
extern void print_str(const char *s);
extern void print_int(long v);

int counter;
long big;

int main(void) {
  int expected, i, ok = 0;
  counter = 10;
  __atomic_thread_fence(__ATOMIC_SEQ_CST);
  __atomic_fetch_add(&counter, 5, __ATOMIC_SEQ_CST);
  __atomic_signal_fence(__ATOMIC_ACQUIRE);
  print_str("counter="); print_int(counter); puts("");
  big = 100;
  __atomic_fetch_add(&big, 23, __ATOMIC_SEQ_CST);
  print_str("big="); print_int(big); puts("");
  expected = 15;
  if (__atomic_compare_exchange_n(&counter, &expected, 99, 0,
                                  __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
    ok |= 1;
  expected = 1;
  if (!__atomic_compare_exchange_n(&counter, &expected, 7, 0,
                                   __ATOMIC_SEQ_CST, __ATOMIC_SEQ_CST))
    ok |= 2;
  print_str("counter="); print_int(counter);
  print_str(" expected="); print_int(expected);
  print_str(" ok="); print_int(ok); puts("");
  __atomic_store_n(&counter, 77, __ATOMIC_SEQ_CST);
  print_str("stored="); print_int(__atomic_load_n(&counter, __ATOMIC_SEQ_CST)); puts("");
  {
    unsigned long bits = 0x0f0fUL;
    __atomic_fetch_or(&bits, 0xf0f0UL, __ATOMIC_SEQ_CST);
    __atomic_fetch_and(&bits, 0x00ffUL, __ATOMIC_SEQ_CST);
    __atomic_fetch_xor(&bits, 0x0f00UL, __ATOMIC_SEQ_CST);
    __atomic_exchange_n(&bits, 0x1234UL, __ATOMIC_SEQ_CST);
    print_str("bits="); print_int((long)bits); puts("");
  }
  return 0;
}
