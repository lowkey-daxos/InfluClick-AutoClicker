# InfluClick

Ultra `fast auto clicker` for Windows 10/11. (C++20, Dear ImGui, DirectX 11, `SendInput`).

![InfluClick](docs/screenshot.png)

> **Not a game cheat.** InfluClick is a general desktop automation tool. Using it
> in online games or services whose rules forbid automation can get your account
> banned. Use it only where automation is allowed.

## What it does

- **1-1000 CPS.** High-resolution timer, real `SendInput` mouse events and a short
  spin-wait, because `Sleep()` is not precise enough at high click rates.
- **Left or right button.** Pick the button once and the target window never has
  to know the difference.
- **Jitter.** 1-50% timing variation with gaussian noise plus a slow drift, so the
  intervals vary instead of repeating a fixed delay.
- **Global hotkey.** `F6` by default, rebindable to almost any key.
- **Live feedback.** Current CPS and a rolling graph, so you can see what the
  clicker is actually doing.
- **Doesn't click itself.** The clicker pauses while the mouse is over the
  InfluClick window.
- **Portable.** One static exe, no installer, no driver, no DLL injection and no
  network code.

## Requirements

Windows 10/11. The exe has no runtime dependencies. To build it you need Visual
Studio 2022+ with the *Desktop development with C++* workload, or MinGW-w64 with
`g++`; `build.bat` can download a portable MinGW-w64 if neither is present.

## Build

Just run **`build.bat`** (double-click or from a terminal):

- the first build downloads Dear ImGui 1.91.9 into `third_party\imgui`,
- if no compiler is found it offers to download a portable MinGW-w64 into `tools\`
  (one-time, about 250 MB),
- the result is `InfluClick.exe` in the project folder (static, no extra DLLs or
  redistributables).

`build.bat nopause` skips the final pause, `build.bat clean` removes the build
output, and `build.bat clean all` also removes the downloaded ImGui and MinGW.

### CMake (optional)

```
cmake -S . -B build -G Ninja
cmake --build build
```

## Project layout

```
build.bat              one-click build (MSVC or MinGW)
CMakeLists.txt         optional CMake build
SECURITY.md            security policy
.github/               CI workflow
src/
  app.h                shared state and declarations
  main.cpp             WinMain, the UI and the main loop
  clicker.cpp          clicker thread and hotkey thread
  graphics.cpp         DirectX 11, DPI, window procedure and theme
  util.cpp             logging and key names
  app.rc               resources: icon, manifest, version info
  app.manifest
  app.ico
docs/                  screenshots and benchmarks
```

The app writes `influclick_log.txt` next to the exe. There is no settings file;
ImGui's own ini file is disabled.

## Using it

1. Set the target speed with the slider or type a number.
2. Pick the left or right mouse button.
3. Leave jitter on if you want uneven timing, or set it to 1% for a very stable
   stream.
4. Choose a hotkey and press **START**, or press the hotkey from anywhere.
5. Move the mouse where you want it to click. Moving it over the InfluClick
   window pauses the clicker.

## How it works

The clicker runs in its own high-priority thread and sends real mouse input with
`SendInput`. It uses `QueryPerformanceCounter` and a short spin-wait, because
`Sleep()` only has about 1 ms resolution. A separate thread polls the hotkey with
`GetAsyncKeyState`, so rebinding works without re-registering anything. The UI is
Dear ImGui on DirectX 11. There is no driver, no DLL injection and no network
code.

## Benchmarks

| 100 CPS | 1000 CPS |
| --- | --- |
| ![100 CPS](docs/100-cps.png) | ![1000 CPS](docs/1000-cps.png) |

Measured with an external CPS test. Real numbers depend on the CPU, the foreground
app and how the target handles synthetic input.

## Privacy

No network code, no telemetry, no accounts. The only file it writes is the local
`influclick_log.txt` next to the exe. Security reports are handled privately; see
[SECURITY.md](SECURITY.md).

## Limits

- **Not for games.** Anti-cheat systems can detect or block synthetic input and
  using an auto clicker in an online game can get you banned. Keep it for desktop
  automation where it is allowed.
- Some apps ignore or filter `SendInput` events, so they may not respond.
- The actual CPS depends on the CPU, timer resolution and the target application.

## License

InfluClick is released under the [MIT License](LICENSE).

Third-party components (Dear ImGui, ProggyClean font, compiler runtimes) and their
licenses are listed in [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt). If you
distribute `InfluClick.exe`, include both `LICENSE` and `THIRD_PARTY_NOTICES.txt`.

## Disclaimer

This software is provided as is, without warranty of any kind. Use it at your own
risk.

InfluClick is a desktop automation tool, not a game cheat or an anti-cheat bypass.
Do not use it in online games or services whose terms forbid automation; you are
solely responsible for how you use it and for any consequences. InfluClick is not
affiliated with Microsoft or any other third party.

## Trademarks

Product names and process names are used only to identify the software they belong
to. All trademarks are the property of their respective owners. InfluClick is not
affiliated with, endorsed by, or sponsored by any of them.
