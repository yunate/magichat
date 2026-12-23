import { BrowserWindow, MessageChannelMain, screen, type MessagePortMain } from "electron";
import path from "node:path";
import { randomUUID } from "node:crypto";
import { createMessagePortPeer } from "../../../common/ipc_bridge/messagePortPeer";
import { BRIDGE_CONNECT_ACCEPT } from "../../../common/ipc_bridge/messagePortProtocol";
import { BridgeRouter } from "../../../vendor/ddts-ws-bridge/src/rpc";
import { gApplicationPaths } from "../infra/applicationPaths";
import { gBackendProcess } from "../backendProcess";
import { MainWindow } from "./mainWindow";
import { BoardToolbarRpcObject } from "./boardToolbarRpcObject";
import type { Window } from "./window";
import { WindowManager } from "./windowManager";
import { GLOBAL_CONFIG_KEY, globalConfigSerializer } from "../../../common/config/global";

const WM_SHOWWINDOW = 0x0018;

export class WindowFactory {
  public static createBoardToolbar(): BrowserWindow {
    const area = screen.getPrimaryDisplay().workArea;
    const width = 380;
    const collapsedHeight = 48;
    const toolbar = new BrowserWindow({
      width,
      height: collapsedHeight,
      x: area.x + Math.floor((area.width - width) / 2),
      y: area.y + 16,
      frame: false,
      thickFrame: false,
      hasShadow: false,
      show: false,
      focusable: false,
      resizable: false,
      skipTaskbar: true,
      alwaysOnTop: true,
      backgroundColor: "#242424",
      webPreferences: {
        preload: gApplicationPaths.preloadEntryPath,
        sandbox: true,
        contextIsolation: true,
        nodeIntegration: false,
        enablePreferredSizeMode: true,
      },
    });
    const roundCorners = (height: number): void => {
      const radius = 8;
      const shape = [{ x: 0, y: radius, width, height: height - 2 * radius }];
      for (let row = 0; row < radius; ++row) {
        const inset = Math.round(radius - Math.sqrt(radius ** 2 - (radius - row - 0.5) ** 2));
        const strip = { x: inset, y: row, width: width - 2 * inset, height: 1 };
        shape.push(strip, { ...strip, y: height - row - 1 });
      }
      toolbar.setShape(shape);
    };
    roundCorners(collapsedHeight);
    const setHeight = (height: number): void => {
      if (height >= collapsedHeight && height !== toolbar.getContentSize()[1]) {
        toolbar.setContentSize(width, height);
        roundCorners(height);
      }
    };
    let isShown = false;
    toolbar.webContents.on("preferred-size-changed", (_event, size) => {
      if (isShown && !toolbar.isDestroyed()) {
        setHeight(size.height);
      }
    });
    toolbar.webContents.setWindowOpenHandler(() => ({ action: "deny" }));
    toolbar.webContents.on("will-navigate", (event) => event.preventDefault());
    toolbar.hookWindowMessage(WM_SHOWWINDOW, (word) => {
      const shouldShow = word.readUInt32LE() !== 0;
      if (isShown === shouldShow) {
        return;
      }
      isShown = shouldShow;
      setImmediate(() => {
        if (toolbar.isDestroyed() || isShown !== shouldShow) {
          return;
        }
        if (shouldShow) {
          toolbar.showInactive();
          toolbar.moveTop();
        } else {
          toolbar.hide();
          setHeight(collapsedHeight);
        }
      });
    });
    return toolbar;
  }

  public static async loadBoardToolbar(toolbar: BrowserWindow): Promise<void> {
    const connectId = randomUUID();
    await toolbar.loadFile(path.join(gApplicationPaths.clientDistDir, "boardToolbar.html"));
    const { port1, port2 } = new MessageChannelMain();
    const peer = createMessagePortPeer(port1, connectId);
    BoardToolbarRpcObject.attach(peer, toolbar);
    BridgeRouter.getRouter().startDispatchMessage(peer);
    const backendPort = gBackendProcess.createRendererPort(connectId, "toolbar");
    toolbar.webContents.postMessage(BRIDGE_CONNECT_ACCEPT, { type: BRIDGE_CONNECT_ACCEPT, connectId }, [port2, backendPort]);
  }

  public static async createWindow(): Promise<Window> {
    const configRpcObject = await gBackendProcess.getConfigServerRpcObject();
    const config = globalConfigSerializer.fromJson(await configRpcObject.getJson(GLOBAL_CONFIG_KEY));
    const themeRpcObject = await gBackendProcess.getThemeServerRpcObject();
    const theme = await themeRpcObject.resolveTheme(config.theme.name);
    const connectId = randomUUID();
    const { port1, port2 } = new MessageChannelMain();
    const peer = createMessagePortPeer(port1, connectId);
    BridgeRouter.getRouter().startDispatchMessage(peer);
    const window = new MainWindow(peer, config.mainWindow, theme.name);

    WindowManager.getInstance().add(window);
    peer.onDisconnect(() => {
      WindowManager.getInstance().remove(peer);
      console.log(`[main] ${connectId} disconnected`);
    });
    window.browserWindow.webContents.once("did-finish-load", () => {
      const ports: MessagePortMain[] = [port2, gBackendProcess.createRendererPort(connectId)];
      window.browserWindow.webContents.postMessage(
        BRIDGE_CONNECT_ACCEPT,
        { type: BRIDGE_CONNECT_ACCEPT, connectId },
        ports,
      );
    });
    void window.browserWindow.loadFile(gApplicationPaths.rendererEntryPath);
    await window.waitForRendererReady();
    console.log(`[main] ${connectId} connected`);
    return window;
  }
}