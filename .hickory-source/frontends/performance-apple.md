<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Inspect retained performance profiles on Apple platforms

The View command and Search Everywhere open a SwiftUI popover in the existing
workspace. Read run history separately from a selected report. Retain the
collector's scope, units and counts, and preserve unknown counts in the display.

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

@MainActor struct PerformanceProfilesView: View {
    let workspace: Workspace
    let engine: Engine
    let epoch: UUID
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
        workspace.showPerformance = false
        workspace.currentBuffer?.focusSource?()
    }

    private func select(_ id: String?) {
        reveal = UUID()
        report = nil
        reportNotice = ""
        scopeIndex = 0
        selection = id
    }

    var body: some View {
        VStack(alignment: .leading) {
            HStack {
                Text("Performance profiles").font(.headline)
                Spacer()
                Button("Refresh") { reveal = UUID(); report = nil; revision = UUID() }
                Button("Close", action: close)
            }
            ScrollView {
                LazyVStack(alignment: .leading, spacing: 6) {
                    if selection == nil {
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
        .onDisappear { reveal = UUID() }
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
                let result = try await engine.performanceReport(id: id)
                guard current, !Task.isCancelled, revision == requestRevision, selection == id else { return }
                report = result
                scopeIndex = 0
                reportNotice = ""
            } catch {
                if current, !Task.isCancelled, revision == requestRevision, selection == id { reportNotice = error.localizedDescription }
            }
        }
    }

    @ViewBuilder private func reportContent(_ run: RetainedPerformanceRun) -> some View {
        Text("\(run.status) · \(run.source_state) source").font(.subheadline)
        if run.environment?.stop_requested == true { Text("Collection stopped early.") }
        if let error = run.error { Text(error) }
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
            Text(run.status == "running" ? "Collection is still running. Refresh for the latest report." : "No measured scopes in this profile.")
        }
    }

    private func count(_ value: UInt64?) -> String { value.map { String($0) } ?? "unavailable" }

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

This witness decodes a retained record and uses its mapped line in a cached
editor. It checks that a stale or retired jump preserves the draft and caret.

<ui:copy id="apple-performance-reader-witness">
import XCTest
@testable import HickorySimple

@MainActor final class PerformanceProfilesTests: XCTestCase {
    func testMappedHotspotPreservesEditedSource() async throws {
        let path = "Workload.md", text = "# Workload\nfunc hot() {}\n"
        let hash = nativeSourceHash(text)
        let values: [String: Any] = [
            "id": "saved", "status": "partial", "source_state": "current", "source_changed": false,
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
