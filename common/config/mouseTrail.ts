import { ISerializer } from "../serializer";
import { ValidateUtils } from "../validator";

export const MOUSE_TRAIL_CONFIG_KEY = "mouseTrail";

export type MouseTrailConfig = {
  isEnabled: boolean;
  shouldForceUac: boolean;
  triggerMode: "hold" | "always";
  triggerKey: string;
  color: string;
  width: number;
  duration: number;
  opacity: number;
  hasParticles: boolean;
};

export class MouseTrailConfigSerializer extends ISerializer<MouseTrailConfig> {
  public getDefault(): MouseTrailConfig {
    return structuredClone(MouseTrailConfigSerializer._DEFAULT);
  }

  public override validate(value: unknown): asserts value is MouseTrailConfig {
    ValidateUtils.ensureRecord(value);
    if (Array.isArray(value)) throw new Error("Mouse trail config must be a record.");
    const expectedKeys = Object.keys(MouseTrailConfigSerializer._DEFAULT);
    if (!expectedKeys.every((key) => Object.prototype.hasOwnProperty.call(value, key))) {
      throw new Error("Mouse trail config is missing required properties.");
    }
    ValidateUtils.ensureBoolean(value.isEnabled, "Mouse trail isEnabled must be a boolean.");
    ValidateUtils.ensureBoolean(value.shouldForceUac, "Mouse trail shouldForceUac must be a boolean.");
    if (value.triggerMode !== "hold" && value.triggerMode !== "always") {
      throw new Error("Mouse trail triggerMode must be hold or always.");
    }
    if (typeof value.triggerKey !== "string"
      || !/^[A-Za-z][A-Za-z0-9]{0,63}$/.test(value.triggerKey)
      || value.triggerKey === "Unidentified") {
      throw new Error("Mouse trail triggerKey must be a physical key code.");
    }
    if (typeof value.color !== "string" || !/^#[0-9a-f]{6}$/i.test(value.color)) {
      throw new Error("Mouse trail color must be a six-digit hex color.");
    }
    MouseTrailConfigSerializer._validateInteger(value.width, 1, 24, "width");
    MouseTrailConfigSerializer._validateInteger(value.duration, 100, 2000, "duration");
    MouseTrailConfigSerializer._validateInteger(value.opacity, 10, 100, "opacity");
    ValidateUtils.ensureBoolean(value.hasParticles, "Mouse trail hasParticles must be a boolean.");
  }

  private static _validateInteger(value: unknown, minimum: number, maximum: number, name: string): void {
    if (typeof value !== "number" || !Number.isSafeInteger(value) || value < minimum || value > maximum) {
      throw new Error(`Mouse trail ${name} must be an integer from ${minimum} to ${maximum}.`);
    }
  }

  private static readonly _DEFAULT: MouseTrailConfig = {
    isEnabled: false,
    shouldForceUac: true,
    triggerMode: "always",
    triggerKey: "ControlLeft",
    color: "#ff6b8e",
    width: 6,
    duration: 700,
    opacity: 90,
    hasParticles: true,
  };
}

export const mouseTrailConfigSerializer = new MouseTrailConfigSerializer();