import assert from "node:assert/strict";
import { execFile, spawn } from "node:child_process";
import { once } from "node:events";
import { access, mkdir, mkdtemp, readFile, rm, stat, writeFile } from "node:fs/promises";
import { createWriteStream } from "node:fs";
import { createServer } from "node:net";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { createInterface } from "node:readline";
import { setTimeout as delay } from "node:timers/promises";
import { promisify } from "node:util";
import { chromium, expect } from "../apps/web/node_modules/@playwright/test/index.mjs";

const hostOnly = process.argv.includes("--host-only");
const nativeEditor = !hostOnly && process.env.HICKORY_RUST_EDITOR === "1";
const run = promisify(execFile);
const binary = resolve(process.env.HICKORY_LINUX_TEST_BINARY ?? (hostOnly
  ? "target/debug/examples/simple_dev"
  : "target/simple-linux/app/bin/hickory-simple"));
await access(binary);
const artifacts = process.env.HICKORY_LINUX_TEST_ARTIFACTS
  ? resolve(process.env.HICKORY_LINUX_TEST_ARTIFACTS) : null;
if (artifacts) await mkdir(artifacts); // Refuse to overwrite an earlier receipt.
const temporary = artifacts ? join(artifacts, "run") : await mkdtemp(join(tmpdir(), "hickory-linux-"));
if (artifacts) await mkdir(temporary);
const project = join(temporary, "workspace");
await mkdir(project);
const file = "note + #é.txt";
const source = join(project, file);
const fixture = nativeEditor
  ? Buffer.from("first line\r\n" + (await readFile("examples/projects/blazor-todos/README.md", "utf8") + "\r\n").repeat(128))
  : Buffer.from("first line\n");
await writeFile(source, fixture);
await writeFile(join(project, "sibling.txt"), "same workspace\n");
const clipboardSource = "café 😀\r\nline β\r\n";
if (nativeEditor) await writeFile(join(project, "clipboard.txt"), clipboardSource);
await writeFile(join(project, "author.md"), [
  '<hick:doc xmlns:hick="http://www.hickorydocs.com/1.0">',
  '<hick:file path="generated.txt">Generated source',
  "</hick:file>",
  "</hick:doc>",
  "",
].join("\n"));
await writeFile(join(project, "generated.txt"), "Generated source\n");
const visualSource = [
  '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">',
  '# Platform colors', '', '| Product | Quantity |', '| --- | --- |', '| Notebook | 2 |', '',
  '<h:math>x^2 + y^2</h:math>', '',
  '<h:diagram renderer="graph">',
  '{"topology":{"nodes":[{"id":"note"}],"edges":[]},"layout":{"note":{"x":20,"y":20,"w":130,"h":50}}}',
  '</h:diagram>', '</h:doc>', '',
].join("\n");
await writeFile(join(project, "colors.md"), visualSource);

async function sparePort() {
  const server = createServer();
  server.listen(0, "127.0.0.1");
  await once(server, "listening");
  const port = server.address().port;
  await new Promise((resolve, reject) => server.close(error => error ? reject(error) : resolve()));
  return port;
}

async function until(read, description) {
  const deadline = Date.now() + 25000;
  do {
    const value = await read();
    if (value) return value;
    await delay(100);
  } while (Date.now() < deadline);
  throw new Error(`Timed out waiting for ${description}`);
}

const debug = hostOnly ? null : `http://127.0.0.1:${await sparePort()}`;
const settings = {
  ...process.env,
  HICKORY_STATE_DIR: join(temporary, ".engine"),
  XDG_DATA_HOME: join(temporary, ".data"),
  XDG_CACHE_HOME: join(temporary, ".cache"),
  XDG_CONFIG_HOME: join(temporary, ".config"),
  SHELL: "/bin/sh",
};
if (debug) settings.QTWEBENGINE_REMOTE_DEBUGGING = new URL(debug).host;
const args = hostOnly
  ? ["--linux-host", project, resolve("target/simple-linux/web"), "0"]
  : ["--port", "0", source];
const app = spawn(binary, args, { env: settings, stdio: ["pipe", "pipe", artifacts ? "pipe" : "inherit"] });
const appLog = artifacts ? createWriteStream(join(artifacts, "application.log")) : null;
if (appLog) {
  app.stdout.pipe(appLog, { end: false });
  app.stderr.pipe(appLog, { end: false });
}
const stopped = once(app, "exit");
let port;
const output = createInterface({ input: app.stdout });
output.on("line", line => {
  const match = /^HICKORY_SIMPLE_PORT (\d+)$/.exec(line);
  if (match) port = Number(match[1]);
});
let browser;

async function menu(page, group, action) {
  await page.locator("nav").getByText(group, { exact: true }).click();
  await page.getByRole("button", { name: action, exact: true }).click();
}

async function verifyNativeEditor(page) {
  const admission = await page.evaluate(async () => {
    const bridge = await window.hickoryQtSource;
    const id = crypto.randomUUID();
    const first = new Promise(resolve => {
      bridge.openPane(id, "source café 😀\r\n".repeat(1_200_000), 0, true, false, resolve);
      bridge.closePane(id);
    });
    try {
      const replacement = new Promise(resolve => bridge.openPane(id, "replacement 😀", 0, true, false, resolve));
      return [await first, await replacement];
    } finally { bridge.closePane(id); }
  });
  assert.deepEqual(admission, [false, true], "A canceled native open blocked reusing the pane.");
  const xdotool = args => run("xdotool", args, { timeout: 3000 });
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  await expect(pane).toBeVisible({ timeout: 25000 });
  await expect(page.locator('[aria-label="Files"] [title="sibling.txt"]')).toBeVisible();
  const bounds = await pane.boundingBox();
  assert.ok(bounds, "The native pane needs a visible editor rectangle.");
  const window = await until(async () => {
    const result = await xdotool(["search", "--onlyvisible", "--all", "--pid", String(app.pid), "--name", "^Hickory Docs"]).catch(() => null);
    return result?.stdout.trim().split("\n")[0];
  }, "the native KDE window");
  const capture = async name => {
    if (!artifacts) return;
    const geometry = (await xdotool(["getwindowgeometry", "--shell", window])).stdout;
    const values = Object.fromEntries(geometry.trim().split("\n").map(line => line.split("=")));
    await run("python3", ["-c", "from PIL import ImageGrab; import sys,os; x,y,w,h=map(int,sys.argv[2:]); ImageGrab.grab(bbox=(x,y,x+w,y+h),xdisplay=os.environ['DISPLAY']).save(sys.argv[1])",
      join(artifacts, name + ".png"), values.X, values.Y, values.WIDTH, values.HEIGHT]);
  };
  await capture("native-open");
  await xdotool(["windowfocus", "--sync", window, "mousemove", "--window", window,
    String(Math.round(bounds.x + 20)), String(Math.round(bounds.y + 10)), "click", "1",
    "key", "--clearmodifiers", "ctrl+End"]);
  const endLine = 1 + fixture.reduce((count, byte) => count + (byte === 10 ? 1 : 0), 0);
  await expect(page.getByLabel("Document status", { exact: true }).getByLabel("Editor position", { exact: true })).toHaveText(`Ln ${endLine}, Col 1`);
  await capture("native-end");
  await xdotool(["key", "--clearmodifiers", "x"]);
  assert.ok((await readFile(source)).equals(fixture), "Typing must only change the editor draft.");
  await xdotool(["key", "--clearmodifiers", "ctrl+s"]);
  const expected = Buffer.concat([fixture, Buffer.from("x")]);
  await until(async () => (await stat(source)).size === expected.length, "the native guarded save");
  assert.ok((await readFile(source)).equals(expected), "Save must preserve every byte outside the native edit.");
  await expect(page.locator('[aria-label="Document status"] [title="Saved"]')).toBeVisible({ timeout: 25000 });
  await capture("native-saved");
  await xdotool(["key", "--clearmodifiers", "ctrl+z"]);
  await expect(page.getByLabel("Document status", { exact: true }).getByLabel("Editor position", { exact: true })).toHaveText(`Ln ${endLine}, Col 1`);
  assert.ok((await readFile(source)).equals(expected), "Undo must remain a draft until saved.");
  await xdotool(["key", "--clearmodifiers", "ctrl+s"]);
  await until(async () => (await stat(source)).size === fixture.length, "the saved native Undo");
  await expect(page.locator('[aria-label="Document status"] [title="Saved"]')).toBeVisible({ timeout: 25000 });
  assert.ok((await readFile(source)).equals(fixture), "Saved Undo must restore every original byte.");
  await xdotool(["key", "--clearmodifiers", "ctrl+shift+z"]);
  await expect(page.getByLabel("Document status", { exact: true }).getByLabel("Editor position", { exact: true })).toHaveText(`Ln ${endLine}, Col 2`);
  await xdotool(["key", "--clearmodifiers", "ctrl+s"]);
  await expect(page.locator('[aria-label="Document status"] [title="Saved"]')).toBeVisible({ timeout: 25000 });
  await until(async () => (await stat(source)).size === expected.length, "the saved native Redo");
  assert.ok((await readFile(source)).equals(expected), "Redo and Save must restore the exact native edit.");
  const openNative = async name => {
    await page.locator('[aria-label="Files"]').locator(`[title=${JSON.stringify(name)}]`).click();
    await expect(page.getByRole("tab", { name: new RegExp(name.replace(/[.*+?^${}()|[\]\\]/g, "\\$&")) })).toHaveAttribute("aria-selected", "true");
    await expect(pane).toBeVisible({ timeout: 25000 });
    const rectangle = await pane.boundingBox();
    assert.ok(rectangle, "The selected tab needs a mounted native pane.");
    await xdotool(["windowfocus", "--sync", window, "mousemove", "--window", window,
      String(Math.round(rectangle.x + 20)), String(Math.round(rectangle.y + 10)), "click", "1"]);
  };
  const keys = (...sequence) => xdotool(["key", "--clearmodifiers", ...sequence]);
  const saved = async (name, text) => {
    await keys("ctrl+s");
    await until(async () => await readFile(join(project, name), "utf8") === text, `exact saved ${name}`);
    await expect(page.locator('[aria-label="Document status"] [title="Saved"]')).toBeVisible({ timeout: 25000 });
  };
  await openNative("clipboard.txt");
  await keys("ctrl+a", "ctrl+c");
  await openNative("sibling.txt");
  await keys("ctrl+a", "ctrl+v");
  await saved("sibling.txt", clipboardSource);
  await capture("native-pasted");
  await keys("ctrl+a", "ctrl+x");
  assert.equal(await readFile(join(project, "sibling.txt"), "utf8"), clipboardSource, "Cut must remain an unsaved draft.");
  await saved("sibling.txt", "");
  await keys("ctrl+z");
  await saved("sibling.txt", clipboardSource);
  await keys("ctrl+a", "ctrl+c");
  await openNative("generated.txt");
  await expect(page.locator('[aria-label="Document status"] [title="Read-only"]')).toBeVisible();
  await keys("ctrl+a", "ctrl+v", "ctrl+x", "x", "ctrl+s");
  // Copy the guarded pane back through a writable pane: disk alone would miss
  // a forbidden transient native edit that the save guard subsequently refused.
  await keys("ctrl+a", "ctrl+c");
  await capture("native-generated-guard");
  await openNative("sibling.txt");
  await keys("ctrl+a", "ctrl+v");
  await saved("sibling.txt", "Generated source\r\n");
  assert.equal(await readFile(join(project, "generated.txt"), "utf8"), "Generated source\n");
  assert.equal(await readFile(join(project, "clipboard.txt"), "utf8"), clipboardSource);
  assert.ok((await readFile(source)).equals(expected), "Switching native panes changed the large saved file.");
  if (artifacts) await writeFile(join(artifacts, "result.json"), JSON.stringify({
    binary, pid: app.pid, window, file, fixtureBytes: fixture.length, savedBytes: expected.length,
    nativeBounds: bounds, canceledOpen: admission, exactSave: true, nativeUndoRedo: true,
    unicodeClipboard: true, cutUndo: true, generatedReadonlyClipboard: true,
  }, null, 2) + "\n");
  console.log(`KDE native source smoke saved an exact edit in ${fixture.length} bytes.`);
}

async function verifyBrowserEditor(page) {
  const editor = page.locator(".cm-content").and(page.locator(`[aria-label=${JSON.stringify(file)}]`));
  const tree = page.locator('[aria-label="Files"]');
  await expect(editor).toHaveText("first line");
  await expect(editor).toHaveAttribute("contenteditable", "true");
  await expect(tree.locator('[title="sibling.txt"]')).toBeVisible();

  const endpoint = new URL("/api/files", page.url());
  const refused = await fetch(endpoint, { headers: { Origin: "https://other.example" } });
  assert.equal(refused.status, 403);

  await editor.press("End");
  await page.keyboard.insertText(" from the Linux workspace");
  assert.equal(await readFile(source, "utf8"), "first line\n");
  await menu(page, "File", "Save");
  await until(async () => await readFile(source, "utf8") === "first line from the Linux workspace\n",
    "the guarded save");

  await tree.locator('[title="generated.txt"]').click();
  const generated = page.locator('.cm-content[aria-label="generated.txt"]');
  await expect(generated).toHaveText("Generated source");
  await expect(generated).toHaveAttribute("contenteditable", "false");
  await generated.press("End");
  await page.keyboard.insertText(" attempted change");
  await expect(generated).toHaveText("Generated source");
  assert.equal(await readFile(join(project, "generated.txt"), "utf8"), "Generated source\n");

  await menu(page, "View", "Terminal");
  const terminal = page.locator(".terminal-screen .xterm-helper-textarea");
  await terminal.focus();
  await page.keyboard.insertText("printf 'hickory-linux-terminal\\n'");
  await terminal.press("Enter");
  await until(async () => (await page.locator(".terminal-screen .xterm-rows").innerText())
    .split("\n").some(line => line.trim() === "hickory-linux-terminal"), "terminal output");
  await tree.locator('[title="colors.md"]').click();
  const table = page.locator(".table-panel__grid");
  await expect(table).toBeVisible();
  await expect(page.locator('[data-testid="graph-node-note"]')).toBeVisible();
  await expect(page.locator(".katex")).toBeVisible();
  await table.evaluate(element => { element.dataset.retainedThemeWitness = "yes"; });
  await page.locator('.cm-content[aria-label="colors.md"]').focus();
  for (const colorScheme of ["light", "dark", "light"]) {
    await page.emulateMedia({ colorScheme });
    const colors = await table.evaluate(element => {
      const host = element.getRootNode().host;
      const probe = document.createElement("span");
      probe.style.cssText = "color:CanvasText;background:Canvas";
      document.body.append(probe);
      const outer = getComputedStyle(probe), inner = getComputedStyle(host);
      const cell = getComputedStyle(element.querySelector("th"));
      const result = { outer: outer.color, inner: inner.color, scheme: inner.colorScheme,
        outerScheme: getComputedStyle(document.documentElement).colorScheme,
        foreground: cell.color, background: cell.backgroundColor };
      probe.remove(); return result;
    });
    assert.equal(colors.inner, colors.outer);
    assert.equal(colors.scheme, colors.outerScheme);
    const gutter = await page.locator('.editor-cm-host .cm-gutters').first().evaluate(element => getComputedStyle(element).backgroundColor);
    const caret = await page.locator('.editor-cm-host .cm-cursor').first().evaluate(element => getComputedStyle(element).borderLeftColor);
    assert.equal(caret, colors.outer);
    const gutterChannel = Number(gutter.match(/[\d.]+/)[0]) * (gutter.startsWith("color(srgb") ? 255 : 1);
    assert.ok(colorScheme === "dark" ? gutterChannel < 80 : gutterChannel > 180, gutter);
    const luminance = color => {
      const channels = color.match(/[\d.]+/g).slice(0, 3).map(Number).map(value => {
        const channel = color.startsWith("color(srgb") ? value : value / 255;
        return channel <= .04045 ? channel / 12.92 : ((channel + .055) / 1.055) ** 2.4;
      });
      return channels[0] * .2126 + channels[1] * .7152 + channels[2] * .0722;
    };
    const a = luminance(colors.foreground), b = luminance(colors.background);
    assert.ok((Math.max(a, b) + .05) / (Math.min(a, b) + .05) >= 4.5, JSON.stringify(colors));
    await expect(table).toHaveAttribute("data-retained-theme-witness", "yes");
  }
  assert.equal(await readFile(join(project, "colors.md"), "utf8"), visualSource);
  console.log(hostOnly ? "Shared Linux host smoke passed." : "KDE workspace smoke passed.");
}

try {
  let page;
  if (hostOnly) {
    await until(() => port, "the workspace host");
    browser = await chromium.launch({ headless: true });
    page = await browser.newPage({ viewport: { width: 1100, height: 750 } });
    const url = new URL(`http://127.0.0.1:${port}/simple.html`);
    url.searchParams.set("path", file);
    await page.goto(url.href);
  } else {
    await until(() => fetch(`${debug}/json/version`, { signal: AbortSignal.timeout(1000) })
      .then(response => response.ok).catch(() => false), "Qt WebEngine");
    browser = await chromium.connectOverCDP(debug, { noDefaults: true });
    page = await until(() => browser.contexts().flatMap(context => context.pages())
      .find(candidate => new URL(candidate.url()).pathname === "/simple.html"), "the workspace window");
  }
  if (nativeEditor) await verifyNativeEditor(page);
  else await verifyBrowserEditor(page);
} finally {
  try {
    if (browser) await browser.close();
  } finally {
    app.stdin.end();
    if (!hostOnly) app.kill("SIGTERM");
    const exited = await Promise.race([stopped.then(() => true), delay(9000, false, { ref: false })]);
    if (!exited) {
      app.kill("SIGKILL");
      await stopped;
    }
    if (appLog) { appLog.end(); await once(appLog, "finish"); }
    if (!artifacts) await rm(temporary, { recursive: true, force: true });
  }
}
