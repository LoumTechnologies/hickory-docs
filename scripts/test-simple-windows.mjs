import assert from "node:assert/strict";
import { spawn, execFileSync } from "node:child_process";
import { once } from "node:events";
import { mkdtemp, mkdir, readFile, rm, stat, writeFile } from "node:fs/promises";
import { createRequire } from "node:module";
import { createServer } from "node:net";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { setTimeout as delay } from "node:timers/promises";
import { chromium, expect } from "../apps/web/node_modules/@playwright/test/index.mjs";

import { groupedFile, groupedSource, verifyDesktopGroupedEditing } from "./simple-native-grouped-editing.mjs";

async function eventually(probe, label, timeout = 45000) {
  const deadline = Date.now() + timeout;
  while (Date.now() < deadline) {
    const result = await probe();
    if (result) return result;
    await delay(100);
  }
  throw new Error(`Timed out waiting for ${label}.`);
}

const temp = await mkdtemp(join(tmpdir(), "hickory-windows-"));
const workspace = join(temp, "workspace");
await mkdir(workspace);
const nativeEditor = process.env.HICKORY_RUST_EDITOR === "1";
const nativeGrouped = process.argv.includes("--native-grouped-editing-only");
assert.ok(!nativeGrouped || nativeEditor, "Native grouped editing requires the standalone Rust editor.");
const name = nativeGrouped ? groupedFile : "note + #é.txt";
const source = join(workspace, name);
const groupedPath = join(workspace, groupedFile);
const nativeRoom = !nativeGrouped && nativeEditor && process.env.HICKORY_RUST_ROOM === "1";
const roomName = "room.md";
const roomSource = join(workspace, roomName);
const roomBaseline = "one 😀\r\nsecond café";
const fixture = nativeGrouped ? Buffer.from(groupedSource) : nativeEditor
  ? Buffer.from("first line\r\n" + (await readFile("examples/projects/blazor-todos/README.md", "utf8") + "\r\n").repeat(128))
  : Buffer.from("first line\n");
await writeFile(source, fixture);
if (nativeEditor && !nativeGrouped) await writeFile(groupedPath, groupedSource);
if (nativeRoom) await writeFile(roomSource, roomBaseline);
await writeFile(join(workspace, "sibling.txt"), "same workspace\n");
await writeFile(join(workspace, "author.md"), [
  '<hick:doc xmlns:hick="http://www.hickorydocs.com/1.0">',
  '<hick:file path="generated.txt">Generated source',
  "</hick:file>",
  "</hick:doc>",
  "",
].join("\n"));
await writeFile(join(workspace, "generated.txt"), "Generated source\n");

const listener = createServer().listen(0, "127.0.0.1");
await once(listener, "listening");
const debug = listener.address().port;
await new Promise((done, fail) => listener.close(error => error ? fail(error) : done()));
const app = spawn(resolve("target/simple-windows/app/HickorySimple.exe"), [source, "--port", "0"], {
  env: {
    ...process.env,
    HICKORY_STATE_DIR: join(temp, "engine"),
    ...(nativeGrouped ? { HICKORY_RUST_ROOM: "0" } : {}),
    WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS: `--remote-debugging-port=${debug}`,
  },
  stdio: "ignore",
});
const stopped = once(app, "exit");
stopped.catch(() => {});
let browser;

function sendNativeKeys(keys) {
  execFileSync("powershell.exe", ["-NoProfile", "-NonInteractive", "-STA", "-Command", `
    $ErrorActionPreference = 'Stop'
    Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes, System.Windows.Forms
    $window = Get-Process -Id ${app.pid}
    $shell = New-Object -ComObject WScript.Shell
    if (!$shell.AppActivate($window.Id)) { throw 'The WinForms workspace did not take focus.' }
    $root = [System.Windows.Automation.AutomationElement]::FromHandle($window.MainWindowHandle)
    $name = [System.Windows.Automation.PropertyCondition]::new(
      [System.Windows.Automation.AutomationElement]::NameProperty, 'Source editor')
    $editor = $root.FindFirst([System.Windows.Automation.TreeScope]::Descendants, $name)
    if ($null -eq $editor -or $editor.Current.ProcessId -ne $window.Id) { throw 'The native source field was not found.' }
    $editor.SetFocus()
    [System.Windows.Forms.SendKeys]::SendWait('${keys}')
  `], { timeout: 20000 });
}

async function verifyCanceledOpen(page) {
  const receipt = await page.evaluate(async () => {
    const bridge = await window.hickoryWinFormsSource;
    const id = crypto.randomUUID();
    const canceled = new Promise(resolve => {
      bridge.openPane(id, "source café 😀\r\n".repeat(1_200_000), 0, true, false, resolve);
      bridge.closePane(id);
    });
    try {
      const replacement = new Promise(resolve => bridge.openPane(id, "replacement 😀", 0, true, false, resolve));
      return [await canceled, await replacement];
    } finally { bridge.closePane(id); }
  });
  assert.deepEqual(receipt, [false, true], "A canceled open blocked reusing its pane.");
}

async function verifyNativeEditor(page, tree) {
  await verifyCanceledOpen(page);
  const mounted = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  await expect(mounted).toBeVisible({ timeout: 25000 });
  await expect(tree.locator('[title="sibling.txt"]')).toBeVisible();
  sendNativeKeys("^{END}x");
  await expect(page.getByTitle("Modified", { exact: true })).toBeVisible();
  assert.ok((await readFile(source)).equals(fixture), "Native typing must only change the draft.");
  sendNativeKeys("^s");
  const expected = Buffer.concat([fixture, Buffer.from("x")]);
  await eventually(async () => (await stat(source)).size === expected.length, "the native guarded save");
  assert.ok((await readFile(source)).equals(expected), "Native Save must append exactly one byte at the real end.");
  await expect(page.getByTitle("Saved", { exact: true })).toBeVisible();
}

function openRoomPeer(address) {
  const require = createRequire(new URL("../apps/web/package.json", import.meta.url));
  const Y = require("yjs");
  const encoding = require("lib0/encoding");
  const decoding = require("lib0/decoding");
  const sync = require("y-protocols/sync");
  const document = new Y.Doc();
  const text = document.getText("source");
  const socket = new WebSocket(address);
  socket.binaryType = "arraybuffer";
  let synced = false, failure;
  const frame = () => {
    const encoder = encoding.createEncoder();
    encoding.writeVarUint(encoder, 0); // Hickory's Yjs channel
    encoding.writeVarUint(encoder, 0); // Yjs sync message
    return encoder;
  };
  const send = encoder => socket.send(encoding.toUint8Array(encoder));
  socket.addEventListener("open", () => {
    const encoder = frame();
    sync.writeSyncStep1(encoder, document);
    send(encoder);
  });
  socket.addEventListener("error", () => { failure = new Error("The Yjs peer connection failed."); });
  socket.addEventListener("message", ({ data }) => {
    try {
      const decoder = decoding.createDecoder(new Uint8Array(data));
      if (decoding.readVarUint(decoder) !== 0) return;
      while (decoding.hasContent(decoder)) {
        if (decoding.readVarUint(decoder) !== 0) return;
        const response = frame();
        const kind = sync.readSyncMessage(decoder, response, document, socket);
        if (kind === sync.messageYjsSyncStep2) synced = true;
        if (encoding.length(response) > 2) send(response);
      }
    } catch (error) {
      failure = error;
    }
  });
  document.on("update", (update, origin) => {
    if (origin === socket) return;
    const encoder = frame();
    sync.writeUpdate(encoder, update);
    send(encoder);
  });
  return {
    text,
    waitFor(expected) {
      return eventually(() => {
        if (failure) throw failure;
        return synced && text.toString() === expected;
      }, "the Yjs peer to read " + JSON.stringify(expected));
    },
    close() {
      socket.close();
      document.destroy();
    },
  };
}

async function verifyNativeRoom(page, tree, endpoint) {
  const room = (await (await fetch(endpoint)).json()).tree.find(file => file.path === roomName);
  assert.ok(room?.doc_id, "The room fixture must have an engine document ID.");
  const address = new URL("/api/ws", endpoint);
  address.protocol = "ws:";
  address.searchParams.set("doc", "doc:" + room.doc_id);
  const peer = openRoomPeer(address);
  try {
    await tree.locator('[title="room.md"]').click();
    const saved = page.getByTitle("Live room · saved", { exact: true });
    await expect(saved).toBeVisible({ timeout: 25000 });
    await peer.waitFor(roomBaseline);
    sendNativeKeys("^{END}x");
    await peer.waitFor(roomBaseline + "x");
    await expect(saved).toBeVisible();

    const merged = roomBaseline.replace("😀", "é😀");
    await page.evaluate(async () => {
      const bridge = await window.hickoryWinFormsSource;
      bridge.roomEdited.connect((_id, _revision, edits) => {
        if (edits.some(edit => edit.start === 4 && edit.end === 4 && edit.text === "é"))
          document.documentElement.dataset.nativePeerEdit = "applied";
      });
    });
    peer.text.insert(4, "é");
    await expect(page.locator("html")).toHaveAttribute("data-native-peer-edit", "applied");
    await expect(saved).toBeVisible();

    sendNativeKeys("^z");
    await peer.waitFor(merged);
    await eventually(async () => (await readFile(roomSource)).equals(Buffer.from(merged)), "the merged room bytes");
    await expect(saved).toBeVisible();
  } finally {
    peer.close();
  }
}

try {
  const debuggerOrigin = `http://127.0.0.1:${debug}`;
  await eventually(() => fetch(`${debuggerOrigin}/json/version`, { signal: AbortSignal.timeout(1000) })
    .then(response => response.ok).catch(() => false), "WebView2");
  browser = await chromium.connectOverCDP(debuggerOrigin, { noDefaults: true });
  const page = await eventually(() => browser.contexts().flatMap(context => context.pages())
    .find(tab => new URL(tab.url()).pathname === "/simple.html"), "the WinForms workspace");
  const tree = page.locator('[aria-label="Files"]');
  const endpoint = new URL("/api/files", page.url());
  const refused = await fetch(endpoint, { headers: { Origin: "https://other.example" } });
  assert.equal(refused.status, 403);

  if (nativeEditor) {
    if (!nativeGrouped) await verifyNativeEditor(page, tree);
    const keys = { undo: "^z", redo: "^+z", escape: "{ESC}" };
    const grouped = await verifyDesktopGroupedEditing({
      page, source: groupedPath, bridgeName: "hickoryWinFormsSource",
      focus: () => sendNativeKeys("{HOME}"),
      key: action => sendNativeKeys(keys[action] ?? action),
    });
    console.log("WinForms grouped-editing receipt", JSON.stringify(grouped));
    if (nativeRoom) await verifyNativeRoom(page, tree, endpoint);
  } else {
    const editor = page.locator(".cm-content").and(page.locator(`[aria-label=${JSON.stringify(name)}]`));
    await expect(editor).toHaveText("first line");
    await expect(editor).toHaveAttribute("contenteditable", "true");
    await expect(tree.locator('[title="sibling.txt"]')).toBeVisible();
    await editor.press("End");
    await page.keyboard.insertText(" from WinForms");
    assert.equal(await readFile(source, "utf8"), "first line\n");
    await page.locator("nav").getByText("File", { exact: true }).click();
    await page.getByRole("button", { name: "Save", exact: true }).click();
    await eventually(async () => await readFile(source, "utf8") === "first line from WinForms\n", "the guarded save");

    await tree.locator('[title="generated.txt"]').click();
    await expect(page.locator('.cm-content[aria-label="generated.txt"]')).toHaveAttribute("contenteditable", "false");
    assert.equal(await readFile(join(workspace, "generated.txt"), "utf8"), "Generated source\n");
  }

  execFileSync("powershell.exe", ["-NoProfile", "-NonInteractive", "-Command",
    `if (-not (Get-Process -Id ${app.pid}).CloseMainWindow()) { exit 1 }`]);
  const exit = await Promise.race([stopped, delay(15000, null, { ref: false })]);
  assert.equal(exit?.[0], 0, "Closing the last window should stop the app.");
  await eventually(() => fetch(endpoint, { signal: AbortSignal.timeout(1000) })
    .then(() => false).catch(() => true), "the workspace host to detach", 10000);
  if (!nativeGrouped) {
    console.log(nativeEditor ? `Native WinForms saved an exact edit in ${fixture.length} bytes.` : "WinForms workspace smoke passed.");
  }
  if (nativeRoom) console.log("Native WinForms and Yjs converged, and native Undo preserved the peer edit.");
} finally {
  try {
    if (browser) await browser.close();
  } finally {
    if (app.pid && app.exitCode === null) {
      try { execFileSync("taskkill.exe", ["/PID", String(app.pid), "/T", "/F"], { stdio: "ignore" }); }
      catch { if (app.exitCode === null) app.kill(); }
      await Promise.race([stopped, delay(5000, undefined, { ref: false })]);
    }
    await rm(temp, { recursive: true, force: true, maxRetries: 4 });
  }
}
