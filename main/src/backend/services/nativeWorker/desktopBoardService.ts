import type { BoardToolbarWindow } from "../../../../../common/backend/backendRpcApi";
import { desktopBoardConfigSerializer, type DesktopBoardConfig } from "../../../../../common/config/desktopBoard";
import { NativeWorkerFeatureService } from "./nativeWorkerFeatureService";
import { NativeWorkerMessageId } from "./nativeWorkerProtocol";

export class DesktopBoardService extends NativeWorkerFeatureService {
  public setToolbar({ toolbarHandle, toolbarProcessId }: BoardToolbarWindow): void {
    for (const value of [toolbarHandle, toolbarProcessId]) {
      if (!Number.isInteger(value) || value <= 0 || value > 0xffffffff) {
        throw new Error("Invalid board toolbar window identity.");
      }
    }
    this._toolbar = { toolbarHandle, toolbarProcessId };
  }

  public override isWorkerRequired(): boolean {
    return this._config !== null;
  }

  public override getConfigRequest(): { id: NativeWorkerMessageId; message: Buffer } | null {
    if (this._config === null) return null;
    const message = Buffer.from(JSON.stringify({ ...this._config, ...this._toolbar }), "utf8");
    return { id: NativeWorkerMessageId.DESKTOP_BOARD_UPDATE_CONFIG, message };
  }

  public async applyConfig(config: DesktopBoardConfig): Promise<void> {
    const snapshot = structuredClone(desktopBoardConfigSerializer.fromValue(config));
    this._config = snapshot;
    await this._onConfigChangeHandler(this);
    if (this._config !== snapshot) return;
    const request = this.getConfigRequest();
    if (request === null) throw new Error("Desktop board configuration is not available.");
    const result = await this._workerService.send(request.id, request.message);
    if (result !== null && result.length !== 0) throw new Error("Invalid desktop board configuration response.");
  }

  private _config: DesktopBoardConfig | null = null;
  private _toolbar: BoardToolbarWindow | null = null;
}