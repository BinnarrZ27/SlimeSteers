// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
typedef struct {
  int x, g, b;
} Raw;
typedef struct {
  int center, gr, ge, br, be;
} Cal;
typedef struct {
  float gain, power, dead, limit, gas, brake, gd, bd, ms;
  bool guard;
  float gas_full, brake_full, gas_curve, brake_curve, lift, anti;
  bool micro, cross;
  int strength, width, center_gain, corner_gain;
  bool precision;
} Config;
typedef struct {
  float x, g, b;
} Values;
typedef struct {
  bool intent, ready;
  uint64_t since, gesture, previous;
  Values last;
  int established, assisted;
  uint64_t at_center;
} Gate;
typedef struct {
  Cal candidate;
  int stage;
  uint64_t deadline;
} Wizard;
static int delta(int a, int b) { return a > b ? a - b : b - a; }
static bool range(int x) { return x >= 0 && x <= 65535; }
static bool valid(Cal a) {
  return a.center >= 24576 && a.center <= 40960 && range(a.gr) && range(a.ge) &&
         range(a.br) && range(a.be) && delta(a.ge, a.gr) >= 2048 &&
         delta(a.be, a.br) >= 2048;
}
static uint32_t checksum(Cal a) {
  uint32_t h = 2166136261u;
  int values[] = {a.center, a.gr, a.ge, a.br, a.be};
  for (int i = 0; i < 5; i++)
    h = (h ^ (uint32_t)values[i]) * 16777619u;
  return h;
}
static bool encode(FILE *f, Cal a) {
  return valid(a) &&
         fprintf(f, "MOZA4 346E0002 346E0003 3 4 %d %d %d %d %d %08x\n",
                 a.center, a.gr, a.ge, a.br, a.be, checksum(a)) > 0;
}
static bool decode(FILE *f, Cal *out) {
  Cal a;
  unsigned hash;
  char extra;
  if (fscanf(f, "MOZA4 346E0002 346E0003 3 4 %6d %6d %6d %6d %6d %8x %c",
             &a.center, &a.gr, &a.ge, &a.br, &a.be, &hash, &extra) != 6 ||
      !valid(a) || hash != checksum(a))
    return false;
  *out = a;
  return true;
}
// A held chord starts the wizard. Subsequent rising edges advance it.
// Failed steps never mutate live calibration. Endpoints may run backwards.
static int capture(Wizard *w, Raw r, uint64_t now) {
  if (!range(r.x) || !range(r.g) || !range(r.b))
    return -1;
  Cal *c = &w->candidate;
  switch (w->stage) {
  case 0:
    if (delta(r.x, 32768) > 8192)
      return -1;
    *c = (Cal){r.x, r.g, r.g, r.b, r.b};
    break;
  case 1:
    if (delta(r.g, c->gr) < 2048 || delta(r.b, c->br) > 900)
      return -1;
    c->ge = r.g;
    break;
  case 2:
    if (delta(r.b, c->br) < 2048 || delta(r.g, c->gr) > 900)
      return -1;
    c->be = r.b;
    break;
  case 3:
    if (!valid(*c) || delta(r.x, c->center) > 1200 || delta(r.g, c->gr) > 900 ||
        delta(r.b, c->br) > 900)
      return -1;
    break;
  default:
    return -1;
  }
  w->deadline = now + 60000000;
  return ++w->stage;
}
static float unit(float x) { return x < 0 ? 0 : x > 1 ? 1 : x; }
static float zone(float x, float d) { return unit((x - d) / (1.f - d)); }
static Values rawvalues(Raw r, Cal a) {
  float x =
      (r.x - a.center) / (float)(r.x >= a.center ? 65535 - a.center : a.center);
  return (Values){x, unit((r.g - a.gr) / (float)(a.ge - a.gr)),
                  unit((r.b - a.br) / (float)(a.be - a.br))};
}
static float pedal(float x, float d, float end, float exponent, float gain) {
  if (end <= d)
    end = 1;
  float y = unit((x - d) / (end - d));
  if (exponent > 0 && exponent != 1.f)
    y = powf(y, exponent);
  return unit(y * gain);
}
// A direction is established after 0.25% of one-sided command travel.
// A deliberate stop at exact center clears the previous direction.
static bool reversed_side(Gate *s, float x, uint64_t us) {
  if (x == 0) {
    if (!s->at_center)
      s->at_center = us;
    if (us - s->at_center >= 150000)
      s->established = 0;
    s->assisted = 0;
    return false;
  }
  s->at_center = 0;
  int sign = x > 0 ? 1 : -1;
  if (s->established && sign != s->established) {
    s->assisted = sign;
    s->established = 0;
  }
  if (fabsf(x) >= .0025f)
    s->established = sign;
  if (fabsf(x) >= .025f || sign != s->assisted)
    s->assisted = 0;
  return s->assisted != 0;
}
static Values steer(Values u, Config c, Gate *s, uint64_t us) {
  float x = zone(fabsf(u.x), c.dead);
  if (c.power != 1.f)
    x = powf(x, c.power);
  x = unit(x * fabsf(c.gain));
  // Keep both ends fixed. Center gain fades out before full lock.
  if (c.precision) {
    float a = (c.center_gain ? c.center_gain : 100) * .01f - 1.f;
    float b = (c.corner_gain ? c.corner_gain : 100) * .01f - 1.f;
    float q = 1 - x;
    x = unit(x + x * q * (a * q * q + 2.f * b * x * x));
  }
  float extra = 0;
  // Continuous, monotone boost on the new side only. At 360 degrees
  // it rejoins the regular curve with matching slope at 4.5 degrees.
  if (s && c.cross && reversed_side(s, copysignf(x, u.x), us)) {
    float remaining = 1.f - x / .025f;
    extra = (c.strength ? c.strength * .025f : 2.5f) * x * remaining *
            remaining * remaining;
    if (!c.precision)
      x += extra;
    else
      extra *= .65f;
  }
  // No step at center. Ease in the lift across the first 8% of command.
  if (c.lift > 0)
    x += c.lift * (1 - x) * unit(x / .08f);
  // At 360 degrees the micro ramp spans 0.45 degrees instead of 1.8.
  // Both curves remain continuous and identical beyond the original ramp.
  if (c.anti > 0) {
    float ramp = c.micro ? (c.width ? c.width * .000025f : .0025f) : .01f;
    float t = unit(x / ramp);
    // Hermite blend over a longer interval with a soft shoulder.
    if (c.precision) {
      t = unit(x / (ramp * 2.f));
      t = t * (1 + t * (1 - t));
    }
    x += c.anti * (1 - x) * t;
  }
  // Never multiply anti-deadzone by the transient crossing gain.
  if (c.precision)
    x += extra * (1 - c.anti) * (1 - c.lift);
  x = copysignf(fminf(x, c.limit), u.x * c.gain);
  return (Values){x, pedal(u.g, c.gd, c.gas_full, c.gas_curve, c.gas),
                  pedal(u.b, c.bd, c.brake_full, c.brake_curve, c.brake)};
}
static Values shape(Values u, Config c) { return steer(u, c, NULL, 0); }
static bool neutral_input(Values u) {
  return fabsf(u.x) <= .035f && u.g <= .025f && u.b <= .025f;
}
static void suspend(Gate *s, bool forget) {
  bool prior = s->intent && !forget;
  *s = (Gate){.intent = prior};
}
static Values step(Gate *s, Config c, Values u, uint64_t us) {
  Values zero = {0};
  uint64_t dt = us - s->previous;
  if (s->previous && dt > 50000)
    suspend(s, false);
  s->previous = us;
  bool neutral = neutral_input(u);
  if (!s->ready) {
    if (!neutral) {
      s->since = 0;
      return zero;
    }
    if (!s->since)
      s->since = us;
    if (us - s->since < 250000)
      return zero;
    s->ready = true;
    if (!c.guard)
      s->intent = true;
    return zero;
  }
  if (!s->intent) {
    if (u.g >= .18f && u.b >= .18f && fabsf(u.x) < .05f) {
      if (!s->gesture)
        s->gesture = us;
      if (us - s->gesture >= 300000) {
        s->intent = true;
        suspend(s, false);
      }
    } else
      s->gesture = 0;
    return zero;
  }
  Values v = c.cross ? steer(u, c, s, us) : shape(u, c);
  if (c.ms > 0) {
    float a = -expm1f(-(float)dt / (1000.f * c.ms));
    // Never carry a previous direction across center.
    if (v.x * s->last.x > 0)
      v.x = s->last.x + a * (v.x - s->last.x);
    if (v.g > s->last.g)
      v.g = s->last.g + a * (v.g - s->last.g);
    if (v.b > s->last.b)
      v.b = s->last.b + a * (v.b - s->last.b);
  }
  s->last = v;
  return v;
}
static int16_t trigger(float n) {
  return (int16_t)(lroundf(unit(n) * 65535.f) - 32768);
}
static uint64_t pack(Values v) {
  return (uint16_t)(int16_t)lroundf(v.x * 32767.f) |
         ((uint64_t)(uint16_t)trigger(v.b) << 16) |
         ((uint64_t)(uint16_t)trigger(v.g) << 32);
}
#define NEUTRAL UINT64_C(0x800080000000)
static bool fresh(uint64_t stamp, uint64_t now) {
  return stamp && now - stamp <= 50000;
}

// Reset when disabled. A held button can never be carried across a transition.
static inline bool brake_button(bool *released, bool live, bool pressed) {
  if (!live) {
    *released = false;
    return false;
  }
  if (!pressed)
    *released = true;
  return *released && pressed;
}
static unsigned wait_us(unsigned target, uint64_t spent, bool events) {
  unsigned period = target * 1000u;
  // Keep a bounded minimum wait when a poll overruns its deadline.
  (void)events; unsigned floor=500;
  return spent >= period - floor ? floor : period - (unsigned)spent;
}
