<script setup lang="ts">
import { computed, ref } from "vue";
import PopupSelect from "../../../../../../components/PopupSelect.vue";
import { vSelectAll } from "../../../../../../directives/vSelectAll";
import ToolSplitLayout from "../../components/ToolSplitLayout.vue";
import { makeIndexedDbInput } from "../../../../../../storage/indexedDbInput";
import { toReadable, toTimestamp, type TimestampUnit } from "./timestamp";

type Mode = "toDate" | "toTimestamp";

const UNIT_OPTIONS: readonly Readonly<{ value: TimestampUnit; label: string }>[] = [
  { value: "seconds", label: "Seconds" },
  { value: "milliseconds", label: "Milliseconds" },
];

const mode = ref<Mode>("toDate");
const unit = ref<TimestampUnit>("seconds");
const input = ref(String(Math.floor(Date.now() / 1000)));
const copiedLabel = ref("");

makeIndexedDbInput({
  key: "tools.timestamp",
  variables: { input, mode, unit },
  parse: parseInputs,
});

function parseInputs(values: Readonly<Record<string, unknown>>): void {
  if ("input" in values) {
    if (typeof values.input !== "string") throw new Error("Saved input must be text.");
    input.value = values.input;
  }
  if ("mode" in values) {
    if (values.mode !== "toDate" && values.mode !== "toTimestamp") throw new Error("Saved timestamp mode is invalid.");
    mode.value = values.mode;
  }
  if ("unit" in values) {
    const savedUnit = UNIT_OPTIONS.find((option) => option.value === values.unit);
    if (savedUnit === undefined) throw new Error("Saved timestamp unit is invalid.");
    unit.value = savedUnit.value;
  }
}

const inputLabel = computed(() => (mode.value === "toDate" ? "Timestamp" : "Date"));
const inputPlaceholder = computed(() =>
  mode.value === "toDate" ? "Enter a Unix timestamp..." : "Enter a date, such as 2024-01-01 12:00...",
);

const result = computed(() =>
  mode.value === "toDate" ? toReadable(input.value, unit.value) : toTimestamp(input.value),
);

function setMode(next: Mode): void {
  if (mode.value === next) return;
  mode.value = next;
  copiedLabel.value = "";
  input.value = next === "toDate" ? String(Math.floor(Date.now() / 1000)) : new Date().toISOString();
}

function setUnit(value: string): void {
  if (value === "seconds" || value === "milliseconds") unit.value = value;
}

function fillNow(): void {
  input.value =
    mode.value === "toDate"
      ? String(unit.value === "seconds" ? Math.floor(Date.now() / 1000) : Date.now())
      : new Date().toISOString();
}

async function copyValue(label: string, value: string): Promise<void> {
  try {
    await navigator.clipboard.writeText(value);
    copiedLabel.value = label;
    window.setTimeout(() => (copiedLabel.value = ""), 1500);
  } catch {
    copiedLabel.value = "";
  }
}
</script>

<template>
  <ToolSplitLayout
    title="Timestamp"
    hint="Convert between Unix timestamps and readable dates in seconds or milliseconds, with local, UTC, and ISO 8601 output."
    :left-label="inputLabel"
    right-label="Result"
  >
    <template #toolbar>
      <div class="ts-tool__modes" role="group" aria-label="Conversion direction">
        <button
          type="button"
          class="ts-tool__mode"
          :class="{ 'ts-tool__mode--active': mode === 'toDate' }"
          @click="setMode('toDate')"
        >
          Timestamp → Date
        </button>
        <button
          type="button"
          class="ts-tool__mode"
          :class="{ 'ts-tool__mode--active': mode === 'toTimestamp' }"
          @click="setMode('toTimestamp')"
        >
          Date → Timestamp
        </button>
      </div>
      <div v-if="mode === 'toDate'" class="ts-tool__unit">
        <span id="timestamp-unit-label">Unit</span>
        <div class="ts-tool__unit-select">
          <PopupSelect
            :value="unit"
            :options="UNIT_OPTIONS"
            accessible-label="Timestamp unit"
            labelled-by="timestamp-unit-label"
            @update-value="setUnit"
          />
        </div>
      </div>
      <button type="button" class="ts-tool__now" @click="fillNow">Current Time</button>
    </template>
    <template #left>
      <input
        v-model="input"
        v-select-all
        class="ts-tool__input"
        spellcheck="false"
        :aria-label="inputLabel"
        :placeholder="inputPlaceholder"
      />
    </template>
    <template #right>
      <div class="ts-tool__result">
        <p v-if="!result.ok" class="ts-tool__error">{{ result.error }}</p>
        <p v-else-if="result.rows.length === 0" class="ts-tool__empty">Waiting for input...</p>
        <ul v-else class="ts-tool__rows">
          <li v-for="row in result.rows" :key="row.label" class="ts-tool__row">
            <span class="ts-tool__row-label">{{ row.label }}</span>
            <span v-select-all tabindex="0" class="ts-tool__row-value">{{ row.value }}</span>
            <button
              type="button"
              class="ts-tool__copy"
              @click="copyValue(row.label, row.value)"
            >
              {{ copiedLabel === row.label ? "Copied" : "Copy" }}
            </button>
          </li>
        </ul>
      </div>
    </template>
  </ToolSplitLayout>
</template>

<style scoped>
.ts-tool__modes {
  display: inline-flex;
  gap: var(--space-1);
}

.ts-tool__mode {
  padding: var(--space-2) var(--space-3);
  border: 1px solid var(--color-border);
  border-radius: var(--radius-large);
  background: var(--color-surface-raised);
  color: var(--color-text-muted);
  font-size: 13px;
  font-weight: 600;
  cursor: pointer;
}

.ts-tool__mode:hover {
  border-color: var(--color-primary);
  color: var(--color-text);
}

.ts-tool__mode--active {
  border-color: var(--color-primary);
  color: var(--color-text);
  background: var(--color-surface);
}

.ts-tool__unit {
  display: inline-flex;
  align-items: center;
  gap: var(--space-2);
  color: var(--color-text-muted);
  font-size: 13px;
}

.ts-tool__unit-select {
  width: 88px;
}

.ts-tool__now {
  padding: var(--space-2) var(--space-3);
  border: 1px solid var(--color-border);
  border-radius: var(--radius-large);
  background: transparent;
  color: var(--color-text);
  font-size: 13px;
  cursor: pointer;
}

.ts-tool__now:hover {
  border-color: var(--color-primary);
}

.ts-tool__input {
  flex: none;
  width: 100%;
  border: none;
  outline: none;
  padding: var(--space-4);
  background: transparent;
  color: var(--color-text);
  font-family: var(--font-family);
  font-size: 15px;
}

.ts-tool__input:focus-visible {
  box-shadow: inset 0 0 0 2px var(--color-primary);
}

.ts-tool__result {
  flex: 1;
  min-height: 0;
  overflow-y: auto;
  padding: var(--space-3);
  scrollbar-width: thin;
  scrollbar-color: var(--color-border) transparent;
}

.ts-tool__rows {
  margin: 0;
  padding: 0;
  list-style: none;
  display: flex;
  flex-direction: column;
  gap: var(--space-2);
}

.ts-tool__row {
  display: flex;
  align-items: center;
  gap: var(--space-3);
  padding: var(--space-2) var(--space-3);
  border: 1px solid var(--color-border);
  border-radius: var(--radius-large);
  background: var(--color-surface-raised);
}

.ts-tool__row-label {
  flex: none;
  min-width: 96px;
  color: var(--color-text-muted);
  font-size: 12px;
  font-weight: 600;
}

.ts-tool__row-value {
  flex: 1;
  min-width: 0;
  color: var(--color-text);
  font-family: var(--font-family);
  font-size: 14px;
  word-break: break-all;
}

.ts-tool__row-value:focus-visible {
  outline: 2px solid var(--color-primary);
  outline-offset: 2px;
}

.ts-tool__copy {
  flex: none;
  padding: 2px var(--space-2);
  border: 1px solid var(--color-border);
  border-radius: var(--radius-medium);
  background: transparent;
  color: var(--color-text-muted);
  font-size: 11px;
  cursor: pointer;
}

.ts-tool__copy:hover {
  border-color: var(--color-primary);
  color: var(--color-text);
}

.ts-tool__error {
  margin: 0;
  padding: var(--space-3);
  color: var(--color-danger);
  font-size: 14px;
}

.ts-tool__empty {
  margin: 0;
  padding: var(--space-3);
  color: var(--color-text-muted);
  font-size: 14px;
}
</style>
