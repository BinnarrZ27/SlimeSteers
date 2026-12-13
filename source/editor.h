// SPDX-License-Identifier: GPL-3.0-or-later
static void profile_path(wchar_t *f) {
  wchar_t part[48];
  swprintf(part, 48, L"SlimeSteers-Profile-%d.ini", slot + 1);
  path(f, part);
}
static void get_name(const wchar_t *fileName, char *s) {
  wchar_t b[24];
  GetPrivateProfileStringW(L"profile", L"name", L"", b, 24, fileName);
  for (int i = 0; i < 24; i++) {
    s[i] = b[i] < 128 ? (char)b[i] : '?';
    if (!b[i])
      break;
  }
}
static void slot_info(void) {
  wchar_t f[32768];
  profile_path(f);
  get_name(f, slotName);
  snprintf(profile, sizeof profile, "%s",
           slotName[0] ? slotName : "New profile");
}
static void load_settings(const wchar_t *f, bool profileOnly) {
  for (int i = 0; i < N; i++) {
    if (profileOnly && i >= 16 && i <= 21 && i != 20)
      continue;
    int v = (int)GetPrivateProfileIntW(L"steering", fields[i].key,
                                       fields[i].def, f);
    values[i] = (v >= fields[i].lo && v <= fields[i].hi) ? v : fields[i].def;
  }
  read_maps(&maps, f);
  get_name(f, activeName);
  if (!activeName[0])
    strcpy(activeName, "Current");
  preset = -1;
  spot = maps.row[selected].spot;
}
static bool write_settings(const wchar_t *temp, const char *name) {
  wchar_t data[100], k[40];
  values[17] = maps.row[PARK].input <= 128 ? maps.row[PARK].input : 0;
  for (int i = 0; i < N; i++) {
    swprintf(data, 100, L"%d", values[i]);
    if (!WritePrivateProfileStringW(L"steering", fields[i].key, data, temp) ||
        GetPrivateProfileIntW(L"steering", fields[i].key, -1, temp) !=
            (UINT)values[i])
      return false;
  }
  for (int i = 0; i < ACTIONS; ++i) {
    Binding r = maps.row[i];
    swprintf(k, 40, L"action%d", i);
    swprintf(data, 100, L"%d,%d,%d,%d", r.input, r.target, r.behavior, r.spot);
    if (!WritePrivateProfileStringW(L"bindings", k, data, temp))
      return false;
  }
  for (int i = 0; i < 24; i++) {
    data[i] = (unsigned char)name[i];
    if (!name[i])
      break;
  }
  if (!WritePrivateProfileStringW(L"profile", L"name", data, temp))
    return false;
  WritePrivateProfileStringW(NULL, NULL, NULL, temp);
  Bindings check;
  read_maps(&check, temp);
  return memcmp(&maps, &check, sizeof check) == 0;
}
static void save_profile(void) {
  wchar_t f[32768], temp[32768];
  profile_path(f);
  path(temp, L"SlimeSteers-profile.tmp");
  if (!*profile || profile[0] == ' ') {
    say("Type a profile name first.");
    return;
  }
  if (*slotName &&
      MessageBoxA(window, "Overwrite this profile slot?", "Slime Steers",
                  MB_YESNO | MB_DEFBUTTON2) != IDYES)
    return;
  if (!CopyFileW(ini, temp, FALSE) || !write_settings(temp, profile) ||
      !MoveFileExW(temp, f,
                   MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
    say("Could not save profile.");
    return;
  }
  strcpy(activeName, profile);
  dirty = true;
  slot_info();
  say("Profile stored. Save changes to apply it.");
}
static bool forced(int i) {
  int dst = maps.row[i].target;
  return i == ARM || i == ENTER || i == PHONE || i == PAUSE || i == MAP ||
         dst == 4 || dst == 7;
}
static void set_target(int t) {
  maps.row[selected].target = t;
  if (forced(selected))
    maps.row[selected].behavior = PRESS;
  dirty = true;
  keyCapture = false;
  say("Output changed. Save changes to apply.");
}
static void learn_input(int id) {
  button = id;
  if (!learning)
    return;
  int other = conflict(&maps, selected, id);
  if (other >= 0) {
    char a[48];
    snprintf(status, sizeof status,
             "Already bound to %s. Clear it or press another control.",
             action_name(other, a));
    return;
  }
  maps.row[selected].input = id;
  learning = false;
  dirty = true;
  say(maps.row[selected].target || !selected
          ? "Input assigned. Save changes to apply."
          : "Choose a pad output or press Keyboard.");
}
static void scroll_list(int delta) {
  firstRow += delta;
  if (firstRow < 0)
    firstRow = 0;
  if (firstRow > ACTIONS - 8)
    firstRow = ACTIONS - 8;
}
// Rename or duplicate the stored profile without writing staged tuning into it.
static void manage_slot(bool duplicate) {
  if (!*slotName) {
    say("Select a saved profile first.");
    return;
  }
  wchar_t src[32768], dest[32768], tmpName[32768], name[32];
  profile_path(src);
  int old = slot;
  if (duplicate) {
    for (slot = 0; slot < 8; slot++) {
      profile_path(dest);
      if (GetFileAttributesW(dest) == INVALID_FILE_ATTRIBUTES &&
          GetLastError() == ERROR_FILE_NOT_FOUND)
        break;
    }
    if (slot == 8) {
      slot = old;
      say("All eight slots are in use.");
      return;
    }
    swprintf(name, 32, L"Copy %d", slot + 1);
  } else {
    if (!*profile || *profile == ' ') {
      say("Type a new profile name first.");
      return;
    }
    for (int i = 0; i < 24; i++) {
      name[i] = (unsigned char)profile[i];
      if (!profile[i])
        break;
    }
    wcscpy(dest, src);
  }
  path(tmpName, L"SlimeSteers-profile.tmp");
  if (!CopyFileW(src, tmpName, FALSE) ||
      !WritePrivateProfileStringW(L"profile", L"name", name, tmpName) ||
      !MoveFileExW(tmpName, dest,
                   MOVEFILE_WRITE_THROUGH |
                       (duplicate ? 0 : MOVEFILE_REPLACE_EXISTING))) {
    slot = old;
    say("Could not update profile.");
    return;
  }
  if (!duplicate && !strcmp(activeName, slotName)) {
    strcpy(activeName, profile);
    dirty = true;
  }
  slot_info();
  say(duplicate ? "Copy saved. Edit the name and click Rename."
                : "Profile renamed.");
}
static void restore_steering(void) {
  wchar_t f[32768];
  path(f, L"SlimeSteers-Previous.ini");
  if (GetFileAttributesW(f) == INVALID_FILE_ATTRIBUTES) {
    say("No upgrade snapshot. Switch Precision off to use Classic.");
    return;
  }
  for (int i = 0; i < N; i++)
    if (i < 8 || i == 20 || i >= 22) {
      int v =
          GetPrivateProfileIntW(L"steering", fields[i].key, fields[i].def, f);
      values[i] = v < fields[i].lo || v > fields[i].hi ? fields[i].def : v;
    }
  strcpy(activeName, "Previous");
  preset = -1;
  dirty = true;
  say("Previous steering restored. Save to apply. Bindings and pedals "
      "unchanged.");
}
