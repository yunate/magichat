import path from "node:path";
import { parse as parseIni } from "ini";
import { ApplicationVersion } from "../backend/services/update/applicationVersion";

type InstallationMove = { source: string; target: string };

export class InstallationMoveMap {
  public static parse(content: string): { version: string; moves: InstallationMove[] } {
    const value: unknown = parseIni(content.trim());
    if (typeof value !== "object" || value === null
      || !("installation" in value) || typeof value.installation !== "object" || value.installation === null
      || !("version" in value.installation) || typeof value.installation.version !== "string"
      || !("moves" in value) || typeof value.moves !== "object" || value.moves === null
      || Array.isArray(value.moves) || !("installer/themes" in value.moves)
      || ![1, 3].includes(Object.keys(value.moves).length)) {
      throw new Error("Invalid installation move map.");
    }
    ApplicationVersion.parse(value.installation.version);
    const moves: InstallationMove[] = [];
    const sources = new Set(["installer/launcher.exe", "installer/uninstall.exe", "installer/themes"]);
    for (const [source, target] of Object.entries(value.moves)) {
      if (!sources.delete(source) || typeof target !== "string"
        || !path.isAbsolute(target) || target.includes("\0")) {
        throw new Error("Invalid installation file move.");
      }
      const expectedName = source === "installer/launcher.exe" ? "launcher.exe"
        : source === "installer/uninstall.exe" ? "Uninstall MagicHat.exe" : null;
      if (expectedName !== null && path.basename(target).toLowerCase() !== expectedName.toLowerCase()) {
        throw new Error("Invalid installation target filename.");
      }
      moves.push({ source, target: path.normalize(target) });
    }
    const installationDirectories = new Set(moves.filter((move) => move.source !== "installer/themes")
      .map((move) => path.resolve(path.dirname(move.target)).toLowerCase()));
    if (moves.length === 3 && installationDirectories.size !== 1) {
      throw new Error("Installation files must share one target directory.");
    }
    return { version: value.installation.version, moves };
  }

  public static readonly relativePath = path.join("installer", "move-map.ini");
}