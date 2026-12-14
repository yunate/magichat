import { mouseTrailConfigSerializer, type MouseTrailConfig } from "../../../../../common/config/mouseTrail";
import { NativeWorkerFeatureService } from "./nativeWorkerFeatureService";
import { NativeWorkerMessageId } from "./nativeWorkerProtocol";

export class MouseTrailService extends NativeWorkerFeatureService {
  public override isWorkerRequired(): boolean {
    return this._config.isEnabled;
  }

  public shouldForceUac(): boolean {
    return this._config.shouldForceUac;
  }

  public override getConfigRequest(): { id: NativeWorkerMessageId; message: Buffer } {
    return { id: NativeWorkerMessageId.MOUSE_TRAIL_UPDATE_CONFIG, message: this._encodeConfig(this._config) };
  }

  public async applyConfig(config: MouseTrailConfig): Promise<void> {
    const snapshot = structuredClone(config);
    this._config = snapshot;
    await this._onConfigChangeHandler(this);
    if (this._config !== snapshot) return;
    const result = await this._workerService.send(NativeWorkerMessageId.MOUSE_TRAIL_UPDATE_CONFIG, this._encodeConfig(snapshot));
    if (result !== null && result.length !== 0) throw new Error("Invalid mouse trail configuration response.");
  }

  private _encodeConfig(snapshot: MouseTrailConfig): Buffer {
    const { shouldForceUac: _shouldForceUac, ...config } = mouseTrailConfigSerializer.fromValue(snapshot);
    return Buffer.from(JSON.stringify(config), "utf8");
  }

  private _config = mouseTrailConfigSerializer.getDefault();
}