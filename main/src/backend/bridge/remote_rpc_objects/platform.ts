import type { PlatformServerRpcApi } from "../../../../../common/platform/platformRpcApi";
import type { BridgePeer } from "../../../../../vendor/ddts-ws-bridge/src/peer";
import { BridgeRouter, type RemoteObject } from "../../../../../vendor/ddts-ws-bridge/src/rpc";

export function createPlatformServerRpcObject(
  peer: BridgePeer,
): Promise<RemoteObject<PlatformServerRpcApi>> {
  return BridgeRouter.createRemoteObj<PlatformServerRpcApi>(peer, "PlatformServerRpcApi");
}