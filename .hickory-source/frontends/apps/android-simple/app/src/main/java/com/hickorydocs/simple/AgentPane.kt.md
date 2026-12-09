<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Match the explicit workspace agent conversation in Compose

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

Retain each message buffer and TextFieldState across host text updates. Clamp
the existing selection only when a shorter replacement requires it; the buffer
continues to own its scroll position. Advance the baseline with the host text
without touching the separate response draft or its undo history.

Plain Markdown and provisional answers use the same AgentDocument as recorded
code-bearing messages. The read-only buffer protects native editor and rich-widget
edits. A running answer has no fenceReading: only the accepted exact record can
authorize Run, Debug or guarded patch review.

Polling and prompt state are confined to the agent pane. Cancelling its composition cancels polling; it never cancels or retries a dispatched agent turn implicitly. A failed provider leaves the editor operational.


Initial Send and edit refresh carry exact editor bytes for guarded work on the host.
The explicit empty reading projection excludes those bytes from model input. The
composer points to the message as the place to include excerpts. Plain Enter
reuses Send when no input-method composition is active. Compose handles
Shift+Enter as an ordinary newline.

<ui:copy id="simple-716e739687-0">
package com.hickorydocs.simple

import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.clickable
import androidx.compose.foundation.text.selection.SelectionContainer
import androidx.compose.ui.semantics.LiveRegionMode
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.liveRegion
import androidx.compose.ui.semantics.semantics
import androidx.compose.foundation.verticalScroll
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyColumn
import androidx.compose.foundation.lazy.items
import androidx.compose.foundation.lazy.rememberLazyListState
import androidx.compose.foundation.relocation.BringIntoViewRequester
import androidx.compose.foundation.relocation.bringIntoViewRequester
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.CoroutineStart
import kotlinx.coroutines.delay
import kotlinx.coroutines.isActive
import kotlinx.coroutines.launch
import androidx.lifecycle.viewModelScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import org.json.JSONArray
import org.json.JSONObject

data class AgentFenceReading(val turn: String, val side: String, val source: String, val draft: Boolean = false, val current: () -> Boolean) {

    fun body(hash: String, line: Int): JSONObject =
        JSONObject().put("side", side).put("source_hash", hash).put("opening_line", line).apply {
            if (draft) put("source", source)
        }

    fun endpoint(action: String): String {
        if (draft) return "/api/docs/workspace/agent/draft/$action"
        val id = java.net.URLEncoder.encode(turn, "UTF-8").replace("+", "%20")
        return "/api/docs/workspace/agent/turns/$id/$action"
    }
}

data class AgentTool(val name: String, val input: String? = null, val ok: Boolean? = null, val result: String? = null)
data class AgentActivity(val phase: String = "Starting…", val answer: String? = null, val tools: List<AgentTool> = emptyList(), val tokens: Long = 0)

internal fun liveAgentContext(snapshot: JSONObject): JSONObject =
    snapshot.put("live", true).put("projection", JSONObject()
        .put("version", 1).put("documents", JSONArray()).put("observations", JSONArray()))

internal fun formattedToolJSON(source: String): String {
    if (source.length > 262144) return source
    val first = source.trimStart().firstOrNull() ?: return source
    if (first !in "{[\"-0123456789" && source.trim() !in listOf("true", "false", "null")) return source
    try { val tokens = org.json.JSONTokener(source); tokens.nextValue(); if (tokens.nextClean() != '\u0000') return source } catch (_: Exception) { return source }
    val output = StringBuilder(); var depth = 0; var quoted = false; var escaped = false
    fun newline() { output.append('\n').append("  ".repeat(depth.coerceAtLeast(0))) }
    source.forEachIndexed { index, char ->
        if (quoted) { output.append(char); if (escaped) escaped = false else if (char == '\\') escaped = true else if (char == '"') quoted = false }
        else if (!char.isWhitespace()) when (char) {
            '"' -> { quoted = true; output.append(char) }
            '{', '[' -> {
                output.append(char)
                var nextIndex = index + 1; while (nextIndex < source.length && source[nextIndex].isWhitespace()) nextIndex++
                val next = source.getOrNull(nextIndex)
                if (next != if (char == '{') '}' else ']') { depth++; if (depth > 64) return source; newline() }
            }
            '}', ']' -> {
                var previousIndex = index - 1; while (previousIndex >= 0 && source[previousIndex].isWhitespace()) previousIndex--
                val previous = source.getOrNull(previousIndex)
                if (previous != if (char == '}') '{' else '[') { depth--; newline() }
                output.append(char)
            }
            ',' -> { output.append(char); newline() }
            ':' -> output.append(": ")
            else -> output.append(char)
        }
    }
    return output.toString()
}

internal data class PendingAgentCommand(val turn: String, val id: String, val preview: String)

class AgentSession {
    internal var attachments by mutableStateOf<List<NativeMediaAttachment>>(emptyList())
    internal var preparingMedia by mutableStateOf(false)
    internal fun attach(file: NativeMediaAttachment) {
        val next = attachments + file
        val (video, photo) = next.partition { it.video }
        if (next.size > 8 || photo.sumOf { it.encodedSize } > 524288 || video.sumOf { it.encodedSize } > 11184812) {
            error = "Use at most eight files, 384 KiB for photos and 8 MiB for videos. Remove a file and retry."
            return
        }
        attachments = next
        error = ""
    }

    internal var pendingCommand by mutableStateOf<PendingAgentCommand?>(null)
    data class BranchEdit(val turn: String, val user: Boolean, val source: String, val request: String = java.util.UUID.randomUUID().toString().replace("-", ""))
    var branchEdit by mutableStateOf<BranchEdit?>(null)
    var openedTip: String? = null
    var conversationKey: String? = null
    fun sameConversation(id: String): Boolean {
        if (branchEdit != null) return false
        val selected = turns.firstOrNull { it.id == tip }; val requested = turns.firstOrNull { it.id == id }
        return openedTip == id || tip == id || (selected?.session ?: conversationKey) != null && (selected?.session ?: conversationKey) == requested?.session
    }
    fun working(id: String? = tip): Boolean {
        if (id == tip && sending) return true
        val selected = turns.firstOrNull { it.id == id }
        return turns.any { it.status == "running" && (it.id == id || selected?.session != null && it.session == selected.session) && waitingTurn != it.id }
    }
    var waitingTurn by mutableStateOf<String?>(null)
    var totals by mutableStateOf<AgentTotals?>(null)
    val activity = mutableStateMapOf<String, AgentActivity>()
    private val earlyEvents = mutableListOf<JSONObject>()
    var stopPending by mutableStateOf(false)
    val canStop get() = transcript.any { !it.second && it.first.status == "running" }

    fun receive(message: JSONObject) {
        val id = message.optString("run_id")
        if (turns.none { it.id == id && it.status == "running" }) {
            if (sending && earlyEvents.size < 128) earlyEvents.add(message)
            return
        }
        val event = message.optJSONObject("event") ?: return
        val previous = activity[id] ?: AgentActivity()
        val name = event.optString("name")
        val next = when (event.optString("kind")) {
            "thinking" -> previous.copy(phase = "Waiting for the model…")
            "token" -> previous.copy(phase = "Receiving model output…")
            "response_complete" -> previous.copy(answer = event.optString("text"))
            "turn_usage" -> {
                val usage = event.optJSONObject("total_usage") ?: return
                previous.copy(tokens = listOf("input_tokens", "output_tokens", "cache_read_input_tokens", "cache_creation_input_tokens").sumOf { usage.optLong(it) })
            }
            "tool_started" -> previous.copy(phase = name, tools = previous.tools + AgentTool(name, event.optString("data")))
            "tool_finished" -> {
                val index = previous.tools.indexOfLast { it.name == name && it.ok == null }
                val tools = previous.tools.toMutableList()
                if (index >= 0) tools[index] = tools[index].copy(ok = event.optBoolean("ok"), result = event.optString("text").take(262144))
                previous.copy(phase = "Preparing the next step…", tools = tools)
            }
            else -> return
        }
        if (previous != next) activity[id] = next
    }

    internal suspend fun stop(engine: Engine?) {
        if (engine == null || !canStop || stopPending) return
        stopPending = true
        try { engine.stop() }
        catch (cancelled: CancellationException) { throw cancelled }
        catch (failure: Exception) {
            error = "${failure.message} Refresh history and try Stop again."
            stopPending = false
        }
    }
    var turns by mutableStateOf<List<AgentTurn>>(emptyList())
    data class Selection(val id: String?, val userFork: Boolean? = null)
    var selection by mutableStateOf<Selection?>(null)
    val tip: String? get() = selection.let { if (it == null) turns.lastOrNull()?.id else it.id }
    val title: String get() {
        val rows = transcript
        val session = rows.lastOrNull()?.first?.session
        return rows.firstOrNull { it.first.session == session }?.first?.historyLabel ?: "New conversation"
    }
    var historyLoaded by mutableStateOf(false)
    var messageForks by mutableStateOf(false)
    var historyError by mutableStateOf("")
    var reviewReadError by mutableStateOf("")
    var historyReload by mutableIntStateOf(0)
    val transcript: List<Pair<AgentTurn, Boolean>> get() {
        val byId = turns.associateBy { it.id }
        val seen = mutableSetOf<String>()
        val rows = mutableListOf<Pair<AgentTurn, Boolean>>()
        var id = tip
        var userOnly = selection?.userFork == true
        while (id != null && seen.add(id)) {
            val turn = byId[id] ?: break
            rows.add(turn to userOnly)
            id = turn.parentID
            userOnly = turn.parentIsUser
        }
        return rows.asReversed()
    }
    fun select(id: String?, fork: Boolean? = null) {
        if (running) return
        if (fork != null && !messageForks) return
        if (prompt.isNotEmpty() || attachments.isNotEmpty() || preparingMedia) { error = "Send or clear your current draft before switching conversations."; return }
        selection = Selection(id, fork)
        error = ""
    }
    fun resetHistory() {
        turns = emptyList(); selection = null; historyLoaded = false; messageForks = false; historyError = ""; reviewReadError = ""; liveTurn = null; sending = false; mutation++; earlyEvents.clear()
    }
    var provider by mutableStateOf("codex-subscription")
    var model by mutableStateOf("")
    var effort by mutableStateOf("")
    val draft = DocumentBuffer(FileNode("Message", "conversation/draft.md", false, emptyList(), null, null), FileText("", "")).also {
        it.isAgentDraft = true
    }
    var prompt: String
        get() = draft.text
        set(value) {
            if (draft.text == value) return
            draft.state.edit { replace(0, length, value) }
            draft.advanceAgentDraftRevision()
            draft.advanceSourceRevision()
        }
    private val documents = mutableMapOf<String, DocumentBuffer>()
    var debugger by mutableStateOf<NativeDebugger?>(null)
        internal set
    fun document(id: String, text: String): DocumentBuffer {
        val held = documents[id]
        if (held != null) {
            if (held.text != text) {
                val selection = held.state.selection
                held.base = text
                held.state.edit {
                    replace(0, length, text)
                    this.selection = androidx.compose.ui.text.TextRange(selection.start.coerceAtMost(text.length), selection.end.coerceAtMost(text.length))
                }
            }
            return held
        }
        val path = "conversation/$id.md"
        return DocumentBuffer(FileNode(id, path, false, emptyList(), null, "conversation"), FileText(text, "")).also { documents[id] = it }
    }
    fun fenceReading(turn: AgentTurn, assistant: Boolean): AgentFenceReading? {
        fun source(record: AgentTurn): String? = if (assistant) record.answer.takeUnless { record.status == "running" } else record.prompt
        val text = source(turn) ?: return null
        return AgentFenceReading(turn.id, if (assistant) "assistant" else "user", text) {
            turns.firstOrNull { it.id == turn.id }?.let(::source) == text
        }
    }
</ui:copy>

## Admit an explicit Run without giving a late reply the editor

The current card carries its source bytes and exact opener. A changing message,
workspace or original owner retires the reading even while a request is in
flight. Terminal reads only follow the admitted id.

<ui:copy id="simple-android-recorded-run-controller">
    private val recordedRuns = mutableStateMapOf<DocumentBuffer, RecordedFenceRun>()
    internal fun recordedRun(buffer: DocumentBuffer): RecordedFenceRun? =
        recordedRuns[buffer]?.takeIf { it.current() }

    internal suspend fun runRecordedFence(engine: Engine, buffer: DocumentBuffer, reading: AgentFenceReading, line: Int, ownerCurrent: () -> Boolean) {
        val root = engine.sourceRootAddress
        val workspace = engine.sourceWorkspaceID
        fun current() = ownerCurrent() && reading.current() && (if (reading.draft) draft === buffer else documents[buffer.file.name] === buffer) &&
            buffer.text == reading.source && engine.sourceRootAddress == root && engine.sourceWorkspaceID == workspace
        if (!current() || buffer.readOnly == reading.draft || buffer.inlineMarkup.source != buffer.text ||
            line !in buffer.inlineMarkup.debug.recordedClosing) return
        if (recordedRun(buffer)?.let { it.line == line && it.busy } == true) return
        recordedRuns.entries.filter { !it.value.current() }.forEach { recordedRuns.remove(it.key) }
        val run = RecordedFenceRun(buffer, line, ::current)
        recordedRuns[buffer] = run
        try {
            check(root != null) { "Confirm the workspace in Files before running this fence." }
            val hash = withContext(Dispatchers.Default) { debugHash(reading.source) }
            if (!current() || recordedRuns[buffer] !== run) return
            val reply = engine.request("POST", reading.endpoint("fence-run"), reading.body(hash, line))
            if (!current() || recordedRuns[buffer] !== run) return
            check(debugInteger(reply.opt("version")) == 1L && reply.opt("turn") == reading.turn &&
                reply.opt("side") == reading.side && reply.opt("source_hash") == hash &&
                debugInteger(reply.opt("opening_line")) == line.toLong() && reply.opt("workspace") == root) {
                "Run receipt belongs to a different recorded fence."
            }
            val receipt = recordedTerminal(reply.getJSONObject("terminal"))
            run.terminal = receipt
            refreshRecordedRun(engine, run)
        } catch (cancelled: CancellationException) { throw cancelled }
        catch (failure: Exception) {
            if (current() && recordedRuns[buffer] === run) run.notice = "${failure.message} Check the retained session before running again."
        } finally { run.busy = false }
    }

    internal suspend fun refreshRecordedRun(engine: Engine, run: RecordedFenceRun) {
        val id = run.terminal?.id ?: return
        fun current() = recordedRuns[run.buffer] === run && run.current()
        if (!current() || run.reading) return
        run.reading = true
        run.notice = ""
        try {
            while (current()) {
                val sessions = engine.request("GET", "/api/terminals").getJSONArray("sessions")
                val row = (0 until sessions.length()).asSequence().map { sessions.getJSONObject(it) }
                    .firstOrNull { it.opt("id") == id } ?: error("The retained terminal session is unavailable.")
                val summary = recordedTerminal(row)
                if (!current()) return
                val screen = engine.terminalScreen(id)
                if (!current()) return
                run.terminal = summary
                run.output = screen
                if (summary.done) break
                delay(350)
            }
        } catch (cancelled: CancellationException) { throw cancelled }
        catch (failure: Exception) { if (current()) run.notice = failure.message.orEmpty() }
        finally { run.reading = false }
    }

</ui:copy>

## Clear only the acknowledged composer revision

Send captures the live editor revision before suspending. An edit followed by
Undo can reproduce the same source bytes while representing new unsent work.
The visible editor retains that revision, along with text edited during the
request or an active composition. Only an unchanged, settled draft clears on
acknowledgment. A refusal leaves the draft available for inspection.

<ui:copy id="simple-android-agent-send">
    internal suspend fun send(engine: Engine, current: () -> Boolean = { true }, goalAssigned: Boolean = false, captureContext: () -> JSONObject) {
        if (!current() || sending) return
        val edit = branchEdit
        if (edit != null && !edit.user) {
            val text = prompt
            sending = true; mutation++; error = ""
            try {
                val turn = decodedAgentTurn(engine.request("POST", "/api/docs/workspace/agent/branch", JSONObject().put("turn", edit.turn).put("source_hash", debugHash(edit.source)).put("answer", text).put("request_id", edit.request)))
                if (!current()) return
                turns = turns.filterNot { it.id == turn.id } + turn; selection = Selection(turn.id); openedTip = turn.id; conversationKey = turn.session
                if (prompt == text) { prompt = ""; branchEdit = null }
                else branchEdit = BranchEdit(turn.id, false, text)
            } catch (cancelled: CancellationException) { throw cancelled }
            catch (failure: Exception) { if (current()) error = "${failure.message} Your edited answer is retained. Refresh history before retrying." }
            finally { sending = false; mutation++ }
            return
        }
        val draftText = prompt
        val files = attachments
        if (running || preparingMedia || (draftText.isBlank() && files.isEmpty())) return
        val submitted = draftText.ifBlank { "Please inspect the attached files." }
        val revision = draft.sourceRevision
        val parent = tip
        val fork = selection?.userFork
        val backend = turns.firstOrNull { it.id == parent }?.backend
        if (backend != null && backend != "python") {
            error = "This conversation uses a different agent. Start a new conversation to send with Hickory Python."
            return
        }
        if (fork != null && !messageForks) {
            error = "This workspace server does not support message branches. Update the server before sending."
            return
        }
        sending = true
        error = ""
        mutation++
        try {
            val context = liveAgentContext(captureContext())
            if (files.isNotEmpty()) context.put("attachments", JSONArray(files.map { it.wire() }))
            val id = engine.send(submitted, parent, provider, model, effort, context, fork, goalAssigned)
            if (!current()) return
            liveTurn = id
            conversationKey = if (fork == null) conversationKey ?: turns.firstOrNull { it.id == parent }?.session else null
            selection = Selection(id); openedTip = id; branchEdit = null
            turns = turns.filter { it.id != id } + AgentTurn(id, submitted, null, null, "running", parentID = parent, parentIsUser = fork == true,
                attachments = files.mapIndexed { index, item -> NativeAgentMedia(item.name, item.type, index) })
            attachments = emptyList()
            earlyEvents.filter { it.optString("run_id") == id }.forEach(::receive)
            if (draft.sourceRevision == revision && prompt == draftText && draft.state.composition == null) prompt = ""
        } catch (cancelled: CancellationException) { throw cancelled }
        catch (failure: Exception) {
            if (current()) error = "${failure.message} The request was not retried. Refresh history before sending again."
        } finally {
            if (current()) {
                earlyEvents.clear()
                sending = false
                mutation++
            }
        }
    }

    var sending by mutableStateOf(false)
    var error by mutableStateOf("")
    var mutation = 0
    var liveTurn by mutableStateOf<String?>(null)
    val running get() = sending || turns.any { it.status == "running" }
}
</ui:copy>

## Retain the exact result of an explicit Run

Run uses the immutable message's side, source hash and fence opener. A receipt
can reach the gutter only while its card, engine and workspace still own that
reading. Read the admitted terminal by id and let its own exit status settle.
Each card retains its latest result. Closing the floating view leaves that
result available when the person reopens it.

<ui:copy id="simple-android-recorded-run">
internal data class RecordedRunTerminal(val id: String, val state: String, val exit: Int?) {
    val done get() = exit != null || state == "finished" || state == "failed"
    val status get() = exit?.let { "Process exit $it" } ?: state
}

private fun recordedTerminal(row: JSONObject): RecordedRunTerminal {
    val id = row.opt("id") as? String
    val state = row.opt("state") as? String
    val exit = debugInteger(row.opt("exit_code"))?.toInt()
    require(id != null && id.matches(Regex("[A-Za-z0-9_-]{1,128}")) &&
        state in setOf("needs-you", "working", "idle", "finished", "failed") &&
        row.has("exit_code") && (row.isNull("exit_code") || exit != null)) {
        "The terminal result does not match the recorded Run protocol."
    }
    return RecordedRunTerminal(id, checkNotNull(state), exit)
}

internal class RecordedFenceRun(val buffer: DocumentBuffer, val line: Int, val current: () -> Boolean) {
    var terminal by mutableStateOf<RecordedRunTerminal?>(null)
    var output by mutableStateOf("")
    var notice by mutableStateOf("")
    var busy by mutableStateOf(true)
    var reading by mutableStateOf(false)
}

internal data class RecordedRunActions(
    val result: RecordedFenceRun?,
    val start: (Int) -> Unit,
    val refresh: (RecordedFenceRun) -> Unit,
)
</ui:copy>

## Inspect the captured construction for one declaration

Keep the opener, exact message bytes, server and physical workspace together.
A disclosure that closed or changed cards cannot accept a late receipt. The
compiler supplies local Before and After even when a later operation rewrote
the same output. Absent entries and omitted previews retain their distinct
meanings in the comparison.

<ui:copy id="simple-android-recorded-construction">
internal data class RecordedConstructionValue(val kind: String, val executable: Boolean, val bytes: Long, val text: String?, val status: String)
internal data class RecordedConstructionChange(val path: String, val before: RecordedConstructionValue?, val after: RecordedConstructionValue?)
internal data class RecordedConstructionReceipt(val document: String, val operation: String, val changes: List<RecordedConstructionChange>)

internal class RecordedConstructionReader(
    private val engine: Engine, private val buffer: DocumentBuffer, private val reading: AgentFenceReading,
    private val ownerCurrent: () -> Boolean,
) {
    private val root = engine.sourceRootAddress
    private val workspace = engine.sourceWorkspaceID

    fun current(line: Int): Boolean = ownerCurrent() && reading.current() && buffer.readOnly &&
        buffer.text == reading.source && buffer.inlineMarkup.source == reading.source &&
        line in buffer.inlineMarkup.debug.declaredPatches &&
        engine.sourceRootAddress == root && engine.sourceWorkspaceID == workspace

    suspend fun read(line: Int, disclosureCurrent: () -> Boolean): RecordedConstructionReceipt? {
        fun active() = disclosureCurrent() && current(line)
        if (!active()) return null
        check(root != null && workspace != null) { "Refresh Files before reviewing the captured construction." }
        val hash = withContext(Dispatchers.Default) { debugHash(reading.source) }
        if (!active()) return null
        val reply = engine.request("POST", reading.endpoint("fence-construction"),
            JSONObject().put("side", reading.side).put("source_hash", hash).put("opening_line", line))
        if (!active()) return null
        val receipt = withContext(Dispatchers.Default) {
            check(debugInteger(reply.opt("version")) == 1L && reply.opt("read_only") == true &&
                reply.opt("turn") == reading.turn && reply.opt("side") == reading.side &&
                reply.opt("source_hash") == hash && debugInteger(reply.opt("opening_line")) == line.toLong() &&
                reply.opt("workspace") == root && reply.opt("workspace_id") == workspace) {
                "The engine returned a reading for a different recorded patch or workspace."
            }
            recordedConstructionReceipt(reply)
        }
        return receipt.takeIf { active() }
    }
}

private fun recordedConstructionReceipt(reply: JSONObject): RecordedConstructionReceipt {
    val hex = Regex("[a-f0-9]{64}")
    val invalid = "The captured construction comparison is incomplete."
    fun identity(row: JSONObject, key: String): String {
        val value = row.opt(key) as? String
        require(value != null && value.length in 1..1024) { invalid }
        return value
    }
    val document = identity(reply, "document")
    val operation = identity(reply, "operation_id")
    identity(reply, "entry")
    require(debugInteger(reply.opt("opening_byte"))?.let { it >= 0 } == true &&
        (reply.opt("completed_fingerprint") as? String)?.matches(hex) == true) { invalid }
    val rows = reply.getJSONArray("changes")
    require(rows.length() in 1..128) { invalid }
    var remaining = 64 * 1024
    fun value(raw: Any): RecordedConstructionValue? {
        if (raw === JSONObject.NULL) return null
        require(raw is JSONObject) { invalid }
        val kind = raw.opt("kind") as? String
        val executable = raw.opt("executable") as? Boolean
        val bytes = debugInteger(raw.opt("bytes"))
        val checksum = raw.opt("sha256") as? String
        val status = raw.opt("text_status") as? String
        val text = raw.opt("text") as? String
        require(kind != null && kind in setOf("file", "symlink") && executable != null &&
            bytes != null && bytes >= 0 && checksum?.matches(hex) == true && status != null) { invalid }
        if (status == "exact") {
            require(text != null && bytes <= 16 * 1024 && bytes <= remaining &&
                text.toByteArray(Charsets.UTF_8).size.toLong() == bytes && debugHash(text) == checksum) { invalid }
            remaining -= bytes.toInt()
        } else {
            require(status in setOf("over_limit", "non_utf8") && raw.has("text") && raw.isNull("text")) { invalid }
        }
        return RecordedConstructionValue(kind, executable, bytes, text, status)
    }
    val seen = mutableSetOf<String>()
    val changes = List(rows.length()) { index ->
        val row = rows.getJSONObject(index)
        val path = identity(row, "path")
        val before = value(row.get("before"))
        val after = value(row.get("after"))
        require(seen.add(path) && (before != null || after != null)) { invalid }
        RecordedConstructionChange(path, before, after)
    }
    return RecordedConstructionReceipt(document, operation, changes)
}
</ui:copy>

## Reuse the document renderer inside message cards

LanguageEditor accepts the same Markdown buffer for previous messages and the
composer. A read-only history buffer protects inline edits as well as typing.
Both recorded sides can use their code fence's gutter. The session retains one
Agent debugger even when a scrolling message card leaves composition. A
streaming answer has no recorded launch identity. The composer sends its
current bytes to the draft fence route. The same gutter uses draft-relative
breakpoints, and a revision change retires the runtime controls and marks
without replacing the editor.
A nonempty draft attaches an isolated language connection for the current
workspace and conversation. It sends a private address to the provider and
applies completion through the existing native draft transaction. The
editor handles Return after the completion popup. In a fence it keeps
editing, while from prose it submits the draft. Marked text retains the
keyboard's normal composition behavior.
Under the keyboard, the composer action measures before the scrollable editor.
Send becomes Stop once the engine identifies the running turn. The same editor
retains the draft through viewport changes. The workspace keeps answering
matching capture requests while its turn runs, even if the reader switches back
to the code pane. The activity socket carries progress and reported usage while
history confirms the final source and its fence actions.

Render the turn tree independently of saved organization. Filtering a parent
moves a visible branch to the top level and keeps the label derived from the
full history. A menu action updates the conversation's session flags, and a
failed write keeps the last confirmed view available while the reader refreshes.

Rank top-level conversations by the latest message among their turns.
A cross-session branch ranks independently. Keep replies within their own
session tree and use the same session groups for the status count. A listing
failure leaves retained rows available. The retry control
restarts the failed read while the activity stream continues independently.

<ui:copy id="simple-android-agent-history">
private const val conversationHistoryPath = "/api/docs/workspace/agent/history"
private data class ConversationFlags(val favorite: Boolean, val archived: Boolean)
private enum class ConversationHistoryView { History, Favorites, Archived }

private fun decodeConversationFlags(result: JSONObject): Map<String, ConversationFlags> =
    result.keys().asSequence().associateWith {
        val flags = result.getJSONObject(it)
        ConversationFlags(flags.getBoolean("favorite"), flags.getBoolean("archived"))
    }

@Composable internal fun AgentHistoryPane(session: AgentSession, engine: Engine?, current: () -> Boolean, open: (String?) -> Unit) {
    val scope = rememberCoroutineScope()
    var view by remember { mutableStateOf(ConversationHistoryView.History) }
    var flags by remember { mutableStateOf<Map<String, ConversationFlags>?>(null) }
    var busy by remember { mutableStateOf(false) }
    var error by remember { mutableStateOf("") }
    var reload by remember { mutableIntStateOf(0) }
    var showViews by remember { mutableStateOf(false) }

    LaunchedEffect(engine, reload) {
        if (engine == null || !current()) return@LaunchedEffect
        busy = true
        error = ""
        try {
            val saved = decodeConversationFlags(engine.request("GET", conversationHistoryPath))
            if (current()) flags = saved
        } catch (failure: CancellationException) {
            throw failure
        } catch (failure: Exception) {
            if (current()) error = "Cannot read conversation organization: ${failure.message}"
        } finally {
            if (current()) busy = false
        }
    }

    fun update(turn: AgentTurn, field: String, enabled: Boolean) {
        if (engine == null || !current() || busy || error.isNotEmpty()) return
        busy = true
        scope.launch {
            try {
                val saved = decodeConversationFlags(engine.request("POST", conversationHistoryPath,
                    JSONObject().put("turn", turn.id).put(field, enabled)))
                if (current()) flags = saved
            } catch (failure: CancellationException) {
                throw failure
            } catch (failure: Exception) {
                if (current()) error = "Cannot confirm the change: ${failure.message}"
            } finally {
                if (current()) busy = false
            }
        }
    }

    val byId = session.turns.associateBy { it.id }
    val visible = session.turns.filter { turn ->
        val state = turn.session?.let { flags?.get(it) }
        when (view) {
            ConversationHistoryView.History -> state?.archived != true
            ConversationHistoryView.Favorites -> state?.favorite == true && !state.archived
            ConversationHistoryView.Archived -> state?.archived == true
        }
    }
    fun identity(turn: AgentTurn) = turn.session?.takeIf { it.isNotEmpty() } ?: turn.id
    val visibleById = visible.associateBy { it.id }
    val newest = visible.groupBy(::identity).mapValues { (_, turns) -> turns.mapNotNull { it.lastMessageAtMs }.maxOrNull() }
    val children = visible.groupBy { turn ->
        val source = turn.parentID?.let(visibleById::get)
        val fork = source?.session != null && turn.session != null && source.session != turn.session
        source?.id?.takeUnless { fork }
    }
    val roots = children[null].orEmpty().sortedWith(
        compareByDescending<AgentTurn> { turn ->
            view == ConversationHistoryView.History && turn.session?.let { flags?.get(it)?.favorite } == true
        }
            .thenByDescending { newest[identity(it)] }
    )
    Column(Modifier.fillMaxSize()) {
        Column(Modifier.weight(1f).fillMaxWidth().verticalScroll(rememberScrollState()).padding(5.dp)) {
            Row {
                OutlinedButton(onClick = { open(null) }, modifier = Modifier.semantics { contentDescription = "New conversation" }) { Text("✎") }
                if (flags != null) Box {
                    TextButton(onClick = { showViews = true }, modifier = Modifier.semantics { contentDescription = "Conversation history view" }) {
                        Text(view.name)
                    }
                    DropdownMenu(expanded = showViews, onDismissRequest = { showViews = false }) {
                        ConversationHistoryView.entries.forEach { choice ->
                            DropdownMenuItem(text = { Text(choice.name) }, onClick = { view = choice; showViews = false })
                        }
                    }
                }
            }
            if (session.historyError.isNotEmpty()) Text(session.historyError, color = MaterialTheme.colorScheme.error)
            if (error.isNotEmpty()) {
                Text(error, color = MaterialTheme.colorScheme.error)
            }
            if (visible.isEmpty() && session.historyError.isEmpty()) Text(
                if (!session.historyLoaded) "Loading conversations…" else when (view) {
                    ConversationHistoryView.History -> "No conversations yet."
                    ConversationHistoryView.Favorites -> "No favorite conversations."
                    ConversationHistoryView.Archived -> "No archived conversations."
                }
            )
            AgentHistoryRows(roots, children, byId, emptySet(), session, flags, !busy && error.isEmpty(), ::update, open)
        }
        val failed = session.historyError.isNotEmpty() || error.isNotEmpty()
        val status = when {
            failed -> "History unavailable"
            !session.historyLoaded || flags == null -> "Loading history…"
            else -> {
                val count = newest.size
                val noun = when (view) {
                    ConversationHistoryView.History -> "conversation"
                    ConversationHistoryView.Favorites -> "favorite"
                    ConversationHistoryView.Archived -> "archived conversation"
                }
                "$count $noun${if (count == 1) "" else "s"}"
            }
        }
        PaneStatusBar {
            PaneStatusText(status, Modifier.weight(1f))
            if (failed) PaneStatusAction("Retry", "Retry Agent History") {
                if (session.historyError.isNotEmpty()) session.historyReload++
                if (error.isNotEmpty()) reload++
            }
        }
    }
}

@Composable private fun AgentHistoryRows(
    turns: List<AgentTurn>, children: Map<String?, List<AgentTurn>>, byId: Map<String, AgentTurn>,
    seen: Set<String>, session: AgentSession, flags: Map<String, ConversationFlags>?, editable: Boolean,
    update: (AgentTurn, String, Boolean) -> Unit, open: (String?) -> Unit
) {
    turns.filterNot { it.id in seen }.forEach { turn ->
        key(turn.id) {
            var expanded by remember { mutableStateOf(false) }
            var showActions by remember { mutableStateOf(false) }
            val descendants = children[turn.id].orEmpty()
            val source = turn.parentID?.let(byId::get)
            val fork = source?.session != null && turn.session != null && source.session != turn.session
            val title = turn.historyLabel
            val state = turn.session?.let { flags?.get(it) }
            val favorite = state?.favorite == true
            val archived = state?.archived == true
            Row(Modifier.fillMaxWidth()) {
                if (descendants.isNotEmpty()) Text(if (expanded) "▾" else "▸",
                    Modifier.clickable { expanded = !expanded }.padding(4.dp)
                        .semantics { contentDescription = if (expanded) "Hide replies" else "Show replies" })
                Text(if (session.working(turn.id)) "●" else "○", Modifier.semantics { contentDescription = if (session.working(turn.id)) "Working" else "Waiting for input" }.padding(4.dp))
                Text(if (fork) "Branch from ${if (turn.parentIsUser) "user" else "agent"} · $title" else title,
                    Modifier.weight(1f).clickable { open(turn.id) }.padding(4.dp), maxLines = 2)
                if (favorite) Text("★", Modifier.semantics { contentDescription = "Favorite" }.padding(4.dp))
                if (flags != null && !turn.session.isNullOrEmpty()) Box {
                    Text("⋯", Modifier.clickable(enabled = editable) { showActions = true }.padding(4.dp)
                        .semantics { contentDescription = "More actions for $title" })
                    DropdownMenu(expanded = showActions, onDismissRequest = { showActions = false }) {
                        DropdownMenuItem(text = { Text(if (favorite) "Remove favorite" else "Favorite") }, onClick = {
                            showActions = false
                            update(turn, "favorite", !favorite)
                        })
                        DropdownMenuItem(text = { Text(if (archived) "Restore" else "Archive") }, onClick = {
                            showActions = false
                            update(turn, "archived", !archived)
                        })
                    }
                }
            }
            if (expanded) Column(Modifier.padding(start = 8.dp)) {
                AgentHistoryRows(descendants, children, byId, seen + turn.id, session, flags, editable, update, open)
            }
        }
    }
}
</ui:copy>

History and message branches allocate a conversation session per tab. Selection,
draft, settings and recorded editors remain with that tab while independent
observers attach durable history and live activity. The server still admits runs;
a pane's Stop and usage only describe its selected ancestry. Put branch controls
after the message and settings beneath the composer, so split panes stay clear.

Branch copies are composer drafts, never editable recorded cards. An assistant-answer save creates an immutable human-edited branch with a request ID and original-source hash; it performs no inference. Tool inputs/results retain raw payloads and display formatted JSON on expansion. Conversation reuse and activity indicators are independent of file identity.

Compose keeps each command card keyed to the host invocation. Its decision
buttons require the current turn and the matching live preview. The disclosure
can show output as it arrives and stays usable after the turn completes.

<ui:copy id="simple-android-agent-pane">
@Composable internal fun ObserveSimpleAgent(workspace: Workspace) {
    val engine = workspace.engine
    workspace.allAgentSessions.forEach { session -> key(session) { ObserveConversation(workspace, engine, session) } }
}

@Composable private fun ObserveConversation(workspace: Workspace, engine: Engine?, session: AgentSession) {
    LaunchedEffect(engine, session) {
        if (engine == null) return@LaunchedEffect
        while (isActive && workspace.engine === engine) {
            engine.agentEvents().collect { event -> if (workspace.engine === engine) session.receive(event) }
            delay(2000)
        }
    }
    LaunchedEffect(engine, session, session.historyReload) {
        if (engine == null) { session.historyError = "Connect to a workspace server to use the agent."; return@LaunchedEffect }
        while (isActive) {
            val mutation = session.mutation
            var listed = false
            try {
                val (latest, totals, messageForks) = engine.agentHistory()
                listed = true
                if (workspace.engine !== engine) return@LaunchedEffect
                if (mutation == session.mutation && !session.sending) {
                    session.turns = latest
                    if (session.branchEdit == null) latest.firstOrNull { it.id == session.tip }?.session?.let { session.conversationKey = it }
                    session.historyLoaded = true
                    session.messageForks = messageForks
                    session.historyError = ""
                    session.totals = totals
                    if (!session.canStop) session.stopPending = false
                    val own = session.liveTurn
                    val active = latest.firstOrNull { it.status == "running" }
                    if (active != null) {
                        val state = engine.request("GET", "/api/docs/workspace/agent/python")
                        val capture = state.optJSONObject("edits")?.opt("captureRequest") as? String
                        val changes = state.optJSONObject("edits")?.optJSONArray("changes")
                        session.pendingCommand = if (isActive && workspace.engine === engine && mutation == session.mutation && state.opt("turn") == active.id && changes != null) {
                            (0 until changes.length()).asSequence().mapNotNull { changes.optJSONObject(it) }
                                .firstOrNull { it.optString("status") == "pending" && it.optString("name") == "Run sandboxed command" }
                                ?.let { PendingAgentCommand(active.id, it.getString("id"), it.getString("newText")) }
                        } else null
                        session.waitingTurn = active.id.takeIf { state.opt("turn") == active.id && changes != null && (0 until changes.length()).any { changes.optJSONObject(it)?.optString("status") == "pending" } }
                        if (capture != null && state.opt("turn") == own && isActive && workspace.engine === engine &&
                            mutation == session.mutation && own == session.liveTurn) {
                            engine.request("POST", "/api/docs/workspace/agent/python/review",
                                JSONObject().put("capture_request", capture)
                                    .put("context", liveAgentContext(simpleAgentContext(workspace))))
                        }
                    } else { session.waitingTurn = null; session.pendingCommand = null; if (own != null) session.liveTurn = null }
                    if (isActive && workspace.engine === engine && mutation == session.mutation) session.reviewReadError = ""
                }
            }
            catch (cancelled: CancellationException) { throw cancelled }
            catch (failure: Exception) {
                if (isActive && workspace.engine === engine && mutation == session.mutation) {
                    if (listed) session.reviewReadError = "Cannot refresh agent review: ${failure.message}"
                    else session.historyError = "Cannot read agent history: ${failure.message}"
                }
            }
            delay(1000)
        }
    }
}

@OptIn(ExperimentalLayoutApi::class)
@Composable private fun AgentCommandCard(
    record: AgentCommand,
    canDecide: Boolean,
    modifier: Modifier = Modifier,
    decide: suspend (Boolean, Boolean) -> Boolean,
) {
    var expanded by remember { mutableStateOf(false) }
    var arguments by remember { mutableStateOf(false) }
    var submitting by remember { mutableStateOf(false) }
    var submitted by remember { mutableStateOf(false) }
    val scope = rememberCoroutineScope()
    val waiting = record.state == "awaiting_approval"
    fun submit(accepted: Boolean, always: Boolean) {
        if (!canDecide || submitting || submitted) return
        submitting = true
        scope.launch {
            try { submitted = decide(accepted, always) }
            finally { submitting = false }
        }
    }
    OutlinedCard(modifier.fillMaxWidth(), border = androidx.compose.foundation.BorderStroke(
        1.dp, if (waiting) MaterialTheme.colorScheme.primary else MaterialTheme.colorScheme.outlineVariant,
    )) {
        Column(Modifier.padding(12.dp), verticalArrangement = Arrangement.spacedBy(5.dp)) {
            if (waiting) Text(if (submitted) "Decision submitted" else "Your approval is needed",
                style = MaterialTheme.typography.titleMedium,
                modifier = Modifier.semantics { liveRegion = LiveRegionMode.Polite })
            SelectionContainer { Text(record.command, fontFamily = androidx.compose.ui.text.font.FontFamily.Monospace) }
            if (waiting) {
                Text("Working directory and write access", style = MaterialTheme.typography.labelMedium)
                SelectionContainer { Text(record.cwd) }
                Text("Network access is disabled. Always approve applies to these exact arguments and folder in this conversation while the server is running.",
                    style = MaterialTheme.typography.bodySmall)
                TextButton(onClick = { arguments = !arguments }) { Text(if (arguments) "Hide exact arguments" else "Exact arguments") }
                if (arguments) SelectionContainer { Text(JSONArray(record.argv).toString(2)) }
                val enabled = canDecide && !submitting && !submitted
                FlowRow(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
                    Button(onClick = { submit(true, false) }, enabled = enabled) { Text("Run once") }
                    OutlinedButton(onClick = { submit(false, false) }, enabled = enabled) { Text("Decline") }
                    OutlinedButton(onClick = { submit(true, true) }, enabled = enabled) { Text("Always approve") }
                }
            } else {
                Text(record.label, style = MaterialTheme.typography.labelMedium)
                if (record.state == "running") LinearProgressIndicator(Modifier.fillMaxWidth().semantics { contentDescription = "Command running" })
                record.reason?.let { Text(it, style = MaterialTheme.typography.bodySmall) }
                TextButton(onClick = { expanded = !expanded }) { Text(if (expanded) "Hide terminal output" else "Terminal output") }
                if (expanded) {
                    Text("Working directory", style = MaterialTheme.typography.labelMedium)
                    SelectionContainer { Text(record.cwd) }
                    if (record.approval == "remembered") Text("Used your approval for this command in this conversation.")
                    listOf("Standard output" to record.stdout, "Standard error" to record.stderr).forEach { (label, output) ->
                        if (!output.isNullOrEmpty()) {
                            Text(label, style = MaterialTheme.typography.labelMedium)
                            SelectionContainer {
                                Text(output, Modifier.heightIn(max = 192.dp).verticalScroll(rememberScrollState()),
                                    fontSize = 12.sp, fontFamily = androidx.compose.ui.text.font.FontFamily.Monospace)
                            }
                        }
                    }
                    if (record.truncated) Text("Output was limited to 8 KiB per stream.")
                    if (record.stdout.isNullOrEmpty() && record.stderr.isNullOrEmpty())
                        Text(if (record.state == "running") "Waiting for output…" else "No output recorded.")
                }
            }
        }
    }
}

@Composable fun AgentPane(engine: Engine?, session: AgentSession, workspace: Workspace) {
    val scope = workspace.viewModelScope
    var commandDecisionBusy by remember(engine, session) { mutableStateOf(false) }
    fun current(review: PendingAgentCommand) = engine != null && workspace.engine === engine &&
        !session.stopPending && session.tip == review.turn && session.pendingCommand == review &&
        session.turns.any { it.id == review.turn && it.status == "running" }
    suspend fun decide(review: PendingAgentCommand, accepted: Boolean, always: Boolean): Boolean {
        if (!current(review) || commandDecisionBusy || engine == null) return false
        commandDecisionBusy = true
        session.mutation++
        try {
            val response = engine.request("POST", "/api/docs/workspace/agent/python/review-exact",
                JSONObject().put("turn", review.turn).put("id", review.id).put("accepted", accepted).put("always", always)
                    .put("before", debugHash("")).put("after", debugHash(review.preview)))
            if (!response.optBoolean("received")) return false
            if (current(review)) session.pendingCommand = null
            return true
        } catch (cancelled: CancellationException) {
            throw cancelled
        } catch (failure: Exception) {
            if (current(review)) session.error = "Could not submit command decision: ${failure.message}"
            return false
        } finally {
            commandDecisionBusy = false
            session.mutation++
        }
    }
    val running = if (session.branchEdit?.user == false) session.sending else session.running
    val transcript = session.transcript
    val list = rememberLazyListState()
    val approvalPosition = remember(session) { BringIntoViewRequester() }
    val pending = session.pendingCommand?.takeIf { current(it) }
    val mediaEpoch = workspace.sourceNavigationEpoch
    val sendable = session.prompt.isNotBlank() || session.attachments.isNotEmpty()
    val canAttach = engine != null && !running && !session.preparingMedia && session.branchEdit?.user != false
    Column(Modifier.fillMaxSize()) {
        LazyColumn(Modifier.weight(1f).fillMaxWidth(), state = list, contentPadding = PaddingValues(10.dp), verticalArrangement = Arrangement.spacedBy(12.dp)) {
            if (session.transcript.isEmpty()) item {
                Text("What shall we work on?", style = MaterialTheme.typography.titleLarge)
                Text("Write a literate document below. Code and explanations belong together.")
            }
            items(transcript, key = { it.first.id }) { (turn, userOnly) -> Column {
                Text("You", style = MaterialTheme.typography.labelMedium)
                Box(Modifier.fillMaxWidth().padding(start = 24.dp)) {
                    Surface(shape = androidx.compose.foundation.shape.RoundedCornerShape(12.dp), color = MaterialTheme.colorScheme.surfaceContainer) {
                        AgentDocument(session, session.document("${turn.id}-user", turn.prompt), session.fenceReading(turn, false), workspace)
                    }
                }
                turn.attachments.forEach { item ->
                    NativeMediaPreview(engine?.attachmentUrl(turn.id, item.index), item.name, item.type.startsWith("video/"),
                        Modifier.fillMaxWidth().height(156.dp))
                }
                if (session.messageForks && (turn.backend == null || turn.backend == "python"))
                    TextButton(onClick = { workspace.openConversation(turn.id, true, session) }) { Text("Branch from user message") }
                if (!userOnly) {
                val activity = session.activity[turn.id]
                Text(turn.model?.let { "Agent · $it" } ?: "Agent", style = MaterialTheme.typography.labelMedium)
                turn.commands.forEach { record -> key(record.id) {
                    val preview = session.pendingCommand?.takeIf { it.id == record.id && it.turn == turn.id && current(it) }
                    AgentCommandCard(record, preview != null && !commandDecisionBusy,
                        if (preview != null) Modifier.bringIntoViewRequester(approvalPosition) else Modifier) { accepted, always ->
                        preview != null && decide(preview, accepted, always)
                    }
                } }
                val tools = activity?.tools.orEmpty().filter { it.name != "run_command" || turn.commands.isEmpty() }
                if (tools.isNotEmpty()) {
                    var expanded by remember { mutableStateOf(false) }
                    TextButton(onClick = { expanded = !expanded }) { Text("Tool calls (${tools.size})") }
                    if (expanded) tools.forEach { tool ->
                        var detail by remember { mutableStateOf(false) }
                        TextButton(onClick = { detail = !detail }) {
                            Text(tool.name + " · " + when (tool.ok) {
                                true -> "Completed"
                                false -> "Failed"
                                null -> if (turn.status == "running") "Running" else "Outcome unavailable"
                            })
                        }
                        if (detail) {
                            tool.input?.let { Text("Input", fontSize = 11.sp); SelectionContainer { Text(formattedToolJSON(it), fontSize = 12.sp, fontFamily = androidx.compose.ui.text.font.FontFamily.Monospace) } }
                            tool.result?.let { Text("Result", fontSize = 11.sp); SelectionContainer { Text(formattedToolJSON(it), fontSize = 12.sp, fontFamily = androidx.compose.ui.text.font.FontFamily.Monospace) } }
                        }
                    }
                }
                if (turn.status == "running" && (session.stopPending || turn.commands.none { it.state == "awaiting_approval" || it.state == "running" })) Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                    CircularProgressIndicator(Modifier.size(14.dp), strokeWidth = 2.dp)
                    Text(if (session.stopPending) "Stopping…" else activity?.phase ?: "Starting…", fontSize = 12.sp)
                }
                val answer = turn.answer ?: turn.error ?: activity?.answer
                if (answer != null) {
                    AgentDocument(session, session.document("${turn.id}-agent", answer), session.fenceReading(turn, true), workspace)
                }
                if (session.messageForks && turn.answer != null && (turn.backend == null || turn.backend == "python"))
                    TextButton(onClick = { workspace.openConversation(turn.id, false, session) }) { Text("Branch from assistant message") }
                }
            } }
        }
        val notice = session.error.ifEmpty { session.reviewReadError }
        if (notice.isNotEmpty()) Text(notice, color = MaterialTheme.colorScheme.error, fontSize = 12.sp, modifier = Modifier.padding(6.dp))
        session.selection?.userFork?.let { Text("New branch from ${if (it) "user" else "assistant"} message. ${if (session.branchEdit?.user == false) "Save the edited answer to create it." else "Send to start it."}", fontSize = 12.sp) }
        HorizontalDivider()
        Column(Modifier.fillMaxWidth().padding(12.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
            Column(
                Modifier.weight(1f, fill = false).fillMaxWidth().verticalScroll(rememberScrollState()),
                verticalArrangement = Arrangement.spacedBy(6.dp),
            ) {
                Text(session.branchEdit?.let { "Edit ${if (it.user) "user" else "assistant"} message · The original stays unchanged." } ?: "Your message · Paste any source excerpts you want the model to read.", style = MaterialTheme.typography.labelMedium)
                val draft = session.draft
                val revision = draft.agentDraftRevision
                val source = draft.text
                val reading = AgentFenceReading("draft", "user", source, draft = true) {
                    draft.agentDraftRevision == revision && draft.text == source
                }
                LaunchedEffect(revision, source) { session.debugger?.retireAgentDraft(draft) }
                val epoch = workspace.sourceNavigationEpoch
                val languageEnabled = engine != null && source.isNotEmpty()
                DisposableEffect(draft, engine, epoch, languageEnabled) {
                    val language = engine?.takeIf { languageEnabled }?.let { server ->
                        NativeLanguage(server, draft, scope, ownerCurrent = {
                            workspace.engine === server && workspace.sourceNavigationEpoch == epoch
                        }).also {
                            draft.language = it
                            it.start()
                        }
                    }
                    onDispose {
                        if (draft.language === language) draft.language = null
                        language?.close()
                    }
                }
                AgentDocument(session, draft, reading, workspace, Modifier.fillMaxWidth().height(140.dp),
                    submitMessage = {
                        if (engine != null) scope.launch(start = CoroutineStart.UNDISPATCHED) {
                            session.send(engine, current = {
                                workspace.engine === engine && workspace.sourceNavigationEpoch == epoch
                            }) { simpleAgentContext(workspace) }
                        }
                    },
                )
            }
            if (session.attachments.isNotEmpty()) androidx.compose.foundation.lazy.LazyRow(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
                items(session.attachments) { item ->
                    Column {
                        NativeMediaPreview(null, item.name, item.video, Modifier.width(140.dp).height(90.dp), draft = item)
                        TextButton(enabled = canAttach, onClick = { session.attachments = session.attachments.filter { it !== item } }) {
                            Text("Remove ${item.name}")
                        }
                    }
                }
            }
            if (session.preparingMedia) Text("Preparing attachment…", fontSize = 12.sp)
            Row(Modifier.fillMaxWidth(), horizontalArrangement = Arrangement.End) {
                if (session.branchEdit?.user != false) NativeAttachmentButton(session, canAttach) {
                    workspace.engine === engine && workspace.sourceNavigationEpoch == mediaEpoch
                }
                if (session.canStop) {
                    WithDisabledReason(if (session.stopPending) "A stop request is in progress." else null) { available -> FilledIconButton(enabled = available, onClick = { scope.launch { session.stop(engine) } }) {
                        Text("■", Modifier.semantics { contentDescription = "Stop" })
                    } }
                } else {
                    if (session.branchEdit?.user != false) {
                        TextButton(enabled = engine != null && !running && !session.preparingMedia && sendable, onClick = {
                            if (engine != null && session.draft.state.composition == null) scope.launch(start = CoroutineStart.UNDISPATCHED) {
                                session.send(engine, current = { workspace.engine === engine }, goalAssigned = true) { simpleAgentContext(workspace) }
                            }
                        }) { Text("Send as goal") }
                    }
                    WithDisabledReason(if (engine == null) "Connect to a workspace server first." else if (running) "Wait for the current agent turn to finish." else if (session.preparingMedia) "Wait for the attachment to finish preparing." else if (session.branchEdit?.user != false && !sendable) "Enter a message or attach a file." else null) { available -> FilledIconButton(enabled = available, onClick = {
                        if (engine != null) scope.launch(start = CoroutineStart.UNDISPATCHED) {
                            session.send(engine, current = { workspace.engine === engine }) { simpleAgentContext(workspace) }
                        }
                    }) { Text("↑", Modifier.semantics { contentDescription = if (session.branchEdit?.user == false) "Save assistant branch" else "Send" }, fontSize = 22.sp) } }
                }
            }
        }
        PaneStatusBar {
            AgentStatus(session, engine, Modifier.weight(1f))
            if (pending != null) PaneStatusAction("Approval needed", "Jump to command approval") {
                val index = transcript.indexOfFirst { it.first.id == pending.turn && !it.second }
                if (index >= 0) scope.launch {
                    if (list.layoutInfo.visibleItemsInfo.none { it.index == index }) list.scrollToItem(index)
                    approvalPosition.bringIntoView()
                }
            }
            PaneStatusAction("✎", "New conversation") { workspace.openConversation() }
        }
    }
}

</ui:copy>

## Bound long messages without changing their source

A long message scrolls within its document card; shorter messages retain compact
heights. Provider and effort choices use floating menus, so opening one does not
move the conversation. Changing a selection retains the draft buffer.

<ui:copy id="simple-android-agent-message-controls">
@Composable private fun AgentDocument(session: AgentSession, buffer: DocumentBuffer, reading: AgentFenceReading?, workspace: Workspace,
    modifier: Modifier = Modifier.fillMaxWidth().height((buffer.text.lines().size * 22 + 36).coerceIn(100, 420).dp),
    submitMessage: (() -> Unit)? = null,
) {
    key(buffer) {
        val engine = workspace.engine
        val epoch = workspace.sourceNavigationEpoch
        val scope = workspace.viewModelScope
        val construction = if (reading != null && !reading.draft && engine != null) {
            remember(buffer, engine, epoch, engine.sourceRootAddress, engine.sourceWorkspaceID, reading.turn, reading.side, reading.source) {
                RecordedConstructionReader(engine, buffer, reading) {
                    workspace.engine === engine && workspace.sourceNavigationEpoch == epoch
                }
            }
        } else null
        val actions = if (reading != null && engine != null) RecordedRunActions(
            session.recordedRun(buffer),
            start = { line -> scope.launch {
                session.runRecordedFence(engine, buffer, reading, line) {
                    workspace.engine === engine && workspace.sourceNavigationEpoch == epoch
                }
            } },
            refresh = { run -> scope.launch { session.refreshRecordedRun(engine, run) } },
        ) else null
        LanguageEditor(
            buffer, session.debugger.takeIf { reading != null },
            modifier,
            recorded = reading?.copy(current = { reading.current() && workspace.engine === engine && workspace.sourceNavigationEpoch == epoch }),
            reviewPatch = if (reading == null || reading.draft) null else { line -> scope.launch { workspace.agentProposals.prepareRecordedPatch(workspace, reading, line) } },
            recordedRun = actions,
            recordedConstruction = construction,
            patchCommentEngine = engine.takeIf { reading != null && !reading.draft },
            submitMessage = submitMessage,
        )
        if (reading?.draft != true) EmbeddedMedia(buffer, engine, isMessage = true)
    }
}
@Composable internal fun AgentStatus(session: AgentSession, engine: Engine?, modifier: Modifier = Modifier) {
    var expanded by remember { mutableStateOf(false) }
    var custom by remember { mutableStateOf(false) }
    var codexModels by remember(engine) { mutableStateOf(listOf("gpt-6.1-sol")) }
    LaunchedEffect(expanded, session.provider, engine) {
        if (!expanded || session.provider != "codex-subscription" || engine == null) return@LaunchedEffect
        try {
            val models = engine.request("GET", "/api/agents/codex-subscription/models").getJSONArray("models")
            if (models.length() > 0) {
                codexModels = (0 until models.length()).map(models::getString)
                if (session.model in codexModels) custom = false
            }
        } catch (cancelled: CancellationException) { throw cancelled }
        catch (_: Exception) { /* The built-in choices remain available. */ }
    }
    val (icon, models, login) = when (session.provider) {
        "claude-subscription" -> Triple("✳", listOf("sonnet", "opus", "haiku"), "claude auth login")
        "grok-subscription" -> Triple("◈", listOf("grok-build"), "grok login")
        else -> Triple("⌘", codexModels, "codex login")
    }
    val efforts = when (session.provider) {
        "claude-subscription" -> listOf("low", "medium", "high", "xhigh", "max")
        "grok-subscription" -> emptyList()
        else -> listOf("low", "medium", "high", "xhigh", "max")
    }
    Row(modifier, horizontalArrangement = Arrangement.spacedBy(4.dp)) {
        Box(Modifier.weight(1f, fill = false)) {
            Text("$icon ${session.model.ifEmpty { models.first() }} ◴ ${session.effort.ifEmpty { "Default" }}",
                fontSize = 11.sp, maxLines = 1, modifier = Modifier.semantics { contentDescription = "Agent settings" }
                    .clickable(role = androidx.compose.ui.semantics.Role.Button) {
                        custom = session.model.isNotEmpty() && session.model !in models
                        expanded = true
                    })
            DropdownMenu(expanded, { expanded = false }) {
                Column(Modifier.widthIn(max = 280.dp).padding(12.dp)) {
                    AgentChoice("Provider", session.provider, listOf("codex-subscription" to "ChatGPT Subscription", "claude-subscription" to "Claude", "grok-subscription" to "Grok"), !session.running) {
                        session.provider = it; session.model = ""; session.effort = ""; custom = false
                    }
                    AgentChoice("Model", if (custom) "custom" else session.model, listOf("" to "Default (${models.first()})") + models.map { it to it } + ("custom" to "Custom model…"), !session.running) {
                        custom = it == "custom"
                        if (!custom) session.model = it
                    }
                    if (custom) WithDisabledReason(if (session.running) "Wait for the current agent turn to finish." else null) { available -> OutlinedTextField(session.model, { session.model = it }, enabled = available, label = { Text("Custom model") }, singleLine = true) }
                    AgentChoice("Effort", session.effort, listOf("" to if (efforts.isEmpty()) "Managed by provider" else "Default") + efforts.map { it to it }, !session.running && efforts.isNotEmpty()) { session.effort = it }
                    Text("Model presets depend on subscription access. Sign in on the workspace server with $login.", fontSize = 11.sp)
                }
            }
        }
        val known = session.transcript.filterNot { it.second }.mapNotNull { (turn, _) ->
            if (turn.status == "running") session.activity[turn.id]?.tokens else turn.tokens
        }
        Text(if (known.isEmpty() && session.transcript.isEmpty() && !session.sending) "0 tokens" else if (known.isEmpty()) "Tokens unavailable" else "${java.text.NumberFormat.getIntegerInstance().format(known.sum())} tokens", fontSize = 11.sp, maxLines = 1)
    }
}

@Composable private fun AgentChoice(label: String, selected: String, choices: List<Pair<String, String>>, enabled: Boolean, change: (String) -> Unit) {
    var expanded by remember { mutableStateOf(false) }
    Box {
        WithDisabledReason(if (!(enabled)) "Wait for the current agent turn to finish." else null) { available -> OutlinedButton(enabled = available, onClick = { expanded = true }) { Text("$label: ${choices.firstOrNull { it.first == selected }?.second ?: selected}") } }
        DropdownMenu(expanded, { expanded = false }) { choices.forEach { (value, title) ->
            DropdownMenuItem(text = { Text(title) }, onClick = { expanded = false; change(value) })
        } }
    }
}
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

## Review a recorded change from its gutter line

The workspace review store carries comments and replies independently of the
conversation. The quote, full hash, turn and line identify the retained patch
even when the files it describes have changed.

<ui:copy id="android-recorded-patch-comment">
@Composable internal fun RecordedPatchComment(engine: Engine, buffer: DocumentBuffer, reading: AgentFenceReading, line: Int, opening: Int) {
    val scope = rememberCoroutineScope()
    val source = reading.source
    val path = "hick-agent-message:///${reading.turn}-agent.md"
    val quote = remember(source, line) { source.split('\n').getOrNull(line) } ?: return
    var target by remember(source, line) { mutableStateOf<JSONObject?>(null) }
    var history by remember(source, line) { mutableStateOf<JSONObject?>(null) }
    var thread by remember(source, line) { mutableStateOf<String?>(null) }
    var draft by remember(source, line) { mutableStateOf("") }
    var notice by remember(source, line) { mutableStateOf("") }
    var busy by remember(source, line) { mutableStateOf(false) }
    fun current() = reading.current() && buffer.text == source
    suspend fun load() {
        val reply = engine.request("GET", "/api/reviews")
        if (current()) { history = reply; notice = "" }
    }
    LaunchedEffect(engine, buffer, source, line) {
        val hash = withContext(Dispatchers.Default) { debugHash(source) }
        if (!current()) return@LaunchedEffect
        target = JSONObject().put("kind","patch-line").put("path",path).put("quote",quote)
            .put("source_hash",hash).put("lines",org.json.JSONArray(listOf(line+1,line+1)))
            .put("relationship",JSONObject().put("turn",reading.turn).put("side","assistant").put("patch_opening_line",opening+1))
        try { load() }
        catch (error: kotlinx.coroutines.CancellationException) { throw error }
        catch (error: Exception) { notice = error.message.orEmpty() }
    }
    val events = history?.optJSONArray("events")
    val threads = (0 until (events?.length() ?: 0)).mapNotNull { index ->
        val event = events?.optJSONObject(index) ?: return@mapNotNull null
        val root = event.optJSONObject("target") ?: return@mapNotNull null
        event.takeIf {
            root.optString("kind") == "patch-line" && root.optString("path") == path &&
                root.optString("source_hash") == target?.optString("source_hash") &&
                root.optJSONArray("lines")?.optInt(0) == line + 1 && root.optString("quote") == quote
        }
    }
    Column(Modifier.padding(10.dp), verticalArrangement = Arrangement.spacedBy(6.dp)) {
        Text("Patch line ${line+1}", style = MaterialTheme.typography.titleSmall)
        Text(quote, fontSize = 12.sp)
        for (root in threads) TextButton(onClick = { thread = root.getString("thread") }) { Text(root.getString("body").take(70)) }
        if (thread != null) {
            TextButton(onClick = { thread = null }) { Text("New thread") }
            for (index in 0 until (events?.length() ?: 0)) {
                val event = events?.optJSONObject(index) ?: continue
                if (event.optString("thread") == thread) Text(event.optString("body"))
            }
        }
        OutlinedTextField(draft, { draft = it }, label = { Text(if (thread == null) "Write a comment" else "Write a reply") }, maxLines = 4)
        Row {
            WithDisabledReason(if (busy) "An operation is already in progress." else if (target == null) "Select a comment target first." else if (history == null) "Wait for the comment history to load." else if (!(draft.isNotBlank())) "Enter a comment first." else null) { available -> TextButton(enabled = available, onClick = {
                if (!current()) return@TextButton
                val savedDraft = draft
                val selected = thread
                val body = JSONObject().put("scope",history?.getString("scope")).put("action","comment").put("body",savedDraft)
                    .put("target",if (selected == null) target else JSONObject.NULL).put("thread",selected ?: JSONObject.NULL)
                busy = true
                scope.launch {
                    try {
                        val saved = engine.request("POST","/api/reviews",body)
                        if (!current()) return@launch
                        if (draft == savedDraft) draft = ""
                        thread = saved.getString("thread")
                        load()
                    } catch (error: kotlinx.coroutines.CancellationException) { throw error }
                    catch (error: Exception) { history = null; notice = error.message.orEmpty() + " Refresh comments before retrying." }
                    finally { busy = false }
                }
            }) { Text(if (thread == null) "Save comment" else "Save reply") } }
            WithDisabledReason(if (busy) "An operation is already in progress." else null) { available -> TextButton(enabled = available, onClick = {
                scope.launch {
                    try { load() }
                    catch (error: kotlinx.coroutines.CancellationException) { throw error }
                    catch (error: Exception) { notice = error.message.orEmpty() }
                }
            }) { Text("Refresh comments") } }
        }
        if (notice.isNotEmpty()) Text(notice, fontSize = 12.sp)
    }
}
</ui:copy>

<ui:file path="apps/android-simple/app/src/main/java/com/hickorydocs/simple/AgentPane.kt"><ui:paste select="#simple-716e739687-0"/><ui:paste select="#simple-android-recorded-run-controller"/><ui:paste select="#simple-android-agent-send"/><ui:paste select="#simple-android-recorded-run"/><ui:paste select="#simple-android-recorded-construction"/><ui:paste select="#simple-android-agent-history"/><ui:paste select="#simple-android-agent-pane"/><ui:paste select="#simple-android-agent-message-controls"/><ui:paste select="#android-recorded-patch-comment"/></ui:file>

## `apps/android-simple/app/src/main/java/com/hickorydocs/simple/NativeMedia.kt`

The system picker and camera return only the explicitly selected media. Camera output uses a private cache URI with a temporary grant to the camera app. Remove the capture after reading it and pause draft or recorded playback when its preview leaves the pane.

<ui:copy id="android-agent-media">
package com.hickorydocs.simple

import android.app.Activity
import android.content.ClipData
import android.content.ContentResolver
import android.content.Intent
import android.graphics.Bitmap
import android.graphics.BitmapFactory
import android.graphics.ImageDecoder
import android.net.Uri
import android.os.Build
import android.provider.MediaStore
import android.provider.OpenableColumns
import android.text.TextUtils
import android.webkit.WebView
import android.widget.MediaController
import android.widget.VideoView
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.lazy.LazyRow
import androidx.compose.foundation.lazy.items
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.semantics.contentDescription
import androidx.compose.ui.semantics.semantics
import androidx.compose.ui.unit.dp
import androidx.compose.ui.viewinterop.AndroidView
import androidx.core.content.FileProvider
import java.io.ByteArrayOutputStream
import java.io.File
import java.io.InputStream
import java.net.URLEncoder
import java.util.Base64
import kotlinx.coroutines.CancellationException
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.launch
import kotlinx.coroutines.withContext
import org.json.JSONObject

data class NativeAgentMedia(val name: String, val type: String, val index: Int)

internal data class NativeMediaAttachment(val name: String, val type: String, val bytes: ByteArray) {
    val video get() = type.startsWith("video/")
    val encodedSize get() = (bytes.size + 2) / 3 * 4
    fun wire() = JSONObject().put("name", name).put("media_type", type)
        .put("data", Base64.getEncoder().encodeToString(bytes))
}

internal fun mediaType(path: String): String? = when (path.substringAfterLast('.', "").lowercase()) {
    "mp4", "m4v" -> "video/mp4"
    "mov" -> "video/quicktime"
    "webm" -> "video/webm"
    "ogv" -> "video/ogg"
    "png", "jpg", "jpeg", "gif", "webp", "svg", "avif", "bmp", "ico", "tif", "tiff", "heic", "heif" -> "image/*"
    else -> null
}

internal fun Engine.mediaUrl(path: String): Uri =
    Uri.parse(origin.resolve("/api/asset?path=" + URLEncoder.encode(path, "UTF-8")).toString())

internal fun Engine.attachmentUrl(turn: String, index: Int): Uri =
    Uri.parse(origin.toString()).buildUpon().path("/api/docs/workspace/agent/turns")
        .appendPath(turn).appendPath("attachments").appendPath(index.toString()).build()

private const val VIDEO_LIMIT = 8 * 1024 * 1024

private fun InputStream.boundedBytes(limit: Int): ByteArray = use {
    val result = ByteArrayOutputStream()
    val chunk = ByteArray(65536)
    while (true) {
        val count = read(chunk)
        if (count < 0) break
        check(count <= limit - result.size()) { "Choose a smaller file or record a shorter clip." }
        result.write(chunk, 0, count)
    }
    check(result.size() != 0) { "The file is empty. Choose another file." }
    result.toByteArray()
}

private fun prepareMedia(name: String, type: String?, input: InputStream): NativeMediaAttachment {
    val kind = mediaType(name)
    val video = kind?.takeIf { it.startsWith("video/") } ?: type?.takeIf {
        it in setOf("video/mp4", "video/quicktime", "video/webm", "video/ogg")
    }
    val safeName = name.substringAfterLast('/').take(56)
    if (video != null) return NativeMediaAttachment(safeName, video, input.boundedBytes(VIDEO_LIMIT))
    val raw = input.boundedBytes(25 * 1024 * 1024)
    check(type?.startsWith("image/") == true || kind == "image/*") { "Choose an image or an MP4, MOV, WebM or Ogg video." }
    val image = if (Build.VERSION.SDK_INT >= 28) {
        ImageDecoder.decodeBitmap(ImageDecoder.createSource(java.nio.ByteBuffer.wrap(raw))) { decoder, info, _ ->
            decoder.allocator = ImageDecoder.ALLOCATOR_SOFTWARE
            val scale = minOf(1.0, 1024.0 / maxOf(info.size.width, info.size.height))
            decoder.setTargetSize(maxOf(1, (info.size.width * scale).toInt()), maxOf(1, (info.size.height * scale).toInt()))
        }
    } else {
        val info = BitmapFactory.Options().apply { inJustDecodeBounds = true }
        BitmapFactory.decodeByteArray(raw, 0, raw.size, info)
        val longEdge = maxOf(info.outWidth, info.outHeight)
        check(longEdge > 0) { "Could not read the image. Choose a PNG or JPEG." }
        val sample = Integer.highestOneBit(maxOf(1, longEdge / 1024)) * 2
        BitmapFactory.decodeByteArray(raw, 0, raw.size, BitmapFactory.Options().apply { inSampleSize = if (longEdge <= 1024) 1 else sample })
            ?: error("Could not read the image. Choose a PNG or JPEG.")
    }
    try {
        for (edge in listOf(1024, 768, 512, 256)) {
            val scale = minOf(1.0, edge.toDouble() / maxOf(image.width, image.height))
            val bitmap = Bitmap.createScaledBitmap(image, maxOf(1, (image.width * scale).toInt()),
                maxOf(1, (image.height * scale).toInt()), true)
            val bytes = ByteArrayOutputStream()
            try { bitmap.compress(Bitmap.CompressFormat.PNG, 100, bytes) }
            finally { if (bitmap !== image) bitmap.recycle() }
            if (bytes.size() <= 128 * 1024) {
                return NativeMediaAttachment(safeName.substringBeforeLast('.') + ".png", "image/png", bytes.toByteArray())
            }
        }
    } finally { image.recycle() }
    error("Could not prepare the photo. Crop it or choose a smaller picture.")
}

private fun ContentResolver.prepareMedia(uri: Uri): NativeMediaAttachment {
    val name = query(uri, arrayOf(OpenableColumns.DISPLAY_NAME), null, null, null)?.use {
        if (it.moveToFirst()) it.getString(0) else null
    } ?: uri.lastPathSegment ?: "Attachment"
    val type = getType(uri)
    return prepareMedia(name, type, openInputStream(uri) ?: error("Cannot read this file. Choose it again."))
}

@Composable
internal fun NativeAttachmentButton(session: AgentSession, enabled: Boolean, current: () -> Boolean) {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val active by rememberUpdatedState(current)
    var expanded by remember { mutableStateOf(false) }
    var pending by remember { mutableStateOf<File?>(null) }
    var pendingTip by remember { mutableStateOf<String?>(null) }
    fun prepare(tip: String?, read: () -> NativeMediaAttachment) {
        if (!active() || session.tip != tip || session.running || session.preparingMedia) return
        session.preparingMedia = true
        scope.launch {
            try {
                val file = withContext(Dispatchers.IO) { read() }
                if (active() && session.tip == tip && !session.running) session.attach(file)
            } catch (cancelled: CancellationException) { throw cancelled }
            catch (failure: Exception) {
                if (active() && session.tip == tip) session.error = failure.message ?: "Could not attach media. Choose another file."
            } finally { session.preparingMedia = false }
        }
    }
    val documents = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        if (uri != null) prepare(pendingTip) { context.contentResolver.prepareMedia(uri) }
    }
    val capture = rememberLauncherForActivityResult(ActivityResultContracts.StartActivityForResult()) { result ->
        val file = pending
        pending = null
        if (file != null) {
            if (result.resultCode == Activity.RESULT_OK && active() && session.tip == pendingTip && !session.running && !session.preparingMedia) {
                prepare(pendingTip) {
                    try { if (file.length() == 0L && result.data?.data != null) context.contentResolver.prepareMedia(result.data!!.data!!)
                        else prepareMedia(if (file.extension == "mp4") "camera-video.mp4" else "camera-photo.jpg", null, file.inputStream()) }
                    finally { file.delete() }
                }
            } else file.delete()
        }
    }
    DisposableEffect(Unit) { onDispose { pending?.delete() } }

    fun camera(video: Boolean) {
        expanded = false
        try {
            val folder = File(context.cacheDir, "camera").apply { mkdirs() }
            val file = File.createTempFile("capture-", if (video) ".mp4" else ".jpg", folder)
            pending = file; pendingTip = session.tip
            val output = FileProvider.getUriForFile(context, "${context.packageName}.agent-camera", file)
            val intent = Intent(if (video) MediaStore.ACTION_VIDEO_CAPTURE else MediaStore.ACTION_IMAGE_CAPTURE)
                .putExtra(MediaStore.EXTRA_OUTPUT, output)
                .addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION or Intent.FLAG_GRANT_WRITE_URI_PERMISSION)
            intent.clipData = ClipData.newRawUri("Agent attachment", output)
            if (video) intent.putExtra(MediaStore.EXTRA_DURATION_LIMIT, 15)
                .putExtra(MediaStore.EXTRA_SIZE_LIMIT, VIDEO_LIMIT.toLong()).putExtra(MediaStore.EXTRA_VIDEO_QUALITY, 0)
            capture.launch(intent)
        } catch (_: Exception) {
            pending?.delete(); pending = null
            session.error = "Could not open the camera. Check that a camera app is available or attach an existing file."
        }
    }

    Box {
        IconButton(enabled = enabled, onClick = { expanded = true }) {
            Text("📎", Modifier.semantics { contentDescription = "Attachments" })
        }
        DropdownMenu(expanded = expanded && enabled, onDismissRequest = { expanded = false }) {
            DropdownMenuItem(text = { Text("Attach media…") }, onClick = {
                expanded = false
                pendingTip = session.tip
                documents.launch(arrayOf("image/*", "video/*"))
            })
            DropdownMenuItem(text = { Text("Take picture") }, onClick = { camera(false) })
            DropdownMenuItem(text = { Text("Record video") }, onClick = { camera(true) })
        }
    }
}

@Composable
internal fun NativeMediaPreview(uri: Uri?, name: String, video: Boolean, modifier: Modifier, draft: NativeMediaAttachment? = null) {
    val context = LocalContext.current
    var staged by remember(draft) { mutableStateOf<Uri?>(null) }
    var failed by remember(uri, draft) { mutableStateOf(false) }
    LaunchedEffect(draft) {
        if (draft?.video != true) return@LaunchedEffect
        val copy = withContext(Dispatchers.IO) {
            File.createTempFile("preview-", ".${draft.name.substringAfterLast('.', "mp4")}", context.cacheDir)
        }
        try {
            withContext(Dispatchers.IO) { copy.writeBytes(draft.bytes) }
            staged = Uri.fromFile(copy)
            kotlinx.coroutines.awaitCancellation()
        } catch (cancelled: CancellationException) { throw cancelled }
        catch (_: Exception) { failed = true }
        finally { copy.delete() }
    }
    val address = if (video) uri ?: staged else uri ?: draft?.let {
        Uri.parse("data:image/png;base64," + Base64.getEncoder().encodeToString(it.bytes))
    }
    when {
        failed -> Text("Could not display $name. Check the file or try another format.", modifier)
        address == null -> if (draft != null) CircularProgressIndicator(modifier.size(20.dp))
            else Text("Media is unavailable. Reconnect and try again.", modifier)
        video -> key(address) {
            AndroidView(factory = { host -> VideoView(host).apply {
                contentDescription = name
                val media = MediaController(host)
                media.setAnchorView(this)
                setMediaController(media)
                setOnErrorListener { _, _, _ -> failed = true; true }
                setOnPreparedListener { seekTo(1) }
                setVideoURI(address)
            } }, modifier = modifier, onRelease = { it.stopPlayback() })
        }
        else -> key(address) {
            AndroidView(factory = { host -> WebView(host).apply {
                contentDescription = name
                settings.javaScriptEnabled = false
                settings.allowFileAccess = false
                settings.allowContentAccess = false
                setBackgroundColor(android.graphics.Color.TRANSPARENT)
                val base = if (address.scheme == "http") "http://hickory-media.invalid/" else "https://hickory-media.invalid/"
                loadDataWithBaseURL(base, """
                    <!doctype html><meta name="viewport" content="width=device-width,initial-scale=1">
                    <meta http-equiv="Content-Security-Policy" content="default-src 'none'; img-src https: http: data:; style-src 'unsafe-inline'">
                    <style>html,body{margin:0;height:100%}img{width:100%;height:100%;object-fit:contain}</style>
                    <img src="${TextUtils.htmlEncode(address.toString())}" alt="${TextUtils.htmlEncode(name)}">
                """.trimIndent(), "text/html", "UTF-8", null)
            } }, modifier = modifier, onRelease = { it.destroy() })
        }
    }
}

@Composable
internal fun EmbeddedMedia(buffer: DocumentBuffer, engine: Engine?, isMessage: Boolean = false) {
    if (engine == null || buffer.inlineMarkup.source != buffer.text) return
    val text = buffer.text
    val embeds = buffer.inlineMarkup.media.mapNotNull { link ->
        val path = workspaceLinkTarget(link.href, if (isMessage) "" else buffer.file.path)?.path
        val uri = path?.let(engine::mediaUrl) ?: Uri.parse(link.href).takeIf { it.scheme in listOf("http", "https") && it.host != null }
            ?: return@mapNotNull null
        Triple(uri, text.substring(link.from, link.to), mediaType(path ?: uri.path.orEmpty())?.startsWith("video/") == true)
    }
    if (embeds.isEmpty()) return
    LazyRow(Modifier.fillMaxWidth().height(142.dp), horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        items(embeds) { (uri, name, video) -> NativeMediaPreview(uri, name, video, Modifier.width(224.dp).height(142.dp)) }
    }
}
</ui:copy>
<ui:file path="apps/android-simple/app/src/main/java/com/hickorydocs/simple/NativeMedia.kt"><ui:paste select="#android-agent-media"/></ui:file>

</ui:doc>
