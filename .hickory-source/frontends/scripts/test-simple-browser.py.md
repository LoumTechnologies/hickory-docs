<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Drive the new browser through real save and rearrangement flows

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

The focused `--rust-grouped-editing-only` witness opens a real source file
in the Rust editor. Find and the Edit menu build selection groups without
changing the file. The driver checks the resulting visible selections,
source text and history before saving. Compare saved bytes on disk to
verify both CRLF and LF survive grouped edits.

Use `--rust-fence-occurrences-only` with basedpyright to read bindings in
an ordinary Python fence. Include a Unicode heading and an adjacent fence
with the same name. Check authored UTF-16 ranges, move the caret while a
reply is held, and confirm that navigation retains the mounted field and
the file's exact bytes.
Use `--rust-runnable-fence-occurrences-only` to replay the same reading
with the fence's execution attribute and ID present. The
`--rust-generated-occurrences-only` replay opens a generated Python file
with its producer present. Attempt native typing after occurrence navigation
and check that the field stays read-only and both files keep their saved bytes.
Add `--stock-source-editor` to inspect and navigate the same ranges in CodeMirror.
Use `--rust-comparison-occurrences-only` to keep the same live binding in a
working file with a Git comparison. Read the source-side line hunk, reject
replacing a dirty draft, then use the target commit as one undoable draft.

The focused `--standalone-build-only` witness uses the .NET 10 SDK on
`PATH`. It selects a custom configuration in Files, checks the referenced
assembly on disk, and follows a real compiler diagnostic to its exact
caret. An unsaved edit retires the gutter marker and makes the same jump
refuse while retaining the draft. Set `HICKORY_SIMPLE_RICH_ARTIFACTS` to
save a browser screenshot.

The acceptance flow launches an isolated real engine on an ephemeral port, then a Vite process and a browser adapter. No agent prompt is sent. Computed browser styles verify Markdown heading size, bold weight and italics on an opened literate document. Run `python3 scripts/test-simple-browser.py --markdown-only` for the focused formatting witness. Chat formatting and HTML safety have component witnesses; this real-engine flow does not claim provider-message coverage. Disk assertions cover successful plain/literate saves and conflict refusal; UI assertions cover moved document undo and moved agent drafts.

The recorded-fence flow selects its saved conversation from Agent History before
addressing message editors. Opening Agent creates a new conversation; it cannot
stand in for selecting the record whose source hash the execution must bind.
Run `python3 scripts/test-simple-browser.py --draft-fence-debug-only` with
debugpy in `target/thread-debug-env` to check the unsent path. It runs a fence,
stops and steps on draft lines, then edits while paused. The mounted editor
and recorded turns are checked after the old stop is retired. Use the
browser driver's platform Undo shortcut to restore the draft.

The focused `--conversation-history-only` flow organizes recorded turns through
the real engine and sidebar. Favoriting a follow-up stars its original
conversation. Archiving that conversation keeps its independent branch visible
and preserves the open draft. Reload, reopen, restore and remove the favorite
through the visible controls, then compare the recorded session files byte for byte.

The focused `--inline-features-only` flow opens real diagram, fenced Python and patch documents through the engine. It checks computed graph layout and syntax colors, folds a Markdown heading, loads the editable before/after patch panes and verifies that these observations leave disk unchanged. It does not claim a live provider or adapter result.

The `--debug-threads-only` witness uses an explicit launch profile and the prepared `target/thread-debug-env` virtualenv, so application discovery and global Python configuration do not choose the test target. Executed against the current engine with debugpy 1.8.22: named worker/main selection, caller-frame caret placement and computed watch expressions passed, preserving editor identity, viewport size and saved bytes. This headless flow does not establish physical pointer, keyboard or native accessibility acceptance. Adapter-owned sources remain an explicit unavailable reader rather than workspace-file authority.

The focused `--debug-only` path launches a real Python adapter, places a line breakpoint, moves the paused tab, steps and checks inline values before stopping. It requires an installed Python debugger and a working Chromium host; a startup failure is not a passing debugger witness.

The focused `--search-only` flow uses menu commands and visible search fields, checks editor dimensions, saves exact regex replacement bytes to the workspace, and undoes through the real editor. The browser driver owns platform selectors; this acceptance flow imports no frontend implementation.

The focused `--fold-only` flow clicks the visible right-hand line menu, saves while folded, moves the same editor to another pane, unfolds and undoes. Its assertions read actual workspace bytes and visible content through the driver; no framework state is imported. Native gesture adapters are not implemented by this browser witness.

The table-only flow opens a real literate document from disk, edits a grid cell, saves and compares exact Markdown, then undoes and reveals source. It exercises cold parser startup as well as the grid. The adapter owns DOM selectors; these assertions express the user-visible save and undo behavior. Native gesture drivers for the same flow remain unimplemented.

The file-editing acceptance path opens real files through the File menu, presses Return and two Tabs, saves all three whitespace styles and checks Save As against disk. It runs alone with `--file-editing-only`; browser startup failures are not passing UI evidence.

The focused `--rust-occurrences-only` replay uses the genuine basedpyright
JavaScript entry point set by `HICKORY_SIMPLE_TEST_PYTHON_PROVIDER`. It opens
a plain Python file and checks the original bytes after moving between
occurrences in the Rust textarea.

The focused `--editor-commands-only` replay opens the same mixed-ending
Python source in CodeMirror and the Rust-backed editor. It drives syntax
selection, shrinking, line moves, duplication and deletion through the
Edit menu and keyboard. It checks the authored selections, viewport,
editor identity and undo, then explicitly saves the Rust draft to verify
the unchanged ending bytes and unterminated last line.

The focused `--rust-everyday-only` replay drives native keyboard and
clipboard input without a provider. It checks pair entry, overtyping,
deletion and history, C++ Smart Enter, Python line comments and block
indentation, a Markdown Python fence, nested Python and C++ file elements,
and the marked-text boundary. An
explicit C++ save verifies the on-disk CRLF bytes.

The focused `--rust-navigation-only` replay uses basedpyright for a local
definition, usages, workspace symbols and a peer file's definition. It
holds one real reply while changing the caret, peeks without moving the
selection, and follows the current result. Back restores a nonempty
backward selection and a scrolled viewport. Forward reopens the actual
definition. A later draft invalidates the earlier captured view. A C++
fixture uses clangd to find an override and format a source draft after
preview. No fixture is saved.

The focused `--rust-hover-only` replay uses clangd for two diagnostics in a
single plain C++ file. It holds one genuine hover reply in transit while the
caret moves. Chromium touch input opens the first gutter diagnostic without
moving the selection or the next line's action. Keyboard activation enters
the reading and Escape restores focus. A tap reaches the first guarded fix
and applies it to the draft. Native input invalidates the second preparation.
A controlled diagnostic on the Markdown equation line exercises the
shared overflow grid. Both documents retain their saved bytes.

The focused `--rust-inline-reading-only` replay holds semantic colours while
the real Python provider reports parameter and type hints, diagnostics and
minimap landmarks. Editing before those colours arrive checks the draft
guard. Selection, the Edit menu's inlay setting, minimap navigation and
native Undo operate on the same textarea.

The focused `--rust-room-only` path builds the optional WebAssembly package
and opens a registered source from Files. Hold the first sync, check the
read-only preview, then verify that the same input becomes editable. A second
Yjs actor inserts a line above the hidden tab's viewport, replaces an
emoji and inserts text at both selection edges in one transaction. The driver checks
the same input, selected words, backward selection, top source row, confirmed
save status and socket close. On reopen, a different guard with
identical text must leave the preview read-only. The Python witness compares
the exact saved bytes, including CRLF.
The equation gutter shares one slot for two inline formulas, renders
explicit math blocks and skips fenced and inline code. The witness opens
the preview, compares textarea geometry, and selects the exact authored
formula from the floating controls.
The same textarea projects both fitted inline equations and standalone display math. Clicking the formula or
placing a peer caret there reveals its authored text, and moving away
restores the rendering.
The table witness edits a Markdown table twice without closing the grid
and edits a Hickory CSV table. A peer changes a table during a local cell
draft, and the stale grid must refuse the write.
The same build opens a registered multibyte source above the room limit in
the bounded editor. The driver edits and saves it through the guarded
document endpoint and checks that this tab opened no room socket.
A request one byte beyond the guarded-history limit must leave that saved
source and its physical guard intact.

The editor-navigation witness chooses independent policies through the visible
Edit menu, sends real modifier-arrow keys, observes the browser's selected text,
and reloads to check persistence. It also checks editor geometry and unchanged
disk bytes. This flow uses no editor internals; the platform driver owns only
keyboard spelling and visible control lookup. Run it alone with
`python3 scripts/test-simple-browser.py --editor-navigation-only`.

Run `python3 scripts/test-simple-browser.py --spreadsheet-only` for the focused spreadsheet flow. The same assertions drive the web simple UI and the exact local native bundle: whole-row and whole-column selection, range selection and contraction, a numeric fill gesture, row/column add/remove, formula-range dragging with mouse and touch, a full rectangle that stays fixed after release inside or outside the grid, a real Python result without a prior language choice, and keyboard viewport sizing. The Python flow imports no frontend implementation. Its native host adapter forwards only formula HTTP requests and acknowledges revisioned source requests; it does not establish actual UIKit or Android device gesture acceptance. AppKit’s separate WKWebView and undo witness covers that platform boundary.

The focused `--table-dataflow-only` flow records the small table example through
the actual CLI, opens it through the simple browser, edits a price, saves, reruns
and refreshes the recording. It checks dependent values and a read-only result,
then sends the same document through the locally hosted native spreadsheet
bridge and checks literal output safety. Python owns the scenario; the driver
owns browser selectors. This exercises the shared native bundle, not physical
iOS or Android gesture acceptance.

Before replacement, the search witness creates an unsaved draft and opens the
panel under normal and reduced motion. Check a stationary, identical editor
through the reveal, then undo the draft and verify disk was never touched.
This proves browser preservation; native animation and device accessibility
still require acceptance on the corresponding platform.

Run `python3 scripts/test-simple-browser.py --delayed-capabilities-only` to
exercise the first-open URL with real saved files and their containing tree.
Hold the parser, saved renderer, test discovery and CSV grid requests in the
browser transport so the test can edit, select and scroll before they arrive.
Verify regular typing and Undo through the same mounted editor after release.
An earlier discovery response that named a test cannot paint its retired action
in the edited file. A failed optional grid still leaves the text editor usable.
Hold the inline grid stylesheet request so the grid cannot mount while the
application still loads its shared table code and ordinary editor stylesheet.
Run `python3 scripts/test-simple-browser.py --early-source-only` to hold and
fail the tree/ownership request itself. The direct source reader first permits
selection in a read-only editor. With a matching guarded response, the same
editor accepts a draft and Undo. A failed tree leaves the readable snapshot
available without enabling edits.

Run `python3 scripts/test-simple-browser.py --recorded-patch-only` against the
current engine to review both sides of a recorded message. Each gutter opens
the exact sealed proposal. For the authored construction, the same review
lists its generated output. Neither review nor draft Apply rewrites the
conversation, publishes saved bytes or materializes its generated consequence.

The focused `--workspace-changes-only` flow uses a declaration and two
initially unopened consumers, including an aliased import. The preview keeps
both consumer tabs closed. A later edit to one consumer retires the entire
review. After a fresh review, one Apply and one workspace Undo or Redo each
affect all three drafts. A later independent edit also prevents workspace
Undo from replacing any of those drafts. The assertions compare all saved
files after every batch. Set `HICKORY_SIMPLE_TEST_PYTHON_PROVIDER` to reuse
an installed basedpyright server script.

The `--managed-formatting-only` flow uses installed clangd with its LLVM
fallback to format C++ owned by a CRLF Markdown document. It types a separate
prose draft before opening the visible review. Apply, workspace Undo and Redo
must preserve that draft and the authored line endings, including CRLF on
lines inserted by clangd. The saved sources and editor geometry stay intact.

The delayed-capabilities replay opens the same Markdown owner twice. A slow
inline-rendering load attaches to the existing editor. An aborted renderer
stylesheet leaves the authored source, exact scroll and selection, draft,
Undo and viewport in place. View reports the failed capability.

Run `python3 scripts/test-simple-browser.py --workspace-welcome-only` against
a real workspace with the first file-tree request blocked. The browser should
offer the server action without an error until the user tries to connect.
After the blocked request is restored, retry should open the existing editor.

Run `python3 scripts/test-simple-browser.py --new-window-only` to open a second
window from the File menu. Its welcome screen must have neither Files nor
Agent History. An explicit attempt to open the active workspace should show
the refusal while the original window retains its draft. Closing that window
lets a retry open the saved source.

The focused npm witness uses a local tarball and verifies the package review,
draft application, exact saved manifest, stale restore refusal, Terminal
handoff, and the resolved inventory read from the new lockfile. The fixture
requires no package registry and gives both manifests lifecycle scripts whose
markers would reveal unintended execution. The uv witness exercises the same
guarded review and Terminal handoff with an offline wheel. It verifies that
the resulting app is installed and appears in the saved graph under its
requiring project. The Go witness serves a complete Go module through a
local file proxy and confirms the checksum and extracted source after
the same guarded workflow.

The browser replay uses the real workspace service for startup, relative file
reads and retained media. A synthetic camera drives the composer. A deliberately
refused send checks the exact attachment payload and leaves it available to retry.

<ui:copy id="simple-0799b7d31b-0">
# Contract: .hickory-source/frontends/contract.md
"""Focused real-engine browser acceptance for the independent frontend."""
import io
import json
import os
from pathlib import Path
import queue
import re
import signal
import shutil
import socket
import subprocess
import sys
import tarfile
import tempfile
import threading
import time
import zipfile
from urllib.parse import urlencode

ROOT = Path(__file__).resolve().parents[1]

def start(command, *, cwd=ROOT, env=None):
    process = subprocess.Popen(command, cwd=cwd, env=env, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, start_new_session=True)
    return process

def origin(process):
    lines = queue.Queue()
    def read():
        for line in process.stdout:
            lines.put(line)
    threading.Thread(target=read, daemon=True).start()
    deadline = time.monotonic() + 45
    seen = []
    while time.monotonic() < deadline:
        try: line = lines.get(timeout=.2)
        except queue.Empty:
            if process.poll() is not None: break
            continue
        seen.append(line)
        match = re.search(r"http://127\.0\.0\.1:\d+", line)
        if match: return match.group(0)
    raise RuntimeError("No server origin: " + "".join(seen)[-1500:])

def stop(process):
    if process.poll() is None:
        os.killpg(process.pid, signal.SIGTERM)
        try: process.wait(timeout=10)
        except subprocess.TimeoutExpired:
            os.killpg(process.pid, signal.SIGKILL); process.wait(timeout=5)

def eventually(read, expected):
    deadline = time.monotonic() + 10
    while time.monotonic() < deadline:
        actual = read()
        if actual == expected: return
        time.sleep(.05)
    raise AssertionError((actual, expected))

class BrowserDriver:
    def __init__(self, url, *, navigate=True, camera=False):
        self.url = url
        self.process = start(["node", "scripts/simple-browser-driver.mjs"])
        try: self.act("launch", url=url if navigate else None, camera=camera)
        except Exception:
            stop(self.process); raise
    def act(self, action, **arguments):
        self.process.stdin.write(json.dumps({"action": action, **arguments}) + "\n"); self.process.stdin.flush()
        line = self.process.stdout.readline()
        response = json.loads(line)
        if "error" in response: raise AssertionError(response["error"])
        return response["value"]
    def close(self):
        try: self.act("quit")
        finally: stop(self.process)

def welcome_acceptance(driver):
    driver.act("workspace-welcome", url=driver.url)

ROOM_SOURCE = ('<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\r\n# Room 😀\r\n'
               + "".join(f"Shared row {line:03d} 😀 stable text\r\n" for line in range(5))
               + "Compare $x^2$ and $y^2$ with code `$literal$`, **bold** and _quiet_.\r\n"
               + "````text\r\n```\r\n$fenced$\r\n````\r\n"
               + "\r\n| Name | Count |\r\n| --- | ---: |\r\n| café | 7 |\r\n\r\n"
               + '<h:table path="scores.csv">\r\nKey,Value\r\nscore,8\r\n</h:table>\r\n'
               + "<h:math>\r\nz^2\r\n</h:math>\r\n"
               + "\r\n$$\r\nw^2\r\n$$\r\n"
               + "Neighbors stay visible beside $$v^2$$ and its delimiters.\r\n"
               + "".join(f"Shared row {line:03d} 😀 stable text\r\n" for line in range(5, 140))
               + ("Background prose keeps this document above the former preview cutoff.\r\n" * 3_000)
               + "\r\nTail equation $t^2$ stays attached to its source row.\r\n"
               + "</h:doc>\r\n")
OVERSIZED_ROOM_SOURCE = ('<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\r\n# Oversized room 😀\r\n'
                         + "\r\nLeading formula $a^2$.\r\n"
                         + "\r\n| Item | Count |\r\n| --- | ---: |\r\n| standalone | 23 |\r\n\r\n"
                         + ("é" * 8192 + "\r\n") * 256
                         + "Short source rows near the tail.\r\n" * 64
                         + "\r\n$$\r\nb^2\r\n$$\r\n</h:doc>\r\n")

def rust_workspace_room_acceptance(driver, folder):
    path = "rust-room.md"
    oversized = "rust-oversized-room.md"
    driver.act("rust-workspace-room", url=driver.url, path=path, source=ROOM_SOURCE, oversized=oversized)
    expected = (ROOM_SOURCE.replace("Room 😀", "Live Peer Room 😀")
                .replace("| café | 7 |", "| équipe | 11 |").replace("score,8", "score,10")
                .replace("Shared row 002", "Remote row 😀\r\nShared row 002").replace("003 😀", "003 🐝β")
                .replace("Shared row 095 😀", "[Shared row 095 😀]"))
    eventually((folder / path).read_bytes, expected.encode())
    expected_oversized = (OVERSIZED_ROOM_SOURCE.replace("Oversized room", "Saved oversized room")
                          .replace("| standalone | 23 |", "| standalone | 29 |"))
    eventually((folder / oversized).read_bytes, expected_oversized.encode())
    assert (folder / "notes.txt").read_bytes() == b"before"

RUST_STANDALONE_MARKDOWN = ("Standalone equation $x^2$.\r\n\r\n"
                            "| Name | Count |\r\n| --- | ---: |\r\n| café | 7 |\r\n\r\n"
                            '<hick:diagram renderer="mermaid">\r\nflowchart LR\r\nA[Compile] --> B[Run]\r\n</hick:diagram>\r\n\r\n'
                            '<hick:diagram renderer="graph">\r\n'
                            '{"topology":{"nodes":[{"id":"main","label":"Graph node"}],"edges":[]}}\r\n'
                            '</hick:diagram>\r\n')

def rust_workspace_source_acceptance(driver, folder, built=False):
    path = "rust-notes.txt"
    driver.act("rust-startup-source", url=driver.url, path="rust-startup.md")
    driver.act("rust-workspace-source", url=driver.url, path=path, built=built)
    assert (folder / path).read_bytes() == b"a" * 900_000 + "🐝tail!\r\n".encode()
    assert (folder / "notes.txt").read_bytes() == b"before"
    assert (folder / "rust-standalone.md").read_bytes() == ("?!" + RUST_STANDALONE_MARKDOWN).encode()
    assert (folder / "rust-find.txt").read_bytes() == b"a" * 65_530 + "é".encode() + b"b" * 834_470 + "é\r\n".encode()
    assert (folder / "rust-regex.txt").read_bytes() == "value=12\r\nvalue=34\n😀 keep\r\n".encode()
    assert (folder / "rust-dense-find.txt").read_bytes() == ("dense fixture 🐝\r\n" + "é" * 350_000 + "\r\nending 🧪\r\n").encode()

def exclusive_new_window_acceptance(driver, folder):
    path = "notes.txt"
    driver.act("open", path=path)
    driver.act("append", path=path, text=" unsaved")
    driver.act("exclusive-new-window", path=path, draft="before unsaved")
    assert (folder / path).read_text() == "before"
    assert driver.act("content", path=path) == "before reopened draft"


def early_source_acceptance(driver, folder):
    path, sibling = "nested/README #é.md", "nested/peer.txt"
    text = (folder / path).read_text()
    selection = text.index("Readable paragraph 48")
    for fail in [False, True]:
        driver.act("startup-held", url=driver.url + "?" + urlencode({"path": path}),
                   gates={"owner": "**/api/files", "parser": "**/hick_lang_bg.wasm*"})
        eventually(lambda: driver.act("capability-held", name="owner"), True)
        eventually(lambda: driver.act("capability-held", name="parser"), True)
        def state(): return driver.act("startup-state", path=path, sibling=sibling, outside="notes.txt")
        early = state()
        assert early["readonly"] and not early["siblingVisible"], early
        driver.act("remember-editor", path=path)
        driver.act("source-text-select", path=path, anchor=selection, head=selection + 8)
        driver.act("source-text-type", path=path, text="denied")
        assert driver.act("source-text-state", path=path)["source"] == text
        before = driver.act("editor-position", path=path, y=1250)
        assert before["y"] > 0, before
        reply = driver.act("capability-release", name="owner", fail=fail)
        if fail:
            assert reply is None
            after = state()
            assert after["readonly"] and not after["siblingVisible"], after
            assert driver.act("editor-is-retained", path=path)
            assert driver.act("editor-position", path=path) == before
            driver.act("source-file-refresh")
        else:
            assert reply["status"] == 200, reply
        eventually(lambda: state()["readonly"], False)
        after = state()
        assert after["siblingVisible"] and not after["outsidePresent"], after
        assert driver.act("editor-is-retained", path=path)
        assert driver.act("editor-position", path=path) == before
        driver.act("source-text-type", path=path, text="draft ")
        assert driver.act("source-text-state", path=path)["source"] != text
        driver.act("undo", path=path)
        assert driver.act("source-text-state", path=path)["source"] == text
        assert (folder / path).read_text() == text
        driver.act("capability-release", name="parser")

def delayed_capabilities_acceptance(driver, folder):
    def launch(path, sibling, readonly=False, **gates):
        driver.act("startup-held", url=driver.url + "?" + urlencode({"path": path}), gates=gates)
        def startup_state(): return driver.act("startup-state", path=path, sibling=sibling, outside="notes.txt")
        def authority_ready():
            result = startup_state()
            return result["siblingVisible"] and result["readonly"] == readonly
        eventually(authority_ready, True)
        state = startup_state()
        assert state["siblingVisible"] and not state["outsidePresent"] and state["readonly"] == readonly, state
        assert sorted(state["tabs"]) == sorted(["Files", Path(path).name]), state
        driver.act("remember-editor", path=path)
        return state

    def held(name):
        eventually(lambda: driver.act("capability-held", name=name), True)

    def release(name, **options):
        reply = driver.act("capability-release", name=name, **options)
        assert reply is None if options.get("fail") else reply["status"] == 200, reply
        return reply

    def retain(path, before):
        assert driver.act("editor-is-retained", path=path)
        assert driver.act("source-text-state", path=path) == before

    path, sibling = "nested/README #é.md", "nested/peer.txt"
    source = (folder / path).read_text()
    for render_fails in (False, True):
        render_gate = {"stylesheet": "**/katex.min.css?inline*"} if render_fails else {"render": "**/api/docs/*/render"}
        launch(path, sibling, parser="**/hick_lang_bg.wasm*", **render_gate)
        held("parser")
        if not render_fails:
            held("render")
        assert not driver.act("capability-ui", path=path, kind="markdown")
        assert driver.act("source-text-state", path=path)["source"] == source
        start = source.index("Readable paragraph 48")
        driver.act("source-text-select", path=path, anchor=start, head=start)
        driver.act("source-text-type", path=path, text="draft ")
        driver.act("source-text-select", path=path, anchor=start + 6, head=start + 14)
        position = driver.act("editor-position", path=path, y=1260)
        visible = driver.act("visible-document-line", path=path)
        draft = driver.act("source-text-state", path=path)
        geometry = driver.act("editor-size", path=path)
        assert position["y"] > 0 and visible, (position, visible, geometry)
        assert draft["source"] == source[:start] + "draft " + source[start:]

        release("parser")
        eventually(lambda: driver.act("capability-ui", path=path, kind="markdown"), True)
        if render_fails:
            held("stylesheet")
            parsed_position = driver.act("editor-position", path=path)
            release("stylesheet", fail=True)
            eventually(lambda: "Inline rendering unavailable" in driver.act("workspace-status"), True)
            assert driver.act("capability-ui", path=path, kind="markdown")
            assert driver.act("editor-position", path=path) == parsed_position
        else:
            release("render")
        retain(path, draft)
        assert driver.act("visible-document-line", path=path).lstrip("# ") == visible.lstrip("# ")
        assert driver.act("editor-size", path=path) == geometry
        driver.act("undo", path=path)
        assert driver.act("source-text-state", path=path)["source"] == source
        assert (folder / path).read_text() == source

    path, sibling = "nested/test_delay.py", "nested/peer.txt"
    source = (folder / path).read_text()
    launch(path, sibling, discovery="**/api/tests/source-candidates")
    held("discovery")
    assert not driver.act("capability-ui", path=path, kind="test", name="test_before")
    start = source.index("before")
    driver.act("source-text-select", path=path, anchor=start, head=start + len("before"))
    driver.act("source-text-type", path=path, text="after")
    draft = driver.act("source-text-state", path=path)
    reply = release("discovery", read=True)
    assert any(row["name"] == "test_before" for row in reply["body"]["candidates"]), reply
    eventually(lambda: driver.act("capability-ui", path=path, kind="test", name="test_after"), True)
    assert not driver.act("capability-ui", path=path, kind="test", name="test_before")
    retain(path, draft)
    driver.act("undo", path=path)
    assert driver.act("source-text-state", path=path)["source"] == source
    assert (folder / path).read_text() == source

    path = "nested/generated.txt"
    source = (folder / path).read_text()
    launch(path, sibling, readonly=True, parser="**/hick_lang_bg.wasm*")
    held("parser")
    assert driver.act("source-text-state", path=path)["source"] == source
    release("parser", fail=True)
    driver.act("source-text-type", path=path, text="denied")
    assert driver.act("source-text-state", path=path)["source"] == source
    assert (folder / path).read_text() == source

    path = "nested/delay.csv"
    source = (folder / path).read_text()
    for fail in [False, True]:
        launch(path, sibling, grid="**/src/styles.css?inline*")
        held("grid")
        assert not driver.act("capability-ui", path=path, kind="csv")["available"]
        assert driver.act("source-text-state", path=path)["source"] == source
        start = source.index("product-55")
        driver.act("source-text-select", path=path, anchor=start, head=start)
        driver.act("source-text-type", path=path, text="draft-")
        driver.act("source-text-select", path=path, anchor=start + 6, head=start + 11)
        position = driver.act("editor-position", path=path, y=1100)
        draft = driver.act("source-text-state", path=path)
        assert position["y"] > 0, position
        release("grid", fail=fail)
        eventually(lambda: driver.act("capability-ui", path=path, kind="csv"), {
            "available": not fail,
            "reason": "Table grid unavailable. Keep editing source or reload to retry the grid." if fail else None,
        })
        retain(path, draft)
        assert driver.act("editor-position", path=path) == position
        driver.act("undo", path=path)
        assert driver.act("source-text-state", path=path)["source"] == source
        assert (folder / path).read_text() == source

def workspace_changes_acceptance(driver, folder):
    first, second, third = "renamea.py", "renameb.py", "renamec.py"
    originals = {path: (folder / path).read_text() for path in (first, second, third)}
    renamed = {path: source.replace("value", "renamed_value") for path, source in originals.items()}

    def assert_drafts(expected):
        for path, source in expected.items():
            driver.act("open", path=path)
            actual = driver.act("search-source", path=path)
            assert actual == source, (path, actual, source)
        for path, source in originals.items():
            assert (folder / path).read_bytes() == source.encode()

    def prepare_rename():
        driver.act("change-open")
        deadline = time.monotonic() + 20
        while True:
            result = driver.act("change-prepare", name="renamed_value")
            if "3 source files" in result and "Apply to source drafts" in result:
                return
            assert time.monotonic() < deadline, result
            time.sleep(.25)

    driver.act("open", path=first)
    driver.act("remember-editor", path=first)
    size = driver.act("editor-size", path=first)
    initially_open = driver.act("tabs")
    assert not any(path in label for path in (second, third) for label in initially_open)
    prepare_rename()
    reviewed_tabs = driver.act("tabs")
    assert not any(path in label for path in (second, third) for label in reviewed_tabs)
    assert driver.act("editor-is-retained", path=first)
    assert driver.act("change-state", path=first)["size"] == size
    for target in (second, third):
        driver.act("change-file", path=target)
        assert "renamed_value" in driver.act("change-state", path=first)["text"]
    for path, source in originals.items():
        assert (folder / path).read_bytes() == source.encode()

    # A target changed after review cannot lend its old authority to the batch.
    intervening = "# intervening draft\n"
    driver.act("open", path=second)
    driver.act("append", path=second, text=intervening)
    driver.act("change-apply")
    refused = driver.act("change-state", path=second)["text"]
    assert "changed" in refused and "Applied 3 source drafts" not in refused, refused
    driver.act("change-close")
    assert_drafts({**originals, second: originals[second] + intervening})
    driver.act("open", path=second)
    driver.act("undo", path=second)
    assert driver.act("search-source", path=second) == originals[second]

    driver.act("open", path=first)
    prepare_rename()
    driver.act("change-apply")
    assert "Applied 3 source drafts" in driver.act("change-state", path=first)["text"]
    driver.act("change-close")
    assert_drafts(renamed)
    for command in ("Undo", "Redo"):
        driver.act("change-open", command=f"{command} workspace change")
        assert f"Workspace {command.lower()} applied to 3 drafts" in driver.act("change-state", path=third)["text"]
        driver.act("change-close")
        assert_drafts(originals if command == "Undo" else renamed)

    # A later edit also protects the complete redo batch from coordinated Undo.
    later = "\n# later draft"
    driver.act("open", path=second)
    driver.act("append", path=second, text=later)
    later_draft = driver.act("search-source", path=second)
    assert later_draft in {renamed[second] + later, renamed[second].rstrip("\n") + later}
    driver.act("change-open", command="Undo workspace change")
    assert "Source changed" in driver.act("change-state", path=second)["text"]
    driver.act("change-close")
    assert_drafts({**renamed, second: later_draft})
    driver.act("open", path=first)
    assert driver.act("editor-is-retained", path=first)
    assert driver.act("editor-size", path=first) == size


FORMAT_OWNER = "format-owner.md"
FORMAT_OUTPUT = "format-output.cpp"
FORMAT_ENTRY = (
    '<hick:doc xmlns:hick="http://www.hickorydocs.com/1.0">\n'
    f'<hick:project sources="{FORMAT_OWNER}"/>\n'
    '</hick:doc>\n'
)
FORMAT_BEFORE = "int square( int value ){return value*value;}\nint main(){if(true){return square(3);}return 0;}\n"
FORMAT_AFTER = (
    "int square(int value) { return value * value; }\n"
    "int main() {\n  if (true) {\n    return square(3);\n  }\n  return 0;\n}\n"
)
FORMAT_PROSE = "Leave this line alone."
FORMAT_SOURCE = (
    '<hick:doc xmlns:hick="http://www.hickorydocs.com/1.0">\n'
    f'\n# Owned prose 🧪\n\n{FORMAT_PROSE}\n\n'
    f'<hick:file id="source" path="{FORMAT_OUTPUT}">\n'
    f'{FORMAT_BEFORE}</hick:file>\n\nRetain this paragraph too.\n\n</hick:doc>\n'
).replace("\n", "\r\n")


def managed_formatting_fixture(folder):
    clangd = shutil.which("clangd")
    if clangd is None:
        raise RuntimeError("The managed formatting witness requires clangd on PATH.")
    subprocess.run(["git", "init", "-q", str(folder)], check=True, timeout=10)
    (folder / "project.md").write_bytes(FORMAT_ENTRY.encode())
    (folder / FORMAT_OWNER).write_bytes(FORMAT_SOURCE.encode())
    command = [clangd, "--background-index=false", "--fallback-style=LLVM", "--log=error"]
    (folder / ".hick-lsp.json").write_text(json.dumps({"servers": {"cpp": {"command": command}}}))


def managed_formatting_acceptance(driver, folder):
    def source_state():
        return driver.act("source-text-state", path=FORMAT_OWNER)

    driver.act("open", path=FORMAT_OWNER)
    assert source_state()["source"] == FORMAT_SOURCE
    prefix = FORMAT_SOURCE.split(FORMAT_PROSE, 1)[0]
    offset = len(prefix.encode("utf-16-le")) // 2
    driver.act("source-text-select", path=FORMAT_OWNER, anchor=offset, head=offset)
    driver.act("source-text-type", path=FORMAT_OWNER, text="Draft: ")
    draft = FORMAT_SOURCE.replace(FORMAT_PROSE, "Draft: " + FORMAT_PROSE, 1)
    formatted = draft.replace(FORMAT_BEFORE.replace("\n", "\r\n"), FORMAT_AFTER.replace("\n", "\r\n"), 1)
    draft_state = source_state()
    assert draft_state["source"] == draft
    driver.act("remember-editor", path=FORMAT_OWNER)
    size = driver.act("editor-size", path=FORMAT_OWNER)

    driver.act("change-open", command="Preview formatting")
    deadline = time.monotonic() + 35
    while True:
        preview = driver.act("change-prepare", command="Prepare formatting")
        if "Apply to source drafts" in preview:
            break
        assert time.monotonic() < deadline, preview
        time.sleep(0.3)
    assert FORMAT_OWNER in preview and "return square(3);" in preview
    assert source_state() == draft_state
    driver.act("change-apply")
    apply_notice = driver.act("change-state", path=FORMAT_OWNER)["text"]
    assert "Applied 1 source drafts" in apply_notice, apply_notice
    driver.act("change-close")
    assert source_state()["source"] == formatted

    for command, expected in (("Undo", draft), ("Redo", formatted)):
        driver.act("change-open", command=f"{command} workspace change")
        history_notice = driver.act("change-state", path=FORMAT_OWNER)["text"]
        assert f"Workspace {command.lower()} applied to 1 drafts" in history_notice, history_notice
        driver.act("change-close")
        assert source_state()["source"] == expected

    assert driver.act("editor-is-retained", path=FORMAT_OWNER)
    assert driver.act("editor-size", path=FORMAT_OWNER) == size
    assert (folder / FORMAT_OWNER).read_bytes() == FORMAT_SOURCE.encode()
    assert (folder / "project.md").read_bytes() == FORMAT_ENTRY.encode()
    assert not (folder / FORMAT_OUTPUT).exists()


def workspace_search_acceptance(driver, folder):
    # Contract: .hickory-source/frontends/contract.md. Real exhaustive API and retained editor.
    path = "search.txt"; original = (folder / path).read_text()
    driver.act("open", path=path); driver.act("remember-editor", path=path)
    size = driver.act("editor-size", path=path)
    result = driver.act("workspace-search-query", path=path, query=r"name=\d+", regex=True, matchCase=True, wholeWord=True)
    assert "2 occurrences" in result["text"] and result["size"] == size, result
    driver.act("workspace-search-hit", label="search.txt:1 · 😀 name=12")
    eventually(lambda: driver.act("caret-offset", path=path), 3)
    assert driver.act("editor-is-retained", path=path), "Workspace search replaced the source editor"
    driver.act("append", path=path, text="\nunsaved draft")
    result = driver.act("workspace-search-query", path=path, query="name=12")
    assert "1 occurrences" in result["text"] and result["size"] == size, result
    driver.act("workspace-search-hit", label="search.txt:1 · 😀 name=12")
    eventually(lambda: "Search source changed" in driver.act("workspace-search-notice"), True)
    assert (folder / path).read_text() == original, "Workspace search saved a draft"
    assert "unsaved draft" in driver.act("content", path=path)
    driver.act("workspace-search-close"); driver.act("undo", path=path)
    eventually(lambda: driver.act("search-source", path=path), original)


def search_everywhere_acceptance(driver,folder):
    # Contract: .hickory-source/frontends/contract.md. Real provider, menus and keyboard through one target model.
    driver.act("everywhere-open",via="menu");driver.act("everywhere-query",kind="action",query="Rename symbol")
    initial=driver.act("everywhere-state");assert initial["disabled"]==1 and "Open a source file first" in initial["text"],initial
    driver.act("everywhere-close")
    path="cache.py";original=(folder/path).read_text();symbols=(folder/"symbols.py").read_text()
    driver.act("open",path=path);driver.act("append",path=path,text="\n# retained search draft")
    identity=driver.act("mark-editor",path=path);rect=driver.act("editor-rect",path=path)
    driver.act("everywhere-open",via="shortcut");driver.act("everywhere-query",kind="type",query="wdgt")
    assert driver.act("everywhere-state",path=path)["options"]==[]
    driver.act("everywhere-start");deadline=time.monotonic()+120
    while time.monotonic()<deadline:
        report=driver.act("everywhere-state",path=path)
        assert report["rect"]==rect and report["identity"]==identity and "# retained search draft" in report["source"],report
        if report["finished"]:break
        time.sleep(.1)
    assert report["finished"] and len(report["options"])==1 and "Widget" in report["options"][0] and "symbols.py" in report["options"][0],report
    driver.act("everywhere-choose",keyboard=True)
    eventually(lambda:driver.act("caret-offset",path="symbols.py"),6)
    assert driver.act("editor-rect",path="symbols.py")==rect
    driver.act("everywhere-open",via="menu");driver.act("everywhere-query",kind="member",query="render")
    report=driver.act("everywhere-state",path="symbols.py");assert any("render" in item and "symbols.py" in item for item in report["options"]),report
    driver.act("everywhere-query",kind="action",query="Problems");driver.act("everywhere-choose")
    eventually(lambda:"background.py" in driver.act("problems-state",path="symbols.py")["text"],True);driver.act("problems-close")
    driver.act("append",path="symbols.py",text="\n# changed source")
    driver.act("everywhere-open",via="shortcut");driver.act("everywhere-query",kind="type",query="Widget")
    assert driver.act("everywhere-state",path="symbols.py")["options"]==[],"Changed source kept an old type target"
    driver.act("everywhere-query",kind="file",query="cache.py");driver.act("everywhere-choose",keyboard=True)
    driver.act("everywhere-open",via="menu");driver.act("everywhere-query",kind="file",query="cache.py")
    final=driver.act("everywhere-state",path=path)
    assert final["identity"]==identity and final["rect"]==rect and "# retained search draft" in final["source"],final
    driver.act("everywhere-close")
    assert (folder/path).read_text()==original and (folder/"symbols.py").read_text()==symbols,"Search saved source drafts"


def workspace_analysis_acceptance(driver, folder):
    # Contract: .hickory-source/frontends/contract.md. Unopened sources join the retained report index.
    path="cache.py"; original=(folder/path).read_text()
    driver.act("open",path=path);driver.act("append",path=path,text="\n# retained draft")
    size=driver.act("editor-size",path=path)
    driver.act("analysis-open");driver.act("analysis-start")
    deadline=time.monotonic()+120
    while time.monotonic()<deadline:
        report=driver.act("analysis-state",path=path)
        assert report["size"]==size,"Analysis resized code"
        assert "# retained draft" in report["source"],"Analysis replaced the active draft"
        if report["finished"]: break
        time.sleep(.1)
    assert report["finished"],report
    assert "background.py" in report["text"] and "unclassified excluded" in report["text"],report
    assert "unavailable" not in report["text"],report
    driver.act("analysis-close");driver.act("problems-open")
    eventually(lambda:"background.py" in driver.act("problems-state",path=path)["text"],True)
    driver.act("problems-close");driver.act("analysis-open")
    assert driver.act("analysis-state",path=path)["size"]==size
    driver.act("analysis-close")
    assert (folder/path).read_text()==original,"Analysis saved a draft"
    assert (folder/"background.py").read_text()=='def background():\n    amount: int = "wrong"\n    return amount\n'


STANDALONE_BUILD_SOURCE = "public class App {\n    public void Run() { Missing(); }\n    public void RunAgain() { AnotherMissing(); }\n}\n#if BROWSER\n#error BrowserOnly\n#endif\n"


def standalone_build_fixture(folder):
    (folder / "Source.cs").write_text(STANDALONE_BUILD_SOURCE)
    (folder / "lib").mkdir()
    (folder / "lib/Lib.csproj").write_text("""<Project Sdk="Microsoft.NET.Sdk">
      <PropertyGroup><TargetFramework>net10.0</TargetFramework></PropertyGroup>
    </Project>""")
    (folder / "App.csproj").write_text("""<Project Sdk="Microsoft.NET.Sdk">
      <PropertyGroup>
        <TargetFrameworks>net10.0;net10.0-browser</TargetFrameworks><Configurations>Debug;Checked</Configurations>
      </PropertyGroup>
      <ItemGroup><Compile Remove="lib/**/*.cs"/><ProjectReference Include="lib/Lib.csproj"/></ItemGroup>
    </Project>""")


def standalone_build_acceptance(driver, folder, *, rebuild=False, clean=False):
    library = folder / "lib/bin/Checked/net10.0/Lib.dll"
    previous_build = None
    if rebuild:
        subprocess.run(["dotnet", "build", "--nologo", "-p:Configuration=Checked", "-p:Platform=AnyCPU", "Lib.csproj"],
                       cwd=folder / "lib", check=True)
        previous_build = library.stat().st_mtime_ns
    if clean:
        subprocess.run(["dotnet", "build", "--nologo", "-p:Configuration=Release", "-p:Platform=AnyCPU", "Lib.csproj"],
                       cwd=folder / "lib", check=True)
    artifacts = os.environ.get("HICKORY_SIMPLE_RICH_ARTIFACTS")
    if artifacts:
        artifacts = str(Path(artifacts).resolve())
        Path(artifacts).mkdir(parents=True, exist_ok=True)
    try:
        driver.act("standalone-project-build", url=driver.url, artifacts=artifacts, rebuild=rebuild, clean=clean)
        if clean:
            eventually(library.exists, False)
            assert (folder / "lib/bin/Release/net10.0/Lib.dll").stat().st_size > 0
        else:
            artifact = library.stat()
            assert artifact.st_size > 0
            if previous_build is not None:
                assert artifact.st_mtime_ns > previous_build
        assert not (folder / "obj/Checked/net10.0-browser").exists()
        assert (folder / "Source.cs").read_text() == STANDALONE_BUILD_SOURCE
    except Exception:
        if artifacts:
            driver.act("screenshot", path=str(Path(artifacts) / "standalone-build-failure.png"))
        raise


def problems_acceptance(driver, folder):
    # Contract: .hickory-source/frontends/contract.md. Real provider messages and UI geometry.
    path = "problem.py"; original = (folder / path).read_text()
    driver.act("open", path=path)
    size = driver.act("editor-size", path=path)
    driver.act("problems-open", reported=True)
    eventually(lambda: driver.act("problems-state", path=path)["current"] > 0, True)
    result = driver.act("problems-state", path=path)
    assert path in result["text"], result
    assert result["size"] == size, "Problems resized code"
    driver.act("problems-close")
    driver.act("problem-next")
    eventually(lambda: driver.act("caret-offset", path=path) > 0, True)
    driver.act("append", path=path, text="\n# retained draft")
    driver.act("problems-open")
    result = driver.act("problems-state", path=path)
    assert path in result["text"] and result["size"] == size, result
    assert (folder / path).read_text() == original, "Problems saved source"
    driver.act("problems-close"); driver.act("undo", path=path)


def semantic_navigation_acceptance(driver, folder, held_origin=False):
    # Contract: .hickory-source/frontends/contract.md. Real provider and visible menu/results.
    path = "navigation.py"
    original = {name: (folder / name).read_text() for name in [path, "semantic_target.py"]}
    driver.act("open", path=path)
    driver.act("remember-editor", path=path)
    size = driver.act("editor-size", path=path)
    result = driver.act("semantic-query", path=path, query="Go to definition", offset=41, requireSignature=held_origin)
    # A newly installed provider may still be indexing imports. Retry this read
    # through the same menu; never manufacture a location or retry a mutation.
    deadline = time.monotonic() + 15
    while "semantic_target.py:1:13" not in result["text"] and time.monotonic() < deadline:
        driver.act("semantic-close")
        time.sleep(.25)
        result = driver.act("semantic-query", path=path, query="Go to definition", offset=41)
    assert result["size"] == size, ("Semantic results resized the editor", size, result["size"])
    assert "semantic_target.py:1:13" in result["text"], result
    if held_origin:
        held = driver.act("semantic-retire-origin", path=path, target="semantic_target.py", label="semantic_target.py:1:13")
        assert held == {"status": 200, "targetTabs": 0, "back": False, "caret": 42, "active": True, "retained": True}, held
        result = driver.act("semantic-query", path=path, query="Go to definition", offset=41)
        assert "semantic_target.py:1:13" in result["text"], result
    driver.act("semantic-open", path="semantic_target.py", label="semantic_target.py:1:13")
    assert "value = 42" in driver.act("content", path="semantic_target.py")
    eventually(lambda: driver.act("caret-offset", path="semantic_target.py"), 12)
    driver.act("navigate-history", direction="back", path=path)
    eventually(lambda: driver.act("caret-offset", path=path), 41)
    assert driver.act("editor-is-retained", path=path), "History replaced the retained source editor"
    if held_origin:
        assert original == {name: (folder / name).read_text() for name in original}
        return
    driver.act("navigate-history", direction="forward", path="semantic_target.py")
    eventually(lambda: driver.act("caret-offset", path="semantic_target.py"), 12)
    result = driver.act("semantic-query", path="semantic_target.py", query="Find usages", offset=13)
    deadline = time.monotonic() + 15
    while "navigation.py:" not in result["text"] and time.monotonic() < deadline:
        driver.act("semantic-close"); time.sleep(.25)
        result = driver.act("semantic-query", path="semantic_target.py", query="Find usages", offset=13)
    assert "navigation.py:" in result["text"], result
    assert result["size"] == size, "Usages resized the editor"
    driver.act("semantic-close")
    outline = driver.act("semantic-query", path="semantic_target.py", query="File outline", offset=13)
    assert "value · semantic_target.py:1:13" in outline["text"], outline
    assert outline["size"] == size
    driver.act("semantic-close")
    symbols = driver.act("semantic-query", path="semantic_target.py", query="Search workspace symbols", offset=13, term="calculate")
    assert "calculate" in symbols["text"] and "navigation.py:" in symbols["text"], symbols
    driver.act("semantic-close")
    driver.act("open", path="navigation.py")
    offset = original[path].index("calculate") + 2
    for query in ["Find callers", "Find callees"]:
        calls = driver.act("semantic-query", path="navigation.py", query=query, offset=offset)
        assert "navigation.py:" in calls["text"], calls
        assert calls["size"] == size
        driver.act("semantic-close")
    for name, source in original.items(): assert (folder / name).read_text() == source


CALL_HIERARCHY_SOURCE = {
    "origin.py": "from dependency import owned_leaf\n\ndef owned_middle() -> int:\n    return owned_leaf()\n",
    "caller.py": "from origin import owned_middle\n\n# Owned caller 🧪.\ndef owned_foreign_caller() -> int:\n    return owned_middle()\n",
    "dependency.py": "# Owned dependency 🧪.\n\ndef owned_leaf() -> int:\n    return 42\n",
    "stale_caller.py": "from origin import owned_middle\n\ndef owned_stale_caller() -> int:\n    return owned_middle()\n",
}


def call_hierarchy_acceptance(driver, folder):
    path = "origin.py"
    source = CALL_HIERARCHY_SOURCE[path]
    offset = source.index("owned_middle") + 2
    change = "# unsaved caller inquiry\n"
    driver.act("open", path=path)
    driver.act("source-tests-edit", path=path, text=change)
    assert driver.act("search-source", path=path) == source + change
    driver.act("remember-editor", path=path)
    size = driver.act("editor-size", path=path)

    def read(query, label):
        deadline = time.monotonic() + 25
        while True:
            result = driver.act("semantic-query", path=path, offset=offset, query=query)
            if label in result["text"]:
                assert result["size"] == size, result
                return
            driver.act("semantic-close")
            assert time.monotonic() < deadline, result
            time.sleep(.2)

    for query, target, symbol, position in (
        ("Find callers", "caller.py", "owned_foreign_caller", "4:5"),
        ("Find callees", "dependency.py", "owned_leaf", "3:5"),
    ):
        label = f"{symbol} · {target}:{position}"
        read(query, label)
        driver.act("semantic-open", path=target, label=label)
        before = CALL_HIERARCHY_SOURCE[target].split(symbol, 1)[0]
        eventually(lambda: driver.act("caret-offset", path=target), len(before.encode("utf-16-le")) // 2)
        driver.act("navigate-history", direction="back", path=path)
        eventually(lambda: driver.act("caret-offset", path=path), offset)
        assert driver.act("editor-is-retained", path=path)

    target = "stale_caller.py"
    label = "owned_stale_caller · stale_caller.py:3:5"
    read("Find callers", label)
    renamed = CALL_HIERARCHY_SOURCE[target].replace("owned_stale_caller()", "owned_stale_caller_new()")
    (folder / target).write_text(renamed)
    assert driver.act("semantic-refuse-name", path=path, target=target, label=label) == {
        "sourceVisible": True, "targetVisible": False,
    }
    assert driver.act("editor-is-retained", path=path)
    assert driver.act("editor-size", path=path) == size
    assert driver.act("search-source", path=path) == source + change
    for name, expected in {**CALL_HIERARCHY_SOURCE, target: renamed}.items():
        assert (folder / name).read_bytes() == expected.encode()


def language_cache_acceptance(driver, folder):
    # Requires the real Python language server; never substitutes canned tokens.
    path = "cache.py"
    original = (folder / path).read_text()
    driver.act("open", path=path)
    eventually(lambda: "counter" in driver.act("semantic-colors", path=path), True)
    for _ in range(3):
        colors = driver.act("append-with-cached-colors", path=path, text="\n# pending")
        assert "counter" in colors, "An edit cleared cached semantic colors"
    assert (folder / path).read_text() == original, "Language refresh must not save edits"
    driver.act("undo", path=path)
    assert "counter" in driver.act("semantic-colors", path=path)


def debug_thread_acceptance(driver, folder):
    path="%2F λ?#.py" if "--debug-literal" in sys.argv else "thread_debug.py";source=(folder/path).read_text();driver.act("open",path=path);driver.act("remember-editor",path=path);size=driver.act("editor-size",path=path)
    driver.act("debug-breakpoint",line=14);driver.act("debug-start",path=path)
    try: eventually(lambda:any("paused" in state for state in driver.act("debug-state")),True)
    except AssertionError as error: raise AssertionError(driver.act("debug-diagnostics")) from error
    reading=driver.act("debug-threads");workers=[item for item in reading["threads"] if "Hickory worker" in item["name"]];assert len(workers)==1,reading
    original=reading["selected"];driver.act("debug-thread-select",id=workers[0]["id"]);position=driver.act("debug-frame-select",name="worker");assert position["line"]>0,position
    expected=sum(len(line) for line in source.splitlines(keepends=True)[:position["line"]-1]);eventually(lambda:driver.act("construction-source",path=path,selection=True)["head"],expected)
    eventually(lambda:"worker_value = 'worker' · str" in driver.act("debug-locals"),True)
    assert "WORKER" in driver.act("debug-watch",expression="worker_value.upper()"),"Worker expression was not evaluated in its selected frame"
    expression="{'nested': {'answer': 41}}";driver.act("debug-watch",expression=expression);assert "nested" in driver.act("debug-expand",name=expression);expanded=driver.act("debug-expand",name="nested");assert "answer" in expanded and "41" in expanded,expanded
    wire=driver.act("debug-wire");children=[item for item in wire if item.get("op")=="children"];assert len(children)>=2 and all(all(item.get(field) is not None for field in ["stop","thread","frame","request_id"]) for item in children),children

    assert driver.act("editor-is-retained",path=path) and driver.act("editor-size",path=path)==size and (folder/path).read_text()==source
    driver.act("debug-thread-select",id=original);position=driver.act("debug-frame-select",name="<module>");assert position["line"]>0,position
    expected=sum(len(line) for line in source.splitlines(keepends=True)[:position["line"]-1]);eventually(lambda:driver.act("construction-source",path=path,selection=True)["head"],expected)
    try: eventually(lambda:"main_value = 'main' · str" in driver.act("debug-locals"),True)
    except AssertionError as error: raise AssertionError({"values":driver.act("debug-values"),"surface":driver.act("debug-diagnostics")}) from error
    assert "MAIN" in driver.act("debug-watch",expression="main_value.upper()"),"Main expression was not evaluated after thread return"
    assert driver.act("debug-move",kind="run_to",line=15)["supported"],"Engine-composed Run to line unavailable";assert driver.act("debug-frame-select",name="<module>")["line"]==15
    jump=driver.act("debug-move",kind="jump",line=14)
    if jump["supported"]:assert driver.act("debug-frame-select",name="<module>")["line"]==14

    driver.act("debug-stop");eventually(lambda:not any("paused" in state for state in driver.act("debug-state")),True)
    assert driver.act("editor-is-retained",path=path) and driver.act("editor-size",path=path)==size and (folder/path).read_text()==source

def model_diagram_acceptance(driver, folder):
    """Read the repository script and observe an edge update without a refresh click."""
    path = "workbook-demo/architecture.md"
    driver.act("browser-surface", url=driver.url + "?" + urlencode({"path": path}))
    driver.act("architecture-preview", path=path, edge_count=1, inspect_source=True)
    receipt = folder / "workbook-demo/shop/receipt.ts"
    receipt.write_text('export const receiptTotalCents = (quantity: number) => 800 * quantity;\n')
    driver.act("architecture-preview", path=path, edge_count=0)
    assert driver.act("architecture-link", path="workbook-demo/shop/receipt.ts") == 0


def workbook_acceptance(driver, folder):
    """The same saved sample exercises links, context breakpoints and an ordinary fence."""
    demo = folder / "workbook-demo"
    path = "workbook-demo/workbook.md"
    source = (demo / "workbook.md").read_text()
    rows = source.splitlines()
    def reveal(line):
        prefix = "".join(source.splitlines(keepends=True)[:line - 1])
        offset = len(prefix.encode("utf-16-le")) // 2
        driver.act("source-text-select", path=path, anchor=offset, head=offset)
        return offset

    driver.act("browser-surface", url=driver.url + "?" + urlencode({"path": "workbook-demo/project.md"}))
    driver.act("workbook-link", path="workbook-demo/project.md")
    assert driver.act("construction-source", path=path) == source
    context = next(i for i, row in enumerate(rows, 1) if row.startswith("     total ="))
    reveal(context)
    driver.act("debug-breakpoint", line=context)
    patch_header = next(i for i, row in enumerate(rows, 1) if row.startswith("+++ b/generated/coupon.py"))
    driver.act("workbook-debug", path="generated/coupon.py", at=reveal(patch_header))
    eventually(lambda: any("paused" in state for state in driver.act("debug-state")), True)
    driver.act("debug-continue")
    driver.act("workbook-output", debug=True, text="Coupon receipt: 1880 cents")
    eventually(lambda: all("paused" not in state and "running" not in state for state in driver.act("debug-state")), True)
    literal = next(i for i, row in enumerate(rows, 1) if row.startswith('print("<script>'))
    reveal(literal)
    driver.act("debug-breakpoint", line=literal)
    fence = next(i for i in range(literal - 1, 0, -1) if rows[i - 1] == "```python")
    driver.act("workbook-debug", path="python fence", at=reveal(fence))
    eventually(lambda: any("paused" in state for state in driver.act("debug-state")), True)
    driver.act("debug-continue")
    driver.act("workbook-output", debug=True, text="literal text</script>")
    driver.act("workbook-output", debug=True, text="This line is stderr.")
    eventually(lambda: all("paused" not in state and "running" not in state for state in driver.act("debug-state")), True)
    driver.act("workbook-run", path=path, at=reveal(fence))
    driver.act("workbook-output", text="This line is stderr.")
    assert (demo / "workbook.md").read_text() == source
    assert not (demo / "generated").exists(), "Debug should leave generated paths in its scratch tree"


def debug_acceptance(driver):
    driver.act("open", path="debug.py")
    driver.act("debug-breakpoint", line=2)
    driver.act("debug-start", path="debug.py")
    eventually(lambda: any("paused" in state for state in driver.act("debug-state")), True)
    driver.act("split"); driver.act("move")
    assert any("paused" in state for state in driver.act("debug-state"))
    driver.act("debug-step")
    eventually(lambda: any("value =" in value for value in driver.act("debug-values")), True)
    driver.act("debug-stop")
    eventually(lambda: not any("paused" in state for state in driver.act("debug-state")), True)

def smart_enter_acceptance(driver, folder):
    # Contract: .hickory-source/frontends/contract.md. Visible settings, real keys and disk.
    path = "enter.py"; source = (folder / path).read_text()
    driver.act("open", path=path)
    size = driver.act("editor-size", path=path)
    for mode, indent in [("smart", "        "), ("copy", "    "), ("none", "")]:
        driver.act("enter-setting", mode=mode)
        assert driver.act("editor-size", path=path) == size
        driver.act("enter-at-end", path=path)
        driver.act("save")
        eventually(lambda: (folder / path).read_text(), source + "\n" + indent)
        driver.act("undo", path=path)
        eventually(lambda: driver.act("content", path=path), source)


def editor_navigation_acceptance(driver, folder):
    # Contract: .hickory-source/frontends/contract.md. Real keys, menus and reload.
    path = "words.txt"
    original = (folder / path).read_text()
    driver.act("open", path=path)
    size = driver.act("editor-size", path=path)
    driver.act("editor-setting", modifier="Alt/Option", mode="pieces")
    driver.act("editor-setting", modifier="Ctrl", mode="word")
    assert driver.act("editor-size", path=path) == size
    assert driver.act("editor-word-selection", path=path, keys=["Alt+Shift+ArrowRight"]) == "THIS"
    assert driver.act("editor-word-selection", path=path, keys=["Alt+Shift+ArrowRight", "Alt+Shift+ArrowRight"]) == "THIS_IS"
    assert driver.act("editor-word-selection", path=path, keys=["Alt+Shift+ArrowRight", "Alt+Shift+ArrowRight", "Alt+Shift+ArrowLeft"]) == "THIS_"
    assert driver.act("editor-word-selection", path=path, keys=["Control+Shift+ArrowRight"]) == "THIS_IS_ONE_WORD"
    assert driver.act("reload-editor-settings") == {"control": "word", "alt": "pieces"}
    assert (folder / path).read_text() == original


def file_editing_acceptance(driver, folder):
    # Contract: .hickory-source/frontends/contract.md. Real keyboard and disk I/O.
    commands = driver.act("file-menu-items")
    for command in ["Open File", "Open Directory", "New Tab", "New Window", "Save", "Save As", "Save All", "Refresh"]:
        assert command in commands
    for path, unit in [("four.py", "    "), ("two.py", "  "), ("tabs.py", "\t")]:
        original = (folder / path).read_text()
        driver.act("file-command", command="Open File", path=path)
        driver.act("indent-tabs", path=path)
        eventually(lambda: driver.act("content", path=path), original + "\n" + unit * 2)
    driver.act("file-command", command="Save All")
    for path, unit in [("four.py", "    "), ("two.py", "  "), ("tabs.py", "\t")]:
        eventually(lambda: (folder / path).read_text().split("\n")[-1], unit * 2)
    driver.act("file-command", command="Save As", path="copied.py")
    eventually(lambda: (folder / "copied.py").exists(), True)
    assert (folder / "copied.py").read_text() == (folder / "tabs.py").read_text()


def search_acceptance(driver, folder):
    path = "search.txt"
    source = (folder / path).read_text()
    driver.act("open", path=path)
    driver.act("append", path=path, text="unsaved motion witness")
    for reduced in (False, True):
        state = driver.act("motion-search", path=path, reduced=reduced)
        assert state == {"duration": "0s" if reduced else "0.12s", "sameEditor": True, "stable": True}, state
    driver.act("undo", path=path)
    eventually(lambda: driver.act("search-source", path=path), source)
    assert (folder / path).read_text() == source, "Opening search must not save the draft"
    size = driver.act("editor-size", path=path)
    driver.act("search-open")
    assert driver.act("editor-size", path=path) == size
    driver.act("search-query", query=r"name=(\d+)", replacement="$1", regex=True)
    driver.act("search-replace-all")
    driver.act("save")
    eventually(lambda: (folder / path).read_text(), "😀 12\n34\n")
    driver.act("search-close")
    driver.act("undo", path=path)
    eventually(lambda: driver.act("search-source", path=path), source)

def folding_acceptance(driver, folder):
    path = "fold.txt"
    source = (folder / path).read_text()
    driver.act("open", path=path)
    driver.act("append", path=path, text="tail")
    driver.act("fold", path=path, line=1)
    eventually(lambda: driver.act("fold-count", path=path), 1)
    driver.act("save")
    eventually(lambda: (folder / path).read_text(), source + "tail")
    driver.act("split"); driver.act("move")
    eventually(lambda: driver.act("fold-count", path=path), 1)
    driver.act("unfold", path=path, line=1)
    eventually(lambda: driver.act("fold-count", path=path), 0)
    assert driver.act("content", path=path) == source + "tail"
    driver.act("undo", path=path)
    eventually(lambda: driver.act("content", path=path), source)

def spreadsheet_acceptance(driver, folder, backend):
    # One UI flow over the browser grid and the exact locally bundled native grid.
    source = "1,2,3\n4,5,6\n7,8,9\n"
    driver.act("open", path="spreadsheet.csv")
    for native in [False, True]:
        if native:
            driver.act("native-table", url=(ROOT / "apps/apple-simple/Sources/Resources/math.html").as_uri() + "?table", backend=backend, source=source, format="csv", reserveControlSpace=True)
        assert driver.act("spreadsheet-select", row=0, column=0) == "A1"
        assert driver.act("spreadsheet-select-header", axis="row", index=1) == "2:2"
        assert driver.act("spreadsheet-select-header", axis="column", index=1) == "B:B"
        assert driver.act("spreadsheet-select", row=0, column=0, endRow=1, endColumn=1) == "A1:B2"
        assert driver.act("spreadsheet-select", row=0, column=0, endRow=0, endColumn=1) == "A1:B1"
        touch_range = driver.act("spreadsheet-touch-range", row=0, column=0, endRow=1, endColumn=1)
        assert touch_range == "A1:B2", touch_range
        driver.act("spreadsheet-structure", button="+ Row")
        driver.act("spreadsheet-structure", button="+ Column")
        driver.act("spreadsheet-select", row=3, column=3)
        driver.act("spreadsheet-structure", button="− Row")
        driver.act("spreadsheet-select", row=0, column=3)
        driver.act("spreadsheet-structure", button="− Column")
        rectangle = [[0, 0], [0, 1], [1, 0], [1, 1]]
        for gesture in [{"touch": True}, {"continuing": True, "hoverRow": 0, "hoverColumn": 2},
                        {"continuing": True, "hoverRow": 2, "hoverColumn": 0, "releaseOutside": True}]:
            picked = driver.act("spreadsheet-formula-point", row=2, column=2, prefix="=sum(",
                                fromRow=1, fromColumn=1, toRow=0, toColumn=0, **gesture)
            assert picked == {"draft": "=sum(A1:B2", "preview": rectangle, "picked": rectangle}, picked
        driver.act("spreadsheet-formula", value=picked["draft"] + ")")
        eventually(lambda: driver.act("spreadsheet-value", row=2, column=2), "12")
        driver.act("spreadsheet-select", row=2, column=0)
        driver.act("spreadsheet-formula", value="0")
        eventually(lambda: driver.act("spreadsheet-value", row=2, column=0), "0")
        assert driver.act("spreadsheet-select", row=0, column=0, endRow=1, endColumn=0) == "A1:A2"
        driver.act("spreadsheet-fill", row=2, column=0)
        eventually(lambda: driver.act("spreadsheet-value", row=2, column=0), "7")
        assert driver.act("spreadsheet-height", key="Home") == 64
        assert driver.act("spreadsheet-height", key="ArrowDown") == 88
        if native:
            assert "=sum(A1:B2)" in driver.act("native-table-source")
            driver.act("native-table", url=(ROOT / "apps/apple-simple/Sources/Resources/math.html").as_uri() + "?table", backend=backend, source="", format="csv")
            driver.act("spreadsheet-select", row=0, column=0)
            driver.act("spreadsheet-formula", value="first")
            eventually(lambda: driver.act("native-table-source"), "first")
        else:
            driver.act("save")
            eventually(lambda: "=sum(A1:B2)" in (folder / "spreadsheet.csv").read_text(), True)
            driver.act("open", path="empty.csv")
            driver.act("spreadsheet-select", row=0, column=0)
            driver.act("spreadsheet-formula", value="first")
            driver.act("save")
            eventually(lambda: (folder / "empty.csv").read_text(), "first")


def table_acceptance(driver, folder):
    path = "table.md"; original = (folder / path).read_text()
    driver.act("open", path=path)
    driver.act("table-edit", before="120", value="121")
    driver.act("save")
    eventually(lambda: (folder / path).read_text(), original.replace("120", "121"))
    driver.act("undo", path=path)
    driver.act("save")
    eventually(lambda: (folder / path).read_text(), original)
    driver.act("table-source")
    assert "| café 😀 | 120 |" in driver.act("content", path=path)
    driver.act("table-grid")
    assert driver.act("table-keys", before="café 😀", keys=["ArrowRight"]) == "120"
    grip = driver.act("resize-gutter")
    assert grip["cursor"] == "ew-resize"
    assert grip["dragging"] == "rgb(22, 135, 255)" and grip["released"]
    assert grip["pointerWidth"] == grip["maximum"] == grip["keyboardWidth"]
    viewport = driver.act("resize-table-viewport")
    assert abs(viewport["viewport"] - viewport["rows"]) <= 1, viewport
    assert (folder / path).read_text() == original
    driver.act("open", path="stock.csv")
    assert driver.act("table-keys", before="Pen", keys=["ArrowRight"]) == "30"
    assert driver.act("table-caret") == {"start": 0, "end": 0}
    driver.act("table-edit", before="30", value="31")
    driver.act("save")
    eventually(lambda: (folder / "stock.csv").read_text(), 'Product,Stock\nPen,31\n')
    driver.act("table-source")
    assert "Pen,31" in driver.act("content", path="stock.csv")
    driver.act("table-grid")
    driver.act("open", path="caret.csv")
    driver.act("table-open-caret", before="abcdefghijk", offset=8)
    assert driver.act("table-caret") == {"start": 8, "end": 8}
    assert driver.act("table-keys", before="abcdefghijk", keys=["ArrowDown"]) == "x"
    assert driver.act("table-caret") == {"start": 1, "end": 1}
    assert driver.act("table-keys", before="x", keys=["ArrowDown"]) == "abcdefghijklm"
    assert driver.act("table-caret") == {"start": 8, "end": 8}
    driver.act("table-keys", before="abcdefghijklm", keys=["ArrowUp", "ArrowLeft", "ArrowDown"])
    assert driver.act("table-caret") == {"start": 0, "end": 0}
    driver.act("open", path="debug.py")
    eventually(lambda: driver.act("resize-gutter")["maximum"], 46)
    driver.act("split")
    for orientation, cursor in (("vertical", "ew-resize"), ("horizontal", "ns-resize")):
        pane = driver.act("resize-pane", orientation=orientation)
        assert pane["cursor"] == cursor and pane["color"] == "rgb(22, 135, 255)", pane
        assert pane["before"] == pane["pressed"] < pane["after"] and pane["released"], pane
    assert (folder / "caret.csv").read_text() == "Label,Count\nabcdefghijk,1\nx,2\nabcdefghijklm,3\n"

def markdown_acceptance(driver):
    driver.act("open", path="source.md")
    formatting = driver.act("markdown-formatting", path="source.md")
    assert formatting["heading"]["size"] > formatting["size"]
    assert int(formatting["bold"]["weight"]) >= 650
    assert formatting["bold"]["text"] == "bold"
    assert formatting["italic"]["italic"] == "italic"

def acceptance(driver, folder):
    plain = folder / "notes.txt"
    driver.act("open", path="notes.txt")
    assert driver.act("minimap") == 40
    assert driver.act("content", path="notes.txt") == "before"
    driver.act("append", path="notes.txt", text=" saved")
    driver.act("save")
    eventually(plain.read_text, "before saved")
    driver.act("append", path="notes.txt", text=" later")
    driver.act("split"); driver.act("move")
    assert driver.act("content", path="notes.txt") == "before saved later"
    driver.act("undo", path="notes.txt")
    eventually(lambda: driver.act("content", path="notes.txt"), "before saved")
    driver.act("open", path="source.md")
    driver.act("reorder-tab", path="source.md", before="notes.txt")
    eventually(lambda: driver.act("tab-order", path="notes.txt"), ["source.md", "notes.txt"])
    driver.act("reorder-tab", path="notes.txt", before="source.md")
    eventually(lambda: driver.act("tab-order", path="notes.txt"), ["notes.txt", "source.md"])
    panes = driver.act("pane-count")
    for edge in ["left", "right", "top", "bottom"]:
        driver.act("dock-tab", path="notes.txt", target="source.md", edge=edge)
        if edge == "left": panes += 1
        eventually(lambda: driver.act("pane-count"), panes)
        assert driver.act("content", path="notes.txt") == "before saved"
    driver.act("dock-tab", path="notes.txt", target="source.md", edge="center")
    panes -= 1
    eventually(lambda: driver.act("pane-count"), panes)
    eventually(lambda: driver.act("tab-order", path="notes.txt"), ["source.md", "notes.txt"])
    driver.act("append", path="notes.txt", text=" local")
    driver.act("close-tab")
    assert any("notes.txt" in tab for tab in driver.act("tabs"))
    plain.write_text("external")
    driver.act("save")
    eventually(lambda: any("changed on disk" in alert for alert in driver.act("alerts")), True)
    assert plain.read_text() == "external"
    assert driver.act("content", path="notes.txt") == "before saved local"
    driver.act("open", path="source.md")
    driver.act("append", path="source.md", text="\nMore prose.\n")
    driver.act("save")
    eventually(lambda: (folder / "source.md").read_text().endswith("\nMore prose.\n"), True)
    driver.act("agent"); driver.act("draft", text="unsent message")
    driver.act("move")
    assert driver.act("read-draft") == "unsent message"
    terminal_acceptance(driver)
    driver.act("screenshot", path=str(ROOT / "target/simple-browser.png"))

def conversation_history_organization_acceptance(driver, folder):
    sessions = folder / "sessions"
    before = {path.name: path.read_bytes() for path in sessions.glob("*.md")}
    first, follow_up, second = "First conversation", "First follow-up", "Second conversation"
    branch = "Branch from agent · Independent branch"

    def show(view):
        driver.act("conversation-history-view", view=view)

    def observe(title, visible=True):
        assert driver.act("conversation-history-entry", title=title, visible=visible) is visible

    def change(title, label):
        driver.act("conversation-history-action", title=title, label=label)

    def order(*titles):
        driver.act("conversation-history-order", titles=titles)

    show("History")
    order(first, branch, second)
    driver.act("conversation-history-entry", title=first, open=True)
    driver.act("draft", text="Keep my open draft")
    change(second, "Favorite")
    order(second, first, branch)
    change(follow_up, "Favorite")
    order(first, second, branch)
    show("Favorites")
    order(first, second)
    change(second, "Remove favorite")
    observe(first)
    observe(follow_up)
    observe(second, False)
    observe(branch, False)

    change(first, "Archive")
    observe(first, False)
    show("History")
    order(branch, second)
    observe(branch)
    observe(second)
    observe(follow_up, False)
    assert driver.act("read-draft") == "Keep my open draft"

    driver.act("conversation-history-reload")
    show("Archived")
    observe(first)
    observe(follow_up)
    observe(branch, False)
    assert driver.act("conversation-history-is-favorite", title=first)
    assert "Follow-up answer" in driver.act(
        "conversation-history-entry", title=follow_up, open=True, answer="Follow-up answer")
    change(first, "Restore")
    observe(first, False)
    show("Favorites")
    observe(first)
    change(first, "Remove favorite")
    observe(first, False)
    show("History")
    order(first, branch, second)
    observe(first)
    assert {path.name: path.read_bytes() for path in sessions.glob("*.md")} == before
    driver.act("pane-status-layout")


def conversation_tabs_acceptance(driver, folder):
    # Contract: .hickory-source/frontends/contract.md. Real host history and browser gestures.
    before = {path.name: path.read_bytes() for path in (folder / "sessions").glob("*.md")}
    state = driver.act("conversation-tabs")
    assert state["firstDraft"] == state["restored"] == "Keep first\nnext line", state
    assert "10 tokens" in state["firstUsage"] and "25 tokens" not in state["firstUsage"], state
    assert "25 tokens" in state["secondUsage"] and "10 tokens" not in state["secondUsage"], state
    assert state["branches"] == 2 and state["below"] and state["empty"], state
    assert "First answer" in state["reading"] and "Second answer" not in state["reading"], state
    assert state["footerSettings"] == state["redundantHeading"] == 0, state
    assert len(state["splitUsage"]) == 2, state
    assert any("10 tokens" in usage for usage in state["splitUsage"]), state
    assert any("25 tokens" in usage for usage in state["splitUsage"]), state
    assert any("✦" in title for title in state["titles"]), state
    assert state["reused"] and state["originalPreserved"] and state["iconButton"], state
    assert state["assistantDraft"] == "First answer" and state["userDraft"] == "First conversation", state
    assert "First conversation" not in state["userReading"], state
    assert state["savedBranch"]["answer"] == "Edited first answer" and state["savedBranch"]["provider"] == "human-edited", state
    assert isinstance(state["savedBranch"]["last_message_at_ms"], int), state
    assert "0 tokens" in state["zeroTokens"] and state["openedVisible"] and state["reopenedVisible"], state
    assert all((folder / "sessions" / name).read_bytes() == data for name, data in before.items())

def agent_acceptance(driver, folder):
    # Hydrate a Python conversation before continuing through the real send route.
    # The unavailable model keeps this check independent of provider access.
    text = "# Explain this\n\n```python\nprint('café 😀')\n```"
    driver.act("open", path="source.md")
    state = driver.act("agent-documents", text=text)
    assert state["readonly"] and state["stable"] and state["quiet"] and state["closed"], state
    assert "sonnet" in state["pickedModel"], state
    assert "Ln 1, Col 2" in state["sourcePosition"], state
    assert state["retained"] == text, state
    context = state["payload"]["context"]
    assert context["live"] is True and len(context["buffers"]) == 1, context
    source = context["buffers"][0]
    assert source["path"] == "source.md" and source["content"] == (folder / "source.md").read_text(), source
    assert {key: value for key, value in state["payload"].items() if key != "context"} == {
        "backend": "python", "prompt": text, "parent_id": "agent-history",
        "provider": "claude-subscription", "model": "unavailable-model", "effort": "high",
    }, state
    assert "# Previous question" in state["history"], state
    driver.act("screenshot", path=str(ROOT / "target/simple-agent.png"))

    path = "conversation/draft.md"
    driver.act("startup-held", url=driver.url, gates={"stylesheet": "**/katex.min.css?inline*"})
    driver.act("agent")
    eventually(lambda: driver.act("capability-held", name="stylesheet"), True)
    driver.act("source-text-type", path=path, text=text)
    driver.act("remember-editor", path=path)
    draft = driver.act("source-text-state", path=path)
    assert draft["source"] == text
    geometry = driver.act("editor-size", path=path)
    driver.act("capability-release", name="stylesheet", fail=True)
    eventually(lambda: driver.act("agent-render-status").startswith("Inline rendering unavailable"), True)
    assert driver.act("editor-is-retained", path=path)
    assert driver.act("editor-size", path=path) == geometry
    assert driver.act("source-text-state", path=path) == draft

def recorded_patch_acceptance(driver, folder):
    paths = [("user", "author.md", "value = 41", "generated.py"),
             ("agent", "review.txt", "assistant draft", None)]
    saved = {path: (folder / path).read_bytes() for path in ["author.md", "review.txt", "generated.py", "sessions/recorded-patch.md"]}
    for side, target, replacement, consequence in paths:
        driver.act("source-tab", label="Files")
        driver.act("open", path=target)
        driver.act("remember-editor", path=target)
        original = driver.act("source-text-state", path=target)
        driver.act("conversation-history-view", view="History")
        driver.act("conversation-history-entry", title="Review this construction.", open=True)
        message = f"conversation/recorded-patch-{side}.md"
        before = driver.act("source-text-state", path=message)
        assert "@@ -" in before["source"], before
        driver.act("recorded-patch-review", path=message)
        eventually(lambda: driver.act("proposal-state")["applyEnabled"], True)
        review = driver.act("proposal-state")["text"]
        assert replacement in review and f"recorded {'assistant' if side == 'agent' else side} fence" in review, review
        if consequence:
            assert f"Generated output: {consequence}" in review, review
        assert all((folder / path).read_bytes() == data for path, data in saved.items())
        applied = driver.act("proposal-apply")
        assert "Complete proposal applied to drafts" in applied, applied
        driver.act("proposal-close")
        assert driver.act("source-text-state", path=message) == before
        driver.act("source-tab", label="Files")
        driver.act("open", path=target)
        assert driver.act("editor-is-retained", path=target)
        assert replacement in driver.act("source-text-state", path=target)["source"]
        driver.act("undo", path=target)
        assert driver.act("source-text-state", path=target)["source"] == original["source"]
        assert all((folder / path).read_bytes() == data for path, data in saved.items())


def prepare_recorded_construction(root, side="assistant"):
    # Use the same selected operation for either message. Keep its owning
    # document separate from the other archived message, which has no evidence.
    import hashlib
    from textwrap import dedent
    assert side in ("user", "assistant")
    root = root.resolve()
    session = root / "sessions" / "agent.md"
    session.parent.mkdir(parents=True)
    target = "materialized.txt"
    root.joinpath(target).write_text("Independent working file\n")
    source = dedent("""
    <hick:project/>

    <hick:patch id="selected">
    --- a/materialized.txt
    +++ b/materialized.txt
    @@ -1 +1 @@
    -old
    +middle
    </hick:patch>
    <hick:patch id="later" after="selected">
    --- a/materialized.txt
    +++ b/materialized.txt
    @@ -1 +1 @@
    -middle
    +final
    </hick:patch>
    """).strip("\n")
    if side == "user":
        source = source.replace("<hick:project/>", "The retained request supplies this patch.", 1)

    def snapshot(value):
        return {"entries": {target: {"bytes": list(value), "kind": "File", "executable": False, "origins": []}}}

    result = b"final\n"
    fingerprint = hashlib.sha256(json.dumps({target: [list(result), "File", False]}, separators=(",", ":")).encode()).hexdigest()
    response = '<hick:project sources="request.md"/>\nThe retained request owns this patch.' if side == "user" else source
    sources = {"response.md": response}
    user = "Inspect the retained construction"
    if side == "user":
        sources["request.md"] = source
        user = f"<hick:input>\n{source}\n</hick:input>"
    assistant = f"<hick:input>\n{response}\n</hick:input>"
    capture = {"root": str(root), "entry": "response.md", "documents": {},
        "inventory": {"documents": list(sources), "exclude": []}, "starting": snapshot(b"old\n"),
        "completed": snapshot(result), "ambiguous": [], "error": None, "response": response,
        "artifact": {"entry": "response.md", "sources": sources, "expected": fingerprint},
        "session": str(session)}
    evidence = json.dumps({"turn": "declared-construction", "capture": capture}).replace("<", "\\u003c")
    session.write_text('<hick:session xmlns:hick="http://www.hickorydocs.com/1.0" start="2026-11-18T10:00:00Z" doc=".hick-workspace-agent">\n' +
        '<hick:user id="u1" turn="declared-construction" provider="codex-subscription" model="test">' + user + '</hick:user>\n' +
        '<hick:assistant>' + assistant + '</hick:assistant>\n' +
        '<hick:context kind="acp-turn-status">{"turn":"declared-construction","status":"ok"}</hick:context>\n' +
        '<hick:context kind="literate-project-capture">' + evidence + '</hick:context>\n</hick:session>\n')
    return {path: (root/path).read_text() for path in (target, 'sessions/agent.md')}


def recorded_fence_debug_acceptance(driver, folder, backend):
    import hashlib
    from urllib.request import urlopen

    recording = folder / "sessions/agent.md"
    original = recording.read_bytes()
    with urlopen(backend + "/api/docs/workspace/agent/turns", timeout=5) as response:
        [turn] = json.load(response)["turns"]
    assert turn["id"] == "recorded-fence-host"
    # Agent opens a new conversation; choose this retained record explicitly.
    driver.act("conversation-history-view", view="History")
    driver.act("conversation-history-entry", title="Question before code.", open=True)
    for role, side, result in [("user", "prompt", 41), ("agent", "answer", 52)]:
        source = turn[side]
        opening = next(index for index, line in enumerate(source.splitlines(), 1) if line.endswith("python"))
        path = f"conversation/{turn['id']}-{role}.md"
        driver.act("remember-editor", path=path)
        run = driver.act("recorded-fence-run", path=path, opening=opening)
        assert run["address"] == {"side": "user" if role == "user" else "assistant",
                                  "source_hash": hashlib.sha256(source.encode()).hexdigest(),
                                  "opening_line": opening - 1}, run
        assert str(result + 1) in run["output"].splitlines() and "wrong" not in run["output"], run
        assert recording.read_bytes() == original
        driver.act("recorded-fence-debug", path=path, opening=opening, breakpoint=opening+1)
        eventually(lambda: driver.act("recorded-fence-position", path=path), f"value = {result}")
        launch = [item for item in driver.act("debug-wire") if item.get("op") == "start"][-1]
        assert re.fullmatch(r"hick-project:///[0-9a-f]{16}/message.md", launch["doc"]), launch
        assert launch["source_hash"] == hashlib.sha256(source.encode()).hexdigest(), launch
        driver.act("debug-step")
        eventually(lambda: driver.act("recorded-fence-position", path=path), "print(value + 1)")
        assert driver.act("debug-watch", path=path, expression="value", expected=str(result)) == str(result)
        driver.act("debug-continue")
        eventually(lambda: sum("exit code 0" in label for label in driver.act("debug-state")), 1 if role == "user" else 2)
        assert driver.act("editor-is-retained", path=path)
        assert recording.read_bytes() == original
        assert not (folder / "fence.py").exists()


def draft_fence_debug_acceptance(driver, folder, backend):
    import hashlib
    from urllib.request import urlopen

    with urlopen(backend + "/api/docs/workspace/agent/turns", timeout=5) as response:
        before = response.read()
    path = "conversation/draft.md"
    source = "Check before sending.\n\n```python\nvalue = 68\nprint(value + 1)\n```"
    driver.act("draft", text=source)
    driver.act("remember-editor", path=path)
    position = driver.act("editor-position", path=path, anchor=2, head=7)
    editor_state = driver.act("source-text-state", path=path)
    run = driver.act("recorded-fence-run", path=path, opening=3)
    assert run["address"] == {"side": "user", "source": source, "opening_line": 2,
                              "source_hash": hashlib.sha256(source.encode()).hexdigest()}, run
    assert "69" in run["output"].splitlines(), run
    driver.act("recorded-fence-debug", path=path, opening=3, breakpoint=4)
    eventually(lambda: driver.act("recorded-fence-position", path=path), "value = 68")
    driver.act("debug-step")
    eventually(lambda: driver.act("recorded-fence-position", path=path), "print(value + 1)")
    assert driver.act("source-text-state", path=path) == editor_state
    assert driver.act("editor-position", path=path) == position
    assert driver.act("editor-write-state", path=path) == {"readOnly": False, "editable": True}
    driver.act("editor-position", path=path, anchor=0)
    driver.act("source-text-type", path=path, text="Edited: ")
    eventually(lambda: driver.act("recorded-fence-position", path=path), None)
    assert driver.act("editor-is-retained", path=path)
    assert driver.act("source-text-state", path=path)["source"] == "Edited: " + source
    driver.act("undo", path=path)
    assert driver.act("source-text-state", path=path)["source"] == source
    assert driver.act("recorded-fence-position", path=path) is None
    with urlopen(backend + "/api/docs/workspace/agent/turns", timeout=5) as response:
        assert response.read() == before
    assert not (folder / "fence.py").exists()


def npm_package_fixture(folder):
    source = (
        '{\n  "name": "hickory-package-fixture",\n  "version": "1.0.0",\n'
        '  "packageManager": "npm@11.0.0",\n  "dependencies": {},\n'
        '  "scripts": {"postinstall": "node -e \\"require(\'fs\').writeFileSync(\'lifecycle-ran\', \'yes\')\\""}\n}\n'
    )
    (folder / "package.json").write_bytes(source.encode())
    dependency = json.dumps({
        "name": "fixture-dep", "version": "1.2.3",
        "scripts": {"postinstall": "node -e \"require('fs').writeFileSync('lifecycle-ran', 'yes')\""},
    }).encode()
    with tarfile.open(folder / "fixture-dep.tgz", "w:gz") as archive:
        manifest = tarfile.TarInfo("package/package.json")
        manifest.size = len(dependency)
        archive.addfile(manifest, io.BytesIO(dependency))
    return (
        {"manifest": "package.json", "version": "file:./fixture-dep.tgz", "resolvedCount": 1,
         "sourceFragment": "node_modules/fixture-dep"},
        source.encode(),
        source.replace('"dependencies": {}', '"dependencies": {"fixture-dep": "file:./fixture-dep.tgz"}').encode(),
        folder / "package-lock.json",
        lambda: (folder / "node_modules/fixture-dep/package.json").is_file(),
    )


def uv_package_fixture(folder):
    wheel = "fixture_dep-1.2.3-py3-none-any.whl"
    source = (
        '[project]\nname = "hickory-python-fixture"\nversion = "1.0.0"\n'
        'requires-python = ">=3.11"\ndependencies = []\n\n'
        '[tool.uv]\npackage = false\n\n'
        f'[tool.uv.sources]\nfixture-dep = {{ path = "{wheel}" }}\n'
    )
    (folder / "pyproject.toml").write_bytes(source.encode())
    dist = "fixture_dep-1.2.3.dist-info"
    files = {
        "fixture_dep/__init__.py": '__version__ = "1.2.3"\n',
        f"{dist}/METADATA": "Metadata-Version: 2.1\nName: fixture-dep\nVersion: 1.2.3\n",
        f"{dist}/WHEEL": "Wheel-Version: 1.0\nRoot-Is-Purelib: true\nTag: py3-none-any\n",
    }
    files[f"{dist}/RECORD"] = "".join(f"{name},,\n" for name in [*files, f"{dist}/RECORD"])
    with zipfile.ZipFile(folder / wheel, "w") as archive:
        for name, content in files.items():
            archive.writestr(name, content)
    return (
        {"manifest": "pyproject.toml", "version": "1.2.3", "resolvedCount": 2,
         "sourceFragment": wheel, "requiredBy": "hickory-python-fixture 1.0.0"},
        source.encode(),
        source.replace("dependencies = []", 'dependencies = ["fixture-dep==1.2.3"]').encode(),
        folder / "uv.lock",
        lambda: any((folder / ".venv").rglob(f"{dist}/METADATA")),
    )


def go_package_fixture(folder):
    name = "example.invalid/fixture"
    version = "v1.2.3"
    source = b"module example.invalid/hickory-fixture\n\ngo 1.24.0\n"
    (folder / "go.mod").write_bytes(source)
    releases = folder.parent / "go-proxy" / name / "@v"
    releases.mkdir(parents=True)
    (releases / f"{version}.info").write_text(json.dumps({
        "Version": version, "Time": "2025-01-01T00:00:00Z",
    }))
    module_manifest = f"module {name}\n\ngo 1.24.0\n"
    (releases / f"{version}.mod").write_text(module_manifest)
    with zipfile.ZipFile(releases / f"{version}.zip", "w") as archive:
        archive.writestr(f"{name}@{version}/go.mod", module_manifest)
        archive.writestr(f"{name}@{version}/fixture.go", "package fixture\n")
    return (
        {"manifest": "go.mod", "version": version, "packageName": name},
        source,
        source + f"require {name} {version}\n".encode(),
        folder / "go.sum",
        lambda: (folder.parent / "go-cache" / f"{name}@{version}/fixture.go").is_file(),
    )


def package_acceptance(driver, folder, fixture):
    options, source, expected, lock, installed = fixture
    manifest = folder / options["manifest"]
    driver.act("package-open", **options)
    driver.act("package-review-add", **options)
    assert manifest.read_bytes() == source
    driver.act("change-apply")
    assert manifest.read_bytes() == source
    assert not lock.exists()
    driver.act("change-close")
    driver.act("file-command", command="Save All")
    eventually(manifest.read_bytes, expected)

    driver.act("package-open", **options)
    changed = expected + b"\n"
    manifest.write_bytes(changed)
    driver.act("package-restore", stale=True, **options)
    assert not lock.exists()
    assert not installed()

    driver.act("package-open", **options)
    driver.act("package-restore", stale=False, **options)
    eventually(lock.is_file, True)
    eventually(installed, True)
    assert manifest.read_bytes() == changed
    if manifest.name == "go.mod":
        assert "example.invalid/fixture v1.2.3/go.mod h1:" in lock.read_text()
    elif manifest.name == "package.json":
        assert not (folder / "lifecycle-ran").exists()
        assert not (folder / "node_modules/fixture-dep/lifecycle-ran").exists()
    driver.act("package-open", **options)
    driver.act("package-read-restored", **options)


def terminal_acceptance(driver):
    # Contract: .hickory-source/frontends/contract.md. Real PTY and real keys.
    driver.act("terminal")
    driver.act("terminal-draft", text="printf 'hickory-terminal-check\\n'")
    driver.act("terminal-send")
    eventually(lambda: "hickory-terminal-check" in driver.act("terminal-screen").splitlines(), True)
    # Cursor editing belongs to the shell, rather than a second input widget.
    driver.act("terminal-draft", text="printf 'cursor-X\\n'")
    for _ in range(4): driver.act("terminal-key", key="ArrowLeft")
    driver.act("terminal-key", key="Backspace")
    driver.act("terminal-draft", text="Y")
    driver.act("terminal-key", key="End")
    driver.act("terminal-send")
    eventually(lambda: "cursorYX" in driver.act("terminal-screen").splitlines(), True)
    driver.act("terminal-draft", text="printf 'retained-session\\n'")
    driver.act("move")
    driver.act("terminal-send")
    eventually(lambda: "retained-session" in driver.act("terminal-screen").splitlines(), True)
    # Raw mode receives one key without Enter; alternate-screen output must render.
    raw = "import os,tty,termios; old=termios.tcgetattr(0); tty.setraw(0); print('\\x1b[?1049h\\x1b[2J\\x1b[HRAW-READY',flush=True); b=os.read(0,1); termios.tcsetattr(0,termios.TCSADRAIN,old); print('\\x1b[?1049l\\r\\nRAW-'+b.hex(),flush=True)"
    import shlex
    driver.act("terminal-draft", text="python3 -c " + shlex.quote(raw)); driver.act("terminal-send")
    eventually(lambda: "RAW-READY" in driver.act("terminal-screen"), True)
    driver.act("terminal-key", key="Control+n")
    eventually(lambda: "RAW-0e" in driver.act("terminal-screen").splitlines(), True)
    before = driver.act("terminal-size")
    assert before["separateInputs"] == 0, before
    driver.act("terminal-resize", width=1350, height=900)
    eventually(lambda: driver.act("terminal-size")["width"] > before["width"], True)
    driver.act("terminal-draft", text="sleep 30")
    driver.act("terminal-send")
    driver.act("terminal-key", key="Control+c")
    driver.act("terminal-draft", text="printf 'interrupt-ok\\n'")
    driver.act("terminal-send")
    eventually(lambda: "interrupt-ok" in driver.act("terminal-screen").splitlines(), True)
    driver.act("terminal-draft", text="python3 -c \"import sys; print('EOF-READY',flush=True); print('EOF-'+str(len(sys.stdin.read(1))),flush=True)\"")
    driver.act("terminal-send")
    eventually(lambda: "EOF-READY" in driver.act("terminal-screen").splitlines(), True)
    driver.act("terminal-eof")
    eventually(lambda: "EOF-0" in driver.act("terminal-screen").splitlines(), True)
    protocol = driver.act("native-terminal-protocol", url=(ROOT / "apps/apple-simple/Sources/Resources/math.html").as_uri())
    assert protocol["input"] == "café 😀\x1b[A\x03", protocol
    assert protocol["sizes"][-1]["cols"] > protocol["sizes"][0]["cols"], protocol
    assert protocol["color"] == 1 and protocol["cursor"] is False, protocol
    assert "default-src 'none'" in protocol["network"], protocol


def embedded_acceptance(driver, folder):
    # Contract: .hickory-source/frontends/contract.md. Real controls, links and disk.
    driver.act("open", path="diagram.md")
    state = driver.act("embedded-controls", path="diagram.md")
    assert state["height"] < 280, state
    assert state["opened"].rstrip("\n") == (folder / "sample.txt").read_text().rstrip("\n"), state
    assert '"href":"sample.txt"' in (folder / "diagram.md").read_text()
    driver.act("open", path="mermaid.md")
    assert driver.act("mermaid-link").rstrip("\n") == (folder / "sample.txt").read_text().rstrip("\n")
    driver.act("open", path="scroll.md")
    state = driver.act("embedded-wheel", path="scroll.md")
    assert state["first"] > 0 and state["after"] > state["before"], state
    assert state["nested"] == 0 and state["moved"] > 0, state


# Contract: .hickory-source/frontends/contract.md
def element_authoring_acceptance(driver, folder):
    driver.act("open", path="scroll.md")
    driver.act("element-scroll", path="scroll.md")
    path = "element-authoring.md"
    source = "# Before\r\n\r\nPlain prose.\r\n"
    driver.act("open", path=path)
    driver.act("editor-position", path=path, anchor=0)
    geometry = driver.act("editor-rect", path=path)

    driver.act("element-insert", query="copy", choice="Copy Reuse")
    insert = '<hick:copy id="example">\r\nThe text to reuse.\r\n</hick:copy>\r\n\r\n'
    assert driver.act("element-field", label="^Id", text="example") == insert
    assert driver.act("source-text-state", path=path)["source"] == source
    driver.act("element-confirm", label="Insert")
    draft = driver.act("source-text-state", path=path)
    assert draft["source"] == insert + source
    start = insert.index("The text to reuse.")
    assert draft["selection"] == [{"anchor": start, "head": start + len("The text to reuse.")}]

    driver.act("element-edit", label="Edit Copy on line 1")
    assert 'id="revised"' in driver.act("element-field", label="^Id", text="revised")
    driver.act("element-confirm", label="Apply edit")
    assert 'id="revised"' in driver.act("source-text-state", path=path)["source"]
    driver.act("undo", path=path)
    assert driver.act("source-text-state", path=path)["source"] == insert + source
    driver.act("undo", path=path)
    assert driver.act("source-text-state", path=path)["source"] == source

    driver.act("element-edit", label="Edit Heading on line 1")
    assert driver.act("element-field", label="^Text$", text="After") == "# After"
    driver.act("element-confirm", label="Apply edit")
    assert driver.act("source-text-state", path=path)["source"] == source.replace("Before", "After")
    assert driver.act("editor-rect", path=path) == geometry
    assert (folder / path).read_bytes() == source.encode()


def patch_editing_acceptance(driver, folder, rust=False):
    path = "patch.md"
    original = (folder / path).read_bytes()
    if rust:
        driver.act("browser-surface", url=driver.url + "?source-editor=rust")
    else:
        driver.act("open", path=path)
    receipt = driver.act("patch-editing", path=path, rust=rust)
    assert receipt["constructed"] == "# 🐝 stable\nrender(1,\r\n   2,\n   3)\n", receipt
    saved = (folder / path).read_bytes()
    if rust:
        assert b"+render(1,\r\n+   2,\n+   3)\n" in saved, saved
        assert saved.endswith(b"\n# Neighbor stays\n"), saved
    else:
        assert saved == original, "The unsaved source document must stay off disk"
    print(json.dumps(receipt, ensure_ascii=False))


def inline_features_acceptance(driver, folder):
    # These observations go through real DOM controls and exact workspace bytes.
    for path, kind in [("diagram.md", "diagram"), ("fenced.md", "syntax"), ("patch.md", "patch")]:
        original = (folder / path).read_text()
        driver.act("open", path=path)
        state = driver.act("inline-feature-state", path=path, kind=kind)
        if kind == "diagram":
            assert state == {"nodes": 3, "position": "absolute"}, state
        elif kind == "syntax":
            assert "def" in state["keywords"] and "return" in state["keywords"] and state["colored"], state
            driver.act("fold", path=path, line=1)
            assert driver.act("fold-count", path=path) == 1
            driver.act("unfold", path=path, line=1)
        else:
            assert state["editors"] == 2 and not state["alerts"], state
            assert any('print(2)' in text for text in state["code"]), state
        assert (folder / path).read_text() == original, "Presentation must not save source"


def table_focus_controls_acceptance(driver, folder, backend):
    """Focus reveals both bars without changing the grid or neighboring lines."""
    (folder / "table-focus.md").write_text(
        "Before the table.\n\n| A | B |\n| --- | --- |\n| one | two |\n\nAfter the table.\n"
    )
    # A long value wraps in the third column. The other cells share its height.
    selection_source = (
        "| A | B | C |\n| --- | --- | --- |\n"
        "| one | | This text wraps and makes the row taller than the other cells. "
        "This second sentence gives the row more room to wrap. |\n"
    )
    (folder / "table-selection.md").write_text("# Select cells\n\n" + selection_source)
    driver.act("open", path="table-focus.md")
    inline = driver.act("table-focus-controls", adjacent=True)
    assert inline["geometry"] == inline["focusedGeometry"], inline
    gutter = inline["lineGutter"]
    rows = inline["rowGutter"]
    assert abs(gutter["x"] - rows["x"]) < 1 and abs(gutter["width"] - rows["width"]) < 1, inline
    previous, following = inline["neighboringLines"]
    above, below = inline["above"], inline["below"]
    assert above["y"] < previous[1] and above["y"] + above["height"] > previous[0], inline
    assert below["y"] < following[1] and below["y"] + below["height"] > following[0], inline

    # The outline belongs to the full cell on both clicks, even when the text
    # box occupies only the top of the row.
    short = {"cell": "A2", "text": "one", "fullOutline": True}
    empty = {"cell": "B2", "text": "", "fullOutline": True}
    driver.act("open", path="table-selection.md")
    assert driver.act("select-table-cell-below-text", row=1, column=0) == short
    assert driver.act("select-table-cell-below-text", row=1, column=1) == empty

    native_url = (ROOT / "apps/apple-simple/Sources/Resources/math.html").as_uri() + "?table"
    driver.act("native-table", url=native_url, backend=backend, source="A,B\none,two\n", format="csv",
               reserveControlSpace=False)
    compact = driver.act("table-focus-controls", overlay=True)
    assert compact["geometry"] == compact["focusedGeometry"], compact
    assert compact["bounds"]["y"] == compact["geometry"]["y"], compact
    assert compact["lastCellReachable"], compact

    driver.act("native-table", url=native_url, backend=backend, source="A,B\none,two\n", format="csv",
               reserveControlSpace=True)
    bounded = driver.act("table-focus-controls")
    assert bounded["geometry"] == bounded["focusedGeometry"], bounded
    assert bounded["above"]["y"] + bounded["above"]["height"] <= bounded["geometry"]["y"], bounded
    assert bounded["below"]["y"] >= bounded["geometry"]["y"] + bounded["geometry"]["height"], bounded

    # Apple and Android package the same spreadsheet bundle. Exercise mouse
    # and touch input on it while keeping the host-supplied table unchanged.
    driver.act("native-table", url=native_url, backend=backend, source=selection_source, format="markdown", touch=True)
    assert driver.act("select-table-cell-below-text", row=1, column=0) == short
    assert driver.act("select-table-cell-below-text", row=1, column=1, touch=True) == empty
    assert driver.act("native-table-source") == selection_source


def table_dataflow_acceptance(driver, folder, backend):
    """One real dataflow exercised through browser and native shared surfaces."""
    driver.act("browser-surface", url=driver.url)
    path = folder / "tables.md"
    def record():
        result = subprocess.run([str(ROOT / "target/debug/hick"), "run", "tables.md", "--cache"], cwd=folder, env={**os.environ, "HICKORY_EXECUTOR": "local", "HICKORY_STATE_DIR": str(folder.parent / "state")}, capture_output=True, text=True)
        assert result.returncode == 0, result.stderr
    marker = folder / "table-producer-ran"
    driver.act("open", path="tables.md")
    state = driver.act("table-dataflow-state", tea="6")
    assert state["readonly"] == 0 and not marker.exists(), state
    record()
    assert marker.read_text() == "ran"
    driver.act("refresh-recorded")
    state = driver.act("table-dataflow-state", tea="6", total="11")
    assert state == {"tea": "6", "cake": "5", "total": "11", "readonly": 1}, state
    marker.unlink()
    driver.act("table-dataflow-edit", value="4")
    driver.act("save")
    eventually(lambda: "Tea,4" in path.read_text(), True)
    state = driver.act("table-dataflow-state", tea="8")
    assert state["tea"] == "8" and state["cake"] == "5" and not marker.exists(), state
    record()
    assert marker.read_text() == "ran"
    driver.act("refresh-recorded")
    state = driver.act("table-dataflow-state", tea="8", total="13")
    assert state["total"] == "13" and state["readonly"] == 1, state
    source = path.read_text()
    order = re.search(r'<hick:table id="Order"[^>]*>\n(.*?)</hick:table>', source, re.S).group(1)
    driver.act("native-table", url=(ROOT / "apps/apple-simple/Sources/Resources/math.html").as_uri() + "?table", backend=backend, source=order, format="csv", header=True, language="python", scope={"source": source, "table": "Order"})
    # The same real formula route receives the full document through the native bridge.
    eventually(lambda: driver.act("spreadsheet-value", row=1, column=2), "8")
    output = "\x1eHICKORY_DISPLAY " + json.dumps({"kind": "table", "schema": [{"name": "Value", "dtype": "text"}], "rows": [["=1+1"]], "offset": 0, "has_more": False})
    state = driver.act("native-output", url=(ROOT / "apps/apple-simple/Sources/Resources/math.html").as_uri(), source=output)
    assert "=1+1" in state["text"] and state["editable"] == 0, state

def workspace_media_acceptance():
    """Open, embed, replay and capture media against a fresh workspace engine."""
    # Contract: .hickory-source/guarantees/agent/the-agent-pane-is-a-live-document/contract.md
    import base64
    import urllib.error
    import urllib.request

    with tempfile.TemporaryDirectory(prefix="hickory-media-") as temporary:
        folder = Path(temporary) / "workspace"
        (folder / "sessions").mkdir(parents=True)
        (folder / "notes").mkdir()
        photo = folder / "notes/photo.png"
        clip = folder / "notes/clip.webm"
        subprocess.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i", "color=blue:s=64x48",
                        "-frames:v", "1", "-threads", "1", "-update", "1", str(photo)], check=True)
        subprocess.run(["ffmpeg", "-v", "error", "-f", "lavfi", "-i", "color=blue:s=64x48:d=1",
                        "-c:v", "libvpx", str(clip)], check=True)
        (folder / "notes/Photo #1.png").write_bytes(photo.read_bytes())
        source = "# Media\n\n![A photo](Photo%20%231.png)\n\n![A clip](clip.webm)\n\n`![Code](clip.webm)`\n"
        (folder / "notes/media.md").write_text(source)
        files = [{"name": file.name, "media_type": mime, "data": base64.b64encode(file.read_bytes()).decode()}
                 for file, mime in [(photo, "image/png"), (clip, "video/webm")]]
        runtime = json.dumps({"turn": "recorded-media", "backend": "python",
                              "context": json.dumps({"editors": {"attachments": files}})})
        (folder / "sessions/media.md").write_text(
            '<hick:session xmlns:hick="http://www.hickorydocs.com/1.0" start="2026-11-13T10:00:00Z" doc=".hick-workspace-agent">\n'
            '<hick:user id="media" turn="recorded-media" provider="codex-subscription" model="test">Recorded media</hick:user>\n'
            f'<hick:context kind="python-runtime">{runtime}</hick:context>\n'
            '<hick:assistant>![Message clip](notes/clip.webm)</hick:assistant>\n'
            '<hick:context kind="acp-turn-status">{"turn":"recorded-media","status":"ok"}</hick:context>\n'
            '</hick:session>\n')
        outside = Path(temporary) / "outside.png"
        outside.write_bytes(photo.read_bytes())
        (folder / "notes/linked.png").symlink_to(outside)
        processes = []
        driver = None
        environment = {**os.environ, "HICKORY_STATE_DIR": str(Path(temporary) / "state")}
        try:
            with socket.socket() as reservation:
                reservation.bind(("127.0.0.1", 0))
                port = reservation.getsockname()[1]
            ui = f"http://127.0.0.1:{port}"
            engine = start([os.environ.get("HICKORY_SIMPLE_TEST_ENGINE", str(ROOT / "target/debug/examples/engine_client")),
                            str(folder), "window", ui], env=environment)
            processes.append(engine)
            backend = origin(engine)

            response = urllib.request.urlopen(urllib.request.Request(
                backend + "/api/asset?path=notes%2Fclip.webm", headers={"Range": "bytes=4-9"}))
            with response:
                assert response.status == 206 and response.read() == clip.read_bytes()[4:10]
            try:
                urllib.request.urlopen(backend + "/api/asset?path=notes%2Flinked.png")
            except urllib.error.HTTPError as error:
                assert error.code == 403, error
            else:
                raise AssertionError("A media reference escaped the workspace")

            turns = json.load(urllib.request.urlopen(backend + "/api/docs/workspace/agent/turns"))["turns"]
            assert turns[0]["attachments"] == [{"name": item["name"], "media_type": item["media_type"], "index": index}
                                               for index, item in enumerate(files)], turns
            recorded = backend + "/api/docs/workspace/agent/turns/recorded-media/attachments/"
            with urllib.request.urlopen(recorded + "1") as response:
                assert response.read() == clip.read_bytes()
            forged = urllib.request.Request(backend + "/api/docs/workspace/agent", method="POST",
                headers={"Content-Type": "application/json"}, data=json.dumps({"prompt": "x", "backend": "python",
                "context": {"attachments": [{**files[0], "media_type": "video/webm"}]}}).encode())
            try:
                urllib.request.urlopen(forged)
            except urllib.error.HTTPError as error:
                assert error.code == 400 and b"video container" in error.read()
            else:
                raise AssertionError("Forged video attachment was admitted")

            vite = start(["node", "node_modules/vite/bin/vite.js", "--config", "vite.config.ts",
                          "--mode", "test", "--host", "127.0.0.1", "--port", str(port), "--strictPort"],
                         cwd=ROOT / "apps/web", env={**environment, "HICKORY_API_ORIGIN": backend,
                                                     "VITE_HICKORY_RUST_EDITOR_ASSET": ""})
            processes.append(vite)
            driver = BrowserDriver(origin(vite), navigate=False, camera=True)
            driver.act("workspace-media", url=driver.url, photo=str(photo), video=str(clip))
            assert (folder / "notes/media.md").read_text() == source
        finally:
            if driver is not None:
                driver.close()
            for process in reversed(processes):
                stop(process)
    print("Workspace media: real asset ranges and recorded media, Markdown rendering, file selection and synthetic photo/video capture passed")


if __name__ == "__main__":
    if "--media-only" in sys.argv:
        workspace_media_acceptance()
        sys.exit(0)
    processes = []; driver = None
    with tempfile.TemporaryDirectory(prefix="hickory-simple-") as temporary:
        folder = Path(temporary) / "workspace"; folder.mkdir()
        for name, unit in [("four.py", "    "), ("two.py", "  "), ("tabs.py", "\t")]:
            (folder / name).write_text("def orders():\n" + unit + "pass\n# end")
        (folder / "scroll.md").write_text("Before paragraph.\n\n" * 8 + "| A | B |\n| --- | --- |\n" + "| value | 1 |\n" * 50 + "\nAfter paragraph.\n\n" * 80)
        (folder / "mermaid.md").write_text('<hick:diagram renderer="mermaid">\nflowchart TD\n A[Source]\n click A "sample.txt"\n</hick:diagram>')
        (folder / "sample.txt").write_text("Linked source file\n")
        (folder / "diagram.md").write_text('<hick:diagram renderer="graph">{"topology":{"nodes":[{"id":"a","href":"sample.txt"},{"id":"b"},{"id":"c"}],"edges":[{"from":"a","to":"b"}]},"layout":{"a":{"x":0,"y":0},"b":{"x":180,"y":0},"c":{"x":360,"y":0}}}</hick:diagram>')
        (folder / "fenced.md").write_text('# Fenced section\n\n```python\ndef coupon():\n    return "café 😀"\n```\n')
        (folder / "patch.md").write_text('<hick:project/>\n<hick:file id="base" path="x.py">\nprint(1)\n</hick:file>\n```patch id="change" after="base"\n--- a/x.py\n+++ b/x.py\n@@ -1 +1 @@\n-print(1)\n+print(2)\n```\n')
        patch_provider_source = None
        if "--patch-provider-only" in sys.argv:
            patch_provider_source = (
                "# 🐝 stable\n"
                "class Book:\n"
                "    priceCents: int = 799\n"
                "    def checkout(self, amount: int, currency: str) -> str:\n"
                "        return currency\n"
                "\n"
                "book = Book()\n"
                "price = book\n"
            )
            old = patch_provider_source.replace("price = book", "price = 0")
            context = "".join(" " + row for row in old.splitlines(keepends=True)[:-1])
            (folder / "patch.md").write_text(
                '<hick:project/>\n<hick:file id="base" path="x.py">\n' + old + '</hick:file>\n'
                + '```patch id="change" after="base"\n--- a/x.py\n+++ b/x.py\n@@ -1,8 +1,8 @@\n'
                + context + '-price = 0\n+price = book\n```\n\n# Neighbor stays\n'
            )
        if "--patch-editing-only" in sys.argv:
            (folder / "patch.md").write_bytes(('<hick:project/>\n<hick:file id="base" path="x.py">\n# 🐝 stable\nrenderOld\n</hick:file>\n'
                '```patch id="change" after="base"\n--- a/x.py\n+++ b/x.py\n@@ -1,2 +1,2 @@\n # 🐝 stable\n-renderOld\n+render\n```\n\n# Neighbor stays\n').encode())
        table_source = (ROOT / "examples/simple-ui/tables.md").read_text()
        table_source = table_source.replace('order = table("Order")', f'from pathlib import Path\nPath({str(folder / "table-producer-ran")!r}).write_text("ran")\norder = table("Order")')
        (folder / "tables.md").write_text(table_source)
        (folder / "notes.txt").write_text("before")
        mobile_paths = []
        if "--mobile-navigation-only" in sys.argv:
            mobile_paths = [f"workspace-file-{number:02d}.txt" for number in range(5)]
            for path in mobile_paths:
                (folder / path).write_text(path + "\n")
        if {"--standalone-build-only", "--standalone-rebuild-only", "--standalone-clean-only"}.intersection(sys.argv):
            standalone_build_fixture(folder)
        package_fixture = None
        if "--npm-packages-only" in sys.argv:
            package_fixture = npm_package_fixture(folder)
        elif "--uv-packages-only" in sys.argv:
            package_fixture = uv_package_fixture(folder)
        elif "--go-packages-only" in sys.argv:
            package_fixture = go_package_fixture(folder)
        rust_built = "--rust-source-built-only" in sys.argv
        rust_source = rust_built or "--rust-source-only" in sys.argv
        rust_opening = "--rust-opening-markdown-only" in sys.argv
        rust_inline_viewport = "--rust-inline-viewport-only" in sys.argv
        inline_path = "rust-inline-viewport.md"
        if rust_inline_viewport:
            inline_source = ("Start $e^2$ " + "aa bb cc $m^2$ dddd " * 89 + " end $z^2$ here.\r\n\r\nLast 😀\r\n").encode()
            (folder / inline_path).write_bytes(inline_source)
        opening_path = "rust-opening.md"
        if rust_opening:
            demo = (ROOT / "examples/projects/blazor-todos/README.md").read_bytes()
            (folder / opening_path).write_bytes((
                "# Opening 😀\r\n\r\nLeading formula $a^2$.\r\n\r\n"
                "| Item | Count |\r\n| --- | --- |\r\n| standalone | 23 |\r\n\r\n"
            ).encode() + demo * 16 + b"\r\n\r\n" + b"Dense row $z_{dense}$ and $q_{dense}$.\r\n" * 20_000
                + b"Spacer row.\r\n" * 120 + b"\r\nTail equation $t^2$.\r\n")
        rust_code_model = "--rust-code-model-only" in sys.argv
        rust_room = "--rust-room-only" in sys.argv
        draft_runnable_occurrences = "--agent-draft-runnable-occurrences-only" in sys.argv
        draft_occurrences = draft_runnable_occurrences or "--agent-draft-occurrences-only" in sys.argv
        runnable_occurrences = draft_runnable_occurrences or "--rust-runnable-fence-occurrences-only" in sys.argv
        fence_occurrences = draft_occurrences or runnable_occurrences or "--rust-fence-occurrences-only" in sys.argv
        mac_generated_occurrences = "--mac-generated-occurrences-only" in sys.argv
        generated_occurrences = mac_generated_occurrences or "--rust-generated-occurrences-only" in sys.argv
        comparison_occurrences = "--rust-comparison-occurrences-only" in sys.argv
        stock_occurrences = draft_occurrences or (
            (generated_occurrences or comparison_occurrences) and "--stock-source-editor" in sys.argv
        )
        rust_occurrences = (fence_occurrences or generated_occurrences or comparison_occurrences
                            or "--rust-occurrences-only" in sys.argv)
        mac_inline_reading = "--mac-inline-reading-only" in sys.argv
        android_inline_reading = "--android-inline-reading-only" in sys.argv
        rust_inline_reading = "--rust-inline-reading-only" in sys.argv or mac_inline_reading or android_inline_reading
        rust_hover = "--rust-hover-only" in sys.argv
        rust_navigation = "--rust-navigation-only" in sys.argv
        rust_grouped = "--rust-grouped-editing-only" in sys.argv
        if rust_grouped:
            grouped_path = "rust-grouped.txt"
            grouped_source = "pq🙂xy\r\ns\r\nuvwx\ncall(alpha, alpha)\r\n" + "a" * 257 + "\r\n"
            (folder / grouped_path).write_bytes(grouped_source.encode())
        rust_everyday = "--rust-everyday-only" in sys.argv
        root_entry = "--browser-root" in sys.argv
        editor_commands = "--editor-commands-only" in sys.argv
        agent_selection = "--agent-selection-only" in sys.argv
        if editor_commands:
            command_path = "editor_commands.py"
            command_source = "def total():\r\n    value = combine(alpha, beta)\n    return value\r\n# tail 🧪"
            (folder / command_path).write_bytes(command_source.encode())
            command_literate_path = "editor_commands.md"
            command_literate_source = ('<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\r\n'
                                       '<h:file path="direct.py">\r\n'
                                       "    note = '🧪'; total = combine(alpha, beta)\r\n"
                                       '</h:file>\r\n</h:doc>\r\n')
            (folder / command_literate_path).write_bytes(command_literate_source.encode())
            comment_refusals = [
                ("editor_commands.css", "#probe {\r\n  color: rebeccapurple;\n}\r\n", "color"),
                ("editor_commands.json", '{\r\n  "enabled": true\r\n}\r\n', "enabled"),
                ("editor_commands.html", "<main>\r\n  <p>Markup</p>\r\n</main>\r\n", "Markup"),
            ]
            for path, source, _ in comment_refusals:
                (folder / path).write_bytes(source.encode())
        if rust_everyday:
            everyday_sources = {
                "rust_edit.cpp": "int value() \r\n",
                "rust_edit.py": "# Explanation\r\nif True:\r\n    text = \"hello\"\r\n    print(text)\r\n",
                "rust_edit_fences.md": "Read this paragraph.\n\n```python\nif True:\n\n```\n",
                "rust_edit_nested.md": ('<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n'
                    '<h:file path="outer.cpp">\nint value() {\n'
                    '<h:file path="inner.py">\nif True:\n    local = 1\n</h:file>\n'
                    '    return 0;\n}\n</h:file>\n</h:doc>\n'),
            }
            for path, source in everyday_sources.items():
                (folder / path).write_bytes(source.encode())
        if rust_navigation:
            navigation_path = "rust_navigation.py"
            navigation_source = ("from semantic_target import value\n\ndef local_total(amount: int) -> int:\n"
                "    return amount * 2\n\n" + "# Keep the call away from its declaration.\n" * 52
                + "\nlocal = local_total(2)\nprint(value)\n" + "# End of source.\n" * 16)
            (folder / navigation_path).write_text(navigation_source)
            implementation_path = "rust_implementation.cpp"
            implementation_source = ("struct Shape { virtual int area() = 0; };\n"
                "struct Square : Shape { int area() override { return 9; } };\n"
                "int draw(Shape& shape) { return shape.area(); }\n")
            (folder / implementation_path).write_text(implementation_source)
            clangd = shutil.which("clangd")
            if clangd is None:
                raise RuntimeError("The Rust browser implementation witness requires clangd on PATH.")
        if rust_hover:
            hover_path = "inline_hover.cpp"
            hover_source = """struct Box {
  /// The value in cents.
  int value;
  int count;
};
int first(Box box) {
  return box.value
}
int second(Box box) {
  return box.count
}
"""
            (folder / hover_path).write_text(hover_source)
            overlap_path = "rail_overlap.md"
            overlap_source = "Read $a^2$ and $b^2$.\n# Next $c^2$.\n\n```cpp\nint example() { return 0 }\n```\n"
            (folder / overlap_path).write_text(overlap_source)
            clangd = shutil.which("clangd")
            if clangd is None:
                raise RuntimeError("The Rust browser hover witness requires clangd on PATH.")
            command = [clangd, "--background-index=false", "--log=error"]
            (folder / ".hick-lsp.json").write_text(json.dumps({"servers": {"cpp": {"command": command}}}))
        if rust_inline_reading:
            reading_path = "inline_reading.py"
            reading_source = '''class Book:
    priceCents: int = 799
    def checkout(self, amount: int, currency: str) -> str:
        return currency

book = Book()
currency = book.checkout(2, "USD)")
cost: int = "wrong"
''' + "# Keep the final landmark below the first viewport.\n" * 64 + "def tail() -> int:\n    return 7\n"
            (folder / reading_path).write_bytes(reading_source.encode())
        if rust_occurrences:
            occurrence_path = "shadowed.md" if fence_occurrences else "shadowed.py"
            occurrence_source = '''def outer():
    total = 0
    total += 1
    note = "total"  # total
    def inner():
        total = 2
        return total
    return total
'''
            fence_header = 'python exec="true" id="binding"' if runnable_occurrences else "python"
            occurrence_prefix = f"# Notes 🐝\r\n\r\n```{fence_header}\r\n" if fence_occurrences else ""
            if fence_occurrences:
                occurrence_source = occurrence_prefix + occurrence_source + "```\n\n```python\ntotal = 909\n```\n"
            occurrence_saved = occurrence_source.encode()
            if draft_occurrences:
                occurrence_path = "conversation/draft.md"
                (folder / occurrence_path).parent.mkdir(exist_ok=True)
                occurrence_saved = b"Saved document stays separate.\r\n"
            (folder / occurrence_path).write_bytes(occurrence_saved)
            if generated_occurrences:
                occurrence_producer = (
                    '<hick:doc xmlns:hick="http://www.hickorydocs.com/1.0">\n'
                    f'<hick:file path="{occurrence_path}">\n{occurrence_source}</hick:file>\n'
                    '</hick:doc>\n'
                ).encode()
                (folder / "producer.md").write_bytes(occurrence_producer)
            if comparison_occurrences:
                def git(*args):
                    return subprocess.check_output(["git", "-C", str(folder),
                        "-c", "user.name=Fixture", "-c", "user.email=fixture@example.test",
                        "-c", "commit.gpgsign=false", *args], text=True, timeout=10)
                git("init", "-q")
                target_path = folder / occurrence_path
                target_path.write_bytes(occurrence_source.replace("total = 0", "total = 81").encode())
                git("add", "--", occurrence_path)
                git("commit", "-qm", "Base source")
                base = git("rev-parse", "HEAD").strip()
                comparison_target = occurrence_source.replace("total = 0", "total = 83")
                target_path.write_bytes(comparison_target.encode())
                git("add", "--", occurrence_path)
                git("commit", "-qm", "Target source")
                comparison = {"base": base, "target": git("rev-parse", "HEAD").strip(),
                              "source": comparison_target}
                target_path.write_bytes(occurrence_source.encode())
        if rust_code_model:
            (folder / "model-target.ts").write_text("export const model = 42;\n")
            (folder / "rust-model.md").write_text('''Code model workspace source

<hick:diagram renderer="code-model">
function codeModelQuery() {
  return {language: "typescript", query: "{ sourceIndex { files { path } } }"};
}
function buildDiagram({sourceIndex}) {
  const files = sourceIndex.files.filter(file => file.path === "model-target.ts");
  return {topology: {nodes: files.map(file => ({id: "model", label: "TypeScript module", href: file.path + "#L1"})), edges: []}};
}
</hick:diagram>
''')
        if rust_room:
            (folder / "rust-room.md").write_bytes(ROOM_SOURCE.encode())
            (folder / "rust-oversized-room.md").write_bytes(OVERSIZED_ROOM_SOURCE.encode())
        if rust_source:
            (folder / "rust-startup.md").write_bytes("".join(f"Startup row {line:03d} café 😀\r\n" for line in range(300)).encode())
            (folder / "rust-standalone.md").write_bytes(RUST_STANDALONE_MARKDOWN.encode())
            (folder / "rust-notes.txt").write_bytes(b"a" * 900_000 + "🐝tail\r\n".encode())
            (folder / "rust-find.txt").write_bytes(b"a" * 65_530 + "🐝Marker".encode() + b"b" * 834_470 + "🐝marker\r\n".encode())
            (folder / "rust-regex.txt").write_bytes("name=12\r\nname=34\n😀 keep\r\n".encode())
            (folder / "rust-dense-find.txt").write_bytes(("dense fixture 🐝\r\n" + "x🐝" * 350_000 + "\r\nending 🧪\r\n").encode())
            for name in ("rust-peer-a.txt", "rust-peer-b.txt", "rust-peer-c.txt"):
                (folder / name).write_bytes("Peer source\r\nA🐝B tail\r\n".encode())
        (folder / "element-authoring.md").write_bytes(b"# Before\r\n\r\nPlain prose.\r\n")
        if "--workspace-welcome-only" in sys.argv:
            nested = folder / "src" / "nested"
            nested.mkdir(parents=True)
            (nested / "readme.txt").write_text("nested folder")
        (folder / "enter.py").write_text("class C:\n    def f():")
        (folder / "words.txt").write_text("THIS_IS_ONE_WORD HTTPServer42 café😀")
        (folder / "search.txt").write_text("😀 name=12\nname=34\n")
        (folder / "fold.txt").write_text("function main() {\n  first()\n  second()\n}\n")
        (folder / "source.md").write_text('<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n# A literate document\n\n**bold** and *italic*\n</h:doc>\n')
        (folder / "table.md").write_text('<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\nBefore\n\n| A | B |\n| --- | ---: |\n| café 😀 | 120 |\n\nAfter\n</h:doc>\n')
        (folder / "stock.csv").write_text('Product,Stock\nPen,30\n')
        (folder / "empty.csv").write_text("")
        (folder / "spreadsheet.csv").write_text("1,2,3\n4,5,6\n7,8,9\n")
        (folder / "caret.csv").write_text("Label,Count\nabcdefghijk,1\nx,2\nabcdefghijklm,3\n")
        (folder / "renamea.py").write_text("value = 42\n")
        (folder / "renameb.py").write_text("from renamea import value\nprint(value)\n")
        if "--workspace-changes-only" in sys.argv:
            (folder / "renamec.py").write_text("from renamea import value as kept\nprint(kept)\n")
        (folder / "symbols.py").write_text("class Widget:\n    def render(self):\n        return 1\n")
        (folder / "background.py").write_text('def background():\n    amount: int = "wrong"\n    return amount\n')
        (folder / "problem.py").write_text('amount: int = "wrong"\n')
        (folder / "navigation.py").write_text("from semantic_target import value\nprint(value)\n\ndef calculate(amount):\n    return adjust(amount)\n\ndef adjust(amount):\n    return amount + 1\n\ncalculate(value)\n")
        (folder / "semantic_target.py").write_text("prefix = 0; value = 42\n")
        if "--call-hierarchy-only" in sys.argv:
            subprocess.run(["git", "init", "-q", str(folder)], check=True, timeout=10)
            for path, source in CALL_HIERARCHY_SOURCE.items():
                (folder / path).write_text(source)
        if "--managed-formatting-only" in sys.argv:
            managed_formatting_fixture(folder)
        installed_provider = os.environ.get("HICKORY_SIMPLE_TEST_PYTHON_PROVIDER")
        if (patch_provider_source or rust_occurrences or rust_inline_reading or rust_navigation or any(flag in sys.argv for flag in ("--semantic-origin-only", "--call-hierarchy-only"))
                or "--workspace-changes-only" in sys.argv and installed_provider):
            provider = Path(os.environ["HICKORY_SIMPLE_TEST_PYTHON_PROVIDER"]).resolve(strict=True)
            if not provider.is_file():
                raise RuntimeError("The installed basedpyright language server script must be a file.")
            servers = {"python": {"command": ["node", str(provider), "--stdio"]}}
            if rust_navigation:
                servers["cpp"] = {"command": [clangd, "--background-index=false", "--fallback-style=LLVM", "--log=error"]}
            (folder / ".hick-lsp.json").write_text(json.dumps({"servers": servers}))
        elif "--semantic-navigation-only" in sys.argv or "--problems-only" in sys.argv or "--workspace-changes-only" in sys.argv or "--workspace-analysis-only" in sys.argv or "--search-everywhere-only" in sys.argv:
            subprocess.run([str(ROOT / "target/debug/hick"), "lsp", "install", "python", "--root", str(folder)], check=True, timeout=180)
        (folder / "cache.py").write_text("counter = 1\nprint(counter)\n")
        (folder / "debug.py").write_text("value = 1\nvalue += 1\nprint(value)\n")
        if "--delayed-capabilities-only" in sys.argv or "--early-source-only" in sys.argv:
            nested = folder / "nested"; nested.mkdir()
            (nested / "README #é.md").write_text('<hick:doc xmlns:hick="http://www.hickorydocs.com/1.0">\n' + "\n".join(
                f"# Section {i}" if i % 9 == 0 else f"Readable paragraph {i}" for i in range(160)) + "\n</hick:doc>\n")
            (nested / "peer.txt").write_text("Other text in the containing folder\n")
            (nested / "test_delay.py").write_text("def test_before():\n    assert True\n")
            (nested / "producer.md").write_text('<hick:doc xmlns:hick="http://www.hickorydocs.com/1.0">\n<hick:file path="generated.txt">Generated text\n</hick:file>\n</hick:doc>\n')
            (nested / "generated.txt").write_text("Generated text\n")
            (nested / "delay.csv").write_text("Product,Count\n" + "".join(f"product-{i},{i}\n" for i in range(100)))
        if "--debug-threads-only" in sys.argv:
            virtualenv=Path(os.environ.get("HICKORY_THREAD_TEST_VENV",str(ROOT/"target/thread-debug-env"))).resolve()
            if not (virtualenv/"bin/python").exists():raise RuntimeError("Prepare the explicit debugpy test virtualenv first: "+str(virtualenv))
            (folder/".venv").symlink_to(virtualenv,target_is_directory=True)
            debug_path="%2F λ?#.py" if "--debug-literal" in sys.argv else "thread_debug.py"
            (folder/".hick-launch.json").write_text(json.dumps({"version":1,"profiles":[{"id":"thread-test","name":"Thread test","program":debug_path,"default":True}]}))
            (folder/debug_path).write_text("import threading\nimport time\nready = threading.Event()\nfinish = threading.Event()\ndef worker():\n    worker_value = 'worker'\n    ready.set()\n    while not finish.is_set():\n        worker_value = 'worker'\nthread = threading.Thread(target=worker, name='Hickory worker')\nthread.start()\nready.wait()\nmain_value = 'main'\npause_marker = 1\nfinish.set()\nthread.join()\n")
        if {"--model-diagram-only", "--workbook-only", "--workbook-apple-only"}.intersection(sys.argv):
            demo = folder / "workbook-demo"
            demo.mkdir()
            for name in ("project.md", "workbook.md", "orders.py", "prepare.py", "test_orders.py", "architecture.md"):
                shutil.copyfile(ROOT / "examples/simple-ui" / name, demo / name)
            shutil.copytree(ROOT / "examples/simple-ui/shop", demo / "shop")
        if {"--workbook-only", "--workbook-apple-only"}.intersection(sys.argv):
            venv = Path(os.environ.get("HICKORY_THREAD_TEST_VENV", str(ROOT / "target/thread-debug-env"))).resolve()
            if not (venv / "bin/python").exists():
                raise RuntimeError("Prepare the explicit debugpy test virtualenv first: " + str(venv))
        if "--recorded-patch-only" in sys.argv:
            construction = '<hick:doc xmlns:hick="http://www.hickorydocs.com/1.0">\n'
            (folder / "project.md").write_text(construction + '<hick:project sources="author.md"/>\n</hick:doc>\n')
            (folder / "author.md").write_text(construction + '<hick:file path="generated.py">\nvalue = 1\n</hick:file>\n</hick:doc>\n')
            (folder / "generated.py").write_text("value = 1\n")
            (folder / "review.txt").write_text("saved note\n")
            (folder / "sessions").mkdir()
            (folder / "sessions/recorded-patch.md").write_text('''<hick:session xmlns:hick="http://www.hickorydocs.com/1.0" start="2026-11-13T10:00:00Z" doc=".hick-workspace-agent">
<hick:user id="u1" turn="recorded-patch" provider="codex-subscription" model="test">Review this construction.

```diff
--- a/author.md
+++ b/author.md
@@ -3 +3 @@
-value = 1
+value = 41
```
</hick:user>
<hick:assistant>Review this note.

\x60\x60\x60patch
--- a/review.txt
+++ b/review.txt
@@ -1 +1 @@
-saved note
+assistant draft
\x60\x60\x60
</hick:assistant>
<hick:context kind="acp-turn-status">{"turn":"recorded-patch","status":"ok"}</hick:context>
</hick:session>
''')
        if {"--conversation-tabs-only", "--conversation-history-only"}.intersection(sys.argv):
            (folder / "sessions").mkdir()
            for name, number, amount in [("First", 1, 10), ("Second", 2, 25)]:
                (folder / f"sessions/{number}.md").write_text(
                    '<hick:session xmlns:hick="http://www.hickorydocs.com/1.0" start="2026-11-13T10:00:00Z" doc=".hick-workspace-agent">\n'
                    + f'<hick:user id="u{number}" turn="conversation-{number}" provider="codex-subscription" model="test">{name} conversation</hick:user>\n'
                    + f'<hick:context kind="python-runtime">{{"backend":"python","turn":"conversation-{number}","context":null,"prior_turns":[]}}</hick:context>\n'
                    + f'<hick:assistant>{name} answer</hick:assistant>\n'
                    + f'<hick:usage turn="conversation-{number}" input="{amount}" output="0" cache-read="0" cache-write="0"/>\n'
                    + f'<hick:context kind="acp-turn-status">{{"turn":"conversation-{number}","status":"ok"}}</hick:context>\n'
                    + '</hick:session>\n')
        if "--conversation-history-only" in sys.argv:
            first = folder / "sessions/1.md"
            second = folder / "sessions/2.md"
            # The second conversation is a legacy record with only the start time.
            # The fork is newer than the follow-up prompt, but older than its answer.
            second.write_text(second.read_text().replace("2026-11-13T10:00:00Z", "2026-11-13T05:03:00-05:00"))
            tail = (
                '<hick:user id="u3" turn="conversation-3" parent="conversation-1" at="2026-11-13T10:02:00Z">First follow-up</hick:user>\n'
                '<hick:assistant at="2026-11-13T10:05:00.125Z">Follow-up answer</hick:assistant>\n'
            )
            first.write_text(first.read_text().replace('</hick:session>', tail + '</hick:session>'))
            (folder / "sessions/branch.md").write_text(
                '<hick:session xmlns:hick="http://www.hickorydocs.com/1.0" start="2026-11-13T10:01:00Z" doc=".hick-workspace-agent">\n'
                '<hick:user id="u4" turn="conversation-4" parent="conversation-1" at="2026-11-13T10:04:00Z">Independent branch</hick:user>\n'
                '<hick:assistant>Branch answer</hick:assistant>\n'
                '</hick:session>\n'
            )
        if "--agent-only" in sys.argv:
            (folder / "sessions").mkdir()
            (folder / "sessions/agent.md").write_text("""<hick:session xmlns:hick="http://www.hickorydocs.com/1.0" start="2026-11-13T10:00:00Z" doc=".hick-workspace-agent">
<hick:user id="u1" turn="agent-history" provider="codex-subscription" model="test"># Previous question</hick:user>
<hick:context kind="python-runtime">{"backend":"python","turn":"agent-history","context":null,"prior_turns":[]}</hick:context>
<hick:assistant># Previous answer</hick:assistant>
<hick:context kind="acp-turn-status">{"turn":"agent-history","status":"ok"}</hick:context>
</hick:session>
""")
        environment = {**os.environ, "HICKORY_STATE_DIR": str(Path(temporary) / "state")}
        if rust_code_model:
            environment["PATH"] = str(ROOT / "code-models/typescript") + os.pathsep + environment["PATH"]
        if {"--workbook-only", "--workbook-apple-only"}.intersection(sys.argv):
            environment["PATH"] = str(venv / "bin") + os.pathsep + environment["PATH"]
        if "--draft-fence-debug-only" in sys.argv:
            environment["PATH"] = str(ROOT / "target/thread-debug-env/bin") + os.pathsep + environment["PATH"]
        if "--recorded-fence-debug-only" in sys.argv:
            (folder / "sessions").mkdir()
            (folder / "sessions/agent.md").write_text('''<hick:session xmlns:hick="http://www.hickorydocs.com/1.0" start="2026-11-18T10:00:00Z" doc=".hick-workspace-agent">
<hick:user id="u1" turn="recorded-fence-host" provider="codex-subscription" model="test">Question before code.

```python
value = 41
print(value + 1)
```

```python
raise RuntimeError('wrong user fence')
```
</hick:user>
<hick:assistant>Recorded answer.

~~~python
value = 52
print(value + 1)
~~~

~~~python
raise RuntimeError('wrong assistant fence')
~~~
</hick:assistant>
<hick:context kind="acp-turn-status">{"turn":"recorded-fence-host","status":"ok"}</hick:context>
</hick:session>
''')
            environment["PATH"] = str(ROOT / "target/thread-debug-env/bin") + os.pathsep + environment["PATH"]
        if "--uv-packages-only" in sys.argv:
            environment.update(UV_OFFLINE="1", UV_PYTHON_DOWNLOADS="never")
        if "--go-packages-only" in sys.argv:
            environment.update(
                GOPROXY=(folder.parent / "go-proxy").as_uri(), GOMODCACHE=str(folder.parent / "go-cache"),
                GOTOOLCHAIN="local", GOWORK="off", GOSUMDB="off", GONOPROXY="none", GOFLAGS="",
            )
        try:
            with socket.socket() as reservation:
                reservation.bind(("127.0.0.1", 0)); ui_port = reservation.getsockname()[1]
            ui_origin = f"http://127.0.0.1:{ui_port}"
            engine = start([os.environ.get("HICKORY_SIMPLE_TEST_ENGINE", str(ROOT / "target/debug/examples/engine_client")), str(folder), "window", ui_origin], env=environment); processes.append(engine)
            backend = origin(engine)
            if android_inline_reading:
                launcher = ROOT / "target/simple-android-gradle"
                launcher.parent.mkdir(exist_ok=True)
                if not launcher.is_file():
                    subprocess.run(["rustc", "--edition=2021", "scripts/simple-android-gradle.rs",
                                    "-o", str(launcher)], cwd=ROOT, check=True)
                suite = "com.hickorydocs.simple.LanguageConnectionConcurrencyTest"
                command = [str(launcher), ":app:testDebugUnitTest",
                           "--tests", f"{suite}.installedPythonProviderReturnsHintsAndLandmarksForTheLiveAndroidDraft",
                           "--tests", f"{suite}.inlayRepliesAreBoundToTheCurrentSourceAndVisibleRows",
                           "--tests", f"{suite}.minimapLandmarksRejectAnOlderSourceReply",
                           "--tests", f"{suite}.diagnosticMarksKeepOnlyPositionsProvenForTheCurrentDraft",
                           "--tests", f"{suite}.symbolDocumentationUsesItsRequestedPositionAndRejectsAnOlderCaretReply"]
                for name, property_name in [("HICKORY_ANDROID_INLAY_BUILD_DIR", "editorBuildDir"),
                                            ("HICKORY_ANDROID_INLAY_JNI_DIR", "editorJniDir")]:
                    if value := environment.get(name):
                        command.append(f"-P{property_name}={value}")
                if "--offline" in sys.argv:
                    command.append("--offline")
                subprocess.run(command, cwd=ROOT, env={**environment, "HICKORY_ANDROID_INLAY_ORIGIN": backend},
                               check=True, timeout=420)
                assert (folder / reading_path).read_bytes() == reading_source.encode()
                sys.exit(0)
            if mac_generated_occurrences or mac_inline_reading:
                env = {**environment, "HICKORY_MAC_GENERATED_ENGINE": backend}
                if mac_inline_reading:
                    env["HICKORY_MAC_INLINE_SOURCE"] = reading_source
                    test = "MacCaretCompletionTests/testMountedInlineHints"
                else:
                    env["HICKORY_MAC_GENERATED_SOURCE"] = occurrence_source
                    test = "MacCaretCompletionTests/testMountedGeneratedOccurrences"
                if bundle := env.get("HICKORY_MAC_GENERATED_TEST_BUNDLE"):
                    command = ["xcrun", "xctest", "-XCTest", "HickorySimpleTests." + test, bundle]
                elif env.get("HICKORY_RUST_EDITOR") == "1":
                    command = ["just", "_apple-simple-swift", "test", "--filter", test]
                else:
                    env["HICKORY_RUST_EDITOR"] = "0"
                    command = ["swift", "test", "--package-path", "apps/apple-simple",
                               "--scratch-path", "target/apple-simple-appkit-spm", "--filter", test]
                subprocess.run(command, cwd=ROOT, env=env, check=True, timeout=420)
                if mac_inline_reading:
                    assert (folder / reading_path).read_bytes() == reading_source.encode()
                else:
                    assert (folder / occurrence_path).read_bytes() == occurrence_saved
                    assert (folder / "producer.md").read_bytes() == occurrence_producer
                sys.exit(0)
            if "--workbook-apple-only" in sys.argv:
                subprocess.run(["swift", "test", "--package-path", "apps/apple-simple", "--scratch-path",
                    "target/apple-simple-spm", "--filter", "ParityTests/testLiveWorkbookContextAndFenceDebug"],
                    cwd=ROOT, env={**environment, "HICKORY_WORKBOOK_TEST_ORIGIN": backend, "HICKORY_WORKBOOK_TEST_ROOT": str(folder)}, check=True)
                sys.exit(0)
            vite_cli = ["node", "node_modules/vite/bin/vite.js"]
            # The Simple Vite config also serves the main entry at / and
            # supplies the Rust editor archive used by the occurrence replay.
            vite_config = (["--config", "vite.config.ts", "--mode", "test"]
                           if root_entry and (not rust_occurrences or draft_occurrences) and "--rust-patch-editor" not in sys.argv else ["--config", "vite.simple.config.ts"])
            vite_env = {**environment, "HICKORY_API_ORIGIN": backend}
            serve = []
            if rust_room:
                vite_env["HICKORY_SIMPLE_RUST_ROOM"] = "1"
            if rust_built or rust_room:
                web = Path(temporary) / "web"
                output = ["--outDir", str(web)]
                built = subprocess.run(vite_cli + ["build"] + vite_config + output, cwd=ROOT / "apps/web",
                                       env=vite_env, capture_output=True, text=True)
                if built.returncode:
                    raise RuntimeError(built.stdout + built.stderr)
                serve = ["preview"] + output
            vite = start(vite_cli + serve + vite_config + ["--host", "127.0.0.1", "--port", str(ui_port), "--strictPort"],
                         cwd=ROOT / "apps/web", env=vite_env); processes.append(vite)
            driver = BrowserDriver(origin(vite) + ("/" if root_entry else "/simple.html"), navigate=not rust_source and not rust_room and not rust_code_model and not rust_opening and not rust_inline_viewport and not rust_occurrences and not rust_inline_reading and not rust_hover and not rust_navigation and not rust_everyday and not rust_grouped and not editor_commands and not any(
                flag in sys.argv for flag in ["--delayed-capabilities-only", "--early-source-only", "--workspace-welcome-only", "--mobile-navigation-only"]))
            if rust_room:
                rust_workspace_room_acceptance(driver, folder)
                print("Browser: verified Rust equation and table previews, room collaboration, oversized editing, and guarded save limits")
            elif editor_commands:
                receipt = driver.act("editor-commands", url=driver.url, path=command_path, source=command_source,
                                     literatePath=command_literate_path, literateSource=command_literate_source,
                                     refusals=comment_refusals, rust=not root_entry)
                assert (folder / command_path).read_bytes() == receipt["saved"].encode()
                assert (folder / command_literate_path).read_bytes() == command_literate_source.encode()
                for path, source, _ in comment_refusals:
                    assert (folder / path).read_bytes() == source.encode()

                print(json.dumps(receipt))
            elif agent_selection:
                receipt = driver.act("agent-selection")
                assert receipt["staleRefused"]
                assert not (folder / "conversation").exists()
                print(json.dumps(receipt, ensure_ascii=False))
            elif rust_grouped:
                receipt = driver.act("rust-grouped-editing", url=driver.url, path=grouped_path, source=grouped_source)
                expected = grouped_source.replace("pq🙂xy\r\ns\r\nuvwx", "pqY🙂xy\r\nsY\r\nuvwYx").replace("alpha, alpha", "xZ, x")
                eventually((folder / grouped_path).read_bytes, expected.encode())
                print(json.dumps(receipt))
            elif rust_everyday:
                receipt = driver.act("rust-everyday", url=driver.url, sources=everyday_sources)
                assert (folder / "rust_edit.cpp").read_bytes() == receipt["savedCpp"].encode()
                for path in ("rust_edit.py", "rust_edit_fences.md", "rust_edit_nested.md"):
                    assert (folder / path).read_bytes() == everyday_sources[path].encode()
                print(json.dumps(receipt))
            elif rust_navigation:
                receipt = driver.act("rust-navigation", url=driver.url, path=navigation_path, source=navigation_source,
                                     target="semantic_target.py", implementationPath=implementation_path,
                                     implementationSource=implementation_source)
                assert (folder / implementation_path).read_bytes() == implementation_source.encode()
                assert (folder / navigation_path).read_bytes() == navigation_source.encode()
                assert (folder / "semantic_target.py").read_bytes() == b"prefix = 0; value = 42\n"
                print(json.dumps(receipt))
            elif rust_hover:
                receipt = driver.act("rust-hover", url=driver.url, path=hover_path, source=hover_source,
                                     overlapPath=overlap_path, overlapSource=overlap_source)
                assert (folder / hover_path).read_bytes() == hover_source.encode()
                assert (folder / overlap_path).read_bytes() == overlap_source.encode()
                print(json.dumps(receipt))
            elif rust_inline_reading:
                receipt = driver.act("rust-inline-reading", url=driver.url, path=reading_path, source=reading_source,
                                     badOffset=reading_source.index('"wrong"'), landmarks="0,2,72", shifted="1,3,73")
                assert (folder / reading_path).read_bytes() == reading_source.encode()
                print(json.dumps({key: value for key, value in receipt.items() if key != "source"}))
            elif rust_occurrences:
                utf16 = len(occurrence_prefix.encode("utf-16-le")) // 2
                def authored_marks(rows):
                    return [[start + utf16, end + utf16, kind] for start, end, kind in rows]
                outer = authored_marks([[17, 22, "write"], [31, 36, "write"], [137, 142, "read"]])
                inner = authored_marks([[95, 100, "write"], [120, 125, "read"]])
                receipt = driver.act("rust-occurrences", url=driver.url, path=occurrence_path, source=occurrence_source,
                                     outerLine=1 + occurrence_prefix.count("\n"), outer=outer, inner=inner,
                                     readOnly=generated_occurrences, stock=stock_occurrences, draft=draft_occurrences,
                                     revealDraftCode=draft_runnable_occurrences,
                                     comparison=comparison if comparison_occurrences else None)
                assert (folder / occurrence_path).read_bytes() == occurrence_saved
                if fence_occurrences:
                    assert not (folder / "shadowed.py").exists()
                if generated_occurrences:
                    assert (folder / "producer.md").read_bytes() == occurrence_producer
                source_kind = "generated" if generated_occurrences else "plain"
                if fence_occurrences:
                    source_kind = "runnable fence" if runnable_occurrences else "fence"
                    if draft_occurrences:
                        source_kind = "Agent draft " + source_kind
                elif comparison_occurrences:
                    assert git("rev-parse", "HEAD").strip() == comparison["target"]
                    assert git("diff", "--cached", "--name-only") == ""
                    source_kind = "working source with Git comparison"
                print(json.dumps({"entry": driver.url, "path": occurrence_path, "provider": "basedpyright",
                                  "sourceKind": source_kind,
                                  "editor": "CodeMirror" if stock_occurrences else "Rust",
                                  "outer": outer, "inner": inner,
                                  "staleReplyRefused": True, "savedBytesPreserved": True,
                                  **(receipt or {})}))
            elif rust_opening:
                driver.act("rust-opening-markdown", url=driver.url, path=opening_path)
                print("Browser: opening table and equation appeared early, stale results were refused, and the current table upgraded in place")
            elif rust_inline_viewport:
                artifacts = os.environ.get("HICKORY_SIMPLE_RICH_ARTIFACTS")
                if artifacts:
                    artifacts = str(Path(artifacts).resolve())
                    Path(artifacts).mkdir(parents=True)
                result = driver.act("rust-inline-viewport", url=driver.url, path=inline_path, artifacts=artifacts)
                eventually((folder / inline_path).read_bytes, inline_source)
                if artifacts:
                    (Path(artifacts) / "result.json").write_text(json.dumps(result, indent=2) + "\n")
                print("Browser: wrapped formula previews stayed lazy; pointer editing, backwards resize selection, Undo and exact disk save passed")
            elif rust_code_model:
                driver.act("rust-code-model-preview", url=driver.url, path="rust-model.md")
                print("Browser: verified Rust code-model diagram loading, obsolete result rejection, source reveal and workspace links")
            elif rust_source:
                rust_workspace_source_acceptance(driver, folder, built=rust_built)
                print("Browser: verified bounded Find, three source replacements for 350,000 touching matches, guarded saves, and cancellable regex search")
            elif "--mobile-navigation-only" in sys.argv:
                driver.act("mobile-navigation", url=driver.url, paths=mobile_paths)
                assert (folder / "notes.txt").read_bytes() == b"before"
                print("Browser: mobile drawer, fixed pins, desktop opt-in and draft retention passed")
            elif "--workspace-welcome-only" in sys.argv:
                welcome_acceptance(driver)
                print("Browser: direct workspace opening, explicit server address, directory browsing and cancellation passed")
            elif package_fixture is not None:
                package_acceptance(driver, folder, package_fixture)
                print(f"Browser: {package_fixture[0]['manifest']} package review, guarded save, stale restore refusal, Terminal and saved inventory passed")
            elif "--new-window-only" in sys.argv:
                exclusive_new_window_acceptance(driver, folder)
                print("Browser: New Window and connection loss share folder choices, reopening preserves the draft, and duplicate windows are refused")
            elif "--early-source-only" in sys.argv:
                early_source_acceptance(driver, folder)
                print("Browser: readable first-open source survives delayed and failed ownership; guarded editing attaches to the same editor")
            elif "--delayed-capabilities-only" in sys.argv:
                delayed_capabilities_acceptance(driver, folder)
                print("Browser: requested file and containing tree, slow and failed capabilities, retained source, selection, scroll, Undo, drafts and generated-file protection passed")
            elif "--recorded-patch-only" in sys.argv:
                recorded_patch_acceptance(driver, folder)
                print("Browser: recorded user and assistant patches reached guarded review, draft Apply and Undo")
            elif "--conversation-history-only" in sys.argv:
                conversation_history_organization_acceptance(driver, folder)
                print("Browser: favorite-first message recency, archive and restore, independent branches, unchanged session files and pane status placement")
            elif "--conversation-tabs-only" in sys.argv:
                conversation_tabs_acceptance(driver, folder)
                print("Browser: independent conversation tabs, retained multiline drafts, message-bound branches, pane usage and immutable history passed")
            elif "--agent-draft-enter-only" in sys.argv:
                driver.act("agent")
                receipt = driver.act("agent-draft-enter")
                assert receipt["sends"] == 1 and "\nif True:\n    \n" in receipt["source"], receipt
                print(json.dumps(receipt))
            elif "--command-conversation-only" in sys.argv:
                driver.act("agent-command-cards")
                print("Browser: inline command approval, live output, exit status and retained disclosure passed")
            elif "--agent-only" in sys.argv:
                agent_acceptance(driver, folder)
                print("Browser: literate history, read-only messages, retained draft, subscription controls and Python-only HTTP request passed")
            elif "--draft-fence-debug-only" in sys.argv:
                driver.act("agent")
                draft_fence_debug_acceptance(driver, folder, backend)
                print("Browser: unsent draft Run, breakpoint, Step and edit retirement passed")
            elif "--recorded-fence-debug-only" in sys.argv:
                recorded_fence_debug_acceptance(driver, folder, backend)
                print("Browser: selected Run and real debugpy breakpoints, Step, Watch and Continue passed on both recorded message sides")
            elif "--terminal-only" in sys.argv:
                terminal_acceptance(driver)
                print("Browser: direct PTY input, cursor editing, raw/alternate screen, resize, pane reattachment, interrupt, EOF and native renderer protocol passed")
            elif "--table-focus-controls-only" in sys.argv:
                table_focus_controls_acceptance(driver, folder, backend)
                print("Browser and native spreadsheet bundle: focused controls, stationary grid, and inline row gutter passed")
            elif "--table-dataflow-only" in sys.argv:
                table_dataflow_acceptance(driver, folder, backend)
                print("Browser and native bundle: named formulas, explicit Python inputs, published read-only tables and receipt refresh passed")
            elif "--spreadsheet-only" in sys.argv:
                spreadsheet_acceptance(driver, folder, backend)
                print("Browser and native bundle: range selection, structure, formula range picking, real Python evaluation and height controls passed")
            elif "--embedded-only" in sys.argv:
                embedded_acceptance(driver, folder)
                print("Browser: compact diagram, gutter source round trip, graph/Mermaid file links and stationary-pointer scrolling passed")
            elif "--element-authoring-only" in sys.argv:
                element_authoring_acceptance(driver, folder)
                print("Browser: source previews, gutter edits, two Undo steps, editor geometry and unchanged disk bytes passed")
            elif patch_provider_source:
                path = "patch.md"
                original = (folder / path).read_bytes()
                receipt = driver.act("patch-editing", path=path, rust="--rust-patch-editor" in sys.argv,
                                     url=driver.url, providerSource=patch_provider_source)
                assert receipt["constructed"] == patch_provider_source.replace("price = book", "price = book.priceCents")
                assert (folder / path).read_bytes() == original
                assert not (folder / "x.py").exists()
                print(json.dumps({"entry": driver.url, **receipt}, ensure_ascii=False))
            elif "--patch-editing-only" in sys.argv:
                patch_editing_acceptance(driver, folder, rust="--rust-patch-editor" in sys.argv)
            elif "--inline-features-only" in sys.argv:
                inline_features_acceptance(driver, folder)
                print("Browser: real inline diagram, fenced syntax colors, heading fold and editable project patch passed")
            elif "--smart-enter-only" in sys.argv:
                smart_enter_acceptance(driver, folder)
                print("Browser: live Enter modes, real saved indentation, stationary settings and undo passed")
            elif "--editor-navigation-only" in sys.argv:
                editor_navigation_acceptance(driver, folder)
                print("Browser: independent persisted arrow settings, identifier pieces, Shift reversal and stable editor geometry passed")
            elif "--file-editing-only" in sys.argv:
                file_editing_acceptance(driver, folder)
                print("Browser: File menu, detected Tab alignment, Save All and Save As passed")
            elif "--table-only" in sys.argv:
                table_acceptance(driver, folder)
                print("Browser: inline table grid, real saved Markdown, source reveal and undo passed")
            elif "--workspace-changes-only" in sys.argv:
                workspace_changes_acceptance(driver, folder)
                print("Browser: genuine three-file rename, stale Apply and Undo refusal, retained editor, coordinated Undo/Redo and unchanged saved bytes passed")
            elif "--managed-formatting-only" in sys.argv:
                managed_formatting_acceptance(driver, folder)
                print("Browser: genuine clangd formatting preserved CRLF, the prose draft, editor identity and saved bytes through Apply, Undo and Redo")
            elif "--workspace-search-only" in sys.argv:
                workspace_search_acceptance(driver, folder)
                print("Browser: exhaustive workspace regex search, Unicode columns, stationary geometry, retained editor, stale-source refusal and unchanged disk passed")
            elif "--search-everywhere-only" in sys.argv:
                search_everywhere_acceptance(driver,folder)
                print("Browser: shared menu/action commands, disabled reasons, keyboard entry, real type/member search, source-bound reveal, stale-type retirement, retained editor/draft/geometry and unchanged disk passed")
            elif "--workspace-analysis-only" in sys.argv:
                workspace_analysis_acceptance(driver,folder)
                print("Browser: workspace acquisition, unopened-source diagnostics, unchanged active editor/draft/geometry, floating Edit menu report and unchanged disk passed")
            elif {"--standalone-build-only", "--standalone-rebuild-only", "--standalone-clean-only"}.intersection(sys.argv):
                rebuild = "--standalone-rebuild-only" in sys.argv
                clean = "--standalone-clean-only" in sys.argv
                standalone_build_acceptance(driver, folder, rebuild=rebuild, clean=clean)
                operation = "Clean" if clean else "Rebuild" if rebuild else "Build"
                print(f"Browser: standalone .NET {operation}, configured project reference, compiler caret and dirty-source refusal passed")
            elif "--problems-only" in sys.argv:
                problems_acceptance(driver, folder)
                print("Browser: source-hash-bound provider Problems, precise next-problem navigation, Edit menu access, stationary geometry, retained draft and unchanged disk passed")
            elif "--call-hierarchy-only" in sys.argv:
                call_hierarchy_acceptance(driver, folder)
                print("Browser: real cross-file callers and callees, exact UTF-16 carets, Back, retained draft and renamed-target refusal passed")
            elif "--semantic-origin-only" in sys.argv:
                semantic_navigation_acceptance(driver, folder, held_origin=True)
                print("Browser: genuine definition retired after a same-tab caret move during HTTP, fresh definition and Back preserved exact authored positions and saved bytes")
            elif "--semantic-navigation-only" in sys.argv:
                semantic_navigation_acceptance(driver, folder)
                print("Browser: real symbols/calls, Back/Forward with retained editors, exact columns, stationary geometry and unchanged disk passed")
            elif "--language-cache-only" in sys.argv:
                language_cache_acceptance(driver, folder)
                print("Browser: real Python colors retained across typing and undo; disk unchanged")
            elif "--search-only" in sys.argv:
                search_acceptance(driver, folder)
                print("Browser: regex replacement, exact saved source, stationary search and undo passed")
            elif "--fold-only" in sys.argv:
                folding_acceptance(driver, folder)
                print("Browser: folding, exact saved source, moved folds and undo passed")
            elif "--debug-threads-only" in sys.argv:
                debug_thread_acceptance(driver,folder)
                print("Browser: actual debugpy thread read/selection, selected-frame watches, unchanged editor identity/geometry/source and explicit stop passed")
            elif "--model-diagram-only" in sys.argv:
                model_diagram_acceptance(driver, folder)
                print("Browser: repository diagram source, automatic saved dependency update and file navigation passed")
            elif "--workbook-only" in sys.argv:
                workbook_acceptance(driver, folder)
                print("Browser workbook: deliberate link, context and fence breakpoints, stdout and stderr passed")
            elif "--debug-only" in sys.argv:
                debug_acceptance(driver)
                print("Browser: inline DAP pause, moved session, step values and stop passed")
            elif "--markdown-only" in sys.argv:
                markdown_acceptance(driver)
                print("Browser: Markdown headings, bold and italic passed")
            else:
                markdown_acceptance(driver)
                element_authoring_acceptance(driver, folder)
                acceptance(driver, folder)
                spreadsheet_acceptance(driver, folder, backend)
                table_dataflow_acceptance(driver, folder, backend)
                print("Browser: real saves, conflict refusal, retained undo/drafts, shared spreadsheet and table dataflow passed")
        finally:
            if driver: driver.close()
            for process in reversed(processes): stop(process)
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="scripts/test-simple-browser.py"><ui:paste select="#simple-0799b7d31b-0"/></ui:file>

</ui:doc>
