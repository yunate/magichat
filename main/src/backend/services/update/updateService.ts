import { net } from "electron";
import { execFile } from "node:child_process";
import fs from "node:fs/promises";
import originalFs from "node:original-fs";
import path from "node:path";
import { promisify } from "node:util";
import {
  MAX_UPDATE_CHECK_DELAY_SECONDS,
  MIN_UPDATE_CHECK_DELAY_SECONDS,
  RANDOM_UPDATE_CHECK_DELAY,
  UPDATE_CONFIG_KEY,
  type UpdateCheckDelaySeconds,
} from "../../../../../common/config/update";
import { UpdateState, type UpdateServerRpcApi } from "../../../../../common/update/updateRpcApi";
import { gApplicationPaths } from "../../../infra/applicationPaths";
import { gConfigManager } from "../../infra/configManager";
import { ScopeLogger } from "../../../infra/logger";
import { PathUtil } from "../../../utils/pathUtil";
import { ApplicationVersion } from "./applicationVersion";
import { Downloader } from "./downloader";
import { InstallationMoveMap } from "../../../installer/installationMoveMap";

const execFileAsync = promisify(execFile);
const RELEASE_API_URL = "https://api.github.com/repos/ddmagichat/magichat-release/releases/tags/latest";
const RELEASE_DOWNLOAD_URL_PREFIX = "https://github.com/ddmagichat/magichat-release/releases/download/latest/";
const ASSET_NAME_PATTERN = /^MagicHat(?: Setup |\.Setup\.)(\d+\.\d+\.\d+\.\d+)\.exe$/;
const INSTALLER_ASSET_NAME = "MagicHat.Setup.exe";
const APPLICATION_EXECUTABLE_NAME = "MagicHat.exe";

function resolveUpdateCheckDelayMs(checkDelaySeconds: UpdateCheckDelaySeconds): number {
  const seconds = checkDelaySeconds === RANDOM_UPDATE_CHECK_DELAY
    ? Math.floor(Math.random()
      * (MAX_UPDATE_CHECK_DELAY_SECONDS - MIN_UPDATE_CHECK_DELAY_SECONDS + 1))
      + MIN_UPDATE_CHECK_DELAY_SECONDS
    : checkDelaySeconds;
  return seconds * 1000;
}

type UpdatePlan = {
  downloadUrl: string;
  name: string;
  version: ApplicationVersion;
  downloadPath: string;
  formalDirectory: string;
};

export class UpdateService implements UpdateServerRpcApi {
  public constructor() {
    if (!gApplicationPaths.isPackaged) {
      console.log("[update] Application is not packaged. Skipping update check.");
      return;
    }
    const updateConfig = gConfigManager.get(UPDATE_CONFIG_KEY);
    if (updateConfig.isAutoUpdateEnabled) {
      setTimeout(() => {
        void this.start();
      }, resolveUpdateCheckDelayMs(updateConfig.checkDelaySeconds));
    }
  }

  public get state(): UpdateState {
    return this._state;
  }

  public getState(): UpdateState {
    return this._state;
  }

  public startUpdate(): void {
    void this.start();
  }

  public async getRestartExecutablePath(): Promise<string> {
    if (this._state !== UpdateState.NEED_RESTART) {
      throw new Error("No prepared update is available for restart.");
    }
    try {
      const version = await this._readVersionFile(this._activeVersionPath);
      const executablePath = path.join(this._versionsDirectoryPath, version.toString(), APPLICATION_EXECUTABLE_NAME);
      return executablePath;
    } catch (reason: unknown) {
      const message = reason instanceof Error ? reason.message : String(reason);
      console.error(`[update] Restart preparation failed: ${message}`);
      throw new Error("The updated application could not be prepared for restart.");
    }
  }

  public async start(): Promise<void> {
    if (!gApplicationPaths.isPackaged) return;
    if (
      this._state !== UpdateState.NOT_START && this._state !== UpdateState.CHECKED
    ) return;

    this._state = UpdateState.UPDATING;
    await this._run();
  }

  private async _run(): Promise<void> {
    let nextState = UpdateState.CHECKED;
    try {
      await this._cleanVersions();
      const plan = await this._checkUpdate();
      if (plan === null) {
        return;
      }

      await this._download(plan);
      await this._extract(plan);
      await this._verify(plan);
      nextState = UpdateState.NEED_RESTART;
    } catch (error: unknown) {
      const message = error instanceof Error
        ? `${error.name}: ${error.message}`
        : `Unknown exception: ${String(error)}`;
      console.error(`[update] ${message}`);
    } finally {
      await this._clean();
      this._state = nextState;
    }
  }

  private async _checkUpdate(): Promise<UpdatePlan | null> {
    using scopeLogger = new ScopeLogger("[update] checkUpdate");
    const currentVersion = await this._readVersionFile(gApplicationPaths.buildVersionPath);
    const release: unknown = JSON.parse(await this._fetchRelease());
    if (typeof release !== "object" || release === null || !("assets" in release) || !Array.isArray(release.assets)) {
      throw new Error("GitHub Release assets are invalid.");
    }
    let name: string | null = null;
    let version: ApplicationVersion | null = null;
    for (const candidate of release.assets) {
      const asset: unknown = candidate;
      if (typeof asset !== "object" || asset === null || !("name" in asset) || typeof asset.name !== "string") continue;
      if (asset.name === INSTALLER_ASSET_NAME) {
        const titleMatch = "name" in release && typeof release.name === "string"
          ? /^MagicHat Setup (\d+\.\d+\.\d+\.\d+)$/.exec(release.name)
          : null;
        if (titleMatch === null) {
          throw new Error("GitHub Release title must contain the installer version.");
        }
        name = asset.name;
        version = ApplicationVersion.parse(titleMatch[1]);
        break;
      }
      const match = ASSET_NAME_PATTERN.exec(asset.name);
      if (match !== null && name === null) {
        name = asset.name;
        version = ApplicationVersion.parse(match[1]);
      }
    }
    if (name === null || version === null) {
      console.log("[update] No update is available, the latest release does not match the expected asset pattern.");
      return null;
    }
    if (version.compare(currentVersion) <= 0) {
      console.log("[update] No update is available, the current version is up-to-date.");
      return null;
    }

    const versionText = version.toString();
    return {
      downloadUrl: `${RELEASE_DOWNLOAD_URL_PREFIX}${encodeURIComponent(name)}`,
      name,
      version,
      downloadPath: path.join(
        this._downloadsDirectoryPath,
        name,
      ),
      formalDirectory: path.join(this._versionsDirectoryPath, versionText),
    };
  }

  private async _download(plan: UpdatePlan): Promise<void> {
    using scopeLogger = new ScopeLogger("[update] download");
    await new Downloader().download(plan.downloadUrl, plan.downloadPath);
  }

  private async _extract(plan: UpdatePlan): Promise<void> {
    using scopeLogger = new ScopeLogger("[update] extract");
    const extraction = execFileAsync(plan.downloadPath, ["/S", "--update"], { windowsHide: true });
    extraction.child.stdin?.end();
    await extraction;
  }

  private async _verify(plan: UpdatePlan): Promise<void> {
    using scopeLogger = new ScopeLogger("[update] verify");
    const requiredFiles = [
      APPLICATION_EXECUTABLE_NAME,
      path.join("resources", "app.asar"),
      path.join("resources", "backend", "index.js"),
      path.join("resources", "backend", "node_modules", "node-pty", "lib", "index.js"),
      path.join("resources", "uac-broker", "index.js"),
      path.join("resources", "uac-broker", "node_modules", "node-pty", "lib", "index.js"),
      path.join("native-tools", "cli-helper", "bin", "magichat-cli.exe"),
      path.join("native-tools", "ddwhouses", "bin", "ddwhouses.exe"),
      path.join("native-tools", "js-launcher", "bin", "js-launcher.exe"),
      path.join("native-tools", "windows-service", "bin", "windows-service.exe"),
    ];
    for (const relativePath of requiredFiles) {
      if (!PathUtil.isFile(path.join(plan.formalDirectory, relativePath))) {
        throw new Error(`Extracted update is missing ${relativePath}.`);
      }
    }

    for (const owner of ["backend", "uac-broker"]) {
      const nativeModules = path.join(plan.formalDirectory, "resources", owner, "node_modules", "node-pty");
      if (!PathUtil.isDirectory(nativeModules)) {
        throw new Error(`Extracted update is missing ${owner} native modules.`);
      }
    }

    const moveMap = InstallationMoveMap.parse(await fs.readFile(
      path.join(plan.formalDirectory, InstallationMoveMap.relativePath), "utf16le",
    ));
    if (moveMap.version !== plan.version.toString()) throw new Error("Extracted update version does not match the release.");
    if (moveMap.moves.length !== 3) throw new Error("Extracted update must include all installation file moves.");
    for (const move of moveMap.moves) {
      const source = path.join(plan.formalDirectory, move.source);
      if (move.source === "installer/themes" ? !PathUtil.isDirectory(source) : !PathUtil.isFile(source)) {
        throw new Error(`Extracted update is missing ${move.source}.`);
      }
    }
  }

  private async _clean(): Promise<void> {
    using scopeLogger = new ScopeLogger("[update] clean");
    try {
      await originalFs.promises.rm(
        this._temporaryDirectoryPath,
        { force: true, recursive: true },
      );
    } catch (error: unknown) {
      const message = error instanceof Error
        ? `${error.name}: ${error.message}`
        : `Unknown exception: ${String(error)}`;
      console.error(`[update] ${message}`);
    }
  }

  private async _cleanVersions(): Promise<void> {
    using scopeLogger = new ScopeLogger("[update] cleanVersions");
    try {
      const runningVersionDirectory = path.resolve(path.dirname(gApplicationPaths.getOptions().executablePath)).toLowerCase();
      const versionDirectories = await fs.readdir(this._versionsDirectoryPath);
      await Promise.all(versionDirectories
        .filter((name) => path.resolve(this._versionsDirectoryPath, name)
          .toLowerCase() !== runningVersionDirectory)
        .map((name) => originalFs.promises.rm(
          path.join(this._versionsDirectoryPath, name),
          { force: true, recursive: true },
        )));
    } catch (error: unknown) {
      const message = error instanceof Error
        ? `${error.name}: ${error.message}`
        : `Unknown exception: ${String(error)}`;
      console.warn(`[update] Failed to clean old versions: ${message}`);
      return;
    }
  }

  private async _fetchRelease(): Promise<string> {
    const response = await net.fetch(RELEASE_API_URL, {
      headers: {
        Accept: "application/vnd.github+json",
        "User-Agent": "MagicHat-Updater",
        "X-GitHub-Api-Version": "2022-11-28",
      },
      redirect: "error",
    });
    if (response.status !== 200) {
      throw new Error(`GitHub Release request failed with status ${response.status}.`);
    }
    return response.text();
  }

  private async _readVersionFile(filePath: string): Promise<ApplicationVersion> {
    const content = await fs.readFile(filePath, "utf8");
    const normalized = content.endsWith("\r\n")
      ? content.slice(0, -2)
      : content.endsWith("\n") ? content.slice(0, -1) : content;
    if (normalized.length === 0 || normalized.includes("\r") || normalized.includes("\n")) {
      throw new Error("Version file must contain exactly one version line.");
    }
    return ApplicationVersion.parse(normalized);
  }

  private _state = UpdateState.NOT_START;
  private readonly _activeVersionPath = path.join(gApplicationPaths.appRoot, "active-version");
  private readonly _versionsDirectoryPath = path.join(gApplicationPaths.appRoot, "version");
  private readonly _temporaryDirectoryPath = path.join(gApplicationPaths.appRoot, "tmp", "update");
  private readonly _downloadsDirectoryPath = path.join(this._temporaryDirectoryPath, "downloads");
}

export const gUpdateService = new UpdateService();
