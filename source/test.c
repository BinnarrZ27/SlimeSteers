#include "core.h"
#include "pad.h"
#include <assert.h>
#include <stdlib.h>
static SDL_Joystick *joystick;
static bool with_button, btn;
static uint64_t output = NEUTRAL;
static void SDLCALL update(void *unused) {
  (void)unused;
  if (joystick)
    assert(send_state(joystick, output | ((uint64_t)btn << 48),0,
                      SDL_SetJoystickVirtualAxis,
                      with_button ? SDL_SetJoystickVirtualButton : NULL));
}
static uint64_t clockUs = 100;
static Config c = {.gas_full = 1,
                   .brake_full = 1,
                   .gas_curve = 1,
                   .brake_curve = 1,
                   .gain = 1,
                   .power = 1,
                   .limit = 1,
                   .gas = 1,
                   .brake = 1,
                   .guard = true};
static Values tick(Gate *g, Values v) {
  clockUs += 2000;
  return step(g, c, v, clockUs);
}
static void hold(Gate *g, Values v, int n) {
  for (int i = 0; i < n; i++)
    assert(pack(tick(g, v)) == NEUTRAL);
}
static void test_reversals(void) {
  Config mode = c;
  mode.gain = 2.5f;
  mode.micro = mode.cross = true;
  mode.anti = .07f;
  for (int inversion=0; inversion<2; inversion++) {
   for (int dir = -1; dir <= 1; dir += 2) {
    Gate s = {.ready=true, .intent=true};
    uint64_t t = 1000;
    for (int i=600; i>=0; --i) {
      Values input = {dir*i/32768.f,.2f,.3f};
      assert(pack(step(&s,mode,input,t+=2000)) == pack(shape(input,mode)));
    }
    float prev = 0;
    for (int i=1; i<=600; ++i) {
      Values input = {-dir*i/32768.f,.2f,.3f};
      Values baseline = shape(input, mode);
      Values v = step(&s,mode,input,t+=2000);
      assert(v.g==baseline.g && v.b==baseline.b && v.x*dir*mode.gain<0);
      assert(fabsf(v.x)>=prev);
      if(i==8) {
        assert(fabsf(v.x)>fabsf(baseline.x));
        printf("raw %d counts: %.3f%% to %.3f%%\n",-dir*i,100*baseline.x,100*v.x);
      }
      if(i>=328) assert(v.x==baseline.x);
      prev=fabsf(v.x);
    }
    // A crossing between samples must also engage.
    Values tiny = {dir*.0003f,0,0};
    assert(fabsf(step(&s,mode,tiny,t+=2000).x)>fabsf(shape(tiny,mode).x));
    assert(step(&s,mode,(Values){0},t+=2000).x==0);
    step(&s,mode,(Values){-dir*.01f,0,0},t+=2000);
    for(int i=0;i<85;i++) assert(step(&s,mode,(Values){0},t+=2000).x==0);
    assert(step(&s,mode,tiny,t+=2000).x==shape(tiny,mode).x);
    suspend(&s,false);
    assert(!s.assisted && !s.established && !s.ready);
    assert(pack(step(&s,mode,tiny,t+=2000))==NEUTRAL);
   }
   mode.gain = -mode.gain;
  }
  puts("PASS center crossings, between-sample reversals, rest and disarm");
}

int main(int argc, char **argv) {
  test_reversals();
  if (argc == 3) {
    Cal sample = {32757, 50, 64000, 65000, 10000};
    if (strcmp(argv[1], "write") == 0) {
      FILE *stream = fopen(argv[2], "wbx");
      assert(stream && encode(stream, sample) && fclose(stream) == 0);
      return 0;
    }
    assert(strcmp(argv[1], "read") == 0);
    FILE *stream = fopen(argv[2], "rb");
    Cal loaded = {0};
    assert(stream && decode(stream, &loaded) &&
           checksum(loaded) == checksum(sample));
    fclose(stream);
    puts("PASS calibration file from previous process");
    return 0;
  }

  Cal a = {0};
  Wizard w = {0};
  Raw rest = {32757, 50, 65000};
  assert(capture(&w, (Raw){100, 20, 20}, 0) < 0);
  assert(capture(&w, rest, 1) == 1);
  assert(capture(&w, rest, 2) < 0);
  assert(capture(&w, (Raw){32757, 64000, 50000}, 2) < 0);
  assert(capture(&w, (Raw){32757, 64000, 65000}, 2) == 2);
  assert(capture(&w, (Raw){32757, 50, 10000}, 3) == 3);
  assert(capture(&w, (Raw){32757, 50, 10000}, 4) < 0);
  assert(capture(&w, rest, 5) == 4);
  FILE *f = tmpfile();
  assert(f && encode(f, w.candidate));
  rewind(f);
  assert(decode(f, &a) && valid(a));
  rewind(f);
  fputc('X', f);
  rewind(f);
  assert(!decode(f, &a) && valid(a));
  fclose(f);
  f = tmpfile();
  fputs("MOZA4 346E0002 346E0003 3 4 32757 50 64000 65000 10000 0", f);
  rewind(f);
  assert(!decode(f, &a));
  fclose(f);
  assert(!valid((Cal){32768, 100, 110, 0, 65000}));
  Values z = rawvalues(rest, a),
         full = rawvalues((Raw){65535, 64000, 10000}, a);
  assert(full.x == 1 && full.g == 1 && full.b == 1 && pack(z) == NEUTRAL);
  assert(rawvalues((Raw){0, 0, 65535}, a).x == -1);
  assert(fresh(100, 50100) && !fresh(100, 50101) && !fresh(0, 10));
  puts("PASS calibration, reversed brake, reload, corruption, age");
  Gate g = {0};
  hold(&g, full, 200);
  assert(!g.ready);
  hold(&g, z, 130);
  assert(g.ready && !g.intent);
  hold(&g, (Values){.g = 1}, 200);
  assert(!g.intent);
  hold(&g, (Values){.b = .3, .g = .3}, 160);
  assert(g.intent && !g.ready);
  hold(&g, z, 130);
  assert(g.ready && g.intent);
  assert(pack(tick(&g, full)) == pack(full));
  suspend(&g, false);
  hold(&g, full, 200);
  hold(&g, z, 130);
  assert(pack(tick(&g, full)) == pack(full));
  clockUs += 51000;
  hold(&g, full, 10);
  assert(!g.ready);
  suspend(&g, true);
  hold(&g, z, 130);
  assert(!g.intent);
  c.guard = false;
  suspend(&g, true);
  hold(&g, z, 130);
  assert(pack(tick(&g, full)) == pack(full));
  c.ms = 2;
  tick(&g, z);
  assert(g.last.x == 0 && g.last.g == 0 &&
         g.last.b == 0);
  tick(&g, full);
  assert(tick(&g, (Values){-.2f,0,0}).x < 0);
  c.ms = 0;
  Config direct = c;
  direct.gain = 2.5f;
  direct.anti = .05f;
  assert(shape(z, direct).x == 0);
  float lastX = 0;
  for (int i = 1; i <= 32768; ++i) {
    float x = i/32768.f;
    float response = shape((Values){x,0,0},direct).x;
    assert(response >= lastX && response <= 1.f);
    assert(shape((Values){-x,0,0},direct).x == -response);
    lastX = response;
  }
  Config micro = direct;
  micro.micro = true;
  micro.anti = .07f;
  Config same = micro;
  same.micro = false;
  float prev = 0;
  for (int i = 0; i <= 32768; ++i) {
    float x = i / 32768.f;
    float y = shape((Values){x,0,0}, micro).x;
    assert(y >= prev && y <= 1);
    assert(y == -shape((Values){-x,0,0}, micro).x);
    if (x * micro.gain >= .01f)
      assert(y == shape((Values){x,0,0}, same).x);
    prev = y;
  }
  assert(shape(z, micro).x == 0);
  printf("PASS Micro 360 at half degree %.3f%%, Direct %.3f%%\n",
         shape((Values){.5f/450,0,0}, micro).x * 100,
         shape((Values){.5f/450,0,0}, direct).x * 100);
  float small = 2.6f / 450.f;
  Config old = direct;
  old.dead = .01f;
  old.anti = 0;
  assert(shape((Values){small,0,0},old).x == 0);
  printf("PASS Direct 360 at 2.6 degrees = %.3f%%, exact neutral, symmetry and reversals\n",
         shape((Values){small,0,0},direct).x * 100);

  c.power = 2;
  c.limit = .7f;
  c.dead = .1f;
  c.gd = .1f;
  c.bd = .05f;
  assert(shape(full, c).x == .7f &&
         shape((Values){.05f, .09f, .04f}, c).g == 0);
  assert(fabsf(shape((Values){.x = -.55f}, c).x + .25f) < .0001f);
  puts("PASS guard, focus and disconnect simulations, neutral gating, tuning");
  c.lift = .15f;
  c.gas_full = .8f;
  c.brake_full = .7f;
  c.brake_curve = 2.f;
  c.gas_curve = .75f;
  assert(shape((Values){0, .8f, .7f}, c).g == 1 &&
         shape((Values){0, .8f, .7f}, c).b == 1);
  for (int dir = -1; dir <= 1; dir += 2) {
    c.gain = dir;
    Values last = {-1, 0, 0};
    for (int i = 0; i <= 65535; i++) {
      float frac = i / 65535.f;
      Values out = shape((Values){2 * frac - 1, frac, frac}, c);
      out.x *= dir;
      assert(out.x >= last.x && fabsf(out.x) <= c.limit && out.g >= last.g &&
             out.b >= last.b);
      last = out;
    }
  }
  bool released = false;
  assert(!brake_button(&released, true, true) &&
         !brake_button(&released, true, false));
  assert(brake_button(&released, true, true) &&
         !brake_button(&released, false, true) &&
         !brake_button(&released, true, true));
  assert(wait_us(2, 100, false) == 1900 && wait_us(2, 2100, true) == 500 &&
         wait_us(1, 900, true) == 500);
  puts("PASS 131072 curve samples, handbrake interlock and scheduler math");
#ifdef CORE_ONLY
  return 0;
#else
  assert(SDL_Init(SDL_INIT_GAMEPAD));
  SDL_SetGamepadEventsEnabled(false);
  SDL_SetJoystickEventsEnabled(false);
  for (int j = 0; j <= 1; j++) {
    with_button = j;
    btn = false;
    SDL_VirtualJoystickDesc d = descriptor(update, with_button);
    SDL_JoystickID id = SDL_AttachVirtualJoystick(&d);
    assert(id && SDL_IsGamepad(id));
    joystick = SDL_OpenJoystick(id);
    assert(joystick);
    SDL_Gamepad *pad = SDL_OpenGamepad(id);
    assert(pad);
    SDL_UpdateGamepads();
    for (int i = 0; i < 10000; i++) {
      float x = (i % 101) / 100.f, g = (i % 67) / 66.f, b = (i % 37) / 36.f;
      btn = i % 2;
      output = pack((Values){2 * x - 1, g, b});
      SDL_UpdateGamepads();
      assert(SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_SOUTH) ==
             (with_button && btn));
      int lx = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
      int rt = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
      int lt = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
      assert(labs(lx - lroundf((2 * x - 1) * 32767)) <= 1);
      assert(labs(rt - lroundf(g * 32767)) <= 2 &&
             labs(lt - lroundf(b * 32767)) <= 2);
    }
    btn = false;
    output = NEUTRAL;
    SDL_UpdateGamepads();
    assert(!SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_SOUTH));
    for (int i = 0; i < 6; i++)
      assert(!SDL_GetGamepadAxis(pad, i));
    printf("PASS SDL %d handbrake=%d 10000 frames, separate LX/RT/LT and "
           "neutral return\n",
           SDL_GetVersion(), with_button);
    SDL_CloseGamepad(pad);
    SDL_CloseJoystick(joystick);
    joystick = NULL;

    assert(SDL_DetachVirtualJoystick(id));
  }
  SDL_Quit();
#endif
}
