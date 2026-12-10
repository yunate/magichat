export class WindowsServiceProtocol {
  public static encodeRequest(commandLine: string, shouldRunAs: boolean): Buffer {
    if (commandLine.length === 0 || commandLine.includes("\0") || commandLine.length > 32_766) {
      throw new Error("Service command line is invalid.");
    }
    const command = Buffer.from(`${commandLine}\0`, "utf16le");
    const request = Buffer.alloc(12 + command.length);
    request.writeUInt32LE(this._MAGIC, 0);
    request.writeUInt32LE(shouldRunAs ? 1 : 0, 4);
    request.writeUInt32LE(command.length, 8);
    command.copy(request, 12);
    return request;
  }

  public static decodeResponse(response: Buffer): number {
    if (response.length !== this.RESPONSE_LENGTH || response.readUInt32LE(0) !== this._MAGIC) {
      throw new Error("Service launch response is invalid.");
    }
    return response.readUInt32LE(4);
  }

  public static readonly RESPONSE_LENGTH = 8;
  public static readonly ACKNOWLEDGEMENT = 1;
  private static readonly _MAGIC = 0x4c53484d;
}