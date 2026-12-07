<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Recheck commands after context changes

For maintainers changing workspace services independently of the editor renderer.

A search result may outlive the workspace state that enabled it. Resolve Save once, change the state and invoke that retained command: it must refuse while saving, read-only or without an editor, then use current eligibility when valid again. Unknown requirements and missing adapters must not become enabled. Native witnesses load the same bundled descriptors as production, catching packaging failures without opening an editor.

<ui:copy id="simple-workspace-commands-apple-tests">
import XCTest
@testable import HickorySimple
@MainActor final class WorkspaceCommandsTests: XCTestCase {
    func testBundledCommandsRecheckContext() throws {
        XCTAssertFalse(SimpleCommandCatalog.descriptors.isEmpty,"Rebuild the bundled command descriptors.")
        var context=CommandContext(editor:true,writable:true,dirty:true,saving:false,back:false,forward:false,tab:true,groups:1),called=0
        let commands=workspaceCommands({context},handlers:["file.save":{called += 1}])
        let save=try XCTUnwrap(commands.first {$0.id=="file.save"});XCTAssertNil(save.reason)
        context.saving=true;save.run();context.saving=false;context.writable=false;save.run();context.writable=true;context.editor=false;save.run();XCTAssertEqual(called,0)
        context.editor=true;save.run();XCTAssertEqual(called,1);XCTAssertNotNil(commands.first {$0.id=="file.open"}?.reason)
        XCTAssertNotNil(commandReason("unknown",context));XCTAssertNotNil(commandReason("back",context));XCTAssertNotNil(commandReason("multi",context))
    }
}
@MainActor final class TemplateCommandTests:XCTestCase {
    func testMenusRecheckCurrentFieldsChoicesAndWriteAvailability()throws {
        var context=CommandContext(editor:true,writable:true,dirty:true,saving:false,back:false,forward:false,tab:true,groups:1),called=0
        XCTAssertNotNil(commandReason("template",context));context.snippet=true;XCTAssertNil(commandReason("template",context));XCTAssertNotNil(commandReason("templateChoice",context));context.snippetChoices=true;XCTAssertNil(commandReason("templateChoice",context));context.saving=true;XCTAssertNotNil(commandReason("templateChoice",context));XCTAssertNil(commandReason("template",context));context.saving=false
        let command=try XCTUnwrap(workspaceCommands({context},handlers:["editor.snippetNext":{called+=1}]).first{$0.id=="editor.snippetNext"});XCTAssertNil(command.reason);context.snippet=false;command.run();XCTAssertEqual(called,0)
    }
}
</ui:copy>

## Check the shortcuts alongside the command catalog

The AppKit line-command witness dispatches the shared menu commands while
a text view is mounted. It checks mixed endings, selection, undo and redo,
and refusal during a save or an active composition. The Rust-backed
Mac witness runs its own exact draft and selection through the same
command, including during marked text and through Undo and Redo.

A label is not enough to establish a usable preset. Verify every binding
names a bundled or Mac command, every preset has unambiguous dispatch, and
clearing or replacing a shortcut stays in the chosen preset. Sequence cases
exercise mismatched keys, expiration, cancellation and an intervening key
between Shift taps.

<ui:copy id="mac-keymap-tests">

#if os(macOS)
import AppKit

@MainActor final class MacLineCommandTests: XCTestCase {
    func testSelectionCommandsUseDraftSyntaxAndRetraceTheMountedSelection() async throws {
        try await verifyMountedSelectionCommands(composer: false)
    }

    func testAgentComposerSelectionCommandsUseDraftSyntax() async throws {
        try await verifyMountedSelectionCommands(composer: true)
    }

    func testAppleNativeDelimiterPairsRetainScopeSelectionAndHistory() throws {
        _ = NSApplication.shared
        let source = "Notes 🧪\r\n\r\n```python\r\n  call\r\n  # note\r\n```\r\n"
        let workspace = Workspace()
        workspace.openConversation()
        let conversation = try XCTUnwrap(workspace.agentSession(workspace.activeTab))
        conversation.prompt = source
        let buffer = conversation.draft
        let editor = MacEditor(buffer)
        let text = editor.text
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll
        window.makeFirstResponder(text)
        defer { window.orderOut(nil); window.contentView = nil }
        let history = try XCTUnwrap(text.undoManager)
        history.groupsByEvent = false
        let word = (source as NSString).range(of: "call")
        let afterCall = NSRange(location: NSMaxRange(word), length: 0)
        func type(_ value: String) {
            history.beginUndoGrouping()
            text.insertText(value, replacementRange: NSRange(location: NSNotFound, length: 0))
            history.endUndoGrouping()
        }

        text.setSelectedRange(afterCall)
        type("(")
        let paired = source.replacingOccurrences(of: "call", with: "call()")
        let inside = NSRange(location: afterCall.location + 1, length: 0)
        XCTAssertTrue(exactUTF8(text.string, paired))
        XCTAssertEqual(text.selectedRange(), inside)
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(exactUTF8(text.string, source))
        XCTAssertEqual(text.selectedRange(), afterCall)
        XCTAssertTrue(buffer.redoSource?() == true)
        XCTAssertTrue(exactUTF8(text.string, paired))
        XCTAssertEqual(text.selectedRange(), inside)
        XCTAssertTrue(buffer.undoSource?() == true)

        type("(")
        text.deleteBackward(nil)
        XCTAssertTrue(exactUTF8(text.string, source))
        XCTAssertEqual(text.selectedRange(), afterCall)
        type("(")
        type("y")
        history.beginUndoGrouping()
        text.deleteBackward(nil)
        history.endUndoGrouping()
        XCTAssertTrue(exactUTF8(text.string, paired))
        XCTAssertEqual(text.selectedRange(), inside)
        type("x")
        type(")")
        XCTAssertTrue(exactUTF8(text.string, source.replacingOccurrences(of: "call", with: "call(x)")))
        XCTAssertEqual(text.selectedRange(), NSRange(location: afterCall.location + 3, length: 0))

        text.setSelectedRange(word)
        type("[")
        XCTAssertTrue(text.string.contains("[call](x)"))
        XCTAssertEqual(text.selectedRange(), NSRange(location: word.location + 1, length: word.length))
        let comment = (text.string as NSString).range(of: "# note")
        text.setSelectedRange(NSRange(location: NSMaxRange(comment), length: 0))
        type("\"")
        XCTAssertTrue(text.string.contains("# note\"\r\n"))
        let heading = (text.string as NSString).range(of: "Notes 🧪")
        text.setSelectedRange(NSRange(location: NSMaxRange(heading), length: 0))
        type("(")
        XCTAssertTrue(text.string.contains("Notes 🧪(\r\n"))

        let call = (text.string as NSString).range(of: "(x)")
        text.setSelectedRange(NSRange(location: NSMaxRange(call), length: 0))
        let paste = NSPasteboard.withUniqueName()
        paste.setString("(", forType: .string)
        history.beginUndoGrouping()
        XCTAssertTrue(text.readSelection(from: paste, type: .string))
        history.endUndoGrouping()
        XCTAssertTrue(text.string.contains("[call](x)(\r\n"))

        let beforeQuotes = text.string as NSString
        let quotedAt = NSMaxRange(beforeQuotes.range(of: "[call](x)("))
        text.setSelectedRange(NSRange(location: quotedAt, length: 0))
        let quoteKeys = ["\"", "\\", "\"", "\""]
        let expectedQuotes = beforeQuotes.replacingCharacters(
            in: NSRange(location: quotedAt, length: 0), with: quoteKeys.joined())
        let initialQuotes = beforeQuotes.replacingCharacters(in: NSRange(location: quotedAt, length: 0), with: "\"\"")
        type(quoteKeys[0])
        XCTAssertEqual(text.string, initialQuotes)
        for key in quoteKeys.dropFirst() { type(key) }
        XCTAssertEqual(text.string, expectedQuotes)
        XCTAssertEqual(text.selectedRange(), NSRange(location: quotedAt + 4, length: 0))
    }

    func testAgentComposerLineCommentsUseFencedLanguageAndUndo() throws {
        _ = NSApplication.shared
        let source = "Notes 🧪\r\n```python\r\n  first()\r\n\r\n  second()\r\n```\r\n"
        let commented = "Notes 🧪\r\n```python\r\n  # first()\r\n\r\n  # second()\r\n```\r\n"
        let workspace = Workspace()
        workspace.openConversation()
        let conversation = try XCTUnwrap(workspace.agentSession(workspace.activeTab))
        conversation.prompt = source
        let buffer = conversation.draft
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll
        window.makeFirstResponder(editor.text)
        defer { window.orderOut(nil); window.contentView = nil }
        try XCTUnwrap(editor.text.undoManager).groupsByEvent = false
        let command = try XCTUnwrap(workspace.commands().first { $0.id == "editor.toggleLineComment" })
        XCTAssertNil(command.reason)
        XCTAssertNotNil(workspace.commands().first { $0.id == "file.save" }?.reason)
        let span = (source as NSString).range(of: "rst()\r\n\r\n  second()\r\n", options: .literal)
        editor.text.setSelectedRange(span)
        command.run()
        XCTAssertTrue(exactUTF8(editor.text.string, commented))
        XCTAssertEqual(editor.text.selectedRange(), NSRange(location: span.location + 2, length: span.length + 2))
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(exactUTF8(editor.text.string, source))
        XCTAssertEqual(editor.text.selectedRange(), span)
        XCTAssertTrue(buffer.redoSource?() == true)
        XCTAssertTrue(exactUTF8(editor.text.string, commented))
        command.run()
        XCTAssertTrue(exactUTF8(editor.text.string, source))

        let crossing = NSUnionRange(span, (source as NSString).range(of: "```python"))
        editor.text.setSelectedRange(crossing)
        command.run()
        XCTAssertTrue(exactUTF8(editor.text.string, source))
        XCTAssertEqual(editor.text.selectedRange(), crossing)
    }

    private func verifyMountedSelectionCommands(composer: Bool) async throws {
        _ = NSApplication.shared
        let source = "Notes 🧪\r\n\r\n  ```python\r\n  note = '🧪'; total = combine(alpha, beta)\r\n  ```\r\n"
        let text = source as NSString
        let alpha = text.range(of: "alpha")
        let arguments = text.range(of: "(alpha, beta)")
        let file = FileNode(name: "total.md", path: "total.md", dir: false)
        let workspace = Workspace()
        let buffer: DocumentBuffer
        if composer {
            workspace.openConversation()
            let conversation = try XCTUnwrap(workspace.agentSession(workspace.activeTab))
            conversation.prompt = source
            buffer = conversation.draft
            XCTAssertNil(workspace.currentBuffer)
            XCTAssertNotNil(workspace.commands().first { $0.id == "file.save" }?.reason)
        } else {
            buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
            workspace.buffers[file.path] = buffer
            workspace.showSource(file.path)
        }
        let dirty = buffer.dirty
        let configuration = URLSessionConfiguration.ephemeral
        configuration.protocolClasses = [ResponseProtocol.self]
        let session = URLSession(configuration: configuration)
        workspace.engine = try Engine(address: "http://localhost:11223", session: session)
        ResponseProtocol.resetRequests()
        ResponseProtocol.status = 200
        ResponseProtocol.response = Data("{\"range\":{\"from\":\(arguments.location),\"to\":\(NSMaxRange(arguments))}}".utf8)
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll
        window.makeFirstResponder(editor.text)
        defer { window.orderOut(nil); window.contentView = nil; session.invalidateAndCancel() }
        editor.text.setSelectedRange(alpha)
        buffer.tableSourceVisible = false

        let expand = try XCTUnwrap(workspace.commands().first { $0.id == "editor.expandSelection" })
        let shrink = try XCTUnwrap(workspace.commands().first { $0.id == "editor.shrinkSelection" })
        XCTAssertNil(expand.reason)
        expand.run()
        for _ in 0..<100 where editor.text.selectedRange() != arguments {
            try await Task.sleep(for: .milliseconds(10))
        }
        XCTAssertEqual(editor.text.selectedRange(), arguments)
        XCTAssertFalse(buffer.tableSourceVisible)
        let route = "/api/structure/selection"
        let request = try XCTUnwrap(ResponseProtocol.requestBodies(route).last)
        XCTAssertEqual(request["source"] as? String, source)
        XCTAssertEqual(request["path"] as? String, buffer.file.path)
        XCTAssertEqual(request["from"] as? Int, alpha.location)
        shrink.run()
        XCTAssertEqual(editor.text.selectedRange(), alpha)
        XCTAssertEqual(ResponseProtocol.requestCount(route), 1)

        let beta = text.range(of: "beta")
        XCTAssertTrue(buffer.selectMultiple([alpha, beta], source: source, revealStructure: false))
        let node = "{\"from\":\(arguments.location),\"to\":\(NSMaxRange(arguments))}"
        ResponseProtocol.response = Data("{\"ranges\":[\(node),\(node)]}".utf8)
        expand.run()
        for _ in 0..<100 where editor.text.selectedRange() != arguments {
            try await Task.sleep(for: .milliseconds(10))
        }
        XCTAssertEqual(editor.text.selectedRange(), arguments)
        XCTAssertTrue(buffer.multiRanges.isEmpty)
        XCTAssertEqual(ResponseProtocol.requestBodies(route).last?["ranges"] as? [[String: Int]], [
            ["from": alpha.location, "to": NSMaxRange(alpha)], ["from": beta.location, "to": NSMaxRange(beta)],
        ])
        shrink.run()
        XCTAssertEqual(buffer.multiRanges, [alpha, beta])
        XCTAssertEqual(editor.text.selectedRange(), alpha)
        XCTAssertFalse(buffer.tableSourceVisible)

        workspace.engine = nil
        let word = NSRange(location: alpha.location + 2, length: 0)
        editor.text.setSelectedRange(word)
        expand.run()
        XCTAssertEqual(editor.text.selectedRange(), alpha)
        editor.text.setSelectedRange(NSRange(location: alpha.location + 3, length: 0))
        shrink.run()
        XCTAssertEqual(editor.text.selectedRange(), NSRange(location: alpha.location + 3, length: 0))
        XCTAssertTrue(exactUTF8(editor.text.string, source))
        XCTAssertEqual(buffer.dirty, dirty)
    }

    func testCommandsEditMountedSourceAndRetainNativeUndo() throws {
        _ = NSApplication.shared
        let source = "def total():\r\n    value = combine(alpha, beta)\n    return value\r\n# tail 🧪"
        let moved = "def total():\r\n    return value\n    value = combine(alpha, beta)\r\n# tail 🧪"
        let file = FileNode(name: "total.py", path: "total.py", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let workspace = Workspace()
        workspace.buffers[file.path] = buffer
        workspace.showSource(file.path)
        XCTAssertTrue(workspace.currentBuffer === buffer)
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll
        window.makeFirstResponder(editor.text)
        defer { window.orderOut(nil); window.contentView = nil }
        let undo = try XCTUnwrap(editor.text.undoManager)
        undo.groupsByEvent = false

        func command(_ name: String) throws -> WorkspaceCommand {
            let action = try XCTUnwrap(workspace.commands().first { $0.id == "editor." + name })
            XCTAssertNil(action.reason)
            return action
        }
        let position = (source as NSString).range(of: "alpha")
        editor.text.setSelectedRange(position)
        try command("moveLinesDown").run()
        XCTAssertTrue(exactUTF8(editor.text.string, moved))
        XCTAssertEqual(editor.text.selectedRange(), (moved as NSString).range(of: "alpha"))
        try command("undo").run()
        XCTAssertTrue(exactUTF8(editor.text.string, source))
        try command("redo").run()
        XCTAssertTrue(exactUTF8(editor.text.string, moved))

        editor.text.setSelectedRange((moved as NSString).range(of: "# tail 🧪"))
        try command("duplicateLines").run()
        XCTAssertTrue(exactUTF8(editor.text.string, moved + "\r\n# tail 🧪"))
        try command("deleteLines").run()
        XCTAssertTrue(exactUTF8(editor.text.string, moved))
        editor.text.setSelectedRange((moved as NSString).range(of: "alpha"))
        try command("moveLinesUp").run()
        XCTAssertTrue(exactUTF8(editor.text.string, source))
        XCTAssertEqual(editor.text.selectedRange(), position)
        XCTAssertTrue(window.contentView === editor.scroll)
        XCTAssertTrue(exactUTF8(buffer.base, source))

        let retained = try command("deleteLines")
        buffer.saving = true
        retained.run()
        XCTAssertTrue(exactUTF8(buffer.text, source))
        buffer.saving = false
        editor.text.setSelectedRange(position)
        undo.beginUndoGrouping()
        defer { undo.endUndoGrouping() }
        editor.text.setMarkedText("候", selectedRange: NSRange(location: 1, length: 0), replacementRange: position)
        XCTAssertTrue(editor.text.hasMarkedText())
        let provisional = editor.text.string
        retained.run()
        XCTAssertTrue(exactUTF8(editor.text.string, provisional))
    }

    #if canImport(HickoryRustEditor)
    func testRustBackedDelimiterPairsStayLocalToRetainedSource() throws {
        guard RustWorkspaceEditor.isEnabled else { throw XCTSkip("Enable the Rust workspace editor.") }
        _ = NSApplication.shared
        let line = "result = call"
        let rest = "\r\n" + String(repeating: "# retained text 🧪\r\n", count: 500_000)
        let source = line + rest
        let path = "large.py"
        let file = FileNode(name: path, path: path, dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: path, content: source, hash: "base"))
        let host = try XCTUnwrap(RustWorkspaceEditor(buffer))
        let editor = host.surface.editor
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host.surface.scroll
        window.makeFirstResponder(editor)
        defer { window.orderOut(nil); window.contentView = nil }
        let history = try XCTUnwrap(editor.undoManager)
        history.groupsByEvent = false
        let end = line.utf16.count
        let caret = NSRange(location: end, length: 0)
        let inside = NSRange(location: end + 1, length: 0)
        func type(_ text: String) {
            history.beginUndoGrouping()
            editor.insertText(text)
            history.endUndoGrouping()
        }
        XCTAssertTrue(editor.setSelection(caret))
        type("(")
        XCTAssertEqual(editor.document.snapshot().string(in: end..<(end + 2)), "()")
        XCTAssertEqual(editor.sourceSelection, inside)
        XCTAssertTrue(buffer.sourceRevision.isRetained)
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(editor.document.snapshot().matchesText(source))
        XCTAssertEqual(editor.sourceSelection, caret)
        XCTAssertTrue(buffer.redoSource?() == true)
        XCTAssertEqual(editor.sourceSelection, inside)
        XCTAssertTrue(buffer.undoSource?() == true)
        type("(")
        history.beginUndoGrouping()
        editor.deleteBackward(nil)
        history.endUndoGrouping()
        XCTAssertTrue(editor.document.snapshot().matchesText(source))
        type("(")
        type("x")

        // A separately committed suffix edit never needs to flatten the
        // retained source or invalidate the still-authored closer.
        let snapshot = editor.document.snapshot(), tail = snapshot.length
        XCTAssertTrue(editor.replaceBatch([.init(range: tail..<tail, text: "# appended\r\n")],
                                          in: snapshot, selection: editor.sourceSelection))
        type(")")
        XCTAssertEqual(editor.sourceSelection, NSRange(location: end + 3, length: 0))
        XCTAssertTrue(editor.document.snapshot().matchesText(line + "(x)" + rest + "# appended\r\n"))

        editor.setMarkedText("(", selectedRange: NSRange(location: 1, length: 0),
                             replacementRange: editor.sourceSelection)
        XCTAssertTrue(editor.isComposingText)
        history.beginUndoGrouping()
        editor.unmarkText()
        history.endUndoGrouping()
        XCTAssertEqual(editor.document.snapshot().string(in: end..<(end + 4)), "(x)(")
    }

    func testRustBackedLineCommentsInNestedFilesKeepSourceAndSelection() throws {
        guard RustWorkspaceEditor.isEnabled else { throw XCTSkip("Enable the Rust workspace editor.") }
        _ = NSApplication.shared
        let source = "<h:file path=\"outer.py\">\r\n<h:file path=\"nested.cpp\">\r\n  call();\r\n</h:file>\r\n<h:file path=\"style.css\">\r\n  #probe { color: purple; }\r\n</h:file>\r\n  print('🧪')\r\n</h:file>\r\n"
        let path = "nested.md"
        let file = FileNode(name: path, path: path, dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: path, content: source, hash: "base"))
        let workspace = Workspace()
        workspace.buffers[path] = buffer
        workspace.showSource(path)
        let host = try XCTUnwrap(RustWorkspaceEditor(buffer))
        let editor = host.surface.editor
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host.surface.scroll
        defer { window.contentView = nil }
        try XCTUnwrap(editor.undoManager).groupsByEvent = false
        let command = try XCTUnwrap(workspace.commands().first { $0.id == "editor.toggleLineComment" })
        let css = (source as NSString).range(of: "color")
        XCTAssertTrue(editor.setSelection(css))
        command.run()
        XCTAssertTrue(editor.document.snapshot().matchesText(source))
        XCTAssertEqual(editor.sourceSelection, css)
        for (fragment, marker) in [("call();", "// "), ("print('🧪')", "# ")] {
            let selected = (source as NSString).range(of: fragment)
            let caret = NSRange(location: selected.location + 2, length: 0)
            XCTAssertTrue(editor.setSelection(caret))
            command.run()
            let commented = source.replacingOccurrences(of: fragment, with: marker + fragment)
            XCTAssertTrue(editor.document.snapshot().matchesText(commented))
            XCTAssertEqual(editor.sourceSelection.location, caret.location + marker.utf16.count)
            XCTAssertTrue(buffer.undoSource?() == true)
            XCTAssertTrue(editor.document.snapshot().matchesText(source))
            XCTAssertEqual(editor.sourceSelection, caret)
        }
    }

    func testRustBackedLineCommandRetainsSelectionAndUndo() throws {
        guard RustWorkspaceEditor.isEnabled else { throw XCTSkip("Enable the Rust workspace editor.") }
        _ = NSApplication.shared
        let source = "first\r\nsecond 🧪\nlast"
        let moved = "first\r\nlast\nsecond 🧪"
        let file = FileNode(name: "lines.txt", path: "lines.txt", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let workspace = Workspace()
        workspace.buffers[file.path] = buffer
        workspace.showSource(file.path)
        let host = try XCTUnwrap(RustWorkspaceEditor(buffer))
        let editor = host.surface.editor
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host.surface.scroll
        defer { window.contentView = nil }
        try XCTUnwrap(editor.undoManager).groupsByEvent = false

        let selected = (source as NSString).range(of: "second 🧪")
        XCTAssertTrue(editor.setSelection(selected))
        let command = try XCTUnwrap(workspace.commands().first { $0.id == "editor.moveLinesDown" })
        editor.setMarkedText("候", selectedRange: NSRange(location: 1, length: 0), replacementRange: selected)
        command.run()
        XCTAssertTrue(editor.isComposingText)
        XCTAssertTrue(editor.document.snapshot().matchesText(source))
        editor.cancelOperation(nil)
        XCTAssertTrue(editor.setSelection(selected))
        command.run()
        XCTAssertTrue(editor.document.snapshot().matchesText(moved))
        XCTAssertEqual(editor.sourceSelection, (moved as NSString).range(of: "second 🧪"))
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(editor.document.snapshot().matchesText(source))
        XCTAssertEqual(editor.sourceSelection, selected)
        XCTAssertTrue(buffer.redoSource?() == true)
        XCTAssertTrue(editor.document.snapshot().matchesText(moved))
        XCTAssertTrue(exactUTF8(buffer.base, source))

        let word = (moved as NSString).range(of: "second")
        let caret = NSRange(location: word.location + 2, length: 0)
        XCTAssertTrue(editor.setSelection(caret))
        try XCTUnwrap(workspace.commands().first { $0.id == "editor.expandSelection" }).run()
        XCTAssertEqual(editor.sourceSelection, word)
        try XCTUnwrap(workspace.commands().first { $0.id == "editor.shrinkSelection" }).run()
        XCTAssertEqual(editor.sourceSelection, caret)
        XCTAssertTrue(editor.document.snapshot().matchesText(moved))

        let first = (moved as NSString).range(of: "first")
        let firstCaret = NSRange(location: first.location + 2, length: 0)
        XCTAssertTrue(buffer.selectMultiple([firstCaret, caret], source: moved, revealStructure: false))
        try XCTUnwrap(workspace.commands().first { $0.id == "editor.expandSelection" }).run()
        XCTAssertEqual(buffer.multiRanges, [first, word])
        XCTAssertEqual(editor.sourceSelection, first)
        try XCTUnwrap(workspace.commands().first { $0.id == "editor.shrinkSelection" }).run()
        XCTAssertEqual(buffer.multiRanges, [firstCaret, caret])
        XCTAssertEqual(editor.sourceSelection, firstCaret)
        XCTAssertTrue(editor.document.snapshot().matchesText(moved))
    }
    #endif
}

@MainActor final class MacShortcutTests: XCTestCase {
    func testEveryPresetResolvesToKnownCommandsWithoutConflicts() {
        let catalog = Set((SimpleCommandCatalog.descriptors + macEditorCommandDescriptors).map(\.id))
        for preset in MacKeymap.allCases {
            let bindings = preset.defaults
            XCTAssertTrue(Set(bindings.keys).isSubset(of: catalog), preset.title)
            for (id, binding) in bindings {
                XCTAssertNil(preset.conflict(for: binding, command: id, overrides: [:]), "\(preset.title): \(id)")
            }
            XCTAssertNotEqual(bindings["editor.complete"], .unbound)
        }
        XCTAssertEqual(MacKeymap.vscode.defaults["shell.fileSearch"], .key("p", .command))
        XCTAssertEqual(MacKeymap.jetbrains.defaults["symbol.actions"], .key("\r", .option))
        XCTAssertEqual(MacKeymap.xcode.defaults["editor.complete"], .key("\\", .control))
        XCTAssertEqual(MacKeymap.visualStudio.defaults["editor.complete"], .key("j", .control))
    }

    func testOverridesArePerPresetAndRejectNativeAndChordPrefixConflicts() throws {
        let replacements: MacKeymap.Overrides = [
            "vscode": ["editor.complete": .key(" ", [.control, .option]), "problem.next": .unbound],
        ]
        let decoded = MacKeymap.overrides(from: try JSONEncoder().encode(replacements))
        XCTAssertEqual(MacKeymap.vscode.bindings(decoded)["editor.complete"], .key(" ", [.control, .option]))
        XCTAssertEqual(MacKeymap.vscode.bindings(decoded)["problem.next"], MacKeyBinding.unbound)
        XCTAssertEqual(MacKeymap.jetbrains.bindings(decoded)["editor.complete"], .key(" ", .control))
        XCTAssertEqual(MacKeymap.visualStudio.conflict(for: .key("r", .control), command: "editor.complete", overrides: [:]), "symbol.rename")
        XCTAssertNotNil(MacKeymap.xcode.conflict(for: .key("c", .command), command: "editor.complete", overrides: [:]))
        XCTAssertTrue(MacKeymap.overrides(from: Data("invalid".utf8)).isEmpty)
    }

    func testTwoStepShortcutsRetireOnMismatchTimeoutOrCancellation() {
        var route = MacKeySequence()
        let map = MacKeymap.visualStudio.defaults
        let k = MacKeyStroke("k", .control), d = MacKeyStroke("d", .control), x = MacKeyStroke("x", .control)
        XCTAssertEqual(route.key(k, at: 0, bindings: map), .awaitingSecond)
        XCTAssertEqual(route.key(d, at: 0.3, bindings: map), .command("document.format"))
        XCTAssertEqual(route.key(k, at: 1, bindings: map), .awaitingSecond)
        XCTAssertEqual(route.key(x, at: 1.3, bindings: map), .command("source.templates"))
        XCTAssertEqual(route.key(k, at: 2, bindings: map), .awaitingSecond)
        XCTAssertEqual(route.key(d, at: 3.5, bindings: map), .propagate)
        XCTAssertEqual(route.key(k, at: 4, bindings: map), .awaitingSecond)
        XCTAssertTrue(route.cancel())
        XCTAssertEqual(route.key(d, at: 4.1, bindings: map), .propagate)
        XCTAssertEqual(route.key(k, at: 5, bindings: map), .awaitingSecond)
        XCTAssertEqual(route.key(MacKeyStroke("j", .control), at: 5.2, bindings: map), .propagate)
        XCTAssertEqual(route.key(d, at: 5.3, bindings: map), .propagate)
    }

    func testDoubleShiftNeedsTwoTapsWithoutAnInterveningKey() {
        var route = MacKeySequence()
        XCTAssertFalse(route.shift(at: 0))
        XCTAssertFalse(route.shift(at: 0.1))
        route.releaseShift()
        XCTAssertTrue(route.shift(at: 0.2))
        route.releaseShift()
        XCTAssertFalse(route.shift(at: 0.3))
        route.resetShift()
        route.releaseShift()
        XCTAssertFalse(route.shift(at: 0.4))
        route.releaseShift()
        XCTAssertFalse(route.shift(at: 1))
    }
}
#endif
</ui:copy>

<ui:file path="apps/apple-simple/Tests/WorkspaceCommandsTests.swift"><ui:paste select="#simple-workspace-commands-apple-tests"/><ui:paste select="#mac-keymap-tests"/></ui:file>
</ui:doc>
