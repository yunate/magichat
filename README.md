# MagicHat

MagicHat is a local developer toolbox for Windows, built with Electron, Vue 3, and TypeScript. It brings script management, a terminal, task execution, and everyday utilities together in one desktop application for development and automation.

![MagicHat script editor and integrated terminal running an API request](tutorials/images/call-api.png)

## Features

- **Script and command management**: Organize scripts with Workspaces and a folder tree, manage parameters and environment variables through Macros, and integrate PowerShell, CMD, Node.js, and Python scripts.
- **Integrated terminal**: Run commands inside the application, call saved scripts with `mhcall`, and update Macro parameters with `mhsetenv`.
- **Task center**: Manage task templates, execute script tasks, and view task history and output.
- **Text and data tools**: Edit and preview Markdown, work with JSON and YAML, and use Token/JWT utilities.
- **OCR**: Extract text from images using a local OCR engine.
- **File lock lookup**: Find processes holding a file open to help troubleshoot files that cannot be modified or deleted.
- **Desktop helpers**: Use mouse trails and a desktop drawing board for demonstrations and annotations.
- **Themes and updates**: Switch themes and update the application in-app.

## Running and Building Locally

### Requirements

- Windows x64.
- Node.js 20 or later, npm, and Git.
- Visual Studio C++ Build Tools, Windows SDK, and MSBuild for building native tools.
- PowerShell 7 (`pwsh`) for generating development certificates during packaging.

Run the following commands in PowerShell from the repository root. After cloning the repository, initialize submodules and install dependencies:

```powershell
git submodule update --init --recursive
npm install
```

### Local Development

Use [start.bat](start.bat) to build and launch the development application. The script automatically installs dependencies and builds the required components. Builds initialize and update the dd and ddts-ws-bridge submodules from their remote `main` branches, so Git and network access are required even when compiled outputs are cached. Tracked local submodule edits or synchronization failures stop the build.

```powershell
.\start.bat
```

To debug the Electron main process:

```powershell
.\start.bat debug
```

The debugger listens at `127.0.0.1:9229`.

### Building and Packaging

To check TypeScript types or build the project without launching it:

```powershell
npm run typecheck
npm run build
```

Use [package.bat](package.bat) to build the application and create a Windows installer:

```powershell
.\package.bat
```

The installer is generated in `dist-release/`. The installed application includes the required Chromium and Node.js runtimes, so users do not need to install Node.js separately.

[package.bat](package.bat), `npm run build`, and the startup build all synchronize the bridge before compilation. Direct renderer and Electron builds also synchronize it. Peer/RPC source is bundled into the application; installed users do not need Git or a submodule checkout.

## Tutorials

- [Command tutorial (Chinese)](tutorials/command.md): Learn about script management, Macros, `mhsetenv`, and `mhcall`.

## License and Privacy

- MagicHat's own code is licensed under the [MIT License](LICENSE), with copyright held by yunate. Third-party components retain their respective license terms. See [Third-party notices](THIRD_PARTY_NOTICES.md).
- Scripts, configuration, task history, and logs are stored locally. The tools remember recent inputs, including Token/JWT values stored in plain text. Do not publicly share sensitive inputs or logs.
- The installed application checks for updates by default. OCR may download recognition resources on first use or when switching languages. Recognition runs locally, but the application is not completely offline.
- User scripts can access the network and modify local files or system state. Review scripts before running them, especially those requiring administrator privileges. See the [Privacy policy](PRIVACY.md) for details.