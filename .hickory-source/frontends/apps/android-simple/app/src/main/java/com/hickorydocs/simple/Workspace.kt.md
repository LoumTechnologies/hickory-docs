<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Retain Compose text state outside layout composition

The read-only navigation epoch lets a fact reader reject work after a workspace switch. Semantic navigation also accepts a requester-lifetime guard; check it before opening, after acquisition and before a delayed source reveal. Match the selected tab through the source address mapping, so a file named `agent` reaches its own editor beside the Agent utility. A coordinate is still checked against the exact expected source. Report a completed reveal only after the editor accepts the source selection, so a fact reader does not close on a failed reveal.

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

Each document owns a TextFieldState, including selection and undo, while the ViewModel owns connections and layout. Initialize a new source caret at the top with the first viewport. Compose otherwise places the caret at the end of preloaded text. Explicit navigation and recovery can set their own selection on that state. Background requests retain a workspace generation so stale replies cannot populate a newly connected workspace.

When an activated link has no admitted workspace path, keep the editor
selection and show the reason in the existing workspace status.

The editor observes test discovery and coverage attachment separately. Startup
can promote the same buffer at the same address and text revision, so an
attachment must be observable before its first source-bound read can run.
A guarded read of the same workspace path can advance a read-only startup
preview to newer saved bytes. Apply the changed range to its existing Compose
text state so the tab and scroll owner stay in place.

A Files folder menu captures the current workspace identity and navigation epoch
when it opens a child-name prompt. The full root remains visible, including the
selected directory's expanded ancestors. Confirmation sends one namespace
operation with the selected optional engine template; a missing parent or
changed connection refuses creation. Refresh only after confirmed publication,
retaining the editor state.

File commands act on the connected workspace: path entry opens a file or directory, New Tab keeps an unnamed buffer, and Save As sends one strict, no-clobber complete-source request with captured construction ownership and physical guards. A confirmed receipt initializes its copy directly; no empty-create/read/legacy-write sequence remains. Existing destinations are never overwritten by Save As. Save All visits each named buffer; unnamed drafts ask for a path and failed saves retain their original edits. Refresh checks the current editor against the saved file. Apply an external change in place only for a clean, unchanged editor. A dirty editor keeps its draft and original save guard.

Reconnect clears the terminal session identity; the current terminal renderer owns its replay and has no workspace `screen` buffer to reset.

Confirmed resource adoption is a synchronous workspace operation. Capture the
local buffers and their saved baselines before publication; a changed connection,
draft, baseline or address refuses adoption without discarding local work. The
receipt gate in [resource editors](../../../../../../../../../resource-editors.md) validates the
whole saved namespace before routing. Retain deleted buffers separately and block
ordinary Save while absent. Surviving buffers receive confirmed file metadata and
saved baselines independently of draft text, then reuse the normal buffer wiring
to acquire a fresh path-bound language session. Map every tab in one namespace
transition, retaining deleted content under opaque read-only tab identities so
path reuse cannot substitute another editor. Refresh only the confirmed source
nodes in the full file index; keep the separately selected directory scope. Save
As cleanup likewise checks the original handle before removing an old address.
When that confirmed copy closes a deleted editor's last tab, retire its retained
handle as an explicit close; keeping it in the dirty-buffer guard would prevent
leaving a workspace after the text was safely copied. Refused or failed copies
retain the original tab, handle and draft. Never write a made-up saved baseline
to dismiss the guard, and never remove an independent buffer reusing the old path.
The existing menu's shared history transfers resource recovery identities only
after confirmed publication; preparation leaves the history stacks untouched.

Debugger source reads use the full workspace index independently of the displayed
directory. Show retained readable text before optional hash binding. Precise
scrolling requires the primary launch snapshot or an exact compiler-captured
mapping hash, plus the same paused frame, workspace, tab and retained text when
the renderer consumes it. Freshly loaded disk text is not a captured run source.
An unbound cross-file source remains readable with an explicit notice. Hash
agreement establishes source correspondence, not frozen runtime inputs or
execution coverage.

A folder open scopes Files immediately. Read its immediate README through the
ordinary file opener, and check the foreground navigation before applying the
result. Workspace startup uses the same default when it has no requested file.

Build reports belong to the terminal and workspace that started the build.
Poll only that build. Before selecting a compiler position, reread the saved
file, match the source hash and reject changed drafts or delayed navigation.

Next and Previous share the path-and-position order for provider reports
and verified compiler reports. Verify each compiler destination against its
saved bytes before opening it. An unavailable location stays readable in
Problems, while traversal continues to the next candidate. A superseding
request or editor interaction cancels the earlier jump.

<ui:copy id="simple-f6fdc8535c-0">
package com.hickorydocs.simple

import androidx.compose.foundation.text.input.TextFieldState
import androidx.compose.ui.text.TextRange
import androidx.compose.runtime.derivedStateOf
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateMapOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.ViewModel
import androidx.lifecycle.viewModelScope
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.launch
import kotlinx.coroutines.async
import java.util.UUID

internal const val FILE_LABEL_PREFIX = "▤ "

internal fun fileRenameInvalid(file: FileNode, name: String): Boolean =
    name.isBlank() || name == file.name || name == "." || name == ".." || '/' in name || '\\' in name

internal data class MultipleReplacement(
    val source: String,
    val edits: List<NativeSourceEdit>,
    val carets: List<NativeSourceEdit>,
)

internal interface MountedSourceHistory {
    fun canReplay(undo: Boolean): Boolean
    fun replay(undo: Boolean): Boolean
}

internal interface RetainedSourceDraft : AutoCloseable {
    val length: Int
    val modified: Boolean
    fun read(): String
    suspend fun captureForSave(): String
    fun markSaved()
    fun matches(expected: String): Boolean
    fun select(selection: TextRange): Boolean
    val canUndo: Boolean
    val canRedo: Boolean
    fun undo(): Boolean
    fun redo(): Boolean
    fun apply(edits: List<NativeSourceEdit>, selection: TextRange?): Boolean
}

internal interface WorkspaceLiveSource : AutoCloseable {
    suspend fun confirmSaved(engine: Engine)
}

class DocumentBuffer(file: FileNode, loaded: FileText, untitledDraft:Boolean=false,initialScroll:Int=0, startupObservation: Boolean = false) {
    // A literal filename never determines whether a source has an address.
    var isUntitledDraft by mutableStateOf(untitledDraft)
        internal set
    var startupObservation by mutableStateOf(startupObservation)
        internal set
    internal var isAgentDraft = false
    // Selection changes also advance sourceRevision. Fence launches only own text.
    private var agentDraftRevisionValue = 0L
    private var agentDraftRevisionPublished by mutableStateOf(0L)
    internal val agentDraftRevision: Long get() {
        agentDraftRevisionPublished
        return agentDraftRevisionValue
    }
    internal fun advanceAgentDraftRevision() { if (isAgentDraft) agentDraftRevisionValue++ }
    val debugIdentity=UUID.randomUUID().toString()
    // This intent token advances synchronously in owned edit/selection/undo
    // paths; source-equal undo cannot revive a reviewed template request.
    private var sourceRevisionValue=0L
    internal val selectionExpansion = SelectionExpansion()
    private var sourceRevisionPublished by mutableStateOf(0L)
    val sourceRevision:Long get(){sourceRevisionPublished;return sourceRevisionValue}
    fun advanceSourceRevision(publish:Boolean=true){sourceRevisionValue++;if(publish)publishSourceRevision()}
    fun publishSourceRevision() {
        sourceRevisionPublished = sourceRevisionValue
        if (isAgentDraft) agentDraftRevisionPublished = agentDraftRevisionValue
    }
    var file by mutableStateOf(file)
    var resourceDeleted by mutableStateOf(false)
    internal var recordedAuthorship by mutableStateOf<Triple<Long, String, RecordedAuthorship>?>(null)
    internal val currentAuthorship: RecordedAuthorship?
        get() = recordedAuthorship?.takeIf {
            it.first == sourceRevision && it.second == file.path && !resourceDeleted && !isUntitledDraft
        }?.third
    var unmaterializedHistoryDraft by mutableStateOf(false)
    val sourceScroll = androidx.compose.foundation.ScrollState(initialScroll)
    var recoveryBaseline:EditorRecoveryBaseline?=null
    var terminalOutputRevision by mutableStateOf<Long?>(null)
    var terminalOutput by mutableStateOf<Map<Int, String>>(emptyMap())
    var receiptEngine: Engine? = null
    var receiptSource by mutableStateOf("")
    var receipts by mutableStateOf<List<org.json.JSONObject>>(emptyList())
    var receiptNotice by mutableStateOf("")
    suspend fun refreshReceipts() {
        val engine = receiptEngine ?: return; val id = file.docID ?: return
        if (dirty) { receiptNotice = "Save current source to view matching recorded output."; return }
        val source = text; receiptNotice = "Loading recorded output…"
        try {
            val page = engine.request("GET", "/api/docs/$id/render")
            val expected = java.security.MessageDigest.getInstance("SHA-256").digest(source.toByteArray(Charsets.UTF_8)).joinToString("") { "%02x".format(it) }
            if (text != source || dirty || page.optString("document") != id || page.optString("source_hash").removePrefix("sha256:") != expected) {
                receiptNotice = "Recorded output belongs to another source revision. Save or refresh before retrying."; return
            }
            val blocks = page.optJSONArray("blocks") ?: org.json.JSONArray()
            receipts = (0 until blocks.length()).map { blocks.getJSONObject(it) }.filter { it.optString("kind") == "exec" }; receiptSource = source; receiptNotice = ""
        } catch (cancelled: kotlinx.coroutines.CancellationException) { throw cancelled }
        catch (_: Exception) { if (text == source) receiptNotice = "Recorded output unavailable. Retry after checking the server." }
    }
    fun recordedOutputPlacements(): Map<Int, String> {
        if (receiptSource != text || dirty) return emptyMap()
        val bytes = text.toByteArray(Charsets.UTF_8)
        val result = mutableMapOf<Int, String>()
        for (receipt in receipts) {
            val span = receipt.optJSONArray("span") ?: continue
            if (span.length() != 2 || span.optInt(0, -1) < 0 || span.optInt(1, -1) !in (span.optInt(0) + 1)..bytes.size) continue
            val events = receipt.optJSONArray("transcript")
            val chunks = (0 until (events?.length() ?: 0)).mapNotNull { events?.optJSONObject(it) }.filter { it.optString("kind") in listOf("out", "err", "stdout", "stderr") }.joinToString("") { it.optString("data") }
            val output = chunks.ifEmpty { if (receipt.isNull("recorded_output")) "" else receipt.optString("recorded_output") }
            if (output.isNotEmpty()) {
                val line = bytes.take(span.getInt(1) - 1).count { it == 10.toByte() }
                result[line] = result[line].orEmpty() + output
            }
        }
        return result
    }
    fun receiptsOn(line: Int): List<org.json.JSONObject> {
        if (receiptSource != text || dirty) return emptyList()
        val bytes = text.toByteArray(Charsets.UTF_8)
        return receipts.filter { block -> val span = block.optJSONArray("span"); span != null && span.length() == 2 && span.optInt(0, -1) in 0..bytes.size && span.optInt(1, -1) in span.getInt(0)..bytes.size && bytes.take(span.getInt(0)).count { it == 10.toByte() } == line }
    }
    var sourceTable by mutableStateOf<Int?>(null)
    var exposedEquation by mutableStateOf<Int?>(null)
    var gitComparison by mutableStateOf<EditorGitComparison?>(null)
    val tableHeights = mutableStateMapOf<Int, Int>()
    var tableSourceVisible by mutableStateOf(false)
    var inlineMarkup by mutableStateOf(InlineSnapshot(""))
    var rememberNavigation: ((SemanticLocation, SemanticLocation) -> Unit)? = null
    var openSemanticLocation: ((SemanticLocation, () -> Boolean) -> Unit)? = null
    var followWorkspaceLink: ((String) -> Unit)? = null
    var coverageSource by mutableStateOf<SimpleCoverageState?>(null)
    var inspectCoverage:((Int)->Unit)?=null
    var testIndex by mutableStateOf<SourceTestIndex?>(null)
    var inspectTests:((Int)->Unit)?=null
    var language: NativeLanguage? = null
    val state = TextFieldState(loaded.content, initialSelection = TextRange.Zero)
    val snippets=SourceSnippetController(this)
    internal var elementForm by mutableStateOf<NativeElementIntent?>(null)
    internal var elementLines by mutableStateOf<Pair<Long, Set<Int>>?>(null)
    var showSnippetTools by mutableStateOf(false)
    var focusSource: (() -> Unit)? = null
    var showCaretCompletions: (() -> Unit)? = null
    var showCaretSignature: (() -> Unit)? = null
    internal var sourcePosition by mutableStateOf<((Int) -> Pair<Long, Long>?)?>(null)
    internal var selectMountedSource: ((TextRange, String) -> Boolean)? = null
    internal var replaceMountedSelections: ((String) -> Boolean)? = null
    internal var mountedSourceHistory by mutableStateOf<MountedSourceHistory?>(null)
    internal var sourceEdited: ((String, List<NativeSourceEdit>, TextRange) -> Unit)? = null
    internal var liveSource: WorkspaceLiveSource? = null
    internal var liveSourceStatus by mutableStateOf<String?>(null)
    internal var retainedDraft by mutableStateOf<RetainedSourceDraft?>(null)
        private set
    private var retainedLength by mutableStateOf(0)
    private var retainedModified by mutableStateOf(false)
    private var retainedSelection by mutableStateOf(TextRange.Zero)
    internal val sourceLength get() = if (retainedDraft != null) retainedLength else state.text.length
    internal val sourceSelection get() = if (retainedDraft != null) retainedSelection else state.selection

    internal fun recordRetainedDraft(draft: RetainedSourceDraft, selection: TextRange) {
        check(retainedDraft == null || retainedDraft === draft)
        if (retainedDraft == null) {
            language?.close()
            language = null
        }
        retainedDraft = draft
        retainedLength = draft.length
        retainedModified = draft.modified
        retainedSelection = selection
        if (!applyingMulti) clearMulti()
        clearFolds()
        advanceSourceRevision()
    }

    internal fun recordRetainedSelection(selection: TextRange) {
        if (retainedDraft == null || retainedSelection == selection) return
        retainedSelection = selection
        advanceSourceRevision()
    }

    internal fun closeRetainedDraft() {
        closeLiveSource()
        retainedDraft?.close()
        retainedDraft = null
    }
    internal fun closeLiveSource() {
        liveSource?.close()
        liveSource = null
        liveSourceStatus = null
    }
    fun closeFind() { showFind = false; focusSource?.invoke() }
    var multiSource by mutableStateOf("")
    private var logicalSelections by mutableStateOf<List<NativeSourceEdit>>(emptyList())
    var multiSelectionRevision = 0L
        private set
    var multiRanges: List<NativeSourceEdit>
        get() = logicalSelections
        set(ranges) {
            if (logicalSelections == ranges) return
            logicalSelections = ranges.toList()
            multiSelectionRevision++
        }
    var multiText by mutableStateOf("")
    var showMulti by mutableStateOf(false)
    var applyingMulti = false
    fun selectRectangle() {
        val start = languagePosition(text, state.selection.min); val end = languagePosition(text, state.selection.max)
        if (end.getInt("line") - start.getInt("line") >= 256) return
        val rows = text.split('\n'); val left = minOf(start.getInt("character"), end.getInt("character")); val right = maxOf(start.getInt("character"), end.getInt("character"))
        val ranges = (start.getInt("line")..end.getInt("line")).map { line ->
            NativeSourceEdit(languageOffset(text, org.json.JSONObject().put("line", line).put("character", minOf(left, rows[line].length)))!!, languageOffset(text, org.json.JSONObject().put("line", line).put("character", minOf(right, rows[line].length)))!!, "")
        }
        selectMultiple(ranges, text)
    }
    fun addCursor(direction: Int) {
        val active = if (multiSource == text) multiRanges else emptyList()
        val anchor = (if (direction > 0) active.lastOrNull() else active.firstOrNull())?.from ?: state.selection.min
        val pos = languagePosition(text, anchor); val rows = text.split('\n'); val line = pos.getInt("line") + direction
        if (line !in rows.indices) return
        val at = languageOffset(text, org.json.JSONObject().put("line", line).put("character", minOf(pos.getInt("character"), rows[line].length)))!!
        selectMultiple((if (multiSource == text && multiRanges.isNotEmpty()) multiRanges else listOf(NativeSourceEdit(state.selection.min, state.selection.max, ""))) + NativeSourceEdit(at, at, ""), text)
    }
    fun clearMulti() { multiSource = ""; multiRanges = emptyList() }
    fun selectMultiple(ranges: List<NativeSourceEdit>, source: String, revealStructure: Boolean = true,
                       primary: TextRange? = null): Boolean {
        val sorted = ranges.map { it.copy(text = "") }.distinct().sortedBy { it.from }
        if (source != text || sorted.size !in 2..256 || !validSourceEdits(sorted, source.length)) return false
        val first = sorted.first()
        val selection = primary ?: TextRange(first.from, first.to)
        if (selection.min != first.from || selection.max != first.to) return false
        applyingMulti = true
        try { if (!selectSourceRange(selection, source, revealStructure)) return false; multiSource = source; multiRanges = sorted; return true }
        finally { applyingMulti = false }
    }
    fun replaceMultiple(replacement: String): Boolean {
        replaceMountedSelections?.let { return it(replacement) }
        val plan = prepareMultipleReplacement(replacement) ?: return false
        applyingMulti = true
        try {
            if (!applySourceEdits(plan.edits, plan.source)) return false
            finishMultipleReplacement(plan.carets)
            return true
        } finally { applyingMulti = false }
    }
    internal fun prepareMultipleReplacement(replacement: String): MultipleReplacement? {
        val ranges = multiRanges
        val source = multiSource
        if (readOnly || saving || state.composition != null || ranges.size < 2 || !matchesSource(source)) return null
        var delta = 0
        val carets = ranges.map { range ->
            val at = range.from + delta + replacement.length
            delta += replacement.length - (range.to - range.from)
            NativeSourceEdit(at, at, "")
        }
        return MultipleReplacement(source, ranges.map { it.copy(text = replacement) }, carets)
    }
    internal fun finishMultipleReplacement(carets: List<NativeSourceEdit>) {
        val source = text
        val projected = carets.map { caret ->
            val at = caret.from
            if (at > 0 && at < source.length && source[at - 1] == '\r' && source[at] == '\n') {
                caret.copy(from = at + 1, to = at + 1)
            } else caret
        }.distinct()
        if (sourceSelection != TextRange(projected.first().from) &&
            !selectSourceRange(projected.first().from, projected.first().to, source)) {
            clearMulti()
            return
        }
        if (projected.size > 1) { multiSource = source; multiRanges = projected } else clearMulti()
    }
    var showFind by mutableStateOf(false)
    var findQuery by mutableStateOf("")
    var findReplacement by mutableStateOf("")
    var findCase by mutableStateOf(false)
    var findRegex by mutableStateOf(false)
    fun selectSourceRange(from: Int, to: Int, source: String): Boolean =
        from >= 0 && from <= to && selectSourceRange(TextRange(from, to), source)
    internal fun selectSourceRange(selection: TextRange, source: String, revealStructure: Boolean = true): Boolean {
        val from = selection.min
        val to = selection.max
        if (!matchesSource(source) || state.composition != null || !validSourceEdits(listOf(NativeSourceEdit(from, to, "")), source.length)) return false
        retainedDraft?.let {
            if (!it.select(selection)) return false
            if (!applyingMulti) clearMulti()
            if (revealStructure) clearFolds()
            recordRetainedSelection(selection)
            return true
        }
        if (selectMountedSource?.invoke(selection, source) == false) return false
        if (!applyingMulti) clearMulti()
        val previousSelection=state.selection
        if (revealStructure) clearFolds()
        state.edit { this.selection = selection }
        if(state.selection!=previousSelection)advanceSourceRevision()
        if (!revealStructure) return true
        val selected=state.selection;val scroll=sourceScroll.value
        debugRevealSource=source;debugRevealCurrent={text==source&&state.selection==selected&&sourceScroll.value==scroll}
        debugReveal = source.take(from).count { it == '\n' } to ((debugReveal?.second ?: 0) + 1)
        return true
    }
    fun applySourceEdits(
        edits: List<NativeSourceEdit>,
        source: String,
        resultSelection: TextRange? = null,
        fromMountedEditor: Boolean = false,
    ): Boolean {
        if (readOnly || saving || !matchesSource(source) || state.composition != null || !(edits.isEmpty()&&resultSelection!=null||validSourceEdits(edits, source.length))) return false
        retainedDraft?.let { return it.apply(edits.sortedBy { edit -> edit.from }, resultSelection) }
        val previousSelection=state.selection
        val snippetBefore=snippets.captureBefore(source,state.selection)
        val resultLength=source.length+edits.sumOf {it.text.length-(it.to-it.from)}
        if(resultSelection!=null&&(resultSelection.min<0||resultSelection.max>resultLength))return false
        if (!applyingMulti) clearMulti()
        clearFolds()
        val ordered = edits.sortedBy { it.from }
        state.edit {
            // Inverse edits can insert multiple spans at the same offset.
            for (edit in ordered.asReversed()) replace(edit.from, edit.to, edit.text)
            if (resultSelection != null) selection = resultSelection
        }
        if(text!=source||state.selection!=previousSelection)advanceSourceRevision()
        snippets.finishTextChange(snippetBefore,text,state.selection);if(snippetBefore!=null)snippets.publish()
        if (!fromMountedEditor) sourceEdited?.invoke(source, ordered, state.selection)
        return true
    }
    var foldSource by mutableStateOf<String?>(null)
    var foldedLines by mutableStateOf<Set<Int>>(emptySet())
    fun activeFolds(): List<SimpleFold> = if (foldSource == text) simpleFoldRanges(text, file.path.substringAfterLast('.').lowercase() in listOf("md", "markdown")).filter { it.line in foldedLines } else emptyList()
    fun clearFolds() { foldSource = null; foldedLines = emptySet() }
    fun toggleFold(line: Int) {
        if (foldSource != text) clearFolds()
        foldSource = text
        foldedLines = if (line in foldedLines) foldedLines - line else foldedLines + line
    }
    internal var specificationCues by mutableStateOf<SpecificationCues?>(null)
    internal var specificationInspection by mutableStateOf<SpecificationInspectionRequest?>(null)
    internal val currentSpecificationPassages: List<ProjectedSpecificationPassage>
        get() = specificationCues?.takeIf {
            !dirty && !resourceDeleted && it.path == file.path && it.baseline == base
        }?.passages.orEmpty()
    var base by mutableStateOf(loaded.content)
    var hash = loaded.hash
    var saveGuard=loaded.saveGuard
    var saveGuardReason=loaded.saveGuardReason
    private var saveHistoryAttempt:SourceSaveAttempt?=null
    internal var creationAttempt:SourceCreationAttempt?=null
    var debugReveal by mutableStateOf<Pair<Int, Int>?>(null)
    var debugRevealSource:String?=null
    var debugRevealCurrent:()->Boolean={true}
    var saving by mutableStateOf(false)
    var error by mutableStateOf("")
    val text: String get() {
        val retained = retainedDraft ?: return state.text.toString()
        sourceRevision
        return retained.read()
    }
    internal fun matchesSource(expected: String): Boolean =
        retainedDraft?.matches(expected) ?: (text == expected)
    val dirty by derivedStateOf { if (retainedDraft != null) retainedModified else text != base }
    val readOnly get() = startupObservation || (resourceDeleted && !unmaterializedHistoryDraft) || file.generatedBy != null
    suspend fun save(engine: Engine) {
        if (resourceDeleted || !dirty || saving || readOnly) return
        liveSource?.let { it.confirmSaved(engine); return }
        val originalFile = file
        val previous = base
        val previousHash = hash
        val retained = retainedDraft
        val guard = saveGuard ?: run {
            error = saveGuardReason ?: "This source has no physical save authority. Reopen or compare it before saving; the draft is retained."
            return
        }
        fun current() = file === originalFile && saveGuard == guard && base == previous &&
            hash == previousHash && retainedDraft === retained && !readOnly && !resourceDeleted

        saving = true
        error = ""
        try {
            val prior = saveHistoryAttempt
            val attempt = if (retained != null && prior != null &&
                prior.matches(engine, originalFile.path, prior.source, previous, previousHash, guard) &&
                retained.matches(prior.source)
            ) prior else {
                val submitted = retained?.captureForSave() ?: text
                check(current()) { "The source address or saved baseline changed before Save." }
                prior?.takeIf { it.matches(engine, originalFile.path, submitted, previous, previousHash, guard) }
                    ?: SourceSaveAttempt(engine, originalFile.path, submitted, previous, previousHash, guard)
            }
            check(current()) { "The source address or saved baseline changed before Save." }
            saveHistoryAttempt = attempt
            val result = engine.saveSourceWithHistory(originalFile, attempt)
            check(current()) { "The source address or saved baseline changed during Save. Inspect history before adoption." }
            hash = result.hash
            base = attempt.source
            saveGuard = result.guard
            saveGuardReason = null
            saveHistoryAttempt = null
            retained?.markSaved()
            retainedModified = false
            error = result.notice
        } catch (cancelled: CancellationException) {
            throw cancelled
        } catch (failure: Exception) {
            error = "${failure.message} Your edits are retained. Copy them before closing; compare with disk before retrying."
        } finally {
            saving = false
        }
    }
}
class Workspace(private val backgroundScope: kotlinx.coroutines.CoroutineScope? = null) : ViewModel() {
    private val workspaceScope get() = backgroundScope ?: viewModelScope
    private var languageConnection: NativeLanguageConnection? = null
    val changes = WorkspaceChanges()
    var showWorkspaceSearch by mutableStateOf(false)
    val search = WorkspaceSearch()
    private var searchOpening = 0L
    suspend fun openSearchHit(hit: WorkspaceSearchHit) {
        val server = engine ?: return; val current = generation; val request = search.revision
        val choice = ++searchOpening
        val stillSearching = { generation == current && search.revision == request && searchOpening == choice }
        val foregroundCurrent = captureForegroundNavigation()
        fun find(nodes: List<FileNode>): FileNode? { nodes.forEach { if (it.path == hit.path) return it; find(it.children)?.let { child -> return child } }; return null }
        val file = (buffers[hit.path]?.file ?: find(rootFiles))?.takeUnless { it.dir } ?: run { search.notice = "File no longer listed. Refresh files and search again."; return }
        try {
            val source = buffers[hit.path]?.text ?: server.file(file).content
            if (!stillSearching() || !foregroundCurrent()) return
            val hash = kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) { java.security.MessageDigest.getInstance("SHA-256").digest(source.toByteArray(Charsets.UTF_8)).joinToString("") { "%02x".format(it) } }
            if (!stillSearching() || !foregroundCurrent()) return
            val character = hit.character
            if (hit.sourceHash == null || hash != hit.sourceHash.removePrefix("sha256:").lowercase() || character == null || hit.line < 1 || source.split("\n").getOrNull(hit.line - 1)?.trimEnd('\r') != hit.text.trimEnd('\r')) {
                search.notice = "Search source changed or its revision is unknown. Compare the editor with disk and search again."; return
            }
            // A background writer can change the saved text without editing the current buffer.
            val saved = server.file(file.copy(docID = null))
            if (!stillSearching() || !foregroundCurrent()) return
            if (saved.content != source) {
                search.notice = "The search source changed on disk. Search again before opening this result."
                return
            }
            if (buffers[hit.path]?.let { it.text != source } == true) {
                search.notice = "Search source changed in the editor. Compare it with disk and search again."
                return
            }
            openSemanticLocation(SemanticLocation(languageURI(hit.path), hit.line - 1, character),
                allowDirty = true, expectedSource = source, isCurrent = stillSearching,
                onRevealed = { showWorkspaceSearch = false })
        } catch (cancelled: CancellationException) { throw cancelled }
        catch (failure: Exception) { if (stillSearching() && foregroundCurrent()) search.notice = failure.message.orEmpty() }
    }
    var analysis by mutableStateOf(WorkspaceAnalysis()); private set
    var sourceTestIndex:SourceTestIndex?=null
    var sourceTemplates by mutableStateOf(SourceTemplatesModel())
    private var templatesVisible by mutableStateOf(false)
    var showTemplates:Boolean
        get()=templatesVisible
        set(value){if(!value&&templatesVisible)sourceTemplates.close();templatesVisible=value}
    var testSources by mutableStateOf(TestSourcesModel())
    var coverage by mutableStateOf(SimpleCoverageState())
    internal var performanceRequest by mutableStateOf<PerformancePanelRequest?>(null)
    private var coverageVisible by mutableStateOf(false)
    var showCoverage: Boolean
        get() = coverageVisible
        set(value) {
            if (!value) {
                if (coverageVisible) coverage.retireSourceLink()
                coverage.projectTarget = null
            }
            coverageVisible = value
        }
    private var testsVisible by mutableStateOf(false)
    // Every dismissal retires admission, including Escape/outside-click paths.
    // Reopening a floating reading cannot resurrect its earlier launch choice.
    var showTests:Boolean
        get()=testsVisible
        set(value){
            if(!value&&testsVisible){testSources.closeDebugPreparation();testSources.retirePointNavigation()}
            testsVisible=value
        }
    var showReview by mutableStateOf(false)
    var gitReview by mutableStateOf(GitReviewModel())
    var showHistory by mutableStateOf(false)
    var showRecovery by mutableStateOf(false)
    var showConstruction by mutableStateOf(false)
    var showAttribution by mutableStateOf(false)
    var gitAttribution by mutableStateOf(GitAttributionModel(""))
    var gitHistory by mutableStateOf(GitHistoryModel())
    internal var profileMemberSearch by mutableStateOf<ProfileMemberSearch?>(null)
    var showEverywhere by mutableStateOf(false)
    fun runCommand(action:suspend ()->Unit) {workspaceScope.launch {action()}}
    var showAnalysis by mutableStateOf(false)
    fun startAnalysis() {
        val model=analysis;val current=generation;val files=rootFiles
        workspaceScope.launch {model.run(files,{file->
            check(generation==current) {"Workspace changed. Run analysis again."};loadBuffer(file)
        },{file,source->
            check(generation==current) {"Workspace changed. Run analysis again."}
            val service=buffers[file.path]?.language ?: error("Language service unavailable. Retry analysis.")
            service.readOutline(source)
        })}
    }
    var showProblems by mutableStateOf(false)
    private data class BuildOwner(val engine: Engine, val workspace: String, val epoch: java.util.UUID,
                                  val manifest: String, val terminal: String)
    private var buildOwner by mutableStateOf<BuildOwner?>(null)
    private var buildReport by mutableStateOf<NativeBuildReport?>(null)
    private var buildFailure by mutableStateOf<String?>(null)
    private var buildJob: kotlinx.coroutines.Job? = null
    private var problemNavigation = 0L

    private fun ownsBuild(owner: BuildOwner) = buildOwner === owner && engine === owner.engine &&
        sourceNavigationEpoch == owner.epoch && engine?.sourceWorkspaceID == owner.workspace

    val buildProblems get() = buildOwner?.takeIf(::ownsBuild)?.let { buildReport?.diagnostics }.orEmpty()
    val completedBuildProblems get() = buildProblems.takeIf { buildReport?.done == true }.orEmpty()
    val buildProblemsNotice: String? get() = buildOwner?.takeIf(::ownsBuild)?.let {
        buildFailure ?: if (buildReport?.done == true) "Build finished" else "Reading build reports…"
    }

    fun watchBuild(server: Engine, identity: String, manifest: String, terminal: String) {
        if (engine !== server || server.sourceWorkspaceID != identity) return
        val owner = BuildOwner(server, identity, sourceNavigationEpoch, manifest, terminal)
        buildJob?.cancel()
        buildOwner = owner
        buildReport = null
        buildFailure = null
        buildJob = workspaceScope.launch {
            try {
                while (ownsBuild(owner)) {
                    val report = server.buildDiagnostics(manifest, identity, terminal)
                    if (!ownsBuild(owner)) return@launch
                    buildReport = report
                    if (report.done) return@launch
                    kotlinx.coroutines.delay(750)
                }
            } catch (cancelled: CancellationException) {
                throw cancelled
            } catch (error: Exception) {
                if (ownsBuild(owner)) buildFailure = error.message ?: "Could not read build reports."
            }
        }
    }

    private data class SavedBuildSource(val text: String, val hash: String)

    private fun cleanBuildDestination(path: String, expectedSource: String? = null): Boolean =
        buffers[path]?.let { buffer ->
            !buffer.dirty && !buffer.saving && !buffer.resourceDeleted && !buffer.isUntitledDraft &&
                (expectedSource == null || buffer.text == expectedSource)
        } ?: true

    private fun captureProblemEditor(): () -> Boolean {
        val origin = currentBuffer
        val revision = origin?.sourceRevision
        val selection = origin?.sourceSelection
        val scroll = origin?.sourceScroll?.value
        return {
            origin?.sourceRevision == revision && origin?.sourceSelection == selection && origin?.sourceScroll?.value == scroll
        }
    }

    private suspend fun revealBuildProblem(
        owner: BuildOwner, report: NativeBuildDiagnostic, current: () -> Boolean,
        foreground: () -> Boolean, editorCurrent: () -> Boolean, cache: MutableMap<String, SavedBuildSource?>,
    ): Boolean {
        fun ownsRequest() = current() && ownsBuild(owner) && editorCurrent()
        if (!ownsRequest() || !foreground() || !cleanBuildDestination(report.path)) return false
        val file = findFileNode(report.path, rootFiles)?.takeUnless { it.dir } ?: return false
        report.generatedLocation?.let { output ->
            val generated = findFileNode(output.path, rootFiles)?.takeUnless { it.dir } ?: return false
            if (!cleanBuildDestination(output.path) || output.sourceHash == null) return false
            val text = owner.engine.file(generated).content
            val hash = kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) { debugHash(text) }
            if (!ownsRequest() || !foreground() || hash != output.sourceHash ||
                !cleanBuildDestination(output.path, text)) return false
        }
        if (report.path !in cache) {
            val source = owner.engine.file(file).content
            val hash = kotlinx.coroutines.withContext(kotlinx.coroutines.Dispatchers.Default) { debugHash(source) }
            cache[report.path] = SavedBuildSource(source, hash)
        }
        val saved = cache[report.path] ?: return false
        if (!ownsRequest() || !foreground() || !cleanBuildDestination(report.path, saved.text)) return false
        val location = buildDiagnosticLocation(report, saved.text, saved.hash) ?: return false
        var revealed = false
        openSemanticLocation(location, expectedSource = saved.text, selectionEnd = report.end?.offsetIn(saved.text),
            isCurrent = { ownsRequest() && cleanBuildDestination(report.path, saved.text) },
            onRevealed = { revealed = true; showProblems = false })
        return revealed
    }

    suspend fun openBuildProblem(report: NativeBuildDiagnostic, generated: Boolean = false) {
        val owner = buildOwner ?: return
        if (!ownsBuild(owner) || report !in completedBuildProblems) return
        val location = (if (generated) report.compilerDiagnostic() else report) ?: return
        if (location.sourceHash == null) return
        val request = ++problemNavigation
        val foreground = captureForegroundNavigation()
        val editorCurrent = captureProblemEditor()
        fun current() = request == problemNavigation && ownsBuild(owner) && showProblems
        try {
            val revealed = revealBuildProblem(owner, location, ::current, foreground, editorCurrent, mutableMapOf())
            if (!revealed && current() && foreground() && editorCurrent()) {
                buildFailure = "Build source changed. Build again for a current location."
            }
        } catch (cancelled: CancellationException) {
            throw cancelled
        } catch (error: Exception) {
            if (current() && foreground() && editorCurrent()) buildFailure = error.message ?: "Could not open the build location."
        }
    }

    val problems: List<WorkspaceProblem> get() = buffers.values.sortedBy { it.file.path }.flatMap { buffer ->
        val language = buffer.language ?: return@flatMap emptyList()
        val matchesSource = language.diagnosticSource == buffer.text
        language.diagnostics.mapIndexed { index, diagnostic ->
            val source = if (diagnostic.location != null) language.diagnosticSource else null
            val current = source != null && matchesSource
            val location = if (current) diagnostic.location else null
            WorkspaceProblem("${buffer.file.path}:$index", buffer.file.path, diagnostic.message, diagnostic.severity, location, source, current)
        }
    }
    private suspend fun revealProviderProblem(problem: WorkspaceProblem, current: () -> Boolean): Boolean {
        val source = problem.source
        if (!current() || !problem.current || problem.location == null || source == null || buffers[problem.path]?.text != source) return false
        var revealed = false
        openSemanticLocation(problem.location, allowDirty = true, expectedSource = source,
            isCurrent = { current() && buffers[problem.path]?.text == source },
            onRevealed = { revealed = true; showProblems = false })
        return revealed
    }

    suspend fun openProblem(problem: WorkspaceProblem, precise: Boolean = true) {
        val request = ++problemNavigation
        if (!precise) { buffers[problem.path]?.let { open(it.file) }; return }
        if (!revealProviderProblem(problem) { request == problemNavigation } && request == problemNavigation) {
            status = "Problem source changed or its location is unversioned. Refresh diagnostics."
            showProblems = true
        }
    }

    private sealed interface ProblemTarget {
        val location: SemanticLocation
        data class Provider(val problem: WorkspaceProblem, override val location: SemanticLocation) : ProblemTarget
        data class Build(val report: NativeBuildDiagnostic, override val location: SemanticLocation) : ProblemTarget
    }

    suspend fun navigateProblem(direction: Int) {
        if (direction != -1 && direction != 1) return
        val request = ++problemNavigation
        val epoch = generation
        val owner = buildOwner?.takeIf(::ownsBuild)
        val foreground = captureForegroundNavigation()
        val editorCurrent = captureProblemEditor()
        fun current() = request == problemNavigation && generation == epoch
        val candidates = problems.mapNotNull { problem ->
            problem.location?.takeIf { problem.current }?.let { ProblemTarget.Provider(problem, it) }
        } + completedBuildProblems.mapNotNull { report ->
            if (report.sourceHash == null || report.line < 1 || report.column < 1 || !cleanBuildDestination(report.path)) null
            else ProblemTarget.Build(report, SemanticLocation(languageURI(report.path), report.line - 1, report.column - 1))
        }
        val savedSources = mutableMapOf<String, SavedBuildSource?>()
        for (candidate in workspaceProblemNavigationOrder(candidates, currentSemanticLocation(), direction) { it.location }) {
            if (!current() || !foreground() || !editorCurrent()) return
            val revealed = when (candidate) {
                is ProblemTarget.Provider -> revealProviderProblem(candidate.problem) { current() && editorCurrent() }
                is ProblemTarget.Build -> {
                    if (owner == null) continue
                    try {
                        revealBuildProblem(owner, candidate.report, ::current, foreground, editorCurrent, savedSources)
                    } catch (cancelled: CancellationException) {
                        throw cancelled
                    } catch (_: Exception) {
                        savedSources[candidate.report.path] = null
                        false
                    }
                }
            }
            if (revealed) return
        }
        if (current() && foreground() && editorCurrent()) {
            status = "No current source locations. Open Problems to read reports."
            showProblems = true
        }
    }
    var navigationTrail by mutableStateOf(NavigationTrail())
    var layout by mutableStateOf(PaneLayout.workspaceDefault())
    private var hiddenFilesPane by mutableStateOf<String?>(null)
    private val visibleDocumentPane: PaneNode?
        get() = layout.groups().firstOrNull { group -> bufferForTab(group.active) != null }
    val separateFilesPane: String?
        get() = if (visibleDocumentPane == null) null else layout.groups().firstOrNull { "files" in it.tabs && it.tabs.all { tab -> tab == "files" || tab == "agent-history" } }?.id
    val collapsedFilesPane: String?
        get() = hiddenFilesPane?.takeIf { it == separateFilesPane }

    fun toggleFilesPane() {
        val files = separateFilesPane ?: return
        hiddenFilesPane = if (collapsedFilesPane == null) files else null
        if (hiddenFilesPane != null && focused == files) {
            visibleDocumentPane?.let { focused = it.id }
        }
    }
    private var foregroundNavigation = 0L
    private var focusedGroup by mutableStateOf("document-group")
    var focused: String
        get() = focusedGroup
        set(value) {
            if (focusedGroup != value) foregroundNavigation++
            focusedGroup = value
        }
    internal fun captureForegroundNavigation(): () -> Boolean {
        val intent = foregroundNavigation
        return { foregroundNavigation == intent }
    }
    var filesRoot by mutableStateOf("Workspace")
        private set
    var filesRefreshing by mutableStateOf(false)
        private set
    var filesRefreshError by mutableStateOf("")
        private set
    private var filesRefreshTicket = 0
    var rootFiles by mutableStateOf<List<FileNode>>(emptyList())
    var files by mutableStateOf<List<FileNode>>(emptyList())
    var directoryScope by mutableStateOf("")
    val buffers = mutableStateMapOf<String, DocumentBuffer>()
</ui:copy>

## Capture a value namespace independently of a Compose key view

The post-publication staging lease and connected-reading execution lease share a retained source namespace capture. Bind buffer identity, text, revision, selection, baseline, metadata and deletion state. Compare a materialized key set: Compose SnapshotStateMap key views have identity equality, so comparing that view directly with ordinary Map keys falsely retires an unchanged namespace. This closure remains a guard, never permission to skip the engine's source/index checks.

## Adopt confirmed sources without replacing native editors

Capture drafts, saved baselines and the workspace lifetime before publication.
Validate the entire receipt and all local editors before committing a namespace.
The existing native view cache and text state remain attached to buffer identity.
Close old path-bound language sessions, then rewire surviving buffers through the
normal capability setup. Deleted dirty buffers still guard workspace switching.

Provider acquisition and resource publication share the same retained owner lease. Only the explicitly requested new path may appear during acquisition; seal its pristine handle before language synchronization and keep every original revision, baseline and guard fixed. The publication wrapper retains its stronger selection guard, while draft preparation already binds the originating selection and permits unrelated target selections without authorizing text changes.

<ui:copy id="simple-resource-adoption-android">
    val retainedResourceEditors=mutableMapOf<String,DocumentBuffer>()
    // Deleted tabs use opaque addresses: reusing a filesystem path must not
    // replace the old editor or silently redirect its unsaved text.
    val retainedResourceTabs=mutableStateMapOf<String,DocumentBuffer>()
    val resourceChanges=ResourceChangeReview()
    val gitResolution=GitResolutionModel()
    val sourceHistory=SourceHistoryModel()
    val editorRecovery=EditorRecoveryModel()
    val behaviorReading=BehaviorReadingModel()
    fun reviewResourceHistory(record:String,workspace:String,current:()->Boolean,published:(String,String)->Unit){
        showRecovery=true
        workspaceScope.launch{resourceChanges.openHistory(this@Workspace,record,workspace,current,published)}
    }
    fun bufferForTab(tab:String?):DocumentBuffer? {if(tab==null)return null;val identity=tabIdentity(tab);return if(identity is SourceTabIdentity.Source)buffers[identity.path] ?: retainedResourceTabs[tab] else null}
    internal fun workspaceFile(path: String): FileNode? = findFileNode(path, rootFiles)

    private var fileGitPaths by mutableStateOf(emptySet<String>())
    private var fileGitEpoch by mutableStateOf<UUID?>(null)

    suspend fun readFileGitChanges(epoch: UUID) {
        val server = engine ?: return
        if (server.sourceWorkspaceID == null || windowConnectionLost) return
        val paths = try {
            reviewChanges(server.request("GET", "/api/git/changes")).files.map { it.path }.toSet()
        } catch (cancelled: CancellationException) {
            throw cancelled
        } catch (_: Exception) {
            emptySet()
        }
        if (epoch == generation && server === engine && !windowConnectionLost) {
            fileGitPaths = paths
            fileGitEpoch = epoch
        }
    }

    fun fileTabTarget(tab: String): FileNode? = bufferForTab(tab)
        ?.takeUnless { it.isUntitledDraft || it.resourceDeleted }?.let { workspaceFile(it.file.path) }

    fun fileHasUncommittedChanges(path: String): Boolean = fileGitEpoch == generation && path in fileGitPaths

    fun fileHasProblems(path: String): Boolean {
        val buffer = buffers[path]
        val language = buffer?.language
        if (buffer != null && language != null && language.diagnosticSource == buffer.text &&
            language.diagnostics.any { it.location != null }) return true
        if (buffer?.dirty == true) return false
        return buildProblems.any { report ->
            listOfNotNull(report, report.compilerDiagnostic()).any { location ->
                location.path == path && location.sourceHash != null &&
                    (buffer == null || buffer.hash.isEmpty() || buffer.hash.removePrefix("sha256:") == location.sourceHash)
            }
        }
    }

    fun fileMenuWritable(file: FileNode): Boolean = engine?.sourceWorkspaceID != null && !windowConnectionLost &&
        !file.dir && file.generatedBy == null && workspaceFile(file.path)?.dir == false &&
        buffers[file.path]?.readOnly != true && buffers[file.path]?.saving != true

    suspend fun reviewFileAction(file: FileNode, epoch: UUID, name: String? = null) {
        val server = engine
        val current = { engine === server && generation == epoch && !windowConnectionLost }
        if (!current() || !fileMenuWritable(file)) {
            status = "The selected file changed. Open its menu again."
            return
        }
        if (name != null && fileRenameInvalid(file, name)) return
        val uri = languageURI(file.path)
        val change = org.json.JSONObject()
        val title = if (name == null) {
            change.put("kind", "delete").put("uri", uri)
            "Delete ${file.path}"
        } else {
            val prefix = file.path.substringBeforeLast('/', "").let { if (it.isEmpty()) it else "$it/" }
            change.put("kind", "rename").put("oldUri", uri).put("newUri", languageURI(prefix + name))
            "Rename ${file.path} to $name"
        }
        val edit = org.json.JSONObject().put("documentChanges", org.json.JSONArray().put(change))
        resourceChanges.prepare(this, title, edit, current)
        if (current()) showRecovery = true
    }

    private fun findFileNode(path: String, tree: List<FileNode>): FileNode? =
        tree.firstNotNullOfOrNull { if (it.path == path) it else findFileNode(path, it.children) }

    var providerProjectRequest by mutableStateOf<Pair<UUID, String>?>(null)

    fun requestProject(folder: String) {
        if (!windowConnectionLost && engine?.sourceWorkspaceID != null && workspaceFolder(folder) != null) {
            providerProjectRequest = sourceNavigationEpoch to folder
        }
    }

    fun workspaceFolder(path: String): List<FileNode>? =
        if (path.isEmpty()) rootFiles else findFileNode(path, rootFiles)?.takeIf { it.dir }?.children

    fun openWorkspaceFolder(path: String) {
        if (engine == null || windowConnectionLost) return
        val folder = workspaceFolder(path) ?: run {
            status = "This folder is no longer listed. Choose another folder."
            return
        }
        directoryScope = path
        files = folder
        show("files")
        openFolderReadme()
    }

    private fun openFolderReadme() {
        val readme = files.firstOrNull { !it.dir && it.name == "README.md" } ?: return
        val scope = generation
        val navigationCurrent = captureForegroundNavigation()
        val workspaceCurrent = { generation == scope && !windowConnectionLost }
        workspaceScope.launch {
            if (navigationCurrent()) activateFile(readme, recordNavigation = false, isCurrent = workspaceCurrent)
        }
    }

    private fun scopedFiles(tree:List<FileNode>):List<FileNode>{
        if(directoryScope.isEmpty())return tree
        return findFileNode(directoryScope, tree)?.takeIf { it.dir }?.children ?: emptyList()
    }
    private fun resourceTree(patches:List<ResourceEditorPatch>,published:Collection<ResourcePublishedFile<FileNode>>):List<FileNode>{
        val paths=patches.map{it.path}.toSet()
        fun prune(nodes:List<FileNode>):List<FileNode> = nodes.mapNotNull{node->if(!node.dir&&node.path in paths)null else node.copy(children=prune(node.children))}
        fun insert(nodes:List<FileNode>,file:FileNode,parts:List<String>,depth:Int):List<FileNode>{
            if(depth==parts.lastIndex){check(nodes.none{it.path==file.path}){"A directory occupies a published source address. Refresh files and inspect recovery."};return nodes+file}
            val path=parts.take(depth+1).joinToString("/");val previous=nodes.find{it.path==path}
            check(previous==null||previous.dir){"A parent changed in the file index. Refresh files and inspect recovery."}
            val parent=previous ?: FileNode(parts[depth],path,true,emptyList(),null,null)
            val next=parent.copy(children=insert(parent.children,file,parts,depth+1))
            return if(previous==null)nodes+next else nodes.map{if(it===previous)next else it}
        }
        var tree=prune(rootFiles)
        for(entry in published)tree=insert(tree,entry.file,entry.file.path.split('/'),0)
        return tree
    }
    internal fun sourceAcquisitionLease(protectSelection:Boolean=false,external:()->Boolean={true}):SourceAcquisitionLease {
        val epoch=generation;val server=engine;val addresses=buffers.toMutableMap();val retained=retainedResourceEditors.toMap();val tabs=retainedResourceTabs.toMap()
        data class Captured(val buffer:DocumentBuffer,val revision:Long,val source:String,val base:String,val hash:String,val guard:String?,val file:FileNode,val deleted:Boolean,val untitled:Boolean,val selection:TextRange,val readOnly:Boolean)
        fun capture(b:DocumentBuffer)=Captured(b,b.sourceRevision,b.text,b.base,b.hash,b.saveGuard,b.file,b.resourceDeleted,b.isUntitledDraft,b.state.selection,b.readOnly)
        val snapshots=(addresses.values+retained.values+tabs.values).distinct().map(::capture).toMutableList()
        fun same(current:Map<String,DocumentBuffer>,before:Map<String,DocumentBuffer>)=current.size==before.size&&before.all{(path,b)->current[path]===b}
        fun current(allowing:String?)=external()&&generation==epoch&&engine===server&&addresses.all{(path,b)->buffers[path]===b}&&buffers.all{(path,b)->addresses[path]===b||path==allowing}&&same(retainedResourceEditors,retained)&&same(retainedResourceTabs,tabs)&&snapshots.all{s->val b=s.buffer;b.sourceRevision==s.revision&&b.text==s.source&&b.base==s.base&&b.hash==s.hash&&b.saveGuard==s.guard&&b.file===s.file&&b.resourceDeleted==s.deleted&&b.isUntitledDraft==s.untitled&&b.readOnly==s.readOnly&&(!protectSelection||b.state.selection==s.selection)&&!b.saving&&b.state.composition==null}
        return SourceAcquisitionLease(::current){path,b->check(current(path)&&buffers[path]===b){"Original source owners changed during acquisition."};if(addresses[path]!==b){addresses[path]=b;snapshots.add(capture(b))}}
    }
    internal fun captureRetainedSourceNamespace():()->Boolean {
        val lease=sourceAcquisitionLease(protectSelection=true);return {lease.current()}
    }
    fun captureResourceEditors(patches:List<ResourceEditorPatch>,restoring:Map<String,DocumentBuffer> = emptyMap()):()->Boolean {
        val paths=patches.associate{it.path to buffers[it.path]}
        data class Capture(val buffer:DocumentBuffer,val text:String,val base:String,val hash:String,val file:FileNode)
        val captures=(paths.values.filterNotNull()+restoring.values).distinct().map{Capture(it,it.text,it.base,it.hash,it.file)}
        val session=generation
        return {generation==session&&paths.all{(path,buffer)->buffers[path]===buffer}&&captures.all{it.buffer.text==it.text&&it.buffer.base==it.base&&it.buffer.hash==it.hash&&it.buffer.file===it.file&&!it.buffer.saving}}
    }
    fun adoptResourceReceipt(patches:List<ResourceEditorPatch>,receipt:ResourcePublication<FileNode>,request:String,workspace:String,context:String,expected:Map<String,ResourceSaved>,current:()->Boolean,restoring:Map<String,DocumentBuffer> = emptyMap(),absentOriginal:String?=null):List<ResourceEditorRoute<DocumentBuffer>> {
        val server=engine ?: error("Reconnect and inspect Source recovery before changing editors.")
        check(current()) {"Editor drafts or baselines changed after review. Preserve them and inspect Source recovery."}
        val files=confirmedResourceFiles(patches,receipt,request,workspace,context,expected){it.path to (!it.dir&&it.generatedBy==null)}
        val nextTree=resourceTree(patches,files.values)
        val live=patches.mapNotNull{patch->patch.before?.let{before->val buffer=buffers[patch.path] ?: error("Source editor unavailable. Inspect recovery.");check(!buffer.saving&&!buffer.readOnly){"Source editor is saving or read-only. Inspect recovery."};before.identity to ResourceEditorCapture(buffer,buffer.text)}}.toMap()
        check(restoring.values.all{buffer->buffer.resourceDeleted&&retainedResourceEditors.values.any{it===buffer}&&buffers.values.none{it===buffer}}){"Restoration must select a retained deleted editor. Inspect Source recovery."}
        val editorPatches=patches.filter{it.path!=absentOriginal||it.before!=null||it.after!=null||buffers.containsKey(it.path)}
        val routes=routeResourceEditors(editorPatches,live,restoring.mapValues{ResourceEditorCapture(it.value,it.value.text)})
        val targets=routes.map{route->val entry=route.to?.let{files.getValue(it)};route to (route.editor ?: DocumentBuffer(entry!!.file,FileText(route.after!!,entry.hash,entry.saveGuard)))}
        for((route,buffer) in targets){
            check(buffer.state.composition==null){"Finish composition before adopting source editors. Inspect recovery."}
            check(route.to==null||patches.any{it.path==route.to&&it.before!=null}||!buffers.containsKey(route.to)){"A destination editor appeared after review. Inspect recovery."}
        }
        val addresses=linkedMapOf<String,String>()
        for((route,buffer) in targets){
            val destination=route.to?.let(::sourceTab) ?: ("deleted-resource:"+UUID.randomUUID())
            route.from?.let{addresses[sourceTab(it)]=destination}
            retainedResourceTabs.filterValues{it===buffer}.keys.forEach{addresses[it]=destination}
        }
        val nextLayout=layout.copy(nodes=layout.nodes.mapValues{(_,node)->node.copy(tabs=node.tabs.map{addresses[it] ?: it},active=node.active?.let{addresses[it] ?: it})})
        debugger?.resourceSourcesChanged(targets.map{(route,buffer)->NativeSourceRoute(buffer.debugIdentity,route.from,route.to,route.after,route.to?.let{path->files.getValue(path).saved.text==route.after}==true)})
        sourceTemplates.close();sourceHistory.close()
        targets.forEach{(_,buffer)->buffer.advanceSourceRevision()}
        generation=UUID.randomUUID();loading.values.forEach{it.cancel()};loading.clear();newestOpen.clear()
        // Retire the whole URI namespace before attaching destinations, including swaps.
        for((_,buffer) in targets){buffer.language?.close();buffer.language=null}
        for((route,_) in targets)route.from?.let{buffers.remove(it)}
        for((route,buffer) in targets){
            val path=route.to
            if(path==null){buffer.resourceDeleted=true;retainedResourceEditors[route.identity]=buffer;route.from?.let{retainedResourceTabs[addresses.getValue(sourceTab(it))]=buffer};continue}
            val entry=files.getValue(path)
            reviewedSourceReplacement(buffer.text, route.after!!)?.let { edit ->
                val selected = edit.reviewedSelection(buffer.state.selection)
                buffer.state.edit {
                    replace(edit.from, edit.to, edit.text)
                    selection = selected
                }
            }
            buffer.file=entry.file;buffer.base=entry.saved.text!!;buffer.hash=entry.hash;buffer.saveGuard=entry.saveGuard;buffer.saveGuardReason=if(entry.saveGuard==null)"Resource receipt lacks physical save authority. Reopen or compare before ordinary Save." else null;buffer.resourceDeleted=false;buffer.unmaterializedHistoryDraft=false;buffer.error=""
            buffers[path]=buffer;retainedResourceEditors.entries.removeAll{it.value===buffer}
            retainedResourceTabs.entries.removeAll{it.value===buffer}
            retainBuffer(entry.file,FileText(route.after!!,entry.hash,entry.saveGuard),server,buffer)
        }
        layout=nextLayout
        rootFiles=nextTree;this.files=scopedFiles(nextTree)
        return routes
    }
</ui:copy>

The remaining workspace operations reuse the adopted buffers and current namespace.

Files may arrive before the requested text. A failed guarded read leaves the
independent text request running as long as that launch still owns the pane.
If the read supplies bytes without a save guard, keep them in a read-only
preview. Refresh Files can confirm authority in that same editor.

Read the requested path and its file tree independently. An early observation
may mount text before Files lists the destination. Keep that editor read-only
until the normal source endpoint confirms permission and matching bytes in the
same workspace. Then attach capabilities to its existing selection, scroll and
history. A failed Files read leaves the observation visible and offers Refresh
Files. A changed revision waits for a deliberate reopen. Retain the complete
confirmed tree for workspace operations while displaying the requested file's
containing folder.

Separate reading a file from activating its tab. Each document group keeps its
latest opening request until a user chooses another tab there, so a delayed
read can retain its buffer without replacing the visible draft. A request
still belongs to its original group when focus moves to another pane.
Moving and closing tabs retire requests only in panes whose displayed tab
changes, or where a drop explicitly activates a destination tab.
Semantic navigation also checks that its provider selection remains current
before activating a destination. Loading the destination can still populate the
cache after that selection is retired.

<ui:copy id="simple-resource-adoption-android-workspace">

    var status by mutableStateOf("")
    var debugger by mutableStateOf<NativeDebugger?>(null)
    var engine by mutableStateOf<Engine?>(null)
    var address by mutableStateOf("")
    var exclusiveWindow = false
    private var windowClaim by mutableStateOf<SimpleWindowClaim?>(null)
    val windowConnectionLost get() = windowClaim?.active == false
    val canRecordCoverageDecision get() = windowClaim?.active == true

    suspend fun recordCoverageDecision(command: org.json.JSONObject, id: String) {
        val claim = windowClaim
        check(claim != null && claim.active && claim.origin == engine?.origin) {
            "Reconnect this workspace before recording a decision."
        }
        claim.recordDecision(command, id)
    }
    var connecting by mutableStateOf(false)
    private var launchFile: Pair<String, String>? = null
    private data class StartupPreview(val engine: Engine, val source: StartupSource, val editor: DocumentBuffer)
    private var startupPreview: StartupPreview? = null
    private var generation = UUID.randomUUID()
    val sourceNavigationEpoch:UUID get()=generation
    internal var specificationMeasure by mutableStateOf(CoverageMetricChoice.Requirements)
    internal var specificationVisit by mutableStateOf<SpecificationPassageKey?>(null)
    internal var specificationTree by mutableStateOf<SpecificationTree?>(null)
    fun specificationCount(path: String): Int? = specificationTree?.takeIf {
        it.mount == sourceNavigationEpoch && it.metric == specificationMeasure
    }?.counts?.get(path)

    private val loading = mutableMapOf<String,kotlinx.coroutines.Deferred<DocumentBuffer>>()
    private val newestOpen = mutableMapOf<String, Any>()
    val agent = AgentSession()
    val conversations = mutableStateMapOf<String, AgentSession>()
    var tabRevealRequest by mutableStateOf(0L)
    val allAgentSessions get() = listOf(agent) + conversations.values
    fun agentSession(tab: String?): AgentSession? = if (tab == "agent") agent else tab?.let { conversations[it] }
    fun openConversation(tip: String? = null, fork: Boolean? = null, origin: AgentSession = agent) {
        if (tip != null && fork == null) conversations.entries.firstOrNull { (tab, session) -> session.sameConversation(tip) && layout.groups().any { tab in it.tabs } }?.let { show(it.key); return }
        val session = AgentSession()
        session.turns = origin.turns; session.messageForks = origin.messageForks
        session.selection = AgentSession.Selection(tip, fork)
        session.openedTip = tip
        if (fork == null) session.conversationKey = origin.turns.firstOrNull { it.id == tip }?.session
        if (fork != null && tip != null) {
            val turn = origin.turns.firstOrNull { it.id == tip } ?: return
            val source = if (fork) turn.prompt else turn.answer ?: return
            session.branchEdit = AgentSession.BranchEdit(tip, fork, source)
            session.prompt = source
            if (fork) session.selection = AgentSession.Selection(turn.parentID, if (turn.parentID == null) null else if (turn.parentIsUser) true else if (origin.turns.firstOrNull { it.id == turn.parentID }?.answer != null) false else null)
        }
        session.provider = origin.provider; session.model = origin.model; session.effort = origin.effort
        val tab = "\u0000agent:" + UUID.randomUUID()
        engine?.let { server ->
            session.debugger = NativeDebugger(server, workspaceScope, recordedMessages = true).apply {
                onTerminal = { id, _ -> showDebugTerminal(server, id, sourceAddress = tab) }
            }
        }
        conversations[tab] = session
        show(tab)
    }
    val agentProposals = AgentProposalModel()
    val terminal = TerminalSession()
    val debugTerminal = TerminalSession()
    var pinnedTabs by mutableStateOf<Set<String>>(emptySet())
        private set
    fun togglePin(tab: String) {
        pinnedTabs = if (tab in pinnedTabs) pinnedTabs - tab else pinnedTabs + tab
    }
    val active get() = layout.nodes[focused]?.active
    val currentBuffer get() = bufferForTab(active)
    val hasUnsavedChanges get() = allAgentSessions.any { it.prompt.isNotEmpty() || it.attachments.isNotEmpty() || it.preparingMedia || it.running } || resourceChanges.busy || resourceChanges.hasPending || gitResolution.hasPending || (buffers.values+retainedResourceEditors.values).any { it.dirty || it.saving } || debugger?.active == true || agent.debugger?.active == true
    fun connectFromLaunch(origin: String?, path: String?) {
        if (engine != null || address.isNotEmpty() || origin.isNullOrEmpty()) return
        address = origin
        launchFile = path?.takeIf { it.isNotEmpty() }?.let { origin to it }
        workspaceScope.launch { connect() }
    }

    private fun retainStartupPreview(file: FileNode, server: Engine, source: StartupSource, text: FileText): DocumentBuffer {
        val editor = DocumentBuffer(file, text, startupObservation = true)
        startupPreview = StartupPreview(server, source, editor)
        buffers[file.path] = editor
        return editor
    }

    private fun startupPermissionNotice(text: FileText) =
        text.saveGuardReason ?: "Source permission is unconfirmed. Refresh Files before editing."

    private suspend fun confirmStartupPreview(file: FileNode, server: Engine, response: FileText? = null) {
        val held = startupPreview?.takeIf { it.engine === server && it.source.path == file.path } ?: return
        val identity = server.sourceWorkspaceID
        val root = server.sourceRootAddress
        val current = generation
        fun stillOwnsPreview() = generation == current && engine === server && startupPreview === held &&
            buffers[file.path] === held.editor && server.sourceWorkspaceID == identity && server.sourceRootAddress == root &&
            findFileNode(file.path, rootFiles) == file
        try {
            check(identity != null && root != null) { "Workspace identity is unconfirmed. Refresh Files and try again." }
            check(root == held.source.rootPath && (held.source.workspaceID == null || held.source.workspaceID == identity)) {
                "The workspace changed while opening ${file.path}. Reopen it from Files to read the current source."
            }
            val loaded = response ?: server.file(file)
            if (!stillOwnsPreview()) return
            val editor = held.editor
            if (editor.dirty) return
            adoptSavedText(editor, loaded.content)
            editor.saveGuardReason = loaded.saveGuardReason
            check(file.generatedBy != null || !loaded.saveGuard.isNullOrEmpty()) {
                startupPermissionNotice(loaded)
            }
            editor.file = file
            editor.hash = loaded.hash
            editor.saveGuard = loaded.saveGuard
            editor.saveGuardReason = loaded.saveGuardReason
            retainBuffer(file, loaded, server, editor)
            editor.startupObservation = false
            startupPreview = null
            if (currentBuffer === editor) status = file.path
        } catch (cancelled: CancellationException) { throw cancelled }
        catch (failure: Exception) {
            if (stillOwnsPreview() && currentBuffer === held.editor) status = failure.message ?: "Refresh Files to check the current source."
        }
    }

    suspend fun connect(): Boolean {
        if (connecting) return false
        connecting = true
        var reading: kotlinx.coroutines.Job? = null
        var candidate: SimpleWindowClaim? = null
        try {
            val origin = address
            val next = Engine(origin)
            if (exclusiveWindow && windowConnectionLost && engine?.origin == next.origin) {
                candidate = next.openWindowClaim()
                check(candidate.epoch == windowClaim?.epoch) {
                    "This server no longer hosts the original workspace session. Open it in a new window."
                }
                windowClaim?.close()
                windowClaim = candidate
                return true
            }
            if (hasUnsavedChanges) { status = "Save documents and send or clear draft messages before changing workspace servers."; return false }
            if (exclusiveWindow) {
                candidate = windowClaim?.takeIf { it.active && it.origin == next.origin } ?: next.openWindowClaim()
            }
            val requested = launchFile?.takeIf { it.first == origin }?.second
            var requestedGeneration = generation
            var requestedNavigation = foregroundNavigation
            val startupIsCurrent = { generation == requestedGeneration && foregroundNavigation == requestedNavigation }
            if (requested != null && mediaType(requested) == null && engine == null) reading = workspaceScope.launch {
                val observed = try { next.startupSource(requested) }
                catch (cancelled: CancellationException) { throw cancelled }
                catch (_: Exception) { return@launch }
                val sameHost = engine == null || engine === next && next.sourceRootAddress == observed.rootPath &&
                    (observed.workspaceID == null || observed.workspaceID == next.sourceWorkspaceID)
                if (sameHost && startupIsCurrent() && connecting && address == origin && currentBuffer == null && requested !in buffers) {
                    val file = FileNode(requested.substringAfterLast('/'), requested, false, emptyList(), null, null)
                    retainStartupPreview(file, next, observed, FileText(observed.content, ""))
                    show(sourceTab(requested))
                    status = "Reading ${file.name}. Edit access will follow source confirmation."
                }
            }
            var listingUnavailable = false
            val (root, tree) = try { next.files() }
            catch (cancelled: CancellationException) { throw cancelled }
            catch (failure: Exception) {
                reading?.join()
                val observed = startupPreview?.takeIf { it.engine === next }?.source ?: throw failure
                listingUnavailable = true
                observed.rootPath to emptyList()
            }
            check(candidate?.active != false) { "Workspace connection ended. Reconnect to continue." }
            if (windowClaim !== candidate) {
                windowClaim?.close()
                windowClaim = candidate
            }
            val preview = startupPreview?.takeIf { it.engine === next }
            val requestedTabIsCurrent = startupIsCurrent()
            startupPreview = preview
            launchFile = null
            directoryScope=""
            val retiredEditors = (buffers.values + retainedResourceEditors.values + retainedResourceTabs.values).toSet()
            retiredEditors.filter { it !== preview?.editor }.forEach { it.closeRetainedDraft() }
            resourceChanges.reset();gitResolution.reset();sourceHistory.close();behaviorReading.close();retainedResourceTabs.clear()
            conversations.values.forEach { it.debugger?.close(); it.resetHistory() }; conversations.clear()
            agent.resetHistory(); agent.totals = null; agent.activity.clear(); agent.stopPending = false; agent.error = ""; terminal.id = null; terminal.error = ""; debugTerminal.id = null; debugTerminal.error = ""
            agent.debugger?.close()
            agent.debugger = NativeDebugger(next, workspaceScope, recordedMessages = true)
            debugger?.close(); debugger = NativeDebugger(next, workspaceScope)
            agent.debugger?.onTerminal = { id, _ -> showDebugTerminal(next, id, sourceAddress = "agent") }
            debugger?.onTerminal = { id, source -> showDebugTerminal(next, id, source = source) }
            debugger?.onLocation = { path, line -> workspaceScope.launch { revealDebug(path, line) } }
            buffers.values.forEach { it.language?.close() }; languageConnection?.close();languageConnection=null; analysis.stop();analysis=WorkspaceAnalysis();showAnalysis=false;profileMemberSearch=null;showEverywhere=false;showTests=false;showTemplates=false;sourceTemplates.close();sourceTemplates=SourceTemplatesModel();showReview=false;showHistory=false;showAttribution=false;showConstruction=false;showRecovery=false;gitAttribution.close();gitAttribution=GitAttributionModel("");gitHistory.close();gitHistory=GitHistoryModel();gitReview.close();gitReview=GitReviewModel();performanceRequest=null;showCoverage=false;coverage.stop();coverage=SimpleCoverageState();testSources=TestSourcesModel();sourceTestIndex?.stop();sourceTestIndex=null;generation = UUID.randomUUID(); changes.reset(); search.invalidate(); showWorkspaceSearch = false; engine = next; files = tree; rootFiles = tree; navigationTrail = NavigationTrail(); retainedResourceEditors.clear(); buffers.clear(); loading.values.forEach {it.cancel()}; loading.clear()
            if (preview == null) { layout = PaneLayout.workspaceDefault(); focused = "document-group" }
            else buffers[preview.source.path] = preview.editor
            if (requestedTabIsCurrent) { requestedGeneration = generation; requestedNavigation = foregroundNavigation }
            filesRoot = root
            filesRefreshing = false
            filesRefreshError = if (listingUnavailable) "Refresh Files to confirm the workspace and permission." else ""
            status = root
            if (requested != null) {
                directoryScope = requested.substringBeforeLast('/', "")
                files = scopedFiles(tree)
                val file = findFileNode(requested, tree)?.takeUnless { it.dir }
                if (listingUnavailable) status = "Read-only source preview. Refresh Files to confirm the workspace and permission."
                else if (file == null) {
                    status = "Requested file not found: $requested. Refresh files and open it from the tree."
                } else {
                    if (preview != null) confirmStartupPreview(file, next)
                    else if (startupIsCurrent()) {
                        val opened = activateFile(file, recordNavigation = false, isCurrent = startupIsCurrent, forStartup = true)
                        if (!opened && startupIsCurrent()) reading?.join()
                    }
                }
            } else if (startupIsCurrent()) {
                openFolderReadme()
            }
            return true
        } catch (cancelled: CancellationException) { throw cancelled }
        catch (failure: Exception) { status = "${failure.message} Check the workspace address and reconnect."; return false }
        finally {
            reading?.cancel()
            if (candidate !== windowClaim) candidate?.close()
            connecting = false
        }
    }
    private fun adoptSavedText(buffer: DocumentBuffer, source: String) {
        val edit = reviewedSourceReplacement(buffer.text, source) ?: return
        val selected = edit.reviewedSelection(buffer.state.selection)
        buffer.state.edit {
            replace(edit.from, edit.to, edit.text)
            selection = selected
        }
        buffer.base = source
        buffer.advanceSourceRevision()
    }

    private var savedSourceRead: Any? = null
    suspend fun refreshCurrentSource() {
        val server = engine ?: return
        val root = server.sourceRootAddress ?: return
        val workspace = server.sourceWorkspaceID ?: return
        val buffer = currentBuffer ?: return
        if (buffer.startupObservation || buffer.saving || buffer.isUntitledDraft || buffer.resourceDeleted || buffer.gitComparison != null) return
        val file = findFileNode(buffer.file.path, rootFiles)?.takeUnless { it.dir } ?: return
        if (file.docID != buffer.file.docID || file.generatedBy != buffer.file.generatedBy) return
        val scope = generation
        val request = Any()
        savedSourceRead = request
        val revision = buffer.sourceRevision
        val base = buffer.base
        val savedGuard = buffer.saveGuard
        fun current() = savedSourceRead === request && generation == scope && engine === server &&
            server.sourceRootAddress == root && server.sourceWorkspaceID == workspace && currentBuffer === buffer &&
            buffers[file.path] === buffer && buffer.sourceRevision == revision && buffer.base == base &&
            buffer.saveGuard == savedGuard && !buffer.saving && !buffer.resourceDeleted
        try {
            val saved = server.file(file)
            if (!current()) return
            if (buffer.dirty) {
                if (saved.content != base || saved.saveGuard != savedGuard) {
                    status = "${file.path} changed on disk. Your unsaved draft is still open."
                }
                return
            }
            if (buffer.state.composition != null) return
            if (saved.content != base) {
                adoptSavedText(buffer, saved.content)
                status = "Reloaded ${file.path} from disk."
            }
            buffer.hash = saved.hash
            buffer.saveGuard = saved.saveGuard
            buffer.saveGuardReason = saved.saveGuardReason
        } catch (cancelled: CancellationException) { throw cancelled }
        catch (failure: Exception) { if (current()) status = "Could not check ${file.path} on disk. ${failure.message}" }
    }
    suspend fun refresh() {
        val current = generation
        val server = engine ?: return
        val ticket = ++filesRefreshTicket
        fun ownsReading() = generation == current && filesRefreshTicket == ticket
        filesRefreshing = true
        filesRefreshError = ""
        try {
            val (root, tree) = server.files()
            if (!ownsReading()) return
            filesRoot = root
            rootFiles = tree
            files = scopedFiles(tree)
            filesRefreshing = false
            status = root
        } catch (cancelled: CancellationException) {
            if (ownsReading()) filesRefreshing = false
            throw cancelled
        } catch (failure: Exception) {
            if (ownsReading()) {
                filesRefreshing = false
                filesRefreshError = "${failure.message} Check the server and refresh again."
                status = filesRefreshError
            }
            return
        }
        val preview = startupPreview?.source?.path?.let { findFileNode(it, rootFiles) }?.takeUnless { it.dir }
        if (preview != null) confirmStartupPreview(preview, server) else refreshCurrentSource()
    }
</ui:copy>

Opening reads raw text once. Closing dirty tabs refuses, matching the other frontends. Pane movement changes layout membership without replacing TextFieldState.

## Retain source before choosing a pane

Foreground file opening and background intelligence share one acquisition path. A pending read is keyed by workspace generation and path; after it returns, prefer any already available buffer so unsaved text cannot be overwritten. Retaining text attaches capabilities without activating a pane. Only the foreground request changes layout and records navigation. Reconnecting cancels old acquisitions and prevents late results from entering the new workspace.

Open the destination before checking a cross-file provider name. If the current source no longer has that identifier at the reported position, keep the file readable and leave its caret and history alone. Source-backed navigation already checks the expected text.

<ui:copy id="simple-f6fdc8535c-1">
    suspend fun loadBuffer(file: FileNode, forStartup: Boolean = false): DocumentBuffer {
        buffers[file.path]?.let { return it }
        loading[file.path]?.let { return it.await() }
        val server = engine ?: error("Connect to the workspace and choose a file.")
        require(!file.dir) { "Choose a file, not a directory." }
        val current = generation
        val root = server.sourceRootAddress
        val workspace = server.sourceWorkspaceID
        val pending = workspaceScope.async(start=kotlinx.coroutines.CoroutineStart.LAZY) {
            val text = server.file(file)
            if(generation != current) throw CancellationException("Workspace changed")
            if (forStartup && (server.sourceRootAddress != root || server.sourceWorkspaceID != workspace || findFileNode(file.path, rootFiles) != file)) {
                throw CancellationException("Requested source authority changed")
            }
            buffers[file.path]?.let { available ->
                if (available.startupObservation) confirmStartupPreview(file, server, response = text)
                return@async buffers[file.path] ?: available
            }
            if (forStartup && file.generatedBy == null && text.saveGuard.isNullOrEmpty()) {
                val source = StartupSource(file.path, text.content, root.orEmpty(), workspace)
                retainStartupPreview(file, server, source, text.copy(saveGuard = null, saveGuardReason = startupPermissionNotice(text)))
            } else retainBuffer(file, text, server)
        }
        loading[file.path] = pending; pending.start()
        try { return pending.await() }
        finally { if(generation == current) loading.remove(file.path) }
    }
    internal fun adoptCreatedSource(source:DocumentBuffer,file:FileNode,text:FileText,server:Engine):DocumentBuffer {
        check(engine===server&&buffers[file.path]==null&&source.text==text.content){"Creation namespace or source changed before adoption."}
        val old=source.file.path
        val addresses=(buffers.filterValues{it===source}.keys.map(::sourceTab)+retainedResourceTabs.filterValues{it===source}.keys).toSet()
        check(addresses.isNotEmpty()){"The source editor no longer owns its captured address."}
        val adopted=layout.copy(nodes=layout.nodes.mapValues{(_,node)->node.copy(tabs=node.tabs.map{if(it in addresses)sourceTab(file.path) else it}.distinct(),active=node.active?.let{if(it in addresses)sourceTab(file.path) else it})})
        sourceTemplates.close();sourceHistory.close();behaviorReading.close()
        generation=UUID.randomUUID();loading.values.forEach{it.cancel()};loading.clear();newestOpen.clear()
        debugger?.resourceSourcesChanged(listOf(NativeSourceRoute(source.debugIdentity,if(source.resourceDeleted)null else old,file.path,text.content,true)))
        source.language?.close();source.language=null
        buffers.entries.filter{it.value===source}.map{it.key}.forEach{buffers.remove(it)}
        retainedResourceTabs.entries.removeAll{it.value===source};retainedResourceEditors.entries.removeAll{it.value===source}
        source.isUntitledDraft=false;source.file=file;source.base=text.content;source.hash=text.hash;source.saveGuard=text.saveGuard;source.saveGuardReason=null;source.resourceDeleted=false;source.unmaterializedHistoryDraft=false;source.creationAttempt=null;source.error="";source.advanceSourceRevision()
        retainBuffer(file,text,server,source);layout=adopted
        return source
    }
    internal fun retainBuffer(file: FileNode, text: FileText, server: Engine, existing:DocumentBuffer?=null): DocumentBuffer {
        val buffer = existing ?: DocumentBuffer(file, text)
        buffers[file.path] = buffer
        buffer.rememberNavigation = { from, to -> navigationTrail = navigationTrail.record(from, to) }
        buffer.followWorkspaceLink = follow@{ href ->
            if (buffers[buffer.file.path] !== buffer) return@follow
            val target = workspaceLinkTarget(href, buffer.file.path) ?: run {
                status = "This link must point to a file in the workspace."
                return@follow
            }
            val scope = generation
            val revision = buffer.sourceRevision
            workspaceScope.launch {
                fun current() = generation == scope && buffers[buffer.file.path] === buffer && buffer.sourceRevision == revision
                val origin = active
                try {
                    val file = buffers[target.path]?.file ?: workspaceFile(target.path) ?: server.linkedFile(target.path)
                    if (!current() || active != origin) return@launch
                    if (file.dir || file.path != target.path) {
                        status = "The link must name an exact workspace file."
                        return@launch
                    }
                    if (target.line == null) activateFile(file, recordNavigation = true, isCurrent = ::current)
                    else openSemanticLocation(SemanticLocation(languageURI(target.path), target.line, 0), allowDirty = true,
                        linkedFile = file, isCurrent = ::current)
                } catch (cancelled: kotlinx.coroutines.CancellationException) {
                    throw cancelled
                } catch (error: Exception) {
                    if (current() && active == origin) status = "Could not open ${target.path}. ${error.message.orEmpty()}"
                }
            }
        }
        buffer.openSemanticLocation = { location, current -> workspaceScope.launch {
            openSemanticLocation(location, isCurrent = { buffers[buffer.file.path] === buffer && current() })
        } }
        if(sourceTestIndex==null)sourceTestIndex=SourceTestIndex(workspaceScope){path,source->SourceTestScan.decode(server.request("POST","/api/tests/source-candidates",org.json.JSONObject().put("path",path).put("source",source)))}
        if(coverage.digests==null)coverage.digests=SourceDigests(workspaceScope)
        buffer.coverageSource=coverage
        buffer.inspectCoverage={line->if(buffer.coverageRows().any{it.line==line})workspaceScope.launch {open(buffer.file);showCoverage=true}}
        buffer.testIndex=sourceTestIndex
        buffer.inspectTests={line->workspaceScope.launch {inspectTestSource(buffer,line)}}
        buffer.receiptEngine = server
        debugger?.registerSource(buffer,confirmedAddressChange=existing!=null)
        if(languageConnection==null) languageConnection=NativeLanguageConnection(server,workspaceScope)
        if (buffer.retainedDraft == null) {
            buffer.language = NativeLanguage(server,buffer,workspaceScope,languageConnection)
            buffer.language?.start()
        }
        return buffer
    }
    suspend fun openGitComparison(comparison: EditorGitComparison, current: () -> Boolean): Boolean {
        val file = findFileNode(comparison.path, files) ?: return false
        if (file.dir || !activateFile(file, recordNavigation = true, isCurrent = current) || !current()) return false
        val owner = currentBuffer?.takeIf { it.file.path == comparison.path } ?: return false
        owner.gitComparison = comparison
        return true
    }

    suspend fun open(file: FileNode, recordNavigation: Boolean = true) {
        activateFile(file, recordNavigation)
    }
    private suspend fun activateFile(file: FileNode, recordNavigation: Boolean, isCurrent: (() -> Boolean)? = null,
                                     forStartup: Boolean = false): Boolean {
        if (isCurrent?.invoke() == false) return false
        if (!file.dir && mediaType(file.path) != null) {
            show(sourceTab(file.path))
            status = file.path
            return true
        }
        val departed = currentSemanticLocation()
        if (file.path in buffers) {
            show(sourceTab(file.path))
            if (recordNavigation) currentSemanticLocation()?.let { navigationTrail = navigationTrail.record(departed, it) }
            if (file.path == startupPreview?.source?.path) engine?.let { confirmStartupPreview(file, it) }
            return true
        }
        val current = generation
        val target = layout.groups().firstOrNull {it.id==focused && "files" !in it.tabs && it.tabs != listOf("commit")}?.id
            ?: layout.groups().firstOrNull {"files" !in it.tabs && it.tabs != listOf("commit")}?.id ?: focused
        val request = Any()
        newestOpen[target] = request
        if (!forStartup) foregroundNavigation++
        val startingNavigation = foregroundNavigation
        if (isCurrent == null) focused = target
        fun ownsGroup() = generation == current && newestOpen[target] === request && layout.groups().any { it.id == target } &&
            (isCurrent == null || foregroundNavigation == startingNavigation && isCurrent())
        return try {
            val buffer = loadBuffer(file, forStartup)
            if (!ownsGroup()) return false
            layout = layout.activate(sourceTab(file.path), target)
            if (isCurrent != null) focused = target
            if (focused == target) {
                status = if (buffer.startupObservation) buffer.saveGuardReason ?: "Waiting for workspace permission." else file.path
                if (recordNavigation) currentSemanticLocation()?.let { navigationTrail = navigationTrail.record(departed, it) }
            }
            focused == target
        } catch(cancelled:CancellationException) {throw cancelled}
        catch(failure:Exception) {
            if (ownsGroup() && (isCurrent != null || focused == target)) status = "${failure.message} Refresh files and try opening ${file.path} again."
            false
        } finally {
            if (newestOpen[target] === request) newestOpen.remove(target)
        }
    }
    fun currentSemanticLocation(): SemanticLocation? {
        val buffer = currentBuffer ?: return null
        val position = languagePosition(buffer.text, buffer.state.selection.min)
        return SemanticLocation(languageURI(buffer.file.path), position.getInt("line"), position.getInt("character"))
    }
    suspend fun navigateHistory(direction: Int) {
        val (next, location) = navigationTrail.step(direction, currentSemanticLocation()); navigationTrail = next
        if (location != null) openSemanticLocation(location, recordHistory = false, allowDirty = true)
    }
    suspend fun openSemanticLocation(location: SemanticLocation, recordHistory: Boolean = true, allowDirty: Boolean = false, expectedSource: String? = null, selectionEnd: Int? = null, linkedFile: FileNode? = null, isCurrent: () -> Boolean = {true}, onRevealed: () -> Unit = {}) {
        if(!isCurrent())return
        val departed = currentSemanticLocation()
        val path = location.path ?: return
        fun find(nodes: List<FileNode>): FileNode? { nodes.forEach { if (it.path == path) return it; find(it.children)?.let { child -> return child } }; return null }
        val file = (buffers[path]?.file ?: linkedFile ?: find(rootFiles))?.takeUnless { it.dir || it.path != path } ?: run { status = "Location not found: $path. Refresh files and query again."; return }
        val current = generation
        if (!activateFile(file, recordNavigation = false, isCurrent = isCurrent)) return
        if (!isCurrent() || generation != current || active != sourceTab(path)) return
        val buffer = buffers[path] ?: return
        if (buffer.dirty && !allowDirty && departed?.path != path) { status = "Save $path and query again before using a cross-file source position."; return }
        val source = buffer.text
        if (expectedSource != null && source != expectedSource) { status = "Source changed. Refresh the query before navigating."; return }
        val offset = languageOffset(source, org.json.JSONObject().put("line", location.line).put("character", location.character))
            ?: run { status = "Location no longer fits $path. Query again."; return }
        if (recordHistory && expectedSource == null && departed?.path != path && !location.matchesInferredSourceName(source, offset)) {
            status = "Source changed. Refresh the query before navigating."
            return
        }
        val head = selectionEnd?.coerceIn(offset, source.length) ?: offset
        if (buffer.selectSourceRange(offset, head, source)) { if (recordHistory) navigationTrail = navigationTrail.record(departed, location); buffer.focusSource?.invoke(); onRevealed() }
    }
    private var debugRevealTicket=0L
    suspend fun revealDebug(path: String, line: Int) {
        val debug=debugger ?: return;val request=++debugRevealTicket;val current=generation;val group=focused;val departed=active;val locationCurrent=debug.locationGuard(path,line)
        fun find(nodes: List<FileNode>): FileNode? { nodes.forEach { if (it.path == path) return it; find(it.children)?.let { child -> return child } }; return null }
        val original=debug.sourceEditor(path)?.takeIf{editor->buffers.values.any{it===editor}||retainedResourceTabs.values.any{it===editor}}
        val address=original?.let{editor->buffers.entries.firstOrNull{it.value===editor}?.key?.let(::sourceTab) ?: retainedResourceTabs.entries.firstOrNull{it.value===editor}?.key} ?: sourceTab(path)
        val file=(original?.file ?: buffers[path]?.file ?: find(rootFiles))?.takeUnless{it.dir} ?: run{status="Reported debugger source is not in this workspace. Refresh files to inspect it.";return}
        if(!locationCurrent())return
        val buffer=original ?: loadBuffer(file)
        if(generation!=current||debugger!==debug||request!=debugRevealTicket||!locationCurrent()||focused!=group||active!=departed)return
        show(address) // The retained execution editor wins over a new same-spelling occupant.
        val visibleGroup=focused;val selection=buffer.state.selection;val scroll=buffer.sourceScroll.value
        debug.rememberSource(buffer)
        val valid={generation==current&&debugger===debug&&request==debugRevealTicket&&locationCurrent()&&focused==visibleGroup&&active==address&&bufferForTab(address)===buffer&&debug.positionSourceMatches(buffer)&&buffer.state.selection==selection&&buffer.sourceScroll.value==scroll}
        if(!valid()){
            if(generation==current&&request==debugRevealTicket&&active==address)status=if(debug.adapterSourceRequired)"Opened saved path text. Adapter source is unavailable here; its positive source reference forbids a precise disk-source reveal." else if(!debug.positionSourceMatches(buffer))"Opened reported debugger source. Its text is unbound to captured launch/mapping source, so no precise position was revealed." else "Debugger position or editor interaction changed. The editor is retained; choose the current frame again to reveal its captured position."
            return
        }
        val source=buffer.text;buffer.debugRevealSource=source;buffer.debugRevealCurrent={valid()&&buffer.text==source}
        buffer.debugReveal=line to ((buffer.debugReveal?.second ?: 0)+1)
    }
    override fun onCleared() {
        (buffers.values + retainedResourceEditors.values + retainedResourceTabs.values).toSet().forEach { it.closeRetainedDraft() }
        windowClaim?.close(); sourceTestIndex?.stop(); buffers.values.forEach { it.language?.close() }; languageConnection?.close(); debugger?.close(); allAgentSessions.forEach { it.debugger?.close() }; super.onCleared() }
    internal fun showDebugTerminal(server: Engine, id: String, source: DocumentBuffer? = null, sourceAddress: String? = null) {
        if (engine !== server) return
        debugTerminal.id = id
        debugTerminal.error = ""
        val tab = "debug-terminal"
        val anchor = layout.groups().firstOrNull { pane ->
            pane.tabs.any { address -> address == sourceAddress || (source != null && bufferForTab(address) === source) }
        }
        val placement = anchor?.let { layout.openAdjacent(tab, it.id, "bottom", UUID.randomUUID().toString()) }
        if (placement == null) show(tab)
        else {
            adoptTabLayout(placement.first, placement.second)
            tabRevealRequest++
        }
    }
    suspend fun openTerminal() {
        val server = engine ?: run { status = "Connect to a workspace server before opening Terminal."; return }
        show("terminal"); terminal.open(server)
    }
    fun openCommitPane() {
        showReview = false
        showHistory = false
        showAttribution = false
        val groups = layout.groups()
        val existing = groups.firstOrNull { "commit" in it.tabs }
        if (existing != null) {
            show("commit", existing.id)
            return
        }
        val editors = groups.filter { "files" !in it.tabs && "agent-history" !in it.tabs }
        val anchor = editors.firstOrNull { it.id == focused } ?: editors.firstOrNull() ?: groups.firstOrNull() ?: return
        val destination = UUID.randomUUID().toString()
        val split = layout.split(anchor.id, "vertical", destination)
        adoptTabLayout(split.activate("commit", destination), destination)
        tabRevealRequest++
    }
    fun show(tab: String, group: String? = null) {
        if (tab == "files" || tab == "agent-history") hiddenFilesPane = null
        val groups = layout.groups()
        val documents = groups.filter { "files" !in it.tabs && "agent-history" !in it.tabs && it.tabs != listOf("commit") }
        val target = group ?: groups.firstOrNull { tab in it.tabs }?.id ?: when (tab) {
            "agent-history" -> groups.firstOrNull { "files" in it.tabs }?.id ?: groups.firstOrNull()?.id
            "files" -> null
            else -> documents.firstOrNull { it.id == focused }?.id ?: documents.firstOrNull()?.id
        } ?: focused
        newestOpen.remove(target)
        foregroundNavigation++
        layout = layout.activate(tab, target); focused = target; tabRevealRequest++
    }
    internal fun adoptTabLayout(next: PaneLayout, group: String? = null): Boolean {
        if (layout === next) return false
        val groups = next.groups().associateBy { it.id }
        newestOpen.keys.removeAll { id -> id == group || id !in groups || groups[id]?.active != layout.nodes[id]?.active }
        if (group != null || groups[focused]?.active != active) foregroundNavigation++
        layout = next
        focused = group ?: focused.takeIf { it in groups } ?: groups.keys.first()
        return true
    }
    fun close(tab: String) {
        agentSession(tab)?.let {
            if (it.prompt.isNotEmpty() || it.attachments.isNotEmpty() || it.preparingMedia || it.sending || it.canStop) {
                status = if (it.canStop) "Stop this request or wait for it to finish before closing its tab." else "Send or clear this conversation's draft before closing its tab."
                it.error = status
                return
            }
        }
        val buffer = bufferForTab(tab)
        if (buffer != null && (buffer.dirty || buffer.saving)) { status = "Unsaved edits retained. Save this document before closing its tab."; return }
        adoptTabLayout(layout.remove(tab))
        buffer?.closeLiveSource()
        conversations.remove(tab)?.debugger?.close()
    }
    fun split(axis: String) {
        val id = UUID.randomUUID().toString(); layout = layout.split(focused, axis, id); focused = "retained-$id"
    }
    fun moveNext() {
        val groups = layout.groups(); val tab = active ?: return
        val index = groups.indexOfFirst { it.id == focused }; if (index < 0) return
        val target = groups[(index + 1) % groups.size].id
        adoptTabLayout(layout.move(tab, target), target)
    }
    fun label(tab: String): String = agentSession(tab)?.let { session ->
        (if (session.working()) "✦ ● " else "✦ ○ ") + session.title
    } ?: when (tab) {
        "files" -> "Files"; "agent" -> "Agent"; "agent-history" -> "Agent History"; "commit" -> "Commit"; "terminal" -> "Terminal"; "debug-terminal" -> "Debug Terminal"
        else -> FILE_LABEL_PREFIX + (bufferForTab(tab)?.file?.name ?: tab.substringAfterLast('/')) + (if(bufferForTab(tab)?.resourceDeleted==true) " (deleted)" else "") + if (bufferForTab(tab)?.dirty == true) " *" else ""
    }
    var savingAll = false
    var fileCommand by mutableStateOf<String?>(null)
    private data class FolderCreation(val epoch: UUID, val workspace: String, val folder: String, val directory: Boolean, val template: FolderFileTemplate?)
    private var folderCreation: FolderCreation? = null
    val isCreatingFolderChild: Boolean get() = folderCreation != null
    var folderCreationError by mutableStateOf("")
    fun cancelFileCommand() { folderCreation = null; folderCreationError = ""; fileCommand = null; savingAll = false }
    fun requestFolderCreation(folder: String, directory: Boolean = false, template: FolderFileTemplate? = null) {
        val identity = engine?.sourceWorkspaceID ?: return
        if (windowConnectionLost || folder.isNotEmpty() && findFileNode(folder, rootFiles)?.dir != true) return
        chooseFileCommand((if (directory) "New folder" else "New " + (template?.label ?: "file")) + " in " + folder.ifEmpty { filesRoot })
        folderCreation = FolderCreation(generation, identity, folder, directory, template)
        filePath = template?.name.orEmpty()
    }
    var filePath by mutableStateOf("")
    fun newTab() {
        val path = "Untitled-" + UUID.randomUUID()
        buffers[path] = DocumentBuffer(FileNode("Untitled ${buffers.values.count { it.isUntitledDraft } + 1}", path, false, emptyList(), null, null), FileText("", ""),untitledDraft=true); show(sourceTab(path))
    }
    fun chooseFileCommand(command: String) { folderCreation = null; folderCreationError = ""; filePath = ""; fileCommand = command }
    suspend fun performFileCommand() {
        val command = fileCommand ?: return
        val server = engine ?: run { status = "Connect to a workspace server first."; return }
        val path = filePath
        val creation = folderCreation
        if (creation != null) {
            if (generation != creation.epoch || server.sourceWorkspaceID != creation.workspace || windowConnectionLost ||
                creation.folder.isNotEmpty() && findFileNode(creation.folder, rootFiles)?.dir != true) {
                folderCreation = null; fileCommand = null; status = "The workspace folder changed. Open its menu again."; return
            }
            if (path.isBlank() || path == "." || path == ".." || '/' in path || '\\' in path) {
                folderCreationError = "Enter a single file or folder name."; return
            }
            val destination = if (creation.folder.isEmpty()) path else creation.folder + "/" + path
            val body = JSONObject().put("op", if (creation.directory) "mkdir" else "create")
                .put("path", destination).put("workspace_id", creation.workspace)
            creation.template?.let { body.put("template", it.id) }
            folderCreation = null; fileCommand = null
            try {
                server.request("POST", "/api/files/op", body)
                if (generation == creation.epoch) refresh()
            } catch (cancelled: CancellationException) { throw cancelled }
            catch (failure: Exception) { if (generation == creation.epoch) status = failure.message.orEmpty() }
            return
        }
        val source = currentBuffer; val sourceTab=active;fileCommand = null
        if (command == "Save As") {
            if (source == null || source.saving || path.isEmpty()) return
            if (path == source.file.path) {
                if(source.resourceDeleted){status="The original source is deleted. Choose a different unused path to save its retained text as a copy.";return}
                source.save(server); return
            }
            source.saving = true
            try {
                val copy=createSourceCopy(source,path)
                show(sourceTab(copy.file.path));refresh()
                status=copy.error.ifEmpty{"Created source confirmed. The original saved file was not overwritten."}
                source.saving=false
                if(savingAll)saveAll()
            } catch (cancelled: CancellationException) { throw cancelled }
            catch (failure: Exception) { status = "${failure.message} Original edits are retained. Inspect the destination and Local history before another Save As; an uncertain request is not automatically retried." }
            finally { source.saving = false }
        } else {
            val file = findFileNode(path, files)?.takeUnless { it.dir }
            if (file == null) { status = "Path not found. Refresh and choose a path in this workspace."; return }
            open(file)
        }
    }
    suspend fun saveAll() {
        val server = engine ?: return
        savingAll = true
        for (buffer in buffers.values.toList().filter { !it.isUntitledDraft }) buffer.save(server)
        val draft = buffers.values.firstOrNull { it.isUntitledDraft && it.dirty }
        if (draft != null) { show(sourceTab(draft.file.path)); chooseFileCommand("Save As") } else savingAll = false
    }
    suspend fun save() {
        if (currentBuffer?.isUntitledDraft == true || currentBuffer?.resourceDeleted == true) { chooseFileCommand("Save As"); return }
        engine?.let { currentBuffer?.save(it) }
    }
}
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="apps/android-simple/app/src/main/java/com/hickorydocs/simple/Workspace.kt"><ui:paste select="#simple-f6fdc8535c-0"/><ui:paste select="#simple-resource-adoption-android"/><ui:paste select="#simple-resource-adoption-android-workspace"/><ui:paste select="#simple-f6fdc8535c-1"/></ui:file>

</ui:doc>
