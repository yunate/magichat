<script setup lang="ts">
import { computed, h, onUnmounted, ref } from "vue";
import {
  Bold, Check, ChevronDown, Circle, Dot, GripVertical, Italic, Minus, MoveHorizontal,
  MoveRight, PaintBucket, Pencil, Plus, Redo2, RotateCcw, Square, Type, Underline, Undo2, X,
} from "@lucide/vue";
import { ChromePicker } from "vue-color";
import "vue-color/style.css";
import {
  BoardOperationType,
  DESKTOP_BOARD_CONFIG_KEY,
  desktopBoardConfigSerializer,
  type ArrowStyle,
  type BoardButton,
  type DesktopBoardConfig,
  type NumberConfig,
  type RectangleShape,
  type TextConfig,
} from "../../../../common/config/desktopBoard";
import type { DesktopBoardClientRpcApi } from "../../../../common/config/desktopBoardRpcApi";
import { createBoardToolbarServerRpcObject, createConfigServerRpcObject, createDesktopBoardServerRpcObject } from "../../bridge/remote_rpc_objects/remoteServerRpcObjects";
import { createMessagePortPeer } from "../../../../common/ipc_bridge/messagePortPeer";
import { BridgeRouter } from "../../../../vendor/ddts-ws-bridge/src/rpc";
import { waitForBridgePorts } from "../../bridge/waitForBridgePorts";

const shapes = [
  { value: "rectangle", label: "方框", icon: Square },
  { value: "circle", label: "圆形", icon: Circle },
  { value: "ellipse", label: "椭圆", icon: Circle },
] as const;
function TaperedArrow({ size }: { size: number }) {
  return h("svg", { class: "tapered-arrow", width: size, height: size, viewBox: "0 0 24 24", fill: "currentColor", "aria-hidden": true }, [
    h("path", { d: "M1 11.5 15 9.5 15 6 23 12 15 18 15 14.5 1 12.5Z" }),
  ]);
}

const arrowStyles = [
  { value: "line", label: "直线", icon: Minus },
  { value: "solid", label: "实心箭头", icon: TaperedArrow },
  { value: "open", label: "开放箭头", icon: MoveRight },
  { value: "double", label: "双向箭头", icon: MoveHorizontal },
] as const;
const tools = [
  { type: BoardOperationType.PENCIL, label: "铅笔", icon: Pencil },
  { type: BoardOperationType.RECTANGLE, label: "方框", icon: Square },
  { type: BoardOperationType.TEXT, label: "文字", icon: Type },
  { type: BoardOperationType.ARROW, label: "箭头", icon: TaperedArrow },
  { type: BoardOperationType.NUMBER, label: "序号", icon: Circle },
] as const;
const textModes = [
  { key: "bold", label: "粗体", icon: Bold },
  { key: "italic", label: "斜体", icon: Italic },
  { key: "underline", label: "下划线", icon: Underline },
] as const;
const fonts = ref<string[]>([]);
const isFontListOpen = ref(false);
const draftSize = ref<number>();
const nextNumber = ref(1);
const numberListOpen = ref(false);
const digitColor = ref(false);
let numberRevision = 0;
const selected = ref<DesktopBoardConfig>();
const currentShape = computed(() => selected.value?.rectangle.shape ?? "rectangle");
const expandedType = ref<BoardOperationType>();
const draft = ref("");
const draftWidth = ref<number>();
const draftOpacity = ref<number>();
const rgb = computed(() => [1, 3, 5].map((start) => parseInt(draft.value.slice(start, start + 2), 16)));
const colors = [
  "#161616", "#767676", "#ef4444", "#ff8a23", "#facc15", "#22c55e", "#06b6d4", "#3485ff", "#9954ed", "#ff6b8e",
  "#ffffff", "#c4c4c4", "#ffaba5", "#ffd1a3", "#fff5a0", "#a3efad", "#9aebf4", "#a4caff", "#d6b5ff", "#ffc4df",
];
const activeTool = computed(() => tools.find((tool) => tool.type === expandedType.value));
const stroke = computed(() => {
  if (expandedType.value === BoardOperationType.NUMBER && digitColor.value && selected.value) {
    return { color: selected.value.number.textColor, opacity: selected.value.number.opacity };
  }
  return activeTool.value && selected.value?.[activeTool.value.type];
});
const saving = ref(false);
const errorText = ref("");

async function connect() {
  const { ports: [port, backendPort], connectId } = await waitForBridgePorts(2);
  if (!port || !backendPort) {
    throw new Error("Missing toolbar bridge port");
  }
  const peer = createMessagePortPeer(port, connectId);
  const backend = createMessagePortPeer(backendPort, connectId);
  const client: DesktopBoardClientRpcApi = {
    async onNextNumberChange(value) {
      ++numberRevision;
      nextNumber.value = value;
    },
  };
  BridgeRouter.getRouter().registerRemoteObj("DesktopBoardClientRpcApi", () => client);
  BridgeRouter.getRouter().startDispatchMessage(peer);
  BridgeRouter.getRouter().startDispatchMessage(backend);
  const [toolbar, config, board] = await Promise.all([
    createBoardToolbarServerRpcObject(peer), createConfigServerRpcObject(backend), createDesktopBoardServerRpcObject(backend),
  ]);
  return { toolbar, config, board };
}

const server = connect();
let dragOffset: { x: number; y: number } | undefined;

function startDrag(event: PointerEvent): void {
  if (event.button !== 0 || !(event.currentTarget instanceof HTMLElement)) {
    return;
  }
  event.currentTarget.setPointerCapture(event.pointerId);
  dragOffset = { x: event.screenX - window.screenX, y: event.screenY - window.screenY };
}

async function moveToolbar(event: PointerEvent): Promise<void> {
  if (!dragOffset || !(event.buttons & 1)) {
    return;
  }
  const x = Math.round(event.screenX - dragOffset.x);
  const y = Math.round(event.screenY - dragOffset.y);
  await (await server).toolbar.moveTo(x, y);
}

async function loadConfig(): Promise<void> {
  try {
    const json = await (await server).config.getJson(DESKTOP_BOARD_CONFIG_KEY);
    if (!saving.value) {
      selected.value = desktopBoardConfigSerializer.fromJson(json);
      errorText.value = "";
      if (!document.hidden) {
        const revision = numberRevision;
        const value = await (await server).board.getNextNumber();
        if (revision === numberRevision) {
          nextNumber.value = value;
        }
      }
    }
  } catch (error: unknown) {
    errorText.value = "读取失败";
    console.error(error);
  }
}

function onVisibilityChange(): void {
  if (document.hidden) {
    numberListOpen.value = false;
    digitColor.value = false;
    isFontListOpen.value = false;
    draftSize.value = undefined;
    draftWidth.value = undefined;
    draftOpacity.value = undefined;
    dragOffset = undefined;
    expandedType.value = undefined;
    draft.value = "";
  } else {
    void loadConfig();
  }
}

void loadConfig();
document.addEventListener("visibilitychange", onVisibilityChange);
onUnmounted(() => document.removeEventListener("visibilitychange", onVisibilityChange));

async function applyHistory(action: "undo" | "redo"): Promise<void> {
  try {
    const { board } = await server;
    await board[action]();
    errorText.value = "";
  } catch (error: unknown) {
    errorText.value = action === "undo" ? "撤销失败" : "重做失败";
    console.error(error);
  }
}

async function selectTool(button: BoardButton, type: BoardOperationType): Promise<void> {
  numberListOpen.value = false;
  digitColor.value = false;
  isFontListOpen.value = false;
  draftSize.value = undefined;
  draft.value = "";
  draftWidth.value = undefined;
  draftOpacity.value = undefined;
  expandedType.value = expandedType.value === type ? undefined : type;
  if (type !== BoardOperationType.TEXT || selected.value?.[button] !== type) {
    await saveOperation({ button, type });
  }
}

async function toggleFonts(): Promise<void> {
  if (!fonts.value.length) {
    try {
      fonts.value = await (await server).board.listFonts();
    } catch (error) {
      errorText.value = "读取字体失败";
      console.error(error);
      return;
    }
  }
  isFontListOpen.value = !isFontListOpen.value;
  draft.value = "";
}

function updateRange(event: Event, field: "width" | "opacity" | "fontSize"): void {
  if (!(event.target instanceof HTMLInputElement)) {
    return;
  }
  if (field === "width") {
    draftWidth.value = event.target.valueAsNumber;
  } else if (field === "fontSize") {
    draftSize.value = event.target.valueAsNumber;
  } else {
    draftOpacity.value = event.target.valueAsNumber;
  }
}

async function setNextNumber(value: number): Promise<void> {
  saving.value = true;
  numberListOpen.value = false;
  try {
    const revision = ++numberRevision;
    await (await server).board.setNextNumber(value);
    if (revision === numberRevision) {
      nextNumber.value = value;
    }
    errorText.value = "";
  } catch (error) {
    errorText.value = "设置序号失败";
    console.error(error);
  } finally {
    saving.value = false;
  }
}

function saveColor(type: BoardOperationType, color: string): Promise<void> {
  if (type === BoardOperationType.NUMBER && digitColor.value) {
    return saveOperation({ number: { textColor: color } });
  }
  return saveOperation({ type, color });
}

type ToolChange = { button: BoardButton; type: BoardOperationType } | { type: BoardOperationType; color: string }
  | { number: Partial<NumberConfig> }
  | { shape: RectangleShape } | { filled: boolean } | { arrowStyle: ArrowStyle }
  | { type: BoardOperationType.PENCIL | BoardOperationType.RECTANGLE | BoardOperationType.ARROW; width: number }
  | { type: BoardOperationType; opacity: number } | { text: Partial<TextConfig> };

async function saveOperation(change: ToolChange): Promise<void> {
  if (!selected.value || saving.value) {
    return;
  }
  saving.value = true;
  try {
    const { board, config: rpc } = await server;
    if ("button" in change && change.type !== BoardOperationType.TEXT) {
      await board.finishCurrentOperation();
      if (selected.value[change.button] === change.type) {
        errorText.value = "";
        return;
      }
    }
    await navigator.locks.request(DESKTOP_BOARD_CONFIG_KEY, async () => {
      const config = desktopBoardConfigSerializer.fromJson(await rpc.getJson(DESKTOP_BOARD_CONFIG_KEY));
      if ("button" in change) {
        config[change.button] = change.type;
      } else if ("text" in change) {
        Object.assign(config.text, change.text);
      } else if ("number" in change) {
        Object.assign(config.number, change.number);
      } else if ("shape" in change) {
        config.rectangle.shape = change.shape;
      } else if ("arrowStyle" in change) {
        config.arrow.style = change.arrowStyle;
      } else if ("filled" in change) {
        config.rectangle.filled = change.filled;
      } else if ("width" in change) {
        config[change.type].width = change.width;
      } else if ("opacity" in change) {
        config[change.type].opacity = change.opacity;
      } else {
        config[change.type].color = change.color;
      }
      await rpc.setJson(DESKTOP_BOARD_CONFIG_KEY, desktopBoardConfigSerializer.toJson(config));
      selected.value = config;
      draftSize.value = undefined;
      draftWidth.value = undefined;
      draftOpacity.value = undefined;
      if ("color" in change || ("number" in change && change.number.textColor)) {
        draft.value = "";
      }
    });
    errorText.value = "";
  } catch (error) {
    errorText.value = "保存失败";
    console.error(error);
  } finally {
    saving.value = false;
  }
}
</script>

<template>
  <div class="toolbar" @contextmenu.prevent>
  <div class="tools" role="group" aria-label="画板工具">
    <button
      v-for="tool in tools"
      :key="tool.type"
      type="button"
      :title="tool.label"
      :aria-label="tool.label"
      :aria-expanded="expandedType === tool.type"
      :disabled="!selected || saving"
      :class="{ left: selected?.left === tool.type, right: selected?.right === tool.type }"
      @click="selectTool('left', tool.type)"
      @contextmenu.prevent="selectTool('right', tool.type)"
    >
      <Circle v-if="tool.type === BoardOperationType.RECTANGLE && currentShape !== 'rectangle'"
        :class="currentShape" :size="20" aria-hidden="true" />
      <span v-else-if="tool.type === BoardOperationType.NUMBER" class="number-icon" aria-hidden="true">{{ nextNumber }}</span>
      <component v-else :is="tool.icon" :size="20" aria-hidden="true" />
    </button>
    <span class="divider" aria-hidden="true"></span>
    <button type="button" title="撤销" aria-label="撤销" :disabled="!selected || saving" @click="applyHistory('undo')">
      <Undo2 :size="20" aria-hidden="true" />
    </button>
    <button type="button" title="重做" aria-label="重做" :disabled="!selected || saving" @click="applyHistory('redo')">
      <Redo2 :size="20" aria-hidden="true" />
    </button>
    <div class="drag-area" title="移动工具栏" @pointerdown="startDrag" @pointermove="moveToolbar"
      @lostpointercapture="dragOffset = undefined">
      <GripVertical :size="18" aria-hidden="true" />
    </div>
  </div>
  <div v-if="activeTool && stroke && selected" class="settings" role="group" :aria-label="`${activeTool.label}设置`">
    <div v-if="activeTool.type === BoardOperationType.RECTANGLE" class="modes" role="group" aria-label="方框样式">
      <button type="button" title="点（仅边框）" aria-label="点（仅边框）" :aria-pressed="!selected.rectangle.filled"
        :disabled="saving" @click="saveOperation({ filled: false })"><Dot :size="24" /></button>
      <button type="button" title="填充" aria-label="填充" :aria-pressed="!!selected.rectangle.filled"
        :disabled="saving" @click="saveOperation({ filled: true })"><PaintBucket :size="18" /></button>
    </div>
    <div v-else-if="activeTool.type === BoardOperationType.ARROW" class="modes arrow-styles" role="group" aria-label="箭头样式">
      <button v-for="style in arrowStyles" :key="style.value" type="button" :title="style.label" :aria-label="style.label"
        :aria-pressed="selected.arrow.style === style.value" :disabled="saving" @click="saveOperation({ arrowStyle: style.value })">
        <component :is="style.icon" :size="18" aria-hidden="true" />
      </button>
    </div>
    <label v-else-if="activeTool.type === BoardOperationType.PENCIL" class="pencil-width" title="铅笔粗细">
      <input type="range" min="1" max="24" step="1" aria-label="铅笔粗细" :disabled="saving"
        :value="draftWidth ?? selected.pencil.width" @input="updateRange($event, 'width')"
        @change="draftWidth !== undefined && saveOperation({ type: BoardOperationType.PENCIL, width: draftWidth })" />
      <output>{{ draftWidth ?? selected.pencil.width }}px</output>
    </label>
    <div v-else-if="activeTool.type === BoardOperationType.NUMBER" class="modes" role="group" aria-label="序号颜色">
      <button type="button" title="圆形填充色" aria-label="圆形填充色" :aria-pressed="!digitColor" :disabled="saving"
        @click="digitColor = false; draft = ''"><Circle :size="18" :fill="selected.number.color" /></button>
      <button type="button" title="数字颜色" aria-label="数字颜色" :aria-pressed="digitColor" :disabled="saving"
        @click="digitColor = true; draft = ''"><span class="digit-sample" :style="{ color: selected.number.textColor, backgroundColor: selected.number.color }">{{ nextNumber }}</span></button>
    </div>
    <div v-else class="modes" role="group" aria-label="文字样式">
      <button v-for="mode in textModes" :key="mode.key" type="button" :title="mode.label" :aria-label="mode.label"
        :aria-pressed="selected.text[mode.key]" :disabled="saving" @click="saveOperation({ text: { [mode.key]: !selected.text[mode.key] } })">
        <component :is="mode.icon" :size="16" />
      </button>
    </div>
    <button type="button" class="custom" :title="`${activeTool.label}颜色 ${stroke.color}`"
      :aria-label="`${activeTool.label}自定义颜色`" :aria-expanded="!!draft" :disabled="saving"
      :style="{ backgroundColor: draft || stroke.color }" @click="numberListOpen = false; isFontListOpen = false; draft = draft ? '' : stroke.color"></button>
    <div class="palette">
      <button v-for="color in colors" :key="color" type="button" :style="{ backgroundColor: color }"
        :aria-label="color" :title="color" :aria-pressed="stroke.color.toLowerCase() === color"
        :disabled="saving" @click="saveColor(activeTool.type, color)"></button>
    </div>
  </div>
  <div v-if="expandedType === BoardOperationType.RECTANGLE" class="shapes" role="group" aria-label="形状">
    <span>形状</span>
    <button v-for="shape in shapes" :key="shape.value" type="button" :title="shape.label" :aria-label="shape.label"
      :aria-pressed="currentShape === shape.value" :disabled="saving"
      @click="currentShape !== shape.value && saveOperation({ shape: shape.value })">
      <component :is="shape.icon" :class="shape.value" :size="18" aria-hidden="true" />
    </button>
  </div>
  <template v-if="expandedType === BoardOperationType.TEXT && selected">
    <div class="typography">
      <button type="button" class="family" aria-label="字体" :title="selected.text.fontFamily" :aria-expanded="isFontListOpen" @click="toggleFonts">
        <span>{{ selected.text.fontFamily }}</span><ChevronDown :size="14" />
      </button>
      <button type="button" title="减小字号" aria-label="减小字号" :disabled="saving || selected.text.fontSize <= 6"
        @click="saveOperation({ text: { fontSize: selected.text.fontSize - 1 } })"><Minus :size="14" /></button>
      <input type="range" min="6" max="144" step="1" aria-label="字号" :disabled="saving" :value="draftSize ?? selected.text.fontSize"
        @input="updateRange($event, 'fontSize')" @change="draftSize !== undefined && saveOperation({ text: { fontSize: draftSize } })" />
      <button type="button" title="增大字号" aria-label="增大字号" :disabled="saving || selected.text.fontSize >= 144"
        @click="saveOperation({ text: { fontSize: selected.text.fontSize + 1 } })"><Plus :size="14" /></button>
      <output>{{ draftSize ?? selected.text.fontSize }}pt</output>
    </div>
    <div v-if="isFontListOpen" class="font-list" role="group" aria-label="系统字体">
      <button v-for="font in fonts" :key="font" type="button" :disabled="saving" :aria-pressed="selected.text.fontFamily === font"
        @click="isFontListOpen = false; saveOperation({ text: { fontFamily: font } })">{{ font }}</button>
    </div>
  </template>
  <template v-if="expandedType === BoardOperationType.NUMBER && selected">
    <div class="rectangle-settings">
      <label>圆径
        <input type="range" aria-label="圆径" min="12" max="160" :disabled="saving" :value="draftWidth ?? selected.number.diameter"
          @input="updateRange($event, 'width')" @change="draftWidth !== undefined && saveOperation({ number: { diameter: draftWidth } })" />
        <output>{{ draftWidth ?? selected.number.diameter }}px</output>
      </label>
      <label>字号
        <input type="range" aria-label="序号字号" min="8" max="100" :disabled="saving" :value="draftSize ?? selected.number.fontSize"
          @input="updateRange($event, 'fontSize')" @change="draftSize !== undefined && saveOperation({ number: { fontSize: draftSize } })" />
        <output>{{ draftSize ?? selected.number.fontSize }}px</output>
      </label>
    </div>
    <div class="sequence" role="group" aria-label="序号设置">
      <span>下一个序号</span>
      <button type="button" title="减小序号" aria-label="减小序号" :disabled="saving || nextNumber === 1" @click="setNextNumber(nextNumber - 1)"><Minus :size="14" /></button>
      <button type="button" title="选择序号" aria-label="选择序号" :aria-expanded="numberListOpen" :disabled="saving"
        @click="draft = ''; numberListOpen = !numberListOpen">{{ nextNumber }}<ChevronDown :size="14" /></button>
      <button type="button" title="增大序号" aria-label="增大序号" :disabled="saving" @click="setNextNumber(nextNumber % 99 + 1)"><Plus :size="14" /></button>
      <button type="button" title="重置为 1" aria-label="重置序号" :disabled="saving" @click="setNextNumber(1)"><RotateCcw :size="15" /></button>
    </div>
    <div v-if="numberListOpen" class="number-list" role="group" aria-label="选择序号">
      <button v-for="value in 99" :key="value" type="button" :aria-pressed="value === nextNumber" :disabled="saving" @click="setNextNumber(value)">{{ value }}</button>
    </div>
  </template>
  <div v-if="activeTool && activeTool.type !== BoardOperationType.PENCIL && selected && stroke" class="rectangle-settings">
    <label v-if="activeTool.type === BoardOperationType.ARROW || (activeTool.type === BoardOperationType.RECTANGLE && !selected.rectangle.filled)">
      线宽
      <input type="range" min="1" max="24" step="1" :aria-label="`${activeTool.label}线宽`" :disabled="saving"
        :value="draftWidth ?? selected[activeTool.type].width" @input="updateRange($event, 'width')"
        @change="draftWidth !== undefined && saveOperation({ type: activeTool.type, width: draftWidth })" />
      <output>{{ draftWidth ?? selected[activeTool.type].width }}px</output>
    </label>
    <label>
      不透明度
      <input type="range" min="10" max="100" step="1" :aria-label="`${activeTool.label}不透明度`" :disabled="saving"
        :value="draftOpacity ?? stroke.opacity" @input="updateRange($event, 'opacity')"
        @change="draftOpacity !== undefined && saveOperation({ type: activeTool.type, opacity: draftOpacity })" />
      <output>{{ draftOpacity ?? stroke.opacity }}%</output>
    </label>
  </div>
  <div v-if="draft && activeTool" class="picker">
    <ChromePicker v-model="draft" disable-alpha disable-fields />
    <div class="values">
      <output v-for="(channel, index) in ['R', 'G', 'B']" :key="channel">{{ channel }} {{ rgb[index] }}</output>
      <button type="button" title="取消" aria-label="取消" :disabled="saving" @click="draft = ''"><X :size="16" /></button>
      <button type="button" title="应用颜色" aria-label="应用颜色" :disabled="saving" @click="saveColor(activeTool.type, draft)"><Check :size="17" /></button>
    </div>
  </div>
    <span v-if="errorText" role="alert">{{ errorText }}</span>
  </div>
</template>

<style scoped>
:global(body) {
  margin: 0;
  overflow: hidden;
}

.toolbar {
  position: relative;
  box-sizing: border-box;
  padding: 3px;
  border: 1px solid #525252;
  border-radius: 8px;
  overflow: hidden;
  background: #242424;
  user-select: none;
}

.tools, .settings {
  display: flex;
  align-items: center;
  gap: 4px;
}
.tools { height: 40px; }
.divider { width: 1px; height: 22px; margin: 0 4px; background: #525252; }
.drag-area { flex: 1; height: 100%; display: flex; align-items: center; justify-content: flex-end; padding-right: 6px; color: #aaa; cursor: move; touch-action: none; }
.tools > button { flex: 0 0 40px; height: 40px; }
.number-icon, .digit-sample { width: 21px; height: 21px; border-radius: 50%; font: bold 13px/21px "Segoe UI", sans-serif; }
.number-icon { border: 2px solid currentColor; }
.sequence { display: grid; grid-template-columns: 1fr 32px 66px 32px 38px; align-items: center; gap: 4px; padding: 2px 4px; color: #ddd; font: 12px "Microsoft YaHei UI", sans-serif; }
.sequence button, .number-list button { height: 28px; font: 13px "Segoe UI", sans-serif; font-variant-numeric: tabular-nums; }
.sequence button[aria-expanded] { display: flex; justify-content: space-around; background: #363636; }
.number-list { display: grid; grid-template-columns: repeat(11, 1fr); gap: 2px; padding: 4px; }
.number-list button[aria-pressed="true"] { background: #325675; color: #e3f4ff; }
.tools .tapered-arrow { transform: rotate(-45deg) scale(1.2); }
.tools > button[aria-expanded="true"] { background: #325675; color: #e3f4ff; }
.settings { margin-top: 3px; padding: 5px 4px 1px; border-top: 1px solid #484848; gap: 10px; }
.modes, .pencil-width { display: flex; align-items: center; flex: 0 0 110px; gap: 4px; }
.modes button { height: 36px; }
.arrow-styles { gap: 2px; }
.arrow-styles button { padding: 0; }
.typography { display: grid; grid-template-columns: 1fr 28px 84px 28px 40px; gap: 4px; padding: 4px; align-items: center; color: #eee; font: 12px Consolas, monospace; }
.typography button, .font-list button { height: 28px; font: 12px "Microsoft YaHei UI", sans-serif; }
.typography .family { display: flex; justify-content: space-between; min-width: 0; background: #363636; }
.family span { overflow: hidden; text-overflow: ellipsis; white-space: nowrap; }
.typography input { min-width: 0; }
.font-list { max-height: 168px; overflow-y: auto; scrollbar-color: #666 #242424; }
.font-list button { width: 100%; justify-items: start; }
.font-list button[aria-pressed="true"] { background: #325675; }
.modes button[aria-pressed="true"], .shapes button[aria-pressed="true"] { background: #325675; color: #e3f4ff; }
.shapes { display: flex; align-items: center; gap: 4px; height: 36px; padding: 0 4px; color: #ddd; font: 12px "Microsoft YaHei", sans-serif; }
.shapes span { margin-right: 6px; }
.shapes button { height: 30px; }
.ellipse { transform: scale(1.2, 0.72); }
.rectangle-settings {
  display: flex;
  gap: 14px;
  margin: 3px 4px 0;
  height: 32px;
  border-top: 1px solid #484848;
  color: #ddd;
  font: 12px "Microsoft YaHei", sans-serif;
}
.rectangle-settings label { display: flex; align-items: center; gap: 6px; flex: 1; white-space: nowrap; }
.rectangle-settings input { flex: 1; min-width: 0; width: 0; }
input[type="range"] { margin: 0; accent-color: #86c9ff; cursor: pointer; }
.pencil-width input { width: 74px; }
.pencil-width output, .rectangle-settings output { width: 32px; color: #eee; text-align: right; font: 12px Consolas, monospace; }
.custom { flex: 0 0 36px; height: 36px; border: 1px solid #888; box-shadow: inset 0 0 0 2px #181818; }
.custom[aria-expanded="true"], .custom:hover { border-color: white; }
.picker { margin-top: 6px; color-scheme: dark; }
.picker > .vc-chrome-picker { width: 100%; box-shadow: none; }
.picker :deep(.vc-chrome-picker > :last-child) { background: #242424; }
.values { display: flex; gap: 4px; align-items: center; padding: 6px 2px 2px; }
.values output { flex: 1; color: #eee; text-align: center; font: 12px/28px Consolas, monospace; background: #353535; border-radius: 3px; }
.values button { flex: 0 0 30px; height: 28px; }
.values button:last-child { background: #216d55; }
.palette { display: grid; grid-template-columns: repeat(10, 18px); gap: 2px; }
.palette button { width: 18px; height: 18px; padding: 0; border-radius: 2px; box-shadow: inset 0 0 0 1px #ffffff26; }
.palette button:hover, .palette button[aria-pressed="true"] { outline: 1px solid white; outline-offset: -2px; box-shadow: inset 0 0 0 3px #171717; }

button {
  position: relative;
  flex: 1;
  display: grid;
  place-items: center;
  border: 0;
  border-radius: 5px;
  background: transparent;
  color: #fafafa;
  cursor: pointer;
}

button:hover { background: #404040; }
button:active { background: #181818; }
button:focus-visible { outline: 2px solid #eee; outline-offset: -2px; }
.left::before, .right::after {
  content: "";
  position: absolute;
  top: 3px;
  width: 7px;
  height: 7px;
  border-radius: 50%;
  background: #ff4747;
}
.left::before { left: 3px; }
.right::after { right: 3px; }
[role="alert"] {
  position: absolute;
  inset: auto 0 0;
  text-align: center;
  font: 11px/13px "Microsoft YaHei", sans-serif;
  background: #651e24;
  color: white;
  pointer-events: none;
}
</style>