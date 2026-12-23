import type { BackendServerRpcApi } from "../../../../common/backend/backendRpcApi";
import type { BridgePeer } from "../../../../vendor/ddts-ws-bridge/src/peer";
import { BridgeRouter, type RemoteObject } from "../../../../vendor/ddts-ws-bridge/src/rpc";

export function createBackendServerRpcObject(
  peer: BridgePeer,
): Promise<RemoteObject<BackendServerRpcApi>> {
  return BridgeRouter.createRemoteObj<BackendServerRpcApi>(peer, "BackendServerRpcApi");
}