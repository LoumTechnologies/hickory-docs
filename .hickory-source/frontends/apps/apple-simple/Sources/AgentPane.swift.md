<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Match the browser workspace conversation

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

Retain the same message buffer when the host updates its text. Native editor
caches then retain selection and viewport; the independent draft is untouched.
The host owns the replacement baseline, so an answer update never becomes a
local unsaved edit.

The writable composer also uses LanguageEditor, forwarding its explicit Send
callback into the native input surface. Keep its draft buffer identity so adding
the document gutters does not replace undo or focus ownership.

Every answer uses LanguageEditor, including plain Markdown and provisional text.
The generated conversation buffer keeps the reading immutable. Recorded fence
actions still require session ownership of an accepted exact answer, so showing
a provisional construction does not authorize execution or patch application.

Agent state belongs to its pane and never drives document rendering. Poll durable
history independently, cancelling the loop when the pane disappears.

The run channel provides immediate progress and usage. The history read still
confirms the recorded answer before fence actions can use it. Frames that arrive
before Send returns stay provisional until the server identifies the turn.

Put the operation and its target in the live status and in the collapsed tool
rows. Read only the path fields of known tools. For example, a pending edit
can identify the source page without showing the replacement or moving the
reader out of the conversation.

Send and edit refresh keep the originating editor snapshot on the host. An explicit
empty reading projection keeps that snapshot out of model input. The composer tells
users how to supply an excerpt when they want the model to read one.

The activity channel is not authority for writes. Read pending previews from the
workspace host, and send a decision tied to the running turn and both exact byte
hashes. If another reviewer revises the proposal while the sheet is open, neither
its old Approve nor its old Reject button can decide the new proposal.

The desktop patterns we take from OpenCode are small: keep the composer
separate from turn state, make Stop and pending review visible, and hide
secondary actions until asked for. A branch change or explicit jump scrolls
to the latest message; activity updates don't take the reader's scroll position.
Keep Hickory's native recorded editors and their revision-bound action tools.

Each conversation tab retains its own selected ancestry, composer, settings and
message editors. History and branch actions create another tab rather than
mutating an existing reading. Background observers continue for retained tabs;
the workspace server still owns run exclusion. Stop and token counts use only
the selected ancestry, and recorded usage replaces provisional usage once.
Keep settings and usage at this pane's bottom, where two split conversations
can report independently. Branch actions follow their particular message.
The jump control floats over the scroll view it moves, without a second title.

Keep editing in the bottom composer, including an assistant-answer copy. Saving that answer records a new human-edited branch without inference or inherited verification. Reopening the same recorded conversation selects its existing tab and preserves drafts. Activity symbols distinguish working from waiting for input; horizontal tab reveal is scoped to the tab strip.

The SwiftUI permission card is part of the turn. It shows the resolved folder
and exact arguments, and sends the same guarded review decision as the browser.
The command stays mounted by its host ID while its state changes, so the output
disclosure survives completion. Review of document edits keeps its own sheet.

<ui:copy id="simple-42e0887630-0">
import SwiftUI
import Observation

private struct NativeAgentCommandCard: View {
    let record: NativeAgentCommand
    let canDecide: Bool
    let decide: (Bool, Bool) async -> Bool
    @State private var submitting = false
    @State private var submitted = false

    private var waiting: Bool { record.state == "awaiting_approval" }

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            if waiting {
                Label(submitted ? "Decision submitted" : "Your approval is needed", systemImage: "terminal")
                    .font(.headline).accessibilityAddTraits(.isHeader)
            }
            Text(verbatim: record.command).font(.system(.body, design: .monospaced)).textSelection(.enabled)
            if waiting {
                Text("Working directory and write access").font(.caption.bold())
                Text(verbatim: record.cwd).textSelection(.enabled)
                Text("Network access is disabled. Always approve applies to these exact arguments and folder in this conversation while the server is running.").font(.caption)
                DisclosureGroup("Exact arguments") {
                    ForEach(record.argv.indices, id: \.self) { index in
                        Text(verbatim: String(reflecting: record.argv[index])).font(.caption.monospaced()).textSelection(.enabled)
                    }
                }
                ViewThatFits(in: .horizontal) {
                    HStack { actions }
                    VStack(alignment: .leading) { actions }
                }.disabled(!canDecide || submitting || submitted)
            } else {
                Text(record.status).font(.caption.bold())
                if record.state == "running" { ProgressView().progressViewStyle(.linear).accessibilityLabel("Command running") }
                if let reason = record.reason { Text(verbatim: reason).font(.caption) }
                DisclosureGroup("Terminal output") {
                    VStack(alignment: .leading, spacing: 6) {
                        Text("Working directory").font(.caption.bold())
                        Text(verbatim: record.cwd).textSelection(.enabled)
                        if record.approval == "remembered" { Text("Used your approval for this command in this conversation.") }
                        stream("Standard output", record.stdout)
                        stream("Standard error", record.stderr)
                        if record.stdout_truncated == true || record.stderr_truncated == true { Text("Output was limited to 8 KiB per stream.") }
                        if (record.stdout ?? "").isEmpty && (record.stderr ?? "").isEmpty {
                            Text(record.state == "running" ? "Waiting for output…" : "No output recorded.")
                        }
                    }.font(.caption)
                }
            }
        }.padding(10).frame(maxWidth: .infinity, alignment: .leading)
            .background(.quaternary, in: RoundedRectangle(cornerRadius: 10))
            .overlay(RoundedRectangle(cornerRadius: 10).strokeBorder(waiting ? Color.accentColor : Color.secondary.opacity(0.2)))
    }

    @ViewBuilder private var actions: some View {
        Button("Run once") { submit(true, false) }.buttonStyle(.borderedProminent)
        Button("Decline") { submit(false, false) }.buttonStyle(.bordered)
        Button("Always approve") { submit(true, true) }.buttonStyle(.bordered)
    }

    private func submit(_ accepted: Bool, _ always: Bool) {
        guard canDecide, !submitting, !submitted else { return }
        submitting = true
        Task {
            submitted = await decide(accepted, always)
            submitting = false
        }
    }

    @ViewBuilder private func stream(_ title: String, _ output: String?) -> some View {
        if let output, !output.isEmpty {
            Text(title).font(.caption.bold())
            ScrollView {
                Text(verbatim: output).font(.caption.monospaced()).textSelection(.enabled)
                    .frame(maxWidth: .infinity, alignment: .leading)
            }.frame(maxHeight: 192)
        }
    }
}

struct NativePendingAgentReview: Decodable, Identifiable {
    let id: String
    let name: String
    let path: String?
    let oldText: String
    let newText: String
    let editor: Bool
    let status: String
    var isCommand: Bool { name == "Run sandboxed command" }

    func matches(_ other: Self) -> Bool {
        id == other.id && !editor && !other.editor && status == "pending" && other.status == "pending"
            && exactUTF8(oldText, other.oldText) && exactUTF8(newText, other.newText)
    }
}

@MainActor @Observable final class AgentSession {
    var attachments: [NativeMediaAttachment] = []
    var preparingMedia = false
    func attach(_ file: NativeMediaAttachment) {
        let next = attachments + [file]
        let small = next.filter { !$0.video }.reduce(0) { $0 + ($1.bytes.count + 2) / 3 * 4 }
        let video = next.filter(\.video).reduce(0) { $0 + ($1.bytes.count + 2) / 3 * 4 }
        guard next.count <= 8, small <= 524288, video <= 11184812 else {
            error = "Use at most eight files, 384 KiB for photos and 8 MiB for videos. Remove a file and retry."; return
        }
        attachments = next; error = ""
    }

    private static let pythonPath = "/api/docs/workspace/agent/python"
    private struct ReviewState: Decodable {
        struct Edits: Decodable { let captureRequest: String?; let changes: [NativePendingAgentReview] }
        let turn: String?
        let edits: Edits?
    }
    private(set) var pendingReviews: [NativePendingAgentReview] = []
    private(set) var reviewTurn: String?
    private(set) var reviewBusy = false
    private(set) var reviewError = ""
    private(set) var reviewReadError = ""
    struct BranchEdit { let turn: String; let user: Bool; let source: String; let request: String }
    var branchEdit: BranchEdit?
    var openedTip: String?
    var conversationKey: String?
    func sameConversation(_ id: String) -> Bool {
        guard branchEdit == nil else { return false }
        let selected = turns.first { $0.id == tip }, requested = turns.first { $0.id == id }
        return openedTip == id || tip == id || ((selected?.session ?? conversationKey) != nil && (selected?.session ?? conversationKey) == requested?.session)
    }
    func working(_ id: String? = nil) -> Bool {
        if id == nil && branchEdit != nil { return sending }
        if id == nil && sending { return true }
        let selected = turns.first { $0.id == (id ?? tip) }
        return turns.contains { $0.status == "running" && ($0.id == selected?.id || selected?.session != nil && $0.session == selected?.session) && !(reviewTurn == $0.id && !pendingReviews.isEmpty) }
    }
    var turns: [AgentTurn] = []
    struct Selection { let id: String?; var userFork: Bool? = nil }
    var selection: Selection?
    var tip: String? { if let selection { return selection.id }; return turns.last?.id }
    var title: String {
        let rows = transcript
        let session = rows.last?.turn.session
        return rows.first { $0.turn.session == session }?.turn.historyLabel ?? "New conversation"
    }
    var historyLoaded = false
    var messageForks = false
    var historyError = ""
    var historyReload = 0
    var transcript: [NativeAgentMessagePair] {
        var id = tip, userOnly = selection?.userFork == true
        var seen = Set<String>(), rows: [NativeAgentMessagePair] = []
        let byID = Dictionary(turns.map { ($0.id, $0) }, uniquingKeysWith: { first, _ in first })
        while let current = id, seen.insert(current).inserted, let turn = byID[current] {
            rows.append(.init(turn: turn, userOnly: userOnly))
            id = turn.parent_id
            userOnly = turn.parent_is_user == true
        }
        return Array(rows.reversed())
    }
    func select(_ id: String?, fork: Bool? = nil) {
        guard !running else { return }
        guard fork == nil || messageForks else { return }
        guard prompt.isEmpty, attachments.isEmpty, !preparingMedia else { error = "Send or clear your current draft before switching conversations."; return }
        selection = Selection(id: id, userFork: fork)
        error = ""
    }
    func resetHistory() {
        turns = []; selection = nil; historyLoaded = false; messageForks = false; historyError = ""; liveTurn = nil; sending = false; mutation += 1; earlyEvents.removeAll()
        pendingReviews = []; reviewTurn = nil; reviewBusy = false; reviewError = ""; reviewReadError = ""
        activity = [:]; stopPending = false; totals = nil
        documents.removeAll()
    }
    var totals: AgentTotals?
    var activity: [String: NativeAgentActivity] = [:]
    @ObservationIgnored private var earlyEvents: [NativeAgentEvent] = []
    var stopPending = false
    var canStop: Bool { transcript.contains { !$0.userOnly && $0.turn.status == "running" } }

    func receive(_ message: NativeAgentEvent) {
        guard message.exec_id == "agent" else { return }
        guard turns.contains(where: { $0.id == message.run_id && $0.status == "running" }) else {
            if sending && earlyEvents.count < 128 { earlyEvents.append(message) }
            return
        }
        var value = activity[message.run_id] ?? NativeAgentActivity()
        switch message.event.kind {
        case "thinking": value.phase = "Waiting for the model…"
        case "token":
            guard value.phase != "Receiving model output…" else { return }
            value.phase = "Receiving model output…"
        case "response_complete": value.answer = message.event.text
        case "turn_usage": value.tokens = message.event.total_usage?.tokens ?? 0
        case "tool_started":
            guard let name = message.event.name else { return }
            let tool = NativeAgentActivity.Tool(name: name, data: message.event.data)
            value.phase = tool.label
            value.tools.append(tool)
        case "tool_finished":
            if let index = value.tools.lastIndex(where: { $0.name == message.event.name && $0.ok == nil }) {
                value.tools[index].ok = message.event.ok
                value.tools[index].result = message.event.text.map { String($0.prefix(262144)) }
            }
            value.phase = "Preparing the next step…"
        default: return
        }
        activity[message.run_id] = value
    }

    func replayEarlyEvents(for turn: String) {
        let events = earlyEvents
        earlyEvents.removeAll()
        for event in events where event.run_id == turn { receive(event) }
    }

    func observeActivity(_ engine: Engine, current: () -> Bool) async {
        var url = URLComponents(url: engine.origin, resolvingAgainstBaseURL: false)!
        url.scheme = engine.origin.scheme == "https" ? "wss" : "ws"
        url.path = "/api/ws"
        url.queryItems = [URLQueryItem(name: "doc", value: "workspace")]
        while !Task.isCancelled && current() {
            let socket = engine.session.webSocketTask(with: url.url!)
            socket.resume()
            await withTaskCancellationHandler {
                while !Task.isCancelled && current(), let frame = try? await socket.receive() {
                    guard !Task.isCancelled, current() else { break }
                    if case .data(let data) = frame, data.first == 1,
                       let event = try? JSONDecoder().decode(NativeAgentEvent.self, from: Data(data.dropFirst())) {
                        receive(event)
                    }
                }
            } onCancel: { socket.cancel(with: .goingAway, reason: nil) }
            socket.cancel(with: .goingAway, reason: nil)
            do { try await Task.sleep(for: .seconds(2)) } catch { return }
        }
    }

    func stop(_ engine: Engine?) async {
        guard let engine, canStop, !stopPending else { return }
        stopPending = true
        do { try await engine.stop() }
        catch {
            self.error = "\(error.localizedDescription) Refresh history and try Stop again."
            stopPending = false
        }
    }
    var provider = "codex-subscription"
    var model = ""
    var effort = ""
    let draft: DocumentBuffer = {
        let buffer = DocumentBuffer(file: FileNode(name: "Message", path: "conversation/draft.md", dir: false), text: FileText(path: "conversation/draft.md", content: "", hash: ""))
        buffer.isAgentDraft = true
        return buffer
    }()
    var prompt: String { get { draft.text } set { draft.text = newValue } }
    @ObservationIgnored private var documents: [String: DocumentBuffer] = [:]
    func document(_ id: String, _ text: String) -> DocumentBuffer {
        if let held = documents[id] {
            if !exactUTF8(held.text, text) {
                held.base = text
                held.text = text
            }
            return held
        }
        let path = "hick-agent-message:///\(id).md"
        let buffer = DocumentBuffer(file: FileNode(name: id, path: path, dir: false, generated_by: "conversation"), text: FileText(path: path, content: text, hash: ""))
        documents[id] = buffer
        return buffer
    }
    func containsEditor(_ buffer: DocumentBuffer) -> Bool {
        draft === buffer || documents.values.contains { $0 === buffer }
    }

    func owns(_ buffer: DocumentBuffer, turn id: String, side: RecordedMessageSide) -> Bool {
        guard let turn = turns.first(where: { exactUTF8($0.id, id) }) else { return false }
        let text = side == .user ? turn.prompt : (turn.status == "running" ? nil : turn.answer)
        return text.map { exactUTF8($0, buffer.text) } == true && documents["\(id)-\(side.bufferSuffix)"] === buffer
    }
    var captureContext:(()throws->[String:Any])?
    func liveAgentContext() throws -> [String: Any]? {
        guard var context = try captureContext?() else { return nil }
        context["live"] = true
        context["projection"] = ["version": 1, "documents": [], "observations": []] as [String: Any]
        return context
    }
    var liveTurn: String?
    var sending = false
    var error = ""
    var mutation = 0
    var running: Bool { sending || turns.contains { $0.status == "running" } }

    func observe(_ engine: Engine, current: () -> Bool) async {
        while !Task.isCancelled && current() {
            do {
                let mutation = self.mutation
                let history = try await engine.turns()
                guard !Task.isCancelled, current() else { return }
                if mutation == self.mutation && !sending {
                    turns = history.turns
                    if branchEdit == nil, let key = turns.first(where: { $0.id == tip })?.session { conversationKey = key }
                    historyLoaded = true
                    messageForks = history.message_forks == true
                    historyError = ""
                    totals = history.totals
                    if !canStop { stopPending = false }
                    do { try await observeReviews(engine, mutation: mutation, current: current) }
                    catch {
                        if !Task.isCancelled, current(), mutation == self.mutation {
                                reviewReadError = "Cannot refresh agent review: \(error.localizedDescription)"
                        }
                    }
                }
            } catch {
                guard !Task.isCancelled, current() else { return }
                self.historyError = "Cannot read agent history: \(error.localizedDescription)"
            }
            do { try await Task.sleep(for: .seconds(1)) } catch { return }
        }
    }

    private func observeReviews(_ engine: Engine, mutation: Int, current: () -> Bool) async throws {
        guard let running = turns.last, running.status == "running", running.backend == "python" || running.id == liveTurn else {
            liveTurn = nil
            pendingReviews = []
            reviewTurn = nil
            reviewReadError = ""
            return
        }
        let state: ReviewState = try await engine.request("GET", Self.pythonPath, query: [URLQueryItem(name: "view", value: "pending")])
        guard !Task.isCancelled, current(), mutation == self.mutation else { return }
        reviewReadError = ""
        reviewTurn = state.turn == running.id ? state.turn : nil
        pendingReviews = reviewTurn == nil ? [] : (state.edits?.changes ?? []).filter { !$0.editor && $0.status == "pending" }
        guard reviewTurn == liveTurn, liveTurn != nil, let capture = state.edits?.captureRequest,
              let context = try liveAgentContext() else { return }
        let _: ReviewState = try await engine.request("POST", Self.pythonPath + "/review",
            body: ["capture_request": capture, "context": context])
    }

    func canDecide(_ review: NativePendingAgentReview, turn: String) -> Bool {
        !reviewBusy && !stopPending && reviewTurn == turn && tip == turn
            && pendingReviews.contains { $0.matches(review) }
    }

    func decide(_ review: NativePendingAgentReview, turn: String, accepted: Bool, always: Bool = false, engine: Engine?, current: () -> Bool) async -> Bool {
        guard let engine, current(), canDecide(review, turn: turn) else { return false }
        reviewBusy = true; reviewError = ""; mutation += 1
        defer { if current() { reviewBusy = false; mutation += 1 } }
        do {
            struct Decision: Decodable { let received: Bool }
            let result: Decision = try await engine.request("POST", Self.pythonPath + "/review-exact", body: [
                "turn": turn, "id": review.id, "accepted": accepted, "always": always,
                "before": nativeSourceHash(review.oldText), "after": nativeSourceHash(review.newText),
            ])
            guard current(), result.received else { return false }
            pendingReviews.removeAll { $0.matches(review) }
            return true
        } catch {
            if current() { reviewError = error.localizedDescription }
            return false
        }
    }
}
</ui:copy>

## Compose native literate messages without file writes

The native literate editor renders each in-memory Markdown buffer immediately.
Use the same gutter for ordinary recorded code fences, with their immutable
Agent turn and message-side identity supplied separately from the buffer path.
Running assistant text and error text have no recorded answer authority. The
composer keeps its own buffer and editing history across capability changes.
Draft Run and Debug capture the current edit identity and submit its exact
bytes. A subsequent edit retires draft output, breakpoint marks and the
debugger without replacing the native editor.
A nonempty composer owns an isolated language connection. The session uses a
private draft address, and its current completion applies through the existing
editor transaction. Connection changes retire provider state without replacing
the draft. Return first accepts a visible completion, then inserts a newline
inside a code fence or sends from prose. Marked text stays with the input method.
Send also checks the native composition state because a button can invoke
the same operation. A late acknowledgment leaves an active composition alone.
On iPhone, the keyboard can consume the conversation viewport. Once Send is
acknowledged, release the composer's native focus only when clearing the same
submitted draft revision. A newer draft keeps its focus. If the user already
focused another control, the composer leaves that focus alone.

Opening Run sends one request tied to the archived side, source hash, and
opening line. A receipt can feed the gutter terminal only while the mounted
message and workspace remain current. Closing the popover retires its reads;
a request already admitted by the engine may continue to run.

An attributed or XML patch points to a declared construction operation.
Inspect reads that operation's before and after outputs from the completed
capture. It checks the exact recorded bytes, namespace and line again before
showing the comparison in the gutter popover. Those output bytes carry no
Apply or Save authority.

Use the already guarded observer for the sidebar, rather than writing session
state from a second task. Child rows disclose their descendants; choosing a row
only loads its ancestry and never starts an agent.

Agent History loads workspace flags independently of the conversation
observer. The row menu changes the session's organization. A filtered parent
can leave an independently retained branch at the top level with its origin
label intact.

<ui:copy id="simple-apple-agent-history">
struct NativeConversationObserver: View {
    let session: AgentSession
    let engine: Engine?
    let epoch: UUID
    let current: () -> Bool
    var body: some View {
        Color.clear.frame(width: 0, height: 0)
            .task(id: [epoch.uuidString, String(session.historyReload)]) {
                guard let engine else { session.historyError = "Connect to a workspace server to use the agent."; return }
                await session.observe(engine, current: current)
            }
            .task(id: epoch) {
                guard let engine else { return }
                await session.observeActivity(engine, current: current)
            }
    }
}

struct NativeAgentMessagePair: Identifiable {
    let turn: AgentTurn
    let userOnly: Bool
    var id: String { turn.id }
}

private struct NativeConversationFlags: Decodable {
    let favorite: Bool
    let archived: Bool
}

private enum NativeConversationHistoryView: String, CaseIterable {
    case history = "History"
    case favorites = "Favorites"
    case archived = "Archived"
}

struct NativeAgentHistoryPane: View {
    private static let historyPath = "/api/docs/workspace/agent/history"
    var session: AgentSession
    var engine: Engine? = nil
    var current: () -> Bool = { true }
    var open: (String?) -> Void
    @State private var view = NativeConversationHistoryView.history
    @State private var flags: [String: NativeConversationFlags]?
    @State private var organizationError = ""
    @State private var busy = false
    @State private var reload = 0

    var body: some View {
        let visible = session.turns.filter { turn in
            let state = flagsFor(turn)
            if view == .archived { return state?.archived == true }
            return state?.archived != true && (view == .history || state?.favorite == true)
        }
        let visibleById = Dictionary(visible.map { ($0.id, $0) }, uniquingKeysWith: { first, _ in first })
        let newest = Dictionary(grouping: visible, by: historyIdentity).compactMapValues { turns in
            turns.compactMap(messageTime).max()
        }
        var children = Dictionary(grouping: visible) { turn -> String? in
            guard let id = turn.parent_id, let source = visibleById[id] else { return nil }
            if let parentSession = source.session, let session = turn.session, parentSession != session { return nil }
            return id
        }
        let roots = (children.removeValue(forKey: nil) ?? []).sorted { a, b in
            let aFavorite = flagsFor(a)?.favorite == true, bFavorite = flagsFor(b)?.favorite == true
            if view == .history && aFavorite != bFavorite { return aFavorite }
            return (newest[historyIdentity(a)] ?? .min) > (newest[historyIdentity(b)] ?? .min)
        }
        VStack(spacing: 0) {
            ScrollView {
                VStack(alignment: .leading, spacing: 4) {
                    HStack {
                        Button { open(nil) } label: { Image(systemName: "square.and.pencil").frame(width: 26, height: 22) }
                            .buttonStyle(.bordered).accessibilityLabel("New conversation").help("New conversation")
                        if flags != nil {
                            Picker("Conversation history view", selection: $view) {
                                ForEach(NativeConversationHistoryView.allCases, id: \.self) { Text($0.rawValue).tag($0) }
                            }.pickerStyle(.menu).labelsHidden()
                        }
                    }
                    if !session.historyError.isEmpty { Text(session.historyError).foregroundStyle(.red) }
                    if !organizationError.isEmpty {
                        Text(organizationError).foregroundStyle(.red)
                    }
                    if visible.isEmpty && session.historyError.isEmpty {
                        Text(emptyMessage).foregroundStyle(.secondary)
                    }
                    rows(roots, children: children, seen: [])
                }.padding(6).frame(maxWidth: .infinity, alignment: .leading)
            }.accessibilityLabel("Agent History")
            PaneStatusBar {
                Text(historyStatus(visible))
                Spacer(minLength: 0)
                if !session.historyError.isEmpty || !organizationError.isEmpty {
                    Button("Retry") {
                        if !session.historyError.isEmpty { session.historyReload += 1 }
                        if !organizationError.isEmpty { reload += 1 }
                    }.accessibilityLabel("Retry Agent History").layoutPriority(1)
                }
            }
        }.task(id: reload) { await readFlags() }
    }

    private func historyIdentity(_ turn: AgentTurn) -> String {
        turn.session.flatMap { $0.isEmpty ? nil : $0 } ?? turn.id
    }

    private func messageTime(_ turn: AgentTurn) -> Int64? {
        if let milliseconds = turn.last_message_at_ms { return milliseconds }
        guard let created = turn.created_at else { return nil }
        let date = (try? Date(created, strategy: .iso8601))
            ?? (try? Date(created, strategy: Date.ISO8601FormatStyle(includingFractionalSeconds: true)))
        return date.map { Int64($0.timeIntervalSince1970 * 1000) }
    }

    private func historyStatus(_ visible: [AgentTurn]) -> String {
        if !session.historyError.isEmpty || !organizationError.isEmpty { return "History unavailable" }
        guard session.historyLoaded, flags != nil else { return "Loading history…" }
        let count = Set(visible.map(historyIdentity)).count
        let noun = view == .favorites ? "favorite" : view == .archived ? "archived conversation" : "conversation"
        return "\(count) \(noun)\(count == 1 ? "" : "s")"
    }

    private var emptyMessage: String {
        guard session.historyLoaded else { return "Loading conversations…" }
        switch view {
        case .history: return "No conversations yet."
        case .favorites: return "No favorite conversations."
        case .archived: return "No archived conversations."
        }
    }

    private func flagsFor(_ turn: AgentTurn) -> NativeConversationFlags? {
        turn.session.flatMap { flags?[$0] }
    }

    @MainActor private func readFlags() async {
        guard let engine, current() else { return }
        busy = true
        organizationError = ""
        defer { if current() && !Task.isCancelled { busy = false } }
        do {
            let saved: [String: NativeConversationFlags] = try await engine.request("GET", Self.historyPath)
            if current() && !Task.isCancelled { flags = saved }
        } catch {
            if current() && !Task.isCancelled { organizationError = "Cannot read conversation organization: \(error.localizedDescription)" }
        }
    }

    @MainActor private func update(_ turn: AgentTurn, field: String, enabled: Bool) {
        guard let engine, current(), !busy, organizationError.isEmpty else { return }
        busy = true
        Task {
            defer { if current() { busy = false } }
            do {
                let saved: [String: NativeConversationFlags] = try await engine.request("POST", Self.historyPath, body: [
                    "turn": turn.id, field: enabled,
                ])
                if current() { flags = saved }
            } catch {
                if current() { organizationError = "Cannot confirm the change: \(error.localizedDescription)" }
            }
        }
    }

    @ViewBuilder private func rows(_ turns: [AgentTurn], children: [String?: [AgentTurn]], seen: Set<String>) -> some View {
        ForEach(turns.filter { !seen.contains($0.id) }) { turn in
            let descendants = children[turn.id] ?? []
            if descendants.isEmpty {
                row(turn)
            } else {
                DisclosureGroup {
                    AnyView(rows(descendants, children: children, seen: seen.union([turn.id]))).padding(.leading, 8)
                } label: {
                    row(turn)
                }
            }
        }
    }

    private func row(_ turn: AgentTurn) -> some View {
        let title = turn.historyLabel
        let source = session.turns.first { $0.id == turn.parent_id }
        let fork = source?.session != nil && turn.session != nil && source?.session != turn.session
        let label = fork ? "Branch from \(turn.parent_is_user == true ? "user" : "agent") · \(title)" : title
        let state = flagsFor(turn)
        let favorite = state?.favorite == true, archived = state?.archived == true
        return HStack {
            Button { open(turn.id) } label: {
                Label(label, systemImage: session.working(turn.id) ? "arrow.triangle.2.circlepath" : "bubble.left")
            }.buttonStyle(.plain)
            Spacer(minLength: 0)
            if favorite { Image(systemName: "star.fill").accessibilityLabel("Favorite") }
            if flags != nil && turn.session?.isEmpty == false {
                Menu {
                    Button(favorite ? "Remove favorite" : "Favorite") { update(turn, field: "favorite", enabled: !favorite) }
                    Button(archived ? "Restore" : "Archive") { update(turn, field: "archived", enabled: !archived) }
                } label: { Image(systemName: "ellipsis") }
                    .menuStyle(.borderlessButton)
                    .fixedSize()
                    .accessibilityLabel("More actions for \(title)")
                    .disabled(busy || !organizationError.isEmpty)
            }
        }
    }
}
</ui:copy>

<ui:copy id="simple-apple-agent-pane">
struct NativeRecordedRunTerminal: Decodable {
    var id: String
    var title: String
    var state: String
    var exit_code: Int?
}

private struct NativeRecordedRunReceipt: Decodable {
    var version: Int
    var terminal: NativeRecordedRunTerminal
    var source_hash: String
    var opening_line: Int
    var workspace: String
    var turn: String
    var side: String
}

@MainActor @Observable final class NativeRecordedFenceRun {
    private(set) var line: Int?
    private(set) var terminal: NativeRecordedRunTerminal?
    private(set) var notice = ""
    private(set) var output = ""
    @ObservationIgnored private var ticket = UUID()
    @ObservationIgnored private var ownsSource: (() -> Bool)?

    func close() {
        ticket = UUID()
        ownsSource = nil
        line = nil
        terminal = nil
        notice = ""
        output = ""
    }

    func start(_ buffer: DocumentBuffer, source: NativeRecordedMessageSource, fence: RecordedDebugFence, engine: Engine) async {
        guard line == nil, let root = source.workspace, !root.isEmpty, let endpoint = source.actionRoot,
              source.current(), source.accepts(buffer),
              exactUTF8(buffer.inlineMarkup.source, buffer.text), buffer.inlineMarkup.debug.recorded[fence.opening] == fence else { return }
        let text = buffer.text, path = buffer.file.path, hash = nativeSourceHash(text), request = UUID()
        ticket = request
        line = fence.opening
        notice = "Starting recorded fence…"
        ownsSource = { [weak buffer] in
            guard let buffer else { return false }
            return source.current() && source.accepts(buffer)
                && exactUTF8(path, buffer.file.path) && exactUTF8(text, buffer.text)
                && exactUTF8(buffer.inlineMarkup.source, text) && buffer.inlineMarkup.debug.recorded[fence.opening] == fence
        }
        do {
            let value: NativeRecordedRunReceipt = try await engine.request("POST", endpoint + "/fence-run", body: source.fenceBody(text, hash: hash, opening: fence.opening))
            guard current(request) else { return }
            guard value.version == 1, value.opening_line == fence.opening, exactUTF8(value.source_hash, hash),
                  exactUTF8(value.workspace, root), exactUTF8(value.turn, source.turn), exactUTF8(value.side, source.side.rawValue),
                  value.terminal.id.range(of: "^term-[0-9a-f]{32}$", options: .regularExpression) != nil else {
                notice = "The engine did not confirm the selected fence and terminal. Check the current conversation before running again."
                return
            }
            terminal = value.terminal
            notice = "Reading terminal output…"
        } catch {
            guard current(request) else { return }
            notice = "\(error.localizedDescription) The Run request was not retried."
        }
    }

    private func current(_ request: UUID) -> Bool {
        guard !Task.isCancelled, ticket == request else { return false }
        guard ownsSource?() == true else { close(); return false }
        return true
    }

    func refresh(_ engine: Engine) async -> Bool {
        let request = ticket
        guard let id = terminal?.id, current(request) else { return false }
        struct Terminals: Decodable { var sessions: [NativeRecordedRunTerminal] }
        do {
            async let listing: Terminals = engine.request("GET", "/api/terminals")
            async let screen: TerminalPage = engine.request("GET", "/api/terminals/" + id + "/output", query: [
                URLQueryItem(name: "view", value: "screen"), URLQueryItem(name: "offset", value: "0"),
                URLQueryItem(name: "limit", value: "16384"),
            ])
            let (terminals, page) = try await (listing, screen)
            guard current(request) else { return false }
            guard let summary = terminals.sessions.first(where: { exactUTF8($0.id, id) }), page.bytes.count <= 16384 else {
                notice = "The matching terminal output is unavailable."
                return false
            }
            terminal = summary
            output = String(decoding: page.bytes, as: UTF8.self)
            notice = page.next == nil ? "" : "Output exceeds this terminal preview."
            return summary.exit_code == nil
        } catch {
            if current(request) { notice = "\(error.localizedDescription) Terminal output could not be read." }
            return false
        }
    }
}

struct NativeRecordedConstructionEntry: Decodable {
    let kind: String
    let executable: Bool
    let bytes: Int
    let sha256: String
    let text: String?
    let text_status: String

    var valid: Bool {
        guard ["file", "symlink"].contains(kind), bytes >= 0, nativeConstructionDigest(sha256) else { return false }
        if let text {
            return text_status == "exact" && text.utf8.count == bytes && nativeSourceHash(text) == sha256
        }
        return ["over_limit", "non_utf8"].contains(text_status)
    }
}

struct NativeRecordedConstructionChange: Decodable, Identifiable {
    let path: String
    let before: NativeRecordedConstructionEntry?
    let after: NativeRecordedConstructionEntry?
    var id: Data { Data(path.utf8) }

    var valid: Bool {
        !path.isEmpty && path.utf8.count <= 1024 && (before != nil || after != nil)
            && (before?.valid ?? true) && (after?.valid ?? true)
    }
}

struct NativeRecordedConstructionReceipt: Decodable {
    let version: Int
    let read_only: Bool
    let turn: String
    let side: String
    let source_hash: String
    let opening_line: Int
    let workspace: String
    let workspace_id: String
    let entry: String
    let document: String
    let operation_id: String
    let opening_byte: Int
    let completed_fingerprint: String
    let changes: [NativeRecordedConstructionChange]

    func matches(_ source: NativeRecordedMessageSource, text: String, hash: String, line: Int) -> Bool {
        let bytes = Array(text.utf8)
        return version == 1 && read_only && exactUTF8(turn, source.turn) && exactUTF8(side, source.side.rawValue)
            && exactUTF8(source_hash, hash) && opening_line == line
            && exactUTF8(workspace, source.workspace) && exactUTF8(workspace_id, source.workspaceID)
            && [entry, document, operation_id].allSatisfy { !$0.isEmpty && $0.utf8.count <= 1024 }
            && bytes.indices.contains(opening_byte) && bytes.prefix(opening_byte).filter { $0 == 10 }.count == line
            && nativeConstructionDigest(completed_fingerprint) && (1...128).contains(changes.count)
            && Set(changes.map(\.id)).count == changes.count && changes.allSatisfy(\.valid)
    }
}

private func nativeConstructionDigest(_ text: String) -> Bool {
    text.utf8.count == 64 && text.utf8.allSatisfy { (48...57).contains($0) || (97...102).contains($0) }
}

@MainActor @Observable final class NativeRecordedConstruction {
    private(set) var line: Int?
    private(set) var receipt: NativeRecordedConstructionReceipt?
    private(set) var notice = ""
    private var ticket = UUID()

    func close() {
        ticket = UUID()
        line = nil
        receipt = nil
        notice = ""
    }

    func inspect(_ buffer: DocumentBuffer, source: NativeRecordedMessageSource, line opening: Int, engine: Engine) async {
        guard source.workspace?.isEmpty == false, source.workspaceID?.isEmpty == false,
              let endpoint = source.actionRoot else { return }
        let text = buffer.text, path = buffer.file.path, revision = buffer.sourceRevision
        func current() -> Bool {
            source.current() && buffer.readOnly && !buffer.dirty && !buffer.saving && !buffer.resourceDeleted
                && revision == buffer.sourceRevision && exactUTF8(buffer.file.path, path)
                && exactUTF8(buffer.text, text) && exactUTF8(buffer.inlineMarkup.source, text)
                && buffer.inlineMarkup.debug.recordedConstructions.contains(opening)
        }
        guard current() else { return }
        let request = UUID(), hash = nativeSourceHash(text)
        ticket = request
        line = opening
        receipt = nil
        notice = "Reading the captured construction…"
        do {
            let response: NativeRecordedConstructionReceipt = try await engine.request("POST", endpoint + "/fence-construction", body: [
                "side": source.side.rawValue, "source_hash": hash, "opening_line": opening,
            ])
            guard !Task.isCancelled, ticket == request else { return }
            guard current() else { close(); return }
            guard response.matches(source, text: text, hash: hash, line: opening) else {
                notice = "The engine could not confirm this recorded construction. Open its current patch and try again."
                return
            }
            receipt = response
            notice = ""
        } catch {
            guard !Task.isCancelled, ticket == request else { return }
            guard current() else { close(); return }
            notice = error.localizedDescription
        }
    }
}

func formattedNativeToolJSON(_ source: String) -> String {
    guard source.utf8.count <= 262144, (try? JSONSerialization.jsonObject(with: Data(source.utf8), options: .fragmentsAllowed)) != nil else { return source }
    let chars = Array(source)
    var output = "", depth = 0, quoted = false, escaped = false
    func newline() { output += "\n" + String(repeating: "  ", count: max(0, depth)) }
    for index in chars.indices {
        let char = chars[index]
        if quoted { output.append(char); if escaped { escaped = false } else if char == "\\" { escaped = true } else if char == "\"" { quoted = false }; continue }
        if char.isWhitespace { continue }
        if char == "\"" { quoted = true; output.append(char) }
        else if char == "{" || char == "[" {
            output.append(char)
            let next = chars.dropFirst(index + 1).first { !$0.isWhitespace }
            if next != (char == "{" ? "}" : "]") { depth += 1; if depth > 64 { return source }; newline() }
        } else if char == "}" || char == "]" {
            let previous = chars.prefix(index).last { !$0.isWhitespace }
            if previous != (char == "}" ? "{" : "[") { depth -= 1; newline() }
            output.append(char)
        } else if char == "," { output.append(char); newline() }
        else if char == ":" { output += ": " }
        else { output.append(char) }
    }
    return output
}

struct NativeAgentActivity {
    struct Tool {
        let name: String
        let label: String
        let input: String?
        var ok: Bool?
        var result: String?

        init(name: String, data: String?) {
            self.name = name
            self.input = data
            let operation: String
            let fields: [String]
            switch name {
            case "read_file": (operation, fields) = ("Read file", ["path"])
            case "read_doc": (operation, fields) = ("Read source", ["upstream", "doc"])
            case "read_output": (operation, fields) = ("Read output", ["path"])
            case "edit_doc": (operation, fields) = ("Propose source edit", ["upstream", "doc"])
            case "edit_output": (operation, fields) = ("Propose output edit", ["path"])
            case "create_doc": (operation, fields) = ("Propose new document", ["path"])
            case "search": (operation, fields) = ("Search workspace", [])
            case "changeset_status": (operation, fields) = ("Inspect changes", [])
            case "submit_changeset": (operation, fields) = ("Submit changeset", [])
            default: (operation, fields) = (name, [])
            }
            guard !fields.isEmpty, let data, data.utf8.count <= 65_536,
                  let call = try? JSONSerialization.jsonObject(with: Data(data.utf8)) as? [String: Any],
                  let arguments = call["arguments"] as? [String: Any],
                  let target = fields.compactMap({ arguments[$0] as? String }).first(where: { !$0.isEmpty })
            else {
                label = operation
                return
            }
            let line = target.split(whereSeparator: \.isNewline).joined(separator: " ")
            label = line.isEmpty ? operation : operation + " · " + String(line.prefix(140))
        }
    }
    var phase = "Starting…"
    var answer: String?
    var tools: [Tool] = []
    var tokens = 0
}

struct NativeAgentStatus: View {
    @Bindable var session: AgentSession
    let engine: Engine?
    @State private var codexModels = [String]()
    private struct APIProvider: Decodable, Identifiable {
        let id: String
        let label: String
        let configured: Bool
    }
    @State private var apiProviders: [APIProvider] = []
    @State private var open = false
    @State private var custom = false
    private var tokens: Int? {
        let known = session.transcript.filter { !$0.userOnly }.compactMap { row in
            row.turn.status == "running" ? session.activity[row.turn.id]?.tokens : row.turn.usage?.tokens
        }
        return known.isEmpty ? (session.transcript.isEmpty && !session.sending ? 0 : nil) : known.reduce(0, +)
    }
    private var models: [String] {
        switch session.provider {
        case "claude-subscription": ["sonnet", "opus", "haiku"]
        case "grok-subscription": ["grok-build"]
        case "codex-subscription": codexModels.isEmpty ? ["gpt-6.1-sol"] : codexModels
        default: []
        }
    }
    private var providerIcon: String {
        switch session.provider {
        case "claude-subscription": "asterisk"
        case "grok-subscription": "diamond"
        case "codex-subscription": "command"
        default: "key"
        }
    }
    private var efforts: [String] {
        switch session.provider {
        case "claude-subscription": ["low", "medium", "high", "xhigh", "max"]
        case "grok-subscription": []
        case "codex-subscription": ["low", "medium", "high", "xhigh", "max"]
        default: []
        }
    }
    private var login: String {
        switch session.provider {
        case "claude-subscription": "claude auth login"
        case "grok-subscription": "grok login"
        case "codex-subscription": "codex login"
        default: ""
        }
    }

    var body: some View {
        Button {
            custom = !session.model.isEmpty && !models.contains(session.model)
            open.toggle()
        } label: {
            HStack(spacing: 4) {
                Image(systemName: providerIcon)
                Text(session.model.isEmpty ? (models.first ?? apiProviders.first { $0.id == session.provider }?.label ?? session.provider) : session.model).lineLimit(1)
                if !efforts.isEmpty {
                    Image(systemName: "speedometer")
                    Text(session.effort.isEmpty ? "Default" : session.effort)
                }
            }
        }.accessibilityLabel("Agent settings")
                .popover(isPresented: $open, arrowEdge: .bottom) {
                VStack(alignment: .leading, spacing: 10) {
                    Picker("Provider", selection: $session.provider) {
                        Text("ChatGPT Subscription").tag("codex-subscription")
                        Text("Claude subscription").tag("claude-subscription")
                        Text("Grok subscription").tag("grok-subscription")
                        ForEach(apiProviders.filter { $0.configured || $0.id == session.provider }) { provider in
                            Text("\(provider.label) API · billed separately").tag(provider.id)
                        }
                    }.onChange(of: session.provider) { _, _ in session.model = ""; session.effort = ""; custom = false }
                    Picker("Model", selection: Binding(get: { custom ? "custom" : session.model }, set: { value in
                        custom = value == "custom"
                        if !custom { session.model = value }
                    })) {
                        Text(models.first.map { "Provider default (\($0))" } ?? "Provider default").tag("")
                        ForEach(models, id: \.self) { Text($0).tag($0) }
                        Text("Custom model…").tag("custom")
                    }
                    if custom { TextField("Custom model", text: $session.model).textFieldStyle(.roundedBorder) }
                    Picker("Effort", selection: $session.effort) {
                        Text(efforts.isEmpty ? "Managed by provider" : "Default").tag("")
                        ForEach(efforts, id: \.self) { Text($0).tag($0) }
                    }.disabled(reason: efforts.isEmpty ? "The selected model does not expose effort settings." : nil)
                    Text(login.isEmpty ? "Uses the API key configured on the workspace host. This is not subscription billing."
                         : "Sign in on the workspace host with \(login). Configured API providers can be selected above.")
                        .font(.caption).foregroundStyle(.secondary)
                }.disabled(reason: session.running ? "Wait for the current agent turn to finish." : nil).padding(12).frame(idealWidth: 320)
                 .task(id: session.provider) {
                     guard session.provider == "codex-subscription", let engine else { return }
                     struct Catalog: Decodable { let models: [String] }
                     if let catalog: Catalog = try? await engine.request("GET", "/api/agents/codex-subscription/models"),
                        !Task.isCancelled, !catalog.models.isEmpty {
                         codexModels = catalog.models
                         if catalog.models.contains(session.model) { custom = false }
                     }
                 }
                 #if os(iOS)
                  .presentationCompactAdaptation(.popover)
                  #endif
             }
             .task(id: open) {
                 guard open, let engine else { return }
                 struct Listing: Decodable { let providers: [APIProvider] }
                 if let listing: Listing = try? await engine.request("GET", "/api/settings/keys"), !Task.isCancelled {
                     apiProviders = listing.providers
                 }
             }
        if let tokens {
            Text("\(tokens.formatted()) tokens").lineLimit(1).help("Reported usage for this conversation; unavailable turn usage is excluded")
        } else {
            Text("Tokens unavailable").lineLimit(1)
        }
    }
}

struct AgentPane: View {
    let engine: Engine?
    @Bindable var session: AgentSession
    var newConversation: ((String?, Bool?) -> Void)? = nil
    var debugger: NativeDebugger? = nil
    var workspaceAddress: String? = nil
    var workspaceID: String? = nil
    var reviewPatch: ((DocumentBuffer, NativeRecordedMessageSource, Int) -> Void)? = nil
    var openProjectProposals: (() -> Void)? = nil
    var workspaceEpoch: UUID? = nil
    var workspaceCurrent: @MainActor () -> Bool = { true }
    private struct OpenReview: Identifiable {
        let turn: String
        let change: NativePendingAgentReview
        var id: String { change.id }
    }
    @State private var openReview: OpenReview?
    @State private var draftLanguage: NativeLanguage?
    private struct DraftLanguageScope: Equatable {
        let session: ObjectIdentifier
        let origin: URL
        let root: ExactSourceText?
        let workspace: ExactSourceText?
        let epoch: UUID?
    }
    private enum ConversationAnchor: Hashable { case latest }
    @State private var cameraMode: NativeCameraMode?
    @State private var importingMedia = false
    @State private var mediaLease = UUID()

    private var canAttach: Bool { engine != nil && !session.running && !session.preparingMedia && session.branchEdit?.user != false }

    private func attachExisting(_ result: Result<URL, Error>) {
        guard canAttach, workspaceCurrent() else { return }
        let lease = mediaLease, tip = session.tip
        session.preparingMedia = true
        Task {
            defer { session.preparingMedia = false }
            do {
                let file = try await NativeMediaAttachment.read(result.get())
                if mediaLease == lease, session.tip == tip, workspaceCurrent() { session.attach(file) }
            } catch {
                if mediaLease == lease, session.tip == tip, workspaceCurrent() { session.error = error.localizedDescription }
            }
        }
    }
    #if os(iOS)
    @State private var recordedInspection: NativeDebugInspector?
    #endif
    var body: some View {
        VStack(spacing: 0) {
            ScrollViewReader { scroll in
            ScrollView {
                LazyVStack(alignment: .leading, spacing: 12) {
                    if session.transcript.isEmpty {
                        Text("What shall we work on?").font(.title2).padding(.top, 24)
                        Text("Ask a question or describe a change. Paste any source you want the agent to see.").foregroundStyle(.secondary)
                    }
                    ForEach(session.transcript) { row in
                        let turn = row.turn
                        VStack(alignment: .leading, spacing: 5) {
                            HStack {
                                Text("You").font(.caption).foregroundStyle(.secondary)
                                Spacer()

                            }
                            message(session.document("\(turn.id)-user", turn.prompt), turn: turn.id, side: .user).padding(8).background(.quaternary, in: RoundedRectangle(cornerRadius: 12)).padding(.leading, 24)
                            ForEach(turn.attachments ?? []) { item in
                                NativeMediaPreview(url: engine?.attachmentURL(turn.id, item.index), name: item.name,
                                                   video: item.media_type.hasPrefix("video/")).frame(height: 160)
                            }
                            branchAction(turn, user: true)
                            if !row.userOnly {
                            let activity = session.activity[turn.id]
                            Text(turn.model.map { "Agent · \($0)" } ?? "Agent").font(.caption).foregroundStyle(.secondary)
                            ForEach(turn.commands ?? []) { record in
                                let preview = session.reviewTurn == turn.id
                                    ? session.pendingReviews.first { $0.isCommand && $0.id == record.id } : nil
                                NativeAgentCommandCard(record: record, canDecide: preview.map { session.canDecide($0, turn: turn.id) } == true) { accepted, always in
                                    guard let preview else { return false }
                                    return await session.decide(preview, turn: turn.id, accepted: accepted, always: always, engine: engine, current: workspaceCurrent)
                                }.id(record.id)
                            }
                            if let tools = activity?.tools.filter({ $0.name != "run_command" || turn.commands?.isEmpty != false }), !tools.isEmpty {
                                DisclosureGroup("Tool calls (\(tools.count))") {
                                    ForEach(tools.indices, id: \.self) { index in
                                        let tool = tools[index]
                                        let status = tool.ok.map { $0 ? "Completed" : "Failed" }
                                            ?? (turn.status == "running" ? "Running" : "Outcome unavailable")
                                        DisclosureGroup {
                                            if let input = tool.input { Text("Input").font(.caption.bold()); Text(formattedNativeToolJSON(input)).font(.caption.monospaced()).textSelection(.enabled) }
                                            if let result = tool.result { Text("Result").font(.caption.bold()); Text(formattedNativeToolJSON(result)).font(.caption.monospaced()).textSelection(.enabled) }
                                        } label: {
                                            Text(tool.label + " · " + status).lineLimit(1).truncationMode(.middle)
                                        }
                                    }
                                }.font(.caption)
                                if let openProjectProposals, tools.contains(where: { $0.name == "propose_workspace_changes" && $0.ok == true }) {
                                    Button("Review proposed project changes", action: openProjectProposals)
                                        .font(.callout)
                                }
                            }
                            if turn.status == "running", session.stopPending || !(turn.commands ?? []).contains(where: { $0.state == "awaiting_approval" || $0.state == "running" }) {
                                HStack {
                                    ProgressView().controlSize(.small)
                                    Text(session.stopPending ? "Stopping…" : session.reviewTurn == turn.id && !session.pendingReviews.isEmpty ? "Waiting for your review" : activity?.phase ?? "Starting…")
                                        .lineLimit(1).truncationMode(.middle)
                                }.font(.caption).foregroundStyle(.secondary)
                            }
                            if let answer = turn.answer ?? turn.error ?? activity?.answer {
                                message(session.document("\(turn.id)-agent", answer), turn: turn.id, side: .assistant)
                                if turn.answer != nil { branchAction(turn, user: false) }
                            }
                            }
                        }.frame(maxWidth: .infinity, alignment: .leading)
                    }
                    Color.clear.frame(height: 1).id(ConversationAnchor.latest).accessibilityHidden(true)
                }.padding(10)
            }.accessibilityLabel("Conversation")
             .overlay(alignment: .bottomTrailing) {
                 if !session.transcript.isEmpty {
                     let pending = session.reviewTurn == session.tip && !session.stopPending
                         ? session.pendingReviews.first(where: \.isCommand) : nil
                     if let pending {
                         Button { scroll.scrollTo(pending.id, anchor: .center) } label: {
                             Label("Approval needed", systemImage: "exclamationmark.circle")
                         }.buttonStyle(.borderedProminent).padding(8)
                     } else {
                         Button { scroll.scrollTo(ConversationAnchor.latest, anchor: .bottom) } label: {
                             Label("Latest message", systemImage: "arrow.down.to.line")
                         }.accessibilityLabel("Jump to latest message").help("Jump to latest message").padding(8)
                     }
                 }
             }
             .onChange(of: session.tip, initial: true) { _, _ in
                 scroll.scrollTo(ConversationAnchor.latest, anchor: .bottom)
             }
            }
            if let user = session.selection?.userFork { Text("New branch from \(user ? "user" : "assistant") message. \(session.branchEdit?.user == false ? "Save the edited answer to create it." : "Send to start it.")").font(.caption) }
            if let turn = session.reviewTurn, turn == session.tip {
                ForEach(session.pendingReviews.filter { !$0.isCommand }) { change in
                    Button {
                        openReview = OpenReview(turn: turn, change: change)
                    } label: {
                        Label("Review \(change.path ?? change.name)", systemImage: "doc.badge.ellipsis").lineLimit(1)
                    }.frame(maxWidth: .infinity, alignment: .leading).padding(.horizontal, 12).padding(.vertical, 4)
                }
            }
            if let error = [session.error, session.reviewError, session.reviewReadError, session.historyError].first(where: { !$0.isEmpty }) {
                Text(error).font(.caption).foregroundStyle(.red).padding(6).textSelection(.enabled)
            }
            Divider()
            VStack(alignment: .leading, spacing: 4) {
                if let edit = session.branchEdit { Text("Edit \(edit.user ? "user" : "assistant") message · The original stays unchanged.").font(.caption) }
                composer
                if !session.attachments.isEmpty {
                    ScrollView(.horizontal) {
                        HStack {
                            ForEach(session.attachments) { file in
                                VStack {
                                    NativeMediaPreview(url: nil, name: file.name, video: file.video, draft: file)
                                        .frame(width: 140, height: 94)
                                    Button("Remove \(file.name)", systemImage: "xmark") {
                                        session.attachments.removeAll { $0.id == file.id }
                                    }.labelStyle(.iconOnly).disabled(!canAttach)
                                }
                            }
                        }
                    }
                }
                if session.preparingMedia { ProgressView("Preparing attachment…").controlSize(.small) }
                HStack {
                    if session.branchEdit?.user != false {
                        Menu {
                            Button("Attach media…") { importingMedia = true }
                            Button("Take picture") { cameraMode = .photo }
                            Button("Record video") { cameraMode = .video }
                        } label: { Label("Attachments", systemImage: "paperclip").labelStyle(.iconOnly) }
                        .disabled(!canAttach)
                    }
                    Spacer()
                    if session.canStop {
                        Button { Task { await session.stop(engine) } } label: {
                            Image(systemName: "stop.fill").frame(width: 24, height: 24)
                        }.accessibilityLabel("Stop").disabled(reason: session.stopPending ? "A stop request is in progress." : nil)
                    } else {
                        if session.branchEdit?.user != false {
                            Button("Send as goal") { Task { await send(goalAssigned: true) } }
                                .buttonStyle(.borderless).disabled(reason: sendDisabled)
                        }
                        Button { Task { await send() } } label: {
                            Image(systemName: session.branchEdit?.user == false ? "checkmark" : "arrow.up").frame(width: 24, height: 24)
                        }.accessibilityLabel(session.branchEdit?.user == false ? "Save assistant branch" : "Send")
                            .help(session.branchEdit?.user == false ? "Save assistant branch (⇧↩)" : "Send (⇧↩)")
                            .disabled(reason: sendDisabled)
                    }
                }.buttonStyle(.borderedProminent).buttonBorderShape(.circle)
            }.padding(12).background(.quaternary, in: RoundedRectangle(cornerRadius: 14))
            PaneStatusBar {
                NativeAgentStatus(session: session, engine: engine)
                Spacer()
                Button { if let newConversation { newConversation(nil, nil) } else { session.select(nil) } } label: {
                    Image(systemName: "square.and.pencil")
                }.accessibilityLabel("New conversation").help("New conversation").layoutPriority(1)
            }
        }
        .sheet(item: $openReview) { proposal in
            VStack(alignment: .leading, spacing: 12) {
                Text(proposal.change.path ?? proposal.change.name).font(.headline)
                Text("Compare the saved source with the proposed replacement. Approval lets the host recheck and attempt the edit.")
                    .font(.caption).foregroundStyle(.secondary)
                ScrollView {
                    VStack(alignment: .leading, spacing: 12) {
                        reviewText("Before", proposal.change.oldText)
                        reviewText("Proposed", proposal.change.newText)
                    }.frame(maxWidth: .infinity, alignment: .leading)
                }
                if !session.reviewError.isEmpty {
                    Text(session.reviewError).font(.caption).foregroundStyle(.red).textSelection(.enabled)
                }
                HStack {
                    Button("Close") { openReview = nil }.keyboardShortcut(.cancelAction)
                    Spacer()
                    Group {
                        Button("Reject") { decide(proposal, accepted: false) }
                        Button("Approve") { decide(proposal, accepted: true) }.buttonStyle(.borderedProminent)
                    }.disabled(reason: !session.canDecide(proposal.change, turn: proposal.turn) ? "This preview is no longer actionable. Close and read the current review." : nil)
                }
            }.padding().frame(idealWidth: 680, minHeight: 360, idealHeight: 500)
        }
        #if os(iOS)
        .sheet(item: $recordedInspection) { inspection in
            inspection.onChange(of: inspection.sourceCurrent, initial: true) { _, current in
                if !current { recordedInspection = nil }
            }
        }
        #endif
    }
    private func reviewText(_ title: String, _ text: String) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            Text(title).font(.subheadline.bold())
            if text.isEmpty {
                Text("Empty").font(.caption).foregroundStyle(.secondary)
            } else {
                Text(verbatim: text).font(.system(.body, design: .monospaced)).textSelection(.enabled)
            }
        }
    }
    private func decide(_ review: OpenReview, accepted: Bool) {
        Task {
            if await session.decide(review.change, turn: review.turn, accepted: accepted, engine: engine, current: workspaceCurrent),
               openReview?.id == review.id { openReview = nil }
        }
    }
    @ViewBuilder private func branchAction(_ turn: AgentTurn, user: Bool) -> some View {
        if session.messageForks && (turn.backend == nil || turn.backend == "python") {
            HStack {
                Spacer()
                Menu {
                    Button(user ? "Branch from user message" : "Branch from assistant message") {
                        if let newConversation { newConversation(turn.id, user) } else { session.select(turn.id, fork: user) }
                    }
                } label: { Image(systemName: "ellipsis.circle") }
                .buttonStyle(.plain).fixedSize().accessibilityLabel(user ? "User message actions" : "Assistant message actions")
            }
        }
    }
    private var sendDisabled: String? {
        if engine == nil { return "Connect to a workspace server first." }
        if !session.historyLoaded { return "Wait for conversation history to load." }
        if session.sending || session.branchEdit?.user != false && session.running { return "Wait for the current agent turn to finish." }
        if session.preparingMedia { return "Wait for the attachment to finish preparing." }
        if session.branchEdit?.user != false && session.attachments.isEmpty && session.prompt.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty {
            return "Enter a message or attach a file."
        }
        return nil
    }
</ui:copy>

The workspace polls only while Agent is visible or owns a running turn. This
keeps capture answers available when the reader switches to source. Each reply
requires the same workspace and turn plus the engine’s current capture ID.

Capture the prompt before sending and clear it only if the user has not typed a replacement. An optimistic running record prevents a second send before the next history refresh.

The iPhone inspector is owned by the Agent pane instead of its scrolling message row. When the keyboard takes vertical space, the selected recorded source keeps its inspector. If the recorded source or workspace closes, retire that presentation.

Sort each conversation by its newest message, keeping favorites first in
History. Cross-session branches sort independently while same-session replies
stay under their parent. The history strip counts each displayed session once. A retry restarts the history read or flags request
without changing the open conversation or its activity subscription.

<ui:copy id="simple-42e0887630-1">
    private var presentRecordedInspection: ((NativeDebugInspector) -> Void)? {
        #if os(iOS)
        return { inspection in
            guard inspection.sourceCurrent else { return }
            recordedInspection = inspection
        }
        #else
        return nil
        #endif
    }
    private func updateDraftLanguage(_ scope: DraftLanguageScope?) {
        let buffer = session.draft
        if let draftLanguage {
            if buffer.language === draftLanguage { buffer.language = nil }
            draftLanguage.close()
            self.draftLanguage = nil
        }
        guard scope != nil, let engine, workspaceCurrent() else { return }
        let language = NativeLanguage(engine: engine, buffer: buffer, ownerCurrent: workspaceCurrent)
        draftLanguage = language
        buffer.language = language
        language.start()
    }

    private var composer: some View {
        let buffer = session.draft
        let revision = buffer.sourceEditIdentity
        let languageScope = buffer.text.isEmpty ? nil : engine.map {
            DraftLanguageScope(session: ObjectIdentifier($0.session), origin: $0.origin,
                               root: workspaceAddress.map(ExactSourceText.init),
                               workspace: workspaceID.map(ExactSourceText.init), epoch: workspaceEpoch)
        }
        let source = NativeRecordedMessageSource(turn: "draft", side: .user, workspace: workspaceAddress, workspaceID: workspaceID, draft: true) {
            workspaceCurrent() && buffer.sourceEditIdentity == revision
        }
        return LanguageEditor(buffer: buffer, debugger: debugger, recordedDebug: source, recordedRunEngine: engine,
                              presentRecordedInspection: presentRecordedInspection, submitMessage: { Task { await send() } })
            .id(buffer.id).frame(height: 92).accessibilityLabel("Message")
            .onChange(of: revision) { _, _ in
                debugger?.retireAgentDraft(buffer)
            }
            .onAppear { updateDraftLanguage(languageScope) }
            .onChange(of: languageScope) { _, scope in updateDraftLanguage(scope) }
            .fileImporter(isPresented: $importingMedia, allowedContentTypes: [.image, .movie], onCompletion: attachExisting)
            .sheet(item: $cameraMode) { mode in
                let lease = mediaLease, tip = session.tip
                NativeCameraSheet(mode: mode) { file in
                    if mediaLease == lease, session.tip == tip, workspaceCurrent(), canAttach { session.attach(file) }
                }
            }
            .onDisappear {
                mediaLease = UUID()
                cameraMode = nil
                updateDraftLanguage(nil)
            }
    }

    private func message(_ buffer: DocumentBuffer, turn: String, side: RecordedMessageSide) -> some View {
        let source = NativeRecordedMessageSource(turn: turn, side: side, workspace: workspaceAddress, workspaceID: workspaceID) { [weak session, weak buffer] in
            guard let session, let buffer, workspaceCurrent() else { return false }
            return session.owns(buffer, turn: turn, side: side)
        }
        return VStack(alignment: .leading, spacing: 4) {
        LanguageEditor(buffer: buffer, debugger: debugger, recordedDebug: source, recordedRunEngine: engine, recordedPatchReview: reviewPatch.map { review in
            { line in review(buffer, source, line) }
        }, presentRecordedInspection: presentRecordedInspection).id(buffer.id)
            .frame(height: min(420, max(100, CGFloat(buffer.text.components(separatedBy: "\n").count) * 22 + 36)))
            .accessibilityElement(children: .contain)
            .accessibilityLabel(side == .user ? "Recorded user message" : "Recorded assistant message")
        NativeEmbeddedMedia(buffer: buffer, engine: engine, isMessage: true)
        }
    }
    private func send(goalAssigned: Bool = false) async {
        guard let engine, workspaceCurrent(), sendDisabled == nil,
              session.draft.sourceEditorState?()?.composing != true else { return }
        if let edit = session.branchEdit, !edit.user {
            let text = session.prompt
            session.sending = true; session.mutation += 1
            defer { session.sending = false; session.mutation += 1 }
            do {
                let turn: AgentTurn = try await engine.request("POST", "/api/docs/workspace/agent/branch", body: ["turn": edit.turn, "source_hash": nativeSourceHash(edit.source), "answer": text, "request_id": edit.request])
                guard workspaceCurrent() else { return }
                session.turns.removeAll { $0.id == turn.id }; session.turns.append(turn); session.selection = .init(id: turn.id); session.openedTip = turn.id; session.conversationKey = turn.session
                if exactUTF8(session.prompt, text) { session.prompt = ""; session.branchEdit = nil }
                else { session.branchEdit = .init(turn: turn.id, user: false, source: text, request: UUID().uuidString.replacingOccurrences(of: "-", with: "").lowercased()) }
            } catch { if workspaceCurrent() { session.error = error.localizedDescription + " Your edited answer is retained. Refresh history before retrying." } }
            return
        }
        let draft = session.prompt, attachments = session.attachments
        let submitted = draft.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty ? "Please inspect the attached files." : draft
        let parent = session.tip, fork = session.selection?.userFork
        if let backend = session.turns.first(where: { $0.id == parent })?.backend, backend != "python" {
            session.error = "This conversation uses a different agent. Start a new conversation to send with Hickory Python."
            return
        }
        guard fork == nil || session.messageForks else {
            session.error = "This workspace server does not support message branches. Update the server before sending."
            return
        }
        let submittedDraft = session.draft.sourceEditIdentity
        session.sending = true; session.error = ""; session.mutation += 1
        defer { if workspaceCurrent() { session.replayEarlyEvents(for: ""); session.sending = false; session.mutation += 1 } }
        do {
            var context = try session.liveAgentContext()
            if !attachments.isEmpty {
                if context == nil { context = ["buffers": []] }
                context?["attachments"] = attachments.map(\.wire)
            }
            let started = try await engine.send(submitted, parent: parent, provider: session.provider, model: session.model, effort: session.effort, context: context, fork: fork, goalAssigned: goalAssigned)
            guard workspaceCurrent() else { return }
            session.liveTurn = context == nil ? nil : started.session_id
            session.conversationKey = fork == nil ? session.conversationKey ?? session.turns.first(where: { $0.id == parent })?.session : nil
            session.selection = .init(id: started.session_id); session.openedTip = started.session_id; session.branchEdit = nil
            session.turns.append(AgentTurn(id: started.session_id, prompt: submitted, status: "running", parent_id: parent, parent_is_user: fork,
                attachments: attachments.enumerated().map { NativeAgentMedia(name: $0.element.name, media_type: $0.element.type, index: $0.offset) }))
            session.attachments = []
            session.replayEarlyEvents(for: started.session_id)
            if session.draft.sourceEditIdentity == submittedDraft && exactUTF8(session.prompt, draft)
                && session.draft.sourceEditorState?()?.composing != true {
                session.prompt = ""
                #if os(iOS)
                session.draft.releaseSourceFocus?()
                #endif
            }
        } catch { if workspaceCurrent() { session.error = "\(error.localizedDescription) The request was not retried. Refresh history before sending again." } }
    }
}
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

## Attach a review thread to the recorded patch line

Take the line number and literal quote from the retained message. The thread
stores its complete source hash and message identity alongside the comment.
Choosing a different row changes the discussion target. Commenting leaves
the message and workspace source untouched.

<ui:copy id="apple-recorded-patch-comment">
struct NativePatchCommentAnchor {
    var path: String
    var hash: String
    var line: Int
    var opening: Int
    var turn: String
    var quote: String
    var current: @MainActor () -> Bool

    var target: [String: Any] {
        ["kind": "patch-line", "path": path, "quote": quote, "source_hash": hash, "lines": [line, line],
         "relationship": ["turn": turn, "side": "assistant", "patch_opening_line": opening]]
    }
}

struct NativePatchCommentView: View {
    let anchor: NativePatchCommentAnchor
    let engine: Engine

    private struct Target: Decodable {
        var kind: String
        var path: String
        var quote: String
        var source_hash: String
        var lines: [Int]
    }
    private struct Event: Decodable, Identifiable {
        var id: String
        var thread: String
        var target: Target?
        var body: String
        var actor: String
    }
    private struct History: Decodable {
        var scope: String
        var events: [Event]
    }

    @State private var history: History?
    @State private var selectedThread: String?
    @State private var bodyText = ""
    @State private var notice = ""
    @State private var busy = false

    private var threads: [Event] {
        history?.events.filter { event in
            guard let target = event.target else { return false }
            return target.kind == "patch-line" && exactUTF8(target.path, anchor.path)
                && target.source_hash == anchor.hash && target.lines == [anchor.line, anchor.line]
                && exactUTF8(target.quote, anchor.quote)
        } ?? []
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            Text("Patch line \(anchor.line)").font(.headline)
            Text(anchor.quote).font(.caption.monospaced()).textSelection(.enabled)
            if !threads.isEmpty {
                Picker("Review thread", selection: $selectedThread) {
                    ForEach(threads) { thread in Text(String(thread.body.prefix(50))).tag(Optional(thread.thread)) }
                    Text("New thread").tag(String?.none)
                }
                if let selectedThread {
                    ScrollView {
                        VStack(alignment: .leading, spacing: 6) {
                            ForEach(history?.events.filter { $0.thread == selectedThread } ?? []) { event in
                                Text(event.body).textSelection(.enabled)
                            }
                        }.frame(maxWidth: .infinity, alignment: .leading)
                    }.frame(maxHeight: 160)
                }
            }
            TextField(selectedThread == nil ? "Write a comment" : "Write a reply", text: $bodyText, axis: .vertical)
                .textFieldStyle(.roundedBorder).lineLimit(2...5)
            HStack {
                Button(selectedThread == nil ? "Save comment" : "Save reply") { Task { await save() } }
                    .disabled(reason: busy ? "An operation is already in progress." : history == nil ? "Wait for the comment history to load." : !anchor.current() ? "Refresh comments against the current source." : bodyText.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty ? "Enter a comment first." : nil)
                Button("Refresh comments") { Task { await refresh() } }.disabled(reason: busy ? "An operation is already in progress." : nil)
            }
            if !notice.isEmpty { Text(notice).font(.caption).textSelection(.enabled) }
        }.padding(12).frame(idealWidth: 350).task { await refresh() }
    }

    private func load() async throws {
        let value: History = try await engine.request("GET", "/api/reviews")
        guard !Task.isCancelled, anchor.current() else { return }
        history = value
    }

    private func refresh() async {
        guard !busy, anchor.current() else { return }
        busy = true; notice = ""
        defer { busy = false }
        do {
            try await load()
            if selectedThread == nil || !threads.contains(where: { $0.thread == selectedThread }) {
                selectedThread = threads.first?.thread
            }
        } catch { notice = error.localizedDescription }
    }

    private func save() async {
        guard !busy, let history, anchor.current() else { return }
        let comment = bodyText, thread = selectedThread
        busy = true; notice = ""
        defer { busy = false }
        do {
            var request: [String: Any] = ["scope": history.scope, "action": "comment", "body": comment]
            if let thread { request["thread"] = thread } else { request["target"] = anchor.target }
            let saved: Event = try await engine.request("POST", "/api/reviews", body: request)
            guard anchor.current() else { return }
            if exactUTF8(bodyText, comment) { bodyText = "" }
            selectedThread = saved.thread
            try await load()
        } catch {
            self.history = nil
            notice = error.localizedDescription + " Refresh comments before retrying."
        }
    }
}
</ui:copy>

<ui:file path="apps/apple-simple/Sources/AgentPane.swift"><ui:paste select="#simple-42e0887630-0"/><ui:paste select="#simple-apple-agent-history"/><ui:paste select="#simple-apple-agent-pane"/><ui:paste select="#simple-42e0887630-1"/><ui:paste select="#apple-recorded-patch-comment"/></ui:file>

## `apps/apple-simple/Sources/NativeMedia.swift`

Photos are oriented and resized before admission. A native camera session starts after the user selects a capture action and retires when its sheet closes. Accepted video uses the same playback path as workspace media, while temporary draft copies exist only during preview.

<ui:copy id="apple-agent-media">
import AVFoundation
import AVKit
import ImageIO
import SwiftUI
import WebKit
import UniformTypeIdentifiers
#if os(macOS)
import AppKit
#else
import UIKit
#endif

struct NativeAgentMedia: Decodable, Identifiable {
    let name: String
    let media_type: String
    let index: Int
    var id: Int { index }
}

struct NativeMediaAttachment: Identifiable {
    let id = UUID()
    let name: String
    let type: String
    let bytes: Data
    var video: Bool { type.hasPrefix("video/") }
    var wire: [String: Any] { ["name": name, "media_type": type, "data": bytes.base64EncodedString()] }

    static func read(_ url: URL) async throws -> Self {
        try await Task.detached(priority: .userInitiated) {
            let access = url.startAccessingSecurityScopedResource()
            defer { if access { url.stopAccessingSecurityScopedResource() } }
            let values = try url.resourceValues(forKeys: [.fileSizeKey, .contentTypeKey])
            guard let size = values.fileSize, size > 0, size <= 25 * 1024 * 1024 else {
                throw EngineError(message: "Choose a nonempty image or video smaller than 25 MiB.")
            }
            let handle = try FileHandle(forReadingFrom: url)
            defer { try? handle.close() }
            if let type = nativeMediaKind(url.lastPathComponent), type.hasPrefix("video/") {
                let bytes = try handle.read(upToCount: 8 * 1024 * 1024 + 1) ?? Data()
                return try Self.video(url.lastPathComponent, type, bytes)
            }
            guard values.contentType?.conforms(to: .image) == true || nativeMediaKind(url.lastPathComponent)?.hasPrefix("image/") == true else {
                throw EngineError(message: "Choose an image or an MP4, MOV, WebM or Ogg video.")
            }
            let bytes = try handle.read(upToCount: 25 * 1024 * 1024 + 1) ?? Data()
            guard bytes.count <= 25 * 1024 * 1024 else { throw EngineError(message: "Choose an image smaller than 25 MiB.") }
            return try Self.photo(url.lastPathComponent, bytes)
        }.value
    }

    static func video(_ name: String, _ type: String, _ bytes: Data) throws -> Self {
        guard !bytes.isEmpty, bytes.count <= 8 * 1024 * 1024 else {
            throw EngineError(message: "Choose a nonempty video of at most 8 MiB or record a shorter clip.")
        }
        return Self(name: name, type: type, bytes: bytes)
    }

    static func photo(_ name: String, _ bytes: Data) throws -> Self {
        guard let image = CGImageSourceCreateWithData(bytes as CFData, nil) else {
            throw EngineError(message: "Could not read the image. Try a PNG or JPEG.")
        }
        for size in [1024, 768, 512, 256] {
            let options: [String: Any] = [
                kCGImageSourceCreateThumbnailFromImageAlways as String: true,
                kCGImageSourceCreateThumbnailWithTransform as String: true,
                kCGImageSourceThumbnailMaxPixelSize as String: size,
            ]
            guard let thumbnail = CGImageSourceCreateThumbnailAtIndex(image, 0, options as CFDictionary) else { break }
            let png = NSMutableData()
            guard let encoder = CGImageDestinationCreateWithData(png as CFMutableData, UTType.png.identifier as CFString, 1, nil) else { break }
            CGImageDestinationAddImage(encoder, thumbnail, nil)
            if CGImageDestinationFinalize(encoder), png.length <= 128 * 1024 {
                let stem = (name as NSString).deletingPathExtension
                return Self(name: String(stem.prefix(60)) + ".png", type: "image/png", bytes: png as Data)
            }
        }
        throw EngineError(message: "Could not prepare the photo. Crop it or choose a smaller picture.")
    }
}

func nativeMediaKind(_ path: String) -> String? {
    switch (path as NSString).pathExtension.lowercased() {
    case "mp4", "m4v": "video/mp4"
    case "mov": "video/quicktime"
    case "webm": "video/webm"
    case "ogv": "video/ogg"
    case "png", "jpg", "jpeg", "gif", "webp", "svg", "avif", "bmp", "ico", "tif", "tiff", "heic", "heif": "image/*"
    default: nil
    }
}

extension Engine {
    func mediaURL(_ path: String) -> URL? {
        var url = URLComponents(url: origin, resolvingAgainstBaseURL: false)
        url?.path = "/api/asset"
        url?.queryItems = [URLQueryItem(name: "path", value: path)]
        return url?.url
    }

    func attachmentURL(_ turn: String, _ index: Int) -> URL? {
        guard !turn.isEmpty, turn.utf8.allSatisfy({ (48...57).contains($0) || (97...122).contains($0) || $0 == 45 }) else { return nil }
        return URL(string: "/api/docs/workspace/agent/turns/\(turn)/attachments/\(index)", relativeTo: origin)?.absoluteURL
    }
}

private func mediaHTML(_ url: String, name: String, video: Bool) -> String {
    func escape(_ value: String) -> String {
        value.replacingOccurrences(of: "&", with: "&amp;").replacingOccurrences(of: "\"", with: "&quot;")
            .replacingOccurrences(of: "<", with: "&lt;")
    }
    let src = escape(url), label = escape(name)
    let element = video
        ? "<video controls playsinline preload=metadata src=\"\(src)\" aria-label=\"\(label)\"></video>"
        : "<img src=\"\(src)\" alt=\"\(label)\">"
    return """
    <!doctype html><meta name="viewport" content="width=device-width, initial-scale=1">
    <meta http-equiv="Content-Security-Policy" content="default-src 'none'; img-src https: http: data:; media-src https: http: data:; style-src 'unsafe-inline'">
    <style>html,body{margin:0;height:100%;color-scheme:light dark}body{display:grid;place-items:center}img,video{width:100%;height:100%;object-fit:contain}</style>
    \(element)
    """
}

#if os(macOS)
private struct NativeWebMedia: NSViewRepresentable {
    let address: String
    let name: String
    var video = false
    func makeNSView(context: Context) -> WKWebView { makeMediaWebView(address, name: name, video: video) }
    func updateNSView(_ view: WKWebView, context: Context) {}
}
#else
private struct NativeWebMedia: UIViewRepresentable {
    let address: String
    let name: String
    var video = false
    func makeUIView(context: Context) -> WKWebView { makeMediaWebView(address, name: name, video: video) }
    func updateUIView(_ view: WKWebView, context: Context) {}
}
#endif

@MainActor private func makeMediaWebView(_ address: String, name: String, video: Bool) -> WKWebView {
    let config = WKWebViewConfiguration()
    #if os(iOS)
    config.allowsInlineMediaPlayback = true
    #endif
    config.defaultWebpagePreferences.allowsContentJavaScript = false
    config.websiteDataStore = .nonPersistent()
    let view = WKWebView(frame: .zero, configuration: config)
    view.loadHTMLString(mediaHTML(address, name: name, video: video), baseURL: nil)
    return view
}

struct NativeMediaPreview: View {
    let url: URL?
    let name: String
    let video: Bool
    var draft: NativeMediaAttachment? = nil
    @State private var player: AVPlayer?
    @State private var temporary: URL?
    @State private var notice: String?
    @State private var fallback = false

    var body: some View {
        Group {
            if let notice { Text(notice).font(.caption) }
            else if fallback, let address = draft.map({ "data:\($0.type);base64,\($0.bytes.base64EncodedString())" }) ?? url?.absoluteString {
                NativeWebMedia(address: address, name: name, video: true).id(address).accessibilityLabel(name)
            } else if video {
                if let player { VideoPlayer(player: player).accessibilityLabel(name) }
                else { ProgressView().accessibilityLabel("Opening \(name)") }
            } else if let address = draft.map({ "data:image/png;base64,\($0.bytes.base64EncodedString())" }) ?? url?.absoluteString {
                NativeWebMedia(address: address, name: name).id(address).accessibilityLabel(name)
            } else { Text("Media is unavailable. Reconnect to the workspace and try again.") }
        }
        .task(id: draft?.id.uuidString ?? url?.absoluteString) {
            guard video else { return }
            fallback = false; notice = nil
            do {
                var target = url
                if let draft {
                    let ext = (draft.name as NSString).pathExtension
                    let copy = FileManager.default.temporaryDirectory.appendingPathComponent("hickory-\(UUID()).\(ext)")
                    try draft.bytes.write(to: copy, options: .atomic)
                    temporary = copy
                    target = copy
                }
                guard let target else { throw EngineError(message: "Video is unavailable. Refresh the conversation.") }
                let item = AVPlayerItem(url: target)
                player = AVPlayer(playerItem: item)
                if !(try await item.asset.load(.isPlayable)), !Task.isCancelled {
                    player = nil
                    fallback = true
                }
            } catch {
                if !Task.isCancelled {
                    player = nil
                    if url != nil || draft != nil { fallback = true }
                    else { notice = "Could not open \(name). Check the file and try again." }
                }
            }
        }.onDisappear {
            player?.pause(); player = nil
            if let temporary { try? FileManager.default.removeItem(at: temporary) }
            temporary = nil
        }
    }
}

struct NativeEmbeddedMedia: View {
    let buffer: DocumentBuffer
    let engine: Engine?
    var isMessage = false

    private struct Embed: Identifiable {
        let id: Int
        let url: URL
        let name: String
        let video: Bool
    }

    private var embeds: [Embed] {
        let markup = buffer.inlineMarkup
        guard let engine, exactUTF8(markup.source, buffer.text) else { return [] }
        let text = buffer.text as NSString
        let path = isMessage ? "" : buffer.file.path
        return markup.media.compactMap { link in
            let start = link.sourceRange.location
            guard NSMaxRange(link.range) <= text.length else { return nil }
            let local = workspaceLinkTarget(link.href, relativeTo: path)?.path
            let remote = URL(string: link.href).flatMap { ["https", "http"].contains($0.scheme ?? "") && $0.host != nil ? $0 : nil }
            guard let url = local.flatMap(engine.mediaURL) ?? remote else { return nil }
            return Embed(id: start, url: url, name: text.substring(with: link.range),
                         video: nativeMediaKind(local ?? url.path)?.hasPrefix("video/") == true)
        }
    }

    var body: some View {
        let reading = embeds
        if !reading.isEmpty {
            ScrollView(.horizontal) {
                LazyHStack {
                    ForEach(reading) { item in
                        NativeMediaPreview(url: item.url, name: item.name, video: item.video)
                            .frame(width: 224, height: 142)
                    }
                }
            }.frame(height: 142)
        }
    }
}

enum NativeCameraMode: String, Identifiable {
    case photo, video
    var id: Self { self }
}

@MainActor
private final class NativeCamera: NSObject, ObservableObject, AVCapturePhotoCaptureDelegate, AVCaptureFileOutputRecordingDelegate {
    let session = AVCaptureSession()
    let photoOutput = AVCapturePhotoOutput()
    let movieOutput = AVCaptureMovieFileOutput()
    private let queue = DispatchQueue(label: "com.hickorydocs.camera-session")
    @Published private(set) var ready = false
    @Published private(set) var recording = false
    @Published private(set) var notice: String?
    private var active = true
    var deliver: ((NativeMediaAttachment) -> Void)?

    func open(_ mode: NativeCameraMode) async {
        let allowed = await AVCaptureDevice.requestAccess(for: .video)
        guard active, !Task.isCancelled else { return }
        guard allowed, let device = AVCaptureDevice.default(for: .video) else {
            notice = "Allow camera access in Settings or attach an existing file."; return
        }
        var microphone: AVCaptureDevice?
        if mode == .video, let device = AVCaptureDevice.default(for: .audio),
           await AVCaptureDevice.requestAccess(for: .audio) { microphone = device }
        guard active, !Task.isCancelled else { return }
        let configured = await withCheckedContinuation { (result: CheckedContinuation<Bool, Never>) in
            let session = session, photo = photoOutput, movie = movieOutput, mic = microphone
            queue.async {
                guard let camera = try? AVCaptureDeviceInput(device: device), session.canAddInput(camera) else {
                    result.resume(returning: false); return
                }
                session.beginConfiguration()
                if session.canSetSessionPreset(.vga640x480) { session.sessionPreset = .vga640x480 }
                session.addInput(camera)
                let output: AVCaptureOutput = mode == .photo ? photo : movie
                guard session.canAddOutput(output) else {
                    session.commitConfiguration(); result.resume(returning: false); return
                }
                session.addOutput(output)
                if let mic, let input = try? AVCaptureDeviceInput(device: mic), session.canAddInput(input) { session.addInput(input) }
                session.commitConfiguration()
                session.startRunning()
                result.resume(returning: session.isRunning)
            }
        }
        guard active else { return }
        ready = configured
        if !configured { notice = "Could not start the camera. Try again or attach an existing file." }
    }

    func capture(_ mode: NativeCameraMode) {
        guard ready, active else { return }
        if mode == .photo {
            ready = false
            photoOutput.capturePhoto(with: AVCapturePhotoSettings(), delegate: self)
        } else if recording {
            movieOutput.stopRecording()
        } else {
            let url = FileManager.default.temporaryDirectory.appendingPathComponent("hickory-camera-\(UUID()).mov")
            movieOutput.maxRecordedDuration = CMTime(seconds: 15, preferredTimescale: 600)
            movieOutput.maxRecordedFileSize = 8 * 1024 * 1024
            recording = true
            movieOutput.startRecording(to: url, recordingDelegate: self)
        }
    }

    func close() {
        active = false; ready = false; deliver = nil
        if movieOutput.isRecording { movieOutput.stopRecording() }
        let session = session
        queue.async { if session.isRunning { session.stopRunning() } }
    }

    nonisolated func photoOutput(_ output: AVCapturePhotoOutput, didFinishProcessingPhoto photo: AVCapturePhoto, error: Error?) {
        let bytes = photo.fileDataRepresentation()
        Task { @MainActor in
            guard active else { return }
            do {
                guard let bytes, error == nil else { throw EngineError(message: "Could not take a picture. Try again.") }
                deliver?(try NativeMediaAttachment.photo("camera-photo.png", bytes))
            } catch { notice = error.localizedDescription; ready = true }
        }
    }

    nonisolated func fileOutput(_ output: AVCaptureFileOutput, didFinishRecordingTo url: URL,
                               from connections: [AVCaptureConnection], error: Error?) {
        Task { @MainActor in
            defer { try? FileManager.default.removeItem(at: url) }
            guard active else { return }
            recording = false
            do {
                if let error, (error as NSError).userInfo[AVErrorRecordingSuccessfullyFinishedKey] as? Bool != true { throw error }
                deliver?(try NativeMediaAttachment.video("camera-video.mov", "video/quicktime", Data(contentsOf: url)))
            } catch { notice = "Could not save the recording. Try a shorter clip or attach a video." }
        }
    }
}

#if os(macOS)
private struct NativeCameraPreview: NSViewRepresentable {
    let session: AVCaptureSession
    final class Surface: NSView {
        let camera = AVCaptureVideoPreviewLayer()
        override func layout() { super.layout(); camera.frame = bounds }
    }
    func makeNSView(context: Context) -> Surface {
        let view = Surface()
        view.wantsLayer = true; view.layer?.addSublayer(view.camera)
        view.camera.session = session; view.camera.videoGravity = .resizeAspect
        return view
    }
    func updateNSView(_ view: Surface, context: Context) {}
}
#else
private struct NativeCameraPreview: UIViewRepresentable {
    let session: AVCaptureSession
    final class Surface: UIView {
        override class var layerClass: AnyClass { AVCaptureVideoPreviewLayer.self }
    }
    func makeUIView(context: Context) -> Surface {
        let view = Surface()
        if let layer = view.layer as? AVCaptureVideoPreviewLayer { layer.session = session; layer.videoGravity = .resizeAspect }
        return view
    }
    func updateUIView(_ view: Surface, context: Context) {}
}
#endif

struct NativeCameraSheet: View {
    let mode: NativeCameraMode
    let accept: (NativeMediaAttachment) -> Void
    @Environment(\.dismiss) private var dismiss
    @StateObject private var camera = NativeCamera()

    var body: some View {
        VStack(spacing: 12) {
            NativeCameraPreview(session: camera.session).frame(minWidth: 260, minHeight: 210, idealHeight: 360)
            if let notice = camera.notice { Text(notice) }
            HStack {
                Button("Cancel") { dismiss() }
                Button(mode == .photo ? "Use photo" : camera.recording ? "Stop and use video" : "Start recording") {
                    camera.capture(mode)
                }.disabled(!camera.ready)
            }
        }.padding().task {
            camera.deliver = { file in accept(file); dismiss() }
            await camera.open(mode)
        }.onDisappear { camera.close() }
    }
}
</ui:copy>
<ui:file path="apps/apple-simple/Sources/NativeMedia.swift"><ui:paste select="#apple-agent-media"/></ui:file>

</ui:doc>
