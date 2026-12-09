<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Adapt shared commands to native workspace operations

For maintainers changing workspace services independently of the editor renderer.

Bind command IDs to existing workspace operations at the UI boundary. Source/save/refactoring methods remain the authoritative implementations. A fresh context getter reads the current buffer and navigation trail when a retained command executes. Window and connection actions are supplied by the scene/activity rather than stored in the workspace, avoiding an activity lifetime or window API in the model. The same command values feed menus and Search Everywhere.

Line commands check scalar boundaries and the mounted field's composition
before applying a single exact-source edit. They move the original line
bodies, preserve the separators, and pass the backward or forward selection
to the same draft path used by the editor's undo command.

Expansion asks the engine to parse the current draft. It accepts a reply
only while the same command still owns the selection and the revision.
Shrinking retraces successful steps without another request. Both operations
retain selection direction and leave the presentation of folded lines in place.
The primary range keeps its anchor and caret. Secondary ranges travel with
it in one request. Keep the original roster so Shrink can separate ranges
that expanded to the same syntax node.
A focused Agent tab supplies its own composer buffer for these two commands.
Confirm the same buffer and engine before adopting a response. The composer
keeps its draft on the conversation and has no workspace file save target.

Next Occurrence and Previous Occurrence use the current Android workspace
buffer even when the Edit menu has taken focus. The command checks the
buffer, selection, draft revision, and provider before moving the caret,
then returns focus to that same editor. Put both commands beside the
local Find action so opening Edit with the keyboard visible does not
require scrolling through project actions to reach them.

<ui:copy id="simple-workspace-command-adapters-android">
package com.hickorydocs.simple

import androidx.compose.ui.text.TextRange
import kotlinx.coroutines.CancellationException
import org.json.JSONArray
import org.json.JSONObject

internal class SelectionExpansion {
    private var request = 0L
    private var revision = -1L
    private var rosterRevision = -1L
    private var currentSelections = emptyList<TextRange>()
    private val history = mutableListOf<List<TextRange>>()

    fun move(expand: Boolean, workspace: Workspace, buffer: DocumentBuffer) {
        val ticket = ++request
        if (buffer.state.composition != null) return
        val revision = buffer.sourceRevision
        val source = buffer.text
        val path = buffer.file.path
        val selections = roster(buffer, source) ?: return
        val rosterRevision = buffer.multiSelectionRevision
        if (this.revision != revision || this.rosterRevision != rosterRevision || currentSelections != selections) history.clear()
        val retained = buffer.retainedDraft
        if (selections.any { !boundary(source, it.min) || !boundary(source, it.max) }) return
        val stillForeground = workspace.captureForegroundNavigation()
        val engine = workspace.engine

        fun install(target: List<TextRange>): Boolean {
            if (!stillForeground() || workspace.selectionCommandBuffer !== buffer || workspace.engine !== engine ||
                request != ticket || buffer.sourceRevision != revision ||
                buffer.file.path != path || buffer.retainedDraft !== retained || buffer.multiSelectionRevision != rosterRevision ||
                roster(buffer, source) != selections) return false
            val installed = if (target.size == 1) buffer.selectSourceRange(target.first(), source, revealStructure = false)
                else buffer.selectMultiple(target.map { NativeSourceEdit(it.min, it.max, "") }, source,
                    revealStructure = false, primary = target.first())
            if (!installed) return false
            this.revision = buffer.sourceRevision
            this.rosterRevision = buffer.multiSelectionRevision
            currentSelections = target
            buffer.focusSource?.invoke()
            return true
        }
        if (!expand) {
            val previous = history.lastOrNull()
            if (previous != null && install(previous)) history.removeAt(history.lastIndex)
            return
        }

        fun apply(results: List<JSONObject?>?) {
            val nodes = results?.takeIf { it.size == selections.size }
            val proposed = selections.mapIndexed { index, selection ->
                val wider = syntaxRange(nodes?.get(index), selection, source)
                    ?: widerLocalRange(source, selection) ?: selection
                if (selection.reversed) TextRange(wider.max, wider.min) else wider
            }
            val combined = mergeRanges(proposed)
            if (combined != selections && install(combined)) history.add(selections)
        }
        if (engine == null || source.length > 512 * 1024) { apply(null); return }
        workspace.runCommand {
            val results = try {
                val payload = JSONObject().put("path", path).put("source", source)
                if (selections.size == 1) {
                    payload.put("from", selections.first().min).put("to", selections.first().max)
                } else {
                    payload.put("ranges", JSONArray(selections.map { JSONObject().put("from", it.min).put("to", it.max) }))
                }
                val reply = engine.request("POST", "/api/structure/selection", payload)
                if (selections.size == 1) listOf(reply.optJSONObject("range"))
                else reply.optJSONArray("ranges")?.takeIf { it.length() == selections.size }
                    ?.let { ranges -> List(ranges.length()) { ranges.optJSONObject(it) } }
            } catch (cancelled: CancellationException) {
                throw cancelled
            } catch (_: Exception) { null }
            apply(results)
        }
    }

    private fun roster(buffer: DocumentBuffer, source: String): List<TextRange>? {
        val primary = buffer.sourceSelection
        val rest = buffer.multiRanges
        if (rest.size < 2) return listOf(primary)
        if (buffer.multiSource != source || rest.first().from != primary.min || rest.first().to != primary.max) return null
        return listOf(primary) + rest.drop(1).map { TextRange(it.from, it.to) }
    }

    private fun syntaxRange(node: JSONObject?, selection: TextRange, source: String): TextRange? {
        val from = node?.optInt("from", -1) ?: return null
        val to = node.optInt("to", -1)
        return if (from <= selection.min && to >= selection.max && (from < selection.min || to > selection.max) &&
            boundary(source, from) && boundary(source, to)) TextRange(from, to) else null
    }

    private fun mergeRanges(ranges: List<TextRange>): List<TextRange> {
        val merged = mutableListOf<TextRange>()
        for (range in ranges.sortedBy { it.min }) {
            val last = merged.lastOrNull()
            if (last != null && (last.min == range.min || range.min < last.max)) {
                merged[merged.lastIndex] = TextRange(last.min, maxOf(last.max, range.max))
            } else {
                merged.add(TextRange(range.min, range.max))
            }
        }
        if (ranges.first().reversed) merged[0] = TextRange(merged[0].max, merged[0].min)
        return merged
    }

    private fun boundary(source: String, at: Int): Boolean {
        if (at !in 0..source.length) return false
        if (at == 0 || at == source.length) return true
        return !(source[at - 1] == '\r' && source[at] == '\n') &&
            !(source[at - 1].isHighSurrogate() && source[at].isLowSurrogate())
    }

    private fun widerLocalRange(source: String, selection: TextRange): TextRange? {
        val at = selection.min
        val start = source.lastIndexOf('\n', at - 1) + 1
        val lf = source.indexOf('\n', at)
        val end = when {
            lf < 0 -> source.length
            lf > start && source[lf - 1] == '\r' -> lf - 1
            else -> lf
        }
        if (at <= end && selection.collapsed) {
            val before = wordEnd.find(source.substring(start, at))?.value?.length ?: 0
            val after = wordStart.find(source.substring(at, end))?.value?.length ?: 0
            if (before + after > 0) return TextRange(at - before, at + after)
        }
        if (selection.max <= end && (selection.min != start || selection.max != end)) return TextRange(start, end)
        return if (selection.min == 0 && selection.max == source.length) null else TextRange(0, source.length)
    }

    companion object {
        private val wordEnd = Regex("[\\p{javaUnicodeIdentifierPart}$]+$")
        private val wordStart = Regex("^[\\p{javaUnicodeIdentifierPart}$]+")
    }
}

private enum class LineCommand {
    moveLinesUp, moveLinesDown, duplicateLines, deleteLines, toggleLineComment;

    fun apply(buffer: DocumentBuffer, rules: SimpleEnterRules? = null) {
        if (buffer.readOnly || buffer.saving || buffer.state.composition != null || buffer.multiRanges.size > 1) return
        val source = buffer.text
        val plan = plan(source, buffer.sourceSelection, buffer.file.path, rules) ?: return
        val edits = if (source.substring(plan.edit.from, plan.edit.to) == plan.edit.text) emptyList() else listOf(plan.edit)
        val retained = buffer.retainedDraft
        if (edits.isEmpty() && retained != null) {
            if (retained.select(plan.selection)) buffer.recordRetainedSelection(plan.selection)
        } else buffer.applySourceEdits(edits, source, plan.selection)
    }

    private data class Row(val start: Int, val end: Int, val next: Int?)
    private data class Plan(val edit: NativeSourceEdit, val selection: TextRange)

    private fun plan(source: String, selection: TextRange, path: String, rules: SimpleEnterRules?): Plan? {
        val start = selection.min
        val end = selection.max
        fun boundary(at: Int): Boolean {
            if (at !in 0..source.length) return false
            if (at == 0 || at == source.length) return true
            return !(source[at - 1] == '\r' && source[at] == '\n') &&
                !(source[at - 1].isHighSurrogate() && source[at].isLowSurrogate())
        }
        if (!boundary(start) || !boundary(end)) return null

        fun row(at: Int): Row {
            val from = source.lastIndexOf('\n', at - 1) + 1
            val lf = source.indexOf('\n', at)
            if (lf < 0) return Row(from, source.length, null)
            val to = if (lf > from && source[lf - 1] == '\r') lf - 1 else lf
            return Row(from, to, lf + 1)
        }
        val first = row(start)
        val last = row(if (start == end) end else end - 1)
        val previous = if (first.start == 0) null else row(first.start - 1)
        val next = last.next?.let(::row)
        fun moved(delta: Int, ending: Int): TextRange {
            val from = start + delta
            val to = (if (end <= last.end) end else last.end + ending) + delta
            return if (selection.reversed) TextRange(to, from) else TextRange(from, to)
        }
        fun edit(from: Int, to: Int, text: String, target: TextRange) =
            Plan(NativeSourceEdit(from, to, text), target)

        val body = source.substring(first.start, last.end)
        return when (this) {
            toggleLineComment -> {
                val marker = lineCommentMarker(source, first.start, last.end, path, rules ?: return null) ?: return null
                val positions = mutableListOf<Int>()
                var line = first
                var rows = 0
                while (true) {
                    if (++rows > 10_000) return null
                    val content = source.substring(line.start, line.end)
                    val prefix = content.takeWhile { it == ' ' || it == '\t' }.length
                    if (prefix < content.length || first.start == last.start) positions.add(line.start + prefix)
                    if (line.start == last.start) break
                    line = row(line.next ?: return null)
                }
                if (positions.isEmpty()) return null
                val remove = positions.all { source.startsWith(marker, it) }
                val replacement = StringBuilder(body)
                var anchor = selection.start
                var caret = selection.end
                for (at in positions.asReversed()) {
                    val after = at + marker.length
                    val length = if (remove) marker.length + (if (source.getOrNull(after) == ' ') 1 else 0) else 0
                    val inserted = if (remove) "" else "$marker "
                    replacement.replace(at - first.start, at - first.start + length, inserted)
                    fun map(point: Int) = if (point <= at) point else maxOf(at, point - length) + inserted.length
                    anchor = map(anchor)
                    caret = map(caret)
                }
                edit(first.start, last.end, replacement.toString(), TextRange(anchor, caret))
            }
            deleteLines -> {
                val at = if (next == null) previous?.end ?: first.start else first.start
                edit(at, next?.start ?: last.end, "", TextRange(at))
            }
            duplicateLines -> {
                val separator = next?.let { source.substring(last.end, it.start) }
                    ?: previous?.let { source.substring(it.end, first.start) } ?: "\n"
                val inserted = separator + body
                edit(last.end, last.end, inserted, moved(inserted.length, if (next == null) 0 else separator.length))
            }
            moveLinesUp -> {
                previous ?: return null
                val separator = source.substring(previous.end, first.start)
                edit(previous.start, last.end, body + separator + source.substring(previous.start, previous.end),
                    moved(previous.start - first.start, separator.length))
            }
            moveLinesDown -> {
                next ?: return null
                val prefix = source.substring(next.start, next.end) + source.substring(last.end, next.start)
                edit(first.start, next.end, prefix + body, moved(prefix.length, (next.next ?: next.end) - next.end))
            }
        }
    }
}

private val androidCompletionCommand = CommandDescriptor("editor.complete", "Show Completions", "Edit", "writable")
private val androidSignatureCommand = CommandDescriptor("editor.signature", "Show Parameter Hints", "Edit", "editor")
private val androidNextOccurrence = CommandDescriptor("editor.nextOccurrence", "Next Occurrence", "Edit", "editor")
private val androidPreviousOccurrence = CommandDescriptor("editor.previousOccurrence", "Previous Occurrence", "Edit", "editor")

internal fun androidEditorCommandDescriptors(descriptors: List<CommandDescriptor>): List<CommandDescriptor> =
    descriptors.toMutableList().apply {
        addAll(indexOfFirst { it.id == "editor.tools" }.takeIf { it >= 0 } ?: size,
            listOf(androidCompletionCommand, androidSignatureCommand))
        val find = indexOfFirst { it.id == "edit.find" }
        addAll(if (find < 0) size else find + 1, listOf(androidNextOccurrence, androidPreviousOccurrence))
    }

// Opening the touch menu can retire the editor's painted marks. Ask for the
// current caret again and verify that the workspace still owns the reply.
private suspend fun Workspace.moveOccurrence(forward: Boolean) {
    val buffer = currentBuffer ?: return
    val provider = buffer.language ?: run {
        status = "Language services are unavailable for this source."
        return
    }
    val source = buffer.text
    val selection = buffer.sourceSelection
    val revision = buffer.sourceRevision
    val providerVersion = provider.caretProviderVersion
    if (buffer.resourceDeleted || !selection.collapsed || buffer.multiRanges.size > 1 || buffer.state.composition != null) return
    val occurrences = provider.readOccurrences(source, selection.start)
    if (currentBuffer !== buffer || buffer.language !== provider || provider.caretProviderVersion != providerVersion ||
        buffer.sourceRevision != revision || buffer.sourceSelection != selection || buffer.resourceDeleted ||
        buffer.state.composition != null || buffer.multiRanges.size > 1) return
    val target = nativeOccurrenceTarget(occurrences, selection.start, forward) ?: run {
        status = "No other occurrence at the current caret."
        return
    }
    if (buffer.selectSourceRange(target.from, target.from, source)) buffer.focusSource?.invoke()
}

private val Workspace.selectionCommandBuffer: DocumentBuffer?
    get() = currentBuffer ?: agentSession(active)?.draft

private val Workspace.commentCommandBuffer: DocumentBuffer?
    get() = selectionCommandBuffer?.takeUnless { it.readOnly || it.saving }

fun Workspace.commands(descriptors:List<CommandDescriptor>,ui:Map<String,()->Unit> = emptyMap(), enterRules: SimpleEnterRules? = null):List<WorkspaceCommand> {
    val handlers=mutableMapOf<String,()->Unit>(
        "file.open" to {chooseFileCommand("Open File")},"file.new" to {newTab()},
        "file.save" to {runCommand {save()}},"file.saveAs" to {chooseFileCommand("Save As")},"file.saveAll" to {runCommand {saveAll()}},"file.refresh" to {runCommand {refresh()}},"file.close" to {active?.let {close(it)};Unit},
        "shell.search" to {showEverywhere=true},"edit.find" to {currentBuffer?.showFind=true;Unit},"workspace.find" to {showWorkspaceSearch=true},
        "source.history" to {runCommand{sourceHistory.open(this)}},
        "agent.proposals" to {runCommand{agentProposals.open(this)}},
        "source.templates" to {showTemplates=true;runCommand{sourceTemplates.refresh(this)}},
        "symbol.rename" to {changes.open("rename",this)},"symbol.fixAll" to {changes.open("fixAll",this)},"symbol.sourceActions" to {changes.open("sourceActions",this)},"symbol.organizeImports" to {changes.open("organizeImports",this)},"symbol.actions" to {changes.open("actions",this)},"document.format" to {changes.open("format",this)},"document.cleanup" to {changes.open("cleanup",this)},
        "workspace.moveEntry" to {changes.open("entryMove",this)},
        "workspace.undo" to {changes.open("undo",this)},"workspace.redo" to {changes.open("redo",this)},"document.attribution" to {currentBuffer?.file?.path?.let{gitAttribution.close();gitAttribution=GitAttributionModel(it);showReview=false;showHistory=false;showAttribution=true};Unit},"workspace.commit" to {showAttribution=false;showHistory=false;showReview=true},"workspace.review" to {showAttribution=false;showHistory=false;showReview=true},"workspace.history" to {showAttribution=false;gitHistory.close();gitHistory=GitHistoryModel(GitHistoryRequest.Log(null));showReview=false;showHistory=true},"document.history" to {showAttribution=false;gitHistory.close();gitHistory=GitHistoryModel(GitHistoryRequest.Log(currentBuffer?.file?.path));showReview=false;showHistory=true},"workspace.coverage" to {showCoverage=true},"workspace.recovery" to {showRecovery=true},"workspace.construction" to {showConstruction=true},"workspace.tests" to {showTests=true},"workspace.problems" to {showProblems=true},"workspace.analysis" to {showAnalysis=true},
        "problem.next" to {runCommand {navigateProblem(1)}},"problem.previous" to {runCommand {navigateProblem(-1)}},"navigation.back" to {runCommand {navigateHistory(-1)}},"navigation.forward" to {runCommand {navigateHistory(1)}},
        "editor.undo" to {currentBuffer?.snippets?.undoSource();Unit},"editor.redo" to {currentBuffer?.snippets?.redoSource();Unit},
        "editor.snippetNext" to {currentBuffer?.snippets?.move(1);Unit},"editor.snippetPrevious" to {currentBuffer?.snippets?.move(-1);Unit},"editor.snippetFinish" to {currentBuffer?.snippets?.finish();Unit},"editor.snippetChoices" to {currentBuffer?.showSnippetTools=true;Unit},
        "editor.tools" to {runCommand {currentBuffer?.language?.inspect()};runCommand {currentBuffer?.language?.complete()}},"editor.rectangle" to {currentBuffer?.selectRectangle();Unit},"editor.cursorBelow" to {currentBuffer?.addCursor(1);Unit},"editor.cursorAbove" to {currentBuffer?.addCursor(-1);Unit},
        "view.files" to {show("files")},"view.toggleFiles" to {toggleFilesPane()},"view.agent" to {openConversation()},"view.agentHistory" to {show("agent-history")},"view.performance" to {openPerformanceProfiles();Unit},"view.terminal" to {runCommand {openTerminal()}},"view.splitRight" to {split("horizontal")},"view.splitBelow" to {split("vertical")},"view.move" to {moveNext()}
    )
    for (command in LineCommand.entries.filter { it != LineCommand.toggleLineComment }) {
        handlers["editor." + command.name] = { currentBuffer?.let { command.apply(it) } }
    }
    handlers["editor.toggleLineComment"] = { commentCommandBuffer?.let { LineCommand.toggleLineComment.apply(it, enterRules) }; Unit }
    handlers["editor.expandSelection"] = { selectionCommandBuffer?.let { it.selectionExpansion.move(true, this, it) }; Unit }
    handlers["editor.shrinkSelection"] = { selectionCommandBuffer?.let { it.selectionExpansion.move(false, this, it) }; Unit }
    handlers["editor.complete"] = { currentBuffer?.showCaretCompletions?.invoke() }
    handlers["editor.signature"] = { currentBuffer?.showCaretSignature?.invoke() }
    handlers["editor.nextOccurrence"] = { runCommand { moveOccurrence(true) } }
    handlers["editor.previousOccurrence"] = { runCommand { moveOccurrence(false) } }
    for(query in SemanticQuery.entries)handlers["semantic."+query.name.replaceFirstChar {it.lowercase()}]={runCommand {currentBuffer?.language?.navigate(query)}}
    handlers.putAll(ui)
    val androidDescriptors = androidEditorCommandDescriptors(descriptors)
    return workspaceCommands({CommandContext(currentBuffer!=null,currentBuffer?.readOnly==false,currentBuffer?.dirty ?: false,currentBuffer?.saving ?: false,navigationTrail.canBack,navigationTrail.canForward,active!=null,layout.groups().size,currentBuffer?.snippets?.isActive==true,currentBuffer?.snippets?.choices?.isNotEmpty()==true,currentBuffer?.snippets?.canUndo==true,currentBuffer?.snippets?.canRedo==true,separateFiles=separateFilesPane != null,selectionEditor=selectionCommandBuffer != null,commentEditor=commentCommandBuffer != null && enterRules != null)},handlers,androidDescriptors)
}
suspend fun Workspace.openEverywhere(target:SearchTarget,commands:List<WorkspaceCommand>) {
    target.commandID?.let {id->val command=commands.firstOrNull {it.id==id};if(command==null||command.reason!=null){status=target.reason ?: "Command unavailable. Refresh Search Everywhere.";return};showEverywhere=false;command.run();return}
    val path=target.path ?: return;val location=target.location;val source=target.source
    if(location!=null && source!=null) {
        if(analysis.current(path,source)==null||buffers[path]?.text!=source){status="Symbol source changed. Read the workspace again.";return}
        openSemanticLocation(location,allowDirty=true,expectedSource=source);showEverywhere=false;return
    }
    fun find(files:List<FileNode>):FileNode? {for(file in files){if(file.path==path)return file;find(file.children)?.let {return it}};return null}
    val file=(buffers[path]?.file ?: find(rootFiles))?.takeUnless {it.dir} ?: run {status="File no longer listed. Refresh the workspace.";return}
    open(file);showEverywhere=false
}
</ui:copy>

<ui:file path="apps/android-simple/app/src/main/java/com/hickorydocs/simple/WorkspaceCommandAdapters.kt"><ui:paste select="#simple-workspace-command-adapters-android"/></ui:file>
</ui:doc>
