# Launcher

Native C++20 Windows launcher for installed version selection.

## Contract

- `Launcher` owns version selection, active-version persistence, and process creation; `Version` preserves strict four-component parsing and original directory text while delegating unsigned component storage and comparison to `dd::ddversion`.
- `src/utils/` contains the stateless application-root resolver.
- Resolves `%LOCALAPPDATA%\MagicHat` with `SHGetKnownFolderPath` and never derives the application root from the launcher location.
- Strictly reads the four-component version in `active-version` and starts `version\<version>\MagicHat.exe` with forwarded arguments.
- If the selected version directory is absent, selects the greatest launchable formal version and atomically replaces `active-version` before launch.
- Does not access the network, inspect update drafts, validate application contents beyond the fixed executable, or retry failed operations.
- Path construction and file classification use `dd::ddpath` and the corrected `dd::dddir::is_dir` / `is_file` methods. Version discovery uses the vector overload of `dd::dddir::enum_dir_first_level`, not recursive enumeration, and does not query enumeration errors. Missing or unreadable directories that return no entries produce the no-version result. File opening, atomic replacement and UTF conversion retain their existing semantics.
- Arguments come from `dd::ddcmd_line_utils::get_cmds`, whose implementation delegates to `CommandLineToArgvW`; quoted empty arguments, escaped quotes, backslashes and Unicode remain intact. Argument forwarding calls `dd::ddcmd_line_utils::quote_arg` directly.
- Error-message decoding calls the checked `dd::ddstr::utf8_16` overload directly at the exception boundary. Empty or invalid UTF-8 messages retain the existing fixed error text.

## Build

- `src/build-native.bat` compiles `src/index.cpp` as a statically linked x64 Windows executable with C++20 and warnings as errors, and embeds the packaged application icon through the Windows resource compiler.
- Linking `ddversion` also requires `advapi32.lib`, since its upstream object file contains Windows version registry queries alongside component comparison.
- The unified native manifest produces `bin/launcher.exe` before startup or packaging.