// SPDX-License-Identifier: GPL-3.0-or-later
#include "bindings.h"
#include "core.h"
#include "pad.h"
#include <assert.h>
#include <limits.h>
static int axes[4], btn[15], fail = -1;
static bool SDLCALL axis(SDL_Joystick *pad, int i, Sint16 v) {
  (void)pad;
  assert(i >= 0 && i < 4);
  axes[i] = v;
  return true;
}
static bool SDLCALL button(SDL_Joystick *pad, int i, bool v) {
  (void)pad;
  assert(i >= 0 && i < 15);
  btn[i] = v;
  return i != fail;
}
int main(void) {
  for (int id = 1; id < INPUTS; id++) {
    unsigned char buttons[128] = {0};
    uint32_t pov[4] = {UINT32_MAX, UINT32_MAX, UINT32_MAX, UINT32_MAX};
    int axesRaw[7] = {32768, 32768, 32768, 32768, 32768, 32768, 32768};
    if (id <= 128)
      buttons[id - 1] = 128;
    else if (id <= 160)
      pov[(id - 129) / 8] = (id - 129) % 8 * 4500;
    else
      axesRaw[(id - 161) / 2] = id % 2 ? 0 : 65535;
    Controls test = decode_controls(buttons, pov, axesRaw);
    for (int j = 0; j < INPUTS; j++)
      assert(test.down[j] == (id == j));
  }
  Bindings m = {0};
  Engine e = {0};
  Controls in = {0};
  for (int i = 0; i < ACTIONS; i++) {
    m.row[i] = standard(i);
    assert(valid_map(i, m.row[i]));
  }
  assert(!valid_map(1, (Binding){1, INT_MIN, HOLD, 0}));
  assert(!valid_map(1, (Binding){175, 1, HOLD, 0}));
  for (int j = 1; j < INPUTS; j++) {
    m.row[1].input = j;
    assert(conflict(&m, 2, j) == 1);
    in.down[j] = true;
    assert(!evaluate(&e, &m, &in, true, true, 1).buttons);
    in.down[j] = false;
    evaluate(&e, &m, &in, true, true, 2);
    in.down[j] = true;
    assert(evaluate(&e, &m, &in, true, true, 3).buttons == 1);
    assert(!evaluate(&e, &m, &in, false, false, 4).buttons);
    in.down[j] = false;
  }
  m.row[2] = (Binding){2, KEY_BASE + 'H', TOGGLE, 2};
  m.row[3] = (Binding){3, 5, PRESS, 3};
  m.row[5].input = 5;
  m.row[6].input = 6;
  m.row[CUSTOM] = (Binding){7, 4, PRESS, 7};
  evaluate(&e, &m, &in, true, true, 5);
  in.down[2] = in.down[3] = in.down[5] = true;
  Output o = evaluate(&e, &m, &in, true, true, 6);
  assert(o.keys['H'] && o.buttons == 16 && o.look == -1);
  in.down[2] = in.down[3] = false;
  in.down[6] = true;
  o = evaluate(&e, &m, &in, true, true, 85006);
  assert(o.keys['H'] && !o.buttons && !o.look);
  in.down[2] = true;
  assert(!evaluate(&e, &m, &in, true, true, 85007).keys['H']);
  in.down[7] = true;
  o = evaluate(&e, &m, &in, true, true, 85008);
  assert(o.disarm);
  o = evaluate(&e, &m, &in, false, true, 85008);
  assert(!o.look && o.buttons == 8 && !o.disarm);
  o = evaluate(&e, &m, &in, false, false, 85009);
  assert(!o.buttons && !o.keys['H']);
  e = (Engine){0};
  o = evaluate(&e, &m, &in, true, true, 85010);
  assert(!o.buttons && !o.keys['H'] && !o.look);
  for (unsigned mask = 0; mask < 32768; mask++) {
    assert(send_state(NULL, pack((Values){-1, 1, 0}) | ((uint64_t)mask << 48),
                      1, axis, button));
    assert(axes[0] == -32767 && axes[1] == 32767 && axes[2] == -32768 &&
           axes[3] == 32767);
    for (int i = 0; i < 15; i++)
      assert(btn[i] == (int)(mask >> i & 1));
  }
  fail = 3;
  assert(!send_state(NULL, UINT64_MAX, -1, axis, button));
  assert(!axes[0] && !axes[1] && axes[2] == -32768 && axes[3] == -32768);
  for (int i = 0; i < 15; i++)
    assert(!btn[i]);
  Config c = {.gain = 1,
              .power = 1,
              .limit = 1,
              .cross = true,
              .micro = true,
              .anti = .07f,
              .gas_full = 1,
              .brake_full = 1,
              .gas_curve = 1,
              .brake_curve = 1};
  for (int strength = 1; strength <= 120; strength++)
    for (int width = 25; width <= 200; width += 25) {
      c.strength = strength;
      c.width = width;
      Gate g = {.established = -1};
      float last = 0;
      for (int i = 0; i <= 500; i++) {
        float x = steer((Values){.x = i * .00006f}, c, &g, 1 + i).x;
        assert(x >= last && x <= 1);
        last = x;
      }
      assert(steer((Values){0}, c, &g, 520).x == 0);
    }
  puts("PASS binding states, 174 input IDs, 32768 simulated button masks, "
       "release, crossing curves");
}
