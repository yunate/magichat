import fs from "node:fs";
import path from "node:path";
import type { FileServerRpcApi } from "../../../common/file/fileRpcApi";

export class FileService implements FileServerRpcApi {
  public async rename(source: string, target: string): Promise<void> {
    for (const filePath of [source, target]) {
      if (typeof filePath !== "string" || !path.isAbsolute(filePath) || filePath.includes("\0")) {
        throw new Error("File paths must be absolute and contain no null characters.");
      }
    }
    if (path.resolve(source).toLowerCase() === path.resolve(target).toLowerCase()) {
      throw new Error("Source and target must be different paths.");
    }
    const entry = await fs.promises.lstat(source);
    if (!entry.isFile() && !entry.isDirectory()) {
      throw new Error("The rename source must be a regular file or directory.");
    }
    await fs.promises.mkdir(path.dirname(target), { recursive: true });
    await fs.promises.cp(source, target, { recursive: true, force: true });
    await fs.promises.rm(source, { recursive: true });
  }
}