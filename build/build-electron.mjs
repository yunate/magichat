import { build } from "esbuild";
import { rm } from "node:fs/promises";
import path from "node:path";
import { fileURLToPath } from "node:url";

const projectRoot = path.resolve(path.dirname(fileURLToPath(import.meta.url)), "..");
const outputRoot = path.join(projectRoot, "dist-electron");

await rm(outputRoot, { recursive: true, force: true });

const sharedOptions = {
  bundle: true,
  external: ["electron", "node-pty", "koffi"],
  format: "cjs",
  logLevel: "info",
  minify: false,
  platform: "node",
  sourcemap: true,
  target: "node20",
};

await Promise.all([
  build({
    ...sharedOptions,
    entryPoints: [path.join(projectRoot, "main", "src", "index.ts")],
    outfile: path.join(outputRoot, "main", "index.js"),
  }),
  build({
    ...sharedOptions,
    entryPoints: [path.join(projectRoot, "main", "src", "preload", "index.ts")],
    outfile: path.join(outputRoot, "preload", "index.js"),
  }),
  build({
    ...sharedOptions,
    entryPoints: [path.join(projectRoot, "main", "src", "backend", "index.ts")],
    outfile: path.join(outputRoot, "backend", "index.js"),
  }),
  build({
    ...sharedOptions,
    entryPoints: [path.join(projectRoot, "main", "src", "uacBroker", "index.ts")],
    outfile: path.join(outputRoot, "uac-broker", "index.js"),
  }),
]);
