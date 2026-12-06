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

#if os(macOS)
import AppKit

@MainActor final class MacCaretCompletionTests: XCTestCase {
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
            return ["items": ["__doc__", "name", "price_cents"].map { ["label": $0] }]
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
        XCTAssertEqual(popup.offers.map(\.label), ["name", "price_cents", "__doc__"])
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
        editor.text.setSelectedRange(NSRange(location: 0, length: 0))
        XCTAssertTrue(popup.offers.isEmpty)
        XCTAssertEqual(buffer.base, source)
    }
}
#endif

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
        XCTAssertEqual(Array(popup.offers.prefix(2).map(\.label)), ["name", "price_cents"], service.caretCompletionMessage)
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
        await settle { popup.offers.map(\.label) == ["price_cents"] }
        XCTAssertEqual(popup.offers.map(\.label), ["price_cents"], service.caretCompletionMessage)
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
