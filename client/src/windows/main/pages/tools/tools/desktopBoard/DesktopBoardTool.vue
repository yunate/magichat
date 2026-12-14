<script setup lang="ts">
import { computed, onMounted, onUnmounted, reactive, ref, toRefs, useTemplateRef, watch } from "vue";
import { DESKTOP_BOARD_CONFIG_KEY, desktopBoardConfigSerializer, type DesktopBoardConfig } from "../../../../../../../../common/config/desktopBoard";
import PopupSelect from "../../../../../../components/PopupSelect.vue";
import type { PopupSelectOption } from "../../../../../../components/PopupSelect.vue";
import PopupToast from "../../../../../../components/PopupToast.vue";
import type { PopupToastHandle } from "../../../../../../components/popupToast";
import { gMainApplication } from "../../../../main";

const DRAW_BUTTON_OPTIONS: readonly PopupSelectOption[] = [
  { value: "left", label: "Left button" },
  { value: "right", label: "Right button" },
  { value: "both", label: "Left and right buttons" },
];
const config = reactive(desktopBoardConfigSerializer.getDefault());
const { wakeKey, drawButton, color, width, opacity } = toRefs(config);
const isLoading = ref(true);
const hasLoaded = ref(false);
const errorMessage = ref("");
const canEdit = computed(() => hasLoaded.value);
const saveErrorToast = useTemplateRef<PopupToastHandle>("saveErrorToast");
const wakeKeyLabel = computed(() => wakeKey.value
  .replace(/^Key/, "")
  .replace(/^Digit/, "")
  .replace(/Left$/, " Left")
  .replace(/Right$/, " Right")
  .replace(/^Control/, "Ctrl")
  .replace(/^Meta/, "Win"));
const colorLabel = computed(() => color.value.toUpperCase());
let isDisposed = false;
let saveTimer: number | null = null;
let saveQueue: Promise<void> = Promise.resolve();

onMounted(loadConfig);
onUnmounted(() => {
  isDisposed = true;
  if (saveTimer !== null) window.clearTimeout(saveTimer);
});

watch([wakeKey, drawButton, color], onConfigChange, { flush: "sync" });
watch([width, opacity], onRangeChange, { flush: "sync" });

async function loadConfig(): Promise<void> {
  try {
    const configRpcObject = await gMainApplication.window.getConfigServerRpcObject();
    const json = await configRpcObject.getJson(DESKTOP_BOARD_CONFIG_KEY);
    const loaded = desktopBoardConfigSerializer.fromJson(json);
    if (isDisposed) return;
    Object.assign(config, {
      wakeKey: loaded.wakeKey,
      drawButton: loaded.drawButton,
      color: loaded.color,
      width: loaded.width,
      opacity: loaded.opacity,
    });
    hasLoaded.value = true;
  } catch (error: unknown) {
    console.error("Desktop board config load failed.", error);
    if (!isDisposed) errorMessage.value = "Desktop board settings could not be loaded.";
  } finally {
    if (!isDisposed) isLoading.value = false;
  }
}

function onConfigChange(): void {
  if (!canEdit.value || isDisposed) return;
  if (saveTimer !== null) window.clearTimeout(saveTimer);
  saveTimer = null;
  const snapshot = { ...config };
  saveQueue = saveQueue.then(() => saveConfig(snapshot));
}

function onRangeChange(): void {
  if (!canEdit.value || isDisposed) return;
  if (saveTimer !== null) window.clearTimeout(saveTimer);
  saveTimer = window.setTimeout(() => {
    saveTimer = null;
    onConfigChange();
  }, 500);
}

async function saveConfig(snapshot: DesktopBoardConfig): Promise<void> {
  if (isDisposed) return;
  try {
    const json = desktopBoardConfigSerializer.toJson(snapshot);
    const configRpcObject = await gMainApplication.window.getConfigServerRpcObject();
    await configRpcObject.setJson(DESKTOP_BOARD_CONFIG_KEY, json);
  } catch (error: unknown) {
    console.error("Desktop board config save failed.", error);
    if (!isDisposed) saveErrorToast.value?.show("Desktop board settings could not be saved.", { level: "error" });
  }
}

function onWakeKeyDown(event: KeyboardEvent): void {
  if (event.key === "Tab") return;
  event.preventDefault();
  event.stopPropagation();
  if (!canEdit.value || event.repeat || event.isComposing) return;
  try {
    const snapshot = desktopBoardConfigSerializer.fromValue({ ...config, wakeKey: event.code });
    wakeKey.value = snapshot.wakeKey;
  } catch {
    saveErrorToast.value?.show("This physical key is not supported.", { level: "error" });
  }
}

function onDrawButtonChange(value: string): void {
  const snapshot = desktopBoardConfigSerializer.fromValue({ ...config, drawButton: value });
  drawButton.value = snapshot.drawButton;
}

</script>

<template>
  <div class="desktop-board" :aria-busy="isLoading">
    <PopupToast ref="saveErrorToast" />
    <header class="desktop-board__header">
      <h1>Desktop Board</h1>
    </header>

    <p v-if="isLoading" class="desktop-board__status" role="status">Loading settings...</p>
    <p v-if="errorMessage" class="desktop-board__status desktop-board__status--error" role="alert">{{ errorMessage }}</p>

    <fieldset class="desktop-board__settings" :disabled="!canEdit">
      <legend>Input</legend>
      <label class="desktop-board__row">
        <span>Wake key</span>
        <input
          class="desktop-board__key"
          type="text"
          readonly
          :value="wakeKeyLabel"
          aria-label="Wake key"
          aria-describedby="desktop-board-wake-hint"
          title="Record wake key"
          @keydown="onWakeKeyDown"
        />
      </label>
      <p id="desktop-board-wake-hint" class="desktop-board__hint">
        Press twice within 300 ms to open; press once to close.
      </p>
      <div class="desktop-board__row">
        <span id="desktop-board-draw-button">Draw button</span>
        <div class="desktop-board__select">
          <PopupSelect
            :value="drawButton"
            :options="DRAW_BUTTON_OPTIONS"
            :disabled="!canEdit"
            accessible-label="Draw button"
            labelled-by="desktop-board-draw-button"
            @update-value="onDrawButtonChange"
          />
        </div>
      </div>
    </fieldset>

    <fieldset class="desktop-board__settings" :disabled="!canEdit">
      <legend>Appearance</legend>
      <label class="desktop-board__row">
        <span>Color</span>
        <span class="desktop-board__color">
          <span>{{ colorLabel }}</span>
          <input v-model="color" type="color" aria-label="Ink color" />
        </span>
      </label>
      <label class="desktop-board__row">
        <span>Width</span>
        <span class="desktop-board__range">
          <input v-model.number="width" type="range" min="1" max="24" step="1" aria-label="Ink width" />
          <output>{{ width }} px</output>
        </span>
      </label>
      <label class="desktop-board__row">
        <span>Ink opacity</span>
        <span class="desktop-board__range">
          <input v-model.number="opacity" type="range" min="10" max="100" step="1" aria-label="Ink opacity" />
          <output>{{ opacity }}%</output>
        </span>
      </label>
    </fieldset>
  </div>
</template>

<style scoped>
.desktop-board {
  position: relative;
  width: 100%;
  min-width: 0;
  min-height: 0;
  padding: var(--space-4);
  overflow-y: auto;
  color: var(--color-text);
}

.desktop-board__header,
.desktop-board__settings {
  width: 100%;
  max-width: 640px;
}

.desktop-board__header {
  padding-bottom: var(--space-4);
}

.desktop-board__header h1 {
  margin: 0;
  font-size: 18px;
  font-weight: 600;
}

.desktop-board__status {
  max-width: 640px;
  margin: 0 0 var(--space-3);
  color: var(--color-text-muted);
  font-size: 13px;
  overflow-wrap: anywhere;
}

.desktop-board__status--error {
  color: var(--color-danger);
}

.desktop-board__settings {
  min-width: 0;
  margin: 0;
  padding: var(--space-3) 0 var(--space-4);
  border: 0;
  border-top: 1px solid var(--color-border);
}

.desktop-board__settings legend {
  padding: 0 var(--space-2) 0 0;
  color: var(--color-text-muted);
  font-size: 12px;
  font-weight: 600;
}

.desktop-board__settings:disabled {
  opacity: 0.45;
}

.desktop-board__hint {
  margin: 0 0 var(--space-2);
  color: var(--color-text-muted);
  font-size: 12px;
  line-height: 1.5;
  overflow-wrap: anywhere;
}

.desktop-board__row {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  justify-content: space-between;
  gap: var(--space-2) var(--space-4);
  min-height: 48px;
  padding: var(--space-2) 0;
  font-size: 13px;
}

.desktop-board__key,
.desktop-board__select {
  width: 200px;
  max-width: 100%;
}

.desktop-board__key {
  min-height: 32px;
  padding: var(--space-1) var(--space-2);
  border: 1px solid var(--color-border);
  border-radius: var(--radius-small);
  background: var(--color-surface-raised);
  color: var(--color-text);
  font: inherit;
  text-align: center;
  cursor: pointer;
}

.desktop-board__key:disabled {
  cursor: default;
  color: var(--color-text-muted);
}

.desktop-board__color {
  display: flex;
  align-items: center;
  gap: var(--space-2);
}

.desktop-board__color input {
  width: 40px;
  height: 28px;
  padding: 2px;
  border: 1px solid var(--color-border);
  border-radius: var(--radius-small);
  background: var(--color-surface-raised);
}

.desktop-board__range {
  display: flex;
  align-items: center;
  gap: var(--space-3);
  width: 280px;
  max-width: 100%;
}

.desktop-board__range input {
  flex: 1;
  min-width: 0;
}

.desktop-board__range output {
  flex: 0 0 72px;
  text-align: right;
  font-variant-numeric: tabular-nums;
}

.desktop-board input {
  accent-color: var(--color-primary);
}

.desktop-board input:focus-visible,
.desktop-board__select:focus-within {
  box-shadow: 0 0 0 2px var(--color-primary);
}
</style>