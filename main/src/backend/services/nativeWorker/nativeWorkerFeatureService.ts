import type { NativeWorkerService } from "./nativeWorkerService";

export abstract class NativeWorkerFeatureService {
  public constructor(
    onConfigChangeHandler: (service: NativeWorkerFeatureService) => Promise<void>,
    workerService: Pick<NativeWorkerService, "send">,
  ) {
    this._onConfigChangeHandler = onConfigChangeHandler;
    this._workerService = workerService;
  }

  public abstract isWorkerRequired(): boolean;

  public onMessage(_id: number, _message: Buffer): boolean {
    return false;
  }

  protected readonly _onConfigChangeHandler: (service: NativeWorkerFeatureService) => Promise<void>;
  protected readonly _workerService: Pick<NativeWorkerService, "send">;
}