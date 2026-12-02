<handoff:doc xmlns:handoff="http://www.hickorydocs.com/1.0">
# Transfer the remaining shared-editor goal to the Mac

For the maintainer and the next Mac session. Keep the original goal and its
scoped evidence intact while making the first native-host actions executable.
Publish the current Markdown runbook at the repository root and the retained
Linux checkpoints in the developer handoff folder. Keep new per-run details in
the history entry and focused evidence; update the runbook for changed host
actions or completion evidence, preserving the original objective.

<handoff:entry path="SHARED_EDITOR_MAC_GOAL.md">
# Finish shared editor verification on the Mac

For the maintainer or Codex session taking over from the Linux computer.
The maintainer requested this handoff after the locally runnable checks.
Use the latest pushed `master` containing `7187304ec` (the latest implementation
checkpoint before this handoff reorganization) and this document's commit.
The original baseline `569b57d4` exists in the Linux checkout. Transfer all editor
commits, not just this file. Detailed Linux receipts and rejected experiments
are retained in the [Linux history](docs/developers/handoffs/shared-editor-linux-history.md).

## Goal to give the Mac session

Continue the Hickory Docs shared Rust editor from `569b57d4`. Finish and verify
it as an embeddable component for Qt/KDE, GTK, SwiftUI on macOS and iOS,
Jetpack Compose, WinForms, and React. Retain the scoped Linux/browser/Android
runtime evidence already recorded. Use this Mac to run the pending native
Apple checks, fix gaps in the maintained source, and arrange genuine Windows
runtime checks where a Windows desktop is available.

Compare each embedded editor with its stock control using repeatable input,
screenshots and observable state. Cover navigation, directed selection,
pointer/hover, clipboard, Undo/Redo, scrolling, IME, accessibility and rendering;
record intentional differences. Benchmark the actual Blazor demo, its 128-copy
version, many-line input and one oversized Unicode line for open, seek, typing,
scroll, resize and memory. Verify readable/interactive source while parsing and
rich features load. Preserve bytes, selection and reading position through
Typst-style balanced prose and syntax-aware code wrapping. Exercise tables,
inline content and actual equations, adjacent edits and source mapping. Keep
Yrs optional; use two running editors to check concurrent edits, peer cursors,
actor-local Undo and convergence after disconnect/reconnect.

Use focused checks and configured Git hooks. Maintain `.hickory-source/`
owning entries and regenerate outputs; commit them together. Leave broad
regressions and all post-commit status monitoring to the maintainer. Keep the
full goal open until each required platform and behavior has native evidence.
A Mac build or headless managed model does not establish Windows behavior.

## Prepare the transferred checkout

Read `AGENTS.md`, `project.md`, and
[the literate workflow](docs/developers/literate-workflow.md). Use the
`audience-first-literate-docs` skill for maintained changes. Preserve unrelated
work: the Linux checkout had an untracked `apps/desktop/src-tauri/` directory.

```sh
git cat-file -t 569b57d4
git merge-base --is-ancestor 7187304ec HEAD
git log -1 --oneline
git status --short
just literate-bootstrap
git config --get core.hooksPath
git config --get hickory.projectEntry
git config --get hickory.projectVerifier
just literate-sync
```

Hooks must resolve to `.githooks`, the entry must be `project.md`, the verifier
must exist and be executable, and both hook scripts must be executable. Recheck
before committing. After a pull/switch, run synchronization before source edits.
If synchronization refuses, inspect `behavior.py edits` and reconcile actual
captured differences. Preserve the journal and capture history.

The maintained host readings are
[AppKit/UIKit/SwiftUI](.hickory-source/mechanisms/crates/hick-editor/macos-host.md),
[WinForms](.hickory-source/mechanisms/crates/hick-editor/windows-host.md), and
[React](.hickory-source/mechanisms/crates/hick-editor/browser-host.md).
Use `python3 hickory-dogfood/tools/behavior.py locate OUTPUT_PATH` before editing.
Inspect `hickory-dogfood/narrative-map.json` for explanation gaps.

## First native macOS pass

Use a signed-in desktop. Record `sw_vers`, `uname -m`, Xcode/Swift/Rust versions,
the tested Git revision, build features and executable hashes. Use new artifact
directories; a launch or successful build alone is not a passing witness.
The package is at `crates/hick-editor/Package.swift`.

```sh
mkdir -p target/editor-host
CARGO_TARGET_DIR=target/editor-host cargo rustc --release --locked -p hick-editor --features ffi --lib --crate-type staticlib
swift build --package-path crates/hick-editor --scratch-path target/editor-host/swift -c release -Xlinker -L"$PWD/target/editor-host/release"
target/editor-host/swift/release/compare target/editor-host/native
target/editor-host/swift/release/compare target/editor-host/rust --rust
diff -r target/editor-host/native target/editor-host/rust
```

Run the focused entry points below, recording each command, terminal exit,
source/selection state and its actual coverage. The first two capture arguments
are directories; every capture directory must be new.

```sh
target/editor-host/swift/release/compare --verify-words target/editor-host/words
target/editor-host/swift/release/compare --verify-vertical target/editor-host/vertical
target/editor-host/swift/release/compare --verify-pointer-selection target/editor-host/pointer-wrapped wrapped
target/editor-host/swift/release/compare --verify-pointer-selection target/editor-host/pointer-affinity wrapped-affinity
target/editor-host/swift/release/compare --verify-pointer-selection target/editor-host/pointer-shift wrapped-shift
target/editor-host/swift/release/compare --verify-composition-parity target/editor-host/composition-parity
target/editor-host/swift/release/compare --verify-wrapped-composition target/editor-host/wrapped-composition
target/editor-host/swift/release/compare --verify-edits
target/editor-host/swift/release/compare --verify-edit-actions
target/editor-host/swift/release/compare --verify-context-menu
target/editor-host/swift/release/compare --verify-hover-geometry
target/editor-host/swift/release/compare --verify-accessibility
target/editor-host/swift/release/compare --verify-prose-edit
target/editor-host/swift/release/compare --verify-code-context
target/editor-host/swift/release/compare --verify-wrap-cache
target/editor-host/swift/release/compare --verify-wrap-reuse
target/editor-host/swift/release/compare --verify-wrap-scroll-reuse
target/editor-host/swift/release/compare --verify-long-line target/editor-host/long-line
target/editor-host/swift/release/compare --verify-horizontal-metrics target/editor-host/horizontal-metrics
target/editor-host/swift/release/compare --verify-horizontal-tabs target/editor-host/horizontal-tabs
target/editor-host/swift/release/compare --verify-caret target/editor-host/caret
target/editor-host/swift/release/rich-preview target/editor-host/rich
```

Inspect the images. Marked-text API replay is scoped IME evidence; exercise an
actual system input method as well and retain its configuration. Accessibility
interface checks do not prove VoiceOver usability. Check the actual SwiftUI
workspace embedding, permission changes and view lifetime, beyond the standalone
component. The Linux KDE probe found that an otherwise working native overlay
could be entirely absent from the external accessibility tree.

## Complete Apple workload and rich-loading measurements

Existing starting points are:

```sh
target/editor-host/swift/release/compare --measure examples/projects/blazor-todos/README.md 1
target/editor-host/swift/release/compare --measure examples/projects/blazor-todos/README.md 1 --rust
target/editor-host/swift/release/compare --measure examples/projects/blazor-todos/README.md 128 --rust
target/editor-host/swift/release/compare --measure-viewport examples/projects/blazor-todos/README.md 128
target/editor-host/swift/release/compare --measure-viewport examples/projects/blazor-todos/README.md 128 --rust
target/editor-host/swift/release/compare --measure-wrap examples/projects/blazor-todos/README.md 8
target/editor-host/swift/release/compare --measure-wrap-start
target/editor-host/swift/release/compare --measure-wrap-resize
```

Also prepare many-line and oversized Unicode inputs. The Linux benchmark inputs
were 238,105 bytes (actual Blazor), 30,477,440 bytes (128 copies), 16,000,000 bytes
(million CRLF rows), and 15,000,000 bytes (one Unicode line); record the actual
current input hashes and sizes rather than assuming those old sizes still apply.
The existing `--measure FILE COPIES [--rust]` entry accepts supplied text.
Inspect its clocks and extend focused witnesses for any missing scroll, resize,
memory or rich/background-work samples. Retain raw timings, process memory and
source hashes. Input must remain usable while capabilities are pending; stale
replies cannot move selection, remount the native editor or claim a save worked.
Use the viewport-only profile to measure panning and resize from first mount
when a seek or edit stalls the full replay.

## iOS simulator pass

Use full Xcode and a deliberately selected booted simulator. Read the UIKit
witness section in the maintained Apple host page for complete build commands.
On Apple Silicon, its current build is:

```sh
rustup target add aarch64-apple-ios-sim
CARGO_TARGET_DIR=target/editor-ios cargo rustc --release --locked -p hick-editor --features ffi --target aarch64-apple-ios-sim --lib --crate-type staticlib
fixture=$(mktemp -d "$PWD/target/editor-ios-check.XXXXXX")
app="$fixture/HickoryEditorWitness.app"
mkdir -p "$app"
cp crates/hick-editor/examples/ios/Info.plist "$app/Info.plist"
cp examples/projects/blazor-todos/README.md "$app/DotnetDemo.md"
xcrun --sdk iphonesimulator swiftc -target arm64-apple-ios17.0-simulator -sdk "$(xcrun --sdk iphonesimulator --show-sdk-path)" -swift-version 6 -parse-as-library -I crates/hick-editor/include -L target/editor-ios/aarch64-apple-ios-sim/release crates/hick-editor/apple/RustEditor.swift crates/hick-editor/examples/ios/Witness.swift -o "$app/HickoryEditorWitness"
codesign --force --sign - "$app"
xcrun simctl list devices booted
```

For an Intel Mac, choose the corresponding x86_64 simulator Rust/Swift targets.
Set `simulatorDevice` to the chosen simulator UDID, then install and launch:

```sh
xcrun simctl install "$simulatorDevice" "$app"
xcrun simctl launch --terminate-running-process "$simulatorDevice" com.hickorydocs.editor.ioswitness
xcrun simctl get_app_container "$simulatorDevice" com.hickorydocs.editor.ioswitness data
```

Read `Documents/result.txt`, which contains PASS/FAIL verdicts. For each new
launch, remove or archive the prior verdict first and require a newly written
file from that launch; an old PASS is not evidence. Retain simulator screenshots,
logs and process state. Run the default and focused `--wrap-resize`,
`--wrap-window`, `--code-wrap`, `--code-context`, `--code-long-line` and
`--measure-editor` arguments separately. Existing measurement clocks end at
caret geometry and exclude file I/O, rich parsing and hardware presentation;
fill the remaining goal's measurement gaps explicitly. Add stock UITextView,
external accessibility, real keyboard and rich-table/equation comparisons where
the witness does not already prove them.

## Real collaboration, with Yrs remaining optional

Keep the plain profile above as an independent optional-dependency witness.
Build the collaboration profile separately, matching Swift defines and Rust:

```sh
CARGO_TARGET_DIR=target/editor-native-room cargo rustc --release --locked -p hick-editor --features ffi,collaboration --lib --crate-type staticlib
HICKORY_EDITOR_COLLABORATION=1 swift build --package-path crates/hick-editor --scratch-path target/editor-native-room/swift -c release -Xlinker -L"$PWD/target/editor-native-room/release"
target/editor-native-room/swift/release/compare --verify-collaboration target/editor-native-room/capture
```

That packet-exchange fixture alone is not a transport/reconnect receipt. Run
`compare --verify-room ENDPOINT NEW_DIRECTORY [PROXY_ENDPOINT]` against a
throwaway workspace document, then use the browser-peer witness described in
the Apple host reading. Retain two running instances, peer-cursor geometry,
concurrent edits, actor-local Undo/Redo and exact source after disconnect and
reconnect. For iOS, rebuild its simulator archive with `ffi,collaboration`, pass
`-D HICKORY_EDITOR_COLLABORATION` to swiftc, and run `--replicas` and `--room URL`.
The iOS live-room fixture expects `one 😀` and `second line`, each ending in CRLF.
Do not point a fault replay at a real working document.

## Keep Windows pending until it runs on Windows

Use a signed-in Windows desktop, .NET 10 and a matching Rust DLL. See the
maintained Windows host reading for the exact native build. Start with
`Verify.dll --native-parity-only NEW_DIRECTORY`, then focused
`--workspace-source-only`, `--composition-only`, `--markdown-only`,
`--opening-markdown-only README`, `--wrap-only README`, `--code-context-only`,
`--large-paste-only` and `--replicas-only`. Enable WebView2/local KaTeX for its
separate `--katex-only` check. The general `Verify.dll README NEW_DIRECTORY`
profile includes large-file and oversized-line work. Check what each profile
actually measures, add missing operation/memory evidence, and verify real
WinForms workspace integration and live-room recovery. Run
`Verify.exe --room-reconnect ENDPOINT NEW_OUTPUT_DIRECTORY` against a fresh
loopback Hickory room seeded with `one 😀` and `second café`, both ending
in CRLF. The WinForms witness cuts one client's WebSocket while the other
continues, then checks both viewports, exact source and actor-local history
after reconnect. Keep the native receipt separate from the managed model run.

## Retain the scoped evidence and remaining limits

Run the Apple passes above first. Keep Windows pending until the native WinForms
checks run on Windows. Existing Linux, browser and Android receipts establish
their recorded host, revision, features, inputs and actions; they do not complete
the Apple or Windows requirement.

The [focused evidence](.hickory-source/evidence/focused-checks.md) is the scoped
record of successes, failures and limits. The [retained Linux history](docs/developers/handoffs/shared-editor-linux-history.md)
contains every checkpoint and archive reference formerly in this handoff,
including negative controls and rejected experiments. Use it when investigating
a specific behavior or transferring captures. Paths in its commands are relative
to the repository root. Ignored `target/` artifacts stay on the Linux computer
and require separate transfer; source changes and this runbook travel with Git.

Recent GTK work verifies explicit oversized Unicode-space, Han and ASCII-word
fixtures, shared/standalone accessible LINE, exact source/selection/reading,
strict native geometry/pixels, history and cancellation. Its boundaries remain
important: the first-row metric probe has a 4096-scalar cap; ASCII word pieces
have a nominal budget and conservative eligibility; the uniform stock references
are fixture-specific. Other scripts/fonts, giant clusters and untested style,
IME/peer, touch/Wayland or rich-load combinations retain their recorded open
status. Preserve those limits when extending platform coverage.

Keep the full goal above open. For each pending host, fill the original behavior,
workload, rich editing and live collaboration requirements with native evidence.
Build success, source inspection, packet-only replicas and API-only composition
must retain their actual scope. The native Swift flag spellings in this runbook
were checked against current source on Linux; native Apple execution is pending.

## Record each focused host result

For each original requirement, retain its tested revision/features, command and
terminal status, raw state/source, actual screenshot, relevant source/binary
hashes and measurement scope. Fix failures in owning literate entries, then run:

```sh
python3 hickory-dogfood/tools/behavior.py generate
python3 hickory-dogfood/tools/behavior.py check
python3 hickory-dogfood/tools/behavior.py audit
git diff --check
```

Update focused evidence with what ran and what remains. Commit source and outputs
together through installed hooks. Do not watch broad post-commit logs: the
maintainer can use `just checks-status`. Keep the overall shared-editor goal open
until requirement-by-requirement native evidence supports completion.
</handoff:entry>

The retained history keeps old results and archive identities available without
placing thousands of diagnostic lines in the Mac startup procedure. Its links
resolve from the developer handoff folder; its recorded commands still run from
the repository root. This is evidence retention, not new runtime verification.

<handoff:entry path="docs/developers/handoffs/shared-editor-linux-history.md">
# Retained Linux shared-editor history

For maintainers auditing a scoped Linux result or continuing its investigation.
The current Apple/Windows procedure and full cross-platform goal are in
[the Mac handoff](../../../SHARED_EDITOR_MAC_GOAL.md). This record retains every
Linux checkpoint previously embedded there, including failures, obsolete probes,
limits and separate archive-transfer details. Later results supersede only their
explicit scope. Commands and artifact paths in this history use the repository
root as their working directory; match each record's revision and dependencies
before replay. Append runtime checkpoints here and to the focused evidence;
keep the main handoff centered on the next host actions.

## Linux handoff and completion evidence

The authoritative scoped record is
[focused-checks.md](../../../.hickory-source/evidence/focused-checks.md). Earlier failures
remain there; later scoped records supersede only their specific behaviors.
Local ignored `target/` captures are on the Linux computer and do not travel
with Git. Transfer wanted artifacts separately or rerun focused checks; source
pages and passing logs alone are not portable screenshot archives.

Recent verified milestones include Qt/GTK large-file native windows and painted
workloads; real IBus/Anthy composition, wide-row panning and room traffic;
Chromium/Firefox/WebKit native behavior, large-file benchmarks, history/rooms and
wrapped equation source editing; Android frame-committed workloads, rich controls,
accessibility and real LatinIME history/resize; and KDE actual native source,
clipboard/permissions, live rooms, external native accessibility and rich edits.
The later Linux system-clipboard witness uses private forced-X11 displays,
actual key events and independent GTK clipboard owners/readers in all three
engines. It records stock Chromium branch-Redo and GTK WebKit clipboard-history
anomalies, Firefox's read-only Cut-to-Copy behavior, and WebKit's trailing-line
selection-paint difference while requiring exact Hickory source history. Verify
Safari/system clipboard behavior on the Mac separately.

An independent Linux AT-SPI client also reached stock and embedded GTK text,
selected/deleted a range and inserted Unicode while independent source snapshots
retained exact Hickory CRLF. This covers a small mounted text flow; whole-source
accessible navigation, notification order and screen-reader usability remain
open. The receipt identifies a separate transferable local capture archive.

A later external GTK notification probe reconstructed final accessible text
exactly through Unicode edits, real typing and Undo. Its captured Undo viewport
failure was fixed by retaining the source reading mark in history checkpoints.
The external replay now preserves the left reading edge, and focused full/plain
GTK assertions cover Undo/Redo at both zero and panned horizontal origins.
Stock/Hickory history grouping differences remain explicit; these scoped results
do not establish whole-source accessibility or complete visual parity.
The post-fix GTK painted benchmark also passed all four original workloads,
including the 30.5 MB scaled Blazor source and 15 MB Unicode row. Raw samples,
input hashes and source-safety limits are in the focused evidence; rich-load
interference was not requested in that benchmark.
A subsequent real-key GTK edge replay found that Redo could restore correct
source while leaving its caret clipped. History now minimally reveals a caret
that was visible before the edit, after restoring the reading mark. Full/plain
edge tests and the external replay pass; geometry polling distinguishes GTK's
transient scroll animation from a settled failure.
GTK's staged 30.5 MB rich-opening test now also records edit-to-paint and
main-loop heartbeat observations before exact ranges are ready, with preserved
source/selection/editor identity. The retained runs include roughly 63 ms maximum
heartbeat gaps; they do not establish smooth 60 Hz delivery or real-IME coverage
during the large parse. Capture commands and raw measurements are in the focused
evidence and a separate local transfer archive.
Real Chromium/WebKit private-IBus replays found and fixed React's selected-source
deletion on cancel and WebKit's deletion before compositionstart. Plain/prose/code
modes now retain exact CRLF and selection and pass real commit/Undo/Redo. The
three-engine focused replay also covers backward selection and redo preservation.
Stock WebKit's tested history shortcuts did not recover its source; that reference
anomaly is explicit. Firefox's stock service-IME baseline fails native window
focus admission on this host despite DOM focus; a private window manager did not
resolve it. A stock-only run without an automation connection reproduced native
focus rejection. The matched unmodified Firefox comparison stopped earlier at
page-focus admission, so it does not resolve build-versus-host causality. Keep
Firefox real IME, Safari and live-peer composition checks open.

The GTK `--pointer-only NEW_DIRECTORY` profile now compares six actual X11
hover/click/drag/Shift-click scenes with stock, including directed Unicode/CRLF
source mapping and exact viewport pixels. `--pointer-word-only NEW_DIRECTORY`
adds a strict double-click word assertion. After allowing the preceding gesture
to expire using GTK's configured timeout, both full and plain builds pass all
seven states with identical native pixels and directed source selection. The
earlier tightly sequenced stock failure is retained as a driver-timing limit;
it does not invalidate the isolated double-click result or establish a Hickory
product defect. These X11 checks do not substitute for native pointer/hover
checks on the Mac or Windows, Wayland or rich-preview tools.

A later GTK held-drag test found and fixed source-anchor loss when its bounded
native buffer rebases. Full/plain `--pointer-window-only NEW_DIRECTORY` runs now
retain forward/backward anchors, clip native highlights, Copy the full source
range and restore it through Cut/Undo on a 55 KB oversized Unicode row. The same
new assertion fails against the pre-fix implementation. This covers unwrapped
horizontal X11 rebases, not vertical/wrapped drag or touch. The dedicated source
scrollbar changes viewport height, and forward glyph pixels differ from stock
in the common region; exact large-row rendering parity remains unproven. Keep
these scoped differences and raw captures with the native-host continuation.

The fixed-origin GTK comparison then found and fixed delayed selection collapse
when a disjoint native slice replacement released PRIMARY ownership. The native
installer now transfers a non-empty clipped selection before removing old text,
using at most two bounded windows. Real clipboard/history keys, a post-Undo pan
and drained ownership events pass in full/plain focused runs. Native-default
fractional rendering still differs in glyph pixels at the same source origin;
configuring both native Pango contexts to round advances gives exact common-region
pixels for the recorded fixture. This is a verifier option, not an application
font-policy change or blanket font/HiDPI acceptance. Whole-source PRIMARY and
accessibility, balanced/code-wrap dragging and remaining native-host checks stay open.

GTK vertical mouse dragging now has full/plain native evidence through unwrapped
rows, wrapped rows and a partial oversized wrapped line. The last case found and
fixed a temporary opposite-direction caret jump: the host applies the bounded
reading viewport before another held-pointer hit test. A subsequent fast-motion
probe also found estimated native line heights and stale deferred restores. The
host now finishes native layout and consumes completed pointer checkpoints before
later motion; ordinary non-pointer layout retains its deferred path. All three fixtures preserve source direction, anchors, native
mapping, full-range Copy and Cut/Undo; the same direction assertion fails against
the pre-fix implementation. Stock and Hickory can travel different distances
under timed motion, so this is not equal-scroll-speed or exact-pixel acceptance.
It uses fixed allocation and both 50 ms and requested 10 ms motion intervals.
The fast profile passed in full/plain builds with independent native-mark direction
checks, while recording requested cadence separately from coalesced delivered
motion. Its negative controls and accepted captures are in the separate local
`target/editor-handoff/gtk-fast-pointer-viewport.tar.gz` archive. Transfer that
archive with the other evidence; Git does not contain it. Balanced wrapping,
code/rich-tool gestures beyond the profile below, drag-resize, touch and Wayland
remain separate checks.

A subsequent `--pointer-code-fast-only NEW_DIRECTORY` witness found an
opposite-direction Hickory endpoint during source rebasing at `35d790bf0`; stock
controls passed, including a separate stock control with identical native
nonbreaking string tags. The later fix preserves a source-bound reading reference
through native extent corrections, which can shift the viewport even at unchanged
widget size. Rebuilt full/plain hosts now pass the unchanged strict code-wrap
profile, including selected-range Copy and Cut/Undo. The final full host also
passes all three fast ordinary native-wrap cases, focused multiline code wrapping
and composition signal safety. These are fixed-allocation X11/Cairo results;
balanced-prose, horizontal/rich-tool code gestures, other fonts/scales, drag-resize,
touch and Wayland remain open. Composition signal replay does not establish
real-service IME during dragging. Transfer both the historical failure archive
`target/editor-handoff/gtk-code-pointer-regression.tar.gz` and the new fix/geometry
archive `target/editor-handoff/gtk-pointer-extent-reading.tar.gz` separately from Git.

The later `--pointer-prose-fast-only NEW_DIRECTORY` profile also passes in
full/plain GTK builds. It preclassifies 240 two-line Unicode paragraphs, folds
known CRLF endings to spaces, proves an actual balanced native row break, then
checks directed dragging, native/source mapping and authored selected-range
Copy/Cut/Undo across source windows. The old host stopped at paragraph 63 while
dragging backward because paragraph alignment discarded earlier context. The fix
retains that context and extends source-bound extent correction to prose. Related
paragraph/resize/stale-metadata, raggedness/font, composition-signal and replica
checks passed. Transfer `target/editor-handoff/gtk-projected-prose-pointer.tar.gz`
separately for exact controls and capture receipts. This is fixed-allocation,
preclassified X11/Cairo evidence. The later held-pause and continuous-motion
profiles below extend metadata-arrival coverage; richer or word/horizontal
gestures, held-drag font/resize changes, real-service IME during
that gesture, touch and Wayland remain distinct checks.

The later `--pointer-prose-late-only NEW_DIRECTORY` GTK profile also passes in
full/plain builds. A worker prepares declared endings after dragging begins;
matching metadata is admitted and actually applied during a controlled held
pause, then native motion resumes. Native button/motion evidence, exact directed
selection, editor/buffer identity, source revision, projected source bounds and
non-greedy native rows all pass. A separate after-paint receipt precedes actual
capture; admission, text application and paint are distinct. The public GTK API
comment now makes queued admission explicit. Transfer
`target/editor-handoff/gtk-prose-worker-arrival.tar.gz` separately for the raw
controls, diagnostics, images and phase receipts. This covers a small declared
classification during a held pause. The maintained continuous-motion profile
near the start of this file separately proves application with intervening native
motions in full/plain builds. Neither establishes large-load latency; live
IME/peer arrival, word/touch/Wayland and native Apple/Windows
counterparts remain unverified. The original cross-platform goal remains intact.

These are scoped results, not blanket acceptance of every local behavior. Rich
performance interference, broader touch/hover and system-IME/browser coverage,
Wayland, and other explicitly unverified cases in the record remain visible
follow-ups. Platform variants such as Android ARM/16 KB pages are additional
unverified configurations, not evidence that the tested x86_64 emulator failed.

### Keep unbroken ASCII word preparation bounded — 2026-12-02

Eligible zero-indent ASCII LTR CHAR/WORD_CHAR layout now uses nominal 4 KB
speculative word pieces when no earlier word boundary is available. Keep a
provisional row plus a complete shaping lookahead row; resume at an actual native
row start. Printable ASCII brackets are eligible with a Latin letter; controls,
tabs, other Unicode and WORD-only wrapping keep conservative handling.

Six final focused cases pass, including a 930000-letter word in plain/full and
shared/standalone LINE paths, bracket/ffi/CRLF stock parity, four-position
input/Undo/reading/view release, Han compatibility and close at 64 partial rows.
The old adapter fails the full row-count assertion with the same behavior gates.
Source-loaded mount through paint is 134.139 ms (excluding file read/validation)
in the final API input probe; the largest
requested-heartbeat gap is 52.313 ms. These are scoped observations, not a 60 Hz
or physical-key guarantee. Whole-probe largest reported memory is 169808 KiB.

Use `HICKORY_TEST_PERIODIC_GLYPHS=latin`, `HICKORY_TEST_PERIODIC_CONTEXT=ltr` or
`ltr-bracket` and the existing shared/standalone LINE switch. The deep stock
reference is about 5 KB; the embedded source remains complete and large.
Transfer `target/editor-handoff/gtk-ascii-word-bounds.tar.gz` separately,
SHA-256 `8047b472c805dfc1951fc430a5b12665f8986a8c99669633de9e17a9c0753536`. It includes rejected large-
reference timeouts and private budget comparisons with explicit scope. Continue
the original remaining rich/loading and native-platform verification below.

### Wrap unspaced Han rows and preserve fallback-font reading geometry — 2026-12-02

The native item helper accepts natural line-break boundaries on both sides of a
character, with the existing grapheme guards, so a 930000-character unspaced Han
paragraph no longer collapses to one row. A separate existing Han rendering bug
needed the mounted zero-size prefix's first-row ascent rather than the cached
whole-paragraph ascent. That metric probe is bounded to a complete row within
4096 native scalars; oversized/unavailable rows retain the earlier fallback.

Seven focused cases pass, including plain/full Han LTR/RTL shared/standalone
LINE, smaller complete-stock Han, Latin/EM-space compatibility and nested
isolates. Exact pixels, cursor/hit geometry, LINE bytes, source/selection/viewport
and prefix history pass. Two pre-fix controls fail the intended row/cursor gates.
Use `HICKORY_TEST_PERIODIC_GLYPHS=han` with the existing periodic profile. Its
uniform reference derives the actual font's row period; it is not a generic CJK
oracle. The recorded fallback font is Noto Sans Mono CJK JP at 13.333px.

Transfer `target/editor-handoff/gtk-han-wrap-and-prefix.tar.gz` separately,
SHA-256 `2bcdd315e79c592e6365fe7464dcb815b691d703e741737fdf3e0de06373cddc`. Raw successes, rejected
experiments, font/source/runtime identities and replay helpers are retained.
Continue the original general wrapping/rich/loading and Apple/Windows checks.

### Preserve Unicode word spaces across both native GTK row paths — 2026-12-02

The native item helper now accepts Unicode whitespace with the same whole-
paragraph cursor/line-break guards, skips the complete UTF-8 character and
excludes controls/separators. Both general and nominal LTR row paths use it when
a wrapped layout grows large. Seven focused cases pass: EM shared/standalone,
ideographic standalone, full-feature EM standalone, pure LTR EM standalone,
ASCII compatibility and moderate NBSP stock parity. Exact pixels, geometry,
authored bytes, accessible LINE, selection/viewport and prefix history pass.
The two pre-fix controls fail the intended row-count assertion.

Set `HICKORY_TEST_PERIODIC_SPACE=em|ideographic` with the existing periodic
profile; add `HICKORY_TEST_PERIODIC_CONTEXT=ltr` for the LTR producer. Retain the
original LINE shared/standalone switch. These are explicit periodic/default-font
fixtures, not a universal bound or arbitrary Unicode-space acceptance.
Transfer `target/editor-handoff/gtk-unicode-item-boundaries.tar.gz` separately,
SHA-256 `28df3321ec1de58218000b0f3373348b640f6259594e278175f43aed6b7e1d93`. Actual fixture hashes,
source/runtime identities and raw receipts are included or identified. Continue
the remaining general large-file/rich and native-platform work below.

### Keep accessible LINE correct when native rows cannot be shared — 2026-12-02

The common paragraph visitor now uses the renderer's full-paragraph item-boundary
helper for standalone wrapped accessible rows too, with its cancellation token.
A trailing LF previously made the 930 KB periodic fixture return one accessible
line (0..930012) despite correctly wrapped rendering. It now matches the stock
interior reference's 465000..465062 range and exact bytes. Plain shared/standalone
and full standalone profiles pass pixels, geometry, source/selection/viewport
preservation and prefix edits/history. Stale-source and closed-view lifecycle
checks pass after 64 actual standalone rows; the old adapter fails the LF profile.

Replay with `HICKORY_A11Y_TRACE_DELTA=1 HICKORY_TEST_PERIODIC_LINE=shared` or
`standalone` and `--wrapped-periodic-middle-only NEW_DIRECTORY`. This is scoped
native interface evidence, not a screen-reader or arbitrary-large-paragraph claim.
Transfer `target/editor-handoff/gtk-accessible-native-items.tar.gz` separately,
SHA-256 `00c113299a37b254493e4efefa516d7afda5cd813d7e2fc0db60d2553c9083fb`. Continue the original
platform, rich/loading and remaining general behavior checks below.

### Recover oversized GTK paragraph wrapping without dropping bidi context — 2026-12-02

The general native-row worker now keeps the whole paragraph and adds explicit
font-fallback attributes at eligible ASCII-space boundaries after a nominal
8192-byte item budget. Whole-paragraph cursor and line-break attributes guard
those boundaries; bytes, embeddings and bracket context stay intact. Long spans
without an eligible space remain unbounded and general wrapping remains open.

Plain/full `--wrapped-periodic-middle-only NEW_DIRECTORY` both require 15001 rows
for the former 930019-byte one-row fixture and match an independently phase-aligned
shorter stock reference in cursor rectangles, source hit grid and every viewport
pixel. Exact prefix editing/history passes. The old adapter fails the same new
row-count assertion. Ordinary RTL, combining-mark mixed-script and nested-isolate
focused checks also pass. The periodic reference applies only to its explicit
fixture/default density/midpoint; it is not a generic oracle or all-font claim.

Transfer `target/editor-handoff/gtk-native-item-boundaries.tar.gz` separately,
SHA-256 `0f86fa16817c8b6573bc96b9ef02c8649a5c218960ce4a8001da29f365e19a59`. It retains final controls,
failed exploratory references, sources, inputs and replay helpers. Continue the
original large-file, rich/loading, Apple and Windows requirements below.

### Retain the native oversized-paragraph wrapping reproducer — 2026-12-02

A standalone Pango 1.57.0/PangoCairo probe, without Hickory/Rust/GTK widgets,
reproduces the large RTL oracle's one-row result and the same failure for LTR.
At 545-pixel width, 248 KB gives 4001 rows, 372 KB one row, 620 KB 1544 rows and
930 KB one row. Wrapped extents also become invalid for the requested width.
This narrows the failure to a native-library reproduction, without proving its
internal cause or fixing Hickory's general large-paragraph wrapping. Keep that
requirement open; do not accept a degenerate oracle as correct geometry.
Transfer `target/editor-handoff/pango-oversized-paragraph.tar.gz` separately,
SHA-256 `823c7575708571b9bffa06f5c132c0b9f4bbf8de5e1f5d57acde1b0b1f425e73`. The standalone script,
matching 930019-byte RTL fixture, raw measurements and loaded-library hashes
are included. Repeat on the Mac's actual Pango only if relevant to its host;
Apple native text behavior still requires its own evidence.

### Use consistent raw GTK process-memory receipts — 2026-12-02

New `--measure-accessible-cache` receipts use the same sampler as wrapped input:
`rssKiB`, raw `reportedVmHWMKiB`, and accumulated `largestReportedKiB`. The legacy
`processPeakRssKiB` name remains only in older receipts for this command. Four
focused workloads pass exact text, source selection/reading and prefix edit/Undo;
receipt auditing verifies every accumulated maximum against earlier raw reports.
This is whole-probe sampled memory, not an isolated editor or per-phase peak.
Transfer `target/editor-handoff/gtk-shared-process-memory.tar.gz` separately,
SHA-256 `49bc8d2004aead31f6b388b29e0d6f47579a8f20bbf65a5a5702e1754cbb32f5`.
The original platform and rich/loading verification requirements remain open.

### Retain current multiline GTK cache evidence — 2026-12-02

Three focused unwrapped cache-and-prefix-edit/Undo runs pass on `05f3e9880`:
actual Blazor, byte-verified ×128 and million CRLF rows. Exact normalized reads,
authored bytes, selection and reading checks pass; edit through-ready times are
4.343, 107.892 and 48.825 ms respectively. These do not establish wrapped paint
or rich-loading behavior. Legacy `processPeakRssKiB` is raw reported VmHWM;
whole-process memory includes fixtures and probe work. See focused evidence for
RSS values, raw receipts and the rejected single-paragraph harness attempts.
Transfer `target/editor-handoff/gtk-current-multiline-cache.tar.gz` separately,
SHA-256 `86e541038fbfa68b9a99222ba270534406fe16277ef5d6e9f88c139de832d7f0`.
Continue the original native platform and behavior checks below.

### Verify GTK style rejection and retain memory scope — 2026-12-02

Continue from this checkpoint and `bbf37b048`. Five focused native GTK runs pass,
including plain/full-feature history restoration after an indent change. An
independent Pango oracle changes the first row end from 66 to 65; restored source,
selection and accessible LINE bytes match. Removing only the style guard makes
the same evaluator fail at the intended reuse assertion.

Wrapped-input receipts include sampled whole-process RSS and raw reported VmHWM,
plus the largest reported sample (163088 KiB long-word, 322588 KiB Unicode).
These include fixtures, history, workers and renderer; do not interpret them as
isolated editor usage, per-phase peaks or proof of leak freedom. Continue the
original platform, performance and memory requirements below.

Transfer `target/editor-handoff/gtk-style-restore-memory.tar.gz` separately,
SHA-256 `51e6fca6aef88de272f90ebcce788a79337dff43644627f6600c96645d7091a2`.
Its manifest records final source/runtime hashes and six terminal receipts.
Native Apple and Windows verification remains pending; this Linux checkpoint
adds a safety witness and telemetry, not all-platform completion.

### Reuse active GTK layout for exact history restoration — 2026-12-02

After successful source-authorized Undo, the editor can reuse complete active
native rows when checkpoint source identity and current native style match.
No new cache or per-history layout retention is introduced. Foreign, incomplete
or differently styled rows retain normal preparation and completion guards.

The serial long-word sample reduces Undo dispatch from 185 to 25 ms and the
paint/capture/caret endpoint from 590 to 134 ms. The 15 MB four-position profile
finishes in about 11 s instead of the prior 36 s, preserving bytes, selection,
reading and native-view release. The fallback probe first completes layout for
edited text: Undo rejects that foreign result, rebuilds, and preserves a newer
cursor move. That fallback remains slow; these results do not finish the overall
performance or native-host goal.

See the [focused evidence](../../../.hickory-source/evidence/focused-checks.md) and transfer
`target/editor-handoff/gtk-active-history-layout.tar.gz` separately; SHA-256
`c25b47289dc76714338067733c140403808efd220aac327d1e845f40f8196300`.
The archive includes baseline/current sources and binaries, hashes, raw receipts,
captures, inputs and helpers. SDK/Rust dependencies remain separate. Native
Mac/iOS/Windows checks still need their appropriate hosts. Monitor broad checks
with `just checks-status`.

### Reduce prepared GTK middle-window input cost — 2026-12-02

The native WORD_CHAR renderer now admits a smaller middle window only when
current row geometry proves two viewport heights on either side of its source
point. Uncertain coverage keeps the existing window; paragraph ends do not stand
in for source-span edges. Reduced middle windows also recheck font/height changes.

Serial long-word observations improve seek-to-paint/capture from 560 to 104 ms
and typing dispatch from 179 to 25 ms. Undo still takes about 573 ms through that
endpoint and remains open performance work. Default and 4 px prepared RTL scenes,
late middle font/height changes, paragraph-edge coverage, pointer/EOF geometry,
15 MB Unicode edits and full-feature cursor interruption pass focused checks.
The unsafe paragraph-only candidate fails stock geometry by 41,830 pixels.

See the [focused evidence](../../../.hickory-source/evidence/focused-checks.md) for precise
scope and measurements. Transfer `target/editor-handoff/gtk-prepared-window-budget.tar.gz`
separately; SHA-256
`febc37024b9f631025373fd85df3f616fdf53cec1ca15390744afb74b5ce6c07`.
The manifest distinguishes the final verifier from saved measurement binaries
built before a test-only extension. SDK/Rust dependencies remain separate.
The full Mac/iOS/Windows and performance goal stays open. Monitor broad checks
with `just checks-status`.

### Preserve wrapped GTK reading through Undo and late row arrival — 2026-12-02

Fixed a reproducible one-pixel reading shift after wrapped edit/Undo inside a
long word. A single guarded checkpoint reading point survives pending native
rows; newer input cancels it. Current caret anchoring uses GTK's cursor rectangle
consistently. Source restoration/write checks remain authoritative.

The new `--measure-wrapped-input INPUT NEW_DIRECTORY` verifies head, quarter,
middle and EOF typing/Undo through native after-paint, view capture, onscreen
source-caret admission and current-row completion. Optional
`HICKORY_TEST_WRAPPED_INTERRUPT=cursor` checks newer cursor intent. Seven focused
runs pass, including the 15 MB Unicode input, full-feature build, stock RTL geometry
and wrapped pointer safety. The same final evaluator still fails on `4d0f16598`
at inset 15→14; the fixed reading inset stays 15.

Long-word quarter typing still takes roughly 180 ms synchronous dispatch and
Undo roughly 596 ms through paint/capture/caret check. Unicode row preparation
still takes about 8.5 s. Keep performance work and native Mac/iOS/Windows checks
open. Repeat these reading/caret and late-capability checks with the actual Apple
controls; GTK evidence does not replace those host runs.

Full commands, scope, measurements and rejected controls are in the
[focused evidence](../../../.hickory-source/evidence/focused-checks.md). Transfer
`target/editor-handoff/gtk-wrapped-checkpoint-restoration.tar.gz` separately;
SHA-256 `af35f1cf84cb6d91c91be3993b43c01fd1c2ad84e202f55977e3a0c312a7f2a6`.
The archive includes final/baseline sources and binaries, hashes, raw receipts,
captures, inputs and replay helpers. SDK/Rust dependencies are separate.
Monitor broad post-commit checks with `just checks-status`.

### Bound the provisional GTK head window using native pixel coverage — 2026-12-02

The ordinary WORD_CHAR source-head path now probes at most 8,192 UTF-16 units
with the mapped control's Pango context, width and tabs. Only a simple LTR
prefix, zero indent, a caret in the first half and four visible heights beyond
that caret admit the smaller native window. Missing/insufficient geometry retains
24,576 units. Arbitrary middle, bidi, code and balanced-prose windows keep their
existing policy. Source boundaries remain authoritative. Font and allocation
changes queue a guarded projection using the existing source reading checkpoint
and directed selection, rechecking current local coverage before waiting for
replacement global row metadata. Height changes participate for reduced windows.

The native LINE probe on the same 164,004-byte long-word input records cursor
Right/Left action dispatch falling from 855.048 ms at `e93e87699` to 109.482 ms;
maximum main-loop gap falls from 859.765 to 110.680 ms. First paint rises from
21.357 to 47.350 ms because the bounded coverage probe adds work. These are
individual X11/Cairo observations with animations frozen, not physical-key
latency or universal latency guarantees. Both runs match all 2,213 independent
whole-Pango LINE ranges and bytes, preserve source/revision/selection/reading,
and release the native view. A roughly 111 ms gap remains noticeable.

The final stock comparisons pass hit grids, strong/weak cursor rectangles and
exact physical pixels at the source head with default and 4 px fonts. Default
mounts 8,192 source scalars; 4 px retains 24,576. Late changes to 4 px and to a
700 px viewport height both expand coverage, preserve the source caret and match
stock. The font witness holds replacement native work at 64 rows and requires
expansion while metadata is still pending. The same assertion fails against the
private smaller-head candidate without queued rechecks. Head scenes also verify
native typing, Backspace, Undo/Redo and whole-source Delete/Undo with exact bytes.
The existing dense-font RTL middle/prefix-edit scene passes unchanged. The full
Markdown/collaboration build passes late-font geometry/history and the focused
composition-signal check; that signal replay does not prove real-service IME.
Native style-cancellation/recovery still passes with shared accessible wait,
zero partial publication and native-view release.

The final 15 MB Unicode-line probe matches all 150,000 LINE ranges/bytes, preserves
source/revision/selection/reading and releases the native view. It records
62.917 ms first paint, 26.755 ms native cursor dispatch, 43.226 ms maximum
heartbeat gap, 8.498 s LINE preparation, 401,768 KiB process peak RSS and
252,388 KiB RSS after close. Memory includes the input/oracle probe; allocator
retention and full-paragraph preparation remain unresolved performance work.
These results do not establish smooth 60 Hz editing, giant-cluster movement,
general large-file wrapping, live-peer/IME arrival, other fonts/scales or native
Apple/Windows behavior.

Two rejected controls explain the final policy. Waiting for completed global
rows preserves geometry but leaves the pending-input stall at 853.013 ms.
Unconditionally expanding a reduced window on startup allocation restores an
853.457 ms stall. Rechecking current coverage, rather than assuming every style
notification requires a larger window, avoids that regression. Exploratory and
failed receipts remain separate from the ten passing final focused processes.

Transfer `target/editor-handoff/gtk-native-head-budget.tar.gz` separately from Git;
SHA-256 `c4400015c9bc540f378bf6c602330636f2eeb21979c63f735d9bd7eb16dd8a2a`.
Its manifest includes final source/binary/runtime hashes, successful raw receipts,
negative controls, private candidate sources/binaries, independent oracles,
workload inputs and replay helpers. SDK/Rust dependencies and some overwritten
exploratory executables are not bundled; their run receipts retain measured
hashes. Source reconstruction and ownership audit pass. The full cross-platform
goal remains open; monitor broad post-commit checks with `just checks-status`.

### Preserve source reachability when native GTK rows span the mounted budget — 2026-12-02

Native row alignment previously moved the source window back to a row start even
when that excluded the requested caret. The 930,019-byte RTL paragraph whose
independent whole-Pango oracle reports one row reproduced `editor_reveal` returning
false after current native metadata completed. The maintained guard now accepts
alignment only when the requested caret (or provisional start for viewport
requests) remains within the mounted budget. Otherwise it retains the earlier
scalar-safe slice. Source boundaries and write checks remain authoritative.

Focused `--native-row-reveal-only` now passes quarter, middle, three-quarter and
EOF navigation after metadata completion, verifies each native caret's source
mapping, unchanged source bytes/revision, and native-view release. The existing
`--wrapped-middle-prefix-edits-only` also passes its stock geometry/pixel checks
and real prefix typing, Backspace, Undo/Redo and Select All deletion/restoration.
Runs used GTK 4.22.4/Pango 1.57 on X11/Cairo with the plain Rust FFI library.
This establishes source reachability; exact whole-paragraph wrapping for the
oversized RTL input and animated platform feel remain unverified.

Raw before/failure, after/pass and wrapped-middle/pass receipts are under
`target/editor-linux/gtk-native-reveal-{before,after,middle}`. Transfer separately
with `target/editor-handoff/gtk-native-source-reveal.tar.gz`, SHA-256
`434e766c4ea8e6b2e0f053dabce00b87864c537c205cab6abdbcb144c48d9f43`.
The archive includes the final verifier, adapter/verifier sources, runtime hash
manifest and replay helper. SDK/Rust dependencies are not bundled; the baseline
executable was overwritten by the normal build, with its failure receipt kept.
Source reconstruction and ownership audit pass. Broad regression checks and
post-commit monitoring remain the maintainer's responsibility: `just checks-status`.
The original Mac/Windows checks and full shared-editor goal remain open.

### Share completed native GTK rows with accessible LINE and serve early prefixes — 2026-12-02

The maintained native worker now copies complete local scalar start/end ranges
beside its source UTF-16 rendering metadata. Accessible LINE reuses those ranges
or waits for the same live native request only when source revision, paragraph,
style and normalized scalar length match. Partial/cancelled results never enter
that path. Busy includes an explicit shared wait while current GetText stays
readable; completion clears the wait and re-evaluates accessibility. Final LF
normalization differs between the two consumers, so terminated paragraphs and
other unmatched/absent/cancelled jobs retain the independent LINE worker. The
explicit standalone cancellation barrier continues to test that separate worker.
This is guarded per-view reuse, not universal job deduplication.

Current small known-head GetText requests can also run before global coordinates
arrive. A bounded read from the authoritative published source normalizes at most
32,768 UTF-16 units, with surrogate/CRLF lookahead, then selects scalar bounds.
It does not trust provisional native buffer maps or scan the whole document.
The new `--accessible-prefix-only NEW_DIRECTORY` witness makes six pre-mount
requests without delivering coordinate callbacks, including RTL, astral/combining
text, CRLF, literal NUL/bare CR and a distant bounded prefix. Exact independently
constructed bytes, unchanged revision/selection and native release pass. An older
binary's RTL startup failure at a prefix read is retained in the archive.

The final plain build returns all 150,000 LINE ranges and exact UTF-8 bytes for
the 15 MB Unicode paragraph with one native row job and zero standalone LINE
jobs. Source revision, selection and reading position stay unchanged; the native
view is released. Observed first paint is 57 ms, LINE readiness 8.47 seconds,
whole-probe peak RSS 412,296 KiB (402.6 MiB) and after-close RSS 230,868 KiB without
trimming. The earlier animation-enabled shared run took 8.63 seconds versus
9.89 seconds with separate jobs; the job-count trace is the direct evidence of
removed duplicate shaping. Memory includes input/oracle records, runtime and
background jobs, excluding the separate reference-generating process.

Independent native oracles also match all 2,213 long-word, 1,000 long-grapheme
and 4,001 RTL LINE ranges/bytes through the shared path, with no standalone LINE
job. The native lifecycle witness now activates an accessible consumer while
held after 64 rows. Source change, style restoration and close pass: Busy/readable
source/no partial LINE are observed, cancelled rendering and scalar vectors have
zero size/capacity, requests release in balance, current-source final bounds/bytes
recover for live views, and native views release. These traces contain no
standalone LINE job. The separate LINE-worker close witness still passes under
its explicit barrier. All 125 terminated-paragraph stock/invalidation/edit/Undo/
preedit/close checks pass with six independent tasks queued/released. The final
Markdown/Yrs build passes strict dense-font RTL raster/prefix edits and focused
native replica marks/PRIMARY checks.

The expanded lifecycle probe requires an active accessibility backend to inspect
Busy. Its first run inherited the old runner's `GTK_A11Y=none` and hit a GTK test
assertion; final AT-SPI runs pass, and the command now refuses an absent context
clearly. The returned AT-context reference is released before weak-view checks.

RTL investigation also exposed a measurement setup issue: the original probe
sampled an in-flight animated scroll, then compared it with a later native cursor
round trip. Stock controls confirmed the offscreen caret itself causes scrolling.
The final LINE measurement freezes GTK animations, records that setting and
retains the strict before/after adjustment assertion; the 4,001-row RTL run
passes at 0,0 throughout. No private viewport/keyboard policy experiment was
promoted. Animation-enabled interaction feel remains separate evidence, and
old failed receipts remain unaccepted. A 930,019-byte RTL experiment produced
only one row even in the whole native oracle; do not count it as a successful
many-row wrapping witness or infer its root cause from that observation.

Final successful processes exit zero without timeout and reap their X servers.
These are GTK 4.22.4/Pango 1.57 X11/Cairo direct-interface checks, not external
screen-reader usability or real-service IME acceptance. More scripts/fonts/
backends, animated/prefix/peer/clipboard arrival, the long-word cursor stall,
terminated-paragraph coalescing and original Apple/Windows/editor checks remain
open. Preserve the complete original goal.

Transfer ignored `target/editor-handoff/gtk-shared-native-accessible-rows.tar.gz`
separately if needed; SHA-256
`6c4d0d3499be3c753afbb57887631964e5d5ebf40fbc5cd20a66d60d120de7a3`.
It retains maintained source/binaries, runtime hashes, input/oracles, successful
and failed receipts, private controls and runners. Not every overwritten earlier
exploratory binary is retained; the manifest distinguishes exploratory failures.
SDK/Rust runtime dependencies are not bundled. Leave broad post-commit monitoring
to the maintainer through `just checks-status`.

### Guard native GTK viewport density before shrinking mounted text — 2026-12-02

The maintained middle witness now accepts `HICKORY_TEST_MIDDLE_FONT_SIZE` as an
integer from 2 through 32 CSS pixels. It applies one scoped font provider to stock
and Hickory and removes it on scope exit. Receipts retain requested/effective
font, actual visible width/height and mounted native character count alongside
the independent input hash, hit grid, strong/weak cursor and physical raster.
This exercises native viewport density without weakening geometry assertions.
The 2–32 input range is a diagnostic facility, not evidence that every size passes.

A matched long-word API experiment tests the unresolved main-thread stall. With
the maintained 24,576-unit ordinary wrapped window, native cursor round-trip
dispatch takes 853.459 ms and the maximum event-loop gap is 857.832 ms. A private
one-line change caps ordinary oversized WORD_CHAR windows at 8,192 units;
dispatch drops to 114.275 ms and the gap to 118.058 ms. Both processes still match
all 2,213 LINE ranges and exact UTF-8 bytes against the separate native oracle,
with exact source/revision/selection/reading and native release checks. The small
window also passes the default-font RTL middle/prefix-edit witness. These timings
use native action signals with the AT-SPI backend, not physical-key latency.

The dense-font control rejects that shortcut. At `monospace 4px` in the same
546×216 viewport, the maintained build matches stock hit grid, cursor rectangles
and physical RGBA exactly, then passes prefix typing/deletion/history checks.
It mounts 24,580 native characters including the four zero-source controls. The
8,192-unit candidate mounts 8,196 characters and fails the strict cursor test:
hit grid differs, the caret shifts from y=0 to y=84, and 78,646 physical pixels
differ. Its trailing source window cannot represent the same requested viewport.
Both the final default and 4px maintained controls pass; the final smaller-window
negative control exits one as expected. All final processes have their expected
terminal exit, no timeout and an owned X server exit zero. The exact maintained
evaluator is used for both final production and candidate comparisons.

The fixed smaller-window change is not promoted. Only the font-scale witness and
its receipts enter maintained source. A responsive replacement must account for
actual viewport/font density and preserve trailing source coverage, caret/reading
position, selection and native row context; include resize/style-arrival and
scrolling controls before adopting it. Combining clusters, nonuniform glyph
width and unknown pre-allocation geometry also need explicit treatment. The
long-word stall therefore remains unresolved despite the private latency gain.
These are fixed X11/Cairo GTK 4.22.4/Pango 1.57 results; more scripts/fonts/backends,
real-service IME/peer arrival and the original Apple/Windows/full-editor goal
remain open.

Transfer ignored `target/editor-handoff/gtk-dense-window-budget-control.tar.gz`
separately if needed; SHA-256
`b8172b101afb66592fa8f54c1cf437edaf9d18bebbbdcd124bd6b01d0271df80`.
It retains source/binaries, input/oracle, latency and font-scale receipts/images,
run/build helpers and a hash manifest. The overwritten measured baseline binary
was recovered from the previous cancellation archive and its SHA-256 matches the
original run receipt. SDK/Rust runtime dependencies are not bundled. Leave broad
post-commit monitoring to the maintainer through `just checks-status`.

### Cancel obsolete native GTK rendering rows and recover after style restoration — 2026-12-02

The maintained native rendering worker now owns a per-request atomic cancellation
token independently of accessible LINE. Projection/rich-state refresh and row
requests observe obsolete source, style/mode and provisional state; owner close
cancels directly. Workers check before projection, around context preparation and
between emitted rows. Cancellation destroys partial result vectors and completion
checks the token again before admission. The token cannot revive after style
restoration. Only completion clears pending request ownership. This cooperates
with native calls; an in-progress Pango operation, projection or eligibility scan
can still delay observation. No absolute cancellation/typing bound is established.

`--cancel-native-rows INPUT NEW_DIRECTORY stale|style|closed` pauses after 64 real
native row records, then edits source, changes/restores indent, or closes the view.
On the 15 MB Unicode input all three final runs observe cancellation, return zero
partial rows/capacity, balance native request queues/releases and release the
native view. Source edit rejects the obsolete source and then admits a complete
current-source result. Style restoration rejects the cancelled result even with
`source=1 style=1`, then admits a fresh complete result. The controlled observed
cancellation times are 35.257 ms for source edit, 2.997 ms for style restoration
and 11.476 ms for close; these include the witness actions and are not physical-key
or worst-case latency measurements. Current exact source bytes are checked.

The first style-restoration run cancelled correctly but failed its 60-second
recovery assertion. Its scheduled idle pass was consumed by viewport positioning
without another pass requesting geometry. Completion now marks native geometry
dirty even when no result is admitted, so finishing positioning schedules the
replacement. The final style case passes; the failed receipt remains evidence
of the bug. The archive contains a one-line reconstruction of its adapter source;
the overwritten earlier failed binary is not retained.

Fresh normal-CMake plain and Markdown/Yrs builds pass. The final full build passes
the strict RTL middle hit grid/cursor/physical-raster and prefix-edit safety
witness, focused replica native mark/PRIMARY checks and composition signal replay.
The final plain host passes all 125 accessibility stock-range/invalidation/edit/
Undo/preedit/close comparisons. Its ordinary 15 MB API run still matches all
150,000 LINE scalar ranges and exact UTF-8 bytes against the separate native
oracle, with unchanged source revision, selection and reading position and a
released view. First paint is 58 ms, LINE readiness 9.89 seconds and whole-probe
peak RSS 415,252 KiB (405.5 MiB); after-close RSS is 267,392 KiB without trimming.
These include rendering, accessibility and logical jobs plus input/oracle records,
excluding the separate oracle process. Every final native process exits zero
without timeout and reaps its X server.

This closes the tracked obsolete-native-worker and style-recovery cases for the
controlled X11/Cairo GTK 4.22.4/Pango 1.57 runs. Coalescing rendering/accessibility
layout work, the long-word cursor stall, real-service IME and prefix/peer/clipboard
arrival, more scripts/fonts/backends/GTK versions and Apple/Windows checks remain
open. Retain the full original shared-editor goal.

Transfer ignored `target/editor-handoff/gtk-native-row-cancellation.tar.gz`
separately if needed; SHA-256
`7ad9d76114ea587eedf9869f76d94cda81914607630b462858ca6ca508bf5335`.
It contains maintained adapter/verifier/CMake sources, final plain/full binaries,
file hashes, input/oracle, lifecycle/geometry/API receipts, the failed style case
and runners. SDK/Rust runtime dependencies are not bundled. Leave broad regression
and post-commit monitoring to the maintainer through `just checks-status`.

### Integrate native GTK row/context rendering into maintained source — 2026-12-02

The measured renderer is now constructed by the maintained GTK adapter. It opens
readable source immediately, prepares native whole-paragraph row/context metadata
on a worker, and admits it only for matching source/style outside provisional
edits, composition or an active initial pointer selection. Mounted source windows
align to native rows and carry explicit/isolate, weak predecessor and active
bracket context in zero-source controls. Canonical source-to-native lookups skip
those controls; native-to-source mapping repeats the source head. The owned
zero-size/noneditable tag is confined to the prefix, including whole-source
Delete/Undo cleanup. Code/prose wrapping keep their existing specialized paths.

Native ascents and 64-bit accumulated row origins preserve fractional Pango
phase without relying on an overflowing global extent. The widget snapshot
reproduces stock global-origin float quantization for text baselines; it does
not translate widget coordinates or hit testing. Copied GSK glyph cluster storage
is initialized. Rendering and accessible LINE share captured native style and the
chunked simple-LTR producer, including the existing whole-paragraph fallback and
context/geometry refusal boundaries. Accessibility cancellation remains intact.
CMake explicitly imports/links FriBidi for native bracket identities. The twelve
new source fragments explain state, requests, explicit context, bidi sequences,
metrics, prefix styling, reconciliation, snapshots and scrolling independently.

Fresh CMake plain and Markdown/Yrs builds succeed against GTK 4.22.4/Pango 1.57.
The maintained build now passes the strict RTL/bracket and LTR middle hit grid,
strong/weak cursor and physical-RGBA comparison (zero differing pixels), plus
typing, Backspace, Undo/Redo and whole-source Delete/Undo at the actual prefix
seam. The 40,000-mark grapheme fixture at its valid 75-percent interior also
passes. The CMake-built plain and full hosts independently pass the RTL seam
witness. EOF physical-raster controls pass for LTR, Arabic-number/bracket and FSI
RTL contexts. This closes the recorded shipping middle-rendering gap for these
fixtures; earlier failing receipts remain historical evidence.

The production plain build passes all 125 accessibility stock-range,
style/invalidation/source-edit/Undo/preedit/close comparisons. Controlled partial
row cancellation still passes for source change and close, with 64 rows collected,
zero cancelled output/capacity, no obsolete cache admission, current-source
recovery and balanced request release. The full build passes focused multiline
code wrapping, actual prose pointer mapping/Copy/Cut/Undo, and two-component
replica native mark/PRIMARY checks across disjoint packets. Plain composition
signal replay passes. These do not establish real-service IME, independent-process
reconnect or every peer/prefix interaction.

With native rendering preparation and the AT-SPI backend both active, the actual
15 MB API probe still matches all 150,000 LINE ranges and exact UTF-8 bytes against
the separate whole-paragraph native oracle. First paint is 60 ms, native cursor
round-trip dispatch during preparation 84 ms, maximum event-loop gap 85 ms, LINE
readiness 9.91 seconds, and whole-probe peak RSS 415,036 KiB (about 405 MiB).
After-close RSS is 267,320 KiB without trimming; the native view is released.
Source bytes/revision, selection and reading position checks pass. This exceeds
the earlier accessibility-only 303,420 KiB/8.40-second measurement: rendering adds
a separate metadata job even though the producer/style mechanisms are shared.
Coalescing that work and cancelling obsolete native-render requests remain
follow-ups; accessible-row cancellation alone does not cancel that other worker.
Every recorded final native process exits zero without timeout and reaps its X
server. The measurements include input, oracle records, runtime and background
jobs in the measured process, excluding the separate oracle process.

These are fixed X11/Cairo host/font checks. Other scripts, fonts/spacing/scales,
backend/GTK versions, native prefix IME/peer/clipboard/late-reflow cases and the
long-word cursor stall remain unverified or unresolved. No older GTK SDK is
configured here; a system-header compile attempt could not find gtk4 and supplies
no older-version evidence. The Apple/Windows checks and the complete original
shared-editor goal remain open. Do not reinterpret this port as all-platform
completion.

Transfer ignored `target/editor-handoff/gtk-maintained-native-renderer.tar.gz`
separately if needed; SHA-256
`dce7766fe83e3fa52a22e38ef121092c6cdfc22056f1109b1637940a673d4d96`.
It retains maintained adapter/verifier/CMake sources, fresh plain/full binaries,
file hashes, CMake flags/link receipts, input/oracle, raw captures/results and
runners. SDK/Rust runtime dependencies are not bundled. Use the normal CMake
build with the matching Rust feature library when continuing. Leave broad
post-commit monitoring to the maintainer through `just checks-status`.

### Verify native GTK context-prefix editing before integration — 2026-12-02

The maintained verifier now provides
`--wrapped-middle-prefix-edits-only NEW_DIRECTORY`. It first runs the strict
stock middle hit-grid, strong/weak cursor and physical-RGBA comparison, then
requires an actual zero-source prefix and the rendering candidate's owned context
tag. At the first authored position it inserts `Z`, checks exact source bytes and
source caret, Backspaces, traverses Undo/Redo, then Selects All, deletes and
Undoes. After each action, every source-bearing mounted native character must
remain editable and free of the context tag. Ordinary middle comparisons retain
their prior scope. This opt-in implementation-specific witness guards the
candidate's hidden, zero-size/noneditable controls; it is not a new product API.

The exact maintained verifier passes on the private shared-row rendering adapter
for the built-in RTL/bracket fixture (four synthetic controls), the custom LTR
fixture (two controls), and the 40,000-mark grapheme input at the valid 75-percent
interior (two controls). Each input retains exact stock hit grid/cursor geometry
and physical raster before editing, unchanged initial authored caret, exact edit
bytes through history, and no owned-tag inheritance. Input paths/bytes/SHA-256
are recorded by the maintained middle probe, so these custom-input runs do not
have the older private verifier's ignored-environment ambiguity.

A deliberate private negative control applies the owned context tag to inserted
native text. The new witness exits one with
`Context made authored text noneditable`, after the original geometry comparison
passes. This proves the added safety check detects that injected failure rather
than relying on source text alone. The production adapter with the same verifier
still exits one at the earlier middle cursor comparison: its hit grid differs
and 52,948 physical pixels differ. Rendering integration remains an actual gap.
The rebuilt production host nevertheless passes all 125 existing accessibility
stock-range/invalidation/edit/Undo/preedit/close comparisons, with six row tasks
queued and released and expired native weak roots. All final native processes
have their expected terminal exit, no timeout and an owned X server exit zero.

These are fixed X11/Cairo plain-feature checks using native action signals.
They do not establish real-service IME, clipboard/peer arrival during editing,
late reflow after every action, arbitrary tags/fonts, Wayland or Apple/Windows
behavior. The long-word cursor stall and production native rendering port remain
open. The original full shared-editor goal remains intact.

Transfer ignored `target/editor-handoff/gtk-native-prefix-edit-safety.tar.gz`
separately if needed; SHA-256
`fa3a73cada2993294464d40be875512de2d1a29deaebd801190340f6ce54198b`.
It contains exact candidate/negative/production adapter and verifier sources,
binaries, input fixtures, raw captures/results and build/run helpers. SDK and
Rust runtime dependencies are not bundled. Leave broad post-commit monitoring
to the maintainer through `just checks-status`.

### Cancel obsolete GTK accessible row collection — 2026-12-02

The maintained GTK row worker now has a per-request atomic cancellation token.
Accessibility refresh and LINE queries check the in-flight source/style and
provisional edit/composition state; owner destruction cancels directly. Once
cancelled, a request cannot revive when a style is restored. The worker checks
before native preparation and between emitted rows, discards partial output,
and checks again before returning. Completion refuses cache admission when the
token is cancelled and clears pending ownership only after the old task finishes.
Uncancelled unsupported outcomes retain the existing cache policy.

Cancellation is cooperative. A Pango call, the simple-direction eligibility
scan or an already shaping long-word piece can still delay observation. Native
rendering, the measured long-word cursor stall, and comprehensive platform/IME
checks remain open; this change does not establish latency bounds for them.

`--cancel-accessible-rows INPUT NEW_DIRECTORY stale|closed` adds a controlled
actual-API witness. The opt-in worker barrier pauses after 64 real rows exist.
On the 15 MB Unicode paragraph, both final native runs observe cancellation and
report zero returned partial rows and zero capacity, balanced request release,
and released native views. The stale-source run rejects the old source result
(`cached=0`), preserves the exact edited bytes, and then admits current-source
rows (150,001 after inserting `Q`). The closed run discards through the expired
weak view. These checks exercise cancellation after collection has begun rather
than assuming a queued request has started. The first edit replay's eight-second
recovery deadline was too short for the measured 8.4-second layout; it failed
with no old-result admission. The final replay uses the existing LINE probe's
60-second readiness deadline and passes. Raw failure and final receipts remain.

The final GTK 4.22.4/Pango 1.57 plain build passes all 125 stock-range, indent
invalidation/reversion, source edit/Undo, unsupported-tag, preedit and close
comparisons. Its ordinary 15 MB actual-API run still matches all 150,000 scalar
ranges and returned UTF-8 bytes against the separate native oracle. Observed
first paint is 58 ms; LINE readiness 8.40 seconds; whole-probe peak RSS 303,420 KiB
(about 296 MiB), after-close RSS 221,116 KiB without trimming. Source revision,
selection, reading position and native release checks pass. Each final process
exits zero without timeout and reaps its X server. This is X11/Cairo with the
AT-SPI backend and direct GTKAccessibleText queries, not screen-reader usability
or physical-key/real-service IME evidence. Exact tested C++ snapshots match the
maintained generated bytes.

Transfer ignored `target/editor-handoff/gtk-cooperative-row-cancellation.tar.gz`
separately if needed; SHA-256
`5541fec96abaaaf9327b953f31ea27a0a00a9d8b4998900899d3b8cc08112ec5`.
It retains sources, final binary, input/oracle, raw receipts, the initial deadline
failure and build/run helpers; SDK and Rust runtime dependencies are not bundled.
The original shared-editor goal remains open. Leave broad regressions and
post-commit monitoring to the maintainer through `just checks-status`.

### Locate the long-word GTK cursor stall — 2026-12-02

A focused timing interceptor now separates the native cursor stall from the
accessible row worker on the existing long-word input (SHA-256
`e196e91c06655e6cc10c52aaf05184f4fde58cdd53d96c389b23ab9b379a69be`).
Linux performance counters were unavailable (`perf_event_paranoid=4`), so the
private diagnostic wraps public Pango calls, records monotonic durations and
retains native call stacks for calls over 20 ms. It changes no editor source.
Treat its timing as instrumented evidence, not an uninstrumented acceptance run.

The main-thread stacks identify repeated `pango_layout_get_extents` calls for
logical extents from GTK cursor-location and move-cursor paths. Each operates on
a 24,576-byte, 373-row layout at width 558080 Pango units; observed individual
calls take roughly 195–263 ms. The accessible row calls run on a different
thread. The complete timed control still verifies all 2,213 LINE ranges/bytes,
unchanged source/revision/selection/reading position and native view release,
but its cursor round-trip takes 866.772 ms with an 871.226 ms event-loop gap.

A second private experiment caches requested extents per layout object and
Pango layout serial. It records zero cache hits and leaves cursor dispatch at
876.062 ms (maximum gap 880.501 ms). Both runs exit zero without timeout and
reap their X servers. Repeated serial values alone do not establish reusable
layout identity: this experiment does not support adding that cache to the
editor or globally interposing Pango in production. The narrow next investigation
is native layout construction/reuse and the size/context of the mounted
viewport. Preserve stock geometry and text behavior while testing that path;
do not change word wrapping merely to make this input cheaper. Production
rendering integration and the complete native-platform goal remain open.

Transfer ignored `target/editor-handoff/gtk-long-word-native-extents.tar.gz`
separately if needed; SHA-256
`5af8d31761f7eb95eec38ab177084faae2a6bf7ef14a59513d969745a7208148`.
It contains timing/cache diagnostic sources and libraries, exact measured binary,
input/oracle, runner, raw call stacks and terminal receipts. SDK and Rust runtime
dependencies are not bundled. The earlier shared-row archive retains the matching
maintained adapter/verifier source. Broad checks remain with the maintainer:
`just checks-status`.

### Use shared chunked GTK rows for accessible LINE — 2026-12-01

The maintained GTK accessibility worker now consumes the shared native Pango row
visitor. Nominal 32 KiB pieces apply only to eligible zero-indent simple-LTR
wrapped paragraphs. Completed rows are retained and the provisional tail is
reshaped with the next piece. Complex direction, mirrored characters, separators,
indent and unwrapped input retain whole-paragraph shaping. Long words/graphemes
can grow a piece; 32 KiB is not a universal memory bound. Borrowed native rows
are consumed synchronously and only numeric ranges escape their layout lifetime.

Two maintained diagnostics separate reference allocation from editor measurement:
`--accessible-row-oracle INPUT NEW_DIRECTORY` writes whole-paragraph native Pango
scalar/byte ranges and a style fingerprint in a separate process;
`--measure-accessible-rows INPUT ORACLE_DIRECTORY NEW_DIRECTORY` compares every
LINE range and returned byte through the actual GTKAccessibleText API. These
measurement commands require one normalized UTF-8 paragraph over 65,536 scalars.
They check current-source reads and native cursor movement while preparation is
pending, unchanged bytes/revision/selection/scroll, and native view release.

On GTK 4.22.4/Pango 1.57 with X11/Cairo and the AT-SPI backend, the same 15 MB
Unicode input and independent oracle pass all 150,000 rows before and after the
change. Whole-probe peak RSS falls from 1,120,704 to 303,708 KiB (about 1,094 to
297 MiB); after-close RSS falls from 1,035,668 to 221,488 KiB without allocator
trimming. LINE readiness takes 9.15 seconds before and 8.40 seconds after. The
new build paints in 56 ms, records native cursor round-trip dispatch of 80 ms
while waiting, and a maximum event-loop gap of 82 ms. Every-row verification
takes 487 ms; the slowest cached getter takes 53 microseconds. Memory includes
the input, reference records, runtime and independent logical worker in the
measured process; it excludes the separate reference-generating process.
This is direct API evidence, not external screen-reader or physical-key latency.

The 40,000-mark grapheme fixture passes all 1,000 exact ranges/bytes. The long-word
fixture passes all 2,213 exact ranges/bytes, but its native cursor dispatch takes
890 ms and maximum event-loop gap is 894 ms: semantic parity does not establish
responsiveness for that case. Its LINE readiness takes 1.82 seconds. The final production build also
passes the 125 stock-range, source edit/Undo, style invalidation, unsupported-tag,
preedit and pending-close comparisons. Native processes exit zero without
timeout and release their owned X servers. These focused cases do not establish
correctness for every script, font, spacing or arbitrary word-break context.

The private rendering experiment also consumes these exact maintained producer
fragments. Its 15 MB result retains all 150,000 native row metadata entries and
SHA-256 `2151d4bebdbb8474c7b57e001bc82c8ad6a754ab8cb7a0c28d9ee3e82e23ae91`,
with complete context and released native view. The built-in RTL middle and LTR
EOF raster controls pass. Its old verifier ignores the custom middle-input
environment variable; that run establishes only the built-in RTL case. Production
rendering integration, cooperative row cancellation, the long-word middle delay,
more native edit/IME/peer cases and Apple/Windows checks remain pending. Keep the
full shared-editor goal open.

Raw sources, binaries, input/oracles, receipts and helper scripts are retained in
`target/editor-handoff/gtk-accessible-shared-rows.tar.gz` (transfer separately;
SDK and Rust runtime dependencies are not bundled). SHA-256: e65e12174dcc58a91e93da8042fc3a211e609d353be58a08bd2b18749edc75ec.
Git carries the maintained implementation, diagnostics and this Mac goal. Leave
broad regressions and post-commit monitoring to the maintainer: `just checks-status`.

### Reduce simple-LTR native layout memory with chunked shaping — 2026-12-01

The private v20 experiment skips full bidi bookkeeping only when the paragraph
is LTR with no explicit/isolate context, RTL/Arabic-number types, paired brackets
or internal paragraph separators. The general path remains available. On the
15 MB input, automatic and forced-general runs produce the same host-local
SHA-256 over all 150,000 source row starts, 64-bit origins, ascents and predecessor
marks: `2151d4bebdbb8474c7b57e001bc82c8ad6a754ab8cb7a0c28d9ee3e82e23ae91`.
Observed whole-probe peak RSS falls from 1,609,592 to 1,166,940 KiB, but about
1 GiB RSS remains after close.

A separate diagnostic verifies the native view is released, records glibc
allocator state, then trims free pages after closure. RSS falls from 1,029,508
to 175,812 KiB; the allocator reports about 894 MB of free arena space before
trimming. The trim takes 88 ms. This identifies substantial freed-page retention
in this probe; it does not diagnose every allocation or introduce a production
allocator policy.

V23 avoids the large whole-paragraph glyph allocation for this simple-LTR case.
It shapes nominal 32 KiB pieces at whitespace/word boundaries, retains completed
rows and carries the last provisional row into the next piece. A piece grows
when necessary to make progress without treating a partial word/grapheme as a
complete paragraph; the nominal size is not an absolute bound for arbitrary
input. The context precondition requires a strong LTR character and zero indent;
other cases retain the general path. It also reserves projection storage and
uses per-line extents with 64-bit accumulation, without the unused global-extent
or iterator-height calculations.

The exact same 15 MB input still produces the metadata hash above, in 459 pieces.
Observed peak RSS is now 304,964 KiB (about 298 MiB), with 198,096 KiB after close
without trimming. Delivery including setup takes 8.49 seconds; first paint is
56 ms, EOF seek-to-paint 4 ms, and native cursor dispatch 20 ms during pending
work. The maximum measured event-loop gap is 48 ms. These remain whole Linux
probe observations, including input and runtime state, not net editor memory or
physical-key/typing latency.

Two seam controls compare chunked and whole-paragraph metadata: a long-word
fixture (2,213 rows) and a 40,000-mark grapheme fixture (1,000 rows). Both match
exactly. Three custom LTR middle views, a long-word middle view and a valid
combining-mark interior view also match stock in all native hits, strong/weak
cursor rectangles, source/caret and physical RGBA. EOF LTR, RTL and Arabic-number
bracket controls pass. The long-word middle replay takes 76.8 seconds overall;
semantic parity is not latency acceptance and its slow phase remains unassigned.
The first combining-mark setup reached EOF and was rejected as an invalid
interior case; its corrected interior replay passes. All successful native
processes exit zero without timeout and reap their X servers.

The maintained middle probe now accepts `HICKORY_TEST_MIDDLE_INPUT=PATH` and
retains the actual file path, byte count and SHA-256. The default fixture and
existing alignment/percentage controls remain available. No production rendering
or allocation path changes here. The large-memory probe runs without active AT;
large accessible LINE requests still need the shared chunked producer and their
own measurement. Before integrating, verify more scripts and
word-break contexts, font/spacing variations, cancellation and current-source
invalidation, native editing/IME/peers, and the unexplained long-word delay.
The complete workload/platform goal remains open.

Transfer ignored `target/editor-handoff/gtk-chunked-ltr-memory.tar.gz` separately
if needed; SHA-256
`04d255eab1d395b4276910290f0fdca3428eedab94cb69863534f587b8df3b71`.
It retains the exact v20/v23 adapters, diagnostic verifiers/binaries, raw results,
allocator XML, corpus files and build/run helpers. Build the archived v23 source
directly when continuing; SDK/plain Rust runtime dependencies are not bundled.
Git carries the diagnostic and Mac handoff. Broad regression monitoring remains
with the maintainer through `just checks-status`.

### Traverse native GTK rows once and measure the 15 MB line — 2026-12-01

The maintained accessible visual-row worker now walks Pango's borrowed line list
once, preserving copied scalar ranges and the existing source/style/lifetime
admission guards. It previously fetched each linked-list line by numeric index.
The focused native profile still matches all 125 stock comparisons, with six
balanced requests/releases and widget-gone rejection after close. This is the
production change in this checkpoint; the larger native rendering port remains
private.

The private port's first 15,000,000-byte Unicode replay did not deliver rows
within its 60-second driver deadline. The input has ten million scalars and
eleven million UTF-16 units; SHA-256 is
`ba21639bcc55e5ff5216a15bc67db87be1cb95c8c10940c4cbc40cfe949fe2e0`.
Indexed line retrieval occurred in two private row passes, and the port built
resolved glyph-run metadata even when no bracket pairs needed it. V17 walks the
line lists once, skips that unused pass and avoids re-shaping an unchanged
nonterminated paragraph merely to restore its text. The same input delivers
150,000 row records in 9.85 seconds including setup, but its old 32-bit global
origins overflow and correctly prevent layout admission.

V18 accumulates native per-line extents in 64-bit global origins and keeps local
GTK windows bounded. It delivers/adopts all 150,000 rows in 9.92 seconds, reaches
native phase at source 10,987,680 and integral global Y 2,342,002, preserves exact
source bytes, and ends with 11,202 mounted native scalars. First paint is 56 ms,
EOF seek-to-paint 7 ms, and native left/right cursor dispatch 23 ms while row work
is pending. The measured event-loop maximum gap is 48 ms. The midpoint quarter
alignment and EOF RTL controls retain exact raster/native geometry. These are
single-host observations, not controlled statistical speedup or broad parity.
The native API movement measurement is not physical-key or typing latency.

Memory remains a material gap. V18 whole-probe peak RSS is 1,608,984 KiB (about
1.53 GiB), and observed RSS after view closure remains 1,035,812 KiB. These include
input, runtime/font state, temporary analysis and allocator retention; they do
not establish a per-editor allocation or a leak diagnosis. The baseline peak
was 1,636,564 KiB. Its missing row count underflowed a private receipt field;
`delivered=false` and the terminal failure are authoritative. The corrected
measurement records zero rows when no delivery occurs. No large-input stock
raster oracle or large-line typing/IME/peer acceptance is claimed.

Two small held-job replays separately check safety. After an authored Q edit,
the original request delivers with `source=0, style=1, accepted=0`; the edited
source remains exact. After native closure, the view is already gone while the
worker is held, delivery reports `widget-gone`, and that exact request releases.
Both terminal exits are zero, without timeout, and reap their X servers. The
private workload drivers also reap their X servers; v16 exits one on its own
60-second deadline, while v17/v18 exit zero as measurement drivers. V17's exit
zero does not override its explicit unusable-context result.

Before integrating the private host, reduce/attribute its memory cost, bound
obsolete work, finish wide-coordinate arithmetic and ascent validation, and
verify native editing, selection/scroll intent, styles, rich content and peers.
The full required workloads and platforms remain open. Transfer ignored
`target/editor-handoff/gtk-native-large-rows-and-lifetime.tar.gz` separately;
SHA-256 `9c143d4a155a5f64672aae6709c1647a66b5a9ced536cc8a515306a5e54ff401`.
It retains exact adapters/verifiers/binaries, the input, failed and passing
receipts, held-job identities and build/run/audit helpers. GTK SDK/plain Rust
runtime dependencies are not bundled. Git carries the maintained traversal fix
and Mac handoff. Broad regression monitoring stays with the maintainer through
`just checks-status`.

### Carry native row phase and compare aligned GTK cursors — 2026-12-01

The maintained interior probe now accepts `HICKORY_TEST_MIDDLE_YALIGN=0..1`
(default 0) and records native strong/weak cursor rectangles relative to the
viewport. It asserts those independently of the sixteen source hits and physical
RGBA. The earlier v11 candidate at quarter alignment passes hits but fails cursor
rectangles and differs by two pixels: one black caret endpoint is missing at the
top and one is added at the bottom. Keeping this negative prevents a coarse hit
grid from accepting a displaced native caret.

The private v12 visible-caret extension and v13 caret-based rendering anchor
exposed a second distinction. V13 can match the entire three-quarter raster
while still failing a native hit test. A text-only GSK translation cannot
establish native layout parity. These candidates remain failed controls.

The v14 experiment removes the text-phase snapshot override. Its zero-size,
zero-source prefix carries a rise equal to the full native row ascent plus the
omitted row's Pango-unit phase. This adjusts the first mounted row's native
height, so subsequent native text, cursor and hit geometry share that phase.
It retains a visible authored caret at its existing viewport inset during row
reconciliation. All four midpoint alignments (0/.25/.5/.75), a 33-percent quarter
position, four EOF controls and the accessible visual profile pass. However,
the 90-percent three-quarter position still differs by 1,982 pixels in one text
row despite matching cursor rectangles and all source hits.

V15 retains native phase and adds a separate text-baseline precision experiment.
For each supported text node, it rounds the baseline as a float at the full
paragraph's integral Y origin and converts it back to local coordinates. It
carries no uniform text translation. This fixes the single-row raster mismatch
at integral origin 38,816. The final maintained probe passes all four midpoint
alignments and the 90-percent three-quarter case with exact source, caret,
strong/weak rectangles, sixteen native hits and zero differing pixels. An EOF
RTL control passes exact raster/geometry, and accessibility passes all 125 stock
comparisons, six balanced worker requests/releases and widget-gone rejection
after close. All seven final v15 native processes exit zero without timeout and
reap their X servers. This is scoped plain X11/Cairo evidence, not general
floating-point or platform acceptance.

No production host changed. Before integrating, check the first mounted row,
font fallback/scales/spacing, arbitrary render wrappers, prefix ascent measurement
and arithmetic bounds, mixed paragraphs, selection/scroll intent, source/style
invalidation and close. Retire or guard cached rendering during native drafts,
preedit and peer changes, and measure row-worker/scene memory and latency on the
required workloads. The full cross-platform goal remains open. The maintained
changes here extend the diagnostic; the native-layout mechanism is still private.

Transfer ignored `target/editor-handoff/gtk-native-phase-and-precision.tar.gz`
separately if needed; SHA-256
`5a1826c745527263203ce1b7e338766db13c11e158cab304eecb37cdabce43f8`.
It retains v12–v15 adapters/binaries, verifier variants, raw passing and failing
scenes/PNGs/state, and build/run/audit helpers. Existing Linux GTK SDK/plain Rust
dependencies are not bundled. Git carries this diagnostic and Mac handoff,
not the ignored archive. Broad regression monitoring remains with the maintainer
through `just checks-status`.

### Preserve the authored top caret when native GTK rows arrive — 2026-12-01

The private v11 port now passes the maintained interior probe at 10/33/50/67/90
percent. Each run preserves the collapsed authored caret, all sixteen stock
source hits, source bytes and exact physical RGBA (zero differing pixels).
The maintained diagnostic now allows up to five seconds for background rows to
reach the independently observed stock hit grid, records readiness polls, and
checks that the authored caret is unchanged. It never reissues the scroll or
moves the caret during this wait. Exact raster remains a separate assertion.
The old v7 candidate still fails the same updated diagnostic with 35,529 differing
pixels, so the readiness allowance does not turn that defect into a pass.

Tracing the native adjustment identified the error more precisely than a phase
constant. Stock finished at adjustment/caret Y 23,281/23,281. The previous port
finished at 3,088/3,089. A captured native stack resolves the adjustment write to
Hickory's `apply_viewport` through `synchronize_scroll`, rather than a later stock
GTK scroll. Row delivery occurred after native caret placement: reprojection
retained the provisional display-line start with a fifteen-pixel inset, which
landed on the preceding corrected row. Waiting for an initial painted frame
alone did not fix it.

The v11 prototype preserves the selected authored character when a collapsed
native caret is exactly at the viewport top during row reconciliation. Other
reading anchors remain on the existing path. It also retries native-row
preparation after width allocation and derives interior text phase from a
visible source row's global Pango origin and local native rectangle, using
Pango pixel rounding. Rounded/floored omitted-origin-only and earlier anchor
experiments remain archived failures; do not substitute them for this behavior.

The five final interior runs use zero or one readiness poll. EOF RTL and
Arabic-numeral-before-bracket controls also pass strict raster/geometry, and the
accessible visual profile passes all 125 stock comparisons with six balanced
worker requests/releases and widget-gone rejection after close. All eight v11
native processes exit zero without timeout and reap their X servers. The v7
negative exits one without timeout and also reaps its X server. These are plain
X11/Cairo, fixed-font scoped results; no production rendering path changed.

Before integrating, verify non-top caret/selection reading anchors, user scrolling
while the cache arrives, resize/style/source invalidation, general paragraphs,
font/scale/spacing, IME and peers. The full platform and large-workload goal
remains open. The diagnostic change is maintained in `gtk-host.md`; private host
changes still need explained owning fragments and focused integration checks.

Transfer ignored `target/editor-handoff/gtk-interior-caret-anchor.tar.gz`
separately if needed; SHA-256
`44b257b3bd89884710c0277770e33b7a68e08c7d5f47273fa27ffcf0e32a782e`.
It retains v8–v11 sources/binaries, stack and scroll observations, private probes,
final passing and negative receipts, a v7-to-v11 review diff and build/run/audit
helpers. Existing GTK SDK/plain Rust dependencies are not bundled. Git carries
the updated diagnostic and Mac handoff, not this Linux archive. Leave broad
regression monitoring to the maintainer through `just checks-status`.

### Reproduce interior GTK geometry after a painted frame — 2026-12-01

The maintained verifier now exposes `--wrapped-middle-only NEW_DIRECTORY`.
It gives stock GTK the complete 186,014-unit Unicode/CRLF paragraph and reveals
an interior source position in Hickory. A matching bracket remains beyond the
mounted tail. It samples sixteen native source hits and captures the physical
parent viewport, full scene, actual source bounds and comparison before asserting.
`HICKORY_TEST_MIDDLE_PERCENT=10..90` selects the position (default 50). This
opt-in diagnostic does not require the prototype's hidden prefix or cache;
it leaves broad regression selection unchanged.

At the default position the unchanged shipping adapter fails the hit grid and
has 52,948 differing pixels. The current private v7 port matches the hit grid but
still has 35,529 differing pixels after settling and waiting for a painted window
frame. The 10-percent control, whose mounted window starts at source zero,
passes both with zero differing pixels. All three final native processes exit
without timeout and reap their X servers; the default shipping/port cases exit
one and the source-zero control exits zero. A diagnostic that exposes an actual
product gap must retain its failing result.

Keep earlier experiments scoped. The v5 midpoint's hit grid matched but 21,827
pixels differed. A v6 candidate extended text-phase adjustment beyond EOF using
the rounded omitted row origin; it passed one midpoint replay but failed other
positions. A v7 candidate used the floored origin and passed five shorter private
replays (10/33/50/67/90 percent) and EOF RTL/bracket controls. Adding independent
settling and painted-frame readiness then exposed the retained interior failure.
Those earlier passes do not establish stable interior parity. Early attempts to
capture an unavailable window scene were driver failures, not raster results.
The final maintained probe samples geometry after frame readiness.

The next rendering change must reconcile the native reading/scroll position
with the whole-paragraph fractional row origin through asynchronous settling.
Do not replace the EOF phase formula solely on the earlier one-point evidence.
Keep the bracket-context, style, general paragraph, lifetime, IME, peer and
native-platform requirements open. Only the diagnostic is maintained here;
no production rendering path changed and the full goal remains active.

Exact sources, final verifier copies, private v5/v6/v7 binaries, passing and
failing controls, physical scenes/images and helpers are retained separately in
ignored `target/editor-handoff/gtk-middle-window-phase.tar.gz`, SHA-256
`369f948e226635d530f3ea0006b658fff22ee50164355b6ed75d396628af161c`.
Use the final maintained verifier on a prepared X11/Cairo host with the existing
SDK/plain Rust library; those dependencies are not bundled. Transfer this archive
separately if needed. Git carries the diagnostic and Mac goal. Broad regression
monitoring stays with the maintainer: `just checks-status`.

### Sweep active brackets and reuse Pango direction — 2026-12-01

The v5 private GTK port removes the v4 per-row scan of every matched bracket.
Sorted opener events enter an active map once, closer events remove them once,
and each row serializes its active context in authored order. Retained bracket
prefix payload has a one-MiB admission budget; exceeding it marks the context
incomplete instead of publishing partial context. This budget is a safe refusal,
not proof that all required large documents are supported.

The candidate also removes its separate hand-derived numeric predecessor for
bracket resolution. It reads the opener's resolved embedding-level parity from
the actual whole-paragraph Pango glyph items and carries that direction beside
the zero-size opener. The existing boundary weak-character predecessor remains
separate. This uses the same native paragraph analysis that supplies row starts;
it avoids treating the last strong letter as sufficient N0 context.

All six prior bracket cases pass strict physical RGBA with zero differing pixels,
whole rows, native pointer source, twelve-point grid and dedicated bracket target.
Three additional private fixtures pass the same gates: 6,001 matched pairs, depth
63 and depth 64. All nine replays then pass prefix insertion/caret, exact Undo,
raw Unicode/CRLF Copy, full deletion with no residual native controls, and
full-selection Undo/Copy. Every native process exits zero without timeout and
reaps its X server. This is scoped plain X11/Cairo evidence; it does not measure
worker latency or whole-process memory and is not a general complexity proof.

No production adapter changed. Next verify retained prefix cost and cancellation
on adversarial input, incomplete mounted slices, resolved preceding brackets,
embedding/isolate crossings, native style changes and accessibility geometry
with bracket metadata active. The paragraph phase, font/scale, IME, peer and
platform requirements remain open. Integrate only through the owning literate
mechanisms, preserving the current transactional source and accessibility paths.

Exact v5 adapter, verifier variants, binaries, nine receipts and sweep/link/run
helpers are preserved in ignored
`target/editor-handoff/gtk-native-bracket-sweep.tar.gz`, SHA-256
`6775c2de6e30b50aa93e1c63cd9a55b3f2874251494a458f1830d8100b10610e`.
It requires the existing Linux GTK SDK and plain Rust library. The load verifier
uses `HICKORY_TEST_BRACKET_LOAD=pairs`, `depth63` or `depth64`, with
`HICKORY_TEST_PREFIX_EDITS=1`, context `implicit-bracket` and the physical-raster
flag. Standard contexts use the prefix verifier. Transfer the archive separately
if needed; Git carries this evidence and the Mac continuation goal. Broad checks
remain with the maintainer through `just checks-status`.

### Carry inferred omitted brackets in the GTK prototype — 2026-12-01

The current-host private prototype now discovers paired brackets from the actual
paragraph using FriBidi bracket identities. It matches them in each isolating
run sequence at the same explicit embedding level, then carries openers whose
matching closer remains in the mounted slice. These controls retain duplicate
source positions. The owned, noneditable context tag sets font size zero, keeping
bidi input present without visible glyphs or advance. No fixture-specific forced
opener is used. The source-to-native boundary rules and transactional source
publication remain those of the current host.

The first inferred version fixes the original bracket failure and passes nested,
Unicode, already-closed-pair and numeric-body controls, but still fails the
Arabic-numeral-before-opener control with 546 different pixels. Its predecessor
was the last strong letter, which does not represent the numeric context used
by bracket resolution. The revised v4 candidate maintains a separate numeric
predecessor for bracket prefixes, while keeping the existing strong predecessor
for the boundary's weak-character context.

All six v4 bracket cases now pass strict whole-row, pointer, twelve-point grid,
dedicated bracket target, zero-prefix-advance and physical RGBA comparisons,
with zero differing pixels. Each then passes native insertion at the first
source character after the prefix, exact insertion Undo, raw Unicode/CRLF Copy,
Select All/Backspace with an empty native buffer, and full-selection Undo/Copy.
The v4 accessible visual profile also passes all 125 stock comparisons, six
balanced worker requests/releases and widget-gone rejection after native close.
These are plain X11/Cairo scoped prototype results. All seven v4 native processes
exit zero without timeout and reap their X servers.

Do not call general paired-bracket handling complete yet. The private algorithm
rescans matched pairs at each row and retains prefix strings per row; bound its
cost before using it on adversarial bracket-heavy documents. Check bracket-depth
overflow, resolved preceding brackets, NSMs and numbers across run boundaries,
explicit embedding/isolate crossings, partial slices that omit closers, font
fallback and accessibility geometry while bracket prefixes are active. Preserve
the pending style, paragraph-position, lifetime, IME and peer checks. The earlier
failing receipts remain useful controls; no production adapter changed here.

Transfer ignored `target/editor-handoff/gtk-inferred-bracket-context.tar.gz`
separately if resuming the Linux prototype elsewhere; SHA-256
`a72ea7a7707691e9ca477bc5ab493887fe0c4669d86efefe445e6ab609b57284`.
It retains v3/v4 adapters and binaries, private verifier, raw passing/failing
receipts and inference/link/run/audit helpers. Existing GTK SDK and plain Rust
library dependencies are not bundled. For v4 edit replays use
`HICKORY_TEST_PREFIX_EDITS=1`, the context receipt helper and
`--wrapped-eof-physical-raster-only` with each recorded bracket context.
The Mac-native procedure and full cross-platform goal above remain outstanding;
Git push transfers this handoff, not the ignored Linux archive. Broad regression
monitoring stays with the maintainer: `just checks-status`.

### Verify current-host prefix edits and expose the bracket gap — 2026-12-01

A focused private verifier built against the current v2 GTK port exercises the
synthetic context prefix directly. LTR and RTL runs both pass strict pre-edit
physical raster parity, then insert Q at the first authored character after the
prefix. LTR uses source head 91,605, RTL 91,611; each has two zero-source controls
and moves the source caret by exactly one. Undo restores exact authored bytes.
Native keyboard Select All/Copy preserves the full Unicode/CRLF source; native
Backspace empties both source and native buffer. Undo restores the source and
full directed selection, and Copy remains byte-exact. These native actions prove
this scoped current-host integration; they do not establish system IME or peer
editing while the prefix is active. The insertion uses GtkTextView's native
insert-at-cursor signal; full selection, clipboard and deletion use X11 keys.

A separate `implicit-bracket` physical replay fails as expected from the missing
paired-bracket context mechanism. General rows, pointer and twelve-point grid
match, but the dedicated bracket target differs and 546 pixels differ. This is
an outstanding product requirement. Do not infer correctness from the general
hit grid or restore the older fixture-specific forced opener. The next layout
work must preserve omitted paired-bracket context using actual paragraph
analysis, then verify that mechanism with the independent stock target. Keep
the pending styles/paragraphs, lifetime, IME, peers and other platform checks
from the preceding port record. No production adapter changed in this checkpoint.

All three native processes terminate without timeout and reap their X servers;
LTR/RTL exit zero and the bracket replay exits one. The exact private verifier,
adapter, binary, raw captures and runner/link helpers are retained separately in
ignored `target/editor-handoff/gtk-current-host-prefix-checks.tar.gz`, SHA-256
`2d980446a6390e56d994b7b7eb0eeca32a5917b09725740d48ad052ce50b1e52`.
Reproduce the edit assertions with `HICKORY_TEST_PREFIX_EDITS=1` and the archived
context runner, `--wrapped-eof-physical-raster-only`, context `ltr` or `rtl`.
Run context `implicit-bracket` without that variable for the failing control.
The archive requires the existing Linux GTK SDK and plain Rust library. Transfer
it separately if needed; Git contains this record and the Mac goal. The overall
shared-editor goal remains open. Broad checks stay with the maintainer through
`just checks-status`.

### Resume the current-host GTK layout port — 2026-12-01

The private port now applies the earlier row/context/text-phase mechanism to
`dc242c69a` while retaining its transactional edits and accessibility workers.
Canonical source-to-native lookups skip the zero-source prefix; native-to-source
lookups keep its repeated source offsets. An owned editable-only context tag is
accepted by the row-style guards without admitting arbitrary user tags.

The first port passes strict LTR and RTL physical viewport raster comparisons
with zero differing pixels. The revised v2 port passes strict RTL raster and
all 125 accessible granularity comparisons, including row-cache invalidation and
close-pending rejection. Its independent audit reports balanced worker requests
and releases. The oversized backward word-drag profile passes stock/embedded
selection, Copy/Cut/Undo and raw range restoration in 66.97 seconds, exit zero,
without timeout. A first attempt used a 30-second wrapper for two 30-second
gestures and terminated during the stock phase; retain that incomplete receipt.
These are plain X11/Cairo prototype results, not a shipped rendering fix.

The newer prefix-edit checkpoint above now covers insertion at the synthetic
prefix, Select All/delete, history restoration and raw clipboard bytes. Before
maintaining this port, exercise accessibility geometry with the prefix,
stale/source/close workers, IME and optional peers. Resolve nonzero indentation/paragraph spacing,
CSS margins, general positions and paragraphs, paired brackets across omitted
text, arbitrary render wrappers, fonts/scales and selection painting. The
current automatic text-phase calculation is limited to an EOF slice of a cache
covering the whole source. Do not declare the GTK requirement complete or copy
the older adapter over the newer draft/commit implementation.

Private sources, exact v1/v2 receipts, the v2 binary and port/build/run helpers
are preserved separately in ignored
`target/editor-handoff/gtk-current-host-port-v2.tar.gz` (SHA-256
`0bb42abe20e127c402edd9cd0d39bc076b49a8510d2362c8070f64b14cd06394`).
Git push transfers this handoff and maintained code; transfer this Linux-only
archive separately if continuing the prototype elsewhere. It uses the existing
GTK SDK and plain Rust library, which are not bundled. On the Mac, begin with
the native Apple procedure above; Linux prototype receipts do not establish
Apple or Windows behavior. The overall cross-platform goal remains open.

### Separate native wrapped-row raster correction from widget movement — 2026-12-01

Full-goal review confirms an important remaining Linux requirement: native
oversized wrapped-paragraph layout is still not integrated in the shipping GTK
adapter. Accessible LINE parity does not establish rendered-row or hit-test
parity. A current `4c6659303` adapter replay of the LTR EOF case fails global
rows, pointer source and the 12-point native hit grid, with 50,137 different
pixels in the new physical capture. This is an unfixed product requirement,
not an intentional difference or a passing negative product test.

The maintained verifier adds
`--wrapped-eof-physical-raster-only CONTEXT NEW_DIRECTORY`. It snapshots the
owning window and clips the fixed scrolled-window viewport rather than relying
on a widget-local paintable that can normalize allocation transforms. It retains
native scenes, exact crop origin and separate raster/hit-test coordinate-space
metadata. Existing context/range and strict RGBA gates remain active. A private
stock-versus-stock control passes all gates and has zero different pixels;
its second capture is explicitly a stock control, not Hickory acceptance.

A separate, older native-row-cache/prefix-context candidate was relinked with
the current ffi-only Rust library for a focused rendering experiment. No such
layout code was copied into the shipping adapter. Whole-widget fractional
translation aligns text but moves the native caret/background too: the corrected
RTL offset leaves 547 different pixels, comprising the bottom edge and caret.
A private GSK snapshot walker instead translates text nodes while retaining the
native background, caret, clip and widget allocations. With a manual RTL offset
it matches the whole viewport exactly. Its handled scene shapes are limited;
this is not an arbitrary GSK-scene or style solution.

The final private variant derives the offset from the omitted-row Pango origin
and the difference between full/native-slice integer heights. GTK rounds each
paragraph's height separately: rounding one combined Pango layout gave the wrong
full height, 25,826 pixels, and failed with 37,777 differing pixels. Separately
measuring/rounding the oversized paragraph and terminal empty paragraph gives
25,827 and the correct correction. No reference screenshot or fixture offset
constant is used in the final automatic calculation.

| Candidate case | Omitted origin px | Full / slice height px | Derived text offset px | Different pixels |
| --- | ---: | ---: | ---: | ---: |
| LTR | 22,768.6953125 | 25,827 / 3,058 | -0.3046875 | 0 |
| Strong RTL with Latin suffix | 22,768.6953125 | 25,827 / 3,058 | -0.3046875 | 0 |
| RTL numeric body | 16,420.697265625 | 19,417 / 2,996 | -0.302734375 | 0 |

All three candidate runs pass the global row, native pointer-source, 12-point hit
grid, zero-advance prefix and strict physical RGBA gates, including the native
caret. The zero-text-offset control still passes geometry but fails raster with
31,724 different pixels. All eleven archived principal runs terminate without
timeout and reap their X servers: scoped candidates/stock control exit zero;
shipping and deliberately incorrect rendering candidates exit one as recorded.
Images and native scenes were inspected, and an independent PNG-byte audit
reproduces every recorded pixel count.

Keep the distinction between this prototype and a product fix. It is a plain
X11/Cairo, fixed-font, single oversized paragraph at EOF experiment. The automatic
calculation currently requires a cache covering source zero through EOF and a
slice ending at EOF; these are not a complete general-paragraph admission policy.
The walker handles observed container/transform/clip/text nodes and does not
cover arbitrary wrappers. The
old prefix-context candidate is not the current transaction/accessibility host.
Port and verify the layout cache/context/rendering mechanism in current owning
source before calling the GTK gap fixed. Extend to general document positions,
paragraphs, brackets, native tags/fonts/scales, selection painting, geometry,
editing/IME/peers and capability-arrival/lifetime checks. Existing hit grids are
native widget-local queries, not a new transformed physical-pointer acceptance
claim. Other required platforms remain in the full goal above.

Transfer ignored `target/editor-handoff/gtk-text-only-row-phase.tar.gz`
separately (167 payloads; SHA-256
`3aa70e1e57823dce5e3a1589af31e85bd41acfd39b977805330a4901347d5ed8`).
It retains current oracle/source and its stock-only control, exact private
candidates, both Rust libraries, raw scenes/PNGs/state, failed derivations,
summary/auditor, source-generation/link/runner helpers and inspected GTK source.
Dependencies are not bundled. The current oracle uses its flag above with
`CONTEXT=ltr` on a prepared Linux X11 host. The private final candidate uses
`HICKORY_NATIVE_TEXT_PHASE=auto HICKORY_NATIVE_PREFIX_RISE=0` with the archived
`hickory-gtk-context-receipt.py` helper and `--wrapped-eof-raster-only`; these
prototype settings are not application preferences. Audit archived named runs
from the extraction root with `python3 helpers/hickory-audit-text-phase.py`.
The overall goal remains open. Broad regressions and post-commit monitoring stay
with the maintainer: `just checks-status`.

### Keep cancellation final after GTK language reversion — 2026-12-01

The maintained `--accessibility-language-cancel INPUT NEW_DIRECTORY` witness
changes the Pango context language during an actual oversized Pango call, then
reverts it without pumping GTK between the two logical queries. It uses the
15 MB Unicode fixture, keeps committed GetText readable and requires unfinished
WORD queries to refuse. The callback diagnostics now expose source, index,
language and cancellation predicates separately; their acceptance conditions
remain unchanged.

Both full and ffi-only GTK builds pass the C → fr → C round trip on private
X11/Cairo. At the abandoned job's delivery, source=1, index=1 and language=1 have
all returned, but cancelled=1 and admitted=0. Its partial-result capacities are
zero. Fresh work then reports admitted=1/cancelled=0 and matches a mounted stock
prefix's first WORD: scalar range 0..7, including the trailing space after the
bee (11 UTF-8 bytes). Native source revision, authored bytes, collapsed head
selection and reading origin remain unchanged. Both requests are released before
the external driver acknowledges completion. These are API-level context-language
checks, not system IME, locale selection, arbitrary languages, nonzero reading
positions or screen-reader acceptance.

The private noncooperative control ignores the token. Its source/index/language
also return, and it admits the abandoned request with all three matching.
Its native first-WORD/source checks still exit zero; the strict cancellation
audit exits 1 with `Cancelled request admitted after language reversion`, as
expected. This exposes the specific race that ordinary stale-source checks do
not exercise. The control driver records the expected audit failure and allows
the native witness to finish rather than reporting an artificial timeout.

The rebuilt full host also passes the physical-X11-key source-cancellation
replay and its strict Pango-entry, current-text/LINE, source/selection and balanced
release audit. The rebuilt plain host passes the existing 100-comparison logical
profile, including immediate reuse of already-complete cached boundaries after
language reversion, shared payload/edit/Undo, split/join and retained bytes after
close. This distinguishes that valid ready cache from the new unfinished,
cancelled-job case. Every final native process exits zero without timeout and
its owned X server is reaped. Pango remains noninterruptible; no cancellation-
latency, CPU, memory-ceiling or other-platform acceptance claim is added.

Transfer ignored `target/editor-handoff/gtk-language-cancellation.tar.gz`
separately (63 payloads; SHA-256
`b9706e4fc9950650300d762ec27de507eeae37607cb9225b5d665f40e3300dde`).
It retains exact final/control source and probes, both Rust libraries, the input,
raw predicate/state/capture receipts and replay/audit/build helpers. SDK
dependencies are not bundled. With the recorded Linux paths, run
`python3 helpers/hickory-run-language-cancel.py BINARY INPUT NEW_DIRECTORY`, then
`python3 helpers/hickory-audit-language-cancel.py NEW_DIRECTORY`.
The negative control adds `negative` to its driver command and intentionally
fails the strict auditor. Continue the native Mac/Windows plan above. The full
shared-editor goal remains open. Leave broad regressions and post-commit
monitoring to the maintainer: `just checks-status`.

### Cancel obsolete GTK logical collection without publishing partial results — 2026-12-01

Logical requests now own one-way shared atomic cancellation tokens. GTK requests
cancellation when the active source/index/language no longer matches, and before
editor destruction. The worker polls between stages/paragraphs, after Pango and
every 1,024 collected flags. A cancelled request discards its entire partial
result; no partial logical index becomes ready. Source/language/index identity
and provisional-edit admission guards remain authoritative. Keep one logical
worker in flight; this does not add competing workers or cancel the independent
current-text/visual-row capabilities.

Cancellation is cooperative. Pango boundary analysis and text/index construction
are not interrupted. In the focused 15 MB full/plain real-X11-key replays,
cancellation is requested during the actual Pango call, which continues for
about one second. Real input, after-paint capture, exact current GetText and
unwrapped LINE all occur before that call returns. Afterward the worker reports
zero partial-result capacities, its obsolete source is rejected and the latest
source is fully admitted. These zero counters describe the discarded result,
not task-held input allocations or a process-memory/CPU budget.

The final drivers synchronize key dispatch or native close at a traced oversized
Pango entry. They retain the original requirement that current text/rows become
available during that in-flight computation. Initial v1 native live runs exited
zero, but their older external audit failed because cancellation stopped the
worker before the later current-text read. Those initial wrapper failures are
retained, not counted as complete passing replays. Synchronizing at actual Pango
entry tests the noninterruptible case without an artificial worker barrier or
relaxing the timing assertion.

Final full/plain live audits pair three queued/released requests each. In the
full close handshake, cancellation occurs during Pango, both native weak roots
expire before Pango returns, the late task sees widget-gone, and its sole request
is released. The final full separator-logical profile passes 1,364 stock
comparisons and edit/language/lifetime guards. Plain bitmap-gap and sparse-cursor
profiles pass 156 stock comparisons each plus the same guards. All final native
processes exit zero without timeout and owned X servers are reaped.

A private control ignores the cancellation flag. Its native live replay still
exits zero because source admission independently rejects the obsolete result;
the new cancellation audit correctly exits 1 with `Worker ignored its
cancellation token`. This distinguishes cooperative work abandonment from the
existing source-safety guarantee. Cancellation of Pango itself, other worker
kinds, sustained-edit scheduling/memory, arbitrary native tags and broader native
geometry/IME/platform behavior remain open. The full shared-editor goal is not
complete.

Transfer ignored `target/editor-handoff/gtk-logical-cancellation.tar.gz`
separately (114 payloads; SHA-256
`5b8de49c105f17c12d90dde5e9a0516325ea168716177df5fda57af9d4e9b96a`).
It retains final/control/prototype source and executables, both Rust libraries,
input, raw native state/captures, initial wrapper failures and replay/audit/build
helpers. Dependencies are not bundled. With the recorded Linux GTK/X11 paths,
run `python3 helpers/hickory-run-logical-cancel-live.py BINARY INPUT NEW_DIRECTORY`
or `python3 helpers/hickory-run-logical-cancel-close.py BINARY INPUT NEW_DIRECTORY`,
then `python3 helpers/hickory-audit-logical-cancel.py NEW_DIRECTORY`.
Continue the native Mac/Windows plan above. Broad regressions and post-commit
status monitoring remain with the maintainer: `just checks-status`.

### Measure whole-probe GTK cache memory on the four workloads — 2026-12-01

The maintained native verifier now provides
`--measure-accessible-cache INPUT NEW_DIRECTORY` on Linux GTK 4.22+. It records
input size/hash, three admitted GetText samples, process RSS and cumulative
high-water RSS from `/proc/self/status`, then prefix edit/Undo dispatch,
through-ready time and requested 5 ms heartbeat intervals. It requires exact
current normalized text, rejection of cold obsolete text, unchanged source
selection/reading position for reads, and exact authored source after editing.
It retains ready/undone native screenshots. This focused command complements
the existing open/seek/type/scroll/resize benchmark; it does not replace it.

All five sequential ffi-only runs on private X11/Cairo exit zero without timeout
and reap their owned X servers. The 128-copy Blazor fixture is verified byte-for-
byte against 128 repetitions of the actual current 238,105-byte README. Raw
input/binary hashes, source, receipts and audited summary are retained.

| Input/implementation | Bytes | Initial-ready HWM KiB | Prefix-edit HWM KiB | Undo HWM KiB |
| --- | ---: | ---: | ---: | ---: |
| Unicode, dense baseline `dd95c4393` | 15,000,000 | 359,100 | 367,556 | 374,228 |
| Unicode, adaptive cursor index `7b6f3d1f0` | 15,000,000 | 294,584 | 303,000 | 318,016 |
| Actual Blazor, adaptive | 238,105 | 149,836 | 149,836 | 149,836 |
| Blazor ×128, adaptive | 30,477,440 | 335,628 | 344,076 | 345,400 |
| Million CRLF rows, adaptive | 16,000,000 | 249,552 | 257,780 | 258,764 |

HWM means process high-water RSS at that sample, including earlier phases;
it is not a reset per-phase peak or net editor allocation. Source/oracle strings,
GTK/Pango, captures, source verification and allocator behavior contribute.
Samples precede the following authored-source check and final undone capture;
do not claim the Undo number is a post-teardown process maximum. The baseline
adapter differs from `dd95c4393` only by a capacity diagnostic and uses exactly
the same maintained verifier/input and Rust library as the adaptive run. These
single paired observations support lower process high-water RSS at the measured
phases, not a universal memory ceiling or repeated-trial speedup.

Admitted initial GetText samples are 2–13 µs across the adaptive workloads.
Prefix-edit/Undo through-ready times are 4.326/4.494 ms for actual Blazor,
108.909/112.165 ms for ×128, 48.497/45.313 ms for million rows, and
1,182.373/1,197.116 ms for the Unicode line. Largest recorded requested-heartbeat
intervals are 4.326/4.364, 5.521/5.709, 5.596/5.830 and 6.723/5.915 ms respectively.
The 4.326 ms Blazor prefix phase has zero timer callbacks: its interval is the
whole phase, not an observed heartbeat period. The audit explicitly permits
that sub-5 ms case rather than treating zero ticks as a failed sample.
These are native API actions and readiness observations, not physical-key, IME,
frame-budget or p95 evidence. No production adapter behavior changed here.

Transfer ignored `target/editor-handoff/gtk-cursor-process-memory.tar.gz`
separately (49 payloads; SHA-256
`f47495a21916c01b2bfcc26d7462fb8197f3fdd515c87295c91ac8e1e3e0b679`).
It includes final/baseline probes and source, the ffi-only Rust library, exact
inputs, raw receipts/screenshots, summary and runner/auditor/link helpers.
GTK SDK dependencies are not bundled. From an extraction root with the recorded
Linux paths, use `python3 helpers/hickory-run-cache-memory.py BINARY INPUT NEW_DIRECTORY`
and `python3 helpers/hickory-audit-cache-memory.py` for the archived named runs.
The native command is repeatable on a prepared Linux host; Apple/Windows checks
still follow the host plan above. Cancellation, memory under sustained edits,
arbitrary native-tag geometry and other explicit gaps remain open. Keep the
full shared-editor goal active. Use `just checks-status` for post-commit status;
broad regressions were not run or monitored here.

### Compact GTK logical cursor indexes without scanning combining runs — 2026-12-01

The maintained logical payload now stores dense cursor boundaries as one bit per
scalar position plus a sorted index of nonempty 64-bit blocks. A CHARACTER query
checks the remaining bits in its current block, then binary-searches the nonempty
block index. It does not linearly scan a long combining span on GTK. On the
worker, switch to a sorted 32-bit offset list when that retained representation
is cheaper, releasing both bitmap allocations. Word/sentence indexes and U+2029
partition clamps retain their existing behavior. Preparation and temporary Pango
attribute storage remain background work, not a claimed memory ceiling.

A trace-only instrumented baseline from `dd95c4393` retains 67,108,864 bytes of
cursor-vector capacity on the 15 MB Unicode fixture. Final full and ffi-only
probes retain 2,298,584 bytes each: a 96.57% reduction in this cursor index.
These counters measure vector capacities, excluding source/display allocations,
word/sentence indexes, sparse byte checkpoints, temporary Pango attributes,
allocator overhead and whole-process RSS. Do not present this reduction as a
process-memory or peak-memory result. The baseline's only adapter change is the
matching diagnostic counter; it uses the same live replay and input hash.

The new `--accessibility-cursor-gaps-only DIRECTORY` profile mixes ASCII padding
with 1,025-mark graphemes, retaining a bitmap with empty blocks to jump over.
`--accessibility-cursor-sparse-only DIRECTORY` omits that padding to select the
sparse list. Final full/plain builds pass 156 stock text/range comparisons per
profile (624 total), plus prefix shared-payload/Undo, internal edit, split/join,
language-cache reversion, retained bytes after native close and fixed reading
position. The initial cursor-index capacities are 10,280 bytes for the mixed
bitmap case and 516 bytes for the sparse case. A missing-block-successor negative
control exits 1 with 21 CHARACTER mismatches, without timeout. The first v1
combining-only profiles matched all 156 ranges but failed a later test setup
that searched for the absent word `Word`; the final split setup selects `A` for
these corpora. Those initial runs are not complete passing profiles.

The mixed fixture is 139,610 bytes, SHA-256
`ad88178a3c405490f8dc1fef7cd890fd3829581652f46c985eb47755dd31255f`;
the sparse fixture is 131,354 bytes, SHA-256
`f59911668b3bd151f568fa1e89a1db577cbfbb9c790eca56dff0a43dda6ea716`.
The final full separator-logical profile also passes all 1,364 stock comparisons
and its source/language/edit/lifetime guards. Final full/plain real-X11-key
profiles keep input, native paint, current text and unwrapped LINE available
during obsolete logical analysis; LINE is ready at 56.258/56.131 ms versus
1,172.163/1,157.611 ms until worker completion. Stale source is rejected and latest
source admitted. These are individual observations, not p95 or speedup claims.
The final full pending-logical-worker close handshake passes. All final native
processes terminate without timeout and owned X servers are reaped.

Ignored `target/editor-handoff/gtk-cursor-bitmap.tar.gz` retains 129 payloads:
final/baseline/control/prototype source and probes, both Rust libraries, inputs,
raw results/captures, summary and replay/audit/build helpers. SHA-256:
`ce67340fd83bbd0fcf9a705ace52d442b4af7a36adfba9c8df12cccf857d64df`.
Transfer it separately; SDK dependencies are not bundled. After extraction with
the recorded Linux dependency paths, use
`python3 helpers/hickory-run-cursor-gaps.py BINARY NEW_DIRECTORY gaps` or
`python3 helpers/hickory-run-cursor-sparse.py BINARY NEW_DIRECTORY sparse`.
`python3 helpers/hickory-audit-cursor-bitmap.py` audits the archived named runs
from the extraction root. This is GTK evidence. Cancellation, total/peak memory,
arbitrary native-tag geometry, system IME, Wayland and native Apple/Windows
checks remain separate work. The full shared-editor goal remains open. Monitor
post-commit checks with `just checks-status`; broad regressions were not run here.

### Match GTK logical paragraph boundaries at U+2029 — 2026-12-01

Oversized logical queries now partition source-line payloads at U+2029, matching
GTK's native paragraph construction. U+2028 stays inside its paragraph. Analyze
cursor/word/sentence boundaries per partition on the worker, rebase them into
the immutable source-line payload and constrain returned ranges to the selected
partition. A separator belongs to the preceding paragraph's terminal position;
leading, adjacent and trailing separators preserve empty partitions. Source and
language admission, shared payload reuse and independently prepared visual rows
retain their existing guards. No whole-document GTK model is constructed.

The new `--accessibility-separator-logical-only DIRECTORY` native profile uses
a leading U+2029 plus the earlier repeated mixed-script/adjacent-separator corpus.
The raw fixture has 95,005 bytes, SHA-256
`9e1c532cc7b5974a4d87110b8ab9c65920f762297f095d3f7e857d5817c8a77f`.
Full and ffi-only builds each match stock for 341 positions in each of four
logical granularities: 2,728 comparisons total. Audits independently compare
stock/embedded text and both endpoints, source-selection/reading invariants,
prefix shared payload/Undo, internal edits, split/join Undo and language-cache
reversion. Seven retained bytes from a semantic paragraph survive native close;
the owning source line has 59,139 UTF-16 units. Requiring a returned semantic
paragraph itself to exceed 32 KB would incorrectly require crossing U+2029.
The verifier now requires the oversized owning source line and retains the
partition result, while keeping the original large-result assertion for the
ordinary non-separator corpus.

Simply removing the old separator refusal is unsafe: the first diagnostic had
609 mismatches. The partition prototype matched all 1,364 boundaries but its
old large-result lifetime assertion failed as described above. With the final
verifier and leading separator, the naive negative control exits 1 with 615
mismatches (25 character, 130 word, 130 sentence, 330 paragraph), without timeout.
Final profiles exit zero. The ordinary ffi-only logical corpus also passes 100
comparisons and its edit/language/lifetime checks. Full wrapped and plain
unwrapped separator-LINE profiles pass another 341 each and their exact six
queued/six released close handshakes. These are focused integration checks.

On the final full build, the 15 MB real-X11-key live profile still observes input,
paint, current text and current unwrapped LINE during obsolete logical work:
LINE is ready 58.406 ms after that worker begins, versus 1,206.971 ms until its
completion. Obsolete source is rejected and latest source admitted. The separate
pending-logical-worker close handshake passes. All final processes terminate
without timeout and their owned X servers are reaped. These runs do not establish
p95 latency, memory bounds, tagged-language behavior, system IME, Wayland or
Apple/Windows parity. Overall shared-editor verification remains open.

Transfer ignored `target/editor-handoff/gtk-separator-logical.tar.gz` separately
(104 payloads; SHA-256
`754581bba94fb45af95578792151e1a8efb1ad975caf6691154b452104018130`).
It retains final/control/prototype source and probes, both Rust libraries,
fixtures, raw results/captures, replay/audit helpers and inspected GTK source.
SDK dependencies are not bundled. With dependencies at the recorded paths, run
`python3 helpers/hickory-run-separator-logical.py BINARY NEW_DIRECTORY logical`
and `python3 helpers/hickory-audit-separator-logical.py NEW_DIRECTORY` after
extraction. These are Linux GTK commands. Continue the native Mac/Windows plan
above; monitor post-commit checks with `just checks-status`.

### Serve oversized GTK separator rows through the native-style worker — 2026-12-01

The maintained row worker now accepts U+2028 and U+2029. Pango preserves their
row breaks and excludes the separator scalar from each returned row, including
empty rows. Keep these separators out of the unwrapped single-paragraph shortcut.
The change applies to accessible LINE ranges; oversized separator-sensitive
logical granularities still need a native model. It does not establish pixel,
hit-test, arbitrary tag, system IME or other-platform parity.

The new `--accessibility-separator-rows-only DIRECTORY` and
`--accessibility-separator-rows-unwrapped-only DIRECTORY` profiles use 1,792
repeats with mixed scripts, combining/astral text and adjacent separators.
The retained raw fixture is 95,002 bytes (SHA-256
`fb38871943eaa4c04175410b76cc1317b59839f847fa8906fb1cb7ef9808b3d9`).
Every scalar in leading, middle and tail spans is queried, plus existing sparse
boundary probes. Final full and ffi-only probes each passed 341 stock LINE
comparisons in wrapped and unwrapped modes: 1,364 total. Source, directed
selection, reading position, prefix edit/Undo, style/source invalidation,
composition refusal and immutable held bytes also passed. A private negative
control allows the single-row shortcut despite separators; its unwrapped run
exited 1, with 330/341 mismatches and no timeout. The driver expected this failure.

The first maintained-profile runs exited zero but retained only five releases
for six queued requests: the old 300 ms close wait was too short. Those runs are
not cleanup evidence. Final profiles instead keep pumping GTK after native weak
roots expire until the external driver observes the final completion and all six
request releases, then atomically acknowledges `DIRECTORY/release-observed`.
The native verifier requires that acknowledgment within ten seconds. All four
final audits observe widget-gone for the last request and six queued/six released;
processes exit zero without timeout and owned X servers are reaped. This is a
worker-lifetime handshake, not an input-latency or memory benchmark.

The ignored archive `target/editor-handoff/gtk-separator-rows.tar.gz` retains
110 payloads: final/control source and executables, both Rust libraries, raw
fixture, results/captures, initial incomplete cleanup receipts and replay/audit
helpers. SHA-256:
`da8a451ca3a9604e5a191a82d183e49d96cb87bea88556a59edba38adab56e6b`.
Transfer it separately; SDK dependencies are not bundled. After extraction,
run `python3 helpers/hickory-run-separator-rows.py BINARY NEW_DIRECTORY wrapped`
(or `unwrapped`), followed by
`python3 helpers/hickory-audit-separator-rows.py NEW_DIRECTORY`.
The helper uses the Linux SDK path recorded in its source; adapt that dependency
path explicitly on another Linux host. These are GTK checks, not Mac commands.
The full shared-editor goal remains open; the Mac/Windows actions above still
apply. Broad regressions and post-commit monitoring remain with the maintainer:
`just checks-status`.

### Make GTK visual LINE independent of logical analysis — 2026-12-01

The maintained row worker now reads the current immutable normalized paragraph
span directly. It no longer waits for word/cursor analysis. Untagged, unwrapped
text without separator/control characters (tabs allowed) uses its full paragraph
range without Pango shaping; wrapped text retains isolated worker shaping.
Source revision, source-line bounds, native style and provisional-edit guards
remain authoritative. Pending composition refuses LINE while committed GetText
stays readable. This composition signal replay is not system IME evidence.
Returned row bytes may retain the whole normalized display allocation.

Final full and ffi-only GTK probes each passed 125 stock comparisons for wrapped
and unwrapped fixtures (500 total), exact held-byte checks, composition guards,
and balanced six-request/six-release cleanup per profile. The earlier audit
incorrectly required widget destruction as the only late outcome. Exact final
close timestamps show unwrapped delivery after detach but before weak-root
release: style=0, cached=0. Wrapped delivery sees widget-gone. The revised audit
requires one rejection in the recorded close interval and balanced cleanup;
it does not count an unrelated earlier rejection as close evidence.

On the 15 MB Unicode line, real X11 input, paint, current GetText and current
unwrapped LINE completed during obsolete logical analysis in both final builds.
LINE was ready 60.114 ms (full) and 58.804 ms (plain) after that worker began;
the worker ran 1185.021/1176.421 ms. Obsolete source was rejected and latest
source admitted. A private negative control restoring the logical-ready gate
exited 1 with `Visual LINE waited for logical paragraph analysis`; it did not
time out. Final full-build logical (100 comparisons), short corpus (490), and
pending-logical-worker close profiles also exited zero. Earlier v3 external
AT-SPI astral/full and Return/plain checks passed; final v4 adds close diagnostics
and equivalent admission-predicate factoring, and those external runs were not
repeated. All listed final processes terminated and owned X servers were reaped.

Replay helpers and raw receipts are in ignored
`target/editor-handoff/gtk-independent-rows.tar.gz` (97 payloads; SHA-256
`cd3931aaa00ad7096f7e7e94e778f8cdb0df08b5c219ac313dbb6b077d09e607`).
Transfer separately. It includes final/control source and probes, both Rust
libraries, input, captures and audit helpers; SDK dependencies are not bundled.
Tagged/separator geometry, large wrapped shaping cost, cancellation/memory,
system IME, pixel/hit-test parity and Apple/Windows native checks remain open.
The overall shared-editor goal remains open. Use `just checks-status` for
post-commit status; broad regressions were not run or monitored here.

### Reduce GTK paragraph byte-index memory without changing native ranges — 2026-12-01

Paragraph payloads now share the same sparse immutable text mechanism as GetText:
one UTF-8 checkpoint per 256 scalars, with at most 255 local advances per endpoint.
The dense four-byte offset per scalar is removed. Word/cursor/sentence boundary
arrays remain unchanged. Returned byte views and the visual-row cache hold the
text object separately, so they do not retain those analysis arrays. A query
keeps its immutable index alive across native state callbacks.

The maintained mixed paragraph now has 1792 repeats and ends exactly on a
256-scalar checkpoint. Added offsets straddle 256/512/768. Full/plain builds each
pass all 125 stock comparisons; logical 100 and short-corpus 490 comparisons
pass. Source-edit/Undo, byte sharing, language reversion, selection/reading and
retained-data checks pass. Row lifetime audits retain six requests queued and
released per build, with discarded close-pending delivery. The full logical-close
handshake also passes with retained text exact after task cleanup. External full
astral/selected-emoji and plain Return history replay pass. The real-X11 live
profile still observes input, paint and exact current text during obsolete
logical computation, rejects that result and admits the latest one.

Paired `ffi`-only measurements on the identical 15,000,000-byte Unicode input
compare source `6e3fcec22` with this implementation. The baseline adds only a
capacity diagnostic; its original source snapshot matches that revision exactly.

| Measurement | Dense baseline | Sparse text |
| --- | ---: | ---: |
| Paragraph byte-index capacity, initial bytes | 40,000,004 | 524,288 |
| Initial process peak RSS KiB | 398,252 | 359,160 |
| Prefix-edit/Undo process peak RSS KiB | 417,000 | 374,388 |
| Three admitted GetText samples, µs | 9 / 8 / 10 | 10 / 15 / 9 |

Byte-index capacity includes allocated vector elements only, not strings or the
remaining boundary arrays. Process RSS includes test source/expected buffers,
Pango and transient allocations, not net component memory. The paired probes run
alongside close/short checks; three reads and single prefix-edit/Undo samples do
not establish p95 or a memory ceiling. All returned bytes and raw source remain
exact, and all final processes terminate without timeout. Paragraph analysis,
remaining memory/cancellation work, tagged/separator models, broader native
geometry and Apple/Windows host checks remain open. The full goal is not complete.

Transfer ignored `target/editor-handoff/gtk-sparse-paragraph.tar.gz` separately
(153 payloads; SHA-256 `2283a6ffe6e81dcfca3839a5aafd920922076046f5b5418c82cec7ed69216f3f`). It retains exact final/baseline source and
probes, both Rust libraries, API/input, raw metrics/summary, captures/results and
replay/audit/build helpers. Dependencies are not bundled. Monitor post-commit
checks with `just checks-status`.

### Release GTK native views before pending paragraph work finishes — 2026-12-01

The maintained `--accessibility-logical-close FILE NEW_DIRECTORY` profile holds
exact current GetText bytes while logical analysis remains Busy. Its external
driver requests detach only after observing worker begin. Both root and native
view weak references must expire before that same worker ends. The callback
must discard delivery after widget loss and release every queued request; only
then does the driver signal the verifier to recheck the retained text bytes.
This handshake replaces a fixed post-close delay as the completion witness.

On the 15,000,000-byte Unicode fixture under GTK 4.22.4 X11/cairo:

| Build | Native weak references expired ms after detach | Worker ms remaining after native release | Requests queued/released |
| --- | ---: | ---: | ---: |
| Full | 3.166 | 1207.102 | 1/1 |
| ffi only | 5.783 | 1206.220 | 1/1 |

Both native verifiers, external audits and owned X servers exit 0 without
timeout. Each task records `reason=widget-gone` before its release trace. Held
whole-source display bytes remain exact after native destruction and task
cleanup. The full-build pre-close image was inspected and shows readable text
and the source caret. Optional diagnostics now record queue, discard and release;
metadata/index references are cleared before the release record, preserving
index-before-source destruction order. Admission behavior is unchanged.

A private control retains the native view strongly in the logical request.
Its native verifier exits 1 with `Logical work retained a native widget or
invalidated held text`, and the external audit also exits 1. That control is an
ignored artifact, not the maintained component. Final positive/control runs are
concurrent; single lifecycle timings do not establish a performance bound.

This supersedes the unverified logical-close path recorded in the prior
checkpoint. It establishes the observed detach-before-completion lifecycle,
not cancellation during Pango, arbitrary shutdown interleavings or peak memory.
Sustained-input performance, tag/separator models, broader style/geometry and
native Apple/Windows checks remain open; the full goal is not complete.

Transfer ignored `target/editor-handoff/gtk-logical-close.tar.gz` separately
(39 payloads; SHA-256 `cf872e38e326a7b32e448250ff796c212f81933c77d752edc319a45cfb19cb01`). It retains exact final/control source and
probes, both Rust libraries, API/input, captures/results, driver/build helpers
and the rejected control's traceback. Dependencies are not bundled. Replay with
a new output directory; the external driver creates and audits the handshake
files. Native exit 0 without that audit is insufficient. Monitor post-commit
checks with `just checks-status`.

### Admit current GTK text before paragraph analysis completes — 2026-12-01

The maintained source worker now prepares normalized text and paragraph span
plans without waiting for Pango. A separate logical worker fills missing cursor,
word and sentence payloads from shared immutable display bytes. Exact unchanged
payloads still reuse their prior analysis. Text notifications and GetText can
use the current source while logical analysis remains Busy. Changed paragraph
analysis no longer rereads or normalizes the entire source line a second time.

Logical admission requires current source, language and the exact text index
requested. A late result cannot replace a newer display cache. One logical task
per editor can remain in flight; obsolete work may finish before the current
logical task starts. Logical Busy does not gate valid current text or reused
paragraph payloads. Source tracing labels pending rebuild plans separately from
completed logical rebuilds. Cached display copying/index work remains on the
text worker and still scales with file size.

The live X11 profile now waits for the second logical worker before sending the
real `x` key. Its audit requires native observation, after-paint capture and an
exact current GetText result before that same older logical worker finishes.
On the unchanged 15,000,000-byte Unicode fixture:

| Build | Current text ms from prefix edit | Current text ms into old logical work | Old logical work ms | Through current logical admission ms | Largest 5 ms heartbeat gap, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Full | 81.102 | 47.758 | 1227.428 | 2475.654 | 27.446 |
| ffi only | 81.068 | 47.792 | 1230.081 | 2469.891 | 17.682 |

Both builds pass exact current source/GetText and caret preservation. The full
native during-work frame was inspected and shows `Zx` with its caret after `x`.
The older logical result delivers `source=0 admitted=0`; the final current result
delivers `source=1 admitted=1`. These live runs execute alongside parity/logical
checks, so single-sample timings are scoped observations, not p95 or 60 Hz bounds.
They demonstrate text availability while Pango is still computing, not completion
of paragraph analysis. Current logical readiness still takes roughly 2.47 s.

Full/plain native profiles pass all 50 stock comparisons, sparse byte slices,
source-edit/Undo and retained-data checks. Both row-worker audits still see six
requests queued/released and a discarded close-pending completion. Full logical
40 and short-corpus 490 comparisons pass. External full astral/selected-emoji
and plain Return replay pass exact text/events through history. Every accepted
process terminates without timeout. A private control bypasses the logical
admission predicate: native final text recovers and exits 0, but the external
audit exits 1 because obsolete logical work was admitted. That unsafe control
is an ignored artifact only.

Logical-worker close-pending cleanup, cancellation, sustained input/memory bounds,
tagged or oversized separator models, broader style/geometry coverage and native
Apple/Windows checks remain open. The full goal is not complete.

Transfer ignored `target/editor-handoff/gtk-independent-text.tar.gz` separately
(147 payloads; SHA-256 `50af3c424022d07b812667eb12f6f7752edc60f3d550bcae12297759412fe1d1`). It retains exact final/control source and
probes, both Rust libraries, API/input, native captures/results, rejected-control
traceback and replay/audit/build helpers. Dependencies are not bundled. The
external interval/rejection audit remains required in addition to native exit 0.
Monitor post-commit checks with `just checks-status`.

### Keep real GTK input and paint live during large cache replacement — 2026-12-01

The maintained `--accessibility-live-cache FILE NEW_DIRECTORY` profile warms a
large source, publishes its X11 window and starts a prefix edit. Its external
driver waits for the edited-source worker to begin, then sends a real `x` key
with xdotool. The native readable prefix, authoritative source length and caret
must become `Zx`/2 while analysis remains Busy. After the next actual after-paint,
the profile saves `during.png`; the trace audit requires both key observation
and capture to precede that same worker's end. Final raw source, current
accessible text and selection must remain exact after current admission.

On the 15,000,000-byte oversized Unicode fixture, both full and `ffi`-only builds
pass under GTK 4.22.4 X11/cairo with the simple input module:

| Build | Key observed ms after worker begin | Native capture ms after begin | Obsolete worker ms | Through current admission ms | Largest 5 ms heartbeat gap, ms |
| --- | ---: | ---: | ---: | ---: | ---: |
| Full | 11.419 | 24.707 | 1302.247 | 2743.489 | 15.734 |
| ffi only | 10.798 | 25.546 | 1303.927 | 2773.288 | 28.492 |

The exact older job delivers with `source=0 admitted=0`, and the final job with
`source=1 admitted=1`. Both native processes, trace audits and owned X servers
exit 0 without timeout. Both during-work images were inspected and show `Zx`
with the caret after `x`. These observations establish actual source input and
native rendering during the tested cache replacement, not just a Busy flag.
The production change adds optional worker/admission timing diagnostics and
factors the existing identical guard into a Boolean; it does not relax admission.

A private negative control forces that source Boolean true. Its native process
still reaches the final exact text and exits 0, but the same external audit exits
1 with `Obsolete source was not refused`. This demonstrates that final state
alone cannot satisfy this check. The unsafe adapter is only an ignored control
artifact, not the maintained implementation.

The final three runs execute concurrently. These single-key samples do not prove
sustained typing, real IME behavior, Wayland, p95 latency, a 60 Hz guarantee or a
memory/cancellation bound. Replacement still takes roughly 2.75 s because the
older computation completes before current source is prepared. The key/capture
numbers are relative to worker begin, not physical key latency. Other native
platform checks and the full goal's remaining requirements stay open.

Transfer ignored `target/editor-handoff/gtk-live-display.tar.gz` separately
(38 payloads; SHA-256 `0dd709253db1740c73bda067165344dc4dc2692108b3ef23f9a6229213c47c8e`). It retains final/control source pairs and
binaries, both Rust libraries, input/API, native captures and receipts, summary,
external trace-audit driver, build helpers and the rejected-control traceback.
GTK/AT-SPI/xdotool dependencies are not bundled. The driver is required: a native
exit 0 without the interval/rejection audit is insufficient. Monitor post-commit
checks with `just checks-status`.

### Serve current GTK accessible text from a worker-prepared cache — 2026-12-01

The maintained component now keeps immutable normalized display bytes with one
UTF-8 checkpoint per 256 scalars. Current GetText slices retain that payload and
scan at most 255 characters per endpoint; they do not copy the requested range
or normalize source on GTK. Returned bytes outlive both later source revisions
and the editor. A small slice can retain the entire normalized payload.

Full preparation builds this cache on the source worker. Exact receipt updates
validate the old normalized window, assemble a new display string and rebuild
the sparse index on the worker. This still copies/scans full cached text per
update. It is not counted by the source-read trace. While a current cache is
unavailable, only bounded source ranges are read on GTK; large reads return no
text with Busy rather than expose stale text or rescan the whole source.

Three warmed callback samples per unchanged, hash-matched input on the plain
GTK 4.22.4 X11/cairo build compare with the preceding baseline:

| Input | Previous getter ms | Cached getter µs | Process peak RSS KiB, before → after |
| --- | ---: | ---: | ---: |
| Blazor | 3.104–5.056 | 7–10 | 151,492 → 147,744 |
| Blazor ×128 | 471.876–498.189 | 11–15 | 615,472 → 334,640 |
| Million CRLF lines | 195.962–205.321 | 7–8 | 398,276 → 248,476 |
| Oversized Unicode line | 194.490–198.723 | 11–14 | 491,428 → 411,976 |

Separate single prefix-edit/Undo probes expose the remaining update costs:

| Input | Native action µs, edit/Undo | Through-ready ms, edit/Undo | Largest 5 ms heartbeat gap, ms | Process peak RSS KiB |
| --- | ---: | ---: | ---: | ---: |
| Blazor | 73/247 | 3.503/2.578 | 3.503 | 148,724 |
| Blazor ×128 | 86/260 | 107.016/111.671 | 5.904 | 344,232 |
| Million CRLF lines | 76/182 | 48.934/44.557 | 5.728 | 257,648 |
| Oversized Unicode line | 72/183 | 1293.865/1275.614 | 16.719 | 559,272 |

Cold large reads are verified empty until current analysis is admitted. All
admitted bytes and final raw source are exact. These action signals are native
API replay, not real X11 key or IME latency. Through-ready includes coordinate,
semantic and display work plus delivery, not just copying. The short Blazor edit
finishes before the first heartbeat; its final interval is still included.
Timing excludes byte validation and AT-SPI transport. Three read samples and
one sample per edit/Undo do not establish p95 or 60 Hz guarantees. Concurrent
pairs match the prior run grouping. Process peak RSS includes probe source/
expected strings and validation; it is not net component memory. The oversized
paragraph still requires roughly 1.3 s of background preparation and reaches
559272 KiB in the update probe. Coalescing/cancellation and peak memory under
arbitrary sustained input remain performance work.

Full/plain native profiles each pass all 50 stock comparisons plus sparse
slicing across 255/256 and 511/512, empty/reversed/clamped ranges, shared backing
pointers, stale-cache refusal, current prefix-edit text, Undo and retained bytes
after close. Independent row lifetime audits still see six requests queued and
released per build and a discarded close-pending completion. Full-build logical
40 and short Unicode/separator 490 comparisons pass. External full astral/
selected-emoji and plain Return replay pass exact source/events through history.
An initial short-corpus probe compared backing pointers before cache admission
and failed; its receipt is retained. The final verifier waits for current
non-Busy preparation before checking shared backing, then passes. Every final
process terminates without timeout. Other platform, rich layout, tag/model and
remaining full-goal requirements stay open.

Transfer ignored `target/editor-handoff/gtk-display-cache.tar.gz` separately
(170 payloads; SHA-256 `2b2629c9b875db60580f558d34fd5b619b4db9b2b810cfb6ca83399154de6a8d`). It retains exact final and failed-probe
sources/binaries, both Rust libraries, inputs, raw measurements and summary,
runtime receipts/captures and replay/audit/build helpers. Dependencies are not
bundled. Monitor post-commit checks with `just checks-status`.

### Measure the remaining GTK whole-source text-read stall — 2026-12-01

A private focused probe on `a8da8fe1e` measures the maintained accessible
`get_contents(0, G_MAXUINT)` callback after source/semantic analysis is ready.
The `ffi`-only GTK 4.22.4 X11/cairo build makes three direct calls per input.
The getter still reads source, builds a full Projection and copies its display
bytes synchronously on GTK. Measured callback durations are:

| Input | Source bytes | Getter ms, min–max | Process peak RSS KiB |
| --- | ---: | ---: | ---: |
| Blazor | 238,105 | 3.104–5.056 | 151,492 |
| Blazor ×128 | 30,477,440 | 471.876–498.189 | 615,472 |
| Million CRLF lines | 16,000,000 | 195.962–205.321 | 398,276 |
| Oversized Unicode line | 15,000,000 | 194.490–198.723 | 491,428 |

Each result matches independently normalized expected bytes, and final source,
directed selection and reading position remain exact. All processes and owned
X servers exit 0 without timeout. Input hashes match the retained original
workload provenance. This confirms hundreds of milliseconds of synchronous GTK
work for large reads; it is not a passing responsiveness result.

Timing covers the callback only, excluding startup, analysis, byte comparison
and AT-SPI transport. Three warmed samples are not p95 latency evidence. Inputs
ran in concurrent pairs (Blazor/million, then scaled/Unicode). Peak RSS includes
the probe's source/expected strings and verification allocations; it is not net
editor memory. Other platforms and open/seek/typing/scroll/resize coverage retain
their separately scoped evidence.

The next implementation step is an immutable worker-prepared display-text cache
with indexed scalar-to-byte slicing. Return retained bytes only for current
source, retain a small bounded source-read fallback, and keep unavailable large
reads Busy without presenting stale text as current. Measure whole-cache update
and memory costs too: moving copies off GTK does not make those costs disappear.
No production text-getter behavior changed in this checkpoint.

Transfer ignored `target/editor-handoff/gtk-text-materialization-baseline.tar.gz`
separately (29 payloads; SHA-256 `2637d35d9d55b2aaab0384199bbeaace32bb0552f1494517272039e25856026f`). It retains exact probe/adapter,
plain Rust library/API, all four input files, raw metrics/hash summary, terminal
receipts and generation/build/run helpers. GTK/AT-SPI dependencies are omitted.
The full goal and remaining native-host checks stay open. Monitor post-commit
checks with `just checks-status`.

### Verify GTK row-worker delivery after closing its editor — 2026-12-01

The maintained full granularity profile now queues fresh visual-row work, checks
pending Busy state, detaches the editor without admitting that queued completion,
and requires both root and native-view weak references to expire. Held row bytes
are compared with a copied pre-close string. An optional existing diagnostic
trace records queued/released requests and discards after widget/owner loss.
This changes diagnostics and the focused verifier, not row-shaping behavior.

Full and `ffi`-only builds each pass all 50 stock comparisons and the existing
style/source edit/Undo checks, then pass the new close-pending/retained-bytes
checks. An independent trace audit verifies six requests queued and six released
per process, with exactly one `discard=widget-gone` after closing. Both native
processes and owned X servers terminate with exit 0 without timeout under fatal
GTK criticals. This establishes the tested close-before-delivery path; it does
not prove cancellation during arbitrary large shaping or a bounded memory/time
limit. Tagged/Unicode-separator support, style/scale coverage, complete RTL
geometry, performance and Apple/Windows native checks remain open.

Transfer ignored `target/editor-handoff/gtk-row-lifetime.tar.gz` separately
(25 payloads; SHA-256 `1a1cfc803ad81c287ce03184273974d2d134bc0053e7d5c106fef30ef8ffe72f`). It retains exact final source snapshots,
full/plain probes and Rust libraries, API, runtime captures/receipts and the
runner/build/trace-audit helpers. GTK/AT-SPI dependencies are not bundled.
Monitor post-commit checks with `just checks-status`.

### Admit untagged GTK accessible visual rows in the maintained adapter — 2026-12-01

The GTK component now prepares oversized-paragraph LINE ranges on a separate
GTask worker using shared immutable paragraph bytes and a copied native style.
Its isolated PangoCairo map never accesses widgets. Source identity, width,
wrap, font/context serials, language, tabs, indent and the other captured settings
must match before admission or use. A weak view protects callback lifetime and
the root is retained through delivery. A later query retries rejected work.
One row request per editor can be pending. This cache does not remount content.

The full `--accessibility-granularity-only` profile now passes all 50 stock
comparisons on full and `ffi`-only builds, including the four previously missing
LINE results. Both builds pass current-style reuse after obsolete indent work,
indent invalidation, conservative tag refusal and source prefix-edit/Undo row
ranges. The initial query comparison preserves source, directed selection and
reading position; later deliberate edits have separate assertions. The full
build passes all 490 short Unicode/separator comparisons and external astral
insertion/selected-emoji replacement with exact source/events through Undo/Redo.
The same adapter passes all 40 logical comparisons and existing logical edit/
lifetime checks. Every accepted process terminates without timeout.

This supersedes the four missing untagged LINE results recorded below. It does
not establish arbitrary tagged paragraphs: any tag-bearing native buffer refuses
this new base-style path. Oversized Unicode-separator models, row-worker close-
pending cleanup, arbitrary style/scale matrices, complete RTL hit tests and
large-file layout latency/memory remain unverified. Native row rasterization and
bounded-window alignment are separate from accessible range parity. Apple and
Windows checks and all other remaining goal requirements stay open.

Transfer ignored `target/editor-handoff/gtk-accessible-rows-maintained.tar.gz`
separately (87 payloads; SHA-256 `668ed52ad7ad2b81a884754c4fd35959ba6fd6b9618c57f2707098e5bd6c3cc9`). It retains final adapter/verifier,
full/plain probes and Rust libraries, API/driver/helpers and native results,
captures and terminal receipts. GTK/AT-SPI dependencies are not bundled.
Monitor post-commit checks with `just checks-status`; the agent leaves those to
the maintainer.

### Reproduce current GTK accessible visual rows on an isolated worker — 2026-12-01

Private verifier experiments on the unchanged `2af2a386b` adapter reproduce all
10 stock accessible LINE ranges in the current long mixed Unicode fixture.
A second fixture adds a strong Arabic prefix on the oversized paragraph,
explicit tab stops at 40/104 pixels and 14-pixel indent; all 10 ranges match
stock there too. This includes the four oversized-paragraph positions currently
refused by the maintained adapter. The reference copies native font, width,
wrap, indent, tabs, language, matrix and fontmap settings on GTK, then uses
`std::launch::async` with an isolated PangoCairo map/context/layout. It does not
access widgets on that worker. The main loop continues while awaiting the result.

Both native runs terminate with exit 1, as expected: the ordinary adapter's
full granularity comparison still fails. These are positive worker-reference
comparisons inside a negative component check, not production acceptance.
The experiment owns a complete display string; it does not prove bounded
source capture, cancellation, source/style revision admission, background-load
latency, arbitrary tags/fonts/scale, RTL hit tests or preserved row rasterization.
Integrating immutable source reads and independent style-sensitive admission
remains required before the four missing LINE results can be called fixed.

Transfer ignored `target/editor-handoff/gtk-accessible-row-worker.tar.gz`
separately (21 payloads; SHA-256 `24c7fdc7113c38b7e4dddcd00b0e0f6c882b52c0f9c398c14e785ffcae1d1928`). It retains both exact private
verifiers/binaries, adapter snapshot, source-generation/runner helpers and native
receipts/captures. Use the prior receipt replay archive for Rust libraries.
The full goal, Mac/Windows checks and other documented gaps remain open.

### Retain complete GTK granularity failure evidence — 2026-12-01

The maintained verifier now waits for oversized logical analysis in both long
profiles, records missing callback results rather than aborting before saving,
and advances the stock comparison cursor even for missing results. Every absent
or unequal result still fails the final comparison. Adapter behavior is unchanged.

The full long-paragraph profile exits 1: 46/50 comparisons match stock; visual
LINE queries at scalar offsets 12, 16, 18 and 18009 return no bytes. The matching
paragraph and later-line results are retained independently. This is a confirmed
implementation gap, not a passing acceptance check. With the same final binary,
the logical profile passes all 40 comparisons plus edit/lifetime checks, and the
short Unicode/separator corpus passes all 490 comparisons. All three native
processes terminate without timeout and preserve the checked reading position.

Transfer ignored `target/editor-handoff/gtk-visual-diagnostic.tar.gz` separately
(24 payloads; SHA-256 `0027e82c7ee5e9465105064744e94fa42b6fa1e0d97e8963ee9db5b336df7a77`). It contains the final probe/verifier/adapter,
receipts and captures. Use the receipt replay archive for its Rust libraries.
Do not replace the full profile with the passing logical subset. The next GTK
implementation step is revision-safe native visual-row analysis for oversized
paragraphs, including width, direction, style and source-coordinate admission.
Apple/Windows checks and all other goal gaps remain open.

### Complete the focused GTK receipt input matrix — 2026-12-01

On source revision `5c8b87cb8`, external AT-SPI replay against stock GTK passed
ASCII and combining-character insertion with Undo/Redo on the full build, plus
astral insertion and selected emoji replacement with Undo/Redo on the plain
build. Each process completed without timeout. This supplements the prior
Return, full-build astral and short-line checks; it does not establish complete
accessibility, visual-line parity or large-file latency.

Artifacts: `target/editor-linux/gtk-receipt-delta-final-*`. Transfer the ignored
`target/editor-handoff/receipt-delta-matrix.tar.gz` separately (106 payloads;
SHA-256 `7a423adf7677423cb29e46dd8c44bdf56ada9cd60c12d2303ae4ec7ccd022bcb`). Use the previous replay archive for the tested binaries and
Rust libraries. Apple/Windows native checks and the remaining implementation
and performance gaps below stay open. Monitor post-commit checks yourself with
`just checks-status`.

### Bound GTK accessibility edit work with exact receipts — 2026-12-01

The maintained GTK adapter now derives notification text from exact single-edit
receipts, with CRLF-safe neighboring context and a full-worker fallback when a
receipt is absent, oversized or incompatible. Unchanged oversized paragraphs
share immutable Pango analysis after current line-boundary validation; edits
inside a paragraph rebuild it. Returned word bytes retain only the payload.

Focused full/plain native logical checks passed: 40 stock comparisons, prefix
edit and Undo sharing the original payload, inside-paragraph rebuild, CRLF
split/join and two Undos, language reversion and held bytes after root release.
External astral insertion, selected emoji replacement and Undo/Redo passed on
both receipt and forced-full paths with matching native source/events. External
Return on the oversized paragraph and combining input on many short lines with
the plain build also passed. For
those tail edits the trace reports 10–14 payload source bytes plus one semantic
boundary byte, versus 330222–330226 bytes on the full path. These counters do
not include coordinate-index construction, GetText, allocations or rendering;
they do not establish a latency bound. Source snapshot and test results are
under `target/editor-linux/gtk-receipt-delta-v4-*` (ignored; transfer separately).

Transfer `target/editor-handoff/receipt-delta-replay.tar.gz` separately (173
payloads; SHA-256 `2016c2f42e24d5739b77be193a14ad369cfdaab19133c2fd99f7bdd84560f90a`).
It retains the final source snapshot, full/plain binaries and Rust libraries,
native results and external driver. GTK/AT-SPI dependencies are not bundled.

Apple/Windows native acceptance, visual-line/Unicode-separator layout and the
remaining large-file responsiveness/performance requirements remain open.
Run the native steps below on the Mac; do not count Linux evidence as native
Apple or Windows verification. After this commit use `just checks-status` to
inspect the thorough post-commit checks; the agent has not monitored them.

### Cache oversized GTK logical ranges without scanning on GTK — 2026-12-01

The maintained bridge now prepares whole-paragraph Pango cursor, word and
sentence boundaries on the source-diff worker. Store scalar-to-UTF-8 byte offsets
beside them. Oversized character/word/sentence/paragraph queries binary-search
these immutable indices and return shared GBytes ranges, avoiding paragraph
scans/copies in the GTK getter. Capture language on GTK and admit source and
language together. Keep visual-line and separator-sensitive native models outside
this logical cache. No native view, selection or reading mark is replaced.

Fix a readiness edge case as well: if language changes and reverts before an
obsolete worker is admitted, the valid original cache is usable immediately.
Clear Busy for that cache even while irrelevant work remains in flight. Mark
Busy promptly for genuinely unavailable source/language analysis, including its
coordinate-preparation phase. The external driver clears its AT-SPI state cache
and waits for fresh non-Busy state as well as whole-source text before querying.

On GTK 4.22.4 / Pango 1.57.0 X11/cairo, the previously failing default oversized
paragraph replay now passes ASCII, astral/selected-emoji replacement, combining
input and Return. A dependency-minimal build passes the astral replay too. A
short-line external replay and the native accessibility/boundary corpus pass.
These compare exact source, directed selection, counts, word ranges, attributes,
native character geometry/hit tests and exact events through Undo/Redo with
independent stock and embedded controls. This supersedes the preceding checkpoint's
specific oversized-word failure; it does not establish native visual-row parity.

The new `--accessibility-logical-only NEW_DIRECTORY` profile compares 40 character,
word, sentence and paragraph results per build against stock on a long mixed
Latin/combining/astral/Hebrew/Japanese paragraph. Full and `ffi`-only builds pass
all 40, preserving selection and reading position. Both verify c→fr→c reversion
before GTK can admit the alternate worker: stale language data refuses, the
original cache resumes without changing source identity, and Busy clears.
Returned oversized paragraph bytes remain exact after the editor's weak root
is released. The earlier cache-ordering implementation, linked to the new verifier,
is a regression control: it exits one specifically at `Cached original language
stayed busy behind obsolete work`. The corrected builds exit zero.

Ten final focused runs pass; the eleventh is that expected regression-control
failure. All finish without timeout and reap owned Xvfb processes. Query timings
in the native INI files include verification readback and are not a pure getter
or input-latency distribution. Native visual-line layout/context, oversized
separator-sensitive models, general custom styles/off-window geometry, active
accessibility large-file latency/memory, native Apple/Windows and the full goal
remain open. The normal granularity profile retains its visual-line checks;
the new logical profile does not replace them.

Transfer ignored `target/editor-handoff/accessible-semantics-replay.tar.gz`
separately: 297 checksum-verified payloads retain exact source/API/driver,
full/plain/control binaries, both Rust libraries, native results/captures,
terminal receipts and build/run helpers. GTK/AT-SPI dependencies are not included.
Archive SHA-256: `5f7360ad1747fe6c2701f76608293c354379de67257ce27a99bb6e6b52ff3be9`.

### Publish source-coordinate GTK accessibility in the maintained component — 2026-12-01

The GTK 4.22+ native text-view subclass now implements GtkAccessibleText over the
whole authored source, rather than exposing only its mounted slice. It shares
the background coordinate capability; cold getters do not build that index on
GTK. Normalize CRLF and visible lone-CR/NUL placeholders consistently. Source
text stays mounted while capabilities prepare. Keep guarded source caret and
selection actions, mounted native hit testing/extents and bounded semantic/model
queries. The known zero endpoint maps immediately even on a cold index.

Replace native window-relative content notifications with normalized source diffs
built on a GTask worker. Retain immutable before/after revisions and a weak native
view, admit only the current source, and provide exact removed/inserted payloads
during notification. Keep the in-flight guard through reentrant native queries;
then advance the announced revision and retry any newer source. The first bridge
uses whole-source worker diffs, not yet bounded receipt diffs. It does not use the
private native row/layout prototype. Older GTK keeps its prior text interface;
this turn executes only GTK 4.22.4 X11/cairo, not older-version runtime checks.

The new external `--fixture lines` retains the default oversized fixture while
adding 1,400 short Unicode CRLF lines. Its initial 81,309-byte source projects to
72,903 accessible scalars; at the tail only 1,299 native scalars are mounted.
The driver requires native text before awaiting full-source accessibility. Full
build replays pass ASCII, astral/selected-emoji replacement, combining input and
Return. A dependency-minimal build passes the astral replay. Independent stock
and embedded native processes agree on exact source, directed selection, counts,
word ranges, default/head attributes, geometry against native Gtk iterators,
hit testing and exact insertion/deletion payloads through Undo/Redo.

Eleven final focused runs exit zero: those five external replays, full/plain
native accessibility actions/history, the short boundary corpus, native interaction
parity, coordinate admission/subscriber lifetime and signal-level IME lifecycle.
No final run times out; all owned Xvfb processes are reaped. The earlier direct
accessibility replay refused a cold source-head action. The final implementation
maps its known zero endpoint immediately, and the maintained witness awaits
coordinate readiness for subsequent queries; the old exit-one receipt is retained.

The twelfth final run is still a required failure: the oversized-paragraph
external replay exits one because its word ranges differ from stock. Whole text,
source/caret/selection, exact events, character counts, head attributes and native
character geometry pass its checks. Paragraphs beyond the normal window budget
currently refuse semantic/model queries rather than shape an entire paragraph
on GTK. Off-window geometry, general custom styles, native row/layout context,
large-file latency/memory with accessibility active, close before a source-diff
completion, native Apple/Windows and the full goal remain open. A short-line
pass does not supersede the retained oversized failure.

Transfer ignored `target/editor-handoff/accessible-source-bridge-replay.tar.gz`
separately: 339 checksum-verified payloads retain exact source/API/driver,
full/plain binaries and Rust libraries, first/final results, native states and
captures, terminal receipts and replay/build helpers. Linux GTK/AT-SPI SDKs are
not included; use the pinned paths in earlier evidence or rebuild dependencies.
Archive SHA-256: `6cdc9641d6e98ef2e917a372f1fcf7a5ddca4b2ddbbe834a8c36f8c6f0151b22`.

### Notify GTK coordinate consumers after safe admission — 2026-12-01

Add `editor_on_document_coordinates` so the future accessibility bridge can
resume after cold coordinate preparation without polling. Registration starts
preparation and never calls the subscriber inline; capture still handles an
already-warm index. Notify only after the current revision's worker is admitted
on GTK. Copy the callable before invocation and avoid later owner access, so a
subscriber may close its editor. Empty registration unsubscribes. While this
editor's worker is pending, captures stay unavailable even if Rust's shared
cache has warmed; ready state follows the GTK completion boundary.

The extended `--document-coordinates-only` check passes in full-feature and
`ffi`-only GTK 4.22.4 X11/cairo builds. Alongside the prior 200,000-row mapping
checks, eight repeated cold captures plus an immediate edit produce one current
notification on the GTK context. Unsubscribe prevents notification after another
edit and completed preparation. A separate subscriber captures the ready index,
detaches its own editor, and returns safely: the root weak reference clears and
the retained three-scalar Unicode/CRLF index remains valid. Both final terminal
receipts report exit zero, no timeout and owned Xvfb exit zero.

The first full/plain witnesses expected immediate weak-root release at the end
of the callback and exited one at that assertion. GTK still held the root until
deferred work ran. The corrected witness waits for actual weak-reference release
with a bounded deadline, rather than assuming detachment implies immediate
finalization. These retained failures are timing assumptions in the witness,
not crashes or passing negative controls. This verifies close from a subscriber,
not closing before a worker completes. The GtkAccessibleText bridge, native
layout work, Apple/Windows checks and the full goal remain open.

Transfer ignored `target/editor-handoff/coordinate-observer-replay.tar.gz`
separately: 29 checksum-verified payloads retain first/final witnesses,
maintained API/adapter/verifier, binaries, both Rust libraries, native terminal
receipts/logs and build/run helpers. Archive SHA-256: `eb5bfd2fe4d6dbe8af8c726bdb712ffbbc711f9682eab1f5ba932cbeafad9881`.

### Prepare whole-source GTK coordinates in production — 2026-12-01

Add `editor_capture_document_coordinates` to the maintained GTK component.
This is a CRLF-normalized whole-source scalar index independent of the mounted
native slice. A cold getter returns unavailable immediately and coalesces a
GTask worker; subsequent getters use the nonblocking verified-cache lookup.
The worker retains immutable source and a weak native view. Its GTK completion
requires exact published revision identity, discards obsolete results and
requests the latest revision. Native actions and IME refuse capture while busy.
An admitted index is retained by the editor, and callers can retain their own
index while checking `hick_editor_projection_matches` before applying positions.

The focused `--document-coordinates-only` verifier passes with both full-feature
and `ffi`-only Rust libraries on GTK 4.22.4 X11/cairo. It requests a cold index
for 200,000 Unicode CRLF rows and edits before GTK can admit the old completion.
Returned coordinates must match the new revision and map three source rows,
including off-screen middle/tail rows, to independent expected scalar/UTF-16
positions. It rejects CRLF interiors without overwriting the output sentinel,
preserves source selection, refuses capture during a native action, and retains
a valid old index across a second edit while requiring a fresh current result.
Both terminal receipts report exit zero, no timeout and owned Xvfb exit zero.

This implements the coordinate prerequisite for the accessibility bridge. It
does not yet replace GtkAccessibleText getters/events or admit the private
native row/layout prototype. The focused check does not prove editor-close
callback behavior, style/layout parity, main-loop latency distributions or native
Apple/Windows behavior. Those and the full goal remain open.

Transfer ignored `target/editor-handoff/document-coordinate-replay.tar.gz`
separately: 18 checksum-verified payloads retain exact maintained sources,
full/plain binaries and Rust libraries, build/run helpers and native terminal
receipts/logs. Archive SHA-256: `6d10c7ab8f153c9f34b95c3f286d9aa1757be42c1236a78251b10f765a28ba94`.

### Verify mixed native-action receipts against independent text — 2026-12-01

The current production GTK adapter passes an extended focused
`--plain-atomic-actions NEW_DIRECTORY` check in both full-feature and `ffi`-only
builds. Add 48 deterministic native user actions with seven draft mutations each.
An independent UTF-8 string supplies scalar boundaries, collapsing only CRLF;
mutations mix astral/combining insertions and overlapping/disjoint deletion
across existing CRLF/LF lines. No intermediate draft may publish source. After
each action, reconstruct the expected complete string using its direct receipt
and original prefix/suffix, then require one-step exact Undo and Redo. The full
and plain CSVs match byte-for-byte across all 336 mutations per build. Both
native runs exit zero without timeout and reap their owned Xvfb process.

The initial corpus incorrectly tried raw CR insertions through a path that
explicitly refuses them; its first action exits one at expected-source checking.
Retain that run as a driver-design failure, not a product regression or useful
negative control. The corrected corpus uses accepted Unicode insertions and
existing line endings. It does not establish native newline input policy, random
coverage beyond the fixed seed, IME, whole-source accessibility or other platforms.
This strengthens the exact-receipt prerequisite for accessibility notification
work; the private accessibility/row-layout prototype is still not integrated.
Native Apple/Windows and the full goal remain open.

Transfer ignored `target/editor-handoff/mixed-atomic-replay.tar.gz` separately:
45 checksum-verified payloads retain initial/final sources, binaries, both
Rust libraries, CSVs, captures, terminal receipts and build/run helpers.
Archive SHA-256: `bd9769579e06fa008f7950e87cb8d9917a3be5d7a28034c02afec26ee97fb862`.

### Preserve the other actor through real-IME peer history — 2026-12-01

Extend the maintained live-room driver with GTK peer Undo/Redo after local
composition history. Focus the second native process and use real Ctrl+Z and
Ctrl+Shift+Z shortcuts. Undo must remove only its suffix while preserving its
prefix and the first actor's committed candidate (or cancelled source); Redo
must restore only that suffix. Require both running editors and the disposable
workspace's persisted bytes to match at each transition. Result receipts now
retain the exact Undo/Redo sources and mark the native shortcut/persistence gates.
Qt runs leave this new GTK-specific result null; no Qt peer-history claim follows.

The current production GTK adapter, verifier from `a05680ab0`, full-feature Rust
library and existing workspace host pass both real IBus Simple and Japanese
Anthy runs. Each engine covers 12 rooms: plain/prose/code × commit/cancel ×
online/reconnect, with distinct native processes per room. Both drivers finish
with exit zero and passing room/standalone summaries. Each also repeats eight
standalone stock/embedded composition scenarios. The reconnect uses the public
suspend/resume interface; it does not simulate a network blackhole. Captured
native state and frames supplement exact source/persistence assertions. Native
Apple/Windows, production whole-source accessibility, and the full goal remain
open.

Transfer ignored `target/editor-handoff/ime-peer-history-replay.tar.gz` separately.
Its 1912 checksum-verified payloads include results, native states/captures,
logs, persisted documents, exact drivers/adapter/verifier, binary, Rust library
and tested workspace host. Reuse the private IBus/Anthy SDK paths described in
earlier IME evidence or rebuild those dependencies; they are not bundled here.
Archive SHA-256: `c822bab0797dec32a47b7bbe2c5712e1c9f81a5e62eb8d29fc31e43e49a5a3ea`.

### Deliver actor-local Redo after GTK composition — 2026-12-01

The current production adapter passes the existing two-editor composition gate.
Inspection found that its signal-level commit/cancel test stopped after actor
Undo. Extend the maintained `--composing-replicas-only NEW_DIRECTORY` verifier
to Redo each actor, deliver its incremental Yrs update to the other running
editor, assert exact source convergence and peer caret position, then Undo again.
The composition actor's Redo must preserve the peer suffix; the suffix actor's
Redo must not revive the undone composition.

The rebuilt full-feature GTK verifier passes under private X11/cairo with fatal
GTK criticals enabled: terminal exit zero, no timeout, owned Xvfb exit zero.
Commit-path CSV records matching source lengths of 32 units after local Redo,
30 after peer Redo, and the original 24 after both repeated Undos; cancellation
also returns both editors to 24. These lengths supplement exact byte assertions,
not replace them. PNGs capture both peer-Redo states and the local composition
Redo; the latter visibly includes the restored candidate, remote suffix and
magenta peer cursor. This is public GtkIMContext signal injection and direct
packet delivery, not real service IME, network reconnect, or native Apple/Windows
evidence. Those requirements and the full goal remain open.

Transfer ignored `target/editor-handoff/composing-redo-replay.tar.gz` separately.
Its 32 checksum-verified payloads retain baseline/extended results, CSVs,
PNGs, exact adapter/verifier sources, binary, full Rust library and build/run
helpers. Archive SHA-256: `89db4fc6827f0cc3537966ade07c327a17f9d6d08a679afddcfee3be3245dcfb`.

### Recheck GTK composition after atomic publication — 2026-12-01

The production adapter from `dacd3f05b`, verifier from `826fa88ba`, and the
`ffi,collaboration,markdown` Rust library pass focused composition checks on
GTK 4.22.4 under owned X11 displays. The lifecycle check covers refused read-only
commits, end-before-commit ordering, one history entry for multiple commit
signals, cancellation, and close with pending reconciliation. The separate
composition check preserves source/selection through deferred wrap, pan and
resize, commit, Undo and Redo. Both wrapper receipts report terminal exit zero,
no timeout and owned Xvfb exit zero.

Real IBus Simple and Japanese Anthy each pass four stock/embedded GTK profiles
with commit and cancellation: eight native clients per engine. Anthy verifies
phonetic and converted candidate preedit. Four additional Simple clients cover
stock/embedded oversized unwrapped rows, deferring pan and resize during
composition. Each client must preserve exact source and directed selection
during preedit, then pass commit/cancel and history assertions before a clean
client exit. The final driver summaries report success; no matching driver
remains running. The real-service drivers retain per-client results and PNGs,
but do not emit an outer process-exit/cleanup receipt like the lifecycle wrapper.

These checks exercise the current shipping atomic publication path. They do
not admit the private wrapped-wide/accessibility prototype, establish arbitrary
IME behavior, or close native Apple/Windows verification. The full goal remains
open. Transfer ignored `target/editor-handoff/current-gtk-ime-replay.tar.gz`
separately; Git does not carry these runtime artifacts. Its 433 checksum-verified
payloads retain native states/captures, logs, wrapper, exact adapter/verifier and
IME driver sources, binary and Rust library. Archive SHA-256: `e518c1968dd0e9c0a6ebf53cc877f5215747e2f7cce7960b4005ba543ab4e666`.

### Keep native GTK input live while rich ranges arrive — 2026-12-01

The maintained rich-opening replay now types through a complete native user
action while its opening table is read-only. The intermediate source revision
must remain unpublished. Exact-range arrival must upgrade the same popover on
the same native editor, preserving source bytes, directed selection and the
actual first-visible source glyph/pixel inset rather than only a scroll rail.
A table cell edit/Undo and an edit/Undo immediately after the distant equation
also retain exact authored source.

Two explicit modes extend the original labelled range probe:

- `--opening-markdown-mathjax FIXTURE NEW_DIRECTORY NODE HELPER` requires an
  actual equation texture with the expected TeX alternative text and bounded
  dimensions. Download explicit RGBA and count opaque dark glyph pixels;
  transparent alpha cannot satisfy the rendered-math gate.
- `--opening-markdown-x11 FIXTURE NEW_DIRECTORY NODE HELPER` additionally injects
  a real X11 `z` key while the new rich source revision is pending. A passive
  capture-phase key controller observes delivery on the existing source view,
  and exact source checks confirm its commit at the intended heading. Record
  event-delivery-to-commit/paint separately from external focus/xdotool overhead.
  This is injected native input, not a physical hardware latency measurement.

Four final full-feature GTK 4.22.4 X11/cairo roots exercise 30,477,533-byte
label/MathJax cases and a 30,477,534-byte native-key case (the additional `z`).
The document contains the exact demo ×128 plus the leading table/math fixture
and distant equation. The three positive modes pass. Single-run observations:

| Mode | Atomic dispatch ms | Whole input-to-paint ms | Exact-upgrade wait ms | Heartbeats / max gap ms |
| --- | ---: | ---: | ---: | ---: |
| Labelled range probe | 0.061 | 3.024 | 232.207 | 43 / 5.546 |
| MathJax | 0.060 | 4.215 | 230.236 | 42 / 5.757 |
| Native X11 + MathJax | 0.059 | 45.476 | 230.398 | 42 / 9.156 |

In the native-key run, the source view observes one `z` press. External
focus/process dispatch plus commit takes 43.285 ms; capture-phase delivery to
observed source commit is 0.474 ms, and delivery to paint is 2.600 ms. The whole
input clock includes the preceding synthetic atomic insertion and launcher
work. Heartbeats sample only the asynchronous exact-upgrade wait, excluding
fixture reads, expected-source construction and PNG writes. These are individual
observations, not distributions or a general input-latency guarantee.

Both actual-MathJax modes produce the mapped `t^2` equation as a 14×15 texture
with 25 opaque dark pixels, retained as PNG. The original opening mode records
`label-range-probe` and does not claim actual typesetting. A dimension-valid
transparent SVG helper is a fault control: it reaches the texture path but fails
with `MathJax texture contains no opaque dark formula glyphs`. It exits one as
expected; no placeholder is counted as rendered mathematics. All four final
roots finish without timeout and reap owned Xvfb processes.

This uses the shipping adapter and its current atomic source publication, with
Rust `ffi,collaboration,markdown`, Node 26.13.0 and MathJax 3.2.2. It establishes
this large-file opening/input/table/equation flow without replacing the source
editor. Wrapping, arbitrary formulas/styles/scale, IME/peer arrivals, production
whole-source accessibility admission and native Apple/Windows checks remain
open with the full goal.

Transfer ignored `target/editor-handoff/rich-native-input-replay.tar.gz`
separately: 48 checksum-verified payloads retain exact shared/GTK/verifier sources,
full library and binary, real/blank equation helpers, installed dependency lock
and version metadata, native run logs/receipts/captures, actual equation PNGs
and replay/build helpers. SHA-256:
`746e271fbecac017927c91782358db2933d55ab1e0490831edc884a430ac445e`.

### Measure atomic GTK typing and preserve native reading through resize — 2026-12-01

The maintained GTK benchmark now explicitly begins/ends an outer native user
action for typing. It records synchronous `typingDispatch` separately from the
existing action-to-after-paint/offscreen-capture timing. The published-revision
counter is 20/20 for the current atomic adapter and 0/20 for the pre-change
adapter, confirming the measured source-publication paths. Both use the same
plain Rust library; the C++ adapters come from `dacd3f05b` and `7533dd076`.

Eight serial paired runs cover the exact Blazor demo document, its byte-for-byte
×128 concatenation, one million `x\n` records (including Rope's final empty
logical line), and one oversized line of `α🐝é ` repeated 200,000 times. Fixture
constructions are checked, not inferred from filenames. Before/current order
alternates by input. Each root performs twenty tail insert/Undo sequences,
seeks, scrolls and resizes. Exact source bytes and the native buffer bound remain
checked. New assertions preserve collapsed EOF selection through typing/Undo,
then retain source selection and the actual first-visible native glyph's source
offset and pixel inset through resize, alongside the source reading adjustment.
The reader is at the source head while its source caret is parked at EOF.
All eight roots pass without timeout and reap owned Xvfb; final native buffers
remain below 32,768 scalars. These assertions are executed in both adapters.

Synchronous typing dispatch, p50 / p95 in milliseconds:

| Input (UTF-8 bytes) | Before | Current |
| --- | ---: | ---: |
| Blazor (238,105) | 0.124 / 0.144 | 0.134 / 0.153 |
| Blazor ×128 (30,477,440) | 0.124 / 0.139 | 0.134 / 0.167 |
| Million LF records (2,000,000) | 0.126 / 0.139 | 0.127 / 0.153 |
| Oversized Unicode line (2,000,000) | 0.728 / 0.741 | 0.741 / 0.774 |

Current observations, all milliseconds. Read and mount/first-frame are single
observations; the other columns are p95 of twenty samples. GTK initialization
is outside both read and mount timers, so these are not cold application launch
latencies. Read includes the benchmark's stream/string work, not just storage I/O.

| Input | Read | Mount + frame | Seek | Type + frame | Scroll | Resize |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Blazor | 0.915 | 31.758 | 21.131 | 17.168 | 19.682 | 41.245 |
| Blazor ×128 | 84.631 | 59.269 | 17.650 | 17.158 | 18.599 | 40.023 |
| Million LF records | 8.724 | 30.828 | 18.500 | 16.817 | 19.425 | 38.112 |
| Oversized Unicode line | 6.306 | 40.141 | 18.425 | 17.793 | 18.810 | 41.511 |

Current native-process memory and final mounted scalars:

| Input | Mounted RSS KiB | Peak RSS KiB | Native scalars |
| --- | ---: | ---: | ---: |
| Blazor | 150,344 | 154,632 | 8,712 |
| Blazor ×128 | 214,128 | 246,760 | 8,712 |
| Million LF records | 154,232 | 158,732 | 384 |
| Oversized Unicode line | 155,356 | 157,888 | 426 |

RSS includes GTK/fonts/caches, the retained fixture string and full-string test
assertion temporaries; it is not allocator-only editor memory. Keep baseline,
final and peak readings plus all raw samples in the receipts. These are GTK
4.22.4 X11/cairo runs with wrapping and accessibility off, plain capabilities,
synthetic native actions and process order recorded. Scroll uses source
row/column adjustment writes, not physical wheel delivery. These runs do not
establish physical-key latency, statistical speedup, nonzero/soft-wrap reading anchors,
rich features arriving in the background, peer/IME throughput or other platforms.
The complete editor goal remains open, including private accessibility admission
and native Apple/Windows checks.

Transfer ignored `target/editor-handoff/atomic-benchmark-reading-replay.tar.gz`
separately: 77 checksum-verified payloads retain exact adapters/verifier/binaries,
shared source/header/library, all four fixtures, raw eight-root receipts and
viewport captures, paired JSON, build/link flags and helpers plus CPU/OS/loader
provenance. SHA-256:
`45b57b4655c78c3ecea9f65584ab8abb51bd25421baba6512f6ea9182f2705b3`.

### Publish plain GTK native actions atomically — 2026-12-01

The shipping GTK adapter now stages a plain editor's native user action in
immutable source previews while GTK updates the existing text widget immediately.
Public source snapshots retain the original revision until the action ends.
A changed-interval envelope combines deletion/insertion or disjoint native
signals into one guarded source replacement and one history checkpoint. Recheck
editability and the original source revision at commit. A refused signal or
commit discards the preview and reinstalls authoritative source, selection and
reading state; it publishes no partial source revision.

The replacement read is limited to `window_units` (32,768 UTF-16 units). A wider
native action atomically shares its final rope through guarded restore instead
of copying the entire changed envelope. That unusual path can lack a receipt.
Source-revision checks still reject stale capabilities prepared for previews;
text remains readable in the same native control. This is source publication
atomicity, not a new rendering or save-success claim.

The maintained `--plain-atomic-actions NEW_DIRECTORY` gate passes against exact
shipping adapter bytes in plain and feature-enabled GTK builds. It checks:

- Astral selected replacement exposes the original source between delete/insert,
  then publishes one exact receipt and supports one-step Undo/Redo.
- Editability revoked at commit, a refused insertion and an oversized second
  signal preserve the original source revision and directed selection.
- Disjoint head/tail edits produce the correct common replacement envelope.
- A 1,200-row two-window action exceeds the envelope budget, shares its final
  rope without inventing a receipt, and still undoes in one step.

An actual pre-change adapter fails the new gate at `Selection deletion escaped
its pending native action`. That failure is retained beside positive receipts.
Both current builds also match stock GTK text, selection, caret geometry and
pixels for nine native action states. The plain optional-capability/Input/Undo/
source-Copy gate and the feature-enabled two-replica action gate pass. The full
Rust library is freshly built with `ffi,collaboration,markdown`; the plain build
keeps Yrs and Markdown unavailable. Native library paths were independently
checked with the loader.

A separate private accessibility/row-cache adapter receives the same publication
change. External astral and Return runs pass all existing event/source/selection/
word/count/geometry checks. Selected replacement, its Undo and its Redo now each
use a 14-byte delta instead of the earlier 330,226-byte full reconciliation;
ordinary astral history remains 10 bytes per change, and Return history 8.
This counter describes notification difference discovery, not whole-operation
latency, allocations, getter scans or worker work.

The intentional Hickory difference is explicit: a native user action publishes
source at its guarded outer boundary, and loss of write authority rolls back
that whole action. GTK's text widget still applies its native signals promptly.
The private whole-source accessibility implementation is not promoted by this
production source-publication fix. General burst/IME/peer notifications, wide
fallback reconciliation, rich styles/scale, large-file timing/memory and native
Apple/Windows verification remain open with the full editor goal.

Nine final roots finish without timeout and reap owned Xvfb processes under
`G_DEBUG=fatal-criticals`; only the pre-change control intentionally exits one.
Transfer ignored `target/editor-handoff/gtk-atomic-replay.tar.gz` separately:
213 checksum-verified payloads retain exact production/baseline/private sources
and binaries, plain/full libraries, both verifier revisions, build helpers/logs,
all nine raw roots, state receipts and screenshots. SHA-256:
`4c616cf0454fec0dc5660251d48edd703f381ca220110caa9ac76ed7fbf4d065`.

### Prove adjacent Undo/Redo receipts without comparing source bytes — 2026-12-01

The shared Rust buffer now separates source-revision identity from immutable
text-state identity. Each single replacement gives its text state a weak origin
token and exact UTF-8 ranges. Restore shares the saved text token but publishes
a fresh source revision. One known adjacent relationship proves an inverse or
forward replacement; a known same-text token proves empty ranges. No source
comparison, arbitrary-history walk or retained predecessor text is needed.
Exact source-revision checks still control writes, receipts and worker admission.
Independently opened equal bytes, skipped text states and grouped edits cannot
establish an adjacent receipt and continue to return a miss.

The public C receipt ABI now accepts these proven restores; null/unrelated/missed
queries still preserve output sentinels. Six focused tests pass both with `ffi`
and with `ffi,collaboration`. The scalar-aligned replacement oracle now performs
three Undo/Redo rounds per actual edit across ASCII, astral/combining, CR/LF and
NUL fixtures, checking precise forward/inverse ranges and fresh revisions.
A multi-level saved-history walk preserves those relationships; skipped and
independently constructed same-byte states refuse them. Same-text restores
return empty ranges while keeping fresh revision identity. Weak source and text
origin tokens both fail to upgrade after the predecessor is released.
The focused stale-write and restored-coordinate-cache checks also pass; an old
projection still does not match the restored source revision.

A new plain release library is linked into the private GTK notification probe.
Four external AT-SPI roots pass: astral replacement/history, combining/history,
Return/history and an astral control forced to reconcile full text. Ordinary
insert, Undo and Redo now each use the receipt path: 10 copied bytes per astral
change and 8 per combining or Return change at document scalar 105,096. The
forced-full astral control copies 330,222 bytes for each of its first three text
changes. All retain stock-equal event payloads/positions, exact source convention,
directed selections, word ranges, counts and independent character geometry.
All four roots finish without timeout, reap Xvfb and close eight clients with
exit zero under `G_DEBUG=fatal-criticals`.

This removes full-text difference discovery for these adjacent history cases.
The coordinate worker can still scan source off-thread, and the copied-byte
counter excludes that scan, getter work and whole-operation allocation/latency.
Selected replacement publishes multiple edits, so that replacement and its
Undo/Redo still take full reconciliation (330,226 copied bytes in this fixture).
Batch/peer history, burst transactions, initial/getter work, rich scale/style,
production admission and native Apple/Windows checks remain open. Optional Yrs
compilation does not establish bounded peer notifications. The complete editor
goal remains active.

Transfer ignored `target/editor-handoff/restore-receipt-replay.tar.gz`
separately: 172 checksum-verified payloads retain exact shared sources/header/tests,
plain library, private adapter/verifier/binary, focused test/build logs, helpers,
four raw event/source/query roots and screenshots. SHA-256:
`bb179a79d5c8698207a24570c8d822083c3654cfc2a07f43007e8eed034ad525`.

### Reject late GTK coordinate work across edits and editor teardown — 2026-12-01

The maintained GTK verifier now provides
`--accessibility-index-lifecycle NEW_DIRECTORY current|stale|closed|detached`.
It requires an actual prototype worker barrier and fails if the worker never
arrives; compiling the command does not establish shipping support. A private
instrumented adapter pauses the real coordinate GTask before construction, then
reports admission after release. The replay queries an independently retained
snapshot tag through the public revision-identity ABI rather than trusting the
callback label alone.

The fixture contains an astral bee, combining accent, CRLF and eighty tail rows.
After insertion starts the worker, move the reader to vertical position 80 while
the source caret remains at 1 (or 2 after the second edit). Exact source bytes,
selection and reading state are checked; retained screenshots show the reader
away from the caret. Four final native cases pass with `G_DEBUG=fatal-criticals`:

- Current source admits a snapshot matching the editor's exact current revision.
- A second edit makes the paused request stale. Release rejects it and attaches
  no snapshot; current source, directed selection and vertical 80 remain intact.
- Closing the editor first expires its native-view weak reference. The released
  callback observes `gone` without accessing an editor.
- An external host retains the native text view while destroying its editor
  owner. The callback observes `owner-gone`; releasing the host reference then
  expires the native-view weak reference.

For closed/detached cases, source and reading are checked before teardown; no
post-destruction editor state is inferred. The open current/stale cases also
check preservation after the callback. This fixture exercises vertical 80 and
horizontal zero, not general nonzero horizontal or scale/style behavior.

A fault control deliberately admits an obsolete result. Its callback says
`accepted`, while the attached snapshot exists and fails exact-current identity.
The gate retains `passed=0` and exits one. The four positive native cases exit
zero. A separate external astral AT-SPI replay against the same instrumented
adapter passes the existing event/source/selection/word/geometry checks; both
clients exit zero and its first insertion still uses the 10-byte receipt path.
All six final roots finish without timeout and reap owned Xvfb processes.

This is a plain GTK 4.22.4 X11/cairo prototype admission/lifetime witness. It does
not establish arbitrary interleavings, queued burst-event ordering, IME/peer
changes, sanitizer coverage, large-file latency or bounded Undo/Redo. Full-source
fallbacks and synchronous initial/getter work still need production integration.
Apple/Windows and the full cross-platform editor goal remain open.

Transfer ignored `target/editor-handoff/index-lifecycle-replay.tar.gz`
separately: 114 checksum-verified payloads retain exact private sources/binaries,
shared source/header/library, both tested verifier revisions, barrier/fault
helpers, build receipts, five final native lifecycle roots and the external root,
checked source bytes, state/callback markers and captures. SHA-256:
`e45908930a40b061fde33adaae1ef9cb6926009d087d099bd8ba948fefdd3d81`.

### Consume single-edit receipts in the GTK notification prototype — 2026-12-01

The shared C ABI now exposes `hick_editor_byte_to_utf16` using the rope's exact
indexed conversion. Receipt byte endpoints need not trigger a prefix copy/scan.
The focused coordinate test passes for ASCII, CR/LF, astral/combining characters,
NUL, EOF, UTF-8 interiors, invalid/null inputs, unchanged output sentinels and
retained snapshots after closing the buffer. This is a plain `ffi` build.

The private GTK accessibility adapter now retains the announced source snapshot
and projection rather than a second full announced-text string. For an exact
single replacement with usable indexes, it reads the replacement plus untouched
neighbor scalars, expands endpoints out of CRLF interiors, normalizes that small
window and computes complete scalar payloads. The document offset comes from the
retained projection. Replacement ranges over 65,536 raw bytes per side, missing
receipts and unavailable mappings retain the explicit full reconciliation path.

The first attempt still copied both whole sources: ordinary insertion shifts a
later CRLF, so the new index is a cache miss. The final private variant queues a
GTask worker for that missing index, keeps only a weak widget reference and
admits its result only for the exact current source. Stable event delivery then
retries. One pending job is allowed per editor; no UI widget is touched by the
index worker. The tested callbacks all report current-source admission. Obsolete
result/close-pending races are not established by these successful callbacks.

Four final external-client roots pass: astral replacement/history, combining
insertion/history, Return/history and an astral control forced to reconcile full
text. The receipt path copies 10 bytes for initial astral insertion, and 8 bytes
for combining or Return, beginning at projected scalar 105,096. The forced-full
astral control copies 330,222 bytes for the same first insertion. Both produce
the same source-aware event, word-range, directed-selection, character-count and
independent native geometry outcomes as stock. All roots finish without timeout,
reap Xvfb and close eight clients with exit zero.

The first Return oracle incorrectly expected LF source bytes from Hickory.
Actual source snapshots confirmed its existing intentional CRLF preservation;
stock GtkTextView stores LF. The maintained `--text-case newline` gate now requires
the exact bytes appropriate to each fixture and the same one-scalar LF external
notification. The initial failed root remains at
`target/editor-linux/gtk-receipt-bridge-newline-initial`; the final Return root
passes insert, Undo and Redo with this explicit source convention.

This is a plain GTK 4.22.4 X11/cairo prototype, not production promotion. Undo/Redo
and multi-step selected replacement still copy/scan full sources. Initial index
construction and external getter/model work remain synchronous. Rapid changes,
obsolete workers, close-pending cleanup, IME/peers, general styles/scale and
bounded reconciliation after a missed transaction still need focused evidence.
Copied-byte counters do not measure input latency, whole-operation allocation or
memory. Apple/Windows and the full editor goal remain open.

Transfer ignored `target/editor-handoff/receipt-bridge-replay.tar.gz` separately:
171 checksum-verified payloads retain exact final shared source/header/client,
private adapter/verifier/binary, plain library, helpers/build/test logs, four raw
final roots, source states, events, query results and screenshots. SHA-256:
`8bcac9ddc52461b50f65577824916aa3acf572a9fe5ab1f14c2cb7bc7d050109`.

### Retain exact single-edit source receipts without full-text comparison — 2026-12-01

`Snapshot::change_from` and `hick_editor_snapshot_change` now return the exact
UTF-8 byte ranges of an immediate single replacement, tied to the predecessor's
immutable revision identity. The query neither scans text nor walks history.
The receipt holds only a weak predecessor reference, so keeping the new snapshot
does not retain the old text. Snapshot clones retain the receipt. Equal source
bytes in an unrelated revision do not establish a relationship.

Restores, grouped edits and missed intermediate revisions deliberately have no
receipt. An empty insertion retains the same revision; replacing identical text
still records the replacement operation. A miss is not proof of unchanged text
and must not trigger a hidden full scan on the input path. Raw source byte ranges
also need projection-aware neighbor handling when CR/LF join or separate.

Five focused tests pass with `ffi` and with `ffi,collaboration`: scalar-aligned
replacement reconstruction across ASCII, astral/combining, CRLF and NUL fixtures;
exact predecessor/clone versus unrelated/skipped revisions; identical replacement,
empty insertion/deletion; weak predecessor text release; and C ABI null/aliased
outputs, no partial writes on misses and restore refusal. Failed source edits
preserve the current revision. No broad regression checks were run.

A compiled C11 caller using the public header and a new plain release library
retains both snapshots after closing the mutable buffer, reads the inserted byte,
checks source ranges and verifies unchanged output sentinels on a miss. Nine
100,000-query samples per fixture give these median receipt-query costs:

| Input | UTF-8 bytes | Median µs/query |
| --- | ---: | ---: |
| Actual Blazor demo document | 238,105 | 0.019811 |
| Blazor ×128 | 30,477,440 | 0.009754 |
| Million LF lines | 2,000,000 | 0.009736 |
| Oversized Unicode line | 2,000,000 | 0.009749 |

These are local Linux query measurements, not an input-latency promise or an edit,
open, parse, scroll, resize or memory benchmark. The GTK accessibility prototype
still copies/scans full text; consuming receipts, bounded reconciliation after a
miss, worker admission and native host checks remain required. This change does
not promote that prototype or complete the cross-platform goal.

Transfer ignored `target/editor-handoff/change-receipt-replay.tar.gz`
separately: 18 checksum-verified payloads contain exact shared sources/header/tests,
plain release library, C11 caller/binary, four fixtures, focused test/build logs,
raw timing results and pairing metadata. SHA-256:
`eb88d932008cdf24ad7deb1b419cfa6755c882a8efe389111c71811a20f84a66`.

### Verify external word ranges against source and stock — 2026-12-01

The maintained external AT-SPI client now calls `GetStringAtOffset` with word
granularity at document offsets 0 and 1, immediately before/at the caret, the
final newline and EOF after every action. Require stock-equal text and scalar
endpoints plus exact reconstruction from the whole accessible source. Retain
all answers with the event, source, selection and independent geometry records.
This checks external word navigation rather than inferring it from whole text.

The full-feature private probe passes eight astral replacement/history actions;
the plain probe passes four combining-mark insertion/history actions. Both
match stock at all queried positions. Initially `second ` spans 105,091–105,098;
after astral insertion `second🐝 ` spans 105,091–105,099. EOF returns the empty
range 105,103–105,103 initially and 105,104–105,104 after insertion. Every returned
range reconstructs its text from the corresponding source scalars.

A negative adapter restores only inherited `get_contents_at`, leaving the
correct whole-text, notifications, geometry and attribute bridge in place.
The final gate fails: head queries return two U+200E padding marks instead of
`α🐝 `, while tail queries return empty mounted EOF 12,325 instead of the source
word/range. Both clients still complete their input/history sequence. All three
final roots finish without timeout, reap owned Xvfb and close six clients with
exit zero; the negative outer gate intentionally exits one.

This establishes only the selected word queries in the GTK 4.22.4 X11/cairo
fixture and its Unicode edits. Arbitrary languages, sentence/visual-line ranges,
rich styles, scale, real screenreader interaction, IME/peers, bounded background
work and production integration remain open, alongside Apple/Windows checks.
The prototype still performs synchronous full-source work and is not promoted.

Transfer ignored `target/editor-handoff/gtk-external-words-replay.tar.gz`
separately: 146 checksum-verified payloads include the exact final client,
private positive/negative adapters and binaries, full/plain Rust libraries,
source/header, build helpers and raw final queries/events/states/screenshots.
SHA-256: `c987f4ce4bca045df31b28ff3e24e30ec0c5d9f00768056f930273eaa9c9cc99`.

### Match external counts and geometry to native character bounds — 2026-12-01

The maintained external AT-SPI gate now checks character count, plain document-
head attribute runs, character bounds in window coordinates and visible glyph
hit testing after every action. The native client records an independent
GtkTextView iterator rectangle, its public transform into the containing window,
and visibility. Compare exact rectangles with AT-SPI; query source offset at an
interior point from the native rectangle rather than from the accessible
rectangle being tested. This avoids accepting two mutually consistent but
misplaced accessible getters. Raw query results are retained before failure.

Full-feature and plain private probes pass the eight-action astral replacement
case; ASCII and combining cases also pass. Character count follows the whole
source (105,103 before insertion, 105,104 afterward), not the mounted slice.
Plain-head attributes agree with stock. External rectangles match the actual
native iterator bounds, and visible hit tests return source scalar 105,097 or
105,098 as appropriate. The stock caret-only tail action initially remains
offscreen: retain its native/external `[48,55108,8,16]` rectangle and explicitly
skip an onscreen hit test there. Subsequent typing brings the stock glyph into
view. Embedded and stock allocation/reading origins can differ; each external
rectangle must agree with its own rendered native control.

A geometry-specific negative adapter restores only inherited native extents and
point lookup, keeping whole-source text and the corrected notification bridge.
Its text events still match stock, but its rectangle is `[0,-6285,0,0]` instead
of native `[48,187,8,16]`, and hit lookup returns mounted 12,319 instead of
source 105,097. The final gate fails while retaining those values. Text-event
success therefore cannot hide incorrect external geometry.

This is the wide wrapped GTK 4.22.4 X11/cairo fixture at its current font/scale.
Plain-head attribute equality does not establish arbitrary offscreen rich
styles. General ranges, HiDPI, caret/selection event ordering, real screenreader
use, IME/peers, concurrent arrival and large-file responsiveness remain open.
The private adapter is not promoted, and host asynchronous admission plus the
complete Apple/Windows/cross-platform goal remain required.

Transfer ignored `target/editor-handoff/gtk-external-queries-replay.tar.gz`
separately: 222 checksum-verified payloads include exact verifier/client,
private positive/negative sources and binaries, current full/plain libraries,
shared sources/header, GTK reference, helpers, raw queries/events/source states
and screenshots. Five native roots retain four successes and one failure;
all finish without timeout, reap Xvfb and close all ten clients with exit zero.
SHA-256:
`126ee11b0814b5e6dcd1291f0c462868c586f7c8c417aedda3ecdf10549a5737`.

### Verify Unicode event payloads and directed replacement history — 2026-12-01

The maintained external AT-SPI driver now accepts `--text-case ascii`,
`--text-case astral` and `--text-case combining`; ASCII remains the default.
The astral case types 🐝 through a real Unicode X11 keysym, performs Undo/Redo,
selects it backward with Shift+Left, replaces it with 👝, then replays that
replacement's Undo/Redo. The two emoji share leading and trailing UTF-8 bytes,
so both notification-boundary guards must preserve complete scalar payloads.
The combining case inserts U+0301 beside the existing `d` and replays history.
These use GTK's simple input context, not an external IME composition scenario.

The driver now compares directed native source selections with stock in
projected scalar coordinates and independently checks AT-SPI selection ranges.
Conversion from authored UTF-16 rejects out-of-source, split-surrogate and CRLF
interior positions. Stock's actual selection after replacement Undo is the
reference; its backward `[105098,105097]` selection must survive in Hickory too.
Whole accessible text, authored source and accessible caret remain exact checks.

Final full-feature and plain private probes pass astral replacement and combining
input. The original ASCII case also passes after the selection checks were
strengthened. Both stock and bridge produce astral action text-event counts
`0,1,1,1,0,2,2,2`: remount and selection emit no text changes; replacement,
Undo and Redo each emit the correct delete/insert pair at scalar 105,097,
length one, with complete 🐝/👝 payloads. Source UTF-16 uses two units for each
emoji, while U+0301 uses one and joins a visual grapheme. The pre-bridge current-
library control fails with counts `3,1,3,3,0,2,3,3`, preserving the negative gate.

This establishes these keyboard/text-event and final selection states in the
wide wrapped Linux X11 fixture. Full caret/selection notification ordering,
real screenreader use, external IME, peers, rapid overlapping actions,
capability arrival and large-file input/memory remain unverified. The private
bridge still copies whole projected source and is not promoted. The original
cross-platform goal, asynchronous host admission and Apple/Windows checks remain
open; this checkpoint changes only the maintained verifier and evidence.

Transfer ignored `target/editor-handoff/gtk-atspi-unicode-replay.tar.gz`
separately for 246 checksum-verified payloads: the exact final verifier, private
bridge/control sources and binaries, current full/plain Rust libraries and
sources/header, helpers, six native run roots, raw events/source states and
screenshots. Five successes and one retained failure finish without timeout,
reap owned Xvfb and close all twelve clients with exit zero. SHA-256:
`f0137e4160f8e1f7161b8af5397d4a41d3be3028f91b3ddf371e88c0c8e3251d`.

### Reuse live coordinate vectors after verified edits — 2026-12-01

The shared Rust/C ABI now offers `SourceProjection::try_new` and
`hick_editor_projection_try_open`. They only upgrade live verified metadata;
a cold, expired, busy or unproven cache returns a miss without scanning source
or waiting for its cache lock. Queue ordinary projection construction on a
worker after a miss. Keep the previous projection live while editing and trying
the new revision; snapshots alone retain only weak cache references, so Undo
snapshots do not pin every full CRLF vector.

Revision-local caches reuse scalar-position vectors for CRLF-free text, edits
after the final CRLF, and scalar-count-preserving edits that touch no pair.
Replacement text and both joins must not create CRLF; batches check each actual
intermediate rope. Source byte/UTF-16 metrics always come from the new rope.
Restores may reuse a saved live vector but publish a fresh source identity;
sharing coordinate data never makes old source handles current. Construction
still uses the worker path when reuse cannot be proved.

Eight focused projection tests pass in plain and full-feature builds. They
include 36,712 short replacements against an independent streaming oracle,
all 5,461 earlier line-ending sequences, partition boundaries, adjacent batch
joins, Unicode scalar-preserving changes, restores, weak expiry, a held-lock
miss and a worker completing for an older revision. Two C11 warnings-as-errors
executables pass the new API's ownership/revision/surrogate/expiry checks and
the existing 4,096-block retained-source checks.

Observed Linux release C ABI harness medians in microseconds, seven paired
samples after warmup with the previous projection kept live:

| Edit/input | Previous full refresh | Cached-path refresh |
| --- | ---: | ---: |
| Actual Blazor, tail edit | 181.591 | 1.232 |
| Blazor ×128, tail edit | 24467.625 | 2.074 |
| Million LF lines, body insertion | 6647.922 | 2.274 |
| Million CRLF lines, tail edit | 14778.173 | 2.315 |
| Oversized Unicode line, tail edit | 5913.111 | 1.573 |
| Blazor ×128, insertion before later CRLF | 24914.496 | 24729.077 |
| Blazor ×128, scalar-preserving Unicode replacement | 24805.551 | 2.295 |

The length-changing body edit correctly misses; its lookup alone takes about
1.2 microseconds, followed by full construction. The harness calls that
construction inline; native hosts must queue it on a worker. Other cases hit. Each result checks exact current revision, projected length and UTF-16 EOF.
These include Python/C dispatch and are core refresh measurements, not UI input
latency guarantees. Cold construction, other edits and host scheduling still
need worker admission; the private GTK event bridge still copies full text.

Relinked full/plain private GTK probes also pass the external AT-SPI text-event,
whole-source, caret and authored UTF-16 selection replay. Both owned native roots
finish without timeout, reap Xvfb and close both clients successfully. Native
Apple/Windows, host asynchronous integration and the original full goal remain
open. This checkpoint changes the shared core/API and focused tests; it does
not promote the private GTK accessibility adapter.

Transfer ignored `target/editor-handoff/projection-cache-replay.tar.gz`
separately for 103 checksum-verified payloads: exact new/baseline sources and
libraries, raw paired samples and helper, C executables/source, focused test and
build receipts, native probes/drivers, event streams, states and screenshots.
SHA-256:
`23a92eaf86bb2388fbc641c5c9cf59076800f9acd207696a4574226deac6984b`.

### Compare external AT-SPI text-change events — 2026-12-01

A maintained Linux verifier now runs stock and embedded GTK controls inside an
owned Xvfb and private session/accessibility bus:
`/usr/bin/python3 crates/hick-editor/examples/gtk/verify_atspi_events.py VERIFIER NEWDIR --xvfb PATH`.
It uses the existing wide wrapped native client, registers an actual external
AT-SPI listener, drives real X11 keyboard input, and retains source snapshots,
screenshots and event payloads. Ownership maps now locate both process and
behavior fragments. Existing explanation gaps and historical counts are retained.

This exposes a failure direct getters did not catch. Both previous and current
shared Rust libraries with the pre-bridge private adapter report whole text and
correct final source/caret, but a source-preserving remount emits three false
text-change events. Typing `x` is announced at mounted offset 12,319 with payload
`🐝`, instead of document scalar 105,097 with `x`. Undo/Redo each announce three
mounted-buffer events. Stock emits no text change for remount and exactly one
correct insert/delete/insert for typing, Undo and Redo.

A private bridge blocks the native buffer insert/delete accessibility handlers
(one matched handler per signal in this GTK build), waits for a stable edit,
and emits source-coordinate text deltas. A temporary payload supplies the old
removed text when GTK packages a removal event. Full and plain probes linked
against the latest `ec32afcee` Rust libraries now match stock: event counts
`0,1,1,1`, offset 105,097, length one, payload `x`. Whole accessible text,
authored bytes, accessible caret and collapsed authored UTF-16 selection agree
after every final-run action. Both clients exit zero in every retained run.
The current-library pre-bridge control still fails the same event assertions.

This is external AT-SPI text-change evidence, not screenreader acceptance or
complete notification parity. Caret/selection event ordering is recorded but
not compared. Unicode and CRLF surround an ASCII mutation; Unicode replacement
payloads, IME, peers, rapid transactions, style arrival and pending-close cases
remain unverified. The prototype copies and normalizes full source and compares
full projected strings; its timer and handler interception need a bounded,
reviewed source-change mechanism before production. Synchronous projection
admission also remains open. Shipping adapter code is unchanged by this
checkpoint; Git adds the reusable verifier and its maintained construction.

Transfer ignored `target/editor-handoff/gtk-atspi-events-replay.tar.gz`
separately for 189 checksum-verified payloads. Five paired native roots retain
three successes and two failures: the original external control/bridge pair
and the final full/plain/control runs. All finish without timeout, reap owned
Xvfb, and record terminal client status. The archive includes exact private
adapters/binaries, final and initial drivers, full/plain current and earlier
libraries with source pairing, shared sources/header, GTK reference, helpers,
build receipts, raw events, source states and screenshots. SHA-256:
`795209a0211990e56d382024346e26bb8350e29704573ea6563c606d6f243933`.
Keep the complete cross-platform goal and native Apple/Windows checks open.

### Reduce shared CRLF projection construction cost — 2026-12-01

The maintained shared Rust `SourceProjection` now scans rope chunks for CRLF
byte pairs and counts disjoint scalar spans. ASCII chunks use byte offsets
directly. Carry a trailing CR across chunk boundaries and empty chunks. The
index still stores only CRLF interior positions, retains source identity and
uses the existing query conversions; no source copy or synchronous Buffer-open
work was added. Construction remains linear and must run on a worker.

Three focused projection tests pass in plain `ffi` and full
`ffi,markdown,collaboration` builds: fixed mixed boundaries/lifetime/invalid
outputs, all 5,461 short line-ending sequences, and every UTF-8 partition plus
chunk widths 1–8 of repeated Unicode/CRLF/NUL content. The C11 warnings-as-errors
ABI executable also passes 4,096 Unicode blocks, CRLF/surrogate guards and
retained revisions after all source handles close.

Linux release `ffi`-only construction medians in milliseconds, seven samples
per variant after warmup, with alternating baseline/candidate order:

| Input | Previous library | Chunk scan |
| --- | ---: | ---: |
| Actual Blazor demo, 238,105 bytes | 0.675 | 0.184 |
| Blazor ×128, 30,477,440 bytes | 89.569 | 24.396 |
| One million Unicode CRLF lines | 37.737 | 14.711 |
| One oversized Unicode line | 28.769 | 5.843 |
| Eight million adjacent CRLF pairs | 75.441 | 60.587 |

These measure projection construction including index allocation, excluding
snapshot opening, text preparation, queries and destruction. Each constructed
index's length and EOF mapping are checked separately. They do not establish
editor open/input latency or peak memory. The first general-chunk attempt was
about 5% slower on dense CRLF; its source/library/raw batch is retained. The
ASCII path improves every median in the final paired batch. Host timing varies
between batches; compare each candidate with its interleaved baseline.

Transfer ignored `target/editor-handoff/projection-chunk-scan-replay.tar.gz`
separately: 28 checksum-verified payloads include previous/first/final libraries
and source pairing, raw samples, deterministic replay helper and Blazor input,
C ABI executable/source, build/test receipts and manifests. SHA-256:
`edbac19ecdd10911af800b5364a5e745fffab255c9461a17f04fe91fecd660e2`.
The current Rust change and partition test are maintained in Git. Native
prototype calls that construct indexes synchronously still need asynchronous
admission; this optimization does not complete that work. Keep native host,
accessibility integration and the original cross-platform goal open.

### Map native attribute queries and returned runs to source — 2026-12-01

The maintained `--accessibility-attributes-only NEWDIR` gate compares stock
GTK defaults and explicit attribute runs in a 30,005-scalar fixture: a CRLF
header followed by the oversized Unicode paragraph. Apply the same native bold
tag across twenty tail scalars, including astral/combining content, leaving four
trailing scalars unstyled. Query the document head, both sides of normalized
CRLF, two styled tail positions and EOF; sort unordered attribute triples while
preserving exact names, values, starts and lengths.

The previous private adapter fails this gate. At document offset zero it
publishes rendering-prefix attributes `editable=false` and `rise=972` over two
scalars, though the authored head is plain. Both styled tail queries disappear
because inherited lookup treats document offsets as mounted-buffer offsets.
Native defaults already match stock. These failures are separate from text,
word and geometry results and remain captured rather than inferred from those.

A new private callback maps query offsets through the retained source projection
and mounted scalar boundaries, skips source-collapsed prefix metadata, and maps
each returned native attribute range back to projected document scalars. For an
unmounted unstyled paragraph it queries a fresh native paragraph model without
injecting the font tag used for shaping models. Full-feature and plain variants
match all six queries plus defaults: the bold range is exactly `29981+20`.
Source bytes, directed selection and native scroll remain unchanged.

This is scoped attribute-coordinate evidence. The style is an explicit native
fixture, not a parsed rich-document result. The offscreen model does not retain
arbitrary authored/rich styles; unstyled-head success cannot establish that.
Style retirement, arrival/IME, readonly semantics, notifications, external
AT-SPI/screenreader behavior and large-file construction/query costs remain
unverified. The callback is private and shipping adapter code is unchanged by
this checkpoint. Keep the complete cross-platform goal open.

Five native roots finish without timeout and reap owned Xvfb: three scoped
successes and two retained failures, including the original two-probe fixture.
Transfer ignored `target/editor-handoff/gtk-a11y-attribute-replay.tar.gz`
separately for 55 checksum-verified payloads: exact adapter/verifier variants,
matched binaries, current full/plain libraries and Rust sources/header,
native GTK reference, replay/build helpers, raw receipts and captures. SHA-256:
`79ded61fad545f9981cf78ced187424e9f414d01bab74c5b13aec41d8051d6c4`.
Git contains the focused verifier and maintained evidence, not the private
callback or ignored replay archive.

### Align native EOF and validate private paragraph distances — 2026-12-01

The shipping GTK adapter now bottom-aligns an explicit source-EOF reveal. Other
requested positions retain top alignment; a retained reading checkpoint still
restores its own viewport. Native GTK can have one extra content pixel beneath
the EOF caret with mixed fallback-font metrics. Clamping a top-aligned EOF
request to the content limit put the viewport one pixel below stock's explicit
bottom-aligned caret. The maintained `--eof-alignment-only NEWDIR` command
isolates this behavior using mounted native glyph bounds and source mapping,
independently of whole-document accessibility support.

Full-feature and plain shipping adapters now agree with stock exactly:
`xywh=289,200,8,16`, visible glyph, correct authored UTF-16 mapping, unchanged
source bytes and EOF selection. The pre-fix shipping adapter fails the identical
check with `y=199`. Both fixed builds also pass the existing focused native
accessible text/selection and horizontal edit/history replay. These are scoped
native X11/cairo checks, not broad regression results.

The private offscreen geometry model also makes progress. Its first allocation
must cover all paragraph layout; expanding a model after its initial allocation
did not revalidate earlier heights. Giving the initial model a large height
fixes the large paragraph-distance error but initially leaves all rectangles
one pixel above stock. Combining this with EOF bottom alignment passes all nine
hits and twelve exact bounds in the multi-paragraph fixture, full and plain;
the full build also passes the original single-paragraph fixture. Queries keep
source, directed selection and native scroll unchanged. This supersedes the
specific correctness failures below for these paired private binaries.

The private allocation uses a very large synthetic height and synchronously
constructs/shapes full-source text. It remains unsuitable as the accepted
large-file mechanism and is not in shipping code. General range bounds,
paragraph styles, scale, IME/capability arrival, attributes, notifications,
external AT-SPI/screenreader behavior and input/memory costs still need evidence.
Keep the original shared-editor and native Apple/Windows goal open.

Nine retained native roots finish without timeout and reap owned Xvfb: seven
successes, the pre-fix shipping failure, and the intermediate one-pixel private
failure. Transfer ignored `target/editor-handoff/gtk-tail-alignment-replay.tar.gz`
separately for 149 checksum-verified payloads: exact production/private/control
adapters and verifiers, binaries, full/plain Rust libraries and sources/header,
GTK implementation references, build/replay helpers, raw receipts and captures.
SHA-256:
`e8d06bfe8e3df026cc17a7903036e627eb5679833d5d5cac492f370841915f95`.
Git contains the shipping EOF fix, focused verifier and maintained evidence;
the private adapter/archive need separate transfer.

### GTK multi-paragraph geometry exposes remaining gaps — 2026-12-01

Run the maintained `--accessibility-multiline-only NEWDIR` command against the
private geometry adapter. It keeps the original window gate and adds CRLF every
seven mixed Latin/Hebrew/Japanese chunks: 39,771 projected scalars across many
paragraphs. Both full-feature and plain Rust variants expose the complete text,
correct caret/word/head actions, nine correct source hit offsets, and unchanged
source bytes, directed selection and scroll. Both fail all twelve exact bounds.
Visible rectangles are one pixel above stock. Offscreen head y is -128 instead
of -12,986; midpoint y is 141 instead of -6,403. These failures remain acceptance
gaps; the previous single-paragraph pass cannot establish general geometry.
The plain variant separately passes the original single-paragraph gate.

Inspecting native GTK confirms separate incremental layout validation. The
unparented full-source model does not provide trustworthy global paragraph
heights immediately after construction. Two private attempts—querying every
logical line location and reallocating the model with a very large height—retain
the wrong offscreen values. Neither is a repair, and no such code was promoted.
The one-pixel mounted displacement is separately unresolved. Keep comparisons
exact and fix actual layout/reading alignment rather than accepting an arbitrary
rectangle tolerance. A future model needs authoritative paragraph layout and
must preserve responsive input; synchronously shaping a second full document
has not met the large-file requirement.

All five retained X11/cairo native roots terminate without timeout and reap
owned Xvfb: the plain single-paragraph success and four retained failures.
Transfer ignored `target/editor-handoff/gtk-a11y-multiline-geometry-replay.tar.gz`
separately for 89 checksum-verified payloads: exact verifier and private adapter
variants, binaries, full/plain libraries, shared Rust sources/header, receipts
and screenshots. SHA-256:
`b96f078b361263f572fe5acf4d4ab2a6f07472efd88a950b787788d95e860987`.
The shipping adapter remains unchanged. Source attributes, notifications,
external assistive behavior, styles/scale, capability arrival/performance and
native Apple/Windows checks remain required by the original goal.

### GTK source geometry compared with stock — 2026-12-01

The private geometry prototype now builds after removing `const` from its
owned model return. This supersedes the compile-only checkpoint below. The
maintained `--accessibility-window-only` verifier now checks nine widget-point
hits and twelve single-character rectangles in the 30,000-scalar Unicode
paragraph. It explicitly scrolls stock to EOF and repeats embedded reveal after
row layout; the first setup only set the stock caret, leaving its view at the
head, and its raw mismatches were not accepted as geometry evidence.

With aligned tail views, all nine hit offsets and twelve rectangles agree,
including offscreen document head and midpoint. Source bytes, directed
selection and native scroll survive the queries. The geometry adapter maps
mounted hit offsets through source coordinates, delegates mounted bounds, and
translates offscreen bounds from a full-source native model using a visible
anchor. The earlier boundary-only adapter fails this same verifier with mounted
hit offsets (first hit 11,131 instead of 29,258). The geometry variant also passes
the focused 490-query Unicode boundary corpus after factoring model creation.
All three retained native runs finish without timeout and reap their owned Xvfb.

This is private X11/cairo GTK 4.22.4 evidence using the full-feature Rust library,
one font/scale and one wrapped paragraph. Shipping adapter code is unchanged.
Full-source model allocation/query costs, compound/multiple-paragraph geometry,
style variation, HiDPI, IME/capability arrival, attributes, notifications and
external AT-SPI/screenreader behavior remain unverified. The plain-feature
geometry variant has not run. Keep the original cross-platform goal open.

Transfer ignored `target/editor-handoff/gtk-a11y-geometry-replay.tar.gz`
separately: 46 checksum-verified payloads include exact final verifier,
geometry/control adapters and binaries, current Rust sources/header/library,
three raw run roots, geometry receipts and screenshots. SHA-256:
`ad1d891461ad96439bfc5605191673e31465ba2a4cf2e573e15c0547202cb2c4`.
Git contains the verifier and this evidence, not the private adapter/archive.

### Final Linux handoff checkpoint — 2026-12-01

The verified boundary corpus and focused receipts are committed in `1fb8c65f4`
and pushed. Start the Mac continuation from that revision plus this handoff
update. The native Apple/iOS and Windows checks remain required; follow the
preparation and goal above. Monitor subsequent post-commit checks yourself with
`just checks-status`; this session does not monitor regression status.

Accessibility geometry remains an explicit next task. A final ignored Linux
prototype, `target/editor-linux/gtk-a11y-geometry-probe.cpp`, attempts source
coordinate hit testing and offscreen bounds through a native paragraph model.
Its first build failed on copying a `std::unique_ptr` at the model helper return.
It has no runtime evidence and is not a production change or an accepted fix.
The prototype and `/tmp/hickory-a11y-geometry-build.log` are local scratch files,
not part of the pushed checkout. Continue from the maintained verifier and the
checksum-verified boundary replay archive below; that archive does not contain
this unfinished geometry experiment. Verify visible and offscreen bounds, hit
testing, source/selection/scroll preservation, attributes, notifications and
external assistive behavior before accepting source accessibility.

### GTK logical boundaries and cached wrapped rows — 2026-12-01

A private acceleration replaces repeated paragraph-model shaping with
[Pango logical attributes](https://docs.gtk.org/Pango/func.get_log_attrs.html)
for character/word/sentence queries and direct paragraph bounds. It preserves
complete paragraph context rather than using a short substring. Wrapped-line
queries reuse the existing background row result only when source, paragraph
and captured style match; other calls retain the native-model fallback.

The first accelerated run matches all 50 oversized-query comparisons, with an
observed maximum of 9.377 ms. Forcing the old model in the same binary also
matches all 50 but peaks at 101.377 ms. Diagnostics show 40 logical-boundary
answers, four cached-row hits and six short native-model fallbacks in the fast
run. These are direct query observations, not an input-latency or large-file
acceptance claim.

The maintained `--accessibility-boundary-corpus-only NEW_DIRECTORY` witness now
checks every scalar position plus EOF in a compact mixed corpus: 98 positions
across five granularities, or 490 comparisons. It includes punctuation, joined
emoji/flags, combining marks, Arabic/Hebrew/CJK/Thai, CRLF, Unicode separators and
empty lines. The initial fast implementation fails 23 comparisons around the
separators, while forced native lookup passes all 490. A logical rope line can
contain multiple native paragraphs; treating it as one boundary context is
incorrect. Keep native fallback for U+2028/U+2029 compound lines until their
semantic partitioning and row gaps are handled explicitly.

The guarded full and plain candidates pass all 490 corpus comparisons and all
50 oversized comparisons with source, selection and reading adjustments intact.
Disabling that separator guard in the same final binary reproduces exactly the
23 mismatches; they remain failed controls. Final oversized maxima are 9.085 ms
full and 9.044 ms plain; corpus maxima are 0.742/0.691 ms. Per-query paragraph
scans, lazy synchronous source-index construction and cold/compound fallbacks
still need work before production. Geometry/attributes, notifications, external
assistive behavior, capability arrival and giant-file memory remain unverified.

All nine native roots finish without timeout and reap owned Xvfb: seven scoped
successes and two retained failures. Transfer ignored
`target/editor-handoff/gtk-a11y-boundary-replay.tar.gz` separately for 94 checksum-
verified payloads: exact guarded/unguarded C++ and verifier/binary variants,
current full/plain Rust libraries and inputs, controls, raw query/reading
receipts, PNGs and helpers. SHA-256:
`e4b71260ebe1d76d79d57db8bdaa76a37d9f2abb90aba746f50b28ef1df4f42d`.
The shipping GTK adapter is unchanged. Keep the full shared-editor goal open,
including production cache/accessibility integration, general shaping/styles,
peers, performance and native Apple/Windows checks.

### GTK native paragraph granularity and query cost — 2026-12-01

A private source-paragraph prototype now answers `get_contents_at` by delegating
to native GTK on a temporary, unparented paragraph model, then translating its
local offsets back to document coordinates. It preserves the source view and
selection. Inspection of [GTK 4.22.4's text-view implementation](https://github.com/GNOME/gtk/blob/4.22.4/gtk/gtktextview.c#L10720)
confirmed that inherited lookup uses the mounted buffer's line layout. The
prototype uses public GTK operations; it does not copy upstream implementation.

The original paragraph model passes the EOF word check and small accessibility
suite, but matches only 46 of 50 broader queries. Four wrapped-line ranges differ
because the unparented model does not inherit the live view's resolved font.
Copying that font and language onto the model fixes those differences. Full and
plain builds then match all 50 character/word/sentence/line/paragraph queries
at ten positions in a large Unicode paragraph, with CRLF context, combining and
astral characters, Hebrew/Japanese, punctuation and EOF. Exact source, directed
selection and native scroll adjustments remain unchanged. The full revised
candidate also passes the word/window and small-file gates.

The maintained `--accessibility-granularity-only NEW_DIRECTORY` witness retains
each returned text/range and query duration. Its window-word companion now
checks the interface's advertised character count before sending a native
request. A missing whole-document word still fails; it is recorded as not
queried instead of sending an invalid offset to native Pango. Production's
window check fails with that guard, and its matrix matches zero of 50 cases,
including 15 unadvertised requests that are safely skipped and never counted
as passes.

The plain candidate links a dedicated release Rust build with
`--no-default-features --features ffi`. Its recorded dependency tree excludes
Yrs/Markdown, and replica exports are absent while projection exports remain.
Correct paragraph queries do not require the optional collaboration engine.

Performance is not accepted: the full candidate's 20 large-paragraph queries
cost 86.897–93.424 ms each; its stock comparison peaks at 0.227 ms. Plain peaks
at 99.075 ms. The 0.339 ms full-candidate median includes many short-paragraph
queries and must not stand in for the oversized paragraph cost. These are direct
query timings, not an editor input-latency measurement. Synchronous model
construction/shaping needs reuse or background preparation before integration.
Geometry/attributes, notifications, external assistive behavior and capability
arrival still require coherent source-coordinate verification.

All nine native roots terminate without timeout and reap owned Xvfb: six scoped
successes and three retained failures. Transfer ignored
`target/editor-handoff/gtk-a11y-gran-replay.tar.gz` separately for 154 checksum-
verified payloads: exact prototype/production/verifier and full/plain Rust
variants, raw query/reading receipts, PNGs, source-reference hashes and helpers.
SHA-256: `dec08af897bb24ba246267c7bbfe1d4347a56c10e3f01efab004daa32f5e4ef8`.
The shipping GTK adapter is unchanged. Cache integration, general shaping/styles,
peers, memory/latency and native Apple/Windows checks remain open, and the
complete shared-editor goal is unchanged.

### GTK source-query prototype and whole-word gate — 2026-12-01

A private GTK interface prototype uses the shared source projection for full
contents, caret queries, range queries/setters and caret setters. Against the
original three-part whole-document check, it exposes all 30000 normalized source
scalars without the two rendering markers, reports EOF caret30000 and maps
accessible caret zero to authored source zero from mounted head18854. The
production adapter is unchanged. These are direct native-interface observations,
not external AT-SPI/screenreader acceptance.

The small native suite catches the first prototype's range direction: a range
starting at4 with length6 must leave the caret at4 as stock GTK does, not10.
The revised prototype sets anchor=end/caret=start, then passes the existing
small-file text/range, Unicode edit and history suite. Preserve the initial
failed direction receipt rather than counting every native attempt as passing.

The maintained whole-document gate now also calls `get_contents_at` for WORD
near EOF and compares both text and returned document offsets against stock.
Stock returns29989..30000 for probe29990. The prototypes still inherit that
callback and fail the expanded check even though full contents, EOF caret and
head action pass. Both the retained production runtime and a production-adapter
build linked against current Rust also fail the expanded gate: only11815 source
scalars are exposed, accessible zero reaches source18913, and word lookup is
wrong. This guards against calling a few corrected getters full accessibility.

Seven retained native roots finish without timeout and reap owned Xvfb: the
old three-part prototype check and corrected small suite pass; the initial small
suite, two expanded prototype checks and two production controls fail. These are
scoped observations, not seven editor passes. The dedicated full-feature Rust
build leaves earlier runtime libraries intact. An initial prototype link used
the old library search path; corrected build helpers use the current isolated
library and record its actual loaded path.

The candidate remains private. It constructs the index lazily and synchronously
and uses full-range C++ projection allocation during text reads; responsiveness
and memory acceptance are not established. Granular lookup, geometry/attributes,
notifications and capability arrival still need coherent source-coordinate
handling. Do not ship this partial interface or treat the small-suite pass as a
substitute for the failing whole-document check.

Transfer ignored `target/editor-handoff/gtk-a11y-source-replay.tar.gz`
separately for 139 checksum-verified payloads: exact prototype/production C++
and verifier variants, current Rust source/library and retained production
library, seven raw run roots, successful/failed controls, PNGs and helpers.
SHA-256: `75ee8e2e685e7e969c1bfa89673ce36eebc95e37809e675eeb0a8fd3cd1ec642`.
Source pairing for the older production Rust runtime remains with earlier
records; the current-Rust control is paired here. Cache integration, general
shaping/styles, peers, performance and native Apple/Windows checks remain open,
and the complete shared-editor goal stays unchanged.

### Shared CRLF projection index for accessibility coordinates — 2026-12-01

The maintained `SourceProjection` retains an immutable source revision and maps
coordinates where CRLF counts as one scalar. Construction scans source once and
stores only CRLF interior positions, without copying document text or changing
the normal buffer opening/edit path. Hosts must build this optional index on a
worker and check exact revision identity before admitting the result. Queries
binary-search the index and use the rope's authored-scalar/UTF-16 conversions.

The additive opaque C projection handle supports construction/release, revision
matching, projected length and both coordinate directions. EOF is accepted;
source positions inside CRLF or a surrogate pair are refused. Invalid/null
conversions leave outputs unchanged. Bare CR, NUL, combining and astral scalars
keep their count; visible control glyphs and prose-folded spaces remain host
rendering choices. This map does not itself retrieve text or implement native
accessibility geometry/events.

Two focused Rust witnesses pass. One checks fixed mixed Unicode/line-ending
boundaries, null/invalid arguments, source-revision admission and index lifetime
after all source handles are released. The other checks every one of 5461
strings up to six scalars from ASCII/CR/LF/astral input against an independent
streaming boundary list. A real C11 caller, compiled with warnings as errors,
passes 4096 Unicode blocks across rope nodes, CRLF/surrogate refusal and old/new
EOF mappings after a CRLF-to-LF edit. Projected character counts stay equal while
source offsets change, so stale-index rejection remains necessary.

Repeat the focused Rust checks with:

```sh
cargo test --locked -p hick-editor --features ffi --lib source_projection_
```

The dedicated `target/editor-projection-ffi` build preserves previous native
runtime libraries. Transfer ignored `target/editor-handoff/crlf-projection-replay.tar.gz`
separately for 15 checksum-verified payloads: exact Rust/header/library inputs,
C source/binary, compiler/link info and focused logs. SHA-256:
`b5e298e9569506c645422cbd219815074278598016bce7e780850505d175c35f`.
GTK still needs a coherent source-backed accessible text, caret/range, geometry
and notification implementation using this layer. The earlier native failures,
cache integration, general shaping/styles, peers, performance and native
Apple/Windows checks remain open; the complete shared-editor goal is unchanged.

### Shared authored-scalar coordinate foundation — 2026-12-01

The maintained Rust snapshot now exposes `len_scalars`, `scalar_to_utf16` and
`utf16_to_scalar` using the rope's indexed coordinates. The existing UTF-16/byte
conversion reuses the checked scalar boundary. Additive C exports provide
`hick_editor_scalar_length`, `hick_editor_scalar_to_utf16` and
`hick_editor_utf16_to_scalar` on retained immutable snapshots. EOF is valid;
out-of-range and split-surrogate positions are refused, and invalid conversions
leave writable outputs unchanged. No host needs to count its mounted metadata
to obtain these authored document positions.

These are authored Unicode scalars, not display characters or graphemes. CR and
LF each count once; astral characters count once, combining marks remain separate,
and NUL counts normally. GTK's normalized/folded accessible projection still
needs an explicit mapping. This foundation does not repair accessible text,
caret/range actions, geometry or notifications by itself.

Two focused Rust witnesses pass separately: the new scalar boundary/retained
revision test and the existing invalid/stale edit and retained-text test. The
new test covers CRLF, astral/combining/NUL input, invalid/null outputs, empty EOF,
source edits and closing the buffer while snapshots survive. A separately built
C11 caller, compiled with warnings as errors against the actual shared library,
checks all 4096 Unicode blocks across rope nodes, refused half-surrogates, edited
and retained EOF positions. The dedicated `target/editor-scalar-map-ffi` build
keeps libraries used by previous native receipts intact. An initial build command
put `--crate-type` on the rustc side and failed dependency-format resolution;
passing Cargo's `--crate-type cdylib` option succeeds without a source workaround.

To repeat the new Rust check, run `cargo test --locked -p hick-editor --features
ffi --lib scalar_coordinates_keep_authored_boundaries_after_edits_and_buffer_close`.
The native GTK whole-document failure remains pending; its adapter has not yet
been wired to this source-coordinate layer.

Transfer ignored `target/editor-handoff/scalar-map-replay.tar.gz` separately for
17 checksum-verified payloads: exact Rust/header inputs and dedicated shared
library, C source/binary, successful and failed build/test logs and compiler info.
SHA-256: `ed243b5482cf168f64344c1c1ff5b4b85ddeb644f40cd37250b69580c79a9cc4`.
Continue the coherent GTK accessibility implementation, cache integration and
remaining native Apple/Windows, shaping/styles, peer and performance checks;
the complete shared-editor goal stays open.

### GTK whole-document accessibility fails after windowing — 2026-12-01

The maintained `--accessibility-window-only NEW_DIRECTORY` witness queries the
actual GtkAccessibleText interface after revealing the tail of an oversized
wrapped Unicode paragraph. Its three checks require full normalized document
text, the whole-document EOF caret, and an accepted accessible caret-zero action
that reaches source zero. It records mounted source head and source-collapsed
metadata separately and confirms unchanged authored bytes. This is native GTK
interface evidence, not an external AT-SPI/screenreader run.

All three stock baselines pass with 30000 accessible scalars, EOF caret30000 and
a caret-zero action reaching the document head. The authored source has31200
UTF-16 units. Rebuilt production exposes only11815 scalars, reports its mounted
caret as the document caret, and maps accessible caret zero to source18913.
Full/plain private merged caches both expose11873 scalars at source head18854,
including two U+200E markers absent from authored source. Their caret-zero action
is accepted but remains at source18854. Zero pixel advance and passing native
pointer/IME checks therefore do not establish accessibility parity.

All three native commands finish with exit1, without timeout, and reap their
owned Xvfb servers. These are three failing embedded checks with passing stock
controls, not three editor passes. No source or production adapter repair is
claimed. Keep this strict failure as a production-integration gate.

The next implementation needs coherent source-coordinate text, caret/range
queries and setters, geometry and change notifications. Filtering markers from
one getter while inherited buffer offsets/events still count them would leave
assistive actions inconsistent. Whole-source navigation must also work beyond
the mounted window; the small accessible-text fixture cannot prove that scope.

Transfer ignored `target/editor-handoff/gtk-a11y-window-replay.tar.gz` separately
for 48 checksum-verified payloads: exact production/candidate/verifier/binary
pairs, native interface text/coordinate receipts, PNGs, build/run helpers and
terminal ledgers. SHA-256:
`11420775c945e56a3b2299a5fd1a8f2450d6489f66070035373853e4704e3b97`.
Earlier archives retain runtime SDKs. Production cache integration, this
whole-source accessibility repair, external assistive checks, general shaping/
styles, peers and memory/latency acceptance remain open, alongside native
Apple/Windows checks and the complete shared-editor goal.

### GTK service capture waits for an available frame — 2026-12-01

The maintained service observer now retries an absent native render node for at
most 500 ms. Render/texture/save failures still fail immediately. It captures the
frame before collecting source, native text, selection and geometry, with no
intervening main-loop dispatch. This keeps a readiness retry from pairing state
collected before the wait with a later screenshot. Each state records
`captureAttempts` and `captureWaitUs`. This bounded observer wait does not
establish editor input latency.

The new `--capture-readiness-only NEW_DIRECTORY` witness hides a real stock view
and schedules reveal through GTK's loop. Full/plain builds both require four
attempts and produce a PNG after 7973/7914 microseconds. Keeping the view hidden
instead refuses after 500596/501099 microseconds and produces no PNG. Native
text remains exact. The refusal is an expected safety outcome, not a captured
frame. Source/output and ownership checks pass.

Real IBus Unicode cancel/commit with cached wrapped rows passes again in both
full/plain builds. Their 24 state captures all succeed on the first attempt;
maximum capture times are 18672/15736 microseconds. These runs preserve the same
control/draft during preedit resize and exact source/history checks. They do not
reproduce the earlier transient absence, so the original cause remains
unproven. The pending-scene witness establishes the newly handled boundary;
the earlier failed native capture remains in the previous IME archive.

Transfer ignored `target/editor-handoff/gtk-capture-ready-replay.tar.gz`
separately for 141 checksum-verified payloads, four terminal run roots, exact
verifier/private adapter/binary variants, raw states/PNGs, helpers and ledgers.
SHA-256: `49ae1dfc8d89422aa6de891602aa31449e07465bfda0d8f3c1d390f433a5540f`.
Owned native runners finish without timeout and reap Xvfb; the service driver
stops/reaps its owned clients/services/display. Earlier archives retain runtime
prerequisites. Production cache integration, general shaping/styles,
cache-aware accessibility/peers and memory/latency acceptance remain open,
alongside native Apple/Windows checks and the overall shared-editor goal.

### GTK cached wrapped rows under real IBus composition — 2026-12-01

The maintained service driver adds `--wrapped-wide` with `--wide-only
--frontend gtk`. Its stock/source profiles wrap the 120106-unit Greek/emoji
fixture and select source60004..60008. Before input, the source profile must
admit context metadata at a nonzero head; retained states show initial head47716
without metadata followed by native-row head47701 with two context scalars.
This prevents an unwrapped or not-yet-admitted cache from passing the witness.
Use the same existing driver arguments (binary, IBus SDK, Xvfb, fresh output),
add `--wide-profile stock|rust` for one profile, and `--anthy SDK` for Japanese.
The private merged candidate uses `HICKORY_OVERFLOW_REPLAY=1`; production has no
row cache and cannot satisfy that admission assertion.

Final real IBus runs pass twelve cancel/commit cases: stock/full/plain with
Simple Unicode entry and stock/full/plain with Japanese Anthy. They verify the
loaded native IBus module and actual server keys; Anthy additionally retains raw
X11 keys. Resize to width640 during preedit keeps the same source control,
native draft and directed source selection. Cancel restores exact source and
selection; commit supplies the actual candidate and one Hickory Undo restores
original source. Stock commit takes two Undo commands, retained as native
behavior. Full/plain signal-driven whole-selection suites also pass six cases
each; those are separate evidence from actual service composition.

Keep three failed diagnostic attempts: an unscrolled stock wrapped view requests
an oversized X11 window and fails BadAlloc; adding a native scroller then reaches
the source fixture but the new diagnostic unwraps an unavailable mapping during
composition. Final diagnostics report JSON null while the authoritative source
mapping API is busy. The initial plain Simple run fails its first native-frame
capture before composition. The same final binary passes in isolation; capture
intermittency remains unresolved and is not counted as fixed. Earlier partial
stock successes are not added to the twelve final cases.

Transfer ignored `target/editor-handoff/gtk-cache-ime-replay.tar.gz` separately:
550 checksum-verified payloads retain all ten terminal run roots, exact final
and failed verifier/binary variants, driver/helpers, input-context and raw-key
receipts, source/selection states and PNGs. SHA-256:
`7b2c68c5bf08a6cf98488a3e12d3ff55f052694a65b8e437b6b684cff97259fc`.
Owned clients, input services and Xvfb are stopped/reaped by the driver; the two
signal roots additionally record no timeout and reaped Xvfb. Runtime SDKs remain
separate prerequisites. Production integration, general shaping/styles,
cache-aware accessibility/peers and latency/memory acceptance remain open,
alongside native Apple/Windows checks and the overall shared-editor goal.

### GTK replay cache merged with current PRIMARY — 2026-12-01

A private three-way merge combines the tested pre-bracket numeric replay cache
with the current adapter's immutable-source PRIMARY provider, using the adapter
before `cadaf2a95` as the merge base. It retains provider publication, foreign
ownership collapse, realize/unrealize registration, teardown and source snapshot
lifetime. Unlike earlier cache variants, this candidate includes the PRIMARY
repair. Production still has no native row cache.

Merged full and plain builds pass all eight cross-process PRIMARY export
profiles each: multiline/oversized, stock/embedded and editable/read-only.
Receipts retain exact original-source exports, separate ordinary clipboard,
replacement plus two native Undo states, foreign ownership without reclamation,
logical caret collapse and retained immutable provider reads after widget
teardown. Wide embedded profiles actually mount a replay prefix at source18854.
The earlier unmerged cache binary fails the same suite at restored-selection
PRIMARY behavior; preserve that failed control. The merged full build also
passes the strict preceding-number/bracket frame.

An initial oversized backward-word replay fails because the maintained gesture
oracle compares native context metadata as authored bytes. The revised oracle
separately checks leading source-collapsed scalars: only LRM/RLM/ALM are allowed
at a nonzero head in this ordinary fixture, and neither native selection mark
may enter the prefix. It still requires exact mounted body bytes and independent
authored caret mapping, adjusting only the metadata scalar count. Both full and
plain merged candidates then pass backward word selection from anchor103774 to
caret0, across mounted heads0..91605, plus Copy/Cut/Undo and raw source direction.
The initial failure remains in the archive rather than being counted as a pass.
All seven retained native roots finish without timeout and reap owned Xvfb.

Transfer ignored `target/editor-handoff/gtk-cache-current-replay.tar.gz`
separately for 184 checksum-verified payloads: merge base/current/old adapters,
exact verifier/binary variants, raw success/failure receipts, frames and build/run
helpers. SHA-256:
`b4e6b3fbf11993928af76f1d8cb215b14666fcf62cf1cefecd1dbeb21569e347`.
Earlier archives retain additional runtime dependencies. General weak/shaping
and style behavior, cache-aware IME/accessibility/peer flows, memory/latency and
safe production integration remain open. Port from this merged candidate rather
than restoring an old adapter that loses PRIMARY. Native Apple and Windows
checks and the full shared-editor goal remain pending.

### GTK numeric context before the opener — 2026-12-01

The maintained `implicit-bracket-preceding-number` strict fixture places an
Arabic-Indic digit after a Latin strong character and before the opening bracket,
then supplies long Latin contents. Its digit and opener precede the measured
mounted head at source 80726. The previous numeric replay begins only after the
first bracket: rows, pointer and grid pass, but the dedicated closing-bracket
probe fails and 546 pixels differ. This extends the evidence beyond the earlier
numeric-inside-pair fixture.

A private revision emits Arabic-number type transitions throughout the source.
It also retains European-number transitions unless the preceding retained event
is Latin strong, coalescing repeated numeric types. The omission after Latin
keeps ordinary token-and-number input within the existing event budget; this
focused result is not a general proof that the compression is correct under
all embeddings, isolates and weak sequences. Visible numeric metadata continues
to use zero scale and transparent foreground with matching ascent measurement.

Full and plain candidates pass the new strict fixture. Disabling numeric events
in each final binary reproduces the failed closing-bracket probe and 546-pixel
mismatch, despite matching rows and grid. Full ordinary `ltr`, previous
`implicit-bracket-numbers`, and `implicit-digits` also pass strict comparisons.
All eight retained native roots finish without timeout and reap owned Xvfb
servers. The verifier's source and EOF assertions remain authoritative; this
candidate still predates the production PRIMARY fix and is not integrated.

Transfer ignored `target/editor-handoff/gtk-prebracket-replay.tar.gz` separately
for 94 checksum-verified payloads, exact adapter/verifier/binary variants, raw
positive/negative frames, terminal ledgers and build/run helpers. SHA-256:
`750905c40f3d2ed455bc41edd81dbaebb823b7a367598cab6c03706f30a1203b`.
Earlier archives retain additional runtime prerequisites. The cache still needs
general weak/neutral/shaping and style checks, editing/IME/a11y/peer behavior,
latency/memory acceptance and safe integration with current source. Continue
native Apple checks on the Mac and genuine Windows checks on a Windows host;
the complete shared-editor goal remains open.

### GTK bracket history and numeric contents — 2026-12-01

The maintained strict verifier now adds `implicit-bracket-nested` (three paired
delimiters), `implicit-bracket-unicode`, `implicit-bracket-closed` (an early
completed pair and late unmatched close), and `implicit-bracket-numbers`.
The numeric fixture follows its digits with neutral punctuation and asserts that
the final digit boundary, source 80005, precedes the candidate mounted head,
107675. It reuses the recorded transition coordinate with
`overflowTransitionBeforeHead=true`; the field now also witnesses numeric
context leaving the mounted window. The closing-bracket probe still uses stock
coordinates and exact RGBA remains mandatory.

The earlier source-derived bracket replay passes nested, Unicode and closed
fixtures, but fails numeric contents: rows match while pointer, hit grid and
closing-bracket probe fail, with 65 differing pixels. A private revision retains
coalesced European/Arabic numeric-type transitions after the first bracket,
using representative numeric scalars. All visible replay metadata receives zero
scale and transparent foreground; ascent measurement applies matching scale.
Formatting/bracket events reset coalescing. This preserves the missing numeric
context for the fixture without injecting a known opener.

Both full and plain final builds pass all four strict cases. Disabling numeric
markers in the same binaries reproduces the 65-pixel and hit failures in both
builds. Current production, rebuilt against the final verifier, fails the numeric
case with different rows, pointer/grid/probe hits and 447 pixels. These are
experimental cache results, not a production repair. Source equality and EOF
mapping assertions precede the comparisons. All 17 retained native roots finish
without timeout and reap their owned Xvfb servers.

Transfer ignored `target/editor-handoff/gtk-bracket-expanded-replay.tar.gz`
separately: 189 checksum-verified payloads retain exact variant source/binary
pairs, successful and failing controls, final full/plain matrix, raw scenes/images,
build/running helpers and terminal ledgers. SHA-256:
`56c61e839b7d9197345e17bc876041dc3630b7fb3137bbee79943d595dd165d3`.
Earlier replay/auto-bracket archives retain additional runtime prerequisites.

Numbers before the first bracket, other weak/neutral combinations, shaping,
arbitrary styles and editing/IME/a11y/peer/memory behavior remain unverified.
These focused cases do not establish general bidi correctness. The private
adapter still predates the PRIMARY repair and retains its metadata budgets;
port verified mechanisms into current maintained source. Keep native Apple and
Windows checks and the full shared-editor goal open.

### GTK source-derived bracket replay — 2026-12-01

A private follow-up to the native history replay removes its fixture-supplied
opening bracket. During whole-source replay construction, the host FriBidi
paired-bracket property selects actual opening and closing bracket events.
Both reset strong-marker coalescing. Visible bracket metadata receives zero
scale and transparent foreground in the mounted prefix; scratch ascent
measurement applies the same scale. Directional controls keep their metrics.
The helper explicitly links the installed FriBidi library; this experiment
changes neither the maintained adapter nor its production dependencies.

With `HICKORY_OVERFLOW_REPLAY=1` and no forced-bracket flag, full and plain
`implicit-bracket` runs pass rows, pointer, hit grid, source probe, zero prefix
advance and exact decoded RGBA. Setting `HICKORY_SKIP_REPLAY_BRACKETS=1` in the
same binaries makes both fail the source probe and differ by 546 pixels, while
rows and the regular hit grid still match. Those failed controls demonstrate why
the dedicated closing-bracket probe matters. The full numeric and
`overflow-isolate-post` runs also pass strict comparisons. All six native runs
finish without timeout and reap their owned Xvfb servers. This is a focused
six-run subset, not a rerun of the previous full matrix.

Transfer ignored `target/editor-handoff/gtk-auto-bracket-replay.tar.gz` separately
for 74 checksum-verified payloads: exact adapter/verifier and full/plain binaries,
raw successes and failures, scenes/images, runner/build helpers, run ledger,
FriBidi library/header and dependency paths. SHA-256:
`2eb958a6976ee2319a61a32363a242e8be3aea4cd754c07298ddf5dc4e231129`.
The earlier replay archive remains useful for the full matrix and prerequisites.

This candidate remains private and predates the production PRIMARY repair.
General bracket inference is still unverified: next checks should include
nested/Unicode brackets, pairs closed before the mounted head, and numeric-only
bracket contents whose digits have left the window. Arbitrary weak/shaping
context, styles, editing/IME, accessibility, peers and latency/memory acceptance
also remain open. Port verified mechanisms into current owning source; do not
replace production with this probe. Continue the native Apple work on the Mac
and retain Windows as pending until an actual Windows runtime is exercised.

### GTK overflow transitions and native history replay — 2026-12-01

The maintained strict oracle adds PDF/PDI transition, neutral-embedding, complete
unwind, metadata-budget and after-head fixtures. It records the transition in
source UTF-16 units and asserts its declared side of the mounted head. Footer
hits use stock coordinates. These are different checks: GTK can process future
terminators that remain mounted while a cache still reconstructs past state
incorrectly after those terminators leave the window.

[UAX #9 X1–X7](https://www.unicode.org/reports/tr9/tr9-52.html#X1)
distinguishes overflow counters from valid directional-stack entries. A private
bounded encoding of both passes 23 strict rendering fixtures, including the
previously rejected overflow case, and refuses the separate budget case. Dropping
ignored embeddings still passes the unclosed prefix but fails the PDF suffix:
41,781 differing pixels, wrong interior hits and wrong footer hit. Preserve that
contrast rather than treating an unclosed-prefix pass as state coverage.

Two selective isolate-omission controls unexpectedly pass their EOF checks.
The original secondary diagnostic runner exits one for those unmet negative
expectations; they are not proof that isolate counters are correct or
unnecessary. Separate Pango 1.57.0 direction diagnostics retain the same
non-discriminating outcomes and are not editor/conformance acceptance evidence.

The new `overflow-isolate-post` fixture moves the transition to source 104053
and the mounted head to 199918. Compressed counter state then fails the hit grid
and footer, with 41,226 differing pixels despite matching rows. The same failing
output is reproduced by disabling replay in the revised binary. A native replay
of original formatting operations and coalesced original strong-type markers
instead delegates past-state processing to the host; it retains the existing
whole-source FSI resolution. It removes that mismatch without a fixture-specific
state correction.

With replay enabled, the expanded full-build matrix has 24 strict context/
zero-advance/RGBA passes and one expected metadata-budget refusal. The plain
build passes post-transition, neutral-isolate, bracket and numeric strict cases;
its budget case also refuses. Source equality and EOF mapping assertions run
before the retained budget/context failure. Refusal is not rendering parity.
Current production full/plain post-transition checks still fail context parity;
the shipping layout adapter is unchanged. Bracket probes still force one known
opener, so general bracket inference is not established.

All 78 retained native roots finish without timeout and reap owned Xvfb servers.
Transfer ignored `target/editor-handoff/gtk-overflow-native-replay.tar.gz`
separately if needed: 1,055 checksum-verified payloads retain the source/binary
variants, successful and failed controls, directions, scenes/images, libraries
and ledgers. Two earlier production receipts lack their overwritten binary
pair; archive notes distinguish those from exact current production pairs.
SHA-256: `fe54b0300f133a2f69cf0441923699c77abdafb6ba198197ec0efd8f0caca7a8`.

The candidate remains private and predates the PRIMARY repair. Replay still
shares the earlier one-MiB canonical-context guard and adds a window-derived
8,190-event limit; boundedness is not a latency or memory acceptance receipt.
Port verified mechanisms into current maintained source rather than replacing
the adapter with a probe. General weak/non-strong, bracket and shaping context,
arbitrary styles, editing/IME, accessibility, peers and large-file interaction
remain unverified for this cache. Keep the original cross-platform goal open,
including native Apple/Windows checks on their actual hosts.

### GTK strict raster gate and prefix fallback-font ascent — 2026-12-01

The maintained verifier now offers `--wrapped-eof-raster-only CASE NEW_DIRECTORY`.
It writes `rasterRequired=true`, retains the context/zero-advance checks, then
requires equal dimensions and zero differing decoded RGBA pixels. Context-only
mode keeps raster diagnostic. A controlled old numeric probe passes context-only
with 28,415 differing pixels, while strict mode rejects it at the new raster
assertion after every context/width check passes. The production full/plain
bracket cases still fail their existing context requirements; the shipping
layout adapter is unchanged.

Pango run inspection of the mounted numeric text explains the ineffective rise:
the hidden prefix resolves to FreeMono with ascent 10,922 Pango units, while the
body resolves to DejaVu Sans Mono with ascent 12,673. Raising that prefix by the
714-unit origin remainder still leaves it below the body's existing ascent.
The predicted correction is `12673 + 714 - 10922 = 2465`, which gives zero
differing pixels. Applying only the 1,751-unit ascent difference reproduces the
28,415-pixel mismatch. Larger unsuccessful rise controls remain in the receipts.
For LTR, both ascents are 12,673 and the remainder alone suffices.

A revised private adapter caches each native row's ascent and origin, inspects
the bounded mounted prefix's resolved Pango run extents, and calculates its rise
from those metrics. It hardcodes neither the font names nor the fixture ascent.
The native independent stock comparison, rather than the diagnostic layout,
is the acceptance witness for this tested configuration.

The full strict matrix passes 18 of 19 named cases, including the formerly
failing numeric RTL case. The existing explicit-depth overflow guard refuses
its context, so that case still fails rows, hit parity and raster (54,342
pixels); the matrix correctly exits one. Do not report all 19 green or remove
the guard merely to change that status. The plain build passes strict numeric,
bracket and LTR cases. Bracket runs still supply one known opener explicitly;
this does not establish automatic paired-bracket inference.

All 36 retained run roots finish without timeout and reap their owned Xvfb.
Transfer ignored `target/editor-handoff/gtk-prefix-ascent-raster.tar.gz`
separately if needed: 490 checksum-verified payloads retain source/binary pairs,
font metrics, strict failures and successes, images/scenes, libraries, controls
and run ledger. SHA-256:
`886474a9adb8b70e3d276dbbe9d2381a1b2a796a9ba5f0d7eda9631418df92b5`.

The cache remains private. Its adapters predate the PRIMARY fix, and the new
bounded main-thread Pango inspection has no input-latency or memory acceptance
receipt yet. Port verified mechanisms into current maintained source; do not
replace the shipping adapter with a probe. Overflow, general bracket context,
arbitrary styles, editing/IME, accessibility and peers remain pending for this
cache. Native Apple/Windows and the rest of the original shared-editor goal
remain open. This supersedes the preceding numeric raster gap only within the
stated native fixtures and configuration.

### GTK wrapped raster gap traced to fractional layout origins — 2026-12-01

The maintained EOF oracle now retains optional native `.node` render scenes and
raw double-valued scroll adjustment fields beside its images and integer
geometry. Other witnesses keep their existing capture behavior. The scene text
is diagnostic and may round printed coordinates; private probe receipts also
retain precise GSK getter values. Reconstruction and owning explanations remain
in the existing GTK source entry. The production layout adapter is unchanged.

The prior bracket fixture's 27,462 differing pixels conceal a fractional origin
error despite equal rows, hit grids and integer caret coordinates. Stock's last
text baseline is 197.13671875 viewport pixels; the private slice's is
196.4365234375. Their integer scroll values differ by 20,207, while the cached
omitted-row origin carries a 718/1024-pixel remainder. The raw final baseline
difference is 717/1024; preserving Pango's remainder can still give identical
raster pixels despite that 1/1024 float-coordinate difference.

A controlled native scroll subtraction of 0.701171875 records adjustment value
2888.298828125, but GTK's scene translation becomes -2888. It leaves 24,561
differing pixels. The opposite-sign request clamps at the old maximum; it is
not an unconstrained negative-translation experiment. A synthetic-prefix rise
of either 717 or 718 Pango units instead removes all 27,462 differing pixels,
while source bytes, rows, hit grids, bracket target and zero advance still pass.
These runs still force the previously known opening bracket.

A second private adapter derives the remainder from cached native Pango row
origins rather than a fixture constant. At this font, allocation and X11/cairo
configuration, bracket, LTR, override, isolate-rtl and fsi-rtl frames match stock
exactly in decoded RGBA. Numeric RTL still differs by 28,415 pixels. Its forced
zero-rise control has identical pixels and the same last baseline as automatic
rise, so this prefix mechanism does not preserve the origin there. All six
fixtures pass the context and width gates; raster equality remains a separate diagnostic, not an
acceptance gate. This is progress toward rendering parity, not complete layout.

Both rebuilt production profiles retain the intended bracket-context failure
and pass the separate EOF diagnostic, now emitting native scenes and raw scroll
values. All 17 archived runs finish without timeout and reap owned servers.
Transfer ignored `target/editor-handoff/gtk-wrapped-origin-phase.tar.gz`
separately if needed: 256 checksum-verified payloads retain exact control/manual/
automatic source and binary pairs, production full/plain pairs, scenes, images,
metrics, libraries and run ledger. SHA-256:
`2ff90a00889dd9557597d0aed92a6a11f93389b65a638192ff7888e041ac9fde`.

Next, preserve native fractional origins even when control-only prefix metrics
do not carry them in RTL. Keep the cache private until that mechanism, general
bracket inference, editing/IME, accessibility, peer traffic, arbitrary styles
and memory are verified. Those private adapters predate the PRIMARY repair;
port a verified mechanism into current source rather than replacing the whole
production adapter with a probe. The original cross-platform goal remains open.

### GTK PRIMARY now exports immutable whole-source selections — 2026-12-01

This repair supersedes the preceding PRIMARY-export gap. The adapter now offers
a lazy, immutable source snapshot and mapped byte range instead of GTK's mounted
buffer. Selection changes coalesce onto an idle without copying the document;
text is materialized only when requested. Realize/unrealize and destruction
balance GTK's native selection-clipboard registration. Foreign ownership cancels
pending publication and collapses the logical selection at its caret without
reclaiming PRIMARY. Preedit and pending source transactions retain the last
committed offer rather than publishing a draft.

The final maintained `--primary-export-only NEW_DIRECTORY` witness passes in
both full and plain builds. Each runs eight isolated owner profiles with a
separate GTK reader requesting text through X11: stock/embedded, many-line/
oversized line, editable/read-only. Hickory now exports all 37,200 authored
many-line bytes and all 36,000 oversized-line bytes; stock exports its complete
36,000 normalized bytes. Local and external reads match exactly. The ordinary
clipboard sentinel remains separate.

All profiles verify source permissions and ownership loss. Stock and Hickory
editable controls both produce `x`, empty, original across typing and two Undo
steps; read-only controls refuse the same input. Restored PRIMARY matches the
original bytes. Foreign ownership collapses selection without reclaim, and an
old retained Hickory provider still returns its original snapshot after source
changes, ownership loss and widget teardown. Both builds also pass the existing
120-sequence PRIMARY gesture check and whole-selection IM-context check. The
latter is signal-level, not an actual OS IME-service receipt.

Intermediate harness failures remain evidence: reusing a process across foreign
ownership and later stock controls lost the stock selection; separate profiles
avoid that contamination. The first isolated harness incorrectly assumed one
Undo for ordinary typing; the final test measures and asserts both stock and
Hickory's two transactions. All 15 retained native run roots terminate without
timeout and reap their owned Xvfb servers. Only final history-full/history-plain
and gestures-plain runs pair exactly with the archived final verifier binaries;
notes distinguish earlier verifier versions and failures. The adapter was the
same for those later safety runs. Do not infer independent-app middle-click
placement, Wayland, peer lifecycle or large-selection memory from these checks.

Transfer ignored `target/editor-handoff/gtk-primary-source-aware.tar.gz`
separately if needed: 333 checksum-verified payloads retain the final maintained
source/binaries, libraries, native captures, earlier failure receipts and run
ledger. SHA-256:
`613b7b489d2d652b3577d1aa4567f5de6943680ad6f0532c3d64725c3f6cb440`.
Wrapped raster parity, general bracket-context inference and native Apple/
Windows verification remain open within the original shared-editor goal.

### GTK PRIMARY exports only a mounted slice — 2026-12-01

Historical reproduction; superseded by the repair immediately above.

The new maintained `--primary-export-only NEW_DIRECTORY` witness exposes a
production gap in both full and plain GTK builds. It mounts stock and embedded
controls, delivers real Ctrl+End/Ctrl+A input, then reads PRIMARY through GDK
without Copy, for many-line and oversized Unicode sources, editable and
read-only. All eight profiles retain expected/actual bytes, endpoint receipts
and native images before the aggregate export assertion fails.

Stock exports all 36,000 normalized LF bytes in all four profiles. Hickory's
many-line fixture reports the full directed source range 32400..0 but exports
720 of 37,200 authored bytes; its oversized-line fixture reports 31200..0 but
exports 14,176 of 36,000 bytes. Both permission states reproduce both failures
in both builds. The ordinary clipboard sentinel remains unchanged and source
snapshots remain exact. The earlier six-case temporary observation agrees;
its non-gating exit zero is not an acceptance result. These are same-process
native-provider reads, not independent-app middle-click paste receipts.

The adapter is unchanged. The existing full-build whole-selection IM-context
commit/cancel/denial check passes after the verifier helper gains an explicit
PRIMARY selector; that signal check does not establish OS IME-service behavior.
Both maintained PRIMARY runs terminate with the intended export assertion,
without timeout. All four archived native runs reap their owned Xvfb servers.

Next, fix PRIMARY at the source selection boundary and test ownership loss,
selection collapse, viewport remount, source revision, read-only editing and
widget teardown. Inspect the native lifecycle before replacing the provider:
[GTK 4.22.4 GtkTextBuffer](https://raw.githubusercontent.com/GNOME/gtk/4.22.4/gtk/gtktextbuffer.c)
clears selection when its provider detaches and reference-counts selection
clipboard registration; [GtkTextView](https://raw.githubusercontent.com/GNOME/gtk/4.22.4/gtk/gtktextview.c)
registers that buffer during realization. Copy correctness cannot establish
PRIMARY correctness. Keep the new gate failing until source-aware export is
implemented and the relevant lifecycle behavior is verified.

Transfer ignored `target/editor-handoff/gtk-primary-export-gap.tar.gz` separately
if needed. Its 126 checksum-verified payloads retain exact source/binary pairs,
full/plain libraries, baseline observation, maintained failures, IM-context
safety run, native images and notes. SHA-256:
`24e5b4fae21299216b641f2ec675b09cf1c35315341d46c21350efef37cad56c`.
The shared-editor goal and native Apple/Windows checks remain open.

### GTK zero-size bracket context primitive — 2026-12-01

For the next native-editor maintainer: the maintained GTK EOF oracle now
requires inferred context characters to have zero queried advance. It also
records decoded viewport raster differences separately; raster equality is
not part of this context gate. Passing its exit status does not establish
complete rendering parity.

A private adapter supplies one known opening parenthesis after its direction
and strong-context marks. This is a primitive, not automatic bracket inference.
Four native treatments isolate its formatting:

| Treatment | Queried bracket width | Target hit matches stock | Zero advance |
| --- | ---: | --- | --- |
| Transparent | 8 | Yes | No |
| Invisible | 8 | No | No |
| Scale zero | 0 | Yes | Yes |
| Size zero | 0 | Yes | Yes |

The invisible character's reported width does not establish its physical
advance. The maintained oracle reproduces these outcomes. Removing the forced
opener leaves zero-width marks but fails the bracket target, so neither zero
width nor the fixed hit grid establishes sufficient context.

Real whole-source typing and Copy match measured stock behavior in full builds
with scale/size zero and a plain build with scale zero. Two Undo and two Redo
steps preserve the same source states and raw directed endpoints: original
93014..0, typed `x` 1..1, empty 0..0, original 93014..0, empty 0..0, `x` 1..1,
then original after restoring with Undo. Copy before editing and after Undo is
byte-exact. All three typed viewport frames match stock in decoded RGBA.
Signal-level IM-context commit/cancel/denial also passes full/plain checks with
five inferred scalars active before each wide-fixture action. Candidate glyphs
remain nonzero-sized. These are not actual OS IME-service receipts.

The wrapped original frames still differ from stock by 27,462 pixels at
546×216. The cause is unestablished; do not classify this as an intentional
rendering difference. Production still fails bracket-context parity. General
bracket inference and preceding context, arbitrary styles, accessibility,
peer traffic and large-line memory remain unverified for this private adapter.

All 26 retained runs completed without timeout and reaped their owned servers.
Transfer `target/editor-handoff/gtk-zero-bracket-context.tar.gz` separately if
needed; ignored artifacts do not push with Git. Its 290 checksum-verified
payloads retain source/binary pairs, controls, failures, captures and run ledger.
SHA-256: `7e50fce5a64ed643a5cb395529c9d3bf4b6c169151a6877086cc44a574f9bc74`.
The full shared-editor goal remains open.

### GTK weak-context probe repairs numeric hits; bracket dependency remains — 2026-12-01

The maintained strict profile adds `implicit-aligned`, `implicit-isolate`,
`implicit-latin` and `implicit-bracket`. A generic source-anchored probe records
its target boundary and derives viewport coordinates from stock, then queries
both controls there. Its hit is compared independently of the twelve regular
points. All four new cases still fail production parity in the maintained full
adapter; plain reproduces the number case with a hidden isolate and the bracket failure. Source and
native-reference checks complete before these genuine strict comparison exits.
The production adapter remains unchanged.

A private worker now constructs explicit level runs and joins them across
matching isolate/PDI boundaries, then retains the preceding strong type after
W1 in each isolating run sequence. The inferred prefix distinguishes Arabic
letter context from generic RTL context for native weak-type processing. It
passes the original Arabic number case and both Latin placement contrasts,
as well as the earlier ordinary, override and FSI cases: seventeen geometry
contexts pass in total. Selected plain number and isolate cases pass too.
This follows the context distinction in [Unicode's weak-type rules](https://www.unicode.org/reports/tr9/#Resolving_Weak_Types),
not a claim of complete bidi conformance.

A controlled 250 ms publication gate leaves head 67782 already at a global row
start. Reprojecting that unchanged head passes rows, pointer and hit grid; a
counterfactual differing only by skipping this reproject retains row parity but
fails pointer and grid parity. The trace explicitly reports old=67782 and
aligned=67782. The legacy `HICKORY_NATIVE_CACHE_CASE=source` variable gates only
worker publication here; CLI fixture selection does not edit the source. This
is a causality witness, not latency evidence.

Paired brackets still defeat the probe. In the Arabic + `A(` + long Latin +
`) אב` fixture, rows, the original pointer and all twelve regular points agree.
The extra stock-coordinate query near the closing bracket maps to 93009 in
stock and 93007 in the probe. The requested bracket boundary is 93008; native
bidi-boundary hits need not equal the character used to anchor coordinates.
Stock/probe scenes were inspected. Plain reproduces the bracket failure, and
active depth overflow also remains a parity failure. Preserve this targeted
query when adding neutral/paired-bracket context; accepting the fixed grid
alone would incorrectly pass this case.

Full/plain native signal-level composition checks pass commit/cancel/readonly
refusal with a four-scalar zero-source prefix active before each wide case.
Exact authored source, selection, single composition Undo/Redo and whole-source
Copy while active and after Undo pass. The source/candidate lengths are 31,207
and four UTF-16 units. This does not establish OS IME-service, ordinary typing/
Cut, peer, custom-style or accessibility behavior for the new prefix. New
per-character working arrays and Pango shaping still lack a total-memory or
15 MB latency receipt. The cache stays private.

All 32 retained runs finished without timeout and reaped their owned servers.
Reconstruction, ownership and whitespace checks passed. Transfer the ignored
`target/editor-handoff/gtk-weak-context-prototype.tar.gz` separately if needed:
295 checksum-verified payloads retain exact initial/extended/counterfactual
source and binary pairs, full/plain libraries, native captures and a run ledger.
SHA-256: `7b370fa9f1e502781a8284cdffcefb006c770f7c655c7ec8476fb727d6267898`.
The maintained change strengthens executable evidence; complete native layout
and the full platform goal remain open.

### GTK isolate-stack probe passes; implicit numeric context still fails — 2026-12-01

The maintained strict EOF context profile now also accepts `isolate-rtl`,
`isolate-nested`, `isolate-pop`, `fsi-ltr`, `fsi-rtl`, `fsi-skip`, `overflow`
and `implicit-digits`. The last case is an Arabic prefix followed by repeated
`12-34 56,78 /90 `, so a control-stack fix cannot hide missing weak-type context.
All eight additions and the existing isolate case reproduce genuine parity
failures in the maintained full adapter; plain reproduces `fsi-skip` and
`implicit-digits`. Their stock/native references and source checks complete
before the strict comparison exits one. Production rendering is unchanged.

A private cache variant now reconstructs a bounded explicit-control stack,
resolves FSI from its direct contents while skipping nested isolates, and maps
its variable-length prefix to duplicate source boundaries. Admission handles
isolate/PDF termination and tracks active overflow; source coordinates, prefix
protection and whole-selection restoration now account for more than one
synthetic scalar. The thirteen ordinary/override/isolate/FSI geometry cases all
pass whole-row, pointer and 12-position hit-grid comparisons. The previous
RLO + LRI counterexample now matches stock. Selected plain isolate/FSI cases
also pass. These are executed cases, not Unicode conformance evidence.

The numeric counterexample remains: stock displays `34-12` where the probe
shows `12-34`. Whole rows and the original pointer coordinate match, but an
interior source hit is 79320 versus 79321. The stock/probe scenes were inspected.
Plain reproduces the same hit-grid failure. Explicit-stack reconstruction is
therefore still insufficient; preserve this case when adding implicit context.
The [Unicode algorithm](https://www.unicode.org/reports/tr9/) distinguishes
explicit status from its subsequent weak/neutral resolution.

Full/plain signal-level composition checks mount an actual three-scalar
zero-source prefix before each wide commit/cancel/readonly-refusal case. They
preserve exact authored Unicode/CRLF and logical selection; commit produces only
`候補🐝`, and one composition Undo/Redo restores the 31,207-unit source/candidate.
The final runs also Copy the complete source while the prefix is active and
after Undo, rejecting any inferred-control leak. This is not OS IME-service,
ordinary typing/Cut or peer-traffic acceptance for multi-control metadata.

Separate traced probes decline active overflow and two metadata-budget fixtures.
The limits cover 16,384 records and 1 MiB of prefix-string payload, not Pango,
FSI-scan, projection or total worker memory. The resulting fallback still fails
stock parity; a resource decline is not a layout fix. The cache stays private.
Custom styles, arbitrary middle-window context, complete bidi behavior and
large-line memory still need verification before production admission.

All 36 retained runs finished without timeout and reaped their private servers.
Reconstruction, ownership and whitespace checks passed. Transfer the ignored
`target/editor-handoff/gtk-context-stack-prototype.tar.gz` separately if needed:
342 checksum-verified payloads retain exact source/binary variants, full/plain
libraries, native frames, CSV endpoints, guard traces and a run ledger. NOTES.txt
pairs the initial geometry, composition and final Copy variants. SHA-256:
`3a1a10f5aa2e06a713cfca94b6bcecc83ab59fcd4f199cd6ba62c38b02f0225c`.
The maintained change adds reproducible cases; the full platform goal stays open.

### GTK paragraph-context parity now has a strict native witness — 2026-12-01

The maintained verifier accepts `--wrapped-eof-context-only CASE NEW_DIRECTORY`
with `ltr`, `rtl`, `override`, `override-pop`, `override-nested`, `override-rtl`
or `override-isolate`. It uses actual stock/Hickory windows and independent
whole/slice Pango references. It retains twelve source hit positions across
three rows, scenes and `comparison.ini`, then requires whole-row, pointer and
hit-grid parity. The original `--wrapped-eof-geometry-only` remains diagnostic;
a successful reference model alone does not establish stock behavior.

All seven strict cases currently exit one in the maintained full build, with
all three comparisons false. The plain build reproduces the LTR and isolate
failures. The original diagnostic profile passes both builds. These are known
production layout gaps, not launch errors or broad regression receipts. Source
bytes and native-reference assertions run before the parity failure.

A private source-bound row-cache probe now carries simple explicit override
state from the worker into its zero-source native prefix. It also incorporates
the maintained logical selection, raw-mark validation and PRIMARY restoration
fixes from `94b400241`. Its older grid verifier passes six cases (ordinary LTR,
RTL, RLO, PDF termination, nested overrides and RTL plus RLO), but fails the
isolate case. Plain passes RLO and fails isolate. Linking the exact new maintained
strict verifier to this probe independently confirms LTR, RLO and RTL-plus-RLO
parity, while isolate has matching rows and the original pointer coordinate but
fails the interior grid. The native isolate stock/probe scenes were inspected:
the probe reverses Latin glyphs that stock keeps left to right.

The isolate counterexample is authored RLO + `outer` + LRI before the large
line. Stock/probe agree at pointer source 103833, but the first grid entry is
103269 versus 103327. A single point would incorrectly accept the rendering.
The experimental parser is not [Unicode's full bidi algorithm](https://www.unicode.org/reports/tr9/):
isolate state and overflow/depth admission remain missing. It stays private;
no production cache, IME, peer, custom-style or large-line-memory acceptance is
claimed here. The maintained change is the stronger executable witness.

All runs terminated without timeout and reaped their private X servers.
Reconstruction, ownership audit and whitespace checks passed. Transfer
`target/editor-handoff/gtk-bidi-context-diagnostics.tar.gz` separately if needed:
218 checksum-verified payloads preserve exact variants, full/plain binaries and
libraries, native failures/positives, captures and case variables. NOTES.txt
identifies source pairings and an unused older-verifier build excluded from
runtime claims. Archive SHA-256:
`3ec219702e773323d1f944052b0d12c0340a11716d9a494be88b9aa2fec3174b`.
The full native-layout and platform goal remains open.

### GTK live-room whole-selection refresh preserves PRIMARY — 2026-12-01

A new focused live-room replay found a delayed native selection loss after
whole-source IM cancellation and peer delivery. Both editors and workspace
bytes converged, but the local whole selection `32406..0` later collapsed to
`31401..31401`; the peer received that false caret. The before-fix trace retains
all five subsequent event-loop observations and exits nonzero without timeout.
The adapter preserved selected text while installing the next window, then
briefly collapsed the native marks before restoring Select All. That intermediate
collapse released PRIMARY asynchronously. The maintained fix assigns the final
clipped start/end marks directly, retaining native selection ownership through
the complete refresh.

Run this focused profile on an isolated X11 display with the existing GTK SDK:

```sh
python3 crates/hick-editor/examples/gtk/verify_room.py \
  target/debug/examples/simple_dev target/editor-linux/gtk/hick_editor_gtk_verify \
  --whole-composition --artifacts NEW_DIRECTORY
```

The driver authors a disposable 1,200-row Unicode/CRLF document: 37,200 bytes,
32,400 UTF-16 units. Two actual mapped GTK editors join the real workspace
WebSocket room. The first selects all from a virtualized tail; the second
appends `REMOTE`. The workspace must persist the peer edit before commit/cancel.
The composing source and selection remain private through multiple room retry
intervals. Delivery resumes automatically without direct adapter packet calls.

Final private-X11 run `target/editor-linux/run-gtk-live-whole-composition-final`
passed, with both host and editor exiting zero and no timeout. Cancellation
preserves selection `32406..0` through subsequent event-loop turns and peer
presence. Commit converges to `候補🐝REMOTE` (10 units); the composition actor's
Undo restores the original plus the peer suffix, and the suffix actor's Undo
restores the original source and `32400..0`. Every phase checks exact workspace
persistence. Converged native PNGs and endpoint CSVs are retained; the cancellation
scene was visually inspected. Full and plain builds also passed the focused
buffer-end/Copy and whole-selection IME profiles; the full build passed the
existing composing-replicas profile. Reconstruction, ownership and whitespace
checks passed. This is one GTK event loop with two room views and public native
IM-context signals; it is not a fresh real-IME-service, separate-process,
accessibility or cross-platform acceptance result.

The ignored archive `target/editor-handoff/gtk-live-whole-composition.tar.gz`
contains 120 checksum-verified payloads, including exact before/fix editor
sources and executables, final runtime library pairs, traces and captures.
SHA-256: `517781cc64cf4a2ff126f70298f85abbbf79c11bfb304c8a22ed3c864184ffa0`.
The existing workspace-host binary's hash is recorded; its source revision was
not independently established. Transfer the archive separately from Git if
needed on the Mac. The full editor/platform goal remains open.

### GTK peer packets during composition — 2026-12-01

The maintained `--composing-replicas-only NEWDIR` profile mounts two real GTK
editors with separate Yrs actors. The first selects source `aa` and starts a
private native IM-context draft; the second appends `REMOTE`. Delivery to the
composing editor returns Busy and leaves its source unchanged. After commit or
cancel, the caller retries that same retained packet. Delivery applies once,
then returns Unchanged on duplicate retry. Both editors converge exactly.

For commit, both replicas reach 32 UTF-16 units. The composition actor's Undo
restores the original 0..2 selection and retains the peer suffix (30 units);
the suffix actor's Undo then restores the original 24-unit CRLF/Unicode source.
For cancel, replicas converge at 30 units, and suffix Undo restores 24. The
peer's relative caret resolves at source EOF after merge and both Undo steps.
The final private-X11 run `target/editor-linux/run-gtk-composing-replicas-frame`
exited zero without timeout. Native draft, converged and peer-window PNGs and
CSV states were retained; the commit peer scene was visually inspected.

Two earlier strengthened runs stopped at screenshot capture before reaching
Undo assertions: the driver tried to snapshot before a native render node
existed. The maintained profile now queues a draw and waits up to two seconds
for a nonempty native scene, rather than accepting a missing screenshot. The
initial source/history-only run passed, and the final strengthened run passed.
The plain GTK build also compiled with collaboration excluded. Reconstruction,
ownership audit and whitespace checks passed. This adds test coverage without
changing the production adapter. Public IM-context signals establish this
adapter boundary; they do not establish real IME-service, network-room,
large-file, screen-reader or Apple/Windows behavior.

The ignored archive `target/editor-handoff/gtk-composing-replicas.tar.gz`
contains 16 checksum-verified payloads, including the final executable, Rust
library, exact source and complete final run. Archive SHA-256:
`e30feb6117583c50025c01a7e191c43adf96984b18fe1ea6cf62f049399b12ab`.
Transfer it separately from Git if the Mac needs these captures. Keep the full
platform goal open.

### GTK whole-source selection and composition — 2026-12-01

The maintained GTK adapter now reports Select All as the complete source range,
independent of the mounted native slice. Native mark movement still validates
and clears that logical selection against the actual mounted marks. The old
multiline EOF selection reported 32400..31752; committing `候補🐝` incorrectly
retained 31752 source units. The fixed native signal replay produces exactly
four UTF-16 units, and one composition Undo restores all original bytes and
selection 32400..0. Cancel and a commit denied after permission revocation
preserve both source and selection. Wrapped Unicode fixtures also pass.

Focused full and plain GTK builds passed `--buffer-ends-only` and
`--whole-selection-ime-only` on private X11 displays. The full build also passed
`--composition-only` and `--replicas-only`. This tests public GTK IM-context
signals; it is not a new operating-system IME-service acceptance result.
These results supersede the earlier clipped whole-selection query/IME finding,
not the experimental direction-prefix layout limitations or pending platforms.

### Zero-source direction prefix passes RTL editing checks; override context remains open — 2026-12-01

A separate cache prototype now carries a hidden paragraph's strong base direction
with an invisible LRM/RLM prefix. The inferred prefix maps to a zero-length
source span and is protected from native edits; source-to-native caret placement
skips it. It is not appended to the immutable document. Full-build Arabic-prefix
geometry passed the whole/slice row reference, EOF caret visibility and the stock
pointer source 103,832. A stronger twelve-point hit grid inside visible glyph
areas also matched stock. The RTL word replay used an upper-right out-of-view
target, reached source zero in both controls from matching anchor 103,833, and
passed exact Copy/Cut/Undo and raw range restoration; Hickory traversed mounted
heads 91,611→0 with 2,718 native marks.

Select All followed by typing initially failed. The prototype had to recognize
the native boundary after the metadata prefix and discard the leftover protected
prefix after whole-source deletion, revalidating the native iterators. Final
full/plain checks replaced the entire authored document with x, restored exact
bytes through Undo/Redo, and copied the complete original source both while the
prefix was active and after history restoration. No inferred marker entered the
copied payload. The source snapshot checks include the authored CRLF and Unicode.

The first history driver incorrectly expected one Undo to restore replacement.
An independent control linked against the unchanged maintained adapter compared
stock/Hickory LTR and RTL files. All four followed the same sequence: x → empty
→ original over two Undo steps, then empty → x over two Redo steps. The final
prototype history test uses this measured native baseline. Earlier single-Undo
assertion failures remain recorded; they do not establish a prefix history bug.
A callback-macro compile failure and subsequent missing-binary launch are also
retained as build/driver errors, not native-editor outcomes.

At that prototype revision, two gaps prevented a production merge. An authored RTL override initially
passed the single whitespace-pointer test, but failed the interior hit grid;
base direction alone does not carry embedding/override/isolate context. Also,
the public selection query reports the mounted clip for Select All even though
Copy has separate whole-document handling. In the prototype it reported
103,909..91,611 before replacement and 103,909..91,621 after restoration while
Copy still returned every original byte. The unchanged adapter's selection()
implementation has the same clipped-query design. Add focused whole-source
selection and IME checks next: finish_ime derives its edit range from the saved
selection, so that path needs direct verification before changing it. These
observations do not establish whole-source accessibility, IME or peer-cursor
correctness for the inferred prefix. The maintained production adapter is unchanged.

All accepted private runs exited zero without timeout and reaped their owned
servers. Transfer `target/editor-handoff/gtk-direction-prefix-prototype.tar.gz`
separately: 182 checksum-verified payloads retain built source/binary variants,
full/plain libraries, baseline history control, raw failures and final receipts.
NOTES.txt identifies case variables, source pairings and invalid early assertions.
SHA-256: `180b97523e50bd910e03264e491721884f85667e220b7ed8a7b3ccbd08b14a58`.

### Source-bound native row-cache prototype corrects LTR, but not RTL context — 2026-12-01

A separate adapter build on baseline `c68f620ee` now exercises the intended cache
path, not just reference shaping. It captures an immutable source/line request
and copied native font/width state, reads and projects the entire line on a GTask
worker, shapes it with an isolated Pango map and indexes row starts in one linear
UTF-8/source pass. The GTK callback checks source identity and captured style,
uses a weak native view reference, and aligns bounded windows to cached global
row starts. The readable native slice stays mounted while work is pending.
Prototype changes remain in the ignored evidence archive; production is unchanged.

The initial full-build geometry run matched global LTR rows but clipped the EOF
caret: its y was 216 pixels into a 216-pixel view. A pinned-tail reprojection
variant fixed that. Full and plain geometry checks then passed with source head
91,605, matching stock whole-paragraph row starts and pointer source 103,766.
The source caret remains 103,903 at viewport-relative y=200 with height 16.
The actual tail scene was inspected. These are source-row/pointer/visibility
checks, not an assertion of identical fractional rasterization.

Controlled race checks delayed result publication by 250 ms on the worker.
A real prefix edit (Z), resize and native-widget replacement all passed final
geometry/source checks. Traces show rejection of the old source (`source=0`),
rejection of the old width (`style=0`) and safe disposal after `widget-gone`,
followed by admission of the current result. The delay is a race-test gate, not
cache latency evidence. The first source-edit driver accidentally let xdotool
`type` consume later command arguments; that exit-one receipt is retained and
superseded by the actual Shift+Z key replay. The ungated resize/replacement
checks passed too, but did not prove the old result was still in flight.

An aligned LTR oversized-line word replay also exited zero: stock and Hickory
both started at range anchor 103,774 and reached zero; Hickory mounted heads
traversed 91,605→0. Its 2,725 native marks, exact source/native mapping,
Copy/Cut/Undo and raw selection-direction restoration checks passed. All accepted
private runs terminated without timeout and reaped their owned X servers.

RTL blocks treating this as a general native-layout fix. With a strong Arabic
prefix followed by a large Latin suffix, row arrays still match globally, but
the source under the same pointer differs: stock 103,832, Hickory 103,772.
Both screenshots show the missing paragraph alignment context. A direction-tag
variant also exited one at that assertion. GTK 4.22.4's
[paragraph setup](https://github.com/GNOME/gtk/blob/4.22.4/gtk/gtktextlayout.c)
uses tag direction only when the paragraph has no strong base direction; a strong
Latin suffix therefore does not inherit the hidden Arabic prefix through that
tag. Row starts alone cannot establish native bidi/hit-test parity. Full paragraph
context, bidi controls/isolates, bounded coverage for unbreakable rows, custom
tags/styles, real IME/peer arrival and large-line memory/latency still need work
before this prototype can replace the maintained adapter. The full goal stays open.

Transfer `target/editor-handoff/gtk-native-row-cache-prototype.tar.gz` separately.
Its 114 checksum-verified payloads retain exact adapter/verifier variants,
full/plain binaries and libraries, build helpers/metadata, fixture, inspected GTK
source and all twelve runtime directories, including the clipped-caret, driver
and RTL failures. NOTES.txt identifies source pairs and controlled gates.
SHA-256: `fe7c6daf74b608fee2512e9e0f6fe368e75a04e75983692f700dc52674ac323f`.

### Isolated Pango worker reproduces references during native navigation — 2026-12-01

Temporary variants of the maintained EOF geometry verifier tested the background
shaping mechanism before adding a production alignment cache. The worker receives
owned text and copied font description, Cairo backend/fontmap DPI/options,
language, direction/gravity, matrix and glyph-position rounding settings. It
creates its own PangoCairo fontmap, context and layout and asserts a different
thread identity. It never accesses a GTK widget or borrowed native context.
PangoCairo documents [per-thread fontmaps for multithreaded use](https://docs.gtk.org/PangoCairo/type_func.FontMap.get_default.html).
The existing Rust code-wrap index is lexical; it does not provide these native
font-dependent paragraph row breaks.

Full/plain worker-only probes reproduced all native reference row arrays for the
103,903-unit fixture. Final independent-input probes also passed in both builds,
with actual X11 Left/Right events moving Hickory's caret 103,903→103,901→103,903
before the whole-paragraph worker produced its result. Full-build action times
were 27,447/46,035 µs, versus worker completion at 87,678 µs; plain times were
21,286/42,582 µs versus completion at 84,522 µs. Independent 5 ms heartbeats
continued, with maximum measured gaps 19,302 µs (full) and 12,065 µs (plain).
The final interval is included. All native/reference, source-byte, source-window
and geometry assertions passed. Every accepted run exited zero without timeout
and reaped its owned X server.

Stock is retained as a measured control: its second action followed worker
completion, and its independent heartbeat gaps reached about 130 ms. The initial
probe required stock actions to finish during computation and exited one; this
was an unmet timing witness, not Hickory corruption. Later probes separated the
component's during-computation assertion from the stock timing measurement.
Intermediate heartbeat data was biased because one callback both pulsed and ran
a nested input dispatcher. One version also omitted the final interval. Those
raw receipts remain in the archive, but only the final independent-source metrics
above support latency claims. Arrow completion and rendering latency remain
different observations; these samples do not establish a 60 Hz guarantee.

No production adapter or maintained verifier code changed in this commit. The
ordinary geometry command still shapes its small reference synchronously. The
isolated worker is a feasibility prototype, not an installed row cache: source,
font/width, widget-lifetime and generation admission, cancellation/coalescing,
large-line memory/latency, tabs/indent/bidi/custom fonts, actual edits/IME and
preserved reading/selection through result application remain required work.
The oversized native row-phase gap is still unfixed. A production request should
capture the immutable source and perform its large text read on the worker,
rather than copy a full paragraph on the UI thread as this small verifier does.

Transfer `target/editor-handoff/gtk-isolated-worker-shaping.tar.gz` separately.
Its 117 checksum-verified payloads retain prototype source/binary pairs, full/plain
libraries/build metadata, fixture, private runner/build helpers and accepted plus
failed/biased diagnostic receipts. NOTES.txt defines each metric and its limits.
Baseline: `b64c5755c`. SHA-256:
`136ecf20b7a55595c9179b4ff07cd685dc10fd22bdd835fcb4319e7966f94696`.

### EOF geometry isolates oversized wrapping's slice phase — 2026-12-01

Run `hick_editor_gtk_verify --wrapped-eof-geometry-only NEW_DIRECTORY` on owned
X11. This short maintained diagnostic stops before word selection. It records
native source row starts, viewport, pointer/caret source positions, native caret
geometry and an actual screenshot after Ctrl+End. It compares the last twelve
rows against whole-text and mounted-suffix Pango models using the native LTR
context. GTK 4.22.4 reserves one pixel for the cursor in its
[screen-width calculation](https://github.com/GNOME/gtk/blob/4.22.4/gtk/gtktextview.c),
so both models use 545 pixels for a 546-pixel view. Initial 546-pixel controls did
not reproduce stock; changing only to the native context did not fix that
reference. The corrected control reproduces stock exactly.

Final full/plain diagnostic runs exited zero without timeout and reaped their
owned servers. Stock and Hickory views were both 546×216. At EOF, stock's native
rows matched whole-paragraph shaping. Hickory mounted source 91,615..103,903;
its native rows matched suffix-only shaping, while whole-paragraph rows differed.
Near the pointer, stock's row starts at source 103,764 and Hickory's at 103,712;
pointer source positions are 103,766/103,714. Both source carets remain exactly
103,903. Hickory's native caret y=3,026 lies 200 pixels into its viewport at
y=2,826, with height 16. The source bytes and mounted head remain unchanged by
the diagnostic. Actual native EOF screenshots were inspected before maintenance.

This isolates the earlier starting-word discrepancy to wrapping context before
the gesture: native shaping of a suffix restarts the paragraph's greedy row
phase. It is not evidence of a drag-selection mapping failure. The diagnostic
requires valid native reference models, but records whole-source parity as a
boolean; it does not require today's known difference to persist. A zero exit
means the measurement/reference checks passed, not that Hickory has stock row
parity. No production fix was made. A repair must preserve immediate readable
text and authoritative revision/font/width checks rather than introduce unbounded
whole-paragraph shaping on the UI thread. Broader script/bidi/font and viewport
positions remain unverified by this single Unicode-prefixed fixture.

Transfer the ignored `target/editor-handoff/gtk-wrapped-eof-geometry.tar.gz`
separately. Its 61 checksum-verified payloads retain final full/plain source and
binaries, libraries, fixture, four diagnostic source/binary pairs, private runner,
raw receipts and captures. NOTES.txt explains inherited temporary CLI/success text
and CSV column units; those geometry-only runs did not execute drag assertions.
SHA-256: `29b8919c1090ce5334aca2260b2baccf5e72b1c9339ee5c8e1c52ccfad7cf98b`.

### Maintained oversized-line backward word traversal — 2026-12-01

Run `hick_editor_gtk_verify --pointer-word-oversized-backward-only NEW_DIRECTORY`
on owned X11. The earlier six-second stock gesture stopped short of source zero;
a longer, farther-out gesture now establishes traversal in both controls. This
separate profile uses 3,000 motions at 10 ms, a 400-pixel upward target and a
window at y=500 so the target remains on-screen. Its dispatch is bounded at
38 seconds per control. Animations are disabled as in the established pointer
suite. Both duration and distance changed; this does not isolate a timing cause.

Temporary full/plain probes and final maintained full/plain replays all exited
zero without timeout and reaped their owned X servers. The fixture is 103,907
UTF-8 bytes / 103,903 UTF-16 units, one Unicode-prefixed authored line plus CRLF.
Its independently reconstructed UTF-8 SHA-256 is
`27883ce54efbde8580432fde4b1fbedec64e412aa71194f2e7d9af76efba0a00`.
Both stock/Hickory ranges reached zero. Hickory mounted heads traversed
91,615→0; final full/plain native mark counts were 2,726/2,717. Per-mark range
anchor/direction, actual native/source mapping, exact authored-byte Copy/Cut,
source-preserving Undo and raw source anchor/caret restoration all passed.
The temporary full replay completed in 67.68 seconds. Actual selection/Undo
captures are retained; a native selected scene at source zero was inspected.
No production adapter behavior changed.

This is not layout parity: at the same requested starting coordinates, stock
selected a range ending at 103,774 while Hickory ended at 103,721. The nearby
word ends differ (numeric text versus token4991). Retain this as an unresolved
native layout/reading-position comparison, not an intentional difference already
accepted or a source-mapping failure. A next witness should capture and compare
native text/geometry at EOF before dragging to explain the discrepancy.
Forward word autoscrolling, native animations, touch/Wayland and other platforms
remain separate open checks. The earlier six-second failure stays historical;
this longer sequence supersedes only the absence of oversized backward traversal
evidence, not the different starting layout.

Transfer `target/editor-handoff/gtk-oversized-backward-word.tar.gz` separately.
Its 54 checksum-verified payloads include final source/binaries, linked libraries,
probe pairs, reconstructed fixture, private runner and terminal receipts/captures.
SHA-256: `2bc47b78d34179bc9ac3e39ca0695438169b7e5bc1c4898d3e0656566fb1fc09`.

### Maintained backward word dragging from whole-source EOF — 2026-12-01

Run `hick_editor_gtk_verify --pointer-word-backward-only NEW_DIRECTORY` on an
owned X11 display. This maintained companion covers unwrapped and wrapped
multiline fixtures only. It requires Ctrl+End to reach the complete source EOF,
selects a nonempty word above the trailing empty row, then drags upward through
600 real pointer motions. The preceding click's native multi-click interval
expires first. Word-range extension is measured with ordered endpoints; native
insert/bound marks are independently checked against the raw source selection.
Cut/Undo must restore both raw source endpoints exactly, not just the same range.

Final full/plain GTK replays exited zero without timeout and reaped their owned
X servers. Stock and Hickory started at matching range anchors 60,541 (rows) and
60,611 (wrapped rows), and reached zero. Hickory mounted heads traversed
58,866→0 in both cases. Full-build native mark counts were 1,217/1,365;
plain-build counts were 1,217/1,368. All range direction/anchor, authored/native
text mapping, exact selected-byte Copy/Cut, source-preserving Undo and raw
selection-direction checks passed, with actual end/Undo captures retained.
Temporary whole-EOF probes passed in both builds before the profile was
maintained. The shared wrapped-oversized-line *character* replay also passed.
No production adapter behavior changed in this commit.

The first maintained full/plain runs omitted the existing pointer suite's
animation settings. Stock then failed the fixed-duration reach-zero assertion
(for example, the full run stopped at 37,890). Restoring the established
`gtk-enable-animations=false` and nonblinking cursor setup made both final runs
pass. Retain those failures as driver diagnostics; this does not establish word
scrolling speed with native animations enabled. Forward word autoscrolling,
oversized-line word traversal, touch/Wayland and other platforms remain open.

The ignored `target/editor-handoff/gtk-whole-source-backward-word.tar.gz` contains
107 checksum-verified payloads: final full/plain source and binaries, linked
libraries, temporary probe pairs, private runner and runtime receipts/captures.
The first maintained-run receipts and character safety receipt are retained,
but their overwritten intermediate verifier binaries are not claimed as exact
pairs. Transfer separately; SHA-256:
`3371551724f3a3a2c431ebb436e69fea5a30919e19e1633f51ad048246aa8c61`.
This extends the earlier mounted-tail backward evidence to actual whole-source
EOF after the Home/End fix; it does not supersede the unrelated failed cases.

### GTK whole-source Home/End and Shift anchors — 2026-12-01

The maintained `hick_editor_gtk_verify --buffer-ends-only NEW_DIRECTORY` profile
isolated the preceding Ctrl+End discrepancy. Before the fix, stock completed all
multiline editable/read-only key sequences at source end 32,400; Hickory's first
Ctrl+End stopped at 5,184. The terminal replay exited one without timeout. Its
exact executable, native library and verifier/adapter sources are retained.

The GTK move-cursor handler now intercepts only nonzero
`GTK_MOVEMENT_BUFFER_ENDS`, resolves Home/End against the immutable whole-source
snapshot and uses the existing guarded `show` projection. Shift retains the
source anchor, including an offscreen anchor and whole-document Select All.
The native default is stopped for that step; composition, checkpointed IME,
unfinished edits and installation refuse the jump. Other movement remains native.
Read-only navigation is allowed because no source bytes change.

Final full/plain native X11/Cairo replays both exited zero without timeout and
reaped their owned X servers. Each compared stock/Hickory multiline CRLF and
wrapped oversized Unicode-line fixtures, source ends 32,400 and 31,200. Actual
Ctrl+Home/End and Shift sequences, opposite-end and interior anchors, Select All
extension, editable/read-only views, exact source-preserving Copy, source bytes
and endpoint screenshots passed. A wide-line end capture was visually inspected:
the caret is visible at the final displayed source edge. The related full-build
composition profile passed. These fixtures establish whole-source navigation
past mounted windows, not large-file throughput or every platform's shortcuts.
The earlier backward word-drag evidence remains scoped to its original starting
positions; it was not rerun from EOF after this fix. Forward word autoscrolling
and oversized-line word traversal remain separate open checks.

Transfer the ignored `target/editor-handoff/gtk-whole-source-buffer-ends.tar.gz`
separately. It contains the exact before pair, final full/plain source and binaries,
linked libraries, private runner and terminal receipts/captures. Intermediate
pre-Select-All-expansion receipts are included as diagnostics; their overwritten
verifier executable is not claimed as an exact retained pair. SHA-256:
`2ffac77f011ef988417f85bf3792116ca1e89b37b8bf0f76b456a233724d7e08`.
This supersedes only the whole-source Home/End gap identified below.

### Word dragging: interior pointer and backward traversal diagnostics — 2026-12-01

Moving the previous temporary word-drag witness from x=0 to x=20 did not change
forward behavior. Both 10 ms and 50 ms motion intervals ended at source 1,418,
viewport Y zero, and failed Hickory's source-window traversal assertion. These
runs exited one without timeout; owned servers were reaped. GTK 4.22.4's
[upstream text-view implementation](https://github.com/GNOME/gtk/blob/4.22.4/gtk/gtktextview.c)
provides a consistent explanation: the word-selection branch selects ascending
start/end as insert/bound, then scrolls insert onscreen; its scan timeout also
scrolls insert. This inspection plus runtime evidence explains the forward
limitation; it does not establish that every GTK word gesture has that limit.

A backward-only probe focused the window, sent Ctrl+End, then double-clicked and
held inside text at x=20, height−48. An earlier height−16 attempt failed to
establish a nonempty starting word selection near the trailing empty row and is
retained as a driver failure. In the corrected replay, rows and wrapped rows
both completed stock/Hickory backward selection, native/source mapping, exact
selected-byte Copy, Hickory Cut/Undo and screenshots. Hickory traversed mounted
heads 11,670→0 (rows) and 12,126→0 (wrapped rows), with 1,754/1,753 native marks.
Source range anchors were 14,333 and 14,403 and the extending endpoints reached
zero; raw native mark orientation was checked separately from range direction.
Stock started much later, at 60,541/60,611. Thus these Hickory cases prove backward
word traversal from a mounted-tail region, not from the complete document end.

The same run then failed the oversized-line stock reach-zero assertion. Its
terminal exit was one; do not report the whole three-case profile as passing.
No production source changed. The disparity after Ctrl+End is a concrete next
navigation check: the adapter's move-cursor handler currently only cancels prose
scroll, leaving GTK to navigate the mounted buffer. Isolate whole-source Home/End
and shifted selection before changing that behavior. Forward word autoscrolling,
oversized-line word traversal and other native platforms remain unverified.

The ignored `target/editor-handoff/gtk-word-interior-backward-diagnostics.tar.gz`
retains all temporary source/binary pairs, four run directories, linked libraries,
private runner and inspected upstream source. Transfer separately; SHA-256:
`440be142f2a381de6ad68d039560e0985b9266a5d57336d6c26046cf06a48bfa`.

### Word-drag window probe remains inconclusive — 2026-12-01

Three temporary full-build GTK/X11 verifiers tried double-click-and-hold followed
by the existing 400/600-step out-of-view motion sequence. The first failed the
character-drag anchor assertion on stock GTK. Native word selection kept insert
at zero while moving selection-bound: its raw initial marks were 3..0. This is
not evidence of Hickory losing an anchor. A second probe compared range endpoints
in motion direction; stock passed those assertions, then Hickory correctly
exposed that the remaining native-highlight assertion still assumed character
mark orientation. The third compared native marks against the raw Hickory source
selection while retaining range-direction assertions and exact mounted text.

The third run reached the intended cross-window assertion and exited one there:
stock and Hickory both extended only to source offset 1,418, with viewport Y zero
and no source-window movement. Hickory's mounted bounds stayed 0..14,482.
Its per-mark range anchor/direction checks passed (1,182 native marks), but this
sequence did not exercise virtual-window word traversal. The third run's stock
forward/backward range receipts passed as well. All three private runs terminated
without timeout and reaped their owned X servers. No production change or new
maintained profile follows from this inconclusive driver. A future witness must
first establish actual stock word autoscrolling, retaining raw native/source
mark orientation separately from range-extension measurements. Character-drag
coverage does not establish word-drag coverage.

The ignored `target/editor-handoff/gtk-word-window-diagnostics.tar.gz` retains
all three temporary source/binary pairs, receipts, linked native/Rust libraries
and the private runner. Transfer separately; SHA-256:
`f1756305aff0f5bc1a9ca215595633ded8f864bcea020eb0c1347b701a07ac0e`.
These are failed diagnostic receipts, not accepted platform evidence.

### Maintained continuous-motion GTK profile — 2026-12-01

Run `hick_editor_gtk_verify --pointer-prose-continuous-only NEW_DIRECTORY`
on an owned X11 display. This companion to `--pointer-prose-late-only` admits
worker metadata immediately, requests no replay pause, and requires native
motion between admission and actual text application. It preserves the anchor;
the caret may advance with real input. Existing every-mark direction checks,
source/native mapping, selected bytes, Copy/Cut/Undo and later paint checks stay
active. The held-pause profile retains exact directed-selection preservation.

Focused native replays passed in full and plain GTK builds, plus the full-build
held-pause safety replay. All three exited zero without timeout and reaped their
owned X servers. Full-build admission/application were 1,021,963/1,114,457 µs,
with motions 63→66 and selection 0..11,065→0..11,232. Plain-build phases were
1,038,587/1,130,541 µs, motions 64→67 and selection 0..11,238→0..11,420.
View/buffer/source revision and authored CRLF mapping survived. The native
balanced/greedy row comparison and nonempty later paint capture passed.
No production adapter behavior changed. These small-fixture X11 checks do not
establish a frame-time budget, Wayland, IME or other-platform behavior.

The ignored `target/editor-handoff/gtk-prose-continuous-maintained.tar.gz` retains
maintained source, full/plain executables and libraries, the private runner and
all three runtime receipt directories. Transfer separately; SHA-256:
`d288695727e558ed548f058e851ca0bc7dad0243db3de986a4b99c8e5166d3d6`.
It supersedes the temporary probe for repeatability and accurate pause metadata;
the preceding diagnostic record remains historical evidence.

### GTK uninterrupted-motion metadata diagnostic — 2026-12-01

A temporary verifier derived from the maintained held-pause profile removed the
quiet gate and the driver's one-second pause. It retained the existing per-mark
direction/anchor, source mapping, selected-byte and clipboard/history assertions.
Only the arrival assertion allowed the caret to advance with real pointer input;
the anchor still had to remain unchanged. No production adapter code changed.
The full GTK build on private X11/Cairo exited zero without timeout, and its owned
X server was reaped. This is one diagnostic run, not a maintained new profile or
plain-build, Wayland, Apple, Windows or IME evidence.

Worker admission occurred at 1,021,401 µs and native projection at 1,124,706 µs.
Native motion counts increased from 63 to 68; source selection advanced from
0..11,065 to 0..11,232. The source revision, view and buffer identity remained
unchanged, and the projected space retained its authored CRLF bounds. Balanced
and greedy native row starts differed. A real later paint was captured at
1,147,253 µs with button 1 still held (paint count 79 to 81). This establishes
application during continuing native motion; it does not establish a frame-time
budget or exact selection preservation in the absence of input.

The ignored archive `target/editor-handoff/gtk-prose-continuous-probe.tar.gz`
contains the temporary source/binary, linked GTK and Rust libraries and runtime
receipts. SHA-256: `3def653396aff6d45ab9af5e599d5da494268ddde9d1446e998cffec80039a0c`.
Transfer it separately. The inherited progress receipt still says a pause was
requested: that metadata was not changed in this temporary probe. The archived
driver source, not that inherited field, establishes removal of the pause.

For each original requirement, retain its tested revision/features, command and
terminal status, raw state/source, actual screenshot, relevant source/binary
hashes and measurement scope. Fix failures in owning literate entries, then run:

```sh
python3 hickory-dogfood/tools/behavior.py generate
python3 hickory-dogfood/tools/behavior.py check
python3 hickory-dogfood/tools/behavior.py audit
git diff --check
```

Update focused evidence with what ran and what remains. Commit source and outputs
together through installed hooks. Do not watch broad post-commit logs: the
maintainer can use `just checks-status`. Keep the overall shared-editor goal open
until requirement-by-requirement native evidence supports completion.
</handoff:entry>

</handoff:doc>
