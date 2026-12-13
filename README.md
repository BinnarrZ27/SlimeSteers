![Slime Steers by SlimeyMan. Install. Calibrate. Drive.](branding/banner.png)

# Slime Steers

> [!WARNING]
> **Experimental Beta — v0.8.2 · Windows x64 · VODKA**
>
> Steering precision near center, input responsiveness and hardware compatibility are still being refined. Testing so far covers one MOZA R9 setup with a KS wheel and SR-P pedals. Use offline only.

Slime Steers lets you drive in GTA VI with a steering wheel and separate pedals. Set your steering travel, bind the controls you use most and see how your physical input becomes a virtual controller command.

[Installation](#installation) · [Calibration](#calibration) · [Known limits](#known-limits) · [Build from source](docs/BUILD.md) · [Changelog](CHANGELOG.md)

## Behind the wheel

- **Steering** — Tune small corrections separately from cornering. Choose Street, Sport, Cruise or Drift, or save your own profile. Classic presets remain available.
- **Pedals** — Calibrate accelerator and brake endpoints and monitor both pedals independently.
- **Keybinds** — Learn detected buttons, paddles, hats and encoder inputs. Choose a keyboard or supported controller output and press, hold or toggle behavior where available.
- **Overview** — Compare wheel position, steering command and SDL readback. The timing panel keeps the last measured window when you leave the game.

![Control Center showing the physical wheel and the last measured SDL window](docs/images/overview.png)

*Actual v0.8.2 session after switching windows. LAST shows the previous sample window. The steering display has returned to setup preview. The numbers describe this session only.*

<details>
<summary>See the steering editor</summary>

![Steering editor showing a custom response curve and 180 degree travel](docs/images/steering.png)

*Actual v0.8.1 editor. The monitor update in v0.8.2 kept this steering page. The pictured settings are one driver's preference.*

</details>

## Hardware tested

| Device | Evidence from one Windows rig |
| --- | --- |
| MOZA R9 | Steering tested in game, with SDL readback |
| MOZA KS via R9 | Wheel inputs detected and assignments saved. Full control coverage remains open |
| MOZA SR-P on separate USB | Pedals used in game. Other connection arrangements need testing |

Other devices, firmware combinations and runtimes are unverified. Please [report a hardware result](.github/ISSUE_TEMPLATE/hardware.md) before adding compatibility claims.

## Installation

Check [GitHub Releases](https://github.com/BinnarrZ27/SlimeSteers/releases) for a **Windows x64 ZIP**. If no installer is listed, [build from source](docs/BUILD.md) first and use the ZIP generated in `dist`. GitHub’s **Code → Download ZIP** contains source files and requires compilation.

1. Close GTA VI, VODKA and both old and new Control Centers. Extract the entire package outside the game directory.
2. Run **Install.cmd** and confirm the existing `vodka-win64\mods` folder. Browse if detection misses it. Check the target before approving the backup.
3. Keep the backup folder beside `mods`. Optionally create a desktop shortcut. Open **Slime Steers.exe** from the selected folder.
4. For upgrades, check your saved calibration, profile and keybinds. Keep only one steering plugin loaded. For a fresh install, calibrate before launching GTA.

See [setup and rollback](START-HERE.txt) for the full procedure. Game files, VODKA and wheel drivers are separate prerequisites.

## Calibration

With the game closed, open **Calibration**. Click **Capture** at each step.

1. Center the wheel and release both pedals.
2. Hold the accelerator fully down.
3. Release the accelerator and press the brake to your normal maximum.
4. Center the wheel and release both pedals again. Choose **Confirm and save**.

Match **Pit House physical** to the actual rotation configured on your base. **Virtual travel** controls lock-to-lock travel in the mod. Start with Street and keep a known-good travel value. Save changes.

Launch via VODKA. With the game focused and the car parked, center the wheel, release both pedals and use the assigned driving toggle. Alternatively, hold both pedals about a quarter down for half a second, then release for half a second. Wait for **Driving active**. Disarm before exiting or opening menus.

## Known limits

- GTA Auto shares brake and reverse. Continuing to brake at a stop can reverse the car.
- Activation is manual. Automatic seat detection, independent gears and force feedback are unavailable.
- Wheel read to SDL measures the time from a completed wheel read through SDL submission. USB polling, game processing, animation and display time fall outside that interval.
- Very brief encoder pulses may be missed. Keyboard actions depend on focus. The Windows builds are unsigned.
- No multiplayer, VIper or other runtime compatibility is claimed. Testing is for offline use.

## FAQ

**Why does the steering wheel move in setup while the car stays still?** Setup preview shows the local curve. Check that the game has focus, SDL is linked and driving is active.

**What does LAST mean?** The monitor is showing an earlier measurement. WAITING provides the reason when samples are unavailable. For a version mismatch, check that the EXE and ASI came from the same package.

**Do I lose settings by upgrading?** The installer keeps existing configuration, calibration and profile slots. Use the matching backup for rollback. Never share your personal configuration as a release package.

## Roadmap

1. Compare repeated center crossings, quick holds and frame pacing on the reference rig.
2. Test clean installation, upgrades, disconnection and rollback on a second machine.
3. Expand the hardware matrix through a small opt-in beta after distribution review.

## Feedback

Use **Issues → New issue** and choose [bug](.github/ISSUE_TEMPLATE/bug.md), [feature](.github/ISSUE_TEMPLATE/feature.md) or [hardware](.github/ISSUE_TEMPLATE/hardware.md). Include the build, device connection, exact steps and expected result. Redact names, paths, serial numbers and private messages. Never attach game files, saves or credentials.

## Credits and license

Developed by **SlimeyMan**. The project code carries [GPL-3.0-or-later](LICENSE) notices. See [third-party notices and distribution review](docs/RIGHTS.md) for exceptions and open checks.

Unofficial fan project. No affiliation with or endorsement by Rockstar Games, Take-Two Interactive, MOZA Racing, VODKA or VIper. Product names and marks belong to their respective owners. Banner art is a promotional concept.
