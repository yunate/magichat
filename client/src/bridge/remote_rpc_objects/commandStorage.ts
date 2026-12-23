import type {
  CommandStorageServerRpcApi,
} from "../../../../common/command";
import type { BridgePeer } from "../../../../vendor/ddts-ws-bridge/src/peer";
import { BridgeRouter, type RemoteObject } from "../../../../vendor/ddts-ws-bridge/src/rpc";

export function createCommandStorageServerRpcObject(
  peer: BridgePeer,
): Promise<RemoteObject<CommandStorageServerRpcApi>> {
  return BridgeRouter.createRemoteObj<CommandStorageServerRpcApi>(
    peer,
    "CommandStorageServerRpcApi",
  );
}

export function disposeCommandClient(
  commandStorage: RemoteObject<CommandStorageServerRpcApi>,
): Promise<void> {
  return commandStorage.dispose();
}