// This RPC contract is closed: only getJson and setJson are allowed. Never add other methods.
// Use the registered config key and its serializer. For partial changes, read the latest JSON
// with getJson, call fromJson, change only the owned fields, then pass the full toJson result
// to setJson. Callers must coordinate concurrent writes because read-modify-write is not atomic.
export interface ConfigServerRpcApi {
  getJson(configKey: string): string;
  setJson(configKey: string, json: string): void;
}