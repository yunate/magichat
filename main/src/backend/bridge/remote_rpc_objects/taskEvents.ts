import type { TaskEventsClientRpcApi } from "../../../../../common/tasks/tasksRpcApi";
import type { BridgePeer } from "../../../../../vendor/ddts-ws-bridge/src/peer";
import { BridgeRouter, type RemoteObject } from "../../../../../vendor/ddts-ws-bridge/src/rpc";

export function createTaskEventsClientRpcObject(peer: BridgePeer): Promise<RemoteObject<TaskEventsClientRpcApi>> {
  return BridgeRouter.createRemoteObj<TaskEventsClientRpcApi>(peer, "TaskEventsClientRpcApi");
}