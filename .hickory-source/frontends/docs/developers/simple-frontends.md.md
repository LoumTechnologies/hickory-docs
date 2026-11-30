<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Run the Simple frontends

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

The Simple frontends use the same workspace API. The launcher starts a workspace host for browser and native development.

<ui:copy id="simple-72e004e1b0-0">
# Run the Simple frontends

For maintainers iterating on the same small editor on Apple, Android, KDE/Linux, Windows and the web.

From the repository root, choose one:

```sh
just simple-dev browser
just simple-dev apple
just simple-dev ios
just simple-dev android
just simple-dev linux
just simple-dev windows
just simple-dev all
```

`all` opens all four frontends together on macOS, using the same workspace. A macOS Accessibility helper tries to arrange the browser, Mac app and simulator/emulator windows in a 2×2 grid on the first display. Set `HICKORY_COMPARISON_SCREEN=1` for the second display, and so on. The terminal running `just` needs Accessibility authorization in System Settings > Privacy & Security > Accessibility. Without it, the helper reports that layout was skipped and the frontends remain open. No permissions are changed automatically. It arranges each unique matching window once; close duplicate comparison windows when selection is ambiguous. Emulator minimum sizes and aspect ratios can prevent an exact fit. Native SDKs, simulator runtime and an Android device/AVD must already be installed. If a platform supervisor exits, the runner stops the other sessions. Build/update failures stay visible and retry on the next commit; the other frontends remain available.

The browser hot-reloads saved React source. Every target also rebuilds and relaunches when this worktree’s commit changes, including commits and amends during startup. Native saves alone do not trigger a full reload. Rebuilds use current working files, including uncommitted edits. Keep `simple-dev` running; no separate watch command is needed.

For iOS and Android, the runner selects the simulator/device once, retains its UDID/serial, and keeps that device alive between revisions. It stops the old app session, rebuilds the launcher/engine and native UI, updates the existing installation, and relaunches with the new backend address. Android uses `adb install -r`; iOS uses `simctl install` on the same bundle identity. App data remains in place: no uninstall, app-data clear, simulator erase or emulator wipe is performed. A failed build or installation stays visible and waits for the next commit; a disconnected selected device never redirects the update onto another device. In-memory UI state can reset when the process restarts; persist edits/settings before expecting them to survive.

This repeated mobile-update behavior is an explicit project exception authorized by the maintainer to `implement-just-interface`’s default prohibition on automatically repeating phone updates. Standalone installs, phone-update commands, releases and deployments remain one-shot.

Each command starts a local workspace backend and opens the chosen frontend with its address already configured. Keep the command running while comparing; Ctrl-C stops the frontend session and disconnects the backend. Browser windows and previously running simulator windows remain open, but their development server/session stops. The original frontend is untouched.

The default workspace is the feature showcase at `.dev/simple-ui/code-review`, shared across these commands. First launch prepares it from `examples/simple-ui`, generates its outputs and records the sample cell. Later launches reuse the folder without overwriting saved edits. See [the sample walkthrough](../../examples/simple-ui/README.md) for the feature tour and optional services. Set `HICKORY_PROJECT_DIR=/absolute/path` to compare using another folder. Concurrent frontends can attach to the same workspace engine; each gets its own callback port. This is a host-backed comparison setup, not an embedded mobile Rust engine or a cloud requirement.

Android requires Android Studio’s initial project sync, an installed SDK, and a connected authorized device or an AVD created in Device Manager. The runner builds, installs and opens the debug app, and forwards its backend port over ADB. One connected device is selected automatically; set `ANDROID_SERIAL` when several are attached. With none attached, the runner boots the sole AVD, or the one named by `HICKORY_ANDROID_AVD`. It removes its forwarding and stops the test app on exit; an emulator it started is stopped too. It leaves existing emulators and the shared ADB server running.

iOS launches a simulated device, not a physical phone. Xcode 27 opens Device Hub; older Xcode versions open Simulator. Select the running target in Device Hub if needed; the SDK update commands always use its pinned UDID. It prefers a booted iPhone/iPad and otherwise boots an available one. Set `HICKORY_IOS_DEVICE` to a simulator name or UDID to choose an iPad or another target. If multiple simulators are already booted, selection is required. The runner builds, installs and opens the app, and terminates its session on Ctrl-C. Only a simulator started by the runner is shut down.

Native launches use the backend on the host: iOS simulator loopback and Android ADB reverse. A physical iPhone requires a separately reachable backend and manual connection; this recipe does not expose the loopback server on the network. A new launch of the same mobile app may replace a previous comparison session, so save edits before relaunching.

The macOS recipe builds a locally signed `Hickory Simple.app` under `target/simple-apple-launch/`, then executes its bundled binary as an owned process so commit restarts and Ctrl-C can reliably stop the native app. It opens a workspace window without waiting for a backend request. The app watches the development launcher’s lifetime, so Ctrl-C still stops this test app.

`just simple-dev apple` and `just simple-build apple` build and link the Rust
editor by default. The development launch selects it for text files of at least
8 MiB and Markdown files of at least 200,000 bytes. It keeps that choice for the
open buffer. Set
`HICKORY_RUST_EDITOR=1` to exercise Rust across workspace files or use
`HICKORY_RUST_EDITOR=0` for the AppKit comparison. Live rooms additionally
require `HICKORY_EDITOR_COLLABORATION=1` at build time and `HICKORY_RUST_ROOM=1`
at launch. The macOS bundle built by `just build-desktop-app` also includes
the Rust editor and uses the same file-size selection.

For the iOS source editor preview, install the Rust simulator target for your
Mac (`aarch64-apple-ios-sim` on Apple silicon or `x86_64-apple-ios` on Intel)
and run `HICKORY_RUST_EDITOR=1 just simple-dev ios`. Text files of at least
8 MiB and Markdown files of at least 200,000 bytes open in the bounded Rust editor. Gutter, minimap,
selection, Undo and the workspace draft use authored source positions.
Markdown headings and inline styles attach to the visible source window
after parsing. Inline equations render in the text flow and reveal their
literal source when selected or double-tapped. Display-equation previews
and editable grids for tables that fit the window sit below their authored
source. The standard iOS editor supplies contextual source transformations.

Add `HICKORY_EDITOR_COLLABORATION=1 HICKORY_RUST_ROOM=1` to that command to
join live rooms for eligible saved Markdown documents. The workspace keeps
its saved preview until admission and confirms disk bytes before clearing a
live draft.

The Apple build requires full Xcode. `simple-dev` honors `DEVELOPER_DIR` and otherwise finds Xcode under `/Applications` if command-line tools are selected. For standalone build/test recipes, set `DEVELOPER_DIR` to your installed Xcode's `Contents/Developer` directory when needed. `xcodegen` generates the iOS project. Run `just simple-build ios` for the simulator build.

For an ARM64 iPhone or iPad build, run `rustup target add aarch64-apple-ios` and then `just simple-build ios-device`. This builds the bounded Rust editor into the unsigned app at `target/apple-simple-derived/Build/Products/Debug-iphoneos/HickorySimpleMobile.app`. Set `HICKORY_EDITOR_COLLABORATION=1` when building to include Yrs. With the default Cargo target directory, the generated `apps/apple-simple/HickorySimple.xcodeproj` can find the device archive when you configure signing in Xcode. To run on a physical device, configure your development team and connect the app to a workspace server the device can reach.

On macOS, `just local-install` builds and installs **Hickory Simple.app**.
Choose **Open Directory…** on the welcome screen, or run
`hick open /absolute/path` with the CLI installed separately. The bundle
starts its own loopback workspace host for the selected folder or file.

On macOS, Linux and Windows, **Connect to a Workspace Server…** opens the
address form from the same welcome screen. KDE and Windows load the Simple
Browser editor served at that address. The browser also opens that hosted
editor when you connect from a disconnected Simple page. iOS and Android
offer the server action and open the workspace using their native editors.

## Run on Windows

Use Git Bash with the Windows MSVC Rust toolchain, .NET 10 SDK, Node.js and
Microsoft Edge WebView2 Evergreen Runtime. Python 3 is also needed to prepare
the showcase for `just simple-dev windows`.

```sh
just simple-build windows
target/simple-windows/app/HickorySimple.exe 'C:/work/project.md'
just simple-test windows
```

The build stages the WinForms executable, its .NET runtime, the workspace host
and Simple Browser assets in `target/simple-windows/app`. Run the executable
without a path for the welcome screen. A file opens in its containing folder.
To open a file below a workspace root, pass the root and `--file relative/path`.
Use `--port` with a different loopback port for a separate running workspace.
The default port is 38174. Reuse it for editor session recovery, or pass
`--port 0` for a temporary session.

WinForms owns the application windows and uses WebView2 for the shared editor.
**File → New Window** opens a disconnected welcome window. Choose a different
local folder or workspace server there. Closing the editor window detaches its
local workspace host.

## Run on KDE/Linux

Install a C++17 compiler, CMake, Qt 6.8 or newer with WebEngine Widgets, KDE
Frameworks 6 CoreAddons and XmlGui, and the repo's Rust and Node toolchains.
On Debian 13, the development packages are `build-essential`, `cmake`,
`qt6-webengine-dev`, `libkf6coreaddons-dev` and `libkf6xmlgui-dev`.

```sh
just simple-build linux
target/simple-linux/app/bin/hickory-simple /path/to/project.md
just simple-test linux
```

Pass a folder to show its files, a file to open it with its containing folder,
or no argument for the welcome screen. For a file below a workspace root,
pass the root and `--file relative/path`. The CMake install tree includes a
Plasma launcher. Install it for your account with
`cmake --install target/simple-linux/cmake --prefix "$HOME/.local"`.
The app uses system Qt/KDE libraries and its bundled editor assets and
workspace host. It needs no Node server at runtime.

The KDE window embeds the same workspace as Simple Browser. File editing,
language providers, debugger, test/coverage, Git, recovery, terminal and agent
workflows go through the same frontend and engine. The host binds only
`127.0.0.1:38174`. Use **File → New Window** to choose a different workspace. A second editor
window cannot attach to an engine whose workspace is already open. Use
`--port` to run a different workspace concurrently from the command line. Local editor settings
and recovery are scoped to the loopback origin. Reuse that port when reopening
the same session. Port 0 assigns a temporary origin and profile.

The Linux development launch uses the same example workspace and commit
supervisor. Builds and relaunches are triggered by commits, and keep the
persistent Qt profile. The focused Linux test exercises the installed KDE
window against an isolated real engine. Run it from a graphical desktop, or
under `xvfb-run -a` as a regular user for a virtual X11 display.

Subscription inference still requires a macOS workspace host. To use it from
Linux, start the compiled workspace host on your own Mac and forward its
loopback port over SSH. Keep the remote command's stdin open for the session.

```sh
ssh -L 38174:127.0.0.1:38174 mac-host \
  /path/to/simple_dev --linux-host /path/to/workspace /path/to/dist-simple 38174
target/simple-linux/app/bin/hickory-simple --connect 38174
```

On the Mac, build the host with
`cargo build --locked -p hickory-cli --example simple_dev` and build
`apps/web/dist-simple` with `just simple-build browser`. In remote mode, files,
terminal programs, language services and inference run on the Mac.

## Verify native commit reloads

Choose an already running target explicitly, then run one of these focused tests:

```sh
HICKORY_IOS_DEVICE=<booted-simulator-UDID> just simple-reload-test ios
ANDROID_HOME=<installed-sdk> ANDROID_SERIAL=<connected-serial> just simple-reload-test android
```

The iOS test needs `xcrun` to resolve full Xcode; set `DEVELOPER_DIR` when command-line tools are selected. These tests perform real builds, in-place updates and relaunches after a first commit and amend in a temporary Git repository. They check changed app process IDs and a private data sentinel, plus stable Android device boot identity. They never commit or switch revisions in this checkout, uninstall the app, or reset the device. They remove only their sentinel and stop their app/backend session; the explicitly selected device remains running. These device tests are manual acceptance gates, excluded from unattended CI because they require SDKs and selected running targets. Focused command-construction, target-pinning and process-lifetime witnesses run through the Rust example’s tests.

## Tune editor behavior

On Apple, choose **Edit → Editor settings**. In the browser, open **Edit**. On
Android, open the editor's **⌁ Language tools** menu and use **Editor settings**.
Set **Ctrl + Left/Right** and **Alt/Option + Left/Right** independently:

- **Platform default** retains the host's existing shortcut.
- **Whole identifier** treats `THIS_IS_ONE_WORD` as one name.
- **Word pieces** separates `THIS`, `IS`, `ONE`, `WORD`, camelCase, acronym endings
  and number runs such as `HTTPServer42`.

Hold Shift to select with the same boundaries. Settings persist on that device or
browser and apply to already-open document editors. Terminal, agent, table-cell
and path inputs keep their own native shortcuts. Custom movement follows logical
source order; use Platform default for native linguistic and visual bidi movement.
macOS may reserve Ctrl+Left/Right for switching Spaces; configure that OS shortcut
if you want the editor to receive it.

**Enter indentation** has three choices, shared across all simple UIs:

- **Smart (language rules)** is the default: indent after a Python `def …:` or an
  opening brace, retain expression continuations, and dedent after a completed
  Python `return`, `raise`, `pass`, `break` or `continue`. Keyword blocks, markup
  tags and layout languages have their own rules. Enter between `{}` creates a
  body line and an aligned closing brace, with the caret on the body line.
- **Match current line** copies only the leading whitespace before the caret.
- **None** inserts a newline without adding indentation.

Settings persist locally and apply immediately to open editors. Named code fences
and Hickory file bodies use their code language; ordinary Markdown prose keeps its
prefix. The registry also covers JavaScript/TypeScript, C/C++, C#, Java, Go, Rust,
Kotlin, Swift, PHP, Dart, Ruby, Lua, shell, PowerShell, SQL, HTML/XML, YAML, TOML,
Scala, Haskell, F#, Visual Basic and related brace-based languages. Recognized
comments and strings do not trigger block indentation. This is a bounded local
heuristic, not a full parser: raw literals, heredocs, preprocessor branches and JSX
tag syntax can need manual correction. Unknown contexts and prefixes beyond
65,536 UTF-16 units (or a line beyond 4,096) carry indentation. These limits keep
Enter independent of the engine and avoid a whole-file parse on the UI thread.

All modes preserve LF/CRLF and native undo. They do not strip trailing whitespace,
insert missing braces/quotes or format on save. Backspace retreats through leading
space indentation. Tab and Shift-Tab infer a unit from an initial sample of up to
200 lines and 16,384 characters.

Run the focused real-keyboard flow with
`python3 scripts/test-simple-browser.py --smart-enter-only`. The shared
`apps/simple-contract/enter-cases.json` fixture checks source and caret outcomes on
all three implementations; native physical-keyboard and IME behavior still needs
device acceptance.

Run only the navigation acceptance flow with
`python3 scripts/test-simple-browser.py --editor-navigation-only`. It exercises
visible settings, real arrow keys, Shift reversal, reload persistence and stable
editor geometry against an isolated engine. Native physical-key and IME behavior
still requires device acceptance; helper tests and compilation do not prove it.

## Find and replace

Choose **Edit → Find and replace**, or press Cmd-F on Apple and Ctrl-F elsewhere. The floating panel offers next/previous, case sensitivity, regex search and replace-one/all without moving the document. Native Replace first selects the next match when the selection is not already a match; click it again to replace. Regex replacements accept `$1` for a capture, `$&` for the whole match and `$$` for a dollar sign. Replace-all is one undo step. Read-only documents support searching.

Native matching runs in the background, ignores zero-width matches, and asks you to narrow searches above 10,000 matches rather than replacing a partial result set. Regex syntax beyond the common subset follows the platform engine. Search state follows the document across pane moves.

## Fold code

Open the right-hand `⋯` menu beside an indented block's header and choose **Fold** or **Unfold**. Apple and Android also offer **Unfold all** in that menu. Browser editors support CodeMirror's fold shortcuts (Ctrl-Shift-[ / Ctrl-Shift-], or Command-Option-[ / Command-Option-] on Mac). Folds are local display state and do not change saved source. Native edits unfold regions; an edit touching hidden text reveals it first, so repeat the edit after inspecting it. Folding works on read-only files too.

Local folding recognizes indentation, with a tab counting as four columns. Browser language services may supply additional syntax-aware regions. Unindented native blocks do not yet have syntax-aware folding.

## Shared first slice

All three provide a file tree, UTF-8 text documents, source editing for literate documents, guarded saves, a workspace agent conversation, a terminal, tab closing, recursive right/below splits, resizing, tab dragging and a **Move tab to next group** alternative. To split by dragging, drop a tab near the left, right, top or bottom edge of pane content. The shaded half shows where the new pane will appear. The outer twenty percent triggers splitting; left/right own corners. The new pane gets the existing tab and focus. An empty source group closes automatically, and its sibling fills the freed space. Closing a group’s last tab does the same. If all tabs close, one reusable empty root remains. The explicit Split command can create a temporary empty destination. A center drop adds the dragged tab to the existing group and activates it without splitting that area.

To reorder, drag a tab onto the tab it should precede. Drop onto unused strip space to append. The same gesture inserts tabs at a chosen position in another pane. The insertion mark overlays the target edge without moving content.

Use the File and View/Panes menus; no permanent feature toolbar is added. Generated outputs are read-only until source-mapped editing is connected. Save refuses conflicts and retains local edits. Dirty tabs refuse to close. Workspace lifetime retains document buffers and unsent agent messages when tabs move or hide.

The terminal connects the bundled xterm emulator to a real backend PTY. Type or paste directly into its screen; cursor keys, Ctrl+C and Ctrl+D go to the program. ANSI colors and full-screen terminal modes are supported. Resizing sends measured cell dimensions. Moving or hiding the pane retains its process; reattachment receives retained output. Connection failures are shown without retrying uncertain input. Run `python3 scripts/test-simple-browser.py --terminal-only` for the focused real-engine browser witness. Native WebKit and Android terminal acceptance still requires their platform toolchains.

The agent pane uses the Hickory Python backend and its restricted Monty interpreter. Each prompt and reply is a read-only literate document; the draft uses the same literate editor, with Send beneath it. Provider changes and pane moves retain the draft, selection and undo. The pane offers ChatGPT, Claude Code and Grok subscriptions, a model ID (blank uses the provider default), and effort for ChatGPT/Claude. Grok manages effort and leaves that control at Default. Provider rejection retains the draft and never retries or falls back to an API account.

Sign in on the workspace server with `codex login`, `claude auth login` or `grok login`. The native CLI owns credentials; Hickory requests inference with native tools disabled and runs generated Python only through Monty. The current subscription process sandbox requires a macOS workspace server; browser, Apple, Android and KDE/Linux clients may connect remotely. `just simple-dev apple` uses `uv` to install the locked worker and gives it to both the startup workspace and folders opened from the app. For other development launches, install the worker with `uv sync --project apps/agent --locked --no-editable` before launching Simple. Set `HICKORY_AGENT_PYTHON` to use a particular virtual-environment interpreter. Packaged workspace hosts look for a bundled runtime and also accept that setting. Native permission-review surfaces and token streaming remain outside this pane's scope. No provider is required to edit files.

Run the focused real-engine pane witness with `python3 scripts/test-simple-browser.py --agent-only` after building the `engine_client` example. It loads a real retained session, checks read-only history, changes subscription/model/effort, observes the exact Python-backend HTTP request and verifies that a refused request preserves the draft and editor through a pane move. Its deliberately invalid Claude model prevents live inference or billing. `target/simple-agent.png` captures the resulting pane.

The browser attaches the existing workspace LSP bridge after opening text: semantic colors, completion (Ctrl-Space), hover, signature help and inlay hints are available when a language server supports them. Definition navigation supports authored files across the workspace. The Edit menu offers Go to definition, Find usages, Go to type definition and Find implementations; a floating result list leaves editor dimensions unchanged. Native Language tools offers the same queries. Provider support determines the answers; a newly started provider may need another query after indexing. Source, selection and connection snapshots reject obsolete results. Locations retain their line and UTF-16 column, and unsupported URI targets remain visible without opening external files. Cross-file target buffers must be saved before applying provider coordinates. Rename and code actions remain outside this slice. The browser uses its existing diagnostic decoration path; the native tools below treat unversioned diagnostic messages conservatively.

Apple and Android attach the real backend LSP channel after text opens. **Edit → Language tools** (Ctrl-Space) opens completions, diagnostics, hover, signature help and inlay information. Each optional request has independent failure handling. Results require the same source/selection/connection snapshot. Unversioned diagnostics are messages without clickable ranges. Completions use native undo; snippets and additional edits remain unsupported.

For Python in a fresh comparison workspace, install the real server once:

```sh
target/debug/hick lsp install python --root .dev/simple-ui/code-review
```

Use your selected workspace path when `HICKORY_PROJECT_DIR` differs. The installer requests managed Python 3.12; system Python 3.9 cannot install current basedpyright. The server lives under that workspace's ignored `.hick-cache/servers/`. Missing servers leave text readable and report an unavailable/empty-result state, with Retry in the completion popover.

Native multi-selection commands include Find → Select all matches, column selection and add-cursor above/below, with a 256-selection limit. Apple ordinary typing and Android physical-keyboard typing broadcast atomically; Android touch input uses Apply to selections. Starting IME composition clears secondary selections.

Rich editing stays inline. Browser mounts the established table, equation and output widgets in the existing editor. Native Markdown and CSV tables use source-backed grids, including standalone CSV files. Arrow keys commit and move to adjacent cells. Edit source text reveals one table; Edit tables as grids restores it. Equations use a function icon beside their source line. Contextual Apply operations are source guarded and undoable. Local KaTeX resources are prepared by `python3 scripts/prepare-simple-resources.py` from the locked web dependency; missing resources leave equation source readable. On Apple, **Edit → Editor settings → Inline formatting limit** defaults to **Unlimited**. Select a smaller limit to skip styling on large documents. Android caps optional styling at 200,000 UTF-16 units. Recorded outputs are displayed only after verifying the render response's document and source hash; viewing them never reruns code.

All targets have a fixed-width minimap beside the editor. Click/tap to navigate; browser and Apple also support dragging. Browser keyboard users can focus the minimap and use Home/End; native minimaps expose accessibility adjustment. Browser and Android indicate the visible region. Apple currently shows document density without a viewport marker.

Full native WYSIWYG, backend capability menus, provenance, additional file operations, layout persistence and crash recovery are not included yet. This is an iteration baseline, not full parity with the old frontend. Native spellcheck, input methods and platform keyboard behavior may differ. No speed or memory superiority has been established by this scaffold.

## File commands and indentation, 2026-11-10

The File menus expose Open File, Open Directory, New Tab, New Window, Save, Save As, Save All and Refresh. On macOS, KDE and Windows, Open Directory uses the OS folder picker when the desktop host is bundled. In a browser or mobile client, it browses the connected server's folders. Use **Up one folder** to return to **Workspace root**, then choose **Open this folder** to display it in Files. New Tab retains an unnamed draft. Save As creates an unused destination, preserves edits on failure, and keeps edits typed during a save. Save All requests paths for unnamed drafts. Refresh leaves existing editor buffers intact.

Tab detects two-space, four-space and literal-tab indentation without waiting for language services, advances partial indentation to the next stop, and indents selected lines. Native Return retains leading indentation. Literal tabs display at four-column stops. Native debugger operations have pictograms; ellipsis opens the line's floating action menu.

Focused TypeScript/menu/save checks and the Apple and Android indentation witnesses pass. Android source compiled with the cached Kotlin/Compose compiler; this is not an APK build. The real-browser witness is `python3 scripts/test-simple-browser.py --file-editing-only`; this host aborts Chromium during macOS Mach-port registration before rendering. Native device gestures, visual layout, IME behavior and multiwindow acceptance remain unverified.

## Empty pane cleanup, 2026-11-07

Closing a group’s last tab or moving it elsewhere removes that group and its split branch; surviving siblings keep their identities and proportions. Collapse runs after the complete operation, preserving same-group reorders. Retired native nodes are removed from the index, and focus falls back to a surviving group after close. Pending file opens choose a live destination if their original pane disappeared.

The focused checks pass 33 shared layout scenarios in TypeScript, Swift and Kotlin, including nested collapse, sole-tab docking, center merging and closing/reopening the last root. All 65 focused browser witnesses pass, including center merge reducing the pane count while preserving the editor, unsaved text, selection and undo. The native Mac walkthrough observed sole-tab edge docking without an empty source, closing the last document expanding Files, reopening after collapse, and a center merge to one group with visible text and undo restoring an unsaved edit to its saved baseline. No document was saved. This is manual Mac acceptance; iOS and Android gestures remain device acceptance work.

The earlier snapshots below describe behavior before automatic empty-pane cleanup.

## Native Apple verification after the reported UI failure, 2026-11-07

A native Mac walkthrough observed real right, left, top and bottom tab drops over the embedded editor. The Mac tracker now uses window-local drag/up events, not a container-of-buttons SwiftUI drag or a system pasteboard session. A follow-up walkthrough moved a right-hand tab into the center of the left pane: both documents became tabs in that existing group, the source group stayed empty, and no split was added. Dragging the joined tab before its neighbor also reordered the strip. The same walkthrough observed basedpyright returning 29 semantic spans in `debugging.md`, completed `quan` to `quantity`, and undid/redid the completion back to the saved buffer baseline without saving a document file. These are manual computer-use observations, not unattended UI tests.

The native-channel XCTest witness uses `HICKORY_NATIVE_LSP_ORIGIN` to connect to a real backend with the Python server installed. It checks semantic tokens and completion after changing plain Python source, and tokens/completion through Markdown projection. The focused real-clangd backend witness enters through document processing to ensure resync does not close a surviving plain file. Other platform gestures still need device acceptance.

The final center-drop checks passed 61 focused browser witnesses, 13 Swift witnesses (including both real Python language-channel cases), and 29 shared layout scenarios in Kotlin. Apple source type-checked for the iOS simulator, complete Android source compiled with Kotlin/Compose, and TypeScript checking and the browser bundle passed. Earlier verification snapshots below record their scope at that stage.

## Edge docking verification, 2026-11-07

All 27 shared layout scenarios and fifteen edge-coordinate cases passed in TypeScript, Swift and Kotlin. They check all four directions, resulting split axes and tab order, nested splits, empty groups and invalid payload/target/ID refusals. All 58 focused browser witnesses passed, including edge drops in all four directions while retaining the same editor, unsaved text, selection and undo. TypeScript checking and the browser bundle passed.

Ten Swift witnesses passed, Apple source type-checked for the iOS simulator, and complete Android source compiled with the installed Kotlin/Compose compiler. The real-backend browser driver now has all four edge-drop gestures, but this host still aborts Chromium during macOS bootstrap registration before the UI runs. Native provider delivery, gestures, hover geometry and layout remain device acceptance work; neither model parity nor synthetic DOM events prove them.

## Tab reordering verification, 2026-11-07

All eleven shared layout scenarios passed in TypeScript, Swift and Kotlin. They cover forward/backward ordering, append, cross-pane insertion, self-drops, stale anchors and foreign tab identities. All 23 focused browser witnesses passed, including workspace drag/drop events that verify insertion rather than parent-strip append, unchanged editor identity, retained unsaved text and working undo. TypeScript checking and the browser bundle passed.

The ten Swift witnesses passed, the shared Apple source type-checked for iOS simulator, and the complete Android source compiled with the installed Kotlin/Compose compiler. The real browser acceptance driver now drags tabs in both directions, but Chromium still aborts during macOS bootstrap registration before the UI runs. Native drag gestures and insertion-marker layout remain device acceptance work; compiled source and synthetic DOM events do not prove gesture equivalence. APK packaging remains subject to the Maven dependency limitation below.

## Language UI verification, 2026-11-07

TypeScript checking, the browser bundle and fifteen focused frontend witnesses passed, including delayed JSON-RPC semantic coloring and completion attachment after typing without losing selection or undo. Ten Swift witnesses passed, including UTF-16 keyword ranges and the large-file cutoff; the shared Apple source also type-checked for an iOS simulator. These are not native device UI acceptance receipts.

The real-backend browser suite includes minimap navigation, but this host still aborts Chromium at macOS bootstrap registration before the UI runs. Android APK compilation remains blocked before source compilation by Maven DNS failure for Kotlin build tools 2.2.10. The complete Android source compiled separately with the installed Kotlin/Compose compiler and cached AndroidX dependencies. This does not produce an APK. Native gestures, input methods, completion undo and visual layout still require device acceptance.

## Earlier baseline verification

Browser TypeScript checking, eleven focused browser witnesses, the production bundle, seven Swift witnesses, simulator-target Swift type checking and four shared Kotlin pane scenarios passed. A native-browser walkthrough confirmed a real plain save and undo after moving a split tab. Real PTY Unicode input, output and resize also passed.

The launch runner’s three target-selection and process-cleanup tests passed. The browser launch recipe served its HTML entry and real workspace API; Ctrl-C closed both ports. Native recipe attempts reached macOS app/emulator startup, but this execution host reported GUI bootstrap/notification service failures; device UI behavior remains unverified. Strict Clippy for the launcher was blocked by existing warnings in the CLI library.

The complete automated browser acceptance suite could not launch Chromium because this host refused macOS bootstrap registration. `xcodebuild` also aborted in the host before compilation. The complete Android source compiled with Studio’s bundled Kotlin and Compose compiler against the installed platform 37.0 and cached AndroidX dependencies. Gradle 9.3.1 is downloaded and the scoped commands find it in Studio’s cache. APK assembly remains unverified because shell DNS failures blocked remaining Maven dependencies, including Kotlin build tools 2.2.10. Run the platform builds after those tools are ready; model tests are not substitutes for them.

## Navigate between symbols

Use the browser Edit menu, the Apple Edit menu or native Language tools for Go to definition, Find usages, Go to type definition and Find implementations. Choose an authored workspace location in the floating results. Source and cursor changes retire old results. Missing provider support leaves editing available; retry an empty answer after startup indexing. Save a dirty destination before applying a cross-file provider position. Workspace buffers retain their language sessions when their tabs hide.

Run `python3 scripts/test-simple-browser.py --semantic-navigation-only` for the isolated real-Python definition/usages flow. It checks exact destination columns, usages after tab switching, unchanged editor geometry and unchanged disk bytes. It installs its provider into the disposable workspace. Native snapshot/path witnesses do not establish pointer, popover or live provider behavior on a device.

## Try a real language server

Use [the TypeScript playground](../../examples/simple-lsp/README.md) for local server setup and concrete completion, hover, semantic-color and diagnostic probes in the browser.

## Focused checks

- `cargo test --locked -p hickory-cli --example simple_dev`: launch-target selection and real subprocess cleanup.
- `just simple-test browser`: TypeScript checking, focused layout/save tests and the small production build.
- `just simple-test apple`: Swift model and save-protocol witnesses.
- `just simple-test android`: Gradle unit tests, followed by debug APK compilation.
- `just native-debug-smoke apple` or `android`: exactly four actual engine/debugpy/native-controller flows, including threads/nested values, literal paths and paused-source move/Undo. Prepares the locked engine and pinned target-local debugpy/Gradle dependencies automatically; requires installed Rust/C compiler, Python 3.10+, and full Xcode or Android SDK/JDK. It preserves `simple-test` scope and does not certify device input or accessibility. See [preparation and evidence](../../.hickory-source/frontends/scripts/test-native-debug.py.md).
- `just simple-build ios`: unsigned simulator build of the shared Apple source.
- `just simple-build ios-device`: unsigned ARM64 iOS build with the Rust editor.
- `python3 scripts/test-simple-browser.py`: real browser flows against an isolated real backend. Requires the built `engine_client` example, Node dependencies and an installed Playwright Chromium.

The JSON pane scenarios in `apps/simple-contract/layout-cases.json` are executed by all three languages. They establish command-model parity, not device gesture equivalence. Native IME, accessibility, drag/drop and editor-state preservation still need platform UI acceptance. The Android SDK/Gradle build and iOS simulator build must pass before claiming those targets run successfully.

Build output stays in `target/`, `apps/web/dist-simple/` and ignored Android build directories. No stable release or installed old frontend is replaced. Broad regression checks remain a maintainer action; use `just checks-status` to inspect asynchronous post-commit checks.

All simple frontends use the existing DAP transport for plain files and Hickory file blocks. Choose the right-side Debug icon, then use the controls beside the paused line. Breakpoints, inline values, stack selection, watches and inline expression evaluation share the main debugger implementation. Save edits before launching. The session survives switching or moving tabs. Drag the right gutter divider to add icon columns. Icons can wrap below their source line until the next populated action row; ⋯ holds only the remaining icons. Debug at a file declaration uses that file directly, then offers its launch profiles. Click a code line number to toggle a pending breakpoint; DAP verifies or refuses the stop. Prose has no debugger actions. One active native session belongs to the workspace and survives tab switching. A paused line shows live values beside the rail; evaluate expressions and manage watches inside its popover. Locals belong to the stopped top frame; selecting a caller clears those locals while watches evaluate in the selected frame. Unsupported targets and missing adapters report setup details without blocking editing. Breakpoint dots distinguish pending, bound and refused stops.

Run the focused live witness with `python3 scripts/test-simple-browser.py --debug-only`; it needs a working Chromium host and Python debugger. On this host Chromium aborts during macOS Mach-port registration, and installing debugpy failed at PyPI DNS resolution. Live adapter and native UI acceptance remain unverified.

Focused native checks:

- `swift test --package-path apps/apple-simple --scratch-path target/apple-simple-spm --filter NativeDebugTests`
- `target/simple-android-gradle :app:testDebugUnitTest --tests com.hickorydocs.simple.NativeDebugTest` after the existing Gradle wrapper helper is built and dependencies are available.

Set `HICKORY_NATIVE_DEBUG_ORIGIN` to a reachable engine serving a `debug.py` fixture containing `value = 1`, `value += 1`, and `print(value)` on separate lines, with the Python adapter installed, to run the opt-in native transport witnesses. They use each actual native client through profile resolution, the binary debug channel, breakpoint pause, step, watch evaluation and stop, and assert the source buffer remains unchanged. Without that variable the live cases explicitly skip; controller fixtures still run.

Six browser witnesses, three Swift controller witnesses and one Kotlin controller witness passed for this extension. macOS built; the shared Apple source type-checked for iOS simulator; Android source and focused tests compiled with the cached Kotlin/Compose compiler. The Gradle compile attempt was blocked while resolving OkHttp from Maven by DNS failure; the cached compiler check is not an APK build. These checks do not prove native pointer geometry, IME, accessibility or device behavior.
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="docs/developers/simple-frontends.md"><ui:paste select="#simple-72e004e1b0-0"/></ui:file>

</ui:doc>
