import net from "node:net";
import { WindowsServiceProtocol } from "../../../../../common/windowsService/windowsServiceProtocol";
import { gApplicationPaths } from "../../../infra/applicationPaths";

export class WindowsServiceLaunchError extends Error {
  public constructor(message: string, public readonly canFallback: boolean) {
    super(message);
    this.name = "WindowsServiceLaunchError";
  }
}

export class WindowsServiceClient {
  public async launch(commandLine: string, shouldRunAs: boolean, signal: AbortSignal): Promise<void> {
    signal.throwIfAborted();
    const request = WindowsServiceProtocol.encodeRequest(commandLine, shouldRunAs);
    return new Promise((resolve, reject) => {
      const socket = net.createConnection(gApplicationPaths.windowsServicePipePath);
      let hasSentRequest = false;
      let hasSettled = false;
      let response = Buffer.alloc(0);
      const finish = (error?: Error, hasResponse = false): void => {
        if (hasSettled) return;
        hasSettled = true;
        signal.removeEventListener("abort", onAbort);
        socket.setTimeout(0);
        if (hasResponse) socket.end(Buffer.from([WindowsServiceProtocol.ACKNOWLEDGEMENT]));
        else socket.destroy();
        if (error === undefined) resolve();
        else reject(error);
      };
      const onAbort = (): void => finish(new WindowsServiceLaunchError("Service launch was canceled.", false));
      signal.addEventListener("abort", onAbort, { once: true });
      socket.setTimeout(20_000, () => finish(new WindowsServiceLaunchError(
        "Service launch timed out; its result may be unknown.", !hasSentRequest,
      )));
      socket.once("connect", () => {
        if (hasSettled) return;
        hasSentRequest = true;
        socket.write(request);
      });
      socket.on("data", (chunk: Buffer) => {
        if (hasSettled) return;
        if (response.length + chunk.length > WindowsServiceProtocol.RESPONSE_LENGTH) {
          finish(new WindowsServiceLaunchError("Service returned an oversized response; launch result is unknown.", false));
          return;
        }
        response = Buffer.concat([response, chunk]);
        if (response.length !== WindowsServiceProtocol.RESPONSE_LENGTH) return;
        let errorCode: number;
        try {
          errorCode = WindowsServiceProtocol.decodeResponse(response);
        } catch (error) {
          finish(new WindowsServiceLaunchError(error instanceof Error ? error.message : String(error), false));
          return;
        }
        finish(errorCode === 0 ? undefined : new WindowsServiceLaunchError(
          `Service could not create the process (Windows error ${errorCode}).`, true,
        ), true);
      });
      socket.once("error", (error) => finish(new WindowsServiceLaunchError(
        `Service connection failed: ${error.message}`, !hasSentRequest,
      )));
      socket.once("close", () => finish(new WindowsServiceLaunchError(
        "Service connection closed before a launch result was received.", !hasSentRequest,
      )));
      if (signal.aborted) onAbort();
    });
  }
}