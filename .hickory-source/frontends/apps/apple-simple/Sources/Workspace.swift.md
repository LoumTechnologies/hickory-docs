<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Keep network work outside the editing path

The read-only navigation epoch lets a fact reader reject work after a workspace switch. Semantic navigation also accepts a requester-lifetime guard; check it before opening, after acquisition and before a delayed source reveal. Existing callers retain their default behavior. A coordinate is still checked against the exact expected source. Report a completed reveal only after the editor accepts the source selection, so a fact reader does not close on a failed reveal.

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

The host launcher supplies `HICKORY_API_ORIGIN` for the initial connection and can name a file with `HICKORY_OPEN_FILE`. Race the independent source read and file tree. If source arrives first, mount a read-only buffer with its observed root identity. Only the exact tree entry and ordinary guarded source read can attach editing authority. The guarded read may find a newer revision after the preview mounted. When workspace and path match, update the same buffer before attaching editing authority. A failed or differently addressed read leaves the preview readable. Reveal the file's containing folder beneath the single workspace root in Files. Keep the selected directory as a navigation context, including relative diagram links that leave it. A refresh keeps that folder selected while it exists. For folder creation, capture the engine's workspace identity and current navigation epoch before opening the name prompt; validate the child name and parent, then submit the engine's no-clobber operation and refresh the tree without remounting the editor. Language services attach independently. Without a launch address the manual Connect sheet remains available.

Opening a folder uses its listed immediate README as the default document.
Select the folder in Files first, then acquire the README through the ordinary
file reader under the current pane and workspace. A later navigation can retire
that read. A launch that explicitly names a file follows its own preview path.

An activated diagram link reports unsafe or missing destinations in the
existing workspace status. Hold the original buffer and source revision
through acquisition, including file-only links that leave the caret alone.

File commands act on the connected workspace: path entry opens a file or directory, New Tab keeps an unnamed buffer, and Save As exclusively creates a new destination before a hash-checked write. Existing destinations are never overwritten by Save As. Save All visits each named buffer; unnamed drafts ask for a path and failed saves retain their original edits. Refresh reads the current saved source after updating the tree. It applies external changes to the existing clean editor and retains any draft with its original save guard.

Source revisions below use the [exact UTF-8 mechanism](../../../../mechanisms/native-source-revisions.md). Swift linguistic equality does not establish identical program bytes. The buffer and language snapshots retain their String-facing renderer API, while exact revision values drive observation and source-derived work.

Keep a byte-verified Rust snapshot of the saved baseline when available. An
inverse edit can then compare shared rope storage without flattening the draft.
Every baseline assignment clears the cached snapshot. If the current retained
draft matches the newly saved text, reuse it for future comparisons. A pending
live room still keeps the buffer dirty until an authoritative receipt arrives.

Inline formatting queues the latest debounced request per buffer. Cancellation
retires a result immediately, but a Foundation operation may still be running.
Wait for that worker to leave before flattening the next snapshot. Bind a
completed reading to the source revision, path and formatting limit so a
mounted editor can attach it without reading the whole source again.
The last completed reading can supply row-local syntax tokens to the new
worker. Their reuse depends on each current row's bytes and lexer.

Confirmed resource adoption is a synchronous workspace operation. Capture the
local buffers and their saved baselines before publication; a changed connection,
draft, baseline or address refuses adoption without discarding local work. The
receipt gate in [resource editors](../../../resource-editors.md) validates the
whole saved namespace before routing. Retain deleted buffers separately and block
ordinary Save and editing while absent. Open deleted tabs retain their cached editor through an opaque buffer address; restored tabs follow that handle back to the confirmed source path. Compute simultaneous tab mappings before changing any buffers, refusing a collision with an unrelated tab. Pane identities, ratios, order and active source remain fixed. An unchanged retained draft needs no edit reflection on restoration; live changed-text adoption still checks composition before mutation. Surviving buffers receive confirmed file metadata and
saved baselines independently of draft text, then reuse the normal buffer wiring
to acquire a fresh path-bound language session. This is the live adoption seam;
resource menu admission and coordinated restoration history remain separate work.

Debugger source opening uses the full root index and retained buffers, independently of the folder visible in Files. An immutable location binds the debugger object, session, stop, selected frame and captured source hash. Load readable text first; a frame without launch/construction source evidence opens without a position and never teaches the debugger to trust newly fetched disk. A matching primary launch snapshot remains usable. Delayed editor mounting checks the namespace, debug scope and intervening user navigation/selection again before scrolling. These hashes compare captured source bytes; they do not freeze or prove the runtime’s loaded inputs.

The latest solution build owns its report within the current engine and
workspace lifetime. A source jump rechecks the saved text independently of the
open buffer and yields if the user interacts with another pane while it reads.

Apple's Next and Previous commands visit verified compiler positions and
current provider reports in one path-and-position order. A compiler jump
checks the saved destination, then hands it to the existing pane reveal.
Unreadable and stale locations stay available in Problems while traversal
continues.

<ui:copy id="simple-230bbf9308-0">
import SwiftUI
import Observation

struct StartupSourceObservation {
    var origin: URL
    var root: String
    var workspace: String?
}

@MainActor @Observable final class DocumentBuffer: Identifiable {
    let id = UUID()
    #if os(macOS) && canImport(HickoryRustEditor)
    @ObservationIgnored var rustEditor: RustWorkspaceEditor?
    // Keep the host chosen on first mount through edits, renames and tab switches.
    @ObservationIgnored lazy var usesRustWorkspaceEditor =
        RustWorkspaceEditor.shouldMount(path: file.path, byteCount: base.utf8.count)
    #elseif os(iOS) && HICKORY_IOS_RUST_EDITOR && canImport(HickoryRustEditor)
    @ObservationIgnored var mobileRustEditor: MobileRustWorkspaceEditor?
    @ObservationIgnored lazy var usesMobileRustEditor = MobileRustWorkspaceEditor.shouldMount(self)

    #endif
    var recordedAuthorship: (revision: UUID, path: String, reading: NativeRecordedAuthorship)?
    var currentAuthorship: NativeRecordedAuthorship? {
        guard let entry = recordedAuthorship, entry.revision == sourceEditIdentity,
              !resourceDeleted, !isUntitledDraft, exactUTF8(entry.path, file.path) else { return nil }
        return entry.reading
    }
    var specificationCues: (path: NativeSourceKey, baseline: UUID, passages: [NativeSpecificationPassage])?
    var specificationInspection: NativeSpecificationInspectionRequest?
    private(set) var specificationBaseline = UUID()
    var currentSpecificationPassages: [NativeSpecificationPassage] {
        guard !dirty, !resourceDeleted, let specificationCues,
              specificationCues.baseline == specificationBaseline,
              specificationCues.path == file.path.nativeSourceKey else { return [] }
        return specificationCues.passages
    }
    func specificationPassage(startingAt line: Int) -> NativeSpecificationPassage? {
        currentSpecificationPassages.first { $0.first == line }
    }
    var gitComparison: GitEditorComparison?
    var gitComparisonChanges: (comparison: UUID, revision: UUID, rows: [Int: GitEditorComparison.Line]?)?
    var gitChanges: [Int: GitEditorComparison.Line]? {
        guard let result = gitComparisonChanges, let gitComparison, result.comparison == gitComparison.id,
              result.revision == sourceEditIdentity, exactUTF8(file.path, gitComparison.path) else { return nil }
        return result.rows
    }
    var debugInspection=UUID()
    var elementForm: NativeElementIntent?
    #if os(macOS)
    @ObservationIgnored weak var elementFormSurface: NSView?
    #endif
    var elementLines: (revision: UUID, lines: Set<Int>, source: String, starts: [Int])?
    var elementFormError = ""
    @ObservationIgnored var applyElementDraft: ((NativeSourceEdit, String, NSRange) -> Bool)?
    @ObservationIgnored var applyLineComment: ((NativeSourceEdit, String, NSRange, NSRange) -> Bool)?
    var showSnippetTools=false
    @ObservationIgnored lazy var snippets=SourceSnippetController(buffer:self)
    var file: FileNode {
        didSet {
            if !exactUTF8(file.path, oldValue.path) { refreshInline() }
            #if os(macOS) && HICKORY_EDITOR_COLLABORATION && canImport(HickoryRustEditor)
            rustEditor?.checkRoomAddress()
            #elseif os(iOS) && HICKORY_IOS_RUST_EDITOR && HICKORY_EDITOR_COLLABORATION && canImport(HickoryRustEditor)
            mobileRustEditor?.checkRoomAddress()
            #endif
        }
    }
    var startupObservation: StartupSourceObservation?
    var resourceDeleted = false {
        didSet {
            #if os(macOS) && HICKORY_EDITOR_COLLABORATION && canImport(HickoryRustEditor)
            rustEditor?.checkRoomAddress()
            #elseif os(iOS) && HICKORY_IOS_RUST_EDITOR && HICKORY_EDITOR_COLLABORATION && canImport(HickoryRustEditor)
            mobileRustEditor?.checkRoomAddress()
            #endif
        }
    }
    var unmaterializedHistoryDraft = false
    var recoveryViewport:EditorRecoveryViewport?
    var recoveryBaseline:EditorRecoveryBaseline?
    @ObservationIgnored var captureRecoveryViewport:(()->CGPoint)?
    // Source equality alone must not revive a preview after edit/undo.
    var sourceEditIdentity=UUID()
    var isAgentDraft = false
    var debuggerSourceReady: Bool { (isAgentDraft || !dirty) && !saving && !resourceDeleted }
    @ObservationIgnored var selectionExpansion = SelectionExpansion()
    private(set) var agentSourceRevision:UInt64?=0
    func retireAgentContext(){agentSourceRevision=agentSourceRevision.flatMap{$0 == UInt64.max ? nil:$0+1}}
    @ObservationIgnored var saveHistoryAttempt:SourceSaveAttempt?
    @ObservationIgnored var creationAttempt:SourceCreationAttempt?
    var savedGuard:String?
    var saveGuardReason:String?
    var savedHistoryNotice=""
    private var sourceValue:ExactSourceText {
        didSet {
            refreshDirtyState()
            guard sourceValue != oldValue else { return }
            sourceEditIdentity = UUID()
            retireAgentContext()
            snippets.sourceChanged(sourceValue)
            language?.changed()
            #if os(macOS)
            caretLanguageChanged?()
            #endif
            refreshInline()
        }
    }
    var text:String {get {sourceValue.text} set {sourceValue=ExactSourceText(newValue)}}
    var sourceRevision:ExactSourceText {sourceValue}
    var searchSourceRevision: ExactSourceText {
        // A clean window can search the saved snapshot already admitted by the editor.
        if !sourceValue.isRetained, !dirty, let savedSourceSnapshot { return savedSourceSnapshot }
        return sourceValue
    }
    func publishNativeSource(_ source: ExactSourceText) { sourceValue = source }
    @ObservationIgnored private var savedSourceSnapshot: ExactSourceText?
    @ObservationIgnored var base: String {
        didSet {
            savedSourceSnapshot = nil
            if !exactUTF8(oldValue, base) { specificationBaseline = UUID() }
            refreshDirtyState()
        }
    }
    func retainSavedSource(_ source: ExactSourceText) {
        guard savedSourceSnapshot == nil, !dirty, source.isRetained, source.matches(base) else { return }
        savedSourceSnapshot = source
    }
    private func matchesSavedSource() -> Bool {
        if let savedSourceSnapshot { return sourceValue == savedSourceSnapshot }
        guard sourceValue.matches(base) else { return false }
        if sourceValue.isRetained { savedSourceSnapshot = sourceValue }
        return true
    }
    private func refreshDirtyState() {
        let changed = liveRoomPending || !matchesSavedSource()
        if dirty != changed { dirty = changed }
    }
    @ObservationIgnored var navigate: ((Double) -> Void)?
    @ObservationIgnored var renderLanguage: (([NativeSemanticToken], String) -> Void)?
    @ObservationIgnored var renderOccurrences: (([NativeOccurrence]) -> Void)?
    @ObservationIgnored var renderDiagnosticMarks: (([NativeDiagnosticMark]) -> Void)?
    #if os(iOS)
    @ObservationIgnored var mobileCaretFrame: (() -> CGRect?)?
    @ObservationIgnored var mobileDocumentationFrame: (() -> CGRect?)?
    @ObservationIgnored var mobileCompletionKeyAvailable: (() -> Bool)?
    @ObservationIgnored var mobileCompletionInput: ((String, NSRange) -> String?)?
    @ObservationIgnored var mobileCompletionControl: ((String) -> Void)?
    @ObservationIgnored var mobileCompletionInputOwner: UUID?
    var mobileCompletionRequest = UUID()
    var mobileSignatureRequest = UUID()
    #endif
    @ObservationIgnored var canUndoSource:(()->Bool)?
    @ObservationIgnored var canRedoSource:(()->Bool)?
    @ObservationIgnored var undoSource:(()->Bool)?
    @ObservationIgnored var redoSource:(()->Bool)?
    @ObservationIgnored var sourceEditorState:(()->NativeSourceEditorState?)?
    @ObservationIgnored var applyCompletionDraft: ((CompletionDraft,NSRange)->Bool)?
    @ObservationIgnored var applyLanguageCompletion: ((NSRange, String, String, NSRange) -> Bool)?
    // Cursor round trips cannot revive a retired provider or template context.
    @ObservationIgnored var selectionIdentity=UUID()
    var selection = NSRange(location: 0, length: 0) {
        didSet {
            guard selection != oldValue else { return }
            selectionIdentity = UUID()
            language?.caretChanged()
            #if os(macOS)
            caretLanguageChanged?()
            #endif
        }
    }
    @ObservationIgnored var receiptEngine: Engine? {
        didSet {
            #if os(macOS) && HICKORY_EDITOR_COLLABORATION && canImport(HickoryRustEditor)
            rustEditor?.checkRoomAddress()
            #elseif os(iOS) && HICKORY_IOS_RUST_EDITOR && HICKORY_EDITOR_COLLABORATION && canImport(HickoryRustEditor)
            mobileRustEditor?.checkRoomAddress()
            #endif
        }
    }
    var liveRoomStatus: String?
    var liveRoomPending = false { didSet { refreshDirtyState() } }
    @ObservationIgnored var confirmLiveSave: ((Engine) async -> Void)?
    var receiptSource = "" { didSet { renderMarkup?() } }
    var terminalOutputRevision: UUID?
    var terminalOutput: [Int: String] = [:] { didSet { renderMarkup?() } }
    // Retain the exact source behind a placed transcript, even for a large draft.
    var receipts: [InlineReceipt] = []
    var receiptRevision = ""
    var receiptNotice = ""
    func refreshReceipts() async {
        guard let engine = receiptEngine, let id = file.doc_id else { return }
        guard !dirty else { receiptNotice = "Save current source to view matching recorded output."; return }
        let source = text; receiptNotice = "Loading recorded output…"
        do {
            let page: InlineReceiptPage = try await engine.request("GET", "/api/docs/" + id + "/render")
            guard exactUTF8(text,source), !dirty, page.document == id, page.source_hash.replacingOccurrences(of: "sha256:", with: "") == nativeSourceHash(source) else {
                receiptNotice = "Recorded output belongs to another source revision. Save or refresh before retrying."; return
            }
            receipts = page.blocks.filter { $0.kind == "exec" }; receiptRevision = UUID().uuidString; receiptSource = source
            receiptNotice = receipts.isEmpty ? "This document has no recorded execution blocks." : ""
        } catch { if exactUTF8(text,source) { receiptNotice = "Recorded output unavailable. Retry after checking the server." } }
    }
    // Recorded execution receipts already carry an exact source-hash check.
    // Their byte spans place the read-only transcript after the producing block.
    func recordedOutputPlacements() -> [Int: String] {
        guard !receipts.isEmpty, !dirty, sourceValue.matches(receiptSource) else { return [:] }
        let bytes = Array(text.utf8)
        var result: [Int: String] = [:]
        for receipt in receipts where receipt.span.count == 2 && receipt.span[0] >= 0 && receipt.span[1] > receipt.span[0] && receipt.span[1] <= bytes.count {
            let chunks = (receipt.transcript ?? []).filter { ["out", "err", "stdout", "stderr"].contains($0.kind) }.compactMap(\.data).joined()
            let output = chunks.isEmpty ? receipt.recorded_output ?? "" : chunks
            if !output.isEmpty { result[bytes.prefix(receipt.span[1] - 1).filter { $0 == 10 }.count, default: ""] += output }
        }
        return result
    }
    func receipts(on line: Int) -> [InlineReceipt] {
        guard !receipts.isEmpty, !dirty, sourceValue.matches(receiptSource) else { return [] }
        let bytes = Array(text.utf8)
        return receipts.filter { $0.span.count == 2 && $0.span[0] >= 0 && $0.span[1] >= $0.span[0] && $0.span[1] <= bytes.count && bytes.prefix($0.span[0]).filter { $0 == 10 }.count == line }
    }
    // A source reveal changes presentation only; the editor and its undo stack stay alive.
    @ObservationIgnored var applyTableEdit: ((NativeSourceEdit, String) -> Bool)?
    var sourceTable: Int? { didSet { renderMarkup?() } }
    var tableHeights: [Int: CGFloat] = [:]
    var diagramSizes: [Int: CGSize] = [:]
    @ObservationIgnored var openDiagramFile: ((String) -> Void)?
    var tableSourceVisible = false { didSet { renderMarkup?() } }
    @ObservationIgnored private(set) var inlineMarkupIdentity = UUID()
    var inlineMarkup = InlineSnapshot(source: "") {
        didSet {
            inlineMarkupIdentity = UUID()
            inlineMarkupRequest = nil
        }
    }
    private struct InlineMarkupRequest {
        let revision: UUID
        let path: String
        let limit: Int
    }
    @ObservationIgnored private var inlineMarkupRequest: InlineMarkupRequest?
    var currentInlineMarkup: InlineSnapshot? {
        if let request = inlineMarkupRequest {
            return acceptsInlineMarkup(request) ? inlineMarkup : nil
        }
        return sourceValue.matches(inlineMarkup.source) ? inlineMarkup : nil
    }
    @ObservationIgnored var renderMarkup: (() -> Void)?
    @ObservationIgnored private var inlineTask: Task<Void, Never>?
    @ObservationIgnored private var inlineWorker: (id: UUID, job: Task<InlineSnapshot?, Never>)?
    @ObservationIgnored private var formattingLimit = UserDefaults.standard.integer(forKey: inlineFormattingLimitKey)
    func permitsInlineFormatting(length: Int) -> Bool { formattingLimit <= 0 || length <= formattingLimit }
    func setInlineFormattingLimit(_ limit: Int) {
        guard formattingLimit != limit else { return }
        formattingLimit = limit
        refreshInline()
    }
    func refreshInline() {
        let syntaxCache = inlineMarkup.syntaxCache
        refreshInline { source, path, limit in
            computeInlineMarkup(source, path: path, formattingLimit: limit, syntaxCache: syntaxCache)
        }
    }
    private func acceptsInlineMarkup(_ request: InlineMarkupRequest) -> Bool {
        request.revision == sourceEditIdentity && exactUTF8(request.path, file.path) && request.limit == formattingLimit
    }
    func refreshInline(using parse: @escaping @Sendable (String, String, Int) async -> InlineSnapshot) {
        inlineTask?.cancel()
        let source = sourceValue
        let request = InlineMarkupRequest(revision: sourceEditIdentity, path: file.path, limit: formattingLimit)
        inlineTask = Task(priority: .utility) { [weak self] in
            try? await Task.sleep(for: .milliseconds(100))
            guard !Task.isCancelled else { return }
            if let previous = self?.inlineWorker?.job {
                _ = await previous.value
            }
            guard !Task.isCancelled, self?.acceptsInlineMarkup(request) == true else { return }
            let workerID = UUID()
            let job = Task.detached(priority: .utility) { () -> InlineSnapshot? in
                guard !Task.isCancelled else { return nil }
                let text = source.text
                guard !Task.isCancelled else { return nil }
                let result = await parse(text, request.path, request.limit)
                return !Task.isCancelled && exactUTF8(text, result.source) ? result : nil
            }
            self?.inlineWorker = (workerID, job)
            let result = await withTaskCancellationHandler(operation: { await job.value }, onCancel: { job.cancel() })
            guard let self else { return }
            if self.inlineWorker?.id == workerID { self.inlineWorker = nil }
            guard !Task.isCancelled, self.acceptsInlineMarkup(request), let result else { return }
            self.inlineMarkup = result
            self.inlineMarkupRequest = request
            self.renderMarkup?()
        }
    }
    var visibleDebugLines: [DebugLine] = []
    var presentsTableNumberGutter = false
    // The mounted coordinators convert into the current scroll viewport on
    // demand. A weak capture avoids extending a detached grid's lifetime.
    var tableNumberGutters: [UUID: () -> NativeTableNumberPlacement?] = [:]
    @ObservationIgnored var focusSource: (() -> Void)?
    #if os(iOS)
    @ObservationIgnored var releaseSourceFocus: (() -> Void)?
    #endif
    func closeFind() { showFind = false; focusSource?() }
    var multiSource = ""
    @ObservationIgnored var renderMultiSelection: (() -> Void)?
    var multiRanges: [NSRange] = [] {
        didSet {
            if multiRanges != oldValue {
                selectionIdentity = UUID()
                renderMultiSelection?()
            }
        }
    }
    var multiRects: [CGRect] = []
    #if os(macOS)
    var showMulti = false
    var multiText = ""
    #endif
    @ObservationIgnored var applyingMulti = false
    func selectRectangle() {
        let start = languagePosition(text, selection.location), end = languagePosition(text, NSMaxRange(selection))
        let rows = text.components(separatedBy: "\n")
        guard end["line"]! - start["line"]! < 256 else { return }
        let left = min(start["character"]!, end["character"]!), right = max(start["character"]!, end["character"]!)
        let ranges = (start["line"]!...end["line"]!).compactMap { row -> NSRange? in
            let from = languageOffset(text, ["line": row, "character": min(left, rows[row].utf16.count)])!
            let to = languageOffset(text, ["line": row, "character": min(right, rows[row].utf16.count)])!
            return NSRange(location: from, length: to - from)
        }
        _ = selectMultiple(ranges, source: text)
    }
    func addCursor(_ direction: Int) {
        let active = exactUTF8(multiSource,text) ? multiRanges : []
        let anchor = (direction > 0 ? active.last : active.first)?.location ?? selection.location
        let pos = languagePosition(text, anchor), rows = text.components(separatedBy: "\n")
        let row = pos["line"]! + direction
        guard rows.indices.contains(row), let offset = languageOffset(text, ["line": row, "character": min(pos["character"]!, rows[row].utf16.count)]) else { return }
        _ = selectMultiple((exactUTF8(multiSource,text) && !multiRanges.isEmpty ? multiRanges : [selection]) + [NSRange(location: offset, length: 0)], source: text)
    }
    func clearMulti() { multiSource = ""; multiRanges = []; multiRects = [] }
    func selectMultiple(_ ranges: [NSRange], source: String, revealStructure: Bool = true) -> Bool {
        let sorted = Array(Set(ranges)).sorted { $0.location < $1.location }
        guard exactUTF8(text,source), sorted.count > 1, sorted.count <= 256,
              validSourceEdits(sorted.map { NativeSourceEdit(range: $0, text: "") }, length: source.utf16.count) else { return false }
        applyingMulti = true; defer { applyingMulti = false }
        let select = revealStructure ? selectSourceRange : selectSourceKeepingPresentation
        guard select?(sorted[0], source) == true else { return false }
        multiSource = source; multiRanges = sorted; return true
    }
    func prepareMultipleReplacement(_ replacement: String, affected: NSRange?) -> (edits: [NativeSourceEdit], carets: [NSRange])? {
        guard !readOnly, multiRanges.count > 1, sourceRevision.matches(multiSource) else { return nil }
        let source = multiSource as NSString
        var ranges = multiRanges
        if let affected, let primary = ranges.first, affected != primary {
            guard replacement.isEmpty, primary.length == 0 else { clearMulti(); return nil }
            if NSMaxRange(affected) == primary.location {
                ranges = ranges.map { $0.length == 0 && $0.location > 0 ? source.rangeOfComposedCharacterSequence(at: $0.location - 1) : $0 }
            } else if affected.location == primary.location {
                ranges = ranges.map { $0.length == 0 && $0.location < source.length ? source.rangeOfComposedCharacterSequence(at: $0.location) : $0 }
            } else { clearMulti(); return nil }
        }
        // History and Rust consume edits in source order, while the caret list
        // keeps the primary selection first even when a peer precedes it.
        let ordered = ranges.enumerated().sorted { $0.element.location < $1.element.location }
        let edits = ordered.map { NativeSourceEdit(range: $0.element, text: replacement) }
        guard validSourceEdits(edits, length: source.length) else { return nil }
        let insertionLength = replacement.utf16.count
        var carets = ranges
        var delta = 0
        for (index, range) in ordered {
            carets[index] = NSRange(location: range.location + delta + insertionLength, length: 0)
            delta += insertionLength - range.length
        }
        return (edits, carets)
    }

    func replaceMultiple(_ replacement: String, affected: NSRange? = nil) -> Bool {
        guard let prepared = prepareMultipleReplacement(replacement, affected: affected) else { return false }
        applyingMulti = true; defer { applyingMulti = false }
        guard applySourceEdits?(prepared.edits, text) == true else { return false }
        multiSource = text; multiRanges = prepared.carets
        _ = selectSourceRange?(prepared.carets[0], text); return true
    }
    var showFind = false
    var findQuery = ""
    var findReplacement = ""
    var findCase = false
    var findRegex = false
    @ObservationIgnored var selectSourceRange: ((NSRange, String) -> Bool)?
    @ObservationIgnored var selectSourceKeepingPresentation: ((NSRange, String) -> Bool)?
    @ObservationIgnored var selectRetainedSearchRange: ((NSRange, ExactSourceText) -> Bool)?
    @ObservationIgnored var canReflectWorkspaceEdits: (([NativeSourceEdit], String) -> Bool)?
    @ObservationIgnored var adoptSourceDraft: ((String, String, SourceReplacement) -> Bool)?
    @ObservationIgnored var reflectWorkspaceEdits: (([NativeSourceEdit], String, String) -> Bool)?
    @ObservationIgnored var applySourceEdits: (([NativeSourceEdit], String) -> Bool)?
    @ObservationIgnored var applyRetainedSearchEdits: (([NativeSourceEdit], ExactSourceText) -> Bool)?
    var foldedLines: Set<Int> = []
    @ObservationIgnored var toggleFold: ((Int) -> Void)?
    @ObservationIgnored var revealDebugLine: ((Int) -> Bool)?
    @ObservationIgnored var rememberNavigation: ((SemanticLocation, SemanticLocation) -> Void)?
    @ObservationIgnored var openSemanticLocation: ((SemanticLocation, @escaping () -> Bool) -> Void)?
    @ObservationIgnored var coverageSource:SimpleCoverageState?
    @ObservationIgnored var inspectCoverage:((Int)->Void)?
    @ObservationIgnored var testIndex:SourceTestIndex?
    @ObservationIgnored var inspectTests:((Int)->Void)?
    @ObservationIgnored var showCaretCompletions: (() -> Bool)?
    @ObservationIgnored var showCaretSignature: (() -> Bool)?
    @ObservationIgnored var showCaretDocumentation: (() -> Bool)?
    #if os(macOS)
    @ObservationIgnored var caretLanguageChanged: (() -> Void)?
    @ObservationIgnored var hasSourceKeyboardFocus: (() -> Bool)?
    #endif
    var language: NativeLanguage? {
        didSet {
            if language !== oldValue { renderOccurrences?([]); renderDiagnosticMarks?([]); language?.caretChanged() }
            #if os(macOS)
            if language !== oldValue { caretLanguageChanged?() }
            #endif
        }
    }
    var hash: String
    var saving = false
    var error = ""
    private(set) var dirty = false
    private(set) var isUntitledDraft:Bool
    func confirmSourceAddress(){isUntitledDraft=false}
    var readOnly: Bool { startupObservation != nil || (resourceDeleted && !unmaterializedHistoryDraft) || file.generated_by != nil }
    init(file: FileNode, text: FileText,isUntitledDraft:Bool=false, startupObservation: StartupSourceObservation? = nil) {
        self.isUntitledDraft=isUntitledDraft
        self.startupObservation = startupObservation
        self.file = file; self.sourceValue = ExactSourceText(text.content); base = text.content; hash = text.hash;savedGuard=text.save_guard;saveGuardReason=text.save_guard_reason; refreshInline()
    }
    func save(using engine: Engine) async {
        guard !resourceDeleted, dirty, !saving, !readOnly else { return }
        if let editor=sourceEditorState?(),editor.composing || (editor.attached && !exactUTF8(editor.source,text)){error="Finish source composition before saving. Your draft is retained.";return}
        if let confirmLiveSave { await confirmLiveSave(engine); return }
        guard let guardToken=savedGuard else{error=saveGuardReason ?? "This source has no captured physical save guard. Its text remains editable; reopen or compare the exact file before saving.";return}
        let submitted = text, previous = base, previousHash = hash
        let attempt=saveHistoryAttempt.flatMap{$0.matches(source:submitted,base:previous,hash:previousHash,guardToken:guardToken,revision:sourceEditIdentity) ? $0:nil} ?? SourceSaveAttempt(source:submitted,base:previous,hash:previousHash,guardToken:guardToken,revision:sourceEditIdentity)
        saveHistoryAttempt=attempt
        saving = true; error = ""
        defer { saving = false }
        do { hash = try await engine.saveSourceWithHistory(self,text:submitted,base:previous,hash:previousHash,requestID:attempt.id,guardToken:guardToken);base=submitted;saveHistoryAttempt=nil }
        catch { self.error = "\(error.localizedDescription) Your edits are retained. Copy them before closing; compare with disk before retrying." }
    }
}
@MainActor @Observable final class SimpleWindowClaim {
    let origin: URL
    private let socket: URLSessionWebSocketTask
    let epoch: String
    private(set) var active = true
    private var decisionReplies: [String: CheckedContinuation<Void, Error>] = [:]

    private init(origin: URL, socket: URLSessionWebSocketTask, epoch: String) {
        self.origin = origin
        self.socket = socket
        self.epoch = epoch
        Task { [weak self, socket] in
            while let message = try? await socket.receive() {
                self?.receiveReview(message)
            }
            self?.ended()
            socket.cancel(with: .goingAway, reason: nil)
        }
    }

    private func receiveReview(_ message: URLSessionWebSocketTask.Message) {
        guard case .string(let text) = message,
              let value = try? JSONSerialization.jsonObject(with: Data(text.utf8)) as? [String: Any],
              value["kind"] as? String == "specification-decision",
              let id = value["id"] as? String,
              let response = decisionReplies.removeValue(forKey: id) else { return }
        if let result = value["result"] as? [String: Any], result["event"] is String {
            response.resume()
        } else {
            response.resume(throwing: EngineError(message: value["error"] as? String ?? "The review receipt is unavailable. Reopen review history."))
        }
    }

    private func ended() {
        active = false
        let waiting = decisionReplies.values
        decisionReplies.removeAll()
        for response in waiting {
            response.resume(throwing: EngineError(message: "The workspace connection ended. Reopen review history before retrying."))
        }
    }

    func recordDecision(_ command: [String: Any], request: String) async throws {
        guard active, decisionReplies[request] == nil else {
            throw EngineError(message: "Reconnect this workspace before recording a decision.")
        }
        let payload = try JSONSerialization.data(withJSONObject: [
            "kind": "specification-decision", "id": request, "decision": command,
        ])
        let text = String(decoding: payload, as: UTF8.self)
        try await withCheckedThrowingContinuation { (response: CheckedContinuation<Void, Error>) in
            decisionReplies[request] = response
            Task { [weak self, socket] in
                do { try await socket.send(.string(text)) }
                catch { self?.decisionReplies.removeValue(forKey: request)?.resume(throwing: error) }
            }
            Task { [weak self] in
                try? await Task.sleep(for: .seconds(15))
                self?.decisionReplies.removeValue(forKey: request)?.resume(
                    throwing: EngineError(message: "The review receipt did not arrive. Reopen review history before retrying."))
            }
        }
    }

    static func open(_ engine: Engine) async throws -> SimpleWindowClaim {
        var endpoint = URLComponents(url: engine.origin, resolvingAgainstBaseURL: false)!
        endpoint.scheme = endpoint.scheme == "https" ? "wss" : "ws"
        endpoint.path = "/api/simple-window"
        let socket = engine.session.webSocketTask(with: URLRequest(url: endpoint.url!, timeoutInterval: 5))
        socket.resume()
        do {
            let message = try await withTaskCancellationHandler {
                try await socket.receive()
            } onCancel: {
                socket.cancel(with: .goingAway, reason: nil)
            }
            switch message {
            case .string(let admitted) where admitted.hasPrefix("opened:"):
                return SimpleWindowClaim(origin: engine.origin, socket: socket, epoch: admitted)
            case .string("already-open"):
                throw EngineError(message: "That workspace is already open in another window.")
            default:
                throw EngineError(message: "The server did not confirm this workspace window.")
            }
        } catch {
            socket.cancel(with: .goingAway, reason: nil)
            throw error
        }
    }

    deinit { socket.cancel(with: .goingAway, reason: nil) }
}

@MainActor @Observable final class Workspace {
    private let exclusiveWindow: Bool
    private var windowClaim: SimpleWindowClaim?
    var windowConnectionLost: Bool { windowClaim?.active == false }
    var canRecordCoverageDecision: Bool { windowClaim?.active == true }

    func recordCoverageDecision(_ command: [String: Any], request: String) async throws {
        guard let windowClaim, windowClaim.active, windowClaim.origin == engine?.origin else {
            throw EngineError(message: "Reconnect this workspace before recording a decision.")
        }
        try await windowClaim.recordDecision(command, request: request)
    }

    init(exclusiveWindow: Bool = false) {
        self.exclusiveWindow = exclusiveWindow
    }
    var draggingTab: String?
    let changes = WorkspaceChanges()
    var showWorkspaceSearch = false
    var search = WorkspaceSearch()
    @ObservationIgnored private var searchOpening = UUID()
    func openSearchHit(_ hit: WorkspaceSearchHit) async {
        guard let server = engine else { return }
        let prepared = beginSourceNavigationPreparation()
        let current = generation, request = search.revision, choice = UUID()
        searchOpening = choice
        let stillSearching = { self.generation == current && self.search.revision == request && self.searchOpening == choice }
        func find(_ nodes: [FileNode]) -> FileNode? { for node in nodes { if exactUTF8(node.path,hit.path) { return node }; if let child = find(node.children ?? []) { return child } }; return nil }
        guard let file = buffers[hit.path]?.file ?? find(rootFiles), !file.dir else { search.notice = "File no longer listed. Refresh files and search again."; return }
        do {
            let buffer = try await loadBuffer(file)
            let source = buffer.text
            let observedHash = await Task.detached { nativeSourceHash(source) }.value
            let rows = source.components(separatedBy: "\n")
            guard stillSearching(), prepared() else { return }
            guard let hash = hit.sourceHash, observedHash == hash.replacingOccurrences(of: "sha256:", with: "").lowercased(), let character = hit.character,
                  hit.line > 0, rows.indices.contains(hit.line - 1), rows[hit.line - 1].trimmingCharacters(in: .newlines) == hit.text.trimmingCharacters(in: .newlines) else { search.notice = "Search source changed or its revision is unknown. Compare the editor with disk and search again."; return }
            // The cached editor can still match a result after an external write.
            let saved: FileText = try await server.request("GET", "/api/file", query: [URLQueryItem(name: "path", value: hit.path)])
            guard stillSearching(), prepared() else { return }
            guard exactUTF8(saved.path, hit.path), exactUTF8(saved.content, source) else {
                search.notice = "The search source changed on disk. Search again before opening this result."
                return
            }
            guard buffers[hit.path] === buffer, exactUTF8(buffer.text, source) else {
                search.notice = "Search source changed in the editor. Compare it with disk and search again."
                return
            }
            await openSemanticLocation(SemanticLocation(uri: languageURI(hit.path), line: hit.line - 1, character: character),
                allowDirty: true, expectedSource: source, isCurrent: stillSearching, onRevealed: { showWorkspaceSearch = false })
        } catch { if stillSearching(), prepared() { search.notice = error.localizedDescription } }
    }
    var analysis = WorkspaceAnalysis()
    var sourceTestIndex:SourceTestIndex?
    var agentProposals=AgentProposalModel()
    var sourceTemplates=SourceTemplatesModel()
    var showProviderProject = false
    private(set) var providerProjectFolder = ""

    func requestProject(in folder: String) {
        guard engine != nil, sourceWorkspaceID != nil, !windowConnectionLost,
              folder.isEmpty || workspaceFile(folder)?.dir == true else { return }
        providerProjectFolder = folder
        showProviderProject = true
    }
    var sourceHistory=SourceHistoryModel()
    var editorRecovery=EditorRecoveryModel()
    var sourceRootAddress:String?
    var sourceWorkspaceID:String?
    var testSources=TestSourcesModel()
    var performanceRequest: PerformancePanelRequest?
    var coverage=SimpleCoverageState()
    var showCoverage = false {
        didSet { if !showCoverage { coverage.projectTarget = nil } }
    }
    var showTests = false {
        didSet {
            if oldValue != showTests { testSourcesPresentation = UUID() }
            if !showTests { testSources.closeDebugPreparation(self) }
        }
    }
    @ObservationIgnored private(set) var testSourcesPresentation = UUID()
    var showReview=false
    var gitReview=GitReviewModel()
    var gitResolution=GitResolutionModel()
    var showHistory=false
    var showRecovery=false
    var showConstruction=false
    var showAttribution=false
    var gitAttribution=GitAttributionModel(path:"")
    var gitHistory=GitHistoryModel()
    var profileMemberSearch: ProfileMemberSearch?
    var showEverywhere = false
    var everywhereKind = "all"
    var showAnalysis = false
    var showDevelopmentBuild = false
    func startAnalysis() {
        let model=analysis, current=generation, files=rootFiles
        Task { _ = await model.run(files,load:{file in
            guard self.generation==current else {throw CancellationError()}
            return try await self.loadBuffer(file)
        },outline:{file,source in
            guard self.generation==current,let service=self.buffers[file.path]?.language else {throw EngineError(message:"Language service unavailable. Retry analysis.")}
            return try await service.readOutline(source:source)
        }) }
    }
    var showProblems = false
    private struct BuildProblemsOwner {
        let ticket: UUID
        let epoch: UUID
        let workspace: String
        let engine: Engine
    }
    private var buildProblemsOwner: BuildProblemsOwner?
    private var buildReport: NativeBuildReport?
    private var buildReadError: String?
    @ObservationIgnored private var buildReportTask: Task<Void, Never>?
    @ObservationIgnored private var problemNavigation = UUID()

    private func ownsBuildProblems(_ owner: BuildProblemsOwner) -> Bool {
        buildProblemsOwner?.ticket == owner.ticket && generation == owner.epoch
            && engine?.session === owner.engine.session && exactUTF8(sourceWorkspaceID, owner.workspace)
            && !windowConnectionLost
    }

    var buildProblemsIdentity: UUID? { buildProblemsOwner?.ticket }

    var buildProblems: [NativeBuildDiagnostic] {
        guard let owner = buildProblemsOwner, ownsBuildProblems(owner) else { return [] }
        return buildReport?.diagnostics ?? []
    }

    var completedBuildProblems: [NativeBuildDiagnostic] {
        buildReport?.done == true ? buildProblems : []
    }

    var buildProblemsStatus: String? {
        guard let owner = buildProblemsOwner, ownsBuildProblems(owner) else { return nil }
        return buildReadError ?? (buildReport?.done == true ? "Build reports" : "Reading build reports…")
    }

    func readBuildProblems(manifest: String, terminal: String, engine: Engine, workspace: String) {
        buildReportTask?.cancel()
        let owner = BuildProblemsOwner(ticket: UUID(), epoch: generation, workspace: workspace, engine: engine)
        buildProblemsOwner = owner
        buildReport = nil
        buildReadError = nil
        buildReportTask = Task { [weak self] in
            while !Task.isCancelled, self?.ownsBuildProblems(owner) == true {
                do {
                    let report = try await engine.projectBuildReport(manifest, workspace: workspace, terminal: terminal)
                    guard !Task.isCancelled, self?.ownsBuildProblems(owner) == true else { return }
                    self?.buildReport = report
                    if report.done { return }
                    try await Task.sleep(for: .milliseconds(750))
                } catch {
                    guard !Task.isCancelled, self?.ownsBuildProblems(owner) == true else { return }
                    self?.buildReadError = "Build reports unavailable. Read the build terminal for details."
                    return
                }
            }
        }
    }

    private struct SavedBuildSource: Sendable {
        let text: String
        let hash: String
    }

    private func cleanBuildDestination(_ path: String, expectedSource: String? = nil) -> Bool {
        guard let buffer = buffers[path] else { return true }
        return !buffer.dirty && !buffer.saving && !buffer.resourceDeleted && !buffer.isUntitledDraft
            && (expectedSource == nil || exactUTF8(buffer.text, expectedSource))
    }

    private func captureProblemEditor() -> () -> Bool {
        let origin = currentBuffer
        let revision = origin?.sourceEditIdentity
        let selection = origin?.selection
        let viewport = origin?.captureRecoveryViewport?()
        return {
            origin?.sourceEditIdentity == revision && origin?.selection == selection
                && (viewport == nil || origin?.sourceEditorState?()?.attached != true
                    || origin?.captureRecoveryViewport?() == viewport)
        }
    }

    private func revealBuildProblem(
        _ problem: NativeBuildDiagnostic, owner: BuildProblemsOwner, current: @escaping () -> Bool,
        foreground: () -> Bool, editorCurrent: @escaping () -> Bool, cache: inout [NativeSourceKey: SavedBuildSource]
    ) async throws -> Bool {
        func ownsRequest() -> Bool {
            current() && ownsBuildProblems(owner) && editorCurrent() && !Task.isCancelled
        }
        guard problem.hasLocationProof, ownsRequest(), foreground(), cleanBuildDestination(problem.path),
              let file = workspaceFile(problem.path), !file.dir, exactUTF8(file.path, problem.path) else { return false }
        if let output = problem.generated_location {
            guard let hash = output.source_hash, cleanBuildDestination(output.path),
                  let generated = workspaceFile(output.path), !generated.dir,
                  exactUTF8(generated.path, output.path) else { return false }
            let saved = try await owner.engine.file(generated)
            let digest = await Task.detached { nativeSourceHash(saved.content) }.value
            guard ownsRequest(), foreground(), exactUTF8(saved.path, output.path),
                  digest == hash, cleanBuildDestination(output.path, expectedSource: saved.content) else { return false }
        }
        let key = NativeSourceKey(problem.path)
        if cache[key] == nil {
            let saved = try await owner.engine.file(file)
            guard exactUTF8(saved.path, problem.path) else { return false }
            let source = saved.content
            cache[key] = await Task.detached { SavedBuildSource(text: source, hash: nativeSourceHash(source)) }.value
        }
        guard let saved = cache[key], ownsRequest(), foreground() else { return false }
        let matches = await Task.detached { problem.matches(saved.text, hash: saved.hash) }.value
        guard matches, ownsRequest(), foreground(), cleanBuildDestination(problem.path, expectedSource: saved.text) else { return false }
        let location = SemanticLocation(uri: languageURI(problem.path), line: problem.line - 1, character: problem.column - 1)
        guard exactUTF8(location.path, problem.path) else { return false }
        var revealed = false
        await openSemanticLocation(location, expectedSource: saved.text, selectionEnd: problem.end?.offset(in: saved.text),
            isCurrent: { ownsRequest() && self.cleanBuildDestination(problem.path, expectedSource: saved.text) },
            onRevealed: { revealed = true; showProblems = false })
        return revealed
    }

    func openBuildProblem(_ report: NativeBuildDiagnostic, build: UUID?, generated: Bool = false) async {
        guard let owner = buildProblemsOwner, owner.ticket == build, ownsBuildProblems(owner), buildReport?.done == true,
              let problem = generated ? report.compilerDiagnostic : report, problem.hasLocationProof else { return }
        let interaction = paneInteraction, ticket = UUID()
        problemNavigation = ticket
        buildReadError = nil
        let editorCurrent = captureProblemEditor()
        func foreground() -> Bool { paneInteraction == interaction }
        func current() -> Bool { problemNavigation == ticket && ownsBuildProblems(owner) && showProblems && !Task.isCancelled }
        var cache: [NativeSourceKey: SavedBuildSource] = [:]
        do {
            let revealed = try await revealBuildProblem(problem, owner: owner, current: current,
                foreground: foreground, editorCurrent: editorCurrent, cache: &cache)
            if !revealed, current(), foreground(), editorCurrent() {
                buildReadError = "Build source changed or is unavailable. Run the build again for a current location."
            }
        } catch {
            if current(), foreground(), editorCurrent() {
                buildReadError = "Couldn’t read saved build source. Refresh Files and try again."
            }
        }
    }

    var problems: [WorkspaceProblem] {
        buffers.values.sorted { $0.file.path < $1.file.path }.flatMap { buffer -> [WorkspaceProblem] in
            guard let language = buffer.language else { return [] }
            let matchesSource = exactUTF8(language.diagnosticSource,buffer.text)
            return language.diagnostics.map { diagnostic in
                let source: String? = diagnostic.location == nil ? nil : language.diagnosticSource
                let current = source != nil && matchesSource
                let location = current ? diagnostic.location : nil
                return WorkspaceProblem(id: "\(buffer.file.path):\(diagnostic.id)", path: buffer.file.path, message: diagnostic.message, severity: diagnostic.severity, location: location, source: source, current: current)
            }
        }
    }
    private func revealProviderProblem(_ problem: WorkspaceProblem, current: @escaping () -> Bool) async -> Bool {
        guard current(), problem.current, let location = problem.location, let source = problem.source,
              exactUTF8(buffers[problem.path]?.text, source) else { return false }
        var revealed = false
        await openSemanticLocation(location, allowDirty: true, expectedSource: source,
            isCurrent: { current() && exactUTF8(self.buffers[problem.path]?.text, source) },
            onRevealed: { revealed = true; showProblems = false })
        return revealed
    }

    func openProblem(_ problem: WorkspaceProblem, precise: Bool = true) async {
        let ticket = UUID()
        problemNavigation = ticket
        if !precise { if let buffer = buffers[problem.path] { await open(buffer.file) }; return }
        let revealed = await revealProviderProblem(problem, current: { self.problemNavigation == ticket })
        if !revealed, problemNavigation == ticket {
            status = "Problem source changed or its location is unversioned. Refresh diagnostics."
            showProblems = true
        }
    }

    private enum ProblemTarget {
        case provider(WorkspaceProblem, SemanticLocation)
        case build(NativeBuildDiagnostic, SemanticLocation)
        var location: SemanticLocation {
            switch self {
            case .provider(_, let location), .build(_, let location): return location
            }
        }
    }

    func navigateProblem(_ direction: Int) async {
        guard direction == -1 || direction == 1 else { return }
        let ticket = UUID(), epoch = generation, interaction = paneInteraction, build = buildProblemsIdentity
        problemNavigation = ticket
        let editorCurrent = captureProblemEditor()
        func current() -> Bool {
            problemNavigation == ticket && generation == epoch && buildProblemsIdentity == build
                && !Task.isCancelled && !windowConnectionLost
        }
        func foreground() -> Bool { paneInteraction == interaction }
        let candidates = problems.compactMap { problem -> ProblemTarget? in
            guard problem.current, let location = problem.location else { return nil }
            return .provider(problem, location)
        } + completedBuildProblems.compactMap { report -> ProblemTarget? in
            guard report.hasLocationProof, cleanBuildDestination(report.path) else { return nil }
            return .build(report, SemanticLocation(uri: languageURI(report.path),
                line: report.line - 1, character: report.column - 1))
        }
        var cache: [NativeSourceKey: SavedBuildSource] = [:]
        var unavailable: Set<NativeSourceKey> = []
        for candidate in workspaceProblemNavigationOrder(candidates, current: currentSemanticLocation(),
                                                         direction: direction, location: { $0.location }) {
            guard current(), foreground(), editorCurrent() else { return }
            switch candidate {
            case .provider(let problem, _):
                if await revealProviderProblem(problem, current: { current() && editorCurrent() }) { return }
            case .build(let report, _):
                let path = NativeSourceKey(report.path)
                guard let owner = buildProblemsOwner, !unavailable.contains(path) else { continue }
                do {
                    if try await revealBuildProblem(report, owner: owner, current: current,
                        foreground: foreground, editorCurrent: editorCurrent, cache: &cache) { return }
                } catch {
                    unavailable.insert(path)
                }
            }
        }
        if current(), foreground(), editorCurrent() {
            status = "No current source locations. Open Problems to read reports."
            showProblems = true
        }
    }
    var navigationTrail = NavigationTrail()
    // Use byte-exact tab addresses, including private tabs and utility names.
    var pinnedTabs: Set<NativeSourceKey> = []
    func togglePin(_ tab: String) {
        let key = tab.nativeSourceKey
        if pinnedTabs.remove(key) == nil { pinnedTabs.insert(key) }
    }
    var layout = PaneLayout.workspaceDefault()
    private var hiddenFilesPane: String?
    private var visibleDocumentPane: PaneNode? {
        layout.groups().first { group in
            group.active.flatMap { bufferForTab($0) } != nil
        }
    }
    var separateFilesPane: String? {
        guard visibleDocumentPane != nil else { return nil }
        return layout.groups().first { $0.tabs.containsUtility(.files) && $0.tabs.allSatisfy { $0 == "files" || $0 == "agent-history" } }?.id
    }
    var collapsedFilesPane: String? {
        guard hiddenFilesPane == separateFilesPane else { return nil }
        return hiddenFilesPane
    }
    func toggleFilesPane() {
        guard let files = separateFilesPane else { return }
        hiddenFilesPane = collapsedFilesPane == nil ? files : nil
        if hiddenFilesPane != nil, focused == files, let document = visibleDocumentPane {
            focused = document.id
        }
    }
    var focused = "document-group" {
        didSet { if oldValue != focused { paneInteraction = UUID() } }
    }
    @ObservationIgnored private var paneInteraction = UUID()
    func captureForegroundNavigation() -> () -> Bool {
        let interaction = paneInteraction, scope = generation
        return { self.paneInteraction == interaction && self.generation == scope }
    }
    var filesRoot = "Workspace"
    var folderFileTemplates: [FolderFileTemplate] = []
    var filesRefreshing = false
    var filesRefreshError = ""
    @ObservationIgnored private var filesRefreshTicket = UUID()
    var rootFiles: [FileNode] = []
    var files: [FileNode] = []
    var specificationMeasure = NativeSpecificationMeasure.requirements
    var specificationVisit: NativeSpecificationPassage.Key?
    var specificationTree: (epoch: UUID, measure: NativeSpecificationMeasure, counts: NativeSourceMap<Int>)?
    func specificationCount(_ path: String) -> Int? {
        guard let specificationTree, specificationTree.epoch == sourceNavigationEpoch,
              specificationTree.measure == specificationMeasure else { return nil }
        return specificationTree.counts[path]
    }
    private var displayedFolder: NativeSourceKey?
    private func treeEntry(_ path: String, in nodes: [FileNode], parent: FileNode? = nil) -> (file: FileNode, parent: FileNode?)? {
        for node in nodes {
            if exactUTF8(node.path, path) { return (node, parent) }
            if let children = node.children, let nested = treeEntry(path, in: children, parent: node) { return nested }
        }
        return nil
    }
    func workspaceFile(_ path: String) -> FileNode? { treeEntry(path, in: rootFiles)?.file }

    struct FileMenuTarget: Identifiable {
        let id = UUID()
        let epoch: UUID
        let file: FileNode
    }

    var fileRename: FileMenuTarget?
    var fileRenameName = ""
    private var fileGitPaths: Set<NativeSourceKey> = []
    private var fileGitEpoch: UUID?

    func readFileGitChanges(epoch: UUID) async {
        guard let engine, sourceWorkspaceID != nil, !windowConnectionLost else { return }
        let result: ReviewChanges? = try? await engine.request("GET", "/api/git/changes")
        guard !Task.isCancelled, generation == epoch, self.engine?.origin == engine.origin, !windowConnectionLost else { return }
        fileGitPaths = Set((result?.files ?? []).map { $0.path.nativeSourceKey })
        fileGitEpoch = epoch
    }

    func fileTabTarget(_ tab: String) -> FileNode? {
        guard let buffer = bufferForTab(tab), !buffer.isUntitledDraft, !buffer.resourceDeleted else { return nil }
        return workspaceFile(buffer.file.path)
    }

    func fileHasUncommittedChanges(_ path: String) -> Bool {
        fileGitEpoch == generation && fileGitPaths.contains(path.nativeSourceKey)
    }

    func fileHasProblems(_ path: String) -> Bool {
        let buffer = buffers[path]
        if let buffer, let language = buffer.language, exactUTF8(language.diagnosticSource, buffer.text),
           language.diagnostics.contains(where: { $0.location != nil }) { return true }
        if buffer?.dirty == true { return false }
        return buildProblems.contains { report in
            [report, report.compilerDiagnostic].compactMap { $0 }.contains { location in
                guard exactUTF8(location.path, path), let hash = location.source_hash else { return false }
                return buffer.map { $0.hash.isEmpty || $0.hash.replacingOccurrences(of: "sha256:", with: "") == hash } ?? true
            }
        }
    }

    func fileMenuWritable(_ file: FileNode) -> Bool {
        !windowConnectionLost && sourceWorkspaceID != nil && !file.dir && file.generated_by == nil &&
            workspaceFile(file.path)?.dir == false && buffers[file.path]?.readOnly != true && buffers[file.path]?.saving != true
    }

    func reviewFileAction(_ target: FileMenuTarget, name: String? = nil) async {
        let file = target.file
        guard target.epoch == generation, let engine, fileMenuWritable(file) else {
            status = "The selected file changed. Open its menu again."; return
        }
        if let name, Self.fileRenameInvalid(name, file: file) { return }
        let current = { [weak self] in
            guard let self else { return false }
            return self.engine?.origin == engine.origin && self.generation == target.epoch && !self.windowConnectionLost
        }
        let uri = languageURI(file.path)
        let title: String
        let change: [String: String]
        if let name {
            let prefix = file.path.lastIndex(of: "/").map { String(file.path[...$0]) } ?? ""
            change = ["kind": "rename", "oldUri": uri, "newUri": languageURI(prefix + name)]
            title = "Rename \(file.path) to \(name)"
        } else {
            change = ["kind": "delete", "uri": uri]
            title = "Delete \(file.path)"
        }
        await resourceRestoration.prepareEdit(self, title: title, edit: ["documentChanges": [change]], current: current)
        if current() { showRecovery = true }
    }

    static func fileRenameInvalid(_ name: String, file: FileNode) -> Bool {
        name.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty || exactUTF8(name, file.name) ||
            name == "." || name == ".." || name.contains("/") || name.contains("\\")
    }
    var openFolderPath: String {
        guard let displayedFolder, workspaceFile(displayedFolder.string)?.dir == true else { return "" }
        return displayedFolder.string
    }
    func openWorkspaceFolder(_ path: String) {
        guard engine != nil, !windowConnectionLost else { return }
        let folder = workspaceFile(path)
        guard path.isEmpty || folder?.dir == true else {
            status = "This folder is no longer listed. Choose another folder."
            return
        }
        displayFolder(folder)
        showUtility(.files)
        openFolderReadme()
    }

    private func openFolderReadme() {
        guard let readme = files.first(where: { !$0.dir && $0.name == "README.md" }) else { return }
        let scope = generation, interaction = paneInteraction
        Task {
            _ = await activateFile(readme, recordNavigation: false, isCurrent: {
                self.generation == scope && self.paneInteraction == interaction && !self.windowConnectionLost
            })
        }
    }

    private func displayFolder(_ folder: FileNode?) {
        displayedFolder = folder?.id
        if let folder { files = folder.children ?? [] }
        else { files = rootFiles }
    }
    var buffers: NativeSourceMap<DocumentBuffer> = [:]
</ui:copy>

## Adopt confirmed sources without replacing native editors

Capture drafts, saved baselines and the workspace lifetime before publication.
Validate the entire receipt and all local editors before committing a namespace.
The existing native view cache and text state remain attached to buffer identity.
Close old path-bound language sessions, then rewire surviving buffers through the
normal capability setup. Deleted dirty buffers still guard workspace switching.

<ui:copy id="simple-resource-adoption-apple">
    let resourceRestoration=ResourceRestoration()
    var retainedResourceEditors:[String:DocumentBuffer]=[:]
    func retainedResourceTab(_ buffer:DocumentBuffer)->String {NativeTabIdentity.retained(buffer.id).address}
    func bufferForTab(_ tab:String)->DocumentBuffer? {
        switch NativeTabIdentity(address:tab){case .source(let key):return buffers[key.string];case .retained(let id):return retainedResourceEditors.values.first{$0.id==id};case .utility,.conversation,.unavailable:return nil}
    }
    func captureResourceEditors(_ patches:[ResourceEditorPatch],restoring:[String:DocumentBuffer]=[:])->()->Bool {
        let session=generation
        let paths=patches.map{($0.path,buffers[$0.path])}
        let snapshots=(paths.compactMap{$0.1}+Array(restoring.values)).map{($0,$0.text,$0.base,$0.hash,$0.file.path)}
        return { [weak self] in
            guard let self,self.generation==session else{return false}
            return paths.allSatisfy { self.buffers[$0.0] === $0.1 } && snapshots.allSatisfy {
                exactUTF8($0.0.text,$0.1) && exactUTF8($0.0.base,$0.2) && exactUTF8($0.0.hash,$0.3) && exactUTF8($0.0.file.path,$0.4) && !$0.0.saving
            }
        }
    }
    func adoptResourceReceipt(_ patches:[ResourceEditorPatch],receipt:ResourcePublication<FileNode>,request:String,workspace:String,context:String,expected:[String:ResourceSaved],current:()->Bool,restoring:[String:DocumentBuffer]=[:],absentOriginal:String?=nil) throws->[ResourceEditorRoute<DocumentBuffer>] {
        guard current(),let engine else{throw EngineError(message:"Editor drafts or baselines changed after review. Preserve them and inspect Source recovery.")}
        let files=try confirmedResourceFiles(patches,receipt:receipt,request:request,workspace:workspace,context:context,expected:expected){($0.path,!$0.dir && $0.generated_by==nil)}
        var live:[String:ResourceEditorCapture<DocumentBuffer>]=[:]
        for patch in patches {if let before=patch.before {guard let buffer=buffers[patch.path],!buffer.saving,!buffer.readOnly else{throw EngineError(message:"Source editor unavailable. Preserve drafts and inspect recovery.")};live[before.identity]=ResourceEditorCapture(editor:buffer,source:buffer.text)}}
        guard restoring.values.allSatisfy({buffer in buffer.resourceDeleted && retainedResourceEditors.values.contains(where:{$0 === buffer}) && !buffers.values.contains(where:{$0 === buffer})}) else{throw EngineError(message:"Restoration must select a retained deleted editor. Inspect Source recovery.")}
        let editorPatches=patches.filter{!exactUTF8($0.path,absentOriginal) || $0.before != nil || $0.after != nil || buffers[$0.path] != nil}
        let routes=try routeResourceEditors(editorPatches,live:live,retained:restoring.mapValues{ResourceEditorCapture(editor:$0,source:$0.text)})
        let targets=routes.map{route->(ResourceEditorRoute<DocumentBuffer>,DocumentBuffer,SourceReplacement?) in
            let entry=route.to.flatMap{files[Data($0.utf8)]}
            let buffer=route.editor ?? DocumentBuffer(file:entry!.file,text:FileText(path:entry!.file.path,content:route.after!,hash:entry!.hash))
            let edit = route.after.flatMap { reviewedSourceReplacement(buffer.text, $0) }
            return (route,buffer,edit)
        }
        for (route,buffer,edit) in targets {
            if let path=route.to,!patches.contains(where:{exactUTF8($0.path,path)&&$0.before != nil}),buffers[path] != nil {throw EngineError(message:"A destination editor appeared after review. Inspect recovery.")}
            let probe = NativeSourceEdit(range: NSRange(location: edit?.from ?? 0, length: edit.map { $0.to - $0.from } ?? 0), text: edit?.text ?? "")
            if !(buffer.resourceDeleted && edit == nil),buffer.applySourceEdits != nil,buffer.canReflectWorkspaceEdits?([probe],buffer.text) != true {throw EngineError(message:"Finish composition before adopting source editors. Inspect recovery.")}
        }
        var addresses:[Data:String]=[:]
        for (route,buffer,_) in targets {
            let from=route.from.map(nativeSourceTab) ?? retainedResourceTab(buffer)
            addresses[Data(from.utf8)]=route.to.map(nativeSourceTab) ?? retainedResourceTab(buffer)
        }
        let adoptedLayout=try layout.remappingTabs(addresses)
        debugger?.resourceNamespaceChanged(routes)
        generation=UUID();loading.values.forEach{$0.cancel()};loading=[:]
        // Release every old URI before attaching any destination: swaps otherwise
        // collide with the other editor's still-live language subscription.
        for (_,buffer,_) in targets {buffer.language?.close();buffer.language=nil}
        for (route,_,_) in targets {if let path=route.from {buffers.removeValue(forKey:path)}}
        for (route,buffer,edit) in targets {
            guard let path=route.to,let entry=files[Data(path.utf8)] else{buffer.resourceDeleted=true;retainedResourceEditors[route.identity]=buffer;continue}
            let before=buffer.text
            if let edit, let after = route.after {
                if let adopt = buffer.adoptSourceDraft {
                    guard adopt(before, after, edit) else { throw EngineError(message:"Native source adoption failed. Preserve drafts and inspect recovery.") }
                } else {
                    buffer.selection = edit.reviewedSelection(buffer.selection)
                    buffer.text = after
                    let replacement = NativeSourceEdit(range: NSRange(location: edit.from, length: edit.to - edit.from), text: edit.text)
                    _ = buffer.reflectWorkspaceEdits?([replacement], before, after)
                }
            }
            buffer.file=entry.file;buffer.base=entry.saved.text!;buffer.hash=entry.hash;buffer.savedGuard=entry.save_guard;buffer.saveGuardReason=entry.save_guard==nil ? "Resource publication did not provide a physical save guard. Preserve the draft and read the exact saved source before another ordinary Save.":nil;buffer.saveHistoryAttempt=nil;buffer.resourceDeleted=false;buffer.unmaterializedHistoryDraft=false;buffer.error=""
            buffers[path]=buffer;retainedResourceEditors = retainedResourceEditors.filter{$0.value !== buffer}
            _ = retainBuffer(entry.file,text:FileText(path:path,content:route.after!,hash:entry.hash),engine:engine,existing:buffer)
        }
        layout=adoptedLayout
        return routes
    }
    func adoptCreatedSource(_ source:DocumentBuffer,file:FileNode,text:FileText,engine:Engine)throws->DocumentBuffer {
        guard buffers[file.path]==nil || (buffers[file.path] === source && source.isUntitledDraft),exactUTF8(source.text,text.content) else{throw EngineError(message:"Creation editor changed before adoption. Preserve its source and inspect the confirmed destination.")}
        let old=source.file.path,from=buffers[old] === source ? nativeSourceTab(old):retainedResourceTab(source)
        let adopted=try layout.remappingTabs([Data(from.utf8):nativeSourceTab(file.path)])
        debugger?.resourceNamespaceChanged([ResourceEditorRoute(identity:source.id.uuidString,from:source.resourceDeleted ? nil:old,to:file.path,before:source.text,after:source.text,editor:source)])
        sourceHistory.close();generation=UUID();loading.values.forEach{$0.cancel()};loading=[:]
        source.language?.close();source.language=nil
        if buffers[old] === source{buffers.removeValue(forKey:old)}
        retainedResourceEditors=retainedResourceEditors.filter{$0.value !== source}
        source.file=file;source.base=text.content;source.hash=text.hash;source.savedGuard=text.save_guard;source.saveGuardReason=nil;source.resourceDeleted=false;source.unmaterializedHistoryDraft=false;source.saveHistoryAttempt=nil;source.creationAttempt=nil;source.error=""
        _ = retainBuffer(file,text:text,engine:engine,existing:source);layout=adopted
        return source
    }
</ui:copy>

The remaining workspace operations reuse the adopted buffers and current namespace.
If Files fails during startup, an explicit retry against the same server can
confirm the reading already on screen. A different connection must acquire its
own source, even if it offers the same file path.

A fast Files response establishes scope while the startup text read stays live.
If that text arrives during the guarded read, display it immediately as a
read-only buffer. The guarded reply must match the displayed source and supply
permission before it can update that buffer. This lets a later permission reply
preserve the native editor and its view state.

<ui:copy id="simple-resource-adoption-apple-workspace">

    var status = ""
    var debugger: NativeDebugger?
    var engine: Engine?
    var address = ProcessInfo.processInfo.environment["HICKORY_API_ORIGIN"] ?? ""
    var connecting = false
    private var loading: NativeSourceMap<Task<DocumentBuffer, Error>> = [:]
    private var languageConnection: NativeLanguageConnection?
    private var newestOpen: [String: UUID] = [:]
    let agent = AgentSession()
    var conversations: [String: AgentSession] = [:]
    var tabRevealRequest = UUID()
    var allAgentSessions: [AgentSession] { [agent] + Array(conversations.values) }
    func agentSession(_ tab: String?) -> AgentSession? {
        guard let tab else { return nil }
        return tab == "agent" ? agent : conversations[tab]
    }
    func openConversation(_ tip: String? = nil, fork: Bool? = nil, origin: AgentSession? = nil) {
        if let tip, fork == nil, let existing = conversations.first(where: { pair in pair.value.sameConversation(tip) && layout.groups().contains { $0.tabs.containsTab(pair.key) } }) { show(existing.key); return }
        let origin = origin ?? agent
        let session = AgentSession()
        session.turns = origin.turns; session.messageForks = origin.messageForks
        session.selection = .init(id: tip, userFork: fork)
        session.openedTip = tip
        if fork == nil { session.conversationKey = origin.turns.first { $0.id == tip }?.session }
        if let fork, let tip, let turn = origin.turns.first(where: { $0.id == tip }) {
            guard fork || turn.answer != nil else { return }
            let source = fork ? turn.prompt : turn.answer!
            session.branchEdit = .init(turn: tip, user: fork, source: source, request: UUID().uuidString.replacingOccurrences(of: "-", with: "").lowercased())
            session.prompt = source
            if fork { session.selection = .init(id: turn.parent_id, userFork: turn.parent_id == nil ? nil : turn.parent_is_user == true ? true : origin.turns.first(where: { $0.id == turn.parent_id })?.answer != nil ? false : nil) }
        }
        session.provider = origin.provider; session.model = origin.model; session.effort = origin.effort
        session.captureContext = { [weak self] in
            guard let self else { throw EngineError(message: "Original agent workspace closed.") }
            return try nativeAgentContext(self)
        }
        let address = NativeTabIdentity.conversation(UUID()).address
        conversations[address] = session
        show(address)
    }
    func configureAgentContext(){agent.captureContext={ [weak self] in guard let self else{throw EngineError(message:"Original agent workspace closed.")};return try nativeAgentContext(self)}}
    let terminal = TerminalSession()
    let debugTerminal = TerminalSession()
    private var generation = UUID()
    var sourceNavigationEpoch:UUID {generation}
    var activeTab:String? {layout.nodes[focused]?.active}
    var active: String? {activeTab.map{NativeTabIdentity(address:$0).sourcePath ?? $0}}
    var currentBuffer: DocumentBuffer? {activeTab.flatMap{bufferForTab($0)}}
    var hasUnsavedChanges: Bool { gitResolution.hasPending || gitResolution.hasDraft || resourceRestoration.busy || resourceRestoration.hasPending || allAgentSessions.contains { !$0.prompt.isEmpty || !$0.attachments.isEmpty || $0.preparingMedia || $0.running } || (Array(buffers.values)+Array(retainedResourceEditors.values)).contains { $0.dirty || $0.saving } || debugger?.active == true }
    private func startRequestedReading(_ path: String?, engine next: Engine,
                                       isCurrent: @escaping () -> Bool) -> Task<Void, Never>? {
        guard let path, !path.isEmpty, nativeMediaKind(path) == nil, engine == nil, buffers.isEmpty else { return nil }
        return Task { [weak self] in
            guard let reply = try? await next.startupSource(path), !Task.isCancelled,
                  let self, self.connecting, isCurrent(), self.buffers.isEmpty,
                  self.engine == nil || self.engine?.origin == next.origin else { return }
            if self.engine != nil {
                guard exactUTF8(self.sourceRootAddress, reply.root_path),
                      reply.workspace_id.map({ exactUTF8(self.sourceWorkspaceID, $0) }) ?? true else { return }
            }
            let file = FileNode(name: (path as NSString).lastPathComponent, path: path, dir: false)
            let reading = StartupSourceObservation(origin: next.origin, root: reply.root_path, workspace: reply.workspace_id)
            self.buffers[path] = DocumentBuffer(file: file, text: FileText(path: path, content: reply.content, hash: ""), startupObservation: reading)
            self.showSource(path)
            self.status = "\(path) · waiting for workspace permissions"
        }
    }
    private func bindRequestedReading(_ buffer: DocumentBuffer, file: FileNode) async {
        guard buffer.startupObservation != nil, let engine else { return }
        let scope = generation
        let before = buffer.text, root = sourceRootAddress, workspace = sourceWorkspaceID
        let current = {
            self.generation == scope && self.engine?.origin == engine.origin
                && exactUTF8(self.sourceRootAddress, root) && exactUTF8(self.sourceWorkspaceID, workspace)
                && self.buffers[file.path] === buffer && buffer.startupObservation != nil && exactUTF8(buffer.text, before)
        }
        do {
            let text = try await engine.file(file)
            if current() { acceptRequestedReading(text, in: buffer, file: file, engine: engine) }
        } catch {
            if current() && currentBuffer === buffer {
                status = "\(error.localizedDescription) The file remains readable. Open it again in Files to retry permissions."
            }
        }
    }
    private func acceptRequestedReading(_ text: FileText, in buffer: DocumentBuffer, file: FileNode,
                                        engine: Engine) {
        guard let reading = buffer.startupObservation else { return }
        func notice(_ message: String) { if currentBuffer === buffer { status = message } }
        let root = sourceRootAddress, workspace = sourceWorkspaceID
        guard engine.origin == reading.origin, exactUTF8(root, reading.root),
              reading.workspace.map({ exactUTF8($0, workspace) }) ?? true else {
            notice("Workspace identity changed while opening \(file.path). Reconnect to read its current source.")
            return
        }
        guard exactUTF8(text.path, file.path), !buffer.dirty else {
            notice("Source identity changed while opening. Open the exact file in Files.")
            return
        }
        if let edit = reviewedSourceReplacement(buffer.text, text.content) {
            buffer.selection = edit.reviewedSelection(buffer.sourceEditorState?()?.selection ?? buffer.selection)
            buffer.base = text.content
            buffer.text = text.content
        }
        guard file.generated_by != nil || text.save_guard?.isEmpty == false else {
            let reason = text.save_guard_reason ?? "Source permission is unconfirmed. Refresh Files to retry."
            buffer.saveGuardReason = reason
            notice(reason)
            return
        }
        buffer.file = file
        buffer.hash = text.hash
        buffer.savedGuard = text.save_guard
        buffer.saveGuardReason = text.save_guard_reason
        buffer.startupObservation = nil
        _ = retainBuffer(file, text: text, engine: engine, existing: buffer)
        #if os(macOS) && HICKORY_EDITOR_COLLABORATION && canImport(HickoryRustEditor)
        buffer.rustEditor?.beginRoomWhenEligible()
        #elseif os(iOS) && HICKORY_IOS_RUST_EDITOR && HICKORY_EDITOR_COLLABORATION && canImport(HickoryRustEditor)
        buffer.mobileRustEditor?.beginRoomWhenEligible()
        #endif
        // The first text frame may have mounted before these readers were attached.
        // Confirming the same bytes does not emit another source revision.
        buffer.readTestSources()
        buffer.readCoverageSource()
        notice(file.path)
    }
    func connect(opening explicitPath: String? = nil) async -> Bool {
        guard !connecting else { return false }
        connecting = true; defer { connecting = false }
        do {
            let next = try Engine(address: address)
            if exclusiveWindow, windowConnectionLost, engine?.origin == next.origin {
                let renewed = try await SimpleWindowClaim.open(next)
                guard renewed.epoch == windowClaim?.epoch else {
                    throw EngineError(message: "This server no longer hosts the original workspace session. Open it in a new window.")
                }
                windowClaim = renewed
                return true
            }
            guard !hasUnsavedChanges else { status = "Save documents and send or clear draft messages before changing workspace servers."; return false }
            let admission: SimpleWindowClaim?
            if !exclusiveWindow {
                admission = nil
            } else if let windowClaim, windowClaim.active, windowClaim.origin == next.origin {
                admission = windowClaim
            } else {
                admission = try await SimpleWindowClaim.open(next)
            }
            let heldReading = engine == nil ? buffers.values.first(where: { $0.startupObservation?.origin == next.origin }) : nil
            let requestedPath = explicitPath ?? heldReading?.file.path
            var requestedScope = generation, requestedInteraction = paneInteraction
            let startupIsCurrent = { self.generation == requestedScope && self.paneInteraction == requestedInteraction }
            let startup = startRequestedReading(requestedPath, engine: next, isCurrent: startupIsCurrent)
            defer { startup?.cancel() }
            let tree: FileTree
            do { tree = try await next.files() }
            catch {
                await startup?.value
                if let requestedPath, buffers[requestedPath]?.startupObservation?.origin == next.origin {
                    windowClaim = admission
                    status = "\(error.localizedDescription) \(requestedPath) remains readable. Use Workspace Connection to retry the file tree."
                    return true
                }
                throw error
            }
            if admission?.active == false {
                throw EngineError(message: "Workspace connection ended. Reconnect to continue.")
            }
            windowClaim = admission
            let requestedTabIsCurrent = startupIsCurrent()
            let preview = requestedPath.flatMap { buffers[$0] }.flatMap { $0.startupObservation?.origin == next.origin ? $0 : nil }
            // The terminal renderer owns screen contents; reconnect by clearing the session ID.
            for session in conversations.values { session.resetHistory() }; conversations.removeAll()
            agent.resetHistory(); agent.totals = nil; agent.activity = [:]; agent.stopPending = false; agent.error = ""; terminal.id = nil; terminal.error = ""; debugTerminal.id = nil; debugTerminal.error = ""
            debugger?.close()
            for buffer in buffers.values { buffer.language?.close() }
            languageConnection?.close();languageConnection=nil
            sourceHistory.close();sourceRootAddress=nil;sourceWorkspaceID=nil;sourceTemplates.close();showProviderProject=false;analysis.stop(); analysis=WorkspaceAnalysis(); showAnalysis=false; profileMemberSearch=nil; showEverywhere=false;showTests=false;showReview=false;showHistory=false;showAttribution=false;showConstruction=false;showRecovery=false;gitAttribution.close();gitAttribution=GitAttributionModel(path:"");gitHistory.close();gitHistory=GitHistoryModel();gitReview.close();gitReview=GitReviewModel();gitResolution.reset();performanceRequest=nil;showCoverage=false;coverage.stop();coverage=SimpleCoverageState();testSources=TestSourcesModel();sourceTestIndex?.stop();sourceTestIndex=nil
            generation = UUID(); changes.reset(); search.invalidate(); showWorkspaceSearch = false; engine = next; debugger = NativeDebugger(engine: next)
            debugger?.onTerminal = { [weak self] id, source in
                guard let self, self.engine?.session === next.session else { return }
                self.showDebugTerminal(id, source: source)
            }
            if let debug=debugger {debug.sourceBuffers={ [weak self] in guard let self else{return []};return Array(self.buffers.values)+Array(self.retainedResourceEditors.values)};debug.onLocation={ [weak self,weak debug] location in guard let self,let debug else{return};let scope=self.generation;Task {[weak self,weak debug] in guard let self,let debug,self.generation==scope else{return};await self.revealDebug(location,debug:debug)}}}; sourceRootAddress=tree.root_path;sourceWorkspaceID=tree.workspace_id;rootFiles = tree.tree; navigationTrail = NavigationTrail(); retainedResourceEditors = [:]; loading.values.forEach { $0.cancel() }; loading = [:]
            if preview == nil { buffers = [:]; layout = PaneLayout.workspaceDefault(); focused = "document-group" }
            if requestedTabIsCurrent { requestedScope = generation; requestedInteraction = paneInteraction }
            filesRoot = tree.root
            folderFileTemplates = tree.file_templates ?? []
            filesRefreshing = false
            filesRefreshError = ""
            status = tree.root
            displayFolder(nil)
            if let requestedPath, !requestedPath.isEmpty {
                if let entry = treeEntry(requestedPath, in: rootFiles), !entry.file.dir {
                    displayFolder(entry.parent)
                    if let preview { await bindRequestedReading(preview, file: entry.file) }
                    else if startupIsCurrent() {
                        let opened = await activateFile(entry.file, recordNavigation: false, isCurrent: startupIsCurrent, forStartup: true)
                        if !opened && startupIsCurrent() { await startup?.value }
                    }
                } else {
                    status = "Requested file not found: \(requestedPath). Choose a file from the workspace tree."
                }
            } else if requestedPath == nil, startupIsCurrent() {
                openFolderReadme()
            }
            return true
        } catch { status = error.localizedDescription; return false }
    }
    @ObservationIgnored private var savedSourceRead = UUID()
    func refreshCurrentSource() async {
        guard let engine, let root = sourceRootAddress, let workspace = sourceWorkspaceID,
              let buffer = currentBuffer, buffer.startupObservation == nil,
              !buffer.saving, !buffer.resourceDeleted, !buffer.isUntitledDraft, buffer.gitComparison == nil,
              buffer.confirmLiveSave == nil,
              let file = treeEntry(buffer.file.path, in: rootFiles)?.file, !file.dir,
              file.doc_id == buffer.file.doc_id, file.generated_by == buffer.file.generated_by else { return }
        let request = UUID(), scope = generation, revision = buffer.sourceEditIdentity
        let base = buffer.base, guardToken = buffer.savedGuard
        savedSourceRead = request
        func current() -> Bool {
            !Task.isCancelled && generation == scope && savedSourceRead == request
                && exactUTF8(sourceRootAddress, root) && exactUTF8(sourceWorkspaceID, workspace)
                && currentBuffer === buffer && buffers[file.path] === buffer
                && buffer.sourceEditIdentity == revision && exactUTF8(buffer.base, base)
                && exactUTF8(buffer.savedGuard, guardToken) && !buffer.saving && !buffer.resourceDeleted
        }
        do {
            let saved = try await engine.file(file)
            guard current(), exactUTF8(saved.path, file.path) else { return }
            if buffer.dirty {
                if !exactUTF8(saved.content, base) || !exactUTF8(saved.save_guard, guardToken) {
                    status = "\(file.path) changed on disk. Your unsaved draft is still open."
                }
                return
            }
            if let change = reviewedSourceReplacement(base, saved.content) {
                if let state = buffer.sourceEditorState?(), state.composing || !exactUTF8(state.source, base) { return }
                if let adopt = buffer.adoptSourceDraft, !buffer.readOnly {
                    guard adopt(base, saved.content, change) else { return }
                } else {
                    buffer.selection = change.reviewedSelection(buffer.sourceEditorState?()?.selection ?? buffer.selection)
                    buffer.text = saved.content
                }
                status = "Reloaded \(file.path) from disk."
            }
            buffer.base = saved.content
            buffer.hash = saved.hash
            buffer.savedGuard = saved.save_guard
            buffer.saveGuardReason = saved.save_guard_reason
        } catch {
            if current() { status = "Could not check \(file.path) on disk. \(error.localizedDescription)" }
        }
    }
    func refresh() async {
        guard let engine else { return }
        let current = generation, ticket = UUID()
        filesRefreshTicket = ticket
        filesRefreshing = true
        filesRefreshError = ""
        do {
            let tree = try await engine.files()
            guard current == generation, filesRefreshTicket == ticket else { return }
            filesRoot = tree.root
            folderFileTemplates = tree.file_templates ?? []
            filesRefreshing = false
            sourceRootAddress = tree.root_path
            sourceWorkspaceID = tree.workspace_id
            rootFiles = tree.tree
            let folder = displayedFolder.flatMap { treeEntry($0.string, in: rootFiles)?.file }
            displayFolder(folder?.dir == true ? folder : nil)
            status = tree.root
            if !connecting, let buffer = buffers.values.first(where: { $0.startupObservation != nil }),
               let entry = treeEntry(buffer.file.path, in: rootFiles), !entry.file.dir {
                await bindRequestedReading(buffer, file: entry.file)
            } else {
                await refreshCurrentSource()
            }
        }
        catch {
            guard current == generation, filesRefreshTicket == ticket else { return }
            filesRefreshing = false
            if !Task.isCancelled {
                filesRefreshError = error.localizedDescription
                status = filesRefreshError
            }
        }
    }
</ui:copy>

Opening and saving retain request identity. A server switch rejects stale reads. Selecting a tab or changing the active tab in its pane retires that pane's pending open. The read can still populate the cache for a later visit. When focus moves to another pane, the first pane can finish opening its file without taking focus back. Navigation from a source result also checks the caller's lease before opening the file. Once the tab opens, a delayed position reveal belongs to that editor, its caret and viewport, and the current pane interaction.

Coverage, construction readings, saved search and test results may need the
destination bytes before they can validate a location. Capture the originating
editor and pane before reading, then hand off to the normal reveal only while
that choice is current. The handoff has its own editor identity because a
successful reveal deliberately changes tabs and selection.

A cross-file provider result can outlive a rename in a destination we have yet
to read. For an ordinary identifier without a captured destination revision,
compare the reported name and its boundaries at the returned UTF-16 coordinate
after opening the file. A longer renamed identifier can share the same prefix
and column. Keep the destination readable and ask for a fresh query if the name
fails this check. A captured source revision still supplies the check for
callers that already have one. Qualified labels keep their provider position
because they may describe names across several source tokens.

## Retain source before choosing a pane

Foreground file opening and background intelligence share one acquisition path. A pending read is keyed by workspace generation and path; after it returns, prefer any already available buffer so unsaved text cannot be overwritten. Confirm an intervening startup preview with that same authoritative response. If the response supplies text without a save guard for a first-open source, retain the text in a read-only preview so Refresh Files can retry permission. Retaining source attaches available capabilities without activating a pane. Only the foreground request changes layout and records navigation. Reconnecting cancels old acquisitions and prevents late results from entering the new workspace.

Closing a tab uses its own buffer even when another tab is active. Keep the
buffer and its native editor mounted while asking what to do. A choice applies
to the captured editor and draft revision. Saving uses the ordinary guarded
write or the existing Save As path for drafts that need a filename. Close only
after the same buffer is clean. Discard evicts the editor and its language
session so reopening reads saved bytes and cannot undo back into the draft.
The [focused close tests](../Tests/SaveTests.swift.md#check-dirty-tab-close-choices)
exercise these decisions.

<ui:copy id="simple-230bbf9308-1">
    func loadBuffer(_ file: FileNode, forStartup: Bool = false) async throws -> DocumentBuffer {
        if let buffer = buffers[file.path] { return buffer }
        if let pending = loading[file.path] { return try await pending.value }
        guard !file.dir, let engine else { throw EngineError(message:"Connect to the workspace and choose a file.") }
        let current = generation
        let root = sourceRootAddress, workspace = sourceWorkspaceID
        let pending = Task { @MainActor [weak self] () async throws -> DocumentBuffer in
            let text = try await engine.file(file)
            guard exactUTF8(text.path,file.path) else{throw EngineError(message:"File reply names a different source spelling. Its text was not attached to another editor; reopen the exact file.")}
            guard let self, self.generation == current else { throw CancellationError() }
            if forStartup {
                guard exactUTF8(self.sourceRootAddress, root), exactUTF8(self.sourceWorkspaceID, workspace) else { throw CancellationError() }
            }
            if let available = self.buffers[file.path] {
                self.acceptRequestedReading(text, in: available, file: file, engine: engine)
                return available
            }
            if forStartup, file.generated_by == nil, text.save_guard?.isEmpty != false, let root = self.sourceRootAddress {
                let reading = StartupSourceObservation(origin: engine.origin, root: root, workspace: self.sourceWorkspaceID)
                let buffer = DocumentBuffer(file: file, text: text, startupObservation: reading)
                buffer.saveGuardReason = text.save_guard_reason ?? "Source permission is unconfirmed. Refresh Files to retry."
                self.buffers[file.path] = buffer
                return buffer
            }
            return self.retainBuffer(file, text:text, engine:engine)
        }
        loading[file.path] = pending
        defer { if generation == current { loading.removeValue(forKey:file.path) } }
        return try await pending.value
    }
    func retainBuffer(_ file: FileNode, text: FileText, engine: Engine, existing:DocumentBuffer?=nil) -> DocumentBuffer {
        let buffer = existing ?? DocumentBuffer(file: file, text: text)
        buffer.confirmSourceAddress()
        buffers[file.path] = buffer
        buffer.openDiagramFile = { [weak self, weak buffer] href in
            guard let self, let buffer, self.buffers[buffer.file.path] === buffer else { return }
            guard let target = workspaceLinkTarget(href, relativeTo: buffer.file.path) else {
                self.status = "This link must point to a file in the workspace."
                return
            }
            let path = target.path, scope = self.generation, revision = buffer.sourceEditIdentity
            let preparation = self.beginSourceNavigationPreparation()
            Task {
                @MainActor func current() -> Bool {
                    self.generation == scope && self.buffers[buffer.file.path] === buffer && buffer.sourceEditIdentity == revision
                }
                guard current(), preparation() else { return }
                do {
                    let file: FileNode
                    if let listed = self.buffers[path]?.file ?? self.workspaceFile(path) { file = listed }
                    else {
                        file = try await engine.request("GET", "/api/files/entry", query: [URLQueryItem(name: "path", value: path)])
                    }
                    guard current(), preparation() else { return }
                    guard !file.dir, exactUTF8(file.path, path) else {
                        self.status = "Link targets must name an exact file in the workspace."
                        return
                    }
                    if let line = target.line {
                        await self.openSemanticLocation(SemanticLocation(uri: nativeDebugURI(path), line: line, character: 0),
                            allowDirty: true, linkedFile: file, isCurrent: current)
                    } else { _ = await self.activateFile(file, recordNavigation: true, isCurrent: current) }
                } catch {
                    if current(), preparation() { self.status = "Could not open \(path). \(error.localizedDescription)" }
                }
            }
        }
        buffer.rememberNavigation = { [weak self] from, to in self?.navigationTrail.record(from: from, to: to) }
        buffer.openSemanticLocation = { [weak self, weak buffer] location, current in
            Task {
                guard let self, let buffer else { return }
                await self.openSemanticLocation(location, isCurrent: {
                    self.buffers[buffer.file.path] === buffer && current()
                })
            }
        }
        if sourceTestIndex==nil {sourceTestIndex=SourceTestIndex {path,source in try await engine.request("POST","/api/tests/source-candidates",body:["path":path,"source":source])}}
        buffer.coverageSource=coverage
        buffer.inspectCoverage={ [weak self,weak buffer] line in guard let self,let buffer,!buffer.coverageRows().filter({$0.line==line}).isEmpty else{return};Task {await self.open(buffer.file);self.showCoverage=true}}
        buffer.testIndex=sourceTestIndex
        buffer.inspectTests={ [weak self,weak buffer] line in guard let self,let buffer else {return};Task {await self.inspectTestSource(buffer,line:line)}}
        buffer.receiptEngine = engine
        if languageConnection == nil {languageConnection=NativeLanguageConnection(engine:engine)}
        buffer.language = NativeLanguage(engine:engine,buffer:buffer,connection:languageConnection); buffer.language?.start()
        return buffer
    }
    // A read can populate the buffer cache after its pane selects another tab.
    // Only the pane's current open request can activate the newly read buffer.
    func openGitComparison(_ comparison: GitEditorComparison, current: @escaping () -> Bool) async -> Bool {
        guard let file = workspaceFile(comparison.path), !file.dir,
              await activateFile(file, recordNavigation: true, isCurrent: current), current(),
              let buffer = currentBuffer, exactUTF8(buffer.file.path, comparison.path) else { return false }
        buffer.gitComparison = comparison
        return true
    }

    func open(_ file: FileNode, recordNavigation: Bool = true) async {
        _ = await activateFile(file, recordNavigation: recordNavigation)
    }
    private func activateFile(_ file: FileNode, recordNavigation: Bool, isCurrent: (() -> Bool)? = nil,
                              forStartup: Bool = false) async -> Bool {
        guard isCurrent?() != false else { return false }
        if !file.dir, nativeMediaKind(file.path) != nil {
            showSource(file.path)
            status = file.path
            return true
        }
        let departed = currentSemanticLocation()
        if let existing = buffers[file.path] {
            showSource(file.path)
            let interaction = paneInteraction
            if recordNavigation, let arrived = currentSemanticLocation() { navigationTrail.record(from:departed,to:arrived) }
            if existing.startupObservation != nil { await bindRequestedReading(existing, file: file) }
            return isCurrent?() != false && paneInteraction == interaction && currentBuffer === existing
        }
        let current = generation
        let target = layout.groups().first(where: { $0.id == focused && !$0.tabs.containsUtility(.files) && $0.tabs != ["commit"] })?.id
            ?? layout.groups().first(where: { !$0.tabs.containsUtility(.files) && $0.tabs != ["commit"] })?.id ?? focused
        let request = UUID(), startingInteraction = paneInteraction
        newestOpen[target] = request
        if isCurrent == nil {
            paneInteraction = UUID()
            focused = target
        }
        func ownsPane() -> Bool {
            generation == current && newestOpen[target] == request && layout.groups().contains { $0.id == target }
                && (isCurrent == nil || (paneInteraction == startingInteraction && isCurrent?() == true))
        }
        defer { if newestOpen[target] == request { newestOpen.removeValue(forKey: target) } }
        do {
            let buffer = try await loadBuffer(file, forStartup: forStartup)
            guard ownsPane() else { return false }
            if isCurrent != nil { focused = target }
            if focused == target { paneInteraction = UUID() }
            layout.activateSource(file.path, in: target)
            if focused == target {
                status = buffer.startupObservation == nil ? file.path : (buffer.saveGuardReason ?? "Waiting for workspace permissions.")
                if recordNavigation, let arrived = currentSemanticLocation() { navigationTrail.record(from:departed,to:arrived) }
            }
            return focused == target
        } catch is CancellationError { return false }
        catch {
            if ownsPane(), isCurrent != nil || focused == target { status = "\(error.localizedDescription) Refresh files and try opening \(file.path) again." }
            return false
        }
    }
    func currentSemanticLocation() -> SemanticLocation? {
        guard let buffer = currentBuffer else { return nil }
        let position = languagePosition(buffer.text, buffer.selection.location)
        return SemanticLocation(uri: languageURI(buffer.file.path), line: position["line"]!, character: position["character"]!)
    }
    func navigateHistory(_ direction: Int) async {
        guard let location = navigationTrail.step(direction, current: currentSemanticLocation()) else { return }
        await openSemanticLocation(location, recordHistory: false, allowDirty: true)
    }
    @ObservationIgnored private var semanticReveal = UUID()
    @ObservationIgnored private var sourcePreparation = UUID()
    func beginSourceNavigationPreparation() -> () -> Bool {
        let choice = UUID(), scope = generation, interaction = paneInteraction
        let origin = currentBuffer, address = activeTab
        let owner = origin?.id, revision = origin?.sourceEditIdentity, selection = origin?.selection
        let viewport = origin?.sourceEditorState?()?.attached == true ? origin?.captureRecoveryViewport?() : nil
        sourcePreparation = choice
        semanticReveal = UUID()
        return { [weak self] in
            guard let self, !Task.isCancelled, self.generation == scope,
                  self.sourcePreparation == choice, self.paneInteraction == interaction else { return false }
            let visible = self.currentBuffer
            return exactUTF8(self.activeTab, address) && visible?.id == owner
                && visible?.sourceEditIdentity == revision && visible?.selection == selection
                && (viewport == nil || visible?.captureRecoveryViewport?() == viewport)
        }
    }
    private func matchesReportedIdentifier(_ name: String, in source: String, at offset: Int) -> Bool {
        func continuesIdentifier(_ scalar: Unicode.Scalar) -> Bool {
            scalar.properties.isIDContinue || scalar == "_" || scalar == "$"
        }
        let nameScalars = name.unicodeScalars
        guard let first = nameScalars.first,
              first.properties.isIDStart || first == "_" || first == "$",
              nameScalars.dropFirst().allSatisfy(continuesIdentifier) else { return true }
        let units = source.utf16, scalars = source.unicodeScalars
        guard let startUnit = units.index(units.startIndex, offsetBy: offset, limitedBy: units.endIndex),
              let endUnit = units.index(startUnit, offsetBy: name.utf16.count, limitedBy: units.endIndex),
              let start = startUnit.samePosition(in: scalars), let end = endUnit.samePosition(in: scalars),
              scalars[start..<end].elementsEqual(nameScalars) else { return false }
        let startsIdentifier = start == scalars.startIndex || !continuesIdentifier(scalars[scalars.index(before: start)])
        let endsIdentifier = end == scalars.endIndex || !continuesIdentifier(scalars[end])
        return startsIdentifier && endsIdentifier
    }
    func openSemanticLocation(_ location: SemanticLocation, recordHistory: Bool = true, allowDirty: Bool = false, expectedSource: String? = nil, selectionEnd: Int? = nil, linkedFile: FileNode? = nil, isCurrent: @escaping () -> Bool = {true}, onRevealed: () -> Void = {}) async {
        guard isCurrent(), !Task.isCancelled else { return }
        sourcePreparation = UUID()
        let departed = currentSemanticLocation()
        guard let path = location.path else { return }
        func find(_ nodes: [FileNode]) -> FileNode? {
            for node in nodes { if exactUTF8(node.path,path) { return node }; if let child = find(node.children ?? []) { return child } }; return nil
        }
        guard let file = buffers[path]?.file ?? linkedFile ?? find(rootFiles), !file.dir, exactUTF8(file.path, path) else { status = "Location not found: \(path). Refresh files and query again."; return }
        let current = generation, ticket = UUID()
        semanticReveal = ticket
        func ownsRequest() -> Bool {
            isCurrent() && !Task.isCancelled && generation == current && semanticReveal == ticket
        }
        guard await activateFile(file, recordNavigation: false, isCurrent: ownsRequest),
              ownsRequest(), exactUTF8(active,path), let buffer = buffers[path] else { return }
        if buffer.dirty && !allowDirty && departed?.path != path { status = "Save \(path) and query again before using a cross-file source position."; return }
        let source = buffer.text
        if let expectedSource, !exactUTF8(source,expectedSource) { status = "Source changed. Refresh the query before navigating."; return }
        guard let offset = languageOffset(source, ["line": location.line, "character": location.character]) else { status = "Location no longer fits \(path). Query again."; return }
        if recordHistory, expectedSource == nil, !exactUTF8(departed?.path, path), let name = location.name,
           !matchesReportedIdentifier(name, in: source, at: offset) {
            status = "Opened \(path). The reported symbol no longer matches. Query again."
            return
        }
        let interaction = paneInteraction, selection = buffer.selection, revision = buffer.sourceEditIdentity
        let viewport = buffer.sourceEditorState?()?.attached == true ? buffer.captureRecoveryViewport?() : nil
        func ownsEditor() -> Bool {
            ownsRequest() && paneInteraction == interaction && currentBuffer === buffer && buffers[path] === buffer
                && buffer.sourceEditIdentity == revision && exactUTF8(buffer.text, source) && buffer.selection == selection
                && (viewport == nil || buffer.captureRecoveryViewport?() == viewport)
                && (!buffer.dirty || allowDirty || exactUTF8(departed?.path, path))
        }
        for _ in 0..<20 {
            guard ownsEditor() else { return }
            let head = selectionEnd.map { min((source as NSString).length, max(offset, $0)) } ?? offset
            if buffer.selectSourceRange?(NSRange(location: offset, length: head - offset), source) == true { if recordHistory { navigationTrail.record(from: departed, to: location) }; buffer.focusSource?(); onRevealed(); return }
            try? await Task.sleep(for: .milliseconds(25))
        }
        if ownsEditor() { status = "Opened \(path); editor could not reveal the position. Query again once it is ready." }
    }
    private var debugReveal=UUID()
    func revealDebug(_ location:NativeDebugLocation,debug:NativeDebugger)async {
        guard debugger === debug,debug.locationCurrent(location) else{return}
        let path=location.path,scope=generation,ticket=UUID(),originFocus=focused,originActive=active,originBuffer=currentBuffer,originSelection=currentBuffer?.selection,originText=currentBuffer?.text
        let departed=currentSemanticLocation()
        debugReveal=ticket
        let current={self.generation==scope && self.debugReveal==ticket && self.debugger === debug && debug.locationCurrent(location)}
        let originCurrent={self.focused==originFocus && exactUTF8(self.active,originActive) && self.currentBuffer === originBuffer && self.currentBuffer?.selection==originSelection && exactUTF8(self.currentBuffer?.text,originText)}
        guard current() else{return}
        func find(_ nodes:[FileNode])->FileNode? {for node in nodes {if exactUTF8(node.path,path){return node};if let child=find(node.children ?? []){return child}};return nil}
        guard let file=buffers.values.first(where:{exactUTF8($0.file.path,path)})?.file ?? find(rootFiles),!file.dir else{status="Debugger source is not listed: \(path). Refresh files to read it.";return}
        do {
            let buffer=try await loadBuffer(file)
            guard current(),originCurrent() else{return}
            guard exactUTF8(buffer.file.path,path) else{status="Debugger source identity conflicts with a retained native address. Preserve drafts before reconciling its spelling.";return}
            showSource(path);status=path
            if let arrived=currentSemanticLocation(){navigationTrail.record(from:departed,to:arrived)}
            guard let proof=location.sourceHash,proof.range(of:"^[0-9a-f]{64}$",options:.regularExpression) != nil else{status=location.sourceReference.map{$0>0 ? "Opened \(path) without a position; this frame uses adapter-provided source reference \($0), not saved file bytes.":"Opened \(path) without a position; this frame has no captured source revision."} ?? "Opened \(path) without a position; this frame has no captured source revision.";return}
            guard debug.admitSourceReading(buffer,path:path,proof:proof),debug.sourceMatches(buffer),nativeSourceHash(buffer.text)==proof else{status="Opened \(path) without a position; current source identity or bytes are not a confirmed original launch/construction source.";return}
            let source=buffer.text,selection=buffer.selection,targetFocus=focused
            guard location.line>=0,languageOffset(source,["line":location.line,"character":0]) != nil else{status="Opened \(path); stopped position does not fit its captured source.";return}
            for _ in 0..<20 {
                guard current(),focused==targetFocus,exactUTF8(active,path),buffers[path] === buffer,exactUTF8(buffer.text,source),buffer.selection==selection,debug.sourceMatches(buffer) else{return}
                if buffer.revealDebugLine?(location.line)==true {status="Opened \(path); captured position accepted by the editor.";return}
                try? await Task.sleep(for:.milliseconds(25))
            }
            if current(){status="Opened \(path); captured position is waiting for an editor. Readable text is retained."}
        }catch{if current(){status=error.localizedDescription+" Debug source could not be opened; other buffers are retained."}}
    }
    private func showDebugTerminal(_ id: String, source: DocumentBuffer?) {
        debugTerminal.id = id
        debugTerminal.error = ""
        let tab = NativeUtilityTab.debugTerminal.rawValue
        let anchor = source.flatMap { buffer in
            layout.groups().first { pane in
                pane.tabs.contains { address in
                    bufferForTab(address) === buffer || agentSession(address)?.containsEditor(buffer) == true
                }
            }
        }
        var next = layout
        if let anchor, let destination = next.openAdjacent(tab, to: anchor.id, edge: "bottom", newID: UUID().uuidString) {
            adoptTabLayout(next, focus: destination)
            tabRevealRequest = UUID()
        } else {
            show(tab)
        }
    }

    func openTerminal() async {
        guard let engine else { status = "Connect to a workspace server before opening Terminal."; return }
        showUtility(.terminal); await terminal.open(using: engine)
    }
    func showSource(_ path:String){show(nativeSourceTab(path))}
    func showUtility(_ utility:NativeUtilityTab){if utility == .agent {openConversation()} else {show(utility.rawValue)}}
    func openCommitPane() {
        showReview = false
        showHistory = false
        showAttribution = false
        let tab = NativeUtilityTab.commit.rawValue
        let groups = layout.groups()
        if let existing = groups.first(where: { $0.tabs.containsUtility(.commit) }) {
            show(tab, in: existing.id)
            return
        }
        let editors = groups.filter { !$0.tabs.containsUtility(.files) && !$0.tabs.containsUtility(.agentHistory) }
        guard let anchor = editors.first(where: { $0.id == focused }) ?? editors.first ?? groups.first else { return }
        let destination = UUID().uuidString
        var next = layout
        guard next.split(anchor.id, axis: "vertical", newID: destination) != nil else { return }
        next.activate(tab, in: destination)
        adoptTabLayout(next, focus: destination)
        tabRevealRequest = UUID()
    }
    func show(_ tab: String, in group: String? = nil) {
        let history = tab == NativeUtilityTab.agentHistory.rawValue
        if tab == NativeUtilityTab.files.rawValue || history { hiddenFilesPane = nil }
        let groups = layout.groups()
        let target = group ?? groups.first(where: { $0.tabs.containsTab(tab) })?.id
            ?? (history ? groups.first(where: { $0.tabs.containsUtility(.files) })?.id ?? groups.first?.id : nil)
            ?? (tab != "files" ? groups.first(where: { $0.id == focused && !$0.tabs.containsUtility(.files) && !$0.tabs.containsUtility(.agentHistory) && $0.tabs != ["commit"] })?.id
                ?? groups.first(where: { !$0.tabs.containsUtility(.files) && !$0.tabs.containsUtility(.agentHistory) && $0.tabs != ["commit"] })?.id : nil) ?? focused
        guard groups.contains(where: { $0.id == target }) else { return }
        newestOpen.removeValue(forKey: target)
        paneInteraction = UUID()
        layout.activate(tab, in: target); focused = target; tabRevealRequest = UUID()
    }
    private func adoptTabLayout(_ next: PaneLayout, focus group: String? = nil) {
        let groups = next.groups()
        let retained = Set(groups.map(\.id))
        newestOpen = newestOpen.filter { id, _ in
            id != group && retained.contains(id) && exactUTF8(next.nodes[id]?.active, layout.nodes[id]?.active)
        }
        if group != nil || !exactUTF8(activeTab, next.nodes[focused]?.active) { paneInteraction = UUID() }
        layout = next
        focused = group ?? (retained.contains(focused) ? focused : groups[0].id)
    }
    func moveTab(_ tab: String, to group: String, before: String? = nil) {
        var next = layout
        next.move(tab, to: group, before: before)
        guard next.nodes != layout.nodes else { return }
        adoptTabLayout(next, focus: group)
    }
    @discardableResult func dockTab(_ tab: String, to group: String, edge: String) -> Bool {
        var next = layout
        guard let retained = next.dock(tab, to: group, edge: edge, newID: UUID().uuidString) else { return false }
        adoptTabLayout(next, focus: retained)
        return true
    }
    struct TabClosePrompt {
        let tab: String
        let bufferID: UUID
        let revision: UUID
        let name: String
        let saving: Bool
        let needsPath: Bool
    }
    var tabClosePrompt: TabClosePrompt?
    private var closeAfterSaveAs: TabClosePrompt?

    private func hasPendingNativeText(_ buffer: DocumentBuffer) -> Bool {
        guard let editor = buffer.sourceEditorState?(), editor.attached else { return false }
        return editor.composing || !exactUTF8(editor.source, buffer.text)
    }

    func close(_ tab: String) {
        if let session = agentSession(tab), !session.prompt.isEmpty || !session.attachments.isEmpty || session.preparingMedia || session.sending || session.canStop {
            status = session.canStop ? "Stop this request or wait for it to finish before closing its tab." : "Send or clear this conversation's draft before closing its tab."
            session.error = status
            return
        }
        if let buffer = bufferForTab(tab), buffer.saving || buffer.dirty || hasPendingNativeText(buffer) {
            tabClosePrompt = TabClosePrompt(tab: tab, bufferID: buffer.id, revision: buffer.sourceEditIdentity,
                                            name: buffer.file.name, saving: buffer.saving,
                                            needsPath: buffer.isUntitledDraft || buffer.resourceDeleted)
            return
        }
        if let session = agentSession(tab) { debugger?.retireAgentDraft(session.draft) }
        removeTab(tab)
        conversations.removeValue(forKey: tab)
    }

    private func closeTarget(_ prompt: TabClosePrompt) -> DocumentBuffer? {
        guard layout.groups().contains(where: { $0.tabs.containsTab(prompt.tab) }),
              let buffer = bufferForTab(prompt.tab), buffer.id == prompt.bufferID,
              buffer.sourceEditIdentity == prompt.revision, !buffer.saving else {
            status = "The tab or its edits changed. Review the tab and try closing again."
            return nil
        }
        return buffer
    }

    func discardAndClose(_ prompt: TabClosePrompt) {
        guard !prompt.saving, let buffer = closeTarget(prompt) else { return }
        removeTab(prompt.tab)
        buffer.language?.close()
        buffer.language = nil
        if buffers[buffer.file.path] === buffer { buffers.removeValue(forKey: buffer.file.path) }
        retainedResourceEditors = retainedResourceEditors.filter { $0.value !== buffer }
    }

    func saveAndClose(_ prompt: TabClosePrompt) async {
        guard !prompt.saving, let buffer = closeTarget(prompt) else { return }
        guard let engine else {
            status = "Connect to a workspace server to save \(prompt.name). The tab is still open."
            return
        }
        guard !hasPendingNativeText(buffer) else {
            status = "Finish editing \(prompt.name) before saving. The tab is still open."
            return
        }
        if buffer.isUntitledDraft || buffer.resourceDeleted {
            chooseFileCommand("Save As")
            closeAfterSaveAs = prompt
            return
        }
        await buffer.save(using: engine)
        guard closeTarget(prompt) === buffer, !buffer.dirty,
              !hasPendingNativeText(buffer), buffer.error.isEmpty else {
            if !buffer.error.isEmpty { status = buffer.error }
            else { status = "Review \(prompt.name) before closing. The tab is still open." }
            return
        }
        removeTab(prompt.tab)
    }

    private func removeTab(_ tab: String) {
        if let buffer = bufferForTab(tab) {
            buffer.retireAgentContext()
            sourceHistory.sourceClosed(buffer)
            sourceTemplates.sourceClosed(buffer)
            testSources.sourceClosed(buffer, workspace: self)
        }
        var next = layout
        next.remove(tab)
        #if os(macOS) && HICKORY_EDITOR_COLLABORATION && canImport(HickoryRustEditor)
        if !next.groups().contains(where: { $0.tabs.containsTab(tab) }) {
            bufferForTab(tab)?.rustEditor?.suspendRoom()
        }
        #elseif os(iOS) && HICKORY_IOS_RUST_EDITOR && HICKORY_EDITOR_COLLABORATION && canImport(HickoryRustEditor)
        if !next.groups().contains(where: { $0.tabs.containsTab(tab) }) {
            bufferForTab(tab)?.mobileRustEditor?.suspendRoom()
        }
        #endif
        adoptTabLayout(next)
    }
    func split(_ axis: String) {
        var next = layout
        if let retained = next.split(focused, axis: axis, newID: UUID().uuidString) {
            adoptTabLayout(next, focus: retained)
        }
    }
    func moveToNext() {
        let groups = layout.groups()
        guard let active=activeTab, let index = groups.firstIndex(where: { $0.id == focused }) else { return }
        let target = groups[(index + 1) % groups.count].id
        moveTab(active, to: target)
    }
    static let fileIcon = "doc.text"

    func tabIcon(_ tab: String) -> String {
        if let session = agentSession(tab) { return session.working() ? "arrow.triangle.2.circlepath" : "bubble.left" }
        switch NativeTabIdentity(address: tab).utility {
        case .files: return "folder"
        case .agentHistory: return "clock.arrow.circlepath"
        case .commit: return "checkmark.circle"
        case .terminal, .debugTerminal: return "terminal"
        default: return Self.fileIcon
        }
    }
    func label(_ tab: String) -> String {
        if let session = agentSession(tab) { return session.title }
        switch NativeTabIdentity(address:tab).utility{case .files:return "Files";case .agent:return "Agent";case .agentHistory:return "Agent History";case .commit:return "Commit";case .terminal:return "Terminal";case .debugTerminal:return "Debug Terminal";case nil:break}
        return (bufferForTab(tab)?.file.name ?? (tab as NSString).lastPathComponent) + (bufferForTab(tab)?.resourceDeleted == true ? " (retained)" : "") + (bufferForTab(tab)?.dirty == true ? " *" : "")
    }
    var savingAll = false
    var fileCommand: String?
    var folderCreationError = ""
    var isCreatingFolderChild: Bool { folderCreation != nil }
    private var folderCreation: (epoch: UUID, workspace: String, folder: String, directory: Bool, template: FolderFileTemplate?)?
    func requestFolderCreation(_ folder: String, epoch: UUID, directory: Bool = false, template: FolderFileTemplate? = nil) {
        guard generation == epoch, let identity = sourceWorkspaceID, !windowConnectionLost,
              folder.isEmpty || workspaceFile(folder)?.dir == true else { return }
        chooseFileCommand((directory ? "New folder" : "New " + (template?.label ?? "file")) + " in " + (folder.isEmpty ? filesRoot : folder))
        folderCreation = (generation, identity, folder, directory, template)
        filePath = template?.name ?? ""
    }
    private var filePathKey=NativeSourceKey("")
    var filePath:String {get{filePathKey.string}set{filePathKey=NativeSourceKey(newValue)}}
    func newTab() {
        let path = "Untitled-" + UUID().uuidString
        buffers[path] = DocumentBuffer(file: FileNode(name: "Untitled \(buffers.values.filter{$0.isUntitledDraft}.count + 1)", path: path, dir: false), text: FileText(path: path, content: "", hash: ""),isUntitledDraft:true)
        showSource(path)
    }
    func chooseFileCommand(_ command: String) {
        folderCreationError = ""
        folderCreation = nil
        closeAfterSaveAs = nil
        filePath = ""
        fileCommand = command
    }
    func cancelFileCommand() {
        folderCreation = nil
        closeAfterSaveAs = nil
        fileCommand = nil
        savingAll = false
    }
    func performFileCommand() async {
        guard let command = fileCommand, let engine else { status = "Connect to a workspace server first."; return }
        let path = filePath
        if let creation = folderCreation {
            guard creation.epoch == generation, creation.workspace == sourceWorkspaceID, !windowConnectionLost,
                  creation.folder.isEmpty || workspaceFile(creation.folder)?.dir == true else {
                cancelFileCommand(); status = "The workspace folder changed. Open its menu again."; return
            }
            guard !path.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty,
                  path != ".", path != "..", !path.contains("/"), !path.contains("\\") else {
                folderCreationError = "Enter a single file or folder name."; return
            }
            let destination = creation.folder.isEmpty ? path : creation.folder + "/" + path
            var body: [String: Any] = ["op": creation.directory ? "mkdir" : "create", "path": destination, "workspace_id": creation.workspace]
            if let template = creation.template { body["template"] = template.id }
            cancelFileCommand()
            do {
                struct Receipt: Decodable { let path: String }
                let _: Receipt = try await engine.request("POST", "/api/files/op", body: body)
                if generation == creation.epoch { await refresh() }
            } catch { if generation == creation.epoch { status = error.localizedDescription } }
            return
        }
        let closeRequest = closeAfterSaveAs
        closeAfterSaveAs = nil
        fileCommand = nil
        if command == "Save As" {
            let source = if let closeRequest { closeTarget(closeRequest) } else { currentBuffer }
            guard let source, !source.saving, !path.isEmpty else { return }
            if closeRequest == nil, exactUTF8(path,source.file.path),!source.resourceDeleted,!source.isUntitledDraft { await source.save(using: engine); return }
            source.saving = true; defer { source.saving = false }
            do {
                let created=try await createSourceCopy(source,path:path)
                if closeRequest != nil {
                    if !created.dirty, !hasPendingNativeText(created) {
                        removeTab(nativeSourceTab(created.file.path))
                    } else {
                        status = "Review \(created.file.name) before closing. The tab is still open."
                    }
                } else {
                    showSource(created.file.path)
                }
                await refresh()
                source.saving = false
                if savingAll { await saveAll() }
            } catch { status = "\(error.localizedDescription) Original edits are retained. Choose an unused path and retry Save As." }
        } else if let entry = treeEntry(path, in: rootFiles), !entry.file.dir {
            if currentBuffer == nil { displayFolder(entry.parent) }
            await open(entry.file)
        } else { status = "Path not found. Refresh and choose a path in this workspace." }
    }
    func saveAll() async {
        guard let engine else { return }
        savingAll = true
        for buffer in Array(buffers.values) where !buffer.isUntitledDraft { await buffer.save(using: engine) }
        if let draft = buffers.values.first(where: { $0.isUntitledDraft && $0.dirty }) {
            showSource(draft.file.path); chooseFileCommand("Save As")
        } else { savingAll = false }
    }
    func save() async {
        if currentBuffer?.isUntitledDraft == true || currentBuffer?.resourceDeleted == true { chooseFileCommand("Save As"); return }
        if let engine, let buffer = currentBuffer { await buffer.save(using: engine) }
    }
}
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="apps/apple-simple/Sources/Workspace.swift"><ui:paste select="#simple-230bbf9308-0"/><ui:paste select="#simple-resource-adoption-apple"/><ui:paste select="#simple-resource-adoption-apple-workspace"/><ui:paste select="#simple-230bbf9308-1"/></ui:file>

</ui:doc>
