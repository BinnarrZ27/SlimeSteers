// SPDX-License-Identifier: GPL-3.0-or-later
#include <stdbool.h>
// SDL is the sole producer. The monitor drains this bounded queue off-thread.
// Each readback is paired with the preceding successful update, since SDL
// commits virtual axes after the virtual device callback returns.
typedef struct {
  uint64_t sampled, sent, observed;
  int raw, requested, actual;
  bool assist;
} Probe;
#define SLIME_PROBE
#include "timing.h"
#define TRACE_CAPACITY 2048
static Probe samples[TRACE_CAPACITY];
static atomic_uint written, consumed, dropped;
static void enqueue(Probe p) {
  unsigned end = atomic_load(&written);
  if (end - atomic_load(&consumed) >= TRACE_CAPACITY) {
    atomic_fetch_add(&dropped, 1);
    return;
  }
  samples[end % TRACE_CAPACITY] = p;
  atomic_store(&written, end + 1);
}
static void report(Probe p, int event) {
  logline("Cross %d | sample %llu us | raw delta %d | sent %.3f%% after %llu "
          "us | SDL %.3f%% next poll +%llu us | assist %d",
          event, (unsigned long long)p.sampled, p.raw,
          p.requested * 100. / 32767, (unsigned long long)(p.sent - p.sampled),
          p.actual * 100. / 32767, (unsigned long long)(p.observed - p.sent),
          p.assist);
}
static void drain(void) {
  static Probe last, prior;
  static int side, count;
  static uint64_t start, next, last_event;
  unsigned pos = atomic_load(&consumed), end = atomic_load(&written);
  while (pos != end) {
    Probe p = samples[pos++ % TRACE_CAPACITY];
    record_pair(&statsWindow, p);
    if (!p.sampled || p.sampled - last.sampled > 50000) {
      side = 0;
      start = 0;
      prior = (Probe){0};
    }
    if (!p.sampled) {
      last = p;
      continue;
    }
    int sign = (p.raw > 0) - (p.raw < 0);
    if (side && sign && sign != side && count < 24 &&
        p.sent - last_event > 300000) {
      ++count;
      last_event = start = p.sent;
      if (prior.sampled && prior.sampled != last.sampled)
        report(prior, count);
      if (last.sampled)
        report(last, count);
      next = start;
    }
    if (start && p.sent >= next && p.sent - start <= 130000) {
      report(p, count);
      next = p.sent + 10000;
    }
    if (sign && side != sign)
      side = 0;
    if (p.raw > 15 || p.raw < -15)
      side = sign;
    if (last.sampled != p.sampled)
      prior = last;
    last = p;
  }
  atomic_store(&consumed, pos);
  unsigned skipped = atomic_exchange(&dropped, 0);
  statsWindow.stats.lost += skipped;
  if (skipped)
    logline("Trace skipped %u samples", skipped);
}
