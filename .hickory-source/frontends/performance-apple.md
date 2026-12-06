<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Inspect retained performance profiles on Apple platforms

The View command and Search Everywhere open a SwiftUI popover in the existing
workspace. Read run history separately from a selected report. Retain the
collector's scope, units and counts, and preserve unknown counts in the display.

Discover a saved path's available project profilers before launching a capture.
Use the provider's configuration list and argument support. A run returns its
own retained identity. Poll that identity separately from history, and send Stop
only for the selected active native run.

The engine supplies captured source and can map a generated frame to its
authoring document. Check the authoring text, captured hash, editor identity
and navigation intent before revealing a line. A stopped run can still contain
measured scopes. A stale source position leaves the editor and report in place.

<ui:copy id="apple-performance-reader">
import SwiftUI

struct RetainedPerformanceRun: Decodable, Identifiable {
    struct Identity: Decodable {
        let collector: String
        let source_hashes: [String: String]
    }
    struct Frame: Decodable {
        let name: String
        let file: String?
        let line: Int?
    }
    struct Row: Decodable {
        let frame: Frame
        let self_weight: Double
        let inclusive_weight: Double
        let samples: UInt64?
        let total_calls: UInt64?
        let primitive_calls: UInt64?
    }
    struct Scope: Decodable {
        let name: String
        let unit: String
        let aggregation: String
        let measured_weight: Double
        let interval_start: Double
        let interval_end: Double
        let interval_unit: String
        let rows: [Row]
    }
    struct Report: Decodable { let threads: [Scope] }
    struct Mapping: Decodable { let path: String; let line: Int }
    struct Environment: Decodable { let stop_requested: Bool? }

    let id: String
    let status: String
    let mode: String
    let source_state: String
    let source_changed: Bool
    let identity: Identity
    let environment: Environment?
    let report: Report?
    let sources: [String: String]
    let mappings: [String: [String: Mapping]]
    let error: String?

    func target(for frame: Frame) -> PerformanceSource? {
        guard source_state == "current", !source_changed,
              let file = frame.file, let line = frame.line, line > 0 else { return nil }
        let mapping = mappings[file]?[String(line)]
        let path = mapping?.path ?? file
        let authorLine = mapping?.line ?? line
        guard authorLine > 0, let text = sources[path],
              let hash = identity.source_hashes[path], !hash.isEmpty else { return nil }
        return PerformanceSource(path: path, line: authorLine, text: text, hash: hash)
    }
}

struct PerformanceSource: Equatable {
    let path: String
    let line: Int
    let text: String
    let hash: String
}

struct NativePerformanceOption: Decodable {
    let configurations: [String]?
    let accepts_arguments: Bool?

    func launchBody(path: String, label: String, configuration: String?, arguments: String) throws -> [String: Any] {
        var body: [String: Any] = ["action": "run", "path": path, "profile": label]
        if let configuration {
            guard configurations?.contains(configuration) == true else {
                throw EngineError(message: "Choose a build configuration offered by this profiler.")
            }
            body["configuration"] = configuration
        }
        if accepts_arguments == true && !arguments.isEmpty {
            body["arguments"] = arguments.replacingOccurrences(of: "\r\n", with: "\n")
                .replacingOccurrences(of: "\r", with: "\n").components(separatedBy: "\n")
        }
        return body
    }
}

extension Engine {
    func performanceHistory() async throws -> [RetainedPerformanceRun] {
        struct History: Decodable { let runs: [RetainedPerformanceRun] }
        let history: History = try await request("POST", "/api/performance", body: ["action": "list"])
        return history.runs
    }

    func performanceReport(id: String) async throws -> RetainedPerformanceRun {
        let report: RetainedPerformanceRun = try await request("POST", "/api/performance", body: ["action": "get", "id": id])
        guard exactUTF8(id, report.id) else { throw EngineError(message: "The engine returned a different profile.") }
        return report
    }

    func nativeProfilerOptions(path: String) async throws -> [String: NativePerformanceOption] {
        struct Options: Decodable { let profiles: [String: NativePerformanceOption] }
        let options: Options = try await request("POST", "/api/performance", body: ["action": "inspect", "path": path])
        return options.profiles
    }

    func startPerformanceCapture(_ body: [String: Any]) async throws -> String {
        struct Start: Decodable { let id: String }
        let start: Start = try await request("POST", "/api/performance", body: body)
        guard !start.id.isEmpty else { throw EngineError(message: "The engine did not return a profile run.") }
        return start.id
    }

    func stopPerformanceCapture(id: String) async throws {
        struct Stop: Decodable { let id: String; let status: String }
        let stop: Stop = try await request("POST", "/api/performance", body: ["action": "stop", "id": id])
        guard exactUTF8(stop.id, id), stop.status == "stopping" else {
            throw EngineError(message: "The engine did not acknowledge stopping this profile.")
        }
    }
}

@MainActor extension Workspace {
    func revealPerformanceSource(_ target: PerformanceSource, current: @escaping () -> Bool) async throws -> Bool {
        guard current() else { return false }
        let prepared = beginSourceNavigationPreparation()
        guard let file = buffers[target.path]?.file ?? workspaceFile(target.path), !file.dir else { return false }
        let buffer = try await loadBuffer(file)
        guard current(), prepared(), buffers[target.path] === buffer,
              exactUTF8(buffer.text, target.text) else { return false }

        let revision = buffer.sourceEditIdentity
        let selection = buffer.selection
        let hash = await Task.detached { nativeSourceHash(target.text) }.value
        let sourceCurrent = {
            current() && self.buffers[target.path] === buffer &&
                buffer.sourceEditIdentity == revision && buffer.selection == selection &&
                exactUTF8(buffer.text, target.text)
        }
        guard prepared(), sourceCurrent(), hash == target.hash.lowercased(),
              target.line > 0, target.line <= target.text.components(separatedBy: "\n").count else { return false }
        var revealed = false
        await openSemanticLocation(
            SemanticLocation(uri: languageURI(target.path), line: target.line - 1, character: 0),
            allowDirty: true, expectedSource: target.text, isCurrent: sourceCurrent,
            onRevealed: { revealed = true }
        )
        return revealed
    }
}

@MainActor private struct PerformanceCaptureForm: View {
    let workspace: Workspace
    let engine: Engine
    let current: () -> Bool
    let opened: (String) -> Void
    @State var path: String
    @State private var options: [String: NativePerformanceOption] = [:]
    @State private var label = ""
    @State private var configuration = ""
    @State private var arguments = ""
    @State private var busy = false
    @State private var notice = ""

    init(workspace: Workspace, engine: Engine, path: String, current: @escaping () -> Bool, opened: @escaping (String) -> Void) {
        self.workspace = workspace
        self.engine = engine
        self.current = current
        self.opened = opened
        _path = State(initialValue: path)
    }

    private var saved: Bool {
        guard let buffer = workspace.buffers[path] else { return true }
        return !buffer.dirty && !buffer.saving && !buffer.resourceDeleted
    }

    var body: some View {
        VStack(alignment: .leading) {
            TextField("Saved project or file", text: $path)
                .onChange(of: path) { _, _ in
                    options = [:]
                    label = ""
                    configuration = ""
                    arguments = ""
                    notice = ""
                }
            Button("Find project profiles") {
                let requestedPath = path
                perform {
                    let found = try await engine.nativeProfilerOptions(path: requestedPath)
                    guard current(), exactUTF8(path, requestedPath) else { return }
                    options = found
                    label = found.count == 1 ? found.keys.first ?? "" : ""
                    configuration = ""
                    arguments = ""
                    if found.isEmpty { notice = "No project profiling providers are available for this path." }
                }
            }.disabled(path.isEmpty)
            if !options.isEmpty {
                Picker("Profiler", selection: $label) {
                    Text("Choose a profiler").tag("")
                    ForEach(options.keys.sorted(), id: \.self) { name in Text(name).tag(name) }
                }.onChange(of: label) { _, _ in
                    configuration = ""
                    arguments = ""
                }
            }
            if let option = options[label] {
                if let choices = option.configurations, !choices.isEmpty {
                    Picker("Build configuration", selection: $configuration) {
                        Text("Project default").tag("")
                        ForEach(choices, id: \.self) { name in Text(name).tag(name) }
                    }
                }
                if option.accepts_arguments == true {
                    TextField("Arguments (one per line)", text: $arguments, axis: .vertical)
                        .lineLimit(2...5)
                }
                if !saved { Text("Save this project or file before profiling.") }
                Button("Run profiler profile") {
                    perform {
                        guard saved else { throw EngineError(message: "Save this project or file before profiling.") }
                        let body = try option.launchBody(path: path, label: label,
                            configuration: configuration.isEmpty ? nil : configuration, arguments: arguments)
                        let id = try await engine.startPerformanceCapture(body)
                        if current() { opened(id) }
                    }
                }.disabled(!saved)
            }
            if busy { ProgressView("Contacting the profiler…") }
            if !notice.isEmpty { Text(notice) }
        }.disabled(busy)
    }

    private func perform(_ work: @escaping () async throws -> Void) {
        guard current(), !busy else { return }
        busy = true
        notice = ""
        Task {
            defer { if current() { busy = false } }
            do { try await work() } catch {
                if current() { notice = error.localizedDescription }
            }
        }
    }
}

@MainActor struct PerformanceProfilesView: View {
    let workspace: Workspace
    let engine: Engine
    let epoch: UUID
    @State private var captureForm: UUID?
    @State private var stopping = false
    @State private var history: [RetainedPerformanceRun] = []
    @State private var selection: String?
    @State private var report: RetainedPerformanceRun?
    @State private var scopeIndex = 0
    @State private var revision = UUID()
    @State private var reveal = UUID()
    @State private var historyNotice = "Reading profiles…"
    @State private var reportNotice = ""

    private struct ReadKey: Equatable {
        let selection: String?
        let revision: UUID
    }

    private var current: Bool {
        workspace.showPerformance && workspace.sourceNavigationEpoch == epoch &&
            coverageEngineMatches(workspace.engine, engine)
    }

    private func close() {
        reveal = UUID()
        captureForm = nil
        workspace.showPerformance = false
        workspace.currentBuffer?.focusSource?()
    }

    private func select(_ id: String?) {
        reveal = UUID()
        report = nil
        reportNotice = ""
        scopeIndex = 0
        stopping = false
        selection = id
    }

    var body: some View {
        VStack(alignment: .leading) {
            HStack {
                Text("Performance profiles").font(.headline)
                Spacer()
                if captureForm == nil { Button("Refresh") { reveal = UUID(); report = nil; revision = UUID() } }
                Button("Close", action: close)
            }
            ScrollView {
                LazyVStack(alignment: .leading, spacing: 6) {
                    if let form = captureForm {
                        Button("Back to profiles") { captureForm = nil }
                        PerformanceCaptureForm(workspace: workspace, engine: engine,
                            path: workspace.currentBuffer?.file.path ?? ".",
                            current: { current && captureForm == form },
                            opened: { id in
                                captureForm = nil
                                select(id)
                                revision = UUID()
                            }
                        ).id(form)
                    } else if selection == nil {
                        Button("New profile") { captureForm = UUID() }
                        if !historyNotice.isEmpty { Text(historyNotice) }
                        ForEach(history) { run in
                            Button("\(run.identity.collector) · \(run.status) · \(run.source_state) · \(run.id.prefix(8))") {
                                select(run.id)
                            }
                        }
                    } else {
                        Button("Back to profiles") { select(nil) }
                        if !reportNotice.isEmpty { Text(reportNotice) }
                        if let report, report.id == selection {
                            reportContent(report)
                        }
                    }
                }.frame(maxWidth: .infinity, alignment: .leading)
            }.id(selection)
        }
        .padding()
        .frame(idealWidth: 540, idealHeight: 580)
        .onDisappear { reveal = UUID(); captureForm = nil }
        .onKeyPress(.escape) { close(); return .handled }
        .task(id: revision) {
            let requestRevision = revision
            historyNotice = "Reading profiles…"
            do {
                let runs = try await engine.performanceHistory()
                guard current, !Task.isCancelled, revision == requestRevision else { return }
                history = runs
                historyNotice = runs.isEmpty ? "No retained profiles." : ""
            } catch {
                if current, !Task.isCancelled, revision == requestRevision { historyNotice = error.localizedDescription }
            }
        }
        .task(id: ReadKey(selection: selection, revision: revision)) {
            guard let id = selection else { return }
            let requestRevision = revision
            reportNotice = "Reading selected profile…"
            do {
                scopeIndex = 0
                var first = true
                while current, !Task.isCancelled, revision == requestRevision, selection == id {
                    let result = try await engine.performanceReport(id: id)
                    guard current, !Task.isCancelled, revision == requestRevision, selection == id else { return }
                    report = result
                    if first || result.status != "running" { reportNotice = "" }
                    if result.status != "running" {
                        stopping = false
                        break
                    }
                    first = false
                    try await Task.sleep(for: .seconds(2))
                }
            } catch {
                if current, !Task.isCancelled, revision == requestRevision, selection == id { reportNotice = error.localizedDescription }
            }
        }
    }

    @ViewBuilder private func reportContent(_ run: RetainedPerformanceRun) -> some View {
        Text("\(run.status) · \(run.source_state) source").font(.subheadline)
        if run.environment?.stop_requested == true { Text("Collection stopped early.") }
        if let error = run.error { Text(error) }
        if run.mode == "native-profile", run.status == "running" {
            Button(stopping ? "Stopping…" : "Stop collection") { stop(run.id) }.disabled(stopping)
        }
        if let scopes = run.report?.threads, scopes.indices.contains(scopeIndex) {
            let scope = scopes[scopeIndex]
            if scopes.count > 1 {
                Picker("Measured scope", selection: $scopeIndex) {
                    ForEach(scopes.indices, id: \.self) { index in Text(scopes[index].name).tag(index) }
                }.onChange(of: scopeIndex) { _, _ in reveal = UUID() }
            } else {
                Text(scope.name)
            }
            Text("\(scope.measured_weight) \(scope.unit) · \(scope.aggregation)")
            Text("\(scope.interval_start)–\(scope.interval_end) \(scope.interval_unit)").font(.caption)
            ForEach(scope.rows.indices, id: \.self) { index in
                let row = scope.rows[index]
                VStack(alignment: .leading) {
                    Text(row.frame.name)
                    Text("Self \(row.self_weight) · inclusive \(row.inclusive_weight)").font(.caption)
                    Text("Samples \(count(row.samples)) · calls \(count(row.total_calls)) / \(count(row.primitive_calls))").font(.caption)
                    if let target = run.target(for: row.frame) {
                        Button("\(target.path):\(target.line)") { open(target) }
                    } else if let file = row.frame.file {
                        Text(file).font(.caption)
                    }
                }
            }
        } else {
            Text(run.status == "running" ? "Collection is still running." : "No measured scopes in this profile.")
        }
    }

    private func count(_ value: UInt64?) -> String { value.map { String($0) } ?? "unavailable" }

    private func stop(_ id: String) {
        guard current, selection == id, !stopping,
              report?.id == id, report?.mode == "native-profile", report?.status == "running" else { return }
        stopping = true
        Task {
            do { try await engine.stopPerformanceCapture(id: id) }
            catch {
                if current, selection == id, report?.status == "running" {
                    stopping = false
                    reportNotice = error.localizedDescription
                }
            }
        }
    }

    private func open(_ target: PerformanceSource) {
        let ticket = UUID()
        reveal = ticket
        let ownsReveal = { current && reveal == ticket }
        Task {
            do {
                if try await workspace.revealPerformanceSource(target, current: ownsReveal) {
                    if ownsReveal() { close() }
                } else if ownsReveal() {
                    reportNotice = "Source changed or is unavailable. Refresh before navigating."
                }
            } catch {
                if ownsReveal() { reportNotice = error.localizedDescription }
            }
        }
    }
}
</ui:copy>

<ui:file path="apps/apple-simple/Sources/PerformanceProfilesView.swift"><ui:paste select="#apple-performance-reader"/></ui:file>

The request witness checks that a provider controls build configurations and
that multiline argument input preserves literal argument boundaries. The source
witness decodes a retained record and uses its mapped line in a cached
editor. It checks that a stale or retired jump preserves the draft and caret.

<ui:copy id="apple-performance-reader-witness">
import XCTest
@testable import HickorySimple

@MainActor final class PerformanceProfilesTests: XCTestCase {
    func testProfilerRequestPreservesProviderOptionsAndArgumentBoundaries() throws {
        let option = NativePerformanceOption(configurations: ["Debug", "Release"], accepts_arguments: true)
        let body = try option.launchBody(path: "App.csproj", label: ".NET sampling: App.csproj",
            configuration: "Release", arguments: "--scenario\r\nheavy {run}\n\n spaced ")
        XCTAssertEqual(body["path"] as? String, "App.csproj")
        XCTAssertEqual(body["configuration"] as? String, "Release")
        XCTAssertEqual(body["arguments"] as? [String], ["--scenario", "heavy {run}", "", " spaced "])
        XCTAssertThrowsError(try option.launchBody(path: "App.csproj", label: ".NET sampling: App.csproj",
            configuration: "Other", arguments: ""))
        let fixed = NativePerformanceOption(configurations: nil, accepts_arguments: nil)
        let fixedBody = try fixed.launchBody(path: ".", label: "project collector", configuration: nil, arguments: "ignored")
        XCTAssertNil(fixedBody["arguments"])
    }


    func testMappedHotspotPreservesEditedSource() async throws {
        let path = "Workload.md", text = "# Workload\nfunc hot() {}\n"
        let hash = nativeSourceHash(text)
        let values: [String: Any] = [
            "id": "saved", "status": "partial", "mode": "native-profile", "source_state": "current", "source_changed": false,
            "identity": ["collector": "test", "source_hashes": [path: hash]],
            "environment": ["stop_requested": true],
            "sources": [path: text], "mappings": ["app.swift": ["1": ["path": path, "line": 2]]],
        ]
        let run = try JSONDecoder().decode(RetainedPerformanceRun.self, from: JSONSerialization.data(withJSONObject: values))
        let target = try XCTUnwrap(run.target(for: .init(name: "hot", file: "app.swift", line: 1)))
        XCTAssertEqual(target, PerformanceSource(path: path, line: 2, text: text, hash: hash))

        let workspace = Workspace()
        let file = FileNode(name: path, path: path, dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: path, content: text, hash: hash))
        workspace.buffers[path] = buffer
        workspace.showSource(path)
        buffer.selectSourceRange = { range, source in
            guard exactUTF8(buffer.text, source) else { return false }
            buffer.selection = range
            return true
        }
        let revealed = try await workspace.revealPerformanceSource(target) { true }
        XCTAssertTrue(revealed)
        XCTAssertEqual(buffer.selection.location, "# Workload\n".utf16.count)

        buffer.text += "# Unsaved\n"
        buffer.selection = NSRange(location: 0, length: 0)
        let stale = try await workspace.revealPerformanceSource(target) { true }
        XCTAssertFalse(stale)
        let retired = try await workspace.revealPerformanceSource(target) { false }
        XCTAssertFalse(retired)
        XCTAssertTrue(workspace.currentBuffer === buffer)
        XCTAssertEqual(buffer.text, text + "# Unsaved\n")
        XCTAssertEqual(buffer.selection.location, 0)
    }
}
</ui:copy>

<ui:file path="apps/apple-simple/Tests/PerformanceProfilesTests.swift"><ui:paste select="#apple-performance-reader-witness"/></ui:file>
</ui:doc>
