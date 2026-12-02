import CryptoKit
import Foundation
import SwiftUI
import UIKit

@main
struct EditorWitness: App {
    @State private var host = RustEditorSurface(text: String(repeating: "café 😀 original\r\n", count: 120_000))!
    @State private var stock = UITextView()
    @State private var interactionReceipt = ""
    #if HICKORY_EDITOR_COLLABORATION
    @State private var left = RustEditorSurface(replica: RustEditorReplica(clientID: 1))!
    @State private var right = RustEditorSurface(replica: RustEditorReplica(clientID: 2))!
    @State private var preview = RustEditorSurface(text: "one 😀\r\nsecond line\r\n")!
    #endif

    var body: some Scene {
        WindowGroup {
            editors.task {
                try? await Task.sleep(for: .milliseconds(300))
                if CommandLine.arguments.contains("--interactive-stock") ||
                    CommandLine.arguments.contains("--interactive-editor") {
                    prepareInteraction()
                    return
                }
                let result = await runWitness()
                let report = URL.documentsDirectory.appending(path: "result.txt")
                try? result.write(to: report, atomically: true, encoding: .utf8)
                print(result)
            }
        }
    }

    @ViewBuilder private var editors: some View {
        if CommandLine.arguments.contains("--interactive-stock") ||
            CommandLine.arguments.contains("--interactive-editor") {
            VStack(spacing: 0) {
                if interactiveInput === stock { StockEditor(view: stock) }
                else { RustEditor(surface: host) }
                Button("Read editor state", action: recordInteraction)
                    .disabled(interactionReceipt.isEmpty)
                Text(interactionReceipt).lineLimit(1).accessibilityIdentifier("editor-receipt")
            }
        } else if CommandLine.arguments.contains("--verify-stock") {
            VStack(spacing: 0) {
                StockEditor(view: stock)
                Divider()
                RustEditor(surface: host)
            }
        } else if CommandLine.arguments.contains("--measure-stock") {
            StockEditor(view: stock)
        } else {
            regularEditors
        }
    }

    private struct StockEditor: UIViewRepresentable {
        let view: UITextView
        func makeUIView(context: Context) -> UITextView { view }
        func updateUIView(_ view: UITextView, context: Context) {}
    }

    private var interactiveInput: UITextView {
        CommandLine.arguments.contains("--interactive-stock") ? stock : host.editor
    }

    @MainActor private func prepareInteraction() {
        let source = "café 🐝 first\r\n" + (1...85).map { "Row \($0) retains source and viewport.\r\n" }.joined()
        let input = interactiveInput
        if input === stock {
            stock.font = host.editor.font
            stock.textContainerInset = host.editor.textContainerInset
            stock.textContainer.lineFragmentPadding = host.editor.textContainer.lineFragmentPadding
            stock.autocorrectionType = .no
            stock.text = source
            stock.selectedRange = NSRange(location: 0, length: 0)
        } else {
            guard host.synchronize(source: source, selection: NSRange(location: 0, length: 0)) else { return }
        }
        input.layoutIfNeeded()
        input.setContentOffset(CGPoint(x: -input.adjustedContentInset.left,
                                      y: -input.adjustedContentInset.top), animated: false)
        input.accessibilityIdentifier = "interactive-source"
        recordInteraction()
    }

    @MainActor private func recordInteraction() {
        let input = interactiveInput
        let selection = input === stock ? stock.selectedRange : host.sourceSelection
        let source = input === stock ? stock.text : host.snapshot.string(in: 0..<host.snapshot.length)
        guard let source else { return }
        let digest = SHA256.hash(data: Data(source.utf8)).map { String(format: "%02x", $0) }.joined()
        interactionReceipt = "\(selection.location) \(selection.length) \(Int(input.contentOffset.y.rounded())) \(digest)"
    }

    @ViewBuilder private var regularEditors: some View {
        #if HICKORY_EDITOR_COLLABORATION
        if roomEndpoint != nil || CommandLine.arguments.contains("--replicas") {
            HStack(spacing: 1) {
                RustEditor(surface: roomEndpoint == nil ? left : preview)
                RustEditor(surface: right)
            }
        } else {
            RustEditor(surface: host)
        }
        #else
        RustEditor(surface: host)
        #endif
    }

    @MainActor private func runWitness() async -> String {
        if CommandLine.arguments.contains("--verify-stock") { return await verifyStock() }
        #if HICKORY_EDITOR_COLLABORATION
        if CommandLine.arguments.contains("--room") {
            guard let endpoint = roomEndpoint else { return "FAIL supply a WebSocket room URL" }
            let proxy = roomURL(after: "--room-fault-proxy")
            if CommandLine.arguments.contains("--room-fault-proxy"), proxy == nil {
                return "FAIL supply a WebSocket fault proxy URL"
            }
            return await verifyRoom(endpoint, faultProxy: proxy)
        }
        if CommandLine.arguments.contains("--replicas") { return verifyReplicas() }
        #endif
        if CommandLine.arguments.contains("--wrap-resize") { return verifyWrapResize() }
        if CommandLine.arguments.contains("--wrap-window") { return verifyWrapWindow() }
        if CommandLine.arguments.contains("--code-wrap") { return await verifyCodeWrap() }
        if CommandLine.arguments.contains("--code-context") { return await verifyCodeContext() }
        if CommandLine.arguments.contains("--code-long-line") { return await verifyCodeLongLine() }
        if CommandLine.arguments.contains("--measure-editor") { return measureEditor() }
        if CommandLine.arguments.contains("--measure-stock") { return measureEditor(useStock: true) }
        return verify()
    }

    @MainActor private func verifyStock() async -> String {
        struct State: Encodable {
            let event: String
            let text: String
            let selection: NSRange
            let marked: Bool
        }
        let first = "café 🐝 first\r\n"
        let source = first + (1...42).map { "Row \($0) retains source and viewport.\r\n" }.joined()
        let range = (source as NSString).range(of: "🐝")
        let editor = host.editor
        stock.font = editor.font
        stock.autocorrectionType = .no
        stock.smartQuotesType = .no
        stock.smartDashesType = .no
        stock.textContainerInset = editor.textContainerInset
        stock.textContainer.lineFragmentPadding = editor.textContainer.lineFragmentPadding
        stock.text = source
        guard let window = editor.window, stock.window === window, host.synchronize(source: source, selection: range) else {
            return "FAIL stock and Rust must mount in the same window"
        }
        let board = UIPasteboard.general
        let oldItems = board.items
        defer { board.items = oldItems }
        var trace: [String: [State]] = [:]
        var geometry: [String: [CGFloat]] = [:]
        for (name, view) in [("stock", stock), ("rust", editor)] {
            guard view.becomeFirstResponder(), let history = view.undoManager else { return "FAIL \(name) responder" }
            func record(_ event: String) {
                trace[name, default: []].append(State(event: event, text: view.text, selection: view.selectedRange,
                                                       marked: view.markedTextRange != nil))
            }
            view.selectedRange = range
            record("select emoji")
            board.string = nil
            view.copy(nil)
            guard board.string == "🐝" else { return "FAIL \(name) clipboard copy" }
            history.beginUndoGrouping()
            view.insertText("λ")
            history.endUndoGrouping()
            record("replace")
            guard history.canUndo else { return "FAIL \(name) native undo registration" }
            history.undo()
            record("undo")
            guard history.canRedo else { return "FAIL \(name) native redo registration" }
            history.redo()
            record("redo")
            let beforeMark = host.snapshot
            view.setMarkedText("候補", selectedRange: NSRange(location: 2, length: 0))
            record("marked")
            guard view.markedTextRange != nil, name != "rust" || host.snapshot.matches(beforeMark) else {
                return "FAIL \(name) provisional composition"
            }
            view.unmarkText()
            record("commit")
            let beforePaste = view.text!
            board.string = "🐝"
            view.paste(nil)
            for _ in 0..<80 {
                if view.text != beforePaste { break }
                try? await Task.sleep(for: .milliseconds(25))
            }
            record("paste")
            guard view.text != beforePaste,
                  name != "rust" || host.snapshot.matchesText(view.text) else { return "FAIL \(name) clipboard paste" }
            window.layoutIfNeeded()
            view.layoutIfNeeded()
            guard let selected = view.selectedTextRange else { return "FAIL \(name) caret" }
            let caret = view.caretRect(for: selected.start)
            let pan = CGPoint(x: view.contentOffset.x, y: 240)
            view.setContentOffset(pan, animated: false)
            view.layoutIfNeeded()
            let hitPoint = CGPoint(x: view.textContainerInset.left + view.textContainer.lineFragmentPadding,
                                   y: pan.y + 2)
            guard abs(view.contentOffset.y - pan.y) < 1, caret.height > 0,
                  let hit = view.closestPosition(to: hitPoint) else { return "FAIL \(name) pan and hit" }
            let offset = view.offset(from: view.beginningOfDocument, to: hit)
            guard offset > first.utf16.count else { return "FAIL \(name) pan did not reach later text" }
            geometry[name] = [caret.minX, caret.minY, caret.height, view.contentOffset.y, CGFloat(offset)]
            record("pan")
            let capture = UIGraphicsImageRenderer(bounds: view.bounds).image { _ in
                view.drawHierarchy(in: view.bounds, afterScreenUpdates: true)
            }
            do {
                guard let png = capture.pngData() else { return "FAIL \(name) screenshot encoding" }
                try png.write(to: URL.documentsDirectory.appending(path: "stock-parity-\(name).png"))
            } catch { return "FAIL \(name) screenshot \(error)" }
        }
        do {
            let encoder = JSONEncoder()
            encoder.outputFormatting = [.prettyPrinted, .sortedKeys]
            try encoder.encode(trace).write(to: URL.documentsDirectory.appending(path: "stock-parity-trace.json"))
            try encoder.encode(geometry).write(to: URL.documentsDirectory.appending(path: "stock-parity-geometry.json"))
        } catch { return "FAIL stock parity evidence \(error)" }
        guard let native = trace["stock"], let rust = trace["rust"], native.count == rust.count else {
            return "FAIL stock parity trace"
        }
        for (expected, actual) in zip(native, rust) {
            guard expected.event == actual.event, expected.text.utf8.elementsEqual(actual.text.utf8),
                  expected.marked == actual.marked else { return "FAIL stock parity bytes at \(expected.event)" }
            guard expected.selection == actual.selection else {
                return "FAIL stock parity selection at \(expected.event): \(expected.selection) versus \(actual.selection)"
            }
        }
        guard let expected = geometry["stock"], let actual = geometry["rust"],
              expected.last == actual.last, zip(expected, actual).allSatisfy({ abs($0 - $1) <= 2 }) else {
            return "FAIL stock parity geometry: \(geometry)"
        }
        return "PASS stock UITextView and Rust UIKit selection, editing, native Copy/Paste, Undo/Redo, marked text, pan and hit geometry"
    }

    @MainActor private func measureEditor(useStock: Bool = false) -> String {
        guard let url = Bundle.main.url(forResource: "DotnetDemo", withExtension: "md"),
              let demo = try? String(contentsOf: url, encoding: .utf8), !demo.isEmpty
        else { return "FAIL bundle the .NET demo as DotnetDemo.md before measuring" }

        let workloads: [(id: String, label: String, text: () -> String)] = [
            ("blazor", "Blazor", { demo }),
            ("blazor128", "Blazor ×128", { String(repeating: demo, count: 128) }),
            ("crlf", "Million CRLF rows", { String(repeating: "0123456789abcd\r\n", count: 1_000_000) }),
            ("unicode", "Oversized Unicode line", { String(repeating: "café 🐝 next ", count: 1_000_000) }),
        ]
        let args = CommandLine.arguments
        let selected: [(id: String, label: String, text: () -> String)]
        if let flag = args.firstIndex(of: "--workload") {
            guard args.indices.contains(flag + 1), let workload = workloads.first(where: { $0.id == args[flag + 1] })
            else { return "FAIL supply one workload id after --workload" }
            selected = [workload]
        } else {
            selected = workloads
        }
        let input = useStock ? stock : host.editor
        let layout = useStock ? stock : host.view
        let backend = useStock ? "Stock UITextView" : "Rust UIKit"
        if useStock {
            stock.font = host.editor.font
            stock.textContainerInset = host.editor.textContainerInset
            stock.textContainer.lineFragmentPadding = host.editor.textContainer.lineFragmentPadding
            stock.autocorrectionType = .no
            stock.smartQuotesType = .no
            stock.smartDashesType = .no
        }
        let clock = ContinuousClock()
        let widths: [CGFloat] = [298, 344, 392, 366]
        let sampleCount = 24
        guard input.window != nil, input.becomeFirstResponder() else { return "FAIL mount benchmark input" }

        let directory = URL.documentsDirectory
        let timings = directory.appending(path: "measurement-samples.tsv")
        let samples: FileHandle
        do {
            try Data("workload\toperation\tsample\tmilliseconds\n".utf8).write(to: timings)
            samples = try FileHandle(forWritingTo: timings)
            try samples.seekToEnd()
        } catch { return "FAIL open timing receipt: \(error.localizedDescription)" }
        defer { try? samples.close() }

        let memory = directory.appending(path: "measurement-rss.txt")
        let memoryTimer = DispatchSource.makeTimerSource(queue: .global(qos: .utility))
        memoryTimer.schedule(deadline: .now(), repeating: .seconds(1))
        memoryTimer.setEventHandler { @Sendable in
            var usage = rusage()
            if getrusage(RUSAGE_SELF, &usage) == 0 {
                try? "\(usage.ru_maxrss)\n".write(to: memory, atomically: true, encoding: .utf8)
            }
        }
        memoryTimer.activate()
        defer { memoryTimer.cancel() }

        func layoutCaret() -> CGRect {
            layout.layoutIfNeeded()
            input.layoutIfNeeded()
            guard let selection = input.selectedTextRange else { return .null }
            return input.caretRect(for: selection.start)
        }
        func sourceSelection() -> NSRange { useStock ? stock.selectedRange : host.sourceSelection }
        func placed(_ offset: Int, at caret: CGRect) -> Bool {
            sourceSelection() == NSRange(location: offset, length: 0)
                && caret.minX.isFinite && caret.minY.isFinite && caret.height > 0
        }
        func reveal(_ offset: Int) -> Bool {
            let range = NSRange(location: offset, length: 0)
            if useStock {
                stock.selectedRange = range
                stock.scrollRangeToVisible(range)
                return true
            }
            return host.showSelection(range)
        }
        func stage(_ stage: String, workload: String) {
            try? "\(backend) \(workload): \(stage)\n".write(
                to: directory.appending(path: "measurement-stage.txt"), atomically: true, encoding: .utf8)
        }
        func milliseconds(_ elapsed: Duration) -> String {
            let parts = elapsed.components
            let value = Double(parts.seconds) * 1_000 + Double(parts.attoseconds) / 1e15
            return String(format: "%.2f", locale: Locale(identifier: "en_US_POSIX"), value)
        }
        func p95(_ values: [Duration]) -> String {
            let rank = Int(ceil(0.95 * Double(values.count))) - 1
            return milliseconds(values.sorted()[rank])
        }
        var timingWriteFailed = false
        func record(_ workload: String, _ operation: String, _ sample: Int, _ elapsed: Duration) {
            do {
                try samples.write(contentsOf: Data("\(workload)\t\(operation)\t\(sample)\t\(milliseconds(elapsed))\n".utf8))
            } catch { timingWriteFailed = true }
        }

        var rows: [String] = []
        for workload in selected {
            let name = workload.label
            let text = workload.text()
            let reference = text as NSString
            layout.bounds.size.width = widths[0]
            layout.setNeedsLayout()
            stage("open through first caret", workload: name)
            let openStart = clock.now
            if useStock {
                stock.text = text
                stock.selectedRange = NSRange(location: 0, length: 0)
            } else if !host.synchronize(source: text, selection: NSRange(location: 0, length: 0)) {
                return "FAIL \(name) open"
            }
            let firstCaret = layoutCaret()
            let open = openStart.duration(to: clock.now)
            guard placed(0, at: firstCaret) else { return "FAIL \(name) first caret layout" }
            record(name, "open", 1, open)
            var largestWindow = input.textStorage.length
            var seeks: [Duration] = []
            var inserts: [Duration] = []
            var resizes: [Duration] = []
            func boundary(near approximate: Int) -> Int {
                approximate < reference.length
                    ? reference.rangeOfComposedCharacterSequence(at: approximate).location
                    : reference.length
            }
            for sample in 1...sampleCount {
                let offset = boundary(near: (reference.length / sampleCount) * sample)
                stage("seek sample \(sample)", workload: name)
                let started = clock.now
                guard reveal(offset) else {
                    return "FAIL \(name) seek \(sample)"
                }
                let caret = layoutCaret()
                let seek = started.duration(to: clock.now)
                guard placed(offset, at: caret) else { return "FAIL \(name) seek caret \(sample)" }
                seeks.append(seek)
                record(name, "seek", sample, seek)

                stage("insert sample \(sample)", workload: name)
                let editStart = clock.now
                input.insertText("x")
                let advanced = layoutCaret()
                let insert = editStart.duration(to: clock.now)
                largestWindow = max(largestWindow, input.textStorage.length)
                guard placed(offset + 1, at: advanced) else { return "FAIL \(name) insertion caret \(sample)" }
                let inserted = useStock
                    ? stock.textStorage.attributedSubstring(from: NSRange(location: offset, length: 1)).string
                    : host.snapshot.string(in: offset..<offset + 1)
                guard inserted == "x" else { return "FAIL \(name) insertion \(sample)" }
                inserts.append(insert)
                record(name, "insert", sample, insert)
                stage("restore sample \(sample)", workload: name)
                input.deleteBackward()
                guard placed(offset, at: layoutCaret()) else { return "FAIL \(name) deletion \(sample)" }

                stage("resize sample \(sample)", workload: name)
                let resizeStart = clock.now
                let width = widths[sample % widths.count]
                layout.bounds.size.width = width
                layout.setNeedsLayout()
                let resized = layoutCaret()
                let resize = resizeStart.duration(to: clock.now)
                guard abs(input.bounds.width - width) < 1, placed(offset, at: resized) else {
                    return "FAIL \(name) resize \(sample)"
                }
                resizes.append(resize)
                record(name, "resize", sample, resize)
            }
            let selection = sourceSelection()
            var scrolls: [Duration] = []
            for sample in 0..<sampleCount {
                let previous = host.mountedSourceRange
                let previousY = input.contentOffset.y
                let fraction = sample.isMultiple(of: 2) ? 0.125 : 0.875
                stage("scroll sample \(sample + 1)", workload: name)
                let scrollStart = clock.now
                if useStock {
                    let inset = stock.adjustedContentInset
                    let top = -inset.top
                    let bottom = max(top, stock.contentSize.height + inset.bottom - stock.bounds.height)
                    stock.setContentOffset(CGPoint(x: stock.contentOffset.x,
                                                  y: top + (bottom - top) * fraction), animated: false)
                } else if !host.scroll(toDocumentFraction: fraction) {
                    return "FAIL \(name) scroll \(sample + 1)"
                }
                layout.layoutIfNeeded()
                input.layoutIfNeeded()
                let scroll = scrollStart.duration(to: clock.now)
                largestWindow = max(largestWindow, input.textStorage.length)
                guard useStock ? abs(input.contentOffset.y - previousY) > 1 : host.mountedSourceRange != previous,
                      sourceSelection() == selection,
                      input.contentOffset.y.isFinite else {
                    return "FAIL \(name) scroll window and selection \(sample + 1)"
                }
                scrolls.append(scroll)
                record(name, "scroll", sample + 1, scroll)
            }
            stage("verify exact source", workload: name)
            guard useStock ? stock.text.utf8.elementsEqual(text.utf8) : largestWindow <= 8_193 && host.snapshot.matchesText(text) else {
                return "FAIL \(name) native window bound or exact source recovery"
            }
            var usage = rusage()
            guard getrusage(RUSAGE_SELF, &usage) == 0 else { return "FAIL \(name) process RSS" }
            let digest = SHA256.hash(data: Data(text.utf8)).map { String(format: "%02x", $0) }.joined()
            rows.append("\(name), \(text.utf8.count) bytes, max \(largestWindow) mounted UTF-16 units")
            rows.append("  SHA-256 \(digest), process high-water RSS \(usage.ru_maxrss) bytes")
            rows.append("  open \(milliseconds(open)) ms")
            for (operation, times) in [("seek", seeks), ("insert", inserts), ("scroll", scrolls), ("resize", resizes)] {
                rows.append("  \(operation) p95 \(p95(times)) ms, samples in ms \(times.map(milliseconds).joined(separator: ", "))")
            }
        }
        guard !timingWriteFailed else { return "FAIL write timing samples" }
        return (["PASS \(backend) source and caret layout, \(sampleCount) samples per workload"] + rows).joined(separator: "\n")
    }

    @MainActor private func verifyCodeWrap() async -> String {
        let source = "render(firstArg, \"alpha beta gamma\", next)"
        let quote = (source as NSString).range(of: "alpha beta gamma")
        let input = host.editor
        guard input.window != nil else { return "FAIL code wrap mount" }
        func phraseFitsOnOneRow() -> Bool? {
            guard let first = input.position(from: input.beginningOfDocument, offset: quote.location),
                  let last = input.position(from: input.beginningOfDocument, offset: NSMaxRange(quote) - 1)
            else { return nil }
            return input.caretRect(for: first).minY == input.caretRect(for: last).minY
        }
        // Try a narrow range because the first fitting column depends on font metrics.
        let caret = NSRange(location: 0, length: 0)
        for width in stride(from: 160, through: 340, by: 8) {
            guard host.synchronize(source: source, selection: caret),
                  host.presentCodeLines(IndexSet(), in: host.snapshot)
            else { return "FAIL code wrap plain source" }
            host.view.bounds.size.width = CGFloat(width)
            host.view.setNeedsLayout()
            host.view.layoutIfNeeded()
            input.layoutIfNeeded()
            guard phraseFitsOnOneRow() == false else { continue }
            guard host.presentCodeLines(IndexSet(integer: 0), in: host.snapshot) else {
                return "FAIL code wrap metadata"
            }
            let deadline = ContinuousClock.now + .milliseconds(250)
            while ContinuousClock.now < deadline {
                input.layoutIfNeeded()
                if phraseFitsOnOneRow() == true, host.snapshot.matchesText(source), host.sourceSelection == caret {
                    return "PASS TextKit keeps a quoted argument on one row at width \(width) without moving the source caret."
                }
                try? await Task.sleep(for: .milliseconds(10))
            }
        }
        return "FAIL no width moved the quoted argument onto one row"
    }

    @MainActor private func verifyCodeContext() async -> String {
        let prefix = "/*\r\n" + String(repeating: "quoted, text.\r\n", count: 36_000)
        let marker = String(repeating: "alpha, beta ", count: 16) + "🐝tail"
        let text = prefix + marker + "\r\n*/\r\n" + marker
        let inside = prefix.utf16.count + 7
        let outside = prefix.utf16.count + marker.utf16.count + 6 + 7
        let selection = NSRange(location: inside, length: 3)
        let input = host.editor
        guard input.window != nil, host.synchronize(source: text, selection: selection) else {
            return "FAIL code context mount"
        }
        func presentCode() -> Bool {
            let source = host.snapshot
            return host.presentCodeLines(IndexSet(integersIn: 0..<source.lineCount), in: source)
        }
        func allows(_ at: Int) -> Bool? {
            guard host.mountedSourceRange.contains(at) else { return nil }
            let manager = input.layoutManager
            return manager.delegate?.layoutManager?(manager, shouldBreakLineByWordBeforeCharacterAt:
                at - host.mountedSourceRange.lowerBound)
        }
        func awaitContext(insideMayWrap: Bool) async -> Bool {
            let deadline = ContinuousClock.now + .seconds(5)
            while ContinuousClock.now < deadline {
                if allows(inside) == insideMayWrap && allows(outside) == true { return true }
                try? await Task.sleep(for: .milliseconds(10))
            }
            return false
        }
        guard presentCode(), await awaitContext(insideMayWrap: false),
              host.sourceSelection == selection, host.snapshot.matchesText(text)
        else {
            return "FAIL contextual TextKit restrictions, inside \(String(describing: allows(inside))), outside \(String(describing: allows(outside))), mounted \(host.mountedSourceRange), selection \(host.sourceSelection), input \(input.selectedRange)"
        }
        let base = host.snapshot
        guard host.replaceBatch([EditorReplacement(range: 0..<2, text: "ok")], in: base),
              host.showSelection(selection), presentCode(), await awaitContext(insideMayWrap: true),
              host.sourceSelection == selection, host.snapshot.matchesText("ok" + String(text.dropFirst(2)))
        else { return "FAIL contextual TextKit reflow after editing the opener" }
        return "PASS UIKit retained lexical wrapping context, source selection and CRLF after a distant edit."
    }

    @MainActor private func verifyCodeLongLine() async -> String {
        let body = String(repeating: "quoted, 🐝 next ", count: 8_000)
        let suffix = "end, still quoted\", next)"
        let text = "call(\"" + body + suffix
        let sourceUnits = text as NSString
        let initial = sourceUnits.range(of: "🐝").location
        let later = sourceUnits.range(of: "still quoted").location
        let outside = sourceUnits.range(of: "next)", options: .backwards).location
        let input = host.editor
        let firstSelection = NSRange(location: initial, length: 2)
        guard input.window != nil, host.synchronize(source: text, selection: firstSelection),
              host.presentCodeLines(IndexSet(integer: 0), in: host.snapshot)
        else { return "FAIL oversized code line mount" }
        func allows(_ at: Int) -> Bool? {
            guard host.mountedSourceRange.contains(at) else { return nil }
            let manager = input.layoutManager
            return manager.delegate?.layoutManager?(manager, shouldBreakLineByWordBeforeCharacterAt:
                at - host.mountedSourceRange.lowerBound)
        }
        func awaitProtected(_ at: Int, outside: Int? = nil) async -> Bool {
            let deadline = ContinuousClock.now + .seconds(5)
            while ContinuousClock.now < deadline {
                if allows(at) == false, outside.map({ allows($0) == true }) ?? true { return true }
                try? await Task.sleep(for: .milliseconds(10))
            }
            return false
        }
        guard host.mountedSourceRange.lowerBound == 0,
              host.mountedSourceRange.upperBound < sourceUnits.length,
              await awaitProtected(initial), host.sourceSelection == firstSelection
        else { return "FAIL lexical context at the start of a partial code window" }
        let lastSelection = NSRange(location: later, length: 5)
        guard host.showSelection(lastSelection), await awaitProtected(later, outside: outside),
              host.mountedSourceRange.lowerBound > 0, host.mountedSourceRange.count <= 8_192,
              host.sourceSelection == lastSelection, host.snapshot.matchesText(text)
        else { return "FAIL lexical context after seeking past the hidden quote opener" }
        return "PASS UIKit retained code breaks and selection in bounded windows of a \(sourceUnits.length)-unit line."
    }

    @MainActor private func verifyWrapWindow() -> String {
        let source = String(repeating: "x", count: 150_000) + "🐝 exact tail"
        let input = host.editor
        let selection = NSRange(location: 2, length: 3)
        guard input.window != nil, host.synchronize(source: source, selection: selection) else { return "FAIL wrap window mount" }
        host.view.bounds.size.width = 346
        host.view.setNeedsLayout()
        host.view.layoutIfNeeded()
        input.layoutIfNeeded()
        let old = host.mountedSourceRange
        let offsets = [6_680, 6_693, 6_727, 6_770, 6_816]
        func points() -> [CGPoint] {
            offsets.compactMap { offset in
                guard host.mountedSourceRange.contains(offset),
                      let position = input.position(from: input.beginningOfDocument,
                                                    offset: offset - host.mountedSourceRange.lowerBound) else { return nil }
                return input.caretRect(for: position).origin
            }
        }
        let before = points()
        func moveToWindowEdge(forward: Bool) {
            let top = -input.adjustedContentInset.top
            let bottom = input.contentSize.height + input.adjustedContentInset.bottom - input.bounds.height
            host.scrollViewWillBeginDragging(input)
            input.setContentOffset(CGPoint(x: 0, y: forward ? bottom - 5 : top + 5), animated: false)
            host.scrollViewDidScroll(input)
        }
        guard before.count == offsets.count, input.contentSize.height > 2 * input.bounds.height else {
            return "FAIL wrapped overlap fixture"
        }
        moveToWindowEdge(forward: true)
        let next = host.mountedSourceRange
        let after = points()
        guard next.lowerBound > old.lowerBound, next.upperBound > old.upperBound, next.count <= 8192,
              let firstBefore = before.first, let firstAfter = after.first, after.count == before.count else {
            return "FAIL shift inside oversized line (\(old) -> \(next))"
        }
        guard zip(before, after).allSatisfy({ original, current in
            abs(original.x - current.x) <= 1 && abs((original.y - firstBefore.y) - (current.y - firstAfter.y)) <= 1
        }) else { return "FAIL the shared text changed wrap columns (\(old) -> \(next), \(before) -> \(after))" }
        moveToWindowEdge(forward: true)
        let further = host.mountedSourceRange
        guard further.lowerBound > next.lowerBound, further.upperBound > next.upperBound else {
            return "FAIL a second forward shift (\(next) -> \(further))"
        }
        moveToWindowEdge(forward: false)
        guard host.mountedSourceRange == next, points() == after else {
            return "FAIL return to the first shifted window (\(further) -> \(host.mountedSourceRange), expected \(next))"
        }
        moveToWindowEdge(forward: false)
        guard host.mountedSourceRange == old, points() == before else {
            return "FAIL return to the opening window (\(next) -> \(host.mountedSourceRange), expected \(old))"
        }
        guard host.sourceSelection == selection, host.snapshot.matchesText(source) else { return "FAIL shifted source or selection" }
        return "PASS UIKit kept the native wrapped rows across two forward shifts and two backward shifts inside a \(source.utf16.count)-unit line"
    }

    @MainActor private func verifyWrapResize() -> String {
        let source = String(repeating: "alpha bravo café 🐝 delta echo ", count: 6_200)
        let input = host.editor
        let selection = NSRange(location: 3, length: 2)
        func resize(_ width: CGFloat) {
            host.view.bounds.size.width = width
            host.view.setNeedsLayout()
            host.view.layoutIfNeeded()
            input.layoutIfNeeded()
        }
        func caretY(_ offset: Int) -> CGFloat? {
            guard let position = input.position(from: input.beginningOfDocument,
                                                offset: offset - host.mountedSourceRange.lowerBound) else { return nil }
            return input.caretRect(for: position).minY - input.contentOffset.y
        }
        guard input.window != nil, host.synchronize(source: source, selection: selection) else { return "FAIL wrap mount" }
        resize(360)
        guard host.scroll(toDocumentFraction: 0.52) else { return "FAIL seek into wrapped line" }
        host.scrollViewWillBeginDragging(input)
        input.setContentOffset(CGPoint(x: input.contentOffset.x, y: input.contentOffset.y + 3), animated: false)
        let mounted = host.mountedSourceRange
        let literal = input.text
        guard mounted.lowerBound > 0, mounted.count <= 8192 else { return "FAIL unbounded wrap fixture" }
        for width: CGFloat in [272, 420] {
            guard let offset = host.topVisibleSourceOffset, let before = caretY(offset) else { return "FAIL capture reading position" }
            resize(width)
            guard input.bounds.width == width, host.mountedSourceRange == mounted, input.text == literal,
                  let after = caretY(offset), abs(before - after) <= 1 else {
                return "FAIL reading position on resize (source \(offset), old y \(before), new y \(caretY(offset) ?? .nan))"
            }
        }
        guard host.sourceSelection == selection, host.snapshot.matchesText(source) else { return "FAIL wrap source or selection" }
        return "PASS UIKit retained the reading position and offscreen selection while reflowing a \(source.utf16.count)-unit line in an \(mounted.count)-unit window"
    }

    @MainActor private func verify() -> String {
        let input = host.editor
        let before = host.snapshot
        let sample = "café 😀 original\r\n"
        guard input.window != nil, input.becomeFirstResponder(), input.text.hasPrefix(sample),
              input.text.utf16.count <= 8192, before.length == 120_000 * sample.utf16.count else { return "FAIL mount" }
        let target = 100_000
        guard let line = before.line(target), host.showLine(target), host.sourceSelection.location == line.lowerBound,
              input.text.utf16.count <= 8192 else { return "FAIL seek" }
        input.insertText("!")
        let after = host.snapshot
        guard !after.matches(before), after.string(in: line.lowerBound..<(line.upperBound + 1)) == "!" + sample,
              after.string(in: 0..<sample.utf16.count) == sample else { return "FAIL edit: \(String(describing: after.string(in: line.lowerBound..<(line.upperBound + 1))))" }
        guard let undo = input.undoManager, undo.canUndo else { return "FAIL undo registration" }
        undo.undo()
        guard host.snapshot.hasSameText(as: before) else { return "FAIL undo bytes" }
        guard undo.canRedo else { return "FAIL redo registration" }
        undo.redo()
        guard host.snapshot.hasSameText(as: after) else { return "FAIL redo bytes" }
        let restored = host.snapshot
        input.setMarkedText("候補", selectedRange: NSRange(location: 2, length: 0))
        guard input.markedTextRange != nil, host.snapshot.matches(restored),
              !undo.canUndo, !host.showLine(0), !host.scroll(toDocumentFraction: 0.8) else { return "FAIL preview" }
        undo.undo()
        guard host.snapshot.matches(restored), input.markedTextRange != nil else { return "FAIL undo during composition" }
        input.unmarkText()
        guard host.snapshot.string(in: line.lowerBound..<(line.upperBound + 3)) == "!候補" + sample,
              input.markedTextRange == nil else { return "FAIL composition commit" }
        let committed = host.snapshot
        let committedSelection = host.sourceSelection
        host.permitsEdit = { false }
        input.insertText("blocked")
        undo.undo()
        guard host.snapshot.matches(committed), !input.text.contains("blocked"), !undo.canUndo else { return "FAIL permission" }
        guard host.showLine(0), input.text.hasPrefix(sample), host.sourceSelection.location == 0,
              host.snapshot.matches(committed) else { return "FAIL anchor restore" }
        host.permitsEdit = { true }
        guard undo.canUndo else { return "FAIL undo after permission change" }
        input.insertText("+")
        let both = host.snapshot
        guard both.string(in: 0..<(sample.utf16.count + 1)) == "+" + sample else { return "FAIL opening edit" }
        undo.undo()
        guard host.snapshot.hasSameText(as: committed), host.sourceSelection.location == 0 else { return "FAIL opening undo" }
        undo.undo()
        guard host.snapshot.hasSameText(as: restored),
              host.sourceSelection == NSRange(location: line.lowerBound + 1, length: 0),
              input.text.utf16.count <= 8192 else { return "FAIL distant undo" }
        undo.redo()
        guard host.snapshot.hasSameText(as: committed), host.sourceSelection == committedSelection else { return "FAIL distant redo" }
        undo.redo()
        guard host.snapshot.hasSameText(as: both),
              host.sourceSelection == NSRange(location: 1, length: 0) else { return "FAIL opening redo" }
        undo.undo()
        input.insertText("?")
        guard !undo.canRedo, host.snapshot.string(in: 0..<1) == "?" else { return "FAIL redo branch" }
        if let failure = verifyScrolling(in: input, sampleUnits: sample.utf16.count) { return failure }
        if let failure = verifyDocumentIndicator(in: input) { return failure }
        return "PASS bounded SwiftUI source, anchored scrolling, whole-document indicator, cross-window Undo and Redo, IME and edit guard"
    }

    @MainActor private func verifyScrolling(in input: UITextView, sampleUnits: Int) -> String? {
        let source = host.snapshot
        let selection = host.sourceSelection
        func edge(_ trailing: Bool) -> CGFloat {
            if trailing { return input.contentSize.height + input.adjustedContentInset.bottom - input.bounds.height }
            return -input.adjustedContentInset.top
        }
        func cross(_ trailing: Bool) -> Int? {
            input.layoutIfNeeded()
            input.delegate = nil
            input.setContentOffset(CGPoint(x: 0, y: edge(trailing)), animated: false)
            let before = host.topVisibleSourceOffset
            input.delegate = host
            host.scrollViewDidScroll(input)
            guard let before, let after = host.topVisibleSourceOffset,
                  abs(before - after) <= sampleUnits, input.text.utf16.count <= 8192,
                  host.snapshot.matches(source), host.sourceSelection == selection,
                  input.isFirstResponder else { return nil }
            return after
        }
        guard let first = cross(true), first > 4_000,
              let second = cross(true), second > first + 4_000,
              let third = cross(true), third > second + 4_000,
              let reverse = cross(false), reverse < third - 1_000,
              let earlier = cross(false), earlier < reverse - 1_000 else { return "FAIL scroll anchor" }
        input.setContentOffset(CGPoint(x: 0, y: edge(true)), animated: false)
        guard let advanced = host.topVisibleSourceOffset, advanced > earlier,
              input.contentOffset.y < edge(true) - input.bounds.height / 2,
              host.sourceSelection == selection else { return "FAIL UIKit scroll delegate" }
        input.insertText("~")
        let edited = host.snapshot
        guard edited.string(in: 0..<2) == "?~", host.sourceSelection.location == 2,
              edited.string(in: (earlier + 1)..<(earlier + 2)) == source.string(in: earlier..<(earlier + 1)) else {
            return "FAIL offscreen caret input"
        }
        return nil
    }

    @MainActor private func verifyDocumentIndicator(in input: UITextView) -> String? {
        let source = host.snapshot
        let selection = host.sourceSelection
        let width = input.bounds.width
        guard host.scroll(toDocumentFraction: 0) else { return "FAIL initial document seek" }
        host.view.layoutIfNeeded()
        guard let indicator = host.view.subviews.first(where: { $0.accessibilityIdentifier == "hickory.documentPosition" }),
              indicator.isAccessibilityElement, indicator.accessibilityTraits.contains(.adjustable),
              !indicator.isHidden, !input.showsVerticalScrollIndicator,
              let thumb = indicator.subviews.first else { return "FAIL document indicator mount" }
        indicator.layoutIfNeeded()
        let startY = thumb.frame.minY
        indicator.accessibilityIncrement()
        host.view.layoutIfNeeded()
        guard let tenth = host.topVisibleSourceOffset, abs(tenth - source.length / 10) < 500,
              host.sourceSelection == selection else { return "FAIL accessibility scroll increment" }
        indicator.accessibilityDecrement()
        host.view.layoutIfNeeded()
        guard (host.topVisibleSourceOffset ?? source.length) < 100 else { return "FAIL accessibility scroll decrement" }
        guard host.scroll(toDocumentFraction: 0.8),
              let eighth = host.topVisibleSourceOffset, abs(eighth - source.length * 8 / 10) < 100,
              input.text.utf16.count <= 8192, host.scroll(toDocumentFraction: 1) else { return "FAIL distant document seek" }
        host.view.layoutIfNeeded()
        indicator.layoutIfNeeded()
        let endLabel = 1.0.formatted(.percent.precision(.fractionLength(0)))
        guard indicator.accessibilityValue == endLabel, thumb.frame.minY > startY + indicator.bounds.height / 2,
              let last = host.topVisibleSourceOffset, last > source.length - 2_000,
              host.scroll(toDocumentFraction: 0), host.topVisibleSourceOffset == 0,
              input.bounds.width == width, host.sourceSelection == selection,
              input.isFirstResponder, host.snapshot.matches(source) else { return "FAIL document seek endpoints" }
        return nil
    }
    #if HICKORY_EDITOR_COLLABORATION
    private var roomEndpoint: URL? { roomURL(after: "--room") }

    private func roomURL(after flag: String) -> URL? {
        let args = CommandLine.arguments
        guard let index = args.firstIndex(of: flag), args.indices.contains(index + 1),
              let url = URL(string: args[index + 1]), url.host != nil,
              url.scheme == "ws" || url.scheme == "wss" else { return nil }
        return url
    }

    @MainActor private func verifyRoom(_ endpoint: URL, faultProxy: URL?) async -> String {
        let seed = "one 😀\r\nsecond line\r\n"
        let combined = "!one 😀\r\nsecond line?\r\n"
        let selection = NSRange(location: 1, length: 2)
        let a = preview.editor, b = right.editor
        guard a.window != nil, b.window === a.window, a.becomeFirstResponder(),
              preview.showSelection(selection),
              let roomA = RustEditorRoom(surface: preview, endpoint: endpoint, adoptingSavedSource: preview.snapshot),
              let roomB = RustEditorRoom(surface: right, endpoint: faultProxy ?? endpoint) else { return "FAIL live room mount" }

        func wait(_ condition: () -> Bool) async -> Bool {
            let deadline = ContinuousClock.now.advanced(by: .seconds(faultProxy == nil ? 10 : 25))
            while !condition() {
                guard ContinuousClock.now < deadline, roomA.state != .failed, roomB.state != .failed else { return false }
                try? await Task.sleep(for: .milliseconds(20))
            }
            return true
        }

        a.insertText("blocked")
        b.insertText("blocked")
        guard preview.snapshot.matchesText(seed), right.snapshot.length == 0 else { return "FAIL live room initial write guard" }
        guard await wait({ roomA.state == .synced && roomB.state == .synced }),
              preview.snapshot.matchesText(seed), right.snapshot.matchesText(seed),
              preview.sourceSelection == selection, preview.editor === a,
              b.becomeFirstResponder(), right.showSelection(NSRange(location: seed.utf16.count - 2, length: 0)),
              await wait({ preview.peerCaretOffset(clientID: 2) == seed.utf16.count - 2 }) else {
            return "FAIL live room admission or presence (\(roomA.state), \(roomB.state))"
        }
        if faultProxy == nil {
            roomB.suspend()
        } else {
            do { try Data().write(to: URL.documentsDirectory.appending(path: "room-stall"), options: .atomic) }
            catch { return "FAIL signal live room stall: \(error.localizedDescription)" }
        }
        guard await wait({ roomB.state == .offline }), roomA.state == .synced,
              a.becomeFirstResponder(), preview.showLine(0) else {
            return "FAIL live room fault detection (\(roomA.state), \(roomB.state))"
        }
        a.insertText("!")
        guard b.becomeFirstResponder() else { return "FAIL offline input focus" }
        b.insertText("?")
        guard preview.snapshot.matchesText("!" + seed),
              right.snapshot.matchesText("one 😀\r\nsecond line?\r\n") else { return "FAIL offline editing" }
        if faultProxy == nil {
            roomB.resume()
        } else {
            do { try Data().write(to: URL.documentsDirectory.appending(path: "room-resume"), options: .atomic) }
            catch { return "FAIL release live room stall: \(error.localizedDescription)" }
        }
        func merged(_ expected: String) -> Bool {
            roomA.state == .synced && roomB.state == .synced &&
                preview.snapshot.matchesText(expected) && right.snapshot.matchesText(expected)
        }
        guard await wait({ merged(combined) }), preview.editor === a, right.editor === b,
              b.window === a.window, b.isFirstResponder,
              await wait({
                  preview.view.layoutIfNeeded()
                  return preview.peerCaretOffset(clientID: 2) == combined.utf16.count - 2 &&
                      (preview.peerCaretFrame(clientID: 2)?.height ?? 0) > 0
              }) else { return "FAIL reconnection or revised presence (\(roomA.state), \(roomB.state))" }
        if faultProxy != nil {
            guard let window = a.window, let frame = preview.peerCaretFrame(clientID: 2),
                  let source = preview.snapshot.string(in: 0..<preview.snapshot.length) else {
                return "FAIL recovered room capture state"
            }
            let caret = preview.view.convert(frame, to: window)
            let image = UIGraphicsImageRenderer(bounds: window.bounds).image { _ in
                window.drawHierarchy(in: window.bounds, afterScreenUpdates: true)
            }
            do {
                guard let png = image.pngData() else { return "FAIL encode recovered room viewport" }
                try png.write(to: URL.documentsDirectory.appending(path: "room-merged.png"), options: .atomic)
                let state: [String: Any] = ["source": source, "peerOffset": combined.utf16.count - 2,
                    "caretInWindow": [caret.minX, caret.minY, caret.width, caret.height]]
                try JSONSerialization.data(withJSONObject: state).write(
                    to: URL.documentsDirectory.appending(path: "room-merged.json"), options: .atomic)
            } catch { return "FAIL save recovered room capture: \(error.localizedDescription)" }
        }
        guard let undo = b.undoManager, undo.canUndo else { return "FAIL recovered room Undo registration" }
        undo.undo()
        guard await wait({ merged("!" + seed) }), undo.canRedo else { return "FAIL recovered room actor-local Undo" }
        undo.redo()
        guard await wait({ merged(combined) }) else { return "FAIL recovered room actor-local Redo" }
        await roomB.close()
        guard await wait({ preview.peerCaretOffset(clientID: 2) == nil }) else { return "FAIL live room presence departure" }
        b.insertText("blocked")
        guard right.snapshot.matchesText(combined), roomB.state == .closed else { return "FAIL live room closed write guard" }
        await roomA.close()
        let recovery = faultProxy == nil ? "suspended transport" : "stalled live transport"
        return "PASS mounted iOS WebSocket room, \(recovery), offline edits, actor-local Undo/Redo, relative presence and departure"
    }

    @MainActor private func verifyReplicas() -> String {
        let a = left.editor, b = right.editor
        guard a.window != nil, a.window === b.window, a.becomeFirstResponder() else { return "FAIL mounted replicas" }
        var aUpdates: [Data] = [], bUpdates: [Data] = []
        var remoteChanges = 0
        left.didProduceUpdate = { aUpdates.append($0) }
        right.didProduceUpdate = { bUpdates.append($0) }
        right.didApplyRemote = { _, _ in remoteChanges += 1 }
        let row = "café 😀 original\r\n"
        let chunk = String(repeating: row, count: 230)
        for _ in 0..<3 { a.insertText(chunk) }
        guard aUpdates.count == 3, aUpdates.allSatisfy({ right.applyRemote($0) }),
              left.snapshot.hasSameText(as: right.snapshot), right.snapshot.lineCount == 691,
              b.text.utf16.count <= 8192, bUpdates.isEmpty, remoteChanges == 3 else { return "FAIL replica seed" }
        aUpdates.removeAll()
        var published: Data?
        left.didChangeCaret = { published = $0 }
        guard left.showLine(599), let peer = left.localCaretPosition, published == peer else { return "FAIL local caret publication" }
        let peerOffset = left.sourceSelection.location
        guard right.scroll(toDocumentFraction: Double(peerOffset) / Double(right.snapshot.length)),
              right.showLine(600) else { return "FAIL peer viewport setup" }
        right.setPeerCaret(clientID: 1, relativePosition: peer)
        right.setPeerCaret(clientID: 2, relativePosition: peer)
        right.view.layoutIfNeeded()
        guard right.peerCaretOffset(clientID: 1) == peerOffset, right.peerCaretOffset(clientID: 2) == nil,
              let caretBefore = right.peerCaretFrame(clientID: 1), caretBefore.height > 0 else { return "FAIL mounted peer caret" }
        guard left.showLine(0), a.becomeFirstResponder() else { return "FAIL first peer anchor" }
        let lead = "peer\r\n"
        a.insertText(lead)
        guard let leadingEdit = aUpdates.popLast(), b.becomeFirstResponder(), right.showLine(600) else { return "FAIL first peer edit" }
        b.insertText("local-")
        guard let ownEdit = bUpdates.popLast(), let viewport = right.topVisibleSourceOffset else { return "FAIL second peer edit" }
        let originalSelection = right.sourceSelection.location
        guard left.applyRemote(ownEdit), right.applyRemote(leadingEdit),
              left.snapshot.hasSameText(as: right.snapshot), bUpdates.isEmpty,
              right.sourceSelection.location == originalSelection + lead.utf16.count,
              let moved = right.topVisibleSourceOffset, abs(moved - viewport - lead.utf16.count) <= row.utf16.count,
              b.text.utf16.count <= 8192 else { return "FAIL merged replicas or relative viewport" }
        right.view.layoutIfNeeded()
        guard right.peerCaretOffset(clientID: 1) == peerOffset + lead.utf16.count,
              let caretAfter = right.peerCaretFrame(clientID: 1),
              abs(caretAfter.minY - caretBefore.minY) <= 2 else { return "FAIL translated peer caret" }
        let merged = right.snapshot
        guard let undo = b.undoManager, undo.canUndo else { return "FAIL replica undo registration" }
        undo.undo()
        guard let inverse = bUpdates.popLast(), left.applyRemote(inverse),
              left.snapshot.hasSameText(as: right.snapshot),
              right.snapshot.matchesText(lead + String(repeating: chunk, count: 3)) else { return "FAIL undo kept peer edit" }
        undo.redo()
        guard let replay = bUpdates.popLast(), left.applyRemote(replay),
              left.snapshot.hasSameText(as: merged), right.snapshot.hasSameText(as: merged) else { return "FAIL replica redo" }
        guard a.becomeFirstResponder(), left.showLine(0) else { return "FAIL remote composition preparation" }
        a.insertText("next-")
        guard let pending = aUpdates.popLast(), b.becomeFirstResponder() else { return "FAIL remote composition update" }
        let beforeMark = right.snapshot
        b.setMarkedText("候補", selectedRange: NSRange(location: 2, length: 0))
        right.view.layoutIfNeeded()
        guard b.markedTextRange != nil, right.applyRemote(leadingEdit),
              b.markedTextRange != nil, right.snapshot.matches(beforeMark), right.peerCaretFrame(clientID: 1) == nil,
              remoteChanges == 4 else { return "FAIL duplicate during composition" }
        guard right.applyRemote(pending), b.markedTextRange == nil,
              right.snapshot.hasSameText(as: left.snapshot), bUpdates.isEmpty,
              remoteChanges == 5, b.isFirstResponder else { return "FAIL remote composition isolation" }
        let selection = right.sourceSelection
        guard let translated = right.peerCaretOffset(clientID: 1), right.scroll(toDocumentFraction: 0) else { return "FAIL offscreen setup" }
        right.view.layoutIfNeeded()
        guard right.peerCaretOffset(clientID: 1) == translated, right.peerCaretFrame(clientID: 1) == nil,
              right.scroll(toDocumentFraction: Double(translated) / Double(right.snapshot.length)) else { return "FAIL offscreen peer caret" }
        right.view.layoutIfNeeded()
        guard right.peerCaretFrame(clientID: 1) != nil, right.sourceSelection == selection,
              b.isFirstResponder else { return "FAIL restored peer caret" }
        right.setPeerCaret(clientID: 1, relativePosition: nil)
        right.view.layoutIfNeeded()
        guard right.peerCaretFrame(clientID: 1) == nil, right.peerCaretOffset(clientID: 1) == nil else { return "FAIL peer departure" }
        right.setPeerCaret(clientID: 1, relativePosition: peer)
        right.view.layoutIfNeeded()
        guard right.peerCaretFrame(clientID: 1) != nil, right.peerCaretOffset(clientID: 1) == translated else { return "FAIL peer rejoin" }
        return "PASS mounted iOS Yrs replicas, visible peer cursors, departure and rejoin, relative viewport and selection, local Undo and Redo, and IME isolation"
    }
    #endif
}
