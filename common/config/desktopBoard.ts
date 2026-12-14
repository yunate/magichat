import { ISerializer } from "../serializer";
import { ValidateUtils } from "../validator";

export const DESKTOP_BOARD_CONFIG_KEY = "desktopBoard";

export type DesktopBoardConfig = {
  wakeKey: string;
  drawButton: "left" | "right" | "both";
  color: string;
  width: number;
  opacity: number;
};

export class DesktopBoardConfigSerializer extends ISerializer<DesktopBoardConfig> {
  public getDefault(): DesktopBoardConfig {
    return structuredClone(DesktopBoardConfigSerializer._DEFAULT);
  }

  public override validate(value: unknown): asserts value is DesktopBoardConfig {
    ValidateUtils.ensureRecord(value);
    if (Array.isArray(value)) throw new Error("Desktop board config must be a record.");
    const expectedKeys = Object.keys(DesktopBoardConfigSerializer._DEFAULT);
    if (!expectedKeys.every((key) => Object.prototype.hasOwnProperty.call(value, key))) {
      throw new Error("Desktop board config is missing required properties.");
    }
    if (typeof value.wakeKey !== "string" || !DesktopBoardConfigSerializer._PHYSICAL_KEY_PATTERN.test(value.wakeKey)) {
      throw new Error("Desktop board wakeKey must be a supported physical key code.");
    }
    if (value.drawButton !== "left" && value.drawButton !== "right" && value.drawButton !== "both") {
      throw new Error("Desktop board drawButton must be left, right or both.");
    }
    if (typeof value.color !== "string" || !/^#[0-9a-f]{6}$/i.test(value.color)) {
      throw new Error("Desktop board color must be a six-digit hex color.");
    }
    DesktopBoardConfigSerializer._validateInteger(value.width, 1, 24, "width");
    DesktopBoardConfigSerializer._validateInteger(value.opacity, 10, 100, "opacity");
  }

  private static _validateInteger(value: unknown, minimum: number, maximum: number, name: string): void {
    if (typeof value !== "number" || !Number.isSafeInteger(value) || value < minimum || value > maximum) {
      throw new Error(`Desktop board ${name} must be an integer from ${minimum} to ${maximum}.`);
    }
  }

  private static readonly _DEFAULT: DesktopBoardConfig = {
    wakeKey: "ControlLeft",
    drawButton: "left",
    color: "#ff6b8e",
    width: 6,
    opacity: 90,
  };
  private static readonly _PHYSICAL_KEY_PATTERN = /^(?:Key[A-Z]|Digit[0-9]|F(?:[1-9]|1[0-9]|2[0-4])|(?:Control|Shift|Alt|Meta)(?:Left|Right)|Numpad(?:[0-9]|Add|Subtract|Multiply|Divide|Decimal|Enter|Equal|Comma)|Arrow(?:Up|Down|Left|Right)|Backquote|Backslash|BracketLeft|BracketRight|Comma|Equal|Minus|Period|Quote|Semicolon|Slash|IntlBackslash|IntlRo|IntlYen|Backspace|CapsLock|ContextMenu|Enter|Escape|Space|Tab|Delete|End|Help|Home|Insert|PageDown|PageUp|NumLock|ScrollLock|Pause|PrintScreen)$/;
}

export const desktopBoardConfigSerializer = new DesktopBoardConfigSerializer();