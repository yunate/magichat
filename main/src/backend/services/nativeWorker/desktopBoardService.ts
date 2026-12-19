import type { BoardToolbarWindow } from "../../../../../common/backend/backendRpcApi";
import type { DesktopBoardServerRpcApi } from "../../../../../common/config/desktopBoardRpcApi";
import { desktopBoardConfigSerializer, type DesktopBoardConfig } from "../../../../../common/config/desktopBoard";
import { NativeWorkerFeatureService } from "./nativeWorkerFeatureService";
import { NativeWorkerMessageId } from "./nativeWorkerProtocol";

export class DesktopBoardService extends NativeWorkerFeatureService implements DesktopBoardServerRpcApi {
  public finishCurrentOperation(): Promise<void> {
    return this._sendCommand(NativeWorkerMessageId.DESKTOP_BOARD_FINISH_CURRENT_OPERATION);
  }

  public undo(): Promise<void> {
    return this._sendCommand(NativeWorkerMessageId.DESKTOP_BOARD_UNDO);
  }

  public redo(): Promise<void> {
    return this._sendCommand(NativeWorkerMessageId.DESKTOP_BOARD_REDO);
  }

  public async listFonts(): Promise<string[]> {
    const chunks: Buffer[] = [];
    let offset = 0;
    while (true) {
      const request = Buffer.alloc(4);
      request.writeUInt32LE(offset);
      const page = await this._workerService.send(NativeWorkerMessageId.DESKTOP_BOARD_LIST_FONTS, request);
      if (!page || page.length < 3 || page.length % 2 !== 1 || (page[0] !== 0 && page[0] !== 1)) {
        throw new Error("Invalid desktop board font page.");
      }
      chunks.push(page.subarray(1));
      offset += page.length - 1;
      if (page[0] === 0) {
        break;
      }
    }
    const result = Buffer.concat(chunks, offset);
    if (result.length < 4 || result.readUInt16LE(result.length - 2) !== 0) {
      throw new Error("Invalid desktop board font list.");
    }
    return result.toString("utf16le", 0, result.length - 2).split("\0");
  }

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

  private async _sendCommand(id: NativeWorkerMessageId): Promise<void> {
    const result = await this._workerService.send(id, Buffer.alloc(0));
    if (result !== null && result.length !== 0) {
      throw new Error("Invalid desktop board command response.");
    }
  }

  private _config: DesktopBoardConfig | null = null;
  private _toolbar: BoardToolbarWindow | null = null;
}