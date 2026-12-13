# Slime Steers 0.8.2 · Monitor visibility fix

Private packaging revision, 2026-12-13 UTC — Removed the workstation-specific drive hint from the installer. Added source packaging and release documentation. Runtime binaries unchanged.

- Overview always shows Wheel read to SDL. Waiting states explain the missing data. Last readings stay visible during focus loss and disarming while the runtime remains open.
- Keep the shared mapping handle open in the game. Check for a missing link between the ASI and app. Upgrade both files together.
- Steering, timing calculations, calibration and assignments are unchanged. No force feedback.
- Verified dashboard state rendering using synthetic data and built Windows x64 binaries. Actual Windows IPC and VODKA operation require a rig test.

# Slime Steers 0.8.1 · Input latency

Private Windows x64 test build. No new force effects, steering compensation or profile changes.

- The plugin reads the wheel after the pedals and publishes steering before sending keyboard events. An overrun now schedules a 0.5 ms minimum wait instead of another full period. Windows scheduling can take longer.
- Overview matches each raw position and command with its own SDL confirmation. The 0.8.0 display could compare different polls. This corrects the graph. It does not establish a one-poll delay in the game.
- Live average, P95, peak, readback interval and discrepancy counts run through a bounded diagnostic queue. The input handoff still uses the latest state. Logging and statistics run on a separate thread.
- Installer checks for locked binaries before changing files. Keep the matching ASI and Control Center together.

## What the tests show

All six scripted steering cases passed against the C processing code and mock SDL writes. At 900 physical, 180 virtual, Street 85/102, Micro width 100%, Cross strength 80%, anti-deadzone 7% and smoothing 0 ms, the 25 degree hold stayed fixed for one simulated second. The first centered sample sent zero. After reversing, requested angles of 0.1, 0.3 and 0.5 degrees produced approximately 1.65%, 5.49% and 7.69% command. That steep rise can feel abrupt. The 150 ms center rule clears Cross Assist direction history only. It does not delay neutral output.

Synthetic timestamps checked duplicate submissions, P95, mismatch detection and separate callback timing. The Linux suite also covered profile curves, binding releases, guard behavior and trace wrap. Windows x64 PE builds and preview layouts were checked locally. The preview uses simulated readings. Installer execution, R9 USB timing, actual SDL callbacks, frame pacing and in-game effects require Windows testing. No measured hardware latency or performance gain is claimed.

## Where additional delay could occur

VODKA 0.7.0 has separate SDL and GameInput workers with 1 ms and 8 ms sleeps respectively. These are scheduling intervals, not measured delays. The inspected left-stick path normalizes the axis and can merge other inputs. No explicit smoothing or interpolation was evident there. SDL commits virtual changes after its callback. A later readback confirms a value without indicating when GTA consumed it. No supported direct road-wheel steering interface or evidence establishing GTA's internal steering assist was found in the inspected path.

If the raw input settles but the sent value changes, inspect shaping and settings. If submission time spikes or paired values disagree, check the timing log. If both agree promptly, compare game animation, frame pacing and vehicle motion separately. A held steering angle keeps changing vehicle heading. At 30 FPS a frame lasts about 33.3 ms. A video alone cannot prove which downstream component caused lag.

- [VODKA SDL input](https://github.com/skuza-oss/vodka/blob/v0.7.0/crates/larp-hle/src/modules/gameinput/sdl.rs)
- [GameInput hub](https://github.com/skuza-oss/vodka/blob/v0.7.0/crates/larp-hle/src/modules/gameinput.rs)
- [SDL virtual updates, reference version 3.4.0](https://github.com/libsdl-org/SDL/blob/release-3.4.0/src/joystick/virtual/SDL_virtualjoystick.c#L723-L729)

## Runtime limits

VODKA v0.7.0 maps braking and reverse to a shared input. No reliable independent brake, direction, seat, road-wheel angle, speed or tire force channel was verified for this ASI. GTA Auto and guarded activation remain. The plugin sends no motor commands. A wheelbase spring pulls toward center, damping resists motion and friction adds drag. These effects alone cannot reproduce tire forces. Speed-based tuning and game-driven FFB are unavailable.

Runtime references

- [VODKA input mapping](https://github.com/skuza-oss/vodka/blob/v0.7.0/crates/larp-hle/src/modules/gameinput/mnk.rs)
- [VODKA mod loader](https://github.com/skuza-oss/vodka/blob/v0.7.0/apps/larp/src/mods.rs)

The KS image is an illustrative layout. Pair markers to your own DirectInput IDs. Very brief encoder pulses can still be missed or merged. Keyboard delivery depends on focus and input mode. No compatibility claim for LARP, multiplayer or VIper. The binaries are unsigned.

## Developer files

Developer includes the source, artwork, SDL headers and tests. Run python build.py from Developer with ziglang 0.14.1 to rebuild there. Use the release payload INI for defaults. On Linux run sh test.sh with GCC. Optional preview.py uses Pillow and CairoSVG. The Windows UI uses the system GDI+ library.
