# Test report

## Scope and restriction

The user instructed: “do not use my computer to test the app.” No app execution, simulated input, or desktop interaction was performed after that instruction. A prior build was launched before the instruction and its accessible window showed INACTIVE, 25 CPS and session count 0. The final revision was compiled after the instruction and has not been executed. No actual click injection was tested. Do not infer passing runtime behavior from source inspection.

An earlier build's CTest ran one `core` test successfully (1/1): CPS and key validation, period calculations, and missed-deadline helper checks. The helper test source was unchanged afterward, but the final clean build's tests were not rerun. Start/stop, cancellation, simulated failures, settings, concurrency, and integration are not adequately covered. No CPU, memory, responsiveness, click frequency, endurance or leak measurements were made. The 30-minute simulated endurance harness does not exist yet.

Clean Release x64 build succeeded using MSVC 19.50 and Windows SDK 10.0.26100. The final 152,064-byte executable imports only COMCTL32, SHELL32, WTSAPI32, KERNEL32, USER32, GDI32 and ole32; dumpbin identified machine 8664 (x64) and Windows GUI subsystem. SHA-256: `B644C2DB9F3C817BC546FD79B0AB0BD7F8EFFAB19B82F60B76BA78E65BD6662E`.

## Acceptance matrix

PASS = supported by evidence for the final package; FAIL = unmet; UNVERIFIED = execution or evidence missing. The prior launch and core test are not evidence of the final binary's runtime behavior.

| ID | Result | Evidence or gap |
|---|---|---|
| AC01 | PASS | Clean Release x64 build succeeded. |
| AC02 | PASS | dist/AutoClick.exe exists; imports inspected. |
| AC03 | UNVERIFIED | Earlier revision launched; final revision not run. |
| AC04 | UNVERIFIED | Earlier revision showed INACTIVE; final revision not run. |
| AC05 | UNVERIFIED | Not exercised. |
| AC06 | UNVERIFIED | Not exercised. |
| AC07 | UNVERIFIED | Not exercised. |
| AC08 | UNVERIFIED | Not exercised. |
| AC09 | UNVERIFIED | Not exercised. |
| AC10 | UNVERIFIED | Not exercised. |
| AC11 | UNVERIFIED | Controls compiled; interaction not verified. |
| AC12 | UNVERIFIED | Not exercised. |
| AC13 | UNVERIFIED | No controlled-window input test. |
| AC14 | UNVERIFIED | No controlled-window event test. |
| AC15 | UNVERIFIED | No endurance test. |
| AC16 | UNVERIFIED | Not exercised. |
| AC17 | UNVERIFIED | No live injection shutdown test. |
| AC18 | UNVERIFIED | Lock and suspend not exercised. |
| AC19 | UNVERIFIED | Recovery paths not exercised. |
| AC20 | UNVERIFIED | Restart persistence not exercised. |
| AC21 | UNVERIFIED | Corruption recovery not exercised. |
| AC22 | UNVERIFIED | Tray controls not exercised. |
| AC23 | UNVERIFIED | Duplicate launch not exercised. |
| AC24 | UNVERIFIED | No clicking interaction test. |
| AC25 | UNVERIFIED | Earlier helper test passed; final build not rerun and coverage is incomplete. |
| AC26 | UNVERIFIED | Source reviewed, but lifecycle/failure test coverage and runtime review remain incomplete. |
| AC27 | PASS | Build script executed successfully; usage and build instructions documented. |
| AC28 | FAIL | No requested performance measurements were made. |
| AC29 | PASS | x64 and Windows DLL imports inspected with dumpbin; MSVC runtime linked statically. |
| AC30 | PASS | SHA-256 recorded above. |

Totals: 5 PASS, 1 FAIL, 24 UNVERIFIED. The application is a compiled candidate, not a fully qualified release. The user's restriction prevents runtime verification on this computer; missing simulated test infrastructure is additional unfinished engineering work, not an environmental limitation.

## Styling revision

The dark styling revision was compiled in Release x64, but the standard `dist\AutoClick.exe` was in use by a running instance and was preserved. The new package is `dist\AutoClick-styled.exe` (157,696 bytes), SHA-256 `928DF0198B2212FD5E35797496D92CD00732F7DFAF0B08D52FB95266A2B3431D`. It imports Windows DLLs including DWM and UxTheme. The source uses system high-contrast controls when Windows high contrast is enabled. No app launch, visual review, tests, or input injection occurred for this revision under the user's restriction. The matrix above reflects the earlier package's evidence; runtime criteria remain unverified for this revision. Visual layout, keyboard focus, high-contrast rendering, and DPI behavior require future verification.

Contrast revision: brightened secondary and inactive-status text, increased the small font, corrected the pressed primary-button text color, and explicitly painted checkbox text with a light foreground on the dark surface. Native high-contrast mode still uses system controls. Clean Release x64 compilation and packaging succeeded; `dist\AutoClick.exe` is 158,720 bytes, SHA-256 `4CF9CD33DD895FE155731895CA6F13365050FB86E226A94B550FFAC8B2433020`. No application execution, visual verification or tests were performed for this revision under the user's restriction. The prior acceptance matrix and its limitations still apply.

Random-interval revision: worker uses an independent uniformly selected interval from 75% to 125% of the nominal period, with deadline rebasing after a delay to avoid compressed catch-up. The intended average interval is the nominal period. Added helper checks for bounds, mean and delayed deadlines; not executed under the user's restriction. Clean Release x64 compilation succeeded. Actual average frequency, randomness and runtime behavior remain unverified. Latest `dist\AutoClick.exe`: 159,744 bytes, SHA-256 `F987E3E3E644DCEFACC7EEB49A9648AFD2A75CF9DEBBAC49134368CE1502F3A8`.

## Expanded helper tests

The core test suite now covers CPS and shortcut boundaries, invalid modifiers, the reserved emergency shortcut, all supported rates and jitter values, duration rounding, and deadline boundary and rebasing behavior. The Release x64 test target was compiled but not executed under the user's restriction. These tests do not exercise the app, input injection, lifecycle, or desktop integration; the acceptance matrix and runtime limitations above remain unchanged.
