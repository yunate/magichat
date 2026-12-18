import type { ApplicationPathsOptions } from "../applicationPaths";

export interface BackendServerRpcApi {
  getProcessId(): number;
}

export type BoardToolbarWindow = { toolbarHandle: number; toolbarProcessId: number };

export interface BackendLifecycleServerRpcApi extends BackendServerRpcApi {
  init(options: ApplicationPathsOptions, toolbar: BoardToolbarWindow): Promise<void>;
  getRestartExecutablePath(): Promise<string>;
  shutdown(): Promise<void>;
}