// SPDX-License-Identifier: GPL-3.0-or-later
// Shared dashboard layout and hit regions for the native UI and preview.
enum {
  NAV = 1,
  PRE = 10,
  SAVE = 15,
  REVERT,
  PROFILE,
  PREV,
  NEXT,
  NAME,
  STORE,
  LOAD,
  CAPTURE,
  RESTART,
  CHOOSE,
  LEARN,
  OUTPUT,
  KEYBOARD,
  BEHAVIOR,
  CLEAR,
  RESETONE,
  RESETALL,
  SPOT,
  UP,
  DOWN,
  ZOOM,
  CURVE,
  RENAME_PROFILE,
  DUP_PROFILE,
  RESTORE_STEER,
  SLIDER = 100
};
typedef struct {
  int x, y, w, h, id, arg;
} Hit;
static Hit areas[130];
static int used, hover = -1, selected, firstRow, spot, slot;
static char profile[24] = "Street", slotName[24];
static bool learning, typing, keyCapture;
static Bindings maps;
static Controls held;
static float samples[75], physical[75], observed[75];
static bool available[75], streaming, haveTime;
static Timing displayTime;
#include "art.h"
static int sample;
static const char *const pages[] = {"Overview", "Steering",     "Pedals",
                                    "Keybinds", "Transmission", "Calibration",
                                    "Settings"};
static const char *const styles[] = {"Press", "Hold", "Toggle"};
static const char *const presets[] = {"Street", "Sport", "Cruise", "Drift",
                                      "Custom"};
static const int dots[16][2] = {{64, 29},   {109, 44},  {133, 86},  {151, 122},
                                {133, 155}, {113, 190}, {379, 29},  {335, 44},
                                {310, 86},  {291, 122}, {311, 155}, {329, 190},
                                {26, 124},  {415, 124}, {195, 240}, {247, 240}};
static void picture(int i, int x, int y, int w, int h, double angle) {
#ifdef _WIN32
  static HBITMAP bits[13];
  static HDC src;
  if (!src)
    src = CreateCompatibleDC(dc);
  if (!bits[i])
    bits[i] = LoadBitmapW(GetModuleHandleW(NULL), MAKEINTRESOURCEW(200 + i));
  if (!bits[i])
    return;
  HGDIOBJ old = SelectObject(src, bits[i]);
  BITMAP b;
  GetObjectW(bits[i], sizeof b, &b);
  POINT pt[3];
  double a = angle * .01745329252;
  for (int k = 0; k < 3; k++) {
    int dx = k == 1 ? w : -w, dy = k == 2 ? h : -h;
    pt[k].x = 2 * x + w + lround(dx * cos(a) - dy * sin(a));
    pt[k].y = 2 * y + h + lround(dy * cos(a) + dx * sin(a));
  }
  if (i != 5 || !paint_rim(pt))
    PlgBlt(dc, pt, src, 0, 0, b.bmWidth, b.bmHeight, NULL, 0, 0);
  SelectObject(src, old);
#else
  printf("<image href='art%d.png' x='%d' y='%d' width='%d' height='%d' "
         "preserveAspectRatio='none' transform='rotate(%.3f %d %d)'/>",
         i, x, y, w, h, angle, x + w / 2, y + h / 2);
#endif
}
static void hit(int x, int y, int w, int h, int id, int arg) {
  areas[used++] = (Hit){x, y, w, h, id, arg};
}
static int locate(int x, int y) {
  for (int i = used - 1; i >= 0; i--) {
    Hit a = areas[i];
    if (x >= a.x && y >= a.y && x < a.x + a.w && y < a.y + a.h)
      return i;
  }
  return -1;
}
static void panel(int x, int y, int w, int h, bool accent) {
  box(x, y, w, h, 15, accent ? 0x668929 : LINE);
  box(x + 1, y + 1, w - 2, h - 2, 14, PANEL);
  for (int j = 0; j < 12; j++)
    box(x + 12, y + 1 + j * 3, w - 24, 3, 0, PANEL + (12 - j) * 0x010101);
  if (accent)
    box(x + 22, y, w / 3, 2, 1, AQUA);
}
static void btn(int x, int y, int w, int id, int arg, const char *name,
                bool on) {
  bool over = hover == used;
  hit(x, y, w, 37, id, arg);
  box(x, y, w, 37, 8, on ? AQUA : over ? 0x76973c : 0x43494a);
  box(x + 1, y + 1, w - 2, 35, 7, on ? AQUA : over ? 0x333d30 : WELL);
  label(x + w / 2, y + 9, 14, on ? BG : INK, 1, 1, name);
}
static void meter(int x, int y, int w, const char *title, float v,
                  bool signed_axis, int color, bool valid) {
  char buf[32];
  snprintf(buf, sizeof buf, signed_axis ? "%+.1f%%" : "%.1f%%", v * 100);
  label(x, y, 14, MUTED, 1, 0, title);
  label(x + w, y, 15, color, 1, 2, valid ? buf : "--");
  box(x, y + 26, w, 9, 4, LINE);
  if (!valid)
    return;
  int start = signed_axis ? w / 2 : 0;
  int end = start + (int)lround(v * (w - start));
  if (end != start)
    box(x + (end < start ? end : start), y + 26, abs(end - start), 9, 4, color);
  if (signed_axis)
    line(x + start, y + 24, x + start, y + 37, 2, INK);
}
static void hardware(int x, int i, const char *name, const char *description,
                     bool ok) {
  panel(x, 105, 348, 92, 0);
  picture(i, x + 10, 117, 111, 66, 0);
  label(x + 138, 119, 19, INK, 1, 0, name);
  dot(x + 144, 165, 4, ok ? AQUA : MUTED);
  label(x + 156, 155, 14, ok ? AQUA : MUTED, 0, 0, description);
}
static void choices(int x, int y, int w) {
  for (int i = 0; i < 5; i++)
    btn(x + i * w, y, w - 7, PRE, i, presets[i], preset == i);
}
static void wheelview(float angle) {
  int x = 452, y = 405;
  dot(x, y, 162, 0x0b0e0e);
  for (int i = -55; i <= 55; i++) {
    double r = i * .04;
    int k = i % 5 ? 151 : 143;
    line(x + sin(r) * k, y - cos(r) * k, x + sin(r) * 157, y - cos(r) * 157, 2,
         i ? 0x586361 : AQUA);
  }
  picture(5, x - 132, y - 88, 264, 176, angle);
  char b[32];
  snprintf(b, sizeof b, "%+.1f deg", angle);
  box(362, 540, 180, 34, 8, 0x111613);
  label(x, 542, 20, INK, 1, 1, wheel ? b : "--");
}
static const char *action_name(int i, char *buf) {
  if (i < CUSTOM)
    return titles[i];
  snprintf(buf, 48, "Custom %02d", i - CUSTOM + 1);
  return buf;
}
static const char *input_name(int i, char *buf) {
  if (!i)
    return "Unbound";
  if (i <= 128)
    snprintf(buf, 48, "Button %d", i);
  else if (i <= 160) {
    static const char *const names[] = {"N", "NE", "E", "SE",
                                        "S", "SW", "W", "NW"};
    snprintf(buf, 48, "Hat %d %s", (i - 129) / 8 + 1, names[(i - 129) % 8]);
  } else {
    static const char *const axes[] = {"Y",  "Z",        "Rx",      "Ry",
                                       "Rz", "Slider 1", "Slider 2"};
    snprintf(buf, 48, "%s %c", axes[(i - 161) / 2], i % 2 ? '-' : '+');
  }
  return buf;
}
static const char *output_name(int target, char *buf) {
  if (target <= LOOK_R)
    return targets[target];
  int k = target - KEY_BASE;
  if ((k >= 65 && k <= 90) || (k >= 48 && k <= 57))
    snprintf(buf, 48, "Key %c", k);
  else if (k >= 112)
    snprintf(buf, 48, "F%d", k - 111);
  else if (k >= 96)
    snprintf(buf, 48, "Num %d", k - 96);
  else {
    const char *special[41] = {[8] = "Backspace", [9] = "Tab",   [13] = "Enter",
                               [16] = "Shift",    [17] = "Ctrl", [27] = "Esc",
                               [32] = "Space",    [37] = "Left", [38] = "Up",
                               [39] = "Right",    [40] = "Down"};
    return k <= 40 && special[k] ? special[k] : "Key";
  }
  return buf;
}
static void binding_page(void) {
  char b[60], a[60];
  panel(228, 216, 480, 501, 0);
  label(248, 233, 18, INK, 1, 0, "KS layout");
  label(686, 237, 14, AQUA, 1, 2,
        button ? input_name(button, b) : "Press a control");
  picture(5, 246, 279, 442, 272, 0);
  for (int j = 1; j <= 16; j++) {
    int x = 246 + dots[j - 1][0], y = 279 + dots[j - 1][1], index = -1;
    for (int k = 0; k < ACTIONS; k++)
      if (maps.row[k].spot == j)
        index = k;
    bool lit = index >= 0 && held.down[maps.row[index].input];
    hit(x - 15, y - 15, 30, 30, SPOT, j);
    if (lit)
      dot(x, y, 19, 0x6b9723);
    if (index < 0 && j != spot && j <= 12) {
      dot(x + 10, y - 10, 3, 0x7c8589);
      continue;
    }
    dot(x, y, 13, lit ? AQUA : j == spot ? GOLD : index >= 0 ? INK : LINE);
    dot(x, y, 10, lit ? AQUA : BG);
    snprintf(b, sizeof b, "%d", j);
    label(x, y - 7, 11, lit ? BG : INK, 1, 1, b);
  }
  Binding r = maps.row[selected];
  label(248, 560, 16, AQUA, 1, 0, action_name(selected, b));
  if (learning)
    label(468, 561, 14, GOLD, 1, 1, "Listening...");
  label(688, 561, 14, INK, 1, 2, input_name(r.input, b));
  btn(247, 590, 141, LEARN, 0, learning ? "Cancel" : "Learn input", learning);
  btn(396, 590, 140, CLEAR, 0, "Clear", 0);
  btn(544, 590, 144, RESETONE, 0, "Reset action", 0);
  label(248, 641, 13, MUTED, 0, 0,
        "Choose an action and press one wheel control.");
  label(248, 661, 13, MUTED, 0, 0,
        "Click its position to link a live highlight.");
  label(248, 685, 13, INK, 0, 0,
        "Rear markers are optional. Esc cancels learning.");
  panel(724, 216, 574, 501, 0);
  label(744, 233, 17, INK, 1, 0, "Wheel assignments");
  snprintf(b, sizeof b, "%d - %d of %d", firstRow + 1, firstRow + 8, ACTIONS);
  label(1164, 236, 13, MUTED, 0, 2, b);
  btn(1176, 226, 48, UP, 0, "Up", 0);
  btn(1230, 226, 57, DOWN, 0, "Down", 0);
  for (int j = 0; j < 8; j++) {
    int i = firstRow + j, y = 275 + j * 38;
    Binding row = maps.row[i];
    hit(736, y, 550, 36, CHOOSE, i);
    box(736, y, 550, 35, 6,
        held.down[row.input] ? 0x445723
        : i == selected      ? 0x2c3b21
        : hover == used - 1  ? LINE
                             : WELL);
    label(747, y + 8, 14, i == selected ? AQUA : INK, 1, 0, action_name(i, b));
    label(906, y + 8, 13, MUTED, 0, 0, input_name(row.input, a));
    label(1041, y + 8, 13, INK, 0, 0,
          i ? output_name(row.target, b) : "Internal");
    label(1273, y + 8, 13, MUTED, 0, 2, i ? styles[row.behavior] : "Press");
  }
  if (selected) {
    btn(742, 590, 168, OUTPUT, 0, output_name(r.target, b), 0);
    btn(919, 590, 152, KEYBOARD, 0, keyCapture ? "Press key..." : "Keyboard",
        keyCapture);
    btn(1080, 590, 199, BEHAVIOR, 0, styles[r.behavior], 0);
  } else
    label(746, 598, 14, INK, 0, 0,
          "Press at neutral to enable driving. Press again to pause.");
  btn(742, 652, 168, RESETALL, 0, "Restore defaults", 0);
  label(929, 653, 13, MUTED, 0, 0, "Click output to cycle pad controls.");
  label(929, 674, 13, MUTED, 0, 0, "Wheel over list to scroll. Esc cancels.");
}
static void tune(int n, int x, int y, int w) {
  const Field *f = fields + n;
  char b[32];
  if (f->hi == 1) {
    snprintf(b, sizeof b, "%s", values[n] ? "On" : "Off");
  } else
    snprintf(b, sizeof b, "%d%s", values[n], f->unit);
  label(x, y, 14, INK, 0, 0, f->label);
  int left = x + 185, len = w - 280;
  int p = left + len * (values[n] - f->lo) / (f->hi - f->lo);
  line(left, y + 10, left + len, y + 10, 5, LINE);
  if (p > left)
    line(left, y + 10, p, y + 10, 5, AQUA);
  dot(p, y + 10, 7, drag == n ? INK : AQUA);
  label(x + w, y, 14, INK, 1, 2, b);
  hit(left - 9, y - 9, len + 18, 38, SLIDER, n);
}
#include "curve.h"
static void draw(void) {
  used = 0;
  char b[160];
  box(0, 0, WIDTH, HEIGHT, 0, BG);
  picture(0, 8, 1, 481, 88, 0);
  picture(1, 890, 0, 430, 89, 0);
  box(889, 0, 12, 89, 0, BG);
  label(515, 32, 19, INK, 1, 0, "Control Center");
  label(681, 35, 14, AQUA, 1, 0, "v0.8.2");
  line(0, 89, 1320, 89, 1, 0x74932f);
  box(0, 92, 210, 708, 0, 0x0d1012);
  picture(2, 0, 555, 210, 245, 0);
  for (int j = 0; j < 7; j++) {
    int y = 108 + j * 60;
    hit(7, y, 197, 52, NAV, j);
    if (page == j || hover == used - 1) {
      box(7, y, 197, 52, 9, page == j ? 0x293a1b : WELL);
      box(7, y + 6, 4, 40, 2, AQUA);
    }
    picture(6 + j, 22, y + 12, 30, 27, 0);
    label(65, y + 14, 16, page == j ? AQUA : INK, 1, 0, pages[j]);
  }
  label(22, 536, 12, MUTED, 1, 0, "PROFILE");
  label(22, 555, 14, INK, 1, 0, activeName);
  hardware(228, 3, "MOZA R9", wheel ? "Connected" : "Disconnected", wheel);
  hardware(589, 4, "SR-P pedals", pedals ? "Connected" : "Disconnected",
           pedals);
  hardware(950, 5, "KS layout",
           !wheel   ? "Base offline"
           : button ? "Input detected"
                    : "Via R9 base",
           wheel && button);
  Values u = {0}, v = {0};
  if (calibrated)
    u = rawvalues(raw, cal);
  else
    u = (Values){(raw.x - 32768) / 32768.f, raw.g / 65535.f, raw.b / 65535.f};
  if (!wheel)
    u.x = 0;
  if (!pedals)
    u.g = u.b = 0;
  v = calibrated ? shape(u, settings()) : u;
  if (streaming)
    v.x = readback / 32767.f;
  float angle = u.x * values[0] * .5f;
  const char *state = drive >= 0 && drive < 10 ? modes[drive] : "Setup preview";
  if (page == 0) {
    panel(228, 216, 655, 370, 1);
    dot(253, 243, 5, drive == 9 ? AQUA : GOLD);
    label(268, 232, 17, INK, 1, 0, state);
    wheelview(angle);
    label(852, 235, 14, MUTED, 1, 2,
          liveConnected ? (applied<0?"SDL / Pending":applied?"SDL linked / Assist":"SDL linked")
          : drive >= 0  ? "Waiting for SDL"
                        : locked ? "Plugin mismatch" : "Runtime offline");
    box(642, 270, 217, 83, 11, 0x25311a);
    label(750, 279, 24, AQUA, 1, 1, "GTA Auto");
    label(750, 315, 13, INK, 0, 1, "Shared brake / reverse");
    meter(649, 373, 204, streaming ? "SDL steering" : "Preview", v.x, 1, AQUA,
          wheel);
    meter(649, 437, 204, "Accelerator", v.g, 0, AQUA, pedals);
    meter(649, 501, 204, "Brake", v.b, 0, GOLD, pedals);
    panel(899, 216, 399, 161, 0);
    label(918, 232, 18, INK, 1, 0, "Driving presets");
    choices(912, 271, 76);
    label(918, 326, 13, MUTED, 0, 0, "Presets keep travel. Save to apply.");
    panel(899, 392, 399, 194, 0);
    label(918, 411, 18, INK, 1, 0, "Quick actions");
    btn(916, 450, 174, NAV, 5, "Calibration", !calibrated);
    btn(1105, 450, 174, NAV, 3, "Keybinds", 0);
    btn(916, 505, 174, NAV, 6, "Profiles", 0);
    btn(1105, 505, 174, NAV, 1, "Tune steering", 0);
    history();
    panel(899, 601, 399, 116, 1);
    bool current=streaming && haveTime && drive==9;
    label(917,612,15,INK,1,0,"Wheel read to SDL");
    label(1275,613,12,current?AQUA:GOLD,1,2,current?"LIVE / ms":displayTime.count?"LAST / ms":"WAITING");
    const char *reason = drive<0 ? (locked?"Check ASI version and mods folder":"Start GTA through VODKA")
        : !liveConnected ? "Waiting for SDL attachment"
        : drive!=9 ? state : !streaming ? "Waiting for SDL axis updates" : "Collecting timing samples...";
    if(displayTime.count){
      snprintf(b,sizeof b,"Avg %.2f    P95 %.2f    Peak %.2f",displayTime.avg*.001,displayTime.p95*.001,displayTime.max*.001);
      label(917,638,15,current?AQUA:INK,1,0,b);
      snprintf(b,sizeof b,"Next poll max %.2f ms   Mismatch %u / %u",displayTime.next*.001,displayTime.mismatch,displayTime.pairs);
      label(917,662,13,displayTime.mismatch?GOLD:MUTED,0,0,b);
      label(917,685,12,current?MUTED:GOLD,0,0,current?"DirectInput read to SDL submission":reason);
    }else{
      label(917,645,14,INK,1,0,reason);
      label(917,675,13,MUTED,0,0,drive<0&&locked?"Open the app beside SlimeSteers.asi":
           drive==3?"Return focus to GTA":drive==9?"Keep GTA focused for two seconds":
           calibrated?"Calibration loaded":"Check calibration");
    }
    (void)applied;
  } else if (page == 3)
    binding_page();
  else {
    panel(228, 216, 648, 501, 0);
    panel(891, 216, 407, 501, 1);
    label(250, 232, 21, INK, 1, 0, pages[page]);
    if (page == 1 || page == 2) {
      if (page == 1) {
        choices(251, 270, 121);
        btn(642, 228, 209, RESTORE_STEER, 0, "Restore previous", 0);
        int indices[] = {0, 1, 2, 3, 4, 5, 6, 7, 22};
        for (int i = 0; i < 9; i++)
          tune(indices[i], 253, 321 + i * 37, 594);
        const char *classic[] = {"Linear", "Cruise 540", "Direct 360",
                                 "Micro 360"};
        label(254, 671, 13, MUTED, 1, 0, "Classic");
        for (int i = 0; i < 4; i++)
          btn(329 + 131 * i, 661, 122, PRE, 5 + i, classic[i], preset == 5 + i);
        curve(u);
      } else {
        for (int i = 0; i < 8; i++)
          tune(8 + i, 253, 292 + 51 * i, 594);
        picture(4, 983, 280, 218, 160, 0);
        meter(918, 466, 350, "Accelerator", v.g, 0, AQUA, pedals);
        if (pedals) {
          int start = 918 + 350 * unit(u.g);
          line(start, 487, start, 506, 2, INK);
        }
        meter(918, 547, 350, "Brake", v.b, 0, GOLD, pedals);
        if (pedals) {
          int start = 918 + 350 * unit(u.b);
          line(start, 568, start, 587, 2, INK);
        }
        label(918, 609, 13, INK, 0, 0,
              "White tick shows pedal travel before tuning.");
        label(918, 635, 13, MUTED, 0, 0,
              "Higher curves soften initial pedal response.");
      }
    } else if (page == 4) {
      label(252, 303, 26, AQUA, 1, 0, "GTA Auto");
      label(252, 360, 16, INK, 0, 0, "Accelerator sends RT. Brake sends LT.");
      label(252, 396, 15, MUTED, 0, 0,
            "Holding LT at a stop can put the vehicle in reverse.");
      label(252, 434, 15, MUTED, 0, 0,
            "Gear, speed and seat state are unavailable to this plugin.");
      label(252, 472, 15, MUTED, 0, 0,
            "Use the handbrake at a stop and release the brake pedal.");
      btn(252, 537, 210, CHOOSE, PARK, "Bind handbrake", 1);
      btn(480, 537, 202, CHOOSE, ARM, "Bind driving toggle", 0);
      label(252, 621, 14, GOLD, 0, 0,
            "Manual D / R needs independent brake and gear controls.");
      picture(5, 926, 287, 336, 208, 0);
      label(1095, 537, 16, INK, 1, 1, "Handbrake input");
      label(1095, 572, 20, AQUA, 1, 1, input_name(maps.row[PARK].input, b));
    } else if (page == 5) {
      const char *steps[] = {
          "Center the wheel and release both pedals.",
          "Hold the accelerator fully down.",
          "Release gas and press the brake to your maximum.",
          "Center and release both pedals. Confirm to save."};
      for (int i = 0; i < 4; i++) {
        int y = 306 + 62 * i;
        dot(279, y, 17, i == wiz.stage ? AQUA : LINE);
        snprintf(b, sizeof b, "%d", i + 1);
        label(279, y - 10, 14, i == wiz.stage ? BG : INK, 1, 1, b);
        label(315, y - 10, 16, i == wiz.stage ? INK : MUTED, 0, 0, steps[i]);
      }
      btn(257, 558, 231, CAPTURE, 0,
          wiz.stage == 3 ? "Confirm and save" : "Capture",
          !locked && wheel && pedals);
      btn(504, 558, 150, RESTART, 0, "Start over", 0);
      label(257, 630, 14, MUTED, 0, 0,
            locked ? "Close GTA before calibration."
                   : "Capture each step within one minute.");
      snprintf(b, sizeof b, "Wheel   %d      Gas   %d      Brake   %d", raw.x,
               raw.g, raw.b);
      label(916, 302, 15, INK, 1, 0, "DirectInput counts");
      label(916, 347, 14, MUTED, 0, 0, b);
      meter(916, 419, 355, "Wheel", u.x, 1, AQUA, wheel);
      meter(916, 493, 355, "Accelerator", u.g, 0, AQUA, pedals);
      meter(916, 567, 355, "Brake", u.b, 0, GOLD, pedals);
    } else {
      int indices[] = {21, 20, 16, 18, 19};
      for (int i = 0; i < 5; i++)
        tune(indices[i], 253, 294 + i * 52, 594);
      label(254, 559, 14, GOLD, 1, 0,
            "Restart GTA for guard, timing and event settings.");
      label(254, 594, 14, MUTED, 0, 0,
            "Guard off allows input on foot and in menus.");
      label(254, 626, 14, MUTED, 0, 0,
            "Ctrl + Shift + J locks wheel output with default keys.");
      btn(254, 662, 216, CHOOSE, ARM, "Bind driving toggle", 0);
      label(914, 237, 19, INK, 1, 0, "Driving profiles");
      btn(914, 289, 55, PREV, 0, "<", 0);
      btn(1219, 289, 55, NEXT, 0, ">", 0);
      snprintf(b, sizeof b, "%d / 8    %s", slot + 1,
               *slotName ? slotName : "Empty");
      label(1094, 298, 14, INK, 1, 1, b);
      label(914, 356, 14, MUTED, 0, 0, "Profile name");
      snprintf(b, sizeof b, "%s%s", profile, typing ? "_" : "");
      btn(914, 383, 360, NAME, 0, b, typing);
      btn(914, 445, 170, STORE, 0, "Save profile", 1);
      btn(1104, 445, 170, LOAD, 0, "Load profile", 0);
      btn(914, 492, 170, RENAME_PROFILE, 0, "Rename", 0);
      btn(1104, 492, 170, DUP_PROFILE, 0, "Duplicate", 0);
      label(914, 554, 14, MUTED, 0, 0,
            "Profiles include wheel mappings, steering");
      label(914, 577, 14, MUTED, 0, 0,
            "and pedals. Calibration stays with your rig.");
      label(914, 616, 14, INK, 1, 0,
            "Load, review, then Save changes to apply.");
    }
  }
  line(224, 737, 1297, 737, 1, LINE);
  dot(239, 766, 5, dirty ? GOLD : AQUA);
  label(253, 755, 14, dirty ? GOLD : INK, 1, 0, dirty ? "Unsaved" : "Saved");
  label(342, 756, 13, MUTED, 0, 0, status);
  btn(967, 747, 120, REVERT, 0, "Revert", 0);
  btn(1100, 747, 198, SAVE, 0, dirty ? "Save changes" : "Save settings", 1);
}
