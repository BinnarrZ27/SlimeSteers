// SPDX-License-Identifier: GPL-3.0-or-later
#include <assert.h>
#include <stdatomic.h>
#include "core.h"
#include "pad.h"
static void logline(const char *fmt, ...) { (void)fmt; }
#include "trace.h"
static int pending_axis;
static bool SDLCALL fake_axis(SDL_Joystick *j, int i, Sint16 v) {
  (void)j;
  if (i == 0)
    pending_axis = v;
  return true;
}
static bool SDLCALL fake_button(SDL_Joystick *j, int i, bool b) {
  (void)j;
  (void)i;
  (void)b;
  return true;
}
static Config street = {.gain = 5,
                        .power = 1,
                        .limit = 1,
                        .gas = 1,
                        .brake = 1,
                        .gas_curve = 1,
                        .brake_curve = 1,
                        .gas_full = 1,
                        .brake_full = 1,
                        .anti = .07f,
                        .cross = true,
                        .micro = true,
                        .precision = true,
                        .strength = 80,
                        .width = 100,
                        .center_gain = 85,
                        .corner_gain = 102};
static Gate g;
static uint64_t clockUs = 20000;
static int move(float degrees) {
  Raw r = {32768 + (int)lroundf(degrees * 32768 / 450.f), 0, 0};
  Values u = rawvalues(r, (Cal){32768, 0, 65535, 0, 65535});
  Values v = step(&g, street, u, clockUs += 2000);
  int expected = (int16_t)pack(v);
  assert(send_state(NULL, pack(v), 0, fake_axis, fake_button));
  assert(expected == pending_axis);
  if (!u.x)
    assert(expected == 0);
  else
    assert((expected > 0) == (degrees > 0) && expected);
  return expected;
}
int main(void) {
  g = (Gate){.ready = true, .intent = true};
  for (int i = 0; i < 500; i++)
    move(i % 2 ? 45 : -45);
  puts("PASS rapid reversals");
  for (int i = -24; i <= 24; i++)
    move(i * 450.f / 32768);
  puts("PASS small corrections including one encoder count either side");
  int start = move(25);
  for (int i = 0; i < 500; i++)
    assert(move(25) == start);
  puts("PASS fixed angle for 1 s, no continued output change");
  assert(move(0) == 0);
  for (int i = 0; i < 100; i++)
    assert(!move(0));
  puts("PASS quick return to zero on first centered sample");
  int last = 0;
  for (int i = 0; i <= 1500; i++) {
    int v = move(i * .04f);
    assert(v >= last);
    last = v;
  }
  puts("PASS gradual 3 s turn");
  move(-20);
  move(0);
  move(15);
  move(-.15f);
  move(.12f);
  move(0);
  puts("PASS sudden countersteer through and across center");
  move(-8);
  move(0);
  for (int i = 1; i <= 6; i++) {
    int v = move(.1f * i);
    printf("Street crossing +%.2f requested degrees, output %.3f%%\n", i * .1,
           v * 100. / 32767);
  }
  assert(wait_us(2, 2100, 0) == 500 && wait_us(2, 100, 0) == 1900);
  assert(wait_us(1, 800, 0) == 500 && wait_us(1, 50, 0) == 950);
  // Synthetic timestamps, one delayed confirmation, a duplicate submission
  // and a single deliberate readback discrepancy.
  for (unsigned i = 1; i <= 100; i++) {
    uint64_t t = i * 2000;
    enqueue((Probe){t, t + 10 * i, t + 10 * i + (i == 50 ? 8000 : 1000), 0, 123,
                    i == 50 ? 124 : 123, 0});
    enqueue((Probe){t, t + 1200, t + 1800, 0, 123, 123, 0});
  }
  drain();
  Timing m = finish_window(&statsWindow);
  assert(m.pairs == 200 && m.count == 100 && m.mismatch == 1 && m.avg == 505 &&
         m.p95 == 950 && m.max == 1000 && m.next == 8000 && m.gap == 2000);
  assert(!finish_window(&statsWindow).count);
  puts("PASS deduplicated timing, separate confirmation interval, mismatch, "
       "p95, reset and scheduler");
}
