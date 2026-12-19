export interface BoardToolbarServerRpcApi {
  moveTo(x: number, y: number): void;
}

export interface WindowServerRpcApi {
  rendererReady(): void;
  getApplicationDirectoryPath(): string;
  getLaunchAtLogin(): Promise<boolean | null>;
  setLaunchAtLogin(enabled: boolean): Promise<boolean>;
  openApplicationDirectory(): Promise<void>;
  getLogDirectoryPath(): string;
  openLogDirectory(): Promise<void>;
  openLatestReleasePage(): Promise<void>;
  openIssuesPage(): Promise<void>;
  openDiscussionsPage(): Promise<void>;
  openKoFiPage(): Promise<void>;
  openExternalUrl(url: string): Promise<void>;
  minimize(): void;
  hide(): void;
  show(): void;
  toggleMaximize(): void;
  close(): void;
  restart(): Promise<void>;
}

export interface WindowClientRpcApi {
  requestClose(): void;
}