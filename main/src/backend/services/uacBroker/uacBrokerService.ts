import { randomUUID } from "node:crypto";
import { spawn } from "node:child_process";
import net from "node:net";
import type { Server, Socket } from "node:net";
import { DEFAULT_COMMAND_TERMINAL_INITIAL_PATH } from "../../../../../common/config/command";
import { BridgePeer } from "../../../../../vendor/ddts-ws-bridge/src/peer";
import { PipeBridgeSocket } from "../../../../../common/ipc_bridge/pipeBridgeSocket";
import { BridgeRouter, type RemoteObject } from "../../../../../vendor/ddts-ws-bridge/src/rpc";
import type { TerminalRuntimeServiceApi } from "../../../../../common/terminal";
import type { FileServerRpcApi } from "../../../../../common/file/fileRpcApi";
import type {
  UacBrokerReadyInfo,
  UacBrokerServerRpcApi,
} from "../../../../../common/uac/uacBrokerRpcApi";
import { gApplicationPaths } from "../../../infra/applicationPaths";
import { FileOccupancyService } from "../fileOccupancy/fileOccupancyService";
import { createUacBrokerServerRpcObject } from "./remote_rpc_objects/uacBroker";
import { WindowsServiceClient, WindowsServiceLaunchError } from "./windowsServiceClient";

type UacBrokerConnection = Readonly<{
  broker: RemoteObject<UacBrokerServerRpcApi>;
  peer: BridgePeer;
}>;

export class UacBrokerService {
  public async getFileService(): Promise<RemoteObject<FileServerRpcApi>> {
    await this._ensureInitialized();
    const connection = this._connection;
    if (connection === null) throw new Error("UAC Broker connection is not initialized");
    this._fileServicePromise ??= connection.broker.getFileService();
    return this._fileServicePromise;
  }

  public onDisconnect(handler: () => void): void {
    this._disconnectHandler = handler;
  }

  public async installWindowsService(applicationDirectory: string, allowEveryoneToController = false): Promise<void> {
    await this._ensureInitialized();
    const connection = this._connection;
    if (connection === null) throw new Error("UAC Broker connection is not initialized");
    await connection.broker.installWindowsService(applicationDirectory, allowEveryoneToController);
  }

  public async startWindowsService(): Promise<void> {
    await this._ensureInitialized();
    const connection = this._connection;
    if (connection === null) throw new Error("UAC Broker connection is not initialized");
    await connection.broker.startWindowsService();
  }

  public async stopWindowsService(): Promise<void> {
    await this._ensureInitialized();
    const connection = this._connection;
    if (connection === null) throw new Error("UAC Broker connection is not initialized");
    await connection.broker.stopWindowsService();
  }

  public async uninstallWindowsService(): Promise<void> {
    await this._ensureInitialized();
    const connection = this._connection;
    if (connection === null) throw new Error("UAC Broker connection is not initialized");
    await connection.broker.uninstallWindowsService();
  }

  public isRunning(): boolean {
    return this._connection !== null && this._connection.peer.isConnected();
  }

  public async getUacTerminalRuntimeService(): Promise<RemoteObject<TerminalRuntimeServiceApi>> {
    if (this._terminalRuntimeServicePromise !== null) return this._terminalRuntimeServicePromise;
    await this._ensureInitialized();
    const connection = this._connection;
    if (connection === null) throw new Error("UAC Broker connection is not initialized");
    this._terminalRuntimeServicePromise ??= connection.broker.getUacTerminalRuntimeService();
    return this._terminalRuntimeServicePromise;
  }

  public getExistingUacTerminalRuntimeService(): Promise<RemoteObject<TerminalRuntimeServiceApi>> | null {
    if (!this._peer?.isConnected()) return null;
    return this._terminalRuntimeServicePromise;
  }

  public async startNativeWorker(pipePath: string, token: string, shouldInitialize: boolean): Promise<{
    processId: number;
    exited: Promise<void>;
  }> {
    if (shouldInitialize) await this._ensureInitialized();
    const connection = this._connection;
    if (connection === null || !connection.peer.isConnected()) throw new Error("UAC Broker connection is not initialized");
    let exitedProcessId: number | null = null;
    let reportExit: ((processId: number) => void) | null = null;
    const processId = await connection.broker.startNativeWorker(pipePath, token, BridgeRouter.returnRemoteObj({
      onExit(processId: number): void {
        exitedProcessId = processId;
        reportExit?.(processId);
      },
    }));
    let unsubscribe = (): void => {};
    const exited = new Promise<void>((resolve, reject) => {
      reportExit = (exitedId) => {
        if (exitedId !== processId) reject(new Error("Native worker exit identity is invalid"));
        else resolve();
      };
      unsubscribe = connection.peer.onDisconnect(() => reject(new Error("UAC Broker connection closed")));
      if (!connection.peer.isConnected()) reject(new Error("UAC Broker connection closed"));
      else if (exitedProcessId !== null) reportExit(exitedProcessId);
    }).finally(() => unsubscribe());
    return { processId, exited };
  }

  public async getFileOccupancyService(): Promise<FileOccupancyService> {
    await this._ensureInitialized();
    if (this._fileOccupancyService === null) {
      throw new Error("File occupancy service is not initialized");
    }
    return this._fileOccupancyService;
  }

  public getExistingFileOccupancyService(): FileOccupancyService {
    if (this._fileOccupancyService === null) {
      throw new Error("File occupancy service is not initialized");
    }
    return this._fileOccupancyService;
  }

  public async setTerminalInitialPath(initialPath: string): Promise<void> {
    if (this._terminalInitialPath === initialPath) return;
    this._terminalInitialPath = initialPath;
    await this._connection?.broker.setTerminalInitialPath(initialPath);
  }

  public async dispose(): Promise<void> {
    const initializationAbortController = this._initializationAbortController;
    if (initializationAbortController !== null) {
      initializationAbortController.abort();
      return;
    }
    const connection = this._connection;
    if (connection === null) return;
    await connection.broker.shutdown();
    await connection.peer.waitForDisconnect();
    this._resetConnection(connection.peer);
  }

  private async _ensureInitialized(): Promise<void> {
    this._initializationPromise ??= (async (): Promise<UacBrokerConnection> => {
      const pipeName = `magichat-uac-${process.pid}-${randomUUID().replaceAll("-", "")}`;
      const token = randomUUID().replaceAll("-", "");
      const server = net.createServer();
      const initializationAbortController = new AbortController();
      let serviceStartupTimeout: NodeJS.Timeout | null = null;
      this._initializationAbortController = initializationAbortController;
      try {
        const socketPromise = this._listenForBroker(server, pipeName, initializationAbortController.signal);
        const [brokerProcessId, socket] = await Promise.all([
          this._launchBroker(pipeName, token, initializationAbortController.signal, () => {
            serviceStartupTimeout = setTimeout(() => initializationAbortController.abort(
              new Error("Service-created UAC Broker did not become ready in time; no second launch was attempted."),
            ), 30_000);
          }),
          socketPromise,
        ]);
        initializationAbortController.signal.throwIfAborted();
        server.close();
        const peer = new BridgePeer();
        const bridgeSocket = new PipeBridgeSocket(socket);
        this._peer = peer;
        peer.setSocket(bridgeSocket, "uac-broker");
        initializationAbortController.signal.addEventListener(
          "abort",
          () => void peer.close(),
          { once: true },
        );
        peer.onDisconnect(() => {
          this._resetConnection(peer);
          this._disconnectHandler?.();
        });
        BridgeRouter.getRouter().startDispatchMessage(peer);
        bridgeSocket.start();
        const broker = await createUacBrokerServerRpcObject(peer);
        await broker.init(gApplicationPaths.getOptions());
        const readyInfo: unknown = await broker.getReadyInfo();
        UacBrokerService._validateReadyInfo(readyInfo);
        if (brokerProcessId !== null && readyInfo.processId !== brokerProcessId) {
          throw new Error("UAC Broker process identity is invalid");
        }
        if (readyInfo.token !== token) {
          throw new Error("UAC Broker authentication failed");
        }

        this._fileOccupancyService = await FileOccupancyService.create(peer);
        const connection = { broker, peer };
        this._connection = connection;
        await broker.setTerminalInitialPath(this._terminalInitialPath);
        return connection;
      } catch (error) {
        server.close();
        void this._peer?.close();
        this._resetConnection(this._peer);
        throw error;
      } finally {
        if (serviceStartupTimeout !== null) clearTimeout(serviceStartupTimeout);
        if (this._initializationAbortController === initializationAbortController) {
          this._initializationAbortController = null;
        }
      }
    })();
    try {
      await this._initializationPromise;
    } catch (error) {
      this._initializationPromise = null;
      this._fileOccupancyService = null;
      throw error;
    }
  }

  private static _quoteWindowsArgument(argument: string): string {
    return `"${argument.replace(/(\\*)"/g, '$1$1\\"').replace(/(\\+)$/, "$1$1")}"`;
  }

  private async _launchBroker(
    pipeName: string,
    token: string,
    signal: AbortSignal,
    onServiceStarted: () => void,
  ): Promise<number | null> {
    const commandLine = [
      gApplicationPaths.jsLauncherExecutablePath,
      "--elevated",
      process.execPath,
      gApplicationPaths.uacBrokerEntryPath,
      "true",
      "--pipe-name", pipeName,
      "--main-pid", process.pid.toString(),
      "--token", token,
      "--native-tools-path", gApplicationPaths.nativeToolsDirectoryPath,
    ].map(UacBrokerService._quoteWindowsArgument).join(" ");
    try {
      await this._windowsServiceClient.launch(commandLine, true, signal);
    } catch (error) {
      if (signal.aborted || !(error instanceof WindowsServiceLaunchError) || !error.canFallback) throw error;
      console.warn("Service broker launch failed. Requesting UAC elevation.", error.message);
      return this._launchBrokerWithUac(pipeName, token, signal);
    }
    signal.throwIfAborted();
    onServiceStarted();
    return null;
  }

  private _launchBrokerWithUac(pipeName: string, token: string, signal: AbortSignal): Promise<number> {
    return new Promise((resolve, reject) => {
      const child = spawn(gApplicationPaths.jsLauncherExecutablePath, [
        gApplicationPaths.uacBrokerEntryPath,
        "true",
        "--pipe-name",
        pipeName,
        "--main-pid",
        process.pid.toString(),
        "--token",
        token,
        "--native-tools-path",
        gApplicationPaths.nativeToolsDirectoryPath,
        ...(gApplicationPaths.isPackaged ? ["--need-fix-service"] : []),
      ], {
        signal,
        windowsHide: true,
      });
      const stdout: Buffer[] = [];
      const stderr: Buffer[] = [];
      let outputError: Error | null = null;
      const appendOutput = (target: Buffer[], chunk: Buffer): void => {
        if (outputError !== null) return;
        try {
          UacBrokerService._appendOutput(target, chunk);
        } catch (error) {
          outputError = error instanceof Error ? error : new Error(String(error));
          child.kill();
        }
      };
      child.stdout.on("data", (chunk: Buffer) => appendOutput(stdout, chunk));
      child.stderr.on("data", (chunk: Buffer) => appendOutput(stderr, chunk));
      child.once("error", (error) => reject(new Error(`Failed to start UAC Broker: ${error.message}`)));
      child.once("close", (exitCode) => {
        if (outputError !== null) {
          reject(outputError);
          return;
        }
        if (exitCode !== 0) {
          const detail = Buffer.concat(stderr).toString("utf8").trim();
          reject(new Error(detail.length > 0
            ? `Failed to start UAC Broker: ${detail}`
            : "UAC Broker elevation was canceled or failed"));
          return;
        }
        try {
          resolve(UacBrokerService._parseBrokerProcessId(Buffer.concat(stdout).toString("utf8")));
        } catch (error) {
          reject(error);
        }
      });
    });
  }

  private _listenForBroker(server: Server, pipeName: string, signal: AbortSignal): Promise<Socket> {
    return new Promise((resolve, reject) => {
      const onError = (error: Error): void => {
        reject(new Error(`Failed to create UAC Broker pipe: ${error.message}`));
      };
      const onAbort = (): void => {
        reject(signal.reason instanceof Error
          ? signal.reason
          : new Error("UAC Broker startup canceled because the application is shutting down"));
      };
      server.once("error", onError);
      signal.addEventListener("abort", onAbort, { once: true });
      server.once("connection", (socket) => {
        server.removeListener("error", onError);
        signal.removeEventListener("abort", onAbort);
        resolve(socket);
      });
      server.listen({ path: `\\\\.\\pipe\\${pipeName}`, signal });
    });
  }

  private _resetConnection(peer: BridgePeer | null): void {
    if (this._peer !== peer) return;
    this._peer = null;
    this._connection = null;
    this._initializationPromise = null;
    this._fileOccupancyService = null;
    this._terminalRuntimeServicePromise = null;
    this._fileServicePromise = null;
  }

  private static _appendOutput(target: Buffer[], chunk: Buffer): void {
    const currentLength = target.reduce((length, item) => length + item.length, 0);
    if (currentLength + chunk.length > UacBrokerService._MAX_LAUNCH_OUTPUT_LENGTH) {
      throw new Error("UAC Broker launcher output is too large");
    }
    target.push(chunk);
  }

  private static _parseBrokerProcessId(output: string): number {
    const normalized = output.trim();
    if (!/^\d+$/.test(normalized)) throw new Error("UAC Broker launcher output is invalid");
    const processId = Number(normalized);
    if (!Number.isSafeInteger(processId) || processId <= 0 || processId > 0xffff_ffff) {
      throw new Error("UAC Broker process ID is invalid");
    }
    return processId;
  }

  private static _validateReadyInfo(value: unknown): asserts value is UacBrokerReadyInfo {
    if (value === null
      || typeof value !== "object"
      || !("processId" in value)
      || !("token" in value)
      || !Number.isSafeInteger(value.processId)
      || typeof value.processId !== "number"
      || value.processId <= 0
      || value.processId > 0xffff_ffff
      || typeof value.token !== "string"
      || !/^[a-f0-9]{32}$/.test(value.token)) {
      throw new Error("UAC Broker ready info is invalid");
    }
  }

  private static readonly _MAX_LAUNCH_OUTPUT_LENGTH = 4096;
  private readonly _windowsServiceClient = new WindowsServiceClient();
  private _peer: BridgePeer | null = null;
  private _connection: UacBrokerConnection | null = null;
  private _initializationPromise: Promise<UacBrokerConnection> | null = null;
  private _initializationAbortController: AbortController | null = null;
  private _fileOccupancyService: FileOccupancyService | null = null;
  private _terminalRuntimeServicePromise: Promise<RemoteObject<TerminalRuntimeServiceApi>> | null = null;
  private _fileServicePromise: Promise<RemoteObject<FileServerRpcApi>> | null = null;
  private _terminalInitialPath = DEFAULT_COMMAND_TERMINAL_INITIAL_PATH;
  private _disconnectHandler: (() => void) | null = null;
}

export const gUacBrokerService = new UacBrokerService();