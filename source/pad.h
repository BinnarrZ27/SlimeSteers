#include <SDL3/SDL.h>
// SDL enumerates the selected axes in gamepad order: left X, right X, LT, RT.
static SDL_VirtualJoystickDesc descriptor(void(SDLCALL *update)(void *),
                                          bool buttons) {
  SDL_VirtualJoystickDesc d;
  SDL_INIT_INTERFACE(&d);
  d.type = SDL_JOYSTICK_TYPE_GAMEPAD;
  d.naxes = 4;
  d.nbuttons = buttons ? 15 : 0;
  d.button_mask = buttons ? 0x7fff : 0;
  d.axis_mask = (1u << SDL_GAMEPAD_AXIS_LEFTX) |
                (1u << SDL_GAMEPAD_AXIS_RIGHTX) |
                (1u << SDL_GAMEPAD_AXIS_LEFT_TRIGGER) |
                (1u << SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);
  d.name = "Slime Steers";
  d.Update = update;
  return d;
}
static bool send_state(SDL_Joystick *j, uint64_t word, int look,
                       __typeof__(&SDL_SetJoystickVirtualAxis) setAxis,
                       __typeof__(&SDL_SetJoystickVirtualButton) setButton) {
  Sint16 axes[] = {(Sint16)word, (Sint16)(look * 32767), (Sint16)(word >> 16),
                   (Sint16)(word >> 32)};
  bool ok = true;
  for (int i = 0; i < 4; ++i)
    if (!setAxis(j, i, axes[i]))
      ok = false;
  if (setButton)
    for (int i = 0; i < 15; ++i)
      if (!setButton(j, i, (word >> (48 + i)) & 1))
        ok = false;
  if (!ok) {
    if (setButton)
      for (int i = 0; i < 15; i++)
        setButton(j, i, false);
    for (int i = 0; i < 4; i++)
      setAxis(j, i, i < 2 ? 0 : -32768);
  }
  return ok;
}
