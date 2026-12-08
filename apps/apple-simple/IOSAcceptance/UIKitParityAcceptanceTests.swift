import XCTest
import CryptoKit
import UIKit
import SwiftUI
import WebKit
@testable import HickorySimpleMobile

@MainActor private final class UIKitFactoryOwnershipProbe:UITextView {
    private let ownedHistory=UndoManager()
    override var undoManager:UndoManager? {ownedHistory}
}

@MainActor private final class HostedKeyboardObservation {
    var visible=false
    var hidden=0
    var frame=CGRect.null
    var event="none"
    func record(_ note:Notification){
        event=note.name.rawValue
        if let value=note.userInfo?[UIResponder.keyboardFrameEndUserInfoKey] as? NSValue {frame=value.cgRectValue}
        if note.name==UIResponder.keyboardDidHideNotification {visible=false;hidden+=1}
        else if note.name==UIResponder.keyboardWillShowNotification || note.name==UIResponder.keyboardDidShowNotification {visible=true}
    }
}

/// Simulator UIKit integration: actual text input/history plus the production Debug route.
@MainActor final class UIKitParityAcceptanceTests: XCTestCase {
    func testMountedUIKitEditingAndSelectedRustDebug() async throws {
        let origin = try XCTUnwrap(ProcessInfo.processInfo.environment["HICKORY_IOS_PARITY_ORIGIN"], "Use the maintained owned simulator fixture")
        func mark(_ label:String){NSLog("HickoryUIKitParity %@",label)}
        mark("start")
        let keyboard=HostedKeyboardObservation()
        let keyboardEvents=[UIResponder.keyboardWillShowNotification,UIResponder.keyboardDidShowNotification,UIResponder.keyboardWillHideNotification,UIResponder.keyboardDidHideNotification,UIResponder.keyboardDidChangeFrameNotification]
        let keyboardTokens=keyboardEvents.map {name in NotificationCenter.default.addObserver(forName:name,object:nil,queue:.main){[weak keyboard] note in MainActor.assumeIsolated{keyboard?.record(note)}}}
        defer {for token in keyboardTokens{NotificationCenter.default.removeObserver(token)}}
        let workspace = Workspace()
        workspace.address = origin
        let connected = await workspace.connect()
        XCTAssertTrue(connected, workspace.status)
        mark("connected")
        let factoryProbe=UIKitFactoryOwnershipProbe(usingTextLayoutManager:false)
        mark("factory-probe="+String(reflecting:type(of:factoryProbe))+" owned-undo=\(factoryProbe.undoManager != nil)")
        func find(_ path: String, _ nodes: [FileNode]) -> FileNode? {
            for node in nodes {
                if node.path == path { return node }
                if let found = find(path, node.children ?? []) { return found }
            }
            return nil
        }
        let file = try XCTUnwrap(find("src/lib.rs", workspace.rootFiles))
        let buffer = try await workspace.loadBuffer(file)
        let source = buffer.text
        XCTAssertTrue(source.contains("owned-ios-parity-source"), "Refuse unrelated workspaces")
        let originalHash = buffer.hash
        workspace.layout.activateSource(file.path, in: "document-group")
        let scene = try XCTUnwrap(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let previous = scene.windows.first { $0.isKeyWindow }
        let window = UIWindow(windowScene: scene)
        window.frame = scene.coordinateSpace.bounds
        window.windowLevel=UIWindow.Level(rawValue:UIWindow.Level.normal.rawValue+1)
        let host = UIHostingController(rootView: WorkspaceView(workspace: workspace))
        window.rootViewController = host
        window.makeKeyAndVisible()
        let debug = try XCTUnwrap(workspace.debugger)
        defer {
            if debug.active { debug.stop() }
            debug.close()
            workspace.sourceTestIndex?.stop()
            for value in workspace.buffers.values { value.language?.close() }
            window.isHidden = true
            window.rootViewController = nil
            previous?.makeKey()
        }
        func editor(_ view: UIView) -> UITextView? {
            if let text = view as? UITextView { return text }
            for child in view.subviews { if let found = editor(child) { return found } }
            return nil
        }
        func wait(_ label: String, attempts:Int = 6000, _ ready: () -> Bool) async throws {
            for _ in 0..<attempts {
                host.view.layoutIfNeeded()
                if ready() { return }
                try await Task.sleep(for: .milliseconds(20))
            }
            XCTFail(label + ": " + debug.status + " · " + debug.message + " · modelUTF16=\(buffer.text.utf16.count), dirty=\(buffer.dirty)")
            throw EngineError(message: label)
        }
        try await wait("UIKit editor did not mount") { editor(host.view) != nil && buffer.sourceEditorState?()?.attached == true }
        let text = try XCTUnwrap(editor(host.view))
        let identity = try XCTUnwrap(buffer.sourceEditorState?()).identity
        XCTAssertEqual(text.text, source)
        let runtimeType=String(reflecting:type(of:text))
        mark("editor-type="+runtimeType+" owned-undo=\(text.undoManager != nil)")
        XCTAssertTrue(runtimeType.hasSuffix(".SimpleTextView"),"UIKit must retain the source subclass and its native input/history behavior")
        window.makeKeyAndVisible()
        XCTAssertTrue(window.isKeyWindow)
        mark("mounted")
        XCTAssertTrue(text.becomeFirstResponder())
        let sourceText = source as NSString
        let manager = try XCTUnwrap(text.undoManager)
        let pasteTarget:UIPasteConfigurationSupporting=text
        XCTAssertTrue(text.responds(to:#selector(UIPasteConfigurationSupporting.paste(itemProviders:))))
        func paste(_ value: String) {
            pasteTarget.paste?(itemProviders: [NSItemProvider(object: value as NSString)])
        }

        let replacementRange = sourceText.range(of: "owned-ios-parity-source")
        let replacement = "UIKit 🧪"
        let replacedSource = sourceText.replacingCharacters(in: replacementRange, with: replacement)
        let replacementCaret = NSRange(location: replacementRange.location + replacement.utf16.count, length: 0)
        text.selectedRange = replacementRange
        paste(replacement)
        try await wait("UIKit selection Paste did not replace the selected source", attempts: 500) {
            buffer.text == replacedSource && text.text == replacedSource && text.selectedRange == replacementCaret
        }
        XCTAssertTrue(manager.canUndo)
        XCTAssertEqual(manager.undoActionName, "Paste")
        manager.undo()
        try await wait("UIKit selection Paste Undo did not restore the original selection", attempts: 500) {
            buffer.text == source && text.text == source && text.selectedRange == replacementRange
        }
        XCTAssertTrue(manager.canRedo)
        manager.redo()
        try await wait("UIKit selection Paste Redo did not restore the replacement", attempts: 500) {
            buffer.text == replacedSource && text.text == replacedSource && text.selectedRange == replacementCaret
        }
        manager.undo()
        try await wait("UIKit selection Paste Undo did not restore saved text", attempts: 500) {
            buffer.text == source && text.text == source
        }

        let secondRange = sourceText.range(of: "selected_value")
        let ranges = [replacementRange, secondRange]
        XCTAssertTrue(buffer.selectMultiple(ranges, source: source))
        let multipleSource = NSMutableString(string: source)
        for range in ranges.reversed() { multipleSource.replaceCharacters(in: range, with: replacement) }
        let carets = [
            replacementCaret,
            NSRange(location: secondRange.location + replacement.utf16.count * 2 - replacementRange.length, length: 0)
        ]
        paste(replacement)
        try await wait("UIKit Paste did not edit both carets", attempts: 500) {
            buffer.text == multipleSource as String && text.text == multipleSource as String && buffer.multiRanges == carets
        }
        manager.undo()
        try await wait("UIKit multi-caret Paste Undo did not restore both selections", attempts: 500) {
            buffer.text == source && text.text == source && text.selectedRange == replacementRange && buffer.multiRanges == ranges
        }
        manager.redo()
        try await wait("UIKit multi-caret Paste Redo did not restore both carets", attempts: 500) {
            buffer.text == multipleSource as String && text.text == multipleSource as String && buffer.multiRanges == carets
        }
        manager.undo()
        try await wait("UIKit multi-caret Paste Undo did not restore saved text", attempts: 500) {
            buffer.text == source && text.text == source
        }

        let appendCaret = NSRange(location: sourceText.length, length: 0)
        text.selectedRange = appendCaret
        let insertion = "   \t"
        paste(insertion)
        try await wait("UIKit input did not reach the original source model",attempts:500) { buffer.text == source + insertion && buffer.dirty }
        XCTAssertEqual(text.text, source + insertion)
        XCTAssertTrue(manager.canUndo)
        manager.undo()
        try await wait("UIKit Paste Undo did not restore source", attempts: 500) {
            buffer.text == source && text.text == source && text.selectedRange == appendCaret
        }
        XCTAssertTrue(manager.canRedo)
        manager.redo()
        try await wait("UIKit Paste Redo did not restore input", attempts: 500) {
            buffer.text == source + insertion && text.text == source + insertion &&
            text.selectedRange.location == sourceText.length + insertion.utf16.count
        }
        mark("native-paste-history-passed")
        workspace.changes.open("cleanup",workspace:workspace)
        await workspace.changes.prepare(workspace)
        let plan=try XCTUnwrap(workspace.changes.plan,workspace.changes.notice)
        XCTAssertEqual(plan.patches.count,1)
        XCTAssertEqual(plan.patches.first?.before,source+insertion)
        XCTAssertEqual(plan.patches.first?.after,source)
        XCTAssertEqual(buffer.text,source+insertion,"Review must not apply or save source")
        try await wait("Cleanup review did not finish presenting",attempts:1500){host.presentedViewController?.viewIfLoaded?.window != nil && host.presentedViewController?.isBeingPresented == false}
        mark("cleanup-reviewed")
        workspace.changes.apply(workspace)
        try await wait("Guarded cleanup did not reach UIKit",attempts:500) { buffer.text==source && text.text==source && !buffer.dirty }
        workspace.changes.open("undo",workspace:workspace)
        try await wait("Coordinated cleanup Undo did not restore dirty input",attempts:500) { buffer.text==source+insertion && text.text==source+insertion && buffer.dirty }
        workspace.changes.open("redo",workspace:workspace)
        try await wait("Coordinated cleanup Redo did not restore source",attempts:500) { buffer.text==source && text.text==source && !buffer.dirty }
        workspace.changes.close(workspace)
        mark("coordinated-cleanup-history-passed")
        try await wait("Cleanup review did not finish dismissing",attempts:1500){host.presentedViewController == nil && host.transitionCoordinator == nil}
        let expectedHide=keyboard.hidden+(keyboard.visible ? 1:0)
        window.endEditing(true)
        text.resignFirstResponder()
        try await wait("UIKit keyboard did not finish hiding",attempts:1000){!text.isFirstResponder && !keyboard.visible && keyboard.hidden>=expectedHide}
        mark("keyboard-hidden event=\(keyboard.event) frame=\(String(describing: keyboard.frame))")
        text.selectedRange = NSRange(location: 0, length: 0)
        text.setContentOffset(.zero, animated: false)
        var stableFrame=CGRect.null
        var stableSafe=UIEdgeInsets.zero
        var stableHostSafe=UIEdgeInsets.zero
        var stableSamples=0
        for _ in 0..<250 {
            if text.isFirstResponder {window.endEditing(true);text.resignFirstResponder();stableSamples=0}
            host.view.layoutIfNeeded();window.layoutIfNeeded()
            let candidate=text.convert(text.bounds,to:window)
            if candidate==stableFrame && window.safeAreaInsets==stableSafe && host.view.safeAreaInsets==stableHostSafe && !text.isFirstResponder && !keyboard.visible && host.transitionCoordinator == nil {stableSamples+=1}else{stableSamples=0;stableFrame=candidate;stableSafe=window.safeAreaInsets;stableHostSafe=host.view.safeAreaInsets}
            if stableSamples>=20 {break}
            try await Task.sleep(for:.milliseconds(20))
        }
        mark("layout-stability samples=\(stableSamples) frame=\(String(describing: stableFrame)) safe=\(String(describing: window.safeAreaInsets)) hostSafe=\(String(describing: host.view.safeAreaInsets)) textSafe=\(String(describing: text.safeAreaInsets)) first=\(text.isFirstResponder) keyboard=\(keyboard.visible) event=\(keyboard.event)")
        XCTAssertGreaterThanOrEqual(stableSamples,20,"Capture geometry only after keyboard dismissal and stable UIKit layout")
        let selection = text.selectedRange
        let offset = text.contentOffset
        let geometry = text.convert(text.bounds, to: window)
        mark("geometry-before frame=\(String(describing: geometry)) bounds=\(String(describing: text.bounds)) rawFrame=\(String(describing: text.frame)) safe=\(String(describing: window.safeAreaInsets)) hostSafe=\(String(describing: host.view.safeAreaInsets)) textSafe=\(String(describing: text.safeAreaInsets)) scale=\(window.screen.scale) first=\(text.isFirstResponder) keyboard=\(keyboard.visible) event=\(keyboard.event)")
        let canUndo = manager.canUndo
        let canRedo = manager.canRedo
        let line = try XCTUnwrap(source.components(separatedBy: "\n").firstIndex { $0.contains("owned-ios-parity-stop") })
        let clock = ContinuousClock()
        var submitted: ContinuousClock.Instant?
        var preparation: Duration?, admission: Duration?
        debug.observeRequestForTest = { request in
            guard let op = request["op"] as? String else { return }
            if op == "start_test" { submitted = clock.now }
            mark("debug-request \(op)")
        }
        debug.observeEventForTest = { response in
            guard let event = response["event"] as? String else { return }
            if let submitted {
                if event == "test_preparing" { preparation = submitted.duration(to: clock.now) }
                if event == "started" { admission = submitted.duration(to: clock.now) }
            }
            mark("debug-event \(event)")
        }
        mark("debug-start")
        debug.toggle(buffer, line: line)
        await workspace.testSources.refresh(workspace)
        let facts = try XCTUnwrap(workspace.testSources.observation?.1)
        let candidate = try XCTUnwrap(facts.candidates.first { $0.name == "test_selected" })
        XCTAssertEqual(candidate.language, "rust")
        await workspace.testSources.debug(candidate, .nameFilter, workspace: workspace)
        try await wait("Selected Rust test did not pause") { debug.status == "paused" || debug.status == "failed" }
        let stoppedLine = try XCTUnwrap(debug.status == "paused" ? debug.pausedLine : nil, debug.message)
        XCTAssertEqual(stoppedLine, line)
        mark("debug-paused")
        debug.toggle(buffer, line: line)
        debug.step("continue")
        try await wait("Selected Rust test did not finish") { debug.status == "finished" || debug.status == "failed" }
        XCTAssertEqual(debug.status, "finished", debug.message)
        XCTAssertEqual(buffer.text, source)
        XCTAssertEqual(buffer.hash, originalHash)
        XCTAssertFalse(buffer.dirty)
        XCTAssertEqual(try XCTUnwrap(buffer.sourceEditorState?()).identity, identity)
        XCTAssertTrue(editor(host.view) === text)
        XCTAssertEqual(text.selectedRange, selection)
        XCTAssertEqual(text.contentOffset, offset)
        let finalGeometry=text.convert(text.bounds,to:window)
        let scale=window.screen.scale
        func pixels(_ frame:CGRect)->CGRect{CGRect(x:(frame.origin.x*scale).rounded(),y:(frame.origin.y*scale).rounded(),width:(frame.width*scale).rounded(),height:(frame.height*scale).rounded())}
        mark("geometry-after frame=\(String(describing: finalGeometry)) beforePixels=\(String(describing: pixels(geometry))) afterPixels=\(String(describing: pixels(finalGeometry))) bounds=\(String(describing: text.bounds)) rawFrame=\(String(describing: text.frame)) safe=\(String(describing: window.safeAreaInsets)) hostSafe=\(String(describing: host.view.safeAreaInsets)) textSafe=\(String(describing: text.safeAreaInsets)) first=\(text.isFirstResponder) keyboard=\(keyboard.visible) event=\(keyboard.event) exit=\(String(describing:workspace.testSources.debugRuns.first?.exit))")
        XCTAssertEqual(finalGeometry, geometry)
        XCTAssertEqual(manager.canUndo, canUndo)
        XCTAssertEqual(manager.canRedo, canRedo)
        let saved = try await workspace.engine!.file(file)
        XCTAssertEqual(saved.content, source)
        let listing = try await workspace.engine!.files()
        XCTAssertNil(find("wrong-ios-sibling-ran", listing.tree))
        XCTAssertEqual(workspace.testSources.debugRuns.count, 1)
        XCTAssertEqual(workspace.testSources.debugRuns.first?.exit,0,"A finished debugger must retain the actual successful process exit")
        if ProcessInfo.processInfo.environment["HICKORY_IOS_PARITY_SLOW_DEBUG"] == "1" {
            let early = try XCTUnwrap(preparation, "The engine must acknowledge preparation within the initial lease")
            let late = try XCTUnwrap(admission, "Debug must still bind the selected saved source")
            XCTAssertLessThan(early, .seconds(30))
            XCTAssertGreaterThan(late, .seconds(30))
            mark("slow-debug-admission-passed preparation=\(early) start=\(late)")
        }
        mark("completed")
    }
}

// Keep the actual UIKit widget, tab layout and adapter connections mounted for
// the complete workflow, including presentations and source retargeting.
@MainActor private final class MountedIOSWorkspace {
    let workspace: Workspace
    let host: UIHostingController<WorkspaceView>
    let window: UIWindow
    private weak var previous: UIWindow?

    convenience init(marker: String, expected: String, path: String,
                     beforeMount: (DocumentBuffer) -> Void = { _ in }) async throws {
        let origin = try XCTUnwrap(ProcessInfo.processInfo.environment["HICKORY_IOS_PARITY_ORIGIN"], "Use the owned iOS fixture")
        let workspace = Workspace()
        workspace.address = origin
        guard await workspace.connect() else { throw EngineError(message: workspace.status) }
        let engine = try XCTUnwrap(workspace.engine)
        let ownership = try await engine.file(FileNode(name: marker, path: marker, dir: false))
        guard ownership.content == expected else { throw EngineError(message: "Refuse an unrelated workspace") }
        let file = try XCTUnwrap(Self.file(path, in: workspace.rootFiles))
        let buffer = try await workspace.loadBuffer(file)
        beforeMount(buffer)
        workspace.showSource(path)
        try self.init(workspace: workspace)
    }

    init(workspace: Workspace, launchFile: String? = nil) throws {
        let scene = try XCTUnwrap(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        previous = scene.windows.first { $0.isKeyWindow }
        self.workspace = workspace
        host = UIHostingController(rootView: WorkspaceView(workspace: workspace, launchFile: launchFile))
        window = UIWindow(windowScene: scene)
        window.frame = scene.coordinateSpace.bounds
        window.windowLevel = UIWindow.Level(rawValue: UIWindow.Level.normal.rawValue + 1)
        window.rootViewController = host
        window.makeKeyAndVisible()
    }

    static func file(_ path: String, in nodes: [FileNode]) -> FileNode? {
        for node in nodes {
            if exactUTF8(node.path, path) { return node }
            if let child = file(path, in: node.children ?? []) { return child }
        }
        return nil
    }

    func view<V: UIView>(_ type: V.Type, matching: (V) -> Bool) -> V? {
        func visit(_ view: UIView) -> V? {
            if let typed = view as? V, matching(typed) { return typed }
            for child in view.subviews {
                if let found = visit(child) { return found }
            }
            return nil
        }
        return visit(window)
    }

    func wait(_ message: String, details: (() -> String)? = nil, until: () -> Bool) async throws {
        let clock = ContinuousClock(), deadline = clock.now + .seconds(45)
        while clock.now < deadline {
            host.view.layoutIfNeeded()
            if until() { return }
            try await Task.sleep(for: .milliseconds(50))
        }
        let detail = [message, workspace.status, details?()].compactMap { $0 }.joined(separator: " · ")
        XCTFail(detail)
        throw EngineError(message: detail)
    }

    func editor(_ buffer: DocumentBuffer, alternativeLabel: String? = nil) async throws -> UITextView {
        var native: UITextView?
        try await wait("Editor did not mount for " + buffer.file.path) {
            native = view(UITextView.self) { editor in
                exactUTF8(editor.accessibilityLabel, buffer.file.path) ||
                    alternativeLabel.map { exactUTF8(editor.accessibilityLabel, $0) } == true
            }
            return native != nil && buffer.sourceEditorState?()?.attached == true
        }
        return try XCTUnwrap(native)
    }

    func command(_ id: String) throws {
        let command = try XCTUnwrap(workspace.commands().first { $0.id == id }, id)
        XCTAssertNil(command.reason)
        command.run()
    }

    func paste(_ source: String, into text: UITextView) {
        XCTAssertTrue(text.becomeFirstResponder())
        text.selectedRange = NSRange(location: text.text.utf16.count, length: 0)
        let destination: UIPasteConfigurationSupporting = text
        destination.paste?(itemProviders: [NSItemProvider(object: source as NSString)])
    }

    func close() {
        workspace.debugger?.close()
        workspace.coverage.stop()
        workspace.editorRecovery.close()
        workspace.sourceTestIndex?.stop()
        for buffer in workspace.buffers.values { buffer.language?.close() }
        window.isHidden = true
        window.rootViewController = nil
        previous?.makeKey()
    }
}

// Reuse the browser and macOS provider profiles in a mounted iOS workspace.
// Ask the responder for its active key command and send that command through
// UIKit. The provider receipt separately proves which child owned the offer.
// On a missing popup, retain the language status and native caret to distinguish
// an empty reply from a lost responder or a detached caret.
// The cross-file fixture keeps the assembling entry loaded in the workspace
// while the mounted input remains on the contributing Markdown file.
extension UIKitParityAcceptanceTests {
    private struct RoutedCall: Decodable {
        let first: String
        let second: String
        let typed: String
    }

    private struct RoutedCompletionCase: Decodable {
        let path: String
        let source: String
        let label: String
        let prefix: String
        let trigger: String
        let anchor: Int
        let alternateLabels: [String]?
        let projectPath: String?
        let callParameters: RoutedCall?
        let fence: String?
    }

    func testMountedRoutedCompletionKeys() async throws {
        let environment = ProcessInfo.processInfo.environment
        let profiles = try XCTUnwrap(environment["HICKORY_IOS_ROUTED_PROFILES"])
        let cases = try JSONDecoder().decode([String: RoutedCompletionCase].self, from: Data(profiles.utf8))
        let first = try XCTUnwrap(cases.keys.sorted().first.flatMap { cases[$0] })
        let rust = environment["HICKORY_IOS_ROUTED_RUST"] == "1"
        let mounted = try await MountedIOSWorkspace(marker: ".hickory-routed-completion-fixture",
                                                    expected: "owned-routed-completion-v1\n", path: first.path)
        defer { mounted.close() }
        let engine = try XCTUnwrap(mounted.workspace.engine)
        for language in cases.keys.sorted() {
            let fixture = try XCTUnwrap(cases[language])
            if let project = fixture.projectPath {
                let entry = try XCTUnwrap(MountedIOSWorkspace.file(project, in: mounted.workspace.rootFiles))
                _ = try await mounted.workspace.loadBuffer(entry)
            }
            let file = try XCTUnwrap(MountedIOSWorkspace.file(fixture.path, in: mounted.workspace.rootFiles))
            let buffer = try await mounted.workspace.loadBuffer(file)
            #if HICKORY_IOS_RUST_EDITOR && canImport(HickoryRustEditor)
            buffer.usesMobileRustEditor = rust
            #else
            XCTAssertFalse(rust, "The Rust-backed iOS editor was not built.")
            #endif
            XCTAssertEqual(buffer.text, fixture.source, language)
            mounted.workspace.showSource(file.path)
            let editor = try await mounted.editor(buffer)
            #if HICKORY_IOS_RUST_EDITOR && canImport(HickoryRustEditor)
            XCTAssertEqual(buffer.mobileRustEditor?.surface.editor === editor, rust, language)
            #endif
            XCTAssertTrue(editor.becomeFirstResponder(), language)
            let service = try XCTUnwrap(buffer.language, language)
            try await mounted.wait(language + " provider or input did not attach") {
                !service.completionTriggers.isEmpty && buffer.mobileCompletionKeyAvailable != nil &&
                    buffer.mobileCaretFrame?() != nil
            }
            let identity = try XCTUnwrap(buffer.sourceEditorState?()?.identity)
            let from = fixture.anchor - fixture.trigger.utf16.count
            let end = fixture.anchor + fixture.label.utf16.count
            let replacement = NSRange(location: from, length: end - from)
            XCTAssertTrue(buffer.applySourceEdits?([NativeSourceEdit(range: replacement, text: "")], fixture.source) == true)
            let startCaret = NSRange(location: from, length: 0)
            XCTAssertTrue(buffer.selectSourceRange?(startCaret, buffer.text) == true)
            try await mounted.wait(language + " seed selection did not reach the editor") {
                buffer.sourceEditorState?()?.selection == startCaret
            }
            // Let SwiftUI retain the collapsed initial input as its prior revision.
            try await Task.sleep(for: .milliseconds(85))
            // The fixture deletion can run before the hosted window takes key focus.
            // Establish the same responder and selection before the actual typing.
            try await mounted.wait(language + " seeded editor did not take focus") {
                guard editor.window === mounted.window, buffer.sourceEditorState?()?.identity == identity,
                      buffer.sourceEditorState?()?.selection == startCaret else { return false }
                if !mounted.window.isKeyWindow { mounted.window.makeKey() }
                if !editor.isFirstResponder { _ = editor.becomeFirstResponder() }
                return editor.isFirstResponder && buffer.mobileCaretFrame?() != nil
            }
            if !fixture.trigger.isEmpty {
                editor.insertText(fixture.trigger)
                try await mounted.wait(language + " trigger did not open the popup", details: {
                    let caretFrame = String(describing: buffer.mobileCaretFrame?())
                    return "\(service.caretCompletionMessage), focus=\(editor.isFirstResponder), "
                        + "selection=\(editor.selectedRange), caret=\(caretFrame)"
                }) {
                    buffer.mobileCompletionKeyAvailable?() == true
                }
            }
            editor.insertText(fixture.prefix)
            if fixture.trigger.isEmpty { try mounted.command("editor.complete") }
            let typed = (fixture.source as NSString).replacingCharacters(
                in: NSRange(location: fixture.anchor, length: fixture.label.utf16.count), with: fixture.prefix)
            let prefixCaret = NSRange(location: fixture.anchor + fixture.prefix.utf16.count, length: 0)
            try await mounted.wait(language + " popup did not update for the exact prefix") {
                buffer.text == typed && buffer.sourceEditorState?()?.selection == prefixCaret &&
                    buffer.mobileCompletionKeyAvailable?() == true
            }
            let frame = editor.frame, scroll = editor.contentOffset
            if let alternateLabels = fixture.alternateLabels {
                func invokePopupKey(_ input: String, title: String) throws {
                    let command = try XCTUnwrap(editor.keyCommands?.first {
                        $0.input == input && $0.discoverabilityTitle == title && $0.modifierFlags.isEmpty
                    })
                    XCTAssertTrue(command.wantsPriorityOverSystemBehavior)
                    _ = editor.perform(command.action, with: command)
                    XCTAssertEqual(buffer.text, typed)
                    XCTAssertEqual(buffer.sourceEditorState?()?.selection, prefixCaret)
                    XCTAssertTrue(editor.isFirstResponder)
                    XCTAssertEqual(editor.frame, frame)
                    XCTAssertEqual(editor.contentOffset, scroll)
                }
                func capture(_ name: String) async throws {
                    try await Task.sleep(for: .milliseconds(180))
                    let bounds = mounted.window.bounds
                    let image = UIGraphicsImageRenderer(bounds: bounds).image { _ in
                        _ = mounted.window.drawHierarchy(in: bounds, afterScreenUpdates: true)
                    }
                    let attachment = XCTAttachment(image: image)
                    attachment.name = name
                    attachment.lifetime = .keepAlways
                    add(attachment)
                }
                try invokePopupKey(UIKeyCommand.inputDownArrow, title: "Next completion")
                try invokePopupKey(UIKeyCommand.inputUpArrow, title: "Previous completion")
                try await capture("Completion first row")
                try invokePopupKey(UIKeyCommand.inputEscape, title: "Dismiss completions")
                XCTAssertFalse(editor.keyCommands?.contains { $0.discoverabilityTitle == "Next completion" } == true)
                XCTAssertFalse(editor.keyCommands?.contains { $0.discoverabilityTitle == "Accept completion" } == true)
                try mounted.command("editor.complete")
                try await mounted.wait("Explicit completion did not reopen the list") {
                    buffer.mobileCompletionKeyAvailable?() == true
                }
                let release = try XCTUnwrap(environment["HICKORY_IOS_COMPLETION_GATE"].flatMap(URL.init(string:)))
                func waitForDocumentation(_ phase: String) async throws {
                    let clock = ContinuousClock(), deadline = clock.now + .seconds(5)
                    while clock.now < deadline {
                        let (_, response) = try await URLSession.shared.data(from: release.appendingPathComponent(phase))
                        if (response as? HTTPURLResponse)?.statusCode == 204 { return }
                        try await Task.sleep(for: .milliseconds(50))
                    }
                    throw EngineError(message: "The provider did not reach documentation phase \(phase).")
                }
                try invokePopupKey(UIKeyCommand.inputDownArrow, title: "Next completion")
                try await waitForDocumentation("held")
                for _ in alternateLabels.dropFirst() {
                    try invokePopupKey(UIKeyCommand.inputDownArrow, title: "Next completion")
                }
                try await waitForDocumentation("selected")
                try await capture("Completion selected row")
                var releaseRequest = URLRequest(url: release)
                releaseRequest.httpMethod = "POST"
                let (_, response) = try await URLSession.shared.data(for: releaseRequest)
                XCTAssertEqual((response as? HTTPURLResponse)?.statusCode, 204)
                try await waitForDocumentation("finished")
                try await capture("Completion after late reply")
            }
            let input = fixture.trigger.isEmpty ? "\r" : "\t"
            let key = try XCTUnwrap(editor.keyCommands?.first {
                $0.input == input && $0.discoverabilityTitle == "Accept completion" && $0.modifierFlags.isEmpty
            }, language)
            XCTAssertTrue(key.wantsPriorityOverSystemBehavior, language)
            _ = editor.perform(key.action, with: key)
            let acceptedCaret = NSRange(location: end, length: 0)
            do {
                try await mounted.wait(language + " native key did not accept its offer") {
                    buffer.text == fixture.source && buffer.sourceEditorState?()?.selection == acceptedCaret
                }
            } catch {
                XCTFail("\(language) after key: \(String(reflecting: buffer.text)) · \(service.completionNotice)")
                throw error
            }
            let afterTab = editor.contentOffset
            XCTAssertTrue(buffer.undoSource?() == true, language)
            XCTAssertEqual(buffer.text, typed, language)
            XCTAssertEqual(buffer.sourceEditorState?()?.selection, prefixCaret, language)
            let afterUndo = editor.contentOffset
            XCTAssertTrue(buffer.redoSource?() == true, language)
            XCTAssertEqual(buffer.text, fixture.source, language)
            XCTAssertEqual(buffer.sourceEditorState?()?.selection, acceptedCaret, language)
            XCTAssertEqual(buffer.sourceEditorState?()?.identity, identity, language)
            XCTAssertEqual(editor.frame, frame, language)
            XCTAssertEqual(editor.contentOffset, scroll, "\(language): after Tab \(afterTab), after Undo \(afterUndo)")
            XCTAssertTrue(editor.isFirstResponder, language)
            let saved = try await engine.file(file)
            XCTAssertEqual(saved.content, fixture.source, language)
            XCTAssertFalse(editor.keyCommands?.contains { $0.discoverabilityTitle == "Accept completion" } == true)
            var evidence: [String: Any] = ["language": language, "key": input == "\t" ? "Tab" : "Return",
                "rust": rust, "typed": typed, "accepted": buffer.text, "selection": [end, end],
                "screen": [frame.width, frame.height], "scroll": [scroll.x, scroll.y]]
            let installedCall = fixture.fence.map { _ in
                RoutedCall(first: "amount: int", second: "currency: str", typed: "1, ")
            }
            if let call = fixture.callParameters ?? installedCall {
                let member = NSRange(location: fixture.anchor, length: fixture.label.utf16.count)
                func select(_ range: NSRange) async throws {
                    XCTAssertTrue(buffer.selectSourceRange?(range, buffer.text) == true)
                    try await mounted.wait("The selected call caret did not reach the mounted editor") {
                        buffer.sourceEditorState?()?.selection == range
                    }
                }
                let opening = "checkout("
                try await select(member)
                editor.insertText(opening)
                let firstDraft = (fixture.source as NSString).replacingCharacters(in: member, with: opening)
                let pairedDraft = (fixture.source as NSString).replacingCharacters(in: member, with: opening + ")")
                try await mounted.wait("Opening the call did not update the contributor") {
                    buffer.text == firstDraft || buffer.text == pairedDraft
                }
                let closer = buffer.text == pairedDraft ? ")" : ""
                func readCall(_ typed: String, parameter: String) async throws -> [String: Any] {
                    let draft = (fixture.source as NSString).replacingCharacters(in: member, with: typed + closer)
                    let caret = fixture.anchor + typed.utf16.count
                    try await mounted.wait("The mounted hint did not emphasize " + parameter) {
                        mounted.view(UILabel.self) {
                            $0.accessibilityIdentifier == "caret-parameter-hint" &&
                            $0.accessibilityValue == parameter && $0.window === mounted.window
                        } != nil
                    }
                    XCTAssertEqual(buffer.text, draft)
                    XCTAssertEqual(buffer.sourceEditorState?()?.selection, NSRange(location: caret, length: 0))
                    XCTAssertEqual(buffer.sourceEditorState?()?.identity, identity)
                    XCTAssertEqual(editor.frame, frame)
                    XCTAssertEqual(editor.contentOffset, scroll)
                    XCTAssertTrue(editor.isFirstResponder)
                    return ["source": draft, "selection": [caret, caret], "activeParameter": parameter]
                }
                var signatures = [try await readCall(opening, parameter: call.first)]
                editor.insertText(call.typed)
                let second = opening + call.typed
                signatures.append(try await readCall(second, parameter: call.second))
                if fixture.callParameters != nil {
                    let gate = try XCTUnwrap(environment["HICKORY_IOS_COMPLETION_GATE"].flatMap(URL.init(string:)))
                    func post(_ phase: String) async throws {
                        var request = URLRequest(url: gate.appendingPathComponent(phase))
                        request.httpMethod = "POST"
                        let (_, response) = try await URLSession.shared.data(for: request)
                        XCTAssertEqual((response as? HTTPURLResponse)?.statusCode, 204)
                    }
                    func waitForProvider(_ phase: String) async throws {
                        for _ in 0..<120 {
                            let (_, response) = try await URLSession.shared.data(from: gate.appendingPathComponent(phase))
                            if (response as? HTTPURLResponse)?.statusCode == 204 { return }
                            try await Task.sleep(for: .milliseconds(50))
                        }
                        throw EngineError(message: "The provider did not reach \(phase).")
                    }
                    try await post("signature-armed")
                    try await select(NSRange(location: fixture.anchor + opening.utf16.count, length: 0))
                    try mounted.command("editor.signature")
                    try await waitForProvider("signature-held")
                    try await select(NSRange(location: fixture.anchor + second.utf16.count, length: 0))
                    editor.insertText("2")
                    let changed = second + "2"
                    _ = try await readCall(changed, parameter: call.second)
                    try await post("signature")
                    try await waitForProvider("signature-returned")
                    try await Task.sleep(for: .milliseconds(180))
                    let current = mounted.view(UILabel.self) { $0.accessibilityIdentifier == "caret-parameter-hint" }
                    XCTAssertEqual(current?.accessibilityValue, call.second, "The late reply changed the highlighted argument.")
                    signatures.append(try await readCall(changed, parameter: call.second))
                    evidence["staleSignatureRetired"] = true
                }
                for signature in signatures {
                    let bytes = try JSONSerialization.data(withJSONObject: signature, options: [.sortedKeys])
                    NSLog("HickoryUIKitParity routed-signature %@", String(decoding: bytes, as: UTF8.self))
                }
            }
            let bytes = try JSONSerialization.data(withJSONObject: evidence, options: [.sortedKeys])
            NSLog("HickoryUIKitParity routed-completion %@", String(decoding: bytes, as: UTF8.self))
            mounted.workspace.close(nativeSourceTab(file.path))
        }
        NSLog("HickoryUIKitParity routed-completions-passed")
    }
}

// Use the hosted workspace and its normal Edit commands on both iOS editor
// variants. The controlled response isolates mounting and range adoption
// from the parser, which has its own engine and coordinate witnesses.
private final class UIKitSyntaxSelectionResponse: URLProtocol {
    static let source = "Notes 🧪\r\n\r\n  ```python\r\n  total = combine(alpha, beta)\r\n  ```\r\n"
    static let path = "total.md"

    override class func canInit(with request: URLRequest) -> Bool { request.url?.host == "uikit-selection.invalid" }
    override class func canonicalRequest(for request: URLRequest) -> URLRequest { request }
    override func startLoading() {
        guard let url = request.url else { return }
        let range = (Self.source as NSString).range(of: "(alpha, beta)")
        let node = "{\"from\":\(range.location),\"to\":\(NSMaxRange(range))}"
        let body = "{\"range\":\(node),\"ranges\":[\(node),\(node)]}"
        let status = url.path == "/api/structure/selection" && request.httpMethod == "POST" ? 200 : 404
        guard let response = HTTPURLResponse(url: url, statusCode: status, httpVersion: nil, headerFields: nil) else { return }
        client?.urlProtocol(self, didReceive: response, cacheStoragePolicy: .notAllowed)
        client?.urlProtocol(self, didLoad: Data(body.utf8))
        client?.urlProtocolDidFinishLoading(self)
    }
    override func stopLoading() {}
}

extension UIKitParityAcceptanceTests {
    func testMountedUIKitSyntaxSelectionRetracesFencedCode() {
        verifyMountedSyntaxSelection(composer: false)
    }

    func testMountedUIKitAgentComposerRetracesFencedCode() {
        verifyMountedSyntaxSelection(composer: true)
    }

    func testMountedUIKitAgentComposerTypesAndDeletesDelimiterPairs() {
        let finished = expectation(description: "Mounted delimiter pair workflow finished")
        let run = Task { @MainActor in
            defer { finished.fulfill() }
            do {
                let source = "Notes 🧪\r\n\r\n```python\r\n  call\r\n  # note\r\n```\r\n"
                let workspace = Workspace()
                workspace.openConversation()
                let conversation = try XCTUnwrap(workspace.agentSession(workspace.activeTab))
                conversation.prompt = source
                let buffer = conversation.draft
                let configuration = URLSessionConfiguration.ephemeral
                configuration.protocolClasses = [UIKitSyntaxSelectionResponse.self]
                workspace.engine = try Engine(address: "https://uikit-pairs.invalid", session: URLSession(configuration: configuration))
                let mounted = try MountedIOSWorkspace(workspace: workspace)
                defer { mounted.close() }
                let editor = try await mounted.editor(buffer, alternativeLabel: "Message")
                XCTAssertTrue(editor.becomeFirstResponder())
                let word = (source as NSString).range(of: "call")
                let caret = NSRange(location: NSMaxRange(word), length: 0)
                XCTAssertTrue(buffer.selectSourceKeepingPresentation?(caret, source) == true)

                editor.insertText("(")
                let paired = source.replacingOccurrences(of: "call", with: "call()")
                XCTAssertTrue(exactUTF8(buffer.text, paired))
                XCTAssertEqual(editor.selectedRange, NSRange(location: caret.location + 1, length: 0))
                XCTAssertTrue(buffer.undoSource?() == true)
                XCTAssertTrue(exactUTF8(buffer.text, source))
                XCTAssertEqual(editor.selectedRange, caret)
                editor.insertText("(")
                editor.deleteBackward()
                XCTAssertTrue(exactUTF8(buffer.text, source))
                XCTAssertEqual(editor.selectedRange, caret)

                editor.insertText("(")
                editor.insertText("y")
                editor.deleteBackward()
                XCTAssertTrue(exactUTF8(buffer.text, paired))
                editor.insertText("x")
                editor.insertText(")")
                XCTAssertTrue(exactUTF8(buffer.text, source.replacingOccurrences(of: "call", with: "call(x)")))
                XCTAssertEqual(editor.selectedRange, NSRange(location: caret.location + 3, length: 0))
                let comment = (buffer.text as NSString).range(of: "# note")
                XCTAssertTrue(buffer.selectSourceKeepingPresentation?(NSRange(location: NSMaxRange(comment), length: 0), buffer.text) == true)
                editor.insertText("\"")
                XCTAssertTrue(buffer.text.contains("# note\"\r\n"))
                let call = (buffer.text as NSString).range(of: "call(x)")
                let start = NSRange(location: NSMaxRange(call), length: 0)
                XCTAssertTrue(buffer.selectSourceKeepingPresentation?(start, buffer.text) == true)
                editor.setMarkedText("(", selectedRange: NSRange(location: 1, length: 0))
                XCTAssertNotNil(editor.markedTextRange)
                XCTAssertTrue(editor.text.contains("call(x)(\r\n"))
                editor.unmarkText()
                XCTAssertTrue(buffer.text.contains("call(x)(\r\n"))
            } catch {
                XCTFail("Mounted delimiter pair workflow failed: \(error)")
            }
        }
        wait(for: [finished], timeout: 105)
        run.cancel()
    }

    func testMountedUIKitAgentComposerTogglesFencedLineComments() {
        let finished = expectation(description: "Mounted line comment workflow finished")
        let run = Task { @MainActor in
            defer { finished.fulfill() }
            do {
                let css = "\r\n```css\r\n#probe { color: purple; }\r\n```\r\n"
                let source = "Notes 🧪\r\n```python\r\n  first()\r\n\r\n  second()\r\n```\r\n" + css
                let commented = "Notes 🧪\r\n```python\r\n  # first()\r\n\r\n  # second()\r\n```\r\n" + css
                let workspace = Workspace()
                workspace.openConversation()
                let conversation = try XCTUnwrap(workspace.agentSession(workspace.activeTab))
                conversation.prompt = source
                let buffer = conversation.draft
                let configuration = URLSessionConfiguration.ephemeral
                configuration.protocolClasses = [UIKitSyntaxSelectionResponse.self]
                let session = URLSession(configuration: configuration)
                workspace.engine = try Engine(address: "http://uikit-comments.invalid", session: session)
                let mounted = try MountedIOSWorkspace(workspace: workspace)
                defer { mounted.close() }
                _ = try await mounted.editor(buffer, alternativeLabel: "Message")
                let selected = (source as NSString).range(of: "rst()\r\n\r\n  second()\r\n", options: .literal)
                XCTAssertTrue(buffer.selectSourceKeepingPresentation?(selected, source) == true)
                try mounted.command("editor.toggleLineComment")
                try await mounted.wait("Toggle Line Comment did not update the Agent draft") {
                    exactUTF8(buffer.text, commented)
                }
                XCTAssertEqual(buffer.sourceEditorState?()?.selection,
                               NSRange(location: selected.location + 2, length: selected.length + 2))
                try mounted.command("editor.toggleLineComment")
                XCTAssertTrue(exactUTF8(buffer.text, source))
                XCTAssertEqual(buffer.sourceEditorState?()?.selection, selected)

                let cssSelection = (source as NSString).range(of: "color")
                XCTAssertTrue(buffer.selectSourceKeepingPresentation?(cssSelection, source) == true)
                try mounted.command("editor.toggleLineComment")
                XCTAssertTrue(exactUTF8(buffer.text, source))
                XCTAssertEqual(buffer.sourceEditorState?()?.selection, cssSelection)
            } catch {
                XCTFail("Mounted line comment workflow failed: \(error)")
            }
        }
        wait(for: [finished], timeout: 105)
        run.cancel()
    }

    private func verifyMountedSyntaxSelection(composer: Bool) {
        let finished = expectation(description: "Mounted selection workflow finished")
        let run = Task { @MainActor in
            defer { finished.fulfill() }
            do { try await replayMountedSyntaxSelection(composer: composer) }
            catch { XCTFail("Mounted selection workflow failed: \(error)") }
        }
        wait(for: [finished], timeout: 105)
        run.cancel()
    }

    private func replayMountedSyntaxSelection(composer: Bool) async throws {
        #if HICKORY_IOS_RUST_EDITOR && canImport(HickoryRustEditor)
        let variants = composer ? [false] : [false, true]
        #else
        let variants = [false]
        #endif
        let configuration = URLSessionConfiguration.ephemeral
        configuration.protocolClasses = [UIKitSyntaxSelectionResponse.self]
        let session = URLSession(configuration: configuration)
        // Optional workspace reads can finish after a host closes. Leave the
        // controlled transport alive while the next host mounts.
        for rust in variants {
            let path = UIKitSyntaxSelectionResponse.path, source = UIKitSyntaxSelectionResponse.source
            let file = FileNode(name: path, path: path, dir: false)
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
                buffer = DocumentBuffer(file: file, text: FileText(path: path, content: source, hash: "saved"))
                workspace.rootFiles = [file]
                workspace.buffers[path] = buffer
                workspace.showSource(path)
            }
            let dirty = buffer.dirty
            #if HICKORY_IOS_RUST_EDITOR && canImport(HickoryRustEditor)
            buffer.usesMobileRustEditor = rust
            #endif
            workspace.engine = try Engine(address: "http://uikit-selection.invalid", session: session)
            let mounted = try MountedIOSWorkspace(workspace: workspace)
            defer { mounted.close() }
            let editor = try await mounted.editor(buffer, alternativeLabel: composer ? "Message" : nil)
            #if HICKORY_IOS_RUST_EDITOR && canImport(HickoryRustEditor)
            XCTAssertEqual(buffer.mobileRustEditor != nil, rust)
            #endif
            let identity = try XCTUnwrap(buffer.sourceEditorState?()).identity
            let word = (source as NSString).range(of: "alpha")
            let arguments = (source as NSString).range(of: "(alpha, beta)")
            XCTAssertTrue(buffer.selectSourceKeepingPresentation?(word, source) == true)
            try mounted.command("editor.expandSelection")
            try await mounted.wait("Syntax selection did not grow in the mounted iOS editor") {
                buffer.sourceEditorState?()?.selection == arguments
            }
            try mounted.command("editor.shrinkSelection")
            XCTAssertEqual(buffer.sourceEditorState?()?.selection, word)

            let beta = (source as NSString).range(of: "beta")
            XCTAssertTrue(buffer.selectMultiple([word, beta], source: source, revealStructure: false))
            try await mounted.wait("The secondary selection did not paint") { !buffer.multiRects.isEmpty }
            try mounted.command("editor.expandSelection")
            try await mounted.wait("The two syntax selections did not combine") {
                buffer.sourceEditorState?()?.selection == arguments && buffer.multiRanges.isEmpty
            }
            try mounted.command("editor.shrinkSelection")
            XCTAssertEqual(buffer.multiRanges, [word, beta])
            XCTAssertEqual(buffer.sourceEditorState?()?.selection, word)
            try await mounted.wait("The restored secondary selection did not paint") { !buffer.multiRects.isEmpty }
            XCTAssertEqual(buffer.sourceEditorState?()?.identity, identity)
            XCTAssertTrue(mounted.view(UITextView.self) { $0 === editor } === editor)
            XCTAssertTrue(exactUTF8(buffer.text, source))
            XCTAssertEqual(buffer.dirty, dirty)
            NSLog("HickoryUIKitParity syntax-selection %@", composer ? "Agent composer" : rust ? "Rust-backed" : "UIKit")
        }
    }
}

private final class UIKitRefreshResponse: URLProtocol {
    static let path = "Export.kt"
    static let workspaceID = String(repeating: "a", count: 32)
    static let original = "package journal\n\nfun export() = Unit\n"
    static let prefix = "// External line\n"
    static let changed = prefix + original

    override class func canInit(with request: URLRequest) -> Bool { request.url?.host == "uikit-refresh.invalid" }
    override class func canonicalRequest(for request: URLRequest) -> URLRequest { request }
    override func startLoading() {
        guard let url = request.url else { return }
        let body: [String: Any]
        let status: Int
        switch url.path {
        case "/api/files":
            body = ["root": "owned", "root_path": "/owned", "workspace_id": Self.workspaceID,
                    "tree": [["name": Self.path, "path": Self.path, "dir": false]]]
            status = 200
        case "/api/file":
            body = ["path": Self.path, "content": Self.changed, "hash": "new", "save_guard": "new"]
            status = 200
        default:
            body = ["error": "Optional capability unavailable in the refresh fixture"]
            status = 404
        }
        do {
            let data = try JSONSerialization.data(withJSONObject: body)
            let response = try XCTUnwrap(HTTPURLResponse(url: url, statusCode: status, httpVersion: nil, headerFields: nil))
            client?.urlProtocol(self, didReceive: response, cacheStoragePolicy: .notAllowed)
            client?.urlProtocol(self, didLoad: data)
            client?.urlProtocolDidFinishLoading(self)
        } catch {
            client?.urlProtocol(self, didFailWithError: error)
        }
    }
    override func stopLoading() {}
}

extension UIKitParityAcceptanceTests {
    func testMountedSavedRefreshKeepsCaretAndTemplateStatus() async throws {
        let configuration = URLSessionConfiguration.ephemeral
        configuration.protocolClasses = [UIKitRefreshResponse.self]
        let session = URLSession(configuration: configuration)
        defer { session.invalidateAndCancel() }
        let workspace = Workspace()
        let path = UIKitRefreshResponse.path
        let file = FileNode(name: path, path: path, dir: false)
        let source = FileText(path: path, content: UIKitRefreshResponse.original, hash: "old", save_guard: "old")
        let buffer = DocumentBuffer(file: file, text: source)
        workspace.engine = try Engine(address: "http://uikit-refresh.invalid", session: session)
        workspace.sourceRootAddress = "/owned"
        workspace.sourceWorkspaceID = UIKitRefreshResponse.workspaceID
        workspace.rootFiles = [file]
        workspace.buffers[path] = buffer
        workspace.showSource(path)
        let mounted = try MountedIOSWorkspace(workspace: workspace)
        defer { mounted.close() }
        let editor = try await mounted.editor(buffer)
        let initial = NSRange(location: 0, length: 0)
        XCTAssertEqual(editor.selectedRange, initial)
        XCTAssertTrue(buffer.snippets.notice.isEmpty)

        try mounted.command("file.refresh")
        try await mounted.wait("The saved source did not reload") {
            buffer.base == UIKitRefreshResponse.changed && editor.text == UIKitRefreshResponse.changed
        }
        let expected = NSRange(location: UIKitRefreshResponse.prefix.utf16.count, length: 0)
        XCTAssertEqual(editor.selectedRange, expected)
        XCTAssertEqual(buffer.selection, expected)
        XCTAssertFalse(buffer.dirty)
        XCTAssertTrue(buffer.snippets.notice.isEmpty)
    }

    func testMountedSearchProblemsAndCollectedTests() async throws {
        let mounted = try await MountedIOSWorkspace(marker: ".hickory-ios-workspace", expected: "owned-workspace-v1\n", path: "app.py")
        defer { mounted.close() }
        let workspace = mounted.workspace, engine = try XCTUnwrap(workspace.engine)
        let app = try XCTUnwrap(workspace.currentBuffer)
        let editor = try await mounted.editor(app)
        let identity = try XCTUnwrap(app.sourceEditorState?()).identity
        let source = app.text
        editor.selectedRange = NSRange(location: 2, length: 0)
        let appSelection = editor.selectedRange

        try mounted.command("workspace.find")
        workspace.search.query = "owned_problem_two"
        await workspace.search.run(engine)
        let hit = try XCTUnwrap(workspace.search.result?.hits.first)
        XCTAssertEqual(hit.path, "diagnostics.c")
        await workspace.openSearchHit(hit)
        let diagnostics = try XCTUnwrap(workspace.currentBuffer)
        XCTAssertEqual(diagnostics.file.path, "diagnostics.c")
        let diagnosticEditor = try await mounted.editor(diagnostics)
        let hitOffset = try XCTUnwrap(languageOffset(diagnostics.text, ["line": hit.line - 1, "character": try XCTUnwrap(hit.character)]))
        XCTAssertEqual(diagnosticEditor.selectedRange.location, hitOffset)
        await workspace.navigateHistory(-1)
        XCTAssertTrue(workspace.currentBuffer === app)
        let returned = try await mounted.editor(app)
        XCTAssertTrue(returned === editor)
        XCTAssertEqual(returned.selectedRange, appSelection)
        await workspace.navigateHistory(1)
        XCTAssertTrue(workspace.currentBuffer === diagnostics)

        try await mounted.wait("clangd did not report current source positions") {
            workspace.problems.filter { $0.path == "diagnostics.c" && $0.current }.count >= 2
        }
        let positions = workspace.problems.filter { $0.path == "diagnostics.c" && $0.current }
        let first = try XCTUnwrap(positions.first)
        try mounted.command("workspace.problems")
        await workspace.openProblem(first)
        let target = try XCTUnwrap(first.location)
        let offset = try XCTUnwrap(languageOffset(diagnostics.text, ["line": target.line, "character": target.character]))
        try await mounted.wait("Diagnostic did not reveal exact source") { diagnosticEditor.selectedRange.location == offset }
        await workspace.navigateProblem(1)
        let next = diagnosticEditor.selectedRange
        XCTAssertNotEqual(next.location, offset)
        await workspace.navigateProblem(-1)
        XCTAssertEqual(diagnosticEditor.selectedRange.location, offset)
        mounted.paste("\n// unsaved diagnostic context\n", into: diagnosticEditor)
        try await mounted.wait("Diagnostic draft did not change") { diagnostics.dirty }
        let changedPosition = diagnosticEditor.selectedRange
        await workspace.openProblem(first)
        XCTAssertEqual(diagnosticEditor.selectedRange, changedPosition)
        XCTAssertTrue(workspace.status.contains("changed") || workspace.status.contains("unversioned"))
        workspace.showProblems = false
        let diagnosticManager = try XCTUnwrap(diagnosticEditor.undoManager)
        diagnosticManager.undo()
        try await mounted.wait("Diagnostic Paste Undo did not restore saved text") { !diagnostics.dirty }
        NSLog("HickoryUIKitParity workspace-navigation-problems-passed")

        let testFile = try XCTUnwrap(MountedIOSWorkspace.file("test_app.py", in: workspace.rootFiles))
        let testSource = try await workspace.loadBuffer(testFile)
        await workspace.open(testFile)
        _ = try await mounted.editor(testSource)
        try await mounted.wait("Source-adjacent pytest declaration missing") {
            testSource.sourceTestRows().contains { $0.candidate.name == "test_positive" }
        }
        let row = try XCTUnwrap(testSource.sourceTestRows().first { $0.candidate.name == "test_positive" })
        await workspace.inspectTestSource(testSource, line: row.line)
        let choices = try XCTUnwrap(workspace.testSources.observation?.1, workspace.testSources.notice)
        let candidate = try XCTUnwrap(choices.candidates.first { $0.name == "test_positive" })
        await workspace.testSources.run(candidate, .nameFilter, workspace: workspace)
        let run = try XCTUnwrap(workspace.testSources.runs.first, workspace.testSources.notice)
        for _ in 0..<120 {
            await workspace.testSources.refreshRun(run.id, workspace: workspace)
            if workspace.testSources.runs.first?.exit != nil { break }
            try await Task.sleep(for: .milliseconds(100))
        }
        XCTAssertEqual(workspace.testSources.runs.first?.exit, 0)
        XCTAssertTrue(workspace.testSources.runs.first?.output.contains("1 passed") == true)
        workspace.showTests = false
        try await mounted.wait("Source-test review did not dismiss") { mounted.host.presentedViewController == nil }
        workspace.showSource(app.file.path)
        let current = try await mounted.editor(app)
        XCTAssertTrue(current === editor)
        mounted.window.endEditing(true)
        try await mounted.wait("Source keyboard did not release") { !current.isFirstResponder }

        try mounted.command("workspace.coverage")
        func coverage() async throws -> WKWebView {
            var web: WKWebView?
            try await mounted.wait("Coverage WKWebView did not show") {
                web = mounted.view(WKWebView.self) { $0.url?.lastPathComponent == "coverage.html" }
                return web != nil
            }
            return try XCTUnwrap(web)
        }
        let web = try await coverage()
        func awaitText(_ fragment: String) async throws {
            for _ in 0..<400 {
                if let text = (try? await web.evaluateJavaScript("document.body.innerText")) as? String,
                   text.contains(fragment) { return }
                try await Task.sleep(for: .milliseconds(100))
            }
            throw EngineError(message: "Coverage surface did not show " + fragment)
        }
        func click(_ label: String) async throws {
            let literal = String(decoding: try JSONSerialization.data(withJSONObject: label, options: .fragmentsAllowed), as: UTF8.self)
            _ = try await web.evaluateJavaScript("(()=>{const b=[...document.querySelectorAll('button')].find(node=>node.textContent.trim()===" + literal + ");if(!b||b.disabled)throw Error('Control unavailable');b.click();return true})()")
        }
        try await awaitText("Discover runner cases")
        try await click("Discover runner cases")
        try await awaitText("discovered · test_app.py::test_negative")
        try await click("Run saved project with coverage")
        try await awaitText("automated · failed · current source")
        try await awaitText("failed · test_app.py::test_negative")
        try await awaitText("executable lines covered")
        try await mounted.wait("Coverage did not bind app.py source") { !app.coverageRows().isEmpty }
        let destination = try await web.evaluateJavaScript("""
            (() => {
                const title = [...document.querySelectorAll('summary')].find(
                    row => row.textContent.startsWith('failed · test_app.py::test_negative'));
                const failure = title?.parentElement;
                if (!failure) throw Error('Failed case is unavailable');
                failure.open = true;
                const button = failure.querySelector('button');
                if (!button?.textContent.startsWith('Open source line ')) throw Error('No bound failure position');
                const line = Number(button.textContent.trim().split(' ').at(-1));
                button.click();
                return line;
            })()
            """)
        let failureLine = try XCTUnwrap(destination as? Int)
        try await mounted.wait("Coverage review did not dismiss") { !workspace.showCoverage && mounted.host.presentedViewController == nil }
        XCTAssertTrue(workspace.currentBuffer === testSource)
        let failureEditor = try await mounted.editor(testSource)
        let failureOffset = try XCTUnwrap(languageOffset(testSource.text, ["line": failureLine - 1, "character": 0]))
        XCTAssertEqual(failureEditor.selectedRange.location, failureOffset)
        workspace.showSource(app.file.path)
        let after = try await mounted.editor(app)
        XCTAssertTrue(after === editor)
        XCTAssertEqual(app.sourceEditorState?()?.identity, identity)
        XCTAssertEqual(after.selectedRange, appSelection)
        XCTAssertEqual(app.text, source)
        let saved = try await engine.file(app.file)
        XCTAssertEqual(saved.content, source)
        mounted.paste("\n# current draft differs from covered source\n", into: editor)
        try await mounted.wait("Draft did not retire coverage") { app.dirty && app.coverageRows().isEmpty }
        NSLog("HickoryUIKitParity workspace-tests-coverage-passed")
    }

    func testMountedConnectedReadingAndPrivateRecovery() async throws {
        let mounted = try await MountedIOSWorkspace(marker: ".hickory-native-behavior-fixture", expected: "owned-native-behavior-v1\n", path: "source.md")
        let workspace = mounted.workspace
        let connected = ConnectedBehaviorModel()
        defer { connected.close(); mounted.close() }
        let engine = try XCTUnwrap(workspace.engine)
        let buffer = try XCTUnwrap(workspace.currentBuffer)
        let editor = try await mounted.editor(buffer)
        let source = buffer.text
        let identity = try XCTUnwrap(buffer.sourceEditorState?()).identity
        let manager = try XCTUnwrap(editor.undoManager)
        let keyboard = HostedKeyboardObservation()
        let keyboardEvents = [UIResponder.keyboardWillShowNotification, UIResponder.keyboardDidShowNotification,
                              UIResponder.keyboardDidHideNotification]
        let keyboardTokens = keyboardEvents.map { name in
            NotificationCenter.default.addObserver(forName: name, object: nil, queue: .main) { [weak keyboard] notification in
                MainActor.assumeIsolated { keyboard?.record(notification) }
            }
        }
        defer { keyboardTokens.forEach { NotificationCenter.default.removeObserver($0) } }

        func markViewport(_ stage: String) {
            let point = editor.contentOffset
            let layout = editor.layoutManager, container = editor.textContainer
            let glyph = layout.glyphIndex(for: CGPoint(x: point.x, y: point.y - editor.textContainerInset.top), in: container)
            let character = glyph < layout.numberOfGlyphs ? layout.characterIndexForGlyph(at: glyph) : -1
            NSLog("HickoryUIKitParity recovery-viewport %@ offset=%.2f,%.2f width=%.2f height=%.2f topUTF16=%ld keyboard=%@ first=%@",
                  stage, point.x, point.y, editor.bounds.width, editor.bounds.height, character, keyboard.event, String(editor.isFirstResponder))
        }

        try mounted.command("workspace.construction")
        try await mounted.wait("Construction review did not present") { mounted.host.presentedViewController != nil }
        let original = try await WorkspaceEntrySelections.read(load: {
            let reply: ResourceJSON = try await engine.request("GET", "/api/workspace/entry")
            return try JSONSerialization.jsonObject(with: JSONEncoder().encode(reply))
        }, workspace: try XCTUnwrap(workspace.sourceWorkspaceID),
           namespace: try XCTUnwrap(workspace.sourceRootAddress), current: { mounted.window.rootViewController === mounted.host })
        let entry = try XCTUnwrap(original.entryPath)
        await connected.read(workspace, entry: entry, focus: "a.py", entrySelection: original.proof, original: original.current)
        let reading = try XCTUnwrap(connected.value, connected.notice)
        XCTAssertEqual(reading.verification_available, true)
        XCTAssertTrue(reading.graph.nodes.values.contains { $0.path == "a.py" && $0.status == "constructed" })
        XCTAssertTrue(reading.graph.nodes.values.contains { $0.kind == "test-module" })
        let contract = try XCTUnwrap(reading.graph.nodes.values.first { $0.kind == "contract" })
        await connected.readSource(contract.id)
        XCTAssertEqual(connected.page?.text, "# Answer behavior\nReturn the declared answer.\n")
        let explanation = try XCTUnwrap(reading.graph.nodes.values.first { $0.kind == "explanation" })
        await connected.readSource(explanation.id)
        XCTAssertEqual(connected.page?.fragment_id, "answer")
        XCTAssertEqual(connected.page?.target_status, "observed-fragment-context")
        await connected.readSource(explanation.id, offset: 0)
        var full = ""
        while let page = connected.page {
            full += page.text
            guard let next = page.next else { break }
            await connected.continueSource(page, offset: next)
            guard connected.page?.offset == next else { throw EngineError(message: connected.notice) }
        }
        XCTAssertEqual(full, source)
        let supported = try XCTUnwrap(reading.graph.checks.first { $0.label == "test_selected" && $0.available })
        let unsupported = try XCTUnwrap(reading.graph.checks.first { $0.label == "Explicit unsupported check" && !$0.available })
        await connected.run(unsupported.id)
        XCTAssertTrue(connected.receipts.isEmpty)
        await connected.run(supported.id)
        let receipt = try XCTUnwrap(connected.receipts.first, connected.notice)
        for _ in 0..<150 {
            guard connected.receipts.first?.status != "process-finished" else { break }
            await connected.refresh(receipt)
            try await Task.sleep(for: .milliseconds(100))
        }
        XCTAssertEqual(connected.receipts.first?.status, "process-finished")
        XCTAssertEqual(connected.receipts.first?.outcome, "process-only")
        XCTAssertEqual(connected.receipts.first?.exit_code, 0)
        XCTAssertTrue(connected.current)
        let appended = "\nReview snapshot changed.\n"
        let insertion = NativeSourceEdit(range: NSRange(location: source.utf16.count, length: 0), text: appended)
        XCTAssertTrue(buffer.applySourceEdits?([insertion], source) == true)
        XCTAssertEqual(editor.text, source + appended)
        await connected.run(supported.id)
        XCTAssertEqual(connected.receipts.count, 1)
        XCTAssertFalse(connected.current)
        let removal = NativeSourceEdit(range: NSRange(location: source.utf16.count, length: appended.utf16.count), text: "")
        XCTAssertTrue(buffer.applySourceEdits?([removal], source + appended) == true)
        workspace.showConstruction = false
        try await mounted.wait("Construction review did not dismiss") { mounted.host.presentedViewController == nil }
        let afterReading = try await mounted.editor(buffer)
        XCTAssertTrue(afterReading === editor)
        XCTAssertEqual(buffer.sourceEditorState?()?.identity, identity)
        XCTAssertEqual(buffer.text, source)
        NSLog("HickoryUIKitParity connected-impact-passed")

        mounted.paste("\nRetained iOS recovery draft.\n", into: editor)
        try await mounted.wait("Source was not marked dirty") { buffer.dirty }
        let draft = buffer.text

        editor.selectedRange = NSRange(location: 3, length: 4)
        let originalSelection = editor.selectedRange
        let expectedHide = keyboard.hidden + (keyboard.visible ? 1 : 0)
        mounted.window.endEditing(true)
        try await mounted.wait("Recovery keyboard did not finish hiding") {
            !editor.isFirstResponder && !keyboard.visible && keyboard.hidden >= expectedHide
        }
        mounted.host.view.layoutIfNeeded()
        mounted.window.layoutIfNeeded()
        editor.setContentOffset(CGPoint(x: 0, y: 90), animated: false)
        let originalScroll = editor.contentOffset
        XCTAssertGreaterThan(originalScroll.y, 0)
        markViewport("checkpoint")
        let recovery = workspace.editorRecovery
        let rowID = editorRecoveryToken(buffer.id)
        let before = recovery.revision
        for _ in 0..<40 {
            await recovery.checkpoint(workspace)
            if recovery.revision > before { break }
            try await Task.sleep(for: .milliseconds(50))
        }
        await recovery.open(workspace)
        let catalogue = try XCTUnwrap(recovery.catalogue, recovery.notice)
        var matching: EditorRecoverySession?
        for row in catalogue.sessions.filter({ $0.host == "ios" }).reversed() {
            await recovery.read(row, workspace)
            if recovery.snapshot?.buffers.contains(where: { $0.id == rowID && $0.text == draft }) == true {
                matching = row
                break
            }
        }
        _ = try XCTUnwrap(matching, recovery.notice)
        XCTAssertTrue(recovery.canRestore, recovery.notice)
        markViewport("before-restore")
        XCTAssertEqual(editor.contentOffset, originalScroll)
        let originalRoot = workspace.layout.rootID
        let originalGroups = workspace.layout.groups().map(\.id)
        let originalPane = workspace.focused
        let originalWidth = editor.bounds.width
        let compact = mounted.host.traitCollection.horizontalSizeClass == .compact
        XCTAssertTrue(compact, "The owned phone must exercise compact recovery")
        recovery.restore(workspace, inTabs: compact)
        recovery.close()
        let restored = try XCTUnwrap(workspace.currentBuffer)
        XCTAssertFalse(restored === buffer)
        XCTAssertEqual(restored.text, draft)
        XCTAssertTrue(restored.isUntitledDraft)
        XCTAssertNil(restored.savedGuard)
        XCTAssertEqual(restored.recoveryBaseline?.text, source)
        XCTAssertEqual(workspace.layout.rootID, originalRoot)
        XCTAssertEqual(workspace.layout.groups().map(\.id), originalGroups)
        XCTAssertEqual(workspace.focused, originalPane)
        try await mounted.wait("Recovery review did not dismiss") { mounted.host.presentedViewController == nil }
        let restoredEditor = try await mounted.editor(restored)
        try await mounted.wait("Recovered view did not restore selection and scroll") {
            restoredEditor.selectedRange == originalSelection && restoredEditor.contentOffset == originalScroll
        }
        markViewport("recovered-attached")
        workspace.showSource(buffer.file.path)
        let originalEditor = try await mounted.editor(buffer)
        markViewport("original-active")
        XCTAssertTrue(originalEditor === editor)
        XCTAssertEqual(buffer.sourceEditorState?()?.identity, identity)
        XCTAssertEqual(originalEditor.selectedRange, originalSelection)
        XCTAssertEqual(originalEditor.contentOffset, originalScroll)
        XCTAssertEqual(originalEditor.bounds.width, originalWidth)
        XCTAssertEqual(buffer.text, draft)
        XCTAssertTrue(manager.canUndo)
        XCTAssertEqual(manager.undoActionName, "Paste")
        manager.undo()
        NSLog("HickoryUIKitParity recovery-undo restored=%@ redo=%@ draftMatchesWidget=%@ notice=%@",
              String(buffer.text == source), String(manager.canRedo), String(buffer.text == originalEditor.text), buffer.snippets.notice)
        try await mounted.wait("Original native history did not reach saved text") { buffer.text == source }
        XCTAssertTrue(manager.canRedo)
        manager.redo()
        try await mounted.wait("Original native Redo did not restore the exact draft") { buffer.text == draft }
        XCTAssertEqual(originalEditor.text, draft)
        let saved = try await engine.file(buffer.file)
        XCTAssertEqual(saved.content, source)
        NSLog("HickoryUIKitParity private-recovery-passed")
    }

    func testMountedHistoricalProposalRefusesApplication() async throws {
        let mounted = try await MountedIOSWorkspace(marker: ".hickory-proposal-archive-fixture", expected: "owned-proposal-archive-v1\n", path: "note.py")
        defer { mounted.close() }
        let token = try XCTUnwrap(ProcessInfo.processInfo.environment["HICKORY_IOS_PROPOSAL_TOKEN"])
        let fingerprint = try XCTUnwrap(ProcessInfo.processInfo.environment["HICKORY_IOS_PROPOSAL_FINGERPRINT"])
        let workspace = mounted.workspace, engine = try XCTUnwrap(workspace.engine)
        let buffer = try XCTUnwrap(workspace.currentBuffer)
        let editor = try await mounted.editor(buffer)
        let source = buffer.text
        let identity = try XCTUnwrap(buffer.sourceEditorState?()).identity
        let manager = try XCTUnwrap(editor.undoManager)
        mounted.paste("# independent current draft\n", into: editor)
        try await mounted.wait("Current source draft did not change") { buffer.dirty }
        mounted.window.endEditing(true)
        try await mounted.wait("Keyboard did not release") { !editor.isFirstResponder }
        let draft = buffer.text, selection = editor.selectedRange
        let review = workspace.agentProposals
        try mounted.command("agent.proposals")
        try await mounted.wait("Historical proposal list unavailable") { review.entries.contains { $0.token == token } && !review.busy }
        let row = try XCTUnwrap(review.entries.first { $0.token == token })
        XCTAssertEqual(row.fingerprint, fingerprint)
        await review.read(workspace, row)
        XCTAssertTrue(review.value?.historical == true, review.notice)
        XCTAssertTrue(review.value?.sections.contains { $0.title.hasPrefix("Explanation") } == true)
        XCTAssertFalse(review.canApply)
        XCTAssertFalse(review.authorityCurrent)
        await review.applyDraft(workspace)
        await review.prepareSave(workspace)
        XCTAssertEqual(buffer.text, draft)
        review.close()
        let returned = try await mounted.editor(buffer)
        XCTAssertTrue(returned === editor)
        XCTAssertEqual(buffer.sourceEditorState?()?.identity, identity)
        XCTAssertEqual(returned.selectedRange, selection)
        XCTAssertTrue(manager.canUndo)
        manager.undo()
        try await mounted.wait("Original editable source history was lost") { buffer.text == source }
        let saved = try await engine.file(buffer.file)
        XCTAssertEqual(saved.content, source)
        NSLog("HickoryUIKitParity historical-proposal-passed")
    }

    func testMountedManagedProposalAppliesBothReviewedDrafts() async throws {
        let mounted = try await MountedIOSWorkspace(marker: ".hickory-native-agent-proposal-fixture", expected: "owned-native-agent-proposal-v1\n", path: "note.py")
        defer { mounted.close() }
        let workspace = mounted.workspace, engine = try XCTUnwrap(workspace.engine)
        let note = try XCTUnwrap(workspace.currentBuffer)
        let noteEditor = try await mounted.editor(note)
        let constructionFile = try XCTUnwrap(MountedIOSWorkspace.file("construction.md", in: workspace.rootFiles))
        let construction = try await workspace.loadBuffer(constructionFile)
        workspace.showSource(construction.file.path)
        let constructionEditor = try await mounted.editor(construction)
        let savedNote = note.text, savedConstruction = construction.text
        let closing = (savedConstruction as NSString).range(of: "Retained author context")
        guard closing.location != NSNotFound else { throw EngineError(message: "Owned construction viewport fixture is unavailable.") }
        constructionEditor.selectedRange = NSRange(location: closing.location, length: 3)
        let constructionSelection = constructionEditor.selectedRange
        let shiftedConstructionSelection = NSRange(location: constructionSelection.location + 1, length: constructionSelection.length)
        constructionEditor.layoutIfNeeded()
        constructionEditor.setContentOffset(CGPoint(x: 0, y: 90), animated: false)
        let constructionViewport = constructionEditor.contentOffset
        XCTAssertGreaterThan(constructionViewport.y, 0)
        workspace.showSource(note.file.path)
        let originalNote = try await mounted.editor(note)
        XCTAssertTrue(originalNote === noteEditor)
        noteEditor.selectedRange = NSRange(location: 2, length: 0)
        let noteSelection = noteEditor.selectedRange
        let noteFrame = noteEditor.convert(noteEditor.bounds, to: mounted.window)
        let identities = try [note, construction].map { try XCTUnwrap($0.sourceEditorState?()).identity }
        XCTAssertEqual(savedNote, "value=1\n")
        XCTAssertTrue(savedConstruction.contains("generated = 1"))
        let afterNote = "value=41\n"
        let afterConstruction = savedConstruction.replacingOccurrences(of: "generated = 1", with: "generated = 41")

        let sealed = try await readManagedProposal(in: mounted)
        let review = workspace.agentProposals
        XCTAssertTrue(sealed.textOnly)
        let patches = Dictionary(uniqueKeysWithValues: sealed.patches.map { ($0.path, $0) })
        XCTAssertEqual(Set(patches.keys), Set(["note.py", "construction.md"]))
        XCTAssertEqual(patches["note.py"]?.before?.text, savedNote)
        XCTAssertEqual(patches["note.py"]?.after?.text, afterNote)
        XCTAssertEqual(patches["construction.md"]?.before?.text, savedConstruction)
        XCTAssertEqual(patches["construction.md"]?.after?.text, afterConstruction)
        let consequences = try XCTUnwrap(sealed.sections.first { $0.title.hasPrefix("Saved and draft generated consequences") })
        XCTAssertTrue(consequences.text.contains("generated.py"))
        XCTAssertTrue(sealed.sections.contains { $0.title.hasPrefix("Explanation") })
        XCTAssertTrue(sealed.sections.contains { $0.title.hasPrefix("Claims · unverified") })
        XCTAssertTrue(sealed.sections.contains { $0.title.hasPrefix("Requested checks") })
        XCTAssertEqual(note.text, savedNote)
        XCTAssertEqual(construction.text, savedConstruction)
        XCTAssertTrue(review.canApply, review.notice)
        NSLog("HickoryUIKitParity managed-proposal-preview-passed")

        await review.applyDraft(workspace)
        try await mounted.wait("Reviewed two-source batch did not apply") {
            note.text == afterNote && construction.text == afterConstruction
        }
        XCTAssertEqual(noteEditor.selectedRange, noteSelection)
        XCTAssertEqual(constructionEditor.selectedRange, shiftedConstructionSelection)
        XCTAssertEqual(constructionEditor.contentOffset, constructionViewport)
        XCTAssertFalse(review.canApply)
        XCTAssertFalse(review.hasReport, review.notice)
        review.close()
        try await mounted.wait("Proposal review did not dismiss") { mounted.host.presentedViewController == nil }
        workspace.changes.open("undo", workspace: workspace)
        try await mounted.wait("One coordinated Undo did not restore both source drafts") {
            note.text == savedNote && construction.text == savedConstruction
        }
        XCTAssertEqual(noteEditor.selectedRange, noteSelection)
        XCTAssertEqual(constructionEditor.selectedRange, constructionSelection)
        XCTAssertEqual(constructionEditor.contentOffset, constructionViewport)
        workspace.changes.open("redo", workspace: workspace)
        try await mounted.wait("One coordinated Redo did not replay both source drafts") {
            note.text == afterNote && construction.text == afterConstruction
        }
        workspace.changes.close(workspace)
        mounted.window.endEditing(true)
        try await mounted.wait("History review did not return to the original editor frame") {
            mounted.host.presentedViewController == nil && !noteEditor.isFirstResponder &&
            noteEditor.convert(noteEditor.bounds, to: mounted.window) == noteFrame
        }

        let reflectedNote = try await mounted.editor(note)
        XCTAssertTrue(reflectedNote === noteEditor)
        XCTAssertEqual(reflectedNote.selectedRange, noteSelection)
        XCTAssertEqual(reflectedNote.convert(reflectedNote.bounds, to: mounted.window), noteFrame)
        XCTAssertEqual(reflectedNote.text, afterNote)
        workspace.showSource(construction.file.path)
        let reflectedConstruction = try await mounted.editor(construction)
        XCTAssertTrue(reflectedConstruction === constructionEditor)
        XCTAssertEqual(reflectedConstruction.selectedRange, shiftedConstructionSelection)
        XCTAssertEqual(reflectedConstruction.contentOffset, constructionViewport)
        XCTAssertEqual(reflectedConstruction.text, afterConstruction)
        XCTAssertEqual(try [note, construction].map { try XCTUnwrap($0.sourceEditorState?()).identity }, identities)
        let originalNoteOnDisk = try await engine.file(note.file)
        let originalConstructionOnDisk = try await engine.file(construction.file)
        XCTAssertEqual(originalNoteOnDisk.content, savedNote)
        XCTAssertEqual(originalConstructionOnDisk.content, savedConstruction)
        NSLog("HickoryUIKitParity managed-proposal-history-passed")
    }

    private func readManagedProposal(in mounted: MountedIOSWorkspace) async throws -> SealedAgentProposal {
        let workspace = mounted.workspace, engine = try XCTUnwrap(workspace.engine)
        let _: ResourceJSON = try await engine.request("POST", "/api/docs/workspace/agent/acp", body: ["backend": "owned-proposal"])
        let _: ResourceJSON = try await engine.request("POST", "/api/docs/workspace/agent", body: [
            "backend": "owned-proposal",
            "prompt": "Prepare the owned intention for review. Do not apply, save or execute it.",
            "context": try nativeAgentContext(workspace),
        ])
        struct Catalogue: Decodable { let reviews: [AgentProposalEntry] }
        var discovered: AgentProposalEntry?
        for _ in 0..<150 {
            let reply: Catalogue = try await engine.request("GET", "/api/agent-proposals")
            if let first = reply.reviews.first { discovered = first; break }
            try await Task.sleep(for: .milliseconds(100))
        }
        let entry = try XCTUnwrap(discovered, "Managed ACP tool did not prepare a proposal")
        let review = workspace.agentProposals
        try mounted.command("agent.proposals")
        try await mounted.wait("Managed proposal review did not present") {
            !review.busy && review.entries.contains(entry) && mounted.host.presentedViewController != nil
        }
        await review.read(workspace, entry)
        let sealed = try XCTUnwrap(review.value, review.notice)
        XCTAssertTrue(sealed.material.origin_authority.hasPrefix("engine-managed agent tool"))
        XCTAssertEqual(nativeSourceHash(sealed.envelope.material), entry.fingerprint)
        XCTAssertFalse(sealed.envelope.source_effects)
        XCTAssertFalse(sealed.envelope.checks_executed)
        return sealed
    }

    func testMountedManagedProposalPublishesReviewedResource() async throws {
        let original = "note.py", destination = "moved λ%2F?#.py"
        let mounted = try await MountedIOSWorkspace(marker: ".hickory-native-agent-proposal-fixture", expected: "owned-native-agent-proposal-v1\n", path: original)
        defer { mounted.close() }
        let workspace = mounted.workspace, engine = try XCTUnwrap(workspace.engine)
        let buffer = try XCTUnwrap(workspace.currentBuffer), source = buffer.text
        let editor = try await mounted.editor(buffer)
        editor.selectedRange = NSRange(location: 2, length: 2)
        let selection = editor.selectedRange, frame = editor.convert(editor.bounds, to: mounted.window)
        let identity = try XCTUnwrap(buffer.sourceEditorState?()).identity
        let history = try XCTUnwrap(editor.undoManager)
        let review = workspace.agentProposals, restoration = workspace.resourceRestoration

        func checkSaved(_ path: String, absent: String) async throws {
            let tree = try await engine.files()
            XCTAssertNil(MountedIOSWorkspace.file(absent, in: tree.tree))
            let file = try XCTUnwrap(MountedIOSWorkspace.file(path, in: tree.tree))
            let saved = try await engine.file(file)
            XCTAssertEqual(saved.content, source)
        }
        func checkEditor(_ path: String) async throws {
            let retained = try await mounted.editor(buffer)
            XCTAssertTrue(workspace.buffers[path] === buffer)
            XCTAssertTrue(retained === editor)
            XCTAssertTrue(retained.undoManager === history)
            XCTAssertEqual(buffer.sourceEditorState?()?.identity, identity)
            XCTAssertEqual(retained.selectedRange, selection)
            XCTAssertEqual(retained.convert(retained.bounds, to: mounted.window), frame)
            XCTAssertEqual(buffer.text, source)
        }

        let sealed = try await readManagedProposal(in: mounted)
        XCTAssertFalse(sealed.textOnly)
        XCTAssertEqual(Set(sealed.patches.map(\.path)), Set([original, destination]))
        XCTAssertTrue(review.canApply, review.notice)
        XCTAssertFalse(review.canSave)
        await review.prepareSave(workspace)
        XCTAssertTrue(review.canSave, review.notice)
        try await checkSaved(original, absent: destination)
        await review.save(workspace)
        XCTAssertEqual(restoration.confirmedReceipt?.adoption_current, true, restoration.notice)
        XCTAssertTrue(review.phase.hasPrefix("Saved confirmed namespace"), review.notice)
        XCTAssertFalse(review.hasReport, review.notice)
        try await checkSaved(destination, absent: original)
        review.close()
        try await mounted.wait("Proposal review did not dismiss") { mounted.host.presentedViewController == nil }
        try await checkEditor(destination)
        NSLog("HickoryUIKitParity managed-resource-publication-passed")

        try mounted.command("workspace.undo")
        try await mounted.wait("Workspace Undo did not prepare a resource review") { restoration.review != nil }
        try await checkSaved(destination, absent: original)
        await restoration.publish(workspace)
        XCTAssertEqual(restoration.confirmedReceipt?.adoption_current, true, restoration.notice)
        try await checkSaved(original, absent: destination)
        try await checkEditor(original)
        NSLog("HickoryUIKitParity managed-resource-inverse-passed")
    }
}

extension UIKitParityAcceptanceTests {
    func testMountedClangdQuickFixReviewsAndReplaysDraft() async throws {
        let path = "main.cpp"
        let mounted = try await MountedIOSWorkspace(marker: ".hickory-ios-quickfix", expected: "owned-quickfix-v1\n", path: path)
        defer { mounted.close() }
        let workspace = mounted.workspace
        let engine = try XCTUnwrap(workspace.engine)
        let buffer = try XCTUnwrap(workspace.currentBuffer)
        let editor = try await mounted.editor(buffer)
        let original = buffer.text
        let fixed = original.replacingOccurrences(of: "square(3) }", with: "square(3); }")
        XCTAssertNotEqual(original, fixed)
        let identity = try XCTUnwrap(buffer.sourceEditorState?()).identity
        try await mounted.wait("clangd missing-semicolon diagnostic unavailable") {
            workspace.problems.contains { $0.current && $0.path == path && $0.location?.line == 1 }
        }
        let problem = try XCTUnwrap(workspace.problems.first { $0.current && $0.path == path && $0.location?.line == 1 })
        await workspace.openProblem(problem)
        let location = try XCTUnwrap(problem.location)
        let diagnosticOffset = try XCTUnwrap(languageOffset(original, ["line": location.line, "character": location.character]))
        try await mounted.wait("Diagnostic did not navigate to the mounted editor") { editor.selectedRange.location == diagnosticOffset }
        // The known clangd quick fix accepts the point inside the diagnostic range.
        let actionOffset = try XCTUnwrap(languageOffset(original, ["line": 1, "character": 27]))
        let selection = NSRange(location: actionOffset, length: 0)
        _ = buffer.selectSourceRange?(selection, original)
        try await mounted.wait("Diagnostic action selection did not attach") { buffer.selection == selection && editor.selectedRange == selection }
        try mounted.command("symbol.actions")
        await workspace.changes.prepare(workspace)
        let index = try XCTUnwrap(workspace.changes.choices.firstIndex {
            ($0["kind"] as? String)?.hasPrefix("quickfix") == true && ($0["title"] as? String)?.contains("insert ';'") == true
        }, workspace.changes.notice + " " + String(describing: workspace.changes.choices.map { $0["title"] }))
        await workspace.changes.choose(index, workspace: workspace, expectedSnapshot: workspace.changes.actionSnapshot)
        let plan = try XCTUnwrap(workspace.changes.plan, workspace.changes.notice)
        XCTAssertEqual(plan.patches.count, 1)
        XCTAssertEqual(plan.patches.first?.path, path)
        XCTAssertEqual(plan.patches.first?.before, original)
        XCTAssertEqual(plan.patches.first?.after, fixed)
        XCTAssertEqual(editor.text, original)
        XCTAssertEqual(buffer.selection, selection)
        let before = try await engine.file(buffer.file)
        XCTAssertEqual(before.content, original)
        NSLog("HickoryUIKitParity clangd-quickfix-preview-passed")

        workspace.changes.apply(workspace)
        try await mounted.wait("Quick Fix did not apply to mounted draft") { buffer.text == fixed && editor.text == fixed && buffer.dirty }
        workspace.changes.open("undo", workspace: workspace)
        try await mounted.wait("Quick Fix Undo did not restore original draft") { buffer.text == original && editor.text == original && !buffer.dirty }
        XCTAssertEqual(editor.selectedRange, selection)
        workspace.changes.open("redo", workspace: workspace)
        try await mounted.wait("Quick Fix Redo did not restore corrected draft") { buffer.text == fixed && editor.text == fixed && buffer.dirty }
        XCTAssertEqual(buffer.sourceEditorState?()?.identity, identity)
        XCTAssertTrue(workspace.currentBuffer === buffer)
        let after = try await engine.file(buffer.file)
        XCTAssertEqual(after.content, before.content)
        XCTAssertEqual(after.hash, before.hash)
        NSLog("HickoryUIKitParity clangd-quickfix-history-passed")
    }
}

extension UIKitParityAcceptanceTests {
    func testMountedTypeScriptOrganizeImports() async throws {
        let path = "organize.ts"
        let rust = ProcessInfo.processInfo.environment["HICKORY_IOS_ROUTED_RUST"] == "1"
        let mounted = try await MountedIOSWorkspace(marker: ".hickory-refactor-fixture", expected: "owned-refactor-v1\n", path: path) { buffer in
            #if HICKORY_IOS_RUST_EDITOR && canImport(HickoryRustEditor)
            buffer.usesMobileRustEditor = rust
            #else
            XCTAssertFalse(rust)
            #endif
        }
        defer { mounted.close() }
        let workspace = mounted.workspace, engine = try XCTUnwrap(workspace.engine)
        let buffer = try XCTUnwrap(workspace.currentBuffer)
        let editor = try await mounted.editor(buffer)
        #if HICKORY_IOS_RUST_EDITOR && canImport(HickoryRustEditor)
        XCTAssertEqual(buffer.mobileRustEditor?.surface.editor === editor, rust)
        #endif
        let identity = try XCTUnwrap(buffer.sourceEditorState?()).identity
        let saved = try await engine.file(buffer.file)
        let draft = saved.content + "// retained dirty"
        let organized = draft.replacingOccurrences(of: "{ zebra, unused, useful }", with: "{ unused, useful, zebra }")
        XCTAssertNotEqual(draft, organized)
        let changes = workspace.changes

        func append(_ suffix: String, expected: String) async throws {
            mounted.paste(suffix, into: editor)
            try await mounted.wait("UIKit Paste did not update the current draft") {
                exactUTF8(buffer.text, expected) && exactUTF8(editor.text, expected)
            }
            mounted.window.endEditing(true)
            try await mounted.wait("The source editor did not release the keyboard") { !editor.isFirstResponder }
        }
        try await append("// retained dirty", expected: draft)
        let selection = (draft as NSString).range(of: "useful, zebra")
        XCTAssertEqual(selection, NSRange(location: 82, length: 13))
        XCTAssertTrue(buffer.selectSourceRange?(selection, draft) == true)
        try await mounted.wait("The selected call did not reach the mounted editor") {
            buffer.sourceEditorState?()?.selection == selection && editor.selectedRange == selection
        }
        editor.setContentOffset(CGPoint(x: 0, y: 20), animated: false)
        let viewport = editor.contentOffset
        XCTAssertGreaterThan(viewport.y, 0)

        func retained(_ text: String, selection expected: NSRange, viewport scroll: CGPoint) async throws {
            try await mounted.wait("The mounted TypeScript draft or selection did not settle") {
                exactUTF8(buffer.text, text) && exactUTF8(editor.text, text) &&
                    buffer.sourceEditorState?()?.selection == expected && editor.selectedRange == expected
            }
            let current = try await mounted.editor(buffer)
            XCTAssertTrue(current === editor)
            XCTAssertEqual(buffer.sourceEditorState?()?.identity, identity)
            XCTAssertEqual(editor.contentOffset.x, scroll.x, accuracy: 1)
            XCTAssertEqual(editor.contentOffset.y, scroll.y, accuracy: 1)
            let disk = try await engine.file(buffer.file)
            XCTAssertEqual(disk.hash, saved.hash)
            XCTAssertTrue(exactUTF8(disk.content, saved.content))
        }
        func prepare() async throws {
            try mounted.command("symbol.organizeImports")
            let title = "Organize Imports"
            for _ in 0..<100 {
                await changes.prepare(workspace)
                if changes.choices.contains(where: { $0["title"] as? String == title }) { break }
                try await Task.sleep(for: .milliseconds(100))
            }
            let index = try XCTUnwrap(changes.choices.firstIndex { $0["title"] as? String == title }, changes.notice)
            await changes.choose(index, workspace: workspace, expectedSnapshot: changes.actionSnapshot)
            let plan = try XCTUnwrap(changes.plan, changes.notice)
            XCTAssertEqual(plan.patches.count, 1)
            let patch = try XCTUnwrap(plan.patches.first)
            XCTAssertEqual(patch.path, path)
            XCTAssertTrue(exactUTF8(patch.before, draft))
            XCTAssertTrue(exactUTF8(patch.after, organized))
        }
        try await prepare()
        try await retained(draft, selection: selection, viewport: viewport)
        changes.apply(workspace)
        try await retained(organized, selection: selection, viewport: viewport)
        let appliedHash = SHA256.hash(data: Data(buffer.text.utf8)).map { String(format: "%02x", $0) }.joined()
        for (command, text) in [("workspace.undo", draft), ("workspace.redo", organized), ("workspace.undo", draft)] {
            try mounted.command(command)
            try await retained(text, selection: selection, viewport: viewport)
        }

        try await prepare()
        let newer = draft + "!"
        try await append("!", expected: newer)
        let updated = try XCTUnwrap(buffer.sourceEditorState?()).selection
        let updatedViewport = editor.contentOffset
        changes.apply(workspace)
        XCTAssertTrue(changes.notice.contains("changed. Prepare again."), changes.notice)
        try await retained(newer, selection: updated, viewport: updatedViewport)
        NSLog("HickoryUIKitParity typescript-organize-imports-history-and-stale-refusal-passed sha256=\(appliedHash)")
    }

    func testMountedTypeScriptExtractionReplaysExactDraft() async throws {
        let path = "crlf-extract.ts"
        let mounted = try await MountedIOSWorkspace(marker: ".hickory-refactor-fixture", expected: "owned-refactor-v1\n", path: path)
        defer { mounted.close() }
        let workspace = mounted.workspace, engine = try XCTUnwrap(workspace.engine)
        let buffer = try XCTUnwrap(workspace.currentBuffer)
        let editor = try await mounted.editor(buffer)
        let identity = try XCTUnwrap(buffer.sourceEditorState?()).identity
        let saved = buffer.text
        XCTAssertTrue(saved.contains("\r\n"))
        XCTAssertTrue(saved.contains("😀"))

        let suffix = "// retained dirty\n"
        let draft = saved + suffix
        mounted.paste(suffix, into: editor)
        try await mounted.wait("Native Paste did not reach the CRLF editor") {
            exactUTF8(buffer.text, draft) && exactUTF8(editor.text, draft)
        }
        mounted.window.endEditing(true)
        try await mounted.wait("Source did not release keyboard") { !editor.isFirstResponder }
        let selection = (draft as NSString).range(of: #""Hello " + name"#)
        XCTAssertNotEqual(selection.location, NSNotFound)
        XCTAssertTrue(buffer.selectSourceRange?(selection, draft) == true)
        try await mounted.wait("Extraction range did not reach the editor") { editor.selectedRange == selection }

        try mounted.command("symbol.actions")
        let changes = workspace.changes
        let title = "Extract to inner function in function 'greetCR'"
        for _ in 0..<100 {
            await changes.prepare(workspace)
            if changes.choices.contains(where: { $0["title"] as? String == title }) { break }
            try await Task.sleep(for: .milliseconds(100))
        }
        let index = try XCTUnwrap(changes.choices.firstIndex { $0["title"] as? String == title }, changes.notice)
        await changes.choose(index, workspace: workspace, expectedSnapshot: changes.actionSnapshot)
        let plan = try XCTUnwrap(changes.plan, changes.notice)
        XCTAssertEqual(plan.patches.count, 1)
        let patch = try XCTUnwrap(plan.patches.first)
        XCTAssertEqual(patch.path, path)
        XCTAssertGreaterThan(patch.edits.count, 1)
        XCTAssertTrue(exactUTF8(patch.before, draft))
        XCTAssertTrue(patch.after.contains("function newFunction"))
        XCTAssertTrue(exactUTF8(editor.text, draft))

        changes.apply(workspace)
        XCTAssertTrue(exactUTF8(buffer.text, patch.after), changes.notice)
        XCTAssertTrue(exactUTF8(editor.text, patch.after), changes.notice)
        changes.open("undo", workspace: workspace)
        XCTAssertTrue(exactUTF8(buffer.text, draft), changes.notice)
        XCTAssertTrue(exactUTF8(editor.text, draft), changes.notice)
        changes.open("redo", workspace: workspace)
        XCTAssertTrue(exactUTF8(buffer.text, patch.after), changes.notice)
        XCTAssertTrue(exactUTF8(editor.text, patch.after), changes.notice)
        let retained = try await mounted.editor(buffer)
        XCTAssertTrue(retained === editor)
        XCTAssertEqual(buffer.sourceEditorState?()?.identity, identity)
        let disk = try await engine.file(buffer.file)
        XCTAssertTrue(exactUTF8(disk.content, saved))
        NSLog("HickoryUIKitParity typescript-extraction-exact-history-passed")
    }

    func testMountedRequestedFileRetainsEditingThroughDelayedDiagnostics() async throws {
        let environment = ProcessInfo.processInfo.environment
        let origin = try XCTUnwrap(environment["HICKORY_IOS_PARITY_ORIGIN"])
        let path = try XCTUnwrap(environment["HICKORY_IOS_STARTUP_PATH"])
        let release = try XCTUnwrap(environment["HICKORY_STARTUP_DIAGNOSTIC_GATE"].flatMap(URL.init(string:)))
        let keyboard = HostedKeyboardObservation()
        let notifications = [UIResponder.keyboardWillShowNotification, UIResponder.keyboardDidShowNotification,
                             UIResponder.keyboardDidHideNotification]
        let observers = notifications.map { name in
            NotificationCenter.default.addObserver(forName: name, object: nil, queue: .main) { [weak keyboard] note in
                MainActor.assumeIsolated { keyboard?.record(note) }
            }
        }
        defer { observers.forEach { NotificationCenter.default.removeObserver($0) } }
        let workspace = Workspace()
        workspace.address = origin
        let mounted = try MountedIOSWorkspace(workspace: workspace, launchFile: path)
        defer { mounted.close() }
        try await mounted.wait("The launch file did not become the active source") {
            exactUTF8(workspace.currentBuffer?.file.path, path) && !workspace.connecting
        }
        let buffer = try XCTUnwrap(workspace.currentBuffer)
        let editor = try await mounted.editor(buffer)
        let identity = try XCTUnwrap(buffer.sourceEditorState?()).identity
        let source = buffer.text
        XCTAssertTrue(source.hasPrefix("# owned startup capability fixture\n"))
        XCTAssertEqual(editor.text, source)
        XCTAssertTrue(editor.isEditable)
        XCTAssertEqual(Set(workspace.files.map(\.path)), Set([path, "nested/sibling.txt"]))
        XCTAssertNotNil(MountedIOSWorkspace.file("outside.txt", in: workspace.rootFiles))
        XCTAssertEqual(workspace.layout.groups().map(\.id), ["files-group", "document-group"])
        XCTAssertTrue(workspace.layout.nodes["files-group"]?.tabs.containsUtility(.files) == true)
        XCTAssertEqual(workspace.layout.nodes["document-group"]?.tabs.count, 1)
        XCTAssertFalse(workspace.problems.contains { $0.message.contains("startup diagnostic") })
        NSLog("HickoryUIKitParity requested-source-before-provider")

        XCTAssertTrue(editor.becomeFirstResponder())
        let insertion = "# sampled-draft\n"
        let destination: UIPasteConfigurationSupporting = editor
        editor.selectedRange = NSRange(location: 0, length: 0)
        destination.paste?(itemProviders: [NSItemProvider(object: insertion as NSString)])
        let draft = insertion + source
        try await mounted.wait("Native Paste did not stay in the draft") { exactUTF8(buffer.text, draft) }
        let expectedHide = keyboard.hidden + (keyboard.visible ? 1 : 0)
        mounted.window.endEditing(true)
        try await mounted.wait("Keyboard did not settle before sampling scroll") {
            !editor.isFirstResponder && !keyboard.visible && keyboard.hidden >= expectedHide
        }
        let clock = ContinuousClock()
        let settle = clock.now + .milliseconds(500)
        try await mounted.wait("Keyboard transition did not retire") {
            clock.now >= settle && !editor.isFirstResponder && !keyboard.visible
        }
        let selected = NSRange(location: draft.utf16.count / 3, length: 5)
        editor.selectedRange = selected
        editor.layoutIfNeeded()
        editor.setContentOffset(CGPoint(x: 0, y: 320), animated: false)
        let viewport = editor.contentOffset
        XCTAssertGreaterThan(viewport.y, 0)
        let history = try XCTUnwrap(editor.undoManager)
        XCTAssertTrue(history.canUndo)

        XCTAssertFalse(workspace.problems.contains { $0.message.contains("startup diagnostic") })
        var request = URLRequest(url: release)
        request.httpMethod = "POST"
        let (_, released) = try await URLSession.shared.data(for: request)
        XCTAssertEqual((released as? HTTPURLResponse)?.statusCode, 204)
        try await mounted.wait("Current diagnostic did not reach the source editor") {
            workspace.problems.contains { exactUTF8($0.path, path) && $0.current && $0.message == "fresh startup diagnostic" }
                && exactUTF8(buffer.inlineMarkup.source, draft)
        }
        XCTAssertFalse(workspace.problems.contains { $0.message == "stale startup diagnostic" })
        let retained = try await mounted.editor(buffer)
        XCTAssertTrue(retained === editor)
        XCTAssertEqual(buffer.sourceEditorState?()?.identity, identity)
        XCTAssertEqual(editor.selectedRange, selected)
        XCTAssertEqual(editor.contentOffset.x, viewport.x, accuracy: 1)
        XCTAssertEqual(editor.contentOffset.y, viewport.y, accuracy: 1)
        XCTAssertTrue(exactUTF8(editor.text, draft))
        XCTAssertTrue(buffer.dirty)
        history.undo()
        try await mounted.wait("Undo lost the pre-arrival edit transaction") { exactUTF8(editor.text, source) && !buffer.dirty }
        history.redo()
        try await mounted.wait("Redo lost the pre-arrival edit transaction") { exactUTF8(editor.text, draft) && buffer.dirty }
        await workspace.refresh()
        XCTAssertEqual(Set(workspace.files.map(\.path)), Set([path, "nested/sibling.txt"]))
        XCTAssertTrue(workspace.currentBuffer === buffer)
        NSLog("HickoryUIKitParity delayed-diagnostic-kept-editor-state")
    }

    func testMountedRequestedTextPrecedesTreeAuthority() async throws {
        let environment = ProcessInfo.processInfo.environment
        let origin = try XCTUnwrap(environment["HICKORY_IOS_PARITY_ORIGIN"])
        let path = try XCTUnwrap(environment["HICKORY_OPEN_FILE"])
        let release = try XCTUnwrap(environment["HICKORY_STARTUP_AUTHORITY_GATE"].flatMap(URL.init(string:)))
        let mode = try XCTUnwrap(environment["HICKORY_STARTUP_AUTHORITY_MODE"])
        let liveRoot = environment["HICKORY_IOS_STARTUP_REAL_ROOT"]
        let workspace = Workspace()
        workspace.address = origin
        let mounted = try MountedIOSWorkspace(workspace: workspace, launchFile: path)
        defer { mounted.close() }
        func releaseGate(_ url: URL) async throws {
            var request = URLRequest(url: url)
            request.httpMethod = "POST"
            let (_, response) = try await URLSession.shared.data(for: request)
            XCTAssertEqual((response as? HTTPURLResponse)?.statusCode, 204)
        }
        let treeFirst = mode == "tree-first-retry"
        if treeFirst {
            try await mounted.wait("Files did not arrive ahead of the held source reads") {
                workspace.engine != nil && Set(workspace.files.map(\.path)) == [path, "nested/sibling.txt"]
            }
            XCTAssertNil(workspace.currentBuffer)
            try await releaseGate(release)
        }
        try await mounted.wait("Requested source did not mount while authority was held") {
            exactUTF8(workspace.currentBuffer?.file.path, path)
        }
        let buffer = try XCTUnwrap(workspace.currentBuffer)
        let editor = try await mounted.editor(buffer)
        let source = buffer.text, identity = try XCTUnwrap(buffer.sourceEditorState?()?.identity)
        XCTAssertTrue(workspace.connecting)
        XCTAssertEqual(workspace.engine != nil, treeFirst)
        XCTAssertTrue(buffer.readOnly)
        XCTAssertFalse(editor.isEditable)
        XCTAssertNil(buffer.savedGuard)
        let selection = NSRange(location: 42, length: 5)
        editor.selectedRange = selection
        editor.layoutIfNeeded()
        try await mounted.wait("Local markup did not attach independently of tree authority") {
            exactUTF8(buffer.inlineMarkup.source, source)
        }
        editor.setContentOffset(CGPoint(x: 0, y: 260), animated: false)
        let viewport = editor.contentOffset, bounds = editor.convert(editor.bounds, to: mounted.window)
        XCTAssertGreaterThan(viewport.y, 0)
        NSLog(treeFirst ? "HickoryUIKitParity requested-text-before-guarded-authority" : "HickoryUIKitParity requested-text-before-tree-authority")

        try await releaseGate(treeFirst ? release.appendingPathComponent("guard") : release)
        try await mounted.wait("Workspace authority reply did not settle") {
            !workspace.connecting && (mode != "confirmed" || editor.isEditable)
        }
        let retained = try await mounted.editor(buffer)
        XCTAssertTrue(workspace.currentBuffer === buffer)
        XCTAssertTrue(retained === editor)
        XCTAssertEqual(buffer.sourceEditorState?()?.identity, identity)
        XCTAssertTrue(exactUTF8(editor.text, source))
        XCTAssertEqual(editor.selectedRange, selection)
        XCTAssertEqual(editor.contentOffset.x, viewport.x, accuracy: 1)
        XCTAssertEqual(editor.contentOffset.y, viewport.y, accuracy: 1)
        XCTAssertEqual(editor.convert(editor.bounds, to: mounted.window), bounds)
        if mode != "confirmed" {
            XCTAssertTrue(buffer.readOnly)
            XCTAssertFalse(editor.isEditable)
            XCTAssertNil(buffer.savedGuard)
            XCTAssertTrue(workspace.status.contains(treeFirst ? "Source permission is unconfirmed" : "remains readable"))
        }
        if mode == "retry" || treeFirst {
            if treeFirst {
                NSLog("HickoryUIKitParity missing-startup-guard-kept-editor-read-only")
                await workspace.refresh()
            } else {
                let connected = await workspace.connect()
                XCTAssertTrue(connected, workspace.status)
            }
            try await mounted.wait("Retry did not confirm the reading already on screen") { editor.isEditable }
            let retried = try await mounted.editor(buffer)
            XCTAssertTrue(workspace.currentBuffer === buffer)
            XCTAssertTrue(retried === editor)
            XCTAssertEqual(buffer.sourceEditorState?()?.identity, identity)
            XCTAssertEqual(editor.selectedRange, selection)
            XCTAssertEqual(editor.contentOffset.x, viewport.x, accuracy: 1)
            XCTAssertEqual(editor.contentOffset.y, viewport.y, accuracy: 1)
            NSLog("HickoryUIKitParity retried-tree-authority-in-existing-editor")
        }
        if mode != "unavailable" {
            XCTAssertFalse(buffer.readOnly)
            XCTAssertNil(buffer.startupObservation)
            if let liveRoot {
                XCTAssertEqual(workspace.sourceRootAddress, liveRoot)
                let workspaceID = try XCTUnwrap(workspace.sourceWorkspaceID)
                let guardBytes = try XCTUnwrap(buffer.savedGuard)
                XCTAssertFalse(guardBytes.isEmpty)
                NSLog("HickoryUIKitParity live-startup-source-sha256=\(nativeSourceHash(source)) guard-sha256=\(nativeSourceHash(guardBytes)) workspace=\(workspaceID)")
            } else {
                XCTAssertEqual(buffer.savedGuard, "owned-startup-guard")
            }
            XCTAssertEqual(Set(workspace.files.map(\.path)), [path, "nested/sibling.txt"])
            XCTAssertTrue(editor.becomeFirstResponder())
            mounted.paste("draft", into: editor)
            try await mounted.wait("The confirmed source did not admit native Paste") {
                buffer.dirty && exactUTF8(editor.text, buffer.text)
            }
            let draft = buffer.text
            let history = try XCTUnwrap(editor.undoManager)
            history.undo()
            try await mounted.wait("Undo did not restore the identical startup bytes") {
                exactUTF8(editor.text, source) && !buffer.dirty
            }
            if treeFirst {
                XCTAssertTrue(history.canRedo)
                history.redo()
                try await mounted.wait("Redo did not restore the first authorized draft") {
                    exactUTF8(editor.text, draft) && exactUTF8(buffer.text, draft) && buffer.dirty
                }
                history.undo()
            }
        }
        NSLog("HickoryUIKitParity late-tree-authority-kept-editor-state")
    }
}

extension UIKitParityAcceptanceTests {
    func testMountedManagedTypeScriptMovePublishesExactHistory() async throws {
        let path = "notes.md", destination = "relocate.ts"
        let mounted = try await MountedIOSWorkspace(marker: ".hickory-managed-move-fixture", expected: "owned-managed-move-v1\n", path: path)
        defer { mounted.close() }
        let workspace = mounted.workspace, engine = try XCTUnwrap(workspace.engine)
        let buffer = try XCTUnwrap(workspace.currentBuffer)
        let editor = try await mounted.editor(buffer)
        let identity = try XCTUnwrap(buffer.sourceEditorState?()).identity
        let history = try XCTUnwrap(editor.undoManager)
        let original = buffer.text
        let declaration = #"function relocate(name: string) { return "Hello " + name; }"#
        let imported = #"import { relocate } from "./relocate";"#
        let importedSelection = imported + "\n"
        let call = #"console.log(relocate("Ada"));"#
        let targetSource = "export " + declaration + "\n"
        let block = declaration + "\n" + call
        let replacedBlock = imported + "\n\n" + call
        let marker = "// retained dirty\n"
        XCTAssertEqual(original.components(separatedBy: block).count, 2)
        XCTAssertTrue(original.contains("The authored prose after the declaration remains."))
        let draft = original + marker
        let moved = original.replacingOccurrences(of: block, with: replacedBlock) + marker
        mounted.paste(marker, into: editor)
        try await mounted.wait("Native Paste did not retain the managed draft") {
            buffer.dirty && exactUTF8(buffer.text, draft) && exactUTF8(editor.text, draft)
        }
        mounted.window.endEditing(true)
        try await mounted.wait("Source did not release the keyboard") { !editor.isFirstResponder }
        let selection = (draft as NSString).range(of: declaration)
        XCTAssertNotEqual(selection.location, NSNotFound)
        XCTAssertTrue(buffer.selectSourceRange?(selection, draft) == true)
        try await mounted.wait("Move selection did not reach the native editor") { editor.selectedRange == selection }
        let frame = editor.convert(editor.bounds, to: mounted.window)
        let restoration = workspace.resourceRestoration

        func checkEditor(_ source: String, selected: String, dirty: Bool) async throws {
            let retained = try await mounted.editor(buffer)
            let state = try XCTUnwrap(buffer.sourceEditorState?())
            let expected = (source as NSString).range(of: selected)
            XCTAssertNotEqual(expected.location, NSNotFound)
            XCTAssertTrue(workspace.currentBuffer === buffer)
            XCTAssertTrue(workspace.buffers[path] === buffer)
            XCTAssertTrue(retained === editor)
            XCTAssertTrue(retained.undoManager === history)
            XCTAssertEqual(state.identity, identity)
            XCTAssertEqual(retained.convert(retained.bounds, to: mounted.window), frame)
            XCTAssertTrue(exactUTF8(retained.text, source))
            XCTAssertTrue(exactUTF8(buffer.text, source))
            XCTAssertEqual(retained.selectedRange, expected)
            XCTAssertEqual(state.selection, expected)
            XCTAssertEqual(buffer.dirty, dirty)
        }
        func checkSaved(_ source: String, created: Bool) async throws {
            let files = try await engine.files()
            let file = try XCTUnwrap(MountedIOSWorkspace.file(path, in: files.tree))
            let note = try await engine.file(file)
            XCTAssertTrue(exactUTF8(note.content, source))
            let destinationFile = MountedIOSWorkspace.file(destination, in: files.tree)
            if created {
                let saved = try await engine.file(try XCTUnwrap(destinationFile))
                XCTAssertTrue(exactUTF8(saved.content, targetSource))
            } else {
                XCTAssertNil(destinationFile)
            }
        }
        func checkReview(from: String, to: String, creates: Bool, history direction: String?) throws {
            let review = try XCTUnwrap(restoration.review, restoration.notice)
            XCTAssertEqual(review.history?.direction, direction)
            XCTAssertEqual(review.save != nil, direction == nil)
            XCTAssertEqual(Set(review.patches.map(\.path)), Set([path, destination]))
            let note = try XCTUnwrap(review.patches.first { $0.path == path })
            let target = try XCTUnwrap(review.patches.first { $0.path == destination })
            XCTAssertTrue(exactUTF8(note.before?.text, from))
            XCTAssertTrue(exactUTF8(note.after?.text, to))
            XCTAssertEqual(target.before?.text, creates ? nil : targetSource)
            XCTAssertEqual(target.after?.text, creates ? targetSource : nil)
        }
        func publish() async throws -> String {
            await restoration.publish(workspace)
            XCTAssertEqual(restoration.confirmedReceipt?.adoption_current, true, restoration.notice)
            return try XCTUnwrap(restoration.lastRecovery, restoration.notice)
        }

        try mounted.command("symbol.actions")
        let changes = workspace.changes
        let title = "Move to a new file"
        for _ in 0..<100 {
            await changes.prepare(workspace)
            if changes.choices.contains(where: { $0["title"] as? String == title }) { break }
            try await Task.sleep(for: .milliseconds(100))
        }
        let index = try XCTUnwrap(changes.choices.firstIndex { $0["title"] as? String == title }, changes.notice)
        await changes.choose(index, workspace: workspace, expectedSnapshot: changes.actionSnapshot)
        try checkReview(from: draft, to: moved, creates: true, history: nil)
        try await checkSaved(original, created: false)
        try await checkEditor(draft, selected: declaration, dirty: true)
        NSLog("HickoryUIKitParity managed-typescript-move-preview-passed")

        let saved = try await publish()
        try await checkSaved(moved, created: true)
        try await checkEditor(moved, selected: importedSelection, dirty: false)
        NSLog("HickoryUIKitParity managed-typescript-move-save-passed")

        try mounted.command("workspace.undo")
        try await mounted.wait("Workspace Undo did not prepare a managed resource review") { restoration.review != nil }
        try checkReview(from: moved, to: draft, creates: false, history: "undo")
        try await checkSaved(moved, created: true)
        try await checkEditor(moved, selected: importedSelection, dirty: false)
        let inverse = try await publish()
        XCTAssertNotEqual(inverse, saved)
        try await checkSaved(original, created: false)
        try await checkEditor(draft, selected: declaration, dirty: true)
        NSLog("HickoryUIKitParity managed-typescript-move-inverse-passed")

        try mounted.command("workspace.redo")
        try await mounted.wait("Workspace Redo did not prepare a managed resource review") { restoration.review != nil }
        try checkReview(from: draft, to: moved, creates: true, history: "redo")
        try await checkSaved(original, created: false)
        try await checkEditor(draft, selected: declaration, dirty: true)
        let redo = try await publish()
        XCTAssertNotEqual(redo, inverse)
        try await checkSaved(moved, created: true)
        try await checkEditor(moved, selected: importedSelection, dirty: false)
        NSLog("HickoryUIKitParity managed-typescript-move-redo-passed")
    }

    func testMountedManagedTypeScriptDefinitionRestoresCarets() async throws {
        let destination = "relocate.ts"
        let mounted = try await MountedIOSWorkspace(marker: ".hickory-managed-move-fixture", expected: "owned-managed-move-definition-v1\n", path: "notes.md")
        defer { mounted.close() }
        let workspace = mounted.workspace
        let buffer = try XCTUnwrap(workspace.currentBuffer)
        let editor = try await mounted.editor(buffer)
        let source = buffer.text
        let targetSource = #"export function relocate(name: string) { return "Hello " + name; }"# + "\n"
        XCTAssertFalse(buffer.dirty)
        XCTAssertTrue(source.contains(#"import { relocate } from "./relocate";"#))
        XCTAssertTrue(source.hasSuffix("// retained dirty\n"))
        let callRange = (source as NSString).range(of: #"relocate("Ada")"#)
        guard callRange.location != NSNotFound else { throw EngineError(message: "The saved authored call is missing") }
        let callCaret = NSRange(location: callRange.location + 3, length: 0)
        XCTAssertEqual(callCaret.location, 179)
        XCTAssertTrue(buffer.selectSourceRange?(callCaret, source) == true)
        try await mounted.wait("The call caret did not reach the native editor") {
            editor.selectedRange == callCaret && buffer.selection == callCaret
        }
        let language = try XCTUnwrap(buffer.language)
        let declarationCaret = NSRange(location: "export function ".utf16.count, length: 0)
        func destinationResult() -> SemanticLocation? {
            language.locations.first {
                $0.path == destination && $0.line == 0 && $0.character == declarationCaret.location
            }
        }
        for _ in 0..<5 {
            try mounted.command("semantic.definition")
            try await Task.sleep(for: .milliseconds(150))
            try await mounted.wait("TypeScript did not finish Go to Definition") {
                !language.locationStatus.isEmpty && language.locationStatus != "Searching…"
            }
            if destinationResult() != nil { break }
        }
        let location = try XCTUnwrap(destinationResult(), language.locationStatus)
        XCTAssertTrue(exactUTF8(language.locationSource, source))
        XCTAssertEqual(language.locationSelection, callCaret)
        language.open(location)
        try await mounted.wait("Definition did not reveal the moved declaration") {
            workspace.currentBuffer?.file.path == destination
                && workspace.currentBuffer?.sourceEditorState?()?.selection == declarationCaret
        }
        let target = try XCTUnwrap(workspace.currentBuffer)
        let targetEditor = try await mounted.editor(target)
        XCTAssertTrue(exactUTF8(targetEditor.text, targetSource))
        XCTAssertEqual(targetEditor.selectedRange, declarationCaret)
        XCTAssertFalse(target.dirty)

        let returnRange = (targetSource as NSString).range(of: "return")
        guard returnRange.location != NSNotFound else { throw EngineError(message: "The moved declaration has no return statement") }
        let updatedTargetCaret = NSRange(location: returnRange.location, length: 0)
        XCTAssertEqual(updatedTargetCaret.location, 41)
        XCTAssertTrue(target.selectSourceRange?(updatedTargetCaret, targetSource) == true)
        try await mounted.wait("The updated declaration caret did not reach the native editor") {
            targetEditor.selectedRange == updatedTargetCaret && target.selection == updatedTargetCaret
        }
        try mounted.command("navigation.back")
        try await mounted.wait("Back did not restore the authored call caret") {
            workspace.currentBuffer === buffer && buffer.sourceEditorState?()?.selection == callCaret
        }
        let caller = try await mounted.editor(buffer)
        XCTAssertTrue(exactUTF8(caller.text, source))
        XCTAssertEqual(caller.selectedRange, callCaret)
        try mounted.command("navigation.forward")
        try await mounted.wait("Forward did not restore the updated declaration caret") {
            workspace.currentBuffer === target && target.sourceEditorState?()?.selection == updatedTargetCaret
        }
        let declarationEditor = try await mounted.editor(target)
        XCTAssertTrue(exactUTF8(declarationEditor.text, targetSource))
        XCTAssertEqual(declarationEditor.selectedRange, updatedTargetCaret)
        NSLog("HickoryUIKitParity managed-typescript-move-definition-history-passed")
    }
}

extension UIKitParityAcceptanceTests {
    private func mountRecordedTurn(_ id: String) async throws -> (MountedIOSWorkspace, AgentSession, AgentTurn) {
        let environment = ProcessInfo.processInfo.environment
        let origin = try XCTUnwrap(environment["HICKORY_IOS_PARITY_ORIGIN"])
        let root = try XCTUnwrap(environment["HICKORY_IOS_RECORDED_ROOT"])
        let workspace = Workspace()
        workspace.address = origin
        guard await workspace.connect(), exactUTF8(workspace.sourceRootAddress, root) else {
            throw EngineError(message: "Refuse an unrelated recorded-message workspace · " + workspace.status)
        }
        workspace.showUtility(.agentHistory)
        let mounted = try MountedIOSWorkspace(workspace: workspace)
        do {
            try await mounted.wait("The retained Agent turn did not mount") {
                workspace.agent.turns.contains { $0.id == id && $0.status == "ok" && $0.answer != nil }
            }
            let turn = try XCTUnwrap(workspace.agent.turns.first { $0.id == id })
            workspace.openConversation(id)
            let agent = try XCTUnwrap(workspace.agentSession(workspace.activeTab))
            XCTAssertEqual(agent.tip, id)
            return (mounted, agent, turn)
        } catch {
            mounted.close()
            throw error
        }
    }

    func testMountedRecordedCodeFencesPauseStepWatchAndContinue() async throws {
        let (mounted, agent, turn) = try await mountRecordedTurn("recorded-fence-host")
        defer { mounted.close() }
        let workspace = mounted.workspace
        let debug = try XCTUnwrap(workspace.debugger)
        let composer = try await mounted.editor(agent.draft)
        XCTAssertTrue(composer.isEditable)
        XCTAssertTrue(composer.becomeFirstResponder())
        let returnCommands = composer.keyCommands?.filter { $0.input == "\r" } ?? []
        let newline = try XCTUnwrap(returnCommands.first {
            $0.modifierFlags == .shift && $0.action == NSSelectorFromString("insertComposerNewline")
        })
        XCTAssertTrue(returnCommands.contains { $0.modifierFlags.isEmpty && $0.action == NSSelectorFromString("sendMessage") })
        composer.insertText("First line")
        XCTAssertTrue(UIApplication.shared.sendAction(try XCTUnwrap(newline.action), to: composer, from: newline, for: nil))
        composer.insertText("Second line")
        XCTAssertEqual(agent.prompt, "First line\nSecond line")
        XCTAssertTrue(composer.resignFirstResponder())
        do {
            let path = "conversation/keyboard-witness.md"
            let draft = DocumentBuffer(file: FileNode(name: "Keyboard witness", path: path, dir: false),
                                       text: FileText(path: path, content: "Unsent message", hash: ""))
            var submitted: [String] = []
            let controls = UIHostingController(rootView: LanguageEditor(buffer: draft, debugger: nil,
                submitMessage: { submitted.append(draft.text) }))
            mounted.host.addChild(controls)
            controls.view.frame = CGRect(x: 0, y: 100, width: 300, height: 100)
            mounted.host.view.addSubview(controls.view)
            controls.didMove(toParent: mounted.host)
            defer {
                controls.willMove(toParent: nil)
                controls.view.removeFromSuperview()
                controls.removeFromParent()
            }
            let control = try await mounted.editor(draft)
            XCTAssertTrue(control.becomeFirstResponder())
            let shortcut = try XCTUnwrap(control.keyCommands?.first {
                $0.input == "\r" && $0.modifierFlags.isEmpty && $0.action == NSSelectorFromString("sendMessage")
            })
            let action = try XCTUnwrap(shortcut.action)
            XCTAssertTrue(UIApplication.shared.sendAction(action, to: control, from: shortcut, for: nil))
            XCTAssertEqual(submitted, ["Unsent message"])
            control.setMarkedText("未", selectedRange: NSRange(location: 1, length: 0))
            XCTAssertNotNil(control.markedTextRange)
            XCTAssertTrue(UIApplication.shared.sendAction(action, to: control, from: shortcut, for: nil))
            XCTAssertEqual(submitted, ["Unsent message"])
            XCTAssertTrue(control.resignFirstResponder())
        }
        var sent: [[String: Any]] = []
        debug.observeRequestForTest = { sent.append($0) }
        let messages = [(RecordedMessageSide.user, turn.prompt, "42"),
                        (.assistant, try XCTUnwrap(turn.answer), "53")]
        for (side, text, expected) in messages {
            let buffer = agent.document("\(turn.id)-\(side.bufferSuffix)", text)
            let editor = try await mounted.editor(buffer)
            let identity = try XCTUnwrap(buffer.sourceEditorState?()?.identity)
            XCTAssertFalse(editor.isEditable)
            editor.selectedRange = NSRange(location: 1, length: 0)
            editor.deleteBackward()
            editor.insertText("unexpected edit")
            editor.setMarkedText("unexpected candidate", selectedRange: NSRange(location: 0, length: 0))
            let first = editor.beginningOfDocument
            let second = try XCTUnwrap(editor.position(from: first, offset: 1))
            let range = try XCTUnwrap(editor.textRange(from: first, to: second))
            editor.replace(range, withText: "unexpected replacement")
            XCTAssertTrue(exactUTF8(editor.text, text))
            XCTAssertTrue(exactUTF8(buffer.text, text))
            try await mounted.wait("Recorded code fence did not become available") {
                buffer.inlineMarkup.debug.recorded[2] != nil
            }
            let fence = try XCTUnwrap(buffer.inlineMarkup.debug.recorded[2])
            let sibling = try XCTUnwrap(buffer.inlineMarkup.debug.recorded[7])
            let requestStart = sent.count
            debug.toggle(buffer, line: fence.opening + 1)
            debug.toggle(buffer, line: sibling.opening + 1)
            XCTAssertEqual(sent.count, requestStart)
            let source = NativeRecordedMessageSource(turn: turn.id, side: side, workspace: workspace.sourceRootAddress) {
                agent.owns(buffer, turn: turn.id, side: side)
            }
            await debug.prepareRecordedFence(buffer, source: source, fence: fence)
            try await mounted.wait("Recorded \(side.rawValue) fence did not pause · " + debug.message) {
                debug.status == "paused" || debug.status == "failed"
            }
            guard debug.status == "paused" else { throw EngineError(message: debug.message) }
            XCTAssertEqual(debug.line(in: buffer.file.path), 3)
            XCTAssertTrue(debug.sourceMatches(buffer))
            let admission = sent.dropFirst(requestStart).first
            let breakpoints = admission?["breakpoints"] as? [[String: Any]]
            XCTAssertEqual(breakpoints?.compactMap { $0["line"] as? Int }, [3])
            debug.step("over")
            try await mounted.wait("Step did not reach the next authored line") { debug.line(in: buffer.file.path) == 4 }
            debug.evaluate("value + 1", watch: true)
            try await mounted.wait("Watch did not read the selected stopped frame") { debug.values["value + 1"] == expected }
            debug.step("continue")
            try await mounted.wait("Continue did not finish the selected fence") { debug.status == "finished" }
            let debugTerminal = try XCTUnwrap(debug.terminalID)
            let engine = try XCTUnwrap(workspace.engine)
            let screen = try await engine.terminalScreen(debugTerminal)
            XCTAssertTrue(screen.contains(expected))
            XCTAssertTrue(exactUTF8(editor.text, text))
            XCTAssertEqual(buffer.sourceEditorState?()?.identity, identity)
            XCTAssertFalse(buffer.dirty)
            NSLog("HickoryUIKitParity recorded-code-\(side.rawValue)-pause-step-watch-continue")
        }
        XCTAssertEqual(sent.filter { $0["op"] as? String == "start" }.count, 2)
    }

    func testMountedRecordedPatchesReviewApplyAndUndo() async throws {
        let (mounted, agent, turn) = try await mountRecordedTurn("recorded-patch")
        defer { mounted.close() }
        let workspace = mounted.workspace, review = workspace.agentProposals
        let engine = try XCTUnwrap(workspace.engine)
        let messages = [
            (RecordedMessageSide.user, turn.prompt, "author.md", "value = 1", "value = 41"),
            (.assistant, try XCTUnwrap(turn.answer), "review.txt", "saved note", "assistant draft"),
        ]
        for (side, text, path, before, after) in messages {
            let buffer = agent.document("\(turn.id)-\(side.bufferSuffix)", text)
            let editor = try await mounted.editor(buffer)
            let identity = try XCTUnwrap(buffer.sourceEditorState?()?.identity)
            XCTAssertFalse(editor.isEditable)
            try await mounted.wait("Recorded \(side.rawValue) patch did not become available") {
                buffer.inlineMarkup.debug.recordedPatches.contains(2)
            }
            let source = NativeRecordedMessageSource(turn: turn.id, side: side, workspace: workspace.sourceRootAddress) {
                agent.owns(buffer, turn: turn.id, side: side)
            }
            let file = try XCTUnwrap(workspace.workspaceFile(path))
            let saved = try await engine.file(file).content
            XCTAssertTrue(saved.contains(before))
            let expected = saved.replacingOccurrences(of: before, with: after)
            await review.prepareRecordedPatch(workspace, message: buffer, source: source, openingLine: 2)
            let sealed = try XCTUnwrap(review.value, review.notice)
            XCTAssertTrue(review.showing)
            XCTAssertEqual(sealed.material.origin_authority, "recorded \(side.rawValue) fence, source SHA-256 \(nativeSourceHash(text)); claims remain unverified")
            XCTAssertEqual(review.phase, "Reviewed only")
            XCTAssertTrue(review.canApply, review.notice)
            let target = try XCTUnwrap(workspace.buffers[path])
            XCTAssertTrue(exactUTF8(target.text, saved))
            XCTAssertFalse(target.dirty)
            if side == .user {
                XCTAssertTrue(sealed.sections.contains { $0.text.contains("generated.py") })
            }
            await review.applyDraft(workspace)
            XCTAssertTrue(exactUTF8(target.text, expected), review.notice)
            XCTAssertTrue(target.dirty)
            XCTAssertFalse(review.canApply)
            let stillSaved = try await engine.file(file).content
            XCTAssertTrue(exactUTF8(stillSaved, saved))
            review.close()
            workspace.changes.close(workspace)
            await Task.yield()
            workspace.changes.open("undo", workspace: workspace)
            XCTAssertTrue(exactUTF8(target.text, saved), workspace.changes.notice)
            XCTAssertFalse(target.dirty)
            workspace.changes.close(workspace)
            XCTAssertTrue(exactUTF8(editor.text, text))
            XCTAssertEqual(buffer.sourceEditorState?()?.identity, identity)
            XCTAssertFalse(buffer.dirty)
            NSLog("HickoryUIKitParity recorded-patch-\(side.rawValue)-review-apply-undo")
        }
    }
}
#if HICKORY_IOS_RUST_EDITOR && canImport(HickoryRustEditor)
import HickoryRustEditor

extension UIKitParityAcceptanceTests {
    func testNativeClipboardUsesWholeSourceAcrossWindows() async throws {
        let source = String(repeating: "Clipboard café 😀\r\n", count: 12_000)
        let surface = try XCTUnwrap(RustEditorSurface(text: source))
        let boardName = UIPasteboard.Name(rawValue: UUID().uuidString)
        let board = try XCTUnwrap(UIPasteboard(name: boardName, create: true))
        surface.pasteboard = board
        let scene = try XCTUnwrap(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let previous = scene.windows.first { $0.isKeyWindow }
        let window = UIWindow(windowScene: scene)
        window.frame = scene.coordinateSpace.bounds
        window.rootViewController = UIHostingController(rootView: RustEditor(surface: surface))
        window.makeKeyAndVisible()
        defer {
            UIPasteboard.remove(withName: boardName)
            window.isHidden = true
            window.rootViewController = nil
            previous?.makeKey()
        }
        window.layoutIfNeeded()
        let native = surface.editor
        XCTAssertTrue(native.becomeFirstResponder())
        XCTAssertTrue(surface.scroll(toLine: 10_000))
        let mountedBeforeSelection = surface.mountedSourceRange
        XCTAssertGreaterThan(mountedBeforeSelection.lowerBound, 0)
        native.selectAll(nil)
        let whole = NSRange(location: 0, length: source.utf16.count)
        XCTAssertEqual(surface.sourceSelection, whole)
        XCTAssertEqual(surface.mountedSourceRange, mountedBeforeSelection)
        XCTAssertEqual(native.selectedRange.length, mountedBeforeSelection.count)
        native.copy(nil)
        XCTAssertTrue(exactUTF8(board.string, source))

        surface.permitsEdit = { false }
        native.cut(nil)
        XCTAssertTrue(surface.snapshot.matchesText(source))
        surface.permitsEdit = nil
        native.cut(nil)
        XCTAssertEqual(surface.snapshot.length, 0)
        XCTAssertTrue(exactUTF8(board.string, source))
        native.undoManager?.undo()
        XCTAssertTrue(surface.snapshot.matchesText(source))
        XCTAssertEqual(surface.sourceSelection, whole)
        XCTAssertLessThanOrEqual(native.text.utf16.count, 8_192)

        board.string = "New 🐝\r\n"
        native.paste(nil)
        XCTAssertTrue(surface.snapshot.matchesText("New 🐝\r\n"))
        native.undoManager?.undo()
        XCTAssertTrue(surface.snapshot.matchesText(source))
        XCTAssertEqual(surface.sourceSelection, whole)
        XCTAssertTrue(native.isFirstResponder && native.window === window)

        let target = try XCTUnwrap(surface.snapshot.line(10_000)).lowerBound
        let small = NSRange(location: target, length: "Clipboard".utf16.count)
        XCTAssertTrue(surface.showSelection(small))
        let payload = String(repeating: "New 🐝\r\n", count: 3_000)
        let expected = (source as NSString).replacingCharacters(in: small, with: payload)
        let pasteTarget: UITextPasteConfigurationSupporting = native
        pasteTarget.paste?(itemProviders: [NSItemProvider(object: payload as NSString)])
        for _ in 0..<200 where surface.snapshot.length == source.utf16.count {
            try await Task.sleep(for: .milliseconds(10))
        }
        XCTAssertTrue(surface.snapshot.matchesText(expected))
        XCTAssertEqual(surface.sourceSelection, NSRange(location: target + payload.utf16.count, length: 0))
        XCTAssertLessThanOrEqual(native.text.utf16.count, 8_192)
        native.undoManager?.undo()
        XCTAssertTrue(surface.snapshot.matchesText(source))
        XCTAssertEqual(surface.sourceSelection, small)

        native.insertText(payload)
        XCTAssertTrue(surface.snapshot.matchesText(expected))
        XCTAssertLessThanOrEqual(native.text.utf16.count, 8_192)
        native.undoManager?.undo()
        XCTAssertTrue(surface.snapshot.matchesText(source))
    }

    func testMountedRustWorkspaceBlazorStartupAndEditing() async throws {
        let environment = ProcessInfo.processInfo.environment
        guard let origin = environment["HICKORY_IOS_BLAZOR_ORIGIN"] else {
            throw XCTSkip("Supply the isolated Blazor benchmark workspace.")
        }
        let expectedBytes = try XCTUnwrap(environment["HICKORY_IOS_BLAZOR_BYTES"].flatMap(Int.init))
        let expectedDigest = try XCTUnwrap(environment["HICKORY_IOS_BLAZOR_SHA256"])
        let workspace = Workspace()
        workspace.address = origin
        let clock = ContinuousClock()
        let start = clock.now
        let mounted = try MountedIOSWorkspace(workspace: workspace, launchFile: "README.md")
        defer { mounted.close() }
        var reading: ContinuousClock.Instant?
        try await mounted.wait("The requested README should be visible") {
            guard let buffer = workspace.currentBuffer, buffer.file.path == "README.md" else { return false }
            if reading == nil { reading = clock.now }
            guard let surface = buffer.mobileRustEditor?.surface else { return false }
            return surface.editor.window === mounted.window && !surface.editor.text.isEmpty && !buffer.visibleDebugLines.isEmpty
        }
        let visible = clock.now
        let buffer = try XCTUnwrap(workspace.currentBuffer)
        try await mounted.wait("The workspace should confirm the saved revision before editing") {
            buffer.startupObservation == nil && buffer.savedGuard?.isEmpty == false && !buffer.readOnly
        }
        let guarded = clock.now
        let source = buffer.base
        XCTAssertEqual(source.utf8.count, expectedBytes)
        XCTAssertEqual(SHA256.hash(data: Data(source.utf8)).map { String(format: "%02x", $0) }.joined(), expectedDigest)

        let surface = try XCTUnwrap(buffer.mobileRustEditor?.surface)
        let native = surface.editor
        let snapshot = surface.snapshot
        XCTAssertTrue(snapshot.matchesText(source))
        XCTAssertLessThanOrEqual(native.text.utf16.count, 8_192)
        let line = max(0, snapshot.lineCount - 51)
        let target = try XCTUnwrap(snapshot.line(line)).lowerBound
        let jumpStart = clock.now
        XCTAssertTrue(surface.scroll(toLine: line))
        mounted.host.view.layoutIfNeeded()
        func jumpState() -> String {
            let range = surface.mountedSourceRange
            let targetCaret = range.contains(target)
                ? native.position(from: native.beginningOfDocument, offset: target - range.lowerBound)
                    .map { native.caretRect(for: $0) }
                : nil
            return "target \(target) caret \(String(describing: targetCaret)), mounted \(range), viewport \(native.bounds), rows \(surface.visibleSourceRows().map(\.line))"
        }
        do {
            try await mounted.wait("Jump to source line \(line) should remain visible after native layout") {
                surface.visibleSourceRows().contains { $0.line == line }
            }
        } catch {
            print("Hickory iOS Blazor jump failure: \(jumpState())")
            throw error
        }
        let jumped = clock.now
        XCTAssertTrue(surface.showSelection(NSRange(location: target, length: 0)))
        XCTAssertTrue(native.becomeFirstResponder())
        let inputStart = clock.now
        native.insertText("!")
        let typed = clock.now
        XCTAssertTrue(buffer.dirty)
        XCTAssertEqual(buffer.selection.location, target + 1)
        XCTAssertEqual(surface.snapshot.length, snapshot.length + 1)
        XCTAssertEqual(surface.snapshot.string(in: target..<(target + 1)), "!")
        let edited = surface.snapshot
        let editedWindow = surface.mountedSourceRange
        func checkMountedBytes() throws {
            let visible = try XCTUnwrap(surface.snapshot.string(in: surface.mountedSourceRange))
            XCTAssertTrue(native.text.utf8.elementsEqual(visible.utf8))
        }
        let undoStart = clock.now
        XCTAssertTrue(buffer.undoSource?() == true)
        let undone = clock.now
        XCTAssertTrue(surface.snapshot.matchesText(source))
        XCTAssertFalse(buffer.dirty)
        XCTAssertTrue(surface.editor === native && native.window === mounted.window)
        XCTAssertEqual(surface.mountedSourceRange.lowerBound, editedWindow.lowerBound)
        try checkMountedBytes()

        func milliseconds(_ from: ContinuousClock.Instant, _ to: ContinuousClock.Instant) -> String {
            let duration = from.duration(to: to).components
            return String(format: "%.2f", Double(duration.seconds) * 1_000 + Double(duration.attoseconds) / 1e15)
        }
        let firstReading = try XCTUnwrap(reading)
        print("Hickory iOS startup: file available \(milliseconds(start, firstReading)) ms, file-to-viewport \(milliseconds(firstReading, visible)) ms")
        print("Hickory iOS Blazor \(expectedBytes) bytes, visible \(milliseconds(start, visible)) ms, guarded \(milliseconds(start, guarded)) ms, jump \(milliseconds(jumpStart, jumped)) ms, typing \(milliseconds(inputStart, typed)) ms, undo \(milliseconds(undoStart, undone)) ms")
        var undoSamples = [milliseconds(undoStart, undone)]
        var redoSamples: [String] = []
        for _ in 0..<5 {
            let redoStart = clock.now
            XCTAssertTrue(buffer.redoSource?() == true)
            redoSamples.append(milliseconds(redoStart, clock.now))
            XCTAssertTrue(surface.snapshot.hasSameText(as: edited))
            XCTAssertTrue(buffer.dirty)
            XCTAssertEqual(surface.mountedSourceRange, editedWindow)
            XCTAssertEqual(surface.sourceSelection, NSRange(location: target + 1, length: 0))
            try checkMountedBytes()
            let nextUndo = clock.now
            XCTAssertTrue(buffer.undoSource?() == true)
            undoSamples.append(milliseconds(nextUndo, clock.now))
            XCTAssertTrue(surface.snapshot.hasSameText(as: snapshot))
            XCTAssertFalse(buffer.dirty)
            XCTAssertEqual(surface.mountedSourceRange.lowerBound, editedWindow.lowerBound)
            XCTAssertEqual(surface.sourceSelection, NSRange(location: target, length: 0))
            XCTAssertTrue(surface.editor === native && native.window === mounted.window)
            try checkMountedBytes()
        }
        print("Hickory iOS Blazor Undo samples in ms \(undoSamples.joined(separator: ", ")), Redo \(redoSamples.joined(separator: ", "))")
    }

    func testUIKitRichPreviewIndexStopsAtVisibleBudgetAndKeepsSourceOrder() throws {
        typealias Block = MobileRustWorkspaceEditor.RichBlock
        func equation(at offset: Int, id: Int? = nil) -> Block {
            .equation(InlineEquation(line: offset, range: NSRange(location: id ?? offset, length: 1), body: "x",
                                     presentationRange: NSRange(location: offset, length: 3)))
        }
        let duplicate = equation(at: 4_999, id: 30_000)
        let index = MobileRustWorkspaceEditor.RichBlockIndex((0..<20_000).map { equation(at: $0) } + [duplicate])
        var visited: [Int] = []
        let nearest = index.nearest(in: 0..<20_000, inlineWindow: 4_900..<5_100, to: 5_000, limit: 8) { block in
            visited.append(block.range.location)
            return ![5_000, 4_998].contains(block.range.location)
        }
        XCTAssertEqual(visited, [5_000, 4_999, 4_999, 5_001, 4_998, 5_002, 4_997, 5_003, 4_996, 5_004])
        XCTAssertEqual(nearest.map(\.range.location), [4_999, 4_999, 5_001, 5_002, 4_997, 5_003, 4_996, 5_004])
        XCTAssertEqual(nearest.prefix(2).map(\.key), [equation(at: 4_999).key, duplicate.key])
        XCTAssertEqual(index.matching(duplicate)?.key, duplicate.key)
        XCTAssertNil(index.matching(equation(at: 4_999, id: 30_001)))
        XCTAssertTrue(index.nearest(in: 0..<20_000, inlineWindow: 20_000..<20_100, to: 20_000, limit: 8) { _ in true }.isEmpty)
        var clipped: [Int] = []
        _ = index.nearest(in: 0..<20_000, inlineWindow: 7_000..<7_002, to: 7_000, limit: 8) { block in
            clipped.append(block.range.location)
            return true
        }
        XCTAssertEqual(clipped, [7_000, 7_001])
    }

    func testUIKitInstallsRichPreviewSpacingInOneTextStorageEdit() throws {
        let source = "Intro: $x^2$ here.\r\n<h:math>y^2</h:math>\r\nFollowing text.\r\n"
        let font = UIFont.monospacedSystemFont(ofSize: 13, weight: .regular)
        let surface = try XCTUnwrap(RustEditorSurface(text: source, font: font))
        let snapshot = surface.snapshot
        let selection = surface.sourceSelection
        let top = surface.topVisibleSourceOffset
        let text = source as NSString
        let block = text.range(of: "<h:math>y^2</h:math>")
        let inline = text.range(of: "$x^2$")
        let storage = surface.editor.textStorage
        @MainActor final class Updates { var count = 0 }
        let updates = Updates()
        let token = NotificationCenter.default.addObserver(forName: NSTextStorage.didProcessEditingNotification,
                                                            object: storage, queue: nil) { _ in
            MainActor.assumeIsolated { updates.count += 1 }
        }
        defer { NotificationCenter.default.removeObserver(token) }
        let blockHeights: [NSRange: CGFloat] = [block: 64]
        let inlineSizes = [inline: CGSize(width: 24, height: 20)]
        surface.presentRichPreviews(blockHeights: blockHeights, inlineSizes: inlineSizes, in: snapshot)
        XCTAssertEqual(updates.count, 1)
        let paragraph = storage.attribute(.paragraphStyle, at: block.location, effectiveRange: nil) as? NSParagraphStyle
        XCTAssertEqual(paragraph?.paragraphSpacing, 72)
        XCTAssertEqual(storage.attribute(.foregroundColor, at: inline.location, effectiveRange: nil) as? UIColor, .clear)
        surface.presentRichPreviews(blockHeights: blockHeights, inlineSizes: inlineSizes, in: snapshot)
        let foreign = try XCTUnwrap(RustEditorSurface(text: source, font: font))
        surface.presentRichPreviews(blockHeights: [:], inlineSizes: [:], in: foreign.snapshot)
        XCTAssertEqual(updates.count, 1, "Repeated measurements and foreign revisions leave TextKit alone.")
        surface.presentRichPreviews(blockHeights: [:], inlineSizes: [:], in: snapshot)
        XCTAssertEqual(updates.count, 2)
        XCTAssertEqual(surface.sourceSelection, selection)
        XCTAssertEqual(surface.topVisibleSourceOffset, top)
        XCTAssertTrue(surface.snapshot.matchesText(source))
    }

    func testMountedRustWorkspaceShowsOpeningGridBeforeExactParse() async throws {
        let header = "| Name | Value |"
        let source = "Opening source 🐝\r\n\r\n" + header + "\r\n| --- | --- |\r\n| café | two |\r\n\r\n"
            + String(repeating: "A **measured** result with Unicode Δ and an exact source position.\r\n", count: 30_000)
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let scene = try XCTUnwrap(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let previous = scene.windows.first { $0.isKeyWindow }
        let window = UIWindow(windowScene: scene)
        window.frame = scene.coordinateSpace.bounds
        window.rootViewController = UIHostingController(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        window.makeKeyAndVisible()
        defer { window.isHidden = true; window.rootViewController = nil; previous?.makeKey() }
        let key = "rust-table:\((source as NSString).range(of: header).location)"
        func grid() -> UIView? {
            buffer.mobileRustEditor?.surface.editor.subviews.first { $0.accessibilityIdentifier == key }
        }
        func spreadsheet(_ view: UIView) -> WKWebView? {
            if let web = view as? WKWebView { return web }
            return view.subviews.lazy.compactMap { spreadsheet($0) }.first
        }
        for _ in 0..<500 where grid() == nil { try await Task.sleep(for: .milliseconds(10)) }
        let opening = try XCTUnwrap(grid())
        let surface = try XCTUnwrap(buffer.mobileRustEditor?.surface)
        // The opening grid can be attached before UIKit lays out its editor.
        // Establish a real source position before comparing the two views.
        window.layoutIfNeeded()
        surface.view.layoutIfNeeded()
        surface.editor.layoutIfNeeded()
        let selection = surface.sourceSelection
        let top = try XCTUnwrap(surface.topVisibleSourceOffset)
        XCTAssertFalse(exactUTF8(buffer.inlineMarkup.source, source))
        XCTAssertNil(spreadsheet(opening))
        for _ in 0..<1_000 {
            opening.layoutIfNeeded()
            if spreadsheet(opening) != nil { break }
            try await Task.sleep(for: .milliseconds(10))
        }
        XCTAssertTrue(exactUTF8(buffer.inlineMarkup.source, source), "The complete parse should finish")
        XCTAssertNotNil(spreadsheet(opening), "The existing grid should mount its spreadsheet after the full parse")
        XCTAssertTrue(grid() === opening && surface.editor.window === window)
        XCTAssertTrue(surface.snapshot.matchesText(source))
        XCTAssertEqual(surface.sourceSelection, selection)
        XCTAssertEqual(surface.topVisibleSourceOffset, top)
    }

    func testMountedRustWorkspacePairsDelimitersAndKeepsLiteralInput() async throws {
        let source = "Notes 🧪\r\n\r\n```python\r\n  call\r\n  # note\r\n```\r\n"
        let path = "nested.md"
        let file = FileNode(name: path, path: path, dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: path, content: source, hash: "fixture"))
        buffer.usesMobileRustEditor = true
        let scene = try XCTUnwrap(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let previous = scene.windows.first { $0.isKeyWindow }
        let window = UIWindow(windowScene: scene)
        window.frame = scene.coordinateSpace.bounds
        window.rootViewController = UIHostingController(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        window.makeKeyAndVisible()
        defer { window.isHidden = true; window.rootViewController = nil; previous?.makeKey() }
        for _ in 0..<100 where buffer.mobileRustEditor?.surface.editor.window !== window {
            try await Task.sleep(for: .milliseconds(10))
        }
        let surface = try XCTUnwrap(buffer.mobileRustEditor?.surface)
        let editor = surface.editor
        XCTAssertTrue(editor.becomeFirstResponder())
        let end = NSMaxRange((source as NSString).range(of: "call"))
        let caret = NSRange(location: end, length: 0)
        XCTAssertTrue(surface.showSelection(caret))
        let prepareCompletion = surface.prepareSourceInput
        var offered = 0
        surface.prepareSourceInput = { _, input in
            offered += 1
            return input == "[" ? "" : nil
        }
        defer { surface.prepareSourceInput = prepareCompletion }
        editor.insertText("[")
        XCTAssertTrue(surface.snapshot.matchesText(source))
        XCTAssertEqual(offered, 1, "Completion owns the typed opener before pairing")
        editor.insertText("(")
        XCTAssertEqual(offered, 2)
        let paired = source.replacingOccurrences(of: "call", with: "call()")
        XCTAssertTrue(surface.snapshot.matchesText(paired))
        XCTAssertEqual(surface.sourceSelection, NSRange(location: end + 1, length: 0))
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(surface.snapshot.matchesText(source))
        XCTAssertEqual(surface.sourceSelection, caret)

        editor.insertText("(")
        editor.deleteBackward()
        XCTAssertTrue(surface.snapshot.matchesText(source))
        editor.insertText("(")
        let beforeCorrection = offered
        editor.insertText("y")
        XCTAssertEqual(offered, beforeCorrection + 1, "Native insertion does not offer the key twice")
        editor.deleteBackward()
        editor.insertText("x")
        editor.insertText(")")
        let called = source.replacingOccurrences(of: "call", with: "call(x)")
        XCTAssertTrue(surface.snapshot.matchesText(called))
        XCTAssertEqual(surface.sourceSelection, NSRange(location: end + 3, length: 0))

        editor.paste(itemProviders: [NSItemProvider(object: "(" as NSString)])
        let pasted = source.replacingOccurrences(of: "call", with: "call(x)(")
        for _ in 0..<100 where !surface.snapshot.matchesText(pasted) {
            try await Task.sleep(for: .milliseconds(10))
        }
        XCTAssertTrue(surface.snapshot.matchesText(pasted))
        XCTAssertEqual(surface.sourceSelection, NSRange(location: end + 4, length: 0))

        editor.setMarkedText("[", selectedRange: NSRange(location: 1, length: 0))
        XCTAssertNotNil(editor.markedTextRange)
        editor.unmarkText()
        XCTAssertTrue(surface.snapshot.matchesText(source.replacingOccurrences(of: "call", with: "call(x)([")))
    }

    func testMountedRustWorkspaceCompletionMirrorsLinkedFieldsAndRestoresHistory() async throws {
        let source = "va\n"
        let file = FileNode(name: "fields.py", path: "fields.py", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        buffer.usesMobileRustEditor = true
        let scene = try XCTUnwrap(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let previous = scene.windows.first { $0.isKeyWindow }
        let window = UIWindow(windowScene: scene)
        window.frame = scene.coordinateSpace.bounds
        window.rootViewController = UIHostingController(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        window.makeKeyAndVisible()
        defer { window.isHidden = true; window.rootViewController = nil; previous?.makeKey() }
        for _ in 0..<100 where buffer.mobileRustEditor?.surface.editor.window !== window {
            try await Task.sleep(for: .milliseconds(10))
        }
        let surface = try XCTUnwrap(buffer.mobileRustEditor?.surface)
        let editor = surface.editor
        XCTAssertTrue(editor.becomeFirstResponder())
        let caret = NSRange(location: 2, length: 0)
        XCTAssertTrue(surface.showSelection(caret))
        let zero = ["line": 0, "character": 0]
        let item: [String: Any] = [
            "label": "value", "insertTextFormat": 2, "insertText": "value(${1:arg}, $1) + ${2:tail}$0",
            "additionalTextEdits": [["range": ["start": zero, "end": zero], "newText": "# import\n"]],
        ]
        let fields = [
            SnippetField(index: 1, from: 6, to: 9, choices: [], id: 0),
            SnippetField(index: 1, from: 11, to: 14, choices: [], id: 1),
            SnippetField(index: 2, from: 18, to: 22, choices: [], id: 2),
            SnippetField(index: 0, from: 22, to: 22, choices: [], id: 3),
        ]
        let expansion = CompletionExpansion(text: "value(arg, arg) + tail",
            selection: CompletionSelection(from: 6, to: 9), fields: fields)
        let draft = try planCompletion(languageURI(file.path), item: item, snapshot: SourceSnapshot(text: source, writable: true),
            from: 0, to: caret.location, expansion: expansion)
        let apply = try XCTUnwrap(buffer.applyCompletionDraft)
        let initial = "# import\nvalue(arg, arg) + tail\n"
        XCTAssertTrue(apply(draft, caret))
        XCTAssertTrue(surface.snapshot.matchesText(initial))
        XCTAssertEqual(surface.sourceSelection, NSRange(location: 15, length: 3))
        XCTAssertFalse(apply(draft, caret))
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(surface.snapshot.matchesText(source))
        XCTAssertEqual(surface.sourceSelection, caret)
        XCTAssertFalse(buffer.snippets.isActive)
        XCTAssertTrue(buffer.redoSource?() == true)
        XCTAssertTrue(surface.snapshot.matchesText(initial))
        XCTAssertEqual(surface.sourceSelection, NSRange(location: 15, length: 3))
        XCTAssertEqual(buffer.snippets.active?.active, 1)

        editor.insertText("cat")
        let typed = "# import\nvalue(cat, cat) + tail\n"
        XCTAssertTrue(surface.snapshot.matchesText(typed))
        XCTAssertEqual(surface.sourceSelection, NSRange(location: 18, length: 0))
        XCTAssertTrue(surface.showSelection(NSRange(location: 15, length: 3)))
        editor.setMarkedText("候", selectedRange: NSRange(location: 1, length: 0))
        XCTAssertTrue(surface.isComposingText)
        XCTAssertTrue(surface.snapshot.matchesText(typed))
        editor.setMarkedText("犬", selectedRange: NSRange(location: 1, length: 0))
        XCTAssertTrue(surface.snapshot.matchesText(typed))
        editor.unmarkText()
        let committed = "# import\nvalue(犬, 犬) + tail\n"
        XCTAssertTrue(surface.snapshot.matchesText(committed))
        XCTAssertEqual(surface.sourceSelection, NSRange(location: 16, length: 0))
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(surface.snapshot.matchesText(typed))
        XCTAssertEqual(surface.sourceSelection, NSRange(location: 15, length: 3))
        XCTAssertTrue(buffer.redoSource?() == true)
        XCTAssertTrue(surface.snapshot.matchesText(committed))
        XCTAssertEqual(buffer.snippets.active?.active, 1)

        editor.insertText("\t")
        XCTAssertEqual(surface.sourceSelection, NSRange(location: 23, length: 4))
        XCTAssertEqual(buffer.snippets.active?.active, 2)
        XCTAssertTrue(buffer.snippets.move(-1))
        XCTAssertEqual(surface.sourceSelection, NSRange(location: 15, length: 1))
        editor.insertText("aaa")
        XCTAssertTrue(surface.showSelection(NSRange(location: 16, length: 0)))
        editor.deleteBackward()
        XCTAssertTrue(surface.snapshot.matchesText("# import\nvalue(aa, aa) + tail\n"))
        XCTAssertEqual(surface.sourceSelection, NSRange(location: 15, length: 0))
        XCTAssertTrue(editor.isFirstResponder && editor.window === window)
        XCTAssertEqual(buffer.base, source)
    }

    func testMountedRustWorkspaceReplacesDistantFindMatchesInOneUndoStep() async throws {
        let head = String(repeating: "ordinary authored source\r\n", count: 2_500)
        let filler = String(repeating: "unchanged source stays readable during indexing\r\n", count: 620_000)
        let source = head + "FFI 🐝\r\n" + filler + "Tail ﬃ\r\n"
        let file = FileNode(name: "find-large.md", path: "find-large.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let scene = try XCTUnwrap(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let previous = scene.windows.first { $0.isKeyWindow }
        let window = UIWindow(windowScene: scene)
        window.frame = scene.coordinateSpace.bounds
        window.rootViewController = UIHostingController(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        window.makeKeyAndVisible()
        defer { window.isHidden = true; window.rootViewController = nil; previous?.makeKey() }
        for _ in 0..<300 {
            if buffer.mobileRustEditor?.surface.editor.window === window { break }
            try await Task.sleep(for: .milliseconds(10))
        }
        let surface = try XCTUnwrap(buffer.mobileRustEditor?.surface)
        XCTAssertTrue(surface.editor.window === window)
        let captured = buffer.searchSourceRevision
        XCTAssertTrue(captured.isRetained)
        XCTAssertFalse(captured.hasMaterializedText)
        let request = NativeSearchRequest(source: captured, query: "ﬃ", replacement: "updated",
                                          caseSensitive: false, regex: false)
        let result = await Task.detached { nativeSearch(request) }.value
        XCTAssertEqual(result.error, "")
        XCTAssertEqual(result.edits.map(\.range.length), [3, 1])
        XCTAssertFalse(captured.hasMaterializedText)
        let first = try XCTUnwrap(result.edits.first), last = try XCTUnwrap(result.edits.last)
        let select = try XCTUnwrap(buffer.selectRetainedSearchRange)
        let apply = try XCTUnwrap(buffer.applyRetainedSearchEdits)
        XCTAssertTrue(select(last.range, captured))
        XCTAssertEqual(surface.sourceSelection, last.range)
        let split = NativeSourceEdit(range: NSRange(location: NSMaxRange(first.range) + 2, length: 1), text: "bad")
        XCTAssertFalse(apply([first, split], captured))
        buffer.file.generated_by = "fixture"
        XCTAssertFalse(apply(result.edits, captured))
        buffer.file.generated_by = nil
        buffer.saving = true
        XCTAssertFalse(apply(result.edits, captured))
        buffer.saving = false
        XCTAssertTrue(surface.editor.becomeFirstResponder())
        surface.editor.setMarkedText("候", selectedRange: NSRange(location: 1, length: 0))
        XCTAssertTrue(surface.isComposingText)
        XCTAssertFalse(apply(result.edits, captured))
        surface.editor.setMarkedText("ﬃ", selectedRange: NSRange(location: 1, length: 0))
        // End composition without a new authored change before reopening the saved source.
        surface.editor.unmarkText()
        if !captured.matches(source) || !surface.snapshot.matchesText(source) {
            _ = buffer.undoSource?()
        }
        XCTAssertTrue(surface.snapshot.matchesText(source))
        XCTAssertTrue(select(last.range, captured))
        XCTAssertTrue(apply(result.edits, captured))
        XCTAssertFalse(captured.hasMaterializedText)
        XCTAssertFalse(buffer.sourceRevision.hasMaterializedText)
        XCTAssertFalse(apply(result.edits, captured))
        XCTAssertFalse(select(first.range, captured))
        let expected = head + "updated 🐝\r\n" + filler + "Tail updated\r\n"
        XCTAssertTrue(surface.snapshot.matchesText(expected))
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(surface.snapshot.matchesText(source))
        XCTAssertEqual(surface.sourceSelection, last.range)
        XCTAssertTrue(buffer.redoSource?() == true)
        XCTAssertTrue(surface.snapshot.matchesText(expected))
        XCTAssertTrue(surface.editor.window === window)
    }

    #if HICKORY_EDITOR_COLLABORATION
    func testUIKitReplacementBatchAndUndoEachSendOneReplicaUpdate() throws {
        let seed = try XCTUnwrap(RustEditorSurface(replica: RustEditorReplica(clientID: 101, localHistory: false)))
        let local = try XCTUnwrap(RustEditorSurface(replica: RustEditorReplica(clientID: 102)))
        let peer = try XCTUnwrap(RustEditorSurface(replica: RustEditorReplica(clientID: 103)))
        let source = "one\r\n🐝 middle\r\none\r\n"
        var seedPacket: Data?
        seed.didProduceUpdate = { seedPacket = $0 }
        XCTAssertTrue(seed.replaceBatch([EditorReplacement(range: 0..<0, text: source)], in: seed.snapshot))
        XCTAssertTrue(local.applyRemote(try XCTUnwrap(seedPacket)))
        XCTAssertTrue(peer.applyRemote(try XCTUnwrap(seedPacket)))
        var packets: [Data] = []
        local.didProduceUpdate = { packets.append($0) }
        let last = source.utf16.count - 5
        XCTAssertTrue(local.replaceBatch([EditorReplacement(range: 0..<3, text: "two"),
            EditorReplacement(range: last..<(last + 3), text: "three")], in: local.snapshot))
        XCTAssertEqual(packets.count, 1)
        XCTAssertTrue(peer.applyRemote(try XCTUnwrap(packets.first)))
        var peerPacket: Data?
        peer.didProduceUpdate = { peerPacket = $0 }
        XCTAssertTrue(peer.replaceBatch([EditorReplacement(range: 0..<0, text: "peer "),
            EditorReplacement(range: 8..<8, text: "kept ")], in: peer.snapshot))
        XCTAssertTrue(local.applyRemote(try XCTUnwrap(peerPacket)))
        let combined = "peer two\r\n🐝 kept middle\r\nthree\r\n"
        func contents(_ surface: RustEditorSurface) -> String? {
            let current = surface.snapshot
            return current.string(in: 0..<current.length)
        }
        XCTAssertEqual(contents(local), combined)
        local.editor.undoManager?.undo()
        XCTAssertEqual(packets.count, 2)
        XCTAssertTrue(peer.applyRemote(try XCTUnwrap(packets.last)))
        // Yrs places its restored original item before the later insertion
        // anchored at the replaced edge. Both peer insertions survive.
        let undone = "onepeer \r\n🐝 kept middle\r\none\r\n"
        XCTAssertEqual(contents(local), undone)
        XCTAssertEqual(contents(peer), undone)
        local.editor.undoManager?.redo()
        XCTAssertEqual(packets.count, 3)
        XCTAssertTrue(peer.applyRemote(try XCTUnwrap(packets.last)))
        XCTAssertEqual(contents(local), combined)
        XCTAssertEqual(contents(peer), combined)
    }
    #endif

    func testMountedRustWorkspaceEditsDistantTableAndUndoesInPlace() async throws {
        let tableText = "| Name | Value |\n| --- | --- |\n| alpha | two |\n| beta | nine |"
        let original = "Start 🐝\r\n" + String(repeating: "Separating authored line.\r\n", count: 9_000)
            + "\r\n" + tableText + "\r\n\r\nAfter the table.\r\n"
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: original, hash: "fixture"))
        let scene = try XCTUnwrap(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let previous = scene.windows.first { $0.isKeyWindow }
        let window = UIWindow(windowScene: scene)
        window.frame = scene.coordinateSpace.bounds
        window.rootViewController = UIHostingController(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        window.makeKeyAndVisible()
        defer { window.isHidden = true; window.rootViewController = nil; previous?.makeKey() }

        for _ in 0..<300 {
            if buffer.mobileRustEditor?.surface.editor.window === window { break }
            try await Task.sleep(for: .milliseconds(10))
        }
        let surface = try XCTUnwrap(buffer.mobileRustEditor?.surface)
        let originalSelection = surface.sourceSelection
        let tableRange = (original as NSString).range(of: tableText)
        let tableLine = try XCTUnwrap(surface.snapshot.line(at: tableRange.location))
        XCTAssertTrue(surface.scroll(toLine: tableLine))
        XCTAssertEqual(surface.sourceSelection, originalSelection)

        func webView(_ view: UIView) -> WKWebView? {
            if let web = view as? WKWebView { return web }
            return view.subviews.lazy.compactMap { webView($0) }.first
        }
        let key = "rust-table:\(tableRange.location)"
        var loaded: WKWebView?
        for _ in 0..<300 {
            if let grid = surface.editor.subviews.first(where: { $0.accessibilityIdentifier == key }),
               let web = webView(grid),
               (try? await web.evaluateJavaScript("Array.from(document.querySelectorAll('.table-panel__cell')).some(c => c.textContent.trim() === 'two')")) as? Bool == true {
                loaded = web
                break
            }
            try await Task.sleep(for: .milliseconds(25))
        }
        let web = try XCTUnwrap(loaded, "The distant grid should load the bundled spreadsheet")
        func editCell(_ prior: String, to replacement: String, usingKeyboard: Bool = false) async throws {
            let activation = usingKeyboard
                ? "new KeyboardEvent('keydown', {key:'Enter', bubbles:true})"
                : "new MouseEvent('dblclick', {bubbles:true})"
            _ = try await web.evaluateJavaScript("""
                Array.from(document.querySelectorAll('.table-panel__cell')).find(c => c.textContent.trim() === '\(prior)')
                  .dispatchEvent(\(activation)); null
                """)
            for _ in 0..<100 {
                if (try? await web.evaluateJavaScript("Boolean(document.querySelector('.table-panel__input'))")) as? Bool == true { break }
                try await Task.sleep(for: .milliseconds(10))
            }
            _ = try await web.evaluateJavaScript("""
                var field = document.querySelector('.table-panel__input');
                Object.getOwnPropertyDescriptor(HTMLInputElement.prototype, 'value').set.call(field, '\(replacement)');
                field.dispatchEvent(new Event('input', {bubbles:true})); null
                """)
            _ = try await web.evaluateJavaScript("""
                document.querySelector('.table-panel__input')
                  .dispatchEvent(new KeyboardEvent('keydown', {key:'Enter', bubbles:true})); null
                """)
        }
        try await editCell("two", to: "three")
        let edited = original.replacingOccurrences(of: "| alpha | two |", with: "| alpha | three |")
        var selected: String?
        for _ in 0..<200 {
            selected = (try? await web.evaluateJavaScript("document.querySelector('.table-panel__cell--selected')?.textContent.trim()")) as? String
            let acknowledged = (try? await web.evaluateJavaScript("Array.from(document.querySelectorAll('.table-panel__cell')).some(c => c.textContent.trim() === 'three')")) as? Bool
            if selected == "nine", acknowledged == true { break }
            try await Task.sleep(for: .milliseconds(10))
        }
        XCTAssertTrue(buffer.sourceRevision.matches(edited))
        XCTAssertTrue(surface.snapshot.matchesText(edited))
        XCTAssertEqual(surface.sourceSelection, originalSelection)
        XCTAssertGreaterThan(surface.mountedSourceRange.lowerBound, original.utf16.count / 2)
        XCTAssertFalse(buffer.applyTableEdit?(NativeSourceEdit(range: tableRange, text: "stale"), original) == true)
        let grid = try XCTUnwrap(surface.editor.subviews.first { $0.accessibilityIdentifier == key })
        XCTAssertTrue(webView(grid) === web)
        XCTAssertEqual(selected, "nine")
        try await editCell("nine", to: "ten", usingKeyboard: true)
        let again = edited.replacingOccurrences(of: "| beta | nine |", with: "| beta | ten |")
        for _ in 0..<200 {
            if buffer.sourceRevision.matches(again) { break }
            try await Task.sleep(for: .milliseconds(10))
        }
        XCTAssertTrue(surface.snapshot.matchesText(again))
        for _ in 0..<400 {
            if exactUTF8(buffer.inlineMarkup.source, again) { break }
            try await Task.sleep(for: .milliseconds(25))
        }
        _ = try XCTUnwrap(exactUTF8(buffer.inlineMarkup.source, again) ? buffer.inlineMarkup : nil)
        let reparsedGrid = try XCTUnwrap(surface.editor.subviews.first { $0.accessibilityIdentifier == key })
        XCTAssertTrue(reparsedGrid === grid && webView(reparsedGrid) === web)
        XCTAssertEqual(buffer.undoSource?(), true)
        XCTAssertTrue(surface.snapshot.matchesText(edited))
        XCTAssertEqual(buffer.undoSource?(), true)
        XCTAssertTrue(surface.snapshot.matchesText(original))
        XCTAssertFalse(buffer.dirty)
        XCTAssertEqual(surface.sourceSelection, originalSelection)
        XCTAssertGreaterThan(surface.mountedSourceRange.lowerBound, original.utf16.count / 2)
    }

    func testMountedRustWorkspaceDoesNotMountEquationsOutsideWrappedViewport() async throws {
        let near = "$a^2$", far = "$b^2$"
        let source = "Introduction\n\nStart " + String(repeating: "more words ", count: 15)
            + near + " " + String(repeating: "more words ", count: 200)
            + " before " + far + " after." + String(repeating: "\nFollowing prose.", count: 13_000)
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "fixture"))
        let scene = try XCTUnwrap(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let previous = scene.windows.first { $0.isKeyWindow }
        let window = UIWindow(windowScene: scene)
        window.frame = scene.coordinateSpace.bounds
        window.rootViewController = UIHostingController(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        window.makeKeyAndVisible()
        defer { window.isHidden = true; window.rootViewController = nil; previous?.makeKey() }

        for _ in 0..<250 {
            if buffer.mobileRustEditor?.surface.editor.window === window { break }
            try await Task.sleep(for: .milliseconds(10))
        }
        let surface = try XCTUnwrap(buffer.mobileRustEditor?.surface)
        let editor = surface.editor
        XCTAssertTrue(editor.window === window)
        let nearOffset = (source as NSString).range(of: near).location
        let farOffset = (source as NSString).range(of: far).location
        let snapshot = surface.snapshot
        let mounted = surface.mountedSourceRange
        XCTAssertTrue(surface.scroll(toLine: 0))
        XCTAssertEqual(snapshot.line(at: nearOffset), snapshot.line(at: farOffset))
        XCTAssertTrue(mounted.contains(farOffset))
        func renderer(at offset: Int) -> UIView? {
            editor.subviews.first { $0.accessibilityIdentifier == "rust-inline-equation:\(offset + 1)" }
        }
        func webView(in view: UIView) -> WKWebView? {
            if let web = view as? WKWebView { return web }
            return view.subviews.lazy.compactMap { webView(in: $0) }.first
        }
        func waitForRenderer(at offset: Int, formula: String) async throws -> UIView {
            for _ in 0..<500 {
                if let view = renderer(at: offset), view.alpha == 1, view.frame.intersects(editor.bounds),
                   let web = webView(in: view),
                   let rendered = try? await web.evaluateJavaScript("""
                     document.querySelector('.katex .katex-html') &&
                       document.querySelector('.katex annotation[encoding="application/x-tex"]')?.textContent
                     """),
                   rendered as? String == formula {
                    return view
                }
                try await Task.sleep(for: .milliseconds(25))
            }
            XCTFail("No visible KaTeX output for \(formula) at \(offset). Viewport \(editor.bounds), source \(String(describing: surface.visibleInlineSourceRange())), renderer \(String(describing: renderer(at: offset)?.frame)).")
            return try XCTUnwrap(renderer(at: offset))
        }
        let first = try await waitForRenderer(at: nearOffset, formula: "a^2")
        XCTAssertTrue(first.frame.intersects(editor.bounds))
        XCTAssertFalse(try XCTUnwrap(surface.visibleInlineSourceRange()).contains(farOffset))
        XCTAssertNil(renderer(at: farOffset))

        let selection = surface.sourceSelection
        let fraction = (Double(farOffset) + 0.5) / Double(snapshot.length)
        XCTAssertTrue(surface.scroll(toDocumentFraction: fraction))
        let second = try await waitForRenderer(at: farOffset, formula: "b^2")
        XCTAssertTrue(second.frame.intersects(editor.bounds))
        XCTAssertNil(first.superview)
        XCTAssertEqual(surface.mountedSourceRange, mounted)
        XCTAssertEqual(surface.sourceSelection, selection)
        XCTAssertTrue(surface.snapshot.matchesText(source))
        XCTAssertFalse(buffer.dirty)
    }

    func testMountedRustWorkspaceStylesDistantWindowsWithoutChangingSource() async throws {
        let firstEquation = "<h:math>x^2</h:math>"
        let farEquation = "<h:math>y^2</h:math>"
        let inlineEquation = "$z^2$"
        let original = "# First heading\r\n\r\n**Bold** with `code`.\r\n" + firstEquation + "\r\n"
            + String(repeating: "An authored line above the far heading.\r\n", count: 6_000)
            + "\r\n# Far heading\r\nCompare " + inlineEquation + " with source.\r\n"
            + farEquation + "\r\nFollowing the equation.\r\n"
        let file = FileNode(name: "README.md", path: "README.md", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: original, hash: "fixture"))
        let scene = try XCTUnwrap(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let previous = scene.windows.first { $0.isKeyWindow }
        let window = UIWindow(windowScene: scene)
        window.frame = scene.coordinateSpace.bounds
        window.rootViewController = UIHostingController(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        window.makeKeyAndVisible()
        defer { window.isHidden = true; window.rootViewController = nil; previous?.makeKey() }

        for _ in 0..<300 {
            if buffer.mobileRustEditor?.surface.editor.window === window { break }
            try await Task.sleep(for: .milliseconds(10))
        }
        let surface = try XCTUnwrap(buffer.mobileRustEditor?.surface)
        let editor = surface.editor
        XCTAssertTrue(editor.window === window)
        let snapshot = surface.snapshot
        func equationPreview(_ source: String) async throws -> UIView {
            let sourceOffset = (original as NSString).range(of: source).location
            let id = sourceOffset + "<h:math>".utf16.count
            let identifier = "rust-display-equation:\(id)"
            for _ in 0..<500 {
                if let view = editor.subviews.first(where: { $0.accessibilityIdentifier == identifier && $0.alpha == 1 }) {
                    let local = sourceOffset - surface.mountedSourceRange.lowerBound
                    let paragraph = editor.textStorage.attribute(.paragraphStyle, at: local, effectiveRange: nil) as? NSParagraphStyle
                    XCTAssertEqual(paragraph?.paragraphSpacing, view.frame.height + 8)
                    return view
                }
                try await Task.sleep(for: .milliseconds(10))
            }
            let mounted = editor.subviews.compactMap(\.accessibilityIdentifier).filter { $0.hasPrefix("rust-display-equation:") }
            let range = NSRange(location: sourceOffset, length: source.utf16.count)
            let frame = surface.blockPreviewFrame(after: range, height: 1)
            return try XCTUnwrap(nil as UIView?, "The display equation did not render: \(source), mounted: \(mounted), window: \(surface.mountedSourceRange), frame: \(String(describing: frame))")
        }
        let firstPreview = try await equationPreview(firstEquation)
        let firstFont = editor.textStorage.attribute(.font, at: 0, effectiveRange: nil) as? UIFont
        XCTAssertEqual(firstFont?.pointSize, 23)
        let code = (editor.text as NSString).range(of: "`code`")
        XCTAssertNotEqual(code.location, NSNotFound)
        if code.location != NSNotFound {
            XCTAssertEqual(editor.textStorage.attribute(.backgroundColor, at: code.location, effectiveRange: nil) as? UIColor,
                           UIColor.secondarySystemBackground)
        }
        let far = (original as NSString).range(of: "# Far heading").location
        let selection = NSRange(location: far, length: 0)
        XCTAssertTrue(surface.showSelection(selection))
        XCTAssertTrue(editor.becomeFirstResponder())
        let local = (editor.text as NSString).range(of: "# Far heading").location
        XCTAssertNotEqual(local, NSNotFound)
        if local != NSNotFound {
            XCTAssertEqual((editor.textStorage.attribute(.font, at: local, effectiveRange: nil) as? UIFont)?.pointSize, 23)
        }
        XCTAssertEqual(surface.sourceSelection, selection)
        let farBlock = (original as NSString).range(of: farEquation)
        let farBlockLine = try XCTUnwrap(snapshot.line(at: farBlock.location))
        let beforeEquationSeek = surface.mountedSourceRange
        XCTAssertTrue(surface.scroll(toLine: farBlockLine))
        XCTAssertEqual(surface.mountedSourceRange, beforeEquationSeek)
        let farPreview = try await equationPreview(farEquation)
        XCTAssertTrue(editor.bounds.intersects(farPreview.frame),
                      "Equation frame \(farPreview.frame), viewport \(editor.bounds), content \(editor.contentSize), adjusted insets \(editor.adjustedContentInset), top source offset \(String(describing: surface.topVisibleSourceOffset)), target \(farBlock.location)")
        XCTAssertTrue(editor.isFirstResponder)
        let previewHeight = farPreview.frame.height
        let originalContentHeight = editor.contentSize.height
        surface.presentBlockGaps([farBlock: previewHeight + 64], in: snapshot)
        surface.view.layoutIfNeeded()
        XCTAssertGreaterThan(editor.contentSize.height, originalContentHeight)
        XCTAssertEqual(editor.bounds.maxY, editor.contentSize.height + editor.adjustedContentInset.bottom, accuracy: 1)
        surface.presentBlockGaps([farBlock: previewHeight + 2 * editor.bounds.height], in: snapshot)
        surface.view.layoutIfNeeded()
        XCTAssertTrue(surface.visibleSourceRows().contains { $0.line == farBlockLine },
                      "A late block must not pin the viewport below the explicitly requested line")
        surface.presentBlockGaps([farBlock: previewHeight], in: snapshot)
        XCTAssertNil(firstPreview.superview)
        XCTAssertEqual(surface.sourceSelection, selection)
        XCTAssertTrue(snapshot.matchesText(original))
        XCTAssertFalse(buffer.dirty)

        let inlineRange = (original as NSString).range(of: inlineEquation)
        let inlineKey = "rust-inline-equation:\(inlineRange.location + 1)"
        let inlineLine = try XCTUnwrap(snapshot.line(at: inlineRange.location))
        XCTAssertTrue(surface.scroll(toLine: inlineLine))
        for _ in 0..<400 {
            if editor.subviews.contains(where: { $0.accessibilityIdentifier == inlineKey && $0.alpha == 1 }) { break }
            try await Task.sleep(for: .milliseconds(25))
        }
        let inlinePreview = try XCTUnwrap(editor.subviews.first { $0.accessibilityIdentifier == inlineKey })
        XCTAssertEqual(inlinePreview.alpha, 1)
        let frame = try XCTUnwrap(surface.inlinePreviewFrame(for: inlineRange))
        let localInlineStart = inlineRange.location - surface.mountedSourceRange.lowerBound
        let before = try XCTUnwrap(editor.position(from: editor.beginningOfDocument, offset: localInlineStart - 1))
        let after = try XCTUnwrap(editor.position(from: editor.beginningOfDocument, offset: localInlineStart + inlineRange.length))
        let beforeRect = editor.caretRect(for: before), afterRect = editor.caretRect(for: after)
        XCTAssertLessThan(beforeRect.minX, frame.minX)
        XCTAssertGreaterThanOrEqual(afterRect.minX, frame.maxX - 2)
        XCTAssertTrue(afterRect.minY < frame.maxY && afterRect.maxY > frame.minY)
        XCTAssertTrue(surface.showSelection(NSRange(location: inlineRange.location + 1, length: 0)))
        XCTAssertNil(surface.inlinePreviewFrame(for: inlineRange))
        let literalColor = editor.textStorage.attribute(.foregroundColor, at: localInlineStart, effectiveRange: nil) as? UIColor
        XCTAssertNotEqual(literalColor, .clear)
        XCTAssertTrue(surface.snapshot.matchesText(original))
        XCTAssertTrue(surface.showSelection(selection))
        XCTAssertNotNil(surface.inlinePreviewFrame(for: inlineRange))
        XCTAssertTrue(editor.subviews.first { $0.accessibilityIdentifier == inlineKey } === inlinePreview)

        let stale = try XCTUnwrap(EditorStyleIndex(source: snapshot, spans: [.init(range: far..<(far + 1), paletteIndex: 0)]))
        let palette: [[NSAttributedString.Key: Any]] = [[.foregroundColor: UIColor.systemPurple]]
        editor.setMarkedText("候", selectedRange: NSRange(location: 1, length: 0))
        XCTAssertTrue(surface.isComposingText)
        XCTAssertTrue(surface.presentStyles(stale, palette: palette))
        XCTAssertTrue(surface.isComposingText)
        XCTAssertTrue(surface.snapshot.matches(snapshot))
        editor.unmarkText()
        XCTAssertFalse(surface.presentStyles(stale, palette: palette))
        let edited = (original as NSString).replacingCharacters(in: selection, with: "候")
        XCTAssertTrue(buffer.sourceRevision.matches(edited))
        XCTAssertTrue(buffer.dirty)
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(buffer.sourceRevision.matches(original))
        XCTAssertTrue(surface.editor === editor && editor.window === window)
    }

    func testMountedRustWorkspaceKeepsExactDraftAndView() async throws {
        let line = "Large café 😀 source with visible rows.\r\n"
        try await verifyMountedRustDraft(String(repeating: line, count: 8_000), path: "README.md", revealLine: 6_387)
    }

    func testMountedRustWorkspaceAutomaticallyOpensLargePlainFile() async throws {
        let line = "Build log with source rows and Unicode café 😀.\r\n"
        let source = String(repeating: line, count: 8 * 1024 * 1024 / line.utf8.count + 1)
        try await verifyMountedRustDraft(source, path: "build-output", checkOpening: true)
    }

    private func verifyMountedRustDraft(_ original: String, path: String, revealLine: Int? = nil,
                                        checkOpening: Bool = false) async throws {
        let file = FileNode(name: path, path: path, dir: false)
        let firstSource = checkOpening ? "Superseded opening revision\r\n" + original : original
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: firstSource, hash: "fixture"))
        let scene = try XCTUnwrap(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let previous = scene.windows.first { $0.isKeyWindow }
        let window = UIWindow(windowScene: scene)
        window.frame = scene.coordinateSpace.bounds
        let host = UIHostingController(rootView: LanguageEditor(buffer: buffer, debugger: nil))
        window.rootViewController = host
        window.makeKeyAndVisible()
        defer {
            window.isHidden = true
            window.rootViewController = nil
            previous?.makeKey()
        }
        var openingEditor: UITextView?
        var opening: RustEditorSnapshot?
        if checkOpening {
            window.layoutIfNeeded()
            host.view.layoutIfNeeded()
            let surface = try XCTUnwrap(buffer.mobileRustEditor?.surface)
            let editor = surface.editor
            openingEditor = editor
            opening = surface.snapshot
            XCTAssertTrue(editor.window === window)
            XCTAssertTrue(editor.isEditable)
            XCTAssertTrue(surface.snapshot.matchesText(firstSource))
            XCTAssertTrue(editor.becomeFirstResponder())
            XCTAssertTrue(surface.showSelection(NSRange(location: 0, length: 0)))
            editor.insertText("!")
            XCTAssertTrue(buffer.dirty)
            XCTAssertEqual(surface.snapshot.string(in: 0..<1), "!")
            XCTAssertTrue(buffer.undoSource?() == true)
            XCTAssertTrue(surface.snapshot.matchesText(firstSource))
            XCTAssertFalse(buffer.dirty)
            buffer.base = original
            buffer.text = original
        }
        for _ in 0..<150 {
            if let surface = buffer.mobileRustEditor?.surface,
               buffer.sourceEditorState?()?.attached == true, !buffer.visibleDebugLines.isEmpty,
               !checkOpening || surface.snapshot.string(in: 0..<5) == "Build" { break }
            try await Task.sleep(for: .milliseconds(10))
        }
        let coordinator = try XCTUnwrap(buffer.mobileRustEditor)
        let view = coordinator.surface.editor
        XCTAssertTrue(view.window === window)
        XCTAssertFalse(buffer.visibleDebugLines.isEmpty)
        XCTAssertTrue(view.becomeFirstResponder())
        let snapshot = coordinator.surface.snapshot
        if let openingEditor, let opening {
            XCTAssertTrue(view === openingEditor)
            XCTAssertFalse(coordinator.surface.replaceFromWidget(0..<0, in: opening, with: "obsolete",
                                                                  selection: NSRange(location: 0, length: 0)))
            XCTAssertTrue(snapshot.matchesText(original))
        }
        if let revealLine {
            let revealOffset = try XCTUnwrap(snapshot.line(revealLine)).lowerBound
            XCTAssertLessThan(Int(Double(snapshot.length) * (Double(revealOffset) / Double(snapshot.length))), revealOffset)
            let selectionBeforeReveal = buffer.selection
            XCTAssertTrue(buffer.revealDebugLine?(revealLine) == true)
            XCTAssertEqual(coordinator.surface.visibleSourceRows().first?.line, revealLine)
            XCTAssertEqual(coordinator.surface.sourceSelection, selectionBeforeReveal)
            XCTAssertEqual(buffer.selection, selectionBeforeReveal)
            XCTAssertTrue(view.isFirstResponder)
            let viewportAfterReveal = view.contentOffset
            XCTAssertFalse(buffer.revealDebugLine?(snapshot.lineCount) == true)
            XCTAssertEqual(view.contentOffset, viewportAfterReveal)
        }
        let nearEnd = try XCTUnwrap(snapshot.line(snapshot.lineCount - 51)).lowerBound
        XCTAssertTrue(buffer.selectSourceRange?(NSRange(location: nearEnd, length: 0), original) == true)
        XCTAssertLessThanOrEqual(view.text.utf16.count, 8_192)
        view.insertText("!")
        XCTAssertTrue(buffer.sourceRevision.isRetained)
        XCTAssertEqual(buffer.selection.location, nearEnd + 1)
        XCTAssertTrue(buffer.dirty)
        let expected = (original as NSString).replacingCharacters(in: NSRange(location: nearEnd, length: 0), with: "!")
        XCTAssertTrue(buffer.sourceRevision.matches(expected))
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(buffer.sourceRevision.matches(original))
        XCTAssertFalse(buffer.dirty)
        let replacement = "external\r\n" + original
        buffer.text = replacement
        for _ in 0..<150 {
            if coordinator.surface.snapshot.matchesText(replacement) { break }
            try await Task.sleep(for: .milliseconds(10))
        }
        XCTAssertTrue(coordinator.surface.snapshot.matchesText(replacement))
        XCTAssertTrue(coordinator.surface.editor === view && view.window === window)
        XCTAssertFalse(buffer.canUndoSource?() == true)
    }
}
#endif
#if HICKORY_IOS_RUST_EDITOR && HICKORY_EDITOR_COLLABORATION && canImport(HickoryRustEditor)
extension UIKitParityAcceptanceTests {
    func testNativeInsertionPreservesYrsAnchorInsideRepeatedText() throws {
        let replica = RustEditorReplica(clientID: 37)
        let surface = try XCTUnwrap(RustEditorSurface(replica: replica))
        let scene = try XCTUnwrap(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let previous = scene.windows.first { $0.isKeyWindow }
        let window = UIWindow(windowScene: scene)
        window.frame = scene.coordinateSpace.bounds
        window.rootViewController = UIHostingController(rootView: RustEditor(surface: surface))
        window.makeKeyAndVisible()
        defer {
            window.isHidden = true
            window.rootViewController = nil
            previous?.makeKey()
        }
        window.layoutIfNeeded()
        let prefix = String(repeating: "Distant native view 😀\r\n", count: 1_700)
        let start = prefix.utf16.count
        let caret = NSRange(location: start, length: 0)
        XCTAssertTrue(surface.replaceFromWidget(0..<0, in: surface.snapshot, with: prefix + "aaaa\r\n", selection: caret))
        let anchor = try XCTUnwrap(replica.relativePosition(in: surface.snapshot, offset: start + 1))
        XCTAssertEqual(replica.resolve(anchor), start + 1)
        XCTAssertTrue(surface.editor.becomeFirstResponder())
        surface.editor.insertText("a")
        XCTAssertTrue(surface.snapshot.matchesText(prefix + "aaaaa\r\n"))
        XCTAssertEqual(surface.sourceSelection.location, start + 1)
        XCTAssertEqual(replica.resolve(anchor), start + 2)

        let native = surface.editor
        native.undoManager?.undo()
        XCTAssertTrue(surface.snapshot.matchesText(prefix + "aaaa\r\n"))
        XCTAssertEqual(replica.resolve(anchor), start + 1)
        XCTAssertGreaterThan(surface.mountedSourceRange.lowerBound, 0)

        for useInsertText in [false, true] {
            XCTAssertTrue(surface.showSelection(caret))
            let before = surface.snapshot
            let oversized = String(repeating: "候", count: 20_000)
            let mounted = native.text
            native.setMarkedText(oversized, selectedRange: NSRange(location: oversized.utf16.count, length: 0))
            XCTAssertFalse(surface.isComposingText)
            XCTAssertEqual(native.text, mounted)
            var changes = 0
            surface.didEdit = { _, _ in changes += 1 }
            native.setMarkedText("候", selectedRange: NSRange(location: 1, length: 0))
            XCTAssertTrue(surface.isComposingText)
            let smallDraft = native.text
            native.setMarkedText(oversized, selectedRange: NSRange(location: oversized.utf16.count, length: 0))
            XCTAssertTrue(surface.isComposingText)
            XCTAssertEqual(native.text, smallDraft)
            XCTAssertTrue(surface.snapshot.matches(before))
            XCTAssertEqual(changes, 0)

            if useInsertText {
                native.insertText("a")
            } else {
                native.setMarkedText("a", selectedRange: NSRange(location: 1, length: 0))
                XCTAssertTrue(surface.snapshot.matches(before))
                native.unmarkText()
            }
            XCTAssertFalse(surface.isComposingText)
            XCTAssertTrue(surface.snapshot.matchesText(prefix + "aaaaa\r\n"))
            XCTAssertEqual(surface.sourceSelection.location, start + 1)
            XCTAssertEqual(replica.resolve(anchor), start + 2, "Commit must insert at the original mark, before the identical run")
            XCTAssertEqual(changes, 1)
            native.undoManager?.undo()
            XCTAssertTrue(surface.snapshot.matchesText(prefix + "aaaa\r\n"))
            XCTAssertEqual(replica.resolve(anchor), start + 1)
            XCTAssertTrue(surface.editor === native && native.window === window)
        }
    }

    func testMountedRustWorkspaceConfirmsLiveRoomSave() async throws {
        let environment = ProcessInfo.processInfo.environment
        let origin = try XCTUnwrap(environment["HICKORY_IOS_WORKSPACE_ROOM_ORIGIN"], "Supply an owned live-room fixture.")
        XCTAssertEqual(environment["HICKORY_RUST_ROOM"], "1")
        let engine = try Engine(address: origin)
        let tree = try await engine.files()
        let file = try XCTUnwrap(tree.tree.first(where: { $0.path == "room.md" }))
        let id = try XCTUnwrap(file.doc_id)
        let saved = try await engine.file(file)
        XCTAssertTrue(saved.content.hasPrefix("iOS live-room fixture café 😀\r\n"))
        XCTAssertGreaterThan(saved.content.utf8.count, 200_000)
        XCTAssertFalse(try XCTUnwrap(saved.save_guard).isEmpty)
        let workspace = Workspace()
        let buffer = workspace.retainBuffer(file, text: saved, engine: engine)
        let initialSelection = NSRange(location: 1, length: 3)
        buffer.selection = initialSelection
        let peerReplica = RustEditorReplica()
        let peer = try XCTUnwrap(RustEditorSurface(replica: peerReplica))
        var address = try XCTUnwrap(URLComponents(url: engine.origin, resolvingAgainstBaseURL: false))
        address.scheme = "ws"
        address.path = "/api/ws"
        address.queryItems = [URLQueryItem(name: "doc", value: "doc:" + id)]
        let scene = try XCTUnwrap(UIApplication.shared.connectedScenes.compactMap { $0 as? UIWindowScene }.first)
        let previous = scene.windows.first { $0.isKeyWindow }
        let window = UIWindow(windowScene: scene)
        window.frame = scene.coordinateSpace.bounds
        let host = UIHostingController(rootView: HStack {
            LanguageEditor(buffer: buffer, debugger: nil)
            RustEditor(surface: peer)
        })
        window.rootViewController = host
        window.makeKeyAndVisible()
        defer {
            window.isHidden = true
            window.rootViewController = nil
            previous?.makeKey()
        }
        let endpoint = try XCTUnwrap(address.url)
        let peerRoom = try XCTUnwrap(RustEditorRoom(surface: peer, endpoint: endpoint, session: engine.session))
        func wait(_ message: String, _ condition: () -> Bool) async throws {
            let deadline = ContinuousClock.now.advanced(by: .seconds(10))
            while !condition() {
                guard ContinuousClock.now < deadline else { throw EngineError(message: message) }
                try await Task.sleep(for: .milliseconds(20))
            }
        }
        try await wait("Both editable rooms must bind the exact fixture") {
            buffer.liveRoomStatus == "Live room · saved" && peerRoom.state == .synced
        }
        let editor = try XCTUnwrap(buffer.mobileRustEditor)
        let native = editor.surface.editor
        XCTAssertTrue(native.window === window)
        XCTAssertEqual(buffer.selection, initialSelection)
        XCTAssertTrue(buffer.sourceRevision.matches(saved.content))
        XCTAssertTrue(peer.snapshot.matchesText(saved.content))
        let target = try XCTUnwrap(editor.surface.snapshot.line(7_900)).lowerBound
        XCTAssertTrue(native.becomeFirstResponder())
        XCTAssertTrue(buffer.selectSourceRange?(NSRange(location: target, length: 0), saved.content) == true)
        XCTAssertLessThanOrEqual(native.text.utf16.count, 8_192)
        native.insertText("!")
        let expected = (saved.content as NSString).replacingCharacters(in: NSRange(location: target, length: 0), with: "!")
        XCTAssertTrue(buffer.liveRoomPending)
        XCTAssertTrue(buffer.sourceRevision.matches(expected))
        try await wait("Server must relay the mounted workspace edit") { peer.snapshot.matchesText(expected) }
        XCTAssertTrue(peer.showSelection(NSRange(location: target + 1, length: 0)))
        try await wait("Workspace must resolve the live peer caret") { editor.surface.peerCaretOffset(clientID: peerReplica.clientID) == target + 1 }
        await buffer.save(using: engine)
        XCTAssertFalse(buffer.dirty, buffer.error)
        XCTAssertEqual(buffer.liveRoomStatus, "Live room · saved")
        let observed = try await engine.file(file)
        XCTAssertTrue(exactUTF8(observed.content, expected))
        XCTAssertEqual(buffer.savedGuard, observed.save_guard)
        XCTAssertNotEqual(buffer.savedGuard, saved.save_guard)
        XCTAssertTrue(peer.editor.becomeFirstResponder())
        peer.editor.insertText("?")
        let merged = (expected as NSString).replacingCharacters(in: NSRange(location: target + 1, length: 0), with: "?")
        try await wait("Workspace must retain the peer edit") { buffer.sourceRevision.matches(merged) }
        XCTAssertTrue(buffer.liveRoomPending)
        XCTAssertTrue(editor.surface.editor === native && native.window === window)
        await buffer.save(using: engine)
        XCTAssertFalse(buffer.dirty, buffer.error)
        let final = try await engine.file(file)
        XCTAssertTrue(exactUTF8(final.content, merged))
        XCTAssertEqual(buffer.savedGuard, final.save_guard)
        XCTAssertNotEqual(buffer.savedGuard, observed.save_guard)
        var moved = buffer.file
        moved.path = "retired.md"
        buffer.file = moved
        XCTAssertFalse(native.isEditable)
        native.insertText("blocked")
        XCTAssertTrue(buffer.sourceRevision.matches(merged))
        XCTAssertEqual(buffer.liveRoomStatus, "Live room · reopen source")
        await peerRoom.close()
    }
}
#endif
