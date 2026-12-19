# Specification

AutoClick is a standalone native Windows x64 utility for clicking at the cursor using SendInput. Start inactive; support 1–100 CPS, default 25, live adjustment, a session counter, F6 global toggle configurable with Ctrl/Alt/Shift, and independent Ctrl+Shift+F12 emergency stop. Persist validated settings under `%LOCALAPPDATA%\AutoClick\settings.ini`, never active state. One instance per interactive session.

Use a dedicated joined worker, monotonic deadlines and interruptible waitable timer. Skip missed deadlines, never catch up in bursts. Serialize stop against input; release after partial insertion and stop on failure. Stop on lock, suspend and exit; no automatic resume. Maintain the old hotkey if a replacement cannot register. Require emergency registration and session-lock notification before allowing start.

Provide native controls, tray menu, state, validation, keyboard access, Explorer-restart recovery and system-DPI scaling. Closing exits; minimizing hides only if tray is available and the preference is enabled. Verify functionality, timing, resource use and packaging against the matrix in TEST_REPORT.md. Do not perform live tests against arbitrary windows.
