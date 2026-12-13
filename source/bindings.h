// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
enum { PRESS, HOLD, TOGGLE };
enum {
  ARM = 0,
  PARK = 1,
  ENTER = 10,
  PHONE = 12,
  MAP = 13,
  PAUSE = 14,
  MENU_END = 20,
  CUSTOM = 21,
  ACTIONS = 37,
  INPUTS = 175
};
enum { LOOK_L = 16, LOOK_R = 17, KEY_BASE = 256 };
typedef struct {
  int input, target, behavior, spot;
} Binding;
typedef struct {
  Binding row[ACTIONS];
} Bindings;
typedef struct {
  bool down[INPUTS];
} Controls;
typedef struct {
  bool ready, prior, latch;
  uint64_t until;
  unsigned queued;
} Edge;
typedef struct {
  Edge edges[ACTIONS];
  bool muted;
} Engine;
typedef struct {
  uint16_t buttons;
  int look;
  bool keys[256];
  bool disarm;
} Output;
static const char *const titles[CUSTOM] = {
    "Driving toggle", "Handbrake",    "Horn",
    "Camera",         "Look behind",  "Look left",
    "Look right",     "Radio left",   "Radio right",
    "Headlights",     "Enter / exit", "Interact",
    "Phone",          "Map / view",   "Pause",
    "Menu up",        "Menu down",    "Menu left",
    "Menu right",     "Confirm",      "Back"};
static const char *const targets[] = {
    "Unassigned",  "A",         "B",         "X",          "Y",
    "View",        "Guide",     "Menu",      "LS click",   "RS click",
    "LB",          "RB",        "D-pad up",  "D-pad down", "D-pad left",
    "D-pad right", "Look left", "Look right"};
static Binding standard(int i) {
  static const int out[CUSTOM] = {
      0,  1, 8, 5,  9,  LOOK_L, LOOK_R, 14, 15, KEY_BASE + 'H', 4, 15,
      12, 5, 7, 12, 13, 14,     15,     1,  2};
  return (Binding){0, i < CUSTOM ? out[i] : 0,
                   i == PARK || i == 2 || (i >= 4 && i <= 6) ? HOLD : PRESS, 0};
}
static bool game_key(int k) {
  return (k >= 'A' && k <= 'Z') || (k >= '0' && k <= '9') ||
         (k >= 96 && k <= 105) || (k >= 37 && k <= 40) || k == 32 || k == 13 ||
         k == 8 || k == 9 || k == 27 || k == 16 || k == 17 ||
         (k >= 112 && k <= 123);
}
static bool valid_map(int i, Binding b) {
  return b.input >= 0 && b.input < INPUTS && b.behavior >= 0 &&
         b.behavior <= TOGGLE && b.spot >= 0 && b.spot <= 16 &&
         (i == ARM ? b.target == 0
                   : ((b.target >= 0 && b.target <= LOOK_R && b.target != 6) ||
                      (b.target >= KEY_BASE && game_key(b.target - KEY_BASE))));
}
static int conflict(const Bindings *m, int row, int input) {
  if (input)
    for (int i = 0; i < ACTIONS; i++)
      if (i != row && m->row[i].input == input)
        return i;
  return -1;
}
static bool rising(Edge *e, bool down) {
  if (!down)
    e->ready = true;
  bool press = e->ready && down && !e->prior;
  e->prior = down;
  return press;
}
static bool trigger_action(Edge *e, Binding b, bool down, uint64_t t) {
  bool hit = rising(e, down);
  if (hit) {
    if (b.behavior == TOGGLE)
      e->latch = !e->latch;
    if (b.behavior == PRESS) {
      if (e->until && t < e->until + 45000) {
        if (e->queued < 2)
          e->queued++;
      } else {
        e->until = t + 85000;
        e->queued = 0;
      }
    }
  }
  if (b.behavior == PRESS && e->queued && t >= e->until + 45000) {
    e->queued--;
    e->until = t + 85000;
  }
  return b.behavior == TOGGLE  ? e->latch
         : b.behavior == PRESS ? t < e->until
                               : e->ready && down;
}
static Output evaluate(Engine *e, const Bindings *m, const Controls *in,
                       bool driving, bool ready, uint64_t t) {
  Output out = {0};
  bool left = false, right = false;
  for (int i = 1; i < ACTIONS; i++) {
    Binding b = m->row[i];
    Edge *edge = &e->edges[i];
    bool outside = i == ENTER || (i >= PHONE && i <= MENU_END) ||
                   b.target == 4 || b.target == 7;
    if (!ready || (!driving && !outside) || !b.input || !b.target) {
      *edge = (Edge){0};
      continue;
    }
    bool held = in->down[b.input];
    bool was = edge->prior;
    if (i == ENTER || i == PAUSE || i == PHONE || i == MAP || b.target == 4 ||
        b.target == 7)
      b.behavior = PRESS;
    bool firing = trigger_action(edge, b, held, t);
    if (i == ENTER || i == PAUSE || i == PHONE || i == MAP || b.target == 4 ||
        b.target == 7)
      edge->queued = 0;
    if (!firing)
      continue;
    if ((i == ENTER || i == PAUSE || i == PHONE || i == MAP || b.target == 4 ||
         b.target == 7) &&
        !was && held)
      out.disarm = true;
    if (b.target >= KEY_BASE)
      out.keys[b.target - KEY_BASE] = true;
    else if (b.target == LOOK_L)
      left = true;
    else if (b.target == LOOK_R)
      right = true;
    else
      out.buttons |= (uint16_t)(1u << (b.target - 1));
  }
  out.look = (int)right - (int)left;
  return out;
}
#ifdef _WIN32
static void read_maps(Bindings *m, const wchar_t *name) {
  memset(m, 0, sizeof *m);
  for (int i = 0; i < ACTIONS; i++) {
    wchar_t k[32], data[80];
    swprintf(k, 32, L"action%d", i);
    Binding b = standard(i);
    if (GetPrivateProfileStringW(L"bindings", k, L"", data, 80, name)) {
      if (swscanf(data, L"%d,%d,%d,%d", &b.input, &b.target, &b.behavior,
                  &b.spot) != 4 ||
          !valid_map(i, b))
        b = standard(i);
    } else if (i == PARK) {
      int old =
          GetPrivateProfileIntW(L"steering", L"handbrake_button", 0, name);
      if (old > 0 && old <= 128)
        b.input = old;
    }
    if (conflict(m, i, b.input) >= 0)
      b.input = 0;
    m->row[i] = b;
  }
}
#endif
static inline int new_input(const Controls *now, const Controls *old) {
  int found = 0;
  for (int i = 1; i < INPUTS; i++)
    if (now->down[i] && !old->down[i]) {
      if (found)
        return -1;
      found = i;
    }
  return found;
}
static Controls decode_controls(const unsigned char *buttons,
                                const uint32_t *pov, const int *axes) {
  Controls c = {0};
  for (int i = 0; i < 128; i++)
    c.down[1 + i] = (buttons[i] & 128) != 0;
  for (int p = 0; p < 4; p++) {
    unsigned angle = pov[p];
    if (angle < 36000)
      c.down[129 + p * 8 + ((angle + 2250) / 4500) % 8] = true;
  }

  for (int i = 0; i < 7; i++) {
    c.down[161 + 2 * i] = axes[i] < 11000;
    c.down[162 + 2 * i] = axes[i] > 54535;
  }
  return c;
}
static inline void axis_hysteresis(Controls *r, const Controls *previous,
                                   const int *axes) {
  for (int i = 0; i < 7; i++) {
    int n = 161 + i * 2;
    if (previous->down[n] && axes[i] < 15000)
      r->down[n] = true;
    if (previous->down[n + 1] && axes[i] > 50535)
      r->down[n + 1] = true;
  }
}
#ifdef _WIN32
static Controls controls(const DIJOYSTATE2 *a, const Controls *previous) {
  const int axes[] = {a->lY,  a->lZ,           a->lRx,         a->lRy,
                      a->lRz, a->rglSlider[0], a->rglSlider[1]};
  uint32_t pov[4];
  memcpy(pov, a->rgdwPOV, sizeof pov);
  Controls r = decode_controls(a->rgbButtons, pov, axes);
  if (previous)
    axis_hysteresis(&r, previous, axes);
  return r;
}
#endif
