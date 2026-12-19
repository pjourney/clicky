# AutoClick

AutoClick is a native Windows x64 autoclicker built with C++20 and Win32. It clicks at the current cursor position, with a configurable rate, global shortcuts, and a system tray menu.

**Status:** This is a compiled candidate, not a fully qualified release. The latest revision has not been run or interactively tested, and its click rate and performance have not been measured. See [TEST_REPORT.md](TEST_REPORT.md) for the evidence and outstanding checks.

## Features

- Set a rate from 1 to 100 clicks per second (default 25), including while active.
- Start or stop with **F6** by default, or configure another global shortcut. **Ctrl+Shift+F12** is the independent emergency stop.
- Adjust the rate with a field or slider, see the session click count, and optionally minimize to the system tray.
- Intervals vary randomly between 75% and 125% of the nominal interval. Actual rates have not been measured and may vary with system load; delayed clicks are not queued for catch-up.
- The app starts inactive, and is designed to stop on session lock, suspend, input failure, or exit. It does not automatically resume.

## Use

Build the executable as described below, then launch `dist\AutoClick.exe`. Choose a rate and press **F6** or the start button to toggle clicking. Use **Ctrl+Shift+F12** to stop in an emergency. Closing the window exits the app; the tray menu can open, toggle, or exit it.

To change the toggle shortcut, select **Change Hotkey**, then press a key with optional Ctrl, Alt, or Shift modifiers. Press Esc to cancel. A shortcut conflict leaves the previous registration in place. Clicking cannot start if the emergency shortcut or session-lock monitoring is unavailable.

Settings are stored in `%LOCALAPPDATA%\AutoClick\settings.ini`; active state is not saved. Windows input security applies: an unelevated app generally cannot send input to elevated applications or secure desktops, and some software may reject synthetic input.

## Build

On Windows 10 or 11 x64, install Visual Studio C++ Build Tools, the Windows SDK, and CMake. From PowerShell in the project directory, run:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1
```

The script performs a clean Release x64 build and copies the executable to `dist\AutoClick.exe`. Build output and binaries are not included in the repository.

The helper tests can be run separately when authorized:

```powershell
ctest --test-dir build -C Release --output-on-failure
```

Use the CMake installation's `ctest.exe` if it is not on PATH. These tests cover scheduling and validation helpers, not the full application. For the verification history and remaining integration and performance work, see [TEST_REPORT.md](TEST_REPORT.md).
