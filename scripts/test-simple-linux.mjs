import assert from "node:assert/strict";
import { execFile, spawn } from "node:child_process";
import { once } from "node:events";
import { access, mkdir, mkdtemp, readdir, readFile, rename, rm, stat, symlink, writeFile } from "node:fs/promises";
import { createWriteStream } from "node:fs";
import { createServer } from "node:net";
import { tmpdir } from "node:os";
import { join, resolve } from "node:path";
import { createInterface } from "node:readline";
import { setTimeout as delay } from "node:timers/promises";
import { promisify } from "node:util";
import { chromium, expect } from "../apps/web/node_modules/@playwright/test/index.mjs";

import { groupedFile, groupedSource, verifyDesktopGroupedEditing } from "./simple-native-grouped-editing.mjs";

const hostOnly = process.argv.includes("--host-only");
const nativeEditor = !hostOnly && process.env.HICKORY_RUST_EDITOR === "1";
const nativeRoom = process.argv.includes("--native-room-only");
const nativeRich = process.argv.includes("--native-rich-only");
const nativeLines = process.argv.includes("--native-lines-only");
const nativeSelection = process.argv.includes("--native-selection-only");
const nativeComments = process.argv.includes("--native-comments-only");
const nativeGrouped = process.argv.includes("--native-grouped-editing-only");
const nativeFences = process.argv.includes("--native-fence-completion-only");
const nativeImports = process.argv.includes("--native-organize-imports-only");
if (nativeImports) assert.ok(nativeEditor && !nativeRoom, "Import replay requires the standalone Rust editor.");
if (nativeFences) assert.ok(nativeEditor && !nativeRoom, "Native fence checks require the standalone Rust editor.");
if (nativeGrouped) assert.ok(nativeEditor && !nativeRoom, "Native grouped editing requires the standalone Rust editor.");
const dotnetProfile = process.argv.includes("--profile-dotnet-only");
const profileOnly = dotnetProfile || process.argv.includes("--profile-only");
if (profileOnly) assert.ok(!hostOnly && !nativeEditor && !nativeRoom, "Use the packaged Qt workspace with its browser editor.");
if (nativeRich) assert.ok(nativeEditor && !nativeRoom, "Native rich checks require the standalone Rust editor.");
if (nativeLines) assert.ok(nativeEditor && !nativeRoom, "Native line checks require the standalone Rust editor.");
if (nativeSelection) assert.ok(nativeEditor && !nativeRoom, "Native selection checks require the standalone Rust editor.");
if (nativeComments) assert.ok(nativeEditor && !nativeRoom, "Native comment checks require the standalone Rust editor.");
if (nativeRoom) assert.ok(nativeEditor && process.env.HICKORY_RUST_ROOM === "1", "Native room checks require both Rust editor and room opt-ins.");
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
const importCase = nativeImports ? JSON.parse((await run("python3", ["-c",
  "import json, runpy; print(json.dumps(runpy.run_path('scripts/test-provider-refactor-host.py')['IMPORT_ORGANIZATION']))",
])).stdout) : null;
const file = nativeGrouped ? groupedFile : nativeImports ? importCase.path : profileOnly ? "Workload.md" : nativeRich ? "rich.md" : nativeLines ? "lines.py" : nativeSelection || nativeComments ? "plain.py" : nativeRoom ? "room.md" : "note + #é.txt";
const source = join(project, file);
const richSource = "Lead $x^2$ stays beside source.\r\n\r\n| City | Count |\r\n| --- | --- |\r\n| Oslo | 3 |\r\n\r\nTail café 🐝\r\n";
const callSource = "note = '🧪'; total = combine(alpha, beta)\r\n";
const literateSelectionSource = '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\r\n# Sample\r\n\r\n' +
  '```python\r\n' + callSource + '```\r\n\r\n<h:file path="sample.py">\r\n    ' + callSource + '</h:file>\r\n</h:doc>\r\n';
const commentSource = "top = 1\r\n    alpha = '🧪'\r\n    beta = 2\r\nbottom = 3";
const commentRegions = '<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\r\n# Note 🧪\r\n\r\n' +
  '```python\r\n    alpha = 1\r\n    beta = 2\r\n```\r\n\r\n<h:file path="main.cpp">\r\n' +
  '    int main() {\r\n        return 0;\r\n    }\r\n</h:file>\r\n</h:doc>\r\n';
const profileSource = [
  "# Workload", '<hick:file path="app.py">', "def hot():", "    return 1",
  "for _ in range(3):", "    hot()", "</hick:file>", "",
].join("\n");
const managedSource = [
  "using System;",
  "class App {",
  "    [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.NoInlining)]",
  "    static double Hot(int n) { double total = 0; for (int i = 0; i < n; i++) total += Math.Sqrt(i); return total; }",
  "    static void Main(string[] args) {",
  '        if (args.Length != 1 || args[0] != "heavy {run}") Environment.Exit(42);',
  "        var time = System.Diagnostics.Stopwatch.StartNew();",
  "        double total = 0; while (time.ElapsedMilliseconds < 700) total += Hot(10000);",
  "        Console.WriteLine(total);",
  "    }",
  "}", "",
].join("\n");
const managedDocument = '# Workload\n<hick:file path="Program.cs">\n' + managedSource + "</hick:file>\n";
if (dotnetProfile) {
  await writeFile(join(project, "Program.cs"), managedSource);
  await writeFile(join(project, "App.csproj"),
    '<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Exe</OutputType>' +
    '<TargetFramework>net10.0</TargetFramework></PropertyGroup></Project>');
}
const fixture = nativeGrouped ? Buffer.from(groupedSource)
  : nativeImports ? Buffer.from(importCase.source + "// viewport padding\n".repeat(100))
  : profileOnly ? Buffer.from(dotnetProfile ? managedDocument : profileSource) : nativeRich ? Buffer.from(richSource)
  : nativeLines ? Buffer.from("top = 1\r\nfirst = '🙂'\r\nsecond = 3\r\nbottom = 4")
  : nativeSelection ? Buffer.from(callSource)
  : nativeComments ? Buffer.from(commentSource)
  : nativeFences ? Buffer.from("Start here.\n")
  : nativeRoom ? Buffer.from('<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n# Room\n\ncafé 😀\n</h:doc>\n') : nativeEditor
  ? Buffer.from("first line\r\n" + (await readFile("examples/projects/blazor-todos/README.md", "utf8") + "\r\n").repeat(128))
  : Buffer.from("first line\n");
await writeFile(source, fixture);
let importCompiler;
if (nativeImports) {
  const tools = resolve(process.env.HICKORY_REFACTOR_TOOLS ?? "target/refactor-provider/node_modules");
  for (const [name, version] of [["typescript-language-server", "6.1.0"], ["typescript", "6.0.3"]]) {
    assert.equal(JSON.parse(await readFile(join(tools, name, "package.json"), "utf8")).version, version);
  }
  importCompiler = join(tools, "typescript/lib/tsc.js");
  await writeFile(join(project, "library.ts"), "export const unused = 99;\nexport const useful = 41;\nexport const zebra = 42;\n");
  await writeFile(join(project, "tsconfig.json"), '{"compilerOptions":{"strict":true,"target":"ES2022"}}');
  await mkdir(join(project, "node_modules"));
  await symlink(join(tools, "typescript"), join(project, "node_modules/typescript"), "dir");
  await writeFile(join(project, ".hick-lsp.json"), JSON.stringify({
    servers: { typescript: { command: [process.execPath, join(tools, "typescript-language-server/lib/cli.mjs"), "--stdio"] } },
  }));
}
const fencedFiles = [];
if (nativeFences) {
  const provider = process.env.HICKORY_SIMPLE_TEST_PYTHON_PROVIDER;
  assert.ok(provider, "Set HICKORY_SIMPLE_TEST_PYTHON_PROVIDER to the basedpyright entry point.");
  await access(provider);
  await writeFile(join(project, ".hick-lsp.json"), JSON.stringify({
    servers: { python: { command: [process.execPath, resolve(provider), "--stdio"] } },
  }));
  for (const kind of ["ordinary", "runnable"]) {
    const header = kind === "runnable" ? 'python exec="true" id="book"' : "python";
    const path = kind + ".md";
    const text = [
      "# Notebook 🐝", "", "```" + header, "class Book:",
      "    priceCents: int = 799", "    def checkout(self, amount: int, currency: str) -> str:",
      "        return currency", "book = Book()", "book.priceCents", "```", "",
      "```python", "neighbor = 1", "```", "",
    ].join("\r\n");
    fencedFiles.push({ path, text, kind });
    await writeFile(join(project, path), text);
  }
}
const groupedPath = join(project, groupedFile);
if (nativeEditor && !nativeGrouped) await writeFile(groupedPath, groupedSource);
if (nativeSelection) await writeFile(join(project, "literate.md"), literateSelectionSource);
if (nativeComments) await writeFile(join(project, "regions.md"), commentRegions);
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
if (nativeRich) settings.QT_LINUX_ACCESSIBILITY_ALWAYS_ON = "1";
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

// Read accepted native transactions and native view signals independently of
// the WebView's success notice. Padding makes a scroll reset observable.
async function verifyNativeOrganizeImports(page) {
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  await expect(pane).toBeVisible();
  await page.evaluate(async () => {
    const bridge = await window.hickoryQtSource;
    const trace = window.nativeImports = { views: [], typing: [], batches: [], reviews: [] };
    bridge.sourceViewChanged.connect((id, revision, view) => trace.views.push({ id, revision, ...view }));
    bridge.sourceEdited.connect((id, revision, from, to, insert) => trace.typing.push({ id, revision, from, to, insert }));
    bridge.sourceBatchEdited.connect((id, revision, edits) => trace.batches.push({ id, revision, edits }));
    const apply = bridge.applyReviewedDraft.bind(bridge);
    bridge.applyReviewedDraft = (id, revision, anchor, caret, payload, done) =>
      apply(id, revision, anchor, caret, payload, accepted => {
        trace.reviews.push({ id, revision, anchor, caret, accepted });
        done(accepted);
      });
  });
  const bounds = await pane.boundingBox(), original = await pane.elementHandle();
  const xdo = (...args) => run("xdotool", args, { timeout: 5000 });
  const handle = (await xdo("search", "--onlyvisible", "--all", "--pid", String(app.pid),
    "--name", "^Hickory Docs")).stdout.trim().split("\n")[0];
  await xdo("windowfocus", "--sync", handle, "mousemove", "--window", handle,
    String(Math.round(bounds.x + 40)), String(Math.round(bounds.y + 14)), "click", "1");
  const trace = () => page.evaluate(() => window.nativeImports);
  const { id } = await until(async () => (await trace()).views.at(-1), "native TypeScript view");
  const viewAt = (revision, anchor, caret) => until(async () => {
    const view = (await trace()).views.at(-1);
    return view?.id === id && view.revision === revision && view.anchor === anchor && view.caret === caret && view;
  }, `native import selection at revision ${revision}: ${anchor}, ${caret}`);
  async function reveal(revision, anchor, caret) {
    assert.ok(await page.evaluate(async args => new Promise(async done =>
      (await window.hickoryQtSource).revealPane(...args, done)), [id, revision, anchor, caret, ""]));
    return viewAt(revision, anchor, caret);
  }
  const saved = fixture.toString(), suffix = "// retained dirty";
  const draft = saved + suffix;
  const changed = draft.replace("import { zebra, unused, useful }", importCase.expected);
  const anchor = saved.indexOf(importCase.selection), caret = anchor + importCase.selection.length;
  function applyEdits(text, edits) {
    return edits.slice().reverse().reduce((result, { from, to, insert }) =>
      result.slice(0, from) + insert + result.slice(to), text);
  }
  async function typeAtEnd(revision, text, addition) {
    await reveal(revision, text.length, text.length);
    await xdo("type", "--clearmodifiers", addition);
    const after = revision + addition.length;
    await viewAt(after, text.length + addition.length, text.length + addition.length);
    const edits = (await trace()).typing.filter(edit => edit.id === id && edit.revision >= revision);
    assert.equal(edits.length, addition.length);
    assert.equal(edits.reduce((result, edit) => applyEdits(result, [edit]), text), text + addition);
    return after;
  }
  const revision = await typeAtEnd(0, saved, suffix);
  await reveal(revision, anchor, caret);
  await page.evaluate(async ({ id, revision }) =>
    (await window.hickoryQtSource).scrollMinimap(id, revision, 1, false), { id, revision });
  const initial = await until(async () => {
    const view = (await trace()).views.at(-1);
    return view?.id === id && view.revision === revision && view.top === 1 && view;
  }, "nonzero native viewport");
  assert.deepEqual([initial.anchor, initial.caret], [anchor, caret]);
  const panel = page.getByRole("dialog", { name: "Workspace change preview", exact: true });
  const button = name => panel.getByRole("button", { name, exact: true });
  const close = () => button("Close change preview").click();
  async function prepare() {
    await menu(page, "Edit", importCase.menu);
    await until(async () => {
      await button(importCase.prepare).click();
      const notice = await until(async () => {
        if (await button(importCase.title).isVisible()) return "ready";
        const status = await panel.getByRole("status").textContent();
        return !status?.startsWith("Preparing") && status;
      }, "a TypeScript provider response");
      if (notice.includes("with a connected language provider")) return false;
      assert.equal(notice, "ready");
      return true;
    }, "a connected TypeScript provider");
    await button(importCase.title).click();
    await expect(button("Apply to source drafts")).toBeVisible();
    await expect(panel.getByLabel("Preview source file").locator("option:checked")).toHaveText(file);
    const preview = [draft, changed].map(text => text.split("\n").slice(0, 100).join("\n"));
    assert.deepEqual(await panel.locator("pre").allTextContents(), preview);
  }
  async function retained(at, expectedView = initial) {
    const view = await viewAt(at, expectedView.anchor, expectedView.caret);
    for (const key of ["top", "origin", "horizontal", "column", "firstVisible", "lastVisible"]) {
      assert.equal(view[key], expectedView[key], `retained native ${key} at revision ${at}`);
    }
    assert.ok(await pane.evaluate((element, original) => element === original, original));
    assert.deepEqual(await pane.boundingBox(), bounds);
    assert.deepEqual(await readFile(source), fixture);
    return view;
  }
  await prepare();
  await retained(revision);
  assert.equal((await trace()).reviews.length, 0);
  await button("Apply to source drafts").click();
  await expect(panel).toContainText("Applied 1 source drafts");
  await close();
  await retained(revision + 1);

  // Each native edit batch must transform exactly the preceding draft. Undo and
  // Redo use the workspace menu, including the same native revision checks.
  for (const [index, command] of ["Undo", "Redo", "Undo"].entries()) {
    await menu(page, "Edit", `${command} workspace change`);
    await expect(panel).toContainText(`Workspace ${command.toLowerCase()} applied to 1 drafts`);
    await close();
    await retained(revision + index + 2);
  }
  const { reviews, batches } = await trace();
  assert.equal(reviews.length, 4);
  assert.equal(batches.length, reviews.length);
  let current = draft;
  for (const [index, review] of reviews.entries()) {
    assert.ok(review.accepted);
    assert.deepEqual([review.id, review.revision, review.anchor, review.caret], [id, revision + index, anchor, caret]);
    const batch = batches[index];
    assert.deepEqual([batch.id, batch.revision], [id, review.revision]);
    current = applyEdits(current, batch.edits.map(({ start, end, text }) => ({ from: start, to: end, insert: text })));
    assert.equal(current, index % 2 === 0 ? changed : draft);
  }

  await prepare();
  const latest = await typeAtEnd(revision + reviews.length, draft, "!");
  const newer = await viewAt(latest, draft.length + 1, draft.length + 1);
  await button("Apply to source drafts").click();
  await expect(panel).toContainText("changed. Prepare the proposal again");
  await close();
  await retained(latest, newer);
  assert.equal((await trace()).reviews.length, reviews.length);
  assert.equal((await trace()).batches.length, batches.length);

  const compiled = join(project, "reviewed.ts");
  await writeFile(compiled, changed);
  await run(process.execPath, [importCompiler, "--noEmit", "--strict", "--target", "ES2022",
    "--module", "ESNext", "--moduleResolution", "bundler", "--ignoreConfig", compiled], { timeout: 30000 });
  const receipt = { saved, draft, changed, refused: draft + "!", selection: [anchor, caret],
    viewport: initial, revisions: reviews.map(review => review.revision), latest };
  if (artifacts) await writeFile(join(artifacts, "organize-imports.json"), JSON.stringify(receipt, null, 2));
  console.log("KDE native Organize imports passed review, Apply, workspace Undo/Redo, stale refusal, and strict TypeScript compilation.",
    JSON.stringify({ selection: receipt.selection, viewport: initial, latest }));
}

async function verifyKdeGroupedEditing(page) {
  const xdotool = args => run("xdotool", args, { timeout: 3000 });
  const handle = (await xdotool(["search", "--onlyvisible", "--all", "--pid", String(app.pid),
    "--name", "^Hickory Docs"])).stdout.trim().split("\n")[0];
  const keys = { undo: "ctrl+z", redo: "ctrl+shift+z", escape: "Escape" };
  const result = await verifyDesktopGroupedEditing({
    page, source: groupedPath, bridgeName: "hickoryQtSource",
    focus: bounds => xdotool(["windowfocus", "--sync", handle, "mousemove", "--window", handle,
      String(Math.round(bounds.x + 20)), String(Math.round(bounds.y + 10)), "click", "1"]),
    key: action => xdotool(["key", "--clearmodifiers", keys[action] ?? action]),
  });
  if (artifacts) await writeFile(join(artifacts, "grouped-editing.json"), JSON.stringify(result, null, 2));
  console.log("KDE grouped-editing receipt", JSON.stringify(result));
}

async function verifyNativeLines(page, xdotool = args => run("xdotool", args, { timeout: 3000 }), pid = app.pid) {
  await page.evaluate(async () => {
    const bridge = await window.hickoryQtSource;
    const trace = window.nativeLines = { views: [], edits: [], replies: [] };
    bridge.sourceViewChanged.connect((id, rev, view) => trace.views.push({ id, rev, ...view }));
    bridge.sourceEdited.connect((id, rev, start, end, text) => trace.edits.push({ id, rev, edits: [{ start, end, text }] }));
    bridge.sourceBatchEdited.connect((id, rev, edits) => trace.edits.push({ id, rev, edits }));
    const apply = bridge.applyReviewedDraft.bind(bridge);
    bridge.applyReviewedDraft = (id, rev, anchor, caret, payload, done) => {
      const send = () => apply(id, rev, anchor, caret, payload, accepted => {
        trace.replies.push({ rev, anchor, caret, accepted });
        done(accepted);
      });
      if (trace.hold) window.releaseNativeLine = send;
      else send();
    };
  });
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  await expect(pane).toBeVisible();
  const bounds = await pane.boundingBox();
  assert.ok(bounds);
  const window = (await xdotool(["search", "--onlyvisible", "--all", "--pid", String(pid), "--name", "^Hickory Docs"])).stdout.trim().split("\n")[0];
  await xdotool(["windowfocus", "--sync", window]);
  await page.getByRole("tab", { name: "Files", exact: true }).focus();
  await xdotool(["mousemove", "--window", window, String(Math.round(bounds.x + 22)),
    String(Math.round(bounds.y + 10)), "click", "1"]);
  const trace = () => page.evaluate(() => window.nativeLines);
  const keys = key => xdotool(["key", "--clearmodifiers", key]);
  const { id } = await until(async () => (await trace()).views.at(-1), "the native line fixture selection");
  const select = (rev, anchor, caret) => until(async () => (await trace()).views.find(view =>
    view.id === id && view.rev === rev && view.anchor === anchor && view.caret === caret), `selection at revision ${rev}`);
  const original = fixture.toString(), [top, first, second, bottom] = original.split("\r\n");
  const compose = (...lines) => lines.join("\r\n");
  const secondAt = original.indexOf(second), movedAt = top.length + 2, duplicateAt = secondAt + second.length + 2;
  assert.ok(await page.evaluate(async ({ id, anchor, caret }) => new Promise(async resolve =>
    (await window.hickoryQtSource).revealPane(id, 0, anchor, caret, "", resolve)),
    { id, anchor: secondAt + 6, caret: secondAt + 1 }));
  await select(0, secondAt + 6, secondAt + 1);
  const changes = [];
  let text = original;
  async function changed(rev, expected, anchor, caret) {
    const { edits } = await until(async () => (await trace()).edits.find(batch => batch.id === id && batch.rev === rev), `edit at revision ${rev}`);
    for (const edit of edits.slice().reverse()) text = text.slice(0, edit.start) + edit.text + text.slice(edit.end);
    assert.equal(text, expected);
    await select(rev + 1, anchor, caret);
    changes.push({ revision: rev + 1, text, anchor, caret });
  }
  await keys("alt+Up");
  await changed(0, compose(top, second, first, bottom), movedAt + 6, movedAt + 1);
  await keys("alt+Down");
  await changed(1, original, secondAt + 6, secondAt + 1);
  const duplicated = compose(top, first, second, second, bottom);
  await menu(page, "Edit", "Duplicate lines");
  await changed(2, duplicated, duplicateAt + 6, duplicateAt + 1);
  await keys("ctrl+shift+k");
  await changed(3, original, duplicateAt, duplicateAt);
  await keys("ctrl+z");
  await changed(4, duplicated, duplicateAt + 6, duplicateAt + 1);
  await keys("ctrl+shift+z");
  await changed(5, original, duplicateAt, duplicateAt);

  await page.evaluate(() => { window.nativeLines.hold = true; });
  await keys("alt+Up");
  await until(() => page.evaluate(() => !!window.releaseNativeLine), "a held line move");
  await keys("ctrl+Home");
  await select(6, 0, 0);
  await page.evaluate(() => window.releaseNativeLine());
  const reply = await until(async () => (await trace()).replies.find(result => result.rev === 6), "obsolete line move refusal");
  assert.equal(reply.accepted, false);
  assert.equal((await trace()).edits.length, 6);
  assert.deepEqual(await pane.boundingBox(), bounds);
  assert.deepEqual(await readFile(source), fixture);
  if (artifacts) await writeFile(join(artifacts, "line-commands.json"), JSON.stringify({ changes, reply, bounds }, null, 2));
  console.log("Native KDE line moves, Edit menu, exact history and stale selection refusal passed.");
}

async function verifyNativeFenceCompletion(page) {
  await page.evaluate(async () => {
    const bridge = await window.hickoryQtSource;
    const trace = window.nativeFences = { opens: [], views: [], edits: [], packets: [] };
    const open = bridge.openPane.bind(bridge);
    bridge.openPane = (id, text, ...args) => {
      trace.opens.push({ id, text });
      return open(id, text, ...args);
    };
    const present = bridge.presentCaretLanguage.bind(bridge);
    bridge.presentCaretLanguage = (id, revision, sequence, payload) => {
      trace.packets.push({ id, revision, ...JSON.parse(payload) });
      return present(id, revision, sequence, payload);
    };
    bridge.sourceViewChanged.connect((id, revision, view) => trace.views.push({ id, revision, ...view }));
    bridge.sourceFocused.connect(id => { trace.focus = id; });
    bridge.sourceEdited.connect((id, revision, start, end, text) => trace.edits.push({ id, edits: [{ start, end, text }] }));
    bridge.sourceBatchEdited.connect((id, revision, edits) => trace.edits.push({ id, edits }));
  });
  const trace = () => page.evaluate(() => window.nativeFences);
  const xdotool = args => run("xdotool", args, { timeout: 3000 });
  const handle = (await xdotool(["search", "--onlyvisible", "--all", "--pid", String(app.pid),
    "--name", "^Hickory Docs"])).stdout.trim().split("\n")[0];
  await xdotool(["windowfocus", "--sync", handle]);
  const key = (...keys) => xdotool(["key", "--clearmodifiers", ...keys]);
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  const tree = page.locator('[aria-label="Files"]');
  const receipts = [];
  const label = "priceCents", typedPrefix = "pC";
  for (const { path, kind, text } of fencedFiles) {
    await tree.getByTitle(path, { exact: true }).click();
    await expect(pane).toBeVisible();
    const bounds = await pane.boundingBox();
    const opened = await until(async () => {
      const reading = await trace();
      const id = reading.opens.findLast(row => row.text === text)?.id;
      return reading.views.findLast(row => row.id === id);
    }, path + " mounted native viewport");
    const { id, revision } = opened;
    const anchor = text.lastIndexOf(label), end = anchor + label.length;
    const beforeDot = text.slice(0, anchor - 1), suffix = text.slice(end);
    assert.ok(await page.evaluate(async ({ id, revision, from, end }) => new Promise(async resolve =>
      (await window.hickoryQtSource).revealPane(id, revision, from, end, "", resolve)),
    { id, revision, from: anchor - 1, end }));
    const state = async () => {
      const reading = await trace();
      const view = reading.views.findLast(row => row.id === id);
      let draft = text;
      for (const batch of reading.edits.filter(row => row.id === id)) {
        for (const edit of [...batch.edits].reverse()) {
          draft = draft.slice(0, edit.start) + edit.text + draft.slice(edit.end);
        }
      }
      return { draft, selection: [view.anchor, view.caret], focus: reading.focus };
    };
    const check = (draft, from, to = from) => expect.poll(state).toEqual({ draft, selection: [from, to], focus: id });
    const packet = async predicate => {
      const reading = await trace();
      const view = reading.views.findLast(row => row.id === id);
      return reading.packets.findLast(row => row.id === id && row.revision === view.revision && predicate(row));
    };
    await check(text, anchor - 1, end);
    await key("BackSpace");
    await check(beforeDot + suffix, anchor - 1);
    await key("period");
    await check(beforeDot + "." + suffix, anchor);
    await until(() => packet(row => row.rows?.some(item => item.label === label)), path + " period offer");
    await key("p", "shift+c");
    const typed = beforeDot + "." + typedPrefix + suffix;
    const prefixCaret = anchor + typedPrefix.length;
    await check(typed, prefixCaret);
    const offer = await until(() => packet(row => row.rows?.some(item => item.label === label)), path + " prefix offer");
    const index = offer.rows.findIndex(item => item.label === label);
    if (index) await key(...Array(index).fill("Down"));
    await key("Tab");
    await check(text, end);
    await key("ctrl+z");
    await check(typed, prefixCaret);
    await key("ctrl+shift+z");
    await check(text, end);
    await key(...Array(label.length).fill("BackSpace"), "c", "h", "e", "c", "k", "o", "u", "t", "parenleft");
    const opening = beforeDot + ".checkout(";
    const closer = await until(async () => {
      const { draft } = await state();
      if (draft === opening + suffix) return { text: "" };
      if (draft === opening + ")" + suffix) return { text: ")" };
    }, path + " call opener");
    const signatures = [];
    async function argument(typed, active) {
      const caret = opening.length + typed.length;
      await check(opening + typed + closer.text + suffix, caret);
      await until(() => packet(row => row.hint?.active && row.hint.label.slice(...row.hint.active) === active),
        path + " active argument " + active);
      signatures.push({ caret, active });
    }
    await argument("", "amount: int");
    await key("1", "comma", "space");
    await argument("1, ", "currency: str");
    await key(...(closer.text ? ["Delete"] : []), ...Array("checkout(1, ".length).fill("BackSpace"),
      "p", "r", "i", "c", "e", "shift+c", "e", "n", "t", "s");
    await check(text, end);
    assert.deepEqual(await pane.boundingBox(), bounds);
    const last = (await trace()).views.findLast(row => row.id === id);
    assert.equal(last.firstVisible, opened.firstVisible);
    assert.equal(last.horizontal, opened.horizontal);
    assert.ok((await readFile(join(project, path))).equals(Buffer.from(text)));
    receipts.push({ kind, path, accepted: end, undone: prefixCaret, signatures, bounds });
  }
  assert.ok(!(await readdir(project)).some(path => path.endsWith(".py")));
  if (artifacts) await writeFile(join(artifacts, "fence-completion.json"), JSON.stringify(receipts, null, 2));
  console.log("KDE native fence completion receipt", JSON.stringify(receipts));
}

async function verifyNativeSelection(page, xdotool = args => run("xdotool", args, { timeout: 3000 }), pid = app.pid) {
  await page.evaluate(async () => {
    const bridge = await window.hickoryQtSource;
    const trace = window.syntaxSelections = { views: [], replies: [], edits: 0, reads: [], hold: false };
    const fetch = window.fetch;
    window.restoreSelectionFetch = () => { window.fetch = fetch; };
    window.fetch = async (url, init) => {
      const response = await fetch(url, init);
      if (typeof url === "string" && new URL(url, location.href).pathname === "/api/structure/selection") {
        trace.reads.push({ input: JSON.parse(init.body), result: await response.clone().json() });
        if (trace.hold) await new Promise(resolve => { window.releaseSyntaxSelection = resolve; });
      }
      return response;
    };
    bridge.sourceViewChanged.connect((id, revision, view) => trace.views.push({ id, revision, ...view }));
    bridge.sourceEdited.connect(() => trace.edits++);
    bridge.sourceBatchEdited.connect(() => trace.edits++);
    const apply = bridge.applySelectionCommand.bind(bridge);
    bridge.applySelectionCommand = (id, revision, ticket, anchor, caret, done) =>
      apply(id, revision, ticket, anchor, caret, epoch => {
        trace.replies.push({ id, revision, anchor, caret, epoch });
        done(epoch);
      });
  });
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  const window = (await xdotool(["search", "--onlyvisible", "--all", "--pid", String(pid), "--name", "^Hickory Docs"])).stdout.trim().split("\n")[0];
  await xdotool(["windowfocus", "--sync", window]);
  const key = value => xdotool(["key", "--clearmodifiers", value]);
  const trace = () => page.evaluate(() => window.syntaxSelections);
  const positions = [];
  let id, bounds;
  async function open(path) {
    const previous = id;
    await page.locator("[aria-label=Files]").getByTitle(path, { exact: true }).click();
    await expect(pane).toBeVisible();
    bounds = await pane.boundingBox();
    assert.ok(bounds);
    await xdotool(["mousemove", "--window", window, String(Math.round(bounds.x + 30)), String(Math.round(bounds.y + 12)), "click", "1"]);
    id = (await until(async () => (await trace()).views.findLast(view => view.id !== previous), `the native ${path} pane`)).id;
  }
  async function reveal(anchor, caret) {
    assert.ok(await page.evaluate(async ({ id, anchor, caret }) => new Promise(async resolve =>
      (await window.hickoryQtSource).revealPane(id, 0, anchor, caret, "", resolve)), { id, anchor, caret }));
    await until(async () => {
      const current = (await trace()).views.at(-1);
      return current?.id === id && current.anchor === anchor && current.caret === caret;
    }, "the exact requested selection");
  }
  async function checkSelection(anchor, caret, count) {
    await until(async () => {
      const { views, replies } = await trace();
      return replies.length === count && replies.at(-1).epoch >= 0 && views.at(-1)?.id === id &&
        views.at(-1).anchor === anchor && views.at(-1).caret === caret;
    }, `native selection ${anchor}, ${caret}`);
    assert.deepEqual(await pane.boundingBox(), bounds);
  }
  try {
    for (const [path, text] of [["plain.py", callSource], ["literate.md", literateSelectionSource]]) {
      await open(path);
      for (const match of text.matchAll(/alpha/g)) {
        const start = match.index, end = start + match[0].length;
        const count = (await trace()).replies.length;
        await reveal(end, start);
        await key("ctrl+i");
        await checkSelection(end + 7, start - 1, count + 1);
        assert.deepEqual((await trace()).reads.at(-1), { input: { path, source: text, from: start, to: end }, result: { range: { from: start - 1, to: end + 7 } } });
        await menu(page, "Edit", "Shrink selection");
        await checkSelection(end, start, count + 2);
        positions.push({ path, original: [end, start], expanded: [end + 7, start - 1] });
      }
      assert.equal(await readFile(join(project, path), "utf8"), text);
    }
    const { original: [anchor, caret] } = positions.at(-1);
    const count = (await trace()).replies.length;
    await page.evaluate(() => { window.syntaxSelections.hold = true; });
    await key("ctrl+i");
    await until(() => page.evaluate(() => !!window.releaseSyntaxSelection), "the held real syntax reply");
    await key("ctrl+Home");
    await until(async () => {
      const current = (await trace()).views.at(-1);
      return current?.id === id && current.anchor === 0 && current.caret === 0;
    }, "the native caret at document start");
    await reveal(anchor, caret);
    await page.evaluate(() => window.releaseSyntaxSelection());
    const refused = await until(async () => (await trace()).replies[count], "the retired selection ticket");
    assert.equal(refused.epoch, -1);
    const final = await trace(), current = final.views.at(-1);
    assert.deepEqual([current.id, current.revision, current.anchor, current.caret], [id, 0, anchor, caret]);
    assert.equal(final.edits, 0);
    assert.deepEqual(await pane.boundingBox(), bounds);
    if (artifacts) await writeFile(join(artifacts, "selection-commands.json"), JSON.stringify({ positions, refused, bounds }, null, 2));
    console.log("Native KDE syntax expansion, shrink and return-to-selection refusal passed.");
  } finally {
    await page.evaluate(() => { window.releaseSyntaxSelection?.(); window.restoreSelectionFetch(); });
  }
}

async function verifyNativeComments(page, xdotool = args => run("xdotool", args, { timeout: 3000 }), pid = app.pid) {
  await page.evaluate(async () => {
    const bridge = await window.hickoryQtSource;
    const trace = window.nativeComments = { views: [], requests: [], proposals: [], changes: [], replies: [], hold: false };
    bridge.sourceViewChanged.connect((id, revision, view) => trace.views.push({ id, revision, ...view }));
    bridge.sourceCommandRequested.connect((id, revision, anchor, caret, command) => trace.requests.push({ id, revision, anchor, caret, command }));
    bridge.sourceBatchEdited.connect((id, revision, edits) => trace.changes.push({ id, revision, edits }));
    bridge.sourceEdited.connect((id, revision, start, end, text) => trace.changes.push({ id, revision, edits: [{ start, end, text }] }));
    const apply = bridge.applyReviewedDraft.bind(bridge);
    bridge.applyReviewedDraft = (id, revision, anchor, caret, payload, done) => {
      trace.proposals.push({ id, revision });
      const send = () => apply(id, revision, anchor, caret, payload, accepted => {
        trace.replies.push({ id, revision, accepted });
        done(accepted);
      });
      if (trace.hold) window.releaseNativeComment = send;
      else send();
    };
  });
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  const window = (await xdotool(["search", "--onlyvisible", "--all", "--pid", String(pid), "--name", "^Hickory Docs"])).stdout.trim().split("\n")[0];
  await xdotool(["windowfocus", "--sync", window]);
  const key = value => xdotool(["key", "--clearmodifiers", value]);
  const trace = () => page.evaluate(() => window.nativeComments);
  let id, text, bounds;
  const changes = [];
  async function open(path, original) {
    const previous = id;
    await page.locator("[aria-label=Files]").getByTitle(path, { exact: true }).click();
    await expect(pane).toBeVisible();
    bounds = await pane.boundingBox();
    assert.ok(bounds);
    await xdotool(["mousemove", "--window", window, String(Math.round(bounds.x + 38)), String(Math.round(bounds.y + 11)), "click", "1"]);
    id = (await until(async () => (await trace()).views.findLast(view => view.id !== previous), `native ${path}`)).id;
    text = original;
  }
  const selection = (revision, anchor, caret) => until(async () => {
    const view = (await trace()).views.at(-1);
    return view?.id === id && view.revision === revision && view.anchor === anchor && view.caret === caret && view;
  }, `comment selection at ${revision}: ${anchor}, ${caret}`);
  async function reveal(revision, anchor, caret) {
    assert.ok(await page.evaluate(async ({ id, revision, anchor, caret }) => new Promise(async resolve =>
      (await window.hickoryQtSource).revealPane(id, revision, anchor, caret, "", resolve)), { id, revision, anchor, caret }));
    await selection(revision, anchor, caret);
  }
  async function changed(revision, expected, anchor, caret) {
    const batch = await until(async () => (await trace()).changes.find(change => change.id === id && change.revision === revision),
      `comment batch at revision ${revision}`);
    for (const edit of batch.edits.slice().reverse()) text = text.slice(0, edit.start) + edit.text + text.slice(edit.end);
    assert.equal(text, expected);
    const view = await selection(revision + 1, anchor, caret);
    changes.push({ text, anchor: view.anchor, caret: view.caret, count: batch.edits.length });
    assert.deepEqual(await pane.boundingBox(), bounds);
  }
  await open("plain.py", commentSource);
  const alpha = text.indexOf("alpha") + 1, beta = text.indexOf("beta") + 3;
  const commented = text.replace("alpha", "# alpha").replace("beta", "# beta");
  await reveal(0, beta, alpha);
  await key("ctrl+slash");
  await changed(0, commented, beta + 4, alpha + 2);
  await key("ctrl+slash");
  await changed(1, commentSource, beta, alpha);
  await key("ctrl+z");
  await changed(2, commented, beta + 4, alpha + 2);
  await key("ctrl+shift+z");
  await changed(3, commentSource, beta, alpha);

  await open("regions.md", commentRegions);
  const left = text.indexOf("alpha") + 1, right = text.indexOf("beta") + 3;
  const keyword = text.indexOf("return") + 1;
  await reveal(0, right, left);
  await key("ctrl+slash");
  await changed(0, commentRegions.replace("alpha", "# alpha").replace("beta", "# beta"), right + 4, left + 2);
  await key("ctrl+slash");
  await changed(1, commentRegions, right, left);
  await reveal(2, keyword, left);
  await key("ctrl+slash");
  await until(async () => (await trace()).requests.find(request => request.id === id && request.revision === 2 &&
    request.anchor === keyword && request.caret === left && request.command === "toggleLineComment"), "a comment request spanning both languages");
  assert.equal((await trace()).proposals.filter(proposal => proposal.id === id && proposal.revision === 2).length, 0);

  await reveal(2, keyword + 3, keyword);
  await key("ctrl+slash");
  await changed(2, commentRegions.replace("return", "// return"), keyword + 6, keyword + 3);
  await page.evaluate(() => { window.nativeComments.hold = true; });
  await key("ctrl+slash");
  await until(() => page.evaluate(() => !!window.releaseNativeComment), "the held comment batch");
  await key("ctrl+Home");
  await selection(3, 0, 0);
  await reveal(3, keyword + 6, keyword + 3);
  await page.evaluate(() => window.releaseNativeComment());
  const refused = await until(async () => (await trace()).replies.find(reply => reply.id === id && reply.revision === 3), "obsolete native comment refusal");
  assert.equal(refused.accepted, false);
  assert.equal((await trace()).changes.length, changes.length);
  assert.equal(await readFile(join(project, "plain.py"), "utf8"), commentSource);
  assert.equal(await readFile(join(project, "regions.md"), "utf8"), commentRegions);
  if (artifacts) await writeFile(join(artifacts, "comment-commands.json"), JSON.stringify({ changes, refused, bounds }, null, 2));
  console.log("Native KDE comments, CRLF history, region boundaries and obsolete selection refusal passed.");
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

async function verifyNativeRich(page) {
  const pane = page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") });
  await expect(pane).toBeVisible({ timeout: 25000 });
  const readTree = async () => JSON.parse((await run("/usr/bin/python3", ["-c", `
import gi,json,sys

gi.require_version('Atspi','2.0')
from gi.repository import Atspi
out=[]
def visit(node,depth=0):
 if depth>20 or len(out)>1200:return
 try:
  role=node.get_role_name();name=node.get_name()
  item=dict(role=role,name=name)
  component=node.get_component_iface()
  if component:
   r=component.get_extents(Atspi.CoordType.SCREEN)
   item.update(x=r.x,y=r.y,width=r.width,height=r.height)
  try:
   text=node.get_text_iface()
   if text:item['text']=Atspi.Text.get_text(text,0,min(512,Atspi.Text.get_character_count(text)))
  except Exception as error:item['textError']=str(error)
  out.append(item)
 except Exception:pass
 try:
  for i in range(node.get_child_count()):visit(node.get_child_at_index(i),depth+1)
 except Exception:pass
root=Atspi.get_desktop(0)
for i in range(root.get_child_count()):
 child=root.get_child_at_index(i)
 if child.get_process_id()==int(sys.argv[1]):visit(child)
print(json.dumps(out))
`, String(app.pid)], { timeout: 15000 })).stdout);
  const tree = await until(async () => {
    const nodes = await readTree();
    return nodes.some(node => node.role === "table cell" && node.name === "3") ? nodes : null;
  }, "the native accessible table");
  if (artifacts) await writeFile(join(artifacts, "native-tree.json"), JSON.stringify(tree, null, 2));
  assert.ok(tree.some(node => node.role === "text" && node.text?.startsWith("Lead $x^2$")),
    "AT-SPI did not expose the actual native source text.");
  const xdotool = args => run("xdotool", args, { timeout: 3000 });
  const window = await until(async () => (await xdotool(["search", "--onlyvisible", "--all", "--pid", String(app.pid),
    "--name", "^Hickory Docs"]).catch(() => null))?.stdout.trim().split("\n")[0], "the rich KDE window");
  const capture = async name => {
    if (!artifacts) return;
    const geometry = (await xdotool(["getwindowgeometry", "--shell", window])).stdout;
    const values = Object.fromEntries(geometry.trim().split("\n").map(line => line.split("=")));
    await run("python3", ["-c", "from PIL import ImageGrab; import sys,os; x,y,w,h=map(int,sys.argv[2:]); ImageGrab.grab(bbox=(x,y,x+w,y+h),xdisplay=os.environ['DISPLAY']).save(sys.argv[1])",
      join(artifacts, name + ".png"), values.X, values.Y, values.WIDTH, values.HEIGHT]);
  };
  const equation = await until(async () => {
    for (const child of browser.contexts().flatMap(context => context.pages()).filter(child => child !== page)) {
      const result = await child.evaluate(() => ({ url: location.href,
        formula: document.querySelector('.katex-mathml annotation')?.textContent,
        superscript: !!document.querySelector('.katex-html .msupsub'),
        fonts: Array.from(document.fonts).some(font => font.family.includes('KaTeX_') && font.status === 'loaded'),
      })).catch(() => null);
      if (result?.formula === "x^2" && result.superscript && result.fonts) return result;
    }
    return null;
  }, "local KaTeX in the embedded native equation page");
  await capture("native-rich-opening");
  const cell = tree.find(node => node.role === "table cell" && node.name === "3");
  const table = tree.find(node => node.role === "table");
  assert.ok(table && cell.y >= table.y && cell.y + cell.height <= table.y + table.height,
    "The accessible native table cell extended below its allocated source block.");
  await xdotool(["windowfocus", "--sync", window, "mousemove", String(Math.round(cell.x + cell.width / 2)),
    String(Math.round(cell.y + cell.height / 2)), "click", "--repeat", "2", "--delay", "100", "1"]);
  await xdotool(["key", "--clearmodifiers", "ctrl+a"]);
  await xdotool(["type", "--clearmodifiers", "27"]);
  await xdotool(["key", "--clearmodifiers", "Return"]);
  const editedTree = await until(async () => {
    const nodes = await readTree();
    return nodes.some(node => node.role === "table cell" && node.name === "27") ? nodes : null;
  }, "the edited native cell");
  assert.ok((await readFile(source)).equals(fixture), "Table editing saved without an explicit request.");
  const rectangle = await pane.boundingBox();
  await xdotool(["mousemove", "--window", window, String(Math.round(rectangle.x + 20)),
    String(Math.round(rectangle.y + 10)), "click", "1"]);
  const keys = (...sequence) => xdotool(["key", "--clearmodifiers", ...sequence]);
  const save = async expected => {
    await keys("ctrl+s");
    await until(async () => (await readFile(source, "utf8")) === expected, "exact saved rich source");
    await expect(page.locator('[aria-label="Document status"] [title="Saved"]')).toBeVisible();
  };
  await save(richSource.replace("| Oslo | 3 |", "| Oslo | 27 |"));
  await capture("native-rich-edited");
  await keys("ctrl+z");
  await save(richSource);
  await keys("ctrl+Home", "x");
  await save("x" + richSource);
  await keys("ctrl+z");
  await save(richSource);
  await capture("native-rich-restored");
  if (artifacts) {
    await writeFile(join(artifacts, "native-edited-tree.json"), JSON.stringify(editedTree, null, 2));
    await writeFile(join(artifacts, "result.json"), JSON.stringify({ binary, pid: app.pid, equation,
      accessibleSource: true, nativeCellEdited: true, exactSaveUndo: true, adjacentTypingUndo: true }, null, 2));
  }
  console.log("KDE exposed native text/table through AT-SPI and saved/undid native rich edits with local KaTeX.");
}

async function verifyNativeRoom(page) {
  const roomSource = fixture.toString("utf8");
  const xdotool = args => run("xdotool", args, { timeout: 3000 });
  const status = page.locator('[aria-label="Document status"]');
  await expect(page.locator(".simple-rust-source-host").filter({ hasNot: page.locator("pre") })).toBeVisible({ timeout: 25000 });
  await expect(status.locator('[title="Live room · saved"]')).toBeVisible({ timeout: 25000 });
  await page.evaluate(async initial => {
    const bridge = await window.hickoryQtSource;
    window.nativeRoomTrace = { source: initial, edits: [], states: [], selections: [] };
    bridge.roomEdited.connect((id, revision, edits) => {
      const trace = window.nativeRoomTrace;
      for (const edit of edits) trace.source = trace.source.slice(0, edit.start) + edit.text + trace.source.slice(edit.end);
      trace.edits.push({ id, revision, edits });
    });
    bridge.roomState.connect((id, state) => window.nativeRoomTrace.states.push({ id, state }));
    bridge.sourceSelectionChanged.connect((id, revision, anchor, caret) => window.nativeRoomTrace.selections.push({ id, revision, anchor, caret }));
  }, roomSource);
  const window = await until(async () => (await xdotool(["search", "--onlyvisible", "--all", "--pid", String(app.pid), "--name", "^Hickory Docs"]).catch(() => null))?.stdout.trim().split("\n")[0], "the KDE room window");
  const focus = async (window, x, y) => xdotool(["windowraise", String(window), "windowfocus", "--sync", String(window), "mousemove", "--window", String(window), String(x), String(y), "click", "1"]);
  const focusApp = async () => {
    const rectangle = await page.locator(".simple-rust-source-host").boundingBox();
    assert.ok(rectangle);
    await focus(window, Math.round(rectangle.x + 20), Math.round(rectangle.y + 10));
  };
  const keys = (...sequence) => xdotool(["key", "--clearmodifiers", ...sequence]);
  const captureRoom = async name => {
    if (!artifacts) return;
    await xdotool(["windowraise", window]);
    const geometry = (await xdotool(["getwindowgeometry", "--shell", window])).stdout;
    const values = Object.fromEntries(geometry.trim().split("\n").map(line => line.split("=")));
    await run("python3", ["-c", "from PIL import ImageGrab; import sys,os; x,y,w,h=map(int,sys.argv[2:]); ImageGrab.grab(bbox=(x,y,x+w,y+h),xdisplay=os.environ['DISPLAY']).save(sys.argv[1])",
      join(artifacts, name + ".png"), values.X, values.Y, values.WIDTH, values.HEIGHT]);
  };
  const listing = await (await fetch(new URL("/api/files", page.url()))).json();
  const document = listing.tree.find(item => item.path === file)?.doc_id;
  assert.ok(document, "The mounted file needs a real room identity.");
  const endpoint = new URL("/api/ws", page.url()); endpoint.protocol = "ws:"; endpoint.searchParams.set("doc", "doc:" + document);
  const peerDirectory = join(temporary, "peer");
  const peerBinary = resolve(process.env.HICKORY_LINUX_TEST_QT_PEER ?? "target/editor-linux/qt-rooms/hick-editor-qt-verify");
  await access(peerBinary);
  const peer = spawn(peerBinary, ["--ime-room-client", "rust", peerDirectory, endpoint.href, "42042"], { env: settings, stdio: ["pipe", "pipe", "pipe"] });
  const peerStopped = once(peer, "exit");
  const peerLog = createWriteStream(join(temporary, "peer.log"));
  peer.stdout.pipe(peerLog, { end: false }); peer.stderr.pipe(peerLog, { end: false });
  let serial = 0;
  const readJson = path => readFile(path, "utf8").then(JSON.parse).catch(() => undefined);
  const command = async action => {
    const next = ++serial;
    await writeFile(join(peerDirectory, "command.tmp"), JSON.stringify({ serial: next, action }));
    await rename(join(peerDirectory, "command.tmp"), join(peerDirectory, "command.json"));
    return until(() => readJson(join(peerDirectory, `state-${next}.json`)), `native peer ${action}`);
  };
  const converged = async expected => {
    await until(async () => (await readFile(source, "utf8")) === expected && await page.evaluate(() => window.nativeRoomTrace.source) === expected && (await command("snapshot")).source === expected, "native room drafts and saved source");
    await expect(status.locator('[title="Live room · saved"]')).toBeVisible({ timeout: 25000 });
  };
  try {
    const ready = await until(() => readJson(join(peerDirectory, "ready.json")), "the independent Qt room client");
    const focusPeer = () => focus(ready.window, 20, 10);
    await converged(roomSource);
    await focusApp(); await keys("ctrl+Home", "A");
    await converged("A" + roomSource);
    await focusPeer(); await keys("ctrl+End", "B");
    await converged("A" + roomSource + "B");
    await focusApp(); await keys("ctrl+z");
    await converged(roomSource + "B");
    await page.locator('[aria-label="Files"] [title="sibling.txt"]').click();
    await expect(page.getByRole("tab", { name: /sibling\.txt/ })).toHaveAttribute("aria-selected", "true");
    await focusPeer(); await keys("ctrl+End", "C");
    await until(async () => await readFile(source, "utf8") === roomSource + "BC", "the hidden-tab peer edit");
    await page.locator('[aria-label="Files"] [title="room.md"]').click();
    await converged(roomSource + "BC");
    await focusApp(); await keys("ctrl+shift+z");
    await converged("A" + roomSource + "BC");
    await captureRoom("room-connected");
    const disconnected = await command("offline");
    assert.equal(disconnected.roomState, 2, "The independent peer must actually be offline.");
    await focusPeer(); await keys("ctrl+End", "D");
    const offlineDraft = await command("snapshot");
    assert.equal(offlineDraft.source, "A" + roomSource + "BCD");
    assert.equal(await readFile(source, "utf8"), "A" + roomSource + "BC", "An offline peer edit reached disk before reconnect.");
    await focusApp(); await keys("ctrl+Home", "E");
    await until(async () => await readFile(source, "utf8") === "EA" + roomSource + "BC", "the connected edit while its peer is offline");
    assert.equal((await command("snapshot")).source, offlineDraft.source, "The offline peer received a connected edit.");
    await command("online");
    await converged("EA" + roomSource + "BCD");
    await focusApp(); await keys("ctrl+z");
    await converged("A" + roomSource + "BCD");
    await keys("ctrl+shift+z");
    await converged("EA" + roomSource + "BCD");
    await captureRoom("room-reconnected");
    const trace = await page.evaluate(() => window.nativeRoomTrace);
    const peerState = await command("snapshot");
    assert.equal(new Set(trace.edits.map(edit => edit.id)).size, 1, "Tab switching replaced the native room pane.");
    assert.deepEqual(trace.edits.map(edit => edit.revision), trace.edits.map((_, index) => index), "Room revisions were lost, reordered or restarted.");
    assert.equal(peerState.roomState, 1, "The independent peer did not confirm Synced after reconnect.");
    assert.ok(peerState.keys.length > 0 && peerState.keys.every(key => key.spontaneous), "Peer edits did not receive native window-system keys.");
    if (artifacts) await writeFile(join(artifacts, "room-result.json"), JSON.stringify({ binary, peerBinary, pids: [app.pid, peer.pid], trace, peer: peerState, offlineDraft, localUndo: true, hiddenTab: true, reconnect: true }, null, 2) + "\n");
    console.log("KDE native room converged through peer edits, local Undo, hidden tabs and offline reconnect.");
  } finally {
    try {
      if (artifacts) await writeFile(join(artifacts, "room-trace.json"), JSON.stringify(await page.evaluate(() => window.nativeRoomTrace), null, 2) + "\n");
    } finally {
      peer.stdin.end(); peer.kill("SIGTERM");
      if (!await Promise.race([peerStopped.then(() => true), delay(9000, false, { ref: false })])) { peer.kill("SIGKILL"); await peerStopped; }
      peerLog.end(); await once(peerLog, "finish");
    }
  }
}

async function verifyQtProfiler(page) {
  const editor = page.locator('.cm-content[aria-label="Workload.md"]');
  const position = page.getByLabel("Document status", { exact: true }).getByLabel("Editor position", { exact: true });
  await expect(editor).toBeVisible();
  await editor.evaluate(node => { node.dataset.qtProfilerWitness = "retained"; });
  const bounds = await editor.boundingBox();

  await menu(page, "View", "Performance profiles");
  const panel = page.getByRole("dialog", { name: "Performance profiles", exact: true });
  await panel.getByLabel("Project or saved file", { exact: true }).fill(file);
  await panel.locator("summary").filter({ hasText: "Saved Python and native apps or test workloads" }).click();
  await panel.getByRole("button", { name: "Profile saved Python confined", exact: true }).click();
  await expect(panel.getByRole("heading", { name: "cpython-cprofile-v1 · completed · current source", exact: true }))
    .toBeVisible({ timeout: 30000 });
  const hotspot = panel.getByRole("button", { name: "hot · Workload.md:3", exact: true });
  const filter = panel.getByLabel("Filter functions or source", { exact: true });
  await filter.fill("hot");
  const row = panel.getByRole("row").filter({ has: page.getByRole("button", { name: "hot · Workload.md:3", exact: true }) });
  await expect(row.getByRole("cell", { name: "3 / 3", exact: true })).toBeVisible();
  await hotspot.click();
  await expect(panel).toHaveCount(0);
  await expect(position).toHaveText("Ln 3, Col 1");
  await expect(editor).toHaveAttribute("data-qt-profiler-witness", "retained");
  assert.equal((await editor.boundingBox()).width, bounds.width);

  await editor.press("Control+End");
  await page.keyboard.insertText("# draft changed after capture");
  await expect(editor).toContainText("# draft changed after capture");
  await editor.press("Control+Home");
  await expect(position).toHaveText("Ln 1, Col 1");
  await menu(page, "Edit", "Search Everywhere");
  const search = page.getByRole("dialog", { name: "Search Everywhere", exact: true });
  await search.getByRole("combobox", { name: "Search scope", exact: true }).selectOption("action");
  await search.getByRole("combobox", { name: "Search files, types, members and actions", exact: true })
    .fill("Performance profiles");
  await search.getByRole("option").filter({ hasText: "Performance profiles" }).click();
  await panel.getByRole("navigation", { name: "Profile run history" })
    .getByRole("button", { name: /confined-python · completed/ }).click();
  await filter.fill("hot");
  await hotspot.click();
  await expect(panel).toHaveCount(0);
  await page.locator("summary").filter({ hasText: /^View$/ }).click();
  await expect(page.getByRole("status", { name: "Workspace status", exact: true }))
    .toContainText("Source changed. Refresh the query before navigating.");
  await expect(position).toHaveText("Ln 1, Col 1");
  await expect(editor).toContainText("# draft changed after capture");
  await expect(editor).toHaveAttribute("data-qt-profiler-witness", "retained");
  assert.equal(await readFile(source, "utf8"), profileSource);
  await assert.rejects(access(join(project, "app.py")), { code: "ENOENT" });
  console.log("PASS: packaged Qt workspace profiles authored Python and protects edited source");
}

async function verifyQtDotnetProfiler(page) {
  const editor = page.locator('.cm-content[aria-label="Workload.md"]');
  await expect(editor).toBeVisible();
  const identity = await editor.evaluate(node => {
    node.dataset.qtProfilerWitness = crypto.randomUUID();
    return node.dataset.qtProfilerWitness;
  });
  await page.getByRole("button", { name: "Profile App.csproj", exact: true }).click();
  const panel = page.getByRole("dialog", { name: "Performance profiles", exact: true });
  await panel.locator("summary").filter({ hasText: "Saved Python and native apps or test workloads" }).click();
  await expect(panel.getByLabel("Native collector profile", { exact: true })).toHaveValue(".NET sampling: App.csproj");
  await panel.getByRole("combobox", { name: /Profiling build configuration/ }).selectOption("Release");
  await panel.getByLabel("Application arguments (one per line)", { exact: true }).fill("heavy {run}");
  await panel.getByRole("button", { name: "Run profiler profile", exact: true }).click();
  await expect(panel.getByRole("heading", { name: "dotnet-trace · completed · current source", exact: true }))
    .toBeVisible({ timeout: 60_000 });
  await panel.getByLabel("Filter functions or source", { exact: true }).fill("App.Hot");
  const scopes = panel.getByRole("combobox", { name: /Measured thread \/ profile scope/ });
  const frame = panel.getByRole("button", { name: /App\.Hot/ });
  for (let index = 0; index < await scopes.locator("option").count(); index++) {
    await scopes.selectOption(String(index));
    if (await frame.count()) break;
  }
  await expect(frame.first()).toBeDisabled();
  const evidence = panel.locator("details").filter({
    has: page.getByText("Environment, source identity and original evidence", { exact: true }),
  });
  await evidence.locator("summary").click();
  const data = JSON.parse(await evidence.locator("pre").first().innerText());
  const argv = data.environment.launch.argv;
  assert.equal(argv.at(-1), "heavy {run}");
  assert.match(argv.at(-2), /\/bin\/Release\/net10\.0\/App\.dll$/);
  await panel.getByRole("button", { name: "Close", exact: true }).click();
  await expect(editor).toHaveAttribute("data-qt-profiler-witness", identity);
  assert.equal(await readFile(source, "utf8"), managedDocument);
  assert.equal(await readFile(join(project, "Program.cs"), "utf8"), managedSource);
  console.log("PASS: packaged Qt workspace captures a C# Release workload with literal arguments");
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
  if (dotnetProfile) await verifyQtDotnetProfiler(page);
  else if (profileOnly) await verifyQtProfiler(page);
  else if (nativeRich) await verifyNativeRich(page);
  else if (nativeLines) await verifyNativeLines(page);
  else if (nativeSelection) await verifyNativeSelection(page);
  else if (nativeComments) await verifyNativeComments(page);
  else if (nativeRoom) await verifyNativeRoom(page);
  else if (nativeGrouped) await verifyKdeGroupedEditing(page);
  else if (nativeFences) await verifyNativeFenceCompletion(page);
  else if (nativeImports) await verifyNativeOrganizeImports(page);
  else if (nativeEditor) {
    await verifyNativeEditor(page);
    await verifyKdeGroupedEditing(page);
  } else await verifyBrowserEditor(page);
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
