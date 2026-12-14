import type { ToolDefinition } from "../types";
import DesktopBoardTool from "./DesktopBoardTool.vue";

export const desktopBoardTool: ToolDefinition = {
  id: "desktop-board",
  title: "Desktop Board",
  component: DesktopBoardTool,
  category: "mouse-keyboard",
  order: 19,
};