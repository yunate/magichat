import { ISerializer } from "../serializer";
import { ValidateUtils } from "../validator";

export const DESKTOP_BOARD_CONFIG_KEY = "desktopBoard";

export enum BoardOperationType {
  PENCIL = "pencil",
  RECTANGLE = "rectangle",
}

export type BoardButton = "left" | "right";

export type BoardStrokeConfig = {
  color: string;
  width: number;
  opacity: number;
};

export type PencilConfig = BoardStrokeConfig;
export type RectangleShape = "rectangle" | "circle" | "ellipse";
export type RectangleConfig = BoardStrokeConfig & { filled?: boolean; shape?: RectangleShape };

export type DesktopBoardConfig = {
  wakeKey: string;
  left: BoardOperationType;
  right: BoardOperationType;
  [BoardOperationType.PENCIL]: PencilConfig;
  [BoardOperationType.RECTANGLE]: RectangleConfig;
};

export class DesktopBoardConfigSerializer extends ISerializer<DesktopBoardConfig> {
  public getDefault(): DesktopBoardConfig {
    return structuredClone(DesktopBoardConfigSerializer._DEFAULT);
  }

  public override validate(value: unknown): asserts value is DesktopBoardConfig {
    ValidateUtils.ensureRecord(value);
    DesktopBoardConfigSerializer._checkKeys(value, DesktopBoardConfigSerializer._DEFAULT);
    if (typeof value.wakeKey !== "string" || !DesktopBoardConfigSerializer._PHYSICAL_KEY_PATTERN.test(value.wakeKey)) {
      throw new Error("Desktop board wakeKey must be a supported physical key code.");
    }
    DesktopBoardConfigSerializer._validateOperation(value.left);
    DesktopBoardConfigSerializer._validateOperation(value.right);
    DesktopBoardConfigSerializer._validateStroke(value.pencil, DesktopBoardConfigSerializer._DEFAULT.pencil);
    ValidateUtils.ensureRecord(value.rectangle);
    const { filled, shape, ...stroke } = value.rectangle;
    if ("shape" in value.rectangle && shape !== "rectangle" && shape !== "circle" && shape !== "ellipse") {
      throw new Error("Invalid desktop board rectangle shape.");
    }
    if ("filled" in value.rectangle && typeof filled !== "boolean") {
      throw new Error("Desktop board rectangle filled must be a boolean.");
    }
    DesktopBoardConfigSerializer._validateStroke(stroke, DesktopBoardConfigSerializer._DEFAULT.rectangle);
  }

  private static _checkKeys(value: object, defaults: object): void {
    const keys = Object.keys(defaults);
    if (Array.isArray(value) || Object.keys(value).length !== keys.length
      || !keys.every((key) => Object.prototype.hasOwnProperty.call(value, key))) {
      throw new Error("Invalid desktop board configuration fields.");
    }
  }

  private static _validateOperation(operation: unknown): void {
    if (operation !== BoardOperationType.PENCIL && operation !== BoardOperationType.RECTANGLE) {
      throw new Error("Invalid board operation type.");
    }
  }

  private static _validateStroke(value: unknown, defaults: BoardStrokeConfig): void {
    ValidateUtils.ensureRecord(value);
    DesktopBoardConfigSerializer._checkKeys(value, defaults);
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
    left: BoardOperationType.PENCIL,
    right: BoardOperationType.RECTANGLE,
    pencil: { color: "#ff6b8e", width: 6, opacity: 90 },
    rectangle: { color: "#ff6b8e", width: 6, opacity: 90 },
  };
  private static readonly _PHYSICAL_KEY_PATTERN = /^(?:Key[A-Z]|Digit[0-9]|F(?:[1-9]|1[0-9]|2[0-4])|(?:Control|Shift|Alt|Meta)(?:Left|Right)|Numpad(?:[0-9]|Add|Subtract|Multiply|Divide|Decimal|Enter|Equal|Comma)|Arrow(?:Up|Down|Left|Right)|Backquote|Backslash|BracketLeft|BracketRight|Comma|Equal|Minus|Period|Quote|Semicolon|Slash|IntlBackslash|IntlRo|IntlYen|Backspace|CapsLock|ContextMenu|Enter|Escape|Space|Tab|Delete|End|Help|Home|Insert|PageDown|PageUp|NumLock|ScrollLock|Pause|PrintScreen)$/;
}

export const desktopBoardConfigSerializer = new DesktopBoardConfigSerializer();