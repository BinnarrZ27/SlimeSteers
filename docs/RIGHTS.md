# Distribution review · private working notes

**Hold external distribution, including tester ZIPs, until these checks are cleared.** This is an inventory and release checklist, not legal clearance.

| Component | Evidence and next step |
| --- | --- |
| Slime Steers code | Existing ASI and Control Center have GPL-3.0-or-later notices. Keep LICENSE, authorship and dated change notices. Trace the earlier MOZA VI and supplied standalone ASI sources for original attribution and permission before release. SlimeyMan is the project credit, not a claim to all third-party work. |
| Binaries | Supply the exact corresponding preferred source, resource inputs and build/install scripts with every binary package. Preserve any required notices. Review compiler runtime exceptions, dependency terms and compatibility of the plugin linkage with the intended host. No proprietary runtime is bundled. |
| SDL headers | Bundled SDL 3.2.28 headers retain the zlib notice in source/SDL-LICENSE.txt (under Developer in the install ZIP). Preserve individual header notices including Khronos material. Mark any future changes. VODKA's SDL binary version is independent. |
| Art | Existing logo, icon and hardware illustrations are retained privately. Verify rights to wordmark, wheel, base, pedal and skyline artwork, including any upstream design files. Replace unclear third-party marks, especially the GTA logo embedded in city.bmp and reflected in the captures, before external distribution. Retake screenshots after changing artwork. Document origin and permissions for any game footage or music. |
| Platform | Check current Rockstar/Take-Two game and mod terms, VODKA terms and applicable platform rules before inviting testers. Never include game files, keys, launcher, external DLLs or downloads of those files. Do not promise online or anti-cheat compatibility. |

Review [GPLv3 sections 4–6](https://www.gnu.org/licenses/gpl-3.0.html#section6) and [SDL licensing](https://www.libsdl.org/license.php). An invite-only beta can still distribute software to other people. Do not impose a blanket no-redistribution condition on GPL recipients.

Packaging change, 2026-12-13 UTC — Removed the developer-specific F drive lookup from Install.cmd. Driving source, runtime configuration and binaries are unchanged.
