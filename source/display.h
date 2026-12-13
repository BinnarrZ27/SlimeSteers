// SPDX-License-Identifier: GPL-3.0-or-later
// Logical pixels. Tests draw the same cockpit to SVG without opening a window.
#define WIDTH 1320
#define HEIGHT 800
#define BG 0x090a09
#define PANEL 0x131719
#define WELL 0x202527
#define LINE 0x373e40
#define INK 0xf3f6f1
#define MUTED 0xa9b2b4
#define AQUA 0xb0ff13
#define GOLD 0xff986e
#define BLUE 0xc5ec89
#ifdef _WIN32
static HDC dc;
static COLORREF rgb(int c) { return RGB(c >> 16, (c >> 8) & 255, c & 255); }
static void box(int x, int y, int w, int h, int r, int c) {
  SelectObject(dc, GetStockObject(NULL_PEN));
  SelectObject(dc, GetStockObject(DC_BRUSH));
  SetDCBrushColor(dc, rgb(c));
  RoundRect(dc, x * 2, y * 2, (x + w) * 2 + 1, (y + h) * 2 + 1, r * 4, r * 4);
}
static void line(int x, int y, int a, int b, int w, int c) {
  HPEN p = CreatePen(PS_SOLID, 2 * w, rgb(c));
  HGDIOBJ old = SelectObject(dc, p);
  MoveToEx(dc, x * 2, y * 2, NULL);
  LineTo(dc, 2 * a, 2 * b);
  SelectObject(dc, old);
  DeleteObject(p);
}
static HFONT fonts[48][2];
static void label(int x, int y, int px, int c, int bold, int align,
                  const char *s) {
  HFONT *f = &fonts[px][bold];
  if (!*f)
    *f = CreateFontA(-2 * px, 0, 0, 0, bold ? 700 : 400, 0, 0, 0,
                     DEFAULT_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Segoe UI");
  SelectObject(dc, *f);
  SetBkMode(dc, TRANSPARENT);
  SetTextColor(dc, rgb(c));
  SetTextAlign(dc, TA_TOP | (align == 1   ? TA_CENTER
                             : align == 2 ? TA_RIGHT
                                          : TA_LEFT));
  TextOutA(dc, 2 * x, 2 * y, s, (int)strlen(s));
}
#else
static void box(int x, int y, int w, int h, int r, int c) {
  printf("<rect x='%d' y='%d' width='%d' height='%d' rx='%d' fill='#%06x'/>\n",
         x, y, w, h, r, c);
}
static void line(int x, int y, int a, int b, int w, int c) {
  printf("<path d='M%d %d L%d %d' stroke='#%06x' stroke-width='%d' "
         "stroke-linecap='round'/>\n",
         x, y, a, b, c, w);
}
static void label(int x, int y, int px, int c, int bold, int align,
                  const char *s) {
  printf("<text x='%d' y='%d' font-family='DejaVu Sans' font-size='%d' "
         "font-weight='%d' fill='#%06x' text-anchor='%s'>%s</text>\n",
         x, y + px, px, bold ? 700 : 400, c,
         align == 1   ? "middle"
         : align == 2 ? "end"
                      : "start",
         s);
}
#endif
static void dot(int x, int y, int r, int c) {
  box(x - r, y - r, 2 * r, 2 * r, r, c);
}
static void pill(int x, int y, int width, const char *s, int active) {
  box(x, y, width, 35, 7, active ? AQUA : LINE);
  label(x + width / 2, y + 8, 14, active ? BG : INK, 1, 1, s);
}
