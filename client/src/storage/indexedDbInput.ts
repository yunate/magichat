import { onMounted, onUnmounted, ref, watch } from "vue";
import type { Ref } from "vue";
import { gMessageStore } from "../messages/messageStore";
import { gIndexedDbStorage } from "./indexedDb";

type IndexedDbInputOptions = Readonly<{
  key: string;
  variables: Readonly<Record<string, Readonly<Ref<unknown>>>>;
  parse: (values: Readonly<Record<string, unknown>>) => void;
}>;

export function makeIndexedDbInput(options: IndexedDbInputOptions): Readonly<Ref<boolean>> {
  const isInitialized = ref(false);
  let canSave = false;
  let hasEdited = false;
  let isRestoring = false;
  let isDisposed = false;
  let lastEditedAt = 0;
  let timer: ReturnType<typeof setTimeout> | null = null;

  function scheduleSave(): void {
    if (timer !== null) clearTimeout(timer);
    timer = setTimeout(() => {
      timer = null;
      const value = Object.fromEntries<unknown>(Object.entries(options.variables)
        .map(([key, variable]) => [key, variable.value]));
      void gIndexedDbStorage.tryWrite(options.key, value);
    }, Math.max(0, 2000 - (Date.now() - lastEditedAt)));
  }

  watch(() => Object.values(options.variables).map((variable) => variable.value), () => {
    if (isRestoring) return;
    hasEdited = true;
    lastEditedAt = Date.now();
    if (canSave) scheduleSave();
  }, { flush: "sync" });

  onMounted(async () => {
    const result = await gIndexedDbStorage.tryRead(options.key);
    if (isDisposed) return;
    if (result.ok) {
      try {
        const saved = result.value;
        if (saved !== undefined && (typeof saved !== "object" || saved === null || Array.isArray(saved))) {
          throw new Error("Saved inputs must be a record.");
        }
        if (!hasEdited && saved !== undefined) {
          isRestoring = true;
          options.parse(Object.fromEntries<unknown>(Object.entries(saved)));
        }
        canSave = true;
        if (hasEdited) scheduleSave();
      } catch (error: unknown) {
        const detail = error instanceof Error ? error.message : String(error);
        const message = `Could not restore ${options.key}. Automatic saving is disabled: ${detail}`;
        console.error(message);
        gMessageStore.pushMessage("error", message);
      } finally {
        isRestoring = false;
      }
    }
    isInitialized.value = true;
  });

  onUnmounted(() => {
    isDisposed = true;
    if (timer !== null) clearTimeout(timer);
  });
  return isInitialized;
}
