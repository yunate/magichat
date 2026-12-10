import type * as Koffi from "koffi" with { "resolution-mode": "import" };

const koffi: typeof Koffi = require("koffi");

export class ProcessExitMonitor {
  public constructor(processId: number) {
    const processHandle = ProcessExitMonitor._openProcess(0x00100000, 0, processId);
    if (processHandle === null) {
      throw new Error(`Could not open monitored process (${ProcessExitMonitor._getLastError()}).`);
    }
    const cancelEvent = ProcessExitMonitor._createEvent(null, 1, 0, null);
    if (cancelEvent === null) {
      const errorCode = ProcessExitMonitor._getLastError();
      ProcessExitMonitor._closeHandle(processHandle);
      throw new Error(`Could not create process monitor cancellation event (${errorCode}).`);
    }
    this._cancelEvent = cancelEvent;
    this._completion = new Promise<boolean>((resolve, reject) => {
      ProcessExitMonitor._waitForMultipleObjects.async(
        2, [processHandle, cancelEvent], 0, 0xffffffff,
        (error: unknown, result: number) => {
          if (error !== null) reject(error);
          else if (result === 0 || result === 1) resolve(result === 0);
          else reject(new Error(`Process monitor wait failed (${result}).`));
        },
      );
    }).finally(() => {
      this._isCompleted = true;
      ProcessExitMonitor._closeHandle(processHandle);
      ProcessExitMonitor._closeHandle(cancelEvent);
    });
  }

  public waitForExit(): Promise<boolean> {
    return this._completion;
  }

  public async dispose(): Promise<void> {
    if (!this._isCompleted && ProcessExitMonitor._setEvent(this._cancelEvent) === 0) {
      throw new Error(`Could not cancel process monitor (${ProcessExitMonitor._getLastError()}).`);
    }
    await this._completion;
  }

  private static readonly _kernel = koffi.load("kernel32.dll");
  private static readonly _openProcess: (
    accessRights: number, inheritHandle: number, processId: number,
  ) => bigint | null = ProcessExitMonitor._kernel.func(
    "void * __stdcall OpenProcess(uint32_t accessRights, int inheritHandle, uint32_t processId)",
  );
  private static readonly _createEvent: (
    attributes: null, manualReset: number, initialState: number, name: null,
  ) => bigint | null = ProcessExitMonitor._kernel.func(
    "void * __stdcall CreateEventW(void *attributes, int manualReset, int initialState, const char16_t *name)",
  );
  private static readonly _waitForMultipleObjects: Koffi.KoffiFunc<(
    count: number, handles: bigint[], waitAll: number, milliseconds: number,
  ) => number> = ProcessExitMonitor._kernel.func(
    "uint32_t __stdcall WaitForMultipleObjects(uint32_t count, void **handles, int waitAll, uint32_t milliseconds)",
  );
  private static readonly _setEvent: (handle: bigint) => number = ProcessExitMonitor._kernel.func(
    "int __stdcall SetEvent(void *handle)",
  );
  private static readonly _closeHandle: (handle: bigint) => number = ProcessExitMonitor._kernel.func(
    "int __stdcall CloseHandle(void *handle)",
  );
  private static readonly _getLastError: () => number = ProcessExitMonitor._kernel.func(
    "uint32_t __stdcall GetLastError()",
  );

  private readonly _cancelEvent: bigint;
  private readonly _completion: Promise<boolean>;
  private _isCompleted = false;
}