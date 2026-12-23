import "./infra/initializeApplicationPaths";
import { app, BrowserWindow, dialog, Menu, Tray } from "electron";
import type { Event } from "electron";
import fs from "node:fs";
import path from "node:path";
import { BridgeRouter } from "../../vendor/ddts-ws-bridge/src/rpc";
import { RpcObjectRegistry } from "./bridge/rpc_object_registry/registerRpcObjects";
import { gApplicationPaths } from "./infra/applicationPaths";
import { gLogger } from "./infra/logger";
import { gBackendProcess } from "./backendProcess";
import { Installer } from "./installer/installer";
import { WindowFactory } from "./window/windowFactory";
import { WindowManager } from "./window/windowManager";

class Application {
  public run(): void {
    this._configureChromiumScheduling();
    const hasSingleInstanceLock = app.requestSingleInstanceLock();
    if (!hasSingleInstanceLock) {
      app.quit();
      return;
    }

    app.on("second-instance", () => this._bringPrimaryWindowToFront());
    void app.whenReady().then(() => this._onReady());
    app.on("window-all-closed", () => {
      if (process.platform !== "darwin") app.quit();
    });
    app.on("before-quit", (event) => this._onBeforeQuit(event));
  }

  private _configureChromiumScheduling(): void {
    app.commandLine.appendSwitch("disable-renderer-backgrounding");
    app.commandLine.appendSwitch("disable-background-timer-throttling");
    app.commandLine.appendSwitch("disable-backgrounding-occluded-windows");
  }

  private _bringPrimaryWindowToFront(): void {
    if (this._isShutdownStarted) return;
    const browserWindow = BrowserWindow.getAllWindows().find((window) => window !== this._boardToolbar);
    if (browserWindow === undefined) return;
    if (browserWindow.isMinimized()) browserWindow.restore();
    if (!browserWindow.isVisible()) browserWindow.show();
    browserWindow.moveTop();
    browserWindow.focus();
  }

  private _showPrimaryWindow(): void {
    const browserWindow = BrowserWindow.getAllWindows().find((window) => window !== this._boardToolbar);
    if (browserWindow === undefined) return;
    if (browserWindow.isMinimized()) browserWindow.restore();
    browserWindow.show();
    browserWindow.moveTop();
    browserWindow.focus();
  }

  private async _shutdown(): Promise<void> {
    console.log("[main] Shutdown started.");
    this._tray?.destroy();
    this._tray = null;
    await WindowManager.getInstance().forEachWindow((window) => window.browserWindow.hide());
    await gBackendProcess.dispose();
    this._boardToolbar?.destroy();
    await WindowManager.getInstance().disposeAll();
    console.log("[main] Shutdown completed.");
    await gLogger.dispose();
  }

  private _createTray(): void {
    const tray = new Tray(gApplicationPaths.appIconPath);
    tray.setToolTip("MagicHat");
    tray.setContextMenu(Menu.buildFromTemplate([
      { label: "Open", click: () => this._showPrimaryWindow() },
      {
        label: "Close",
        click: () => {
          void WindowManager.getInstance().forEachWindow((window) => window.requestClose());
        },
      },
    ]));
    tray.on("double-click", () => this._showPrimaryWindow());
    this._tray = tray;
  }

  private async _ensureInstalled(): Promise<boolean> {
    try {
      if (!gApplicationPaths.isPackaged) return true;
      const applicationDirectory = path.dirname(gApplicationPaths.getOptions().executablePath);
      const installer = new Installer();
      await installer.postInstall(applicationDirectory);
      return true;
    } catch (error: unknown) {
      const message = error instanceof Error ? error.message : String(error);
      console.error(`[main] Post-install failed: ${message}`);
      dialog.showErrorBox("MagicHat installation failed", message);
      app.exit(1);
      return false;
    }
  }

  private async _onReady(): Promise<void> {
    await gLogger.start();
    const buildVersion = fs.readFileSync(gApplicationPaths.buildVersionPath, "utf8").trim();
    console.log(`[main] Application started. Version: ${buildVersion}.`);
    if (!await this._ensureInstalled()) return;
    RpcObjectRegistry.register(BridgeRouter.getRouter());
    const toolbar = WindowFactory.createBoardToolbar();
    this._boardToolbar = toolbar;
    await gBackendProcess.start(toolbar.getNativeWindowHandle().readUInt32LE());
    await WindowFactory.loadBoardToolbar(toolbar);
    await WindowFactory.createWindow();
    this._createTray();
    app.on("activate", () => {
      if (BrowserWindow.getAllWindows().length === 0) void WindowFactory.createWindow();
    });
  }

  private _onBeforeQuit(event: Event): void {
    if (this._isShutdownComplete) return;
    event.preventDefault();
    if (this._isShutdownStarted) return;
    this._isShutdownStarted = true;
    void this._shutdown().then(
      () => {
        this._isShutdownComplete = true;
        app.quit();
      },
      (error: unknown) => {
        const message = error instanceof Error
          ? `${error.name}: ${error.message}`
          : `Unknown exception: ${String(error)}`;
        console.error(`[main] ${message}`);
      },
    );
  }

  private _isShutdownStarted = false;
  private _isShutdownComplete = false;
  private _tray: Tray | null = null;
  private _boardToolbar: BrowserWindow | null = null;
}

new Application().run();