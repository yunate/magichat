export interface FileServerRpcApi {
  rename(source: string, target: string): Promise<void>;
}