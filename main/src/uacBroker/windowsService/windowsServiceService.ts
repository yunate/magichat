import { execFile } from "node:child_process";
import fs from "node:fs/promises";
import path from "node:path";
import { promisify } from "node:util";
import { sleep } from "../../../../common/sleep";
import { gApplicationPaths } from "../../infra/applicationPaths";

const executeFile = promisify(execFile);

export class WindowsServiceService {
  public async getStatus(applicationDirectory: string): Promise<Readonly<{
    isCurrentPath: boolean;
    isRunning: boolean;
    isStopped: boolean;
  }> | null> {
    const commandLine = this._getCommandLine(applicationDirectory);
    const state = await this._queryState();
    if (state === null) return null;
    const configuration = await this._execute(["qc", gApplicationPaths.windowsServiceName]);
    const match = /^\s*BINARY_PATH_NAME\s*:\s*(.+)$/m.exec(configuration);
    if (match === null) throw new Error("Windows service configuration has no executable path.");
    return {
      isCurrentPath: match[1].trim().toLowerCase() === commandLine.toLowerCase(),
      isRunning: state === 4,
      isStopped: state === 1,
    };
  }

  public async ensureInstalled(applicationDirectory: string): Promise<void> {
    const status = await this.getStatus(applicationDirectory);
    if (status === null || !status.isCurrentPath) {
      await this.install(applicationDirectory);
      return;
    }
    await this.start();
  }

  public async install(applicationDirectory: string, allowEveryoneToController = false): Promise<void> {
    const commandLine = this._getCommandLine(applicationDirectory);
    const executablePath = path.join(applicationDirectory, "native-tools", "windows-service", "bin", "windows-service.exe");
    if (!(await fs.stat(executablePath)).isFile()) throw new Error("Service executable is missing.");
    const state = await this._queryState();
    if (state !== null) await this.stop();
    await this._execute([
      state === null ? "create" : "config", gApplicationPaths.windowsServiceName,
      "binPath=", commandLine,
      "start=", "auto", "obj=", "LocalSystem",
      "DisplayName=", gApplicationPaths.windowsServiceName,
    ]);
    if (allowEveryoneToController) {
      await this._grantEveryoneControlPermission();
    }
    await this.start();
  }

  public async start(): Promise<void> {
    const state = await this._queryState();
    if (state === null) throw new Error("Windows service is not installed.");
    if (state === 4) return;
    if (state === 3) await this._waitForState(1);
    if (state !== 2) await this._execute(["start", gApplicationPaths.windowsServiceName]);
    await this._waitForState(4);
  }

  public async stop(): Promise<void> {
    const state = await this._queryState();
    if (state === null || state === 1) return;
    if (state === 2) await this._waitForState(4);
    if (state !== 3) await this._execute(["stop", gApplicationPaths.windowsServiceName]);
    await this._waitForState(1);
  }

  public async uninstall(): Promise<void> {
    if (await this._queryState() === null) return;
    await this.stop();
    await this._execute(["delete", gApplicationPaths.windowsServiceName]);
  }

  private async _grantEveryoneControlPermission(): Promise<void> {
    const securityDescriptor = await this._execute(["sdshow", gApplicationPaths.windowsServiceName]);
    const systemRoot = process.env.SystemRoot;
    if (systemRoot === undefined || !path.isAbsolute(systemRoot)) throw new Error("SystemRoot must be absolute.");
    const result = await executeFile(path.join(systemRoot, "System32", "WindowsPowerShell", "v1.0", "powershell.exe"), [
      "-NoLogo", "-NoProfile", "-NonInteractive", "-ExecutionPolicy", "Bypass", "-Command",
      [
        "$ErrorActionPreference = 'Stop';",
        "$descriptor = [System.Security.AccessControl.CommonSecurityDescriptor]::new($false, $false, $env:MAGICHAT_SERVICE_SDDL);",
        "$everyone = [System.Security.Principal.SecurityIdentifier]::new('S-1-1-0');",
        "$descriptor.DiscretionaryAcl.AddAccess([System.Security.AccessControl.AccessControlType]::Allow, $everyone, 0x1FD, [System.Security.AccessControl.InheritanceFlags]::None, [System.Security.AccessControl.PropagationFlags]::None);",
        "$descriptor.GetSddlForm([System.Security.AccessControl.AccessControlSections]::Access);",
      ].join(" "),
    ], {
      windowsHide: true,
      timeout: 15_000,
      maxBuffer: 16_384,
      env: { ...process.env, MAGICHAT_SERVICE_SDDL: securityDescriptor.trim() },
    });
    await this._execute(["sdset", gApplicationPaths.windowsServiceName, result.stdout.trim()]);
  }

  private _getCommandLine(applicationDirectory: string): string {
    if (typeof applicationDirectory !== "string" || applicationDirectory.includes("\0") || !path.isAbsolute(applicationDirectory)) {
      throw new Error("Service application directory must be absolute.");
    }
    const executablePath = path.join(applicationDirectory, "native-tools", "windows-service", "bin", "windows-service.exe");
    return `"${executablePath}" "${gApplicationPaths.windowsServiceName}"`;
  }

  private async _queryState(): Promise<number | null> {
    let output: string;
    try {
      output = await this._execute(["query", gApplicationPaths.windowsServiceName]);
    } catch (error) {
      if (error instanceof Error && "code" in error && error.code === 1060) return null;
      throw error;
    }
    const match = /^\s*STATE\s*:\s*([1-7])\b/m.exec(output);
    if (match === null) throw new Error("Windows service query returned an invalid state.");
    return Number(match[1]);
  }

  private async _waitForState(expected: number): Promise<void> {
    const deadline = Date.now() + 30_000;
    for (;;) {
      const state = await this._queryState();
      if (state === expected) return;
      if (state === null) throw new Error("Windows service disappeared while waiting for its state.");
      if (expected === 4 && state === 1) throw new Error("Windows service stopped before becoming ready.");
      if (Date.now() >= deadline) throw new Error("Timed out waiting for Windows service state.");
      await sleep(200);
    }
  }

  private async _execute(arguments_: readonly string[]): Promise<string> {
    const systemRoot = process.env.SystemRoot;
    if (systemRoot === undefined || !path.isAbsolute(systemRoot)) throw new Error("SystemRoot must be absolute.");
    const result = await executeFile(path.join(systemRoot, "System32", "sc.exe"), arguments_, {
      windowsHide: true,
      timeout: 15_000,
      maxBuffer: 16_384,
    });
    return result.stdout;
  }
}