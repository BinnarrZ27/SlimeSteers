// SPDX-License-Identifier: GPL-3.0-or-later
// Static response by absolute travel. Dynamic crossings are in the history.
static int curveX = 916, curveY = 318, curveW = 356, curveH = 136;
static float curve_at(float t) {
  Config c = settings();
  return fabsf(shape((Values){.x = t * values[1] / values[0]}, c).x);
}
static void curve(Values u) {
  char b[100];
  label(914, 235, 18, INK, 1, 0, "Response");
  btn(1100, 228, 175, SLIDER, 29, values[29] ? "Precision on" : "Classic 0.7",
      values[29]);
  label(915, 282, 13, MUTED, 0, 0, "Drag the dots to tune center and corners");
  int x = curveX, y = curveY, w = curveW, h = curveH;
  box(x, y, w, h, 7, BG);
  for (int i = 1; i < 4; i++) {
    line(x + w * i / 4, y, x + w * i / 4, y + h, 1, LINE);
    line(x, y + h * i / 4, x + w, y + h * i / 4, 1, LINE);
  }
  line(x, y + h, x + w, y, 1, 0x576369);
  int prev = y + h;
  for (int i = 1; i <= 120; i++) {
    int py = y + h - lroundf(h * curve_at(i / 120.f));
    line(x + w * (i - 1) / 120, prev, x + w * i / 120, py, 2, AQUA);
    prev = py;
  }
  for (int j = 0; j < 2; j++) {
    float t = j ? .75f : .25f;
    int px = x + w * t, py = y + h - lroundf(h * curve_at(t));
    dot(px, py, 8, AQUA);
    dot(px, py, 5, BG);
    hit(px - 16, py - 16, 32, 32, CURVE, 27 + j);
  }
  if (wheel && calibrated) {
    float t = unit(fabsf(u.x) * values[0] / values[1]);
    int px = x + w * t, py = y + h - lroundf(h * curve_at(t));
    line(px, y + h, px, py, 1, GOLD);
    dot(px, py, 5, GOLD);
  }
  label(917, 462, 12, MUTED, 0, 0, "0");
  label(1094, 462, 12, MUTED, 0, 1, "Wheel angle");
  snprintf(b, sizeof b, "%.0f deg", values[1] * .5);
  label(1272, 462, 12, MUTED, 0, 2, b);
  tune(27, 914, 492, 360);
  tune(28, 914, 531, 360);
  tune(25, 914, 570, 360);
  tune(26, 914, 609, 360);
  btn(914, 656, 172, SLIDER, 23,
      values[23] ? "Micro center on" : "Micro center off", values[23]);
  btn(1099, 656, 176, SLIDER, 24,
      values[24] ? "Cross Assist on" : "Cross Assist off", values[24]);
}
static bool zoom;
static int trace_y(float n) {
  return 675 - lroundf(27 * fminf(1, fmaxf(-1, n * (zoom ? 5 : 1))));
}
static void history(void) {
  panel(228, 601, 655, 116, 1);
  hit(228, 601, 655, 116, ZOOM, 0);
  label(246, 616, 14, INK, 1, 0, zoom ? "Center  5x" : "History  1x");
  char b[80];
  int last = (sample + 74) % 75;
  snprintf(b, sizeof b, "Wheel   %+.1f%%", physical[last] * 100);
  label(360, 617, 13, 0x67d8ff, 1, 0, wheel ? b : "Wheel   --");
  snprintf(b, sizeof b, "%s   %+.1f%%", streaming ? "Sent" : "Preview",
           samples[last] * 100);
  label(538, 617, 13, AQUA, 1, 0, wheel ? b : "Preview   --");
  snprintf(b, sizeof b, "SDL   %+.1f%%", observed[last] * 100);
  label(849, 617, 13, GOLD, 1, 2, streaming ? b : "SDL   --");
  box(248, 645, 610, 59, 6, BG);
  line(251, 675, 854, 675, 1, LINE);
  for (int j = 0; j < (streaming ? 3 : 2); j++) {
    float *series = j == 0 ? physical : j == 1 ? samples : observed;
    for (int i = 1; i < 75; i++) {
      int a = (sample + i - 1) % 75, z = (a + 1) % 75;
      if (j == 2 && (!available[a] || !available[z]))
        continue;
      line(253 + 8 * (i - 1), trace_y(series[a]), 253 + 8 * i,
           trace_y(series[z]), j == 2 ? 1 : 2,
           j == 0   ? 0x67d8ff
           : j == 1 ? AQUA
                    : GOLD);
    }
  }
}
