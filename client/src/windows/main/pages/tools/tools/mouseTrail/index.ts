import type { ToolDefinition } from "../types";
import MouseTrailTool from "./MouseTrailTool.vue";

export const mouseTrailTool: ToolDefinition = {
  id: "mouse-trail",
  title: "Mouse Trail",
  component: MouseTrailTool,
  category: "mouse-keyboard",
  order: 18,
};