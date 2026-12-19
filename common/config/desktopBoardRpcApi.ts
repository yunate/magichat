export interface DesktopBoardServerRpcApi {
  finishCurrentOperation(): Promise<void>;
  listFonts(): Promise<string[]>;
}