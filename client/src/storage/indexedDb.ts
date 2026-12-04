import { gMessageStore } from "../messages/messageStore";

export type IndexedDbReadResult =
  | Readonly<{ ok: true; value: unknown }>
  | Readonly<{ ok: false }>;

export class IndexedDbStorage {
  public async tryRead(key: string): Promise<IndexedDbReadResult> {
    try {
      const database = await this._open();
      const value = await new Promise<unknown>((resolve, reject) => {
        const transaction = database.transaction("values", "readonly");
        const request = transaction.objectStore("values").get(key);
        let result: unknown;
        request.onsuccess = () => { result = request.result; };
        transaction.oncomplete = () => resolve(result);
        transaction.onabort = () => reject(transaction.error ?? new Error("Read was aborted."));
        transaction.onerror = () => reject(transaction.error ?? new Error("Read failed."));
      });
      return { ok: true, value };
    } catch (error: unknown) {
      this._reportError("read", error);
      return { ok: false };
    }
  }

  public async tryWrite(key: string, value: unknown): Promise<boolean> {
    try {
      const database = await this._open();
      await new Promise<void>((resolve, reject) => {
        const transaction = database.transaction("values", "readwrite");
        transaction.objectStore("values").put(value, key);
        transaction.oncomplete = () => resolve();
        transaction.onabort = () => reject(transaction.error ?? new Error("Write was aborted."));
        transaction.onerror = () => reject(transaction.error ?? new Error("Write failed."));
      });
      return true;
    } catch (error: unknown) {
      this._reportError("write", error);
      return false;
    }
  }

  private _open(): Promise<IDBDatabase> {
    if (this._database !== null) return Promise.resolve(this._database);
    if (this._opening !== null) return this._opening;
    const request = indexedDB.open("magichat-local-state", 1);
    this._opening = new Promise<IDBDatabase>((resolve, reject) => {
      let hasFailed = false;
      request.onupgradeneeded = () => request.result.createObjectStore("values");
      request.onblocked = () => {
        hasFailed = true;
        this._opening = null;
        reject(new Error("Browser storage is blocked by another open connection."));
      };
      request.onerror = () => {
        hasFailed = true;
        this._opening = null;
        reject(request.error ?? new Error("Browser storage could not be opened."));
      };
      request.onsuccess = () => {
        const database = request.result;
        if (hasFailed) {
          database.close();
          return;
        }
        this._database = database;
        this._opening = null;
        database.onversionchange = () => {
          database.close();
          if (this._database === database) this._database = null;
        };
        database.onclose = () => {
          if (this._database === database) this._database = null;
        };
        resolve(database);
      };
    });
    return this._opening;
  }

  private _reportError(operation: "read" | "write", error: unknown): void {
    const detail = error instanceof Error ? error.message : String(error);
    const message = `Browser storage ${operation} failed: ${detail}`;
    console.error(message);
    gMessageStore.pushMessage("error", message);
  }

  private _database: IDBDatabase | null = null;
  private _opening: Promise<IDBDatabase> | null = null;
}

export const gIndexedDbStorage = new IndexedDbStorage();
