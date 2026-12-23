import type { BridgePeer } from "../../../../../../vendor/ddts-ws-bridge/src/peer";
import { BridgeRouter, type RemoteObject } from "../../../../../../vendor/ddts-ws-bridge/src/rpc";
import type { UacBrokerServerRpcApi } from "../../../../../../common/uac/uacBrokerRpcApi";

export function createUacBrokerServerRpcObject(
  peer: BridgePeer,
): Promise<RemoteObject<UacBrokerServerRpcApi>> {
  return BridgeRouter.createRemoteObj<UacBrokerServerRpcApi>(
    peer,
    "UacBrokerServerRpcApi",
  );
}