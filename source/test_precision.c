// SPDX-License-Identifier: GPL-3.0-or-later
#define main preview_main
#include "center.c"
#undef main
#include <assert.h>
int main(void) {
  for (int i = 0; i < N; i++)
    values[i] = fields[i].def;
  values[1] = 270;
  values[8] = 119;
  maps.row[0].input = 32;
  int cases = 0;
  for (int n = 0; n < 4; n++) {
    applypreset(n);
    assert(values[1] == 270 && values[8] == 119 && maps.row[0].input == 32);
    Config c = settings();
    assert(c.precision && c.cross && c.ms == 0);
    Gate a = {.established = -1}, b = {.established = 1};
    float last = 0;
    for (int i = 0; i <= 32768; i++) {
      float t = i / 32768.f;
      float y = steer((Values){.x = t}, c, &a, 1 + i).x;
      float z = steer((Values){.x = -t}, c, &b, 1 + i).x;
      assert(y == -z && y >= last && y <= 1);
      last = y;
    }
    assert(last == 1 && steer((Values){0}, c, &a, 40000).x == 0);
  }
  for (int center = 50; center <= 150; center += 25)
    for (int corner = 65; corner <= 135; corner += 35)
      for (int width = 25; width <= 200; width += 25)
        for (int strength = 1; strength <= 120; strength += 119)
          for (int high = 0; high <= 1; high++) {
            Config c = settings();
            c.gain = 1;
            c.center_gain = center;
            c.corner_gain = corner;
            c.width = width;
            c.strength = strength;
            c.anti = c.lift = high ? .25f : 0;
            Gate a = {.established = -1};
            float last = 0;
            for (int i = 0; i <= 8192; i++) {
              float y = steer((Values){.x = i / 8192.f}, c, &a, 1 + i).x;
              assert(y >= last && y <= 1);
              last = y;
            }
            assert(last == 1);
            cases++;
          }
  applypreset(0);
  Config street = settings();
  Config old = street;
  old.precision = false;
  old.anti = .07f;
  old.strength = 100;
  old.width = 100;
  for (int j = 1; j <= 4; j++) {
    Gate a = {.established = -1}, b = a;
    Values u = {.x = .1f * j / 450.f};
    printf("270 travel, crossing at %.1f deg | legacy %.3f%% | Street %.3f%%\n",
           j * .1, 100 * steer(u, old, &a, 10).x,
           100 * steer(u, street, &b, 10).x);
  }
  Edge e = {0};
  Binding k = {1, 1, PRESS, 0};
  assert(!trigger_action(&e, k, false, 1));
  assert(trigger_action(&e, k, true, 100));
  trigger_action(&e, k, false, 200);
  trigger_action(&e, k, true, 300);
  assert(!trigger_action(&e, k, false, 86000));
  assert(trigger_action(&e, k, false, 131000));
  assert(!trigger_action(&e, k, false, 220000));
  Controls axis = {0}, prev = {0};
  int a7[7] = {13000, 32768, 32768, 32768, 32768, 32768, 32768};
  prev.down[161] = true;
  axis_hysteresis(&axis, &prev, a7);
  assert(axis.down[161]);
  axis = (Controls){0};
  a7[0] = 16000;
  axis_hysteresis(&axis, &prev, a7);
  assert(!axis.down[161]);
  Controls first = {0}, second = {0};
  second.down[1] = second.down[2] = true;
  assert(new_input(&second, &first) == -1);
  second.down[2] = false;
  assert(new_input(&second, &first) == 1);
  printf("PASS %d curve combinations, presets, symmetry, center, preserved "
         "travel and input edges\n",
         cases);
  return 0;
}
