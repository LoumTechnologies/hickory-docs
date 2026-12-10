<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Move native text views without rebuilding their buffers

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

The native text view brackets marked input around its actual commit. Nested
unmark calls share the outer bracket. While a template field is composing,
only the input method changes the marked text. The template completes its
mirrors and records source history after the native widget has committed.

Each cached native text view owns its UndoManager. Switching tabs must not make one source undo another source's last edit through a shared window manager. Snippet and guarded draft transactions reuse that same per-editor manager, so reparenting preserves both native typing and coordinated source history.

On Apple platforms the focused text view follows a workspace link through its
native context menu or Command+Shift+Return. The caret lookup requires the
view and link snapshot to agree with the current buffer. Outside a link, or
during marked input, the original platform editing commands handle the event.

An ordinary completion across several carets commits its complete plan through
the same native draft history. Check the original range roster against the live
editor immediately before editing, then restore the full roster for each
history direction. The primary native selection remains part of the same step.

UIKit constructs the source subclass through its designated frame/text-container initializer. Its imported TextKit convenience initializer is a class factory: a real simulator probe retained the Swift subclass but skipped its stored-property initialization, leaving owned history nil. Retain the TextKit1 storage and layout manager for the editor lifetime; changing this constructor does not replace a cached live editor. The [mounted simulator witness](../../../../mechanisms/ios-mounted-parity-acceptance.md) checks the actual runtime class, native history and source bindings rather than relying on the Swift variable’s declared type.

UIKit owns paste item resolution and supplies the target range. The mobile source
editor applies the resulting plain text through the guarded draft history used
by its other explicit edits. The inverse retains the original selection and
linked editing context. A paste into an active template field still updates
the linked fields, and a paste across multiple carets keeps their coordinated
selections together.

While a current UIKit completion list is open, the hardware arrows change its
selected row and Escape dismisses it. The same guarded row supplies the detail
and documentation shown in the caret popup and the edit accepted by Return or
Tab. Scrolling the list keeps the selected row visible without scrolling the
editor. Dismissal hides pending results for the same caret until typing or an
explicit completion request starts a new query.
The selected row may ask its producing provider for deferred documentation.
Bind that read to the popup context and the selected row. An old reply must
not replace the documentation for another row or reopen a dismissed list.

Plain paste history records exact UTF-16 replacements against the editor's
owned text storage. Apply and replay those replacements directly after checking
the source and every scalar boundary. UIKit's interactive text ranges depend on
the current layout and input state, which can change while another source tab
is active. The draft history owns Undo and Redo registration for this path.

Provider completion and other edits registered by draft history also use
literal text storage. UIKit's interactive replacement can apply smart
punctuation to a provider edit. Write the already checked replacements in
reverse source order, then restore the captured selection and viewport through
the existing history path.

A coordinated workspace change already committed the source model before
UIKit reflects it. Map the existing UTF-16 selection through the same ordered
replacements, retain the viewport and update the widget without revealing a
new caret. Explicit edits such as Paste and template completion still own
their requested selection and reveal behavior.

When an empty pane closes, the surviving editor can move to a new position in the SwiftUI tree. Keep its native editor cached for selection, scroll and undo, but give each representable a fresh host. Reparent the editor inside that host; reusing the representable root lets teardown of the old tree location interfere with its new owner.

SwiftUI owns the surrounding workspace; AppKit and UIKit own editing. Cache native views by buffer identity so changing a tab parent does not reconstruct text, undo history, selection or scroll. Delegates update only that buffer.

AppKit and UIKit move the insertion point to the end when the initial source
text is assigned. Set the native selection from the buffer before attaching the delegate.
The caret, menu position readout and first external refresh then start from the same position,
even if the reviewer has only used the workspace search sheet.

The minimap reserves forty units beside the text rather than overlaying readable lines. Its navigation changes scroll, never saved bytes. Language controls float over the editor and do not reflow it. Apple capabilities use the real backend LSP channel and retain their own snapshot guards. Native semantic styling does not replace text, preserving the platform undo and selection model.

Search matches are computed off the main actor against an exact source/options snapshot. A stale result cannot navigate or replace. The reusable source-edit callback checks source bytes, permissions, composition and non-overlapping UTF-16 ranges before unfolding and applying edits through native input APIs in one undo group. The floating panel keeps editor geometry intact. A 10,000-match limit refuses replacement of a truncated result set. Native searches skip zero-width regex matches.

Fold state belongs to the cached native editor. Discover indentation regions with a stack and UTF-16 ranges, matching TextKit's character indices. The layout delegate marks folded glyphs null and suppresses their control-character advancement, retaining the original text storage for saves, selection, language services and undo. Hidden rows are omitted from the measured rails. Before an edit, retire the folds; refuse the first edit if it would touch hidden bytes so a collapsed selection cannot silently erase unseen code. Reveals unfold first. UIKit explicitly uses TextKit 1 so the same delegate mechanism is available on both Apple platforms.

A fixed-width left gutter offers − to fold and + to unfold each visible header. It uses the same measured rows as line numbers so scrolling, wrapping and hidden rows keep controls anchored. Debugger actions stay on the right. Nested ranges remain independent, and folding is allowed on read-only files because it writes no source. Markdown additionally folds ATX and Setext headings through the next peer or ancestor. Fence markers and literal Hickory payloads suppress heading discovery, so Python comments cannot become sections. These are local structural folds; language-server ownership is independent.

A private session restore initializes selection and scroll only on a newly recovered buffer. Its pending viewport is consumed after native attachment, provided source and selection have not changed. Ordinary capability attachment never reapplies that saved viewport or replaces an existing editor.

## Keep background presentation from moving the viewport

Capture the visible character and its vertical position before changing attributes.
After TextKit lays out that character again, restore its screen position. This
keeps a table or a heading above the viewport from pulling the reader elsewhere.
Keyboard commands can still reveal their final caret after the edit transaction.
Use mapped table presentation while parsing catches up, and avoid invalidating
all glyphs when there are no table geometry changes. Selection, source and undo
remain owned by the same native text view. UIKit can lay out the caret when it
reads typing attributes. End storage batches before reading or setting those
attributes, including when a workspace rename reflects reviewed draft edits.

The existing Editor settings menu stores a formatting limit for Apple editors.
A change requests a fresh background snapshot on the same buffer. Paint the
snapshot against its exact text and refresh fonts when marks appear or disappear
even when the source itself has stayed the same.

## Keep contextual actions sparse and keep overflow literal

Offer launch at a supported file declaration, equation editing at its equation,
and recorded output at its receipt. Plain prose has no debugger actions. A line
number requests a pending breakpoint only inside a supported code body; the
adapter remains authoritative about binding or refusing it. Launch passes the
clicked line's file context with the saved-source expectation.

Measure the available slots in the single action column up to the next
populated row. Reserve the final slot for the three-dot button when actions
exceed that space. Its floating grid contains the excess icons.

Test and coverage actions open a separate workspace reading. On iOS, a choice
in the grid waits for the grid to disappear so the native presenter can mount
the reading. Deliver the request once while the exact source address and edit
revision still match. AppKit and inline actions open their readings directly.

Keep the preferred visual column in the grid across consecutive up/down moves; clamping a short cell never overwrites it. Explicit native horizontal commands, edits and pointer placement clear it. Focus and selection changes made by the navigation request are marked programmatic so they cannot clear their own goal.

Arrow navigation passes a visual caret column into the destination native field.
Apply a collapsed native selection after focus, rejecting obsolete focus requests.
Left/right remain native text-editing commands inside a cell or while text is selected. Only a collapsed caret at the matching text boundary leaves the cell. Left enters the previous cell at its end; right enters the next at its start.
Vertical movement chooses the nearest grapheme boundary at the same horizontal
position and clamps short or empty text. This avoids select-all on native focus.

Grid focus uses row/column addresses rather than UTF-16 offsets, which change as
a cell commits. Arrow keys commit through the existing guarded editor operation
and move focus to the adjacent cell. The source and grid buttons use bordered
styles, and a return-to-grid button stays available while source is visible.

## Compute search proposals without touching the editor

Search returns proposed source edits rather than a rewritten document. Keep their UTF-16 ranges and replacement text beside the exact request snapshot, so native views can validate the proposal before applying it. Interpret capture replacements consistently with the browser (`$1`, `$&`, `$$`), and discard an over-limit match set instead of silently replacing only its prefix. The [Swift search witnesses](../Tests/ParityTests.swift.md) exercise those outcomes and actual AppKit undo.

Detect indentation from nonblank source lines before inserting Tab: prefer the observed whitespace kind, infer the space unit from its common divisor, and advance partial indentation to the next stop. The edit stays on the native permission, composition and undo path.

## Preserve whitespace through native input

Enter carries only the leading whitespace before the caret and preserves the local
LF or CRLF convention. It does not strip existing trailing whitespace or guess
language syntax from a brace that might be prose or a literal. Backspace in a
space-only prefix retreats to the previous inferred indentation stop; tabs, text,
selections, composition and multiple cursors retain their existing editing paths.
Use native edit transactions so undo remains the platform's responsibility.
Android applies this policy in the input transformation, covering software input
as well as hardware keys. Hidden-source checks precede these transformations.

Indentation inference samples at most 200 initial lines and 16,384 characters.
Keep that work bounded now that Backspace can request the same policy as Tab;
large-file keystrokes must not repeatedly split the entire document. The sample
is a heuristic, not authoritative formatter configuration.

## Move through identifiers without replacing native editing

Keep Ctrl and Alt/Option independent, persisted editor preferences. Platform default
leaves the key with the host; custom movement touches only the document selection,
including read-only documents. Whole identifiers include underscores; pieces stop
at underscore gaps, camel-case transitions, acronym endings and number runs. Shift
retains the anchor so reversing direction contracts a selection before extending it.
Only the adjacent logical line is scanned; no parser, language service or document
rebuild runs for these arrows. Composition and unrelated modifier combinations stay
with the native editor. This is logical source movement, not visual bidi navigation;
platform default remains available for native linguistic and visual navigation.
Settings live in existing menus, keeping readable text spatially stable.

Smart Enter delegates to the [shared indentation mechanism](../../../smart-enter.md), then
applies one ordinary edit and its proposed caret. The complete replacement range,
including whitespace before an existing closer, passes the same hidden-source,
composition and permission checks as other edits. Changing the persisted Enter
mode affects open editors; the platform retains its own undo transaction.

Source revisions below use the [exact UTF-8 mechanism](../../../../mechanisms/native-source-revisions.md). Swift linguistic equality does not establish identical program bytes. The buffer and language snapshots retain their String-facing renderer API, while exact revision values drive observation and source-derived work.

Only the message composer supplies a submit callback to the native editor.
AppKit intercepts Return before native newline handling. UIKit registers Return
for Send and Shift+Return for newline insertion. Both platforms defer to
marked-text composition. Refresh the callback when reattaching a cached editor
so a key cannot send through an obsolete pane.

Find captures the source revision before starting background work. A large
clean file uses the retained saved snapshot before its first edit. Both literal
modes scan bounded windows of the snapshot. Match Case searches UTF-8 in Rust.
The default mode calls the same [Foundation matcher](https://unicode-org.github.io/icu/userguide/strings/regexp.html#case-insensitive-matching)
on each window to preserve full Unicode case folding. A literal can expand
across a window edge, so reserve lookahead before deciding which starts the
window owns. Carry a crossing match's end into the next window to preserve
nonoverlapping results and return authored UTF-16 offsets.
Arbitrary regex can inspect the whole input, so its worker still receives the
whole String.
Find Next and Apple replacements compare the retained source with the mounted
editor through Rust. When restoring a pane created a new handle for the same
text, commit against the mounted revision after verifying the bytes.

<ui:copy id="simple-native-search-model">
struct NativeSourceEdit: Equatable, Sendable { var range: NSRange; var text: String }
struct NativeSearchRequest: Equatable, Sendable {
    var source: ExactSourceText; var query: String; var replacement: String; var caseSensitive: Bool; var regex: Bool
    var revision: UUID? = nil

    init(source: ExactSourceText, query: String, replacement: String, caseSensitive: Bool, regex: Bool, revision: UUID? = nil) {
        self.source = source; self.query = query; self.replacement = replacement
        self.caseSensitive = caseSensitive; self.regex = regex; self.revision = revision
    }

    init(source: String, query: String, replacement: String, caseSensitive: Bool, regex: Bool) {
        self.init(source: ExactSourceText(source), query: query, replacement: replacement, caseSensitive: caseSensitive, regex: regex)
    }

    static func == (lhs: Self, rhs: Self) -> Bool {
        lhs.revision == rhs.revision && lhs.caseSensitive == rhs.caseSensitive && lhs.regex == rhs.regex &&
            exactUTF8(lhs.query, rhs.query) && exactUTF8(lhs.replacement, rhs.replacement) &&
            (lhs.revision != nil || lhs.source == rhs.source)
    }
}
struct NativeSearchResult: Sendable {
    var edits: [NativeSourceEdit] = []; var error = ""

    mutating func append(_ match: NativeSourceEdit) -> Bool {
        guard edits.count < 10_000 else {
            self = NativeSearchResult(error: "Too many matches. Narrow your search before replacing.")
            return false
        }
        edits.append(match)
        return true
    }
}
func nativeSearch(_ request: NativeSearchRequest) -> NativeSearchResult {
    guard !request.query.isEmpty else { return NativeSearchResult() }
    #if (os(macOS) || HICKORY_IOS_RUST_EDITOR) && canImport(HickoryRustEditor)
    if !request.regex, request.caseSensitive, let snapshot = request.source.retainedSnapshot {
        return nativeLiteralSearch(request, snapshot: snapshot)
    }
    #endif
    do {
        let pattern = request.regex ? request.query : NSRegularExpression.escapedPattern(for: request.query)
        let expression = try NSRegularExpression(pattern: pattern, options: request.caseSensitive ? [.anchorsMatchLines] : [.anchorsMatchLines, .caseInsensitive])
        #if (os(macOS) || HICKORY_IOS_RUST_EDITOR) && canImport(HickoryRustEditor)
        if !request.regex, let snapshot = request.source.retainedSnapshot {
            return nativeLiteralSearch(request, snapshot: snapshot, caseless: expression)
        }
        #endif
        let text = request.source.text
        let source = text as NSString
        var result = NativeSearchResult()
        expression.enumerateMatches(in: text, options: .reportProgress, range: NSRange(location: 0, length: source.length)) { match, _, stop in
            if Task.isCancelled { stop.pointee = true; return }
            guard let match, match.range.length > 0 else { return }
            var replacement = request.replacement
            if request.regex {
                let groups = (0..<match.numberOfRanges).map { index -> String in
                    let range = match.range(at: index); return range.location == NSNotFound ? "" : source.substring(with: range)
                }
                replacement = nativeSearchReplacement(replacement, groups)
            }
            if !result.append(NativeSourceEdit(range: match.range, text: replacement)) { stop.pointee = true }
        }
        return result
    } catch { return NativeSearchResult(error: "Invalid regular expression. Check the pattern and try again.") }
}

#if (os(macOS) || HICKORY_IOS_RUST_EDITOR) && canImport(HickoryRustEditor)
private func nativeLiteralSearch(_ request: NativeSearchRequest, snapshot: RustEditorSnapshot,
                                 caseless: NSRegularExpression? = nil) -> NativeSearchResult {
    let length = snapshot.length
    let width = request.query.utf16.count
    if caseless == nil, width > length { return NativeSearchResult() }
    let window = max(65_536, width)
    // A full case fold emits 1 to 3 scalars per scalar (Unicode CaseFolding).
    // Each input scalar occupies at most two UTF-16 units. Allow both expansion
    // directions before assigning starts to a window.
    let maximumMatchWidth = caseless == nil ? width : min(width, Int.max / 6) * 6
    let lookahead = maximumMatchWidth - 1
    func scalarEdge(_ offset: Int) -> Int { snapshot.line(at: offset) == nil ? offset + 1 : offset }
    var result = NativeSearchResult()
    var start = 0
    while start < length, !Task.isCancelled, result.error.isEmpty {
        let boundary = scalarEdge(start + min(window, length - start))
        let end = scalarEdge(boundary + min(lookahead, length - boundary))
        var consumed = boundary
        func accept(_ match: Range<Int>) -> Bool {
            guard !Task.isCancelled, match.lowerBound < boundary else { return false }
            consumed = max(consumed, match.upperBound)
            return result.append(NativeSourceEdit(range: NSRange(location: match.lowerBound, length: match.count),
                                                  text: request.replacement))
        }
        if let caseless {
            guard let text = snapshot.string(in: start..<end) else {
                return NativeSearchResult(error: "The current source could not be searched.")
            }
            // Ordinary windows already provide frequent cancellation points.
            // Keep progress callbacks when a very long literal widens one.
            let options: NSRegularExpression.MatchingOptions = end - start > 1_048_576 ? .reportProgress : []
            caseless.enumerateMatches(in: text, options: options,
                                      range: NSRange(location: 0, length: end - start)) { match, _, stop in
                if Task.isCancelled { stop.pointee = true; return }
                guard let match, match.range.length > 0 else { return }
                let lower = start + match.range.location
                if !accept(lower..<(lower + match.range.length)) { stop.pointee = true }
            }
        } else if !snapshot.visitLiteralMatches(request.query, in: start..<end, accept) {
            return NativeSearchResult(error: "The current source could not be searched.")
        }
        start = consumed
    }
    return result
}
#endif
// Use the editor's $1 / $& / $$ replacement vocabulary rather than ICU templates.
func nativeSearchReplacement(_ template: String, _ groups: [String]) -> String {
    let expression = try! NSRegularExpression(pattern: #"\$([$&]|\d+)"#)
    let source = template as NSString
    var result = template
    for token in expression.matches(in: template, range: NSRange(location: 0, length: source.length)).reversed() {
        let key = source.substring(with: token.range(at: 1))
        var value = source.substring(with: token.range)
        if key == "$" { value = "$" }
        else if key == "&" { value = groups.first ?? "" }
        else {
            for length in stride(from: key.count, through: 1, by: -1) {
                if let number = Int(key.prefix(length)), number > 0, number < groups.count {
                    value = groups[number] + key.dropFirst(length); break
                }
            }
        }
        result = (result as NSString).replacingCharacters(in: token.range, with: value)
    }
    return result
}
func validSourceEdits(_ edits: [NativeSourceEdit], length: Int) -> Bool {
    var end = 0
    for edit in edits.sorted(by: { $0.range.location < $1.range.location }) {
        guard edit.range.location >= end, edit.range.location <= length, edit.range.length >= 0, edit.range.length <= length - edit.range.location else { return false }
        end = edit.range.location + edit.range.length
    }
    return !edits.isEmpty
}
</ui:copy>

## Apply proposals through the retained native views

A folded section can cover hosted content. Apply its source ranges before
assigning a replacement height or mounting a preview. Hide retained tables,
diagrams and output views so their native state can return when the section
opens. Math already uses the same fold test to retire its projected glyphs.

The controllers below own composition, selection, permission and undo checks. Search and completion use the same callback, so neither gains a separate bypass around native editing policy.

## Replace table source with a source-backed grid

The spreadsheet is a child view inside the retained native text view. It shows lettered columns, numbered rows and editable cells, with a bounded viewport for large tables. Before a grid commit, make the source view the native undo owner and retain its selection and viewport through the following scan. A focus-loss commit cannot reenter itself. Return or leaving a cell commits through the same source snapshot and permission checks as other contextual edits. Revealing source changes presentation only. The [AppKit witness](../Tests/ParityTests.swift.md) checks the grid's actual frame, the position of following prose, source identity and undo; it does not certify iOS gestures.

A locally bundled instance of the established spreadsheet replaces the small grid only after its ready message. Until then the native cells remain readable and editable. The page has no network access; its three formula operations use the existing Engine transport. Revision, current source, permission and native edit checks precede every replacement. Both AppKit and UIKit keep their text storage and undo path. Height reports update layout attributes, never source bytes; the two hosts reserve the same bounded height. The embedded page can neither navigate to remote content nor choose an arbitrary backend route. Resolve the bundled page's local file URL before using it for both the WebKit load and the exact URL checks. An unresolved bundle path can leave the mounted WebView on the native fallback even when the assets exist.

While a parse catches up after an edit, the retained grid can still show and select
cells. The exact parse restores write authority even if it measures the same
table rectangle. Both hosts refresh the existing child in that case so a grid
cannot stay read-only after an unrelated source edit. When an early source
preview gains its connection and write permissions, publish those capabilities
to the same spreadsheet so language discovery and calculation can retry.

On macOS the bundled controls overlay the nearest numbered document lines
before and after the table. The column letters stay at the top of the grid.
Native layout measures the grid alone, while the WebView extends into the
nearby lines. Its visible and interactive regions grow together when the
controls appear. In Editor settings, authors can reserve space for controls
inside the table's bounds. Document layout ignores focus in either mode. While a source
scan is pending, keep the mounted grid and its measured row-number band.
Render the controls from the table's permissions and admit each write from its
own exact source check. Its source gutter reads the bundled
grid's measured visible rows, then converts the WebView coordinates through
the native scroll viewport. This preserves alignment during independent table
scrolling and resizing. The same mounted range suppresses the source numbers
until the source is revealed. A gutter click uses the current grid's row
selection path. The geometry bridge cannot grant source writes. The native
fallback paints a continuous number background beside its editable cells.

<ui:copy id="simple-native-table-grid">
import SwiftUI
import CoreText
import WebKit
// The grid is hosted inside the text view at a source-backed layout anchor.
// Cell commits go through the editor's snapshot/permission guard and native undo.
struct NativeTableGrid: View {
    @WorkspaceEditorPalette private var previewPalette: IDEEditorTheme
    var table: InlineTable; var source: String; var buffer: DocumentBuffer
    var previewOnly = false
    @State private var caretTarget: Int?
    @State private var caretRequest = GridCaretRequest()
    @State private var preferredX: CGFloat?
    @State private var sharedReady = false
    @State private var legacyFocused = false
    private var showShared: Bool { !previewOnly && sharedReady && !legacyFocused }
    var body: some View {
        ZStack {
            legacyBody.opacity(showShared ? 0 : 1).allowsHitTesting(!showShared).accessibilityHidden(showShared)
            if !previewOnly {
                VStack(spacing: 0) {
                    NativeSpreadsheet(table: table, source: source, buffer: buffer,
                                      externalRowGutter: showShared && buffer.presentsTableNumberGutter, onReady: { sharedReady = true }, onUnavailable: { sharedReady = false })
                }.opacity(showShared ? 1 : 0).allowsHitTesting(showShared).accessibilityHidden(!showShared)
            }
        }
    }
    private var legacyBody: some View {
        VStack(spacing: 0) {
            ScrollView([.horizontal, .vertical]) {
                LazyVStack(alignment: .leading, spacing: 0) {
                    HStack(spacing: 0) {
                        rowNumber("#")
                        ForEach(0..<(table.rows.map(\.count).max() ?? 0), id: \.self) { column in
                            Text(tableColumnName(column)).font(.system(size: 12, weight: .semibold)).frame(width: 140, height: 28).border(.secondary.opacity(0.3))
                        }
                    }
                    ForEach(table.rows.indices, id: \.self) { row in
                        HStack(spacing: 0) {
                            rowNumber(String(row + 1))
                            ForEach(table.rows[row].indices, id: \.self) { column in
                                NativeGridCell(cell: table.rows[row][column], row: row, source: source, buffer: buffer, previewOnly: previewOnly, request: caretTarget == row * 10000 + column ? caretRequest : nil, onFocus: { if caretTarget != row * 10000 + column { caretTarget = nil; preferredX = nil } }, move: { dr, dc, x in
                                    let nextRow = min(max(0, row + dr), table.rows.count - 1)
                                    let nextColumn = min(max(0, column + dc), table.rows[nextRow].count - 1)
                                    guard nextRow != row || nextColumn != column else { return }
                                    let goal = dc == 0 ? preferredX ?? x : x
                                    preferredX = dc == 0 ? goal : nil
                                    caretRequest = GridCaretRequest(x: goal, edge: dc)
                                    caretTarget = nextRow * 10000 + nextColumn
                                }, onCaretActivity: { preferredX = nil }, onEditing: { legacyFocused = $0 }).frame(width: 140, height: 28).border(.secondary.opacity(0.3))
                            }
                        }
                    }
                }
            }
        }.background(previewPalette.surface).border(.secondary.opacity(0.4)).accessibilityElement(children: .contain).accessibilityLabel("Inline table grid")
    }

    private func rowNumber(_ label: String) -> some View {
        Text(label)
            .font(.system(.caption, design: .monospaced))
            .foregroundStyle(.secondary)
            .padding(.trailing, 5)
            .frame(width: 32, height: 28, alignment: .trailing)
            .background(Color.accentColor.opacity(0.12))
    }
}
// The retained table bytes are a layout anchor, not a source insertion target.
// Include both boundaries: backspace at the first character would otherwise
// delete the preceding newline, and the final boundary still belongs to its row.
func tableCaretHidden(_ selection: NSRange, tables: [NSRange]) -> Bool {
    selection.length == 0 && tables.contains { selection.location >= $0.location && selection.location <= NSMaxRange($0) }
}
func tableSourceEditHitsGrid(_ range: NSRange, selection: NSRange, tables: [NSRange]) -> Bool {
    tableCaretHidden(selection, tables: tables) || tables.contains {
        NSIntersectionRange($0, range).length > 0 || range.length == 0 && range.location >= $0.location && range.location <= NSMaxRange($0)
    }
}
func selectionAfterSourceEdit(_ selection: NSRange, edit: NativeSourceEdit) -> NSRange {
    let delta = edit.text.utf16.count - edit.range.length
    func map(_ offset: Int) -> Int {
        if offset <= edit.range.location { return offset }
        if offset >= NSMaxRange(edit.range) { return offset + delta }
        return edit.range.location + edit.text.utf16.count
    }
    let start = map(selection.location), end = map(NSMaxRange(selection))
    return NSRange(location: start, length: max(0, end - start))
}
func tableColumnName(_ index: Int) -> String {
    var value = index + 1, name = ""
    while value > 0 { value -= 1; name = String(UnicodeScalar(65 + value % 26)!) + name; value /= 26 }
    return name
}
// Navigation carries a visual column, not a text selection. Match a grapheme
// boundary nearest that column, clamping short/empty cells without splitting emoji.
// Only a collapsed caret at the text edge belongs to table navigation. Let
// native text editing handle interior motion and collapse/extend selections.
func gridHorizontalExit(_ selection: NSRange, length: Int, direction: Int) -> Bool {
    selection.length == 0 && selection.location >= 0 && selection.location <= length &&
        (direction < 0 ? selection.location == 0 : direction > 0 && selection.location == length)
}
struct GridCaretRequest: Equatable { var id = UUID(); var x: CGFloat = 0; var edge = 0 }
func gridCaretOffset(_ text: String, request: GridCaretRequest, measure: (String) -> CGFloat) -> Int {
    let ns = text as NSString
    if request.edge < 0 { return ns.length }
    if request.edge > 0 { return 0 }
    var boundaries = [0], count = 0
    for character in text { count += String(character).utf16.count; boundaries.append(count) }
    var low = 0, high = boundaries.count - 1
    while low < high {
        let mid = (low + high) / 2
        if measure(ns.substring(to: boundaries[mid])) < request.x { low = mid + 1 } else { high = mid }
    }
    if low > 0 && abs(measure(ns.substring(to: boundaries[low - 1])) - request.x) <= abs(measure(ns.substring(to: boundaries[low])) - request.x) { low -= 1 }
    return boundaries[low]
}
private struct NativeGridCell: View {
    var cell: InlineCell; var row: Int; var source: String; var buffer: DocumentBuffer
    var previewOnly: Bool
    @State private var draft = ""
    @State private var notice = ""
    var request: GridCaretRequest?; var onFocus: () -> Void; var move: (Int, Int, CGFloat) -> Void
    var onCaretActivity: () -> Void = {}
    var onEditing: (Bool) -> Void = { _ in }
    @State private var committing = false
    private func commit() {
        guard !previewOnly, !committing, !exactUTF8(draft,cell.value) else { return }
        committing = true; defer { committing = false }
        if !exactUTF8(buffer.inlineMarkup.source,source) || buffer.applyTableEdit?(NativeSourceEdit(range: cell.range, text: inlineCellText(draft, format: cell.format, delimiter: cell.delimiter)), source) != true { notice = "Table changed. Reopen the cell and try again." }
    }
    var body: some View {
        GridCellField(text: $draft, request: request, readOnly: previewOnly || buffer.readOnly, onFocus: { onEditing(true); onFocus() }, onCommit: { commit(); onEditing(false) },
            onArrow: { dr, dc, x in commit(); move(dr, dc, x) }, onCaretActivity: onCaretActivity)
            .padding(.horizontal, 5)
            .accessibilityLabel("Row \(row + 1), column \(tableColumnName(cell.column))")
            .onAppear { draft = cell.value }.onChange(of: cell.value) { _, value in draft = value }
            .onDisappear { commit(); onEditing(false) }.help(notice.isEmpty ? "Edit cell; press Return to apply" : notice)
    }
}
#if os(macOS)
import AppKit
struct GridCellField: NSViewRepresentable {
    @Binding var text: String
    var request: GridCaretRequest?; var readOnly: Bool; var onFocus: () -> Void; var onCommit: () -> Void; var onArrow: (Int, Int, CGFloat) -> Void
    var onCaretActivity: () -> Void = {}
    func makeCoordinator() -> Coordinator { Coordinator(self) }
    func makeNSView(context: Context) -> NSTextField {
        let field = NSTextField(); field.isBordered = false; field.drawsBackground = false
        field.font = .systemFont(ofSize: 13); field.focusRingType = .none; field.delegate = context.coordinator
        return field
    }
    func updateNSView(_ field: NSTextField, context: Context) {
        context.coordinator.parent = self
        if !exactUTF8(field.stringValue,text) { field.stringValue = text }
        field.isEditable = !readOnly; field.isSelectable = true
        guard let request, context.coordinator.applied != request.id else { return }
        DispatchQueue.main.async { [weak field, weak coordinator = context.coordinator] in
            guard let field, let coordinator, coordinator.parent.request?.id == request.id, let window = field.window else { return }
            coordinator.applyingRequest = true; defer { coordinator.applyingRequest = false }
            window.makeFirstResponder(field)
            guard let editor = field.currentEditor() as? NSTextView else { return }
            let font = field.font ?? .systemFont(ofSize: 13)
            let offset = gridCaretOffset(field.stringValue, request: request) { ($0 as NSString).size(withAttributes: [.font: font]).width }
            editor.setSelectedRange(NSRange(location: offset, length: 0)); coordinator.applied = request.id
        }
    }
    final class Coordinator: NSObject, NSTextFieldDelegate {
        var parent: GridCellField; var applied: UUID?; var applyingRequest = false
        init(_ parent: GridCellField) { self.parent = parent }
        private var mouseMonitor: Any?
        deinit { if let mouseMonitor { NSEvent.removeMonitor(mouseMonitor) } }
        func controlTextDidBeginEditing(_ notification: Notification) {
            if !applyingRequest { parent.onCaretActivity() }
            parent.onFocus()
            if let mouseMonitor { NSEvent.removeMonitor(mouseMonitor) }
            if let field = notification.object as? NSTextField, let editor = field.currentEditor() as? NSTextView {
                mouseMonitor = NSEvent.addLocalMonitorForEvents(matching: [.leftMouseDown, .leftMouseDragged]) { [weak self, weak editor] event in
                    if let editor, event.window === editor.window, editor.bounds.contains(editor.convert(event.locationInWindow, from: nil)) { self?.parent.onCaretActivity() }
                    return event
                }
            }
        }
        func controlTextDidChange(_ notification: Notification) {
            if !applyingRequest { parent.onCaretActivity() }
            if let field = notification.object as? NSTextField { parent.text = field.stringValue }
        }
        func controlTextDidEndEditing(_ notification: Notification) {
            if let mouseMonitor { NSEvent.removeMonitor(mouseMonitor); self.mouseMonitor = nil }
            parent.onCommit()
        }
        func control(_ control: NSControl, textView: NSTextView, doCommandBy command: Selector) -> Bool {
            guard !textView.hasMarkedText() else { return false }
            let name = NSStringFromSelector(command)
            if name != "moveUp:" && name != "moveDown:" { parent.onCaretActivity() }
            let delta: (Int, Int)
            switch name {
            case "moveUp:": delta = (-1, 0)
            case "moveDown:": delta = (1, 0)
            case "moveLeft:":
                guard gridHorizontalExit(textView.selectedRange(), length: (textView.string as NSString).length, direction: -1) else { return false }
                delta = (0, -1)
            case "moveRight:":
                guard gridHorizontalExit(textView.selectedRange(), length: (textView.string as NSString).length, direction: 1) else { return false }
                delta = (0, 1)
            case "insertNewline:": parent.onCommit(); return true
            default: return false
            }
            let offset = min((textView.string as NSString).length, NSMaxRange(textView.selectedRange()))
            let prefix = (textView.string as NSString).substring(to: offset)
            let x = (prefix as NSString).size(withAttributes: [.font: textView.font ?? NSFont.systemFont(ofSize: 13)]).width
            parent.onArrow(delta.0, delta.1, x); return true
        }
    }
}
#else
import UIKit
final class GridKeyboardField: UITextField {
    var onArrow: ((Int, Int) -> Void)?
    var onCaretActivity: (() -> Void)?
    override func touchesBegan(_ touches: Set<UITouch>, with event: UIEvent?) { onCaretActivity?(); super.touchesBegan(touches, with: event) }
    override var keyCommands: [UIKeyCommand]? {
        guard markedTextRange == nil else { return super.keyCommands }
        var inputs = [UIKeyCommand.inputUpArrow, UIKeyCommand.inputDownArrow]
        if let selected = selectedTextRange {
            let start = offset(from: beginningOfDocument, to: selected.start)
            let end = offset(from: beginningOfDocument, to: selected.end)
            let range = NSRange(location: start, length: end - start), length = (text ?? "").utf16.count
            if gridHorizontalExit(range, length: length, direction: -1) { inputs.append(UIKeyCommand.inputLeftArrow) }
            if gridHorizontalExit(range, length: length, direction: 1) { inputs.append(UIKeyCommand.inputRightArrow) }
        }
        return (inputs.map {
            let command = UIKeyCommand(input: $0, modifierFlags: [], action: #selector(arrow(_:))); command.wantsPriorityOverSystemBehavior = true; return command
        }) + (super.keyCommands ?? [])
    }
    @objc private func arrow(_ command: UIKeyCommand) {
        switch command.input { case UIKeyCommand.inputUpArrow: onArrow?(-1, 0); case UIKeyCommand.inputDownArrow: onArrow?(1, 0); case UIKeyCommand.inputLeftArrow: onArrow?(0, -1); default: onArrow?(0, 1) }
    }
}
struct GridCellField: UIViewRepresentable {
    @Binding var text: String
    var request: GridCaretRequest?; var readOnly: Bool; var onFocus: () -> Void; var onCommit: () -> Void; var onArrow: (Int, Int, CGFloat) -> Void
    var onCaretActivity: () -> Void = {}
    func makeCoordinator() -> Coordinator { Coordinator(self) }
    func makeUIView(context: Context) -> GridKeyboardField {
        let field = GridKeyboardField(); field.font = .systemFont(ofSize: 13); field.borderStyle = .none
        field.onCaretActivity = { [weak coordinator = context.coordinator] in coordinator?.parent.onCaretActivity() }
        field.delegate = context.coordinator; field.addTarget(context.coordinator, action: #selector(Coordinator.changed(_:)), for: .editingChanged)
        field.onArrow = { [weak field, weak coordinator = context.coordinator] dr, dc in
            guard let field, let coordinator else { return }
            let offset = field.selectedTextRange.map { field.offset(from: field.beginningOfDocument, to: $0.end) } ?? 0
            let prefix = ((field.text ?? "") as NSString).substring(to: offset)
            let x = (prefix as NSString).size(withAttributes: [.font: field.font ?? UIFont.systemFont(ofSize: 13)]).width
            coordinator.parent.onArrow(dr, dc, x)
        }
        return field
    }
    func updateUIView(_ field: GridKeyboardField, context: Context) {
        context.coordinator.parent = self
        if !exactUTF8(field.text,text) { context.coordinator.applyingRequest = true; field.text = text; context.coordinator.applyingRequest = false }
        field.isEnabled = !readOnly
        field.accessibilityHint = readOnly ? "This cell is read-only." : nil
        field.toolTip = field.accessibilityHint
        guard let request, context.coordinator.applied != request.id else { return }
        DispatchQueue.main.async { [weak field, weak coordinator = context.coordinator] in
            guard let field, let coordinator, coordinator.parent.request?.id == request.id, field.window != nil else { return }
            coordinator.applyingRequest = true; defer { coordinator.applyingRequest = false }
            field.becomeFirstResponder()
            let offset = gridCaretOffset(field.text ?? "", request: request) { ($0 as NSString).size(withAttributes: [.font: field.font ?? UIFont.systemFont(ofSize: 13)]).width }
            if let position = field.position(from: field.beginningOfDocument, offset: offset) { field.selectedTextRange = field.textRange(from: position, to: position); coordinator.lastSelection = NSRange(location: offset, length: 0) }
            coordinator.applied = request.id
        }
    }
    final class Coordinator: NSObject, UITextFieldDelegate {
        var parent: GridCellField; var applied: UUID?; var applyingRequest = false; var lastSelection: NSRange?
        init(_ parent: GridCellField) { self.parent = parent }
        @objc func changed(_ field: UITextField) { parent.onCaretActivity(); parent.text = field.text ?? "" }
        func textFieldDidChangeSelection(_ textField: UITextField) {
            let selection = textField.selectedTextRange.map { NSRange(location: textField.offset(from: textField.beginningOfDocument, to: $0.start), length: textField.offset(from: $0.start, to: $0.end)) }
            if !applyingRequest && textField.isFirstResponder && selection != nil && selection != lastSelection { parent.onCaretActivity() }
            lastSelection = selection
        }
        func textFieldDidBeginEditing(_ textField: UITextField) { if !applyingRequest { parent.onCaretActivity() }; parent.onFocus() }
        func textFieldDidEndEditing(_ textField: UITextField) { parent.onCommit() }
        func textFieldShouldReturn(_ textField: UITextField) -> Bool { parent.onCommit(); return false }
    }
}
#endif

struct NativeTableNumberRow: Equatable, Identifiable {
    var id: Int
    var top: CGFloat
    var height: CGFloat
    var selected: Bool
}

struct NativeTableNumberPlacement: Identifiable {
    var id: UUID
    var viewport: CGRect
    var band: Range<CGFloat>
    var rows: [NativeTableNumberRow]
    var sourceLines: ClosedRange<Int>?
    var selectRow: (Int) -> Void

    func replaces(_ line: DebugLine) -> Bool {
        sourceLines?.contains(line.line) ?? (viewport.minY..<viewport.maxY).contains(line.y + line.height / 2)
    }
}

// Local shared spreadsheet: only guarded edits, formula RPC and viewport
// geometry cross this boundary. Geometry is scoped to the displayed revision.

@MainActor final class NativeTableCoordinator: NSObject, WKNavigationDelegate, WKScriptMessageHandler {
    var table: InlineTable; var source: String; var buffer: DocumentBuffer
    weak var view: WKWebView?
    var onReady: () -> Void
    var revision = UUID().uuidString
    var ready = false
    var mounted = true
    var onUnavailable: () -> Void = {}
    var allowedURL: URL?
    private var identity: [ExactSourceText?] = []
    private var displayedRevision: String?
    private var displayedCalculationRevision: String?
    private let gutterID = UUID()
    private var externalRowGutter = false
    private var reserveControlSpace = false
    #if os(macOS)
    weak var scrollAnchor: NativeTableScrollAnchor?
    private var controlPlacement: NativeTableControlPlacement?
    private var controlVisibility = (before: false, after: false)
    #endif
    private var documentControls: Bool {
        #if os(macOS)
        return scrollAnchor != nil && externalRowGutter && !reserveControlSpace &&
            table.range.location > 0 && NSMaxRange(table.range) < source.utf16.count
        #else
        return false
        #endif
    }
    private var scrollAnchorAvailable: Bool {
        #if os(macOS)
        return scrollAnchor != nil
        #else
        return false
        #endif
    }
    private struct RowGutter: Equatable {
        var sourceIdentity: UUID
        var revision: String
        var band: Range<CGFloat>
        var rows: [NativeTableNumberRow]
        var sourceLines: ClosedRange<Int>?
    }
    private var rowGutter: RowGutter?
    private var acceptedSource: String?
    private var acceptedRange: NSRange?
    private var writable: Bool { !buffer.readOnly && (exactUTF8(buffer.inlineMarkup.source,source) || exactUTF8(acceptedSource,source)) }
    func update(table: InlineTable, source: String, externalRowGutter: Bool = false, reserveControlSpace: Bool = false) {
        self.externalRowGutter = externalRowGutter
        self.reserveControlSpace = reserveControlSpace
        if !externalRowGutter { retireRowGutter() }
        // A SwiftUI render can arrive with the old model before parsing has
        // caught up with a write this grid already acknowledged.
        if let acceptedSource, !exactUTF8(acceptedSource, source),
           buffer.sourceRevision.matches(acceptedSource) { return }
        self.table = table; self.source = source
        if exactUTF8(acceptedSource,source), let range = acceptedRange { self.table.range = range }
        display()
        #if os(macOS)
        layoutDocumentControls()
        #endif
    }
    init(table: InlineTable, source: String, buffer: DocumentBuffer, onReady: @escaping () -> Void) { self.table = table; self.source = source; self.buffer = buffer; self.onReady = onReady }
    var previewTheme: IDEEditorTheme? { didSet { updatePreviewAppearance() } }
    private var appliedPreviewTheme: IDEEditorTheme?

    private func updatePreviewAppearance() {
        guard ready, let theme = previewTheme, appliedPreviewTheme != theme, let view else { return }
        appliedPreviewTheme = theme
        view.evaluateJavaScript(theme.previewAppearanceScript, completionHandler: nil)
    }

    func display(force: Bool = false) {
        guard ready, NSMaxRange(table.range) <= (source as NSString).length else { return }
        let format = table.rows.first?.first?.format ?? "csv"
        let delimiter = table.rows.first?.first?.delimiter ?? ","
        let header = inlineTableAttribute("header", table: table, source: source) != "false"
        let language = inlineTableAttribute("language", table: table, source: source)
        let tableID = inlineTableAttribute("id", table: table, source: source)
        let document = buffer.file.doc_id
        let readOnly = buffer.readOnly
        let writeAllowed = writable && buffer.sourceRevision.matches(source)
        let hasFormulaEngine = buffer.receiptEngine != nil
        let documentPath = buffer.openDiagramFile == nil ? nil : buffer.file.path
        let key = [source, String(readOnly), String(hasFormulaEngine), NSStringFromRange(table.range), format, delimiter, documentPath,
                   String(header), language, tableID, document, String(externalRowGutter),
                   String(writeAllowed), String(reserveControlSpace), String(documentControls)].map { $0.map(ExactSourceText.init) }
        if key != identity { identity = key; revision = UUID().uuidString }
        // Geometry refreshes share this same source snapshot. Replacing it
        // during a gesture would retire the grid's current selection handlers.
        let calculationRevision = buffer.receiptRevision
        guard force || displayedRevision != revision || displayedCalculationRevision != calculationRevision else { return }
        displayedRevision = revision
        displayedCalculationRevision = calculationRevision
        var snapshot: [String: Any] = [
            "revision": revision, "source": (source as NSString).substring(with: table.range),
            "format": format, "delimiter": delimiter, "readonly": readOnly, "header": header,
        ]
        snapshot["externalRowGutter"] = externalRowGutter
        snapshot["reserveControlSpace"] = reserveControlSpace || (!documentControls && externalRowGutter && scrollAnchorAvailable)
        snapshot["documentControls"] = documentControls
        snapshot["writeAllowed"] = writeAllowed
        snapshot["calculationRevision"] = calculationRevision
        snapshot["hasFormulaEngine"] = hasFormulaEngine
        snapshot["language"] = language
        snapshot["documentPath"] = documentPath
        if let tableID {
            var context: [String: Any] = ["source": source, "table": tableID]
            context["document"] = document
            snapshot["scope"] = context
        }
        send("update", snapshot)
    }
    fileprivate func retireRowGutter() {
        guard rowGutter != nil else { return }
        rowGutter = nil
        // Representable updates and dismantles can run during a SwiftUI pass.
        let id = gutterID
        Task { @MainActor [weak self, weak buffer] in
            if self?.rowGutter == nil { buffer?.tableNumberGutters.removeValue(forKey: id) }
        }
    }

    private func receiveRowGutter(_ event: [String: Any]) {
        guard externalRowGutter, let top = event["top"] as? Double, let bottom = event["bottom"] as? Double,
              top.isFinite, bottom.isFinite, top >= 0, bottom >= top, bottom <= 10_000,
              let values = event["rows"] as? [[Double]], values.count <= 256 else { return }
        var rows: [NativeTableNumberRow] = []
        for value in values {
            guard value.count == 4, let row = Int(exactly: value[0]), row > (rows.last?.id ?? 0),
                  value[1].isFinite, value[2].isFinite, value[2] > 0,
                  value[1] < bottom, value[1] + value[2] > top else { return }
            rows.append(NativeTableNumberRow(id: row, top: value[1], height: value[2], selected: value[3] == 1))
        }
        let starts = buffer.inlineMarkup.lineStarts
        let lines: ClosedRange<Int>? = exactUTF8(buffer.inlineMarkup.source, source) && table.range.length > 0
            ? inlineLineAt(table.range.location, starts: starts)...inlineLineAt(NSMaxRange(table.range) - 1, starts: starts)
            : nil
        let measured = RowGutter(sourceIdentity: buffer.sourceEditIdentity, revision: revision,
                                 band: top..<bottom, rows: rows, sourceLines: lines)
        if measured != rowGutter {
            rowGutter = measured
            buffer.tableNumberGutters[gutterID] = { [weak self] in self?.numberPlacement() }
        }
    }

    private func numberPlacement() -> NativeTableNumberPlacement? {
        guard mounted, ready, externalRowGutter, let view, view.window != nil,
              let gutter = rowGutter else { return nil }
        #if os(macOS)
        let grid = (scrollAnchor as NSView?) ?? view
        guard let clip = grid.enclosingScrollView?.contentView,
              !grid.isHiddenOrHasHiddenAncestor, !view.isHidden else { return nil }
        let projected = grid.convert(grid.bounds, to: clip)
        let top = clip.isFlipped ? projected.minY - clip.bounds.minY : clip.bounds.maxY - projected.maxY
        #else
        var ancestor = view.superview
        while let node = ancestor, !(node is UIScrollView) {
            guard !node.isHidden else { return nil }
            ancestor = node.superview
        }
        guard let scroll = ancestor as? UIScrollView, !scroll.isHidden, !view.isHidden else { return nil }
        let projected = view.convert(view.bounds, to: scroll)
        let top = projected.minY - scroll.bounds.minY
        #endif
        guard !projected.isEmpty else { return nil }
        let viewport = CGRect(x: 0, y: top, width: projected.width, height: projected.height)
        // The grid stays mounted while a parse or new measurement is in
        // flight. Its physical viewport still replaces the source line.
        let current = gutter.sourceIdentity == buffer.sourceEditIdentity && gutter.revision == revision
        return NativeTableNumberPlacement(id: gutterID, viewport: viewport, band: gutter.band, rows: gutter.rows,
                                          sourceLines: current ? gutter.sourceLines : nil, selectRow: { [weak self] row in
            guard let self, gutter.revision == self.revision, self.numberPlacement() != nil else { return }
            #if os(macOS)
            let extend = NSApp.currentEvent?.modifierFlags.contains(.shift) == true
            if let window = view.window {
                let responder = window.firstResponder as? NSView
                if responder !== view && responder?.isDescendant(of: view) != true {
                    window.makeFirstResponder(view)
                }
            }
            #else
            let extend = false
            #endif
            self.send("selectRow", ["revision": self.revision, "row": row, "extend": extend])
        })
    }

    #if os(macOS)
    fileprivate func layoutDocumentControls() {
        guard mounted, let anchor = scrollAnchor, let web = view as? NativeTablePortalWebView else { return }
        guard anchor.window != nil, !anchor.bounds.isEmpty,
              let clip = anchor.enclosingScrollView?.contentView, let editor = clip.documentView else {
            if web.superview !== anchor { web.removeFromSuperview() }
            return
        }
        web.isHidden = anchor.isHiddenOrHasHiddenAncestor
        if !documentControls || web.isHidden {
            if web.superview !== anchor { anchor.addSubview(web) }
            if web.frame != anchor.bounds { web.frame = anchor.bounds }
            web.updateHitAreas(nil)
            if controlPlacement != nil {
                controlPlacement = nil
                controlVisibility = (false, false)
                send("placeControls", NSNull())
            }
            return
        }

        let rect = anchor.convert(anchor.bounds, to: clip)
        let top = clip.isFlipped ? rect.minY - clip.bounds.minY : clip.bounds.maxY - rect.maxY
        let excluded = buffer.tableNumberGutters.values.compactMap { $0() }
        let lines = anchor.numberedRows.filter { row in
            row.height > 0 && !excluded.contains { $0.replaces(row) }
        }
        let tableLines: ClosedRange<Int>?
        if buffer.sourceRevision.matches(source), let markup = buffer.currentInlineMarkup, table.range.length > 0 {
            let first = inlineLineAt(table.range.location, starts: markup.lineStarts)
            let last = inlineLineAt(NSMaxRange(table.range) - 1, starts: markup.lineStarts)
            tableLines = first...last
        } else {
            tableLines = nil
        }
        let placement = NativeTableControlPlacement(tableTop: top, height: rect.height,
                                                    lines: lines, tableLines: tableLines)
        let editorRect = anchor.convert(anchor.bounds, to: editor)
        let frame = CGRect(x: editorRect.minX,
                           y: editorRect.minY - (editor.isFlipped ? placement.leading : placement.trailing),
                           width: editorRect.width, height: rect.height + placement.leading + placement.trailing)
        if web.superview !== editor { editor.addSubview(web, positioned: .above, relativeTo: nil) }
        if web.frame != frame { web.frame = frame }
        if placement != controlPlacement {
            controlPlacement = placement
            send("placeControls", placement.message)
        }
        let grid = CGRect(x: 0, y: placement.leading, width: frame.width, height: rect.height)
        let strips = [(controlVisibility.before, placement.before), (controlVisibility.after, placement.after)]
        let active = strips.compactMap { visible, line -> CGRect? in
            guard visible, let line else { return nil }
            return CGRect(x: 0, y: placement.leading + line.offset, width: frame.width, height: line.height)
        }
        web.updateHitAreas([grid] + active)
    }

    #endif

    private func send(_ method: String, _ value: Any) {
        guard let data = try? JSONSerialization.data(withJSONObject: value, options: [.fragmentsAllowed]), let json = String(data: data, encoding: .utf8) else { return }
        view?.evaluateJavaScript("globalThis.hickoryTable?." + method + "(" + json + ")", completionHandler: nil)
    }
    func userContentController(_ controller: WKUserContentController, didReceive message: WKScriptMessage) {
        guard mounted, view != nil, message.frameInfo.isMainFrame, message.frameInfo.request.url?.isFileURL == true,
              message.frameInfo.request.url == allowedURL, let event = message.body as? [String: Any], let kind = event["kind"] as? String else { return }
        if kind == "ready" {
            ready = true
            appliedPreviewTheme = nil
            updatePreviewAppearance()
            display(force: true)
            onReady()
            return
        }
        if kind == "unavailable" { ready = false; onUnavailable(); return }
        if kind == "formula" {
            guard let id = event["id"] as? Int, let operation = event["operation"] as? String, ["languages", "evaluate", "trace"].contains(operation) else { return }
            let engine = buffer.receiptEngine
            Task { [weak self] in
                do {
                    guard let engine else { throw EngineError(message: "Reconnect to the workspace to evaluate formulas. Table source is still editable.") }
                    var body: [String: Any]? = operation == "languages" ? nil : ["language": event["language"] as? String ?? "", "rows": event["rows"] as? [[String]] ?? []]
                    if let context = event["scope"] as? [String: Any] { body?["scope"] = context }
                    let result: NativeTableJSON = try await engine.request(operation == "languages" ? "GET" : "POST", "/api/formula/" + operation, body: body)
                    self?.reply(id, result.object, nil)
                } catch { self?.reply(id, NSNull(), error.localizedDescription) }
            }
            return
        }
        #if os(macOS)
        if kind == "controls", event["revision"] as? String == revision {
            controlVisibility = (event["before"] as? Bool == true, event["after"] as? Bool == true)
            layoutDocumentControls()
            return
        }
        #endif
        guard event["revision"] as? String == revision, buffer.sourceRevision.matches(source) else { display(force: kind == "change"); return }
        if kind == "row-gutter" { receiveRowGutter(event); return }
        if kind == "link", table.rows.first?.first?.format == "markdown", let href = event["href"] as? String {
            buffer.openDiagramFile?(href)
            return
        }
        if kind == "height", let height = event["height"] as? Double, height.isFinite {
            let measured = min(1200, max(30, height))
            if buffer.tableHeights[table.id] != measured {
                buffer.tableHeights[table.id] = measured
                buffer.renderMarkup?()
            }
            return
        }
        if kind == "change" {
            guard writable, let value = event["source"] as? String, value.utf16.count <= 1_000_000 else {
                display(force: true); return
            }
            let edit = NativeSourceEdit(range: table.range, text: value)
            acceptedSource = (source as NSString).replacingCharacters(in: table.range, with: value)
            acceptedRange = NSRange(location: table.range.location, length: value.utf16.count)
            if buffer.applyTableEdit?(edit, source) == true {
                table.range.length = value.utf16.count; source = buffer.text
            } else { acceptedSource = nil; acceptedRange = nil }
            display(force: true)
        }
    }
    private func reply(_ id: Int, _ value: Any, _ error: String?) {
        guard let data = try? JSONSerialization.data(withJSONObject: [id, value, error as Any? ?? NSNull()]), let json = String(data: data, encoding: .utf8) else { return }
        view?.evaluateJavaScript("globalThis.hickoryTable?.reply(..." + json + ")", completionHandler: nil)
    }
    func webViewWebContentProcessDidTerminate(_ webView: WKWebView) { ready = false; onUnavailable() }
    func webView(_ webView: WKWebView, didFailProvisionalNavigation navigation: WKNavigation!, withError error: Error) {
        ready = false; onUnavailable()
    }
    func webView(_ webView: WKWebView, decidePolicyFor navigationAction: WKNavigationAction, decisionHandler: @escaping (WKNavigationActionPolicy) -> Void) {
        decisionHandler(navigationAction.targetFrame?.isMainFrame != false && navigationAction.request.url == allowedURL ? .allow : .cancel)
    }
}
// Preserve arbitrary host JSON without evaluating or interpreting formula values locally.
indirect enum NativeTableJSON: Decodable {
    case value(Any), array([NativeTableJSON]), object([String: NativeTableJSON])
    init(from decoder: Decoder) throws {
        let c = try decoder.singleValueContainer()
        if c.decodeNil() { self = .value(NSNull()) }
        else if let v = try? c.decode(Bool.self) { self = .value(v) }
        else if let v = try? c.decode(String.self) { self = .value(v) }
        else if let v = try? c.decode(Double.self) { self = .value(v) }
        else if let v = try? c.decode([NativeTableJSON].self) { self = .array(v) }
        else { self = .object(try c.decode([String: NativeTableJSON].self)) }
    }
    var object: Any { switch self { case .value(let v): return v; case .array(let v): return v.map(\.object); case .object(let v): return v.mapValues(\.object) } }
}
@MainActor func makeNativeTableView(_ coordinator: NativeTableCoordinator, resource: URL? = nil) -> WKWebView {
    let configuration = WKWebViewConfiguration(); configuration.websiteDataStore = .nonPersistent()
    configuration.userContentController.add(coordinator, name: "table")
    configuration.userContentController.addUserScript(WKUserScript(source: "globalThis.hickoryTableMode = true", injectionTime: .atDocumentStart, forMainFrameOnly: true))
    #if os(macOS)
    configuration.userContentController.addUserScript(WKUserScript(source: """
        const wheelContainment = document.createElement('style');
        wheelContainment.textContent = 'html, body, .table-panel__scroll { overscroll-behavior: contain; }';
        document.head.append(wheelContainment);
        """, injectionTime: .atDocumentEnd, forMainFrameOnly: true))
    let view = NativeTablePortalWebView(frame: .zero, configuration: configuration)
    view.underPageBackgroundColor = .clear
    #else
    let view = WKWebView(frame: .zero, configuration: configuration)
    #endif
    coordinator.view = view; view.navigationDelegate = coordinator
    let owner = Bundle(for: MathCoordinator.self)
    let roots = [Bundle.main.resourceURL, Bundle.main.bundleURL, owner.resourceURL, owner.bundleURL, URL(fileURLWithPath: CommandLine.arguments[0]).deletingLastPathComponent()].compactMap { $0 }
    if let file = resource ?? nativeMathResource(roots: roots, requireSpreadsheet: true) {
        let local = file.standardizedFileURL.resolvingSymlinksInPath()
        coordinator.allowedURL = local
        view.loadFileURL(local, allowingReadAccessTo: local.deletingLastPathComponent())
    }
    return view
}
private let reserveTableControlSpaceKey = "editor.reserveTableControlSpace"

struct NativeSpreadsheet: View {
    @AppStorage(reserveTableControlSpaceKey) private var reserveControlSpace = false
    var table: InlineTable; var source: String; var buffer: DocumentBuffer; var externalRowGutter: Bool
    var onReady: () -> Void; var onUnavailable: () -> Void = {}
    var body: some View {
        #if os(macOS)
        NativeSpreadsheetView(calculationRevision: buffer.receiptRevision, permissionsReadOnly: buffer.readOnly,
                              document: buffer.file.doc_id, table: table, source: source, buffer: buffer,
                              externalRowGutter: externalRowGutter, reserveControlSpace: reserveControlSpace,
                              onReady: onReady, onUnavailable: onUnavailable,
                              numberedRows: reserveControlSpace ? [] : buffer.visibleDebugLines)
        #else
        NativeSpreadsheetView(calculationRevision: buffer.receiptRevision, permissionsReadOnly: buffer.readOnly,
                              document: buffer.file.doc_id, table: table, source: source, buffer: buffer,
                              externalRowGutter: externalRowGutter, reserveControlSpace: reserveControlSpace,
                              onReady: onReady, onUnavailable: onUnavailable)
        #endif
    }
}
#if os(macOS)
struct NativeTableControlPlacement: Equatable {
    struct Line: Equatable {
        var offset: CGFloat
        var height: CGFloat
        var message: [String: CGFloat] { ["offset": offset, "height": height] }
    }

    var before: Line?
    var after: Line?
    var leading: CGFloat { max(0, -(before?.offset ?? 0)) }
    var trailing: CGFloat

    init(tableTop: CGFloat, height: CGFloat, lines: [DebugLine], tableLines: ClosedRange<Int>?) {
        let bottom = tableTop + height
        // While the source scan is pending, TextKit's view and line bounds
        // still locate neighbors. Their independent rounding can differ.
        let tolerance = 0.75
        let previous = lines.last { row in
            tableLines.map { row.line < $0.lowerBound } ?? (row.y + row.height <= tableTop + tolerance)
        }
        let next = lines.first { row in
            tableLines.map { row.line > $0.upperBound } ?? (row.y >= bottom - tolerance)
        }
        before = previous.map { Line(offset: $0.y - tableTop, height: $0.height) }
        after = next.map { Line(offset: $0.y - tableTop, height: $0.height) }
        trailing = max(0, after.map { $0.offset + $0.height - height } ?? 0)
    }

    var message: [String: Any] {
        ["leading": leading, "before": before.map { $0.message as Any } ?? NSNull(),
         "after": after.map { $0.message as Any } ?? NSNull()]
    }
}

// The anchor occupies just the grid's source-backed layout. Its one WKWebView
// can extend into the neighboring lines as a sibling of the other previews.
final class NativeTableScrollAnchor: NSView {
    let browser: WKWebView
    weak var coordinator: NativeTableCoordinator?
    var numberedRows: [DebugLine] = []
    override var isFlipped: Bool { true }

    init(browser: WKWebView, coordinator: NativeTableCoordinator) {
        self.browser = browser
        self.coordinator = coordinator
        super.init(frame: .zero)
        addSubview(browser)
    }

    required init?(coder: NSCoder) { fatalError("init(coder:) has not been implemented") }
    override func layout() { super.layout(); coordinator?.layoutDocumentControls() }
    override func viewDidMoveToWindow() { super.viewDidMoveToWindow(); coordinator?.layoutDocumentControls() }
    override func viewDidHide() { super.viewDidHide(); coordinator?.layoutDocumentControls() }
    override func viewDidUnhide() { super.viewDidUnhide(); coordinator?.layoutDocumentControls() }
}

private final class NativeTablePortalWebView: WKWebView {
    private var activeRects: [CGRect]?
    private let visibleMask = CAShapeLayer()

    func updateHitAreas(_ topDownRects: [CGRect]?) {
        let localRects = topDownRects?.map { rect in
            isFlipped ? rect : CGRect(x: rect.minX, y: bounds.height - rect.maxY, width: rect.width, height: rect.height)
        }
        guard activeRects != localRects || visibleMask.frame != bounds else { return }
        activeRects = localRects
        guard let localRects else { layer?.mask = nil; return }
        wantsLayer = true
        let path = CGMutablePath()
        localRects.forEach { path.addRect($0) }
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        visibleMask.frame = bounds
        visibleMask.path = path
        layer?.mask = visibleMask
        CATransaction.commit()
    }

    override func hitTest(_ point: NSPoint) -> NSView? {
        if let activeRects, !activeRects.contains(where: { $0.contains(convert(point, from: superview)) }) { return nil }
        return super.hitTest(point)
    }
}

struct NativeSpreadsheetView: NSViewRepresentable {
    @WorkspaceEditorPalette private var previewPalette: IDEEditorTheme
    var calculationRevision: String
    var permissionsReadOnly: Bool
    var document: String?
    var table: InlineTable; var source: String; var buffer: DocumentBuffer; var externalRowGutter: Bool; var reserveControlSpace: Bool; var onReady: () -> Void; var onUnavailable: () -> Void = {}
    var numberedRows: [DebugLine]
    func makeCoordinator() -> NativeTableCoordinator { NativeTableCoordinator(table: table, source: source, buffer: buffer, onReady: onReady) }
    func makeNSView(context: Context) -> NativeTableScrollAnchor {
        let coordinator = context.coordinator
        let anchor = NativeTableScrollAnchor(browser: makeNativeTableView(coordinator), coordinator: coordinator)
        coordinator.scrollAnchor = anchor
        return anchor
    }
    func updateNSView(_ anchor: NativeTableScrollAnchor, context: Context) {
        context.coordinator.previewTheme = previewPalette
        anchor.numberedRows = numberedRows
        context.coordinator.onReady = onReady
        context.coordinator.onUnavailable = onUnavailable
        context.coordinator.update(table: table, source: source, externalRowGutter: externalRowGutter, reserveControlSpace: reserveControlSpace)
    }
    static func dismantleNSView(_ anchor: NativeTableScrollAnchor, coordinator: NativeTableCoordinator) {
        coordinator.mounted = false
        coordinator.retireRowGutter()
        anchor.browser.removeFromSuperview()
        anchor.browser.stopLoading()
        anchor.browser.configuration.userContentController.removeScriptMessageHandler(forName: "table")
        anchor.browser.navigationDelegate = nil
    }
}
#else
struct NativeSpreadsheetView: UIViewRepresentable {
    @WorkspaceEditorPalette private var previewPalette: IDEEditorTheme
    var calculationRevision: String
    var permissionsReadOnly: Bool
    var document: String?
    var table: InlineTable; var source: String; var buffer: DocumentBuffer; var externalRowGutter: Bool; var reserveControlSpace: Bool; var onReady: () -> Void; var onUnavailable: () -> Void = {}
    func makeCoordinator() -> NativeTableCoordinator { NativeTableCoordinator(table: table, source: source, buffer: buffer, onReady: onReady) }
    func makeUIView(context: Context) -> WKWebView { makeNativeTableView(context.coordinator) }
    func updateUIView(_ view: WKWebView, context: Context) { context.coordinator.previewTheme = previewPalette; context.coordinator.onReady = onReady; context.coordinator.onUnavailable = onUnavailable; context.coordinator.update(table: table, source: source, externalRowGutter: externalRowGutter, reserveControlSpace: reserveControlSpace) }
    static func dismantleUIView(_ view: WKWebView, coordinator: NativeTableCoordinator) { coordinator.mounted = false; coordinator.retireRowGutter(); view.stopLoading(); view.configuration.userContentController.removeScriptMessageHandler(forName: "table"); view.navigationDelegate = nil }
}
#endif

</ui:copy>

TextKit keeps the first source character as a layout anchor with the grid's height. Null glyphs and zero control-character advancement remove the remaining source rows from layout. The hosting view occupies that reserved rectangle, so the table replaces its lines instead of covering readable prose. Source edits retire obsolete ranges immediately; background scanning attaches current ranges again without rewriting text. The source caret is suppressed throughout each grid’s retained range, including its layout anchor. A new source edit or Delete aimed there is refused without changing presentation. Backspace at the first boundary must also be refused, because deleting the preceding newline could change the table’s Markdown context. Authors reveal source explicitly with Edit source. Grid cell inputs keep their own normal carets. Registered native undo/redo is already an authorized reversal of the editor’s own change; allow it through the hidden-byte guard so a rebuilt grid cannot consume the undo without changing text.

Equations use one control glyph at their full syntax range’s start and null glyphs
for the remaining retained bytes. TextKit gives that anchor the typesetter’s
measured width; following prose therefore flows immediately after an inline
formula. The line fragment grows only enough for tall fractions or display math.
A math element consumes one measured row, including its tags and internal newlines.
We do not add a second paragraph of preview whitespace. Execution terminals keep
their separate output rows.

Each typesetter measurement is checked against the current source and rendered
item before changing layout. Content stays literal until the engine responds;
source mode, folds and obsolete callbacks cannot hide a newer revision. Tapping a
formula reveals source, and typing into hidden math first reveals it without
applying that edit. Explicit contextual edits retain the existing snapshot,
permission, composition and undo checks. Presentation never replaces storage bytes.

Chrome buttons share the paint-only feedback style in `WorkspaceView.swift`.
The floating find panel uses its reveal modifier; source text and editor layout
remain outside the animation scope. Gutter popovers keep native presentation.

Saved resource adoption uses the same guarded native draft history as completion and snippet actions. Clamp the forward selection to the new source, but retain the exact prior selection and snippet context for Undo; saved disk and index authority remain outside native text history.

When a resource publication retargets a mounted UIKit editor, reflect the
adopted path in its accessibility label independently of text updates. Move
and its inverse can keep the same text and widget, so the text comparison
alone cannot refresh the path exposed to assistive technology.

Applying multiple reviewed replacements through UIKit text ranges produced
different bytes from the workspace plan. Confirm the plan against the mounted
storage, then reflect it using exact UTF-16 storage coordinates. Keep
coordinated Undo bound to the same draft the user reviewed.
[Mounted TypeScript witness](../../../../mechanisms/ios-mounted-parity-acceptance.md#replay-the-exact-draft-from-a-multi-edit-typescript-refactoring)

AppKit text, selection and Undo stay in the existing text view. Clip bounds
changes coalesce into gutter measurement. Those changes do not need to
recompute the rich views already attached to the content. When formatting
can move text, preserve a source anchor from the laid-out viewport without
asking TextKit to shape the whole file.
Navigation may need to reveal folded or projected source. A selection-only
command uses the same exact-source check but leaves those presentations in place.
When the workspace changes the secondary selections, update their existing
overlay even if the primary caret and scroll position stayed still.

On iOS, publish Tab and Return on the native responder while the current
caret offer is available. Marked text and the ordinary editing commands keep
their existing routing whenever no offer owns the key.

Resolve the preferred family while the native editor mounts. Prose,
headings and emphasis share the selected family and literal marks select
the fixed-width face. The setting lives with editor navigation and
appearance, so both editable and read-only source views pick it up.

<ui:copy id="simple-7fad175521-0">
// Only inspect the current logical line. Identifier movement never waits for parsing.
private let simpleWholeWord = try! NSRegularExpression(pattern: #"[\p{L}\p{N}_][\p{L}\p{M}\p{N}_\u200C\u200D]*"#)
private let simpleWordPieces = try! NSRegularExpression(pattern: #"(?:\p{Lu}\p{M}*)+(?=\p{Lu}\p{M}*\p{Ll})|(?:\p{Lu}\p{M}*)?(?:\p{Ll}\p{M}*)+|(?:\p{Lu}\p{M}*)+|(?:\p{N}\p{M}*)+|\p{L}[\p{L}\p{M}\u200C\u200D]*"#)
func simpleWordOffset(_ source: String, at offset: Int, forward: Bool, pieces: Bool) -> Int {
    let text = source as NSString
    let probe = !forward && offset > 0 ? offset - 1 : offset
    let line = text.lineRange(for: NSRange(location: probe, length: 0))
    let matches = (pieces ? simpleWordPieces : simpleWholeWord).matches(in: text.substring(with: line), range: NSRange(location: 0, length: line.length))
    if forward { return matches.map { line.location + NSMaxRange($0.range) }.first { $0 > offset } ?? NSMaxRange(line) }
    return matches.map { line.location + $0.range.location }.last { $0 < offset } ?? line.location
}
// Theme values are workspace presentation. A palette switch never replaces
// the cached text view, source buffer, or platform input session.
// Apply the recorded-origin treatment after syntax colors. Collect the
// replacements first so enumeration never observes its own mutations.
private func paintNativeDiagnosticMarks(_ storage: NSMutableAttributedString, marks: [NativeDiagnosticMark]) {
    let whole = NSRange(location: 0, length: storage.length)
    storage.removeAttribute(.underlineStyle, range: whole)
    storage.removeAttribute(.underlineColor, range: whole)
    let style = NSUnderlineStyle.single.rawValue | NSUnderlineStyle.patternDot.rawValue
    for mark in marks where mark.range.location < storage.length && NSMaxRange(mark.range) <= storage.length {
        #if os(macOS)
        let color: NSColor = mark.severity == 1 ? .systemRed : mark.severity == 2 ? .systemOrange : .secondaryLabelColor
        #else
        let color: UIColor = mark.severity == 1 ? .systemRed : mark.severity == 2 ? .systemOrange : .secondaryLabel
        #endif
        storage.addAttributes([.underlineStyle: style, .underlineColor: color], range: mark.range)
    }
}

private func fadeNativeAuthorship(_ storage: NSMutableAttributedString, ranges: [Range<Int>]) {
    var colors: [(NSRange, IDEEditorTheme.NativeColor)] = []
    for range in ranges where range.upperBound <= storage.length {
        storage.enumerateAttribute(.foregroundColor, in: NSRange(location: range.lowerBound, length: range.count)) { value, part, _ in
            if let color = value as? IDEEditorTheme.NativeColor { colors.append((part, color)) }
        }
    }
    for (range, color) in colors {
        #if os(macOS)
        let alpha = color.alphaComponent
        #else
        let alpha = color.cgColor.alpha
        #endif
        storage.addAttribute(.foregroundColor, value: color.withAlphaComponent(alpha * NativeRecordedAuthorship.agentOpacity), range: range)
    }
}

</ui:copy>

## Resolve Markdown typography before parsing

Use the document path to select the base face as soon as its text opens.
The app preference follows both editable and read-only editors. Open Sans
uses the bundled regular, bold, italic and bold italic faces at 16 points
for prose. Inline code, fences and literate code bodies use the editor's
monospace family at 90 percent of the prose size. Standalone source keeps
its 13-point base font.

<ui:copy id="apple-markdown-font-theme">
enum MarkdownProseFont: String, CaseIterable {
    case openSans, serif, systemSansSerif

    static let preference = "editor.markdownProseFont"
    static let defaultChoice = Self.openSans

    var title: String {
        switch self {
        case .openSans: return "Open Sans"
        case .serif: return "Serif"
        case .systemSansSerif: return "System sans-serif"
        }
    }
}

private func completionColor(_ role: String) -> Color {
    switch role {
    case "method": return .purple
    case "property": return .blue
    case "type": return .teal
    case "keyword": return .orange
    default: return .primary
    }
}

struct IDEEditorTheme: Equatable {
    enum Role: Int, CaseIterable {
        case background, foreground, gutter, selection, keyword, string, number, comment, function, type, property

        init(token: String) {
            let kind = token.hasPrefix("syntax-") ? String(token.dropFirst(7)) : token
            switch kind {
            case "keyword", "modifier": self = .keyword
            case "type", "class", "struct", "interface", "enum": self = .type
            case "function", "method": self = .function
            case "string", "regexp": self = .string
            case "number", "enumMember": self = .number
            case "comment": self = .comment
            default: self = .property
            }
        }
    }

    static let preference = "editor.studioPalette"
    var studio = false
    var dark = false
    var proseFont = MarkdownProseFont.defaultChoice
    private static let classicLight = [0xffffff, 0x202020, 0x666666, 0xadd6ff, 0x0000b8, 0xa31515, 0x08785b, 0x387033, 0x795e26, 0x267269, 0x005a88]
    private static let classicDark = [0x1e1e1e, 0xd4d4d4, 0xa0a0a0, 0x264f78, 0x569cd6, 0xce9178, 0xb5cea8, 0x83a672, 0xdcdcaa, 0x4ec9b0, 0x9cdcfe]
    private static let studioLight = [0xf6f8fa, 0x24292f, 0x57606a, 0xc7dbf4, 0x8125a1, 0x174c8c, 0x15613b, 0x57606a, 0x634390, 0x185f79, 0x0757a1]
    private static let studioDark = [0x202632, 0xe2e8f0, 0xa5b1c2, 0x3d4d70, 0xd8a8fc, 0xa5d6ff, 0x8bdab0, 0xa5b1c2, 0xc4b5fd, 0x7dd3fc, 0xa3befa]

    #if os(macOS)
    typealias NativeColor = NSColor
    typealias NativeFont = NSFont
    #else
    typealias NativeColor = UIColor
    typealias NativeFont = UIFont
    #endif

    static let proseSize: CGFloat = 16
    static let markdownCodeSize: CGFloat = proseSize * 0.9

    static let font = monospace(size: 13)
    static let markdownCodeFont = monospace(size: markdownCodeSize)

    private static func monospace(size: CGFloat) -> NativeFont {
        NativeFont(name: "Menlo-Regular", size: size) ?? .monospacedSystemFont(ofSize: size, weight: .regular)
    }

    enum ProseFace: String, CaseIterable {
        case regular = "Regular", bold = "Bold", italic = "Italic", boldItalic = "BoldItalic"

        var openSansName: String { "OpenSans-" + rawValue }
        var isBold: Bool { self == .bold || self == .boldItalic }
        var isItalic: Bool { self == .italic || self == .boldItalic }
    }

    // Register the exact bundled faces once, using either Apple packaging layout.
    private static let bundledFaces: Set<String> = Set(ProseFace.allCases.compactMap { face in
        guard let url = simpleResource(face.openSansName, withExtension: "ttf") else { return nil }
        _ = CTFontManagerRegisterFontsForURL(url as CFURL, .process, nil)
        return face.openSansName
    })

    func prose(_ face: ProseFace = .regular, size: CGFloat = IDEEditorTheme.proseSize) -> NativeFont {
        if proseFont == .openSans, Self.bundledFaces.contains(face.openSansName),
           let font = NativeFont(name: face.openSansName, size: size) { return font }

        let system = NativeFont.systemFont(ofSize: size, weight: face.isBold ? .bold : .regular)
        var descriptor = system.fontDescriptor
        if proseFont == .serif { descriptor = descriptor.withDesign(.serif) ?? descriptor }
        #if os(macOS)
        if face.isItalic { descriptor = descriptor.withSymbolicTraits(descriptor.symbolicTraits.union(.italic)) }
        return NSFont(descriptor: descriptor, size: size) ?? system
        #else
        if face.isItalic { descriptor = descriptor.withSymbolicTraits(descriptor.symbolicTraits.union(.traitItalic)) ?? descriptor }
        return UIFont(descriptor: descriptor, size: size)
        #endif
    }

    static func isMarkdown(_ path: String) -> Bool {
        ["md", "markdown"].contains((path as NSString).pathExtension.lowercased())
    }

    func sourceFont(for path: String) -> NativeFont {
        Self.isMarkdown(path) ? prose() : Self.font
    }

    func headingFont(level: Int) -> NativeFont {
        prose(.bold, size: max(Self.proseSize, CGFloat(25 - 2 * level)))
    }

    func markupFont(_ kind: String, level: Int = 0) -> NativeFont? {
        switch kind {
        case "heading": return headingFont(level: level)
        case "strong": return prose(.bold)
        case "em", "math": return prose(.italic)
        case "strong-em": return prose(.boldItalic)
        case "code", "code-font": return Self.markdownCodeFont
        default: return nil
        }
    }

    private func rgb(_ role: Role) -> Int {
        let palette = studio ? (dark ? Self.studioDark : Self.studioLight) : (dark ? Self.classicDark : Self.classicLight)
        return palette[role.rawValue]
    }

    var surface: Color {
        #if os(macOS)
        Color(nsColor: color(.background))
        #else
        Color(uiColor: color(.background))
        #endif
    }

    var previewAppearanceScript: String {
        let hex = String(format: "#%06x", rgb(.background))
        return "globalThis.setPreviewAppearance?.(\(dark), '\(hex)')"
    }

    func color(_ role: Role) -> NativeColor {
        let rgb = rgb(role)
        return NativeColor(red: CGFloat(rgb >> 16) / 255, green: CGFloat((rgb >> 8) & 255) / 255,
                           blue: CGFloat(rgb & 255) / 255, alpha: 1)
    }
}

// Mounted prose and WebKit previews resolve the same palette without
// treating appearance changes as new source or grid revisions.
@propertyWrapper struct WorkspaceEditorPalette: DynamicProperty {
    @AppStorage(IDEEditorTheme.preference) private var studio = false
    @AppStorage(MarkdownProseFont.preference) private var proseFont = MarkdownProseFont.defaultChoice
    @Environment(\.colorScheme) private var colorScheme
    var wrappedValue: IDEEditorTheme {
        IDEEditorTheme(studio: studio, dark: colorScheme == .dark, proseFont: proseFont)
    }
}

struct EditorNavigationSettings: View {
    @AppStorage(IDEEditorTheme.preference) private var studioPalette = false
    @AppStorage(MarkdownProseFont.preference) private var proseFont = MarkdownProseFont.defaultChoice
    @AppStorage("editor.inlayHints") private var showInlayHints = true
    @AppStorage(reserveTableControlSpaceKey) private var reserveTableControlSpace = false
    @AppStorage("editor.controlArrow") private var control = "native"
    @AppStorage("editor.altArrow") private var alt = "native"
    @AppStorage("editor.enterIndent") private var enter = "smart"
    @AppStorage(inlineFormattingLimitKey) private var formattingLimit = 0
    var body: some View {
        Menu("Editor settings") {
            Picker("Color theme", selection: $studioPalette) {
                Text("Classic").tag(false)
                Text("Studio").tag(true)
            }
            Picker("Markdown prose font", selection: $proseFont) {
                ForEach(MarkdownProseFont.allCases, id: \.self) { choice in
                    Text(choice.title).tag(choice)
                }
            }
            Toggle("Reserve space for table controls", isOn: $reserveTableControlSpace)
            Toggle("Show inlay hints", isOn: $showInlayHints)
            Picker("Enter indentation", selection: $enter) {
                Text("Smart (language rules)").tag("smart")
                Text("Match current line").tag("copy")
                Text("None").tag("none")
            }
            Picker("Ctrl + Left/Right", selection: $control) { modes }
            Picker("Alt/Option + Left/Right", selection: $alt) { modes }
            Picker("Inline formatting limit", selection: $formattingLimit) {
                Text("Unlimited").tag(0)
                ForEach([100_000, 200_000, 500_000, 1_000_000], id: \.self) { limit in
                    Text("\(limit.formatted()) UTF-16 units").tag(limit)
                }
            }
        }
    }
    private var modes: some View {
        Group {
            Text("Platform default").tag("native")
            Text("Whole identifier").tag("word")
            Text("Word pieces").tag("pieces")
        }
    }
}
</ui:copy>

## Route wheel gestures through the Mac document and table

The document keeps scrolling as a table passes beneath the pointer. A primary
click arms one mounted grid, and leaving it disarms the next gesture. The
router keeps the chosen recipient for AppKit's phased gesture and its momentum.
A phase-less mouse wheel event makes a fresh decision using the same click
requirement. Both Mac document editors install the router.

The AppKit monitor reads phase and momentum only for wheel events. Reading
phase on a mouse-down raises an exception before AppKit can deliver the click.
Mouse events can update the table's scroll eligibility and then continue
through normal dispatch. The [wheel routing test](../Tests/ParityTests.swift.md)
passes an AppKit mouse-down through the monitor's handler and checks both results.

Find the grid through the window's actual hit-test path. WebKit can move its
view out of the SwiftUI host to align controls with source lines, so recognize
the portal directly. Preserve its native scroll handling and contain its page
overscroll. For the SwiftUI fallback, constrain the inner clip view to its own
bounds so reaching an edge cannot move the document.

## Repaint the attached text view

Font changes use the same presentation path as syntax updates. Attribute
edits leave the source and its undo records in the mounted text view.
Capture the visible source character before layout so a font with different
metrics keeps the current passage on screen. AppKit and UIKit defer this
paint while marked text is active.

<ui:copy id="apple-native-editor-interactions">
// Remember the anchor only while this exact selection continues a Shift gesture.
struct SimpleWordSelection {
    var previous: NSRange?; var anchor = 0; var head = 0
    mutating func move(_ source: String, selection: NSRange, forward: Bool, extend: Bool, pieces: Bool) -> NSRange {
        if !extend || previous != selection {
            anchor = forward ? selection.location : NSMaxRange(selection)
            head = forward ? NSMaxRange(selection) : selection.location
        }
        if extend || selection.length == 0 { head = simpleWordOffset(source, at: head, forward: forward, pieces: pieces) }
        if !extend { anchor = head }
        let result = NSRange(location: min(anchor, head), length: abs(head - anchor))
        previous = result; return result
    }
}

#if canImport(HickoryRustEditor) && (os(macOS) || (os(iOS) && HICKORY_IOS_RUST_EDITOR))
// Read complete current rows for region ownership, but extract no suffix of
// the retained document beyond the rows and tracked closers the command needs.
@MainActor private func prepareRetainedApplePair(_ input: String?, buffer: DocumentBuffer, pairs: AppleSourcePairs,
                                               snapshot: RustEditorSnapshot, selection: NSRange) -> AppleSourcePairs.Proposal? {
    guard !buffer.applyingMulti, buffer.multiRanges.count < 2, !buffer.snippets.isActive,
          let rules = SimpleEnterRules.shared, let row = snapshot.line(at: selection.location),
          let bounds = snapshot.line(row), bounds.count <= rules.maxLine,
          selection.location <= rules.maxContext + rules.maxLine,
          NSMaxRange(selection) <= bounds.upperBound else { return nil }
    let through = max(bounds.upperBound, pairs.trackedPrefixUnits)
    guard through <= rules.maxContext + rules.maxLine,
          let prefix = snapshot.string(in: 0..<through) else { return nil }
    return pairs.prepare(input, source: prefix, path: buffer.file.path, selection: selection)
}

private func observeRetainedApplePairs(_ pairs: AppleSourcePairs, snapshot: RustEditorSnapshot) {
    pairs.observe(matchingPrefix: { prior in
        snapshot.string(in: 0..<prior.utf16.count)?.utf8.elementsEqual(prior.utf8) == true
    })
}

#endif

// Pair proposals reuse source-command history. Preview ranges still belong
// to their existing editor, so pairing never converts hidden text into input.
@MainActor private func prepareVisibleApplePair(_ input: String?, source: String, selection: NSRange,
                                                  buffer: DocumentBuffer, pairs: AppleSourcePairs,
                                                  tables: [NSRange], folding: FoldLayout) -> AppleSourcePairs.Proposal? {
    guard !buffer.applyingMulti, !buffer.readOnly, !buffer.saving, !buffer.resourceDeleted,
          buffer.multiRanges.count < 2, !buffer.snippets.isActive, exactUTF8(source, buffer.text) else { return nil }
    func visible(_ range: NSRange) -> Bool {
        !tableSourceEditHitsGrid(range, selection: selection, tables: tables) &&
        !folding.ranges.contains { NSIntersectionRange($0, range).length > 0 || NSLocationInRange(range.location, $0) } &&
        !folding.equations.contains { NSIntersectionRange($0.range, range).length > 0 ||
            range.location > $0.range.location && NSLocationInRange(range.location, $0.range) }
    }
    guard visible(selection),
          let plan = pairs.prepare(input, source: source, path: buffer.file.path, selection: selection) else { return nil }
    if let edit = plan.edit, !visible(edit.range) { pairs.clear(); return nil }
    return plan
}

#if os(macOS)
import AppKit
final class SimpleMacTextView: NSTextView {
    var copiedQuote: ((NSRange) -> String?)?
    override func copy(_ sender: Any?) {
        guard selectedRanges.count == 1, let contents = copiedQuote?(selectedRange()) else { super.copy(sender); return }
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString(contents, forType: .string)
    }
    var submitMessage: (() -> Void)?
    private let sourceUndoManager=UndoManager()
    override var undoManager:UndoManager? {sourceUndoManager}
    // Intercept only explicitly configured arrow chords. All other editing stays in AppKit.
    private var wordSelection = SimpleWordSelection()
    override func keyDown(with event: NSEvent) {
        let modifiers = event.modifierFlags.intersection(.deviceIndependentFlagsMask).subtracting(.capsLock)
        if event.charactersIgnoringModifiers == "\r", modifiers.isEmpty, !hasMarkedText(),
           let submitMessage, !composerReturnEditsDraft(string, caret: selectedRange().location) {
            submitMessage(); return
        }
        if event.charactersIgnoringModifiers == "\r", modifiers == [.command, .shift],
           !hasMarkedText(), let link = linkAtCaret?(), openLink?(link) == true { return }
        let flags = event.modifierFlags.intersection(.deviceIndependentFlagsMask).subtracting([.capsLock, .numericPad, .function, .shift])
        let key = flags == .control ? "editor.controlArrow" : flags == .option ? "editor.altArrow" : ""
        let mode = UserDefaults.standard.string(forKey: key) ?? "native"
        guard ["word", "pieces"].contains(mode), [123, 124].contains(event.keyCode), !hasMarkedText() else {
            wordSelection.previous = nil; super.keyDown(with: event); return
        }
        let range = wordSelection.move(string, selection: selectedRange(), forward: event.keyCode == 124, extend: event.modifierFlags.contains(.shift), pieces: mode == "pieces")
        setSelectedRange(range); scrollRangeToVisible(range)
    }
    var toggleEquationAtPoint: ((CGPoint) -> Bool)?
    var followLinkAtPoint: ((CGPoint) -> Bool)?
    var linkAtCaret: (() -> InlineLink?)?
    var openLink: ((InlineLink) -> Bool)?
    override func menu(for event: NSEvent) -> NSMenu? {
        let menu = super.menu(for: event)
        guard !hasMarkedText(), let link = linkAtCaret?() else { return menu }
        let contextual = menu?.copy() as? NSMenu ?? NSMenu()
        let item = NSMenuItem(title: "Open Link", action: #selector(openContextLink(_:)), keyEquivalent: "\r")
        item.keyEquivalentModifierMask = [.command, .shift]
        item.target = self
        item.representedObject = link
        contextual.insertItem(item, at: 0)
        return contextual
    }
    @objc private func openContextLink(_ sender: NSMenuItem) {
        guard !hasMarkedText(), let link = sender.representedObject as? InlineLink else { return }
        _ = openLink?(link)
    }
    override func mouseDown(with event: NSEvent) {
        let point = convert(event.locationInWindow, from: nil)
        if !hasMarkedText() {
            if event.modifierFlags.contains(.command), followLinkAtPoint?(point) == true { return }
            if event.clickCount == 2, toggleEquationAtPoint?(point) == true { return }
        }
        super.mouseDown(with: event)
    }
    var tableRanges: [NSRange] = [] { didSet { needsDisplay = true } }
    var tableCaretIsHidden: Bool { tableCaretHidden(selectedRange(), tables: tableRanges) }
    override func drawInsertionPoint(in rect: NSRect, color: NSColor, turnedOn flag: Bool) {
        // Let the off phase erase an existing caret when a grid attaches.
        if !flag || !tableCaretIsHidden { super.drawInsertionPoint(in: rect, color: color, turnedOn: flag) }
    }

    override func accessibilityChildren() -> [Any]? {
        (super.accessibilityChildren() ?? []) + subviews.filter {
            !$0.isHidden && ($0 is NSHostingView<NativeTableGrid> || $0 is NativeTablePortalWebView)
        }
    }
    var beginSnippetComposition: ((NSRange) -> Bool)?
    var reportSnippetComposition: ((_ finished: Bool) -> Void)?
    private(set) var ownsSnippetComposition = false
    private(set) var performingMarkedInput = false

    private func performMarkedInput(start: NSRange? = nil, _ apply: () -> Void) {
        if performingMarkedInput { apply(); return }
        if !ownsSnippetComposition, let start {
            ownsSnippetComposition = beginSnippetComposition?(start) == true
        }
        guard ownsSnippetComposition else { apply(); return }

        performingMarkedInput = true
        let history = undoManager
        history?.disableUndoRegistration()
        apply()
        history?.enableUndoRegistration()
        performingMarkedInput = false

        if !hasMarkedText() {
            ownsSnippetComposition = false
            reportSnippetComposition?(true)
        } else {
            reportSnippetComposition?(false)
        }
    }

    override func setMarkedText(_ value: Any, selectedRange: NSRange, replacementRange: NSRange) {
        let prior = literalInsertion
        literalInsertion = true
        defer { literalInsertion = prior }
        performMarkedInput(start: replacementRange.location == NSNotFound ? self.selectedRange() : replacementRange) {
            super.setMarkedText(value, selectedRange: selectedRange, replacementRange: replacementRange)
        }
    }

    var pairedSourceInput: ((String?) -> Bool)?
    private var literalInsertion = false

    override func readSelection(from pboard: NSPasteboard, type: NSPasteboard.PasteboardType) -> Bool {
        let prior = literalInsertion
        literalInsertion = true
        defer { literalInsertion = prior }
        return super.readSelection(from: pboard, type: type)
    }

    override func insertText(_ value: Any, replacementRange: NSRange) {
        if isEditable, !literalInsertion, !hasMarkedText(), !performingMarkedInput, !ownsSnippetComposition,
           replacementRange.location == NSNotFound || replacementRange == selectedRange(),
           let input = value as? String, pairedSourceInput?(input) == true { return }
        performMarkedInput {
            super.insertText(value, replacementRange: replacementRange)
        }
    }

    override func deleteBackward(_ sender: Any?) {
        if isEditable, !literalInsertion, !hasMarkedText(), !performingMarkedInput, !ownsSnippetComposition,
           pairedSourceInput?(nil) == true { return }
        super.deleteBackward(sender)
    }

    override func unmarkText() {
        let prior = literalInsertion
        literalInsertion = true
        defer { literalInsertion = prior }
        performMarkedInput { super.unmarkText() }
    }
}
#else
import UIKit
private final class SimpleTextView: UITextView {
    var copiedQuote: ((NSRange) -> String?)?
    override func copy(_ sender: Any?) {
        guard let contents = copiedQuote?(selectedRange) else { super.copy(sender); return }
        UIPasteboard.general.string = contents
    }
    var submitMessage: (() -> Void)?
    private let sourceUndoManager=UndoManager()
    override var undoManager:UndoManager? {sourceUndoManager}
    var snippetActive:(()->Bool)?
    var snippetCommand:((Int)->Bool)?
    var completionKeyAvailable: (() -> Bool)?
    var handleCompletionKey: ((String) -> Bool)?
    var handleCompletionControl: ((String) -> Void)?
    var linkAtCaret: (() -> InlineLink?)?
    var openLink: ((InlineLink) -> Bool)?
    // UIKit retains native input and composition; hardware arrows only change selection.
    private var wordSelection = SimpleWordSelection()
    override var keyCommands: [UIKeyCommand]? {
        guard markedTextRange == nil else { return super.keyCommands }
        var commands = super.keyCommands ?? []
        if submitMessage != nil {
            let newline = UIKeyCommand(input: "\r", modifierFlags: .shift, action: #selector(insertComposerNewline))
            newline.wantsPriorityOverSystemBehavior = true
            commands.append(newline)
            let command = UIKeyCommand(input: "\r", modifierFlags: [], action: #selector(composerReturn))
            command.discoverabilityTitle = "Send message"
            command.wantsPriorityOverSystemBehavior = true
            commands.append(command)
        }
        if linkAtCaret?() != nil {
            let command = UIKeyCommand(input: "\r", modifierFlags: [.command, .shift], action: #selector(openCaretLink))
            command.discoverabilityTitle = "Open Link"
            commands.append(command)
        }
        if completionKeyAvailable?() == true {
            for input in submitMessage == nil ? ["\t", "\r"] : ["\t"] {
                let command = UIKeyCommand(input: input, modifierFlags: [], action: #selector(insertCompletionKey(_:)))
                command.discoverabilityTitle = "Accept completion"
                command.wantsPriorityOverSystemBehavior = true
                commands.append(command)
            }
            for (input, title) in [(UIKeyCommand.inputUpArrow, "Previous completion"),
                                   (UIKeyCommand.inputDownArrow, "Next completion"),
                                   (UIKeyCommand.inputEscape, "Dismiss completions")] {
                let command = UIKeyCommand(input: input, modifierFlags: [], action: #selector(controlCompletion(_:)))
                command.discoverabilityTitle = title
                command.wantsPriorityOverSystemBehavior = true
                commands.append(command)
            }
        } else if snippetActive?()==true {
            for (input,flags) in [("\t",UIKeyModifierFlags()),("\t",.shift),(UIKeyCommand.inputEscape,UIKeyModifierFlags())] {
                let command=UIKeyCommand(input:input,modifierFlags:flags,action:#selector(navigateTemplate(_:)));command.wantsPriorityOverSystemBehavior=true;commands.append(command)
            }
        }
        for (key, modifier) in [("editor.controlArrow", UIKeyModifierFlags.control), ("editor.altArrow", .alternate)] {
            guard ["word", "pieces"].contains(UserDefaults.standard.string(forKey: key) ?? "native") else { continue }
            for input in [UIKeyCommand.inputLeftArrow, UIKeyCommand.inputRightArrow] {
                for flags in [modifier, modifier.union(.shift)] {
                    let command = UIKeyCommand(input: input, modifierFlags: flags, action: #selector(moveIdentifier(_:)))
                    command.wantsPriorityOverSystemBehavior = true; commands.append(command)
                }
            }
        }
        return commands
    }
    @objc private func insertComposerNewline() {
        guard isEditable, markedTextRange == nil else { return }
        insertText("\n")
    }
    @objc private func composerReturn() {
        guard markedTextRange == nil else { return }
        if handleCompletionKey?("\n") == true { return }
        if composerReturnEditsDraft(text ?? "", caret: selectedRange.location) {
            insertText("\n")
        } else {
            submitMessage?()
        }
    }
    @objc private func openCaretLink() {
        guard markedTextRange == nil, let link = linkAtCaret?() else { return }
        _ = openLink?(link)
    }
    @objc private func navigateTemplate(_ command:UIKeyCommand){guard markedTextRange==nil else{return};_ = snippetCommand?(command.input==UIKeyCommand.inputEscape ? 0:command.modifierFlags.contains(.shift) ? -1:1)}
    @objc private func insertCompletionKey(_ command: UIKeyCommand) {
        guard markedTextRange == nil else { return }
        let text = command.input == "\r" ? "\n" : "\t"
        if handleCompletionKey?(text) != true { insertText(text) }
    }
    @objc private func controlCompletion(_ command: UIKeyCommand) {
        guard markedTextRange == nil, let input = command.input else { return }
        handleCompletionControl?(input)
    }
    @objc private func moveIdentifier(_ command: UIKeyCommand) {
        guard markedTextRange == nil else { return }
        let key = command.modifierFlags.contains(.control) ? "editor.controlArrow" : "editor.altArrow"
        let mode = UserDefaults.standard.string(forKey: key) ?? "native"
        guard ["word", "pieces"].contains(mode) else { return }
        selectedRange = wordSelection.move(text ?? "", selection: selectedRange, forward: command.input == UIKeyCommand.inputRightArrow, extend: command.modifierFlags.contains(.shift), pieces: mode == "pieces")
        scrollRangeToVisible(selectedRange)
    }
    var tableRanges: [NSRange] = [] { didSet { setNeedsDisplay() } }
    override func caretRect(for position: UITextPosition) -> CGRect {
        let selection = NSRange(location: offset(from: beginningOfDocument, to: position), length: 0)
        return tableCaretHidden(selection, tables: tableRanges) ? .zero : super.caretRect(for: position)
    }

    var beginSnippetComposition: ((NSRange) -> Bool)?
    var reportSnippetComposition: ((_ finished: Bool) -> Void)?
    private(set) var ownsSnippetComposition = false
    private(set) var performingMarkedInput = false

    private func performMarkedInput(start: NSRange? = nil, _ apply: () -> Void) {
        if performingMarkedInput { apply(); return }
        if !ownsSnippetComposition, let start {
            ownsSnippetComposition = beginSnippetComposition?(start) == true
        }
        guard ownsSnippetComposition else { apply(); return }

        performingMarkedInput = true
        let history = undoManager
        history?.disableUndoRegistration()
        apply()
        history?.enableUndoRegistration()
        performingMarkedInput = false

        if markedTextRange == nil {
            ownsSnippetComposition = false
            reportSnippetComposition?(true)
        } else {
            reportSnippetComposition?(false)
        }
    }

    override func setMarkedText(_ value: String?, selectedRange: NSRange) {
        let prior = literalInsertion
        literalInsertion = true
        defer { literalInsertion = prior }
        guard isEditable else { return }
        performMarkedInput(start: self.selectedRange) {
            super.setMarkedText(value, selectedRange: selectedRange)
        }
    }

    var pairedSourceInput: ((String?) -> Bool)?
    private var literalInsertion = false

    override func insertText(_ value: String) {
        // UIKeyInput can be called directly without consulting the delegate.
        // Pasted text uses UITextPasteDelegate and never enters this hook.
        guard isEditable else { return }
        if !literalInsertion, markedTextRange == nil, !performingMarkedInput, !ownsSnippetComposition,
           pairedSourceInput?(value) == true { return }
        performMarkedInput { super.insertText(value) }
    }

    override func deleteBackward() {
        guard isEditable else { return }
        if !literalInsertion, markedTextRange == nil, !performingMarkedInput, !ownsSnippetComposition,
           pairedSourceInput?(nil) == true { return }
        super.deleteBackward()
    }

    override func replace(_ range: UITextRange, withText text: String) {
        guard isEditable else { return }
        super.replace(range, withText: text)
    }

    override func unmarkText() {
        let prior = literalInsertion
        literalInsertion = true
        defer { literalInsertion = prior }
        performMarkedInput { super.unmarkText() }
    }
}
#endif
func simpleIndent(_ source: String) -> String {
    let sample = String(source.prefix(16_384))
    let prefixes = sample.components(separatedBy: "\n").prefix(200).filter { !$0.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty }.map { String($0.prefix { $0 == " " || $0 == "\t" }) }
    if prefixes.filter({ $0.hasPrefix("\t") }).count > prefixes.filter({ $0.hasPrefix(" ") }).count { return "\t" }
    func gcd(_ a: Int, _ b: Int) -> Int { b == 0 ? a : gcd(b, a % b) }
    let width = prefixes.filter { !$0.isEmpty && $0.allSatisfy { $0 == " " } }.reduce(0) { gcd($0, $1.count) }
    return String(repeating: " ", count: width > 0 && width <= 8 ? width : 4)
}
func simpleNewlineText(_ source: String, at offset: Int) -> String {
    let text = source as NSString
    let line = text.lineRange(for: NSRange(location: offset, length: 0))
    let before = text.substring(with: NSRange(location: line.location, length: offset - line.location))
    let prefix = String(before.prefix { $0 == " " || $0 == "\t" })
    // Prefer this line's terminator, then the preceding one for the final line.
    let end = NSMaxRange(line)
    let hasTerminator = end > line.location && text.character(at: end - 1) == 10
    let crlf = hasTerminator
        ? end >= 2 && text.substring(with: NSRange(location: end - 2, length: 2)) == "\r\n"
        : line.location >= 2 && text.substring(with: NSRange(location: line.location - 2, length: 2)) == "\r\n"
    return (crlf ? "\r\n" : "\n") + prefix
}
func simpleBackspaceRange(_ source: String, at offset: Int) -> NSRange? {
    let text = source as NSString
    guard offset > 0 else { return nil }
    let line = text.lineRange(for: NSRange(location: offset, length: 0))
    let before = text.substring(with: NSRange(location: line.location, length: offset - line.location))
    guard !before.isEmpty, before.allSatisfy({ $0 == " " }) else { return nil }
    let unit = simpleIndent(source)
    guard unit != "\t" else { return nil }
    let count = (before.utf16.count - 1) % unit.count + 1
    return NSRange(location: offset - count, length: count)
}
func simpleTabText(_ source: String, at offset: Int) -> String {
    let unit = simpleIndent(source)
    if unit == "\t" { return unit }
    let text = source as NSString
    let start = text.lineRange(for: NSRange(location: offset, length: 0)).location
    let column = offset - start
    return String(repeating: " ", count: unit.count - column % unit.count)
}
func simpleTabEdits(_ source: String, range: NSRange, outdent: Bool = false) -> [NativeSourceEdit] {
    if range.length == 0 && !outdent { return [NativeSourceEdit(range: range, text: simpleTabText(source, at: range.location))] }
    let text = source as NSString, unit = simpleIndent(source)
    var offset = text.lineRange(for: NSRange(location: range.location, length: 0)).location
    let end = NSMaxRange(range)
    var edits: [NativeSourceEdit] = []
    repeat {
        if outdent {
            let tail = text.substring(from: offset)
            let count = tail.hasPrefix("\t") ? 1 : min(unit == "\t" ? 4 : unit.count, tail.prefix { $0 == " " }.count)
            if count > 0 { edits.append(NativeSourceEdit(range: NSRange(location: offset, length: count), text: "")) }
        } else { edits.append(NativeSourceEdit(range: NSRange(location: offset, length: 0), text: unit)) }
        let next = NSMaxRange(text.lineRange(for: NSRange(location: offset, length: 0)))
        if next <= offset { break }; offset = next
    } while offset < end
    return edits
}
struct SimpleFold: Equatable {
    var line: Int
    var range: NSRange
}
func simpleFoldRanges(_ source: String, markdown: Bool = false) -> [SimpleFold] {
    let rows = source.components(separatedBy: "\n")
    var stack: [(line: Int, indent: Int, end: Int)] = [], result: [SimpleFold] = []
    var offset = 0, last = -1
    for line in 0...rows.count {
        let row = line < rows.count ? rows[line] : nil
        if let row, row.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty { offset += row.utf16.count + 1; continue }
        let indent = row.map { $0.prefix { $0 == " " || $0 == "\t" }.reduce(0) { $0 + ($1 == "\t" ? 4 : 1) } } ?? -1
        while let header = stack.last, header.indent >= indent {
            stack.removeLast()
            if last > header.end { result.append(SimpleFold(line: header.line, range: NSRange(location: header.end, length: last - header.end))) }
        }
        if let row { last = offset + row.utf16.count; stack.append((line, indent, last)); offset = last + 1 }
    }
    if markdown {
        var headings: [(line: Int, level: Int, end: Int)] = [], stack: [(line: Int, level: Int, end: Int)] = []
        var starts: [Int] = []
        var position = 0, fence = "", payload = "", previous: (line: Int, end: Int)?
        var patch = false
        var patchRows = Set<Int>()
        var patchFolds: [SimpleFold] = []
        var hunk: (line: Int, start: Int, end: Int, old: Int, new: Int)?
        let headerPattern = try! NSRegularExpression(pattern: #"^@@ -[0-9]+(?:,([0-9]+))? \+[0-9]+(?:,([0-9]+))? @@"#)
        // A fold follows unified-diff line counts. The raw indentation pass
        // treats the context prefix as Python indentation and would hide a
        // different subset of the same hunk.
        func finishHunk() {
            if let hunk, hunk.old == 0, hunk.new == 0, hunk.end > hunk.start {
                patchFolds.append(SimpleFold(line: hunk.line, range: NSRange(location: hunk.start, length: hunk.end - hunk.start)))
            }
            hunk = nil
        }
        func patchRow(_ row: String, line: Int, end: Int) {
            let text = row as NSString
            if let match = headerPattern.firstMatch(in: row, range: NSRange(location: 0, length: text.length)) {
                finishHunk()
                func count(_ group: Int) -> Int? {
                    let range = match.range(at: group)
                    return range.location == NSNotFound ? 1 : Int(text.substring(with: range))
                }
                if let old = count(1), let new = count(2) {
                    hunk = (line, end, end, old, new)
                }
            } else if var current = hunk {
                switch row.first {
                case " " where current.old > 0 && current.new > 0: current.old -= 1; current.new -= 1
                case "-" where current.old > 0: current.old -= 1
                case "+" where current.new > 0: current.new -= 1
                case "\\" where row == #"\ No newline at end of file"#: break
                default: finishHunk(); return
                }
                current.end = end
                hunk = current
            }
        }
        let opening = try! NSRegularExpression(pattern: #"^ {0,3}<[\w.-]+:(file|copy|cut|exec|patch|entry|diagram|math|table)\b[^>]*>"#)
        for (line, row) in rows.enumerated() {
            starts.append(position)
            let rowEnd = position + row.utf16.count
            let end = row.utf16.last == 13 ? rowEnd - 1 : rowEnd
            position = rowEnd + 1
            let trimmed = row.trimmingCharacters(in: .whitespacesAndNewlines)
            if !payload.isEmpty {
                if trimmed.contains(":" + payload + ">"), trimmed.contains("</") {
                    if patch { finishHunk() }
                    payload = ""; patch = false
                } else if patch {
                    patchRows.insert(line)
                    patchRow(row.utf16.last == 13 ? String(row.dropLast()) : row, line: line, end: end)
                }
                previous = nil; continue
            }
            if !fence.isEmpty {
                if trimmed.allSatisfy({ $0 == fence.first! }), trimmed.count >= fence.count {
                    if patch { finishHunk() }
                    fence = ""; patch = false
                } else if patch {
                    patchRows.insert(line)
                    patchRow(row.utf16.last == 13 ? String(row.dropLast()) : row, line: line, end: end)
                }
                previous = nil; continue
            }
            if row.prefix(while: { $0 == " " }).count <= 3, trimmed.hasPrefix("```") || trimmed.hasPrefix("~~~") {
                fence = String(trimmed.prefix { $0 == trimmed.first! })
                let kind = trimmed.dropFirst(fence.count).split(whereSeparator: { $0.isWhitespace }).first
                patch = kind == "patch" || kind == "diff"
                if patch { patchRows.insert(line) }
                previous = nil; continue
            }
            if let match = opening.firstMatch(in: row, range: NSRange(location: 0, length: row.utf16.count)) {
                if !trimmed.contains("</"), !trimmed.hasSuffix("/>") {
                    payload = (row as NSString).substring(with: match.range(at: 1))
                    patch = payload == "patch"
                    if patch { patchRows.insert(line) }
                }
                previous = nil; continue
            }
            let indent = row.prefix { $0 == " " }.count
            if indent <= 3, let match = row.range(of: #"^ {0,3}(#{1,6})(?:[ \t]+|$)"#, options: .regularExpression) {
                let level = row[match].filter { $0 == "#" }.count
                headings.append((line, level, end)); previous = nil
            } else if indent <= 3, let title = previous, !trimmed.isEmpty,
                      trimmed.allSatisfy({ $0 == "=" }) || trimmed.allSatisfy({ $0 == "-" }) {
                headings.append((title.line, trimmed.first == "=" ? 1 : 2, title.end)); previous = nil
            } else { previous = !trimmed.isEmpty && indent <= 3 && !row.hasPrefix("\t") ? (line, end) : nil }
        }
        if patch { finishHunk() }
        result.removeAll { patchRows.contains($0.line) }
        result += patchFolds
        for header in headings + [(rows.count, 0, source.utf16.count)] {
            while let top = stack.last, top.level >= header.level {
                stack.removeLast()
                let end = header.line < rows.count ? starts[header.line] - 1 : source.utf16.count
                if end > top.end {
                    result.removeAll { $0.line == top.line }
                    result.append(SimpleFold(line: top.line, range: NSRange(location: top.end, length: end - top.end)))
                }
            }
            stack.append(header)
        }
    }
    return result.sorted { $0.range.location < $1.range.location }
}
#if os(macOS)
private typealias FoldFont = NSFont
private typealias EquationHost = NSHostingView<AnyView>
private typealias DiagramHost = NSHostingView<NativeDiagramPreview>
#else
private typealias FoldFont = UIFont
private typealias EquationHost = UIHostingController<AnyView>
private typealias DiagramHost = UIHostingController<NativeDiagramPreview>
#endif
private struct EquationLayout: Equatable {
    var range: NSRange
    var size: CGSize
}
@MainActor private final class FoldLayout: NSObject, @preconcurrency NSLayoutManagerDelegate {
    var ranges: [NSRange] = []
    var tables: [InlineTable] = []
    var diagrams: [InlineDiagram] = []
    var equations: [EquationLayout] = []

    func hides(_ range: NSRange) -> Bool {
        ranges.contains { NSIntersectionRange($0, range).length > 0 }
    }

    var baseFont = IDEEditorTheme.font
    private var markdownGlyphs: [Int: UInt16] = [:]
    private let checkboxFallback: [UInt16: UInt16] = [0x2610: 0x25A1, 0x2611: 0x2713]

    // Only changed marker positions need new glyphs when the caret moves.
    func presentMarkdown(_ glyphs: [Int: UInt16], in manager: NSLayoutManager) {
        guard glyphs != markdownGlyphs else { return }
        let length = manager.textStorage?.length ?? 0
        let changed = Set(glyphs.keys).union(markdownGlyphs.keys).filter { $0 < length && glyphs[$0] != markdownGlyphs[$0] }
        markdownGlyphs = glyphs
        for offset in changed {
            manager.invalidateGlyphs(forCharacterRange: NSRange(location: offset, length: 1), changeInLength: 0, actualCharacterRange: nil)
        }
    }

    func tableContains(_ offset: Int) -> Bool { tables.contains { offset > $0.range.location && NSLocationInRange(offset, $0.range) } }
    func contains(_ offset: Int) -> Bool { equations.contains { offset > $0.range.location && NSLocationInRange(offset, $0.range) } || tableContains(offset) || diagrams.contains { offset > $0.range.location && NSLocationInRange(offset, $0.range) } || ranges.contains { NSLocationInRange(offset, $0) } }
    func layoutManager(_ manager: NSLayoutManager, shouldGenerateGlyphs glyphs: UnsafePointer<CGGlyph>, properties: UnsafePointer<NSLayoutManager.GlyphProperty>, characterIndexes: UnsafePointer<Int>, font: FoldFont, forGlyphRange range: NSRange) -> Int {
        guard !ranges.isEmpty || !tables.isEmpty || !diagrams.isEmpty || !equations.isEmpty || !markdownGlyphs.isEmpty else { return 0 }
        var props = Array(UnsafeBufferPointer(start: properties, count: range.length))
        var drawn = Array(UnsafeBufferPointer(start: glyphs, count: range.length))
        var markerFont: CTFont?
        for i in 0..<range.length {
            let offset = characterIndexes[i]
            if equations.contains(where: { $0.range.location == offset }) { props[i] = .controlCharacter }
            else if contains(offset) { props[i] = .null }
            else if var marker = markdownGlyphs[offset] {
                if marker == 0 { props[i] = .null }
                else {
                    let fontForMarker = markerFont ?? CTFontCreateWithName(font.fontName as CFString, font.pointSize, nil)
                    markerFont = fontForMarker
                    var glyph: CGGlyph = 0
                    if CTFontGetGlyphsForCharacters(fontForMarker, &marker, &glyph, 1) {
                        drawn[i] = glyph
                    } else if var fallback = checkboxFallback[marker],
                              CTFontGetGlyphsForCharacters(fontForMarker, &fallback, &glyph, 1) {
                        drawn[i] = glyph
                    }
                }
            }
        }
        drawn.withUnsafeBufferPointer { drawn in
            props.withUnsafeBufferPointer {
                manager.setGlyphs(drawn.baseAddress!, properties: $0.baseAddress!, characterIndexes: characterIndexes, font: font, forGlyphRange: range)
            }
        }
        return range.length
    }
    func layoutManager(_ manager: NSLayoutManager, shouldUse action: NSLayoutManager.ControlCharacterAction, forControlCharacterAt index: Int) -> NSLayoutManager.ControlCharacterAction {
        if equations.contains(where: { $0.range.location == index }) || markdownGlyphs[index] == 32 { return .whitespace }
        return contains(index) ? .zeroAdvancement : action
    }
    func layoutManager(_ manager: NSLayoutManager, boundingBoxForControlGlyphAt glyphIndex: Int, for textContainer: NSTextContainer, proposedLineFragment proposedRect: CGRect, glyphPosition: CGPoint, characterIndex: Int) -> CGRect {
        if markdownGlyphs[characterIndex] == 32 {
            return CGRect(x: 0, y: 0, width: (" " as NSString).size(withAttributes: [.font: baseFont]).width, height: 0)
        }
        guard let equation = equations.first(where: { $0.range.location == characterIndex }) else { return .zero }
        return CGRect(origin: .zero, size: equation.size)
    }
    func layoutManager(_ manager: NSLayoutManager, shouldBreakLineByWordBeforeCharacterAt index: Int) -> Bool {
        !equations.contains { index > $0.range.location && NSLocationInRange(index, $0.range) }
    }
    func layoutManager(_ manager: NSLayoutManager, shouldSetLineFragmentRect rect: UnsafeMutablePointer<CGRect>, lineFragmentUsedRect used: UnsafeMutablePointer<CGRect>, baselineOffset: UnsafeMutablePointer<CGFloat>, in textContainer: NSTextContainer, forGlyphRange glyphs: NSRange) -> Bool {
        let characters = manager.characterRange(forGlyphRange: glyphs, actualGlyphRange: nil)
        let height = equations.filter { NSLocationInRange($0.range.location, characters) }.map(\.size.height).max() ?? 0
        let extra = max(0, height - rect.pointee.height)
        // An isolated heading may draw beyond a normal row's bounds into the
        // adjacent blank rows. Keep wrapped headings and equation previews
        // at their natural height when the source offers no such clearance.
        if extra == 0, let storage = manager.textStorage, characters.length > 0 {
            let source = storage.string as NSString
            let row = source.lineRange(for: characters)
            let content = source.substring(with: row).trimmingCharacters(in: .newlines)
            if characters.location == row.location, NSMaxRange(characters) >= row.location + content.utf16.count,
               row.location > 0, NSMaxRange(row) < source.length,
               let headingFont = storage.attribute(.font, at: row.location, effectiveRange: nil) as? FoldFont,
               headingFont.pointSize > baseFont.pointSize,
               content.range(of: #"^#{1,6}\s+"#, options: .regularExpression) != nil,
               source.substring(with: source.lineRange(for: NSRange(location: row.location - 1, length: 0))).trimmingCharacters(in: .whitespacesAndNewlines).isEmpty,
               source.substring(with: source.lineRange(for: NSRange(location: NSMaxRange(row), length: 0))).trimmingCharacters(in: .whitespacesAndNewlines).isEmpty {
                #if os(macOS)
                let normal = manager.defaultLineHeight(for: baseFont)
                #else
                let normal = ceil(baseFont.lineHeight)
                #endif
                let reduction = rect.pointee.height - normal
                if reduction > 0 {
                    rect.pointee.size.height = normal
                    used.pointee.size.height = normal
                    baselineOffset.pointee -= reduction / 2
                    return true
                }
            }
        }
        guard extra > 0 else { return false }
        rect.pointee.size.height += extra; used.pointee.size.height += extra
        baselineOffset.pointee += extra / 2
        return true
    }
}
#if os(macOS)
@MainActor final class MacDocumentWheelRouter {
    enum Destination {
        case system, discard, scroll(NSScrollView), table(NSView)
    }

    private weak var scroll: NSScrollView?
    private weak var buffer: DocumentBuffer?
    private weak var armedTable: NSView?
    private weak var stationaryScroll: NSScrollView?
    private var stationaryPoint: NSPoint?
    private weak var gestureView: NSView?
    private var gestureIsTable = false
    private var ownsGesture = false
    private var monitor: Any?

    init(scroll: NSScrollView, buffer: DocumentBuffer) {
        self.scroll = scroll
        self.buffer = buffer
        monitor = NSEvent.addLocalMonitorForEvents(matching: [
            .scrollWheel, .mouseMoved, .mouseExited, .leftMouseDragged, .rightMouseDragged, .otherMouseDragged,
            .leftMouseDown, .rightMouseDown, .otherMouseDown
        ]) { [weak self] event in
            guard let self else { return event }
            return self.handle(event)
        }
    }

    deinit {
        if let monitor { NSEvent.removeMonitor(monitor) }
    }

    func handle(_ event: NSEvent) -> NSEvent? {
        let type = event.type
        let isWheel = type == .scrollWheel
        switch destination(for: type, in: event.window, at: event.locationInWindow,
                           phase: isWheel ? event.phase : [], momentum: isWheel ? event.momentumPhase : []) {
        case .system: return event
        case .discard: break
        case .scroll(let view): view.scrollWheel(with: event)
        case .table(let view):
            if let inner = view as? NSScrollView {
                let clip = inner.contentView
                var bounds = clip.bounds
                let x = event.scrollingDeltaX * (event.hasPreciseScrollingDeltas ? 1 : inner.horizontalLineScroll)
                let y = event.scrollingDeltaY * (event.hasPreciseScrollingDeltas ? 1 : inner.verticalLineScroll)
                bounds.origin.x -= x
                bounds.origin.y += clip.isFlipped ? -y : y
                clip.scroll(to: clip.constrainBoundsRect(bounds).origin)
                inner.reflectScrolledClipView(clip)
            } else {
                view.scrollWheel(with: event)
            }
        }
        return nil
    }

    func destination(for type: NSEvent.EventType, in window: NSWindow?, at point: NSPoint,
                     phase: NSEvent.Phase = [], momentum: NSEvent.Phase = []) -> Destination {
        guard let scroll, let window, scroll.window === window else {
            armedTable = nil
            stationaryScroll = nil
            ownsGesture = false
            return .system
        }

        let hit = window.contentView.flatMap { $0.hitTest($0.superview?.convert(point, from: nil) ?? point) }
        let inside = hit === scroll || hit?.isDescendant(of: scroll) == true
        let form = buffer?.elementFormContainsWheel(at: point, in: window) == true
        let nestedScroll = (hit as? NSScrollView) ?? hit?.enclosingScrollView
        let table = inside && !form ? tableContaining(hit, before: scroll) : nil

        if type == .leftMouseDown {
            armedTable = table
        } else if type == .mouseExited || armedTable !== table {
            armedTable = nil
        }
        guard type == .scrollWheel else {
            stationaryScroll = nil
            return .system
        }

        // A fresh gesture may choose a new recipient. Its changed/end events
        // and subsequent momentum use the same view even after pointer exit.
        let continuing = !momentum.isEmpty || (!phase.isEmpty && !phase.contains(.began) && !phase.contains(.mayBegin))
        if continuing && ownsGesture {
            if momentum.contains(.ended) || phase.contains(.cancelled) { ownsGesture = false }
            guard let view = gestureView, view.window === window, !view.isHiddenOrHasHiddenAncestor,
                  view === scroll || view.isDescendant(of: scroll) else { return .discard }
            if gestureIsTable { return .table(view) }
            if let view = view as? NSScrollView { return .scroll(view) }
            return .discard
        }

        ownsGesture = false
        guard inside, !form else {
            stationaryScroll = nil
            return .system
        }
        if let table, armedTable === table {
            // The WebView owns its DOM scroller. The fallback's AppKit
            // scroller is a descendant of the SwiftUI grid host.
            let target: NSView? = table is NativeTablePortalWebView ? table : nestedScroll
            guard let target, target !== scroll else { return .discard }
            retainGesture(target, table: true, phase: phase)
            return .table(target)
        }

        if stationaryPoint != point { stationaryScroll = nil }
        stationaryPoint = point
        let hovered = table == nil ? nestedScroll ?? scroll : scroll
        let owner = stationaryScroll.flatMap { $0.window === window && !$0.isHiddenOrHasHiddenAncestor ? $0 : nil } ?? hovered
        stationaryScroll = owner
        retainGesture(owner, table: false, phase: phase)
        return owner === scroll || owner !== nestedScroll ? .scroll(owner) : .system
    }

    private func retainGesture(_ view: NSView, table: Bool, phase: NSEvent.Phase) {
        ownsGesture = !phase.isEmpty
        gestureView = view
        gestureIsTable = table
    }

    private func tableContaining(_ hit: NSView?, before scroll: NSScrollView) -> NSView? {
        var ancestor = hit
        while let view = ancestor, view !== scroll {
            if view is NativeTablePortalWebView || view is NSHostingView<NativeTableGrid> { return view }
            #if canImport(HickoryRustEditor)
            if view is NSHostingView<RustTableProjection> { return view }
            #endif
            ancestor = view.superview
        }
        return nil
    }
}

@MainActor final class MacEditor: NSObject, NSTextViewDelegate {
    private let sourceEditorIdentity=UUID()
    let scroll = NSScrollView(frame: NSRect(x: 0, y: 0, width: 600, height: 400))
    let text = SimpleMacTextView(frame: NSRect(x: 0, y: 0, width: 600, height: 400))
    private(set) var caretLanguage: MacCaretLanguage?
    let buffer: DocumentBuffer
    private let folding = FoldLayout()
    private let sourceDraftHistory=SourceDraftHistory()
    private let sourcePairs = AppleSourcePairs()
    private var markedSnippet:CapturedMarkedSnippet?
    private var tableViewport: CGPoint?
    private var diagramSource = ""
    private var diagramAnchor: Int?
    private var equationViews: [Int: EquationHost] = [:]
    private var equationSource = ""
    private var mathSource = ""
    private var mathEquations: [Int: InlineEquation] = [:]
    private var mathViews: [Int: EquationHost] = [:]
    private var mathMeasurements: [Int: CGSize] = [:]
    private var mathRequests: [Int: UUID] = [:]
    private var diagramViews: [Int: DiagramHost] = [:]
    private var tableSnapshot = InlineSnapshot(source: "")
    private var tableSource = ""
    private var tableParseCurrent = false
    private var tableSourceVisible = false
    private var sourceTable: Int?
    #if os(macOS)
    private var tableViews: [Int: NSHostingView<NativeTableGrid>] = [:]
    #else
    private var tableViews: [Int: UIHostingController<NativeTableGrid>] = [:]
    #endif
    private var hadInlineFonts = false
    private var wheelRouter: MacDocumentWheelRouter?
    private var observer: NSObjectProtocol?
    private var viewportMeasureScheduled = false
    private var theme: IDEEditorTheme
    private var pendingTheme: IDEEditorTheme?
    init(_ buffer: DocumentBuffer, theme: IDEEditorTheme = IDEEditorTheme()) {
        self.theme = theme
        self.buffer = buffer
        super.init()
        text.isRichText = false; text.isAutomaticQuoteSubstitutionEnabled = false
        text.isAutomaticDashSubstitutionEnabled = false; text.isAutomaticTextReplacementEnabled = false
        text.isAutomaticSpellingCorrectionEnabled = false; text.isContinuousSpellCheckingEnabled = false
        text.font = theme.sourceFont(for: buffer.file.path)
        text.backgroundColor = theme.color(.background)
        text.textColor = theme.color(.foreground)
        text.insertionPointColor = theme.color(.foreground)
        text.selectedTextAttributes[.backgroundColor] = theme.color(.selection)
        let tabs = NSMutableParagraphStyle(); tabs.tabStops = []; tabs.lineSpacing = 2
        tabs.defaultTabInterval = ("    " as NSString).size(withAttributes: [.font: IDEEditorTheme.font]).width
        text.defaultParagraphStyle = tabs
        text.typingAttributes[.paragraphStyle] = tabs
        text.isVerticallyResizable = true; text.isHorizontallyResizable = false
        text.autoresizingMask = [.width]; text.textContainer?.widthTracksTextView = true
        text.textContainerInset = NSSize(width: 8, height: 8)
        text.string = buffer.text; text.isEditable = !buffer.readOnly; text.allowsUndo = true
        text.setSelectedRange(buffer.selection)
        text.setAccessibilityLabel(buffer.file.path); text.delegate = self
        text.pairedSourceInput = { [weak self] input in self?.applyPairedSourceInput(input) == true }
        text.toggleEquationAtPoint = { [weak self] point in
            guard let self, let manager = self.text.layoutManager, let container = self.text.textContainer else { return false }
            let origin = self.text.textContainerOrigin
            return self.buffer.restoreEquationPreview(at: CGPoint(x: point.x - origin.x, y: point.y - origin.y),
                                                      layout: manager, container: container)
        }
        text.followLinkAtPoint = { [weak self] point in
            guard let self, let manager = self.text.layoutManager, let container = self.text.textContainer else { return false }
            let origin = self.text.textContainerOrigin
            return self.buffer.followInlineLink(at: CGPoint(x: point.x - origin.x, y: point.y - origin.y), layout: manager, container: container)
        }
        text.linkAtCaret = { [weak self] in
            guard let self else { return nil }
            return self.buffer.inlineLink(at: self.text.selectedRange(), in: self.text.string)
        }
        text.openLink = { [weak self] link in
            guard let self, self.text.linkAtCaret?() == link else { return false }
            return self.buffer.followInlineLink(link)
        }
        text.beginSnippetComposition = { [weak self] range in
            guard let self else{return false}
            self.unfoldAll()
            guard self.text.undoManager != nil,self.text.isEditable,self.text.window != nil,
                  let capture=CapturedMarkedSnippet(buffer:self.buffer,source:self.text.string,selection:self.text.selectedRange(),range:range) else{
                self.buffer.clearMulti()
                _ = self.buffer.snippets.finish()
                return false
            }
            self.markedSnippet=capture
            return true
        }
        text.reportSnippetComposition = { [weak self] finished in
            guard let self else{return}
            self.buffer.selection = self.text.selectedRange(); self.buffer.text = self.text.string
            defer {
                if finished, let pending = self.pendingTheme { self.applyTheme(pending) }
            }
            guard finished,let lease=self.markedSnippet else{return}
            self.markedSnippet=nil
            let observed=self.text.string
            let selected=self.text.selectedRange()
            completeMarkedSnippet(
                lease, buffer:self.buffer, observed:observed, selected:selected,
                history:self.sourceDraftHistory, manager:self.text.undoManager,
                admitted:self.text.isEditable && self.text.window != nil,
                apply:{[weak self] edits,source,selection in self?.applySourceEdits(edits,source:source,resultSelection:selection,manageUndo:false) ?? false}
            )
        }
        scroll.hasVerticalScroller = true; scroll.documentView = text
        caretLanguage = MacCaretLanguage(buffer: buffer, input: text, scroll: scroll)
        wheelRouter = MacDocumentWheelRouter(scroll: scroll, buffer: buffer)
        buffer.navigate = { [weak self] fraction in
            guard let self else { return }
            self.unfoldAll()
            let source = self.text.string as NSString
            let offset = min(source.length, max(0, Int(Double(source.length) * fraction)))
            self.text.scrollRangeToVisible(source.lineRange(for: NSRange(location: offset, length: 0)))
        }
        buffer.renderLanguage = { [weak self] tokens, source in self?.paint(tokens, source: source) }
        buffer.renderOccurrences = { [weak self] _ in
            guard let self else { return }
            self.paint(self.buffer.language?.tokens ?? [], source: self.buffer.text)
        }
        buffer.renderDiagnosticMarks = { [weak self] _ in
            guard let self else { return }
            let source = self.buffer.text
            let tokens = self.buffer.language.map { rebaseNativeTokens($0.tokens, from: $0.tokenSource, to: source) } ?? []
            self.paint(tokens, source: source)
        }
        text.copiedQuote = { [weak self] selection in
            guard let self, exactUTF8(self.buffer.inlineMarkup.source, self.text.string) else { return nil }
            return self.buffer.inlineMarkup.quoteContents(selection)
        }
        buffer.renderMarkup = { [weak self] in guard let self else { return }; self.paint(self.buffer.language?.tokens ?? [], source: self.buffer.text); self.measureDebugLines() }
        buffer.applyLanguageCompletion = { [weak self] range, insert, source, selection in
            guard let self, self.text.selectedRange() == selection else { return false }
            return self.applySourceEdits([NativeSourceEdit(range: range, text: insert)], source: source)
        }
        buffer.revealDebugLine = { [weak self] line in
            guard let self, let offset = languageOffset(self.buffer.text, ["line": line, "character": 0]) else { return false }
            self.unfoldAll(); self.text.scrollRangeToVisible(NSRange(location: offset, length: 0));return true
        }
        scroll.contentView.postsBoundsChangedNotifications = true
        observer = NotificationCenter.default.addObserver(forName: NSView.boundsDidChangeNotification, object: scroll.contentView, queue: .main) { [weak self] _ in
            MainActor.assumeIsolated { self?.scheduleViewportMeasurement() }
        }
        text.layoutManager?.delegate = folding
        buffer.toggleFold = { [weak self] line in self?.toggleFold(line) }
        buffer.focusSource = { [weak self] in guard let self else { return }; self.text.window?.makeFirstResponder(self.text) }
        buffer.captureRecoveryViewport={ [weak self] in self?.scroll.contentView.bounds.origin ?? .zero }
        buffer.sourceEditorState={ [weak self] in guard let self else{return nil};return NativeSourceEditorState(identity:self.sourceEditorIdentity,source:self.text.string,selection:self.text.selectedRange(),composing:self.text.hasMarkedText(),editable:self.text.isEditable && !self.buffer.readOnly && !self.buffer.saving,attached:self.text.window != nil,selections:max(self.text.selectedRanges.count,self.buffer.multiRanges.count))}
        buffer.applyCompletionDraft = { [weak self] draft,initial in
            guard let self,self.text.selectedRange()==initial,self.text.selectedRanges.count==1,exactUTF8(draft.path,self.buffer.file.path) else{return false}
            let selection=NSRange(location:draft.selection.from,length:draft.selection.to-draft.selection.from)
            let after:SourceSnippetHistoryContext?
            if let batch=draft.caretBatch {
                guard exactUTF8(self.buffer.multiSource,draft.before),self.buffer.multiRanges==batch.before,
                      batch.before.first==initial,batch.after.first==selection else{return false}
                after=SourceSnippetHistoryContext(fields:[],active:0,current:0,parallel:batch.parallel,ranges:batch.after)
            }else{
                after=(draft.continuing ?? beginSnippet(draft.plan.patches.first?.after ?? draft.before,fields:draft.fields))
                    .map{SourceSnippetHistoryContext(fields:$0.fields,active:$0.active,current:$0.current,scopes:$0.scopes)}
            }
            return self.sourceDraftHistory.commit(draft.plan,path:draft.path,before:draft.before,selectionBefore:initial,selectionAfter:selection,contextBefore:self.buffer.snippets.historyContext,contextAfter:after,manager:self.text.undoManager,
                read:{[weak self] in self?.buffer.text ?? ""},apply:{[weak self] edits,source,selected in self?.applySourceEdits(edits,source:source,resultSelection:selected,manageUndo:false) ?? false},notice:{[weak self] text in self?.buffer.snippets.reportFailure(text)},restoreContext:{[weak self] value in self?.buffer.snippets.restoreHistory(value)},contextCost:snippetHistoryCost,discardContext:{[weak self] in _ = self?.buffer.snippets.finish()})
        }
        buffer.canUndoSource={ [weak self] in guard let self else{return false};return !self.buffer.readOnly && !self.text.hasMarkedText()&&self.text.undoManager?.canUndo==true }
        buffer.undoSource={ [weak self] in guard let self,!self.buffer.readOnly,!self.text.hasMarkedText(),let manager=self.text.undoManager,manager.canUndo else{return false};manager.undo();return true }
        buffer.canRedoSource={ [weak self] in guard let self else{return false};return !self.buffer.readOnly && !self.text.hasMarkedText()&&self.text.undoManager?.canRedo==true }
        buffer.redoSource={ [weak self] in guard let self,!self.buffer.readOnly,!self.text.hasMarkedText(),let manager=self.text.undoManager,manager.canRedo else{return false};manager.redo();return true }
        buffer.snippets.commit = { [weak self] input,before in
            guard let self,let plan=snippetChangePlan(path:self.buffer.file.path,before:before.source,input:input) else{return false}
            return self.sourceDraftHistory.commit(plan,path:self.buffer.file.path,before:before.source,selectionBefore:self.text.selectedRange(),selectionAfter:NSRange(location:input.selection.from,length:input.selection.to-input.selection.from),contextBefore:SourceSnippetHistoryContext(fields:before.fields,active:before.active,current:before.current,scopes:before.scopes),contextAfter:SourceSnippetHistoryContext(fields:input.session.fields,active:input.session.active,current:input.session.current,scopes:input.session.scopes),manager:self.text.undoManager,
                read:{[weak self] in self?.buffer.text ?? ""},apply:{[weak self] edits,source,selected in self?.applySourceEdits(edits,source:source,resultSelection:selected,manageUndo:false) ?? false},notice:{[weak self] text in self?.buffer.snippets.reportFailure(text)},restoreContext:{[weak self] value in self?.buffer.snippets.restoreHistory(value)},contextCost:snippetHistoryCost,discardContext:{[weak self] in _ = self?.buffer.snippets.finish()})
        }
        buffer.snippets.commitParallel = { [weak self] change,before in
            guard let self,!(self.text.hasMarkedText()),self.canReflectWorkspaceEdits(change.edits,source:before) else{return false}
            let next=change.state
            let step=ChangePlan(title:"Edit template fields",patches:[SourcePatch(path:self.buffer.file.path,before:before,after:next.source,edits:change.edits.map{
                SourceReplacement(from:$0.range.location,to:NSMaxRange($0.range),text:$0.text)
            })])
            return self.sourceDraftHistory.commit(
                step,path:self.buffer.file.path,before:before,selectionBefore:self.text.selectedRange(),
                selectionAfter:next.selections[next.primaryIndex],contextBefore:self.buffer.snippets.historyContext,
                contextAfter:SourceSnippetHistoryContext(fields:[],active:0,current:0,parallel:next),
                manager:self.text.undoManager,read:{[weak self] in self?.buffer.text ?? ""},
                apply:{[weak self] edits,source,selected in self?.applySourceEdits(edits,source:source,resultSelection:selected,manageUndo:false) ?? false},
                notice:{[weak self] value in self?.buffer.snippets.reportFailure(value)},
                restoreContext:{[weak self] context in self?.buffer.snippets.restoreHistory(context)},
                contextCost:snippetHistoryCost,discardContext:{[weak self] in _ = self?.buffer.snippets.finish()}
            )
        }
        buffer.applySourceEdits = { [weak self] edits, source in self?.applySourceEdits(edits, source: source) ?? false }
        buffer.applyElementDraft = { [weak self] edit, source, selection in
            self?.applySourceEdits([edit], source: source, resultSelection: selection) == true
        }
        buffer.applyLineComment = { [weak self] edit, source, before, after in
            guard let self else { return false }
            return self.sourceDraftHistory.commitEditorCommand(edit, title: "Toggle Line Comment", source: source, before: before, after: after,
                buffer: self.buffer, manager: self.text.undoManager) { [weak self] edits, expected, selection in
                    self?.applySourceEdits(edits, source: expected, resultSelection: selection, manageUndo: false) == true
                }
        }
        buffer.canReflectWorkspaceEdits = { [weak self] edits, source in
            guard let self else { return false }
            return self.canReflectWorkspaceEdits(edits, source: source)
        }
        buffer.adoptSourceDraft = { [weak self] before, after, edit in
            guard let self, exactUTF8(self.buffer.text, before) else { return false }
            let selected = self.text.selectedRange()
            let plan = ChangePlan(title: "Adopt saved source", patches: [
                SourcePatch(path: self.buffer.file.path, before: before, after: after, edits: [edit]),
            ])
            return self.sourceDraftHistory.commit(plan,path:self.buffer.file.path,before:before,selectionBefore:selected,selectionAfter:edit.reviewedSelection(selected),contextBefore:self.buffer.snippets.historyContext,contextAfter:nil as SourceSnippetHistoryContext?,manager:self.text.undoManager,
                read:{[weak self] in self?.buffer.text ?? ""},apply:{[weak self] edits,source,selected in self?.applySourceEdits(edits,source:source,resultSelection:selected,manageUndo:false,reviewedResource:true) ?? false},notice:{[weak self] text in self?.buffer.snippets.reportFailure(text)},restoreContext:{[weak self] value in self?.buffer.snippets.restoreHistory(value)},contextCost:snippetHistoryCost,discardContext:{[weak self] in _ = self?.buffer.snippets.finish()})
        }
        buffer.reflectWorkspaceEdits = { [weak self] edits, source, after in self?.applySourceEdits(edits, source: source, expectedModelSource: after) ?? false }
        buffer.applyTableEdit = { [weak self] edit, source in self?.applyTableEdit(edit, source: source) ?? false }
        buffer.selectSourceRange = { [weak self] range, source in self?.selectSourceRange(range, source: source) ?? false }
        buffer.selectSourceKeepingPresentation = { [weak self] range, source in
            self?.selectSourceRange(range, source: source, revealStructure: false) ?? false
        }
        buffer.renderMultiSelection = { [weak self] in self?.measureDebugLines() }
        paint(buffer.language?.tokens ?? [], source: buffer.text)
        measureDebugLines()
    }
    deinit {
        if let observer { NotificationCenter.default.removeObserver(observer) }
    }
    private func applyPairedSourceInput(_ input: String?) -> Bool {
        guard sourcePairs.mayHandle(input) else { return false }
        let source = text.string, selection = text.selectedRange()
        guard let plan = prepareVisibleApplePair(input, source: source, selection: selection, buffer: buffer,
                                                 pairs: sourcePairs, tables: text.tableRanges, folding: folding) else { return false }
        guard let edit = plan.edit else {
            return selectSourceRange(plan.selection, source: source, revealStructure: false)
        }
        guard sourceDraftHistory.commitEditorCommand(edit, title: "Edit Delimiter Pair", source: source,
                    before: selection, after: plan.selection, buffer: buffer, manager: text.undoManager,
                    apply: { [weak self] edits, expected, selected in
                        self?.applySourceEdits(edits, source: expected, resultSelection: selected, manageUndo: false) == true
                    }) else { sourcePairs.clear(); return false }
        return true
    }

    func selectSourceRange(_ range: NSRange, source: String, revealStructure: Bool = true) -> Bool {
        guard exactUTF8(text.string,source), exactUTF8(buffer.text,source), !text.hasMarkedText(),
              validSourceEdits([NativeSourceEdit(range: range, text: "")], length: (source as NSString).length) else { return false }
        if !buffer.applyingMulti { buffer.clearMulti() }
        if revealStructure { buffer.tableSourceVisible = true; unfoldAll() }
        text.setSelectedRange(range); buffer.selection = range; text.scrollRangeToVisible(range); return true
    }
    func applyTableEdit(_ edit: NativeSourceEdit, source: String) -> Bool {
        guard exactUTF8(buffer.text,source), !buffer.readOnly else { return false }
        let selection = text.selectedRange(), viewport = scroll.contentView.bounds.origin
        guard applySourceEdits([edit], source: source) else { return false }
        text.setSelectedRange(selectionAfterSourceEdit(selection, edit: edit))
        tableViewport = viewport
        scroll.contentView.scroll(to: viewport); scroll.reflectScrolledClipView(scroll.contentView)
        return true
    }
    func canReflectWorkspaceEdits(_ edits: [NativeSourceEdit], source: String) -> Bool {
        !buffer.readOnly && text.isEditable && exactUTF8(text.string,source) && exactUTF8(buffer.text,source) && !text.hasMarkedText() && validSourceEdits(edits, length: (source as NSString).length)
    }
    func applySourceEdits(_ edits: [NativeSourceEdit], source: String, expectedModelSource: String? = nil,resultSelection:NSRange?=nil,manageUndo:Bool=true,reviewedResource:Bool=false) -> Bool {
        guard !buffer.readOnly, (!buffer.saving || text.undoManager?.isUndoing==true || text.undoManager?.isRedoing==true), text.isEditable, exactUTF8(text.string,source), exactUTF8(buffer.text,expectedModelSource ?? source), !text.hasMarkedText(),
              (edits.isEmpty && resultSelection != nil || validSourceEdits(edits, length: (source as NSString).length)) else { return false }
        let resultLength=source.utf16.count+edits.reduce(0){$0+$1.text.utf16.count-$1.range.length}
        if let selected=resultSelection,!validSourceEdits([NativeSourceEdit(range:selected,text:"")],length:resultLength){return false}
        let wasMulti = buffer.applyingMulti; buffer.applyingMulti = true
        if !wasMulti { buffer.clearMulti() }
        defer { buffer.applyingMulti = wasMulti }
        let viewport=scroll.contentView.bounds.origin
        unfoldAll(); text.breakUndoCoalescing()
        let undo = manageUndo ? text.undoManager:nil; undo?.beginUndoGrouping()
        defer { undo?.endUndoGrouping(); text.breakUndoCoalescing() }
        for edit in edits.sorted(by: { $0.range.location > $1.range.location }) { text.insertText(edit.text, replacementRange: edit.range) }
        if let selected=resultSelection{text.setSelectedRange(selected);scroll.contentView.scroll(to:viewport);scroll.reflectScrolledClipView(scroll.contentView);if !reviewedResource {text.scrollRangeToVisible(selected)}}
        buffer.selection = text.selectedRange(); buffer.text = text.string; measureDebugLines(); return true
    }
    func toggleFold(_ line: Int) {
        guard let header = simpleFoldRanges(text.string, markdown: ["md", "markdown"].contains((buffer.file.path as NSString).pathExtension.lowercased())).first(where: { $0.line == line }) else { return }
        if let index = folding.ranges.firstIndex(of: header.range) { folding.ranges.remove(at: index); buffer.foldedLines.remove(line) }
        else {
            guard !text.hasMarkedText() else { return }
            let selection = text.selectedRange()
            if NSIntersectionRange(selection, header.range).length > 0 || NSLocationInRange(selection.location, header.range) { text.setSelectedRange(NSRange(location: header.range.location, length: 0)) }
            folding.ranges.append(header.range); buffer.foldedLines.insert(line)
        }
        invalidateFolds()
    }
    private func invalidateFolds() {
        let manager = text.layoutManager!
        manager.invalidateGlyphs(forCharacterRange: NSRange(location: 0, length: (text.string as NSString).length), changeInLength: 0, actualCharacterRange: nil)
        measureDebugLines()
    }
    private func unfoldAll() {
        guard !folding.ranges.isEmpty else { return }
        folding.ranges = []; buffer.foldedLines = []; invalidateFolds()
    }
    func textView(_ textView: NSTextView, shouldChangeTextIn affectedCharRange: NSRange, replacementString: String?) -> Bool {
        if buffer.applyingMulti { return true }
        if text.performingMarkedInput {return !buffer.readOnly && text.isEditable}
        if text.undoManager?.isUndoing == true || text.undoManager?.isRedoing == true { buffer.clearMulti(); unfoldAll(); return true }
        if exactUTF8(buffer.multiSource,buffer.text), buffer.multiRanges.count > 1, let replacementString, !text.hasMarkedText() {
            if buffer.snippets.parallel != nil {
                if buffer.snippets.inputParallel(source:text.string,primaryRange:affectedCharRange,text:replacementString){return false}
                _ = buffer.snippets.finish()
            }
            return !buffer.replaceMultiple(replacementString, affected: affectedCharRange)
        }
        if let equation = folding.equations.first(where: { NSIntersectionRange($0.range, affectedCharRange).length > 0 || affectedCharRange.length == 0 && affectedCharRange.location > $0.range.location && NSLocationInRange(affectedCharRange.location, $0.range) }) {
            buffer.sourceTable = buffer.inlineMarkup.equations.first { $0.renderedRange == equation.range }?.id
            measureDebugLines(); return false
        }
        if tableSourceEditHitsGrid(affectedCharRange, selection: text.selectedRange(), tables: text.tableRanges) { return false }
        let hidden = folding.ranges.contains { NSIntersectionRange($0, affectedCharRange).length > 0 || NSLocationInRange(affectedCharRange.location, $0) }
        if !hidden,!text.hasMarkedText(),text.selectedRanges.count==1,let replacementString,buffer.snippets.active != nil,buffer.snippets.input(source:text.string,range:affectedCharRange,text:replacementString) != nil{return false}
        unfoldAll(); return !hidden
    }
    func textDidChange(_ notification: Notification) { sourcePairs.observe(text.string); if !buffer.applyingMulti { buffer.clearMulti() }; unfoldAll(); buffer.selection = text.selectedRange(); buffer.text = text.string; paint(buffer.language.map { rebaseNativeTokens($0.tokens, from: $0.tokenSource, to: text.string) } ?? [], source: text.string); measureDebugLines() }
    func textViewDidChangeSelection(_ notification: Notification) {
        if let equation = folding.equations.first(where: { text.selectedRange().location > $0.range.location && NSLocationInRange(text.selectedRange().location, $0.range) }) {
            buffer.sourceTable = buffer.inlineMarkup.equations.first { $0.renderedRange == equation.range }?.id
            measureDebugLines()
        }
        if folding.ranges.contains(where: { text.selectedRange().location > $0.location && NSLocationInRange(text.selectedRange().location, $0) }) { unfoldAll() }
        buffer.snippets.selectionChanged(text.selectedRange())
        if !buffer.applyingMulti, let primary = buffer.multiRanges.first, text.selectedRange() != primary { buffer.clearMulti() }
        buffer.selection = text.selectedRange()
        presentMarkdown()
    }
    func presentMarkdown() {
        refreshPresentation(source: text.string)
        let snapshot = tableSnapshot
        let carets = text.selectedRanges.map(\.rangeValue).filter { $0.length == 0 }.map(\.location)
        let glyphs = exactUTF8(snapshot.source, text.string) ? snapshot.markdownGlyphs(carets: carets) : [:]
        if let manager = text.layoutManager { folding.presentMarkdown(glyphs, in: manager) }
    }
    func textView(_ textView: NSTextView, doCommandBy commandSelector: Selector) -> Bool {
        let snippetCommand=NSStringFromSelector(commandSelector)
        if !text.hasMarkedText(),buffer.snippets.isActive {
            if snippetCommand=="insertTab:",buffer.snippets.move(1){return true}
            if snippetCommand=="insertBacktab:",buffer.snippets.move(-1){return true}
            if snippetCommand=="cancelOperation:",buffer.snippets.finish(){return true}
        }
        if ["insertTab:", "insertBacktab:", "insertNewline:", "deleteBackward:"].contains(NSStringFromSelector(commandSelector)) {
            let selection = text.selectedRange()
            if tableSourceEditHitsGrid(selection, selection: selection, tables: text.tableRanges) { return true }
            if folding.ranges.contains(where: { NSIntersectionRange($0, selection).length > 0 || NSLocationInRange(selection.location, $0) }) { unfoldAll(); return true }
        }
        if NSStringFromSelector(commandSelector) == "insertNewline:", !buffer.readOnly, !text.hasMarkedText() {
            if buffer.multiRanges.count > 1 {
                text.insertText(simpleNewlineText(text.string, at: text.selectedRange().location), replacementRange: text.selectedRange()); return true
            }
            let plan = smartEnter(text.string, range: text.selectedRange(), path: buffer.file.path, unit: simpleIndent(text.string), mode: UserDefaults.standard.string(forKey: "editor.enterIndent") ?? "smart")
            guard !tableSourceEditHitsGrid(plan.range, selection: text.selectedRange(), tables: text.tableRanges) else { return true }
            if buffer.snippets.active != nil,buffer.snippets.input(source:text.string,range:plan.range,text:plan.text,caret:plan.caret) != nil{return true}
            if applySourceEdits([NativeSourceEdit(range: plan.range, text: plan.text)], source: text.string) {
                text.setSelectedRange(NSRange(location: plan.caret, length: 0)); text.scrollRangeToVisible(text.selectedRange())
            }
            return true
        }
        if NSStringFromSelector(commandSelector) == "deleteBackward:", !buffer.readOnly, !text.hasMarkedText(), buffer.multiRanges.count < 2,
           text.selectedRange().length == 0, let range = simpleBackspaceRange(text.string, at: text.selectedRange().location) {
            text.insertText("", replacementRange: range); return true
        }
        if NSStringFromSelector(commandSelector) == "insertBacktab:" || NSStringFromSelector(commandSelector) == "insertTab:" && text.selectedRange().length > 0 {
            guard !buffer.readOnly, !text.hasMarkedText() else { return false }
            _ = applySourceEdits(simpleTabEdits(text.string, range: text.selectedRange(), outdent: NSStringFromSelector(commandSelector) == "insertBacktab:"), source: text.string)
            return true
        }
        if NSStringFromSelector(commandSelector) == "insertTab:" {
            guard !buffer.readOnly, !text.hasMarkedText() else { return false }
            text.insertText(simpleTabText(text.string, at: text.selectedRange().location), replacementRange: text.selectedRange()); return true
        }
        guard NSStringFromSelector(commandSelector) == "complete:" else { return false }
        return buffer.showCaretCompletions?() == true
    }
    private func scheduleViewportMeasurement() {
        guard !viewportMeasureScheduled else { return }
        viewportMeasureScheduled = true
        Task { @MainActor [weak self] in
            guard let self else { return }
            self.viewportMeasureScheduled = false
            // Inline views already sit inside the text view and scroll with it.
            // A clip change only needs current gutter and selection geometry.
            self.measureDebugLines(refreshInlineGeometry: false)
        }
    }

    func measureDebugLines(refreshInlineGeometry: Bool = true) {
        if refreshInlineGeometry { presentTables() }
        guard let manager = text.layoutManager, let container = text.textContainer else { return }
        let source = text.string as NSString, origin = text.textContainerOrigin
        let visible = text.visibleRect.offsetBy(dx: -origin.x, dy: -origin.y)
        let glyphs = manager.glyphRange(forBoundingRect: visible, in: container)
        let visibleCharacters = manager.characterRange(forGlyphRange: glyphs, actualGlyphRange: nil)
        let starts = exactUTF8(tableSnapshot.source, source as String) ? tableSnapshot.lineStarts : nil
        // Until the parse provides its line index, read the prefix once in
        // UTF-16 order for all visible rows. CRLF still contains one LF unit.
        var scanned = 0
        var fallbackLine = 0
        var units = [unichar]()
        func lineNumber(at offset: Int) -> Int {
            if let starts { return inlineLineAt(offset, starts: starts) }
            if offset < scanned { scanned = 0; fallbackLine = 0 }
            if offset > scanned, units.isEmpty { units = [unichar](repeating: 0, count: 2048) }
            while scanned < offset {
                let count = min(units.count, offset - scanned)
                units.withUnsafeMutableBufferPointer {
                    source.getCharacters($0.baseAddress!, range: NSRange(location: scanned, length: count))
                }
                for index in 0..<count where units[index] == 10 { fallbackLine += 1 }
                scanned += count
            }
            return fallbackLine
        }
        var rows: [DebugLine] = []
        manager.enumerateLineFragments(forGlyphRange: glyphs) { rect, used, _, range, _ in
            let offset = manager.characterIndexForGlyph(at: range.location)
            guard !self.folding.contains(offset), offset == 0 || source.character(at: offset - 1) == 10 else { return }
            let line = lineNumber(at: offset)
            if starts != nil, self.tableSnapshot.proseParagraphs.contains(where: { $0.contains(line) && line != $0.lowerBound }) { return }
            let end = manager.characterRange(forGlyphRange: range, actualGlyphRange: nil)
            let trailingX = nativeInlayTrailingX(source: source, fragment: end, usedX: used.maxX + origin.x - self.scroll.contentView.bounds.minX)
            rows.append(DebugLine(line: line, y: rect.minY + origin.y - self.scroll.contentView.bounds.minY,
                                  height: rect.height, trailingX: trailingX))
        }
        // TextKit exposes a separate fragment for an empty document or trailing newline.
        if source.length == 0 || source.character(at: source.length - 1) == 10 {
            let rect = manager.extraLineFragmentRect
            if rect.height > 0 && rect.intersects(visible) {
                rows.append(DebugLine(line: lineNumber(at: source.length),
                    y: rect.minY + origin.y - scroll.contentView.bounds.minY, height: rect.height))
            }
        }
        var selections: [CGRect] = []
        if exactUTF8(buffer.multiSource,text.string), let window = text.window {
            for range in buffer.multiRanges.dropFirst() where range.location <= NSMaxRange(visibleCharacters) && NSMaxRange(range) >= visibleCharacters.location {
                let screen = text.firstRect(forCharacterRange: range, actualRange: nil)
                let rect = text.convert(window.convertFromScreen(screen), from: nil).offsetBy(dx: -scroll.contentView.bounds.minX, dy: -scroll.contentView.bounds.minY)
                selections.append(CGRect(x: rect.minX, y: rect.minY, width: max(2, rect.width), height: rect.height))
            }
        }
        if selections != buffer.multiRects { buffer.multiRects = selections }
        if rows != buffer.visibleDebugLines { buffer.visibleDebugLines = rows }
    }

    // Keep the measured WebKit view mounted when source is exposed, so returning
    // to the same formula can swap the layout and preview in one update. When a
    // changed formula needs measuring, leave the visible source centered.
    private var centeredMath = NSRange(location: 0, length: 0)
    private func presentMath() {
        let source = text.string, storage = text.textStorage!
        let style = text.typingAttributes[.paragraphStyle] as? NSParagraphStyle ?? .default
        let manager = text.layoutManager!, container = text.textContainer!
        let previous = folding.equations
        let equations = tableSnapshot.equations.filter { equation in
            NSMaxRange(equation.renderedRange) <= storage.length &&
                !folding.hides(equation.renderedRange)
        }
        let current = Dictionary(uniqueKeysWithValues: equations.map { ($0.id, $0) })
        let change = exactUTF8(mathSource, source) ? nil
            : InlinePresentationChange(from: mathSource as NSString, to: source as NSString)
        let previousViews = mathViews, previousSizes = mathMeasurements, previousRequests = mathRequests
        mathViews = [:]; mathMeasurements = [:]; mathRequests = [:]
        for (id, host) in previousViews {
            if let old = mathEquations[id],
               let moved = change == nil ? old.renderedRange : change?.map(old.renderedRange),
               let next = current[old.id + moved.location - old.renderedRange.location],
               moved == next.renderedRange, exactUTF8(old.body, next.body), old.displayBlock == next.displayBlock {
                mathViews[next.id] = host
                mathMeasurements[next.id] = previousSizes[id]
                mathRequests[next.id] = previousRequests[id]
            } else { host.removeFromSuperview() }
        }
        mathEquations = current
        mathSource = source
        for equation in equations where mathViews[equation.id] == nil {
            let request = UUID(); mathRequests[equation.id] = request
            let preview = AnyView(NativeMathView(source: equation.body, inline: !equation.displayBlock, onSize: { [weak self] size in
                guard let self, let id = self.mathRequests.first(where: { $0.value == request })?.key,
                      exactUTF8(self.mathSource, self.buffer.text) else { return }
                if self.mathMeasurements[id] != size {
                    self.mathMeasurements[id] = size
                    self.measureDebugLines()
                }
            }).overlay {
                Rectangle().fill(.clear).contentShape(Rectangle())
                    .onTapGesture(count: 2, coordinateSpace: .local) { [weak self] point in
                        guard let self, let id = self.mathRequests.first(where: { $0.value == request })?.key,
                              let equation = self.mathEquations[id] else { return }
                        let width = self.mathViews[id]?.frame.width ?? 1
                        guard self.buffer.toggleEquationSource(id, in: self.mathSource) else { return }
                        let offset = equationSourceCaret(equation, fraction: point.x / max(1, width))
                        _ = self.text.window?.makeFirstResponder(self.text)
                        self.text.setSelectedRange(NSRange(location: offset, length: 0))
                    }
                    .accessibilityLabel("Equation")
                    .accessibilityAddTraits(.isButton)
                    .accessibilityAction { [weak self] in
                        guard let self, let id = self.mathRequests.first(where: { $0.value == request })?.key else { return }
                        _ = self.buffer.toggleEquationSource(id, in: self.mathSource)
                    }
            })
            let host = EquationHost(rootView: preview); host.identifier = NSUserInterfaceItemIdentifier("equation:\(equation.id)")
            host.frame = CGRect(x: -10000, y: -10000, width: 240, height: 80)
            host.alphaValue = 0; mathViews[equation.id] = host; text.addSubview(host)
        }
        let width = max(1, container.size.width - container.lineFragmentPadding * 2 - 1)
        let layouts = equations.compactMap { equation -> EquationLayout? in
            guard equation.id != buffer.sourceTable, let natural = mathMeasurements[equation.id] else { return nil }
            let scale = min(1, width / natural.width, (equation.displayBlock ? 240 : 120) / natural.height)
            return EquationLayout(range: equation.renderedRange, size: CGSize(width: equation.displayBlock ? width : ceil(natural.width * scale), height: ceil(natural.height * scale)))
        }
        buffer.centerEquationSource(storage, previous: &centeredMath, baseStyle: style,
                                    equations: equations, measured: mathMeasurements)
        if previous != layouts {
            folding.equations = layouts
            for item in previous {
                let range = NSIntersectionRange(item.range, NSRange(location: 0, length: storage.length))
                if range.length > 0 { storage.addAttribute(.foregroundColor, value: theme.color(.foreground), range: range) }
            }
            for item in previous + layouts {
                let range = NSIntersectionRange(item.range, NSRange(location: 0, length: storage.length))
                if range.length > 0 { manager.invalidateGlyphs(forCharacterRange: range, changeInLength: 0, actualCharacterRange: nil) }
            }
        }
        for layout in layouts { storage.addAttribute(.foregroundColor, value: NSColor.clear, range: layout.range) }
        let origin = text.textContainerOrigin
        for equation in equations {
            guard let host = mathViews[equation.id] else { continue }
            guard let layout = layouts.first(where: { $0.range == equation.renderedRange }) else {
                host.alphaValue = 0
                continue
            }
            manager.ensureLayout(forCharacterRange: layout.range)
            let glyph = manager.glyphIndexForCharacter(at: layout.range.location)
            let line = manager.lineFragmentRect(forGlyphAt: glyph, effectiveRange: nil), position = manager.location(forGlyphAt: glyph)
            host.frame = CGRect(x: origin.x + line.minX + position.x, y: origin.y + line.minY + (line.height - layout.size.height) / 2, width: layout.size.width, height: layout.size.height)
            host.alphaValue = 1
        }
    }

    private func presentEquations() {
        let source = text.string, storage = text.textStorage!
        presentMath()
        var grouped: [Int: [InlineEquation]] = [:]
        let outputs = buffer.recordedOutputPlacements()
            .merging(buffer.terminalOutputRevision == buffer.sourceEditIdentity ? buffer.terminalOutput : [:]) { _, live in live }
        guard !outputs.isEmpty || !equationViews.isEmpty else { return }
        var starts = [0]
        for (index, unit) in source.utf16.enumerated() where unit == 10 { starts.append(index + 1) }
        for (line, output) in outputs where starts.indices.contains(line) && starts[line] < storage.length {
            grouped[line] = [InlineEquation(line: line, range: NSRange(location: starts[line], length: 0), body: output)]
        }
        let signature = source + "\0" + outputs.keys.sorted().map { "\($0):\(outputs[$0] ?? "")" }.joined()
        if equationSource != signature {
            storage.enumerateAttribute(.paragraphStyle, in: NSRange(location: 0, length: storage.length)) { value, range, _ in
                if (value as? NSParagraphStyle)?.paragraphSpacing == 88 || (value as? NSParagraphStyle)?.paragraphSpacing == 188 { storage.removeAttribute(.paragraphStyle, range: range) }
            }
            for host in equationViews.values { host.removeFromSuperview() }
            equationViews = [:]; equationSource = signature
        }
        for line in Array(equationViews.keys) where grouped[line] == nil {
            if let host = equationViews.removeValue(forKey: line) { host.removeFromSuperview() }
        }
        for (line, values) in grouped {
            guard let first = values.first, first.range.location < storage.length else { continue }
            let anchor = NSRange(location: first.range.location, length: 1)
            let paragraph = (source as NSString).paragraphRange(for: anchor)
            let height: CGFloat = outputs[line] == nil ? 80 : 180
            let retainedView = equationViews[line]
            if folding.hides(anchor) {
                retainedView?.isHidden = true
                if (storage.attribute(.paragraphStyle, at: anchor.location, effectiveRange: nil) as? NSParagraphStyle)?.paragraphSpacing == height + 8 {
                    storage.removeAttribute(.paragraphStyle, range: paragraph)
                }
                continue
            }
            retainedView?.isHidden = false
            let style = NSMutableParagraphStyle(); style.paragraphSpacing = height + 8
            if (storage.attribute(.paragraphStyle, at: first.range.location, effectiveRange: nil) as? NSParagraphStyle)?.paragraphSpacing != height + 8 { storage.addAttribute(.paragraphStyle, value: style, range: paragraph) }
            let preview: AnyView
            if let output = outputs[line] {
                preview = AnyView(NativeInlineTerminal(text: output))
            } else { preview = AnyView(NativeMathView(source: values.map(\.body).joined(separator: " \\qquad "))) }
            let host: EquationHost
            if let existing = equationViews[line] { existing.rootView = preview; host = existing }
            else { host = EquationHost(rootView: preview); equationViews[line] = host; text.addSubview(host) }
            let manager = text.layoutManager!, container = text.textContainer!
            let glyph = manager.glyphRange(forCharacterRange: NSRange(location: first.range.location, length: 1), actualCharacterRange: nil)
            let rect = manager.boundingRect(forGlyphRange: glyph, in: container), origin = text.textContainerOrigin
            host.frame = CGRect(x: origin.x, y: rect.maxY + origin.y + 2, width: max(100, text.bounds.width - 16), height: height)
        }
    }

    private func presentDiagrams() {
        presentEquations()
        let source = text.string
        let storage = text.textStorage!
        let availableDiagrams = !buffer.tableSourceVisible ? tableSnapshot.diagrams.filter { $0.id != buffer.sourceTable } : []
        let diagrams = availableDiagrams.filter { !folding.hides($0.range) }
        let changed = diagrams.map(\.range) != folding.diagrams.map(\.range)
        if !exactUTF8(diagramSource,source) || diagramAnchor != buffer.sourceTable || changed {
            if !exactUTF8(diagramSource, source) {
                let change = InlinePresentationChange(from: diagramSource as NSString, to: source as NSString)
                let previous = diagramViews, previousSizes = buffer.diagramSizes
                let current = Set(availableDiagrams.map(\.range))
                diagramViews = [:]
                for host in previous.values {
                    let old = host.rootView.diagram
                    if let range = change.map(old.range), current.contains(range) {
                        diagramViews[range.location] = host
                        buffer.diagramSizes[range.location] = previousSizes[old.id]
                    } else { host.removeFromSuperview() }
                }
            }
            diagramSource = source; diagramAnchor = buffer.sourceTable
            storage.beginEditing()
            let tabs = NSMutableParagraphStyle()
            for old in folding.diagrams {
                let range = NSIntersectionRange(old.range, NSRange(location: 0, length: storage.length))
                if range.length > 0 { storage.addAttribute(.paragraphStyle, value: tabs, range: range); storage.addAttribute(.foregroundColor, value: theme.color(.foreground), range: range); text.layoutManager!.invalidateGlyphs(forCharacterRange: range, changeInLength: 0, actualCharacterRange: nil) }
            }
            folding.diagrams = diagrams
            let live = Set(availableDiagrams.map(\.id))
            for id in Array(diagramViews.keys) where !live.contains(id) { diagramViews[id]?.removeFromSuperview(); diagramViews.removeValue(forKey: id) }
            let visible = Set(diagrams.map(\.id))
            for (id, host) in diagramViews where !visible.contains(id) { host.isHidden = true }
            for diagram in availableDiagrams where visible.contains(diagram.id) || diagramViews[diagram.id] != nil {
                let preview = NativeDiagramPreview(diagram: diagram, buffer: buffer)
                if let host = diagramViews[diagram.id] { host.rootView = preview }
                else { let host = DiagramHost(rootView: preview); diagramViews[diagram.id] = host; text.addSubview(host) }
            }
            storage.endEditing()
        }
        text.tableRanges = folding.tables.map(\.range) + diagrams.map(\.range)
        for diagram in diagrams {
            let natural = buffer.diagramSizes[diagram.id] ?? CGSize(width: 200, height: 80)
            let width = max(100, text.bounds.width - 16)
            let height: CGFloat = diagram.renderer == "terminal" ? 180 : max(24, ceil(natural.height * min(1, width / max(1, natural.width))))
            let style = NSMutableParagraphStyle(); style.minimumLineHeight = height; style.maximumLineHeight = height
            if (storage.attribute(.paragraphStyle, at: diagram.range.location, effectiveRange: nil) as? NSParagraphStyle)?.minimumLineHeight != height {
                storage.addAttribute(.paragraphStyle, value: style, range: NSRange(location: diagram.range.location, length: 1))
            }
            if storage.attribute(.foregroundColor, at: diagram.range.location, effectiveRange: nil) as? NSColor != .clear {
                storage.addAttribute(.foregroundColor, value: NSColor.clear, range: diagram.range)
            }
            if changed { text.layoutManager!.invalidateGlyphs(forCharacterRange: diagram.range, changeInLength: 0, actualCharacterRange: nil) }
            let manager = text.layoutManager!, container = text.textContainer!
            let glyph = manager.glyphRange(forCharacterRange: NSRange(location: diagram.range.location, length: 1), actualCharacterRange: nil)
            let rect = manager.boundingRect(forGlyphRange: glyph, in: container)
            diagramViews[diagram.id]?.isHidden = false
            diagramViews[diagram.id]?.frame = NSRect(x: text.textContainerOrigin.x, y: rect.minY + text.textContainerOrigin.y, width: max(100, text.bounds.width - 16), height: height)
        }
    }
    private func preserveViewport() -> () -> Void {
        guard let manager = text.layoutManager, let container = text.textContainer,
              (manager.textStorage?.length ?? 0) > 0 else { return {} }
        let viewport = scroll.contentView.bounds.origin
        let origin = text.textContainerOrigin
        let visible = text.visibleRect.offsetBy(dx: -origin.x, dy: -origin.y)
        // A viewport with no laid-out text has no anchor to preserve.
        // Querying the total glyph count here would shape the unseen tail.
        let glyphs = manager.glyphRange(forBoundingRectWithoutAdditionalLayout: visible, in: container)
        guard glyphs.length > 0 else { return {} }
        let character = manager.characterIndexForGlyph(at: glyphs.location)
        let before = manager.lineFragmentRect(forGlyphAt: glyphs.location, effectiveRange: nil, withoutAdditionalLayout: true).minY + origin.y
        return { [self] in
            guard character < (manager.textStorage?.length ?? 0) else { return }
            manager.ensureLayout(forCharacterRange: NSRange(location: character, length: 1))
            let glyph = manager.glyphIndexForCharacter(at: character)
            let after = manager.lineFragmentRect(forGlyphAt: glyph, effectiveRange: nil).minY + text.textContainerOrigin.y
            let position = NSPoint(x: viewport.x, y: max(0, viewport.y + after - before))
            guard scroll.contentView.bounds.origin != position else { return }
            scroll.contentView.scroll(to: position)
            scroll.reflectScrolledClipView(scroll.contentView)
        }
    }
    private func refreshPresentation(source: String) {
        if exactUTF8(buffer.inlineMarkup.source, source) { tableSnapshot = buffer.inlineMarkup }
        else if !exactUTF8(tableSnapshot.source, source) { tableSnapshot = tablePresentation(tableSnapshot, source: source) }
    }

    private func presentTables() {
        let restore = preserveViewport(); defer { restore() }
        let source = text.string
        let storage = text.textStorage!
        let parseCurrent = exactUTF8(buffer.inlineMarkup.source,source)
        refreshPresentation(source: source)
        if !exactUTF8(tableSource, source) {
            let change = InlinePresentationChange(from: tableSource as NSString, to: source as NSString)
            let previous = tableViews, previousHeights = buffer.tableHeights
            tableViews = [:]
            let currentTables = inlineTables(tableSnapshot)
            let current = Set(currentTables.map(\.range))
            let currentIDs = Set(currentTables.map(\.id))
            for host in previous.values {
                let old = host.rootView.table
                if let range = change.map(old.range), current.contains(range) {
                    tableViews[range.location] = host
                    if let height = previousHeights[old.id] { buffer.tableHeights[range.location] = height }
                } else if currentIDs.contains(old.id), tableViews[old.id] == nil {
                    // An in-grid edit already has a guarded transaction and may retain its editor.
                    tableViews[old.id] = host
                } else { host.removeFromSuperview() }
            }
        }
        let availableTables: [InlineTable] = !buffer.tableSourceVisible ? inlineTables(tableSnapshot).filter { $0.id != buffer.sourceTable }.map { value in var value = value; value.preferredHeight = buffer.tableHeights[value.id]; return value } : []
        let tables = availableTables.filter { !folding.hides($0.range) }
        let geometryChanged = folding.tables.map { [$0.range.location, $0.range.length, Int($0.height)] } != tables.map { [$0.range.location, $0.range.length, Int($0.height)] }
        if !exactUTF8(tableSource,source) || tableSourceVisible != buffer.tableSourceVisible || sourceTable != buffer.sourceTable || geometryChanged || tableParseCurrent != parseCurrent {
            tableParseCurrent = parseCurrent
            tableSource = source; tableSourceVisible = buffer.tableSourceVisible; sourceTable = buffer.sourceTable
            storage.beginEditing()
            for table in folding.tables {
                let range = NSIntersectionRange(table.range, NSRange(location: 0, length: storage.length))
                if range.length > 0 { storage.addAttribute(.foregroundColor, value: theme.color(.foreground), range: range) }
            }
            let tabs = NSMutableParagraphStyle(); tabs.tabStops = []; tabs.lineSpacing = 2
            tabs.defaultTabInterval = ("    " as NSString).size(withAttributes: [.font: IDEEditorTheme.font]).width
            if geometryChanged {
                storage.enumerateAttribute(.paragraphStyle, in: NSRange(location: 0, length: storage.length)) { value, range, _ in
                    if let style = value as? NSParagraphStyle, style.minimumLineHeight > 0 { storage.addAttribute(.paragraphStyle, value: tabs, range: range) }
                }
            }
            text.typingAttributes[.paragraphStyle] = tabs
            folding.tables = tables
            text.tableRanges = folding.tables.map(\.range)
            for table in folding.tables where table.range.length > 0 {
                let style = NSMutableParagraphStyle(); style.minimumLineHeight = table.height; style.maximumLineHeight = table.height
                storage.addAttribute(.paragraphStyle, value: style, range: NSRange(location: table.range.location, length: 1))
                storage.addAttribute(.foregroundColor, value: NSColor.clear, range: table.range)
            }
            storage.endEditing()
            if geometryChanged {
                for table in tables { text.layoutManager!.invalidateGlyphs(forCharacterRange: table.range, changeInLength: 0, actualCharacterRange: nil) }
            }
            let live = Set(availableTables.map(\.id))
            for id in Array(tableViews.keys) where !live.contains(id) { tableViews[id]?.removeFromSuperview(); tableViews.removeValue(forKey: id) }
            let visible = Set(tables.map(\.id))
            for (id, host) in tableViews where !visible.contains(id) { host.isHidden = true }
            for table in availableTables where visible.contains(table.id) || tableViews[table.id] != nil {
                let grid = NativeTableGrid(table: table, source: source, buffer: buffer)
                if let host = tableViews[table.id] { host.rootView = grid } else { let host = NSHostingView(rootView: grid); tableViews[table.id] = host; text.addSubview(host) }
            }
        }
        let manager = text.layoutManager!, container = text.textContainer!
        for table in folding.tables {
            if table.range.length > 0 && storage.attribute(.foregroundColor, at: table.range.location, effectiveRange: nil) as? NSColor != .clear { storage.addAttribute(.foregroundColor, value: NSColor.clear, range: table.range) }
            let glyph = manager.glyphRange(forCharacterRange: NSRange(location: table.range.location, length: min(1, table.range.length)), actualCharacterRange: nil)
            let rect = table.range.length == 0 ? CGRect.zero : manager.boundingRect(forGlyphRange: glyph, in: container)
            tableViews[table.id]?.isHidden = false
            tableViews[table.id]?.frame = NSRect(x: text.textContainerOrigin.x, y: rect.minY + text.textContainerOrigin.y, width: max(100, text.bounds.width - 16), height: table.height)
        }
        presentDiagrams()
        if let viewport = tableViewport, exactUTF8(buffer.inlineMarkup.source,source) {
            tableViewport = nil
            scroll.contentView.scroll(to: viewport); scroll.reflectScrolledClipView(scroll.contentView)
        }
    }
    func applyTheme(_ value: IDEEditorTheme) {
        if text.hasMarkedText() {
            pendingTheme = value
            return
        }
        pendingTheme = nil
        guard value != theme else { return }
        theme = value
        text.backgroundColor = value.color(.background)
        text.insertionPointColor = theme.color(.foreground)
        text.selectedTextAttributes[.backgroundColor] = theme.color(.selection)
        let source = text.string
        let tokens = buffer.language.map { rebaseNativeTokens($0.tokens, from: $0.tokenSource, to: source) } ?? []
        paint(tokens, source: source)
    }

    private var paintedAuthorship: [Range<Int>] = []

    func refreshAuthorship() {
        let ranges = buffer.currentAuthorship?.ranges ?? []
        guard paintedAuthorship != ranges else { return }
        let source = buffer.text
        let tokens = buffer.language.map { rebaseNativeTokens($0.tokens, from: $0.tokenSource, to: source) } ?? []
        paint(tokens, source: source)
    }

    private var hadOccurrences = false
    private var hadDiagnosticMarks = false
    private func paint(_ tokens: [NativeSemanticToken], source: String) {
        presentMarkdown()
        guard exactUTF8(text.string,source), !text.hasMarkedText(), let storage = text.textStorage else { return }
        let restore = preserveViewport(); defer { restore() }
        folding.baseFont = theme.sourceFont(for: buffer.file.path)
        storage.beginEditing()
        storage.addAttribute(.foregroundColor, value: theme.color(.foreground), range: NSRange(location: 0, length: storage.length))
        // Foreground colors reset on every paint, including provider-only refreshes.
        let baseFont = folding.baseFont
        let hasInlineMarks = !tableSnapshot.marks.isEmpty
        for mark in tableSnapshot.marks where mark.kind.hasPrefix("syntax-") && NSMaxRange(mark.range) <= storage.length {
            storage.addAttribute(.foregroundColor, value: theme.color(.init(token: mark.kind)), range: mark.range)
        }
        for token in tokens where NSMaxRange(token.range) <= storage.length {
            storage.addAttribute(.foregroundColor, value: theme.color(.init(token: token.kind)), range: token.range)
        }
        if IDEEditorTheme.isMarkdown(buffer.file.path) || hasInlineMarks || hadInlineFonts || hadOccurrences {
            storage.addAttribute(.font, value: baseFont, range: NSRange(location: 0, length: storage.length))
            storage.removeAttribute(.backgroundColor, range: NSRange(location: 0, length: storage.length))
            if hasInlineMarks {
                for mark in tableSnapshot.marks where NSMaxRange(mark.range) <= storage.length {
                    if let font = theme.markupFont(mark.kind, level: mark.level) {
                        storage.addAttribute(.font, value: font, range: mark.range)
                    }
                    if mark.kind == "link" { storage.addAttribute(.foregroundColor, value: theme.color(.property), range: mark.range) }
                    if mark.kind == "code" { storage.addAttribute(.backgroundColor, value: NSColor.quaternaryLabelColor, range: mark.range) }
                    if mark.kind == "diff-add" || mark.kind == "diff-remove" { storage.addAttribute(.backgroundColor, value: (mark.kind == "diff-add" ? NSColor.systemGreen : NSColor.systemRed).withAlphaComponent(0.15), range: mark.range) }
                }
            }
            hadInlineFonts = hasInlineMarks
        }
        hadOccurrences = !(buffer.language?.occurrences.isEmpty ?? true)
        for item in buffer.language?.occurrences ?? [] where NSMaxRange(item.range) <= storage.length {
            storage.addAttribute(.backgroundColor, value: NSColor.controlAccentColor.withAlphaComponent(item.write ? 0.28 : 0.15), range: item.range)
        }
        paintedAuthorship = exactUTF8(buffer.text, source) ? buffer.currentAuthorship?.ranges ?? [] : []
        let diagnosticMarks = buffer.language?.diagnosticMarks ?? []
        if hadDiagnosticMarks || !diagnosticMarks.isEmpty {
            paintNativeDiagnosticMarks(storage, marks: diagnosticMarks)
            hadDiagnosticMarks = !diagnosticMarks.isEmpty
        }
        fadeNativeAuthorship(storage, ranges: paintedAuthorship)
        storage.endEditing()
        text.typingAttributes[.font] = baseFont
        text.typingAttributes[.foregroundColor] = theme.color(.foreground)
        presentTables()
    }
}
@MainActor private enum EditorCache { static var views: [UUID: MacEditor] = [:] }
// SwiftUI owns a fresh host at each tree location. The cached editor moves
// between hosts, so teardown of an old representable cannot detach the new one.
private final class MacEditorHost: NSView {
    private(set) var content: NSView?
    private var measure: () -> Void
    init(_ content: NSView? = nil, measure: @escaping () -> Void = {}) {
        self.content = content
        self.measure = measure
        super.init(frame: .zero)
    }
    required init?(coder: NSCoder) { fatalError("init(coder:) has not been implemented") }

    func present(_ content: NSView, measure: @escaping () -> Void = {}) {
        if self.content?.superview === self { self.content?.removeFromSuperview() }
        self.content = content
        self.measure = measure
        attach()
    }

    func attach() {
        guard let content, window != nil else { return }
        window?.acceptsMouseMovedEvents = true
        let moved = content.superview !== self
        if moved { content.removeFromSuperview(); addSubview(content) }
        let resized = content.frame != bounds
        if resized { content.frame = bounds }
        // Gutter observations can update the representable after every scroll.
        // Recompute rich geometry here only when mounting or changing its bounds.
        if moved || resized { Task { @MainActor [measure] in measure() } }
    }
    override func viewDidMoveToWindow() { super.viewDidMoveToWindow(); attach() }
    override func layout() { super.layout(); attach() }
}
struct NativeEditor: NSViewRepresentable {
    @WorkspaceEditorPalette private var theme: IDEEditorTheme
    @AppStorage(inlineFormattingLimitKey) private var formattingLimit = 0
    let buffer: DocumentBuffer
    var readOnly: Bool? = nil
    var submitMessage: (() -> Void)? = nil
    func sizeThatFits(_ proposal: ProposedViewSize, nsView: NSView, context: Context) -> CGSize? {
        CGSize(width: proposal.width ?? 600, height: proposal.height ?? 400)
    }
    func makeNSView(context: Context) -> NSView {
        let editor = EditorCache.views[buffer.id] ?? MacEditor(buffer, theme: theme)
        EditorCache.views[buffer.id] = editor
        editor.text.submitMessage = submitMessage
        return MacEditorHost(editor.scroll) { [weak editor] in editor?.measureDebugLines() }
    }
    func updateNSView(_ view: NSView, context: Context) {
        buffer.setInlineFormattingLimit(formattingLimit)
        if let editor = EditorCache.views[buffer.id] {
            editor.text.submitMessage = submitMessage
            if !exactUTF8(editor.text.string,buffer.text) {
                let viewport = editor.scroll.contentView.bounds.origin
                let length = buffer.text.utf16.count
                let start = min(buffer.selection.location, length)
                let selection = NSRange(location: start, length: min(buffer.selection.length, length - start))
                editor.text.string = buffer.text
                editor.text.setSelectedRange(selection)
                editor.presentMarkdown()
                editor.scroll.contentView.scroll(to: viewport)
                editor.scroll.reflectScrolledClipView(editor.scroll.contentView)
                editor.text.undoManager?.removeAllActions()
                Task { @MainActor [weak editor] in editor?.measureDebugLines() }
            }
            editor.applyTheme(theme)
            editor.refreshAuthorship()
            let editable = !(readOnly ?? buffer.readOnly)
            if editor.text.isEditable != editable {
                let selection = editor.text.selectedRanges, viewport = editor.scroll.contentView.bounds.origin
                editor.text.isEditable = editable
                if editor.text.selectedRanges != selection { editor.text.selectedRanges = selection }
                if editor.scroll.contentView.bounds.origin != viewport {
                    editor.scroll.contentView.scroll(to: viewport)
                    editor.scroll.reflectScrolledClipView(editor.scroll.contentView)
                }
            }
        }
        (view as? MacEditorHost)?.attach()
        if let pending=buffer.recoveryViewport,let editor=EditorCache.views[buffer.id]{let revision=buffer.sourceEditIdentity,selection=editor.text.selectedRange();Task { @MainActor in
            guard buffer.recoveryViewport != nil,buffer.sourceEditIdentity==revision,editor.text.selectedRange()==selection,editor.text.window != nil else{return}
            buffer.recoveryViewport=nil;let range=NSRange(location:min(pending.selection.anchor,pending.selection.head),length:abs(pending.selection.head-pending.selection.anchor));editor.text.setSelectedRange(range);buffer.selection=range;editor.scroll.layoutSubtreeIfNeeded();editor.scroll.contentView.scroll(to:CGPoint(x:pending.scroll_x,y:pending.scroll_y));editor.scroll.reflectScrolledClipView(editor.scroll.contentView)
        }}
    }
}
#else
import UIKit
@MainActor private final class MobileEditor: NSObject, UITextViewDelegate, UITextPasteDelegate, UIGestureRecognizerDelegate {
    private let sourceEditorIdentity=UUID()
    let text:SimpleTextView
    private let sourceTextStorage:NSTextStorage
    private let sourceLayoutManager:NSLayoutManager
    private let folding = FoldLayout()
    private let sourceDraftHistory=SourceDraftHistory()
    private let sourcePairs = AppleSourcePairs()
    private var markedSnippet:CapturedMarkedSnippet?
    private var tableViewport: CGPoint?
    private var diagramSource = ""
    private var diagramAnchor: Int?
    private var equationViews: [Int: EquationHost] = [:]
    private var equationSource = ""
    private var mathSource = ""
    private var mathEquations: [Int: InlineEquation] = [:]
    private var mathViews: [Int: EquationHost] = [:]
    private var mathMeasurements: [Int: CGSize] = [:]
    private var mathRequests: [Int: UUID] = [:]
    private var diagramViews: [Int: DiagramHost] = [:]
    private var tableSnapshot = InlineSnapshot(source: "")
    private var tableSource = ""
    private var tableParseCurrent = false
    private var tableSourceVisible = false
    private var sourceTable: Int?
    #if os(macOS)
    private var tableViews: [Int: NSHostingView<NativeTableGrid>] = [:]
    #else
    private var tableViews: [Int: UIHostingController<NativeTableGrid>] = [:]
    #endif
    private var hadInlineFonts = false
    let buffer: DocumentBuffer
    private var theme: IDEEditorTheme
    private var pendingTheme: IDEEditorTheme?
    init(_ buffer: DocumentBuffer, theme: IDEEditorTheme = IDEEditorTheme()) {
        self.theme = theme
        self.buffer = buffer
        // The imported TextKit convenience initializer is a UIKit class factory.
        // The designated initializer runs Swift-owned input/history initialization.
        let storage=NSTextStorage()
        let manager=NSLayoutManager()
        let container=NSTextContainer(size:CGSize(width:0,height:CGFloat.greatestFiniteMagnitude))
        container.widthTracksTextView=true
        container.heightTracksTextView=false
        storage.addLayoutManager(manager)
        manager.addTextContainer(container)
        self.sourceTextStorage=storage
        self.sourceLayoutManager=manager
        self.text=SimpleTextView(frame:.zero,textContainer:container)
        super.init()
        text.font = theme.sourceFont(for: buffer.file.path)
        text.backgroundColor = theme.color(.background)
        text.textColor = theme.color(.foreground)
        let tabs = NSMutableParagraphStyle(); tabs.tabStops = []; tabs.lineSpacing = 2
        tabs.defaultTabInterval = ("    " as NSString).size(withAttributes: [.font: IDEEditorTheme.font]).width
        text.typingAttributes[.paragraphStyle] = tabs
        text.autocorrectionType = .no; text.autocapitalizationType = .none
        text.smartQuotesType = .no; text.smartDashesType = .no; text.smartInsertDeleteType = .no
        text.text = buffer.text; text.isEditable = !buffer.readOnly; text.alwaysBounceVertical = true
        text.selectedRange = buffer.selection
        text.accessibilityLabel = buffer.file.path; text.delegate = self; text.pasteDelegate = self
        text.pairedSourceInput = { [weak self] input in self?.applyPairedSourceInput(input) == true }
        let equationTap = UITapGestureRecognizer(target: self, action: #selector(restoreEquationPreview(_:)))
        equationTap.numberOfTapsRequired = 2
        equationTap.delegate = self
        for existing in text.gestureRecognizers ?? [] where (existing as? UITapGestureRecognizer)?.numberOfTapsRequired == 2 {
            existing.require(toFail: equationTap)
        }
        text.addGestureRecognizer(equationTap)
        text.beginSnippetComposition = { [weak self] range in
            guard let self else{return false}
            self.unfoldAll()
            guard self.text.undoManager != nil,self.text.isEditable,self.text.window != nil,
                  let capture=CapturedMarkedSnippet(buffer:self.buffer,source:self.text.text ?? "",selection:self.text.selectedRange,range:range) else{
                self.buffer.clearMulti()
                _ = self.buffer.snippets.finish()
                return false
            }
            self.markedSnippet=capture
            return true
        }
        text.reportSnippetComposition = { [weak self] finished in
            guard let self else{return}
            self.buffer.selection = self.text.selectedRange; self.buffer.text = self.text.text
            defer {
                if finished, let pending = self.pendingTheme { self.applyTheme(pending) }
            }
            guard finished,let lease=self.markedSnippet else{return}
            self.markedSnippet=nil
            let observed=self.text.text ?? ""
            let selected=self.text.selectedRange
            completeMarkedSnippet(
                lease, buffer:self.buffer, observed:observed, selected:selected,
                history:self.sourceDraftHistory, manager:self.text.undoManager,
                admitted:self.text.isEditable && self.text.window != nil,
                apply:{[weak self] edits,source,selection in self?.applySourceEdits(edits,source:source,resultSelection:selection,manageUndo:false) ?? false}
            )
        }
        text.linkAtCaret = { [weak self] in
            guard let self else { return nil }
            return self.buffer.inlineLink(at: self.text.selectedRange, in: self.text.text)
        }
        text.openLink = { [weak self] link in
            guard let self, self.text.linkAtCaret?() == link else { return false }
            return self.buffer.followInlineLink(link)
        }
        text.snippetActive={ [weak self] in self?.buffer.snippets.isActive == true }
        text.completionKeyAvailable = { [weak buffer] in buffer?.mobileCompletionKeyAvailable?() == true }
        text.handleCompletionKey = { [weak buffer] input in buffer?.acceptMobileCompletionKey(input) == true }
        text.handleCompletionControl = { [weak buffer] input in buffer?.mobileCompletionControl?(input) }
        text.snippetCommand={ [weak self] direction in guard let self else{return false};return direction==0 ? self.buffer.snippets.finish():self.buffer.snippets.move(direction) }

        buffer.navigate = { [weak self] fraction in
            guard let self else { return }
            self.unfoldAll()
            let source = self.text.text as NSString
            let offset = min(source.length, max(0, Int(Double(source.length) * fraction)))
            self.text.scrollRangeToVisible(source.lineRange(for: NSRange(location: offset, length: 0)))
        }
        buffer.renderLanguage = { [weak self] tokens, source in self?.paint(tokens, source: source) }
        buffer.renderOccurrences = { [weak self] _ in
            guard let self else { return }
            self.paint(self.buffer.language?.tokens ?? [], source: self.buffer.text)
        }
        buffer.renderDiagnosticMarks = { [weak self] _ in
            guard let self else { return }
            let source = self.buffer.text
            let tokens = self.buffer.language.map { rebaseNativeTokens($0.tokens, from: $0.tokenSource, to: source) } ?? []
            self.paint(tokens, source: source)
        }
        text.copiedQuote = { [weak self] selection in
            guard let self, exactUTF8(self.buffer.inlineMarkup.source, self.text.text ?? "") else { return nil }
            return self.buffer.inlineMarkup.quoteContents(selection)
        }
        buffer.renderMarkup = { [weak self] in guard let self else { return }; self.paint(self.buffer.language?.tokens ?? [], source: self.buffer.text); self.measureDebugLines() }
        buffer.applyLanguageCompletion = { [weak self] range, insert, source, selection in
            guard let self, self.text.selectedRange == selection else { return false }
            return self.applySourceEdits([NativeSourceEdit(range: range, text: insert)], source: source)
        }
        buffer.revealDebugLine = { [weak self] line in
            guard let self, let offset = languageOffset(self.buffer.text, ["line": line, "character": 0]) else { return false }
            self.unfoldAll(); self.text.scrollRangeToVisible(NSRange(location: offset, length: 0));return true
        }
        text.layoutManager.delegate = folding
        buffer.toggleFold = { [weak self] line in self?.toggleFold(line) }
        buffer.mobileCaretFrame = { [weak self] in
            guard let self, self.text.isFirstResponder else { return nil }
            return self.buffer.mobileDocumentationFrame?()
        }
        buffer.mobileDocumentationFrame = { [weak self] in
            guard let view = self?.text, view.window != nil, view.markedTextRange == nil,
                  let position = view.selectedTextRange?.end else { return nil }
            let rect = view.caretRect(for: position)
            return rect.offsetBy(dx: -view.bounds.minX, dy: -view.bounds.minY)
        }
        buffer.focusSource = { [weak self] in self?.text.becomeFirstResponder() }
        buffer.releaseSourceFocus = { [weak self] in
            guard let text = self?.text, text.isFirstResponder else { return }
            _ = text.resignFirstResponder()
        }
        buffer.captureRecoveryViewport={ [weak self] in self?.text.contentOffset ?? .zero }
        buffer.sourceEditorState={ [weak self] in guard let self else{return nil};return NativeSourceEditorState(identity:self.sourceEditorIdentity,source:self.text.text ?? "",selection:self.text.selectedRange,composing:self.text.markedTextRange != nil,editable:self.text.isEditable && !self.buffer.readOnly && !self.buffer.saving,attached:self.text.window != nil,selections:max(1,self.buffer.multiRanges.count))}
        buffer.applyCompletionDraft = { [weak self] draft,initial in
            guard let self,self.text.selectedRange==initial,exactUTF8(draft.path,self.buffer.file.path) else{return false}
            let selection=NSRange(location:draft.selection.from,length:draft.selection.to-draft.selection.from)
            let after:SourceSnippetHistoryContext?
            if let batch=draft.caretBatch {
                guard exactUTF8(self.buffer.multiSource,draft.before),self.buffer.multiRanges==batch.before,
                      batch.before.first==initial,batch.after.first==selection else{return false}
                after=SourceSnippetHistoryContext(fields:[],active:0,current:0,parallel:batch.parallel,ranges:batch.after)
            }else{
                after=(draft.continuing ?? beginSnippet(draft.plan.patches.first?.after ?? draft.before,fields:draft.fields))
                    .map{SourceSnippetHistoryContext(fields:$0.fields,active:$0.active,current:$0.current,scopes:$0.scopes)}
            }
            return self.sourceDraftHistory.commit(draft.plan,path:draft.path,before:draft.before,selectionBefore:initial,selectionAfter:selection,contextBefore:self.buffer.snippets.historyContext,contextAfter:after,manager:self.text.undoManager,
                read:{[weak self] in self?.buffer.text ?? ""},apply:{[weak self] edits,source,selected in self?.applySourceEdits(edits,source:source,resultSelection:selected,manageUndo:false) ?? false},notice:{[weak self] text in self?.buffer.snippets.reportFailure(text)},restoreContext:{[weak self] value in self?.buffer.snippets.restoreHistory(value)},contextCost:snippetHistoryCost,discardContext:{[weak self] in _ = self?.buffer.snippets.finish()})
        }
        buffer.canUndoSource={ [weak self] in guard let self else{return false};return !self.buffer.readOnly&&self.text.markedTextRange==nil&&self.text.undoManager?.canUndo==true }
        buffer.undoSource={ [weak self] in guard let self,!self.buffer.readOnly,self.text.markedTextRange==nil,let manager=self.text.undoManager,manager.canUndo else{return false};manager.undo();return true }
        buffer.canRedoSource={ [weak self] in guard let self else{return false};return !self.buffer.readOnly&&self.text.markedTextRange==nil&&self.text.undoManager?.canRedo==true }
        buffer.redoSource={ [weak self] in guard let self,!self.buffer.readOnly,self.text.markedTextRange==nil,let manager=self.text.undoManager,manager.canRedo else{return false};manager.redo();return true }
        buffer.snippets.commit = { [weak self] input,before in
            guard let self,let plan=snippetChangePlan(path:self.buffer.file.path,before:before.source,input:input) else{return false}
            return self.sourceDraftHistory.commit(plan,path:self.buffer.file.path,before:before.source,selectionBefore:self.text.selectedRange,selectionAfter:NSRange(location:input.selection.from,length:input.selection.to-input.selection.from),contextBefore:SourceSnippetHistoryContext(fields:before.fields,active:before.active,current:before.current,scopes:before.scopes),contextAfter:SourceSnippetHistoryContext(fields:input.session.fields,active:input.session.active,current:input.session.current,scopes:input.session.scopes),manager:self.text.undoManager,
                read:{[weak self] in self?.buffer.text ?? ""},apply:{[weak self] edits,source,selected in self?.applySourceEdits(edits,source:source,resultSelection:selected,manageUndo:false) ?? false},notice:{[weak self] text in self?.buffer.snippets.reportFailure(text)},restoreContext:{[weak self] value in self?.buffer.snippets.restoreHistory(value)},contextCost:snippetHistoryCost,discardContext:{[weak self] in _ = self?.buffer.snippets.finish()})
        }
        buffer.snippets.commitParallel = { [weak self] change,before in
            guard let self,!(self.text.markedTextRange != nil),self.canReflectWorkspaceEdits(change.edits,source:before) else{return false}
            let next=change.state
            let step=ChangePlan(title:"Edit template fields",patches:[SourcePatch(path:self.buffer.file.path,before:before,after:next.source,edits:change.edits.map{
                SourceReplacement(from:$0.range.location,to:NSMaxRange($0.range),text:$0.text)
            })])
            return self.sourceDraftHistory.commit(
                step,path:self.buffer.file.path,before:before,selectionBefore:self.text.selectedRange,
                selectionAfter:next.selections[next.primaryIndex],contextBefore:self.buffer.snippets.historyContext,
                contextAfter:SourceSnippetHistoryContext(fields:[],active:0,current:0,parallel:next),
                manager:self.text.undoManager,read:{[weak self] in self?.buffer.text ?? ""},
                apply:{[weak self] edits,source,selected in self?.applySourceEdits(edits,source:source,resultSelection:selected,manageUndo:false) ?? false},
                notice:{[weak self] value in self?.buffer.snippets.reportFailure(value)},
                restoreContext:{[weak self] context in self?.buffer.snippets.restoreHistory(context)},
                contextCost:snippetHistoryCost,discardContext:{[weak self] in _ = self?.buffer.snippets.finish()}
            )
        }
        buffer.applySourceEdits = { [weak self] edits, source in self?.applySourceEdits(edits, source: source) ?? false }
        buffer.applyElementDraft = { [weak self] edit, source, selection in
            self?.applySourceEdits([edit], source: source, resultSelection: selection) == true
        }
        buffer.applyLineComment = { [weak self] edit, source, before, after in
            guard let self else { return false }
            return self.sourceDraftHistory.commitEditorCommand(edit, title: "Toggle Line Comment", source: source, before: before, after: after,
                buffer: self.buffer, manager: self.text.undoManager) { [weak self] edits, expected, selection in
                    self?.applySourceEdits(edits, source: expected, resultSelection: selection, manageUndo: false) == true
                }
        }
        buffer.canReflectWorkspaceEdits = { [weak self] edits, source in
            guard let self else { return false }
            return self.canReflectWorkspaceEdits(edits, source: source)
        }
        buffer.adoptSourceDraft = { [weak self] before, after, edit in
            guard let self, exactUTF8(self.buffer.text, before) else { return false }
            let selected = self.text.selectedRange
            let plan = ChangePlan(title: "Adopt saved source", patches: [
                SourcePatch(path: self.buffer.file.path, before: before, after: after, edits: [edit]),
            ])
            return self.sourceDraftHistory.commit(plan,path:self.buffer.file.path,before:before,selectionBefore:selected,selectionAfter:edit.reviewedSelection(selected),contextBefore:self.buffer.snippets.historyContext,contextAfter:nil as SourceSnippetHistoryContext?,manager:self.text.undoManager,
                read:{[weak self] in self?.buffer.text ?? ""},apply:{[weak self] edits,source,selected in self?.applySourceEdits(edits,source:source,resultSelection:selected,manageUndo:false,reviewedResource:true) ?? false},notice:{[weak self] text in self?.buffer.snippets.reportFailure(text)},restoreContext:{[weak self] value in self?.buffer.snippets.restoreHistory(value)},contextCost:snippetHistoryCost,discardContext:{[weak self] in _ = self?.buffer.snippets.finish()})
        }
        buffer.reflectWorkspaceEdits = { [weak self] edits, source, after in self?.applySourceEdits(edits, source: source, expectedModelSource: after) ?? false }
        buffer.applyTableEdit = { [weak self] edit, source in self?.applyTableEdit(edit, source: source) ?? false }
        buffer.selectSourceRange = { [weak self] range, source in self?.selectSourceRange(range, source: source) ?? false }
        buffer.selectSourceKeepingPresentation = { [weak self] range, source in
            self?.selectSourceRange(range, source: source, revealStructure: false) ?? false
        }
        buffer.renderMultiSelection = { [weak self] in self?.measureDebugLines() }
        paint(buffer.language?.tokens ?? [], source: buffer.text)
        measureDebugLines()
    }
    private func applyPairedSourceInput(_ input: String?) -> Bool {
        guard sourcePairs.mayHandle(input) else { return false }
        let source = text.text ?? "", selection = text.selectedRange
        guard let plan = prepareVisibleApplePair(input, source: source, selection: selection, buffer: buffer,
                                                 pairs: sourcePairs, tables: text.tableRanges, folding: folding) else { return false }
        guard let edit = plan.edit else {
            return selectSourceRange(plan.selection, source: source, revealStructure: false)
        }
        guard sourceDraftHistory.commitEditorCommand(edit, title: "Edit Delimiter Pair", source: source,
                    before: selection, after: plan.selection, buffer: buffer, manager: text.undoManager,
                    apply: { [weak self] edits, expected, selected in
                        self?.applySourceEdits(edits, source: expected, resultSelection: selected, manageUndo: false) == true
                    }) else { sourcePairs.clear(); return false }
        return true
    }

    func selectSourceRange(_ range: NSRange, source: String, revealStructure: Bool = true) -> Bool {
        guard exactUTF8(text.text,source), exactUTF8(buffer.text,source), text.markedTextRange == nil,
              validSourceEdits([NativeSourceEdit(range: range, text: "")], length: (source as NSString).length) else { return false }
        if !buffer.applyingMulti { buffer.clearMulti() }
        if revealStructure { buffer.tableSourceVisible = true; unfoldAll() }
        text.selectedRange = range; buffer.selection = range; text.scrollRangeToVisible(range); return true
    }
    func applyTableEdit(_ edit: NativeSourceEdit, source: String) -> Bool {
        guard exactUTF8(buffer.text,source), !buffer.readOnly else { return false }
        let selection = text.selectedRange, viewport = text.contentOffset
        guard applySourceEdits([edit], source: source) else { return false }
        text.selectedRange = selectionAfterSourceEdit(selection, edit: edit)
        tableViewport = viewport; text.setContentOffset(viewport, animated: false)
        return true
    }
    func canReflectWorkspaceEdits(_ edits: [NativeSourceEdit], source: String) -> Bool {
        !buffer.readOnly && text.isEditable && exactUTF8(text.text,source) && exactUTF8(buffer.text,source) && text.markedTextRange == nil && validSourceEdits(edits, length: (source as NSString).length)
    }
    func textPasteConfigurationSupporting(
        _ supporting: any UITextPasteConfigurationSupporting,
        performPasteOf value: NSAttributedString,
        to range: UITextRange
    ) -> UITextRange {
        guard supporting === text, text.window != nil, text.isEditable, !buffer.readOnly,
              !buffer.resourceDeleted, text.markedTextRange == nil,
              !value.string.isEmpty, exactUTF8(text.text, buffer.text) else { return range }
        let start = text.offset(from: text.beginningOfDocument, to: range.start)
        let end = text.offset(from: text.beginningOfDocument, to: range.end)
        guard start >= 0, end >= start else { return range }
        let target = NSRange(location: start, length: end - start)
        let selected = text.selectedRange
        let source = buffer.text
        let insertion = value.string
        let context = buffer.snippets.historyContext
        let multiple = target == selected && buffer.multiRanges.first == target && exactUTF8(buffer.multiSource, source)
        let ranges = multiple ? buffer.multiRanges.sorted { $0.location < $1.location } : [target]
        guard let primary = ranges.firstIndex(of: target) else { return range }
        let edits = ranges.map { NativeSourceEdit(range: $0, text: insertion) }
        guard canReflectWorkspaceEdits(edits, source: source),
              !ranges.contains(where: { tableSourceEditHitsGrid($0, selection: selected, tables: text.tableRanges) }) else { return range }
        if ranges.contains(where: { edit in
            folding.ranges.contains { NSIntersectionRange($0, edit).length > 0 || NSLocationInRange(edit.location, $0) }
        }) { unfoldAll(); return range }

        if ranges.count > 1, buffer.snippets.inputParallel(source: source, primaryRange: target, text: insertion) {
            return text.selectedTextRange ?? range
        }
        if ranges.count == 1, buffer.snippets.active != nil,
           buffer.snippets.input(source: source, range: target, text: insertion) != nil {
            return text.selectedTextRange ?? range
        }
        guard Set(ranges).count == ranges.count else { return range }
        let result = NSMutableString(string: source)
        for edit in edits.reversed() { result.replaceCharacters(in: edit.range, with: edit.text) }
        let count = insertion.utf16.count
        var delta = 0
        let carets = ranges.map { edit in
            let caret = NSRange(location: edit.location + delta + count, length: 0)
            delta += count - edit.length
            return caret
        }
        let plan = ChangePlan(title: "Paste", patches: [SourcePatch(
            path: buffer.file.path, before: source, after: result as String,
            edits: ranges.map { SourceReplacement(from: $0.location, to: NSMaxRange($0), text: insertion) }
        )])
        let selection = carets[primary]
        let logicalCarets = [selection] + carets.enumerated().compactMap { $0.offset == primary ? nil : $0.element }
        let contextAfter = carets.count > 1 ? SourceSnippetHistoryContext(fields: [], active: 0, current: 0, ranges: logicalCarets) : nil
        guard sourceDraftHistory.commit(
            plan, path: buffer.file.path, before: source, selectionBefore: selected, selectionAfter: selection,
            contextBefore: context, contextAfter: contextAfter, manager: text.undoManager,
            read: { [weak self] in self?.buffer.text ?? "" },
            apply: { [weak self] edits, before, selection in
                guard let self, !self.buffer.resourceDeleted else { return false }
                return self.applySourceEdits(edits, source: before, resultSelection: selection, manageUndo: false, userInput: true)
            },
            notice: { [weak self] in self?.buffer.snippets.reportFailure($0) },
            restoreContext: { [weak self] in self?.buffer.snippets.restoreHistory($0) },
            contextCost: snippetHistoryCost, discardContext: { [weak self] in _ = self?.buffer.snippets.finish() }
        ) else { return range }
        guard let first = text.position(from: text.beginningOfDocument, offset: selection.location - count),
              let last = text.position(from: first, offset: count) else { return range }
        return text.textRange(from: first, to: last) ?? range
    }
    func applySourceEdits(_ edits: [NativeSourceEdit], source: String, expectedModelSource: String? = nil,resultSelection:NSRange?=nil,manageUndo:Bool=true,userInput:Bool=false,reviewedResource:Bool=false) -> Bool {
        guard !buffer.readOnly, (!buffer.saving || userInput || text.undoManager?.isUndoing==true || text.undoManager?.isRedoing==true), text.isEditable, exactUTF8(text.text,source), exactUTF8(buffer.text,expectedModelSource ?? source), text.markedTextRange == nil,
              (edits.isEmpty && resultSelection != nil || validSourceEdits(edits, length: (source as NSString).length)) else { return false }
        let ordered = edits.sorted { $0.range.location > $1.range.location }
        var resultingSelection = resultSelection
        if expectedModelSource != nil {
            let initial = text.selectedRange
            guard validSourceEdits([NativeSourceEdit(range: initial, text: "")], length: source.utf16.count) else { return false }
            resultingSelection = ordered.reduce(initial) { selectionAfterSourceEdit($0, edit: $1) }
        }
        let resultLength=source.utf16.count+edits.reduce(0){$0+$1.text.utf16.count-$1.range.length}
        if let selected=resultingSelection,!validSourceEdits([NativeSourceEdit(range:selected,text:"")],length:resultLength){return false}
        let exactStorage = !manageUndo || userInput || expectedModelSource != nil || reviewedResource
        let replacements: [(UITextRange, String)]
        if exactStorage {
            func scalarBoundary(_ offset: Int) -> Bool {
                String.Index(utf16Offset: offset, in: source).samePosition(in: source.unicodeScalars) != nil
            }
            guard exactUTF8(sourceTextStorage.string, source), ordered.allSatisfy({
                scalarBoundary($0.range.location) && scalarBoundary(NSMaxRange($0.range))
            }) else { return false }
            if let expectedModelSource {
                let reconstructed = NSMutableString(string: source)
                for edit in ordered { reconstructed.replaceCharacters(in: edit.range, with: edit.text) }
                guard exactUTF8(reconstructed as String, expectedModelSource) else { return false }
            }
            replacements = []
        } else {
            replacements = ordered.compactMap { edit in
                guard let start = text.position(from: text.beginningOfDocument, offset: edit.range.location),
                      let end = text.position(from: start, offset: edit.range.length),
                      let target = text.textRange(from: start, to: end) else { return nil }
                return (target, edit.text)
            }
            guard replacements.count == edits.count else { return false }
        }
        let wasMulti = buffer.applyingMulti; buffer.applyingMulti = true
        if !wasMulti { buffer.clearMulti() }
        defer { buffer.applyingMulti = wasMulti }
        let viewport=text.contentOffset
        unfoldAll()
        let undo = manageUndo && expectedModelSource == nil ? text.undoManager:nil; undo?.beginUndoGrouping()
        defer { undo?.endUndoGrouping() }
        if exactStorage {
            sourceTextStorage.beginEditing()
            for edit in ordered { sourceTextStorage.replaceCharacters(in: edit.range, with: edit.text) }
            sourceTextStorage.endEditing()
        } else {
            for (target, replacement) in replacements { text.replace(target, withText: replacement) }
        }
        if let selected = resultingSelection {
            text.selectedRange = selected
            text.setContentOffset(viewport, animated: false)
            if expectedModelSource == nil && !reviewedResource { text.scrollRangeToVisible(selected) }
        }
        if let expectedModelSource, !exactUTF8(text.text, expectedModelSource) { return false }
        textViewDidChange(text); return true
    }
    func toggleFold(_ line: Int) {
        guard let header = simpleFoldRanges(text.text ?? "", markdown: ["md", "markdown"].contains((buffer.file.path as NSString).pathExtension.lowercased())).first(where: { $0.line == line }) else { return }
        if let index = folding.ranges.firstIndex(of: header.range) { folding.ranges.remove(at: index); buffer.foldedLines.remove(line) }
        else {
            guard text.markedTextRange == nil else { return }
            let selection = text.selectedRange
            if NSIntersectionRange(selection, header.range).length > 0 || NSLocationInRange(selection.location, header.range) { text.selectedRange = NSRange(location: header.range.location, length: 0) }
            folding.ranges.append(header.range); buffer.foldedLines.insert(line)
        }
        invalidateFolds()
    }
    private func invalidateFolds() {
        let manager = text.layoutManager
        manager.invalidateGlyphs(forCharacterRange: NSRange(location: 0, length: ((text.text ?? "") as NSString).length), changeInLength: 0, actualCharacterRange: nil)
        measureDebugLines()
    }
    private func unfoldAll() {
        guard !folding.ranges.isEmpty else { return }
        folding.ranges = []; buffer.foldedLines = []; invalidateFolds()
    }
    private func equationPoint(_ point: CGPoint) -> CGPoint {
        CGPoint(x: point.x - text.textContainerInset.left, y: point.y - text.textContainerInset.top)
    }
    func gestureRecognizer(_ gestureRecognizer: UIGestureRecognizer, shouldReceive touch: UITouch) -> Bool {
        text.markedTextRange == nil &&
            (buffer.exposedEquation(at: equationPoint(touch.location(in: text)), layout: sourceLayoutManager, container: text.textContainer) != nil ||
             buffer.inlineLink(at: equationPoint(touch.location(in: text)), layout: sourceLayoutManager, container: text.textContainer) != nil)
    }
    @objc private func restoreEquationPreview(_ gesture: UITapGestureRecognizer) {
        let point = equationPoint(gesture.location(in: text))
        if !buffer.restoreEquationPreview(at: point, layout: sourceLayoutManager, container: text.textContainer) {
            _ = buffer.followInlineLink(at: point, layout: sourceLayoutManager, container: text.textContainer)
        }
    }
    func textView(_ textView: UITextView, shouldChangeTextIn range: NSRange, replacementText text: String) -> Bool {
        // The host may refresh a recorded reading. Text input and its history
        // have no write authority over the retained bytes.
        guard textView.isEditable, !buffer.readOnly else { return false }
        if buffer.applyingMulti { return true }
        if self.text.performingMarkedInput { return true }
        if textView.undoManager?.isUndoing == true || textView.undoManager?.isRedoing == true { buffer.clearMulti(); unfoldAll(); return true }
        if textView.markedTextRange == nil, let replacement = buffer.mobileCompletionInput?(text, range) {
            if !replacement.isEmpty {
                let selected = NSRange(location: range.location + replacement.utf16.count, length: 0)
                _ = applySourceEdits([NativeSourceEdit(range: range, text: replacement)], source: textView.text, resultSelection: selected)
            }
            return false
        }
        if textView.undoManager?.isUndoing != true && textView.undoManager?.isRedoing != true,
           let equation = folding.equations.first(where: { NSIntersectionRange($0.range, range).length > 0 || range.length == 0 && range.location > $0.range.location && NSLocationInRange(range.location, $0.range) }) {
            buffer.sourceTable = buffer.inlineMarkup.equations.first { $0.renderedRange == equation.range }?.id
            measureDebugLines(); return false
        }
        if text == "\n" || text == "\t" {
            if tableSourceEditHitsGrid(range, selection: textView.selectedRange, tables: self.text.tableRanges) { return false }
            if folding.ranges.contains(where: { NSIntersectionRange($0, range).length > 0 || NSLocationInRange(range.location, $0) }) { unfoldAll(); return false }
        }
        if text=="\t",textView.markedTextRange==nil,buffer.snippets.move(1){return false}
        if textView.markedTextRange==nil,buffer.snippets.parallel != nil,buffer.multiRanges.count>1 {
            if buffer.snippets.inputParallel(source:textView.text,primaryRange:range,text:text){return false}
            _ = buffer.snippets.finish()
        }
        if text != "\n",text != "\t",textView.markedTextRange==nil,buffer.snippets.active != nil,!tableSourceEditHitsGrid(range,selection:textView.selectedRange,tables:self.text.tableRanges),!folding.ranges.contains(where:{NSIntersectionRange($0,range).length>0||NSLocationInRange(range.location,$0)}),buffer.snippets.input(source:textView.text,range:range,text:text) != nil{return false}
        if text == "\n", textView.markedTextRange == nil, !buffer.readOnly, buffer.multiRanges.count < 2 {
            let plan = smartEnter(textView.text, range: range, path: buffer.file.path, unit: simpleIndent(textView.text), mode: UserDefaults.standard.string(forKey: "editor.enterIndent") ?? "smart")
            guard !tableSourceEditHitsGrid(plan.range, selection: textView.selectedRange, tables: self.text.tableRanges) else { return false }
            if buffer.snippets.active != nil,buffer.snippets.input(source:textView.text,range:plan.range,text:plan.text,caret:plan.caret) != nil{return false}
            // Let UIKit insert and record an ordinary Return in its native
            // history. Only indentation or range changes need a replacement.
            if plan.range == range, plan.text == text { unfoldAll(); return true }
            if applySourceEdits([NativeSourceEdit(range: plan.range, text: plan.text)], source: textView.text) {
                textView.selectedRange = NSRange(location: plan.caret, length: 0); buffer.selection = textView.selectedRange
            }
            return false
        }
        if text.isEmpty, range.length == 1, textView.selectedRange.length == 0, NSMaxRange(range) == textView.selectedRange.location,
           textView.markedTextRange == nil, !buffer.readOnly, buffer.multiRanges.count < 2,
           let deletion = simpleBackspaceRange(textView.text, at: NSMaxRange(range)), deletion.length > 1 {
            guard !tableSourceEditHitsGrid(deletion, selection: textView.selectedRange, tables: self.text.tableRanges) else { return false }
            if folding.ranges.contains(where: { NSIntersectionRange($0, deletion).length > 0 }) { unfoldAll(); return false }
            _ = applySourceEdits([NativeSourceEdit(range: deletion, text: "")], source: textView.text); return false
        }
        if text == "\t", textView.markedTextRange == nil, !buffer.readOnly {
            _ = applySourceEdits(simpleTabEdits(textView.text, range: range), source: textView.text)
            return false
        }
        if textView.undoManager?.isUndoing == true || textView.undoManager?.isRedoing == true { buffer.clearMulti(); unfoldAll(); return true }
        if exactUTF8(buffer.multiSource,buffer.text), buffer.multiRanges.count > 1, textView.markedTextRange == nil {
            _ = buffer.replaceMultiple(text, affected: range); return false
        }
        if tableSourceEditHitsGrid(range, selection: textView.selectedRange, tables: self.text.tableRanges) { return false }
        let hidden = folding.ranges.contains { NSIntersectionRange($0, range).length > 0 || NSLocationInRange(range.location, $0) }
        unfoldAll(); return !hidden
    }
    func textView(_ textView: UITextView, editMenuForTextIn range: NSRange, suggestedActions: [UIMenuElement]) -> UIMenu? {
        guard textView.markedTextRange == nil, let link = text.linkAtCaret?() else { return nil }
        let open = UIAction(title: "Open Link") { [weak self] _ in
            guard let self, self.text.markedTextRange == nil else { return }
            _ = self.text.openLink?(link)
        }
        return UIMenu(children: [open] + suggestedActions)
    }
    func textViewDidChange(_ textView: UITextView) { sourcePairs.observe(textView.text ?? ""); if !buffer.applyingMulti { buffer.clearMulti() }; unfoldAll(); buffer.selection = textView.selectedRange; buffer.text = textView.text; paint(buffer.language.map { rebaseNativeTokens($0.tokens, from: $0.tokenSource, to: textView.text) } ?? [], source: textView.text); measureDebugLines() }
    func textViewDidChangeSelection(_ textView: UITextView) {
        if let equation = folding.equations.first(where: { textView.selectedRange.location > $0.range.location && NSLocationInRange(textView.selectedRange.location, $0.range) }) {
            buffer.sourceTable = buffer.inlineMarkup.equations.first { $0.renderedRange == equation.range }?.id
            measureDebugLines()
        }
        if folding.ranges.contains(where: { textView.selectedRange.location > $0.location && NSLocationInRange(textView.selectedRange.location, $0) }) { unfoldAll() }
        buffer.snippets.selectionChanged(textView.selectedRange)
        if !buffer.applyingMulti, let primary = buffer.multiRanges.first, textView.selectedRange != primary { buffer.clearMulti() }
        buffer.selection = textView.selectedRange
        presentMarkdown()
    }
    func presentMarkdown() {
        refreshPresentation(source: text.text ?? "")
        let snapshot = tableSnapshot, selection = text.selectedRange
        let carets = selection.length == 0 ? [selection.location] : []
        let glyphs = exactUTF8(snapshot.source, text.text ?? "") ? snapshot.markdownGlyphs(carets: carets) : [:]
        folding.presentMarkdown(glyphs, in: sourceLayoutManager)
    }
    func scrollViewDidScroll(_ scrollView: UIScrollView) { measureDebugLines() }
    func measureDebugLines() {
        presentTables()
        let manager = text.layoutManager, container = text.textContainer
        let source = (text.text ?? "") as NSString, inset = text.textContainerInset
        let visible = CGRect(x: 0, y: text.contentOffset.y - inset.top, width: text.bounds.width, height: text.bounds.height)
        manager.ensureLayout(forBoundingRect: visible, in: container)
        let glyphs = manager.glyphRange(forBoundingRect: visible, in: container)
        let visibleCharacters = manager.characterRange(forGlyphRange: glyphs, actualGlyphRange: nil)
        let starts = exactUTF8(tableSnapshot.source,source as String) ? tableSnapshot.lineStarts : nil
        var rows: [DebugLine] = []
        manager.enumerateLineFragments(forGlyphRange: glyphs) { rect, used, _, range, _ in
            let offset = manager.characterIndexForGlyph(at: range.location)
            guard !self.folding.contains(offset), offset == 0 || source.character(at: offset - 1) == 10 else { return }
            let line = starts.map { inlineLineAt(offset, starts: $0) } ?? source.substring(to: offset).filter { $0 == "\n" }.count
            if starts != nil, self.tableSnapshot.proseParagraphs.contains(where: { $0.contains(line) && line != $0.lowerBound }) { return }
            let end = manager.characterRange(forGlyphRange: range, actualGlyphRange: nil)
            let trailingX = nativeInlayTrailingX(source: source, fragment: end, usedX: used.maxX + inset.left - self.text.contentOffset.x)
            rows.append(DebugLine(line: line, y: rect.minY + inset.top - self.text.contentOffset.y,
                                  height: rect.height, trailingX: trailingX))
        }
        if source.length == 0 || source.character(at: source.length - 1) == 10 {
            let rect = manager.extraLineFragmentRect
            if rect.height > 0 {
                rows.append(DebugLine(line: starts.map { inlineLineAt(source.length, starts: $0) } ?? source.substring(to: source.length).filter { $0 == "\n" }.count,
                    y: rect.minY + inset.top - text.contentOffset.y, height: rect.height))
            }
        }
        var selections: [CGRect] = []
        if exactUTF8(buffer.multiSource,text.text) {
            for range in buffer.multiRanges.dropFirst() where range.location <= NSMaxRange(visibleCharacters) && NSMaxRange(range) >= visibleCharacters.location {
                guard let start = text.position(from: text.beginningOfDocument, offset: range.location), let end = text.position(from: start, offset: range.length), let target = text.textRange(from: start, to: end) else { continue }
                let rects = range.length == 0 ? [text.caretRect(for: start)] : text.selectionRects(for: target).map(\.rect)
                selections += rects.map { $0.offsetBy(dx: -text.contentOffset.x, dy: -text.contentOffset.y) }
            }
        }
        if selections != buffer.multiRects { buffer.multiRects = selections }
        if rows != buffer.visibleDebugLines { buffer.visibleDebugLines = rows }
    }

    // Keep the measured WebKit view mounted when source is exposed, so returning
    // to the same formula can swap the layout and preview in one update. When a
    // changed formula needs measuring, leave the visible source centered.
    private var centeredMath = NSRange(location: 0, length: 0)
    private func presentMath() {
        let source = text.text ?? "", storage = text.textStorage
        let style = text.typingAttributes[.paragraphStyle] as? NSParagraphStyle ?? .default
        let manager = text.layoutManager, container = text.textContainer
        let previous = folding.equations
        let equations = tableSnapshot.equations.filter { equation in
            NSMaxRange(equation.renderedRange) <= storage.length &&
                !folding.hides(equation.renderedRange)
        }
        let current = Dictionary(uniqueKeysWithValues: equations.map { ($0.id, $0) })
        let change = exactUTF8(mathSource, source) ? nil
            : InlinePresentationChange(from: mathSource as NSString, to: source as NSString)
        let previousViews = mathViews, previousSizes = mathMeasurements, previousRequests = mathRequests
        mathViews = [:]; mathMeasurements = [:]; mathRequests = [:]
        for (id, host) in previousViews {
            if let old = mathEquations[id],
               let moved = change == nil ? old.renderedRange : change?.map(old.renderedRange),
               let next = current[old.id + moved.location - old.renderedRange.location],
               moved == next.renderedRange, exactUTF8(old.body, next.body), old.displayBlock == next.displayBlock {
                mathViews[next.id] = host
                mathMeasurements[next.id] = previousSizes[id]
                mathRequests[next.id] = previousRequests[id]
            } else { host.view.removeFromSuperview() }
        }
        mathEquations = current
        mathSource = source
        for equation in equations where mathViews[equation.id] == nil {
            let request = UUID(); mathRequests[equation.id] = request
            let preview = AnyView(NativeMathView(source: equation.body, inline: !equation.displayBlock, onSize: { [weak self] size in
                guard let self, let id = self.mathRequests.first(where: { $0.value == request })?.key,
                      exactUTF8(self.mathSource, self.buffer.text) else { return }
                if self.mathMeasurements[id] != size {
                    self.mathMeasurements[id] = size
                    self.measureDebugLines()
                }
            }).overlay {
                Rectangle().fill(.clear).contentShape(Rectangle())
                    .onTapGesture(count: 2, coordinateSpace: .local) { [weak self] point in
                        guard let self, let id = self.mathRequests.first(where: { $0.value == request })?.key,
                              let equation = self.mathEquations[id] else { return }
                        let width = self.mathViews[id]?.view.frame.width ?? 1
                        guard self.buffer.toggleEquationSource(id, in: self.mathSource) else { return }
                        let offset = equationSourceCaret(equation, fraction: point.x / max(1, width))
                        _ = self.text.becomeFirstResponder()
                        self.text.selectedRange = NSRange(location: offset, length: 0)
                    }
                    .accessibilityLabel("Equation")
                    .accessibilityAddTraits(.isButton)
                    .accessibilityAction { [weak self] in
                        guard let self, let id = self.mathRequests.first(where: { $0.value == request })?.key else { return }
                        _ = self.buffer.toggleEquationSource(id, in: self.mathSource)
                    }
            })
            let host = EquationHost(rootView: preview); host.view.accessibilityIdentifier = "equation:\(equation.id)"
            host.view!.frame = CGRect(x: -10000, y: -10000, width: 240, height: 80)
            host.view.alpha = 0; mathViews[equation.id] = host; text.addSubview(host.view)
        }
        let width = max(1, container.size.width - container.lineFragmentPadding * 2 - 1)
        let layouts = equations.compactMap { equation -> EquationLayout? in
            guard equation.id != buffer.sourceTable, let natural = mathMeasurements[equation.id] else { return nil }
            let scale = min(1, width / natural.width, (equation.displayBlock ? 240 : 120) / natural.height)
            return EquationLayout(range: equation.renderedRange, size: CGSize(width: equation.displayBlock ? width : ceil(natural.width * scale), height: ceil(natural.height * scale)))
        }
        buffer.centerEquationSource(storage, previous: &centeredMath, baseStyle: style,
                                    equations: equations, measured: mathMeasurements)
        if previous != layouts {
            folding.equations = layouts
            for item in previous {
                let range = NSIntersectionRange(item.range, NSRange(location: 0, length: storage.length))
                if range.length > 0 { storage.addAttribute(.foregroundColor, value: theme.color(.foreground), range: range) }
            }
            for item in previous + layouts {
                let range = NSIntersectionRange(item.range, NSRange(location: 0, length: storage.length))
                if range.length > 0 { manager.invalidateGlyphs(forCharacterRange: range, changeInLength: 0, actualCharacterRange: nil) }
            }
        }
        for layout in layouts { storage.addAttribute(.foregroundColor, value: UIColor.clear, range: layout.range) }
        let origin = CGPoint(x: text.textContainerInset.left, y: text.textContainerInset.top)
        for equation in equations {
            guard let host = mathViews[equation.id] else { continue }
            guard let layout = layouts.first(where: { $0.range == equation.renderedRange }) else {
                host.view.alpha = 0
                continue
            }
            manager.ensureLayout(forCharacterRange: layout.range)
            let glyph = manager.glyphIndexForCharacter(at: layout.range.location)
            let line = manager.lineFragmentRect(forGlyphAt: glyph, effectiveRange: nil), position = manager.location(forGlyphAt: glyph)
            host.view!.frame = CGRect(x: origin.x + line.minX + position.x, y: origin.y + line.minY + (line.height - layout.size.height) / 2, width: layout.size.width, height: layout.size.height)
            host.view.alpha = 1
        }
    }

    private func presentEquations() {
        let source = text.text ?? "", storage = text.textStorage
        presentMath()
        var grouped: [Int: [InlineEquation]] = [:]
        let outputs = buffer.recordedOutputPlacements()
            .merging(buffer.terminalOutputRevision == buffer.sourceEditIdentity ? buffer.terminalOutput : [:]) { _, live in live }
        var starts = [0]
        for (index, unit) in source.utf16.enumerated() where unit == 10 { starts.append(index + 1) }
        for (line, output) in outputs where starts.indices.contains(line) && starts[line] < storage.length {
            grouped[line] = [InlineEquation(line: line, range: NSRange(location: starts[line], length: 0), body: output)]
        }
        let signature = source + "\0" + outputs.keys.sorted().map { "\($0):\(outputs[$0] ?? "")" }.joined()
        if equationSource != signature {
            storage.enumerateAttribute(.paragraphStyle, in: NSRange(location: 0, length: storage.length)) { value, range, _ in
                if (value as? NSParagraphStyle)?.paragraphSpacing == 88 || (value as? NSParagraphStyle)?.paragraphSpacing == 188 { storage.removeAttribute(.paragraphStyle, range: range) }
            }
            for host in equationViews.values { host.view.removeFromSuperview() }
            equationViews = [:]; equationSource = signature
        }
        for line in Array(equationViews.keys) where grouped[line] == nil {
            if let host = equationViews.removeValue(forKey: line) { host.view.removeFromSuperview() }
        }
        for (line, values) in grouped {
            guard let first = values.first, first.range.location < storage.length else { continue }
            let anchor = NSRange(location: first.range.location, length: 1)
            let paragraph = (source as NSString).paragraphRange(for: anchor)
            let height: CGFloat = outputs[line] == nil ? 80 : 180
            let retainedView = equationViews[line]?.view
            if folding.hides(anchor) {
                retainedView?.isHidden = true
                if (storage.attribute(.paragraphStyle, at: anchor.location, effectiveRange: nil) as? NSParagraphStyle)?.paragraphSpacing == height + 8 {
                    storage.removeAttribute(.paragraphStyle, range: paragraph)
                }
                continue
            }
            retainedView?.isHidden = false
            let style = NSMutableParagraphStyle(); style.paragraphSpacing = height + 8
            if (storage.attribute(.paragraphStyle, at: first.range.location, effectiveRange: nil) as? NSParagraphStyle)?.paragraphSpacing != height + 8 { storage.addAttribute(.paragraphStyle, value: style, range: paragraph) }
            let preview: AnyView
            if let output = outputs[line] {
                preview = AnyView(NativeInlineTerminal(text: output))
            } else { preview = AnyView(NativeMathView(source: values.map(\.body).joined(separator: " \\qquad "))) }
            let host: EquationHost
            if let existing = equationViews[line] { existing.rootView = preview; host = existing }
            else { host = EquationHost(rootView: preview); equationViews[line] = host; text.addSubview(host.view) }
            let manager = text.layoutManager, container = text.textContainer
            let glyph = manager.glyphRange(forCharacterRange: NSRange(location: first.range.location, length: 1), actualCharacterRange: nil)
            let rect = manager.boundingRect(forGlyphRange: glyph, in: container), origin = CGPoint(x: text.textContainerInset.left, y: text.textContainerInset.top)
            host.view.frame = CGRect(x: origin.x, y: rect.maxY + origin.y + 2, width: max(100, text.bounds.width - 16), height: height)
        }
    }

    private func presentDiagrams() {
        presentEquations()
        let source = text.text ?? ""
        let storage = text.textStorage
        let availableDiagrams = !buffer.tableSourceVisible ? tableSnapshot.diagrams.filter { $0.id != buffer.sourceTable } : []
        let diagrams = availableDiagrams.filter { !folding.hides($0.range) }
        let changed = diagrams.map(\.range) != folding.diagrams.map(\.range)
        if !exactUTF8(diagramSource,source) || diagramAnchor != buffer.sourceTable || changed {
            if !exactUTF8(diagramSource, source) {
                let change = InlinePresentationChange(from: diagramSource as NSString, to: source as NSString)
                let previous = diagramViews, previousSizes = buffer.diagramSizes
                let current = Set(availableDiagrams.map(\.range))
                diagramViews = [:]
                for host in previous.values {
                    let old = host.rootView.diagram
                    if let range = change.map(old.range), current.contains(range) {
                        diagramViews[range.location] = host
                        buffer.diagramSizes[range.location] = previousSizes[old.id]
                    } else { host.view.removeFromSuperview() }
                }
            }
            diagramSource = source; diagramAnchor = buffer.sourceTable
            storage.beginEditing()
            let tabs = NSMutableParagraphStyle()
            for old in folding.diagrams {
                let range = NSIntersectionRange(old.range, NSRange(location: 0, length: storage.length))
                if range.length > 0 { storage.addAttribute(.paragraphStyle, value: tabs, range: range); storage.addAttribute(.foregroundColor, value: theme.color(.foreground), range: range); text.layoutManager.invalidateGlyphs(forCharacterRange: range, changeInLength: 0, actualCharacterRange: nil) }
            }
            folding.diagrams = diagrams
            let live = Set(availableDiagrams.map(\.id))
            for id in Array(diagramViews.keys) where !live.contains(id) { diagramViews[id]?.view.removeFromSuperview(); diagramViews.removeValue(forKey: id) }
            let visible = Set(diagrams.map(\.id))
            for (id, host) in diagramViews where !visible.contains(id) { host.view.isHidden = true }
            for diagram in availableDiagrams where visible.contains(diagram.id) || diagramViews[diagram.id] != nil {
                let preview = NativeDiagramPreview(diagram: diagram, buffer: buffer)
                if let host = diagramViews[diagram.id] { host.rootView = preview }
                else { let host = DiagramHost(rootView: preview); diagramViews[diagram.id] = host; text.addSubview(host.view) }
            }
            storage.endEditing()
        }
        text.tableRanges = folding.tables.map(\.range) + diagrams.map(\.range)
        for diagram in diagrams {
            let natural = buffer.diagramSizes[diagram.id] ?? CGSize(width: 200, height: 80)
            let width = max(100, text.bounds.width - 16)
            let height: CGFloat = diagram.renderer == "terminal" ? 180 : max(24, ceil(natural.height * min(1, width / max(1, natural.width))))
            let style = NSMutableParagraphStyle(); style.minimumLineHeight = height; style.maximumLineHeight = height
            if (storage.attribute(.paragraphStyle, at: diagram.range.location, effectiveRange: nil) as? NSParagraphStyle)?.minimumLineHeight != height {
                storage.addAttribute(.paragraphStyle, value: style, range: NSRange(location: diagram.range.location, length: 1))
            }
            if storage.attribute(.foregroundColor, at: diagram.range.location, effectiveRange: nil) as? UIColor != .clear {
                storage.addAttribute(.foregroundColor, value: UIColor.clear, range: diagram.range)
            }
            if changed { text.layoutManager.invalidateGlyphs(forCharacterRange: diagram.range, changeInLength: 0, actualCharacterRange: nil) }
            let manager = text.layoutManager, container = text.textContainer
            let glyph = manager.glyphRange(forCharacterRange: NSRange(location: diagram.range.location, length: 1), actualCharacterRange: nil)
            let rect = manager.boundingRect(forGlyphRange: glyph, in: container)
            diagramViews[diagram.id]?.view.isHidden = false
            diagramViews[diagram.id]?.view.frame = CGRect(x: text.textContainerInset.left, y: rect.minY + text.textContainerInset.top, width: max(100, text.bounds.width - text.textContainerInset.left - text.textContainerInset.right), height: height)
        }
    }
    private func preserveViewport() -> () -> Void {
        let manager = text.layoutManager, container = text.textContainer
        guard manager.numberOfGlyphs > 0 else { return {} }
        let viewport = text.contentOffset
        let glyph = min(manager.glyphIndex(for: CGPoint(x: viewport.x, y: viewport.y - text.textContainerInset.top), in: container), manager.numberOfGlyphs - 1)
        let character = manager.characterIndexForGlyph(at: glyph)
        let before = manager.lineFragmentRect(forGlyphAt: glyph, effectiveRange: nil).minY
        return { [self] in
            guard character < (text.text as NSString).length else { return }
            manager.ensureLayout(forCharacterRange: NSRange(location: character, length: 1))
            let after = manager.lineFragmentRect(forGlyphAt: manager.glyphIndexForCharacter(at: character), effectiveRange: nil).minY
            text.setContentOffset(CGPoint(x: viewport.x, y: max(-text.adjustedContentInset.top, viewport.y + after - before)), animated: false)
        }
    }
    private func refreshPresentation(source: String) {
        if exactUTF8(buffer.inlineMarkup.source, source) { tableSnapshot = buffer.inlineMarkup }
        else if !exactUTF8(tableSnapshot.source, source) { tableSnapshot = tablePresentation(tableSnapshot, source: source) }
    }

    private func presentTables() {
        let restore = preserveViewport(); defer { restore() }
        let source = text.text ?? ""
        let storage = text.textStorage
        let parseCurrent = exactUTF8(buffer.inlineMarkup.source,source)
        refreshPresentation(source: source)
        if !exactUTF8(tableSource, source) {
            let change = InlinePresentationChange(from: tableSource as NSString, to: source as NSString)
            let previous = tableViews, previousHeights = buffer.tableHeights
            tableViews = [:]
            let currentTables = inlineTables(tableSnapshot)
            let current = Set(currentTables.map(\.range))
            let currentIDs = Set(currentTables.map(\.id))
            for host in previous.values {
                let old = host.rootView.table
                if let range = change.map(old.range), current.contains(range) {
                    tableViews[range.location] = host
                    if let height = previousHeights[old.id] { buffer.tableHeights[range.location] = height }
                } else if currentIDs.contains(old.id), tableViews[old.id] == nil {
                    // An in-grid edit already has a guarded transaction and may retain its editor.
                    tableViews[old.id] = host
                } else { host.view.removeFromSuperview() }
            }
        }
        let availableTables: [InlineTable] = !buffer.tableSourceVisible ? inlineTables(tableSnapshot).filter { $0.id != buffer.sourceTable }.map { value in var value = value; value.preferredHeight = buffer.tableHeights[value.id]; return value } : []
        let tables = availableTables.filter { !folding.hides($0.range) }
        let geometryChanged = folding.tables.map { [$0.range.location, $0.range.length, Int($0.height)] } != tables.map { [$0.range.location, $0.range.length, Int($0.height)] }
        if !exactUTF8(tableSource,source) || tableSourceVisible != buffer.tableSourceVisible || sourceTable != buffer.sourceTable || geometryChanged || tableParseCurrent != parseCurrent {
            tableParseCurrent = parseCurrent
            tableSource = source; tableSourceVisible = buffer.tableSourceVisible; sourceTable = buffer.sourceTable
            let tabs = NSMutableParagraphStyle(); tabs.tabStops = []; tabs.lineSpacing = 2
            tabs.defaultTabInterval = ("    " as NSString).size(withAttributes: [.font: IDEEditorTheme.font]).width
            storage.beginEditing()
            for table in folding.tables {
                let range = NSIntersectionRange(table.range, NSRange(location: 0, length: storage.length))
                if range.length > 0 { storage.addAttribute(.foregroundColor, value: theme.color(.foreground), range: range) }
            }
            if geometryChanged {
                storage.enumerateAttribute(.paragraphStyle, in: NSRange(location: 0, length: storage.length)) { value, range, _ in
                    if let style = value as? NSParagraphStyle, style.minimumLineHeight > 0 { storage.addAttribute(.paragraphStyle, value: tabs, range: range) }
                }
            }
            folding.tables = tables
            text.tableRanges = folding.tables.map(\.range)
            for table in folding.tables where table.range.length > 0 {
                let style = NSMutableParagraphStyle(); style.minimumLineHeight = table.height; style.maximumLineHeight = table.height
                storage.addAttribute(.paragraphStyle, value: style, range: NSRange(location: table.range.location, length: 1))
                storage.addAttribute(.foregroundColor, value: UIColor.clear, range: table.range)
            }
            storage.endEditing()
            // UIKit may lay out the insertion point when reading typing attributes.
            text.typingAttributes[.paragraphStyle] = tabs
            if geometryChanged {
                for table in tables { text.layoutManager.invalidateGlyphs(forCharacterRange: table.range, changeInLength: 0, actualCharacterRange: nil) }
            }
            let live = Set(availableTables.map(\.id))
            for id in Array(tableViews.keys) where !live.contains(id) { tableViews[id]?.view.removeFromSuperview(); tableViews.removeValue(forKey: id) }
            let visible = Set(tables.map(\.id))
            for (id, host) in tableViews where !visible.contains(id) { host.view.isHidden = true }
            for table in availableTables where visible.contains(table.id) || tableViews[table.id] != nil {
                let grid = NativeTableGrid(table: table, source: source, buffer: buffer)
                if let host = tableViews[table.id] { host.rootView = grid } else { let host = UIHostingController(rootView: grid); host.view.backgroundColor = .clear; tableViews[table.id] = host; text.addSubview(host.view) }
            }
        }
        let manager = text.layoutManager, container = text.textContainer
        for table in folding.tables {
            if table.range.length > 0 && storage.attribute(.foregroundColor, at: table.range.location, effectiveRange: nil) as? UIColor != .clear { storage.addAttribute(.foregroundColor, value: UIColor.clear, range: table.range) }
            let glyph = manager.glyphRange(forCharacterRange: NSRange(location: table.range.location, length: min(1, table.range.length)), actualCharacterRange: nil)
            let rect = table.range.length == 0 ? CGRect.zero : manager.boundingRect(forGlyphRange: glyph, in: container)
            tableViews[table.id]?.view.isHidden = false
            tableViews[table.id]?.view.frame = CGRect(x: text.textContainerInset.left, y: rect.minY + text.textContainerInset.top, width: max(100, text.bounds.width - text.textContainerInset.left - text.textContainerInset.right), height: table.height)
        }
        presentDiagrams()
        if let viewport = tableViewport, exactUTF8(buffer.inlineMarkup.source,source) {
            tableViewport = nil; text.setContentOffset(viewport, animated: false)
        }
    }
    func applyTheme(_ value: IDEEditorTheme) {
        if text.markedTextRange != nil {
            pendingTheme = value
            return
        }
        pendingTheme = nil
        guard value != theme else { return }
        theme = value
        text.backgroundColor = value.color(.background)
        let source = text.text ?? ""
        let tokens = buffer.language.map { rebaseNativeTokens($0.tokens, from: $0.tokenSource, to: source) } ?? []
        paint(tokens, source: source)
    }

    private var paintedAuthorship: [Range<Int>] = []

    func refreshAuthorship() {
        let ranges = buffer.currentAuthorship?.ranges ?? []
        guard paintedAuthorship != ranges else { return }
        let source = buffer.text
        let tokens = buffer.language.map { rebaseNativeTokens($0.tokens, from: $0.tokenSource, to: source) } ?? []
        paint(tokens, source: source)
    }

    private var hadOccurrences = false
    private var hadDiagnosticMarks = false
    private func paint(_ tokens: [NativeSemanticToken], source: String) {
        presentMarkdown()
        guard exactUTF8(text.text,source), text.markedTextRange == nil else { return }
        let storage = text.textStorage
        let restore = preserveViewport(); defer { restore() }
        folding.baseFont = theme.sourceFont(for: buffer.file.path)
        storage.beginEditing()
        storage.addAttribute(.foregroundColor, value: theme.color(.foreground), range: NSRange(location: 0, length: storage.length))
        // Foreground colors reset on every paint, including provider-only refreshes.
        let baseFont = folding.baseFont
        let hasInlineMarks = !tableSnapshot.marks.isEmpty
        for mark in tableSnapshot.marks where mark.kind.hasPrefix("syntax-") && NSMaxRange(mark.range) <= storage.length {
            storage.addAttribute(.foregroundColor, value: theme.color(.init(token: mark.kind)), range: mark.range)
        }
        for token in tokens where NSMaxRange(token.range) <= storage.length {
            storage.addAttribute(.foregroundColor, value: theme.color(.init(token: token.kind)), range: token.range)
        }
        if IDEEditorTheme.isMarkdown(buffer.file.path) || hasInlineMarks || hadInlineFonts || hadOccurrences {
            storage.addAttribute(.font, value: baseFont, range: NSRange(location: 0, length: storage.length))
            storage.removeAttribute(.backgroundColor, range: NSRange(location: 0, length: storage.length))
            if hasInlineMarks {
                for mark in tableSnapshot.marks where NSMaxRange(mark.range) <= storage.length {
                    if let font = theme.markupFont(mark.kind, level: mark.level) {
                        storage.addAttribute(.font, value: font, range: mark.range)
                    }
                    if mark.kind == "link" { storage.addAttribute(.foregroundColor, value: theme.color(.property), range: mark.range) }
                    if mark.kind == "code" { storage.addAttribute(.backgroundColor, value: UIColor.secondarySystemBackground, range: mark.range) }
                    if mark.kind == "diff-add" || mark.kind == "diff-remove" { storage.addAttribute(.backgroundColor, value: (mark.kind == "diff-add" ? UIColor.systemGreen : UIColor.systemRed).withAlphaComponent(0.15), range: mark.range) }
                }
            }
            hadInlineFonts = hasInlineMarks
        }
        hadOccurrences = !(buffer.language?.occurrences.isEmpty ?? true)
        for item in buffer.language?.occurrences ?? [] where NSMaxRange(item.range) <= storage.length {
            storage.addAttribute(.backgroundColor, value: UIColor.systemBlue.withAlphaComponent(item.write ? 0.28 : 0.15), range: item.range)
        }
        paintedAuthorship = exactUTF8(buffer.text, source) ? buffer.currentAuthorship?.ranges ?? [] : []
        let diagnosticMarks = buffer.language?.diagnosticMarks ?? []
        if hadDiagnosticMarks || !diagnosticMarks.isEmpty {
            paintNativeDiagnosticMarks(storage, marks: diagnosticMarks)
            hadDiagnosticMarks = !diagnosticMarks.isEmpty
        }
        fadeNativeAuthorship(storage, ranges: paintedAuthorship)
        storage.endEditing()
        text.typingAttributes[.font] = baseFont
        text.typingAttributes[.foregroundColor] = theme.color(.foreground)
        presentTables()
    }
}
@MainActor private enum EditorCache { static var views: [UUID: MobileEditor] = [:] }
private final class MobileEditorHost: UIView {
    private(set) var content: UIView?
    private var measure: () -> Void
    init(_ content: UIView? = nil, measure: @escaping () -> Void = {}) {
        self.content = content
        self.measure = measure
        super.init(frame: .zero)
    }
    required init?(coder: NSCoder) { fatalError("init(coder:) has not been implemented") }

    func present(_ content: UIView, measure: @escaping () -> Void = {}) {
        if self.content?.superview === self { self.content?.removeFromSuperview() }
        self.content = content
        self.measure = measure
        attach()
    }

    func attach() {
        guard let content, window != nil else { return }
        if content.superview !== self { content.removeFromSuperview(); addSubview(content) }
        content.frame = bounds
    }
    override func didMoveToWindow() { super.didMoveToWindow(); attach() }
    override func layoutSubviews() { super.layoutSubviews(); attach(); Task { @MainActor in measure() } }
}
struct NativeEditor: UIViewRepresentable {
    @WorkspaceEditorPalette private var theme: IDEEditorTheme
    @AppStorage(inlineFormattingLimitKey) private var formattingLimit = 0
    let buffer: DocumentBuffer
    var readOnly: Bool? = nil
    var submitMessage: (() -> Void)? = nil
    func sizeThatFits(_ proposal: ProposedViewSize, uiView: UIView, context: Context) -> CGSize? {
        CGSize(width: proposal.width ?? 600, height: proposal.height ?? 400)
    }
    func makeUIView(context: Context) -> UIView {
        let editor = EditorCache.views[buffer.id] ?? MobileEditor(buffer, theme: theme)
        EditorCache.views[buffer.id] = editor
        editor.text.submitMessage = submitMessage
        return MobileEditorHost(editor.text) { [weak editor] in editor?.measureDebugLines() }
    }
    func updateUIView(_ view: UIView, context: Context) {
        buffer.setInlineFormattingLimit(formattingLimit)
        if let editor = EditorCache.views[buffer.id] {
            editor.text.submitMessage = submitMessage
            if !exactUTF8(editor.text.accessibilityLabel, buffer.file.path) {
                editor.text.accessibilityLabel = buffer.file.path
            }
            if !exactUTF8(editor.text.text, buffer.text) {
                let viewport = editor.text.contentOffset
                let length = buffer.text.utf16.count
                let start = min(buffer.selection.location, length)
                let selection = NSRange(location: start, length: min(buffer.selection.length, length - start))
                editor.text.text = buffer.text
                editor.text.selectedRange = selection
                editor.presentMarkdown()
                editor.text.setContentOffset(viewport, animated: false)
                editor.text.undoManager?.removeAllActions()
            }
            editor.applyTheme(theme)
            editor.refreshAuthorship()
            let editable = !(readOnly ?? buffer.readOnly)
            if editor.text.isEditable != editable {
                let selection = editor.text.selectedRange, viewport = editor.text.contentOffset
                editor.text.isEditable = editable
                if editor.text.selectedRange != selection { editor.text.selectedRange = selection }
                if editor.text.contentOffset != viewport { editor.text.setContentOffset(viewport, animated: false) }
            }
        }
        (view as? MobileEditorHost)?.attach(); view.setNeedsLayout()
        if let pending=buffer.recoveryViewport,let editor=EditorCache.views[buffer.id]{let revision=buffer.sourceEditIdentity,selection=editor.text.selectedRange;Task { @MainActor in
            guard buffer.recoveryViewport != nil,buffer.sourceEditIdentity==revision,editor.text.selectedRange==selection,editor.text.window != nil else{return}
            buffer.recoveryViewport=nil;let range=NSRange(location:min(pending.selection.anchor,pending.selection.head),length:abs(pending.selection.head-pending.selection.anchor));editor.text.selectedRange=range;buffer.selection=range;editor.text.layoutIfNeeded();editor.text.setContentOffset(CGPoint(x:pending.scroll_x,y:pending.scroll_y),animated:false)
        }}
        Task { @MainActor in EditorCache.views[buffer.id]?.measureDebugLines() }
    }
}
#endif

</ui:copy>

## Mount the Rust surface for a workspace document on macOS

The Rust surface retains the text revision used for input and viewport queries.
The workspace buffer retains file identity, permissions and the save guard. A
workspace update first makes edits against the old Rust snapshot inadmissible.
SwiftUI then brings that same mounted surface up to the new revision. A user edit
publishes exact source and selection through the existing document buffer.
Select the bounded editor on first mount for any workspace text of at least
8 MiB. This includes code, logs and extensionless files. Markdown still uses
the smaller threshold because its native inline layout adds work sooner.
Both Apple hosts use the same size policy when their Rust editor is enabled.
Parse and group markup away from the input path. Index and validate every style
range on the worker using the same immutable Rust snapshot. The main actor
supplies one native attribute dictionary per style and rechecks the workspace
revision before installing geometry. Leave selected lines in source form.
Table widgets use the same guarded cell-edit path as the AppKit counterpart.
Standalone equations keep their authored text visible while their WebKit view
loads. Moving a caret into either kind of projection exposes the source again.

On a fresh large-source open, display a bounded, read-only source preview
while the Rust rope is built on a worker. Start the worker as AppKit creates
the host and replace its preview in place when the snapshot is ready. This
keeps the handoff out of SwiftUI's layout and appearance cycle. Use an
already retained snapshot immediately. Only mount a prepared snapshot if
the pane is still open and its draft has the same revision.

On a large Markdown document, prepare the opening rows while the workspace's
full markup scan is pending. Read a bounded source prefix through a physical
blank line. This leaves a table or paragraph crossing the cut in source form.
The opening projection is scoped to the same Rust snapshot and source revision.
A mounted grid waits for full markup before enabling edits. The complete
projection replaces the opening ranges and reuses matching view identities.

Both native hosts bind a room only to an authorized, clean saved preview.
Match the exact document, engine and session before accepting a receipt.
A WebSocket update changes the replica. A later guarded read confirms which
bytes the server has published to disk.

<ui:copy id="simple-apple-rust-room-address">
#if HICKORY_EDITOR_COLLABORATION
@MainActor private struct WorkspaceRustRoomAddress {
    let file: FileNode
    let engine: Engine
    let endpoint: URL

    static func invitation(_ buffer: DocumentBuffer) -> WorkspaceRustRoomAddress? {
        guard ProcessInfo.processInfo.environment["HICKORY_RUST_ROOM"] == "1",
              !buffer.dirty, !buffer.readOnly, !buffer.resourceDeleted, !buffer.isUntitledDraft,
              buffer.savedGuard?.isEmpty == false, buffer.base.utf8.count <= 4 * 1024 * 1024,
              let engine = buffer.receiptEngine, let id = buffer.file.doc_id,
              var address = URLComponents(url: engine.origin, resolvingAgainstBaseURL: false) else { return nil }
        address.scheme = address.scheme == "https" ? "wss" : "ws"
        address.path = "/api/ws"
        address.queryItems = [URLQueryItem(name: "doc", value: "doc:" + id)]
        guard let endpoint = address.url else { return nil }
        return Self(file: buffer.file, engine: engine, endpoint: endpoint)
    }

    func matches(_ buffer: DocumentBuffer) -> Bool {
        !buffer.readOnly && !buffer.resourceDeleted && exactUTF8(buffer.file.path, file.path)
            && buffer.file.doc_id == file.doc_id && buffer.receiptEngine?.origin == engine.origin
            && buffer.receiptEngine?.session === engine.session
    }

    func readPublished(_ source: ExactSourceText, current: () -> Bool) async -> FileText? {
        for attempt in 0..<8 {
            guard current() else { return nil }
            if let observed = try? await engine.file(file), current(), source.matches(observed.content),
               observed.save_guard?.isEmpty == false { return observed }
            if attempt < 7 {
                do { try await Task.sleep(for: .milliseconds(400)) } catch { return nil }
            }
        }
        return nil
    }

    static func publish(_ receipt: FileText, to buffer: DocumentBuffer) {
        buffer.base = receipt.content
        buffer.hash = receipt.hash
        buffer.savedGuard = receipt.save_guard
        buffer.saveGuardReason = nil
        buffer.liveRoomPending = false
        buffer.liveRoomStatus = "Live room · saved"
    }
}
#endif
</ui:copy>

<ui:copy id="simple-mac-rust-workspace-editor">
#if os(macOS) || HICKORY_IOS_RUST_EDITOR
private func usesBoundedRustEditor(path: String, byteCount: Int) -> Bool {
    if byteCount >= 8 * 1024 * 1024 { return true }
    guard byteCount >= 200_000 else { return false }
    return ["md", "markdown"].contains((path as NSString).pathExtension.lowercased())
}
#endif

#if canImport(HickoryRustEditor) && (os(macOS) || (os(iOS) && HICKORY_IOS_RUST_EDITOR))
import HickoryRustEditor

private let openingMarkupLimit = 32_768

private func openingRustMarkup(source: RustEditorSnapshot, path: String) -> InlineSnapshot? {
    let boundary = source.line(at: openingMarkupLimit) ?? source.line(at: openingMarkupLimit - 1)
    guard let boundary, let end = source.line(min(boundary, 128))?.lowerBound,
          end > 0, let leading = source.string(in: 0..<end) else { return nil }
    let rows = leading.components(separatedBy: "\n").dropLast()
    // Front matter may close beyond the budget and change the meaning of its head.
    guard rows.first?.trimmingCharacters(in: CharacterSet(charactersIn: "\u{feff}\r")) != "---",
          let last = rows.lastIndex(where: { $0.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty })
    else { return nil }
    return computeInlineMarkup(rows[...last].joined(separator: "\n") + "\n", path: path)
}
#endif

#if os(macOS) && canImport(HickoryRustEditor)
import HickoryRustEditor

private struct RustEquationBlock: View {
    let equation: InlineEquation
    let raw: String
    var onSize: ((CGSize) -> Void)? = nil
    let reveal: () -> Void
    @State private var ready = false

    var body: some View {
        ZStack {
            NativeMathView(source: equation.body, inline: !equation.displayBlock, onSize: { size in
                ready = true
                onSize?(size)
            })
                .opacity(ready ? 1 : 0).allowsHitTesting(false).accessibilityHidden(!ready)
            if !ready {
                Text(verbatim: raw).font(.system(size: 13, design: .monospaced)).multilineTextAlignment(.center)
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .contentShape(Rectangle())
        .onTapGesture(count: 2, perform: reveal)
        .accessibilityLabel("Equation")
        .accessibilityAction(named: Text("Show equation source"), reveal)
    }
}

private enum RustMarkupStyle: Int, CaseIterable {
    case heading1, heading2, heading3, heading4, heading5, heading6
    case strong, italic, boldItalic, link, code, codeFont, keyword, string, number, comment

    init?(_ mark: InlineMark) {
        switch mark.kind {
        case "heading": self = Self(rawValue: min(6, max(1, mark.level)) - 1)!
        case "strong": self = .strong
        case "strong-em": self = .boldItalic
        case "em", "math": self = .italic
        case "link": self = .link
        case "syntax-keyword": self = .keyword
        case "syntax-number": self = .number
        case "code": self = .code
        case "code-font": self = .codeFont
        case "syntax-string": self = .string
        case "syntax-comment": self = .comment
        default: return nil
        }
    }

    @MainActor func attributes(in theme: IDEEditorTheme) -> [NSAttributedString.Key: Any] {
        switch self {
        case .heading1, .heading2, .heading3, .heading4, .heading5, .heading6: return [.font: theme.headingFont(level: rawValue + 1)]
        case .strong: return [.font: theme.prose(.bold)]
        case .italic: return [.font: theme.prose(.italic)]
        case .boldItalic: return [.font: theme.prose(.boldItalic)]
        case .code: return [.font: IDEEditorTheme.markdownCodeFont, .foregroundColor: theme.color(.string)]
        case .codeFont: return [.font: IDEEditorTheme.markdownCodeFont]
        case .link: return [.foregroundColor: theme.color(.property)]
        case .keyword: return [.foregroundColor: theme.color(.keyword)]
        case .string: return [.foregroundColor: theme.color(.string)]
        case .number: return [.foregroundColor: theme.color(.number)]
        case .comment: return [.foregroundColor: theme.color(.comment)]
        }
    }
}

</ui:copy>

Prepare candidates for a specific source snapshot before involving the UI.
Use the line index to locate table rows and check whether display equations and
diagrams occupy whole rows without hiding neighboring text. Keep their source
ranges so the fallback text is read only when the corresponding view mounts.
Prepare bounded prose groups here too, once per source snapshot. The UI can
reuse them when table measurements or selection change the visible blocks.
Index the authored rows occupied by standalone blocks alongside the markup.
The main actor uses the index to tell whether a selection can change which
blocks are projected without scanning every block or inline equation.

<ui:copy id="simple-mac-rust-markup-projection">
private struct RustMarkupProjection: Sendable {
    struct Block: Sendable {
        enum Content: Sendable {
            case table(InlineTable)
            case equation(InlineEquation, Range<Int>)
            case diagram(InlineDiagram)
        }
        let lines: Range<Int>
        let content: Content
    }

    struct Inline: Sendable {
        let line: Int
        let range: Range<Int>
        let equation: InlineEquation
    }

    let layoutIdentity = UUID()
    let source: RustEditorSnapshot
    let styles: EditorStyleIndex
    let parsedSource: String
    let blocks: [Block]
    let blockLines: IndexSet
    let inline: [Inline]
    let codeLines: IndexSet
    let proseIndex: EditorProseIndex

    static func opening(source: RustEditorSnapshot, path: String) -> Self? {
        guard let markup = openingRustMarkup(source: source, path: path), !Task.isCancelled else { return nil }
        return Self(markup: markup, source: source)
    }

    init?(markup: InlineSnapshot, source: RustEditorSnapshot) {
        let length = source.length
        func checkedRange(_ range: NSRange) -> Range<Int>? {
            guard range.location >= 0, range.location <= length,
                  range.length > 0, range.length <= length - range.location else { return nil }
            return range.location..<NSMaxRange(range)
        }
        func rows(for range: Range<Int>) -> Range<Int> {
            let start = inlineLineAt(range.lowerBound, starts: markup.lineStarts)
            let end = inlineLineAt(range.upperBound - 1, starts: markup.lineStarts)
            return start..<(end + 1)
        }
        func standaloneRows(for range: Range<Int>) -> Range<Int>? {
            let lines = rows(for: range)
            guard let first = source.line(lines.lowerBound), let last = source.line(lines.upperBound - 1),
                  first.lowerBound <= range.lowerBound, last.upperBound >= range.upperBound,
                  source.string(in: first.lowerBound..<range.lowerBound)?.allSatisfy(\.isWhitespace) == true,
                  source.string(in: range.upperBound..<last.upperBound)?.allSatisfy(\.isWhitespace) == true else { return nil }
            return lines
        }

        let spans = markup.marks.compactMap { mark -> EditorStyleIndex.Span? in
            guard let style = RustMarkupStyle(mark), let range = checkedRange(mark.range) else { return nil }
            return EditorStyleIndex.Span(range: range, paletteIndex: style.rawValue)
        }.sorted {
            if $0.range.lowerBound == $1.range.lowerBound { return $0.range.count > $1.range.count }
            return $0.range.lowerBound < $1.range.lowerBound
        }
        guard !Task.isCancelled, let styles = EditorStyleIndex(source: source, spans: spans),
              let proseIndex = EditorProseIndex(source: source, paragraphs: markup.proseParagraphs,
                                               prefixes: markup.prosePrefixes) else { return nil }

        var blocks: [Block] = inlineTables(markup).compactMap { table in
            checkedRange(table.range).map { Block(lines: rows(for: $0), content: .table(table)) }
        }
        var inline: [Inline] = []
        for equation in markup.equations {
            guard !Task.isCancelled else { return nil }
            guard let range = checkedRange(equation.renderedRange) else { continue }
            if equation.displayBlock {
                guard let lines = standaloneRows(for: range) else { continue }
                blocks.append(Block(lines: lines, content: .equation(equation, range)))
            } else if let line = source.line(at: range.lowerBound), let sourceLine = source.line(line),
                      range.upperBound <= sourceLine.upperBound {
                inline.append(Inline(line: line, range: range, equation: equation))
            }
        }
        for diagram in markup.diagrams {
            guard !Task.isCancelled else { return nil }
            if let range = checkedRange(diagram.range), let lines = standaloneRows(for: range) {
                blocks.append(Block(lines: lines, content: .diagram(diagram)))
            }
        }
        self.source = source
        self.styles = styles
        self.parsedSource = markup.source
        self.blocks = blocks.sorted { $0.lines.lowerBound < $1.lines.lowerBound }
        self.blockLines = blocks.reduce(into: IndexSet()) { $0.insert(integersIn: $1.lines) }
        self.inline = inline.sorted { $0.range.lowerBound < $1.range.lowerBound }
        self.codeLines = markup.codeLines
        self.proseIndex = proseIndex
    }
}
</ui:copy>

Read the current selection and reveal switches when the worker finishes.
Discard an obsolete revision before creating AppKit factories. The factories
create native table, equation, diagram or terminal views only when their rows
enter the viewport. Opening tables render native read-only cells from the
parsed prefix. Keep the same mounted grid when the full scan publishes the
exact revision, then start the spreadsheet with the complete source so edits
and document-scoped formulas use the right authority. This avoids flattening
a retained draft merely to draw the first table. Wait for the complete source
scan to mount diagrams so link, size and code-model callbacks can identify
their authored block.
Retain the prepared projection while both the markup index and native editing
revision are current. A height report or source reveal can reuse it without
checking all source bytes or rebuilding the style index. Coalesce these
requests on the main actor after the native editor finishes the current
selection or view callback. An index replacement can change formatting
without changing the authored bytes, and a live room can replace the native
revision while preserving those bytes. Either change retires the old work.
When the selection stays outside standalone block rows, AppKit can update the
caret and inline reveals in the mounted presentation. Reuse that presentation
while its inputs and native generation match. AppKit can discard it when the
caret enters a projected row, so the coordinator must check the generation
before skipping a rebuild. The mounted workspace witness checks prose
navigation, table reveal and table restoration.
Use the accepted projection for width changes that affect diagram heights.
Use the same content width as the mounted view, and reuse its view identity and
the editor's source-space viewport anchor when adjusting the layout.
Reopening a retained draft or adopting a retained authority uses the rope
directly. The native state exposes the same revision so queries about
selection, attachment and composition stay independent of source length.
Completion text, imports and repeated fields use the same Rust transaction.
The source history records the inverse, selection and active field together.
Provider colors share AppKit's palette. Index them off the UI thread, then
check the source revision and provider before repainting the existing view.
Native input commits linked fields after the IME chooses its candidate.
Tab and Shift-Tab traverse fields, and Escape finishes the session. Secondary
selections are kept with the exact source revision and painted in the existing
viewport overlay. Multi-caret completion, typing and parallel fields reuse the
same transaction and restore all selections through undo. Find can replace
several matches in one native undo step. Inserting a reviewed element uses
the same source gate and the selection supplied by the review.
A workspace plan publishes model drafts together before mounting its edits.
The native reflection verifies the old mounted source and committed draft,
then maps the caret and viewport anchor through the admitted replacements.
Refuse this draft-only operation while a live room holds publication authority.

The macOS development build links the Rust editor. A normal launch selects
it for Markdown workbooks starting at 200,000 bytes. Keep the choice with
the buffer to preserve editing history after growth or a rename. Set
`HICKORY_RUST_EDITOR=1` to exercise Rust across workspace files or use
`HICKORY_RUST_EDITOR=0` for the AppKit comparison. A macOS build
with `HICKORY_EDITOR_COLLABORATION=1` can opt in to a live room with
`HICKORY_RUST_ROOM=1`. Mount the saved
preview when Files supplies a clean, guarded document within the room size
limit. If the source arrived before Files, stage that same mounted snapshot
after the workspace grants its guard and the exact source has been reconciled.
The live room owns publication. Save reads the engine's saved source
and clears the pending draft after the returned bytes match the current editor
revision. A tab that closes suspends its connection, and a changed source
address retires the room before another edit or save can use it.
Undo and Redo in a live room replay local Yrs transactions. The room sends
each replay to peers and confirms its saved bytes through the same path used
for typing. Local snippet context is scoped to the source revision.

The first AppKit source surface owns the editable Rust buffer. Later layout
and markup work updates that same surface. A source revision change
synchronizes the existing editor through its guarded update path. When a
committed edit shifts an untouched attachment, AppKit keeps its mounted view
and measured size. The exact parse matches the new position and the rendered
content before updating the same view's source action.

<ui:copy id="simple-mac-rust-workspace-coordinator">
@MainActor final class RustWorkspaceEditor {
    private struct MarkupLayoutInputs: Equatable {
        let projection: UUID
        let revision: UUID
        let selectedBlockRows: Range<Int>?
        let opening: Bool
        let sourceTable: Int?
        let tableSourceVisible: Bool
        let tableHeights: [Int: CGFloat]
        let diagramSizes: [Int: CGSize]
        let blockWidth: CGFloat
    }

    private static let mode = ProcessInfo.processInfo.environment["HICKORY_RUST_EDITOR"]
    static let isEnabled = mode != "0"

    static func shouldMount(path: String, byteCount: Int) -> Bool {
        guard isEnabled else { return false }
        return mode == "1" || usesBoundedRustEditor(path: path, byteCount: byteCount)
    }

    static let retainedDraftThreshold = 8 * 1024 * 1024
    private var theme = IDEEditorTheme()
    private weak var buffer: DocumentBuffer?
    private let identity = UUID()
    private let sourceDraftHistory = SourceDraftHistory()
    private let sourcePairs = AppleSourcePairs()
    private var revision: UUID
    private var multiSelectionRevision: UUID?
    private(set) var caretLanguage: MacCaretLanguage?
    private var reflectingWorkspaceDraft = false
    private var source: ExactSourceText
    private var observer: NSObjectProtocol?
    private var viewportSizeObserver: NSObjectProtocol?
    private var diagramLayout: (width: CGFloat, widest: CGFloat)?
    private var measurementPending = false
    private var snapshotPending = false
    private var pendingMarkup: (identity: UUID, snapshot: RustEditorSnapshot, task: Task<Void, Never>)?
    private var preparedMarkup: (identity: UUID, projection: RustMarkupProjection)?
    private var appliedMarkupLayout: (inputs: MarkupLayoutInputs, generation: UInt64)?
    private var markupLayoutPending = false
    private var openingTask: Task<Void, Never>?
    private var semanticTask: Task<Void, Never>?
    private var openingProjection: RustMarkupProjection?
    let surface: RustEditorSurface
    private let wheelRouter: MacDocumentWheelRouter
    var showSnapshot: ((UUID, RustEditorSnapshot) -> Void)?
    #if HICKORY_EDITOR_COLLABORATION
    private var room: RustEditorRoom?
    private var roomAddress: WorkspaceRustRoomAddress?
    private var roomAdmitted = false
    private var roomRetired = false
    private var roomConfirmation: Task<Void, Never>?
    private var roomRead = UUID()
    #endif

    init?(_ buffer: DocumentBuffer, theme: IDEEditorTheme = IDEEditorTheme()) {
        let font = theme.sourceFont(for: buffer.file.path)
        let current = buffer.sourceRevision
        let mounted: RustEditorSurface?
        if let snapshot = current.retainedSnapshot {
            mounted = RustEditorSurface(snapshot: snapshot, font: font, minimumLineHeight: 18)
        } else {
            mounted = RustEditorSurface(text: current.text, font: font, minimumLineHeight: 18)
        }
        guard let surface = mounted else { return nil }
        self.buffer = buffer
        self.surface = surface
        wheelRouter = MacDocumentWheelRouter(scroll: surface.scroll, buffer: buffer)
        revision = buffer.sourceEditIdentity
        source = current
        let editor = surface.editor
        caretLanguage = MacCaretLanguage(buffer: buffer, input: editor, scroll: surface.scroll)
        let opened = editor.document.snapshot()
        if opened.length > Self.retainedDraftThreshold || current.isRetained {
            buffer.retainSavedSource(ExactSourceText(opened))
        }
        editor.wrapsSourceLines = (rustParagraphWrappingEnabled && ["md", "markdown"].contains((buffer.file.path as NSString).pathExtension.lowercased())) || ProcessInfo.processInfo.environment["HICKORY_RUST_WRAP"] == "1"
        editor.documentUndoManager = UndoManager()
        _ = editor.setSelection(buffer.selection, reveal: false)
        editor.permitsEdit = { [weak self] in self?.canEdit == true }
        editor.followSourceLink = { [weak self] selection in
            guard let self, let buffer = self.buffer, self.revision == buffer.sourceEditIdentity,
                  let markup = buffer.currentInlineMarkup,
                  let link = buffer.inlineLink(at: selection, in: markup.source) else { return false }
            return buffer.followInlineLink(link)
        }
        editor.didEdit = { [weak self] snapshot, selection in
            self?.captureEditorChange(snapshot, selection)
        }
        editor.didSelect = { [weak self] selection in
            guard let self, let buffer = self.buffer, self.revision == buffer.sourceEditIdentity else { return }
            buffer.snippets.selectionChanged(selection)
            if !buffer.applyingMulti, let primary = buffer.multiRanges.first, primary != selection {
                buffer.clearMulti()
            }
            buffer.selection = selection
            if self.preparedMarkup != nil || self.openingProjection != nil {
                self.scheduleMarkupLayout()
            }
        }
        editor.didRevealProjectedSource = { [weak self] in self?.refreshMarkup() }
        buffer.sourceEditorState = { [weak self] in
            guard let self else { return nil }
            return NativeSourceEditorState(identity: self.identity, sourceRevision: self.source, selection: self.surface.editor.sourceSelection,
                composing: self.surface.editor.isComposingText, editable: self.canEdit,
                attached: self.surface.editor.window != nil,
                selections: self.buffer.map { buffer in
                    self.multiSelectionRevision == buffer.sourceEditIdentity ? max(1, buffer.multiRanges.count) : 1
                } ?? 1)
        }
        buffer.focusSource = { [weak editor] in
            guard let editor else { return }
            editor.window?.makeFirstResponder(editor)
        }
        buffer.selectSourceRange = { [weak self] range, source in
            guard let self, self.revision == self.buffer?.sourceEditIdentity, self.source.matches(source) else { return false }
            guard !self.surface.editor.isComposingText else { return false }
            return self.surface.editor.setSelection(range)
        }
        buffer.selectSourceKeepingPresentation = buffer.selectSourceRange
        buffer.applySourceEdits = { [weak self] edits, source in
            self?.applySourceEdits(edits, from: source) == true
        }
        buffer.selectRetainedSearchRange = { [weak self] range, expected in
            guard let self, self.revision == self.buffer?.sourceEditIdentity, let expected = expected.retainedSnapshot,
                  !self.surface.editor.isComposingText,
                  expected.hasSameText(as: self.surface.editor.document.snapshot()) else { return false }
            return self.surface.editor.setSelection(range)
        }
        buffer.applyRetainedSearchEdits = { [weak self] edits, expected in
            guard let self, let expected = expected.retainedSnapshot else { return false }
            return self.applySourceEdits(edits, in: expected)
        }
        buffer.applyElementDraft = { [weak self] edit, source, selection in
            self?.applySourceEdits([edit], from: source, selection: selection) == true
        }
        buffer.applyLineComment = { [weak self] edit, source, _, selection in
            self?.applySourceEdits([edit], from: source, selection: selection) == true
        }
        buffer.applyLanguageCompletion = { [weak self] range, insert, source, selection in
            guard let self, self.surface.editor.sourceSelection == selection else { return false }
            return self.apply(NativeSourceEdit(range: range, text: insert), from: source, table: false)
        }
        buffer.applyCompletionDraft = { [weak self] draft, selection in
            self?.applyCompletion(draft, from: selection) == true
        }
        buffer.canReflectWorkspaceEdits = { [weak self] edits, source in
            guard let self, let buffer = self.buffer, self.revision == buffer.sourceEditIdentity else { return false }
            return self.workspaceDraftBatch(edits, before: source) != nil
        }
        buffer.reflectWorkspaceEdits = { [weak self] edits, before, after in
            self?.applyWorkspaceDraft(edits, before: before, after: after, modelCommitted: true) == true
        }
        buffer.adoptSourceDraft = { [weak self] before, after, change in
            guard let self, let buffer = self.buffer else { return false }
            let patch = SourcePatch(path: buffer.file.path, before: before, after: after, edits: [change])
            guard let edits = try? checkedWorkspaceEdits(patch) else { return false }
            return self.applyWorkspaceDraft(edits, before: before, after: after, modelCommitted: false)
        }
        editor.handleTypedSourceInput = { [weak self] input in self?.applyPairedSourceInput(input) == true }
        editor.handleSourceInput = { [weak self] range, text, caret in
            self?.handleSourceInput(range, text: text, caret: caret) == true
        }
        editor.handleInputCommand = { [weak self] command in
            guard let self, let buffer = self.buffer, self.canEdit, buffer.snippets.isActive else { return false }
            switch command {
            case #selector(NSResponder.insertTab(_:)): return buffer.snippets.move(1)
            case #selector(NSResponder.insertBacktab(_:)): return buffer.snippets.move(-1)
            case #selector(NSResponder.cancelOperation(_:)): return buffer.snippets.finish()
            default: return false
            }
        }
        buffer.snippets.commit = { [weak self] input, before in
            guard let self, let buffer = self.buffer,
                  let plan = snippetChangePlan(path: buffer.file.path, before: before.source, input: input) else { return false }
            let selection = NSRange(location: input.selection.from, length: input.selection.to - input.selection.from)
            return self.commitSourceDraft(plan, before: before.source, selection: selection, context: self.historyContext(input.session))
        }
        buffer.snippets.commitParallel = { [weak self] change, before in
            guard let self, let buffer = self.buffer else { return false }
            let next = change.state
            let plan = self.selectionPlan(path: buffer.file.path, before: before, after: next.source, edits: change.edits,
                                          title: "Edit template fields")
            let context = SourceSnippetHistoryContext(fields: [], active: 0, current: 0, parallel: next)
            return self.commitSourceDraft(plan, before: before, selection: next.selections[next.primaryIndex], context: context)
        }
        buffer.renderMultiSelection = { [weak self] in
            guard let self, let buffer = self.buffer else { return }
            self.multiSelectionRevision = buffer.multiRanges.count > 1 && self.source.matches(buffer.multiSource)
                ? buffer.sourceEditIdentity : nil
            self.scheduleMeasurement()
        }
        buffer.applyTableEdit = { [weak self] edit, source in self?.apply(edit, from: source, table: true) == true }
        buffer.renderMarkup = { [weak self] in self?.refreshMarkup() }
        buffer.renderLanguage = { [weak self] tokens, source in self?.renderLanguage(tokens, for: source) }
        buffer.renderOccurrences = { [weak self] marks in
            guard let self, self.revision == self.buffer?.sourceEditIdentity || marks.isEmpty else { return }
            let snapshot = self.surface.editor.document.snapshot()
            self.surface.editor.presentOccurrences(marks.map { ($0.range, $0.write) }, in: snapshot)
        }
        buffer.renderDiagnosticMarks = { [weak self] marks in
            guard let self, self.revision == self.buffer?.sourceEditIdentity || marks.isEmpty else { return }
            self.surface.editor.presentDiagnosticMarks(marks.map { ($0.range, $0.severity) }, in: self.surface.editor.document.snapshot())
        }
        buffer.renderDiagnosticMarks?(buffer.language?.diagnosticMarks ?? [])
        refreshCachedLanguage()
        buffer.canUndoSource = { [weak self] in self?.history(redo: false, perform: false) == true }
        buffer.canRedoSource = { [weak self] in self?.history(redo: true, perform: false) == true }
        buffer.undoSource = { [weak self] in self?.history(redo: false, perform: true) == true }
        buffer.redoSource = { [weak self] in self?.history(redo: true, perform: true) == true }
        buffer.captureRecoveryViewport = { [weak surface] in surface?.scroll.contentView.bounds.origin ?? .zero }
        buffer.navigate = { [weak self] fraction in
            guard let self, let buffer = self.buffer,
                  self.revision == buffer.sourceEditIdentity,
                  self.surface.editor.window != nil else { return }
            let editor = self.surface.editor
            let count = editor.document.snapshot().lineCount
            if editor.scroll(toLine: Int(Double(count - 1) * min(1, max(0, fraction)))) {
                // Minimap navigation has final viewport geometry on return.
                // Publish its bounded rows with the jump to avoid a stale gutter.
                self.publishVisibleRows(in: buffer)
            }
        }
        buffer.revealDebugLine = { [weak editor] in editor?.scroll(toLine: $0) == true }
        let clip = surface.scroll.contentView
        clip.postsBoundsChangedNotifications = true
        observer = NotificationCenter.default.addObserver(forName: NSView.boundsDidChangeNotification, object: clip, queue: .main) { [weak self] _ in
            MainActor.assumeIsolated { self?.scheduleMeasurement() }
        }
        viewportSizeObserver = NotificationCenter.default.addObserver(forName: NSView.frameDidChangeNotification, object: clip, queue: .main) { [weak self] _ in
            MainActor.assumeIsolated { self?.scheduleMeasurement() }
        }
        #if HICKORY_EDITOR_COLLABORATION
        beginRoomWhenEligible()
        #endif
    }

    private func captureEditorChange(_ snapshot: RustEditorSnapshot, _ selection: NSRange) {
        guard let buffer else { return }
        observeRetainedApplePairs(sourcePairs, snapshot: snapshot)
        let draft: ExactSourceText
        if snapshot.length > Self.retainedDraftThreshold || source.isRetained {
            draft = ExactSourceText(snapshot)
        } else {
            guard let text = snapshot.string(in: 0..<snapshot.length) else { return }
            draft = ExactSourceText(text)
        }
        semanticTask?.cancel()
        source = draft
        #if HICKORY_EDITOR_COLLABORATION
        if room != nil { buffer.liveRoomPending = true }
        #endif
        buffer.publishNativeSource(draft)
        revision = buffer.sourceEditIdentity
        retireFullMarkup()
        retireOpeningMarkup()
        buffer.clearMulti()
        buffer.selection = selection
        scheduleMeasurement(sourceChanged: true)
        startOpeningMarkup()
        #if HICKORY_EDITOR_COLLABORATION
        if room != nil { queueRoomConfirmation() }
        #endif
    }

    #if HICKORY_EDITOR_COLLABORATION
    func beginRoomWhenEligible() {
        guard room == nil, let buffer, let address = WorkspaceRustRoomAddress.invitation(buffer) else { return }
        // The startup observation can have received a newer, authorized
        // version while the native view was already reading the first one.
        synchronize()
        let editor = surface.editor
        let expected = editor.document.snapshot()
        guard revision == buffer.sourceEditIdentity, expected.matchesText(buffer.base),
              let room = RustEditorRoom(surface: surface, endpoint: address.endpoint, session: address.engine.session,
                                        adoptingSavedSource: expected) else { return }
        self.room = room
        roomAddress = address
        buffer.liveRoomStatus = "Live room · connecting"
        buffer.confirmLiveSave = { [weak self] engine in
            await self?.confirmRoomSave(using: engine, explicit: true)
        }
        editor.didApplyRemote = { [weak self] snapshot, selection in
            guard let self, self.roomAddressIsCurrent else { return }
            self.captureEditorChange(snapshot, selection)
        }
        room.didChangeState = { [weak self] state in self?.roomChanged(state) }
    }

    private var roomAddressIsCurrent: Bool {
        guard !roomRetired, let buffer else { return false }
        return roomAddress?.matches(buffer) == true
    }

    func checkRoomAddress() {
        if room != nil && !roomAddressIsCurrent { retireRoom() }
    }

    func suspendRoom() { room?.suspend() }
    func resumeRoom() {
        if roomAddressIsCurrent { room?.resume() }
    }

    private func retireRoom() {
        guard let room, !roomRetired else { return }
        roomRetired = true
        roomConfirmation?.cancel()
        buffer?.liveRoomStatus = "Live room · reopen source"
        // Freeze edits and retire the socket before an obsolete reply can
        // affect a resource that was renamed or replaced by the workspace.
        room.suspend()
        surface.editor.refreshEditingAppearance()
        Task { await room.close() }
    }

    private func roomChanged(_ state: RustEditorRoom.State) {
        guard roomAddressIsCurrent, let buffer else { return }
        switch state {
        case .connecting: buffer.liveRoomStatus = "Live room · connecting"
        case .synced:
            if !roomAdmitted {
                roomAdmitted = true
                // The bytes still match. Rebind revision-scoped projections
                // to the admitted replica while leaving selection and scroll in place.
                scheduleMeasurement(sourceChanged: true)
                refreshCachedLanguage()
                refreshMarkup()
            }
            queueRoomConfirmation()
        case .offline: buffer.liveRoomStatus = buffer.dirty ? "Live room · offline draft" : "Live room · offline"
        case .failed, .closed:
            buffer.liveRoomStatus = "Live room · reopen source"
            roomConfirmation?.cancel()
        }
        surface.editor.refreshEditingAppearance()
    }

    private func queueRoomConfirmation() {
        guard roomAddressIsCurrent, let buffer, let engine = roomAddress?.engine else { return }
        roomConfirmation?.cancel()
        if room?.state != .synced {
            if roomAdmitted { buffer.liveRoomStatus = "Live room · offline draft" }
            return
        }
        guard buffer.dirty else { buffer.liveRoomStatus = "Live room · saved"; return }
        buffer.liveRoomStatus = "Live room · saving…"
        roomConfirmation = Task { [weak self] in
            do { try await Task.sleep(for: .milliseconds(900)) } catch { return }
            await self?.confirmRoomSave(using: engine, explicit: false)
        }
    }

    private func confirmRoomSave(using engine: Engine, explicit: Bool) async {
        guard let buffer else { return }
        if explicit { roomConfirmation?.cancel() }
        guard roomAddressIsCurrent, room?.state == .synced, let address = roomAddress,
              address.engine.origin == engine.origin, address.engine.session === engine.session else {
            if explicit { buffer.error = "The live room is unavailable. The draft remains in this editor." }
            return
        }
        let stamp = UUID()
        roomRead = stamp
        let snapshot = source
        let identity = revision
        func current() -> Bool {
            !Task.isCancelled && roomRead == stamp && roomAddressIsCurrent && room?.state == .synced
                && buffer.sourceEditIdentity == identity && revision == identity
        }
        buffer.error = ""
        if let receipt = await address.readPublished(snapshot, current: current), current() {
            WorkspaceRustRoomAddress.publish(receipt, to: buffer)
            return
        }
        guard current() else { return }
        buffer.liveRoomStatus = "Live room · save unconfirmed"
        if explicit { buffer.error = "The engine has not confirmed these live edits on disk. The draft remains in this editor." }
    }
    #endif

    deinit {
        openingTask?.cancel()
        pendingMarkup?.task.cancel()
        semanticTask?.cancel()
        #if HICKORY_EDITOR_COLLABORATION
        roomConfirmation?.cancel()
        #endif
        if let observer { NotificationCenter.default.removeObserver(observer) }
        if let viewportSizeObserver { NotificationCenter.default.removeObserver(viewportSizeObserver) }
    }

    private var canEdit: Bool {
        guard let buffer else { return false }
        #if HICKORY_EDITOR_COLLABORATION
        if let room, !roomAddressIsCurrent || !roomAdmitted || room.state == .failed || room.state == .closed { return false }
        #endif
        return (surface.editor.window != nil || reflectingWorkspaceDraft) && !buffer.saving && !buffer.readOnly
            && !buffer.resourceDeleted && revision == buffer.sourceEditIdentity
    }

    var isAttached: Bool { surface.editor.window != nil }

    /// The Rust line index uses LF and the editor exposes UTF-16 positions.
    /// Only the mounted revision can answer for the workspace selection.
    func indexedPosition(at offset: Int) -> [String: Int]? {
        guard let buffer, revision == buffer.sourceEditIdentity else { return nil }
        let snapshot = surface.editor.document.snapshot()
        guard let line = snapshot.line(at: offset), let range = snapshot.line(line) else { return nil }
        return ["line": line, "character": offset - range.lowerBound]
    }

    private func history(redo: Bool, perform: Bool) -> Bool {
        let editor = surface.editor
        guard canEdit else { return false }
        return perform ? editor.replayUndo(redo: redo) : editor.canReplayUndo(redo: redo)
    }

    func synchronize() {
        guard let buffer, revision != buffer.sourceEditIdentity else { return }
        #if HICKORY_EDITOR_COLLABORATION
        if room != nil { retireRoom(); return }
        #endif
        retireOpeningMarkup()
        retireFullMarkup()
        source = buffer.sourceRevision
        revision = buffer.sourceEditIdentity
        if let snapshot = source.retainedSnapshot {
            surface.editor.synchronize(source: snapshot, selection: buffer.selection)
        } else {
            surface.editor.synchronize(source: source.text, selection: buffer.selection)
        }
        scheduleMeasurement(sourceChanged: true)
        refreshCachedLanguage()
        refreshMarkup()
        startOpeningMarkup()
    }

    func applyTheme(_ value: IDEEditorTheme) {
        guard value != theme || surface.editor.sourceBackgroundColor == nil else { return }
        theme = value
        let oldGeneration = surface.editor.presentationGeneration
        surface.editor.sourceBackgroundColor = theme.color(.background)
        surface.editor.sourceForegroundColor = theme.color(.foreground)
        surface.editor.recolorForeground(IDEEditorTheme.Role.allCases.map(theme.color))
        if let buffer {
            surface.editor.setSourceFont(value.sourceFont(for: buffer.file.path),
                                         palette: RustMarkupStyle.allCases.map { $0.attributes(in: value) })
        }
        if let applied = appliedMarkupLayout, applied.generation == oldGeneration {
            appliedMarkupLayout = (applied.inputs, surface.editor.presentationGeneration)
        }
        scheduleMeasurement()
    }

    private func refreshCachedLanguage() {
        semanticTask?.cancel()
        if let language = buffer?.language { renderLanguage(language.tokens, for: language.tokenSource) }
    }

    private func renderLanguage(_ tokens: [NativeSemanticToken], for text: String) {
        guard let buffer, buffer.sourceRevision.matches(text) else { return }
        semanticTask?.cancel()
        let expected = buffer.sourceEditIdentity
        let provider = buffer.language
        let snapshot = surface.editor.document.snapshot()
        semanticTask = Task { [weak self] in
            let job = Task.detached(priority: .userInitiated) { () -> EditorStyleIndex? in
                var spans: [EditorStyleIndex.Span] = []
                let length = snapshot.length
                for token in tokens {
                    guard !Task.isCancelled else { return nil }
                    let range = token.range
                    guard range.location >= 0, range.location < length, range.length > 0,
                          range.length <= length - range.location,
                          snapshot.line(at: range.location) != nil,
                          snapshot.line(at: NSMaxRange(range)) != nil else { continue }
                    spans.append(EditorStyleIndex.Span(range: range.location..<NSMaxRange(range),
                                                       paletteIndex: IDEEditorTheme.Role(token: token.kind).rawValue))
                }
                spans.sort { $0.range.lowerBound < $1.range.lowerBound }
                return EditorStyleIndex(source: snapshot, spans: spans)
            }
            let prepared = await withTaskCancellationHandler(operation: { await job.value }, onCancel: { job.cancel() })
            guard !Task.isCancelled, let prepared, let self, let buffer = self.buffer,
                  self.revision == expected, buffer.sourceEditIdentity == expected,
                  buffer.language === provider else { return }
            self.surface.editor.presentForeground(prepared, palette: IDEEditorTheme.Role.allCases.map(self.theme.color))
        }
    }

    private func workspaceDraftBatch(_ edits: [NativeSourceEdit], before: String) -> [EditorReplacement]? {
        guard let buffer, !buffer.readOnly, !buffer.saving, !buffer.resourceDeleted else { return nil }
        #if HICKORY_EDITOR_COLLABORATION
        guard room == nil else { return nil }
        #endif
        let editor = surface.editor
        let snapshot = editor.document.snapshot()
        guard editor.isEditable, !editor.isComposingText, source.matches(before),
              validSourceEdits(edits, length: snapshot.length) else { return nil }
        let sorted = edits.sorted { $0.range.location < $1.range.location }
        guard sorted.allSatisfy({
            snapshot.line(at: $0.range.location) != nil && snapshot.line(at: NSMaxRange($0.range)) != nil
        }) else { return nil }
        return sorted.map { EditorReplacement(range: $0.range.location..<NSMaxRange($0.range), text: $0.text) }
    }

    private func applyWorkspaceDraft(_ edits: [NativeSourceEdit], before: String, after: String, modelCommitted: Bool) -> Bool {
        guard let buffer, !reflectingWorkspaceDraft, buffer.sourceRevision.matches(modelCommitted ? after : before),
              modelCommitted || revision == buffer.sourceEditIdentity,
              let batch = workspaceDraftBatch(edits, before: before) else { return false }
        let editor = surface.editor
        var selection = editor.sourceSelection
        for edit in edits.sorted(by: { $0.range.location > $1.range.location }) {
            let replacement = SourceReplacement(from: edit.range.location, to: NSMaxRange(edit.range), text: edit.text)
            selection = replacement.reviewedSelection(selection)
        }
        let previous = revision
        reflectingWorkspaceDraft = true
        revision = buffer.sourceEditIdentity
        defer { reflectingWorkspaceDraft = false }
        guard editor.replaceBatch(batch, in: editor.document.snapshot(), selection: selection, preserveViewport: true) else {
            revision = previous
            return false
        }
        return source.matches(after)
    }

    private func applySourceEdits(_ edits: [NativeSourceEdit], from source: String, selection: NSRange? = nil) -> Bool {
        guard canEdit, !surface.editor.isComposingText, self.source.matches(source) else { return false }
        return applySourceEdits(edits, in: surface.editor.document.snapshot(), selection: selection)
    }

    private func applySourceEdits(_ edits: [NativeSourceEdit], in expected: RustEditorSnapshot, selection: NSRange? = nil) -> Bool {
        let editor = surface.editor
        guard canEdit, !editor.isComposingText else { return false }
        let snapshot = editor.document.snapshot()
        guard expected.hasSameText(as: snapshot) else { return false }
        guard validSourceEdits(edits, length: snapshot.length) else { return false }
        let batch = edits.sorted { $0.range.location < $1.range.location }.map {
            EditorReplacement(range: $0.range.location..<NSMaxRange($0.range), text: $0.text)
        }
        return editor.replaceBatch(batch, in: snapshot, selection: selection)
    }

    private func apply(_ edit: NativeSourceEdit, from source: String, table: Bool) -> Bool {
        let editor = surface.editor
        guard canEdit, !editor.isComposingText, self.source.matches(source) else { return false }
        let snapshot = editor.document.snapshot()
        guard validSourceEdits([edit], length: snapshot.length) else { return false }
        let selection = table ? selectionAfterSourceEdit(editor.sourceSelection, edit: edit) : nil
        return editor.replace(edit.range.location..<NSMaxRange(edit.range), in: snapshot, with: edit.text,
                              selection: selection, preserveViewport: table)
    }

    private func applyCompletion(_ draft: CompletionDraft, from selection: NSRange) -> Bool {
        let editor = surface.editor
        guard let buffer, canEdit, !editor.isComposingText, editor.sourceSelection == selection,
              source.matches(draft.before), exactUTF8(draft.path, buffer.file.path),
              draft.selection.from >= 0, draft.selection.to >= draft.selection.from else { return false }
        let selected = NSRange(location: draft.selection.from, length: draft.selection.to - draft.selection.from)
        if let batch = draft.caretBatch {
            guard source.matches(buffer.multiSource), buffer.multiRanges == batch.before,
                  batch.before.first == selection, batch.after.first == selected, !buffer.snippets.isActive else { return false }
            let context = SourceSnippetHistoryContext(fields: [], active: 0, current: 0, parallel: batch.parallel, ranges: batch.after)
            return commitSourceDraft(draft.plan, before: draft.before, selection: selected, context: context)
        }
        guard buffer.multiRanges.isEmpty, buffer.snippets.parallel == nil else { return false }
        let snippet = draft.continuing ?? beginSnippet(draft.plan.patches.first?.after ?? draft.before, fields: draft.fields)
        if snippet == nil && draft.fields.contains(where: { $0.index > 0 }) { return false }
        return commitSourceDraft(draft.plan, before: draft.before, selection: selected, context: snippet.map(historyContext))
    }

    private func historyContext(_ snippet: SnippetSession) -> SourceSnippetHistoryContext {
        SourceSnippetHistoryContext(fields: snippet.fields, active: snippet.active, current: snippet.current, scopes: snippet.scopes)
    }

    private func applyPairedSourceInput(_ input: String?) -> Bool {
        guard sourcePairs.mayHandle(input), let buffer, canEdit else { return false }
        let editor = surface.editor
        let snapshot = editor.document.snapshot()
        guard let plan = prepareRetainedApplePair(input, buffer: buffer, pairs: sourcePairs,
                                                  snapshot: snapshot, selection: editor.sourceSelection) else { return false }
        guard let edit = plan.edit else { return editor.setSelection(plan.selection) }
        let replacement = EditorReplacement(range: edit.range.location..<NSMaxRange(edit.range), text: edit.text)
        guard editor.replaceBatch([replacement], in: snapshot, selection: plan.selection) else {
            sourcePairs.clear(); return false
        }
        return true
    }

    private func handleSourceInput(_ range: Range<Int>, text: String, caret: Int?) -> Bool {
        guard let buffer, canEdit else { return false }
        let selected = NSRange(location: range.lowerBound, length: range.count)
        if buffer.multiRanges.count > 1, source.matches(buffer.multiSource) {
            let before = buffer.multiSource
            if buffer.snippets.parallel != nil {
                if buffer.snippets.inputParallel(source: before, primaryRange: selected, text: text) { return true }
                _ = buffer.snippets.finish()
            }
            guard let batch = buffer.prepareMultipleReplacement(text, affected: selected) else {
                return !buffer.multiRanges.isEmpty
            }
            let changed = NSMutableString(string: before)
            for edit in batch.edits.reversed() { changed.replaceCharacters(in: edit.range, with: edit.text) }
            let plan = selectionPlan(path: buffer.file.path, before: before, after: changed as String, edits: batch.edits,
                                     title: "Edit selections")
            let context = SourceSnippetHistoryContext(fields: [], active: 0, current: 0, ranges: batch.carets)
            if !commitSourceDraft(plan, before: before, selection: batch.carets[0], context: context) {
                buffer.snippets.reportFailure("The selected ranges changed. Reselect them and try again.")
            }
            return true
        }
        guard let snippet = buffer.snippets.active else { return false }
        return buffer.snippets.input(source: snippet.source, range: selected, text: text, caret: caret) != nil
    }

    private func selectionPlan(path: String, before: String, after: String, edits: [NativeSourceEdit], title: String) -> ChangePlan {
        let replacements = edits.map { SourceReplacement(from: $0.range.location, to: NSMaxRange($0.range), text: $0.text) }
        let patches = exactUTF8(before, after) ? [] : [SourcePatch(path: path, before: before, after: after, edits: replacements)]
        return ChangePlan(title: title, patches: patches)
    }

    private func commitSourceDraft(_ plan: ChangePlan, before: String, selection: NSRange, context: SourceSnippetHistoryContext?) -> Bool {
        guard let buffer, canEdit, !surface.editor.isComposingText, source.matches(before) else { return false }
        let editor = surface.editor
        return sourceDraftHistory.commit(plan, path: buffer.file.path, before: before, selectionBefore: editor.sourceSelection,
            selectionAfter: selection, contextBefore: buffer.snippets.historyContext, contextAfter: context,
            manager: editor.usesReplicaUndo ? nil : editor.undoManager,
            read: { [weak buffer] in buffer?.text ?? "" },
            apply: { [weak self] edits, before, selection in
                guard let self, self.canEdit, self.source.matches(before),
                      !self.surface.editor.isComposingText else { return false }
                let editor = self.surface.editor
                if edits.isEmpty { return editor.setSelection(selection) }
                let snapshot = editor.document.snapshot()
                guard validSourceEdits(edits, length: snapshot.length) else { return false }
                let batch = edits.map { EditorReplacement(range: $0.range.location..<NSMaxRange($0.range), text: $0.text) }
                return editor.applyReviewedReplacements(batch, in: snapshot, selection: selection)
            },
            notice: { [weak buffer] message in buffer?.snippets.reportFailure(message) },
            restoreContext: { [weak buffer] context in buffer?.snippets.restoreHistory(context) },
            contextCost: snippetHistoryCost, discardContext: { [weak buffer] in _ = buffer?.snippets.finish() })
    }

    func startOpeningMarkup() {
        // Rebuild the readable head after each revision. The full projection
        // cancels this work when it has an exact parse to prepare.
        guard let buffer, revision == buffer.sourceEditIdentity, openingTask == nil, openingProjection == nil,
              pendingMarkup == nil, preparedMarkup == nil, !surface.editor.hasPresentation,
              ["md", "markdown"].contains((buffer.file.path as NSString).pathExtension.lowercased()) else { return }
        let snapshot = surface.editor.document.snapshot()
        guard snapshot.length > openingMarkupLimit, buffer.permitsInlineFormatting(length: snapshot.length) else { return }
        let expected = revision, path = buffer.file.path
        openingTask = Task { [weak self] in
            guard !Task.isCancelled else { return }
            let job = Task.detached(priority: .userInitiated) {
                RustMarkupProjection.opening(source: snapshot, path: path)
            }
            let prepared = await withTaskCancellationHandler(operation: { await job.value }, onCancel: { job.cancel() })
            guard !Task.isCancelled, let self, let buffer = self.buffer,
                  self.revision == expected, buffer.sourceEditIdentity == expected, buffer.file.path == path,
                  buffer.permitsInlineFormatting(length: snapshot.length),
                  snapshot.matches(self.surface.editor.document.snapshot()), let prepared else { return }
            self.openingProjection = prepared
            self.installMarkup(prepared, opening: true)
        }
    }

    private func retireOpeningMarkup() {
        openingTask?.cancel()
        openingTask = nil
        openingProjection = nil
    }

    private func retireFullMarkup() {
        pendingMarkup?.task.cancel()
        pendingMarkup = nil
        preparedMarkup = nil
        diagramLayout = nil
    }

    func refreshMarkup() {
        guard let buffer, revision == buffer.sourceEditIdentity else { retireFullMarkup(); return }
        let identity = buffer.inlineMarkupIdentity
        let snapshot = surface.editor.document.snapshot()
        if let preparedMarkup, preparedMarkup.identity == identity, preparedMarkup.projection.source.matches(snapshot) {
            scheduleMarkupLayout()
            return
        }
        if let pendingMarkup, pendingMarkup.identity == identity, pendingMarkup.snapshot.matches(snapshot) { return }
        retireFullMarkup()
        guard let markup = buffer.currentInlineMarkup else {
            if let openingProjection, openingProjection.source.matches(snapshot) {
                installMarkup(openingProjection, opening: true)
            }
            return
        }
        retireOpeningMarkup()
        let expected = revision
        let task = Task { [weak self] in
            let job = Task.detached(priority: .userInitiated) {
                RustMarkupProjection(markup: markup, source: snapshot)
            }
            let prepared = await withTaskCancellationHandler(operation: { await job.value }, onCancel: { job.cancel() })
            guard !Task.isCancelled, let self else { return }
            self.pendingMarkup = nil
            guard let prepared, self.revision == expected, self.buffer?.sourceEditIdentity == expected,
                  self.buffer?.inlineMarkupIdentity == identity,
                  self.buffer?.currentInlineMarkup != nil,
                  snapshot.matches(self.surface.editor.document.snapshot()) else { return }
            self.preparedMarkup = (identity, prepared)
            self.installMarkup(prepared)
        }
        pendingMarkup = (identity, snapshot, task)
    }

    private func scheduleMarkupLayout() {
        guard !markupLayoutPending else { return }
        markupLayoutPending = true
        Task { @MainActor [weak self] in
            guard let self else { return }
            self.markupLayoutPending = false
            guard let buffer = self.buffer, self.revision == buffer.sourceEditIdentity else { return }
            let snapshot = self.surface.editor.document.snapshot()
            if let prepared = self.preparedMarkup, prepared.identity == buffer.inlineMarkupIdentity,
               prepared.projection.source.matches(snapshot) {
                self.installMarkup(prepared.projection)
            } else if let opening = self.openingProjection, opening.source.matches(snapshot) {
                self.installMarkup(opening, opening: true)
            }
        }
    }

    private func installMarkup(_ projection: RustMarkupProjection, opening: Bool = false) {
        guard let buffer else { return }
        let editor = surface.editor
        let snapshot = projection.source
        let selected = editor.sourceSelection
        guard let first = snapshot.line(at: selected.location), let last = snapshot.line(at: NSMaxRange(selected)) else { return }
        let selectionLines = first..<(last + 1)
        let blockWidth = max(1, editor.blockViewportWidth)
        let inputs = MarkupLayoutInputs(
            projection: projection.layoutIdentity, revision: revision,
            selectedBlockRows: projection.blockLines.intersects(integersIn: selectionLines) ? selectionLines : nil,
            opening: opening, sourceTable: buffer.sourceTable, tableSourceVisible: buffer.tableSourceVisible,
            tableHeights: buffer.tableHeights, diagramSizes: buffer.diagramSizes, blockWidth: blockWidth
        )
        if let appliedMarkupLayout, appliedMarkupLayout.inputs == inputs,
           appliedMarkupLayout.generation == editor.presentationGeneration {
            scheduleMeasurement()
            return
        }
        let parsedSource = projection.parsedSource
        var updateMountedViews: [() -> Void] = []
        let expected = inputs.revision
        var widestDiagram: CGFloat = 0
        var blocks: [EditorBlock] = []
        var end = 0
        for candidate in projection.blocks {
            let rows = candidate.lines
            guard rows.lowerBound >= end, !rows.overlaps(selectionLines) else { continue }
            let block: EditorBlock
            switch candidate.content {
            case .table(var table):
                guard !inputs.tableSourceVisible, table.id != inputs.sourceTable else { continue }
                let mounted = editor.mountedBlock(at: rows.lowerBound)
                let host = mounted?.view as? NSHostingView<RustTableProjection>
                table.preferredHeight = inputs.tableHeights[table.id]
                let reveal: () -> Void = { [weak self] in self?.reveal(table.range, id: table.id, revision: expected) }
                let reusable = host.flatMap { current -> String? in
                    let old = current.rootView
                    let before = (old.source as NSString).substring(with: old.table.range)
                    let after = (parsedSource as NSString).substring(with: table.range)
                    return exactUTF8(before, after) ? mounted?.id : nil
                }
                let id = reusable ?? UUID().uuidString
                if reusable != nil, let host {
                    let previous = host.rootView.table.id
                    table.preferredHeight = inputs.tableHeights[previous] ?? table.preferredHeight
                }
                let root = RustTableProjection(table: table, source: parsedSource, buffer: buffer,
                                               previewOnly: opening, reveal: reveal)
                if reusable != nil, let host {
                    updateMountedViews.append {
                        if let height = root.table.preferredHeight, buffer.tableHeights[root.table.id] != height {
                            buffer.tableHeights[root.table.id] = height
                        }
                        host.identifier = NSUserInterfaceItemIdentifier("rust-table:\(root.table.id)")
                        host.rootView = root
                    }
                }
                block = EditorBlock(lines: rows, height: table.height, viewID: id, makeView: {
                    let host = NSHostingView(rootView: root)
                    host.identifier = NSUserInterfaceItemIdentifier("rust-table:\(table.id)")
                    host.sizingOptions = []
                    return host
                })
            case .equation(let equation, let range):
                guard equation.id != inputs.sourceTable else { continue }
                let root = RustEquationBlock(equation: equation, raw: snapshot.string(in: range) ?? equation.body) { [weak self] in
                    self?.reveal(NSRange(location: equation.range.location, length: 0), id: equation.id, revision: expected)
                }
                let mounted = editor.mountedBlock(at: rows.lowerBound)
                let host = mounted?.view as? NSHostingView<RustEquationBlock>
                let reusable = host.map { exactUTF8($0.rootView.equation.body, equation.body) } ?? false
                let id = (reusable ? mounted?.id : nil) ?? UUID().uuidString
                if reusable, let host {
                    updateMountedViews.append {
                        host.identifier = NSUserInterfaceItemIdentifier("rust-equation:\(equation.id)")
                        host.rootView = root
                    }
                }
                block = EditorBlock(lines: rows, height: 84, viewID: id, makeView: {
                    let host = NSHostingView(rootView: root)
                    host.identifier = NSUserInterfaceItemIdentifier("rust-equation:\(equation.id)")
                    host.sizingOptions = []
                    return host
                })
            case .diagram(let diagram):
                guard !opening, !inputs.tableSourceVisible, diagram.id != inputs.sourceTable else { continue }
                let mounted = editor.mountedBlock(at: rows.lowerBound)
                let host = mounted?.view as? NSHostingView<RustDiagramProjection>
                let reusable = host.map {
                    exactUTF8($0.rootView.diagram.body, diagram.body) && $0.rootView.diagram.renderer == diagram.renderer
                } ?? false
                let id = (reusable ? mounted?.id : nil) ?? UUID().uuidString
                let size = (reusable ? host.flatMap { inputs.diagramSizes[$0.rootView.diagram.id] } : nil)
                    ?? inputs.diagramSizes[diagram.id] ?? CGSize(width: 200, height: 80)
                if diagram.renderer != "terminal" { widestDiagram = max(widestDiagram, size.width) }
                let height: CGFloat = diagram.renderer == "terminal" ? 180 : max(24, ceil(size.height * min(1, blockWidth / max(1, size.width))))
                let root = RustDiagramProjection(diagram: diagram, buffer: buffer) { [weak self] in
                    self?.reveal(diagram.range, id: diagram.id, revision: expected)
                }
                if reusable, let host {
                    updateMountedViews.append {
                        if buffer.diagramSizes[diagram.id] != size { buffer.diagramSizes[diagram.id] = size }
                        host.identifier = NSUserInterfaceItemIdentifier("rust-diagram:\(diagram.id)")
                        host.rootView = root
                    }
                }
                block = EditorBlock(lines: rows, height: height, viewID: id, makeView: {
                    let host = NSHostingView(rootView: root)
                    host.identifier = NSUserInterfaceItemIdentifier("rust-diagram:\(diagram.id)")
                    host.sizingOptions = []
                    return host
                })
            }
            blocks.append(block)
            end = rows.upperBound
        }
        let inline = projection.inline.compactMap { item -> EditorInlineView? in
            let equation = item.equation
            guard equation.id != inputs.sourceTable else { return nil }
            let reveal: () -> Void = { [weak self] in
                self?.reveal(NSRange(location: equation.range.location, length: 0), id: equation.id, revision: expected)
            }
            let mounted = editor.mountedInline(line: item.line, range: item.range)
            let host = mounted?.view as? NSHostingView<RustEquationBlock>
            let reusable = host.map { exactUTF8($0.rootView.equation.body, equation.body) } ?? false
            let id = (reusable ? mounted?.id : nil) ?? UUID().uuidString
            if reusable, let host {
                updateMountedViews.append {
                    host.identifier = NSUserInterfaceItemIdentifier("rust-inline-equation:\(equation.id)")
                    host.rootView = RustEquationBlock(equation: equation, raw: "", onSize: host.rootView.onSize, reveal: reveal)
                }
            }
            return EditorInlineView(line: item.line, range: item.range, id: id) { measure in
                let view = NSHostingView(rootView: RustEquationBlock(equation: equation, raw: "", onSize: measure, reveal: reveal))
                view.identifier = NSUserInterfaceItemIdentifier("rust-inline-equation:\(equation.id)")
                view.sizingOptions = []
                return view
            }
        }
        if editor.present(blocks: blocks, styles: projection.styles, palette: RustMarkupStyle.allCases.map { $0.attributes(in: theme) },
                          inlineViews: inline, codeLines: projection.codeLines,
                          proseIndex: projection.proseIndex) {
            appliedMarkupLayout = (inputs, editor.presentationGeneration)
            updateMountedViews.forEach { $0() }
            diagramLayout = widestDiagram > 0 ? (blockWidth, widestDiagram) : nil
            scheduleMeasurement()
        }
    }

    private func reveal(_ range: NSRange, id: Int, revision expected: UUID) {
        guard let buffer, revision == expected, buffer.sourceEditIdentity == expected else { return }
        buffer.sourceTable = id
        _ = surface.editor.setSelection(NSRange(location: range.location, length: 0))
        buffer.focusSource?()
    }

    func scheduleMeasurement(sourceChanged: Bool = false) {
        snapshotPending = snapshotPending || sourceChanged
        guard !measurementPending else { return }
        measurementPending = true
        Task { @MainActor [weak self] in
            guard let self else { return }
            self.measurementPending = false
            guard let buffer = self.buffer, self.revision == buffer.sourceEditIdentity,
                  self.surface.editor.window != nil else { return }
            if let layout = self.diagramLayout {
                let width = max(1, self.surface.editor.blockViewportWidth)
                if width != layout.width && min(width, layout.width) < layout.widest {
                    self.refreshMarkup()
                }
            }
            self.publishVisibleRows(in: buffer)
            if self.snapshotPending {
                self.snapshotPending = false
                self.showSnapshot?(self.revision, self.surface.editor.document.snapshot())
            }
        }
    }

    private func publishVisibleRows(in buffer: DocumentBuffer) {
        let editor = surface.editor
        let snapshot = editor.document.snapshot(), clip = surface.scroll.contentView
        let rows = editor.visibleSourceRows().map { row in
            var result = DebugLine(line: row.line, y: row.y, height: row.height)
            if !editor.isComposingText, let window = editor.window,
               let end = rustInlayLineEnd(row.line, in: snapshot) {
                let screen = editor.firstRect(forCharacterRange: NSRange(location: end, length: 0), actualRange: nil)
                if !screen.isEmpty {
                    let rect = clip.convert(window.convertFromScreen(screen), from: nil)
                    result.trailingX = inlayTrailingX(rect.offsetBy(dx: -clip.bounds.minX, dy: -clip.bounds.minY), row: result)
                }
            }
            return result
        }
        if rows != buffer.visibleDebugLines { buffer.visibleDebugLines = rows }
        var selections: [CGRect] = []
        if buffer.multiRanges.count > 1, !editor.isComposingText, multiSelectionRevision == revision, let window = editor.window {
            let visible = editor.accessibilityVisibleCharacterRange()
            let clip = surface.scroll.contentView
            for range in buffer.multiRanges.dropFirst() where range.location <= NSMaxRange(visible) && NSMaxRange(range) >= visible.location {
                let screen = editor.firstRect(forCharacterRange: range, actualRange: nil)
                guard !screen.isEmpty else { continue }
                let rect = clip.convert(window.convertFromScreen(screen), from: nil)
                guard rect.intersects(clip.bounds) else { continue }
                selections.append(CGRect(x: rect.minX - clip.bounds.minX, y: rect.minY - clip.bounds.minY,
                                         width: max(2, rect.width), height: rect.height))
            }
        }
        if selections != buffer.multiRects { buffer.multiRects = selections }
    }
}

private struct RustDiagramProjection: View {
    let diagram: InlineDiagram
    let buffer: DocumentBuffer
    let reveal: () -> Void

    var body: some View {
        NativeDiagramPreview(diagram: diagram, buffer: buffer, editSource: reveal)
            .contextMenu { Button("Show source", action: reveal) }
    }
}

private struct RustTableProjection: View {
    let table: InlineTable
    let source: String
    let buffer: DocumentBuffer
    let previewOnly: Bool
    let reveal: () -> Void

    var body: some View {
        NativeTableGrid(table: table, source: source, buffer: buffer, previewOnly: previewOnly)
            .contextMenu { Button("Show table source", action: reveal) }
    }
}

private struct RustWorkspaceSource: NSViewRepresentable {
    @WorkspaceEditorPalette private var theme: IDEEditorTheme
    let buffer: DocumentBuffer
    let revision: UUID
    let showSnapshot: (UUID, RustEditorSnapshot) -> Void

    func makeCoordinator() -> Coordinator { Coordinator() }

    func makeNSView(context: Context) -> MacEditorHost {
        let host = MacEditorHost()
        updateNSView(host, context: context)
        return host
    }

    func updateNSView(_ host: MacEditorHost, context: Context) {
        context.coordinator.update(buffer: buffer, revision: revision, host: host, theme: theme, showSnapshot: showSnapshot)
    }

    @MainActor final class Coordinator {
        func update(buffer: DocumentBuffer, revision: UUID, host: MacEditorHost,
                    theme: IDEEditorTheme, showSnapshot: @escaping (UUID, RustEditorSnapshot) -> Void) {
            guard buffer.sourceEditIdentity == revision else { return }
            guard let editor = buffer.rustEditor ?? RustWorkspaceEditor(buffer, theme: theme) else {
                host.present(NSHostingView(rootView: NativeEditor(buffer: buffer)))
                return
            }
            editor.applyTheme(theme)
            editor.showSnapshot = showSnapshot
            if host.content !== editor.surface.scroll {
                buffer.rustEditor = editor
                #if HICKORY_EDITOR_COLLABORATION
                editor.resumeRoom()
                #endif
                editor.refreshMarkup()
                editor.startOpeningMarkup()
                host.present(editor.surface.scroll) { [weak editor] in editor?.scheduleMeasurement(sourceChanged: true) }
            } else {
                editor.synchronize()
                host.attach()
            }
            editor.surface.editor.presentAuthorship(buffer.currentAuthorship?.ranges ?? [], in: editor.surface.editor.document.snapshot())
        }
    }
}
#endif
</ui:copy>

## Show real language results beside the retained editor

AppKit and UIKit keep their own text views above. The language session supplies semantic ranges only for the unchanged source snapshot. The shell reserves a narrow minimap and anchors a server completion popover beside it. Insertion calls back into the cached native view, checking source, selection, read-only state and marked-text composition before its normal edit API. This preserves native undo instead of replacing the entire buffer from SwiftUI.

The dependency preview opens at the provider’s declaration inside the existing language popover. Its scrolling is local to the read-only preview, leaving the authored selection and viewport in place.

The left number gutter consumes the same TextKit line rectangles as the right debugger rail. Only the first visual fragment of each logical line receives a number; wrapped continuations stay blank. TextKit's extra fragment accounts for an empty document and the line after a final newline. Drawing numbers beside the cached native view leaves selection, undo and scrolling in the editor. The gutter reserves at least three digits, expanding only when the document needs more.

Executable rows use a button with the same TextKit rectangle as the displayed
number. The button exposes a line-specific accessibility action and uses the
current parsed source and recorded-message lease again at activation. Prose and
stale rows remain readable while the breakpoint action is unavailable.

The iOS Edit menu holds the multiple-selection commands so the first source row
stays visible. AppKit keeps its editor-contained selection control.

For the iOS Rust build, keep one source editor per open buffer. Send edits
back as retained snapshots so gutter and minimap rendering can use line
lookups instead of reading the full draft. Check the buffer revision on
each edit and adopt an authoritative workspace replacement in the mounted
view. Use the existing source save and history path. A debugger reveal scrolls
to the exact authored line and leaves the user's source selection intact.
The workspace publishes markup independently of text mounting. Convert its
marks into a source-checked style index on a worker. The UIKit surface paints
only the current native window. Each request belongs to the observed markup
and editor revision, so a delayed result cannot color an edited draft.
When the saved preview joins a room, index the admitted snapshot even if
the workspace text is byte-identical to the preview.

Index display equations alongside styles. Mount at most eight complete
blocks from the native window, prioritizing those nearest the viewport.
Share the bundled equation renderer with the
standard editor. When WebKit reports a size, reserve a gap below the authored
paragraph. Keep the source editable during loading and after rendering. Once
mounted, keep the preview through geometry changes within the same window,
including keyboard appearance and reservation of its measured gap.

Table grids share that bounded roster and render below their authored rows.
The existing grid can submit a cell or whole-table replacement. Accept it
only within a mounted table from the current parse and route it through the
Rust document, keeping the source selection and viewport in source coordinates.
Keep the submitting grid in its mapped range until the next parse confirms
the same table. A subsequent write from that same grid can use the exact
Rust revision acknowledged by the previous write. Its authority covers
only the mapped table range. An edit outside the grid keeps its presentation
and suspends its write authority until the full parse confirms the new range.
A change through a preview retires its previously parsed presentation. Unmounting releases its buffer references.

While the full parse is pending, the iOS workspace can mount read-only
tables from the same bounded opening scan used on macOS. A full parse
upgrades a grid in place when its range still matches that draft. An
already-submitting grid keeps its guarded range while waiting for the full
parse instead of accepting an opening preview.

Inline formulas share the same viewport budget. Pass their measured sizes
to TextKit as in-flow slots. Double-tapping a rendered formula reveals the
literal source at the corresponding caret position. Keep its renderer
mounted while its wrapped row stays near the viewport, so moving the caret
away can restore the preview without reloading WebKit.

UIKit indexes standalone previews and inline formulas in source order. Search
standalone candidates in the mounted window to preserve paragraph gaps. Limit
inline candidates to TextKit's visible wrapped rows plus one row of overscan
on either edge. Formulas deep in the same authored row then stay as source
until their wrapped rows approach the viewport. Take the nearest eight across
both lists. An exact parse uses the same index to upgrade an opening preview
by its source range. Publish the combined geometry only while its retained
source revision still matches the editor.

The retained source commits a completion and its imports as one native batch.
The same batch carries the template context for Undo and Redo. For linked
input, wait until the native text view has settled its edit, including marked
text, then use the original source range to prepare the mirror edits before
admitting any of them to Rust. UIKit keeps its input focus and the source
selection moves through the existing snippet controller.

Apply completion and its history through the viewport-preserving native
batch. The popup leaves the reader's visible source in place when the
replacement changes wrapped line heights.

<ui:copy id="simple-ios-rust-workspace-editor">
#if os(iOS) && HICKORY_IOS_RUST_EDITOR && canImport(HickoryRustEditor)
import HickoryRustEditor

private enum MobileRustInlineStyle: Int, CaseIterable {
    case heading1, heading2, heading3, heading4, heading5, heading6
    case strong, emphasis, boldItalic, link, code, codeFont, diffAdd, diffRemove, keyword, string, number, comment

    init?(_ mark: InlineMark) {
        switch mark.kind {
        case "heading": self = Self(rawValue: min(6, max(1, mark.level)) - 1)!
        case "strong": self = .strong
        case "em", "math": self = .emphasis
        case "strong-em": self = .boldItalic
        case "code-font": self = .codeFont
        case "link": self = .link
        case "code": self = .code
        case "diff-add": self = .diffAdd
        case "diff-remove": self = .diffRemove
        case "syntax-keyword": self = .keyword
        case "syntax-string": self = .string
        case "syntax-number": self = .number
        case "syntax-comment": self = .comment
        default: return nil
        }
    }

    func attributes(in theme: IDEEditorTheme) -> [NSAttributedString.Key: Any] {
        switch self {
        case .heading1, .heading2, .heading3, .heading4, .heading5, .heading6:
            return [.font: theme.headingFont(level: rawValue + 1)]
        case .strong: return [.font: theme.prose(.bold)]
        case .emphasis: return [.font: theme.prose(.italic)]
        case .boldItalic: return [.font: theme.prose(.boldItalic)]
        case .link: return [.foregroundColor: theme.color(.property)]
        case .code: return [.font: IDEEditorTheme.markdownCodeFont, .backgroundColor: UIColor.secondarySystemBackground]
        case .codeFont: return [.font: IDEEditorTheme.markdownCodeFont]
        case .diffAdd: return [.backgroundColor: UIColor.systemGreen.withAlphaComponent(0.15)]
        case .diffRemove: return [.backgroundColor: UIColor.systemRed.withAlphaComponent(0.15)]
        case .keyword: return [.foregroundColor: theme.color(.keyword)]
        case .string: return [.foregroundColor: theme.color(.string)]
        case .number: return [.foregroundColor: theme.color(.number)]
        case .comment: return [.foregroundColor: theme.color(.comment)]
        }
    }
}

@MainActor final class MobileRustWorkspaceEditor {
    private let sourcePairs = AppleSourcePairs()
    private var theme = IDEEditorTheme()
    private var inlinePalette: [[NSAttributedString.Key: Any]] { MobileRustInlineStyle.allCases.map { $0.attributes(in: theme) } }
    let surface: RustEditorSurface
    private weak var buffer: DocumentBuffer?
    private let identity = UUID()
    private var revision: UUID
    private var measuredRevision: UUID?
    private var measurementPending = false
    private var requestedMarkup: UUID?
    private var markupTask: Task<Void, Never>?
    enum RichBlock: Sendable {
        case equation(InlineEquation)
        case table(InlineTable)

        var range: NSRange {
            switch self {
            case .equation(let equation): equation.renderedRange
            case .table(let table): table.range
            }
        }

        var key: String {
            switch self {
            case .equation(let equation): equation.displayBlock ? "rust-display-equation:\(equation.id)" : "rust-inline-equation:\(equation.id)"
            case .table(let table): "rust-table:\(table.id)"
            }
        }

        func retaining(_ change: InlinePresentationChange) -> RichBlock? {
            guard let range = change.map(self.range) else { return nil }
            let delta = range.location - self.range.location
            switch self {
            case .equation(var equation):
                equation.range.location += delta
                equation.presentationRange = range
                return .equation(equation)
            case .table(var table):
                table.range = range
                table.rows = table.rows.map { row in
                    row.map { cell in
                        var cell = cell
                        cell.range.location += delta
                        return cell
                    }
                }
                return .table(table)
            }
        }

        var isInline: Bool {
            if case .equation(let equation) = self { return !equation.displayBlock }
            return false
        }
    }
    struct RichBlockIndex: Sendable {
        private let standalone: [RichBlock]
        private let inline: [RichBlock]

        init(_ blocks: [RichBlock]) {
            let sorted = blocks.sorted { $0.range.location < $1.range.location }
            standalone = sorted.filter { !$0.isInline }
            inline = sorted.filter(\.isInline)
        }

        private func lowerBound(_ location: Int, in blocks: [RichBlock], within bounds: Range<Int>) -> Int {
            var lower = bounds.lowerBound, upper = bounds.upperBound
            while lower < upper {
                let middle = lower + (upper - lower) / 2
                if blocks[middle].range.location < location { lower = middle + 1 }
                else { upper = middle }
            }
            return lower
        }

        func retaining(_ change: InlinePresentationChange) -> RichBlockIndex {
            RichBlockIndex((standalone + inline).compactMap { $0.retaining(change) })
        }

        func matching(_ block: RichBlock) -> RichBlock? {
            let blocks = block.isInline ? inline : standalone
            let location = block.range.location
            let first = lowerBound(location, in: blocks, within: blocks.indices)
            return blocks.dropFirst(first).prefix { $0.range.location == location }
                .first { $0.range == block.range && $0.key == block.key }
        }

        func hasInline(in window: Range<Int>) -> Bool {
            let first = lowerBound(window.lowerBound, in: inline, within: inline.indices)
            return first < inline.endIndex && inline[first].range.location < window.upperBound
        }

        func nearest(in window: Range<Int>, inlineWindow: Range<Int>?, to location: Int, limit: Int,
                     accepting: (RichBlock) -> Bool) -> [RichBlock] {
            let blocks = nearest(standalone, in: window, to: location, limit: limit, accepting: accepting)
            guard let inlineWindow else { return blocks }
            let formulas = nearest(inline, in: inlineWindow, to: location, limit: limit, accepting: accepting)
            return Array((blocks + formulas).sorted {
                let a = $0.range.location, b = $1.range.location
                let left = abs(a - location), right = abs(b - location)
                return left == right ? a < b : left < right
            }.prefix(limit))
        }

        private func nearest(_ blocks: [RichBlock], in window: Range<Int>, to location: Int, limit: Int,
                             accepting: (RichBlock) -> Bool) -> [RichBlock] {
            let first = lowerBound(window.lowerBound, in: blocks, within: blocks.indices)
            let end = lowerBound(window.upperBound, in: blocks, within: first..<blocks.endIndex)
            var right = lowerBound(location, in: blocks, within: first..<end)
            var leftBoundary = right, left = right, leftGroupEnd = right
            var visible: [RichBlock] = []
            while visible.count < limit {
                if left == leftGroupEnd, leftBoundary > first {
                    leftGroupEnd = leftBoundary
                    leftBoundary -= 1
                    let groupLocation = blocks[leftBoundary].range.location
                    // Visit equal offsets in their authored order even to the left.
                    while leftBoundary > first, blocks[leftBoundary - 1].range.location == groupLocation {
                        leftBoundary -= 1
                    }
                    left = leftBoundary
                }
                guard left < leftGroupEnd || right < end else { break }
                let block: RichBlock
                if left < leftGroupEnd,
                   right == end || location - blocks[left].range.location <= blocks[right].range.location - location {
                    block = blocks[left]
                    left += 1
                } else {
                    block = blocks[right]
                    right += 1
                }
                if accepting(block) { visible.append(block) }
            }
            return visible
        }
    }
    private var richMarkup: (snapshot: RustEditorSnapshot, identity: UUID?, source: String,
                             blocks: RichBlockIndex, styles: EditorStyleIndex, codeLines: IndexSet)?
    private struct MountedPreview {
        let host: EquationHost
        var block: RichBlock
        let request: UUID
        var height: CGFloat?
        var inlineSize: CGSize?
    }
    private var previews: [String: MountedPreview] = [:]
    private var submittingTable: (key: String, table: InlineTable)?
    private var awaitingTableParse: (key: String, snapshot: RustEditorSnapshot)?
    var showSnapshot: ((UUID, RustEditorSnapshot) -> Void)?
    #if HICKORY_EDITOR_COLLABORATION
    private var room: RustEditorRoom?
    private var roomAddress: WorkspaceRustRoomAddress?
    private var roomAdmitted = false
    private var roomRetired = false
    private var roomConfirmation: Task<Void, Never>?
    private var roomRead = UUID()
    #endif

    static func shouldMount(_ buffer: DocumentBuffer) -> Bool {
        usesBoundedRustEditor(path: buffer.file.path, byteCount: buffer.base.utf8.count)
    }

    init?(_ buffer: DocumentBuffer, theme: IDEEditorTheme = IDEEditorTheme()) {
        let font = theme.sourceFont(for: buffer.file.path)
        let source = buffer.sourceRevision
        let mounted = source.retainedSnapshot.map { RustEditorSurface(snapshot: $0, font: font) }
            ?? RustEditorSurface(text: source.text, font: font)
        guard let mounted else { return nil }
        let paragraph = NSMutableParagraphStyle()
        paragraph.lineSpacing = 2
        mounted.sourceParagraphStyle = paragraph
        self.surface = mounted
        self.buffer = buffer
        revision = buffer.sourceEditIdentity
        buffer.retainSavedSource(ExactSourceText(surface.snapshot))
        _ = surface.showSelection(buffer.selection)
        surface.permitsEdit = { [weak self] in self?.canEdit == true }
        surface.didEdit = { [weak self] in self?.captureEdit($0, selection: $1) }
        surface.didSelect = { [weak self] selection in
            guard let self, let buffer = self.buffer, self.revision == buffer.sourceEditIdentity else { return }
            if !buffer.applyingMulti, let primary = buffer.multiRanges.first, primary != selection { buffer.clearMulti() }
            buffer.selection = selection
        }
        surface.didLayoutViewport = { [weak self] in self?.measure() }
        surface.prepareSourceInput = { [weak buffer] range, text in buffer?.mobileCompletionInput?(text, range) }
        surface.handleTypedSourceInput = { [weak self] input in self?.applyPairedSourceInput(input) == true }
        surface.completionKeyAvailable = { [weak buffer] in buffer?.mobileCompletionKeyAvailable?() == true }
        surface.handleCompletionKey = { [weak buffer] input in buffer?.acceptMobileCompletionKey(input) == true }
        surface.handleCompletionControl = { [weak buffer] input in buffer?.mobileCompletionControl?(input) }
        surface.handleCommittedSourceInput = { [weak self] range, text, selection in
            guard let self, let buffer = self.buffer, self.canEdit, let snippet = buffer.snippets.active else { return false }
            let caret = selection.length == 0 ? selection.location : nil
            return buffer.snippets.input(source: snippet.source, range: range, text: text, caret: caret) != nil
        }
        surface.fieldCommandsAvailable = { [weak buffer] in buffer?.snippets.isActive == true }
        surface.handleFieldCommand = { [weak self] command in
            guard let self, let buffer = self.buffer, self.canEdit else { return false }
            switch command {
            case .next: return buffer.snippets.move(1)
            case .previous: return buffer.snippets.move(-1)
            case .finish: return buffer.snippets.finish()
            }
        }
        buffer.renderOccurrences = { [weak self] marks in
            guard let self, self.revision == self.buffer?.sourceEditIdentity || marks.isEmpty else { return }
            self.surface.presentOccurrences(marks.map { ($0.range, $0.write) }, in: self.surface.snapshot)
        }
        buffer.renderDiagnosticMarks = { [weak self] marks in
            guard let self, self.revision == self.buffer?.sourceEditIdentity || marks.isEmpty else { return }
            self.surface.presentDiagnosticMarks(marks.map { ($0.range, $0.severity) }, in: self.surface.snapshot)
        }
        buffer.renderDiagnosticMarks?(buffer.language?.diagnosticMarks ?? [])
        buffer.renderMarkup = { [weak self] in self?.refreshInlineStyles(); self?.measure() }
        buffer.applyTableEdit = { [weak self] edit, source in self?.applyTableEdit(edit, source: source) == true }
        buffer.navigate = { [weak self] in _ = self?.surface.scroll(toDocumentFraction: $0) }
        buffer.mobileCaretFrame = { [weak self] in
            guard let self, self.surface.editor.isFirstResponder else { return nil }
            return self.buffer?.mobileDocumentationFrame?()
        }
        buffer.mobileDocumentationFrame = { [weak self] in
            guard let surface = self?.surface, surface.editor.window != nil, !surface.isComposingText,
                  let position = surface.editor.selectedTextRange?.end else { return nil }
            return surface.editor.convert(surface.editor.caretRect(for: position), to: surface.view)
        }
        buffer.focusSource = { [weak self] in _ = self?.surface.editor.becomeFirstResponder() }
        buffer.releaseSourceFocus = { [weak self] in _ = self?.surface.editor.resignFirstResponder() }
        buffer.revealDebugLine = { [weak self] line in self?.surface.scroll(toLine: line) == true }
        buffer.selectSourceRange = { [weak self] range, expected in
            guard let self, let buffer = self.buffer, self.revision == buffer.sourceEditIdentity,
                  buffer.sourceRevision.matches(expected) else { return false }
            return self.surface.showSelection(range)
        }
        buffer.selectSourceKeepingPresentation = buffer.selectSourceRange
        buffer.selectRetainedSearchRange = { [weak self] range, expected in
            guard let self, self.revision == self.buffer?.sourceEditIdentity, let expected = expected.retainedSnapshot,
                  !self.surface.isComposingText, expected.hasSameText(as: self.surface.snapshot) else { return false }
            return self.surface.showSelection(range)
        }
        buffer.applySourceEdits = { [weak self] edits, expected in
            guard let self, let buffer = self.buffer, buffer.sourceRevision.matches(expected) else { return false }
            return self.applyFindEdits(edits, in: self.surface.snapshot)
        }
        buffer.applyRetainedSearchEdits = { [weak self] edits, expected in
            guard let self, let expected = expected.retainedSnapshot else { return false }
            return self.applyFindEdits(edits, in: expected)
        }
        buffer.renderMultiSelection = { [weak self] in self?.measure() }
        buffer.sourceEditorState = { [weak self] in
            guard let self else { return nil }
            let source = ExactSourceText(self.surface.snapshot)
            let selections = self.buffer.map { buffer in
                buffer.multiRanges.count > 1 && source.matches(buffer.multiSource) ? buffer.multiRanges.count : 1
            } ?? 1
            return NativeSourceEditorState(identity: self.identity, sourceRevision: source,
                selection: self.surface.sourceSelection, composing: self.surface.isComposingText,
                editable: self.canEdit, attached: self.surface.editor.window != nil, selections: selections)
        }
        buffer.applyLineComment = { [weak self] edit, source, before, after in
            guard let self, let buffer = self.buffer, self.surface.sourceSelection == before,
                  let plan = nativeEditorCommandDraft(edit, title: "Toggle Line Comment", path: buffer.file.path, source: source) else { return false }
            return self.commitSourceDraft(plan, before: source, selection: after, session: nil)
        }
        buffer.applyCompletionDraft = { [weak self] draft, initial in
            guard let self, let buffer = self.buffer, self.canEdit, !self.surface.isComposingText,
                  self.surface.sourceSelection == initial, buffer.sourceRevision.matches(draft.before),
                  exactUTF8(draft.path, buffer.file.path), draft.caretBatch == nil,
                  buffer.multiRanges.isEmpty, draft.selection.from >= 0, draft.selection.to >= draft.selection.from else { return false }
            let selected = NSRange(location: draft.selection.from, length: draft.selection.to - draft.selection.from)
            let after = draft.plan.patches.first?.after ?? draft.before
            let snippet = draft.continuing ?? beginSnippet(after, fields: draft.fields)
            if snippet == nil && draft.fields.contains(where: { $0.index > 0 }) { return false }
            return self.commitSourceDraft(draft.plan, before: draft.before, selection: selected, session: snippet,
                                          keepingViewport: true)
        }
        buffer.snippets.commit = { [weak self] input, before in
            guard let self, let buffer = self.buffer,
                  let plan = snippetChangePlan(path: buffer.file.path, before: before.source, input: input) else { return false }
            let selected = NSRange(location: input.selection.from, length: input.selection.to - input.selection.from)
            return self.commitSourceDraft(plan, before: before.source, selection: selected, session: input.session)
        }
        buffer.canUndoSource = { [weak self] in self?.surface.editor.undoManager?.canUndo == true }
        buffer.canRedoSource = { [weak self] in self?.surface.editor.undoManager?.canRedo == true }
        buffer.undoSource = { [weak self] in
            guard let undo = self?.surface.editor.undoManager, undo.canUndo else { return false }
            undo.undo()
            return true
        }
        buffer.redoSource = { [weak self] in
            guard let undo = self?.surface.editor.undoManager, undo.canRedo else { return false }
            undo.redo()
            return true
        }
    }

    private func commitSourceDraft(_ plan: ChangePlan, before: String, selection: NSRange, session: SnippetSession?,
                                   keepingViewport: Bool = false) -> Bool {
        guard let buffer, canEdit, !surface.isComposingText, surface.editor.window != nil,
              buffer.sourceRevision.matches(before), plan.patches.count <= 1 else { return false }
        if let patch = plan.patches.first {
            guard exactUTF8(patch.path, buffer.file.path), exactUTF8(patch.before, before),
                  let edits = try? checkedWorkspaceEdits(patch) else { return false }
            let after = session.map { SourceSnippetHistoryContext(fields: $0.fields, active: $0.active, current: $0.current, scopes: $0.scopes) }
            let replay = SourceDraftHistory.onReplay(before: buffer.snippets.historyContext, after: after,
                cost: snippetHistoryCost, restore: { [weak buffer] in buffer?.snippets.restoreHistory($0) },
                discard: { [weak buffer] in _ = buffer?.snippets.finish() })
            let replacements = edits.map { EditorReplacement(range: $0.range.location..<NSMaxRange($0.range), text: $0.text) }
            guard surface.replaceBatch(replacements, in: surface.snapshot, selection: selection,
                                       keepingViewport: keepingViewport, onReplay: replay) else { return false }
        } else if !surface.showSelection(selection) { return false }
        buffer.snippets.restore(session)
        return true
    }

    private func applyFindEdits(_ edits: [NativeSourceEdit], in expected: RustEditorSnapshot) -> Bool {
        let current = surface.snapshot
        guard canEdit, surface.editor.window != nil, !surface.isComposingText,
              expected.hasSameText(as: current), validSourceEdits(edits, length: current.length) else { return false }
        let replacements = edits.sorted { $0.range.location < $1.range.location }.map {
            EditorReplacement(range: $0.range.location..<NSMaxRange($0.range), text: $0.text)
        }
        return surface.replaceBatch(replacements, in: current)
    }

    private func applyPairedSourceInput(_ input: String?) -> Bool {
        guard sourcePairs.mayHandle(input), let buffer, canEdit else { return false }
        let snapshot = surface.snapshot
        guard let plan = prepareRetainedApplePair(input, buffer: buffer, pairs: sourcePairs,
                                                  snapshot: snapshot, selection: surface.sourceSelection) else { return false }
        guard let edit = plan.edit else { return surface.showSelection(plan.selection) }
        let replacement = EditorReplacement(range: edit.range.location..<NSMaxRange(edit.range), text: edit.text)
        guard surface.replaceBatch([replacement], in: snapshot, selection: plan.selection) else {
            sourcePairs.clear(); return false
        }
        return true
    }

    private func captureEdit(_ snapshot: RustEditorSnapshot, selection: NSRange) {
        guard let buffer, revision == buffer.sourceEditIdentity else { return }
        observeRetainedApplePairs(sourcePairs, snapshot: snapshot)
        if !buffer.applyingMulti { buffer.clearMulti() }
        #if HICKORY_EDITOR_COLLABORATION
        if room != nil { buffer.liveRoomPending = true }
        #endif
        buffer.publishNativeSource(ExactSourceText(snapshot))
        if submittingTable != nil || !retainPresentation(in: snapshot) {
            retireInlineStyles(keeping: submittingTable?.key)
        }
        if let submission = submittingTable, previews[submission.key] != nil {
            previews[submission.key]?.block = .table(submission.table)
            awaitingTableParse = (submission.key, snapshot)
        }
        revision = buffer.sourceEditIdentity
        buffer.selection = selection
        refreshInlineStyles()
        measure()
        #if HICKORY_EDITOR_COLLABORATION
        if room != nil { queueRoomConfirmation() }
        #endif
    }

    func applyTheme(_ value: IDEEditorTheme) {
        guard value != theme || surface.sourceForegroundColor == nil else { return }
        theme = value
        surface.editor.backgroundColor = theme.color(.background)
        surface.view.backgroundColor = theme.color(.background)
        if let buffer { surface.setSourceFont(value.sourceFont(for: buffer.file.path)) }
        surface.sourceForegroundColor = theme.color(.foreground)
        if let markup = richMarkup { _ = surface.presentStyles(markup.styles, palette: inlinePalette) }
    }

    private func retainPresentation(in snapshot: RustEditorSnapshot) -> Bool {
        guard let buffer, buffer.permitsInlineFormatting(length: snapshot.length), let markup = richMarkup,
              markup.snapshot.length == markup.source.utf16.count,
              let source = snapshot.string(in: 0..<snapshot.length) else { return false }
        let change = InlinePresentationChange(from: markup.source as NSString, to: source as NSString)
        guard let styles = markup.styles.retaining(in: snapshot, map: { range in
            change.map(NSRange(location: range.lowerBound, length: range.count))
                .map { $0.location..<NSMaxRange($0) }
        }) else { return false }
        let codeLines = markup.codeLines.reduce(into: IndexSet()) { lines, old in
            guard let bounds = markup.snapshot.line(old),
                  let range = change.map(NSRange(location: bounds.lowerBound, length: bounds.count)),
                  let line = snapshot.line(at: range.location), snapshot.line(line)?.lowerBound == range.location,
                  snapshot.line(line)?.upperBound == NSMaxRange(range) else { return }
            lines.insert(line)
        }
        let blocks = markup.blocks.retaining(change)
        let previous = previews
        previews = [:]
        for (key, var preview) in previous {
            if let current = preview.block.retaining(change) {
                preview.block = current
                preview.host.view.accessibilityIdentifier = current.key
                previews[current.key] = preview
            } else {
                previous[key]?.host.view.removeFromSuperview()
            }
        }
        richMarkup = (snapshot, nil, source, blocks, styles, codeLines)
        markupTask?.cancel()
        requestedMarkup = nil
        _ = surface.presentStyles(styles, palette: inlinePalette)
        surface.presentCodeLines(codeLines, in: snapshot)
        return true
    }

    private func retireInlineStyles(keeping key: String? = nil) {
        markupTask?.cancel()
        requestedMarkup = nil
        richMarkup = nil
        awaitingTableParse = nil
        detachPreviews(keeping: key)
    }

    func detachPreviews(keeping key: String? = nil) {
        for retired in previews.keys.filter({ $0 != key }) {
            previews.removeValue(forKey: retired)?.host.view.removeFromSuperview()
        }
        if key == nil { awaitingTableParse = nil }
        surface.presentRichPreviews(blockHeights: [:], inlineSizes: [:], in: surface.snapshot)
    }

    private func applyTableEdit(_ edit: NativeSourceEdit, source: String) -> Bool {
        let current = surface.snapshot
        guard let buffer, canEdit, !buffer.tableSourceVisible, buffer.sourceRevision.matches(source),
              !surface.isComposingText, validSourceEdits([edit], length: current.length) else { return false }
        let restrictedKey: String?
        if let pending = awaitingTableParse, pending.snapshot.matches(current) {
            restrictedKey = pending.key
        } else if let markup = richMarkup, markup.identity == buffer.inlineMarkupIdentity,
                  markup.snapshot.matches(current) {
            restrictedKey = nil
        } else { return false }
        guard let (key, preview) = previews.first(where: { entry in
            guard restrictedKey == nil || restrictedKey == entry.key,
                  case .table(let table) = entry.value.block,
                  table.id != buffer.sourceTable, entry.value.host.view.window != nil else { return false }
            return edit.range.location >= table.range.location && NSMaxRange(edit.range) <= NSMaxRange(table.range)
        }), case .table(var table) = preview.block else { return false }
        table.range.length += edit.text.utf16.count - edit.range.length
        submittingTable = (key, table)
        defer { submittingTable = nil }
        let selection = selectionAfterSourceEdit(surface.sourceSelection, edit: edit)
        return surface.replaceFromWidget(edit.range.location..<NSMaxRange(edit.range), in: current,
                                         with: edit.text, selection: selection)
    }

    deinit { markupTask?.cancel() }

    private func refreshInlineStyles() {
        guard let buffer, revision == buffer.sourceEditIdentity, requestedMarkup != buffer.inlineMarkupIdentity else { return }
        markupTask?.cancel()
        let identity = buffer.inlineMarkupIdentity, expected = revision
        requestedMarkup = identity
        let snapshot = surface.snapshot, exact = buffer.currentInlineMarkup, path = buffer.file.path
        let canPreview = richMarkup == nil && awaitingTableParse == nil && snapshot.length > openingMarkupLimit
            && buffer.permitsInlineFormatting(length: snapshot.length)
            && ["md", "markdown"].contains((path as NSString).pathExtension.lowercased())
        markupTask = Task { [weak self] in
            guard !Task.isCancelled else { return }
            let worker = Task.detached(priority: .utility) { () -> (EditorStyleIndex, IndexSet, RichBlockIndex, String, Bool)? in
                let previewOnly = exact == nil
                let markup: InlineSnapshot
                if let exact {
                    markup = exact
                } else {
                    guard canPreview, !Task.isCancelled, let opening = openingRustMarkup(source: snapshot, path: path) else { return nil }
                    markup = opening
                }
                let spans = markup.marks.compactMap { mark -> EditorStyleIndex.Span? in
                    guard !Task.isCancelled, mark.range.length > 0,
                          let style = MobileRustInlineStyle(mark) else { return nil }
                    return EditorStyleIndex.Span(range: mark.range.location..<NSMaxRange(mark.range), paletteIndex: style.rawValue)
                }.sorted { $0.range.lowerBound < $1.range.lowerBound }
                guard let styles = EditorStyleIndex(source: snapshot, spans: spans) else { return nil }
                let blocks = RichBlockIndex(markup.equations.map(RichBlock.equation) +
                    inlineTables(markup).map(RichBlock.table))
                return (styles, markup.codeLines, blocks, markup.source, previewOnly)
            }
            let result = await withTaskCancellationHandler(operation: { await worker.value }, onCancel: { worker.cancel() })
            guard !Task.isCancelled, let self, let buffer = self.buffer,
                  let (styles, codeLines, blocks, source, previewOnly) = result, self.revision == expected,
                  buffer.sourceEditIdentity == expected, buffer.inlineMarkupIdentity == identity,
                  exactUTF8(buffer.file.path, path),
                  previewOnly ? buffer.permitsInlineFormatting(length: snapshot.length) : buffer.currentInlineMarkup != nil else { return }
            guard self.surface.presentStyles(styles, palette: self.inlinePalette) else { return }
            self.surface.presentCodeLines(codeLines, in: snapshot)
            if !previewOnly { self.reconcilePreviews(blocks, source: source, snapshot: snapshot) }
            self.richMarkup = (snapshot, previewOnly ? nil : identity, source, blocks, styles, codeLines)
            self.measure()
        }
    }

    private func reconcilePreviews(_ blocks: RichBlockIndex, source: String, snapshot: RustEditorSnapshot) {
        if let markup = richMarkup, markup.identity == nil, markup.snapshot.matches(snapshot), let buffer {
            for key in Array(previews.keys) {
                guard let preview = previews[key],
                      let exact = blocks.matching(preview.block) else {
                    previews.removeValue(forKey: key)?.host.view.removeFromSuperview()
                    continue
                }
                previews[key]?.block = exact
                if case .table(let table) = exact {
                    preview.host.rootView = AnyView(NativeTableGrid(table: table, source: source, buffer: buffer))
                    preview.host.view.setNeedsLayout()
                }
            }
            return
        }
        guard let pending = awaitingTableParse, pending.snapshot.matches(snapshot),
              let buffer, let preview = previews[pending.key],
              let block = blocks.matching(preview.block),
              case .table(let table) = block else { detachPreviews(); return }
        awaitingTableParse = nil
        previews[pending.key]?.block = block
        preview.host.rootView = AnyView(NativeTableGrid(table: table, source: source, buffer: buffer))
    }

    private func layoutMountedPreviews() {
        guard let buffer, !surface.isComposingText else { return }
        let editor = surface.editor
        let snapshot = surface.snapshot
        let window = surface.mountedSourceRange
        let viewportStart = surface.topVisibleSourceOffset ?? window.lowerBound
        var visible: [RichBlock] = []
        if let markup = richMarkup, markup.snapshot.matches(snapshot) {
            let inlineWindow = markup.blocks.hasInline(in: window) ? surface.visibleInlineSourceRange() : nil
            visible = markup.blocks.nearest(in: window, inlineWindow: inlineWindow, to: viewportStart, limit: 8) { block in
                if case .table(let table) = block, buffer.tableSourceVisible || table.id == buffer.sourceTable { return false }
                if case .equation(let equation) = block, equation.id == buffer.sourceTable { return false }
                if block.isInline { return NSMaxRange(block.range) <= window.upperBound }
                return surface.blockPreviewFrame(after: block.range, height: 1) != nil
            }
        } else if let pending = awaitingTableParse, pending.snapshot.matches(snapshot),
                  let preview = previews[pending.key], case .table(let table) = preview.block,
                  !buffer.tableSourceVisible, table.id != buffer.sourceTable,
                  surface.blockPreviewFrame(after: table.range, height: 1) != nil {
            visible = [preview.block]
        }
        let keys = Set(visible.map(\.key))
        for key in previews.keys.filter({ !keys.contains($0) }) {
            previews.removeValue(forKey: key)?.host.view.removeFromSuperview()
        }
        var heights: [NSRange: CGFloat] = [:]
        var inlineSizes: [NSRange: CGSize] = [:]
        let inset = editor.textContainerInset
        let width = max(1, editor.bounds.width - inset.left - inset.right - editor.textContainer.lineFragmentPadding * 2)
        for block in visible {
            let key = block.key
            if previews[key] == nil, let markup = richMarkup {
                previews[key] = makePreview(block, source: markup.source,
                                            buffer: buffer, previewOnly: markup.identity == nil)
            }
            if case .table(let table) = block {
                previews[key]?.height = buffer.tableHeights[table.id] ?? table.height
            }
            if block.isInline, let size = previews[key]?.inlineSize {
                let scale = min(1, width / size.width, 120 / size.height)
                inlineSizes[block.range] = CGSize(width: ceil(size.width * scale), height: ceil(size.height * scale))
            } else if !block.isInline {
                heights[block.range] = previews[key]?.height
            }
        }
        surface.presentRichPreviews(blockHeights: heights, inlineSizes: inlineSizes, in: snapshot)
        for block in visible {
            guard let preview = previews[block.key] else { continue }
            let frame = block.isInline ? surface.inlinePreviewFrame(for: block.range)
                : preview.height.flatMap { surface.blockPreviewFrame(after: block.range, height: $0) }
            guard let frame else { preview.host.view.alpha = 0; continue }
            if preview.host.view.frame != frame { preview.host.view.frame = frame }
            preview.host.view.alpha = 1
        }
    }

    private func makePreview(_ block: RichBlock, source: String,
                             buffer: DocumentBuffer, previewOnly: Bool) -> MountedPreview {
        let key = block.key, request = UUID()
        let content: AnyView
        switch block {
        case .equation(let equation):
            content = AnyView(NativeMathView(source: equation.body, inline: block.isInline, onSize: { [weak self] size in
                guard let self, let key = self.previews.first(where: { $0.value.request == request })?.key,
                      self.richMarkup?.snapshot.matches(self.surface.snapshot) == true else { return }
                if block.isInline {
                    guard self.previews[key]?.inlineSize != size else { return }
                    self.previews[key]?.inlineSize = size
                } else {
                    let height = min(240, ceil(size.height))
                    guard self.previews[key]?.height != height else { return }
                    self.previews[key]?.height = height
                }
                self.measure()
            }).overlay {
                if block.isInline {
                    Rectangle().fill(.clear).contentShape(Rectangle())
                        .onTapGesture(count: 2, coordinateSpace: .local) { [weak self] point in
                            guard let self, let view = self.previews.values.first(where: { $0.request == request })?.host.view else { return }
                            self.revealInlineEquation(fraction: point.x / max(1, view.bounds.width), request: request)
                        }
                        .accessibilityLabel("Equation")
                        .accessibilityAddTraits(.isButton)
                        .accessibilityAction { [weak self] in
                            self?.revealInlineEquation(fraction: 0, request: request)
                        }
                }
            })
        case .table(let table):
            content = AnyView(NativeTableGrid(table: table, source: source, buffer: buffer, previewOnly: previewOnly))
        }
        let host = EquationHost(rootView: content)
        host.view.accessibilityIdentifier = key
        host.view.backgroundColor = .clear
        if case .equation = block, !block.isInline { host.view.isUserInteractionEnabled = false }
        host.view.frame = CGRect(x: -1000, y: -1000, width: 240, height: 80)
        host.view.alpha = 0
        surface.editor.addSubview(host.view)
        return MountedPreview(host: host, block: block, request: request)
    }

    private func revealInlineEquation(fraction: CGFloat, request: UUID) {
        guard let buffer, let markup = richMarkup, markup.identity == buffer.inlineMarkupIdentity,
              markup.snapshot.matches(surface.snapshot),
              let preview = previews.values.first(where: { $0.request == request }),
              case .equation(let equation) = preview.block else { return }
        let offset = equationSourceCaret(equation, fraction: fraction)
        guard surface.showSelection(NSRange(location: offset, length: 0)) else { return }
        _ = surface.editor.becomeFirstResponder()
        measure()
    }

    private var canEdit: Bool {
        guard let buffer else { return false }
        #if HICKORY_EDITOR_COLLABORATION
        if let room, !roomAddressIsCurrent || !roomAdmitted || room.state == .failed || room.state == .closed { return false }
        #endif
        return revision == buffer.sourceEditIdentity && !buffer.readOnly && !buffer.saving && !buffer.resourceDeleted
    }

    func update() {
        guard let buffer else { return }
        #if HICKORY_EDITOR_COLLABORATION
        checkRoomAddress()
        if room != nil && revision != buffer.sourceEditIdentity {
            retireRoom()
            return
        }
        #endif
        if revision != buffer.sourceEditIdentity {
            let source = buffer.sourceRevision
            let adopted: Bool
            if let snapshot = source.retainedSnapshot {
                adopted = surface.synchronize(source: snapshot, selection: buffer.selection)
            } else {
                adopted = surface.synchronize(source: source.text, selection: buffer.selection)
            }
            if adopted {
                retireInlineStyles()
                revision = buffer.sourceEditIdentity
            }
        }
        surface.editor.isEditable = canEdit
        surface.editor.accessibilityLabel = buffer.file.path
        refreshInlineStyles()
        measure()
    }

    func attach() {
        measuredRevision = nil
        #if HICKORY_EDITOR_COLLABORATION
        if roomAddressIsCurrent { room?.resume() }
        #endif
    }

    func measure() {
        guard !measurementPending else { return }
        measurementPending = true
        Task { @MainActor [weak self] in
            guard let self else { return }
            self.measurementPending = false
            guard let buffer = self.buffer, self.revision == buffer.sourceEditIdentity,
                  self.surface.editor.window != nil else { return }
            #if HICKORY_EDITOR_COLLABORATION
            self.beginRoomWhenEligible()
            #endif
            self.layoutMountedPreviews()
            let editor = self.surface.editor, mounted = self.surface.mountedSourceRange
            let rows = self.surface.visibleSourceRows().map { row in
                var result = DebugLine(line: row.line, y: row.y, height: row.height)
                if let end = rustInlayLineEnd(row.line, in: self.surface.snapshot),
                   end >= mounted.lowerBound, end <= mounted.upperBound,
                   let position = editor.position(from: editor.beginningOfDocument, offset: end - mounted.lowerBound) {
                    let rect = editor.caretRect(for: position)
                    result.trailingX = inlayTrailingX(rect.offsetBy(dx: -editor.contentOffset.x, dy: -editor.contentOffset.y), row: result)
                }
                return result
            }
            if buffer.visibleDebugLines != rows { buffer.visibleDebugLines = rows }
            let selections = self.visibleMultiSelection(in: buffer)
            if buffer.multiRects != selections { buffer.multiRects = selections }
            if self.measuredRevision != self.revision {
                self.measuredRevision = self.revision
                self.showSnapshot?(self.revision, self.surface.snapshot)
            }
        }
    }

    private func visibleMultiSelection(in buffer: DocumentBuffer) -> [CGRect] {
        guard buffer.multiRanges.count > 1, !surface.isComposingText,
              buffer.sourceRevision.matches(buffer.multiSource) else { return [] }
        let editor = surface.editor, mounted = surface.mountedSourceRange
        return buffer.multiRanges.dropFirst().flatMap { range -> [CGRect] in
            let from = max(range.location, mounted.lowerBound), to = min(NSMaxRange(range), mounted.upperBound)
            guard from <= to, from < mounted.upperBound,
                  let start = editor.position(from: editor.beginningOfDocument, offset: from - mounted.lowerBound),
                  let end = editor.position(from: start, offset: to - from),
                  let target = editor.textRange(from: start, to: end) else { return [] }
            let rects = range.length == 0 ? [editor.caretRect(for: start)] : editor.selectionRects(for: target).map(\.rect)
            return rects.filter { $0.intersects(editor.bounds) }
                .map { $0.offsetBy(dx: -editor.contentOffset.x, dy: -editor.contentOffset.y) }
        }
    }
}
</ui:copy>

On the iOS workspace path, an admitted room keeps editing locally during a
disconnect. The Save command confirms server bytes through the same guarded
read as AppKit. Retire the socket and freeze the editor if the workspace
changes the source address or installs a different revision.

<ui:copy id="simple-ios-rust-workspace-room">
#if HICKORY_EDITOR_COLLABORATION
extension MobileRustWorkspaceEditor {
    func beginRoomWhenEligible() {
        guard room == nil, let buffer, revision == buffer.sourceEditIdentity,
              let address = WorkspaceRustRoomAddress.invitation(buffer),
              surface.editor.window != nil, surface.snapshot.matchesText(buffer.base),
              let room = RustEditorRoom(surface: surface, endpoint: address.endpoint, session: address.engine.session,
                                        adoptingSavedSource: surface.snapshot) else { return }
        self.room = room
        roomAddress = address
        buffer.confirmLiveSave = { [weak self] engine in
            await self?.confirmRoomSave(engine, explicit: true)
        }
        surface.didApplyRemote = { [weak self] snapshot, selection in
            guard let self, self.roomAddressIsCurrent else { return }
            self.captureEdit(snapshot, selection: selection)
        }
        room.didChangeState = { [weak self] in self?.roomChanged($0) }
        roomChanged(room.state)
    }

    private var roomAddressIsCurrent: Bool {
        guard !roomRetired, let buffer else { return false }
        return roomAddress?.matches(buffer) == true
    }

    func checkRoomAddress() {
        if room != nil && !roomAddressIsCurrent { retireRoom() }
    }

    func suspendRoom() { room?.suspend() }

    private func retireRoom() {
        guard let room, !roomRetired else { return }
        roomRetired = true
        roomConfirmation?.cancel()
        buffer?.liveRoomStatus = "Live room · reopen source"
        surface.editor.isEditable = false
        room.suspend()
        Task { await room.close() }
    }

    private func roomChanged(_ state: RustEditorRoom.State) {
        guard roomAddressIsCurrent, let buffer else { return }
        switch state {
        case .connecting: buffer.liveRoomStatus = "Live room · connecting"
        case .synced:
            if !roomAdmitted {
                retireInlineStyles()
                refreshInlineStyles()
            }
            roomAdmitted = true
            measuredRevision = nil
            measure()
            queueRoomConfirmation()
        case .offline:
            roomConfirmation?.cancel()
            buffer.liveRoomStatus = buffer.dirty ? "Live room · offline draft" : "Live room · offline"
        case .failed, .closed:
            roomConfirmation?.cancel()
            buffer.liveRoomStatus = "Live room · reopen source"
        }
        surface.editor.isEditable = canEdit
    }

    private func queueRoomConfirmation() {
        guard roomAddressIsCurrent, let buffer, let address = roomAddress else { return }
        roomConfirmation?.cancel()
        guard room?.state == .synced else {
            if roomAdmitted { buffer.liveRoomStatus = "Live room · offline draft" }
            return
        }
        guard buffer.dirty else { buffer.liveRoomStatus = "Live room · saved"; return }
        buffer.liveRoomStatus = "Live room · saving…"
        roomConfirmation = Task { [weak self] in
            do { try await Task.sleep(for: .milliseconds(900)) } catch { return }
            await self?.confirmRoomSave(address.engine, explicit: false)
        }
    }

    private func confirmRoomSave(_ engine: Engine, explicit: Bool) async {
        guard let buffer else { return }
        if explicit { roomConfirmation?.cancel() }
        guard roomAddressIsCurrent, room?.state == .synced, let address = roomAddress,
              address.engine.origin == engine.origin, address.engine.session === engine.session else {
            if explicit { buffer.error = "The live room is unavailable. The draft remains in this editor." }
            return
        }
        let stamp = UUID()
        roomRead = stamp
        let source = buffer.sourceRevision
        let identity = revision
        func current() -> Bool {
            !Task.isCancelled && roomRead == stamp && roomAddressIsCurrent && room?.state == .synced
                && buffer.sourceEditIdentity == identity && revision == identity
        }
        buffer.error = ""
        if let receipt = await address.readPublished(source, current: current), current() {
            WorkspaceRustRoomAddress.publish(receipt, to: buffer)
        } else if current() {
            buffer.liveRoomStatus = "Live room · save unconfirmed"
            if explicit { buffer.error = "The engine has not confirmed these live edits on disk. The draft remains in this editor." }
        }
    }
}
#endif
</ui:copy>

On iOS, the first host mounts the bounded source editor with the current
draft and its edit permissions. Rich markup and measurement attach to that
editor as they become available. UIKit still needs a source buffer to
present its first native text window. Dismantling detaches rich previews
only if this host still owns the editor.

<ui:copy id="simple-ios-rust-workspace-view">
private struct MobileRustWorkspaceSource: UIViewRepresentable {
    @WorkspaceEditorPalette private var theme: IDEEditorTheme
    let buffer: DocumentBuffer
    let revision: UUID
    let showSnapshot: (UUID, RustEditorSnapshot) -> Void

    func makeCoordinator() -> Coordinator { Coordinator() }

    func makeUIView(context: Context) -> MobileEditorHost {
        let host = MobileEditorHost()
        updateUIView(host, context: context)
        return host
    }

    func updateUIView(_ host: MobileEditorHost, context: Context) {
        context.coordinator.update(buffer: buffer, revision: revision, host: host, theme: theme, showSnapshot: showSnapshot)
    }

    static func dismantleUIView(_ host: MobileEditorHost, coordinator: Coordinator) {
        coordinator.dismantle(host)
    }

    func sizeThatFits(_ proposal: ProposedViewSize, uiView: MobileEditorHost, context: Context) -> CGSize? {
        CGSize(width: proposal.width ?? 600, height: proposal.height ?? 400)
    }

    @MainActor final class Coordinator {
        private weak var mounted: MobileRustWorkspaceEditor?
        func update(buffer: DocumentBuffer, revision: UUID, host: MobileEditorHost,
                    theme: IDEEditorTheme, showSnapshot: @escaping (UUID, RustEditorSnapshot) -> Void) {
            guard buffer.sourceEditIdentity == revision else { return }
            guard let editor = buffer.mobileRustEditor ?? MobileRustWorkspaceEditor(buffer, theme: theme) else {
                let fallback = UIHostingConfiguration { NativeEditor(buffer: buffer) }.margins(.all, 0)
                host.present(fallback.makeContentView())
                return
            }
            editor.applyTheme(theme)
            editor.showSnapshot = showSnapshot
            if host.content !== editor.surface.view {
                mounted = editor
                buffer.mobileRustEditor = editor
                editor.attach()
                host.present(editor.surface.view) { [weak editor] in editor?.measure() }
            }
            editor.update()
            editor.surface.presentAuthorship(buffer.currentAuthorship?.ranges ?? [], in: editor.surface.snapshot)
        }

        func dismantle(_ host: MobileEditorHost) {
            if let mounted, mounted.surface.view.superview === host { mounted.detachPreviews() }
        }
    }
}
#endif
</ui:copy>

The editor gutter uses the same global-coordinate resize gesture as the split
pane. Its width grows to the left, so its translation scale is negative.
Keep the native editor mounted rather than replacing it as the gutter moves.

Coverage cues borrow the measured rows used by the existing native gutters.
The wash layer blends with the background and does not edit attributed text.
The minimap and line numbers keep their width as evidence changes. Place the
textually labeled inspection button in the existing right rail, including when
the rail needs to move the action into its floating overflow grid.

The mobile popup uses the same source-bound acceptance for touch, Return,
Tab and provider commit punctuation. Return chooses the insert range and
Tab chooses the replace range. While resolution is pending, another input
can retire the offer without losing the held text. Compare the last scalar
of a short committed insertion with the workspace's trigger declarations
so a two-character operator can request completion as one input.

The minimap paints named structural symbols from the active provider's
outline in a narrow band beside the source preview. The read belongs to the
mounted buffer, its source revision and its provider connection. Scrolling
and selection stay on the existing editor surface as the marks arrive.

Inlay labels use the native source row's trailing space. A row that wraps,
is hidden, or has insufficient room keeps its original text and geometry.
The editor settings control whether the mounted surface requests and shows
these labels. The language inspection panel remains available for details.

Native diagnostic underlines use a separate text attribute or draw pass.
They share the source editor with semantic colors, selection and occurrence
backgrounds while retaining the existing scrolling and edit history.

<ui:copy id="simple-apple-language-preview">
struct NativeFindPanel: View {
    @Bindable var buffer: DocumentBuffer
    @State private var result = NativeSearchResult()
    @State private var measured: NativeSearchRequest?
    @State private var notice = ""
    @FocusState private var queryFocused: Bool
    private var request: NativeSearchRequest {
        NativeSearchRequest(source: buffer.searchSourceRevision, query: buffer.findQuery, replacement: buffer.findReplacement,
                            caseSensitive: buffer.findCase, regex: buffer.findRegex, revision: buffer.sourceEditIdentity)
    }
    private var current: Bool { measured == request && result.error.isEmpty }
    private func move(_ backwards: Bool = false) {
        guard current, !result.edits.isEmpty else { return }
        let selection = buffer.selection
        let match = backwards ? (result.edits.last { NSMaxRange($0.range) <= selection.location } ?? result.edits.last!) : (result.edits.first { $0.range.location >= NSMaxRange(selection) } ?? result.edits.first!)
        guard let source = measured?.source else { return }
        let accepted: Bool
        if source.isRetained, let select = buffer.selectRetainedSearchRange { accepted = select(match.range, source) }
        else { accepted = buffer.selectSourceRange?(match.range, source.text) == true }
        if !accepted { notice = "Text changed or input is composing. Finish typing and search again." }
    }
    private func replace(_ all: Bool) {
        guard current, !buffer.readOnly else { return }
        let edits = all ? result.edits : result.edits.filter { $0.range == buffer.selection }
        guard !edits.isEmpty else { move(); return }
        guard let source = measured?.source else { return }
        let accepted: Bool
        if source.isRetained, let apply = buffer.applyRetainedSearchEdits { accepted = apply(edits, source) }
        else { accepted = buffer.applySourceEdits?(edits, source.text) == true }
        if !accepted { notice = "Replacement refused. Finish typing and search the current text again." }
    }
    var body: some View {
        VStack(alignment: .leading, spacing: 5) {
            HStack { Text("Find and replace").font(.caption); Spacer(); Button("×") { buffer.closeFind() }.accessibilityLabel("Close search") }
            TextField("Find", text: $buffer.findQuery).focused($queryFocused).onSubmit { move() }.accessibilityLabel("Find")
            TextField("Replace with", text: $buffer.findReplacement).accessibilityLabel("Replace with").disabled(reason: buffer.readOnly ? "This source is read-only." : nil)
            HStack { Toggle("Match case", isOn: $buffer.findCase); Toggle("Regex", isOn: $buffer.findRegex) }.toggleStyle(.switch)
            HStack { Button("Previous") { move(true) }; Button("Next") { move() }
                Button("Replace") { replace(false) }.disabled(reason: buffer.readOnly ? "This source is read-only." : nil)
                Button("Replace all") { replace(true) }.disabled(reason: buffer.readOnly ? "This source is read-only." : nil)
            }
            HStack {
                Button("Select all matches") {
                    if current, let source = measured?.source, buffer.selectMultiple(result.edits.map(\.range), source: source.text) { buffer.closeFind() }
                    else { notice = "Select between 2 and 256 current matches." }
                }.disabled(reason: !current ? "Refresh the results against the current source." : result.edits.count < 2 ? "There is only one replacement to review." : nil)
                if buffer.multiRanges.count > 1 { Button("Clear selections") { buffer.clearMulti() } }
            }.disabled(reason: !current ? "Refresh the results against the current source." : result.edits.isEmpty ? "There are no matching replacements." : nil)
            Text(!notice.isEmpty ? notice : measured != request ? "Searching…" : !result.error.isEmpty ? result.error : "\(result.edits.count) matches").font(.caption).accessibilityLabel("Search status")
            if buffer.readOnly { Text("Read-only · searching is available").font(.caption) }
        }.padding(8).background(.regularMaterial).overlay(Rectangle().stroke(.secondary.opacity(0.4))).shadow(radius: 4)
            .onAppear { queryFocused = true }
            .onKeyPress(.escape) { buffer.closeFind(); return .handled }
            .task(id: request) {
                let snapshot = request; measured = nil; notice = ""
                try? await Task.sleep(for: .milliseconds(100))
                guard !Task.isCancelled else { return }
                let job = Task.detached(priority: .userInitiated) { nativeSearch(snapshot) }
                let found = await withTaskCancellationHandler(operation: { await job.value }, onCancel: { job.cancel() })
                guard !Task.isCancelled, request == snapshot else { return }
                result = found; measured = snapshot
            }
    }
}

// Source editing stays in TextKit. A double activation on the exposed
// equation returns to its preview only when it hits a glyph of that equation.
@MainActor extension DocumentBuffer {
    func centerEquationSource(_ storage: NSTextStorage, previous: inout NSRange, baseStyle: NSParagraphStyle,
                              equations: [InlineEquation], measured: [Int: CGSize]) {
        if sourceTable != nil && !exactUTF8(inlineMarkup.source, text) { return }
        let full = NSRange(location: 0, length: storage.length)
        let old = NSIntersectionRange(previous, full)
        let equation = inlineMarkup.equations.first { $0.id == sourceTable && $0.displayBlock }
        let range: NSRange
        if let equation, exactUTF8(inlineMarkup.source, text), NSMaxRange(equation.renderedRange) <= storage.length {
            range = (storage.string as NSString).lineRange(for: equation.renderedRange)
        } else if old.length > 0, equations.contains(where: {
            $0.displayBlock && measured[$0.id] == nil &&
                (storage.string as NSString).lineRange(for: $0.renderedRange) == old
        }) {
            range = old
        } else { range = NSRange(location: 0, length: 0) }
        if range != previous && old.length > 0 { storage.addAttribute(.paragraphStyle, value: baseStyle, range: old) }
        previous = range
        guard range.length > 0 else { return }
        let current = storage.attribute(.paragraphStyle, at: range.location, effectiveRange: nil) as? NSParagraphStyle
        if current?.alignment != .center {
            let centered = baseStyle.mutableCopy() as! NSMutableParagraphStyle
            centered.alignment = .center
            storage.addAttribute(.paragraphStyle, value: centered, range: range)
        }
    }

    func inlineLink(at point: CGPoint, layout: NSLayoutManager, container: NSTextContainer) -> InlineLink? {
        guard openDiagramFile != nil, exactUTF8(inlineMarkup.source, text), layout.numberOfGlyphs > 0 else { return nil }
        let glyph = layout.glyphIndex(for: point, in: container)
        guard glyph < layout.numberOfGlyphs,
              layout.boundingRect(forGlyphRange: NSRange(location: glyph, length: 1), in: container).contains(point) else { return nil }
        return inlineMarkup.links.first { NSLocationInRange(layout.characterIndexForGlyph(at: glyph), $0.range) }
    }

    func inlineLink(at selection: NSRange, in source: String) -> InlineLink? {
        guard openDiagramFile != nil, exactUTF8(source, text), exactUTF8(inlineMarkup.source, text) else { return nil }
        return inlineMarkup.links.first {
            NSLocationInRange(selection.location, $0.sourceRange) && NSMaxRange(selection) <= NSMaxRange($0.sourceRange)
        }
    }

    @discardableResult func followInlineLink(at point: CGPoint, layout: NSLayoutManager, container: NSTextContainer) -> Bool {
        guard let link = inlineLink(at: point, layout: layout, container: container) else { return false }
        return followInlineLink(link)
    }

    func followInlineLink(_ link: InlineLink) -> Bool {
        guard let openDiagramFile, exactUTF8(inlineMarkup.source, text) else { return false }
        openDiagramFile(link.href)
        return true
    }

    func exposedEquation(at point: CGPoint, layout: NSLayoutManager, container: NSTextContainer) -> InlineEquation? {
        guard let sourceTable, exactUTF8(inlineMarkup.source, text),
              let equation = inlineMarkup.equations.first(where: { $0.id == sourceTable }),
              layout.numberOfGlyphs > 0 else { return nil }
        let glyph = layout.glyphIndex(for: point, in: container)
        guard glyph < layout.numberOfGlyphs,
              NSLocationInRange(layout.characterIndexForGlyph(at: glyph), equation.renderedRange),
              layout.boundingRect(forGlyphRange: NSRange(location: glyph, length: 1), in: container).contains(point)
        else { return nil }
        return equation
    }

    @discardableResult func restoreEquationPreview(at point: CGPoint, layout: NSLayoutManager, container: NSTextContainer) -> Bool {
        guard let equation = exposedEquation(at: point, layout: layout, container: container) else { return false }
        return toggleEquationSource(equation.id, in: text)
    }

    @discardableResult func toggleEquationSource(_ id: Int, in source: String) -> Bool {
        guard exactUTF8(text, source), exactUTF8(inlineMarkup.source, source),
              inlineMarkup.equations.contains(where: { $0.id == id }) else { return false }
        sourceTable = sourceTable == id ? nil : id
        return true
    }
}

#if os(iOS)
private extension DocumentBuffer {
    // UIKeyInput can bypass the delegate when a key command inserts text.
    // Offer the key directly while the popup still owns this caret.
    func acceptMobileCompletionKey(_ key: String) -> Bool {
        guard mobileCompletionKeyAvailable?() == true else { return false }
        return mobileCompletionInput?(key, selection) == ""
    }
}

// Use the same native presentation for automatic and explicitly requested
// hints. Expose the emphasized parameter as an accessibility value.
private struct MobileParameterHint: UIViewRepresentable {
    let hint: NativeParameterHint

    func makeUIView(context: Context) -> UILabel {
        let label = UILabel()
        label.numberOfLines = 2
        label.textColor = .label
        label.adjustsFontForContentSizeCategory = true
        label.accessibilityIdentifier = "caret-parameter-hint"
        label.isAccessibilityElement = true
        return label
    }

    func updateUIView(_ label: UILabel, context: Context) {
        let size = UIFont.preferredFont(forTextStyle: .caption1).pointSize
        let text = NSMutableAttributedString(string: hint.label, attributes: [
            .font: UIFont.monospacedSystemFont(ofSize: size, weight: .regular)
        ])
        if let active = hint.active {
            text.addAttribute(.font, value: UIFont.monospacedSystemFont(ofSize: size, weight: .bold),
                              range: NSRange(active, in: hint.label))
        }
        label.attributedText = text
        label.accessibilityLabel = hint.label
        label.accessibilityValue = hint.active.map { String(hint.label[$0]) }
    }
}

private struct MobileCaretLanguage: View {
    let buffer: DocumentBuffer
    @State private var previous: Capture?
    @State private var offers: [NativeCompletion] = []
    @State private var selected = 0
    @State private var resolvedDocumentation: (request: DocumentationRequest, text: String)?
    @State private var hint: NativeParameterHint?
    @State private var shown: Context?
    @State private var inputOwner = UUID()
    @State private var heldInput: (id: UUID, item: NativeCompletion, text: String)?
    @State private var symbolRequest: SymbolRequest?
    @State private var symbolDocumentation: String?

    private struct Context: Equatable {
        let revision: UUID
        let selection: UUID
        let request: UUID
        let provider: ObjectIdentifier?
    }
    private struct Capture {
        let context: Context
        let source: ExactSourceText
        let caret: NSRange
    }
    private struct DocumentationRequest: Equatable {
        let context: Context
        let row: Int
    }
    private struct SignatureRequest: Equatable {
        let context: Context
        let explicit: UUID
    }
    private struct SymbolRequest: Equatable {
        let ticket = UUID()
        let revision: UUID
        let selection: UUID
        let provider: ObjectIdentifier
        let offset: Int
    }
    private var context: Context {
        Context(revision: buffer.sourceEditIdentity, selection: buffer.selectionIdentity,
                request: buffer.mobileCompletionRequest, provider: buffer.language.map(ObjectIdentifier.init))
    }

    private func currentSymbol(_ request: SymbolRequest) -> Bool {
        symbolRequest == request && buffer.sourceEditIdentity == request.revision &&
            buffer.selectionIdentity == request.selection && buffer.language.map(ObjectIdentifier.init) == request.provider &&
            buffer.sourceEditorState?()?.composing == false && buffer.mobileDocumentationFrame?() != nil
    }

    private var showingDocumentation: Bool { symbolRequest.map(currentSymbol) == true }

    private func showDocumentation() -> Bool {
        guard let language = buffer.language, !buffer.resourceDeleted,
              heldInput == nil, buffer.sourceEditorState?()?.composing == false else { return false }
        guard buffer.mobileDocumentationFrame?() != nil else { return false }
        offers = []
        hint = nil
        symbolDocumentation = "Finding symbol documentation…"
        symbolRequest = SymbolRequest(revision: buffer.sourceEditIdentity, selection: buffer.selectionIdentity,
                                      provider: ObjectIdentifier(language), offset: buffer.selection.location)
        return true
    }

    private func canRestore(_ item: NativeCompletion) -> Bool {
        buffer.sourceEditIdentity == item.sourceIdentity && buffer.selectionIdentity == item.selectionIdentity &&
            !buffer.readOnly && !buffer.saving && !buffer.resourceDeleted &&
            buffer.sourceEditorState?()?.composing != true
    }

    private var activeOffer: NativeCompletion? {
        guard !showingDocumentation, shown == context, offers.indices.contains(selected),
              buffer.selection.length == 0, buffer.multiRanges.count < 2,
              buffer.mobileCaretFrame?() != nil else { return nil }
        let item = offers[selected]
        return canRestore(item) ? item : nil
    }

    private func control(_ input: String) {
        guard activeOffer != nil else { return }
        switch input {
        case UIKeyCommand.inputUpArrow: selected = (selected + offers.count - 1) % offers.count
        case UIKeyCommand.inputDownArrow: selected = (selected + 1) % offers.count
        case UIKeyCommand.inputEscape:
            shown = nil
            offers = []
            hint = nil
        default: break
        }
    }

    // An empty replacement consumes the input while the guarded provider
    // plan resolves. A second insertion at the same caret takes over.
    private func prepareInput(_ text: String, _ range: NSRange) -> String? {
        guard !text.isEmpty, range.length == 0, range == buffer.selection, buffer.multiRanges.count < 2,
              buffer.mobileCaretFrame?() != nil, let language = buffer.language else { return nil }
        if let held = heldInput {
            heldInput = nil
            language.cancelCompletion()
            if canRestore(held.item) { return held.text + text }
        }
        guard let item = activeOffer else { return nil }
        let completionKey = text == "\t" || text == "\n" || text == "\r"
        let commitPunctuation = text.unicodeScalars.count == 1 && text.unicodeScalars.first.map {
            CharacterSet.punctuationCharacters.contains($0) || CharacterSet.symbols.contains($0)
        } == true && (item.original?["commitCharacters"] as? [String])?.contains(text) == true
        guard completionKey || commitPunctuation else { return nil }
        let id = UUID()
        heldInput = (id, item, text)
        offers = []
        Task {
            await Task.yield()
            guard heldInput?.id == id else { return }
            let applied = await language.accept(item, insertAtCaret: text != "\t",
                                                punctuation: completionKey ? nil : text)
            guard heldInput?.id == id else { return }
            heldInput = nil
            if applied, !completionKey, language.completionTriggers.contains(text) || text == "." {
                buffer.mobileCompletionRequest = UUID()
            } else if !applied, canRestore(item) {
                let edit = NativeSourceEdit(range: range, text: text)
                if buffer.snippets.isActive { _ = buffer.snippets.input(source: item.source, range: range, text: text) }
                else { _ = buffer.applySourceEdits?([edit], item.source) }
            }
        }
        return ""
    }

    var body: some View {
        let key = context
        let signatureRequest = SignatureRequest(context: key, explicit: buffer.mobileSignatureRequest)
        let offer = activeOffer
        let highlighted = offer?.id
        let detail = offer?.detail
        let showsDetail = detail?.isEmpty == false && detail != "Language server"
        let documentationRequest = offer.flatMap { item in
            item.documentation == nil && item.canResolveDocumentation
                ? DocumentationRequest(context: key, row: item.id) : nil
        }
        let documentation = offer?.documentation ?? (resolvedDocumentation?.request == documentationRequest
            ? resolvedDocumentation?.text : nil)
        GeometryReader { geometry in
            if let request = symbolRequest, currentSymbol(request), let text = symbolDocumentation,
               let caret = buffer.mobileDocumentationFrame?(), caret.maxY > 0, caret.minY < geometry.size.height {
                let width = min(320, geometry.size.width)
                let height = min(150, max(caret.minY, geometry.size.height - caret.maxY))
                if width > 0, height >= 52 {
                    VStack(alignment: .leading, spacing: 0) {
                        Button("Close Symbol Documentation", systemImage: "xmark") {
                            symbolRequest = nil
                        }.labelStyle(.iconOnly).padding(6)
                        ScrollView { Text(text).font(.callout).frame(maxWidth: .infinity, alignment: .leading).padding(6) }
                    }
                    .frame(width: width, height: height)
                    .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 7))
                    .offset(x: max(0, min(caret.minX, geometry.size.width - width)),
                            y: caret.maxY + height <= geometry.size.height ? caret.maxY : caret.minY - height)
                    .accessibilityElement(children: .contain).accessibilityLabel("Symbol documentation")
                }
            } else if shown == key, (!offers.isEmpty || hint != nil), let caret = buffer.mobileCaretFrame?(),
               caret.maxY > 0, caret.minY < geometry.size.height {
                let width = min(280, geometry.size.width)
                let fixedHeight = CGFloat((hint == nil ? 0 : 40) + (showsDetail ? 32 : 0) +
                                          (documentation?.isEmpty == false ? 56 : 0) + 8)
                let listHeight = min(CGFloat(min(offers.count, 4) * 34), max(0, geometry.size.height - fixedHeight))
                let height = listHeight + fixedHeight
                VStack(alignment: .leading, spacing: 0) {
                    if let hint {
                        MobileParameterHint(hint: hint)
                            .frame(height: 40, alignment: .leading)
                            .allowsHitTesting(false)
                    }
                    ScrollViewReader { list in
                        ScrollView {
                            LazyVStack(alignment: .leading, spacing: 0) {
                                ForEach(offers) { item in
                                    Button {
                                        guard shown == key, context == key, canRestore(item),
                                              buffer.mobileCaretFrame?() != nil else { return }
                                        offers = []
                                        Task { _ = await buffer.language?.accept(item, insertAtCaret: true) }
                                    } label: {
                                        Text(item.displayLabel + " " + item.displayDetail).font(.system(.callout, design: .monospaced))
                                            .foregroundStyle(completionColor(item.kindRole)).lineLimit(2)
                                            .padding(.horizontal, 6)
                                            .frame(maxWidth: .infinity, alignment: .leading)
                                            .frame(height: 34).contentShape(Rectangle())
                                            .background(item.id == highlighted ? Color.accentColor.opacity(0.22) : .clear)
                                    }
                                    .buttonStyle(.plain)
                                    .accessibilityAddTraits(item.id == highlighted ? .isSelected : [])
                                    .id(item.id)
                                }
                            }
                        }
                        .frame(height: listHeight)
                        .onChange(of: highlighted) { _, item in
                            if let item { list.scrollTo(item) }
                        }
                    }
                    if showsDetail, let detail {
                        Text(detail).font(.caption).foregroundStyle(.secondary).lineLimit(2)
                            .padding(.horizontal, 6)
                            .frame(maxWidth: .infinity, alignment: .leading)
                            .frame(height: 32)
                    }
                    if let documentation, !documentation.isEmpty {
                        Text(documentation).font(.caption).lineLimit(3)
                            .padding(.horizontal, 6)
                            .frame(maxWidth: .infinity, alignment: .leading)
                            .frame(height: 56, alignment: .center)
                    }
                }
                .padding(4).frame(width: max(0, width))
                .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 7))
                .offset(x: max(0, min(caret.minX, geometry.size.width - width)),
                        y: caret.maxY + height <= geometry.size.height ? caret.maxY : max(0, caret.minY - height))
                .accessibilityLabel("Language suggestions at caret")
            }
        }
        .onAppear {
            buffer.mobileCompletionInputOwner = inputOwner
            buffer.mobileCompletionKeyAvailable = { activeOffer != nil }
            buffer.mobileCompletionInput = prepareInput
            buffer.mobileCompletionControl = control
            buffer.showCaretCompletions = {
                guard buffer.language != nil, !buffer.readOnly, !buffer.saving,
                      !buffer.resourceDeleted, buffer.sourceEditorState?()?.composing == false else { return false }
                buffer.focusSource?()
                symbolRequest = nil
                buffer.mobileCompletionRequest = UUID()
                return true
            }
            buffer.showCaretSignature = {
                guard buffer.language != nil, buffer.selection.length == 0,
                      buffer.sourceEditorState?()?.composing == false else { return false }
                buffer.focusSource?()
                symbolRequest = nil
                buffer.mobileSignatureRequest = UUID()
                return true
            }
            buffer.showCaretDocumentation = showDocumentation
        }
        .onDisappear {
            if heldInput != nil {
                heldInput = nil
                buffer.language?.cancelCompletion()
            }
            if buffer.mobileCompletionInputOwner == inputOwner {
                buffer.mobileCompletionInputOwner = nil
                buffer.mobileCompletionKeyAvailable = nil
                buffer.mobileCompletionInput = nil
                buffer.mobileCompletionControl = nil
                buffer.showCaretCompletions = nil
                buffer.showCaretSignature = nil
                buffer.showCaretDocumentation = nil
            }
        }
        .task(id: symbolRequest) {
            guard let request = symbolRequest, let language = buffer.language, currentSymbol(request) else { return }
            let text = await language.symbolDocumentation(at: request.offset)
            guard !Task.isCancelled, currentSymbol(request) else { return }
            symbolDocumentation = text ?? "No documentation at this position"
        }
        .task(id: documentationRequest) {
            guard let request = documentationRequest, resolvedDocumentation?.request != request,
                  let offer, let language = buffer.language else { return }
            // Passing over a row while navigating need not resolve that item.
            do { try await Task.sleep(for: .milliseconds(120)) } catch { return }
            guard !Task.isCancelled, context == request.context, activeOffer?.id == request.row,
                  let text = await language.resolveCompletionDocumentation(offer), !Task.isCancelled,
                  context == request.context, activeOffer?.id == request.row else { return }
            resolvedDocumentation = (request, text)
        }
        .task(id: key) {
            let last = previous
            let now = Capture(context: key, source: buffer.sourceRevision, caret: buffer.selection)
            previous = now
            offers = []
            selected = 0
            shown = key
            guard let language = buffer.language, now.caret.length == 0, !buffer.readOnly, !buffer.saving,
                  buffer.mobileCaretFrame?() != nil else { return }
            let explicit = last.map { $0.context.request != key.request } ?? false
            var typed: String?
            if let last, last.context.revision != key.revision, last.caret.length == 0,
               (1...2).contains(now.caret.location - last.caret.location) {
                typed = await Task.detached(priority: .userInitiated) {
                    let before = last.source.text as NSString, after = now.source.text as NSString
                    let length = now.caret.location - last.caret.location
                    guard after.length - before.length == length, now.caret.location <= after.length,
                          last.caret.location <= before.length else { return nil as String? }
                    let range = NSRange(location: last.caret.location, length: length)
                    let inserted = after.substring(with: range)
                    guard exactUTF8(after.replacingCharacters(in: range, with: ""), before as String) else { return nil }
                    return inserted
                }.value
            }
            guard !Task.isCancelled, context == key else { return }
            let trigger = typed?.unicodeScalars.last.map(String.init).flatMap {
                language.completionTriggers.contains($0) || $0 == "." ? $0 : nil
            }
            let identifier = typed?.unicodeScalars.allSatisfy { CharacterSet.alphanumerics.contains($0) || $0 == "_" } == true
            guard explicit || trigger != nil || identifier, !buffer.snippets.isActive else { return }
            let result = await language.complete(atCaret: true, trigger: trigger)
            guard !Task.isCancelled, !showingDocumentation, shown == key, context == key,
                  buffer.mobileCaretFrame?() != nil else { return }
            offers = result ?? []
        }
        .task(id: signatureRequest) {
            hint = nil
            guard let language = buffer.language, buffer.selection.length == 0,
                  buffer.sourceEditorState?()?.composing == false,
                  buffer.mobileCaretFrame?() != nil else { return }
            let result = await language.caretSignature()
            guard !Task.isCancelled, !showingDocumentation, context == key, buffer.mobileSignatureRequest == signatureRequest.explicit,
                  buffer.sourceEditorState?()?.composing == false, buffer.mobileCaretFrame?() != nil else { return }
            hint = result
        }
    }
}
#endif

private func nativeInlayTrailingX(source: NSString, fragment: NSRange, usedX: CGFloat) -> CGFloat? {
    var contentEnd = 0
    source.getLineStart(nil, end: nil, contentsEnd: &contentEnd, for: NSRange(location: fragment.location, length: 0))
    return NSMaxRange(fragment) >= contentEnd ? usedX : nil
}

#if (os(macOS) || HICKORY_IOS_RUST_EDITOR) && canImport(HickoryRustEditor)
private func rustInlayLineEnd(_ line: Int, in snapshot: RustEditorSnapshot) -> Int? {
    guard let range = snapshot.line(line) else { return nil }
    var end = range.upperBound
    if end > range.lowerBound, snapshot.string(in: (end - 1)..<end) == "\n" { end -= 1 }
    if end > range.lowerBound, snapshot.string(in: (end - 1)..<end) == "\r" { end -= 1 }
    return end
}

private func inlayTrailingX(_ rect: CGRect, row: DebugLine) -> CGFloat? {
    guard !rect.isEmpty, rect.midY >= row.y, rect.midY < row.y + min(row.height, rect.height) else { return nil }
    return rect.maxX
}
#endif

struct LanguageEditor: View {
    var showRunTerminal: ((String) -> Void)? = nil
    @Environment(\.colorScheme) private var colorScheme
    @AppStorage("editor.inlayHints") private var showInlayHints = true
    @State private var railWidth: CGFloat = 24
    @State private var railMaximum: CGFloat = 24
    var buffer: DocumentBuffer
    var debugger: NativeDebugger?
    var recordedDebug: NativeRecordedMessageSource? = nil
    var recordedRunEngine: Engine? = nil
    var recordedPatchReview: ((Int) -> Void)? = nil
    var presentRecordedInspection: ((NativeDebugInspector) -> Void)? = nil
    var submitMessage: (() -> Void)? = nil
    var buildWorkspace: Workspace? = nil
    private struct MinimapRequest: Equatable {
        let revision: UUID
        let provider: UUID?
    }
    private var minimapRequest: MinimapRequest {
        MinimapRequest(revision: buffer.sourceEditIdentity, provider: buffer.language?.minimapProvider)
    }
    private var inlineHintRequest: NativeInlineHintRequest? {
        guard showInlayHints else { return nil }
        return buffer.language?.inlineHintRequest(in: buffer)
    }

    private var inlineHintOverlay: some View {
        let labels = showInlayHints ? buffer.language?.visibleInlineHints ?? [:] : [:]
        let frameLine = debugger.flatMap { debug in
            debug.sourceMatches(buffer) && !debug.values.isEmpty ? debug.line(in: buffer.file.path) : nil
        }
        return Canvas { context, size in
            for row in buffer.visibleDebugLines where row.line != frameLine && row.y + row.height > 0 && row.y < size.height {
                guard let label = labels[row.line], let trailingX = row.trailingX, trailingX >= 0 else { continue }
                let x = trailingX + 8
                let rendered = context.resolve(Text(label).font(.system(size: 11, design: .monospaced)).foregroundColor(.secondary))
                guard x + rendered.measure(in: CGSize(width: .greatestFiniteMagnitude, height: row.height)).width <= size.width else { continue }
                context.draw(rendered, at: CGPoint(x: x, y: row.y + row.height / 2), anchor: .leading)
            }
        }.allowsHitTesting(false).accessibilityHidden(true).clipped()
    }
    #if (os(macOS) || HICKORY_IOS_RUST_EDITOR) && canImport(HickoryRustEditor)
    @State private var displayedRustSource: (file: UUID, revision: UUID, snapshot: RustEditorSnapshot)?
    private var rustSnapshot: RustEditorSnapshot? {
        guard let displayedRustSource, displayedRustSource.file == buffer.id,
              displayedRustSource.revision == buffer.sourceEditIdentity else { return nil }
        return displayedRustSource.snapshot
    }
    #endif
    private var usesRustEditor: Bool {
        #if os(macOS) && canImport(HickoryRustEditor)
        recordedDebug == nil && submitMessage == nil && buffer.usesRustWorkspaceEditor
        #elseif os(iOS) && HICKORY_IOS_RUST_EDITOR && canImport(HickoryRustEditor)
        recordedDebug == nil && submitMessage == nil && buffer.usesMobileRustEditor
        #else
        false
        #endif
    }

    @ViewBuilder private var sourceEditor: some View {
        #if os(macOS) && canImport(HickoryRustEditor)
        if usesRustEditor {
            RustWorkspaceSource(buffer: buffer, revision: buffer.sourceEditIdentity) { revision, snapshot in
                displayedRustSource = (buffer.id, revision, snapshot)
            }.id(buffer.id)
                .onChange(of: buffer.readOnly || buffer.saving) { _, _ in
                    buffer.rustEditor?.surface.editor.refreshEditingAppearance()
                }
        } else {
            NativeEditor(buffer: buffer, readOnly: buffer.readOnly, submitMessage: submitMessage)
        }
        #elseif os(iOS) && HICKORY_IOS_RUST_EDITOR && canImport(HickoryRustEditor)
        if usesRustEditor {
            MobileRustWorkspaceSource(buffer: buffer, revision: buffer.sourceEditIdentity) { revision, snapshot in
                displayedRustSource = (buffer.id, revision, snapshot)
            }.id(buffer.id)
        } else {
            NativeEditor(buffer: buffer, readOnly: buffer.readOnly, submitMessage: submitMessage)
        }
        #else
        NativeEditor(buffer: buffer, readOnly: buffer.readOnly, submitMessage: submitMessage)
        #endif
    }

    private var gutterLineCount: Int {
        #if (os(macOS) || HICKORY_IOS_RUST_EDITOR) && canImport(HickoryRustEditor)
        if usesRustEditor { return rustSnapshot?.lineCount ?? 1 }
        #endif
        return buffer.text.utf8.reduce(1) { $0 + ($1 == 10 ? 1 : 0) }
    }
    private var breakpointMarkup: InlineDebugContext? {
        guard debugger != nil, recordedDebug?.current() != false,
              buffer.sourceRevision.matches(buffer.inlineMarkup.source) else { return nil }
        return buffer.inlineMarkup.debug
    }
    private func canToggleBreakpoint(on line: Int, in markup: InlineDebugContext?) -> Bool {
        guard let markup else { return false }
        if recordedDebug != nil { return markup.recorded.values.contains { $0.contains(line) } }
        return markup.code[line] != nil
    }
    private func lineNumber(_ line: Int, marker: String?) -> some View {
        let specification = buffer.specificationPassage(startingAt: line)
        return ZStack {
            if let marker {
                Text(marker == "refused" ? "○" : marker == "bound" ? "●" : "◌")
                    .font(.system(size: 11)).foregroundStyle(marker == "disabled" ? Color.secondary : Color.red)
                    .frame(maxWidth: .infinity, alignment: .leading).padding(.leading, 2)
            }
            Text(String(line + 1)).font(.system(size: 13, weight: specification == nil ? .regular : .semibold, design: .monospaced))
                .foregroundStyle(.secondary)
                .underline(specification != nil, pattern: specification?.status == "unknown" ? .dot : .solid)
                .frame(maxWidth: .infinity, alignment: .trailing).padding(.trailing, 6)
        }.frame(maxWidth: .infinity, maxHeight: .infinity)
            .overlay(alignment: .trailing) {
                if let change = buffer.gitChanges?[line] {
                    Rectangle().fill(change.removed.isEmpty ? Color.green : change.added == nil ? Color.red : Color.orange)
                        .frame(width: 3).allowsHitTesting(false).accessibilityHidden(true)
                }
            }
    }
    private var lineNumbers: some View {
        GeometryReader { geometry in
            let breakpoints = debugger?.breakpointMarkers(buffer) ?? []
            let markup = breakpointMarkup
            let placements = buffer.tableNumberGutters.values.compactMap { $0() }
            let rows = buffer.visibleDebugLines.filter { row in
                row.y + row.height > 0 && row.y < geometry.size.height &&
                    !placements.contains { $0.replaces(row) }
            }
            ZStack(alignment: .topLeading) {
                ForEach(placements) { placement in
                    let height = placement.band.upperBound - placement.band.lowerBound
                    if height > 0 {
                        ZStack(alignment: .topLeading) {
                            Rectangle().fill(Color.accentColor.opacity(0.12))
                                .overlay(Rectangle().strokeBorder(.quaternary))
                                .allowsHitTesting(false)
                            ForEach(placement.rows) { row in
                                Button { placement.selectRow(row.id) } label: {
                                    Text(String(row.id)).font(.system(size: 13, weight: row.selected ? .semibold : .regular, design: .monospaced))
                                        .foregroundStyle(row.selected ? Color.accentColor : .secondary)
                                        .padding(.trailing, 6).frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .trailing)
                                        .contentShape(Rectangle())
                                }
                                .buttonStyle(SimpleChromeButtonStyle())
                                .frame(width: geometry.size.width, height: row.height)
                                .position(x: geometry.size.width / 2, y: row.top + row.height / 2 - placement.band.lowerBound)
                                .accessibilityLabel("Select table row \(row.id)")
                            }
                        }
                        .frame(width: geometry.size.width, height: height)
                        .clipped()
                        .position(x: geometry.size.width / 2, y: placement.viewport.minY + placement.band.lowerBound + height / 2)
                    }
                }
                ForEach(rows, id: \.line) { row in
                    let marker = breakpoints.first { $0["line"] as? Int == row.line }?["state"] as? String
                    Group {
                        if canToggleBreakpoint(on: row.line, in: markup) {
                            Button {
                                if canToggleBreakpoint(on: row.line, in: breakpointMarkup) { debugger?.toggle(buffer, line: row.line) }
                            } label: {
                                lineNumber(row.line, marker: marker)
                            }
                            .buttonStyle(SimpleChromeButtonStyle())
                            .accessibilityLabel("Toggle breakpoint on line \(row.line + 1)")
                            .accessibilityValue(marker ?? "No breakpoint")
                        } else {
                            lineNumber(row.line, marker: marker).accessibilityHidden(true).allowsHitTesting(false)
                        }
                    }
                    .frame(width: geometry.size.width, height: row.height)
                    .position(x: geometry.size.width / 2, y: row.y + row.height / 2)
                }
            }.clipped()
        }
        .frame(width: CGFloat(max(3, String(gutterLineCount).count)) * 8 + 12)
        .accessibilityElement(children: .contain)
        .accessibilityLabel("Line numbers; click code to toggle breakpoint")
        .onAppear { buffer.presentsTableNumberGutter = true }
        .onDisappear { buffer.presentsTableNumberGutter = false }
    }
    var body: some View {
        HStack(spacing: 0) {
            GeometryReader { geometry in
                let headers = usesRustEditor ? [] : Set(simpleFoldRanges(buffer.text, markdown: ["md", "markdown"].contains((buffer.file.path as NSString).pathExtension.lowercased())).map(\.line))
                ZStack(alignment: .topLeading) {
                    ForEach(buffer.visibleDebugLines.filter { headers.contains($0.line) && $0.y >= 0 && $0.y < geometry.size.height }, id: \.line) { row in
                        Button(buffer.foldedLines.contains(row.line) ? "+" : "−") { buffer.toggleFold?(row.line) }
                            .buttonStyle(SimpleChromeButtonStyle()).font(.system(size: 13)).frame(width: 24, height: min(18, row.height))
                            .accessibilityLabel("\(buffer.foldedLines.contains(row.line) ? "Unfold" : "Fold") line \(row.line + 1)")
                            .position(x: 12, y: row.y + row.height / 2)
                    }
                }.clipped()
            }.frame(width: 24)
            lineNumbers
            sourceEditor.overlay { inlineHintOverlay }
            .task(id: inlineHintRequest) { [request = inlineHintRequest] in
                guard let request else { return }
                try? await Task.sleep(for: .milliseconds(220))
                guard !Task.isCancelled else { return }
                await buffer.language?.readInlineHints(request)
            }.overlay {
                let passages = buffer.currentSpecificationPassages
                if !passages.isEmpty {
                    Canvas { context, size in
                        let wash = colorScheme == .dark
                            ? Color(red: 0.23, green: 0.16, blue: 0.08)
                            : Color(red: 1, green: 0.95, blue: 0.84)
                        for row in buffer.visibleDebugLines where row.y + row.height > 0 && row.y < size.height {
                            if passages.contains(where: { $0.first <= row.line && $0.last >= row.line }) {
                                context.fill(Path(CGRect(x: 0, y: row.y, width: size.width, height: row.height)), with: .color(wash))
                            }
                        }
                    }
                    .blendMode(colorScheme == .dark ? .lighten : .darken).opacity(0.5)
                    .allowsHitTesting(false).accessibilityHidden(true).clipped()
                }
            }.overlay {
                // Paint stopped execution independently of selection and text styling.
                // The source guard retires positional facts as soon as displayed bytes change.
                Canvas { context, size in
                    if let debugger, debugger.sourceMatches(buffer), let line = debugger.line(in: buffer.file.path),
                       let row = buffer.visibleDebugLines.first(where: { $0.line == line }) {
                        context.fill(Path(CGRect(x: 0, y: row.y, width: size.width, height: row.height)), with: .color(.yellow.opacity(0.18)))
                        // Watch answers belong to this selected stopped frame.
                        // Draw in trailing whitespace, without inserting source or
                        // moving later lines, and retire them on resume or edits.
                        let values = debugger.watches.compactMap { expression in debugger.values[expression].map { "\(expression) = \($0)" } }.joined(separator: "  ")
                        if !values.isEmpty {
                            let rows = buffer.text.components(separatedBy: "\n")
                            if rows.indices.contains(line) {
                                let source = context.resolve(Text(rows[line]).font(.system(size: 13, design: .monospaced)))
                                let width = source.measure(in: CGSize(width: size.width, height: .infinity)).width
                                context.draw(Text(String(values.prefix(240))).font(.system(size: 11, design: .monospaced)).foregroundColor(.secondary), at: CGPoint(x: width + 12, y: row.y + row.height / 2), anchor: .leading)
                            }
                        }
                    }
                    for rect in buffer.multiRects { context.fill(Path(rect), with: .color(.accentColor.opacity(rect.width <= 2 ? 0.8 : 0.22))) }
                }.allowsHitTesting(false).clipped()
            }
            #if os(iOS)
            .overlay {
                MobileCaretLanguage(buffer: buffer).id(buffer.id)
            }
            #endif
            GeometryReader { geometry in
                Canvas { context, size in
                    let count = max(1, gutterLineCount)
                    for symbol in buffer.language?.minimapLandmarks ?? [] where symbol.line < count {
                        let y = min(max(0, size.height - 3), Double(symbol.line) / Double(count) * size.height)
                        context.fill(Path(CGRect(x: max(0, size.width - 5), y: y, width: 5, height: 3)),
                                     with: .color(.accentColor))
                    }
                    for passage in buffer.currentSpecificationPassages {
                        let width: Double = passage.status == "uncovered" ? 6 : passage.status == "unknown" ? 4 : 2
                        let top = Double(passage.first) / Double(count) * size.height
                        let height = min(12, max(2, Double(passage.last - passage.first + 1) / Double(count) * size.height))
                        context.fill(Path(CGRect(x: size.width - width, y: top, width: width, height: height)),
                                     with: .color(.orange.opacity(0.85)))
                    }
                    #if (os(macOS) || HICKORY_IOS_RUST_EDITOR) && canImport(HickoryRustEditor)
                    if usesRustEditor {
                        guard let rustSnapshot else { return }
                        let count = rustSnapshot.lineCount
                        let rows = min(count, max(1, Int(size.height / 2)))
                        for row in 0..<rows {
                            guard let line = rustSnapshot.line(row * count / rows) else { continue }
                            context.fill(Path(CGRect(x: 2, y: Double(row) * size.height / Double(rows), width: min(34, Double(line.count) * 0.65), height: 1)), with: .color(.secondary.opacity(0.5)))
                        }
                        return
                    }
                    #endif
                    let lines = buffer.text.components(separatedBy: "\n")
                    let rows = min(lines.count, max(1, Int(size.height / 2)))
                    for row in 0..<rows {
                        let line = lines[row * lines.count / rows]
                        context.fill(Path(CGRect(x: 2, y: Double(row) * size.height / Double(rows), width: min(34, Double(line.count) * 0.65), height: 1)), with: .color(.secondary.opacity(0.5)))
                    }
                }.contentShape(Rectangle())
                    .gesture(DragGesture(minimumDistance: 0).onChanged { value in buffer.navigate?(min(1, max(0, value.location.y / max(1, geometry.size.height)))) })
                    .accessibilityLabel("Document minimap")
                    .accessibilityValue("\(buffer.language?.minimapLandmarks.count ?? 0) symbol landmarks")
                    .accessibilityAdjustableAction { direction in buffer.navigate?(direction == .increment ? 1 : 0) }
            }.frame(width: 40)
                .task(id: minimapRequest) { [request = minimapRequest] in
                    guard let provider = request.provider else { return }
                    try? await Task.sleep(for: .milliseconds(250))
                    guard !Task.isCancelled else { return }
                    await buffer.language?.refreshMinimapLandmarks(revision: request.revision, provider: provider)
                }
            if let debugger {
                Rectangle().fill(.secondary.opacity(0.35)).frame(width: 6)
                    .modifier(StableResizeDrag(value: min(railWidth, railMaximum), horizontal: true, scale: -1, limits: 24...railMaximum) {
                        railWidth = $0
                    })
                    .accessibilityLabel("Resize right gutter")
                    .accessibilityAdjustableAction { direction in
                        railWidth = min(railMaximum, max(24, min(railWidth, railMaximum) + (direction == .increment ? 22 : -22)))
                    }
                NativeDebugRail(buffer: buffer, debug: debugger, showRunTerminal: showRunTerminal, recordedDebug: recordedDebug, recordedRunEngine: recordedRunEngine, recordedPatchReview: recordedPatchReview, presentRecordedInspection: presentRecordedInspection, buildWorkspace: buildWorkspace)
                    .frame(width: min(railWidth, railMaximum))
                    .onPreferenceChange(NativeRailMaximum.self) { railMaximum = $0 }
            } else if buffer.startupObservation != nil {
                Color.clear.frame(width: 30)
            }
        }.overlay {
            if recordedDebug == nil && buffer.canAuthorElements { NativeElementForm(buffer: buffer).id(buffer.id) }
        }.onChange(of:buffer.sourceRevision,initial:true){_,_ in debugger?.sourceChanged(buffer);buffer.readTestSources();buffer.readCoverageSource()}.overlay(alignment: .topTrailing) {
            if recordedDebug == nil || buffer.language != nil {
            Button("⌁") {
                #if os(macOS)
                NSApp.activate()
                #endif
                Task { await buffer.language?.inspect() }
                #if os(iOS)
                Task { await buffer.language?.complete() }
                #endif
            }.accessibilityLabel("Language tools")
                .help(buffer.language?.status ?? "Language services not connected")
                .padding(4).background(.regularMaterial).padding(.trailing, 42)
                .popover(isPresented: Binding(get: { buffer.showSnippetTools || (buffer.language?.showingSuggestions ?? false) }, set: { buffer.showSnippetTools=$0;buffer.language?.showingSuggestions = $0;if !$0{buffer.language?.cancelCompletion()} })) {
                    ScrollView { VStack(alignment: .leading, spacing: 8) {
                        Text("Language tools").font(.headline)
                        #if os(iOS)
                        Button("Show Symbol Documentation") {
                            buffer.language?.showingSuggestions = false
                            _ = buffer.showCaretDocumentation?()
                        }
                        #endif
                        if buffer.snippets.isActive {
                            Button("Next template field"){_ = buffer.snippets.move(1)}
                            Button("Previous template field"){_ = buffer.snippets.move(-1)}
                            ForEach(Array(buffer.snippets.choices.enumerated()),id:\.offset){_,choice in Button(choice.isEmpty ? "Empty value":choice){_ = buffer.snippets.choose(choice)}}
                            Button("Finish template editing"){_ = buffer.snippets.finish()}
                        }
                        Text(buffer.snippets.isActive ? buffer.snippets.notice : buffer.language?.completionNotice.isEmpty==false ? buffer.language!.completionNotice : buffer.language?.status ?? "Language services not connected").font(.caption).textSelection(.enabled)
                        if let language = buffer.language {
                            #if os(iOS)
                            Button("Show completions at caret") {
                                language.showingSuggestions = false
                                _ = buffer.showCaretCompletions?()
                            }
                            #endif
                            Button("Next occurrence") { _ = language.moveOccurrence(forward: true) }
                                .disabled(language.occurrences.count < 2)
                            Button("Previous occurrence") { _ = language.moveOccurrence(forward: false) }
                                .disabled(language.occurrences.count < 2)
                            TextField("Symbol search", text: Binding(get: { language.symbolQuery }, set: { language.symbolQuery = $0 })).textFieldStyle(.roundedBorder)
                            ForEach(SemanticQuery.allCases) { query in
                                Button(query.label) { Task { await language.navigate(query) } }
                            }
                            if !language.locationStatus.isEmpty { Text(language.locationStatus).font(.caption).textSelection(.enabled) }
                            if let reading = language.currentDependencyReading {
                                Text(reading.title).font(.headline)
                                ScrollViewReader { proxy in
                                    ScrollView {
                                        LazyVStack(alignment: .leading, spacing: 0) {
                                            ForEach(reading.lines.indices, id: \.self) { index in
                                                Text(reading.lines[index].isEmpty ? " " : reading.lines[index])
                                                    .font(.system(.caption, design: .monospaced))
                                                    .fontWeight(index == reading.definitionLine ? .bold : .regular)
                                                    .frame(maxWidth: .infinity, alignment: .leading)
                                                    .background(index == reading.definitionLine ? Color.accentColor.opacity(0.18) : .clear)
                                                    .id(index)
                                            }
                                        }.textSelection(.enabled)
                                    }.frame(maxHeight: 224)
                                        .task(id: reading) {
                                            proxy.scrollTo(max(0, (reading.definitionLine ?? 0) - 2), anchor: .top)
                                        }
                                }
                            }
                            ForEach(language.locations) { location in
                                Button(location.label) { language.open(location) }
                                    .disabled(reason: location.path == nil ? "The provider gave no path for this location." : !exactUTF8(buffer.text,language.locationSource) ? "Refresh the location against the current source." : buffer.selection != language.locationSelection ? "Request a new location from the current selection." : nil)
                            }
                            if !language.hover.isEmpty || !language.signature.isEmpty {
                                Text("Last received information; refresh for current position.").font(.caption).foregroundStyle(.secondary)
                                if !language.hover.isEmpty { Text(language.hover).textSelection(.enabled) }
                                if !language.signature.isEmpty { Text(language.signature).font(.system(.caption, design: .monospaced)).textSelection(.enabled) }
                            }
                            if !language.diagnostics.isEmpty {
                                if !exactUTF8(language.diagnosticSource,buffer.text) { Text("Cached diagnostics; refresh pending.").font(.caption) }
                                ForEach(Array(language.diagnostics.prefix(100))) { item in
                                    if item.range != nil { Button(item.message) { language.reveal(item) }.disabled(reason: !exactUTF8(language.diagnosticSource,buffer.text) ? "Refresh diagnostics against the current source." : nil) }
                                    else { Text(item.message + " (server message; source version unavailable)").font(.caption).textSelection(.enabled) }
                                }
                            }
                            if !language.inlayHints.isEmpty { Text("Last received inlay information").font(.caption); ForEach(Array(language.inlayHints.prefix(50).enumerated()), id: \.offset) { _, hint in Text(hint).font(.caption) } }
                            #if os(iOS)
                            ScrollView {
                                VStack(alignment: .leading, spacing: 4) {
                                    ForEach(language.suggestions) { item in
                                        Button { Task {await language.accept(item)} } label: {
                                            VStack(alignment: .leading) { Text(item.displayLabel).font(.system(.body, design: .monospaced)).foregroundStyle(completionColor(item.kindRole)); Text(item.displayDetail).font(.caption).foregroundStyle(.secondary) }
                                        }.disabled(reason: !exactUTF8(item.source,buffer.text) ? "Request a new completion from the current source." : item.selection != buffer.selection ? "Request a new completion from the current selection." : buffer.readOnly ? "This source is read-only." : nil)
                                    }
                                }.frame(maxWidth: .infinity, alignment: .leading)
                            }.frame(height: 180)
                            #endif
                            Button("Retry language services") { language.start() }
                        }
                    }.padding() }.frame(width: 350, height: 420)
                }
            }
        }
        #if os(macOS)
        .overlay(alignment: .topLeading) {
            if buffer.multiRanges.count > 1 && buffer.sourceRevision.matches(buffer.multiSource) {
                HStack {
                    Button("\(buffer.multiRanges.count) selections") { buffer.showMulti = true }
                    Button("×") { buffer.clearMulti() }.accessibilityLabel("Clear selections")
                }.font(.caption).padding(3).background(.regularMaterial)
                    .popover(isPresented: Binding(get: { buffer.showMulti }, set: { buffer.showMulti = $0 })) {
                        VStack { TextField("Insert at selections", text: Binding(get: { buffer.multiText }, set: { buffer.multiText = $0 }))
                            Button("Apply to selections") { _ = buffer.replaceMultiple(buffer.multiText); buffer.showMulti = false; buffer.focusSource?() }.disabled(reason: buffer.readOnly ? "This source is read-only." : nil)
                        }.padding().frame(width: 280)
                    }
            }
        }
        #endif
        .overlay(alignment: .topTrailing) {
            if buffer.showFind {
                GeometryReader { geometry in
                    ScrollView { NativeFindPanel(buffer: buffer) }
                        .modifier(SimpleReveal())
                        .frame(width: min(360, max(0, geometry.size.width - 8)), height: min(240, max(0, geometry.size.height - 8)))
                        .padding(4).frame(maxWidth: .infinity, alignment: .trailing)
                }
            }
        }
    }
}
</ui:copy>

## Anchor debug actions to the native text layout

Read loaded modules from the existing debugger popover. Show the source and
bounds of the adapter inventory, and keep its reported paths as selectable text.

The fixed right rail measures actual visible logical lines, including wrapped text and scroll offset. Each line owns a vertical stack inside the space below its anchor. The last available slot holds ⋯ when actions would reach the next occupied line. Anchor the adaptive grid at that slot, including when earlier controls are visible above it. On compact iPhone layouts the grid stays a popover so a short group of actions can open beside its source. Size the ellipsis label inside its reserved slot and use the rail’s button style. The system bordered style could draw an empty background across adjacent slots on iPhone. Values appear as an overlay beside the stopped line and never enter the editable string. The same SwiftUI rail serves macOS and iOS. Native editor instances, selection and undo are untouched when debug events arrive.

A successful gutter launch leaves the detail popover closed: the clicked line already supplied the target. Open details only when preparation needs a choice or reports a refusal; inspection controls remain explicitly available beside the line.

The iPhone Agent pane supplies a stable presentation outside the lazily mounted message rows. The rail passes its selected line and recorded source to the inspector. The inspector keeps its form state and adapter-reading lifetime while the keyboard changes the space available to the conversation.

Source controls belong to the source line, so derive one toggle per embedded anchor even when its preview is absent. Reuse the rail’s existing collision slots and overflow popover; revealing source must not add a toolbar above the text. Multiple equations on one line retain separate anchors.

Reported threads are paged inside the existing paused-line detail popover. Row closures retain the rendered list identity; the workspace model refuses stale rows before sending a selection. Reads and failed selections leave the current frame list visible. Correlated stopped replies replace frames and reevaluate watches only for the admitted stop/thread/frame. No new rail slot or permanent control is added. The same existing launch slot remains at source line zero for a retained session even if edits remove every launchable statement; its session-only controls do not require current text to launch. Inspection follows the paused runtime even when its selected frame belongs to external or unmapped code; hiding controls when the source-line marker disappears would strand the user after a successful thread selection.

The stepping buttons share the paused line’s slot and overflow grid. A down arrow follows the source, while arrows toward and away from a vertical bar show whether the step enters or leaves a call frame.

Derive the width limit from the visible rows and their full action lists. Pass
that measurement back to the divider. The divider uses the same limit for
mouse drags and accessibility adjustments, including when actions disappear.

Run and Debug use the same gutter placement and floating inspector. If Run
resolves directly, it opens the terminal. The inspector appears for profile
choice or an error only while the gesture still addresses the current source.

Run to Cursor reads the authored selection when invoked from the existing debugger popover. It sends that line through the same captured-source and stopped-session checks as the positional controls.

Smart Step Into requests the adapter’s calls for the selected stopped frame. Each item in the existing debugger popover carries the identity of its call list. New pauses, thread or frame selections, and execution movement retire that list.

The debugger popover keeps each function name with its condition and hit condition. It offers each option when the adapter advertises support and carries the acknowledged configuration into Restart. It publishes names after a matching receipt and leaves earlier names readable if the adapter refuses the replacement.

Exception details are a separate read from the owning stopped thread. The popover keeps the readable stack while the request is pending, and changing the pause retires its receipt.

Variable editing uses the writable container carried by a visible value row. Expression assignment takes the target and new value directly from the debugger popover and sends them only for the selected paused frame. The debugger sends the edit for the current paused frame, and the adapter’s subsequent observation supplies the refreshed values.

A compiler marker belongs to one completed build, one named editor, and one
clean source revision. Verify source bytes away from the UI thread and admit
the resulting lines only while those identities still match. Selecting a
marker from overflow first dismisses that popover, then rechecks the build
before opening Problems.

<ui:copy id="simple-apple-debug-rail">
struct InlineCellControl: View {
    var cell: InlineCell
    var source: String
    var buffer: DocumentBuffer
    @State private var draft = ""
    @State private var notice = ""
    var body: some View {
        HStack {
            TextField("Column \(cell.column + 1)", text: $draft).textFieldStyle(.roundedBorder)
            Button("Apply") {
                guard !exactUTF8(draft,cell.value) else { return }
                if buffer.applySourceEdits?([NativeSourceEdit(range: cell.range, text: inlineCellText(draft, format: cell.format, delimiter: cell.delimiter))], source) != true { notice = "Table changed. Reopen this row and try again." }
            }.disabled(reason: buffer.readOnly ? "This source is read-only." : nil)
            if !notice.isEmpty { Text(notice).font(.caption) }
        }.onAppear { draft = cell.value }
    }
}

@MainActor private func recordedDebugFences(_ buffer: DocumentBuffer, source: NativeRecordedMessageSource?) -> [Int: RecordedDebugFence] {
    guard source?.current() == true, buffer.sourceRevision.matches(buffer.inlineMarkup.source) else { return [:] }
    return buffer.inlineMarkup.debug.recorded
}

// Paint cached inline actions on intact source rows during a background
// refresh. Mapping a whole line keeps a changed declaration from lending
// its icon to unrelated text. Action handlers still require current facts.
struct NativeGutterLineProjection {
    private let change: InlinePresentationChange
    private let old: NSString
    private let new: NSString
    private let starts: [Int]
    private let lineDelta: Int

    init(previous: String, starts: [Int], current: String) {
        let old = previous as NSString, new = current as NSString
        let change = InlinePresentationChange(from: old, to: new)
        self.old = old
        self.new = new
        self.starts = starts
        self.change = change
        let removed = old.substring(with: NSRange(location: change.prefix, length: change.end - change.prefix))
        let added = new.substring(with: NSRange(location: change.prefix, length: change.end + change.delta - change.prefix))
        lineDelta = added.utf16.filter { $0 == 10 }.count - removed.utf16.filter { $0 == 10 }.count
    }

    func line(_ line: Int) -> Int? {
        guard starts.indices.contains(line) else { return nil }
        let start = starts[line], next = line + 1
        let end = starts.indices.contains(next) ? starts[next] : old.length
        guard let mapped = change.map(NSRange(location: start, length: end - start)),
              mapped.location == 0 || new.character(at: mapped.location - 1) == 10 else { return nil }
        // An insertion into a final line without a terminator changes it.
        guard end < old.length || end == start || old.character(at: end - 1) == 10 || NSMaxRange(mapped) == new.length else { return nil }
        return end <= change.prefix ? line : line + lineDelta
    }
}

private struct NativeInlineGutterReading {
    var anchors: [Int: [Int]] = [:]
    var equations: Set<Int> = []
    var launches: Set<Int> = []
    var runOnly: Set<Int> = []
    var elements: Set<Int> = []

    @MainActor init(_ buffer: DocumentBuffer) {
        let snapshot = buffer.inlineMarkup
        let tables = inlineTables(snapshot)
        let element = buffer.elementLines
        let hasInlineActions = !tables.isEmpty || !snapshot.diagrams.isEmpty ||
            !snapshot.equations.isEmpty || !snapshot.debug.launch.isEmpty || !snapshot.debug.runOnly.isEmpty
        guard hasInlineActions || element != nil else { return }
        let current = buffer.sourceRevision.matches(snapshot.source)
        let elementCurrent = element?.revision == buffer.sourceEditIdentity
        let source = (current && (element == nil || elementCurrent)) ? snapshot.source : buffer.text
        let projection = !current && hasInlineActions
            ? NativeGutterLineProjection(previous: snapshot.source, starts: snapshot.lineStarts, current: source) : nil
        func line(_ old: Int) -> Int? { current ? old : projection?.line(old) }
        for diagram in snapshot.diagrams {
            if let row = line(diagram.line) { anchors[row, default: []].append(diagram.id) }
        }
        for equation in snapshot.equations {
            if let row = line(equation.line) {
                anchors[row, default: []].append(equation.id)
                equations.insert(row)
            }
        }
        for table in tables {
            if let row = line(inlineLineAt(table.range.location, starts: snapshot.lineStarts)) {
                anchors[row, default: []].append(table.id)
            }
        }
        launches = Set(snapshot.debug.launch.keys.compactMap(line))
        runOnly = Set(snapshot.debug.runOnly.keys.compactMap(line))
        if let element {
            if elementCurrent { elements = element.lines }
            else {
                let projection = NativeGutterLineProjection(previous: element.source, starts: element.starts, current: source)
                elements = Set(element.lines.compactMap(projection.line))
            }
        }
    }
}

private struct NativeRailMaximum: PreferenceKey {
    static let defaultValue: CGFloat = 24
    static func reduce(value: inout CGFloat, nextValue: () -> CGFloat) { value = max(value, nextValue()) }
}

struct NativeDebugRail: View {
    var buffer: DocumentBuffer
    var debug: NativeDebugger
    var showRunTerminal: ((String) -> Void)? = nil
    var recordedDebug: NativeRecordedMessageSource? = nil
    var recordedRunEngine: Engine? = nil
    var recordedPatchReview: ((Int) -> Void)? = nil
    var presentRecordedInspection: ((NativeDebugInspector) -> Void)? = nil
    var buildWorkspace: Workspace? = nil
    @State private var buildProjection: BuildProjection?
    @State private var recordedRun = NativeRecordedFenceRun()
    @State private var recordedConstruction = NativeRecordedConstruction()
    @State private var opened: Int?
    @State private var details: Int?
    @State private var runDetails = false
    @State private var runRequest: UUID?
    @State private var gitLine: Int?
    @State private var commentLine: Int?
    @State private var pendingLineReading: LineReading?

    private struct BuildInput: Equatable {
        let owner: UUID
        let buffer: UUID
        let revision: UUID
        let path: NativeSourceKey
    }
    private struct BuildProjection {
        let input: BuildInput
        let lines: Set<Int>
    }
    private var currentBuildInput: BuildInput? {
        guard let workspace = buildWorkspace, let owner = workspace.buildProblemsIdentity,
              !workspace.completedBuildProblems.isEmpty, workspace.buffers[buffer.file.path] === buffer,
              !buffer.dirty, !buffer.saving, !buffer.resourceDeleted, !buffer.isUntitledDraft,
              buffer.startupObservation == nil else { return nil }
        return BuildInput(owner: owner, buffer: buffer.id, revision: buffer.sourceEditIdentity,
                          path: NativeSourceKey(buffer.file.path))
    }
    private var currentBuildLines: Set<Int> {
        guard let buildProjection, buildProjection.input == currentBuildInput else { return [] }
        return buildProjection.lines
    }

    private struct LineReading {
        let action: String
        let line: Int
        let path: String
        let revision: UUID
        let build: BuildInput?
    }

    private func showLineReading(_ reading: LineReading) {
        guard !buffer.resourceDeleted, reading.revision == buffer.sourceEditIdentity,
              exactUTF8(reading.path, buffer.file.path) else { return }
        if reading.action == "build-problem" {
            guard let build = reading.build, build == currentBuildInput,
                  currentBuildLines.contains(reading.line) else { return }
            buildWorkspace?.showProblems = true
        } else if reading.action == "tests" {
            buffer.inspectTests?(reading.line)
        } else if reading.action.hasPrefix("specification:") {
            guard let passage = buffer.specificationPassage(startingAt: reading.line),
                  "specification:" + passage.status == reading.action else { return }
            buffer.specificationInspection = .init(entry: passage.entry)
        } else {
            buffer.inspectCoverage?(reading.line)
        }
    }

    private var paused: Int? { debug.sourceMatches(buffer) ? debug.line(in: buffer.file.path) : nil }
    private var showsSession: Bool { debug.hasSessionReading && (recordedDebug == nil || exactUTF8(debug.owner, buffer.file.path)) }
    private var recordedFences: [Int: RecordedDebugFence] { recordedDebugFences(buffer, source: recordedDebug) }
    private func inspect(_ line: Int, run: Bool = false) {
        runDetails = run
        if let presentRecordedInspection {
            presentRecordedInspection(NativeDebugInspector(buffer: buffer, debug: debug, recordedDebug: recordedDebug, line: line))
        } else {
            details = line
        }
    }
    private func canReviewRecordedPatch(_ line: Int) -> Bool {
        recordedPatchReview != nil && recordedDebug?.current() == true && buffer.sourceRevision.matches(buffer.inlineMarkup.source)
            && buffer.inlineMarkup.debug.recordedPatches.contains(line)
    }
    private func canInspectRecordedConstruction(_ line: Int) -> Bool {
        recordedRunEngine != nil && recordedDebug?.draft == false && recordedDebug?.workspaceID?.isEmpty == false && recordedDebug?.current() == true
            && buffer.sourceRevision.matches(buffer.inlineMarkup.source) && buffer.inlineMarkup.debug.recordedConstructions.contains(line)
    }
    private func currentEmbeddedAnchors(_ line: Int) -> [Int] {
        guard buffer.sourceRevision.matches(buffer.inlineMarkup.source) else { return [] }
        return buffer.inlineMarkup.diagrams.filter { $0.line == line }.map(\.id)
            + buffer.inlineMarkup.equations.filter { $0.line == line }.map(\.id)
            + inlineTables(buffer.inlineMarkup).filter { table in buffer.inlineMarkup.lineStarts.lastIndex(where: { $0 <= table.range.location }) == line }.map(\.id)
    }
    private func canCommentOnPatch(_ line: Int) -> Bool {
        recordedRunEngine != nil && recordedDebug?.side == .assistant && recordedDebug?.current() == true
            && buffer.inlineMarkup.debug.recordedPatchLines[line] != nil
            && buffer.sourceRevision.matches(buffer.inlineMarkup.source)
    }

    private func patchComment(_ line: Int) -> NativePatchCommentAnchor? {
        guard canCommentOnPatch(line), let recordedDebug,
              let opening = buffer.inlineMarkup.debug.recordedPatchLines[line] else { return nil }
        let snapshot = buffer.text
        let rows = snapshot.components(separatedBy: "\n")
        guard rows.indices.contains(line) else { return nil }
        return NativePatchCommentAnchor(path: buffer.file.path, hash: nativeSourceHash(snapshot),
                                        line: line + 1, opening: opening + 1, turn: recordedDebug.turn, quote: rows[line]) {
            recordedDebug.current() && exactUTF8(buffer.text, snapshot)
        }
    }

    private func actions(_ line: Int,testLines:Set<Int>,coverageLines:[Int:CoverageProjectedLine],buildLines:Set<Int>,inline:NativeInlineGutterReading) -> [String] {
        var result: [String] = []
        if recordedDebug == nil, buffer.canAuthorElements, inline.elements.contains(line) { result.append("edit-element") }
        if let passage = buffer.specificationPassage(startingAt: line) { result.append("specification:" + passage.status) }
        if let row=coverageLines[line]{result.append("coverage:"+row.state)}
        if testLines.contains(line){result.append("tests")}
        if buildLines.contains(line) { result.append("build-problem") }
        if let comparison = buffer.gitComparison, exactUTF8(comparison.path, buffer.file.path),
           line == 0 || buffer.gitChanges?[line] != nil { result.append("git-change") }
        result += (inline.anchors[line] ?? []).map { "source:\($0)" }
        let fileLaunch = recordedDebug == nil && inline.launches.contains(line)
        if (showsSession && line == 0) || fileLaunch { result.append("debug") }
        if recordedDebug == nil && (fileLaunch || inline.runOnly.contains(line)) && showRunTerminal != nil { result.append("run") }
        if recordedFences[line] != nil {
            if recordedRunEngine != nil, recordedDebug?.workspace?.isEmpty == false { result.append("recorded-run") }
            if !debug.active { result.append("recorded-debug") }
        }
        if canReviewRecordedPatch(line) { result.append("recorded-review") }
        if canCommentOnPatch(line) { result.append("patch-comment") }
        if canInspectRecordedConstruction(line) { result.append("recorded-construction") }
        if inline.equations.contains(line) { result.append("equation") }
        if !buffer.receipts(on: line).isEmpty { result.append("output") }
        if paused == line { result += ["continue", "over", "in", "out", "stop", "inspect"] }
        return result
    }
    private func symbol(_ action: String) -> String {
        if action.hasPrefix("coverage:"){return action=="coverage:covered" ? "circle.fill":action=="coverage:uncovered" ? "circle":"circle.lefthalf.filled"}
        if action.hasPrefix("specification:") {
            return action == "specification:covered" ? "checkmark" : action == "specification:uncovered" ? "exclamationmark" : "questionmark"
        }
        if action.hasPrefix("source:") { return "chevron.left.forwardslash.chevron.right" }
        if action == "edit-element" { return "pencil" }
        if action == "build-problem" { return "exclamationmark.circle" }
        switch action { case "tests":return "checklist";case "git-change":return "plus.forwardslash.minus";case "patch-comment":return "text.bubble";case "debug", "recorded-debug", "continue": return "play"; case "run", "recorded-run": return "play.fill"; case "recorded-review", "recorded-construction": return "doc.text.magnifyingglass"; case "equation": return "function"; case "output": return "text.alignleft"; case "stop": return "stop.fill"; default: return "eye" }
    }
    private func actionLabel(_ action:String,line:Int)->String {
        if action.hasPrefix("coverage:"),let row=buffer.coverageRows().first(where:{$0.line==line}) {return "Coverage \(row.state) · \(row.count.map {"count \($0)"} ?? "count unavailable") · \(row.origins.count) measured location(s)"}
        if let status = buffer.specificationPassage(startingAt: line)?.status, action == "specification:" + status {
            return "Inspect specification evidence, \(status)"
        }
        if action == "git-change" { return "Inspect Git comparison" }
        if action == "edit-element" { return "Edit element" }
        if action == "build-problem" { return "Inspect build diagnostics" }
        if action == "patch-comment" { return "Comment on patch line" }
        if action == "over" { return "Step over" }
        if action == "in" { return "Step in" }
        if action == "out" { return "Step out" }
        if action=="debug",showsSession {return "Inspect debugger"}
        if action == "recorded-run" { return "Run recorded \(recordedFences[line]?.language ?? "code") fence" }
        if action == "recorded-debug" { return "Debug recorded \(recordedFences[line]?.language ?? "code") fence" }
        if action == "recorded-review" { return "Review recorded patch" }
        if action == "recorded-construction" { return "Inspect recorded construction patch" }
        return action == "tests" ? "Inspect source tests" : action.hasPrefix("source:") ? "Toggle source text" : action.capitalized
    }
    @ViewBuilder private func icon(_ action: String, line: Int, build: BuildInput?, fromOverflow: Bool = false) -> some View {
        let launchesProgram = action == "run" || (action == "debug" && !showsSession)
        let launchDisabled = launchesProgram && (buffer.dirty || buffer.saving)
        Button {
            if action == "tests" || action == "build-problem" || action.hasPrefix("coverage:") || action.hasPrefix("specification:") {
                let reading = LineReading(action: action, line: line, path: buffer.file.path,
                                          revision: buffer.sourceEditIdentity, build: build)
#if os(iOS)
                let dismissOverflowFirst = fromOverflow
#else
                let dismissOverflowFirst = fromOverflow && action == "build-problem"
#endif
                if dismissOverflowFirst {
                    pendingLineReading = reading
                    opened = nil
                    return
                }
                opened = nil
                showLineReading(reading)
                return
            }
            if action != "recorded-run" && action != "recorded-construction" { opened = nil }
            if action.hasPrefix("source:"), let anchor = Int(action.dropFirst(7)) {
                guard currentEmbeddedAnchors(line).contains(anchor) else { return }
                buffer.sourceTable = buffer.sourceTable == anchor ? nil : anchor
                return
            }
            switch action {
            case "edit-element":
                guard let reading = buffer.elementLines, reading.revision == buffer.sourceEditIdentity,
                      reading.lines.contains(line) else { return }
                buffer.openElementForm(line: line)
            case "equation":
                guard buffer.sourceRevision.matches(buffer.inlineMarkup.source),
                      buffer.inlineMarkup.equations.contains(where: { $0.line == line }) else { return }
                inspect(line)
            case "git-change":
                gitLine = line
            case "patch-comment":
                if canCommentOnPatch(line) { commentLine = line }
            case "debug":
                guard showsSession || (buffer.sourceRevision.matches(buffer.inlineMarkup.source) &&
                                       buffer.inlineMarkup.debug.launch[line] != nil) else { return }
                if showsSession { inspect(line) }
                else { Task { await debug.prepare(buffer, line: line); if !debug.active { inspect(line) } } }
            case "run":
                guard let showRunTerminal, buffer.sourceRevision.matches(buffer.inlineMarkup.source),
                      buffer.inlineMarkup.debug.launch[line] != nil || buffer.inlineMarkup.debug.runOnly[line] != nil else { return }
                let request = UUID(), revision = buffer.sourceEditIdentity
                runRequest = request
                Task {
                    var launched = false
                    await debug.prepare(buffer, line: line, run: { id in
                        launched = true
                        showRunTerminal(id)
                    })
                    if !launched, runRequest == request, buffer.sourceEditIdentity == revision {
                        inspect(line, run: true)
                    }
                }
            case "recorded-run":
                guard let recordedRunEngine, let recordedDebug, let fence = recordedFences[line] else { return }
                recordedConstruction.close()
                Task { await recordedRun.start(buffer, source: recordedDebug, fence: fence, engine: recordedRunEngine) }
            case "recorded-debug":
                guard let recordedDebug, let fence = recordedFences[line] else { return }
                Task { await debug.prepareRecordedFence(buffer, source: recordedDebug, fence: fence); if !debug.active { inspect(line) } }
            case "recorded-review":
                if canReviewRecordedPatch(line) { recordedPatchReview?(line) }
            case "recorded-construction":
                guard canInspectRecordedConstruction(line), let recordedRunEngine, let recordedDebug else { return }
                recordedRun.close()
                Task { await recordedConstruction.inspect(buffer, source: recordedDebug, line: line, engine: recordedRunEngine) }
            case "continue", "over", "in", "out": debug.step(action)
            case "stop": debug.stop()
            default: inspect(line)
            }
        } label: {
            Group {
                switch action {
                case "over": Text("↓")
                case "in": Text("⇥")
                case "out": Text("↤")
                default: Image(systemName: symbol(action))
                }
            }
            .frame(width: 20, height: 18)
        }
        .foregroundStyle(action=="coverage:covered" ? Color.green:action=="coverage:uncovered" ? Color.red:action=="coverage:mixed" ? Color.orange:Color.primary)
        .buttonStyle(SimpleChromeButtonStyle())
        .disabled(reason: launchDisabled ? "Save the current source before launching." : nil,
                  fallbackHelp: actionLabel(action,line:line)).accessibilityLabel("\(actionLabel(action,line:line)) on line \(line + 1)")
    }
    private var runOutput: some View {
        VStack(alignment: .leading, spacing: 6) {
            HStack {
                Text("Recorded fence Run").font(.headline)
                Spacer()
                Button("Close") { recordedRun.close(); opened = nil }
            }
            if let terminal = recordedRun.terminal {
                Text(terminal.exit_code.map { "Exit code \($0)" } ?? terminal.state).font(.caption)
            }
            if !recordedRun.notice.isEmpty {
                Text(recordedRun.notice).font(.caption).textSelection(.enabled)
            }
            if !recordedRun.output.isEmpty {
                NativeInlineTerminal(text: recordedRun.output).frame(height: 150)
            }
        }.padding(10).frame(width: 300)
            .accessibilityElement(children: .contain).accessibilityLabel("Recorded fence terminal")
            .task(id: recordedRun.terminal?.id) {
                guard let recordedRunEngine else { return }
                while !Task.isCancelled, await recordedRun.refresh(recordedRunEngine) {
                    do { try await Task.sleep(for: .milliseconds(400)) } catch { return }
                }
            }
    }

    private var constructionReading: some View {
        VStack(alignment: .leading, spacing: 6) {
            HStack {
                Text("Recorded construction patch").font(.headline)
                Spacer()
                Button("Close") { recordedConstruction.close(); opened = nil }
            }
            if !recordedConstruction.notice.isEmpty {
                Text(recordedConstruction.notice).font(.caption).textSelection(.enabled)
            }
            if let receipt = recordedConstruction.receipt {
                Text("\(receipt.document) · \(receipt.operation_id)").font(.caption).textSelection(.enabled)
                ScrollView {
                    VStack(alignment: .leading, spacing: 8) {
                        ForEach(receipt.changes) { change in
                            DisclosureGroup(change.path) {
                                constructionEntry("Before", change.before)
                                constructionEntry("After", change.after)
                            }
                        }
                    }.frame(maxWidth: .infinity, alignment: .leading)
                }
                // AppKit's popover sizes to its content. Give the scroll view
                // a minimum height so asynchronously loaded rows stay visible.
                .frame(minHeight: 150, maxHeight: 320)
            }
        }.padding(10).frame(width: 330)
            .accessibilityElement(children: .contain).accessibilityLabel("Recorded construction reading")
    }

    private func constructionEntry(_ label: String, _ entry: NativeRecordedConstructionEntry?) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            Text(label).font(.caption.bold())
            if let entry {
                Text("\(entry.kind) · \(entry.bytes) bytes\(entry.executable ? " · executable" : "")").font(.caption)
                if let text = entry.text {
                    Text(text).font(.system(.caption, design: .monospaced))
                } else {
                    Text(entry.text_status == "non_utf8" ? "Non-UTF-8 output" : "Output exceeds the preview limit").font(.caption)
                    Text(entry.sha256).font(.caption2)
                }
            } else {
                Text("Absent").font(.caption)
            }
        }.frame(maxWidth: .infinity, alignment: .leading).textSelection(.enabled)
    }

    var body: some View {
        let input = currentBuildInput
        let buildLines = currentBuildLines
        GeometryReader { geometry in
            let coverageLines=Dictionary(uniqueKeysWithValues:buffer.coverageRows().map {($0.line,$0)})
            let testLines=Set(buffer.sourceTestRows().map(\.line))
            let inline = NativeInlineGutterReading(buffer)
            let rows: [(row: DebugLine, items: [String])] = buffer.visibleDebugLines.filter { $0.y >= 0 && $0.y < geometry.size.height }.compactMap { row in
                let items = actions(row.line, testLines: testLines, coverageLines: coverageLines, buildLines: buildLines, inline: inline)
                return items.isEmpty ? nil : (row: row, items: items)
            }
            let maximum = min(220, 24 + CGFloat((rows.map { $0.items.count }.max() ?? 1) - 1) * 22)
            let columns = 1
            ZStack(alignment: .topLeading) {
                ForEach(Array(rows.enumerated()), id: \.element.row.line) { index, entry in
                    let (row, items) = entry
                    let room = (index + 1 < rows.count ? rows[index + 1].row.y : geometry.size.height) - row.y
                    let capacity = max(1, Int(room / 20)) * columns
                    let visible = items.count <= capacity ? items.count : max(0, capacity - 1)
                    ForEach(0..<visible, id: \.self) { slot in
                        icon(items[slot], line: row.line, build: input).position(x: CGFloat(slot % columns) * 22 + 11, y: row.y + 9 + CGFloat(slot / columns) * 20)
                    }
                    let overflowSlot = visible < items.count ? visible : 0
                    if visible < items.count {
                        Button {
                            opened = opened == row.line ? nil : row.line
                        } label: {
                            Image(systemName: "ellipsis").font(.system(size: 12, weight: .semibold))
                                .foregroundStyle(Color.primary).frame(width: 22, height: 18)
                        }
                            .buttonStyle(SimpleChromeButtonStyle()).help("More line actions")
                            .accessibilityLabel("More gutter icons on line \(row.line + 1)")
                            .position(x: CGFloat(visible % columns) * 22 + 11, y: row.y + 9 + CGFloat(visible / columns) * 20)
                    }
                    Color.clear.frame(width: 22, height: 18).allowsHitTesting(false).accessibilityHidden(true)
                        .popover(isPresented: Binding(get: { opened == row.line || recordedRun.line == row.line || recordedConstruction.line == row.line || gitLine == row.line || commentLine == row.line }, set: { presented in
                            if !presented {
                                if opened == row.line { opened = nil }
                                if gitLine == row.line { gitLine = nil }
                                if commentLine == row.line { commentLine = nil }
                                if recordedRun.line == row.line { recordedRun.close() }
                                if recordedConstruction.line == row.line { recordedConstruction.close() }
                            }
                        })) {
                            if commentLine == row.line, let anchor = patchComment(row.line), let recordedRunEngine {
                                NativePatchCommentView(anchor: anchor, engine: recordedRunEngine)
                                    .id(anchor.hash + ":" + String(anchor.line))
                                    .presentationCompactAdaptation(.popover)
                            } else if gitLine == row.line, let comparison = buffer.gitComparison {
                                GitEditorComparisonLine(buffer: buffer, comparison: comparison, line: row.line)
                                    .presentationCompactAdaptation(.popover)
                            } else if recordedRun.line == row.line {
                                runOutput.presentationCompactAdaptation(.popover)
                            } else if recordedConstruction.line == row.line {
                                constructionReading.presentationCompactAdaptation(.popover)
                            } else {
                                LazyVGrid(columns: Array(repeating: GridItem(.fixed(22), spacing: 2), count: max(1, min(4, items.count - visible))), spacing: 2) {
                                    ForEach(Array(items.dropFirst(visible)), id: \.self) { action in
                                        icon(action, line: row.line, build: input, fromOverflow: true)
                                    }
                                }.padding(6).frame(width: CGFloat(min(4, items.count - visible)) * 24 + 12, height: CGFloat((items.count - visible + 3) / 4) * 20 + 12)
                                    .accessibilityElement(children: .contain).accessibilityLabel("More actions on line \(row.line + 1)")
                                    .presentationCompactAdaptation(.popover)
                                    .onDisappear {
                                        guard let reading = pendingLineReading, reading.line == row.line else { return }
                                        pendingLineReading = nil
                                        showLineReading(reading)
                                    }
                            }
                        }
                        .position(x: 11, y: row.y + 9 + CGFloat(overflowSlot) * 20)
                }
            }
            .preference(key: NativeRailMaximum.self, value: maximum)
        }.background(.quaternary.opacity(0.2))
        .popover(isPresented: Binding(get: { details != nil }, set: { if !$0 { details = nil } })) {
            if let details {
                NativeDebugInspector(buffer: buffer, debug: debug, recordedDebug: recordedDebug, line: details, showRunTerminal: showRunTerminal, runOnly: runDetails)
            }
        }.onChange(of:buffer.debugInspection){_,_ in if showsSession{inspect(0)}}
        .onChange(of: recordedDebug?.current() == true) { _, current in
            if !current { recordedRun.close(); recordedConstruction.close(); opened = nil; commentLine = nil }
        }
        .onChange(of: buffer.sourceEditIdentity) { _, _ in
            if recordedDebug?.draft == true { recordedRun.close(); opened = nil; details = nil }
        }
        .onChange(of: buffer.gitComparison?.id) { _, _ in gitLine = nil }
        .onDisappear { recordedRun.close(); recordedConstruction.close() }
        .task(id: input) {
            guard let input, input == currentBuildInput, let workspace = buildWorkspace else { return }
            let source = buffer.text, path = buffer.file.path, reports = workspace.completedBuildProblems
            let lines = await Task.detached {
                NativeBuildDiagnostic.gutterLines(path: path, source: source, reports: reports)
            }.value
            guard !Task.isCancelled, input == currentBuildInput else { return }
            buildProjection = BuildProjection(input: input, lines: lines)
        }
        .task(id: buffer.base) { await buffer.refreshReceipts() }
    }
}

struct NativeDebugInspector: View, Identifiable {
    let id = UUID()
    let buffer: DocumentBuffer
    let debug: NativeDebugger
    let recordedDebug: NativeRecordedMessageSource?
    let line: Int
    var showRunTerminal: ((String) -> Void)? = nil
    var runOnly = false
    @Environment(\.dismiss) private var dismiss
    @State private var adapterInspection:UUID?
    @State private var expression = ""
    @State private var condition = ""
    @State private var functionName = ""
    @State private var functionCondition = ""
    @State private var launchProfileFilter = ""
    @State private var functionHit = ""
    @State private var editingVariable: UUID?
    @State private var variableDraft = ""
    @State private var expressionAssignment = false
    @State private var expressionValue = ""
    @State private var breakpointPage = 0
    @State private var modulePage = 0
    @State private var sourceHitCondition: String?
    @State private var sourceLogMessage: String?
    @State private var exceptionConditionDrafts: [String: String] = [:]

    var sourceCurrent: Bool { recordedDebug?.current() ?? true }
    private var paused: Int? { debug.sourceMatches(buffer) ? debug.line(in: buffer.file.path) : nil }
    private var showsSession: Bool { debug.hasSessionReading && (recordedDebug == nil || exactUTF8(debug.owner, buffer.file.path)) }
    private var recordedFences: [Int: RecordedDebugFence] { recordedDebugFences(buffer, source: recordedDebug) }

    var body: some View {
        ScrollView {
            if runOnly {
                VStack(alignment: .leading, spacing: 8) {
                    Text("Run profiles").font(.headline)
                    launchSearch(runProfiles: debug.commandProfiles.count, debugProfiles: 0)
                    runProfiles
                    if !debug.message.isEmpty { Text(debug.message).font(.caption).textSelection(.enabled) }
                    ForEach(Array(debug.catalogNotices.enumerated()), id: \.offset) { _, notice in
                        Text(notice).font(.caption).textSelection(.enabled)
                    }
                }.padding(10)
            } else {
                controls.padding(10)
            }
        }
            .frame(width: 330).frame(maxHeight: 460)
            .onAppear {
                launchProfileFilter = ""
                adapterInspection = debug.adapterSources.open()
            }
            .onDisappear {
                if let token = adapterInspection { debug.adapterSources.close(token) }
                adapterInspection = nil
            }
    }

    private func matchesLaunchProfile(_ profile: NativeDebugProfile) -> Bool {
        launchProfileFilter.split(whereSeparator: \.isWhitespace).allSatisfy {
            profile.name.localizedCaseInsensitiveContains(String($0))
        }
    }

    @ViewBuilder private func launchSearch(runProfiles: Int, debugProfiles: Int) -> some View {
        if runProfiles > 1 || debugProfiles > 1 {
            TextField("Filter launch profiles", text: $launchProfileFilter)
        }
    }

    @ViewBuilder private var runProfiles: some View {
        if let showRunTerminal, exactUTF8(debug.owner, buffer.file.path) {
            if runOnly, !debug.commandProfiles.isEmpty, !debug.commandProfiles.contains(where: matchesLaunchProfile) {
                Text("No matching profiles.").font(.caption)
            }
            ForEach(debug.commandProfiles.filter(matchesLaunchProfile), id: \.exactID) { profile in
                Button("Run \(profile.name)") {
                    Task {
                        await debug.runProfile(profile, buffer: buffer) { id in
                            if runOnly { dismiss() }
                            showRunTerminal(id)
                        }
                    }
                }
                .disabled(reason: debug.runningProfile ? "Wait for the current Run request." : debug.active ? "Stop the current debugger session first." : buffer.dirty ? "Save the current source before launching." : buffer.saving ? "Wait for this source to finish saving." : nil)
            }
        }
    }

    @ViewBuilder private var threadControls:some View {
        let snapshot=debug.threadSnapshot
        VStack(alignment:.leading,spacing:4) {
            HStack{Button(debug.threadBusy ? "Reading threads…":"Read threads"){debug.readThreads()}.disabled(reason: !debug.canReadThreads ? "Pause at a current debugger stop to read its threads." : nil);Button("Refresh paused state"){debug.refreshPausedState()}.disabled(reason: debug.threadBusy ? "Wait for the debugger thread request to finish." : debug.refreshingPause ? "A debugger stop refresh is in progress." : nil)}
            if !debug.threadNotice.isEmpty {Text(debug.threadNotice).font(.caption).textSelection(.enabled)}
            if let selected=debug.selectedThread {Text("Reported thread \(selected)").font(.caption)}
            ForEach(debug.visibleThreads){thread in
                Button("\(thread.id==debug.selectedThread ? "●":"○") \(thread.name.isEmpty ? "Thread":thread.name) (\(thread.id))"){debug.selectThread(thread.id,snapshot:snapshot)}
                    .disabled(reason: !debug.canSelectThreads ? "Wait for the current debugger thread reading." : nil).accessibilityAddTraits(thread.id==debug.selectedThread ? .isSelected:[])
                    .accessibilityHint("Requests this reported thread’s stopped stack without changing source.")
            }
            if debug.threadPages>1 {HStack{Button("Previous threads"){debug.threadPage=max(0,debug.threadPage-1)}.disabled(reason: debug.threadPage==0 ? "You’re on the first page." : debug.threadBusy ? "Wait for the debugger thread request to finish." : nil);Text("Page \(debug.threadPage+1) of \(debug.threadPages)").font(.caption);Button("Next threads"){debug.threadPage=min(debug.threadPages-1,debug.threadPage+1)}.disabled(reason: debug.threadPage>=debug.threadPages-1 ? "You’re on the last page." : debug.threadBusy ? "Wait for the debugger thread request to finish." : nil)}}
        }
    }

    @ViewBuilder private var controls: some View {
        let ordinaryLaunch = recordedDebug == nil && inlineDebugPath(buffer.text, path: buffer.file.path, line: line, launch: true) != nil
        let code = recordedDebug == nil ? inlineDebugPath(buffer.text, path: buffer.file.path, line: line) != nil
            : recordedFences.values.contains { $0.contains(line) }
        VStack(alignment: .leading, spacing: 8) {
            Text("Source line \(line + 1) · \(debug.status)").font(.caption)
            if showsSession {Text("Runtime session: \(debug.owner)").font(.caption).textSelection(.enabled)}
            if showsSession, debug.status=="paused",paused != line {Text("The selected runtime frame has no current stop marker on this source line. Thread and frame controls still refer to the paused runtime.").font(.caption)}
            if buffer.sourceRevision.matches(buffer.inlineMarkup.source) {
                ForEach(Array(buffer.inlineMarkup.equations.filter { $0.line == line }.prefix(4))) { equation in
                    InlineEquationControl(equation: equation, source: buffer.text, buffer: buffer).id("math:\(equation.id):\(buffer.text)")
                }
                if buffer.inlineMarkup.cells.filter({ $0.line == line }).count > 32 || buffer.inlineMarkup.equations.filter({ $0.line == line }).count > 4 { Text("More items remain editable in source.").font(.caption) }

            }
            ForEach(buffer.receipts(on: line)) { receipt in
                Text("Recorded output · " + (receipt.status ?? "unrecorded")).font(.caption)
                Text(receipt.command ?? "").font(.system(.caption, design: .monospaced)).textSelection(.enabled)
                let output = receipt.recorded_output ?? (receipt.transcript ?? []).filter { $0.kind == "out" || $0.kind == "err" }.compactMap(\.data).joined()
                NativeInlineTerminal(text: String(output.prefix(50_000))).frame(height: 180)
                if output.count > 50_000 { Text("Output truncated in this control.").font(.caption) }
            }
            if !buffer.receiptNotice.isEmpty { Text(buffer.receiptNotice).font(.caption) }
            if !buffer.receipts(on: line).isEmpty {
                Button("Refresh recorded output", systemImage: "arrow.clockwise") { Task { await buffer.refreshReceipts() } }
            }
            if showsSession || ordinaryLaunch || recordedFences[line] != nil || code {
            if buffer.dirty { Text("Save edited text before launching. Values belong to the source that ran.").font(.caption) }
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 86))], spacing: 5) {
                if ordinaryLaunch {
                    Button("Debug",systemImage:"play"){Task{await debug.prepare(buffer,line:line)}}.disabled(reason: debug.active ? "Stop the current debugger session first." : buffer.dirty ? "Save the current source before launching." : buffer.saving ? "Wait for this source to finish saving." : nil)
                    Button("Launch profiles",systemImage:"list.bullet"){Task{await debug.prepare(buffer,line:line,chooseProfile:true)}}.disabled(reason: debug.active ? "Stop the current debugger session first." : buffer.dirty ? "Save the current source before launching." : buffer.saving ? "Wait for this source to finish saving." : nil)
                }
                if let recordedDebug, let fence = recordedFences[line] {
                    Button("Debug recorded fence", systemImage: "play") { Task { await debug.prepareRecordedFence(buffer, source: recordedDebug, fence: fence) } }.disabled(reason: debug.active ? "Stop the current debugger session first." : nil)
                }
                if code { Button("Breakpoint", systemImage: "circle.fill") { debug.toggle(buffer, line: line) } }
                if showsSession, debug.status == "paused" {
                    Button("Continue", systemImage: "play.fill") { debug.step("continue") }.disabled(reason: !debug.canResume ? "Wait for a confirmed paused debugger session." : nil); Button("Step over", systemImage: "arrow.turn.down.right") { debug.step("over") }.disabled(reason: !debug.canInspectFrame ? "Select a frame at the current debugger stop." : nil)
                    Button("Step in", systemImage: "arrow.down") { debug.step("in") }.disabled(reason: !debug.canInspectFrame ? "Select a frame at the current debugger stop." : nil); Button("Step out", systemImage: "arrow.up") { debug.step("out") }.disabled(reason: !debug.canInspectFrame ? "Select a frame at the current debugger stop." : nil)
                    if debug.capabilities["restart_frame"] as? Bool == true {
                        Button("Restart frame", systemImage: "arrow.counterclockwise") { debug.step("drop_frame") }
                            .disabled(reason: !debug.canRestartFrame ? "Select a frame at the current debugger stop." : nil)
                            .help("Re-enter the selected function. Prior side effects remain.")
                    }
                    if debug.capabilities["step_back"] as? Bool == true { Button("Step back", systemImage: "arrow.uturn.backward") { debug.step("back") }.disabled(reason: !debug.canInspectFrame ? "Select a frame at the current debugger stop." : nil) }
                }
                if showsSession, debug.status == "running", debug.supportsPause {
                    Button(debug.pausePending ? "Pausing" : "Pause", systemImage: "pause.fill") { debug.pause() }
                        .disabled(!debug.canPause)
                }
                if showsSession, debug.supportsBreakpointMute, debug.status == "running" || debug.status == "paused" {
                    Button(debug.breakpointsMuted ? "Unmute breakpoints" : "Mute breakpoints",
                           systemImage: debug.breakpointsMuted ? "circle" : "circle.fill") { debug.toggleBreakpointMute() }
                        .disabled(!debug.canMuteBreakpoints)
                }
                if showsSession, debug.canRestart {
                    Button("Restart", systemImage: "arrow.clockwise") { debug.restart() }
                }
                if showsSession, debug.active {
                    Button(debug.attachReading == nil ? "Stop" : "Detach", systemImage: "stop.fill") { debug.stop() }
                }
            }
            if exactUTF8(debug.owner,buffer.file.path) { ForEach(debug.targets) { target in Button("Debug file \(target.path)") { Task { await debug.prepare(buffer, program: target.path) } } } }
            let availableRuns = showRunTerminal != nil && exactUTF8(debug.owner, buffer.file.path) ? debug.commandProfiles : []
            let launchChoices = debug.profiles + availableRuns
            launchSearch(runProfiles: availableRuns.count, debugProfiles: debug.profiles.count)
            if !launchChoices.isEmpty, !launchChoices.contains(where: matchesLaunchProfile) {
                Text("No matching profiles.").font(.caption)
            }
            ForEach(debug.profiles.filter(matchesLaunchProfile),id: \.exactID) { profile in
                Button {debug.launch(profile)} label:{VStack(alignment:.leading){Text(profile.actionLabel);if let notice=profile.attachNotice{Text(notice).font(.caption).fixedSize(horizontal:false,vertical:true)}}}.accessibilityLabel(profile.actionLabel+" · "+(profile.attachNotice ?? ""))
            }
            runProfiles
            if let notice=debug.attachReading{Text(notice).font(.caption).textSelection(.enabled)}
            if debug.offer != nil { Button("Install debugger", systemImage: "arrow.down.to.line") { Task { await debug.install() } } }
            if !debug.message.isEmpty { Text(debug.message).font(.caption).textSelection(.enabled) }
            ForEach(Array(debug.catalogNotices.enumerated()),id: \.offset){_,notice in Text("Launch catalog: "+notice).font(.caption).textSelection(.enabled)}
            if debug.pauseUnconfirmed {Text(debug.stackNotice).font(.caption).textSelection(.enabled);ScrollView{VStack(alignment:.leading){ForEach(Array(debug.frames.enumerated()),id: \.offset){_,frame in Text("Historical frame: \(frame["name"] as? String ?? "Frame")").font(.caption).textSelection(.enabled)}}}.frame(maxHeight:100)}
            if !debug.breakpointNotice.isEmpty {Text(debug.breakpointNotice).font(.caption).textSelection(.enabled)}
            let retained=debug.retainedBreakpointReading(buffer.file.path),readingPage=max(0,min(breakpointPage,max(0,(retained.count-1)/64)))
            if !retained.isEmpty {Text("Retained breakpoint intentions · \(retained.count)").font(.caption);Text("Readonly wishes for earlier source; no coordinates are applied. Latest 4096 historical wishes per path remain in memory.").font(.caption)
                if retained.count>64 {HStack{Button("Previous intentions"){breakpointPage=readingPage-1}.disabled(reason: readingPage==0 ? "You’re on the first page." : nil);Text("\(readingPage+1) / \((retained.count+63)/64)").font(.caption);Button("Next intentions"){breakpointPage=readingPage+1}.disabled(reason: (readingPage+1)*64>=retained.count ? "You’re on the last page." : nil)}}
                ForEach(Array(retained.dropFirst(readingPage*64).prefix(64).enumerated()),id: \.offset){_,reading in Text(reading).font(.caption).textSelection(.enabled)}
            }
            if showsSession, code, debug.capabilities["conditional_breakpoints"] as? Bool == true {
                TextField("Breakpoint condition", text: $condition)
                Button("Apply condition", systemImage: "checkmark") { debug.toggle(buffer, line: line, condition: condition) }
            }
            if code {
                let mark = debug.breakpointMarkers(buffer).first { ($0["line"] as? Int) == line }
                if let mark {
                    let enabled = mark["enabled"] as? Bool != false
                    Button(enabled ? "Disable breakpoint" : "Enable breakpoint") {
                        debug.toggle(buffer, line: line, enabled: !enabled)
                    }
                }
                if showsSession, debug.capabilities["hit_conditional_breakpoints"] as? Bool == true {
                    let active = mark?["hit_condition"] as? String
                    let value = sourceHitCondition ?? active ?? ""
                    TextField("Breakpoint hit condition", text: Binding(
                        get: { sourceHitCondition ?? active ?? "" }, set: { sourceHitCondition = $0 }
                    ))
                    Button("Apply hit condition") { debug.toggle(buffer, line: line, hitCondition: value) }
                        .disabled(value.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty && active == nil)
                        .onChange(of: active) { _, _ in sourceHitCondition = nil }
                }
                if showsSession, debug.capabilities["log_points"] as? Bool == true {
                    let active = mark?["log_message"] as? String
                    let value = sourceLogMessage ?? active ?? ""
                    TextField("Breakpoint log message", text: Binding(
                        get: { sourceLogMessage ?? active ?? "" }, set: { sourceLogMessage = $0 }
                    ))
                    Button("Apply log message") { debug.toggle(buffer, line: line, logMessage: value) }
                        .disabled(value.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty && active == nil)
                        .onChange(of: active) { _, _ in sourceLogMessage = nil }
                }
            }
            if showsSession, !debug.exceptionFilterChoices.isEmpty {
                Text("Break on exceptions").font(.caption)
                ForEach(Array(debug.exceptionFilterChoices.enumerated()), id: \.offset) { _, filter in
                    let active = debug.exceptionConditions[filter.id]
                    let draft = exceptionConditionDrafts[filter.id] ?? active ?? ""
                    Toggle(filter.label, isOn: Binding(
                        get: { debug.activeExceptionFilters?.contains(filter.id) == true },
                        set: { _ in debug.toggleExceptionFilter(filter.id) }
                    )).disabled(debug.exceptionFiltersPending || active != nil)
                    if debug.supportsExceptionConditions {
                        DisclosureGroup(active == nil ? "Add \(filter.label) condition" : "\(filter.label) · conditional") {
                            TextField("\(filter.label) condition", text: Binding(
                                get: { exceptionConditionDrafts[filter.id] ?? active ?? "" },
                                set: { exceptionConditionDrafts[filter.id] = String($0.prefix(4096)) }
                            )).disabled(debug.exceptionFiltersPending)
                            Button("Apply condition") { debug.setExceptionCondition(filter.id, condition: draft) }
                                .disabled(debug.exceptionFiltersPending || draft.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
                            if active != nil {
                                Button("Remove condition") { debug.setExceptionCondition(filter.id, condition: "") }
                                    .disabled(debug.exceptionFiltersPending)
                            }
                        }
                        .onChange(of: active) { _, _ in exceptionConditionDrafts[filter.id] = nil }
                        .onChange(of: debug.sessionID) { _, _ in exceptionConditionDrafts[filter.id] = nil }
                    }
                }
                if !debug.exceptionFilterNotice.isEmpty {
                    Text(debug.exceptionFilterNotice).font(.caption).textSelection(.enabled)
                }
            }
            if showsSession, debug.supportsModules {
                Button(debug.modulesPending ? "Reading modules…" : debug.moduleInventory == nil ? "Loaded modules" : "Refresh modules") {
                    if debug.moduleInventory == nil { modulePage = 0 }
                    debug.readModules()
                }.disabled(debug.modulesPending)
                if !debug.modulesNotice.isEmpty { Text(debug.modulesNotice).font(.caption).textSelection(.enabled) }
                if let inventory = debug.moduleInventory {
                    let lastPage = max(0, inventory.modules.count - 1) / 32
                    let current = min(modulePage, lastPage)
                    Text("\(inventory.modules.count) modules · " +
                         (inventory.snapshot ? "adapter snapshot" : "adapter events") +
                         (inventory.truncated ? " · truncated" : "")).font(.caption)
                    if lastPage > 0 {
                        HStack {
                            Button("Previous") { modulePage = current - 1 }.disabled(current == 0)
                            Text("\(current + 1) / \(lastPage + 1)").font(.caption)
                            Button("Next") { modulePage = current + 1 }.disabled(current == lastPage)
                        }
                    }
                    ForEach(Array(inventory.modules.dropFirst(current * 32).prefix(32).enumerated()), id: \.offset) { _, module in
                        Text(([module.name] + module.details).joined(separator: " · ")).font(.caption).textSelection(.enabled)
                    }
                }
            }
            if showsSession, debug.supportsFunctionBreakpoints {
                let name = functionName.trimmingCharacters(in: .whitespacesAndNewlines)
                let supportsCondition = debug.capabilities["conditional_breakpoints"] as? Bool == true
                let supportsHit = debug.capabilities["hit_conditional_breakpoints"] as? Bool == true
                let condition = supportsCondition ? functionCondition.trimmingCharacters(in: .whitespacesAndNewlines) : ""
                let hit = supportsHit ? functionHit.trimmingCharacters(in: .whitespacesAndNewlines) : ""
                let entries = debug.functionBreakpoints
                let updating = entries.contains { exactUTF8($0.name, name) }
                TextField("Function name", text: $functionName)
                if supportsCondition { TextField("Condition", text: $functionCondition) }
                if supportsHit { TextField("Hit condition", text: $functionHit) }
                Button(updating ? "Update function breakpoint" : "Add function breakpoint") {
                    let entry = NativeFunctionBreakpoint(name: name, condition: condition.isEmpty ? nil : condition,
                                                         hitCondition: hit.isEmpty ? nil : hit)
                    debug.replaceFunctionBreakpoints(updating
                        ? entries.map { exactUTF8($0.name, name) ? entry : $0 } : entries + [entry])
                    functionName = ""; functionCondition = ""; functionHit = ""
                }.disabled(reason: debug.functionBreakpointsPending ? "Wait for the current breakpoint request." :
                    name.isEmpty || name.utf8.count > 512 ? "Enter a function name up to 512 bytes." :
                    condition.utf8.count > 4096 || hit.utf8.count > 4096 ? "Use conditions up to 4 KiB." :
                    !updating && entries.count >= 128 ? "Remove a function breakpoint before adding another." : nil)
                ForEach(entries, id: \.name) { held in
                    Text(held.name + (held.condition.map { " if " + $0 } ?? "") + (held.hitCondition.map { " hit " + $0 } ?? ""))
                    Button("Edit function breakpoint \(held.name)") {
                        functionName = held.name
                        functionCondition = held.condition ?? ""
                        functionHit = held.hitCondition ?? ""
                    }.disabled(debug.functionBreakpointsPending)
                    Button("Remove function breakpoint \(held.name)") {
                        debug.replaceFunctionBreakpoints(entries.filter { !exactUTF8($0.name, held.name) })
                    }.disabled(reason: debug.functionBreakpointsPending ? "Wait for the current breakpoint request." : nil)
                }
            }
            NativeAdapterSourceView(debug:debug,inspection:adapterInspection)
            if showsSession, debug.status == "paused" {
                threadControls
                if debug.canReadDisassembly {
                    Button(debug.disassemblyPending ? "Reading instructions…" : "Read disassembly") {
                        debug.readDisassembly()
                    }.disabled(debug.disassemblyPending)
                    if !debug.disassemblyNotice.isEmpty {
                        Text(debug.disassemblyNotice).font(.caption).textSelection(.enabled)
                    }
                    if let rows = debug.disassembly {
                        Text(rows.isEmpty ? "No instructions reported." : rows.joined(separator: "\n"))
                            .font(.system(.caption, design: .monospaced)).textSelection(.enabled)
                    }
                }
                if debug.canReadException {
                    Button(debug.exceptionPending ? "Reading exception…" : "Read exception details") {
                        debug.readExceptionDetails()
                    }.disabled(debug.exceptionPending)
                    if !debug.exceptionNotice.isEmpty { Text(debug.exceptionNotice).font(.caption).textSelection(.enabled) }
                    if let details = debug.exceptionDetails {
                        VStack(alignment: .leading) {
                            Text(details.type_name ?? details.id).font(.headline)
                            if let message = details.message ?? details.description { Text(message) }
                            Text("Break mode \(details.break_mode)").font(.caption)
                            if let trace = details.stack_trace { Text(trace).font(.system(.caption, design: .monospaced)) }
                        }.textSelection(.enabled)
                    }
                }
                if debug.capabilities["step_in_targets"] as? Bool == true {
                    Button(debug.smartStepPending ? "Reading calls…" : "Smart Step Into") { debug.readSmartStep() }
                        .disabled(reason: !debug.canSmartStep ? "Select a current stopped frame." :
                            debug.smartStepPending ? "Wait for the adapter to report its calls." : nil)
                    if let targets = debug.smartStepTargets {
                        if targets.isEmpty { Text("No calls reported for this frame.").font(.caption) }
                        ForEach(targets) { target in
                            Button(target.label) { debug.chooseSmartStep(target) }
                                .disabled(reason: !debug.canSmartStep ? "Read calls from the current stopped frame." : nil)
                        }
                    }
                }
                if debug.capabilities["force_step_over"] as? Bool == true {
                    Button("Force step over") { debug.step("force_over") }
                        .disabled(reason: !debug.canInspectFrame ? "Select a frame at the current debugger stop." : nil)
                }
                if debug.capabilities["run_to"] as? Bool == true {
                    Button("Run to cursor") {
                        let caretLine = languagePosition(buffer.text, buffer.selection.location)["line"] ?? 0
                        debug.moveToSource(buffer, line: caretLine, how: "run_to")
                    }.disabled(reason: !debug.canMoveToSource(buffer, how: "run_to")
                        ? "Select a line in saved source at a current debugger stop." : nil)
                }
                if debug.capabilities["force_run_to"] as? Bool == true {
                    Button("Force run to cursor") {
                        let caretLine = languagePosition(buffer.text, buffer.selection.location)["line"] ?? 0
                        debug.moveToSource(buffer, line: caretLine, how: "run_to", force: true)
                    }.disabled(reason: !debug.canMoveToSource(buffer, how: "run_to")
                        ? "Select a line in saved source at a current debugger stop." : nil)
                }
                HStack {Button("Run to this source line"){debug.moveToSource(buffer,line:line,how:"run_to")}.disabled(reason: !debug.canMoveToSource(buffer,how:"run_to") ? "Select a line in saved source at a current stop with Run to Line support." : nil);Button("Move instruction pointer here"){debug.moveToSource(buffer,line:line,how:"jump")}.disabled(reason: !debug.canMoveToSource(buffer,how:"jump") ? "Select a line in saved source at a current stop with instruction movement support." : nil)}
                Text("Position movement requires unchanged captured primary source; instruction-pointer movement also requires adapter goto-target support.").font(.caption)
                Text("Source positions compare captured launch/construction text; loaded runtime inputs are not frozen or proven by those captures.").font(.caption)
                let frameSnapshot=debug.frameSnapshot
                if !debug.stackNotice.isEmpty {Text(debug.stackNotice).font(.caption).textSelection(.enabled)}
                if !debug.sourceReferenceNotice.isEmpty {Text(debug.sourceReferenceNotice).font(.caption).textSelection(.enabled)}
                Button(debug.frameBusy ? "Reading frame variables…":"Read selected-frame variables"){debug.readFrameLocals()}.disabled(reason: !debug.canReadFrameLocals ? "Select a current paused frame to read its local variables." : nil)
                if !debug.frameNotice.isEmpty {Text(debug.frameNotice).font(.caption).textSelection(.enabled)}
                TextField("Expression", text: Binding(get: { expression }, set: {
                    debug.retireExpressionSuggestions()
                    expression = $0
                })).onDisappear { debug.retireExpressionSuggestions() }
                if debug.canSuggestExpressions {
                    Button(debug.expressionSuggestionsPending ? "Reading suggestions…" : "Suggest") {
                        debug.suggestExpression(expression)
                    }.disabled(debug.expressionSuggestionsPending)
                    if !debug.expressionSuggestionsNotice.isEmpty {
                        Text(debug.expressionSuggestionsNotice).font(.caption).textSelection(.enabled)
                    }
                    if let options = debug.expressionSuggestions, debug.expressionSuggestionDraft == expression {
                        if options.isEmpty { Text("No expression suggestions.").font(.caption) }
                        ForEach(Array(options.enumerated()), id: \.offset) { _, option in
                            if let replacement = option.applying(to: expression) {
                                Button(option.label) {
                                    expression = replacement
                                    debug.retireExpressionSuggestions()
                                }
                            }
                        }
                    }
                }
                HStack { Button("Evaluate", systemImage: "equal") { debug.evaluate(expression) }.disabled(reason: !debug.canEvaluate ? "Select a frame at the current debugger stop." : expression.isEmpty ? "Enter an expression to evaluate." : nil); Button("Watch", systemImage: "eye") { debug.evaluate(expression, watch: true) }.disabled(reason: !debug.canEvaluate ? "Select a frame at the current debugger stop." : expression.isEmpty ? "Enter an expression to evaluate." : nil) }
                if debug.canSetExpression {
                    if expressionAssignment {
                        TextField("New value", text: $expressionValue)
                        HStack {
                            Button("Set expression value") { debug.setExpression(expression, value: expressionValue) }
                                .disabled(debug.variableEditPending || expression.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
                            Button("Cancel") { expressionAssignment = false }
                        }
                    } else {
                        Button("Set expression value…") { expressionAssignment = true; expressionValue = "" }
                            .disabled(debug.variableEditPending || expression.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
                    }
                }
                if !debug.evaluationNotice.isEmpty {Text(debug.evaluationNotice).font(.caption).textSelection(.enabled)}
                ScrollView {
                    VStack(alignment: .leading, spacing: 4) {
                        ForEach(Array(debug.frames.enumerated()), id: \.offset) { _, frame in Button(frame["name"] as? String ?? "Frame") { debug.select(frame,snapshot:frameSnapshot) }.disabled(reason: !debug.canInspectFrame ? "Select a frame at the current debugger stop." : nil) }
                        ForEach(debug.visibleVariableRows) { row in
                            VStack(alignment:.leading,spacing:2) {
                                HStack {if row.reference>0 {Button(row.expanded ? "−":"+"){debug.toggleVariable(row.id)}.accessibilityLabel("\(row.expanded ? "Collapse":"Expand") variable \(row.name)").disabled(reason: !debug.canInspectFrame ? "Select a frame at the current debugger stop." : nil)};Text("\(row.name) = \(row.value)").textSelection(.enabled)}
                                if row.writableContainer != nil, debug.capabilities["set_variable"] as? Bool == true {
                                    if editingVariable == row.id {
                                        TextField("New value for \(row.name)", text: $variableDraft)
                                        HStack {
                                            Button("Set value") { debug.editVariable(row.id, value: variableDraft) }
                                                .disabled(debug.variableEditPending || !debug.canInspectFrame)
                                            Button("Cancel") { editingVariable = nil }
                                        }
                                    } else {
                                        Button("Edit \(row.name)") { editingVariable = row.id; variableDraft = row.value }
                                            .disabled(debug.variableEditPending || !debug.canInspectFrame)
                                    }
                                }
                                if row.pending {Text("Reading child variables…").font(.caption)}
                                if !row.notice.isEmpty {Text(row.notice).font(.caption);if row.retryable {Button("Retry expansion"){debug.readChildren(row.id)}.accessibilityLabel("Retry expansion of \(row.name)").disabled(reason: !debug.canInspectFrame ? "Select a frame at the current debugger stop." : nil)}}
                            }.padding(.leading,CGFloat(row.depth)*10)
                        }
                        ForEach(debug.values.readings) { reading in HStack { Text("\(reading.expression) = \(reading.value)"); if debug.isWatched(reading.expression) { Button("×") { debug.removeWatch(reading.expression) }.accessibilityLabel("Remove watch \(reading.expression)") } } }
                    }
                }.frame(maxHeight: 180)
            }
            }
        }
    }
}
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

## Offer language suggestions at the Mac caret

Both Mac surfaces feed the same controller with their native caret geometry.
Observe the committed effect of a key before looking up the new draft. This
keeps composition, ordinary movement and programmatic edits out of the automatic
trigger. While the list is open, its navigation keys belong to the list and
the editor stays first responder. The popup sits over the clip view. Scrolling
repositions or hides it without changing the editor viewport.

A completion choice still resolves through the producing provider and the
existing draft-history checks. Retire a reply when its source, selection,
provider, focus or popup request changes. Keep signature help in its own
presentation so an opening parenthesis can show its arguments.

A deferred documentation reply belongs to one selected row in one AppKit
popup. Cancel the old preview when selection changes or the popup closes.
Only the current row's documentation affects the popup's height. A preview
reads the held provider item and leaves the independently guarded acceptance
path intact.

Symbol documentation uses the caret popup's native anchor and viewport.
Completion rows show symbol roles and the provider’s signature as presentation only. The original label and retained identity remain the acceptance input. Mouse movement waits over a source glyph before querying its position.
Keyboard invocation uses the existing caret. A moved pointer, selection,
source or provider retires the pending reading without changing the editor.

<ui:copy id="simple-mac-caret-language">
#if os(macOS)
/// The provider and guarded edits are shared by both Mac editor surfaces.
@MainActor final class MacCaretLanguage: NSObject {
    private weak var buffer: DocumentBuffer?
    private weak var input: (NSView & NSTextInputClient)?
    private weak var scroll: NSScrollView?
    private var monitor: Any?
    private let pointerTrackingID = UUID()
    private var observers: [NSObjectProtocol] = []
    private var work: Task<Void, Never>?
    private var callWork: Task<Void, Never>?
    private var documentationWork: Task<Void, Never>?
    private var resolvedDocumentation: String?
    private var symbolAnchor: NSRange?
    private var pointerDocumentation = false
    private(set) var symbolText: String?
    private var request = UUID()
    private var accepting = false
    private var heldPunctuation: (String, NativeCompletion)?
    private(set) var offers: [NativeCompletion] = []
    private(set) var selected = 0
    private(set) var hint: String?
    private(set) var signature: NativeParameterHint?
    private var offering = false
    private var showingSignature = false
    private var host: NSHostingView<AnyView>?
    private let fetch: (([String: Any]) async throws -> Any)?
    private var pending: Input?
    private struct Input {
        var token: UUID
        var text: String
        var revision: UUID
        var selection: NSRange
        var deleting: Bool
    }

    init(buffer: DocumentBuffer, input: NSView & NSTextInputClient, scroll: NSScrollView,
         fetch: (([String: Any]) async throws -> Any)? = nil) {
        self.fetch = fetch
        self.buffer = buffer
        self.input = input
        self.scroll = scroll
        super.init()
        buffer.showCaretCompletions = { [weak self] in self?.invoke(signature: false) ?? false }
        buffer.showCaretSignature = { [weak self] in self?.invoke(signature: true) ?? false }
        buffer.showCaretDocumentation = { [weak self] in self?.invokeDocumentation() ?? false }
        buffer.caretLanguageChanged = { [weak self] in self?.sourceOrSelectionChanged() }
        buffer.hasSourceKeyboardFocus = { [weak self] in self?.focused == true }
        monitor = NSEvent.addLocalMonitorForEvents(matching: [.keyDown, .leftMouseDown, .rightMouseDown]) { [weak self] event in
            self?.route(event) == true ? nil : event
        }
        let tracking = NSTrackingArea(rect: .zero, options: [.activeInKeyWindow, .inVisibleRect, .mouseMoved, .mouseEnteredAndExited],
                                      owner: self, userInfo: ["hickorySymbolTracking": pointerTrackingID])
        input.addTrackingArea(tracking)
        scroll.contentView.postsFrameChangedNotifications = true
        for notification in [NSView.boundsDidChangeNotification, NSView.frameDidChangeNotification] {
            observers.append(NotificationCenter.default.addObserver(forName: notification, object: scroll.contentView, queue: .main) { [weak self] _ in
                MainActor.assumeIsolated { if let self, self.host?.superview != nil { self.render() } }
            })
        }
        observers.append(NotificationCenter.default.addObserver(forName: NSWindow.didResignKeyNotification, object: nil, queue: .main) { [weak self] note in
            MainActor.assumeIsolated {
                if let self, note.object as? NSWindow === self.input?.window {
                    self.restoreHeldPunctuation()
                    self.dismiss()
                }
            }
        })
    }

    deinit {
        work?.cancel()
        callWork?.cancel()
        documentationWork?.cancel()
        if let input {
            let trackingID = pointerTrackingID
            DispatchQueue.main.async { [weak input] in
                guard let input, let area = input.trackingAreas.first(where: {
                    $0.userInfo?["hickorySymbolTracking"] as? UUID == trackingID
                }) else { return }
                input.removeTrackingArea(area)
            }
        }
        if let monitor { NSEvent.removeMonitor(monitor) }
        for observer in observers { NotificationCenter.default.removeObserver(observer) }
    }

    private var focused: Bool {
        guard let input, let window = input.window else { return false }
        return window.firstResponder === input && !input.hasMarkedText()
    }

    private func invoke(signature: Bool) -> Bool {
        guard let buffer, let input, let window = input.window, buffer.language != nil else { return false }
        if window.firstResponder !== input { window.makeFirstResponder(input) }
        if signature { signatureHelp(explicit: true) } else { complete(explicit: true) }
        return true
    }

    private func invokeDocumentation() -> Bool {
        guard let buffer, let input, input.window != nil, buffer.language != nil, !input.hasMarkedText() else { return false }
        restoreHeldPunctuation()
        showSymbolDocumentation(at: NSRange(location: buffer.selection.location, length: 0), pointer: false)
        return true
    }

    @objc(mouseEntered:) func mouseEntered(with event: NSEvent) { mouseMoved(with: event) }

    @objc(mouseMoved:) func mouseMoved(with event: NSEvent) {
        guard !offering, !showingSignature, !accepting, pointerDocumentation || symbolAnchor == nil,
              let input, let window = input.window, event.window === window, !input.hasMarkedText() else { return }
        let screen = window.convertPoint(toScreen: event.locationInWindow)
        guard input.visibleRect.contains(input.convert(event.locationInWindow, from: nil)) else { return }
        let point = input.characterIndex(for: screen)
        guard point != NSNotFound, point >= 0 else { if pointerDocumentation { dismiss() }; return }
        let candidates = point == 0 ? [0] : [point, point - 1]
        let target = candidates.lazy.map { NSRange(location: $0, length: 1) }.first { range in
            guard let glyph = input.attributedSubstring(forProposedRange: range, actualRange: nil)?.string,
                  glyph.unicodeScalars.contains(where: { CharacterSet.alphanumerics.contains($0) || $0 == "_" || $0 == "$" }) else { return false }
            return input.firstRect(forCharacterRange: range, actualRange: nil).contains(screen)
        }
        guard let target else { if pointerDocumentation { dismiss() }; return }
        if target != symbolAnchor { showSymbolDocumentation(at: target, pointer: true) }
    }

    @objc(mouseExited:) func mouseExited(with event: NSEvent) {
        if pointerDocumentation { dismiss() }
    }

    private func showSymbolDocumentation(at anchor: NSRange, pointer: Bool) {
        guard let buffer, let language = buffer.language else { return }
        dismiss()
        symbolAnchor = anchor
        pointerDocumentation = pointer
        let ticket = request
        let revision = buffer.sourceEditIdentity, selection = buffer.selectionIdentity
        if !pointer { symbolText = "Finding symbol documentation…"; render() }
        work = Task { [weak self, weak buffer, weak language] in
            if pointer {
                do { try await Task.sleep(for: .milliseconds(350)) } catch { return }
            }
            guard let buffer, let language, self?.request == ticket else { return }
            let result = await language.symbolDocumentation(at: anchor.location)
            guard !Task.isCancelled, let self, self.request == ticket, buffer.language === language,
                  buffer.sourceEditIdentity == revision, buffer.selectionIdentity == selection,
                  self.input?.window != nil, self.input?.hasMarkedText() == false else { return }
            if pointer && result == nil { self.dismiss(); return }
            self.symbolText = result ?? "No documentation at this position"
            self.render()
        }
    }

    func sourceOrSelectionChanged() {
        if pending == nil && !accepting { dismiss() }
    }

    func dismiss() {
        let cancelAcceptance = accepting
        accepting = false
        request = UUID()
        work?.cancel()
        work = nil
        callWork?.cancel()
        callWork = nil
        documentationWork?.cancel()
        documentationWork = nil
        resolvedDocumentation = nil
        symbolAnchor = nil
        pointerDocumentation = false
        symbolText = nil
        pending = nil
        heldPunctuation = nil
        offering = false
        showingSignature = false
        offers = []
        hint = nil
        signature = nil
        host?.removeFromSuperview()
        if cancelAcceptance { buffer?.language?.cancelCompletion() }
    }

    private func restoreHeldPunctuation() {
        guard let (character, offer) = heldPunctuation else { return }
        dismiss()
        guard focused, let buffer, !buffer.readOnly, !buffer.saving, !buffer.resourceDeleted,
              buffer.sourceEditIdentity == offer.sourceIdentity, buffer.selectionIdentity == offer.selectionIdentity else { return }
        input?.insertText(character, replacementRange: offer.selection)
    }

    func route(_ event: NSEvent) -> Bool {
        guard let input, event.window === input.window else { return false }
        if event.type != .keyDown {
            if let host, !host.isHidden,
               host.bounds.contains(host.convert(event.locationInWindow, from: nil)) { return false }
            restoreHeldPunctuation()
            dismiss()
            return false
        }
        if let pending { finishInput(pending.token) }
        guard focused, let buffer else { dismiss(); return false }
        let modifiers = event.modifierFlags.intersection([.command, .control, .option, .shift])
        let key = event.keyCode
        if modifiers == [.command, .option], key == 125 || key == 126,
           buffer.language?.moveOccurrence(forward: key == 125) == true { return true }
        if modifiers.isEmpty && key == 53 && (offering || showingSignature || accepting || symbolAnchor != nil) {
            restoreHeldPunctuation()
            dismiss()
            return true
        }
        restoreHeldPunctuation()
        let value = event.characters ?? ""
        if modifiers.subtracting(.shift).isEmpty, offering, host?.isHidden == false,
           offers.indices.contains(selected), buffer.selection.length == 0, buffer.multiRanges.count < 2,
           value.unicodeScalars.count == 1,
           let scalar = value.unicodeScalars.first,
           CharacterSet.punctuationCharacters.contains(scalar) || CharacterSet.symbols.contains(scalar),
           (offers[selected].original?["commitCharacters"] as? [String])?.contains(value) == true,
           accept(selected, punctuation: value) { return true }
        if modifiers.isEmpty && offering && !offers.isEmpty && host?.isHidden == false {
            switch key {
            case 125, 126:
                let next = (selected + (key == 125 ? 1 : -1) + offers.count) % offers.count
                if next != selected {
                    selected = next
                    requestSelectedDocumentation()
                    render()
                }
                return true
            case 36, 48, 76:
                accept(selected, insertAtCaret: key != 48)
                return true
            default: break
            }
        }

        let deleting = key == 51 && modifiers.isEmpty && (offering || showingSignature)
        let trigger = buffer.language?.completionTriggers.contains(value) == true || value == "."
        let inserts = trigger || (!value.isEmpty && value.unicodeScalars.allSatisfy {
            CharacterSet.alphanumerics.contains($0) || CharacterSet.nonBaseCharacters.contains($0) || "_.(,) ".unicodeScalars.contains($0)
        })
        guard modifiers.subtracting(.shift).isEmpty, deleting || inserts,
              !buffer.readOnly, buffer.selection.length == 0,
              buffer.multiRanges.count < 2,
              buffer.language != nil else {
            dismiss()
            return false
        }
        let token = UUID()
        pending = Input(token: token, text: value, revision: buffer.sourceEditIdentity,
                        selection: buffer.selection, deleting: deleting)
        DispatchQueue.main.async { [weak self] in self?.finishInput(token) }
        return false
    }

    private func finishInput(_ token: UUID) {
        guard let edit = pending, edit.token == token else { return }
        pending = nil
        guard focused, let buffer, buffer.sourceEditIdentity != edit.revision,
              buffer.selection.length == 0 else { dismiss(); return }
        let caret = buffer.selection.location
        if edit.deleting {
            guard caret < edit.selection.location else { dismiss(); return }
        } else {
            let span = NSRange(location: edit.selection.location, length: edit.text.utf16.count)
            guard caret == NSMaxRange(span),
                  input?.attributedSubstring(forProposedRange: span, actualRange: nil)?.string == edit.text else {
                dismiss()
                return
            }
        }
        switch (edit.deleting, edit.text) {
        case (false, "."): complete(explicit: false, trigger: ".")
        case (false, "("): signatureHelp(explicit: false)
        case (false, ")"):
            if showingSignature { signatureHelp(explicit: false) } else { dismiss() }
        case (false, ",") where showingSignature: signatureHelp(explicit: false)
        case (false, ", "), (false, ","), (false, " "):
            if showingSignature { signatureHelp(explicit: false) } else { dismiss() }
        default:
            let trigger = buffer.language?.completionTriggers.contains(edit.text) == true ? edit.text : nil
            if !edit.deleting || offering { complete(explicit: false, trigger: trigger) }
            else if showingSignature { signatureHelp(explicit: false) }
        }
    }

    func complete(explicit: Bool, trigger: String? = nil) {
        guard focused, let buffer, let language = buffer.language,
              !buffer.readOnly, !buffer.saving, !buffer.resourceDeleted else { dismiss(); return }
        let hadList = offering && host?.superview != nil
        let insideCall = showingSignature
        dismiss()
        offering = true
        if insideCall { refreshSignature(explicit: false) }
        let ticket = request
        let selection = buffer.selectionIdentity
        let revision = buffer.sourceEditIdentity
        if explicit || hadList {
            hint = "Finding completions…"
            render()
        }
        work = Task { [weak self, weak buffer, weak language, fetch] in
            guard let buffer, let language else { return }
            let result = await language.complete(fetch: fetch, atCaret: true, trigger: trigger)
            guard let self, self.request == ticket, self.focused,
                  buffer.language === language, buffer.sourceEditIdentity == revision,
                  buffer.selectionIdentity == selection, !buffer.readOnly,
                  !buffer.saving, !buffer.resourceDeleted else { return }
            self.offers = result ?? []
            self.selected = 0
            if self.offers.isEmpty && !explicit && !self.showingSignature { self.dismiss(); return }
            self.hint = self.offers.isEmpty ? language.caretCompletionMessage : nil
            self.requestSelectedDocumentation()
            self.render()
        }
    }

    var selectedDocumentation: String? {
        guard let buffer, offers.indices.contains(selected) else { return nil }
        let offer = offers[selected]
        guard offer.sourceIdentity == buffer.sourceEditIdentity,
              offer.selectionIdentity == buffer.selectionIdentity else { return nil }
        return offer.documentation ?? resolvedDocumentation
    }

    private func requestSelectedDocumentation() {
        documentationWork?.cancel()
        documentationWork = nil
        resolvedDocumentation = nil
        guard let buffer, let language = buffer.language, offers.indices.contains(selected) else { return }
        let offer = offers[selected]
        guard offer.documentation == nil, offer.canResolveDocumentation else { return }
        let ticket = request
        let row = selected
        documentationWork = Task { [weak self, weak buffer, weak language] in
            do { try await Task.sleep(for: .milliseconds(120)) } catch { return }
            guard self?.request == ticket, self?.selected == row, let language,
                  let documentation = await language.resolveCompletionDocumentation(offer),
                  !Task.isCancelled, let self, let buffer, self.request == ticket,
                  self.selected == row, self.focused, buffer.language === language,
                  offer.sourceIdentity == buffer.sourceEditIdentity,
                  offer.selectionIdentity == buffer.selectionIdentity else { return }
            self.resolvedDocumentation = documentation
            self.render()
        }
    }

    func signatureHelp(explicit: Bool) {
        dismiss()
        refreshSignature(explicit: explicit)
    }

    private func refreshSignature(explicit: Bool) {
        guard focused, let buffer, let language = buffer.language else { return }
        callWork?.cancel()
        showingSignature = true
        let ticket = request
        let revision = buffer.sourceEditIdentity
        let selection = buffer.selectionIdentity
        callWork = Task { [weak self, weak buffer, weak language] in
            guard let buffer, let language else { return }
            let result = await language.caretSignature()
            guard !Task.isCancelled, let self, self.request == ticket, self.focused, buffer.language === language,
                  buffer.sourceEditIdentity == revision, buffer.selectionIdentity == selection else { return }
            self.signature = result
            if !self.offering {
                if result == nil && !explicit { self.dismiss(); return }
                self.hint = result == nil ? "No parameter hints here" : nil
            } else if result == nil {
                self.showingSignature = false
            }
            self.render()
        }
    }

    @discardableResult private func accept(_ index: Int, insertAtCaret: Bool = true, punctuation: String? = nil) -> Bool {
        guard !accepting, let buffer, let language = buffer.language, offers.indices.contains(index),
              !buffer.readOnly, !buffer.saving, !buffer.resourceDeleted else { return false }
        let offer = offers[index]
        guard offer.sourceIdentity == buffer.sourceEditIdentity,
              offer.selectionIdentity == buffer.selectionIdentity else { dismiss(); return false }
        dismiss()
        accepting = true
        if let punctuation { heldPunctuation = (punctuation, offer) }
        let ticket = request
        work = Task { [weak self, weak language] in
            guard !Task.isCancelled, let self, let language, self.request == ticket, self.focused else { return }
            let applied = await language.accept(offer, insertAtCaret: insertAtCaret, punctuation: punctuation)
            guard self.request == ticket else { return }
            self.accepting = false
            if applied {
                self.heldPunctuation = nil
                if let punctuation, language.completionTriggers.contains(punctuation) || punctuation == "." {
                    self.complete(explicit: false, trigger: punctuation)
                    self.refreshSignature(explicit: false)
                } else {
                    self.signatureHelp(explicit: false)
                }
            } else if punctuation != nil {
                self.restoreHeldPunctuation()
            } else if self.focused {
                self.offering = true
                self.hint = language.completionNotice.isEmpty ? "Completion unavailable" : language.completionNotice
                self.render()
            }
        }
        return true
    }

    private func render() {
        guard let scroll else { return }
        let host = host ?? NSHostingView(rootView: AnyView(EmptyView()))
        self.host = host
        host.sizingOptions = []
        if host.superview == nil { scroll.addSubview(host, positioned: .above, relativeTo: scroll.contentView) }
        guard let frame = popupFrame() else { host.isHidden = true; return }
        if let symbolText {
            host.rootView = AnyView(
                ScrollView {
                    Text(symbolText).font(.callout)
                        .frame(maxWidth: .infinity, alignment: .leading).padding(8)
                }
                .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
                .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 7))
                .overlay { RoundedRectangle(cornerRadius: 7).strokeBorder(Color(nsColor: .separatorColor)).allowsHitTesting(false) }
                .accessibilityElement(children: .contain).accessibilityLabel("Symbol documentation")
            )
            host.frame = frame
            host.isHidden = false
            return
        }
        let highlighted = selected
        let documentation = selectedDocumentation
        let reserved = (documentation?.isEmpty == false ? 42 : 0) + (signature == nil ? 0 : 48)
        let visibleRows = max(1, (Int(frame.height) - 6 - reserved) / 24)
        let start = max(0, highlighted - visibleRows + 1)
        let rows = Array(offers.enumerated().dropFirst(start).prefix(visibleRows))
        let choose: (Int) -> Void = { [weak self] in _ = self?.accept($0) }
        host.rootView = AnyView(
            VStack(alignment: .leading, spacing: 0) {
                if let signature {
                    Text(signatureText(signature)).font(.system(.callout, design: .monospaced)).lineLimit(3)
                        .padding(7).frame(maxWidth: .infinity, alignment: .leading)
                } else if let hint {
                    Text(hint).font(.callout).lineLimit(2)
                        .padding(7).frame(maxWidth: .infinity, alignment: .leading)
                }
                ForEach(rows, id: \.offset) { row in
                    Button { choose(row.offset) } label: {
                        HStack(spacing: 8) {
                            Text(row.element.displayLabel).font(.system(.body, design: .monospaced)).foregroundStyle(completionColor(row.element.kindRole))
                            Spacer(minLength: 4)
                            if row.element.detail != "Language server" {
                                Text(row.element.displayDetail).font(.caption).foregroundStyle(.secondary).help(row.element.displayDetail)
                            }
                        }
                        .lineLimit(1).padding(.horizontal, 7).frame(height: 24)
                        .contentShape(Rectangle())
                        .background(row.offset == highlighted ? Color.accentColor.opacity(0.22) : .clear)
                    }
                    .buttonStyle(.plain).focusable(false)
                    .accessibilityAddTraits(row.offset == highlighted ? .isSelected : [])
                }
                if let documentation, !documentation.isEmpty {
                    Text(documentation).font(.caption).lineLimit(2)
                        .padding(.horizontal, 7).frame(height: 42, alignment: .leading)
                }
            }
            .padding(3)
            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
            .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 7))
            .overlay { RoundedRectangle(cornerRadius: 7).strokeBorder(Color(nsColor: .separatorColor), lineWidth: 1).allowsHitTesting(false) }
            .accessibilityElement(children: .contain)
            .accessibilityLabel(showingSignature ? "Parameter hints" : "Completions")
        )
        host.frame = frame
        host.isHidden = false
    }

    private func signatureText(_ signature: NativeParameterHint) -> AttributedString {
        guard let active = signature.active else { return AttributedString(signature.label) }
        var text = AttributedString(signature.label[..<active.lowerBound])
        var parameter = AttributedString(signature.label[active])
        parameter.font = .system(.callout, design: .monospaced).bold()
        text += parameter
        text += AttributedString(signature.label[active.upperBound...])
        return text
    }

    private func popupFrame() -> CGRect? {
        guard let input, let scroll, let window = input.window, focused || symbolAnchor != nil, let buffer else { return nil }
        let rect = input.firstRect(forCharacterRange: symbolAnchor ?? buffer.selection, actualRange: nil)
        guard rect.height > 0 else { return nil }
        let caret = scroll.convert(window.convertFromScreen(rect), from: nil)
        let viewport = scroll.convert(scroll.contentView.bounds, from: scroll.contentView)
        if let symbolText {
            let height: CGFloat = symbolText.count < 60 ? 60 : 148
            return macCaretPopupFrame(caret: caret, viewport: viewport, size: CGSize(width: 354, height: height),
                                      flipped: scroll.isFlipped, minimum: 46)
        }
        let notes = selectedDocumentation == nil ? 0 : 42
        let rows = offers.isEmpty && hint != nil ? 44 : min(8, offers.count) * 24 + 6 + notes
        let height = CGFloat(rows + (signature == nil ? 0 : 48))
        let size = CGSize(width: 326, height: height)
        return macCaretPopupFrame(caret: caret, viewport: viewport, size: size, flipped: scroll.isFlipped,
                                  minimum: offers.isEmpty ? height : 30)
    }
}

func macCaretPopupFrame(caret: CGRect, viewport: CGRect, size: CGSize, flipped: Bool, minimum: CGFloat = 30) -> CGRect? {
    let bounds = viewport.insetBy(dx: 3, dy: 3)
    guard bounds.width > 0, bounds.height >= minimum,
          caret.maxX >= viewport.minX, caret.minX <= viewport.maxX,
          caret.maxY > viewport.minY, caret.minY < viewport.maxY else { return nil }
    let width = min(size.width, bounds.width)
    let x = min(max(caret.minX, bounds.minX), bounds.maxX - width)
    let roomBelow = flipped ? bounds.maxY - caret.maxY - 3 : caret.minY - bounds.minY - 3
    let roomAbove = flipped ? caret.minY - bounds.minY - 3 : bounds.maxY - caret.maxY - 3
    let below = roomBelow >= size.height || roomBelow >= roomAbove
    let height = min(size.height, below ? roomBelow : roomAbove)
    guard height >= minimum else { return nil }
    let y = below == flipped ? caret.maxY + 3 : caret.minY - 3 - height
    return CGRect(x: x, y: y, width: width, height: height)
}
#endif
</ui:copy>

<ui:file path="apps/apple-simple/Sources/NativeEditor.swift"><ui:paste select="#simple-mac-caret-language"/><ui:paste select="#simple-native-table-grid"/><ui:paste select="#simple-7fad175521-0"/><ui:paste select="#apple-markdown-font-theme"/><ui:paste select="#apple-native-editor-interactions"/><ui:paste select="#simple-native-search-model"/><ui:paste select="#simple-apple-rust-room-address"/><ui:paste select="#simple-mac-rust-workspace-editor"/><ui:paste select="#simple-mac-rust-markup-projection"/><ui:paste select="#simple-mac-rust-workspace-coordinator"/><ui:paste select="#simple-ios-rust-workspace-editor"/><ui:paste select="#simple-ios-rust-workspace-room"/><ui:paste select="#simple-ios-rust-workspace-view"/><ui:paste select="#simple-apple-language-preview"/><ui:paste select="#simple-apple-debug-rail"/></ui:file>

</ui:doc>
