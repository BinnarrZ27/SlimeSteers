// SPDX-License-Identifier: GPL-3.0-or-later
// Per-installation, per-session state. No disk writes on the sample thread.
#include <wctype.h>
typedef struct {
  volatile LONG mode, revision, axis, loaded, attached, command, delta,
      sampleMs, frameVersion, timingVersion, timingMs;
  volatile Timing timing;
} Live;
static Live *live;
static void connect_live(bool host) {
  if (live)
    return;
  DWORD hash = 2166136261u;
  for (const wchar_t *p = ini; *p; ++p)
    hash = (hash ^ (DWORD)towlower(*p)) * 16777619u;
  wchar_t name[80];
  swprintf(name, 80, L"Local\\SlimeSteers082_%08lx", hash);
  HANDLE h = host ? CreateFileMappingW(INVALID_HANDLE_VALUE, NULL,
                                       PAGE_READWRITE, 0, sizeof(Live), name)
                  : OpenFileMappingW(FILE_MAP_WRITE, FALSE, name);
  if (!h)
    return;
  live = MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, sizeof(Live));
  // Retain the named mapping handle for the ASI process lifetime.
  if (!host || !live) CloseHandle(h);
  if (host && live) {
    live->timingMs = live->sampleMs = 0;
    live->timingVersion = live->frameVersion = 0;
    InterlockedExchange(&live->mode, 0);
    InterlockedExchange(&live->attached, 0);
    InterlockedExchange(&live->loaded, -1);
  }
}
