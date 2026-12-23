import type { WindowClientRpcApi } from "../../../../common/window/windowRpcApi";
import type { BridgePeer } from "../../../../vendor/ddts-ws-bridge/src/peer";
import { BridgeRouter, type RemoteObject } from "../../../../vendor/ddts-ws-bridge/src/rpc";

export function createWindowClientRpcObject(
  peer: BridgePeer,
): Promise<RemoteObject<WindowClientRpcApi>> {
  return BridgeRouter.createRemoteObj<WindowClientRpcApi>(
    peer,
    "WindowClientRpcApi",
  );
}