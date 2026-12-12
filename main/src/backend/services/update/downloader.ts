import { net } from "electron";
import fs from "node:original-fs";
import path from "node:path";
import { Writable } from "node:stream";

class RangeUnsupportedError extends Error {}

export class Downloader {
  public async download(url: string, targetPath: string): Promise<void> {
    await fs.promises.mkdir(path.dirname(targetPath), { recursive: true });
    await fs.promises.rm(targetPath, { force: true });
    const probe = await this._request(url, { Range: "bytes=0-0" });
    if (probe.status === 200) {
      await this._downloadSingle(probe, targetPath);
      return;
    }
    if (probe.status === 416) {
      await probe.body?.cancel();
      await this._downloadSingle(await this._request(url), targetPath);
      return;
    }
    let size: number;
    try {
      size = this._getRangeSize(probe, 0, 0);
    } finally {
      await probe.body?.cancel();
    }
    const etag = probe.headers.get("etag");
    const validator = etag !== null && !etag.startsWith("W/")
      ? etag : probe.headers.get("last-modified");
    const file = await fs.promises.open(targetPath, "wx");
    try {
      await file.truncate(size);
    } finally {
      await file.close();
    }
    try {
      await this._downloadRanges(url, targetPath, size, validator);
    } catch (error: unknown) {
      if (!(error instanceof RangeUnsupportedError)) throw error;
      await this._downloadSingle(await this._request(url), targetPath);
    }
  }

  private _request(url: string, headers: Record<string, string> = {}, signal?: AbortSignal): Promise<Response> {
    return net.fetch(url, {
      headers: { "User-Agent": "MagicHat-Updater", "Accept-Encoding": "identity", ...headers },
      redirect: "follow",
      signal,
    });
  }

  private async _downloadSingle(response: Response, targetPath: string): Promise<void> {
    if (response.status !== 200) {
      await response.body?.cancel();
      throw new Error(`Download failed with status ${response.status}.`);
    }
    const length = response.headers.get("content-length");
    const expectedSize = length === null ? undefined : Number(length);
    if (expectedSize !== undefined && (!/^\d+$/.test(length ?? "") || !Number.isSafeInteger(expectedSize))) {
      await response.body?.cancel();
      throw new Error("Download content length is invalid.");
    }
    console.log("[downloader] Using 1 download stream.");
    await this._writeResponse(response, targetPath, 0, "w", expectedSize);
  }

  private async _downloadRanges(url: string, targetPath: string, size: number, validator: string | null): Promise<void> {
    const controller = new AbortController();
    const count = Math.min(Downloader._CONCURRENT_DOWNLOADS, size);
    console.log(`[downloader] Using ${count} download streams.`);
    const requests = Array.from({ length: count }, async (_, index) => {
      const start = Math.floor(size * index / count);
      const end = Math.floor(size * (index + 1) / count) - 1;
      let response: Response | undefined;
      try {
        response = await this._request(url, {
          Range: `bytes=${start}-${end}`,
          ...(validator === null ? {} : { "If-Range": validator }),
        }, controller.signal);
        if (response.status === 200 || response.status === 416) {
          throw new RangeUnsupportedError("The server does not support ranged downloads.");
        }
        if (this._getRangeSize(response, start, end) !== size) {
          throw new Error("Download size changed between range requests.");
        }
        await this._writeResponse(response, targetPath, start, "r+", end - start + 1, controller.signal);
      } catch (error: unknown) {
        if (!controller.signal.aborted) controller.abort(error);
        if (response?.body !== null && response?.body !== undefined && !response.body.locked) {
          await response.body.cancel();
        }
        throw error;
      }
    });
    await Promise.allSettled(requests);
    controller.signal.throwIfAborted();
  }

  private _getRangeSize(response: Response, start: number, end: number): number {
    if (response.status !== 206) throw new Error(`Range download failed with status ${response.status}.`);
    const match = /^bytes (\d+)-(\d+)\/(\d+)$/.exec(response.headers.get("content-range") ?? "");
    if (match === null || Number(match[1]) !== start || Number(match[2]) !== end) {
      throw new Error("Download content range is invalid.");
    }
    const size = Number(match[3]);
    if (!Number.isSafeInteger(size) || size <= end) throw new Error("Download size is invalid.");
    const encoding = response.headers.get("content-encoding");
    if (encoding !== null && encoding !== "identity") throw new Error("Range download must not be compressed.");
    return size;
  }

  private async _writeResponse(
    response: Response,
    targetPath: string,
    start: number,
    flags: "w" | "r+",
    expectedSize?: number,
    signal?: AbortSignal,
  ): Promise<void> {
    if (response.body === null) throw new Error("Download has no response body.");
    let receivedSize = 0;
    const counter = new TransformStream<Uint8Array, Uint8Array>({
      transform(chunk, controller) {
        receivedSize += chunk.byteLength;
        if (expectedSize !== undefined && receivedSize > expectedSize) {
          throw new Error("Download contains more bytes than expected.");
        }
        controller.enqueue(chunk);
      },
      flush() {
        if (expectedSize !== undefined && receivedSize !== expectedSize) {
          throw new Error("Download is incomplete.");
        }
      },
    });
    await response.body.pipeThrough(counter).pipeTo(
      Writable.toWeb(fs.createWriteStream(targetPath, { flags, start })),
      { signal },
    );
  }

  private static readonly _CONCURRENT_DOWNLOADS = 8;
}