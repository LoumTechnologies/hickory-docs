import assert from "node:assert/strict";
import { spawn, execFileSync } from "node:child_process";
import { once } from "node:events";
import { mkdtemp, readdir, mkdir, readFile, rm, stat, writeFile } from "node:fs/promises";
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

const nativeEditor = process.env.HICKORY_RUST_EDITOR === "1";
const nativeGrouped = process.argv.includes("--native-grouped-editing-only");
const nativeContributorSignature = process.argv.includes("--native-contributor-signature-only");
const nativeContributorOccurrences = process.argv.includes("--native-contributor-occurrences-only");
const nativeContributor = nativeContributorSignature || nativeContributorOccurrences ||
  process.argv.includes("--native-contributor-completion-only");
const nativeRouted = process.argv.includes("--native-routed-completion-only");
const nativeFences = process.argv.includes("--native-fence-completion-only");
const nativeNavigation = process.argv.includes("--native-navigation-only");
const nativeQuickFix = process.argv.includes("--native-quick-fix-only");
const nativeImports = process.argv.includes("--native-organize-imports-only");
const nativeRename = process.argv.includes("--native-rename-only");
const nativeLines = process.argv.includes("--native-lines-only");
const nativeInline = process.argv.includes("--native-inline-only");
const focused = [nativeGrouped, nativeContributor, nativeRouted, nativeFences, nativeNavigation,
  nativeQuickFix, nativeImports, nativeRename, nativeLines, nativeInline].filter(Boolean);
const focusedNative = focused.length > 0;
assert.ok(!focusedNative || nativeEditor, "This replay requires the standalone Rust editor.");
assert.ok(focused.length <= 1, "Select one focused native replay.");
const temp = await mkdtemp(join(tmpdir(), "hickory-windows-"));
const workspace = join(temp, "workspace");
await mkdir(workspace);
const contributor = nativeContributorOccurrences ? await contributorOccurrenceFixture()
  : nativeContributor ? contributorFixture("prepare") : null;
const routed = nativeRouted ? routedCompletionFixtures() : nativeFences ? await fenceCompletionFixtures() : null;
const navigation = nativeNavigation ? await navigationFixture() : null;
const quickFix = nativeQuickFix ? await quickFixFixture() : null;
const imports = nativeImports ? await organizeImportsFixture() : null;
const rename = nativeRename ? await renameFixture() : null;
const lines = nativeLines ? { path: "lines.py", source: "top = 1\r\nfirst = '🙂'\r\nsecond = 3\r\nbottom = 4" } : null;
const inline = nativeInline ? await inlineReadingFixture() : null;
const name = contributor?.projectPath ?? (nativeGrouped ? groupedFile : "note + #é.txt");
const source = join(workspace, name);
const groupedPath = join(workspace, groupedFile);
const nativeRoom = !focusedNative && nativeEditor && process.env.HICKORY_RUST_ROOM === "1";
const roomName = "room.md";
const roomSource = join(workspace, roomName);
const roomBaseline = "one 😀\r\nsecond café";
const fixture = contributor ? Buffer.from(contributor.projectSource) : nativeGrouped ? Buffer.from(groupedSource) : nativeEditor
  ? Buffer.from("first line\r\n" + (await readFile("examples/projects/blazor-todos/README.md", "utf8") + "\r\n").repeat(128))
  : Buffer.from("first line\n");
await writeFile(source, fixture);
if (lines) await writeFile(join(workspace, lines.path), lines.source);
if (nativeEditor && !focusedNative) await writeFile(groupedPath, groupedSource);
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
    ...(focusedNative ? { HICKORY_RUST_ROOM: "0" } : {}),
    HICKORY_WINDOWS_TEST_CDP_PORT: String(debug),
    WEBVIEW2_ADDITIONAL_BROWSER_ARGUMENTS: `--remote-debugging-port=${debug}`,
  },
  stdio: "ignore",
});
const stopped = once(app, "exit");
stopped.catch(() => {});
let browser;

function workspaceWindowStatus() {
  if (!app.pid || app.exitCode !== null) return `WinForms exited with code ${app.exitCode}.`;
  try {
    return execFileSync("powershell.exe", ["-NoProfile", "-NonInteractive", "-STA", "-Command", `
      $ErrorActionPreference = 'Stop'
      Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
      $automation = [System.Windows.Automation.AutomationElement]::RootElement
      $process = [System.Windows.Automation.PropertyCondition]::new(
        [System.Windows.Automation.AutomationElement]::ProcessIdProperty, [int]${app.pid})
      $text = [System.Windows.Automation.PropertyCondition]::new(
        [System.Windows.Automation.AutomationElement]::ControlTypeProperty,
        [System.Windows.Automation.ControlType]::Text)
      foreach ($root in $automation.FindAll([System.Windows.Automation.TreeScope]::Children, $process)) {
        if ($root.Current.IsOffscreen) { continue }
        $root.Current.Name
        foreach ($element in $root.FindAll([System.Windows.Automation.TreeScope]::Descendants, $text)) {
          if (!$element.Current.IsOffscreen) { $element.Current.Name }
        }
      }
    `], { encoding: "utf8", timeout: 10000, windowsHide: true }).trim().split(/\r?\n/).slice(0, 12).join("\n")
      || "WinForms had no visible status.";
  } catch (error) {
    return `Could not read WinForms status: ${error.stderr?.toString().trim() || error.message}`;
  }
}

function sendNativeKeys(keys, { focusEditor = true } = {}) {
  const encodedKeys = Buffer.from(keys, "utf8").toString("base64");
  execFileSync("powershell.exe", ["-NoProfile", "-NonInteractive", "-STA", "-Command", `
    $ErrorActionPreference = 'Stop'
    Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes, System.Windows.Forms
    Add-Type -Namespace HickoryReplay -Name Windows -MemberDefinition @'
    [DllImport("user32.dll")]
    public static extern IntPtr GetForegroundWindow();
'@
    $window = Get-Process -Id ${app.pid}
    if ([HickoryReplay.Windows]::GetForegroundWindow() -ne $window.MainWindowHandle) {
      $shell = New-Object -ComObject WScript.Shell
      if (!$shell.AppActivate($window.Id)) { throw 'The WinForms workspace did not take focus.' }
    }
    if (${focusEditor ? "$true" : "$false"}) {
      $root = [System.Windows.Automation.AutomationElement]::FromHandle($window.MainWindowHandle)
      $name = [System.Windows.Automation.PropertyCondition]::new(
        [System.Windows.Automation.AutomationElement]::NameProperty, 'Source editor')
      $editor = $root.FindFirst([System.Windows.Automation.TreeScope]::Descendants, $name)
      if ($null -eq $editor -or $editor.Current.ProcessId -ne $window.Id) { throw 'The native source field was not found.' }
      $editor.SetFocus()
    }
    $keys = [Text.Encoding]::UTF8.GetString([Convert]::FromBase64String('${encodedKeys}'))
    [System.Windows.Forms.SendKeys]::SendWait($keys)
  `], { timeout: 20000, windowsHide: true });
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

async function contributorOccurrenceFixture() {
  const provider = process.env.HICKORY_SIMPLE_TEST_PYTHON_PROVIDER;
  assert.ok(provider && (await stat(provider)).isFile(), "Set HICKORY_SIMPLE_TEST_PYTHON_PROVIDER to the basedpyright entry point.");
  const path = "chapter%#.md";
  const projectPath = "project.md";
  const neighbor = "neighbor.md";
  const output = "reader.py";
  const opening = '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n';
  const source = opening + '# Café 🐝\n<h:copy id="main">\n' +
    'total = 0\ntotal += 1\nnote = "total"  # total\ndef inner():\n' +
    '    total = 2\n    return total\nprint(total)\n</h:copy>\n</h:doc>\n';
  const neighborSource = opening + '<h:copy id="neighbor">\nneighbor = total\n</h:copy>\n</h:doc>\n';
  const projectSource = opening + `<h:project sources="${path} ${neighbor}"/>\n` +
    `<h:file path="${output}"><h:paste select="#main"/><h:paste select="#neighbor"/></h:file>\n</h:doc>\n`;
  await writeFile(join(workspace, path), source);
  await writeFile(join(workspace, neighbor), neighborSource);
  await writeFile(join(workspace, ".hick-lsp.json"), JSON.stringify({
    servers: { python: { command: [process.execPath, resolve(provider), "--stdio"] } },
  }));
  return { path, projectPath, projectSource, source, neighbor, neighborSource, output };
}

async function holdOuterOccurrenceReply(page, path) {
  const hold = { armed: false, release: null };
  const uri = "hick:///" + encodeURIComponent(path);
  const frame = message => typeof message !== "string" && message[0] === 2
    ? JSON.parse(message.subarray(1).toString()) : null;
  await page.routeWebSocket(/\/api\/ws(?:\?|$)/, route => {
    const server = route.connectToServer();
    let pending;
    route.onMessage(message => {
      const request = frame(message);
      if (hold.armed && request?.method === "textDocument/documentHighlight" &&
          request.params.textDocument.uri === uri && request.params.position.line === 3) {
        hold.armed = false;
        pending = request.id;
      }
      server.send(message);
    });
    server.onMessage(message => {
      const reply = frame(message);
      if (pending !== undefined && reply?.id === pending) {
        pending = undefined;
        hold.release = () => {
          route.send(message);
          return reply.result;
        };
      } else route.send(message);
    });
  });
  return hold;
}

async function verifyContributorOccurrences(page, pane, traced, profile, id, revision, hold) {
  const bounds = await pane.boundingBox();
  const lines = profile.source.split("\n");
  const mark = (line, column, kind) => {
    const from = lines.slice(0, line).join("\n").length + 1 + column;
    return { from, to: from + 5, kind };
  };
  const outer = [mark(3, 0, 3), mark(4, 0, 3), mark(9, 6, 2)];
  const inner = [mark(7, 4, 3), mark(8, 11, 2)];
  const viewport = async () => (await traced()).views.findLast(view => view.id === id);
  const expectCaret = offset => expect.poll(async () => {
    const state = await viewport();
    return [state?.anchor, state?.caret];
  }).toEqual([offset, offset]);
  const select = async offset => {
    assert.equal(await page.evaluate(async ({ id, revision, offset }) => {
      const bridge = await window.hickoryWinFormsSource;
      return new Promise(resolve => bridge.revealPane(id, revision, offset, offset, "", resolve));
    }, { id, revision, offset }), true);
    await expectCaret(offset);
  };
  const currentMarks = async () => (await traced()).packets
    .findLast(packet => packet.id === id && packet.data.occurrences)?.data.occurrences;
  const key = keys => sendNativeKeys(keys, { focusEditor: false });
  // The first request can beat the child's first open. The native host
  // suppresses duplicate caret reports, so a retry needs a real move.
  await eventually(async () => {
    if ((await viewport())?.caret === outer[0].from) {
      await select(outer[0].from + 1);
    }
    await select(outer[0].from);
    for (let attempt = 0; attempt < 14; attempt++) {
      if (JSON.stringify(await currentMarks()) === JSON.stringify(outer)) return true;
      await delay(200);
    }
  }, "the outer binding's exact native ranges");
  const startingViewport = await viewport();
  key("^%{DOWN}");
  await expectCaret(outer[1].from);
  await expect.poll(currentMarks).toEqual(outer);
  key("^%{UP}");
  await expectCaret(outer[0].from);
  await expect.poll(currentMarks).toEqual(outer);

  hold.armed = true;
  await select(outer[0].from + 1);
  const release = await eventually(() => hold.release, "the held outer occurrence reply");
  await select(inner[0].from);
  await expect.poll(currentMarks).toEqual(inner);
  assert.equal(release()?.length, outer.length);
  await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
  assert.deepEqual(await currentMarks(), inner);
  key("^%{DOWN}");
  await expectCaret(inner[1].from);
  assert.deepEqual(await pane.boundingBox(), bounds);
  const lastViewport = await viewport();
  assert.ok(Number.isSafeInteger(lastViewport.firstVisible));
  assert.equal(lastViewport.firstVisible, startingViewport.firstVisible);
  assert.equal(lastViewport.horizontal, startingViewport.horizontal);
  assert.equal((await traced()).focus, id);
  assert.deepEqual((await traced()).edits, []);
  for (const [path, text] of [[profile.path, profile.source], [profile.projectPath, profile.projectSource],
    [profile.neighbor, profile.neighborSource]]) {
    assert.ok((await readFile(join(workspace, path))).equals(Buffer.from(text)));
  }
  assert.equal(await stat(join(workspace, profile.output)).then(() => true, () => false), false);
  console.log("WinForms contributor occurrence receipt", JSON.stringify({ outer, inner, bounds,
    firstVisibleRow: lastViewport.firstVisible, finalCaret: inner[1].from,
    heldOuterReplyDidNotReplaceInnerMarks: true }));
}

function contributorFixture(action) {
  const program = `
import json
import runpy
import sys
from pathlib import Path

fixtures = runpy.run_path(sys.argv[1])
folder = Path(sys.argv[2])
root = folder / "workspace"
if sys.argv[3] == "prepare":
    cases, servers, _ = fixtures["authored_completion_fixtures"](
        root, folder, "contributor", ascii_only=True, call=sys.argv[4] == "signature")
    (root / ".hick-lsp.json").write_text(json.dumps({"servers": servers}), encoding="utf-8")
    result = cases["python"]
else:
    case = json.loads((folder / "authored-routes.json").read_text(encoding="utf-8"))["python"]
    wire = [json.loads(line) for line in (folder / "routes.jsonl").read_text(encoding="utf-8").splitlines()]
    result = {
        "opened": fixtures["verify_routed_receipt"](root, "python", case, wire),
        "documentation": fixtures["verify_documentation_reply_order"](wire),
    }
print(json.dumps(result))
`;
  return JSON.parse(execFileSync(process.env.HICKORY_SIMPLE_TEST_PYTHON ?? "python",
    ["-c", program, resolve("scripts/test-source-completion-browser.py"), temp, action,
      nativeContributorSignature ? "signature" : "completion"],
    { encoding: "utf8", timeout: 20000 }));
}

function routedCompletionFixtures() {
  const program = `
import json
import runpy
import sys
from pathlib import Path

fixtures = runpy.run_path(sys.argv[1])
folder = Path(sys.argv[2])
root = folder / "workspace"
cases, servers, _ = fixtures["routed_fixtures"](root, folder)
(root / ".hick-lsp.json").write_text(json.dumps({"servers": servers}), encoding="utf-8")
print(json.dumps(cases))
`;
  return JSON.parse(execFileSync(process.env.HICKORY_SIMPLE_TEST_PYTHON ?? "python",
    ["-c", program, resolve("scripts/test-source-completion-browser.py"), temp],
    { encoding: "utf8", timeout: 20000 }));
}

async function watchNativeSources(page, contributorSource = null) {
  await page.evaluate(async contributor => {
    const bridge = await window.hickoryWinFormsSource;
    const trace = window.winContributor = { opens: [], edits: [], views: [], packets: [], carets: [], selections: [] };
    const open = bridge.openPane.bind(bridge);
    bridge.openPane = (id, text, ...args) => {
      trace.opens.push({ id, text });
      if (text === contributor) trace.contributor = id;
      return open(id, text, ...args);
    };
    const present = bridge.presentCaretLanguage.bind(bridge);
    bridge.presentCaretLanguage = (id, revision, sequence, text) => {
      trace.packets.push({ id, revision, sequence, data: JSON.parse(text) });
      return present(id, revision, sequence, text);
    };
    bridge.sourceFocused.connect(id => { trace.focus = id; });
    bridge.sourceEdited.connect((id, _revision, start, end, text) => trace.edits.push({ id, edits: [{ start, end, text }] }));
    bridge.sourceBatchEdited.connect((id, _revision, edits) => trace.edits.push({ id, edits }));
    bridge.sourceViewChanged.connect((id, revision, view) => trace.views.push({ id, revision, ...view }));
    bridge.caretLanguageChanged.connect((id, revision, sequence, caret, reason, typed) => {
      trace.carets.push({ id, revision, sequence, caret, reason, typed });
    });
    bridge.caretCompletionSelected.connect((id, revision, sequence, index) => {
      trace.selections.push({ id, revision, sequence, index });
    });
  }, contributorSource);
  return () => page.evaluate(() => window.winContributor);
}

function nativeSourceState(reading, id, original) {
  let source = original;
  for (const row of reading.edits.filter(row => row.id === id)) {
    for (const { start, end, text } of [...row.edits].reverse()) {
      source = source.slice(0, start) + text + source.slice(end);
    }
  }
  const view = reading.views.findLast(view => view.id === id);
  return { source, selection: view ? [view.anchor, view.caret] : null, focus: reading.focus };
}

async function revealNativeCaret(page, id, revision, caret, anchor = caret) {
  return page.evaluate(async ({ id, revision, caret, anchor }) => {
    const bridge = await window.hickoryWinFormsSource;
    return new Promise(resolve => bridge.revealPane(id, revision, anchor, caret, "", resolve));
  }, { id, revision, caret, anchor });
}

async function organizeImportsFixture() {
  const fixture = JSON.parse(execFileSync(process.env.HICKORY_SIMPLE_TEST_PYTHON ?? "python",
    ["-c", "import json, runpy; print(json.dumps(runpy.run_path('scripts/test-provider-refactor-host.py')['IMPORT_ORGANIZATION']))"],
    { encoding: "utf8", timeout: 20000 }));
  const tools = resolve(process.env.HICKORY_REFACTOR_TOOLS ?? "target/refactor-provider/node_modules");
  for (const [name, version] of [["typescript-language-server", "6.1.0"], ["typescript", "6.0.3"]]) {
    assert.equal(JSON.parse(await readFile(join(tools, name, "package.json"), "utf8")).version, version);
  }
  await writeFile(join(workspace, ".hick-lsp.json"), JSON.stringify({
    servers: { typescript: { command: [process.execPath, join(tools, "typescript-language-server/lib/cli.mjs"), "--stdio"] } },
  }));
  await writeFile(join(workspace, "library.ts"), "export const unused = 99;\nexport const useful = 41;\nexport const zebra = 42;\n");
  await writeFile(join(workspace, "tsconfig.json"), '{"compilerOptions":{"strict":true,"target":"ES2022"}}');
  const padded = fixture.source + "// viewport padding\n".repeat(100);
  await writeFile(join(workspace, fixture.path), padded);
  return { ...fixture, source: padded, compiler: join(tools, "typescript/lib/tsc.js") };
}

async function configurePythonProvider() {
  const provider = process.env.HICKORY_SIMPLE_TEST_PYTHON_PROVIDER;
  assert.ok(provider && (await stat(provider)).isFile(),
    "Set HICKORY_SIMPLE_TEST_PYTHON_PROVIDER to the basedpyright entry point.");
  await writeFile(join(workspace, ".hick-lsp.json"), JSON.stringify({
    servers: { python: { command: [process.execPath, resolve(provider), "--stdio"] } },
  }));
}

async function navigationFixture() {
  await configurePythonProvider();
  const origin = {
    path: "navigation.py",
    source: "from semantic_target import value\n" +
      Array.from({ length: 85 }, (_, index) => `# retained line ${index + 1}\n`).join("") + "print(value)\n",
  };
  const target = { path: "semantic_target.py", source: "prefix = 0; value = 42\n" };
  for (const file of [origin, target]) await writeFile(join(workspace, file.path), file.source);
  return { origin, target };
}

async function renameFixture() {
  await configurePythonProvider();
  const files = [
    { path: "renamea.py", source: "value = 42\n" },
    { path: "renameb.py", source: "from renamea import value\nprint(value)\n" },
  ];
  for (const file of files) await writeFile(join(workspace, file.path), file.source);
  return files;
}

async function inlineReadingFixture() {
  await configurePythonProvider();
  const source = [
    "class Book:",
    "    def checkout(self, amount: int) -> int:",
    '        """Return the selected quantity."""',
    "        return amount",
    "",
    "book = Book()",
    "value: str = book.checkout(2)",
    'print(book.checkout(1), ")")',
    'cost: int = "wrong"',
    ...Array.from({ length: 85 }, (_, index) => "# Retained row " + index),
    "def footer():",
    "    return book",
    "",
  ].join("\n");
  const path = "reading.py";
  await writeFile(join(workspace, path), source);
  return { path, source };
}

function nativeInlayPixels({ left, top, width, height }) {
  assert.ok(height >= 230 && width - 36 >= 180, "The editor cannot fit the inlay witness.");
  // Read only the disposable editor's source rows. Excluding the name,
  // toolbar and first text rows avoids caret blink during comparison.
  return execFileSync("powershell.exe", ["-NoProfile", "-NonInteractive", "-STA", "-Command", `
    $ErrorActionPreference = 'Stop'
    Add-Type -AssemblyName System.Drawing
    $size = [System.Drawing.Size]::new(${width - 36}, 170)
    $bitmap = [System.Drawing.Bitmap]::new($size.Width, $size.Height)
    $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
    $bytes = [IO.MemoryStream]::new()
    $sha256 = [Security.Cryptography.SHA256]::Create()
    try {
      $graphics.CopyFromScreen(${left + 16}, ${top + 58}, 0, 0, $size)
      $bitmap.Save($bytes, [System.Drawing.Imaging.ImageFormat]::Png)
      [BitConverter]::ToString($sha256.ComputeHash($bytes.ToArray()))
    } finally {
      $sha256.Dispose()
      $bytes.Dispose()
      $graphics.Dispose()
      $bitmap.Dispose()
    }
  `], { encoding: "utf8", timeout: 12000, windowsHide: true }).trim();
}

async function verifyNativeInlineReading(page, tree, { path, source }, reports) {
  page.on("websocket", socket => socket.on("framereceived", ({payload}) => {
    if (!Buffer.isBuffer(payload) || payload[0] !== 2) return;
    const frame = JSON.parse(payload.subarray(1).toString());
    if (frame.method !== "textDocument/publishDiagnostics" ||
        !frame.params.uri.endsWith("/" + encodeURIComponent(path))) return;
    reports.push(frame.params.diagnostics.map(row => ({
      range: row.range, sourceHash: row.data?.hickory?.source_hash,
    })));
  }));
  await page.reload();
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  const minimap = page.getByRole("navigation", { name: "Document minimap" });
  await expect(pane).toBeVisible({ timeout: 25000 });
  const trace = await watchNativeSources(page);
  await page.evaluate(async () => {
    const bridge = await window.hickoryWinFormsSource;
    const trace = window.winInline = { colors: [], hints: [], diagnostics: [], hover: [] };
    for (const [name, kind] of [
      ["presentSemanticColors", "colors"], ["presentInlayHints", "hints"],
      ["presentDiagnostics", "diagnostics"], ["presentSourceHover", "hover"],
    ]) {
      const paint = bridge[name].bind(bridge);
      bridge[name] = (id, revision, ...payload) => {
        trace[kind].push({ id, revision, payload });
        return paint(id, revision, ...payload);
      };
    }
  });
  await tree.getByTitle(path, { exact: true }).click();
  await expect(page.getByRole("tab").filter({ hasText: path })).toHaveAttribute("aria-selected", "true");
  await expect(pane).toBeVisible();
  const mounted = await eventually(async () => {
    const reading = await trace();
    const opened = reading.opens.findLast(row => row.text === source);
    return opened && reading.views.findLast(row => row.id === opened.id);
  }, "native inline source viewport");
  const { id, revision } = mounted;
  const bounds = await pane.boundingBox();
  const view = async () => (await trace()).views.findLast(row => row.id === id && row.revision === revision);
  const observe = (kind, accepts) => eventually(async () => {
    const rows = await page.evaluate(kind => window.winInline[kind], kind);
    return rows.findLast(row => row.id === id && row.revision === revision && accepts(row.payload));
  }, kind + " for the exact native source");
  const colors = await observe("colors", ([ranges]) => ranges.some(([from, to]) => from === 6 && to === 10));
  const wrong = source.indexOf('"wrong"');
  const diagnostics = await observe("diagnostics", ([rows]) => rows.some(row =>
    row.from === wrong && row.to === wrong + '"wrong"'.length));
  const hasHints = ([hints]) => hints.some(row => row.label.includes(": Book")) &&
    hints.some(row => row.label.includes("amount="));
  const hints = await observe("hints", hasHints);
  assert.equal(await revealNativeCaret(page, id, revision, 0), true);
  const nativeField = await eventually(
    () => readNativeSourceFields().find(field => field.text === source.trimEnd()),
    "visible native source control for the inline fixture",
  );
  const pixels = () => nativeInlayPixels(nativeField);
  const shown = pixels();
  async function toggleHints(enabled) {
    await page.locator("nav").getByText("Edit", { exact: true }).click();
    const toggle = page.getByRole("checkbox", { name: "Show inlay hints" });
    await toggle.setChecked(enabled);
    await page.keyboard.press("Escape");
    await expect(toggle).toBeHidden();
    await expect.poll(async () => {
      const rows = await page.evaluate(() => window.winInline.hints);
      return rows.findLast(row => row.id === id && row.revision === revision)?.payload[0].length > 0;
    }).toBe(enabled);
  }
  await toggleHints(false);
  await expect.poll(pixels, { timeout: 10000 }).not.toBe(shown);
  await toggleHints(true);
  await expect.poll(pixels, { timeout: 10000 }).toBe(shown);
  assert.deepEqual(readNativeSourceFields([nativeField.handle]), [nativeField]);

  const opener = source.indexOf("print(") + "print".length;
  assert.equal(await revealNativeCaret(page, id, revision, opener), true);
  const delimiter = await eventually(async () => (await trace()).packets.findLast(row => row.id === id &&
    row.revision === revision && row.data.delimiters?.some(([from]) => from === opener)), "native delimiter pair");
  assert.deepEqual(delimiter.data.delimiters, [[opener, opener + 1, 1],
    [source.indexOf("\n", opener) - 1, source.indexOf("\n", opener), 1]]);
  const caret = source.indexOf("book.checkout") + "book.".length + 2;
  assert.equal(await revealNativeCaret(page, id, revision, caret), true);
  sendNativeKeys("+{F1}", { focusEditor: false });
  const hover = await observe("hover", ([, text]) => text.includes("checkout") && text.includes("Return the selected quantity."));
  await expect.poll(async () => (await view()).caret).toBe(caret);
  const lastDeclaration = source.slice(0, source.indexOf("def footer")).split("\n").length - 1;
  await expect.poll(async () => (await minimap.getAttribute("data-landmarks")).split(",").map(Number))
    .toContain(lastDeclaration);
  await minimap.press("End");
  await expect.poll(async () => (await view()).lastVisible).toBeGreaterThanOrEqual(lastDeclaration);
  assert.ok((await view()).firstVisible > 0);
  assert.equal((await view()).caret, caret);
  await minimap.press("Home");
  await expect.poll(async () => (await view()).firstVisible).toBe(0);
  assert.equal((await view()).caret, caret);
  assert.deepEqual(await pane.boundingBox(), bounds);
  assert.deepEqual((await trace()).edits, []);
  assert.ok((await readFile(join(workspace, path))).equals(Buffer.from(source)));
  console.log("WinForms native inline reading receipt", JSON.stringify({
    book: colors.payload[0].find(([from, to]) => from === 6 && to === 10),
    hints: hints.payload[0], diagnostics: diagnostics.payload[0], delimiters: delimiter.data.delimiters,
    hover: hover.payload[1], caret, lastDeclaration, bounds, inlayPixelsRestored: true,
  }));
}

async function verifyNativeLines(page, tree, { path, source }) {
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  await expect(pane).toBeVisible({ timeout: 25000 });
  const trace = await watchNativeSources(page);
  await page.evaluate(async () => {
    const bridge = await window.hickoryWinFormsSource;
    const apply = bridge.applyReviewedDraft.bind(bridge);
    const line = window.winLines = { hold: false };
    bridge.applyReviewedDraft = (id, revision, anchor, caret, text, done) => {
      const send = () => apply(id, revision, anchor, caret, text, accepted => {
        if (line.hold) line.acknowledged = accepted;
        done(accepted);
      });
      if (line.hold) line.release = send;
      else send();
    };
  });
  await tree.getByTitle(path, { exact: true }).click();
  await expect(page.getByRole("tab").filter({ hasText: path })).toHaveAttribute("aria-selected", "true");
  const mounted = await eventually(async () => {
    const reading = await trace();
    const opened = reading.opens.findLast(row => row.text === source);
    return opened && reading.views.findLast(row => row.id === opened.id);
  }, "native line editor");
  const { id, revision } = mounted;
  const frame = await pane.boundingBox();
  const [top, first, second, bottom] = source.split("\r\n");
  const compose = (...rows) => rows.join("\r\n");
  const secondAt = source.indexOf(second);
  const movedAt = top.length + 2;
  const duplicateAt = secondAt + second.length + 2;
  const duplicated = compose(top, first, second, second, bottom);
  const key = keys => sendNativeKeys(keys, { focusEditor: false });
  const states = [];
  async function expectState(text, anchor, caret) {
    await expect.poll(async () => nativeSourceState(await trace(), id, source))
      .toEqual({ source: text, selection: [anchor, caret], focus: id });
    states.push({ text, anchor, caret });
  }
  assert.equal(await revealNativeCaret(page, id, revision, secondAt + 6), true);
  key("+{LEFT 5}");
  await expectState(source, secondAt + 6, secondAt + 1);
  key("%{UP}");
  await expectState(compose(top, second, first, bottom), movedAt + 6, movedAt + 1);
  key("%{DOWN}");
  await expectState(source, secondAt + 6, secondAt + 1);
  await page.locator("nav").getByText("Edit", { exact: true }).click();
  await page.getByRole("button", { name: "Duplicate lines", exact: true }).click();
  await expectState(duplicated, duplicateAt + 6, duplicateAt + 1);
  key("^+k");
  await expectState(source, duplicateAt, duplicateAt);
  key("^z");
  await expectState(duplicated, duplicateAt + 6, duplicateAt + 1);
  key("^+z");
  await expectState(source, duplicateAt, duplicateAt);

  await page.evaluate(() => { window.winLines.hold = true; });
  const before = (await trace()).edits.length;
  key("%{UP}");
  await eventually(() => page.evaluate(() => typeof window.winLines.release === "function"), "held native line move");
  key("^{HOME}");
  await expectState(source, 0, 0);
  await page.evaluate(() => window.winLines.release());
  await expect.poll(() => page.evaluate(() => window.winLines.acknowledged)).toBe(false);
  assert.equal((await trace()).edits.length, before);
  assert.deepEqual(await pane.boundingBox(), frame);
  assert.ok((await readFile(join(workspace, path))).equals(Buffer.from(source)));
  console.log("WinForms native line commands receipt", JSON.stringify({ states, frame, obsoleteMoveRefused: true }));
}

async function verifyNativeRename(page, tree, files) {
  const host = ".simple-rust-source-host";
  const dialog = page.getByRole("dialog", { name: "Workspace change preview" });
  await expect(page.locator(host)).toBeVisible({ timeout: 25000 });
  const trace = await watchNativeSources(page);
  await page.evaluate(async () => {
    const bridge = await window.hickoryWinFormsSource;
    const review = window.winRename = { batches: [] };
    const apply = bridge.applyReviewedDraftGroup.bind(bridge);
    bridge.applyReviewedDraftGroup = (text, done) => {
      const batch = { drafts: JSON.parse(text) };
      review.batches.push(batch);
      const send = () => apply(text, accepted => {
        batch.accepted = accepted;
        done(accepted);
      });
      if (review.hold) review.release = send;
      else send();
    };
  });
  const batches = () => page.evaluate(() => window.winRename.batches);
  const tab = file => page.getByRole("tab").filter({ hasText: file.path });
  const [owner, peer] = files;
  for (const file of files) {
    await tree.getByTitle(file.path, { exact: true }).click();
    await expect(tab(file)).toHaveAttribute("aria-selected", "true");
  }
  // Drop the declaration tab at the right edge of the existing group.
  // Both native fields must stay mounted throughout admission.
  await tab(owner).evaluate(element => {
    const target = element.closest("section.group").querySelector('[role="tabpanel"]');
    const dataTransfer = new DataTransfer();
    element.closest(".tab").dispatchEvent(new DragEvent("dragstart", { bubbles: true, dataTransfer }));
    const bounds = target.getBoundingClientRect();
    target.dispatchEvent(new DragEvent("drop", { bubbles: true, dataTransfer,
      clientX: bounds.right - 1, clientY: bounds.top + bounds.height / 2 }));
  });
  await expect(page.locator(host)).toHaveCount(2);
  const pane = file => page.locator("section.group").filter({ has: tab(file) }).locator(host);
  const bounds = {};
  const views = {};
  for (const file of files) {
    await expect(pane(file)).toBeVisible();
    bounds[file.path] = await pane(file).boundingBox();
    views[file.path] = await eventually(async () => {
      const reading = await trace();
      const opened = reading.opens.findLast(row => row.text === file.source);
      return opened && reading.views.findLast(row => row.id === opened.id);
    }, file.path + " mounted native viewport");
  }
  const view = async file => (await trace()).views.findLast(row => row.id === views[file.path].id);
  const nativeOrder = [...files].sort((left, right) => bounds[left.path].x - bounds[right.path].x);
  // Capture native window handles before opening the review. Reading a
  // RichEdit window leaves the current selection and focus alone.
  const nativeHandles = await eventually(() => {
    const handles = readNativeSourceFields().map(row => row.handle);
    return handles.length === files.length && handles.every(handle => handle !== 0) && handles;
  }, "two native source fields before review");
  const expectDrafts = drafts => expect.poll(
    () => readNativeSourceFields(nativeHandles).map(row => row.text), { timeout: 15000 },
  ).toEqual(nativeOrder.map(file => drafts[files.indexOf(file)].replace(/\n+$/, "")));
  const editCommand = async name => {
    await page.locator("nav").getByText("Edit", { exact: true }).click();
    await page.getByRole("button", { name, exact: true }).click();
  };
  const close = async () => {
    await dialog.getByRole("button", { name: "Close change preview" }).click();
    await expect(dialog).toBeHidden();
  };
  const applyButton = dialog.getByRole("button", { name: "Apply to source drafts" });
  const focusAt = async (file, offset) => {
    const { id, revision } = await view(file);
    assert.equal(await revealNativeCaret(page, id, revision, offset), true);
    await expect.poll(async () => {
      const state = nativeSourceState(await trace(), id, file.source);
      return { focus: state.focus, selection: state.selection };
    }).toEqual({ focus: id, selection: [offset, offset] });
  };
  const originals = files.map(file => file.source);
  const renamed = originals.map(source => source.replaceAll("value", "quantity"));
  await expectDrafts(originals);
  async function prepare(name) {
    await tab(owner).click();
    await focusAt(owner, 1);
    await editCommand("Rename symbol");
    await dialog.getByRole("textbox", { name: "New symbol name" }).fill(name);
    await dialog.getByRole("button", { name: "Prepare rename" }).click();
    await expect(applyButton).toBeVisible({ timeout: 20000 });
    const choices = await dialog.getByRole("combobox", { name: "Preview source file" })
      .locator("option").allTextContents();
    assert.deepEqual(choices.sort(), files.map(file => file.path).sort());
  }
  async function history(direction, expected) {
    await editCommand(direction + " workspace change");
    await expect(dialog.getByRole("status")).toContainText(`Workspace ${direction.toLowerCase()} applied to 2 drafts`);
    await expectDrafts(expected);
    await close();
  }
  await prepare("quantity");
  await applyButton.click();
  await expect(dialog.getByRole("status")).toContainText("Applied 2 source drafts");
  await expectDrafts(renamed);
  const applied = (await batches()).at(-1);
  assert.equal(applied.accepted, true);
  assert.equal(applied.drafts.length, 2);
  for (const draft of applied.drafts) {
    await expect.poll(async () => (await trace()).views.findLast(row => row.id === draft.id)?.revision)
      .toBe(draft.revision + 1);
  }
  await close();
  await history("Undo", originals);
  await history("Redo", renamed);
  await history("Undo", originals);
  const refused = [];
  for (const file of [peer, owner]) {
    await prepare("retired");
    await page.evaluate(() => { window.winRename.hold = true; window.winRename.release = null; });
    await applyButton.click();
    await eventually(() => page.evaluate(() => typeof window.winRename.release === "function"),
      "held two-pane rename");
    const baseline = await Promise.all(files.map(view));
    const offset = file.source.length;
    await focusAt(file, offset);
    sendNativeKeys(" ", { focusEditor: false });
    const newer = files.map(entry => entry === file ? entry.source + " " : entry.source);
    await expectDrafts(newer);
    await page.evaluate(() => { window.winRename.hold = false; window.winRename.release(); });
    await expect(dialog.getByRole("status")).toContainText("native source revision, selection or composition changed");
    await expectDrafts(newer);
    const rejected = (await batches()).at(-1);
    assert.equal(rejected.drafts.length, 2);
    assert.equal(rejected.accepted, false);
    for (const [index, entry] of files.entries()) {
      assert.equal((await view(entry)).revision, baseline[index].revision + (entry === file ? 1 : 0));
    }
    refused.push(file.path);
    await close();
    await focusAt(file, offset + 1);
    sendNativeKeys("^z", { focusEditor: false });
    await expectDrafts(originals);
  }
  for (const file of files) {
    assert.deepEqual(await pane(file).boundingBox(), bounds[file.path]);
    assert.ok((await readFile(join(workspace, file.path))).equals(Buffer.from(file.source)));
  }
  console.log("WinForms native rename receipt", JSON.stringify({
    files: files.map(file => file.path), renamed, refused, bounds, savedBytesPreserved: true,
  }));
}

function readNativeSourceFields(handles = []) {
  const json = execFileSync("powershell.exe", ["-NoProfile", "-NonInteractive", "-STA", "-Command", `
    $ErrorActionPreference = 'Stop'
    Add-Type -TypeDefinition @'
using System;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Text;

public static class SourceFields {
    public sealed class Field {
        public long handle { get; set; }
        public int left { get; set; }
        public int top { get; set; }
        public int width { get; set; }
        public int height { get; set; }
        public string text { get; set; }
    }

    [StructLayout(LayoutKind.Sequential)]
    private struct Bounds { public int Left, Top, Right, Bottom; }
    private delegate bool Visit(IntPtr window, IntPtr context);
    [DllImport("user32.dll")] private static extern bool EnumChildWindows(IntPtr parent, Visit visit, IntPtr context);
    [DllImport("user32.dll")] private static extern bool IsWindowVisible(IntPtr window);
    [DllImport("user32.dll")] private static extern bool GetWindowRect(IntPtr window, out Bounds bounds);
    [DllImport("user32.dll")] private static extern uint GetWindowThreadProcessId(IntPtr window, out uint process);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern int GetClassName(IntPtr window, StringBuilder name, int capacity);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    private static extern IntPtr SendMessageTimeout(IntPtr window, uint message, IntPtr capacity,
        StringBuilder text, uint flags, uint timeout, out IntPtr copied);

    private static Field Read(IntPtr window, uint process) {
        uint owner;
        Bounds bounds;
        var name = new StringBuilder(256);
        if (!IsWindowVisible(window) || GetWindowThreadProcessId(window, out owner) == 0 ||
            owner != process || !GetWindowRect(window, out bounds) ||
            bounds.Right - bounds.Left < 160 || bounds.Bottom - bounds.Top < 120 ||
            GetClassName(window, name, name.Capacity) == 0 ||
            name.ToString().IndexOf("RichEdit", StringComparison.OrdinalIgnoreCase) < 0) return null;
        var text = new StringBuilder(8192);
        IntPtr copied;
        const uint getText = 0x000D;
        const uint abortIfHung = 0x0002;
        if (SendMessageTimeout(window, getText, new IntPtr(text.Capacity), text, abortIfHung, 1000, out copied)
            == IntPtr.Zero) return null;
        return new Field {
            handle = window.ToInt64(), left = bounds.Left, top = bounds.Top,
            width = bounds.Right - bounds.Left, height = bounds.Bottom - bounds.Top, text = text.ToString()
        };
    }

    public static Field[] Read(IntPtr parent, uint process, long[] handles) {
        var fields = new List<Field>();
        if (handles.Length == 0) {
            EnumChildWindows(parent, (window, context) => {
                var field = Read(window, process);
                if (field != null) fields.Add(field);
                return true;
            }, IntPtr.Zero);
            fields.Sort((left, right) => left.left.CompareTo(right.left));
        } else {
            foreach (long handle in handles) {
                var field = Read(new IntPtr(handle), process);
                if (field != null) fields.Add(field);
            }
        }
        return fields.ToArray();
    }
}
'@
    $window = Get-Process -Id ${app.pid}
    $fields = [SourceFields]::Read($window.MainWindowHandle, [uint32]$window.Id, [long[]]@(${handles.join(",")}))
    ConvertTo-Json -Compress -InputObject @($fields)
  `], { encoding: "utf8", timeout: 12000, windowsHide: true });
  // RichEdit normalizes line breaks in its display control. Saved bytes
  // and exact authored edit offsets have independent assertions.
  return JSON.parse(json).map(({ text, ...field }) => ({
    ...field, text: text.replace(/\r\n?/g, "\n").replace(/\n+$/, ""),
  }));
}

async function quickFixFixture() {
  const provider = process.env.HICKORY_SIMPLE_TEST_CLANGD;
  assert.ok(provider && (await stat(provider)).isFile(), "Set HICKORY_SIMPLE_TEST_CLANGD to the clangd executable.");
  const file = { path: "problem.cpp", source: "int first() {\n    return 1\n}\n" };
  await writeFile(join(workspace, ".hick-lsp.json"), JSON.stringify({
    servers: { cpp: { command: [resolve(provider), "--background-index=false", "--log=error"] } },
  }));
  await writeFile(join(workspace, file.path), file.source);
  return file;
}

async function verifyNativeQuickFix(page, tree, { path, source }) {
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  const dialog = page.getByRole("dialog", { name: "Workspace change preview" });
  await expect(pane).toBeVisible({ timeout: 25000 });
  const trace = await watchNativeSources(page);
  await page.evaluate(async () => {
    const bridge = await window.hickoryWinFormsSource;
    const review = window.winQuickFix = { diagnostics: [], admissions: [] };
    const diagnostics = bridge.presentDiagnostics.bind(bridge);
    bridge.presentDiagnostics = (id, revision, rows) => {
      review.diagnostics.push({ id, revision, rows });
      diagnostics(id, revision, rows);
    };
    const apply = bridge.applyReviewedDraft.bind(bridge);
    bridge.applyReviewedDraft = (id, revision, anchor, caret, text, done) => {
      const request = { id, revision, anchor, caret, draft: JSON.parse(text) };
      review.admissions.push(request);
      const send = () => apply(id, revision, anchor, caret, text, accepted => {
        request.accepted = accepted;
        done(accepted);
      });
      if (review.hold) review.release = send;
      else send();
    };
  });
  const review = () => page.evaluate(() => {
    const { diagnostics, admissions } = window.winQuickFix;
    return { diagnostics, admissions };
  });
  await tree.getByTitle(path, { exact: true }).click();
  await expect(page.getByRole("tab").filter({ hasText: path })).toHaveAttribute("aria-selected", "true");
  await expect(pane).toBeVisible();
  const id = await eventually(async () => (await trace()).opens.findLast(entry => entry.text === source)?.id,
    "native Clang diagnostic source");
  const frame = await pane.boundingBox();
  const index = source.indexOf("return 1") + "return 1".length;
  const fixed = source.slice(0, index) + ";" + source.slice(index);
  const key = keys => sendNativeKeys(keys, { focusEditor: false });
  const view = async () => (await trace()).views.findLast(entry => entry.id === id);
  const state = async () => nativeSourceState(await trace(), id, source);
  const after = async text => expect.poll(async () => (await state()).source).toBe(text);
  const close = async () => {
    await dialog.getByRole("button", { name: "Close change preview" }).click();
    await expect(dialog).toBeHidden();
  };
  const applyButton = dialog.getByRole("button", { name: "Apply to source drafts" });
  async function prepare() {
    const current = await eventually(view, "current native source viewport");
    const mark = await eventually(async () => (await review()).diagnostics
      .findLast(row => row.id === id && row.revision === current.revision)?.rows
      .find(row => /expected.*semicolon|expected.*';'/i.test(row.message)), "current clangd semicolon diagnostic");
    assert.equal(await revealNativeCaret(page, id, current.revision, mark.from), true);
    await expect.poll(async () => {
      const now = await state();
      return [now.focus, ...now.selection ?? []];
    }).toEqual([id, mark.from, mark.from]);
    key("^.");
    await expect(dialog).toBeVisible();
    await dialog.getByRole("button", { name: "Prepare provider actions" }).click();
    const fix = dialog.getByRole("button", { name: /semicolon|insert.*;/i });
    await expect(fix).toBeVisible({ timeout: 15000 });
    const action = await fix.textContent();
    await fix.click();
    await expect(applyButton).toBeVisible({ timeout: 15000 });
    await expect(dialog.locator("pre").filter({ hasText: "return 1;" })).toBeVisible();
    return { mark, action, revision: current.revision };
  }
  const prepared = await prepare();
  await applyButton.click();
  await expect(dialog.getByRole("status")).toContainText("Applied 1 source drafts");
  await after(fixed);
  await close();
  async function changeHistory(direction, expected) {
    await page.locator("nav").getByText("Edit", { exact: true }).click();
    await page.getByRole("button", { name: `${direction} workspace change`, exact: true }).click();
    await expect(dialog.getByRole("status")).toContainText(`Workspace ${direction.toLowerCase()} applied`);
    await after(expected);
    await close();
  }
  await changeHistory("Undo", source);
  await changeHistory("Redo", fixed);
  await changeHistory("Undo", source);

  const stale = await prepare();
  await page.evaluate(() => { window.winQuickFix.hold = true; });
  await applyButton.click();
  await eventually(() => page.evaluate(() => typeof window.winQuickFix.release === "function"), "held native review");
  assert.equal(await revealNativeCaret(page, id, stale.revision, stale.mark.from), true);
  key(" ");
  const newer = source.slice(0, stale.mark.from) + " " + source.slice(stale.mark.from);
  await after(newer);
  await page.evaluate(() => window.winQuickFix.release());
  await expect(dialog.getByRole("status")).toContainText("native source revision, selection or composition changed");
  await after(newer);
  const rejected = (await review()).admissions.at(-1);
  assert.equal(rejected.accepted, false);
  await close();
  const active = await view();
  assert.equal(await revealNativeCaret(page, id, active.revision, stale.mark.from + 1), true);
  key("^z");
  await after(source);
  assert.deepEqual(await pane.boundingBox(), frame);
  assert.ok((await readFile(join(workspace, path))).equals(Buffer.from(source)));
  console.log("WinForms native Quick Fix receipt", JSON.stringify({
    prepared, stale, insertedAt: index, savedBytesPreserved: true, staleRefused: true, bounds: frame,
  }));
}

async function verifyNativeOrganizeImports(page, tree, fixture) {
  const { path, source, compiler } = fixture;
  const trace = await watchNativeSources(page);
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  await tree.getByTitle(path, { exact: true }).click();
  await expect(pane).toBeVisible();
  const mounted = await eventually(async () => {
    const reading = await trace();
    const opened = reading.opens.findLast(row => row.text === source);
    return opened && reading.views.findLast(row => row.id === opened.id);
  }, "native TypeScript pane");
  const { id } = mounted;
  const bounds = await pane.boundingBox(), editor = await pane.elementHandle();
  const view = async () => (await trace()).views.findLast(row => row.id === id);
  const state = async () => nativeSourceState(await trace(), id, source);
  const key = text => sendNativeKeys(text, { focusEditor: false });
  const selection = [source.indexOf(fixture.selection), source.indexOf(fixture.selection) + fixture.selection.length];
  const draft = source + "// retained dirty";
  const organized = draft.replace("import { zebra, unused, useful }", fixture.expected);
  const dialog = page.getByRole("dialog", { name: "Workspace change preview", exact: true });
  const button = name => dialog.getByRole("button", { name, exact: true });
  const status = dialog.getByRole("status");
  async function editMenu(name) {
    await page.locator("nav").getByText("Edit", { exact: true }).click();
    await page.getByRole("button", { name, exact: true }).click();
  }
  async function append(text, prior, next) {
    assert.ok(await revealNativeCaret(page, id, (await view()).revision, prior.length));
    key(text);
    await expect.poll(async () => (await state()).source).toBe(next);
    await expect.poll(async () => (await state()).selection).toEqual([next.length, next.length]);
  }
  await append("// retained dirty", source, draft);
  const revision = (await view()).revision;
  assert.ok(await revealNativeCaret(page, id, revision, selection[1], selection[0]));
  await page.evaluate(async ({ id, revision }) =>
    (await window.hickoryWinFormsSource).scrollMinimap(id, revision, 1, false), { id, revision });
  const initial = await eventually(async () => {
    const current = await view();
    return current.firstVisible === 1 && current;
  }, "scrolled native TypeScript viewport");
  assert.deepEqual([initial.anchor, initial.caret], selection);
  async function retained(expected, position = initial) {
    await expect.poll(async () => {
      const reading = await state();
      return { source: reading.source, selection: reading.selection };
    }).toEqual({ source: expected, selection: [position.anchor, position.caret] });
    const current = await view();
    for (const field of ["top", "origin", "horizontal", "column", "firstVisible", "lastVisible"]) {
      assert.equal(current[field], position[field], `retained native ${field}`);
    }
    assert.ok(await pane.evaluate((element, editor) => element === editor, editor));
    assert.deepEqual(await pane.boundingBox(), bounds);
    assert.deepEqual(await readFile(join(workspace, path)), Buffer.from(source));
  }
  async function prepare() {
    await editMenu(fixture.menu);
    await eventually(async () => {
      await button(fixture.prepare).click();
      const answer = await eventually(async () => {
        if (await button(fixture.title).isVisible()) return "ready";
        const notice = await status.textContent();
        return !notice?.startsWith("Preparing") && notice;
      }, "TypeScript action response");
      if (answer.includes("with a connected language provider")) return false;
      assert.equal(answer, "ready");
      return true;
    }, "connected TypeScript provider");
    await button(fixture.title).click();
    await expect(button("Apply to source drafts")).toBeVisible();
    await expect(dialog.getByLabel("Preview source file").locator("option:checked")).toHaveText(path);
    const visible = [draft, organized].map(text => text.split("\n").slice(0, 100).join("\n"));
    assert.deepEqual(await dialog.locator("pre").allTextContents(), visible);
  }
  const close = () => button("Close change preview").click();
  await prepare();
  await retained(draft);
  await button("Apply to source drafts").click();
  await expect(status).toContainText("Applied 1 source drafts");
  await close();
  await retained(organized);
  for (const [direction, result] of [["Undo", draft], ["Redo", organized], ["Undo", draft]]) {
    await editMenu(`${direction} workspace change`);
    await expect(status).toContainText(`Workspace ${direction.toLowerCase()} applied to 1 drafts`);
    await close();
    await retained(result);
  }

  // The old review stays open while native input advances the draft.
  // Refusal must preserve both the newer source and its viewport.
  await prepare();
  const newer = draft + "!";
  await append("!", draft, newer);
  const newerView = await view();
  const editCount = (await trace()).edits.length;
  await button("Apply to source drafts").click();
  await expect(status).toContainText("changed. Prepare the proposal again");
  await close();
  await retained(newer, newerView);
  assert.equal((await trace()).edits.length, editCount);
  const candidate = join(workspace, "reviewed.ts");
  await writeFile(candidate, organized);
  execFileSync(process.execPath, [compiler, "--noEmit", "--strict", "--target", "ES2022", "--module", "ESNext",
    "--moduleResolution", "bundler", "--ignoreConfig", candidate], { timeout: 30000 });
  assert.ok(await revealNativeCaret(page, id, (await view()).revision, newer.length, source.length));
  key("{BACKSPACE}");
  await expect.poll(async () => (await state()).source).toBe(source);
  assert.deepEqual(await readFile(join(workspace, path)), Buffer.from(source));
  console.log("WinForms native Organize imports receipt", JSON.stringify({
    selection, top: initial.top, firstVisible: initial.firstVisible, bounds, savedBytesPreserved: true,
    staleRefused: true, strictTypeScript: true,
  }));
}

async function verifyNativeNavigation(page, tree, { origin, target }) {
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  await expect(pane).toBeVisible({ timeout: 25000 });
  const trace = await watchNativeSources(page);
  const key = keys => sendNativeKeys(keys, { focusEditor: false });
  const activeTab = file => page.getByRole("tab").filter({ hasText: file.path });
  const readView = async file => {
    const reading = await trace();
    const opened = reading.opens.findLast(entry => entry.text === file.source);
    return opened && reading.views.findLast(view => view.id === opened.id && view.id === reading.focus);
  };
  const expectCaret = async (file, offset) => {
    await expect(activeTab(file)).toHaveAttribute("aria-selected", "true");
    return eventually(async () => {
      const view = await readView(file);
      if (view?.anchor === offset && view.caret === offset) return view;
    }, file.path + " focused caret at " + offset, 15000);
  };
  const request = async (keys, query, accept) => eventually(async () => {
    const before = (await trace()).carets.length;
    key(keys);
    const caret = await eventually(async () => (await trace()).carets.slice(before)
      .find(row => row.reason === "navigation:" + query), query + " native request", 5000);
    const packet = await eventually(async () => (await trace()).packets.findLast(row =>
      row.id === caret.id && row.sequence === caret.sequence && row.data.navigation &&
      row.data.hint?.label !== "Searching…"), query + " native reply", 15000);
    if (accept(packet.data.rows)) return packet;
    // A provider can finish indexing imports after the first native query.
    key("{ESC}");
    await delay(250);
  }, query + " indexed locations", 35000);
  const bound = await pane.boundingBox();
  await tree.getByTitle(origin.path, { exact: true }).click();
  await expect(activeTab(origin)).toHaveAttribute("aria-selected", "true");
  const mounted = await eventually(async () => {
    const reading = await trace();
    const opened = reading.opens.findLast(entry => entry.text === origin.source);
    return opened && reading.views.findLast(view => view.id === opened.id);
  }, "native navigation origin");
  const use = origin.source.lastIndexOf("value");
  const declaration = target.source.indexOf("value");
  assert.equal(await revealNativeCaret(page, mounted.id, mounted.revision, use + 2), true);
  const before = await expectCaret(origin, use + 2);
  assert.ok(before.firstVisible > 0, "The original viewport must start below the first row.");
  const isTarget = row => row.label === target.path && row.detail === "1:13";
  const definition = await request("{F12}", "definition", rows => rows.length === 1 && isTarget(rows[0]));
  assert.deepEqual(await pane.boundingBox(), bound);
  key("{ENTER}");
  await expectCaret(target, declaration);
  key("^%{LEFT}");
  const back = await expectCaret(origin, use + 2);
  assert.equal(back.firstVisible, before.firstVisible);
  assert.equal(back.horizontal, before.horizontal);
  key("^%{RIGHT}");
  await expectCaret(target, declaration);
  const address = `${origin.source.slice(0, use).split("\n").length}:7`;
  const isUsage = row => row.label === origin.path && row.detail === address;
  const references = await request("+{F12}", "references", rows =>
    rows.some(isUsage) && rows.some(isTarget));
  const index = references.data.rows.findIndex(isUsage);
  if (index > 0) {
    key(`{DOWN ${index}}`);
    await expect.poll(async () => (await trace()).selections.findLast(row =>
      row.id === references.id && row.sequence === references.sequence)?.index).toBe(index);
  }
  key("{ENTER}");
  await expectCaret(origin, use);
  assert.deepEqual(await pane.boundingBox(), bound);
  assert.deepEqual((await trace()).edits, []);
  for (const file of [origin, target]) {
    assert.ok((await readFile(join(workspace, file.path))).equals(Buffer.from(file.source)));
  }
  console.log("WinForms native navigation receipt", JSON.stringify({
    origin: { path: origin.path, caret: use + 2, firstVisible: before.firstVisible, horizontal: before.horizontal },
    returned: { caret: back.caret, firstVisible: back.firstVisible, horizontal: back.horizontal },
    definition: definition.data.rows, references: references.data.rows, finalCaret: use, bounds: bound,
  }));
}

async function fenceCompletionFixtures() {
  await configurePythonProvider();
  const cases = {};
  for (const kind of ["ordinary", "runnable"]) {
    const path = kind + ".md";
    const info = kind === "runnable" ? 'python exec="true" id="book"' : "python";
    const label = "priceCents";
    const source = [
      "# Notebook 🐝", "", "  ```" + info,
      "  class Book:", "      priceCents: int = 799",
      "      def checkout(self, amount: int, currency: str) -> str:",
      "          return currency", "  book = Book()", "  book.priceCents",
      "  ```", "", "```python", "neighbor = 1", "```", "",
    ].join("\r\n");
    const anchor = source.lastIndexOf(label);
    const preceding = source.slice(0, anchor).split("\n");
    cases[kind] = { path, source, anchor, label, trigger: ".", prefix: "pC",
      line: preceding.length - 1, character: preceding.at(-1).length };
    await writeFile(join(workspace, path), source);
  }
  return cases;
}

// This is the same mounted control used by the controlled contributor
// replay. The accessibility label reads the displayed active parameter.
function nativeParameter() {
  return execFileSync("powershell.exe", ["-NoProfile", "-NonInteractive", "-STA", "-Command", `
    $ErrorActionPreference = 'Stop'
    Add-Type -AssemblyName UIAutomationClient, UIAutomationTypes
    $window = Get-Process -Id ${app.pid}
    $root = [System.Windows.Automation.AutomationElement]::FromHandle($window.MainWindowHandle)
    $any = [System.Windows.Automation.Condition]::TrueCondition
    foreach ($element in $root.FindAll([System.Windows.Automation.TreeScope]::Descendants, $any)) {
      if (!$element.Current.IsOffscreen -and $element.Current.Name -match '^Call signature[.] .+[.] Active parameter (.+)$') {
        $Matches[1]
        break
      }
    }
  `], { encoding: "utf8", timeout: 10000, windowsHide: true }).trim();
}

async function verifyNativeRoutedCompletion(page, tree, cases, { fences = false } = {}) {
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  const replies = [];
  if (fences) page.on("websocket", socket => {
    const pending = new Map();
    const frame = data => Buffer.isBuffer(data) && data[0] === 2
      ? JSON.parse(data.subarray(1).toString()) : undefined;
    socket.on("framesent", ({payload}) => {
      const request = frame(payload);
      if (request?.method === "hick/completion" || request?.method === "textDocument/completion") {
        pending.set(request.id, request.params);
      }
    });
    socket.on("framereceived", ({payload}) => {
      const reply = frame(payload);
      const params = pending.get(reply?.id);
      if (!params) return;
      pending.delete(reply.id);
      const items = reply.result?.items ?? reply.result;
      const labels = Array.isArray(items) ? items.map(item => item.label) : [];
      replies.push({ uri: params.textDocument.uri, position: params.position, context: params.context, labels });
    });
  });
  if (fences) await page.reload();
  await expect(pane).toBeVisible({ timeout: 25000 });
  const trace = await watchNativeSources(page);
  const key = keys => sendNativeKeys(keys, { focusEditor: false });
  // SendKeys treats these punctuation marks as control syntax. Escape only
  // typed source text, so the explicit completion shortcut remains a chord.
  const type = source => key(source.replace(/[+^%~(){}\[\]]/g, mark => "{" + mark + "}"));
  for (const [language, profile] of Object.entries(cases)) {
    const { path, source, anchor, label, trigger, prefix } = profile;
    console.log("WinForms completion route", language, path);
    await tree.getByTitle(path, { exact: true }).click();
    await expect(page.getByRole("tab").filter({ hasText: path })).toHaveAttribute("aria-selected", "true");
    await expect(pane).toBeVisible();
    const native = await eventually(async () => {
      const reading = await trace();
      const opened = reading.opens.findLast(entry => entry.text === source);
      return opened && reading.views.findLast(view => view.id === opened.id);
    }, language + " native viewport");
    const { id, revision } = native;
    const end = anchor + label.length;
    const start = anchor - trigger.length;
    const left = source.slice(0, start);
    const right = source.slice(end);
    const typed = left + trigger + prefix + right;
    const typedCaret = anchor + prefix.length;
    const expectState = (draft, caret) => expect.poll(async () => nativeSourceState(await trace(), id, source))
      .toEqual({ source: draft, selection: [caret, caret], focus: id });
    const uri = "hick:///" + encodeURIComponent(path);
    const fencedReply = (column, typedTrigger) => replies.find(reply => reply.uri === uri &&
      reply.position.line === profile.line && reply.position.character === column &&
      (!typedTrigger || reply.context?.triggerCharacter === trigger) && reply.labels.includes(label));
    if (!fences) await eventually(async () => (await contributorProviderEvents()).some(event =>
      event.route_open === language && event.languageId === language), language + " provider open");
    assert.equal(await revealNativeCaret(page, id, revision, end), true, language + " caret reveal");
    await expectState(source, end);
    const bounds = await pane.boundingBox();
    if (fences) {
      await eventually(async () => {
        key("^ ");
        await delay(150);
        return fencedReply(profile.character + label.length);
      }, language + " mounted provider warmup", 20000);
      key("{ESC}");
    }
    key(`{BACKSPACE ${end - start}}`);
    await expectState(left + right, start);
    if (trigger) {
      type(trigger);
      await expectState(left + trigger + right, anchor);
      await eventually(async () => fences ? fencedReply(profile.character, true) :
        (await contributorProviderEvents()).some(event => event.route_completion === language && event.prefix === "" &&
          event.context?.triggerCharacter === trigger.at(-1)), language + " punctuation request", 15000);
    }
    type(prefix);
    await expectState(typed, typedCaret);
    if (!trigger) key("^ ");
    const prefixOffer = await eventually(async () => {
      const reading = await trace();
      const caret = reading.carets.findLast(row => row.id === id && row.caret === typedCaret);
      const packet = reading.packets.findLast(row => row.id === id && row.sequence === caret?.sequence && row.data.rows);
      return packet?.data.rows.some(row => row.label === label) && packet;
    }, language + " native prefix offer", 15000);
    if (!fences) assert.deepEqual(prefixOffer.data.rows.map(row => row.label), [label]);
    const completion = fences ? fencedReply(profile.character + prefix.length) :
      (await contributorProviderEvents()).find(event => event.route_completion === language &&
        event.prefix === prefix && event.position.line === profile.line &&
        event.position.character === profile.character + prefix.length);
    assert.ok(completion, language + " exact provider prefix and position");
    const index = prefixOffer.data.rows.findIndex(row => row.label === label);
    if (index > 0) {
      key(`{DOWN ${index}}`);
      await expect.poll(async () => (await trace()).selections.findLast(row =>
        row.id === id && row.sequence === prefixOffer.sequence)?.index).toBe(index);
    }
    key(trigger ? "{TAB}" : "{ENTER}");
    await expectState(source, end);
    key("^z");
    await expectState(typed, typedCaret);
    key("^+z");
    await expectState(source, end);
    const signatures = [];
    if (fences) {
      key(`{BACKSPACE ${label.length}}checkout{(}`);
      const opening = "checkout(";
      const before = source.slice(0, anchor);
      const closer = await eventually(async () => {
        const reading = nativeSourceState(await trace(), id, source);
        if (reading.source === before + opening + right) return { text: "" };
        if (reading.source === before + opening + ")" + right) return { text: ")" };
      }, language + " native call opener");
      for (const [entered, active] of [[opening, "amount: int"], [opening + "1, ", "currency: str"]]) {
        if (entered !== opening) type("1, ");
        const caret = anchor + entered.length;
        await expectState(before + entered + closer.text + right, caret);
        await expect.poll(nativeParameter).toBe(active);
        signatures.push({ caret, active });
      }
      key(`${closer.text ? "{DELETE}" : ""}{BACKSPACE ${opening.length + 3}}${label}`);
      await expectState(source, end);
    }
    const last = (await trace()).views.findLast(view => view.id === id);
    assert.equal(last.firstVisible, native.firstVisible);
    assert.equal(last.horizontal, native.horizontal);
    assert.deepEqual(await pane.boundingBox(), bounds);
    assert.ok((await readFile(join(workspace, path))).equals(Buffer.from(source)));
    console.log("WinForms routed completion receipt", JSON.stringify({
      language, path, trigger, prefix, typed, accepted: source, selection: [end, end], bounds, signatures,
    }));
  }
  if (fences) assert.ok(!(await readdir(workspace)).some(path => path.endsWith(".py")));
  console.log("WinForms routed completion count", Object.keys(cases).length);
}

async function verifyNativeContributor(page, tree, profile, requests) {
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  const replyIds = new Set();
  const documentationReplies = new Set();
  const diagnostics = new Set();
  let holdSignature = false;
  let heldSignatureId;
  let retiredSignatureReply = false;
  page.on("websocket", socket => {
    const completionRequests = new Set();
    function lsp(payload) {
      return Buffer.isBuffer(payload) && payload[0] === 2
        ? JSON.parse(payload.subarray(1).toString()) : null;
    }
    socket.on("framesent", ({ payload }) => {
      const request = lsp(payload);
      const completion = request?.method === "hick/completion" || request?.method === "textDocument/completion";
      if (completion || request?.method?.startsWith("textDocument/")) {
        const { textDocument, position, context } = request.params ?? {};
        requests.push({ method: request.method, uri: textDocument?.uri, position, context });
      }
      if (completion) completionRequests.add(request.id);
      if (request?.method === "completionItem/resolve" && request.params.label === profile.heldDocumentation) {
        replyIds.add(request.id);
      }
      if (holdSignature && heldSignatureId === undefined && request?.method === "textDocument/signatureHelp" &&
          request.params.position.line === profile.line && request.params.position.character === profile.character + "checkout(".length) {
        heldSignatureId = request.id;
      }
    });
    socket.on("framereceived", ({ payload }) => {
      const reply = lsp(payload);
      if (reply?.method === "textDocument/publishDiagnostics") {
        diagnostics.add(reply.params.uri);
        requests.push({ publication: reply.params.uri });
      }
      if (completionRequests.delete(reply?.id)) {
        const items = reply.result?.items ?? reply.result;
        requests.push({ completion: Array.isArray(items) ? items.map(item => item.label) : null,
          error: reply.error?.message });
      }
      if (replyIds.has(reply?.id) && reply.result?.documentation) documentationReplies.add(reply.id);
      if (heldSignatureId !== undefined && reply?.id === heldSignatureId && reply.result === null) {
        retiredSignatureReply = true;
      }
    });
  });
  const hold = nativeContributorOccurrences ? await holdOuterOccurrenceReply(page, profile.path) : null;
  const beforeReload = (await contributorProviderEvents()).length;
  await page.reload();
  await expect(pane).toBeVisible({ timeout: 25000 });
  if (!hold) {
    await eventually(async () => (await contributorProviderEvents()).slice(beforeReload).some(event =>
      event.route_open === "python" && event.uri.endsWith("/" + profile.projectedPath)),
      "the project's projected Python document to open");
  }
  const trace = await watchNativeSources(page, profile.source);
  await tree.getByTitle(profile.path, { exact: true }).click();
  await expect(page.getByRole("tab").filter({ hasText: profile.path })).toHaveAttribute("aria-selected", "true");
  await expect(pane).toBeVisible();
  const bounds = await pane.boundingBox();
  const nativeView = await eventually(async () => {
    const reading = await trace();
    return reading.views.findLast(view => view.id === reading.contributor);
  }, "native contributor viewport");
  const { id, revision } = nativeView;
  if (hold) {
    await verifyContributorOccurrences(page, pane, trace, profile, id, revision, hold);
    return;
  }
  const authoredUri = "hick:///" + encodeURIComponent(profile.path);
  await eventually(() => diagnostics.has(authoredUri), "diagnostics addressed to the opened contributor");
  const end = profile.anchor + profile.label.length;
  assert.equal(await revealNativeCaret(page, id, revision, end), true, "The native contributor could not reveal the target member.");
  const key = keys => sendNativeKeys(keys, { focusEditor: false });
  const state = async () => nativeSourceState(await trace(), id, profile.source);
  const expectState = (source, caret) => expect.poll(state).toEqual({ source, selection: [caret, caret], focus: id });
  const from = profile.anchor - profile.trigger.length;
  const suffix = profile.source.slice(end);
  const offer = async () => (await trace()).packets.findLast(packet => packet.id === id && Array.isArray(packet.data.rows));
  const labels = [...profile.alternateLabels, profile.label];

  await expectState(profile.source, end);
  key(`{BACKSPACE ${end - from}}`);
  await expectState(profile.source.slice(0, from) + suffix, from);
  key(profile.trigger);
  await expectState(profile.source.slice(0, profile.anchor) + suffix, profile.anchor);
  await eventually(async () => (await trace()).carets.some(row => row.id === id && row.caret === profile.anchor &&
    row.reason === "typed" && row.typed === profile.trigger), "the native punctuation typing event");
  await expect.poll(async () => (await offer())?.data.rows?.map(row => row.label), { timeout: 15000 }).toEqual(labels);
  const triggerOffer = await offer();
  key(profile.prefix);
  const typed = profile.source.slice(0, profile.anchor) + profile.prefix + suffix;
  const typedCaret = profile.anchor + profile.prefix.length;
  await expectState(typed, typedCaret);
  await expect.poll(async () => {
    const current = await offer();
    return current?.sequence > triggerOffer.sequence ? current.data.rows?.map(row => row.label) : null;
  }, { timeout: 15000 }).toEqual(labels);
  const prefixOffer = await offer();
  key("{DOWN}");
  await expect.poll(async () => (await trace()).selections.findLast(row => row.id === id)?.index).toBe(1);
  assert.equal((await trace()).selections.at(-1).sequence, prefixOffer.sequence);
  await expectState(typed, typedCaret);
  await eventually(() => stat(join(temp, "routed-release.held")).then(() => true, () => false), "held provider documentation");
  key("{DOWN 3}");
  await expect.poll(async () => (await trace()).selections.findLast(row => row.id === id)?.index).toBe(labels.length - 1);
  const documentation = profile.deferredDocumentation[profile.label];
  await expect.poll(async () => (await offer())?.data.rows?.at(-1)?.info).toContain(documentation);
  const selected = await offer();
  await writeFile(join(temp, "routed-release"), "");
  await expect.poll(() => documentationReplies.size).toBeGreaterThan(0);
  await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
  assert.deepEqual(await offer(), selected);
  await expectState(typed, typedCaret);
  key("{TAB}");
  await expectState(profile.source, end);
  key("^z");
  await expectState(typed, typedCaret);
  key("^+z");
  await expectState(profile.source, end);
  const signatures = [];
  if (profile.callParameters) {
    const opening = "checkout(";
    const call = profile.callParameters;
    const prefix = profile.source.slice(0, profile.anchor);
    key(`{BACKSPACE ${profile.label.length}}checkout{(}`);
    const closer = await eventually(async () => {
      const observed = await state();
      const caret = profile.anchor + opening.length;
      if (observed.focus !== id || !observed.selection || observed.selection.some(offset => offset !== caret)) return;
      const exact = prefix + opening;
      if (observed.source === exact + suffix) return { text: "" };
      if (observed.source === exact + ")" + suffix) return { text: ")" };
    }, "native call opener");
    async function readArgument(entered, active) {
      const source = prefix + entered + closer.text + suffix;
      const caret = profile.anchor + entered.length;
      await expectState(source, caret);
      await expect.poll(async () => {
        const packet = await offer();
        const hint = packet?.data.hint;
        return hint?.active ? hint.label.slice(...hint.active) : null;
      }).toBe(active);
      return { source, caret, active };
    }
    signatures.push(await readArgument(opening, call.first));
    await expect.poll(nativeParameter).toBe(call.first);
    key(call.typed);
    const second = opening + call.typed;
    signatures.push(await readArgument(second, call.second));
    await expect.poll(nativeParameter).toBe(call.second);
    holdSignature = true;
    await writeFile(join(temp, "routed-release.signature-armed"), "");
    key(`{LEFT ${call.typed.length}}`);
    await eventually(() => stat(join(temp, "routed-release.signature-held")).then(() => true, () => false),
      "held first-argument reply");
    key(`{RIGHT ${call.typed.length}}2`);
    const changed = second + "2";
    await readArgument(changed, call.second);
    await writeFile(join(temp, "routed-release.signature"), "");
    await expect.poll(() => retiredSignatureReply).toBe(true);
    signatures.push(await readArgument(changed, call.second));
    await expect.poll(nativeParameter).toBe(call.second);
    // Restore the fixture through the mounted editor so the ordinary
    // Close Window action can succeed without a dirty-draft confirmation.
    key(`${closer.text ? "{DELETE}" : ""}{BACKSPACE ${changed.length}}${profile.label}`);
    await expectState(profile.source, end);
  }
  assert.deepEqual(await pane.boundingBox(), bounds);
  const provider = contributorFixture("verify");
  console.log("WinForms contributor completion receipt", JSON.stringify({
    path: profile.path, typed, accepted: profile.source, selections: { typed: typedCaret, accepted: end },
    bounds, documentation, provider, signatures,
  }));
}

async function contributorProviderEvents() {
  const contents = await readFile(join(temp, "routes.jsonl"), "utf8").catch(() => "");
  return contents.split("\n").slice(0, -1).filter(Boolean).map(line => JSON.parse(line));
}
try {
  const debuggerOrigin = `http://127.0.0.1:${debug}`;
  try {
    await eventually(() => {
      if (app.exitCode !== null) throw new Error("The app exited before WebView2 opened.");
      return fetch(`${debuggerOrigin}/json/version`, { signal: AbortSignal.timeout(1000) })
        .then(response => response.ok).catch(() => false);
    }, "WebView2", 75000);
  } catch (error) {
    const log = await readFile(join(temp, "engine", "engine", "engine.log"), "utf8").catch(() => "");
    const details = log.trim().split(/\r?\n/).slice(-10).join("\n");
    throw new Error([error.message, workspaceWindowStatus(), details].filter(Boolean).join("\n"), { cause: error });
  }
  browser = await chromium.connectOverCDP(debuggerOrigin, { noDefaults: true });
  const page = await eventually(() => browser.contexts().flatMap(context => context.pages())
    .find(tab => new URL(tab.url()).pathname === "/simple.html"), "the WinForms workspace");
  const tree = page.locator('[aria-label="Files"]');
  const endpoint = new URL("/api/files", page.url());
  const refused = await fetch(endpoint, { headers: { Origin: "https://other.example" } });
  assert.equal(refused.status, 403);

  if (routed) {
    await verifyNativeRoutedCompletion(page, tree, routed, { fences: nativeFences });
  } else if (navigation) {
    await verifyNativeNavigation(page, tree, navigation);
  } else if (quickFix) {
    await verifyNativeQuickFix(page, tree, quickFix);
  } else if (imports) {
    await verifyNativeOrganizeImports(page, tree, imports);
  } else if (rename) {
    await verifyNativeRename(page, tree, rename);
  } else if (lines) {
    await verifyNativeLines(page, tree, lines);
  } else if (inline) {
    const reports = [];
    try {
      await verifyNativeInlineReading(page, tree, inline, reports);
    } catch (error) {
      const packets = await page.evaluate(() => Object.fromEntries(
        Object.entries(window.winInline ?? {}).map(([kind, rows]) => [kind, rows.slice(-3)]))).catch(() => undefined);
      console.error("WinForms inline reading trace", JSON.stringify({ packets, reports: reports.slice(-4) }).slice(0, 8000));
      throw error;
    }
  } else if (contributor) {
    const requests = [];
    try {
      await verifyNativeContributor(page, tree, contributor, requests);
    } catch (error) {
      const native = await page.evaluate(() => {
        const trace = window.winContributor;
        return trace && { carets: trace.carets.slice(-8), selections: trace.selections.slice(-8),
          labels: trace.packets.slice(-8).map(packet => packet.data.rows?.map(row => row.label)) };
      }).catch(() => undefined);
      console.error("WinForms contributor diagnostics", JSON.stringify({
        native, browser: requests.slice(-12), provider: (await contributorProviderEvents()).slice(-12),
      }));
      throw error;
    }
  } else if (nativeEditor) {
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

  if (contributor || routed || navigation || quickFix || imports || rename || lines || inline) {
    await expect.poll(() => page.evaluate(() =>
      window.dispatchEvent(new Event("beforeunload", { cancelable: true }))),
    { message: "The editor replay should leave a clean workspace." }).toBe(true);
  }
  execFileSync("powershell.exe", ["-NoProfile", "-NonInteractive", "-Command",
    `if (-not (Get-Process -Id ${app.pid}).CloseMainWindow()) { exit 1 }`],
    { windowsHide: true, timeout: 10000 });
  const exit = await Promise.race([stopped, delay(25000, null, { ref: false })]);
  assert.equal(exit?.[0], 0, "Closing the last window should stop the app. " +
    (exit ? "" : workspaceWindowStatus()));
  await eventually(() => fetch(endpoint, { signal: AbortSignal.timeout(1000) })
    .then(() => false).catch(() => true), "the workspace host to detach", 10000);
  if (!focusedNative) {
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
