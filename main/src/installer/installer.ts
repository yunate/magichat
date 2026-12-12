import fs from "node:fs";
import path from "node:path";
import { gUacBrokerService } from "../backend/services/uacBroker/uacBrokerService";
import { gApplicationPaths } from "../infra/applicationPaths";
import { InstallationMoveMap } from "./installationMoveMap";

export class Installer {
  public async postInstall(applicationDirectory: string, force = false): Promise<void> {
    if (gApplicationPaths.windowsServiceName !== "magichat") {
      throw new Error("Production installation cannot modify the development service.");
    }
    const markerPath = this._getInstallationMarkerPath(applicationDirectory);
    if (force || !fs.existsSync(markerPath)) {
      const moveMapPath = path.join(applicationDirectory, InstallationMoveMap.relativePath);
      if (fs.existsSync(moveMapPath)) {
        const moveMap = InstallationMoveMap.parse(await fs.promises.readFile(moveMapPath, "utf16le"));
        const version = (await fs.promises.readFile(gApplicationPaths.buildVersionPath, "utf8")).trim();
        if (moveMap.version !== version) throw new Error("Installation move map version does not match the application.");
        if (moveMap.moves.some((move) => move.source === "installer/themes"
          && path.resolve(move.target).toLowerCase() !== path.resolve(gApplicationPaths.themesDir).toLowerCase())) {
          throw new Error("Installation themes must target the current user's themes directory.");
        }
        const fileService = await gUacBrokerService.getFileService();
        for (const move of moveMap.moves) {
          await fileService.rename(path.join(applicationDirectory, move.source), move.target);
        }
      }
      await gUacBrokerService.installWindowsService(applicationDirectory);
      if (fs.existsSync(moveMapPath)) await fs.promises.unlink(moveMapPath);
      await fs.promises.writeFile(markerPath, "");
    }
  }

  public async preUninstall(): Promise<void> {}

  public async localDebug(projectRoot: string): Promise<void> {
    if (gApplicationPaths.windowsServiceName !== "magichat-debug") {
      throw new Error("Development preparation cannot modify the production service.");
    }

    try {
      await gUacBrokerService.installWindowsService(projectRoot, true);
      console.log("[start] Debug service is ready.");
    } catch (error: unknown) {
      console.error(error instanceof Error ? error.message : String(error));
    }
  }

  private _getInstallationMarkerPath(applicationDirectory: string): string {
    return path.join(applicationDirectory, ".installer-complete");
  }
}