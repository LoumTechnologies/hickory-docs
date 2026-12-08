<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Retire offered and pending completion intentions after source or cursor round trips

Equal bytes and a restored cursor do not establish that an old offer is still current. Production native offers retain their source revision and selection intent; pending acceptance captures them again before resolution. Browser offers and acceptance reuse the editor adapter’s opaque input token, which ordinary source/selection transactions advance and undo never restores. Capability arrivals without input retain the existing editor state and token.

These focused native witnesses try both an old offered completion and a resolver that returns after source edit/undo or selection A→B→A. They require no provider or editor commit on refusal, preserve the original text and cursor, and keep the injected-resolution test seam explicit. Existing AppKit/Compose history witnesses exercise the usable successful path separately. Physical pointer, keyboard, device and accessibility acceptance remains unverified.

<ui:copy id="completion-intent-apple-tests">
import XCTest
@testable import HickorySimple
@MainActor final class CompletionIntentTests:XCTestCase {
 private func fixture()throws->(DocumentBuffer,NativeLanguage){let buffer=DocumentBuffer(file:FileNode(name:"a.py",path:"a.py",dir:false),text:FileText(path:"a.py",content:"va\n",hash:"base"));let service=NativeLanguage(engine:try Engine(address:"http://fixture.invalid"),buffer:buffer);buffer.language=service;buffer.selection=NSRange(location:2,length:0);return(buffer,service)}
 private func offer(_ buffer:DocumentBuffer)->NativeCompletion{NativeCompletion(id:1,label:"value",detail:"",range:NSRange(location:0,length:2),insert:"value",source:buffer.text,selection:buffer.selection,original:["label":"value"],sourceIdentity:buffer.sourceEditIdentity,selectionIdentity:buffer.selectionIdentity)}
 private func resolved()->[String:Any]{["label":"value","textEdit":["range":["start":["line":0,"character":0],"end":["line":0,"character":2]],"newText":"value"]]}
 private func roundTrip(_ buffer:DocumentBuffer,source:Bool){if source{let original=buffer.text;buffer.text="xy\n";buffer.text=original}else{let original=buffer.selection;buffer.selection=NSRange(location:0,length:0);buffer.selection=original}}
 func testOfferedCompletionCannotReviveAfterSourceOrSelectionRoundTrip()async throws {
  for source in [true,false]{let(buffer,service)=try fixture();defer{service.close()};let item=offer(buffer);roundTrip(buffer,source:source);var calls=0,commits=0;buffer.applyCompletionDraft={_,_ in commits+=1;return true};let accepted=await service.accept(item,resolution:{_ in calls+=1;return self.resolved()});XCTAssertFalse(accepted);XCTAssertEqual(calls,0);XCTAssertEqual(commits,0);XCTAssertEqual(buffer.text,"va\n");XCTAssertEqual(buffer.selection,NSRange(location:2,length:0));XCTAssertTrue(service.completionNotice.contains("out of date"))}
 }
 func testPendingCompletionCannotReviveAfterSourceOrSelectionRoundTrip()async throws {
  for source in [true,false]{let(buffer,service)=try fixture();defer{service.close()};let item=offer(buffer);var commits=0;buffer.applyCompletionDraft={_,_ in commits+=1;return true};let accepted=await service.accept(item,resolution:{_ in self.roundTrip(buffer,source:source);return self.resolved()});XCTAssertFalse(accepted);XCTAssertEqual(commits,0);XCTAssertEqual(buffer.text,"va\n");XCTAssertEqual(buffer.selection,NSRange(location:2,length:0));XCTAssertTrue(service.completionNotice.contains("changed"))}
 }
}
</ui:copy>
The Mac caret witness mounts an AppKit editor and observes its actual selection
and viewport. A controlled provider records the difference between a typed
period and an explicit request, so the same member list can be exercised
without a locally installed language server. Separate geometry cases cover
the fallback above the caret and the height available in a short viewport.

The occurrence witnesses mount the normal editor in both macOS variants.
One opens generated Python via the engine and checks basedpyright's reports,
selection, viewport and read-only input. The other holds the outer binding's
wire reply while the caret moves to an inner binding. It checks the exact
ranges and advances through the native selection path. The Agent composer witness mounts the actual
pane against a private provider session and exercises Return, linked fields,
exact selection history, and the native focus path.

The inlay witness uses the installed Python provider in the mounted editor.
It verifies actual source-row geometry, the active labels, and their removal
and remapping across an unsaved edit. A small decoding check covers invalid
provider offsets and multipart labels independently of server behavior.
The same fixture checks a genuine diagnostic's exact range and its native
mark while the view keeps its source, caret and viewport.
The hover exercise uses the provider's variable type in both views. It
checks the pointer anchor without moving the caret and the explicit caret
command with the same source selection and focused editor.
The controlled occurrence fixture also holds the outer binding's hover
reply until a request at the inner binding can complete.

<ui:copy id="mac-caret-language-tests">

#if os(macOS)
import AppKit

@MainActor final class MacCaretCompletionTests: XCTestCase {
    func testMountedAgentDraftCompletion() async throws {
        let environment = ProcessInfo.processInfo.environment
        guard let origin = environment["HICKORY_MAC_DRAFT_ENGINE"],
              let source = environment["HICKORY_MAC_DRAFT_SOURCE"] else {
            throw XCTSkip("Run the source completion fixture with --mac-agent-draft-snippet.")
        }
        let engine = try Engine(address: origin)
        let session = AgentSession()
        session.prompt = source
        let host = NSHostingView(rootView: AgentPane(engine: engine, session: session))
        _ = NSApplication.shared
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 800, height: 650),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { window.orderOut(nil); window.contentView = nil }

        func findComposer(_ view: NSView) -> SimpleMacTextView? {
            if let text = view as? SimpleMacTextView, text.accessibilityLabel() == session.draft.file.path { return text }
            return view.subviews.lazy.compactMap(findComposer).first
        }
        func settle(_ condition: () -> Bool) async throws {
            for _ in 0..<250 {
                host.layoutSubtreeIfNeeded()
                if condition() { return }
                try await Task.sleep(for: .milliseconds(20))
            }
        }
        try await settle { findComposer(host) != nil && session.draft.language != nil }
        let input = try XCTUnwrap(findComposer(host))
        let service = try XCTUnwrap(session.draft.language)
        let scroll = try XCTUnwrap(input.enclosingScrollView)
        let popup = MacCaretLanguage(buffer: session.draft, input: input, scroll: scroll)
        XCTAssertTrue(window.makeFirstResponder(input))
        try await settle { service.status.hasPrefix("LSP") }
        guard service.status.hasPrefix("LSP") else { throw EngineError(message: service.status) }
        var submissions = 0
        input.submitMessage = { submissions += 1 }
        let range = (source as NSString).range(of: "inv")
        let selection = NSRange(location: NSMaxRange(range), length: 0)
        input.setSelectedRange(selection)
        input.scrollRangeToVisible(selection)
        XCTAssertEqual(session.draft.selection, selection)
        XCTAssertTrue(session.draft.showCaretCompletions?() == true)
        try await settle { popup.offers.first?.label == "invoke" }
        guard popup.offers.first?.label == "invoke" else {
            throw EngineError(message: service.caretCompletionMessage)
        }
        func press(_ value: String, code: UInt16) throws {
            let event = try XCTUnwrap(NSEvent.keyEvent(with: .keyDown, location: .zero,
                modifierFlags: [], timestamp: 0, windowNumber: window.windowNumber,
                context: nil, characters: value, charactersIgnoringModifiers: value, isARepeat: false, keyCode: code))
            if !popup.route(event) { input.keyDown(with: event) }
        }
        try press("\r", code: 36)
        let inserted = (source as NSString).replacingCharacters(in: range, with: "message = print(message)")
        try await settle { session.prompt == inserted }
        guard session.prompt == inserted else { throw EngineError(message: service.completionNotice) }
        XCTAssertEqual(input.selectedRange(), NSRange(location: range.location, length: 7))
        let field = input.selectedRange()
        input.insertText("book", replacementRange: field)
        XCTAssertEqual(session.prompt, (source as NSString).replacingCharacters(in: range, with: "book = print(book)"))
        input.undoManager?.undo()
        XCTAssertEqual(session.prompt, inserted)
        XCTAssertEqual(input.selectedRange(), field)
        input.undoManager?.undo()
        XCTAssertEqual(session.prompt, source)
        XCTAssertEqual(input.selectedRange(), selection)
        input.undoManager?.redo()
        XCTAssertEqual(session.prompt, inserted)
        try press("\t", code: 48)
        XCTAssertEqual(input.selectedRange(), NSRange(location: range.location + 24, length: 0))
        try press("\r", code: 36)
        XCTAssertEqual(submissions, 0)
        XCTAssertEqual(session.prompt, (source as NSString).replacingCharacters(in: range, with: "message = print(message)\n"))
        XCTAssertTrue(window.firstResponder === input)
        XCTAssertTrue(findComposer(host) === input)
        XCTAssertEqual(session.draft.base, "")
    }

    func testInlineHintLabelsValidateSourcePositionsAndKeepProviderOrderAtTheSameColumn() {
        func hint(_ line: Int, _ character: Int, _ label: Any) -> [String: Any] {
            ["position": ["line": line, "character": character], "label": label]
        }
        let reply = [hint(0, 3, "second="), hint(0, 1, "invalid"), hint(0, 2, [["value": ": "], ["value": "Book"]]),
                     hint(0, 3, "third="), hint(1, 0, "off-screen"), hint(0, 2, "one\ntwo")]
        XCTAssertEqual(nativeInlineHintLabels(reply, lines: ["🙂x", "other"], rows: 0...0), [0: ": Book  second=  third="])
    }

    func testMountedInlineHints() async throws {
        let environment = ProcessInfo.processInfo.environment
        guard let origin = environment["HICKORY_MAC_GENERATED_ENGINE"],
              let source = environment["HICKORY_MAC_INLINE_SOURCE"] else {
            throw XCTSkip("Run the inline reading fixture with --mac-inline-reading-only.")
        }
        let engine = try Engine(address: origin)
        let files = try await engine.files().tree
        let file = try XCTUnwrap(files.first { $0.path == "inline_reading.py" })
        let loaded = try await engine.file(file)
        XCTAssertEqual(loaded.content, source)
        let buffer = DocumentBuffer(file: file, text: loaded)
        let language = NativeLanguage(engine: engine, buffer: buffer)
        buffer.language = language
        _ = NSApplication.shared
        let suite = "HickoryInlineHintTest.\(UUID())"
        let defaults = try XCTUnwrap(UserDefaults(suiteName: suite))
        defaults.set(true, forKey: "editor.inlayHints")
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil).defaultAppStorage(defaults))
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 820, height: 430),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer {
            language.close(); window.orderOut(nil); window.contentView = nil
            defaults.removePersistentDomain(forName: suite)
        }
        func settle(_ check: () -> Bool) async throws {
            for _ in 0..<400 {
                host.layoutSubtreeIfNeeded()
                if check() { return }
                try await Task.sleep(for: .milliseconds(15))
            }
        }
        func stockInput(_ view: NSView) -> SimpleMacTextView? {
            if let text = view as? SimpleMacTextView, text.accessibilityLabel() == file.path { return text }
            return view.subviews.lazy.compactMap(stockInput).first
        }
        let input: NSView & NSTextInputClient
        if environment["HICKORY_RUST_EDITOR"] == "1" {
            #if canImport(HickoryRustEditor)
            try await settle { buffer.rustEditor?.surface.editor.window === window }
            input = try XCTUnwrap(buffer.rustEditor?.surface.editor)
            #else
            throw EngineError(message: "The Rust-backed source editor was not built.")
            #endif
        } else {
            try await settle { stockInput(host) != nil }
            input = try XCTUnwrap(stockInput(host))
        }
        let scroll = try XCTUnwrap(input.enclosingScrollView)
        XCTAssertTrue(window.makeFirstResponder(input))
        let caret = NSRange(location: 0, length: 0)
        XCTAssertTrue(buffer.selectSourceRange?(caret, source) == true)
        let viewport = scroll.contentView.bounds
        language.start()
        try await settle { language.visibleInlineHints[6]?.contains("amount=") == true }
        XCTAssertEqual(language.visibleInlineHints[5], ": Book")
        XCTAssertTrue(language.visibleInlineHints[6]?.contains("amount=") == true, "\(language.visibleInlineHints)")
        let sourceTail = try XCTUnwrap(buffer.visibleDebugLines.first(where: { $0.line == 6 })?.trailingX)
        XCTAssertGreaterThan(sourceTail, 100)
        XCTAssertLessThan(sourceTail, viewport.width - 160)
        XCTAssertEqual(input.selectedRange(), caret)
        XCTAssertEqual(scroll.contentView.bounds, viewport)
        XCTAssertTrue(window.firstResponder === input)

        let erroneous = (source as NSString).range(of: "\"wrong\"")
        XCTAssertNotEqual(erroneous.location, NSNotFound)
        let errorMark = NativeDiagnosticMark(range: erroneous, severity: 1)
        try await settle { language.diagnosticMarks.contains(errorMark) }
        XCTAssertTrue(language.diagnosticMarks.contains(errorMark), "\(language.diagnosticMarks)")
        if let storage = (input as? SimpleMacTextView)?.textStorage {
            XCTAssertNotNil(storage.attribute(.underlineStyle, at: erroneous.location, effectiveRange: nil))
            XCTAssertNil(storage.attribute(.underlineStyle, at: erroneous.location - 2, effectiveRange: nil))
        } else {
            let screen = input.firstRect(forCharacterRange: erroneous, actualRange: nil)
            let region = input.convert(window.convertFromScreen(screen), from: nil).integral
            let bitmap = try XCTUnwrap(input.bitmapImageRepForCachingDisplay(in: region))
            input.cacheDisplay(in: region, to: bitmap)
            let red = (0..<bitmap.pixelsHigh).contains { y in
                (0..<bitmap.pixelsWide).contains { x in
                    guard let pixel = bitmap.colorAt(x: x, y: y)?.usingColorSpace(.deviceRGB) else { return false }
                    return pixel.redComponent > pixel.greenComponent + 0.18 && pixel.redComponent > pixel.blueComponent + 0.18
                }
            }
            XCTAssertTrue(red, "The Rust editor should draw the error underline inside the reported source range.")
        }

        let popup: MacCaretLanguage
        if let stock = input as? SimpleMacTextView {
            popup = try XCTUnwrap((stock.delegate as? MacEditor)?.caretLanguage)
        } else {
            #if canImport(HickoryRustEditor)
            popup = try XCTUnwrap(buffer.rustEditor?.caretLanguage)
            #else
            throw EngineError(message: "The Rust-backed source editor was not built.")
            #endif
        }
        let book = (source as NSString).range(of: "book =").location
        XCTAssertNotEqual(book, NSNotFound)
        let bookGlyph = input.firstRect(forCharacterRange: NSRange(location: book, length: 1), actualRange: nil)
        let pointer = window.convertPoint(fromScreen: CGPoint(x: bookGlyph.midX, y: bookGlyph.midY))
        let move = try XCTUnwrap(NSEvent.mouseEvent(with: .mouseMoved, location: pointer, modifierFlags: [],
                                                   timestamp: 0, windowNumber: window.windowNumber,
                                                   context: nil, eventNumber: 0, clickCount: 0, pressure: 0))
        popup.mouseMoved(with: move)
        try await settle { popup.symbolText?.contains("book: Book") == true }
        XCTAssertTrue(popup.symbolText?.contains("book: Book") == true, popup.symbolText ?? "No pointer documentation")
        XCTAssertTrue(scroll.subviews.contains { $0 is NSHostingView<AnyView> && !$0.isHidden })
        XCTAssertEqual(input.selectedRange(), caret)
        XCTAssertTrue(window.firstResponder === input)
        XCTAssertEqual(scroll.contentView.bounds, viewport)
        popup.mouseExited(with: move)
        XCTAssertNil(popup.symbolText)

        let bookCaret = NSRange(location: book, length: 0)
        XCTAssertTrue(buffer.selectSourceRange?(bookCaret, source) == true)
        XCTAssertTrue(window.makeFirstResponder(nil))
        let previousResponder = window.firstResponder
        XCTAssertTrue(buffer.showCaretDocumentation?() == true)
        try await settle { popup.symbolText?.contains("book: Book") == true }
        XCTAssertTrue(popup.symbolText?.contains("book: Book") == true, popup.symbolText ?? "No caret documentation")
        XCTAssertEqual(input.selectedRange(), bookCaret)
        XCTAssertTrue(window.firstResponder === previousResponder)
        XCTAssertEqual(scroll.contentView.bounds, viewport)
        XCTAssertTrue(window.makeFirstResponder(input))
        XCTAssertTrue(buffer.selectSourceRange?(caret, source) == true)
        XCTAssertNil(popup.symbolText)

        input.insertText("# draft\n", replacementRange: caret)
        XCTAssertTrue(language.visibleInlineHints.isEmpty)
        XCTAssertTrue(language.diagnosticMarks.isEmpty)
        try await settle { language.visibleInlineHints[7]?.contains("amount=") == true }
        XCTAssertEqual(language.visibleInlineHints[6], ": Book")
        XCTAssertTrue(language.visibleInlineHints[7]?.contains("amount=") == true)
        XCTAssertEqual(input.selectedRange(), NSRange(location: 8, length: 0))
        XCTAssertEqual(buffer.text, "# draft\n" + source)
        XCTAssertEqual(scroll.contentView.bounds, viewport)
        XCTAssertTrue(window.firstResponder === input)
        let shifted = NSRange(location: erroneous.location + 8, length: erroneous.length)
        try await settle { language.diagnosticMarks.contains(NativeDiagnosticMark(range: shifted, severity: 1)) }
        XCTAssertTrue(language.diagnosticMarks.contains(NativeDiagnosticMark(range: shifted, severity: 1)))
        XCTAssertFalse(language.diagnosticMarks.contains(errorMark))
        let saved = try await engine.file(file)
        XCTAssertEqual(saved.content, source)
    }

    func testMountedGeneratedOccurrences() async throws {
        let environment = ProcessInfo.processInfo.environment
        guard let origin = environment["HICKORY_MAC_GENERATED_ENGINE"],
              let expected = environment["HICKORY_MAC_GENERATED_SOURCE"] else {
            throw XCTSkip("Run the generated occurrence fixture with --mac-generated-occurrences-only.")
        }
        let engine = try Engine(address: origin)
        let files = try await engine.files().tree
        let file = try XCTUnwrap(files.first { $0.path == "shadowed.py" })
        XCTAssertNotNil(file.generated_by)
        let loaded = try await engine.file(file)
        XCTAssertEqual(loaded.content, expected)
        let buffer = DocumentBuffer(file: file, text: loaded)
        let language = NativeLanguage(engine: engine, buffer: buffer)
        buffer.language = language
        XCTAssertTrue(buffer.readOnly)
        _ = NSApplication.shared
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 720, height: 410),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { language.close(); window.orderOut(nil); window.contentView = nil }
        func settle(_ check: () -> Bool) async throws {
            for _ in 0..<400 {
                host.layoutSubtreeIfNeeded()
                if check() { return }
                try await Task.sleep(for: .milliseconds(15))
            }
        }
        func appKitInput(_ view: NSView) -> SimpleMacTextView? {
            if let text = view as? SimpleMacTextView, text.accessibilityLabel() == file.path { return text }
            return view.subviews.lazy.compactMap(appKitInput).first
        }
        let input: NSView & NSTextInputClient
        let viewport: NSScrollView
        if environment["HICKORY_RUST_EDITOR"] == "1" {
            #if canImport(HickoryRustEditor)
            try await settle { buffer.rustEditor?.surface.editor.window === window }
            let surface = try XCTUnwrap(buffer.rustEditor?.surface)
            input = surface.editor
            viewport = surface.scroll
            #else
            throw EngineError(message: "The Rust-backed source editor was not built.")
            #endif
        } else {
            try await settle { appKitInput(host) != nil }
            let text = try XCTUnwrap(appKitInput(host))
            input = text
            viewport = try XCTUnwrap(text.enclosingScrollView)
            XCTAssertFalse(text.isEditable)
        }
        XCTAssertTrue(window.makeFirstResponder(input))
        language.start()
        try await settle { language.status.hasPrefix("LSP") }
        XCTAssertTrue(language.status.hasPrefix("LSP"), language.status)
        let beforeLandmarks = (selection: input.selectedRange(), viewport: viewport.contentView.bounds)
        try await settle { language.minimapLandmarks.count == 2 }
        XCTAssertEqual(language.minimapLandmarks.map(\.name), ["outer", "inner"])
        XCTAssertEqual(language.minimapLandmarks.map(\.line), [0, 4])
        XCTAssertEqual(input.selectedRange(), beforeLandmarks.selection)
        XCTAssertEqual(viewport.contentView.bounds, beforeLandmarks.viewport)
        XCTAssertTrue(window.firstResponder === input)
        func move(_ location: Int, length: Int = 0) throws {
            let range = NSRange(location: location, length: length)
            XCTAssertTrue(buffer.selectSourceRange?(range, expected) == true)
            XCTAssertEqual(input.selectedRange(), range)
        }
        func mark(_ from: Int, write: Bool) -> NativeOccurrence {
            NativeOccurrence(range: NSRange(location: from, length: 5), write: write)
        }
        let outer = [mark(17, write: true), mark(31, write: true), mark(137, write: false)]
        let inner = [mark(95, write: true), mark(120, write: false)]
        try move(17)
        let bounds = viewport.contentView.bounds
        try await settle { language.occurrences == outer }
        XCTAssertEqual(language.occurrences, outer)
        if let storage = (input as? SimpleMacTextView)?.textStorage {
            XCTAssertNotNil(storage.attribute(.backgroundColor, at: 17, effectiveRange: nil))
            XCTAssertNotNil(storage.attribute(.backgroundColor, at: 137, effectiveRange: nil))
            XCTAssertNil(storage.attribute(.backgroundColor, at: (expected as NSString).range(of: "\"total\"").location + 1, effectiveRange: nil))
        }
        XCTAssertEqual(viewport.contentView.bounds, bounds)
        try move(17, length: 5)
        XCTAssertTrue(language.occurrences.isEmpty)
        try move(95)
        try await settle { language.occurrences == inner }
        XCTAssertEqual(language.occurrences, inner)
        XCTAssertTrue(language.moveOccurrence(forward: true))
        XCTAssertEqual(input.selectedRange(), NSRange(location: 120, length: 0))
        XCTAssertTrue(window.firstResponder === input)
        input.insertText("x", replacementRange: input.selectedRange())
        XCTAssertEqual(buffer.text, expected)
        XCTAssertEqual(input.selectedRange(), NSRange(location: 120, length: 0))
        let saved = try await engine.file(file)
        XCTAssertEqual(saved.content, expected)
    }

    func testMountedOccurrencesRejectAnOlderBindingReply() async throws {
        let root = URL(fileURLWithPath: #filePath).deletingLastPathComponent().deletingLastPathComponent()
            .deletingLastPathComponent().deletingLastPathComponent()
        let process = Process(), pipe = Pipe()
        process.executableURL = URL(fileURLWithPath: "/usr/bin/env")
        process.arguments = ["python3", root.appendingPathComponent("scripts/simple-language-wire-fixture.py").path]
        process.standardOutput = pipe
        try process.run()
        defer { if process.isRunning { process.terminate() }; process.waitUntilExit() }
        let greeting = try XCTUnwrap(JSONSerialization.jsonObject(with: pipe.fileHandleForReading.availableData) as? [String: Any])
        let engine = try Engine(address: XCTUnwrap(greeting["origin"] as? String))
        let source = "total = 0; total += 1; [total for total in (1,)] # total"
        let file = FileNode(name: "occurrences.py", path: "occurrences.py", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let service = NativeLanguage(engine: engine, buffer: buffer)
        buffer.language = service
        _ = NSApplication.shared
        let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host
        window.orderFront(nil)
        defer { service.close(); window.orderOut(nil); window.contentView = nil }
        func stockEditor(in view: NSView) -> SimpleMacTextView? {
            if let text = view as? SimpleMacTextView, text.accessibilityLabel() == file.path { return text }
            return view.subviews.lazy.compactMap(stockEditor(in:)).first
        }
        let useRust = ProcessInfo.processInfo.environment["HICKORY_RUST_EDITOR"] == "1"
        func mountedInput() -> (NSView & NSTextInputClient)? {
            if useRust {
                #if canImport(HickoryRustEditor)
                return buffer.rustEditor?.surface.editor
                #else
                return nil
                #endif
            }
            return stockEditor(in: host)
        }
        let mountDeadline = Date().addingTimeInterval(3)
        while mountedInput()?.window !== window, Date() < mountDeadline {
            host.layoutSubtreeIfNeeded()
            try await Task.sleep(for: .milliseconds(10))
        }
        let input = try XCTUnwrap(mountedInput())
        let scroll = try XCTUnwrap(input.enclosingScrollView)
        XCTAssertTrue(window.makeFirstResponder(input))
        service.start()
        struct Metrics: Decodable { let highlights: [Int]; let hovers: [Int] }
        let olderDocumentation = Task { await service.symbolDocumentation(at: 0) }
        let deadline = Date().addingTimeInterval(3)
        var observed = false
        while Date() < deadline {
            let state: Metrics = try await engine.request("GET", "/state")
            if state.highlights.contains(0), state.hovers.contains(0) { observed = true; break }
            try await Task.sleep(for: .milliseconds(10))
        }
        XCTAssertTrue(observed)
        XCTAssertTrue(buffer.selectSourceRange?(NSRange(location: 24, length: 0), source) == true)
        let viewport = scroll.contentView.bounds
        let currentDocumentation = await service.symbolDocumentation(at: 24)
        XCTAssertEqual(currentDocumentation, "Inner binding documentation")
        try await Task.sleep(for: .milliseconds(900))
        let retiredDocumentation = await olderDocumentation.value
        XCTAssertNil(retiredDocumentation)
        XCTAssertEqual(service.occurrences, [
            NativeOccurrence(range: NSRange(location: 24, length: 5), write: false),
            NativeOccurrence(range: NSRange(location: 34, length: 5), write: true),
        ])
        XCTAssertEqual(input.selectedRange(), NSRange(location: 24, length: 0))
        XCTAssertEqual(buffer.text, source)
        XCTAssertEqual(scroll.contentView.bounds, viewport)
        XCTAssertTrue(window.firstResponder === input)
        XCTAssertTrue(service.moveOccurrence(forward: true))
        XCTAssertEqual(input.selectedRange(), NSRange(location: 34, length: 0))
    }

    func testCaretPopupFitsEitherSideAndKeepsVisibleRowsInAShortViewport() throws {
        let viewport = CGRect(x: 0, y: 0, width: 360, height: 200)
        let size = CGSize(width: 326, height: 174)
        var caret = CGRect(x: 340, y: 9, width: 1, height: 14)
        let below = try XCTUnwrap(macCaretPopupFrame(caret: caret, viewport: viewport, size: size, flipped: true))
        XCTAssertEqual(below.minY, caret.maxY + 3)
        XCTAssertEqual(below.maxX, 357)

        caret.origin.y = 176
        let above = try XCTUnwrap(macCaretPopupFrame(caret: caret, viewport: viewport, size: size, flipped: true))
        XCTAssertEqual(above.maxY, caret.minY - 3)

        caret.origin.y = 96
        let clipped = try XCTUnwrap(macCaretPopupFrame(caret: caret, viewport: viewport, size: size, flipped: true))
        XCTAssertGreaterThan(clipped.height, 30)
        XCTAssertLessThan(clipped.height, size.height)
        XCTAssertNil(macCaretPopupFrame(caret: caret.offsetBy(dx: 0, dy: 200), viewport: viewport, size: size, flipped: true))
    }

    func testTypedDotAndExplicitCommandUseTheMountedEditorCaret() async throws {
        _ = NSApplication.shared
        let source = "Product(\"Notebook\", 800),\n"
        let file = FileNode(name: "orders.py", path: "orders.py", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let service = NativeLanguage(engine: try Engine(address: "http://fixture.invalid"), buffer: buffer)
        buffer.language = service
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 300),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll
        window.orderFront(nil)
        defer { service.close(); window.orderOut(nil); window.contentView = nil }
        XCTAssertTrue(window.makeFirstResponder(editor.text))
        let caret = NSRange(location: source.utf16.count - 2, length: 0)
        editor.text.setSelectedRange(caret)
        buffer.selection = caret
        let viewport = editor.scroll.contentView.bounds

        var queries: [[String: Any]] = []
        let popup = MacCaretLanguage(buffer: buffer, input: editor.text, scroll: editor.scroll, fetch: { params in
            queries.append(params)
            return ["items": [
                ["label": "__doc__"], ["label": "name"],
                ["label": "price_cents", "commitCharacters": ["."]],
            ]]
        })
        func event(_ value: String, _ code: UInt16) throws -> NSEvent {
            try XCTUnwrap(NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: [], timestamp: 0,
                                          windowNumber: window.windowNumber, context: nil,
                                          characters: value, charactersIgnoringModifiers: value,
                                          isARepeat: false, keyCode: code))
        }
        func type(_ value: String, _ code: UInt16) throws {
            XCTAssertFalse(popup.route(try event(value, code)))
            editor.text.insertText(value, replacementRange: editor.text.selectedRange())
        }
        func settle(_ condition: () -> Bool) async {
            let deadline = Date().addingTimeInterval(3)
            while !condition(), Date() < deadline { try? await Task.sleep(for: .milliseconds(5)) }
        }
        try type(".", 47)
        await settle { popup.offers.count == 3 }
        XCTAssertEqual(popup.offers.map(\.label), ["__doc__", "name", "price_cents"])
        XCTAssertEqual(queries.first?["context"] as? [String: AnyHashable],
                       ["triggerKind": 2, "triggerCharacter": "."])
        XCTAssertEqual(queries.first?["position"] as? [String: Int], ["line": 0, "character": caret.location + 1])
        XCTAssertEqual(popup.selected, 0)
        XCTAssertTrue(popup.route(try event("\u{F701}", 125)))
        XCTAssertEqual(popup.selected, 1)
        XCTAssertTrue(window.firstResponder === editor.text)
        XCTAssertEqual(editor.scroll.contentView.bounds, viewport)
        XCTAssertFalse(service.showingSuggestions)

        try type("p", 35)
        await settle { popup.offers.map(\.label) == ["price_cents"] }
        XCTAssertEqual(popup.offers.map(\.label), ["price_cents"])
        XCTAssertTrue(popup.route(try event("\u{1b}", 53)))
        XCTAssertTrue(popup.offers.isEmpty)
        XCTAssertTrue(buffer.showCaretCompletions?() == true)
        await settle { popup.offers.count == 1 }
        XCTAssertEqual(popup.offers.map(\.label), ["price_cents"])
        XCTAssertNil(queries.last?["context"])
        let draft = (source as NSString).replacingCharacters(in: caret, with: ".p")
        let accepted = (source as NSString).replacingCharacters(in: caret, with: ".price_cents.")
        XCTAssertTrue(popup.route(try event(".", 47)))
        await settle { buffer.text == accepted }
        XCTAssertEqual(buffer.text, accepted)
        XCTAssertEqual(editor.text.selectedRange(), NSRange(location: caret.location + 13, length: 0))
        XCTAssertEqual(editor.scroll.contentView.bounds, viewport)
        XCTAssertTrue(window.firstResponder === editor.text)
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertEqual(buffer.text, draft)
        XCTAssertTrue(buffer.redoSource?() == true)
        XCTAssertEqual(buffer.text, accepted)
        editor.text.setSelectedRange(NSRange(location: 0, length: 0))
        XCTAssertTrue(popup.offers.isEmpty)
        XCTAssertEqual(buffer.base, source)
    }
}
#endif
</ui:copy>
## Replay the Python example against a real engine

The optional AppKit replay uses a private workspace containing the unedited
Python playground file. It types at the notebook constructor, requests the
same members manually, narrows to the price field and applies that choice
through Tab. It also opens parameter hints while typing a new call, checks
the active argument and compares the saved file bytes after the entire flow.

<ui:copy id="mac-caret-live-python-tests">

#if os(macOS)
extension MacCaretCompletionTests {
    func testLiveOrdersMembersAndSignature() async throws {
        let environment = ProcessInfo.processInfo.environment
        guard let origin = environment["HICKORY_MAC_CARET_ENGINE"],
              let sourcePath = environment["HICKORY_MAC_CARET_SOURCE"] else {
            throw XCTSkip("Set HICKORY_MAC_CARET_ENGINE and HICKORY_MAC_CARET_SOURCE to use an isolated basedpyright workspace.")
        }
        _ = NSApplication.shared
        let source = try String(contentsOfFile: sourcePath, encoding: .utf8)
        let file = FileNode(name: "orders.py", path: "orders.py", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let service = NativeLanguage(engine: try Engine(address: origin), buffer: buffer)
        buffer.language = service
        let editor = MacEditor(buffer)
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 600, height: 400),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = editor.scroll
        window.orderFront(nil)
        defer { service.close(); window.orderOut(nil); window.contentView = nil }
        XCTAssertTrue(window.makeFirstResponder(editor.text))
        service.start()
        let popup = MacCaretLanguage(buffer: buffer, input: editor.text, scroll: editor.scroll)
        func settle(_ condition: () -> Bool) async {
            let deadline = Date().addingTimeInterval(5)
            while !condition(), Date() < deadline { try? await Task.sleep(for: .milliseconds(10)) }
        }
        func event(_ value: String, _ code: UInt16, _ flags: NSEvent.ModifierFlags = []) throws -> NSEvent {
            try XCTUnwrap(NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: flags, timestamp: 0,
                                          windowNumber: window.windowNumber, context: nil,
                                          characters: value, charactersIgnoringModifiers: value,
                                          isARepeat: false, keyCode: code))
        }
        func type(_ value: String, _ code: UInt16, _ flags: NSEvent.ModifierFlags = []) throws {
            XCTAssertFalse(popup.route(try event(value, code, flags)))
            editor.text.insertText(value, replacementRange: editor.text.selectedRange())
        }
        await settle { service.status.contains("semantic spans") }
        XCTAssertTrue(service.status.contains("semantic spans"), service.status)
        let match = (source as NSString).range(of: "Product(\"Notebook\", 800)")
        guard match.location != NSNotFound else {
            XCTFail("The workspace needs the Python playground's notebook constructor.")
            return
        }
        let dot = NSRange(location: NSMaxRange(match), length: 0)
        editor.text.setSelectedRange(dot)
        editor.text.scrollRangeToVisible(dot)
        try type(".", 47)
        await settle { popup.offers.contains { $0.label == "price_cents" } }
        XCTAssertTrue(popup.offers.contains { $0.label == "name" }, service.caretCompletionMessage)
        let draft = (source as NSString).replacingCharacters(in: dot, with: ".")
        XCTAssertEqual(buffer.text, draft)
        XCTAssertTrue(popup.route(try event("\u{1b}", 53)))
        let workspace = Workspace()
        workspace.buffers[file.path] = buffer
        workspace.showSource(file.path)
        let command = try XCTUnwrap(workspace.commands().first { $0.id == "editor.complete" })
        XCTAssertNil(command.reason)
        command.run()
        await settle { popup.offers.contains { $0.label == "price_cents" } }
        try type("p", 35)
        await settle { popup.offers.first?.label == "price_cents" && !popup.offers.contains { $0.label == "name" } }
        XCTAssertEqual(popup.offers.first?.label, "price_cents", service.caretCompletionMessage)
        XCTAssertFalse(popup.offers.contains { $0.label == "name" })
        XCTAssertTrue(popup.route(try event("\t", 48)))
        await settle { buffer.text.contains("800).price_cents,") }
        XCTAssertTrue(buffer.text.contains("800).price_cents,"), service.completionNotice)
        XCTAssertTrue(window.firstResponder === editor.text)
        XCTAssertEqual(buffer.base, source)
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(buffer.text.contains("800).p,"))
        XCTAssertFalse(buffer.text.contains("800).price_cents,"))

        editor.text.setSelectedRange(NSRange(location: editor.text.string.utf16.count, length: 0))
        editor.text.insertText("\nProduct", replacementRange: editor.text.selectedRange())
        editor.text.scrollRangeToVisible(editor.text.selectedRange())
        try type("(", 25, .shift)
        await settle { popup.signature?.label.contains("price_cents") == true }
        XCTAssertTrue(popup.signature?.label.contains("price_cents") == true, popup.hint ?? "missing parameter hints")
        XCTAssertTrue(popup.offers.isEmpty)
        if let signature = popup.signature, let active = signature.active {
            XCTAssertTrue(signature.label[active].contains("name"))
        } else {
            XCTFail("The constructor's first parameter should be highlighted.")
        }
        XCTAssertEqual(try String(contentsOfFile: sourcePath, encoding: .utf8), source)
    }
}
#endif
</ui:copy>

## Check each routed completion in a mounted AppKit editor

Open each fixture through the workspace engine to obtain its saved source
and guard. Mount the real text view in one window, send the trigger and
prefix through the caret popup's key handling, and use Tab to accept.
An Undo must restore the prefix and its caret in the same text view. The
driver checks the associated child process's language ID and saved bytes
outside AppKit, so a local keyword suggestion cannot satisfy the witness.
For a fragment in another file, keep the project entry subscribed on the
same language connection while the mounted editor types in the contributor.
After accepting the member, `--contributor-signature` continues into the
call. Capture the highlighted argument and exact editor state at both
carets. Ask for the first argument again and hold that reply while editing the
second argument. Check that the late answer leaves the current hint in place.

Installed providers can return other members before the target when the prefix
is empty. Require a popup for the trigger, then the target at the typed caret.
The host driver checks the genuine provider response separately. Walk the
workspace tree for the Swift package's nested file and allow a cold provider
time to answer its first request.
The Python, C++ and Swift cases then type a call in the same editor. Check that the
paired closer stays beyond the caret and that the signature emphasizes the
next parameter after the first argument and comma.

The deferred-documentation fixture holds the second row's reply while the
editor moves to the final row. Compare the selected row and its documentation
after the old reply returns, then accept the current member with Tab.

<ui:copy id="mac-caret-routed-completion-tests">
#if os(macOS)
import SwiftUI
#if canImport(HickoryRustEditor)
import HickoryRustEditor
#endif

extension MacCaretCompletionTests {
    private struct RoutedCall: Decodable {
        let typed: String
        let first: String
        let second: String
    }

    private struct RoutedCase: Decodable {
        let path: String
        let source: String
        let label: String
        let prefix: String
        let trigger: String
        let anchor: Int
        let alternateLabels: [String]?
        let projectPath: String?
        let callParameters: RoutedCall?
    }

    func testLiveRoutedCompletions() async throws {
        let environment = ProcessInfo.processInfo.environment
        guard let origin = environment["HICKORY_MAC_ROUTED_ENGINE"],
              let input = environment["HICKORY_MAC_ROUTED_CASES"],
              let output = environment["HICKORY_MAC_ROUTED_RECEIPT"] else {
            throw XCTSkip("Run the routed completion fixture with --mac-routed.")
        }
        let profiles = URL(fileURLWithPath: input)
        let cases = try JSONDecoder().decode([String: RoutedCase].self, from: Data(contentsOf: profiles))
        let release = profiles.deletingLastPathComponent().appendingPathComponent("routed-release")
        let engine = try Engine(address: origin)
        let files = try await engine.files().tree
        let rust = environment["HICKORY_RUST_EDITOR"] == "1"
        let installed = environment["HICKORY_MAC_ROUTED_INSTALLED"] == "1"
        func findFile(_ path: String, in nodes: [FileNode]) -> FileNode? {
            for node in nodes {
                if exactUTF8(node.path, path) { return node }
                if let child = findFile(path, in: node.children ?? []) { return child }
            }
            return nil
        }
        _ = NSApplication.shared
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 720, height: 380),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.orderFront(nil)
        defer { window.orderOut(nil) }
        var receipts: [String: [String: Any]] = [:]
        for language in cases.keys.sorted() {
            guard let fixture = cases[language] else { continue }
            do {
                let file = try XCTUnwrap(findFile(fixture.path, in: files), fixture.path)
                let project = try fixture.projectPath.map { try XCTUnwrap(findFile($0, in: files), $0) }
                receipts[language] = try await replayRoutedCompletion(fixture, file: file, language: language,
                                                                      project: project, engine: engine, window: window,
                                                                      rust: rust, installed: installed, release: release)
            } catch {
                receipts[language] = ["error": error.localizedDescription]
                XCTFail("\(language): \(error.localizedDescription)")
            }
        }
        try JSONSerialization.data(withJSONObject: receipts).write(to: URL(fileURLWithPath: output))
    }

    private func replayRoutedCompletion(_ fixture: RoutedCase, file: FileNode, language: String,
                                        project: FileNode?, engine: Engine, window: NSWindow, rust: Bool, installed: Bool,
                                        release: URL) async throws -> [String: Any] {
        func require(_ condition: Bool, _ message: String) throws {
            if !condition { throw EngineError(message: message) }
        }
        func settle(_ condition: () -> Bool) async {
            let deadline = Date().addingTimeInterval(installed ? 26 : 4)
            while !condition(), Date() < deadline { try? await Task.sleep(for: .milliseconds(10)) }
        }
        let loaded = try await engine.file(file)
        try require(loaded.content == fixture.source, "The workspace returned a different source.")
        let buffer = DocumentBuffer(file: file, text: loaded)
        let connection = NativeLanguageConnection(engine: engine)
        let service = NativeLanguage(engine: engine, buffer: buffer, connection: connection)
        buffer.language = service
        let projectBuffer: DocumentBuffer?
        if let project {
            let entry = DocumentBuffer(file: project, text: try await engine.file(project))
            let entryService = NativeLanguage(engine: engine, buffer: entry, connection: connection)
            entry.language = entryService
            entryService.start()
            projectBuffer = entry
        } else {
            projectBuffer = nil
        }
        let standard = rust ? nil : MacEditor(buffer)
        defer {
            projectBuffer?.language?.close()
            service.close()
            window.contentView = nil
            withExtendedLifetime(standard) {}
        }
        let input: NSView & NSTextInputClient
        let scroll: NSScrollView
        let select: (NSRange) -> Bool
        if let standard {
            input = standard.text
            scroll = standard.scroll
            window.contentView = scroll
            select = { range in
                standard.text.setSelectedRange(range)
                standard.text.scrollRangeToVisible(range)
                return standard.text.selectedRange() == range
            }
        } else {
            #if canImport(HickoryRustEditor)
            let host = NSHostingView(rootView: LanguageEditor(buffer: buffer, debugger: nil))
            window.contentView = host
            host.layoutSubtreeIfNeeded()
            let surface = try XCTUnwrap(buffer.rustEditor?.surface, "The Rust-backed source editor did not mount.")
            input = surface.editor
            scroll = surface.scroll
            select = { surface.editor.setSelection($0) }
            #else
            throw EngineError(message: "The Rust-backed source editor was not built.")
            #endif
        }
        try require(window.makeFirstResponder(input), "The native editor did not receive focus.")
        let popup = MacCaretLanguage(buffer: buffer, input: input, scroll: scroll)
        service.start()
        await settle { !service.completionTriggers.isEmpty }
        try require(!service.completionTriggers.isEmpty, "The workspace language connection is unavailable.")
        if let last = fixture.trigger.last {
            try require(service.completionTriggers.contains(String(last)), "The trigger was not advertised.")
        }
        func key(_ character: String, code: UInt16 = 0) throws -> NSEvent {
            try XCTUnwrap(NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: [], timestamp: 0,
                                          windowNumber: window.windowNumber, context: nil,
                                          characters: character, charactersIgnoringModifiers: character,
                                          isARepeat: false, keyCode: code))
        }
        func type(_ text: String) throws {
            for character in text {
                let value = String(character)
                try require(!popup.route(try key(value)), "The popup consumed typed source.")
                input.insertText(value, replacementRange: input.selectedRange())
            }
        }
        let end = fixture.anchor + fixture.label.utf16.count
        let from = fixture.anchor - fixture.trigger.utf16.count
        let replacement = NSRange(location: from, length: end - from)
        try require(select(replacement), "The editor did not select the fixture range.")
        input.insertText("", replacementRange: replacement)
        let viewport = scroll.contentView.bounds
        func offered() -> Bool {
            guard let item = popup.offers.first else { return false }
            let first = fixture.alternateLabels?.first ?? fixture.label
            return item.label.trimmingCharacters(in: .whitespaces) == first &&
                (installed || item.detail == "Controlled " + language)
        }
        func triggerOffered() -> Bool { installed ? !popup.offers.isEmpty : offered() }
        if !fixture.trigger.isEmpty {
            try type(fixture.trigger)
            await settle(triggerOffered)
            try require(triggerOffered(), "The trigger did not open its provider offer: \(service.caretCompletionMessage)")
        }
        try type(fixture.prefix)
        if fixture.trigger.isEmpty {
            try require(buffer.showCaretCompletions?() == true, "The Complete command was unavailable.")
        }
        let typed = (fixture.source as NSString).replacingCharacters(
            in: NSRange(location: fixture.anchor, length: fixture.label.utf16.count), with: fixture.prefix)
        let prefixCaret = NSRange(location: fixture.anchor + fixture.prefix.utf16.count, length: 0)
        try require(buffer.text == typed && input.selectedRange() == prefixCaret, "Typing changed a different range.")
        await settle { offered() && popup.offers.first?.selection == prefixCaret }
        try require(offered() && popup.offers.first?.selection == prefixCaret,
                    "The provider did not offer the current prefix: \(service.caretCompletionMessage)")
        var documentation: String?
        if let alternateLabels = fixture.alternateLabels {
            func moveDown() throws {
                try require(popup.route(try key("\u{F701}", code: 125)), "The popup did not handle Down.")
                try require(buffer.text == typed && input.selectedRange() == prefixCaret,
                            "Moving through offers changed source or the caret.")
            }
            func waitForPhase(_ phase: String) async throws {
                let path = release.appendingPathExtension(phase).path
                await settle { FileManager.default.fileExists(atPath: path) }
                try require(FileManager.default.fileExists(atPath: path), "The provider did not reach documentation phase \(phase).")
            }
            func capture(_ name: String) async throws {
                try await Task.sleep(for: .milliseconds(180))
                scroll.layoutSubtreeIfNeeded()
                let bitmap = try XCTUnwrap(scroll.bitmapImageRepForCachingDisplay(in: scroll.bounds))
                scroll.cacheDisplay(in: scroll.bounds, to: bitmap)
                let png = try XCTUnwrap(bitmap.representation(using: .png, properties: [:]))
                try png.write(to: release.deletingLastPathComponent().appendingPathComponent(name))
            }
            try require(popup.selectedDocumentation == "Documentation for pricePerItem.", "Inline documentation was missing.")
            try moveDown()
            try await waitForPhase("held")
            for _ in alternateLabels.dropFirst() { try moveDown() }
            try await waitForPhase("selected")
            await settle { popup.selectedDocumentation == "Unit price in cents." }
            documentation = popup.selectedDocumentation
            try require(documentation == "Unit price in cents.", "Deferred documentation did not arrive for the selected row.")
            try await capture("completion-selected.png")
            try Data().write(to: release, options: .atomic)
            try await waitForPhase("finished")
            try await capture("completion-after-late-reply.png")
            try require(popup.selectedDocumentation == documentation && popup.offers.indices.contains(popup.selected) &&
                        popup.offers[popup.selected].label == fixture.label,
                        "A late documentation reply changed the current offer.")
        }
        try require(popup.route(try key("\t", code: 48)), "Tab did not accept the provider offer.")
        let completedCaret = NSRange(location: end, length: 0)
        await settle { buffer.text == fixture.source && input.selectedRange() == completedCaret }
        try require(buffer.text == fixture.source && input.selectedRange() == completedCaret,
                    "Completion changed a different range: \(service.completionNotice)")
        try require(buffer.undoSource?() == true && buffer.text == typed &&
                    input.selectedRange() == prefixCaret, "Undo did not restore the prefix and caret.")
        try require(buffer.redoSource?() == true && buffer.text == fixture.source &&
                    input.selectedRange() == completedCaret, "Redo did not restore the completion and caret.")
        try require(window.firstResponder === input && scroll.contentView.bounds == viewport,
                    "Completion moved focus or the viewport.")
        var receipt: [String: Any] = ["typed": typed, "accepted": buffer.text, "selection": [end, end],
                                      "viewport": [viewport.width, viewport.height],
                                      "scroll": [viewport.minX, viewport.minY]]
        if let documentation { receipt["selectedDocumentation"] = documentation }
        let callFixture: RoutedCall?
        if installed {
            switch language {
            case "python": callFixture = RoutedCall(typed: "1, ", first: "amount: int", second: "currency: str")
            case "cpp": callFixture = RoutedCall(typed: "1, ", first: "int amount", second: "int currency")
            case "swift": callFixture = RoutedCall(typed: "amount: 1, ", first: "amount: Int", second: "currency: String")
            default: callFixture = nil
            }
        } else {
            callFixture = fixture.callParameters
        }
        if let callFixture {
            let member = NSRange(location: fixture.anchor, length: fixture.label.utf16.count)
            try require(select(member), "The editor did not select the completed member.")
            input.insertText("checkout", replacementRange: member)
            try type("(")
            let opening = "checkout("
            let quotedCall = (fixture.source as NSString).replacingCharacters(in: member, with: opening + ")")
            let closer = installed || buffer.text == quotedCall ? ")" : ""
            func selection(_ location: Int) -> NSRange { NSRange(location: location, length: 0) }
            func highlighted() -> String? {
                guard let signature = popup.signature, let active = signature.active else { return nil }
                return String(signature.label[active])
            }
            func readCall(_ call: String, parameter: String) async throws -> [String: Any] {
                let draft = (fixture.source as NSString).replacingCharacters(in: member, with: call + closer)
                let caret = fixture.anchor + call.utf16.count
                await settle { highlighted() == parameter }
                try require(highlighted() == parameter, "The call hint did not emphasize \(parameter).")
                try require(buffer.text == draft && input.selectedRange() == selection(caret),
                            "The call hint changed source or the caret.")
                try require(window.firstResponder === input && scroll.contentView.bounds == viewport,
                            "The call hint moved focus or the viewport.")
                return ["source": draft, "selection": [caret, caret], "activeParameter": parameter]
            }
            var signatures = [try await readCall(opening, parameter: callFixture.first)]
            try type(callFixture.typed)
            let second = opening + callFixture.typed
            signatures.append(try await readCall(second, parameter: callFixture.second))
            if fixture.callParameters != nil {
                func marker(_ suffix: String) -> URL { release.appendingPathExtension("signature" + suffix) }
                try Data().write(to: marker("-armed"))
                try require(select(selection(fixture.anchor + opening.utf16.count)),
                            "The earlier argument could not receive the caret.")
                try require(buffer.showCaretSignature?() == true, "Parameter hints were unavailable.")
                await settle { FileManager.default.fileExists(atPath: marker("-held").path) }
                try require(FileManager.default.fileExists(atPath: marker("-held").path),
                            "The provider did not hold its older hint.")
                try require(select(selection(fixture.anchor + second.utf16.count)),
                            "The current argument could not receive the caret.")
                try type("2")
                try require(buffer.showCaretSignature?() == true, "Parameter hints were unavailable.")
                let changed = second + "2"
                _ = try await readCall(changed, parameter: callFixture.second)
                try Data().write(to: marker(""))
                await settle { FileManager.default.fileExists(atPath: marker("-returned").path) }
                try require(FileManager.default.fileExists(atPath: marker("-returned").path),
                            "The provider did not return its older hint.")
                try await Task.sleep(for: .milliseconds(180))
                try require(highlighted() == callFixture.second, "An obsolete hint replaced the current argument.")
                signatures.append(try await readCall(changed, parameter: callFixture.second))
                receipt["staleSignatureRetired"] = true
            }
            receipt["signatures"] = signatures
        }
        return receipt
    }
}
#endif
</ui:copy>

<ui:file path="apps/apple-simple/Tests/CompletionIntentTests.swift"><ui:paste select="#completion-intent-apple-tests"/><ui:paste select="#mac-caret-language-tests"/><ui:paste select="#mac-caret-live-python-tests"/><ui:paste select="#mac-caret-routed-completion-tests"/></ui:file>

<ui:copy id="completion-intent-android-tests">
package com.hickorydocs.simple
import androidx.compose.ui.text.TextRange
import kotlinx.coroutines.runBlocking
import org.junit.Test
import org.junit.Assert.*
import org.json.JSONObject
class CompletionIntentTest {
 @OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
 @Test fun offeredCompletionCannotReviveAfterSourceOrSelectionRoundTrip()=runBlocking {
  for(source in listOf(true,false)){val buffer=DocumentBuffer(FileNode("a.py","a.py",false,emptyList(),null,null),FileText("va\n","base"));val service=NativeLanguage(Engine("http://127.0.0.1:1"),buffer,this);buffer.language=service;buffer.state.edit{selection=TextRange(2)};try{val item=NativeLanguageCompletion("value","",NativeSourceEdit(0,2,"value"),buffer.text,buffer.state.selection,JSONObject().put("label","value"),buffer.sourceRevision);roundTrip(buffer,source);var calls=0;val accepted=service.accept(item){calls++;resolved()};assertFalse(accepted);assertEquals(0,calls);assertEquals("va\n",buffer.text);assertEquals(TextRange(2),buffer.state.selection);assertTrue(service.completionNotice.contains("out of date"))}finally{service.close()}}
 }
 @OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
 @Test fun pendingCompletionCannotReviveAfterSourceOrSelectionRoundTrip()=runBlocking {
  for(source in listOf(true,false)){val buffer=DocumentBuffer(FileNode("a.py","a.py",false,emptyList(),null,null),FileText("va\n","base"));val service=NativeLanguage(Engine("http://127.0.0.1:1"),buffer,this);buffer.language=service;buffer.state.edit{selection=TextRange(2)};try{val item=NativeLanguageCompletion("value","",NativeSourceEdit(0,2,"value"),buffer.text,buffer.state.selection,JSONObject().put("label","value"),buffer.sourceRevision);val accepted=service.accept(item){roundTrip(buffer,source);resolved()};assertFalse(accepted);assertEquals("va\n",buffer.text);assertEquals(TextRange(2),buffer.state.selection);assertTrue(service.completionNotice.contains("changed"))}finally{service.close()}}
 }
 private fun resolved()=JSONObject("""{"label":"value","textEdit":{"range":{"start":{"line":0,"character":0},"end":{"line":0,"character":2}},"newText":"value"}}""")
 private fun roundTrip(buffer:DocumentBuffer,source:Boolean){if(source){assertTrue(buffer.applySourceEdits(listOf(NativeSourceEdit(0,2,"xy")),buffer.text));assertTrue(buffer.snippets.undoSource())}else{assertTrue(buffer.selectSourceRange(0,0,buffer.text));assertTrue(buffer.selectSourceRange(2,2,buffer.text))}}
}
</ui:copy>
<ui:file path="apps/android-simple/app/src/test/java/com/hickorydocs/simple/CompletionIntentTest.kt"><ui:paste select="#completion-intent-android-tests"/></ui:file>
</ui:doc>
