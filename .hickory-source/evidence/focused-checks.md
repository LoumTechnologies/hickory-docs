<book:doc xmlns:book="http://www.hickorydocs.com/1.0">
# Inspect the checks that actually ran

## Shared editor continuation — 2026-11-30

For maintainers continuing the embeddable editor from `569b57d4`. That commit
was fetched from `origin/master` and fast-forwarded before these checks. Both
`just literate-bootstrap` and `just literate-sync` passed. This is an initial
Linux runtime record, not acceptance of the full cross-platform editor.

The Linux host runs Ubuntu 26.04, Qt 6.10.2 and GTK 4.22.4. The Rust release
library was built with `ffi,markdown,collaboration`. The Qt fixture enabled
Markdown and collaboration; the GTK fixture also enabled room transport.
GTK development packages were extracted under `/tmp/hickory-editor-gtk-sdk`
and linked against the installed native libraries because system package
installation requires authentication. No application source was changed for
that SDK setup.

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

Two gaps still prevent a production merge. An authored RTL override initially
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

### GTK worker metadata applies during a held prose gesture without replacing its editor — 2026-12-01

The new maintained `--pointer-prose-late-only NEW_DIRECTORY` profile verifies
worker preparation, GTK-thread admission, native text application and later paint
as distinct phases. It uses the same 240 declared two-line Unicode/CRLF paragraphs
as the preclassified profile. The worker prepares those declared source endings;
it does not discover Markdown semantics or benchmark parsing throughput. Literal
source remains readable and independently source-mapped before application.

Start the worker after native marks have extended the forward drag. The replay
requests 400/600 forward/backward motions at 10 ms intervals and a one-second
held pause after forward step 150. Submit a ready packet during that pause, then
wait until a declared CRLF actually appears as a native space. Query the surface
pointer mask to prove button 1 remains held, and require unchanged native motion
counts between admission and application. At that point the exact source anchor
and caret, native editor/buffer identity and source revision must remain unchanged.
The CRLF-to-space source bounds and complete-paragraph native row starts are
checked independently; native balanced rows differ from a same-context greedy
Pango layout. Input resumes afterward under the existing strict direction,
anchor, native-text, source-mapping and real Copy/Cut/Undo assertions.

Rebuilt full Markdown/Yrs/rooms and plain optional-features-off hosts both passed
with native terminal exit zero and no timeout. The full run launched/observed-ready/
admitted/applied the packet at approximately 1.005/1.026/1.696/1.778 seconds;
the plain run at 1.013/1.035/1.685/1.769 seconds. These include deliberate replay
coordination and polling, not a latency or throughput budget. Full native motion
counts stayed 96/96 across admission/application with selection `0..16952` intact;
plain counts stayed 95/95 with `0..16782` intact. Both preserve native view/buffer
identity and the captured source revision. Full forward/backward native mark
counts were 767/1037 and plain counts 759/1032. All eight direction receipts retain
anchors and report no reversal, with mounted source heads spanning 0..34460 and
returning to source zero. Copy retains the complete selected authored CRLF range;
Cut/Undo restores exact source and directed selection.

Screenshots wait for a subsequent native after-paint and a non-empty scene. Full
paint counts advance 116→117 before capture at 1.803 seconds, and plain 117→118
before capture at 1.793 seconds; button 1 remains held. Source text can be applied
before a paintable scene exists. The first full maintained run passed its arrival
assertions but failed an immediate scene capture; it is retained and is not
counted as a terminal pass. The final profile requires the distinct paint receipt
and actual image rather than accepting a pending capture or forcing a frame.

Earlier unpaused probes made two driver mistakes: a device modifier query did
not establish button state, and a successful admission was treated as immediate
projected text. The byte trace showed literal LF at byte 180 immediately after
admission, matching the adapter's queued projection. Those diagnostics are not
reported as component failures. The public header now clarifies that true queues
projection and is not a native-text completion receipt. Production adapter logic
is unchanged from `da8d8b2f8`.

The final full host also passed the preclassified prose profile and focused
paragraph attachment/stale or busy metadata, exact editing/Copy/Undo, 128-line
reading/resize/clear and replica checks. No broad regression or post-commit status
monitoring ran. The separately transferable local capture archive is
`target/editor-handoff/gtk-prose-worker-arrival.tar.gz` (4,560,509 bytes,
SHA-256 `33e15bb5eb19ba314e469c640bba7fc8461932cc1cbda2cfb8f58c657820a97a`).
All 193 payload checksums passed after extraction. It retains final raw state,
layout/paint receipts, screenshots/CSV, diagnostic failures and source/binary hashes.
This establishes controlled held-pause application plus continued dragging in
X11/Cairo at the recorded font/allocation. It does not establish application under
uninterrupted motion, large-load input latency, live IME/peer traffic at arrival,
word/touch/Wayland variants or native Apple/Windows behavior. Those remain part of
the full goal and host handoff.

### GTK dragging crosses projected prose paragraphs in both directions — 2026-12-01

The new maintained `--pointer-prose-fast-only NEW_DIRECTORY` profile exercises
balanced native rows and actual soft-ending projection together. It declares
240 two-line Unicode paragraphs with 720 authored CRLF endings: 93,010 bytes and
92,050 UTF-16 units. Each paragraph's first ending becomes one native space;
GLib independently counts authored UTF-16 units for those declarations. Stock
receives the independently projected display; Hickory receives authored bytes
and the source-bound classification. The first projected space must map over
both CRLF units. Native first-row breaks are 16 for greedy stock and 12 for
balanced Hickory at the recorded 136-pixel text width. Initial INI and screenshots
prove that both projection and balancing are active before input.

The unchanged pre-fix adapter failed this profile in both full and plain builds.
Backward dragging reached source 24119 (paragraph 63, raw source row 189), native
caret zero and native Y zero, then stopped. Anchors, direction and mounted-text
mapping remained correct, but the destination assertion failed. Paragraph
alignment was replacing the earlier scrolling context with the current
paragraph's first row, so every attempted refill loaded that same paragraph.
The host now takes the earlier context row instead of discarding it when adding
a complete paragraph. The same source-bound extent correction already verified
for code wrapping now covers balanced prose too. Keeping context alone exposed
a forward-direction reflow reversal; the combined change passes without the
experimental extra edge-refill mechanism. See the actual construction in
[the GTK host](../mechanisms/crates/hick-editor/gtk-host.md).

Rebuilt uninstrumented full Markdown/Yrs/rooms and plain optional-features-off
hosts both passed with terminal exit zero. Every native mark still checks source
direction, with independent authored/native scalar mapping and projected mounted
bytes checked during motion. Both retain their original anchors, traverse a
bounded source window, return to source zero, Copy the complete selected authored
range with CRLF, and restore source/selection through real Cut/Undo. Hickory's
full-build directions delivered 736/1015 native mark notifications and the plain
build 736/1013, with source-window heads spanning 0..21055. The maintained verifier
bytes are identical in before and after controls; no assertion was relaxed.

The narrow 150-pixel window uses requested 10 ms motion 200 pixels outside its
edges, with its top at 300 on the owned 900-pixel display. Both targets stay on
the display. An earlier 100-pixel-distance probe never crossed the mounted budget
and is retained as a fixture limit, not product failure or rebase acceptance.
The accepted profile does not claim equal stock scroll distance, delivered 100 Hz,
whole-file selection or 60 Hz performance.

Focused full-host paragraph attachment/stale-metadata/editing/Copy/Undo and
128-line paragraph reading/resize/clear checks passed, including their replica
variant. The prose profile also passed native raggedness improvement, font changes,
reading/selection preservation, composition signal commit/Undo/Redo and two-view
peer/local-Undo checks. A repeated `--pointer-code-fast-only` safety run completed
with native exit zero and no timeout using a receipt written before cleanup.
The first code safety wrapper ended with exec status 143 after printing all native
completion assertions but without a terminal receipt; it is not counted as a
terminal pass. Its owned native processes were absent on inspection, its orphan
X server was identified by the exact run log and terminated, and the interrupted
record is retained. No broad regression or post-commit monitoring ran.

The separately transferable local archive is
`target/editor-handoff/gtk-projected-prose-pointer.tar.gz` (7,296,075 bytes,
SHA-256 `0636f9dd81d0309d13718e17a1d8cff0d8d1431dc364d141c2036af55bdc4147`).
All 271 payload checksums passed after extraction. It retains unchanged
before/after verifier source, baseline/final binaries and hashes, native state,
CSV/screenshots/layout proof, failed experiments, the interrupted and terminal
safety receipts, and a payload checksum manifest. The fixture and expected display
are reconstructed from the maintained generator, not runtime source dumps. These
fixed-allocation X11/Cairo results supersede earlier pending status only for this
preclassified vertical prose profile. Classification arriving during dragging,
rich-child/word/horizontal gestures, font/resize changes during a held gesture,
touch, Wayland and remaining native Apple/Windows checks stay open. Composition
signal replay is not real-service IME during a held projected-prose gesture.

### GTK code-wrap dragging preserves reading through native extent corrections — 2026-12-01

The regression captured below is fixed for the maintained X11 code-wrap profile.
The decisive geometry trace showed a passive reading-position change even though
the widget remained 546×216 with a 216-pixel adjustment page. After a rebase,
the viewport's first source position moved from row 335's final visual row back
to the beginning of row 335 during native allocation/validation. The caret then
reversed despite continued downward motion. Capturing only widget-size changes,
refreshing native scroll bookkeeping, validating around the caret, and retaining
the original checkpoint until the next input did not fix the strict witness.

The host now retains a source-bound reading reference during a held code-wrap
gesture. Ordinary native scroll changes update it. When GTK changes adjustment
extents, restore that reference without treating the background correction as
user scrolling or recapturing transient coordinates. Reapply it before the next
native input, then allow the next real drag scroll to advance it. Dirty code-wrap
tags are applied before completing a new pointer viewport. The reference must
still match the source snapshot and mounted window; private IME/source edits and
unmapped views are guarded. Gesture boundaries and wrap-mode changes clear it.
The source selection is neither clamped nor synthesized, and the strict verifier
from `35d790bf0` is unchanged. See the actual mechanism and its reasoning in
[the GTK host](../mechanisms/crates/hick-editor/gtk-host.md).

Rebuilt uninstrumented full Markdown/Yrs/rooms and plain optional-features-off
hosts both passed `--pointer-code-fast-only NEW_DIRECTORY` with terminal exit
zero. All eight stock/embedded direction receipts have no anchor loss or reversal.
Hickory delivered 728/1035 forward/backward native mark notifications in the full
build and 731/1036 in the plain build. Source windows reached head 66610 and
returned to zero. Native row geometry and screenshots establish the intentional
quoted-string wrapping difference before input. Directed source selection,
independent scalar/UTF-16 mapping, mounted bytes, exact CRLF, complete selected-range
Copy and Cut/Undo all passed. This does not claim equal stock scroll speed or
whole-file selection: the selected range crosses multiple bounded source windows.
Requested 10 ms motion may coalesce; it is not guaranteed 100 Hz delivery.

The final full host also passed all three original fast native-wrap fixtures
(unwrapped rows, wrapped rows and a partial oversized wrapped line), retaining
all 12 direction receipts with no reversal or anchor loss. Focused
`--code-wrap-only` multiline lexical wrapping and distant-edit checks passed,
as did `--composition-only` native signal replay with exact CRLF commit/Undo/Redo.
That composition check is not new real-service IME evidence or proof of IME during
a held code-wrap gesture. No broad regression suite or post-commit monitoring ran.

The separately transferable local archive is
`target/editor-handoff/gtk-pointer-extent-reading.tar.gz` (22,896,586 bytes,
SHA-256 `946436a0c02b7972b9630b2081d5c346d3deb58c7e8092a13c9f9d3c10301a55`).
All 585 payload checksums passed after extraction. It retains final runs,
raw state/CSV/screenshots, exact baseline failures, same-allocation geometry traces,
failed diagnostic variants, final source/binary hashes and a checksum manifest.
The older `gtk-code-pointer-regression.tar.gz` archive remains a historical
negative record. This fix does not establish balanced-prose projection, rich-child
or horizontal code-wrap dragging, drag-resize, other fonts/scales, touch or Wayland.
The complete cross-platform goal remains open, including native Apple and Windows.

### GTK syntax-aware wrapping regression captured before the extent fix

The maintained `--pointer-code-fast-only NEW_DIRECTORY` profile extends the
vertical source-direction witness to actual syntax-aware wrapping. Its 800 Unicode
CRLF rows contain quoted strings. Before motion, native geometry must show a stock
greedy row break inside the string and an intact Hickory string on one display
row. The retained initial screenshots also show that deliberate layout difference.
It then uses the same real X11 input, every-native-mark direction assertion,
independent source/native mapping, mounted-byte checks and Copy/Cut/Undo checks.
The requested motion cadence is 10 ms, not a guarantee of delivered 100 Hz events.

At `35d790bf0`, full Markdown/Yrs/rooms and plain builds both failed with terminal
exit one at the Hickory forward-direction assertion. Their stock forward/backward controls pass
with no anchor loss or reversal. Those failures stopped before Hickory Copy/Cut/Undo acceptance, so those later
checks were not established by the negative runs. A separate
diagnostic stock GtkTextView with the same native nonbreaking tags also passes
both directions (742 and 987 native mark notifications). Its following Hickory
case still fails. This comparison does not identify a complete GTK fix, but it
rules out treating the observed failure as established stock behavior.

In the first instrumented run, a source-window rebase changes head 23520 to 43119; downward
motion then exposes source caret 47150, 46581 and 46872. Later diagnostic variants
expose 47461 followed by 47382 while motion still points downward. Timed CSV
samples can miss these transitions; the strict native-mark assertion catches
them. Applying tags earlier, requeuing the reveal, validating a second snapshot,
and preserving tags in unchanged complete rows each failed the same strict
witness. Those unsuccessful implementation changes were removed. The production
GTK adapter in `35d790bf0` stayed byte-identical to `6c209e2b1`; that commit added
a reproducer and evidence, not a claimed repair.

The trace narrowed further work to source-window installation, native code-wrap
tag/layout and the held-pointer viewport boundary in [the GTK host](../mechanisms/crates/hick-editor/gtk-host.md).
Preserve native anchors and source mapping; do not hide the reversal by clamping
selection direction or suppressing observations. The local transfer archive
`target/editor-handoff/gtk-code-pointer-regression.tar.gz` retains the raw failures,
stock-tag control, initial screenshots, CSV/INI state, instrumented traces and
source/binary hashes. Transfer it separately from Git. The later extent correction supersedes this failure verdict for its scoped
vertical code-wrap profile. Balanced-prose projection, rich-tool dragging,
drag-resize and other explicitly unverified cases remain open.

### GTK fast pointer motion completes and retires the native viewport

A 10 ms requested-motion replay found a timing gap left by the 50 ms witness
below. In the full build, the unwrapped forward selection reversed from source
25654 to 24818 across a window rebase. In the plain build, wrapped forward motion
reversed from 14241 to 12886. Instrumented native layout showed the same target
reported at paragraph y=16 before validation and y=384 afterward. Applying an
unvalidated viewport therefore left the next native hit test using the wrong
reading position. One same-size allocation pass did not finish that validation.

The host now finishes native text layout with a temporary GtkTextView snapshot
before restoring a held-pointer viewport. It releases that render node immediately
without producing a texture or presenting another frame. A second negative
control exposed an older deferred restore overriding newer backward motion even
after validation. Completed pointer checkpoints are now consumed, so later input
cannot be overwritten by that stale restore. Private IME transactions, pending
source edits, unmapped widgets and stale source revisions retain their guards;
ordinary non-pointer layout keeps its deferred path. See the explanation and
actual fragments in [the GTK host](../mechanisms/crates/hick-editor/gtk-host.md).

Both full Markdown/Yrs/rooms and plain optional-features-off builds passed
`--pointer-vertical-fast-only NEW_DIRECTORY` with terminal exit zero on owned
X11 displays using the Cairo renderer. Each compares stock and embedded native
controls in unwrapped rows, wrapped rows and a partial oversized wrapped line,
forward and backward. All 24 progress receipts report `anchorLost=false` and
`reversed=false`, with 7353 and 7354 native mark notifications across the full
and plain runs. Independent source/native scalar mapping, mounted source bytes,
CRLF, directed selection, actual Copy and Cut/Undo checks pass. The maintained
fast profile requests 400 forward and 600 backward steps at 10 ms, preserving the
four/six-second motion periods of the 50 ms profile. Receipts distinguish requested
cadence and sent steps from delivered native marks: this is not a guaranteed
100 Hz delivery or equal native scroll-speed claim.

The rebuilt full host also passed all three original 50 ms
`--pointer-vertical-only` cases with terminal exit zero and no anchor loss or
reversal. It passed focused `--horizontal-source-only` traversal,
Unicode/selection/history/wrap/RTL checks and `--composition-only` native signal
replay with exact CRLF commit, Undo and Redo. The latter is an in-process
composition safety witness, not new real-service IME evidence. Fixed allocation,
X11/Cairo and the tested default wrapping bound this evidence. Drag-resize,
Wayland/touch and balanced/code/rich-tool pointer behavior remain open.

The transferable local archive is
`target/editor-handoff/gtk-fast-pointer-viewport.tar.gz`. It retains final run
receipts, raw state/CSV/screenshots, diagnostic failures and layout traces, exact
pre-fix binaries/source, final source/binary hashes and a payload checksum manifest.
Its 460 payload checksums passed after extraction; the 18,639,383-byte archive
has SHA-256 `c380287fcf48211fd76d0ce87d17032e5a48ca4141eccfa264231857d4587d81`.
Transfer it separately from Git. Historical negative results are retained rather
than replaced by passing reruns. Snapshot-only intermediary binaries are diagnostic;
the archive does not claim an exact uninstrumented intermediary source pairing.

### GTK vertical dragging keeps its source direction across wrapped slice rebases

The next real X11 probe checked what the horizontal witness did not: vertical
selection through normal rows, wrapped rows and one wrapped source line longer
than the mounted budget. The first two retained their anchor and direction. The
partial-line probe retained anchor zero but briefly moved the caret to 47610,
then back to 24882 during continued downward motion. Backward motion also had
opposite-direction jumps. Source bytes were unchanged; the error was the
selection endpoint observed while the replacement window was already mounted
but GTK still had the previous slice's pixel adjustment.

The host now applies the new bounded source reading viewport immediately during
a held pointer gesture, before another native hit test can use those old pixel
coordinates. The existing deferred pass still refines layout afterward. Both
passes share `apply_viewport`, which preserves the nesting of the installation
guard. No pointer event is discarded or synthesized, and this does not shape the
whole source document. Unmapped widgets retain their existing deferred setup.

The maintained `--pointer-vertical-only NEW_DIRECTORY` profile passed with
terminal status zero in full Markdown/Yrs/room and plain optional-features-off
builds. It compares stock and embedded GtkTextView for all three fixtures and
both directions. Source windows advance and return to the head; original anchors,
clipped native highlights, byte-exact source and independent scalar/UTF-16 mapping
remain correct. Every native mark notification exposing a valid source selection
checks direction, in addition to timed CSV samples. INI results distinguish native
mark counts from total checks; all accepted cases report `anchorLost=false` and
`reversed=false`. Unique row/token labels independently identify each mounted
text slice. The fixture oracle rejects surrogate-interior and half-CRLF endpoints.

Real Ctrl+C checks the entire selected range: stock uses LF and Hickory retains
authored CRLF. On Hickory, real Ctrl+X/Ctrl+Z with native ownership boundaries
restores exact bytes and directed selection after returning to the head. The accepted embedded
slice-head maxima are 35078 (unwrapped rows), 12126 (wrapped rows), and 22935
(partial line), returning to zero in each backward gesture. In the full run,
forward endpoints are respectively 43210, 21689 and 34842; stock's partial-line
endpoint is 13550 under the same timed motion. This is not equal-speed or exact
pixel acceptance: event coalescing and full-paragraph layout cost differ. Motion
is repeated at 50 ms intervals, with fixed allocation; faster pointer input or
resize during a drag is not established here.

The focused `--pointer-wrapped-line-only NEW_DIRECTORY` profile, linked against
the GTK implementation from `adce54a8e`, exits one at the new direction assertion.
Its retained result is `anchorLost=false`, `reversed=true`, with 241 native mark
notifications and 345 total checks. The same final verifier passes against the
fixed library. Initial exploratory probes, which only logged anchor/highlight
checks, are not promoted into passing direction receipts. A path collision in
one baseline launcher attempt stopped before any native process; the corrected
fresh output directory holds the executed negative control.

Existing rounded horizontal-pointer/PRIMARY-pan, horizontal-source/history/RTL,
and paragraph-folding/reading/resize/replica safety profiles also passed. The
shared large-pointer oracle now builds expected authored/native indices once;
the small pointer scene retains its separate independent walk. No broad
regression or post-commit status monitoring was performed.

Raw CSVs, native PNGs, per-gesture INI results and terminal launch receipts are in
`target/editor-linux/gtk-pointer-vertical-final-full`,
`gtk-pointer-vertical-final-plain`, and `gtk-pointer-vertical-before-final-captures`.
Earlier failing/successful prototypes, fixture reconstruction, source/binary hashes
and safety receipts are packaged in
`target/editor-handoff/gtk-vertical-pointer-direction.tar.gz`; transfer that local
ignored archive separately from Git. This is native X11 mouse/GTK-wrap coverage,
not balanced/code-wrap/rich-tool dragging, touch, Wayland, screen-reader, giant-file
latency or native Apple/Windows acceptance. Those limits remain in the Mac goal.
The maintainer can monitor later checks with `just checks-status`.

### GTK preserves PRIMARY while panning a selected window; rendering phase is explicit

Following the oversized-row pixel difference found another selection defect.
After the real pointer-selected Cut/Undo sequence, panning from the restored
source head to UTF-16 1000 sometimes changed the directed source range. Both
pre-fix full and plain binaries reproduced the failure with actual Ctrl+C,
Ctrl+X and Ctrl+Z input. An earlier immediate-action-call failure was not enough
to attribute it to Hickory because stock's same-turn PRIMARY race was already
known; the real-key failures established that a separate viewport problem remained.

A disjoint native text replacement can delete the selected GtkTextBuffer range,
release its PRIMARY provider, then receive a delayed ownership notification that
collapses the newly installed highlight. The host now passes the new clipped
non-empty range (including whole-document selection) to its native installer.
When an unchanged selected island cannot be retained, insert the next bounded
window before the old text, select the new range, then delete the old tail. The
selection stays non-empty and GTK retains its provider. The ordinary island
fast path remains, native edit callbacks stay guarded, and temporary text is
bounded by two mounted windows rather than the source document. A wholly
off-screen range with an empty native highlight still uses the ordinary path;
this is not whole-source PRIMARY transfer acceptance.

The maintained pointer-window profile now uses real clipboard/history keys,
finishes native event delivery between Cut and Undo, and drains ownership events
after the final pan. It requires unchanged directed selection and exact authored
bytes, with the requested source glyph 1000 first visible. The full native-default
run and full/plain rounded-context runs all exited zero after the fix. Existing
full horizontal-source and PRIMARY event-boundary safety profiles, the plain
optional-capability/input/history/Copy profile, and the replica/selected-island
profile also passed. These are focused native checks, not broad regressions.

The rendering comparison now has a fixed source origin, independent of drag
speed. Actual LTR/RTL native Pango flags are retained in INI files. With the
host's default fractional advances both flags are false, both views show source
UTF-16 1000 at integer glyph inset zero, but 3,186 common-region RGB pixels differ
at x8–545/y2–13. No selection or source drift accompanies that glyph-pixel phase.
With both native contexts explicitly rounding advances, both flags are true and
all RGBA bytes match in the 546×202 common region, in full and plain builds.
Stock's complete text viewport remains 546×216 because it lacks Hickory's dedicated
source-position scrollbar. The extra native caret coordinates are clipped local
marks, not a claim that off-screen whole-source caret geometry matches stock.

`--pointer-window-rounded-only NEW_DIRECTORY` is a verifier configuration, not a
new application font policy. Both profiles invalidate layout with the same
zero-rise tag, without changing text or font. The application continues to use
native defaults and bounded paragraphs for large-row responsiveness; fractional
phase after dropping a shaped prefix remains an explicit rendering difference.
The rounded experiment establishes parity only for this fixture/configuration,
not arbitrary fonts, tags, bidi contexts, HiDPI, touch, Wayland, or full-widget
scrollbar rendering. Default fractional oversized-row exact pixel parity remains
unproven. Apple/Windows and whole-source accessibility requirements remain open.

Accepted captures, CSVs, INI flags/geometry and terminal receipts are under
`target/editor-linux/gtk-pointer-render-synchronized-{default,rounded,plain-rounded}`;
the matching horizontal, PRIMARY, plain and replica safety runs use that prefix.
Pre-fix real-key failures are in `gtk-pointer-render-native-keys-rounded` and
`gtk-pointer-render-native-keys-plain-rounded`; their binaries and implementation
source were preserved before rebuilding. Earlier geometry/rounding and action-call
trials are retained as diagnostic evidence, not final acceptance. Sources,
binary hashes, the private driver and captures are packaged in
`target/editor-handoff/gtk-primary-pan-rendering.tar.gz`, transferred separately
from Git. The Mac goal carries these results and limits; the maintainer can use
`just checks-status` for post-commit checks.

### GTK held pointer selection retains its anchor across source windows

A real repeated-motion X11 probe found a source-selection defect beyond the
small pointer fixture. In a 55,017-byte oversized Unicode row, rebasing the
bounded GtkTextBuffer moved GTK's internal drag marks. Later mark notifications
cleared Hickory's parked range, changing the original source anchor from zero
to 1005 while the button remained down. The source bytes themselves did not
change. The initial `gtk-drag-window-motions` receipt records that failure.

The GTK host now tracks the primary button gesture. When a rebase parks its
anchor outside the native slice, later native marks update the source caret
while preserving that anchor and clipping the native selection bound to the
slice edge. Release, focus loss or a broken grab ends this handling; the final
parked range remains authoritative for Copy/Cut. A new primary click still
starts a new native selection. No other frontend implementation changed.

The maintained `--pointer-window-only NEW_DIRECTORY` profile passed with
terminal status zero in both full Markdown/Yrs/room and plain features-off
builds. Actual external X11 input drives stock and embedded GtkTextView forward,
then a fresh backward drag. The embedded slice head moves from 0 through 810
and back to 0 while each gesture retains its original source anchor. In both
accepted runs the forward range ends at source UTF-16 0–1187; the backward range
is directed anchor 1186 to caret 0. Native marks match the clipped full source
range throughout the sampled drag. Copy agrees with an independently built
UTF-16-to-authored-byte index; Cut deletes that complete backward range, and
Undo restores exact source bytes and the full directed selection. The fixture
includes an emoji, combining mark and untouched authored CRLF.

Linking the same new verifier against the GTK implementation from `6317b723c`
produced terminal status one at `Held pointer drag lost its source anchor across
a rebase`. The accepted full/plain binaries pass that unchanged assertion.
The existing seven-state pointer/hover profile passed in both builds, and full
horizontal-source and PRIMARY event-boundary safety profiles also passed.
The PRIMARY check still records the native stock same-turn ownership behavior;
it is not silently reclassified as a Hickory regression.

Capture scope is explicit. Stock has a 546×216 text viewport here; Hickory's
source-position scrollbar leaves 546×202. Backward native pixels match exactly
in their common region, while the forward common region differs in glyph pixels
(the retained full run has 3,122 differing pixels, bounds x0–546/y2–13). Both
forward screenshots were inspected; this is not exact oversized-row rendering
parity or an equal-scroll-speed benchmark. The verifier checks each directed
range independently. It does not establish vertical/wrapped cross-slice dragging,
rich tools, touch, Wayland, giant-file input latency or whole-source accessibility.

Driver setup failures are retained separately: a stationary pointer did not
cross a slice, negative coordinates first needed xdotool's option terminator,
and a window at the physical display edge prevented left-outside motion. The
accepted driver insets its owned window and uses bounded repeated native motion.
A later failed run passed source/Cut/Undo assertions but captured before GTK's
Undo frame was ready; the accepted test settles that frame before capturing.
None of these attempts is counted as a passing final run.

Raw CSV/source boundaries, native PNGs, commands and terminal launch receipts
are in `target/editor-linux/gtk-pointer-window-fixed-full`,
`gtk-pointer-window-fixed-plain` and `gtk-pointer-window-before-regression`.
Source/native hashes, the original probe and the focused safety captures are
packaged in `target/editor-handoff/gtk-pointer-window-anchor.tar.gz`; transfer
that ignored archive separately from Git. `SHARED_EDITOR_MAC_GOAL.md` retains
these limits and pending host checks. Broad/post-commit monitoring remains with
the maintainer via `just checks-status`.

### GTK independent double-click word selection now passes

This follow-up resolves the isolated word-selection gap reported below. Keep
separate gestures separate: after moving to the word on the second source line,
allow the preceding click sequence to expire using GTK's configured 400 ms
interval plus 20 ms. Process GTK events throughout that wait and throughout the
external two-click sequence. The strict word-range, source-byte, directed-source
mapping and exact viewport-pixel assertions remain unchanged. Settings outside
1–2000 ms refuse this focused witness rather than extending its wait indefinitely.

`--pointer-word-only NEW_DIRECTORY` then passed with terminal status zero in
both the full Markdown/Yrs/room build and the rebuilt plain features-off build.
Each compares all six previous scenes plus the independent double click. Stock
and Hickory select native scalar anchor 479 to caret 473, which independently
maps to authored UTF-16 anchor 481 to caret 475 after an emoji and CRLF. All seven
stock/embedded RGBA viewport comparisons match in each build. The word PNG shows
only `second` selected. Exact authored source remains unchanged throughout.

Temporary instrumentation of the existing native GtkGestureClick observed
`n_press=1` for each closely sequenced press before this boundary, then
`n_press=2` with the timeout boundary. Both presses used the same native pointer
device; their 150 ms spacing was already within the configured interval. The
native stop stack occurs while processing the next press. This establishes
sensitivity to the preceding gesture's lifetime; it does not establish a general
GTK defect, a PRIMARY ownership cause or behavior on another backend. Temporary
instrumentation is retained only in the diagnostic snapshot, not the verifier.
The first plain invocation preceded regeneration and used the old object; its
failure is excluded. The rebuilt plain binary is hashed with its passing run.

Accepted captures and raw INI/terminal receipts are under
`target/editor-linux/gtk-pointer-word-separated-full` and
`gtk-pointer-word-separated-plain-current`. Traces retain the earlier same-device
failure in `gtk-pointer-device-trace` / `gtk-pointer-distance-trace` and the
successful native click-count observation in `gtk-pointer-separated-trace`.
Source/binary hashes, the diagnostic builder, private launcher and captures are
in `target/editor-handoff/gtk-pointer-word-separated.tar.gz`, which must be
transferred separately from Git. No product implementation changed. Native-wrap
X11 scope, rich/touch/Wayland exclusions, remaining Apple/Windows work and
maintainer-owned `just checks-status` monitoring still apply.

### Initial GTK pointer/hover evidence and stock word failure

A new focused `--pointer-only NEW_DIRECTORY` verifier uses external xdotool
motion/button input on an owned Xvfb/X11 display. It compares stock GtkTextView
with the actual embedded Rust editor at the same allocation. Both the full
Markdown/Yrs/room build and the plain optional-features-off build passed six
states: hover, click, forward/backward selection, drag across a visual wrap and
Shift-click. Native text, directed scalar selection, caret/viewport geometry,
I-beam cursor identity and viewport RGBA pixels matched exactly. Independently
walking the original UTF-8 verifies authored UTF-16 endpoints across emoji and
CRLF; source bytes remain unchanged. Each view received actual surface-backed
motion and at least nine button presses. PNGs capture the native text viewport;
the OS cursor is checked separately by its surface cursor name.

The refactored stock-container helper also passed the existing
`--native-parity-only NEW_DIRECTORY` nine-state text-action/pixel check. Only
verifier scaffolding changed; no editor product behavior changed. Build and
execution completed with terminal status zero for those three focused runs.

Double-click word selection remains unverified. The separate strict
`--pointer-word-only NEW_DIRECTORY` profile exits one in the stock control before
mounting Hickory. Native event timestamps show presses inside the configured
400 ms interval; diagnostic observation of the existing GtkGestureClick showed
separate `n_press=1` signals even for the two presses at the same coordinates.
Both synchronous and asynchronous dispatch and a held dispatcher connection
failed the stock baseline. The strict expected word range remains in the
verifier. This is not a passing word-selection check or evidence of a Hickory
word-selection defect; the exact native reset cause remains unresolved.
An initial asynchronous trial also timed out because `mousemove --sync` waits
when the pointer already occupies its target. The accepted driver uses ordinary
motion followed by native-loop settling and bounded asynchronous child reaping.

Raw INI states, PNGs and terminal launch receipts are in
`target/editor-linux/gtk-pointer-six`, `gtk-pointer-six-plain`,
`gtk-pointer-action-safety` and `gtk-pointer-word-final`. Earlier failed trials
retain timing/gesture diagnostics in `gtk-pointer-timing`, `gtk-pointer-stopped`
and `gtk-pointer-held-client`. A private-launcher snapshot, binary/source hashes
and these captures are packaged in
`target/editor-handoff/gtk-pointer-hover.tar.gz`; transfer that local ignored
archive separately from Git. This record covers native-wrap X11 behavior, not
Wayland, touch, rich-preview pointer tools or giant-window selection. The Mac
handoff retains those limits and the pending Apple/Windows checks. Broad and
post-commit monitoring remains with the maintainer via `just checks-status`.

### Independent Firefox stock baseline without an automation connection

A separate stock-only experiment removed the Playwright connection entirely.
Node's built-in HTTP server served a literal textarea, an observer and private
snapshot endpoints. Firefox launched with a new profile and no automation
protocol flag. An owned Xvfb/Openbox/D-Bus/IBus environment supplied native
activation and actual pointer/key input. No React component or Rust/Wasm buffer
was mounted, and the observer did not synthesize composition events.

The cached Firefox 155.0 build still received ordinary trusted key/input events
instead of preedit. Its DOM reported focus, a private IBus input context existed,
and its native IME log again rejected calls with `mLastFocusedWindow=0x0`.
This reproduces native focus rejection without an active browser automation
connection. It rules out that connection as the sole explanation; it does not
rule out the distributed build or the host windowing/input stack.

A matched unmodified Firefox 155.0 archive was downloaded from
[Mozilla's release archive](https://archive.mozilla.org/pub/firefox/releases/155.0/linux-x86_64/en-US/).
Its 86,978,904 bytes matched the exact entry in Mozilla's
[SHA-512 manifest](https://archive.mozilla.org/pub/firefox/releases/155.0/SHA512SUMS)
before extraction or execution. With the same stock HTTP fixture and private
window manager, that build loaded the page but did not admit document focus.
The retained capture shows a logo-only Firefox surface covering it. Waiting
15 seconds and one native Escape dismissal attempt did not produce focused
page admission. The final observer state reported focus false and zero input
events. Therefore this comparison did not reach IME and cannot establish an
unmodified-Firefox IME failure or resolve build-versus-host causality.

The initial full-fixture attempt could not import Vite because the shared
frontend dependency directories were empty at inspection. The stock-only
experiment deliberately needs no frontend packages. It is not a replacement
for verification of the actual Hickory component. No editor code changed and
none of these failed native baselines is counted as passing service evidence.
Existing Chromium/WebKit results remain scoped to their recorded builds.

Commands, exact HTTP/observer and private-launcher snapshots, source/selection
receipts, native focus logs and full private-display PNGs are retained under
`target/editor-browser/ibus-service-firefox-standalone-http` and
`ibus-service-firefox-official155-dismiss`. The downloaded package's provenance
is in `mozilla-firefox-155-sdk`; the binary itself is not in the small handoff
archive at `target/editor-handoff/firefox-independent-focus.tar.gz`.
Firefox native IME, native Apple/Windows checks and the full shared-editor goal
remain open. A valid native focus/preedit baseline on an appropriate host is
required before attributing this failure to Hickory. Broad/post-commit monitoring
remains with the maintainer through `just checks-status`.

### React holds WebKit's pre-composition deletion private

The same private IBus investigation was extended to WebKit GTK 26.6. Its actual
trusted events arrive in a different order: `beforeinput`/`input` with
`inputType=deleteByComposition` and `isComposing=true` remove the selected text
before `compositionstart` is dispatched. The old handler published that deletion
into CRLF source before the draft began. This was reproduced in the plain Rust
control while the native preedit still contained `u20ac`, not inferred solely
from final cancellation behavior.

A composing beforeinput now starts the private composition before any native
mutation. The later compositionstart is idempotent, retaining the original source
selection and local replacement range rather than overwriting them with the
already-deleted native range. Native composing input bypasses ordinary edits,
history and window reveal; cancellation uses the previous retained-source fix.
A nonempty result still commits one guarded source transaction.

Sixteen real-service comparisons completed on the final source: cancel and
commit for stock, plain Rust, prose wrap and code wrap in both Chromium
153.0.8010.12 and WebKit GTK 26.6. Every Rust mode held source private through
preedit, restored exact CRLF and 4–8 forward selection on cancel, and passed
one Undo/Redo around the committed bee with the same textarea. WebKit's draft,
cancel and Redo images were inspected. Chromium compositionend remains
`isTrusted=false`; WebKit reports it true. Both have trusted preedit/input and
new private service contexts; the event flag difference is retained.

Stock WebKit committed the bee but did not recover its source through the tested
real Ctrl+Z/Ctrl+Shift+Z history shortcuts, matching its earlier system-clipboard
reference anomaly. Its explicit `undoRestoredSource` and `redoRestoredCommit`
flags are both false. These reference outcomes are recorded, not required of
Hickory or counted as successful stock recovery. All Rust history flags are
true. The reused environment driver's generic success summary is not evidence
that the stock history flags passed; those per-case observations are authoritative.

The maintained three-engine prose replay now sends a composing deletion before
compositionstart and checks source immediately, before sending the delayed start.
Chromium, Firefox and WebKit passed private source, backward selection restoration,
unchanged redo branch and the existing whitespace commit/prose checks.

Firefox's stock native baseline did not produce preedit for either Simple hex
entry or an Anthy attempt; its characters arrived as ordinary input. Native
`IMEHandler` logs show IBus selected but `mLastFocusedWindow=0x0` and rejected
SetInputContext/OnKeyEvent calls even while DOM focus and the private input
context existed. An extracted Openbox on the owned X server, native window
activation and a real pointer click did not repair that admission. No system
packages or user desktop settings were changed. These are failed host-baseline
checks, not evidence of broken Hickory Firefox composition or a passing service
IME flow. Firefox's real native IME remains open; DOM focus/context registration
alone are insufficient admission evidence on this host.

Accepted runs are in `target/editor-browser/ibus-service-chromium-order-fixed`
and `ibus-service-webkit-order-fixed`. Failed WebKit source privacy is retained
in `ibus-service-webkit-ready`; Firefox diagnostics retain the `ibus-service-firefox-*`
receipts/logs. A transfer archive at
`target/editor-handoff/browser-ime-order-fixed.tar.gz` contains tested source,
script snapshots, source/Wasm/native hashes and the successful/failed scope.
Wayland, live-peer browser composition, actual Japanese conversion in a browser
and native Apple/Windows acceptance remain open. Broad/post-commit monitoring
stays with the maintainer through `just checks-status`.

### React cancellation through a real Chromium IBus context

An independent investigation reused the maintained Qt/GTK private IBus setup
with a new private Xvfb display and private D-Bus session. Each headed Chromium
case had to publish its own X11 window, retain document focus and register a new
current IBus input context before any input. The Simple engine was
`xkb:us::eng`. Actual X11 Ctrl+Shift+U/hex keys produced trusted composition
start/update and input events. Euro preedit (`20ac`) tested cancellation; bee
preedit (`1f41d`) tested commit over the selected `café` range.

Initial harness failures exposed asynchronous window-title publication and an
incorrect requirement that compositionend be trusted. On this actual native
path Chromium 153.0.8010.12 reports both cancellation and commit compositionend
with `isTrusted=false`, despite trusted preedit/input and actual key delivery.
The probe does not synthesize composition events. Final admission therefore
requires the private context and trusted preedit while retaining the end flag
as observed rather than calling it trusted.

Stock cancellation removes the selected text from its LF textarea. The initial
Rust-backed case likewise deleted `café` from authored CRLF source on cancel:
its composition-end handler diffed the canceled native deletion into the rope.
This was a product failure, distinct from the harness corrections. An empty
composition result now reinstalls the retained source selection without a
source transaction or history change. Nonempty commits still use the original
range and guarded source path. This intentionally preserves source on cancel
even when stock discards its provisional selection.

The final real-service replay passed eight scenarios: cancel and commit for
stock textarea, plain Hickory, prose wrap and code wrap. All three Hickory modes
kept exact source private during preedit, restored exact original CRLF and the
4–8 forward selection on cancellation, committed only the bee on Return, and
restored exact source through one Undo and one Redo. Every observed state kept
the same native textarea. Stock also recovered its source with one Undo/Redo,
but its Undo selection was 4–10, unlike Hickory's restored 4–8 range. These are
scoped source/selection results, not blanket pixel parity or Japanese conversion.

The maintained `HICKORY_RUST_PROSE_EDIT_ONLY=1` replay now models the native
selected-text deletion before cancellation over a folded paragraph. Chromium,
Firefox and WebKit passed unchanged CRLF source, restored backward selection
and preservation of the preceding redo branch. Existing nonempty/whitespace
composition commit, Undo and prose editing checks also passed. Chromium uses
its native CDP composition path for the existing commit subcase; the new cancel
subcase and Firefox/WebKit composition cases are explicit event replays. Real
IBus runtime evidence in this investigation is Chromium only.

Final cases, raw DOM events, input contexts, source/selection states and native
PNGs are retained in `target/editor-browser/ibus-cancel-final`. Plain Rust
cancellation and commit/Redo captures were inspected. The failing product case
is retained in `ibus-native-cancel-baseline`. The driver awaits browser/server
closure and stops its owned daemon/display; the overall final process exited
zero. Its normal shutdown X11 warnings remain in the log. Investigation scripts
are exact machine-specific snapshots, not a newly installed service verifier.
A checksummed transfer archive at
`target/editor-handoff/browser-ibus-cancel-fixed.tar.gz` includes those scripts,
focused logs and tested source/Wasm/daemon hashes. Firefox/WebKit service IME,
Wayland, browser composition with live peers and remaining native Apple/Windows
acceptance stay open. Broad/post-commit monitoring remains with the maintainer
through `just checks-status`.

### GTK input and main-loop progress while large rich ranges remain pending

The existing staged-opening fixture already loads 128 copies of the actual
Blazor README between an opening table and a distant equation. It now accepts
`--opening-markdown-only FILE NEW_DIRECTORY` and retains source/input and exact
table screenshots with an `opening.ini` receipt. Its implementation has its own
explained construction, `editor-gtk-rich-opening-replay`, reusing the existing
native/source helpers. No editor adapter implementation or public API changed.

Two focused runs on GTK 4.22.4/X11 exited zero for 30,477,533 bytes, including the
inserted heading. The initial table is read-only while exact ranges are pending.
Direct native-buffer input adds `New `; the stale preview retires synchronously,
and the same native editor reaches a GTK after-paint with the new text. Source
expectation assembly, full-source checks and PNG writes occur outside that input
clock. This is buffer dispatch, not physical keyboard/IME or hardware latency.

| Observation | Dispatch ms | Edit-to-paint ms | Exact-upgrade wait ms | Heartbeat samples | Maximum heartbeat gap ms |
|---|---:|---:|---:|---:|---:|
| Framed first run | 0.031 | 10.31 | 228.17 | 31 | 63.05 |
| Fresh run with process memory | 0.033 | 16.80 | 237.37 | 32 | 63.73 |

A five-millisecond GTK timeout records main-loop gaps only during the exact
upgrade wait. The same popover upgrades to editable cells; directed source
selection, native caret, source reading row and native editor identity remain
unchanged. Editing its cell, Undo and reaching the distant equation still check
exact source. The equation renderer is a native label here; actual MathJax loading
has separate scoped evidence. Opening/read-only previews arrived at 106/105 ms
from requesting rich capability, and exact current ranges at 432/441 ms. Those
clocks exclude initial file reading, source assembly and mounting; they are not
whole-file Open times or isolated parser-worker durations.

The fresh run's whole GTK child peak RSS was 499,012 KiB (487.32 MiB), measured
with Linux child resource usage in a fresh runner. It includes source assembly,
workers, GTK and verifier checks, so it is not comparable as isolated parser
memory to the different plain benchmark harness. The heartbeat includes GTK
render/upgrade callbacks and shared-host scheduling; the 63 ms gaps remain visible
rather than being called smooth 60 Hz delivery. These are two observations, not
latency guarantees or complete rich-load/input coverage.

The first capture attempt requested a newly created grid before its native
render subtree existed and failed. The final exact-grid capture waits for native
layout after stopping heartbeat measurement. Both retained final PNGs were
inspected. The original command without an output directory also passed, as did
`--rich-only`; the rebuilt Markdown/Yrs-free GTK profile passed `--plain-only`.
The source hash was independently reconstructed from the current README recipe.

Raw receipts, PNGs and source/native hashes remain in
`target/editor-linux/gtk-rich-pending-framed` and `gtk-rich-pending-accepted`.
The checksummed transfer archive is
`target/editor-handoff/gtk-rich-pending-020d0ea0f.tar.gz`. Native Apple/Windows,
real-key/IME interference during this large parse, accessibility and the wider
performance goal remain open. Broad/post-commit monitoring remains with the
maintainer through `just checks-status`.

### GTK edge Redo minimally reveals a previously visible caret

A real-key investigation on private X11/D-Bus moved to the first row's right
edge, typed `z`, then issued Ctrl+Z and Ctrl+Shift+Z once per profile. Source
restored exactly in stock GtkTextView and Hickory, but the committed reading-mark
restoration left the redone caret clipped. The snapshot client now retains
GTK's strong caret and visible rectangles in buffer pixels, plus the native
horizontal adjustment. AT-SPI character extents at a newline describe the next
row rather than this insertion caret; the initial screen-coordinate request was
also refused by stock GTK. Those queries are not used to assert caret visibility.

Initial captures also showed a typing clip, which proved transient while the
embedded scroller animated. A settled comparison using the committed product
fragments and the new observation-only fixture confirmed a separate persistent
Redo failure: after 500 ms the caret was at x=739 while the viewport spanned
[426,732). Original typing had settled to [434,740), with a visible caret.
Stock retained a visible caret in all three states. The comparison's failed
assertion and source/capture records remain locally; its binary was subsequently
rebuilt rather than retained as a separate baseline executable.

Checkpoints now preserve whether the edit began at a visible native caret.
The after-edit checkpoint inherits that intent even if GTK has not completed
its automatic scroll. Restoring its saved reading mark then asks GTK to minimally
reveal the caret only when that intent applies and the selection is not parked
off-window. This preserves context at the left/panned positions while admitting
the small edge scroll needed by Redo. Original typing retains GTK's own behavior;
a trial explicit reveal after original typing was removed after the animation
comparison showed it was unnecessary. Source/write authority is unchanged.

The final external replay exited zero. Each actual key sequence is sent once;
only geometry/source snapshots are polled, under a two-second deadline, while
native scrolling settles. Hickory required two observations after typing/Redo
and one after Undo; stock required one for each. The final redone caret x=739
lies inside [434,740), and its screenshot was inspected. Stock uses a directly
mounted view while Hickory includes its scroller, so this asserts visibility in
each widget's own viewport rather than equal viewport widths or whole-image parity.

The maintained `--accessibility-only` now adds an edge case to its existing zero
and 80-pixel reading origins. It requires a visible caret through edit and
Undo/Redo/Undo, with exact CRLF source. Full and optional-feature-free plain GTK
builds passed. Focused full-profile native parity (nine text/selection/caret/pixel
states), oversized horizontal traversal, composition and folded-paragraph
reading/selection checks also passed. These retain existing off-window selection
behavior rather than revealing a clamped native endpoint. A focused painted
15,000,000-byte Unicode benchmark also passed 20 exact tail edit/Undo, seek,
source-adjustment scroll and resize samples. Typing p95 was 18.23 ms through
paint/capture and process peak RSS 263.47 MiB on this shared host. It runs with
wrapping off and no rich work; it does not isolate this change's cost.

Accepted external states, notifications, geometry polls and PNGs are in
`target/editor-linux/gtk-keyboard-edge-final`; focused captures use the
`gtk-edge-final-*` directories. A checksummed transfer archive at
`target/editor-handoff/gtk-edge-caret-fixed.tar.gz` includes final source/native
hashes, the exact investigation scripts and the failed settled comparison log.
This does not establish real-service IME, whole-source accessibility, Orca,
Wayland or Apple/Windows acceptance. Broad/post-commit status monitoring remains
with the maintainer through `just checks-status`.

### GTK large-file measurements after source reading checkpoints

The history fix adds native glyph geometry to stable checkpoints, so the focused
painted benchmark was repeated on its actual rebuilt full GTK binary at revision
`b16ba7226`. The scaled input was verified byte-for-byte as 128 copies of the
current Blazor README. Four independent processes exited zero; each checked
20 tail insertions with exact source Undo, alternating head/tail seek, genuine
nonzero-to-zero source adjustment scrolling, 20 changed native allocations and
a native text bound of 32,768 scalars. Input uses `insert-at-cursor`, not physical
keyboard delivery. Wrapping is off and rich metadata/rendering is not requested.

| Input bytes | Open ms | Seek p95 ms | Type p95 ms | Scroll p95 ms | Resize p95 ms | Peak RSS MiB |
|---|---:|---:|---:|---:|---:|---:|
| Blazor, 238,105 | 168.78 | 20.80 | 19.82 | 19.19 | 44.01 | 245.61 |
| Blazor ×128, 30,477,440 | 191.14 | 17.50 | 19.51 | 19.57 | 33.63 | 336.47 |
| 1M rows, 16,000,000 | 214.99 | 19.34 | 19.45 | 18.66 | 32.39 | 268.51 |
| Unicode row, 15,000,000 | 199.67 | 17.84 | 19.35 | 18.73 | 35.95 | 263.04 |

Clocks end after GTK's next after-paint and offscreen viewport capture; file read
has its own clock and is excluded from Open above. Open has one observation,
while operation p95 uses 20 samples. Process peak RSS includes the whole parent
process. Final mounted native scalar counts were 8712, 8712, 2112 and 465; the
per-sample native bound was asserted, not inferred from only those final counts.
The final oversized Unicode viewport was inspected. Shared-host load and caches
are uncontrolled, so these observations do not isolate checkpoint overhead or
establish a hardware presentation/60 Hz guarantee. They cover neither rich-work
interference nor fresh real-wheel delivery; those earlier scoped receipts remain
separate.

Commands, terminal statuses, input/native hashes, raw timing samples and viewport
PNGs are retained in `target/editor-linux/gtk-history-reading-workloads`.
A checksummed transfer archive is at
`target/editor-handoff/gtk-history-reading-workloads-b16ba7226.tar.gz`.
No editor implementation change was needed for this recheck. The remaining
native-host goal and accessibility limitations remain open. Broad/post-commit
status monitoring stays with the maintainer through `just checks-status`.

### GTK history restores its source reading mark

The external notification probe's Undo capture exposed a real viewport bug:
source and caret restored correctly, but the native left reading edge moved
from UTF-16 zero to seven. History checkpoints previously retained only source
and selection, so restoration revealed the caret at the viewport origin.
They now also retain a stable mapped reading glyph in source coordinates and
its pixel inset. Restoring the checkpoint reuses the bounded source projection
with that reading mark and independently restores the saved directed selection.
Pending reveals retain their existing caret fallback; whole-document selection
keeps its source-row restoration. Source revision/write checks are unchanged.

The maintained `--accessibility-only NEW_DIRECTORY` replay now covers editing
at accessible carets with horizontal origins zero and 80 pixels. For each origin,
Undo, Redo and Undo retain the horizontal adjustment within half a pixel and
restore exact CRLF source. Both the full GTK profile and the plain FFI-only
profile passed these assertions, along with the existing four stock accessible
text/selection states. The plain profile also passed `--plain-only`; Markdown,
Yrs and room support remain disabled in its CMake configuration.

The independent AT-SPI/X11 key replay passed again with an explicit assertion
that both final reading offsets remain zero. Its exact Text changed event
assertions and profile-specific history outcomes still pass: stock coalesces
`α🐝z`, while Hickory undoes only `z`. The fixed Hickory Undo screenshot was
inspected and shows the prefix again. This supersedes only the viewport failure
recorded below; it does not assert identical stock history grouping, complete
caret notification, Orca usability or whole-source accessibility.

Focused safety replays on the rebuilt full profile also passed
`--horizontal-source-only`, `--composition-only`, `--wrap-only` and
`--paragraph-only`. These cover oversized Unicode traversal/history, synthetic
native composition with exact Undo/Redo, bounded wrapping, and folded-paragraph
reading/selection preservation including the replica variant. Real-service IME
and room transport were not rerun for this checkpoint change.

Logs and source/native hashes are retained with
`target/editor-linux/gtk-external-atspi-reading-fixed` and the
`gtk-history-reading-*` capture directories. The plain and full new viewport
captures are in their respective accessibility directories. The transfer archive
`target/editor-handoff/gtk-history-reading-fixed.tar.gz` includes the external
probe, observed source/events/screenshots and focused replay logs. Broader
regressions and all post-commit status monitoring remain with the maintainer
through `just checks-status`. Apple/Windows evidence remains pending.

### GTK external AT-SPI notifications across Unicode input and Undo

An independent listener on a private X11 display and private D-Bus session
extended the preceding external accessibility probe. It registered Text changed,
selection changed and caret moved events, matched the launched process PID and
retained the unnormalized event stream. The accepted run reused the existing
`--ime-client` fixture for independent Rust/native snapshots and painted captures;
no application or adapter implementation changed.

For both stock and embedded GTK, the observed text events were deletion of
`café` at scalar four/count four, insertion of `α🐝` at four/count two, then
insertion of `z` at six/count one through a real X11 key. The fixture recorded
the server-backed key event. A real Ctrl+Z then exposed a history difference:
stock GTK coalesced the accessible insertion with the following key and deleted
`α🐝z` at four/count three, while Hickory deleted only `z` at six/count one.
Explicit profile-specific assertions retain both results. Hickory's source
remained exactly CRLF, and its independent caret was UTF-16 seven after Undo,
matching accessible scalar six. Replaying each complete Text changed sequence
from the original accessible text exactly reconstructed its final text.
Selection/caret notifications reached the external client during range setup.
This does not assert a caret notification for every edit; those are not present
in the captured sequence even though querying the final caret succeeds.

The first key/Undo trial failed an incorrect stock history expectation. A
diagnostic replay identified the grouping difference; the final replay then
required the specific source and text-event outcomes above and exited zero.
This passes scoped notification/source assertions, not complete native parity.
The launcher retained its AT-SPI cache warnings and both processes were confirmed
gone. Revision `1b7e67871`, commands, source/binary hashes, exact investigation
scripts, six state/PNG pairs per profile and raw notifications are retained in
`target/editor-linux/gtk-external-atspi-events-accepted`. The transfer archive
`target/editor-handoff/gtk-atspi-events-1b7e67871.tar.gz` was extracted and all 36
payload files checked against its manifest. These scripts are machine-specific
investigation snapshots rather than an installed maintained verifier.

Inspecting both final Undo captures exposed a separate unresolved reading-position
failure: stock retained visible native UTF-16 offset zero; Hickory moved from
zero to seven, clipping the prefix at its left edge despite a correct source and
caret. `show_checkpoint` currently restores through `show(line, caret, anchor)`,
whose reveal aligns its mark at the viewport origin. This is a concrete Linux
follow-up, not an accepted intentional difference. The notification success does
not close it, broader caret-event completeness, whole-source accessibility,
read-only/rich interactions, Orca usability or Wayland. Broad/post-commit status
monitoring remains with the maintainer through `just checks-status`.

### GTK text operations through an independent AT-SPI client

A separate Python GI/AT-SPI process reached stock GtkTextView and Hickory's
native text widget on a new private Xvfb display and private D-Bus session.
The probe reused `hick_editor_gtk_verify --ime-client stock|rust NEW_DIRECTORY`
for independent source snapshots and painted native captures. It identified the
accessible text node by the launched process PID, rather than accepting another
application's text object. No in-process GtkAccessibleText call supplied the
client's text, selection or editing result.

Both profiles exposed the complete small fixture through AT-SPI Text. The
external client moved the caret to scalar zero, selected scalar range 4–8,
deleted that range through EditableText and inserted `α🐝` at scalar four.
The resulting accessible text matched the independently observed native text.
The selected range and post-edit states matched stock, including caret scalar
six after insertion; Hickory independently reported source caret UTF-16 seven.
Hickory's Rust snapshot retained exact CRLF source through both edits, while
stock/display text used LF. Initial carets differ: stock starts at its tail and
Hickory at zero. This does not claim identical initial selection or pixel layout;
the stock view is mounted directly and Hickory includes its scrolling container.
Both final native viewport images were inspected.

The accepted probe exited zero at source revision `b06bde93f` using GTK 4.22.4.
Its first attempt failed because GI's accessible convenience method shadowed the
Text interface method; the corrected probe calls `Atspi.Text` explicitly.
That failed attempt is not passing runtime evidence. The accepted directory
`target/editor-linux/gtk-external-atspi-static` contains four source/AT-SPI states
and PNGs per profile, exact investigation scripts, launch logs and source/native
binary hashes. Both launched client PIDs were confirmed gone after completion.
A transfer archive at `target/editor-handoff/gtk-external-atspi-b06bde93f.tar.gz`
was extracted and all 28 payload files verified against its checksum manifest.
These are local ignored artifacts; Git carries this scoped receipt only. The
scripts record this investigation with machine-specific paths, not a new
maintained general-purpose verifier.

This extends the earlier in-process interface witness to external AT-SPI text,
selection and editing delivery. It does not establish event notification order,
Orca usability, read-only actions, rich previews, virtual-window boundaries,
whole-source accessible navigation or Wayland. The earlier accessibility
limitations remain open outside this small mounted-text flow. Broad/post-commit
monitoring remains with the maintainer through `just checks-status`.

### Browser system clipboard through private X11 and an independent GTK owner

The browser host now has `HICKORY_RUST_SYSTEM_CLIPBOARD_ONLY=1`. It launches a
private Xvfb display from `HICKORY_RUST_XVFB`, explicitly forces X11 in Chromium,
Firefox and WebKit, and verifies/focuses the mapped private window before any
clipboard shortcut. Actual X11 keys drive Copy, Cut, Paste and history. An
independent GTK 3 process reads UTF8_STRING bytes; another owns external Unicode
clipboard text and stays alive to serve browser requests. No synthetic
ClipboardEvent supplies these transfers. Source snapshots, DOM selection,
trusted paste/input events and native viewport PNGs are retained.

Final runs passed on Chromium 153.0.8010.12, Firefox 155.0 and Linux WebKit GTK
26.6 with a freshly checked plain-ffi Wasm build. Hickory Copy and read-only Copy
returned exact authored CRLF text, including the bee emoji and decomposed accent.
Stock textarea Copy returned its normalized LF value. Paste used real GTK-owned
Greek/emoji/combining text; each host inserted exactly the trusted paste payload
it received. Chromium and WebKit delivered that payload with CRLF, while Firefox
normalized the paste event text to LF. Hickory restored the exact original and
pasted sources through Undo/Redo while keeping the same textarea.

Read-only Cut/Paste preserved source. Hickory Cut also preserved the external
clipboard owner. Stock Firefox read-only Cut copied the selection, so that
observed reference difference is retained explicitly. The driver resets the
external clipboard to different text before read-only Paste, then checks that
Copy still works. External clipboard reads wait for the observed value; keyboard
actions are sent only once, not retried to obtain a desired outcome.

The reference controls have additional scoped history differences in this
clipboard sequence. Chromium processed trusted Redo but returned the older empty
cut state after undo-cut/paste branching. The Linux WebKit GTK launcher left Cut
and Paste unchanged on the tested Undo/Redo shortcuts, with no history input
event. Firefox recovered each source. The accepted receipt records these stock
outcomes and flags instead of treating them as successful reference recovery or
requiring Hickory to reproduce missing/lost history. Every Hickory profile still
requires exact Cut Undo, Paste Undo and Paste Redo. These results do not establish
Safari's native clipboard history on macOS.

Four stock/Hickory PNG pairs (Copy, Cut, external Paste and read-only Copy) were
byte-identical in Chromium and Firefox. WebKit's Cut/Paste pairs matched; its
Copy/read-only pairs differ only in trailing-line selection fill within
[103,17,558,35]. Both native values and UTF-16 selection ranges are identical,
and clipboard bytes remain correct. Both WebKit Copy images were inspected.
This retains a declared selection-paint difference rather than claiming blanket
pixel parity. The existing headless Chromium native replay also passed eight
state/pixel pairs after the launch-path change.

Initial trials are not accepted evidence: Chromium inherited Wayland and may
have put fixture text on the desktop clipboard before the GTK reader found no
private-X11 owner. That browser closed; the final fixture removes inherited
Wayland selection, forces X11 and requires its own mapped window before acting.
Other fixture failures exposed launcher window-title prefixes, asynchronous
clipboard publication, and incorrect assumptions about reference history and
read-only Cut. The failed logs/receipts remain locally rather than being counted
as passing native behavior.

Final receipts are in `target/editor-browser/system-clipboard-ENGINE-accepted`
for chromium/firefox/webkit. `system-clipboard-evidence.json` alongside them
retains command/build descriptions, source/Wasm/Xvfb hashes, browser versions,
raw comparison outcomes and pixel-difference bounds. Every accepted private
display and GTK owner PID was confirmed gone after completion; cleanup receipts
include the display's terminal status. This is a small-source X11 system-clipboard
witness, not Wayland, mobile, macOS or whole-document screen-reader acceptance.
The overall goal and native-host requirements remain in
`SHARED_EDITOR_MAC_GOAL.md`; broad/post-commit checks remain with the maintainer
through `just checks-status`.

### Qt native table rows fit their source allocation

The KDE rich screenshot prompted a focused Qt geometry assertion. It confirmed
a real defect: a two-body-row table's last cell ended at pixel 58 inside a
36-pixel native viewport. Fixed native default row heights clipped the final
source row. The Qt Markdown table now sizes its heading from the native font
plus padding, distributes body rows across the available height with a readable
minimum, and uses pixel scrolling when overflow requires it.

A table that cannot fit even one readable row and the needed native furniture
now exposes literal source instead of covering it with a clipped grid. It opts
into a heightForWidth check; unrelated preview factories retain their behavior.
The same wrapper/preview can return when widening the editor or restoring column
width. Native column and scrollbar-range changes request the same visibility
recheck. The source block's rectangle is unchanged throughout.

The final focused Qt `--markdown-only` replay passed: the last cell ends at 41
inside a 43-pixel viewport. With an overflowing column and horizontal scrollbar,
pixel scrolling reveals that cell at 5–20 inside 22 pixels. The 130-pixel-wide
single-body table shows literal source, widening restores the preview, column
expansion restores literal source, and shrinking that column returns the same
grid. Directed backwards selection and the complete original Unicode/CRLF
source remain exact through those transitions. Existing read-only, invalid-cell,
edit/Undo and distant-table checks also passed.

The same final Qt executable passed `--opening-markdown-only` on 30,477,561
bytes: its provisional table opened at 105 ms and upgraded after editing by
515 ms without moving caret/viewport. These are single observations, not a
latency distribution. The Markdown-off verifier rebuilt successfully as well.
The first strict overflow assertion exposed insufficient room below the old
heading; the final compact heading and literal fallback resolve that boundary.
A fixture initially omitted the blank before Tail (so GFM parsed it as another
body row), and its source-equality assertion initially forgot readLine's optional
return. Both fixture errors were corrected before the final accepted run.

After rebuilding/installing KDE with that Qt control, `--native-rich-only`
passed actual AT-SPI source/table exposure, external cell geometry, real X11
cell editing, exact Save/Undo, adjacent typing/Undo and actual local KaTeX/font
checks. The cell is now inside the table's accessible bounds. The updated native
opening screenshot was inspected. Pixel comparison against the earlier accepted
opening image found differences only within table bounds [250,98,1120,152]; no
pixels changed outside them, including the following source line.

Final KDE state, accessible geometry, source/binary hashes, real-window captures
and the image-difference bounds are under
`target/editor-linux/kde-native/rich-table-fit-final`. Focused Qt logs remain in
`/tmp/hickory-table-fit-checked{,-opening}.log`. The original shared-editor goal
and remaining Apple/Windows checks are preserved in `SHARED_EDITOR_MAC_GOAL.md`.
Broad and post-commit monitoring remain with the maintainer via
`just checks-status`.

### KDE native accessibility exposure and actual rich workspace edits

The focused `scripts/test-simple-linux.mjs --native-rich-only` flow runs the
actual installed KDE application with `HICKORY_RUST_EDITOR=1`. Its Markdown
fixture mounts the native table and local KaTeX inline equation. The initial
external AT-SPI probe exposed only the web workspace: native editors parented
under WebEngine were absent from its accessibility tree. WebEngine publishes
its DOM subtree and omitted these arbitrary native widget children.

The window now owns a zero-margin container with WebEngine and native editors
as siblings. Pane geometry is still clipped to the workspace view and translated
to the sibling parent. SourceBridge retires pending opens and native callbacks
before its WebEngine owner is destroyed; the container retains widget ownership.
Both standalone and room panes use this parentage. No extra visible workspace
surface or toolbar was added.

The final rich replay passed. External AT-SPI now exposes actual native source
text, a table, City/Count headers and Oslo/3 cells. The driver uses that cell's
external screen geometry for real X11 double-click and typing, commits 27,
requires disk to remain unchanged before Save, then saves exact Unicode/CRLF
source and restores it with native Undo and Save. It separately types beside
the formula and verifies exact saved Undo. A distinct native equation page has
actual KaTeX superscript DOM, MathML annotation x^2 and loaded local KaTeX fonts.
Opening and edited real-window screenshots were visually inspected.

With the same rebuilt/installed application, the focused 30,477,708-byte native
source flow passed EOF editing, exact saves and Undo/Redo, canceled-open reuse,
Unicode clipboard/cut Undo and generated read-only guards. The focused room
flow also passed two-process native peer edits, local Undo, hidden tabs and
offline reconnect with the independent Qt component. These replays exercise
pane placement, switching, close and room ownership after the sibling change.
They do not establish screen-reader usability or every accessibility action.

The first AT-SPI probe used a runtime path too long for its Unix socket and was
rerun with a short private runtime directory. A later text-read probe selected
a colliding GI Accessible.get_text method; explicitly calling Atspi.Text.get_text
fixed that fixture error. Keep those probe failures separate from the confirmed
missing-native-subtree defect. The final native tree and edited tree, actual
window captures, command state and source/binary hashes are under
`target/editor-linux/kde-native/rich-call-fixed`; focused safety receipts are
`sibling-native-safety` and `sibling-room-safety` alongside it. Build and install
used the existing isolated CMake tree. All runs used X11 and private DBus sessions.

The maintainer will run Apple checks on their Mac. No matching Apple/Windows
native receipts or configured host were found here; their checks remain pending.
The requested Markdown handoff preserves those requirements and the complete
original shared-editor goal. Broad and post-commit monitoring remain with the
maintainer via `just checks-status`.

### Android real-IME preedit through native allocation changes

The real LatinIME replay now shrinks both the stock EditText and the
Compose-mounted RustEditorView to 60 percent width after typing hel, then
restores full width before the remaining real keyboard taps. The final Android
16/API 36 x86_64, 4 KB-page run passed. Actual native widths were 648 and 1080
pixels; composing spans stayed at 4–7 with identical native text and stable
control identity. Rust retained exact authored Unicode/CRLF source and its
original selected range 4–8 throughout both allocations. No editor-library
behavior changed in this follow-up.

At each width, the captured native viewport PNGs were byte-identical between
stock and Rust, now enforced by the replay. The narrow Rust viewport was
visually inspected and shows the underlined composing hel beside the original
bee and second line. The same final run also passed the remaining hello/Space
commit, correction-region Undo availability, exact Undo/Redo, original selected
range restoration and read-only preedit history guard. The dedicated emulator's
software-keyboard visibility setting was restored.

Build and replay commands, APK/source hashes, editor-only PixelCopy captures,
full keyboard screenshots and state receipts are retained under
`target/editor-android/service-ime-resize-final`. The command remains
`--service-ime-only` as recorded below. This is an allocation-change witness on
that real AOSP input method, not a device rotation, oversized-line, balanced
wrapping, ARM/16 KB or hardware-input latency result. Remaining platform and
behavior requirements keep the overall editor goal open. Broad and post-commit
monitoring remain with the maintainer via `just checks-status`.

### Android real LatinIME composition and correction-region history

The Android fixture now has `--service-ime-only`, exercised on the dedicated
Android 16/API 36 x86_64 emulator with 4 KB pages and AOSP LatinIME/en_US QWERTY.
It selects café at source UTF-16 range 4–8 after `one `, taps the actual keyboard
for each prefix of hello, then taps Space. State reads do not synthesize input
connection calls. Both stock EditText and the Compose-mounted RustEditorView
use the same explicit prediction-capable input type for this profile; the
normal source control's no-suggestions default remains unchanged.

Every observed native prefix has a composing span starting at 4 and the exact
candidate length. Rust keeps the original Unicode/CRLF source and selected
range 4–8 private through all five prefixes, then commits `hello ` on Space
while retaining the same view. Stock text uses native LF. The original space
after café remains, so committed source deliberately contains two spaces.
Full keyboard screenshots and input-method dumps retain the real service and
its prediction configuration. The Rust preedit keyboard screenshot was inspected.

This exposed a product defect. Undo first removed Space; LatinIME then marked
hello as a correction region. Further Rust Undo commands were rejected as
composing, leaving hello in authored source. Explicit history actions now
finish native composition through the existing guarded commit before replay,
and restart input afterwards so the next connection reads current source and
selection. Active/enabled, write permission, callback and revision guards stay
authoritative. A marker-only correction draft also leaves history availability
visible; native text-changing drafts keep the conservative query.

The final replay passed. Stock and Rust each needed two Undo commands to restore
the original text and the same number of Redo commands to restore the candidate.
The Rust fixture explicitly waits for LatinIME's correction region 4–9 after
the first Undo and requires Undo to remain available. Full Undo restores Rust's
original selected range 4–8; stock collapses at 8. A separate real h preedit then
revokes editing and invokes Undo: source remains exact, the view stays mounted,
and both history capabilities are unavailable. The emulator's software-keyboard
visibility setting is saved and restored (observed 0 → 1 → 0), including failure
cleanup; no input-method selection or dictionary setting is changed.

Focused `--host-only` and `--wrap-only` safety replays also passed against the
same final APK. They retain guarded host commands, revision identity, atomic
history, synthetic composing/finishing through wrapping, and bounded editing in
30,477,519 bytes of repeated Blazor source. The fresh Gradle debug build passed.
An initial misplaced fixture import and duplicate assets in reused output were
build failures, corrected by moving the imports to their owner and using a fresh
ignored build directory. A first replay also compared native LF with authored
CRLF incorrectly; that fixture comparison was corrected before the real history
failure and its fix were accepted.

Command: `python3 crates/hick-editor/examples/android/verify.py
 target/editor-android/sdk/platform-tools/adb emulator-5554
 target/editor-android/service-ime-app/outputs/apk/debug/HickEditorAndroid-debug.apk
 examples/projects/blazor-todos/README.md NEW_DIRECTORY --expect-page-size 4096
 --service-ime-only`. Final state, APK/JNI/source hashes and captures are under
`target/editor-android/service-ime-guard-final`; focused safety artifacts are
`service-ime-host-safety` and `service-ime-wrap-safety` alongside it. Earlier
failed history evidence remains in `service-ime-normalized`.

This is one real AOSP keyboard/layout on x86_64, not Japanese/mobile conversion,
ARM/16 KB acceptance, hardware-input latency, TalkBack usability or complete
cross-platform editor acceptance. Remaining platform and behavior checks keep
the overall goal open. Broad and post-commit monitoring remain with the
maintainer through `just checks-status`.

### Browser wrapped equation editing and pending-layout preview bounds

The real workspace `--rust-inline-viewport-only` replay now extends lazy inline
rendering with physical pointer placement through KaTeX, backwards selection of
literal `$e^2$`, resize to 510 and 770 pixels, adjacent Unicode typing, Save,
Undo and Save. Each resize waits for wrapped rows before checking selection.
The Python owner verifies exact original Unicode/CRLF bytes on disk. Optional
`HICKORY_SIMPLE_RICH_ARTIFACTS=NEW_DIRECTORY` retains typeset/selected screenshots
and observed native selection state. Copy uses a private ClipboardEvent payload;
this is not a system-clipboard or real-IME claim.

The expanded fixture initially attempted Save after Undo had made the document
clean, and correctly found Save disabled. It now saves the adjacent edit first,
then undoes and saves the exact original. Chromium and Firefox passed that
corrected flow. WebKit exposed an existing preview-ordering defect before the
new edit checks: its distant `z^2` entry decoded two to four times before any
scroll. A diagnostic captured a 266-pixel-high viewport, equal scroll height,
and the still-unwrapped authored line while its deferred wrap job was pending.

The browser surface now declines inline-preview offset queries while a visible
row's wrap measurement is pending. The fallback remains readable and editable;
its provisional whole-line bounds no longer authorize decoding distant inline
entries. Measured rows subsequently restore previews. No source bytes, wrapping
algorithm or write authority changed.

Final focused replays passed in Chromium, Firefox and WebKit. All clicked the
first formula at native offset 8 within its literal span starting at 6; retained
backwards formula selection after both measured reflows; copied `$e^2$`; kept
the same textarea; and saved the exact original after the adjacent β edit and
Undo. Both WebKit typeset/selected screenshots were inspected, including the
final selection after wrapped rows published. The focused WebKit
`--rust-opening-markdown-only` replay also passed: opening table/equation,
obsolete-result refusal and exact table upgrade remained intact. TypeScript
checking passed.
Receipts, hashes and commands are in
`target/editor-browser/rich-mapped-evidence.json`; the final capture directories
are `rich-mapped-chromium-reflow`, `rich-mapped-firefox-reflow` and
`rich-mapped-webkit-final`. Failed baseline/diagnostic logs remain under
`/tmp/hickory-browser-rich-*` for this session.

This proves the scoped wrapped equation flow and pending-layout boundary,
not full rich-mode performance, tables under wrapping, screen-reader usability,
real service IME or remaining host acceptance. The overall editor goal remains
open; broad and post-commit checks remain with the maintainer via
`just checks-status`.

### Qt local KaTeX while the native source remains interactive

The Qt host now has a focused `--katex-loading-only ASSETS NEW_DIRECTORY`
replay, maintained beside its source-backed explanation. It uses the production
WebEngine renderer and local KaTeX assets, queues native typing from the first
renderer mount, and requires that edit to happen before the first page's
`loadFinished`. The edited revision retires that obsolete preview and creates a
new formula at its shifted UTF-16 source offset. A DOM superscript, the exact
MathML annotation `x^2`, and loaded KaTeX fonts prove actual typesetting.
Completion leaves the caret at offset 1 and the reading position at the top.

The final X11 replay passed. Balanced prose wrapping stays enabled while a
backwards formula selection (anchor 16, caret 11) survives 220- and 430-pixel
widths. Copy returns literal `$x^2$`, and Undo plus full Copy restores the exact
original Unicode/CRLF source. The typeset and selected-source screenshots were
inspected; the final typeset screenshot was also inspected after the added
caret/reading-position assertion. This is a capability-ordering and source-map
witness, not a typing-latency percentile or broad rich-layout acceptance result.
No production behavior changed.

The same final executable passed `--equations-only ASSETS`: display and inline
math used actual KaTeX, including local-font checks and adjacent native edits,
Undo and exact Copy. That existing command's wrapped and bidirectional preview
subcases still use label renderers; do not attribute actual KaTeX acceptance to
those subcases. The FFI-only/Markdown-off verifier also rebuilt successfully,
which checks compilation of the feature boundary rather than native behavior.

Build: CMake Release with `HICK_EDITOR_QT_MARKDOWN=ON` and
`HICK_EDITOR_QT_KATEX=ON`, Qt 6.10.2, the existing Rust release library and local
`apps/web/node_modules/katex/dist`. Both commands used `DISPLAY=:1` and
`QT_QPA_PLATFORM=xcb`. Captures, exact final source, source/library/asset hashes,
KaTeX package version and command receipts are retained under
`target/editor-linux/qt-katex-loading-final`; the configured standalone build is
`target/editor-linux/qt-katex`. This does not establish KDE rich workspace
behavior or remaining Apple/Windows runtime acceptance. Broad checks and
post-commit monitoring remain with the maintainer via `just checks-status`.

### Qt oversized-row composition preserves the requested reading position

The real IBus replay now accepts Qt `--wide-only`, with optional
`--wide-profile stock|rust` for focused diagnosis. The 165,109-byte fixture
selects café at UTF-16 range 60004–60008 after a Greek/emoji prefix. While the
input method owns preedit, request columns 85000 then 90000 and resize the same
control from 320 to 640 pixels. Source and selection remain private until
commit; the composing native document must remain mounted. After cancellation
or commit, the latest pan must put source column 90000 at the visible edge.
Unique numbered text and native hit testing verify that edge, rather than
accepting a scrollbar value alone. The observed final native window held 512
UTF-16 units. These are standalone wide-composition checks, not wide peer tests.

The replay exposed two Qt defects. Panning replaced the native document during
preedit; it now coalesces the latest request until composition finishes, after
applying deferred geometry. A subsequent empty platform cleanup packet then
revealed the parked selection and displaced that pan; inactive, empty packets
now leave the viewport intact. Meaningful input-method attributes, replacements
and active cancellation still use the native event path. The focused horizontal
replay also asserts that empty cleanup preserves source selection and pan.

Executed focused checks, with private X11/IBus sessions:

- Full Qt Simple-engine cancel/commit: two cases passed, including one-command exact Undo/Redo. Full Qt Anthy Japanese cancel/commit: two cases passed, including 日本, private preedit, exact selection/history and the final mounted pan.
- FFI-only Qt Anthy cancel/commit: two cases passed with the same source and viewport assertions. GTK wide Simple controls: four cases passed after the shared driver change.
- Normal Qt room-enabled control replay: eight standalone and twelve room cases passed, retaining prose/code composition, real peer edits, reconnect and local history checks.
- Qt `--horizontal-only`, `--composition-only`, `--unicode-window-only`, `--key-undo-only` and `--large-input-only` all passed. The rebuilt KDE embedding passed its real 30,477,708-byte open/EOF/edit/exact-save flow, Undo/Redo, Unicode clipboard/cut Undo, canceled-open reuse and generated read-only guard.

The stock baseline is mixed, and is not accepted as a responsiveness result.
Stock wide Simple cancel/commit passed in an earlier fixture run, requiring
three Undo commands for commit. In the final Anthy stock run cancellation
passed, but commit did not restore the original selected word within the
existing three-Undo bound. Preserve that failed baseline rather than increasing
the bound to manufacture parity. Stock readiness took roughly 15–16 seconds;
wide stock operations have a bounded 90-second diagnostic allowance. Rust
profiles no longer populate an unused hidden stock widget: observed readiness
was 0.28–0.45 seconds across these runs, which is fixture timing rather than a
component performance benchmark.

Local artifacts are under `target/editor-linux/ime/qt-wide-final-simple`,
`qt-wide-final-anthy-rust`, `qt-wide-final-plain`,
`qt-wide-fixed-room-control`, `gtk-qt-wide-driver-control`, and the failed
`qt-wide-final-anthy`; stock Simple evidence is `qt-wide-stock-control`.
Focused flag receipts are `target/editor-linux/qt-wide-safety/runs.json` and
KDE receipts/screenshots are `target/editor-linux/kde-native/smoke-ime-defer`.
The Japanese mounted-pan frame and KDE saved frame were visually inspected.
Apple/Windows runtime evidence and the remaining cross-platform editor goal
remain open. Broad and post-commit checks remain with the maintainer through
`just checks-status`.

### Android native rich editing and local math previews

The focused `verify.py --rich-only` replay passed on the existing Android 16,
API 36 x86_64 emulator with 4096-byte pages. The fixture holds a real Markdown
index worker behind a latch while an ADB-dispatched key changes the mounted
editor. Releasing the worker rejects one obsolete result and adopts the current
index without replacing the editor. This controlled delay proves availability
during indexing, not rich-mode parsing latency on a large document.

A native GridLayout contains three TextViews and one editable literal cell.
ADB types `value42` into the focused EditText; its native Done action commits the
source-mapped replacement while preserving the source selection. A pipe-bearing
draft, an old cell callback after a source change, that same callback after Undo
restores equal bytes, and a current callback with writes denied all refuse.
Undo restores the exact original CRLF/Unicode source. Backward selection and
Copy retain the literal inline code delimiters and contents. The read-only grid exposes labels.

The fixture compiles a build-generated exact copy of the existing Simple
frontend's `InlineMath.kt` and packages its existing local math resources.
The production NativeMathView reports actual KaTeX readiness for
`\frac{a}{b}`, edited `x\frac{a}{b}`, and display `x^2+y^2`. The inline-source
range has a nonempty native rectangle; revealing that range and typing edits
the expected adjacent source. Full-screen captures show the actual popup
surface, including the stacked fraction and display superscripts. Undo again
restores exact source, with the same editor identity throughout.

Run the focused replay with:

```sh
python3 crates/hick-editor/examples/android/verify.py \
  target/editor-android/sdk/platform-tools/adb emulator-5554 \
  target/editor-android/app/outputs/apk/debug/HickEditorAndroid-debug.apk \
  examples/projects/blazor-todos/README.md \
  target/editor-android/rich-permission --expect-page-size 4096 --rich-only
```

Artifacts in `target/editor-android/rich-permission` retain per-step JSON,
editor captures, full popup captures, `rich.json`, the WebView provider report
and `build-hashes.json`. Byte comparisons confirmed the renderer copy and APK
`assets/math.html` match their maintained sources. Initial build integration
errors were corrected using the built-in Kotlin source set. The first runtime
replay exposed a fixture-only permission flag routing omission; after correcting
that routing, the full replay passed, including denied writes. No production
editor or renderer implementation changed in this checkpoint.

The same APK also passed `--native-parity-only`: six stock/embedded text and
selection states matched, with six byte-identical PNGs retained in
`target/editor-android/rich-native-parity`.

These are native popup previews of inline-source and display equations, not
acceptance of a complete inline overlay or the whole Simple frontend. Code and
emphasis remain raw source in this fixture. Rich-mode performance, physical IME,
rich accessibility and remaining platform acceptance stay open. Only focused
checks were run; broad regression and post-commit monitoring remain with the
maintainer through `just checks-status`.

### Executed Qt witnesses

Commands use `target/editor-linux/qt/hick-editor-qt-verify`, built from
the [Qt host](../mechanisms/crates/hick-editor/qt-host.md). The default desktop
backend reported Wayland. Local artifacts are disposable and are not uploaded
or committed by this record.

| Invocation | Observed result and limit |
|---|---|
| `--native-parity-only target/editor-linux/qt-native-captures` | Seven matching stock/Rust keyboard and pointer states, including screenshot pixels. The sequence covers insertion, Left, Shift-Right, Backspace, Return, drag selection and I-beam hover. |
| `examples/projects/blazor-todos/README.md target/editor-linux/qt-evidence` | Passed native comparison, exact CRLF edits/history, 95,000-unit row navigation, horizontal wheel/drag selection and the repeated Blazor document. The new `native-states.json` and `rust-states.json` retain all seven text/selection states beside their PNGs; a separate comparison confirmed both JSON state pairs and PNG pairs agree. |
| `--wrap-only examples/projects/blazor-todos/README.md` | Mounted desktop passed balanced prose, syntax-aware code, wrap affinity, resize/reading position, exact source restoration and two wrapped replicas with actor-local Undo. The repeated document contained 30,477,480 bytes: mount/render 24.53 ms; seek/render 2.96 ms. These are single observations, not latency percentiles or responsiveness budgets. |
| `QT_QPA_PLATFORM=offscreen … --composition-only` | Passed private preedit, cancellation and exact commit with Undo/Redo in both wrap modes. Synthetic native IME events do not prove a real input-method service works. |
| `QT_QPA_PLATFORM=offscreen … --key-undo-only` | Matched stock grouped typing/deletion/selection replacement/history; two mounted replicas preserved the peer insertion through local Undo. |
| `QT_QPA_PLATFORM=offscreen … --replicas-only` | Two mounted widgets converged through concurrent edits, composition and actor-local history. This does not establish disconnect/reconnect through a live room. |
| `--markdown-only` | Passed Rust table discovery, visible native grids, committed cell edits, Undo and reindexing. The process also printed `edit: editing failed`; investigate that diagnostic before treating every table interaction as accepted. |

The unwrapped repeated Blazor replay measured 30,477,456 source bytes with a
1,695-unit native window, mount/render 23.45 ms and seek/render 2.59 ms.
The wrapped long-row replay measured 24,969 prose units in 40 ms and 26,889 code
units in 275 ms, then edited and restored each tail. These timings do not measure
typing latency, frame stalls, memory, or parsing interference.

### Initial failures and required acceptance scope

This is the initial audit snapshot. Later dated/scoped receipts below supersede
individual failure statuses; the full acceptance scope in this table remains
required. A follow-up pass proves only the host and behavior it actually ran.

The offscreen Qt wrap replay failed with `The Qt reading-position fixture did
not reach a continuation` after passing prose reflow. The mounted desktop run
passed the corresponding code check. Determine the backend/timing cause; do not
discard the failed result or claim the two profiles are equivalent.

GTK's default Wayland native comparison failed with `Could not capture the
mounted GTK editor`, including a Cairo-renderer retry. Running
`GDK_BACKEND=x11 target/editor-linux/gtk/hick_editor_gtk_verify --native-parity-only`
matched nine text-action states and pixels against the unchanged fixture.
An experimental queue-draw/settle before capture did not fix Wayland and was
removed. The fixture compares pixels in memory and still needs persistent
screenshots and observable state. Composition failed on both backends with
`GTK rebuilt the composing viewport or selection`. Fix and replay that behavior.

| Required scope | Still required for completion |
|---|---|
| Qt/KDE and GTK native behavior | Resolve the failures above; broaden stock comparisons to clipboard, scrolling, real IME and accessibility; inspect screenshots and record intentional differences. Qt standalone-widget evidence does not prove the KDE application embedding. |
| Large files on embedded hosts | Benchmark the actual and scaled Blazor document plus many-line and oversized Unicode inputs for open, seek, typing, scroll, resize and memory. Prove input remains responsive while rich features load; retain source bytes, selection and reading position through wrapping. |
| Wrapping and rich editing | Verify paragraph balancing and syntax-aware wrapping in each required host, plus tables, inline content, equations, adjacent editing and source-selection mapping. A core implementation or one host's passing replay does not establish every host. |
| Optional Yrs and collaboration | Plain core/WASM builds and scoped GTK/browser live-room checks passed below. Live collaboration coverage on the other required hosts remains open. |
| React/browser | Scoped native comparisons, history and live-room checks passed in Chromium, Firefox and WebKit below. Complete performance, accessibility, real IME and workspace rich-editing evidence remains open. |
| Jetpack Compose/Android | Scoped Android 16 x86_64 native input, host-command, paste, wrapping, mounted replicas and live-room recovery passed below. Complete 16 KB/ARM coverage, rich editing, accessibility, real IME and performance remain open. |
| SwiftUI macOS and iOS | Locate and validate prior runtime artifacts against their source revision, or run the focused fixtures on an appropriate host. Maintained fixture code alone is not runtime evidence. |
| WinForms/Windows | Locate and validate prior Windows runtime artifacts, or run the focused fixture on Windows. Linux compilation cannot establish native behavior. |

Keep the overall editor goal open until every required platform and behavior has
evidence. Broad regression execution and all post-commit regression monitoring
remain with the maintainer: `just checks-status` reports local asynchronous
checks; `gh run list --limit 5` and `gh run view RUN_ID` inspect GitHub runs.
After the Qt trace change, generation, source/output `check`, editorial `audit`
and `git diff --check` passed. Those checks establish construction agreement,
not native behavioral acceptance.

### GTK native refresh and live-room follow-up

The [GTK host](../mechanisms/crates/hick-editor/gtk-host.md) now replaces only
the changed middle of its bounded native text window. Unchanged GTK marks and
matching selections survive a replica refresh. Previously the whole buffer was
replaced even for a remote suffix insertion; tracing showed correct resolved
source endpoints and immediate native selection followed by a collapsed range.
The new witnesses check a reading mark through remote edits and local Undo/Redo,
and replace one emoji with another whose UTF-8 bytes share a prefix.

The GTK replay now optionally retains PNGs and `.ini` state records. On X11,
all nine stock/embedded pairs matched byte-for-byte for native text, directed
scalar offsets, caret/viewport geometry and PNGs. The final selected-text image
was visually inspected. Reusing the capture directory refused without changing
any retained artifact. The maintained composition witness now probes a stock
GtkTextView's selection before testing Hickory. On this inactive Wayland
session the stock selection also disappeared during event processing, so that
run now reports the native baseline failure. A direct stock-only probe confirmed
the same result. The Wayland pixel-capture failure remains unresolved.

To isolate X11 selection ownership from the shared desktop, Xvfb was extracted
locally from the Ubuntu package and started with `-displayfd 1 -screen 0
1280x900x24 -nolisten tcp -noreset`. It selected display `:1`. The following
focused checks passed sequentially with `DISPLAY=:1 GDK_BACKEND=x11` against
the changed native host; Xvfb/software-renderer evidence does not establish
compositor focus, hardware rendering or physical keyboard/IME delivery.

| Verifier arguments | Exercised outcome |
|---|---|
| `--native-parity-only target/editor-linux/gtk-native-refresh-checks/captures` | Nine persisted stock/native state and PNG pairs. |
| `--composition-only` | Stock selection baseline, private preedit, deferred wrap/scroll, exact CRLF commit and Undo/Redo. |
| `--replicas-only` | Two mounted replicas, peer caret/selection pixels, guarded edits and history, then a scalar-safe remote emoji replacement retaining an unchanged native mark. |
| `--wrap-only` | Native wrap modes, navigation across bounded slices of one logical line, reading position, pixel inset and offscreen directed selection across resize. This uses GTK's native prose wrapping; it does not prove Typst-style balancing. |
| `--code-wrap-only` | Protected multiline code runs, exact CRLF and a changed distant opener across 36,000 source lines. |
| `--large-input-only` | Oversized insertion with bounded native text, exact source and Undo. |
| `--rich-only` | Guarded table cell edits, stale preview refusal, Undo and indexed inline/display equations. Equation renderers in these cases are test labels, not a real typesetter. |
| `--opening-markdown-only examples/projects/blazor-todos/README.md` | 30,477,533-byte repeated Blazor source, editable heading and exact cell Undo, staged preview upgrade without moving caret/viewport, then a distant equation. A read-only table opened at 102 ms, the edited heading reopened in 99 ms and the same popover upgraded at 419 ms. These are single observations, not responsiveness or memory benchmarks. |

Commands, exit codes and logs are retained locally in
`target/editor-linux/gtk-native-refresh-checks/results.json` and adjacent files.
The directory is a disposable artifact, not a committed receipt archive.

After rebuilding the current workspace host, both live fault replays passed:

```sh
DISPLAY=:1 GDK_BACKEND=x11 python3 crates/hick-editor/examples/gtk/verify_room.py target/debug/examples/simple_dev target/editor-linux/gtk/hick_editor_gtk_verify --fault disconnect
DISPLAY=:1 GDK_BACKEND=x11 python3 crates/hick-editor/examples/gtk/verify_room.py target/debug/examples/simple_dev target/editor-linux/gtk/hick_editor_gtk_verify --fault silent
```

Each drives two mounted GTK editor instances through a real local WebSocket
room and a fault-injecting TCP proxy. It checks offline and online edits,
peer selections, convergence, actor-local Undo/Redo, preserved reading marks,
server-confirmed close and exact persisted Unicode/CRLF source. The instances
share one process; cross-process and cross-device runs remain separate evidence
work. Earlier runs failed with peer selections `12:12` or `4:4` instead of the
expected emoji ranges. Those failures motivated the native refresh change and
are not counted as passing results.

`cargo check --locked -p hick-editor --no-default-features` passed, and
`cargo tree --locked -p hick-editor --no-default-features --edges normal`
contained Ropey and Unicode support, with no Yrs dependency. This proves the
core's optional dependency boundary; native host builds without collaboration
still need focused mounting checks. Browser, Android, Apple and Windows runtime
work, broad performance measurements, real accessibility/IME checks and balanced
GTK prose remain open under the requirements table above.

The focused GTK native safety replay with the Blazor README also passed after
the refresh change. It exercised CRLF boundaries, whole-source Cut/Paste and
history across viewport windows on 30,477,584 source bytes, with 1,082 native
characters mounted at the tail. Generation, `behavior.py check`, `behavior.py
audit` and `git diff --check` passed. These are component and construction
checks, not the broad post-commit regressions.

### Browser large-file frames and bounded vertical coordinates

The browser benchmark found a real Gecko failure on 1,000,000 CRLF rows.
The requested 18-million-pixel spacer did not provide that native scroll range:
a failure capture retained a scroll height of 2,988 pixels and a window near the
start after seeking EOF. Typing failed to update source; the source guards kept
its bytes unchanged. The retained first run and diagnostic are under
`target/editor-browser/benchmark-firefox-first` and
`benchmark-firefox-many-diagnostic`. Earlier passing Chromium measurements did
not expose this engine limit.

The [browser host](../mechanisms/crates/hick-editor/browser-host.md) now caps its
physical spacer at eight million pixels. Source layout, wrapping, selections and
reading anchors use logical pixels; only native textarea/peer-marker placement
maps into physical coordinates. Scrollbar positions cover the full source,
while wheel events retain native pixel/line/page distances. Overscan cannot
enlarge the physical range. Small documents keep scale one. The first WebKit
range check then exposed a rounding loss (69.75 logical pixels for a 72-pixel
wheel event). Retaining the requested logical position across native one-pixel
rounding fixed it without weakening the wheel/inset assertions. That failed
capture remains in `vertical-range-webkit-final`.

The focused `HICKORY_RUST_VERTICAL_RANGE_ONLY=1` replay passed against final
source in Chromium, Firefox and WebKit. It uses 1,000,000 uniquely numbered CRLF
rows with Unicode, checks EOF typing/Undo, midpoint native scroll-position
navigation, a 72-pixel/four-row wheel event, a five-pixel inset adjustment,
reading-position retention through width changes, pointer insertion mapped to
exact source and Undo, and backward global Copy through resize. It retains one
native node with at most 32,768 UTF-16 units. Private ClipboardEvent payloads,
not the system clipboard, verify exact CRLF/Unicode Copy. The first Firefox
Copy check omitted the established private-event property binding and failed;
correcting that fixture setup passed without changing clipboard implementation.
Captures and native state are under
`target/editor-browser/vertical-range-current-{chromium,firefox,webkit}`.
The Firefox resized reading capture and WebKit backward-selection capture were
visually inspected.

All 36 final benchmark processes passed: three fresh processes for each of four
inputs in each engine. Each process performs five seek, type/Undo, wheel and
width-resize samples, checks real viewport movement and retained caret context,
and verifies the final UTF-8 SHA-256 after the timed and memory samples. Input
sizes are 238,105 bytes (Blazor), 30,477,440 (×128), 16,000,000 (million CRLF rows)
and 15,000,000 (one Unicode line). Timings below are observed p95 milliseconds;
open has three samples, each operation has fifteen. Open starts at buffer
construction and ends after mounting and two animation frames. Native operation
clocks start at the captured input/resize event and include automation scheduling
until two later animation frames. They do not prove hardware presentation times.

| Engine | Input | Open + frames | Seek | Type | Wheel | Resize | Max observed family RSS MiB |
|---|---|---:|---:|---:|---:|---:|---:|
| chromium | blazor | 38.70 | 37.70 | 30.20 | 33.40 | 16.60 | 490.02 |
| chromium | scaled | 93.00 | 35.70 | 29.60 | 33.40 | 16.50 | 645.80 |
| chromium | many-lines | 96.30 | 38.90 | 29.70 | 33.40 | 16.50 | 561.80 |
| chromium | unicode | 93.40 | 40.10 | 29.10 | 34.10 | 16.80 | 606.38 |
| firefox | blazor | 16.00 | 42.00 | 29.00 | 34.00 | 34.00 | 793.01 |
| firefox | scaled | 120.00 | 39.00 | 43.00 | 33.00 | 55.00 | 1081.86 |
| firefox | many-lines | 83.00 | 43.00 | 46.00 | 33.00 | 54.00 | 993.54 |
| firefox | unicode | 95.00 | 38.00 | 40.00 | 33.00 | 22.00 | 962.71 |
| webkit | blazor | 46.00 | 36.00 | 29.00 | 32.00 | 27.00 | 566.90 |
| webkit | scaled | 116.00 | 35.00 | 30.00 | 32.00 | 27.00 | 1090.54 |
| webkit | many-lines | 97.00 | 33.00 | 30.00 | 32.00 | 28.00 | 846.42 |
| webkit | unicode | 96.00 | 29.00 | 29.00 | 32.00 | 27.00 | 861.47 |

Node file reads, browser fixture-source fetches, WASM fetch/instantiation and
buffer construction have separate raw clocks. Fetch includes Playwright route
fulfillment and is not a production network/file service benchmark. Full clocks
are in `target/editor-browser/benchmark-browser-summary.csv` and per-process
JSON in `benchmark-{chromium,firefox,webkit}-final`. Source/WASM hashes,
environment, source files and final PNGs are retained there. The WebKit Unicode
capture was inspected. Family RSS sums the owned Linux browser and current
descendants, counts shared pages per process, excludes Node/Vite and is sampled
before final full-source verification/captures. It is neither PSS nor a
continuous peak. OS caches, GC and desktop load are uncontrolled; Chromium's
initial Blazor observations overlapped the focused accessibility replay.
These small-sample observations establish no performance budget or stock-control
performance comparison.

Run the focused matrix with:

```sh
HICKORY_RUST_BENCHMARK_ONLY=1 node apps/web/examples/rust-editor/verify.mjs target/editor-browser/wasm32-unknown-unknown/release/hick_editor.wasm NEW_DIRECTORY ENGINE
```

`HICKORY_RUST_BENCHMARK_INPUT` optionally selects `blazor`, `scaled`,
`many-lines` or `unicode`. A failed operation is not retried; the last receipt and
native/source failure state remain available. The matrix uses the plain ffi
WASM and unwrapped component, not the workspace's incremental-opening funnel.
Balanced/rich-mode latency, large-range live peer geometry, real OS IME,
assistive-technology navigation and remaining platform acceptance stay open.
The existing native comparison, prose edit/composition and wrapped-pointer
replays passed in all three engines. The scaled-document `--wrap` witness
(`HICKORY_RUST_WRAP_ONLY=1`) also passed in all three engines, including measured
prose/code rows, oversized wrapped lines, anchored resize, exact Copy and Undo.
Chromium's direct accessibility replay still passed, and web TypeScript checking
passed. Firefox/WebKit composition uses dispatched events rather than a real
IME service. Broad regression and post-commit monitoring remain with the
maintainer through `just checks-status`.

### Chromium accessibility tree against the stock textarea

The focused browser `HICKORY_RUST_ACCESSIBILITY_ONLY=1` replay passed on Linux
with Chromium 153.0.8010.12 and Node 26.13.0. It reads the actual CDP
[Accessibility tree](https://chromedevtools.github.io/devtools-protocol/tot/Accessibility/),
retaining complete raw trees and comparing exposed role, name, value and
properties. Ten stock/embedded states matched: initial, keyboard Tab focus and
selection, native insertion, Undo and blur in editable and read-only mounts.
The latter uses the real React readOnly prop; attempted input leaves source
unchanged and the tree reports readonly. Directed native selections match after
each action. One backend DOM node persists throughout each mounted sequence.

The first run retained a fixture initialization difference: assigning the stock
textarea's value leaves its caret at EOF, while Hickory opens at zero. The
accessible properties and all later action states already matched. The final
replay explicitly gives both controls the same initial selection before driving
focus and keys; it does not change the component's default caret behavior.
The failed comparison remains under `target/editor-browser/accessibility-first`.

A 5,000-line Unicode source then navigates from start to EOF and back without
replacing its native node or changing source. The three tree values exactly
match the current native windows (905, 608 and 905 UTF-16 units), and each
matches a separately mounted stock textarea containing that window. The EOF
capture was visually inspected. This establishes bounded accessibility exposure,
not whole-file screen-reader navigation, AT-SPI selection events or speech.
Firefox/WebKit platform trees and assistive-technology acceptance remain open.

```sh
HICKORY_RUST_ACCESSIBILITY_ONLY=1 node apps/web/examples/rust-editor/verify.mjs target/editor-browser/wasm32-unknown-unknown/release/hick_editor.wasm target/editor-browser/accessibility-aligned chromium
```

The existing plain ffi WASM was rebuilt against current source with the owning
page's release command and remained byte-identical. Raw trees, normalized state,
DOM selections, screenshots, source/WASM hashes and environment are retained in
`target/editor-browser/accessibility-aligned`. The same sources also passed the
focused Chromium `HICKORY_RUST_NATIVE_REPLAY_ONLY=1` comparison in
`target/editor-browser/accessibility-native-safety`: eight matching native
keyboard/pointer/hover states and PNGs. No production component code changed.
This scoped receipt leaves full cross-platform editor acceptance open; broad
regressions and post-commit monitoring remain with the maintainer.

### Browser native history and room verification

For maintainers following the [browser host's history construction](../mechanisms/crates/hick-editor/browser-host.md).
The original host made each key a separate source Undo action. It now groups
contiguous native typing and deletion runs, retains before/after selections,
and follows the engine's observed command boundaries. Firefox keeps Return and
word-deletion runs together; Chromium splits typing after the first character
following Return; WebKit groups Backspace within newly typed text and selects
restored deletions during Undo. These are finite observed comparisons, not a
claim of complete native-history equivalence.

The optional Yrs WASM now exports the existing joining-history replacement.
Grouping affects actor-local Undo while every individual edit is published
immediately. Local selection metadata is retired on a peer revision so replay
cannot restore stale absolute coordinates. The fixture now owns an ephemeral
Node HTTP port, shares it with Vite's WebSocket server, and isolates/cleans its
dependency cache. Earlier parallel fixture runs collided on Vite's default
ports; those harness failures are not counted as behavioral results.

The final focused runs passed on Linux with Node 26.13.0:

| Browser runtime | Native comparison | Plain and Yrs history |
|---|---|---|
| Chromium 153.0.8010.12 | Eight matching keyboard, hover and physical pointer-selection states, including byte-identical PNGs. | Twelve sequences each, matching text and directed selections after editing, four Undo commands and four Redo commands. |
| Firefox 155.0 | Same eight-state comparison and matching PNGs. | Same twelve-sequence checks, using Firefox's observed history boundaries. |
| WebKit 26.6 | Same eight-state comparison and matching PNGs. | Same twelve-sequence checks, including WebKit's restored deletion selection. |

The sequences include typing, Return, forward/backward deletion, forward and
backward selection replacement, selected-text deletion, word deletion,
navigation away and back, and changing from typing to Backspace. In each Yrs
case a second replica receives a separate packet for each authored input and
matches the source after edits, Undo and Redo. Final records and screenshots
are under `target/editor-browser/final-{chromium,firefox,webkit}/`; the final
Firefox and WebKit selection screenshots were visually inspected. WebKit used
locally extracted `libmanette-0.2-0` and `libhidapi-hidraw0` libraries linked into
the downloaded Playwright bundle; no system package installation was performed.

For each engine, these flags select the independent focused replays:

```sh
HICKORY_RUST_NATIVE_REPLAY_ONLY=1 node apps/web/examples/rust-editor/verify.mjs EDITOR_WASM NEW_DIRECTORY ENGINE
HICKORY_RUST_KEY_UNDO_ONLY=1 node apps/web/examples/rust-editor/verify.mjs EDITOR_WASM NEW_DIRECTORY ENGINE
HICKORY_RUST_ROOM_HISTORY_ONLY=1 node apps/web/examples/rust-editor/verify.mjs EDITOR_WASM NEW_DIRECTORY ENGINE
```

The last command additionally needs `HICKORY_RUST_ROOM_BINDINGS` and
`HICKORY_RUST_ROOM_WASM` pointing to the collaboration build's generated files.
The room WASM was built with `ffi,collaboration` and wasm-bindgen-cli 0.2.126,
matching Cargo.lock. A separate plain `ffi` WASM build passed; inspection found
no replica API in that archive and the normal Cargo dependency tree contained
no Yrs. The optional room archive exposed joining history at runtime.

The live-room replay also passed independently in all three engines against a
fresh isolated `engine_client` workspace. Multiple mounted clients recovered
from stalled initial sync and admitted connections, merged concurrent/offline
edits, expired and restored relative carets, and preserved peer edits through
local Undo/Redo. Three separately transmitted keystrokes then undid and redid
as one group on every client. The final merged Unicode and CRLF bytes were
verified on disk. Receipts are under `target/editor-browser/live-room-final/`.

Chromium's focused browser safety replay passed exact CRLF/supplementary edits,
global selection and clipboard across native windows, 30,477,461-byte Blazor
source editing, a 900,006-unit line and a 2,400,000-unit row. Incremental opening,
prose editing/composition, balanced prose/code wrapping near the end of the
scaled Blazor source, font/reading-position changes and oversized input also
passed. Clipboard checks use private event payloads. Chromium composition uses
the browser protocol; these checks do not establish a real desktop IME service.

Retained Hickory differences include exact authored CRLF in source/clipboard,
balanced/folded prose projections, and global source selections across bounded
native text windows. After a peer revision, actor-local Undo translates the live
selection rather than restoring coordinates recorded before the peer edit.
Those differences do not exempt accessibility or native input from further
verification. Full open/seek/typing/scroll/resize/memory benchmarks, global
accessibility, real IME and Simple Browser's table/equation editing remain open,
as do the other required native hosts. The browser replay durations are not
editor latency or memory measurements. All `target/` artifacts are local,
disposable receipts, not a committed archive.

### Qt native accessibility and direct-edit history

The focused `--accessibility-only` replay passed on Qt 6.10.2/XCB in the mounted
Xvfb display `:1`, with `QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1`. It queries the actual
[QAccessibleTextInterface](https://doc.qt.io/qt-6/qaccessibletextinterface.html)
and editable-text interface on the component's QPlainTextEdit. Nine stock and
embedded states match in exposed role/name/value, UTF-16 text/count/caret/ranges,
word boundaries, one viewport-relative character rectangle, point-offset result
and focus/editability/readonly flags. Nine viewport PNG pairs also match exactly.
The Unicode source contains an emoji, combining accent and RTL text; accessible
replacement, two Undo commands and two Redo commands preserve exact authored
CRLF/Unicode source.

The first fixture incorrectly expected one Undo to reverse accessible replace.
Both stock and embedded Qt implement that API as separate deletion and insertion
history entries. Capturing both steps then exposed an actual difference: after
the deletion's Undo, stock collapses at the restored end, while Hickory reselected
the range. The native-change fallback now records that collapsed caret when no
keyboard/IME selection was captured. Explicit input selections retain their
existing behavior. Failed comparisons remain in `qt-accessibility-first` and
`qt-accessibility-history`.

An editing-interface pointer captured before readonly cannot write source after
the permission change: the attempted native draft is repaired, source stays
exact, and checking after editability is restored confirms the Redo branch is
preserved. The existing repair policy moves the caret to the attempted edit's
start (26 to 0 here); this is a recorded Hickory safety difference, not a claim
that denied native mutations preserve selection. The normal stock comparison
ends at readonly and does not invoke that cached-pointer write on stock.

Three transitions through a 5,000-row source retain one accessible identity and
expose accurate bounded native values (560, 625 and 560 UTF-16 units). Each value
matches stock seeded with that same window; exact full source is unchanged.
These are local window offsets, not whole-file accessible coordinates.
The restored Undo capture and the final source-tail viewport were inspected.

There is an important native limit: the tested point-offset calls return `-1`
in both controls. Qt 6.10.2's
[plain-text document layout](https://github.com/qt/qtbase/blob/v6.10.2/src/widgets/widgets/qplaintextedit.cpp#L117)
returns that sentinel from hitTest. Matching that result does not establish usable
accessibility point mapping, arbitrary Unicode geometry or screen-reader use.
This is in-process API evidence, not AT-SPI event delivery, service-driven
navigation, KDE application embedding or full accessibility acceptance.

```sh
DISPLAY=:1 QT_QPA_PLATFORM=xcb QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1 target/editor-linux/qt-rooms/hick-editor-qt-verify --accessibility-only target/editor-linux/qt-accessibility-authority
```

The full-feature Rust library and Qt fixture were rebuilt before the final replay.
Native seven-state pixel/input parity, grouped keyboard Undo/Redo (including two
replicas preserving a peer edit), composition in both wrap modes, and guarded
workspace source delivery also passed against the final build. Composition uses
Qt input-method events, not a real OS IME service. Final states, captures,
source/binary hashes, environment and focused logs are retained in
`target/editor-linux/qt-accessibility-authority`; native safety images are in
`qt-accessibility-native-authority`.

The same accessibility replay passed with the rebuilt `qt-plain` fixture and
isolated plain ffi Rust library: Markdown, collaboration and rooms are OFF, and
inspection found no replica exports. Its nine-state captures and build hashes
are retained in `target/editor-linux/qt-accessibility-plain`. No new optional
runtime dependency was added. Literate checks accompany this checkpoint; broad
regression execution and post-commit monitoring remain with the maintainer via
`just checks-status`. The full cross-platform goal stays open.

### Qt input through a real private IBus service

The new `verify_ime.py` driver passed sixteen real-service cases: cancel and
commit for stock Qt and Hickory plain/prose/code controls, once in the full Qt
build and once in the plain ffi build without Markdown, rooms or Yrs. The host
uses Qt 6.10.2/XCB, IBus 1.5.34-rc2 and an owned Xvfb display. This goes beyond the
earlier synthetic QInputMethodEvent witness: XTest server keys enter the actual
Qt IBus plugin and the stock US Simple engine/Unicode extension. The fixture
only observes delivered preedit/commit events; it never constructs one to drive
the control. Every case records its focused IBus context, enabled engine, loaded
plugin, spontaneous keys, source, source selection, native text and viewport.

The flow selects `café`, enters Ctrl+Shift+U and `20ac`, observes real `u20ac`
preedit, then cancels. A separate fresh control enters `1f41d` and commits the
bee emoji, then uses actual keyboard Undo/Redo. Each Hickory mode keeps exact
original CRLF/Unicode source and the selected source range during preedit and
cancellation. One delivered candidate commit replaces the selected range, one
Undo restores exact source and selection, and one Redo restores the candidate.
The same native editor object persists throughout. Prose and code profiles must
have additional projected rows, so they cannot pass by silently remaining plain.
The pending prose capture was inspected: native underlined `u20ac` appears in the
existing text, while the retained source receipt still contains the selected
original word. Native composition drafts can differ from authored source.

The stock comparison records intentional Hickory differences. On this Qt/IBus
runtime, cancellation removes the selected word and collapses its caret; the
stock commit requires two Undo commands. Hickory retains its private source and
selection on cancellation and groups the candidate into one source Undo action.
Each scenario starts from a fresh mounted control, so the stock cancellation
cannot change the next scenario's initial document. The raw traces retain these
observations rather than claiming stock/Hickory equality during composition.

The driver owns a private X11 display, session bus and IBus socket. Config,
cache, data and runtime directories are set before creating the session bus, so
activated helpers also use the private state. It relocates only the executable
path in the installed stock Simple component metadata. The stock panel, Unicode
extension and dconf provider are required; removing them caused earlier setup
attempts to deliver ordinary keys without preedit. Qt also requires the daemon
on PATH and its address-file protocol; inheriting a Wayland display or supplying
only IBUS_ADDRESS left its input context unconnected. Those failed setup runs
remain under `target/editor-linux/ime/qt-{first,context,address,path,extension,panel}`;
none is counted as editor acceptance. The final driver waits for actual service,
context and engine readiness, never replays a failed key sequence, and tears down
owned processes. Private helper shutdown warnings remain in the raw logs.

Reproduce with an existing extracted IBus sysroot and Xvfb executable:

```sh
/usr/bin/python3 crates/hick-editor/examples/qt/verify_ime.py target/editor-linux/qt-rooms/hick-editor-qt-verify target/editor-linux/ime/sysroot /tmp/hickory-editor-gtk-sdk/sysroot/usr/bin/Xvfb NEW_DIRECTORY
```

This machine extracted `ibus` and `gir1.2-ibus-1.0` packages with `apt-get download`
and `dpkg-deb -x` under `target/editor-linux/ime`; it performed no system package
installation. Installed ibus-data, libibus, GTK 3, Python GI, dbus-run-session,
xdotool and the Qt IBus plugin provide the other runtime dependencies. Package
versions/hashes are in `target/editor-linux/ime/packages.json`. Final full and
plain receipts are in `qt-quoted` and `qt-plain-quoted` under that directory:
eight cases each, native PNG/state pairs, incoming events, IBus context metadata,
source/build hashes, environment, command and logs. These final runs also use an
SDK directory containing spaces, checking the IBus command-line quoting. The Python driver syntax
check and the existing focused Qt composition witness also passed. Core editor
code and its runtime dependencies did not change in this checkpoint.

This establishes the scoped real IBus Unicode-entry path on X11 with server
injection, not physical keyboard delivery, Wayland, language-specific candidate
engines, composition across live peer edits, a whole KDE application, or the
GTK/browser/mobile/Apple/Windows service paths. The full goal remains active.
Broad regressions and post-commit monitoring remain with the maintainer through
`just checks-status`.

### GTK composition through the real IBus service

The shared private X11/IBus driver now mounts stock GTK and three embedded GTK
profiles (plain, balanced prose and code wrapping). Each fresh control replays
cancellation and emoji commit through XTest server keys and the installed IBus
module. File commands select, observe and close; they do not manufacture input
method events. GTK buffer insertions are recorded separately from preedit events
because projection/history repair also inserts buffer text.

The first mounted run exposed a product defect: GtkTextView deletes the selected
word before its view-level preedit signal. That deletion had already reached the
Rust source. The adapter now captures the source revision and logical selection
from its native key controller's public IM context before preparation handlers.
Native draft changes remain private. After all native commit handlers return, an
idle callback validates the captured revision and current write permission,
applies one candidate replacement and records one source history action.
Cancellation reprojects current source without restoring an obsolete revision.
Native offset mapping refuses the private draft; source selection remains the
captured logical selection. Borrowed context hooks and pending callbacks are
removed on disposal.

Executed focused checks on GTK 4.22.4:

- Full and ffi-only/plain GTK builds each passed all eight real service cases:
  stock plus three embedded modes, cancellation and commit. Exact CRLF/Unicode
  source and selection remain unchanged during preedit and cancellation. One
  Undo restores the original selected word and one Redo restores the candidate.
  The same native editor remains mounted; both wrapping profiles prove extra
  native display rows. Stock GTK cancels by deleting the selected word and needs
  two Undo commands for the candidate on this runtime; these are recorded
  differences. Pending prose/code PNGs were inspected for underlined preedit.
- Both builds passed the separate synthetic context lifecycle replay: readonly
  refusal preserves source identity and selection without adding history;
  preedit-end immediately followed by commit wins over pending cancellation;
  multiple candidate chunks before the idle boundary are retained in one Undo;
  cancellation preserves identity; private native offsets are busy; closing with
  cancellation pending leaves the retained source valid. This replay deliberately
  emits context signals and is not counted as real service evidence. It also
  caught GTK changing marks after an early commit callback; idle reconciliation
  fixed the refused candidate's collapsed selection.
- The existing focused composition, code wrapping, replica scalar/mark and
  paragraph reading/resize checks passed. Stock GTK comparison matched text,
  selection, caret geometry and pixels in nine action states.
- The modified shared driver passed all eight real Qt service cases again, and
  Python compilation passed.

Reproduce with the existing extracted SDK and a new output directory:

```sh
/usr/bin/python3 crates/hick-editor/examples/qt/verify_ime.py target/editor-linux/gtk/hick_editor_gtk_verify 'target/editor-linux/ime/sdk space' /tmp/hickory-editor-gtk-sdk/sysroot/usr/bin/Xvfb NEW_DIRECTORY --frontend gtk
DISPLAY=:1 GDK_BACKEND=x11 GSK_RENDERER=cairo target/editor-linux/gtk/hick_editor_gtk_verify --ime-lifecycle-only
```

Receipts are under `target/editor-linux/ime/gtk-final-v2`, `gtk-plain-final-v2` and
`qt-shared-gtk-driver`: source/native states, server key observations, module and
engine metadata, PNGs and driver logs. GTK build evidence includes source,
binary and library hashes. Earlier `gtk-first` (capture before a frame) and
`gtk-settled` (real source leak) failures remain for diagnosis and are excluded
from acceptance. The fixture's X11 capture path is conditional; other GDK
backends report the unsupported focused replay rather than acquiring X11 linkage.

These checks establish this Unicode-entry engine on X11, not CJK candidate
engines, Wayland, physical hardware, surrounding-text/overwrite composition,
composition across live peer edits, or the remaining Apple/Windows/mobile
platform acceptance. The full goal remains active. Broad regressions and
post-commit monitoring remain with the maintainer via `just checks-status`.

### GTK service composition during real room traffic

The real IBus driver now optionally starts the existing `simple_dev` workspace
host and two GTK processes with separate actors/event loops. The first actor
selects café and receives XTest/IBus Unicode preedit; the second authors a prefix
and suffix through native insert-at-cursor actions. In online cases, the driver
waits until the host has persisted the peer's exact bytes before checking that
the first actor still holds original source, selection and the underlined draft.
The peer sees its own edits and the rebased original selection, never candidate
preparation as a source edit or collapsed presence. In reconnect cases, the peer
suspends its room, edits offline, stays isolated until explicit resume, then
converges through the actual WebSocket transport. This is public suspend/resume
coverage; the earlier independent socket-fault replay remains separate evidence.

A later fresh run (`gtk-rooms-final`) also exposed intermittent cancellation/
reconnect selection loss. A combined prefix/suffix packet made the old single
middle patch delete the unchanged selected word, release PRIMARY and collapse
the reselected range after an ownership notification. Projection now preserves
an unchanged selected native island when both logical endpoints map, and patches
its surroundings right-first. Eight direct replica trials require the interior
never to be deleted, its native reading mark to shift correctly and Copy still
to return café. The final twelve real service/room cases passed with this fix.

The new replay exposed a collaborative history gap: Undo restored café but left
a collapsed caret. GTK now records composition selection boundaries as relative
anchors against surviving outer neighbors, associated with the actual Yrs
history item. Local Undo/Redo resolve those boundaries in current peer history;
they do not restore an old source revision or remove either peer insertion.
The peer's prefix shifts the restored selection from source 4..8 to 9..13, so
absolute-offset restoration cannot pass.

Host-side stack counting would misidentify an Undo when Yrs skips a local item
already deleted by a peer. The optional Rust collaboration engine therefore
assigns opaque history tokens, preserves them across joined transactions and
inverse items, and reports the item actually popped. Two additive native C
queries expose the stack token and last replay token; null handles return zero.
Tokens and GTK's relative selection records never enter the source or wire
protocol. Other replica history retains its existing selection policy when no
composition record exists.

Executed focused checks:

- Twelve real room/IBus cases passed: plain, balanced prose and code wrapping ×
  cancellation/commit × online peer/reconnect. Both wrapping profiles prove
  additional native display rows. All cases keep the same control objects in
  both processes, converge exact Unicode/CRLF source and relative peer carets,
  and persist the merged bytes. One local candidate Undo/Redo preserves both
  peer insertions and restores rebased selection. Cancellation adds no local
  source history. Pending prose and post-Undo PNGs were inspected.
- The final full build also passed the eight standalone stock/embedded service
  cases. The plain ffi-only build passed its eight service cases and lifecycle
  safety replay; the shared driver passed eight Qt service cases with the new
  optional history mechanism.
- `cargo test --locked -p hick-editor --features collaboration,ffi --test collaboration history_tokens_follow_joined_actions_and_actual_skipped_replay -- --exact` passed: joined actions retain identity, peer-deleted items are skipped, inverse replay keeps identity, empty replay clears it, and branching gets a new identity.
- The focused `replica_history_tokens_refuse_null_and_report_actual_replay` C-boundary test and existing `local_undo_keeps_peer_text_between_the_reverted_characters` test passed. The collaboration/ffi/Markdown WebAssembly build check passed.
- The selected-island regression passed eight fresh replicas. Stock/native
  comparison matched text, selection, caret geometry and pixels in nine states;
  paragraph reading/resize and lifecycle safety passed. The focused PRIMARY
  witness recorded zero selection loss with event boundaries in 30 stock and
  30 embedded trials; the intentionally boundary-free comparison still loses
  selections in both, so this does not claim to override ordinary native gesture
  semantics.
- Existing GTK composition and replica checks passed. The independent two-process
  room replay also passed an actual socket disconnect, offline editing, local
  history and exact persistence. This checks ordinary replica history alongside
  the new composition selection records.

The lifecycle fixture now drains the preceding simulated history/PRIMARY gesture
before starting another selection. The earlier plain failure occurred when an
old ownership-release notification was deliberately left queued across both
operations in one C++ stack; the corrected fixture still requires exact selected
source and private revision identity. The first room-driver attempts also made
two invalid observations: GTK preedit is drawn outside its text buffer, and
suspension intentionally removes peer presence. The driver now checks the latest
actual preedit signal/unchanged buffer draft, and absence of presence while
offline. The intermediate artifacts retain those failures. They are not counted
as editor acceptance. The genuine collaborative Undo selection failure remains
in `gtk-rooms-offline`; `gtk-rooms-history` and `gtk-rooms-prefix` retain subsequent
successful intermediate runs.

Reproduce using the existing IBus SDK, Xvfb and built workspace host:

```sh
/usr/bin/python3 crates/hick-editor/examples/qt/verify_ime.py target/editor-linux/gtk/hick_editor_gtk_verify 'target/editor-linux/ime/sdk space' /tmp/hickory-editor-gtk-sdk/sysroot/usr/bin/Xvfb NEW_DIRECTORY --frontend gtk --room-host target/debug/examples/simple_dev
```

Final room/native receipts are under `target/editor-linux/ime/gtk-rooms-reviewed`;
plain and Qt receipts are in `gtk-plain-island-reviewed` and `qt-tokens-reviewed`.
Artifacts include independent PIDs, engine/context observations, source and
selection states, PNGs, exact workspace bytes, build/library hashes and logs.
The optional path waits for actual host registration without replaying failed
input and tears down its owned actors and host on every exit.

This renews GTK's scoped live-peer IME evidence for the stock Unicode engine on
X11. It does not establish language-specific candidate engines, Wayland,
physical keyboards, surrounding-text/overwrite composition, or Apple/Windows
and other platform acceptance. The full goal remains active. Broad regression
and post-commit status monitoring remain with the maintainer through
`just checks-status`.

### Qt service composition through peer history and reconnect

Qt now uses the same real-room/IBus replay as GTK, with its own JSON command
fixture and public peer-caret observations. Two Qt processes join the existing
workspace host with distinct actors. The fixture explicitly resumes its room
and waits for admission before publishing readiness. Only server keys and real
IBus deliver composition; the other actor authors prefix/suffix edits through
QPlainTextEdit's native insertPlainText action. Qt exposes a peer caret here,
while GTK's branch continues to assert its complete peer selection. The shared
driver preserves that distinction rather than fabricating a Qt selection API.

The first admitted run reproduced a Qt history gap: after candidate Undo, exact
source returned but the original selected word was collapsed. During a
composition commit, Qt now captures relative selection boundaries against
surviving outer neighbors, associates before/after state with the actual local
Yrs history token immediately after replacement and before host callbacks, and
resolves that record when the corresponding item is replayed. The record also
retains the captured wrap-edge affinity. It never restores an old source
snapshot or removes a peer edit. Normal replica actions without a composition
record keep their existing selection policy. No Rust dependency or wire-format
change was needed; this uses the optional history-token ABI from the preceding
checkpoint.

Executed focused checks on Qt 6.10.2:

- Twelve real Qt room/IBus cases passed: plain, balanced prose and code wrapping ×
  cancellation/commit × online peer/reconnect. Each process keeps its mounted
  native editor. Preedit remains private while the online host persists peer
  edits, or while the peer authors its offline draft. Reconnect converges exact
  Unicode/CRLF source and relative peer carets. One local Undo preserves both
  peer insertions and restores the selected word at source 9..13 after the
  peer's prefix shifts it; one Redo restores the candidate and caret. Cancellation
  adds no local source history. Both wrapping profiles prove extra native rows.
- The final full build and ffi-only/plain Qt build each passed all eight
  standalone stock/embedded IBus cases. Markdown, collaboration and rooms remain
  disabled in the plain build. The shared GTK branch passed its eight standalone
  and twelve actual two-process room cases after the driver changes.
- Focused Qt composition and replica checks passed; they retain synthetic input
  as separate safety evidence. Stock comparison matched text, selection,
  navigation, pointer behavior and pixels in seven action states.
- Pending balanced-prose preedit and rebased post-Undo PNGs were inspected.
  Python compilation, literate reconstruction and ownership/link audits passed.

Reproduce with the built workspace host, extracted IBus SDK and Xvfb:

```sh
/usr/bin/python3 crates/hick-editor/examples/qt/verify_ime.py target/editor-linux/qt-rooms/hick-editor-qt-verify 'target/editor-linux/ime/sdk space' /tmp/hickory-editor-gtk-sdk/sysroot/usr/bin/Xvfb NEW_DIRECTORY --frontend qt --room-host target/debug/examples/simple_dev
```

Final receipts are under `target/editor-linux/ime/qt-peer-final`, `qt-peer-plain`
and `gtk-shared-qt-peer`: independent process identities, context/engine data,
native/source states, relative caret observations, PNGs, exact persisted
workspace bytes, source/binary/library hashes and logs. The first fixture run in
`qt-peer-first` omitted the room's explicit resume and never admitted a client;
it is setup failure, not editor evidence. `qt-peer-admitted` retains the genuine
collapsed-selection failure. `qt-peer-history` retains the first successful
room run before the final capture-affinity/explicit-header cleanup.

This establishes the scoped stock Unicode-entry engine on X11 with live Qt
peers and public suspend/resume reconnect. It does not establish physical input,
Wayland, language-specific candidate engines, surrounding-text/overwrite
composition, every wrap-boundary geometry case, a complete KDE application,
or Apple/Windows and other platform acceptance. The full goal remains active.
Broad regressions and post-commit status monitoring remain with the maintainer
through `just checks-status`.

### Japanese kana/kanji conversion through packaged Anthy

The Linux service replay now accepts an extracted Anthy SDK. This exercises a
language converter in addition to Simple Unicode entry: type `nihon`, observe
phonetic `にほn`/`にほん`, press Space to obtain the first conversion candidate
`日本`, then either Return to commit or Escape twice to revert conversion and
cancel. Both phonetic and converted states must keep Hickory's original source
and source selection private. Native state files and PNGs observe each stage;
no fixture manufactures an input-method event or a candidate string.

Executed focused checks with IBus-Anthy 1.5.18 and Anthy 0.4 from the distribution
packages recorded in `target/editor-linux/ime/anthy-packages.json`:

- Full Qt and GTK each passed eight stock/embedded cases plus twelve real-room
  cases. Plain, balanced prose and code wrapping cover cancellation and commit;
  room cases add online peer edits or offline editing and explicit reconnect in
  two independent processes. Exact Unicode/CRLF source, native control identity,
  peer presence and persisted bytes converge. One local candidate Undo keeps
  both peer insertions and restores the rebased selected word; Redo restores only
  the candidate. Cancellation adds no local source history.
- Qt and GTK builds without Markdown, Yrs or rooms each passed their eight
  standalone cases. That gives 56 final Japanese cases across the four builds.
  Both SDK paths contain spaces in the final runs.
- The original Simple engine also passed its eight standalone and twelve Qt
  room cases using the modified shared driver. Its original widget-key delivery
  assertion remains in force.
- Phonetic, converted and committed prose captures were inspected in Qt, along
  with GTK converted preedit and post-reconnect Undo captures. Source remains
  café during both preedit stages even though the native control displays the
  candidate. Both stock controls delete their selected word on cancellation and
  need two Undo commands for commit on this runtime; Hickory intentionally keeps
  the source selection on cancellation and groups its candidate into one Undo.

Anthy consumes ordinary keys before Qt emits widget key events. The initial
Japanese cancellation witness therefore failed its old widget-key assertion
after successfully converting and cancelling. A passive `xinput test-xi2 --root`
observer now records raw keys only on the owned Xvfb display. Readiness includes
an observed Shift probe before any editor mounts. Every Japanese case requires
its raw counter to advance, while retaining the separate widget trace. Final Qt
cancellation cases record eight raw presses and zero widget presses; GTK records
eight of each. This is a verified toolkit-routing difference, not missing input
or a substitute synthesized composition event.

The harness extracts `ibus-anthy`, Anthy libraries/data, GI metadata and `xinput`
with `apt-get download`/`dpkg-deb -x`; it installs no system package or desktop
configuration. The launcher runs the original packaged Python entry point as
`__main__`, relocates installation paths, sets Hiragana through normal in-memory
GSettings preferences, and redirects dictionary paths through public settings
and Anthy's config API. Engine/conversion code and dictionaries are unmodified.
Legacy Anthy's `~/.anthy` writes are confined by bubblewrap: HOME is unchanged,
the engine sees a private user directory, source is read-only and its receipt
folder is writable. Final checks found no matching editor, Anthy executor or
raw observer processes, and the desktop `/home/ai/.anthy` remained absent.

Early artifacts under `anthy-{first,logged,factory,main,dictionary,hiragana}`
retain setup/witness failures: factory activation, the Python entry-point import
cycle, missing default-prefix dictionaries, Latin default mode, and the invalid
widget-key assertion. These are not counted as editor acceptance. Explicit
factory readiness, the packaged entry-point mode, direct dictionary relocation,
Hiragana preference and raw-input observation resolve those respective issues.
The runtime still logs missing EN compose-resource warnings; these checks do
not establish dead-key composition. No application code change was needed in
this checkpoint.

Reproduce with an extracted SDK (including `xinput`), existing IBus SDK, Xvfb,
workspace host and bubblewrap:

```sh
/usr/bin/python3 crates/hick-editor/examples/qt/verify_ime.py target/editor-linux/qt-rooms/hick-editor-qt-verify 'target/editor-linux/ime/sdk space' /tmp/hickory-editor-gtk-sdk/sysroot/usr/bin/Xvfb NEW_DIRECTORY --frontend qt --anthy 'target/editor-linux/ime/anthy SDK space' --room-host target/debug/examples/simple_dev
```

Use `--frontend gtk` and its verifier for GTK; omit `--room-host` for plain
builds. Final receipts live under `target/editor-linux/ime/anthy-qt-final`,
`anthy-gtk-final`, `anthy-qt-plain` and `anthy-gtk-plain`. They retain package and
source/binary hashes, raw input, engine logs, native/source states, PNGs, private
profile data and exact persisted workspaces. The control run is in
`anthy-simple-control`. Python compilation, reconstruction and editorial audit
passed. The initial audit table above is explicitly historical; later receipts
supersede individual initial failures without shrinking the acceptance scope.

This proves the selected Japanese conversion/cancel/commit and peer flows on
X11, not every candidate-list interaction, multi-segment/reconversion behavior,
dead keys, Wayland, hardware input or remaining platform behavior. SwiftUI
macOS/iOS and Windows runtime evidence is still missing on this host; remaining
rich/performance/native acceptance across the required platforms stays open.
The full goal remains active. Broad regressions and post-commit monitoring remain
with the maintainer via `just checks-status`.

### KDE application embedding and native caret status

Built the actual `apps/linux-simple` KMainWindow application in the isolated
`target/editor-linux/kde-native` prefix with the shared Rust library and Qt
native source editor enabled. This uses KDE Frameworks 6.24.0, Qt/WebEngine
6.10.2 and the extracted QtWebSockets SDK. The generated compile flags include
native source, Markdown, KaTeX and room support; this run selects standalone
editing, not a live room. The staged application links its own `libhick_editor.so`.

The focused native smoke found a workspace integration bug: Ctrl+End moved the
Qt editor to EOF while the footer remained at line 1. The scoped pre-fix failure
is retained in `smoke-caret-scoped-before`. The bridge now coalesces native
selection signals until Qt finishes its handler, then emits logical UTF-16
source selection with the delivered snapshot and current revision. A weak
editor reference and pane identity reject replaced or closed editors. The
workspace also checks the current source, revision, lease and both endpoint
boundaries. Observation changes only the caret and publication, including for
readonly buffers; it does not grant write permission or dirty the document.

Executed focused checks:

- Nine `DesktopSourceSelection.test.ts` tests passed: caret publication without
  text/dirty/readonly mutation, duplicate suppression, stale revision/source
  rejection, and invalid, fractional, nonfinite, split-surrogate and split-CRLF
  endpoints.
- Web TypeScript checking, the isolated Vite build and native CMake build/install
  passed. The first Vite invocation used the repository root and failed to find
  `index.html`; rebuilding from `apps/web` resolved that invocation error.
- `HICKORY_RUST_EDITOR=1` with `HICKORY_LINUX_TEST_BINARY` pointing at the isolated
  app passed the focused native branch of `scripts/test-simple-linux.mjs`.
  The final run used a private D-Bus session and XDG profile on Xvfb/X11.
  Real X11 mouse/keyboard input opened the native editor with its containing
  file tree, navigated the 30,477,708-byte scaled Blazor fixture to line 815234,
  observed Col 1 before typing, typed `x` and saved exactly 30,477,709 bytes.
  Every original byte, including CRLF, remained unchanged. Undo stayed a draft
  until Save, then restored the exact original bytes; Redo and Save restored
  the exact edited bytes. A canceled asynchronous native open still refused
  its old request and admitted a replacement with the same pane ID.
- Native window captures were inspected, including the file tree, Qt child
  editor, EOF caret and Saved status. Receipts, workspace, logs and PNGs are
  retained in `target/editor-linux/kde-native/smoke-final`; earlier after-fix
  runs are in `smoke-caret-after` and `smoke-history`. Portal/PipeWire/wallet
  warnings are retained in the isolated session log.

To repeat, set `DISPLAY`, the extracted QtWebSockets `LD_LIBRARY_PATH`,
`HICKORY_RUST_EDITOR=1`, `HICKORY_LINUX_TEST_BINARY` and a fresh
`HICKORY_LINUX_TEST_ARTIFACTS` directory. Set private XDG config/cache/data/runtime
paths before `dbus-run-session -- node scripts/test-simple-linux.mjs` so activated
session helpers inherit them too. Native captures require Pillow's X11 ImageGrab.

This supersedes the untested KDE application-embedding gap only for this
standalone navigation/edit/save/history/canceled-open flow. It does not establish
KDE room integration, clipboard, full native accessibility, Wayland, all rich
content or remaining performance behavior. Apple/Windows runtime evidence and
the full cross-platform goal remain open. Broad regressions and post-commit
monitoring remain with the maintainer via `just checks-status`.

### KDE native clipboard and generated-source guards

Extended the actual KDE application's native smoke beyond navigation/history.
Through the file tree, select `clipboard.txt`, use native Ctrl+A/Ctrl+C, select
`sibling.txt`, then Ctrl+A/Ctrl+V and Save. The source contains accented text,
a supplementary emoji, Greek and CRLF. The saved destination must exactly equal
those UTF-8 bytes. Cut must leave disk unchanged until Save; saving the empty
draft and then Undo/Save must restore the full original clipboard text.

The generated-file branch waits for the visible Read-only status, then attempts
Paste, Cut, typing and Save. It copies that pane back into the writable sibling
and checks its saved content. This checks the actual native draft as well as
unchanged generated-file disk bytes: a transient forbidden edit followed by a
refused Save cannot pass merely because disk stayed intact. The clipboard
fixture and large-file saved edit must also remain unchanged across tab changes.

Executed the focused native branch against the same isolated KDE build from the
previous checkpoint, with real X11 pointer/keyboard input and private D-Bus/XDG
state. `smoke-clipboard-final` passed the full sequence; its receipt records
`unicodeClipboard`, `cutUndo` and `generatedReadonlyClipboard`. The final
`smoke-clipboard-guard` run also includes the explicit Read-only status wait.
Native pasted-text and generated-selection screenshots were inspected: the
Unicode source is readable and the guarded pane reports Read-only. No product
change was needed for these interactions.

The first `smoke-clipboard` run failed its final expected bytes after performing
the guarded flow correctly. Its writable destination had become CRLF, so pasting
the generated LF text adopted CRLF. The expectation now requires
`Generated source\r\n` in the destination and the unchanged
`Generated source\n` in the generated original. This is the existing
source-editor paste convention, not source corruption or an ignored failure.
The later successful run retains both exact file comparisons. This supplements
earlier component clipboard checks; it is not a new stock-control comparison,
PRIMARY-selection, external-process clipboard, rich clipboard or Wayland claim.
KDE rooms, full accessibility and remaining platform acceptance remain open.
Broad regressions and post-commit monitoring stay with the maintainer through
`just checks-status`.

### KDE workspace live room with an independent Qt editor

Added the focused `--native-room-only` branch to the maintained Linux application
smoke. Both `HICKORY_RUST_EDITOR=1` and `HICKORY_RUST_ROOM=1` are required. The
actual KDE workspace opens a small literate `room.md`; a separate room-enabled
Qt verifier mounts a native editor as another client of that document's real
WebSocket room. Its existing `--ime-room-client` command protocol supplies
snapshots and explicit suspend/resume; this check does not synthesize IME.
`HICKORY_LINUX_TEST_QT_PEER` can select that verifier build. The KDE application
and Qt peer use different actor identities and independent processes.

The initial attempt to open a second complete KDE workspace was refused with
“That workspace is already open in another window.” This is the host's existing
single-workspace-window policy, not a failed room admission. `room-first` retains
that failed setup. The final check preserves the policy and tests two real
editor instances: one embedded in the KDE application and one native component
client. It does not claim two complete workspace windows are supported.

Executed the focused branch on Xvfb/X11 with private D-Bus and XDG state, using
the previously staged native-enabled KDE build and Qt room verifier:

- KDE inserts `A`, the peer inserts `B`, then KDE Undo removes only `A`.
  The workspace room event stream, peer source snapshot and disk must agree at
  every phase, and the workspace must confirm Live room · saved.
- Hide the workspace room tab by opening `sibling.txt`; the peer inserts `C`.
  Reopen `room.md` and Redo the local `A`. The native pane ID must stay the same
  and source revisions must remain contiguous; peer text and local history
  survive the tab transition.
- Suspend the peer room and assert Offline. Its native `D` edit remains only
  in its draft, while KDE inserts and persists `E`. A second peer snapshot must
  still exclude `E`. Resume, require both drafts and disk to converge, and
  require the peer to confirm Synced. KDE Undo/Redo of `E` must preserve the
  peer's `D`. Peer key traces require actual spontaneous window-system input.
- Native connected and reconnected captures were inspected. The KDE screenshot
  includes the Qt child editor, a green peer caret at the peer's end position,
  the source-level workspace caret and Live room · saved status. This is a
  visual presence observation, not a full presence geometry/accessibility test.

`room-peer-before` passed the initial edit/hidden-tab flow; `room-reconnect`
passed the added offline flow. The final `room-final` run adds explicit pane-ID,
revision sequence, Synced and spontaneous-key assertions. These directories
under `target/editor-linux/kde-native` retain event traces, peer command/state
receipts, source workspaces, application/peer logs and native captures. Cleanup
reaps the peer even if retaining the final workspace trace fails. No product
change was needed for these selected room interactions.

Reproduce with the same isolated native build, extracted QtWebSockets runtime,
X11 display, private XDG paths set before `dbus-run-session`, and a fresh
artifact directory, as in the preceding KDE receipts, adding
`HICKORY_RUST_ROOM=1` and `--native-room-only` to the Node invocation.
This closes the KDE embedding evidence gap for these room-edit, hidden-tab,
local-history and explicit suspend/resume flows. Abrupt/silent network faults
still have component-level rather than KDE application evidence. Full native
accessibility, remaining rich/performance acceptance and Apple/Windows host
checks remain open. The complete cross-platform goal remains active. Broad
regressions and post-commit monitoring remain with the maintainer through
`just checks-status`.

### Qt large-file measurements and Unicode shaping

The Qt verifier now accepts `--benchmark UTF8_FILE NEW_DIRECTORY`. Each fresh
process reads one file, mounts the actual embedded widget, then measures
head/tail seeks, tail key insertion, tail-to-head scrolling and resize between
800×500 and 560×360 with synchronous native layout/painting.
The JSON keeps every sample and nearest-rank p50/p95/max. Open and file-read
times have one observation; the other operations have twenty. Verification
outside the timed interval checks the inserted source-tail byte, exact source
restoration after Undo, retained source selection and bounded native text.

The first oversized Unicode run exceeded its 90-second limit. A stopped
debugger run showed the main thread inside FreeType/PNG color-glyph loading
through Qt's text shaping during a keypress. The previous fixed native window
could contain 32,768 units of that line. Unwrapped oversized rows now retain
four viewport widths of text with a 1,024-unit floor, under the existing
32,768-unit ceiling. Caret centering and horizontal overlap use the same budget.
The source and history remain in Rust. A stronger test also exposed a lost
typing group after deferred display repair; repairs now preserve the group
current at dispatch while retaining their generation check.

Final measurements used a CMake **Release** Qt host, the release Rust library,
Qt 6.10.2, X11/Xvfb and unwrapped text. Each row used a fresh process on the
shared Linux host. Values below are milliseconds; open is one observation,
and seek/type/scroll/resize are p95 of twenty samples.

| Workload (source bytes) | Open | Seek | Type | Scroll | Resize | RSS mounted / peak MiB |
|---|---:|---:|---:|---:|---:|---:|
| Blazor README (238,105) | 21.42 | 2.56 | 0.94 | 2.09 | 2.72 | 136.38 / 137.41 |
| Blazor ×128 (30,477,440) | 50.07 | 2.80 | 0.83 | 2.09 | 2.72 | 189.77 / 190.29 |
| 1M CRLF rows (16,000,000) | 68.63 | 17.44 | 3.55 | 17.22 | 23.13 | 164.09 / 164.70 |
| One Unicode row (15,000,000) | 126.32 | 24.55 | 25.66 | 49.94 | 34.35 | 162.19 / 162.96 |

The many-line input repeats `row café 🐝\r\n` one million times. The oversized
row repeats `café 🐝 é ` one million times, retaining the combining accent.
Scaled input repeats the actual tracked Blazor README bytes 128 times. Receipts,
input hashes, samples and screenshots are in
`target/editor-linux/qt-final-measurements/`. Earlier diagnostic runs under
`benchmarks-qt/` and `benchmarks-qt-release/` are separate observations, not
additional samples for the final table. The initial timeout used the original
default CMake fixture build, so it is not a controlled Release-to-Release ratio.

RSS is the whole process, including Qt, graphics/font caches, the retained
original input used for verification and the Rust buffer. Baselines were about
124 MiB; JSON records baseline, mounted, final and process high-water RSS.
These numbers are not editor-only allocation counts. Files may be in the OS
cache, background host load is uncontrolled, and the measurements do not set a
release latency budget. Scrolling uses source rows for the first three files
and the global horizontal source scrollbar for the single oversized row.

`--unicode-window-only` passed exact three-key edits and single-step Undo at
the head, middle and tail of a Unicode line while limiting native shaping
work. The final horizontal/drag, composition, oversized-input, grouped-history,
workspace-source, wrapping and native pixel-comparison replays also passed.
QtTest delivers control key events; physical keyboard/OS IME delivery is a
separate check. Wrapped/rich-analysis timing, memory under collaboration,
steady wheel scrolling and the KDE application's embedding remain open, as do
equivalent GTK/browser and remaining host measurements.

### Qt steady wheel replay and a smaller Unicode shaping window

The Qt verifier's `--benchmark-wheel UTF8_FILE NEW_DIRECTORY` mode extends the
existing focused benchmark with 128 forward and 128 reverse updates delivered
to the mounted native viewport. Multi-line source uses vertical wheel angle
deltas; an oversized single row uses horizontal pixel deltas. Each measured
sample includes toolkit event handling, synchronous layout and a widget grab.
Checks outside timing require monotonic source scrolling away from a boundary,
unchanged logical selection, bounded native text, exact source bytes and return
to the original reading position. Forward and returned captures are retained.
This does not measure physical input delivery, compositor presentation or an
independently paced 60 Hz stream.

The initial Unicode run failed an overly strict assertion on its final reverse
tick: `before=0 after=0`, tick 127. Surrogate-boundary snapping had already
returned to the source start. The diagnostic is retained in
`qt-wheel-unicode-diagnostic`; the initial four-workload run is in
`qt-wheel-measurements`. The corrected witness permits and counts updates
clamped at the minimum, but still refuses interior stalls and wrong-direction
movement. The final Unicode run records one clamped update; other files record
none. Horizontal source position is measured in UTF-16 units; converting pixel
deltas and snapping scalar boundaries is not pixel-identical to stock Qt.

A fresh Release process per workload then passed the full wheel replay with the
previous 1,024-unit minimum window. Values below are milliseconds; p95 uses 128
samples per direction. RSS is whole-process high-water memory, including Qt,
font/graphics caches, verification input and the Rust source.

| Source bytes | Forward p95 | Reverse p95 | Maximum event/layout/capture | Peak RSS MiB |
|---|---:|---:|---:|---:|
| Blazor README, 238,105 | 2.39 | 2.34 | 2.62 | 136.94 |
| Blazor ×128, 30,477,440 | 2.48 | 2.43 | 3.46 | 190.05 |
| 1M CRLF rows, 16,000,000 | 7.04 | 6.36 | 21.98 | 164.98 |
| One Unicode row, 15,000,000 | 18.77 | 49.48 | 49.76 | 162.86 |

All vertical replays reached source row 384 and returned to zero. The Unicode
replay reached UTF-16 column 3822 and returned to zero while retaining source
selection at zero. Receipts, all timing samples, source/binary hashes, commands
and screenshots are in `target/editor-linux/qt-wheel-final`.

The Unicode result still showed excessive shaping cost. Reduced the minimum
unwrapped oversized-row window to 512 UTF-16 units while retaining the existing
four-viewport-width budget, 32,768 ceiling, quarter-window overlap and wrapped
policy. On the same Release configuration and Unicode input, a fresh process
passed the replay with a maximum 512-unit native window. Forward/reverse wheel
p95 became 9.92/24.56 ms (maximum 25.18 ms). Typing p95 became 12.57 ms versus
26.08 ms in the preceding baseline; endpoint scroll p95 became 24.27 ms.
Those are observed samples on an uncontrolled shared host, not a universal
latency guarantee or a claim of smooth 60 Hz rendering. Evidence is in
`qt-wheel-unicode-512` and its build hashes are retained with
`qt-wheel-512-safety`.

Focused `--unicode-window-only`, `--horizontal-only`, `--large-input-only`,
`--key-undo-only` and `--composition-only` checks passed after the change.
They cover distant Unicode edits with exact Undo, horizontal panning and drag,
oversized native input, grouped source/replica history and composition selection
safety. Returned Unicode and forward-scrolled native captures were inspected.
No broad regression was run. Wrapped/rich-analysis interference, KDE wheel
embedding and corresponding GTK/browser/mobile measurements remain open, along
with Apple/Windows host acceptance. The complete goal remains active; monitor
post-commit checks yourself with `just checks-status`.

- [Engineer-first dogfooding readiness](engineer-first-readiness.md).
<book:include file="engineer-first-readiness.md" />

For: reviewers distinguishing executed witnesses from retained requirements and historical verification claims.

Seventeen focused witnesses passed against the integrated generated source on 2026-10-25: eight Rust checks and nine Vitest assertions. Each invocation was required to execute exactly one named passing case. Other cases in the same frontend file were skipped, not reported as covered.

| Witness | Requirement | Source |
|---|---|---|
| `closure_constructs_atomic_endpoints_and_can_be_reorganized` | `literate-projects/markdown-constructs-the-complete-project.md` | [project.rs](../mechanisms/crates/hick-lang/tests/project.rs.md#output-005c1e9344c7) |
| `refuses_unordered_transforms_hidden_inputs_and_processes` | `literate-projects/markdown-constructs-the-complete-project.md` | [project.rs](../mechanisms/crates/hick-lang/tests/project.rs.md#output-005c1e9344c7) |
| `inventory_checks_binary_modes_symlinks_and_portable_paths` | `literate-projects/complete-inventory-is-byte-exact.md` | [project.rs](../mechanisms/crates/hick-lang/tests/project.rs.md#output-005c1e9344c7) |
| `patch_preserves_bom_crlf_unicode_and_untouched_origins` | `literate-projects/replay-is-exact-and-atomic.md` | [project.rs](../mechanisms/crates/hick-lang/tests/project.rs.md#output-005c1e9344c7) |
| `newline_markers_add_delete_rename_and_failure_are_atomic` | `literate-projects/replay-is-exact-and-atomic.md` | [project.rs](../mechanisms/crates/hick-lang/tests/project.rs.md#output-005c1e9344c7) |
| `maps_edit_within_one_span` | `execution/output-lineage-round-trips-byte-for-byte.md` | [lib.rs](../mechanisms/crates/hickory-lineage/src/lib.rs.md#output-bc43b0352ff3) |
| `rejects_synthetic_overlap_with_offending_range` | `execution/output-lineage-round-trips-byte-for-byte.md` | [lib.rs](../mechanisms/crates/hickory-lineage/src/lib.rs.md#output-bc43b0352ff3) |
| `parse_text_content_with_special_chars` | `language/prefix-only-parsing-no-escaping.md` | [tests.rs](../mechanisms/crates/hick-lang/src/lib/tests/tests.rs.md#output-e91f067d75eb) |
| `waits for an unfinished recovery write and never rewrites explicitly discarded work` | `authoring/unsaved-work-survives-closing-the-app.md` | [drafts.lifecycle.test.tsx](../guarantees/authoring/unsaved-work-survives-closing-the-app/contract.md#output-06cfd4483cf0) |
| `keeps an inactive view open when its attempted Save fails` | `authoring/unsaved-work-survives-closing-the-app.md` | useUnsavedLifecycle.test.tsx |
| `serializes overlapping saves so each diff sees the previous result` | `authoring/an-output-edit-lands-in-its-document.md` | outputSave.test.ts |
| `does not discard generated edits typed while an earlier save is settling` | `authoring/an-output-edit-lands-in-its-document.md` | outputSave.test.ts |
| `installs a missing debugger and resumes without another click` | `debugging/a-missing-debugger-is-a-button.md` | [DebugStrip.test.tsx](../mechanisms/apps/web/src/debug/DebugStrip.tsx.md#output-1063c352c210) |
| `does not start a session after setup is dismissed` | `debugging/a-missing-debugger-is-a-button.md` | [DebugStrip.test.tsx](../mechanisms/apps/web/src/debug/DebugStrip.tsx.md#output-1063c352c210) |
| `preserves Unicode source coordinates, duplicate passages and omitted ranges while pins bypass folds` | `agent/expanded-reading-projection.md` | [contextProjection.test.ts](../guarantees/agent/expanded-reading-projection/contract.md#output-cd54a8e364bd) |
| `retains fold intent across editor unmounts and refuses stale source coordinates` | `agent/expanded-reading-projection.md` | [contextProjection.test.ts](../guarantees/agent/expanded-reading-projection/contract.md#output-cd54a8e364bd) |
| `disables both buttons while the document's run is in flight` | `editor-intelligence/the-toolbar-uses-words-an-ide-user-knows.md` | workspaceTabs.test.tsx |

Exact commands, observed output and cited-source hashes are retained in the outer focused-results.json record. Cited-file hashes are not a complete transitive source/environment closure. Frontend checks used the integrated source with already installed local dependencies; temporary links and cache files were cleaned up.

### GTK painted large-file measurements

The [GTK verifier](../mechanisms/crates/hick-editor/gtk-host.md) now accepts
`--benchmark UTF8_FILE NEW_DIRECTORY`. The Release build uses the same four
input files and SHA-256 identities as the Qt measurement above. The final runs
used `DISPLAY=:1 GDK_BACKEND=x11`; commands, statuses and input hashes are in
`target/editor-linux/gtk-final-measurements/runs.json`. Every case exited zero.
Each case retains `benchmark.ini` with raw samples, nearest-rank summaries,
process RSS and a final `viewport.png`. `source-and-binaries.json` records source
and binary hashes and `CMakeCache.txt` retains the build configuration. The
Blazor viewport was visually inspected. These local artifacts are disposable.

Each timed operation waits for GTK's next `after-paint` and captures the native
text-view texture. Open is one mount/frame/capture observation; each other column
is p95 of twenty operations. Seek alternates source head and tail (the first head
reveal may already be visible), typing inserts at the source tail, and resize
alternates 560×360 and 800×500 with checked allocations. Multiple-row inputs
scroll the global source-row adjustment from tail to head. The single Unicode
line instead scrolls the mounted slice horizontally to its left edge: this is
not a full-source horizontal scrollbar measurement. Byte equality after typing,
Undo and resize and the 32,768-native-scalar ceiling are checked outside timing.

| Input | Source bytes | Open ms | Seek p95 ms | Typing p95 ms | Scroll p95 ms | Resize p95 ms | Mounted / peak RSS MiB |
|---|---:|---:|---:|---:|---:|---:|---:|
| Actual Blazor README | 238,105 | 173.537 | 21.261 | 19.699 | 24.925 | 32.628 | 208.61 / 245.78 |
| Blazor repeated 128 times | 30,477,440 | 191.632 | 17.978 | 19.253 | 23.833 | 32.528 | 270.31 / 336.25 |
| One million CRLF rows | 16,000,000 | 217.633 | 18.672 | 18.957 | 22.529 | 32.984 | 246.84 / 268.32 |
| Oversized Unicode line | 15,000,000 | 299.561 | 77.349 | 47.274 | 28.048 | 67.639 | 248.45 / 299.90 |

The first benchmark attempt in `target/editor-linux/gtk-measurements/` failed
three cases during resize capture; its Unicode case passed. A diagnostic replay
in `gtk-benchmark-debug` localized the first failure to resize, after open,
seek, typing and scrolling completed. A GTK frame notification can arrive before
X11 acknowledges `gtk_window_set_default_size`. The benchmark now waits for the
requested editor allocation before requesting the measured painted frame; a
five-second deadline refuses missing allocation or painting. The corrected
Blazor diagnostic and all four final cases passed without capture retries or
suppressed render failures. This changed the verifier, not the GTK editor.

The final binary also passed `--native-parity-only` with nine retained stock/Rust
PNG/state pairs, `--composition-only` and `--wrap-only`; commands and exit codes
are in `safety-results.json` beside their logs. These are focused checks, not a
broad regression run. Generation, source/output check and editorial audit must
also pass before committing the maintained verifier and generated output.

Frame scheduling and texture download are included here; Qt's synchronous
paint/capture costs are a different protocol. The software display, warm caches
and shared machine load are uncontrolled. RSS includes the retained fixture,
GTK, fonts, renderer and allocator; it is not editor-only memory. These runs use
unwrapped plain text and do not establish rich-feature interference, balanced
prose, real input/IME/accessibility latency, collaboration memory or steady
wheel scrolling. The remaining cross-host requirements above stay open.

### GTK real X11 wheel input and painted-frame readiness

Added `--benchmark-wheel UTF8_FILE NEW_DIRECTORY` to the GTK verifier. Unlike
the endpoint adjustment benchmark, this sends actual X11 wheel-button input
through `xdotool` to the mounted native window. A passive capture controller
requires GTK to observe a GDK scroll event for every update. Each direction has
128 samples. Movement must be monotonic away from a boundary, preserve the
source selection (collapsed at source zero in this run), remain within 32,768
native scalars and leave every source byte unchanged. Reversal must return to
the reading origin. Source rows use exact equality; the native horizontal
adjustment permits less than one millionth of a pixel of rounding residue.

The initial Blazor run in `gtk-wheel-first` failed while capturing a native
subtree. `gtk-wheel-diagnostic` localized that failure to forward wheel tick
40 at a source-window boundary. A queued rebase can invalidate GTK's cached
subtree after an after-paint notification. The benchmark now keeps timing the
same operation through another painted frame until a current render node exists,
under the existing five-second deadline. Other capture callers still require a
scene immediately; a permanently absent benchmark scene fails. The following
`gtk-wheel-framed` Blazor run passed all 256 real wheel events and returned to
source row zero. This is a verifier synchronization change, not a product fix.

Final focused runs used GTK 4.22.4, CMake Release and Xvfb/X11. Three files passed
in `target/editor-linux/gtk-wheel-final`. The Unicode case there reached the
final equality check with a residual fractional pixel value and failed exact
comparison. Its corrected run in `gtk-wheel-unicode-return` passed with an
observed residual of `3.4106051316484809e-13` pixels. The final receipt retains
that returned value; this tolerance does not permit a visible shift. The
original failed receipt/logs are retained, not counted as passing.

| Input bytes | Forward p95 ms | Reverse p95 ms | Maximum ms | GTK parent peak RSS MiB |
|---|---:|---:|---:|---:|
| Blazor README, 238,105 | 36.53 | 60.82 | 68.01 | 247.92 |
| Blazor ×128, 30,477,440 | 45.17 | 61.16 | 72.67 | 338.43 |
| 1M CRLF rows, 16,000,000 | 37.83 | 59.88 | 75.36 | 271.67 |
| Unicode row, 15,000,000 | 37.91 | 45.61 | 55.23 | 300.46 |

Each run observed exactly 256 GDK scroll events. Vertical input reached source
row 504, crossing multiple native windows, and returned to zero. The Unicode
run reached horizontal pixel position 10901.6357 within its mounted slice and
returned to its origin. Maximum native scalar counts were 9236, 9236, 2112 and
22342 respectively. Blazor forward-scrolled and Unicode returned captures were
inspected. All four checks also execute the existing focused open/seek/type/
Undo/resize source-safety assertions before wheel replay.

Times include the external `xdotool` dispatch process, GTK frame-clock waiting,
any additional frame required after rebasing, and offscreen viewport capture.
They are not comparable to Qt's toolkit-only wheel sample or proof of smooth
60 Hz delivery. RSS is the GTK parent's whole-process peak and excludes the
transient input child. Shared-host load and cache state are uncontrolled.
`accepted-runs.json` maps the three passing original receipts and corrected
Unicode receipt; build/source hashes distinguish the original and corrected
verifiers. Commands, complete samples, counts, source hashes, logs and PNGs stay
in those artifact directories.

This adds real wheel delivery evidence on X11 for vertical native-window
transitions and horizontal movement inside a slice. Full-source horizontal
traversal of an oversized GTK line remains unverified and is not implemented
by this native-slice adjustment. Directed-range wheel selection, wrapped/rich
interference, Wayland and remaining platform/host acceptance stay open. The
complete goal remains active. Broad regressions and post-commit monitoring stay
with the maintainer through `just checks-status`.

### GTK full-source horizontal traversal with bounded native text

The GTK component now exposes `editor_source_columns` for the visible oversized
unwrapped row. Its range covers that whole row in UTF-16 source units. A bottom
scrollbar labelled Horizontal source position replaces the native slice's
horizontal rail only for those rows; ordinary rows keep GTK's pixel scrollbar.
Panning preserves directed source selection, including off-screen endpoints,
and reloads a four-viewport-width window with a 512-unit floor and overlap.
Native GTK still processes wheel speed and pixel deltas; the adapter mirrors the
visible source glyph and rebases near the native slice's edges. Source bytes,
Undo and write authority remain independent of this display state.

The focused `--horizontal-source-only NEW_DIRECTORY` witness passed in the full
and plain builds. The latter links the FFI-only Rust archive with GTK Markdown,
collaboration and rooms all OFF. The full build additionally checks a replica
peer prefix. Executed assertions cover:

- A source adjustment spanning a 95,000-unit row, with head/middle/tail native
  captures. The middle emoji is at the painted reading edge, not merely somewhere
  in the mounted slice. Native text stays at most 1024 scalars in this fixture.
- A directed 9→3 source selection surviving every pan, a split-surrogate column
  request normalizing from 40001 to 40000, exact original bytes, typing after the
  distant emoji, and Undo restoring both bytes and caret.
- Resize preserving the painted reading glyph; wrap/unwrap retaining its source
  reading region; readonly navigation retaining permission; leaving the giant
  row restoring the ordinary horizontal range and zero native pixel offset.
- A real Yrs update adding `Peer ` before a panned row. The reading source column
  moves from 40000 to 40005 while the same emoji remains at the painted edge.
- A pure RTL row whose native visual head is on the right. A 60-pixel native pan
  remains effective (545→485), rather than being pulled back by head correction.
  This is a scoped movement check, not complete mixed-bidi acceptance.

Several failures strengthened the implementation. The first wrap transition
returned to source column 39746: a 512-unit unwrapped slice could fit entirely
inside the wrapped viewport, leaving insufficient content around the reading
mark. Mode changes now reload the appropriate bounded context and preserve that
mark; the final fixture returns to the nearby display-line start at 39988.
The initial native-wheel round trip returned one character from source zero.
Tracking accumulated native pixel travel across rebases reconciles the known
LTR source head without loosening the exact source-coordinate assertion. That
reference is revision-bound and invalidated on jumps, resize and wrapping.
The first RTL check then caught inappropriate head reconciliation. Pango must
identify an LTR base direction in a bounded prefix before the reference is
admitted; RTL/neutral prefixes retain native movement without it.

Final traversal captures/logs are in `target/editor-linux/gtk-horizontal-direction-final`
and `gtk-horizontal-plain-direction-final`. Earlier diagnostic artifacts retain
the failed cases under `gtk-horizontal-wrap*`, `gtk-horizontal-final/unicode`
and `gtk-horizontal-rtl*`. `gtk-horizontal-accepted` records focused passing
composition, oversized input, native/code wrapping and native-parity checks;
its final-build hashes distinguish the final full and plain binaries. Native
middle/tail widget captures and the RTL pan capture were visually inspected.
The new scrollbar has a native accessible label; this run does not establish
screen-reader interaction with it.

The final `--benchmark-wheel` run on the same 15,000,000-byte Unicode file now
uses **source columns**, not the old slice-local adjustment. It observed 256
real GDK wheel events, reached column 1484 across multiple 512-unit windows,
and returned exactly to column zero. Source and selection checks passed, with
a maximum 466 native scalars. It also exercised full-source tail seek, typing,
Undo, tail-to-head scrolling and resize. Receipts and captures are in
`target/editor-linux/gtk-horizontal-wheel-final`. On this shared Linux host,
p95 seek/type/scroll/resize were 19.61/19.25/22.79/32.54 ms. Forward/reverse wheel
p95 were 45.95/60.83 ms including `xdotool` dispatch, GTK frame waiting and
capture; peak parent RSS was 263.19 MiB. These are observations, not a 60 Hz
rendering or universal latency guarantee. The earlier `gtk-horizontal-wheel-reference`
run also passed the exact return check before the final direction guard.

This supersedes the previous missing full-source horizontal traversal for the
selected GTK scrollbar, native-wheel, selection/history and peer-prefix flows.
Neutral/mixed-bidi round trips, giant-line service IME, rich-preview interference,
Wayland and remaining cross-platform/host acceptance remain open. The complete
goal remains active. Broad regressions and post-commit monitoring remain with
the maintainer through `just checks-status`.

### GTK real service IME on an oversized Unicode row

Extended the existing private IBus replay with GTK `--wide-only` profiles for
stock GtkTextView and the Rust-backed control. The fixture is 165,109 UTF-8
bytes. Its Greek/emoji prefix occupies 60,000 UTF-16 units but only 45,000 GTK
scalars. Both controls select the same `café` at source range 60004–60008;
source assertions and replacements now use UTF-16 slicing rather than Python
character indices. The driver also verifies that the declared source range
actually selects that word.

During real service preedit, request source column 90000 and resize the existing
window from width 320 to 640. The Rust source and selection must remain unchanged,
and the same native control and composing text buffer must survive the resize.
After cancellation or commit, require the deferred pan to finish. The initial
assertion checked only the changed scrollbar value, which was insufficient:
the thumb moves before the deferred display operation. The final fixture uses
uniquely numbered tail blocks. The driver finds the actual native slice in the
source, converts its address to UTF-16, and combines it with GTK's visible native
offset. Thus column 90000 must be at the painted reading edge, not merely in a
requested adjustment or somewhere in the mounted buffer.

Executed focused checks on owned Xvfb displays, private D-Bus sessions and IBus
profiles with the existing extracted SDKs:

- Four full-build wide cases with the Simple Unicode-entry engine: stock and
  Rust cancellation/commit, including resize, deferred pan and history.
- Four full-build wide cases with packaged Anthy: phonetic preedit `にほn` or
  `にほん`, conversion to `日本`, cancellation/commit and history.
- The same four Anthy cases in the FFI-only GTK build, with Markdown, Yrs and
  room support OFF.
- The original GTK Simple replay passed its eight standalone cases and twelve
  live-room cases, including peer edits, local history and reconnect. The
  original Qt Simple replay passed its eight standalone cases using the shared
  updated driver. These controls retain their original widget-key checks.

All forty final cases passed. In the wide Rust cases, the deferred native slice
starts at UTF-16 offset 89872, contains 512 units, and reports its visible source
edge at exactly 90000. Control identity remains unchanged. The Japanese commit
keeps the original 165,109 source bytes throughout both preedit stages and resize,
then produces 165,110 bytes only after Return. One Undo restores every original
byte and range 60004–60008; Redo restores the candidate. Stock GTK still removes
its selected word on cancellation and needs two Undo commands for commit on
this runtime. Hickory intentionally preserves the authored selection on cancel
and groups a candidate into one source Undo.

Final receipts live under `target/editor-linux/ime/gtk-wide-final-simple`,
`gtk-wide-final-anthy`, `gtk-wide-final-plain`, `gtk-wide-final-control` and
`qt-wide-final-control`. They retain source/native snapshots, control identities,
plugin/context evidence, native key events, raw Japanese key traces, engine logs
and PNGs. `gtk-wide-final-evidence.json` summarizes the observed mounted ranges;
`gtk-wide-final-build.json` records source/library/verifier hashes. Converted
preedit after resize and the painted numbered-tail pan were inspected. Earlier
`gtk-wide-first`, `gtk-wide-unicode`, `gtk-wide-anthy` and related controls retain
the preliminary fixtures; they are not the final numbered-tail assertion.

Reproduce with the existing service driver command and `--frontend gtk
--wide-only`; add `--anthy 'target/editor-linux/ime/anthy SDK space'` for Japanese
conversion. The entry point creates the private X11/bus/profile environment;
`--wide-only` refuses Qt or room-host combinations. Python compilation, full
and plain native builds, reconstruction and editorial audit passed. No product
change was required by these selected interactions.

This closes the selected oversized-row standalone composition/pan/resize
coverage gap. Wide-row peer traffic, multi-segment/reconversion behavior,
Wayland and remaining rich/performance/native acceptance across the required
platforms remain open, including Apple/Windows host checks. The full goal stays
active. Broad regressions and post-commit monitoring remain with the maintainer
via `just checks-status`.

### GTK native accessibility-interface witness

The verifier now provides `--accessibility-only NEW_DIRECTORY` for GTK 4.22
headers/runtime. It queries the native `GtkAccessibleText` interface, sets a
Unicode range and caret through that interface, deletes/inserts through GTK text
actions, and checks exact CRLF Rust source. The four recorded text/caret/range
states matched stock GtkTextView. PNGs are retained for inspection but differ
because this fixture mounts the stock view directly rather than in Hickory's
scrolling container; it does not assert layout or pixel parity.

The final replay used `DISPLAY=:1 GDK_BACKEND=x11` with the Release fixture;
artifacts and source/binary hashes are in
`target/editor-linux/gtk-accessibility-runtime-guard/`. The first attempt asserted the
wrong result for `insert-at-cursor`: both stock and embedded views inserted
without replacing the selected text. The corrected replay explicitly deletes
the selection before inserting. This was a verifier correction, not an editor
fix. Older GTK header builds explicitly refuse this replay rather than skip it.

This is in-process interface evidence, not AT-SPI delivery, event notification
ordering, screen-reader acceptance or accessibility across virtual window
boundaries. The native interface currently sees the mounted GTK text window;
whole-source accessible navigation remains required. Synthetic composition and
small native accessibility checks do not close real IME or assistive-client work.

### Mounted Android Compose continuation

No existing SDK or emulator was found on PATH or in the usual local SDK
locations. `/dev/kvm` was accessible and the downloaded emulator reported KVM
version 12 usable. The Android command-line archive and Gradle archive were
verified against their published SHA-256 values. Tools and extracted Java 21
packages are isolated under `target/editor-android/`; no system Java or package
installation was replaced. The dedicated `hickory-editor-api36` AVD uses Android
16/API 36, x86_64, Pixel 7 dimensions (1080×2400), software rendering, 2 GiB guest
RAM and observed 4,096-byte pages. The fixture disables emulator animations.
`runtime-environment.json` retains the device fingerprint and SDK package
properties: emulator 37.3.10, platform tools 37.0.3, SDK 37.0 and NDK
29.0.14206865. Java 21.0.13.1 and Gradle 9.5.0 built the APK and reusable release
AAR successfully. The JNI Rust build enabled `ffi,markdown,collaboration`.

The [Android driver](../mechanisms/crates/hick-editor/android-host.md) gained
`--native-parity-only`: it retains six accepted full observable states beside
PNGs for each stock/embedded profile, then writes `native-parity.json` only after
all assertions pass. Polling samples the result without repeating an edit.
The mounted replay sends Android input-dispatcher events for insertion, Left,
Shift-Right, Backspace and Return. All six text/selection states and six PNG pairs
matched exactly. The final rendered state was visually inspected. Complete
records and source/APK/JNI hashes are in
`target/editor-android/native-parity-persisted/`; an earlier successful run is in
`native-parity/`. These are emulator input-dispatcher and native-rendering
witnesses, not physical device or real input-method-service acceptance.

The initial focused mounted commands and statuses are retained in
`target/editor-android/focused-mounted/results.json`, with source/binary hashes,
logs and per-case artifacts. Four cases passed:

| Verifier flag | Exercised outcome |
|---|---|
| `--host-only` | Guarded source replacements, stale revision refusal, atomic batches and exact Undo/Redo notifications. |
| `--replicas-only` | Two attached Compose views exchange concurrent grouped edits and a peer append; refused/replayed updates, actor-local history, directed selection and settled top row. |
| `--large-paste-only` | Paste 5,000 Unicode/CRLF rows into a 4,000-row document, bound immediate/native work and restore exact source and selection with Undo. |
| `--wrap-only` | Balanced prose and code projection, wrap affinity through resize, tap/edit/Undo at continuations, exact source Copy, synthetic input-connection composition, inline-equation viewport lookup and a distant edit in 30,477,519 bytes of repeated Blazor source. Equation lookup is not typesetting. This run reports no latency percentiles or memory measurements. |

The initial `--wrapped-replicas-only` failed its hard-coded top-row range before
applying replica edits. Replacing that range with a stronger visible-source-span
check also failed. Native geometry in `wrapped-replicas-detail` showed an editor
only 89 pixels wide and a selected region outside the viewport. The two-editor
fixture used `Modifier.weight(1f)` inside a Column: height was allocated but the
AndroidView retained EditText's narrow intrinsic width. Both instances now use
`fillMaxWidth()` as well. The setup asserts an actual fully visible native
rectangle for the selected source span; the exact post-history top-row assertion
remains intact. It does not merely enlarge the accepted row range.

After the fixture fix, both `--wrapped-replicas-only` and `--replicas-only` passed
against the rebuilt APK. `target/editor-android/wrapped-replicas-width/` and
`replicas-width/` retain each receipt and source/binary hashes. Both report
`selectedVisible: true`, exact convergence and expected outgoing update counts
`[1, 3]`. These are two running views exchanging Yrs packets in one process;
Android peer-cursor rendering and live WebSocket disconnect/reconnect still need
separate evidence. No editor-library implementation was changed for this fixture
layout repair.

Android 16 KB pages, ARM hardware, accessibility, real IME, touch/hover breadth,
tables/real equation rendering, responsiveness while rich features load, full
large-file operation/memory distributions and live-room recovery remain open.
Apple and Windows evidence was not found in the inspected maintained editor
pages and local artifacts; those host checks remain pending. The overall goal
stays open under the requirements table above. Broad post-commit monitoring stays
with the maintainer via `just checks-status`.

### Android live-room recovery and composed peer-caret captures

The Android fixture now mounts two independent `EditorRoom` sessions in two
full-width Compose views. Its `--live-room-only` driver starts a disposable
workspace host and reuses the GTK fixture's real TCP fault proxy. Each Android
endpoint uses the emulator's `10.0.2.2` alias through a loopback proxy, preserving
the workspace host's Host validation; only the second proxy is interrupted.
The driver records both native identities, attachment state, exact source,
directed selection, history availability and resolved peer carets. Each view's
composed window region is captured with `PixelCopy`, and the JSON receipt follows
both asynchronous image writes. Polls never repeat edit actions.

Both final commands exited zero unattended on the Android 16 x86_64/4 KB emulator:

| Fault | Final artifact directory | Verified outcome |
|---|---|---|
| `disconnect` | `target/editor-android/live-pair-isolated-disconnect/` | Abort the second socket, observe automatic retry, edit both actors while partitioned, reconnect and converge. |
| `silent` | `target/editor-android/live-pair-isolated-silent/` | Drop traffic without closing the socket, observe the Android client's automatic failure/retry and recover the partitioned edits. |

`target/editor-android/live-pair-results.json` retains the exact commands, exit
codes, record counts and persisted-source digest. Each directory keeps all
sampled state JSONs, both view PNGs, `live-room.json`, the disposable workspace
and source/APK/JNI/host/proxy hashes in `source-and-binaries.json`. Neither final
run needed manual app or host cleanup. The same rebuilt APK and updated driver
also passed `--native-parity-only`, matching six text/selection states and six
byte-identical stock/Rust PNG pairs; its records, hashes and log are in
`target/editor-android/live-pair-native-safety/`. The host runs in its own process session;
clients stop before async server contexts wait for their active transports.

In each run, a peer caret resolved at UTF-16 offset 6, immediately after the
emoji. The composed PNG was visually inspected and shows the caret beside the
rendered emoji on the actual window backdrop. During the partition the first
actor remained `SYNCED` with its appended `N`, while the second stayed offline
with a local `O` prefix. Recovery restored the peer caret at the new local
position 1. Both actors' Undo/Redo preserved the other's insertion; both native
view identities stayed attached and unchanged. The final source and on-disk
bytes were exactly `Oone 😀\r\nsecond line\r\nN`. This is real WebSocket room
traffic and disk persistence using two mounted Android editors in one Activity,
not two OS processes or devices.

Earlier artifacts remain distinct from these final results. `live-pair-disconnect`
failed when the new fixture queried a buffer after closing its owner. That invalid
post-close query was removed; final state is captured and persistence checked
before stopping the app. `live-pair-disconnect-fixed` and `live-pair-silent`
reached their scenario assertions but needed manual cleanup because async server
shutdown waited on clients that were only stopped after the wait. Moving client
cleanup inside the server contexts fixed that deadlock, including failure paths.
`live-pair-final-*` completed unattended but child-only transparent captures
omitted the window backdrop; `PixelCopy` replaced those captures. A later
`live-pair-pixels-silent` attempt was terminated with exit 143 before a final
receipt; its cause was not established and it is not counted as successful.
The final isolated runs above supersede these attempts without deleting them.

This follow-up closes the scoped Android peer-caret/reconnect evidence gap from
the preceding section. It does not establish peer range rendering, cross-process
or cross-device operation, real IME/accessibility, large-file collaboration costs,
rich-feature interference or the other hosts' remaining room checks. The overall
editor goal remains open; broad regression and post-commit monitoring remain with
the maintainer through `just checks-status`.

### GTK balanced source-line prose and native break-cache repair

The [GTK host](../mechanisms/crates/hick-editor/gtk-host.md) now exposes
`editor_set_prose_wrap(editor, true)`. It shapes complete mounted source lines
with Pango, sums logical character advances (including ligatures and combining
characters), and sends those advances to the shared Rust prose balancer. Native
break-restriction tags constrain the chosen rows; no artificial characters,
source-offset aliases or native newline edits are introduced. GTK retains its
input, selection, accessibility and hit-testing model. Incomplete or overflowing
measurements retain ordinary native wrapping rather than treating missing glyph
advances as zero. Width, CSS/font, native margin and tab changes invalidate the
measurements. Editing and composition defer capability work at native action
boundaries; the reading mark retains the source position and pixel inset.

A mounted replay compares actual native row starts and glyph extents against
ordinary greedy wrapping. At a 150-pixel window width, both layouts contained
25 visual rows, but balancing changed their starts and reduced the sum of squared
unused widths before the final row from **22,976 to 21,952 pixel²**. The PNGs and
row records in `target/editor-linux/gtk-prose-mark/{greedy,balanced}-150.*`
were inspected. The test changes the native monospace setting, requires different
rows, restores it and requires the original rows. The backwards selection
survives the mode change. Copy returns mixed Arabic, Hebrew, CJK, emoji and
combining text as exact authored CRLF; a later edit and Undo restore the source
without adding native newlines.
This is a native-layout quality observation, not a performance benchmark or a
subjective typography acceptance claim.

The same `--prose-only target/editor-linux/gtk-prose-mark` command also passed
source reading-position/pixel-inset preservation across reflow and resize,
synthetic composition cancellation/commit with deferred prose mode, and exact
CRLF Undo/Redo. Two mounted, actually wrapped Yrs views exchanged concurrent
prefix/tail edits, resolved and rendered a peer caret, retained an unchanged
native reading mark through remote refresh and converged through each actor's
local Undo. This collaboration witness exchanges packets in-process; it does
not establish balanced-prose live-room recovery.

The important native-cache failure remains recorded in `gtk-prose-live`,
`gtk-prose-debug`, `gtk-prose-tags` and `gtk-prose-edges`: the tags were present,
but an already wrapped GtkTextView retained greedy cached rows. Adjusting edge
graphemes alone did not fix it. Explicit `gtk_text_tag_changed(tag, TRUE)` before
removing old ranges and after applying new ranges produced the observed native
reflow. The same invalidation now covers lexical code restrictions. The code
replay starts from an already laid-out greedy view before enabling syntax-aware
wrapping, then checks protected multiline runs and a distant opener edit.

`gtk-prose-first` could not open the old Xvfb display; process/socket inspection
confirmed that display had stopped. An isolated replacement Xvfb process selected
`:1`. The first new prose-replica test in `gtk-prose-replicas` then failed because
it reused an iterator after a local edit invalidated it. A fresh iterator creates
the native mark before the remote mutation in the corrected replay. These
fixture failures are not counted as successful evidence.

All final focused cases exited zero with `DISPLAY=:1 GDK_BACKEND=x11` against
the Release host: `--prose-only`, `--code-wrap-only`, `--native-parity-only`,
`--composition-only`, `--wrap-only` and `--replicas-only`. Commands, statuses,
logs, tested source/binary hashes, CMake configuration and nine persisted
stock/Rust native PNG/state pairs are retained under
`target/editor-linux/gtk-prose-final-checks/`. The prose command's own captures
remain in `gtk-prose-mark/`. Explanation-only fragment reorganization preserved
all tested header, implementation, verifier and binary bytes exactly, checked
against those hashes. Broad regression tests were not run or monitored.

This API balances **complete source lines in the mounted window**, using the
default source font. Clipped oversized lines keep native wrapping. Markdown
paragraphs spanning soft source endings, arbitrary per-span font advances,
full rich/table/equation coupling, large-file balanced-mode latency/memory,
real IME/accessibility and broader balancing quality acceptance remain open.
These limits preserve readable source and do not close the full cross-host
wrapping requirement. The overall editor goal remains active.

### GTK revision-bound paragraphs across soft source endings

The [GTK host](../mechanisms/crates/hick-editor/gtk-host.md) now accepts an
immutable classification of soft LF, CRLF and CR endings prepared from an owned
source snapshot on a worker. The caller supplies paragraph semantics; this API
does not discover Markdown paragraphs. Admission compares revision identity and
refuses stale or busy results, including after Undo restores equal bytes. A
valid empty classification clears folding. Default-font prose mode presents
classified endings as native spaces while source boundaries, saves and Copy
retain their original endings. The public source-offset/selection queries report
UTF-16 source coordinates, including parked offscreen endpoints.

The focused `--paragraph-only` replay passed delayed worker preparation alongside
a native edit; stale/duplicate/unsorted/surrogate/partial-CRLF refusals; exact
CRLF Copy, insertion, deletion and Undo; mode changes; preedit/action refusal;
read-only attachment; and snapshot lifetime after widget destruction. A lone CR
also folds without changing source. The 128-line paragraph replay attaches from
its middle, preserving the top source display row, three-pixel inset and directed
offscreen selection through folding, resize and clearing. A newer explicit
navigation wins over deferred pixel restoration. The same reading scenario
passed with two mounted Yrs actors, remote source mutation, retirement of stale
classification and fresh attachment. PNGs of folded text and the resized reading
position were inspected under
`target/editor-linux/gtk-paragraph-reveal-checks/paragraph/`.

The investigation found two actual viewport defects: restoring the pixel inset
before GTK validated changed paragraph heights jumped toward EOF, and anchoring
a remote update to a logical source row lost continuation position and inset.
The correction waits one GTK main-loop turn and retains the actual source display
anchor across Yrs updates. Revision changes and newer navigation cancel obsolete
corrections. An existing replica test then caught a pending-reveal regression;
reading-position capture now honors the pending reveal mark, including reveals
without a supplied pixel viewport. The failed runs remain in
`gtk-paragraph-reading`, `gtk-paragraph-peer-positioned` and
`gtk-paragraph-final-checks` rather than being counted as passes.

The final implementation passed seven direct focused cases: `--paragraph-only`,
`--prose-only`, `--code-wrap-only`, `--native-parity-only`,
`--composition-only`, `--wrap-only` and `--replicas-only`. Their exact commands,
exit statuses, source/binary hashes, logs and native captures are in
`target/editor-linux/gtk-paragraph-reveal-checks/`. Its live disconnect case
failed, and unchanged repeats both passed and failed with “The offline selection
vanished while processing the online edit”. A temporary native selection trace
observed GTK clearing the selection from a later native event. Waiting for initial
layout did not cure it and was removed. Rebuilding the previous commit
`bec86987` header, implementation and verifier against the same room object and
Rust library reproduced that exact failure on the first run; the baseline build
and log are retained in `target/editor-linux/gtk-paragraph-baseline/`.
**Live-room offline-selection retention is therefore unresolved**; the earlier
passing recovery observations do not establish timing-independent retention.
No selection assertion was weakened and no native clipboard behavior was
replaced. The paragraph/Yrs witness uses in-process packets and does not close
this live-room gap.

A complete paragraph must fit the bounded native window; oversized clipped
paragraphs retain native fallback. Arbitrary span fonts, automatic Markdown
classification, rich/table/equation coupling, large-file balanced-mode latency
and remaining platform acceptance are still open. These checks do not complete
the shared-editor goal. Broad regressions and post-commit monitoring remain with
the maintainer through `just checks-status`.

### GTK native PRIMARY event boundaries and recovered live-room evidence

This follow-up resolves the test ambiguity in the preceding subsection without
changing production clipboard behavior. GTK 4.22.4's
[X11 clipboard handler](https://github.com/GNOME/gtk/blob/4.22.4/gdk/x11/gdkclipboard-x11.c)
ignores release events only when their timestamp is strictly older than the
current claim. Its
[text-buffer content provider](https://github.com/GNOME/gtk/blob/4.22.4/gtk/gtktextbuffer.c)
collapses the selection when detached. Together with the native trace, this
explains why a pending equal-millisecond PRIMARY release can clear a newer
selection when synthetic gestures run in the same event turn. This is an
inference from source and the replay, not an upstream fix or a claim about every
compositor. Waiting for initial layout did not deliver the release generated by
the later gesture.

The maintained `--primary-only target/editor-linux/gtk-primary-parity` witness
compares 30 stock and 30 embedded same-turn sequences, then 30 per control with a
display round-trip and native event dispatch between prefix insertion and the
new emoji selection. Same-turn losses were **28/30 stock and 26/30 embedded**;
the event-boundary cases lost **0/30 for each control**. Every boundary case
checks the directed scalar selection (caret 12, anchor 13), exact emoji Copy,
native text and, for Hickory, exact source including CRLF. Counts, final directed
state and PNGs are retained in that directory. Both PNGs were inspected: stock
uses its default UI font and Hickory its source monospace font; this witness
compares ownership/selection, not pixel equality. Same-turn counts are observations;
the test requires no particular race frequency. The fixture does not reselect
after processing events or suppress any selection-loss notification.

The live-room replay now finishes that native gesture before creating the
offline selection. Four disconnect runs passed during diagnosis. The final
binary passed both real-host `verify_room.py --fault disconnect` and
`--fault silent`, plus `--composition-only`, `--replicas-only` and
`--paragraph-only`. Commands, exit statuses, logs and source/binary hashes are
retained under `target/editor-linux/gtk-primary-final/`. The live flows continue
to require the offline selection before/after peer traffic and reconnect,
resolved peer presence, an unchanged native mark, actor-local Undo/Redo,
convergence, confirmed final deletion and exact persisted Unicode/CRLF source.
Neither room admission nor a passing in-process exchange substitutes for those
actual fault/recovery checks.

The earlier failed traces and baseline reproduction remain valid evidence of
same-turn native behavior. The event-separated automated recovery checks now
pass; unrestricted same-turn PRIMARY retention is not promised because it would
contradict the stock-control observations. Physical input/IME delivery, other
compositors, remaining host checks and the full editor goal remain open.

### GTK recovery with one mounted editor per OS process

The [GTK room replay](../mechanisms/crates/hick-editor/gtk-host.md) now accepts
`--separate-processes --artifacts NEW_DIRECTORY`. Each actor mounts one editor
with its own GTK event loop, source replica and transport. Empty phase-marker
files order the test commands; document edits and relative selections travel
only through the real local WebSocket room. One process connects through the
fault proxy and the other connects directly. This closes the earlier
same-process-only limitation for this GTK scenario; cross-device execution and
other hosts remain separate checks.

Both commands passed on X11 with the Release host and real workspace server:

```sh
DISPLAY=:1 GDK_BACKEND=x11 python3 crates/hick-editor/examples/gtk/verify_room.py target/debug/examples/simple_dev target/editor-linux/gtk/hick_editor_gtk_verify --fault disconnect --separate-processes --artifacts target/editor-linux/gtk-process-confirmed
DISPLAY=:1 GDK_BACKEND=x11 python3 crates/hick-editor/examples/gtk/verify_room.py target/debug/examples/simple_dev target/editor-linux/gtk/hick_editor_gtk_verify --fault silent --separate-processes --artifacts target/editor-linux/gtk-process-silent
```

The first actor selects an emoji, detects the outage and inserts an offline
prefix. The other inserts a suffix from the disconnected base. Reconnect must
merge both while preserving the first actor's directed UTF-16 selection and
native reading mark. The observer must receive the actual peer selection before
letting the first actor Undo and Redo its own prefix; the suffix survives each
operation. A final delete-only edit removes that suffix. Both actors wait for
server-confirmed close, and the Python driver checks exact persisted Unicode
and CRLF source. `processes.json` retains distinct PIDs, commands and zero exit
statuses; separate peer logs and merged/final PNGs remain beside the synthetic
workspace. The disconnect observer screenshot was inspected and showed the
peer's emoji range beside the converged source. These remain GTK action-signal
replays, not proof of physical keyboard or real IME delivery.

Two failed fixture iterations remain in `gtk-process-disconnect` and
`gtk-process-frames`. Receiving source/presence did not guarantee a paint frame
was ready, so captures now settle GTK before snapshotting. The next failure was
an inverted expectation for the close API: its boolean reports request
acceptance, while `Closing` and subsequent `Closed` establish confirmation. The
corrected replay checks those states rather than weakening final persistence.
The driver now fails promptly on a nonzero actor exit and cleans up both actors
and the workspace host; it retains per-process status even when a phase fails.

An existing artifact directory was refused before launching the test; a full
file inventory and SHA-256 comparison showed all retained bytes unchanged.
A focused failure run with `/bin/false` as both peers exited in 0.29 seconds,
recorded both status-1 exits, reaped both processes and left the synthetic source
unchanged (`gtk-process-refused`).
The original two-view invocation also passed after the driver changes. Focused
syntax checking, literate reconstruction and editorial audit passed. Source,
verifier/host/library hashes and the run summary are retained in
`target/editor-linux/gtk-process-evidence/`. No production editor or clipboard
behavior changed in this checkpoint. The full platform, rich-editing,
performance, accessibility and IME requirements remain open; broad regressions
and their monitoring remain with the maintainer through `just checks-status`.

### GTK rich previews coupled to folded prose and pending MathJax

The [GTK host reading](../mechanisms/crates/hick-editor/gtk-host.md) now owns a
focused `--rich-prose-only NEW_DIRECTORY [NODE HELPER]` replay. It combines two
model-classified soft CRLF endings with hard table rows, inline Markdown syntax
and an equation on the folded continuation. The test uses source-to-native
boundaries rather than assuming a projected character or logical row is a
source position. It checks backwards selection and exact Copy of code syntax,
opens the continuation equation from its authored position, edits a literal
Unicode table cell, and undoes both that table edit and adjacent prose typing.
A retained stale table entry cannot change the newer source after reflow.
Resize preserves directed formula selection and exact Copy; read-only source
exposes labels in the table. Final source and state are retained beside native
viewport and popover captures.

Both the label-renderer and actual local MathJax variants passed. In the latter,
typing occurs while the first equation texture is pending. That input retires
the old preview immediately; current paragraph metadata and the new formula
then produce an actual texture. The obsolete retained picture remains empty.
The MathJax request's alternative text is required to match `zqx^2`, and the
published texture must be nontrivial and within the renderer's 640×240 bounds.
The table, resized source and typeset popover PNGs were inspected. This proves
source identity and capability ordering in this fixture; it is not a typing
latency benchmark, automatic Markdown classification, arbitrary span-font
balancing or styled inline-Markdown acceptance.

The actual renderer command was:

```sh
DISPLAY=:1 GDK_BACKEND=x11 NODE_PATH="$PWD/target/editor-linux/gtk-mathjax/node_modules" target/editor-linux/gtk/hick_editor_gtk_verify --rich-prose-only target/editor-linux/gtk-rich-prose-mathjax /home/ai/.nvm/versions/node/v26.13.0/bin/node "$PWD/crates/hick-editor/examples/gtk/mathjax_equation.cjs"
```

`mathjax-full@3.2.2` was installed only in the ignored test-resource directory;
no tracked dependency or production editor behavior changed. The shared test
capture helper now accepts a generic GTK widget so the actual table/equation
popover can be captured separately from its source view. The existing text-view
wrapper retains the same rendering path.

With that final verifier, `--native-parity-only`, `--rich-only`,
`--opening-markdown-only examples/projects/blazor-todos/README.md` and the
label-only `--rich-prose-only` all exited zero. Nine stock/embedded capture/state
pairs, command/status records and source/binary hashes remain under
`target/editor-linux/gtk-rich-prose-final/`; the MathJax captures and final exact
source are in `gtk-rich-prose-mathjax/`. The 30,477,533-byte staged-rich replay
opened a read-only table in 102 ms, reopened its edited heading in 99 ms and
upgraded that same popover to exact editable ranges by 422 ms. It also checked
unchanged caret/viewport during upgrade, table commit/Undo and a distant equation.
Those are single observations on this host, not percentiles or responsiveness
budgets. Full platform, large-file balanced/rich performance, accessibility,
real IME and remaining rich-layout acceptance are still open. Broad regressions
and post-commit monitoring remain with the maintainer via `just checks-status`.

### Plain GTK and Qt hosts without Markdown or Yrs

The optional-dependency check now includes mounted Linux hosts, rather than only
a Rust `cargo check`. A separate release cdylib was built with:

```sh
cargo rustc --locked -p hick-editor --release --no-default-features --features ffi --target-dir target/editor-linux/plain-rust --lib --crate-type cdylib
```

`cargo tree --locked -p hick-editor --no-default-features --features ffi --edges normal`
contains only Ropey, its small helpers and Unicode support; it contains no Yrs,
Markdown parser or Hickory language crate. GTK and Qt were configured Release
with every host Markdown/collaboration/room option OFF (and Qt KaTeX OFF), naming
this isolated `plain-rust/release/libhick_editor.so` as `HICK_EDITOR_LIBRARY`.
The retained `ldd.txt` for each verifier resolves that exact library path. The
full-feature library used by the earlier tests was not overwritten.

The [GTK maintained replay](../mechanisms/crates/hick-editor/gtk-host.md) adds
`--plain-only`. A mounted plain editor refuses table/equation activation,
collaborative construction, local replica callbacks, state-vector/diff/actor
queries and update application without invoking callbacks, moving the source
selection, changing revision identity or making source read-only. Native typing,
Undo and whole-source Copy then preserve exact Unicode and CRLF. Invoking this
witness on the enabled GTK build explicitly refuses instead of passing through
skipped assertions. The first new test build referenced a nonexistent retain
function; it was corrected to the existing owned `editor_capture_source` API
before execution.

Eight focused plain GTK cases passed on X11: `--plain-only`,
`--native-parity-only`, `--prose-only`, `--paragraph-only`, `--code-wrap-only`,
`--composition-only`, `--wrap-only` and `--large-input-only`. The prose and
paragraph runs execute their standalone paths; the absent collaboration branches
are not collaboration evidence. Five plain Qt cases passed with the xcb backend:
`--native-parity-only`, `--composition-only`, `--key-undo-only`,
`--large-input-only` and `--wrap-only examples/projects/blazor-todos/README.md`.
That Qt wrap replay retained source reading position and offscreen selection,
edited/restored a 26,889-unit code row, and exercised 30,477,480 source bytes.
Its mount/render and seek/render observations were 25.33 ms and 2.71 ms;
these are single observations, not comparative speed claims or latency budgets.

Commands, zero exit statuses, source/binary hashes, actual link dependencies,
CMake configuration and native stock/embedded PNG/state pairs remain under
`target/editor-linux/{gtk,qt}-plain-evidence/`. The final directed-selection PNGs
for each host were inspected. This verifies component operation with optional
features absent on GTK 4.22.4 and Qt 6.10.2. It does not establish physical IME,
AT-SPI/screen-reader or KDE application embedding acceptance, or optional-build
runtime coverage on Apple, Windows, Android and React. Those requirements and
the complete shared-editor goal remain open. Broad post-commit checks remain
with the maintainer through `just checks-status`.

### Qt real-room recovery across independent native processes

The [Qt host reading](../mechanisms/crates/hick-editor/qt-host.md) now owns
`--room-process first|second ENDPOINT MARKER_DIRECTORY`. Each process mounts
one native Qt editor and a real `EditorRoom`. The existing fault driver under
`gtk/verify_room.py` accepts `--frontend qt --separate-processes`, sharing only
workspace/proxy orchestration and phase files; Qt owns its input, selection,
caret-pixel and close assertions. There is no simulated transport in the editor.

Qt WebSockets 6.10.2 was already installed at runtime. Its matching development
package was extracted under `/tmp/hickory-editor-qt-sdk`, and an explicit
`Qt6WebSockets_DIR` selected that component after the initial prefix-only
configuration could not find it. The new `qt-rooms` Release configuration enables
Markdown, collaboration and rooms, links the existing full Rust cdylib, and uses
the installed WebSockets runtime through SDK symlinks. No installed package or
production editor implementation was changed.

Both real faults passed with two OS processes on `DISPLAY=:1` and xcb:

```sh
python3 crates/hick-editor/examples/gtk/verify_room.py target/debug/examples/simple_dev target/editor-linux/qt-rooms/hick-editor-qt-verify --frontend qt --separate-processes --fault disconnect --artifacts target/editor-linux/qt-process-final-disconnect
python3 crates/hick-editor/examples/gtk/verify_room.py target/debug/examples/simple_dev target/editor-linux/qt-rooms/hick-editor-qt-verify --frontend qt --separate-processes --fault silent --artifacts target/editor-linux/qt-process-isolated-silent
```

The driver invocations were launched in their own process sessions. One actor
retains a directed emoji selection (UTF-16 anchor 14, caret 12) while offline,
and the other inserts a suffix from the disconnected base. Reconnect must merge
both. The observer resolves actor 10001 at source offset 12 and requires the
actual caret pixel to match its actor color at native cursor geometry; the
merged viewport was inspected. Actor-local Undo and Redo remove/restore only
the offline prefix, and the observer must see the corresponding source and
caret before permitting the next command. A delete-only final edit requires
`Closing`, read-only input and subsequent server-confirmed `Closed`. The other
actor observes exact final source and peer departure, then also confirms close.
The common driver checks exact persisted Unicode/CRLF bytes. Each run retains
separate peer logs, captures, distinct PIDs and zero exit statuses.

The first test build referenced a helper scoped to another test; a local source
reader fixed that fixture error before execution. The initial silent driver in
`qt-process-silent` exited 143 without a result and left both isolated actors
running. Process inspection confirmed those actors, and they were explicitly
terminated before a fresh isolated run. The signal's sender remains unknown;
this is not counted as a successful fault replay or attributed to Qt. The
common driver now handles SIGTERM by canceling its task so cleanup reaps the
host and actors, and records its own PID/process group/session. A deliberate
termination witness in `qt-process-termination` confirmed all three child PIDs
were reaped. GTK's existing two-process disconnect replay also passed with the
updated driver (`common-driver-gtk`).

The final room-enabled Qt native-parity replay passed as well. Commands,
source/binary hashes, CMake configuration, actual link dependencies and native
capture/state pairs are retained in `target/editor-linux/qt-room-process-evidence/`.
The tests use Qt's key-event path, not physical keyboard or actual IME delivery;
Qt peer presence here is a caret, not proof of remote range highlighting.
KDE application embedding, remaining rich/performance/accessibility coverage and
other platform requirements remain open. Broad regressions and post-commit
monitoring remain with the maintainer through `just checks-status`.

### Android native accessibility actions, events and external hierarchy

The [Android fixture](../mechanisms/crates/hick-editor/android-host.md) now has
`--accessibility-only`, comparing stock EditText and the mounted RustEditorView.
The fixture captures actual `AccessibilityNodeInfo` text, EditText role,
edit/enabled flags, UTF-16 selection, movement granularities and action IDs. It
invokes native selection, Copy, next-character and text-replacement actions once
per step. The driver polls only after sending an action; it never retries an
edit to reach the expected state.

The final focused command passed on Android 16/API 36, x86_64, 4 KB pages:

```sh
python3 crates/hick-editor/examples/android/verify.py target/editor-android/sdk/platform-tools/adb emulator-5554 target/editor-android/app/outputs/apk/debug/HickEditorAndroid-debug.apk examples/projects/blazor-todos/README.md target/editor-android/accessibility-final --expect-page-size 4096 --accessibility-only
```

All five stock/embedded node states matched, and all five viewport PNG pairs
were byte-identical. The selected-emoji capture was inspected. The initial
selection is UTF-16 `[3,3]`; selecting `[4,6]` selects the whole emoji, and Copy
returns that emoji and collapses to `[6,6]` in both controls. Next-character
traversal crosses the native LF to `[7,7]`, while Hickory's authored CRLF maps to
source `[8,8]`. Exact authored Unicode, combining text and CRLF remain unchanged
until explicit replacement with `changed🐝café`; both nodes then report caret 13.
The external UIAutomator hierarchy for each control also contains that exact
replacement under the EditText role.

UIAutomator's event listener stays alive during each native-action sequence,
and the fixture requires `AccessibilityManager.isEnabled` before actions. Both
listeners recorded `TYPE_VIEW_TEXT_TRAVERSED_AT_MOVEMENT_GRANULARITY`, so the
checks include actual dispatched Android accessibility events. Listener PIDs
and exit statuses are retained, and a separate check confirmed both recorded
remote PIDs stopped. Each stale hierarchy file is removed before obtaining a
new dump. This is native interface plus event/hierarchy evidence; the actions
are invoked by the fixture, not through TalkBack or an independent service's
remote action connection. Large virtual windows, full-source exposure,
permission-denial accessibility actions, real IME, ARM/16 KB devices and
screen-reader usability remain unverified.

The first fixture build had an unclosed JSON expression, corrected before
execution. The initial runtime under `accessibility-first` reached selection
and Copy, then the stock control threw “Accessibility off” on traversal.
The crash log confirmed a missing test prerequisite, not a Rust-editor-only
failure. The service-enabled replay in `accessibility-service` passed, followed
by the final replay with explicit PNG equality assertions. The reusable editor
implementation was not changed. Final source/APK/JNI hashes, device properties,
per-step state/PNG files, external XML and raw event logs remain under
`target/editor-android/accessibility-final/`. Gradle assembly, Python syntax,
literate reconstruction and editorial checks passed. The overall shared-editor
goal remains open; broad regressions and post-commit monitoring remain with the
maintainer via `just checks-status`.

### Android frame-committed workloads, resize repair and native Unicode layout

The [Android maintained fixture](../mechanisms/crates/hick-editor/android-host.md)
now exposes `--benchmark-only`. It consumes the supplied UTF-8 input directly,
runs three fresh app processes, and retains raw samples plus nearest-rank
p50/p95/max. File reading is separate from preloaded UTF-8 construction and
mounting. Seek, input-connection typing, Undo, source-row scrolling and resize
finish only after a submitted frame callback; resize also waits for the new
native width. Android documents this callback as suitable for reliable capture
with PixelCopy ([ViewTreeObserver reference](https://developer.android.com/reference/android/view/ViewTreeObserver#registerFrameCommitCallback(java.lang.Runnable))).
Final hashing and PixelCopy occur outside the timing intervals. The final
snapshot is streamed through bounded UTF-16 reads on a worker and must reconstruct
the exact original UTF-8 hash. Each typed character is undone in a separately
timed frame, native windows stay at most 32,768 UTF-16 units, and resize retains
the directed source selection, visible source line and pixel inset. An extra
layout-time navigation to source zero must supersede a pending resize correction.

All four final workloads passed on the Android 16/API 36 x86_64 emulator with
4 KB pages and software GPU, using the **debug Compose fixture**. Values below
are observed p95 milliseconds; read/open have three samples each, and the other
columns have fifteen each. Peak RSS is the largest whole-process value across
three runs, sampled before final verification and capture allocation, without
forced GC. These are small-sample observations, not performance budgets,
physical-device predictions or a comparison with a stock control.

| Workload | Bytes | Read | Construct + frame | Seek | Type + frame | Source-row scroll | Resize | Peak RSS MiB |
|---|---:|---:|---:|---:|---:|---:|---:|---:|
| Actual Blazor README | 238,105 | 1.23 | 521.48 | 77.56 | 38.52 | 33.05 | 43.91 | 196.5 |
| Blazor ×128 | 30,477,440 | 101.08 | 444.82 | 58.87 | 34.51 | 33.01 | 42.47 | 260.6 |
| 1,000,000 CRLF rows | 16,000,000 | 34.71 | 536.82 | 60.85 | 37.11 | 30.15 | 41.72 | 231.9 |
| One oversized Unicode line | 15,000,000 | 29.96 | 667.77 | 86.19 | 87.73 | 38.92 | 52.17 | 272.1 |

The measurements found two actual editor problems. First, native caret reveal
on an unwrapped width change moved the reader from source line 833333/inset 0
to line 833332/inset 24. The editor now retains the plain viewport before
measurement, suppresses redundant caret reveal during layout and restores it
without an edit/history entry. Snapshot identity, window generation and source
selection guard the deferred correction. New key/touch/wheel input and source
installs cancel it. The million-line replay and the newer-navigation probe now
pass. The failed observations remain in `benchmark-many-lines` and
`benchmark-many-lines-detail`.

Second, the Unicode workload failed a 90-second deadline while the app consumed
a CPU core. A sampled Java/native trace placed the UI thread in Minikin's
overhang-bounds greedy line breaker under TextView measurement. On API 35+,
RustEditorView now selects the native **advance-width** mode, keeping the same
window capacity and native glyph shaping. Android targets 35+ otherwise default
to bounds-based width calculation; the API documents that these modes differ in
overhang space and possible clipping ([TextView reference](https://developer.android.com/reference/android/widget/TextView#setUseBoundsForWidth(boolean))).
This is an intentional configuration difference from the current stock default,
not a claim that every font's overhang behavior is identical. The final Unicode
runs completed with exact source; its native surface capture was inspected.
No viewport-size reduction or skipped Unicode workload was used. The failed
`benchmark-final/unicode` run and the sampled trace remain retained. A temporary
ADB root session retrieved that trace after the failed run ended; ADB was then
returned to its prior non-root state without restarting the emulator.

The initial benchmark build caught a nullable input-connection call. The first
resize-fix build duplicated an existing key-dispatch override; that cancellation
was moved into the existing override. An older APK ran after the failed build
and is not fix evidence; subsequent build/run commands were gated on build
success. Three fixed many-line receipts completed, but a final read-only ADB
`dumpsys meminfo` call failed. The same live process answered a later read.
The driver now retries only that read and idempotent cleanup, retaining failure
output; it does not repeat measured edits. The failed directory remains
`benchmark-many-lines-guarded`.

Six final stock/embedded native-parity states and PNGs matched. The existing
wrapped-anchor replay initially failed its strict row-growth condition because
the enlarged protected-token rows saturated at 1412 rows even after narrowing.
Rebuilding commit `4fea4cbba` reproduced the identical failure. A smaller font
change (1.2× rather than 1.6×) makes both font growth and width reduction produce
actual additional rows; all original growth, source, selection, reading-span
and three-pixel inset assertions remain. That replay and bidi wrapping,
seam navigation, tap, input, Undo and exact CRLF Copy passed. The benchmark
branch's exact hash was checked unchanged across this fixture-only adjustment.
The baseline and failed runs were preserved rather than counted as passes.

Final benchmark records are under
`target/editor-android/benchmark-advances-final/{blazor,scaled,many-lines}` and
`target/editor-android/benchmark-unicode-advances/`. Each retains three frame
captures, raw memory reports, RSS readings and original source hash. The first
directory also contains the combined summary and source/APK/JNI hashes; its
initial failed wrapped-anchor status remains visible. Final wrapping checks are
under `benchmark-safety-final/`. The command shape is:

```sh
python3 crates/hick-editor/examples/android/verify.py target/editor-android/sdk/platform-tools/adb emulator-5554 target/editor-android/app/outputs/apk/debug/HickEditorAndroid-debug.apk INPUT_FILE NEW_OUTPUT_DIRECTORY --expect-page-size 4096 --benchmark-only
```

The fixture is unwrapped and uses native commands, not physical IME/touch latency.
Cold storage/cache control, shipping-build performance, steady gesture scrolling,
input while rich parsing runs, balanced/rich-mode distributions, arbitrary-font
overhang acceptance, ARM/16 KB devices and other platform checks remain open.
The complete shared-editor goal remains active. Broad regressions and post-commit
monitoring remain with the maintainer through `just checks-status`.

## Interpret the results within their scope

These checks exercise core reconstruction and byte mapping; failed saves and discard ordering; serialized generated saves; selected-context coordinates and stale folds; debugger prerequisite setup and dismissal; and disabled actions during a run. They do not certify every clause, native window destruction, real adapter downloads, paid-provider behavior or released-package acceptance.

Three separate paragraph-ledger controls rejected a removed interval, a changed hash and an incorrect destination. This checks accounting of original text, not semantic equivalence of a replacement. LLM implementation review, executed checks and human acceptance remain separate.


## Agent pane refinement — 2026-10-31

For maintainers reviewing contextual approval and conversation space, the following
focused checks passed locally with the installed web dependencies and confined
Python runtime. These are execution observations, not acceptance of every agent
contract or a broad regression result.

- `npm --prefix apps/web test -- src/components/AgentChanges.test.tsx src/components/ChatDock.test.tsx src/components/ContextUpdates.test.tsx src/components/AcpControls.test.tsx src/views/WorkspaceChat.test.tsx`: 64 passing tests. These cover empty review/context UI, proposal decisions, agent self-authorization refusal, mandatory private transport, context revision/race handling, provider/model identity, approval reset and hidden context selection.
- `npm --prefix apps/web run typecheck`: passed.
- With `HICKORY_AGENT_TEST_PYTHON` set to `apps/agent/.venv/bin/python`, `cargo test -p hickory-cli --test serve_python_agent python_turn_requires_review_streams_receipts_and_rehydrates_its_branch -- --exact`: passed. The real confined runtime waits for the current decision, retains future approval in its session, applies a later proposal, restores the saved choice and starts a new conversation in Review.
- `cargo test -p hickory-cli --test serve_acp acp_untitled_edits_use_tools_and_wait_for_client_review -- --exact`: passed. Authorizing future edits at a pending review leaves the current proposal pending; Accept/Reject and consumed-decision refusal still work.
- `cargo test -p hickory-cli --lib private_acp_managed_tools_require_review_and_refuse_unscoped_delivery`: one passing safety case.
- `bash scripts/test-python-agent-ui.sh`: one passing Chromium flow using the scripted provider and real confined worker, through runtime configuration, edit review, reload/recovery and cancellation. The empty-pane screenshot was visually inspected. The stale assertion for unrun-check wording was updated to the supervisor's existing receipt text. Later ACP model compatibility and approval-reset wiring were checked in the focused component tests above.
- Source reconstruction, `behavior.py check`, `behavior.py audit` and `git diff --check` passed during this change. Reconstruction establishes source/output agreement; the audit retains the existing explicit explanation gaps.

Paid providers, other native hosts and broad regressions were not exercised. The
changed context gutter's decisions and lifecycle were exercised in component tests;
its changed-reference popup was not driven against a paid-provider browser session.


- [Local agent measurements and retained raw evidence](local-agent-2026-10-31.md).
<book:include file="local-agent-2026-10-31.md" />


- [Qwen3.8 local CPU measurements](local-agent-qwen38-2026-11-01.md).
<book:include file="local-agent-qwen38-2026-11-01.md" />


- [Context placement measurements](local-agent-placement-2026-11-01.md).
<book:include file="local-agent-placement-2026-11-01.md" />


- [Historical human-code benchmark](historical-code-2026-11-01.md)
<book:include file="historical-code-2026-11-01.md" />

- [Engineer-first refactor and exact output comparison](engineer-first-refactor.md).
<book:include file="engineer-first-refactor.md" />

## Public maintained-source browser

The static site now builds a committed Markdown source mirror rooted at
`project.md` and serves it through the shared read-only Hickory document surface
at `/source.html`. Maintained-source changes trigger that deployment. The source
export tests prove that dirty files, untracked notes, sessions and environment
files cannot enter the committed publication; four focused component tests cover
navigation, read-only embedding, missing-page recovery, legitimate asset filenames,
path traversal refusal and mixed-revision/hash refusal. TypeScript checking and
the production site build passed during implementation.

The focused Chromium walkthrough opens the entry, follows the workspace chapter,
checks read-only state and default scaffold folding, reloads the deep link and
checks the mobile viewport. Local screenshots and the receipt are under
`target/dogfood/public-source-*`. These checks concern the static source browser,
not broad application regression coverage.

The previously failed site deployment refused a stale reviewed `Cargo.lock`
identity. Inspection against its reviewed revision found only the existing `fs2`
and `similar` dependencies newly listed for `hick-project-env`; example and
Rust-toolchain bytes were unchanged. The selection was updated after that review,
and all seven existing focused publication tests plus the real selected-example
publisher passed. The publisher's changed-input refusal remains active.

## Build-tutorial narrative and document-only reader

The six core chapters now teach the construction sequence rather than present a
component tour. Sixteen existing implementation and test fragments moved into the
steps that explain their decisions, retaining fragment IDs and output assembly.
The ownership ledger records the new locations. The literate-source skill now
requires this tutorial approach and the restrained hosted reading surface.

The hosted reader keeps only a left files pane and breadcrumbs around the shared
read-only document renderer. Its own prose links navigate the tutorial; Markdown
link syntax and standalone fragment anchors render without changing source text.
Code and literal examples remain verbatim. Six focused component and link tests,
TypeScript checking, skill validation and the production site build passed during
implementation. Chromium exercised in-document links, files, breadcrumbs, actual
owned tutorial code, folded scaffolds, reload, fragment anchors and mobile layout;
the local receipt is `target/dogfood/tutorial-reader-browser.json`.

Output comparison against the starting commit preserves every generated Rust,
native-host and code-model byte. Intentional output changes are the skill, hosted
reader and tests, operator documentation and ownership metadata; the new link
extension and its tests are added outputs. Complete reconstruction and comparison
receipts are retained locally under `target/dogfood/tutorial-*`. Existing fragment
explanation gaps remain explicit; the core tutorial does not claim that every
historical asset or inherited module has been rewritten.

The native inventory check found site build output and Python import caches.
`project.md` now declares only those specific additional artifact exclusions;
unrelated unconstructed files still refuse verification. Broad regressions and
post-commit monitoring remain the maintainer's responsibility.


## 2026-11-03: subscription Codex model transport

The built-in Python loop now accepts `codex-subscription` model inference. This
is separate from the external Codex ACP harness. Authentication uses supported
Codex account RPC and CLI status; no credential files are read into Hickory.
Native execution and integration tools are disabled, unexpected native items
are refused, and the macOS process boundary denies workspace content
and child commands, and only explicit API-provider selection can change billing.
Retained subscription turns restore the same provider across engine restart.

Executed focused witnesses:

- `cargo test --offline --locked -p hickory-cli --lib serve::codex_subscription::tests -- --nocapture`: ten fixtures passed, covering account modes, startup warnings, token accounting, process exit, cancellation, tool rejection, actual sandbox denials and provider selection with an API key present.
- `HICKORY_AGENT_TEST_PYTHON=…/apps/agent/.venv/bin/python cargo test --offline --locked -p hickory-cli --test python_agent -- --nocapture`: all nine real confined-worker safety checks passed. A pre-existing test selected the context JSON sidecar by directory order; it now selects the Markdown record explicitly and retains the same refusal assertions.
- `cargo test --offline --locked -p hickory-cli --test prediction_http native_run_route_uses_private_gate_and_alternate_http_surfaces_refuse_without_answers -- --exact`: the existing prediction-gate HTTP witness passed.
- `npm exec vitest run src/components/ConversationModelChoice.test.tsx src/components/ChatDock.test.tsx`: 37 UI fixtures passed. `npm run typecheck` also passed.
- `python3 scripts/test-subscription-codex.py --engine target/debug/examples/python_agent_ui_fixture --python-runtime apps/agent/.venv/bin/python`: native HTTP selection, signed-out status, supported sign-in request, original authentication failure, one attempted authentication check, unknown charges and selection retained across restart passed. Its fake Codex never starts inference or calls a paid provider.

The HTTP witness exposed an error-masking problem: duplicate worker delivery
requests replaced the original sign-in error with a generic uncertain-delivery
message. The delivery cache now replays the original success or failure without
making another inference request.

The working tree's normal `behavior.py generate` is blocked by existing pending
captures, and its `check` first reports the pre-existing desktop `Cargo.lock`
difference. Those unrelated products and captures were preserved. Generation and
checking of this feature's construction ran in an isolated source closure; full
source-only snapshot reconstruction and ownership audit were also checked. This
does not reconcile the unrelated working-tree drift.

No live account login, inference, exhausted allowance or credit consumption was
exercised. A packaged desktop browser callback, an existing real login, a reviewed
live edit, Stop, expired credentials and actual network/limit failures remain live
verification. The initial transport refuses non-macOS inference, captured images
and private predictor inference. Unknown counters and credit balances stay
unknown. Broad regressions and post-commit status monitoring remain with the
maintainer (`just checks-status`, or `gh run list` / `gh run view RUN_ID`).

## Audit an existing Android checkout

The [Laura-app walkthrough](laura-hickory-audit.md) records the first useful
source trace, native editor friction and the security and quality work it exposed.

<book:include file="laura-hickory-audit.md" />

## Independent Agent conversations (2026-11-26)

History and branch gestures now open separate conversation tabs in the Simple
browser, Apple and Android sources. Each tab owns its draft, selected ancestry,
settings and recorded message buffers; usage and settings sit beneath that
pane's composer. Source tabs carry file icons and conversation tabs carry agent
icons. Message branch actions follow their own message. The Apple jump action
is labelled Latest message and anchored to the conversation scroll view.

Executed focused witnesses on Linux:

- `npm --prefix apps/web run typecheck` passed.
- `cd apps/web && npx vitest run src/simple/parity.test.ts -t 'independent conversation tabs|Shift Enter|parser is loading|early conversation draft|message fork exactly once'`: five selected tests passed. These include independent drafts/branches, conversation-only usage, IME-safe Shift+Enter readable answers before the parser is ready, and retaining an early draft when workspace authority arrives.
- `python3 scripts/test-simple-browser.py --conversation-tabs-only` passed against the real host. It opens recorded conversations, retains a multiline draft, places the branch action after its message, docks two conversations into separate panes and checks their distinct reported usage without modifying session files.
- `HICKORY_AGENT_TEST_PYTHON="$PWD/apps/agent/.venv/bin/python" cargo test --locked -p hickory-cli --test serve_python_agent python_git_status_is_read_only_and_answers_with_bare_markdown` passed. The confined worker rejects repository-selection arguments, reads actual Git branch and literal paths, and leaves source/index bytes unchanged. Only the model transport is scripted.
- The same real-worker test target with `python_turn_requires_review_streams_receipts_and_rehydrates_its_branch` passed, including its edit-review, continuation and rehydration checks with bare accepted response sources.
- `cargo test --locked -p hick-lang --test project final_response_uses_dirty_start_and_incorporation_rechecks_destinations` passed. Bare answers and patches reconstruct against dirty starting bytes; a literal-tag collision remains prose; duplicate inventories and stale destinations still refuse.
- `cargo test --locked -p hickory-cli --lib changeset::tests::` passed all four selected boundary, inventory, fingerprint and executable-mode safety checks.

The browser's `--agent-only` witness passed using a real Shift+Enter keystroke and covers read-only recorded messages,
provider settings, a retained draft after a refused HTTP send, and delayed or
failed inline rendering. This run uses an unavailable model rather than a paid
provider. Native test sources extend the existing
`testAgentHistoryKeepsTheBranchBoundaryAndSidebar` (Apple) and
`agentHistoryKeepsTheBranchBoundaryAndSidebar` (Android) witnesses with separate
sessions, draft retention, route identity and guarded close assertions. They
were not executed here: Swift and an Android SDK/Gradle installation are absent.
Native keyboard, jump-to-latest, geometry and device acceptance remain unverified.
No paid model, native build, broad regression or post-commit monitor was run.
The maintainer can inspect later asynchronous checks with `just checks-status`.

## Readable tools and editable branch copies (2026-11-26)

This follow-up supersedes the earlier always-new history selection rule:
reopening a recorded conversation selects its existing tab and preserves its
composer. Explicit New conversation and message-branch actions remain distinct
new drafts. A stable conversation key also covers the interval before a newly
started turn receives its durable session metadata. A user-message branch puts
that prompt in the bottom composer at the preceding boundary. An assistant
branch puts a copy of its answer in that composer; Save assistant branch records
an immutable, explicitly human-edited answer without inference, leaving the
original untouched. Typing during the save remains an unsaved assistant draft.

Executed focused checks:

- Browser TypeScript checking passed.
- `cd apps/web && npx vitest run src/simple/parity.test.ts -t 'formats expanded tool|zero tokens|edited assistant copy|independent conversation tabs|Shift Enter|early conversation draft|waiting for durable session metadata'`: seven selected tests passed. They cover default-collapsed, formatted tool input/result JSON, preservation of large numbers/duplicate keys, literal non-JSON results, zero-token starts, scoped activity, conversation reuse, and immutable branch copies.
- `python3 scripts/test-simple-browser.py --conversation-tabs-only` passed against the real engine. The flow saves an edited assistant answer with no model, retains original recordings and drafts, prepares a user edit only in the composer, reuses an open conversation, checks a bordered history icon and zero tokens, and verifies active tabs remain visible through overflow and reopening an already-active tab after scrolling its strip away. Split-pane usage remains independent.
- `python3 scripts/test-simple-browser.py --agent-only` passed for the normal composer, provider controls, Shift+Enter HTTP send, retained drafts and delayed/failed rendering.
- `HICKORY_AGENT_TEST_PYTHON="$PWD/apps/agent/.venv/bin/python" cargo test --locked -p hickory-cli --test serve_python_agent assistant_branch_saves_an_immutable_idempotent_human_answer` passed. Real HTTP validates source hashes, idempotent retries, conflicting content and dangling-symlink refusal, zero inference usage, unchanged original bytes and restart rehydration. The configured confined worker then replays the edited answer in the assistant role for a follow-up; the replaced answer does not replay. Model transport is scripted and the continuation explicitly selects the non-subscription test transport.

Tool payload formatting preserves raw data and formats original JSON lexemes
instead of round-tripping numbers through a machine-number representation.
Session publication uses a complete temporary record and a no-clobber rename;
a partial or existing path never becomes a successful saved branch.

Apple and Android source/test witnesses were updated but not executed: their
toolchains remain unavailable here. Their native scrolling, activity imagery,
formatting and branch-composer behavior still need platform validation. This is
not a paid-provider acceptance result or a broad regression receipt.

File reuse was inspected without changing it. Normal reopened files select an
existing tab on all three frontends. Concurrent initial opens of one unloaded
file into different panes can race to duplicate tabs; that file-loading behavior
is deliberately unchanged in response to the maintainer's instruction. The
shared tab-strip reveal change applies to file and conversation activations.
Post-commit/broad-regression monitoring remains with the maintainer via
`just checks-status`.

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

### GTK PRIMARY exports only a mounted slice — 2026-12-01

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

### Final Linux handoff checkpoint — 2026-12-01

The final private GTK geometry experiment did not compile: the model helper
attempts to copy a `std::unique_ptr` at its return. No geometry runtime check was
executed and no shipping adapter code changed. Its ignored source and temporary
build log are not included in Git or the boundary replay archive. The Mac goal
records this unfinished experiment and preserves the required geometry,
attributes, notifications and external assistive checks. Previously verified
boundary results remain scoped to their recorded binaries and receipts.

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

## Recheck GTK composition after atomic publication — 2026-12-01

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

## Deliver actor-local Redo after GTK composition — 2026-12-01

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

## Preserve the other actor through real-IME peer history — 2026-12-01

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

## Verify mixed native-action receipts against independent text — 2026-12-01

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

## Prepare whole-source GTK coordinates in production — 2026-12-01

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

## Notify GTK coordinate consumers after safe admission — 2026-12-01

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

## Publish source-coordinate GTK accessibility in the maintained component — 2026-12-01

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

## Cache oversized GTK logical ranges without scanning on GTK — 2026-12-01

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

Before maintaining this port, add a current-host native witness for insertion at
the synthetic prefix, Select All/delete, history restoration and raw clipboard
bytes. Exercise accessibility geometry with the prefix, stale/source/close
workers, IME and optional peers. Resolve nonzero indentation/paragraph spacing,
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

### Restore wrapped GTK reading checkpoints through late native rows — 2026-12-02

The new `--measure-wrapped-input INPUT NEW_DIRECTORY` profile types and Undoes at
head, byte-quarter, byte-middle and EOF source positions in one oversized UTF-8
paragraph. It maps byte targets to scalar-safe source UTF-16 offsets. The head
must actually observe pending row preparation; other scenes start with current
complete rows. Typing explicitly uses the native outer user-action boundary and checks
unpublished source inside it. Both typing and Undo then verify exact bytes, source selection,
native insertion-mark mapping and bounded native text. It waits for GTK after-paint,
a valid view capture and an onscreen mapped caret, with animations and cursor blink
disabled. Receipts distinguish dispatch from paint/capture/caret-check time and
record heartbeat gaps, native style and actual GTK/Pango versions. This is native
API replay on X11/Cairo; it does not establish physical-key or real-service IME
latency, compositor presentation timing, a hard response bound or isolated memory.

The exact final evaluator reproduces a defect on `4d0f16598`: after editing and
Undo at source offset 41,001 inside the long word, late row admission preserves
first-visible source 40,892 but changes its vertical inset from 15 to 14 pixels.
The source/caret are correct; the reading point moves one pixel. The final code
retains one checkpoint reading point while ordinary native rows are pending,
then admits it once only when source, copied style, selection and selection version
still match. New projection/navigation/input cancels it through the existing
scroll-cancellation path. It retains one source/style/reading record, not row
arrays per history entry. Existing source restoration and write guards are intact.

Newer cursor intent needs its own geometry. The optional
`HICKORY_TEST_WRAPPED_INTERRUPT=cursor` moves forward after quarter Undo while
rows remain pending, then checks that the current source caret and its vertical
position survive completion. Using a character rectangle for this caret anchor
produced y=0 before and y=1 after; using GTK's actual cursor rectangle consistently
when capturing and applying the caret viewport keeps y=0. Uninterrupted checkpoint
restoration continues to use its saved source-glyph reading point. The final trace
proves checkpoint admission in the ordinary scene and its absence after the newer
cursor action, alongside the observed source/caret/reading checks.

Seven final focused processes pass: plain long-word input, cursor interruption,
15 MB Unicode input, full Markdown/collaboration long-word input, dense-font RTL
middle geometry/prefix edits, RTL EOF physical-raster comparison, and real X11
fast wrapped-line pointer selection/Copy/Cut/Undo. The uninterrupted native input profiles require
exact reading insets at all four positions; the interruption profile checks the
newer caret anchor while recording both reading insets. All verify typed/undone
bytes, source selection and weak native-view release. The final baseline process exits one
at the intended reading assertion. All eight processes have expected terminal
exit, no timeout, and owned Xvfb exit zero. Current runtime is GTK 4.22.4/Pango 1.57.0.

Observed plain long-word quarter timings remain slow: 180.462 ms typing dispatch,
187.241 ms through after-paint/capture/caret check; Undo dispatch 185.455 ms,
596.081 ms through that endpoint, maximum action/capture heartbeat gap 381.362 ms,
and 1.203 s additional current-row wait. This fixes restoration fidelity rather
than the remaining long-word responsiveness problem. These are single observations
including measurement capture work, not percentile or 60 Hz acceptance.

The 15 MB Unicode run restores exact source/selection/reading at all four points
and releases the view. Head type/Undo dispatch is 6.345/6.379 ms, with
27.551/39.040 ms through after-paint/capture/caret check. At quarter it is
19.286/19.368 ms dispatch and 65.248/107.960 ms through that endpoint. Complete
current rows still take roughly 8.45–8.49 s after each Undo. Existing separate
memory evidence remains scoped; this profile does not isolate editor memory.

Retained controls rule out the first row-height-clamp hypothesis, show the
snapshot-before-caret/paint observation issue, and show why checkpoint-only and
caret-only candidates each missed one intent. The final combined implementation
passes the unchanged exact reading oracle plus the cursor-interruption oracle.
Some early private verifier files were overwritten during diagnosis; final
baseline/current evaluator bytes and named candidate sources/binaries are retained.
Transfer `target/editor-handoff/gtk-wrapped-checkpoint-restoration.tar.gz`
separately from Git, SHA-256
`af35f1cf84cb6d91c91be3993b43c01fd1c2ad84e202f55977e3a0c312a7f2a6`.
Its manifest records source/binary/runtime hashes, raw passing and failing
receipts, captures, inputs and replay helpers. SDK/Rust dependencies are not
bundled. Source reconstruction and ownership audit pass. Native Apple/Windows,
broader fonts/input methods and the full shared-editor goal remain open; monitor
broad post-commit checks with `just checks-status`.

### Budget prepared GTK middle windows from actual native row coverage — 2026-12-02

Ordinary WORD_CHAR projection can now use an 8,192-unit middle window when current
complete native metadata proves coverage. A row seam near the requested source
point must keep that point in range and supply two viewport heights before and
after it, measured from the existing 64-bit native row origins. Only a real edge
of the considered source span supplies missing coverage; a paragraph boundary
alone is insufficient. Unknown/insufficient metadata, a distant seam, nonzero
paragraph indent, a retained caret outside the range, or a held pointer gesture
retains the existing policy. Source/style matching, scalar-boundary validation,
context restoration and source/write authority are unchanged. Height/CSS coverage
rechecks now apply to reduced native windows at the middle as well as the head.

The stock evaluator's `HICKORY_TEST_MIDDLE_PREPARED=1` waits for current complete
rows and explicitly reveals the target again. This makes admission observable,
rather than passing on the previous 24,576-unit window. At the default font the
RTL fixture mounts 8,196 native scalars including four zero-source controls and
matches stock hit grid, strong/weak cursor rectangles and exact physical pixels.
At 4 px it retains 24,580 native scalars and also matches exactly. Both retain
source mapping and real prefix typing, Backspace, Undo/Redo and whole-source
Delete/Undo. Late font and height cases begin from an observed 8,192-unit middle
source span, expand coverage, and pass the same stock comparisons and editing
checks. The full-feature build also passes the taller middle case.

A new 122,001-byte paragraph-edge fixture follows ordinary prose with 6,000
zero-width spaces and visible tail text. The paragraph-only candidate trims too
soon, rebases toward EOF, and fails stock hit/cursor comparisons with 41,830
physical pixels different. The source-span guard keeps enough source mounted
and matches stock exactly. The evaluator now records comparison diagnostics and
checks geometry before its existing EOF-scope assertion; no assertion was removed.
The final negative control uses the same evaluator and exits one at the cursor
comparison, without timeout and with owned Xvfb exit zero.

Serial focused native action/capture observations on the same long-word input,
using the preserved `5ed50b24d` binary and current build:

| Quarter scene | Before ms | Current ms |
| --- | ---: | ---: |
| Seek through paint/capture/caret check | 560.302 | 104.399 |
| Typing dispatch | 179.210 | 25.457 |
| Typing through paint/capture/caret check | 186.164 | 31.893 |
| Typing heartbeat maximum gap | 179.236 | 25.476 |
| Undo dispatch | 194.064 | 186.961 |
| Undo through paint/capture/caret check | 592.992 | 573.106 |

The typed native buffer falls from 24,579 to 8,195 scalars. Source bytes, selection,
reading glyph and both insets remain exact after current rows return. Undo still
reconstructs the larger window while its metadata is pending, so its approximately
369 ms maximum action/capture heartbeat gap remains unresolved. These are single
native API/capture observations on X11/Cairo with animation/blink disabled; they
do not establish percentile, physical-key, system-IME or universal responsiveness.

Twelve current-source focused runs pass across two verifier revisions: prepared
RTL default/dense geometry, paragraph-edge geometry, two long-word input runs,
15 MB Unicode input, late middle font/height changes, full-feature middle height
and cursor interruption, wrapped pointer safety and RTL EOF physical pixels.
The 15 MB run retains exact source/selection/reading and native-view release at
head, quarter, middle and EOF. Full-feature newer cursor input also retains its
anchor through late rows. The test-only late-density extension has its measured
verifier and plain/full measurement binaries preserved separately; the adapter
bytes are identical. Baseline and candidate sources/binaries, all raw receipts,
geometry captures, inputs and helpers are retained in
`target/editor-handoff/gtk-prepared-window-budget.tar.gz`, SHA-256
`febc37024b9f631025373fd85df3f616fdf53cec1ca15390744afb74b5ce6c07`.
The manifest distinguishes these binaries and source revisions. Transfer the
archive separately; SDK/Rust dependencies are not bundled. Source reconstruction
and ownership audit pass. Undo, full-paragraph preparation, memory, broader input
and native Apple/Windows checks remain part of the open goal. Monitor broad
post-commit checks with `just checks-status`.

### Reuse already active GTK layout after trusted history restoration — 2026-12-02

A successful ordinary history restore can return to the exact immutable source
whose complete native rows the editor still holds. The adapter now rebinds those
existing rows to the newly restored revision only after `hick_editor_restore`
succeeds, both rendering/scalar completeness flags hold, the active source matches
the checkpoint source, and copied native style matches the current control.
Obsolete workers are cancelled and their existing completion guards remain in
force. Missing, foreign, incomplete or differently styled data follows normal
background preparation. This reuses existing ownership; it adds no cache or row
arrays/source snapshots to history. Ordinary edits cannot rebind stale metadata.

The first exploratory candidate included a bounded extra cache. Its traces showed
only active-layout hits and no cache storage. The final implementation removes
that unused machinery and uses only the already-held result. Active metadata can
therefore be reused even for the large Unicode case without adding a retained
copy. This is conditional reuse, not an all-Undo latency guarantee or isolated
memory measurement.

Serial focused long-word observations compare the preserved `20ea677e5` binary
with current code. At source offset 41,001, Undo dispatch falls from 184.537 to
25.250 ms; through GTK after-paint, offscreen capture and onscreen caret checking
falls from 590.150 to 134.474 ms. The maximum action/capture heartbeat gap falls
from 374.092 to 52.349 ms. Native text remains at 8,194 scalars instead of rebuilding
24,576. Additional current-row wait falls from 1.104 s to 2 microseconds. Source
bytes, authored selection, first-visible source glyph and both pixel insets stay
exact. These are individual native API/capture observations with animation/blink
disabled, not physical-key, system-IME, percentile or compositor timing evidence.

The 15 MB Unicode profile finishes in 10.701 s versus the prior recorded 36.223 s
full profile. Head still waits for initial preparation; quarter, middle and EOF
can reuse complete active rows. Quarter Undo dispatch is 6.623 ms, through the
paint/capture/caret endpoint 92.950 ms, and subsequent current-row wait 1 microsecond.
All four positions preserve exact bytes, selection and reading and release the
native view. Remaining parse/rich-loading, memory and unsupported reuse cases
retain their existing scoped evidence and open work.

The fallback probe now explicitly projects the edited source and waits until
those foreign rows are complete before Undo. This setup is outside the Undo
timer. It proves that the shortcut rejects a complete layout for the wrong source,
then moves the cursor while replacement rows are pending. The trace has no reuse
in that quarter scene; source/selection/reading remain correct and the newer
cursor stays at y=0 through completion. Its normal fallback remains slow, with
604.813 ms through Undo paint/capture/caret checking. Reuse is observed in the
uninterrupted long-word and Unicode scenes rather than inferred from timing alone.

Eight current focused processes pass: ordinary long-word input, completed foreign
source/future-cursor fallback, Unicode input, full-feature long-word input, prepared
RTL default/dense physical geometry and prefix history, real wrapped pointer
selection/history, and RTL EOF physical raster. Baseline and all current processes
have terminal exit zero, no timeout and owned Xvfb exit zero. Source reconstruction
and ownership audit pass. Transfer `target/editor-handoff/gtk-active-history-layout.tar.gz`
separately, SHA-256
`c25b47289dc76714338067733c140403808efd220aac327d1e845f40f8196300`.
Its manifest records actual source, binary and runtime hashes, the baseline,
exploratory cache candidate, raw receipts, captures, inputs and replay helpers.
SDK/Rust dependencies are not bundled. Native Apple/Windows and the full shared
editor requirements remain open; monitor broad post-commit checks with
`just checks-status`.

### Verify GTK history style rejection and sample process memory — 2026-12-02

The focused native Undo witness changes GtkTextView indent from 0 to 13 after
an edit. Independent full Pango layout changes the first row end from scalar
66 to 65. Plain and full-feature builds reject active-row reuse, restore exact
source and selection, and expose matching accessible LINE bytes for the new
style. Both release the native view. A diagnostic reuse counter makes admission
observable; this checkpoint adds no production layout optimization.

A controlled adapter removes only the native-style equality guard. The same
final evaluator exits 1 with `Undo reused a layout for a different native style`.
Five positive processes (long-word, 15 MB Unicode, plain/full style, and completed
foreign-source fallback) exit 0. All six terminate without timeout and release
their owned Xvfb process with exit 0.

Wrapped-input receipts now sample raw process VmRSS and reported VmHWM outside
the action timers, retaining the largest reported value across samples. The
long-word run reports 139472 KiB RSS before input, 162176 KiB after close and
163088 KiB largest reported. Unicode reports 138952 KiB before input, 260268 KiB
after close and 322588 KiB largest reported. Raw reported VmHWM can decrease
between samples and is preserved as reported. These figures include fixtures,
expected bytes, history, workers, renderer and allocator retention; they establish
neither editor-only memory, per-phase peaks, leak freedom nor a memory improvement.

Transfer `target/editor-handoff/gtk-style-restore-memory.tar.gz` separately;
SHA-256 `51e6fca6aef88de272f90ebcce788a79337dff43644627f6600c96645d7091a2`.
The manifest identifies final sources, binaries and Rust runtime hashes, and the
archive contains raw receipts, captures, fixtures, unsafe control source and replay
helpers. SDK and Rust shared libraries are not bundled. Native Apple/Windows
checks and the full shared-editor goal remain open. Use `just checks-status`
to monitor broad post-commit checks.

### Recheck current GTK multiline cache workloads — 2026-12-02

The final verifier from `05f3e9880` passes three sequential native X11/Cairo
`--measure-accessible-cache` runs: the actual 238105-byte Blazor README,
30477440-byte fixture verified byte-for-byte as 128 repetitions, and 16000000-byte
million-CRLF-row fixture. All require exact accessible normalized bytes and
unchanged source selection/reading for reads, plus exact authored source after
prefix edit and Undo. Each process exits 0 without timeout and reaps Xvfb with
exit 0. Ready and undone screenshots are retained.

| Input | Prefix edit through ready (ms) | Undo through ready (ms) | Initial RSS (KiB) | Undo RSS (KiB) |
| --- | ---: | ---: | ---: | ---: |
| Actual Blazor | 4.343 | 4.469 | 149800 | 150176 |
| Blazor ×128 | 107.892 | 114.931 | 335936 | 345712 |
| Million CRLF rows | 48.825 | 44.469 | 249312 | 258892 |

These are unwrapped native API/cache-ready observations, not wrapped paint,
system-IME or rich-loading measurements. The legacy `processPeakRssKiB` field
stores raw `/proc/self/status` VmHWM; do not infer a per-phase peak or guaranteed
monotonic sequence from its name. Whole-probe RSS includes inputs, expected
strings, GTK/Pango, workers and allocator effects. The small Blazor edit has zero
heartbeat callbacks: its 4.343 ms maximum interval is the entire phase. No
production change or memory/speed improvement is claimed from these reruns.

Three initial `--measure-wrapped-input` attempts rejected multiline fixtures at
the single-paragraph input precondition. They are retained as harness mismatch
evidence, not editor failures. Transfer
`target/editor-handoff/gtk-current-multiline-cache.tar.gz` separately, SHA-256
`86e541038fbfa68b9a99222ba270534406fe16277ef5d6e9f88c139de832d7f0`. Its manifest records current source, runtime,
binary and fixture hashes; SDK/runtime dependencies are not bundled. Native
Apple/Windows and the full original editor goal remain open.

### Share raw process-memory reporting across GTK workload probes — 2026-12-02

The multiline accessible-cache measurement now calls the wrapped-input memory
sampler. New receipts replace the misleading `processPeakRssKiB` field with
`reportedVmHWMKiB` and independently retain `largestReportedKiB` per phase and
across the receipt. Raw reports remain untouched even if later reports decrease.
Historical receipts retain their original schema. This changes diagnostic
reporting, not production editor behavior or action timing boundaries.

Four sequential native X11/Cairo ffi-only runs pass: actual Blazor, its verified
128-copy fixture, million CRLF rows and oversized Unicode. Every sampled phase
has RSS/raw VmHWM, its accumulated largest value equals the maximum of all raw
reports observed up to that phase, and the final receipt total agrees. The legacy
field is absent. Each run also passes exact accessible bytes, source selection
and reading for reads, plus authored-source prefix edit/Undo; all exit 0 without
timeout and reap owned Xvfb with exit 0.

| Input | Initial-ready RSS KiB | Undo RSS KiB | Largest reported KiB |
| --- | ---: | ---: | ---: |
| blazor | 149552 | 149932 | 149932 |
| blazor128 | 336040 | 345812 | 345812 |
| million | 249488 | 259016 | 259016 |
| unicode | 257084 | 280432 | 318800 |

These whole-probe samples include input/expected strings, GTK/Pango, captures,
workers and allocator behavior. They are unwrapped cache-ready observations,
not per-phase peaks, isolated editor allocations, leak evidence or performance
improvement. Transfer `target/editor-handoff/gtk-shared-process-memory.tar.gz`
separately, SHA-256 `49bc8d2004aead31f6b388b29e0d6f47579a8f20bbf65a5a5702e1754cbb32f5`. Source, binary,
Rust runtime and input hashes, raw captures/receipts and replay/audit helpers are
included or identified; dependencies are not bundled. The original native
Apple/Windows and remaining editor requirements stay open.

### Isolate oversized paragraph row failure outside the GTK editor — 2026-12-02

A standalone ctypes/PangoCairo probe reproduces the earlier 930019-byte RTL
whole-native-oracle one-row result without linking Hickory, Rust or GTK widgets.
It uses installed Pango 1.57.0, a default Cairo font map, `monospace 10`, width
545 pixels (558080 Pango units) and `PANGO_WRAP_WORD_CHAR`. Its generated RTL
30000-repeat bytes exactly match the existing source-reachability fixture.
The same word sequence is also tested with LTR prefix/suffix.

| Repetitions | RTL bytes | RTL rows | LTR rows |
| --- | ---: | ---: | ---: |
| 3000 | 93019 | 1501 | 1501 |
| 6000 | 186019 | 3001 | 3001 |
| 8000 | 248019 | 4001 | 4001 |
| 12000 | 372019 | 1 | 1 |
| 15000 | 465019 | 1 | 1 |
| 20000 | 620019 | 1544 | 1544 |
| 30000 | 930019 | 1 | 1 |

At 12000 repeats the wrapped extent is 1247518720 units for RTL and zero for
LTR, against the requested 558080-unit width. At 30000 repeats it is 971350016
and zero respectively. The discontinuous row counts and extents are consistent
with an accumulated-size problem; this experiment does not identify the internal
Pango cause or prove behavior on other versions/fonts. It establishes that this
failure can arise below Hickory and is not specific to RTL or the GTK oracle's
widget setup. It does not establish stock GtkTextView behavior for the entire
fixture, justify accepting a one-row oracle as correct wrapping, or repair the
remaining Hickory whole-paragraph rendering requirement. The bounded source
reachability fix remains separately verified. A robust large-paragraph layout
strategy must preserve bidi context, source mappings and reading position;
blindly splitting bytes or suppressing the failed comparison is insufficient.

The final standalone process exits 0 and records Python/Pango versions, exact
reproducer SHA and loaded Pango/HarfBuzz/FriBidi/fontconfig library hashes.
Transfer `target/editor-handoff/pango-oversized-paragraph.tar.gz` separately,
SHA-256 `823c7575708571b9bffa06f5c132c0b9f4bbf8de5e1f5d57acde1b0b1f425e73`. It includes the reproducer,
raw result, exact large RTL fixture and manifest; native libraries are not bundled.
No production code changed. The original cross-platform goal remains open.

### Preserve whole-paragraph context while avoiding oversized native items — 2026-12-02

The general GTK native-row worker now retains its full immutable paragraph but
adds explicit `fallback=true` attributes on ranges separated by ASCII spaces
after a nominal 8192-byte item budget. Whole-paragraph Pango logical attributes
require cursor boundaries on both sides and a legal line break after the space.
No bytes, source mappings, bidi embeddings or bracket context are removed. This
prevents the observed oversized native-item wrapping failure on the periodic
930019-byte RTL fixture. Long spans without an eligible space remain unsplit;
this is not a universal bound or proof for every font and paragraph. Logical
analysis/shaping remain synchronous worker phases; cancellation is checked during
the scalar boundary scan. The simple-LTR chunk path is unchanged.

The new `--wrapped-periodic-middle-only NEW_DIRECTORY` profile requires 15001
completed native rows. A stock control with the same prefix/suffix and 5424
repeated groups provides an independent interior reference for Hickory's 30000
groups. Mapped midpoints differ by 380928 scalars or 6144 rows. The test requires
an integer baseline-period displacement in Pango units and applies its equivalent
stock top margin. Cursor rectangles, the 16-point source hit grid, viewport size
and every physical viewport pixel must match; no existing pixel gate is weakened.
Both plain and full-feature builds pass, including exact source and actual prefix
typing, Backspace, Undo/Redo and Select All deletion/restoration. A pre-fix adapter
linked to the same new verifier exits 1 at `Giant paragraph did not produce 15001
native rows`. All other native process exits are 0, without timeouts, and owned
Xvfb processes exit 0.

Three additional final plain-build focused cases pass: ordinary prepared RTL
middle, a 119619-byte mixed Arabic/Hebrew/Latin fixture with combining marks after
spaces, and physical EOF raster with nested override/isolate context. Middle
cases preserve exact cursor/hit mapping, source edits/history and zero differing
viewport pixels; the isolate case retains its existing strict geometry/raster
gates. The final oversized native view capture was inspected and remains readable.
These are native API/X11/Cairo observations, not real IME, peer arrival, touch,
Wayland, other densities or complete large-paragraph acceptance.

Exploratory evidence is retained separately. Explicit fallback tags in the full
GTK stock buffer did not repair its degenerate layout. A 6000-group periodic
reference matched geometry but differed by 3941 pixels; moving its top margin
alone did not fix the baseline phase. The 5424-group/6144-row phase check gives
zero differing pixels, first in the private candidate and then both maintained
builds. One launch before its candidate executable existed is a harness failure.
Standalone Pango controls show 1501/4001 rows unchanged for smaller inputs and
6001/15001 rows recovered for the previously degenerate larger inputs in both
directions; those native-only experiments do not replace embedded-editor evidence.

Transfer `target/editor-handoff/gtk-native-item-boundaries.tar.gz` separately,
SHA-256 `0f86fa16817c8b6573bc96b9ef02c8649a5c218960ce4a8001da29f365e19a59`. Its manifest records final
source/binary/Rust-runtime hashes, raw final/negative/exploratory receipts,
private candidate sources, native-only probe results, fixtures and replay helpers.
SDK/runtime libraries are not bundled. The original cross-platform goal and
remaining general large-file/rich/native-platform work remain open.

### Keep standalone accessible LINE consistent with native item boundaries — 2026-12-02

The prior native-item fix corrected rendering, but the standalone accessible
LINE visitor still shaped one unrestricted native item. A terminal LF prevents
sharing: renderer paragraph/scalar bounds include it and the accessible paragraph
omits it. The pre-fix `ffeb30e54` adapter passes the periodic shared-row profile
but returns range 0..930012 for the LF fallback, instead of the independent stock
reference's 465000..465062. That available incorrect result fails immediately;
it is not a readiness timeout or an accepted native difference.

The common paragraph-row visitor now applies the existing full-paragraph item
attributes on its unchunked wrapped path. Its standalone caller supplies the
actual cancellation token for the helper's scalar scan. The helper has one
maintained definition, assembled before both consumers. Unwrapped behavior,
source/style/revision admission and the simple-LTR chunk strategy are unchanged.
Spans without eligible spaces remain unsplit; no universal size bound is claimed.

`HICKORY_TEST_PERIODIC_LINE=shared|standalone` extends the existing strict
`--wrapped-periodic-middle-only NEW_DIRECTORY` witness. The standalone variant
appends a real LF and requires its corresponding native row count before asking
the actual stock/embedded accessible interfaces for LINE. Scalar endpoints and
bytes must agree with the phase-aligned stock interior reference. Queries retain
exact source revision, directed selection and native viewport. Pixel, cursor,
source hit-grid and prefix edit/history gates remain active in both variants.

Five final focused processes pass: plain shared LINE, plain standalone LINE,
full-feature standalone LINE, and standalone worker stale-source/closed-view
cancellation on the 930019-byte RTL source. The first three match 465000..465062
and exact bytes, with zero differing viewport pixels and successful prefix
editing/history. Traces identify `A11Y_SHARED_ROWS ... rows=15001` for reuse and
`A11Y_ROWS outcome cancelled=0 rows=15001` for each standalone case. Both lifecycle
cases pause after 64 actual output rows, observe cancellation and release the
native view; stale-source testing rejects old rows and recovers current rows.
All final processes exit 0 without timeout and reap owned Xvfb with exit 0.
The exact same final evaluator with the pre-fix adapter retains its expected LF
failure. Private candidate shared/standalone passes are retained separately.

Transfer `target/editor-handoff/gtk-accessible-native-items.tar.gz` separately,
SHA-256 `00c113299a37b254493e4efefa516d7afda5cd813d7e2fc0db60d2553c9083fb`. The manifest identifies final
source, executable and Rust-runtime hashes, raw final/control receipts and captures,
actual no-LF/LF fixtures, private source candidates and replay helpers. SDK and
Rust libraries are not bundled. These are scoped native GTK interface/X11/Cairo
results; external screen-reader behavior, arbitrary huge spans, fonts/scales,
IME/peer arrival and Apple/Windows checks remain open with the original goal.

### Retain Unicode word spaces in oversized native layout — 2026-12-02

The item-boundary helper now recognizes Unicode whitespace, excluding controls
and paragraph/line separators. It still requires cursor boundaries on both sides
and a legal Pango line break after the character. Advance the next attribute by
the complete UTF-8 character, rather than one byte. The native-only experiment
reproduces degenerate large layouts with EM, EN, thin and ideographic spaces;
only EM and ideographic variants receive embedded-editor acceptance here.

A second path needed the same safeguard: the nominal LTR chunk endpoint search
uses ASCII spaces and can grow to a complete Unicode-space paragraph. Apply the
shared helper when either row-visitor path constructs a wrapped layout of at least
65536 bytes. Small pieces keep their prior layout setup. Propagate cancellation
as before, including a null layout result; unwrapped layout is unchanged. Full
bidi context, source bytes and revision/style guards remain authoritative.

`HICKORY_TEST_PERIODIC_SPACE=em|ideographic` extends the existing strict periodic
stock reference in both controls. Each fixture substitutes real multibyte spaces
throughout its word groups while retaining scalar coordinates. Add
`HICKORY_TEST_PERIODIC_CONTEXT=ltr` for equally long ordinary LTR prefix/suffix
without mirrored punctuation; this must traverse the LTR producer. The existing
baseline phase, completed row count, exact cursor/hit grid/pixel, accessible LINE,
source/selection/viewport and prefix edit/history gates remain active.

Seven final focused processes pass: plain EM shared LINE, EM standalone LINE,
ideographic standalone LINE, full-feature EM standalone LINE, plain LTR EM
standalone LINE, ASCII shared compatibility, and a 126019-byte NBSP control
against the complete stock text. Every viewport has zero differing pixels and
prefix edit/history succeeds. The six LINE profiles preserve exact bytes, source,
selection and viewport. The LTR trace reports 15002 rendered rows including the
terminal empty LF row and 15001 accessible paragraph rows. Two negative controls
fail the expected native-row gate: the pre-fix ASCII-only helper with EM/RTL,
and the Unicode helper before applying it to oversized LTR pieces with EM/LTR.
All final positives exit 0, controls exit 1, none time out and owned Xvfb exits
are 0. These concurrent observations support behavior, not performance claims.

The NBSP control establishes scoped stock parity under native WORD_CHAR behavior;
it is not universal nonbreaking-space or huge-unbroken-span acceptance. The
standalone Python probe also forces attributes without logical guards in some
exploratory NBSP records; those are explicitly not production acceptance.

Transfer `target/editor-handoff/gtk-unicode-item-boundaries.tar.gz` separately,
SHA-256 `28df3321ec1de58218000b0f3373348b640f6259594e278175f43aed6b7e1d93`. The manifest records final
source/executable/Rust-runtime hashes, seven fixture hashes checked against actual
scene receipts, raw positive/control/candidate captures and replay helpers. SDK,
executables and Rust libraries are not bundled. General spans without eligible
whitespace, other fonts/scales, system IME/peers, screen-reader usability and
native Apple/Windows work remain open with the full original goal.

### Wrap unspaced Han text and preserve fallback-font prefix phase — 2026-12-02

The native item helper now also admits a non-whitespace character when Pango
permits line breaks on both sides, retaining cursor boundaries on both sides.
This creates small shaping items in an unspaced Han paragraph without inserting
bytes or losing paragraph bidi context. A native-only probe wraps 30000 Han
characters but collapses 930000 to one row without item boundaries, in either
direction; forced native item attributes restore its row count. That exploration
is not the final embedded-editor witness.

A separate pre-existing defect also reproduced in the unchanged shipping adapter
with a 60000-character Han input: source hits match but the native cursor differs
by one pixel and raster by 19344 pixels. The hidden zero-size context prefix's
actual first-row ascent differs from the cached whole-paragraph ascent. A Pango
model shows that the old rise leaves later rows missing the 783-unit global
phase. Substituting maximum font metrics or retaining the first directional mark's
normal size did not solve it. The maintained host instead measures the actual
first row with the zero-size prefix and current guarded native style, then uses
that ascent plus phase. The probe is limited to a complete first row within 4096
native scalars; unavailable/oversized rows retain the earlier cached-ascent path.
In the final medium case it measures 44 characters, cached ascent 15837 and
mounted ascent 16847. No document-wide or whole-window metric probe is added.

`HICKORY_TEST_PERIODIC_GLYPHS=han` constructs 930000 U+4E2D characters (about
2.79 MB), with the existing LTR/RTL and shared/standalone LINE variants. A small
unmodified stock layout establishes its uniform interior row length; a shorter
stock reference preserves the final-row remainder and a whole 1024-row baseline
period. Require every complete interior row's period, predicted full native row
count, cursor rectangles, 16 source hits, exact LINE bytes and every viewport
pixel. At the recorded font, row step is 40, displacement 10240 rows/409600
scalars, and integer stock margin 197690 pixels. LF cases have 23252 rendered
rows including the final empty row and 23251 accessible paragraph rows. The
queried LINE is 464964..465004. Scene receipts retain these model parameters.

Seven final focused processes pass: plain Han LTR standalone LINE, plain Han RTL
shared LINE, full-feature Han RTL standalone LINE, medium Han against complete
stock text, Latin standalone LINE, LTR EM-space standalone LINE, and physical EOF
raster with nested isolate context. All retain their existing source/history and
strict raster/geometry gates; six middle profiles have zero differing pixels and
prefix typing, Backspace, Undo/Redo and whole-source deletion/restoration pass.
Two pre-fix controls fail the expected large-row-count and medium-cursor gates.
All positives exit 0, controls exit 1, without timeout; owned Xvfb exits are 0.
The final Han capture was inspected and displays actual Han glyphs. Serialized
nodes identify `Noto Sans Mono CJK JP 13.333px`; its font file hash is retained.

Rejected experiments remain separate: natural item boundaries alone passed LINE
and geometry but failed pixels against the shortened reference; empty font-feature
tags did not repair the giant stock layout. Neither is accepted as a workaround.
The uniform-Han reference is fixture-specific, and these concurrent API runs do
not establish performance, arbitrary CJK prose/fonts, huge-cluster phase, system
IME/peers, external screen-reader behavior or other native platforms.

Transfer `target/editor-handoff/gtk-han-wrap-and-prefix.tar.gz` separately,
SHA-256 `2bcdd315e79c592e6365fe7464dcb815b691d703e741737fdf3e0de06373cddc`. Source/runtime/font hashes,
actual fixture hashes checked against scenes, raw final/control/exploratory
captures, candidate sources and replay helpers are retained. SDK, binaries,
Rust libraries and fonts are not bundled. Keep the original cross-platform goal
open; monitor broad post-commit checks with `just checks-status`.

### Bound speculative ASCII word layout and retain native source behavior — 2026-12-02

The LTR row producer no longer grows through an entire unbroken ASCII word in
CHAR/WORD_CHAR wrapping when no useful earlier space exists. It uses a nominal
4096-byte speculative piece, keeps the final provisional row plus a complete
row of shaping lookahead, and resumes at the first withheld actual row boundary.
One-row/short-piece growth still ensures progress. Printable ASCII with a Latin
letter can use the LTR producer even with brackets: it has no RTL context.
Controls/tabs are rejected except a final LF. Unicode qualification and WORD-only
word-boundary search remain conservative; this is not a universal hard bound.

`HICKORY_TEST_PERIODIC_GLYPHS=latin` supplies 930000 repeated ASCII letters in
one word, with `ltr` or `ltr-bracket` context. It chooses a deep point equivalent
to local scalar 1000 after a whole 1024-row displacement, retaining about 5 KB
of stock reference while preparing the complete large embedded source. The same
uniform period, predicted full row count, strict pixels/cursor/hits, actual LINE
bytes, source/selection/viewport and prefix history gates remain active. The
pre-fix adapter now reaches and fails the intended row-count assertion using
this smaller reference. Earlier 90-second stock-reference setup timeouts remain
unaccepted harness evidence, not product-correctness results.

Six final focused processes pass: plain bracketed word/shared LINE, full-feature
plain word/standalone LINE, a 64014-byte bracket/ffi-pattern/CRLF input against
complete stock text, the four-position large-word input/Undo benchmark, the Han
standalone compatibility case, and close during native-row preparation. Four
reference comparisons have zero differing viewport pixels; source/history checks
pass. Input at head, quarter, middle and EOF preserves exact source, caret and
reading through row arrival and releases the native view. The close profile
pauses after 64 actual native rows, observes cancellation and releases the view.
All final processes exit 0 without timeout and reap owned Xvfb with exit 0;
the expected old-adapter control exits 1.

In the final 930012-byte input profile, source-loaded mount through native paint
is 134.139 ms; input disk read, validation and hashing precede that timer.
Type/Undo through-paint observations (ms) are 32.506/83.397 at head,
32.826/134.766 at quarter, 31.715/135.325 at middle and 21.325/47.377 at EOF.
The largest recorded requested-heartbeat gap is 52.313 ms. Process memory's
largest reported sample is 169808 KiB, including input/expected strings, history,
workers, GTK/Pango, captures and allocator effects; it is not isolated editor
memory or a per-phase peak. These native API/snapshot observations do not establish
physical-key, system-IME, compositor or percentile latency, or smooth 60 Hz.

A sequential private comparison with the same small reference passes both
32 KB and 4 KB piece budgets. Its first native row-worker observations are
9.789 s and 1.831 s. Those private candidates both withheld one provisional row;
the final code also retains a complete lookahead row and supports printable-ASCII
brackets. Treat this as scoped diagnostic evidence for the budget choice, not a
final-binary or universal speedup. The longer 180014-byte ffi/CRLF exploration
also passes, taking 81.995 s overall with a full large stock reference.

Transfer `target/editor-handoff/gtk-ascii-word-bounds.tar.gz` separately,
SHA-256 `8047b472c805dfc1951fc430a5b12665f8986a8c99669633de9e17a9c0753536`. The manifest identifies
final/control/candidate sources, binaries and Rust runtime hashes, input hashes
checked against actual scenes, raw captures/receipts and replay helpers. SDK,
binaries and Rust libraries are not bundled. Other scripts/fonts, giant clusters,
rich-load interference and native Apple/Windows requirements remain open.

### Keep the Mac continuation procedure readable — 2026-12-02

The requested root `SHARED_EDITOR_MAC_GOAL.md` now contains the full original
goal, preparation, macOS/iOS/Windows and collaboration procedures, current
implementation pin `7187304ec`, scoped evidence links and result-recording steps
in 265 lines. Its former Linux section is retained in
`docs/developers/handoffs/shared-editor-linux-history.md` (4979 lines), owned by
the same maintained source page and registered as documentation in the behavior
map. All 112 checkpoint headings and the complete old Linux body are retained;
only its focused-evidence link is rebased for the new directory. Host command
blocks are unchanged apart from adding the current-revision ancestry check.
The full original goal block is byte-identical. Local links resolve, and native
Swift witness flag spellings occur in the appropriate current Swift source.
These are structural/source checks; no native Apple/Windows execution or new
application behavior is claimed. Source construction and ownership checks are
required before committing this documentation-only reorganization. The full
cross-platform goal remains open for its remaining native evidence.

### Run the transferred Apple witnesses — 2026-12-02

Tested `0e12abba1d95efe675f281364511898d4ddd749e` on arm64 macOS 26.6
(25G72), with Apple Swift 6.4, SDK 27.0, Rust 1.96.1 and a signed-in desktop.
The UIKit build used Xcode 27.0 (27A266a), the arm64 simulator target and the
existing Hickory parity device on iOS 27.0. The initial profiles built the Rust
archive with `ffi`. Local receipts, hashes, commands, screenshots and traces
are under `target/editor-host-mac.MzwC8T/`. That directory is outside Git.

The standalone `compare` stock and Rust captures both exited 0.
`diff -rq native rust` exited 0 across the six PNGs and the text, UTF-16
selection and scroll trace. The word, vertical, three wrapped pointer,
composition parity, wrapped composition, edit, edit-action, context menu,
hover geometry, accessibility, prose edit, code context, wrap cache/reuse,
wrap scroll reuse, horizontal metric/tab and caret flags also exited 0.
The accessibility result covers the AppKit interface. The marked-text
results cover native API replay. VoiceOver and a system input method remain
open, as does the full Apple workspace integration.

The original `--verify-long-line` exited 1 after its oversized-row and
horizontal comparisons reached the wrapped-token assertion. A diagnostic
compared Command–Right from both the first and last visual rows of that
token. Stock NSTextView and the Rust view both stopped at UTF-16 offset 63
from the start and 180 from the last glyph. The offset-180 caret was visible
and hit-tested to 180 with horizontal scroll at zero. The corrected witness
checks both stock stops and still types at the visible tail and checks exact
CRLF bytes. It exited 0 using the same editor implementation, reported the
900013-unit row and horizontal hit 249, and saved a wrapped-tail bitmap.

`rich-preview` exited 0 and captured a projected table and an equation
drawn by its supplied renderer, then checked source reveal, refusal of stale
geometry, exact adjacent input and retained reading position. This fixture
supplies the typeset equation label itself. The production equation renderer
and input during delayed rich analysis still need separate live evidence.

All seven simulator commands launched successfully, saved a screenshot and
wrote a fresh PASS result after archiving the preceding launch's verdict.
The default covers a bounded SwiftUI source window, scroll anchoring, the
whole-document indicator, cross-window Undo/Redo, marked-text calls and the
edit guard. `--wrap-resize` and `--wrap-window` preserve selection and native
rows during reflow and window shifts. `--code-wrap`, `--code-context` and
`--code-long-line` cover TextKit wrapping and source preservation. The
`--measure-editor` clock reaches caret geometry with 24 samples and ends
before compositor presentation. It covers 238105-byte Blazor, 7619360-byte
Blazor ×32 and a 216000-byte Unicode line. It leaves the larger workloads,
scroll timing, memory and the missing stock-control comparisons open.

The macOS `--measure` clock starts after input loading and stops at AppKit
bitmap rendering. The 24-point navigation and edit replay checks selection
and exact source recovery. `/usr/bin/time -l` reports the peak RSS for the
whole process. The first runs overlapped setup and other checks, so the
numbers describe these samples. Each input hash is in `workloads.jsonl`.

| Workload | Bytes | Mount ms | Seek p95 ms | Insert p95 ms | Peak RSS bytes |
| --- | ---: | ---: | ---: | ---: | ---: |
| Stock Blazor | 238105 | 682.89 | 7.58 | 6.80 | 76627968 |
| Rust Blazor | 238105 | 542.98 | 3.74 | 2.17 | 45432832 |
| Rust Blazor ×128 | 30477440 | 1503.19 | 6.08 | 8.67 | 150126592 |
| Rust million CRLF rows | 16000000 | 256.12 | 0.46 | 0.44 | 98156544 |
| Rust one Unicode line | 16000000 | 80.84 | 1.16 | 1.08 | 103317504 |

The 128-copy stock process exceeded the 180-second observation bound and
produced no timing. The launcher timed out its timing wrapper and its child
was explicitly terminated. The stock million-row process was stopped during
this cleanup and the stock oversized-line process was deferred. Wrapped
resize and first-visible-row measurements passed in their separate fixtures.
The main workload profile leaves scroll, resize and phase-specific memory open.

The macOS `ffi,collaboration` archive and Swift build ran
`--verify-collaboration` and `--verify-room` with exit 0. The first runs two
mounted replicas with explicit packet delivery and checks exact convergence,
peer caret painting, and actor-local Undo and Redo. The second used a
disposable CRLF document on the existing loopback Simple workspace host. It
exercised in-place admission, stale preview refusal, suspended-socket
offline edits, catch-up with translated peer carets, text-move Undo and
presence departure. Its exact merged source is `!one 😀\r\nsecond line?\r\n`
(the escapes denote the retained line endings). This run used explicit
suspend/resume. A subsequent `--verify-room` run with a local WebSocket
relay also exited 0. The relay held the first upgrade open, then dropped
frames and withheld pong responses on the next established connection.
The witness detected both stalls and reconnected. An earlier relay variant
answered pings during the frame drop and timed out waiting for the offline
transition. The successful run retained both transition markers and the
exact merged CRLF source.

The separate UIKit `ffi,collaboration` build wrote fresh PASS verdicts
and captured screenshots for both `--replicas` and `--room URL`.
The replica run checks visible peer cursors, departure/rejoin, relative
viewport and selection, local Undo/Redo and marked-text isolation. The
WebSocket run exercises saved preview, offline edits across reconnect,
relative presence and departure on a disposable CRLF document.

The Chromium–SwiftUI room replay exited 0 using bindings generated from the
current `ffi,collaboration` WebAssembly archive. The disposable workspace host
requires a same-origin WebSocket, so the fixture's Vite server proxied the
room path back to that loopback host. React observed the native caret at
UTF-16 offsets 4 and 1. Both hosts reached
`xone 😀\r\nsecond lineby\r\n` exactly, with SHA-256
`95292635efdb011039096da05ce7402fbcd3917b056e82093dcf80aad348f801`. The
`browser-peer-reuse/` capture includes the Chromium viewport with the native
peer caret. The room witness supplies cross-host edit and presence evidence.
The standalone native fault relay supplies frame-drop recovery evidence.

The focused SwiftUI workspace test build attempted the real table/equation,
inline math, guarded save and large plain-file witnesses with
`HICKORY_RUST_EDITOR=1 HICKORY_NATIVE_WEBVIEW_TEST=1`. SwiftPM's build database
reported that the disk was full before any selected test ran. The desktop's
enabled input sources were U.S. and the character palette. A system
composition input method, external accessibility and native Windows checks
remain open.

The focused workspace build later completed with the full Xcode toolchain
after freeing build space. Three selected macOS XCTest cases passed.
`testMountedRustWorkspaceEditsAndGuardedSave` exercised edit authority,
composition, history and source synchronization.
`testMountedRustWorkspaceFlowsInlineMathThroughProse` and
`testMountedRustWorkspaceProjectsVisibleTablesAndEquations` exercised the
mounted WebKit renderer, checked actual KaTeX output, and verified table
edits, source reveal, stale widget refusal and viewport anchoring.
The automatic large plain-file case requires the runtime override to be
unset. It passed in a separate `xcrun xctest` invocation of the same bundle.
Its initial, readable prefix is explicitly read-only while the engine
prepares the full source. The test proves exact revision adoption and input
after promotion. The handoff between those views still leaves a gap in
immediate editing and view continuity.

### Measure clip panning and resize on the Mac — 2026-12-02

The AppKit comparison now records all 24 samples for navigation, insertion,
clip panning and resize. It verifies the clip origin actually changes during
each pan and the window takes the requested width during each resize.
Both operations preserve the source selection. The final byte check follows
all operations. Clip panning uses the programmatic scroll-view path and the
timers end after an AppKit bitmap. They exclude input hardware and compositor
latency. The memory sample is process peak RSS. These runs overlapped the
focused workspace build.

The binary and input hashes, commands, statuses and raw samples are under
`target/editor-host-mac.MzwC8T/workloads-v2/`. The four Rust workloads and
the stock Blazor run exited 0. The wrapping replay also exited 0 across its
authored-line, prose and code fixtures, with separate timings for settled
wrapped rows. In the main workload replay, the Rust Unicode line used
horizontal panning. The other completed cases used vertical panning.
Each of the three large stock runs exceeded a 60-second observation window
and produced no timing. The runner terminated and reaped each process group.

| Workload | Mount ms | Seek p95 ms | Insert p95 ms | Pan p95 ms | Resize p95 ms | Peak RSS bytes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Stock Blazor | 326.22 | 3.39 | 3.09 | 1.37 | 3.33 | 83001344 |
| Rust Blazor | 120.39 | 1.12 | 0.89 | 0.54 | 1.45 | 53624832 |
| Rust Blazor ×128 | 101.08 | 1.17 | 0.78 | 0.55 | 1.54 | 153829376 |
| Rust million CRLF rows | 91.33 | 0.59 | 0.56 | 0.51 | 1.41 | 102547456 |
| Rust one Unicode line | 105.32 | 1.72 | 1.57 | 0.53 | 1.21 | 107872256 |

### Measure the same four workloads in UIKit — 2026-12-02

The arm64 iOS 27.0 simulator ran the optimized Swift witness with the
`ffi` archive recorded in `target/editor-ios-workloads.ilxLzn/binaries.sha256`.
The default and `--measure-editor` launches both wrote fresh PASS verdicts
and captured screenshots. All four full input hashes agree with the AppKit
receipts. Each workload checks source selection through 24 seeks, inserts,
resizes and whole-document scrolls. Scroll alternates between distant
native text windows. The final comparison requires exact UTF-8 source
recovery and the largest native window across the four runs is 8193 units.

| UIKit workload | Bytes | Open ms | Seek p95 ms | Insert p95 ms | Scroll p95 ms | Resize p95 ms | Peak RSS bytes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| Blazor | 238105 | 48.68 | 22.30 | 4.47 | 16.28 | 5.52 | 344522752 |
| Blazor ×128 | 30477440 | 31.42 | 18.42 | 2.79 | 0.66 | 9.23 | 390627328 |
| Million CRLF rows | 16000000 | 32.52 | 19.67 | 4.13 | 0.70 | 15.96 | 421068800 |
| Oversized Unicode line | 16000000 | 39.27 | 19.38 | 10.05 | 0.99 | 12.60 | 526958592 |

Open measures adopting text in an already mounted surface. The timings
end at native layout or caret geometry. File reads, rich workspace
capabilities, touch delivery and compositor presentation are outside these
clocks. The process high-water RSS includes the four preallocated inputs,
UIKit, SwiftUI and preceding workloads. It is cumulative and cannot
isolate memory attributable to each input. The full samples, commands and
input hashes are in `target/editor-ios-workloads.ilxLzn/`. Stock UITextView
comparisons and real keyboard composition remain open.

### Verify UIKit workspace previews and late capabilities — 2026-12-02

The Rust-enabled iOS workspace ran four hosted XCTest cases on the arm64
iOS 27.0 simulator. The first group exposed a timing flaw in the opening
grid test. The grid subview could exist before UIKit reported a source
anchor. The test passed alone. After laying out the mounted editor and
requiring a concrete source anchor before comparing it, the group passed.

The final four-case group passed with zero skips or failures. It checked
reuse of the opening grid after the complete parse, edit and Undo in a
distant table through the WebKit spreadsheet, retention of the mounted
editor and exact draft, and viewport-scoped inline equations. The
equation test now waits for rendered KaTeX HTML and checks the original
TeX annotation for each of the two visible equations. Its selection,
window, detachment and exact source assertions remain active. The result
bundle is `target/editor-ios-workloads.ilxLzn/UIKitWorkspaceKaTeX.xcresult`.

Two additional gated startup workflows passed in the hosted app. The
requested Python source was editable before the language provider
released diagnostics. Native Paste, view identity, selection, scroll,
dirty state and Undo/Redo survived the arrival of current diagnostics.
The second workflow held file-tree authority while the requested source
was already mounted and checked the late permission state on the same
view. Both cases used the regular UIKit route for the small source.
Their result bundles and receipts are under
`target/editor-ios-workloads.ilxLzn/startup/`. The read-only first preview
of files that need a bounded Rust source window remains a separate gap.

### Compare the Rust UIKit host with stock UITextView — 2026-12-02

The new `--verify-stock` launch wrote a fresh PASS verdict on the arm64
iOS 27.0 simulator. The stock and Rust controls share the same window, font
and source. The replay compares exact displayed UTF-8 and UTF-16 selection
after selecting and copying an emoji, replacing it, Undo and Redo, setting
and committing marked text, pasting the emoji, and panning. The Rust source
snapshot stays unchanged during the provisional marked state. Both editors
reached the same caret rectangle and the same hit at UTF-16 offset 490
after panning 240 points. The paired captures both show the same visible
authored rows. They have the same width and heights of 1167 and 1166
physical pixels.

The signed test binary and archive hashes, exact traces, geometry,
screenshots and launch receipt are under `target/editor-ios-stock.69fEse/`.
The case uses a source small enough to fit in one Rust window. UIKit's
public selected range describes endpoints. Directional selection, physical
pointer and keyboard interaction, system IME and external accessibility
need separate evidence.

### Drive the Rust-backed iOS workspace through accessibility — 2026-12-02

The out-of-process `testViewTogglePreservesEditorAndItsDraft` XCUITest ran
against a disposable workspace with the 238105-byte Blazor README. The
Rust-enabled app routes Markdown at this size to its Rust-backed UIKit
editor. XCTest found the `README.md` text view by accessibility label,
tapped it and typed `nested-draft`. It read the changed value through
the accessibility tree and checked that hiding and restoring Files
changed the editor width and kept the exact draft. The original on-disk
bytes were identical before and after the run.

One test passed with zero failures or skips. The build log, hashes,
automation transcript and `UIKitExternalAccessibility.xcresult` are under
`target/editor-ios-stock.69fEse/`. This run exercised UIKit accessibility
discovery and simulator typing. Apple assistive-technology behavior and
system IME composition still need separate evidence. On the Mac,
the console remained locked and the external accessibility client reported
that it did not have accessibility trust.

### Open large files in one editable Apple workspace view — 2026-12-02

The macOS and iOS workspace coordinators now mount the bounded Rust source
view directly. Rich markup and layout workers attach to that view. Opening
still needs a Rust source buffer, so creation of a rope from an ordinary
string is part of first-mount latency. Retained snapshots can be mounted
without rebuilding that rope. Permission checks still gate edits while
workspace authority is unconfirmed.

The macOS and UIKit automatic large-plain-file cases typed and undid a
change in the first mounted view. Each then delivered a different
authoritative source revision and checked same-view adoption, stale
revision refusal, a distant edit, and exact bytes after Undo. The
AppKit guarded-save and table/equation cases passed. UIKit's opening grid
promotion and viewport-scoped KaTeX cases passed in the same group as
the automatic plain-file case.

The AppKit workspace workload starts with available source and times its
construction through `displayIfNeeded`. The 238105-byte Blazor case
recorded 451.99 ms on its first mount in the run. The later 30477440-byte
case recorded 51.87 ms to first paint and 124.96 ms through gutter
attachment. The companion 2741248-byte rich CRLF source painted in
22.00 ms, attached its first grid in 115.75 ms and finished the full scan
in 3523.08 ms. These single measurements include the environment's
startup and scheduling effects. Isolated rope timings and a first-frame
latency bound remain open.

The iOS workspace run fetched the same 30477440-byte README from a
disposable loopback workspace. Its first run mounted and reached edit
authority, then timed out while waiting for line 815054 in the visible
rows. The instrumented replay reported that line and its caret at the
viewport edge, completed a distant edit and Undo, and left the fixture
file unchanged. It recorded 92.46 ms from the availability observation
to the mounted viewport and 2505.55 ms from launch to save authority.
The next run logged the target caret at y=3286.33 while the viewport
was pinned at y=5382.67. The requested line stayed mounted above the
visible rows after late layout grew the content. UIKit now gives up
bottom pinning when it would hide the explicit source target. The
focused rich workspace case checks that a shorter late block keeps the
real end visible and a taller block keeps the requested line visible.

The patched build passed both that rich case and the 128-copy Blazor
run. The hosted benchmark recorded 763.11 ms from launch to the visible
editor, 816.50 ms to save authority, 12.55 ms for the distant seek,
5.57 ms for typing and 1085.82 ms for Undo. These are individual samples
that include hosted polling and startup effects. The Undo latency
remains open for investigation.

The rebuilt standalone UIKit witness also passed its default and
`--wrap-resize` launches with fresh verdicts and captures, including the
document indicator endpoints and retained selection after resize.

Native build output, logs and result bundles are under
`target/editor-apple-first-mount.tSfP7k/`.

### Replay local UIKit history without reinstalling its text window — 2026-12-02

The disposable 30477440-byte Blazor workspace reproduced 1067.32 ms
for Undo before the fix. A diagnostic build recorded 1066.43 ms in
installing and revealing the UIKit window, 0.03 ms for the Rust replay
plan, 0.003 ms for the guarded Rust replacement and 0.83 ms for
workspace publication. The diagnostic clocks were removed from product
code.

Undo and Redo now reuse the mounted window when the verified replacement
and destination fit. UIKit receives just the changed range through its
existing text storage. The original path still installs a new window
for distant history and retains source permission and revision checks.

The first patched arm64 iOS 27.0 simulator run recorded Undo samples
of 15.85, 6.04, 5.46, 5.77, 5.48 and 6.30 ms and Redo samples of
5.66, 4.64, 5.66, 4.51 and 5.05 ms. It checked exact source, selection,
dirty state, editor identity and the mounted window through repeated
replay. Automatic large-file opening and cross-window clipboard
history passed in the same hosted group. The measurements use the
mounted window and end after the source callback. They are simulator
samples.

The second hosted run also compared the UIKit text against the Rust
slice after every replay. It passed along with the distant WebKit
table edit and Undo case. Its first Undo was 86.90 ms, followed by
11.58, 10.45, 12.57, 12.18 and 9.35 ms. Redo samples were 9.12, 7.90,
9.08, 9.47 and 10.34 ms. The on-disk fixture stayed byte-identical in
both runs. Build, profiling and test receipts are under
`target/editor-ios-undo.UGky3M/`.

### Run the UIKit workloads against stock TextKit storage — 2026-12-02

The optimized Swift 6 witness on `545a6561f` plus this change ran on the
arm64 iOS 27.0 simulator with the Rust `ffi` archive. Launches use
`--measure-stock --workload ID` or `--measure-editor --workload ID`.
Both backends use the same source generator, font, resize sequence and
text input replay.
The initial stock probe discovered that text-range reveal did not move
the viewport in this test. The final stock scroll samples use native
vertical fractions and require a changed content offset. Rust requests
the corresponding source fractions and requires a changed native window.
Both preserve the source selection. These scroll samples measure their
respective navigation paths.

All four Rust runs and the stock Blazor run recovered the exact input
bytes. The source hashes match the previous AppKit and UIKit receipts.
Peak process RSS is measured in each launch. It includes SwiftUI,
TextKit and the harness.

| Workload | Open ms | Seek p95 ms | Insert p95 ms | Scroll p95 ms | Resize p95 ms | Peak RSS bytes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Stock Blazor | 42.86 | 6.38 | 3.20 | 37.12 | 2.90 | 333692928 |
| Rust Blazor | 35.97 | 114.30 | 6.68 | 44.21 | 11.49 | 284852224 |
| Rust Blazor ×128 | 79.57 | 35.54 | 5.21 | 1.05 | 6.27 | 326696960 |
| Rust million CRLF rows | 74.98 | 34.33 | 5.99 | 1.67 | 6.16 | 300695552 |
| Rust oversized Unicode line | 73.11 | 32.25 | 14.26 | 1.73 | 12.70 | 390742016 |

The stock Blazor process mounted nearly 238000 UTF-16 units. Each Rust
process mounted at most 8193. Open ends at the first caret layout.
Operation timing ends at UIKit layout or caret geometry.

The runner stopped each of the three larger stock launches at 45 seconds
without a final verdict. Blazor ×128 and million CRLF rows reached the
third scroll sample. The oversized Unicode line reached the second
seek, insert and resize cycle. The limit includes startup and all elapsed
work in the launch. These runs provide no final source or peak-RSS receipt.

All three stock reruns reached the same stages. The follow-up build saved
open and the 24 completed seek, insert and resize samples for the two
stock workloads that entered the scroll phase. Rust Blazor passed again
with the follow-up build.

| Stock workload | Open ms | Seek p95 ms | Insert p95 ms | Resize p95 ms |
| --- | ---: | ---: | ---: | ---: |
| Blazor ×128 | 119.82 | 7.39 | 2.20 | 2.37 |
| Million CRLF rows | 17.50 | 3.75 | 2.09 | 2.24 |

The signed binary hashes, phase receipts, raw timings and screenshots
are in `target/editor-ios-stock-workloads.AHCsbU/verified/`. The follow-up
binary and intermediate receipts are in
`target/editor-ios-stock-workloads.AHCsbU/partial/`.

### Isolate the iOS Japanese keyboard setup failure — 2026-12-02

On `7801fb434`, a focused out-of-process XCUITest opened the original
238105-byte Blazor README in the Rust-enabled iOS 27.0 workspace. The
simulator's keyboard list was set to Japanese Romaji. The probe taps
the letter keys and the conversion candidate `日本`, then uses the
workspace Save action and checks the exact resulting source bytes.

The initial run used an older workspace engine and stopped at connection.
The current engine opened the editor and advanced to the keyboard query.
On a 402 × 874 point simulator display, XCTest reported a keyboard
starting at y = 891 and found no reachable letter keys. Turning off
automatic keyboard minimization in simulator preferences and rebooting
gave the same result. Repeating the interaction with the same bytes in
`README.txt` used the workspace's non-Rust UIKit editor and also found
the keyboard at y = 891 with no reachable letter keys. The source hash
was unchanged in all three editor runs. The probe never reached a
conversion or Save. System IME acceptance still requires an onscreen
keyboard with working keys.

The local probe patch, runner, screenshots, hashes and four result bundles
are under `target/editor-ios-japanese-keyboard/`.

### Identify where large stock AppKit workloads stall — 2026-12-02

On arm64 macOS 26.6, the optimized Swift 6.4 comparison built from
`f736390d3` plus phase reporting reused the AppKit Rust `ffi` archive.
Each `--measure` run used a fresh process. The four input hashes match
the previous AppKit workload receipts. The runner preserved the latest
phase and collected process peak RSS via `wait4`, including when it
terminated a stock process at the 120-second wall-clock limit.

| Stock input | Mount and first bitmap ms | Peak RSS bytes | Final recorded phase |
| --- | ---: | ---: | --- |
| Original Blazor | 314.25 | 82935808 | Exact source verified |
| Blazor ×128 | 143.61 | 2757197824 | Final insert started |
| Million CRLF rows | 95.92 | 2987311104 | Final insert started |
| Oversized Unicode line | 33107.47 | 2761965568 | First insert started |

Original Blazor completed 24 samples per operation. Its seek, insert,
vertical pan and resize p95s were 2.70, 2.57, 1.07 and 2.55 ms. The
three timed-out cases had no final p95s or byte verdicts. A main-thread
stack sample of Blazor ×128 captured the stock insertion revealing its
range through TextKit layout. The CRLF sample captured layout at the
last seek. The Unicode sample captured AppKit drawing the initial
viewport. Those samples identify work in progress at the observation
point.

The final build completed all four Rust workloads and verified exact
source bytes. Its wrapping replay also passed for the authored lines
and the four synthetic single-line cases. The final build excludes the
first timing write from the settled wrap clock. The stock runs used the
preceding build of the phase reporting change.

| Rust input | Mount ms | Seek p95 ms | Insert p95 ms | Pan p95 ms | Resize p95 ms | Peak RSS bytes |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Original Blazor | 235.37 | 0.72 | 0.61 | 0.42 | 1.04 | 53755904 |
| Blazor ×128 | 75.70 | 0.83 | 0.59 | 0.43 | 1.03 | 153878528 |
| Million CRLF rows | 67.95 | 0.56 | 0.50 | 0.39 | 1.00 | 102531072 |
| Oversized Unicode line | 78.03 | 1.40 | 1.20 | 0.38 | 0.93 | 107823104 |

The replay, binaries and input hashes, raw logs and stack samples are
under `target/editor-appkit-phase-workloads/`.

### Prepare the four Windows workload comparisons — 2026-12-02

The WinForms verifier now accepts one workload and backend per process.
Its release build on arm64 macOS using .NET SDK 10.0.401 and the
`net10.0-windows` target succeeded with zero warnings and errors. A
headless .NET run of the verifier's input generator produced the same
four byte lengths and SHA-256 sums as the AppKit workload receipts.
The build log and source hashes are under
`target/editor-windows-workloads/`.

The timed profile requires an interactive Windows desktop. Measurements,
native viewport movement, clipboard verification and screenshot capture
remain pending there. The commands are in the
[Windows host reading](../mechanisms/crates/hick-editor/windows-host.md).

### Recover a stalled iOS room connection — 2026-12-02

The optimized arm64 iOS 27.0 simulator witness built from `b8f24fadf`
plus this change used the Rust `ffi,collaboration` archive. Two mounted
UIKit editors joined a disposable CRLF document served by the loopback
workspace host. The first used the direct endpoint. The second joined
through a relay which withheld data and pong replies after the room synced.
Its old client connection closed about five seconds after the withheld pong.
The relay observed a fresh upgrade after the witness edited both sources
independently and released the fault.

The replay verified both sources converged to
`!one 😀\r\nsecond line?\r\n`, with the escapes denoting CRLF bytes.
The same editors stayed mounted and the recovering editor retained focus.
The first editor painted the translated peer caret at UTF-16 offset 21.
The recovering editor's Undo removed only its question mark from both
replicas, and Redo restored the exact merge. Closing the second room
removed its peer caret and blocked its next edit. The disposable file
matched the merged bytes after Redo.

The direct suspend/resume and packet replica launches also returned fresh
PASS verdicts. The witness type-checked with collaboration disabled.
The first attempted launch used a bare document ID and failed to join.
The launcher now uses the `doc:` room address returned for the fixture.
The relay transcript, exact source, caret geometry, verified screenshot,
build command and binary hashes are under `target/editor-ios-live-fault/`.

### Retain UIKit sample timings and memory through a stalled workload — 2026-12-02

The optimized simulator witness built from `da872401c` plus this change
recorded each completed operation and sampled the process high-water RSS
every second on a background queue. The runner launched one workload at
a time on the arm64 iOS 27.0 simulator. The three large stock runs reached
the 60-second limit. Each final memory observation was less than one
second before the limit.

| Stock workload | Open ms | Completed scroll samples ms | Last operation | Observed peak RSS bytes |
| --- | ---: | --- | --- | ---: |
| Blazor ×128 | 99.00 | 863.02, 6351.52 | Third scroll | 1185071104 |
| Million CRLF rows | 28.19 | 841.59, 5385.32 | Third scroll | 1328873472 |
| Oversized Unicode line | 10746.94 | None | Second Backspace | 2322464768 |

The two multiline runs each completed 24 seeks, inserts and resizes.
The Unicode line completed two seeks, two inserts and one resize. Its
two inserts took 10107.15 and 11438.68 ms. These partial results have no
final byte verdict. The memory readings are the process high-water mark
as of the last successful timer sample.

Stock Blazor and all four Rust workloads each completed 97 timing
samples, recovered exact source and produced a viewport image. Their
source hashes match the AppKit receipts. Stock Blazor's final peak RSS
was 329891840 bytes. The Rust workloads recorded 279691264–401162240 bytes
at final verification. The receipt table, raw timelines and binary
hashes are under `target/editor-ios-workload-phases/`.

### Replay UIKit touch delivery against the stock control — 2026-12-02

The optimized arm64 iOS 27.0 standalone witness built from `0251e3244`
plus this change ran with the Rust `ffi` archive. The out-of-process
`testUIKitWitnessTouchParity` XCTest selected both separately launched
controls through accessibility. It delivered the same double tap, typed
replacement and two opposing swipes through the simulator.

Both double taps selected UTF-16 range `{0, 4}` for `café`. Typing
`x` replaced that word and left the caret at offset 1. The exact UTF-8
hash of the authored source after replacement agreed in both launches.
Both upward swipes moved to a content offset of 681 points. The
opposite swipe returned to 16 points for stock and 29 for Rust.
The source hash and caret remained fixed through both swipes.

The initial test examined unequal starting viewports. The Rust fixture's
source installation had left an eight-point offset, so the same tap
selected the next row's first word. The verified run positions both
fixtures at the native top before the external actions. One test passed
with zero failures or skips. Paired selection and scrolled screenshots,
binary hashes, the test configuration and raw transcript are under
`target/editor-ios-touch-parity/`.

### Commit a Japanese system keyboard candidate on iOS — 2026-12-02

On `d33b8ce7b`, a standalone simulator witness linked the existing
Rust UIKit source with the `ffi` archive. Settings added Japanese Romaji
on the arm64 iOS 27.0 test simulator. Its registered input identifier was
`ja_JP-Romaji@sw=QWERTY-Japanese;hw=Automatic`. UIKit had continued to
report English and Emoji with the direct preference value from the
earlier probe. A simulator-only setup shim exposed the software keyboard
in the disposable test app.

XCTest switched to Japanese when needed, tapped the six onscreen
Romaji keys for `nihonn`, and tapped the system's `日本` candidate.
Stock UITextView and the Rust UIKit editor both displayed marked
`にほん`. Stock included that marked text in its native text value.
The Rust editor kept the authored source hash unchanged while the mark
was visible. On commit both dropped the mark, placed the caret at UTF-16
offset 2, and produced the exact expected UTF-8 with `日本` inserted
before the original CRLF fixture.

One focused XCTest passed with zero failures or skips. The standalone
witness source, keyboard setup, runtime commands, hashes, result bundle
and paired candidate and commit captures are under
`target/editor-ios-system-ime/`. The temporary apps were removed.
After restoring the simulator preferences and rebooting, a fresh probe
reported English and Emoji as the active keyboards. This receipt covers
the standalone UIKit controls. Workspace Save during system composition
and macOS system IME remain unverified.

### Guard iOS workspace Save during Japanese system composition — 2026-12-02

An out-of-process XCTest ran the Rust-enabled iOS workspace on the arm64
iOS 27.0 simulator. The copied app used its original workspace executable.
A simulator-only shim exposed the software keyboard when the text view
gained focus. The test opened a disposable 224418-byte CRLF Markdown file
from a loopback workspace and tapped an English `q` to create a draft.
It then switched to Japanese Romaji and tapped `nihonn` to produce the
system's `日本` candidate.

File → Save displayed the composition refusal while the candidate remained
available and the workspace stayed modified. A separate observer read
the exact original file bytes on disk at that point. After XCTest tapped
`日本`, the same Save action cleared the dirty indicator. The file
contained one `q日本` insertion and preserved every other byte, including
the CRLF line endings. The earlier Command-S attempt left the file
unchanged without showing the refusal.

One focused test passed with zero failures or skips. SwiftUI logged a
state-update warning after the successful Save. The executable and
fixture hashes, refusal and Save captures, runner and raw artifacts are
under `target/editor-ios-workspace-ime/`.

### Read a large iOS startup file while permission is pending — 2026-12-02

The Rust-enabled iOS 27.0 simulator app opened a 224437-byte UTF-8 Markdown
file with CRLF line endings and a path containing spaces, `#` and `%`. The
loopback relay forwarded window admission and the startup-source request to
the real engine. It held the file-tree response until the first screenshot
showed the requested text and the Read-only status.

After release, the engine returned the tree and the guarded source. The
second screenshot shows the Files entries and the Saved status. The same
source rows and `Ln 1, Col 1` remained visible. The fixture's on-disk bytes
were identical at the end. The screenshots, response order and source hash
are under `target/editor-ios-startup-large/capture/`.

An out-of-process XCTest found the editor and read its visible value before
releasing the gate. It checked that the accessibility value and editor frame
were identical once the status became Saved. A tap and typed `startup-probe`
then changed the editor value and status to Modified. The fixture file still
matched its original bytes. One test passed with zero failures or skips.
The result bundle, wire receipt and app binary hash are in
`target/editor-ios-startup-large/verified/`.

### Keep AppKit timings from interrupted workloads — 2026-12-02

The AppKit comparison now writes each completed timing before the next
operation. The stock and Rust runs on the 238105-byte Blazor README and
all five Rust wrapping cases completed with exact source recovery. The
complete runs kept their per-operation summaries.

An interrupted stock Blazor ×128 run retained six seeks and five inserts
before the first summary. A second run of the same 30477440-byte input
ended at the 55-second cutoff during insert 24. Its log retained all 24
seeks and the first 23 inserts. The seek to EOF took 17519.54 ms, and peak
RSS reached 1119780864 bytes. The cutoff preceded pan, resize and the
exact-source verdict. The receipts, raw samples and binary hashes are
under `target/editor-appkit-streaming/`.

The final comparison binary later replayed that same input and retained
24 seeks and 23 inserts. Its EOF seek took 21891.12 ms and peak RSS reached
1820491776 bytes. The host reached the disk-space cutoff during insert 24,
before the pan, resize and exact-source checks. The input and binary hashes
and timing log are under `target/editor-appkit-streaming/stock-blazor-128-roomy/`.

### Prepare a mounted WinForms room reconnect witness — 2026-12-02

The `--room-reconnect` verifier cross-built for `net10.0-windows` with
.NET SDK 10.0.401 on arm64 macOS. A focused probe using its exact relay
verified bidirectional WebSocket traffic, one-sided disconnect, and
reopening the same loopback address.

Two managed peers then used that relay and the production room transport
against a disposable Hickory engine workspace. After the relayed socket
dropped, the other peer lost its caret and continued editing. Both
replicas recovered the combined UTF-8 source with exact CRLF and
preserved actor-local Undo and Redo. The disposable workspace file
persisted those same converged bytes.
The build and transport receipts are under `target/editor-winforms-live-room/`.
A signed-in Windows run is still required for the two mounted RichEdit
controls, their caret painting, and the native history commands in the
new verifier.

### Commit a real Japanese input candidate in AppKit — 2026-12-02

An arm64 macOS 26.6 app mounted the stock NSTextView and the Rust
AppKit editor in turn on the signed-in desktop. The probe selected
`com.apple.inputmethod.Kotoeri.RomajiTyping.Japanese` in the active
AppKit input context. It constructed keyboard down and up events with
Core Graphics, then queued them through its own NSApplication event
loop. The events carried virtual key codes for `nihonn`.

Apple's input method delivered marked `日本` at UTF-16 range `{0, 2}`
in both controls. While it was marked, the Rust source snapshot
remained empty. Return ended composition and committed the same
`日本` bytes in both controls. Earlier attempts with directly
constructed NSEvents delivered literal Latin text instead.

The probe restored U.S. input. The Japanese service also enabled its
auxiliary Kana palette. A follow-up Text Input Source command disabled
that newly registered palette and the enabled-input list matched the
original byte for byte. The probe source, executable and Rust archive
hashes, traces and restoration receipts are in
`target/editor-mac-native-input/`. This run exercised the system
input service with generated key codes in a standalone window.

### Guard macOS workspace Save during Japanese system composition — 2026-12-02

A signed-in macOS 26.6 witness linked the cached macOS app modules and
mounted `WorkspaceView`. It opened a disposable 224418-byte CRLF
Markdown file through the real local workspace engine. The engine
returned the save guard, and the file size selected the bounded Rust
editor through the ordinary workspace route.

The witness queued a U.S. `q` and switched the active input context to
Japanese Romaji. The system marked `日本` at UTF-16 range `{1, 2}`.
The workspace draft still contained only the initial `q` insertion.
Invoking File Save through the workspace command catalog displayed the
composition refusal, preserved the marked candidate, and left the
fixture file byte-identical.

Return committed the candidate, and the same Save command cleared the
modified state in the same editor. Disk contained exactly `q日本` at
the start of the original source, with all original bytes and CRLFs
preserved. The replay restored the enabled input-source list. Captures,
source and binary hashes, linked module hashes and the replay are under
`target/editor-mac-workspace-ime/`.

### Measure the initial AppKit viewport independently — 2026-12-02

The `--measure-viewport` profile starts at the first mounted viewport
and runs pan and resize without a preceding seek or edit. It checks
scroll movement, selection and exact source. The optimized arm64
macOS 26.6 run verified 24 pan and 24 resize samples for each complete
case. The existing full-profile Rust Blazor run also passed.

| Input | AppKit pan / resize p95, ms | Rust pan / resize p95, ms |
| --- | ---: | ---: |
| Original Blazor | 0.97 / 2.78 | 0.48 / 1.00 |
| Blazor ×128 | 0.83 / 2.51 | 0.40 / 0.97 |
| Million CRLF rows | 1.02 / 2.42 | 0.33 / 0.92 |
| 16000000-byte Unicode line | First render interrupted | 0.63 horizontal / 1.08 |

Stock AppKit's Unicode run reached 1451950080 bytes of peak RSS
during first render and exited at the process memory limit before pan,
resize or a byte verdict. Rust reached 102793216 bytes and recovered
the exact source. Each input hash, raw timing, peak RSS, and binary
hash is under `target/editor-appkit-viewport-only/`.

### Read and edit the macOS editor through external Accessibility — 2026-12-02

An arm64 macOS 26.6 fixture mounted stock NSTextView and the Rust
AppKit text view side by side. A separate desktop automation process
found both controls as settable text areas with stable accessibility
identifiers. Both exposed the two authored rows, including the emoji
and accented word.

The external client read the selected emoji in stock NSTextView. In
the Rust control it changed the selection to `café` and read it back.
An external accessibility value write replaced `café` with `λ` in the
Rust control. The next tree observation reported the new value in the
same focused text area, with the emoji and second row still present.

The follow-up observation of the stock write failed under disk
pressure. The result covers external accessibility discovery, values,
selection and a write through the Rust control in a standalone
fixture. VoiceOver navigation and the SwiftUI workspace tree remain
separate checks. The fixture, binary hashes and observations are under
`target/editor-mac-external-ax/`.

### Receive Command-S without saving from the iOS editor — 2026-12-02

A focused out-of-process XCTest opened the 224418-byte CRLF Markdown
fixture in the Rust UIKit workspace and typed `q` into the draft. A
test-only observer in the simulator app reported the press and release
of HID usage 22, `s`, with UIKit's Command modifier. The File menu was
closed. The draft stayed modified and the on-disk file stayed original.

Tapping Save in the File menu then saved the same draft. A separate
filesystem observer verified exactly one `q` insertion and every
original byte, including CRLF. The focused test passed with zero
failures or skips. The observer source, binary hashes, key trace and
result bundle are under `target/editor-ios-save-shortcut/direct-shortcut/`
and its parent. The closed-menu keyboard route failed in this build.

### Save from the focused iOS editor with Command-S — 2026-12-02

At `22671be83`, the workspace's focused SwiftUI scene registers Save.
The strict keyboard replay passed first in a small SwiftUI scene launcher
linked to cached workspace code and then in the full Rust-enabled iOS app
built by Xcode. The full app used a test-only observer for UIKit key events.

XCTest typed `q` into the Rust editor for the 224418-byte CRLF Markdown
fixture. It observed the dirty tab and confirmed the File menu was closed.
UIKit reported press and release events for HID usage 22, `s`, with the
Command modifier. The shortcut cleared the dirty tab. A separate file
observer verified exactly one `q` insertion and every original byte,
including the CRLF line endings.

The full app run passed one test with zero failures or skips. The result
bundle and hashes are under
`target/editor-ios-save-shortcut/full-scene-command-retry/`. The UIKit
trace is `target/editor-ios-save-shortcut/full-scene-command-retry-events.log`.

### Read workspace source and selection through macOS Accessibility — 2026-12-02

An arm64 macOS 26.6 witness linked the same cached Swift workspace modules
and Rust archive as the macOS composition witness. It mounted `WorkspaceView`
against a disposable loopback engine and opened the 224418-byte CRLF fixture
through the normal workspace route. The witness reported exact source and a
mounted, editable Rust editor with a save guard. An external Accessibility
client found the Files tree, the open README tab, the source text area, and
the Saved status.

The client selected `café` and read the selection back. By the next full
observation the document-elements view had appeared and the viewport was on
the last rows. That sequence left the cause of the viewport jump open.
Setting the editor's accessible scrollbar to zero returned to the first row
and retained the selection. Selecting `🐝` then kept the first row visible and
updated the status to line 1, column 6. The external Close Files action
removed Files while the source and emoji selection remained visible.

The paste attempt left the visible draft unchanged. The fixture's disk hash
matched its starting hash. The transcript, witness source and hashes are
under `target/editor-mac-workspace-ax/`. VoiceOver and an external workspace
edit remain to be exercised.

### Check startup, editing and external frame geometry in the macOS app — 2026-12-02

The cached SwiftPM app opened the same disposable fixture through its normal
SwiftUI window. The document-elements view arrived while the first source row
and scrollbar position stayed in place. The external client's word selection
attempts returned `cannotClickOffscreenElement` even with the first row on
screen. A separate AppKit fixture measured the element frame and the viewport
for each control. Both the stock NSTextView and the Rust editor reported
whole-document element frames whose centers fell outside the viewport. The
Rust editor returned an onscreen range frame for the first word.

Command-Left and four Shift-Right presses selected `café`, which the external
client read back. Pasting `λ` replaced the word and marked the draft modified
with the first row still visible. Command-S left the draft modified in this
build. The accessible File menu had no Save item even though the packaged
catalog contained Save. Command-Z restored the original visible word and
the Saved status. The file hash still matched the initial CRLF fixture.

The transcript, executable hash and direct frame probe are under
`target/editor-mac-workspace-ax/`. The normal-window run leaves the earlier
viewport jump unexplained. A current-scene check follows.

### Register Save in the macOS workspace File menu — 2026-12-02

A focused macOS 26.6 build linked the current SwiftUI `App` declaration
against the cached workspace modules. In the baseline, the Rust editor
accepted a `q` insertion into the disposable CRLF document. Command-S left
the draft modified and File had no Save entry. Undo restored the original
draft and its exact file bytes.

With the workspace command group placed after `.newItem`, the same input
and Command-S cleared the dirty tab and showed Saved. The native File menu
then showed Save, disabled for the clean buffer, and the other workspace
file commands. An independent byte check found exactly one leading `q`
and every original byte, including all CRLF line endings. The two scene
builds, fixtures and hashes are under `target/editor-mac-save-menu/`.

The full Rust-enabled `HickorySimpleMac` Xcode target built from
`ff5b06861` and passed the same save replay on macOS 26.6. A disposable
app copy used the build's exact debug dylib. The external client inserted
`q`, observed Modified, and pressed Command-S. The dirty tab cleared,
the status reported Saved, and a separate check read the leading `q`
followed by the exact 224418 original bytes. The build log, executable
hashes and replay are under `target/editor-mac-save-menu/`.

### Guard iOS Command-S during Japanese system composition — 2026-12-02

An arm64 iOS 27.0 simulator test opened the 224418-byte CRLF fixture in
the full Rust-enabled workspace app built for `22671be83`. The app copy
loaded a test-only keyboard shim and a UIKit press observer. The shim
used the system keyboard's reported end frame to check visibility.
The text view's layout guide alone had reported 89 points with the
software keyboard fully offscreen.

XCTest tapped `q`, switched to Japanese Romaji, and tapped `nihonn` to
produce the system's `日本` candidate. With File closed, Command-S showed
the composition refusal and kept the candidate and dirty draft. The
loopback file observer read the original SHA-256 at that point. XCTest
then tapped the candidate and pressed Command-S again with File closed.
UIKit reported both Command-S presses. Saved replaced Modified, and the
file differed by exactly one `q日本` insertion with all CRLFs preserved.

One focused test passed with zero failures or skips. The result bundle,
the marked, refusal and saved captures, press trace and file hashes are
under `target/editor-ios-command-composition/command-guard-retry/`.
The replay restored the uninstrumented app and the three original
simulator keyboard preference files byte for byte before leaving the
simulator shut down.

### Check VoiceOver input delivery in the full macOS app — 2026-12-02

The full Rust-enabled macOS build opened the disposable CRLF workspace.
System Settings and the running VoiceOver process confirmed that the screen
reader was on. The external client selected `café` in the Rust editor, but
the app-targeted Control-Option-I arrived as a tab in the source editor.
The VoiceOver item chooser did not appear. Undo restored the selection's
original text and Saved. The exact on-disk source matched the initial hash.

System Settings reported VoiceOver off again and its process exited after
the replay. The observations and hashes are under
`target/editor-mac-save-menu/full-mac-voiceover/`. Spoken navigation still
requires input delivered through the desktop's global keyboard path.

</book:doc>
