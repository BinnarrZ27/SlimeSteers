// Slime Steers Control Center. Optional offline setup application.
// SPDX-License-Identifier: GPL-3.0-or-later
#include "core.h"
#include "timing.h"
#include <stdlib.h>
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include <windows.h>
#include <windowsx.h>
static void logline(const char *msg, ...) { (void)msg; }
#include "windows_io.h"
#include "live.h"
#endif
#include "bindings.h"
#include "display.h"
#include <ctype.h>
typedef struct {
  const wchar_t *key;
  const char *label;
  int lo, hi, def, step;
  const char *unit;
} Field;
static const Field fields[] = {
    {L"base_rotation", "Pit House physical", 90, 2700, 900, 10, " deg"},
    {L"rotation", "Virtual travel", 90, 2700, 360, 10, " deg"},
    {L"sensitivity", "Sensitivity", 10, 300, 100, 1, "%"},
    {L"linearity", "Linearity", 50, 250, 100, 1, "%"},
    {L"deadzone", "Center deadzone", 0, 30, 0, 1, "%"},
    {L"max_output", "Output limit", 5, 100, 100, 1, "%"},
    {L"steer_lift", "Center lift", 0, 25, 0, 1, "%"},
    {L"smoothing_ms", "Smoothing", 0, 150, 0, 1, " ms"},
    {L"gas_sensitivity", "Gas gain", 10, 300, 100, 1, "%"},
    {L"gas_deadzone", "Gas deadzone", 0, 30, 2, 1, "%"},
    {L"gas_full", "Gas full travel", 50, 100, 100, 1, "%"},
    {L"gas_curve", "Gas curve", 50, 250, 100, 1, "%"},
    {L"brake_sensitivity", "Brake gain", 10, 300, 100, 1, "%"},
    {L"brake_deadzone", "Brake deadzone", 0, 30, 2, 1, "%"},
    {L"brake_full", "Brake full travel", 50, 100, 100, 1, "%"},
    {L"brake_curve", "Brake curve", 50, 250, 100, 1, "%"},
    {L"poll_ms", "Timer target", 1, 8, 2, 1, " ms"},
    {L"handbrake_button", "Handbrake ID", 0, 128, 0, 1, ""},
    {L"debug", "Timing log", 0, 1, 0, 1, ""},
    {L"reactive", "Event wake (test)", 0, 1, 0, 1, ""},
    {L"invert", "Invert steering", 0, 1, 0, 1, ""},
    {L"pedal_guard", "Pedal guard", 0, 1, 1, 1, ""},
    {L"anti_deadzone", "Anti-deadzone", 0, 25, 0, 1, "%"},
    {L"micro_center", "Micro center", 0, 1, 0, 1, ""},
    {L"cross_assist", "Cross assist", 0, 1, 0, 1, ""},
    {L"cross_strength", "Cross strength", 1, 120, 100, 1, "%"},
    {L"micro_width", "Micro width", 25, 200, 100, 1, "%"},
    {L"center_gain", "Center gain", 50, 150, 100, 1, "%"},
    {L"corner_gain", "Corner gain", 65, 135, 100, 1, "%"},
    {L"precision", "Precision", 0, 1, 0, 1, ""}};
enum { N = sizeof(fields) / sizeof(fields[0]) };
static int values[N], page, preset = -1, drag = -1, button;
static int drive = -1, readback, applied;
static const char *modes[] = {
    "Starting",       "Check hardware",  "Locked",
    "Paused / focus", "SDL idle",        "Center and release",
    "Calibrating",    "Calibrate first", "Toggle or use pedals",
    "Driving active"};
static Raw raw;
static Cal cal;
static Wizard wiz;
static bool wheel, pedals, calibrated, dirty, locked;
static char status[160] =
    "Match the physical range to Pit House before tuning.";
static void say(const char *text) {
  snprintf(status, sizeof status, "%s", text);
}
static Config settings(void) {
  int *v = values;
  return (Config){.gain = v[2] / 100.f * v[0] / v[1] * (v[20] ? -1 : 1),
                  .power = v[3] / 100.f,
                  .dead = v[4] / 100.f,
                  .limit = v[5] / 100.f,
                  .lift = v[6] / 100.f,
                  .ms = v[7],
                  .gas = v[8] / 100.f,
                  .gd = v[9] / 100.f,
                  .gas_full = v[10] / 100.f,
                  .gas_curve = v[11] / 100.f,
                  .brake = v[12] / 100.f,
                  .bd = v[13] / 100.f,
                  .brake_full = v[14] / 100.f,
                  .brake_curve = v[15] / 100.f,
                  .strength = v[25],
                  .center_gain = v[27],
                  .corner_gain = v[28],
                  .precision = v[29],
                  .width = v[26],
                  .cross = v[24],
                  .micro = v[23],
                  .anti = v[22] / 100.f,
                  .guard = v[21]};
}
static char activeName[24] = "Current";
static void applypreset(int n) {
  // New presets keep the user's physical and virtual ranges.
  if (n == 4) {
    page = 1;
    preset = 4;
    say("Custom tuning. Save a named copy in Settings.");
    return;
  }
  if (n < 4) {
    static const int tune[4][6] = {{85, 102, 80, 100, 7, 100},
                                   {100, 116, 85, 90, 7, 105},
                                   {72, 94, 55, 200, 5, 90},
                                   {110, 112, 95, 70, 7, 115}};
    static const char *names[] = {"Street", "Sport", "Cruise", "Drift"};
    int id[] = {27, 28, 25, 26, 22, 2};
    for (int i = 0; i < 6; i++)
      values[id[i]] = tune[n][i];
    values[3] = values[5] = 100;
    values[4] = values[6] = values[7] = 0;
    values[23] = values[24] = values[29] = 1;
    preset = n;
    dirty = true;
    strcpy(activeName, names[n]);
    say("Travel preserved. Save to apply at neutral.");
    return;
  }
  n -= 5;
  values[27] = values[28] = 100;
  values[29] = 0;
  strcpy(activeName, "Classic");
  // Steering presets leave calibrated pedal tuning alone.
  for (int i = 1; i < 8; i++)
    values[i] = fields[i].def;
  int travel = n == 1 ? 540 : 360;
  values[1] = values[0] < travel ? values[0] : travel;
  values[22] = n == 3 ? 7 : n == 2 ? 5 : 0;
  values[23] = n == 3;
  values[24] = 0;
  values[25] = values[26] = 100;
  preset = n + 5;
  dirty = true;
  say("Save to apply steering. Center the wheel and release both pedals.");
}
static bool liveConnected;
#include "dashboard.h"
#ifdef _WIN32
static IDirectInput8A *di;
static Device R = {.product = 0x0002346e}, P = {.product = 0x0003346e};
static HWND window;
static HBITMAP bmp;
static ULONGLONG retryW, retryP;
static bool game() {
  HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, L"Local\\MozaVI_Standalone_050");
  if (h) {
    CloseHandle(h);
    return true;
  }
  return GetLastError() == ERROR_ACCESS_DENIED;
}
#include "editor.h"
static void reload(void) {
  load_settings(ini, false);
  slot_info();
  calibrated = game() ? readcal(file, &cal) : load(&cal);
  dirty = false;
  preset = -1;
  wiz.stage = 0;
  say(calibrated
          ? "Loaded saved calibration. Preview shows the static response."
          : "Select Calibrate to set up your wheel and pedals.");
}
static void save(void) {
  if (game() && !live)
    connect_live(false);
  if (game() && !live) {
    say("Check the active mods folder or exit the game to save.");
    return;
  }
  if (!values[21] && opt(L"pedal_guard", 1, 0, 1) &&
      MessageBoxA(window,
                  "Without the guard, steering and pedals also affect walking "
                  "and menus. Continue?",
                  "Enable unguarded input?",
                  MB_YESNO | MB_ICONWARNING | MB_DEFBUTTON2) != IDYES)
    return;
  wchar_t temp[32768], backup[32768];
  path(temp, L"SlimeSteers.settings.tmp");
  path(backup, L"SlimeSteers.ini.bak");
  if (!CopyFileW(ini, temp, FALSE)) {
    say("Cannot copy SlimeSteers.ini. Check write access.");
    return;
  }
  if (!write_settings(temp, activeName)) {
    say("Unable to verify settings. Check folder permissions.");
    return;
  }
  if (!CopyFileW(ini, backup, FALSE) ||
      !MoveFileExW(temp, ini,
                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    say("Could not replace settings. Check folder access.");
    return;
  }
  dirty = false;
  if (game() && live) {
    InterlockedIncrement(&live->revision);
    say("Saved. Return to game, center and release. System changes require "
        "restart.");
  } else
    say("Settings saved. Launch VODKA when ready.");
}
static void poll(void) {
  static int frame;
  static bool previousWheel;
  if ((frame++ % 15) == 0) {
    locked = game();
    if (locked) {
      bool wasConnected = live != NULL;
      connect_live(false);
      if (!wasConnected && live)
        calibrated = readcal(file, &cal);
    } else if (live) {
      UnmapViewOfFile(live);
      live = NULL;
    }
    int next = live ? live->mode : -1;
    if (drive == 6 && next != 6)
      calibrated = readcal(file, &cal);
    drive = next;
    liveConnected = live && live->attached;
  }
  if(live){
   LONG stamp=live->timingVersion;
   MemoryBarrier();
   Timing copy=live->timing;
   DWORD time=(DWORD)live->timingMs;
   MemoryBarrier();
   if(!(stamp&1)&&stamp==live->timingVersion){
     if(copy.count) displayTime=copy;
     haveTime=copy.count && time && GetTickCount()-time<2300;
   }
  }else {haveTime=false;displayTime=(Timing){0};}
  applied = live ? live->loaded : -1;
  if (!di)
    return;
  DIJOYSTATE2 a = {0}, b = {0};
  ULONGLONG t = GetTickCount64();
  if (t >= retryW) {
    wheel = read_device(di, window, &R, &a, NULL);
    if (wheel && !range(a.lX))
      wheel = false;
    if (!wheel) {
      retryW = t + 1250;
      button = 0;
    } else {
      raw.x = a.lX;
      Controls now = controls(&a, previousWheel ? &held : NULL);
      if (previousWheel) {
        int id = new_input(&now, &held);
        if (id > 0)
          learn_input(id);
        if (id < 0 && learning)
          say("Multiple inputs. Release and try one control.");
      }
      held = now;
    }
  }
  if (!wheel)
    held = (Controls){0};
  previousWheel = wheel;
  if (t >= retryP) {
    pedals = read_device(di, window, &P, &b, NULL);
    if (pedals && (!range(b.lRx) || !range(b.lRy)))
      pedals = false;
    if (!pedals)
      retryP = t + 1250;
    else {
      raw.g = b.lRx;
      raw.b = b.lRy;
    }
  }
  if (wiz.stage && (!wheel || !pedals || locked || t * 1000 > wiz.deadline)) {
    wiz.stage = 0;
    say("Calibration stopped. Saved values are unchanged.");
  }
}
static void calibrate(void) {
  if (game() || !wheel || !pedals) {
    say("Connect the R9 and SR-P and close VODKA.");
    return;
  }
  int stage = wiz.stage;
  if (wiz.stage == 3 && calibrated &&
      MessageBoxA(
          window,
          "Replace saved calibration? The previous one will be backed up.",
          "Slime Steers", MB_YESNO | MB_DEFBUTTON2) != IDYES)
    return;
  poll();
  if (!wheel || !pedals || game() || stage != wiz.stage)
    return;
  int n = capture(&wiz, raw, GetTickCount64() * 1000);
  if (n < 0)
    say("Check center and pedal travel, then retry this step.");
  else if (n == 4) {
    if (commit(wiz.candidate)) {
      cal = wiz.candidate;
      calibrated = true;
      say("Calibration saved. Ready to drive.");
    } else
      say("Save failed. Check folder permissions.");
    wiz.stage = 0;
  } else
    say("Captured. Continue to the highlighted step.");
}
static void change(int i, int v) {
  const Field *f = &fields[i];
  values[i] = v < f->lo ? f->lo : v > f->hi ? f->hi : v;
  if (i == 27 || i == 28)
    values[29] = 1;
  if (i < 8 || i >= 22) {
    preset = 4;
    strcpy(activeName, "Custom");
  }
  dirty = true;
  say("Save to apply tuning. Restart for guard and timing changes.");
}
static Hit slider;
static int curveStart, curveValue;
static void adjust_curve(int y) { change(drag, curveValue + (curveStart - y)); }

static void slide(int x) {
  int i = slider.arg;
  const Field *f = fields + i;
  int steps = (f->hi - f->lo) / f->step;
  change(i, f->lo + f->step * (int)lround((x - slider.x - 9) * steps /
                                          (double)(slider.w - 18)));
}
static void click(int x, int y) {
  int idx = locate(x, y);
  if (idx < 0)
    return;
  Hit a = areas[idx];
  int n = a.arg;
  bool waiting = learning;
  learning = keyCapture = typing = false;
  switch (a.id) {
  case NAV:
    page = n;
    wiz.stage = 0;
    break;
  case ZOOM:
    zoom = !zoom;
    say(zoom ? "Center detail at 5x. Click history to zoom out."
             : "Full range. Click history for center detail.");
    break;
  case CURVE:
    drag = n;
    slider = a;
    curveStart = y;
    curveValue = values[n];
    SetCapture(window);
    break;
  case RENAME_PROFILE:
    manage_slot(false);
    break;
  case DUP_PROFILE:
    manage_slot(true);
    break;
  case RESTORE_STEER:
    restore_steering();
    break;
  case PRE:
    applypreset(n);
    break;
  case REVERT:
    reload();
    break;
  case SAVE:
    save();
    break;
  case PREV:
  case NEXT:
    slot = (slot + (a.id == NEXT ? 1 : 7)) % 8;
    slot_info();
    break;
  case NAME:
    typing = true;
    profile[0] = 0;
    say("Type a name. Enter finishes editing.");
    break;
  case STORE:
    save_profile();
    break;
  case LOAD: {
    if (!slotName[0]) {
      say("Empty slot. Save a profile here first.");
      break;
    }
    wchar_t f[32768];
    profile_path(f);
    if (GetFileAttributesW(f) == INVALID_FILE_ATTRIBUTES) {
      say("Profile unavailable.");
      break;
    }
    if (dirty && MessageBoxA(window, "Replace unsaved tuning and bindings?",
                             "Slime Steers", MB_YESNO | MB_DEFBUTTON2) != IDYES)
      break;
    load_settings(f, true);
    dirty = true;
    say("Profile loaded. Review and save changes.");
    break;
  }
  case CAPTURE:
    calibrate();
    break;
  case RESTART:
    wiz.stage = 0;
    say("Calibration restarted.");
    break;
  case CHOOSE:
    page = 3;
    selected = n;
    spot = maps.row[n].spot;
    if (n < firstRow || n >= firstRow + 8)
      firstRow = n > ACTIONS - 8 ? ACTIONS - 8 : n;
    learning = true;
    say("Move a control on your wheel. Esc cancels.");
    break;
  case LEARN:
    learning = !waiting;
    say(learning ? "Press a wheel input. Esc cancels."
                 : "Assignment cancelled.");
    break;
  case OUTPUT: {
    int t = maps.row[selected].target + 1;
    if (t == 6)
      t++;
    set_target(t > LOOK_R ? 1 : t);
    break;
  }
  case KEYBOARD:
    keyCapture = true;
    say("Press a game key. Escape cancels.");
    break;
  case BEHAVIOR:
    if (forced(selected)) {
      say("This action uses a single press so it can release when driving "
          "pauses.");
      break;
    }
    maps.row[selected].behavior = (maps.row[selected].behavior + 1) % 3;
    dirty = true;
    break;
  case CLEAR:
    maps.row[selected].input = 0;
    dirty = true;
    say("Binding cleared.");
    break;
  case RESETONE:
    maps.row[selected] = standard(selected);
    spot = 0;
    dirty = true;
    say("Action reset.");
    break;
  case RESETALL:
    if (MessageBoxA(window,
                    "Clear all wheel assignments and restore standard outputs?",
                    "Slime Steers", MB_YESNO | MB_DEFBUTTON2) == IDYES) {
      for (int i = 0; i < ACTIONS; i++)
        maps.row[i] = standard(i);
      spot = 0;
      dirty = true;
      say("Default outputs restored. Assign inputs or use Revert.");
    }
    break;
  case SPOT:
    if (spot == n)
      n = 0;
    for (int i = 0; i < ACTIONS; i++)
      if (maps.row[i].spot == n)
        maps.row[i].spot = 0;
    spot = maps.row[selected].spot = n;
    dirty = true;
    learning = waiting;
    say(learning ? "Press the corresponding wheel control."
                 : "Diagram updated. Save changes to keep it.");
    break;
  case UP:
    scroll_list(-8);
    break;
  case DOWN:
    scroll_list(8);
    break;
  case SLIDER:
    if (fields[n].hi == 1)
      change(n, !values[n]);
    else {
      slider = a;
      drag = n;
      SetCapture(window);
      slide(x);
    }
    break;
  }
}
static double fitScale = 1.;
static int dx, dy;
static void fit(int w, int h) {
  fitScale = fmin((double)w / WIDTH, (double)h / HEIGHT);
  dx = (w - WIDTH * fitScale) * .5;
  dy = (h - HEIGHT * fitScale) * .5;
}
static LRESULT CALLBACK events(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
  RECT r;
  GetClientRect(hwnd, &r);
  int w = r.right ? r.right : 1, h = r.bottom ? r.bottom : 1;
  fit(w, h);
  int x = (GET_X_LPARAM(lp) - dx) / fitScale,
      y = (GET_Y_LPARAM(lp) - dy) / fitScale;
  switch (msg) {
  case WM_GETMINMAXINFO:
    ((MINMAXINFO *)lp)->ptMinTrackSize = (POINT){875, 570};
    return 0;
  case WM_TIMER: {
    static unsigned ticks;
    poll();
    if (!IsIconic(hwnd) && ++ticks % 2 == 0) {
      Values u = wheel && calibrated ? rawvalues(raw, cal) : (Values){0};
      bool priorStream = streaming;
      streaming=false;
      LONG delta=0,command=0;
      if(drive==9&&liveConnected&&live){
        for(int trial=0;trial<3;trial++){
         LONG stamp=live->frameVersion;
         MemoryBarrier();
         delta=live->delta;command=live->command;readback=live->axis;
         DWORD ms=(DWORD)live->sampleMs;
         MemoryBarrier();
         if(!(stamp&1)&&stamp==live->frameVersion){
           streaming=ms&&GetTickCount()-ms<150;break;
         }
        }
      }
      if (streaming != priorStream) {
        memset(samples, 0, sizeof samples);
        memset(physical, 0, sizeof physical);
        memset(available, 0, sizeof available);
      }
      if (streaming && calibrated) {

        u.x = delta / (float)(delta >= 0 ? 65535 - cal.center : cal.center);
      }
      physical[sample] = u.x;
      samples[sample] =
          streaming ? command / 32767.f : shape(u, settings()).x;
      observed[sample] = streaming ? readback / 32767.f : 0;
      available[sample] = streaming;
      sample = (sample + 1) % 75;
      InvalidateRect(hwnd, NULL, FALSE);
    }
    return 0;
  }
  case WM_KILLFOCUS:
    if (learning || keyCapture) {
      learning = keyCapture = false;
      say("Assignment cancelled on focus change.");
    }
    return 0;
  case WM_KEYDOWN:
    if (wp == VK_ESCAPE) {
      learning = typing = keyCapture = false;
      say("Cancelled.");
      return 0;
    }
    if (keyCapture) {
      if (game_key((int)wp))
        set_target((int)wp + KEY_BASE);
      else
        say("Choose a letter, number, arrow or function key.");
      return 0;
    }
    return 0;
  case WM_CHAR:
    if (typing) {
      size_t len = strlen(profile);
      if (wp == 13)
        typing = false;
      else if (wp == 8 && len)
        profile[len - 1] = 0;
      else if (len < 18 && wp < 128 &&
               (isalnum((int)wp) || wp == ' ' || wp == '-' || wp == '_')) {
        profile[len] = (char)wp;
        profile[len + 1] = 0;
      }
    }
    return 0;
  case WM_LBUTTONDOWN:
    click(x, y);
    InvalidateRect(hwnd, NULL, FALSE);
    return 0;
  case WM_MOUSEMOVE:
    hover = locate(x, y);
    if (drag >= 0 && (wp & MK_LBUTTON)) {
      if (slider.id == CURVE)
        adjust_curve(y);
      else
        slide(x);
      InvalidateRect(hwnd, NULL, FALSE);
    }
    return 0;
  case WM_LBUTTONUP:
  case WM_CAPTURECHANGED:
    drag = -1;
    InvalidateRect(hwnd, NULL, FALSE);
    if (msg == WM_LBUTTONUP)
      ReleaseCapture();
    return 0;
  case WM_MOUSEWHEEL: {
    InvalidateRect(hwnd, NULL, FALSE);
    POINT p = {GET_X_LPARAM(lp), GET_Y_LPARAM(lp)};
    ScreenToClient(hwnd, &p);
    int px = (p.x - dx) / fitScale, py = (p.y - dy) / fitScale;
    int i = locate(px, py), d = GET_WHEEL_DELTA_WPARAM(wp) > 0 ? 1 : -1;
    if (page == 3)
      scroll_list(-d);
    else if (i >= 0 && areas[i].id == SLIDER) {
      int field = areas[i].arg;
      change(field, values[field] + fields[field].step * d);
    }
    return 0;
  }
  case WM_ERASEBKGND:
    return 1;
  case WM_PAINT: {
    PAINTSTRUCT ps;
    HDC out = BeginPaint(hwnd, &ps);
    if (dc) {
      draw();
      if (dx > 0 || dy > 0) {
        RECT border = {0, 0, w, h};
        ExcludeClipRect(out, dx, dy, dx + (int)(fitScale * WIDTH),
                        dy + (int)(fitScale * HEIGHT));
        FillRect(out, &border, (HBRUSH)GetStockObject(BLACK_BRUSH));
        SelectClipRgn(out, NULL);
      }
      SetStretchBltMode(out, HALFTONE);
      SetBrushOrgEx(out, 0, 0, NULL);
      StretchBlt(out, dx, dy, (int)(fitScale * WIDTH), (int)(fitScale * HEIGHT),
                 dc, 0, 0, WIDTH * 2, HEIGHT * 2, SRCCOPY);
    }
    EndPaint(hwnd, &ps);
    return 0;
  }
  case WM_CLOSE:
    if (dirty && MessageBoxA(hwnd, "Discard unsaved settings?", "Slime Steers",
                             MB_YESNO | MB_DEFBUTTON2) != IDYES)
      return 0;
    DestroyWindow(hwnd);
    return 0;
  case WM_DESTROY:
    PostQuitMessage(0);
    return 0;
  }
  return DefWindowProcW(hwnd, msg, wp, lp);
}
int WINAPI WinMain(HINSTANCE instance, HINSTANCE prev, LPSTR cmd, int show) {
  (void)prev;
  (void)cmd;
  (void)show;
  if (!paths(instance) || GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES) {
    MessageBoxA(NULL,
                "Place Slime Steers.exe next to SlimeSteers.ini in your "
                "test mods folder.",
                "Slime Steers", MB_ICONERROR);
    return 1;
  }
  HANDLE only = CreateMutexW(NULL, FALSE, L"Local\\MozaVI_Setup_050");
  if (!only || GetLastError() == ERROR_ALREADY_EXISTS)
    return 1;
  SetProcessDPIAware();
  WNDCLASSW wc = {0};
  wc.lpfnWndProc = events;
  wc.hInstance = instance;
  wc.hIcon = LoadIconW(instance, MAKEINTRESOURCEW(101));
  wc.lpszClassName = L"SlimeSteers081";
  wc.hCursor = LoadCursorW(NULL, MAKEINTRESOURCEW(32512));
  if (!RegisterClassW(&wc))
    return 1;
  RECT area;
  SystemParametersInfoW(SPI_GETWORKAREA, 0, &area, 0);
  double scale = fmin((area.right - area.left - 60.) / WIDTH,
                      (area.bottom - area.top - 80.) / HEIGHT);
  HDC screen = GetDC(NULL);
  scale = fmin(scale, GetDeviceCaps(screen, LOGPIXELSX) / 96.);
  ReleaseDC(NULL, screen);
  DWORD style = WS_OVERLAPPEDWINDOW;
  RECT size = {0, 0, (LONG)(WIDTH * scale), (LONG)(HEIGHT * scale)};
  AdjustWindowRect(&size, style, FALSE);
  int w = size.right - size.left, h = size.bottom - size.top;
  window = CreateWindowExW(
      0, wc.lpszClassName, L"Slime Steers   /   Control Center", style,
      (area.left + area.right - w) / 2, (area.top + area.bottom - h) / 2, w, h,
      NULL, NULL, instance, NULL);
  if (!window)
    return 1;
  HDC out = GetDC(window);
  dc = CreateCompatibleDC(out);
  bmp = CreateCompatibleBitmap(out, WIDTH * 2, HEIGHT * 2);
  ReleaseDC(window, out);
  if (!dc || !bmp)
    return 1;
  SelectObject(dc, bmp);
  art_start();
  reload();
  locked = game();
  if (FAILED(DirectInput8Create(instance, DIRECTINPUT_VERSION,
                                &IID_IDirectInput8A, (void **)&di, NULL)))
    say("DirectInput initialization failed.");
  poll();
  SetTimer(window, 1, 10, NULL);
  ShowWindow(window, SW_SHOW);
  MSG msg;
  while (GetMessageW(&msg, NULL, 0, 0) > 0) {
    TranslateMessage(&msg);
    DispatchMessageW(&msg);
  }
  Device *list[] = {&R, &P};
  for (int i = 0; i < 2; i++)
    if (list[i]->dev) {
      IDirectInputDevice8_Unacquire(list[i]->dev);
      IDirectInputDevice8_Release(list[i]->dev);
    }
  if (di)
    IDirectInput8_Release(di);
  art_end();
  DeleteDC(dc);
  DeleteObject(bmp);
  for (int i = 0; i < 48; i++)
    for (int j = 0; j < 2; j++)
      if (fonts[i][j])
        DeleteObject(fonts[i][j]);
  CloseHandle(only);
  return 0;
}
#else
// Layout test fixture only. No sample hardware values are built into Windows
// UI.
int main(int argc, char **argv) {
  for (int i = 0; i < N; i++)
    values[i] = fields[i].def;
  page = argc > 1 ? atoi(argv[1]) : 0;
  calibrated = wheel = pedals = true;
  button = 2;
  cal = (Cal){32768, 0, 65535, 0, 65535};
  raw = (Raw){35440, 37400, 6300};
  applypreset(0);
  values[24] = 1;
  preset = 0;
  for (int i = 0; i < ACTIONS; i++)
    maps.row[i] = standard(i);
  for (int i = 1; i < 7; i++)
    maps.row[i].spot = maps.row[i].input = i;
  held.down[2] = true;
  selected = 2;
  spot = 2;
  for (int i = 0; i < 75; i++) {
    physical[i] = .14f * sinf(i * .17f);
    samples[i] = shape((Values){.x = physical[i]}, settings()).x;
  }
  physical[74] = rawvalues(raw, cal).x;
  samples[74] = shape(rawvalues(raw, cal), settings()).x;
  wiz.stage = 1;
  if(!page){
   streaming=liveConnected=haveTime=true;drive=9;
   displayTime=(Timing){.avg=980,.p95=1820,.max=2780,.next=2310,.count=500,.pairs=811};
   for(int i=0;i<75;i++){available[i]=true;observed[i]=samples[i];}
   readback=lroundf(observed[74]*32767);
   if(argc>2){
     streaming=haveTime=false; drive=atoi(argv[2]);locked=drive!=-1;
     liveConnected=drive>=0;
     if(drive==-2){locked=true;drive=-1;}
     if(argc<4)displayTime=(Timing){0};
   }
  }
  say("SIMULATED INPUT AND TIMINGS   /   Layout preview");
  puts("<svg xmlns='http://www.w3.org/2000/svg' width='1320' height='800'>");
  draw();
  puts("</svg>");
}
#endif
