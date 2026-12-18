<script setup lang="ts">
import { computed, onMounted, onUnmounted, ref, useTemplateRef } from "vue";
import { DESKTOP_BOARD_CONFIG_KEY, desktopBoardConfigSerializer } from "../../../../../../../../common/config/desktopBoard";
import PopupToast from "../../../../../../components/PopupToast.vue";
import type { PopupToastHandle } from "../../../../../../components/popupToast";
import { gMainApplication } from "../../../../main";

const wakeKey = ref(desktopBoardConfigSerializer.getDefault().wakeKey);
const isLoading = ref(true);
const canEdit = ref(false);
const errorMessage = ref("");
const saveErrorToast = useTemplateRef<PopupToastHandle>("saveErrorToast");
const wakeKeyLabel = computed(() => wakeKey.value
  .replace(/^Key/, "")
  .replace(/^Digit/, "")
  .replace(/Left$/, " Left")
  .replace(/Right$/, " Right")
  .replace(/^Control/, "Ctrl")
  .replace(/^Meta/, "Win"));
let isDisposed = false;
let saveQueue: Promise<void> = Promise.resolve();

onMounted(loadConfig);
onUnmounted(() => {
  isDisposed = true;
});

async function loadConfig(): Promise<void> {
  try {
    const server = await gMainApplication.window.getConfigServerRpcObject();
    const loaded = desktopBoardConfigSerializer.fromJson(await server.getJson(DESKTOP_BOARD_CONFIG_KEY));
    if (isDisposed) {
      return;
    }
    wakeKey.value = loaded.wakeKey;
    canEdit.value = true;
  } catch (error: unknown) {
    console.error("Desktop board config load failed.", error);
    if (!isDisposed) errorMessage.value = "Desktop board settings could not be loaded.";
  } finally {
    if (!isDisposed) isLoading.value = false;
  }
}

async function saveWakeKey(code: string): Promise<void> {
  if (isDisposed) {
    return;
  }
  try {
    const server = await gMainApplication.window.getConfigServerRpcObject();
    await navigator.locks.request(DESKTOP_BOARD_CONFIG_KEY, async () => {
      const current = desktopBoardConfigSerializer.fromJson(await server.getJson(DESKTOP_BOARD_CONFIG_KEY));
      current.wakeKey = code;
      await server.setJson(DESKTOP_BOARD_CONFIG_KEY, desktopBoardConfigSerializer.toJson(current));
    });
  } catch (error: unknown) {
    console.error("Desktop board config save failed.", error);
    if (!isDisposed) saveErrorToast.value?.show("Desktop board settings could not be saved.", { level: "error" });
  }
}

function onWakeKeyDown(event: KeyboardEvent): void {
  if (event.key === "Tab") {
    return;
  }
  event.preventDefault();
  event.stopPropagation();
  const code = event.code;
  if (!canEdit.value || event.repeat || event.isComposing || code === wakeKey.value) {
    return;
  }
  try {
    wakeKey.value = desktopBoardConfigSerializer.fromValue({ ...desktopBoardConfigSerializer.getDefault(), wakeKey: code }).wakeKey;
    saveQueue = saveQueue.then(() => saveWakeKey(code));
  } catch {
    saveErrorToast.value?.show("This physical key is not supported.", { level: "error" });
  }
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

.desktop-board__key {
  width: 200px;
  max-width: 100%;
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

.desktop-board input:focus-visible {
  box-shadow: 0 0 0 2px var(--color-primary);
}
</style>