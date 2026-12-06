<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Inspect retained performance profiles on Apple platforms

The View command and Search Everywhere open a SwiftUI popover in the existing
workspace. Read run history separately from a selected report. Retain the
collector's scope, units and counts, and preserve unknown counts in the display.

The project Files action opens capture with its manifest already selected.
When a row also offers package or project actions, use a floating overflow
beside that row. Recheck the current listing and saved editor on selection.

Discover a saved path's available project profilers before launching a capture.
Use the provider's configuration list and argument support. A run returns its
own retained identity. Poll that identity separately from history, and send Stop
only for the selected active run.

The history popover also opens a capture for a running service. Read the host
provider list when opening that form and send an address and, for a timed mode,
a sampling duration. Open the preferred measurement when the report arrives.
The process picker uses the engine's runtime and tool list. Send the selected
process ID and its observed start time with the attach request, then use the
returned run to poll or stop the recording. The visible Stop action and its
handler use the same running-report eligibility, including project, service and
process captures. Show a stop failure only while that run remains selected
and stoppable.

A comparison starts from the displayed scope and asks for a second retained
run and scope. The explicit indices let the engine compare captures with
different thread names. The engine owns compatibility, source identity and
cost deltas. Preserve absent costs as unavailable while paging the results.
Submit a name filter with the scope choice. The request page keeps that filter
when paging and uses a fresh identity when a new filter is submitted.

A heap type row offers graph analysis when the run has a retained .gcdump.
The engine verifies the recording. Keep each request inside its row, and
discard the reply when the row closes, changes mode, or loses its report.
Filter and sort the current scope without changing type names, weights, or
the selection that owns the report.

Open the call tree when the engine advertises it for the report to inspect the original caller
paths and their weights. Requests and branch navigation stay inside the
popover and leave the selected report and editor in place. A verified tree
anchor uses the same captured byte and editor-revision checks as a function
row. Returning to the report retires any pending tree navigation. Qualified
symbols without a usable location can seed the existing workspace member
search, where declarations remain subject to source-current provider reads.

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
        let member_query: String?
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
    struct Report: Decodable { let threads: [Scope]; let format: String? }
    struct Recording: Decodable { let name: String }
    struct Mapping: Decodable { let path: String; let line: Int }
    struct Environment: Decodable { let stop_requested: Bool?; let preferred_scope: Int? }

    let id: String
    let status: String
    let mode: String
    let source_state: String
    let source_changed: Bool
    let call_tree_available: Bool?
    let recording: Recording?
    let identity: Identity
    let environment: Environment?
    let report: Report?
    let sources: [String: String]
    let mappings: [String: [String: Mapping]]
    let error: String?

    var stopLabel: String? {
        guard status == "running" else { return nil }
        switch mode {
        case "native-profile": return "Stop collection"
        case "endpoint-profile": return "Stop service capture"
        case "process-profile": return "Stop process recording"
        default: return nil
        }
    }

    var preferredScope: Int {
        guard let index = environment?.preferred_scope, report?.threads.indices.contains(index) == true else { return 0 }
        return index
    }

    func target(for frame: Frame) -> PerformanceSource? {
        guard let file = frame.file, let line = frame.line, line > 0 else { return nil }
        let mapping = mappings[file]?[String(line)]
        return target(for: PerformanceSourceAnchor(path: mapping?.path ?? file, line: mapping?.line ?? line))
    }

    func target(for anchor: PerformanceSourceAnchor) -> PerformanceSource? {
        guard source_state == "current", !source_changed, anchor.line > 0,
              let text = sources[anchor.path],
              let hash = identity.source_hashes[anchor.path], !hash.isEmpty else { return nil }
        return PerformanceSource(path: anchor.path, line: anchor.line, text: text, hash: hash)
    }
}

struct PerformanceSourceAnchor: Decodable {
    let path: String
    let line: Int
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

struct ServicePerformanceProvider: Decodable {
    struct Profile: Decodable { let id: String; let label: String; let timed: Bool }
    let language: String
    let label: String
    let profiles: [Profile]
}

struct ServicePerformanceOption: Identifiable {
    let language: String
    let provider: String
    let profile: ServicePerformanceProvider.Profile
    var id: String { "\(language):\(profile.id)" }

    func launchBody(address: String, seconds: Int?) throws -> [String: Any] {
        let url = address.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !url.isEmpty else { throw EngineError(message: "Enter a local profiling address.") }
        guard profile.timed ? (seconds.map { (1...30).contains($0) } == true) : seconds == nil else {
            throw EngineError(message: "Choose a sampling duration from 1 to 30 seconds.")
        }
        var body: [String: Any] = ["action": "endpoint-start", "language": language, "profile": profile.id, "url": url]
        if let seconds { body["seconds"] = seconds }
        return body
    }
}

struct ProcessPerformanceMode: Decodable, Identifiable {
    let id: String
    let label: String
    let missing_tools: [String]?
}
struct ProfileProcess: Decodable, Hashable {
    let pid: UInt32
    let name: String
    let start_time: String
}
struct ProcessPerformanceRuntime: Decodable {
    let language: String
    let label: String
    let profiles: [ProcessPerformanceMode]

    func launchBody(mode: ProcessPerformanceMode, process: ProfileProcess) throws -> [String: Any] {
        guard let recipe = profiles.first(where: { $0.id == mode.id }), (recipe.missing_tools ?? []).isEmpty else {
            throw EngineError(message: "The selected process sampler is unavailable.")
        }
        let target: [String: Any] = ["language": language, "pid": process.pid, "start_time": process.start_time]
        return ["action": "attach", "profile": recipe.id, "process": target]
    }
}

struct PerformanceScopeChoice: Hashable {
    let id: String
    let index: Int
    let name: String
    var heapSnapshot = false
}

struct PerformanceComparison: Decodable {
    struct Measurement: Decodable { let self_weight: Double }
    struct Row: Decodable {
        let frame: RetainedPerformanceRun.Frame
        let left: Measurement?
        let right: Measurement?
        let self_delta: Double?
    }

    let left: String
    let right: String
    let left_source_state: String
    let right_source_state: String
    let same_sources: Bool?
    let measurement: String?
    let left_scope: String
    let right_scope: String
    let unit: String
    let rows: [Row]
    let total: Int
    let next: Int?
    let scope: String

    static let pageSize = 100

    static func request(first: PerformanceScopeChoice, second: PerformanceScopeChoice, offset: Int,
                        filter: String = "") throws -> [String: Any] {
        guard !exactUTF8(first.id, second.id), first.index >= 0, second.index >= 0, offset >= 0 else {
            throw EngineError(message: "Choose two distinct runs and their measured scopes.")
        }
        var payload: [String: Any] = ["action": first.heapSnapshot ? "compare-heap" : "compare",
            "id": first.id, "other": second.id, "thread": first.index, "right_thread": second.index,
            "offset": offset, "limit": pageSize]
        let query = filter.trimmingCharacters(in: .whitespacesAndNewlines)
        if !query.isEmpty { payload["comparison_filter"] = query }
        return payload
    }
}

struct RetainedProfileCallTree: Decodable {
    struct Node: Decodable {
        let parent: Int?
        let name: String
        let self_weight: Double
        let inclusive_weight: Double
        let source: PerformanceSourceAnchor?
        let member_query: String?
    }

    let nodes: [Node]
    let truncated: Bool

    func children(of parent: Int?) -> [Int] {
        nodes.indices.filter { nodes[$0].parent == parent }
            .sorted { nodes[$0].inclusive_weight > nodes[$1].inclusive_weight }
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

    func comparePerformanceScopes(
        first: PerformanceScopeChoice, second: PerformanceScopeChoice, offset: Int, filter: String = ""
    ) async throws -> PerformanceComparison {
        let payload = try PerformanceComparison.request(first: first, second: second, offset: offset, filter: filter)
        let result: PerformanceComparison = try await request("POST", "/api/performance", body: payload)
        guard exactUTF8(result.left, first.id), exactUTF8(result.right, second.id),
              exactUTF8(result.left_scope, first.name), exactUTF8(result.right_scope, second.name) else {
            throw EngineError(message: "The engine returned a different comparison. Refresh the retained runs.")
        }
        return result
    }

    func readProfileCallTree(scope: PerformanceScopeChoice) async throws -> (String, RetainedProfileCallTree) {
        struct Reply: Decodable {
            let run: String
            let thread: Int
            let unit: String
            let tree: RetainedProfileCallTree
        }
        let reply: Reply = try await request("POST", "/api/performance",
            body: ["action": "call-tree", "id": scope.id, "thread": scope.index])
        guard exactUTF8(reply.run, scope.id), reply.thread == scope.index,
              reply.tree.nodes.enumerated().allSatisfy({ index, node in
                  node.parent.map { $0 >= 0 && $0 < index } ?? true
              }) else {
            throw EngineError(message: "The engine did not return valid call paths for this scope.")
        }
        return (reply.unit, reply.tree)
    }

    func nativeProfilerOptions(path: String) async throws -> [String: NativePerformanceOption] {
        struct Options: Decodable { let profiles: [String: NativePerformanceOption] }
        let options: Options = try await request("POST", "/api/performance", body: ["action": "inspect", "path": path])
        return options.profiles
    }

    func serviceProfilerOptions() async throws -> [ServicePerformanceOption] {
        struct Options: Decodable { let providers: [ServicePerformanceProvider] }
        let options: Options = try await request("POST", "/api/performance", body: ["action": "endpoint-providers"])
        return options.providers.flatMap { provider in
            provider.profiles.map { ServicePerformanceOption(language: provider.language, provider: provider.label, profile: $0) }
        }
    }

    func processProfilerRuntimes() async throws -> [ProcessPerformanceRuntime] {
        struct Reply: Decodable { let providers: [ProcessPerformanceRuntime] }
        let result: Reply = try await request("POST", "/api/performance", body: ["action": "attach-providers"])
        return result.providers
    }

    func profileProcesses(language: String) async throws -> [ProfileProcess] {
        struct Reply: Decodable { let available: Bool; let processes: [ProfileProcess] }
        let result: Reply = try await request("POST", "/api/performance", body: ["action": "attach-targets", "language": language])
        guard result.available else { throw EngineError(message: "Process discovery is unavailable on the Hickory host.") }
        return result.processes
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

struct PerformancePanelRequest: Identifiable {
    let id = UUID()
    let project: String?
    let epoch: UUID
}

struct ProfileMemberSearch: Identifiable {
    let id = UUID()
    let name: String
    let epoch: UUID
}

@MainActor extension Workspace {
    func searchPerformanceMember(owner: PerformancePanelRequest, name: String) {
        guard performanceRequest?.id == owner.id, owner.epoch == sourceNavigationEpoch, !name.isEmpty else { return }
        profileMemberSearch = ProfileMemberSearch(name: name, epoch: sourceNavigationEpoch)
        performanceRequest = nil
        showEverywhere = true
    }

    func performancePathSaved(_ path: String) -> Bool {
        guard let buffer = buffers[path] else { return true }
        return !buffer.dirty && !buffer.saving && !buffer.resourceDeleted
    }

    @discardableResult
    func openPerformanceProfiles(project: FileNode? = nil) -> Bool {
        guard engine != nil else {
            status = "Connect to a workspace to open performance profiles."
            return false
        }
        if let project {
            guard !project.dir, project.project_profile == true, let listed = workspaceFile(project.path),
                  !listed.dir, listed.project_profile == true, exactUTF8(project.path, listed.path) else {
                status = "The profiling project changed. Refresh the workspace."
                return false
            }
            guard performancePathSaved(project.path) else {
                status = "Save this project before profiling."
                return false
            }
        }
        performanceRequest = PerformancePanelRequest(project: project?.path, epoch: sourceNavigationEpoch)
        return true
    }

    func closePerformanceProfiles() {
        guard performanceRequest != nil else { return }
        performanceRequest = nil
        currentBuffer?.focusSource?()
    }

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
    let discoverOnOpen: Bool
    @State var path: String
    @State private var options: [String: NativePerformanceOption] = [:]
    @State private var label = ""
    @State private var configuration = ""
    @State private var arguments = ""
    @State private var busy = false
    @State private var notice = ""

    init(workspace: Workspace, engine: Engine, path: String, discoverOnOpen: Bool, current: @escaping () -> Bool, opened: @escaping (String) -> Void) {
        self.workspace = workspace
        self.engine = engine
        self.current = current
        self.opened = opened
        self.discoverOnOpen = discoverOnOpen
        _path = State(initialValue: path)
    }

    private var saved: Bool { workspace.performancePathSaved(path) }

    private func discover() {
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
            Button("Find project profiles", action: discover).disabled(path.isEmpty)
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
            .onAppear { if discoverOnOpen { discover() } }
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

@MainActor private struct ServicePerformanceCaptureForm: View {
    let engine: Engine
    let current: () -> Bool
    let opened: (String) -> Void
    @State private var options: [ServicePerformanceOption] = []
    @State private var selected = ""
    @State private var address = ""
    @State private var duration = "5"
    @State private var busy = false
    @State private var notice = "Reading service profiles…"

    var body: some View {
        VStack(alignment: .leading) {
            TextField("Local profiling address", text: $address, prompt: Text("http://127.0.0.1:6060"))
                .autocorrectionDisabled()
            if !options.isEmpty {
                Picker("Service profile", selection: $selected) {
                    ForEach(options) { option in Text("\(option.provider) · \(option.profile.label)").tag(option.id) }
                }
            }
            if let option = options.first(where: { $0.id == selected }) {
                let seconds = option.profile.timed ? Int(duration) : nil
                if option.profile.timed { TextField("Sampling seconds (1–30)", text: $duration) }
                Button("Capture service profile") {
                    guard current(), !busy else { return }
                    busy = true
                    notice = ""
                    Task {
                        defer { if current() { busy = false } }
                        do {
                            let body = try option.launchBody(address: address, seconds: seconds)
                            let id = try await engine.startPerformanceCapture(body)
                            if current() { opened(id) }
                        } catch {
                            if current() { notice = error.localizedDescription }
                        }
                    }
                }.disabled(address.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty ||
                    (option.profile.timed && seconds.map { (1...30).contains($0) } != true))
            }
            if busy { ProgressView("Starting service capture…") }
            if !notice.isEmpty { Text(notice) }
        }
        .disabled(busy)
        .task {
            do {
                let found = try await engine.serviceProfilerOptions()
                guard current(), !Task.isCancelled else { return }
                options = found
                selected = found.first?.id ?? ""
                notice = found.isEmpty ? "Service profiles are unavailable on this host." : ""
            } catch {
                if current(), !Task.isCancelled { notice = error.localizedDescription }
            }
        }
    }
}

@MainActor private struct ProcessPerformanceCaptureForm: View {
    let engine: Engine
    let current: () -> Bool
    let opened: (String) -> Void
    @State private var runtimes: [ProcessPerformanceRuntime] = []
    @State private var language = ""
    @State private var modeID = ""
    @State private var processes: [ProfileProcess] = []
    @State private var process: ProfileProcess?
    @State private var busy = false
    @State private var notice = ""

    private func clearTargets() {
        modeID = ""
        processes = []
        process = nil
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

    private func refreshTools() {
        perform {
            let found = try await engine.processProfilerRuntimes()
            guard current() else { return }
            runtimes = found
            if !found.contains(where: { $0.language == language }) {
                language = found.first?.language ?? ""
                clearTargets()
                modeID = found.first?.profiles.first?.id ?? ""
            } else if let runtime = found.first(where: { $0.language == language }),
                      !runtime.profiles.contains(where: { $0.id == modeID }) {
                modeID = runtime.profiles.first?.id ?? ""
            }
            if found.isEmpty { notice = "Process profiling is unavailable on the Hickory host." }
        }
    }

    var body: some View {
        VStack(alignment: .leading) {
            if !runtimes.isEmpty {
                Picker("Runtime", selection: $language) {
                    ForEach(runtimes, id: \.language) { runtime in Text(runtime.label).tag(runtime.language) }
                }.onChange(of: language) { _, value in
                    clearTargets()
                    modeID = runtimes.first(where: { $0.language == value })?.profiles.first?.id ?? ""
                }
            }
            if let runtime = runtimes.first(where: { $0.language == language }) {
                if runtime.profiles.count > 1 {
                    Picker("Sampling mode", selection: $modeID) {
                        ForEach(runtime.profiles) { mode in Text(mode.label).tag(mode.id) }
                    }
                }
                Button("Find running processes") {
                    perform {
                        processes = []
                        process = nil
                        let found = try await engine.profileProcesses(language: runtime.language)
                        guard current(), language == runtime.language else { return }
                        processes = found
                        if found.isEmpty { notice = "No running \(runtime.label) processes were found." }
                    }
                }
                if !processes.isEmpty {
                    Picker("Running process", selection: $process) {
                        Text("Choose process").tag(nil as ProfileProcess?)
                        ForEach(processes, id: \.self) { target in
                            Text("\(target.name) · PID \(target.pid)").tag(Optional(target))
                        }
                    }
                }
                if let mode = runtime.profiles.first(where: { $0.id == modeID }) ?? runtime.profiles.first {
                    let missing = mode.missing_tools ?? []
                    if !missing.isEmpty {
                        Text("Add these profiling tools to the Hickory host PATH: \(missing.joined(separator: ", "))")
                    }
                    Button("Start process recording") {
                        guard let process else { return }
                        perform {
                            let body = try runtime.launchBody(mode: mode, process: process)
                            let id = try await engine.startPerformanceCapture(body)
                            if current() { opened(id) }
                        }
                    }.disabled(process == nil || !missing.isEmpty)
                }
            }
            Button("Check profiling tools again", action: refreshTools)
            if busy { ProgressView("Contacting the profiler…") }
            if !notice.isEmpty { Text(notice) }
        }.disabled(busy).onAppear(perform: refreshTools)
    }
}

private enum PerformanceCaptureKind { case project, service, process }

@MainActor private struct PerformanceComparisonView: View {
    let engine: Engine
    let first: PerformanceScopeChoice
    let runs: [RetainedPerformanceRun]
    let current: () -> Bool
    let close: () -> Void
    @State private var secondID: String?
    @State private var secondIndex: Int?
    @State private var scopes: [RetainedPerformanceRun.Scope] = []
    @State private var scopeOwner: String?
    @State private var query = ""
    @State private var request: Page?
    @State private var displayed: (Page, PerformanceComparison)?
    @State private var notice = ""

    private struct Page: Equatable {
        let scope: PerformanceScopeChoice
        let offset: Int
        let filter: String
        private let ticket = UUID()

        init(scope: PerformanceScopeChoice, offset: Int, filter: String) {
            self.scope = scope
            self.offset = offset
            self.filter = filter
        }
    }

    private var candidates: [RetainedPerformanceRun] {
        runs.filter { $0.id != first.id && $0.report?.threads.isEmpty == false &&
            (!first.heapSnapshot || $0.report?.format == "dotnet-heapstat") }
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            Text("First scope: \(first.name) · \(first.id.prefix(8))")
            Button("Back to profile", action: close)
            if candidates.isEmpty {
                Text("No other measured runs. Refresh profiles to check for new captures.")
            } else {
                Picker("Second run", selection: $secondID) {
                    Text("Choose a run").tag(nil as String?)
                    ForEach(candidates) { run in
                        Text("\(run.identity.collector) · \(run.source_state) · \(run.id.prefix(8))").tag(Optional(run.id))
                    }
                }.onChange(of: secondID) { _, _ in clearScope() }
                if let secondID, secondID == scopeOwner, !scopes.isEmpty {
                    Picker("Second measured scope", selection: $secondIndex) {
                        Text("Choose a scope").tag(nil as Int?)
                        ForEach(scopes.indices, id: \.self) { index in
                            Text(scopes[index].name).tag(Optional(index))
                        }
                    }.onChange(of: secondIndex) { _, _ in request = nil; displayed = nil; notice = "" }
                    if let index = secondIndex, scopes.indices.contains(index) {
                        TextField(first.heapSnapshot ? "Filter compared types" : "Filter compared functions", text: $query)
                        Button(first.heapSnapshot ? "Compare snapshots" : "Compare scope costs") {
                            request = Page(scope: .init(id: secondID, index: index, name: scopes[index].name),
                                offset: 0, filter: query.trimmingCharacters(in: .whitespacesAndNewlines))
                        }
                    }
                }
            }
            if !notice.isEmpty { Text(notice) }
            if let page = request, let (owner, result) = displayed, page == owner,
               secondID == page.scope.id, secondIndex == page.scope.index {
                resultContent(result, page: page)
            }
        }
        .task(id: secondID) { await readScopes() }
        .task(id: request) { await compare() }
    }

    private func clearScope() {
        secondIndex = nil
        scopeOwner = nil
        scopes = []
        query = ""
        request = nil
        displayed = nil
        notice = ""
    }

    private func readScopes() async {
        guard let id = secondID, current() else { return }
        notice = "Reading the second profile…"
        do {
            let report = try await engine.performanceReport(id: id)
            guard current(), !Task.isCancelled, secondID == id else { return }
            scopes = report.report?.threads ?? []
            scopeOwner = id
            notice = scopes.isEmpty ? "No measured scopes in the second profile." : ""
        } catch {
            if current(), !Task.isCancelled, secondID == id { notice = error.localizedDescription }
        }
    }

    private func compare() async {
        guard let page = request, current() else { return }
        notice = "Comparing profiles…"
        do {
            let result = try await engine.comparePerformanceScopes(first: first, second: page.scope,
                offset: page.offset, filter: page.filter)
            guard current(), !Task.isCancelled, request == page else { return }
            displayed = (page, result)
            notice = ""
        } catch {
            if current(), !Task.isCancelled, request == page { notice = error.localizedDescription }
        }
    }

    @ViewBuilder private func resultContent(_ result: PerformanceComparison, page: Page) -> some View {
        Text("\(result.left_scope) (\(result.left_source_state)) → \(result.right_scope) (\(result.right_source_state))")
        if result.measurement == "heap-snapshot" {
            Text("Same process instance")
        } else if let sameSources = result.same_sources {
            Text(sameSources ? "Same source revision" : "Different source revisions")
        }
        Text(result.scope).font(.caption)
        if !page.filter.isEmpty {
            Text(result.rows.isEmpty ? "No matches for “\(page.filter)”" : "Matches for “\(page.filter)”")
        }
        if !result.rows.isEmpty {
            Text("Showing \(page.offset + 1)–\(page.offset + result.rows.count) of \(result.total)")
        }
        HStack {
            Button("Previous page") {
                request = Page(scope: page.scope, offset: max(0, page.offset - PerformanceComparison.pageSize), filter: page.filter)
            }.disabled(page.offset == 0)
            Button("Next page") {
                if let next = result.next { request = Page(scope: page.scope, offset: next, filter: page.filter) }
            }.disabled(result.next == nil)
        }
        ForEach(result.rows.indices, id: \.self) { index in
            let row = result.rows[index]
            VStack(alignment: .leading) {
                Text(row.frame.name)
                let label = result.measurement == "heap-snapshot" ? "Change" : "Self cost"
                Text("\(label) (\(result.unit)): \(cost(row.left?.self_weight)) → \(cost(row.right?.self_weight)) · change \(cost(row.self_delta))")
                    .font(.caption)
            }
        }
    }

    private func cost(_ value: Double?) -> String { value.map { String($0) } ?? "unavailable" }
}

private enum HeapDetail: String, CaseIterable {
    case paths = "heap-paths"
    case retained = "heap-retained-size"

    var label: String { self == .paths ? "Paths to GC roots" : "Retained size" }
}

private struct HeapDetailResult: Decodable {
    let run: String
    let type: String
    let paths: [[String]]?
    let truncated: Bool?
    let instances: UInt64?
    let shallow_bytes: UInt64?
    let retained_bytes: UInt64?
}

@MainActor private struct HeapDetailView: View {
    let engine: Engine
    let run: String
    let type: String
    let current: () -> Bool
    @State private var detail: HeapDetail?
    @State private var loaded: (HeapDetail, HeapDetailResult)?
    @State private var error: String?

    var body: some View {
        Menu("Inspect heap type") {
            ForEach(HeapDetail.allCases, id: \.self) { mode in
                Button(mode.label) {
                    detail = mode
                    loaded = nil
                    error = nil
                }.disabled(detail == mode)
            }
        }.task(id: detail) { await load() }
        if let detail {
            Button("Hide heap details") {
                self.detail = nil
                loaded = nil
                error = nil
            }
            if let error {
                Text(error)
            } else if let (mode, result) = loaded, mode == detail {
                if let paths = result.paths, mode == .paths {
                    if paths.isEmpty { Text("No paths found in the recorded graph.") }
                    ForEach(paths.indices, id: \.self) { index in
                        Text(paths[index].joined(separator: " → "))
                    }
                    if result.truncated == true { Text("Search reached its path or traversal limit.") }
                } else if let instances = result.instances, let shallow = result.shallow_bytes,
                          let retained = result.retained_bytes {
                    Text("\(instances.formatted()) reachable instances · \(shallow.formatted()) shallow bytes · \(retained.formatted()) retained bytes")
                }
            } else {
                ProgressView(detail.label)
            }
        }
    }

    private func load() async {
        guard let mode = detail, current() else { return }
        do {
            let result: HeapDetailResult = try await engine.request("POST", "/api/performance",
                body: ["action": mode.rawValue, "id": run, "object_type": type])
            guard current(), !Task.isCancelled, detail == mode else { return }
            guard exactUTF8(result.run, run), exactUTF8(result.type, type),
                  mode == .paths ? result.paths != nil : (result.instances != nil &&
                    result.shallow_bytes != nil && result.retained_bytes != nil) else {
                throw EngineError(message: "The engine returned different heap details.")
            }
            loaded = (mode, result)
        } catch {
            if current(), !Task.isCancelled, detail == mode { self.error = error.localizedDescription }
        }
    }
}

@MainActor private struct ProfileCallTreeView: View {
    let engine: Engine
    let scope: PerformanceScopeChoice
    let current: () -> Bool
    let close: () -> Void
    let target: (PerformanceSourceAnchor) -> PerformanceSource?
    let reveal: (PerformanceSource) -> Void
    let retireReveal: () -> Void
    let revealNotice: String
    let searchMember: (String) -> Void
    @State private var tree: RetainedProfileCallTree?
    @State private var unit = ""
    @State private var path: [Int] = []
    @State private var limit = 100
    @State private var notice = "Reading call paths…"

    var body: some View {
        LazyVStack(alignment: .leading, spacing: 6) {
            Button("Back to profile", action: close)
            Text("Call tree · \(scope.name)").font(.headline)
            if !notice.isEmpty { Text(notice) }
            if !revealNotice.isEmpty { Text(revealNotice) }
            if let tree {
                if !path.isEmpty {
                    Text(path.map { tree.nodes[$0].name }.joined(separator: " → "))
                    HStack {
                        Button("All calls") { follow([]) }
                        Button("Parent call") { follow(Array(path.dropLast())) }
                    }
                }
                if tree.truncated { Text("Some branches exceed the call tree limit.") }
                let children = tree.children(of: path.last)
                let parents = Set(tree.nodes.compactMap(\.parent))
                if children.isEmpty { Text("No recorded child paths.") }
                ForEach(Array(children.prefix(limit)), id: \.self) { index in
                    let node = tree.nodes[index]
                    VStack(alignment: .leading) {
                        if parents.contains(index) {
                            Button(node.name) { follow(path + [index]) }
                        } else {
                            Text(node.name)
                        }
                        Text("Self \(node.self_weight) · inclusive \(node.inclusive_weight) \(unit)").font(.caption)
                        if let anchor = node.source, let destination = target(anchor) {
                            Button("Open source · \(destination.path):\(destination.line)") { reveal(destination) }
                        } else if let name = node.member_query {
                            Button("Search workspace for \(name)") { if current() { searchMember(name) } }
                        }
                    }
                }
                if children.count > limit { Button("Show more call paths") { limit += 100 } }
            }
        }
        .task(id: scope) {
            do {
                let result = try await engine.readProfileCallTree(scope: scope)
                guard current(), !Task.isCancelled else { return }
                unit = result.0
                tree = result.1
                notice = ""
            } catch {
                if current(), !Task.isCancelled { notice = error.localizedDescription }
            }
        }
    }

    private func follow(_ next: [Int]) {
        retireReveal()
        path = next
        limit = 100
    }
}

@MainActor struct PerformanceProfilesView: View {
    let workspace: Workspace
    let engine: Engine
    let request: PerformancePanelRequest
    @State private var captureForm: UUID?
    @State private var captureKind = PerformanceCaptureKind.project
    @State private var comparison: PerformanceScopeChoice?
    @State private var callTreeScope: PerformanceScopeChoice?
    @State private var stopping = false
    @State private var history: [RetainedPerformanceRun] = []
    @State private var selection: String?
    @State private var report: RetainedPerformanceRun?
    @State private var scopeIndex = 0
    @State private var heapQuery = ""
    @State private var heapOrder = HeapOrder.largest
    @State private var revision = UUID()
    @State private var reveal = UUID()
    @State private var historyNotice = "Reading profiles…"
    @State private var reportNotice = ""

    init(workspace: Workspace, engine: Engine, request: PerformancePanelRequest) {
        self.workspace = workspace
        self.engine = engine
        self.request = request
        _captureForm = State(initialValue: request.project == nil ? nil : UUID())
    }

    private enum HeapOrder: String, CaseIterable {
        case largest = "Largest first"
        case smallest = "Smallest first"
        case name = "Object type"
    }

    private func heapIndices(_ rows: [RetainedPerformanceRun.Row]) -> [Int] {
        let query = heapQuery.trimmingCharacters(in: .whitespacesAndNewlines)
        let indices = rows.indices.filter { query.isEmpty || rows[$0].frame.name.range(of: query, options: .caseInsensitive) != nil }
        switch heapOrder {
        case .largest:
            return indices
        case .smallest:
            return indices.sorted { rows[$0].self_weight < rows[$1].self_weight }
        case .name:
            return indices.sorted { rows[$0].frame.name.localizedStandardCompare(rows[$1].frame.name) == .orderedAscending }
        }
    }

    private struct ReadKey: Equatable {
        let selection: String?
        let revision: UUID
    }

    private var current: Bool {
        workspace.performanceRequest?.id == request.id && workspace.sourceNavigationEpoch == request.epoch &&
            coverageEngineMatches(workspace.engine, engine)
    }

    private func close() {
        reveal = UUID()
        captureForm = nil
        comparison = nil
        callTreeScope = nil
        if workspace.performanceRequest?.id == request.id { workspace.closePerformanceProfiles() }
    }

    private func showStartedCapture(_ id: String) {
        captureForm = nil
        select(id)
        revision = UUID()
    }

    private func select(_ id: String?) {
        reveal = UUID()
        comparison = nil
        callTreeScope = nil
        report = nil
        reportNotice = ""
        scopeIndex = 0
        heapQuery = ""
        heapOrder = .largest
        stopping = false
        selection = id
    }

    var body: some View {
        VStack(alignment: .leading) {
            HStack {
                Text("Performance profiles").font(.headline)
                Spacer()
                if captureForm == nil && comparison == nil && callTreeScope == nil {
                    Button("Refresh") { reveal = UUID(); report = nil; revision = UUID() }
                }
                Button("Close", action: close)
            }
            ScrollView {
                LazyVStack(alignment: .leading, spacing: 6) {
                    if let viewed = callTreeScope {
                        ProfileCallTreeView(engine: engine, scope: viewed,
                            current: { current && callTreeScope == viewed },
                            close: { reveal = UUID(); callTreeScope = nil },
                            target: { anchor in
                                guard report?.id == viewed.id else { return nil }
                                return report?.target(for: anchor)
                            },
                            reveal: open, retireReveal: { reveal = UUID(); reportNotice = "" }, revealNotice: reportNotice,
                            searchMember: searchMember)
                            .id(viewed)
                    } else if let first = comparison {
                        PerformanceComparisonView(engine: engine, first: first, runs: history,
                            current: { current && comparison == first }, close: { comparison = nil })
                            .id(first.id)
                    } else if let form = captureForm {
                        Button("Back to profiles") { captureForm = nil }
                        switch captureKind {
                        case .service:
                            ServicePerformanceCaptureForm(engine: engine,
                                current: { current && captureForm == form },
                                opened: showStartedCapture).id(form)
                        case .process:
                            ProcessPerformanceCaptureForm(engine: engine,
                                current: { current && captureForm == form },
                                opened: showStartedCapture).id(form)
                        case .project:
                            PerformanceCaptureForm(workspace: workspace, engine: engine,
                                path: request.project ?? workspace.currentBuffer?.file.path ?? ".",
                                discoverOnOpen: request.project != nil,
                                current: { current && captureForm == form },
                                opened: showStartedCapture).id(form)
                        }
                    } else if selection == nil {
                        Button("New profile") { captureKind = .project; captureForm = UUID() }
                        Button("Profile running service") { captureKind = .service; captureForm = UUID() }
                        Button("Profile running process") { captureKind = .process; captureForm = UUID() }
                        if !historyNotice.isEmpty { Text(historyNotice) }
                        ForEach(history) { run in
                            Button("\(run.identity.collector) · \(run.status) · \(run.source_state) · \(run.id.prefix(8))") {
                                select(run.id)
                            }
                        }
                    } else {
                        Button("Back to profiles") { select(nil); revision = UUID() }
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
        .onDisappear { reveal = UUID(); captureForm = nil; comparison = nil; callTreeScope = nil }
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
                    if first || report?.report == nil { scopeIndex = result.preferredScope }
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
        if let label = run.stopLabel {
            Button(stopping ? "Stopping…" : label) {
                stop(run.id)
            }.disabled(stopping)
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
            if run.call_tree_available == true {
                Button("Show call tree") {
                    reveal = UUID()
                    callTreeScope = .init(id: run.id, index: scopeIndex, name: scope.name)
                }
            }
            Button("Compare with another run") {
                reveal = UUID()
                comparison = .init(id: run.id, index: scopeIndex, name: scope.name,
                    heapSnapshot: run.report?.format == "dotnet-heapstat")
            }
            Text("\(scope.measured_weight) \(scope.unit) · \(scope.aggregation)")
            Text("\(scope.interval_start)–\(scope.interval_end) \(scope.interval_unit)").font(.caption)
            let heap = run.report?.format == "dotnet-heapstat"
            let visible = heap ? heapIndices(scope.rows) : Array(scope.rows.indices)
            if heap {
                TextField("Filter object types", text: $heapQuery)
                Picker("Sort object types", selection: $heapOrder) {
                    ForEach(HeapOrder.allCases, id: \.self) { order in Text(order.rawValue).tag(order) }
                }
                if visible.isEmpty && !scope.rows.isEmpty { Text("No matching object types.") }
            }
            ForEach(visible, id: \.self) { index in
                let row = scope.rows[index]
                VStack(alignment: .leading) {
                    Text(row.frame.name)
                    if run.report?.format == "dotnet-heapstat" {
                        Text("\(row.self_weight.formatted()) \(scope.unit)").font(.caption)
                        if run.recording?.name.hasSuffix(".gcdump") == true {
                            HeapDetailView(engine: engine, run: run.id, type: row.frame.name,
                                current: { current && selection == run.id }).id(run.id + ":" + row.frame.name)
                        }
                    } else {
                        Text("Self \(row.self_weight) · inclusive \(row.inclusive_weight)").font(.caption)
                        Text("Samples \(count(row.samples)) · calls \(count(row.total_calls)) / \(count(row.primitive_calls))").font(.caption)
                    }
                    if let target = run.target(for: row.frame) {
                        Button("\(target.path):\(target.line)") { open(target) }
                    } else {
                        if let file = row.frame.file { Text(file).font(.caption) }
                        if let name = row.member_query {
                            Button("Search workspace for \(name)") { searchMember(name) }
                        }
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
              report?.id == id, report?.stopLabel != nil else { return }
        stopping = true
        Task {
            do { try await engine.stopPerformanceCapture(id: id) }
            catch {
                if current, selection == id {
                    stopping = false
                    if report?.id == id, report?.stopLabel != nil {
                        reportNotice = error.localizedDescription
                    }
                }
            }
        }
    }

    private func searchMember(_ name: String) {
        guard current else { return }
        reveal = UUID()
        workspace.searchPerformanceMember(owner: request, name: name)
    }

    private func open(_ target: PerformanceSource) {
        reportNotice = ""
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

The file-action witness checks the decoded manifest capability, preserves the
current editor, and refuses a dirty or retired manifest. The request witness checks that a provider controls build configurations and
that multiline argument input preserves literal argument boundaries. The source
witness decodes a retained record and uses its mapped line in a cached
editor. It checks that a stale or retired jump preserves the draft and caret.

<ui:copy id="apple-performance-reader-witness">
import XCTest
@testable import HickorySimple

@MainActor final class PerformanceProfilesTests: XCTestCase {
    func testStopAvailableForRunningProjectServiceAndProcessReports() throws {
        func report(_ mode: String, _ status: String) throws -> RetainedPerformanceRun {
            let wire = """
            {"id":"run","mode":"\(mode)","status":"\(status)","source_state":"unknown","source_changed":false,
             "identity":{"collector":"example","source_hashes":{}},"sources":{},"mappings":{}}
            """
            return try JSONDecoder().decode(RetainedPerformanceRun.self, from: Data(wire.utf8))
        }
        XCTAssertEqual(try report("native-profile", "running").stopLabel, "Stop collection")
        XCTAssertEqual(try report("endpoint-profile", "running").stopLabel, "Stop service capture")
        XCTAssertEqual(try report("process-profile", "running").stopLabel, "Stop process recording")
        XCTAssertNil(try report("process-profile", "completed").stopLabel)
        XCTAssertNil(try report("endpoint-profile", "partial").stopLabel)
        XCTAssertNil(try report("import", "running").stopLabel)
    }

    func testProcessProfileUsesObservedProcessIdentity() throws {
        let source = """
        {"language":"java","label":"Java","profiles":[{"id":"cpu","label":"CPU samples","missing_tools":["jcmd"]},{"id":"allocation","label":"Allocation samples","missing_tools":[]}]}
        """
        let runtime = try JSONDecoder().decode(ProcessPerformanceRuntime.self, from: Data(source.utf8))
        let process = ProfileProcess(pid: 42, name: "java", start_time: "observed-start")
        XCTAssertThrowsError(try runtime.launchBody(mode: runtime.profiles[0], process: process))
        let body = try runtime.launchBody(mode: runtime.profiles[1], process: process)
        XCTAssertEqual(body["action"] as? String, "attach")
        XCTAssertEqual(body["profile"] as? String, "allocation")
        let target = try XCTUnwrap(body["process"] as? [String: Any])
        XCTAssertEqual(target["language"] as? String, "java")
        XCTAssertEqual(target["pid"] as? UInt32, 42)
        XCTAssertEqual(target["start_time"] as? String, "observed-start")
    }

    func testServiceProfileUsesProviderModeAndDuration() throws {
        let source = """
        {"language":"go","label":"Go pprof","profiles":[{"id":"mutex","label":"Mutex contention","timed":true},{"id":"heap","label":"Heap snapshot","timed":false}]}
        """
        let provider = try JSONDecoder().decode(ServicePerformanceProvider.self, from: Data(source.utf8))
        let address = "http://127.0.0.1:6060"
        let timed = ServicePerformanceOption(language: provider.language, provider: provider.label, profile: provider.profiles[0])
        let body = try timed.launchBody(address: address, seconds: 7)
        XCTAssertEqual(body["action"] as? String, "endpoint-start")
        XCTAssertEqual(body["language"] as? String, "go")
        XCTAssertEqual(body["profile"] as? String, "mutex")
        XCTAssertEqual(body["url"] as? String, address)
        XCTAssertEqual(body["seconds"] as? Int, 7)
        XCTAssertThrowsError(try timed.launchBody(address: address, seconds: 31))

        let snapshot = ServicePerformanceOption(language: provider.language, provider: provider.label, profile: provider.profiles[1])
        XCTAssertNil(try snapshot.launchBody(address: address, seconds: nil)["seconds"])
    }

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


    func testComparisonContractPreservesScopeIndicesAndMissingCosts() throws {
        let first = PerformanceScopeChoice(id: "first", index: 1, name: "first thread")
        let second = PerformanceScopeChoice(id: "second", index: 3, name: "second thread")
        let request = try PerformanceComparison.request(first: first, second: second, offset: 100)
        XCTAssertEqual(request["thread"] as? Int, 1)
        XCTAssertEqual(request["right_thread"] as? Int, 3)
        XCTAssertEqual(request["offset"] as? Int, 100)
        XCTAssertNil(request["comparison_filter"])
        let filtered = try PerformanceComparison.request(first: first, second: second, offset: 100, filter: " Heap.Buffer ")
        XCTAssertEqual(filtered["comparison_filter"] as? String, "Heap.Buffer")
        XCTAssertEqual(filtered["offset"] as? Int, 100)
        XCTAssertThrowsError(try PerformanceComparison.request(first: first, second: first, offset: 0))

        let wire = """
        {"left":"first","right":"second","left_source_state":"historical","right_source_state":"current",
         "same_sources":false,"left_scope":"first thread","right_scope":"second thread","unit":"seconds",
         "total":102,"next":null,"scope":"retained comparison",
         "rows":[{"frame":{"name":"hot"},"left":{"self_weight":1.0},"right":{"self_weight":0.5},"self_delta":-0.5},
                 {"frame":{"name":"removed"},"left":{"self_weight":0.0},"right":null,"self_delta":null}]}
        """
        let result = try JSONDecoder().decode(PerformanceComparison.self, from: Data(wire.utf8))
        XCTAssertEqual(result.same_sources, false)
        XCTAssertEqual(result.rows[0].self_delta, -0.5)
        XCTAssertEqual(result.rows[1].left?.self_weight, 0)
        XCTAssertNil(result.rows[1].right)
        XCTAssertNil(result.rows[1].self_delta)
        XCTAssertNil(result.next)
    }

    func testFilesProfileActionRequiresCurrentSavedManifest() throws {
        let workspace = Workspace()
        workspace.engine = try Engine(address: "http://127.0.0.1:1")
        let manifest = try JSONDecoder().decode(FileNode.self, from: Data("""
        {"name":"package.json","path":"package.json","dir":false,"project_packages":true,"project_profile":true}
        """.utf8))
        workspace.rootFiles = [manifest]
        let source = FileNode(name: "Workload.md", path: "Workload.md", dir: false)
        let author = DocumentBuffer(file: source, text: FileText(path: source.path, content: "# Workload", hash: "base"))
        workspace.buffers[source.path] = author
        workspace.showSource(source.path)

        XCTAssertTrue(workspace.openPerformanceProfiles(project: manifest))
        XCTAssertEqual(workspace.performanceRequest?.project, manifest.path)
        XCTAssertTrue(workspace.currentBuffer === author)
        workspace.closePerformanceProfiles()

        let editor = DocumentBuffer(file: manifest, text: FileText(path: manifest.path, content: "{}", hash: "base"))
        workspace.buffers[manifest.path] = editor
        editor.text = "{\"main\":\"other.js\"}"
        XCTAssertFalse(workspace.openPerformanceProfiles(project: manifest))
        XCTAssertNil(workspace.performanceRequest)

        workspace.rootFiles = []
        XCTAssertFalse(workspace.openPerformanceProfiles(project: manifest))
        XCTAssertNil(workspace.performanceRequest)
    }

    func testCallTreeKeepsRecursivePathsSeparate() throws {
        let wire = """
        {"truncated":false,"nodes":[
           {"parent":null,"name":"first","self_weight":0,"inclusive_weight":5},
           {"parent":0,"name":"hot","self_weight":3,"inclusive_weight":5},
           {"parent":1,"name":"hot","self_weight":2,"inclusive_weight":2,"source":{"path":"Workload.md","line":2}},
           {"parent":null,"name":"second","self_weight":0,"inclusive_weight":7},
           {"parent":3,"name":"hot","self_weight":7,"inclusive_weight":7}
        ]}
        """
        let tree = try JSONDecoder().decode(RetainedProfileCallTree.self, from: Data(wire.utf8))
        XCTAssertEqual(tree.children(of: nil), [3, 0])
        XCTAssertEqual(tree.children(of: 0), [1])
        XCTAssertEqual(tree.children(of: 1), [2])
        XCTAssertEqual(tree.children(of: 3), [4])
        XCTAssertEqual(tree.nodes[1].self_weight, 3)
        XCTAssertEqual(tree.nodes[2].self_weight, 2)
        XCTAssertEqual(tree.nodes[2].source?.path, "Workload.md")
        XCTAssertEqual(tree.nodes[2].source?.line, 2)
        XCTAssertEqual(tree.nodes[4].self_weight, 7)
    }

    func testMemberSuggestionEntersSearchAndRetiresProfile() throws {
        let workspace = Workspace()
        workspace.engine = try Engine(address: "http://127.0.0.1:1")
        XCTAssertTrue(workspace.openPerformanceProfiles())
        let request = try XCTUnwrap(workspace.performanceRequest)
        workspace.searchPerformanceMember(owner: request, name: "Hot")
        XCTAssertTrue(workspace.showEverywhere)
        XCTAssertNil(workspace.performanceRequest)
        XCTAssertEqual(workspace.profileMemberSearch?.name, "Hot")
        XCTAssertEqual(workspace.profileMemberSearch?.epoch, workspace.sourceNavigationEpoch)
        workspace.searchPerformanceMember(owner: request, name: "Old response")
        XCTAssertEqual(workspace.profileMemberSearch?.name, "Hot")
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
        XCTAssertEqual(run.target(for: PerformanceSourceAnchor(path: path, line: 2)), target)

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
