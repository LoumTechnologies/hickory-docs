<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Adapt shared commands to native workspace operations

For maintainers changing workspace services independently of the editor renderer.

Bind command IDs to existing workspace operations at the UI boundary. Source/save/refactoring methods remain the authoritative implementations. A fresh context getter reads the current buffer and navigation trail when a retained command executes. Window and connection actions are supplied by the scene/activity rather than stored in the workspace, avoiding an activity lifetime or window API in the model. The same command values feed menus and Search Everywhere.

Line commands check scalar boundaries and the mounted field's composition
before applying a single exact-source edit. They move the original line
bodies, preserve the separators, and pass the backward or forward selection
to the same draft path used by the editor's undo command.

<ui:copy id="simple-workspace-command-adapters-android">
package com.hickorydocs.simple

import androidx.compose.ui.text.TextRange

private enum class LineCommand {
    moveLinesUp, moveLinesDown, duplicateLines, deleteLines;

    fun apply(buffer: DocumentBuffer) {
        if (buffer.readOnly || buffer.saving || buffer.state.composition != null || buffer.multiRanges.size > 1) return
        val source = buffer.text
        val plan = plan(source, buffer.sourceSelection) ?: return
        val edits = if (source.substring(plan.edit.from, plan.edit.to) == plan.edit.text) emptyList() else listOf(plan.edit)
        val retained = buffer.retainedDraft
        if (edits.isEmpty() && retained != null) {
            if (retained.select(plan.selection)) buffer.recordRetainedSelection(plan.selection)
        } else buffer.applySourceEdits(edits, source, plan.selection)
    }

    private data class Row(val start: Int, val end: Int, val next: Int?)
    private data class Plan(val edit: NativeSourceEdit, val selection: TextRange)

    private fun plan(source: String, selection: TextRange): Plan? {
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

fun Workspace.commands(descriptors:List<CommandDescriptor>,ui:Map<String,()->Unit> = emptyMap()):List<WorkspaceCommand> {
    val handlers=mutableMapOf<String,()->Unit>(
        "file.open" to {chooseFileCommand("Open File")},"file.new" to {newTab()},
        "file.save" to {runCommand {save()}},"file.saveAs" to {chooseFileCommand("Save As")},"file.saveAll" to {runCommand {saveAll()}},"file.refresh" to {runCommand {refresh()}},"file.close" to {active?.let {close(it)};Unit},
        "shell.search" to {showEverywhere=true},"edit.find" to {currentBuffer?.showFind=true;Unit},"workspace.find" to {showWorkspaceSearch=true},
        "source.history" to {runCommand{sourceHistory.open(this)}},
        "agent.proposals" to {runCommand{agentProposals.open(this)}},
        "source.templates" to {showTemplates=true;runCommand{sourceTemplates.refresh(this)}},
        "symbol.rename" to {changes.open("rename",this)},"symbol.fixAll" to {changes.open("fixAll",this)},"symbol.sourceActions" to {changes.open("sourceActions",this)},"symbol.organizeImports" to {changes.open("organizeImports",this)},"symbol.actions" to {changes.open("actions",this)},"document.format" to {changes.open("format",this)},"document.cleanup" to {changes.open("cleanup",this)},
        "workspace.moveEntry" to {changes.open("entryMove",this)},
        "workspace.undo" to {changes.open("undo",this)},"workspace.redo" to {changes.open("redo",this)},"document.attribution" to {currentBuffer?.file?.path?.let{gitAttribution.close();gitAttribution=GitAttributionModel(it);showReview=false;showHistory=false;showAttribution=true};Unit},"workspace.review" to {showAttribution=false;showHistory=false;showReview=true},"workspace.history" to {showAttribution=false;gitHistory.close();gitHistory=GitHistoryModel(GitHistoryRequest.Log(null));showReview=false;showHistory=true},"document.history" to {showAttribution=false;gitHistory.close();gitHistory=GitHistoryModel(GitHistoryRequest.Log(currentBuffer?.file?.path));showReview=false;showHistory=true},"workspace.coverage" to {showCoverage=true},"workspace.recovery" to {showRecovery=true},"workspace.construction" to {showConstruction=true},"workspace.tests" to {showTests=true},"workspace.problems" to {showProblems=true},"workspace.analysis" to {showAnalysis=true},
        "problem.next" to {runCommand {navigateProblem(1)}},"problem.previous" to {runCommand {navigateProblem(-1)}},"navigation.back" to {runCommand {navigateHistory(-1)}},"navigation.forward" to {runCommand {navigateHistory(1)}},
        "editor.undo" to {currentBuffer?.snippets?.undoSource();Unit},"editor.redo" to {currentBuffer?.snippets?.redoSource();Unit},
        "editor.snippetNext" to {currentBuffer?.snippets?.move(1);Unit},"editor.snippetPrevious" to {currentBuffer?.snippets?.move(-1);Unit},"editor.snippetFinish" to {currentBuffer?.snippets?.finish();Unit},"editor.snippetChoices" to {currentBuffer?.showSnippetTools=true;Unit},
        "editor.tools" to {runCommand {currentBuffer?.language?.inspect()};runCommand {currentBuffer?.language?.complete()}},"editor.rectangle" to {currentBuffer?.selectRectangle();Unit},"editor.cursorBelow" to {currentBuffer?.addCursor(1);Unit},"editor.cursorAbove" to {currentBuffer?.addCursor(-1);Unit},
        "view.files" to {show("files")},"view.toggleFiles" to {toggleFilesPane()},"view.agent" to {openConversation()},"view.agentHistory" to {show("agent-history")},"view.performance" to {openPerformanceProfiles();Unit},"view.terminal" to {runCommand {openTerminal()}},"view.splitRight" to {split("horizontal")},"view.splitBelow" to {split("vertical")},"view.move" to {moveNext()}
    )
    for (command in LineCommand.entries) {
        handlers["editor." + command.name] = { currentBuffer?.let { command.apply(it) } }
    }
    for(query in SemanticQuery.entries)handlers["semantic."+query.name.replaceFirstChar {it.lowercase()}]={runCommand {currentBuffer?.language?.navigate(query)}}
    handlers.putAll(ui)
    return workspaceCommands({CommandContext(currentBuffer!=null,currentBuffer?.readOnly==false,currentBuffer?.dirty ?: false,currentBuffer?.saving ?: false,navigationTrail.canBack,navigationTrail.canForward,active!=null,layout.groups().size,currentBuffer?.snippets?.isActive==true,currentBuffer?.snippets?.choices?.isNotEmpty()==true,currentBuffer?.snippets?.canUndo==true,currentBuffer?.snippets?.canRedo==true,separateFiles=separateFilesPane != null)},handlers,descriptors)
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
