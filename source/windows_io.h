// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
static wchar_t ini[32768], logpath[32768], file[32768], tmp[32768],
    legacy[32768];
static int opt(const wchar_t *k, int def, int lo, int hi) {
  int n = (int)GetPrivateProfileIntW(L"steering", k, def, ini);
  return n < lo || n > hi ? def : n;
}
static void path(wchar_t *out, const wchar_t *name) {
  wcscpy(out, ini);
  wcscpy(wcsrchr(out, L'\\') + 1, name);
}
static bool readcal(const wchar_t *name, Cal *c) {
  FILE *f = _wfopen(name, L"rb");
  if (!f)
    return false;
  bool ok = decode(f, c);
  fclose(f);
  return ok;
}
static bool commit(Cal c) {
  if (!valid(c))
    return false;
  FILE *f = _wfopen(tmp, L"wb");
  if (!f)
    return false;
  bool ok = encode(f, c);
  if (fclose(f) != 0)
    ok = false;
  Cal check = {0};
  if (!ok || !readcal(tmp, &check) || checksum(check) != checksum(c))
    return false;
  wchar_t backup[32768];
  path(backup, L"SlimeSteers.cal.bak");
  Cal prev;
  if (readcal(file, &prev) && !CopyFileW(file, backup, FALSE))
    return false;
  return MoveFileExW(tmp, file,
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH);
}
static int oldval(const wchar_t *k) {
  return (int)GetPrivateProfileIntW(L"calibration", k, -1, legacy);
}
static bool load(Cal *a) {
  if (readcal(file, a)) {
    logline("Calibration loaded and checksum verified");
    return true;
  }
  if (GetFileAttributesW(file) == INVALID_FILE_ATTRIBUTES &&
      GetLastError() == ERROR_FILE_NOT_FOUND) {
    Cal c = {oldval(L"center"), oldval(L"gas_rest"), oldval(L"gas_end"),
             oldval(L"brake_rest"), oldval(L"brake_end")};
    if (valid(c) && commit(c)) {
      *a = c;
      logline("Imported verified v0.3 endpoint ranges");
      return true;
    }
  }
  logline("Calibration missing or invalid. Center and release, hold "
          "calibration chord 2 seconds.");
  return false;
}
typedef struct {
  GUID id;
  DWORD product;
  int count;
  bool must_poll;
  bool notified;
  IDirectInputDevice8A *dev;
} Device;
static BOOL CALLBACK scan_device(const DIDEVICEINSTANCEA *d, void *ctx) {
  Device *v = ctx;
  if (d->guidProduct.Data1 == v->product) {
    v->id = d->guidInstance;
    v->count++;
  }
  return DIENUM_CONTINUE;
}
static bool read_device(IDirectInput8A *di, HWND w, Device *v, DIJOYSTATE2 *st,
                        HANDLE event) {
  if (!v->dev) {
    v->count = 0;
    if (FAILED(IDirectInput8_EnumDevices(di, DI8DEVCLASS_GAMECTRL, scan_device,
                                         v, DIEDFL_ATTACHEDONLY)) ||
        v->count != 1)
      return false;
    if (FAILED(IDirectInput8_CreateDevice(di, &v->id, &v->dev, NULL)))
      return false;
    if (FAILED(IDirectInputDevice8_SetDataFormat(v->dev, &c_dfDIJoystick2)) ||
        FAILED(IDirectInputDevice8_SetCooperativeLevel(
            v->dev, w, DISCL_BACKGROUND | DISCL_NONEXCLUSIVE)))
      goto lost;
    DIDEVCAPS caps = {.dwSize = sizeof caps};
    v->must_poll = FAILED(IDirectInputDevice8_GetCapabilities(v->dev, &caps)) ||
                   (caps.dwFlags & DIDC_POLLEDDATAFORMAT);
    v->notified =
        event && !v->must_poll &&
        IDirectInputDevice8_SetEventNotification(v->dev, event) == DI_OK;
    if (FAILED(IDirectInputDevice8_Acquire(v->dev)))
      goto lost;
  }
  if ((!v->must_poll || SUCCEEDED(IDirectInputDevice8_Poll(v->dev))) &&
      SUCCEEDED(IDirectInputDevice8_GetDeviceState(v->dev, sizeof *st, st)))
    return true;
lost:
  IDirectInputDevice8_Unacquire(v->dev);
  if (v->notified)
    IDirectInputDevice8_SetEventNotification(v->dev, NULL);
  v->notified = false;
  IDirectInputDevice8_Release(v->dev);
  v->dev = NULL;
  return false;
}

static bool paths(HMODULE self) {
  DWORD n = GetModuleFileNameW(self, ini, 32768);
  if (!n || n > 32720 || !wcsrchr(ini, L'\\'))
    return false;
  wcscpy(wcsrchr(ini, L'\\') + 1, L"SlimeSteers.ini");
  path(file, L"SlimeSteers.cal");
  path(tmp, L"SlimeSteers.cal.tmp");
  path(legacy, L"moza_vi_legacy.ini");
  path(logpath, L"SlimeSteers.log");
  return true;
}
static Config read_config(void) {
  Config cfg = {0};
  cfg.gain = opt(L"sensitivity", 100, 10, 300) / 100.f *
             opt(L"base_rotation", 900, 90, 2700) /
             opt(L"rotation", 360, 90, 2700);
  if (opt(L"invert", 0, 0, 1))
    cfg.gain = -cfg.gain;
  cfg.dead = opt(L"deadzone", 0, 0, 30) / 100.f;
  cfg.power = opt(L"linearity", 100, 50, 250) / 100.f;
  cfg.limit = opt(L"max_output", 100, 5, 100) / 100.f;
  cfg.gas = opt(L"gas_sensitivity", 100, 10, 300) / 100.f;
  cfg.brake = opt(L"brake_sensitivity", 100, 10, 300) / 100.f;
  cfg.gd = opt(L"gas_deadzone", 2, 0, 30) / 100.f;
  cfg.bd = opt(L"brake_deadzone", 2, 0, 30) / 100.f;
  cfg.ms = opt(L"smoothing_ms", 0, 0, 150);
  cfg.guard = opt(L"pedal_guard", 1, 0, 1);
  cfg.gas_full = opt(L"gas_full", 100, 50, 100) / 100.f;
  cfg.brake_full = opt(L"brake_full", 100, 50, 100) / 100.f;
  cfg.gas_curve = opt(L"gas_curve", 100, 50, 250) / 100.f;
  cfg.brake_curve = opt(L"brake_curve", 100, 50, 250) / 100.f;
  cfg.lift = opt(L"steer_lift", 0, 0, 25) / 100.f;

  cfg.anti = opt(L"anti_deadzone", 0, 0, 25) / 100.f;
  cfg.micro = opt(L"micro_center", 0, 0, 1);
  cfg.cross = opt(L"cross_assist", 0, 0, 1);
  cfg.strength = opt(L"cross_strength", 100, 1, 120);
  cfg.width = opt(L"micro_width", 100, 25, 200);
  cfg.center_gain = opt(L"center_gain", 100, 50, 150);
  cfg.corner_gain = opt(L"corner_gain", 100, 65, 135);
  cfg.precision = opt(L"precision", 0, 0, 1);
  return cfg;
}
