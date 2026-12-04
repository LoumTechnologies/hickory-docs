import assert from "node:assert/strict";
import { execFile, spawn } from "node:child_process";
import { once } from "node:events";
import { mkdir, readFile, writeFile, rm } from "node:fs/promises";
import { join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { promisify } from "node:util";
import { createServer as createHttpServer } from "node:http";
import { createHash } from "node:crypto";
import { chromium, firefox, webkit } from "playwright";
import { createServer } from "vite";

const [, , archive, output, engine = "chromium"] = process.argv;
const browserType = new Map([["chromium", chromium], ["firefox", firefox], ["webkit", webkit]]).get(engine);
assert(archive && output && browserType, "Usage: node verify.mjs EDITOR_WASM NEW_OUTPUT_DIRECTORY [chromium|firefox|webkit]");
function binaryFlag(name) {
  const raw = process.env[name];
  assert(raw === undefined || raw === "" || raw === "0" || raw === "1", `${name} must be 0 or 1.`);
  return raw === "1";
}
const uiPort = process.env.HICKORY_RUST_ROOM_UI_PORT ?? "0";
assert(/^(0|[1-9][0-9]*)$/.test(uiPort) && Number(uiPort) <= 65535,
  "HICKORY_RUST_ROOM_UI_PORT must be an integer from 0 through 65535.");
const replayConfig = Object.freeze({
  systemClipboard: binaryFlag("HICKORY_RUST_SYSTEM_CLIPBOARD_ONLY"),
  verticalRange: binaryFlag("HICKORY_RUST_VERTICAL_RANGE_ONLY"),
  benchmark: binaryFlag("HICKORY_RUST_BENCHMARK_ONLY"),
  accessibility: binaryFlag("HICKORY_RUST_ACCESSIBILITY_ONLY"),
  keyUndo: binaryFlag("HICKORY_RUST_KEY_UNDO_ONLY"),
  roomHistory: binaryFlag("HICKORY_RUST_ROOM_HISTORY_ONLY"),
  roomCodeContext: binaryFlag("HICKORY_RUST_ROOM_CODE_CONTEXT_ONLY"),
  uiPort: Number(uiPort),
});
await mkdir(output);
const wasm = await readFile(archive);
const project = new URL("../../../../examples/projects/blazor-todos/README.md", import.meta.url);
const demo = await readFile(project, "utf8");
const roomCodeContextOnly = replayConfig.roomCodeContext;
const roomHistoryOnly = replayConfig.roomHistory;
const packagedFixture = roomCodeContextOnly || roomHistoryOnly;
const roomCodeAssets = new Map();
if (packagedFixture) {
  const bindings = process.env.HICKORY_RUST_ROOM_BINDINGS;
  const binary = process.env.HICKORY_RUST_ROOM_WASM;
  assert(bindings && binary, "Supply the packaged room's generated bindings and Wasm.");
  roomCodeAssets.set("/hick_editor_room.json", ["application/json",
    JSON.stringify({ version: 1, module: "hick_editor_room/hick_editor.js" })]);
  roomCodeAssets.set("/hick_editor_room/hick_editor.js", ["text/javascript", await readFile(bindings)]);
  roomCodeAssets.set("/hick_editor_room/hick_editor_bg.wasm", ["application/wasm", await readFile(binary)]);
}
const http = createHttpServer();
const cacheDir = resolve(output, "vite-cache");
const vite = await createServer({
  configFile: false,
  root: fileURLToPath(new URL(".", import.meta.url)),
  cacheDir,
  // Compile the fixture's React dependencies before comparing any screenshots.
  optimizeDeps: { noDiscovery: true, include: ["react", "react-dom", "react-dom/client", "react/jsx-dev-runtime"] },
  plugins: packagedFixture ? [{
    name: "room-code-wrap-fixture-assets",
    configureServer(server) {
      server.middlewares.use((request, response, next) => {
        const asset = roomCodeAssets.get(request.url?.split("?", 1)[0]);
        if (!asset) { next(); return; }
        response.writeHead(200, { "Content-Type": asset[0] }).end(asset[1]);
      });
    },
  }] : [],
  server: { middlewareMode: true, hmr: { server: http } },
});
http.on("request", vite.middlewares);
await new Promise((resolve, reject) => {
  http.once("error", reject);
  http.listen(replayConfig.uiPort, "127.0.0.1", () => {
    http.off("error", reject);
    resolve();
  });
}).catch(async error => { await vite.close(); await rm(cacheDir, { recursive: true, force: true }); throw error; });
const url = `http://127.0.0.1:${http.address().port}/`;
let browser, clipboardDisplay;
const nativeCompare = process.env.HICKORY_RUST_ROOM_NATIVE_COMPARE;
const roomOnly = process.env.HICKORY_RUST_ROOM_ONLY === "1";

try {
  if (replayConfig.systemClipboard) {
    const xvfb = process.env.HICKORY_RUST_XVFB;
    assert(xvfb, "Supply HICKORY_RUST_XVFB for a private system-clipboard display.");
    clipboardDisplay = spawn(xvfb, ["-displayfd", "3", "-screen", "0", "1280x900x24", "-nolisten", "tcp"],
      { stdio: ["ignore", "ignore", "pipe", "pipe"] });
    clipboardDisplay.stderr.resume();
    process.env.DISPLAY = await new Promise((resolve, reject) => {
      clipboardDisplay.once("error", reject);
      clipboardDisplay.once("exit", code => reject(new Error(`Private clipboard display exited ${code}`)));
      clipboardDisplay.stdio[3].once("data", data => {
        const display = data.toString().trim();
        if (!/^\d+$/.test(display)) reject(new Error("Invalid private Xvfb display number"));
        else resolve(":" + display);
      });
    });
    delete process.env.WAYLAND_DISPLAY;
    process.env.GDK_BACKEND = "x11";
    process.env.XDG_SESSION_TYPE = "x11";
    process.env.MOZ_ENABLE_WAYLAND = "0";
  }
  browser = replayConfig.benchmark ? undefined : await browserType.launch({ headless: !replayConfig.systemClipboard,
    env: replayConfig.systemClipboard ? { ...process.env } : undefined,
    args: replayConfig.systemClipboard && engine === "chromium" ? ["--ozone-platform=x11"] : undefined });
  if (replayConfig.systemClipboard) await verifySystemClipboard();
  else if (replayConfig.benchmark) await verifyBenchmarks();
  else if (replayConfig.verticalRange) await verifyVerticalRange();
  else if (replayConfig.accessibility) await verifyAccessibility();
  else if (process.env.HICKORY_RUST_NATIVE_REPLAY_ONLY === "1") await verifyNativeReplay();
  else if (roomHistoryOnly) await verifyKeyUndo();
  else if (replayConfig.keyUndo) await verifyKeyUndo();
  else if (process.env.HICKORY_RUST_WRAPPED_POINTER_ONLY === "1") await verifyWrappedPointer();
  else if (process.env.HICKORY_RUST_DROP_ONLY === "1") await verifyTextMove();
  else if (process.env.HICKORY_RUST_PROSE_EDIT_ONLY === "1") {
    await verifyProseEdit();
    await verifyProseComposition();
  }
  else if (process.env.HICKORY_RUST_LARGE_INPUT_ONLY === "1") await verifyLargeInput();
  else if (process.env.HICKORY_RUST_INCREMENTAL_OPEN_ONLY === "1") await verifyIncrementalOpen();
  else if (process.env.HICKORY_RUST_WRAP_FONT_ONLY === "1") await verifyWrapFontSize();
  else if (process.env.HICKORY_RUST_WRAP_SCROLL_ONLY === "1") await verifyDeferredWrapScroll();
  else if (process.env.HICKORY_RUST_WRAP_PRIORITY_ONLY === "1") await verifyWrapPriority();
  else if (process.env.HICKORY_RUST_WRAP_ADJACENT_ONLY === "1") await verifyAdjacentWrappedLines();
  else if (process.env.HICKORY_RUST_WRAP_LIMIT_ONLY === "1") await verifyProjectedWrapLimit();
  else if (process.env.HICKORY_RUST_WRAP_OVERSCAN_ONLY === "1") await verifyWrappedOverscan();
  else if (process.env.HICKORY_RUST_WRAP_REUSE_ONLY === "1") await verifyWindowedWrapReuse();
  else if (roomCodeContextOnly) await verifyLargeCodeContext(true);
  else if (process.env.HICKORY_RUST_LARGE_CODE_CONTEXT_ONLY === "1") await verifyLargeCodeContext();
  else if (process.env.HICKORY_RUST_CODE_CONTEXT_ONLY === "1") await verifyCodeContext();
  else if (process.env.HICKORY_RUST_WRAP_ONLY === "1") await verifyWrapping();
  else {
    if (!nativeCompare && !roomOnly) {
      await verifyBrowser();
      await verifyCodeContext();
      await verifyLargeCodeContext();
    }
    if (nativeCompare || roomOnly || process.env.HICKORY_RUST_ROOM_ORIGIN) await verifyRoom();
  }
} finally {
  try {
    await browser?.close();
    await vite.close();
    await new Promise((resolve, reject) => http.close(error => error ? reject(error) : resolve()));
    await rm(cacheDir, { recursive: true, force: true });
  } finally {
    if (clipboardDisplay) {
      if (clipboardDisplay.pid && clipboardDisplay.exitCode === null && clipboardDisplay.signalCode === null) {
        const exited = once(clipboardDisplay, "exit"); clipboardDisplay.kill("SIGTERM"); await exited;
      }
      await writeFile(join(output, "display-cleanup.json"), JSON.stringify({ pid: clipboardDisplay.pid,
        exitCode: clipboardDisplay.exitCode, signal: clipboardDisplay.signalCode }, null, 2));
    }
  }
}

async function verifyProseEdit() {
  const source = "aa bb\r\ncc dddd\neeeeee\r\n\r\nThe next paragraph.";
  const page = await open("wrap-paragraph", source, 420);
  try {
    const field = page.getByRole("textbox", { name: "Source editor" });
    const [modifier] = await wholeDocumentKeys(page);
    const read = () => page.evaluate(() => window.editorFixture.read(true));
    const original = "aa bb cc dddd eeeeee\n\nThe next paragraph.";
    await assertProjected(field, original);
    await field.focus();
    await field.evaluate(input => {
      const at = input.value.indexOf("cc") + 1;
      input.setSelectionRange(at, at);
    });
    await page.keyboard.insertText("X");
    const edited = source.replace("cc", "cXc");
    assert.equal(await read(), edited);
    assert.equal(await field.inputValue(), original.replace("cc", "cXc"));
    assert.equal(await field.evaluate(node => node.value.slice(node.selectionStart - 1, node.selectionStart + 1)), "Xc");
    await field.press(`${modifier}+z`);
    assert.equal(await read(), source);
    assert.equal(await field.inputValue(), original);
    await field.press(`${modifier}+Shift+z`);
    assert.equal(await read(), edited);
    assert.equal(await field.inputValue(), original.replace("cc", "cXc"));
    await field.press("Enter");
    assert.equal(await read(), edited.replace("cXc", "cX\r\nc"));
    assert.equal(await field.inputValue(), original.replace("cc", "cX c"));
    // An edit in the next paragraph must not drop the first paragraph's layout.
    await field.evaluate(input => input.setSelectionRange(input.value.length, input.value.length));
    await field.press("Enter");
    assert.ok((await field.inputValue()).startsWith(original.replace("cc", "cX c")));
    assert.ok((await read()).endsWith("The next paragraph.\r\n"));

    console.log(`${engine}: retained a folded paragraph during typing, Undo and Redo, and kept it joined when Enter inserted a soft break.`);
  } finally {
    await page.close();
  }
}

async function verifyProseComposition() {
  const source = "aa bb\r\n  cc dddd\neeeeee\r\n\r\nThe next paragraph.";
  const projected = "aa bb   cc dddd eeeeee\n\nThe next paragraph.";
  const page = await open("wrap-paragraph", source, 420);
  try {
    const field = page.getByRole("textbox", { name: "Source editor" });
    const [modifier] = await wholeDocumentKeys(page);
    const read = () => page.evaluate(() => window.editorFixture.read(true));
    const at = "aa bb".length;
    await assertProjected(field, projected);
    await field.focus();
    await field.evaluate((input, at) => input.setSelectionRange(at, at), at);
    const native = engine === "chromium" ? await page.context().newCDPSession(page) : undefined;
    if (!native) await field.evaluate(input => input.dispatchEvent(new CompositionEvent("compositionstart")));
    let previous = "";
    for (const candidate of ["候補", "  "]) {
      if (native) {
        await native.send("Input.imeSetComposition", { text: candidate, selectionStart: candidate.length, selectionEnd: candidate.length });
      } else {
        await field.evaluate((input, { candidate, at, previous }) => {
          const options = { bubbles: true, data: candidate, inputType: "insertCompositionText", isComposing: true };
          input.dispatchEvent(new InputEvent("beforeinput", options));
          input.setRangeText(candidate, at, at + previous.length, "end");
          input.dispatchEvent(new InputEvent("input", options));
        }, { candidate, at, previous });
      }
      previous = candidate;
      assert.equal(await read(), source, "the source revision must stay private during composition");
      assert.equal(await field.inputValue(), projected.slice(0, at) + candidate + projected.slice(at));
    }
    if (native) await native.send("Input.insertText", { text: previous });
    else await field.evaluate((input, data) => input.dispatchEvent(new CompositionEvent("compositionend", { data })), previous);
    const edited = source.slice(0, at) + previous + source.slice(at);
    assert.equal(await read(), edited, "composition must insert before the authored CRLF");
    await field.press(`${modifier}+z`);
    assert.equal(await read(), source, "one undo removes the entire composition");
    assert.equal(await field.evaluate(input => input.selectionStart), at);
    assert.equal(await field.inputValue(), projected);
    const canceledAt = projected.indexOf("cc");
    await field.evaluate((input, start) => {
      input.setSelectionRange(start, start + 2, "backward");
      input.dispatchEvent(new InputEvent("beforeinput", { bubbles: true, data: null, inputType: "deleteByComposition", isComposing: true }));
      input.setRangeText("", start, start + 2, "end");
      input.dispatchEvent(new InputEvent("input", { bubbles: true, data: null, inputType: "deleteByComposition", isComposing: true }));
    }, canceledAt);
    assert.equal(await read(), source, "pre-compositionstart deletion must remain private");
    await field.evaluate((input, start) => {
      input.dispatchEvent(new CompositionEvent("compositionstart", { data: "cc" }));
      input.setRangeText("u20ac", start, start, "end");
      input.dispatchEvent(new InputEvent("input", { bubbles: true, data: "u20ac", inputType: "insertCompositionText", isComposing: true }));
    }, canceledAt);
    assert.equal(await read(), source, "a selected preedit must remain private");
    await field.evaluate((input, start) => {
      // Chromium/IBus clears its selected draft before reporting cancellation.
      input.setRangeText("", start, start + "u20ac".length, "end");
      input.dispatchEvent(new InputEvent("input", { bubbles: true, data: null, inputType: "insertCompositionText", isComposing: true }));
      input.dispatchEvent(new CompositionEvent("compositionend", { data: "" }));
    }, canceledAt);
    assert.equal(await read(), source, "cancellation must not commit the native selected-text deletion");
    assert.equal(await field.inputValue(), projected);
    assert.deepEqual(await field.evaluate(input => [input.selectionStart, input.selectionEnd, input.selectionDirection]),
      [canceledAt, canceledAt + 2, "backward"], "cancellation restores the directed selection");
    await field.press(`${modifier}+Shift+z`);
    assert.equal(await read(), edited, "cancellation must preserve the existing redo branch");
    await field.press(`${modifier}+z`);
    assert.equal(await read(), source);
    console.log(`${engine}: ${native ? "native" : "replayed"} composition kept folded CRLF source private until a single exact commit and Undo.`);
  } finally {
    await page.close();
  }
}

async function verifyIncrementalOpen() {
  const page = await open("native", "");
  try {
    const result = await page.evaluate(async (demo) => {
      const { loadEditor } = await import("/buffer.ts");
      const open = await loadEditor(await (await fetch("/fixture-editor.wasm")).arrayBuffer());
      const chunk = 128 * 1024;
      // Split before a four-byte scalar, then across a CRLF. The shortened
      // first chunk places the next boundary immediately after the CR.
      const expected = "a".repeat(chunk - 1) + "🌲" + "b".repeat(chunk - 5) + "\r\n" + demo.repeat(256);
      const bytes = new TextEncoder().encode(expected);
      const originalClock = performance.now;
      let tick = 0;
      performance.now = () => tick += 5;
      try {
        let cancelled = false;
        setTimeout(() => { cancelled = true; }, 0);
        const partial = await open.incremental(bytes, () => cancelled);
        partial?.close();

        let yielded = false;
        setTimeout(() => { yielded = true; }, 0);
        const document = await open.incremental(bytes, () => false);
        const snap = document.snapshot();
        const original = open(bytes);
        const baseline = original.snapshot();
        try {
          return { cancelled: cancelled && !partial, yielded,
            exact: snap.read({ start: 0, end: snap.length }) === expected,
            lineIndex: JSON.stringify(snap.line(1)) === JSON.stringify(baseline.line(1)) && snap.lines === baseline.lines };
        } finally {
          baseline.close();
          original.close();
          snap.close();
          document.close();
        }
      } finally {
        performance.now = originalClock;
      }
    }, demo);
    assert.deepEqual(result, { cancelled: true, yielded: true, exact: true, lineIndex: true });
    console.log(engine + ": incremental open yielded, cancelled a partial index, and preserved source and line offsets.");
  } finally {
    await page.close();
  }
}

async function verifyLargeInput() {
  const prefix = "Authored café 🐝\r\n".repeat(3_000);
  const source = prefix + "TAIL";
  const payload = "replacement 😀\r\n".repeat(3_000);
  const page = await open("rust", source);
  try {
    const field = page.getByRole("textbox", { name: "Source editor" });
    const [modifier, , endKey] = await wholeDocumentKeys(page);
    await field.press(`${modifier}+${endKey}`);
    await page.waitForFunction(() => document.querySelector("textarea").value.endsWith("TAIL"));
    await field.evaluate(input => {
      input.setSelectionRange(input.value.length - 4, input.value.length);
      const events = [];
      window.largeInputEvents = events;
      for (const type of ["beforeinput", "input"]) {
        input.addEventListener(type, event => events.push({ type, kind: event.inputType,
          trusted: event.isTrusted, cancelable: event.cancelable, units: input.value.length }), true);
      }
    });
    await page.keyboard.insertText(payload);
    const events = await page.evaluate(() => window.largeInputEvents);
    const before = events.find(event => event.type === "beforeinput" && event.trusted);
    assert.ok(before, JSON.stringify(events));
    if (before.cancelable) {
      assert.equal(before.kind, "insertText");
      assert.ok(!events.some(event => event.type === "input"), "Rust prevents the oversized native insertion");
    } else {
      // Firefox's automation inserts through the native composition pathway.
      assert.equal(before.kind, "insertCompositionText");
      assert.ok(events.some(event => event.type === "input" && event.trusted));
    }
    assert.ok(events.every(event => event.units <= 32_768), JSON.stringify(events));
    assert.ok(await field.evaluate(input => input.value.length <= 32_768));
    assert.ok(await page.evaluate(() => window.editorFixture.read(true)) === prefix + payload,
      "committed insertion must preserve all Unicode and CRLF bytes");
    await field.press(`${modifier}+z`);
    assert.ok(await page.evaluate(() => window.editorFixture.read(true)) === source, "Undo restores the exact source");
    assert.equal(await field.evaluate(input => input.value.slice(input.selectionStart, input.selectionEnd)), "TAIL");
    console.log(`${engine}: oversized ${before.kind} kept exact source and Undo, with a bounded textarea at observed events.`);
  } finally {
    await page.close();
  }
}

async function verifyWrapFontSize() {
  const source = 'render(first, "quoted, 😀 intact", next); '.repeat(32) + "exactTail";
  for (const mode of ["wrap-prose", "wrap-code"]) {
    const page = await open(mode, source, 420);
    try {
      const field = page.locator("textarea");
      await page.waitForFunction(() => document.querySelector("textarea").value.split("\n").length > 12);
      const baseline = await field.evaluate(input => {
        input.focus({ preventScroll: true });
        input.setSelectionRange(7, 12, "backward");
        return { text: input.value, width: input.clientWidth, direction: input.selectionDirection };
      });
      await field.evaluate(input => input.closest(".rust-editor").style.setProperty("--rust-editor-font-size", "10px"));
      await page.waitForFunction(rows => {
        const count = document.querySelector("textarea").value.split("\n").length;
        return count > 1 && count < rows;
      }, baseline.text.split("\n").length);
      const read = () => field.evaluate(input => ({ text: input.value, width: input.clientWidth,
        selected: input.value.slice(input.selectionStart, input.selectionEnd), direction: input.selectionDirection }));
      const smaller = await read();
      assert.equal(smaller.width, baseline.width);
      assert.ok(smaller.text.split("\n").length > 1);
      assert.equal(smaller.selected, "first");
      assert.equal(smaller.direction, baseline.direction);
      await field.evaluate(input => input.closest(".rust-editor").style.removeProperty("--rust-editor-font-size"));
      await page.waitForFunction(text => document.querySelector("textarea").value === text, baseline.text);
      assert.deepEqual(await read(), { ...baseline, selected: "first" });
      assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
    } finally {
      await page.close();
    }
  }
  console.log(`${engine}: prose and code rewrapped at fixed width, restored the original seams, and kept the directed selection and source.`);
  await verifyWrapReadingAnchor();
}

async function verifyWrapReadingAnchor() {
  const words = Array.from({ length: 130 }, (_, i) => `word${String(i).padStart(3, "0")}`);
  const paragraph = Array.from({ length: 10 }, (_, row) => words.slice(row * 13, row * 13 + 13).join(" ")).join("\r\n");
  const source = paragraph + "\r\n\r\n" + "Following authored line.\r\n".repeat(30);
  const page = await open("wrap-paragraph", source, 380);
  try {
    const field = page.locator("textarea");
    await page.waitForFunction(expected => document.querySelector("textarea").value.split("\n\n")[0]
      .trim().split(/\s+/).join(" ") === expected, words.join(" "));
    const position = () => field.evaluate(input => {
      const viewport = input.closest(".rust-editor");
      const top = viewport.scrollTop - input.offsetTop;
      return { text: input.value, row: input.value.split("\n")[Math.floor(top / 18)], inset: top % 18 };
    });
    await field.evaluate(input => { input.closest(".rust-editor").scrollTop = 18 * 13 + 5; });
    const reflow = async change => {
      const original = await position();
      const anchor = original.row.trim().split(/\s+/)[0];
      assert.match(anchor, /^word\d{3}$/);
      assert.equal(original.inset, 5);
      await change();
      await page.waitForFunction(text => document.querySelector("textarea").value !== text, original.text);
      const next = await position();
      assert.ok(next.row.trim().split(/\s+/).includes(anchor), `Expected ${anchor} at the top after reflow, got ${next.row}`);
      assert.equal(next.inset, original.inset);
    };
    await reflow(() => field.evaluate(input => input.closest(".rust-editor").style.setProperty("--rust-editor-font-size", "10px")));
    await reflow(() => page.setViewportSize({ width: 300, height: 216 }));
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
    console.log(`${engine}: a scrolled, folded paragraph kept its top source word and pixel inset after font and width changes.`);
  } finally {
    await page.close();
  }
}

async function verifyDeferredWrapScroll() {
  const long = 'render(first, "quoted, 🐝 intact", /* protected */ next); '.repeat(1800);
  assert.ok(long.length > 32_768);
  const following = Array.from({ length: 120 }, (_, i) => `Authored row ${i + 1}`).join("\r\n");
  const source = long + "\r\n" + following;
  const page = await open("wrap-code", source, 420);
  try {
    const field = page.locator("textarea");
    await page.waitForFunction(() => Array.from(document.querySelectorAll(".rust-editor-caret-measure"))
      .some(node => node.style.position === "fixed" && node.textContent.length > 512));
    const initial = await field.evaluate(input => {
      const viewport = input.closest(".rust-editor");
      const height = viewport.scrollHeight;
      viewport.scrollTop = 40 * 18 + 5;
      return height;
    });
    const start = performance.now();
    await page.waitForFunction(() => {
      const input = document.querySelector("textarea");
      return input.value.includes("Authored row 40\n") && input.closest(".rust-editor").scrollTop === 725;
    });
    await page.waitForFunction(height => document.querySelector(".rust-editor").scrollHeight > height + 1000,
      initial, { timeout: 25_000 });
    const elapsed = performance.now() - start;
    const reading = await field.evaluate(input => {
      const viewport = input.closest(".rust-editor");
      const y = viewport.scrollTop - input.offsetTop;
      return { row: input.value.split("\n")[Math.floor(y / 18)], inset: y % 18, units: input.value.length };
    });
    assert.deepEqual({ row: reading.row, inset: reading.inset }, { row: "Authored row 40", inset: 5 });
    assert.ok(reading.units <= 32_768);
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
    console.log(`${engine}: wrapped ${long.length} code units in ${Math.round(elapsed)} ms and preserved the source row and inset below.`);
  } finally {
    await page.close();
  }
}

async function verifyWrapPriority() {
  const first = 'firstRender(first, "quoted, 🐝 intact", /* protected */ next); '.repeat(1800);
  const second = "secondRender(alpha, beta, gamma, delta); ".repeat(900);
  const source = [first, ...Array.from({ length: 70 }, (_, i) => `Spacer ${i}`), second,
    ...Array.from({ length: 30 }, (_, i) => `Tail ${i}`)].join("\r\n");
  const destination = 71 * 18 + 3;
  const page = await open("wrap-code", source, 420, page => page.addInitScript(destination => {
    const observe = new MutationObserver(records => {
      for (const { target, addedNodes } of records) {
        if (!(target instanceof HTMLElement) || target.style.position !== "fixed"
          || !target.classList.contains("rust-editor-caret-measure")) continue;
        if (!Array.from(addedNodes).some(node => node.textContent.includes("firstRender("))) continue;
        target.closest(".rust-editor").scrollTop = destination;
        window.didSwitchWrapLine = true;
        observe.disconnect();
        break;
      }
    });
    observe.observe(document, { subtree: true, childList: true });
  }, destination));
  try {
    const field = page.locator("textarea");
    await page.waitForFunction(() => window.didSwitchWrapLine === true);
    const wrapped = marker => page.waitForFunction(marker => {
      const input = document.querySelector("textarea");
      return input.value.startsWith(marker) && input.value.split("\n").length > 20;
    }, marker, { timeout: 25_000 });
    await wrapped("secondRender(");
    assert.equal(await field.evaluate(input => input.closest(".rust-editor").scrollTop), destination,
      "An offscreen line published its extra height before the newly visible line finished.");
    assert.ok(await field.evaluate(input => input.value.length <= 32_768));
    await field.evaluate(input => { input.closest(".rust-editor").scrollTop = 0; });
    await wrapped("firstRender(");
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
    console.log(`${engine}: prioritized the newly visible long line and wrapped the canceled line when revisiting it.`);
  } finally {
    await page.close();
  }
}

async function verifyAdjacentWrappedLines() {
  const first = "firstRender(alpha, beta, gamma, delta); ".repeat(950);
  const second = "secondRender(alpha, beta, gamma, delta); ".repeat(950);
  const tail = Array.from({ length: 30 }, (_, i) => `Tail ${i}`);
  const source = [first, second, ...tail].join("\r\n");
  const page = await open("wrap-code", source, 420);
  try {
    const field = page.locator("textarea");
    await page.waitForFunction(() => document.querySelector("textarea").value.split("\n").length > 20);
    const before = await field.evaluate((input, remainingRows) => {
      const viewport = input.closest(".rust-editor");
      const height = viewport.scrollHeight;
      const destination = height - (remainingRows + 5) * 18 + 3;
      viewport.scrollTop = destination;
      return { height, destination };
    }, tail.length + 1);
    await page.waitForFunction(height => document.querySelector(".rust-editor").scrollHeight > height + 1000,
      before.height, { timeout: 15_000 });
    const layout = await field.evaluate((input, remainingRows) => {
      const viewport = input.closest(".rust-editor");
      const y = viewport.scrollTop - input.offsetTop;
      const rows = input.value.split("\n");
      const top = Math.floor(y / 18);
      const firstVisible = rows.slice(top, top + remainingRows);
      return { top: viewport.scrollTop, firstVisible, units: input.value.length };
    }, 12);
    assert.equal(layout.top, before.destination);
    assert.match(layout.firstVisible[0], /firstRender|gamma|delta/);
    assert.ok(layout.firstVisible.filter(row => row.includes("secondRender(")).length >= 3,
      JSON.stringify(layout.firstVisible));
    assert.ok(layout.units <= 32_768);
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
    console.log(`${engine}: laid out both neighboring oversized lines in the same bounded input window.`);
  } finally {
    await page.close();
  }
}

async function verifyProjectedWrapLimit() {
  const row = "render(alpha, beta, gamma, delta); ".repeat(28) + "🐝";
  const source = (row + "\r\n").repeat(78) + "Final 🐝 marker";
  const page = await open("wrap-code", source, 420);
  try {
    const field = page.locator("textarea");
    await page.waitForFunction(() => document.querySelector("textarea").value.includes("\n  "));
    const units = await field.evaluate(input => input.value.length);
    assert.ok(units > 30_000 && units <= 32_768, `Projected native window used ${units} UTF-16 units.`);
    const [modifier, , endKey] = await wholeDocumentKeys(page);
    await field.press(`${modifier}+${endKey}`);
    await page.waitForFunction(() => document.querySelector("textarea").value.endsWith("Final 🐝 marker"));
    await page.keyboard.insertText("!");
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source + "!");
    await field.press(`${modifier}+z`);
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
    console.log(`${engine}: kept the projected window within its native limit and preserved tail edit and undo.`);
  } finally {
    await page.close();
  }

  const oversized = row.repeat(52) + "Final 🐝 marker";
  const wide = await open("wrap-code", oversized, 3400);
  try {
    const field = wide.locator("textarea");
    await wide.setViewportSize({ width: 3400, height: 1100 });
    await wide.locator("#fixture").evaluate(root => { root.style.height = "100vh"; });
    await wide.waitForFunction(() => document.querySelector("textarea").value.split("\n").length > 50);
    const mounted = () => field.evaluate(input => ({ units: input.value.length, top: input.offsetTop }));
    const first = await mounted();
    assert.ok(first.units > 30_000 && first.units <= 32_768, `Projected oversized window used ${first.units} UTF-16 units.`);
    await field.evaluate(input => { input.closest(".rust-editor").scrollTop = 25 * 18 + 3; });
    await wide.waitForFunction(top => document.querySelector("textarea").offsetTop > top, first.top);
    assert.ok((await mounted()).units <= 32_768);
    assert.equal(await wide.evaluate(() => window.editorFixture.read(true)), oversized);
    console.log(`${engine}: a wide oversized line stayed bounded and mounted new rows at the projected edge.`);
  } finally {
    await wide.close();
  }
}

async function verifyWrappedOverscan() {
  const dense = "render(alpha, beta, gamma, delta); ".repeat(38);
  const targets = Array.from({ length: 30 }, (_, i) => `Target row ${i}`);
  const source = (dense + "\r\n").repeat(24) + targets.join("\r\n");
  assert.ok(source.length < 32_768, "The authored window must fit before wrap separators are counted.");
  const page = await open("wrap-code", source, 420);
  try {
    const field = page.locator("textarea");
    await page.waitForFunction(() => document.querySelector("textarea").value.includes("\n  "));
    const y = await field.evaluate((input, count) => {
      const viewport = input.closest(".rust-editor");
      const y = viewport.scrollHeight - count * 18 + 3;
      viewport.scrollTop = y;
      return y;
    }, targets.length);
    const top = await page.waitForFunction(() => {
      const input = document.querySelector("textarea");
      const viewport = input.closest(".rust-editor");
      const localY = viewport.scrollTop - input.offsetTop;
      const rows = input.value.split("\n");
      const first = Math.floor(localY / 18);
      return rows[first] === "Target row 0" && rows[first + 11] === "Target row 11"
        ? { scroll: viewport.scrollTop, inset: localY % 18, units: input.value.length } : null;
    }, undefined, { timeout: 6_000 });
    const { scroll, inset, units } = await top.jsonValue();
    assert.deepEqual({ scroll, inset }, { scroll: y, inset: 3 });
    assert.ok(units <= 32_768);
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
    await page.mouse.click(3, 8);
    await page.keyboard.insertText("!");
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source.replace("Target row 0", "!Target row 0"));
    const [modifier] = await wholeDocumentKeys(page);
    await field.press(`${modifier}+z`);
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
    console.log(`${engine}: mounted all visible rows when wrapped overscan filled the budget, then edited and restored the top row.`);
  } finally {
    await page.close();
  }
}

async function verifyWindowedWrapReuse() {
  const line = 'render(first, "quoted, 😀 intact", /* protected */ next); '.repeat(700) + "exactTail";
  const source = "Header\r\n" + line;
  const page = await open("wrap-code", source, 420);
  try {
    const field = page.locator("textarea");
    const [modifier, startKey, endKey] = await wholeDocumentKeys(page);
    const go = key => field.press(modifier + "+" + key);
    const wrappedAtTail = marker => page.waitForFunction(tail => {
      const input = document.querySelector("textarea");
      return input.value.endsWith(tail) && input.value.split("\n").length > 20
        && input.closest(".rust-editor").scrollTop > 1000;
    }, marker, { timeout: 25_000 });
    await go(endKey);
    await wrappedAtTail("exactTail");
    await field.evaluate(input => {
      const surface = input.closest(".rust-editor");
      const measuring = Array.from(surface.querySelectorAll(".rust-editor-caret-measure"))
        .find(node => node.style.position === "fixed");
      if (!measuring) throw new Error("The deferred measuring surface is missing");
      window.longWrapMeasurements = 0;
      new MutationObserver(records => {
        for (const record of records) {
          for (const node of record.addedNodes) {
            if (node.textContent.length > 512) window.longWrapMeasurements++;
          }
        }
      }).observe(measuring, { childList: true });
    });
    await go(startKey);
    await page.keyboard.insertText("X");
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), "X" + source);
    await go(endKey);
    await wrappedAtTail("exactTail");
    assert.equal(await page.evaluate(() => window.longWrapMeasurements), 0,
      "Editing the header must not reshape the unchanged oversized line.");
    assert.equal(await field.evaluate(input => input.selectionStart), await field.evaluate(input => input.value.length));

    await field.evaluate(input => input.setSelectionRange(input.value.length - "exactTail".length, input.value.length));
    await page.keyboard.insertText("more tail");
    await wrappedAtTail("more tail");
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), "X" + source.slice(0, -"exactTail".length) + "more tail");
    assert.ok(await page.evaluate(() => window.longWrapMeasurements > 0),
      "A same-length change inside the line must discard its cached layout.");
  } finally { await page.close(); }
  console.log(engine + ": reused unchanged long-line geometry across an earlier edit and remeasured a same-length change.");
}

// The same authored spelling has different legal wrap points depending on
// its lexical state. Exercise both measurement paths and an opener edit.
async function verifyCodeContext() {
  for (const [openToken, closeToken, repeat] of [["/*", "*/", 7], ['"""', '"""', 7], ["/*", "*/", 142]]) {
    const repeated = "alpha,beta,".repeat(repeat) + "😀tail";
    const source = [openToken, repeated, closeToken, repeated].join("\r\n");
    const page = await open("wrap-code", source, 215);
    try {
      const field = page.getByRole("textbox", { name: "Source editor" });
      const intact = `${openToken}\n${repeated}\n${closeToken}\n`;
      await page.waitForFunction(({ intact, repeated }) => {
        const display = document.querySelector(".rust-editor-field").value;
        return display.startsWith(intact) && display.slice(intact.length).includes("\n")
          && !display.slice(intact.length).includes(repeated);
      }, { intact, repeated });
      const read = () => page.evaluate(() => window.editorFixture.read(true));
      assert.equal(await read(), source);
      if (openToken === "/*" && repeat < 100) {
        await field.focus();
        await field.evaluate((input, end) => input.setSelectionRange(0, end), openToken.length);
        await page.keyboard.insertText("ok");
        await page.waitForFunction(({ repeated }) => {
          const display = document.querySelector(".rust-editor-field").value;
          return display.startsWith("ok\n") && !display.includes(repeated);
        }, { repeated });
        assert.equal(await read(), "ok" + source.slice(openToken.length));
      }
    } finally { await page.close(); }
  }
  const protectedPrefix = "/*\r\n" + "alpha,beta,".repeat(7) + "😀 */";
  const oversized = protectedPrefix + " call(first, second, third);".repeat(700) + "\r\nend";
  const page = await open("wrap-code", oversized, 215);
  try {
    await page.waitForFunction(prefix => {
      const display = document.querySelector(".rust-editor-field").value;
      return display.startsWith(prefix) && display.slice(prefix.length).includes("\n  ");
    }, protectedPrefix.replace("\r\n", "\n"));
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), oversized);
  } finally { await page.close(); }
  console.log(`${engine}: retained multiline code tokens and authored CRLF in immediate, deferred, and oversized layouts.`);
}

// Delay indexing while the user navigates and edits the mounted surface.
// Only the worker for the new source revision may supply lexical geometry.
async function verifyLargeCodeContext(room = false) {
  const marker = "alpha,beta,".repeat(7) + "🐝tail";
  const prefix = marker + "\r\n" + "next(), more();\r\n".repeat(18_000)
    + "/*\r\n" + "quoted, text.\r\n".repeat(25_000);
  const source = prefix + marker + "\r\n*/\r\n" + marker;
  const page = await open(room ? "replica-wrap-code" : "wrap-code", source, 215, page => page.addInitScript(() => {
    const held = [];
    const stopped = new Set();
    const stats = window.codeWrapReplay = { finishes: 0, requests: 0, stopped: 0 };
    const NativeWorker = window.Worker;
    window.Worker = class extends NativeWorker {
      postMessage(message, transfer) {
        if (message.kind === "window") stats.requests++;
        if (message.kind === "finish") {
          stats.finishes++;
          held.push([this, message]);
          return;
        }
        return super.postMessage(message, transfer ?? []);
      }
      terminate() {
        stopped.add(this);
        stats.stopped = stopped.size;
        super.terminate();
      }
    };
    window.releaseCodeIndex = () => {
      for (const [target, message] of held.splice(0)) {
        if (!stopped.has(target)) NativeWorker.prototype.postMessage.call(target, message);
      }
    };
  }));
  try {
    const field = page.getByRole("textbox", { name: "Source editor" });
    const [modifier, startKey, endKey] = await wholeDocumentKeys(page);
    await field.press(`${modifier}+${endKey}`);
    const intact = "\n" + marker + "\n*/\n";
    await page.waitForFunction(intact => {
      const field = document.querySelector(".rust-editor-field");
      return window.codeWrapReplay.finishes === 1 && !field.value.includes(intact)
        && field.value.endsWith("🐝tail");
    }, intact);
    if (room) assert.equal(await page.evaluate(() => window.editorFixture.peerEdit(0, 0, "!")), true);
    else await page.keyboard.insertText("!");
    await page.waitForFunction(() => window.codeWrapReplay.finishes === 2 && window.codeWrapReplay.stopped >= 1);
    await page.evaluate(() => window.releaseCodeIndex());
    await page.waitForFunction(({ intact, marker, room }) => {
      const field = document.querySelector(".rust-editor-field");
      const at = field.value.indexOf(intact);
      return at >= 0 && !field.value.slice(at + intact.length).includes(marker)
        && field.selectionStart === field.value.length && field.value.endsWith(room ? "🐝tail" : "!");
    }, { intact, marker, room });
    assert.equal(await page.evaluate(() => window.editorFixture.read(true)), room ? "!" + source : source + "!");
    await field.press(`${modifier}+${startKey}`);
    await page.waitForFunction(() => window.codeWrapReplay.requests >= 2);
    assert.equal(await page.evaluate(() => window.codeWrapReplay.finishes), 2, "Scrolling reuses the current worker index.");
    assert.equal(await field.evaluate(node => node.selectionStart), 0);
  } finally { await page.close(); }
  console.log(`${engine}: attached multiline wrapping to a ${source.length}-unit code document after a ${room ? "peer" : "local"} edit.`);
}

async function verifyWrapping() {
  const prose = "aa bb cc dddd eeeeee";
  const literal = 'r##"keep "#, 😀 fake(a,b).chain"##';
  const code = "send(first, " + literal + ", last)";
  const prefix = demo.repeat(128) + "\r\n";
  const page = await open("wrap-prose", prefix + prose + "\r\n" + code, 90);
  try {
    const result = await page.evaluate(({ start, prose, code }) => {
      const input = document.querySelector(".rust-editor-field");
      const font = getComputedStyle(input);
      const canvas = document.createElement("canvas").getContext("2d");
      canvas.font = `${font.fontSize} ${font.fontFamily}`;
      const measure = (source) => Array.from({ length: source.length + 1 }, (_, end) => {
        // A prefix inside a surrogate pair has no independent source boundary.
        const high = source.charCodeAt(end - 1);
        const low = source.charCodeAt(end);
        if (high >= 0xd800 && high <= 0xdbff && low >= 0xdc00 && low <= 0xdfff) end--;
        return canvas.measureText(source.slice(0, end)).width;
      });
      const range = { start, end: start + prose.length + 2 };
      const codeRange = { start: range.end, end: range.end + code.length };
      const shape = window.editorFixture.shape;
      const lines = shape(range, { width: canvas.measureText("m".repeat(10)).width, kind: "prose" }, measure);
      const pieces = shape(codeRange, { width: canvas.measureText("m".repeat(23)).width, indent: 8, kind: "code" }, measure);
      const split = codeRange.start + code.indexOf("😀") + 1;
      const invalid = shape({ start: split, end: codeRange.end }, { width: 100, kind: "code" }, measure);
      const multiline = shape({ start, end: codeRange.end }, { width: 100, kind: "code" }, measure);
      const backwards = shape({ start, end: start + 2 }, { width: 100, kind: "prose" }, () => [0, 4, 2]);
      const empty = shape({ start, end: start }, { width: 100, kind: "prose" }, measure);
      const unchanged = window.editorFixture.read(true).slice(start);
      return { lines, pieces, invalid, multiline, backwards, empty, unchanged };
    }, { start: prefix.length, prose, code });
    assert.deepEqual(result.lines.map(row => prose.slice(row.start - prefix.length, row.end - prefix.length)),
      ["aa bb", "cc dddd", "eeeeee"]);
    const codeStart = prefix.length + prose.length + 2;
    assert.equal(result.lines.at(-1).next, codeStart);
    assert(result.pieces.length > 1);
    assert.equal(result.pieces[0].indent, 0);
    assert(result.pieces.slice(1).every(row => row.indent === 8));
    assert(result.pieces.some(row => code.slice(row.start - codeStart, row.end - codeStart).includes(literal)));
    assert.equal(result.pieces.at(-1).next, codeStart + code.length);
    assert.equal(result.invalid, undefined);
    assert.equal(result.multiline, undefined);
    assert.equal(result.backwards, undefined);
    assert.deepEqual(result.empty, [{ start: prefix.length, end: prefix.length, next: prefix.length, indent: 0 }]);
    assert.equal(result.unchanged, prose + "\r\n" + code);
    const input = page.getByRole("textbox", { name: "Source editor" });
    const [modifier, , endKey] = await wholeDocumentKeys(page);
    await input.press(`${modifier}+${endKey}`);
    await page.waitForFunction(() => {
      const field = document.querySelector(".rust-editor-field");
      return field.value.length < 65_536 && field.value.includes("aa bb \ncc dddd \neeeeee")
        && field.selectionStart === field.value.length;
    }, undefined, { timeout: 3000 });
    await page.keyboard.insertText("X");
    assert.equal(await page.evaluate(() => window.editorFixture.read(false)), code + "X");
    await input.press(`${modifier}+z`);
    assert.equal(await page.evaluate(() => window.editorFixture.read(false)), code);
    console.log(`${engine}: mapped measured prose and syntax-aware code rows to exact source near the end of the ${Buffer.byteLength(prefix)}-byte .NET fixture.`);
  } finally { await page.close(); }

  const cluster = "e\u0301";
  const word = cluster.repeat(50);
  const unbroken = await open("wrap-prose", word + "\r\nend", 90);
  try {
    const field = unbroken.getByRole("textbox", { name: "Source editor" });
    await unbroken.waitForFunction(() => document.querySelector(".rust-editor-field").value.split("\n").length > 3);
    const visual = (await field.inputValue()).split("\n");
    assert.equal(visual.pop(), "end");
    assert(visual.every(row => /^(?:e\u0301)+$/u.test(row)));
    assert.equal(visual.join(""), word);
    assert.equal(await unbroken.evaluate(() => window.editorFixture.read(true)), word + "\r\nend");
  } finally { await unbroken.close(); }

  for (const kind of ["prose", "code"]) {
    const piece = kind === "code" ? 'render(first, "quoted, 😀 intact", last); ' : "Amber blue violet and green. ";
    const authored = "Header\r\n" + piece.repeat(300) + "exactTail\r\nFollowing line.";
    const page = await open(`wrap-${kind}`, authored, 420);
    try {
      const field = page.getByRole("textbox", { name: "Source editor" });
      await field.evaluate(node => {
        node.dataset.sameEditor = "true";
        node.focus();
        assertPending(node);
        function assertPending(input) {
          if (input.value.split("\n").length !== 3) throw new Error("Expected readable text before deferred wrapping");
          const tail = input.value.indexOf("exactTail");
          if (tail < 0) throw new Error("The authored tail is missing from the input");
          input.setSelectionRange(tail, tail);
        }
      });
      await page.keyboard.insertText("X");
      const edited = authored.replace("exactTail", "XexactTail");
      assert.equal(await page.evaluate(() => window.editorFixture.read(true)), edited);
      const wrapped = () => page.waitForFunction(() => {
        const input = document.querySelector(".rust-editor-field");
        return input.value.split("\n").length > 40
          && input.value.slice(input.selectionStart).startsWith("exactTail")
          && input.closest(".rust-editor").scrollTop > 1000;
      }, undefined, { timeout: 12_000 }).catch(async error => {
        const state = await field.evaluate(input => ({ rows: input.value.split("\n").length,
          selection: input.selectionStart, tail: input.value.slice(input.selectionStart, input.selectionStart + 24),
          scrollTop: input.closest(".rust-editor").scrollTop, inputLeft: input.scrollLeft,
          measuring: Array.from(input.closest(".rust-editor").querySelectorAll(".rust-editor-caret-measure"), node => node.textContent.length) }));
        throw new Error(`${kind} deferred wrapping: ${JSON.stringify(state)}`, { cause: error });
      });
      await wrapped();
      const narrowRows = (await field.inputValue()).split("\n").length;
      await page.setViewportSize({ width: 760, height: 216 });
      await page.waitForFunction(narrow => document.querySelector(".rust-editor-field").value.split("\n").length < narrow
        && document.querySelector(".rust-editor-field").value.split("\n").length > 40, narrowRows);
      await wrapped();
      const wideRows = (await field.inputValue()).split("\n").length;
      await field.evaluate(node => {
        node.blur();
        const viewport = node.closest(".rust-editor");
        viewport.scrollTop = viewport.scrollHeight / 2;
      });
      await page.setViewportSize({ width: 460, height: 216 });
      await page.waitForFunction(wide => {
        const input = document.querySelector(".rust-editor-field");
        const viewport = input.closest(".rust-editor");
        const fraction = viewport.scrollTop / viewport.scrollHeight;
        return input.value.split("\n").length > wide && fraction > 0.32 && fraction < 0.68;
      }, wideRows, { timeout: 12_000 }).catch(async error => {
        const state = await field.evaluate(node => ({ rows: node.value.split("\n").length,
          top: node.closest(".rust-editor").scrollTop, height: node.closest(".rust-editor").scrollHeight }));
        throw new Error(`${kind} reading anchor: ${JSON.stringify({ ...state, wideRows })}`, { cause: error });
      });
      assert.equal(await field.getAttribute("data-same-editor"), "true");
      if (kind === "code") {
        const quoted = (await field.inputValue()).match(/"[^"\n]*"/g);
        assert.equal(quoted.length, 300);
        assert(quoted.every(token => token === '"quoted, 😀 intact"'));
      }
      const [modifier] = await wholeDocumentKeys(page);
      await field.press(`${modifier}+z`);
      assert.equal(await page.evaluate(() => window.editorFixture.read(true)), authored);
    } finally { await page.close(); }
  }

  for (const kind of ["prose", "code"]) {
    const piece = kind === "code" ? 'render(first, "quoted, 😀 intact", /* protected, .member */ next); ' : "blue violet and amber. ";
    const authored = "Header\r\n" + piece.repeat(kind === "code" ? 720 : 2_000) + "exactTail";
    const windowed = await open(`wrap-${kind}`, authored, 420);
    try {
      const field = windowed.getByRole("textbox", { name: "Source editor" });
      const [modifier, , endKey] = await wholeDocumentKeys(windowed);
      const atTail = node => node.value.slice(0, node.selectionStart).endsWith("exactTail");
      await field.press(`${modifier}+${endKey}`);
      assert(await field.evaluate(atTail), "the horizontal fallback can reach the tail while wrapping runs");
      await windowed.waitForFunction(() => {
        const input = document.querySelector(".rust-editor-field");
        return input.value.split("\n").length > 20 && input.value.endsWith("exactTail")
          && input.closest(".rust-editor").scrollTop > 1_000;
      }, undefined, { timeout: 25_000 }).catch(async error => {
        const state = await field.evaluate(node => ({ rows: node.value.split("\n").length, length: node.value.length,
          scrollTop: node.closest(".rust-editor").scrollTop, width: node.clientWidth, tail: node.value.slice(-40) }));
        throw new Error(`windowed ${kind}: ${JSON.stringify(state)}`, { cause: error });
      });
      assert(await field.evaluate(atTail));
      await field.evaluate(node => {
        const viewport = node.closest(".rust-editor");
        viewport.scrollTop = viewport.scrollHeight / 2;
      });
      await windowed.waitForFunction(() => {
        const input = document.querySelector(".rust-editor-field");
        return input.value.length < 12_000 && input.value.split("\n").length > 20 && !input.value.includes("exactTail");
      });
      const before = await field.evaluate(node => node.closest(".rust-editor").scrollHeight);
      await windowed.setViewportSize({ width: 600, height: 216 });
      await windowed.waitForFunction(previous => {
        const input = document.querySelector(".rust-editor-field");
        const viewport = input.closest(".rust-editor");
        const fraction = viewport.scrollTop / viewport.scrollHeight;
        return viewport.scrollHeight < previous && fraction > 0.32 && fraction < 0.68
          && input.value.split("\n").length > 20 && !input.value.includes("exactTail");
      }, before, { timeout: 25_000 });
      if (kind === "code") {
        const display = await field.inputValue();
        assert(display.startsWith("  "), "the first mounted continuation keeps its indentation");
        assert(display.includes('"quoted, 😀 intact"'));
        assert(display.includes("/* protected, .member */"));
        for (const row of display.split("\n")) {
          assert.equal((row.match(/"/g)?.length ?? 0) % 2, 0);
          assert.equal(row.includes("/*"), row.includes("*/"));
        }
      }
      await field.press(`${modifier}+a`);
      const copied = await field.evaluate(node => {
        const data = new DataTransfer();
        const event = new ClipboardEvent("copy", { cancelable: true });
        Object.defineProperty(event, "clipboardData", { value: data });
        node.dispatchEvent(event);
        return data.getData("text/plain");
      });
      assert.equal(copied, authored);
      await field.press(`${modifier}+${endKey}`);
      assert(await field.evaluate(atTail));
      await windowed.keyboard.insertText("!");
      assert.equal(await windowed.evaluate(() => window.editorFixture.read(true)), authored + "!");
      await field.press(`${modifier}+z`);
      assert.equal(await windowed.evaluate(() => window.editorFixture.read(true)), authored);
      console.log(`${engine}: wrapped a ${authored.length}-unit ${kind} line with bounded native input, anchored resize, source copy and undo.`);
    } finally { await windowed.close(); }
  }

  const original = prose + "\r\nlast 😀";
  const editor = await open("wrap-prose", original, 90);
  try {
    const input = editor.getByRole("textbox", { name: "Source editor" });
    await assertProjected(input, "aa bb \ncc dddd \neeeeee\nlast 😀");
    await input.focus();
    await input.evaluate(node => node.setSelectionRange(1, 1));
    await input.press("Shift+ArrowDown");
    assert(await input.evaluate(node => node.selectionStart === 1 && node.selectionEnd > node.value.indexOf("\n")));
    const bounds = await input.boundingBox();
    await editor.mouse.click(bounds.x + 10, bounds.y + 25);
    const local = await input.evaluate(node => node.selectionStart);
    assert(local > "aa bb ".length && local <= "aa bb \ncc".length);
    const offset = local - 1;
    await editor.keyboard.insertText("X");
    const [modifier] = await wholeDocumentKeys(editor);
    const read = () => editor.evaluate(() => window.editorFixture.read(true));
    assert.equal(await read(), original.slice(0, offset) + "X" + original.slice(offset));
    await input.press(`${modifier}+z`);
    assert.equal(await read(), original);
    await assertProjected(input, "aa bb \ncc dddd \neeeeee\nlast 😀");
    await input.evaluate(node => {
      const seam = node.value.indexOf("\n") + 1;
      node.setSelectionRange(seam, seam);
    });
    await input.press("Backspace");
    assert.equal(await read(), original.replace("bb cc", "bbcc"));
    await input.press(`${modifier}+z`);
    assert.equal(await read(), original);
    const copied = await input.evaluate(node => {
      node.setSelectionRange(0, node.value.length);
      const data = new DataTransfer();
      const event = new ClipboardEvent("copy", { cancelable: true });
      Object.defineProperty(event, "clipboardData", { value: data });
      node.dispatchEvent(event);
      return data.getData("text/plain");
    });
    assert.equal(copied, original);
    await editor.setViewportSize({ width: 400, height: 216 });
    await assertProjected(input, original.replace("\r\n", "\n"));
    assert.equal(await read(), original);
  } finally { await editor.close(); }

  const codeEditor = await open("wrap-code", code, 195);
  try {
    const value = await codeEditor.getByRole("textbox", { name: "Source editor" }).inputValue();
    assert.match(value, /\n {2}/);
    assert(value.split("\n").some(row => row.includes(literal)));
    assert.equal(await codeEditor.evaluate(() => window.editorFixture.read(true)), code);
  } finally { await codeEditor.close(); }
  const authored = "aa bb\r\ncc dddd\neeeeee";
  const paragraphPage = await open("wrap-paragraph", authored + "\r\n\r\nThe next paragraph.", 400);
  try {
    const input = paragraphPage.getByRole("textbox", { name: "Source editor" });
    await assertProjected(input, "aa bb cc dddd eeeeee\n\nThe next paragraph.");
    await paragraphPage.setViewportSize({ width: 90, height: 216 });
    await paragraphPage.waitForFunction(() => document.querySelector(".rust-editor-field").value
      .startsWith("aa bb \ncc dddd \neeeeee\n\n"));
    const [modifier] = await wholeDocumentKeys(paragraphPage);
    await input.focus();
    await input.evaluate(node => {
      const at = node.value.indexOf("cc");
      node.setSelectionRange(at, at);
    });
    await input.press("Backspace");
    const read = () => paragraphPage.evaluate(() => window.editorFixture.read(true));
    assert.equal(await read(), authored.replace("\r\n", "") + "\r\n\r\nThe next paragraph.");
    await input.press(`${modifier}+z`);
    assert.equal(await read(), authored + "\r\n\r\nThe next paragraph.");
  } finally { await paragraphPage.close(); }
  console.log(`${engine}: exercised live balanced rows, continuation hit testing, edit and undo, seam deletion, source copy, and resize.`);
}

async function assertProjected(input, expected) {
  await input.page().waitForFunction(value => document.querySelector(".rust-editor-field").value === value,
    expected, { timeout: 3000 }).catch(async () => assert.equal(await input.inputValue(), expected));
  assert.equal(await input.inputValue(), expected);
}

async function wholeDocumentKeys(page) {
  const apple = await page.evaluate(() => /Mac|iPhone|iPad|iPod/.test(navigator.platform));
  return apple ? ["Meta", "ArrowUp", "ArrowDown"] : ["Control", "Home", "End"];
}

async function verifyTextMove() {
  const authored = "Start café🐝\r\nsecond\r\nthird target\r\n";
  const selected = "café🐝\r\n";
  const from = authored.indexOf(selected);
  const drop = authored.indexOf(" target");
  const moved = authored.slice(0, from) + authored.slice(from + selected.length, drop) + selected + authored.slice(drop);
  const evidence = [];
  for (const mode of ["native", "rust"]) {
    const page = await open(mode, authored);
    try {
      const input = page.getByRole("textbox", { name: "Source editor" });
      const points = await input.evaluate((field, { from, length }) => {
        field.focus();
        field.setSelectionRange(from, from + length, "forward");
        window.dragSourceStates = [];
        field.addEventListener("input", event => {
          if (event.inputType === "deleteByDrag" || event.inputType === "insertFromDrop") {
            window.dragSourceStates.push([event.inputType, window.editorFixture.read(true)]);
          }
        });
        const style = getComputedStyle(field);
        const measure = document.createElement("canvas").getContext("2d");
        measure.font = style.font;
        const rect = field.getBoundingClientRect();
        const left = rect.left + parseFloat(style.paddingLeft);
        const width = text => measure.measureText(text).width;
        return { start: [left + width("Start ca"), rect.top + 9], end: [left + width("third"), rect.top + 45] };
      }, { from, length: selected.replaceAll("\r\n", "\n").length });
      await page.mouse.move(...points.start);
      await page.mouse.down();
      await page.mouse.move(...points.end, { steps: 12 });
      await page.mouse.move(...points.end);
      await page.mouse.up();
      const state = () => input.evaluate(field => ({
        value: field.value, selection: [field.selectionStart, field.selectionEnd, field.selectionDirection],
      }));
      evidence.push(await state());
      assert.equal(evidence.at(-1).value, moved.replaceAll("\r\n", "\n"));
      if (mode === "rust") {
        const read = () => page.evaluate(() => window.editorFixture.read(true));
        assert.deepEqual(await page.evaluate(() => window.dragSourceStates), [["deleteByDrag", authored], ["insertFromDrop", moved]]);
        assert.equal(await read(), moved);
        const [modifier] = await wholeDocumentKeys(page);
        await input.press(`${modifier}+z`);
        assert.equal(await read(), authored);
        await input.press(`${modifier}+Shift+z`);
        assert.equal(await read(), moved);
      }
    } finally { await page.close(); }
  }
  assert.deepEqual(evidence[1], evidence[0]);
  console.log(`${engine}: matched the native drop and selection, kept the move atomic, and restored exact source with Undo and Redo.`);
}

async function verifyKeyUndo() {
  const cases = [
    { name: "typing", source: "", actions: [["type", "red green"]] },
    { name: "return", source: "", actions: [["type", "red"], ["press", "Enter"], ["type", "blue"]] },
    { name: "backspace", source: "red green", actions: [["press", "Backspace"], ["press", "Backspace"]] },
    { name: "delete", source: "red green", at: 0, actions: [["press", "Delete"], ["press", "Delete"]] },
    { name: "replacement", source: "red green", range: [4, 9], actions: [["type", "blue"]] },
    { name: "backward-replacement", source: "red green", range: [4, 9], direction: "backward", actions: [["type", "blue"]] },
    { name: "selected-backspace", source: "red green", range: [4, 9], actions: [["press", "Backspace"], ["press", "Backspace"]] },
    { name: "selected-delete", source: "red green blue", range: [4, 9], actions: [["press", "Delete"], ["press", "Delete"]] },
    { name: "word-backspace", source: "red green blue", actions: [["press", "Control+Backspace"], ["press", "Control+Backspace"]] },
    { name: "word-delete", source: "red green blue", at: 0, actions: [["press", "Control+Delete"], ["press", "Control+Delete"]] },
    { name: "navigation", source: "", actions: [["type", "red"], ["press", "ArrowLeft"], ["press", "ArrowRight"], ["type", "blue"]] },
    { name: "change-direction", source: "", actions: [["type", "red"], ["press", "Backspace"], ["press", "Backspace"]] },
  ];
  const evidence = [];
  for (const scenario of cases) {
    const pair = { name: scenario.name };
    for (const mode of ["native", "rust"]) {
      const page = await open(mode === "rust" && roomHistoryOnly ? "replica-history" : mode, scenario.source);
      try {
        const input = page.getByRole("textbox", { name: "Source editor" });
        const [modifier] = await wholeDocumentKeys(page);
        await input.focus();
        await input.evaluate((field, { range, direction }) => field.setSelectionRange(...range, direction), {
          range: scenario.range ?? [scenario.at ?? scenario.source.length, scenario.at ?? scenario.source.length],
          direction: scenario.direction ?? "forward",
        });
        for (const [action, value] of scenario.actions) {
          if (action === "type") await input.pressSequentially(value);
          else await input.press(value);
        }
        if (mode === "rust" && roomHistoryOnly) {
          const expected = scenario.actions.reduce((count, [action, value]) => count +
            (action === "type" ? value.length : /^(Backspace|Delete|Enter|Control\+(Backspace|Delete))$/.test(value) ? 1 : 0), 0);
          assert.equal(await page.evaluate(() => window.editorFixture.peerUpdateCount()), expected,
            `Grouping delayed or combined the individual peer updates for ${scenario.name}`);
        }
        const states = [];
        const capture = async action => {
          const state = await input.evaluate(field => ({ text: field.value,
            selection: [field.selectionStart, field.selectionEnd, field.selectionDirection] }));
          assert.equal(await page.evaluate(() => window.editorFixture.read(true)), state.text);
          if (mode === "rust" && roomHistoryOnly)
            assert.equal(await page.evaluate(() => window.editorFixture.peerSource()), state.text);
          states.push({ action, ...state });
        };
        await capture("edited");
        for (let i = 0; i < 4; i++) { await input.press(`${modifier}+z`); await capture("undo"); }
        for (let i = 0; i < 4; i++) { await input.press(`${modifier}+Shift+z`); await capture("redo"); }
        pair[mode] = states;
      } finally { await page.close(); }
    }
    evidence.push(pair);
  }
  await writeFile(join(output, "key-undo.json"), JSON.stringify({ engine, version: browser.version(), collaborative: roomHistoryOnly, cases: evidence }, null, 2));
  for (const pair of evidence) assert.deepEqual(pair.rust, pair.native, `Native history differs for ${pair.name}`);
  console.log(`${engine}: matched native history text and directed selections in ${cases.length} key sequences.`);
}

async function verifyVerticalRange() {
  const source = Array.from({ length: 1_000_000 }, (_, i) => `row ${String(i).padStart(7, "0")} café 😀\r\n`).join("") + "document tail";
  const expected = createHash("sha256").update(source).digest("hex");
  const page = await open("benchmark", source);
  const records = [];
  try {
    const field = page.getByRole("textbox", { name: "Source editor" });
    await field.evaluate(input => { window.retainedEditorNode = input; });
    const settle = () => page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
    async function record(label) {
      const state = await field.evaluate(input => {
        const viewport = input.closest(".rust-editor");
        const localY = viewport.getBoundingClientRect().top - input.getBoundingClientRect().top + input.scrollTop;
        const row = Math.floor((localY + 0.01) / 18);
        return { sameNode: input === window.retainedEditorNode, units: input.value.length, value: input.value,
          firstVisible: input.value.split("\n")[row], inset: localY - row * 18,
          physicalTop: viewport.scrollTop, physicalHeight: viewport.scrollHeight,
          selection: [input.selectionStart, input.selectionEnd, input.selectionDirection] };
      });
      records.push({ label, ...state });
      await writeFile(join(output, "vertical-range.json"), JSON.stringify({ engine, version: browser.version(), records }, null, 2));
      await page.locator("#fixture").screenshot({ path: join(output, `range-${label}.png`), caret: "hide" });
      assert.equal(state.sameNode, true);
      assert.ok(state.units <= 32768 && state.physicalHeight <= 8_000_001);
      return state;
    }
    const hash = copied => field.evaluate(async (input, copied) => {
      let text;
      if (copied) {
        const clipboardData = new DataTransfer();
        const event = new ClipboardEvent("copy", { bubbles: true, cancelable: true });
        Object.defineProperty(event, "clipboardData", { value: clipboardData });
        input.dispatchEvent(event);
        text = clipboardData.getData("text/plain");
      } else text = window.editorFixture.read(true);
      const bytes = new TextEncoder().encode(text);
      return Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", bytes)), byte => byte.toString(16).padStart(2, "0")).join("");
    }, copied);
    await field.focus();
    const [modifier, home, end] = await wholeDocumentKeys(page);
    await field.press(`${modifier}+${end}`);
    await settle();
    assert.ok((await record("end")).value.endsWith("document tail"));
    await page.keyboard.insertText("x");
    assert.equal(await hash(false), createHash("sha256").update(source + "x").digest("hex"));
    await field.press(`${modifier}+z`);
    assert.equal(await hash(false), expected);
    await field.evaluate(input => { const v = input.closest(".rust-editor"); v.scrollTop = (v.scrollHeight - v.clientHeight) / 2; });
    await settle();
    const middle = await record("middle");
    const row = Number(middle.firstVisible.match(/^row (\d+)/)?.[1]);
    assert.ok(Math.abs(row - 500_000) < 10, "The physical scrollbar did not reach the middle source rows.");
    await page.mouse.move(200, 100);
    await page.mouse.wheel(0, 72);
    await settle();
    const wheel = await record("wheel");
    assert.equal(Number(wheel.firstVisible.match(/^row (\d+)/)?.[1]), row + 4);
    assert.ok(Math.abs(wheel.inset - middle.inset) < 0.1, "Wheel delta lost its native pixel size.");
    await page.mouse.wheel(0, 5);
    await settle();
    const inset = await record("inset");
    await page.setViewportSize({ width: 420, height: 216 });
    await settle();
    const resized = await record("resize");
    assert.equal(resized.firstVisible, inset.firstVisible);
    assert.ok(Math.abs(resized.inset - inset.inset) < 0.1);
    await page.mouse.click(16, 45);
    const local = await field.evaluate(input => ({ value: input.value, at: input.selectionStart, end: input.selectionEnd }));
    assert.equal(local.at, local.end);
    const first = source.indexOf(local.value.split("\n")[0] + "\r\n");
    assert.ok(first >= 0);
    const at = first + local.value.slice(0, local.at).replaceAll("\n", "\r\n").length;
    await page.keyboard.insertText("x");
    assert.equal(await hash(false), createHash("sha256").update(source.slice(0, at) + "x" + source.slice(at)).digest("hex"));
    await field.press(`${modifier}+z`);
    assert.equal(await hash(false), expected);
    await field.press(`${modifier}+${end}`);
    await field.press(`${modifier}+Shift+${home}`);
    await settle();
    assert.equal(await hash(true), expected, "Backward global Copy lost authored CRLF/Unicode source.");
    await page.setViewportSize({ width: 560, height: 216 });
    await settle();
    assert.equal(await hash(true), expected, "Resize lost the parked source selection.");
    assert.equal((await record("backward-selection")).selection[2], "backward");
    await field.press(`${modifier}+${home}`);
    await settle();
    assert.ok((await record("home")).value.startsWith("row 0000000"));
    assert.equal(await hash(false), expected);
    console.log(`${engine}: virtual vertical range retained native wheel units, reading inset, mapped pointer edits, global Copy and exact Undo.`);
  } finally { await page.close(); }
}

async function verifyBenchmarks() {
  assert.equal(process.platform, "linux", "Process-family RSS observations currently require Linux /proc.");
  const requested = process.env.HICKORY_RUST_BENCHMARK_INPUT;
  const definitions = {
    blazor: () => demo,
    scaled: () => demo.repeat(128),
    "many-lines": () => "row café 🐝\r\n".repeat(1_000_000),
    unicode: () => "😀 café 🐝".repeat(1_000_000),
  };
  assert(!requested || Object.hasOwn(definitions, requested), "Select blazor, scaled, many-lines or unicode.");
  const summary = { engine, version: undefined, runs: [] };
  const digest = source => createHash("sha256").update(source).digest("hex");
  async function memory(pid) {
    const { stdout } = await promisify(execFile)("ps", ["-eo", "pid=,ppid="]);
    const rows = stdout.trim().split("\n").map(row => row.trim().split(/\s+/).map(Number));
    const family = new Set([pid]);
    for (let changed = true; changed;) {
      changed = false;
      for (const [child, parent] of rows) if (family.has(parent) && !family.has(child)) { family.add(child); changed = true; }
    }
    const processes = (await Promise.all([...family].map(async pid => {
      try {
        const status = await readFile(`/proc/${pid}/status`, "utf8");
        const read = name => Number(status.match(new RegExp(`^${name}:\\s+(\\d+)`, "m"))?.[1] ?? 0);
        return { pid, rssKiB: read("VmRSS"), highWaterKiB: read("VmHWM") };
      } catch (error) { if (error.code === "ENOENT" || error.code === "ESRCH") return; throw error; }
    }))).filter(Boolean);
    assert(processes.some(row => row.pid === pid), "The owned browser process vanished.");
    return { rssKiB: processes.reduce((sum, row) => sum + row.rssKiB, 0), processes };
  }
  for (const [name, construct] of Object.entries(definitions)) {
    if (requested && name !== requested) continue;
    const input = join(output, name + ".txt");
    await writeFile(input, construct());
    for (let run = 0; run < 3; run++) {
      const started = performance.now();
      const source = await readFile(input, "utf8");
      const fileReadMs = performance.now() - started;
      const expected = digest(source);
      const result = { name, run, bytes: Buffer.byteLength(source), units: source.length, sha256: expected, fileReadMs, operations: [], memory: [] };
      const save = () => writeFile(join(output, `${name}-${run}.json`), JSON.stringify(result, null, 2));
      const server = await browserType.launchServer();
      try {
        browser = await browserType.connect(server.wsEndpoint());
        summary.version = browser.version();
        result.memory.push({ at: "baseline", ...await memory(server.process().pid) });
        const page = await open("benchmark", source);
        const errors = [];
        page.on("pageerror", error => errors.push(error.message));
        result.open = await page.evaluate(() => window.editorFixture.benchmark);
        result.memory.push({ at: "open", ...await memory(server.process().pid) });
        const field = page.getByRole("textbox", { name: "Source editor" });
        await field.focus();
        const [modifier, home, end] = await wholeDocumentKeys(page);
        const frame = () => page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
        async function measure(kind, event, action) {
          await page.evaluate(event => {
            window.benchmarkStart = undefined;
            const target = event === "resize" ? window : document.querySelector(event === "wheel" ? ".rust-editor" : "textarea");
            target.addEventListener(event, () => { window.benchmarkStart = performance.now(); }, { once: true, capture: true });
          }, event);
          await action();
          const elapsedMs = await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(() => {
            if (window.benchmarkStart === undefined) resolve(null);
            else resolve(performance.now() - window.benchmarkStart);
          }))));
          assert.notEqual(elapsedMs, null, `No native ${event} arrived for ${kind}.`);
          result.operations.push({ kind, elapsedMs });
          result.memory.push({ at: kind, ...await memory(server.process().pid) });
          assert.ok(await field.evaluate(input => input.value.length <= 32768), "Native window exceeded its bound.");
          await save();
        }
        const position = () => field.evaluate(input => {
          const viewport = input.closest(".rust-editor");
          return { x: viewport.scrollLeft + input.scrollLeft, y: viewport.scrollTop + input.scrollTop,
            width: viewport.clientWidth, selection: [input.selectionStart, input.selectionEnd, input.selectionDirection],
            before: input.value.slice(Math.max(0, input.selectionStart - 32), input.selectionStart),
            after: input.value.slice(input.selectionEnd, input.selectionEnd + 32) };
        });
        await save();
        for (let sample = 0; sample < 5; sample++) {
          await measure("seek", "keydown", () => field.press(`${modifier}+${sample % 2 ? home : end}`));
          await field.press(`${modifier}+${end}`);
          await frame();
          const tail = source.slice(-64).replaceAll("\r\n", "\n");
          assert.ok((await field.inputValue()).endsWith(tail), "Seek did not expose the source tail.");
          await measure("type", "beforeinput", () => page.keyboard.insertText("x"));
          assert.ok((await field.inputValue()).endsWith(tail + "x"));
          await field.press(`${modifier}+z`);
          await frame();
          assert.ok((await field.inputValue()).endsWith(tail), "Undo did not restore the tail.");
          const beforeScroll = await position();
          await page.mouse.move(200, 100);
          await measure("scroll", "wheel", () => page.mouse.wheel(name === "unicode" ? -72 : 0, name === "unicode" ? 0 : -72));
          const afterScroll = await position();
          assert.ok(beforeScroll.x !== afterScroll.x || beforeScroll.y !== afterScroll.y, "Wheel did not move the mounted viewport.");
          await field.press(`${modifier}+${end}`);
          await frame();
          const beforeResize = await position();
          await measure("resize", "resize", () => page.setViewportSize({ width: sample % 2 ? 560 : 420, height: 216 }));
          const afterResize = await position();
          assert.equal(afterResize.width, sample % 2 ? 560 : 420);
          assert.deepEqual([afterResize.before, afterResize.after], [beforeResize.before, beforeResize.after], "Resize moved the source caret.");
        }
        // Hash after memory/timing capture so full-source verification allocations
        // cannot inflate the reported browser working set.
        const actual = await page.evaluate(async () => {
          const bytes = new TextEncoder().encode(window.editorFixture.read(true));
          return Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", bytes)), byte => byte.toString(16).padStart(2, "0")).join("");
        });
        assert.equal(actual, expected, "Final source bytes changed during the benchmark.");
        assert.deepEqual(errors, []);
        result.sourceExact = true;
        result.maxObservedRssKiB = Math.max(...result.memory.map(row => row.rssKiB));
        await page.locator("#fixture").screenshot({ path: join(output, `${name}-${run}.png`), caret: "hide" });
        await save();
        summary.runs.push({ ...result, memory: undefined });
        await writeFile(join(output, "benchmark.json"), JSON.stringify(summary, null, 2));
        console.log(`${engine}: ${name} process ${run + 1}/3 passed, ${result.bytes} bytes, max observed family RSS ${result.maxObservedRssKiB} KiB.`);
      } catch (error) {
        result.failure = String(error.stack ?? error);
        const page = browser?.contexts().flatMap(context => context.pages()).at(-1);
        if (page) {
          result.failureState = await page.evaluate(() => {
            const input = document.querySelector("textarea");
            const viewport = input.closest(".rust-editor");
            const source = window.editorFixture.read(true);
            return { value: input.value, selection: [input.selectionStart, input.selectionEnd, input.selectionDirection],
              inputTop: input.offsetTop, inputStyle: input.style.cssText, viewportTop: viewport.scrollTop,
              viewportHeight: viewport.scrollHeight, spacerHeight: input.parentElement.style.height,
              sourceLength: source.length, sourceTail: source.slice(-256), firstX: source.indexOf("x") };
          });
          await page.locator("#fixture").screenshot({ path: join(output, `${name}-${run}-failure.png`), caret: "hide" });
        }
        await save();
        throw error;
      } finally {
        await browser?.close();
        browser = undefined;
        await server.close();
      }
    }
  }
}

async function verifyAccessibility() {
  assert.equal(engine, "chromium", "This replay requires Chromium's actual CDP Accessibility tree.");
  const evidence = { engine, version: browser.version(), small: {}, windows: [] };
  async function attach(page, label) {
    const session = await page.context().newCDPSession(page);
    await session.send("Accessibility.enable");
    const { root } = await session.send("DOM.getDocument");
    const { nodeId } = await session.send("DOM.querySelector", { nodeId: root.nodeId, selector: "textarea" });
    const { node } = await session.send("DOM.describeNode", { nodeId });
    const backendNodeId = node.backendNodeId;
    let sequence = 0;
    return async action => {
      const input = page.getByRole("textbox", { name: "Source editor" });
      const dom = await input.evaluate(element => ({
        value: element.value, selection: [element.selectionStart, element.selectionEnd, element.selectionDirection],
        focused: document.activeElement === element, readonly: element.readOnly,
      }));
      const raw = await session.send("Accessibility.getFullAXTree");
      const matches = raw.nodes.filter(node => !node.ignored && node.role?.value === "textbox");
      assert.equal(matches.length, 1, "Exactly one editor must be exposed.");
      const ax = matches[0];
      assert.equal(ax.backendDOMNodeId, backendNodeId, "The mounted native node was replaced.");
      const properties = Object.fromEntries((ax.properties ?? []).map(property => [property.name, property.value.value]));
      const normalized = { role: ax.role.value, name: ax.name?.value, value: ax.value?.value ?? "", properties };
      const prefix = `${label}-${sequence++}-${action}`;
      await writeFile(join(output, prefix + ".json"), JSON.stringify({ raw, normalized, dom }, null, 2));
      await page.locator("#fixture").screenshot({ path: join(output, prefix + ".png"), caret: "hide" });
      assert.equal(normalized.name, "Source editor");
      assert.equal(normalized.value, dom.value, "Accessible value differs from the native window.");
      assert.equal(properties.multiline, true);
      assert.equal(properties.focusable, true);
      assert.equal(properties.readonly, dom.readonly);
      assert.equal(properties.focused === true, dom.focused);
      return { normalized, dom };
    };
  }
  const source = "one café 😀\nsecond line\n";
  for (const readonly of [false, true]) {
    const pair = {};
    for (const mode of ["native", "rust"]) {
      const page = await open(mode + (readonly ? "&readonly=1" : ""), source);
      try {
        // Assigning .value initializes the stock caret at EOF. Compare the
        // same explicit starting selection before driving native focus/keys.
        await page.getByRole("textbox").evaluate(input => input.setSelectionRange(0, 0));
        const capture = await attach(page, `${mode}-${readonly ? "readonly" : "editable"}`);
        const states = [];
        states.push(await capture("initial"));
        await page.keyboard.press("Tab");
        const input = page.getByRole("textbox", { name: "Source editor" });
        assert.equal(await input.evaluate(element => element === document.activeElement), true);
        const [modifier, home] = await wholeDocumentKeys(page);
        await input.press(`${modifier}+${home}`);
        await input.press("Shift+ArrowRight");
        await input.press("Shift+ArrowRight");
        states.push(await capture("selection"));
        await page.keyboard.insertText("X");
        states.push(await capture("input"));
        assert.equal(await page.evaluate(() => window.editorFixture.read(true)), readonly ? source : source.replace("on", "X"));
        await input.press(`${modifier}+z`);
        states.push(await capture("undo"));
        assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
        await input.press("Tab");
        states.push(await capture("blur"));
        pair[mode] = states;
      } finally { await page.close(); }
    }
    assert.deepEqual(pair.rust, pair.native, "Stock and embedded accessible state or selection differ.");
    evidence.small[readonly ? "readonly" : "editable"] = pair;
  }
  const longSource = Array.from({ length: 5000 }, (_, i) => `row ${i} café 😀\n`).join("") + "document tail";
  const page = await open("rust", longSource);
  try {
    const capture = await attach(page, "windowed");
    const input = page.getByRole("textbox", { name: "Source editor" });
    await input.focus();
    const [modifier, home, end] = await wholeDocumentKeys(page);
    for (const location of ["start", "end", "return"]) {
      if (location !== "start") {
        await input.press(`${modifier}+${location === "end" ? end : home}`);
        await page.waitForFunction(atEnd => {
          const value = document.querySelector("textarea").value;
          return atEnd ? value.endsWith("document tail") : value.startsWith("row 0 café 😀\n");
        }, location === "end");
      }
      const actual = await capture(location);
      assert.ok(actual.dom.value.length < longSource.length && actual.dom.value.length <= 32768);
      const native = await open("native", actual.dom.value);
      try {
        await native.getByRole("textbox").focus();
        const read = await attach(native, `window-stock-${location}`);
        const stock = await read(location);
        assert.deepEqual(actual.normalized, stock.normalized);
      } finally { await native.close(); }
      assert.equal(await page.evaluate(() => window.editorFixture.read(true)), longSource);
      evidence.windows.push({ location, ...actual });
    }
  } finally { await page.close(); }
  await writeFile(join(output, "accessibility.json"), JSON.stringify(evidence, null, 2));
  console.log(`${engine}: ten stock/embedded accessibility states matched; three bounded windows retained one native node and exact source.`);
}

async function verifySystemClipboard() {
  const gtk = `import gi,json,sys

gi.require_version('Gtk','3.0')
from gi.repository import Gtk,Gdk,GLib
Gtk.init([])
clipboard=Gtk.Clipboard.get(Gdk.SELECTION_CLIPBOARD)
`;
  const readClipboard = async () => {
    const reply = await promisify(execFile)("/usr/bin/python3", ["-c", gtk + `
value=clipboard.wait_for_contents(Gdk.Atom.intern('UTF8_STRING',False))
print(json.dumps(value.get_data().decode('utf-8') if value is not None else None,ensure_ascii=False))
`], { timeout: 10000 });
    return JSON.parse(reply.stdout);
  };
  const expectClipboard = async expected => {
    let actual;
    for (let attempt = 0; attempt < 30; attempt++) {
      actual = await readClipboard();
      if (actual === expected) return actual;
      await new Promise(resolve => setTimeout(resolve, 30));
    }
    await writeFile(join(output, "clipboard-failure.json"), JSON.stringify({ expected, actual }, null, 2));
    assert.equal(actual, expected, "The independent system clipboard did not reach the expected value");
  };
  const focusWindow = async (page, label) => {
    await page.bringToFront();
    const title = `Clipboard ${label}`;
    await page.evaluate(title => { document.title = title; }, title);
    let window;
    for (let attempt = 0; attempt < 30 && !window; attempt++) {
      const found = await promisify(execFile)("xdotool", ["search", "--onlyvisible", "--name", title]).catch(() => null);
      window = found?.stdout.trim().split("\n")[0];
      if (!window) await page.waitForTimeout(50);
    }
    if (!window) {
      const found = await promisify(execFile)("xdotool", ["search", "--onlyvisible", "--name", ".*"]).catch(error => ({ stdout: "", stderr: String(error) }));
      const windows = [];
      for (const id of found.stdout.trim().split("\n").filter(Boolean).slice(0, 20)) {
        const name = await promisify(execFile)("xdotool", ["getwindowname", id]).catch(() => ({ stdout: "" }));
        windows.push({ id, name: name.stdout.trim() });
      }
      await writeFile(join(output, "window-diagnostic.json"), JSON.stringify({ display: process.env.DISPLAY,
        executable: browserType.executablePath(), windows, error: found.stderr, title: await page.title() }, null, 2));
    }
    assert(window, "The private browser window did not map on X11.");
    await promisify(execFile)("xdotool", ["windowfocus", "--sync", window], { timeout: 5000 });
    await page.waitForFunction(() => document.hasFocus());
  };
  const press = chord => promisify(execFile)("xdotool", ["key", "--clearmodifiers",
    chord.replaceAll("Control", "ctrl").replaceAll("Meta", "super").replaceAll("Shift", "shift")], { timeout: 5000 });
  const providerReply = async provider => {
    let timeout;
    try {
      return await Promise.race([
        once(provider.stdout, "data").then(([data]) => data.toString().trim()),
        once(provider, "exit").then(([code]) => { throw new Error(`GTK clipboard owner exited ${code}`); }),
        new Promise((_, reject) => { timeout = setTimeout(() => reject(new Error("GTK clipboard owner did not respond")), 10000); }),
      ]);
    } finally { clearTimeout(timeout); }
  };
  const authored = "First café 🐝\r\nSecond e\u0301 row\r\n";
  const external = "External α🐝\r\ncombining e\u0301\r\n";
  const normalized = value => value.replace(/\r\n/g, "\n");
  const evidence = { engine, version: browser.version(), display: process.env.DISPLAY, providerPids: [], profiles: [] };
  for (const mode of ["native", "rust"]) {
    const page = await open(mode, authored);
    let provider;
    try {
      await focusWindow(page, mode);
      const input = page.getByRole("textbox", { name: "Source editor" });
      const node = await input.elementHandle();
      await writeFile(join(output, `${mode}-runtime.json`), JSON.stringify({ engine, version: browser.version(),
        display: process.env.DISPLAY, platform: await page.evaluate(() => navigator.platform), input: "X11 xdotool" }, null, 2));
      const original = mode === "native" ? normalized(authored) : authored;
      const [modifier] = await wholeDocumentKeys(page);
      const redoKey = engine === "webkit" ? `${modifier}+Shift+z` : `${modifier}+y`;
      await input.evaluate(element => {
        window.systemInputEvents = [];
        for (const name of ["beforeinput", "input"]) element.addEventListener(name, event =>
          window.systemInputEvents.push({ name, type: event.inputType, trusted: event.isTrusted }));
      });
      const read = () => page.evaluate(() => window.editorFixture.read(true));
      const states = [];
      async function record(action, expected) {
        await page.waitForFunction(value => window.editorFixture.read(true) === value, expected).catch(async error => {
          await writeFile(join(output, `${mode}-${action}-failure.json`), JSON.stringify({ expected,
            actual: await read(), events: await page.evaluate(() => window.systemInputEvents) }, null, 2));
          throw error;
        });
        assert.equal(await read(), expected);
        assert.equal(await input.evaluate((element, before) => element === before, node), true);
        states.push({ action, source: expected, ...await input.evaluate(element => ({
          native: element.value, selection: [element.selectionStart, element.selectionEnd, element.selectionDirection],
        })) });
        await page.locator("#fixture").screenshot({ path: join(output, `${mode}-${action}.png`), caret: "hide" });
      }
      await input.focus();
      await press(`${modifier}+a`);
      await page.waitForFunction(() => {
        const input = document.querySelector(".rust-editor-field");
        return input.selectionStart === 0 && input.selectionEnd === input.value.length;
      });
      await press(`${modifier}+c`);
      const copied = await expectClipboard(original);
      await record("copied", original);
      await press(`${modifier}+x`);
      await expectClipboard(original);
      await record("cut", "");
      await press(`${modifier}+z`);
      await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
      const cutUndone = mode === "native" ? await read() : original;
      assert([original, ""].includes(cutUndone), "Stock Cut Undo produced unexpected source");
      await record("cut-undone", cutUndone);

      provider = spawn("/usr/bin/python3", ["-c", gtk + `
clipboard.set_text(sys.argv[1],-1)
def reset_clipboard(source,condition):
 if not source.readline():return False
 clipboard.set_text(sys.argv[1],-1)
 print('READY',flush=True)
 return True
GLib.io_add_watch(sys.stdin,GLib.IO_IN,reset_clipboard)
print('READY',flush=True)
Gtk.main()
`, external], { stdio: ["pipe", "pipe", "pipe"] });
      evidence.providerPids.push(provider.pid);
      provider.stderr.resume();
      assert.equal(await providerReply(provider), "READY");
      await expectClipboard(external);
      await input.evaluate(element => {
        window.systemPasteEvents = [];
        element.addEventListener("paste", event => window.systemPasteEvents.push({
          trusted: event.isTrusted, text: event.clipboardData?.getData("text/plain"),
        }));
      });
      await press(`${modifier}+a`);
      await press(`${modifier}+v`);
      await page.waitForFunction(() => window.systemPasteEvents.length === 1);
      const [paste] = await page.evaluate(() => window.systemPasteEvents);
      assert.equal(paste.trusted, true);
      assert.equal(normalized(paste.text), normalized(external));
      const pasted = mode === "native" ? normalized(paste.text) : paste.text;
      await record("external-paste", pasted);
      await press(`${modifier}+z`);
      await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
      const pasteUndone = mode === "native" ? await read() : original;
      await record("paste-undone", pasteUndone);
      await press(redoKey);
      await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
      const redone = mode === "native" ? await read() : pasted;
      await record("paste-redone", redone);
      const nativeRedoEvent = await page.evaluate(() => window.systemInputEvents.some(event =>
        event.name === "input" && event.type === "historyRedo" && event.trusted));

      const readonly = await open(`${mode}&readonly=1`, authored);
      let readonlyCutClipboard;
      try {
        await focusWindow(readonly, `${mode}-readonly`);
        const field = readonly.getByRole("textbox", { name: "Source editor" });
        assert.equal(await field.isEditable(), false);
        await field.focus();
        await press(`${modifier}+a`);
        await press(`${modifier}+x`);
        readonlyCutClipboard = await readClipboard();
        if (mode === "rust") assert.equal(readonlyCutClipboard, external, "Read-only Cut replaced the external clipboard owner");
        else assert([external, original].includes(readonlyCutClipboard), "Stock read-only Cut published unexpected text");
        assert.equal(await readonly.evaluate(() => window.editorFixture.read(true)), original);
        const reset = providerReply(provider);
        provider.stdin.write("RESET\n");
        assert.equal(await reset, "READY");
        await expectClipboard(external);
        await press(`${modifier}+v`);
        assert.equal(await readonly.evaluate(() => window.editorFixture.read(true)), original);
        await press(`${modifier}+c`);
        await expectClipboard(original);
        await readonly.locator("#fixture").screenshot({ path: join(output, `${mode}-readonly.png`), caret: "hide" });
      } finally { await readonly.close(); }
      evidence.profiles.push({ mode, copied, external, paste, pasted, redoKey, cutUndone, pasteUndone, redone,
        cutUndoRestoredSource: cutUndone === original, pasteUndoRestoredPrevious: pasteUndone === cutUndone,
        nativeRedoEvent, redoRestoredPaste: (mode === "rust" || nativeRedoEvent) && redone === pasted,
        readonlyCutClipboard, readonlyGuard: true, states,
        inputEvents: await page.evaluate(() => window.systemInputEvents) });
    } finally {
      if (provider && provider.exitCode === null && provider.signalCode === null) {
        const exited = once(provider, "exit"); provider.kill("SIGTERM"); await exited;
      }
      await page.close();
    }
  }
  await writeFile(join(output, "system-clipboard.json"), JSON.stringify(evidence, null, 2));
  console.log(`${engine}: verified system Copy/Cut/Paste and read-only guards; retained stock Redo behavior and required exact Hickory history.`);
}

async function verifyNativeReplay() {
  const evidence = [];
  for (const mode of ["native", "rust"]) {
    const page = await open(mode, "one café 😀\nsecond line\n");
    try {
      const input = page.getByRole("textbox", { name: "Source editor" });
      await input.focus();
      await input.evaluate((element) => element.setSelectionRange(3, 3));
      const steps = [];
      async function record(action) {
        const view = await input.evaluate((element) => ({
          text: element.value,
          selection: [element.selectionStart, element.selectionEnd, element.selectionDirection],
          hover: element.matches(":hover"),
          cursor: getComputedStyle(element).cursor,
        }));
        const source = await page.evaluate(() => window.editorFixture.read(true));
        steps.push({ action, ...view, source });
        await page.locator("#fixture").screenshot({
          path: join(output, `${mode}-${steps.length}.png`),
          caret: "hide",
        });
      }
      await record("initial");
      for (const key of ["x", "ArrowLeft", "Shift+ArrowRight", "Backspace", "Enter"]) {
        await input.press(key);
        await record(key);
      }

      const firstRow = await input.evaluate(element => {
        const style = getComputedStyle(element);
        const rect = element.getBoundingClientRect();
        const canvas = document.createElement("canvas").getContext("2d");
        canvas.font = style.font;
        const left = rect.left + parseFloat(style.paddingLeft);
        return { start: left + 1, end: left + canvas.measureText("one").width - 1,
          y: rect.top + parseFloat(style.paddingTop) + parseFloat(style.lineHeight) / 2 };
      });
      await page.mouse.move(firstRow.start, firstRow.y);
      await record("hover");
      await page.mouse.down();
      await page.mouse.move(firstRow.end, firstRow.y, { steps: 6 });
      await page.mouse.up();
      await record("drag-selection");
      evidence.push(steps);
    } finally { await page.close(); }
  }
  let equalPixels = 0;
  for (let i = 1; i <= evidence[0].length; i++) {
    const native = await readFile(join(output, `native-${i}.png`));
    const rust = await readFile(join(output, `rust-${i}.png`));
    equalPixels += Number(native.equals(rust));
  }
  await writeFile(join(output, "trace.json"), JSON.stringify({ engine, version: browser.version(), native: evidence[0], rust: evidence[1], equalPixels }, null, 2));
  for (const steps of evidence) {
    const hover = steps.find(step => step.action === "hover");
    assert.equal(hover.hover, true);
    const drag = steps.find(step => step.action === "drag-selection");
    assert.ok(drag.selection[0] < drag.selection[1], "Physical drag did not select source text.");
    for (const step of steps) assert.equal(step.source, step.text);
  }
  assert.deepEqual(evidence[0], evidence[1]);
  assert.equal(equalPixels, evidence[0].length);
  console.log(`${engine}: matched ${evidence[0].length} native keyboard, hover and selection states; ${equalPixels} byte-identical PNGs.`);
}

function copySourceSelection(field) {
  return field.evaluate(element => {
    const clipboardData = new DataTransfer();
    const event = new ClipboardEvent("copy", { bubbles: true, cancelable: true });
    Object.defineProperty(event, "clipboardData", { value: clipboardData });
    element.dispatchEvent(event);
    return clipboardData.getData("text/plain");
  });
}

async function verifyWrappedPointer() {
  const point = (field, row, prefix) => field.evaluate((element, { row, prefix }) => {
    const style = getComputedStyle(element);
    const rect = element.getBoundingClientRect();
    const canvas = document.createElement("canvas").getContext("2d");
    canvas.font = style.font;
    return {
      x: rect.left + parseFloat(style.paddingLeft) + canvas.measureText(prefix).width + 1,
      y: rect.top + parseFloat(style.paddingTop) + parseFloat(style.lineHeight) * (row + 0.5),
    };
  }, { row, prefix });
  async function verifyAffinity(page, authored, projection, indent = "") {
    const field = page.locator("textarea");
    const first = projection.split("\n", 1)[0];
    const at = first.length;
    const caret = () => field.evaluate(element => [element.selectionStart, element.selectionEnd]);
    const [modifier] = await wholeDocumentKeys(page);
    for (const upstream of [true, false]) {
      const hit = await point(field, upstream ? 0 : 1, upstream ? first : indent);
      const expected = at + (upstream ? 0 : indent.length + 1);
      await page.mouse.click(hit.x, hit.y);
      assert.deepEqual(await caret(), [expected, expected], "Pointer places the caret on the requested visual row.");
      await page.locator("#fixture").evaluate(async (fixture, taller) => {
        fixture.style.height = taller ? "240px" : "216px";
        await new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve)));
      }, upstream);
      assert.equal(await field.inputValue(), projection, "A height-only resize preserves the soft breaks.");
      assert.deepEqual(await caret(), [expected, expected], "A height-only resize retains the caret's visual row.");
      await page.keyboard.insertText("!");
      assert.equal(await page.evaluate(() => window.editorFixture.read(true)), authored.slice(0, at) + "!" + authored.slice(at));
      await page.keyboard.press(modifier + "+z");
      assert.equal(await page.evaluate(() => window.editorFixture.read(true)), authored);
      assert.deepEqual(await caret(), [expected, expected], "Undo retains the caret's visual row.");
    }
  }

  const code = "render(alpha,beta,gamma,delta,epsilon,zeta,eta,theta,iota,kappa,lambda);";
  const codePage = await open("wrap-code", code, 246);
  try {
    const field = codePage.locator("textarea");
    await codePage.waitForFunction(() => document.querySelector("textarea").value.includes("\n "));
    const projection = await field.inputValue();
    assert.equal(projection.replace(/\n +/g, ""), code);
    const indent = projection.split("\n")[1].match(/^ +/)[0];
    await verifyAffinity(codePage, code, projection, indent);
  } finally { await codePage.close(); }

  const source = "one café 😀 repeated words and another line of prose " +
    "with several glyphs to select across the continuation";
  const width = 246;
  const wrapped = await open("wrap-prose", source, width);
  try {
    const input = wrapped.locator("textarea");
    await wrapped.waitForFunction(() => document.querySelector("textarea").value.includes("\n"));
    const projection = await input.inputValue();
    assert.equal(projection.replaceAll("\n", ""), source);
    const rows = projection.split("\n");
    const word = rows[1].match(/[a-z]{3,}/i);
    assert.ok(word, "The wrapped continuation must contain a complete word.");
    const wordStart = rows[0].length + 1 + word.index;
    const target = word.index + Math.floor(word[0].length / 2);
    await verifyAffinity(wrapped, source, projection);
    const native = await open("native", projection, width);
    try {
      await native.locator("#fixture").evaluate(element => { element.style.width = "100vw"; });
      const expected = [];
      for (const [page, label] of [[native, "native"], [wrapped, "rust"]]) {
        const field = page.locator("textarea");
        const inspect = async action => {
          const selection = await field.evaluate(element =>
            [element.selectionStart, element.selectionEnd, element.selectionDirection]);
          await page.locator("#fixture").screenshot({ path: join(output, label + "-" + action + ".png"), caret: "hide" });
          return selection;
        };
        const continuation = await point(field, 1, rows[1].slice(0, target));
        await page.mouse.dblclick(continuation.x, continuation.y);
        const selectedWord = await inspect("wrap-word");
        assert.deepEqual(selectedWord.slice(0, 2), [wordStart, wordStart + word[0].length]);
        if (label === "rust") assert.equal(await copySourceSelection(field), word[0]);

        // Start outside the selected word so the pointer begins a new
        // selection instead of dragging the existing text.
        const first = await point(field, 0, rows[0].slice(0, 1));
        await page.mouse.move(first.x, first.y);
        await page.mouse.down();
        await page.mouse.move(continuation.x, continuation.y, { steps: 8 });
        await page.mouse.up();
        const drag = await inspect("wrap-drag");
        assert.ok(drag[0] < rows[0].length && drag[1] > rows[0].length + 1, "The drag must cross a wrap.");
        if (label === "rust") {
          assert.equal(await copySourceSelection(field), projection.slice(drag[0], drag[1]).replaceAll("\n", ""));
          assert.equal(await page.evaluate(() => window.editorFixture.read(true)), source);
        }
        expected.push([selectedWord, drag]);
      }
      assert.deepEqual(expected[1], expected[0]);
      for (const action of ["wrap-word", "wrap-drag"]) {
        const stock = await readFile(join(output, "native-" + action + ".png"));
        const actual = await readFile(join(output, "rust-" + action + ".png"));
        assert.ok(stock.equals(actual), "The " + action + " viewport differed from the native textarea.");
      }
      const [start, end] = expected[1][1].slice(0, 2).map(offset =>
        projection.slice(0, offset).replaceAll("\n", "").length);
      await wrapped.keyboard.press("Backspace");
      assert.equal(await wrapped.evaluate(() => window.editorFixture.read(true)), source.slice(0, start) + source.slice(end));
      const [modifier] = await wholeDocumentKeys(wrapped);
      await wrapped.keyboard.press(modifier + "+z");
      assert.equal(await wrapped.evaluate(() => window.editorFixture.read(true)), source);
      assert.equal(await copySourceSelection(input), source.slice(start, end));
      console.log(engine + ": retained caret affinity in prose and code, and matched native word and drag captures.");
    } finally { await native.close(); }
  } finally { await wrapped.close(); }
}

async function verifyBrowser() {
  await verifyNativeReplay();
  const mixed = await open("rust", "a😀\r\nb\r\n");
  const input = mixed.getByRole("textbox", { name: "Source editor" });
  await input.focus();
  await input.evaluate((element) => element.setSelectionRange(1, 3));
  await mixed.keyboard.insertText("🐾");
  // This source-mapping witness needs two distinct actions. Navigation ends
  // the typing run; the separate native-history witness checks grouping.
  await input.press("ArrowLeft");
  await input.press("ArrowRight");
  await input.press("Enter");
  assert.equal(await mixed.evaluate(() => window.editorFixture.read(true)), "a🐾\r\n\r\nb\r\n");
  await input.press("Meta+z");
  assert.equal(await mixed.evaluate(() => window.editorFixture.read(true)), "a🐾\r\nb\r\n");
  await input.press("Meta+z");
  assert.equal(await mixed.evaluate(() => window.editorFixture.read(true)), "a😀\r\nb\r\n");
  assert.deepEqual(await input.evaluate((element) => [element.selectionStart, element.selectionEnd]), [1, 3]);
  await input.evaluate((element) => element.dispatchEvent(new InputEvent("beforeinput", {
    inputType: "historyRedo", bubbles: true, cancelable: true,
  })));
  assert.equal(await mixed.evaluate(() => window.editorFixture.read(true)), "a🐾\r\nb\r\n");
  await mixed.close();
  console.log("Replaced a supplementary character and preserved CRLF source.");

  const source = demo.repeat(128) + "\nBrowser workload end";
  const large = await open("rust", source);
  const viewport = large.locator(".rust-editor");
  const largeInput = large.getByRole("textbox", { name: "Source editor" });
  const [modifier, startKey, endKey] = await wholeDocumentKeys(large);
  await largeInput.press(`${modifier}+${endKey}`);
  await large.waitForFunction(() => document.querySelector("textarea").value.endsWith("Browser workload end"));
  assert.ok(await largeInput.evaluate(element => element.selectionStart === element.value.length));
  await largeInput.press(`${modifier}+${startKey}`);
  await large.waitForFunction(start => document.querySelector("textarea").value.startsWith(start), demo.slice(0, 24));
  assert.ok(await largeInput.evaluate(element => element.selectionStart === 0));
  await largeInput.press(`${modifier}+${endKey}`);
  await large.waitForFunction(() => document.querySelector("textarea").value.endsWith("Browser workload end"));
  const units = await largeInput.evaluate((element) => element.value.length);
  assert.ok(units <= 32768);
  const point = await largeInput.evaluate((element) => {
    const frame = element.getBoundingClientRect();
    return { x: frame.left + 3, y: frame.top + ((element.value.match(/\n/g)?.length ?? 0) + 0.5) * 18 };
  });
  await large.mouse.click(point.x, point.y);
  await large.keyboard.press("x");
  assert.equal(await large.evaluate(() => window.editorFixture.read(false)), "xBrowser workload end");
  assert.ok(await largeInput.evaluate((element) => element.value.endsWith("xBrowser workload end")));
  await large.locator("#fixture").screenshot({ path: join(output, "large-tail.png"), caret: "hide" });
  await largeInput.press("ArrowLeft");
  await largeInput.press("ArrowRight");
  await viewport.evaluate((element) => { element.scrollTop = 0; });
  await large.waitForFunction(() => !document.querySelector("textarea").value.includes("Browser workload end"));
  await large.keyboard.press("y");
  assert.equal(await large.evaluate(() => window.editorFixture.read(false)), "xyBrowser workload end");
  await viewport.evaluate((element) => { element.scrollTop = 0; });
  await large.waitForFunction(() => !document.querySelector("textarea").value.includes("Browser workload end"));
  await largeInput.press("Meta+z");
  assert.equal(await large.evaluate(() => window.editorFixture.read(false)), "xBrowser workload end");
  await large.waitForFunction(() => document.querySelector("textarea").value.endsWith("xBrowser workload end"));
  await largeInput.press("Meta+z");
  assert.equal(await large.evaluate(() => window.editorFixture.read(false)), "Browser workload end");
  await largeInput.press("Meta+Shift+z");
  await largeInput.press("Control+y");
  assert.equal(await large.evaluate(() => window.editorFixture.read(false)), "xyBrowser workload end");
  await largeInput.press("Meta+z");
  await large.keyboard.insertText("!");
  await largeInput.press("Meta+Shift+z");
  assert.equal(await large.evaluate(() => window.editorFixture.read(false)), "x!Browser workload end");
  console.log(`Edited the end of ${Buffer.byteLength(source)} bytes with a ${units}-unit native window and resumed the parked caret.`);
  await large.close();

  const middle = 450_000;
  const giantLine = "start" + "a".repeat(middle - 5) + "MIDDLE" + "a".repeat(900_000 - middle - 6) + "🐝tail";
  const following = "after the long line\r\n" + "ordinary row\r\n".repeat(40);
  const giant = await open("rust", giantLine + "\r\n" + following);
  const field = giant.getByRole("textbox", { name: "Source editor" });
  async function expectGiant(expected, stage) {
    const actual = await giant.evaluate(() => window.editorFixture.read(true));
    assert.ok(actual === expected, `${stage}: length ${actual.length}, prefix ${JSON.stringify(actual.slice(0, 12))}, middle ${JSON.stringify(actual.slice(middle - 5, middle + 13))}, end of long row ${JSON.stringify(actual.slice(899_998, 900_021))}`);
  }
  await field.focus();
  assert.ok(await field.evaluate((element) => element.value.length <= 32768 && !element.value.includes("🐝tail")));
  await field.evaluate((element) => element.setSelectionRange(0, 5));
  const giantViewport = giant.locator(".rust-editor");
  await giantViewport.evaluate((element, middle) => {
    const measure = document.querySelector(".rust-editor-caret-measure");
    measure.textContent = "0".repeat(256);
    const width = measure.getBoundingClientRect().width / 256;
    element.scrollLeft = (middle - 20) * width;
  }, middle);
  await giant.waitForFunction(() => {
    const field = document.querySelector("textarea");
    return field.value.includes("MIDDLE") && field.value.length <= 4096;
  });
  assert.equal(await field.evaluate((element) => {
    const data = new DataTransfer();
    const event = new ClipboardEvent("copy", { cancelable: true });
    Object.defineProperty(event, "clipboardData", { value: data });
    element.dispatchEvent(event);
    return data.getData("text/plain");
  }), "start", "panning retains the parked source selection");
  const middlePoint = await field.evaluate((element) => {
    const style = getComputedStyle(element);
    const measure = document.querySelector(".rust-editor-caret-measure");
    const text = document.createTextNode(element.value);
    measure.replaceChildren(text);
    const caret = document.createRange();
    caret.setStart(text, element.value.indexOf("MIDDLE") + 2);
    caret.collapse(true);
    const advance = caret.getBoundingClientRect().left - measure.getBoundingClientRect().left;
    const rect = element.getBoundingClientRect();
    return { x: rect.left + parseFloat(style.paddingLeft) + advance - element.scrollLeft,
      y: rect.top + parseFloat(style.lineHeight) / 2 };
  });
  await giant.locator("#fixture").screenshot({ path: join(output, "long-line-middle.png"), caret: "hide" });
  await giant.mouse.click(middlePoint.x + 1, middlePoint.y);
  const clicked = await field.evaluate((element) => ({ offset: element.selectionStart - element.value.indexOf("MIDDLE"),
    left: element.scrollLeft, outer: element.closest(".rust-editor").scrollLeft, focus: document.activeElement === element }));
  assert.equal(clicked.offset, 2, `native click at ${JSON.stringify(middlePoint)} gave ${JSON.stringify(clicked)}`);
  await giant.keyboard.insertText("x");
  await expectGiant(giantLine.slice(0, middle + 2) + "x" + giantLine.slice(middle + 2) + "\r\n" + following, "edit at panned offset");
  await field.press("Meta+z");
  await expectGiant(giantLine + "\r\n" + following, "undo the panned edit");
  const beforeWheel = await giantViewport.evaluate((element) => element.scrollLeft);
  await giant.mouse.move(middlePoint.x, middlePoint.y);
  await giant.mouse.wheel(120, 0);
  await giant.waitForFunction((before) => document.querySelector(".rust-editor").scrollLeft > before, beforeWheel);
  await field.press("End");
  assert.ok(await field.evaluate((element) => element.value.length <= 32768
    && element.value.slice(element.selectionStart - "🐝tail".length, element.selectionStart) === "🐝tail"
    && element.scrollLeft > 0));
  await giant.keyboard.insertText("!");
  await giant.locator("#fixture").screenshot({ path: join(output, "long-line-tail.png"), caret: "hide" });
  await expectGiant(giantLine + "!\r\n" + following, "edit at End");
  await field.press("Home");
  assert.ok(await field.evaluate((element) => element.selectionStart === 0 && element.scrollLeft === 0));
  await giant.keyboard.insertText("?");
  await expectGiant("?" + giantLine + "!\r\n" + following, "edit at Home");
  await giant.locator(".rust-editor").evaluate((element) => { element.scrollTop = 18; });
  await giant.waitForFunction(() => document.querySelector("textarea").value.startsWith("after the long line\n"));
  await giant.keyboard.insertText("+");
  await expectGiant("?+" + giantLine + "!\r\n" + following, "resume parked caret");
  await field.press("Home");
  await field.press("Enter");
  await expectGiant("\r\n?+" + giantLine + "!\r\n" + following, "preserve clipped CRLF");
  console.log(`Panned through a ${giantLine.length}-unit line, edited its middle and both ends, and reached the rows beneath it.`);
  await giant.close();

  const leading = "short row\nshort row\n";
  const lastLine = await open("rust", leading + giantLine);
  const lastField = lastLine.getByRole("textbox", { name: "Source editor" });
  await lastField.focus();
  assert.ok(await lastField.evaluate((element) => element.value.startsWith("short row\nshort row\n")
    && element.closest(".rust-editor").scrollWidth > element.clientWidth), "keep the leading rows at the start of a scrollable long row");
  await lastField.evaluate((element, start) => element.setSelectionRange(start, start), leading.length);
  await lastField.press("End");
  await lastLine.keyboard.insertText("!");
  assert.ok(await lastLine.evaluate(() => window.editorFixture.read(true)) === leading + giantLine + "!", "edit at the last line's End");
  await lastLine.close();

  const scaledText = "b".repeat(1_800_000) + "SCALED" + "b".repeat(600_000 - 6);
  const scaled = await open("rust", scaledText);
  const scaledViewport = scaled.locator(".rust-editor");
  const extent = await scaledViewport.evaluate((element) => {
    const width = element.scrollWidth;
    element.scrollLeft = (width - element.clientWidth) * 0.75;
    return width;
  });
  assert.equal(extent, 8_000_000, "keep the DOM scroll width within the configured cap");
  await scaled.waitForFunction(() => {
    const field = document.querySelector("textarea");
    return field.value.length <= 4096 && field.value.includes("SCALED");
  });
  await scaled.close();
  console.log("Reached the last quarter of a 2,400,000-unit row with a capped native scrollbar.");

  const allSource = "start\r\n" + "row😀\r\n".repeat(9000) + "document tail";
  const all = await open("rust", allSource);
  const allField = all.getByRole("textbox", { name: "Source editor" });
  const allViewport = all.locator(".rust-editor");
  const readAll = () => all.evaluate(() => window.editorFixture.read(true));
  const clipboard = (type, text = "") => allField.evaluate((element, { type, text }) => {
    const clipboardData = new DataTransfer();
    clipboardData.setData("text/plain", text);
    const event = new ClipboardEvent(type, { bubbles: true, cancelable: true });
    // Supply the private payload directly. Firefox may replace constructor data for synthetic events.
    Object.defineProperty(event, "clipboardData", { value: clipboardData });
    const initial = event.clipboardData?.getData("text/plain");
    element.dispatchEvent(event);
    return { handled: event.defaultPrevented, text: event.clipboardData?.getData("text/plain"), initial };
  }, { type, text });
  await allField.press("Meta+a");
  await allViewport.evaluate((element) => { element.scrollTop = element.scrollHeight; });
  await all.waitForFunction(() => document.querySelector("textarea").value.endsWith("document tail"));
  assert.ok(await allField.evaluate((element) => element.selectionStart === 0
    && element.selectionEnd === element.value.length && element.value.length < 32768));
  const copied = await clipboard("copy");
  assert.ok(copied.handled && copied.text === allSource, "copy publishes the full exact source");
  await allField.evaluate((element) => { element.readOnly = true; });
  const refused = await clipboard("cut", "unchanged");
  assert.ok(refused.handled && refused.text === refused.initial, "read-only cut leaves the clipboard untouched");
  assert.ok(await readAll() === allSource, "read-only cut retains source");
  await allField.evaluate((element) => { element.readOnly = false; });
  const cut = await clipboard("cut");
  assert.ok(cut.handled && cut.text === allSource, "cut publishes the full exact source");
  assert.equal(await readAll(), "");
  await allField.press("Meta+z");
  assert.ok(await readAll() === allSource, "undo restores the full source after cut");
  const inputEvents = [];
  await all.exposeFunction("recordSelectionInput", (event) => { inputEvents.push(event); });
  await allField.evaluate((element) => {
    for (const name of ["beforeinput", "input", "compositionstart", "compositionend"]) {
      element.addEventListener(name, (event) => window.recordSelectionInput([
        event.type, event.inputType, event.data?.slice(0, 24), event.isComposing, event.cancelable,
      ]), { capture: true });
    }
  });
  await all.keyboard.insertText("type over all");
  const typed = await readAll();
  assert.ok(typed === "type over all", `typing replaces the entire selection; got ${JSON.stringify(typed.slice(0, 20))}, events ${JSON.stringify(inputEvents)}`);
  await allField.press("Meta+z");
  const pasted = await clipboard("paste", "📝\r\nnew\n");
  assert.ok(pasted.handled && pasted.text === "📝\r\nnew\n", "paste uses the clipboard payload");
  assert.ok(await readAll() === "📝\r\nnew\n", "paste replaces the entire selection with exact text");
  await allField.press("Meta+z");
  await allField.press("Backspace");
  assert.equal(await readAll(), "");
  await allField.press("Meta+z");
  assert.ok(await readAll() === allSource, "undo restores the full source after deletion");
  console.log("Selected across browser windows and verified exact clipboard, replacement, and undo.");
  await all.close();

  const rows = Array.from({ length: 150 }, (_, index) => index === 14 ? "x\r\n" : `row ${index} 🐝\r\n`);
  const sourceRows = rows.join("");
  const extended = await open("rust", sourceRows);
  const extendedField = extended.getByRole("textbox", { name: "Source editor" });
  const at = (line) => rows.slice(0, line).join("").length + 2;
  await extendedField.focus();
  await extendedField.evaluate((element) => {
    const start = Array.from(element.value.matchAll(/\n/g))[2].index + 3;
    element.setSelectionRange(start, start);
  });
  const extend = async (arrow, count) => {
    await extended.keyboard.down("Shift");
    for (let i = 0; i < count; i++) await extended.keyboard.press(arrow);
    await extended.keyboard.up("Shift");
  };
  const copySelection = (field = extendedField) => copySourceSelection(field);
  const mixedColumns = ["abcdefghij\r\n", ...Array.from({ length: 96 }, (_, index) =>
    ["a\tbcd", "🐝🐝abcdefghijkl", "a", "abcdefghij", "a\u0301bcdefghij"][index % 5] + "\r\n")].join("");
  async function visualColumns(mode) {
    const page = await open(mode, mixedColumns);
    const field = page.getByRole("textbox", { name: "Source editor" });
    await field.focus();
    await field.evaluate((element) => element.setSelectionRange(5, 5));
    const states = [];
    for (const [arrow, count] of [["ArrowDown", 11], ["ArrowDown", 1], ["ArrowDown", 1], ["ArrowDown", 52],
      ["ArrowDown", 1], ["ArrowDown", 1], ["ArrowUp", 3]]) {
      await page.keyboard.down("Shift");
      for (let i = 0; i < count; i++) await page.keyboard.press(arrow);
      await page.keyboard.up("Shift");
      const selected = mode === "rust" ? (await copySelection(field)).replace(/\r\n/g, "\n")
        : await field.evaluate((element) => element.value.slice(element.selectionStart, element.selectionEnd));
      states.push({ length: selected.length, tail: selected.slice(-24) });
    }
    await page.close();
    return states;
  }
  const nativeColumns = await visualColumns("native");
  const rustColumns = await visualColumns("rust");
  assert.deepEqual(rustColumns, nativeColumns);
  await writeFile(join(output, "visual-columns.json"), JSON.stringify({ engine, nativeColumns, rustColumns }, null, 2));
  console.log("Matched native Shift-arrow selections across tabs, emoji, and short rows.");

  // Compare a real native textarea with a Rust textarea that must cross a
  // window boundary. Inspect the whole selected source through its clipboard.
  async function documentBoundaries(mode) {
    const page = await open(mode, sourceRows);
    const field = page.getByRole("textbox", { name: "Source editor" });
    try {
      const [modifiers, up, down] = await wholeDocumentKeys(page);
      await field.focus();
      await field.evaluate(element => element.setSelectionRange(6, 6));
      const selectedSource = async () => mode === "rust" ? await copySelection(field)
        : await field.evaluate(element => element.value.slice(element.selectionStart, element.selectionEnd));
      const context = () => field.evaluate(element => ({
        before: element.value.slice(Math.max(0, element.selectionStart - 12), element.selectionStart),
        after: element.value.slice(element.selectionEnd, element.selectionEnd + 12),
        collapsed: element.selectionStart === element.selectionEnd,
      }));
      const states = [];
      for (const key of [down, up]) {
        await field.press(`${modifiers}+Shift+${key}`);
        const text = await selectedSource();
        const direction = await field.evaluate(element => element.selectionDirection);
        states.push({ text, direction });
      }
      await field.press(`${modifiers}+${down}`);
      states.push(await context());
      await page.keyboard.insertText("!");
      assert.equal((await page.evaluate(() => window.editorFixture.read(true))).replace(/\r\n/g, "\n"),
        sourceRows.replace(/\r\n/g, "\n") + "!");
      await field.press(`${modifiers}+${up}`);
      states.push(await context());
      return states;
    } finally {
      await page.close();
    }
  }
  const [nativeEnd, nativeStart, ...nativeCarets] = await documentBoundaries("native");
  const [rustEnd, rustStart, ...rustCarets] = await documentBoundaries("rust");
  for (const [native, rust] of [[nativeEnd, rustEnd], [nativeStart, rustStart]]) {
    assert.ok(rust.text === native.text.replace(/\n/g, "\r\n"),
      `Document-boundary shortcut selected ${rust.text.length} units instead of the native range of ${native.text.length} normalized units`);
    assert.equal(rust.direction, native.direction);
  }
  assert.deepEqual(rustCarets, nativeCarets);
  console.log("Matched native document-boundary navigation and selection across virtual windows.");

  await extend("ArrowDown", 82);
  assert.equal(await copySelection(), sourceRows.slice(at(3), at(85)));
  assert.ok(await extendedField.evaluate((element) => element.value.length < 32768 && !element.value.includes("row 3 🐝")));
  await extend("ArrowUp", 84);
  assert.equal(await copySelection(), sourceRows.slice(at(1), at(3)));
  assert.equal(await extendedField.evaluate((element) => element.selectionDirection), "backward");
  await extendedField.press("Backspace");
  assert.equal(await extended.evaluate(() => window.editorFixture.read(true)), sourceRows.slice(0, at(1)) + sourceRows.slice(at(3)));
  await extendedField.press("Meta+z");
  assert.equal(await copySelection(), sourceRows.slice(at(1), at(3)));
  console.log("Extended a selection across textarea windows and reversed past its original source anchor.");

  await extended.setViewportSize({ width: 560, height: 300 });
  await extended.locator("#fixture").evaluate((element) => { element.style.marginTop = "32px"; });
  const dragViewport = extended.locator(".rust-editor");
  await dragViewport.evaluate((element) => { element.scrollTop = 12 * 18; });
  await extended.waitForFunction(() => document.querySelector(".rust-editor").scrollTop === 12 * 18);
  const frame = await dragViewport.boundingBox();
  const x = frame.x + 3;
  await extended.mouse.move(x, frame.y + (20 - 12 + 0.5) * 18);
  await extended.mouse.down();
  await extended.mouse.move(x, frame.y + frame.height + 24);
  await extended.waitForFunction(() => !document.querySelector("textarea").value.includes("row 20 🐝"));
  const dragged = await copySelection();
  assert.ok(dragged.startsWith(rows[20]) && dragged.length > 300, "downward drag retains the original source anchor");
  await extended.mouse.move(x, frame.y - 16);
  await extended.waitForFunction(() => document.querySelector(".rust-editor").scrollTop === 0);
  await extended.mouse.up();
  assert.equal(await copySelection(), rows.slice(0, 20).join(""));
  assert.equal(await extendedField.evaluate((element) => element.selectionDirection), "backward");
  await extended.locator("#fixture").screenshot({ path: join(output, "drag-selection.png"), caret: "hide" });
  console.log("Dragged past both viewport edges and retained the reversed exact source range.");
  // Let browser shutdown close the page after the captured pointer gesture.


}

async function open(mode, source, width = 560, setup) {
  const page = await browser.newPage({ viewport: { width, height: 216 }, deviceScaleFactor: 1 });
  await setup?.(page);
  await page.route("**/fixture-source", (route) => route.fulfill({ body: source, contentType: "text/plain; charset=utf-8" }));
  await page.route("**/fixture-editor.wasm", (route) => route.fulfill({ body: wasm, contentType: "application/wasm" }));
  await page.goto(`${url}?mode=${mode}`);
  await page.locator("#fixture[data-ready=true]").waitFor();
  return page;
}

async function verifyRoom() {
  const origin = process.env.HICKORY_RUST_ROOM_ORIGIN;
  const room = process.env.HICKORY_RUST_ROOM_ID;
  const packaged = process.env.HICKORY_RUST_ROOM_ASSETS;
  const bindings = process.env.HICKORY_RUST_ROOM_BINDINGS;
  const roomWasm = process.env.HICKORY_RUST_ROOM_WASM;
  assert(origin && room && (packaged || bindings && roomWasm), "Supply an owned room origin, room ID and packaged assets or generated bindings.");
  const local = packaged ? undefined : await Promise.all([readFile(bindings), readFile(roomWasm)]);
  const seed = "one 😀\r\nsecond line\r\n";
  const params = new URLSearchParams({ mode: "room", engine: origin, room });
  if (packaged) params.set("roomAssets", packaged);
  const live = `${url}?${params}`;
  const opened = [];
  let hold = true;
  async function peer(address = live, { saved, holdSync = false, blackhole = false, state = "synced" } = {}) {
    const page = await browser.newPage();
    if (!nativeCompare) await page.clock.install();
    opened.push(page);
    page.on("pageerror", (error) => console.error("Room editor:", error));
    page.on("console", (message) => { if (message.type() === "error") console.error("Room browser:", message.text()); });
    const updates = [];
    const link = { blackhole, connections: 0, frames: [] };
    const inbound = [];
    link.releaseSync = () => {
      holdSync = false;
      for (const send of inbound.splice(0)) send();
    };
    if (saved !== undefined) await page.route("**/fixture-source", route =>
      route.fulfill({ body: saved, contentType: "text/plain; charset=utf-8" }));
    if (local) {
      const [module, bytes] = local;
      await page.route((address) => address.pathname === "/fixture-room.js", (route) => route.fulfill({ body: module, contentType: "text/javascript" }));
      await page.route("**/hick_editor_bg.wasm", (route) => route.fulfill({ body: bytes, contentType: "application/wasm" }));
    }
    if (!nativeCompare) await page.routeWebSocket((address) => address.pathname === "/api/ws", (client) => {
      link.connections++;
      const server = client.connectToServer();
      const summary = (message) => typeof message === "string" ? "text" : [message.length, ...message.subarray(0, 3)];
      server.onMessage((message) => {
        link.frames.push(["in", summary(message)]);
        if (link.blackhole) return;
        if (holdSync && typeof message !== "string" && message[0] === 0) inbound.push(() => client.send(message));
        else client.send(message);
      });
      client.onMessage((message) => {
        link.frames.push(["out", summary(message)]);
        if (link.blackhole) return;
        if (hold && typeof message !== "string" && message[0] === 0 && message[1] === 0 && message[2] === 2) {
          updates.push(() => server.send(message));
        } else server.send(message);
      });
    });
    await page.goto(address);
    await page.locator(`#fixture[data-room=${state}]`).waitFor();
    return { page, updates, link, input: page.getByRole("textbox", { name: "Source editor" }) };
  }
  async function edit(peer, atEnd, text) {
    await peer.input.focus();
    await peer.input.evaluate((input, end) => {
      const offset = end ? input.value.length - 1 : 0;
      input.setSelectionRange(offset, offset);
    }, atEnd);
    await peer.page.keyboard.insertText(text);
  }
  const read = (peer) => peer.page.evaluate(() => window.editorFixture.read(true));
  async function expectSource(peer, text) {
    try {
      await peer.page.waitForFunction((source) => window.editorFixture.read(true) === source, text, { timeout: 8000 });
    } catch (error) {
      const state = await peer.page.locator("#fixture").getAttribute("data-room");
      throw new Error(JSON.stringify({ state, actual: await read(peer), expected: text, connections: peer.link.connections, frames: peer.link.frames }), { cause: error });
    }
  }
  try {
    if (nativeCompare) {
      const browserPeer = await peer();
      assert.equal(await read(browserPeer), seed);
      const client = await browserPeer.page.evaluate(() => window.editorFixture.clientID);
      assert(Number.isInteger(client));
      const endpoint = new URL("/api/ws", origin);
      endpoint.protocol = endpoint.protocol === "https:" ? "wss:" : "ws:";
      endpoint.searchParams.set("doc", `doc:${room}`);
      const capture = join(output, "swiftui");
      const native = promisify(execFile)(nativeCompare,
        ["--verify-browser-peer", endpoint.href, String(client), capture], { timeout: 30_000 });
      const marker = (offset) => browserPeer.page.locator(`.rust-editor-peer-caret[data-offset="${offset}"]`);
      const merged = "xone 😀\r\nsecond lineby\r\n";
      await Promise.all([native, (async () => {
        await marker(4).waitFor({ timeout: 8000 });
        await edit(browserPeer, true, "b");
        await expectSource(browserPeer, "xone 😀\r\nsecond lineb\r\n");
        await marker(1).waitFor({ timeout: 8000 });
        await browserPeer.page.locator("#fixture").screenshot({ path: join(output, "swiftui-peer-caret.png"), caret: "hide" });
        await edit(browserPeer, true, "y");
        assert.equal(await read(browserPeer), merged);
      })()]);
      assert.equal(await readFile(join(capture, "converged-source.txt"), "utf8"), merged);
      console.log(`${engine} and SwiftUI exchanged edits and relative carets in one live room.`);
      return;
    }
    const stalled = await peer(live, { blackhole: true, state: "connecting" });
    assert.equal(await stalled.input.evaluate((input) => input.readOnly), true);
    await stalled.page.clock.fastForward(8_000);
    await stalled.page.locator("#fixture[data-room=offline]").waitFor();
    assert.equal(stalled.link.connections, 1);
    stalled.link.blackhole = false;
    await stalled.page.clock.fastForward(1_000);
    await expectSource(stalled, seed);
    assert.equal(stalled.link.connections, 2);
    await stalled.page.close();

    const [first, second] = await Promise.all([peer(), peer()]);
    assert.equal(await read(first), seed);
    assert.equal(await read(second), seed);
    assert.equal(await second.input.evaluate((input) => input.selectionStart), 0);
    await Promise.all([edit(first, false, "A"), edit(second, true, "B")]);
    assert.equal(await read(first), "Aone 😀\r\nsecond line\r\n");
    assert.equal(await read(second), "one 😀\r\nsecond lineB\r\n");
    assert.equal(first.updates.length, 1);
    assert.equal(second.updates.length, 1);
    hold = false;
    for (const send of [...first.updates, ...second.updates]) send();
    const concurrent = "Aone 😀\r\nsecond lineB\r\n";
    await Promise.all([expectSource(first, concurrent), expectSource(second, concurrent)]);
    assert.equal(await second.input.evaluate((input) => input.selectionStart), concurrent.replace(/\r\n/g, "\n").length - 1);
    const carets = first.page.locator(".rust-editor-peer-caret");
    const peerOffset = concurrent.length - 2;
    await first.page.locator(`.rust-editor-peer-caret[data-offset="${peerOffset}"]`).waitFor();
    assert.equal(await carets.count(), 1);
    await first.page.locator("#fixture").screenshot({ path: join(output, "peer-caret.png"), caret: "hide" });
    await second.input.evaluate((input) => { input.dataset.beforeStall = "true"; });
    second.link.blackhole = true;
    await second.page.clock.fastForward(12_000);
    assert.equal(await second.page.locator("#fixture").getAttribute("data-room"), "synced");
    assert(second.link.frames.filter(([direction, frame]) => direction === "out" && frame[1] === 0 && frame[2] === 0 && frame[3] === 0).length >= 2);
    await second.page.clock.fastForward(5_000);
    await second.page.locator("#fixture[data-room=offline]").waitFor();
    await Promise.all([edit(first, false, "!"), edit(second, true, "?")]);
    assert.equal(await read(first), "!Aone 😀\r\nsecond lineB\r\n");
    assert.equal(await read(second), "Aone 😀\r\nsecond lineB?\r\n");
    await first.page.locator(`.rust-editor-peer-caret[data-offset="${peerOffset + 1}"]`).waitFor();
    await first.page.clock.fastForward(33_000);
    await carets.waitFor({ state: "detached" });
    second.link.blackhole = false;
    const recovered = "!Aone 😀\r\nsecond lineB?\r\n";
    await Promise.all([expectSource(first, recovered), expectSource(second, recovered)]);
    assert.equal(await second.input.getAttribute("data-before-stall"), "true");
    const newcomer = await peer();
    assert.equal(await read(newcomer), recovered);
    await first.page.locator(`.rust-editor-peer-caret[data-offset="${recovered.length - 2}"]`).waitFor();
    const [modifier] = await wholeDocumentKeys(first.page);
    const replay = expected => Promise.all([first, second, newcomer].map(peer => expectSource(peer, expected)));
    await first.input.press(`${modifier}+z`);
    await replay(recovered.slice(1));
    await first.input.press(`${modifier}+Shift+z`);
    await replay(recovered);
    await edit(first, false, "~");
    await expectSource(second, "~" + recovered);
    await first.input.press(`${modifier}+z`);
    await replay(recovered);
    const updatePackets = () => first.link.frames.filter(([direction, frame]) => direction === "out"
      && Array.isArray(frame) && frame[1] === 0 && frame[2] === 0 && frame[3] === 2).length;
    const beforeTyping = updatePackets();
    await first.input.evaluate(input => input.setSelectionRange(0, 0));
    await first.input.pressSequentially("abc");
    await replay("abc" + recovered);
    assert.equal(updatePackets() - beforeTyping, 3, "A typing group did not stream three distinct room updates");
    await first.input.press(`${modifier}+z`);
    await replay(recovered);
    await first.input.press(`${modifier}+Shift+z`);
    await replay("abc" + recovered);
    await first.input.press(`${modifier}+z`);
    await replay(recovered);
    await writeFile(join(output, "collaboration.json"), JSON.stringify({ engine, version: browser.version(), seed, concurrent, recovered, reopened: true,
      streamedTypingUpdates: 3, groupedTypingHistory: true,
      peerCaret: { offset: peerOffset, afterEdit: peerOffset + 1, expired: true, reconnected: recovered.length - 2 } }, null, 2));
    console.log(`${engine}: recovered socket stalls, merged offline edits, verified relative carets, and replayed local history and streamed typing groups with peer edits intact.`);

    const previewRoom = process.env.HICKORY_RUST_PREVIEW_ROOM_ID;
    if (previewRoom) {
      const target = new URL(live);
      target.searchParams.set("room", previewRoom);
      target.searchParams.set("savedPreview", "");
      const saved = Array.from({ length: 200 }, (_, line) => `Preview row ${line} 😀\r\n`).join("");
      const preview = await peer(target.href, { saved, holdSync: true, state: "connecting" });
      const { input, page, link } = preview;
      const viewport = page.locator(".rust-editor");
      const state = () => input.evaluate(element => {
        const top = element.closest(".rust-editor").scrollTop;
        return { top, first: element.value.split("\n", 1)[0], start: element.selectionStart, end: element.selectionEnd,
          direction: element.selectionDirection, focused: document.activeElement === element };
      });
      await expectSource(preview, saved);
      assert.equal(await input.evaluate(element => element.readOnly), true);
      await input.focus();
      await page.keyboard.insertText("blocked");
      await expectSource(preview, saved);
      await viewport.evaluate(element => { element.scrollTop = 100 * 18; });
      await page.waitForFunction(() => document.querySelector("textarea").value.includes("Preview row 100 😀"));
      await viewport.click({ position: { x: 32, y: 9 } });
      await input.evaluate(element => {
        window.originalPreviewInput = element;
        const start = element.value.indexOf("Preview row 100 😀");
        element.setSelectionRange(start + 2, start + 9, "backward");
      });
      const before = await state();
      assert.ok(before.top >= 100 * 18 && before.end > before.start);
      link.releaseSync();
      await page.locator("#fixture[data-room=synced]").waitFor();
      await page.waitForFunction(() => window.originalPreviewInput.readOnly === false);
      assert.equal(await input.evaluate(element => element === window.originalPreviewInput), true);
      assert.deepEqual(await state(), before);
      assert.ok(!link.frames.some(([direction, frame]) => direction === "out" && frame[1] === 0 && frame[2] === 0 && frame[3] === 2));

      const mismatch = saved.replaceAll("\r\n", "\n");
      const stale = await peer(target.href, { saved: mismatch, state: "preview-conflict" });
      assert.equal(await stale.input.evaluate(element => element.readOnly), true);
      await expectSource(stale, mismatch);

      target.searchParams.delete("savedPreview");
      const connected = await peer(target.href);
      await expectSource(connected, saved);
      const row = saved.indexOf("Preview row 100 😀");
      const edited = saved.slice(0, row + 2) + "X" + saved.slice(row + 9);
      await input.focus();
      await page.keyboard.insertText("X");
      await Promise.all([expectSource(preview, edited), expectSource(connected, edited), expectSource(stale, mismatch)]);
      console.log(`${engine}: kept the saved preview, native selection and scroll through room admission; refused a different saved snapshot.`);
    }

    // CodeMirror consumes LF text in the production web editor. Give the mixed
    // room a separate LF source so each editor uses the same UTF-16 coordinates.
    const interop = process.env.HICKORY_RUST_INTEROP_ROOM_ID;
    if (interop) {
      const target = new URL(live);
      target.searchParams.set("room", interop);
      const rust = await peer(target.href);
      target.searchParams.set("mode", "yjs");
      const web = await peer(target.href);
      const source = seed.replaceAll("\r\n", "\n");
      await Promise.all([expectSource(rust, source), expectSource(web, source)]);
      const rustCaret = (offset) => rust.page.locator(`.rust-editor-peer-caret[data-offset="${offset}"]`);
      const webCaret = (offset) => web.page.waitForFunction(point => window.editorFixture.peerCaret() === point, offset);
      await web.input.focus();
      for (let i = 0; i < 5; i++) await web.input.press("ArrowRight");
      await rustCaret(6).waitFor();
      await web.page.keyboard.insertText("J");
      await expectSource(rust, "one 😀J\nsecond line\n");
      await edit(rust, false, "R");
      const mixed = "Rone 😀J\nsecond line\n";
      await expectSource(web, mixed);
      await webCaret(1);
      await rustCaret(8).waitFor();
      await rust.input.evaluate(input => input.setSelectionRange(input.value.length - 1, input.value.length - 1));
      await rust.input.press("ArrowRight");
      await webCaret(mixed.length);
      console.log(`${engine}: CodeMirror and Rust exchanged edits and relative carets across emoji and the end of the shared source.`);
    }
  } finally {
    await Promise.all(opened.map((page) => page.close()));
  }
}
