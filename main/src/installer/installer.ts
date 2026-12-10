import { randomUUID } from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import { ApplicationVersion } from "../backend/services/update/applicationVersion";
import { gUacBrokerService } from "../backend/services/uacBroker/uacBrokerService";
import { gApplicationPaths } from "../infra/applicationPaths";

export class Installer {
  public async postInstall(applicationDirectory: string, force = false, shouldWriteVersion = false): Promise<void> {
    if (gApplicationPaths.windowsServiceName !== "magichat") {
      throw new Error("Production installation cannot modify the development service.");
    }
    const markerPath = this._getInstallationMarkerPath(applicationDirectory);
    if (force || !fs.existsSync(markerPath)) {
      await gUacBrokerService.installWindowsService(applicationDirectory);
      await fs.promises.writeFile(markerPath, "");
    }
    if (shouldWriteVersion) await this._writeActiveVersion();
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

  private async _writeActiveVersion(): Promise<void> {
    const version = ApplicationVersion.parse(
      (await fs.promises.readFile(gApplicationPaths.buildVersionPath, "utf8")).trim(),
    );
    const activeVersionPath = path.join(gApplicationPaths.appRoot, "active-version");
    const temporaryPath = path.join(gApplicationPaths.appRoot, `.active-version.${process.pid}.${randomUUID()}.tmp`);
    const file = await fs.promises.open(temporaryPath, "wx");
    try {
      await file.writeFile(version.toString(), "utf8");
      await file.sync();
    } finally {
      await file.close();
    }
    await fs.promises.rename(temporaryPath, activeVersionPath);
  }

  private _getInstallationMarkerPath(applicationDirectory: string): string {
    return path.join(applicationDirectory, ".installer-complete");
  }
}