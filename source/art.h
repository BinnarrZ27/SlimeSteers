// SPDX-License-Identifier: GPL-3.0-or-later
#ifdef _WIN32
// Native GDI+ draws the alpha wheel from immutable straight BGRA pixels.
typedef struct {
  UINT version;
  void *callback;
  BOOL background, codecs;
} Startup;
extern int WINAPI GdiplusStartup(ULONG_PTR *, const Startup *, void *);
extern void WINAPI GdiplusShutdown(ULONG_PTR);
extern int WINAPI GdipCreateBitmapFromScan0(int, int, int, int, BYTE *,
                                            void **);
extern int WINAPI GdipCreateFromHDC(HDC, void **);
extern int WINAPI GdipDrawImagePointsI(void *, void *, const POINT *, int);
extern int WINAPI GdipDeleteGraphics(void *);
extern int WINAPI GdipDisposeImage(void *);
static ULONG_PTR graphicsToken;
static void *rim;
static void art_start(void) {
  Startup s = {.version = 1};
  HRSRC r = FindResourceW(NULL, MAKEINTRESOURCEW(300), MAKEINTRESOURCEW(10));
  if (!r || SizeofResource(NULL, r) != 900 * 600 * 4 ||
      GdiplusStartup(&graphicsToken, &s, NULL))
    return;
  BYTE *p = LockResource(LoadResource(NULL, r));
  if (p)
    GdipCreateBitmapFromScan0(900, 600, 3600, 0x26200A, p, &rim);
}
static bool paint_rim(POINT *pt) {
  void *g = NULL;
  if (!rim || GdipCreateFromHDC(dc, &g))
    return false;
  int status = GdipDrawImagePointsI(g, rim, pt, 3);
  GdipDeleteGraphics(g);
  return status == 0;
}
static void art_end(void) {
  if (rim)
    GdipDisposeImage(rim);
  if (graphicsToken)
    GdiplusShutdown(graphicsToken);
}
#endif
