import { COMMAND_CONFIG_KEY } from "../../../common/config/command";
import { MOUSE_TRAIL_CONFIG_KEY } from "../../../common/config/mouseTrail";
import type { BoardToolbarWindow } from "../../../common/backend/backendRpcApi";
import { DESKTOP_BOARD_CONFIG_KEY } from "../../../common/config/desktopBoard";
import { BridgeRouter } from "../../../vendor/ddts-ws-bridge/src/rpc";
import { gApplicationPaths } from "../infra/applicationPaths";
import { gConfigManager } from "./infra/configManager";
import { gCliBridge } from "./services/cli/cliBridge";
import { gNativeWorkerService } from "./services/nativeWorker/nativeWorkerService";
import { gTaskManager } from "./services/tasks/taskManager";
import { gPtyFactory } from "./services/terminal/ptyFactory";
import { gTerminalRuntimeService } from "./services/terminal/terminalRuntimeService";
import { gUacBrokerService } from "./services/uacBroker/uacBrokerService";
import { gLocalTreeViewDataProvider } from "./services/treeView/localTreeViewDataProvider";
import { BackendBusinessRpcObjectRegistry } from "./bridge/rpc_object_registry/registerBusinessRpcObjects";
import { gUpdateService } from "./services/update/updateService";

export class BackendApplication {
  public async start(toolbar: BoardToolbarWindow): Promise<void> {
    gNativeWorkerService.getDesktopBoardService().setToolbar(toolbar);
    BackendBusinessRpcObjectRegistry.register(BridgeRouter.getRouter());
    gUacBrokerService.onDisconnect(() => gTerminalRuntimeService.onUacBrokerDisconnect());
    await gCliBridge.start(gApplicationPaths.userDataDir);
    await this._updateTerminalInitialPath();
    this._unsubscribeConfigChanges = gConfigManager.onChange((configKey) => {
      if (configKey === COMMAND_CONFIG_KEY) void this._updateTerminalInitialPath();
      if (configKey === MOUSE_TRAIL_CONFIG_KEY) {
        void this._updateMouseTrailConfig().catch((error: unknown) => {
          const message = error instanceof Error ? error.message : String(error);
          console.error(`[mouse-trail] configuration apply failed: ${message}`);
        });
      }
      if (configKey === DESKTOP_BOARD_CONFIG_KEY) {
        void this._updateDesktopBoardConfig().catch((error: unknown) => {
          const message = error instanceof Error ? error.message : String(error);
          console.error(`[desktop-board] configuration apply failed: ${message}`);
        });
      }
    });
    await this._updateMouseTrailConfig();
    await this._updateDesktopBoardConfig();
    gTaskManager.startQueuedTasks();
  }

  public async dispose(): Promise<void> {
    this._unsubscribeConfigChanges?.();
    this._unsubscribeConfigChanges = null;
    await gNativeWorkerService.dispose();
    await gPtyFactory.dispose();
    await gCliBridge.stop();
    await gTerminalRuntimeService.disposeAll();
    gTaskManager.disposeAll();
    await gUacBrokerService.dispose();
    await gTerminalRuntimeService.clearTemporaryDirectory();
    await gLocalTreeViewDataProvider.dispose();
  }

  public getRestartExecutablePath(): Promise<string> {
    return gUpdateService.getRestartExecutablePath();
  }

  private async _updateTerminalInitialPath(): Promise<void> {
    try {
      const config = gConfigManager.get(COMMAND_CONFIG_KEY);
      gPtyFactory.setInitialPath(config.terminalInitialPath);
      await gUacBrokerService.setTerminalInitialPath(config.terminalInitialPath);
    } catch (error: unknown) {
      const message = error instanceof Error ? error.message : String(error);
      console.error(`[terminal] prewarming configuration failed: ${message}`);
    }
  }

  private _updateMouseTrailConfig(): Promise<void> {
    const config = gConfigManager.get(MOUSE_TRAIL_CONFIG_KEY);
    return gNativeWorkerService.getMouseTrailService().applyConfig(config);
  }

  private _updateDesktopBoardConfig(): Promise<void> {
    return gNativeWorkerService.getDesktopBoardService().applyConfig(gConfigManager.get(DESKTOP_BOARD_CONFIG_KEY));
  }

  private _unsubscribeConfigChanges: (() => void) | null = null;
}

export const gBackendApplication = new BackendApplication();