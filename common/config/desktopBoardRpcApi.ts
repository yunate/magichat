export interface DesktopBoardClientRpcApi {
  onNextNumberChange(value: number): Promise<void>;
}

export interface DesktopBoardServerRpcApi {
  getNextNumber(): Promise<number>;
  setNextNumber(value: number): Promise<void>;
  finishCurrentOperation(): Promise<void>;
  undo(): Promise<void>;
  redo(): Promise<void>;
  listFonts(): Promise<string[]>;
}