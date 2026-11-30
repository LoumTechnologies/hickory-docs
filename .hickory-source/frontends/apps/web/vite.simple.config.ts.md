<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Build the small browser frontend independently

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

Reuse the existing development proxy and test configuration for Simple Browser's build and preview.

## Serve the optional Rust editor with Simple Browser

When Rust and its WebAssembly standard library are available, build the
editor from the workspace lockfile and put the result beside the browser
bundle. Give the production asset a content hash so an older cached
binary cannot follow a fresh bundle. The development server builds on
the first request for the editor, leaving ordinary startup off that path.

A build without the target keeps the standard editor available. A caller
can also supply an absolute or working-directory-relative archive with
`HICKORY_SIMPLE_RUST_WASM`. Check that archive's exports before offering
it to the browser so a wrong or outdated file fails at the build boundary.
The opt-in address uses `?source-editor=rust`.

A host that opens registered-document rooms can opt in at build or server
startup with `HICKORY_SIMPLE_RUST_ROOM=1`. Build the Yrs variant separately
and generate its JavaScript imports with the wasm-bindgen CLI version in
the workspace lockfile. Publish a manifest pointing to the matched glue
and WASM. Production keeps both under one content-hashed directory so the
glue can resolve its binary relative to itself. A normal build contains
only the plain editor, and room availability makes no changes to the
plain-file Save route.

<ui:copy id="simple-de070d2bb6-0">
import { defineConfig, mergeConfig } from "vitest/config";
import type { Plugin } from "vite";
import { execFile } from "node:child_process";
import { createHash } from "node:crypto";
import { mkdtemp, readFile, readdir, rm } from "node:fs/promises";
import { tmpdir } from "node:os";
import { resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { promisify } from "node:util";
import base from "./vite.config";

const run = promisify(execFile);
const root = fileURLToPath(new URL("../../", import.meta.url));
const wasmTarget = "wasm32-unknown-unknown";
const devAsset = "hick_editor.wasm";
const roomManifest = "hick_editor_room.json";
const roomGlue = "hick_editor.js";
const roomBinary = "hick_editor_bg.wasm";

type BrowserAsset = { path: string; bytes: Uint8Array; contentType: string };
const wasmType = "application/wasm";

function absent(error: unknown) {
  return (error as NodeJS.ErrnoException).code === "ENOENT";
}

async function canBuildRustEditor() {
  try {
    const { stdout } = await run("rustc", ["--print", "target-libdir", "--target", wasmTarget], { cwd: root });
    const files = await readdir(stdout.trim());
    return files.some(name => name.startsWith("libstd-") && name.endsWith(".rlib"));
  } catch {
    return false;
  }
}

async function buildRustEditor(collaboration: boolean) {
  if (!await canBuildRustEditor()) return;
  const target = resolve(root, process.env.CARGO_TARGET_DIR || "target/editor-browser",
    collaboration ? "room" : "");
  try {
    await run("cargo", ["rustc", "--release", "--locked", "-p", "hick-editor", "--features",
      collaboration ? "ffi,collaboration" : "ffi", "--target", wasmTarget, "--target-dir", target,
      "--lib", "--crate-type", "cdylib"], { cwd: root });
  } catch (error) {
    if (absent(error)) return;
    throw error;
  }
  return resolve(target, wasmTarget, "release", devAsset);
}

function verifyExports(bytes: Uint8Array, required: readonly string[]) {
  const exports = WebAssembly.Module.exports(new WebAssembly.Module(bytes));
  if (!required.every(name => exports.some(item => item.kind === "function" && item.name === name))) {
    throw new Error("The WebAssembly archive does not provide the current Rust editor API.");
  }
}

async function loadRustEditorAsset() {
  const supplied = process.env.HICKORY_SIMPLE_RUST_WASM;
  const archive = supplied ? resolve(supplied) : await buildRustEditor(false);
  if (!archive) return;
  const bytes = await readFile(archive);
  verifyExports(bytes, ["hick_editor_open", "hick_editor_snapshot", "hick_editor_wasm_replace_many"]);
  return bytes;
}

async function loadRoomAssets(production: boolean): Promise<BrowserAsset[]> {
  const archive = await buildRustEditor(true);
  if (!archive) throw new Error("The optional Rust room requires Cargo and the wasm32-unknown-unknown Rust target.");
  const work = await mkdtemp(resolve(tmpdir(), "hickory-rust-room-"));
  try {
    try {
      await run("wasm-bindgen", ["--target", "web", "--no-typescript", "--out-dir", work, archive], { cwd: root });
    } catch (error) {
      if (absent(error)) throw new Error("The optional Rust room requires the wasm-bindgen CLI version pinned in Cargo.lock.");
      throw error;
    }
    const [glue, wasm] = await Promise.all([readFile(resolve(work, roomGlue)), readFile(resolve(work, roomBinary))]);
    verifyExports(wasm, ["hick_editor_replica_open", "hick_editor_replica_apply", "hick_editor_replica_vector",
      "hick_editor_replica_replace_utf16_many", "hick_editor_wasm_same_text", "hick_editor_wasm_apply_changes",
      "hick_editor_replica_open_with_history", "hick_editor_replica_can_replay_history", "hick_editor_wasm_replay_history"]);
    const directory = production
      ? "assets/hick_editor_room-" + createHash("sha256").update(glue).update(wasm).digest("hex").slice(0, 20)
      : "hick_editor_room";
    const module = directory + "/" + roomGlue;
    return [
      { path: roomManifest, bytes: new TextEncoder().encode(JSON.stringify({ version: 1, module })), contentType: "application/json" },
      { path: module, bytes: glue, contentType: "text/javascript" },
      { path: directory + "/" + roomBinary, bytes: wasm, contentType: wasmType },
    ];
  } finally {
    await rm(work, { recursive: true, force: true });
  }
}

function serveRustEditorAssets(roomEnabled: boolean): Plugin {
  let archive: ReturnType<typeof loadRustEditorAsset> | undefined;
  let room: ReturnType<typeof loadRoomAssets> | undefined;
  return {
    name: "hickory-serve-rust-editor",
    configureServer(server) {
      server.middlewares.use((request, response, next) => {
        const path = request.url?.split("?", 1)[0].slice(1);
        const isRoom = path === roomManifest || path === "hick_editor_room/" + roomGlue || path === "hick_editor_room/" + roomBinary;
        if (path !== devAsset && !isRoom) { next(); return; }
        if (request.method !== "GET" && request.method !== "HEAD") {
          response.writeHead(405, { Allow: "GET, HEAD" }).end();
          return;
        }
        const selected = isRoom
          ? roomEnabled ? (room ??= loadRoomAssets(false)).then(files => files.find(file => file.path === path)) : Promise.resolve(undefined)
          : (archive ??= loadRustEditorAsset()).then(bytes => bytes && { path, bytes, contentType: wasmType });
        void selected.then(file => {
          if (response.destroyed) return;
          if (!file) { response.writeHead(404).end(); return; }
          response.writeHead(200, { "Content-Type": file.contentType, "Content-Length": file.bytes.length,
            "Cache-Control": "no-cache" }).end(request.method === "HEAD" ? undefined : file.bytes);
        }, error => {
          if (isRoom) room = undefined;
          else archive = undefined;
          server.config.logger.warn("Rust editor asset unavailable. " + String(error));
          if (!response.destroyed) response.writeHead(503).end();
        });
      });
    },
  };
}

export default defineConfig(async options => {
  const roomEnabled = process.env.HICKORY_SIMPLE_RUST_ROOM === "1";
  const serving = options.command === "serve";
  const bytes = serving ? undefined : await loadRustEditorAsset();
  const asset = bytes ? "assets/hick_editor-" + createHash("sha256").update(bytes).digest("hex").slice(0, 20) + ".wasm" : "";
  const files = !serving && roomEnabled ? await loadRoomAssets(true) : [];
  if (bytes) files.push({ path: asset, bytes, contentType: wasmType });
  const packaging: Plugin = {
    name: "hickory-package-rust-editor",
    generateBundle() {
      for (const { path, bytes } of files) this.emitFile({ type: "asset", fileName: path, source: bytes });
    },
  };
  return mergeConfig(base(options), {
    define: { "import.meta.env.VITE_HICKORY_RUST_EDITOR_ASSET": JSON.stringify(serving ? devAsset : asset) },
    plugins: [serving ? serveRustEditorAssets(roomEnabled) : packaging],
    build: { outDir: "dist-simple", rollupOptions: { input: ["index.html", "simple.html"] } },
  });
});
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="apps/web/vite.simple.config.ts"><ui:paste select="#simple-de070d2bb6-0"/></ui:file>

</ui:doc>
