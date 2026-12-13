// SPDX-License-Identifier: GPL-3.0-or-later
// One writer (the log worker). No allocation, sorting or I/O on input threads.
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
typedef struct {
  unsigned avg, p95, max, gap, next, mismatch, count, pairs, lost;
} Timing;
typedef struct {
  unsigned times[4096];
  uint64_t total, previous;
  Timing stats;
} Window;
#ifdef SLIME_PROBE
static int compare_us(const void *a, const void *b) {
  unsigned x = *(const unsigned *)a, y = *(const unsigned *)b;
  return (x > y) - (x < y);
}
static void record_pair(Window *w, Probe p) {
  if (!p.sampled || p.sent < p.sampled || p.observed < p.sent)
    return;
  w->stats.pairs++;
  if (p.actual != p.requested)
    w->stats.mismatch++;
  uint64_t next = p.observed - p.sent;
  if (next > w->stats.next)
    w->stats.next = (unsigned)(next > UINT32_MAX ? UINT32_MAX : next);
  if (p.sampled <= w->previous)
    return; // first write of each sampled state
  if (w->previous && p.sampled - w->previous < 1000000 &&
      p.sampled - w->previous > w->stats.gap)
    w->stats.gap = (unsigned)(p.sampled - w->previous);
  w->previous = p.sampled;
  if (w->stats.count >= 4096) {
    w->stats.lost++;
    return;
  }
  unsigned age = (unsigned)(p.sent - p.sampled);
  w->times[w->stats.count++] = age;
  w->total += age;
  if (age > w->stats.max)
    w->stats.max = age;
}
static Timing finish_window(Window *w) {
  Timing result = w->stats;
  unsigned n = result.count;
  if (n) {
    qsort(w->times, n, sizeof(unsigned), compare_us);
    result.avg = (unsigned)((w->total + n / 2) / n);
    result.p95 = w->times[(n * 95 + 99) / 100 - 1];
  }
  w->stats = (Timing){0};
  w->total = 0;
  return result;
}
static Window statsWindow;
#endif
