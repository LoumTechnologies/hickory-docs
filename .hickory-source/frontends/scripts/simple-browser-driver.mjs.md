<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Adapt browser gestures to the shared acceptance actions

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

The permission probe reads the attached editor’s read-only state and its actual content DOM editability. Dynamically importing CodeMirror to find that view must not query a second module instance’s facet identity: Vite can load the application through its optimized module while the driver imports the raw package. This observation belongs only to verification; application edit authority stays in the source model.

Recovery management gestures below are controlled acceptance automation, including both explicit whole-session confirmation clicks; they do not certify physical input or accessibility.

The multiple-template witness establishes and observes only native editor selections through `editor-selections`. Preview, Apply, linked typing and history still use the existing visible controls and input paths; this hook cannot apply a template or manufacture its provider response.

The Agent flow types into both recorded message editors, including a plain
Markdown assistant answer. Neither may change; the separate draft remains
editable through settings and a failed Send. Read the source position from the
View menu specifically, since a visible source pane also has its own status.

Keep Playwright-specific selectors and gestures in this adapter. The Python acceptance flow below asserts actual disk behavior and document preservation without importing React components.

The file-editing acceptance path opens real files through the File menu, presses Return and two Tabs, saves all three whitespace styles and checks Save As against disk. It runs alone with `--file-editing-only`; browser startup failures are not passing UI evidence.

The phone navigation witness opens requested source before opening the drawer.
It checks that the drawer leaves the editor instance and geometry in place,
then verifies scrolling moves the ordinary headers while a pin stays fixed.
Repeat the same scroll in the opt-in desktop layout and return with the draft
and pin intact. The Python fixture checks the saved source after those gestures.

The New Window witness first checks that a folder can have only one window
claim. It then drops the admitted window's socket without closing the page,
compares the visible folder choices with the blank window, and reopens the
same folder to verify the draft. The Python flow checks the saved file on disk.

The editor-navigation witness chooses independent policies through the visible
Edit menu, sends real modifier-arrow keys, observes the browser's selected text,
and reloads to check persistence. It also checks editor geometry and unchanged
disk bytes. This flow uses no editor internals; the platform driver owns only
keyboard spelling and visible control lookup. Run it alone with
`python3 scripts/test-simple-browser.py --editor-navigation-only`.

The search motion probe samples the live editor through twelve rendered frames
in each motion mode. It compares the same DOM editor, text, viewport dimensions
and scroll position while the floating panel is visible. Media emulation changes
the user's preference on the same page, exercising live reduced-motion updates.

The opening Markdown replay can run in Chromium, Firefox, or WebKit.
Set `HICKORY_SIMPLE_BROWSER` to the engine name and run
`python3 scripts/test-simple-browser.py --rust-opening-markdown-only`.
It delays final preview replies while the native field stays editable.

The wrapped-equation replay also clicks through the actual KaTeX overlay into
native source, retains backwards formula selection through resize, inserts beside
its closing delimiter and undoes that edit before saving. Native selected text
and the copied payload must remain literal Markdown. Optional captures and a
state receipt use `HICKORY_SIMPLE_RICH_ARTIFACTS`; the Python flow checks exact
Unicode/CRLF bytes on disk. This extends rich source mapping, not real-IME or
latency acceptance. Fixture selections use the native textarea selection API;
all changes still enter through keyboard input and the visible Save action.

The Rust occurrence replay holds a genuine Python reply while the caret moves
to a shadowed binding. It checks the marked ranges and their read or write
style, then sends Next Occurrence through the mounted textarea. The
completion replay uses the same textarea. Genuine Python issues members and
call hints. A controlled child provides a linked expansion and an import,
then the driver holds a response while the source caret moves. A second
controlled replay holds documentation while arrow input changes the selected
member. Wait for the obsolete reply on the mounted socket before asserting
the visible row, documentation and editor state.

The patch replay opens the rendered editor through its right gutter. Type
into the editable side, deliver a mixed-line-ending clipboard payload, and
wait for patch regeneration. Rebuild from the outer editor's exact text,
then check Undo and Redo on the same inner DOM node.

The composer replay checks the actual Enter gesture while editing a Python
fence and while selecting a controlled completion. A following Enter in
prose requests Send. The route interception counts the request and stops it
before an Agent provider can receive the test message.

The command conversation witness holds the backend at permission, running and
exited phases so the browser must show each phase in the same turn. It drives
the ordinary buttons and verifies that an open terminal disclosure survives the
final history refresh. The HTTP sandbox witness separately executes real processes.

The visible actions exercise the same controls a reader uses. Camera tracks
must end after accepting each capture, and a refused Send must leave both drafts
playable in the same composer.

<ui:copy id="simple-b622660cef-0">
import { chromium, expect, firefox, webkit } from "../apps/web/node_modules/@playwright/test/index.mjs";
import { createInterface } from "node:readline";
import { stat, writeFile } from "node:fs/promises";
import { createRequire } from "node:module";
let browser, page, nativeTable;
let templateHeldRoute,templateHoldHandler;
const capabilityGates = new Map();
const rememberedEditors = new Map();
const pageErrors = [];
const debugWire=[];
const behaviorRequests=[];
const proposalReports=[];
const routedRustPages = new WeakSet();
const lines = createInterface({ input: process.stdin });
async function menu(name, action) {
  await page.locator("nav").getByText(name, { exact: true }).click();
  await page.getByRole("button", { name: action, exact: true }).click();
}
const workspaceStatus = () => page.locator(".workspace-menu-status");
const editor = path => page.locator(".cm-content").and(page.locator(`[aria-label=${JSON.stringify(path)}]`));
const debugRail = () => page.locator(".cm-debug-rail");
const sourceTestAction = name => debugRail().getByRole("button", {
  name: `Inspect source tests: ${name}`, exact: true, includeHidden: true,
});

async function observeRustEditor() {
  await page.addInitScript(() => {
    const instantiate = WebAssembly.instantiate;
    window.rustReplacementBatches = [];
    WebAssembly.instantiate = async (...args) => {
      const result = await instantiate(...args);
      const exports = (result.instance ?? result).exports;
      if (typeof exports.hick_editor_open === "function") {
        window.rustEditorInstantiated = true;
        if (result.instance && typeof exports.hick_editor_wasm_replace_many === "function") {
          return { ...result, instance: { exports: { ...exports, hick_editor_wasm_replace_many(...args) {
            window.rustReplacementBatches.push(args[4]);
            return exports.hick_editor_wasm_replace_many(...args);
          } } } };
        }
      }
      return result;
    };
  });
}

async function selectGutterAction(action) {
  await action.and(page.locator("[data-gutter-icon]")).waitFor({ state: "attached" });
  const group = action.locator("xpath=ancestor::div[contains(@class,'cm-debug-rail__group')][1]");
  const offset = await group.getAttribute("data-source-offset");
  const rail = group.locator("xpath=ancestor::div[contains(concat(' ', normalize-space(@class), ' '), ' cm-debug-rail ')][1]");
  const grid = page.getByRole("dialog", { name: "Gutter icons", exact: true });
  const positions = () => rail.evaluate((rail, selectedOffset) => {
    const box = element => {
      const { x, y, width, height } = element.getBoundingClientRect();
      return { x, y, width, height };
    };
    const groups = [...rail.querySelectorAll(".cm-debug-rail__group")];
    return {
      groups: groups.map(box),
      following: groups.filter(group => Number(group.dataset.sourceOffset) > Number(selectedOffset)).map(group => {
        const trigger = rail.querySelector(`.cm-gutter-more[data-source-offset="${group.dataset.sourceOffset}"]`);
        const buttons = [...group.querySelectorAll("button")].filter(button => getComputedStyle(button).visibility === "visible");
        if (trigger) buttons.push(trigger);
        return buttons.map(box);
      }),
    };
  }, offset);

  const overflow = rail.locator(`.cm-gutter-more[data-source-offset=${JSON.stringify(offset)}]`);
  const before = await positions();
  // Layout can move an action into or out of overflow while waiting for a click.
  await action.or(overflow).filter({ visible: true }).first().click();
  if (!await grid.isVisible()) return { before, after: before, icons: [] };
  const icons = await grid.evaluate(dialog => dialog.getAttribute("aria-owns").split(" ").map(id => {
    const button = dialog.ownerDocument.getElementById(id);
    const { x, y } = button.getBoundingClientRect();
    return { label: button.getAttribute("aria-label"), x, y };
  }));
  const after = await positions();
  await action.click();
  await grid.waitFor({ state: "detached" });
  return { before, after, icons };
}
try {
  for await (const line of lines) {
    try {
      const request = JSON.parse(line);
      let value = null;
      switch (request.action) {
        case "launch": {
          const engine = process.env.HICKORY_SIMPLE_BROWSER ?? "chromium";
          const browserType = new Map([["chromium", chromium], ["firefox", firefox], ["webkit", webkit]]).get(engine);
          if (!browserType) throw new Error(`Unsupported Simple Browser test engine: ${engine}`);
          const camera = request.camera ? ["--use-fake-device-for-media-stream", "--use-fake-ui-for-media-stream"] : [];
          browser = await browserType.launch({ headless: true, args: camera });
          // The context outlives its first page so a popup can remain open after that page closes.
          page = await (await browser.newContext({ viewport: { width: 1100, height: 750 },
            permissions: request.camera ? ["camera", "microphone"] : [] })).newPage();
          page.on("pageerror", error => { pageErrors.push(String(error)); if (pageErrors.length > 8) pageErrors.shift(); });
          page.on("websocket",socket=>{for(const direction of ["framesent","framereceived"])socket.on(direction,({payload})=>{try{if(typeof payload==='string'||payload[0]!==3)return;const value=JSON.parse(new TextDecoder().decode(payload.subarray(1)));debugWire.push({direction,op:value.op,event:value.event,session:value.session,doc:value.doc,line:value.line,frames:value.event==="stopped"?value.frames?.slice(0,3):undefined,stop:value.stop,thread:value.thread,frame:value.frame,request_id:value.request_id,reference:value.reference,about:value.about,message:value.message,source_hash:value.source_hash,exit_code:value.exit_code,output:value.event==="run_output"?value.events.map(row=>row.text).join("").slice(-16000):undefined,source_test:value.source_test?{candidate_id:value.source_test.candidate_id,selection:value.source_test.selection}:undefined});if(debugWire.length>512)debugWire.shift();}catch{}});});
          page.on("request",request=>{if(new URL(request.url()).pathname==="/api/agent-proposals/report"&&request.method()==="POST"){try{proposalReports.push(request.postDataJSON());if(proposalReports.length>8)proposalReports.shift();}catch{}}if(new URL(request.url()).pathname!=="/api/behavior/verify"||request.method()!=="POST")return;const body=request.postData();if(body&&body.length<=1048576){try{behaviorRequests.push(JSON.parse(body));if(behaviorRequests.length>16)behaviorRequests.shift();}catch{}}});
          if (request.url) await page.goto(request.url);
          break;
        }
        case "mobile-navigation": {
          await page.setViewportSize({ width: 390, height: 844 });
          await page.goto(new URL("?path=notes.txt", request.url).href);
          const chrome = page.locator(".compact-workspace");
          const bottom = page.locator(".mobile-navigation");
          const drawer = page.locator("#mobile-files");
          const files = bottom.getByRole("button", { name: "Files", exact: true });
          const note = editor("notes.txt");
          await expect(chrome).toBeVisible();
          await expect(note).toHaveText("before");
          await expect(drawer).toBeHidden();
          await expect(page.locator(".pane").filter({ has: note }).getByText("Saved", { exact: true })).toBeVisible();
          await note.press("End");
          await page.keyboard.insertText("!");
          await expect(note).toHaveText("before!");
          await menu("View", "Pin active tab");
          const pinned = bottom.locator(".pinned-tabs").getByRole("tab", { name: /notes.txt/ });
          await expect(pinned).toBeVisible();
          const original = await note.elementHandle();
          const geometry = await note.boundingBox();
          await files.click();
          await expect(drawer.getByText("Files", { exact: true })).toBeVisible();
          expect(await note.boundingBox()).toEqual(geometry);
          expect(await note.evaluate((node, remembered) => node === remembered, original)).toBe(true);
          await page.keyboard.press("Escape");
          await expect(drawer).toBeHidden();
          await expect(files).toBeFocused();

          for (const name of request.paths) {
            await files.click();
            await drawer.getByRole("button", { name, exact: true }).click();
            await expect(editor(name)).toBeVisible();
            await expect(drawer).toBeHidden();
          }
          const checkFixed = async (fixed, scroller) => {
            const before = await fixed.boundingBox();
            await scroller.evaluate(element => { element.scrollLeft = 0; });
            await scroller.evaluate(element => { element.scrollLeft = element.scrollWidth; });
            expect(await scroller.evaluate(element => element.scrollLeft)).toBeGreaterThan(0);
            expect(await fixed.boundingBox()).toEqual(before);
          };
          await checkFixed(pinned, bottom.locator(".scrolling-tabs"));
          await bottom.getByRole("tab", { name: "Agent History", exact: true }).click();
          await expect(page.getByRole("region", { name: "Agent History" })).toBeVisible();
          await pinned.click();
          await expect(note).toHaveText("before!");

          const layoutSetting = async () => {
            await page.getByText("View", { exact: true }).click();
            await page.getByRole("menuitemcheckbox", { name: "Desktop layout" }).click();
          };
          await layoutSetting();
          await expect(bottom).toHaveCount(0);
          await expect(page.getByRole("separator", { name: "Resize panes" })).toBeVisible();
          await expect(note).toHaveText("before!");
          expect(await page.evaluate(() => localStorage.getItem("hickory.workspace.desktopLayout"))).toBe("true");
          const desktopPin = page.locator(".pinned-tabs").getByRole("tab", { name: /notes.txt/ });
          await expect(desktopPin).toBeVisible();
          await checkFixed(desktopPin, page.locator(".group").filter({ has: desktopPin }).locator(".scrolling-tabs"));
          await layoutSetting();
          await expect(bottom).toBeVisible();
          await expect(note).toHaveText("before!");
          await menu("View", "Unpin active tab");
          await expect(pinned).toHaveCount(0);
          await expect(bottom.locator(".scrolling-tabs").getByRole("tab", { name: /notes.txt/ })).toHaveAttribute("aria-selected", "true");
          break;
        }
        case "workspace-media": {
          await page.goto(new URL("?path=notes/photo.png", request.url).href);
          const opened = page.locator(".workspace-media-pane img");
          await expect(opened).toHaveJSProperty("naturalWidth", 64);
          await page.getByRole("button", { name: "clip.webm", exact: true }).click();
          const clip = page.locator(".workspace-media-pane video");
          await expect.poll(() => clip.evaluate(video => video.readyState)).toBeGreaterThan(0);
          await expect(clip).toHaveJSProperty("controls", true);
          await page.getByRole("button", { name: "media.md", exact: true }).click();
          await expect(page.locator('img[alt="A photo"]')).toHaveJSProperty("naturalWidth", 64);
          await expect(page.locator('video[aria-label="A clip"]')).toHaveJSProperty("controls", true);
          await expect(page.locator('video[aria-label="Code"]')).toHaveCount(0);
          await menu("View", "Agent History");
          await page.getByRole("region", { name: "Agent History" }).getByRole("button", { name: "Recorded media", exact: true }).click();
          const recorded = page.locator(".user-message");
          await expect(recorded.locator('img[alt="photo.png"]')).toHaveJSProperty("naturalWidth", 64);
          await expect(recorded.locator('video[aria-label="clip.webm"]')).toHaveJSProperty("controls", true);
          await expect(page.locator('video[aria-label="Message clip"]')).toHaveJSProperty("controls", true);

          const attachments = page.getByRole("button", { name: "Attachments", exact: true });
          const fileInput = page.locator('input[aria-label="Attach files"]');
          await fileInput.setInputFiles(request.video);
          const composer = page.locator(".agent-composer");
          await expect(composer.locator('video[aria-label="clip.webm"]')).toBeVisible();
          await composer.getByRole("button", { name: "Remove clip.webm" }).click();
          await page.evaluate(() => {
            const open = navigator.mediaDevices.getUserMedia.bind(navigator.mediaDevices);
            window.mediaTracks = [];
            navigator.mediaDevices.getUserMedia = async options => {
              const stream = await open(options);
              window.mediaTracks.push(...stream.getTracks());
              return stream;
            };
          });
          const camera = page.getByRole("dialog", { name: "Camera", exact: true });
          await attachments.click();
          await page.getByRole("button", { name: "Take picture" }).click();
          await expect.poll(() => camera.locator("video").evaluate(video => video.videoWidth)).toBeGreaterThan(0);
          await camera.getByRole("button", { name: "Use photo" }).click();
          await expect(composer.locator('img[alt="camera-photo.png"]')).toBeVisible();
          await expect.poll(() => page.evaluate(() => window.mediaTracks.every(track => track.readyState === "ended"))).toBe(true);
          await attachments.click();
          await page.getByRole("button", { name: "Record video" }).click();
          await expect.poll(() => camera.locator("video").evaluate(video => video.videoWidth)).toBeGreaterThan(0);
          await camera.getByRole("button", { name: "Start recording" }).click();
          await page.waitForTimeout(400); // Give the fake device time to produce an encoded frame.
          await camera.getByRole("button", { name: "Stop and use video" }).click();
          await expect(composer.locator("video")).toBeVisible();
          await expect.poll(() => page.evaluate(() => window.mediaTracks.every(track => track.readyState === "ended"))).toBe(true);

          let submitted;
          await page.route("**/api/docs/workspace/agent", route => {
            submitted = route.request().postDataJSON();
            return route.fulfill({ status: 400, json: { error: "Owned fixture refused the send." } });
          }, { times: 1 });
          await composer.getByRole("button", { name: "Send", exact: true }).click();
          await expect(page.getByRole("alert").filter({ hasText: "Owned fixture refused" })).toBeVisible();
          expect(submitted.context.attachments.map(item => item.media_type.split("/")[0])).toEqual(["image", "video"]);
          expect(submitted.context.attachments.every(item => item.data.length > 20)).toBe(true);
          await expect(composer.locator("img")).toBeVisible();
          await expect(composer.locator("video")).toBeVisible();
          break;
        }
        case "browser-surface":
          await page.close(); page = await browser.newPage({ viewport: { width: 1100, height: 750 } }); await page.goto(request.url); break;
        case "rust-provider-completion": {
          let retainResolve = false, held;
          let declared = false;
          await page.routeWebSocket(/.*/, route => {
            const server = route.connectToServer(), requests = new Map();
            const read = raw => typeof raw !== "string" && raw[0] === 2 ? JSON.parse(raw.subarray(1).toString()) : undefined;
            route.onMessage(raw => {
              const frame = read(raw);
              if (frame?.id !== undefined) requests.set(frame.id, frame.method);
              server.send(raw);
            });
            server.onMessage(raw => {
              const frame = read(raw), method = requests.get(frame?.id);
              requests.delete(frame?.id);
              if (frame?.method === "hick/serverCapabilities" &&
                frame.params.capabilities?.completionProvider?.triggerCharacters?.includes(".")) declared = true;
              if (retainResolve && method === "completionItem/resolve") { held = () => route.send(raw); return; }
              if (!request.snippet && method === "hick/completion") {
                const items = Array.isArray(frame?.result) ? frame.result : frame?.result?.items;
                const match = items?.find(item => item.label === "priceCents" && item.data?.hickory_completion);
                if (match) {
                  match.commitCharacters = ["."];
                  route.send(Buffer.concat([Buffer.from([2]), Buffer.from(JSON.stringify(frame))]));
                  return;
                }
              }
              route.send(raw);
            });
          });
          await observeRustEditor();
          const url = new URL(request.url);
          url.searchParams.set("source-editor", "rust");
          await page.goto(url.href);
          await page.waitForFunction(() => window.rustEditorInstantiated === true);
          await page.getByRole("button", { name: request.path, exact: true }).click();
          const field = page.getByRole("textbox", { name: request.path, exact: true }).and(page.locator("textarea.rust-editor-field"));
          await expect(field).toHaveValue(request.source);
          await expect.poll(() => declared, { timeout: 25_000 }).toBe(true);
          await field.focus();
          const original = await field.elementHandle();
          const state = () => field.evaluate(input => {
            const viewport = input.closest(".rust-editor");
            return { source: input.value, selection: [input.selectionStart, input.selectionEnd],
              height: viewport.clientHeight, scroll: viewport.scrollTop, focused: input === input.ownerDocument.activeElement };
          });
          const before = await state();
          const check = (source, start, end = start) => expect.poll(state).toEqual({ ...before, source, selection: [start, end] });
          const select = (start, end = start) => field.evaluate((input, [from, to]) => {
            input.setSelectionRange(from, to);
            input.dispatchEvent(new Event("select"));
          }, [start, end]);
          const mod = process.platform === "darwin" ? "Meta" : "Control";
          const undo = () => field.press(mod + "+z");
          const redo = () => field.press(mod + "+Shift+z");
          const choice = name => page.getByRole("listbox", { name: "Completions" }).getByRole("option").filter({ hasText: name });

          if (request.snippet) {
            const expanded = "😀 value + 😀 value = 1\n# imported\n";
            const linked = "renamed + renamed = 1\n# imported\n";
            await select(3);
            await field.press("Control+Space");
            await expect(choice("python completion")).toBeVisible({ timeout: 10_000 });
            await field.press("Enter");
            await check(expanded, 0, 8);
            await page.keyboard.insertText("renamed");
            await check(linked, 7);
            await undo();
            await check(expanded, 0, 8);
            await redo();
            await check(linked, 7);
            if ((process.env.HICKORY_SIMPLE_BROWSER ?? "chromium") === "chromium") {
              await select(0, 7);
              const ime = await page.context().newCDPSession(page);
              await ime.send("Input.imeSetComposition", { text: "候", selectionStart: 1, selectionEnd: 1 });
              await expect(field).toHaveValue("候 + renamed = 1\n# imported\n");
              await ime.send("Input.insertText", { text: "犬" });
              await ime.detach();
              const committed = "犬 + 犬 = 1\n# imported\n";
              await check(committed, 1);
              await undo();
              await check(linked, 0, 7);
              await redo();
              await check(committed, 1);
              await field.press("Tab");
              await check(committed, 5);
              await undo();
            } else {
              await field.press("Tab");
              await check(linked, 17);
            }
            await undo();
            await undo();
            await check(before.source, 3);

            retainResolve = true;
            await field.press("Control+Space");
            await expect(choice("python completion")).toBeVisible();
            await field.press("Tab");
            await expect.poll(() => !!held).toBe(true);
            await field.press("ArrowRight");
            await expect.poll(() => workspaceStatus().textContent()).not.toContain("Resolving completion");
            retainResolve = false;
            held();
            await field.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
            await check(before.source, 4);
          } else {
            const caret = before.source.indexOf("\nbook\n") + "\nbook".length;
            const withText = text => before.source.slice(0, caret) + text + before.source.slice(caret);
            await select(caret);
            await expect.poll(async () => {
              await field.press("Control+Space");
              const visible = await choice("book").first().waitFor({ timeout: 1200 }).then(() => true, () => false);
              await field.press("Escape");
              return visible;
            }, { timeout: 15_000 }).toBe(true);
            await page.keyboard.type(".");
            await expect(choice("priceCents")).toBeVisible({ timeout: 15_000 });
            await page.keyboard.type("pC");
            await expect(choice("priceCents")).toHaveAttribute("aria-selected", "true", { timeout: 15_000 });
            await field.press("Tab");
            await check(withText(".priceCents"), caret + 11);
            await undo();
            await check(withText(".pC"), caret + 3);
            await redo();
            await check(withText(".priceCents"), caret + 11);
            await undo();
            await field.press("Control+Space");
            await expect(choice("priceCents")).toHaveAttribute("aria-selected", "true", { timeout: 15_000 });
            await page.keyboard.type(".");
            await check(withText(".priceCents."), caret + 12);
            await undo();
            await check(withText(".pC"), caret + 3);

            await field.press("Control+Space");
            await expect(choice("priceCents")).toHaveAttribute("aria-selected", "true", { timeout: 15_000 });
            retainResolve = true;
            await page.keyboard.type(".");
            await expect.poll(() => !!held).toBe(true);
            await page.keyboard.insertText("x");
            await check(withText(".pC.x"), caret + 5);
            retainResolve = false;
            held();
            await field.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
            await check(withText(".pC.x"), caret + 5);
            await undo();
            await check(withText(".pC"), caret + 3);

            await select(caret, caret + 3);
            await page.keyboard.insertText(".checkout");
            await field.press("Escape");
            await page.keyboard.press("(");
            await check(withText(".checkout()"), caret + ".checkout(".length);
            const active = page.locator(".simple-rust-signature strong");
            await expect(active).toHaveText("amount: int", { timeout: 10_000 });
            await page.keyboard.insertText("1, ");
            await expect(active).toHaveText("currency: str", { timeout: 10_000 });
            await check(withText(".checkout(1, )"), caret + 13);
          }
          expect(await field.evaluate((input, previous) => input === previous, original)).toBe(true);
          value = await state();
          break;
        }
        case "agent-selection": {
          let hold = false, release;
          const reads = [], submissions = [];
          const readSelection = "**/api/structure/selection";
          const onRequest = outgoing => {
            if (outgoing.method() === "POST" && new URL(outgoing.url()).pathname === "/api/docs/workspace/agent") submissions.push(outgoing.url());
          };
          page.on("request", onRequest);
          await page.route(readSelection, async route => {
            const response = await route.fetch();
            reads.push({ input: route.request().postDataJSON(), result: await response.json() });
            if (hold) await new Promise(resolve => { release = resolve; });
            await route.fulfill({ response });
          });
          try {
            await menu("View", "Agent");
            const draft = editor("conversation/draft.md");
            await expect(draft).toBeVisible();
            const source = "# Draft 🧪\r\n\r\n```python\r\ntotal = combine(alpha, beta)\r\n```\r\n";
            await draft.focus();
            await draft.evaluate((node, source) => {
              const clipboardData = new DataTransfer();
              clipboardData.setData("text/plain", source);
              node.dispatchEvent(new ClipboardEvent("paste", { clipboardData, bubbles: true, cancelable: true }));
            }, source);
            const original = await draft.elementHandle();
            const bounds = await draft.boundingBox();
            const modifier = process.platform === "darwin" ? "Meta" : "Control";
            const select = (ranges, primary = 0) => draft.evaluate(async (node, { ranges, primary }) => {
              const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
              const { editorOffset } = await import("/src/simple/SourceText.ts");
              const view = EditorView.findFromDOM(node);
              const EditorSelection = view.state.selection.constructor;
              view.dispatch({ selection: EditorSelection.create(ranges.map(({anchor, head}) =>
                EditorSelection.range(editorOffset(view.state, anchor), editorOffset(view.state, head))), primary), userEvent: "select" });
              view.focus();
            }, { ranges, primary });
            const read = () => draft.evaluate(async node => {
              const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
              const { authoredSource, authoredSelection } = await import("/src/simple/SourceText.ts");
              const { state } = EditorView.findFromDOM(node);
              return { source: authoredSource(state), ranges: authoredSelection(state), primary: state.selection.mainIndex };
            });
            const check = (ranges, primary = 0) => expect.poll(read).toEqual({ source, ranges, primary });
            const alpha = source.indexOf("alpha"), beta = source.indexOf("beta");
            const token = { anchor: alpha + 5, head: alpha };
            const argumentList = { anchor: beta + 5, head: alpha - 1 };
            await select([token]);
            await draft.press(`${modifier}+i`);
            await check([argumentList]);
            expect(reads.at(-1)).toEqual({ input: { path: "conversation/draft.md", source, from: alpha, to: alpha + 5 },
              result: { range: { from: alpha - 1, to: beta + 5 } } });
            await menu("Edit", "Shrink selection");
            await check([token]);

            const commented = { anchor: token.anchor + 2, head: token.head + 2 };
            await menu("Edit", "Toggle Line Comment");
            await expect.poll(read).toEqual({
              source: source.replace("total =", "# total ="), ranges: [commented], primary: 0,
            });
            await menu("Edit", "Toggle Line Comment");
            await check([token]);

            const two = [token, { anchor: beta + 4, head: beta }];
            await select(two, 1);
            await menu("Edit", "Expand selection");
            await check([argumentList]);
            expect(reads.at(-1).input.ranges).toEqual([{ from: alpha, to: alpha + 5 }, { from: beta, to: beta + 4 }]);
            await menu("Edit", "Shrink selection");
            await check(two, 1);

            await select([token]);
            hold = true;
            await draft.press(`${modifier}+i`);
            await expect.poll(() => !!release).toBe(true);
            await draft.press("ArrowLeft");
            await select([token]);
            const response = page.waitForResponse(readSelection);
            release();
            await (await response).finished();
            await draft.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
            await check([token]);
            expect(await draft.evaluate((node, saved) => node === saved, original)).toBe(true);
            expect(await draft.boundingBox()).toEqual(bounds);
            expect(submissions).toEqual([]);
            value = { source, token, argumentList, two, staleRefused: true, bounds };
          } finally {
            release?.();
            await page.unroute(readSelection);
            page.off("request", onRequest);
          }
          break;
        }
        case "editor-commands": {
          const url = new URL(request.url);
          const source = request.source, path = request.path;
          const alpha = source.indexOf("alpha"), start = source.indexOf("    value");
          const selected = { anchor: alpha + 4, head: alpha + 1 };
          const moved = "def total():\r\n    return value\n    value = combine(alpha, beta)\r\n# tail 🧪";
          const duplicated = source.replace("    value = combine(alpha, beta)\n",
            "    value = combine(alpha, beta)\n    value = combine(alpha, beta)\n");
          const focus = process.platform === "darwin" ? "Meta" : "Control";
          const receipts = [];
          for (const rust of request.rust ? [false, true] : [false]) {
            if (rust) {
              url.searchParams.set("source-editor", "rust");
              await observeRustEditor();
            }
            await page.goto(url.href);
            if (rust) await page.waitForFunction(() => window.rustEditorInstantiated === true);
            await page.getByRole("button", { name: path, exact: true }).click();
            let field = rust
              ? page.getByRole("textbox", { name: path, exact: true }).and(page.locator("textarea.rust-editor-field"))
              : editor(path);
            await expect(field).toBeVisible();
            const original = await field.elementHandle();
            async function select(selection, draft = source) {
              if (rust) {
                const displayed = at => draft.slice(0, at).replaceAll("\r\n", "\n").length;
                await field.evaluate((input, [anchor, head]) => {
                  input.focus({ preventScroll: true });
                  input.setSelectionRange(Math.min(anchor, head), Math.max(anchor, head), anchor > head ? "backward" : "forward");
                  input.dispatchEvent(new Event("select"));
                }, [displayed(selection.anchor), displayed(selection.head)]);
              } else await field.evaluate(async (node, { anchor, head }) => {
                const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
                const { editorOffset } = await import("/src/simple/SourceText.ts");
                const view = EditorView.findFromDOM(node);
                view.dispatch({ selection: { anchor: editorOffset(view.state, anchor), head: editorOffset(view.state, head) }, userEvent: "select" });
                view.focus();
              }, selection);
            }
            async function read(expectedSource) {
              const display = expectedSource.replaceAll("\r\n", "\n");
              if (rust) {
                await expect(field).toHaveValue(display);
                return field.evaluate((input, draft) => {
                  const raw = position => {
                    let from = 0;
                    while (position > 0) {
                      if (draft[from] === "\r" && draft[from + 1] === "\n") from++;
                      from++; position--;
                    }
                    return from;
                  };
                  const a = raw(input.selectionStart), b = raw(input.selectionEnd);
                  return { anchor: input.selectionDirection === "backward" ? b : a, head: input.selectionDirection === "backward" ? a : b };
                }, expectedSource);
              }
              const state = await field.evaluate(async node => {
                const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
                const { authoredSource, authoredSelection } = await import("/src/simple/SourceText.ts");
                const view = EditorView.findFromDOM(node);
                return { source: authoredSource(view.state), selection: authoredSelection(view.state)[0] };
              });
              expect(state.source).toBe(expectedSource);
              return state.selection;
            }
            const viewport = () => field.evaluate(node => {
              const frame = node.closest(".rust-editor, .cm-scroller");
              return { width: frame.clientWidth, height: frame.clientHeight, top: frame.scrollTop };
            });
            const initialViewport = await viewport();
            await select(selected);
            await menu("Edit", "Expand selection");
            const token = { anchor: alpha + 5, head: alpha };
            expect(await read(source)).toEqual(token);
            await menu("Edit", "Expand selection");
            const args = await read(source);
            expect(args.anchor).toBeGreaterThan(token.anchor);
            expect(args.head).toBeLessThanOrEqual(token.head);
            expect(source.slice(args.head, args.anchor)).toContain("alpha, beta");
            await menu("Edit", "Shrink selection");
            expect(await read(source)).toEqual(token);
            await menu("Edit", "Shrink selection");
            expect(await read(source)).toEqual(selected);

            await menu("Edit", "Expand selection");
            await select({ anchor: start, head: start });
            await select(token);
            await menu("Edit", "Shrink selection");
            expect(await read(source)).toEqual(token);

            let multipleSelections = false;
            if (!rust) {
              const other = source.indexOf("value", source.indexOf("return"));
              const setRanges = selections => field.evaluate(async (node, selections) => {
                const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
                const { editorOffset } = await import("/src/simple/SourceText.ts");
                const view = EditorView.findFromDOM(node), EditorSelection = view.state.selection.constructor;
                view.dispatch({ selection: EditorSelection.create(selections.map(({ anchor, head }) =>
                  EditorSelection.range(editorOffset(view.state, anchor), editorOffset(view.state, head))), 1) });
                view.focus();
              }, selections);
              const getRanges = () => field.evaluate(async node => {
                const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
                const { authoredSelection } = await import("/src/simple/SourceText.ts");
                const view = EditorView.findFromDOM(node);
                return { ranges: authoredSelection(view.state), primary: view.state.selection.mainIndex };
              });
              const initialRanges = [selected, { anchor: other + 1, head: other + 3 }];
              await setRanges(initialRanges);
              await menu("Edit", "Expand selection");
              expect(await getRanges()).toEqual({ ranges: [token, { anchor: other, head: other + 5 }], primary: 1 });
              await menu("Edit", "Shrink selection");
              expect(await getRanges()).toEqual({ ranges: initialRanges, primary: 1 });
              multipleSelections = true;
            }

            const end = source.indexOf("# tail");
            await select({ anchor: end + 6, head: end + 2 });
            await menu("Edit", "Duplicate lines");
            const tailCopy = source + "\r\n# tail 🧪", tailDelta = tailCopy.lastIndexOf("# tail") - end;
            expect(await read(tailCopy)).toEqual({ anchor: end + 6 + tailDelta, head: end + 2 + tailDelta });
            await menu("Edit", "Delete lines");
            await read(source);

            await select(selected);
            await page.keyboard.press("Alt+ArrowDown");
            const delta = moved.indexOf("alpha") - alpha;
            expect(await read(moved)).toEqual({ anchor: selected.anchor + delta, head: selected.head + delta });
            await menu("Edit", "Move lines up");
            expect(await read(source)).toEqual(selected);
            await menu("Edit", "Duplicate lines");
            const copied = duplicated.lastIndexOf("alpha") - alpha;
            expect(await read(duplicated)).toEqual({ anchor: selected.anchor + copied, head: selected.head + copied });
            await menu("Edit", "Delete lines");
            await read(source);
            await page.keyboard.press(focus + "+z");
            expect(await read(duplicated)).toEqual({ anchor: selected.anchor + copied, head: selected.head + copied });
            await page.keyboard.press(focus + "+z");
            expect(await read(source)).toEqual(selected);
            await menu("Edit", "Move lines down");
            const departure = await read(moved);
            expect(departure).toEqual({ anchor: selected.anchor + delta, head: selected.head + delta });
            expect(await viewport()).toEqual(initialViewport);
            expect(await field.evaluate((node, previous) => node === previous, original)).toBe(true);
            if (rust) {
              await page.keyboard.press(focus + "+z");
              expect(await read(source)).toEqual(selected);
              await page.keyboard.press(focus + "+Shift+z");
              expect(await read(moved)).toEqual(departure);
            }
            if (rust || !request.rust) {
              await menu("File", "Save");
              await expect(page.getByText("Saved", { exact: true })).toBeVisible();
            }
            const { literatePath, literateSource } = request;
            await page.getByRole("button", { name: literatePath, exact: true }).click();
            field = rust
              ? page.getByRole("textbox", { name: literatePath, exact: true }).and(page.locator("textarea.rust-editor-field"))
              : editor(literatePath);
            await expect(field).toBeVisible();
            const embedded = literateSource.indexOf("alpha"), before = { anchor: embedded + 5, head: embedded };
            const after = { anchor: embedded + 12, head: embedded - 1 };
            await select(before, literateSource);
            await menu("Edit", "Expand selection");
            await expect.poll(() => read(literateSource)).toEqual(after);
            await menu("Edit", "Shrink selection");
            await expect.poll(() => read(literateSource)).toEqual(before);
            const commentedSource = literateSource.replace("    note", "    # note");
            await field.press(`${focus}+Slash`);
            const commented = { anchor: before.anchor + 2, head: before.head + 2 };
            await expect.poll(() => read(commentedSource)).toEqual(commented);
            await menu("Edit", "Toggle Line Comment");
            await expect.poll(() => read(literateSource)).toEqual(before);
            const boundary = { anchor: before.anchor, head: literateSource.indexOf("</h:file>") + 1 };
            await select(boundary, literateSource);
            await field.press(`${focus}+Slash`);
            expect(await read(literateSource)).toEqual(boundary);
            const refused = [];
            for (const [path, draft, needle] of request.refusals) {
              await page.getByRole("button", { name: path, exact: true }).click();
              field = rust
                ? page.getByRole("textbox", { name: path, exact: true }).and(page.locator("textarea.rust-editor-field"))
                : editor(path);
              await expect(field).toBeVisible();
              const offset = draft.indexOf(needle) + 2, selection = { anchor: offset + 2, head: offset };
              await select(selection, draft);
              if (!rust && path.endsWith(".html")) {
                // Simulate a language extension supplying a block comment
                // after the editor mounted. The reserved key must not fall through.
                const blockFallback = await field.evaluate(async node => {
                  const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
                  const stateURL = performance.getEntriesByType("resource").map(entry => entry.name)
                    .find(url => new URL(url).pathname.endsWith("/@codemirror_state.js"));
                  if (!stateURL) throw Error("Could not find the mounted CodeMirror state module");
                  const { StateEffect } = await import(stateURL);
                  const view = EditorView.findFromDOM(node);
                  view.dispatch({ effects: StateEffect.appendConfig.of(view.state.constructor.languageData.of(() => [
                    { commentTokens: { block: { open: "\x3c!--", close: "-->" } } },
                  ])) });
                  return view.state.languageDataAt("commentTokens", view.state.selection.main.from)
                    .some(tokens => tokens.block?.open === "\x3c!--");
                });
                expect(blockFallback).toBe(true);
              }
              await field.press(`${focus}+Slash`);
              expect(await read(draft)).toEqual(selection);
              await menu("Edit", "Toggle Line Comment");
              expect(await read(draft)).toEqual(selection);
              refused.push({ path, ...selection });
            }
            receipts.push({ editor: rust ? "Rust" : "CodeMirror", token, args, departure, multipleSelections, viewport: initialViewport,
              nested: { before, after, commented, boundary }, refused });
          }
          value = { receipts, saved: moved };
          break;
        }
        case "rust-grouped-editing": {
          await observeRustEditor();
          const url = new URL(request.url);
          url.searchParams.set("source-editor", "rust");
          await page.goto(url.href);
          await page.waitForFunction(() => window.rustEditorInstantiated === true);
          await page.getByRole("button", { name: request.path, exact: true }).click();
          const source = page.getByRole("textbox", { name: request.path, exact: true }).and(page.locator("textarea.rust-editor-field"));
          await expect(source).toBeEditable({ timeout: 20000 });
          const marks = page.locator(".rust-editor-secondary-selection");
          const find = page.getByRole("dialog", { name: "Find in document" });
          const query = find.getByRole("textbox", { name: "Find", exact: true });
          const base = request.source.replaceAll("\r\n", "\n");
          await expect(source).toHaveValue(base);
          const select = async (start, end) => {
            await source.focus();
            await source.evaluate((node, range) => node.setSelectionRange(range.start, range.end, "forward"), { start, end });
          };

          await menu("Edit", "Find and replace");
          await query.fill("alpha");
          await find.getByRole("button", { name: "Select all matches" }).click();
          await expect(find).toHaveCount(0);
          await expect(source).toBeFocused();
          await expect(marks, "Find paints the second match").toHaveCount(1);
          await page.keyboard.type("x");
          await expect(source).toHaveValue(base.replace("alpha, alpha", "x, x"));
          await expect.poll(() => page.evaluate(() => window.rustReplacementBatches.at(-1))).toBe(2);
          await menu("Edit", "Undo text edit");
          await expect(source).toHaveValue(base);
          await expect(marks.and(page.locator("[data-kind=range]")), "Undo paints the restored range").toHaveCount(1);
          await menu("Edit", "Redo text edit");
          await expect(marks.and(page.locator("[data-kind=caret]")), "Redo paints the restored caret").toHaveCount(1);
          await source.evaluate(node => {
            const data = new DataTransfer();
            data.setData("text/plain", "🧪");
            const event = new ClipboardEvent("paste", { clipboardData: data, bubbles: true, cancelable: true });
            if (event.clipboardData?.getData("text/plain") !== "🧪" || !event.clipboardData.types.includes("text/plain")) {
              // Gecko ignores initializer data on a synthetic ClipboardEvent.
              Object.defineProperty(event, "clipboardData", { value: { types: ["text/plain"], getData: () => "🧪" } });
            }
            node.dispatchEvent(event);
          });
          await expect(source).toHaveValue(base.replace("alpha, alpha", "x🧪, x🧪"));
          await source.press("Backspace");
          await expect(source).toHaveValue(base.replace("alpha, alpha", "x, x"));
          await source.press("Escape");
          await expect(marks).toHaveCount(0);
          await page.keyboard.type("Z");
          await expect(source).toHaveValue(base.replace("alpha, alpha", "xZ, x"));

          await menu("Edit", "Find and replace");
          await find.getByLabel("Regular expression").check();
          // Regex search sees one logical newline across the source CRLF.
          await query.fill("s\\nuv(?=wx)");
          await find.getByRole("button", { name: "Select all matches" }).click();
          await expect(find).toHaveCount(0);
          await expect.poll(() => source.evaluate(node => node.value.slice(node.selectionStart, node.selectionEnd))).toBe("s\nuv");
          await menu("Edit", "Find and replace");
          await query.fill("a");
          await find.getByRole("button", { name: "Select all matches" }).click();
          await expect(find.getByRole("status")).toHaveText("Too many matches. Narrow your search.");
          await query.press("Escape");

          const last = base.indexOf("uvwx");
          await select(4, last + 3);
          await menu("Edit", "Column selection");
          await expect(marks).toHaveCount(2);
          await page.keyboard.type("Z");
          await expect(source).toHaveValue(base.replace("pq🙂xy\ns\nuvwx", "pqZxy\nsZ\nuvwZ").replace("alpha, alpha", "xZ, x"));
          await menu("Edit", "Undo text edit");
          await source.press("Escape");
          await select(4, 4);
          await menu("Edit", "Add cursor below");
          await menu("Edit", "Add cursor below");
          await expect.poll(() => source.evaluate(node => node.selectionStart)).toBe(last + 4);
          await page.keyboard.type("Q");
          await expect(source).toHaveValue(base.replace("pq🙂xy\ns\nuvwx", "pq🙂Qxy\nsQ\nuvwxQ").replace("alpha, alpha", "xZ, x"));
          await menu("Edit", "Undo text edit");
          if ((process.env.HICKORY_SIMPLE_BROWSER ?? "chromium") === "chromium") {
            const ime = await page.context().newCDPSession(page);
            try {
              await source.focus();
              await expect(marks).toHaveCount(2);
              await ime.send("Input.imeSetComposition", { text: "候", selectionStart: 1, selectionEnd: 1 });
              await expect(marks).toHaveCount(0);
              await ime.send("Input.insertText", { text: "犬" });
              await expect(source).toHaveValue(base.replace("uvwx", "uvwx犬").replace("alpha, alpha", "xZ, x"));
              await menu("Edit", "Undo text edit");
            } finally {
              await ime.detach();
            }
          }
          await source.press("Escape");
          await select(last + 3, last + 3);
          await menu("Edit", "Add cursor above");
          await menu("Edit", "Add cursor above");
          await expect.poll(() => source.evaluate(node => node.selectionStart)).toBe(2);
          await page.keyboard.type("Y");
          await expect(source).toHaveValue(base.replace("pq🙂xy\ns\nuvwx", "pqY🙂xy\nsY\nuvwYx").replace("alpha, alpha", "xZ, x"));
          const saved = page.waitForResponse(response => response.request().method() === "PUT" &&
            new URL(response.url()).pathname === "/api/source-history/file");
          await menu("File", "Save");
          expect((await saved).ok()).toBe(true);
          value = { groupedBatch: 2, shortRowColumn: last + 4, scalarSafeColumn: 2 };
          break;
        }
        case "rust-everyday": {
          const url = new URL(request.url);
          url.searchParams.set("source-editor", "rust");
          url.searchParams.set("source-wrap", "code");
          await page.context().grantPermissions(["clipboard-read", "clipboard-write"], { origin: url.origin });
          await observeRustEditor();
          await page.goto(url.href);
          await page.waitForFunction(() => window.rustEditorInstantiated === true);
          const normalize = text => text.replaceAll("\r\n", "\n");
          const open = async path => {
            await page.getByRole("button", { name: path, exact: true }).click();
            const field = page.getByRole("textbox", { name: path, exact: true }).and(page.locator("textarea.rust-editor-field"));
            await expect(field).toHaveValue(normalize(request.sources[path]));
            return field;
          };
          const place = (field, start, end = start, direction = "none") => field.evaluate((input, [from, to, direction]) => {
            input.focus({ preventScroll: true });
            input.setSelectionRange(from, to, direction);
            input.dispatchEvent(new Event("select"));
          }, [start, end, direction]);
          const range = field => field.evaluate(input => [input.selectionStart, input.selectionEnd, input.selectionDirection]);
          const check = async (field, source, at) => {
            await expect(field).toHaveValue(source);
            expect((await range(field)).slice(0, 2)).toEqual([at, at]);
          };
          const modifier = process.platform === "darwin" ? "Meta" : "Control";
          const undo = () => page.keyboard.press(modifier + "+z");
          const redo = () => page.keyboard.press(modifier + "+Shift+z");
          const cppPath = "rust_edit.cpp", cpp = await open(cppPath);
          const original = await cpp.elementHandle();
          const bare = normalize(request.sources[cppPath]), at = bare.indexOf("\n");
          const paired = "int value() {}\n", split = "int value() {\n    \n}\n";
          await place(cpp, at);
          await page.keyboard.press("{");
          await check(cpp, paired, at + 1);
          await page.keyboard.press("Enter");
          await check(cpp, split, at + 6);
          await undo();
          await check(cpp, paired, at + 1);
          await redo();
          await check(cpp, split, at + 6);
          await undo();
          await undo();
          await check(cpp, bare, at);

          await page.keyboard.press("{");
          await page.keyboard.press("Backspace");
          await check(cpp, bare, at);
          await undo();
          await check(cpp, paired, at + 1);
          await redo();
          await check(cpp, bare, at);

          await page.keyboard.press("{");
          await page.keyboard.press("}");
          await check(cpp, paired, at + 2);
          await undo();
          await check(cpp, bare, at);

          await cpp.evaluate(input => {
            input.dispatchEvent(new CompositionEvent("compositionstart", { bubbles: true }));
            input.setRangeText("{", input.selectionStart, input.selectionEnd, "end");
            input.dispatchEvent(new InputEvent("input", { bubbles: true, inputType: "insertCompositionText", data: "{", isComposing: true }));
            input.dispatchEvent(new CompositionEvent("compositionend", { bubbles: true, data: "{" }));
          });
          await check(cpp, "int value() {\n", at + 1);
          await undo();
          await check(cpp, bare, at);

          await page.keyboard.press("{");
          await page.keyboard.press("Enter");
          const clipboard = "\t// pasted 🧪\r\n\t";
          await page.evaluate(text => navigator.clipboard.writeText(text), clipboard);
          await page.keyboard.press(modifier + "+v");
          const pasted = split.slice(0, at + 6) + normalize(clipboard) + split.slice(at + 6);
          await check(cpp, pasted, at + 6 + normalize(clipboard).length);
          await undo();
          await check(cpp, split, at + 6);
          await menu("File", "Save");
          await expect(page.getByText("Saved", { exact: true })).toBeVisible();
          expect(await cpp.evaluate((input, previous) => input === previous, original)).toBe(true);

          const pythonPath = "rust_edit.py", python = await open(pythonPath);
          const py = normalize(request.sources[pythonPath]);
          const literal = py.indexOf("hello") + 2;
          await place(python, literal);
          await page.keyboard.press("(");
          await check(python, py.slice(0, literal) + "(" + py.slice(literal), literal + 1);
          await undo();
          const print = py.indexOf("print");
          await place(python, print + 6, print + 10, "backward");
          await page.keyboard.press("'");
          await expect(python).toHaveValue(py.replace("print(text)", "print('text')"));
          expect(await range(python)).toEqual([print + 7, print + 11, "backward"]);
          await undo();
          await expect(python).toHaveValue(py);

          const quoteAt = py.length, quoteKeys = ['"', "\\", '"', '"'];
          await place(python, quoteAt);
          await page.keyboard.press(quoteKeys[0]);
          await check(python, py + '""', quoteAt + 1);
          for (const key of quoteKeys.slice(1)) await page.keyboard.press(key);
          await check(python, py + quoteKeys.join(""), quoteAt + quoteKeys.length);
          await place(python, quoteAt, quoteAt + quoteKeys.length);
          await page.keyboard.press("Backspace");
          await check(python, py, quoteAt);

          const block = py.indexOf("    text");
          const end = py.length;
          await place(python, block, end, "backward");
          await page.keyboard.press(modifier + "+/");
          await expect(python).toHaveValue(py.replace("    text", "    # text").replace("    print", "    # print"));
          expect(await python.evaluate(input => input.selectionDirection)).toBe("backward");
          await page.keyboard.press(modifier + "+/");
          await expect(python).toHaveValue(py);
          await place(python, block, end, "backward");
          await page.keyboard.press("Tab");
          await expect(python).toHaveValue(py.replace("    text", "        text").replace("    print", "        print"));
          await page.keyboard.press("Shift+Tab");
          await expect(python).toHaveValue(py);

          await place(python, print);
          await page.keyboard.press("Escape");
          await page.keyboard.press("Tab");
          await expect(python).not.toBeFocused();
          await expect(python).toHaveValue(py);

          const markdownPath = "rust_edit_fences.md", markdown = await open(markdownPath);
          const doc = request.sources[markdownPath], condition = doc.indexOf("if True:") + "if True:".length;
          await place(markdown, condition);
          await page.keyboard.press("Enter");
          await check(markdown, doc.slice(0, condition) + "\n    " + doc.slice(condition), condition + 5);
          await undo();
          await expect(markdown).toHaveValue(doc);
          await place(markdown, doc.indexOf("if True:"));
          await page.keyboard.press(modifier + "+/");
          await expect(markdown).toHaveValue(doc.replace("if True:", "# if True:"));
          await undo();
          await expect(markdown).toHaveValue(doc);

          const prose = doc.indexOf(".");
          await place(markdown, prose);
          await page.keyboard.press("(");
          await check(markdown, doc.slice(0, prose) + "(" + doc.slice(prose), prose + 1);
          await undo();

          const nestedPath = "rust_edit_nested.md", nested = await open(nestedPath);
          const nestedSource = request.sources[nestedPath];
          const inner = nestedSource.indexOf("if True:"), outer = nestedSource.indexOf("    return 0;");
          await place(nested, inner, outer + 5);
          const mixedSelection = await range(nested);
          await page.keyboard.press(modifier + "+/");
          await expect(nested).toHaveValue(nestedSource);
          expect(await range(nested)).toEqual(mixedSelection);
          await place(nested, inner);
          await page.keyboard.press(modifier + "+/");
          await expect(nested).toHaveValue(nestedSource.replace("if True:", "# if True:"));
          await undo();
          await place(nested, outer + 4);
          await page.keyboard.press(modifier + "+/");
          await expect(nested).toHaveValue(nestedSource.replace("return 0;", "// return 0;"));
          await undo();
          await expect(nested).toHaveValue(nestedSource);

          value = { pairs: true, isolatedHistory: true, smartEnter: true, literalInput: true,
            lineComments: true, blockIndentation: true, focusExit: true, markdownFence: true, nestedFileLanguages: true,
            markedTextLiteral: true, clipboard: true, savedCpp: split.replaceAll("\n", "\r\n") };
          break;
        }
        case "rust-navigation": {
          let delayed, hold = true;
          const decode = message => typeof message !== "string" && message[0] === 2
            ? JSON.parse(message.subarray(1).toString()) : undefined;
          await page.routeWebSocket(/.*/, route => {
            const server = route.connectToServer(), definitions = new Set();
            route.onMessage(message => {
              const frame = decode(message);
              if (frame?.method === "textDocument/definition") definitions.add(frame.id);
              server.send(message);
            });
            server.onMessage(message => {
              const frame = decode(message);
              if (frame && definitions.delete(frame.id) && hold && frame.result?.length) {
                hold = false;
                delayed = () => route.send(message);
              } else route.send(message);
            });
          });
          const url = new URL(request.url);
          url.searchParams.set("source-editor", "rust");
          await observeRustEditor();
          await page.goto(url.href);
          await page.waitForFunction(() => window.rustEditorInstantiated === true);
          await page.getByRole("button", { name: request.path, exact: true }).click();
          const rustField = path => page.getByRole("textbox", { name: path, exact: true }).and(page.locator("textarea.rust-editor-field"));
          const field = rustField(request.path);
          await expect(field).toBeVisible();
          const original = await field.elementHandle();
          const scrollToCall = () => field.evaluate(input => {
            const viewport = input.closest(".rust-editor");
            viewport.scrollTop = viewport.scrollHeight - viewport.clientHeight - 40;
          });
          const select = (needle, start, end = start, direction = "none") => field.evaluate((input, args) => {
            const at = input.value.indexOf(args.needle);
            if (at < 0) throw new Error("Navigation witness source is outside the native input window.");
            input.focus({ preventScroll: true });
            input.setSelectionRange(at + args.start, at + args.end, args.direction);
            input.dispatchEvent(new Event("select"));
          }, { needle, start, end, direction });
          const state = (source = request.source) => field.evaluate((input, fullSource) => {
            const viewport = input.closest(".rust-editor");
            const first = fullSource.indexOf(input.value);
            if (first < 0) throw new Error("The mounted input window must come from the expected authored text.");
            return { start: first + input.selectionStart, end: first + input.selectionEnd, direction: input.selectionDirection,
              top: viewport.scrollTop, left: viewport.scrollLeft, selected: input.value.slice(input.selectionStart, input.selectionEnd),
              width: viewport.clientWidth, height: viewport.clientHeight };
          }, source);
          const panel = page.getByRole("dialog", { name: "Semantic locations" });
          const status = panel.getByRole("status");
          const close = () => panel.getByRole("button", { name: "Close semantic locations" }).click();
          const go = () => menu("Edit", "Go to definition");
          const localTarget = `${request.path}:3:5`;
          const call = "local_total(2)";
          await scrollToCall();
          await field.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
          await expect.poll(async () => (await field.inputValue()).includes(call)).toBe(true);
          await select(call, 2, 7, "backward");
          const originalState = await state();
          expect(originalState.top).toBeGreaterThan(0);
          expect(originalState.direction).toBe("backward");
          await go();
          await expect.poll(async () => {
            if (!delayed && !/Searching/.test(await status.innerText())) { await close(); await go(); }
            return !!delayed;
          }, { timeout: 20_000 }).toBe(true);
          await select(call, 4);
          delayed();
          await expect(status).toContainText("Source or cursor changed");
          await expect(panel.getByRole("button", { name: localTarget, exact: true })).toHaveCount(0);
          await close();

          await select(call, 2, 7, "backward");
          await go();
          const local = panel.getByRole("button", { name: localTarget, exact: true });
          await expect(local).toBeEnabled();
          await panel.getByRole("button", { name: `Peek at ${localTarget}`, exact: true }).click();
          await expect(panel.getByLabel(`Source near ${localTarget}`)).toContainText("def local_total(amount: int) -> int:");
          expect(await state()).toEqual(originalState);
          await local.click();
          await expect.poll(async () => (await state()).top).toBeLessThan(originalState.top);
          const definition = await state();
          expect(definition.start).toBe(request.source.indexOf("local_total"));
          expect(definition.end).toBe(definition.start);

          await menu("Edit", "Navigate back");
          await expect.poll(state).toEqual(originalState);
          await menu("Edit", "Navigate forward");
          await expect.poll(state).toEqual(definition);
          await menu("Edit", "Navigate back");
          await expect.poll(state).toEqual(originalState);
          expect(await field.evaluate((input, previous) => input === previous, original)).toBe(true);

          await menu("Edit", "Find usages");
          await expect(panel.getByRole("button", { name: localTarget, exact: true })).toBeVisible();
          await expect(status).toContainText("2 locations");
          await close();
          page.once("dialog", dialog => dialog.accept("local_total"));
          await menu("Edit", "Search workspace symbols");
          await expect(panel.getByRole("button", { name: `local_total · ${localTarget}`, exact: true })).toBeVisible();
          await close();

          await select("print(value)", "print(".length + 2);
          const crossOrigin = await state();
          await go();
          await panel.getByRole("button", { name: `${request.target}:1:13`, exact: true }).click();
          const target = rustField(request.target);
          await expect(target).toHaveValue("prefix = 0; value = 42\n");
          await expect.poll(() => target.evaluate(input => input.selectionStart)).toBe(12);
          await menu("Edit", "Navigate back");
          await expect.poll(state).toEqual(crossOrigin);
          expect(await field.evaluate((input, previous) => input === previous, original)).toBe(true);

          // A same-file departure becomes stale after native input changes that draft.
          await select(call, 3);
          await go();
          await local.click();
          await expect.poll(() => field.evaluate(input => input.selectionStart)).toBe(definition.start);
          await page.keyboard.insertText("draft_");
          const changed = request.source.replace("def local_total", "def draft_local_total");
          const edited = await state(changed);
          await menu("Edit", "Navigate back");
          const viewMenu = page.locator("nav").getByText("View", { exact: true });
          await viewMenu.click();
          await expect(workspaceStatus()).toContainText("The recorded editor source changed.");
          await viewMenu.click();
          const editMenu = page.locator("nav").getByText("Edit", { exact: true });
          await editMenu.click();
          await expect(page.getByRole("button", { name: "Navigate back", exact: true })).toBeEnabled();
          await editMenu.click();
          expect(await state(changed)).toEqual(edited);

          await page.getByRole("button", { name: request.implementationPath, exact: true }).click();
          const cpp = rustField(request.implementationPath);
          await expect(cpp).toHaveValue(request.implementationSource);
          const cppInstance = await cpp.elementHandle();
          const callSite = request.implementationSource.lastIndexOf("area") + 1;
          await cpp.evaluate((element, position) => {
            element.focus();
            element.setSelectionRange(position, position);
            element.dispatchEvent(new Event("select"));
          }, callSite);
          const implementation = panel.getByRole("button", { name: `${request.implementationPath}:2:29`, exact: true });
          await menu("Edit", "Find implementations");
          await expect.poll(async () => {
            if (await implementation.isVisible()) return true;
            if (!/Searching/.test(await status.innerText())) { await close(); await menu("Edit", "Find implementations"); }
            return false;
          }, { timeout: 20_000 }).toBe(true);
          await implementation.click();
          const override = request.implementationSource.indexOf("area", request.implementationSource.indexOf("Square"));
          await expect.poll(() => cpp.evaluate(input => input.selectionStart)).toBe(override);
          await menu("Edit", "Preview formatting");
          const review = page.getByRole("dialog", { name: "Workspace change preview" });
          await review.getByRole("button", { name: "Prepare formatting", exact: true }).click();
          const apply = review.getByRole("button", { name: "Apply to source drafts", exact: true });
          await expect(apply).toBeVisible();
          await expect(cpp).toHaveValue(request.implementationSource);
          await apply.click();
          const formatted = "struct Shape {\n  virtual int area() = 0;\n};\n"
            + "struct Square : Shape {\n  int area() override { return 9; }\n};\n"
            + "int draw(Shape &shape) { return shape.area(); }\n";
          await expect(cpp).toHaveValue(formatted);
          expect(await cpp.evaluate((input, previous) => input === previous, cppInstance)).toBe(true);

          value = { providers: ["basedpyright", "clangd"], implementation: true, reviewedFormatting: true, formatted, localPeek: true, delayedDefinitionRetired: true,
            localHistoryRestored: true, crossFileHistoryRestored: true, staleHistoryRefused: true,
            usages: true, workspaceSymbols: true, originalState, definition, crossOrigin, edited };
          break;
        }
        case "rust-hover": {
          await page.close();
          page = await browser.newPage({ viewport: { width: 1100, height: 750 }, hasTouch: true });
          let releaseHover, holdHover = true;
          const decode = message => typeof message !== "string" && message[0] === 2
            ? JSON.parse(message.subarray(1).toString()) : undefined;
          await page.routeWebSocket(/.*/, route => {
            const server = route.connectToServer(), reads = new Set();
            route.onMessage(message => {
              const frame = decode(message);
              if (frame?.method === "textDocument/hover") reads.add(frame.id);
              server.send(message);
            });
            server.onMessage(message => {
              const frame = decode(message);
              if (frame?.method === "textDocument/publishDiagnostics" && frame.params.uri.endsWith("/" + request.overlapPath)) {
                const diagnostic = frame.params.diagnostics.find(item => item.data?.hickory?.source_hash);
                if (diagnostic) {
                  // The engine proves this Markdown revision. Add a controlled
                  // reading beside its first equation to exercise mixed actions.
                  frame.params.diagnostics.push({ ...diagnostic, message: "Controlled equation-row diagnostic",
                    range: { start: { line: 0, character: 5 }, end: { line: 0, character: 10 } } });
                  route.send(Buffer.concat([Buffer.from([2]), Buffer.from(JSON.stringify(frame))]));
                  return;
                }
              }
              if (frame && reads.delete(frame.id) && holdHover && frame.result) {
                holdHover = false;
                releaseHover = () => route.send(message);
              } else route.send(message);
            });
          });
          const url = new URL(request.url);
          url.searchParams.set("source-editor", "rust");
          await observeRustEditor();
          await page.goto(url.href);
          await page.waitForFunction(() => window.rustEditorInstantiated === true);
          await page.getByRole("button", { name: request.path, exact: true }).click();
          const field = page.getByRole("textbox", { name: request.path, exact: true }).and(page.locator("textarea.rust-editor-field"));
          await expect(field).toHaveValue(request.source);
          const original = await field.elementHandle();
          const select = (start, end = start) => field.evaluate((input, [from, to]) => {
            input.focus();
            input.setSelectionRange(from, to);
            input.dispatchEvent(new Event("select"));
          }, [start, end]);
          const state = () => field.evaluate(input => {
            const viewport = input.closest(".rust-editor");
            return { range: [input.selectionStart, input.selectionEnd], focus: input === document.activeElement,
              width: viewport.clientWidth, height: viewport.clientHeight, top: viewport.scrollTop };
          });
          const hover = page.getByRole("region", { name: "Source information" });
          const preview = page.getByRole("dialog", { name: "Workspace change preview" });
          const first = request.source.indexOf("}", request.source.indexOf("return box.value"));
          const second = request.source.indexOf("}", request.source.indexOf("return box.count"));
          const mark = offset => page.locator(`.simple-rust-diagnostic[data-start="${offset}"]`).first();
          await expect(mark(first)).toBeVisible({ timeout: 20_000 });
          await expect(mark(second)).toBeVisible();
          const symbol = request.source.indexOf("int value") + 5;
          await select(symbol, symbol + 3);
          const baseline = await state();
          await field.press("Shift+F1");
          await expect.poll(() => !!releaseHover).toBe(true);
          await select(first);
          releaseHover();
          await field.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
          await expect(hover).toHaveCount(0);

          await select(symbol, symbol + 3);
          await field.press("Shift+F1");
          await expect(hover).toContainText("The value in cents.");
          expect(await state()).toEqual(baseline);
          await field.press("Escape");
          await page.locator("nav").getByText("Edit", { exact: true }).tap();
          await page.getByRole("button", { name: "Language tools", exact: true }).tap();
          await expect(hover).toContainText("The value in cents.");
          expect(await state()).toEqual(baseline);
          await field.press("Escape");
          const at = await mark(first).boundingBox();
          await page.mouse.move(at.x + at.width / 4, at.y + at.height / 2);
          await expect(hover).toContainText("after return statement");
          expect(await state()).toEqual(baseline);
          await field.press("Escape");
          const gutter = line => page.getByRole("button", { name: `Diagnostics on line ${line}`, exact: true });
          const firstLine = request.source.slice(0, first).split("\n").length;
          const secondLine = request.source.slice(0, second).split("\n").length;
          const firstGutter = gutter(firstLine), secondGutter = gutter(secondLine);
          const beforePositions = [await firstGutter.boundingBox(), await secondGutter.boundingBox()];
          // The same targets support native touch and keyboard activation of the right rail.
          await firstGutter.tap();
          await expect(hover).toContainText("after return statement");
          await expect(firstGutter).toHaveAttribute("aria-expanded", "true");
          expect(await state()).toEqual(baseline);
          expect([await firstGutter.boundingBox(), await secondGutter.boundingBox()]).toEqual(beforePositions);
          await firstGutter.tap();
          await expect(hover).toHaveCount(0);
          await firstGutter.press("Enter");
          await expect(hover).toBeFocused();
          await page.keyboard.press("Escape");
          await expect(firstGutter).toBeFocused();
          await select(symbol, symbol + 3);
          await firstGutter.tap();
          await hover.getByRole("button", { name: "Review quick fixes" }).tap();
          await preview.getByRole("button", { name: "Prepare provider actions" }).click();
          await expect(preview.getByText("Preferred", { exact: true })).toBeVisible();
          await preview.getByRole("button", { name: "insert ';'", exact: true }).click();
          await expect(preview.getByRole("button", { name: "Apply to source drafts" })).toBeVisible();
          await expect(field).toHaveValue(request.source);
          await preview.getByRole("button", { name: "Apply to source drafts" }).click();
          const draft = request.source.replace("return box.value", "return box.value;");
          await expect(field).toHaveValue(draft);
          await preview.getByRole("button", { name: "Close change preview" }).click();
          expect(await field.evaluate((input, previous) => input === previous, original)).toBe(true);
          await expect(mark(first)).toHaveCount(0);
          await expect(mark(second + 1)).toBeVisible();
          expect(await state()).toEqual(baseline);

          await select(second + 1);
          await field.press("Shift+F1");
          await expect(hover).toContainText("after return statement");
          await field.press("Tab");
          await expect(hover.getByRole("button", { name: "Review quick fixes" })).toBeFocused();
          await page.keyboard.press("Enter");
          await preview.getByRole("button", { name: "Prepare provider actions" }).click();
          await preview.getByRole("button", { name: "insert ';'", exact: true }).click();
          const apply = preview.getByRole("button", { name: "Apply to source drafts" });
          await expect(apply).toBeVisible();
          await select(0);
          await page.keyboard.insertText("// draft\n");
          await apply.click();
          await expect(preview.getByRole("status")).toContainText("changed");
          await expect(field).toHaveValue("// draft\n" + draft);
          await preview.getByRole("button", { name: "Close change preview" }).click();
          await page.getByRole("button", { name: request.overlapPath, exact: true }).click();
          const document = page.getByRole("textbox", { name: request.overlapPath, exact: true }).and(page.locator("textarea.rust-editor-field"));
          await expect(document).toHaveValue(request.overlapSource);
          const overflow = page.getByRole("button", { name: "More gutter actions on line 1", exact: true });
          const following = page.getByRole("button", { name: "Preview equation on line 2", exact: true });
          await expect(overflow).toBeVisible({ timeout: 20_000 });
          const followingBefore = await following.boundingBox();
          const editorBefore = await document.boundingBox();
          await overflow.tap();
          const grid = page.getByRole("dialog", { name: "More gutter actions", exact: true });
          await expect(grid.getByRole("button", { name: /^Preview equation/ })).toHaveCount(2);
          await grid.getByRole("button", { name: "Diagnostics", exact: true }).tap();
          await expect(hover).toContainText("Controlled equation-row diagnostic");
          await expect(grid).toBeHidden();
          expect(await following.boundingBox()).toEqual(followingBefore);
          expect(await document.boundingBox()).toEqual(editorBefore);
          await expect(document).toHaveValue(request.overlapSource);
          await overflow.tap();
          await expect(hover).toBeHidden();

          value = { provider: "clangd", delayedHoverRetired: true, firstFix: "insert missing semicolon", preferred: true,
            subsequentFixRefused: true, editorRetained: true, touchGutter: true, touchMenu: true, gutterKeyboardFocus: true, sharedOverflow: true, before: request.source, after: "// draft\n" + draft };
          break;
        }
        case "rust-inline-reading": {
          let held, holding = true;
          const decode = message => typeof message !== "string" && message[0] === 2
            ? JSON.parse(message.subarray(1).toString()) : undefined;
          await page.routeWebSocket(/.*/, route => {
            const server = route.connectToServer();
            const semanticRequests = new Set();
            route.onMessage(message => {
              const frame = decode(message);
              if (frame?.method === "textDocument/semanticTokens/full") semanticRequests.add(frame.id);
              server.send(message);
            });
            server.onMessage(message => {
              const frame = decode(message);
              if (frame && semanticRequests.delete(frame.id) && holding && frame.result?.data?.length) {
                held = () => route.send(message);
              } else route.send(message);
            });
          });
          const url = new URL(request.url);
          url.searchParams.set("source-editor", "rust");
          await observeRustEditor();
          await page.goto(url.href);
          await page.waitForFunction(() => window.rustEditorInstantiated === true);
          await page.getByRole("button", { name: request.path, exact: true }).click();
          const field = page.getByRole("textbox", { name: request.path, exact: true }).and(page.locator("textarea.rust-editor-field"));
          await expect(field).toHaveValue(request.source);
          await field.focus();
          const original = await field.elementHandle();
          const read = () => field.evaluate(input => {
            const viewport = input.closest(".rust-editor");
            return { source: input.value, selection: [input.selectionStart, input.selectionEnd], focus: input === document.activeElement,
              top: viewport.scrollTop, width: viewport.clientWidth, height: viewport.clientHeight };
          });
          const select = (start, end = start) => field.evaluate((input, [from, to]) => {
            input.focus();
            input.setSelectionRange(from, to);
            input.dispatchEvent(new Event("select"));
          }, [start, end]);
          const hint = page.locator(".simple-rust-inlay").filter({ hasText: ": Book" }).first();
          const parameter = page.locator(".simple-rust-inlay").filter({ hasText: "amount=" }).first();
          const minimap = page.getByRole("navigation", { name: "Document minimap" });
          const semantic = page.locator('.simple-rust-semantic[data-type="class"]').filter({ hasText: "Book" }).first();
          const diagnostic = page.locator(`.simple-rust-diagnostic[data-start="${request.badOffset}"]`);
          await expect.poll(() => !!held, { timeout: 20_000 }).toBe(true);
          await expect(hint).toBeVisible({ timeout: 15_000 });
          await expect(parameter).toBeVisible({ timeout: 15_000 });
          await expect(diagnostic).toBeVisible({ timeout: 15_000 });
          await expect(minimap).toHaveAttribute("data-landmarks", request.landmarks);
          await expect(semantic).toHaveCount(0);
          await select(0);
          const baseline = await read();

          const prefix = "# draft\n";
          holding = false;
          await page.keyboard.insertText(prefix);
          await expect(semantic).toHaveAttribute("data-start", String(6 + prefix.length), { timeout: 15_000 });
          await expect(hint).toBeVisible({ timeout: 15_000 });
          await expect(minimap).toHaveAttribute("data-landmarks", request.shifted);
          held();
          await field.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
          await expect(semantic).toHaveAttribute("data-start", String(6 + prefix.length));
          expect(await field.evaluate((input, previous) => input === previous, original)).toBe(true);
          expect(await read()).toEqual({ ...baseline, source: prefix + request.source, selection: [prefix.length, prefix.length] });
          const foreground = await field.evaluate(input => getComputedStyle(input).color);
          expect(await semantic.evaluate(mark => getComputedStyle(mark).color)).not.toBe(foreground);

          const amount = prefix.length + request.source.indexOf("amount: int");
          const amountToken = page.locator(`.simple-rust-semantic[data-type="parameter"][data-start="${amount}"]`);
          const amountWarning = page.locator(`.simple-rust-diagnostic[data-start="${amount}"][data-severity="2"]`);
          await expect(amountToken).toBeVisible();
          await expect(amountWarning).toBeVisible({ timeout: 15_000 });
          expect(await amountToken.boundingBox()).toEqual(await amountWarning.boundingBox());
          await select(amount, amount + "amount".length);
          await expect(amountToken).toHaveCount(0);
          await expect(amountWarning).toBeVisible();

          await select(6 + prefix.length, 10 + prefix.length);
          await expect(page.locator(`.simple-rust-semantic[data-start="${6 + prefix.length}"]`)).toHaveCount(0);
          expect((await read()).selection).toEqual([6 + prefix.length, 10 + prefix.length]);
          await select(prefix.length);
          await expect(semantic).toHaveAttribute("data-start", String(6 + prefix.length));

          const open = prefix.length + request.source.indexOf('checkout(2') + 'checkout'.length;
          const insideString = prefix.length + request.source.indexOf('USD)') + 'USD'.length;
          const close = insideString + 2;
          const bracketMarks = () => page.locator('.simple-rust-delimiter[data-match="true"]')
            .evaluateAll(elements => elements.map(element => Number(element.dataset.start)).sort((a, b) => a - b));
          await select(open + 1);
          await expect.poll(bracketMarks).toEqual([open, close]);
          await select(insideString + 1);
          await expect(page.locator(".simple-rust-delimiter")).toHaveCount(0);
          await select(prefix.length);

          const edit = page.getByRole("navigation", { name: "Menu" }).getByText("Edit", { exact: true });
          await edit.click();
          const toggle = page.getByRole("checkbox", { name: "Show inlay hints" });
          await toggle.uncheck();
          await expect(hint).toBeHidden();
          await expect(semantic).toBeVisible();
          await toggle.check();
          await expect(hint).toBeVisible();
          await page.keyboard.press("Escape");
          await minimap.press("End");
          await expect.poll(async () => (await read()).top).toBeGreaterThan(0);
          await minimap.press("Home");
          await expect.poll(async () => (await read()).top).toBe(0);
          await field.focus();
          expect((await read()).selection).toEqual([prefix.length, prefix.length]);
          await field.press((process.platform === "darwin" ? "Meta" : "Control") + "+z");
          await expect.poll(read).toEqual(baseline);
          const rustReceipt = await read();

          url.searchParams.delete("source-editor");
          url.searchParams.set("path", request.path);
          await page.goto(url.href);
          const cm = editor(request.path);
          await cm.waitFor();
          await expect(minimap).toHaveAttribute("data-landmarks", request.landmarks, { timeout: 15_000 });
          const cmHint = page.locator(".cm-lsp-inlay").filter({ hasText: ": Book" }).first();
          await expect(cmHint).toBeVisible({ timeout: 15_000 });
          const cmNode = await cm.elementHandle();
          const cmSize = () => cm.evaluate(node => {
            const viewport = node.closest(".cm-editor").querySelector(".cm-scroller");
            return [viewport.clientWidth, viewport.clientHeight, viewport.scrollTop];
          });
          const beforeToggle = await cmSize();
          await edit.click();
          await toggle.uncheck();
          await expect(cmHint).toBeHidden();
          await toggle.check();
          await expect(cmHint).toBeVisible();
          expect(await cmSize()).toEqual(beforeToggle);
          expect(await cm.evaluate((node, previous) => node === previous, cmNode)).toBe(true);
          value = { ...rustReceipt, codeMirrorViewport: beforeToggle };
          break;
        }
        case "rust-occurrences": {
          let held, holding = false;
          const exchanges = [];
          const draftDocuments = new Map();
          const decode = message => typeof message !== "string" && message[0] === 2
            ? JSON.parse(message.subarray(1).toString()) : undefined;
          await page.routeWebSocket(/.*/, route => {
            const server = route.connectToServer();
            const pendingOuter = new Set();
            const requests = new Set();
            route.onMessage(message => {
              const frame = decode(message);
              if (request.draft && frame?.method === "textDocument/didOpen") {
                const document = frame.params.textDocument;
                if (document.uri.startsWith("hick-draft:///")) draftDocuments.set(document.uri, document.text);
              }
              if (frame?.method === "textDocument/documentHighlight") {
                requests.add(frame.id);
                exchanges.push({ id: frame.id, uri: frame.params.textDocument.uri, position: frame.params.position });
                if (holding && frame.params.position.line === request.outerLine) pendingOuter.add(frame.id);
              }
              server.send(message);
            });
            server.onMessage(message => {
              const frame = decode(message);
              if (frame && requests.delete(frame.id)) exchanges.push({ id: frame.id, result: frame.result });
              if (frame && pendingOuter.delete(frame.id)) held = () => {
                route.send(message);
                return frame.result;
              };
              else route.send(message);
            });
          });
          const url = new URL(request.url);
          if (!request.stock) {
            url.searchParams.set("source-editor", "rust");
            await observeRustEditor();
          }
          await page.goto(url.href);
          if (!request.stock) await page.waitForFunction(() => window.rustEditorInstantiated === true);
          if (request.draft) await menu("View", "Agent");
          else await page.getByRole("button", { name: request.path, exact: true }).click();
          if (request.comparison) {
            await menu("View", "Repository history");
            const history = page.getByRole("dialog", { name: "Repository history", exact: true });
            await history.getByRole("button", { name: "Compare two commits" }).click();
            await history.getByLabel("Base commit", { exact: true }).fill(request.comparison.base);
            await history.getByLabel("Target commit", { exact: true }).fill(request.comparison.target);
            await history.getByRole("button", { name: "Read comparison", exact: true }).click();
            await history.getByLabel("Changed file").selectOption(request.path);
            await history.getByRole("button", { name: "Open working file with comparison" }).click();
            await expect(history).toHaveCount(0);
          }
          const field = request.stock ? editor(request.path) : page.locator("textarea.rust-editor-field")
            .and(page.getByRole("textbox", { name: request.path, exact: true }));
          // The textarea exposes LF while range marks and the saved draft
          // retain authored UTF-16 coordinates, including CRLF.
          const display = source => source.replace(/\r\n?/g, "\n");
          const displayOffset = offset => display(request.source.slice(0, offset)).length;
          if (request.stock) await expect(field).toBeVisible();
          else await expect(field).toHaveValue(display(request.source));
          const original = await field.elementHandle();
          const state = () => request.stock ? field.evaluate(async input => {
            const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
            const { authoredSelection, authoredSource } = await import("/src/simple/SourceText.ts");
            const view = EditorView.findFromDOM(input);
            const [{ anchor, head }] = authoredSelection(view.state);
            return { source: authoredSource(view.state), selection: [anchor, head], focused: view.hasFocus,
              width: view.scrollDOM.clientWidth, height: view.scrollDOM.clientHeight, scroll: view.scrollDOM.scrollTop };
          }) : field.evaluate(input => {
            const viewport = input.closest(".rust-editor");
            return { source: input.value, selection: [input.selectionStart, input.selectionEnd], focused: document.activeElement === input,
              width: viewport.clientWidth, height: viewport.clientHeight, scroll: viewport.scrollTop };
          });
          const select = (start, end = start) => request.stock ? field.evaluate(async (input, [from, to]) => {
            const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
            const { editorOffset } = await import("/src/simple/SourceText.ts");
            const view = EditorView.findFromDOM(input);
            view.focus();
            view.dispatch({ selection: { anchor: editorOffset(view.state, from), head: editorOffset(view.state, to) } });
          }, [start, end]) : field.evaluate((input, [from, to]) => {
            input.focus();
            input.setSelectionRange(from, to);
            input.dispatchEvent(new Event("select"));
          }, [displayOffset(start), displayOffset(end)]);
          const marks = () => request.stock ? field.evaluate(async input => {
            const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
            const { authoredOffset } = await import("/src/simple/SourceText.ts");
            const view = EditorView.findFromDOM(input);
            return [...input.querySelectorAll(".cm-lsp-highlight")].map(mark => {
              const from = view.posAtDOM(mark, 0);
              const kind = mark.classList.contains("cm-lsp-highlight-write") ? "write"
                : mark.classList.contains("cm-lsp-highlight-read") ? "read" : "text";
              return [authoredOffset(view.state, from), authoredOffset(view.state, from + mark.textContent.length), kind];
            });
          }) : page.locator(".simple-rust-occurrences > span").evaluateAll(elements => elements.map(({ dataset }) =>
            [Number(dataset.from), Number(dataset.to), dataset.kind]));
          const { outer, inner } = request;
          const outerStart = outer[0][0], innerStart = inner[0][0], innerRead = inner[1][0];
          if (request.draft) {
            await field.focus();
            await field.evaluate((input, source) => {
              const clipboardData = new DataTransfer();
              clipboardData.setData("text/plain", source);
              input.dispatchEvent(new ClipboardEvent("paste", { clipboardData, bubbles: true, cancelable: true }));
            }, request.source);
            await expect.poll(async () => (await state()).source).toBe(request.source);
            await expect.poll(() => [...draftDocuments.values()]).toEqual([request.source]);
            if (request.revealDraftCode) {
              await page.getByRole("button", { name: "Edit source text", exact: true }).click();
              await expect(field).toContainText("return total");
            }
          }
          const before = await state();
          expect(before.source).toBe(request.stock ? request.source : display(request.source));
          await select(outerStart);
          try {
            await expect.poll(marks, { timeout: 5000 }).toEqual(outer);
          } catch (error) {
            // A typed selection can arrive before the child opens the
            // fence. Ask again through a new native caret position.
            await select(outerStart + 1);
            await select(outerStart);
            try {
              await expect.poll(marks, { timeout: 15_000 }).toEqual(outer);
            } catch (retry) {
              throw new Error(retry.message + "\nOccurrence requests: " + JSON.stringify(exchanges), { cause: error });
            }
          }
          await select(outerStart, outer[0][1]);
          await expect.poll(marks).toEqual([]);
          holding = true;
          await select(outerStart);
          await expect.poll(() => !!held).toBe(true);
          await select(innerStart);
          await expect.poll(marks).toEqual(inner);
          const beforeLateReply = await state();
          holding = false;
          expect(held()).toHaveLength(outer.length);
          await field.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
          expect(await marks()).toEqual(inner);
          expect(await state()).toEqual(beforeLateReply);
          await field.press(`${process.platform === "darwin" ? "Meta" : "Control"}+Alt+ArrowDown`);
          const readOffset = request.stock ? innerRead : displayOffset(innerRead);
          // Navigating an occurrence below the short composer can scroll it.
          // The delayed provider reply must leave the viewport intact.
          const withoutScroll = ({scroll: _scroll, ...reading}) => reading;
          const navigationState = request.draft ? async () => withoutScroll(await state()) : state;
          await expect.poll(navigationState).toEqual({ ...(request.draft ? withoutScroll(before) : before),
            selection: [readOffset, readOffset], focused: true });
          await expect.poll(marks).toEqual(inner);
          expect(await field.evaluate((input, previous) => input === previous, original)).toBe(true);
          if (request.comparison) {
            const line = page.getByRole("button", { name: "Inspect Git comparison on line 2", exact: true });
            const popup = page.getByRole("dialog", { name: "Git comparison on source line", exact: true });
            const beforeComparison = await state();
            const beforeLine = await line.boundingBox();
            await line.click();
            await expect(popup).toContainText("−     total = 81");
            await expect(popup).toContainText("+     total = 0");
            expect(await line.boundingBox()).toEqual(beforeLine);
            expect(await state()).toEqual(beforeComparison);
            await popup.getByRole("button", { name: "Dismiss", exact: true }).click();
            await expect(popup).toHaveCount(0);
            expect(await state()).toEqual(beforeComparison);
            await line.focus();
            await line.press("Enter");
            await expect(popup).toBeFocused();
            await popup.press("Escape");
            await expect(popup).toHaveCount(0);
            expect(await state()).toEqual(beforeComparison);

            const modifier = process.platform === "darwin" ? "Meta" : "Control";
            const apply = popup.getByRole("button", { name: /Use target .* as draft/ });
            await line.click();
            await expect(apply).toBeVisible();
            await field.press("x");
            await expect(apply).toHaveCount(0);
            await field.press(`${modifier}+z`);
            await expect.poll(state, {message: "Undo typed input"}).toEqual(beforeComparison);
            await apply.click();
            await expect.poll(async () => (await state()).source).toBe(request.comparison.source);
            await expect(field).toBeFocused();
            await field.press(`${modifier}+z`);
            await expect.poll(state, {message: "Undo target draft"}).toEqual(beforeComparison);
            await field.press(`${modifier}+Shift+z`);
            await expect.poll(async () => (await state()).source).toBe(request.comparison.source);
            await field.press(`${modifier}+z`);
            await expect.poll(state, {message: "Undo after redoing target draft"}).toEqual(beforeComparison);
            await popup.getByRole("button", { name: "Close comparison", exact: true }).click();
            await expect(line).toHaveCount(0);
            expect(await state()).toEqual(beforeComparison);
          }
          if (request.draft) {
            const [draftUri] = draftDocuments.keys();
            expect(draftUri).toMatch(/^hick-draft:\/\/\/[0-9a-f]{32}\.md$/);
            expect(exchanges.filter(exchange => exchange.position).map(exchange => exchange.uri))
              .toContain(draftUri);
            const navigated = await state();
            await select(0);
            await expect.poll(marks).toEqual([]);
            expect(await state()).toEqual({ ...navigated, selection: [0, 0] });
            value = { caret: readOffset, viewport: [navigated.width, navigated.height],
              scroll: navigated.scroll, draftUri, proseMarksCleared: true };
          }
          if (request.readOnly) {
            if (request.stock) await expect(field).toHaveAttribute("contenteditable", "false");
            else await expect(field).toHaveJSProperty("readOnly", true);
            const beforeTyping = await state();
            await field.press("x");
            expect(await state()).toEqual(beforeTyping);
            expect(await marks()).toEqual(inner);
          }
          break;
        }
        case "rust-opening-markdown": {
          await page.addInitScript(() => {
            const NativeWorker = window.Worker;
            const exact = [];
            let held = true;
            let denseDecoded = 0;
            const parse = JSON.parse;
            JSON.parse = (...args) => {
              const value = parse(...args);
              if (value?.kind === "equation" && value.source === "z_{dense}") denseDecoded++;
              return value;
            };
            window.openingRichReplies = () => exact.filter(({ data }) => data.kind === "index").length;
            window.openingRichEntries = () => exact.filter(({ data }) => data.kind === "index").map(({ data }) =>
              data.index.inlines.starts instanceof Uint32Array && data.index.inlines.bytes instanceof Uint8Array
                ? data.index.items.starts.length + data.index.inlines.starts.length : 0);
            window.openingDenseDecoded = () => denseDecoded;
            window.releaseOpeningRichReplies = () => {
              held = false;
              for (const { worker, data } of exact) worker.onmessage?.(new MessageEvent("message", { data }));
            };
            window.Worker = class extends NativeWorker {
              constructor(url, options) {
                super(url, options);
                if (!/\/RustRichWorker(?:\.ts|-[^/.]+\.js)$/.test(new URL(url, location.href).pathname)) return;
                this.addEventListener("message", event => {
                  if (held && event.data.kind !== "opening") {
                    exact.push({ worker: this, data: event.data });
                    event.stopImmediatePropagation();
                  }
                });
              }
            };
          });
          await observeRustEditor();
          const address = new URL(request.url);
          address.searchParams.set("source-editor", "rust");
          await page.goto(address.href);
          await page.waitForFunction(() => window.rustEditorInstantiated === true);
          await page.getByRole("button", { name: request.path, exact: true }).click();
          const field = page.getByRole("textbox", { name: request.path, exact: true }).and(page.locator("textarea.rust-editor-field"));
          await expect(field).toHaveValue(/^# Opening/);
          const original = await field.elementHandle();
          const tableButton = page.getByRole("button", { name: "Preview table on line 5", exact: true });
          const openingEquation = page.locator('.simple-rust-inline-equation[data-equation="a^2"] .katex');
          const table = page.getByRole("dialog", { name: "Table preview", exact: true });
          const cell = table.getByRole("gridcell", { name: "23", exact: true });
          await expect(openingEquation).toBeVisible();
          await tableButton.click();
          await expect(table.getByRole("status")).toHaveText("Read-only preview while the full document is scanned.");
          await table.getByRole("cell", { name: "23", exact: true }).dblclick();
          await expect(table.locator(".table-panel__input")).toHaveCount(0);
          await expect.poll(() => page.evaluate(() => window.openingRichReplies()), { timeout: 20_000 }).toBe(1);

          await field.focus();
          await field.evaluate(node => node.setSelectionRange(2, 2));
          await page.keyboard.insertText("Revised ");
          await expect(field).toHaveValue(/^# Revised Opening/);
          await expect(table.getByRole("status")).toHaveText("Table source changed. Reopen the current table to edit.");
          await expect(table.getByRole("button", { name: "Show table source" })).toBeDisabled();
          await table.getByRole("button", { name: "Close table preview" }).click();
          await tableButton.click();
          await expect(table.getByRole("status")).toHaveText("Read-only preview while the full document is scanned.");
          await expect.poll(() => page.evaluate(() => window.openingRichReplies()), { timeout: 20_000 }).toBe(2);
          const [firstIndexCount, nextIndexCount] = await page.evaluate(() => window.openingRichEntries());
          expect(firstIndexCount).toBeGreaterThanOrEqual(40_003);
          expect(nextIndexCount).toBe(firstIndexCount);

          const view = () => field.evaluate(node => [node.selectionStart, node.selectionEnd, node.closest(".rust-editor").scrollTop]);
          const before = await view();
          await page.evaluate(() => window.releaseOpeningRichReplies());
          await expect(table.getByRole("status")).toHaveCount(0);
          await expect(cell).toBeVisible();
          expect(await view()).toEqual(before);
          await cell.dblclick();
          const edit = table.locator(".table-panel__input");
          await edit.fill("29");
          await edit.press("Enter");
          await expect(field).toHaveValue(/\| standalone \| 29 \|/);
          await table.getByRole("button", { name: "Close table preview" }).click();
          await menu("Edit", "Undo text edit");
          await expect(field).toHaveValue(/^# Revised Opening[\s\S]+\| standalone \| 23 \|/);
          expect(await field.evaluate((element, previous) => element === previous, original)).toBe(true);

          await page.locator(".rust-editor").evaluate(node => { node.scrollTop = node.scrollHeight; });
          await expect(field).toHaveValue(/Tail equation/);
          await expect(page.locator('.simple-rust-inline-equation[data-equation="t^2"] .katex')).toBeVisible({ timeout: 20_000 });
          expect(await page.evaluate(() => window.openingDenseDecoded())).toBe(0);
          await page.locator(".rust-editor").evaluate(node => {
            const field = node.querySelector("textarea");
            const line = Number.parseFloat(getComputedStyle(field).lineHeight);
            node.scrollTop = node.scrollHeight - node.clientHeight - 160 * line;
          });
          await expect(page.locator('.simple-rust-inline-equation[data-equation="z_{dense}"] .katex').first()).toBeVisible();
          expect(await page.evaluate(() => window.openingDenseDecoded())).toBeGreaterThan(0);
          break;
        }
        case "rust-inline-viewport": {
          await page.setViewportSize({ width: 650, height: 350 });
          await page.addInitScript(() => {
            const seen = new Map();
            const parse = JSON.parse;
            JSON.parse = (...args) => {
              const value = parse(...args);
              if (value?.kind === "equation") seen.set(value.source, (seen.get(value.source) ?? 0) + 1);
              return value;
            };
            window.inlinePreviewDecodes = formula => seen.get(formula) ?? 0;
          });
          await observeRustEditor();
          const address = new URL(request.url);
          address.searchParams.set("source-editor", "rust");
          address.searchParams.set("source-wrap", "prose");
          await page.goto(address.href);
          await page.waitForFunction(() => window.rustEditorInstantiated === true);
          await page.getByRole("button", { name: request.path, exact: true }).click();
          const field = page.getByRole("textbox", { name: request.path, exact: true }).and(page.locator("textarea.rust-editor-field"));
          const original = await field.elementHandle();
          const viewport = page.locator(".rust-editor");
          const equation = formula => page.locator(`.simple-rust-inline-equation[data-equation="${formula}"] .katex`);
          await expect(equation("e^2")).toBeVisible({ timeout: 10_000 });
          expect(await page.evaluate(() => window.inlinePreviewDecodes("z^2")), "The trailing formula decoded before scrolling").toBe(0);
          const earlier = await viewport.evaluate(node => {
            if (node.scrollHeight <= node.clientHeight) throw new Error("The authored line did not wrap far enough");
            node.scrollTop = node.scrollHeight;
            return window.inlinePreviewDecodes("e^2");
          });
          await expect(equation("z^2")).toBeVisible({ timeout: 10_000 });
          await expect(equation("e^2"), "The leading formula remained mounted at the tail").toHaveCount(0);
          expect(await page.evaluate(() => window.inlinePreviewDecodes("e^2"))).toBe(earlier);
          await viewport.evaluate(node => { node.scrollTop = 0; });
          await expect(equation("e^2")).toBeVisible();
          expect(await field.evaluate((node, previous) => node === previous, original)).toBe(true);
          if (request.artifacts) await page.screenshot({ path: `${request.artifacts}/typeset.png` });
          const box = await equation("e^2").boundingBox();
          expect(box).not.toBeNull();
          await page.mouse.click(box.x + box.width / 2, box.y + box.height / 2);
          await expect(equation("e^2")).toHaveCount(0);
          const clicked = await field.evaluate(node => {
            const start = node.value.indexOf("$e^2$");
            return { start, caret: node.selectionEnd, focused: document.activeElement === node };
          });
          expect(clicked.focused).toBe(true);
          expect(clicked.start).toBeGreaterThanOrEqual(0);
          expect(clicked.caret).toBeGreaterThanOrEqual(clicked.start);
          expect(clicked.caret).toBeLessThanOrEqual(clicked.start + 5);
          await field.evaluate(node => {
            const start = node.value.indexOf("$e^2$");
            node.setSelectionRange(start, start + 5, "backward");
          });
          const selected = () => field.evaluate(node => ({
            text: node.value.slice(node.selectionStart, node.selectionEnd), direction: node.selectionDirection,
          }));
          const widths = [];
          for (const width of [510, 770]) {
            await page.setViewportSize({ width, height: 350 });
            await expect.poll(() => viewport.evaluate(node => node.scrollHeight > node.clientHeight),
              { message: "The resized paragraph never published its wrapped rows" }).toBe(true);
            await expect.poll(selected).toEqual({ text: "$e^2$", direction: "backward" });
            widths.push({ width, ...await selected() });
          }
          const copied = await field.evaluate(node => {
            const data = new DataTransfer();
            const event = new ClipboardEvent("copy", { bubbles: true, cancelable: true });
            Object.defineProperty(event, "clipboardData", { value: data });
            node.dispatchEvent(event);
            return data.getData("text/plain");
          });
          expect(copied).toBe("$e^2$");
          if (request.artifacts) await page.screenshot({ path: `${request.artifacts}/selected.png` });
          await field.evaluate(node => {
            const end = node.value.indexOf("$e^2$") + 5;
            node.setSelectionRange(end, end);
          });
          await page.keyboard.insertText("β");
          await expect(field).toHaveValue(/Start \$e\^2\$β/);
          await menu("File", "Save");
          await expect(page.getByLabel("Document status").getByText("Saved", { exact: true })).toBeVisible();
          await menu("Edit", "Undo text edit");
          await expect(field).toHaveValue(/Start \$e\^2\$ /);
          expect(await field.evaluate((node, previous) => node === previous, original)).toBe(true);
          await menu("File", "Save");
          value = { clicked, widths, copied, sameNativeField: true, adjacentEditUndone: true };
          break;
        }
        case "rust-code-model-preview": {
          await observeRustEditor();
          const address = new URL(request.url);
          address.searchParams.set("source-editor", "rust");
          await page.goto(address.href);
          await page.waitForFunction(() => window.rustEditorInstantiated === true);
          await page.getByRole("button", { name: request.path, exact: true }).click();
          const source = page.getByRole("textbox", { name: request.path, exact: true }).and(page.locator("textarea.rust-editor-field"));
          await expect(source).toHaveValue(/function codeModelQuery/);
          const mounted = await source.elementHandle();
          const trigger = page.getByRole("button", { name: "Preview diagram on line 3", exact: true });
          const dialog = page.getByRole("dialog", { name: "Diagram preview", exact: true });
          const model = url => url.pathname === "/api/diagram/model";
          let upstream;
          let release;
          const hold = new Promise(resolve => { release = resolve; });
          const pending = async route => {
            const response = await route.fetch();
            upstream = { ok: response.ok(), body: await response.json() };
            await hold;
            await route.fulfill({ response });
          };
          await page.route(model, pending, { times: 1 });
          try {
            await trigger.click();
            await expect.poll(() => upstream, { timeout: 30000 }).toBeDefined();
            expect(upstream.ok, JSON.stringify(upstream.body)).toBe(true);
            await dialog.getByRole("button", { name: "Show diagram source", exact: true }).click();
            await expect(dialog).not.toBeAttached();
            expect(await source.evaluate(node => node.value.slice(node.selectionStart, node.selectionEnd)))
              .toMatch(/^<hick:diagram renderer="code-model">[\s\S]*<\/hick:diagram>$/);
          } finally {
            release();
          }
          await expect(dialog).not.toBeAttached();
          expect(await source.evaluate((node, before) => node === before, mounted)).toBe(true);
          await trigger.click();
          const node = dialog.getByTestId("graph-node-model");
          await expect(node.getByText("TypeScript module", { exact: true })).toBeVisible({ timeout: 30000 });
          await node.click();
          await expect(page.getByRole("textbox", { name: "model-target.ts", exact: true }).and(page.locator("textarea.rust-editor-field")))
            .toHaveValue(/export const model = 42/);
          break;
        }
        case "rust-workspace-room": {
          const require = createRequire(new URL("../apps/web/package.json", import.meta.url));
          const { Doc, createRelativePositionFromTypeIndex } = require("yjs");
          const { Awareness, encodeAwarenessUpdate } = require("y-protocols/awareness");
          const sync = require("y-protocols/sync");
          const encoding = require("lib0/encoding");
          const decoding = require("lib0/decoding");
          const WebSocket = require("ws");
          const address = new URL(request.url);
          address.searchParams.set("source-editor", "rust-room");
          async function openRoomPage(target) {
            await target.addInitScript(() => {
              for (const method of ["instantiate", "instantiateStreaming"]) {
                const original = WebAssembly[method];
                WebAssembly[method] = async (...args) => {
                  const result = await original(...args);
                  if (typeof (result.instance ?? result).exports.hick_editor_replica_open === "function") {
                    window.rustRoomReady = true;
                  }
                  return result;
                };
              }
            });
            await target.goto(address.href);
            await target.waitForFunction(() => window.rustRoomReady);
            const input = target.getByRole("textbox", { name: request.path, exact: true });
            const file = target.locator(`.file-tree button[title=${JSON.stringify(request.path)}]`);
            try {
              await expect(file.or(input).first()).toBeVisible({ timeout: 8000 });
              if (!await input.isVisible()) await file.click();
            } catch (error) {
              throw Error(`Open room tab: ${error}\n${await target.locator("body").innerText()}`);
            }
            await expect(input).toHaveValue(/^<h:doc[^\n]+\n# Room 😀\nShared row 000/);
            return input;
          }
          const isRoom = url => url.pathname === "/api/ws" && url.searchParams.get("doc")?.startsWith("doc:");
          const pending = [];
          let holding = true;
          let closed = 0;
          let connections = 0;
          let endpoint;
          await page.routeWebSocket(isRoom, client => {
            connections++;
            endpoint = client.url();
            const server = client.connectToServer();
            server.onMessage(message => holding ? pending.push(() => client.send(message)) : client.send(message));
            server.onClose(() => { closed++; client.close(); });
            client.onClose(() => { closed++; server.close(); });
          });
          const writes = [];
          page.on("request", entry => {
            if (entry.method() === "PUT" && new URL(entry.url()).pathname.startsWith("/api/source-history/")) writes.push(entry.url());
          });
          const isTypesetter = url => /\/katex[^/]*\.js$/.test(url.pathname);
          let typesetterRequested = false;
          let releaseTypesetter;
          const typesetterGate = new Promise(resolve => { releaseTypesetter = resolve; });
          const holdTypesetter = async route => {
            typesetterRequested = true;
            await typesetterGate;
            await route.continue().catch(() => { /* The tab may have closed. */ });
          };
          await page.route(isTypesetter, holdTypesetter);
          const first = await openRoomPage(page);
          await expect(first).not.toBeEditable();
          await first.focus();
          await page.keyboard.insertText("blocked");
          await expect(first).toHaveValue(/^<h:doc[^\n]+\n# Room 😀\nShared row 000/);
          const original = await first.elementHandle();
          holding = false;
          for (const release of pending) release();
          await expect(first).toBeEditable();
          expect(await first.evaluate((element, original) => element === original, original)).toBe(true);
          const lineOf = text => request.source.slice(0, request.source.indexOf(text)).split("\n").length;
          const equations = page.getByRole("button", { name: `Equations on line ${lineOf("Compare")}`, exact: true });
          const geometry = () => first.evaluate(element => {
            const { x, y, width, height } = element.getBoundingClientRect();
            return { x, y, width, height, top: element.closest(".rust-editor").scrollTop };
          });
          await expect(equations).toBeVisible();
          const priorGeometry = await geometry();
          const inline = page.locator('.simple-rust-inline-equation[data-equation="x^2"]');
          const bold = page.locator('.simple-rust-mark[data-style="strong"]').filter({ hasText: "bold" });
          const italic = page.locator('.simple-rust-mark[data-style="em"]').filter({ hasText: "quiet" });
          const code = page.locator('.simple-rust-mark[data-style="code"]').filter({ hasText: "$literal$" });
          try {
            await expect.poll(() => typesetterRequested).toBe(true);
            await expect(inline).toBeHidden();
            await expect(bold).toBeVisible();
            await expect(italic).toBeVisible();
            await expect(code).toBeVisible();
            await page.getByRole("button", { name: "Preview table on line " + lineOf("| Name |"), exact: true }).click();
            const earlyGrid = page.getByRole("dialog", { name: "Table preview", exact: true });
            await expect(earlyGrid.getByRole("gridcell", { name: "café", exact: true })).toBeVisible();
            await earlyGrid.getByRole("button", { name: "Close table preview", exact: true }).click();
          } finally {
            releaseTypesetter();
            await page.unroute(isTypesetter, holdTypesetter);
          }
          const marked = await bold.boundingBox();
          if (!marked) throw Error("Bold text has no visible source rectangle.");
          await page.mouse.click(marked.x + marked.width / 2, marked.y + marked.height / 2);
          await expect(bold).toBeHidden();
          expect(await first.evaluate(element => {
            const start = element.value.indexOf("**bold**");
            return element.selectionStart >= start && element.selectionStart <= start + "**bold**".length;
          })).toBe(true);
          await first.press("Home");
          await expect(bold).toBeVisible();
          expect(await geometry()).toEqual(priorGeometry);
          await expect(inline.locator(".katex")).toBeVisible();
          const projected = await inline.boundingBox();
          if (!projected) throw Error("Inline equation has no visible source rectangle.");
          await page.mouse.click(projected.x + projected.width / 2, projected.y + projected.height / 2);
          await expect(inline).toBeHidden();
          expect(await first.evaluate(element => {
            const start = element.value.indexOf("$x^2$");
            return element.selectionStart >= start && element.selectionStart <= start + "$x^2$".length;
          })).toBe(true);
          await first.press("Home");
          await expect(inline.locator(".katex")).toBeVisible();
          expect(await geometry()).toEqual(priorGeometry);
          await equations.click();
          const preview = page.getByRole("dialog", { name: "Equations", exact: true });
          await expect(preview.getByRole("button", { name: /^Preview equation [0-9]+$/ })).toHaveCount(2);
          await preview.getByRole("button", { name: "Preview equation 1", exact: true }).click();
          await expect(preview.getByRole("math", { name: "x^2", exact: true }).locator(".katex")).toBeVisible();
          expect(await geometry()).toEqual(priorGeometry);
          await preview.getByRole("button", { name: "Show equation source", exact: true }).click();
          expect(await first.evaluate(element => element.value.slice(element.selectionStart, element.selectionEnd))).toBe("$x^2$");
          await expect(preview).not.toBeAttached();
          await expect(page.getByRole("button", { name: `Preview equation on line ${lineOf("$fenced$")}`, exact: true })).toHaveCount(0);
          const block = page.locator('.simple-rust-block-equation[data-equation*="z^2"]');
          const dollars = page.locator('.simple-rust-block-equation[data-equation*="w^2"]');
          const mixed = page.locator('.simple-rust-block-equation[data-equation="v^2"]');
          await expect(block.locator(".katex-display")).toBeVisible();
          await expect(dollars.locator(".katex-display")).toBeVisible();
          await expect(mixed).toBeHidden();
          const beforeBlock = await geometry();
          const box = await block.boundingBox();
          if (!box) throw Error("Display equation has no visible source rows.");
          expect(box.height).toBe(54);
          await page.mouse.click(box.x + 8, box.y + 27);
          await expect(block).toBeHidden();
          expect(await first.evaluate(element => {
            const body = element.value.indexOf("z^2");
            return element.selectionStart >= body && element.selectionStart <= body + 3;
          })).toBe(true);
          await first.press("ArrowUp");
          await first.press("ArrowUp");
          await expect(block.locator(".katex-display")).toBeVisible();
          expect(await geometry()).toEqual(beforeBlock);
          await page.getByRole("button", { name: `Preview equation on line ${lineOf("<h:math>")}`, exact: true }).click();
          await expect(preview.getByRole("math", { name: /z\^2/ }).locator(".katex")).toBeVisible();
          await page.keyboard.press("Escape");
          await expect(preview).not.toBeAttached();
          const peer = new Doc();
          const source = peer.getText("source");
          const awareness = new Awareness(peer);
          const wire = new WebSocket(endpoint, { origin: address.origin });
          function send(write) {
            const packet = encoding.createEncoder();
            encoding.writeUint8(packet, 0);
            encoding.writeVarUint(packet, 0);
            write(packet);
            wire.send(encoding.toUint8Array(packet));
          }
          wire.on("error", () => { /* A missing connection fails the sync assertion. */ });
          wire.on("open", () => send(packet => sync.writeSyncStep1(packet, peer)));
          wire.on("message", frame => {
            if (frame[0] !== 0) return;
            const message = decoding.createDecoder(frame.subarray(1));
            while (decoding.hasContent(message)) {
              const kind = decoding.readVarUint(message);
              if (kind === 1) { decoding.readVarUint8Array(message); continue; }
              if (kind !== 0) return;
              const reply = encoding.createEncoder();
              sync.readSyncMessage(message, reply, peer, wire);
              if (encoding.length(reply)) send(packet => encoding.writeUint8Array(packet, encoding.toUint8Array(reply)));
            }
          });
          let receivedEdits = 0;
          peer.on("update", (update, origin) => {
            if (origin === wire) receivedEdits++;
            else send(packet => sync.writeUpdate(packet, update));
          });
          try {
            await expect.poll(() => source.toString()).toBe(request.source);
            await first.press("Home");
            await expect(inline.locator(".katex")).toBeVisible();
            const point = createRelativePositionFromTypeIndex(source, source.toString().indexOf("$x^2$") + 2);
            const publishPeerCaret = state => {
              awareness.setLocalState(state);
              const packet = encoding.createEncoder();
              encoding.writeUint8(packet, 0);
              encoding.writeVarUint(packet, 1);
              encoding.writeVarUint8Array(packet, encodeAwarenessUpdate(awareness, [peer.clientID]));
              wire.send(encoding.toUint8Array(packet));
            };
            publishPeerCaret({ cursor: { anchor: point, head: point } });
            await expect(inline).toBeHidden();
            publishPeerCaret(null);
            await expect(inline.locator(".katex")).toBeVisible();
            const blockPoint = createRelativePositionFromTypeIndex(source, source.toString().indexOf("z^2") + 1);
            publishPeerCaret({ cursor: { anchor: blockPoint, head: blockPoint } });
            await expect(block).toBeHidden();
            publishPeerCaret(null);
            await expect(block.locator(".katex-display")).toBeVisible();
            const tablePreview = page.getByRole("dialog", { name: "Table preview", exact: true });
            const editCell = async (before, after) => {
              await tablePreview.getByRole("gridcell", { name: before, exact: true }).dblclick();
              const field = tablePreview.locator(".table-panel__input");
              await field.fill(after);
              await field.press("Enter");
              await expect(tablePreview.getByRole("gridcell", { name: after, exact: true })).toBeVisible();
            };
            const tableGeometry = await geometry();
            await page.getByRole("button", { name: `Preview table on line ${lineOf("| Name |")}`, exact: true }).click();
            await expect(tablePreview.getByTestId("table-panel")).toBeVisible();
            expect(await geometry()).toEqual(tableGeometry);
            await editCell("7", "9");
            await editCell("café", "équipe");
            const afterMarkdown = request.source.replace("| café | 7 |", "| équipe | 9 |");
            await expect.poll(() => source.toString()).toBe(afterMarkdown);
            await tablePreview.getByRole("gridcell", { name: "équipe", exact: true }).dblclick();
            const draft = tablePreview.locator(".table-panel__input");
            await draft.fill("stale draft");
            const count = source.toString().indexOf("| équipe | 9 |") + "| équipe | ".length;
            peer.transact(() => { source.delete(count, 1); source.insert(count, "11"); });
            await expect(tablePreview.getByText("Table source changed. Reopen the current table to edit.", { exact: true })).toBeVisible();
            await draft.press("Enter");
            const afterPeer = afterMarkdown.replace("| équipe | 9 |", "| équipe | 11 |");
            expect(source.toString()).toBe(afterPeer);
            await tablePreview.getByRole("button", { name: "Close table preview", exact: true }).click();
            await page.getByRole("button", { name: `Preview table on line ${lineOf("<h:table")}`, exact: true }).click();
            await editCell("8", "10");
            const tableEdited = afterPeer.replace("score,8", "score,10");
            await expect.poll(() => source.toString()).toBe(tableEdited);
            await tablePreview.getByRole("button", { name: "Close table preview", exact: true }).click();
            const selectHeading = input => {
              const offset = input.value.indexOf("Room 😀");
              input.setSelectionRange(offset, offset);
            };
            await first.focus();
            await first.evaluate(selectHeading);
            await page.keyboard.insertText("Live ");
            await expect.poll(() => source.toString()).toBe(tableEdited.replace("Room 😀", "Live Room 😀"));
            const viewport = page.locator(".rust-editor");
            await viewport.evaluate(element => { element.scrollTop = 92 * 18 + 3; });
            await expect(first).toHaveValue(/Shared row 095/);
            await viewport.click({ position: { x: 35, y: 8 } });
            await first.evaluate(element => {
              const text = "Shared row 095 😀";
              const start = element.value.indexOf(text);
              element.setSelectionRange(start, start + text.length, "backward");
            });
            const before = await viewport.evaluate(element => element.scrollTop);
            expect(before).toBeGreaterThan(1600);
            await page.locator('.file-tree button[title="notes.txt"]').click();
            await expect(editor("notes.txt")).toBeEditable();
            await expect(first).not.toBeAttached();
            peer.transact(() => {
              source.insert(source.toString().indexOf("Room 😀"), "Peer ");
              source.insert(source.toString().indexOf("Shared row 002"), "Remote row 😀\r\n");
              const emoji = source.toString().indexOf("003 😀") + 4;
              source.delete(emoji, "😀".length);
              source.insert(emoji, "🐝β");
              const selectedText = "Shared row 095 😀";
              const selected = source.toString().indexOf(selectedText);
              source.insert(selected + selectedText.length, "]");
              source.insert(selected, "[");
            });
            const expected = tableEdited.replace("Room 😀", "Live Peer Room 😀")
              .replace("Shared row 002", "Remote row 😀\r\nShared row 002")
              .replace("003 😀", "003 🐝β").replace("Shared row 095 😀", "[Shared row 095 😀]");
            // Observe the engine's real disk read before showing the tab again.
            const id = new URL(endpoint).searchParams.get("doc").slice(4);
            await expect.poll(async () => {
              const response = await page.request.get(new URL(`/api/docs/${id}`, address).href);
              return (await response.json()).source;
            }).toBe(expected);
            await page.getByRole("tab", { name: request.path, exact: false }).click();
            expect(await first.evaluate((element, original) => element === original, original)).toBe(true);
            expect(await first.evaluate(element => ({
              text: element.value.slice(element.selectionStart, element.selectionEnd),
              direction: element.selectionDirection,
              top: element.closest(".rust-editor").scrollTop,
            }))).toEqual({ text: "Shared row 095 😀", direction: "backward", top: before + 18 });
            await expect(page.getByLabel("Document status").getByText("Live room · saved", { exact: true })).toBeVisible();
            // Undo the local heading after a peer edits that same line while the tab is detached.
            const beforeReplay = receivedEdits;
            await menu("Edit", "Undo text edit");
            await expect.poll(() => source.toString()).toBe(expected.replace("Live Peer Room", "Peer Room"));
            expect(receivedEdits).toBe(beforeReplay + 1);
            await menu("Edit", "Redo text edit");
            await expect.poll(() => source.toString()).toBe(expected);
            expect(receivedEdits).toBe(beforeReplay + 2);
            const shortcut = process.platform === "darwin" ? "Meta" : "Control";
            const priorUpdates = receivedEdits;
            await first.press(`${shortcut}+f`);
            const find = page.getByRole("dialog", { name: "Find in document" });
            const query = find.getByRole("textbox", { name: "Find", exact: true });
            await query.fill("Shared row 01");
            await find.getByRole("textbox", { name: "Replace", exact: true }).fill("Grouped 🐝 row 01");
            await find.getByRole("button", { name: "Replace all", exact: true }).click();
            await expect(find.getByRole("status")).toHaveText("Replaced 10 matches.");
            await expect.poll(() => source.toString()).toBe(expected.replaceAll("Shared row 01", "Grouped 🐝 row 01"));
            expect(receivedEdits).toBe(priorUpdates + 1);
            await query.press("Escape");
            await first.press(`${shortcut}+z`);
            await expect.poll(() => source.toString()).toBe(expected);
            expect(receivedEdits).toBe(priorUpdates + 2);

            // A peer can still write inside a grouped replacement. Undo must keep that peer's text.
            const unit = "⟿🐝", run = unit.repeat(256), replacementRun = "é".repeat(256);
            const runAt = expected.indexOf("Live Peer Room");
            const withRun = expected.slice(0, runAt) + run + expected.slice(runAt);
            peer.transact(() => source.insert(runAt, run));
            await viewport.evaluate(element => { element.scrollTop = 0; });
            await expect(first).toHaveValue(/⟿🐝⟿🐝/);
            const beforeDense = receivedEdits;
            await first.press(`${shortcut}+f`);
            await query.fill(unit);
            await find.getByRole("textbox", { name: "Replace", exact: true }).fill("é");
            await find.getByRole("button", { name: "Replace all", exact: true }).click();
            await expect(find.getByRole("status")).toHaveText("Replaced 256 matches.");
            await expect.poll(() => source.toString()).toBe(withRun.replace(run, replacementRun));
            expect(receivedEdits).toBe(beforeDense + 1);
            const peerMarker = "🧵";
            peer.transact(() => source.insert(runAt + 128, peerMarker));
            await expect(first).toHaveValue(/é🧵é/);
            await query.press("Escape");
            await first.press(`${shortcut}+z`);
            await expect.poll(() => source.toString().replace(peerMarker, "")).toBe(withRun);
            expect(source.toString()).toContain(peerMarker);
            expect(receivedEdits).toBe(beforeDense + 2);
            peer.transact(() => {
              source.delete(source.toString().indexOf(peerMarker), peerMarker.length);
              source.delete(runAt, run.length);
            });
            expect(source.toString()).toBe(expected);
            await expect(page.getByLabel("Document status").getByText("Live room · saved", { exact: true })).toBeVisible();
            await page.keyboard.press(process.platform === "darwin" ? "Meta+s" : "Control+s");
            expect(writes).toHaveLength(0);
            await viewport.evaluate(element => { element.scrollTop = element.scrollHeight; });
            await expect(first).toHaveValue(/Tail equation/);
            await expect(page.locator('.simple-rust-inline-equation[data-equation="t^2"] .katex')).toBeVisible();
            await page.getByRole("button", { name: `Close ${request.path}`, exact: true }).click();
            await expect(first).not.toBeAttached();
            await expect.poll(() => closed).toBeGreaterThan(0);

            await page.route(url => url.pathname === `/api/docs/${id}`, async route => {
              const response = await route.fetch();
              const doc = await response.json();
              await route.fulfill({ response, json: { ...doc, save_guard: doc.save_guard + "-changed" } });
            });
            await page.locator(`.file-tree button[title=${JSON.stringify(request.path)}]`).click();
            await expect(page.getByLabel("Document status").getByText("Live room · saved source changed", { exact: true })).toBeVisible();
            await expect(first).not.toBeEditable();
            await first.focus();
            await page.keyboard.insertText("blocked");
            await viewport.evaluate(element => { element.scrollTop = 0; });
            await expect(first).toHaveValue(/# Live Peer Room 😀\nShared row 000[^\n]+\nShared row 001[^\n]+\nRemote row 😀\n/);
            expect(source.toString()).toBe(expected);
            expect(writes).toHaveLength(0);
          } finally { wire.close(); awareness.destroy(); peer.destroy(); }

          const roomsBefore = connections;
          const isRichWorker = url => /\/RustRichWorker-[^/]+\.js$/.test(url.pathname);
          let workerRequested = false;
          let releaseRichWorker;
          const richGate = new Promise(resolve => { releaseRichWorker = resolve; });
          const holdRichWorker = async route => {
            workerRequested = true;
            await richGate;
            await route.continue().catch(() => { /* The pane may have closed. */ });
          };
          await page.route(isRichWorker, holdRichWorker);
          await page.locator(`.file-tree button[title=${JSON.stringify(request.oversized)}]`).click();
          const guarded = page.getByRole("textbox", { name: request.oversized, exact: true });
          await expect(guarded).toBeEditable();
          await expect(guarded).toHaveValue(/# Oversized room 😀/);
          const field = await guarded.elementHandle();
          expect((await guarded.inputValue()).length).toBeLessThanOrEqual(32_768);
          const leading = page.locator('.simple-rust-inline-equation[data-equation="a^2"] .katex');
          try {
            await expect.poll(() => workerRequested).toBe(true);
            await expect(leading).toBeHidden();
            await expect(guarded).toBeEditable();
          } finally {
            releaseRichWorker();
            await page.unroute(isRichWorker, holdRichWorker);
          }
          await expect(leading).toBeVisible();
          const localViewport = page.locator(".rust-editor");
          await localViewport.evaluate(element => { element.scrollTop = element.scrollHeight; });
          await expect(guarded).toHaveValue(/b\^2/);
          await expect(page.locator('.simple-rust-block-equation[data-equation*="b^2"] .katex-display')).toBeVisible();
          await localViewport.evaluate(element => { element.scrollTop = 0; });
          await expect(guarded).toHaveValue(/# Oversized room 😀/);
          await page.getByRole("button", { name: "Preview table on line 6", exact: true }).click();
          const localTable = page.getByRole("dialog", { name: "Table preview", exact: true });
          await localTable.getByRole("gridcell", { name: "23", exact: true }).dblclick();
          const localCell = localTable.locator(".table-panel__input");
          await localCell.fill("29");
          await localCell.press("Enter");
          await expect(localTable.getByRole("gridcell", { name: "29", exact: true })).toBeVisible();
          await localTable.getByRole("button", { name: "Close table preview", exact: true }).click();
          const saveShortcut = process.platform === "darwin" ? "Meta" : "Control";
          await guarded.press(saveShortcut + "+z");
          await expect(guarded).toHaveValue(/\| standalone \| 23 \|/);
          await guarded.press(saveShortcut + "+Shift+z");
          await expect(guarded).toHaveValue(/\| standalone \| 29 \|/);
          expect(writes).toHaveLength(0);
          await guarded.focus();
          await guarded.evaluate(input => {
            const start = input.value.indexOf("Oversized room");
            input.setSelectionRange(start, start + "Oversized".length);
          });
          await page.keyboard.insertText("Saved oversized");
          await expect(guarded).toHaveValue(/# Saved oversized room 😀/);
          await page.keyboard.press(process.platform === "darwin" ? "Meta+s" : "Control+s");
          await expect(page.getByLabel("Document status").getByText("Saved", { exact: true })).toBeVisible({ timeout: 20_000 });
          expect(await guarded.evaluate((element, previous) => element === previous, field)).toBe(true);
          expect(connections).toBe(roomsBefore);
          expect(writes).toHaveLength(1);
          const currentUrl = new URL(new URL(writes[0]).pathname.replace("/source-history", ""), address);
          const saved = await (await page.request.get(currentUrl.href)).json();
          const refusedSource = saved.source + "x".repeat(8 * 1024 * 1024 - Buffer.byteLength(saved.source) + 1);
          const refused = await page.request.put(writes[0], { data: {
            version: 1, request_id: "e".repeat(32), save_guard: saved.save_guard, source: refusedSource,
            expected: { source: saved.source, disk: saved.source },
          } });
          expect(refused.status()).toBe(409);
          expect(await refused.text()).toContain("8 MiB limit");
          expect((await (await page.request.get(currentUrl.href)).json()).save_guard).toBe(saved.save_guard);
          break;
        }
        case "rust-startup-source": {
          const startup = await page.context().newPage();
          try {
            await startup.addInitScript(() => {
              const owner = new Promise(resolve => { window.releaseStartupOwner = resolve; });
              const rustReady = new Promise(resolve => {
                const instantiate = WebAssembly.instantiate;
                WebAssembly.instantiate = async (...args) => {
                  const result = await instantiate(...args);
                  if (typeof (result.instance ?? result).exports.hick_editor_open === "function") resolve();
                  return result;
                };
              });
              const load = window.fetch;
              window.fetch = async (resource, options) => {
                const path = new URL(resource, window.location.href).pathname;
                // Release the raw source once Rust is available, independently
                // of the tree and the later authoritative file response.
                if (path === "/api/startup-source") await rustReady;
                if (path === "/api/files") await owner;
                return load(resource, options);
              };
            });
            const address = new URL(request.url);
            address.searchParams.set("source-editor", "rust");
            address.searchParams.set("path", request.path);
            await startup.goto(address.href, { waitUntil: "domcontentloaded" });
            const input = startup.getByRole("textbox", { name: request.path, exact: true })
              .and(startup.locator("textarea.rust-editor-field"));
            await expect(input).toHaveValue(/Startup row 000/);
            await expect(input).not.toBeEditable();
            const original = await input.elementHandle();
            const readView = () => input.evaluate(node => ({
              source: node.value, start: node.selectionStart, end: node.selectionEnd,
              direction: node.selectionDirection, top: node.closest(".rust-editor").scrollTop,
            }));
            await input.focus();
            await startup.keyboard.insertText("denied");
            await expect(input).toHaveValue(/Startup row 000/);
            const viewport = startup.locator(".rust-editor");
            await viewport.evaluate(node => { node.scrollTop = 1_440; });
            await expect(input).not.toHaveValue(/^Startup row 000/);
            await input.evaluate(node => {
              const visibleRow = node.value.indexOf("Startup row 081");
              if (visibleRow < 0) throw Error("The virtual window did not reach the selected row.");
              node.setSelectionRange(visibleRow, visibleRow + 5, "backward");
            });
            const before = await readView();
            expect(before.top).toBeGreaterThan(0);
            expect(before.end - before.start).toBe(5);
            await startup.evaluate(() => window.releaseStartupOwner());
            await expect(input).toBeEditable();
            expect(await input.evaluate((node, first) => node === first, original)).toBe(true);
            expect(await readView()).toEqual(before);
            await startup.keyboard.press("Home");
            await startup.keyboard.insertText("edited");
            await expect(input).toHaveValue(/edited/);
          } finally {
            await startup.close();
          }
          break;
        }
        case "rust-workspace-source": {
          await observeRustEditor();
          let releaseWasM;
          const held = new Promise(resolve => { releaseWasM = resolve; });
          const isRustAsset = url => /\/hick_editor(?:-[0-9a-f]{20})?\.wasm$/.test(new URL(url).pathname);
          await page.route(isRustAsset, async route => {
            await held;
            await route.continue();
          });
          const location = new URL(request.url);
          location.searchParams.set("source-editor", "rust");
          await page.goto(location.href);
          await page.getByRole("button", { name: "notes.txt", exact: true }).click();
          const standard = editor("notes.txt");
          await standard.waitFor();
          const mounted = await standard.elementHandle();
          await standard.press("End");
          await page.keyboard.insertText(" unsaved");
          const wasmResponse = page.waitForResponse(response => isRustAsset(response.url()));
          releaseWasM();
          const served = await wasmResponse;
          const hashed = /\/assets\/hick_editor-[0-9a-f]{20}\.wasm$/.test(new URL(served.url()).pathname);
          if (!served.ok() || !served.headers()["content-type"]?.startsWith("application/wasm") || hashed !== request.built) {
            throw new Error("The Simple Browser server did not serve its packaged Rust editor as WebAssembly.");
          }
          await page.waitForFunction(() => window.rustEditorInstantiated === true);
          if (!await standard.evaluate((node, previous) => node === previous, mounted) || await standard.innerText() !== "before unsaved") {
            throw new Error("The late Rust module replaced the already edited source pane.");
          }
          // Standalone Markdown uses its rich rail without a room. Editing
          // and saving it still use the authored text and guarded doc route.
          const markdownPath = "rust-standalone.md";
          await page.getByRole("button", { name: markdownPath, exact: true }).click();
          const markdown = page.getByRole("textbox", { name: markdownPath, exact: true }).and(page.locator("textarea.rust-editor-field"));
          await expect(markdown).toHaveValue(/Standalone equation/);
          await expect(page.locator('.simple-rust-inline-equation[data-equation="x^2"] .katex')).toBeVisible();
          await page.getByRole("button", { name: "Preview table on line 3", exact: true }).click();
          const markdownTable = page.getByRole("dialog", { name: "Table preview" });
          await expect(markdownTable.getByRole("gridcell", { name: "café", exact: true })).toBeVisible();
          await markdownTable.getByRole("button", { name: "Close table preview", exact: true }).click();
          const mountedMarkdown = await markdown.elementHandle();
          const authoredMarkdown = await markdown.inputValue();
          await page.getByRole("button", { name: "Preview diagram on line 7", exact: true }).click();
          const diagram = page.getByRole("dialog", { name: "Diagram preview", exact: true });
          await expect(diagram.locator(".diagram-figure svg")).toBeVisible();
          await diagram.getByRole("button", { name: "Show diagram source", exact: true }).click();
          await expect(diagram).not.toBeAttached();
          expect(await markdown.evaluate(node => node.value.slice(node.selectionStart, node.selectionEnd)))
            .toBe('<hick:diagram renderer="mermaid">\nflowchart LR\nA[Compile] --> B[Run]\n</hick:diagram>');
          await page.getByRole("button", { name: "Preview diagram on line 12", exact: true }).click();
          await expect(diagram.getByTestId("graph-node-main")).toBeVisible();
          await page.keyboard.press("Escape");
          await expect(diagram).not.toBeAttached();
          await page.getByRole("button", { name: "Preview diagram on line 12", exact: true }).click();
          await diagram.getByRole("button", { name: "Add node", exact: true }).click();
          await expect(markdown).toHaveValue(/"id": "node-2"/);
          await expect(diagram).not.toBeAttached();
          await menu("Edit", "Undo text edit");
          await expect(markdown).toHaveValue(authoredMarkdown);
          expect(await markdown.evaluate((node, before) => node === before, mountedMarkdown)).toBe(true);
          await markdown.focus();
          await markdown.evaluate(node => node.setSelectionRange(0, 0));
          await page.keyboard.insertText("!");
          await expect(markdown).toHaveValue(/^!Standalone equation/);
          const guardedDocument = url => url.pathname.startsWith("/api/source-history/docs/");
          const savedDocument = response => response.request().method() === "PUT" && guardedDocument(new URL(response.url()));
          let releaseSave;
          const heldSave = new Promise(resolve => { releaseSave = resolve; });
          let captureUpload;
          const upload = new Promise(resolve => { captureUpload = resolve; });
          const holdSave = async route => {
            captureUpload(route.request());
            await heldSave;
            await route.continue();
          };
          await page.route(guardedDocument, holdSave, { times: 1 });
          const firstSave = page.waitForResponse(savedDocument);
          await menu("File", "Save");
          try {
            const request = await upload;
            const { source } = request.postDataJSON();
            expect(source).toMatch(/^!Standalone equation/);
            await expect(markdown).toBeEditable();
            await markdown.focus();
            await markdown.evaluate(node => node.setSelectionRange(0, 0));
            await page.keyboard.insertText("?");
            await expect(markdown).toHaveValue(/^\?!Standalone equation/);
            await menu("Edit", "Undo text edit");
            await expect(markdown).toHaveValue(/^!Standalone equation/);
            await menu("Edit", "Redo text edit");
            await expect(markdown).toHaveValue(/^\?!Standalone equation/);
          } finally {
            releaseSave();
          }
          const firstResponse = await firstSave;
          const firstReceipt = await firstResponse.json();
          expect(firstResponse.ok()).toBe(true);
          expect(firstReceipt.path).toBe(markdownPath);
          expect(firstReceipt.history?.outcome).toBe("published");
          await expect(page.getByRole("tab", { name: `${markdownPath} •`, exact: true })).toBeVisible();
          await expect(markdown).toHaveValue(/^\?!Standalone equation/);
          await expect.poll(async () => {
            const loaded = await page.request.get(new URL(`/api/docs/${firstReceipt.id}`, location).href);
            return (await loaded.json()).source;
          }).toMatch(/^!Standalone equation/);

          const secondSave = page.waitForResponse(savedDocument);
          await menu("File", "Save");
          const secondResponse = await secondSave;
          const secondReceipt = await secondResponse.json();
          expect(secondResponse.ok()).toBe(true);
          expect(secondReceipt.history?.outcome).toBe("published");
          await expect(page.getByRole("tab", { name: markdownPath, exact: true })).toBeVisible();

          await page.getByRole("button", { name: request.path, exact: true }).click();
          const source = page.getByRole("textbox", { name: request.path, exact: true }).and(page.locator("textarea.rust-editor-field"));
          await source.waitFor();
          if (await source.evaluate(node => node.value.length) > 4096) throw new Error("The Rust pane attached an unbounded input.");
          await source.press("End");
          await page.keyboard.insertText("!");
          if (!await source.evaluate(node => node.value.includes("🐝tail!"))) throw new Error("The Rust pane did not edit the visible tail.");
          await source.press("Shift+ArrowLeft");
          await source.press("Shift+ArrowLeft");
          const rustInput = await source.elementHandle();
          const viewState = () => source.evaluate(node => ({
            text: node.value, start: node.selectionStart, end: node.selectionEnd, direction: node.selectionDirection,
            pan: node.closest(".rust-editor").scrollLeft,
          }));
          const suspended = await viewState();
          if (suspended.start === suspended.end || suspended.direction !== "backward" || suspended.pan <= 0) {
            throw new Error(`Could not arrange a non-collapsed, horizontally panned Rust selection: ${JSON.stringify(suspended).slice(0, 120)}`);
          }
          const tab = path => page.getByRole("tab", { name: `${path} •`, exact: true });
          await tab("notes.txt").click();
          await standard.waitFor();
          if (!await standard.evaluate((node, previous) => node === previous, mounted) || await standard.innerText() !== "before unsaved") {
            throw new Error("Returning after WASM load lost the original standard editor or its unsaved draft.");
          }
          await tab(request.path).click();
          await source.waitFor();
          if (!await source.evaluate((node, previous) => node === previous, rustInput) || JSON.stringify(await viewState()) !== JSON.stringify(suspended)) {
            throw new Error("The Rust tab discarded its native input, selection or scroll when it was switched away.");
          }
          for (const name of ["rust-peer-a.txt", "rust-peer-b.txt", "rust-peer-c.txt"]) {
            await page.getByRole("button", { name, exact: true }).click();
            await page.getByRole("textbox", { name, exact: true }).and(page.locator("textarea.rust-editor-field")).waitFor();
          }
          await tab(request.path).click();
          await source.waitFor();
          if (await source.evaluate((node, previous) => node === previous, rustInput) || JSON.stringify(await viewState()) !== JSON.stringify(suspended)) {
            throw new Error("The inactive pane eviction either retained the native input or lost the saved view state.");
          }
          const restoredInput = await source.elementHandle();
          await menu("Edit", "Undo text edit");
          await expect(source).toHaveValue(/🐝tail\n?$/);
          await source.press("Meta+Shift+z");
          await expect(source).toHaveValue(/🐝tail!\n?$/);
          await source.press("Meta+z");
          await expect(source).toHaveValue(/🐝tail\n?$/);
          await menu("Edit", "Redo text edit");
          await expect(source).toHaveValue(/🐝tail!\n?$/);
          const save = page.waitForResponse(response => response.request().method() === "PUT" && new URL(response.url()).pathname === "/api/source-history/file");
          await menu("File", "Save");
          const response = await save;
          const receipt = await response.json();
          if (!response.ok() || receipt.path !== request.path || receipt.history?.outcome !== "published") {
            throw new Error(`The Rust draft did not use guarded source publication: ${response.status()} ${JSON.stringify(receipt).slice(0, 400)}`);
          }
          await page.getByRole("button", { name: `Close ${request.path}`, exact: true }).click();
          await source.waitFor({ state: "detached" });
          await page.getByRole("button", { name: request.path, exact: true }).click();
          await source.waitFor();
          if (await source.evaluate((node, previous) => node === previous, restoredInput)) throw new Error("Closing a saved tab retained its Rust input.");
          await source.press("Meta+z");
          await expect(source).toHaveValue(/🐝tail!\n?$/);

          const position = page.getByLabel("Document status").getByLabel("Editor position", { exact: true });
          const prior = await position.innerText();
          const peerName = "rust-peer-a.txt";
          const peer = page.getByRole("textbox", { name: peerName, exact: true }).and(page.locator("textarea.rust-editor-field"));
          await page.evaluate(detail => {
            window.dispatchEvent(new CustomEvent("hickory:open-location", { detail }));
          }, { path: peerName, line: 2, character: 3, expectedSource: "Peer source\r\nA🐝B tail\r\n" });
          await peer.waitFor();
          await expect(position).toHaveText("Ln 2, Col 4");
          if (!request.built) {
            const selection = await peer.evaluate(node => node.selectionStart);
            await page.evaluate(async path => {
              const { revealLine } = await import("/src/lib/revealLine.ts");
              revealLine(path, 2, 2, { source: "Peer source\r\nA🐝B tail\r\n", current: () => true });
              revealLine(path, 1, 0, { source: "obsolete content", current: () => true });
            }, peerName);
            if (await peer.evaluate(node => node.selectionStart) !== selection) throw new Error("The Rust pane applied an invalid or stale source coordinate.");
          }

          await menu("Edit", "Navigate back");
          await source.waitFor();
          await expect(position).toHaveText(prior);
          await menu("Edit", "Navigate forward");
          await peer.waitFor();
          await expect(position).toHaveText("Ln 2, Col 4");

          const findPath = "rust-find.txt";
          await page.getByRole("button", { name: findPath, exact: true }).click();
          const findSource = page.getByRole("textbox", { name: findPath, exact: true });
          await findSource.waitFor();
          const editorBox = () => findSource.locator("xpath=ancestor::div[contains(@class,'simple-rust-source-host')]").boundingBox();
          const beforeFind = await editorBox();
          await menu("Edit", "Find and replace");
          const find = page.getByRole("dialog", { name: "Find in document" });
          const query = find.getByRole("textbox", { name: "Find", exact: true });
          await expect(query).toBeFocused();
          if (JSON.stringify(await editorBox()) !== JSON.stringify(beforeFind)) throw new Error("Find changed the editor viewport.");
          const selected = () => findSource.evaluate(node => node.value.slice(node.selectionStart, node.selectionEnd));
          await query.fill("🐝Marker");
          await query.press("Enter");
          await expect.poll(selected).toBe("🐝Marker");
          await query.press("Enter");
          await expect.poll(selected).toBe("🐝marker");
          await query.press("Shift+Enter");
          await expect.poll(selected).toBe("🐝Marker");
          await query.press("Shift+Enter");
          await expect.poll(selected).toBe("🐝marker");
          await find.getByLabel("Match case").check();
          await query.press("Enter");
          await expect.poll(selected).toBe("🐝Marker");
          await find.getByRole("textbox", { name: "Replace", exact: true }).fill("🐝changed");
          const replace = find.getByRole("button", { name: "Replace match" });
          await findSource.press("Home");
          await replace.click();
          await expect(find.getByRole("status")).toHaveText("Selection changed. Find the match again.");
          await query.press("Enter");
          await expect.poll(selected).toBe("🐝Marker");
          await replace.click();
          await expect(find.getByRole("status")).toHaveText("Replaced match.");
          await expect(findSource).toHaveValue(/🐝changed/);
          await query.press("Escape");
          await expect(find).toHaveCount(0);
          await expect(findSource).toBeFocused();
          await menu("Edit", "Undo text edit");
          await expect(findSource).toHaveValue(/🐝Marker/);
          await findSource.press("Meta+f");
          await expect(query).toBeFocused();
          await query.fill("[not a regex");
          await query.press("Enter");
          await expect(find.getByRole("status")).toHaveText("No matches.");
          await query.fill("🐝Marker");
          await find.getByRole("textbox", { name: "Replace", exact: true }).fill("é");
          await find.getByRole("button", { name: "Replace all", exact: true }).click();
          await expect(find.getByRole("status")).toHaveText("Replaced 2 matches.");
          await query.press("Enter");
          await expect(find.getByRole("status")).toHaveText("No matches.");
          await query.press("Escape");
          await menu("Edit", "Undo text edit");
          await expect.poll(selected).toBe("🐝Marker");
          await findSource.press("Meta+f");
          await query.fill("🐝Marker");
          await query.press("Enter");
          await expect.poll(selected).toBe("🐝marker");
          await query.press("Enter");
          await expect.poll(selected).toBe("🐝Marker");
          await query.press("Escape");
          await menu("Edit", "Redo text edit");
          const batchSave = page.waitForResponse(response => response.request().method() === "PUT" && new URL(response.url()).pathname === "/api/source-history/file");
          await menu("File", "Save");
          const batchResponse = await batchSave;
          const batchReceipt = await batchResponse.json();
          if (!batchResponse.ok() || batchReceipt.path !== findPath || batchReceipt.history?.outcome !== "published") {
            throw new Error("The grouped replacements were not published through the guarded save route.");
          }
          await findSource.press("Meta+f");
          await find.getByLabel("Regular expression").check();
          await query.fill("^(a+)+z");
          await query.press("Enter");
          await expect(find.getByRole("status")).toHaveText("Finding…");
          await expect(find.getByRole("status")).toHaveText("The expression took too long. Try a simpler pattern.");
          await query.press("Enter");
          await expect(find.getByRole("status")).toHaveText("Finding…");
          await query.fill("é");
          await query.press("Enter");
          await expect.poll(selected).toBe("é");
          await query.press("Escape");

          const regexPath = "rust-regex.txt";
          await page.getByRole("button", { name: regexPath, exact: true }).click();
          const regexSource = page.getByRole("textbox", { name: regexPath, exact: true });
          await regexSource.waitFor();
          await menu("Edit", "Find and replace");
          await find.getByLabel("Regular expression").check();
          await query.fill("[");
          await query.press("Enter");
          await expect(find.getByRole("status")).toHaveText(/invalid regular expression/i);
          await query.fill("(?=name=)");
          await query.press("Enter");
          await expect(find.getByRole("status")).toHaveText("Match ending at line 1, column 1.");
          await query.press("Enter");
          await expect(position).toHaveText("Ln 2, Col 1");
          await query.fill("(name=12\\nname=34)");
          await query.press("Enter");
          await expect.poll(() => regexSource.evaluate(node => node.value.slice(node.selectionStart, node.selectionEnd)))
            .toBe("name=12\nname=34");
          await find.getByRole("textbox", { name: "Replace", exact: true }).fill("<$1>");
          await find.getByRole("button", { name: "Replace match", exact: true }).click();
          await expect(regexSource).toHaveValue("<name=12\nname=34>\n😀 keep\n");
          await query.press("Escape");
          await menu("Edit", "Undo text edit");
          await expect(regexSource).toHaveValue("name=12\nname=34\n😀 keep\n");
          await regexSource.press("Meta+f");
          await find.getByLabel("Regular expression").check();
          await query.fill("^name=(\\d+)$");
          await find.getByRole("textbox", { name: "Replace", exact: true }).fill("value=$1");
          await find.getByRole("button", { name: "Replace all", exact: true }).click();
          await expect(find.getByRole("status")).toHaveText("Replaced 2 matches.");
          await query.press("Escape");
          await menu("Edit", "Undo text edit");
          await expect(regexSource).toHaveValue("name=12\nname=34\n😀 keep\n");
          await menu("Edit", "Redo text edit");
          await expect(regexSource).toHaveValue("value=12\nvalue=34\n😀 keep\n");
          const regexSave = page.waitForResponse(response => response.request().method() === "PUT" && new URL(response.url()).pathname === "/api/source-history/file");
          await menu("File", "Save");
          const regexResponse = await regexSave;
          const regexReceipt = await regexResponse.json();
          if (!regexResponse.ok() || regexReceipt.path !== regexPath || regexReceipt.history?.outcome !== "published") {
            throw new Error("The regex replacements were not published through the guarded save route.");
          }

          // Both ends of this backward selection are inside occurrences in one long run.
          // Keep those source boundaries, the logical count, and the batch small.
          const densePath = "rust-dense-find.txt";
          await page.getByRole("button", { name: densePath, exact: true }).click();
          const dense = page.getByRole("textbox", { name: densePath, exact: true }).and(page.locator("textarea.rust-editor-field"));
          await expect(dense).toHaveValue(/x🐝x🐝x🐝x🐝/);
          await dense.evaluate(node => {
            const start = node.value.indexOf("x🐝");
            node.focus();
            node.setSelectionRange(start + 4, start + 10, "backward");
            window.rustReplacementBatches.length = 0;
          });
          const denseSelection = (token) => dense.evaluate((node, marker) => {
            const start = node.value.indexOf(marker);
            return [node.selectionStart - start, node.selectionEnd - start, node.selectionDirection];
          }, token);
          await menu("Edit", "Find and replace");
          await query.fill("x🐝");
          await find.getByRole("textbox", { name: "Replace", exact: true }).fill("é");
          await find.getByRole("button", { name: "Replace all", exact: true }).click();
          await expect(find.getByRole("status")).toHaveText("Replaced 350000 matches.");
          await expect.poll(() => denseSelection("é")).toEqual([2, 4, "backward"]);
          expect(await page.evaluate(() => window.rustReplacementBatches)).toEqual([3]);
          await query.press("Escape");
          await menu("Edit", "Undo text edit");
          await expect.poll(() => denseSelection("x🐝")).toEqual([4, 10, "backward"]);
          await menu("Edit", "Redo text edit");
          await expect.poll(() => denseSelection("é")).toEqual([2, 4, "backward"]);
          expect(await page.evaluate(() => window.rustReplacementBatches)).toEqual([3, 3, 3]);
          const denseSave = page.waitForResponse(response => response.request().method() === "PUT" && new URL(response.url()).pathname === "/api/source-history/file");
          await menu("File", "Save");
          expect((await (await denseSave).json()).path).toBe(densePath);
          break;
        }
        case "workspace-welcome": {
          const files = "**/api/files";
          const unavailable = route => route.abort();
          await page.route(files, unavailable);
          await page.goto(request.url);
          const welcome = page.getByRole("heading", { name: "Welcome to Hickory Docs", exact: true });
          const address = page.getByRole("textbox", { name: "Workspace server address" });
          await welcome.waitFor();
          if (await address.count() || await page.getByRole("alert").count())
            throw new Error("A blank launch should show workspace choices without an address field or a failure.");
          await page.getByRole("button", { name: "Open Remote Folder…", exact: true }).click();
          await address.fill("https://user@example.test");
          await page.getByRole("button", { name: "Connect", exact: true }).click();
          await page.getByRole("alert").getByText(/without a path or credentials/).waitFor();
          await page.getByRole("button", { name: "Back", exact: true }).click();
          if (await address.count() || await page.getByRole("alert").count())
            throw new Error("Back should return to the welcome choices.");
          const open = page.getByRole("button", { name: "Open Folder", exact: true });
          await open.click();
          await page.getByRole("alert").getByText(/Could not open the folder/).waitFor();
          await expect(address).toHaveCount(0);
          await page.unroute(files, unavailable);
          const destinations = [];
          await page.route("**/api/scaffold/templates?*", route => {
            const folder = new URL(route.request().url()).searchParams.get("folder") ?? "";
            destinations.push(folder);
            return route.fulfill({ json: {
              kind: "dotnet", image: "sdk", location: folder ? `/workspace/${folder}` : "/workspace",
              toolchains: [{ id: "dotnet", label: ".NET" }],
              templates: [{ name: "Console", short_names: ["console"], languages: ["C#"], default_language: "C#" }],
            } });
          });
          await page.route("**/api/scaffold/options?*", route => route.fulfill({ json: { options: [] } }));
          await page.route("**/api/scaffold/preview", route => route.fulfill({ json: {
            output: "Example", folder: "/workspace/src/Example", repository: null,
            needs_repository: "/workspace/src", command: "dotnet new console", message: "Create Example",
          } }));
          await expect(page.getByRole("button", { name: "New Tab", exact: true })).toBeVisible();
          await expect(page.getByRole("button", { name: "New Window", exact: true })).toBeVisible();
          await page.getByRole("button", { name: "New Project…", exact: true }).click();
          await welcome.waitFor({ state: "detached" });
          const project = page.getByRole("dialog", { name: "New Project", exact: true });
          await expect(project.getByRole("textbox", { name: "Parent folder" })).toHaveValue("/workspace");
          await project.getByRole("button", { name: "Cancel" }).click();
          const tree = page.locator(".file-tree");
          await tree.getByText("src", { exact: true }).click({ button: "right" });
          await page.getByRole("menuitem", { name: "New Project Here…" }).click();
          const parent = project.getByRole("textbox", { name: "Parent folder" });
          await expect(parent).toHaveValue("/workspace/src");
          expect(destinations).toEqual(["", "src"]);
          await project.getByRole("textbox", { name: "Project name" }).fill("Example");
          await project.getByRole("button", { name: "Preview project" }).click();
          const initialize = project.getByRole("checkbox", { name: /Initialize a Git repository/ });
          await expect(initialize).not.toBeChecked();
          await initialize.check();
          await expect(project.getByRole("button", { name: "Create and commit" })).toBeEnabled();
          await parent.fill("/workspace/other");
          await expect(initialize).toHaveCount(0);
          await project.getByRole("button", { name: "Cancel" }).click();
          const notes = tree.getByRole("button", { name: "notes.txt", exact: true });
          await expect(notes).toBeVisible();
          const picker = page.getByRole("dialog", { name: "Open Directory" });
          await menu("File", "Open Directory");
          await expect(picker.getByRole("textbox")).toHaveCount(0);
          await picker.getByRole("button", { name: "src" }).click();
          await picker.getByRole("button", { name: "nested" }).click();
          await page.keyboard.press("Escape");
          await expect(picker).toHaveCount(0);
          await expect(notes).toBeVisible();
          await menu("File", "Open Directory");
          await picker.getByRole("button", { name: "src" }).click();
          await picker.getByRole("button", { name: "nested" }).click();
          await picker.getByRole("button", { name: "Open this folder" }).click();
          await expect(notes).toHaveCount(0);
          await expect(tree.getByRole("button", { name: "readme.txt" })).toBeVisible();
          await menu("File", "Open Directory");
          await picker.getByRole("button", { name: "Up one folder" }).click();
          await picker.getByRole("button", { name: "Up one folder" }).click();
          await picker.getByRole("button", { name: "Open this folder" }).click();
          await expect(notes).toBeVisible();
          break;
        }
        case "exclusive-new-window": {
          const context = page.context();
          let windowSocket;
          await context.routeWebSocket("**/api/simple-window", route => {
            windowSocket = route.connectToServer();
          });
          const opening = context.waitForEvent("page", { timeout: 10000 });
          await menu("File", "New Window");
          const child = await opening;
          const welcome = child.getByRole("heading", { name: "Welcome to Hickory Docs", exact: true });
          const files = child.locator('[aria-label="Files"]');
          const history = child.getByRole("tab", { name: "Agent History", exact: true });
          const open = child.getByRole("button", { name: "Open Folder", exact: true });
          const choices = child.getByRole("region", { name: "Welcome to Hickory Docs" }).getByRole("button");
          await expect(welcome).toBeVisible();
          const blankChoices = await choices.allTextContents();
          await expect(files).toHaveCount(0);
          await expect(history).toHaveCount(0);
          await expect(child.getByRole("alert")).toHaveCount(0);
          await open.click();
          await expect(child.getByRole("alert")).toHaveText("That workspace is already open in another window.");
          await expect(files).toHaveCount(0);
          await expect(history).toHaveCount(0);
          await expect(editor(request.path)).toHaveText(request.draft);
          await page.close();
          page = child;
          await expect(async () => {
            if (await open.isVisible()) await open.click({ timeout: 2000 });
            await expect(files).toBeVisible({ timeout: 1000 });
          }).toPass({ timeout: 12000 });
          await expect(welcome).toBeHidden();
          await files.getByRole("button", { name: request.path, exact: true }).click();
          const draft = editor(request.path);
          await draft.fill("before reopened draft");

          // Drop the real claim socket while leaving the folder and editor running.
          await windowSocket.close();
          await expect(welcome).toBeVisible();
          await expect(choices).toHaveText(blankChoices);
          await expect(files).toBeHidden();
          await expect(draft).toBeHidden();
          await expect(async () => {
            if (await open.isVisible()) await open.click({ timeout: 2000 });
            await expect(draft).toBeVisible({ timeout: 1000 });
          }).toPass({ timeout: 12000 });
          await expect(draft).toHaveText("before reopened draft");
          break;
        }
        case "startup-held": {
          await page.close(); capabilityGates.clear(); rememberedEditors.clear();
          page = await browser.newPage({ viewport: { width: 1100, height: 750 } });
          page.setDefaultTimeout(60_000);
          for (const [name, pattern] of Object.entries(request.gates)) {
            const gate = { route: null, pattern };
            gate.handle = route => {
              if (gate.route || name === "parser" && route.request().resourceType() === "script") return route.continue();
              gate.route = route;
            };
            capabilityGates.set(name, gate);
            await page.route(pattern, gate.handle);
          }
          await page.goto(request.url, { waitUntil: "commit" }); break;
        }
        case "startup-state": {
          await editor(request.path).waitFor();
          const tree = page.locator('[aria-label="Files"]');
          value = { tabs: await page.getByRole("tab").allTextContents(),
            siblingVisible: await tree.locator(`[title=${JSON.stringify(request.sibling)}]`).isVisible(),
            outsidePresent: await tree.locator(`[title=${JSON.stringify(request.outside)}]`).count() > 0,
            readonly: await editor(request.path).getAttribute("contenteditable") === "false" };
          break;
        }
        case "capability-held": value = !!capabilityGates.get(request.name)?.route; break;
        case "workspace-status": value = await workspaceStatus().textContent(); break;
        case "agent-render-status": value = await page.locator(".agent-pane-status span[role=status]").innerText(); break;
        case "capability-release": {
          const gate = capabilityGates.get(request.name);
          if (!gate?.route) throw Error(`No held ${request.name} request`);
          const url = gate.route.request().url();
          if (request.fail) { await gate.route.abort(); await page.unroute(gate.pattern, gate.handle); }
          else {
            const response = page.waitForResponse(reply => reply.url() === url);
            await gate.route.continue(); await page.unroute(gate.pattern, gate.handle);
            const reply = await response;
            value = { status: reply.status(), body: request.read ? await reply.json() : undefined };
          }
          break;
        }
        case "capability-ui": {
          const content = editor(request.path);
          if (request.kind === "markdown") value = await content.locator(".cm-md-h1").count() > 0;
          else if (request.kind === "test") value = await sourceTestAction(request.name).count() > 0;
          else {
            const button = page.getByRole("button", { name: "Edit table as grid", exact: true });
            value = { available: await button.isEnabled(), reason: await button.getAttribute("title") };
          }
          break;
        }
        case "visible-document-line": {
          const content = editor(request.path);
          value = await content.evaluate(node => {
            const viewport = node.closest(".cm-scroller").getBoundingClientRect();
            const first = [...node.querySelectorAll(".cm-line")].find(line => line.getBoundingClientRect().bottom > viewport.top + 8);
            return first?.textContent ?? null;
          });
          break;
        }
        case "mermaid-link": {
          const node = page.locator(".diagram-figure g.node");
          await node.waitFor(); await node.dblclick(); await editor("sample.txt").waitFor();
          value = await editor("sample.txt").innerText(); break;
        }
        case "embedded-wheel": {
          const content = editor(request.path), scroller = content.locator("..");
          const panel = page.getByTestId("table-panel-scroll");
          await panel.waitFor();
          // Engage without moving the mouse, then start the wheel over prose.
          await panel.evaluate(node => node.closest(".engaged-gate").focus({ preventScroll: true }));
          await scroller.evaluate(node => { node.scrollTop = 0; });
          const box = await scroller.boundingBox(), x = box.x + 100, y = box.y + 150;
          await page.mouse.move(x, y); await page.mouse.wheel(0, 60);
          await page.waitForTimeout(120);
          const first = await scroller.evaluate(node => node.scrollTop);
          // Layout moving under a resting pointer must not transfer ownership.
          await panel.evaluate((node, y) => {
            const scroll = node.getRootNode().host.closest(".cm-scroller");
            scroll.scrollTop += node.getBoundingClientRect().top - y + 40;
          }, y);
          await page.waitForTimeout(100);
          const before = await scroller.evaluate(node => node.scrollTop);
          await page.mouse.wheel(0, 60); await page.waitForTimeout(120);
          const after = await scroller.evaluate(node => node.scrollTop);
          const nested = await panel.evaluate(node => node.scrollTop);
          await page.mouse.move(x + 2, y + 2); await page.mouse.wheel(0, 60); await page.waitForTimeout(120);
          value = { first, before, after, nested, moved: await panel.evaluate(node => node.scrollTop) }; break;
        }
        case "embedded-controls": {
          const content = editor(request.path);
          const diagram = page.locator(".rendered-diagram");
          await diagram.locator(".react-flow__node").first().waitFor();
          const height = await diagram.locator(".react-flow").evaluate(node => node.getBoundingClientRect().height);
          await page.getByRole("button", { name: "Edit source text", exact: true }).click();
          await diagram.waitFor({ state: "detached" });
          await page.getByRole("button", { name: "Render embedded content", exact: true }).click();
          await diagram.locator(".react-flow__node").first().waitFor();
          await diagram.locator('[data-testid="graph-node-a"]').dblclick();
          await editor("sample.txt").waitFor();
          value = { height, opened: await editor("sample.txt").innerText() }; break;
        }
        case "patch-editing": {
          const patchOpens = new Map(), completionTrace = [], patchErrors = [];
          let holdCompletion = false, releasedCompletion;
          if (request.providerSource) {
            page.on("pageerror", error => patchErrors.push(error.stack));
            page.on("console", message => {
              if (message.type() !== "error" || !message.text().includes("EditorView.update")) return;
              for (const value of message.args()) {
                void value.evaluate(error => error?.stack).then(stack => { if (stack) patchErrors.push(stack); });
              }
            });
            const decode = message => typeof message !== "string" && message[0] === 2
              ? JSON.parse(message.subarray(1).toString()) : undefined;
            await page.routeWebSocket(/.*/, route => {
              const server = route.connectToServer();
              const held = new Set(), requested = new Set();
              route.onMessage(message => {
                const frame = decode(message);
                const document = frame?.params?.textDocument;
                if (document?.uri.startsWith("hick-draft:///")) {
                  if (frame.method === "textDocument/didOpen") patchOpens.set(document.uri, document.text);
                  if (frame.method === "completionItem/resolve") {
                    completionTrace.push({ resolve: frame.params.label, acceptance: !!frame.params.data?.hickory_context?.expected });
                    if (holdCompletion && frame.params.data?.hickory_context?.expected) held.add(frame.id);
                  }
                  if (frame.method === "hick/completion" || frame.method === "textDocument/completion") {
                    requested.add(frame.id);
                    completionTrace.push({ position: frame.params.position, context: frame.params.context });
                  }
                }
                server.send(message);
              });
              server.onMessage(message => {
                const frame = decode(message);
                if (frame && requested.delete(frame.id)) {
                  completionTrace.push({ labels: (Array.isArray(frame.result) ? frame.result : frame.result?.items ?? [])
                    .slice(0, 10).map(item => item.label), error: frame.error });
                }
                if (frame && held.delete(frame.id) && frame.result?.label === "priceCents") releasedCompletion = () => {
                  route.send(message);
                  return frame.result;
                };
                else route.send(message);
              });
            });
            const url = new URL(request.url);
            if (request.rust) {
              url.searchParams.set("source-editor", "rust");
              await observeRustEditor();
            }
            await page.goto(url.href);
            if (request.rust) await page.waitForFunction(() => window.rustEditorInstantiated === true);
            else await page.getByRole("button", { name: request.path, exact: true }).click();
          }
          const native = page.locator("textarea.rust-editor-field").and(page.getByRole("textbox", { name: request.path, exact: true }));
          const nativeReading = () => native.evaluate(node => {
            const viewport = node.closest(".rust-editor");
            const rect = viewport.getBoundingClientRect();
            return { start: node.selectionStart, end: node.selectionEnd, width: rect.width, height: rect.height, scroll: viewport.scrollTop };
          });
          let beforePreview;
          if (request.rust) {
            await page.locator("[aria-label=Files]").getByTitle(request.path, { exact: true }).click();
            await native.waitFor();
            beforePreview = await nativeReading();
            await page.getByRole("button", { name: /^Preview patch on line / }).click();
          } else await page.getByRole("button", { name: "Render embedded content", exact: true }).click();
          const expected = "# 🐝 stable\nrender\n";
          const paired = "# 🐝 stable\nrender()\n";
          const pasted = "# 🐝 stable\nrender(1,\r\n   2,\n   3)\n";
          const undo = process.platform === "darwin" ? "Meta+z" : "Control+z";
          const redo = process.platform === "darwin" ? "Meta+Shift+z" : "Control+Shift+z";
          const patch = page.getByRole("region", { name: "Project patch editor" });
          const original = patch.getByLabel("Before this patch", { exact: true });
          const draft = patch.getByLabel("After this patch", { exact: true });
          await expect(draft).toBeEditable();
          await expect(original).toHaveAttribute("contenteditable", "false");
          const instance = await draft.elementHandle();
          const options = patch.locator('summary[aria-label="Patch options"]');
          if (request.rust) expect(await nativeReading()).toEqual(beforePreview);
          const state = () => draft.evaluate(async node => {
            const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
            const { authoredSource, authoredSelection } = await import("/src/simple/SourceText.ts");
            const { state } = EditorView.findFromDOM(node);
            return { source: authoredSource(state), selection: authoredSelection(state), focus: node === node.getRootNode().activeElement };
          });
          if (request.providerSource) {
            const source = request.providerSource;
            const before = (await state()).source;
            expect(before).toBe(source);
            await expect.poll(() => patchOpens.size).toBe(1);
            const [uri, virtual] = [...patchOpens.entries()][0];
            expect(uri).toMatch(/^hick-draft:\/\/\/[0-9a-f]{32}\.md$/);
            expect(virtual).toContain(source);
            expect(virtual).not.toContain("price = 0");
            await draft.evaluate(async (node, caret) => {
              const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
              const editor = EditorView.findFromDOM(node);
              editor.focus();
              editor.dispatch({ selection: { anchor: caret }, scrollIntoView: true });
            }, source.lastIndexOf("price = book") + "price = book".length);
            await page.keyboard.insertText(".");
            const choice = page.getByRole("option", { name: /priceCents/ });
            const selectedChoice = page.locator('.cm-tooltip-autocomplete:not(.cm-tooltip-autocomplete-disabled) [aria-selected="true"]').and(choice);

            try { await expect(choice).toBeVisible(); }
            catch (error) { throw new Error(error.message + "\nProvider trace: " + JSON.stringify(completionTrace) + "\nEditor: " + JSON.stringify(await state()), { cause: error }); }
            await page.keyboard.insertText("pC");
            const prefix = source.replace("price = book", "price = book.pC");
            const prefixCaret = prefix.lastIndexOf("book.pC") + "book.pC".length;
            await expect.poll(state).toEqual({ source: prefix, selection: [{ anchor: prefixCaret, head: prefixCaret }], focus: true });
            await expect(selectedChoice).toBeVisible();
            await page.keyboard.press("Tab");
            const completed = source.replace("price = book", "price = book.priceCents");
            const completedCaret = completed.lastIndexOf("book.priceCents") + "book.priceCents".length;
            const accepted = { source: completed, selection: [{ anchor: completedCaret, head: completedCaret }], focus: true };
            try { await expect.poll(state).toEqual(accepted); }
            catch (error) { throw new Error(error.message + "\nProvider: " + JSON.stringify(completionTrace) + "\n" + patchErrors.join("\n"), { cause: error }); }
            await draft.press(undo);
            await expect.poll(state).toEqual({ source: prefix, selection: [{ anchor: prefixCaret, head: prefixCaret }], focus: true });
            await draft.press(redo);
            await expect.poll(state).toEqual(accepted);
            const host = request.rust ? native : editor(request.path);
            const readConstruction = () => host.evaluate(async (node, path) => {
              const { materializeProject } = await import("/src/editor/hickLang.ts");
              const { authoredSource } = await import("/src/simple/SourceText.ts");
              const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
              const text = node instanceof HTMLTextAreaElement ? node.value : authoredSource(EditorView.findFromDOM(node).state);
              const output = materializeProject(path, { [path]: text }).new.find(entry => entry.path === "x.py");
              return new TextDecoder().decode(new Uint8Array(output.bytes));
            }, request.path);
            await expect.poll(readConstruction).toBe(completed);
            await draft.press(undo);
            await expect.poll(readConstruction).toBe(prefix);
            holdCompletion = true;
            await expect.poll(async () => {
              if (releasedCompletion) return true;
              await draft.press("Control+Space");
              if (!await selectedChoice.waitFor({ timeout: 750 }).then(() => true, () => false)) return false;
              await page.keyboard.press("Tab");
              return expect.poll(() => !!releasedCompletion, { timeout: 800 }).toBe(true).then(() => true, () => false);
            }).toBe(true);
            await draft.press("ArrowLeft");
            const moved = await state();
            expect(moved.source).toBe(prefix);
            expect(moved.selection).toEqual([{ anchor: prefixCaret - 1, head: prefixCaret - 1 }]);
            expect(releasedCompletion()?.label).toBe("priceCents");
            await draft.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
            expect(await state()).toEqual(moved);
            await expect(original).toContainText("price = 0");
            expect(await draft.evaluate((node, mounted) => node === mounted, instance)).toBe(true);
            await draft.evaluate((node, caret) => {
              const editor = node.cmTile.root.view;
              editor.dispatch({ selection: { anchor: caret - 2, head: caret } });
            }, prefixCaret);
            await page.keyboard.insertText("checkout");
            await page.keyboard.insertText("(");
            const active = patch.locator(".cm-lsp-signature strong");
            await expect(active).toHaveText("amount: int");
            await page.keyboard.insertText("1, ");
            await expect(active).toHaveText("currency: str");
            value = { constructed: completed, caret: completedCaret, undoCaret: prefixCaret, staleCaret: prefixCaret - 1,
              activeParameter: await active.textContent(), uri };
            break;
          }
          expect((await state()).source).toBe(expected);
          await draft.getByText("render", { exact: true }).click();
          await page.keyboard.press(process.platform === "darwin" ? "Meta+ArrowRight" : "End");
          await page.keyboard.insertText("(");
          const caret = expected.indexOf("render") + "render(".length;
          await expect.poll(state).toEqual({ source: paired, selection: [{ anchor: caret, head: caret }], focus: true });
          await options.click();
          await expect(patch.getByText("x.py · Up to date", { exact: true })).toBeVisible();
          await options.click();
          await draft.focus();
          await draft.evaluate(node => {
            const data = new DataTransfer();
            data.setData("text/plain", "1,\r\n   2,\n   3");
            node.dispatchEvent(new ClipboardEvent("paste", { clipboardData: data, bubbles: true, cancelable: true }));
          });
          const pastedCaret = caret + "1,\r\n   2,\n   3".length;
          await expect.poll(state).toEqual({ source: pasted, selection: [{ anchor: pastedCaret, head: pastedCaret }], focus: true });
          // Let the normal patch revalidation reconcile the draft before touching history.
          await options.click();
          await expect(patch.getByText("x.py · Up to date", { exact: true })).toBeVisible();
          const outer = editor(request.path);
          const construct = async () => request.rust ? page.evaluate(async path => {
            const { api } = await import("/src/api/client.ts");
            const { materializeProject } = await import("/src/editor/hickLang.ts");
            const { tree } = await api.files();
            const document = tree.find(entry => entry.path === path);
            if (!document?.doc_id) throw Error("The saved patch document could not be found in Files.");
            const { source } = await api.doc(document.doc_id);
            const file = materializeProject(path, { [path]: source }).new.find(entry => entry.path === "x.py");
            return new TextDecoder().decode(new Uint8Array(file.bytes));
          }, request.path) : outer.evaluate(async (node, path) => {
            const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
            const { authoredSource } = await import("/src/simple/SourceText.ts");
            const { materializeProject } = await import("/src/editor/hickLang.ts");
            const source = authoredSource(EditorView.findFromDOM(node).state);
            const file = materializeProject(path, { [path]: source }).new.find(entry => entry.path === "x.py");
            return new TextDecoder().decode(new Uint8Array(file.bytes));
          }, request.path);
          if (!request.rust) expect(await construct()).toBe(pasted);
          await options.click();
          await draft.focus();
          await expect.poll(state).toEqual({ source: pasted, selection: [{ anchor: pastedCaret, head: pastedCaret }], focus: true });
          await page.keyboard.press(undo);
          await expect.poll(state).toEqual({ source: paired, selection: [{ anchor: caret, head: caret }], focus: true });
          await page.keyboard.press(redo);
          await expect.poll(state).toEqual({ source: pasted, selection: [{ anchor: pastedCaret, head: pastedCaret }], focus: true });
          expect(await draft.evaluate((node, mounted) => node === mounted, instance)).toBe(true);
          await expect(original.getByText("renderOld", { exact: true })).toBeVisible();
          await expect(patch.getByRole("alert")).toHaveCount(0);
          if (request.rust) {
            await options.click();
            await expect(patch.getByText("x.py · Up to date", { exact: true })).toBeVisible();
            await page.getByRole("button", { name: "Close patch preview", exact: true }).click();
            await expect(native).toBeFocused();
            expect(await nativeReading()).toEqual(beforePreview);
            await menu("File", "Save");
            await expect.poll(construct).toBe(pasted);
          }
          await expect.poll(construct).toBe(pasted);
          value = { input: expected, paired, caret, pasted, pastedCaret, constructed: await construct() };
          break;
        }
        case "inline-feature-state": {
          if (request.kind === "diagram") {
            const graph = page.locator(".rendered-diagram");
            await graph.locator(".react-flow__node").nth(2).waitFor();
            value = { nodes: await graph.locator(".react-flow__node").count(), position: await graph.locator(".react-flow__renderer").evaluate(node => getComputedStyle(node).position) };
          } else if (request.kind === "syntax") {
            const content = editor(request.path);
            await content.locator(".tok-keyword").first().waitFor();
            value = await content.evaluate(node => ({ keywords: [...node.querySelectorAll(".tok-keyword")].map(token => token.textContent), colored: getComputedStyle(node.querySelector(".tok-keyword")).color !== getComputedStyle(node).color }));
          } else {
            const patch = page.locator('[aria-label="Project patch editor"]');
            await page.getByRole("button", { name: "Render embedded content", exact: true }).click();
            await patch.locator(".comparison-panes .cm-content").first().waitFor();
            value = { editors: await patch.locator(".cm-content").count(), code: await patch.locator(".cm-content").allTextContents(), alerts: await patch.getByRole("alert").allTextContents() };
          }
          break;
        }
        case "enter-setting":
          await page.locator("nav").getByText("Edit", { exact: true }).click();
          await page.getByRole("combobox", { name: "Enter indentation", exact: true }).selectOption(request.mode);
          await page.locator("nav").getByText("Edit", { exact: true }).click(); break;
        case "enter-at-end":
          await editor(request.path).focus();
          await page.keyboard.press(process.platform === "darwin" ? "Meta+ArrowDown" : "Control+End");
          await page.keyboard.press("Enter"); break;
        case "editor-setting":
          await page.locator("nav").getByText("Edit", { exact: true }).click();
          await page.getByRole("combobox", { name: request.modifier + " + Left/Right", exact: true }).selectOption(request.mode);
          await page.locator("nav").getByText("Edit", { exact: true }).click(); break;
        case "editor-word-selection": {
          const content = editor(request.path);
          await content.focus();
          await page.keyboard.press(process.platform === "darwin" ? "Meta+ArrowUp" : "Control+Home");
          for (const key of request.keys) await page.keyboard.press(key);
          value = await page.evaluate(() => window.getSelection()?.toString()); break;
        }
        case "reload-editor-settings":
          await page.reload();
          await page.locator("nav").getByText("Edit", { exact: true }).click();
          value = { control: await page.getByRole("combobox", { name: "Ctrl + Left/Right", exact: true }).inputValue(), alt: await page.getByRole("combobox", { name: "Alt/Option + Left/Right", exact: true }).inputValue() };
          await page.locator("nav").getByText("Edit", { exact: true }).click(); break;

        case "source-tests-gutter": {
          const reading = await selectGutterAction(sourceTestAction(request.name));
          const panel = page.getByRole("dialog", { name: "Source tests", exact: true });
          await panel.getByText(/^Source observation/).waitFor();
          value = { text: await panel.innerText(), ...reading };
          break;
        }
        case "coverage-marks": value = await debugRail().locator('button[title^="Coverage "]').count(); break;
        case "coverage-gutter": {
          value = await selectGutterAction(debugRail().locator('button[title^="Coverage "]').first());
          await page.getByRole("dialog", { name: "Tests and code coverage", exact: true }).waitFor();
          break;
        }
        case "coverage-open": await menu("Edit","Tests and coverage");await page.getByRole("dialog",{name:"Tests and code coverage",exact:true}).waitFor();break;
        case "coverage-close": await page.getByRole("button",{name:"Close coverage",exact:true}).click();break;
        case "coverage-state": value=await page.getByRole("dialog",{name:"Tests and code coverage",exact:true}).innerText();break;
        case "coverage-discover": {
          const dialog = page.getByRole("dialog", { name: "Tests and code coverage", exact: true });
          if (request.language) await dialog.getByLabel("Language", { exact: true }).selectOption(request.language);
          await dialog.getByLabel("Project or source file", { exact: true }).fill(".");
          await dialog.getByRole("button", { name: "Discover runner cases", exact: true }).click();
          await dialog.getByText(request.test ? `discovered · ${request.test}` : /discovered · coverage_ui_case/).waitFor({ timeout: 45000 });
          value = await dialog.innerText(); break;
        }
        case "coverage-project-groups": {
          const dialog = page.getByRole("dialog", { name: "Tests and code coverage", exact: true });
          await dialog.getByLabel("Language", { exact: true }).selectOption(request.language);
          await dialog.getByLabel("Project or source file", { exact: true }).fill(".");
          await dialog.getByRole("button", { name: "Read project groups and profiles", exact: true }).click();
          await dialog.getByLabel("Group", { exact: true }).getByRole("option", { name: request.group, exact: true }).waitFor({state: "attached"});
          break;
        }
        case "coverage-run-group": {
          const dialog = page.getByRole("dialog", { name: "Tests and code coverage", exact: true });
          await dialog.getByLabel("Group", { exact: true }).selectOption(request.group);
          await dialog.getByRole("button", { name: "Run saved project with coverage", exact: true }).click();
          await dialog.getByRole("heading", { name: `automated · ${request.status ?? "failed"} · current source`, exact: true }).waitFor({ timeout: 45000 });
          value = await dialog.locator("main").innerText(); break;
        }
        case "coverage-rerun-failed": {
          const dialog = page.getByRole("dialog", { name: "Tests and code coverage", exact: true });
          const id = dialog.locator("main>p").filter({ hasText: "Run " }).locator("code");
          const prior = await id.innerText();
          await dialog.getByRole("button", { name: "Rerun failed tests from selected run", exact: true }).click();
          await expect(id).not.toHaveText(prior);
          await dialog.getByRole("heading", { name: `automated · ${request.status ?? "failed"} · current source`, exact: true }).waitFor({ timeout: 45000 });
          value = await dialog.locator("main").innerText(); break;
        }
        case "coverage-compare-tests": {
          const dialog = page.getByRole("dialog", { name: "Tests and code coverage", exact: true });
          await dialog.getByLabel("Compare with", { exact: true }).selectOption(request.other);
          await dialog.getByLabel("Metric", { exact: true }).selectOption("tests");
          await dialog.getByRole("button", { name: "Compare test outcomes", exact: true }).click();
          const differences = dialog.locator("summary").filter({
            hasText: request.timing ? "Timing differences" : "Test outcome differences",
          });
          await differences.waitFor();
          if (request.timing) await differences.click();
          value = await differences.locator("..").innerText();
          if (request.test) {
            const side = request.sourceRun === "other" ? "other" : "selected";
            await dialog.getByRole("button", { name: `Open ${side} source for ${request.test}`, exact: true }).click();
            if (request.stale) {
              await expect(dialog.getByRole("alert")).toContainText("Source changed");
            } else {
              await dialog.waitFor({ state: "detached" });
              await editor(request.path).waitFor();
            }
          }
          break;
        }
        case "coverage-case-source": {
          const dialog = page.getByRole("dialog", { name: "Tests and code coverage", exact: true });
          const row = dialog.locator("summary").filter({ hasText: request.test });
          await row.click();
          const link = row.locator("..").getByRole("button", {
            name: request.line === undefined ? /^Open source line \d+$/ : `Open source line ${request.line}`, exact: true,
          });
          value = Number((await link.innerText()).split(" ").at(-1));
          await link.click();
          await dialog.waitFor({ state: "detached" });
          await editor(request.path).waitFor();
          break;
        }
        case "performance-open": {
          if (request.project) {
            await page.getByRole("button", { name: `Profile ${request.project}`, exact: true }).click();
          } else if (request.via === "search") {
            await menu("Edit", "Search Everywhere");
            const search = page.getByRole("dialog", { name: "Search Everywhere", exact: true });
            await search.getByRole("combobox", { name: "Search scope", exact: true }).selectOption("action");
            await search.getByRole("combobox", { name: "Search files, types, members and actions", exact: true })
              .fill("Performance profiles");
            await search.getByRole("option").filter({ hasText: "Performance profiles" }).click();
            await search.waitFor({ state: "detached" });
          } else {
            await menu("View", "Performance profiles");
          }
          await page.getByRole("dialog", { name: "Performance profiles", exact: true }).waitFor();
          break;
        }
        case "performance-import": {
          const panel = page.getByRole("dialog", { name: "Performance profiles", exact: true });
          await panel.locator("summary").filter({hasText:"Import a profile"}).click();
          await panel.locator("select").filter({ has: page.getByRole("option", { name: request.format ?? "cprofile-json", exact: true }) }).selectOption(request.format ?? "cprofile-json");
          await panel.getByLabel("Profile file", { exact: true }).setInputFiles({
            name: "recorded-fixture.json",
            mimeType: "application/json",
            buffer: Buffer.from(request.report),
          });
          await panel.getByLabel("Original identity JSON (optional)", {exact:true}).fill(JSON.stringify(request.identity));
          await panel.getByRole("button", {name:"Import profile",exact:true}).click();
          await panel.getByRole("heading", {name:"recorded-fixture · completed · current source",exact:true}).waitFor();
          break;
        }
        case "performance-call-tree": {
          const panel = page.getByRole("dialog", { name: "Performance profiles", exact: true });
          const tree = panel.getByRole("region", { name: "Profile call tree", exact: true });
          await panel.getByRole("button", { name: "Show call tree", exact: true }).click();
          if (request.firefox) {
            await expect(tree.getByRole("columnheader", { name: "Self (samples)", exact: true })).toBeVisible();
            await expect(tree.getByRole("row", { name: "first 1.0000 4.0000", exact: true })).toBeVisible();
            await expect(tree.getByRole("row", { name: "other 0.0000 2.0000", exact: true })).toBeVisible();
            await tree.getByRole("button", { name: "first", exact: true }).click();
            await expect(tree.getByRole("row", { name: "hot 3.0000 3.0000", exact: true })).toBeVisible();
            await panel.getByRole("combobox", { name: /Measured thread/ }).selectOption("1");
            await expect(tree).toHaveCount(0);
            await panel.getByRole("button", { name: "Show call tree", exact: true }).click();
            await expect(tree.getByRole("columnheader", { name: "Self (bytes)", exact: true })).toBeVisible();
            await expect(tree.getByRole("row", { name: "first 1024.0 3072.0", exact: true })).toBeVisible();
            break;
          }
          await expect(tree.getByRole("row", { name: "first 0.0000 5.0000", exact: true })).toBeVisible();
          await expect(tree.getByRole("row", { name: "other 0.0000 7.0000", exact: true })).toBeVisible();
          await tree.getByRole("button", { name: "first", exact: true }).click();
          await expect(tree.getByRole("row", { name: /^hot(?: Open source for hot)? 3\.0000 5\.0000$/ })).toBeVisible();
          await tree.getByRole("button", { name: "hot", exact: true }).click();
          await expect(tree.getByRole("row", { name: /^hot(?: Open source for hot)? 2\.0000 2\.0000$/ })).toBeVisible();

          await panel.getByRole("combobox", { name: /Measured thread/ }).selectOption("1");
          await expect(tree).toHaveCount(0);
          await panel.getByRole("button", { name: "Show call tree", exact: true }).click();
          await expect(tree.getByRole("row", { name: "other 1.0000 3.0000", exact: true })).toBeVisible();
          await tree.getByRole("button", { name: "other", exact: true }).click();
          await expect(tree.getByRole("row", { name: /^hot(?: Open source for hot)? 2\.0000 2\.0000$/ })).toBeVisible();
          break;
        }
        case "performance-tree-sources": {
          value = await page.evaluate(async ({ id, name }) => {
            const response = await fetch("/api/performance", {
              method: "POST", headers: { "Content-Type": "application/json" },
              body: JSON.stringify({ action: "call-tree", id, thread: 0 }),
            });
            if (!response.ok) throw Error(await response.text());
            return (await response.json()).tree.nodes.filter(node => node.name === name).map(node => node.source ?? null);
          }, { id: request.id, name: request.name });
          break;
        }
        case "performance-tree-source": {
          const panel = page.getByRole("dialog", { name: "Performance profiles", exact: true });
          if (request.retained) {
            await panel.getByRole("navigation", { name: "Profile run history" })
              .getByRole("button", { name: /import · completed/ }).click();
          }
          const scope = panel.getByRole("combobox", { name: /Measured thread/ });
          await scope.selectOption("0");
          await panel.getByRole("button", { name: "Show call tree", exact: true }).click();
          const tree = panel.getByRole("region", { name: "Profile call tree", exact: true });
          await tree.getByRole("button", { name: "first", exact: true }).click();
          await tree.getByRole("button", { name: "Open source for hot", exact: true }).click();
          await panel.waitFor({ state: "detached" });
          if (request.stale) {
            const view = page.locator("summary").filter({ hasText: /^View$/ });
            await view.click();
            await page.getByRole("status", { name: "Workspace status", exact: true })
              .getByText("Source changed. Refresh the query before navigating.", { exact: true }).waitFor();
            await view.click();
          }
          break;
        }
        case "performance-inspect-project": {
          value = await page.evaluate(async path => {
            const response = await fetch("/api/performance", {
              method: "POST",
              headers: { "Content-Type": "application/json" },
              body: JSON.stringify({ action: "inspect", path }),
            });
            if (!response.ok) throw Error(await response.text());
            return (await response.json()).profiles;
          }, request.path);
          break;
        }
        case "performance-run-state": {
          value = await page.evaluate(async id => {
            const response = await fetch("/api/performance", {
              method: "POST",
              headers: { "Content-Type": "application/json" },
              body: JSON.stringify({ action: "get", id }),
            });
            if (!response.ok) throw Error(await response.text());
            return (await response.json()).source_state;
          }, request.id);
          break;
        }
        case "performance-capture-node": {
          const panel = page.getByRole("dialog", { name: "Performance profiles", exact: true });
          await panel.locator("summary").filter({ hasText: "Saved Python and native apps or test workloads" }).click();
          await expect(panel.getByLabel("Native collector profile", { exact: true }))
            .toHaveValue("Node.js CPU sampling: package.json");
          await panel.getByLabel("Application arguments (one per line)", { exact: true }).fill("heavy {run}");
          await panel.getByRole("button", { name: "Run profiler profile", exact: true }).click();
          const terminal = panel.getByRole("heading", { name: /node-v8 · (completed|partial|unavailable|interrupted) ·/ })
            .or(panel.getByRole("alert")).first();
          await terminal.waitFor({ timeout: 30000 });
          await expect(terminal).toHaveText("node-v8 · completed · current source");
          await panel.getByLabel("Filter functions or source", { exact: true }).fill("hot");
          const result = panel.getByRole("row").filter({
            has: page.getByRole("button", { name: request.hotspot ?? "hot · src/app {run}.js:1 → document", exact: true }),
          });
          await expect(result.getByRole("cell", { name: "unavailable / unavailable", exact: true })).toBeVisible();
          expect(Number(await result.getByRole("cell").nth(3).innerText())).toBeGreaterThan(0);
          const evidence = panel.locator("details").filter({
            has: page.getByText("Environment, source identity and original evidence", { exact: true }),
          });
          await evidence.locator("summary").click();
          const run = panel.getByRole("navigation", { name: "Profile run history" })
            .getByRole("button", { name: /native-profile · completed/ });
          await run.waitFor();
          value = { ...JSON.parse(await evidence.locator("pre").first().innerText()),
            id: await run.locator("small").innerText() };
          break;
        }
        case "performance-capture-dotnet": {
          const panel = page.getByRole("dialog", { name: "Performance profiles", exact: true });
          await panel.locator("summary").filter({ hasText: "Saved Python and native apps or test workloads" }).click();
          await expect(panel.getByLabel("Native collector profile", { exact: true }))
            .toHaveValue(`.NET sampling: ${request.project}`);
          await panel.getByRole("combobox", { name: /Profiling build configuration/ }).selectOption("Release");
          await panel.getByLabel("Application arguments (one per line)", { exact: true }).fill(request.arguments.join("\n"));
          await panel.getByRole("button", { name: "Run profiler profile", exact: true }).click();
          const terminal = panel.getByRole("heading", { name: /dotnet-trace · (completed|partial|unavailable|interrupted) ·/ })
            .or(panel.getByRole("alert")).first();
          await terminal.waitFor({ timeout: 60_000 });
          await expect(terminal).toHaveText("dotnet-trace · completed · current source");
          const scope = panel.getByRole("combobox", { name: /Measured thread \/ profile scope/ });
          await panel.getByLabel("Filter functions or source", { exact: true }).fill("App.Hot");
          const row = panel.getByRole("row").filter({ has: page.getByRole("button", { name: /App\.Hot/ }) });
          for (let index = 0; index < await scope.locator("option").count(); index++) {
            await scope.selectOption(String(index));
            if (await row.count()) break;
          }
          await expect(row.first().getByRole("cell", { name: "unavailable / unavailable", exact: true })).toBeVisible();
          await expect(row.first().getByRole("button", { name: /App\.Hot/ })).toBeDisabled();
          const inclusiveWeight = Number(await row.first().getByRole("cell").nth(2).innerText());
          expect(inclusiveWeight).toBeGreaterThan(0);

          const evidence = panel.locator("details").filter({ has: page.getByText("Environment, source identity and original evidence", { exact: true }) });
          await evidence.locator("summary").click();
          value = JSON.parse(await evidence.locator("pre").first().innerText());
          await row.first().getByRole("button", { name: "Search workspace for Hot", exact: true }).click();
          await panel.waitFor({ state: "detached" });
          const search = page.getByRole("dialog", { name: "Search Everywhere", exact: true });
          await expect(search.getByRole("combobox", { name: "Search scope", exact: true })).toHaveValue("member");
          await expect(search.getByRole("combobox", { name: "Search files, types, members and actions", exact: true })).toHaveValue("Hot");
          await search.getByRole("button", { name: "Close Search Everywhere", exact: true }).click();
          break;
        }
        case "performance-capture-python": {
          const panel = page.getByRole("dialog", { name: "Performance profiles", exact: true });
          await panel.getByLabel("Project or saved file", { exact: true }).fill(request.path);
          await panel.locator("summary").filter({ hasText: "Saved Python and native apps or test workloads" }).click();
          await panel.getByRole("button", { name: "Profile saved Python confined", exact: true }).click();
          const result = panel.getByRole("heading", { name: / · (completed|partial|unavailable) · .* source$/ })
            .or(panel.getByRole("alert")).first();
          await result.waitFor();
          if (await result.innerText() !== "cpython-cprofile-v1 · completed · current source") {
            throw Error([await result.innerText(), await panel.getByRole("alert").allTextContents()].join("\n"));
          }
          await panel.getByLabel("Filter functions or source", { exact: true }).fill("hot");
          const row = panel.getByRole("row").filter({
            has: page.getByRole("button", { name: request.hotspot, exact: true }),
          });
          await row.getByRole("cell", { name: "3 / 3", exact: true }).waitFor();
          break;
        }
        case "performance-hotspot": {
          const panel = page.getByRole("dialog", { name: "Performance profiles", exact: true });
          if (request.retained) {
            await panel.getByRole("navigation",{name:"Profile run history"}).getByRole("button",{name: request.runMode === "confined-python" ? /confined-python · completed/ : /import · completed/}).click();
          }
          await panel.getByLabel("Filter functions or source", { exact: true }).fill("hot");
          await panel.getByRole("button", {name: request.hotspot ?? "hot · app.py:1 → document", exact: true}).click();
          await panel.waitFor({state:"detached"});
          if (request.stale) {
            const view = page.locator("summary").filter({ hasText: /^View$/ });
            await view.click();
            await page.getByRole("status", { name: "Workspace status", exact: true })
              .getByText("Source changed. Refresh the query before navigating.", { exact: true }).waitFor();
            await view.click();
          }
          await editor(request.path).waitFor();
          break;
        }
        case "coverage-import": {
          const dialog=page.getByRole("dialog",{name:"Tests and code coverage",exact:true});await dialog.locator("summary").filter({hasText:"Import a standard report"}).click();await dialog.getByLabel("Report contents",{exact:true}).fill(request.report);await dialog.getByLabel("Original identity JSON (optional)",{exact:true}).fill(JSON.stringify(request.identity));await dialog.getByRole("button",{name:"Import report",exact:true}).click();await dialog.getByText(/executable lines covered/,{exact:false}).waitFor();value=await dialog.innerText();break;
        }
        case "coverage-source": {
          const dialog = page.getByRole("dialog", { name: "Tests and code coverage", exact: true });
          const scope = request.line === undefined ? dialog : dialog.getByRole("row").filter({
            has: page.locator("td:nth-child(2)").and(page.getByRole("cell", { name: String(request.line), exact: true })),
          });
          await scope.getByRole("button", { name: request.path, exact: true }).last().click();
          if (request.stale) await dialog.getByRole("alert").filter({ hasText: "Source changed" }).waitFor();
          else await dialog.waitFor({ state: "detached" });
          break;
        }
        case "templates-open":{
          if(request.via==='search'){await menu('Edit','Search Everywhere');const search=page.getByRole('dialog',{name:'Search Everywhere',exact:true});await search.getByRole('combobox',{name:'Search scope',exact:true}).selectOption('action');await search.getByRole('combobox',{name:'Search files, types, members and actions',exact:true}).fill('Insert reusable template');await search.getByRole('option').filter({hasText:'Insert reusable template'}).first().click();}else await menu('Edit','Insert reusable template…');
          const panel=page.getByRole('dialog',{name:'Source templates',exact:true});await panel.waitFor();await page.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve))));await page.waitForFunction(expectedPath=>{const panel=document.querySelector('[role="dialog"][aria-label="Source templates"]');if(!panel||panel.textContent.includes('Reading template provider…'))return false;const source=panel.querySelector('p')?.textContent,status=panel.querySelector('[role="status"]')?.textContent;if(expectedPath&&source!==expectedPath)return false;return Array.from(panel.querySelectorAll('button')).some(button=>button.textContent.startsWith('Preview '))||!!status&&status!=='Template applied · draft';},request.path??null);value=await panel.innerText();break;
        }
        case "templates-preview":{const panel=page.getByRole('dialog',{name:'Source templates',exact:true});await panel.getByRole('button',{name:'Preview '+request.label,exact:true}).click();await panel.getByRole('region',{name:'Template preview',exact:true}).waitFor();value=await panel.innerText();break;}
        case "templates-hold-apply":{templateHeldRoute=null;let observed;const held=new Promise(resolve=>{observed=resolve;});templateHoldHandler=async route=>{if(templateHeldRoute){await route.continue();return;}templateHeldRoute=route;observed();};await page.route('**/api/templates/plan',templateHoldHandler);await page.getByRole('dialog',{name:'Source templates',exact:true}).getByRole('button',{name:'Apply template to draft',exact:true}).click();await Promise.race([held,page.waitForTimeout(15000).then(()=>{throw Error('The explicit template Apply did not request a fresh provider plan');})]);value=true;break;}
        case "templates-release-apply":{if(!templateHeldRoute)throw Error('No held template plan');const reply=page.waitForResponse(response=>response.url().endsWith('/api/templates/plan')&&response.request().method()==='POST');await templateHeldRoute.continue();const response=await reply;value={status:response.status(),body:await response.text()};await page.unroute('**/api/templates/plan',templateHoldHandler);templateHeldRoute=null;await page.waitForFunction(()=>!document.querySelector('[aria-label="Source templates"]')?.textContent.includes('Reading template provider…'));break;}
        case "templates-read":{const panel=page.getByRole('dialog',{name:'Source templates',exact:true});await panel.getByRole('button',{name:'Read templates',exact:true}).click();await page.waitForFunction(()=>{const panel=document.querySelector('[aria-label="Source templates"]');return !!panel&&!panel.textContent.includes('Reading template provider…')&&Array.from(panel.querySelectorAll('button')).some(button=>button.textContent.startsWith('Preview '));});value=await panel.innerText();break;}
        case "templates-apply":{const panel=page.getByRole('dialog',{name:'Source templates',exact:true});await panel.getByRole('button',{name:'Apply template to draft',exact:true}).click();await panel.waitFor({state:'detached'});value=await editor(request.path).evaluate(async node=>{const {EditorView}=await import('/node_modules/@codemirror/view/dist/index.js');const view=EditorView.findFromDOM(node);return {source:view.state.doc.toString(),anchor:view.state.selection.main.anchor,head:view.state.selection.main.head};});break;}
        case "templates-apply-enabled":{const button=page.getByRole('button',{name:'Apply template to draft',exact:true});value=await button.count()>0&&!await button.isDisabled();break;}
        case "templates-close":await page.getByRole('button',{name:'Close source templates',exact:true}).click();await page.getByRole('dialog',{name:'Source templates',exact:true}).waitFor({state:'detached'});break;
        case "templates-command-state":{await page.locator('nav').getByText('Edit',{exact:true}).click();const button=page.getByRole('button',{name:'Insert reusable template…',exact:true});value={disabled:await button.isDisabled(),reason:await button.getAttribute('title')};await page.locator('nav').getByText('Edit',{exact:true}).click();break;}
        case "source-tests-open": await menu("Edit","Source tests");await page.getByRole("dialog",{name:"Source tests",exact:true}).waitFor();break;
        case "source-tests-read": {
          const panel=page.getByRole("dialog",{name:"Source tests",exact:true});await panel.getByRole("button",{name:"Refresh candidates",exact:true}).click();
          await panel.getByRole("button",{name:"Refresh candidates",exact:true}).waitFor();
          value={text:await panel.innerText(),runEnabled:await panel.getByRole("button",{name:"Run name filter",exact:true}).first().isEnabled()};break;
        }
        case "source-tests-state": {
          const panel=page.getByRole("dialog",{name:"Source tests",exact:true});value={text:await panel.innerText(),runEnabled:await panel.getByRole("button",{name:"Run name filter",exact:true}).first().isEnabled()};break;
        }
        case "source-tests-run": {
          const panel=page.getByRole("dialog",{name:"Source tests",exact:true});
          const count=Number(/Retained test runs \((\d+)\)/.exec(await panel.innerText())?.[1]??0);
          await panel.getByRole("button",{name:"Run name filter",exact:true}).first().click();
          await panel.getByText(`Retained test runs (${count+1})`,{exact:true}).waitFor();
          value={text:await panel.innerText()};break;
        }
        case "source-tests-debug": {
          const panel=page.getByRole("dialog",{name:"Source tests",exact:true});
          if(request.filter!==undefined)await panel.getByLabel("Filter source tests",{exact:true}).fill(request.filter);
          const before=Number(/Retained test debug sessions \((\d+)\)/.exec(await panel.innerText())?.[1]??0);
          await panel.getByRole("button",{name:"Debug name filter",exact:true}).first().click();
          await page.waitForFunction(before=>Number(/Retained test debug sessions \((\d+)\)/.exec(document.querySelector('[role="dialog"][aria-label="Source tests"]')?.textContent??'')?.[1]??0)>before,before);
          value=await panel.innerText();break;
        }
        case "source-tests-debug-link":await page.getByRole("dialog",{name:"Source tests",exact:true}).getByRole("button",{name:"Open this debugger/source",exact:true}).first().click();await page.getByRole("dialog",{name:"Source tests",exact:true}).waitFor({state:"detached"});break;
        case "source-tests-debug-records":value=await page.getByRole("dialog",{name:"Source tests",exact:true}).innerText();break;
        case "source-tests-refresh-run": {
          const panel=page.getByRole("dialog",{name:"Source tests",exact:true});await panel.getByRole("button",{name:"Refresh this run",exact:true}).click();
          await page.waitForTimeout(100);value={text:await panel.innerText()};break;
        }
        case "source-tests-edit": await editor(request.path).click({position:{x:16,y:8}});await page.keyboard.press(process.platform === "darwin" ? "Meta+ArrowDown" : "Control+End");await page.keyboard.insertText(request.text);break;
        case "source-tests-source": await page.getByRole("dialog",{name:"Source tests",exact:true}).getByRole("button",{name:/^Open authored source/}).first().click();await page.getByRole("dialog",{name:"Source tests",exact:true}).waitFor({state:"detached"});break;
        case "source-tests-revisions": {const panel=page.getByRole("dialog",{name:"Source tests",exact:true});await panel.getByText("Saved revisions checked at admission",{exact:true}).click();value=await panel.innerText();break;}
        case "source-tests-close": await page.getByRole("button",{name:"Close source tests",exact:true}).click();break;
        case "remember-editor": rememberedEditors.set(request.path, await editor(request.path).elementHandle()); break;
        case "editor-write-state":value=await editor(request.path).evaluate(async node=>{const {EditorView}=await import("/node_modules/@codemirror/view/dist/index.js");const view=EditorView.findFromDOM(node);if(!view)throw Error('Source editor unavailable');return {readOnly:view.state.readOnly,editable:view.contentDOM.isContentEditable};});break;
        case "source-text-state":value=await editor(request.path).evaluate(async node=>{const {EditorView}=await import("/node_modules/@codemirror/view/dist/index.js"),{undoDepth,redoDepth}=await import("/node_modules/@codemirror/commands/dist/index.js"),source=await import("/src/simple/SourceText.ts"),view=EditorView.findFromDOM(node);if(!view)throw Error('Source editor unavailable');return {source:source.authoredSource(view.state),display:view.state.doc.toString(),selection:source.authoredSelection(view.state),undo:undoDepth(view.state),redo:redoDepth(view.state)};});break;
        case "source-text-select":await editor(request.path).evaluate(async(node,selection)=>{const {EditorView}=await import("/node_modules/@codemirror/view/dist/index.js"),{editorOffset}=await import("/src/simple/SourceText.ts"),view=EditorView.findFromDOM(node);view.dispatch({selection:{anchor:editorOffset(view.state,selection.anchor),head:editorOffset(view.state,selection.head)},scrollIntoView:true,userEvent:'select'});view.focus();},request);break;
        case "source-text-type":await editor(request.path).focus();if(request.key)await page.keyboard.press(request.key);else await page.keyboard.insertText(request.text);break;
        case "source-text-paste":await editor(request.path).evaluate((node,text)=>{const data=new DataTransfer();data.setData('text/plain',text);node.dispatchEvent(new ClipboardEvent('paste',{bubbles:true,cancelable:true,clipboardData:data}));},request.text);break;
        case "editor-selections":await page.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve))));value=await editor(request.path).evaluate(async(node,request)=>{const {EditorView}=await import("/node_modules/@codemirror/view/dist/index.js"),{editorOffset,authoredOffset}=await import("/src/simple/SourceText.ts");const view=EditorView.findFromDOM(node),EditorSelection=view.state.selection.constructor;if(request.ranges!==undefined){if(!Array.isArray(request.ranges)||request.ranges.length<1||request.ranges.length>256||!Number.isInteger(request.primary)||request.primary<0||request.primary>=request.ranges.length||request.ranges.some(range=>!Number.isInteger(range.from)||!Number.isInteger(range.to)||range.from<0||range.to<range.from))throw Error("Malformed exact source selection roster");view.dispatch({selection:EditorSelection.create(request.ranges.map(range=>EditorSelection.range(editorOffset(view.state,range.from),editorOffset(view.state,range.to))),request.primary)});}await new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)));return {ranges:view.state.selection.ranges.map(range=>({from:authoredOffset(view.state,range.from),to:authoredOffset(view.state,range.to)})),primary:view.state.selection.mainIndex};},request);break;
        case "editor-position":await page.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve))));value=await editor(request.path).evaluate(async(node,position)=>{const {EditorView}=await import("/node_modules/@codemirror/view/dist/index.js"),{editorOffset,authoredOffset}=await import("/src/simple/SourceText.ts");const view=EditorView.findFromDOM(node);if(position.anchor!==undefined)view.dispatch({selection:{anchor:editorOffset(view.state,position.anchor),...(position.head!==undefined?{head:editorOffset(view.state,position.head)}:{})}});if(position.y!==undefined)view.scrollDOM.scrollTop=position.y;await new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve)));return {anchor:authoredOffset(view.state,view.state.selection.main.anchor),head:authoredOffset(view.state,view.state.selection.main.head),y:view.scrollDOM.scrollTop,x:view.scrollDOM.scrollLeft};},request);break;
        case "editor-is-retained": value = await editor(request.path).evaluate((node, previous) => node === previous, rememberedEditors.get(request.previous??request.path)); break;
        case "navigate-history":
          await menu("Edit", request.direction === "back" ? "Navigate back" : "Navigate forward");
          await editor(request.path).waitFor(); break;
        case "open":
          await page.locator(".file-tree").getByTitle(request.path, { exact: true }).click();
          if (/\.csv$/i.test(request.path)) { await page.getByRole("button", { name: "Edit table as grid", exact: true }).click(); await page.getByTestId("table-panel").waitFor(); }
          else await editor(request.path).waitFor(); break;
        case "dock-tab": {
          const source = page.getByRole("tab", { name: request.path, exact: true }).locator("..");
          const target = page.getByRole("tab", { name: request.target, exact: true });
          const pane = page.locator(".group").filter({ has: target }).getByRole("tabpanel");
          const box = await pane.boundingBox();
          if (!box) throw new Error("Target pane has no visible bounds");
          const position = { x: request.edge === "left" ? 5 : request.edge === "right" ? box.width - 5 : box.width / 2,
            y: request.edge === "top" ? 5 : request.edge === "bottom" ? box.height - 5 : box.height / 2 };
          await source.dragTo(pane, { targetPosition: position }); break;
        }
        case "pane-count": value = await page.getByRole("tabpanel").count(); break;
        case "reorder-tab": {
          const source = page.getByRole("tab", { name: request.path, exact: true }).locator("..");
          const target = page.getByRole("tab", { name: request.before, exact: true }).locator("..");
          await source.dragTo(target); break;
        }
        case "tab-order": value = await page.locator(".group").filter({ has: page.getByRole("tab", { name: request.path, exact: true }) }).getByRole("tab").evaluateAll(nodes => nodes.map(node => { const copy=node.cloneNode(true); copy.querySelectorAll('[aria-hidden=true]').forEach(icon=>icon.remove()); return copy.textContent; })); break;
        case "append":
          await editor(request.path).click();
          await page.keyboard.press(process.platform === "darwin" ? "Meta+ArrowDown" : "Control+End");
          await page.keyboard.insertText(request.text); break;
        case "element-scroll": {
          const viewport = page.viewportSize();
          await page.setViewportSize({ width: viewport.width, height: 300 });
          try {
            const scroller = editor(request.path).locator("xpath=ancestor::div[contains(@class,'cm-scroller')][1]");
            const sourceTop = await scroller.evaluate(node => node.scrollTop);
            await menu("Edit", "Insert element…");
            const picker = page.getByRole("dialog", { name: "Insert element", exact: true });
            const options = picker.getByRole("region", { name: "Available elements" });
            const last = options.getByRole("button").last();
            await expect(last).not.toBeInViewport();
            await options.hover();
            await page.mouse.wheel(0, 10000);
            await expect(last).toBeInViewport({ ratio: 0.98 });
            await page.mouse.wheel(0, 10000);
            await expect(last).toBeInViewport({ ratio: 0.98 });
            await expect.poll(() => scroller.evaluate(node => node.scrollTop)).toBe(sourceTop);
            await last.click();
            await expect(picker.getByRole("heading")).toBeVisible();
            await picker.getByRole("button", { name: "Close element form" }).click();
          } finally { await page.setViewportSize(viewport); }
          break;
        }
        case "element-insert": {
          await menu("Edit", "Insert element…");
          await page.getByRole("textbox", { name: "Find an element" }).fill(request.query);
          await page.getByRole("button", { name: request.choice, exact: true }).click();
          break;
        }
        case "element-edit":
          await selectGutterAction(debugRail().getByRole("button", { name: request.label, exact: true, includeHidden: true }));
          break;
        case "element-field":
          await page.getByRole("dialog").getByRole("textbox", { name: new RegExp(request.label) }).fill(request.text);
          value = await page.getByRole("dialog").getByLabel("Source preview").textContent();
          break;
        case "element-confirm":
          await page.getByRole("dialog").getByRole("button", { name: request.label, exact: true }).click();
          await page.getByRole("dialog").waitFor({ state: "detached" });
          break;
        case "package-open": {
          await page.getByRole("tab", { name: "Files", exact: true }).click();
          await page.getByRole("button", { name: `Show packages in ${request.manifest}`, exact: true }).click();
          const panel = page.getByRole("dialog", { name: `Packages in ${request.manifest}`, exact: true });
          await expect(panel.getByRole("button", { name: "Restore packages", exact: true })).toBeVisible();
          break;
        }
        case "package-review-add": {
          const name = request.packageName ?? "fixture-dep";
          const panel = page.getByRole("dialog", { name: `Packages in ${request.manifest}`, exact: true });
          await panel.getByText("Edit package references", { exact: true }).click();
          await panel.getByRole("textbox", { name: "Package ID", exact: true }).fill(name);
          await panel.getByRole("textbox", { name: "Version", exact: true }).fill(request.version);
          await panel.getByRole("button", { name: "Review add or update", exact: true }).click();
          const review = page.getByRole("dialog", { name: "Workspace change preview", exact: true });
          await expect(review.getByRole("button", { name: "Apply to source drafts", exact: true })).toBeVisible();
          await expect(review).toContainText(`Set ${name} to ${request.version}`);
          await expect(panel).toBeHidden();
          break;
        }
        case "package-restore": {
          const panel = page.getByRole("dialog", { name: `Packages in ${request.manifest}`, exact: true });
          const response = page.waitForResponse(reply => new URL(reply.url()).pathname === "/api/project-packages/restore"
            && reply.request().method() === "POST");
          await panel.getByRole("button", { name: "Restore packages", exact: true }).click();
          const reply = await response;
          if (request.stale) {
            expect(reply.status()).toBe(409);
            await expect(panel.getByRole("status")).toContainText("The saved project changed");
            await page.keyboard.press("Escape");
          } else {
            expect(reply.status()).toBe(200);
            const receipt = await reply.json();
            expect(receipt.title).toBe(`Restore packages · ${request.manifest}`);
            await expect(panel).toBeHidden();
            await expect(page.locator(".terminal-screen .xterm-rows")).toBeVisible();
          }
          break;
        }
        case "package-read-restored": {
          const panel = page.getByRole("dialog", { name: `Packages in ${request.manifest}`, exact: true });
          if (request.resolvedCount === undefined) {
            const declaration = panel.getByRole("listitem").filter({
              has: page.getByText(request.packageName, { exact: true }),
            });
            await expect(declaration).toContainText(request.version);
            break;
          }
          await panel.getByText(`Resolved packages from saved restore output (${request.resolvedCount})`, { exact: true }).click();
          await panel.getByRole("searchbox", { name: "Search resolved packages" }).fill("fixture-dep");
          await expect(panel).toContainText("fixture-dep 1.2.3");
          await expect(panel).toContainText(request.sourceFragment);
          if (request.requiredBy) {
            await panel.getByRole("button", {name: /^Dependencies for fixture-dep 1\.2\.3/}).click();
            const dependencies = panel.getByRole("region", {name: "Selected package dependencies"});
            await expect(dependencies).toContainText("Required by");
            await expect(dependencies.getByRole("button", {name: request.requiredBy, exact: true})).toBeVisible();
          }
          break;
        }
        case "rust-review-source": {
          if (request.url) {
            await observeRustEditor();
            const url = new URL(request.url);
            url.searchParams.set("source-editor", "rust");
            await page.goto(url.href);
            await page.waitForFunction(() => window.rustEditorInstantiated === true);
            await page.getByRole("button", { name: request.path, exact: true }).click();
          }
          const field = page.getByRole("textbox", { name: request.path, exact: true })
            .and(page.locator("textarea.rust-editor-field"));
          if (request.url) rememberedEditors.set(request.path, await field.elementHandle());
          if (request.append !== undefined) {
            await field.focus();
            await field.evaluate(input => input.setSelectionRange(input.value.length, input.value.length));
            await page.keyboard.insertText(request.append);
          }
          if (request.anchor !== undefined) {
            await field.evaluate((input, { anchor, head }) => {
              input.focus({ preventScroll: true });
              input.setSelectionRange(Math.min(anchor, head), Math.max(anchor, head), anchor > head ? "backward" : "forward");
              input.dispatchEvent(new Event("select"));
            }, request);
          }
          if (request.source !== undefined) await expect(field).toHaveValue(request.source);
          value = await field.evaluate((input, original) => {
            const viewport = input.closest(".rust-editor");
            const backward = input.selectionDirection === "backward";
            return {
              source: input.value, anchor: backward ? input.selectionEnd : input.selectionStart,
              head: backward ? input.selectionStart : input.selectionEnd,
              x: viewport.scrollLeft, y: viewport.scrollTop,
              width: viewport.clientWidth, height: viewport.clientHeight, retained: input === original,
            };
          }, rememberedEditors.get(request.path));
          break;
        }
        case "change-open": await menu("Edit", request.command || "Rename symbol"); await page.getByRole("dialog",{name:"Workspace change preview",exact:true}).waitFor(); break;
        case "change-notice": value = await page.getByRole("dialog", { name: "Workspace change preview", exact: true }).innerText(); break;
        case "action-choose": {
          const panel=page.getByRole("dialog",{name:"Workspace change preview",exact:true});await panel.getByRole("button",{name:request.title,exact:true}).click();await panel.getByRole("button",{name:request.resources?"Save reviewed source resources":"Apply to source drafts",exact:true}).waitFor();value=await panel.innerText();break;
        }
        case "change-prepare": {
          const panel=page.getByRole("dialog",{name:"Workspace change preview",exact:true});
          if (request.name) await panel.getByRole("textbox",{name:request.input || "New symbol name",exact:true}).fill(request.name);
          await panel.getByRole("button",{name:request.command || "Prepare rename",exact:true}).click();
          await page.waitForFunction(() => { const panel=[...document.querySelectorAll('[role="dialog"]')].find(node=>node.getAttribute("aria-label")==="Workspace change preview"); return !!panel && !["Preparing complete source changes…","Preparing trailing-whitespace cleanup…","Preparing the main construction move…"].some(message=>panel.textContent.includes(message)); });
          value=await panel.innerText(); break;
        }
        case "change-state": {
          const panel=page.getByRole("dialog",{name:"Workspace change preview",exact:true});
          value={text:await panel.innerText(),size:await editor(request.path).locator("..").evaluate(node=>({width:node.clientWidth,height:node.clientHeight}))}; break;
        }
        case "change-file": await page.getByRole("combobox",{name:"Preview source file"}).selectOption({label:request.path}); break;
        case "change-resource-ready":await page.getByRole("button",{name:"Save reviewed source resources",exact:true}).waitFor();value=await page.getByRole("dialog",{name:"Workspace change preview",exact:true}).innerText();break;
        case "change-resource-save":{const panel=page.getByRole("dialog",{name:"Workspace change preview",exact:true});await panel.getByRole("button",{name:"Save reviewed source resources",exact:true}).click();await page.waitForFunction(()=>!document.querySelector('button[aria-label="Close change preview"]')?.disabled);value=await panel.innerText();break;}
        case "change-apply": await page.getByRole("button",{name:"Apply to source drafts",exact:true}).click(); break;
        case "change-close": await page.getByRole("button",{name:"Close change preview",exact:true}).click(); break;
        case "workspace-search-query": {
          await menu("Edit", "Find in workspace");
          const panel = page.getByRole("dialog", { name: "Find in workspace", exact: true });
          await panel.getByRole("textbox", { name: "Workspace search query" }).fill(request.query);
          await panel.getByRole("checkbox", { name: "Regular expression", exact: true }).setChecked(!!request.regex);
          await panel.getByRole("checkbox", { name: "Match case", exact: true }).setChecked(!!request.matchCase);
          await panel.getByRole("checkbox", { name: "Whole word", exact: true }).setChecked(!!request.wholeWord);
          await panel.getByRole("button", { name: "Search", exact: true }).click();
          await panel.getByText(/\d+ occurrences/).waitFor();
          value = { text: await panel.innerText(), size: await editor(request.path).locator("..").evaluate(node => ({ width: node.clientWidth, height: node.clientHeight })) }; break;
        }
        case "workspace-search-hit": await page.getByRole("dialog", { name: "Find in workspace", exact: true }).getByRole("button", { name: request.label, exact: true }).click(); break;
        case "workspace-search-notice": value = await page.getByRole("dialog", { name: "Find in workspace", exact: true }).innerText(); break;
        case "workspace-search-close": await page.getByRole("button", { name: "Close workspace search", exact: true }).click(); break;
        case "everywhere-open":
          if(request.via==="shortcut")await page.keyboard.press(process.platform==="darwin"?"Meta+p":"Control+p");else await menu("Edit","Search Everywhere");
          await page.getByRole("dialog",{name:"Search Everywhere",exact:true}).waitFor();break;
        case "everywhere-query": {
          const panel=page.getByRole("dialog",{name:"Search Everywhere",exact:true});
          await panel.getByRole("combobox",{name:"Search scope",exact:true}).selectOption(request.kind??"all");
          await panel.getByRole("combobox",{name:"Search files, types, members and actions",exact:true}).fill(request.query);break;
        }
        case "everywhere-state": {
          const panel=page.getByRole("dialog",{name:"Search Everywhere",exact:true}),options=panel.getByRole("listbox").getByRole("option");
          value=await panel.evaluate(node=>{const options=[...node.querySelectorAll('[role="listbox"] [role="option"]')];return {text:node.innerText,options:options.map(item=>item.textContent),disabled:options.filter(item=>item.disabled).length,finished:!node.querySelector('button[aria-label="Read workspace"]').disabled};});
          if(request.path){value.source=await editor(request.path).innerText();value.identity=await editor(request.path).getAttribute("data-simple-acceptance-identity");value.rect=await editor(request.path).locator("..").evaluate(node=>{const r=node.getBoundingClientRect();return {x:r.x,y:r.y,width:r.width,height:r.height};});}break;
        }
        case "everywhere-start":await page.getByRole("dialog",{name:"Search Everywhere",exact:true}).getByRole("button",{name:"Read workspace",exact:true}).click();break;
        case "everywhere-close":await page.getByRole("button",{name:"Close Search Everywhere",exact:true}).click();break;
        case "everywhere-choose": {
          const panel=page.getByRole("dialog",{name:"Search Everywhere",exact:true});
          if(request.keyboard)await panel.getByRole("combobox",{name:"Search files, types, members and actions",exact:true}).press("Enter");else await panel.getByRole("listbox").getByRole("option").nth(request.index??0).click();break;
        }
        case "mark-editor":value=await editor(request.path).evaluate(node=>node.dataset.simpleAcceptanceIdentity ||= crypto.randomUUID());break;
        case "editor-rect":value=await editor(request.path).locator("..").evaluate(node=>{const r=node.getBoundingClientRect();return {x:r.x,y:r.y,width:r.width,height:r.height};});break;
        case "analysis-open":
          await page.locator("nav").getByText("Edit", { exact: true }).click();
          await page.getByRole("button", { name: /^Workspace analysis(?: · |$)/ }).click();
          await page.getByRole("dialog",{name:"Workspace analysis",exact:true}).waitFor();break;
        case "analysis-start": await page.getByRole("button",{name:"Read workspace",exact:true}).click();break;
        case "analysis-close": await page.getByRole("button",{name:"Close analysis",exact:true}).click();break;
        case "analysis-state": {
          const panel=page.getByRole("dialog",{name:"Workspace analysis",exact:true});
          value={text:await panel.innerText(),finished:await panel.getByRole("button",{name:"Read workspace",exact:true}).isEnabled(),source:await editor(request.path).innerText(),size:await editor(request.path).locator("..").evaluate(node=>({width:node.clientWidth,height:node.clientHeight}))};break;
        }
        case "standalone-project-build": {
          const url = new URL(request.url);
          url.searchParams.set("path", "notes.txt");
          await page.goto(url.href);
          await editor("notes.txt").waitFor();
          await page.getByRole("button", { name: "Show projects in App.csproj", exact: true }).click();
          await page.getByRole("button", { name: "lib/Lib.csproj", exact: true }).waitFor();
          const configuration = page.getByRole("combobox", { name: "Build configuration" });
          await expect(configuration.getByRole("option", { name: "Checked · AnyCPU", exact: true })).toHaveCount(1);
          await configuration.selectOption({ label: "Checked · AnyCPU · net10.0" });
          const operation = request.rebuild ? "Rebuild" : "Build";
          const [response] = await Promise.all([
            page.waitForResponse(response => new URL(response.url()).pathname === "/api/project-members/build"
              && response.request().method() === "POST"),
            page.getByRole("button", { name: operation, exact: true }).click(),
          ]);
          if (!response.ok()) throw new Error(await response.text());
          expect(response.request().postDataJSON().operation).toBe(request.rebuild ? "rebuild" : undefined);
          expect((await response.json()).title).toBe(`${operation} · App.csproj`);
          expect(response.request().postDataJSON().configuration).toEqual({configuration: "Checked", platform: "AnyCPU", framework: "net10.0"});
          const showProblems = async () => {
            await page.locator("nav").getByText("Edit", { exact: true }).click();
            await page.getByRole("button", { name: /^Problems: \d+ reported$/ }).click();
          };
          await showProblems();
          const panel = page.getByRole("dialog", { name: "Workspace Problems" });
          const jump = panel.getByRole("button", { name: "Go to Source.cs:2", exact: true });
          await jump.waitFor({ timeout: 30000 });
          await expect(panel).toContainText("CS0103");
          await expect(panel).not.toContainText("BrowserOnly");
          await jump.click();
          const source = editor("Source.cs");
          await source.waitFor();
          const waitForCompilerCaret = name => page.waitForFunction(name => {
            const selection = document.getSelection(), anchor = selection?.anchorNode;
            const element = anchor?.nodeType === Node.ELEMENT_NODE ? anchor : anchor?.parentElement;
            const line = element?.closest('.cm-content[aria-label="Source.cs"] .cm-line');
            const column = line?.textContent?.indexOf(`{ ${name}();`) ?? -1;
            if (column < 0) return false;
            const prefix = document.createRange();
            prefix.selectNodeContents(line);
            prefix.setEnd(anchor, selection.anchorOffset);
            return prefix.toString().length === column + 2;
          }, name);
          await waitForCompilerCaret("Missing");
          await menu("Edit", "Next problem");
          await waitForCompilerCaret("AnotherMissing");
          await menu("Edit", "Previous problem");
          await waitForCompilerCaret("Missing");
          const marker = page.getByRole("button", { name: /Build error CS0103 at 2:/ });
          await marker.waitFor();
          await source.press(process.platform === "darwin" ? "Meta+ArrowUp" : "Control+Home");
          await page.keyboard.insertText("// unsaved change\n");
          await marker.waitFor({ state: "hidden" });
          await showProblems();
          await jump.click();
          await expect(panel).toContainText("Build source changed. Run the build again for a current location.");
          await expect(source).toContainText("// unsaved change");
          if (request.clean) {
            await panel.getByRole("button", { name: "Close Problems" }).click();
            await page.getByRole("tab", { name: "Files", exact: true }).click();
            await page.getByRole("button", { name: "Show projects in App.csproj", exact: true }).click();
            await page.getByRole("combobox", { name: "Build configuration" })
              .selectOption({ label: "Checked · AnyCPU · net10.0" });
            const [clean] = await Promise.all([
              page.waitForResponse(response => new URL(response.url()).pathname === "/api/project-members/build"
                && response.request().method() === "POST"),
              page.getByRole("button", { name: "Clean", exact: true }).click(),
            ]);
            if (!clean.ok()) throw new Error(await clean.text());
            const command = clean.request().postDataJSON();
            const receipt = await clean.json();
            expect(command.operation).toBe("clean");
            expect(command.configuration.framework).toBe("net10.0");
            expect(receipt.title).toBe("Clean · App.csproj");
            const query = new URLSearchParams({ manifest: command.manifest, workspace_id: command.workspace_id, terminal: receipt.id });
            const report = await page.request.get(new URL(`/api/project-members/build-diagnostics?${query}`, page.url()).href);
            expect(report.status()).toBe(404);
            await showProblems();
            await expect(panel).toContainText("CS0103");
          }
          if (request.artifacts) await page.screenshot({ path: `${request.artifacts}/standalone-build.png` });
          break;
        }
        case "problems-open": {
          await page.locator("nav").getByText("Edit", { exact: true }).click();
          const name = request.reported ? /^Problems: [1-9]\d* reported$/ : /^Problems: \d+ reported$/;
          await page.getByRole("button", { name }).click();
          await page.getByRole("dialog", { name: "Workspace Problems" }).waitFor();
          break;
        }
        case "problems-state": {
          const panel = page.getByRole("dialog", { name: "Workspace Problems" });
          const text = await panel.innerText();
          value = { text, current: Number(text.match(/(\d+) current locations/)?.[1] ?? 0), size: await editor(request.path).locator("..").evaluate(node => ({ width: node.clientWidth, height: node.clientHeight })) }; break;
        }
        case "problem-next": await menu("Edit", "Next problem"); break;
        case "problems-close": await page.getByRole("button", { name: "Close Problems", exact: true }).click(); break;
        case "semantic-query": {
          const content = editor(request.path);
          await content.focus();
          await page.keyboard.press(process.platform === "darwin" ? "Meta+ArrowUp" : "Control+Home");
          for (let count = 0; count < request.offset; count++) await page.keyboard.press("ArrowRight");
          if (request.query === "Search workspace symbols") page.once("dialog", dialog => dialog.accept(request.term ?? ""));
          if (request.requireSignature) {
            const hint = content.locator("xpath=ancestor::div[contains(@class,'cm-editor')][1]").locator(".cm-lsp-signature");
            await expect(hint).toBeVisible({ timeout: 20_000 });
          }
          await menu("Edit", request.query);
          const panel = page.getByRole("dialog", { name: "Semantic locations" });
          await panel.waitFor();
          await panel.getByRole("status").filter({ hasText: /locations|No results|unavailable|changed/i }).waitFor();
          value = { text: await panel.innerText(), size: await content.locator("..").evaluate(node => ({ width: node.clientWidth, height: node.clientHeight })) };
          break;
        }
        case "semantic-open":
          await page.getByRole("dialog", { name: "Semantic locations" }).getByRole("button", { name: request.label, exact: true }).click();
          await editor(request.path).waitFor(); break;
        case "semantic-refuse-name": {
          const panel = page.getByRole("dialog", { name: "Semantic locations" });
          await panel.getByRole("button", { name: request.label, exact: true }).click();
          await expect(workspaceStatus()).toContainText("The reported symbol has moved or changed");
          value = { sourceVisible: await editor(request.path).isVisible(), targetVisible: await editor(request.target).isVisible() };
          break;
        }
        case "semantic-retire-origin": {
          const read = url => url.pathname === "/api/file" && url.searchParams.get("path") === request.target;
          let release;
          const gate = new Promise(resolve => { release = resolve; });
          const handle = async route => { await gate; await route.continue(); };
          await page.route(read, handle);
          try {
            const requested = page.waitForRequest(item => item.method() === "GET" && read(new URL(item.url())));
            await page.getByRole("dialog", {name: "Semantic locations"}).getByRole("button", {name: request.label, exact: true}).click();
            await requested;
            const origin = editor(request.path);
            await origin.focus();
            await page.keyboard.press("ArrowRight");
            const replied = page.waitForResponse(item => item.request().method() === "GET" && read(new URL(item.url())));
            release();
            const reply = await replied;
            await reply.finished();
            await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
            const originTab = page.getByRole("tab", {name: request.path, exact: true});
            const targetTab = page.getByRole("tab", {name: request.target, exact: true});
            await page.locator("nav").getByText("Edit", {exact: true}).click();
            const back = await page.getByRole("button", {name: "Navigate back", exact: true}).isEnabled();
            await page.locator("nav").getByText("Edit", {exact: true}).click();
            const retained = await origin.count() === 1 && await origin.evaluate((node, old) => node === old, rememberedEditors.get(request.path));
            const caret = retained ? await origin.evaluate(async node => {
              const {EditorView} = await import("/node_modules/@codemirror/view/dist/index.js");
              return EditorView.findFromDOM(node).state.selection.main.head;
            }) : null;
            value = {status: reply.status(), targetTabs: await targetTab.count(), back, caret, retained,
              active: await originTab.getAttribute("aria-selected") === "true"};
          } finally { release(); await page.unroute(read, handle); }
          break;
        }
        case "completion-open": {
          const content=editor(request.path);await content.focus();
          if(request.selection){await content.evaluate(async(node,selection)=>{const {EditorView}=await import('/node_modules/@codemirror/view/dist/index.js'),{editorOffset}=await import('/src/simple/SourceText.ts');const view=EditorView.findFromDOM(node);view.dispatch({selection:{anchor:editorOffset(view.state,selection.anchor),head:editorOffset(view.state,selection.head)},userEvent:'select'});view.focus();},request.selection);}
          else if(!request.keepSelection){await page.keyboard.press(process.platform==="darwin"?"Meta+ArrowUp":"Control+Home");for(let count=0;count<request.offset;count++)await page.keyboard.press("ArrowRight");}
          await page.keyboard.press("Control+Space");
          const choices=page.locator(".cm-tooltip-autocomplete li");await choices.first().waitFor({timeout:1500}).catch(()=>{});value=await choices.allTextContents();break;
        }
        case "routed-language-completion": {
          const { path, trigger, label, prefix, detail, rust } = request;
          const url = new URL(request.url);
          if (rust) {
            url.searchParams.set("source-editor", "rust");
            if (!routedRustPages.has(page)) {
              await observeRustEditor();
              routedRustPages.add(page);
            }
          } else url.searchParams.set("path", request.projectPath ?? path);
          const content = rust
            ? page.getByRole("textbox", { name: path, exact: true }).and(page.locator("textarea.rust-editor-field"))
            : editor(path);
          let declared = false;
          let narrowed = false;
          const documentationReplies = new Set();
          const signatureReplies = [];
          const completionWire = [];
          function observe(socket) {
            const requests = new Map();
            const documentationRequests = new Map();
            const signatureRequests = new Map();
            const decode = data => typeof data !== "string" && data[0] === 2 ? JSON.parse(data.subarray(1).toString()) : null;
            socket.on("framesent", ({ payload }) => {
              const frame = decode(payload);
              if (["hick/completion", "textDocument/completion"].includes(frame?.method)) {
                requests.set(frame.id, frame.params.position);
                if (request.layout) completionWire.push({ request: frame.params });
              } else if (frame?.method === "completionItem/resolve") {
                documentationRequests.set(frame.id, frame.params.label);
              } else if (frame?.method === "textDocument/signatureHelp") {
                signatureRequests.set(frame.id, frame.params.position);
              }
            });
            socket.on("framereceived", ({ payload }) => {
              const frame = decode(payload);
              if (!frame) return;
              if (documentationRequests.has(frame.id)) {
                if (frame.result?.documentation) documentationReplies.add(documentationRequests.get(frame.id));
                documentationRequests.delete(frame.id);
              }
              const signaturePosition = signatureRequests.get(frame.id);
              if (signaturePosition) {
                signatureReplies.push({ position: signaturePosition, result: frame.result, error: frame.error });
                signatureRequests.delete(frame.id);
              }
              if (frame.method === "hick/serverCapabilities" &&
                frame.params?.capabilities?.completionProvider?.triggerCharacters?.includes(trigger.at(-1))) declared = true;
              const position = requests.get(frame.id);
              if (!position) return;
              requests.delete(frame.id);
              const items = Array.isArray(frame.result) ? frame.result : frame.result?.items;
              if (request.layout) completionWire.push({ position, error: frame.error, labels: items?.map(item => item.label) });
              if (position.line === request.line && position.character === request.character + prefix.length &&
                items?.some(item => item.label === label && item.detail === detail)) narrowed = true;
            });
          }
          page.on("websocket", observe);
          try {
            await page.goto(url.href);
            if (rust) await page.waitForFunction(() => window.rustEditorInstantiated === true);
            if (request.projectPath) {
              const entry = rust ? page.getByRole("textbox", { name: request.projectPath, exact: true }) : editor(request.projectPath);
              if (rust) await page.getByRole("button", { name: request.projectPath, exact: true }).click();
              await entry.waitFor();
            }
            if (rust || request.projectPath) await page.getByRole("button", { name: path, exact: true }).click();
            await content.waitFor();
            if (trigger) await expect.poll(() => declared, { timeout: 12_000 }).toBe(true);
            await content.focus();
            const original = await content.elementHandle();
            const state = () => content.evaluate((node, sourceEditor) => {
              const view = sourceEditor ? null : node.cmTile.root.view;
              const viewport = view?.scrollDOM ?? node.closest(".rust-editor");
              return {
                source: view ? view.state.doc.toString() : node.value,
                selection: view ? [view.state.selection.main.anchor, view.state.selection.main.head]
                  : [node.selectionStart, node.selectionEnd],
                viewport: [viewport.clientWidth, viewport.clientHeight],
                scroll: [viewport.scrollLeft, viewport.scrollTop],
                focus: node.ownerDocument.activeElement === node,
              };
            }, rust);
            const before = await state();
            expect(before.source).toBe(request.source);
            const start = request.anchor, end = start + label.length;
            expect(before.source.slice(start, end)).toBe(label);
            const from = start - trigger.length;
            const typed = before.source.slice(0, start) + prefix + before.source.slice(end);
            const caret = start + prefix.length;
            await content.evaluate((node, { rust, anchor, head }) => {
              if (rust) {
                node.setSelectionRange(anchor, head);
                node.dispatchEvent(new Event("select"));
              } else node.cmTile.root.view.dispatch({ selection: { anchor, head } });
            }, { rust, anchor: from, head: end });
            await expect.poll(async () => (await state()).selection).toEqual([from, end]);
            const choices = page.getByRole("option");
            const option = choices.filter({ hasText: detail }).first();
            if (trigger) {
              await page.keyboard.type(trigger);
              await expect(option).toBeVisible({ timeout: 8_000 });
            }
            await page.keyboard.type(prefix);
            await expect.poll(async () => (await state()).source).toBe(typed);
            if (!trigger) {
              await page.keyboard.press("Escape");
              await expect.poll(async () => {
                await page.keyboard.press("Control+Space");
                return option.waitFor({ timeout: 1_000 }).then(() => true, () => false);
              }, { timeout: 10_000 }).toBe(true);
            }
            await expect.poll(() => narrowed, { timeout: 8_000 }).toBe(true);
            await expect(option).toBeVisible();
            async function selectOption(label) {
              const [target, current] = await choices.evaluateAll((rows, label) => [
                rows.findIndex(row => row.textContent.includes(label)),
                rows.findIndex(row => row.getAttribute("aria-selected") === "true"),
              ], label);
              expect(target).toBeGreaterThanOrEqual(0);
              expect(current).toBeGreaterThanOrEqual(0);
              for (let step = current; step !== target; step += Math.sign(target - current)) {
                await page.keyboard.press(target > current ? "ArrowDown" : "ArrowUp");
              }
              await expect(choices.nth(target)).toHaveAttribute("aria-selected", "true");
            }
            let selectedDocumentation;
            if (request.documentationGate) {
              const info = page.locator(".simple-rust-completion-info, .cm-provider-completion-info");
              await expect(info).toContainText("Documentation for pricePerItem.");
              await selectOption(request.heldDocumentation);
              await expect.poll(() => stat(request.documentationGate + ".held").then(() => true, () => false)).toBe(true);
              await selectOption(label);
              selectedDocumentation = request.deferredDocumentation[label];
              await expect(info).toContainText(selectedDocumentation);
              expect(await state()).toEqual({ ...before, source: typed, selection: [caret, caret] });
              const selectedInfo = await info.elementHandle();
              await writeFile(request.documentationGate, "");
              await expect.poll(() => documentationReplies.has(request.heldDocumentation)).toBe(true);
              await page.evaluate(() => new Promise(resolve => requestAnimationFrame(() => requestAnimationFrame(resolve))));
              await expect(info).toContainText(selectedDocumentation);
              expect(await info.evaluate((node, original) => node === original, selectedInfo)).toBe(true);
              await expect(choices.filter({ hasText: label })).toHaveAttribute("aria-selected", "true");
              expect(await state()).toEqual({ ...before, source: typed, selection: [caret, caret] });
            } else {
              await selectOption(detail);
            }
            await page.keyboard.press("Tab");
            const accepted = { ...before, selection: [end, end] };
            await expect.poll(state).toEqual(accepted);
            const mod = process.platform === "darwin" ? "Meta" : "Control";
            await page.keyboard.press(mod + "+z");
            await expect.poll(state).toEqual({ ...before, source: typed, selection: [caret, caret] });
            await page.keyboard.press(mod + "+Shift+z");
            await expect.poll(state).toEqual(accepted);
            let signature;
            if (request.callParameters) {
              const parameters = request.callParameters;
              const select = (start, end = start) => content.evaluate((node, { rust, start, end }) => {
                if (rust) {
                  node.setSelectionRange(start, end);
                  node.dispatchEvent(new Event("select"));
                } else node.cmTile.root.view.dispatch({ selection: { anchor: start, head: end } });
              }, { rust, start, end });
              await select(start, end);
              await page.keyboard.insertText("checkout(");
              const opening = before.source.slice(0, start) + "checkout(";
              const suffix = before.source.slice(end);
              const active = page.locator(".cm-lsp-signature strong");
              await expect.poll(state).toEqual({ ...before, source: opening + suffix,
                selection: [opening.length, opening.length] });
              await expect(active).toHaveText(parameters.first, { timeout: 8_000 });
              await page.keyboard.insertText(parameters.typed);
              const next = opening + parameters.typed;
              await expect.poll(state).toEqual({ ...before, source: next + suffix,
                selection: [next.length, next.length] });
              await expect(active).toHaveText(parameters.second, { timeout: 8_000 });
              const signatureGate = request.documentationGate + ".signature";
              const repliesBeforeHold = signatureReplies.length;
              await writeFile(signatureGate + "-armed", "");
              await select(opening.length);
              await expect.poll(() => stat(signatureGate + "-held").then(() => true, () => false)).toBe(true);
              await select(next.length);
              await page.keyboard.insertText("2");
              const changed = next + "2";
              await expect.poll(state).toEqual({ ...before, source: changed + suffix,
                selection: [changed.length, changed.length] });
              await expect(active).toHaveText(parameters.second, { timeout: 8_000 });
              await writeFile(signatureGate, "");
              const firstColumn = request.character + "checkout(".length;
              await expect.poll(() => signatureReplies.slice(repliesBeforeHold).find(reply =>
                reply.position.line === request.line && reply.position.character === firstColumn
              )?.result).toBeNull();
              await expect(active).toHaveText(parameters.second);
              expect(await state()).toEqual({ ...before, source: changed + suffix,
                selection: [changed.length, changed.length] });
              signature = { source: changed + suffix, caret: changed.length,
                parameter: await active.textContent(), staleReplyRetired: true };
            }
            expect(await content.evaluate((node, previous) => node === previous, original)).toBe(true);
            value = { before: before.source, typed, accepted, selectedDocumentation, signature };
          } catch (error) {
            if (request.layout) error.message += "\nCompletion wire " + JSON.stringify(completionWire.slice(-12));
            throw error;
          } finally {
            page.off("websocket", observe);
          }
          break;
        }
        case "member-and-call-completion": {
          const content = request.rust
            ? page.getByRole("textbox", { name: request.path, exact: true }).and(page.locator("textarea.rust-editor-field"))
            : editor(request.path);
          const { label, trigger, prefix, callParameters } = request;
          const requests = new Map();
          const offered = [];
          const signatures = new Map();
          const triggerCharacter = trigger.at(-1);
          let declared = false, draftUri;
          page.on("websocket", socket => {
            const decode = data => typeof data !== "string" && data[0] === 2 ? JSON.parse(data.subarray(1).toString()) : undefined;
            socket.on("framesent", ({ payload }) => {
              const frame = decode(payload);
              if (request.draftSource && frame?.method === "textDocument/didOpen" && frame.params.textDocument.text === request.draftSource) {
                draftUri = frame.params.textDocument.uri;
              }
              if (["hick/completion", "textDocument/completion", "textDocument/signatureHelp"].includes(frame?.method)) {
                requests.set(frame.id, frame);
              }
            });
            socket.on("framereceived", ({ payload }) => {
              const frame = decode(payload);
              if (frame?.method === "hick/serverCapabilities" &&
                frame.params?.capabilities?.completionProvider?.triggerCharacters?.includes(triggerCharacter)) declared = true;
              const sent = requests.get(frame?.id);
              if (!sent) return;
              requests.delete(frame.id);
              if (sent.method === "textDocument/signatureHelp") {
                const { line, character } = sent.params.position;
                signatures.set(`${line}:${character}`, frame.result ?? frame.error);
                return;
              }
              const items = Array.isArray(frame.result) ? frame.result : frame.result?.items;
              if (items?.some(item => item.label.trim() === label && item.data?.hickory_completion)) offered.push(sent.params);
            });
          });
          const url = new URL(request.url);
          if (request.draftSource) {
            await page.goto(url.href);
            await menu("View", "Agent");
            await content.fill(request.draftSource);
            await expect.poll(() => draftUri).toMatch(/^hick-draft:\/\/\/[0-9a-f]{32}\.md$/);
            await content.evaluate((node, label) => {
              const view = node.cmTile.root.view;
              const anchor = view.state.doc.toString().lastIndexOf(label);
              view.dispatch({ selection: { anchor }, scrollIntoView: true });
            }, label);
          } else if (request.rust) {
            await observeRustEditor();
            url.searchParams.set("source-editor", "rust");
            await page.goto(url.href);
            await page.waitForFunction(() => window.rustEditorInstantiated === true);
            let folder = page.locator("[aria-label=Files]");
            for (const name of request.path.split("/").slice(0, -1)) {
              const summary = folder.locator("summary").and(page.getByText(name, { exact: true }));
              if (!await summary.evaluate(node => node.parentElement.open)) await summary.click();
              folder = summary.locator("..");
            }
            await folder.getByTitle(request.path, { exact: true }).click();
          } else {
            url.searchParams.set("path", request.path);
            await page.goto(url.href);
          }
          await content.waitFor();
          await expect.poll(() => declared, { timeout: 30_000 }).toBe(true);
          if (request.revealSource) {
            await page.getByRole("button", { name: "Edit source text", exact: true }).click();
            await expect(content.getByText("book.priceCents", { exact: false })).toBeVisible();
          }
          await content.focus();
          const original = await content.elementHandle();
          const state = () => content.evaluate(node => {
            if (node instanceof HTMLTextAreaElement) {
              const viewport = node.closest(".rust-editor");
              return { source: node.value, caret: node.selectionEnd, height: viewport.clientHeight,
                scroll: viewport.scrollTop, focus: node === node.ownerDocument.activeElement };
            }
            const view = node.cmTile.root.view;
            return { source: view.state.doc.toString(), caret: view.state.selection.main.head,
              height: view.scrollDOM.clientHeight, scroll: view.scrollDOM.scrollTop, focus: view.hasFocus };
          });
          const select = (from, to) => content.evaluate((node, [anchor, head]) => {
            if (node instanceof HTMLTextAreaElement) {
              node.setSelectionRange(anchor, head);
              node.dispatchEvent(new Event("select"));
            } else node.cmTile.root.view.dispatch({ selection: { anchor, head } });
          }, [from, to]);
          const before = await state();
          const start = before.source.lastIndexOf(label), end = start + label.length;
          const column = start - before.source.lastIndexOf("\n", start) - 1;
          const rows = page.getByRole("option");
          const option = rows.filter({ has: page.getByText(label, { exact: true }) }).first();
          if (callParameters?.existing) {
            // The configured C# server advertises capabilities before its project is loaded.
            await select(end, end);
            await expect.poll(async () => {
              await page.keyboard.press("Control+Space");
              const visible = await option.waitFor({ timeout: 1200 }).then(() => true, () => false);
              await page.keyboard.press("Escape");
              return visible;
            }, { timeout: 25_000 }).toBe(true);
          }
          await select(start - trigger.length, end);
          await page.keyboard.type(trigger);
          await expect(option).toBeVisible({ timeout: 15_000 });
          expect(offered.some(({ position, context, textDocument }) =>
            position.character === column && context?.triggerCharacter === triggerCharacter &&
            (!request.draftSource || textDocument.uri === draftUri))).toBe(true);
          await page.keyboard.type(prefix);
          const prefixEnd = start + prefix.length;
          await expect.poll(() => offered.some(({ position }) => position.character === column + prefix.length), { timeout: 18_000 }).toBe(true);
          await expect(option).toBeVisible();
          const target = await option.getAttribute("id");
          const indexes = await rows.evaluateAll((elements, targetId) => [
            elements.findIndex(element => element.id === targetId),
            elements.findIndex(element => element.getAttribute("aria-selected") === "true"),
          ], target);
          const moves = indexes[0] - indexes[1];
          for (let step = 0; step < Math.abs(moves); step++) await page.keyboard.press(moves > 0 ? "ArrowDown" : "ArrowUp");
          await expect(option).toHaveAttribute("aria-selected", "true");
          await page.keyboard.press("Tab");
          try {
            await expect.poll(state).toEqual({ ...before, caret: end });
          } catch (error) {
            const acceptance = await content.evaluate(async node => {
              const { readCompletionAcceptance } = await import("/src/lsp/completionAcceptance.ts");
              return readCompletionAcceptance(node.cmTile.root.view);
            });
            error.message += "\nCompletion outcome " + JSON.stringify(acceptance);
            throw error;
          }
          const mod = process.platform === "darwin" ? "Meta" : "Control";
          await page.keyboard.press(mod + "+z");
          const typed = before.source.slice(0, start) + prefix + before.source.slice(end);
          await expect.poll(state).toEqual({ ...before, source: typed, caret: prefixEnd });
          await page.keyboard.press(mod + "+Shift+z");
          await expect.poll(state).toEqual({ ...before, caret: end });
          let argument, activeParameterReported;
          if (callParameters) {
            const active = page.locator(".cm-lsp-signature strong");
            if (callParameters.existing) {
              const [first, second] = callParameters.existing;
              await select(first, first);
              await expect(active).toHaveText(callParameters.first, { timeout: 10_000 });
              await select(second, second);
              const lines = before.source.slice(0, second).split("\n");
              const secondPosition = `${lines.length - 1}:${lines.at(-1).length}`;
              const response = () => signatures.get(secondPosition);
              await expect.poll(() => response()?.signatures?.length, { timeout: 10_000 }).toBeGreaterThan(0);
              const help = response();
              const signature = help.signatures[help.activeSignature ?? 0];
              activeParameterReported = (signature.activeParameter ?? help.activeParameter) != null;
              if (!activeParameterReported) await expect(page.locator(".cm-lsp-signature")).toHaveText(signature.label);
            } else {
              await select(start, end);
              if (request.rust) {
                await page.keyboard.insertText("checkout");
                await content.press("Escape");
                await page.keyboard.press("(");
              } else {
                await page.keyboard.insertText("checkout(");
              }
              const call = before.source.slice(0, start) + "checkout(";
              const suffix = (request.rust ? ")" : "") + before.source.slice(end);
              await expect.poll(async () => (await state()).source).toBe(call + suffix);
              await expect(active).toHaveText(callParameters.first, { timeout: 10_000 });
              await page.keyboard.insertText(callParameters.typed);
              await expect.poll(async () => (await state()).source).toBe(call + callParameters.typed + suffix);
            }
            if (activeParameterReported !== false) {
              await expect(active).toHaveText(callParameters.second, { timeout: 10_000 });
              argument = await active.textContent();
            }
          }
          expect(await content.evaluate((node, previous) => node === previous, original)).toBe(true);
          value = { editor: request.rust ? "Rust-backed textarea" : "CodeMirror", accepted: end, undone: prefixEnd,
            active: argument, activeParameterReported, viewport: before.height, scroll: before.scroll,
            ...(draftUri ? { uri: draftUri } : {}) };
          break;
        }
        case "completion-pick":await page.locator(".cm-tooltip-autocomplete li").filter({hasText:request.title}).first().click();break;
        case "completion-cancel":await editor(request.path).press("Escape");await page.waitForFunction(()=>document.querySelector(".workspace-menu-status")?.textContent.includes("Completion cancelled"));break;
        case "completion-drain":await page.waitForTimeout(150);value=await workspaceStatus().textContent();break;
        case "completion-choose": {
          await page.locator(".cm-tooltip-autocomplete li").filter({hasText:request.title}).first().click();
          await page.waitForFunction(()=>{const text=document.querySelector(".workspace-menu-status")?.textContent??"";return text.includes("Completion")&&!text.includes("Resolving completion");});value=await workspaceStatus().textContent();break;
        }
        case "redo":await editor(request.path).press(process.platform==="darwin"?"Meta+Shift+z":"Control+y");break;
        case "focus-source":await editor(request.path).focus();await page.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve))));break;
        case "type-source-selection":await editor(request.path).focus();await page.keyboard.insertText(request.text);break;
        case "proposal-new-note":{await menu("File","New Tab");const node=page.locator('.cm-content[aria-label^="Untitled-"]');await node.waitFor();await node.focus();await page.keyboard.insertText(request.text);const path=await node.getAttribute("aria-label"),label=await node.locator('xpath=ancestor::section[contains(@class,"group")]').getByRole("tab",{selected:true}).innerText();value={path,label};break;}
        case "proposal-activate-note":await page.getByRole("tab",{name:request.label,exact:true}).click();await editor(request.path).waitFor();break;
        case "proposal-editor-context":{
          await menu("View","Agent");const draft=page.locator(".agent-composer .cm-content");await draft.waitFor();await draft.focus();await page.keyboard.press(process.platform==="darwin"?"Meta+A":"Control+A");await page.keyboard.insertText("Capture the owned complete editor snapshot for the scripted proposal witness.");
          let captured;const pattern="**/api/docs/workspace/agent",handler=async route=>{captured=route.request().postDataJSON()?.context;await route.fulfill({status:503,contentType:"application/json",body:JSON.stringify({error:"Owned fixture captured this non-live editor snapshot; the controlled ACP tool is launched separately."})});};
          await page.route(pattern,handler,{times:1});try{await page.getByRole("button",{name:"Send",exact:true}).click();await page.locator(".agent-body [role=alert]").filter({hasText:"Owned fixture captured"}).waitFor();if(!captured||captured.live!==false)throw Error("Actual AgentSession did not send a non-live context snapshot");value=captured;}finally{await page.unroute(pattern,handler);}
          await page.getByRole("button",{name:request.path,exact:true}).click();await editor(request.path).waitFor();break;
        }
        case "source-file-refresh":await menu("File","Refresh");break;
        case "proposal-open":await menu("View","Agent proposal review");await page.waitForFunction(()=>{const notice=document.querySelector('[aria-label="Agent proposal review"] > [role="status"]')?.textContent;return !!notice&&!notice.startsWith("Reading");});break;
        case "recorded-patch-review": {
          const card = page.locator(".agent-message").filter({has: editor(request.path)});
          const review = card.getByRole("button", { name: /^Review patch fence on line [0-9]+$/ });
          await review.click();
          const panel = page.getByRole("dialog", {name:"Agent proposal review", exact:true});
          const refusal = card.getByRole("alert");
          await panel.or(refusal).waitFor();
          if (await refusal.isVisible()) throw Error(await refusal.innerText());
          break;
        }
        case "proposal-select":{const panel=page.getByRole("dialog",{name:"Agent proposal review",exact:true});await panel.getByLabel("Retained agent proposal",{exact:true}).selectOption(request.token);await page.waitForFunction(()=>{const notice=document.querySelector('[aria-label="Agent proposal review"] > [role="status"]')?.textContent;return !!notice&&!notice.startsWith("Verifying");});value=await panel.innerText();break;}
        case "proposal-lose-report":await page.route("**/api/agent-proposals/report",route=>route.abort("failed"),{times:1});break;
        case "proposal-retry-report":{const panel=page.getByRole("dialog",{name:"Agent proposal review",exact:true}),button=panel.getByRole("button",{name:"Retry acknowledgment of recorded transition",exact:true});await button.click();await button.waitFor({state:"hidden"});value=await panel.innerText();break;}
        case "proposal-report-bodies":value=proposalReports;break;
        case "proposal-state":{const panel=page.getByRole("dialog",{name:"Agent proposal review",exact:true}),apply=panel.getByRole("button",{name:/^(Apply complete proposal to drafts|Save reviewed resource namespace)$/});value={text:await panel.innerText(),applyEnabled:await apply.isEnabled()};break;}
        case "proposal-apply":{const panel=page.getByRole("dialog",{name:"Agent proposal review",exact:true});await panel.getByRole("button",{name:request.resources?"Save reviewed resource namespace":"Apply complete proposal to drafts",exact:true}).click();await page.waitForFunction(()=>{const notice=document.querySelector('[aria-label="Agent proposal review"] > [role="status"]')?.textContent;return !!notice&&!notice.startsWith("Revalidating");});value=await panel.innerText();break;}
        case "proposal-close":await page.getByRole("dialog",{name:"Agent proposal review",exact:true}).getByRole("button",{name:"Close",exact:true}).click();break;
        case "session-reload":await page.reload();await page.locator('nav').waitFor();break;
        case "session-new-note":await menu('File','New Tab');{const input=page.locator('.cm-content[contenteditable="true"]').last();await input.focus();await page.keyboard.insertText(request.text);value=await input.getAttribute('aria-label');}break;
        case "session-open":await menu('View','Source recovery');await page.getByRole('dialog',{name:'Source recovery',exact:true}).getByRole('button',{name:'Editor sessions…',exact:true}).click();await page.getByRole('dialog',{name:'Editor session recovery',exact:true}).getByRole('button',{name:'Refresh sessions',exact:true}).waitFor();await page.waitForFunction(()=>document.querySelector('[role="dialog"][aria-label="Editor session recovery"] [role="status"]')?.textContent.includes('Preview a private session'));break;
        case "session-read":{const panel=page.getByRole('dialog',{name:'Editor session recovery',exact:true});if(request.revision!==undefined)await panel.getByLabel('Retained revision '+request.client,{exact:true}).selectOption(String(request.revision));const button=panel.getByRole('button').filter({hasText:request.client}),wanted=request.revision??Number((await button.innerText()).match(/revision (\d+)/)?.[1]);await button.click();await page.waitForFunction(revision=>!!document.querySelector('[role="dialog"][aria-label="Editor session recovery"] select[aria-label="Captured buffer"]')&&Array.from(document.querySelectorAll('[role="dialog"][aria-label="Editor session recovery"] p')).some(node=>node.textContent==='Reading retained revision '+revision),wanted);value=await panel.innerText();break;}
        case "session-more":{const panel=page.getByRole('dialog',{name:'Editor session recovery',exact:true}),before=await panel.locator('[aria-label^="Forget private session "]').count();await panel.getByRole('button',{name:'More private sessions',exact:true}).click();await page.waitForFunction(previous=>{const panel=document.querySelector('[role="dialog"][aria-label="Editor session recovery"]');return panel&&Array.from(panel.querySelectorAll('button')).some(button=>button.textContent==='Refresh sessions'&&!button.disabled)&&(panel.querySelectorAll('[aria-label^="Forget private session "]').length>previous||!Array.from(panel.querySelectorAll('button')).some(button=>button.textContent==='More private sessions'));},before);value=await panel.innerText();break;}
        case "session-refresh":{const panel=page.getByRole('dialog',{name:'Editor session recovery',exact:true});await panel.getByRole('button',{name:'Refresh sessions',exact:true}).click();await page.waitForFunction(()=>document.querySelector('[role="dialog"][aria-label="Editor session recovery"] [role="status"]')?.textContent.includes('Preview a private session'));value=await panel.innerText();break;}
        case "session-forget":{const panel=page.getByRole('dialog',{name:'Editor session recovery',exact:true});await panel.getByRole('button',{name:'Forget private session '+request.client,exact:true}).click();const response=page.waitForResponse(response=>response.url().endsWith('/api/workspace/recovery/forget')&&response.request().method()==='POST');await panel.getByRole('button',{name:'Confirm forget entire private session '+request.client,exact:true}).click();await (await response).finished();await page.waitForFunction(()=>{const panel=document.querySelector('[role="dialog"][aria-label="Editor session recovery"]');return panel&&Array.from(panel.querySelectorAll('button')).some(button=>button.textContent==='Refresh sessions'&&!button.disabled);});value=await panel.innerText();break;}
        case "session-stop-forget":{const panel=page.getByRole('dialog',{name:'Editor session recovery',exact:true});await panel.getByRole('button',{name:'Stop retrying and refresh before another removal',exact:true}).click();await panel.getByRole('button',{name:'Refresh sessions',exact:true}).click();await page.waitForFunction(()=>document.querySelector('[role="dialog"][aria-label="Editor session recovery"] [role="status"]')?.textContent.includes('Preview a private session'));value=await panel.innerText();break;}
        case "session-state":{const panel=page.getByRole('dialog',{name:'Editor session recovery',exact:true});value={text:await panel.innerText(),readCount:await panel.getByRole('button').filter({hasText:/^Read /}).count(),more:await panel.getByRole('button',{name:'More private sessions',exact:true}).count()>0,revisions:await panel.locator('select[aria-label^="Retained revision "]').evaluateAll(nodes=>nodes.map(node=>({label:node.getAttribute('aria-label'),selected:node.value,values:Array.from(node.options).map(option=>option.value)})))};break;}
        case "session-close":await page.getByRole('dialog',{name:'Editor session recovery',exact:true}).getByRole('button',{name:'Close',exact:true}).click();break;
        case "session-restore":{const panel=page.getByRole('dialog',{name:'Editor session recovery',exact:true}),button=panel.getByRole('button',{name:'Recover complete session as draft copies',exact:true});if(request.inspect){value={enabled:await button.isEnabled(),text:await panel.innerText()};break;}if(request.stale&&!await button.isEnabled()){value=(await panel.innerText())+' Host editor lease changed; Restore disabled.';break;}await button.click();if(request.stale){value=await panel.innerText();break;}await panel.getByRole('button',{name:'Close',exact:true}).click();await page.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(resolve))));value=await page.locator('.cm-content').evaluateAll(async nodes=>{const {EditorView}=await import('/node_modules/@codemirror/view/dist/index.js');return nodes.map(node=>{const view=EditorView.findFromDOM(node);return {path:node.getAttribute('aria-label'),text:view.state.doc.toString(),anchor:view.state.selection.main.anchor,head:view.state.selection.main.head,y:view.scrollDOM.scrollTop};});});break;}
        case "recovery-open":await menu("View","Source recovery");await page.waitForFunction(()=>{const text=document.querySelector('[role="dialog"][aria-label="Source recovery"] [role="status"]')?.textContent;return !!text&&!text.startsWith("Reading");});break;
        case "recovery-read":{const panel=page.getByRole("dialog",{name:"Source recovery",exact:true});const settled=()=>page.waitForFunction(()=>{const text=document.querySelector('[role="dialog"][aria-label="Source recovery"] [role="status"]')?.textContent;return !!text&&!text.startsWith("Reading");});if(request.record){await panel.getByLabel("Retained record",{exact:true}).selectOption(request.record);await settled();}if(request.path){await panel.getByLabel("Recorded source",{exact:true}).selectOption(request.path);await settled();}await panel.getByLabel("Snapshot",{exact:true}).selectOption(request.snapshot);await settled();value=await panel.locator("pre").count()?await panel.locator("pre").textContent():null;break;}
        case "recovery-interrupted": {
          const panel=page.getByRole("dialog",{name:"Source recovery",exact:true});
          const section=panel.getByRole("region",{name:"Interrupted Move",exact:true});
          await section.waitFor();
          value={text:await section.innerText(),canComplete:await section.getByRole("button",{name:"Prepare Move completion",exact:true}).count()===1};
          break;
        }
        case "recovery-prepare":{const panel=page.getByRole("dialog",{name:"Source recovery",exact:true});await panel.getByRole("button",{name:request.completion?"Prepare Move completion":request.inverse?"Prepare inverse restoration":"Prepare restoration",exact:true}).click();await page.waitForFunction(()=>!Array.from(document.querySelectorAll('[role="dialog"][aria-label="Source recovery"] button')).find(button=>button.textContent==="Close")?.disabled);value=await panel.locator('[role="status"]').allTextContents();break;}
        case "recovery-publish":{const panel=page.getByRole("dialog",{name:"Source recovery",exact:true});await panel.getByRole("button",{name:request.completion?"Complete reviewed Move":"Restore reviewed saved sources and drafts",exact:true}).click();await page.waitForFunction(()=>!Array.from(document.querySelectorAll('[role="dialog"][aria-label="Source recovery"] button')).find(button=>button.textContent==="Close")?.disabled);value=await panel.locator('[role="status"]').allTextContents();break;}
        case "recovery-close":await page.getByRole("dialog",{name:"Source recovery",exact:true}).getByRole("button",{name:"Close",exact:true}).click();break;
        case "construction-open":await menu("View","Construction reading");await page.getByRole("dialog",{name:"Construction reading",exact:true}).waitFor();break;
        case "construction-read":{const panel=page.getByRole("dialog",{name:"Construction reading",exact:true});await panel.getByLabel("Construction entry",{exact:true}).fill(request.entry);await panel.getByLabel("Contributor or output (optional)",{exact:true}).fill(request.focus??"");await panel.getByRole("button",{name:"Read captured drafts",exact:true}).click();await page.waitForFunction(()=>{const text=document.querySelector('[role="dialog"][aria-label="Construction reading"] [role="status"]')?.textContent;return !!text&&!text.startsWith("Reading");});value=await panel.innerText();break;}
        case "construction-side":{const panel=page.getByRole("dialog",{name:"Construction reading",exact:true});await panel.getByRole("button",{name:request.after?"Draft construction":"Saved construction",exact:true}).click();value=await panel.locator("pre").first().textContent();break;}
        case "behavior-ready":{const panel=page.getByRole("dialog",{name:"Construction reading",exact:true});if(!request.retained)await page.waitForFunction(()=>{const statuses=document.querySelectorAll('[role="dialog"][aria-label="Construction reading"] [role="status"]');const notice=statuses[1]?.textContent;return !!notice&&!notice.startsWith("Reading");});value=await panel.innerText();break;}
        case "behavior-check":{const panel=page.getByRole("dialog",{name:"Construction reading",exact:true});const select=panel.getByLabel("Related check",{exact:true});const options=await select.locator("option").allTextContents(),index=options.findIndex(text=>text.startsWith(request.label+" ·"));if(index<0)throw Error("Related check absent: "+options.join(" / "));await select.selectOption({index});break;}
        case "behavior-check-options":value=await page.getByLabel("Related check",{exact:true}).locator("option").allTextContents();break;
        case "behavior-last-request":value=behaviorRequests.at(-1)??null;break;
        case "behavior-request-count":value=behaviorRequests.length;break;
        case "behavior-run-enabled":value=await page.getByRole("button",{name:"Run selected relevant test",exact:true}).isEnabled();break;
        case "behavior-source":{const panel=page.getByRole("dialog",{name:"Construction reading",exact:true}),select=panel.getByLabel("Related reading",{exact:true});const selected=await select.locator("option").evaluateAll((options,request)=>options.find(option=>option.textContent.startsWith(request.kind+" ·")&&option.textContent.includes(request.label))?.value,request);if(selected===undefined)throw Error("Declared reading absent");await select.selectOption(selected);await panel.getByRole("button",{name:"Read full captured source",exact:true}).click();await page.waitForFunction(()=>{const status=document.querySelector('[role="status"][aria-label="Source reading status"]')?.textContent;return !!status&&!status.startsWith("Reading");});const text=panel.getByLabel("Captured full reading",{exact:true});if(!await text.count())throw Error(await panel.getByRole("status",{name:"Source reading status",exact:true}).innerText());value={text:await text.textContent(),state:await text.locator("..").innerText()};break;}
        case "behavior-evidence":{const panel=page.getByRole("dialog",{name:"Construction reading",exact:true}),summary=panel.locator("summary").filter({hasText:/^Retained evidence ·/});if(!await summary.evaluate(node=>node.parentElement.open))await summary.click();value=await summary.locator("..").innerText();break;}
        case "behavior-refused":{await page.waitForFunction(()=>Array.from(document.querySelectorAll('[role="dialog"][aria-label="Construction reading"] article')).some(article=>article.querySelector('button')?.textContent==='Refresh retained outcome'&&/request-refused|admission-refused/.test(article.textContent??'')));value=await page.getByRole("dialog",{name:"Construction reading",exact:true}).innerText();break;}
        case "behavior-surface":{const panel=page.getByRole("dialog",{name:"Construction reading",exact:true});value=await panel.evaluate(node=>{const rect=node.getBoundingClientRect();return {position:getComputedStyle(node).position,width:rect.width,height:rect.height,bottom:rect.bottom,viewport:innerHeight,scrollable:node.scrollHeight>node.clientHeight};});break;}
        case "behavior-run":await page.getByRole("button",{name:"Run selected relevant test",exact:true}).click();break;
        case "behavior-finished":{const panel=page.getByRole("dialog",{name:"Construction reading",exact:true});await panel.getByText("Retained verification requests",{exact:true}).waitFor();for(let count=0;count<100;count++){const articles=panel.locator("article").filter({has:page.getByRole("button",{name:"Refresh retained outcome",exact:true})});const latest=articles.first();if((await latest.innerText()).includes("process-finished"))break;await latest.getByRole("button",{name:"Refresh retained outcome",exact:true}).click();await page.waitForTimeout(100);}value=await panel.innerText();break;}
        case "behavior-profiles":{const panel=page.getByRole("dialog",{name:"Construction reading",exact:true});await panel.getByRole("button",{name:"Choose profile for this check",exact:true}).click();await page.waitForFunction(()=>{const statuses=document.querySelectorAll('[role="dialog"][aria-label="Construction reading"] [role="status"]');const notice=statuses[1]?.textContent;return !!notice&&!notice.startsWith("Reading");});const choice=panel.getByLabel("Explicit verification profile",{exact:true});if(!await choice.count())throw Error("Profile admission: "+await panel.getByRole("status",{name:"Connected reading status",exact:true}).innerText());await choice.selectOption({label:request.label});break;}
        case "behavior-profile-run":await page.getByRole("button",{name:"Run user-declared profile for selected check",exact:true}).click();break;
        case "construction-close":await page.getByRole("dialog",{name:"Construction reading",exact:true}).getByRole("button",{name:"Close",exact:true}).click();break;
        case "construction-origin":{const panel=page.getByRole("dialog",{name:"Construction reading",exact:true}),button=panel.getByRole("button",{name:`Open ${request.phase} contributor ${request.path}`,exact:true}).first();if(!await button.isVisible())await panel.getByText("Compiler contribution ranges",{exact:true}).click();await button.click();if(request.stale){await panel.getByRole("status").filter({hasText:"Source changed"}).waitFor();value=await panel.innerText();}else await panel.waitFor({state:"detached"});break;}
        case "construction-history":await menu("Edit",request.redo?"Redo text edit":"Undo text edit");break;
        case "construction-source":value=await editor(request.path).evaluate(async (node,selection)=>{const {EditorView}=await import("/node_modules/@codemirror/view/dist/index.js"),{authoredSource,authoredOffset}=await import("/src/simple/SourceText.ts");const view=EditorView.findFromDOM(node);if(!view)throw new Error("Source editor unavailable.");return selection?{source:authoredSource(view.state),anchor:authoredOffset(view.state,view.state.selection.main.anchor),head:authoredOffset(view.state,view.state.selection.main.head)}:authoredSource(view.state);},!!request.selection);break;
        case "construction-set-source":await editor(request.path).click({position:{x:16,y:8}});await page.keyboard.press(process.platform === "darwin"?"Meta+A":"Control+A");if(request.source.length===0)await page.keyboard.press("Backspace");else await editor(request.path).evaluate((node,text)=>{const data=new DataTransfer();data.setData("text/plain",text);node.dispatchEvent(new ClipboardEvent("paste",{bubbles:true,cancelable:true,clipboardData:data}));},request.source);break;
        case "attribution-open":await menu("View","Saved file attribution");await page.waitForFunction(()=>{const text=document.querySelector('[role="dialog"][aria-label="Saved file attribution"] [role="status"]')?.textContent;return !!text&&!text.startsWith("Reading");});value=await page.getByRole("dialog",{name:"Saved file attribution",exact:true}).innerText();break;
        case "attribution-commit":await page.getByRole("button",{name:`Read commit for saved line ${request.line}`,exact:true}).click();await page.waitForFunction(()=>{const text=document.querySelector('[role="dialog"][aria-label="Repository history"] [role="status"]')?.textContent;return !!text&&!text.startsWith("Reading");});break;
        case "workspace-history":await menu("Edit",request.redo?"Redo workspace change":"Undo workspace change");break;
        case "resolution-compose":{const panel=page.locator('section[aria-label="Complete conflict resolution"]');await panel.getByRole('button',{name:'Compose conflict group…',exact:true}).click();await page.waitForFunction(()=>{const panel=document.querySelector('section[aria-label="Complete conflict resolution"]');return panel&&panel.querySelector('[role="status"]')?.textContent&&[...panel.querySelectorAll('button')].some(button=>button.textContent==='Compose conflict group…'&&!button.disabled);});value=await panel.innerText();break;}
        case "resolution-output":{const panel=page.locator('section[aria-label="Complete conflict resolution"]');if(!await panel.getByRole('textbox',{name:'Conflict destination 1',exact:true}).count())await panel.getByRole('button',{name:'Add explicit destination',exact:true}).click();await panel.getByRole('textbox',{name:'Conflict destination 1',exact:true}).fill(request.path);await panel.getByRole('combobox',{name:'Retained identity 1',exact:true}).selectOption(request.identity??request.path);await panel.getByRole('textbox',{name:'Composed resolution 1',exact:true}).fill(request.text);break;}
        case "resolution-preview":{const panel=page.locator('section[aria-label="Complete conflict resolution"]');await panel.getByRole('button',{name:'Preview complete resolution consequences',exact:true}).click();await page.waitForFunction(()=>{const panel=document.querySelector('section[aria-label="Complete conflict resolution"]');return panel&&[...panel.querySelectorAll('button')].some(button=>button.textContent==='Compose conflict group…'&&!button.disabled);});value=await panel.innerText();break;}
        case "resolution-act":{const panel=page.locator('section[aria-label="Complete conflict resolution"]'),name=request.kind==='draft'?'Apply text drafts only':request.kind==='stage'?'Stage complete saved group':'Save complete resolution group';await panel.getByRole('button',{name,exact:true}).click();await page.waitForFunction(()=>{const panel=document.querySelector('section[aria-label="Complete conflict resolution"]');return panel&&[...panel.querySelectorAll('button')].some(button=>['Compose conflict group…','Inspect original resolution request'].includes(button.textContent)&&!button.disabled);});value=await panel.innerText();break;}
        case "resolution-state":{const panel=page.locator('section[aria-label="Complete conflict resolution"]');value={text:await panel.innerText(),stage:await panel.getByRole('button',{name:'Stage complete saved group',exact:true}).count()?await panel.getByRole('button',{name:'Stage complete saved group',exact:true}).isEnabled():false};break;}
        case "local-history-open":await page.locator('nav').getByText('View',{exact:true}).click();await page.getByRole('button',{name:/^Local source history/}).click();await page.getByRole('dialog',{name:'Local source history',exact:true}).waitFor();await page.waitForFunction(()=>{const text=document.querySelector('[role="dialog"][aria-label="Local source history"] [role="status"]')?.textContent;return text&&!text.startsWith('Reading');});value=await page.getByRole('dialog',{name:'Local source history',exact:true}).innerText();break;
        case "local-history-select":{const panel=page.getByRole('dialog',{name:'Local source history',exact:true}),select=panel.getByRole('combobox',{name:'Retained save',exact:true});const id=request.id??await select.locator('option').evaluateAll(options=>options.find(option=>option.textContent.startsWith('published'))?.value);if(!id)throw Error('No published source history is available');await select.selectOption(id);await panel.getByRole('combobox',{name:'Snapshot',exact:true}).selectOption(request.side??'before');value={id,text:await panel.locator('pre').first().innerText(),draft:await panel.locator('pre').nth(1).innerText(),enabled:await panel.getByRole('button',{name:'Restore selected text to draft',exact:true}).isEnabled()};break;}
        case "local-history-restore":{const panel=page.getByRole('dialog',{name:'Local source history',exact:true});await panel.getByRole('button',{name:'Restore selected text to draft',exact:true}).click();await page.waitForFunction(()=>{const text=document.querySelector('[role="dialog"][aria-label="Local source history"] [role="status"]')?.textContent;return text&&!text.startsWith('Preview');});value=await panel.innerText();break;}
        case "local-history-close":await page.getByRole('dialog',{name:'Local source history',exact:true}).getByRole('button',{name:'Close',exact:true}).click();break;
        case "saved-status": {
          const saved = workspaceStatus().getByText(/ · Saved$/);
          await saved.waitFor({ state: "attached" }); value = await saved.textContent(); break;
        }
        case "source-copy-ready":await editor(request.path).waitFor();value={source:await editor(request.path).textContent(),status:await workspaceStatus().textContent()};break;
        case "history-state":value=await page.getByRole("dialog",{name:"Repository history",exact:true}).innerText();break;
        case "history-open":await menu("View",request.file?"Saved file history":"Repository history");await page.waitForFunction(()=>{const text=document.querySelector('[role="dialog"][aria-label="Repository history"] [role="status"]')?.textContent;return !!text&&!text.startsWith("Reading");});value=await page.getByRole("dialog",{name:"Repository history",exact:true}).innerText();break;
        case "history-read": {const panel=page.getByRole("dialog",{name:"Repository history",exact:true});await panel.getByRole("button",{name:`Read commit ${request.sha}`,exact:true}).click();await page.waitForFunction(()=>{const text=document.querySelector('[role="dialog"][aria-label="Repository history"] [role="status"]')?.textContent;return !!text&&!text.startsWith("Reading");});value=await panel.innerText();break;}
        case "history-file": {const select=page.getByRole("combobox",{name:"Historical file",exact:true}),valueToSelect=await select.locator("option").evaluateAll((options,path)=>options.find(option=>option.textContent.endsWith(` · ${path}`))?.value,request.path);if(valueToSelect===undefined)throw new Error(`Historical file unavailable: ${request.path}`);await select.selectOption(valueToSelect);break;}
        case "history-side":await page.getByRole("combobox",{name:"Historical side",exact:true}).selectOption(request.side);value=await page.getByLabel("Historical content",{exact:true}).innerText();break;
        case "history-close":await page.getByRole("dialog",{name:"Repository history",exact:true}).getByRole("button",{name:"Close",exact:true}).click();await page.getByRole("dialog",{name:"Repository history",exact:true}).waitFor({state:"detached"});break;
        case "commit-open": {
          await menu("File", "Commit…");
          await expect(page.getByRole("tab", {name:"Commit", exact:true})).toHaveCount(1);
          const commitPane = page.getByRole("region", {name:"Commit", exact:true});
          await expect(commitPane).toBeVisible();
          await expect(page.getByRole("dialog", {name:"Repository changes", exact:true})).toHaveCount(0);
          value = await commitPane.getByRole("textbox", {name:"Commit message", exact:true}).inputValue();
          break;
        }
        case "commit-stage": {
          const panel = page.getByRole("region", {name:"Commit", exact:true});
          const checkbox = panel.getByRole("checkbox", {name:`Stage ${request.path}`, exact:true});
          await checkbox.click();
          await panel.getByRole("status", {name:"Repository change status", exact:true}).filter({hasText:"Saved paths staged"}).waitFor();
          await expect(checkbox).toBeChecked();
          break;
        }
        case "commit-publish": {
          const panel = page.getByRole("region", {name:"Commit", exact:true});
          if (request.amend) await panel.getByRole("checkbox", {name:"Amend last commit", exact:true}).check();
          await panel.getByRole("textbox", {name:"Commit message", exact:true}).fill(request.message);
          await panel.getByRole("button", {name:request.amend ? "Amend and Push" : "Commit", exact:true}).click();
          const receipt = panel.getByRole("status", {name:"Repository change status", exact:true}).filter({hasText:/^Committed /});
          value = await receipt.innerText();
          break;
        }
        case "commit-message":
          await page.getByRole("region", {name:"Commit", exact:true}).getByRole("textbox", {name:"Commit message", exact:true}).fill(request.message);
          break;
        case "commit-close":
          await page.getByRole("button", {name:"Close Commit", exact:true}).click();
          await expect(page.getByRole("region", {name:"Commit", exact:true})).toHaveCount(0);
          break;
        case "review-open":await menu("View","Repository changes");await page.waitForFunction(()=>{const text=document.querySelector('[role="dialog"][aria-label="Repository changes"] [role="status"][aria-label="Repository change status"]')?.textContent;return !!text&&!text.startsWith("Reading");});value=await page.getByRole("dialog",{name:"Repository changes",exact:true}).innerText();break;
        case "review-select": {const panel=page.getByRole("dialog",{name:"Repository changes",exact:true});await panel.getByRole("button",{name:`${request.staged?'Staged':'Working tree'} ${request.path}`,exact:true}).click();await panel.getByRole("heading",{name:`${request.path} · ${request.staged?'Staged':'Working tree'}`,exact:true}).waitFor();await page.waitForFunction(()=>{const text=document.querySelector('[role="dialog"][aria-label="Repository changes"] [role="status"][aria-label="Repository change status"]')?.textContent;return !!text&&!text.startsWith("Reading");});value=await panel.getByLabel("Git diff",{exact:true}).innerText();break;}
        case "review-stage":case "review-unstage": {const panel=page.getByRole("dialog",{name:"Repository changes",exact:true});await panel.getByRole("button",{name:request.action==="review-stage"?"Stage saved file":"Unstage file",exact:true}).click();await page.waitForFunction(()=>{const text=document.querySelector('[role="dialog"][aria-label="Repository changes"] [role="status"][aria-label="Repository change status"]')?.textContent??"";return text.startsWith("Saved paths ")||text.startsWith("Index result not confirmed");});value=await panel.getByRole("status",{name:"Repository change status",exact:true}).innerText();break;}
        case "review-conflict-read":{const panel=page.getByRole("region",{name:"Conflict stages",exact:true});await panel.getByRole("button",{name:"Inspect conflict stages",exact:true}).click();await panel.getByRole("status").filter({hasText:"Captured immutable Git stages"}).waitFor();value=await panel.innerText();break;}
        case "review-conflict-preview":{await page.getByRole("region",{name:"Conflict stages",exact:true}).getByRole("button",{name:"Preview this stage as source",exact:true}).click();const panel=page.getByRole("dialog",{name:"Workspace change preview",exact:true});await panel.getByRole("button",{name:"Apply to source drafts",exact:true}).waitFor();await page.getByRole("dialog",{name:"Repository changes",exact:true}).waitFor({state:"detached"});value=await panel.innerText();break;}
        case "review-conflict-stage":{const panel=page.getByRole("region",{name:"Conflict stages",exact:true});await panel.getByRole("button",{name:`Stage ${request.stage}${request.stage===1?' · Base':''}`,exact:true}).click();value=await panel.getByLabel("Conflict stage text",{exact:true}).textContent();break;}
        case "review-status":value=await page.getByRole("dialog",{name:"Repository changes",exact:true}).getByRole("status",{name:"Repository change status",exact:true}).innerText();break;
        case "review-close":await page.getByRole("dialog",{name:"Repository changes",exact:true}).getByRole("button",{name:"Close",exact:true}).click();break;
        case "template-next":await menu("Edit","Next template field");break;
        case "template-previous":await menu("Edit","Previous template field");break;
        case "template-choices":await menu("Edit","Choose template value");break;
        case "template-finish":await menu("Edit","Finish template editing");break;
        case "selected-source-text": value=await editor(request.path).evaluate(content=>{const selected=window.getSelection();return selected?.anchorNode&&content.contains(selected.anchorNode)?selected.toString():null;});break;
        case "caret-offset":
          value = await editor(request.path).evaluate(content => {
            const selection = window.getSelection(); if (!selection?.anchorNode || !content.contains(selection.anchorNode)) return null;
            // Logical editor lines are block elements: Range.toString omits
            // their separating source newlines. Count those boundaries too.
            const line = (selection.anchorNode.nodeType === Node.ELEMENT_NODE ? selection.anchorNode : selection.anchorNode.parentElement)?.closest(".cm-line");
            if (!line) return null;
            const rows = [...content.querySelectorAll(".cm-line")], index = rows.indexOf(line);
            const range = document.createRange(); range.selectNodeContents(line); range.setEnd(selection.anchorNode, selection.anchorOffset);
            return rows.slice(0, index).reduce((offset, row) => offset + row.textContent.length + 1, 0) + range.toString().length;
          }); break;
        case "semantic-close": await page.getByRole("button", { name: "Close semantic locations", exact: true }).click(); break;
        case "semantic-colors": value = await editor(request.path).locator('[class*="cm-st-"]').allTextContents(); break;
        case "append-with-cached-colors": {
          const content = editor(request.path);
          await content.click();
          await page.keyboard.press(process.platform === "darwin" ? "Meta+ArrowDown" : "Control+End");
          await page.keyboard.insertText(request.text);
          value = await content.locator('[class*="cm-st-"]').allTextContents();
          break;
        }
        case "select-table-cell-below-text": {
          const table = page.getByTestId("table-panel");
          const text = table.locator(`.table-panel__cell[data-row="${request.row}"][data-column="${request.column}"]`);
          const cell = text.locator("..");
          await cell.scrollIntoViewIfNeeded();
          const content = await text.boundingBox(), bounds = await cell.boundingBox();
          const contentBottom = content.y + content.height - bounds.y;
          // Aim below the text box and clear of the resize edge.
          if (bounds.height - contentBottom < 10) throw new Error("Expected room below cell text");
          const position = { x: bounds.width / 2, y: (contentBottom + bounds.height) / 2 };
          if (request.touch) await cell.tap({ position });
          else await cell.click({ position });
          const fullOutline = await cell.evaluate(element => {
            const outline = getComputedStyle(element);
            return outline.outlineStyle === "solid" && outline.outlineWidth === "2px"
              && outline.outlineOffset === "-2px" && getComputedStyle(element.firstElementChild).outlineStyle === "none";
          });
          value = {
            cell: await table.getByTestId("table-panel-name").textContent(),
            text: await table.locator(".table-panel__formula").inputValue(),
            fullOutline,
          };
          break;
        }
        case "table-focus-controls": {
          const table = page.getByTestId("table-panel");
          const formula = table.getByRole("textbox", { name: "Cell contents", includeHidden: true });
          const actions = table.getByRole("toolbar", { name: "Table", includeHidden: true });
          const scroll = table.getByTestId("table-panel-scroll");
          const cell = table.locator(`.table-panel__cell[data-row="${request.overlay ? 0 : 1}"][data-column="1"]`);
          const anchor = table.locator(".table-panel__grid-anchor");
          await cell.waitFor();
          await formula.waitFor({ state: "hidden" });
          await actions.waitFor({ state: "hidden" });
          const geometry = await scroll.boundingBox();
          await cell.click();
          await formula.waitFor();
          await actions.waitFor();
          const focusedGeometry = await scroll.boundingBox();
          const above = await formula.boundingBox(), below = await actions.boundingBox();
          const bounds = await anchor.boundingBox();
          let lastCellReachable;
          if (request.overlay) {
            const last = table.locator(".table-panel__cell").last();
            await scroll.evaluate(element => { element.scrollTop = element.scrollHeight; });
            const cellBounds = await last.boundingBox();
            lastCellReachable = cellBounds.y + cellBounds.height / 2 < below.y;
            await scroll.evaluate(element => { element.scrollTop = 0; });
          }
          let rowGutter, lineGutter, neighboringLines;
          if (request.adjacent) {
            rowGutter = await table.locator(".table-panel__gutter").first().boundingBox();
            lineGutter = await page.locator(".cm-gutters-before .cm-lineNumbers").boundingBox();
            neighboringLines = await table.evaluate(element => {
              const host = element.getRootNode() instanceof ShadowRoot ? element.getRootNode().host : element;
              const frame = host.closest(".cm-rendered-frame");
              const bounds = line => {
                const { top, bottom } = line.getBoundingClientRect();
                return [top, bottom];
              };
              return [bounds(frame.previousElementSibling), bounds(frame.nextElementSibling)];
            });
          }
          await formula.fill("Updated cell");
          if (request.adjacent) await page.locator(".cm-line").filter({ hasText: "After the table." }).click();
          else await formula.evaluate(input => input.blur());
          await formula.waitFor({ state: "hidden" });
          await actions.waitFor({ state: "hidden" });
          await cell.filter({ hasText: "Updated cell" }).waitFor();
          value = { geometry, focusedGeometry, bounds, above, below, rowGutter, lineGutter, neighboringLines, lastCellReachable };
          break;
        }
        case "table-dataflow-state": {
          const tables = page.locator('[data-testid="table-panel"]:not(.notebook-table *)');
          await tables.nth(2).waitFor();
          const totals = tables.nth(1).locator('.table-panel__cell[data-column="2"]');
          const receipt = tables.nth(2).locator('.table-panel__cell[data-row="1"][data-column="1"]');
          if (request.total !== undefined) { await receipt.filter({ hasText: request.total }).waitFor(); await page.getByRole("region", { name: "Read-only table" }).getByRole("cell", { name: request.total, exact: true }).waitFor(); }
          await totals.nth(1).filter({ hasText: new RegExp(`^${request.tea}$`) }).waitFor();
          await totals.nth(2).filter({ hasText: /^5$/ }).waitFor();
          value = { tea: await totals.nth(1).textContent(), cake: await totals.nth(2).textContent(), total: await receipt.textContent(), readonly: await page.getByRole("region", { name: "Read-only table" }).count() }; break;
        }
        case "table-dataflow-edit": {
          const cell = page.getByTestId("table-panel").nth(0).locator('.table-panel__cell[data-row="1"][data-column="1"]');
          await cell.dblclick(); const input = page.getByTestId("table-panel").nth(0).locator(".table-panel__input"); await input.fill(request.value); await input.press("Enter"); break;
        }
        case "refresh-recorded": await page.getByRole("button", { name: "Refresh recorded output", exact: true }).click(); break;
        case "native-output": {
          await page.goto(request.url);
          await page.evaluate(source => globalThis.renderNotebookOutput(source), request.source);
          const region = page.getByRole("region", { name: "Read-only table" }); await region.waitFor();
          value = { text: await region.textContent(), editable: await page.locator('.table-panel__formula:not(:disabled),[contenteditable="true"]').count() }; break;
        }
        case "native-table": {
          await page.close(); page = await browser.newPage({ viewport: { width: 900, height: 700 }, hasTouch: request.touch ?? false });
          nativeTable = { revision: "native:0", source: request.source, format: request.format, readonly: false, language: request.language, header: request.header ?? false, scope: request.scope, reserveControlSpace: request.reserveControlSpace };
          let revision = 0;
          await page.exposeBinding("tableHostMessage", async (_, json) => {
            const message = JSON.parse(json);
            if (message.kind === "ready") {
              await page.waitForFunction(() => !!globalThis.hickoryTable);
              await page.evaluate(snapshot => globalThis.hickoryTable.update(snapshot), nativeTable);
            } else if (message.kind === "formula") {
              try {
                const response = await fetch(`${request.backend}/api/formula/${message.operation}`, { method: message.operation === "languages" ? "GET" : "POST", headers: { "Content-Type": "application/json" }, ...(message.operation === "languages" ? {} : { body: JSON.stringify({ language: message.language, rows: message.rows, scope: message.scope }) }) });
                const value = await response.json();
                await page.evaluate(({ id, value, error }) => globalThis.hickoryTable.reply(id, value, error), { id: message.id, value, error: response.ok ? undefined : JSON.stringify(value) });
              } catch (error) { await page.evaluate(({ id, error }) => globalThis.hickoryTable.reply(id, null, error), { id: message.id, error: String(error) }); }
            } else if (message.kind === "change" && message.revision === nativeTable.revision && !nativeTable.readonly) {
              nativeTable = { ...nativeTable, source: message.source, revision: `native:${++revision}` };
              await page.evaluate(snapshot => globalThis.hickoryTable.update(snapshot), nativeTable);
            }
          });
          await page.addInitScript(() => { globalThis.HickoryTable = { postMessage: value => { void globalThis.tableHostMessage(value); } }; });
          await page.goto(request.url); await page.getByTestId("table-panel").waitFor(); break;
        }
        case "native-table-source": value = nativeTable.source; break;
        case "spreadsheet-select": {
          const table = page.getByTestId("table-panel");
          const cell = (r, c) => table.locator(`.table-panel__cell[data-row="${r}"][data-column="${c}"]`);
          await cell(request.row, request.column).click();
          if (request.endRow !== undefined) await cell(request.endRow, request.endColumn).click({ modifiers: ["Shift"] });
          value = await table.getByTestId("table-panel-name").textContent(); break;
        }
        case "spreadsheet-select-header": {
          const table = page.getByTestId("table-panel");
          const headers = request.axis === "row" ? ".table-panel__gutter:not(.table-panel__gutter--lane)" : ".table-panel__head";
          await table.locator(headers).nth(request.index).click();
          value = await table.getByTestId("table-panel-name").textContent(); break;
        }
        case "spreadsheet-fill": {
          const table = page.getByTestId("table-panel");
          const handle = table.getByRole("button", { name: "Fill selected cells" });
          const cell = table.locator(`.table-panel__cell[data-row="${request.row}"][data-column="${request.column}"]`);
          await handle.hover();
          const end = await cell.boundingBox();
          await page.mouse.down();
          try {
            await page.mouse.move(end.x + end.width / 2, end.y + end.height / 2, { steps: 5 });
            await table.locator(".table-fill-range").waitFor({ timeout: 2500 });
          } finally { await page.mouse.up(); }
          break;
        }
        case "spreadsheet-touch-range": {
          const table = page.getByTestId("table-panel");
          const cell = (r, c) => table.locator(`.table-panel__cell[data-row="${r}"][data-column="${c}"]`);
          await cell(request.row, request.column).click();
          const a = await cell(request.row, request.column).boundingBox(), b = await cell(request.endRow, request.endColumn).boundingBox();
          const input = await page.context().newCDPSession(page);
          const point = box => ({ x: box.x + box.width / 2, y: box.y + box.height / 2 });
          await input.send("Input.dispatchTouchEvent", { type: "touchStart", touchPoints: [point(a)] });
          await input.send("Input.dispatchTouchEvent", { type: "touchMove", touchPoints: [point(b)] });
          await input.send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] });
          await input.detach();
          value = await table.getByTestId("table-panel-name").textContent(); break;
        }
        case "spreadsheet-structure": await page.getByTestId("table-panel").getByRole("button", { name: request.button, exact: true }).click(); break;
        case "spreadsheet-formula-point": {
          const table = page.getByTestId("table-panel");
          const cell = (r, c) => table.locator(`.table-panel__cell[data-row="${r}"][data-column="${c}"]`);
          if (!request.continuing) await cell(request.row, request.column).click();
          const bar = table.locator(".table-panel__formula"); await bar.fill(request.prefix);
          const start = await cell(request.fromRow, request.fromColumn).boundingBox();
          const end = await cell(request.toRow, request.toColumn).boundingBox();
          const point = box => ({ x: box.x + box.width / 2, y: box.y + box.height / 2 });
          const picked = () => table.locator("[data-formula-reference]").evaluateAll(cells =>
            cells.filter(cell => {
              const content = cell.querySelector(".table-panel__cell, .table-panel__input");
              if (!content) return false;
              const background = getComputedStyle(content).backgroundColor;
              return background !== "transparent" && background !== "rgba(0, 0, 0, 0)";
            }).map(cell => [Number(cell.dataset.fillRow), Number(cell.dataset.fillColumn)]));
          let preview;
          if (request.touch) {
            const input = await page.context().newCDPSession(page);
            await input.send("Input.dispatchTouchEvent", { type: "touchStart", touchPoints: [point(start)] });
            await input.send("Input.dispatchTouchEvent", { type: "touchMove", touchPoints: [point(end)] });
            preview = await picked();
            await input.send("Input.dispatchTouchEvent", { type: "touchEnd", touchPoints: [] });
            await input.detach();
          } else {
            const from = point(start), to = point(end);
            await page.mouse.move(from.x, from.y);
            await page.mouse.down();
            try {
              await page.mouse.move(to.x, to.y, { steps: 8 });
              preview = await picked();
              if (request.releaseOutside) await page.mouse.move(to.x, start.y - start.height * 2, { steps: 1 });
            } finally { await page.mouse.up(); }
            await cell(request.hoverRow, request.hoverColumn).hover();
          }
          value = { draft: await bar.inputValue(), preview, picked: await picked() };
          break;
        }
        case "spreadsheet-formula": {
          const bar = page.getByTestId("table-panel").locator(".table-panel__formula");
          await bar.fill(request.value); await bar.press("Enter"); break;
        }
        case "spreadsheet-value": value = await page.getByTestId("table-panel").locator(`.table-panel__cell[data-row="${request.row}"][data-column="${request.column}"]`).textContent(); break;
        case "spreadsheet-language": await page.getByLabel("Formula language (session)").selectOption(request.language); break;
        case "spreadsheet-height": {
          const handle = page.getByLabel("Table height", { exact: true });
          await handle.focus(); await handle.press(request.key);
          value = await page.getByTestId("table-panel-scroll").evaluate(node => node.getBoundingClientRect().height); break;
        }
        case "table-edit": {
          const table = page.getByTestId("table-panel");
          await table.waitFor();
          const active = table.locator(".table-panel__input");
          if (!await active.count() || await active.inputValue() !== request.before) await table.getByRole("gridcell", { name: request.before, exact: true }).dblclick();
          const input = table.locator(".table-panel__input");
          await input.fill(request.value); await input.press("Enter");
          await table.getByRole("gridcell", { name: request.value, exact: true }).waitFor(); break;
        }
        case "table-keys": {
          const table = page.getByTestId("table-panel");
          const input = table.locator(".table-panel__input");
          if (await input.count() && await input.inputValue() === request.before) await input.focus();
          else await table.getByRole("gridcell", { name: request.before, exact: true }).click();
          for (const key of request.keys) await page.keyboard.press(key);
          value = await table.locator(".table-panel__input").count() ? await table.locator(".table-panel__input").inputValue() : await table.locator(".table-panel__cell--selected").textContent(); break;
        }
        case "table-open-caret": {
          const table = page.getByTestId("table-panel");
          await table.getByRole("gridcell", { name: request.before, exact: true }).dblclick();
          const input = table.locator(".table-panel__input");
          await input.press(process.platform === "darwin" ? "Meta+ArrowLeft" : "Home");
          for (let i = 0; i < request.offset; i++) await input.press("ArrowRight");
          break;
        }
        case "table-caret":
          value = await page.locator(".table-panel__input").evaluate(input => ({ start: input.selectionStart, end: input.selectionEnd })); break;
        case "table-grid":
          await page.getByRole("button", { name: /Render embedded content|Edit tables? as grids?/ }).click();
          await page.getByTestId("table-panel").waitFor(); break;
        case "resize-pane": {
          const grip = page.getByRole("separator", { name: "Resize panes" }).and(page.locator(`[aria-orientation="${request.orientation}"]`));
          const position = async () => Number(await grip.getAttribute("aria-valuenow"));
          await grip.hover();
          const cursor = await grip.evaluate(node => getComputedStyle(node).cursor);
          const before = await position();
          const box = await grip.boundingBox();
          const x = box.x + box.width / 2, y = box.y + box.height / 2;
          await page.mouse.move(x, y);
          await page.mouse.down();
          const pressed = await position();
          await page.mouse.move(x + (request.orientation === "vertical" ? 40 : 0), y + (request.orientation === "horizontal" ? 40 : 0));
          const color = await grip.evaluate(node => getComputedStyle(node).backgroundColor);
          await page.mouse.up();
          value = { cursor, color, before, pressed, after: await position(), released: await grip.getAttribute("data-resizing") === null };
          break;
        }
        case "resize-table-viewport": {
          const grip = page.getByRole("separator", { name: "Table height" });
          const grid = page.locator(".table-panel__grid");
          const scroll = page.getByTestId("table-panel-scroll");
          await grip.hover();
          const box = await grip.boundingBox();
          await page.mouse.move(box.x + box.width / 2, box.y + box.height / 2);
          await page.mouse.down();
          await page.mouse.move(box.x + box.width / 2, box.y + box.height / 2 + 600);
          await page.mouse.up();
          value = { viewport: await scroll.evaluate(node => node.clientHeight), rows: await grid.evaluate(node => node.offsetHeight) };
          break;
        }
        case "resize-gutter": {
          const grip = page.getByRole("separator", { name: "Resize right gutter" });
          const rail = page.locator(".editor-row > .cm-debug-rail");
          const maximum = async () => rail.evaluate(node => Number.parseFloat(getComputedStyle(node).getPropertyValue("--simple-rail-maximum")));
          await page.waitForFunction(() => !!document.querySelector(".editor-row > .cm-debug-rail")?.style.getPropertyValue("--simple-rail-maximum"));
          await grip.hover();
          const cursor = await grip.evaluate(node => getComputedStyle(node).cursor);
          const box = await grip.boundingBox();
          await page.mouse.move(box.x + box.width / 2, box.y + box.height / 2);
          await page.mouse.down();
          await page.mouse.move(box.x - 300, box.y + box.height / 2);
          const dragging = await grip.evaluate(node => getComputedStyle(node).backgroundColor);
          await page.mouse.up();
          const pointerWidth = await rail.evaluate(node => node.getBoundingClientRect().width);
          await grip.press("ArrowLeft");
          const keyboardWidth = await rail.evaluate(node => node.getBoundingClientRect().width);
          value = { cursor, dragging, pointerWidth, keyboardWidth, maximum: await maximum(), released: await grip.getAttribute("data-resizing") === null };
          break;
        }
        case "table-source":
          await page.getByRole("button", { name: /Edit source( text)?$/, exact: true }).click();
          await page.getByTestId("table-panel").waitFor({ state: "detached" }); break;
        case "content": value = await editor(request.path).innerText(); break;
        case "markdown-formatting": {
          const content = editor(request.path);
          await content.locator(".cm-md-h1").waitFor();
          value = await content.evaluate(element => {
            const style = selector => {
              const node = element.querySelector(selector);
              if (!node) return null;
              const css = getComputedStyle(node);
              return { text: node.textContent, weight: css.fontWeight, italic: css.fontStyle, size: parseFloat(css.fontSize) };
            };
            return { heading: style(".cm-md-h1"), bold: style(".cm-md-strong"), italic: style(".cm-md-em"), size: parseFloat(getComputedStyle(element).fontSize) };
          }); break;
        }
        case "motion-search": {
          await page.emulateMedia({ reducedMotion: request.reduced ? "reduce" : "no-preference" });
          const content = editor(request.path);
          const before = await content.evaluate(node => {
            const scroller = node.closest(".cm-scroller");
            return { text: node.textContent, x: scroller.scrollLeft, y: scroller.scrollTop,
              width: scroller.clientWidth, height: scroller.clientHeight };
          });
          const identity = await content.elementHandle();
          await menu("Edit", "Find and replace");
          const panel = page.locator(".cm-panels-top");
          const duration = await panel.evaluate(node => getComputedStyle(node).animationDuration);
          // Sample throughout the reveal, not just after it has settled.
          const samples = await content.evaluate(async node => {
            const scroller = node.closest(".cm-scroller"); const result = [];
            for (let frame = 0; frame < 12; frame++) {
              await new Promise(resolve => requestAnimationFrame(resolve));
              result.push({ text: node.textContent, x: scroller.scrollLeft, y: scroller.scrollTop,
                width: scroller.clientWidth, height: scroller.clientHeight });
            }
            return result;
          });
          const sameEditor = await content.evaluate((node, original) => node === original, identity);
          await page.getByLabel("close", { exact: true }).click();
          await identity.dispose();
          value = { duration, sameEditor, stable: samples.every(sample => JSON.stringify(sample) === JSON.stringify(before)) };
          break;
        }
        case "search-source":
          // DOM innerText adds a layout newline for an empty final CodeMirror line.
          value = (await editor(request.path).locator(".cm-line").allTextContents()).join("\n"); break;
        case "search-open": await menu("Edit", "Find and replace"); break;
        case "search-query":
          await page.getByLabel("Find", { exact: true }).fill(request.query);
          await page.getByLabel("Find", { exact: true }).dispatchEvent("change");
          await page.getByLabel("regexp", { exact: true }).setChecked(!!request.regex);
          await page.getByLabel("Replace", { exact: true }).fill(request.replacement);
          await page.getByLabel("Replace", { exact: true }).dispatchEvent("change"); break;
        case "search-replace-all": await page.getByRole("button", { name: "replace all", exact: true }).click(); break;
        case "search-close": await page.getByLabel("close", { exact: true }).click(); break;
        case "editor-size": value = await editor(request.path).locator("..").evaluate(node => ({ width: node.clientWidth, height: node.clientHeight })); break;
        case "fold":
        case "unfold": {
          const pane = editor(request.path).locator("xpath=ancestor::div[contains(@class, 'editor-row')][1]");
          const number = pane.locator(".cm-lineNumbers .cm-gutterElement").getByText(String(request.line), { exact: true });
          const row = await number.boundingBox();
          if (!row) throw new Error("Fold header is not visible");
          const markers = pane.locator(`.cm-foldGutter span[title="${request.action === "fold" ? "Fold" : "Unfold"} line"]`);
          let clicked = false;
          for (const marker of await markers.all()) {
            if (!await marker.isVisible()) continue; // CodeMirror keeps a hidden width spacer with the same glyph.
            const box = await marker.boundingBox();
            if (box && Math.abs(box.y + box.height / 2 - row.y - row.height / 2) < row.height / 2) {
              if (await marker.textContent() !== (request.action === "fold" ? "−" : "+")) throw new Error("Unexpected fold icon");
              const content = await editor(request.path).boundingBox();
              if (!content || box.x + box.width > content.x) throw new Error("Fold icon must be left of text");
              await marker.locator("..").click(); clicked = true; break;
            }
          }
          if (!clicked) throw new Error("No fold icon on requested line");
          break;
        }
        case "fold-count": value = await editor(request.path).locator(".cm-foldPlaceholder").count(); break;
        case "minimap": {
          const map = page.getByRole("navigation", { name: "Document minimap", exact: true }).last();
          await map.focus(); await map.press("End");
          value = await map.evaluate(element => element.getBoundingClientRect().width);
          break;
        }
        case "debug-threads":{
          const summary=page.getByLabel("Debug options",{exact:true}).last();if(!await summary.evaluate(node=>node.parentElement.open))await summary.click();const panel=summary.locator("..");await panel.getByRole("button",{name:"Read threads",exact:true}).click();
          await page.waitForFunction(()=>{const section=document.querySelector('[aria-label="Debugger threads"]');return !!section&&!section.textContent.includes('Reading adapter threads…');});if(!await summary.evaluate(node=>node.parentElement.open))await summary.click();
          value=await panel.locator('[aria-label="Debugger threads"]').evaluate(node=>{const select=node.querySelector('select');return {message:node.textContent,selected:select?.value??null,threads:select?Array.from(select.options,option=>({id:option.value,name:option.textContent})):[]};});break;
        }
        case "debug-thread-select":{
          const summary=page.getByLabel("Debug options",{exact:true}).last();if(!await summary.evaluate(node=>node.parentElement.open))await summary.click();await page.getByRole("combobox",{name:"Debugger thread",exact:true}).selectOption(String(request.id));
          await page.waitForFunction(id=>{const select=document.querySelector('select[aria-label="Debugger thread"]');return select?.value===id&&!select.disabled;},String(request.id));value=await page.getByLabel("Call stack",{exact:true}).locator('option').allTextContents();break;
        }
        case "adapter-source-request":{const summary=page.getByLabel("Debug options",{exact:true}).last();if(!await summary.evaluate(node=>node.parentElement.open))await summary.click();await summary.locator("..").getByRole("button",{name:"Read adapter source",exact:true}).click();break;}
        case "adapter-source-state":{const region=page.getByRole("region",{name:"Adapter-owned source",exact:true});value=await region.count()?{present:true,text:await region.innerText(),pre:await region.locator("pre").count()?await region.locator("pre").textContent():null,bold:await page.locator("b").count()>0}:{present:false,text:"",pre:null,bold:await page.locator("b").count()>0};break;}
        case "debug-frame-index":{const summary=page.getByLabel("Debug options",{exact:true}).last();if(!await summary.evaluate(node=>node.parentElement.open))await summary.click();const stack=page.getByLabel("Call stack",{exact:true}),options=await stack.locator('option').evaluateAll(options=>options.map(option=>({value:option.value,label:option.textContent})));const selected=options[request.index];if(!selected)throw Error('Requested deep frame absent: '+request.index+' of '+options.length);await stack.selectOption(selected.value);value={count:options.length,index:request.index,...selected};break;}
        case "debug-breakpoint-reading":{const options=page.getByLabel("Debug options",{exact:true}).last();if(!await options.evaluate(node=>node.parentElement.open))await options.click();const summary=page.getByText('Retained breakpoint intentions',{exact:true});if(!await summary.evaluate(node=>node.parentElement.open))await summary.click();if(request.next)await page.getByRole('button',{name:'Next breakpoint intentions',exact:true}).click();value=await page.getByLabel('Retained breakpoint reading',{exact:true}).innerText();break;}
        case "debug-breakpoint-condition":{const marker=editor(request.path).locator('..').locator('.cm-bp').first();await marker.click({button:'right'});const form=page.getByRole('dialog',{name:`Breakpoint on line ${request.line}`,exact:true});await form.getByLabel('Condition',{exact:true}).fill(request.condition);await form.getByLabel('Condition',{exact:true}).press('Enter');await form.waitFor({state:'hidden'});break;}
        case "debug-frame-select":{const summary=page.getByLabel("Debug options",{exact:true}).last();if(!await summary.evaluate(node=>node.parentElement.open))await summary.click();const stack=page.getByLabel("Call stack",{exact:true});const option=await stack.locator('option').evaluateAll((options,name)=>options.find(item=>item.textContent.startsWith(name+' —'))?.value,request.name);if(!option)throw Error('Requested frame absent: '+request.name+'; '+await stack.textContent());const label=await stack.locator('option').evaluateAll((options,value)=>options.find(item=>item.value===value)?.textContent,option);await stack.selectOption(option);value={label,line:Number(/ — line (\d+)$/.exec(label??'')?.[1]??0)};break;}
        case "debug-watch": {
          const surface = request.path ? editor(request.path).locator("xpath=ancestor::section[contains(@class, 'agent-message')][1]") : page;
          const summary = surface.getByLabel("Debug options", {exact:true}).last();
          const open = async () => {
            if (await summary.evaluate(node => node.parentElement.open)) return;
            if (await summary.isVisible()) await summary.click();
            else await selectGutterAction(summary);
          };
          await open();
          page.once('dialog', dialog => dialog.accept(request.expression));
          await summary.locator('..').getByRole('button', {name:'+ watch', exact:true}).click();
          const output = surface.getByLabel('Value of watch ' + request.expression, {exact:true});
          await output.waitFor({state:'attached'});
          await page.waitForFunction(({node, expected}) => !node.textContent.startsWith('No value reported')
            && (expected === undefined || node.textContent === expected), {node: await output.elementHandle(), expected:request.expected});
          await open();
          value = await output.textContent();
          break;
        }
        case "debug-expand":{
          const options=page.getByLabel("Debug options",{exact:true}).last();if(!await options.evaluate(node=>node.parentElement.open))await options.click();
          const names=[request.name,`'${request.name}'`,`"${request.name}"`];let button=null;for(const name of names){const candidate=page.getByRole('button',{name:`Expand value ${name}`,exact:true}).last();if(await candidate.count()){button=candidate;break;}}if(!button)throw Error('No current expandable value '+request.name);
          const node=button.locator('..'),id=await node.getAttribute('data-debug-value-node');await button.click();await page.waitForFunction(id=>{const node=document.querySelector(`[data-debug-value-node="${id}"]`);return !!node&&!node.textContent.includes('Reading children…');},id);value=await page.locator(`[data-debug-value-node="${id}"]`).textContent();break;
        }
        case "debug-move":{
          const options=page.getByLabel('Debug options',{exact:true}).last();if(!await options.evaluate(node=>node.parentElement.open))await options.click();const label=request.kind==='run_to'?'Run to line':'Move instruction pointer to line',button=page.getByRole('button',{name:label,exact:true}).last();if(!await button.count()){value={supported:false};break;}
          await page.getByLabel('Debugger target line',{exact:true}).last().fill(String(request.line));await button.click();await page.waitForFunction(line=>{const stack=document.querySelector('select[aria-label="Call stack"]');const option=stack?.selectedOptions?.[0];return !!option&&option.textContent.endsWith(' — line '+line);},String(request.line));value={supported:true};break;
        }
        case "workbook-link": {
          const link = editor(request.path).locator(".cm-md-link").filter({ hasText: "workbook.md" });
          await link.click();
          await editor(request.path).waitFor();
          await link.click({ modifiers: [process.platform === "darwin" ? "Meta" : "Control"] });
          const workbook = editor("workbook-demo/workbook.md");
          await workbook.waitFor();
          await workbook.locator(".cm-md-heading").first().waitFor();
          break;
        }
        case "architecture-preview": {
          const graph = page.locator(".rendered-diagram");
          const node = graph.getByTestId("graph-node-shop/receipt.ts");
          await node.waitFor({ timeout: 15000 });
          if (request.inspect_source) {
            await page.getByRole("button", { name: "Edit source text", exact: true }).click();
            await graph.waitFor({ state: "detached" });
            const source = await editor(request.path).innerText();
            if (!source.includes("function codeModelQuery()") || !source.includes("function buildDiagram(")) {
              throw new Error("The diagram's source must contain the repository's query and graph builder.");
            }
            await page.getByRole("button", { name: "Render embedded content", exact: true }).click();
            await node.waitFor({ timeout: 15000 });
          }
          const edge = graph.locator(".react-flow__edge").first();
          await edge.waitFor({ state: request.edge_count ? "attached" : "detached", timeout: 15000 });
          break;
        }
        case "architecture-link": {
          const preview = page.locator(".rendered-diagram").filter({ has: page.getByRole("button", { name: "Refresh diagram" }) });
          const node = preview.getByTestId("graph-node-shop/receipt.ts");
          try { await node.click({ timeout: 15000 }); }
          catch (error) {
            const hit = await node.evaluate(node => {
              const rect = node.getBoundingClientRect();
              const hit = node.getRootNode().elementFromPoint(rect.left + rect.width / 2, rect.top + rect.height / 2);
              const details = Array.from([node, node.parentElement, node.closest(".react-flow"), node.closest(".graph-editor")], el => {
                const r = el.getBoundingClientRect(), style = getComputedStyle(el);
                return { class: el.className, rect: [r.x,r.y,r.width,r.height], pointer: style.pointerEvents, position: style.position };
              });
              return { hit: hit?.className, details };
            });
            throw new Error(String(error) + "\n" + JSON.stringify(hit));
          }
          const target = editor(request.path);
          await target.waitFor();
          value = await target.evaluate(async node => {
            const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
            return EditorView.findFromDOM(node).state.selection.main.head;
          });
          break;
        }
        case "workbook-run":
          const rail = debugRail();
          const group = request.at === undefined ? rail : rail.locator(`.cm-debug-rail__group[data-source-offset="${request.at}"]`);
          const run = group.getByRole("button", { name: `Run ${request.target ?? "python fence"}`, exact: true, includeHidden: true });
          if (request.runOnly) {
            await expect(group.getByRole("button", { name: `Debug ${request.target}`, exact: true, includeHidden: true })).toHaveCount(0);
          }
          await run.waitFor({ state: "attached" });
          await selectGutterAction(run);
          await expect(page.getByRole("dialog", { name: "Run profiles" })).toHaveCount(0);
          await page.getByRole("tab", { name: "Terminal", exact: true }).waitFor();
          await page.getByRole("tab", { name: request.path.split("/").at(-1), exact: true }).click();
          await editor(request.path).waitFor();
          break;
        case "workbook-output":
          if (request.debug) {
            const tab = page.getByRole("tab", { name: "Debug Terminal", exact: true });
            if (await tab.getAttribute("aria-selected") !== "true") await tab.click();
            const pane = page.locator(".group").filter({ has: tab });
            await expect(pane.getByLabel("Terminal screen").locator(".xterm-rows")).toContainText(request.text);
            await page.getByRole("tab", { name: "workbook.md", exact: true }).click();
            await expect(page.locator(".cm-run-output")).toHaveCount(0);
          } else {
            await page.locator(".cm-run-output").filter({ hasText: request.text }).last().waitFor();
          }
          break;
        case "workbook-debug": {
          const rail = debugRail();
          const group = request.at === undefined ? rail : rail.locator(`.cm-debug-rail__group[data-source-offset="${request.at}"]`);
          const action = group.getByRole("button", { name: `Debug ${request.path}`, exact: true, includeHidden: true });
          await action.waitFor({ state: "attached", timeout: 5000 });
          await group.evaluate(group => {
            const rect = group.getBoundingClientRect();
            const rail = group.closest(".cm-debug-rail").getBoundingClientRect();
            if (rect.top < rail.top || rect.top > rail.bottom) {
              throw Error("Launch gutter outside viewport: " + JSON.stringify({ top: rect.top, rail: [rail.top, rail.bottom], offset: group.dataset.sourceOffset }));
            }
          });
          if (await action.isVisible()) await action.click();
          else await selectGutterAction(action);
          break;
        }
        case "debug-start":
          await page.getByRole("button", { name: `Debug ${request.path}`, exact: true }).click(); break;
        case "debug-continue": {
          if(request.shortcutPath){await editor(request.shortcutPath).press("F5");break;}
          const action=page.getByRole("button",{name:"Continue",exact:true,includeHidden:true});
          if(await action.isVisible())await action.click();else await selectGutterAction(action);
          break;
        }
        case "debug-step":
          await page.getByRole("button", { name: "Step over", exact: true }).click(); break;
        case "debug-stop":
          {const options=page.getByLabel("Debug options",{exact:true}).last();
          if(await options.count()&&await options.evaluate(node=>node.parentElement.open)){
            if(await options.isVisible())await options.click();else await selectGutterAction(options);
          }}
          {const action=page.getByRole("button",{name:"Stop",exact:true,includeHidden:true});
          if(await action.isVisible())await action.click();else await selectGutterAction(action);} break;
        case "debug-state": value = await page.locator(".debug-strip__status").allTextContents(); break;
        case "debug-locals":{const locals=page.getByRole("region",{name:/^Selected-frame (locals|values)$/});value=await locals.count()?await locals.textContent():"";break;}
        case "debug-wire":value=debugWire;break;
        case "source-tab":await page.getByRole("tab",{name:request.label,exact:true}).click();break;
        case "debug-diagnostics": value={text:await page.locator("body").innerText(),errors:pageErrors};break;
        case "debug-values": value = await page.locator(".cm-debug-value").allTextContents(); break;
        case "debug-breakpoint-remove": {
          const marks=editor(request.path).locator("..").locator(".cm-bp");
          if(await marks.count()!==1)throw Error("Expected exactly one held breakpoint in the owned editor");
          await marks.first().click();await marks.first().waitFor({state:"detached"});break;
        }
        case "debug-breakpoint":
          await page.getByLabel(`Set breakpoint on line ${request.line}`, { exact: true }).click(); break;
        case "indent-tabs":
          await editor(request.path).click();
          await page.keyboard.press(process.platform === "darwin" ? "Meta+ArrowDown" : "Control+End");
          await page.keyboard.press("Enter");
          await page.keyboard.press("Tab"); await page.keyboard.press("Tab");
          break;
        case "file-menu-items":
          await page.locator("nav").getByText("File", { exact: true }).click();
          value = await page.locator("nav details[open] button").allTextContents();
          await page.locator("nav").getByText("File", { exact: true }).click(); break;
        case "file-command":
          if (request.path !== undefined) page.once("dialog", dialog => dialog.accept(request.path));
          await menu("File", request.command); break;
        case "save": await menu("File", "Save"); break;
        case "split": await menu("View", "Split below"); break;
        case "move": await menu("View", "Move tab to next group"); break;
        case "undo": await editor(request.path).press(process.platform === "darwin" ? "Meta+z" : "Control+z"); break;
        case "close-tab": await menu("File", "Close tab"); break;
        case "alerts": value = await page.getByRole("alert").allTextContents(); break;
        case "tabs": value = await page.getByRole("tab").evaluateAll(nodes => nodes.map(node => { const copy = node.cloneNode(true); copy.querySelectorAll('[aria-hidden=true]').forEach(icon => icon.remove()); return copy.textContent; })); break;
        case "terminal": await menu("View", "Terminal"); break;
        case "terminal-draft": await page.locator(".terminal-screen .xterm-helper-textarea").focus(); await page.keyboard.insertText(request.text); break;
        case "terminal-key": await page.locator(".terminal-screen .xterm-helper-textarea").focus(); await page.keyboard.press(request.key); break;
        case "terminal-send": await page.locator(".terminal-screen .xterm-helper-textarea").press("Enter"); break;
        case "terminal-screen": value = await page.locator(".terminal-screen .xterm-rows").innerText(); break;
        case "terminal-size":
          value = await page.locator(".terminal-screen").evaluate(node => ({ width: node.clientWidth, height: node.clientHeight, separateInputs: node.parentElement.querySelectorAll("form,input,button").length })); break;
        case "terminal-resize": await page.setViewportSize({ width: request.width, height: request.height }); break;
        case "native-terminal-protocol": {
          const native = await browser.newPage({ viewport: { width: 640, height: 360 } });
          try {
            await native.addInitScript(() => { globalThis.messages = []; globalThis.TerminalHost = { postMessage: json => globalThis.messages.push(JSON.parse(json)) }; });
            await native.goto(request.url);
            await native.evaluate(() => globalThis.startInteractiveTerminal());
            await native.waitForFunction(() => globalThis.messages.some(message => message.kind === "resize"));
            await native.locator(".xterm-helper-textarea").focus();
            await native.keyboard.insertText("café 😀"); await native.keyboard.press("ArrowUp"); await native.keyboard.press("Control+c");
            await native.evaluate(() => {
              const bytes = new TextEncoder().encode("\x1b[?1049h\x1b[2J\x1b[H\x1b[31mred café 😀\x1b[0m");
              for (const byte of bytes) globalThis.writeInteractiveTerminal(btoa(String.fromCharCode(byte)));
            });
            await native.waitForFunction(() => interactiveTerminal.buffer.active.getLine(0).translateToString(true) === "red café 😀");
            await native.setViewportSize({width:800,height:480});
            await native.waitForFunction(() => globalThis.messages.filter(message => message.kind === "resize").length > 1);
            value = await native.evaluate(() => ({ input: globalThis.messages.filter(message => message.kind === "input").map(message => message.data).join(""), sizes: globalThis.messages.filter(message => message.kind === "resize"), color: interactiveTerminal.buffer.active.getLine(0).getCell(0).getFgColor(), cursor: interactiveTerminal.options.disableStdin, network: document.querySelector('meta[http-equiv="Content-Security-Policy"]').content }));
          } finally { await native.close(); }
          break;
        }
        case "terminal-eof": await page.locator(".terminal-screen .xterm-helper-textarea").press("Control+d"); break;
        case "agent": await menu("View", "Agent"); break;
        case "recorded-fence-run": {
          const card = request.path === "conversation/draft.md" ? page.locator("form.agent-composer")
            : editor(request.path).locator("xpath=ancestor::section[contains(@class, 'agent-message')][1]");
          const menu = card.getByLabel(`Fence actions on line ${request.opening}`, { exact: true });
          await menu.click();
          const [response] = await Promise.all([
            page.waitForResponse(reply => reply.request().method() === "POST" && reply.url().endsWith("/fence-run")),
            card.getByRole("button", {name: `Run python fence on line ${request.opening}`, exact: true}).click(),
          ]);
          if (!response.ok()) throw new Error(await response.text());
          const output = card.getByRole("region", { name: "Recorded fence run" });
          await output.getByText("Process exit 0", { exact: true }).waitFor();
          value = { address: response.request().postDataJSON(), output: await output.locator("pre").textContent() };
          await menu.click();
          break;
        }
        case "recorded-fence-debug": {
          const card = request.path === "conversation/draft.md" ? page.locator("form.agent-composer")
            : editor(request.path).locator("xpath=ancestor::section[contains(@class, 'agent-message')][1]");
          await card.getByLabel(`Set breakpoint on line ${request.breakpoint}`, { exact: true }).click();
          await card.getByLabel(`Fence actions on line ${request.opening}`, { exact: true }).click();
          await card.getByRole("button", {name: `Debug python fence on line ${request.opening}`, exact: true}).click();
          break;
        }
        case "recorded-fence-position": {
          const card = request.path === "conversation/draft.md" ? page.locator("form.agent-composer")
            : editor(request.path).locator("xpath=ancestor::section[contains(@class, 'agent-message')][1]");
          const line = card.locator(".cm-paused-line");
          value = await line.count() ? await line.evaluate(node => {
            const code = node.cloneNode(true);
            code.querySelectorAll('[contenteditable="false"]').forEach(widget => widget.remove());
            return code.textContent;
          }) : null;
          break;
        }
        case "pane-status-layout": {
          const status = name => page.getByLabel(name, { exact: true });
          const files = status("Files status");
          const history = status("Agent History status");
          const document = status("Document status");
          const bounds = async strip => {
            await expect(strip).toBeVisible();
            return await strip.boundingBox();
          };
          const bottom = box => box.y + box.height;
          await page.getByRole("tab", { name: "Files", exact: true }).click();
          await page.getByRole("button", { name: "notes.txt", exact: true }).click();
          await editor("notes.txt").waitFor();
          const filesBar = await bounds(files);
          const editorBar = await bounds(document);
          expect(filesBar.height).toBe(editorBar.height);
          expect(bottom(filesBar)).toBeCloseTo(bottom(editorBar), 0);
          expect(editorBar.x).toBeGreaterThan(filesBar.x + filesBar.width);
          await menu("View", "Agent History");
          await expect(history).toHaveText("3 conversations");
          expect(await bounds(history)).toEqual(filesBar);
          await editor("notes.txt").click();
          await menu("View", "Split below");
          const upper = await bounds(document);
          const lower = await bounds(page.locator(".pane-status:empty"));
          expect(upper.height).toBe(lower.height);
          expect(bottom(upper)).toBeLessThan(lower.y);
          expect(bottom(lower)).toBeCloseTo(bottom(filesBar), 0);
          break;
        }
        case "conversation-history-order": {
          const history = page.getByRole("region", { name: "Agent History" });
          const entries = history.locator(".file-tree > ul > li > .conversation-history-row > .conversation-history-title");
          await expect.poll(async () => (await entries.allTextContents()).map(label => label.replace(/^[○●]\s*/, "")))
            .toEqual(request.titles);
          break;
        }
        case "conversation-history-view": {
          const history = page.getByRole("region", { name: "Agent History" });
          if (!(await history.isVisible())) await menu("View", "Agent History");
          await history.getByRole("combobox", { name: "Conversation history view" }).selectOption(request.view);
          break;
        }
        case "conversation-history-entry": {
          const history = page.getByRole("region", { name: "Agent History" });
          const row = history.getByRole("button", { name: request.title, exact: true });
          await row.waitFor({ state: request.visible === false ? "hidden" : "visible" });
          if (request.open) await row.click();
          if (request.answer) {
            value = await page.getByRole("log", { name: "Conversation" })
              .getByText(request.answer, { exact: true }).innerText();
          } else value = await row.isVisible();
          break;
        }
        case "conversation-history-action": {
          const history = page.getByRole("region", { name: "Agent History" });
          await history.getByLabel(`More actions for ${request.title}`, { exact: true }).click();
          const reply = page.waitForResponse(response =>
            new URL(response.url()).pathname === "/api/docs/workspace/agent/history" &&
            response.request().method() === "POST");
          await history.getByRole("button", { name: request.label, exact: true }).click();
          const saved = await reply;
          if (!saved.ok()) throw Error(await saved.text());
          await saved.json();
          break;
        }
        case "conversation-history-is-favorite": {
          const row = page.getByRole("region", { name: "Agent History" })
            .getByRole("button", { name: request.title, exact: true }).locator("..");
          value = await row.getByRole("img", { name: "Favorite" }).isVisible();
          break;
        }
        case "conversation-history-reload": await page.reload(); break;
        case "conversation-tabs": {
          await menu('View', 'Agent History');
          const history = page.getByRole('region', {name:'Agent History'});
          // The edited branch can have the same title and sort above its source.
          const originalEntry = await history.getByRole('button', {name:'First conversation',exact:true}).elementHandle();
          await originalEntry.click();
          const first = page.getByRole('tab', {name:'First conversation',exact:true});
          const draft = editor('conversation/draft.md');
          await draft.fill('Keep first'); await draft.press('End'); await draft.press('Shift+Enter'); await page.keyboard.insertText('next line');
          // The rich Markdown view can render a soft line break as a space.
          const draftSource = () => draft.evaluate(async node => {
            const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
            return EditorView.findFromDOM(node).state.doc.toString();
          });
          const firstDraft = await draftSource();
          const firstUsage = await page.locator('.agent-pane-status').innerText();
          await history.getByRole('button', {name:'First conversation',exact:true}).click();
          const reused = await first.count() === 1;
          const originalAnswer = await page.getByText('First answer', {exact:true}).innerText();
          await history.getByRole('button', {name:'Second conversation',exact:true}).click();
          await editor('conversation/draft.md').fill('Keep second');
          const secondUsage = await page.locator('.agent-pane-status').innerText();
          await first.click();
          const restored = await draftSource();
          const answer = page.getByText('First answer', {exact:true});
          const branch = page.getByRole('button', {name:'Branch from assistant message',exact:true});
          const below = await branch.evaluate((node, answer) => !!(node.compareDocumentPosition(answer) & Node.DOCUMENT_POSITION_PRECEDING), await answer.elementHandle());
          await branch.click();
          const branches = await page.getByRole('tab', {name:'First conversation',exact:true}).count();
          const reading = await page.getByRole('log', {name:'Conversation'}).innerText();
          const assistantDraft = await editor('conversation/draft.md').locator('.cm-line').allTextContents().then(lines=>lines.join('\n'));
          await editor('conversation/draft.md').fill('Edited first answer');
          const saved = page.waitForResponse(reply => reply.url().endsWith('/agent/branch') && reply.request().method() === 'POST');
          await page.getByRole('button', {name:'Save assistant branch',exact:true}).click();
          const response = await saved; if (!response.ok()) throw Error(await response.text());
          await page.getByText('Edited first answer', {exact:true}).waitFor();
          const savedBranch = await response.json();
          await first.first().click();
          const originalPreserved = await page.getByText('First answer', {exact:true}).innerText() === originalAnswer;
          await page.getByRole('button', {name:'Branch from user message',exact:true}).click();
          const userDraft = await editor('conversation/draft.md').locator('.cm-line').allTextContents().then(lines=>lines.join('\n'));
          const userReading = await page.getByRole('log', {name:'Conversation'}).innerText();
          await history.getByRole('button', {name:'New conversation',exact:true}).click();
          const empty = await page.getByText('What shall we work on?', {exact:true}).isVisible();
          const zeroTokens = await page.locator('.agent-pane-status').innerText();
          const newButton = history.getByRole('button', {name:'New conversation',exact:true});
          const iconButton = await newButton.innerText() === '✎' && await newButton.evaluate(node=>parseFloat(getComputedStyle(node).borderTopWidth)>0);
          const pane = page.locator('.group').filter({has: first.first()});
          const strip = pane.locator('.scrolling-tabs');
          const visibleInStrip = async node => node.evaluate(button=>{const box=button.parentElement.getBoundingClientRect(),strip=button.closest('[role=tablist]').getBoundingClientRect();return box.left>=strip.left-1&&box.right<=strip.right+1;});
          let openedVisible = true;
          for (let index=0;index<9;index++) {
            await menu('View','Agent');
            const active = strip.locator('[role=tab][aria-selected=true]');
            await page.waitForFunction(()=>{const node=document.querySelector('.group.focused [role=tab][aria-selected=true]');if(!node)return false;const box=node.parentElement.getBoundingClientRect(),strip=node.closest('[role=tablist]').getBoundingClientRect();return box.left>=strip.left-1&&box.right<=strip.right+1;});
            openedVisible = openedVisible && await visibleInStrip(active);
          }
          await originalEntry.click();
          await strip.evaluate(node=>{node.scrollLeft=node.scrollWidth;});
          await originalEntry.click();
          await page.waitForFunction(()=>{const node=document.querySelector('.group.focused [role=tab][aria-selected=true]');const b=node.parentElement.getBoundingClientRect(),s=node.closest('[role=tablist]').getBoundingClientRect();return b.left>=s.left-1&&b.right<=s.right+1;});
          const reopenedVisible = await visibleInStrip(first.first());
          const footerSettings = await page.locator('main > footer').getByRole('button', {name:'Agent settings',exact:true}).count();
          await first.first().click();
          const target = pane.getByRole('tabpanel');
          const bounds = await target.boundingBox();
          await page.getByRole('tab', {name:'Second conversation',exact:true}).locator('..').dragTo(target, {targetPosition:{x:bounds.width - 5,y:bounds.height / 2}});
          const splitUsage = await page.locator('.agent-pane-status').allTextContents();
          value = {firstDraft, restored, firstUsage, secondUsage, branches, below, reading, empty, footerSettings, splitUsage, reused, assistantDraft, userDraft, userReading, savedBranch, originalPreserved, zeroTokens, iconButton, openedVisible, reopenedVisible,
            titles: await page.getByRole('tab').allTextContents(), redundantHeading: await page.getByText('Workspace agent', {exact:true}).count()};
          break;
        }
        case "agent-draft-snippet": {
          await menu("View", "Agent");
          const content = editor("conversation/draft.md");
          await content.fill(request.source);
          const start = request.source.indexOf("inv");
          const end = start + "inv".length;
          const state = () => content.evaluate(async node => {
            const { authoredSelection, authoredSource } = await import("/src/simple/SourceText.ts");
            const view = node.cmTile.root.view;
            return { source: authoredSource(view.state), selection: authoredSelection(view.state) };
          });
          const expectState = (source, anchor, head = anchor) =>
            expect.poll(state).toEqual({ source, selection: [{ anchor, head }] });
          await content.focus();
          await content.evaluate((node, anchor) => node.cmTile.root.view.dispatch({ selection: { anchor }, scrollIntoView: true }), end);
          await expectState(request.source, end);
          const option = page.getByRole("option", { name: /invoke/ });
          await expect.poll(async () => {
            await content.press("Control+Space");
            return option.waitFor({ timeout: 900 }).then(() => true, () => false);
          }, { timeout: 15000 }).toBe(true);
          await content.press("Tab");
          const edit = "message = print(message)";
          const inserted = request.source.slice(0, start) + edit + request.source.slice(end);
          const directed = start + "message".length;
          await expectState(inserted, start, directed);
          await page.keyboard.insertText("book");
          const linked = inserted.replace(edit, "book = print(book)");
          await expectState(linked, start + 4);
          const mod = process.platform === "darwin" ? "Meta" : "Control";
          await content.press(mod + "+z");
          await expectState(inserted, start, directed);
          await content.press(mod + "+z");
          await expectState(request.source, end);
          await content.press(mod + "+Shift+z");
          await expectState(inserted, start, directed);
          await content.press("Tab");
          await expectState(inserted, start + edit.length);
          value = { inserted, linked, field: [start, directed], exit: start + edit.length };
          break;
        }
        case "agent-draft-enter": {
          let sends = 0;
          await page.route("**/api/docs/*/agent", route => {
            if (route.request().method() !== "POST") return route.continue();
            sends++;
            return route.abort();
          });
          const draft = editor("conversation/draft.md");
          const fence = "```";
          await draft.fill("Explain this\n\n" + fence + "python\nif True:\n" + fence + "\n\nAfter code");
          const text = () => draft.evaluate(async node => {
            const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
            const { authoredSource, authoredSelection } = await import("/src/simple/SourceText.ts");
            const view = EditorView.findFromDOM(node);
            return { source: authoredSource(view.state), selection: authoredSelection(view.state) };
          });
          const original = await text();
          await draft.getByText("if True:", { exact: true }).click();
          await draft.press(process.platform === "darwin" ? "Meta+ArrowRight" : "End");
          const before = await text();
          const caret = original.source.indexOf("if True:") + "if True:".length;
          expect(before.selection).toEqual([{ anchor: caret, head: caret }]);
          await draft.press("Enter");
          const expected = original.source.slice(0, caret) + "\n    " + original.source.slice(caret);
          await expect.poll(text).toEqual({ source: expected, selection: [{ anchor: caret + 5, head: caret + 5 }] });
          expect(sends).toBe(0);
          expect(await draft.evaluate(node => node === node.ownerDocument.activeElement)).toBe(true);
          await draft.getByText("After code", { exact: true }).click();
          await draft.press(process.platform === "darwin" ? "Meta+ArrowRight" : "End");
          await draft.evaluate(async node => {
            const { EditorView } = await import("/node_modules/@codemirror/view/dist/index.js");
            const modules = performance.getEntriesByType("resource").map(entry => entry.name);
            const stateModule = modules.find(url => new URL(url).pathname.endsWith("/@codemirror_state.js"));
            const { StateEffect } = await import(stateModule ?? "/node_modules/@codemirror/state/dist/index.js");
            const { completionSources } = await import("/src/lsp/completion.ts");
            const view = EditorView.findFromDOM(node);
            view.dispatch({ effects: StateEffect.appendConfig.of(completionSources.of(context => {
              const word = context.matchBefore(/pr$/);
              return word ? { from: word.from, options: [{ label: "priceCents" }] } : null;
            })) });
          });
          await page.keyboard.insertText(" pr");
          await draft.press("Control+Space");
          await expect(page.locator(".agent-composer .cm-tooltip-autocomplete").getByRole("option", { name: /priceCents/ })).toBeVisible();
          await draft.press("Enter");
          const completed = expected + " priceCents";
          await expect.poll(text).toEqual({ source: completed, selection: [{ anchor: completed.length, head: completed.length }] });
          expect(sends).toBe(0);
          await draft.press("Enter");
          await expect.poll(() => sends).toBe(1);
          value = { source: completed, caret: caret + 5, sends };
          break;
        }
        case "agent-command-cards": {
          const id = "command-turn";
          const command = { id: "host-command", argv: ["git", "init"], cwd: "/fixture", state: "awaiting_approval" };
          const preview = { id: command.id, name: "Run sandboxed command", path: command.cwd, editor: false,
            status: "pending", oldText: "", newText: 'Command arguments\n["git","init"]' };
          let turn;
          const decisions = [];
          await page.route("**/api/docs/workspace/agent", route => {
            const { prompt } = route.request().postDataJSON();
            turn = { id, prompt, answer: null, parent_id: null, status: "running", backend: "python",
              created_at: "", error: null, provider: "codex-subscription", model: "fixture", usage: null, commands: [command] };
            return route.fulfill({ status: 202, json: { session_id: id } });
          });
          await page.route("**/api/docs/workspace/agent/turns", route => route.fulfill({ json: {
            turns: turn ? [turn] : [], backend: "python", model: "fixture", provider: "codex-subscription",
            totals: { usd: null, input: 0, output: 0, cache_read: 0, cache_write: 0 },
          } }));
          await page.route("**/api/docs/workspace/agent/python?view=pending", route => route.fulfill({ json: {
            turn: id, edits: { changes: command.state === "awaiting_approval" ? [preview] : [] },
          } }));
          await page.route("**/api/docs/workspace/agent/python/review-exact", route => {
            decisions.push(route.request().postDataJSON());
            command.state = "running";
            command.stdout = "Initialized empty Git repository\n";
            return route.fulfill({ json: { received: true } });
          });
          await menu("View", "Agent");
          await editor("conversation/draft.md").fill("Initialize Git");
          await page.getByRole("button", { name: "Send", exact: true }).click();

          const conversation = page.getByRole("log", { name: "Conversation" });
          const permission = conversation.getByRole("region", { name: "Command requires approval" });
          await expect(permission).toContainText("Your approval is needed");
          await expect(permission).toContainText("git init");
          await expect(permission).toContainText("/fixture");
          await expect(permission.getByRole("button", { name: "Run once" })).toBeEnabled();
          await expect(permission.getByRole("button", { name: "Decline" })).toBeEnabled();
          await expect(page.getByRole("dialog", { name: /approval/i })).toHaveCount(0);
          await permission.getByRole("button", { name: "Always approve" }).click();

          const activity = conversation.getByRole("region", { name: "Command activity" });
          await expect(activity.getByRole("progressbar", { name: "Command running" })).toBeVisible();
          await expect(activity.getByText("Initialized empty Git repository")).toBeHidden();
          await activity.getByText("Terminal output", { exact: true }).click();
          await expect(activity.getByText("Initialized empty Git repository")).toBeVisible();
          expect(decisions).toHaveLength(1);
          expect(decisions[0]).toMatchObject({ turn: id, id: command.id, accepted: true, always: true });
          command.state = "exited";
          command.exit_status = 0;
          command.stderr = "Diagnostic line\n";
          turn.status = "ok";
          turn.answer = "# Git initialized";
          await expect(activity).toContainText("Exit code 0");
          await expect(activity.getByText("Diagnostic line")).toBeVisible();
          await expect(activity.getByRole("progressbar")).toHaveCount(0);
          await expect(editor("conversation/command-turn-agent.md")).toContainText("Git initialized");
          break;
        }
        case "agent-documents": {
          const source = editor("source.md");
          await source.press("Home");
          await source.press("ArrowRight");
          await page.locator("nav").getByText("View", { exact: true }).click();
          const sourcePosition = await page.getByRole("navigation", {name:"Menu"}).getByLabel("Editor position", {exact: true}).innerText();
          await page.locator("nav").getByText("View", { exact: true }).click();
          await menu("View", "Agent History");
          await page.getByRole('region', {name:'Agent History'}).getByRole('button', {name:'# Previous question',exact:true}).click();
          const draft = editor("conversation/draft.md");
          await draft.fill(request.text);
          const history = editor("conversation/agent-history-user.md");
          await history.waitFor();
          const before = await history.textContent();
          await history.click(); await page.keyboard.type("cannot edit");
          const answer = editor("conversation/agent-history-agent.md");
          await answer.waitFor();
          const answerBefore = await answer.textContent();
          await answer.click(); await page.keyboard.type("cannot edit answer");
          const readonly = await history.getAttribute("contenteditable") === "false" && await history.textContent() === before
            && await answer.getAttribute("contenteditable") === "false" && await answer.textContent() === answerBefore;
          await draft.click(); await page.keyboard.press("End");
          const caret = await draft.evaluate(node => window.getSelection()?.anchorOffset);
          const settings = page.getByRole("button", {name: "Agent settings", exact: true});
          const dialog = page.getByRole("dialog", {name: "Agent settings", exact: true});
          const quiet = await page.getByLabel("Editor position", {exact: true}).count() === 0
            && await page.getByLabel("Provider", {exact: true}).count() === 0
            && await page.getByRole("button", {name: "Stop", exact: true}).count() === 0
            && await page.locator(".agent-pane-status").getByRole("button", {name: "Agent settings", exact: true}).count() === 1;
          await settings.click();
          await dialog.getByLabel("Provider", { exact: true }).selectOption("claude-subscription");
          const model = dialog.getByLabel("Model", { exact: true });
          await model.selectOption("sonnet");
          const pickedModel = await settings.innerText();
          await model.selectOption("custom");
          await dialog.getByLabel("Custom model", { exact: true }).fill("unavailable-model");
          await dialog.getByLabel("Effort", { exact: true }).selectOption("high");
          await page.keyboard.press("Escape");
          const closed = await dialog.count() === 0;
          const stable = await draft.evaluate(node => { window.agentDraft = node; return node.isConnected; });
          const sent = page.waitForRequest(req => req.method() === "POST" && req.url().endsWith("/api/docs/workspace/agent"));
          await draft.press("Enter");
          const payload = (await sent).postDataJSON();
          await page.getByRole("alert").filter({ hasText: "not retried" }).waitFor();
          const retained = await draft.locator(".cm-line").allTextContents().then(lines => lines.join("\n"));
          await menu("View", "Files"); await page.getByRole('tab', {name:'# Previous question',exact:true}).click();
          value = { readonly, payload, retained, quiet, closed, pickedModel, sourcePosition, stable: stable && await draft.evaluate(node => node === window.agentDraft), history: before };
          break;
        }
        case "draft": await editor("conversation/draft.md").fill(request.text); break;
        case "read-draft": value = await editor("conversation/draft.md").locator('.cm-line').allTextContents().then(lines => lines.join('\n')); break;
        case "screenshot": await page.screenshot({ path: request.path }); break;
        case "quit": await browser?.close(); browser = undefined; break;
        default: throw new Error(`Unknown acceptance action: ${request.action}`);
      }
      process.stdout.write(JSON.stringify({ value }) + "\n");
    } catch (error) {
      const visible = page && !page.isClosed() ? await page.locator("body").innerText({ timeout: 1000 }).catch(() => "") : "";
      process.stdout.write(JSON.stringify({ error: [String(error), ...pageErrors, visible.slice(0, 1200)].filter(Boolean).join("\n") }) + "\n");
    }
  }
} finally { await browser?.close(); }
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="scripts/simple-browser-driver.mjs"><ui:paste select="#simple-b622660cef-0"/></ui:file>

</ui:doc>
