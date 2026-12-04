import AppKit
#if HICKORY_RUST_HOST
import HickoryRustEditor
import SwiftUI
#endif

@MainActor
private struct Surface {
    let container: NSView
    let editor: NSView
    let scroll: NSScrollView
    let placeCaret: (Int) -> Void
    let readState: () -> (String, NSRange)
    let selection: () -> NSRange

    static func make(text: String, rust: Bool) throws -> Self {
        let font = NSFont.monospacedSystemFont(ofSize: 14, weight: .regular)
        if rust {
            #if HICKORY_RUST_HOST
            guard let surface = RustEditorSurface(text: text, font: font) else { throw CaptureError.focus }
            let host = NSHostingView(rootView: RustEditor(surface: surface))
            host.sizingOptions = []
            return Self(
                container: host, editor: surface.editor, scroll: surface.scroll,
                placeCaret: { surface.editor.setCaret($0) },
                readState: {
                    let snapshot = surface.editor.document.snapshot()
                    return (snapshot.string(in: 0..<snapshot.length)!, surface.editor.sourceSelection)
                },
                selection: { surface.editor.sourceSelection }
            )
            #else
            throw CaptureError.rustUnavailable
            #endif
        }
        let scroll = NSTextView.scrollableTextView()
        guard let editor = scroll.documentView as? NSTextView else { throw CaptureError.focus }
        editor.isRichText = false
        editor.isAutomaticQuoteSubstitutionEnabled = false
        editor.isAutomaticDashSubstitutionEnabled = false
        editor.isAutomaticTextReplacementEnabled = false
        editor.isContinuousSpellCheckingEnabled = false
        editor.string = text
        editor.font = font
        return Self(
            container: scroll, editor: editor, scroll: scroll,
            placeCaret: {
                let range = NSRange(location: $0, length: 0)
                editor.setSelectedRange(range)
                editor.scrollRangeToVisible(range)
            },
            readState: { (editor.string, editor.selectedRange()) },
            selection: { editor.selectedRange() }
        )
    }
}

private struct Step: Encodable {
    let action: String
    let text: String
    let selectionUTF16: [Int]
    let scrollOrigin: [CGFloat]
    let image: String
}

private struct Capture: Encodable {
    let macOS: String
    let backingScale: CGFloat
    let viewSize: [CGFloat]
    let steps: [Step]
}

private enum CaptureError: LocalizedError {
    case focus
    case rustUnavailable
    case keyEvent
    case bitmap
    case keyboardReplay
    case benchmarkReplay
    case editBoundary(String)

    var errorDescription: String? {
        switch self {
        case .rustUnavailable: "Build the SwiftUI comparison target to capture the Rust host."
        case .focus: "AppKit did not assign the text view as first responder."
        case .keyEvent: "AppKit could not create the recorded key event."
        case .bitmap: "AppKit could not render the editor viewport."
        case .benchmarkReplay: "A measured key event did not move the caret as expected."
        case .keyboardReplay: "The AppKit replay did not produce the expected editing transitions."
        case .editBoundary(let stage): "The embedded editor failed the \(stage) check."
        }
    }
}

@main
struct AppKitReference {
    @MainActor
    static func main() async {
        var arguments = Array(CommandLine.arguments.dropFirst())
        if (2...3).contains(arguments.count), arguments[0] == "--verify-pointer-selection" {
            do { try verifyPointerSelection(in: URL(fileURLWithPath: arguments[1]), scenario: arguments.dropFirst(2).first) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, ["--record-native-composition", "--verify-composition"].contains(arguments[0]) {
            do { try recordComposition(in: URL(fileURLWithPath: arguments[1]), rust: arguments[0] == "--verify-composition") }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, arguments[0] == "--verify-composition-parity" {
            do { try verifyCompositionParity(in: URL(fileURLWithPath: arguments[1])) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, ["--verify-words", "--verify-vertical"].contains(arguments[0]) {
            do { try verifyNavigation(in: URL(fileURLWithPath: arguments[1]), vertical: arguments[0] == "--verify-vertical") }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        #if HICKORY_EDITOR_COLLABORATION
        if arguments.count == 4, arguments[0] == "--verify-browser-peer",
           let endpoint = URL(string: arguments[1]), let client = UInt32(arguments[2]) {
            do { try await verifyBrowserPeer(endpoint, client: client, in: URL(fileURLWithPath: arguments[3])) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if (3...4).contains(arguments.count), arguments[0] == "--verify-room", let endpoint = URL(string: arguments[1]) {
            do {
                let proxy = arguments.count == 4 ? URL(string: arguments[3]) : nil
                guard arguments.count == 3 || proxy != nil else { throw CaptureError.editBoundary("invalid proxy endpoint") }
                try await verifyRoom(endpoint, in: URL(fileURLWithPath: arguments[2]), interrupting: proxy)
            }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, arguments[0] == "--verify-collaboration" {
            do { try verifyCollaboration(in: URL(fileURLWithPath: arguments[1])) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        #endif
        #if HICKORY_RUST_HOST
        if arguments == ["--verify-style-index"] {
            do { try await verifyStyleIndex() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-hover-geometry"] {
            do { try await verifyHoverGeometry() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-text-drop"] {
            do { try verifyTextDrop() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, arguments[0] == "--verify-long-line" {
            do { try verifyLongLine(in: URL(fileURLWithPath: arguments[1])) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, arguments[0] == "--verify-horizontal-metrics" {
            do { try await verifyHorizontalMetrics(in: URL(fileURLWithPath: arguments[1])) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, arguments[0] == "--verify-horizontal-tabs" {
            do { try await verifyHorizontalTabs(in: URL(fileURLWithPath: arguments[1])) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-accessibility"] {
            do { try verifyAccessibility() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, arguments[0] == "--verify-caret" {
            do { try await verifyCaret(in: URL(fileURLWithPath: arguments[1])) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 2, arguments[0] == "--verify-wrapped-composition" {
            do { try await verifyWrappedComposition(in: URL(fileURLWithPath: arguments[1])) }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-prose-edit"] {
            do { try verifyProseEdit() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-code-context"] {
            do { try await verifyCodeContext() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-wrap-cache"] {
            do { try await verifyWrapCache() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-wrap-reuse"] {
            do { try await verifyWrapReuse() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-wrap-scroll-reuse"] {
            do { try await verifyWrapScrollReuse() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--measure-wrap-start"] {
            do { try await benchmarkWrapStart() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--measure-wrap-resize"] {
            do { try await benchmarkWrapResize() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments.count == 3, arguments[0] == "--measure-wrap", let copies = Int(arguments[2]), copies > 0 {
            do {
                let text = try String(contentsOfFile: arguments[1], encoding: .utf8)
                try await benchmarkWrapping(text: String(repeating: text, count: copies))
            } catch {
                FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8))
                exit(1)
            }
            return
        }
        if arguments == ["--verify-edit-actions"] {
            do { try verifyEditActions(); print("Matched native selection and forward deletion, and verified guarded clipboard actions and undo.") }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-context-menu"] {
            do { try verifyContextMenu() }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        if arguments == ["--verify-edits"] {
            do { try verifyEdits(); print("Verified mounted Rust edit, undo, redo and source synchronization.") }
            catch { FileHandle.standardError.write(Data("\(error.localizedDescription)\n".utf8)); exit(1) }
            return
        }
        #endif
        let rust = arguments.last == "--rust"
        if rust { arguments.removeLast() }
        let viewportOnly = arguments.first == "--measure-viewport"
        let measure = arguments.count == 3 && (arguments.first == "--measure" || viewportOnly)
        let copies = measure ? Int(arguments[2]) ?? 0 : 1
        guard (measure || arguments.count == 1 && !viewportOnly), copies > 0 else {
            let usage = """
                Usage: appkit-reference NEW_OUTPUT_FOLDER [--rust]
                   or: appkit-reference --measure UTF8_FILE COPIES [--rust]
                   or: appkit-reference --measure-viewport UTF8_FILE COPIES [--rust]
                   or: appkit-reference --measure-wrap UTF8_FILE COPIES

                """
            FileHandle.standardError.write(Data(usage.utf8))
            exit(2)
        }
        let target = URL(fileURLWithPath: arguments[measure ? 1 : 0])
        do {
            if measure {
                let text = try String(contentsOf: target, encoding: .utf8)
                try await benchmark(text: String(repeating: text, count: copies), rust: rust, viewportOnly: viewportOnly)
            } else {
                try capture(in: target, rust: rust)
            }
        } catch {
            let message = "Editor run failed for \(target.path): \(error.localizedDescription) Use a fresh output folder from a signed-in macOS desktop session.\n"
            FileHandle.standardError.write(Data(message.utf8))
            exit(1)
        }
    }

    @MainActor
    private static func mount(
        text: String, rust: Bool, window: @autoclosure () -> NSWindow? = nil, appearance: NSAppearance.Name = .aqua
    ) throws -> (NSWindow, Surface) {
        let app = NSApplication.shared
        app.setActivationPolicy(.accessory)
        let window = window() ?? NSWindow(
            contentRect: NSRect(x: 80, y: 80, width: 560, height: 220),
            styleMask: [.titled],
            backing: .buffered,
            defer: false
        )
        window.title = "Editor comparison"
        window.appearance = NSAppearance(named: appearance)
        let surface = try Surface.make(text: text, rust: rust)
        window.contentView = surface.container
        window.makeKeyAndOrderFront(nil)
        surface.container.layoutSubtreeIfNeeded()
        guard surface.editor.window === window,
              window.makeFirstResponder(surface.editor),
              window.firstResponder === surface.editor else {
            window.orderOut(nil)
            throw CaptureError.focus
        }
        return (window, surface)
    }

    @MainActor
    private static func sendKey(
        _ code: UInt16, _ characters: String, _ modifiers: NSEvent.ModifierFlags, to window: NSWindow,
        throughApplication: Bool = false
    ) throws {
        for kind in [NSEvent.EventType.keyDown, .keyUp] {
            guard let event = NSEvent.keyEvent(
                with: kind, location: .zero, modifierFlags: modifiers,
                timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
                context: nil, characters: characters, charactersIgnoringModifiers: characters,
                isARepeat: false, keyCode: code
            ) else { throw CaptureError.keyEvent }
            if throughApplication { NSApp.sendEvent(event) }
            else { window.sendEvent(event) }
        }
    }

    @MainActor
    private static func capture(in folder: URL, rust: Bool) throws {
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)

        let (window, surface) = try mount(text: "one café 😀\nsecond line\n", rust: rust)
        defer { window.orderOut(nil) }
        surface.placeCaret(3)

        var steps = [try record("initial", surface: surface, in: folder)]
        for (label, code, characters, modifiers) in [
            ("type-x", UInt16(7), "x", NSEvent.ModifierFlags()),
            ("option-left", 123, "\u{F702}", .option),
            ("shift-right", 124, "\u{F703}", .shift),
            ("backspace", 51, "\u{7F}", []),
            ("return", 36, "\r", []),
        ] {
            try sendKey(code, characters, modifiers, to: window)
            steps.append(try record(label, surface: surface, in: folder))
        }
        guard steps[1].text == "onex café 😀\nsecond line\n",
              steps[3].selectionUTF16[1] > 0,
              steps[4].text.utf16.count < steps[3].text.utf16.count,
              steps[5].text.utf16.count == steps[4].text.utf16.count + 1 else {
            throw CaptureError.keyboardReplay
        }

        let capture = Capture(
            macOS: ProcessInfo.processInfo.operatingSystemVersionString,
            backingScale: window.backingScaleFactor,
            viewSize: [surface.scroll.bounds.width, surface.scroll.bounds.height],
            steps: steps
        )
        let json = JSONEncoder()
        json.outputFormatting = [.prettyPrinted, .sortedKeys]
        try json.encode(capture).write(to: folder.appendingPathComponent("trace.json"), options: .atomic)
        print("Captured \(steps.count) \(rust ? "Rust SwiftUI" : "AppKit") editor states in \(folder.path)")
    }

    @MainActor
    private final class PointerReplayApplication: NSApplication {
        private var trackingEvents: ArraySlice<NSEvent> = []

        func track(_ events: [NSEvent], in view: NSView, down: NSEvent) throws {
            trackingEvents = events[...]
            defer { trackingEvents = [] }
            view.mouseDown(with: down)
            guard trackingEvents.isEmpty else { throw CaptureError.editBoundary("pointer tracking consumed all events") }
        }

        override func nextEvent(matching mask: NSEvent.EventTypeMask, until expiration: Date?,
                                inMode mode: RunLoop.Mode, dequeue: Bool) -> NSEvent? {
            if let event = trackingEvents.first, mask.contains(.init(rawValue: 1 << event.type.rawValue)) {
                if dequeue { trackingEvents.removeFirst() }
                return event
            }
            return super.nextEvent(matching: mask, until: expiration, inMode: mode, dequeue: dequeue)
        }
    }

    @MainActor
    private static func verifyPointerSelection(in folder: URL, scenario: String?) throws {
        guard let application = PointerReplayApplication.shared as? PointerReplayApplication else {
            throw CaptureError.editBoundary("pointer replay application")
        }
        typealias Gesture = (offset: Int, count: Int, drag: [Int], inset: CGFloat)
        let source = "café, alpha_beta don't 😀\r\nsecond line\nthird line\n"
        let wrappedSource = String(repeating: "word ", count: 36) + "end\nFollowing line."
        let basic: [(offset: Int, count: Int, drag: [Int])] = [
            (1, 1, []), (1, 2, []), (8, 2, []), (19, 2, []), (10, 3, []), (28, 3, []),
            (8, 2, [19]), (8, 2, [1]), (8, 2, [19, 1]), (8, 2, [1, 19]), (8, 2, [19, 10]), (8, 2, [29]),
            (29, 3, [42]), (29, 3, [8]), (29, 3, [42, 8]), (29, 3, [8, 42]), (29, 3, [42, 33]),
        ]
        let edges: [(offset: Int, inset: CGFloat)] = [(4, 1), (4, 6), (5, 1), (5, 6), (6, 1), (6, 6), (22, 1), (22, 6), (23, 1), (23, 15), (27, 1)]
        func doubleClicks(_ positions: [(Int, CGFloat)]) -> [Gesture] {
            positions.map { (offset: $0.0, count: 2, drag: [], inset: $0.1) }
        }
        let gestures: [Gesture] = basic.map { (offset: $0.offset, count: $0.count, drag: $0.drag, inset: 1) }
            + doubleClicks(edges)
        func prepare(_ surface: Surface, wrapped: Bool) {
            if let native = surface.editor as? NSTextView, let container = native.textContainer {
                if wrapped {
                    surface.scroll.hasHorizontalScroller = false
                    native.isHorizontallyResizable = false
                    container.widthTracksTextView = true
                }
                native.layoutManager?.ensureLayout(for: container)
            }
            #if HICKORY_RUST_HOST
            if wrapped, let editor = surface.editor as? RustEditorView { editor.wrapsSourceLines = true }
            #endif
        }
        func deliver(down: NSEvent, drags: [NSEvent], up: NSEvent, to view: NSView, rust: Bool) throws {
            // NSTextView pulls tracking events synchronously until mouse-up.
            if rust {
                view.mouseDown(with: down)
                for drag in drags { view.mouseDragged(with: drag) }
                view.mouseUp(with: up)
            } else {
                try application.track(drags + [up], in: view, down: down)
            }
        }
        func replay(source: String, gestures: [Gesture], rust: Bool,
                    wrapped: Bool, extending initial: NSRange?) throws -> [[Int]] {
            let (window, surface) = try mount(text: source, rust: rust)
            defer { window.orderOut(nil) }
            prepare(surface, wrapped: wrapped)
            guard let input = surface.editor as? NSTextInputClient else { throw CaptureError.focus }
            if wrapped {
                let first = input.firstRect(forCharacterRange: NSRange(location: 5, length: 0), actualRange: nil)
                let continuation = input.firstRect(forCharacterRange: NSRange(location: 110, length: 0), actualRange: nil)
                guard first.height > 0, continuation.height > 0, first.midY > continuation.midY else {
                    throw CaptureError.editBoundary("pointer fixture spans visual rows (Rust=\(rust), \(first), \(continuation))")
                }
            }
            return try gestures.map { gesture in
                surface.placeCaret(0)
                if let initial {
                    (surface.editor as? NSTextView)?.setSelectedRange(initial)
                    #if HICKORY_RUST_HOST
                    _ = (surface.editor as? RustEditorView)?.setSelection(initial)
                    #endif
                }
                let began = ProcessInfo.processInfo.systemUptime
                @MainActor func event(_ type: NSEvent.EventType, offset: Int, number: Int) throws -> NSEvent {
                    let rect = input.firstRect(forCharacterRange: NSRange(location: offset, length: 0), actualRange: nil)
                    let point = window.convertPoint(fromScreen: NSPoint(x: rect.minX + gesture.inset, y: rect.midY))
                    guard let event = NSEvent.mouseEvent(
                        with: type, location: point, modifierFlags: initial == nil ? [] : .shift,
                        timestamp: began + Double(number) * 0.1, windowNumber: window.windowNumber,
                        context: nil, eventNumber: number, clickCount: gesture.count, pressure: type == .leftMouseUp ? 0 : 1
                    ) else { throw CaptureError.editBoundary("pointer event creation") }
                    return event
                }
                let down = try event(.leftMouseDown, offset: gesture.offset, number: 0)
                let drags = try gesture.drag.enumerated().map { number, offset in
                    try event(.leftMouseDragged, offset: offset, number: number + 1)
                }
                let up = try event(.leftMouseUp, offset: gesture.drag.last ?? gesture.offset, number: drags.count + 1)
                try deliver(down: down, drags: drags, up: up, to: surface.editor, rust: rust)
                let (text, selection) = surface.readState()
                guard text.utf8.elementsEqual(source.utf8) else { throw CaptureError.editBoundary("pointer changed source") }
                return [selection.location, selection.length]
            }
        }
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        func compare(_ label: String, source: String, gestures: [Gesture], recorded: [[Int]]? = nil,
                     wrapped: Bool = false, extending initial: NSRange? = nil) throws {
            let native = try replay(source: source, gestures: gestures, rust: false, wrapped: wrapped, extending: initial)
            let rust = try replay(source: source, gestures: gestures, rust: true, wrapped: wrapped, extending: initial)
            try encoder.encode(["native": native, "rust": rust]).write(to: folder.appendingPathComponent("\(label).json"))
            for (step, expected) in native.enumerated() where rust[step] != expected {
                throw CaptureError.editBoundary("\(label) gesture \(step + 1): expected \(expected), got \(rust[step])")
            }
            if let recorded, native != recorded { throw CaptureError.editBoundary("\(label) recorded native ranges") }
            print("Matched \(native.count) AppKit selections for \(label).")
        }
        func verifyWrapAffinity(rust: Bool) throws {
            let (window, surface) = try mount(text: wrappedSource, rust: rust)
            defer { window.orderOut(nil) }
            prepare(surface, wrapped: true)
            guard let input = surface.editor as? NSTextInputClient else { throw CaptureError.focus }
            func caretRect(_ offset: Int) -> NSRect {
                input.firstRect(forCharacterRange: NSRange(location: offset, length: 0), actualRange: nil)
            }
            surface.placeCaret(0)
            let first = caretRect(0)
            guard let seam = (1..<wrappedSource.utf16.count).first(where: { caretRect($0).midY < first.midY }),
                  first.height > 0 else { throw CaptureError.editBoundary("wrapped caret fixture") }
            let second = caretRect(seam)
            let right = window.convertPoint(toScreen: NSPoint(x: surface.container.bounds.maxX - 10, y: 0)).x
            for (point, expectedRow, movesDown) in [
                (NSPoint(x: right, y: first.midY), first, true),
                (NSPoint(x: second.minX + 1, y: second.midY), second, false),
            ] {
                let position = window.convertPoint(fromScreen: point)
                let began = ProcessInfo.processInfo.systemUptime
                func event(_ type: NSEvent.EventType) throws -> NSEvent {
                    guard let event = NSEvent.mouseEvent(
                        with: type, location: position, modifierFlags: [], timestamp: began,
                        windowNumber: window.windowNumber, context: nil, eventNumber: 0,
                        clickCount: 1, pressure: type == .leftMouseUp ? 0 : 1
                    ) else { throw CaptureError.editBoundary("wrapped caret pointer event") }
                    return event
                }
                let down = try event(.leftMouseDown), up = try event(.leftMouseUp)
                try deliver(down: down, drags: [], up: up, to: surface.editor, rust: rust)
                let selected = surface.selection()
                let rect = caretRect(selected.location)
                let onExpectedSide = movesDown ? rect.minX > point.x - 64 : abs(rect.minX - expectedRow.minX) < 1
                guard selected == NSRange(location: seam, length: 0), abs(rect.midY - expectedRow.midY) < 1,
                      onExpectedSide else {
                    throw CaptureError.editBoundary("wrap caret affinity (Rust=\(rust), expected offset \(seam) on row \(expectedRow.midY), got \(selected) on row \(rect.midY))")
                }
                try sendKey(movesDown ? 125 : 126, movesDown ? "\u{F701}" : "\u{F700}", [], to: window)
                let moved = surface.selection()
                let destination = movesDown ? second : first
                guard moved.length == 0, moved != selected, abs(caretRect(moved.location).midY - destination.midY) < 1,
                      surface.readState().0.utf8.elementsEqual(wrappedSource.utf8) else {
                    throw CaptureError.editBoundary("vertical movement from wrapped caret (Rust=\(rust), got \(moved))")
                }
            }
        }
        switch scenario {
        case nil:
            try compare("pointer-selections", source: source, gestures: gestures, recorded: [
            [1, 0], [0, 4], [6, 10], [17, 5], [0, 27], [27, 12],
            [6, 16], [0, 16], [0, 16], [6, 16], [6, 10], [6, 27],
            [27, 23], [0, 39], [0, 39], [27, 23], [27, 12],
            [4, 1], [4, 1], [5, 1], [5, 1], [6, 10], [6, 10], [22, 1], [22, 1], [23, 2], [23, 2], [27, 6],
            ])
        case "right-to-left":
            try compare("right-to-left", source: "שלום עולם, בדיקה\n",
                    gestures: doubleClicks([(3, -6), (4, -1), (4, 1), (4, 6), (4, -6), (9, -1), (9, 1), (9, -6), (10, 1), (11, -1)]),
                    recorded: [[0, 4], [4, 1], [0, 4], [0, 4], [4, 1], [9, 1], [5, 4], [9, 1], [9, 1], [11, 5]])
        case "mixed-direction":
            try compare("mixed-direction", source: "left שלום עולם, right\n",
                    gestures: doubleClicks([(8, -6), (9, -1), (9, 1), (9, 6), (9, -6), (10, -1), (10, 1), (10, 6), (11, -1), (11, 1)]),
                    recorded: [[5, 4], [9, 1], [5, 4], [5, 4], [9, 1], [10, 4], [9, 1], [9, 1], [10, 4], [10, 4]])
        case "wrapped":
            let clicks: [Gesture] = [(110, 1, [], 1), (111, 1, [], 1), (112, 1, [], 1), (112, 1, [], 4),
                (117, 1, [], 1), (137, 1, [], 1), (8, 1, [112], 1), (137, 1, [12], 1),
                (72, 2, [133], 1), (137, 2, [12], 1), (77, 3, [], 1)]
            try compare("wrapped-pointer", source: wrappedSource, gestures: clicks, recorded: [
                [110, 0], [111, 0], [112, 0], [112, 0], [117, 0], [137, 0],
                [8, 104], [12, 125], [70, 64], [10, 129], [0, 184],
            ], wrapped: true)
        case "wrapped-affinity":
            try verifyWrapAffinity(rust: false)
            try verifyWrapAffinity(rust: true)
            print("Kept the caret on either visual row at a shared wrap boundary.")
        case "wrapped-shift":
            let extensionClicks: [Gesture] = [(12, 1, [], 1), (137, 1, [], 1), (75, 1, [], 1),
                (105, 1, [], 1), (92, 1, [], 1), (93, 1, [], 1),
                (12, 1, [8], 1), (12, 1, [60], 1), (12, 1, [90], 1), (12, 1, [132], 1),
                (12, 1, [132, 90], 1), (75, 1, [40], 1), (75, 1, [90], 1), (75, 1, [132], 1),
                (105, 1, [17], 1), (105, 1, [90], 1), (105, 1, [132], 1),
                (138, 1, [17], 1), (138, 1, [90], 1), (138, 1, [145], 1)]
            try compare("wrapped-shift-pointer", source: wrappedSource, gestures: extensionClicks,
                        wrapped: true, extending: NSRange(location: 70, length: 45))
        default:
            throw CaptureError.editBoundary("unknown pointer replay scenario")
        }
    }

    @MainActor
    private static func verifyNavigation(in folder: URL, vertical: Bool) throws {
        let sample = "café,  alpha_beta don't two-words 😀\n   èlan.\r\n\nZ"
        let wide = "first" + String(repeating: " ", count: 12_288) + "last"
        let longWord = String(repeating: "a", count: 12_288)
        let uneven = "0123456789\r\nx\r\nabcdef\r\n\r\nlast long line\r\n"
        let cases: [(source: String, start: Int, moves: [String])] = vertical ? [
            (uneven, 7, Array(repeating: "down", count: 6) + Array(repeating: "up", count: 6)),
            (uneven, 7, ["extend-down", "extend-down", "extend-up", "extend-up", "extend-up", "extend-down", "extend-down"]),
            (uneven, 7, ["down", "left", "down", "up", "up"]),
            ("0123\n🐝\nabcdef\n", 4, ["down", "down", "up", "up"]),
        ] : [
            (sample, 0, Array(repeating: "right", count: 8) + Array(repeating: "left", count: 8)),
            (sample, 2, ["extend-right", "extend-left", "extend-left", "extend-right", "extend-right", "left"]),
            (sample, 44, ["extend-left", "extend-left", "extend-right", "extend-right", "right"]),
            (wide, 5, ["right", "left", "left", "extend-right", "extend-right"]),
            (longWord, 6000, ["right", "left", "extend-right", "extend-left"]),
        ]
        func replay(_ scenario: (source: String, start: Int, moves: [String]), rust: Bool) throws -> [[Int]] {
            let (window, surface) = try mount(text: scenario.source, rust: rust)
            defer { window.orderOut(nil) }
            surface.placeCaret(scenario.start)
            if vertical, let textView = surface.editor as? NSTextView, let container = textView.textContainer {
                // Up and Down depend on laid-out glyphs even in a synchronous replay.
                textView.layoutManager?.ensureLayout(for: container)
            }
            return try scenario.moves.map { move in
                let arrow = move.split(separator: "-").last
                let key: (UInt16, String)
                switch arrow {
                case "left": key = (123, "\u{F702}")
                case "right": key = (124, "\u{F703}")
                case "up": key = (126, "\u{F700}")
                case "down": key = (125, "\u{F701}")
                default: throw CaptureError.keyboardReplay
                }
                var flags: NSEvent.ModifierFlags = vertical ? [] : .option
                if move.hasPrefix("extend") { flags.insert(.shift) }
                try sendKey(key.0, key.1, flags, to: window)
                let (text, selection) = surface.readState()
                guard text.utf8.elementsEqual(scenario.source.utf8) else {
                    throw CaptureError.editBoundary("navigation changed source")
                }
                return [selection.location, selection.length]
            }
        }
        var observations: [[String: [[Int]]]] = []
        for (index, scenario) in cases.enumerated() {
            let native = try replay(scenario, rust: false)
            let rust = try replay(scenario, rust: true)
            for (step, expected) in native.enumerated() where rust[step] != expected {
                throw CaptureError.editBoundary("navigation scenario \(index + 1), step \(step + 1) (\(scenario.moves[step])): expected \(expected), got \(rust[step])")
            }
            observations.append(["native": native, "rust": rust])
        }
        let firstMove = vertical ? [13, 0] : [4, 0]
        guard observations.first?["native"]?.first == firstMove else {
            throw CaptureError.keyboardReplay
        }
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        let name = vertical ? "vertical" : "word"
        try encoder.encode(observations).write(to: folder.appendingPathComponent("\(name)-selections.json"))
        print("Matched AppKit selections after \(cases.reduce(0) { $0 + $1.moves.count }) \(name) movement keys.")
    }
    private enum BenchmarkWrapping: String {
        case authoredLines = "wrapped authored lines"
        case prose = "single prose paragraph"
        case code = "single code line"
    }

    #if HICKORY_RUST_HOST
    @MainActor
    private static func benchmarkWrapping(text: String) async throws {
        try await benchmark(text: text, rust: true, wrapping: .authoredLines)
        for repeats in [128, 2048] {
            let prose = String(repeating: "A narrow window can balance café and wind. ", count: repeats) + "End."
            try await benchmark(text: prose, rust: true, wrapping: .prose)
            let code = "render(" + String(repeating: "entry.withTitle(\"café\").withWidth(120), ", count: repeats) + "last);"
            try await benchmark(text: code, rust: true, wrapping: .code)
        }
    }

    @MainActor
    private static func configureWrapping(_ policy: BenchmarkWrapping, surface: Surface) throws {
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        if policy != .authoredLines {
            let prose = policy == .prose ? [0..<1] : []
            let code = policy == .code ? IndexSet(integer: 0) : IndexSet()
            let present: (RustEditorSnapshot) -> Bool = { [weak editor] source in
                editor?.present(source: source, blocks: [], styles: [], codeLines: code, proseParagraphs: prose) == true
            }
            guard present(editor.document.snapshot()) else { throw CaptureError.editBoundary("wrap benchmark projection") }
            editor.didEdit = { source, _ in _ = present(source) }
        }
        editor.wrapsSourceLines = true
    }

    @MainActor
    private static func renderSettledSingleLine(_ surface: Surface, line: Int = 0) async throws {
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        let deadline = ContinuousClock.now + .seconds(10)
        while ContinuousClock.now < deadline {
            if editor.hasInstalledWrap(forSourceLine: line) {
                _ = try render(surface)
                return
            }
            try await Task.sleep(for: .milliseconds(1))
        }
        throw CaptureError.editBoundary("render settled wrap geometry for the single-line fixture")
    }

    @MainActor
    private static func benchmarkWrapStart() async throws {
        let leading = String(repeating: "alpha beta café 🐝 ", count: 600) + "\r\n"
        let following = String(repeating: "zeta eta compound café 🐝 ", count: 8_000)
        let text = leading + following
        let trailingCaret = NSRange(location: text.utf16.count, length: 0)
        var firstRow: [Double] = []
        for _ in 0..<5 {
            let (window, surface) = try mount(text: text, rust: true)
            defer { window.orderOut(nil) }
            let start = ProcessInfo.processInfo.systemUptime
            try configureWrapping(.authoredLines, surface: surface)
            try await renderSettledSingleLine(surface)
            firstRow.append((ProcessInfo.processInfo.systemUptime - start) * 1000)

            surface.placeCaret(trailingCaret.location)
            try await renderSettledSingleLine(surface, line: 1)
            guard surface.selection() == trailingCaret, surface.readState().0.utf8.elementsEqual(text.utf8) else {
                throw CaptureError.editBoundary("long wrap startup and trailing caret")
            }
        }
        print("AppKit time to display the first wrapped line with \(following.utf16.count) UTF-16 units on the next line")
        let samples = firstRow.map { String(format: "%.2f", $0) }.joined(separator: ", ")
        let median = String(format: "%.2f", firstRow.sorted()[firstRow.count / 2])
        print("Five samples in ms: \(samples)")
        print("Median \(median) ms")
    }

    @MainActor
    private static func benchmarkWrapResize() async throws {
        let text = String(repeating: "render(entry.withTitle(\"café 🐝\"), next); ", count: 16_000) + "last);"
        let caret = NSRange(location: text.utf16.count - 4, length: 0)
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        try configureWrapping(.code, surface: surface)
        surface.placeCaret(caret.location)
        let widths: [CGFloat] = [530, 350]
        var times: [Double] = []
        var retainedIndex: AnyObject?
        for _ in 0..<4 {
            for width in widths {
                let start = ProcessInfo.processInfo.systemUptime
                window.setContentSize(NSSize(width: width, height: 220))
                surface.container.layoutSubtreeIfNeeded()
                try await renderSettledSingleLine(surface)
                times.append((ProcessInfo.processInfo.systemUptime - start) * 1_000)
                guard let indexed = editor.cachedLargeCodeWrapIndex,
                      retainedIndex.map({ $0 === indexed }) ?? true else {
                    throw CaptureError.editBoundary("oversized code reflow retains its lexical index")
                }
                retainedIndex = indexed
                let rect = editor.firstRect(forCharacterRange: caret, actualRange: nil)
                let viewport = window.convertToScreen(editor.convert(editor.visibleRect, to: nil))
                guard surface.selection() == caret, rect.intersects(viewport),
                      editor.characterIndex(for: NSPoint(x: rect.minX + 0.25, y: rect.midY)) == caret.location else {
                    throw CaptureError.editBoundary("oversized code reflow and caret geometry")
                }
            }
        }
        guard surface.readState().0.utf8.elementsEqual(text.utf8) else {
            throw CaptureError.editBoundary("oversized code reflow source bytes")
        }
        let edit = caret.location..<(caret.location + 1)
        let expected = (text as NSString).replacingCharacters(in: NSRange(location: edit.lowerBound, length: 1), with: ",")
        guard editor.replace(edit, in: editor.document.snapshot(), with: ",", selection: caret),
              editor.cachedLargeCodeWrapIndex == nil else {
            throw CaptureError.editBoundary("an equal-length code edit retires the old lexical index")
        }
        try await renderSettledSingleLine(surface)
        guard let rebuilt = editor.cachedLargeCodeWrapIndex, rebuilt !== retainedIndex,
              surface.selection() == caret, surface.readState().0.utf8.elementsEqual(expected.utf8) else {
            throw CaptureError.editBoundary("edited oversized code installs a new lexical index")
        }
        let warm = times.dropFirst(widths.count).sorted()
        let samples = times.map { String(format: "%.2f", $0) }.joined(separator: ", ")
        let median = String(format: "%.2f", (warm[2] + warm[3]) / 2)
        print("AppKit settled resize for a \(text.utf16.count)-unit code line")
        print("Eight samples in ms: \(samples)")
        print("Median when returning to a width: \(median) ms")
    }
    #endif

    @MainActor
    private static func benchmark(
        text: String, rust: Bool, wrapping: BenchmarkWrapping? = nil, viewportOnly: Bool = false
    ) async throws {
        // Write progress outside the measured operations so a terminated run
        // preserves the last phase and any finished samples in redirected logs.
        func stage(_ name: String) {
            FileHandle.standardError.write(Data("benchmark: \(name)\n".utf8))
        }
        func result(_ line: String) {
            FileHandle.standardOutput.write(Data("\(line)\n".utf8))
        }
        func ms(_ time: Double) -> String { String(format: "%.2f ms", time * 1000) }
        func record(_ operation: String, _ index: Int, _ elapsed: Double, into times: inout [Double]) {
            times.append(elapsed)
            result("\(operation) sample \(index): \(ms(elapsed))")
        }
        func report(_ operation: String, _ times: [Double]) {
            guard !times.isEmpty else { return }
            let p95 = times.sorted()[Int(ceil(0.95 * Double(times.count))) - 1]
            result("\(operation) and render p95 \(ms(p95))")
            result("\(operation) samples: \(times.map(ms).joined(separator: ", "))")
        }
        let samples = 24
        result("\(wrapping?.rawValue ?? (rust ? "Rust SwiftUI" : "AppKit")), \(text.utf8.count) bytes, \(samples) samples")
        let original = text as NSString
        stage("mount and first viewport")
        let start = ProcessInfo.processInfo.systemUptime
        let (window, surface) = try mount(text: text, rust: rust)
        defer { window.orderOut(nil) }
        #if HICKORY_RUST_HOST
        if let wrapping { try configureWrapping(wrapping, surface: surface) }
        #endif
        _ = try render(surface)
        let open = ProcessInfo.processInfo.systemUptime - start
        result("mount and render \(ms(open))")
        #if HICKORY_RUST_HOST
        let measuresSingleLine = wrapping == .prose || wrapping == .code
        if measuresSingleLine {
            let settle = ProcessInfo.processInfo.systemUptime
            try await renderSettledSingleLine(surface)
            let settledWrap = open + (ProcessInfo.processInfo.systemUptime - settle)
            result("mount and settled wrap render \(ms(settledWrap))")
        }
        #endif

        var jumps: [Double] = []
        var edits: [Double] = []
        var settledEdits: [Double] = []
        let editSamples = viewportOnly ? 0 : samples
        for sample in 0..<editSamples {
            let index = sample + 1
            let (offset, edit, editTime) = try autoreleasepool {
                var offset = original.length / samples * index
                if offset < original.length {
                    offset = original.rangeOfComposedCharacterSequence(at: offset).location
                }
                stage("seek \(index)/\(samples)")
                let jump = ProcessInfo.processInfo.systemUptime
                surface.placeCaret(offset)
                _ = try render(surface)
                record("jump", index, ProcessInfo.processInfo.systemUptime - jump, into: &jumps)

                stage("insert \(index)/\(samples)")
                let edit = ProcessInfo.processInfo.systemUptime
                try sendKey(7, "x", [], to: window)
                _ = try render(surface)
                let editTime = ProcessInfo.processInfo.systemUptime - edit
                guard surface.selection() == NSRange(location: offset + 1, length: 0) else {
                    throw CaptureError.benchmarkReplay
                }
                return (offset, edit, editTime)
            }
            #if HICKORY_RUST_HOST
            if measuresSingleLine {
                try await renderSettledSingleLine(surface)
                record("insert and settled wrap", index, ProcessInfo.processInfo.systemUptime - edit, into: &settledEdits)
            }
            #endif
            record("insert", index, editTime, into: &edits)
            try autoreleasepool {
                try sendKey(51, "\u{7F}", [], to: window)
                guard surface.selection() == NSRange(location: offset, length: 0) else {
                    throw CaptureError.benchmarkReplay
                }
            }
            #if HICKORY_RUST_HOST
            if measuresSingleLine { try await renderSettledSingleLine(surface) }
            #endif
        }
        report("jump", jumps)
        report("insert", edits)
        report("insert and settled wrap", settledEdits)

        let selection = surface.selection()
        let clip = surface.scroll.contentView
        let viewport = clip.bounds
        let document = clip.documentRect
        let verticalPan = document.height > viewport.height
        if verticalPan || document.width > viewport.width {
            let current = verticalPan ? viewport.minY : viewport.minX
            let lower = verticalPan ? document.minY : document.minX
            let page = verticalPan ? viewport.height : viewport.width
            let upper = (verticalPan ? document.maxY : document.maxX) - page
            let destination = current > lower ? max(lower, current - page / 2) : min(upper, current + page / 2)
            var alternate = viewport.origin
            if verticalPan { alternate.y = destination } else { alternate.x = destination }
            let operation = verticalPan ? "vertical clip pan" : "horizontal clip pan"
            var pans: [Double] = []
            for sample in 0..<samples {
                stage("pan \(sample + 1)/\(samples)")
                let start = ProcessInfo.processInfo.systemUptime
                try autoreleasepool {
                    let before = clip.bounds.origin
                    clip.scroll(to: sample.isMultiple(of: 2) ? alternate : viewport.origin)
                    surface.scroll.reflectScrolledClipView(clip)
                    _ = try render(surface)
                    let elapsed = ProcessInfo.processInfo.systemUptime - start
                    guard clip.bounds.origin != before, surface.selection() == selection else {
                        throw CaptureError.editBoundary("benchmark clip pan and selection")
                    }
                    record(operation, sample + 1, elapsed, into: &pans)
                }
            }
            report(operation, pans)
        }

        var resizes: [Double] = []
        var settledResizes: [Double] = []
        let widths: [CGFloat] = [320, 480, 720, 560]
        for sample in 0..<samples {
            stage("resize \(sample + 1)/\(samples)")
            let start = ProcessInfo.processInfo.systemUptime
            let elapsed = try autoreleasepool {
                let target = NSSize(width: widths[sample % widths.count], height: 220)
                window.setContentSize(target)
                surface.container.layoutSubtreeIfNeeded()
                _ = try render(surface)
                let elapsed = ProcessInfo.processInfo.systemUptime - start
                guard window.contentView?.bounds.size == target, surface.selection() == selection else {
                    throw CaptureError.editBoundary("benchmark resize and selection")
                }
                return elapsed
            }
            #if HICKORY_RUST_HOST
            if measuresSingleLine {
                try await renderSettledSingleLine(surface)
                let settled = ProcessInfo.processInfo.systemUptime - start
                guard surface.selection() == selection else { throw CaptureError.benchmarkReplay }
                record("resize and settled wrap", sample + 1, settled, into: &settledResizes)
            }
            #endif
            record("resize", sample + 1, elapsed, into: &resizes)
        }
        report("resize", resizes)
        report("resize and settled wrap", settledResizes)
        stage("verify exact source")
        guard surface.readState().0.utf8.elementsEqual(text.utf8) else {
            throw CaptureError.editBoundary("benchmark source byte recovery")
        }
        stage("verified exact source")
    }

    @MainActor
    private static func render(_ surface: Surface) throws -> NSBitmapImageRep {
        let scroll = surface.scroll
        scroll.layoutSubtreeIfNeeded()
        guard let bitmap = scroll.bitmapImageRepForCachingDisplay(in: scroll.bounds) else {
            throw CaptureError.bitmap
        }
        scroll.cacheDisplay(in: scroll.bounds, to: bitmap)
        return bitmap
    }

    @MainActor
    private static func record(
        _ action: String, surface: Surface, in folder: URL
    ) throws -> Step {
        let scroll = surface.scroll
        let bitmap = try render(surface)
        guard let png = bitmap.representation(using: .png, properties: [:]) else {
            throw CaptureError.bitmap
        }
        let image = action + ".png"
        try png.write(to: folder.appendingPathComponent(image), options: .atomic)
        let (text, selection) = surface.readState()
        let origin = scroll.contentView.bounds.origin
        return Step(
            action: action,
            text: text,
            selectionUTF16: [selection.location, selection.length],
            scrollOrigin: [origin.x, origin.y],
            image: image
        )
    }
}
#if HICKORY_RUST_HOST
extension AppKitReference {
    @MainActor fileprivate static func verifyEdits() throws {
        let text = "🐝\r\nalpha\n"
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView,
              let history = editor.undoManager else { throw CaptureError.focus }
        history.groupsByEvent = false
        history.removeAllActions()
        var allowed = false
        var changes: [(String, NSRange)] = []
        editor.permitsEdit = { allowed }
        editor.didEdit = { snapshot, selection in
            changes.append((snapshot.string(in: 0..<snapshot.length) ?? "", selection))
        }
        editor.setCaret(2)
        let initialSelection = editor.sourceSelection
        editor.deleteBackward(nil)
        let base = editor.document.snapshot()
        guard changes.isEmpty, surface.readState().0 == text, editor.sourceSelection == initialSelection else {
            throw CaptureError.editBoundary("read-only deletion")
        }
        allowed = true
        history.beginUndoGrouping()
        let edited = editor.replace(4..<9, in: base, with: "bêta")
        history.endUndoGrouping()
        guard edited, !editor.replace(4..<9, in: base, with: "stale"), changes.count == 1,
              changes[0].0 == "🐝\r\nbêta\n", changes[0].1 == NSRange(location: 8, length: 0),
              history.canUndo else { throw CaptureError.editBoundary("revision and edit notification") }
        history.undo()
        guard changes.count == 2, surface.readState().0 == text, editor.sourceSelection == initialSelection,
              history.canRedo else {
            throw CaptureError.editBoundary("undo (\(changes.count) edit events, selection \(editor.sourceSelection), redo available \(history.canRedo))")
        }
        history.redo()
        guard changes.count == 3, surface.readState().0 == "🐝\r\nbêta\n",
              editor.sourceSelection == NSRange(location: 8, length: 0) else { throw CaptureError.editBoundary("redo") }
        editor.synchronize(source: "🐶\n", selection: NSRange(location: 1, length: 0))
        guard changes.count == 3, surface.readState().0 == "🐶\n", !history.canUndo,
              !history.canRedo, editor.sourceSelection == NSRange(location: 0, length: 0) else {
            throw CaptureError.editBoundary("external synchronization")
        }
    }
}
#endif
#if HICKORY_RUST_HOST
@MainActor private final class TextDropWitness: NSObject, NSDraggingInfo {
    let draggingDestinationWindow: NSWindow?
    var draggingSourceOperationMask: NSDragOperation = .copy
    var draggingLocation: NSPoint
    let draggingPasteboard: NSPasteboard
    var draggingSource: Any?
    let draggingSequenceNumber = 1
    let draggedImageLocation = NSPoint.zero
    let draggedImage: NSImage? = nil
    var draggingFormation: NSDraggingFormation = .none
    var animatesToDestination = false
    var numberOfValidItemsForDrop = 1
    let springLoadingHighlight: NSSpringLoadingHighlight = .none

    init(window: NSWindow, location: NSPoint, board: NSPasteboard) {
        draggingDestinationWindow = window
        draggingLocation = location
        draggingPasteboard = board
    }

    func slideDraggedImage(to screenPoint: NSPoint) {}
    func enumerateDraggingItems(options: NSDraggingItemEnumerationOptions, for view: NSView?, classes: [AnyClass],
                                searchOptions: [NSPasteboard.ReadingOptionKey: Any],
                                using block: (NSDraggingItem, Int, UnsafeMutablePointer<ObjCBool>) -> Void) {}
    func resetSpringLoading() {}

    static func stageMove(in editor: RustEditorView, range: NSRange, offset: Int, board: NSPasteboard) throws -> TextDropWitness {
        guard let window = editor.window, editor.setSelection(range), let item = editor.stageSelectedTextDrag() else {
            throw CaptureError.editBoundary("stage replica move")
        }
        board.clearContents()
        guard board.writeObjects([item]) else { throw CaptureError.editBoundary("publish replica drag board") }
        let rect = editor.firstRect(forCharacterRange: NSRange(location: offset, length: 0), actualRange: nil)
        let point = window.convertPoint(fromScreen: NSPoint(x: rect.minX + 1, y: rect.midY))
        let sender = TextDropWitness(window: window, location: point, board: board)
        sender.draggingSource = editor
        sender.draggingSourceOperationMask = [.copy, .move]
        guard editor.draggingEntered(sender) == .move, editor.prepareForDragOperation(sender) else {
            throw CaptureError.editBoundary("admit replica drag preview")
        }
        return sender
    }
}

extension AppKitReference {
    @MainActor fileprivate static func verifyTextDrop() throws {
        let source = "café first\r\nsecond line\n"
        let insertion = "改🐝\r\n"
        let initial = NSRange(location: 0, length: 4)
        let board = NSPasteboard.withUniqueName()
        defer { board.releaseGlobally() }
        guard board.setString(insertion, forType: .string) else { throw CaptureError.editBoundary("private drop board") }
        func drag(_ surface: Surface, window: NSWindow, offset: Int) throws -> TextDropWitness {
            guard let input = surface.editor as? NSTextInputClient else { throw CaptureError.focus }
            let rect = input.firstRect(forCharacterRange: NSRange(location: offset, length: 0), actualRange: nil)
            let location = window.convertPoint(fromScreen: NSPoint(x: rect.minX + 1, y: rect.midY))
            return TextDropWitness(window: window, location: location, board: board)
        }
        for rust in [false, true] {
            let (window, surface) = try mount(text: source, rust: rust)
            defer { window.orderOut(nil) }
            if let field = surface.editor as? NSTextView {
                field.allowsUndo = true
                guard let container = field.textContainer else { throw CaptureError.focus }
                field.layoutManager?.ensureLayout(for: container)
            }
            guard let history = surface.editor.undoManager else { throw CaptureError.focus }
            history.groupsByEvent = false
            for offset in [8, 2] {
                if let field = surface.editor as? NSTextView { field.setSelectedRange(initial) }
                if let editor = surface.editor as? RustEditorView { _ = editor.setSelection(initial) }
                let sender = try drag(surface, window: window, offset: offset)
                guard surface.editor.draggingEntered(sender) == .copy, surface.editor.draggingUpdated(sender) == .copy,
                      surface.editor.prepareForDragOperation(sender), surface.selection() == initial,
                      surface.readState().0.utf8.elementsEqual(source.utf8) else { throw CaptureError.editBoundary("drop hover") }
                history.beginUndoGrouping()
                let accepted = surface.editor.performDragOperation(sender)
                history.endUndoGrouping()
                surface.editor.concludeDragOperation(sender)
                let expected = (source as NSString).replacingCharacters(in: NSRange(location: offset, length: 0), with: insertion)
                guard accepted, surface.readState().0.utf8.elementsEqual(expected.utf8),
                      surface.selection() == NSRange(location: offset, length: insertion.utf16.count)
                else { throw CaptureError.editBoundary("native text drop bytes and selection") }
                history.undo()
                guard surface.readState().0.utf8.elementsEqual(source.utf8),
                      surface.selection() == NSRange(location: offset, length: 0)
                else { throw CaptureError.editBoundary("native drop Undo") }
            }
        }
        let (window, surface) = try mount(text: source, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        let sender = try drag(surface, window: window, offset: 8)
        guard editor.draggingEntered(sender) == .copy, editor.prepareForDragOperation(sender) else {
            throw CaptureError.editBoundary("drop authority fixture")
        }
        let location = sender.draggingLocation
        sender.draggingLocation = NSPoint(x: -100, y: -100)
        guard editor.draggingUpdated(sender).isEmpty else { throw CaptureError.editBoundary("offscreen drop hover") }
        sender.draggingLocation = location
        guard editor.draggingUpdated(sender) == .copy else { throw CaptureError.editBoundary("return to text during one drag") }
        editor.permitsEdit = { false }
        guard !editor.performDragOperation(sender), editor.document.snapshot().matchesText(source) else {
            throw CaptureError.editBoundary("revoked drop permission")
        }
        editor.permitsEdit = { true }
        guard editor.draggingEntered(sender) == .copy, editor.prepareForDragOperation(sender) else {
            throw CaptureError.editBoundary("stale drop fixture")
        }
        editor.synchronize(source: "!" + source, selection: initial)
        guard !editor.performDragOperation(sender), editor.document.snapshot().matchesText("!" + source) else {
            throw CaptureError.editBoundary("obsolete drop revision")
        }
        sender.draggingSourceOperationMask = .move
        guard editor.draggingEntered(sender).isEmpty, !editor.prepareForDragOperation(sender) else {
            throw CaptureError.editBoundary("unsupported move-only drop")
        }
        editor.synchronize(source: source, selection: initial)
        guard let history = editor.undoManager else { throw CaptureError.focus }
        for (range, offset) in [(0..<4, 8), (5..<10, 2)] {
            let selection = NSRange(location: range.lowerBound, length: range.count)
            guard editor.setSelection(selection), let item = editor.stageSelectedTextDrag() else {
                throw CaptureError.editBoundary("stage selected text drag")
            }
            board.clearContents()
            let original = source as NSString
            let selected = original.substring(with: selection)
            guard board.writeObjects([item]), board.string(forType: .string)?.utf8.elementsEqual(selected.utf8) == true else {
                throw CaptureError.editBoundary("lazy drag text matches the retained selection")
            }
            let inside = try drag(surface, window: window, offset: range.lowerBound + 1)
            inside.draggingSource = editor
            inside.draggingSourceOperationMask = [.copy, .move]
            guard editor.draggingEntered(inside).isEmpty, !editor.performDragOperation(inside),
                  editor.document.snapshot().matchesText(source) else { throw CaptureError.editBoundary("drop inside dragged range") }
            let move = try drag(surface, window: window, offset: offset)
            move.draggingSource = editor
            move.draggingSourceOperationMask = [.copy, .move]
            let destination = offset < range.lowerBound ? offset : offset - range.count
            let remaining = original.replacingCharacters(in: selection, with: "") as NSString
            let expected = remaining.replacingCharacters(in: NSRange(location: destination, length: 0), with: selected)
            guard editor.draggingEntered(move) == .move, editor.performDragOperation(move),
                  editor.document.snapshot().matchesText(expected),
                  editor.sourceSelection == NSRange(location: destination, length: range.count) else {
                throw CaptureError.editBoundary("atomic same-editor move")
            }
            history.undo()
            guard editor.document.snapshot().matchesText(source), editor.sourceSelection == selection else {
                throw CaptureError.editBoundary("same-editor move Undo")
            }
        }
        guard editor.setSelection(initial), let item = editor.stageSelectedTextDrag() else {
            throw CaptureError.editBoundary("stage text copy")
        }
        board.clearContents()
        guard board.writeObjects([item]) else { throw CaptureError.editBoundary("same-editor copy board") }
        let copy = try drag(surface, window: window, offset: 8)
        copy.draggingSource = editor
        copy.draggingSourceOperationMask = [.copy, .move]
        guard editor.draggingEntered(copy) == .move else { throw CaptureError.editBoundary("same-editor copy hover") }
        copy.draggingSourceOperationMask = .copy
        history.groupsByEvent = false
        history.beginUndoGrouping()
        let copied = editor.draggingUpdated(copy) == .copy && editor.performDragOperation(copy)
        history.endUndoGrouping()
        let expectedCopy = (source as NSString).replacingCharacters(in: NSRange(location: 8, length: 0), with: "café")
        guard copied, editor.document.snapshot().matchesText(expectedCopy),
              editor.sourceSelection == NSRange(location: 8, length: 4) else {
            throw CaptureError.editBoundary("copy modifier preserves the original selection's bytes")
        }
        history.undo()
        guard editor.document.snapshot().matchesText(source) else { throw CaptureError.editBoundary("same-editor copy Undo") }
        print("Matched NSTextView text drops and Undo, and rejected revoked, stale and move-only drags.")
        print("Verified staged drag data, same-editor copy, and a single Undo for same-editor moves in both directions.")
        #if HICKORY_EDITOR_COLLABORATION
        try verifyCollaborativeTextDrop()
        #endif
    }

    #if HICKORY_EDITOR_COLLABORATION
    @MainActor private static func verifyCollaborativeTextDrop() throws {
        let font = NSFont.monospacedSystemFont(ofSize: 14, weight: .regular)
        let seed = "one 🐝\r\ncafé second\r\n"
        let origin = RustEditorSurface(replica: RustEditorReplica(clientID: 1901), font: font)
        var seedPacket: Data?
        origin.editor.didProduceUpdate = { seedPacket = $0 }
        origin.editor.insertText(seed)
        let local = RustEditorSurface(replica: RustEditorReplica(clientID: 1902), font: font)
        let remote = RustEditorSurface(replica: RustEditorReplica(clientID: 1903), font: font)
        let window = mountRoom(local)
        defer { window.orderOut(nil) }
        let a = local.editor, b = remote.editor
        guard let seedPacket, a.applyRemote(seedPacket), b.applyRemote(seedPacket),
              a.document.snapshot().matchesText(seed), b.document.snapshot().matchesText(seed),
              !a.canReplayUndo(redo: false) else { throw CaptureError.editBoundary("seed drag replicas") }
        var updatesA: [Data] = [], updatesB: [Data] = []
        a.didProduceUpdate = { updatesA.append($0) }
        b.didProduceUpdate = { updatesB.append($0) }
        let board = NSPasteboard.withUniqueName()
        defer { board.releaseGlobally() }
        func reached(_ expected: String) -> Bool {
            a.document.snapshot().matchesText(expected) && b.document.snapshot().matchesText(expected)
        }
        let original = seed as NSString
        let bee = original.range(of: "🐝")
        let offset = original.range(of: "second").location + 2
        let moved = (original.replacingCharacters(in: bee, with: "") as NSString)
            .replacingCharacters(in: NSRange(location: offset - bee.length, length: 0), with: "🐝")
        let drag = try TextDropWitness.stageMove(in: a, range: bee, offset: offset, board: board)
        guard a.performDragOperation(drag), updatesA.count == 1, updatesB.isEmpty,
              b.applyRemote(updatesA[0]), reached(moved),
              a.sourceSelection == NSRange(location: offset - bee.length, length: bee.length) else {
            throw CaptureError.editBoundary("one replica update for a text move")
        }
        b.setCaret(0)
        b.insertText("λ")
        guard updatesB.count == 1, a.applyRemote(updatesB[0]), reached("λ" + moved),
              a.replayUndo(redo: false), updatesA.count == 2, b.applyRemote(updatesA[1]),
              reached("λ" + seed), !a.canReplayUndo(redo: false) else {
            throw CaptureError.editBoundary("replica move Undo preserves peer source")
        }
        guard a.replayUndo(redo: true), updatesA.count == 3, b.applyRemote(updatesA[2]),
              reached("λ" + moved) else { throw CaptureError.editBoundary("replica move Redo") }

        let stale = try TextDropWitness.stageMove(in: a, range: (("λ" + moved) as NSString).range(of: "🐝"), offset: 1, board: board)
        b.setCaret(b.document.snapshot().length)
        b.insertText("!")
        guard updatesB.count == 2, a.applyRemote(updatesB[1]), !a.prepareForDragOperation(stale),
              !a.performDragOperation(stale), updatesA.count == 3, reached("λ" + moved + "!") else {
            throw CaptureError.editBoundary("peer edit retires a prepared move")
        }
        print("Verified one Yrs move update, peer-preserving Undo and Redo, and refusal after a remote edit.")
    }
    #endif

    @MainActor fileprivate static func verifyHoverGeometry() async throws {
        let text = "visible text\nBefore $x$ after\n| Name |\n| --- |\n" + String(repeating: "next source row\n", count: 250)
        let (window, mounted) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = mounted.editor as? RustEditorView else { throw CaptureError.focus }
        let base = editor.document.snapshot()
        let inlineRange = (text as NSString).range(of: "$x$")
        let inline = NSButton(title: "Equation", target: nil, action: nil)
        let table = NSButton(title: "Table", target: nil, action: nil)
        var report: (@MainActor (CGSize) -> Void)?
        let widget = EditorInlineView(line: 1, range: inlineRange.location..<NSMaxRange(inlineRange), id: "hover-inline") {
            report = $0
            return inline
        }
        let tableBlock = EditorBlock(lines: 2..<4, height: 42, viewID: "hover-table") { table }
        guard editor.textCursorRegions() == [editor.visibleRect],
              editor.present(source: base, blocks: [tableBlock], styles: [], inlineViews: [widget]),
              table.superview === editor, inline.superview === editor, inline.alphaValue == 0,
              let report else { throw CaptureError.editBoundary("mount cursor fixtures") }
        func centre(_ rect: NSRect) -> NSPoint { NSPoint(x: rect.midX, y: rect.midY) }
        func hasTextCursor(at point: NSPoint) -> Bool { editor.textCursorRegions().contains { $0.contains(point) } }
        guard !hasTextCursor(at: centre(table.frame)), hasTextCursor(at: centre(inline.frame)),
              hasTextCursor(at: NSPoint(x: editor.visibleRect.midX, y: editor.visibleRect.minY + 3))
        else { throw CaptureError.editBoundary("opening cursor regions") }
        report(NSSize(width: 80, height: 12))
        for _ in 0..<80 where inline.alphaValue == 0 { try await Task.sleep(for: .milliseconds(10)) }
        guard inline.alphaValue == 1, !hasTextCursor(at: centre(inline.frame)),
              editor.textCursorRegions().allSatisfy({ !$0.intersects(inline.frame) && !$0.intersects(table.frame) })
        else { throw CaptureError.editBoundary("measured preview cursor exclusion") }

        let selection = editor.sourceSelection
        guard editor.scroll(toLine: 200), inline.superview == nil, table.superview == nil,
              editor.textCursorRegions() == [editor.visibleRect], editor.sourceSelection == selection,
              base.matches(editor.document.snapshot())
        else { throw CaptureError.editBoundary("retire offscreen cursor exclusions") }
        print("Verified AppKit I-beam regions before, during and after mounted rich previews.")
    }

    @MainActor fileprivate static func verifyContextMenu() throws {
        let source = "café, alpha_beta don't 😀\r\nsecond line\n"
        let selected = NSRange(location: 0, length: 10)
        let commands = ["cut:", "copy:", "paste:", "pasteAsPlainText:"]
        func require(_ condition: Bool, _ stage: String) throws {
            guard condition else { throw CaptureError.editBoundary(stage) }
        }
        func menu(_ surface: Surface, in window: NSWindow, offset: Int, control: Bool = false) throws -> NSMenu {
            guard let input = surface.editor as? NSTextInputClient else { throw CaptureError.focus }
            let rect = input.firstRect(forCharacterRange: NSRange(location: offset, length: 0), actualRange: nil)
            let point = window.convertPoint(fromScreen: NSPoint(x: rect.minX + 1, y: rect.midY))
            guard let event = NSEvent.mouseEvent(
                with: control ? .leftMouseDown : .rightMouseDown, location: point, modifierFlags: control ? .control : [],
                timestamp: ProcessInfo.processInfo.systemUptime, windowNumber: window.windowNumber,
                context: nil, eventNumber: 0, clickCount: 1, pressure: 1
            ), let contextual = surface.editor.menu(for: event) else { throw CaptureError.editBoundary("contextual menu") }
            contextual.update()
            return contextual
        }
        func matched(_ menu: NSMenu) -> [String] {
            menu.items.compactMap { $0.action.map(NSStringFromSelector) }.filter { commands.contains($0) }
        }
        let (nativeWindow, native) = try mount(text: source, rust: false)
        defer { nativeWindow.orderOut(nil) }
        guard let textView = native.editor as? NSTextView, let container = textView.textContainer else { throw CaptureError.focus }
        textView.layoutManager?.ensureLayout(for: container)
        textView.setSelectedRange(selected)
        let nativeItems = matched(try menu(native, in: nativeWindow, offset: 2))
        try require(native.selection() == selected && nativeItems == commands, "native contextual selection and command order")
        _ = try menu(native, in: nativeWindow, offset: 19, control: true)
        let word = native.selection()
        try require(word == NSRange(location: 17, length: 5), "native Control-click selection")
        nativeWindow.orderOut(nil)

        let (rustWindow, rust) = try mount(text: source, rust: true)
        defer { rustWindow.orderOut(nil) }
        guard let editor = rust.editor as? RustEditorView, let history = editor.undoManager else { throw CaptureError.focus }
        let board = NSPasteboard.withUniqueName()
        defer { board.releaseGlobally() }
        editor.privatePasteboard = board
        history.groupsByEvent = false
        _ = editor.setSelection(selected)
        let inside = try menu(rust, in: rustWindow, offset: 2)
        try require(matched(inside) == nativeItems && rust.selection() == selected, "context menu preserves the clicked selection")
        let outside = try menu(rust, in: rustWindow, offset: 19, control: true)
        try require(rust.selection() == word, "Control-click selects the same word as AppKit")
        func item(_ command: String, in menu: NSMenu) throws -> NSMenuItem {
            guard let item = menu.items.first(where: { $0.action.map(NSStringFromSelector) == command }),
                  item.target === editor else { throw CaptureError.editBoundary("context command target") }
            return item
        }
        func invoke(_ item: NSMenuItem) throws {
            guard let action = item.action,
                  NSApp.sendAction(action, to: item.target, from: item) else { throw CaptureError.editBoundary("context command dispatch") }
        }
        try require(board.setString("untouched", forType: .string), "private contextual clipboard")
        editor.permitsEdit = { false }
        outside.update()
        let cut = try item("cut:", in: outside), copy = try item("copy:", in: outside)
        let paste = try item("pasteAsPlainText:", in: outside)
        try require(!cut.isEnabled && copy.isEnabled && !paste.isEnabled, "context commands follow read-only authority")
        try invoke(cut)
        try invoke(paste)
        try require(rust.readState().0 == source && board.string(forType: .string) == "untouched", "revoked context writes")
        try invoke(copy)
        try require(board.string(forType: .string) == "don't", "contextual copy reads exact source")

        editor.permitsEdit = { true }
        try require(board.setString("改🐝", forType: .string), "private replacement")
        outside.update()
        try require(paste.isEnabled, "paste available after authority returns")
        history.beginUndoGrouping()
        try invoke(paste)
        history.endUndoGrouping()
        try require(rust.readState().0.utf8.elementsEqual(source.replacingOccurrences(of: "don't", with: "改🐝").utf8),
                    "paste and match style writes the exact revision")
        history.undo()
        try require(rust.readState().0.utf8.elementsEqual(source.utf8) && rust.selection() == word, "contextual Undo")
        print("Matched AppKit contextual clipboard commands and selection, and verified guarded clipboard actions and Undo.")
    }

    @MainActor fileprivate static func verifyEditActions() throws {
        let source = "🐝\r\ncafe\u{301}\nend"
        func check(_ condition: Bool, _ stage: String) throws {
            guard condition else { throw CaptureError.editBoundary(stage) }
        }
        func deleteSequence(rust: Bool) throws -> ([String], [NSRange]) {
            let (window, surface) = try mount(text: source, rust: rust)
            defer { window.orderOut(nil) }
            surface.placeCaret(0)
            var snapshots: [String] = [], selections: [NSRange] = []
            for _ in 0..<3 {
                try sendKey(117, "\u{F728}", [], to: window)
                let (text, selection) = surface.readState()
                snapshots.append(text)
                selections.append(selection)
            }
            let selected = window.firstResponder?.tryToPerform(#selector(NSResponder.selectAll(_:)), with: nil)
            try check(selected == true, "Select All in the responder chain")
            selections.append(surface.selection())
            return (snapshots, selections)
        }
        let native = try deleteSequence(rust: false), rust = try deleteSequence(rust: true)
        try check(rust.0.map { Array($0.utf8) } == native.0.map { Array($0.utf8) } && rust.1 == native.1,
                  "native forward delete and Select All; expected \(native), got \(rust)")
        try check(rust.0 == ["\r\ncafe\u{301}\nend", "cafe\u{301}\nend", "afe\u{301}\nend"] && rust.1.last == NSRange(location: 0, length: 8),
                  "deleting an entire emoji and CRLF, then selecting the remaining source")

        let (window, surface) = try mount(text: source, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView, let history = editor.undoManager else { throw CaptureError.focus }
        let board = NSPasteboard.withUniqueName()
        defer { board.releaseGlobally() }
        editor.privatePasteboard = board
        let copy = #selector(NSText.copy(_:)), cut = #selector(NSText.cut(_:)), paste = #selector(NSText.paste(_:))
        func invoke(_ action: Selector) throws {
            try check(window.firstResponder?.tryToPerform(action, with: nil) == true, "clipboard responder \(action)")
        }
        func enabled(_ action: Selector) -> Bool {
            editor.validateUserInterfaceItem(NSMenuItem(title: "", action: action, keyEquivalent: ""))
        }
        try check(!enabled(copy) && !enabled(cut) && !enabled(paste), "empty clipboard menu state")
        let range = NSRange(location: 0, length: 4)
        let saved = "🐝\r\n"
        _ = editor.setSelection(range)
        editor.permitsEdit = { false }
        try check(board.setString("untouched", forType: .string), "private pasteboard setup")
        try check(enabled(copy) && !enabled(cut) && !enabled(paste), "read-only clipboard menu state")
        try invoke(cut)
        try invoke(paste)
        try check(board.string(forType: .string) == "untouched" && surface.readState().0 == source && surface.selection() == range,
                  "refused clipboard actions preserve source, selection, and pasteboard")
        try invoke(copy)
        try check(board.string(forType: .string)?.utf8.elementsEqual(saved.utf8) == true, "exact read-only copy")

        editor.permitsEdit = { true }
        history.groupsByEvent = false
        history.beginUndoGrouping()
        try invoke(cut)
        history.endUndoGrouping()
        try check(surface.readState().0.utf8.elementsEqual(source.utf8.dropFirst(saved.utf8.count)) && surface.selection().length == 0,
                  "cut removes the selected bytes")
        try check(board.string(forType: .string)?.utf8.elementsEqual(saved.utf8) == true, "cut writes the selected bytes")
        history.undo()
        try check(surface.readState().0.utf8.elementsEqual(source.utf8) && surface.selection() == range, "undo restores the cut source")
        history.redo()
        try check(enabled(paste), "editable paste menu state")
        history.beginUndoGrouping()
        try invoke(paste)
        history.endUndoGrouping()
        try check(surface.readState().0.utf8.elementsEqual(source.utf8) && surface.selection() == NSRange(location: 4, length: 0),
                  "paste restores exact emoji and CRLF")
    }
}
#endif
#if HICKORY_RUST_HOST
extension AppKitReference {
    @MainActor fileprivate static func verifyStyleIndex() async throws {
        let row = "🐝 styled row\n"
        let lines = 40_000
        let text = String(repeating: row, count: lines)
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        let source = editor.document.snapshot()
        editor.setCaret(row.utf16.count * 20_000 + 2)
        let viewport = surface.scroll.contentView.bounds.origin
        let selection = editor.sourceSelection
        let palette: [[NSAttributedString.Key: Any]] = [
            [.foregroundColor: NSColor.systemGreen], [.foregroundColor: NSColor.linkColor],
        ]
        let spans = (0..<lines).flatMap { index -> [EditorStyleIndex.Span] in
            let start = index * row.utf16.count
            return [.init(range: start..<(start + 12), paletteIndex: 0),
                    .init(range: (start + 3)..<(start + 9), paletteIndex: 1)]
        }
        let synchronous = spans.enumerated().map { EditorSpan(range: $0.element.range, attributes: palette[$0.offset % 2]) }
        let clock = ContinuousClock()
        let start = clock.now
        guard editor.present(source: source, blocks: [], styles: synchronous) else {
            throw CaptureError.editBoundary("synchronous style presentation")
        }
        let synchronousTime = start.duration(to: clock.now)
        let reference = try render(surface).representation(using: .png, properties: [:])
        let indexed = await Task.detached { EditorStyleIndex(source: source, spans: spans) }.value
        guard let indexed, !editor.present(blocks: [], styles: indexed, palette: [palette[0]]) else {
            throw CaptureError.editBoundary("indexed style palette validation")
        }
        let attach = clock.now
        guard editor.present(blocks: [], styles: indexed, palette: palette) else {
            throw CaptureError.editBoundary("indexed style presentation")
        }
        let attachTime = attach.duration(to: clock.now)
        let captured = try render(surface).representation(using: .png, properties: [:])
        guard reference != nil, captured == reference,
              editor.sourceSelection == selection, surface.scroll.contentView.bounds.origin == viewport else {
            throw CaptureError.editBoundary("indexed style pixels, selection, and viewport")
        }
        guard EditorStyleIndex(source: source, spans: [.init(range: 1..<2, paletteIndex: 0)]) == nil else {
            throw CaptureError.editBoundary("indexed style rejects a split surrogate")
        }
        editor.synchronize(source: text, selection: selection)
        guard !editor.present(blocks: [], styles: indexed, palette: palette) else {
            throw CaptureError.editBoundary("indexed style rejects superseded source")
        }
        print("\(spans.count) style spans: synchronous main-thread presentation \(synchronousTime), pre-indexed attachment \(attachTime).")
    }
}
#endif
#if HICKORY_RUST_HOST
extension AppKitReference {
    @MainActor private static func prepareHorizontalReference(_ surface: Surface, repeatingTabs: Bool = false) throws -> NSTextView {
        guard let stock = surface.editor as? NSTextView else { throw CaptureError.focus }
        stock.isHorizontallyResizable = true
        stock.autoresizingMask = []
        stock.maxSize = NSSize(width: 1_000_000, height: 1_000_000)
        stock.textContainer?.widthTracksTextView = false
        stock.textContainer?.containerSize = stock.maxSize
        surface.scroll.hasHorizontalScroller = true
        if repeatingTabs {
            let paragraph = NSMutableParagraphStyle()
            paragraph.defaultTabInterval = NSParagraphStyle.default.tabStops.first?.location ?? 28
            stock.defaultParagraphStyle = paragraph
            stock.textStorage?.addAttribute(.paragraphStyle, value: paragraph,
                                            range: NSRange(location: 0, length: stock.string.utf16.count))
        }
        if let container = stock.textContainer { stock.layoutManager?.ensureLayout(for: container) }
        if repeatingTabs, let container = stock.textContainer, let manager = stock.layoutManager {
            stock.frame.size.width = manager.usedRect(for: container).width
        } else {
            let width = (stock.string as NSString).size(withAttributes: [.font: stock.font ?? NSFont.systemFont(ofSize: 14)]).width
            stock.frame.size.width = width + 10
        }
        return stock
    }

    @MainActor fileprivate static func verifyLongLine(in folder: URL) throws {
        func lineEdges(rust: Bool) throws -> [NSRange] {
            let (window, surface) = try mount(text: "first\r\ncafé 😀 tail\r\nthird\r\n", rust: rust)
            defer { window.orderOut(nil) }
            surface.placeCaret(10)
            var result: [NSRange] = []
            for (code, key, flags) in [(UInt16(124), "\u{F703}", NSEvent.ModifierFlags.command),
                                       (123, "\u{F702}", [.command, .shift]), (123, "\u{F702}", .command)] {
                try sendKey(code, key, flags, to: window, throughApplication: rust)
                result.append(surface.selection())
            }
            return result
        }
        let native = try lineEdges(rust: false)
        let actual = try lineEdges(rust: true)
        guard actual == native, actual.first?.location == "first\r\ncafé 😀 tail".utf16.count else {
            throw CaptureError.editBoundary("line edge keys; AppKit \(native), Rust \(actual)")
        }
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)

        func horizontalHit(rust: Bool) throws -> Int {
            let text = String(repeating: "0123456789", count: 300)
            let (window, surface) = try mount(text: text, rust: rust)
            defer { window.orderOut(nil) }
            if !rust { _ = try prepareHorizontalReference(surface) }
            guard let input = surface.editor as? any NSTextInputClient, surface.scroll.hasHorizontalScroller else {
                throw CaptureError.editBoundary("mounted horizontal scroll views")
            }
            surface.placeCaret(0)
            let clip = surface.scroll.contentView
            clip.scroll(to: NSPoint(x: 2000, y: 0))
            surface.scroll.reflectScrolledClipView(clip)
            guard clip.bounds.minX == 2000, surface.selection().location == 0 else {
                throw CaptureError.editBoundary("clip pan without moving the source caret (Rust \(rust), x \(clip.bounds.minX), width \(clip.documentRect.width), selection \(surface.selection()))")
            }
            let pointer = surface.editor.convert(NSPoint(x: clip.bounds.minX + 160, y: 8), to: nil)
            _ = try record(rust ? "rust-horizontal" : "appkit-horizontal", surface: surface, in: folder)
            let hit = input.characterIndex(for: window.convertPoint(toScreen: pointer))
            guard let wheel = CGEvent(scrollWheelEvent2Source: nil, units: .pixel, wheelCount: 2, wheel1: 0, wheel2: -180, wheel3: 0),
                  let event = NSEvent(cgEvent: wheel) else { throw CaptureError.keyEvent }
            surface.scroll.scrollWheel(with: event)
            guard clip.bounds.minX > 2000, surface.selection().location == 0 else {
                throw CaptureError.editBoundary("horizontal scroll event without moving source selection (Rust \(rust), x \(clip.bounds.minX))")
            }
            return hit
        }
        let stockHit = try horizontalHit(rust: false)
        let rustHit = try horizontalHit(rust: true)
        guard stockHit == rustHit, rustHit > 200 else {
            throw CaptureError.editBoundary("horizontal hit comparison; AppKit \(stockHit), Rust \(rustHit)")
        }

        let head = "short\r\n"
        let row = String(repeating: "ab", count: 450_000) + " RUST TAIL 🐝"
        let source = head + row + "\r\nnext\r\n"
        let (window, surface) = try mount(text: source, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        let tail = head.utf16.count + row.utf16.count
        editor.setCaret(head.utf16.count + 2)
        let clip = surface.scroll.contentView
        clip.scroll(to: NSPoint(x: (clip.documentRect.width - clip.bounds.width) / 2, y: 0))
        surface.scroll.reflectScrolledClipView(clip)
        let middle = head.utf16.count + 450_000
        let middleRect = editor.firstRect(forCharacterRange: NSRange(location: middle, length: 0), actualRange: nil)
        let middlePoint = editor.convert(window.convertFromScreen(middleRect), from: nil)
        guard !middleRect.isEmpty, middlePoint.intersects(editor.visibleRect), editor.sourceSelection.location == head.utf16.count + 2,
              editor.characterIndex(for: NSPoint(x: middleRect.minX + 0.1, y: middleRect.midY)) == middle else {
            throw CaptureError.editBoundary("horizontal pan and source mapping at the middle of an oversized line")
        }
        _ = try record("long-line-middle", surface: surface, in: folder)
        guard let middleClick = NSEvent.mouseEvent(with: .leftMouseDown,
            location: window.convertPoint(fromScreen: NSPoint(x: middleRect.minX + 0.1, y: middleRect.midY)),
            modifierFlags: [], timestamp: 0, windowNumber: window.windowNumber, context: nil,
            eventNumber: 0, clickCount: 1, pressure: 1) else { throw CaptureError.keyEvent }
        editor.mouseDown(with: middleClick)
        guard editor.sourceSelection.location == middle else { throw CaptureError.editBoundary("click the panned source slice") }
        try sendKey(124, "\u{F703}", .command, to: window, throughApplication: true)
        guard editor.sourceSelection.location == tail,
              let rowFrame = editor.visibleSourceRows().first(where: { $0.line == 1 }) else {
            throw CaptureError.editBoundary("jump to the long row's last source position")
        }
        _ = try record("long-line-tail", surface: surface, in: folder)
        let point = CGPoint(x: editor.visibleRect.maxX - 1, y: editor.visibleRect.minY + rowFrame.y + rowFrame.height / 2)
        guard let click = NSEvent.mouseEvent(with: .leftMouseDown, location: editor.convert(point, to: nil),
            modifierFlags: [], timestamp: 0, windowNumber: window.windowNumber, context: nil,
            eventNumber: 0, clickCount: 1, pressure: 1) else { throw CaptureError.keyEvent }
        editor.mouseDown(with: click)
        guard editor.sourceSelection.location == tail else { throw CaptureError.editBoundary("pointer hit on the rendered tail") }
        try sendKey(7, "x", [], to: window)
        guard surface.readState().0.utf8.elementsEqual((head + row + "x\r\nnext\r\n").utf8) else {
            throw CaptureError.editBoundary("edit the long row before CRLF")
        }
        try sendKey(123, "\u{F702}", .command, to: window, throughApplication: true)
        guard editor.sourceSelection.location == head.utf16.count, clip.bounds.minX == 0 else {
            throw CaptureError.editBoundary("return to the long row's first source position")
        }
        clip.scroll(to: NSPoint(x: 1000, y: 0))
        surface.scroll.reflectScrolledClipView(clip)
        editor.wrapsSourceLines = true
        guard clip.bounds.minX == 0, !surface.scroll.hasHorizontalScroller else {
            throw CaptureError.editBoundary("wrap profile removes the horizontal axis (x \(clip.bounds.minX), scrollbar \(surface.scroll.hasHorizontalScroller))")
        }

        let token = String(repeating: "w", count: 180)
        let tokenSource = token + "\r\nnext\r\n"
        let tokenEnd = NSRange(location: token.utf16.count, length: 0)
        func nativeTokenStops() throws -> (first: NSRange, last: NSRange) {
            let (stockWindow, stock) = try mount(text: tokenSource, rust: false)
            defer { stockWindow.orderOut(nil) }
            stock.placeCaret(0)
            try sendKey(124, "\u{F703}", .command, to: stockWindow)
            let first = stock.selection()
            stock.placeCaret(tokenEnd.location - 1)
            try sendKey(124, "\u{F703}", .command, to: stockWindow)
            return (first, stock.selection())
        }
        let stops = try nativeTokenStops()
        guard stops.first.location > 0, stops.first.location < tokenEnd.location, stops.last == tokenEnd else {
            throw CaptureError.editBoundary("AppKit reference has distinct visual row and token ends: \(stops)")
        }
        window.makeKeyAndOrderFront(nil)
        editor.synchronize(source: tokenSource, selection: NSRange(location: 0, length: 0))
        try sendKey(124, "\u{F703}", .command, to: window, throughApplication: true)
        guard editor.sourceSelection == stops.first else {
            throw CaptureError.editBoundary("wrapped Command–Right: AppKit \(stops.first), Rust \(editor.sourceSelection)")
        }
        editor.setCaret(tokenEnd.location - 1)
        try sendKey(124, "\u{F703}", .command, to: window, throughApplication: true)
        let tokenCaret = editor.firstRect(forCharacterRange: tokenEnd, actualRange: nil)
        let tailPoint = NSPoint(x: tokenCaret.minX - 0.1, y: tokenCaret.midY)
        let localTail = editor.convert(window.convertPoint(fromScreen: tailPoint), from: nil)
        guard editor.sourceSelection == tokenEnd, !tokenCaret.isEmpty, editor.visibleRect.contains(localTail),
              editor.characterIndex(for: tailPoint) == tokenEnd.location, clip.bounds.minX == 0 else {
            throw CaptureError.editBoundary("wrapped profile did not reveal and hit the end of an unbreakable token")
        }
        _ = try record("wrapped-token-tail", surface: surface, in: folder)
        try sendKey(7, "x", [], to: window)
        guard surface.readState().0.utf8.elementsEqual((token + "x\r\nnext\r\n").utf8) else {
            throw CaptureError.editBoundary("edit the visible token tail in the wrapped profile")
        }
        print("Matched AppKit line-edge shortcuts and horizontal hit \(rustHit), and edited a \(row.utf16.count)-unit row at its visible tail.")
        print("Matched AppKit's wrapped stops at \(stops.first.location) and \(stops.last.location), then hit-tested and edited the token tail.")
    }

    @MainActor fileprivate static func verifyHorizontalMetrics(in folder: URL) async throws {
        let phrase = "width 日本語 🐝 89 "
        let text = String(repeating: phrase, count: 900)
        let target = 700 * phrase.utf16.count + "width ".utf16.count
        let targetRange = NSRange(location: target, length: 0)
        let (nativeWindow, native) = try mount(text: text, rust: false)
        defer { nativeWindow.orderOut(nil) }
        let stock = try prepareHorizontalReference(native)
        native.placeCaret(target)
        let expected = stock.convert(nativeWindow.convertFromScreen(stock.firstRect(forCharacterRange: targetRange, actualRange: nil)), from: nil).minX
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        let clip = surface.scroll.contentView
        func caretX() -> CGFloat {
            let screen = editor.firstRect(forCharacterRange: targetRange, actualRange: nil)
            return editor.convert(window.convertFromScreen(screen), from: nil).minX
        }
        editor.setCaret(target)
        let initialX = caretX()
        let relativeX = initialX - clip.bounds.minX
        guard abs(initialX - expected) > 100, clip.bounds.minX > 0, relativeX >= 0, relativeX <= clip.bounds.width else {
            throw CaptureError.editBoundary("provisional horizontal viewport (estimated \(initialX), native \(expected), relative \(relativeX))")
        }
        for _ in 0..<250 where abs(caretX() - expected) > 0.5 { try await Task.sleep(for: .milliseconds(10)) }
        let measured = caretX()
        guard abs(measured - expected) <= 0.5, abs(measured - clip.bounds.minX - relativeX) <= 0.5,
              editor.sourceSelection == targetRange, surface.readState().0 == text else {
            throw CaptureError.editBoundary("measured source anchor (Rust \(measured), native \(expected), relative \(measured - clip.bounds.minX), previous \(relativeX))")
        }
        let rect = editor.firstRect(forCharacterRange: targetRange, actualRange: nil)
        let hit = editor.characterIndex(for: NSPoint(x: rect.minX + 0.25, y: rect.midY))
        guard hit == target else { throw CaptureError.editBoundary("pointer hit after horizontal measurement") }

        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        let nativeClip = native.scroll.contentView
        nativeClip.scroll(to: NSPoint(x: clip.bounds.minX, y: 0))
        native.scroll.reflectScrolledClipView(nativeClip)
        _ = try record("appkit-mixed-width", surface: native, in: folder)
        _ = try record("rust-mixed-width", surface: surface, in: folder)

        let replacement = "short replacement\n"
        editor.synchronize(source: text + "新", selection: .init(location: 0, length: 0))
        editor.synchronize(source: replacement, selection: .init(location: 0, length: 0))
        try await Task.sleep(for: .milliseconds(60))
        guard !surface.scroll.hasHorizontalScroller, abs(clip.bounds.minX) < 0.5, surface.readState().0 == replacement else {
            throw CaptureError.editBoundary("superseded horizontal measurement cannot widen replacement source (bar \(surface.scroll.hasHorizontalScroller), x \(clip.bounds.minX), width \(clip.documentRect.width), source length \(surface.readState().0.utf16.count))")
        }
        print("Matched AppKit's horizontal coordinate on a \(text.utf16.count)-unit mixed-width row and retained the source caret as metrics arrived.")
    }

    @MainActor fileprivate static func verifyHorizontalTabs(in folder: URL) async throws {
        let phrase = "let\tx\t= 日本語\t🐝\t"
        let text = String(repeating: phrase, count: 180)
        let target = 137 * phrase.utf16.count + "let\tx\t".utf16.count
        let targetRange = NSRange(location: target, length: 0)
        let (nativeWindow, native) = try mount(text: text, rust: false)
        defer { nativeWindow.orderOut(nil) }
        let stock = try prepareHorizontalReference(native, repeatingTabs: true)
        native.placeCaret(target)
        let nativeRect = stock.firstRect(forCharacterRange: targetRange, actualRange: nil)
        let expected = stock.convert(nativeWindow.convertFromScreen(nativeRect), from: nil).minX
        guard nativeRect.height > 0, expected > 1000 else { throw CaptureError.editBoundary("native repeating tab ruler at a distant column") }
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        func caretX(_ range: NSRange) -> CGFloat {
            let screen = editor.firstRect(forCharacterRange: range, actualRange: nil)
            return editor.convert(window.convertFromScreen(screen), from: nil).minX
        }
        editor.setCaret(target)
        for _ in 0..<250 where abs(caretX(targetRange) - expected) > 0.5 { try await Task.sleep(for: .milliseconds(10)) }
        let actual = caretX(targetRange)
        guard abs(actual - expected) <= 0.5, editor.sourceSelection == targetRange else {
            throw CaptureError.editBoundary("repeating tab coordinate (AppKit \(expected), Rust \(actual))")
        }
        let clip = surface.scroll.contentView
        let oldX = clip.bounds.minX
        clip.scroll(to: NSPoint(x: oldX - 186, y: 0))
        surface.scroll.reflectScrolledClipView(clip)
        guard abs(caretX(targetRange) - expected) <= 0.5 else {
            throw CaptureError.editBoundary("tab rulers keep their phase across viewport slices")
        }
        let pannedRect = editor.firstRect(forCharacterRange: targetRange, actualRange: nil)
        guard editor.characterIndex(for: NSPoint(x: pannedRect.minX + 0.25, y: pannedRect.midY)) == target else {
            throw CaptureError.editBoundary("hit the source position after a far tab")
        }
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        let nativeClip = native.scroll.contentView
        nativeClip.scroll(to: NSPoint(x: clip.bounds.minX, y: 0))
        native.scroll.reflectScrolledClipView(nativeClip)
        _ = try record("appkit-tabbed-line", surface: native, in: folder)
        _ = try record("rust-tabbed-line", surface: surface, in: folder)

        let giant = String(repeating: "id\t", count: 200_000) + "tail\r\n"
        let giantTarget = 480_000
        let giantRange = NSRange(location: giantTarget, length: 0)
        let ruler = NSParagraphStyle.default.tabStops.first?.location ?? 28
        let giantX = CGFloat(giantTarget / 3) * ruler + 5
        editor.synchronize(source: giant, selection: .init(location: 0, length: 0))
        let style = EditorSpan(range: 0..<(giant.utf16.count - 2), attributes: [.foregroundColor: NSColor.systemGreen])
        guard editor.present(source: editor.document.snapshot(), blocks: [], styles: [style], codeLines: [0]) else {
            throw CaptureError.editBoundary("install paint-only styling for the tabbed source")
        }
        editor.setCaret(giantTarget)
        for _ in 0..<250 where abs(caretX(giantRange) - giantX) > 0.5 { try await Task.sleep(for: .milliseconds(10)) }
        let actualGiant = caretX(giantRange)
        guard abs(actualGiant - giantX) <= 0.5, editor.sourceSelection == giantRange,
              surface.readState().0.utf8.elementsEqual(giant.utf8) else {
            throw CaptureError.editBoundary("measure the far column of the giant tabbed row (expected \(giantX), actual \(actualGiant))")
        }
        let giantRect = editor.firstRect(forCharacterRange: giantRange, actualRange: nil)
        let point = window.convertPoint(fromScreen: NSPoint(x: giantRect.minX + 0.25, y: giantRect.midY))
        guard let click = NSEvent.mouseEvent(with: .leftMouseDown, location: point, modifierFlags: [], timestamp: 0,
            windowNumber: window.windowNumber, context: nil, eventNumber: 0, clickCount: 1, pressure: 1) else { throw CaptureError.keyEvent }
        editor.mouseDown(with: click)
        guard editor.sourceSelection == giantRange else { throw CaptureError.editBoundary("click the giant tabbed row") }
        _ = try record("giant-tabbed-line", surface: surface, in: folder)
        try sendKey(7, "x", [], to: window)
        let changed = editor.document.snapshot()
        let around = (giantTarget - 3)..<(giantTarget + 4)
        guard changed.length == giant.utf16.count + 1, changed.string(in: around) == "id\txid\t",
              changed.string(in: (changed.length - 6)..<changed.length) == "tail\r\n" else {
            throw CaptureError.editBoundary("edit at the measured tab column without disturbing CRLF")
        }
        print("Matched AppKit's configured tab ruler and edited a 600004-unit tabbed row at its measured source position.")
    }
}
#endif
#if HICKORY_RUST_HOST
private final class CaretFixtureWindow: NSWindow {
    private var fixtureIsKey = false
    override var isKeyWindow: Bool { fixtureIsKey }

    func setFixtureKey(_ key: Bool) {
        fixtureIsKey = key
        let name = key ? NSWindow.didBecomeKeyNotification : NSWindow.didResignKeyNotification
        NotificationCenter.default.post(name: name, object: self)
    }
}

extension AppKitReference {
    @MainActor fileprivate static func verifyCaret(in folder: URL) async throws {
        let (mountedWindow, surface) = try mount(text: "one café 🐝\nsecond line\n", rust: true, window:
            CaretFixtureWindow(contentRect: NSRect(x: 80, y: 80, width: 560, height: 220),
                               styleMask: [.titled], backing: .buffered, defer: false))
        defer { mountedWindow.orderOut(nil) }
        guard let window = mountedWindow as? CaretFixtureWindow, let editor = surface.editor as? RustEditorView else {
            throw CaptureError.focus
        }
        func nativeIndicator() -> NSTextInsertionIndicator? {
            editor.subviews.compactMap { $0 as? NSTextInsertionIndicator }.first
        }
        func waitFor(_ stage: String, _ predicate: () -> Bool) async throws {
            for _ in 0..<32 {
                if predicate() { return }
                try await Task.sleep(for: .milliseconds(10))
            }
            throw CaptureError.editBoundary("insertion indicator \(stage)")
        }
        _ = try render(surface)
        guard nativeIndicator() == nil else {
            throw CaptureError.editBoundary("a background editor created an indicator before first paint")
        }
        editor.isEditable = false
        window.setFixtureKey(true)
        await Task.yield()
        _ = try render(surface)
        guard nativeIndicator() == nil else {
            throw CaptureError.editBoundary("a focused read-only editor created an insertion indicator")
        }
        editor.isEditable = true
        try await waitFor("focus") { nativeIndicator().map { $0.displayMode == .automatic && $0.frame.height > 0 } == true }
        guard let indicator = nativeIndicator() else { throw CaptureError.focus }
        let start = indicator.frame
        editor.setCaret(3)
        try await waitFor("moves to the selected offset") { indicator.frame.minX > start.minX }
        _ = editor.setSelection(NSRange(location: 1, length: 2))
        try await waitFor("hides during selection") { indicator.displayMode == .hidden }
        editor.setCaret(3)
        try await waitFor("returns after selection") { indicator.displayMode == .automatic }
        editor.isEditable = false
        try await waitFor("hides while read-only") { indicator.displayMode == .hidden }
        editor.isEditable = true
        try await waitFor("returns when editing is available") { indicator.displayMode == .automatic }
        var permitsEdit = true
        editor.permitsEdit = { permitsEdit }
        permitsEdit = false
        editor.refreshEditingAppearance()
        try await waitFor("hides when the host withdraws write permission") { indicator.displayMode == .hidden }
        permitsEdit = true
        editor.refreshEditingAppearance()
        try await waitFor("returns when the host restores write permission") { indicator.displayMode == .automatic }
        _ = window.makeFirstResponder(nil)
        try await waitFor("hides on focus loss") { indicator.displayMode == .hidden }
        guard window.makeFirstResponder(editor) else { throw CaptureError.focus }
        try await waitFor("returns on focus gain") { indicator.displayMode == .automatic }
        window.setFixtureKey(false)
        try await waitFor("hides on key-window loss") { indicator.displayMode == .hidden }
        window.setFixtureKey(true)

        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        func captureIndicator(_ name: String) throws {
            indicator.displayMode = .visible
            defer { indicator.displayMode = .automatic }
            _ = try record(name, surface: surface, in: folder)
        }
        let prose = String(repeating: "one two three four five ", count: 12)
        editor.synchronize(source: prose, selection: NSRange(location: 0, length: 0))
        editor.wrapsSourceLines = true
        editor.setCaret(prose.utf16.count - 5)
        try await waitFor("on the wrapped continuation") {
            indicator.displayMode == .automatic && indicator.frame.minY > start.height
        }
        try captureIndicator("wrapped-caret")

        editor.wrapsSourceLines = false
        let long = String(repeating: "ab", count: 450_000) + " LONG TAIL 🐝"
        editor.synchronize(source: long, selection: NSRange(location: 0, length: 0))
        editor.setCaret(long.utf16.count)
        try await waitFor("at the right of the visible long-line tail") {
            indicator.displayMode == .automatic && indicator.frame.minY == start.minY
                && indicator.frame.maxX <= editor.visibleRect.maxX && indicator.frame.minX > editor.visibleRect.maxX - 12
        }
        try captureIndicator("long-line-caret")
        print("Verified the AppKit insertion indicator through focus, read-only state, wrapping and long-line jumps.")
    }
}
#endif
extension AppKitReference {
    private struct CompositionStep: Encodable, Equatable {
        let action: String
        let text: String
        let selectionUTF16: [Int]
        let markedUTF16: [Int]?
        let candidateRectInEditor: [CGFloat]?
        let image: String
    }

    @MainActor @discardableResult private static func recordComposition(
        in folder: URL, rust: Bool, appearance: NSAppearance.Name = .aqua
    ) throws -> [CompositionStep] {
        let original = "a 🐝 z"
        let (window, surface) = try mount(text: original, rust: rust, appearance: appearance)
        defer { window.orderOut(nil) }
        guard surface.editor.effectiveAppearance.bestMatch(from: [.aqua, .darkAqua]) == appearance else {
            throw CaptureError.editBoundary("mounting composition in \(appearance.rawValue)")
        }
        guard let editor = surface.editor as? any NSTextInputClient else { throw CaptureError.focus }
        (surface.editor as? NSTextView)?.allowsUndo = true
        var publications = 0
        #if HICKORY_RUST_HOST
        if let host = surface.editor as? RustEditorView {
            host.documentUndoManager = UndoManager()
            host.didEdit = { _, _ in publications += 1 }
        }
        #endif
        guard let undo = surface.editor.undoManager else { throw CaptureError.editBoundary("composition undo manager") }
        undo.groupsByEvent = false
        let unspecified = NSRange(location: NSNotFound, length: 0)
        let replaced = NSRange(location: 2, length: 2)
        let endOfMark = NSRange(location: 2, length: 0)
        var steps: [CompositionStep] = []
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)

        func selectOriginal() {
            (surface.editor as? NSTextView)?.setSelectedRange(replaced)
            #if HICKORY_RUST_HOST
            _ = (surface.editor as? RustEditorView)?.setSelection(replaced)
            #endif
        }

        func observe(_ action: String, _ text: String, _ selection: [Int], marked: [Int]? = nil) throws {
            let mark = editor.markedRange()
            let markedUTF16 = editor.hasMarkedText() ? [mark.location, mark.length] : nil
            let observed = try record(action, surface: surface, in: folder)
            let visible = editor.attributedSubstring(forProposedRange: NSRange(location: 0, length: text.utf16.count), actualRange: nil)?.string
            let inputSelection = editor.selectedRange()
            let selected = [inputSelection.location, inputSelection.length]
            guard visible == text, markedUTF16 == marked, selected == selection else {
                throw CaptureError.editBoundary("composition at \(action), observed \(String(describing: visible)), selection \(selected), mark \(String(describing: markedUTF16))")
            }
            if rust {
                let expectedEdits = ["commit": 1, "undo": 2, "unmark": 3, "undo-unmark": 4, "explicit-replacement": 4]
                guard observed.text == (marked == nil ? text : original), publications == expectedEdits[action, default: 0] else {
                    throw CaptureError.editBoundary("authoritative source before or after \(action)")
                }
            }
            var candidateRect: [CGFloat]?
            if markedUTF16 != nil {
                let screen = editor.firstRect(forCharacterRange: mark, actualRange: nil)
                let rect = surface.editor.convert(window.convertFromScreen(screen), from: nil)
                guard !rect.isEmpty, rect.intersects(surface.editor.visibleRect) else {
                    throw CaptureError.editBoundary("native candidate anchor at \(action)")
                }
                candidateRect = [rect.minX, rect.minY, rect.width, rect.height]
            }
            steps.append(CompositionStep(action: action, text: text, selectionUTF16: selected,
                                         markedUTF16: markedUTF16, candidateRectInEditor: candidateRect, image: observed.image))
        }

        selectOriginal()
        try observe("selection", original, [2, 2])
        undo.beginUndoGrouping()
        editor.setMarkedText("にほ", selectedRange: endOfMark, replacementRange: unspecified)
        try observe("mark", "a にほ z", [4, 0], marked: [2, 2])
        editor.setMarkedText("日本語", selectedRange: NSRange(location: 1, length: 1), replacementRange: unspecified)
        try observe("update", "a 日本語 z", [3, 1], marked: [2, 3])
        editor.insertText("日本", replacementRange: unspecified)
        undo.endUndoGrouping()
        try observe("commit", "a 日本 z", [4, 0])
        undo.undo()
        try observe("undo", original, [4, 0])

        selectOriginal()
        undo.beginUndoGrouping()
        editor.setMarkedText("仮名", selectedRange: endOfMark, replacementRange: unspecified)
        editor.unmarkText()
        undo.endUndoGrouping()
        try observe("unmark", "a 仮名 z", [4, 0])
        undo.undo()
        try observe("undo-unmark", original, [4, 0])

        selectOriginal()
        undo.beginUndoGrouping()
        editor.setMarkedText("日本語", selectedRange: endOfMark, replacementRange: unspecified)
        editor.setMarkedText("の", selectedRange: NSRange(location: 1, length: 0),
                             replacementRange: NSRange(location: 1, length: 1))
        try observe("explicit-replacement", "aの日本語 z", [2, 0], marked: [1, 1])
        editor.unmarkText()
        undo.endUndoGrouping()

        #if HICKORY_RUST_HOST
        if let host = surface.editor as? RustEditorView {
            guard publications == 5, surface.readState().0 == "aの日本語 z" else {
                throw CaptureError.editBoundary("commit of disjoint composition ranges")
            }
            host.setMarkedText("仮", selectedRange: NSRange(location: 1, length: 0), replacementRange: unspecified)
            host.cancelOperation(nil)
            guard !host.isComposingText, publications == 5, surface.readState().0 == "aの日本語 z" else {
                throw CaptureError.editBoundary("cancel without publishing source or undo")
            }
            host.setMarkedText("仮", selectedRange: NSRange(location: 1, length: 0), replacementRange: unspecified)
            host.isEditable = false
            host.insertText("名", replacementRange: unspecified)
            guard !host.isComposingText, publications == 5, surface.readState().0 == "aの日本語 z" else {
                throw CaptureError.editBoundary("revoked write permission during composition")
            }
        }
        #endif
        let encoder = JSONEncoder()
        encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
        try encoder.encode(steps).write(to: folder.appendingPathComponent("composition.json"), options: .atomic)
        print("Captured \(steps.count) \(rust ? "Rust editor" : "native AppKit") composition states.")
        return steps
    }

    @MainActor private static func verifyCompositionParity(in folder: URL) throws {
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        let appearances: [(String, NSAppearance.Name)] = [("light", .aqua), ("dark", .darkAqua)]
        func pixels(_ image: URL) throws -> Data {
            guard let bitmap = NSBitmapImageRep(data: try Data(contentsOf: image)),
                  let normalized = bitmap.representation(using: .bmp, properties: [:]) else { throw CaptureError.bitmap }
            return normalized
        }
        for (label, appearance) in appearances {
            let stockFolder = folder.appendingPathComponent("\(label)-stock")
            let rustFolder = folder.appendingPathComponent("\(label)-rust")
            let stock = try recordComposition(in: stockFolder, rust: false, appearance: appearance)
            let rust = try recordComposition(in: rustFolder, rust: true, appearance: appearance)
            guard stock.count == rust.count else { throw CaptureError.editBoundary("\(label) composition step count") }
            for (expected, actual) in zip(stock, rust) {
                guard expected == actual else {
                    throw CaptureError.editBoundary("\(label) composition state at \(expected.action)")
                }
                guard try pixels(stockFolder.appendingPathComponent(expected.image))
                    == pixels(rustFolder.appendingPathComponent(actual.image)) else {
                    throw CaptureError.editBoundary("\(label) composition pixels at \(expected.action)")
                }
            }
            print("Matched stock AppKit composition geometry and pixels in \(label) appearance.")
        }
    }
}
#if HICKORY_RUST_HOST
extension AppKitReference {
    @MainActor private static func verifyProseEdit() throws {
        let text = "aa bb\r\ncc dddd\neeeeee\r\n\r\n" + String(repeating: "Next paragraph.\n\n", count: 200)
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        editor.wrapsSourceLines = true
        let original = editor.document.snapshot()
        guard let index = EditorProseIndex(source: original, paragraphs: [0..<3]),
              let styles = EditorStyleIndex(source: original, spans: []),
              editor.present(blocks: [], styles: styles, palette: [], proseIndex: index),
              let second = original.line(1) else { throw CaptureError.editBoundary("initial authored paragraph") }

        func joined() -> Bool {
            let start = editor.firstRect(forCharacterRange: NSRange(location: 0, length: 0), actualRange: nil)
            let middle = editor.firstRect(forCharacterRange: NSRange(location: second.lowerBound, length: 0), actualRange: nil)
            return !start.isEmpty && !middle.isEmpty && abs(start.midY - middle.midY) < 1 && middle.minX > start.minX
        }

        let target = second.lowerBound + 1
        let insertion = NSRange(location: target, length: 0)
        guard joined(), editor.setSelection(insertion) else { throw CaptureError.editBoundary("initial folded row") }
        editor.insertText("X", replacementRange: NSRange(location: NSNotFound, length: 0))
        let edited = (text as NSString).replacingCharacters(in: insertion, with: "X")
        guard editor.document.snapshot().matchesText(edited), joined(),
              editor.sourceSelection == NSRange(location: target + 1, length: 0) else {
            throw CaptureError.editBoundary("prose during native typing")
        }
        guard editor.replayUndo(redo: false), editor.document.snapshot().matchesText(text), joined(),
              editor.replayUndo(redo: true), editor.document.snapshot().matchesText(edited), joined() else {
            throw CaptureError.editBoundary("prose through native Undo and Redo")
        }
        guard editor.scroll(toLine: 180), editor.visibleSourceRows().first?.line == 180,
              editor.cachedWrapMeasurement(forParagraphStartingAt: 0) == nil else {
            throw CaptureError.editBoundary("evict the provisional paragraph")
        }
        let cached = editor.wrapCacheEntryCount
        guard joined(), editor.visibleSourceRows().first?.line == 180, editor.wrapCacheEntryCount == cached,
              editor.scroll(toLine: 0), joined() else {
            throw CaptureError.editBoundary("offscreen provisional caret geometry")
        }
        let current = editor.document.snapshot()
        guard let currentStyles = EditorStyleIndex(source: current, spans: []),
              !editor.present(blocks: [], styles: currentStyles, palette: [], proseIndex: index), joined(),
              editor.present(blocks: [], styles: currentStyles, palette: []), !joined() else {
            throw CaptureError.editBoundary("authoritative paragraph replacement")
        }
        guard let currentProse = EditorProseIndex(source: current, paragraphs: [0..<3]),
              editor.present(blocks: [], styles: currentStyles, palette: [], proseIndex: currentProse),
              editor.setSelection(NSRange(location: second.lowerBound, length: 0)) else {
            throw CaptureError.editBoundary("authored line start")
        }
        editor.insertText("Y", replacementRange: NSRange(location: NSNotFound, length: 0))
        guard joined(), editor.setSelection(NSRange(location: second.lowerBound, length: 0)) else {
            throw CaptureError.editBoundary("continued prose after typing at the authored line start")
        }
        guard editor.setSelection(NSRange(location: second.lowerBound + 2, length: 0)) else { throw CaptureError.focus }
        editor.insertText("\n", replacementRange: NSRange(location: NSNotFound, length: 0))
        guard joined(), !editor.visibleSourceRows().contains(where: { $0.line == 2 }),
              editor.replayUndo(redo: false), joined(),
              editor.setSelection(NSRange(location: second.lowerBound, length: 0)) else {
            throw CaptureError.editBoundary("keep paragraph flowing when Enter inserts a soft break")
        }
        editor.insertText("# ", replacementRange: NSRange(location: NSNotFound, length: 0))
        guard !joined() else { throw CaptureError.editBoundary("possible heading at the authored line start") }
        print("AppKit kept authored prose joined through typing, Undo, Redo and geometry queries, then accepted the current paragraph index.")
    }

    @MainActor private static func verifyWrapReuse() async throws {
        let header = "Header\r\n"
        let line = String(repeating: "blue and green café 🐝 after ", count: 850)
        let original = header + line
        let (window, surface) = try mount(text: original, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        editor.wrapsSourceLines = true
        let initial = editor.document.snapshot()
        let baseFont = NSFont.monospacedSystemFont(ofSize: 16, weight: .regular)
        let widerFont = NSFont.monospacedSystemFont(ofSize: 19, weight: .regular)
        let caretInLine = line.utf16.count - 3
        func style(_ source: RustEditorSnapshot, start: Int, font: NSFont) -> Bool {
            guard let styles = EditorStyleIndex(source: source, spans: [
                .init(range: (start + 9)..<(start + 24), paletteIndex: 0),
            ]) else { return false }
            return editor.present(blocks: [], styles: styles, palette: [[.font: font]])
        }
        func waitForGeometry(after previous: AnyObject? = nil) async throws -> AnyObject {
            let deadline = ContinuousClock.now + .seconds(6)
            while ContinuousClock.now < deadline {
                if let current = editor.cachedLongWrapGeometry(forSourceLine: 1), current !== previous { return current }
                try await Task.sleep(for: .milliseconds(10))
            }
            throw CaptureError.editBoundary("missing or stale whole-line measurements")
        }
        let start = header.utf16.count
        let firstSelection = NSRange(location: start + caretInLine, length: 0)
        guard style(initial, start: start, font: baseFont), editor.setSelection(firstSelection) else {
            throw CaptureError.editBoundary("styled whole-line fixture")
        }
        let first = try await waitForGeometry()
        let movedStart = start + 1
        let selection = NSRange(location: movedStart + caretInLine, length: 0)
        guard editor.applyReviewedReplacements([.init(range: 0..<0, text: "X")], in: initial,
                                               selection: selection, preserveViewport: true) else {
            throw CaptureError.editBoundary("edit above a measured line")
        }
        let moved = editor.document.snapshot()
        guard style(moved, start: movedStart, font: baseFont), editor.setSelection(selection) else {
            throw CaptureError.editBoundary("shifted font runs")
        }
        let reused = try await waitForGeometry()
        let rect = editor.firstRect(forCharacterRange: selection, actualRange: nil)
        guard first === reused, moved.matchesText("X" + original), editor.sourceSelection == selection,
              !rect.isEmpty, editor.characterIndex(for: NSPoint(x: rect.minX + 0.25, y: rect.midY)) == selection.location else {
            throw CaptureError.editBoundary("whole-line geometry reuse and source rebase")
        }
        let edit = movedStart..<(movedStart + 1)
        guard editor.applyReviewedReplacements([.init(range: edit, text: "z")], in: moved,
                                               selection: selection, preserveViewport: true) else {
            throw CaptureError.editBoundary("same-length edit in the measured line")
        }
        let changed = editor.document.snapshot()
        guard style(changed, start: movedStart, font: baseFont), editor.setSelection(selection) else {
            throw CaptureError.editBoundary("restyle edited line")
        }
        let remeasured = try await waitForGeometry(after: reused)
        guard style(changed, start: movedStart, font: widerFont) else {
            throw CaptureError.editBoundary("change the font without changing the source")
        }
        _ = try await waitForGeometry(after: remeasured)
        print("Reused AppKit's whole-line measurements after shifting the source and remeasured text and font changes.")
    }

    @MainActor private static func verifyWrapScrollReuse() async throws {
        // Exceed the whole-line shaping limit so there is no recent whole-line
        // measurement that can hide eviction of the installed wrap rows.
        let longLine = String(repeating: "alpha bravo café 🐝 delta echo ", count: 5_800)
        let text = longLine + "\r\n" + String(repeating: "Following source line.\r\n", count: 96)
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        editor.wrapsSourceLines = true
        func waitForWrap(_ line: Int) async throws {
            let deadline = ContinuousClock.now + .seconds(10)
            while ContinuousClock.now < deadline {
                if editor.hasInstalledWrap(forSourceLine: line) { return }
                try await Task.sleep(for: .milliseconds(10))
            }
            throw CaptureError.editBoundary("measure oversized source line \(line)")
        }
        try await waitForWrap(0)
        let selection = editor.sourceSelection
        guard editor.hasInstalledWrap(forSourceLine: 0), let initial = editor.visibleSourceRows().first,
              initial.line == 0, editor.scroll(toLine: 1), editor.visibleSourceRows().first?.line == 1 else {
            throw CaptureError.editBoundary("scroll beyond the measured oversized line")
        }
        // Both moves run on the main actor without yielding to the wrap worker.
        guard editor.scroll(toLine: 0), editor.hasInstalledWrap(forSourceLine: 0),
              let returned = editor.visibleSourceRows().first, returned.line == 0, returned.height == initial.height,
              editor.sourceSelection == selection else {
            throw CaptureError.editBoundary("reuse the installed oversized line on a nearby scroll reversal")
        }
        guard editor.scroll(toLine: 40), editor.visibleSourceRows().first?.line == 40,
              !editor.hasInstalledWrap(forSourceLine: 0), editor.document.snapshot().matchesText(text) else {
            throw CaptureError.editBoundary("evict oversized visual rows beyond the wrap margin")
        }
        print("AppKit kept \(longLine.utf16.count) units of measured wrap across a nearby scroll reversal and evicted it after a distant jump.")

        let large = String(repeating: "alpha bravo café 🐝 delta echo ", count: 36_000)
        let pair = large + "\r\n" + large + "\r\n" + String(repeating: "Following source line.\r\n", count: 32)
        editor.synchronize(source: pair, selection: NSRange(location: 0, length: 0))
        guard editor.scroll(toLine: 0) else { throw CaptureError.editBoundary("open the first large source line") }
        try await waitForWrap(0)
        guard editor.scroll(toLine: 1) else { throw CaptureError.editBoundary("seek to the second large source line") }
        try await waitForWrap(1)
        guard !editor.hasInstalledWrap(forSourceLine: 0), editor.visibleSourceRows().first?.line == 1,
              editor.document.snapshot().matchesText(pair) else {
            throw CaptureError.editBoundary("give the visible oversized row priority over cached preceding rows")
        }
        print("AppKit measured the visible \(large.utf16.count)-unit row and retired its preceding peer under the wrap budget.")
    }

    @MainActor private static func verifyCodeContext() async throws {
        let repeated = String(repeating: "alpha,beta,", count: 7) + "🐝tail"
        for opener in ["/*", "\"\"\""] {
            // The unclosed token in one fence must leave the next fence alone.
            let text = [opener, repeated, "prose", "prepare()", repeated].joined(separator: "\r\n")
            let (window, surface) = try mount(text: text, rust: true)
            defer { window.orderOut(nil) }
            window.setContentSize(NSSize(width: 240, height: 270))
            surface.container.layoutSubtreeIfNeeded()
            guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
            let code = IndexSet([0, 1, 3, 4])
            func present() -> Bool {
                editor.present(source: editor.document.snapshot(), blocks: [], styles: [], codeLines: code)
            }
            guard present() else { throw CaptureError.editBoundary("present both code regions") }
            editor.wrapsSourceLines = true
            let original = editor.document.snapshot()
            guard !editor.hasInstalledWrap(forSourceLine: 1), editor.hasInstalledWrap(forSourceLine: 4),
                  original.matchesText(text) else { throw CaptureError.editBoundary("isolated fence and protected code row") }
            guard editor.applyReviewedReplacements([.init(range: 0..<opener.utf16.count, text: "ok")], in: original,
                                                    selection: NSRange(location: 0, length: 0), preserveViewport: true),
                  present(), editor.hasInstalledWrap(forSourceLine: 1),
                  editor.document.snapshot().matchesText("ok" + String(text.dropFirst(opener.count))) else {
                throw CaptureError.editBoundary("refresh code wrapping after editing the opener")
            }
        }
        for copies in [180, 4_900] {
            let prefix = "/*\r\n"
            let body = repeated + " */"
            let text = prefix + body + String(repeating: " call(first, second, third);", count: copies) + "\r\nend"
            let (window, surface) = try mount(text: text, rust: true)
            defer { window.orderOut(nil) }
            window.setContentSize(NSSize(width: 240, height: 270))
            surface.container.layoutSubtreeIfNeeded()
            guard let editor = surface.editor as? RustEditorView,
                  editor.present(source: editor.document.snapshot(), blocks: [], styles: [],
                                 codeLines: IndexSet(integersIn: 0..<3)) else { throw CaptureError.focus }
            editor.wrapsSourceLines = true
            try await renderSettledSingleLine(surface, line: 1)
            let start = prefix.utf16.count
            let first = editor.firstRect(forCharacterRange: NSRange(location: start, length: 0), actualRange: nil)
            let tail = editor.firstRect(forCharacterRange: NSRange(location: start + body.utf16.count - 1, length: 0),
                                        actualRange: nil)
            guard !first.isEmpty, !tail.isEmpty, first.midY == tail.midY,
                  editor.document.snapshot().matchesText(text) else {
                throw CaptureError.editBoundary("multiline token is atomic in the deferred code row")
            }
        }
        let paddingLines = 36_000
        let prefix = "/*\r\n" + String(repeating: "quoted, text.\r\n", count: paddingLines)
        let text = prefix + repeated + "\r\n*/\r\n" + repeated
        let protectedLine = 1 + paddingLines
        let ordinaryLine = protectedLine + 2
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        window.setContentSize(NSSize(width: 240, height: 270))
        surface.container.layoutSubtreeIfNeeded()
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        func present() -> Bool {
            editor.present(source: editor.document.snapshot(), blocks: [], styles: [],
                           codeLines: IndexSet(integersIn: 0..<(ordinaryLine + 1)))
        }
        let selection = NSRange(location: prefix.utf16.count + 8, length: 3)
        guard present(), editor.scroll(toLine: protectedLine), editor.setSelection(selection) else {
            throw CaptureError.editBoundary("mount large code region at the reader's selection")
        }
        editor.wrapsSourceLines = true
        guard !editor.hasLargeCodeWrapScope(forSourceLine: protectedLine),
              editor.visibleSourceRows().contains(where: { $0.line == protectedLine }),
              editor.hasInstalledWrap(forSourceLine: protectedLine) else {
            throw CaptureError.editBoundary("read the fallback while the background index is pending")
        }
        func waitForLargeScope() async throws {
            let deadline = ContinuousClock.now + .seconds(10)
            while ContinuousClock.now < deadline {
                if editor.hasLargeCodeWrapScope(forSourceLine: protectedLine) { return }
                try await Task.sleep(for: .milliseconds(5))
            }
            throw CaptureError.editBoundary("attach the background code index")
        }
        try await waitForLargeScope()
        guard !editor.hasInstalledWrap(forSourceLine: protectedLine),
              editor.hasInstalledWrap(forSourceLine: ordinaryLine), editor.sourceSelection == selection,
              editor.document.snapshot().matchesText(text) else {
            throw CaptureError.editBoundary("reflow the large region and preserve selection and CRLF")
        }
        let original = editor.document.snapshot()
        guard editor.applyReviewedReplacements([.init(range: 0..<2, text: "ok")], in: original,
                                               selection: selection, preserveViewport: true), present() else {
            throw CaptureError.editBoundary("edit the distant opener")
        }
        try await waitForLargeScope()
        guard editor.hasInstalledWrap(forSourceLine: protectedLine),
              editor.sourceSelection == selection,
              editor.document.snapshot().matchesText("ok" + String(text.dropFirst(2))) else {
            throw CaptureError.editBoundary("use the new lexical context after a distant edit")
        }
        print("AppKit wrapped code across authored lines, isolated code regions, and reflowed a large region from a background index.")
    }

    @MainActor fileprivate static func verifyWrapCache() async throws {
        let authored = "Amber blue green orange violet " + String(repeating: "plain prose ", count: 8)
        let continuation = "Grapes and plums " + String(repeating: "on another authored line ", count: 4)
        let text = String(repeating: authored + "\r\n" + continuation + "\r\n\r\n", count: 6_000)
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        editor.wrapsSourceLines = true
        let source = editor.document.snapshot()
        let paragraphs = (0..<6_000).map { (3 * $0)..<(3 * $0 + 2) }
        let indexed = await Task.detached { EditorProseIndex(source: source, paragraphs: paragraphs) }.value
        guard let indexed, let styles = EditorStyleIndex(source: source, spans: []),
              editor.present(blocks: [], styles: styles, palette: [], codeLines: IndexSet(integer: 4), proseIndex: indexed),
              editor.paragraphIndexEntryCount == paragraphs.count - 1,
              editor.present(blocks: [], styles: styles, palette: [], proseIndex: indexed),
              editor.paragraphIndexEntryCount == paragraphs.count,
              let second = source.line(1) else { throw CaptureError.editBoundary("paragraph fixture") }
        let start = second.lowerBound + 1
        let range = NSRange(location: start, length: 0)
        let frame = editor.firstRect(forCharacterRange: range, actualRange: nil)
        let point = NSPoint(x: frame.minX + 0.25, y: frame.midY)
        guard !frame.isEmpty, editor.characterIndex(for: point) == start else {
            throw CaptureError.editBoundary("initial wrapped hit after CRLF")
        }
        var peak = editor.wrapCacheEntryCount
        let jumps = Array(stride(from: 19, to: 5_900, by: 11))
        for block in jumps {
            guard editor.scroll(toLine: 3 * block), editor.visibleSourceRows().first?.line == 3 * block else {
                throw CaptureError.editBoundary("distant wrapped scroll at paragraph \(block)")
            }
            peak = max(peak, editor.wrapCacheEntryCount)
        }
        let height = editor.frame.height
        let current = editor.visibleSourceRows().first?.line
        guard !editor.firstRect(forCharacterRange: range, actualRange: nil).isEmpty,
              editor.visibleSourceRows().first?.line == current, editor.wrapCacheEntryCount <= peak else {
            throw CaptureError.editBoundary("offscreen geometry query grew or moved the cache")
        }
        guard peak < 100, editor.wrapMeasurementUnits <= 32_768,
              editor.scroll(toLine: 0), editor.frame.height == height,
              editor.firstRect(forCharacterRange: range, actualRange: nil) == frame,
              editor.characterIndex(for: point) == start else {
            throw CaptureError.editBoundary("rehydrated wrap geometry (peak \(peak))")
        }
        print("Revisited wrapped CRLF source after \(jumps.count) jumps through \(source.lineCount) logical lines; peak cache \(peak) entries.")

        let compact = String(repeating: String(repeating: "a\r\n", count: 12) + "\r\n", count: 300)
        editor.synchronize(source: compact, selection: NSRange(location: 0, length: 0))
        let compactRanges = (0..<300).map { (13 * $0)..<(13 * $0 + 12) }
        guard editor.present(source: editor.document.snapshot(), blocks: [], styles: [], proseParagraphs: compactRanges) else {
            throw CaptureError.editBoundary("compressed paragraph fixture")
        }
        let visible = editor.visibleSourceRows().map(\.line)
        let expected = visible.indices.map { ($0 / 2) * 13 + ($0.isMultiple(of: 2) ? 0 : 12) }
        guard visible.count >= 10, visible == expected else {
            throw CaptureError.editBoundary("hydrate viewport through compressed source rows")
        }
        print("Hydrated all \(visible.count) visible rows of the compressed paragraph fixture.")

        // Exercise limits in one authored paragraph. The oversized physical
        // line uses its own fallback and must neither absorb nor skip the suffix.
        let long = String(repeating: "a\r\n", count: 70)
            + String(repeating: "x", count: 9_000) + "\r\n"
            + String(repeating: "a\r\n", count: 70)
        editor.synchronize(source: long, selection: NSRange(location: 0, length: 0))
        let longSource = editor.document.snapshot()
        guard editor.present(source: longSource, blocks: [], styles: [], proseParagraphs: [0..<141]),
              editor.paragraphIndexEntryCount == 4 else {
            throw CaptureError.editBoundary("oversized paragraph fixture")
        }
        for line in [0, 64, 71, 135] {
            guard editor.scroll(toLine: line), let firstLine = longSource.line(line),
                  let nextLine = longSource.line(line + 1) else {
                throw CaptureError.editBoundary("jump to bounded prose group \(line)")
            }
            let firstFrame = editor.firstRect(forCharacterRange: NSRange(location: firstLine.lowerBound, length: 0), actualRange: nil)
            let nextFrame = editor.firstRect(forCharacterRange: NSRange(location: nextLine.lowerBound, length: 0), actualRange: nil)
            guard !firstFrame.isEmpty, !nextFrame.isEmpty, firstFrame.minY == nextFrame.minY,
                  nextFrame.minX > firstFrame.minX else {
                throw CaptureError.editBoundary("lost cross-line layout at bounded prose group \(line)")
            }
        }
        guard editor.wrapCacheEntryCount < 100, longSource.string(in: 0..<longSource.length) == long else {
            throw CaptureError.editBoundary("bounded prose groups changed source or grew the visible cache")
        }
        guard let longStyles = EditorStyleIndex(source: longSource, spans: []),
              let longIndex = EditorProseIndex(source: longSource, paragraphs: [0..<141]),
              let first = longSource.line(135), let second = longSource.line(136) else {
            throw CaptureError.editBoundary("split paragraph occupancy fixture")
        }
        func sharesRow() -> Bool {
            let a = editor.firstRect(forCharacterRange: NSRange(location: first.lowerBound, length: 0), actualRange: nil)
            let b = editor.firstRect(forCharacterRange: NSRange(location: second.lowerBound, length: 0), actualRange: nil)
            return !a.isEmpty && !b.isEmpty && a.minY == b.minY
        }
        let rich = EditorBlock(lines: 70..<71, height: 36, draw: { _ in })
        guard sharesRow(),
              editor.present(blocks: [rich], styles: longStyles, palette: [], proseIndex: longIndex),
              editor.paragraphIndexEntryCount == 0, editor.scroll(toLine: 135), !sharesRow(),
              editor.present(blocks: [], styles: longStyles, palette: [], proseIndex: longIndex),
              editor.scroll(toLine: 135), sharesRow() else {
            throw CaptureError.editBoundary("occupied paragraph retained a distant group")
        }
        print("Indexed a 141-line paragraph in four ranges and preserved cross-line layout around a 9,000-character source line.")

        let tall = String(repeating: "alpha beta gamma delta ", count: 340) + "tail\r\nfollowing\r\n"
        let tail = (tall as NSString).range(of: "tail")
        let caret = NSRange(location: tail.location, length: 0)
        editor.synchronize(source: tall, selection: NSRange(location: 0, length: 0))
        guard editor.setSelection(caret), let measured = editor.cachedWrapMeasurement(forSourceLine: 0) else {
            throw CaptureError.editBoundary("warm wrapped row geometry")
        }
        for width in [420, 300, 520] as [CGFloat] {
            window.setContentSize(NSSize(width: width, height: 270))
            surface.scroll.layoutSubtreeIfNeeded()
            guard editor.setSelection(caret), surface.scroll.contentView.bounds.minY > 1_000 else {
                throw CaptureError.editBoundary("scroll into a tall wrapped row")
            }
            let rect = editor.firstRect(forCharacterRange: caret, actualRange: nil)
            let point = NSPoint(x: rect.minX + 0.25, y: rect.midY)
            let visible = editor.accessibilityVisibleCharacterRange()
            guard !rect.isEmpty, NSLocationInRange(tail.location, visible),
                  editor.characterIndex(for: point) == tail.location,
                  editor.cachedWrapMeasurement(forSourceLine: 0) === measured,
                  editor.document.snapshot().matchesText(tall) else {
                throw CaptureError.editBoundary("source coordinates inside a resized wrap row")
            }
        }
        let changed = tall.replacingOccurrences(of: "alpha", with: "zebra")
        let oldProse = EditorProseIndex(source: editor.document.snapshot(), paragraphs: [0..<2])
        editor.synchronize(source: changed, selection: caret)
        let latest = editor.document.snapshot()
        guard let revised = editor.cachedWrapMeasurement(forSourceLine: 0), revised !== measured,
              let oldProse, let latestStyles = EditorStyleIndex(source: latest, spans: []),
              !editor.present(blocks: [], styles: latestStyles, palette: [], proseIndex: oldProse),
              latest.matchesText(changed) else {
            throw CaptureError.editBoundary("a source replacement reused obsolete wrapping data")
        }
        print("Reused glyph measurements across three resizes of a \(NSMaxRange(tail))-character line and verified the source geometry.")

        for code in [false, true] {
            let piece = code ? "render(entry.withTitle(\"café\"), next); " : "A narrow window can balance café and wind. "
            let repeats = code ? 8_192 : 2_048
            let leading = code ? "    " : ""
            let header = code ? "// Header\r\n" : ""
            let body = leading + String(repeating: piece, count: repeats)
            let text = header + body + "end\r\nfollowing\r\n"
            let pieceLength = piece.utf16.count
            let caret = NSRange(location: header.utf16.count + body.utf16.count - pieceLength, length: 0)
            editor.synchronize(source: text, selection: NSRange(location: 0, length: 0))
            let current = editor.document.snapshot()
            let styled = (0..<repeats).map { index in
                let start = header.utf16.count + leading.utf16.count + index * pieceLength
                return EditorStyleIndex.Span(range: start..<(start + 6), paletteIndex: index.isMultiple(of: 2) ? 1 : 0)
            }
            let emphasis = NSFont.monospacedSystemFont(ofSize: 23, weight: .semibold)
            let palette: [[NSAttributedString.Key: Any]] = [
                [.foregroundColor: NSColor.systemBlue], [.font: emphasis],
            ]
            guard let styles = EditorStyleIndex(source: current, spans: styled),
                  editor.present(blocks: [], styles: styles, palette: palette, codeLines: code ? IndexSet(integer: 1) : IndexSet()),
                  editor.setSelection(caret), !editor.firstRect(forCharacterRange: caret, actualRange: nil).isEmpty else {
                throw CaptureError.editBoundary("readable oversized line before wrap preparation")
            }
            let color = editor.accessibilityAttributedString(for: NSRange(location: caret.location, length: 1))?
                .attribute(.foregroundColor, at: 0, effectiveRange: nil) as? NSColor
            let font = editor.accessibilityAttributedString(for: NSRange(location: caret.location - pieceLength, length: 1))?
                .attribute(.font, at: 0, effectiveRange: nil) as? NSFont
            guard color == .systemBlue, font == emphasis else { throw CaptureError.editBoundary("long wrap retains the native styles") }
            var previousGeometry: AnyObject?
            for width in [520, 340] as [CGFloat] {
                window.setContentSize(NSSize(width: width, height: 270))
                surface.scroll.layoutSubtreeIfNeeded()
                let deadline = ContinuousClock.now + .seconds(4)
                func geometry() -> (rect: NSRect, viewport: NSRect) {
                    (editor.firstRect(forCharacterRange: caret, actualRange: nil),
                     window.convertToScreen(editor.convert(editor.visibleRect, to: nil)))
                }
                var placement = geometry()
                while (surface.scroll.contentView.bounds.minY < 1_000 || !placement.viewport.intersects(placement.rect)),
                      ContinuousClock.now < deadline {
                    try await Task.sleep(for: .milliseconds(10))
                    placement = geometry()
                }
                if !code {
                    guard let geometry = editor.cachedLongWrapGeometry(forSourceLine: 0),
                          previousGeometry == nil || previousGeometry === geometry else {
                        throw CaptureError.editBoundary("resizing reshaped the visible long prose line")
                    }
                    previousGeometry = geometry
                }
                let (rect, viewport) = placement
                let hit = editor.characterIndex(for: NSPoint(x: rect.minX + 0.25, y: rect.midY))
                guard surface.scroll.contentView.bounds.minY > 1_000, viewport.intersects(rect),
                      editor.sourceSelection == caret,
                      hit == caret.location,
                      current.matches(editor.document.snapshot()), current.matchesText(text) else {
                    throw CaptureError.editBoundary("oversized \(code ? "code" : "prose") wrap at width \(width), caret \(caret.location) at \(rect), hit \(hit), viewport \(viewport)")
                }
            }
            guard window.makeFirstResponder(editor), let history = editor.undoManager else { throw CaptureError.focus }
            history.groupsByEvent = false
            history.beginUndoGrouping()
            try sendKey(7, "x", [], to: window)
            history.endUndoGrouping()
            let edited = (text as NSString).replacingCharacters(in: caret, with: "x")
            guard editor.document.snapshot().matchesText(edited), editor.sourceSelection.location == caret.location + 1,
                  editor.cachedLongWrapGeometry(forSourceLine: 0) == nil,
                  !editor.firstRect(forCharacterRange: editor.sourceSelection, actualRange: nil).isEmpty,
                  history.canUndo else { throw CaptureError.editBoundary("editing while long wrap geometry refreshes") }
            history.undo()
            guard editor.document.snapshot().matchesText(text), editor.sourceSelection == caret else {
                throw CaptureError.editBoundary("long wrap edit undo")
            }
            print("Verified styled background \(code ? "code" : "prose") wrapping for \(body.utf16.count) source units, including resize, typing and undo.")
        }
        try await verifyLongInlineWrap()
        try await verifyLongUnbrokenProse()
    }

    @MainActor private static func verifyLongUnbrokenProse() async throws {
        let grapheme = "e\u{301}"
        let clusterCount = 250_000
        let text = String(repeating: grapheme, count: clusterCount) + " after\r\n"
        let (window, surface) = try mount(text: text, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        editor.wrapsSourceLines = true
        let caret = NSRange(location: 450_000, length: 0)
        guard editor.setSelection(caret), !editor.firstRect(forCharacterRange: caret, actualRange: nil).isEmpty else {
            throw CaptureError.editBoundary("read a long unbroken word while layout is pending")
        }
        let deadline = ContinuousClock.now + .seconds(4)
        while editor.visibleRect.minY < 1_000, ContinuousClock.now < deadline {
            try await Task.sleep(for: .milliseconds(10))
        }
        let rect = editor.firstRect(forCharacterRange: caret, actualRange: nil)
        let viewport = window.convertToScreen(editor.convert(editor.visibleRect, to: nil))
        let point = NSPoint(x: rect.minX + 0.25, y: rect.midY)
        guard editor.visibleRect.minY > 1_000, viewport.intersects(rect), editor.characterIndex(for: point) == caret.location,
              editor.accessibilityRange(for: caret.location) == NSRange(location: caret.location, length: grapheme.utf16.count),
              editor.sourceSelection == caret, editor.document.snapshot().matchesText(text) else {
            throw CaptureError.editBoundary("deep caret and complete grapheme in an emergency-wrapped word")
        }
        for offset in [32_766, 32_768, 65_534, 65_536, 131_072] {
            guard !editor.firstRect(forCharacterRange: NSRange(location: offset, length: 0), actualRange: nil).isEmpty,
                  editor.accessibilityRange(for: offset) == NSRange(location: offset, length: 2) else {
                throw CaptureError.editBoundary("source geometry near a long-prose window boundary at \(offset)")
            }
        }
        print("Wrapped a \(clusterCount)-grapheme word and verified the deep caret and complete combining sequence.")
    }

    @MainActor private static func verifyLongInlineWrap() async throws {
        let prefix = String(repeating: "Amber green violet and blue. ", count: 9_600)
        let literal = "$x+y$"
        let source = prefix + literal + " following text continues here.\r\nA separate line.\r\n"
        let offset = prefix.utf16.count
        let following = NSRange(location: offset + literal.utf16.count + 1, length: 0)
        let (window, surface) = try mount(text: source, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        let snapshot = editor.document.snapshot()
        let equation = NSView()
        var measurements: [@MainActor (CGSize) -> Void] = []
        let attachment = EditorInlineView(line: 0, range: offset..<(offset + literal.utf16.count), id: "long-equation") { report in
            measurements.append(report)
            return equation
        }
        func wait(_ stage: String, until ready: () -> Bool) async throws {
            let deadline = ContinuousClock.now + .seconds(4)
            while !ready(), ContinuousClock.now < deadline { try await Task.sleep(for: .milliseconds(10)) }
            guard ready() else { throw CaptureError.editBoundary(stage) }
        }
        func geometry(_ selection: NSRange) -> NSRect {
            let rect = editor.firstRect(forCharacterRange: selection, actualRange: nil)
            return rect.isEmpty ? .zero : editor.convert(window.convertFromScreen(rect), from: nil)
        }
        editor.wrapsSourceLines = true
        guard editor.present(source: snapshot, blocks: [], styles: [], inlineViews: [attachment]),
              editor.setSelection(following), !geometry(following).isEmpty else {
            throw CaptureError.editBoundary("long inline equation before background layout")
        }
        try await wait("mount an equation on a wrapped long line") {
            editor.visibleRect.minY > 1_000 && equation.superview === editor && equation.alphaValue == 0
        }
        guard let retired = measurements.last else { throw CaptureError.editBoundary("long equation measurement callback") }
        retired(CGSize(width: 480, height: 12))
        try await wait("resize the long equation and wrap following text") {
            let rect = geometry(following)
            return equation.alphaValue == 1 && equation.frame.width == 480
                && equation.frame.maxX <= editor.visibleRect.maxX && editor.visibleRect.contains(rect)
                && (rect.minY > equation.frame.minY || rect.minX >= equation.frame.maxX - 1)
        }
        let selectedLiteral = NSRange(location: offset + 2, length: 1)
        guard editor.setSelection(selectedLiteral) else { throw CaptureError.editBoundary("reveal the long equation source") }
        try await wait("show the literal equation inside the long line") {
            equation.superview == nil && editor.visibleRect.contains(geometry(selectedLiteral))
        }
        retired(CGSize(width: 210, height: 12))
        guard editor.setSelection(following) else { throw CaptureError.editBoundary("return to the rendered long equation") }
        try await wait("remount at the current width after a delayed native measurement") {
            measurements.count > 1 && equation.superview === editor && equation.frame.width == 480
                && editor.visibleRect.contains(geometry(following))
        }
        guard snapshot.matches(editor.document.snapshot()), snapshot.matchesText(source), editor.sourceSelection == following,
              editor.undoManager?.canUndo == false else { throw CaptureError.editBoundary("long equation layout preserves source and history") }
        print("Wrapped an inline equation in a \(source.utf16.count)-unit document and verified delayed sizing, literal reveal and remount.")
    }

    @MainActor fileprivate static func verifyWrappedComposition(in folder: URL) async throws {
        let prose = String(repeating: "one two three four five ", count: 6)
        let inline = "start $x+y$ end"
        let source = prose + "\n" + inline + "\n| A |\n|---|\nfollowing row\n"
        let (window, surface) = try mount(text: source, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        editor.wrapsSourceLines = true
        let base = editor.document.snapshot()
        guard let inlineLine = base.line(1) else { throw CaptureError.editBoundary("inline fixture range") }
        let equationStart = inlineLine.lowerBound + 6
        let equation = NSView(), table = NSView()
        equation.wantsLayer = true
        equation.layer?.backgroundColor = NSColor.systemBlue.cgColor
        table.wantsLayer = true
        table.layer?.backgroundColor = NSColor.systemTeal.cgColor
        let block = EditorBlock(lines: 2..<4, height: 28, viewID: "composition-table") { table }
        var reportEquationSize: (@MainActor (CGSize) -> Void)?
        let widget = EditorInlineView(line: 1, range: equationStart..<(equationStart + 5), id: "composition-equation") { report in
            reportEquationSize = report
            report(NSSize(width: 35, height: 12))
            return equation
        }
        let styles = [EditorSpan(range: inlineLine, attributes: [.foregroundColor: NSColor.systemPurple])]
        guard editor.present(source: base, blocks: [block], styles: styles, inlineViews: [widget]) else {
            throw CaptureError.editBoundary("install rich composition fixture")
        }
        for _ in 0..<40 where equation.frame.width != 35 || equation.alphaValue != 1 {
            try await Task.sleep(for: .milliseconds(10))
        }
        guard table.superview === editor, equation.superview === editor, equation.frame.width == 35 else {
            throw CaptureError.editBoundary("mounted composition fixtures")
        }
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: false)
        let tableFrame = table.frame, equationFrame = equation.frame
        let defaultRange = NSRange(location: NSNotFound, length: 0)
        let insertion = prose.utf16.count - 5
        editor.setCaret(insertion)
        let initial = editor.firstRect(forCharacterRange: NSRange(location: insertion, length: 0), actualRange: nil)
        let mark = "候補 " + String(repeating: "compose ", count: 12) + "候補"
        editor.setMarkedText(mark, selectedRange: NSRange(location: mark.utf16.count, length: 0), replacementRange: defaultRange)
        var actual = NSRange()
        let first = editor.firstRect(forCharacterRange: editor.markedRange(), actualRange: &actual)
        let caret = editor.firstRect(forCharacterRange: editor.selectedRange(), actualRange: nil)
        let hit = editor.characterIndex(for: NSPoint(x: first.minX + 0.25, y: first.midY))
        let firstInEditor = editor.convert(window.convertFromScreen(first), from: nil)
        guard !first.isEmpty, !caret.isEmpty, firstInEditor.minY > 0,
              first.midY >= caret.midY, caret.midY < initial.midY,
              actual.location == insertion, 0 < actual.length, actual.length < mark.utf16.count,
              hit == insertion, table.superview === editor, table.frame.minY > tableFrame.minY,
              equation.superview === editor, equation.frame.minY > equationFrame.minY,
              surface.readState().0 == source else {
            throw CaptureError.editBoundary("wrapped mark geometry, pointer and following rich rows")
        }
        _ = try record("wrapped-mark", surface: surface, in: folder)
        editor.cancelOperation(nil)
        guard table.frame == tableFrame, equation.frame == equationFrame, surface.readState().0 == source else {
            throw CaptureError.editBoundary("restore the rich geometry after canceling a wrapped mark")
        }

        editor.setCaret(equationStart)
        editor.setMarkedText("仮", selectedRange: NSRange(location: 1, length: 0), replacementRange: defaultRange)
        let beforeEquation = editor.firstRect(forCharacterRange: editor.markedRange(), actualRange: nil)
        let markInEditor = editor.convert(window.convertFromScreen(beforeEquation), from: nil)
        guard equation.superview === editor, equation.frame.minX > equationFrame.minX,
              equation.frame.size == equationFrame.size, table.frame == tableFrame,
              !beforeEquation.isEmpty, markInEditor.maxX <= equation.frame.minX + 1,
              surface.readState().0 == source else {
            throw CaptureError.editBoundary("inline widget survives a marked insertion before it")
        }
        _ = try record("inline-mark", surface: surface, in: folder)
        editor.cancelOperation(nil)
        guard equation.superview === editor, equation.frame == equationFrame, surface.readState().0 == source else {
            throw CaptureError.editBoundary("restore inline geometry without unmounting the equation")
        }

        let multilineStart = prose.utf16.count - 5
        let endingBeforeMath = inlineLine.lowerBound + 2
        let markAcrossLines = "候補\n組版\n返"
        let replaced = NSRange(location: multilineStart, length: endingBeforeMath - multilineStart)
        guard editor.setSelection(replaced) else { throw CaptureError.editBoundary("select across authored lines") }
        editor.setMarkedText(markAcrossLines, selectedRange: NSRange(location: markAcrossLines.utf16.count, length: 0),
                             replacementRange: defaultRange)
        let markStart = editor.firstRect(forCharacterRange: editor.markedRange(), actualRange: &actual)
        let middle = multilineStart + "候補\n".utf16.count
        let middleRect = editor.firstRect(forCharacterRange: NSRange(location: middle, length: 1), actualRange: nil)
        let markEnd = editor.firstRect(forCharacterRange: editor.selectedRange(), actualRange: nil)
        let middleHit = editor.characterIndex(for: NSPoint(x: middleRect.minX + 0.25, y: middleRect.midY))
        guard editor.isComposingText, !markStart.isEmpty, !middleRect.isEmpty, !markEnd.isEmpty,
              actual == NSRange(location: multilineStart, length: 2), middleHit == middle,
              markStart.minY > middleRect.minY, middleRect.minY > markEnd.minY,
              table.superview === editor, table.frame.minY > tableFrame.minY,
              equation.superview === editor, equation.frame.minY > equationFrame.minY,
              surface.readState().0 == source else {
            throw CaptureError.editBoundary("replace authored lines while retaining following rich content")
        }
        _ = try record("multiline-mark", surface: surface, in: folder)
        editor.cancelOperation(nil)
        guard table.frame == tableFrame, equation.frame == equationFrame, surface.readState().0 == source else {
            throw CaptureError.editBoundary("restore rich frames after canceling a multiline mark")
        }

        editor.wrapsSourceLines = false
        guard let tableSource = base.line(2), let following = base.line(4),
              editor.setSelection(NSRange(location: tableSource.lowerBound + 2, length: following.lowerBound - tableSource.lowerBound - 2)) else {
            throw CaptureError.editBoundary("select across part of a projected table")
        }
        let tableWithoutWrap = table.frame
        editor.setMarkedText("表\n行", selectedRange: NSRange(location: 3, length: 0), replacementRange: defaultRange)
        let tableMark = editor.firstRect(forCharacterRange: editor.markedRange(), actualRange: nil)
        guard table.superview == nil, equation.superview === editor, !tableMark.isEmpty,
              surface.readState().0 == source else {
            throw CaptureError.editBoundary("expose draft text over an intersected table")
        }
        _ = try record("mark-over-table", surface: surface, in: folder)
        editor.cancelOperation(nil)
        guard table.superview === editor, table.frame == tableWithoutWrap, surface.readState().0 == source else {
            throw CaptureError.editBoundary("return the projected table after canceling the mark")
        }
        print("Verified wrapped and multiline marked text, candidate hit testing and retained rich views.")

        editor.setCaret(0)
        editor.wrapsSourceLines = true
        guard editor.present(source: base, blocks: [block], styles: styles, inlineViews: [widget], proseParagraphs: [0..<2]),
              let measured = editor.cachedWrapMeasurement(forParagraphStartingAt: 0) else {
            throw CaptureError.editBoundary("prepare a wrapped equation measurement")
        }
        for width in [460, 530] as [CGFloat] {
            window.setContentSize(NSSize(width: width, height: 270))
            surface.scroll.layoutSubtreeIfNeeded()
            guard editor.cachedWrapMeasurement(forParagraphStartingAt: 0) === measured,
                  equation.superview === editor, equation.frame.width == 35 else {
                throw CaptureError.editBoundary("reuse the inline equation measurement on resize")
            }
        }
        guard let reportEquationSize else { throw CaptureError.editBoundary("capture native equation sizing callback") }
        reportEquationSize(NSSize(width: 90, height: 12))
        for _ in 0..<40 where equation.frame.width != 90 {
            try await Task.sleep(for: .milliseconds(10))
        }
        guard let resized = editor.cachedWrapMeasurement(forParagraphStartingAt: 0), resized !== measured,
              equation.superview === editor, equation.frame.width == 90 else {
            throw CaptureError.editBoundary("remeasure after a native equation width change")
        }
        editor.setCaret(equationStart + 1)
        guard let revealed = editor.cachedWrapMeasurement(forParagraphStartingAt: 0), revealed !== resized,
              equation.superview == nil, base.matches(editor.document.snapshot()) else {
            throw CaptureError.editBoundary("remeasure when the caret reveals literal equation source")
        }
        print("Reused equation measurements during resize and reshaped the paragraph after a native size change and source reveal.")
        try await verifyFoldedProseComposition(in: folder)
    }

    @MainActor private static func verifyFoldedProseComposition(in folder: URL) async throws {
        let source = "First row\r\nSecond row\nThird $x$ here\r\n\r\nFollowing."
        let (window, surface) = try mount(text: source, rust: true)
        defer { window.orderOut(nil) }
        guard let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        editor.wrapsSourceLines = true
        let base = editor.document.snapshot()
        guard let second = base.line(1), let third = base.line(2) else {
            throw CaptureError.editBoundary("folded composition fixture ranges")
        }
        let equation = NSView()
        equation.wantsLayer = true
        equation.layer?.backgroundColor = NSColor.systemBlue.cgColor
        let start = third.lowerBound + "Third ".utf16.count
        let widget = EditorInlineView(line: 2, range: start..<(start + 3), id: "folded-equation") { report in
            report(NSSize(width: 35, height: 12))
            return equation
        }
        guard editor.present(source: base, blocks: [], styles: [], inlineViews: [widget], proseParagraphs: [0..<3]) else {
            throw CaptureError.editBoundary("mount folded paragraph with equation")
        }
        for _ in 0..<40 where equation.alphaValue != 1 || equation.frame.width != 35 {
            try await Task.sleep(for: .milliseconds(10))
        }
        let original = equation.frame
        let insertion = second.lowerBound + "Second ".utf16.count
        let choice = "候補"
        let defaultRange = NSRange(location: NSNotFound, length: 0)
        editor.setCaret(insertion)
        editor.setMarkedText(choice, selectedRange: NSRange(location: choice.utf16.count, length: 0), replacementRange: defaultRange)
        let first = editor.firstRect(forCharacterRange: NSRange(location: 0, length: 0), actualRange: nil)
        let mark = editor.firstRect(forCharacterRange: editor.markedRange(), actualRange: nil)
        let hit = editor.characterIndex(for: NSPoint(x: mark.minX + 0.25, y: mark.midY))
        guard !first.isEmpty, !mark.isEmpty, first.minY == mark.minY, mark.minX > first.minX,
              hit == insertion, base.matches(editor.document.snapshot()),
              editor.accessibilityVisibleCharacterRange().length == base.length + choice.utf16.count,
              equation.superview === editor, equation.frame.minX > original.minX, equation.frame.minY == original.minY else {
            throw CaptureError.editBoundary("folded composition geometry, accessibility and following equation")
        }
        _ = try record("folded-prose-mark", surface: surface, in: folder)

        let long = String(repeating: "候補 ", count: 45)
        editor.setMarkedText(long, selectedRange: NSRange(location: long.utf16.count, length: 0), replacementRange: defaultRange)
        let caret = editor.firstRect(forCharacterRange: editor.selectedRange(), actualRange: nil)
        guard !caret.isEmpty, caret.minY < first.minY,
              equation.superview === editor, equation.frame.minY > original.minY,
              base.matches(editor.document.snapshot()) else {
            throw CaptureError.editBoundary("folded candidate spanning visual rows")
        }
        editor.cancelOperation(nil)
        guard equation.superview === editor, equation.frame == original, base.matches(editor.document.snapshot()) else {
            throw CaptureError.editBoundary("restore the folded equation after canceling a mark")
        }
        print("Kept folded prose, candidate geometry and the mounted equation across marked-text updates.")
    }
}
#endif
#if HICKORY_RUST_HOST
extension AppKitReference {
    @MainActor fileprivate static func verifyAccessibility() throws {
        let source = "a 🐝\r\ne\u{301} test\nlast\n"
        let (nativeWindow, reference) = try mount(text: source, rust: false)
        defer { nativeWindow.orderOut(nil) }
        let (window, surface) = try mount(text: source, rust: true)
        defer { window.orderOut(nil) }
        guard let native = reference.editor as? NSTextView, let editor = surface.editor as? RustEditorView else { throw CaptureError.focus }
        _ = try render(reference)
        _ = try render(surface)
        let emoji = NSRange(location: 2, length: 2)
        native.setSelectedRange(emoji)
        editor.setAccessibilitySelectedTextRange(emoji)
        guard editor.isAccessibilityElement(), editor.accessibilityRole() == native.accessibilityRole(),
              editor.accessibilityValue() as? String == native.accessibilityValue() as? String,
              editor.accessibilityNumberOfCharacters() == native.accessibilityNumberOfCharacters(),
              editor.accessibilitySelectedTextRange() == native.accessibilitySelectedTextRange(),
              editor.accessibilityInsertionPointLineNumber() == native.accessibilityInsertionPointLineNumber(),
              editor.accessibilitySelectedText() == native.accessibilitySelectedText(),
              editor.accessibilityVisibleCharacterRange() == NSRange(location: 0, length: source.utf16.count) else {
            throw CaptureError.editBoundary("text area, value and selection accessible to AppKit")
        }
        for offset in [0, 2, 3, 4, 5, 6, 7, 8, source.utf16.count] {
            guard editor.accessibilityLine(for: offset) == native.accessibilityLine(for: offset),
                  editor.accessibilityRange(for: offset) == native.accessibilityRange(for: offset) else {
                throw CaptureError.editBoundary("line and glyph range at \(offset) (Rust \(editor.accessibilityRange(for: offset)), native \(native.accessibilityRange(for: offset)))")
            }
        }
        for line in 0...4 where editor.accessibilityRange(forLine: line) != native.accessibilityRange(forLine: line) {
            throw CaptureError.editBoundary("range for authored line \(line)")
        }
        for range in [emoji, NSRange(location: 4, length: 2), NSRange(location: 1, length: 9)] {
            let screen = editor.accessibilityFrame(for: range)
            let rect = editor.convert(window.convertFromScreen(screen), from: nil)
            let stockFrame = native.accessibilityFrame(for: range)
            let stock = native.convert(nativeWindow.convertFromScreen(stockFrame), from: nil)
            guard abs(rect.minX - stock.minX) < 0.5, abs(rect.minY - stock.minY) < 0.5,
                  abs(rect.width - stock.width) < 0.5, abs(rect.height - stock.height) < 0.5,
                  editor.accessibilityString(for: range) == native.accessibilityString(for: range),
                  editor.accessibilityAttributedString(for: range)?.string == native.accessibilityString(for: range) else {
                throw CaptureError.editBoundary("accessible frame for \(range) (Rust \(rect), native \(stock))")
            }
        }
        let screen = editor.accessibilityFrame(for: emoji)
        guard editor.accessibilityRange(for: NSPoint(x: screen.midX, y: screen.midY)) == emoji else {
            throw CaptureError.editBoundary("accessible point on an emoji glyph")
        }
        editor.setAccessibilityFocused(false)
        guard window.firstResponder !== editor else { throw CaptureError.focus }
        editor.setAccessibilityFocused(true)
        guard window.firstResponder === editor else { throw CaptureError.focus }

        let valueSetter = #selector(NSView.setAccessibilityValue(_:))
        let textSetter = #selector(NSView.setAccessibilitySelectedText(_:))
        let selectionSetter = #selector(NSView.setAccessibilitySelectedTextRange(_:))
        editor.isEditable = false
        editor.setAccessibilitySelectedTextRange(NSRange(location: 6, length: 2))
        editor.setAccessibilitySelectedText("refused")
        editor.setAccessibilityValue("refused")
        guard !editor.isAccessibilitySelectorAllowed(valueSetter), !editor.isAccessibilitySelectorAllowed(textSetter),
              editor.isAccessibilitySelectorAllowed(selectionSetter), editor.accessibilitySelectedText() == "e\u{301}",
              surface.readState().0 == source else {
            throw CaptureError.editBoundary("read-only accessible selection and write refusal")
        }
        editor.isEditable = true
        editor.setAccessibilitySelectedTextRange(emoji)
        editor.setAccessibilitySelectedTextRange(NSRange(location: 3, length: 0))
        guard editor.accessibilitySelectedTextRange() == emoji else { throw CaptureError.editBoundary("refuse a split-surrogate accessibility selection") }
        let history = UndoManager()
        history.groupsByEvent = false
        editor.documentUndoManager = history
        history.beginUndoGrouping()
        editor.setAccessibilitySelectedText("X")
        history.endUndoGrouping()
        guard editor.isAccessibilitySelectorAllowed(valueSetter), editor.isAccessibilitySelectorAllowed(textSetter),
              surface.readState().0 == "a X\r\ne\u{301} test\nlast\n", history.canUndo else {
            throw CaptureError.editBoundary("editable accessibility replacement uses source and undo")
        }
        history.undo()
        guard surface.readState().0.utf8.elementsEqual(source.utf8), editor.accessibilitySelectedTextRange() == emoji else {
            throw CaptureError.editBoundary("undo accessible edit restores bytes and selection")
        }
        editor.setMarkedText("仮", selectedRange: .init(location: 1, length: 0), replacementRange: .init(location: NSNotFound, length: 0))
        editor.setAccessibilityValue("refused during composition")
        guard editor.accessibilityValue() as? String == "a 仮\r\ne\u{301} test\nlast\n", surface.readState().0 == source,
              !editor.isAccessibilitySelectorAllowed(valueSetter) else {
            throw CaptureError.editBoundary("accessible draft stays local during composition")
        }
        editor.cancelOperation(nil)

        let prefix = String(repeating: "ab", count: 450_000)
        let long = prefix + " 🐝\r\n"
        editor.synchronize(source: long, selection: NSRange(location: 0, length: 0))
        let far = NSRange(location: prefix.utf16.count + 1, length: 2)
        editor.setAccessibilitySelectedTextRange(far)
        let visible = editor.accessibilityVisibleCharacterRange()
        guard editor.accessibilityNumberOfCharacters() == long.utf16.count,
              editor.accessibilityRange(forLine: 0).length == long.utf16.count,
              editor.accessibilitySelectedText() == "🐝", editor.accessibilityString(for: far) == "🐝",
              visible.location > 899_000, visible.length < 512, !editor.accessibilityFrame(for: far).isEmpty else {
            throw CaptureError.editBoundary("bounded visible accessibility range after horizontal navigation")
        }
        editor.wrapsSourceLines = true
        let paragraph = String(repeating: "alpha beta gamma ", count: 25) + "tail\n"
        editor.synchronize(source: paragraph, selection: NSRange(location: 0, length: 0))
        let tail = NSRange(location: paragraph.utf16.count - 5, length: 4)
        editor.setAccessibilitySelectedTextRanges([NSValue(range: tail)])
        editor.setAccessibilitySelectedTextRanges([NSNumber(value: 1)])
        let first = editor.accessibilityFrame(for: NSRange(location: 0, length: 5))
        let continuation = editor.accessibilityFrame(for: tail)
        guard editor.accessibilitySelectedTextRange() == tail, !first.isEmpty, !continuation.isEmpty,
              continuation.minY < first.minY, editor.accessibilityLine(for: tail.location) == 0,
              editor.accessibilitySelectedText() == "tail" else {
            throw CaptureError.editBoundary("soft-wrap accessibility bounds and authored-line navigation")
        }
        print("Matched AppKit text-area selectors, verified guarded accessibility edits and queried the visible tail of a 900005-unit row.")
    }
}
#endif
#if HICKORY_EDITOR_COLLABORATION
extension AppKitReference {
    @MainActor private static func mountRoom(_ surface: RustEditorSurface) -> NSWindow {
        let window = NSWindow(contentRect: NSRect(x: 80, y: 80, width: 560, height: 220),
                              styleMask: [.titled], backing: .buffered, defer: false)
        let host = NSHostingView(rootView: RustEditor(surface: surface))
        host.sizingOptions = []
        window.contentView = host
        window.orderFront(nil)
        host.layoutSubtreeIfNeeded()
        return window
    }

    @MainActor fileprivate static func verifyRoom(_ endpoint: URL, in directory: URL, interrupting proxy: URL?) async throws {
        _ = NSApplication.shared
        NSApp.setActivationPolicy(.accessory)
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: false)
        let font = NSFont.monospacedSystemFont(ofSize: 14, weight: .regular)
        let seed = "one 😀\r\nsecond line\r\n"
        let stale = seed.replacingOccurrences(of: "\r\n", with: "\n")
        let replicaA = RustEditorReplica(), replicaB = RustEditorReplica()
        guard let surfaceA = RustEditorSurface(replica: replicaA, savedPreview: seed, font: font),
              let staleSurface = RustEditorSurface(replica: RustEditorReplica(), savedPreview: stale, font: font) else {
            throw CaptureError.editBoundary("open mounted saved previews")
        }
        let surfaceB = RustEditorSurface(replica: replicaB, font: font)
        let windowA = mountRoom(surfaceA), windowB = mountRoom(surfaceB), staleWindow = mountRoom(staleSurface)
        defer { windowA.orderOut(nil); windowB.orderOut(nil); staleWindow.orderOut(nil) }
        let selection = NSRange(location: 1, length: 3)
        guard surfaceA.editor.setSelection(selection, reveal: false),
              let roomA = RustEditorRoom(surface: surfaceA, endpoint: endpoint),
              let roomB = RustEditorRoom(surface: surfaceB, endpoint: proxy ?? endpoint),
              let staleRoom = RustEditorRoom(surface: staleSurface, endpoint: endpoint) else {
            throw CaptureError.editBoundary("open live room")
        }
        let a = surfaceA.editor, b = surfaceB.editor
        var observedOffline = false
        roomB.didChangeState = { if $0 == .offline { observedOffline = true } }
        func source(_ editor: RustEditorView) -> String {
            let snapshot = editor.document.snapshot()
            return snapshot.string(in: 0..<snapshot.length) ?? ""
        }
        func waitFor(_ stage: String, _ predicate: () -> Bool) async throws {
            let deadline = ContinuousClock.now.advanced(by: .seconds(proxy == nil ? 8 : 25))
            while !predicate() {
                guard ContinuousClock.now < deadline, roomA.state != .failed, roomB.state != .failed else {
                    throw CaptureError.editBoundary("room \(stage); A \(roomA.state), B \(roomB.state)")
                }
                try await Task.sleep(for: .milliseconds(25))
            }
        }
        a.insertText("refused")
        b.insertText("refused")
        guard source(a) == seed, source(b).isEmpty else { throw CaptureError.editBoundary("initial room authority") }
        try await waitFor("seed") { roomA.state == .synced && roomB.state == .synced && source(a) == seed && source(b) == seed }
        if proxy != nil, !observedOffline { throw CaptureError.editBoundary("initial stall was not detected") }
        try await waitFor("stale preview refusal") { staleRoom.state == .failed }
        staleSurface.editor.insertText("refused")
        guard source(staleSurface.editor) == stale, a.sourceSelection == selection,
              b.sourceSelection.location == 0 else { throw CaptureError.editBoundary("preview bytes and selection") }
        guard surfaceA.scroll.window === windowA, surfaceA.scroll.documentView === a else { throw CaptureError.editBoundary("preview replaced its mounted surface") }
        await staleRoom.close()
        b.setCaret(seed.utf16.count - 2)
        try await waitFor("peer caret") { a.peerCaretOffset(clientID: replicaB.clientID) == seed.utf16.count - 2 }
        if proxy == nil {
            roomB.suspend()
        } else {
            try Data().write(to: directory.appendingPathComponent("stall-synced"))
            try await waitFor("stalled socket detection") { roomB.state == .offline }
        }
        a.setCaret(0)
        a.insertText("!")
        b.insertText("?")
        guard source(a) == "!one 😀\r\nsecond line\r\n", source(b) == "one 😀\r\nsecond line?\r\n" else {
            throw CaptureError.editBoundary("independent edits while disconnected")
        }
        if proxy == nil {
            roomB.resume()
        } else {
            try Data().write(to: directory.appendingPathComponent("resume-transport"))
        }
        let merged = "!one 😀\r\nsecond line?\r\n"
        try await waitFor("catch-up") { roomB.state == .synced && source(a) == merged && source(b) == merged }
        guard surfaceB.scroll.window === windowB, surfaceB.scroll.documentView === b else {
            throw CaptureError.editBoundary("recovery replaced the mounted surface")
        }
        try await waitFor("translated peer caret") { a.peerCaretOffset(clientID: replicaB.clientID) == merged.utf16.count - 2 }
        let board = NSPasteboard.withUniqueName()
        defer { board.releaseGlobally() }
        let original = merged as NSString
        let emoji = original.range(of: "😀")
        let destination = original.range(of: "second").location + 2
        let sender = try TextDropWitness.stageMove(in: a, range: emoji, offset: destination, board: board)
        let moved = (original.replacingCharacters(in: emoji, with: "") as NSString)
            .replacingCharacters(in: NSRange(location: destination - emoji.length, length: 0), with: "😀")
        guard a.performDragOperation(sender) else { throw CaptureError.editBoundary("move text through room") }
        try await waitFor("text move reaches peer") { source(a) == moved && source(b) == moved }
        guard a.replayUndo(redo: false) else { throw CaptureError.editBoundary("undo room move") }
        try await waitFor("move Undo reaches peer") { source(a) == merged && source(b) == merged }
        await roomB.close()
        try await waitFor("presence departure") { a.peerCaretOffset(clientID: replicaB.clientID) == nil }
        await roomA.close()
        try Data(merged.utf8).write(to: directory.appendingPathComponent("converged-source.txt"))
        print("Verified saved-preview admission, stale refusal, offline merge, relative carets, text move and Undo, and departure.")
    }
    @MainActor fileprivate static func verifyBrowserPeer(_ endpoint: URL, client: UInt32, in directory: URL) async throws {
        _ = NSApplication.shared
        NSApp.setActivationPolicy(.accessory)
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: false)
        let surface = RustEditorSurface(replica: RustEditorReplica(), font: .monospacedSystemFont(ofSize: 14, weight: .regular))
        let window = mountRoom(surface)
        defer { window.orderOut(nil) }
        let editor = surface.editor
        guard window.makeFirstResponder(editor), window.firstResponder === editor else { throw CaptureError.focus }
        guard let room = RustEditorRoom(surface: surface, endpoint: endpoint) else {
            throw CaptureError.editBoundary("open browser peer room")
        }
        func source() -> String {
            let snapshot = editor.document.snapshot()
            return snapshot.string(in: 0..<snapshot.length) ?? ""
        }
        func waitFor(_ stage: String, _ predicate: () -> Bool) async throws {
            let deadline = ContinuousClock.now.advanced(by: .seconds(8))
            while !predicate() {
                guard ContinuousClock.now < deadline, room.state != .failed else {
                    throw CaptureError.editBoundary("browser peer \(stage); room \(room.state)")
                }
                try await Task.sleep(for: .milliseconds(25))
            }
        }
        let seed = "one 😀\r\nsecond line\r\n"
        try await waitFor("seed") { room.state == .synced && source() == seed }
        editor.setCaret(4)
        let browserEdit = "one 😀\r\nsecond lineb\r\n"
        try await waitFor("browser edit and caret") {
            source() == browserEdit && editor.peerCaretOffset(clientID: client) == browserEdit.utf16.count - 2
        }
        editor.setCaret(0)
        try sendKey(7, "x", [], to: window)
        guard source() == "x" + browserEdit else { throw CaptureError.editBoundary("native key in browser peer room") }
        let merged = "xone 😀\r\nsecond lineby\r\n"
        try await waitFor("browser reply") { source() == merged }
        await room.close()
        try Data(source().utf8).write(to: directory.appendingPathComponent("converged-source.txt"))
    }

    @MainActor fileprivate static func verifyCollaboration(in directory: URL) throws {
        _ = NSApplication.shared
        NSApp.setActivationPolicy(.accessory)
        try FileManager.default.createDirectory(at: directory, withIntermediateDirectories: false)
        let font = NSFont.monospacedSystemFont(ofSize: 14, weight: .regular)
        let first = RustEditorReplica(clientID: 4_000_000_011), second = RustEditorReplica(clientID: 4_000_000_019)
        func mountReplica(_ replica: RustEditorReplica) -> (NSWindow, Surface, RustEditorView) {
            let surface = RustEditorSurface(replica: replica, font: font)
            let editor = surface.editor
            editor.documentUndoManager = UndoManager()
            let hosted = NSHostingView(rootView: RustEditor(surface: surface))
            hosted.sizingOptions = []
            let window = NSWindow(contentRect: NSRect(x: 80, y: 80, width: 560, height: 220),
                                  styleMask: [.titled], backing: .buffered, defer: false)
            window.appearance = NSAppearance(named: .aqua)
            window.contentView = hosted
            window.orderFront(nil)
            hosted.layoutSubtreeIfNeeded()
            return (window, Surface(container: hosted, editor: editor, scroll: surface.scroll,
                placeCaret: { editor.setCaret($0) }, readState: {
                    let snapshot = editor.document.snapshot()
                    return (snapshot.string(in: 0..<snapshot.length) ?? "", editor.sourceSelection)
                }, selection: { editor.sourceSelection }), editor)
        }
        let (windowA, surfaceA, a) = mountReplica(first), (windowB, surfaceB, b) = mountReplica(second)
        defer { windowA.orderOut(nil); windowB.orderOut(nil) }
        guard a.window === windowA, b.window === windowB, let history = a.undoManager else { throw CaptureError.focus }
        history.groupsByEvent = false
        var updatesA: [Data] = [], updatesB: [Data] = [], mergedB = 0
        a.didProduceUpdate = { updatesA.append($0) }
        b.didProduceUpdate = { updatesB.append($0) }
        b.didApplyRemote = { _, _ in mergedB += 1 }

        let seed = "one 🐝\r\nsecond\r\n"
        a.insertText(seed)
        guard let seedPacket = updatesA.last, b.applyRemote(seedPacket), surfaceB.readState().0 == seed,
              b.sourceSelection.location == 0 else {
            throw CaptureError.editBoundary("replica seed")
        }
        a.setCaret(0)
        b.setCaret(seed.utf16.count - 2)
        let unspecified = NSRange(location: NSNotFound, length: 0)
        a.setMarkedText("仮", selectedRange: NSRange(location: 1, length: 0), replacementRange: unspecified)
        guard a.isComposingText, updatesA.count == 1, surfaceA.readState().0 == seed, surfaceB.readState().0 == seed else {
            throw CaptureError.editBoundary("private composition on a room replica")
        }
        a.insertText("A", replacementRange: unspecified)
        b.insertText("B")
        guard a.canReplayUndo(redo: false), !history.canUndo else {
            throw CaptureError.editBoundary("local transactions entered the replica history (enabled \(a.usesReplicaUndo), AppKit history \(history.canUndo))")
        }
        guard let updateA = updatesA.last, let updateB = updatesB.last,
              let cursor = second.relativePosition(in: b.document.snapshot(), offset: b.sourceSelection.location, rightAffinity: false),
              first.resolve(cursor) == nil, a.applyRemote(updateB), b.applyRemote(updateA) else {
            throw CaptureError.editBoundary("concurrent updates and relative position")
        }
        guard a.canReplayUndo(redo: false), !history.canUndo else {
            throw CaptureError.editBoundary("peer changes preserved the replica history")
        }
        let expected = "Aone 🐝\r\nsecondB\r\n"
        let expectedCaret = expected.utf16.count - 2
        guard surfaceA.readState().0 == expected, surfaceB.readState().0 == expected,
              b.sourceSelection.location == expectedCaret, first.resolve(cursor) == expectedCaret,
              b.applyRemote(updateA), updatesA.count == 2, updatesB.count == 1, mergedB == 2 else {
            throw CaptureError.editBoundary("converged source, selection and no packet echo")
        }
        func png(_ surface: Surface) throws -> Data {
            guard let data = try render(surface).representation(using: .png, properties: [:]) else { throw CaptureError.bitmap }
            return data
        }
        let withoutCaret = try png(surfaceA)
        a.setPeerCaret(clientID: second.clientID, relativePosition: cursor)
        let withCaret = try png(surfaceA)
        a.setPeerCaret(clientID: second.clientID, relativePosition: nil)
        guard withCaret != withoutCaret, try png(surfaceA) == withoutCaret else {
            throw CaptureError.editBoundary("visible collaborator caret and removal")
        }
        try withCaret.write(to: directory.appendingPathComponent("peer-caret.png"))
        try Data(expected.utf8).write(to: directory.appendingPathComponent("converged-source.txt"))

        windowA.makeKeyAndOrderFront(nil)
        guard windowA.makeFirstResponder(a), windowA.firstResponder === a else { throw CaptureError.focus }
        let undoItem = NSMenuItem(title: "Undo", action: #selector(RustEditorView.undo(_:)), keyEquivalent: "z")
        let redoItem = NSMenuItem(title: "Redo", action: #selector(RustEditorView.redo(_:)), keyEquivalent: "Z")
        a.setMarkedText("仮", selectedRange: NSRange(location: 1, length: 0), replacementRange: unspecified)
        guard !a.validateUserInterfaceItem(undoItem), !a.replayUndo(redo: false),
              a.isComposingText, updatesA.count == 2 else {
            throw CaptureError.editBoundary("Undo leaves marked text private")
        }
        a.cancelOperation(nil)
        guard a.validateUserInterfaceItem(undoItem), !a.validateUserInterfaceItem(redoItem) else {
            throw CaptureError.editBoundary("native Undo menu validation")
        }
        try sendKey(6, "z", .command, to: windowA, throughApplication: true)
        let undone = "one 🐝\r\nsecondB\r\n"
        guard updatesA.count == 3, let undo = updatesA.last, b.applyRemote(undo),
              surfaceA.readState().0 == undone, surfaceB.readState().0 == undone,
              updatesB.count == 1, a.validateUserInterfaceItem(redoItem) else {
            throw CaptureError.editBoundary("Command-Z reverted only the local edit")
        }
        try sendKey(6, "Z", [.command, .shift], to: windowA, throughApplication: true)
        guard updatesA.count == 4, let redo = updatesA.last, b.applyRemote(redo),
              surfaceA.readState().0 == expected, surfaceB.readState().0 == expected,
              updatesB.count == 1, !a.validateUserInterfaceItem(redoItem) else {
            throw CaptureError.editBoundary("Command-Shift-Z reapplied only the local edit")
        }

        a.setCaret(0)
        a.insertText("!")
        b.setCaret(expectedCaret)
        b.insertText("?")
        let caughtUp = "!Aone 🐝\r\nsecondB?\r\n"
        a.setMarkedText("仮", selectedRange: NSRange(location: 1, length: 0), replacementRange: unspecified)
        guard a.isComposingText else { throw CaptureError.editBoundary("pending mark before remote change") }
        guard let vectorA = first.stateVector(), let vectorB = second.stateVector(),
              let fromA = first.update(since: vectorB), let fromB = second.update(since: vectorA),
              a.applyRemote(fromB), b.applyRemote(fromA), !a.isComposingText,
              surfaceA.readState().0 == caughtUp, surfaceB.readState().0 == caughtUp else {
            throw CaptureError.editBoundary("state-vector catch-up")
        }

        a.setCaret(a.document.snapshot().length)
        a.insertText(String(repeating: "a source row\r\n", count: 150))
        guard let longUpdate = updatesA.last, b.applyRemote(longUpdate), b.scroll(toLine: 100),
              let firstLine = b.visibleSourceRows().first?.line else { throw CaptureError.editBoundary("viewport setup") }
        a.setCaret(0)
        a.insertText("remote line\r\n")
        guard let lineUpdate = updatesA.last, b.applyRemote(lineUpdate),
              b.visibleSourceRows().first?.line == firstLine + 1 else {
            throw CaptureError.editBoundary("relative viewport anchor")
        }
        print("Two mounted SwiftUI replicas converged, preserved peer edits through native Undo and Redo, and kept the viewport anchored.")
    }
}
#endif
