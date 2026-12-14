import type { NativeWorkerService } from "./nativeWorkerService";
import type { NativeWorkerMessageId } from "./nativeWorkerProtocol";

export abstract class NativeWorkerFeatureService {
  public constructor(
    onConfigChangeHandler: (service: NativeWorkerFeatureService) => Promise<void>,
    workerService: Pick<NativeWorkerService, "send">,
  ) {
    this._onConfigChangeHandler = onConfigChangeHandler;
    this._workerService = workerService;
  }

  public abstract isWorkerRequired(): boolean;

  public abstract getConfigRequest(): { id: NativeWorkerMessageId; message: Buffer } | null;

  public onMessage(_id: number, _message: Buffer): boolean {
    return false;
  }

  protected readonly _onConfigChangeHandler: (service: NativeWorkerFeatureService) => Promise<void>;
  protected readonly _workerService: Pick<NativeWorkerService, "send">;
}