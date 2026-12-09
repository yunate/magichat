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

  public async applyConfig(config: MouseTrailConfig): Promise<void> {
    const snapshot = structuredClone(config);
    this._config = snapshot;
    await this._onConfigChangeHandler(this);
    if (this._config !== snapshot) return;
    const result = await this._workerService.send(NativeWorkerMessageId.MOUSE_TRAIL_UPDATE_CONFIG, this._encodeConfig(snapshot));
    if (result !== null && result.length !== 0) throw new Error("Invalid mouse trail configuration response.");
  }

  private _encodeConfig(snapshot: MouseTrailConfig): Buffer {
    const config = mouseTrailConfigSerializer.fromValue(snapshot);
    const key = Buffer.from(config.triggerKey, "ascii");
    const message = Buffer.alloc(20 + key.length);
    message[0] = Number(config.isEnabled);
    message[1] = config.triggerMode === "always" ? 1 : 0;
    message[2] = Number(config.hasParticles);
    message[3] = key.length;
    message.writeUInt32LE(Number.parseInt(config.color.slice(1), 16), 4);
    message.writeUInt32LE(config.width, 8);
    message.writeUInt32LE(config.duration, 12);
    message.writeUInt32LE(config.opacity, 16);
    key.copy(message, 20);
    return message;
  }

  private _config = mouseTrailConfigSerializer.getDefault();
}