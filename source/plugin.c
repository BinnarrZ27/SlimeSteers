// Slime Steers 0.8.2. Based on the supplied v0.3.0 standalone ASI.
// SPDX-License-Identifier: GPL-3.0-or-later
#define WIN32_LEAN_AND_MEAN
#define DIRECTINPUT_VERSION 0x0800
#include "core.h"
#include "pad.h"
#include <dinput.h>
#include <stdarg.h>
#include <stdatomic.h>
#include <windows.h>
static HMODULE self;
static void logline(const char *, ...);
#include "bindings.h"
#include "trace.h"
#include "windows_io.h"
#include "live.h"
static Bindings configured;
static Engine engine;
static Controls previousControls;
static bool injected[256];
static bool focused(void);
static void keys(const Output *out) {
  for (int k = 1; k < 256; k++) {
    bool wanted = out && out->keys[k];
    if (wanted == injected[k])
      continue;
    if (wanted && (!focused() || GetAsyncKeyState(k) & 0x8000))
      continue;
    INPUT ev = {.type = INPUT_KEYBOARD};
    ev.ki.wVk = (WORD)k;
    ev.ki.wScan = (WORD)MapVirtualKeyW(k, MAPVK_VK_TO_VSC);
    ev.ki.dwFlags = (wanted ? 0 : KEYEVENTF_KEYUP) |
                    ((k >= 37 && k <= 40) ? KEYEVENTF_EXTENDEDKEY : 0);
    if (SendInput(1, &ev, sizeof ev) == 1)
      injected[k] = wanted;
  }
}
static Config cfg;
static __typeof__(&SDL_GetJoystickAxis) read_axis;
static atomic_int loaded_assist;
static SRWLOCK config_lock = SRWLOCK_INIT;
static atomic_bool pending;
static int interval, key, panicKey, exitKey, debug;
static uint64_t freq;
static _Atomic(SDL_Joystick *) stick;
static bool(SDLCALL *setAxis)(SDL_Joystick *, int, Sint16);
static atomic_uint polls, errors, ageN, peak;
static atomic_ullong ages;
static atomic_bool reset;
// One producer, SDL reads the last completed slot. Never wait for a device
// operation in the SDL callback, including if the producer is preempted.
typedef struct {
  atomic_ullong packed, stamp;
  atomic_int raw, assist, look;
} Slot;
static Slot slots[2];
static atomic_uint sequence;
static atomic_int mode;
static atomic_ullong rateCount, costSum;
static atomic_int rx, rg, rb;
static atomic_ullong processed;
static uint64_t now(void) {
  LARGE_INTEGER n;
  QueryPerformanceCounter(&n);
  uint64_t q = n.QuadPart;
  return (q / freq) * 1000000ULL + (q % freq) * 1000000ULL / freq;
}
static bool focused(void) {
  DWORD pid = 0;
  GetWindowThreadProcessId(GetForegroundWindow(), &pid);
  return pid == GetCurrentProcessId();
}
static bool down(int k) { return (GetAsyncKeyState(k) & 0x8000) != 0; }
static void logline(const char *fmt, ...) {
  FILE *f = _wfopen(logpath, L"a");
  if (!f)
    return;
  fprintf(f, "%llu ms ", (unsigned long long)GetTickCount64());
  va_list args;
  va_start(args, fmt);
  vfprintf(f, fmt, args);
  va_end(args);
  fputc('\n', f);
  fclose(f);
}
static int reactive;
static bool(SDLCALL *setButton)(SDL_Joystick *, int, bool);
static void publish(uint64_t data, uint64_t at, int raw, bool assist,
                    int look) {
  unsigned n = atomic_load(&sequence) + 1;
  Slot *dst = &slots[n & 1];
  atomic_store(&dst->look, look);
  atomic_store(&dst->raw, raw);
  atomic_store(&dst->assist, assist);
  atomic_store(&dst->packed, data);
  atomic_store(&dst->stamp, at);
  atomic_store(&sequence, n);
}
static void SDLCALL update(void *unused) {
  (void)unused;
  SDL_Joystick *j = atomic_load(&stick);
  if (!j)
    return;
  static Probe previous;
  int actual = read_axis(j, 0);

  if (previous.sampled) {
    previous.actual = actual;
    previous.observed = now();
    // SDL commits the last request after its callback. Keep that raw
    // sample, request and observed value together, even across rapid turns.
    if (live) {
      InterlockedIncrement(&live->frameVersion);
      live->axis = actual;
      live->command = previous.requested;
      live->delta = previous.raw;
      live->sampleMs =
          (LONG)(GetTickCount() -
                 (DWORD)((previous.observed - previous.sampled) / 1000));
      InterlockedIncrement(&live->frameVersion);
    }
    enqueue(previous);
    previous = (Probe){0};
  }
  int raw = 0, assisted = 0, look = 0;
  uint64_t word = NEUTRAL, at = 0;
  for (int attempt = 0; attempt < 2; attempt++) {
    unsigned n = atomic_load(&sequence);
    Slot *src = &slots[n & 1];
    uint64_t data = atomic_load(&src->packed), ts = atomic_load(&src->stamp);
    int candidate = atomic_load(&src->look);
    raw = atomic_load(&src->raw);
    assisted = atomic_load(&src->assist);
    if (n == atomic_load(&sequence)) {
      word = ts ? data : NEUTRAL;
      at = ts;
      look = ts ? candidate : 0;
      break;
    }
  }
  uint64_t t = now();
  if (atomic_load(&reset) || !focused() || (at && !fresh(at, t))) {
    word = NEUTRAL;
    look = 0;
    atomic_store(&reset, true);
  } else if (at && debug) {
    unsigned age = (unsigned)(t - at);
    atomic_fetch_add(&ages, age);
    atomic_fetch_add(&ageN, 1);
    if (age > atomic_load(&peak))
      atomic_store(&peak, age);
  }
  bool sent = send_state(j, word, look, setAxis, setButton);
  uint64_t completed = now();
  if (!sent) {
    atomic_store(&reset, true);
    atomic_fetch_add(&errors, 1);
  }
  if (at && !atomic_load(&reset) && atomic_load(&mode) == 9)
    previous = (Probe){at, completed, 0, raw, (int16_t)word, 0, assisted != 0};
  atomic_fetch_add(&polls, 1);
}
#define API(name)                                                              \
  __typeof__(&SDL_##name) name =                                               \
      (__typeof__(&SDL_##name))GetProcAddress(sdl, "SDL_" #name);              \
  if (!name) {                                                                 \
    logline("Missing SDL_" #name);                                             \
    return 0;                                                                  \
  }
static void sound(int n) {
  if (n < 0) {
    Beep(280, 240);
    return;
  }
  for (int i = 0; i < n; i++) {
    Beep(860 + i * 120, 65);
    Sleep(45);
  }
}
static void pause_output(Gate *s, bool forget) {
  publish(NEUTRAL, 0, 0, false, 0);
  keys(NULL);
  memset(&engine, 0, sizeof engine);
  previousControls = (Controls){0};
  suspend(s, forget);
}
static DWORD WINAPI hardware(void *arg) {
  (void)arg;
  HWND w = CreateWindowExW(0, L"STATIC", L"Slime Steers", WS_POPUP, 0, 0, 1, 1,
                           NULL, NULL, GetModuleHandle(NULL), NULL);
  IDirectInput8A *di = NULL;
  if (!w ||
      FAILED(DirectInput8Create(GetModuleHandle(NULL), DIRECTINPUT_VERSION,
                                &IID_IDirectInput8A, (void **)&di, NULL))) {
    logline("DirectInput initialization failed");
    return 0;
  }
  Device wheel = {.product = 0x0002346e}, ped = {.product = 0x0003346e};
  Config current;
  Bindings maps;
  AcquireSRWLockShared(&config_lock);
  maps = configured;
  current = cfg;
  ReleaseSRWLockShared(&config_lock);
  Gate s = {0};
  Wizard wz = {0};
  Cal a = {0};
  bool calibrated = load(&a), disabled = false;
  bool priorK = false, priorJ = false, priorF = false, first = true,
       lastW = false, lastP = false;
  uint64_t started = 0, retry = 0;
  unsigned lastPoll = 0;
  uint64_t seen = 0;
  HANDLE timer = CreateWaitableTimerExW(NULL, NULL, 2, TIMER_ALL_ACCESS);
  if (!timer) {
    logline("Standard timer fallback");
    timer = CreateWaitableTimerW(NULL, FALSE, NULL);
  }
  HANDLE ev = reactive ? CreateEventW(NULL, FALSE, FALSE, NULL) : NULL;
  HANDLE waits[2] = {timer, ev};
  uint64_t cycle = 0;
  bool manualOff = false;
  LARGE_INTEGER due;
  if (!timer) {
    logline("Input timer failed");
    return 0;
  }
  for (;;) {
    // Only wait on DirectInput events for drivers that support them.
    // Preserve a timer heartbeat for focus, hotkeys and unplug detection.
    bool fast = !retry && priorF && !disabled;
    unsigned delay = retry ? 40 : (!fast ? 10 : interval);
    bool events = fast && ev && (wheel.notified || ped.notified);
    uint64_t elapsed = now() - cycle;
    due.QuadPart = -10LL * wait_us(delay, elapsed, events);
    DWORD result = WAIT_FAILED;
    if (SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE)) {
      result = WaitForMultipleObjects(events ? 2 : 1, waits, FALSE, INFINITE);
      // Avoid an uncontrolled stream of wakes from noisy devices.
      if (result == WAIT_OBJECT_0 + 1 && now() - cycle < 450) {
        due.QuadPart = -5000;
        if (!SetWaitableTimer(timer, &due, 0, NULL, NULL, FALSE))
          result = WAIT_FAILED;
        else
          result = WaitForSingleObject(timer, INFINITE);
      }
    }
    if (result == WAIT_FAILED) {
      pause_output(&s, true);
      logline("Timer stopped");
      return 0;
    }
    cycle = now();
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
    uint64_t before = now();
    // Emergency lock must still work if a device is missing.
    bool panic =
        focused() && down(VK_CONTROL) && down(VK_SHIFT) && down(panicKey);
    bool stop = panic && !priorJ;
    priorJ = panic;
    if (stop) {
      disabled = !disabled;
      pause_output(&s, true);
      wz.stage = 0;
      started = 0;
      atomic_store(&mode, disabled ? 2 : 5);
      logline("Emergency lock %s", disabled ? "ON" : "OFF");
      sound(disabled ? -1 : 1);
      continue;
    }
    if (before < retry) {
      keys(NULL);
      // Do not carry a driving session past an observed exit during reconnect.
      if (focused() && (down(exitKey) || down(VK_ESCAPE) || down(VK_F10) ||
                        down('P') || (down(VK_TAB) && !down(VK_MENU))))
        suspend(&s, true);
      continue;
    }
    retry = 0;
    DIJOYSTATE2 aa = {0}, bb = {0};
    // Read steering last so the wheel does not wait for the pedal poll.
    bool rp = read_device(di, w, &ped, &bb, ev);
    bool rw = read_device(di, w, &wheel, &aa, ev);
    uint64_t t = now();
    if (!rw || !rp) {
      pause_output(&s, true);
      wz.stage = 0;
      started = 0;
      retry = t + 1000000;
      atomic_store(&mode, 1);
    }
    if (first || rw != lastW || rp != lastP) {
      logline("DirectInput R9 poll=%d notify=%d SR-P poll=%d notify=%d",
              wheel.must_poll, wheel.notified, ped.must_poll, ped.notified);
      logline("R9 %s | SR-P %s", rw ? "connected" : "unavailable",
              rp ? "connected" : "unavailable");
      first = false;
      lastW = rw;
      lastP = rp;
    }
    if (!rw || !rp)
      continue;
    Raw r = {aa.lX, bb.lRx, bb.lRy};
    bool focus = focused(), mods = focus && down(VK_CONTROL) && down(VK_SHIFT);
    bool k = mods && down(key);
    bool edge = k && !priorK;
    priorK = k;

    bool leave = focus && (down(exitKey) || down(VK_ESCAPE) || down(VK_F10) ||
                           down('P') || (down(VK_TAB) && !down(VK_MENU)));
    unsigned p = atomic_load(&polls);
    if (p != lastPoll) {
      seen = t;
      lastPoll = p;
    }
    bool stalled = !seen || t - seen > 100000;
    bool lost = atomic_load(&reset);
    if (!focus || stalled || lost || disabled || leave || !range(r.x) ||
        !range(r.g) || !range(r.b) || t - before > 50000) {
      pause_output(&s, leave && focus);
      if (lost && focus)
        atomic_store(&reset, false);
      if (priorF && !focus)
        logline("Focus lost. Output neutral.");
      priorF = focus;
      if (wz.stage) {
        logline("Calibration cancelled, saved values unchanged");
        wz.stage = 0;
      }
      started = 0;
      atomic_store(&mode, disabled ? 2 : !focus ? 3 : stalled ? 4 : 5);
      continue;
    }
    if (!priorF) {
      logline("Foreground acquired. Waiting for safe neutral.");
      priorF = true;
    }
    if (!k)
      started = 0;
    if (!wz.stage && edge)
      started = t;
    if (wz.stage || started) {
      pause_output(&s, true);
      atomic_store(&mode, 6);
      if (wz.stage && t > wz.deadline) {
        wz.stage = 0;
        started = 0;
        logline("Calibration timed out");
        sound(-1);
        continue;
      }
      if ((!wz.stage && t - started >= 2000000) || (wz.stage && edge)) {
        started = 0;
        int stage = capture(&wz, r, t);
        if (stage < 0) {
          logline("Invalid step %d, retry with other pedal released",
                  wz.stage + 1);
          sound(-1);
        } else if (stage == 4) {
          if (commit(wz.candidate)) {
            a = wz.candidate;
            calibrated = true;
            logline("Calibration saved and validated");
            sound(4);
          } else {
            logline("Save failed. Previous calibration retained.");
            sound(-1);
          }
          wz.stage = 0;
        } else {
          logline("Calibration %d captured. Next: %s", stage,
                  stage == 1 ? "hold gas, tap chord"
                  : stage == 2
                      ? "release gas, hold brake, tap chord"
                      : "center, release both and tap chord to confirm");
          sound(stage);
        }
      }
      continue;
    }
    if (!calibrated) {
      pause_output(&s, true);
      atomic_store(&mode, 7);
      continue;
    }
    Values u = rawvalues(r, a);

    if (atomic_load(&pending) && neutral_input(u) &&
        TryAcquireSRWLockShared(&config_lock)) {
      maps = configured;
      current = cfg;
      atomic_store(&loaded_assist, current.cross);
      atomic_store(&pending, false);
      ReleaseSRWLockShared(&config_lock);
      pause_output(&s, false);
    }
    Controls inputs = controls(&aa, &previousControls);
    previousControls = inputs;
    Config tuning = current;
    if (manualOff)
      tuning.guard = true;
    if (rising(&engine.edges[ARM], inputs.down[maps.row[ARM].input])) {
      if (s.intent) {
        manualOff = true;
        pause_output(&s, true);
      } else if (neutral_input(u) && s.ready) {
        s.intent = true;
        manualOff = false;
        suspend(&s, false);
      }
    }
    Values v = step(&s, tuning, u, t);
    if (s.intent)
      manualOff = false;

    bool active = s.ready && s.intent;
    Output out = evaluate(&engine, &maps, &inputs, active, s.ready, t);
    if (out.disarm) {
      s = (Gate){.ready = true, .previous = t};
      manualOff = true;
      v = (Values){0};

      // Cancel driving-only actions on the same sample as exit.
      out = evaluate(&engine, &maps, &inputs, false, s.ready, t);
    }
    uint64_t word = pack(v) | ((uint64_t)out.buttons << 48);
    publish(word, t, r.x - a.center, s.assisted != 0, out.look);
    atomic_store(&mode, !s.ready ? 5 : !s.intent ? 8 : 9);
    keys(&out); // SendInput cannot hold up publication of this wheel sample.
    if (debug) {
      atomic_fetch_add(&rateCount, 1);
      atomic_fetch_add(&costSum, now() - before);
      atomic_store(&rx, r.x);
      atomic_store(&rg, r.g);
      atomic_store(&rb, r.b);
      atomic_store(&processed, word);
    }
  }
}
static DWORD WINAPI worker(void *arg) {
  (void)arg;
  LARGE_INTEGER f;
  QueryPerformanceFrequency(&f);
  freq = f.QuadPart;
  if (!paths(self))
    return 0;
  HANDLE singleton = CreateMutexW(NULL, FALSE, L"Local\\MozaVI_Standalone_050");
  if (!singleton || GetLastError() == ERROR_ALREADY_EXISTS) {
    logline("Duplicate instance blocked");
    return 0;
  }
  connect_live(true);
  if (!live) logline("Monitor mapping unavailable, Win32 %lu", GetLastError());
  LONG revision = live ? live->revision : 0;
  cfg = read_config();
  atomic_store(&loaded_assist, cfg.cross);
  read_maps(&configured, ini);
  reactive = opt(L"reactive", 0, 0, 1);
  logline("Slime Steers 0.8.2 standalone ASI");
  logline("Cross assist %d | gain %.3f dead %.3f lift %.3f anti %.3f micro %d "
          "smoothing %.1f",
          cfg.cross, cfg.gain, cfg.dead, cfg.lift, cfg.anti, cfg.micro, cfg.ms);
  if (!opt(L"enabled", 1, 0, 1))
    return 0;
  interval = opt(L"poll_ms", 2, 1, 8);
  key = opt(L"calibration_vk", 'K', 65, 90);
  panicKey = opt(L"emergency_vk", 'J', 65, 90);
  exitKey = opt(L"exit_vk", 'F', 1, 254);
  if (key == panicKey || key == exitKey || panicKey == exitKey || key == 'P' ||
      panicKey == 'P') {
    logline("Conflicting configuration keys. Check INI.");
    return 0;
  }
  debug = opt(L"debug", 0, 0, 1);
  logline("Request %d ms | guard %d | calibration Ctrl+Shift+%c | emergency "
          "Ctrl+Shift+%c",
          interval, cfg.guard, key, panicKey);
  HMODULE sdl = NULL;
  logline("Waiting for VODKA SDL3 gamepad input.");
  for (int i = 0; i < 1200 && !sdl; i++) {
    GetModuleHandleExW(0, L"SDL3.dll", &sdl);
    if (!sdl)
      Sleep(250);
  }
  if (!sdl) {
    logline("No loaded SDL3.dll after 5 min");
    return 0;
  }
  API(GetJoystickAxis)
  read_axis = GetJoystickAxis;
  API(WasInit)
  API(AttachVirtualJoystick)
  API(OpenJoystick)
  API(IsGamepad)
  API(SetJoystickVirtualAxis)
  API(GetError)
  API(DetachVirtualJoystick) API(GetVersion) setAxis = SetJoystickVirtualAxis;
  {
    API(SetJoystickVirtualButton) setButton = SetJoystickVirtualButton;
  }
  logline("SDL version %d", GetVersion());
  for (int i = 0; i < 1200 && !WasInit(SDL_INIT_GAMEPAD); i++)
    Sleep(250);
  if (!WasInit(SDL_INIT_GAMEPAD)) {
    logline("SDL gamepad subsystem inactive");
    return 0;
  }
  SDL_VirtualJoystickDesc d = descriptor(update, true);
  SDL_JoystickID id = AttachVirtualJoystick(&d);
  if (!id) {
    logline("Attach failed %s", GetError());
    return 0;
  }
  SDL_Joystick *j = IsGamepad(id) ? OpenJoystick(id) : NULL;
  if (!j) {
    logline("No usable virtual gamepad %s", GetError());
    DetachVirtualJoystick(id);
    return 0;
  }
  if (!SetJoystickVirtualAxis(j, 3, -32768) ||
      !SetJoystickVirtualAxis(j, 2, -32768)) {
    logline("SDL trigger init failed %s", GetError());
    DetachVirtualJoystick(id);
    return 0;
  }
  atomic_store(&processed, NEUTRAL);
  atomic_store(&stick, j);
  logline("SDL gamepad %u initialized, steering X + LT brake + RT gas", id);
  HANDLE hw = CreateThread(NULL, 0, hardware, NULL, 0, NULL);
  if (!hw) {
    logline("Input thread failed");
    return 0;
  }
  CloseHandle(hw);
  if (live)
    InterlockedExchange(&live->attached, 1);
  static const char *names[] = {"Starting",
                                "Hardware missing",
                                "Emergency lock",
                                "Unfocused",
                                "SDL idle",
                                "Waiting for neutral",
                                "Calibrating",
                                "Calibration required",
                                "Ready, waiting for pedal gesture",
                                "Driving active"};
  int prev = -1;
  unsigned failed = 0, base = 0;
  uint64_t last = now(), periodStart = last;
  int lastDriving = 0;
  unsigned reportNo = 0;
  for (;;) {
    Sleep(200);
    drain();
    int m = atomic_load(&mode);
    uint64_t tick = now();
    if (m != 9) {
      if (lastDriving) {
        if (live)
          InterlockedExchange(&live->timingMs, 0);
        statsWindow = (Window){0};
      }
      lastDriving = 0;
      periodStart = tick;
    } else {
      lastDriving = 1;
      if (tick - periodStart >= 1000000) {
        Timing d = finish_window(&statsWindow);
        if (live && d.count) {
          InterlockedIncrement(&live->timingVersion);
          live->timing = d;
          live->timingMs = d.count ? (LONG)GetTickCount() : 0;
          InterlockedIncrement(&live->timingVersion);
        }
        if (debug || ++reportNo % 5 == 1 || d.mismatch || d.lost ||
            d.max >= 10000 || d.next >= 20000)
          logline(
              "Timing us | read to SDL mean %u p95 %u max %u | max new sample "
              "gap %u next read %u | different %u/%u samples %u lost %u",
              d.avg, d.p95, d.max, d.gap, d.next, d.mismatch, d.pairs, d.count,
              d.lost);
        periodStart = tick;
      }
    }
    if (live) {
      InterlockedExchange(&live->mode, m);
      InterlockedExchange(&live->loaded, atomic_load(&pending)
                                             ? -1
                                             : atomic_load(&loaded_assist));
      LONG next = live->revision;
      if (next != revision) {
        Config updated = read_config();
        Bindings fresh_maps;
        read_maps(&fresh_maps, ini);
        // Activation policy is selected at launch.
        AcquireSRWLockExclusive(&config_lock);
        updated.guard = cfg.guard;
        cfg = updated;
        configured = fresh_maps;
        atomic_store(&pending, true);
        ReleaseSRWLockExclusive(&config_lock);
        revision = next;
        logline("Queued at neutral | Cross assist %d gain %.3f dead %.3f lift "
                "%.3f anti %.3f micro %d smoothing %.1f",
                updated.cross, updated.gain, updated.dead, updated.lift,
                updated.anti, updated.micro, updated.ms);
      }
    }
    if (m != prev) {
      logline("%s", names[m]);
      prev = m;
    }
    unsigned e = atomic_load(&errors);
    if (e != failed) {
      logline("SDL rejected output, total %u", e);
      failed = e;
    }
    uint64_t t = now();
    if (t - last < 5000000)
      continue;
    unsigned p = atomic_load(&polls);
    if (p == base && debug)
      logline("No SDL updates");
    if (debug) {
      uint64_t n = atomic_exchange(&rateCount, 0),
               cost = atomic_exchange(&costSum, 0), v = atomic_load(&processed);
      unsigned count = atomic_exchange(&ageN, 0);
      uint64_t sum = atomic_exchange(&ages, 0);
      double seconds = (t - last) / 1e6;
      logline(
          "Active %.1f Hz SDL %.1f Hz | read+process %.1f us | sample age mean "
          "%.1f max %u us | raw X/G/B %d %d %d | last output %.3f %.3f %.3f",
          n / seconds, (unsigned)(p - base) / seconds, n ? cost / (double)n : 0,
          count ? sum / (double)count : 0, atomic_exchange(&peak, 0),
          atomic_load(&rx), atomic_load(&rg), atomic_load(&rb),
          (int16_t)v / 32767., ((int16_t)(v >> 32) + 32768) / 65535.,
          ((int16_t)(v >> 16) + 32768) / 65535.);
    }
    base = p;
    last = t;
  }
}
BOOL WINAPI DllMain(HINSTANCE module, DWORD reason, LPVOID reserved) {
  (void)reserved;
  if (reason == DLL_PROCESS_ATTACH) {
    self = module;
    HANDLE thread = CreateThread(NULL, 0, worker, NULL, 0, NULL);
    if (!thread)
      return FALSE;
    CloseHandle(thread);
  }
  return TRUE;
}
