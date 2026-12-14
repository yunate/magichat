# Native Common

C++20 primitives and build preparation shared by native projects.

## Contract

- `pipeSocket.h` and `src/pipeSocket.cpp` own the synchronous named-pipe client handle and length framing. Each frame is a little-endian uint32 length followed by up to 4096 binary-safe string bytes. Callers own message IDs and reply encoding.
- `colorUtil.h` parses `#RRGGBB` into `0xRRGGBB`. Callers supply alpha separately.
- `jsonUtil.h` reads required booleans and required or optional integer and string fields from ddjson objects. Only absent optional fields yield `std::nullopt`; type errors always throw.
- `windowsHandle.h` owns Win32 handles through a non-copyable RAII wrapper. Local Find handles use `dd::ddexec_guard` at their acquisition site rather than a separate shared wrapper.
- `windowsResources.h` owns DC, bitmap, hook and HWND values, provides the shared Win32 success check, and owns registered class atoms with their HINSTANCE through non-copyable `OwnedWindowClass`. Window resources release on the owning thread. Declare the class owner before its window owners so reverse member destruction destroys windows before unregistering the class.
- `windowsError.h` converts captured Win32 error codes into operation errors.
- Native launchers call `dd::ddcmd_line_utils::quote_arg` directly for Windows argument quoting, without constructing shell commands.
- Each consuming native project lists the exact shared headers it uses in `native-projects.json`, so header changes invalidate only affected targets.
- `setup-msvc.bat` initializes or reuses the MSVC x64 environment. `prepare-ddbase.bat` also invokes the incremental ddbase-only build and exports `MAGICHAT_DD_INCLUDE_DIR` and `MAGICHAT_DDBASE_LIB` for all self-built executable projects. Callers own `setlocal` so the prepared environment reaches their compiler and linker without escaping the build script.