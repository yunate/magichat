import type {
  FileOccupancyClientRpcApi,
  FileOccupancyServerRpcApi,
} from "../../../../common/fileOccupancy";
import type { BridgePeer } from "../../../../vendor/ddts-ws-bridge/src/peer";
import { BridgeRouter, type RemoteObject } from "../../../../vendor/ddts-ws-bridge/src/rpc";

export async function createFileOccupancyServerRpcObject(
  peer: BridgePeer,
  notifier: FileOccupancyClientRpcApi,
): Promise<RemoteObject<FileOccupancyServerRpcApi>> {
  const remoteObject = await BridgeRouter.createRemoteObj<FileOccupancyServerRpcApi>(
    peer,
    "FileOccupancyServerRpcApi",
  );
  await remoteObject.init(BridgeRouter.returnRemoteObj(notifier));
  return remoteObject;
}

export function destroyFileOccupancyServerRpcObject(
  remoteObject: RemoteObject<FileOccupancyServerRpcApi>,
): Promise<boolean> {
  return BridgeRouter.destroyRemoteObj(remoteObject);
}