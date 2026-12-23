import type { BrowserWindow } from "electron";
import type { BridgePeer } from "../../../vendor/ddts-ws-bridge/src/peer";
import type { BoardToolbarServerRpcApi } from "../../../common/window/windowRpcApi";

export class BoardToolbarRpcObject implements BoardToolbarServerRpcApi {
  public static attach(peer: BridgePeer, toolbar: BrowserWindow): void {
    this._instances.set(peer, new BoardToolbarRpcObject(toolbar));
    peer.onDisconnect(() => this._instances.delete(peer));
  }

  public static get(peer: BridgePeer): BoardToolbarRpcObject {
    const instance = this._instances.get(peer);
    if (!instance) {
      throw new Error("Not a board toolbar connection");
    }
    return instance;
  }

  public moveTo(x: number, y: number): void {
    if (!Number.isInteger(x) || !Number.isInteger(y)) {
      throw new Error("Invalid toolbar position");
    }
    this._toolbar.setPosition(x, y);
  }

  private constructor(private readonly _toolbar: BrowserWindow) {}

  private static readonly _instances = new WeakMap<BridgePeer, BoardToolbarRpcObject>();
}