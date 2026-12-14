# Native Tools

Windows native projects and their shared incremental build entry.

## Structure

- `windows-service/` owns the LocalSystem SCM host and generic local launch pipe only. SCM supplies its stable service name as the sole process argument. Requests carry a full command line and `runas`; the service creates the process with the requesting interactive user's corresponding token and reports creation success/error. It has no management CLI, Broker-specific arguments, Electron environment setup, or launcher-exit-code handling.
- `native-projects.json` is the authoritative project table. Each row declares input paths, a build script, a `targetPath` for an executable or static library, and the last successful source and target SHA-256 hashes.
- Use dd wherever it meets the required semantics. See the [dd capability index](vendor/AI_CONTEXT.md) for headers, build dependencies and API caveats.
- `vendor/dd/` tracks https://github.com/yunate/dd on `main`. Local and CI native builds run `vendor/update-dd.bat` before incremental checks. Git and network access are required even on a cache hit. Tracked local dd edits or a failed sync stop the build. The checkout can differ from the parent gitlink; builds do not stage or commit it. `vendor/build-ddbase.bat` builds only upstream ddbase as x64 Release with the static MSVC runtime.
- [`common/`](common/AI_CONTEXT.md) owns shared Win32 resource and error primitives and native build preparation.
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
- The ddbase entry precedes its consumers. All five self-built executable projects include ddbase headers and link the same `vendor/dd/bin/Release_x64/ddbase.lib`. Their inputs include dependency sources, build settings and the library artifact. The common preparation script checks the library incrementally even for direct project builds; it does not migrate existing business implementations to dd APIs.
- `-BuildProject` checks ddbase before a selected consumer. Nested builds inherit `MAGICHAT_DD_SYNCED` to use the same revision. `-CheckProject` remains local and cannot be combined with `-BuildProject`.
- Source changes inside `vendor/dd` belong to the separate dd repository. Commit and push them there before recording the new submodule pointer in MagicHat; parent-repository commits cannot contain uncommitted submodule source edits.
- The dd API changes include checked command-line parsing and quoting, and corrected file classification. Version discovery reuses the existing first-level directory enumeration API; its NT enumeration and fallback behavior remain unchanged.
- Dedicated dd UTF-8/UTF-16 conversion preserves the original core structure and public wrappers. Core-only fixes combine and validate surrogate pairs and reject invalid, incomplete or overlong UTF-8. Original empty-input behavior remains: `utf16_8` returns false without changing output, while `utf8_16` succeeds and clears output. CLI retains its empty-input short circuit. Invalid Unicode returns false without assigning a Windows error code; embedded NULs survive.
- dd module-path queries retain their original stack-buffer implementation, with only `buffsize` increased to `32'768` for W and `32'768 * 3` for A. They return complete paths or an empty result without truncation retries or explicit error-code assignment. OS-query failures retain the native error. JS Launcher uses the wide query for its own executable path.
