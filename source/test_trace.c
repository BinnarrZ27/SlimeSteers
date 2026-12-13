// Standalone deterministic replay of the monitor's crossing recorder.
#include <assert.h>
#include <stdatomic.h>
#include <stdint.h>
#include <stdio.h>
#include <stdarg.h>
static unsigned rows;
static void logline(const char *fmt, ...) {
  va_list args;
  va_start(args,fmt);
  vprintf(fmt,args);
  va_end(args);
  putchar('\n');
  rows++;
}
#include "trace.h"
int main(void) {
  for(int i=-40;i<=100;i++) {
    uint64_t t=1000000+2000*i;
    enqueue((Probe){t,t+500,t+1500,i,i*50,i*50,i>0});
  }
  drain();
  assert(rows>=10 && rows<=16);
  unsigned checkpoint=rows;
  for(unsigned i=0;i<TRACE_CAPACITY+2;i++) enqueue((Probe){0});
  assert(atomic_load(&dropped)==2);
  drain();
  assert(rows==checkpoint+1);
  assert(atomic_load(&written)==atomic_load(&consumed));
  puts("PASS trace pairing, bounded reports and queue wrap");
}
