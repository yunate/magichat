import { spawn } from "node:child_process";
import { randomBytes } from "node:crypto";
import { createServer, type Server, type Socket } from "node:net";
import { gApplicationPaths } from "../../../infra/applicationPaths";
import { gUacBrokerService } from "../uacBroker/uacBrokerService";

type NativeWorkerProcessState = {
  processStatus: "stopped" | "starting" | "running" | "stopping" | "error";
  processId: number | null;
  isUac: boolean;
  error: string | null;
};

type NativeWorkerIdentity = {
  processId: number;
  token: string;
  isUac: boolean;
};

type StartedNativeWorker = {
  processId: number;
  exited: Promise<void>;
};

type PendingRequest = {
  id: number;
  resolve: (message: Buffer) => void;
  reject: (error: Error) => void;
  timer: ReturnType<typeof setTimeout>;
};

export class NativeWorker {
  public getState(): NativeWorkerProcessState {
    return {
      processStatus: this._status,
      processId: this._processId,
      isUac: this._identity?.isUac ?? false,
      error: this._error,
    };
  }

  public dispose(): Promise<void> {
    this._isDisposed = true;
    return this.stop();
  }

  public send(id: number, message: Buffer): Promise<Buffer> {
    if (this._error !== null) return Promise.reject(new Error(this._error));
    if (message.length > NativeWorker._MAX_PACKET_LENGTH - 4) {
      return Promise.reject(new Error("Native worker packet is too large."));
    }
    if (this._socket === null || this._isClosing || this._socket.destroyed
      || this._socket.writableEnded || this._pending !== null) {
      return Promise.reject(new Error("Native worker connection is unavailable or busy."));
    }
    return new Promise<Buffer>((resolve, reject) => {
      const timer = setTimeout(() => this._fail("Native worker response timed out."), 10000);
      this._pending = { id, resolve, reject, timer };
      this._writePacket(id, message);
    });
  }

  public onMessage(handler: (id: number, message: Buffer) => boolean): void {
    this._messageHandler = handler;
  }

  public onUnexpectedExit(handler: () => void): void {
    this._unexpectedExitHandler = handler;
  }

  public respond(id: number, isSuccessful: boolean, result: Buffer): void {
    if (result.length > NativeWorker._MAX_PACKET_LENGTH - 5) {
      throw new Error("Native worker response is too large.");
    }
    this._writePacket(id, Buffer.concat([Buffer.from([isSuccessful ? 1 : 0]), result]));
  }

  public expectClose(): void {
    this._isClosing = true;
    this._status = "stopping";
  }

  public rejectResponse(message: string): never {
    this._fail(message);
    this._socket?.destroy();
    throw new Error(message);
  }

  public async start(shouldForceUac = false): Promise<NativeWorkerIdentity> {
    if (this._isDisposed) throw new Error("Native worker is closed.");
    if (this._status === "running") {
      if (this._identity === null) throw new Error("Native worker has no process identity.");
      return { ...this._identity };
    }
    if (this._status !== "stopped") throw new Error("Stop the native worker before initializing it again.");
    this._status = "starting";
    this._isClosing = false;
    this._error = null;
    this._exitError = null;
    const token = randomBytes(16).toString("hex");
    const pipePath = `\\\\.\\pipe\\magichat-native-worker-${process.pid}-${token}`;
    const server = createServer();
    this._server = server;
    server.on("error", () => this._fail("Native worker pipe failed."));
    await new Promise<void>((resolve, reject) => {
      const onError = (): void => reject(new Error("Could not open native worker pipe."));
      server.once("error", onError);
      server.listen(pipePath, () => {
        server.off("error", onError);
        resolve();
      });
    });
    const connection = new Promise<void>((resolve, reject) => {
      this._rejectConnection = reject;
      server.on("connection", (socket) => {
        if (this._socket !== null || this._status !== "starting") {
          socket.destroy();
          return;
        }
        this._socket = socket;
        this._buffer = Buffer.alloc(0);
        socket.on("data", (data: Buffer) => {
          if (this._socket === socket) this._receive(data);
        });
        socket.on("error", () => {
          if (this._socket === socket) this._fail("Native worker connection failed.");
        });
        socket.on("end", () => {
          if (this._socket === socket && (!this._isClosing || this._pending !== null)) {
            this._fail("Native worker connection closed.");
          }
        });
        resolve();
      });
    });
    let timer: ReturnType<typeof setTimeout> | null = null;
    try {
      const shouldStartAsUac = shouldForceUac || gUacBrokerService.isRunning();
      const launch = shouldStartAsUac
        ? this._startAsUac(pipePath, token, shouldForceUac)
        : this._startAsNormal(pipePath, token);
      const [worker] = await Promise.all([
        launch.then((worker) => {
          this._processId = worker.processId;
          this._childExited = worker.exited.then(() => {
            if (this._processId !== worker.processId) return;
            const isStopping = this._isClosing || this._status === "stopping";
            this._processId = null;
            if (isStopping) {
              this._status = "stopped";
            } else {
              this._fail("Native worker exited unexpectedly.");
              this._unexpectedExitHandler?.();
            }
          }, (error: unknown) => {
            this._exitError = error instanceof Error ? error : new Error(String(error));
            this._fail("Native worker exit monitoring failed.");
          });
          timer = setTimeout(() => this._fail("Native worker did not connect in time."), 10000);
          return worker;
        }),
        connection,
      ]);
      if (this._error !== null) throw new Error(this._error);
      this._identity = { processId: worker.processId, token, isUac: shouldStartAsUac };
      this._status = "running";
      server.close();
      this._server = null;
      return { ...this._identity };
    } catch (error: unknown) {
      this._fail("Could not start native worker.");
      throw error;
    } finally {
      if (timer !== null) clearTimeout(timer);
      this._rejectConnection = null;
    }
  }

  public async stop(): Promise<void> {
    this._status = "stopping";
    this._isClosing = true;
    this._socket?.end();
    this._server?.close();
    this._server = null;
    let timer: ReturnType<typeof setTimeout> | null = null;
    try {
      await Promise.race([
        this._childExited,
        new Promise<never>((_, reject) => {
          timer = setTimeout(() => {
            this._fail("Native worker did not exit in time.");
            reject(new Error("Native worker did not exit in time."));
          }, 10000);
        }),
      ]);
      if (this._exitError !== null) throw new Error("Native worker exit could not be confirmed.");
    } finally {
      if (timer !== null) clearTimeout(timer);
    }
    this._socket = null;
    this._identity = null;
    this._error = null;
    this._status = "stopped";
  }

  private _startAsUac(pipePath: string, token: string, shouldForceUac: boolean): Promise<StartedNativeWorker> {
    return gUacBrokerService.startNativeWorker(pipePath, token, shouldForceUac);
  }

  private _startAsNormal(pipePath: string, token: string): Promise<StartedNativeWorker> {
    return new Promise((resolve, reject) => {
      const child = spawn(gApplicationPaths.nativeWorkerExecutablePath, [pipePath, token], {
        windowsHide: true,
        stdio: ["ignore", "inherit", "inherit"],
      });
      const exited = new Promise<void>((resolveExit) => child.once("close", () => resolveExit()));
      child.once("error", () => reject(new Error("Could not start native worker.")));
      child.once("spawn", () => {
        if (child.pid === undefined) {
          reject(new Error("Native worker has no process ID."));
          return;
        }
        resolve({ processId: child.pid, exited });
      });
    });
  }

  private _writePacket(id: number, message: Buffer): void {
    if (this._socket === null) throw new Error("Native worker is not connected.");
    const packet = Buffer.alloc(8 + message.length);
    packet.writeUInt32LE(4 + message.length, 0);
    packet.writeUInt32LE(id, 4);
    message.copy(packet, 8);
    this._socket.write(packet, (error) => {
      if (error !== null && error !== undefined) this._fail("Could not send native worker packet.");
    });
  }

  private _receive(data: Buffer): void {
    this._buffer = Buffer.concat([this._buffer, data]);
    while (this._buffer.length >= 4) {
      const length = this._buffer.readUInt32LE(0);
      if (length < 4 || length > NativeWorker._MAX_PACKET_LENGTH) {
        this._fail("Invalid native worker response size.");
        this._socket?.destroy();
        return;
      }
      if (this._buffer.length < length + 4) return;
      const packet = this._buffer.subarray(4, length + 4);
      this._buffer = this._buffer.subarray(length + 4);
      const id = packet.readUInt32LE(0);
      const pending = this._pending;
      if (pending === null || id !== pending.id) {
        if (this._messageHandler !== null && this._messageHandler(id, packet.subarray(4))) continue;
        this._fail("Native worker sent an invalid response.");
        this._socket?.destroy();
        return;
      }
      if (packet.length < 5 || (packet[4] !== 0 && packet[4] !== 1)) {
        this._fail("Native worker sent an invalid response.");
        this._socket?.destroy();
        return;
      }
      clearTimeout(pending.timer);
      this._pending = null;
      if (packet[4] === 0) pending.reject(new Error("Native worker rejected the request."));
      else pending.resolve(packet.subarray(5));
    }
  }

  private _fail(message: string): void {
    this._error = message;
    this._status = "error";
    const pending = this._pending;
    this._pending = null;
    if (pending !== null) {
      clearTimeout(pending.timer);
      pending.reject(new Error(message));
    }
    this._rejectConnection?.(new Error(message));
  }

  private static readonly _MAX_PACKET_LENGTH = 4096;
  private _status: NativeWorkerProcessState["processStatus"] = "stopped";
  private _error: string | null = null;
  private _isDisposed = false;
  private _identity: NativeWorkerIdentity | null = null;
  private _server: Server | null = null;
  private _socket: Socket | null = null;
  private _processId: number | null = null;
  private _exitError: Error | null = null;
  private _childExited: Promise<void> = Promise.resolve();
  private _rejectConnection: ((error: Error) => void) | null = null;
  private _messageHandler: ((id: number, message: Buffer) => boolean) | null = null;
  private _unexpectedExitHandler: (() => void) | null = null;
  private _pending: PendingRequest | null = null;
  private _buffer: Buffer = Buffer.alloc(0);
  private _isClosing = false;
}