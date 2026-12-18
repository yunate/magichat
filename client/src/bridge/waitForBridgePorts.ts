import { BRIDGE_CONNECT_ACCEPT, parseBridgeConnectAccept } from "../../../common/ipc_bridge/messagePortProtocol";

export function waitForBridgePorts(count: 1 | 2): Promise<{ connectId: string; ports: readonly MessagePort[] }> {
  return new Promise((resolve) => {
    const handleMessage = (event: MessageEvent<unknown>): void => {
      if (event.source !== window || event.ports.length !== count || event.data === null
        || typeof event.data !== "object" || !("type" in event.data) || event.data.type !== BRIDGE_CONNECT_ACCEPT) {
        return;
      }
      const { connectId } = parseBridgeConnectAccept(event.data);
      window.removeEventListener("message", handleMessage);
      resolve({ connectId, ports: event.ports });
    };
    window.addEventListener("message", handleMessage);
  });
}