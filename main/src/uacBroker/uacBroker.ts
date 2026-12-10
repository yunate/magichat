import type { Socket } from "node:net";
import { spawn, type ChildProcess } from "node:child_process";
import { applicationPathsOptionsSerializer, type ApplicationPathsOptions } from "../../../common/applicationPaths";
import type { TerminalRuntimeServiceApi } from "../../../common/terminal";
import { ValidateUtils } from "../../../common/validator";
import { BridgePeer } from "../../../common/ipc_bridge/peer";
import { PipeBridgeSocket } from "../../../common/ipc_bridge/pipeBridgeSocket";
import { BridgeRouter } from "../../../common/ipc_bridge/rpc";
import type {
  NativeWorkerEventsClientRpcApi,
  UacBrokerReadyInfo,
  UacBrokerServerRpcApi,
} from "../../../common/uac/uacBrokerRpcApi";
import { UacBrokerRpcObjectRegistry } from "./bridge/rpc_object_registry/registerRpcObjects";
import { FileOccupancyUacRpcObject } from "./fileOccupancy/fileOccupancyUacRpcObject";
import { gApplicationPaths } from "../infra/applicationPaths";
import { gPtyFactory } from "../backend/services/terminal/ptyFactory";
import { gTerminalRuntimeService } from "../backend/services/terminal/terminalRuntimeService";
import { ProcessExitMonitor } from "./processExitMonitor";
import { WindowsServiceService } from "./windowsService/windowsServiceService";

export class UacBroker implements UacBrokerServerRpcApi {
  public constructor(
    socket: Socket,
    mainProcessId: number,
    token: string,
    nativeToolsPath: string,
  ) {
    this._mainProcessId = mainProcessId;
    this._token = token;
    this._mainProcessMonitor = new ProcessExitMonitor(mainProcessId);
    void this._mainProcessMonitor.waitForExit().then((hasExited) => {
      if (hasExited) process.exit(0);
    }).catch((error: unknown) => {
      console.error("UAC Broker process monitor failed.", error);
      process.exit(1);
    });
    this._bridgeSocket = new PipeBridgeSocket(socket);
    this._peer.setSocket(this._bridgeSocket, "main");
    this._fileOccupancyRpcObject = new FileOccupancyUacRpcObject(
      this._peer,
      nativeToolsPath,
    );
    UacBrokerRpcObjectRegistry.register(this, this._fileOccupancyRpcObject);
    BridgeRouter.getRouter().startDispatchMessage(this._peer);
    this._bridgeSocket.start();
  }

  public getReadyInfo(): UacBrokerReadyInfo {
    return { processId: process.pid, token: this._token };
  }

  public init(options: ApplicationPathsOptions): void {
    applicationPathsOptionsSerializer.validate(options);
    gApplicationPaths.init(options);
  }

  public setTerminalInitialPath(initialPath: string): void {
    gPtyFactory.setInitialPath(initialPath);
  }

  public getUacTerminalRuntimeService(): TerminalRuntimeServiceApi {
    return BridgeRouter.returnRemoteObj(gTerminalRuntimeService);
  }

  public async startNativeWorker(pipePath: string, token: string, events: NativeWorkerEventsClientRpcApi): Promise<number> {
    if (typeof token !== "string" || !/^[a-f0-9]{32}$/.test(token)
      || pipePath !== `\\\\.\\pipe\\magichat-native-worker-${this._mainProcessId}-${token}`
      || events === null || typeof events !== "object" || typeof events.onExit !== "function") {
      throw new Error("Invalid native worker launch parameters");
    }
    if (this._nativeWorker !== null) throw new Error("Native worker is already started");
    const child = spawn(gApplicationPaths.nativeWorkerExecutablePath, [pipePath, token], {
      windowsHide: true,
      stdio: ["ignore", "inherit", "inherit"],
    });
    this._nativeWorker = child;
    child.once("close", () => {
      if (this._nativeWorker === child) this._nativeWorker = null;
      const processId = child.pid;
      if (processId === undefined) return;
      void Promise.resolve().then(() => events.onExit(processId)).catch((error: unknown) => {
        console.error("Native worker exit notification failed.", error);
      });
    });
    return new Promise<number>((resolve, reject) => {
      child.once("error", () => reject(new Error("Could not start elevated native worker")));
      child.once("spawn", () => {
        if (child.pid === undefined) {
          reject(new Error("Native worker has no process ID"));
          return;
        }
        resolve(child.pid);
      });
    });
  }

  public async shutdown(): Promise<void> {
    if (this._nativeWorker !== null) throw new Error("Native worker must exit before shutting down UAC Broker");
    await gPtyFactory.dispose();
    await this._mainProcessMonitor.dispose();
    setImmediate(() => {
      void this._peer.close().catch((error: unknown): void => {
        this._handleConnectionError(error instanceof Error ? error : new Error(String(error)));
      });
    });
  }

  public installWindowsService(applicationDirectory: string, allowEveryoneToController = false): Promise<void> {
    ValidateUtils.ensureBoolean(allowEveryoneToController, "Service control permission option must be a boolean.");
    return this._windowsService.install(applicationDirectory, allowEveryoneToController);
  }

  public startWindowsService(): Promise<void> {
    return this._windowsService.start();
  }

  public stopWindowsService(): Promise<void> {
    return this._windowsService.stop();
  }

  public uninstallWindowsService(): Promise<void> {
    return this._windowsService.uninstall();
  }

  private _handleConnectionError(error: Error): void {
    console.error(`UAC Broker connection failed: ${error.message}`);
    process.exitCode = 1;
  }

  private readonly _peer = new BridgePeer();
  private readonly _windowsService = new WindowsServiceService();
  private readonly _bridgeSocket: PipeBridgeSocket;
  private readonly _fileOccupancyRpcObject: FileOccupancyUacRpcObject;
  private readonly _mainProcessId: number;
  private readonly _token: string;
  private readonly _mainProcessMonitor: ProcessExitMonitor;
  private _nativeWorker: ChildProcess | null = null;
}