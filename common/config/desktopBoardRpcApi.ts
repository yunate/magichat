export interface DesktopBoardServerRpcApi {
  finishCurrentOperation(): Promise<void>;
  undo(): Promise<void>;
  redo(): Promise<void>;
  listFonts(): Promise<string[]>;
}