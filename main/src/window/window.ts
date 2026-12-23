import { app, shell, type BrowserWindow } from "electron";
import { execFile } from "node:child_process";
import { stat } from "node:fs/promises";
import path from "node:path";
import { promisify } from "node:util";
import type { BridgePeer } from "../../../vendor/ddts-ws-bridge/src/peer";
import type { RemoteObject } from "../../../vendor/ddts-ws-bridge/src/rpc";
import type {
  WindowClientRpcApi,
  WindowServerRpcApi,
} from "../../../common/window/windowRpcApi";
import {
  createWindowClientRpcObject,
} from "../bridge/remote_rpc_objects/remoteClientRpcObjects";
import { gApplicationPaths } from "../infra/applicationPaths";
import { gBackendProcess } from "../backendProcess";

const LATEST_RELEASE_URL = "https://github.com/ddmagichat/magichat-release/releases/tag/latest";
const ISSUES_URL = "https://github.com/ddmagichat/magichat-release/issues";
const DISCUSSIONS_URL = "https://github.com/ddmagichat/magichat-release/discussions";
const KO_FI_URL = "https://ko-fi.com/magichat";
const LOGIN_ITEM_NAME = "MagicHat";
const INSTALL_KEY = "SOFTWARE\\f16ad5ec-7fce-5b82-a2b2-24cd42a1421b";

async function getInstalledLauncher(): Promise<string | null> {
  if (!gApplicationPaths.isPackaged || process.platform !== "win32") {
    return null;
  }
  const systemRoot = process.env.SystemRoot;
  if (!systemRoot || !path.isAbsolute(systemRoot)) {
    throw new Error("Invalid Windows system root.");
  }
  const powershell = path.join(systemRoot, "System32", "WindowsPowerShell", "v1.0", "powershell.exe");
  const { stdout } = await promisify(execFile)(powershell, ["-NoProfile", "-NonInteractive", "-Command",
    `[Console]::OutputEncoding = [Text.UTF8Encoding]::new($false); [Console]::Write([Microsoft.Win32.Registry]::GetValue('HKEY_LOCAL_MACHINE\\${INSTALL_KEY}', 'InstallLocation', ''))`,
  ], { windowsHide: true, encoding: "utf8" });
  if (!stdout) {
    return null;
  }
  const launcher = path.join(stdout, "launcher.exe");
  if (!path.isAbsolute(launcher) || !(await stat(launcher)).isFile()) {
    throw new Error("Invalid MagicHat launcher path.");
  }
  return launcher;
}

function getLoginItemPath(launcher: string): string {
  return `"${launcher}"`;
}

function isLaunchAtLoginEnabled(launcher: string): boolean {
  const paths = [getLoginItemPath(launcher), launcher];
  return paths.some((itemPath) => app.getLoginItemSettings({ path: itemPath }).launchItems.some((item) =>
    item.name === LOGIN_ITEM_NAME && item.scope === "user" && item.enabled
    && [launcher, `${launcher} ${Window.START_AT_LOGIN_ARGUMENT}`].some((command) =>
      [item.path, ...item.args].join(" ").toLowerCase() === command.toLowerCase())));
}

export abstract class Window implements WindowServerRpcApi {
  public constructor(peer: BridgePeer, browserWindow: BrowserWindow) {
    this.peer = peer;
    this.browserWindow = browserWindow;
    this._windowClientRpcObject = createWindowClientRpcObject(peer);
    this.browserWindow.on("close", this._handleClose);
  }

  // implement WindowServerRpcApi's methods
  public rendererReady(): void {
    this._isRendererReady = true;
    for (const listener of this._rendererReadyListeners.splice(0)) listener();
  }

  public getApplicationDirectoryPath(): string {
    return gApplicationPaths.isPackaged
      ? path.dirname(process.execPath)
      : gApplicationPaths.appPath;
  }

  public async getLaunchAtLogin(): Promise<boolean | null> {
    const launcher = await getInstalledLauncher();
    return launcher === null ? null : isLaunchAtLoginEnabled(launcher);
  }

  public async setLaunchAtLogin(enabled: boolean): Promise<boolean> {
    if (typeof enabled !== "boolean") {
      throw new TypeError("Expected a boolean startup setting.");
    }
    const launcher = await getInstalledLauncher();
    if (launcher === null) {
      throw new Error("Start at login requires an installed copy of MagicHat.");
    }
    app.setLoginItemSettings({
      name: LOGIN_ITEM_NAME,
      path: getLoginItemPath(launcher),
      args: [Window.START_AT_LOGIN_ARGUMENT],
      openAtLogin: enabled,
      enabled,
    });
    return isLaunchAtLoginEnabled(launcher);
  }

  public async openApplicationDirectory(): Promise<void> {
    const errorMessage = await shell.openPath(this.getApplicationDirectoryPath());
    if (errorMessage.length > 0) throw new Error("Application directory could not be opened.");
  }

  public getLogDirectoryPath(): string {
    return gApplicationPaths.logDirectoryPath;
  }

  public async openLogDirectory(): Promise<void> {
    const errorMessage = await shell.openPath(this.getLogDirectoryPath());
    if (errorMessage.length > 0) throw new Error("Log directory could not be opened.");
  }

  public async openLatestReleasePage(): Promise<void> {
    await shell.openExternal(LATEST_RELEASE_URL);
  }

  public async openIssuesPage(): Promise<void> {
    await shell.openExternal(ISSUES_URL);
  }

  public async openDiscussionsPage(): Promise<void> {
    await shell.openExternal(DISCUSSIONS_URL);
  }

  public async openKoFiPage(): Promise<void> {
    await shell.openExternal(KO_FI_URL);
  }

  public async openExternalUrl(url: string): Promise<void> {
    if (url.length === 0 || url.length > 2048 || url !== url.trim()) {
      throw new Error("External URL is invalid.");
    }
    let parsedUrl: URL;
    try {
      parsedUrl = new URL(url);
    } catch {
      throw new Error("External URL is invalid.");
    }
    if (parsedUrl.protocol !== "https:"
      || parsedUrl.username.length > 0
      || parsedUrl.password.length > 0) {
      throw new Error("Only HTTPS URLs without credentials can be opened.");
    }
    await shell.openExternal(parsedUrl.href);
  }

  // implement WindowServerRpcApi's methods
  public minimize(): void {
    this.browserWindow.minimize();
  }

  // implement WindowServerRpcApi's methods
  public hide(): void {
    this.browserWindow.hide();
  }

  // implement WindowServerRpcApi's methods
  public show(): void {
    if (this.browserWindow.isMinimized()) this.browserWindow.restore();
    this.browserWindow.show();
    this.browserWindow.moveTop();
    this.browserWindow.focus();
  }

  // implement WindowServerRpcApi's methods
  public toggleMaximize(): void {
    if (this.browserWindow.isMaximized()) {
      this.browserWindow.unmaximize();
      return;
    }
    this.browserWindow.maximize();
  }

  // implement WindowServerRpcApi's methods
  public close(): void {
    this.browserWindow.removeListener("close", this._handleClose);
    setImmediate(() => app.quit());
  }

  public async restart(): Promise<void> {
    const execPath = await gBackendProcess.getRestartExecutablePath();
    app.relaunch({ execPath, args: [] });
    this.close();
  }

  public async requestClose(): Promise<void> {
    await (await this._windowClientRpcObject).requestClose();
  }

  public waitForRendererReady(): Promise<void> {
    if (this._isRendererReady) return Promise.resolve();
    return new Promise((resolve) => this._rendererReadyListeners.push(resolve));
  }

  public async dispose(): Promise<void> {
    await this.peer.close();
  }

  private readonly _handleClose = (event: Electron.Event): void => {
    event.preventDefault();
    this.browserWindow.hide();
  };

  public static readonly START_AT_LOGIN_ARGUMENT = "--start-at-login";

  public readonly peer: BridgePeer;
  public readonly browserWindow: BrowserWindow;

  private readonly _windowClientRpcObject: Promise<RemoteObject<WindowClientRpcApi>>;
  private readonly _rendererReadyListeners: (() => void)[] = [];
  private _isRendererReady = false;
}