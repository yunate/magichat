import type { ConfigServerRpcApi } from "../../../../common/config/configRpcApi";
import type { DesktopBoardServerRpcApi } from "../../../../common/config/desktopBoardRpcApi";
import type { TasksServerRpcApi } from "../../../../common/tasks/tasksRpcApi";
import type { TerminalRuntimeServiceApi } from "../../../../common/terminal";
import type { ThemeServerRpcApi } from "../../../../common/theme/themeRpcApi";
import type { UpdateServerRpcApi } from "../../../../common/update/updateRpcApi";
import type { BoardToolbarServerRpcApi, WindowServerRpcApi } from "../../../../common/window/windowRpcApi";
import type { BridgePeer } from "../../../../vendor/ddts-ws-bridge/src/peer";
import { BridgeRouter, type RemoteObject } from "../../../../vendor/ddts-ws-bridge/src/rpc";

export function createConfigServerRpcObject(
  peer: BridgePeer,
): Promise<RemoteObject<ConfigServerRpcApi>> {
  return BridgeRouter.createRemoteObj<ConfigServerRpcApi>(peer, "ConfigServerRpcApi");
}

export function createDesktopBoardServerRpcObject(peer: BridgePeer): Promise<RemoteObject<DesktopBoardServerRpcApi>> {
  return BridgeRouter.createRemoteObj<DesktopBoardServerRpcApi>(peer, "DesktopBoardServerRpcApi");
}

export function createTasksServerRpcObject(
  peer: BridgePeer,
): Promise<RemoteObject<TasksServerRpcApi>> {
  return BridgeRouter.createRemoteObj<TasksServerRpcApi>(peer, "TasksServerRpcApi");
}

export function getTerminalRuntimeService(
  peer: BridgePeer,
): Promise<RemoteObject<TerminalRuntimeServiceApi>> {
  return BridgeRouter.createRemoteObj<TerminalRuntimeServiceApi>(peer, "TerminalRuntimeServiceApi");
}

export function createThemeServerRpcObject(
  peer: BridgePeer,
): Promise<RemoteObject<ThemeServerRpcApi>> {
  return BridgeRouter.createRemoteObj<ThemeServerRpcApi>(peer, "ThemeServerRpcApi");
}

export function createBoardToolbarServerRpcObject(peer: BridgePeer): Promise<RemoteObject<BoardToolbarServerRpcApi>> {
  return BridgeRouter.createRemoteObj<BoardToolbarServerRpcApi>(peer, "BoardToolbarServerRpcApi");
}

export function createWindowServerRpcObject(
  peer: BridgePeer,
): Promise<RemoteObject<WindowServerRpcApi>> {
  return BridgeRouter.createRemoteObj<WindowServerRpcApi>(peer, "WindowServerRpcApi");
}

export function createUpdateServerRpcObject(
  peer: BridgePeer,
): Promise<RemoteObject<UpdateServerRpcApi>> {
  return BridgeRouter.createRemoteObj<UpdateServerRpcApi>(peer, "UpdateServerRpcApi");
}
