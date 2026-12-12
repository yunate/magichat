import type { ApplicationPathsOptions } from "../applicationPaths";
import type { FileServerRpcApi } from "../file/fileRpcApi";
import type { TerminalRuntimeServiceApi } from "../terminal";

export type UacBrokerReadyInfo = Readonly<{
  processId: number;
  token: string;
}>;

export interface NativeWorkerEventsClientRpcApi {
  onExit(processId: number): void;
}

export interface UacBrokerServerRpcApi {
  getReadyInfo(): UacBrokerReadyInfo;
  init(options: ApplicationPathsOptions): void;
  setTerminalInitialPath(initialPath: string): void;
  getUacTerminalRuntimeService(): TerminalRuntimeServiceApi;
  getFileService(): FileServerRpcApi;
  startNativeWorker(pipePath: string, token: string, events: NativeWorkerEventsClientRpcApi): Promise<number>;
  installWindowsService(applicationDirectory: string, allowEveryoneToController?: boolean): Promise<void>;
  startWindowsService(): Promise<void>;
  stopWindowsService(): Promise<void>;
  uninstallWindowsService(): Promise<void>;
  shutdown(): Promise<void>;
}