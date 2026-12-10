# Native Tools

Windows native projects and their shared incremental build entry.

## Structure

- `windows-service/` owns the LocalSystem SCM host and generic local launch pipe only. SCM supplies its stable service name as the sole process argument. Requests carry a full command line and `runas`; the service creates the process with the requesting interactive user's corresponding token and reports creation success/error. It has no management CLI, Broker-specific arguments, Electron environment setup, or launcher-exit-code handling.
- `native-projects.json` is the authoritative project table. Each row declares input paths, a build script, a target executable, and the last successful source and target SHA-256 hashes.
- [`common/`](common/AI_CONTEXT.md) owns header-only Win32 resource, error, and command-line primitives shared by native projects.
- [`native-worker/`](native-worker/AI_CONTEXT.md) owns the general-purpose NativeWorker and its dedicated bounded bidirectional binary pipe. Backend launches its fixed executable normally unless Force UAC is enabled or the existing elevated UAC Broker is ready; Broker launches inherit elevation, and the worker never requests it itself. Its pipe thread synchronously dispatches requests through a main-thread message window. C++ `NativeWorkerService` owns lifecycle messages and delegates initialized feature requests through `onMessage()`. Mouse Trail validates complete configuration and owns main-thread Win32 input hooks and a transparent overlay for local fading trails and particles.
- `build-all-natives.bat` is the stable entry used once by the root npm build. Startup and packaging reach it through that build chain. It invokes `build-all-natives.ps1` for structured manifest parsing and hashing.
- [`cli-helper/`](cli-helper/AI_CONTEXT.md) owns the native CLI bridge client and classified language integrations.
- [`js-launcher/`](js-launcher/AI_CONTEXT.md) owns JavaScript process launch through the current Electron or MagicHat executable, including optional elevation.
- [`launcher/`](launcher/AI_CONTEXT.md) owns installed-version selection and launches the active MagicHat executable from Local AppData.

## Build Contract

- Every input file contributes its workspace-relative path and content hash, so content changes, additions, removals, and renames invalidate the project source hash. Manifest paths remain relative to `native-tools/` and may reference fixed workspace build assets such as `../build/appIcon.ico`.
- A project is current only when its target exists and both its source and target hashes match the table.
- `build-all-natives.ps1 -CheckProject windows-service` reuses this comparison without compiling or writing the manifest. Exit `0` means current, `2` means stale/missing, and `1` means an error. Development startup instead calls `scripts/debug-service.bat stop` before the unified build, so a running service cannot lock its executable. `start.bat` keeps the caller's privileges; the development installer requests Everyone service-control access without changing production service permissions.
- A stale project invokes only its declared fixed build script. Build failure, a missing target, or source changes during compilation stop the unified build without updating that project's hashes.
- The table is updated after each successful project build. There is no automatic retry or fallback build path.
- Native project `bin/*.exe` targets are generated locally and ignored by Git. Startup and packaging obtain them through the root incremental build.
- Direct project build scripts remain force-build entry points for focused development and validation.
