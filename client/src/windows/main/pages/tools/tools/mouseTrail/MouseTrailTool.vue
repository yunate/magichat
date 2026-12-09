<script setup lang="ts">
import { computed, onMounted, onUnmounted, reactive, ref, toRefs, useTemplateRef, watch } from "vue";
import { MOUSE_TRAIL_CONFIG_KEY, mouseTrailConfigSerializer, type MouseTrailConfig } from "../../../../../../../../common/config/mouseTrail";
import PopupToast from "../../../../../../components/PopupToast.vue";
import type { PopupToastHandle } from "../../../../../../components/popupToast";
import { gMainApplication } from "../../../../main";

const config = reactive(mouseTrailConfigSerializer.getDefault());
const { isEnabled, shouldForceUac, triggerMode, triggerKey, color, width, duration, opacity, hasParticles } = toRefs(config);
const isLoading = ref(true);
const hasLoaded = ref(false);
const errorMessage = ref("");
const canEdit = computed(() => hasLoaded.value);
const saveErrorToast = useTemplateRef<PopupToastHandle>("saveErrorToast");
let isDisposed = false;
let saveTimer: number | null = null;
let saveQueue: Promise<void> = Promise.resolve();

onMounted(loadConfig);
onUnmounted(() => {
  isDisposed = true;
  if (saveTimer !== null) window.clearTimeout(saveTimer);
});

watch([isEnabled, shouldForceUac, triggerMode, triggerKey, color, hasParticles], onConfigChange, { flush: "sync" });
watch([width, duration, opacity], onRangeChange, { flush: "sync" });

const triggerKeyLabel = computed(() => triggerKey.value
  .replace(/^Key/, "")
  .replace(/^Digit/, "")
  .replace(/Left$/, " Left")
  .replace(/Right$/, " Right")
  .replace(/^Control/, "Ctrl")
  .replace(/^Meta/, "Win"));

async function loadConfig(): Promise<void> {
  try {
    const configRpcObject = await gMainApplication.window.getConfigServerRpcObject();
    const json = await configRpcObject.getJson(MOUSE_TRAIL_CONFIG_KEY);
    const loaded = mouseTrailConfigSerializer.fromJson(json);
    if (isDisposed) return;
    Object.assign(config, loaded);
    hasLoaded.value = true;
  } catch (error: unknown) {
    console.error("Mouse trail config load failed.", error);
    if (!isDisposed) errorMessage.value = "Mouse trail settings could not be loaded.";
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

async function saveConfig(snapshot: MouseTrailConfig): Promise<void> {
  if (isDisposed) return;
  try {
    const json = mouseTrailConfigSerializer.toJson(snapshot);
    const configRpcObject = await gMainApplication.window.getConfigServerRpcObject();
    await configRpcObject.setJson(MOUSE_TRAIL_CONFIG_KEY, json);
  } catch (error: unknown) {
    console.error("Mouse trail config save failed.", error);
    if (!isDisposed) saveErrorToast.value?.show("Mouse trail settings could not be saved.", { level: "error" });
  }
}

function onTriggerKeyDown(event: KeyboardEvent): void {
  if (event.key === "Tab") return;
  event.preventDefault();
  event.stopPropagation();
  if (!canEdit.value || event.repeat || event.isComposing || event.code === "" || event.code === "Unidentified") return;
  triggerKey.value = event.code;
}
</script>

<template>
  <div class="mouse-trail" :aria-busy="isLoading">
    <PopupToast ref="saveErrorToast" />
    <header class="mouse-trail__header">
      <h1>Mouse Trail</h1>
      <label class="mouse-trail__enable">
        <span>Enable mouse trail</span>
        <input v-model="isEnabled" type="checkbox" role="switch" :disabled="!canEdit" />
      </label>
    </header>

    <p v-if="isLoading" class="mouse-trail__status" role="status">Loading settings...</p>
    <p v-if="errorMessage" class="mouse-trail__status mouse-trail__status--error" role="alert">{{ errorMessage }}</p>

    <label class="mouse-trail__row mouse-trail__launch">
      <span>Force UAC</span>
      <input v-model="shouldForceUac" type="checkbox" aria-label="Force UAC" :disabled="!canEdit" />
    </label>

    <fieldset class="mouse-trail__settings" :disabled="!isEnabled || !canEdit">
      <legend>Trigger</legend>
      <div class="mouse-trail__modes" role="radiogroup" aria-label="Trigger mode">
        <label>
          <input v-model="triggerMode" type="radio" value="hold" name="mouse-trail-trigger" />
          <span>Hold a key</span>
        </label>
        <label>
          <input v-model="triggerMode" type="radio" value="always" name="mouse-trail-trigger" />
          <span>Always</span>
        </label>
      </div>
      <label class="mouse-trail__row">
        <span>Trigger key</span>
        <input
          class="mouse-trail__key"
          type="text"
          readonly
          :value="triggerKeyLabel"
          :disabled="triggerMode !== 'hold'"
          aria-label="Trigger key"
          title="Record trigger key"
          @keydown="onTriggerKeyDown"
        />
      </label>
    </fieldset>

    <fieldset class="mouse-trail__settings" :disabled="!isEnabled || !canEdit">
      <legend>Appearance</legend>
      <label class="mouse-trail__row">
        <span>Color</span>
        <span class="mouse-trail__color">
          <span>{{ color.toUpperCase() }}</span>
          <input v-model="color" type="color" aria-label="Trail color" />
        </span>
      </label>
      <label class="mouse-trail__row">
        <span>Width</span>
        <span class="mouse-trail__range">
          <input v-model.number="width" type="range" min="1" max="24" step="1" aria-label="Trail width" />
          <output>{{ width }} px</output>
        </span>
      </label>
      <label class="mouse-trail__row">
        <span>Duration</span>
        <span class="mouse-trail__range">
          <input v-model.number="duration" type="range" min="100" max="2000" step="1" aria-label="Trail duration" />
          <output>{{ duration }} ms</output>
        </span>
      </label>
      <label class="mouse-trail__row">
        <span>Opacity</span>
        <span class="mouse-trail__range">
          <input v-model.number="opacity" type="range" min="10" max="100" step="1" aria-label="Trail opacity" />
          <output>{{ opacity }}%</output>
        </span>
      </label>
      <label class="mouse-trail__row">
        <span>Particles</span>
        <input v-model="hasParticles" type="checkbox" />
      </label>
    </fieldset>
  </div>
</template>

<style scoped>
.mouse-trail {
  position: relative;
  width: 100%;
  min-width: 0;
  min-height: 0;
  padding: var(--space-4);
  overflow-y: auto;
  color: var(--color-text);
}

.mouse-trail__header,
.mouse-trail__launch,
.mouse-trail__settings {
  width: 100%;
  max-width: 640px;
}

.mouse-trail__status {
  max-width: 640px;
  margin: 0 0 var(--space-3);
  color: var(--color-text-muted);
  font-size: 13px;
  overflow-wrap: anywhere;
}

.mouse-trail__status--error {
  color: var(--color-danger);
}

.mouse-trail__header {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  justify-content: space-between;
  gap: var(--space-3);
  padding-bottom: var(--space-4);
}

.mouse-trail__header h1 {
  margin: 0;
  font-size: 18px;
  font-weight: 600;
}

.mouse-trail__enable,
.mouse-trail__modes,
.mouse-trail__modes label,
.mouse-trail__color {
  display: flex;
  align-items: center;
  gap: var(--space-2);
  font-size: 13px;
}

.mouse-trail__settings {
  min-width: 0;
  margin: 0;
  padding: var(--space-3) 0 var(--space-4);
  border: 0;
  border-top: 1px solid var(--color-border);
}

.mouse-trail__settings legend {
  padding: 0 var(--space-2) 0 0;
  color: var(--color-text-muted);
  font-size: 12px;
  font-weight: 600;
}

.mouse-trail__settings:disabled {
  opacity: 0.45;
}

.mouse-trail__modes {
  flex-wrap: wrap;
  gap: var(--space-4);
  padding-bottom: var(--space-2);
}

.mouse-trail__row {
  display: flex;
  flex-wrap: wrap;
  align-items: center;
  justify-content: space-between;
  gap: var(--space-2) var(--space-4);
  min-height: 48px;
  padding: var(--space-2) 0;
  font-size: 13px;
}

.mouse-trail__key {
  width: 180px;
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

.mouse-trail__key:disabled {
  cursor: default;
  color: var(--color-text-muted);
}

.mouse-trail__color input {
  width: 40px;
  height: 28px;
  padding: 2px;
  border: 1px solid var(--color-border);
  border-radius: var(--radius-small);
  background: var(--color-surface-raised);
}

.mouse-trail__range {
  display: flex;
  align-items: center;
  gap: var(--space-3);
  width: 280px;
  max-width: 100%;
}

.mouse-trail__range input {
  flex: 1;
  min-width: 0;
}

.mouse-trail__range output {
  flex: 0 0 72px;
  text-align: right;
  font-variant-numeric: tabular-nums;
}

.mouse-trail input {
  accent-color: var(--color-primary);
}

.mouse-trail input:focus-visible {
  box-shadow: 0 0 0 2px var(--color-primary);
}
</style>