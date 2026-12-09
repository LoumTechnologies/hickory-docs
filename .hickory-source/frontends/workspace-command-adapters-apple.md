<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Adapt shared commands to native workspace operations

For maintainers changing workspace services independently of the editor renderer.

Bind command IDs to existing workspace operations at the UI boundary. Source/save/refactoring methods remain the authoritative implementations. A fresh context getter reads the current buffer and navigation trail when a retained command executes. Window and connection actions are supplied by the scene/activity rather than stored in the workspace, avoiding an activity lifetime or window API in the model. The same command values feed menus and Search Everywhere. On Mac, asking for
completions or parameter hints focuses the mounted source and opens its local
popup. Language tools remains the entry point for inspecting the document.

The line commands locate LF separators in the current UTF-16 text and
carry CRLF as a unit. Moves exchange line bodies around their separator.
Duplication follows the adjoining separator, including at an unterminated
last line. The mounted source accepts the replacement and resulting
selection through its exact-source draft edit callback. The command
leaves a native composition or a multiple-selection roster in place.

Selection expansion asks the engine to parse the draft only when invoked.
Keep a history of accepted selections so Shrink can restore the previous
range without parsing. A moved caret, refreshed source, changed mounted
editor or newer command makes a pending response obsolete. With no grammar
range, use the local word, line and document boundaries. Move the selection
without forcing tables into source mode or opening folded sections.
The mounted editor keeps its primary range while the workspace records the
rest. Expand resolves the roster together and combines overlapping ranges.
When an Agent tab is active, its composer supplies the selection buffer.
Resolve that buffer again before applying a reply so switching conversations
retires the old request. The file commands use the workspace's file buffer.
Shrink restores the entire previous roster, even after that combination.

Show Completions uses the mounted caret handler on both Apple platforms.
The shared descriptor keeps the existing macOS shortcut customization entry
and puts the command in the iOS Edit menu.

<ui:copy id="simple-workspace-command-adapters-apple">
import Foundation

private let appleCompletionCommand = CommandDescriptor(id: "editor.complete", label: "Show Completions", group: "Edit", requires: "writable")
private let appleSignatureCommand = CommandDescriptor(id: "editor.signature", label: "Show Parameter Hints", group: "Edit", requires: "editor")
private let appleDocumentationCommand = CommandDescriptor(id: "editor.documentation", label: "Show Symbol Documentation", group: "Edit", requires: "editor")

#if os(macOS)
let macEditorCommandDescriptors = [
    appleCompletionCommand,
    appleSignatureCommand,
    appleDocumentationCommand,
    CommandDescriptor(id: "editor.insertElement", label: "Insert element…", group: "Edit", requires: "writable"),
    CommandDescriptor(id: "shell.fileSearch", label: "Go to File…", group: "Edit", requires: "always"),
    CommandDescriptor(id: "shell.actionSearch", label: "Find Command…", group: "Edit", requires: "always"),
    CommandDescriptor(id: "debug.breakpoint", label: "Toggle Breakpoint", group: "Debug", requires: "editor"),
    CommandDescriptor(id: "debug.continue", label: "Continue", group: "Debug", requires: "always"),
    CommandDescriptor(id: "debug.over", label: "Step Over", group: "Debug", requires: "always"),
    CommandDescriptor(id: "debug.in", label: "Step Into", group: "Debug", requires: "always"),
    CommandDescriptor(id: "debug.out", label: "Step Out", group: "Debug", requires: "always"),
]
#endif

@MainActor
final class SelectionExpansion {
    private struct Reply: Decodable {
        struct Range: Decodable { let from: Int; let to: Int }
        let range: Range?
        let ranges: [Range?]?
    }

    private var request = UUID()
    private var revision: UUID?
    private var selectionIdentity: UUID?
    private var editor: UUID?
    private var history: [[NSRange]] = []

    func move(_ expand: Bool, in workspace: Workspace, buffer: DocumentBuffer) {
        let ticket = UUID()
        request = ticket
        func roster(_ state: NativeSourceEditorState) -> [NSRange]? {
            let ranges = buffer.multiRanges
            if ranges.count > 1 {
                guard ranges.first == state.selection, buffer.sourceRevision.matches(buffer.multiSource),
                      state.selections == ranges.count else { return nil }
                return ranges
            }
            return state.selections == 1 ? [state.selection] : nil
        }
        guard let mounted = buffer.sourceEditorState?(), mounted.attached, !mounted.composing,
              let selections = roster(mounted) else { return }
        let revision = buffer.sourceEditIdentity, selectionIdentity = buffer.selectionIdentity
        if self.revision != revision || self.selectionIdentity != selectionIdentity || editor != mounted.identity {
            history.removeAll()
        }
        let source = buffer.text, path = buffer.file.path
        guard selections.allSatisfy({ validEnd($0, in: source) != nil }) else { return }
        let stillForeground = workspace.captureForegroundNavigation()

        func install(_ ranges: [NSRange]) -> Bool {
            guard stillForeground(), workspace.selectionCommandBuffer === buffer, request == ticket,
                  buffer.sourceEditIdentity == revision, buffer.selectionIdentity == selectionIdentity,
                  exactUTF8(buffer.file.path, path), let current = buffer.sourceEditorState?(),
                  current.identity == mounted.identity, current.attached, !current.composing,
                  roster(current) == selections else { return false }
            if ranges.count > 1 {
                guard buffer.selectMultiple(ranges, source: source, revealStructure: false) else { return false }
            } else {
                guard buffer.selectSourceKeepingPresentation?(ranges[0], source) == true else { return false }
                buffer.clearMulti()
            }
            self.revision = revision
            self.selectionIdentity = buffer.selectionIdentity
            self.editor = mounted.identity
            buffer.focusSource?()
            return true
        }

        if !expand {
            if let previous = history.last, install(previous) { history.removeLast() }
            return
        }

        func apply(_ results: [Reply.Range?]?) {
            let nodes = results.flatMap { $0.count == selections.count ? $0 : nil }
            let proposed = selections.enumerated().map { index, selection in
                syntaxRange(nodes?[index] ?? nil, containing: selection, in: source)
                    ?? widerLocalRange(source, selection) ?? selection
            }
            let combined = mergeRanges(proposed)
            if combined != selections, install(combined) { history.append(selections) }
        }
        guard let engine = workspace.engine, source.utf8.count <= 512 * 1024 else { apply(nil); return }
        var payload: [String: Any] = ["path": path, "source": source]
        let ranges = selections.map { ["from": $0.location, "to": NSMaxRange($0)] }
        if ranges.count == 1 {
            payload["from"] = ranges[0]["from"]
            payload["to"] = ranges[0]["to"]
        } else {
            payload["ranges"] = ranges
        }
        Task {
            let reply: Reply? = try? await engine.request("POST", "/api/structure/selection", body: payload)
            apply(selections.count == 1 ? [reply?.range] : reply?.ranges)
        }
    }

    private func syntaxRange(_ range: Reply.Range?, containing selection: NSRange, in source: String) -> NSRange? {
        let end = NSMaxRange(selection)
        guard let range, range.from >= 0, range.from <= selection.location, range.to >= end,
              range.to <= source.utf16.count, range.from < selection.location || range.to > end else { return nil }
        let target = NSRange(location: range.from, length: range.to - range.from)
        return validEnd(target, in: source) == nil ? nil : target
    }

    private func mergeRanges(_ ranges: [NSRange]) -> [NSRange] {
        var merged: [NSRange] = []
        for range in ranges.sorted(by: { ($0.location, $0.length) < ($1.location, $1.length) }) {
            if let last = merged.last, last.location == range.location || range.location < NSMaxRange(last) {
                merged[merged.count - 1] = NSUnionRange(last, range)
            } else {
                merged.append(range)
            }
        }
        return merged
    }

    private func validEnd(_ range: NSRange, in source: String) -> Int? {
        let text = source as NSString
        guard range.location >= 0, range.location <= text.length, range.length >= 0,
              range.length <= text.length - range.location else { return nil }
        let end = NSMaxRange(range)
        for at in [range.location, end] where at > 0 && at < text.length {
            if text.character(at: at - 1) == 13 && text.character(at: at) == 10 { return nil }
            if String.Index(utf16Offset: at, in: source).samePosition(in: source.unicodeScalars) == nil { return nil }
        }
        return end
    }

    private func widerLocalRange(_ source: String, _ selection: NSRange) -> NSRange? {
        let text = source as NSString, at = selection.location
        let previous = text.range(of: "\n", options: [.backwards, .literal], range: NSRange(location: 0, length: at))
        let start = previous.location == NSNotFound ? 0 : NSMaxRange(previous)
        let next = text.range(of: "\n", options: .literal, range: NSRange(location: at, length: text.length - at))
        var end = next.location == NSNotFound ? text.length : next.location
        if next.location != NSNotFound, end > start, text.character(at: end - 1) == 13 { end -= 1 }
        if at <= end, selection.length == 0 {
            let row = text.substring(with: NSRange(location: start, length: end - start)) as NSString
            let offset = at - start
            let before = row.range(of: "[\\p{ID_Continue}$]+$", options: .regularExpression, range: NSRange(location: 0, length: offset)).length
            let after = row.range(of: "^[\\p{ID_Continue}$]+", options: .regularExpression, range: NSRange(location: offset, length: row.length - offset)).length
            if before + after > 0 { return NSRange(location: at - before, length: before + after) }
        }
        let line = NSRange(location: start, length: end - start)
        if NSMaxRange(selection) <= end, line != selection { return line }
        let document = NSRange(location: 0, length: text.length)
        return selection == document ? nil : document
    }
}

private enum LineCommand: String, CaseIterable {
    case moveLinesUp, moveLinesDown, duplicateLines, deleteLines, toggleLineComment

    @MainActor func apply(to buffer: DocumentBuffer) {
        guard !buffer.readOnly, !buffer.saving, buffer.multiRanges.count < 2 else { return }
        let source = buffer.text
        if self == .toggleLineComment {
            guard let mounted = buffer.sourceEditorState?(), mounted.attached, mounted.editable,
                  !mounted.composing, mounted.selections == 1, mounted.sourceRevision.matches(source),
                  let plan = plan(in: source, selection: mounted.selection, path: buffer.file.path),
                  buffer.applyLineComment?(plan.edit, source, mounted.selection, plan.selection) == true else { return }
            buffer.focusSource?()
            return
        }
        let selection = buffer.selection
        guard let plan = plan(in: source, selection: selection, path: buffer.file.path) else { return }
        if exactUTF8((source as NSString).substring(with: plan.edit.range), plan.edit.text) {
            guard buffer.selectSourceRange?(plan.selection, source) == true else { return }
        } else if buffer.applyElementDraft?(plan.edit, source, plan.selection) != true {
            return
        }
        buffer.focusSource?()
    }

    private func plan(in text: String, selection: NSRange, path: String) -> (edit: NativeSourceEdit, selection: NSRange)? {
        let source = text as NSString, count = source.length
        let start = selection.location
        guard start >= 0, start <= count, selection.length >= 0, selection.length <= count - start else { return nil }
        let end = start + selection.length
        func boundary(_ at: Int) -> Bool {
            guard at > 0, at < count else { return true }
            if source.character(at: at - 1) == 13 && source.character(at: at) == 10 { return false }
            return String.Index(utf16Offset: at, in: text).samePosition(in: text.unicodeScalars) != nil
        }
        guard boundary(start), boundary(end) else { return nil }

        func row(at offset: Int) -> (start: Int, end: Int, next: Int?) {
            let before = source.range(of: "\n", options: [.backwards, .literal], range: NSRange(location: 0, length: offset))
            let start = before.location == NSNotFound ? 0 : NSMaxRange(before)
            let after = source.range(of: "\n", options: .literal, range: NSRange(location: offset, length: count - offset))
            guard after.location != NSNotFound else { return (start, count, nil) }
            let lf = after.location
            let end = lf > start && source.character(at: lf - 1) == 13 ? lf - 1 : lf
            return (start, end, lf + 1)
        }
        let first = row(at: start), last = row(at: end - (start == end ? 0 : 1))
        let previous = first.start == 0 ? nil : row(at: first.start - 1)
        let next = last.next.map { row(at: $0) }
        func slice(_ from: Int, _ to: Int) -> String {
            source.substring(with: NSRange(location: from, length: to - from))
        }
        func moved(_ delta: Int, ending: Int) -> NSRange {
            let from = start + delta, to = (end <= last.end ? end : last.end + ending) + delta
            return NSRange(location: from, length: to - from)
        }
        func edit(_ from: Int, _ to: Int, _ inserted: String, _ target: NSRange)
            -> (edit: NativeSourceEdit, selection: NSRange) {
            (NativeSourceEdit(range: NSRange(location: from, length: to - from), text: inserted), target)
        }

        let body = slice(first.start, last.end)
        switch self {
        case .toggleLineComment:
            guard let rules = SimpleEnterRules.shared,
                  let marker = lineCommentMarker(source, first: first.start, last: last.start, through: last.end, path: path, rules: rules) else { return nil }
            var positions: [(at: Int, marked: Bool)] = []
            var line = first, rows = 0
            while true {
                rows += 1
                guard rows <= 10_000 else { return nil }
                let content = slice(line.start, line.end)
                let prefix = content.prefix { $0 == " " || $0 == "\t" }.utf16.count
                if prefix < content.utf16.count || first.start == last.start {
                    let at = line.start + prefix
                    positions.append((at, slice(at, line.end).hasPrefix(marker)))
                }
                if line.start == last.start { break }
                guard let next = line.next else { return nil }
                line = row(at: next)
            }
            guard !positions.isEmpty else { return nil }
            let remove = positions.allSatisfy(\.marked)
            let replacement = NSMutableString(string: body)
            var mappedStart = start, mappedEnd = end
            for position in positions.reversed() {
                let at = position.at
                let after = at + marker.utf16.count
                let length = remove ? marker.utf16.count + (after < count && source.character(at: after) == 32 ? 1 : 0) : 0
                let inserted = remove ? "" : marker + " "
                replacement.replaceCharacters(in: NSRange(location: at - first.start, length: length), with: inserted)
                func map(_ point: Int) -> Int {
                    point <= at ? point : max(at, point - length) + inserted.utf16.count
                }
                mappedStart = map(mappedStart)
                mappedEnd = map(mappedEnd)
            }
            return edit(first.start, last.end, replacement as String,
                        NSRange(location: mappedStart, length: mappedEnd - mappedStart))
        case .deleteLines:
            let at = next == nil ? (previous?.end ?? first.start) : first.start
            return edit(at, next?.start ?? last.end, "", NSRange(location: at, length: 0))
        case .duplicateLines:
            let separator = next.map { slice(last.end, $0.start) }
                ?? previous.map { slice($0.end, first.start) } ?? "\n"
            let inserted = separator + body
            return edit(last.end, last.end, inserted,
                        moved(inserted.utf16.count, ending: next == nil ? 0 : separator.utf16.count))
        case .moveLinesUp:
            guard let previous else { return nil }
            let separator = slice(previous.end, first.start)
            return edit(previous.start, last.end, body + separator + slice(previous.start, previous.end),
                        moved(previous.start - first.start, ending: separator.utf16.count))
        case .moveLinesDown:
            guard let next else { return nil }
            let prefix = slice(next.start, next.end) + slice(last.end, next.start)
            return edit(first.start, next.end, prefix + body,
                        moved(prefix.utf16.count, ending: (next.next ?? next.end) - next.end))
        }
    }
}

extension Workspace {
    private var commentCommandBuffer: DocumentBuffer? {
        guard SimpleEnterRules.shared != nil, let buffer = selectionCommandBuffer, !buffer.readOnly, !buffer.saving else { return nil }
        return buffer
    }

    fileprivate var selectionCommandBuffer: DocumentBuffer? {
        currentBuffer ?? agentSession(activeTab)?.draft
    }

    func commands(ui:[String:()->Void]=[:])->[WorkspaceCommand] {
        var handlers:[String:()->Void]=[
            "file.open":{self.chooseFileCommand("Open File")},"file.new":{self.newTab()},
            "file.save":{Task {await self.save()}},"file.saveAs":{self.chooseFileCommand("Save As")},"file.saveAll":{Task {await self.saveAll()}},"file.refresh":{Task {await self.refresh()}},"file.close":{if let tab=self.activeTab {self.close(tab)}},
            "shell.search":{self.openEverywhere(scope: "all")},"edit.find":{self.currentBuffer?.showFind=true},"workspace.find":{self.showWorkspaceSearch=true},
            "agent.proposals":{Task{await self.agentProposals.open(self)}},
            "source.templates":{Task{await self.sourceTemplates.open(self)}},
            "source.history":{Task{await self.sourceHistory.open(self)}},
            "symbol.rename":{self.changes.open("rename",workspace:self)},"symbol.fixAll":{self.changes.open("fixAll",workspace:self)},"symbol.sourceActions":{self.changes.open("sourceActions",workspace:self)},"symbol.organizeImports":{self.changes.open("organizeImports",workspace:self)},"symbol.actions":{self.changes.open("actions",workspace:self)},"document.format":{self.changes.open("format",workspace:self)},"document.cleanup":{self.changes.open("cleanup",workspace:self)},
            "workspace.moveEntry":{self.changes.open("entryMove",workspace:self)},
            "workspace.undo":{self.changes.open("undo",workspace:self)},"workspace.redo":{self.changes.open("redo",workspace:self)},
            "document.attribution":{if let path=self.currentBuffer?.file.path{self.gitAttribution.close();self.gitAttribution=GitAttributionModel(path:path);self.showReview=false;self.showHistory=false;self.showAttribution=true}},"workspace.commit":{self.showAttribution=false;self.showHistory=false;self.showReview=true},"workspace.review":{self.showAttribution=false;self.showHistory=false;self.showReview=true},"workspace.history":{self.showAttribution=false;self.gitHistory.close();self.gitHistory=GitHistoryModel(request:.log(nil));self.showReview=false;self.showHistory=true},"document.history":{self.showAttribution=false;self.gitHistory.close();self.gitHistory=GitHistoryModel(request:.log(self.currentBuffer?.file.path));self.showReview=false;self.showHistory=true},"workspace.coverage":{self.showCoverage=true},"workspace.recovery":{self.showRecovery=true},"workspace.construction":{self.showConstruction=true},"workspace.tests":{self.showTests=true},"workspace.problems":{self.showProblems=true},"workspace.analysis":{self.showAnalysis=true},"problem.next":{Task {await self.navigateProblem(1)}},"problem.previous":{Task {await self.navigateProblem(-1)}},
            "navigation.back":{Task {await self.navigateHistory(-1)}},"navigation.forward":{Task {await self.navigateHistory(1)}},
            "editor.tools": {
                Task { await self.currentBuffer?.language?.inspect() }
                #if os(iOS)
                Task { await self.currentBuffer?.language?.complete() }
                #endif
            },
            "editor.undo":{_ = self.currentBuffer?.undoSource?()},"editor.redo":{_ = self.currentBuffer?.redoSource?()},
            "editor.snippetNext":{_ = self.currentBuffer?.snippets.move(1)},"editor.snippetPrevious":{_ = self.currentBuffer?.snippets.move(-1)},"editor.snippetFinish":{_ = self.currentBuffer?.snippets.finish()},"editor.snippetChoices":{self.currentBuffer?.showSnippetTools=true},
            "editor.rectangle":{self.currentBuffer?.selectRectangle()},"editor.cursorBelow":{self.currentBuffer?.addCursor(1)},"editor.cursorAbove":{self.currentBuffer?.addCursor(-1)},
            "view.files":{self.showUtility(.files)},"view.toggleFiles":{self.toggleFilesPane()},"view.agent":{self.showUtility(.agent)},"view.agentHistory":{self.showUtility(.agentHistory)},"view.performance":{self.openPerformanceProfiles()},"view.terminal":{Task {await self.openTerminal()}},"view.splitRight":{self.split("horizontal")},"view.splitBelow":{self.split("vertical")},"view.move":{self.moveToNext()}
        ]
        for command in LineCommand.allCases where command != .toggleLineComment {
            handlers["editor." + command.rawValue] = {
                if let buffer = self.currentBuffer { command.apply(to: buffer) }
            }
        }
        handlers["editor.toggleLineComment"] = {
            if let buffer = self.commentCommandBuffer { LineCommand.toggleLineComment.apply(to: buffer) }
        }
        handlers["editor.expandSelection"] = { if let buffer = self.selectionCommandBuffer { buffer.selectionExpansion.move(true, in: self, buffer: buffer) } }
        handlers["editor.shrinkSelection"] = { if let buffer = self.selectionCommandBuffer { buffer.selectionExpansion.move(false, in: self, buffer: buffer) } }
        for query in SemanticQuery.allCases {handlers["semantic."+query.rawValue]={Task {await self.currentBuffer?.language?.navigate(query)}}}
        if engine != nil && sourceWorkspaceID != nil && !windowConnectionLost {
            handlers["file.newProject"] = { self.showProviderProject = true }
        }
        var descriptors = SimpleCommandCatalog.descriptors
        handlers["editor.complete"] = { _ = self.currentBuffer?.showCaretCompletions?() }
        handlers["editor.signature"] = { _ = self.currentBuffer?.showCaretSignature?() }
        handlers["editor.documentation"] = { _ = self.currentBuffer?.showCaretDocumentation?() }
        #if os(macOS)
        descriptors.insert(contentsOf: macEditorCommandDescriptors, at: descriptors.firstIndex(where: { $0.id == "editor.tools" }) ?? descriptors.endIndex)
        handlers["editor.insertElement"] = { self.currentBuffer?.openElementForm() }
        handlers["shell.fileSearch"] = { self.openEverywhere(scope: "file") }
        handlers["shell.actionSearch"] = { self.openEverywhere(scope: "action") }
        handlers["debug.breakpoint"] = {
            guard let debug = self.debugger, let buffer = self.currentBuffer,
                  let line = languagePosition(buffer.text, buffer.selection.location)["line"],
                  inlineDebugPath(buffer.text, path: buffer.file.path, line: line) != nil else { return }
            debug.toggle(buffer, line: line)
        }
        for step in ["continue", "over", "in", "out"] {
            handlers["debug." + step] = { self.debugger?.step(step) }
        }
        #else
        descriptors.insert(contentsOf: [appleCompletionCommand, appleSignatureCommand, appleDocumentationCommand],
                           at: descriptors.firstIndex(where: { $0.id == "editor.tools" }) ?? descriptors.endIndex)
        #endif
        handlers.merge(ui){_,new in new}
        let commands = workspaceCommands({CommandContext(editor:self.currentBuffer != nil,writable:self.currentBuffer?.readOnly==false,dirty:self.currentBuffer?.dirty ?? false,saving:self.currentBuffer?.saving ?? false,back:self.navigationTrail.canBack,forward:self.navigationTrail.canForward,tab:self.active != nil,groups:self.layout.groups().count,snippet:self.currentBuffer?.snippets.isActive==true,snippetChoices:self.currentBuffer?.snippets.choices.isEmpty==false,sourceUndo:self.currentBuffer?.canUndoSource?()==true,sourceRedo:self.currentBuffer?.canRedoSource?()==true,separateFiles:self.separateFilesPane != nil,selectionEditor:self.selectionCommandBuffer != nil,commentEditor:self.commentCommandBuffer != nil)},handlers:handlers,descriptors:descriptors)
        #if os(macOS)
        return commands.map { command in
            guard command.reason == nil, let reason = macCommandReason(command.id) else { return command }
            var unavailable = command
            unavailable.reason = reason
            return unavailable
        }
        #else
        return commands
        #endif
    }

    #if os(macOS)
    private func macCommandReason(_ id: String) -> String? {
        switch id {
        case "debug.breakpoint":
            return debugger == nil ? "Connect to a workspace to set breakpoints." : nil
        case "debug.continue":
            return debugger?.canResume == true ? nil : "Wait for a confirmed paused debugger session."
        case "debug.over", "debug.in", "debug.out":
            return debugger?.canInspectFrame == true ? nil : "Select a frame at the current debugger stop."
        case "editor.insertElement":
            return currentBuffer?.canAuthorElements == true ? nil : "Choose a document that allows elements."
        default:
            return nil
        }
    }
    #endif

    func openEverywhere(scope: String) {
        everywhereKind = scope
        showEverywhere = true
    }

    func openEverywhere(_ target:SearchTarget,commands:[WorkspaceCommand]) async {
        if let id=target.commandID {
            guard let command=commands.first(where:{$0.id==id}),command.reason==nil else {status=target.reason ?? "Command unavailable. Refresh Search Everywhere.";return}
            showEverywhere=false;command.run();return
        }
        guard let path=target.path else {return}
        if let location=target.location,let source=target.source {
            guard analysis.current(path,source:source) != nil,buffers[path]?.text==source else {status="Symbol source changed. Read the workspace again.";return}
            await openSemanticLocation(location,allowDirty:true,expectedSource:source);showEverywhere=false;return
        }
        func find(_ files:[FileNode])->FileNode? {for file in files {if file.path==path {return file};if let value=find(file.children ?? []) {return value}};return nil}
        guard let file=buffers[path]?.file ?? find(rootFiles),!file.dir else {status="File no longer listed. Refresh the workspace.";return}
        await open(file);showEverywhere=false
    }
}
</ui:copy>

<ui:file path="apps/apple-simple/Sources/WorkspaceCommandAdapters.swift"><ui:paste select="#simple-workspace-command-adapters-apple"/></ui:file>
</ui:doc>
