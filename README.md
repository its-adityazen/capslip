# CapSlip

A small Windows background tool that stops accidental `Caps Lock` presses while you're typing.

## Why

Hitting `Caps Lock` by mistake when reaching for `A`, `Tab`, or `Shift` is annoying, especially when coding. Turning `Caps Lock` off completely is an option, but sometimes you actually want it.

CapSlip takes a middle path: it only watches the six keys right around `Caps Lock`:

`Tab`, `Q`, `A`, `S`, `Z`, `Left Shift`

If `Caps Lock` is pressed within 300 ms of any of those keys, CapSlip treats it as a finger slip and cancels it before Windows processes it. If you pause for a moment and press `Caps Lock` on purpose, it toggles as usual.

No tray menu, no settings window, and it doesn't log or track the rest of your keyboard.

## Install

### Portable

Download `capslip.exe` from [Releases](../../releases) and run it. It runs quietly in the background.

### Install with Windows Startup

Download and unzip `CapSlip-windows-x64.zip` from [Releases](../../releases), then run:

```powershell
powershell -ExecutionPolicy Bypass -File .\install.ps1
```

This copies `capslip.exe` to `%LOCALAPPDATA%\CapSlip`, registers it to start on login, and launches it.

To stop and remove it:

```powershell
powershell -ExecutionPolicy Bypass -File .\uninstall.ps1
```

## Build from Source

Requires CMake and either MSVC (Visual Studio / Build Tools) or MinGW-w64 (`g++`).

```bat
build.bat
```

Or using CMake:

```bat
cmake -B build -A x64
cmake --build build --config Release
```

## License

[MIT](LICENSE)
