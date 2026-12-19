import { MouseTrailService } from "./mouseTrailService";
import { DesktopBoardService } from "./desktopBoardService";
import { NativeWorker } from "./nativeWorker";
import type { NativeWorkerFeatureService } from "./nativeWorkerFeatureService";
import { NativeWorkerHostMessageId, NativeWorkerMessageId } from "./nativeWorkerProtocol";

export class NativeWorkerService {
  public constructor() {
    this._mouseTrailService = new MouseTrailService((service) => this._onConfigChange(service), this);
    this._desktopBoardService = new DesktopBoardService((service) => this._onConfigChange(service), this);
    this._services = [this._mouseTrailService, this._desktopBoardService];
    this._worker.onUnexpectedExit(() => this._onUnexpectedExit());
    this._worker.onMessage((id, message) => {
      if (id === NativeWorkerHostMessageId.HELLO) {
        this._handleHello(message);
        return true;
      }
      return this._services.some((service) => service.onMessage(id, message));
    });
  }

  public getState() {
    return this._worker.getState();
  }

  public getMouseTrailService(): MouseTrailService {
    return this._mouseTrailService;
  }

  public getDesktopBoardService(): DesktopBoardService {
    return this._desktopBoardService;
  }

  public send(id: number, message: Buffer): Promise<Buffer | null> {
    return this._enqueue(async () => {
      if (this._isDisposed) throw new Error("Native worker service is closed.");
      const state = this._worker.getState();
      if (this._initializationStatus === "not-started" && state.processStatus === "stopped" && state.error === null) return null;
      if (this._initializationStatus !== "ready" || state.processStatus !== "running" || state.processId === null || state.error !== null) {
        throw new Error("Native worker is not initialized or running.");
      }
      return this._worker.send(id, message);
    });
  }

  public init(): Promise<void> {
    return this._enqueue(() => this._init());
  }

  public shutdown(): Promise<void> {
    return this._enqueue(() => this._shutdown());
  }

  public dispose(): Promise<void> {
    this._isDisposed = true;
    this._cancelRestart();
    this._cancelIdleShutdown();
    return this._enqueue(async () => {
      await this._shutdown();
      await this._worker.dispose();
    });
  }

  private _enqueue<Result>(operation: () => Promise<Result>): Promise<Result> {
    const result = this._queue.then(operation);
    this._queue = result.then(() => undefined, () => undefined);
    return result;
  }

  private async _onConfigChange(changedService: NativeWorkerFeatureService): Promise<void> {
    if (this._isDisposed) throw new Error("Native worker service is closed.");
    const required = changedService.isWorkerRequired();
    const reenabled = required && this._disabledServices.delete(changedService);
    if (required) {
      this._cancelIdleShutdown();
    } else {
      this._disabledServices.add(changedService);
    }
    await this._enqueue(async () => {
      if (this._isDisposed) {
        throw new Error("Native worker service is closed.");
      }
      if (reenabled && changedService.isWorkerRequired()) {
        this._lastRestartAt = null;
        if (this._restartBlocked) {
          await this._shutdown();
          this._restartBlocked = false;
        }
      }
      return this._syncWorkerLifecycle();
    });
  }

  private _onUnexpectedExit(): void {
    if (this._isDisposed || this._isShuttingDown || this._initializationStatus !== "ready" || this._restartTimer !== null) {
      return;
    }
    this._cancelIdleShutdown();
    if (!this._services.some((service) => service.isWorkerRequired())) {
      this._restartBlocked = true;
      return;
    }
    if (this._lastRestartAt !== null && performance.now() - this._lastRestartAt < 30_000) {
      this._restartBlocked = true;
      console.error("Native worker exited within 30 seconds of restart. Automatic restart disabled.");
      return;
    }
    console.warn("Native worker exited unexpectedly. Restarting in 1 second.");
    const timer = setTimeout(() => {
      void this._enqueue(async () => {
        if (this._restartTimer !== timer || this._isDisposed) {
          return;
        }
        this._restartTimer = null;
        try {
          await this._shutdown();
          if (this._isDisposed || !this._services.some((service) => service.isWorkerRequired())) {
            return;
          }
          this._lastRestartAt = performance.now();
          await this._init();
        } catch (error: unknown) {
          this._restartBlocked = true;
          console.error("Native worker automatic restart failed.", error);
        }
      });
    }, 1000);
    this._restartTimer = timer;
  }

  private _cancelRestart(): void {
    if (this._restartTimer !== null) {
      clearTimeout(this._restartTimer);
      this._restartTimer = null;
    }
  }

  private async _syncWorkerLifecycle(): Promise<void> {
    if (this._services.some((service) => service.isWorkerRequired())) {
      return this._init();
    }
    if (this._idleShutdownTimer !== null || this._worker.getState().processStatus !== "running") return;
    const timer = setTimeout(() => {
      void this._enqueue(async () => {
        if (this._idleShutdownTimer !== timer || this._isDisposed) return;
        this._idleShutdownTimer = null;
        if (this._services.some((service) => service.isWorkerRequired())) return;
        await this._shutdown();
      }).catch((error: unknown) => {
        console.error("Native worker idle shutdown failed.", error);
      });
    }, 3000);
    this._idleShutdownTimer = timer;
  }

  private _cancelIdleShutdown(): void {
    if (this._idleShutdownTimer === null) return;
    clearTimeout(this._idleShutdownTimer);
    this._idleShutdownTimer = null;
  }

  private async _init(): Promise<void> {
    if (this._isDisposed) throw new Error("Native worker service is closed.");
    if (this._restartBlocked || this._restartTimer !== null) {
      throw new Error("Native worker restart is blocked or pending.");
    }
    this._cancelIdleShutdown();
    const shouldForceUac = this._mouseTrailService.shouldForceUac();
    const state = this._worker.getState();
    if (this._initializationStatus === "ready" && state.processStatus === "running") {
      if (!shouldForceUac || state.isUac) return;
      await this._shutdown();
    }
    if (this._initializationStatus !== "not-started") {
      throw new Error("Stop the native worker before initializing it again.");
    }
    const { processId, token } = await this._worker.start(shouldForceUac);
    this._initializationStatus = "started";
    await this._sendInit(processId, token);
    for (const service of this._services) {
      const request = service.getConfigRequest();
      if (request === null) continue;
      const result = await this._worker.send(request.id, request.message);
      if (result.length !== 0) throw new Error("Invalid native feature configuration response.");
    }
    this._initializationStatus = "ready";
  }

  private async _shutdown(): Promise<void> {
    this._cancelRestart();
    this._cancelIdleShutdown();
    this._isShuttingDown = true;
    try {
      const state = this._worker.getState();
      if (this._initializationStatus === "ready" && state.processStatus === "running" && state.processId !== null) {
        await this._sendShutdown();
      }
      await this._worker.stop();
      this._initializationStatus = "not-started";
    } finally {
      this._isShuttingDown = false;
    }
  }

  private async _sendInit(expectedProcessId: number, expectedToken: string): Promise<void> {
    const result = await this._worker.send(NativeWorkerMessageId.INIT, Buffer.alloc(0));
    if (result.length !== 36 || result.readUInt32LE(0) !== expectedProcessId
      || !result.subarray(4).equals(Buffer.from(expectedToken, "ascii"))) {
      this._worker.rejectResponse("Native worker identity was rejected.");
    }
  }

  private async _sendShutdown(): Promise<void> {
    const result = await this._worker.send(NativeWorkerMessageId.SHUTDOWN, Buffer.alloc(0));
    if (result.length !== 0) this._worker.rejectResponse("Invalid native worker shutdown response.");
    this._worker.expectClose();
  }

  private _handleHello(message: Buffer): void {
    let result: Buffer;
    let isSuccessful = true;
    try {
      if (message.length !== 0) throw new Error("Hello message must be empty.");
      result = Buffer.from("hello", "utf8");
    } catch {
      isSuccessful = false;
      result = Buffer.from("Hello request rejected.", "utf8");
    }
    this._worker.respond(NativeWorkerHostMessageId.HELLO, isSuccessful, result);
  }

  private readonly _worker = new NativeWorker();
  private readonly _mouseTrailService: MouseTrailService;
  private readonly _desktopBoardService: DesktopBoardService;
  private readonly _services: readonly NativeWorkerFeatureService[];
  private readonly _disabledServices = new Set<NativeWorkerFeatureService>();
  private _isShuttingDown = false;
  private _restartBlocked = false;
  private _restartTimer: NodeJS.Timeout | null = null;
  private _lastRestartAt: number | null = null;
  private _isDisposed = false;
  private _initializationStatus: "not-started" | "started" | "ready" = "not-started";
  private _idleShutdownTimer: NodeJS.Timeout | null = null;
  private _queue: Promise<void> = Promise.resolve();
}

export const gNativeWorkerService = new NativeWorkerService();