# Building v0.8.2

Use a fresh checkout on Linux x86-64. The verified toolchain is Python 3, GCC with UBSan, and ziglang 0.14.1. Run from the project root.

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install ziglang==0.14.1
sh test.sh
python build.py
python tools/package.py
```

The tests simulate controls and timing and render dashboard states. The build cross-compiles two x64 Windows files into payload alongside the tracked default INI. The packager checks the version and hashes, creates a ZIP and checksum in dist, and never touches a game directory. A source checkout needs the build step before Install.cmd works. No Python is needed to run the packaged release.

Optional layout preview on Linux requires Pillow and CairoSVG. Run `python preview.py` for seven simulated pages in /tmp. Use authentic captures in release notes.

## Files

- source/plugin.c, core.h, pad.h, bindings.h and windows_io.h handle input. trace.h, timing.h and live.h handle diagnostics and the app connection.
- source/center.c, dashboard.h, display.h and editor.h implement the UI. The resource scripts consume the icon, bitmaps and raw wheel pixels under source.
- source/SDL3 contains headers. The runtime supplies SDL3.dll separately.
- payload/SlimeSteers.ini contains factory defaults only. Never build from a user's installed mods folder.

For this pass the clean build matched the original v0.8.2 EXE and ASI byte for byte. The installer in this tree removes a machine-specific lookup path. The original package remains separate.
