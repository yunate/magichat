# JavaScript Launcher

Native Windows launcher for running a JavaScript file through the current Electron or MagicHat executable.

## Contract

- `js-launcher <js-path> <runas> [parameters...]` starts the JavaScript file and writes the child process ID to stdout.
- The launcher resolves its parent process executable as the JavaScript host. `runas=false` sets `ELECTRON_RUN_AS_NODE=1` and starts that host directly with `CreateProcessW`.
- `runas=true` checks the current process token with `TokenElevation`. An already elevated launcher starts the host directly, as with `runas=false`; otherwise it uses `ShellExecuteExW` to elevate another launcher instance. The elevated instance sets `ELECTRON_RUN_AS_NODE=1`, starts the host with `CreateProcessW`, and returns the host process ID through its process exit code. Token-query errors propagate without launching a process.
- Parameters are treated as opaque values and re-encoded only to cross the Windows command-line boundary.
- Self-path resolution uses `dd::ddmoudle_utils::get_moudle_pathW`, with a one-shot buffer covering the Windows UTF-16 path limit; failure propagates with its Windows error code. Parent-process path resolution and elevation behavior remain separate and unchanged.

## Build

- `src/build-native.bat` builds `bin/js-launcher.exe` with MSVC C++20 and warnings as errors.