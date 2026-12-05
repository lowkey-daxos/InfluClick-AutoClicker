# InfluClick

A fast auto clicker for Windows 10/11. Set 1-1000 clicks per second, pick the mouse
button, and start or stop from anywhere with a hotkey. One portable exe, no installer
and no driver.

**Website:** https://lowkey-daxos.github.io/InfluClick-AutoClicker/

**Download:** [latest release](https://github.com/lowkey-daxos/InfluClick-AutoClicker/releases/latest) · **Benchmarks:** [100 CPS](docs/100-cps.png) · [1000 CPS target](docs/1000-cps.png)

<img src="docs/app.png" alt="InfluClick main window" width="400">

## What it does

- **1-1000 CPS.** A high-resolution timer, real `SendInput` events and a short spin-wait,
  because `Sleep()` is not precise enough at high click rates.
- **Jitter.** 1-50% timing variation with gaussian noise and a slow drift, so the
  intervals vary instead of repeating a fixed delay.
- **Global hotkey.** `F6` by default, rebindable to almost any key.
- **Live feedback.** Current CPS and a rolling graph, so you can see what it is doing.
- **Doesn't click itself.** The clicker pauses while the mouse is over the InfluClick
  window.
- **Portable.** One static exe, no installer, no driver, no DLL injection and no
  network code.

## Download

Grab `InfluClick-<version>-win64.zip` from the [latest release](https://github.com/lowkey-daxos/InfluClick-AutoClicker/releases/latest),
unzip it anywhere and run `InfluClick.exe`. The exe is unsigned, so Windows SmartScreen
may ask first: **More info → Run anyway**.

## Using it

1. Set the target speed with the slider or type a number.
2. Pick the left or right mouse button.
3. Leave jitter on for uneven timing, or set it to 1% for a very stable stream.
4. Pick a hotkey and press **START**, or press the hotkey from anywhere.

`F6` starts and stops, and it can be rebound in the app. Moving the mouse over the
InfluClick window pauses the clicker. The app writes `influclick_log.txt` next to the
exe and keeps no settings file.

## Build

Windows 10/11 with Visual Studio 2022+ (*Desktop development with C++*) or MinGW-w64.
Run **`build.bat`**; the first build downloads Dear ImGui 1.91.9, and if no compiler is
found it offers to download a portable MinGW-w64. Both downloads are checked against
pinned SHA-256 hashes. The result is `InfluClick.exe` in the project folder.
`build.bat nopause` skips the final pause, `build.bat clean` removes the build output,
and `build.bat clean all` also removes ImGui and MinGW.

Optional CMake build:

```sh
cmake -S . -B build -G Ninja
cmake --build build
```

Push a tag like `v1.2.3` and CI builds the exe and publishes
`InfluClick-<version>-win64.zip` with the license, readme, notices and a SHA256
checksum. Make the same zip locally with `./scripts/package-release.ps1 -Version 1.2.3`
after a build.

## Files

```
build.bat              one-click build (MSVC or MinGW)
CMakeLists.txt         optional CMake build
scripts/               release packaging
src/                   app source, resources and manifest
docs/                  screenshots and benchmarks
.github/               CI and release workflows
```

## Limits and legal

- **Not a game cheat.** Anti-cheat systems can detect or block synthetic input, and
  using an auto clicker in an online game can get you banned. Keep it for desktop
  automation where it is allowed.
- Some apps ignore or filter `SendInput`, so they may not respond.
- The real CPS depends on the CPU, timer resolution and the target app.

Use it at your own risk. InfluClick is not affiliated with Microsoft or any other
third party.

## Privacy

No network code, no telemetry, no accounts. The only file it writes is the local
`influclick_log.txt`. Security reports are handled privately; see [SECURITY.md](SECURITY.md).

## License

MIT, see [LICENSE](LICENSE). Third-party components are listed in
[THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt). Made by
[lowkey-daxos](https://github.com/lowkey-daxos).
