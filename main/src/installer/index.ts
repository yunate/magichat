import "../infra/initializeApplicationPaths";
import { app, dialog } from "electron";
import path from "node:path";
import { gApplicationPaths } from "../infra/applicationPaths";
import { Installer } from "./installer";

class CommandDispatcher {
  public async run(): Promise<void> {
    try {
      await this._run();
    } catch (error: unknown) {
      const message = error instanceof Error ? error.message : String(error);
      console.error(message);
      if (process.argv.includes("--post-install")) {
        dialog.showErrorBox("MagicHat installation failed", message);
      }
      app.exit(1);
      return;
    }
    app.exit(0);
  }

  private async _run(): Promise<void> {
    const installerArguments = process.argv.slice(process.argv.indexOf("--installer") + 1);
    const installer = new Installer();

    const installArgumentIndex = installerArguments.indexOf("--post-install");
    if (installArgumentIndex !== -1) {
      const installArguments = installerArguments.slice(installArgumentIndex + 1);
      if (installArguments.length !== 0) {
        throw new Error("Post-install does not accept additional arguments.");
      }
      await installer.postInstall(
        path.dirname(gApplicationPaths.getOptions().executablePath),
      );
      return;
    }

    const uninstallArgumentIndex = installerArguments.indexOf("--pre-uninstall");
    if (uninstallArgumentIndex !== -1) {
      const uninstallArguments = installerArguments.slice(uninstallArgumentIndex + 1);
      if (uninstallArguments.length !== 0) throw new Error("Pre-uninstall does not accept additional arguments.");
      await installer.preUninstall();
      return;
    }

    // local-debug command
    const localDebugArgumentIndex = installerArguments.indexOf("--local-debug");
    if (localDebugArgumentIndex !== -1) {
      const localDebugArguments = installerArguments.slice(localDebugArgumentIndex + 1);
      const [projectRoot] = localDebugArguments;
      if (localDebugArguments.length !== 1
        || typeof projectRoot !== "string" || projectRoot.includes("\0") || !path.isAbsolute(projectRoot)) {
        throw new Error("Expected an absolute workspace path.");
      }
      await installer.localDebug(projectRoot);
      return;
    }
    throw new Error("Expected --post-install, --pre-uninstall or --local-debug.");
  }

}

void new CommandDispatcher().run();