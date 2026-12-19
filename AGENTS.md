# AutoClick project guidance

Native Windows x64 utility: C++20, Win32, CMake, no third-party framework or network service. `src/main.cpp` owns the window, hotkeys, tray and worker; `src/core.h` contains schedule and validation helpers.

Build: `powershell -NoProfile -ExecutionPolicy Bypass -File .\build.ps1`. Tests, when authorized: `ctest --test-dir build -C Release --output-on-failure` using the CMake-bundled ctest if not on PATH.

Never persist active state. Every injection must have down/up; handle partial insertion. Stop on lock, suspend, failure and exit; no automatic restart. Keep worker joined and synchronize stop with injection. Never queue missed clicks. Preserve the existing registered hotkey if replacement fails. Require emergency hotkey and session notifications before starting. Do not test live input against arbitrary applications.

Definition of done: clean Release x64 build, automated and controlled desktop integration tests, measured performance, reviewed acceptance matrix, verified dependencies and checksum. Record unverified behavior honestly in TEST_REPORT.md. Respect the user's current restriction against using their computer to test the app.
