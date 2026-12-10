<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Render recursive panes with fixed tab strips

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

The same recursive split model works on Mac, iPhone and iPad. On narrow screens groups retain their commands; proportions and split directions remain user-controlled. Draggable tab identities and a menu alternative both move the existing buffer.

The first view task connects to the launcher-supplied address and forwards its optional requested file to the same workspace opening path as native menu commands. With no address, or if that connection fails, show the existing connection sheet. An already attached workspace keeps its drafts and layout when the view reappears. A macOS project creation can supply a local folder to the new window, which opens it through the ordinary local workspace path.

A DropDelegate reads pane-local hover and drop positions while the native text view stays mounted. Its pointer-transparent half-pane overlay does not steal normal editing input. The custom tab payload is loaded asynchronously; docking validates the current source and target again before changing the layout, so an obsolete reply cannot remove a tab. A custom tab type keeps the drag distinct from text insertion; plain text never reaches the docking decoder. A decoded payload that does not name a live tab is ignored.

Native tab drops insert before their destination tab, while unused strip space appends. The insertion marker is an overlay, so dragging never changes tab geometry. Reject text drags that do not name an existing tab; the model revalidates the destination before changing membership.

Reserve a small blank slot at the end of the strip even when tabs overflow, so append remains reachable by horizontal scrolling. It is always present and does not resize during a drag.

File commands act on the connected workspace: path entry opens a file or directory, New Tab keeps an unnamed buffer, and Save As exclusively creates a new destination before a hash-checked write. Existing destinations are never overwritten by Save As. Save All visits each named buffer; unnamed drafts ask for a path and failed saves retain their original edits. Refresh observes the tree without replacing open buffers.

Anchor creation to a folder's own disclosure label rather than its subtree, so a
child file's existing menu does not inherit root creation actions. The same
recursive rows render the real workspace root and its descendants. Expansion
defaults reveal the selected directory, and choosing creation reveals that
folder's children. The native name prompt leaves the editor mounted.

Present the workspace's close request in a native alert so the tab button and
File menu share the same choices. Mark discard destructive and let dismissal
keep the draft. A tab with a save in progress asks the reader to wait for its
result before trying again.

The Edit menu opens Problems and Workspace Analysis in bounded floating views.
Bind both presentations to the workspace so the macOS menu, iOS menu, and
command palette use the same report state without reserving a footer. The workspace constructs source-bound report values and owns navigation; this view only filters, pages and displays them. An unversioned message offers a file open, not a fabricated precise location. Opening the popover never changes the editor's available rectangle.

On iOS the Edit menu offers multiple-selection commands for the mounted source.
The replacement sheet holds the editor, source and selection revisions from when
the command was chosen. Apply checks them again and sends linked fields through
the same snippet edit as UIKit typing, so their mirrors and undo stay together.
Disable prose keyboard substitutions so the replacement reaches both paths exactly.

The development badge keeps the compiled UI stamp while polling the connected
engine. Give each connection its own view state so a delayed reply from an
old address cannot spill into the current status menu. The popover leaves
the editor in place and exposes the full hashes.

The appearance control sits in the existing mobile menu row and the macOS
title bar. Apply the preference to the presentation so native controls, previews
and the editor all receive the same color scheme. System delegates the choice
back to SwiftUI.

The instruction popover shares the status bar on macOS and iOS. A request
belongs to the source revision and mounted engine that opened the popover.
The verified session text must still match when the native editor reveals
the recorded line.

Specification coverage uses the same status and navigation surfaces. It
indexes the current metric's IDs and shows the saved graph's reasons and
anchor states. Selecting an adjacent relationship keeps the inspector open.
Opening an anchored passage verifies the exact UTF-8 bytes before revealing
the line in the existing native editor. A background task reads the saved
baseline even with the popover closed. Drafts withhold positional cues. The
Files tree can still show the saved graph while a reader types. The metric
and passage trail belong to the workspace so a navigation can cross files.
Resolve a hidden literate owner's indexed document through the confined
source preview, with the same root and workspace identity as the editor.
Read its registered document before revealing the exact passage.

<ui:copy id="dev-apple-status-view">
extension Workspace {
    func menuPresentation(_ command: WorkspaceCommand) -> WorkspaceCommand {
        var item = command
        switch command.id {
        case "workspace.problems":
            item.label = "Problems (\(problems.count + buildProblems.count))"
        case "workspace.analysis" where analysis.running:
            item.label = "Workspace analysis · \(analysis.completed)/\(analysis.scope.files.count)"
        default: break
        }
        return item
    }
}

@MainActor private func editorPosition(_ buffer: DocumentBuffer) -> String {
    #if os(macOS) && canImport(HickoryRustEditor)
    let position = buffer.rustEditor?.indexedPosition(at: buffer.selection.location)
        ?? languagePosition(buffer.text, buffer.selection.location)
    #else
    let position = languagePosition(buffer.text, buffer.selection.location)
    #endif
    return "Ln \(position["line", default: 0] + 1), Col \(position["character", default: 0] + 1)"
}

private struct NativeAuthorshipLegend: View {
    var buffer: DocumentBuffer

    var body: some View {
        let reading = buffer.currentAuthorship
        let total = reading?.total ?? NativeRecordedAuthorship.lineCount(buffer.text)
        let human = "\(reading?.human ?? 0)/\(total)"
        let agent = "\(reading?.agent ?? 0)/\(total)"
        ViewThatFits(in: .horizontal) {
            HStack(spacing: 8) {
                Text(human + " lines human authored").fixedSize()
                Text(agent + " lines AI authored").opacity(NativeRecordedAuthorship.agentOpacity).fixedSize()
            }
            HStack(spacing: 6) {
                Text(human + " human").fixedSize()
                Text(agent + " AI").opacity(NativeRecordedAuthorship.agentOpacity).fixedSize()
            }
        }
        .accessibilityElement(children: .ignore)
        .accessibilityLabel(human + " lines human authored, " + agent + " lines AI authored")
        .help("Mixed lines count toward both totals. Lines without recorded authorship count toward neither.")
        .layoutPriority(1)
    }
}

enum NativeSpecificationMeasure: String {
    case requirements, specification, review, verification, provenance
    var title: String {
        switch self {
        case .requirements: "Requirements"
        case .specification: "Specification"
        case .review: "Human review"
        case .verification: "Verification"
        case .provenance: "Provenance"
        }
    }
}

struct NativeSpecificationInspectionRequest: Equatable {
    let event = UUID()
    let entry: String
}

struct NativeSpecificationPassage {
    struct Key: Hashable {
        let entry: NativeSourceKey
        let path: NativeSourceKey
        let first: Int
        let last: Int
    }
    let key: Key
    let anchor: NativeSpecificationCoverage.Anchor
    let status: String
    var first: Int { key.first }
    var last: Int { key.last }
    var entry: String { key.entry.string }
}

struct NativeSpecificationCoverage: Decodable {
    struct Anchor: Decodable {
        let type: String
        let path: String?
        let lines: [Int]?
        let sha256: String?
        let prompt: NativeRecordedPrompt?

        var location: (path: String, line: Int)? {
            if type == "prompt", let prompt, prompt.session_line > 0 {
                return (prompt.session, prompt.session_line)
            }
            if type == "passage", let path, let lines, lines.count == 2, lines[0] > 0, lines[1] >= lines[0] {
                return (path, lines[0])
            }
            return nil
        }

        func matches(_ source: String) -> Bool {
            if type == "prompt" { return prompt?.matches(source) == true }
            guard let location, let last = lines?.last, let sha256 else { return false }
            let bytes = source.utf8
            var position = bytes.startIndex
            var start = position
            for line in 1...last {
                guard position < bytes.endIndex else { return false }
                if line == location.line { start = position }
                let tail = bytes[position...]
                position = tail.firstIndex(of: 10).map { bytes.index(after: $0) } ?? bytes.endIndex
            }
            return nativeSourceHash(String(decoding: bytes[start..<position], as: UTF8.self)) == sha256
        }
    }

    struct Node: Decodable, Identifiable {
        struct Entry: Decodable {
            let id: String
            let title: String
            let kind: String
            let anchor: Anchor?
        }
        let node: Entry
        let anchor_state: String
        var id: String { node.id }
    }
    struct Edge: Decodable, Identifiable {
        struct Link: Decodable {
            let from: String
            let to: String
            let relationship: String
            let claim: String
            let reason: String
        }
        let edge: Link
        let anchor_state: String
        let declaration_index: Int
        var id: Int { declaration_index }
    }
    struct Metric: Decodable {
        let covered: [String]
        let uncovered: [String]
        let unknown: [String]
        var ids: [String] { uncovered + unknown + covered }

        func label(_ title: String, includeUnknown: Bool = false) -> String {
            let total = covered.count + uncovered.count + (includeUnknown ? unknown.count : 0)
            let count = title + " " + String(covered.count) + "/" + String(total)
            return unknown.isEmpty ? count : count + " · " + String(unknown.count) + " unknown"
        }
        func state(_ id: String) -> String {
            if uncovered.contains(id) { return "uncovered" }
            if unknown.contains(id) { return "unknown" }
            return "covered"
        }
    }

    struct Decision: Decodable, Identifiable {
        struct History: Decodable, Identifiable {
            struct Entry: Decodable {
                let action: String
                let rationale: String
                let revision: String?
            }
            let id: String
            let review: Entry
        }
        let id: String
        let status: String
        let fingerprint: String
        let head: String?
        let eligible: Bool
        let anchor_current: Bool
        let affected: [String]
        let impact: Int
        let delegation: Int
        let evidence_risk: Bool
        let history: [History]
        var label: String { status.replacingOccurrences(of: "-", with: " ") }
    }

    let path: String
    let source_sha256: String
    let freshness_token: String?
    let passage_sources: [String: String]?
    let state: String
    let nodes: [Node]?
    let edges: [Edge]?
    let requirements: Metric?
    struct Verification: Decodable {
        struct Check: Decodable, Identifiable {
            struct Receipt: Decodable {
                let id: String
                let `case`: String
                let collector: String
                let compared_inputs: [String]
                let uncompared_inputs: Int
            }
            let test: String
            let status: String
            let receipt: Receipt?
            var id: String { test }
        }
        let target: String
        let status: String
        let checks: [Check]
    }

    struct Provenance: Decodable {
        struct Passage: Decodable, Identifiable {
            struct Evidence: Decodable {
                struct Receipt: Decodable, Identifiable {
                    let session: String
                    let write_line: Int
                    let ambiguous: Bool
                    let immediate_prompt: NativeRecordedPrompt?
                    let originating_goal: NativeRecordedPrompt?
                    var id: String { session + ":" + String(write_line) }
                }
                let status: String
                let receipts: [Receipt]
            }
            let implementation: String
            let evidence: Evidence
            var id: String { implementation }
        }
        let target: String
        let passages: [Passage]
    }

    let specification: Metric?
    let human_review: Metric?
    let decisions: [Decision]?
    let verification: Metric?
    let provenance: Metric?
    let verification_evidence: [Verification]?
    let provenance_evidence: [Provenance]?

    func metric(_ measure: NativeSpecificationMeasure) -> Metric? {
        switch measure {
        case .requirements: requirements
        case .specification: specification
        case .review: human_review
        case .verification: verification
        case .provenance: provenance
        }
    }

    func project(_ measure: NativeSpecificationMeasure) -> (passages: [NativeSpecificationPassage], counts: NativeSourceMap<Int>) {
        guard let metric = metric(measure), let passage_sources else { return ([], [:]) }
        let indexed = NativeSourceMap((nodes ?? []).map { (key: $0.id, value: $0) })
        let sources = NativeSourceMap(passage_sources.map { (key: $0.key, value: $0.value) })
        let scopes = NativeSourceMap((decisions ?? []).map { (key: $0.id, value: $0.affected) })
        let links = Dictionary(grouping: (edges ?? []).filter {
            $0.edge.claim == "explicit" || ($0.edge.claim == "derived" && $0.edge.relationship == "derives-from")
        }) { row in
            (row.edge.relationship == "specifies" ? row.edge.from : row.edge.to).nativeSourceKey
        }
        var passages: [NativeSpecificationPassage] = []
        var counts: NativeSourceMap<Int> = [:]
        for (status, entries) in [("uncovered", metric.uncovered), ("unknown", metric.unknown), ("covered", metric.covered)] {
            for entry in entries {
                var queue = measure == .review ? scopes[entry] ?? [] : []
                queue.append(entry)
                var index = 0
                var visited: Set<NativeSourceKey> = []
                var locations: Set<NativeSpecificationPassage.Key> = []
                var paths: Set<NativeSourceKey> = []
                while index < queue.count {
                    let id = queue[index]
                    index += 1
                    guard visited.insert(id.nativeSourceKey).inserted, let node = indexed[id] else { continue }
                    if node.anchor_state == "current", let anchor = node.node.anchor, anchor.type == "passage",
                       let location = anchor.location, let last = anchor.lines?.last, sources[location.path] != nil {
                        let key = NativeSpecificationPassage.Key(entry: entry.nativeSourceKey, path: location.path.nativeSourceKey,
                                                                first: location.line - 1, last: last - 1)
                        if locations.insert(key).inserted { passages.append(.init(key: key, anchor: anchor, status: status)) }
                        let segments = location.path.split(separator: "/")
                        for depth in 1...segments.count { paths.insert(segments.prefix(depth).joined(separator: "/").nativeSourceKey) }
                    }
                    for row in links[id.nativeSourceKey] ?? [] {
                        let edge = row.edge
                        guard row.anchor_state == "current" || (status == "unknown" && edge.claim == "explicit") else { continue }
                        switch edge.relationship {
                        case "specifies" where node.node.kind == "requirement": queue.append(edge.to)
                        case "implements": queue.append(edge.from)
                        case "verifies" where measure == .verification: queue.append(edge.from)
                        case "derives-from" where node.node.kind == "implementation" && indexed[edge.from]?.node.kind == "implementation":
                            queue.append(edge.from)
                        default: break
                        }
                    }
                }
                for path in paths { counts[path.string] = (counts[path.string] ?? 0) + 1 }
            }
        }
        return (passages, counts)
    }

}

private struct NativeSpecificationCoverageInspection: View {
    var buffer: DocumentBuffer
    var workspace: Workspace
    var current: () -> Bool
    @State private var showing = false
    @State private var reading: NativeSpecificationCoverage?
    @State private var nodes: [String: NativeSpecificationCoverage.Node] = [:]
    @State private var readSerial = UUID()
    @State private var owner = UUID()
    @State private var freshnessToken: String?
    @State private var notice = ""
    @State private var selected: String?
    @State private var passages: [NativeSpecificationPassage] = []

    private struct ObservationKey: Hashable {
        let workspace: UUID
        let path: NativeSourceKey
        let baseline: UUID
    }

    private var observation: ObservationKey? {
        guard workspace.engine != nil, !buffer.isUntitledDraft, !buffer.resourceDeleted,
              buffer.startupObservation == nil else { return nil }
        return .init(workspace: workspace.sourceNavigationEpoch, path: buffer.file.path.nativeSourceKey,
                     baseline: buffer.specificationBaseline)
    }
    private var ready: Bool { observation != nil && !buffer.dirty }
    private var metricChoice: NativeSpecificationMeasure { workspace.specificationMeasure }

    private func show(_ entry: String? = nil) {
        guard ready, current() else { return }
        owner = UUID()
        selected = entry
        showing = true
    }

    var body: some View {
        let metric = ready ? reading?.metric(metricChoice) : nil
        let total = metric.map { $0.covered.count + $0.uncovered.count + (metricChoice == .provenance ? $0.unknown.count : 0) }
        Button { show() } label: {
            HStack(spacing: 2) {
                Image(systemName: "point.3.connected.trianglepath.dotted")
                Text(metric.flatMap { value in total.map { "\(value.covered.count)/\($0)" } } ?? "")
                    .monospacedDigit().frame(width: 42, alignment: .trailing)
            }
        }
        .accessibilityLabel("Specification coverage")
        .accessibilityValue(metric?.label(metricChoice.title, includeUnknown: metricChoice == .provenance) ?? "")
        .help("Specification coverage")
        .disabled(!ready)
        .onChange(of: buffer.specificationInspection) { _, request in
            if let request { show(request.entry) }
        }
        .onChange(of: metricChoice) { _, _ in applyProjection() }
        .task(id: observation) {
            reading = nil
            nodes = [:]
            freshnessToken = nil
            applyProjection(publish: false)
            guard let observation, current() else { return }
            let source = buffer.base
            notice = "Reading coverage…"
            let hash = await Task.detached { nativeSourceHash(source) }.value
            await inspect(observation, hash: hash)
            while !Task.isCancelled && current() {
                do { try await Task.sleep(for: .milliseconds(1500)) } catch { return }
                await inspect(observation, hash: hash, conditional: true)
            }
        }
        .popover(isPresented: $showing) {
            VStack(alignment: .leading, spacing: 8) {
                HStack {
                    Text("Specification coverage").font(.headline)
                    Spacer()
                    Button("Close") { showing = false; buffer.focusSource?() }
                }
                if !ready {
                    Text("Source changed. Reopen coverage on the saved revision.")
                } else {
                    if !notice.isEmpty { Text(notice) }
                    if let graph = reading, let requirements = graph.requirements, let implemented = graph.specification, let metric {
                        metricPicker(requirements, implemented, graph)
                        if !passages.isEmpty {
                            HStack {
                                Button("Previous passage") { Task { await navigatePassage(-1) } }
                                Button("Next passage") { Task { await navigatePassage(1) } }
                            }
                            .accessibilityElement(children: .contain).accessibilityLabel("Matching passages")
                        }
                        if metricChoice == .verification {
                            Text("Passing checks out of requirements and implemented behaviors with resolved evidence.").font(.caption)
                        } else if metricChoice == .provenance {
                            Text("Traced recorded goals out of all implemented behaviors.").font(.caption)
                        }
                        ScrollView {
                            LazyVStack(alignment: .leading, spacing: 8) {
                                if let selected, let node = nodes[selected] {
                                    relationshipReading(node, graph: graph)
                                } else if metricChoice == .review {
                                    ForEach(graph.decisions ?? []) { decision in
                                        Button((nodes[decision.id]?.node.title ?? decision.id) + " · " + decision.label) {
                                            selected = decision.id
                                        }
                                    }
                                } else {
                                    ForEach(metric.ids, id: \.self) { id in
                                        Button((nodes[id]?.node.title ?? id) + " · " + metric.state(id)) { selected = id }
                                    }
                                }
                            }
                        }
                    }
                }
            }
            .padding()
            .frame(width: 320, height: 340)
            #if os(iOS)
            .presentationCompactAdaptation(.popover)
            #endif
        }
    }

    private func navigatePassage(_ direction: Int) async {
        guard !passages.isEmpty else { return }
        let start = passages.firstIndex { $0.key == workspace.specificationVisit } ?? (direction == 1 ? -1 : 0)
        let target = passages[(start + direction + passages.count) % passages.count]
        await open(target.anchor, visit: target.key)
    }

    private func applyProjection(publish: Bool = true) {
        let projection = reading?.project(metricChoice)
        passages = projection?.passages ?? []
        if let observation, let projection {
            let local = passages.filter { $0.key.path == observation.path }
            buffer.specificationCues = local.isEmpty ? nil : (observation.path, observation.baseline, local)
            if publish {
                workspace.specificationTree = (observation.workspace, metricChoice, projection.counts)
            }
        } else {
            buffer.specificationCues = nil
            if publish { workspace.specificationTree = nil }
        }
    }

    private func metricPicker(
        _ requirements: NativeSpecificationCoverage.Metric, _ implemented: NativeSpecificationCoverage.Metric,
        _ graph: NativeSpecificationCoverage
    ) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            HStack {
                metricButton(requirements.label("Requirements"), choice: .requirements)
                metricButton(implemented.label("Specification"), choice: .specification)
            }
            HStack {
                if let reviewed = graph.human_review { metricButton(reviewed.label("Human review"), choice: .review) }
                if let verification = graph.verification { metricButton(verification.label("Verification"), choice: .verification) }
            }
            if let provenance = graph.provenance {
                metricButton(provenance.label("Provenance", includeUnknown: true), choice: .provenance)
            }
        }
    }

    private func metricButton(_ label: String, choice: NativeSpecificationMeasure) -> some View {
        Button(label) {
            workspace.specificationMeasure = choice
            workspace.specificationVisit = nil
            selected = nil
        }
        .accessibilityAddTraits(metricChoice == choice ? .isSelected : [])
    }

    private func relationshipReading(
        _ node: NativeSpecificationCoverage.Node, graph: NativeSpecificationCoverage
    ) -> some View {
        let edges = graph.edges?.filter { $0.edge.from == node.id || $0.edge.to == node.id } ?? []
        return VStack(alignment: .leading, spacing: 8) {
            Button("Back to coverage results") { selected = nil }
            Text(node.node.title).font(.headline)
            if metricChoice == .verification, let evidence = graph.verification_evidence?.first(where: { $0.target == node.id }) {
                verificationDetails(evidence)
            }
            if metricChoice == .provenance, let evidence = graph.provenance_evidence?.first(where: { $0.target == node.id }) {
                provenanceDetails(evidence)
            }
            if let decision = graph.decisions?.first(where: { $0.id == node.id }) {
                NativeCoverageDecisionReview(decision: decision, nodes: nodes, canRecord: workspace.canRecordCoverageDecision,
                    onOpen: { anchor in Task { await open(anchor) } },
                    onRecord: { action, reason, proposal in await record(decision, action, reason, proposal) })
                    .id(decision.id + ":" + (decision.head ?? "") + ":" + decision.fingerprint)
            }
            if node.anchor_state == "current", let anchor = node.node.anchor {
                Button("Open passage") { Task { await open(anchor) } }
            }
            ForEach(edges) { link in
                let outgoing = link.edge.from == node.id
                let adjacent = nodes[outgoing ? link.edge.to : link.edge.from]
                let direction = outgoing ? "Outgoing" : "Incoming"
                Text(direction + " · " + link.edge.relationship + " · " + (adjacent?.node.title ?? "")).font(.subheadline)
                Text(link.edge.claim + " evidence · " + link.anchor_state + " anchor. " + link.edge.reason)
                if let adjacent {
                    if adjacent.anchor_state == "current", let anchor = adjacent.node.anchor {
                        Button("Open " + adjacent.node.title) { Task { await open(anchor) } }
                    }
                    Button("Inspect " + adjacent.node.title) { selected = adjacent.id }
                }
            }
        }
    }

    private func verificationDetails(_ reading: NativeSpecificationCoverage.Verification) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            Text("Verification evidence").font(.subheadline)
            Text(reading.status.replacingOccurrences(of: "-", with: " "))
            ForEach(reading.checks) { check in
                Text((nodes[check.test]?.node.title ?? check.test) + " · " + check.status.replacingOccurrences(of: "-", with: " "))
                if let receipt = check.receipt {
                    Text("Run " + receipt.id + " · " + receipt.collector + " · " + receipt.case)
                        .textSelection(.enabled)
                    Text("Compared " + receipt.compared_inputs.joined(separator: ", ") + ". "
                         + String(receipt.uncompared_inputs) + " other captured inputs.")
                }
                if let node = nodes[check.test], node.anchor_state == "current", let anchor = node.node.anchor {
                    Button("Open test") { Task { await open(anchor) } }
                }
            }
        }
    }

    private func provenanceDetails(_ reading: NativeSpecificationCoverage.Provenance) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            Text("Provenance evidence").font(.subheadline)
            ForEach(reading.passages) { passage in
                Text((nodes[passage.implementation]?.node.title ?? passage.implementation)
                     + " · " + passage.evidence.status.replacingOccurrences(of: "-", with: " "))
                if let node = nodes[passage.implementation], node.anchor_state == "current", let anchor = node.node.anchor {
                    Button("Open implementation") { Task { await open(anchor) } }
                }
                ForEach(passage.evidence.receipts) { receipt in
                    Text(receipt.session + " · recorded write line " + String(receipt.write_line))
                    if !receipt.ambiguous, let prompt = receipt.immediate_prompt {
                        Button("Open recorded instruction") { Task { await openPrompt(prompt) } }
                    }
                    if !receipt.ambiguous, let prompt = receipt.originating_goal {
                        Button("Open originating goal") { Task { await openPrompt(prompt) } }
                    }
                }
            }
        }
    }

    private func openPrompt(_ prompt: NativeRecordedPrompt) async {
        await open(.init(type: "prompt", path: nil, lines: nil, sha256: nil, prompt: prompt))
    }

    private func active(_ revision: UUID, _ owner: UUID) -> Bool {
        !Task.isCancelled && showing && ready && current()
            && buffer.sourceEditIdentity == revision && self.owner == owner
    }

    private func inspect(_ key: ObservationKey, hash: String, conditional: Bool = false) async {
        guard !Task.isCancelled, observation == key, current(), let engine = workspace.engine else { return }
        let request = UUID()
        readSerial = request
        var query = [URLQueryItem(name: "path", value: key.path.string)]
        if conditional, let freshnessToken { query.append(URLQueryItem(name: "since", value: freshnessToken)) }
        do {
            let result: NativeSpecificationCoverage = try await engine.request(
                "GET", "/api/specification-coverage", query: query
            )
            guard !Task.isCancelled, observation == key, current(), readSerial == request else { return }
            guard exactUTF8(key.path.string, result.path), result.source_sha256 == hash else {
                throw EngineError(message: "Coverage is unavailable for this source revision.")
            }
            if result.state == "unchanged" { return }
            freshnessToken = result.freshness_token
            var currentNodes: [String: NativeSpecificationCoverage.Node] = [:]
            for node in result.nodes ?? [] { currentNodes[node.id] = node }
            nodes = currentNodes
            reading = result
            applyProjection()
            notice = result.state == "undeclared" ? "This workspace has no coverage declaration." : ""
        } catch {
            if !Task.isCancelled, observation == key, current(), readSerial == request {
                reading = nil
                nodes = [:]
                applyProjection()
                notice = error.localizedDescription
                freshnessToken = nil
            }
        }
    }

    private func record(_ decision: NativeSpecificationCoverage.Decision, _ action: NativeDecisionAction,
                        _ reason: String, _ proposal: String) async {
        let revision = buffer.sourceEditIdentity, owner = self.owner
        guard active(revision, owner) else { return }
        let request = UUID().uuidString
        let command: [String: Any] = [
            "expected_head": decision.head as Any? ?? NSNull(),
            "change": [
                "request_id": request, "decision": decision.id, "fingerprint": decision.fingerprint,
                "action": action.rawValue, "rationale": reason,
                "revision": action == .revise ? proposal as Any : NSNull(),
            ],
        ]
        do {
            try await workspace.recordCoverageDecision(command, request: request)
            if active(revision, owner), let observation, let hash = reading?.source_sha256 {
                await inspect(observation, hash: hash)
            }
        } catch {
            if active(revision, owner) { notice = error.localizedDescription }
        }
    }

    private func open(_ anchor: NativeSpecificationCoverage.Anchor, visit: NativeSpecificationPassage.Key? = nil) async {
        let revision = buffer.sourceEditIdentity, owner = self.owner, token = freshnessToken
        guard active(revision, owner), let location = anchor.location else { return }
        do {
            var targetFile = workspace.workspaceFile(location.path)
            if targetFile == nil, anchor.type == "passage", let engine = workspace.engine,
               let root = workspace.sourceRootAddress, let id = workspace.sourceWorkspaceID {
                let observed = try await engine.startupSource(location.path)
                guard active(revision, owner), freshnessToken == token else { return }
                if exactUTF8(observed.path, location.path), exactUTF8(observed.root_path, root),
                   exactUTF8(observed.workspace_id, id), exactUTF8(workspace.sourceRootAddress, root),
                   exactUTF8(workspace.sourceWorkspaceID, id), let doc = observed.doc_id {
                    targetFile = FileNode(name: (location.path as NSString).lastPathComponent, path: location.path,
                                          dir: false, doc_id: doc)
                }
            }
            guard let file = targetFile, !file.dir else {
                throw EngineError(message: "The evidence file is unavailable in this workspace.")
            }
            let target = try await workspace.loadBuffer(file)
            let source = target.text
            let matches = await Task.detached { anchor.matches(source) }.value
            guard active(revision, owner), token == freshnessToken else { return }
            guard matches, exactUTF8(target.text, source) else {
                throw EngineError(message: "The evidence passage changed. Reopen coverage to refresh it.")
            }
            await workspace.openSemanticLocation(
                SemanticLocation(uri: languageURI(location.path), line: location.line - 1, character: 0),
                expectedSource: source, isCurrent: { active(revision, owner) && freshnessToken == token }, onRevealed: {
                    if let visit { workspace.specificationVisit = visit }
                    showing = false
                }
            )
        } catch {
            if active(revision, owner) { notice = error.localizedDescription }
        }
    }
}

private enum NativeDecisionAction: String, CaseIterable, Identifiable {
    case approve, revise, reject, requestJustification = "request-justification", deferReview = "defer"
    var id: String { rawValue }
    var label: String {
        switch self {
        case .approve: "Approve"
        case .revise: "Revise"
        case .reject: "Reject"
        case .requestJustification: "Request justification"
        case .deferReview: "Defer"
        }
    }
}

private struct NativeCoverageDecisionReview: View {
    let decision: NativeSpecificationCoverage.Decision
    let nodes: [String: NativeSpecificationCoverage.Node]
    let canRecord: Bool
    let onOpen: (NativeSpecificationCoverage.Anchor) -> Void
    let onRecord: (NativeDecisionAction, String, String) async -> Void
    @State private var action = NativeDecisionAction.requestJustification
    @State private var reason = ""
    @State private var proposal = ""
    @State private var busy = false
    @State private var reviewing = false

    private func canChoose(_ choice: NativeDecisionAction) -> Bool {
        if choice == .approve { return decision.eligible }
        if choice == .revise || choice == .reject { return decision.anchor_current }
        return true
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            Text(decision.label + " · " + String(decision.impact) + " affected artifacts")
                .accessibilityLabel("Decision status " + decision.label)
            Text(decision.evidence_risk ? "Some supporting evidence needs review." : "Connected evidence is current and explicit.")
            if !reviewing {
                if canRecord {
                    Button("Review decision") { reviewing = true }
                }
                Text("Affected artifacts").font(.subheadline)
                ForEach(decision.affected.filter { $0 != decision.id }, id: \.self) { id in
                    if let item = nodes[id] {
                        Text(item.node.title + " · " + item.anchor_state)
                        if item.anchor_state == "current", let anchor = item.node.anchor {
                            Button("Open " + item.node.title) { onOpen(anchor) }
                        }
                    }
                }
            } else {
                Button("Back to affected artifacts") { reviewing = false }
                Menu("Review action · " + action.label) {
                    ForEach(NativeDecisionAction.allCases.filter(canChoose)) { choice in
                        Button(choice.label) { action = choice }
                    }
                }
                TextField("Review reason", text: $reason, axis: .vertical).textFieldStyle(.roundedBorder)
                    .accessibilityLabel("Review reason")
                if action == .revise {
                    TextField("Proposed decision", text: $proposal, axis: .vertical).textFieldStyle(.roundedBorder)
                        .accessibilityLabel("Proposed decision")
                }
                Button("Record review") {
                    busy = true
                    Task { await onRecord(action, reason, proposal); busy = false }
                }
                .disabled(busy || !canChoose(action) || reason.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty
                          || (action == .revise && proposal.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty))
            }
            if !decision.history.isEmpty {
                DisclosureGroup("Decision review history") {
                    ForEach(decision.history) { item in
                        Text(NativeDecisionAction(rawValue: item.review.action)?.label ?? item.review.action).font(.subheadline)
                        Text(item.review.rationale)
                        if let revision = item.review.revision { Text(revision) }
                    }
                }
            }
        }
    }
}

private struct NativeInstructionInspection: View {
    var buffer: DocumentBuffer
    var workspace: Workspace
    var current: () -> Bool
    @State private var showing = false
    @State private var traces: [NativeInstructionTrace] = []
    @State private var notice = ""
    @State private var readingRevision: UUID?
    @State private var selectedGoal: NativeRecordedPrompt?
    @State private var goalLabel = ""

    private var ready: Bool {
        !buffer.dirty && !buffer.isUntitledDraft && !buffer.resourceDeleted
            && buffer.startupObservation == nil && workspace.engine != nil
    }

    var body: some View {
        Button { showing = true } label: {
            Image(systemName: "text.magnifyingglass")
        }
        .accessibilityLabel("Inspect instructions")
        .help("Inspect instructions")
        .disabled(!ready)
        .popover(isPresented: $showing) {
            VStack(alignment: .leading, spacing: 8) {
                HStack {
                    Text("Recorded instructions").font(.headline)
                    Spacer()
                    Button("Close") { showing = false; buffer.focusSource?() }
                }
                if readingRevision != buffer.sourceEditIdentity || !ready {
                    Text("Source changed. Reopen inspection on the saved revision.")
                } else if let selectedGoal, let engine = workspace.engine, let revision = readingRevision {
                    NativeGoalSpecificityReview(prompt: selectedGoal, title: goalLabel, engine: engine,
                        current: { active(revision) && self.selectedGoal == selectedGoal },
                        back: { self.selectedGoal = nil })
                        .id(selectedGoal.session + ":" + String(selectedGoal.start_byte) + ":" + goalLabel)
                } else {
                    if !notice.isEmpty { Text(notice) }
                    ScrollView {
                        LazyVStack(alignment: .leading, spacing: 12) {
                            ForEach(traces.indices, id: \.self) { index in
                                let trace = traces[index]
                                VStack(alignment: .leading, spacing: 4) {
                                    Text(trace.lines[0] == trace.lines[1] ? "Line \(trace.lines[0])" : "Lines \(trace.lines[0])–\(trace.lines[1])").font(.headline)
                                    if trace.ambiguous { Text("Overlapping write receipts. Instruction attribution is unknown.") }
                                    if let prompt = trace.immediate_prompt {
                                        Button("Open recorded instruction") { Task { await open(prompt) } }
                                        Button("Immediate specificity") {
                                            goalLabel = "Immediate specificity"; selectedGoal = prompt
                                        }
                                    } else {
                                        Text("Immediate instruction unknown.")
                                    }
                                    if let prompt = trace.branch_prompt {
                                        Button("Open branch opening prompt") { Task { await open(prompt) } }
                                    }
                                    if let prompt = trace.originating_goal {
                                        Button("Open originating goal") { Task { await open(prompt) } }
                                        Button("Originating goal specificity") {
                                            goalLabel = "Originating goal specificity"; selectedGoal = prompt
                                        }
                                    } else {
                                        Text("Originating goal unknown.")
                                    }
                                }
                            }
                        }
                    }
                }
            }
            .padding()
            .frame(width: 320, height: 310)
            #if os(iOS)
            .presentationCompactAdaptation(.popover)
            #endif
            .task { await inspect() }
        }
    }

    private func inspect() async {
        guard ready, current(), let engine = workspace.engine else { return }
        let revision = buffer.sourceEditIdentity, path = buffer.file.path, source = buffer.text
        readingRevision = revision
        selectedGoal = nil
        traces = []
        notice = "Reading the saved instruction trace…"
        do {
            let result: NativeRecordedAuthorshipResponse = try await engine.request("GET", "/api/blame", query: [
                URLQueryItem(name: "recorded_only", value: "true"),
                URLQueryItem(name: "instruction_trace", value: "true"),
                URLQueryItem(name: "path", value: path),
            ])
            let hash = await Task.detached { nativeSourceHash(source) }.value
            guard active(revision) else { return }
            guard exactUTF8(result.path, path), let reading = result.authorship, reading.matches(source, hash: hash),
                  let traces = reading.instruction_trace, traces.allSatisfy({ $0.valid(lineCount: reading.total) }) else {
                throw EngineError(message: "Instruction trace unavailable for this revision.")
            }
            self.traces = traces
            notice = traces.isEmpty ? "No matching recorded instruction is available." : ""
        } catch {
            if active(revision) { notice = error.localizedDescription }
        }
    }

    private func active(_ revision: UUID) -> Bool {
        !Task.isCancelled && showing && ready && current() && buffer.sourceEditIdentity == revision
    }

    private func open(_ prompt: NativeRecordedPrompt) async {
        guard let revision = readingRevision, active(revision) else { return }
        do {
            guard let file = workspace.workspaceFile(prompt.session), !file.dir else {
                throw EngineError(message: "The recorded session is no longer listed in Files.")
            }
            let target = try await workspace.loadBuffer(file)
            let source = target.text
            let matches = await Task.detached { prompt.matches(source) }.value
            guard active(revision) else { return }
            guard matches, exactUTF8(target.text, source) else {
                throw EngineError(message: "The recorded instruction changed. Reopen the inspection to refresh it.")
            }
            await workspace.openSemanticLocation(
                SemanticLocation(uri: languageURI(prompt.session), line: prompt.session_line - 1, character: 0),
                expectedSource: source, isCurrent: { active(revision) }, onRevealed: { showing = false }
            )
        } catch {
            if active(revision) { notice = error.localizedDescription }
        }
    }
}

private struct NativeGoalSpecificityReview: View {
    struct Reading: Decodable {
        struct Automatic: Decodable {
            let model: String
        }

        struct Event: Decodable, Identifiable {
            struct Change: Decodable {
                let action: String
                let reason: String?
                let evidence: [String: String]?
            }
            let id: String
            let change: Change
        }
        let prompt_text: String
        let head: String?
        let specificity: String
        let rationale: String
        let challenged: Bool
        let automatic: Automatic?
        let evidence: [String: String]?
        let history: [Event]
    }

    var prompt: NativeRecordedPrompt
    var title: String
    var engine: Engine
    var current: () -> Bool
    var back: () -> Void
    @State private var reading: Reading?
    @State private var evidence: [String: String] = [:]
    @State private var reason = ""
    @State private var notice = ""
    @State private var busy = false
    private let fields = [
        ("decision", "Decision authority evidence"), ("outcome", "Desired outcome"),
        ("reference", "Reference artifacts"), ("criteria", "Acceptance criteria"),
        ("scope", "Scope"), ("evaluation", "Independent evaluation evidence"),
    ]
    private let authorities = [
        ("unknown", "Unknown"),
        ("reproduce", "Reproduce a defined result"),
        ("satisfy-criteria", "Match behavior or satisfy explicit criteria"),
        ("choose-solution", "Choose how to reach a defined outcome"),
        ("define-outcome", "Choose a result and solution for a broad problem"),
        ("choose-problem-and-solution", "Choose the problem and solution"),
    ]

    private func field(_ name: String, default value: String = "") -> Binding<String> {
        Binding(get: { evidence[name] ?? value }, set: { evidence[name] = $0 })
    }

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 8) {
                Button("Back to instructions", action: back)
                Text(title).font(.headline)
                if !notice.isEmpty { Text(notice) }
                if let reading {
                    Text(reading.prompt_text).textSelection(.enabled)
                    Text(reading.specificity + (reading.challenged ? " · Challenged" : "")).font(.headline)
                    Text(reading.rationale)
                    if let automatic = reading.automatic {
                        Text("Automatic assessment · \(automatic.model)")
                    }
                    DisclosureGroup("Review specificity evidence") {
                        DisclosureGroup("Decisions delegated by the prompt") {
                            ForEach(authorities, id: \.0) { key, label in
                                let selected = (evidence["authority"] ?? "unknown") == key
                                Button { evidence["authority"] = key } label: {
                                    Label(label, systemImage: selected ? "checkmark.circle.fill" : "circle")
                                        .frame(maxWidth: .infinity, alignment: .leading)
                                }.buttonStyle(.plain)
                                    .accessibilityAddTraits(selected ? .isSelected : [])
                            }
                        }
                        ForEach(fields, id: \.0) { key, label in
                            TextField(label, text: field(key), axis: .vertical).accessibilityLabel(label)
                        }
                        Button("Save assessment") {
                            var captured = Dictionary(uniqueKeysWithValues: fields.map { ($0.0, evidence[$0.0] ?? "") })
                            captured["authority"] = evidence["authority"] ?? "unknown"
                            Task { await exchange(["action": "assess", "evidence": captured]) }
                        }.disabled(busy || !fields.contains { !(evidence[$0.0] ?? "").trimmingCharacters(in: .whitespacesAndNewlines).isEmpty })
                    }
                    if reading.head != nil {
                        DisclosureGroup("Challenge assessment") {
                            TextField("Reason for challenge", text: $reason, axis: .vertical)
                            Button("Record challenge") { Task { await exchange(["action": "challenge", "reason": reason]) } }
                                .disabled(busy || reason.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
                        }
                    }
                    if !reading.history.isEmpty {
                        DisclosureGroup("Review history") {
                            ForEach(reading.history) { event in
                                let label = event.change.action == "automatic" ? "Automatic assessment" : "Assessment"
                                Text(event.change.reason ?? label + " · " + (event.change.evidence?["decision"] ?? ""))
                            }
                        }
                    }
                }
            }
        }.task { await exchange(nil) }
    }

    private func exchange(_ change: [String: Any]?) async {
        guard current(), !busy else { return }
        busy = true
        notice = change == nil ? "Reading specificity evidence…" : "Saving review…"
        defer { busy = false }
        do {
            let result: Reading = try await engine.request("POST", "/api/goal-specificity", body: [
                "prompt": prompt.wire, "expected_head": reading?.head as Any? ?? NSNull(),
                "change": change as Any? ?? NSNull(),
            ])
            guard !Task.isCancelled, current() else { return }
            reading = result
            if let captured = result.evidence { evidence = captured }
            if change?["action"] as? String == "challenge" { reason = "" }
            notice = ""
        } catch {
            if !Task.isCancelled, current() { notice = error.localizedDescription }
        }
    }
}

private struct RecordedAuthorshipTask: ViewModifier {
    var buffer: DocumentBuffer
    var engine: Engine?
    var current: () -> Bool

    struct Key: Equatable {
        let revision: UUID
        let path: Data
        let hash: String
        let ready: Bool
        let session: ObjectIdentifier?
        let origin: URL?
    }

    func body(content: Content) -> some View {
        let path = buffer.file.path
        let key = Key(revision: buffer.sourceEditIdentity, path: Data(path.utf8), hash: buffer.hash,
                      ready: !buffer.dirty && !buffer.isUntitledDraft && !buffer.resourceDeleted && buffer.startupObservation == nil,
                      session: engine.map { ObjectIdentifier($0.session) }, origin: engine?.origin)
        return content.task(id: key) {
            guard !Task.isCancelled, current() else { return }
            buffer.recordedAuthorship = nil
            guard key.ready, let engine else { return }
            let source = buffer.text
            let value: NativeRecordedAuthorshipResponse? = try? await engine.request("GET", "/api/blame", query: [
                URLQueryItem(name: "recorded_only", value: "true"), URLQueryItem(name: "path", value: path),
            ])
            let hash = await Task.detached { nativeSourceHash(source) }.value
            guard !Task.isCancelled, current(), buffer.sourceEditIdentity == key.revision,
                  exactUTF8(buffer.file.path, path), let value, exactUTF8(value.path, path),
                  let reading = value.authorship, reading.matches(source, hash: hash) else { return }
            buffer.recordedAuthorship = (key.revision, path, reading)
        }
    }
}

@MainActor private func editorSaveState(_ buffer: DocumentBuffer) -> String {
    if buffer.resourceDeleted { return "Deleted source" }
    if buffer.readOnly { return "Read-only" }
    if let room = buffer.liveRoomStatus { return room }
    if buffer.saving { return "Saving…" }
    return buffer.dirty ? "Modified" : "Saved"
}

struct WorkspaceStatusMenu: View {
    let workspace: Workspace

    var body: some View {
        Divider()
        Menu("Workspace status") {
            if !workspace.status.isEmpty { Text(workspace.status) }
            if let buffer = workspace.currentBuffer {
                Text("\(buffer.file.name) · \(editorSaveState(buffer))")
                Text(editorPosition(buffer))
                if let language = buffer.language {
                    Text(language.completionNotice.isEmpty ? language.status : language.completionNotice)
                } else if !buffer.snippets.notice.isEmpty {
                    Text(buffer.snippets.notice)
                }
            }
        }
        if DevBuildStatus.stamp != nil {
            Button("Development build…") { workspace.showDevelopmentBuild = true }
        }
    }
}

private struct DevBuildStatus: View {
    struct Reading: Decodable {
        let backend: String
        let checkout: String
        let verdict: String
    }

    static let stamp = Bundle.main.url(forResource: "HickoryDevBuild", withExtension: "txt")
        .flatMap { try? String(contentsOf: $0, encoding: .utf8) }

    let ui: String
    let engine: Engine?
    @State private var reading: Reading?
    @State private var verdict = "Checking"

    private func describe(_ stamp: String?) -> String {
        guard let stamp, stamp != "unknown" else { return "unknown" }
        return stamp.hasSuffix("+") ? String(stamp.dropLast()) + " · uncommitted changes" : stamp + " · clean"
    }

    var body: some View {
        let short = ui == "unknown" ? "?" : String(ui.prefix(8)) + (ui.hasSuffix("+") ? "+" : "")
        let label = "\(verdict) · \(short)"
        VStack(alignment: .leading, spacing: 6) {
            Text("Development build").font(.headline)
            Text(label)
            Text("UI · \(describe(ui))")
            Text("Backend · \(describe(reading?.backend))")
            Text("Engine checkout · \(describe(reading?.checkout))")
        }
            .font(.caption.monospaced()).textSelection(.enabled).padding()
            .task {
                guard let engine else { verdict = "Backend unknown"; return }
                while !Task.isCancelled {
                    let result: Reading? = try? await engine.request("GET", "/api/dev-build",
                        query: [URLQueryItem(name: "ui", value: ui.replacingOccurrences(of: "+", with: "~"))])
                    guard !Task.isCancelled else { return }
                    reading = result
                    verdict = result?.verdict ?? "Backend unknown"
                    try? await Task.sleep(for: .seconds(5))
                }
            }
    }
}

</ui:copy>

A blank launch offers workspace choices in the window. A launch with a path or
server address still tries that workspace directly. Keep a readable startup
preview in the editor while its Files request resolves. Once a user asks to
connect, show the address field and any error from that attempt.

New Window, a blank app launch and a lost window claim all show Welcome. A lost
claim leaves the existing workspace model intact so the same session can
resume. On an iOS device with one system window, present New Window in a
full-screen window with its own guarded Close Window command.

Welcome and File share the directory action on macOS. The welcome button names
both options so someone starting a workspace knows they can create its folder.
With a bundled host, the native open panel provides New Folder and opens the
selected directory only after confirmation. The existing session guard protects
open drafts. A server-only client browses folders from the connected tree in a
SwiftUI sheet. Browsing changes the candidate folder until Open is pressed.
Recheck the listed folder and connection before applying the choice.
Keep the root content, popovers and dialogs in distinct Swift expressions so
the compiler can type-check each modifier chain without changing their order.

The welcome screen invokes the window’s File commands. Hold a standalone
provider’s parent and workspace identity for the lifetime of its sheet. A
completion inside the originating workspace refreshes Files. A completion from
welcome can reuse the scene if it still represents the launch and has no
unsaved edits.

<ui:copy id="simple-80f4e5a1a0-0">
import SwiftUI
import UniformTypeIdentifiers
import CoreTransferable

private extension UTType { static let hickoryTab = UTType(exportedAs: "com.hickorydocs.simple.tab") }
private struct TabDrag: Codable, Transferable {
    let tab: String
    static var transferRepresentation: some TransferRepresentation { CodableRepresentation(contentType: .hickoryTab) }
}

private enum WorkspaceAppearance: String, CaseIterable {
    case system, light, dark

    var label: String { rawValue.capitalized }
    var colorScheme: ColorScheme? {
        switch self {
        case .system: nil
        case .light: .light
        case .dark: .dark
        }
    }
}

struct WorkspaceView: View {
    @AppStorage("workspace.appearance") private var appearance = WorkspaceAppearance.system

    private var appearanceMenu: some View {
        Menu {
            Picker("Appearance", selection: $appearance) {
                ForEach(WorkspaceAppearance.allCases, id: \.self) { mode in
                    Text(mode.label).tag(mode)
                }
            }.pickerStyle(.inline)
        } label: {
            Image(systemName: "circle.lefthalf.filled")
        }
        .accessibilityLabel("Appearance")
        .accessibilityValue(appearance.label)
        .help("Appearance")
    }

    @Environment(\.openWindow) private var openWindow
    @Environment(\.scenePhase) private var scenePhase
    @Bindable var workspace: Workspace
    var launch: SimpleWindowLaunch? = nil
    var closeWindow: (() -> Void)? = nil
    var launchFile = ProcessInfo.processInfo.environment["HICKORY_OPEN_FILE"]
    @State private var connection = false
    @State private var connectionError = ""
    @State private var projectAfterConnection = false
    @State private var startupResolved = false
    @State private var directoryPicker: String?
    @State private var directoryPickerEpoch: UUID?
    @State private var suggestedServer: String?
    #if os(macOS)
    @State private var localHost: LocalWorkspaceHost?
    @State private var openingLocalWorkspace = false
    @State private var choosingLocalWorkspace = false
    @State private var localScaffold: LocalScaffoldPresentation?
    @State private var scaffoldWarning: String?
    private struct LocalScaffoldPresentation: Identifiable {
        let id = UUID()
        let provider: any ScaffoldProvider
        let parent: URL?
        let root: URL?
        let epoch: UUID
        let fromWelcome: Bool
    }
    #endif
    #if os(iOS)
    @AppStorage("workspace.desktopLayout") private var desktopLayout = false
    @State private var showFilesDrawer = false
    @Environment(\.supportsMultipleWindows) private var supportsMultipleWindows
    @State private var presentedWindow: SimpleWindowLaunch?
    @State private var selectionEdit: MobileSelectionEdit?
    @State private var selectionReplacement = ""
    #endif
    private var menuCommands:[WorkspaceCommand] {
        let commands = workspace.commands(ui: ["file.window": newWindow, "file.connect": showServerConnection, "file.directory": openDirectory, "file.newProject": startProviderProject])
        #if os(iOS)
        if !desktopLayout {
            let splitCommands = ["view.files", "view.toggleFiles", "view.splitRight", "view.splitBelow", "view.move"]
            return commands.filter { !splitCommands.contains($0.id) } + [
                .init(id: "view.files", label: "Files", group: "View", reason: nil, run: { showFilesDrawer.toggle() })
            ]
        }
        #endif
        return commands
    }

    private func newWindow() {
        #if os(iOS)
        let destination = SimpleWindowLaunch(suggestedServer: workspace.engine?.origin.absoluteString ?? suggestedServer)
        if !supportsMultipleWindows {
            presentedWindow = destination
            return
        }
        #else
        let destination = SimpleWindowLaunch()
        #endif
        openWindow(id: "workspace", value: destination)
    }
    var body: some View {
        let epoch = workspace.sourceNavigationEpoch
        let content = VStack(spacing: 0) {
            #if !os(macOS)
            HStack {
                Menu("File") {
                    ForEach(menuCommands.filter { newFileCommandIDs.contains($0.id) }) { WorkspaceCommandButton(command: $0) }
                    Divider()
                    ForEach(menuCommands.filter {
                        $0.group == "File" && !newFileCommandIDs.contains($0.id)
                            && (!workspace.windowConnectionLost || ["file.connect", "file.directory"].contains($0.id))
                    }) { WorkspaceCommandButton(command: $0) }
                    if let closeWindow {
                        Button("Close Window", action: closeWindow)
                            .disabled(reason: workspace.hasUnsavedChanges ? "Save your documents before closing this window." : nil)
                    }
                }
                Menu("Edit") {
                    EditorNavigationSettings()
                    ForEach(menuCommands.filter {$0.group=="Edit"}) {WorkspaceCommandButton(command:workspace.menuPresentation($0))}
                    Button("Insert element…") { workspace.currentBuffer?.openElementForm() }
                        .disabled(workspace.currentBuffer?.canAuthorElements != true)
                    #if os(iOS)
                    if let selections = MobileSelectionEdit(workspace) {
                        Button("Edit selections") {
                            guard selections.canEdit(in: workspace) else { return }
                            selectionReplacement = ""
                            selectionEdit = selections
                        }.disabled(reason: !selections.canEdit(in: workspace) ? "Open editable source and create multiple selections first." : nil)
                        Button("Clear selections") {
                            guard selections.isCurrent(in: workspace) else { return }
                            if selections.buffer.snippets.parallel != nil { selections.buffer.snippets.finish() }
                            selections.buffer.clearMulti()
                        }
                    }
                    #endif
                }
                .disabled(workspace.windowConnectionLost)
                Menu("View") {
                    #if os(iOS)
                    ForEach(menuCommands.filter { $0.group == "View" }) { WorkspaceCommandButton(command: $0) }
                    if let tab = workspace.activeTab, tab != "files" || desktopLayout {
                        Button(workspace.pinnedTabs.contains(tab.nativeSourceKey) ? "Unpin active tab" : "Pin active tab") {
                            workspace.togglePin(tab)
                        }
                    }
                    Toggle("Desktop layout", isOn: $desktopLayout)
                    #endif
                    WorkspaceStatusMenu(workspace: workspace)
                }
                    .disabled(workspace.windowConnectionLost)
                Spacer()
                appearanceMenu
            }.padding(.horizontal, 8).frame(height: 32)
            Divider()
            #endif
            if !workspace.windowConnectionLost && (workspace.engine != nil || workspace.currentBuffer != nil) {
                #if os(iOS)
                if desktopLayout {
                    PaneView(workspace: workspace, id: workspace.layout.rootID)
                } else {
                    MobilePaneView(workspace: workspace, drawerOpen: $showFilesDrawer)
                }
                #else
                PaneView(workspace: workspace, id: workspace.layout.rootID)
                #endif
            } else {
                welcome
            }
        }
        .preferredColorScheme(appearance.colorScheme)
        #if os(macOS)
        .toolbar {
            ToolbarItem(placement: .primaryAction) { appearanceMenu }
        }
        #endif
        #if os(iOS)
        .onChange(of: desktopLayout) { _, _ in showFilesDrawer = false }
        .fullScreenCover(item: $presentedWindow) { launch in
            SimpleWindowRoot(launch: launch, closeWindow: { presentedWindow = nil })
        }
        .sheet(item: $selectionEdit) { selections in
            VStack(alignment: .leading, spacing: 12) {
                Text("Edit selections").font(.headline)
                TextField("Insert at selections", text: $selectionReplacement).textFieldStyle(.roundedBorder)
                    .textInputAutocapitalization(.never).autocorrectionDisabled()
                HStack {
                    Button("Cancel") { selectionEdit = nil }
                    Spacer()
                    Button("Apply to selections") {
                        guard selections.canEdit(in: workspace) else { return }
                        let buffer = selections.buffer
                        let applied: Bool
                        if buffer.snippets.parallel != nil {
                            applied = buffer.snippets.inputParallel(source: buffer.text, primaryRange: buffer.selection,
                                                                    text: selectionReplacement)
                        } else {
                            applied = buffer.replaceMultiple(selectionReplacement)
                        }
                        if applied { selectionEdit = nil }
                    }.disabled(reason: !selections.canEdit(in: workspace) ? "Open editable source and create multiple selections first." : nil)
                }
            }.padding().presentationDetents([.height(200)])
        }
        #endif
        .onChange(of: scenePhase) { _, phase in
            if phase == .active { Task { await workspace.refreshCurrentSource() } }
        }
        .task{await workspace.editorRecovery.captureLoop(workspace)}
        .background {
            ForEach(["agent"] + workspace.conversations.keys.sorted(), id: \.self) { address in
                if let session = workspace.agentSession(address) {
                    NativeConversationObserver(session: session, engine: workspace.engine, epoch: epoch,
                        current: { workspace.sourceNavigationEpoch == epoch })
                }
            }
        }
        let popovers = content
        .popover(isPresented:Binding(get:{workspace.editorRecovery.showing},set:{if !$0{workspace.editorRecovery.close()}})){EditorRecoveryView(workspace:workspace).onKeyPress(.escape){workspace.editorRecovery.close();return .handled}}
        .popover(isPresented: $workspace.showAnalysis) { WorkspaceAnalysisView(workspace: workspace) }
        .popover(isPresented: $workspace.showProblems) { WorkspaceProblemsView(workspace: workspace) }
        .popover(isPresented: $workspace.showDevelopmentBuild) {
            if let stamp = DevBuildStatus.stamp {
                DevBuildStatus(ui: stamp, engine: workspace.engine).id(workspace.engine?.origin)
            }
        }
        .popover(isPresented: Binding(
            get: { workspace.performanceRequest != nil },
            set: { if !$0 { workspace.closePerformanceProfiles() } }
        )) {
            if let request = workspace.performanceRequest, let engine = workspace.engine {
                PerformanceProfilesView(workspace: workspace, engine: engine, request: request)
                    .id(request.id)
            }
        }
        .popover(isPresented:$workspace.showCoverage) {SimpleCoverageView(workspace:workspace).onKeyPress(.escape){workspace.showCoverage=false;workspace.currentBuffer?.focusSource?();return .handled}}
        .popover(isPresented:$workspace.showRecovery) {SourceRecoveryView(workspace:workspace).onKeyPress(.escape){workspace.showRecovery=false;workspace.currentBuffer?.focusSource?();return .handled}}
        .popover(isPresented:$workspace.showConstruction) {ConstructionReadingView(workspace:workspace).onKeyPress(.escape){workspace.showConstruction=false;workspace.currentBuffer?.focusSource?();return .handled}}
        .popover(isPresented:$workspace.showAttribution) {GitAttributionView(workspace:workspace,model:workspace.gitAttribution).onKeyPress(.escape){workspace.showAttribution=false;workspace.currentBuffer?.focusSource?();return .handled}}
        .popover(isPresented:$workspace.showHistory) {GitHistoryView(workspace:workspace,model:workspace.gitHistory).onKeyPress(.escape){workspace.showHistory=false;workspace.currentBuffer?.focusSource?();return .handled}}
        .popover(isPresented:$workspace.showReview) {GitReviewView(workspace:workspace).onKeyPress(.escape){guard !workspace.gitReview.indexPending else{return .handled};workspace.showReview=false;workspace.currentBuffer?.focusSource?();return .handled}}
        .popover(isPresented:Binding(get:{workspace.agentProposals.showing},set:{if !$0{workspace.agentProposals.close()}})){AgentProposalView(workspace:workspace).onKeyPress(.escape){workspace.agentProposals.close();workspace.currentBuffer?.focusSource?();return .handled}}
        .popover(isPresented:Binding(get:{workspace.sourceTemplates.showing},set:{if !$0{workspace.sourceTemplates.close()}})) {SourceTemplatesView(workspace:workspace).onKeyPress(.escape){workspace.sourceTemplates.close();workspace.currentBuffer?.focusSource?();return .handled}}
        .popover(isPresented:Binding(get:{workspace.sourceHistory.showing},set:{if !$0{workspace.sourceHistory.close()}})) {SourceHistoryView(workspace:workspace).onKeyPress(.escape){workspace.sourceHistory.close();workspace.currentBuffer?.focusSource?();return .handled}}
        .popover(isPresented:$workspace.showTests) {TestSourcesView(workspace:workspace).onKeyPress(.escape){workspace.showTests=false;workspace.currentBuffer?.focusSource?();return .handled}}
        .popover(isPresented:$workspace.showEverywhere) {SearchEverywhereView(workspace:workspace,commands:menuCommands)}
        let dialogs = popovers
        .alert(workspace.tabClosePrompt?.saving == true ? "Save in progress" : "Save changes?",
               isPresented: Binding(get: { workspace.tabClosePrompt != nil },
                                    set: { if !$0 { workspace.tabClosePrompt = nil } }),
               presenting: workspace.tabClosePrompt) { prompt in
            if prompt.saving {
                Button("OK", role: .cancel) {}
            } else {
                Button(prompt.needsPath ? "Save As…" : "Save") { Task { await workspace.saveAndClose(prompt) } }
                Button("Discard Changes", role: .destructive) { workspace.discardAndClose(prompt) }
                Button("Cancel", role: .cancel) {}
            }
        } message: { prompt in
            if prompt.saving {
                Text("Wait for “\(prompt.name)” to finish saving, then close its tab again.")
            } else {
                Text("Save the changes to “\(prompt.name)” before closing its tab?")
            }
        }
        .sheet(item: $workspace.fileRename) { target in
            VStack(alignment: .leading, spacing: 12) {
                Text("Rename \(target.file.path)").font(.headline)
                TextField("New name", text: $workspace.fileRenameName)
                HStack {
                    Spacer()
                    Button("Cancel") { workspace.fileRename = nil }.keyboardShortcut(.cancelAction)
                    Button("Review rename") {
                        let name = workspace.fileRenameName
                        workspace.fileRename = nil
                        Task { await workspace.reviewFileAction(target, name: name) }
                    }.keyboardShortcut(.defaultAction)
                        .disabled(Workspace.fileRenameInvalid(workspace.fileRenameName, file: target.file))
                }
            }.padding(16).frame(minWidth: 320)
        }
        .task(id: epoch) {
            while !Task.isCancelled {
                await workspace.readFileGitChanges(epoch: epoch)
                do { try await Task.sleep(for: .seconds(5)) } catch { return }
            }
        }
        .sheet(isPresented: Binding(get: { workspace.fileCommand != nil }, set: { if !$0 { workspace.cancelFileCommand() } })) {
            VStack(alignment: .leading, spacing: 12) {
                Text(workspace.fileCommand ?? "File").font(.headline)
                Text(workspace.isCreatingFolderChild ? "Enter an unused child name." : "Enter a path in the connected workspace. Save As requires an unused path.").font(.caption)
                TextField(workspace.isCreatingFolderChild ? "Name" : "Workspace path", text: $workspace.filePath).textFieldStyle(.roundedBorder)
                if workspace.isCreatingFolderChild && !workspace.folderCreationError.isEmpty {
                    Text(workspace.folderCreationError).foregroundStyle(.red)
                }
                HStack { Button("Cancel") { workspace.cancelFileCommand() }; Spacer(); Button("OK") { Task { await workspace.performFileCommand() } } }
            }.padding().frame(minWidth: 320)
        }
        .sheet(isPresented: Binding(get: { workspace.changes.mode != nil }, set: { if !$0 { workspace.changes.close(workspace) } })) { WorkspaceChangesView(workspace:workspace) }
        .sheet(isPresented: $workspace.showProviderProject) {
            if let engine = workspace.engine, let identity = workspace.sourceWorkspaceID {
                ProviderProjectView(workspace: workspace, engine: engine, identity: identity, epoch: epoch,
                                    openFolder: workspace.providerProjectFolder)
                    .id(epoch)
            }
        }
        .sheet(isPresented: $workspace.showWorkspaceSearch, onDismiss: { workspace.search.revision = UUID(); workspace.currentBuffer?.focusSource?() }) { WorkspaceSearchView(workspace: workspace) }
        return dialogs
        .sheet(isPresented: Binding(get: { directoryPicker != nil }, set: { if !$0 { directoryPicker = nil } })) {
            let folder = directoryPicker ?? ""
            let entry = workspace.workspaceFile(folder)
            let folders = (folder.isEmpty ? workspace.rootFiles : entry?.children ?? []).filter(\.dir)
            VStack(alignment: .leading, spacing: 12) {
                Text("Open Directory").font(.headline).accessibilityAddTraits(.isHeader)
                Text(folder.isEmpty ? "Workspace root" : folder)
                Button("Up one folder") {
                    directoryPicker = String(folder.split(separator: "/").dropLast().joined(separator: "/"))
                }.disabled(folder.isEmpty)
                List(folders) { child in Button(child.name) { directoryPicker = child.path } }
                    .id(NativeSourceKey(folder))
                if !folder.isEmpty && entry?.dir != true {
                    Text("This folder is no longer listed. Choose another folder.").font(.caption)
                }
                HStack {
                    Button("Cancel", role: .cancel) { directoryPicker = nil }
                    Spacer()
                    Button("Open this folder") {
                        guard workspace.sourceNavigationEpoch == directoryPickerEpoch else { directoryPicker = nil; return }
                        workspace.openWorkspaceFolder(folder)
                        directoryPicker = nil
                    }.keyboardShortcut(.defaultAction).disabled(!folder.isEmpty && entry?.dir != true)
                }
            }.padding().frame(minWidth: 280, idealWidth: 420, minHeight: 280, idealHeight: 420)
        }
        .onChange(of: epoch) { _, _ in directoryPicker = nil }
        .onChange(of: workspace.windowConnectionLost) { _, _ in directoryPicker = nil }
        .sheet(isPresented: $connection) {
            VStack(alignment: .leading, spacing: 12) {
                Text("Connect to a Workspace Server").font(.headline)
                TextField("https://server:port", text: $workspace.address)
                    .textFieldStyle(.roundedBorder).accessibilityLabel("Workspace server address")
                    .disabled(reason: connectingWorkspace ? "A connection attempt is in progress." : nil)
                if !connectionError.isEmpty {
                    Text(connectionError).font(.caption).textSelection(.enabled)
                }
                HStack {
                    Button("Cancel", role: .cancel) { connection = false }
                    Spacer()
                    Button("Connect") { Task { await connectWorkspace() } }
                        .keyboardShortcut(.defaultAction)
                        .disabled(reason: connectingWorkspace ? "A connection attempt is in progress." : workspace.address.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty ? "Enter the workspace server address." : nil)
                }
            }.padding().frame(minWidth: 280, idealWidth: 420)
        }
        .onReceive(NotificationCenter.default.publisher(for: .simpleConnect)) { _ in showServerConnection() }
        .task {
            guard !startupResolved else { return }
            defer { startupResolved = true }
            guard workspace.engine == nil else { return }
            if launch != nil {
                suggestedServer = launch?.suggestedServer
                workspace.address = ""
                #if os(macOS)
                if let folder = launch?.localFolder { await openLocalWorkspace(folder) }
                #endif
                return
            }
            #if os(macOS)
            if workspace.address.isEmpty, let location = LocalWorkspaceHost.takeLaunchLocation() {
                await openLocalWorkspace(location)
                return
            }
            #endif
            if !workspace.address.isEmpty { _ = await workspace.connect(opening: launchFile) }
        }
        .onDisappear { workspace.debugger?.closeRecordedFence() }
        #if os(macOS)
        .background(WindowGuard(workspace: workspace))
        .background(MacWorkspaceKeySequences(workspace: workspace, commands: { menuCommands }))
        .focusedSceneValue(\.simpleOpenDirectory, openDirectory)
        .focusedSceneValue(\.simpleLocalScaffold, startLocalScaffold)
        .focusedSceneValue(\.simpleNewProject, startProviderProject)
        .sheet(item: $localScaffold) { launch in
            ScaffoldProjectView(provider: launch.provider, initialParent: launch.parent,
                                workspaceRoot: launch.root) { result in
                localScaffold = nil
                if let result { Task { await finishLocalScaffold(result, launch: launch) } }
            }
        }
        .focusedSceneValue(\.simpleNewWindow, newWindow)
        .alert("Project created", isPresented: Binding(get: { scaffoldWarning != nil }, set: { if !$0 { scaffoldWarning = nil } })) {
            Button("OK") { scaffoldWarning = nil }
        } message: { Text(scaffoldWarning ?? "") }
        .onOpenURL { url in
            if url.isFileURL { Task { await openLocalWorkspace(url) } }
        }
        #endif
    }

    private var welcome: some View {
        VStack(alignment: .leading, spacing: 14) {
            if !startupResolved || connectingWorkspace {
                ProgressView("Opening folder…")
            } else {
                Text("Welcome to Hickory Docs").font(.largeTitle.bold()).accessibilityAddTraits(.isHeader)
                #if os(macOS)
                MacKeyboardPresetPicker()
                #endif
                if let openFolderTitle {
                    Button(openFolderTitle, action: openDirectory)
                        .buttonStyle(.borderedProminent)
                }
                Button("Open Remote Folder…", action: showServerConnection)
                ForEach(menuCommands.filter { newFileCommandIDs.contains($0.id) }) { command in
                    Button(command.label, action: command.run).disabled(reason: command.reason)
                }
                #if os(macOS)
                ForEach(localScaffoldProviders, id: \.id) { provider in
                    Button(provider.title) { startLocalScaffold(provider) }
                }
                #endif
                if !workspace.status.isEmpty {
                    Text(workspace.status).font(.caption).textSelection(.enabled)
                }
            }
        }
        .padding(24)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
    }

    private var folderOrigin: String? {
        workspace.engine?.origin.absoluteString ?? suggestedServer
    }

    private var openFolderTitle: String? {
        #if os(macOS)
        if LocalWorkspaceHost.isAvailable { return "Open or Create Folder…" }
        #endif
        return folderOrigin == nil ? nil : "Open Folder"
    }

    private func openDirectory() {
        guard !connectingWorkspace else { return }
        #if os(macOS)
        if LocalWorkspaceHost.isAvailable {
            chooseLocalWorkspace()
            return
        }
        #endif
        if workspace.engine != nil, !workspace.windowConnectionLost {
            directoryPickerEpoch = workspace.sourceNavigationEpoch
            directoryPicker = workspace.openFolderPath
        } else if let folderOrigin {
            workspace.address = folderOrigin
            Task { await connectWorkspace() }
        } else {
            showServerConnection()
        }
    }

    private func startProviderProject() {
        if workspace.engine != nil && workspace.sourceWorkspaceID != nil && !workspace.windowConnectionLost {
            workspace.requestProject(in: workspace.openFolderPath)
        } else if !connectingWorkspace {
            showServerConnection()
            projectAfterConnection = true
        }
    }

    private func showServerConnection() {
        guard !connectingWorkspace else { return }
        projectAfterConnection = false
        connectionError = ""
        connection = true
    }

    private var connectingWorkspace: Bool {
        #if os(macOS)
        if openingLocalWorkspace { return true }
        #endif
        return workspace.connecting
    }

    private func connectWorkspace() async {
        guard !connectingWorkspace else { return }
        connectionError = ""
        workspace.address = workspace.address.trimmingCharacters(in: .whitespacesAndNewlines)
        if await workspace.connect() {
            #if os(macOS)
            if let localHost, workspace.engine?.origin.absoluteString != localHost.origin {
                self.localHost = nil
            }
            #endif
            connection = false
            if projectAfterConnection {
                projectAfterConnection = false
                startProviderProject()
            }
        } else {
            connectionError = workspace.status
        }
    }

    #if os(macOS)
    private func startLocalScaffold(_ provider: any ScaffoldProvider) {
        guard !connectingWorkspace, localScaffold == nil else { return }
        // Standalone tools use local paths. A remote workspace path belongs to its host.
        let root: URL?
        if let origin = localHost?.origin, workspace.engine?.origin.absoluteString == origin,
           !workspace.windowConnectionLost, let path = workspace.sourceRootAddress {
            root = URL(fileURLWithPath: path, isDirectory: true)
        } else {
            root = nil
        }
        let folder = workspace.openFolderPath
        let parent = folder.isEmpty ? root : root?.appendingPathComponent(folder, isDirectory: true)
        localScaffold = LocalScaffoldPresentation(provider: provider, parent: parent, root: root,
            epoch: workspace.sourceNavigationEpoch, fromWelcome: workspace.engine == nil || workspace.windowConnectionLost)
    }

    private func finishLocalScaffold(_ result: LocalScaffoldResult, launch: LocalScaffoldPresentation) async {
        let sameWorkspace = workspace.sourceNavigationEpoch == launch.epoch
        if sameWorkspace, localScaffoldContains(result.folder, in: launch.root) {
            await workspace.refresh()
        } else if sameWorkspace, launch.fromWelcome, !workspace.hasUnsavedChanges, LocalWorkspaceHost.isAvailable {
            await openLocalWorkspace(result.folder)
        } else if LocalWorkspaceHost.isAvailable {
            openWindow(id: "workspace", value: SimpleWindowLaunch(localFolder: result.folder))
        } else {
            NSWorkspace.shared.activateFileViewerSelecting([result.folder])
        }
        if let warning = result.warning {
            scaffoldWarning = warning
        }
    }

    private func chooseLocalWorkspace() {
        guard !choosingLocalWorkspace else { return }
        choosingLocalWorkspace = true
        let epoch = workspace.sourceNavigationEpoch
        let panel = NSOpenPanel()
        panel.canChooseDirectories = true
        panel.canChooseFiles = false
        panel.canCreateDirectories = true
        panel.prompt = "Open Directory"
        let select: (NSApplication.ModalResponse) -> Void = { response in
            choosingLocalWorkspace = false
            if response == .OK, workspace.sourceNavigationEpoch == epoch, let url = panel.url {
                Task { await openLocalWorkspace(url) }
            }
        }
        if let window = NSApp.keyWindow {
            panel.beginSheetModal(for: window, completionHandler: select)
        } else {
            panel.begin(completionHandler: select)
        }
    }

    private func openLocalWorkspace(_ url: URL) async {
        guard !openingLocalWorkspace, !workspace.connecting else { return }
        guard !workspace.hasUnsavedChanges else {
            workspace.status = "Save documents and send or clear draft messages before opening another workspace."
            return
        }
        openingLocalWorkspace = true
        defer { openingLocalWorkspace = false }
        let previousAddress = workspace.address
        do {
            let location = url.standardizedFileURL.resolvingSymlinksInPath()
            let isDirectory = try location.resourceValues(forKeys: [.isDirectoryKey]).isDirectory == true
            let root = isDirectory ? location : location.deletingLastPathComponent()
            let next = try LocalWorkspaceHost(root: root)
            let address = try await next.address()
            workspace.address = address
            if await workspace.connect(opening: isDirectory ? nil : location.lastPathComponent) {
                localHost = next
                connection = false
            } else {
                workspace.address = previousAddress
            }
        } catch {
            workspace.address = previousAddress
            workspace.status = error.localizedDescription
        }
    }
    #endif
}
#if os(iOS)
@MainActor
private struct MobileSelectionEdit: Identifiable {
    let id = UUID()
    let buffer: DocumentBuffer
    private let workspaceEpoch: UUID
    private let sourceRevision: UUID
    private let selectionRevision: UUID
    private let snippetIntent: Int
    private let editorIdentity: UUID

    init?(_ workspace: Workspace) {
        guard let buffer = workspace.currentBuffer, Self.selectionsMatch(buffer),
              let editor = buffer.sourceEditorState?(), Self.editorMatches(editor, buffer) else { return nil }
        self.buffer = buffer
        workspaceEpoch = workspace.sourceNavigationEpoch
        sourceRevision = buffer.sourceEditIdentity
        selectionRevision = buffer.selectionIdentity
        snippetIntent = buffer.snippets.intent
        editorIdentity = editor.identity
    }

    func isCurrent(in workspace: Workspace) -> Bool { currentEditor(in: workspace) != nil }

    func canEdit(in workspace: Workspace) -> Bool {
        currentEditor(in: workspace)?.editable == true && !buffer.readOnly && !buffer.saving
    }

    private func currentEditor(in workspace: Workspace) -> NativeSourceEditorState? {
        guard workspace.currentBuffer === buffer, workspace.sourceNavigationEpoch == workspaceEpoch,
              buffer.sourceEditIdentity == sourceRevision, buffer.selectionIdentity == selectionRevision,
              buffer.snippets.intent == snippetIntent, Self.selectionsMatch(buffer),
              let editor = buffer.sourceEditorState?(), editor.identity == editorIdentity,
              Self.editorMatches(editor, buffer) else { return nil }
        return editor
    }

    private static func selectionsMatch(_ buffer: DocumentBuffer) -> Bool {
        !buffer.resourceDeleted && buffer.multiRanges.count > 1 && exactUTF8(buffer.multiSource, buffer.text)
    }

    private static func editorMatches(_ editor: NativeSourceEditorState, _ buffer: DocumentBuffer) -> Bool {
        editor.attached && !editor.composing && editor.selection == buffer.selection && exactUTF8(editor.source, buffer.text)
    }
}
#endif
struct PaneMenu: View {
    var workspace: Workspace
    var body: some View {
        Menu("View") {
            Button("Files") { workspace.showUtility(.files) }
            Button("Agent") { workspace.showUtility(.agent) }
            Button("Terminal") { Task { await workspace.openTerminal() } }
            Button("Split right") { workspace.split("horizontal") }
            Button("Split below") { workspace.split("vertical") }
            Button("Move tab to next group") { workspace.moveToNext() }.disabled(reason: workspace.active == nil ? "Open a tab first." : workspace.layout.groups().count < 2 ? "Split the workspace into another group first." : nil)
        }
    }
}
extension Notification.Name { static let simpleConnect = Notification.Name("hickory.simple.connect") }
</ui:copy>

A split reserves five points for its resize handle. A leaf owns a fixed-height tab strip and an expanding content rectangle. Menus and popovers do not change neighboring content geometry.

The split and editor gutter share a resize gesture. Measure its translation in
the window's global coordinate space, not the moving handle's local space:
otherwise moving the handle changes the next reported displacement and can
make the layout snap back and forth. Apply each sample to the original size,
including when the pointer travels beyond a limit. An unchanged clamped value
does not invalidate the editor, and dragging does not animate its geometry.
The gesture state also resets the baseline when the system cancels a drag.

Size the status strip inside each SwiftUI pane and share its surface with
the conversation and terminal strips. Files follows the displayed folder
and leaves its tree on screen while retrying. Use the same position and save
readings in the document pane and Workspace Status menu.

The document status bar gives the recorded human and agent counts beside the existing position and save state. At narrow widths the labels shorten while accessibility retains the full counts. A source edit or workspace switch retires the reading.

Pane and gutter dividers attach the same resize grip to a fixed layout slot.
The drag uses global translation from its starting value so moving the divider
under the pointer does not compound the delta. The macOS cursor rectangle
gives the native resize cursor without taking pointer events away from SwiftUI.

The iOS navigation view presents one existing pane at a time. Selecting a
bottom tab calls the owning group's ordinary activation path, so opting into
the desktop layout can reveal the same split tree. The Files drawer layers
the existing tree over the active pane. Both tab strips reserve a fixed region
for pins and only scroll the remaining headers.

<ui:copy id="simple-80f4e5a1a0-1">
struct PaneStatusBar<Content: View>: View {
    @ViewBuilder var content: () -> Content

    var body: some View {
        HStack(spacing: 8, content: content)
            .font(.caption).lineLimit(1)
            .buttonStyle(.borderless)
            .padding(.horizontal, 8)
            .frame(maxWidth: .infinity, alignment: .leading)
            .frame(height: 26)
            .background(Color.primary.opacity(0.04))
            .overlay(alignment: .top) { Divider() }
    }
}

// The grip paints inside the separator. Its interaction area and layout
// stay fixed while hover or an active drag changes the paint.
struct StableResizeDrag: ViewModifier {
    let value: Double
    let horizontal: Bool
    let scale: Double
    let limits: ClosedRange<Double>
    let resize: (Double) -> Void
    @State private var start: Double?
    @GestureState private var dragging = false

    init(value: Double, horizontal: Bool, scale: Double, limits: ClosedRange<Double>, resize: @escaping (Double) -> Void) {
        self.value = value
        self.horizontal = horizontal
        self.scale = scale
        self.limits = limits
        self.resize = resize
    }

    static func target(start: Double, translation: Double, scale: Double, limits: ClosedRange<Double>) -> Double {
        min(limits.upperBound, max(limits.lowerBound, start + translation * scale))
    }

    func body(content: Content) -> some View {
        content
            .overlay {
                ZStack {
                    Rectangle().fill(dragging ? Color(red: 0.086, green: 0.53, blue: 1) : .clear)
                    HStack(spacing: 2) {
                        ForEach(0..<3) { _ in
                            Circle().frame(width: 2, height: 2)
                        }
                    }
                    .fixedSize()
                    .foregroundStyle(dragging ? Color.white : Color.secondary)
                    .rotationEffect(.degrees(horizontal ? 90 : 0))
                }
                .allowsHitTesting(false)
                .accessibilityHidden(true)
            }
            #if os(macOS)
            .background { ResizeCursor(horizontal: horizontal).accessibilityHidden(true) }
            #endif
            .contentShape(Rectangle())
            .gesture(DragGesture(minimumDistance: 0, coordinateSpace: .global)
            .updating($dragging) { _, active, _ in active = true }
            .onChanged { sample in
                let baseline = start ?? value
                start = baseline
                let translation = horizontal ? sample.translation.width : sample.translation.height
                let next = Self.target(start: baseline, translation: translation, scale: scale, limits: limits)
                guard next != value else { return }
                var transaction = Transaction(animation: nil)
                transaction.disablesAnimations = true
                withTransaction(transaction) { resize(next) }
            }
            .onEnded { _ in start = nil })
            .onChange(of: dragging) { _, active in if !active { start = nil } }
    }
}

#if os(macOS)
private struct ResizeCursor: NSViewRepresentable {
    let horizontal: Bool

    func makeNSView(context: Context) -> CursorView { CursorView() }

    func updateNSView(_ view: CursorView, context: Context) {
        view.cursor = horizontal ? .resizeLeftRight : .resizeUpDown
        view.window?.invalidateCursorRects(for: view)
    }

    final class CursorView: NSView {
        var cursor = NSCursor.resizeLeftRight
        override func resetCursorRects() { addCursorRect(visibleRect, cursor: cursor) }
        override func hitTest(_ point: NSPoint) -> NSView? { nil }
    }
}
#endif

private struct PinnedPaneTabs: View {
    var workspace: Workspace
    let tabs: [String]
    let active: String?
    let height: CGFloat
    let select: (String) -> Void

    var body: some View {
        HStack(spacing: 0) {
            ForEach(tabs, id: \.nativeSourceKey) { tab in
                Button { select(tab) } label: {
                    Label(workspace.label(tab), systemImage: "pin.fill")
                        .font(.caption).lineLimit(1)
                        .frame(maxWidth: .infinity, minHeight: height)
                        .contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                .help(workspace.label(tab))
                .accessibilityValue("Pinned")
                .accessibilityAddTraits(exactUTF8(active, tab) ? .isSelected : [])
                .background(exactUTF8(active, tab) ? Color.accentColor.opacity(0.15) : Color.secondary.opacity(0.08))
                .contextMenu {
                    Button("Unpin tab") { workspace.togglePin(tab) }
                    Button("Close tab") { workspace.close(tab) }
                }
            }
        }
    }
}

#if os(iOS)
private struct MobilePaneView: View {
    var workspace: Workspace
    @Binding var drawerOpen: Bool
    @Environment(\.accessibilityReduceMotion) private var reducedMotion

    private func setDrawer(_ open: Bool) {
        withAnimation(reducedMotion ? nil : .easeOut(duration: 0.16)) { drawerOpen = open }
    }

    var body: some View {
        let groups = workspace.layout.groups()
        let destinations = groups.flatMap { group in group.tabs.filter { $0 != "files" }.map { (tab: $0, group: group.id) } }
        let active = workspace.activeTab
        let pinned = destinations.filter { workspace.pinnedTabs.contains($0.tab.nativeSourceKey) }
        let unpinned = destinations.filter { !workspace.pinnedTabs.contains($0.tab.nativeSourceKey) }
        let pane = PaneView(workspace: workspace, id: workspace.focused)
        let select: (String) -> Void = { tab in
            if let destination = destinations.first(where: { exactUTF8($0.tab, tab) }) {
                workspace.show(tab, in: destination.group)
            }
        }
        GeometryReader { geometry in
            ZStack(alignment: .leading) {
                VStack(spacing: 0) {
                    pane.content(active == "files" ? nil : active, compact: true)
                        .frame(maxWidth: .infinity, maxHeight: .infinity)
                    Divider()
                    HStack(spacing: 0) {
                        Button { setDrawer(!drawerOpen) } label: {
                            Label("Files", systemImage: "folder").labelStyle(.iconOnly)
                                .frame(width: 52, height: 48)
                        }
                        .accessibilityLabel("Files")
                        Divider().frame(height: 28)
                        if !pinned.isEmpty {
                            PinnedPaneTabs(workspace: workspace, tabs: pinned.map { $0.tab }, active: active, height: 48, select: select)
                                .frame(width: min(max(0, geometry.size.width - 52) * 0.6, CGFloat(pinned.count) * 120))
                        }
                        ScrollViewReader { reader in
                            ScrollView(.horizontal) {
                                HStack(spacing: 0) {
                                    ForEach(unpinned.map { $0.tab }, id: \.nativeSourceKey) { tab in
                                        Button { select(tab) } label: {
                                            Text(workspace.label(tab)).lineLimit(1)
                                                .padding(.horizontal, 12).frame(height: 48)
                                                .frame(maxWidth: 170)
                                        }
                                        .buttonStyle(.plain)
                                        .accessibilityAddTraits(exactUTF8(active, tab) ? .isSelected : [])
                                        .background(exactUTF8(active, tab) ? Color.accentColor.opacity(0.15) : Color.clear)
                                        .contextMenu {
                                            Button("Pin tab") { workspace.togglePin(tab) }
                                            Button("Close tab") { workspace.close(tab) }
                                        }
                                        .id(tab.nativeSourceKey)
                                    }
                                }
                            }
                            .scrollIndicators(.hidden)
                            .onChange(of: active.map(NativeSourceKey.init), initial: true) { _, key in
                                if let key { reader.scrollTo(key) }
                            }
                            .onChange(of: unpinned.map { $0.tab.nativeSourceKey }) { _, _ in
                                if let active { reader.scrollTo(active.nativeSourceKey) }
                            }
                        }
                    }
                    .font(.subheadline)
                }
                .accessibilityHidden(drawerOpen)
                if drawerOpen {
                    Color.black.opacity(0.32).onTapGesture { setDrawer(false) }.accessibilityHidden(true)
                        .transition(.opacity)
                    VStack(spacing: 0) {
                        HStack {
                            Text("Files").font(.headline).accessibilityAddTraits(.isHeader)
                            Spacer()
                            Button { setDrawer(false) } label: {
                                Image(systemName: "xmark").frame(width: 44, height: 44)
                            }.accessibilityLabel("Close Files")
                        }.padding(.leading, 12)
                        Divider()
                        pane.content("files", onOpenFile: { setDrawer(false) })
                    }
                    .frame(width: min(geometry.size.width * 0.85, 352))
                    .background(.background)
                    .transition(.move(edge: .leading))
                    .accessibilityAction(.escape) { setDrawer(false) }
                }
            }
        }
        .onChange(of: active.map(NativeSourceKey.init), initial: true) { _, _ in
            if workspace.activeTab == "files", let group = groups.first(where: { $0.active != nil && $0.active != "files" }) {
                workspace.focused = group.id
            }
        }
    }
}
#endif

struct PaneView: View {
    var workspace: Workspace
    let id: String
    @Environment(\.accessibilityReduceMotion) private var reducedMotion
    @State private var dropBefore: NativeSourceKey?
    @State private var paneEdge: String?
    @State private var tabFrames: [NativeSourceKey: CGRect] = [:]
    var body: some View {
        if let node = workspace.layout.nodes[id] {
            if let first = node.first, let second = node.second {
                GeometryReader { geometry in
                    let horizontal = node.axis == "horizontal"
                    let hidden = workspace.collapsedFilesPane
                    let firstHidden = hidden == first
                    let secondHidden = hidden == second
                    let separator: CGFloat = firstHidden || secondHidden ? 0 : 6
                    let length = max(0, (horizontal ? geometry.size.width : geometry.size.height) - separator)
                    let firstSize = firstHidden ? 0 : secondHidden ? length : length * node.ratio
                    if horizontal {
                        HStack(spacing: 0) {
                            AnyView(PaneView(workspace: workspace, id: first)).frame(width: firstSize)
                                .clipped().accessibilityHidden(firstHidden).allowsHitTesting(!firstHidden)
                            handle(node, length: length, horizontal: true).frame(width: separator)
                                .accessibilityHidden(separator == 0).allowsHitTesting(separator > 0)
                            AnyView(PaneView(workspace: workspace, id: second)).frame(width: secondHidden ? 0 : nil)
                                .clipped().accessibilityHidden(secondHidden).allowsHitTesting(!secondHidden)
                        }
                    } else {
                        VStack(spacing: 0) {
                            AnyView(PaneView(workspace: workspace, id: first)).frame(height: firstSize)
                                .clipped().accessibilityHidden(firstHidden).allowsHitTesting(!firstHidden)
                            handle(node, length: length, horizontal: false).frame(height: separator)
                                .accessibilityHidden(separator == 0).allowsHitTesting(separator > 0)
                            AnyView(PaneView(workspace: workspace, id: second)).frame(height: secondHidden ? 0 : nil)
                                .clipped().accessibilityHidden(secondHidden).allowsHitTesting(!secondHidden)
                        }
                    }
                }
            } else {
                VStack(spacing: 0) {
                    GeometryReader { geometry in
                        let pinned = node.tabs.filter { workspace.pinnedTabs.contains($0.nativeSourceKey) }
                        let unpinned = node.tabs.filter { !workspace.pinnedTabs.contains($0.nativeSourceKey) }
                        HStack(spacing: 0) {
                            if !pinned.isEmpty {
                                PinnedPaneTabs(workspace: workspace, tabs: pinned, active: node.active, height: 28) {
                                    workspace.show($0, in: id)
                                }.frame(width: min(geometry.size.width * 0.6, CGFloat(pinned.count) * 120))
                            }
                            ScrollViewReader { tabs in
                            ScrollView(.horizontal) {
                                HStack(spacing: 0) {
                                    ForEach(unpinned, id: \.nativeSourceKey) { tab in
                                        let file = workspace.fileTabTarget(tab)
                                        let decoration = FileNameDecoration(workspace: workspace, path: file?.path)
                                        let label = workspace.label(tab)
                                        let actions = file.map { fileMenuActions(workspace: workspace, file: $0, tab: tab) } ?? []
                                        HStack(spacing: 0) {
                                            Image(systemName: workspace.tabIcon(tab)).imageScale(.small).accessibilityHidden(true)
                                            #if os(macOS)
                                            MacTabLabel(tab: tab, label: label, description: decoration.description, git: decoration.git,
                                                        problem: decoration.problem, actions: actions, activate: {
                                                workspace.show(tab, in: id)
                                            }, dragging: { workspace.draggingTab = $0 }).fixedSize(horizontal: true, vertical: false).frame(height: 28)
                                            #else
                                            Button { workspace.show(tab, in: id) } label: {
                                                Text(label).underline(decoration.problem, color: .red)
                                                    .foregroundStyle(decoration.git ? Color.orange : Color.primary)
                                            }
                                                .accessibilityValue(decoration.description)
                                                .contextMenu { FileMenuButtons(actions: actions) }
                                                .accessibilityAddTraits(exactUTF8(node.active,tab) ? .isSelected : [])
                                            #endif
                                            Button("×") { workspace.close(tab) }.accessibilityLabel("Close \(workspace.label(tab))")
                                        }.padding(.horizontal, 5).frame(height: 28).id(tab.nativeSourceKey)
                                            .animation(SimpleMotion.animation(100, reduced: reducedMotion)) {
                                                $0.background(exactUTF8(node.active,tab) ? Color.accentColor.opacity(0.12) : Color.clear)
                                            }
                                            .overlay(alignment: .top) { if exactUTF8(node.active,tab) { Rectangle().fill(Color.accentColor).frame(height: 2) } }
                                            .overlay(alignment: .leading) { if dropBefore==tab.nativeSourceKey { Rectangle().fill(Color.accentColor).frame(width: 2) } }
                                            #if os(macOS)
                                            .background(GeometryReader { geometry in
                                                Color.clear.preference(key: TabFramePreference.self, value: [tab.nativeSourceKey: geometry.frame(in: .named("tabs-" + id))])
                                            })
                                            #else
                                            .draggable(TabDrag(tab: tab))
                                            .dropDestination(for: TabDrag.self) { tabs, _ in
                                                dropBefore = nil
                                                guard let dragged = tabs.first?.tab, workspace.layout.groups().contains(where: { $0.tabs.containsTab(dragged) }) else { return false }
                                                workspace.moveTab(dragged, to: id, before: tab); return true
                                            } isTargeted: { targeted in
                                                if targeted { dropBefore = tab.nativeSourceKey } else if dropBefore==tab.nativeSourceKey { dropBefore = nil }
                                            }
                                            #endif
                                    }
                                    Color.clear.frame(width: 20, height: 28).contentShape(Rectangle())
                                }
                            }.frame(height: 29).background(.quaternary.opacity(0.4))
                                .onChange(of: node.active.map(NativeSourceKey.init), initial: true) { _, active in if let active { tabs.scrollTo(active) } }
                                .onChange(of: unpinned.map(NativeSourceKey.init)) { _, _ in if let active = node.active { tabs.scrollTo(active.nativeSourceKey) } }
                                .onChange(of: workspace.tabRevealRequest) { _, _ in if workspace.focused == id, let active = node.active { tabs.scrollTo(active.nativeSourceKey) } }
                                .onChange(of: node.active.map { workspace.label($0) }) { _, _ in if let active = node.active { tabs.scrollTo(active.nativeSourceKey) } }
                                #if os(macOS)
                                .coordinateSpace(name: "tabs-" + id)
                                .onPreferenceChange(TabFramePreference.self) { tabFrames = $0 }
                                .overlay {
                                    MacDropSurface(hover: { point in
                                            dropBefore = point.flatMap { point in node.tabs.first { tabFrames[$0.nativeSourceKey]?.contains(point) == true }?.nativeSourceKey }
                                        }, drop: { tab, point in
                                            let before = node.tabs.first { tabFrames[$0.nativeSourceKey]?.contains(point) == true }
                                            workspace.moveTab(tab, to: id, before: before)
                                            workspace.draggingTab = nil; dropBefore = nil; return true
                                        })
                                }
                                #else
                                .dropDestination(for: TabDrag.self) { tabs, _ in
                                    guard let tab = tabs.first?.tab, workspace.layout.groups().contains(where: { $0.tabs.containsTab(tab) }) else { return false }
                                    dropBefore = nil
                                    workspace.moveTab(tab, to: id); return true
                                }
                                #endif
                            }
                        }
                    }.frame(height: 29)
                    Divider()
                    GeometryReader { geometry in
                        content(node.active).frame(width: geometry.size.width, height: geometry.size.height)
                            .contentShape(Rectangle()).simultaneousGesture(TapGesture().onEnded { workspace.focused = id })
                            #if os(macOS)
                            .overlay {
                                MacDropSurface(isPaneEdge: true, hover: { point in
                                        paneEdge = point.map { dropEdge($0.x / max(1, geometry.size.width), $0.y / max(1, geometry.size.height)) ?? "center" }
                                    }, drop: { tab, point in
                                        paneEdge = nil
                                        guard workspace.layout.groups().contains(where: { $0.id == id }), workspace.layout.groups().contains(where: { $0.tabs.containsTab(tab) }) else { return false }
                                        if let edge = dropEdge(point.x / max(1, geometry.size.width), point.y / max(1, geometry.size.height)) {
                                            guard workspace.dockTab(tab, to: id, edge: edge) else { return false }
                                        } else { workspace.moveTab(tab, to: id) }
                                        workspace.draggingTab = nil; return true
                                    })
                            }
                            #else
                            .onDrop(of: [UTType.hickoryTab.identifier], delegate: PaneEdgeDrop(workspace: workspace, group: id, size: geometry.size, edge: $paneEdge))
                            #endif
                            .overlay(alignment: paneEdge == "left" ? .leading : paneEdge == "right" ? .trailing : paneEdge == "top" ? .top : .bottom) {
                                if let edge = paneEdge {
                                    Rectangle().fill(Color.accentColor.opacity(0.18))
                                        .overlay { Rectangle().stroke(Color.accentColor, lineWidth: 2) }
                                        .frame(width: geometry.size.width * ((edge == "left" || edge == "right") ? 0.5 : 1),
                                               height: geometry.size.height * ((edge == "top" || edge == "bottom") ? 0.5 : 1))
                                        .modifier(SimpleReveal(milliseconds: 80))
                                        .allowsHitTesting(false)
                                }
                            }
                    }
                }.buttonStyle(SimpleChromeButtonStyle()).clipped().onChange(of: workspace.draggingTab) { _, tab in
                    if tab == nil { paneEdge = nil; dropBefore = nil }
                }
            }
        }
    }
    private func handle(_ node: PaneNode, length: Double, horizontal: Bool) -> some View {
        Rectangle().fill(.quaternary)
            .modifier(StableResizeDrag(value: node.ratio, horizontal: horizontal, scale: 1 / max(1, length), limits: 0.1...0.9) {
                workspace.layout.resize(id, ratio: $0)
            })
            .accessibilityLabel("Resize panes")
            .accessibilityAdjustableAction { direction in
                workspace.layout.resize(id, ratio: node.ratio + (direction == .increment ? 0.05 : -0.05))
            }
    }
    @ViewBuilder fileprivate func content(_ tab: String?, compact: Bool = false, onOpenFile: (() -> Void)? = nil) -> some View {
        if tab.flatMap({NativeTabIdentity(address:$0).utility}) == .files {
            VStack(spacing: 0) {
                ScrollView(.vertical) {
                    VStack(alignment: .leading, spacing: 0) { FileRows(nodes: [FileNode(name: workspace.filesRoot, path: "", dir: true, children: workspace.rootFiles)], workspace: workspace, onOpenFile: onOpenFile).id(workspace.sourceNavigationEpoch) }.padding(5).frame(maxWidth: .infinity, alignment: .leading)
                }.accessibilityLabel("Files")
                let folder = workspace.openFolderPath.isEmpty ? workspace.filesRoot : workspace.openFolderPath
                PaneStatusBar {
                    Text(folder).help(folder)
                    Spacer(minLength: 0)
                    Button("New Project Here…") { workspace.requestProject(in: workspace.openFolderPath) }
                        .disabled(workspace.sourceWorkspaceID == nil || workspace.windowConnectionLost)
                    if workspace.filesRefreshing {
                        Text("Refreshing…").layoutPriority(1)
                    } else if !workspace.filesRefreshError.isEmpty {
                        Text("Couldn’t refresh").help(workspace.filesRefreshError).layoutPriority(1)
                        Button("Retry") { Task { await workspace.refresh() } }.accessibilityLabel("Retry Files refresh").layoutPriority(2)
                    }
                }
            }
        } else if tab.flatMap({NativeTabIdentity(address:$0).utility}) == .commit {
            GitReviewView(workspace: workspace, commitPane: true)
        } else if tab.flatMap({NativeTabIdentity(address:$0).utility}) == .terminal {
            TerminalPane(engine: workspace.engine, session: workspace.terminal)
        } else if tab.flatMap({NativeTabIdentity(address:$0).utility}) == .debugTerminal {
            TerminalPane(engine: workspace.engine, session: workspace.debugTerminal)
        } else if tab.flatMap({NativeTabIdentity(address:$0).utility}) == .agentHistory {
            let epoch = workspace.sourceNavigationEpoch
            let root = workspace.sourceRootAddress, id = workspace.sourceWorkspaceID
            NativeAgentHistoryPane(session: workspace.agent, engine: workspace.engine, current: {
                workspace.sourceNavigationEpoch == epoch && exactUTF8(workspace.sourceRootAddress, root)
                    && exactUTF8(workspace.sourceWorkspaceID, id)
            }) { workspace.openConversation($0) }.id([epoch.uuidString, root ?? "", id ?? ""])
        } else if let session = workspace.agentSession(tab) {
            let epoch = workspace.sourceNavigationEpoch, root = workspace.sourceRootAddress, id = workspace.sourceWorkspaceID
            AgentPane(engine: workspace.engine, session: session, newConversation: { workspace.openConversation($0, fork: $1, origin: session) }, debugger: workspace.debugger, workspaceAddress: root, workspaceID: id, reviewPatch: { buffer, source, line in
                Task { await workspace.agentProposals.prepareRecordedPatch(workspace, message: buffer, source: source, openingLine: line) }
            }, openProjectProposals: {
                Task { await workspace.agentProposals.open(workspace) }
            }, workspaceEpoch: epoch, workspaceCurrent: { [weak workspace] in
                guard let workspace else { return false }
                return workspace.sourceNavigationEpoch == epoch && exactUTF8(workspace.sourceRootAddress, root)
                    && exactUTF8(workspace.sourceWorkspaceID, id)
            }).id(ObjectIdentifier(session)).onAppear{workspace.configureAgentContext()}
        } else if let tab, let path = NativeTabIdentity(address: tab).sourcePath,
                  let type = nativeMediaKind(path) {
            NativeMediaPreview(url: workspace.engine?.mediaURL(path), name: path, video: type.hasPrefix("video/")).id(path)
        } else if let tab, let buffer = workspace.bufferForTab(tab) {
            let session = workspace.engine?.session
            let origin = workspace.engine?.origin
            VStack(spacing: 0) {
                LanguageEditor(showRunTerminal: { id in
                    guard let session, workspace.engine?.session === session else { return }
                    workspace.terminal.id = id
                    workspace.showUtility(.terminal)
                }, buffer: buffer, debugger: workspace.debugger, buildWorkspace: workspace)
                    .modifier(GitEditorComparisonTask(buffer: buffer)).id(buffer.id)
                NativeEmbeddedMedia(buffer: buffer, engine: workspace.engine)
                if !buffer.error.isEmpty { Text(buffer.error).font(.caption).foregroundStyle(.red).padding(6).textSelection(.enabled) }
                PaneStatusBar {
                    Text(editorPosition(buffer))
                    Spacer(minLength: 0)
                    NativeAuthorshipLegend(buffer: buffer)
                    NativeInstructionInspection(buffer: buffer, workspace: workspace, current: {
                        workspace.engine?.session === session && workspace.engine?.origin == origin && workspace.bufferForTab(tab) === buffer
                    })
                    NativeSpecificationCoverageInspection(buffer: buffer, workspace: workspace, current: {
                        workspace.engine?.session === session && workspace.engine?.origin == origin && workspace.bufferForTab(tab) === buffer
                    }).id(buffer.id)
                    Text(editorSaveState(buffer)).layoutPriority(1)
                }
            }
            .modifier(RecordedAuthorshipTask(buffer: buffer, engine: workspace.engine, current: {
                workspace.engine?.session === session && workspace.engine?.origin == origin && workspace.bufferForTab(tab) === buffer
            }))
        } else {
            VStack(spacing: 0) {
                Text(compact ? "Open a file from Files" : "Open a file or move a tab here").foregroundStyle(.secondary).font(.callout)
                    .frame(maxWidth: .infinity, maxHeight: .infinity)
                PaneStatusBar { EmptyView() }
            }
        }
    }
}
</ui:copy>

## Revalidate an asynchronously loaded drop

A provider reply may arrive after the destination has changed. Decode its custom tab representation, then ask the current layout to validate that the target is still a leaf and the source still exists. Focus the new group only when docking succeeds. Hover and drop each calculate pane-local edges; the preview never authorizes a split by itself.

<ui:copy id="simple-apple-pane-edge-drop">
@MainActor private struct PaneEdgeDrop: DropDelegate {
    var workspace: Workspace
    var group: String
    var size: CGSize
    @Binding var edge: String?
    private func selected(_ info: DropInfo) -> String? {
        guard size.width > 0, size.height > 0, (0...size.width).contains(info.location.x), (0...size.height).contains(info.location.y) else { return nil }
        return dropEdge(info.location.x / size.width, info.location.y / size.height) ?? "center"
    }
    func validateDrop(info: DropInfo) -> Bool { info.hasItemsConforming(to: [UTType.hickoryTab.identifier]) }
    func dropEntered(info: DropInfo) { edge = selected(info) }
    func dropUpdated(info: DropInfo) -> DropProposal? { edge = selected(info); return DropProposal(operation: .move) }
    func dropExited(info: DropInfo) { edge = nil }
    func performDrop(info: DropInfo) -> Bool {
        edge = nil
        guard let selected = selected(info), let provider = info.itemProviders(for: [UTType.hickoryTab.identifier]).first else { return false }
        provider.loadDataRepresentation(forTypeIdentifier: UTType.hickoryTab.identifier) { data, _ in
            guard let data, let payload = try? JSONDecoder().decode(TabDrag.self, from: data) else { return }
            let tab = payload.tab
            Task { @MainActor in
                guard workspace.layout.groups().contains(where: { $0.id == group }), workspace.layout.groups().contains(where: { $0.tabs.containsTab(tab) }) else { return }
                if selected == "center" { workspace.moveTab(tab, to: group) }
                else { workspace.dockTab(tab, to: group, edge: selected) }
            }
        }
        return true
    }
}
</ui:copy>

## Keep file browsing independent of pane drops

Files opens source through the workspace and keeps the full filename visible when the pane is narrow. Pass the pane width into the rows through a vertical scroll view and let long labels grow in height. Resizing the Files pane uses the ordinary split control. **Toggle Files pane** gives the neighboring document the width temporarily. Measure both children in the same split so the native editor and its undo history stay mounted.

SwiftUI keeps its native disclosure and buttons. A noninteractive overlay occupies the child indentation, follows the measured subtree height, and stops at the last sibling's first text line. Wrapping a filename therefore extends the branch without moving neighboring rows; system secondary color follows appearance changes.

Manifest rows host package inspection beside the file button. Opening the
popover requests the saved workspace inventory independently of file opening.
Bind the result to the session, workspace and source navigation epoch so a
late reply cannot describe the same row in a newly opened workspace. Restore
submits the inspected manifest hash once per explicit action. The row owns
the pending state across popover dismissal, and a confirmed terminal is
adopted only while the originating workspace is still open.

Package changes use the provider's manifest-only plan. Verify the saved
preimage, acquire its ordinary source editor and offer the patch to the
workspace review. Dismissing the popover cancels preparation. The review
owns Apply and Undo, and the ordinary guarded Save publishes the draft.

Solution rows load their project list in the same floating Files action.
Opening a listed member uses the normal editor. Build sends the inspected
fingerprint and an optional saved configuration. The row retains an outstanding
build across dismissal and adopts the returned Terminal only in the original
workspace.

Membership planning uses the saved solution fingerprint even when the solution
is empty and has no build action. Dismissing Projects cancels preparation.
Only an acquired editor with the exact saved preimage can enter source review,
where Apply creates a draft and the ordinary guarded Save writes the file.

Project and package requests recheck the workspace session, navigation epoch
and identity on the main actor before publishing results. Local guard functions
need explicit actor isolation even when declared inside an actor-isolated task.

A row and a source tab share the same system file icon, actions, and status. On macOS
the tab label owns secondary clicks in AppKit alongside its native drag loop.
Rows and touch tabs use the SwiftUI context menu. Both routes keep review tied
to the clicked file and workspace epoch.

<ui:copy id="simple-apple-file-rows">
private struct FileNameDecoration {
    let dirty: Bool
    let git: Bool
    let problem: Bool
    @MainActor init(workspace: Workspace, path: String?) {
        dirty = path.flatMap { workspace.buffers[$0]?.dirty } ?? false
        git = path.map(workspace.fileHasUncommittedChanges) ?? false
        problem = path.map(workspace.fileHasProblems) ?? false
    }
    var description: String {
        [dirty ? "Unsaved changes" : nil, git ? "Uncommitted changes" : nil, problem ? "Problems reported" : nil]
            .compactMap { $0 }.joined(separator: ", ")
    }
}

private struct FileMenuAction {
    let label: String
    var enabled = true
    var destructive = false
    let perform: () -> Void
}

@MainActor private func fileMenuActions(workspace: Workspace, file: FileNode, tab: String? = nil) -> [FileMenuAction] {
    let target = Workspace.FileMenuTarget(epoch: workspace.sourceNavigationEpoch, file: file)
    let writable = workspace.fileMenuWritable(file)
    return [
        FileMenuAction(label: tab == nil ? "Open file" : "Close tab") {
            if let tab { workspace.close(tab) } else { Task { await workspace.open(file) } }
        },
        FileMenuAction(label: "Copy relative path") {
            #if os(macOS)
            NSPasteboard.general.clearContents()
            NSPasteboard.general.setString(file.path, forType: .string)
            #else
            UIPasteboard.general.string = file.path
            #endif
        },
        FileMenuAction(label: "File history") {
            workspace.showReview = false; workspace.showAttribution = false
            workspace.gitHistory.close()
            workspace.gitHistory = GitHistoryModel(request: .log(file.path))
            workspace.showHistory = true
        },
        FileMenuAction(label: "Rename…", enabled: writable) {
            workspace.fileRenameName = file.name
            workspace.fileRename = target
        },
        FileMenuAction(label: "Delete…", enabled: writable, destructive: true) {
            Task { await workspace.reviewFileAction(target) }
        },
    ]
}

private struct FileMenuButtons: View {
    let actions: [FileMenuAction]
    var body: some View {
        ForEach(actions, id: \.label) { action in
            Button(action.label, role: action.destructive ? .destructive : nil, action: action.perform)
                .disabled(!action.enabled)
        }
    }
}

struct FileRows: View {
    let nodes: [FileNode]
    var workspace: Workspace
    var nested = false
    var onOpenFile: (() -> Void)? = nil
    @State private var expansion: [String: Bool] = [:]
    private func label(_ node: FileNode) -> some View {
        let count = workspace.specificationCount(node.path)
        let decoration = FileNameDecoration(workspace: workspace, path: node.dir ? nil : node.path)
        return HStack(spacing: 4) {
            if !node.dir {
                Image(systemName: Workspace.fileIcon).imageScale(.small).accessibilityHidden(true)
            }
            Text(node.name + (decoration.dirty ? " *" : ""))
                .underline(decoration.problem, color: .red)
                .foregroundStyle(decoration.git ? Color.orange : Color.primary)
                .fixedSize(horizontal: false, vertical: true)
                .frame(maxWidth: .infinity, alignment: .leading)
            Text(count.map(String.init) ?? "").monospacedDigit().foregroundStyle(.secondary)
                .frame(width: 30, alignment: .trailing).accessibilityHidden(true)
        }
        .accessibilityElement(children: .combine)
        .accessibilityValue([decoration.description, count.map { "\($0) matching coverage \($0 == 1 ? "entry" : "entries")" } ?? ""]
            .filter { !$0.isEmpty }.joined(separator: ", "))
    }
    var body: some View {
        let epoch = workspace.sourceNavigationEpoch
        ForEach(nodes) { node in
            VStack(alignment: .leading, spacing: 0) {
                if node.dir {
                    DisclosureGroup(isExpanded: Binding(get: {
                        expansion[node.path] ?? (node.path.isEmpty || workspace.openFolderPath == node.path || workspace.openFolderPath.hasPrefix(node.path + "/"))
                    }, set: { expansion[node.path] = $0 })) {
                        AnyView(FileRows(nodes: node.children ?? [], workspace: workspace, nested: true, onOpenFile: onOpenFile))
                    } label: {
                        label(node).contextMenu {
                            Button("New file…") { expansion[node.path] = true; workspace.requestFolderCreation(node.path, epoch: epoch) }
                                .disabled(workspace.sourceWorkspaceID == nil || workspace.windowConnectionLost)
                            Button("New folder…") { expansion[node.path] = true; workspace.requestFolderCreation(node.path, epoch: epoch, directory: true) }
                                .disabled(workspace.sourceWorkspaceID == nil || workspace.windowConnectionLost)
                            ForEach(workspace.folderFileTemplates) { template in
                                Button("New " + template.label + "…") { expansion[node.path] = true; workspace.requestFolderCreation(node.path, epoch: epoch, template: template) }
                                    .disabled(workspace.sourceWorkspaceID == nil || workspace.windowConnectionLost)
                            }
                            Button("New Project Here…") { workspace.requestProject(in: node.path) }
                        }
                    }
                    .padding(.vertical, 2)
                } else {
                    HStack(spacing: 4) {
                        Button {
                            onOpenFile?()
                            Task { await workspace.open(node) }
                        } label: {
                            label(node).frame(minHeight: 23)
                        }
                        .help(node.path)
                        .contextMenu { FileMenuButtons(actions: fileMenuActions(workspace: workspace, file: node)) }
                        .accessibilityIdentifier(node.path)
                        FileProjectRail(node: node, workspace: workspace)
                            .id(workspace.sourceNavigationEpoch)
                    }
                }
            }
            .padding(.leading, nested ? 12 : 0)
            .overlay(alignment: .topLeading) {
                if nested {
                    GeometryReader { geometry in
                        Path { path in
                            let y: CGFloat = 13
                            path.move(to: CGPoint(x: 4, y: 0))
                            path.addLine(to: CGPoint(x: 4, y: node.id == nodes.last?.id ? y : geometry.size.height))
                            path.move(to: CGPoint(x: 4, y: y))
                            path.addLine(to: CGPoint(x: 11, y: y))
                        }.stroke(Color.secondary.opacity(0.45), lineWidth: 1)
                    }.allowsHitTesting(false).accessibilityHidden(true)
                }
            }
        }
    }
}
// A combined file row keeps one action slot. The existing readers remain
// anchored to their buttons within the floating action grid.
private struct FileProjectRail: View {
    let node: FileNode
    let workspace: Workspace
    @State private var overflow = false

    var body: some View {
        let count = [node.project_members, node.project_packages, node.project_profile]
            .filter { $0 == true }.count
        if count > 1 {
            Button { overflow.toggle() } label: { Image(systemName: "ellipsis") }
                .buttonStyle(.plain)
                .help("More actions for \(node.name)")
                .accessibilityLabel("More actions for \(node.name)")
                .popover(isPresented: $overflow) {
                    HStack(spacing: 12) { actions }
                        .padding(10)
                        .presentationCompactAdaptation(.popover)
                }
        } else if count == 1 {
            actions
        }
    }

    @ViewBuilder private var actions: some View {
        if node.project_members == true { FileProjectsButton(node: node, workspace: workspace) }
        if node.project_packages == true { FilePackagesButton(node: node, workspace: workspace) }
        if node.project_profile == true {
            let saved = workspace.performancePathSaved(node.path)
            Button {
                if workspace.openPerformanceProfiles(project: node) { overflow = false }
            } label: { Image(systemName: "stopwatch") }
                .buttonStyle(.plain)
                .help(saved ? "Profile \(node.name)" : "Save \(node.name) before profiling")
                .accessibilityLabel("Profile \(node.name)")
                .disabled(workspace.engine == nil || !saved)
        }
    }
}

private struct FileProjectsButton: View {
    let node: FileNode
    let workspace: Workspace
    @State private var open = false
    @State private var building = false
    @State private var attempted = false
    @State private var buildError: String?

    private var saved: Bool {
        guard let buffer = workspace.buffers[node.path] else { return true }
        return !buffer.dirty && !buffer.saving && !buffer.resourceDeleted
    }

    var body: some View {
        Button {
            attempted = false
            open = true
        } label: { Image(systemName: "folder.badge.gearshape") }
            .buttonStyle(.plain)
            .help("Projects in \(node.name)")
            .accessibilityLabel("Projects in \(node.name)")
            .disabled(workspace.engine == nil || workspace.sourceWorkspaceID == nil)
            .popover(isPresented: $open) {
                FileProjectReading(node: node, workspace: workspace, saved: saved, building: building,
                                   attempted: attempted, buildError: buildError, build: build, close: { open = false })
                    .presentationCompactAdaptation(.popover)
            }
    }

    @MainActor private func build(_ reading: NativeProjectMembership, _ selection: NativeProjectMembership.Configuration?,
                                   _ operation: NativeProjectOperation, _ repeatTest: String?) {
        guard !building, !attempted, saved, let engine = workspace.engine,
              let identity = workspace.sourceWorkspaceID, exactUTF8(reading.workspace_id, identity) else { return }
        let epoch = workspace.sourceNavigationEpoch
        building = true
        attempted = true
        buildError = nil
        Task { @MainActor in
            defer { building = false }
            @MainActor func current() -> Bool {
                workspace.engine?.session === engine.session && workspace.sourceNavigationEpoch == epoch
                    && exactUTF8(workspace.sourceWorkspaceID, identity)
            }
            guard current(), saved else { return }
            do {
                let id = try await engine.buildProjectMembers(node.path, workspace: identity, reading: reading,
                                                              configuration: selection, operation: operation, repeatTest: repeatTest)
                guard current() else { return }
                workspace.terminal.id = id
                workspace.terminal.error = ""
                if operation != .clean {
                    workspace.readBuildProblems(manifest: node.path, terminal: id, engine: engine, workspace: identity)
                }
                workspace.showUtility(.terminal)
                open = false
            } catch {
                if current() { buildError = error.localizedDescription }
            }
        }
    }
}

private struct FileProjectReading: View {
    private struct MemberEdit: Equatable {
        let path: String
        let removing: Bool
    }
    @State private var memberPath = ""
    @State private var pendingEdit: MemberEdit?
    @State private var editError: String?

    private var canPlan: Bool {
        saved && !building && pendingEdit == nil && workspace.changes.mode == nil
    }

    let node: FileNode
    let workspace: Workspace
    let saved: Bool
    let building: Bool
    let attempted: Bool
    let buildError: String?
    let build: @MainActor (NativeProjectMembership, NativeProjectMembership.Configuration?, NativeProjectOperation, String?) -> Void
    let close: () -> Void
    @State private var reading: NativeProjectMembership?
    @State private var failure: String?
    @State private var selection: NativeProjectMembership.Configuration?
    @State private var packSelection: NativeProjectMembership.Configuration?
    @State private var testSelection: NativeProjectMembership.Configuration?
    @State private var analyzeSelection: NativeProjectMembership.Configuration?

    var body: some View {
        VStack(alignment: .leading) {
            Text(node.name).font(.headline)
            if let reading {
                ScrollView {
                    LazyVStack(alignment: .leading, spacing: 6) {
                        if reading.members.isEmpty {
                            Text("This manifest declares no projects.")
                        }
                        ForEach(reading.members.indices, id: \.self) { index in
                            let path = reading.members[index]
                            Button(path) {
                                let epoch = workspace.sourceNavigationEpoch
                                guard exactUTF8(workspace.sourceWorkspaceID, reading.workspace_id),
                                      let member = workspace.workspaceFile(path), !member.dir else { return }
                                close()
                                Task { @MainActor in
                                    guard workspace.sourceNavigationEpoch == epoch,
                                          exactUTF8(workspace.sourceWorkspaceID, reading.workspace_id) else { return }
                                    await workspace.open(member)
                                }
                            }
                            .disabled(workspace.workspaceFile(path)?.dir != false)
                            if reading.editHash != nil {
                                Button("Review removal of \(path)") { pendingEdit = MemberEdit(path: path, removing: true) }
                                    .disabled(!canPlan)
                            }
                        }
                    }
                }
                if reading.editHash != nil {
                    TextField("Existing project path", text: $memberPath)
                    Button("Review add project") { pendingEdit = MemberEdit(path: memberPath, removing: false) }
                        .disabled(!canPlan || memberPath.isEmpty)
                    if pendingEdit != nil { ProgressView("Preparing review…") }
                    if let editError { Text(editError).font(.caption) }
                    if !saved { Text("Save the manifest before editing membership.").font(.caption) }
                }
                if let test = reading.last_test {
                    Button(test.label) {
                        guard exactUTF8(workspace.sourceWorkspaceID, reading.workspace_id) else { return }
                        workspace.terminal.id = test.terminal
                        workspace.terminal.error = ""
                        workspace.showUtility(.terminal)
                        close()
                    }
                }
                if let target = reading.coverage {
                    Button("Tests and coverage") {
                        guard saved, exactUTF8(workspace.sourceWorkspaceID, reading.workspace_id) else { return }
                        close()
                        workspace.coverage.projectTarget = target
                        workspace.showCoverage = true
                    }
                    .disabled(building || !saved)
                }
                if reading.buildHash != nil {
                    if let configurations = reading.configurations, !configurations.isEmpty {
                        Picker("Build configuration", selection: $selection) {
                            Text("Default").tag(nil as NativeProjectMembership.Configuration?)
                            ForEach(configurations.indices, id: \.self) { index in
                                Text(configurations[index].label).tag(Optional(configurations[index]))
                            }
                        }
                        .disabled(building)
                    }
                    if let choices = reading.pack_configurations, !choices.isEmpty {
                        Picker("Pack configuration", selection: $packSelection) {
                            Text("Default").tag(nil as NativeProjectMembership.Configuration?)
                            ForEach(choices, id: \.self) { choice in Text(choice.label).tag(Optional(choice)) }
                        }
                        .disabled(building)
                    }
                    if let choices = reading.test_configurations, !choices.isEmpty {
                        Picker("Test configuration", selection: $testSelection) {
                            Text("Default").tag(nil as NativeProjectMembership.Configuration?)
                            ForEach(choices, id: \.self) { choice in Text(choice.label).tag(Optional(choice)) }
                        }
                        .disabled(building)
                    }
                    if let choices = reading.analyze_configurations, !choices.isEmpty {
                        Picker("Analyze configuration", selection: $analyzeSelection) {
                            Text("Default").tag(nil as NativeProjectMembership.Configuration?)
                            ForEach(choices, id: \.self) { choice in Text(choice.label).tag(Optional(choice)) }
                        }
                        .disabled(building)
                    }
                    ForEach(NativeProjectOperation.allCases.filter { reading.supports($0) }, id: \.self) { operation in
                        Button(operation.rawValue.capitalized) {
                            let configuration: NativeProjectMembership.Configuration? = switch operation {
                            case .pack where reading.pack_configurations != nil: packSelection
                            case .test where reading.test_configurations != nil: testSelection
                            case .analyze where reading.analyze_configurations != nil: analyzeSelection
                            default: selection
                            }
                            build(reading, configuration, operation, nil)
                        }
                            .disabled(building || attempted || !saved || pendingEdit != nil)
                    }
                    if reading.supports(.test), let test = reading.last_test, test.exit_code != nil {
                        Button("Rerun last test") { build(reading, nil, .test, test.terminal) }
                            .disabled(building || attempted || !saved || pendingEdit != nil)
                    }
                    if building { ProgressView("Starting…") }
                    if !saved { Text("Save the manifest before building.").font(.caption) }
                    if let buildError { Text(buildError).font(.caption) }
                }
            } else if let failure {
                Text(failure)
            } else {
                ProgressView("Reading projects…")
            }
        }
        .padding()
        .frame(idealWidth: 340, minHeight: 160, idealHeight: 280, maxHeight: 460)
        .task(id: pendingEdit) {
            if let pendingEdit { await prepare(pendingEdit) }
        }
        .task(id: workspace.sourceWorkspaceID) {
            reading = nil
            failure = nil
            selection = nil
            packSelection = nil
            testSelection = nil
            analyzeSelection = nil
            guard let engine = workspace.engine, let identity = workspace.sourceWorkspaceID else { return }
            let epoch = workspace.sourceNavigationEpoch
            @MainActor func current() -> Bool {
                !Task.isCancelled && workspace.engine?.session === engine.session
                    && workspace.sourceNavigationEpoch == epoch && exactUTF8(workspace.sourceWorkspaceID, identity)
            }
            do {
                let result = try await engine.projectMembers(node.path, workspace: identity)
                if current() { reading = result }
            } catch {
                if current() { failure = error.localizedDescription }
            }
        }
    }

    @MainActor private func prepare(_ intent: MemberEdit) async {
        defer { if !Task.isCancelled { pendingEdit = nil } }
        guard saved, !building, workspace.changes.mode == nil, let reading,
              let engine = workspace.engine, let identity = workspace.sourceWorkspaceID else { return }
        editError = nil
        let reviewSnapshot = workspace.changes.actionSnapshot
        let lease = ResourceAcquisitionLease(workspace, current: {
            !Task.isCancelled && workspace.changes.mode == nil && workspace.changes.actionSnapshot == reviewSnapshot
        })
        do {
            let edit = try await engine.planProjectMemberEdit(node.path, workspace: identity, reading: reading,
                                                             member: intent.path, removing: intent.removing)
            guard lease.current(allowing: node.path) else {
                throw EngineError(message: "The source or current review changed. Reopen Projects.")
            }
            let buffer = try await workspace.loadBuffer(node)
            guard lease.current(allowing: node.path), workspace.buffers[node.path] === buffer,
                  !buffer.dirty, !buffer.readOnly, !buffer.resourceDeleted, !buffer.saving,
                  buffer.sourceEditorState?()?.composing != true,
                  exactUTF8(buffer.text, edit.before), let saveGuard = buffer.savedGuard, !saveGuard.isEmpty else {
                throw EngineError(message: "The saved manifest changed or is read-only. Reopen Projects.")
            }
            guard let replacement = reviewedSourceReplacement(edit.before, edit.after) else {
                throw EngineError(message: "The saved manifest already matches this membership change.")
            }
            let range = ["start": languagePosition(edit.before, replacement.from),
                         "end": languagePosition(edit.before, replacement.to)]
            let patch: [String: Any] = ["range": range, "newText": replacement.text]
            let title = intent.removing ? "Remove \(intent.path)" : "Add \(intent.path)"
            try workspace.changes.offer(title, edit: ["changes": [languageURI(node.path): [patch]]],
                                        expected: [node.path: edit.before], workspace: workspace)
            close()
        } catch {
            if !Task.isCancelled { editError = error.localizedDescription }
        }
    }
}

private struct FilePackagesButton: View {
    let node: FileNode
    let workspace: Workspace
    @State private var open = false
    @State private var restorePending = false
    @State private var restoreAttempted = false
    @State private var restoreError: String?

    var body: some View {
        Button {
            restoreAttempted = false
            open = true
        } label: { Image(systemName: "shippingbox") }
            .buttonStyle(.plain)
            .help("Packages in \(node.name)")
            .accessibilityLabel("Packages in \(node.name)")
            .disabled(workspace.engine == nil || workspace.sourceWorkspaceID == nil)
            .popover(isPresented: $open) {
                FilePackageReading(node: node, workspace: workspace,
                                   restorePending: restorePending,
                                   restoreAttempted: restoreAttempted,
                                   restoreError: restoreError,
                                   startCommand: startCommand, close: { open = false })
                    .presentationCompactAdaptation(.popover)
            }
    }

    @MainActor private func startCommand(_ reading: NativePackageReading, action: NativePackageCommand) {
        guard !restorePending, !restoreAttempted, let engine = workspace.engine,
              let identity = workspace.sourceWorkspaceID, exactUTF8(reading.workspace_id, identity) else { return }
        let epoch = workspace.sourceNavigationEpoch
        restorePending = true
        restoreAttempted = true
        restoreError = nil
        Task { @MainActor in
            defer { restorePending = false }
            @MainActor func isCurrent() -> Bool {
                workspace.engine?.session === engine.session
                    && workspace.sourceNavigationEpoch == epoch && exactUTF8(workspace.sourceWorkspaceID, identity)
            }
            guard isCurrent() else { return }
            do {
                let id = try await engine.startPackageCommand(node.path, workspace: identity, reading: reading, action: action)
                guard isCurrent() else { return }
                workspace.terminal.id = id
                workspace.terminal.error = ""
                workspace.showUtility(.terminal)
                open = false
            } catch {
                guard isCurrent() else { return }
                restoreError = error.localizedDescription
            }
        }
    }
}

private struct FilePackageReading: View {
    let node: FileNode
    let workspace: Workspace
    let restorePending: Bool
    let restoreAttempted: Bool
    let restoreError: String?
    let startCommand: (NativePackageReading, NativePackageCommand) -> Void
    let close: () -> Void
    @State private var reading: NativePackageReading?
    @State private var failure: String?
    @State private var query = ""
    @State private var trail: [NativePackageReading.Identity] = []

    var body: some View {
        VStack(alignment: .leading) {
            Text(node.name).font(.headline)
            if let reading {
                ForEach(NativePackageCommand.allCases.filter { reading.commandHash($0) != nil }, id: \.self) { action in
                    Button(action == .checkUpdates && reading.updateReportHash != nil ? "Check in Terminal" : action.title) {
                        startCommand(reading, action)
                    }
                        .disabled(restorePending || restoreAttempted)
                }
                if let restoreError { Text(restoreError).font(.caption) }
                ScrollView {
                    LazyVStack(alignment: .leading, spacing: 6) {
                        if reading.editHash != nil || reading.updateReportHash != nil {
                            FilePackageEditControls(node: node, workspace: workspace, reading: reading,
                                                    restoring: restorePending, close: close)
                                .id(reading.workspace_id)
                        } else {
                            FileDeclaredPackages(reading: reading)
                        }
                        if let restore = reading.restore {
                            if restore.state == "available", let packages = restore.packages {
                                if let source = restore.source { Text(source).font(.caption) }
                                resolvedPackages(packages)
                            } else {
                                Text(restore.reason ?? "No saved restore output found.")
                            }
                        }
                    }
                }
            } else if let failure {
                Text(failure)
            } else {
                ProgressView("Reading packages…")
            }
        }
        .padding()
        .frame(idealWidth: 340, minHeight: 180, idealHeight: 360, maxHeight: 460)
        .task(id: workspace.sourceWorkspaceID) {
            reading = nil
            failure = nil
            trail = []
            guard let engine = workspace.engine, let identity = workspace.sourceWorkspaceID else { return }
            let epoch = workspace.sourceNavigationEpoch
            @MainActor func isCurrent() -> Bool {
                !Task.isCancelled && workspace.engine?.session === engine.session
                    && workspace.sourceNavigationEpoch == epoch && exactUTF8(workspace.sourceWorkspaceID, identity)
            }
            do {
                let result = try await engine.projectPackages(node.path, workspace: identity)
                if isCurrent() { reading = result }
            } catch {
                if isCurrent() { failure = error.localizedDescription }
            }
        }
    }

    @ViewBuilder private func resolvedPackages(_ packages: [NativePackageReading.Package]) -> some View {
        let tokens = query.split(whereSeparator: \.isWhitespace)
        let matches = packages.filter { package in
            tokens.allSatisfy { package.id.label.localizedCaseInsensitiveContains(String($0)) }
        }
        TextField("Search packages or targets", text: $query)
        if let selected = trail.last, let package = packages.first(where: { $0.id == selected }) {
            Text(package.label).font(.headline)
            HStack {
                if trail.count > 1 { Button("Back to package") { trail.removeLast() } }
                Button("Close dependencies") { trail = [] }
            }
            let identities = Set(packages.map(\.id))
            if let edges = package.dependencies, !edges.isEmpty {
                Text("Requires").font(.subheadline)
                ForEach(edges.indices, id: \.self) { index in
                    let edge = edges[index]
                    if let related = edge.identity(target: package.target), identities.contains(related) {
                        Button(related.label) { trail = Array(trail.suffix(99)) + [related] }
                    } else {
                        Text([edge.name, edge.requirement, "unresolved"].compactMap { $0 }.joined(separator: " · "))
                    }
                }
            }
            let parents = packages.filter { parent in
                parent.dependencies?.contains { $0.identity(target: parent.target) == selected } == true
            }
            if !parents.isEmpty {
                Text("Required by").font(.subheadline)
                ForEach(parents) { parent in
                    Button(parent.label) { trail = Array(trail.suffix(99)) + [parent.id] }
                }
            }
        }
        if matches.isEmpty { Text("No matching resolved packages.") }
        ForEach(matches) { package in
            Button(package.label) { trail = [package.id] }
        }
    }
}
private struct FileDeclaredPackages: View {
    let reading: NativePackageReading
    var canSelect = false
    var select: ((String) -> Void)?

    var body: some View {
        DisclosureGroup("Declared packages (\(reading.packages.count))") {
            ForEach(reading.packages.indices, id: \.self) { index in
                let package = reading.packages[index]
                if let select {
                    Button(package.name) { select(package.name) }
                        .accessibilityLabel("Edit \(package.name)")
                        .disabled(!canSelect)
                    let details = [package.requirement].compactMap { $0 } + package.conditions
                    if !details.isEmpty { Text(details.joined(separator: " · ")).font(.caption) }
                } else {
                    Text(([package.name, package.requirement].compactMap { $0 } + package.conditions)
                        .joined(separator: " · "))
                }
            }
        }
    }
}

private struct FilePackageEditControls: View {
    private struct Intent: Hashable {
        let id = UUID()
        let name: String
        let version: String?
        var manifest: NativePackageReviewManifest? = nil
    }

    let node: FileNode
    let workspace: Workspace
    let reading: NativePackageReading
    let restoring: Bool
    let close: () -> Void
    @State private var name = ""
    @State private var version = ""
    @State private var expanded = false
    @State private var focusVersion = false
    @FocusState private var versionFocused: Bool
    @State private var intent: Intent?
    @State private var failure: String?

    @State private var reportRequest: UUID?
    @State private var updates: [NativePackageUpdate]?
    @State private var reportFailure: String?

    @MainActor private func writable(_ buffer: DocumentBuffer) -> Bool {
        !buffer.dirty && !buffer.readOnly && !buffer.resourceDeleted && !buffer.saving
            && buffer.sourceEditorState?()?.composing != true
    }

    var body: some View {
        VStack(alignment: .leading) { controls }
            .task(id: intent) {
                guard let intent else { return }
                await prepare(intent)
            }
            .task(id: reportRequest) {
                guard let reportRequest else { return }
                await readUpdates(reportRequest)
            }
    }

    @ViewBuilder private var controls: some View {
        let packageName = name.trimmingCharacters(in: .whitespacesAndNewlines)
        let packageVersion = version.trimmingCharacters(in: .whitespacesAndNewlines)
        let canPlan = !restoring && workspace.changes.mode == nil
            && (workspace.buffers[node.path].map { writable($0) } ?? true)
        let canRead = !restoring && (workspace.buffers[node.path].map { !$0.dirty && !$0.saving } ?? true)
        if reading.updateReportHash != nil {
            Button("Check for package updates") { reportRequest = UUID() }
                .disabled(!canRead || reportRequest != nil || intent != nil)
            if reportRequest != nil { ProgressView("Checking package updates…") }
            if let reportFailure { Text(reportFailure).font(.caption) }
            if canRead, let updates {
                if updates.isEmpty { Text("No package updates reported.") }
                ForEach(updates.indices, id: \.self) { index in
                    let update = updates[index]
                    Text(update.summary)
                    if reading.editHash != nil, let reviewName = update.review_name {
                        let manifest = update.review_manifest
                        let destination = manifest.map { " in " + $0.path } ?? ""
                        let targetAvailable = manifest.map {
                            exactUTF8(reading.shared_versions, $0.path)
                                && workspace.workspaceFile($0.path).map { !$0.dir } == true
                                && (workspace.buffers[$0.path].map { writable($0) } ?? true)
                        } ?? true
                        Button("Review \(update.name) \(update.latest)\(destination)") {
                            intent = Intent(name: reviewName, version: update.latest, manifest: manifest)
                        }
                        .disabled(!canPlan || !targetAvailable || intent != nil || reportRequest != nil)
                    }
                }
            }
        }
        if reading.editHash != nil {
            packageEditFields(packageName: packageName, packageVersion: packageVersion, canPlan: canPlan)
        }
        if intent != nil { ProgressView("Preparing package change…") }
        if let failure { Text(failure).font(.caption) }
        FileDeclaredPackages(reading: reading, canSelect: canPlan && intent == nil,
                             select: reading.editHash == nil ? nil : selectPackage)
    }

    private func selectPackage(_ package: String) {
        if name != package {
            name = package
            version = ""
        }
        expanded = true
        focusVersion = true
    }

    private func packageEditFields(packageName: String, packageVersion: String, canPlan: Bool) -> some View {
        DisclosureGroup("Edit packages", isExpanded: $expanded) {
            TextField("Package name", text: $name).disabled(intent != nil)
            TextField("Version", text: $version).disabled(intent != nil)
                .focused($versionFocused)
                .onChange(of: focusVersion, initial: true) { _, requested in
                    if requested {
                        versionFocused = true
                        focusVersion = false
                    }
                }
            Button("Review add or update") { intent = Intent(name: packageName, version: packageVersion) }
                .disabled(intent != nil || !canPlan || packageName.isEmpty || packageVersion.isEmpty)
            Button("Review removal") { intent = Intent(name: packageName, version: nil) }
                .disabled(intent != nil || !canPlan || packageName.isEmpty)
            if !canPlan { Text("Save the manifest and close any open change review before editing packages.").font(.caption) }
        }
    }

    @MainActor private func readUpdates(_ request: UUID) async {
        defer { if reportRequest == request { reportRequest = nil } }
        reportFailure = nil
        updates = nil
        guard let engine = workspace.engine, let identity = workspace.sourceWorkspaceID else { return }
        let epoch = workspace.sourceNavigationEpoch
        func current() -> Bool {
            !Task.isCancelled && reportRequest == request && workspace.engine?.session === engine.session
                && exactUTF8(workspace.sourceWorkspaceID, identity) && workspace.sourceNavigationEpoch == epoch
        }
        do {
            let result = try await engine.readPackageUpdates(node.path, workspace: identity, reading: reading)
            if current() { updates = result }
        } catch {
            if current() { reportFailure = error.localizedDescription }
        }
    }

    @MainActor private func prepare(_ request: Intent) async {
        defer { if intent == request { intent = nil } }
        failure = nil
        guard let engine = workspace.engine, let identity = workspace.sourceWorkspaceID,
              exactUTF8(reading.workspace_id, identity), workspace.changes.mode == nil else { return }
        let revision = workspace.changes.actionSnapshot
        let lease = ResourceAcquisitionLease(workspace, current: {
            !Task.isCancelled && workspace.changes.mode == nil && workspace.changes.actionSnapshot == revision
        })
        do {
            let target: FileNode
            let targetReading: NativePackageReading
            if let shared = request.manifest {
                guard exactUTF8(reading.shared_versions, shared.path),
                      let file = workspace.workspaceFile(shared.path), !file.dir else {
                    throw EngineError(message: "The shared manifest is unavailable. Reopen Packages.")
                }
                target = file
                targetReading = try await engine.projectPackages(file.path, workspace: identity)
                guard lease.current(allowing: file.path), targetReading.editHash == shared.manifest_hash else {
                    throw EngineError(message: "The shared manifest changed. Reopen Packages.")
                }
            } else {
                target = node
                targetReading = reading
            }
            let edit = try await engine.planPackageEdit(target.path, workspace: identity, reading: targetReading,
                                                        name: request.name, version: request.version)
            guard lease.current(allowing: target.path) else {
                throw EngineError(message: "The source or current review changed. Open Packages again.")
            }
            let buffer = try await workspace.loadBuffer(target)
            guard lease.current(allowing: target.path), workspace.buffers[target.path] === buffer,
                  writable(buffer), exactUTF8(buffer.text, edit.before), let guardToken = buffer.savedGuard,
                  !guardToken.isEmpty else {
                throw EngineError(message: "The saved manifest changed or is read-only. Refresh Files and reopen Packages.")
            }
            guard let replacement = reviewedSourceReplacement(edit.before, edit.after) else {
                throw EngineError(message: "This package change already matches the saved manifest.")
            }
            let range = ["start": languagePosition(edit.before, replacement.from),
                         "end": languagePosition(edit.before, replacement.to)]
            let patch: [String: Any] = ["range": range, "newText": replacement.text]
            let title = request.version.map { "Set \(request.name) to \($0)" } ?? "Remove \(request.name)"
            try workspace.changes.offer(title, edit: ["changes": [languageURI(target.path): [patch]]],
                                        expected: [target.path: edit.before], workspace: workspace)
            close()
        } catch {
            if !Task.isCancelled { failure = error.localizedDescription }
        }
    }
}
</ui:copy>

## Route in-window tab drags before embedded editors receive them

The Mac tab label tracks native mouse drag/up events in its own window, with a four-point movement threshold and Escape cancellation. It resolves mounted drop surfaces in window coordinates and calls the existing layout operations on release. This feature moves tabs within one window; it does not export files or use a system pasteboard drag. The weak destination registry does not retain views or editors after layout changes.

Destinations are always mounted and pass normal hit tests through to the editor. Their native preview draws during AppKit tracking without waiting for a SwiftUI render. Tab bounds remain measured in the strip coordinate space, so one destination distinguishes insert-before from append. The destination model still validates source and target identities at release.

<ui:copy id="simple-mac-native-tab-drag">
#if os(macOS)
import AppKit
private struct TabFramePreference: PreferenceKey {
    static var defaultValue: [NativeSourceKey: CGRect] = [:]
    static func reduce(value: inout [NativeSourceKey: CGRect], nextValue: () -> [NativeSourceKey: CGRect]) { value.merge(nextValue(), uniquingKeysWith: { _, new in new }) }
}
// Native destinations stay mounted, but never intercept normal editor clicks.
@MainActor private enum NativeTabDragState {
    static let surfaces = NSHashTable<NativeTabDropView>.weakObjects()
    static func destination(_ point: NSPoint, window: NSWindow) -> (NativeTabDropView, NSPoint)? {
        for view in surfaces.allObjects where view.window === window && !view.isHiddenOrHasHiddenAncestor {
            let local = view.convert(point, from: nil)
            if view.bounds.contains(local) { return (view, local) }
        }
        return nil
    }
    static func update(_ point: NSPoint, window: NSWindow) {
        let target = destination(point, window: window)
        for view in surfaces.allObjects {
            let local = target?.0 === view ? target?.1 : nil
            view.dragPoint = local; view.hover(local); view.needsDisplay = true
        }
        window.displayIfNeeded()
    }
    static func clear() {
        for view in surfaces.allObjects { view.dragPoint = nil; view.hover(nil); view.needsDisplay = true }
    }
}
</ui:copy>

## Track movement and release in the source window

A normal click selects the tab. Crossing four points begins the in-window drag; Escape cancels it. Each move resolves the current mounted destination and each mouse-up resolves it again, so the final location determines split versus tab insertion. End cleanup clears preview state and restores the pointer even when the destination refuses the drop.

<ui:copy id="simple-mac-tab-pointer-source">
private struct MacTabLabel: NSViewRepresentable {
    var tab: String
    var label: String
    var description: String
    var git: Bool
    var problem: Bool
    var actions: [FileMenuAction]
    var activate: () -> Void
    var dragging: (String?) -> Void
    func makeNSView(context: Context) -> NativeTabLabel { NativeTabLabel() }
    func updateNSView(_ view: NativeTabLabel, context: Context) {
        view.tab = tab; view.label = label; view.activate = activate; view.dragging = dragging
        view.problem = problem; view.git = git; view.actions = actions
        view.setAccessibilityElement(true); view.setAccessibilityRole(.button); view.setAccessibilityLabel(label)
        view.setAccessibilityValue(description)
        view.invalidateIntrinsicContentSize(); view.needsDisplay = true
    }
    func sizeThatFits(_ proposal: ProposedViewSize, nsView: NativeTabLabel, context: Context) -> CGSize? { nsView.intrinsicContentSize }
}
private final class NativeTabLabel: NSView {
    var tab = "", label = ""
    var git = false
    var problem = false
    var actions: [FileMenuAction] = []
    private var shownActions: [FileMenuAction] = []
    var activate: () -> Void = {}
    var dragging: (String?) -> Void = { _ in }
    override var isFlipped: Bool { true }
    private var attributes: [NSAttributedString.Key: Any] {
        var style: [NSAttributedString.Key: Any] = [.font: NSFont.systemFont(ofSize: 13), .foregroundColor: git ? NSColor.systemOrange : NSColor.labelColor]
        if problem { style[.underlineStyle] = NSUnderlineStyle.single.rawValue; style[.underlineColor] = NSColor.systemRed }
        return style
    }
    override func menu(for event: NSEvent) -> NSMenu? {
        guard !actions.isEmpty else { return nil }
        shownActions = actions
        let menu = NSMenu()
        menu.autoenablesItems = false
        for (index, action) in shownActions.enumerated() {
            let item = NSMenuItem(title: action.label, action: #selector(performFileAction(_:)), keyEquivalent: "")
            item.tag = index; item.target = self; item.isEnabled = action.enabled
            menu.addItem(item)
        }
        return menu
    }
    @objc private func performFileAction(_ item: NSMenuItem) {
        if shownActions.indices.contains(item.tag), shownActions[item.tag].enabled { shownActions[item.tag].perform() }
    }
    override var intrinsicContentSize: NSSize { NSSize(width: ceil((label as NSString).size(withAttributes: attributes).width) + 4, height: 28) }
    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }
    override func draw(_ dirtyRect: NSRect) { (label as NSString).draw(at: NSPoint(x: 2, y: 6), withAttributes: attributes) }
    override func mouseDown(with event: NSEvent) {
        guard let window else { return }
        NSApp.activate(); window.makeKeyAndOrderFront(nil); activate()
        let start = event.locationInWindow, identity = tab
        var moved = false
        defer { if moved { NSCursor.pop() }; NativeTabDragState.clear(); dragging(nil) }
        while let next = window.nextEvent(matching: [.leftMouseDragged, .leftMouseUp, .keyDown]) {
            if next.type == .keyDown { if next.keyCode == 53 { return }; continue }
            let point = next.locationInWindow
            if !moved && hypot(point.x - start.x, point.y - start.y) >= 4 {
                moved = true; dragging(identity); NSCursor.closedHand.push()
            }
            if next.type == .leftMouseUp {
                if moved, let (target, local) = NativeTabDragState.destination(point, window: window) { _ = target.drop(identity, local) }
                return
            }
            if moved { NativeTabDragState.update(point, window: window) }
        }
    }
    override func accessibilityPerformPress() -> Bool { activate(); return true }
}
</ui:copy>

## Keep destinations transparent to normal editing

The destination view returns nil from ordinary hit testing. The drag tracker finds it explicitly by window-space bounds, so NSTextView cannot consume a tab drop and no overlay blocks selection or typing. During tracking it paints either the selected half or the entire pane for a center merge. Weak registration follows native view attachment to the window.

<ui:copy id="simple-mac-tab-drop-surfaces">
struct MacDropSurface: NSViewRepresentable {
    var isPaneEdge = false
    var hover: (CGPoint?) -> Void
    var drop: (String, CGPoint) -> Bool
    func makeNSView(context: Context) -> NativeTabDropView { NativeTabDropView() }
    func updateNSView(_ view: NativeTabDropView, context: Context) { view.isPaneEdge = isPaneEdge; view.hover = hover; view.drop = drop }
    func sizeThatFits(_ proposal: ProposedViewSize, nsView: NativeTabDropView, context: Context) -> CGSize? { CGSize(width: proposal.width ?? 0, height: proposal.height ?? 0) }
}
final class NativeTabDropView: NSView {
    var isPaneEdge = false
    var dragPoint: NSPoint?
    var hover: (CGPoint?) -> Void = { _ in }
    var drop: (String, CGPoint) -> Bool = { _, _ in false }
    override var isFlipped: Bool { true }
    override func hitTest(_ point: NSPoint) -> NSView? { nil }
    override func viewDidMoveToWindow() {
        super.viewDidMoveToWindow(); NativeTabDragState.surfaces.remove(self)
        if window != nil { NativeTabDragState.surfaces.add(self) }
    }
    override func draw(_ dirtyRect: NSRect) {
        guard isPaneEdge, let point = dragPoint else { return }
        let edge = dropEdge(point.x / max(1, bounds.width), point.y / max(1, bounds.height))
        var rect = bounds
        if edge == nil { /* The center previews joining the entire tab group. */ }
        else if edge == "left" || edge == "right" { rect.size.width /= 2; if edge == "right" { rect.origin.x += rect.width } }
        else { rect.size.height /= 2; if edge == "bottom" { rect.origin.y += rect.height } }
        NSColor.controlAccentColor.withAlphaComponent(0.18).setFill(); rect.fill()
        NSColor.controlAccentColor.setStroke(); let path = NSBezierPath(rect: rect.insetBy(dx: 1, dy: 1)); path.lineWidth = 2; path.stroke()
    }
}
#endif
</ui:copy>

## Animate paint independently of source state

A shared curve and durations match the browser and Compose chrome. The button
style changes only its background, preserving compact hit targets and line
anchors. Restrict SwiftUI animation to the background or opacity modifier;
putting it on the pane would also interpolate editor geometry during docking.
Search and drag previews fade on insertion and disappear immediately on removal.
Native popovers and sheets retain their system transitions. Reduce Motion
removes our animation. The modifier never replaces or keys its content, so the
editor, selection and undo owner survive the reveal.

Problems shares its filter and page limit between language messages and
build reports. Compiler messages without verified source remain
readable, and a checked location uses the existing semantic reveal.

<ui:copy id="simple-apple-motion">

// Keep this paint policy local to chrome; never animate an editor subtree.
enum SimpleMotion {
    static func animation(_ milliseconds: Double, reduced: Bool) -> Animation? {
        reduced ? nil : .timingCurve(0, 0, 0.2, 1, duration: milliseconds / 1000)
    }
}
struct SimpleReveal: ViewModifier {
    var milliseconds: Double = 120
    @Environment(\.accessibilityReduceMotion) private var reduced
    @State private var visible = false
    func body(content: Content) -> some View {
        content.animation(SimpleMotion.animation(milliseconds, reduced: reduced)) {
            $0.opacity(visible || reduced ? 1 : 0)
        }.onAppear { visible = true }
    }
}
struct SimpleChromeButtonStyle: ButtonStyle {
    func makeBody(configuration: Configuration) -> some View {
        SimpleChromeButtonBody(label: configuration.label, pressed: configuration.isPressed)
    }
}
private struct SimpleChromeButtonBody<Label: View>: View {
    let label: Label
    let pressed: Bool
    @Environment(\.isEnabled) private var enabled
    @Environment(\.accessibilityReduceMotion) private var reduced
    @State private var hovered = false
    var body: some View {
        label.contentShape(Rectangle())
            .animation(SimpleMotion.animation(80, reduced: reduced)) {
                $0.background(Color.primary.opacity(enabled ? (pressed ? 0.12 : hovered ? 0.08 : 0) : 0))
            }
            .opacity(enabled ? 1 : 0.45)
            .onHover { hovered = $0 }
    }
}

struct WorkspaceProblemsView: View {
    @Bindable var workspace: Workspace
    @State private var query = ""
    @State private var page = 0
    var body: some View {
        let received = workspace.problems
        let reports = received.filter { query.isEmpty || ($0.path + " " + $0.message).localizedCaseInsensitiveContains(query) }
        let buildIdentity = workspace.buildProblemsIdentity
        let build = workspace.buildProblems.filter { query.isEmpty || $0.title.localizedCaseInsensitiveContains(query) ||
            $0.generated_location?.path.localizedCaseInsensitiveContains(query) == true }
        let count = reports.count + build.count
        let last = max(0, (count + 99) / 100 - 1), selected = min(page, last)
        let start = selected * 100, end = min(start + 100, count)
        let buildStart = max(0, start - reports.count), buildEnd = max(0, end - reports.count)
        VStack(alignment: .leading, spacing: 8) {
            HStack { Text("Problems").font(.headline); Spacer(); Button("Close") { workspace.showProblems = false } }
            Text("Language-provider reports · \(received.filter { $0.current }.count) current locations").font(.caption)
            if let buffer = workspace.currentBuffer {
                Text("\(buffer.file.name) · \(buffer.file.language ?? "Unclassified source")").font(.caption.bold())
                let summary: String = {
                    guard let language = buffer.language else { return "No language session is attached to this file." }
                    if language.status.hasPrefix("Language services unavailable") { return language.status }
                    if received.contains(where: { $0.current && exactUTF8($0.path, buffer.file.path) }) {
                        return "Provider locations match the current file text."
                    }
                    if language.versionedEmptyDiagnostics == ExactSourceText(buffer.text) {
                        return "The provider reported zero problems for the current file text."
                    }
                    return "No source-bound diagnostic report for the current file text."
                }()
                Text(summary).font(.caption)
            } else { Text("Open a source file to see its diagnostic status.").font(.caption) }
            TextField("Filter problems", text: $query).textFieldStyle(.roundedBorder).onChange(of: query) { _, _ in page = 0 }
            ScrollView { LazyVStack(alignment: .leading, spacing: 8) {
                if count == 0 { Text(query.isEmpty ? "No workspace problems have been reported." : "No received reports match the filter.").font(.caption) }
                ForEach(Array(reports.dropFirst(start).prefix(100))) { problem in
                    Button(problem.path + " · " + problem.message) { Task { await workspace.openProblem(problem) } }.disabled(reason: !problem.current ? "Refresh workspace problems before opening this stale diagnostic." : nil)
                    if !problem.current {
                        Text("Source location stale or unversioned.").font(.caption)
                        Button("Open file") { Task { await workspace.openProblem(problem, precise: false) } }
                    }
                }
                if let status = workspace.buildProblemsStatus, (start == 0 || buildEnd > buildStart) {
                    Text(status).font(.caption.bold())
                }
                ForEach(buildStart..<buildEnd, id: \.self) { index in
                    let problem = build[index]
                    if problem.hasLocationProof {
                        Button(problem.title) { Task { await workspace.openBuildProblem(problem, build: buildIdentity) } }
                    } else {
                        Text(problem.title)
                        Text("Saved source location unavailable.").font(.caption)
                    }
                    if let output = problem.generated_location {
                        Button("Generated at \(output.path):\(output.line):\(output.column)") {
                            Task { await workspace.openBuildProblem(problem, build: buildIdentity, generated: true) }
                        }.disabled(reason: output.source_hash == nil ? "Saved source location unavailable." : nil)
                    }
                }
            } }
            if last > 0 { HStack {
                Button("Previous results") { page = selected - 1 }.disabled(reason: selected == 0 ? "You’re on the first page." : nil)
                Text("\(selected + 1)/\(last + 1)").font(.caption)
                Button("Next results") { page = selected + 1 }.disabled(reason: selected == last ? "You’re on the last page." : nil)
            } }
        }.padding().frame(width: 350, height: 420)
    }
}
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="apps/apple-simple/Sources/WorkspaceView.swift"><ui:paste select="#simple-80f4e5a1a0-0"/><ui:paste select="#simple-80f4e5a1a0-1"/><ui:paste select="#dev-apple-status-view"/><ui:paste select="#simple-apple-pane-edge-drop"/><ui:paste select="#simple-apple-file-rows"/><ui:paste select="#simple-mac-native-tab-drag"/><ui:paste select="#simple-mac-tab-pointer-source"/><ui:paste select="#simple-mac-tab-drop-surfaces"/><ui:paste select="#simple-apple-motion"/></ui:file>

</ui:doc>
