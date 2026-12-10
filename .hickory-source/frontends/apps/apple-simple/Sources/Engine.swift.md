<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Use the existing engine protocol from Swift

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

Decode only the fields this frontend needs. The address is explicit runtime configuration, validated once. Requests have a timeout and never retry a mutation after an ambiguous failure. The browser uses the existing generated TypeScript client for these same routes.

Read managed Markdown through its document ID, using the source response without requesting rendering. Plain text retains the hash-based file endpoint. Document saves continue through the room-aware document endpoint with the loaded source baseline.

Source revisions below use the [exact UTF-8 mechanism](../../../../mechanisms/native-source-revisions.md). Swift linguistic equality does not establish identical program bytes. The buffer and language snapshots retain their String-facing renderer API, while exact revision values drive observation and source-derived work.

The Launch profiles control requests the catalog only when invoked. Command
profiles use the same source and catalog revision as Debug, then hand the
new session to the workspace terminal. Opening and typing in a source buffer
do not request the catalog.

Source reads negotiate a UTF-8 body so the editor can open a large file
without unescaping that file from a JSON string. Decode the small identity
header separately. Older engines can return their existing JSON response
to the same request.

Restart waits for the selected program's session to end. It reuses the
ordinary launch checks and captures breakpoint intentions again. The
floating control is available while the saved source is current. Attach
and test sessions require a fresh choice, and Stop cancels a pending restart.

Breakpoint mute belongs to the current debugger session. Display the mode
only after the engine acknowledges the exact request. A new debugger
session starts with ordinary breakpoint behavior.

A build report can carry a compiler message before the engine has proved a
saved source location. The diagnostic checks the exact reread bytes and
rejects columns inside a CRLF pair or UTF-16 surrogate pair before a jump.

<ui:copy id="simple-ff9425b170-0">
import Foundation
import CryptoKit

struct FileNode: Codable, Identifiable {
    var name: String
    var path: String
    var dir: Bool
    var children: [FileNode]?
    var doc_id: String?
    var generated_by: String?
    var language: String?
    var project_packages: Bool? = nil
    var project_members: Bool? = nil
    var project_profile: Bool? = nil
    var id: NativeSourceKey { NativeSourceKey(path) }
}
// Saved dependency links inherit the parent's target. A package's source
// distinguishes otherwise identical Cargo packages in the same lockfile.
enum NativePackageCommand: String, CaseIterable {
    case restore
    case resolve
    case checkUpdates = "check-updates"

    var title: String {
        switch self {
        case .restore: return "Restore packages"
        case .resolve: return "Resolve packages"
        case .checkUpdates: return "Check for package updates"
        }
    }
}

struct NativePackageReviewManifest: Decodable, Hashable {
    let path: String
    let manifest_hash: String
}

struct NativePackageUpdate: Decodable {
    let name: String
    let resolved: String
    let latest: String
    let target: String
    let review_name: String?
    let review_manifest: NativePackageReviewManifest?

    var summary: String { "\(name) \(resolved) → \(latest) · \(target)" }
}

private struct NativePackageUpdateReport: Decodable {
    let workspace_id: String
    let updates: [NativePackageUpdate]
}

struct NativePackageReading: Decodable {
    struct Declaration: Decodable {
        let name: String
        let requirement: String?
        let conditions: [String]
    }
    struct Identity: Hashable {
        let name: String
        let version: String
        let target: String?
        let source: String?
        var label: String { ["\(name) \(version)", target, source].compactMap { $0 }.joined(separator: " · ") }
    }
    struct Edge: Decodable {
        let name: String
        let requirement: String?
        let version: String?
        let source: String?
        func identity(target: String?) -> Identity? {
            version.map { Identity(name: name, version: $0, target: target, source: source) }
        }
    }
    struct Package: Decodable, Identifiable {
        let name: String
        let version: String
        let target: String?
        let source: String?
        let dependencies: [Edge]?
        let direct: Bool?
        var label: String {
            guard let direct else { return id.label }
            return id.label + (direct ? " · Top-level" : " · Transitive")
        }
        var id: Identity { Identity(name: name, version: version, target: target, source: source) }
    }
    struct Restore: Decodable {
        let state: String
        let source: String?
        let reason: String?
        let packages: [Package]?
    }
    let workspace_id: String
    let packages: [Declaration]
    let restore: Restore?
    let manifest_hash: String?
    let can_restore: Bool?
    let can_resolve: Bool?
    let can_check_updates: Bool?
    let can_read_updates: Bool?
    let shared_versions: String?
    let can_edit: Bool?

    private var checkedManifestHash: String? {
        guard let manifest_hash, manifest_hash.utf8.count == 64,
              manifest_hash.range(of: "^[0-9a-f]{64}$", options: .regularExpression) != nil else { return nil }
        return manifest_hash
    }

    var restoreHash: String? { can_restore == true ? checkedManifestHash : nil }

    func commandHash(_ action: NativePackageCommand) -> String? {
        switch action {
        case .restore: return restoreHash
        case .resolve: return can_resolve == true ? checkedManifestHash : nil
        case .checkUpdates: return can_check_updates == true ? checkedManifestHash : nil
        }
    }
    var updateReportHash: String? { can_read_updates == true ? checkedManifestHash : nil }

    var editHash: String? { can_edit == true ? checkedManifestHash : nil }

    func editRequest(manifest: String, workspace: String, name: String, version: String?) throws -> [String: Any] {
        guard exactUTF8(workspace_id, workspace) else {
            throw EngineError(message: "The workspace changed. Reopen Packages.")
        }
        guard let editHash else { throw EngineError(message: "Package edits are unavailable for this saved manifest.") }
        var change = ["kind": version == nil ? "remove" : "set", "name": name]
        if let version { change["version"] = version }
        return ["manifest": manifest, "workspace_id": workspace, "manifest_hash": editHash, "change": change]
    }

    func restoreRequest(manifest: String, workspace: String, action: NativePackageCommand = .restore) throws -> [String: String] {
        guard exactUTF8(workspace_id, workspace) else {
            throw EngineError(message: "The workspace changed. Reopen Packages.")
        }
        guard let hash = commandHash(action) else { throw EngineError(message: "This package action is unavailable for the saved manifest.") }
        return ["manifest": manifest, "workspace_id": workspace, "manifest_hash": hash]
    }
}

struct NativePackageEdit: Decodable {
    let workspace_id: String
    let before: String
    let after: String

    func validate(workspace: String, hash: String?) throws {
        guard exactUTF8(workspace_id, workspace) else {
            throw EngineError(message: "The workspace changed. Reopen Packages.")
        }
        guard let hash, nativeSourceHash(before) == hash else {
            throw EngineError(message: "The saved manifest changed. Reopen Packages.")
        }
    }
}

struct NativeBuildEnd: Decodable, Sendable {
    let line: Int
    let column: Int

    func offset(in source: String) -> Int? {
        guard line > 0, column > 0,
              let offset = languageOffset(source, ["line": line - 1, "character": column - 1]) else { return nil }
        let text = source as NSString
        guard offset < text.length else { return offset }
        return (0xDC00...0xDFFF).contains(text.character(at: offset)) ? nil : offset
    }
}

struct NativeBuildOutput: Decodable, Sendable {
    let path: String
    let line: Int
    let column: Int
    let source_hash: String?
    var end: NativeBuildEnd? = nil
}

struct NativeBuildDiagnostic: Decodable, Sendable {
    let path: String
    let line: Int
    let column: Int
    let severity: String
    let code: String
    let message: String
    let source_hash: String?

    var generated_location: NativeBuildOutput? = nil
    var end: NativeBuildEnd? = nil

    var compilerDiagnostic: Self? {
        guard let output = generated_location else { return nil }
        return Self(path: output.path, line: output.line, column: output.column,
                    severity: severity, code: code, message: message, source_hash: output.source_hash, end: output.end)
    }

    var hasLocationProof: Bool { source_hash != nil && line > 0 && column > 0 }
    var title: String { "\(path):\(line):\(column) · \(severity) \(code) · \(message)" }

    // The engine only supplies a hash for a completed build with matching saved-source stamps.
    // Check the reread bytes and the UTF-16 boundary before the workspace may reveal the position.
    func matches(_ source: String, hash: String? = nil) -> Bool {
        hasLocationProof && source_hash == (hash ?? nativeSourceHash(source)) && positionFits(source)
    }

    static func gutterLines(path: String, source: String, reports: [Self]) -> Set<Int> {
        let candidates = reports.compactMap { report -> Self? in
            if exactUTF8(report.path, path) { return report.hasLocationProof ? report : nil }
            guard let compiler = report.compilerDiagnostic, exactUTF8(compiler.path, path) else { return nil }
            return compiler
        }
        guard !candidates.isEmpty else { return [] }
        let hash = nativeSourceHash(source)
        return Set(candidates.filter { $0.matches(source, hash: hash) }.map { $0.line - 1 })
    }

    private func positionFits(_ source: String) -> Bool {
        guard let offset = languageOffset(source, ["line": line - 1, "character": column - 1]) else { return false }
        let text = source as NSString
        if offset == text.length { return offset == 0 || text.character(at: offset - 1) != 13 }
        let unit = text.character(at: offset)
        if (0xDC00...0xDFFF).contains(unit) { return false }
        return unit != 10 || offset == 0 || text.character(at: offset - 1) != 13
    }
}

struct NativeBuildReport: Decodable {
    let diagnostics: [NativeBuildDiagnostic]
    let done: Bool
}

enum NativeProjectOperation: String, CaseIterable {
    case build, rebuild, clean, publish, pack, test, analyze
}

struct NativeProjectCoverageTarget: Decodable {
    let path: String
    let language: String
}

struct NativeProjectMembership: Decodable {
    struct TestTerminal: Decodable {
        let terminal: String
        let exit_code: Int?

        var label: String {
            exit_code.map { "Last test terminal · exit \($0)" } ?? "Last test terminal"
        }
    }

    struct Configuration: Codable, Hashable {
        let configuration: String
        let platform: String
        let framework: String?

        init(configuration: String, platform: String, framework: String? = nil) {
            self.configuration = configuration
            self.platform = platform
            self.framework = framework
        }

        var label: String { [configuration, platform, framework].compactMap { $0 }.joined(separator: " · ") }
    }

    let workspace_id: String
    let members: [String]
    let configurations: [Configuration]?
    let manifest_hash: String?
    let can_build: Bool?
    let can_edit_members: Bool?
    let can_rebuild: Bool?
    let can_clean: Bool?
    let can_publish: Bool?
    let can_pack: Bool?
    let pack_configurations: [Configuration]?
    let can_test: Bool?
    var coverage: NativeProjectCoverageTarget? = nil
    let can_analyze: Bool?
    let analyze_configurations: [Configuration]?
    let test_configurations: [Configuration]?
    let last_test: TestTerminal?

    func supports(_ operation: NativeProjectOperation) -> Bool {
        guard buildHash != nil else { return false }
        switch operation {
        case .build: return can_build == true
        case .rebuild: return can_rebuild == true
        case .clean: return can_clean == true
        case .publish: return can_publish == true
        case .pack: return can_pack == true
        case .test: return can_test == true
        case .analyze: return can_analyze == true
        }
    }

    var editHash: String? { can_edit_members == true ? guardedHash : nil }
    var buildHash: String? {
        [can_build, can_rebuild, can_clean, can_publish, can_pack, can_test, can_analyze].contains(true) ? guardedHash : nil
    }

    private var guardedHash: String? {
        guard let manifest_hash, manifest_hash.utf8.count == 64,
              manifest_hash.range(of: "^[0-9a-f]{64}$", options: .regularExpression) != nil else { return nil }
        return manifest_hash
    }

    func buildRequest(manifest: String, workspace: String, selection: Configuration?, operation: NativeProjectOperation = .build, repeatTest: String? = nil) throws -> [String: Any] {
        guard exactUTF8(workspace_id, workspace), let buildHash else {
            throw EngineError(message: "The saved solution or workspace changed. Reopen Projects.")
        }
        var body: [String: Any] = ["manifest": manifest, "workspace_id": workspace, "manifest_hash": buildHash]
        guard supports(operation) else {
            throw EngineError(message: "\(operation.rawValue.capitalized) is unavailable for this saved manifest.")
        }
        if operation != .build { body["operation"] = operation.rawValue }
        if let repeatTest { body["repeat_test"] = repeatTest }
        if let selection {
            let actionConfigurations: [Configuration]? = switch operation {
            case .pack: pack_configurations
            case .test: test_configurations
            case .analyze: analyze_configurations
            default: nil
            }
            let choices = actionConfigurations ?? configurations
            guard choices?.contains(selection) == true else {
                throw EngineError(message: "Choose a saved solution configuration.")
            }
            var choice = ["configuration": selection.configuration, "platform": selection.platform]
            if let framework = selection.framework { choice["framework"] = framework }
            body["configuration"] = choice
        }
        return body
    }
}

struct FolderFileTemplate: Decodable, Identifiable {
    let id: String
    let label: String
    let name: String
}
struct FileTree: Decodable { var root: String; var root_path: String? = nil; var workspace_id: String? = nil; var tree: [FileNode]; var file_templates: [FolderFileTemplate]? = nil }
struct NativeStartupSource: Decodable {
    var version: Int
    var path: String
    var content: String
    var root_path: String
    var workspace_id: String?
    var doc_id: String? = nil
}
struct FileText: Decodable { var path: String; var content: String; var hash: String; var save_guard: String? = nil; var save_guard_reason: String? = nil }
struct FileSaved: Decodable { var path: String; var hash: String; var save_guard: String? = nil }
struct SavedDocument: Decodable { var path: String? = nil; var source: String; var updated_at: String?; var save_guard: String? = nil; var save_guard_reason: String? = nil }
struct NativeAgentCommand: Decodable, Identifiable {
    let id: String
    let argv: [String]
    let cwd: String
    let state: String
    let approval: String?
    let exit_status: Int?
    let signal: Int?
    let reason: String?
    let stdout: String?
    let stderr: String?
    let stdout_truncated: Bool?
    let stderr_truncated: Bool?

    var command: String {
        argv.map { argument in
            if !argument.isEmpty, argument.utf8.allSatisfy({
                (48...57).contains($0) || (65...90).contains($0) || (97...122).contains($0) || "_./:@%+=,-".utf8.contains($0)
            }) { return argument }
            return (try? JSONSerialization.data(withJSONObject: argument, options: [.fragmentsAllowed, .withoutEscapingSlashes]))
                .flatMap { String(data: $0, encoding: .utf8) } ?? argument
        }.joined(separator: " ")
    }
    var status: String {
        if let exit_status { return "Exit code \(exit_status)" }
        if let signal { return "Stopped by signal \(signal)" }
        switch state {
        case "running": return "Running…"
        case "declined": return "Declined"
        case "refused": return "Command refused"
        case "timed_out": return "Timed out"
        case "interrupted": return "Interrupted"
        case "exited": return "Finished"
        default: return "Outcome unavailable"
        }
    }
}

struct AgentTurn: Decodable, Identifiable {
    var id: String
    var prompt: String
    var title: String? = nil
    var answer: String?
    var error: String?
    var status: String
    var model: String? = nil
    var parent_id: String? = nil
    var parent_is_user: Bool? = nil
    var created_at: String? = nil
    var last_message_at_ms: Int64? = nil
    var session: String? = nil
    var backend: String? = nil
    var usage: NativeAgentEvent.Usage? = nil
    var commands: [NativeAgentCommand]? = nil
    var attachments: [NativeAgentMedia]? = nil

    var historyLabel: String {
        if let title, !title.isEmpty { return title }
        let line = prompt.trimmingCharacters(in: .whitespacesAndNewlines)
            .split(whereSeparator: \.isNewline).first.map(String.init) ?? "Conversation"
        return line.count > 60 ? String(line.prefix(59)).trimmingCharacters(in: .whitespaces) + "…" : line
    }
}
struct AgentTotals: Decodable {
    let subscription: Bool?
    let usd: Double?
    let input: Int
    let output: Int
    let cache_read: Int
    let cache_write: Int
    var tokens: Int { input + output + cache_read + cache_write }
}
struct AgentHistory: Decodable { var turns: [AgentTurn]; var totals: AgentTotals?; var message_forks: Bool? }
struct NativeAgentEvent: Decodable {
    struct Event: Decodable {
        let kind: String
        let name: String?
        let data: String?
        let text: String?
        let ok: Bool?
        let total_usage: Usage?
    }
    struct Usage: Decodable {
        let input_tokens: Int
        let output_tokens: Int
        let cache_read_input_tokens: Int
        let cache_creation_input_tokens: Int
        var tokens: Int { input_tokens + output_tokens + cache_read_input_tokens + cache_creation_input_tokens }
    }
    let run_id: String
    let exec_id: String
    let event: Event
}
struct TerminalOpened: Decodable { var id: String }
struct TerminalPage: Decodable { var bytes: [UInt8]; var next: Int?; var revision: String }
struct TerminalOK: Decodable { var ok: Bool }
struct StartedTurn: Decodable { var session_id: String }
struct EngineError: LocalizedError {
    var message: String
    var errorDescription: String? { message }
}
struct Engine {
    let origin: URL
    var session: URLSession = .shared
    init(address: String, session: URLSession = .shared) throws {
        guard let url = URL(string: address), ["http", "https"].contains(url.scheme), url.host != nil,
              url.user == nil, url.password == nil, url.query == nil, url.fragment == nil,
              url.path.isEmpty || url.path == "/" else {
            throw EngineError(message: "Enter the workspace server's http:// or https:// address, without a path or password.")
        }
        origin = url; self.session = session
    }
    private func exchange(_ method: String, _ path: String, query: [URLQueryItem],
                          body: [String: Any]? = nil, accept: String? = nil, uploadFile: URL? = nil) async throws -> (Data, HTTPURLResponse) {
        var components = URLComponents(url: origin, resolvingAgainstBaseURL: false)!
        components.path = path
        components.queryItems = query.isEmpty ? nil : query
        // The server decodes form queries, where an unescaped plus means a space.
        components.percentEncodedQuery = components.percentEncodedQuery?.replacingOccurrences(of: "+", with: "%2B")
        var request = URLRequest(url: components.url!)
        request.httpMethod = method
        request.timeoutInterval = method == "POST" && ["/api/git/commit-message", "/api/git/commit", "/api/git/push"].contains(path) ? 120 : 30
        if let accept {
            request.setValue(accept, forHTTPHeaderField: "Accept")
            request.setValue("identity", forHTTPHeaderField: "Accept-Encoding")
        }
        if let body { request.httpBody = try JSONSerialization.data(withJSONObject: body); request.setValue("application/json", forHTTPHeaderField: "Content-Type") }
        let (data, response): (Data, URLResponse)
        if let uploadFile {
            request.setValue("application/json", forHTTPHeaderField: "Content-Type")
            (data, response) = try await session.upload(for: request, fromFile: uploadFile)
        } else {
            (data, response) = try await session.data(for: request)
        }
        guard let response = response as? HTTPURLResponse else { throw EngineError(message: "No server response. Check the workspace address and reconnect.") }
        guard (200..<300).contains(response.statusCode) else {
            let object = try? JSONSerialization.jsonObject(with: data) as? [String: Any]
            let detail = object?["error"] as? String ?? String(data: data.prefix(600), encoding: .utf8) ?? "Request refused"
            throw EngineError(message: "\(detail) (HTTP \(response.statusCode)). Check the server and retry after reviewing its current state.")
        }
        return (data, response)
    }
    func request<T: Decodable>(_ method: String, _ path: String, query: [URLQueryItem] = [], body: [String: Any]? = nil,
                               accept: String? = nil, uploadFile: URL? = nil) async throws -> T {
        let (data, _) = try await exchange(method, path, query: query, body: body, accept: accept, uploadFile: uploadFile)
        if path=="/api/launch-profiles"{try validateNativeJSON(data,canonicalVersionKeys:["debug_protocol"])}
        if path.hasSuffix("/fence-debug"){try validateNativeReviewJSON(data,maxBytes:4096,versionKeys:["version","opening_line"],label:"Recorded fence Debug")}
        if path.hasSuffix("/fence-construction") {
            try validateNativeReviewJSON(data, maxBytes: 2 * 1024 * 1024,
                                         versionKeys: ["version", "opening_line", "opening_byte", "bytes"],
                                         label: "Recorded construction")
        }
        if path.hasSuffix("/fence-run"){try validateNativeReviewJSON(data,maxBytes:32768,versionKeys:["version","opening_line"],label:"Recorded fence Run")}
        if path == "/api/startup-source" { try validateNativeReviewJSON(data, maxBytes: 64 * 1024 * 1024, versionKeys: ["version"], label: "Startup source") }
        if path.hasPrefix("/api/workspace/recovery"){try validateNativeReviewJSON(data,maxBytes:128*1024*1024,versionKeys:["version","recovery_protocol"],label:"Private recovery")}
        if path.hasPrefix("/api/agent-proposals") || path.hasSuffix("/fence-patch"){try validateNativeAgentProposalResponse(data)}
        if path.hasPrefix("/api/tests/") || path.hasPrefix("/api/templates/") || path.hasPrefix("/api/source-history") || path.hasPrefix("/api/behavior/") || path.hasPrefix("/api/changes/") || path.hasPrefix("/api/git/conflict-resolution/"){try validateSourceTestJSON(data)}
        return try JSONDecoder().decode(T.self, from: data)
    }
</ui:copy>

Save requests carry the exact baseline from the original read. Agent sends select the Python backend explicitly, continue the last observed turn and never grant implicit editor write authority.

<ui:copy id="simple-ff9425b170-1">
    func find(_ query: String, regex: Bool, matchCase: Bool, wholeWord: Bool) async throws -> WorkspaceSearchResult {
        struct Occurrence: Decodable { var column: Int; var length: Int }
        struct Row: Decodable { var line: Int; var text: String; var at: [Occurrence] }
        struct File: Decodable { var path: String; var source_hash: String?; var generated_by: String?; var matches: [Row] }
        struct Result: Decodable { var files: [File]; var truncated: Bool }
        let result: Result = try await request("GET", "/api/find", query: [URLQueryItem(name: "q", value: query), URLQueryItem(name: "regex", value: String(regex)), URLQueryItem(name: "case", value: String(matchCase)), URLQueryItem(name: "whole_word", value: String(wholeWord))])
        return WorkspaceSearchResult(hits: result.files.flatMap { file in file.matches.flatMap { row in row.at.map { occurrence in WorkspaceSearchHit(path: file.path, line: row.line, text: row.text, column: occurrence.column, sourceHash: file.source_hash, generatedBy: file.generated_by) } } }, truncated: result.truncated)
    }
    func files() async throws -> FileTree { try await request("GET", "/api/files") }
    private struct SourceMetadata: Decodable {
        let path: String
        let hash: String?
        let save_guard: String?
        let save_guard_reason: String?
        let version: Int?
        let root_path: String?
        let workspace_id: String?
        let doc_id: String?
    }
    private enum SourceReply {
        case raw(SourceMetadata, String)
        case legacy(Data)
    }
    private func readSource(_ path: String, query: [URLQueryItem] = []) async throws -> SourceReply {
        let mediaType = "application/vnd.hickory.source+utf8"
        let (data, response) = try await exchange("GET", path, query: query, accept: mediaType)
        guard response.value(forHTTPHeaderField: "Content-Type") == mediaType else { return .legacy(data) }
        guard data.count <= 40 * 1024 * 1024,
              response.value(forHTTPHeaderField: "Content-Length").flatMap(Int.init) == data.count,
              let encoded = response.value(forHTTPHeaderField: "X-Hickory-Source-Metadata"),
              encoded.utf8.count <= 32 * 1024 else {
            throw EngineError(message: "The source response has an invalid size or missing identity. Reopen the file.")
        }
        let base64 = encoded.replacingOccurrences(of: "-", with: "+").replacingOccurrences(of: "_", with: "/")
        let padding = String(repeating: "=", count: (4 - base64.utf8.count % 4) % 4)
        guard let metadata = Data(base64Encoded: base64 + padding), let source = Self.decodeSourceUTF8(data) else {
            throw EngineError(message: "The source response is malformed. Reopen the file.")
        }
        if path == "/api/startup-source" {
            try validateNativeReviewJSON(metadata, maxBytes: 32 * 1024, versionKeys: ["version"], label: "Startup source")
        }
        return .raw(try JSONDecoder().decode(SourceMetadata.self, from: metadata), source)
    }
    private static func decodeSourceUTF8(_ data: Data) -> String? {
        if #available(macOS 15, iOS 18, *) {
            return String(validating: data, as: UTF8.self)
        }
        guard let decoded = String(data: data, encoding: .utf8) else { return nil }
        // Foundation consumes the first BOM. It is part of the source bytes.
        return data.starts(with: [0xef, 0xbb, 0xbf]) ? "\u{feff}" + decoded : decoded
    }
    func startupSource(_ path: String) async throws -> NativeStartupSource {
        let reply: NativeStartupSource
        switch try await readSource("/api/startup-source", query: [URLQueryItem(name: "path", value: path)]) {
        case let .raw(fields, text):
            reply = NativeStartupSource(version: fields.version ?? 0, path: fields.path, content: text,
                                        root_path: fields.root_path ?? "", workspace_id: fields.workspace_id, doc_id: fields.doc_id)
        case let .legacy(data):
            try validateNativeReviewJSON(data, maxBytes: 64 * 1024 * 1024, versionKeys: ["version"], label: "Startup source")
            reply = try JSONDecoder().decode(NativeStartupSource.self, from: data)
        }
        guard reply.version == 1, exactUTF8(path, reply.path), !reply.root_path.isEmpty else {
            throw EngineError(message: "The server returned a different startup source. Open its exact path in Files.")
        }
        return reply
    }
    func projectMembers(_ path: String, workspace: String) async throws -> NativeProjectMembership {
        let reading: NativeProjectMembership = try await request("GET", "/api/project-members", query: [
            URLQueryItem(name: "manifest", value: path),
            URLQueryItem(name: "workspace_id", value: workspace),
        ])
        guard exactUTF8(reading.workspace_id, workspace) else {
            throw EngineError(message: "The workspace changed. Reopen Projects.")
        }
        return reading
    }

    func planProjectMemberEdit(_ path: String, workspace: String, reading: NativeProjectMembership,
                               member: String, removing: Bool) async throws -> NativePackageEdit {
        guard exactUTF8(reading.workspace_id, workspace), let hash = reading.editHash else {
            throw EngineError(message: "Membership edits are unavailable for this saved manifest.")
        }
        let edit: NativePackageEdit = try await request("POST", "/api/project-members/plan", body: [
            "manifest": path, "workspace_id": workspace, "manifest_hash": hash,
            "member": member, "operation": removing ? "remove" : "add"
        ])
        try edit.validate(workspace: workspace, hash: hash)
        return edit
    }

    func buildProjectMembers(_ path: String, workspace: String, reading: NativeProjectMembership,
                             configuration: NativeProjectMembership.Configuration?, operation: NativeProjectOperation = .build,
                             repeatTest: String? = nil) async throws -> String {
        let body = try reading.buildRequest(manifest: path, workspace: workspace, selection: configuration, operation: operation, repeatTest: repeatTest)
        let terminal: TerminalOpened = try await request("POST", "/api/project-members/build", body: body)
        guard terminal.id.utf8.count == 37,
              terminal.id.range(of: "^term-[0-9a-f]{32}$", options: .regularExpression) != nil else {
            throw EngineError(message: "The build response had no valid terminal.")
        }
        return terminal.id
    }

    func projectBuildReport(_ path: String, workspace: String, terminal: String) async throws -> NativeBuildReport {
        try await request("GET", "/api/project-members/build-diagnostics", query: [
            URLQueryItem(name: "manifest", value: path),
            URLQueryItem(name: "workspace_id", value: workspace),
            URLQueryItem(name: "terminal", value: terminal),
        ])
    }

    func projectPackages(_ path: String, workspace: String) async throws -> NativePackageReading {
        let reading: NativePackageReading = try await request("GET", "/api/project-packages", query: [
            URLQueryItem(name: "manifest", value: path),
            URLQueryItem(name: "workspace_id", value: workspace)
        ])
        guard exactUTF8(reading.workspace_id, workspace) else {
            throw EngineError(message: "The workspace changed. Reopen Packages.")
        }
        return reading
    }

    func readPackageUpdates(_ path: String, workspace: String, reading: NativePackageReading) async throws -> [NativePackageUpdate] {
        guard exactUTF8(reading.workspace_id, workspace), let hash = reading.updateReportHash else {
            throw EngineError(message: "Package updates are unavailable. Reopen Packages.")
        }
        let body = ["manifest": path, "workspace_id": workspace, "manifest_hash": hash]
        let report: NativePackageUpdateReport = try await request("POST", "/api/project-packages/update-report", body: body)
        guard exactUTF8(report.workspace_id, workspace) else {
            throw EngineError(message: "The workspace changed. Reopen Packages.")
        }
        return report.updates
    }

    func startPackageCommand(_ path: String, workspace: String, reading: NativePackageReading, action: NativePackageCommand) async throws -> String {
        let body = try reading.restoreRequest(manifest: path, workspace: workspace, action: action)
        let terminal: TerminalOpened = try await request("POST", "/api/project-packages/" + action.rawValue, body: body)
        guard terminal.id.utf8.count == 37,
              terminal.id.range(of: "^term-[0-9a-f]{32}$", options: .regularExpression) != nil else {
            throw EngineError(message: "The package command returned no valid terminal.")
        }
        return terminal.id
    }

    func planPackageEdit(_ path: String, workspace: String, reading: NativePackageReading,
                         name: String, version: String?) async throws -> NativePackageEdit {
        let body = try reading.editRequest(manifest: path, workspace: workspace, name: name, version: version)
        let edit: NativePackageEdit = try await request("POST", "/api/project-packages/plan", body: body)
        try edit.validate(workspace: workspace, hash: reading.editHash)
        return edit
    }

    func file(_ file: FileNode) async throws -> FileText {
        let text: FileText
        let route = file.doc_id.map { "/api/docs/" + $0 } ?? "/api/file"
        let query = file.doc_id == nil ? [URLQueryItem(name: "path", value: file.path)] : []
        switch try await readSource(route, query: query) {
        case let .raw(fields, content):
            if file.doc_id == nil && fields.hash == nil {
                throw EngineError(message: "The source response is missing its saved revision. Reopen the file.")
            }
            text = FileText(path: fields.path, content: content, hash: file.doc_id == nil ? fields.hash ?? "" : "",
                            save_guard: fields.save_guard, save_guard_reason: fields.save_guard_reason)
        case let .legacy(data):
            if file.doc_id != nil {
                let document = try JSONDecoder().decode(SavedDocument.self, from: data)
                text = FileText(path: document.path ?? file.path, content: document.source, hash: "",
                                save_guard: document.save_guard, save_guard_reason: document.save_guard_reason)
            } else {
                text = try JSONDecoder().decode(FileText.self, from: data)
            }
        }
        guard exactUTF8(text.path, file.path) else {
            throw EngineError(message: "The server returned a different source. Open its exact path in Files.")
        }
        return text
    }
    @MainActor func save(_ buffer: DocumentBuffer, text: String, base: String, hash: String) async throws -> String {
        if let id = buffer.file.doc_id {
            let _: SavedDocument = try await request("PUT", "/api/docs/" + id, body: ["source": text, "expected": ["source": base, "disk": base]])
            return hash
        }
        let result: FileSaved = try await request("PUT", "/api/file", body: ["path": buffer.file.path, "content": text, "base_hash": hash])
        return result.hash
    }
    func turns() async throws -> AgentHistory { try await request("GET", "/api/docs/workspace/agent/turns") }
    func send(_ prompt: String, parent: String?, provider: String, model: String, effort: String, context:[String:Any]?=nil, fork: Bool? = nil, goalAssigned: Bool = false) async throws -> StartedTurn {
        try await request("POST", "/api/docs/workspace/agent", body: ["prompt": prompt, "parent_id": parent as Any? ?? NSNull(), "backend": "python", "provider": provider, "model": model, "effort": effort.isEmpty ? NSNull() : effort as Any,"context":context as Any? ?? ["live":false,"buffers":[]], "fork": fork != nil, "parent_is_user": fork ?? false, "goal_assigned": goalAssigned])
    }
    func stop() async throws {
        struct Stopped: Decodable { var stopping: String }
        let _: Stopped = try await request("POST", "/api/docs/workspace/agent/stop", body: [:])
    }
    func openTerminal() async throws -> TerminalOpened { try await request("POST", "/api/terminals", body: ["title": "Terminal"]) }
    func terminalInput(_ id: String, data: String) async throws {
        let _: TerminalOK = try await request("POST", "/api/terminals/" + id + "/input", body: ["data": data])
    }
    func terminalResize(_ id: String, rows: Int, cols: Int) async throws {
        let _: TerminalOK = try await request("POST", "/api/terminals/" + id + "/resize", body: ["rows": rows, "cols": cols])
    }
    func terminalScreen(_ id: String) async throws -> String {
        var bytes: [UInt8] = [], offset = 0, revision = ""
        while true {
            let page: TerminalPage = try await request("GET", "/api/terminals/" + id + "/output", query: [
                URLQueryItem(name: "view", value: "screen"), URLQueryItem(name: "offset", value: String(offset)),
                URLQueryItem(name: "limit", value: "16384"), URLQueryItem(name: "revision", value: revision)
            ])
            bytes += page.bytes; revision = page.revision
            guard let next = page.next else { return String(decoding: bytes, as: UTF8.self) }
            offset = next
        }
    }

}
</ui:copy>

## Attach language services after readable text is available

Each document owns a read-only language channel over the existing backend WebSocket framing. Channel 2 carries JSON-RPC; the backend owns initialize and child-server discovery. Serialize outgoing notifications and requests so a completion cannot overtake its full-text synchronization. Source snapshots and selection positions guard every response and insertion. A failed or missing server reports its state without blocking text, saving or pane movement.

Dependency definitions use a second, position-bound read through the same provider. The preview belongs to the original source revision and cursor. It uses display state so it cannot become an editable workspace document.

Semantic-token ranges use UTF-16, including surrogate pairs. Walk the referenced lines in wire order on a worker. Start no source scan
for an empty token list and stop at the last referenced line. Publish only
if the document, provider legend and connection still match the request. Decode against the server's advertised legend and reject ranges outside the actual line rather than painting unrelated text. Completion items requiring snippets or additional edits are excluded from this first native slice; accepting a simple item still goes through the native editor's permission, source and selection checks.

<ui:copy id="simple-apple-language-transport">
import Observation

struct InlineReceiptEvent: Decodable { var kind: String; var data: String? }
struct InlineReceipt: Decodable, Identifiable {
    var kind: String; var span: [Int]; var command: String?; var status: String?; var transcript: [InlineReceiptEvent]?; var recorded_output: String?
    var id: Int { span.first ?? -1 }
}
struct InlineReceiptPage: Decodable { var document: String; var source_hash: String; var blocks: [InlineReceipt] }
func nativeSourceHash(_ source: String) -> String { SHA256.hash(data: Data(source.utf8)).map { String(format: "%02x", $0) }.joined() }
struct NativeSemanticToken: Sendable { var range: NSRange; var kind: String }
struct NativeDiagnostic: Identifiable {
    var id: Int; var message: String; var severity: Int; var range: NSRange?
    var location: SemanticLocation? = nil
}
struct NativeDiagnosticMark: Equatable {
    let range: NSRange
    let severity: Int
}
func nativeMarkupText(_ value: Any?) -> String {
    if let text = value as? String { return text }
    if let rows = value as? [Any] { return rows.map { nativeMarkupText($0) }.filter { !$0.isEmpty }.joined(separator: "\n\n") }
    if let object = value as? [String: Any] { return object["value"] as? String ?? object["label"] as? String ?? "" }
    return ""
}
func decodeNativeDiagnostics(_ params: [String: Any], source: String, expectedVersion: Int) -> [NativeDiagnostic] {
    // Unversioned diagnostics remain readable messages, never positional authority.
    let items = params["diagnostics"] as? [[String:Any]] ?? []
    let hasEvidence = items.contains { ($0["data"] as? [String:Any])?["hickory"] != nil }
    let digest = hasEvidence ? "sha256:" + nativeSourceHash(source) : ""
    return items.enumerated().map { index, item in
        let data = item["data"] as? [String:Any]
        let envelope = data?["hickory"] as? [String:Any]
        let located = data?["hickory"] != nil ? (envelope?["source_hash"] as? String)?.lowercased() == digest : params["version"] as? Int == expectedVersion
        var range: NSRange?; var location: SemanticLocation?
        if located, let raw = item["range"] as? [String: Any], let start = raw["start"] as? [String: Any], let end = raw["end"] as? [String: Any],
           let from = languageOffset(source, start), let to = languageOffset(source, end), from <= to {
            range = NSRange(location: from, length: to - from)
            if let uri = params["uri"] as? String, let line = start["line"] as? Int, let character = start["character"] as? Int {
                location = SemanticLocation(uri: uri, line: line, character: character)
            }
        }
        return NativeDiagnostic(id: index, message: item["message"] as? String ?? "Language diagnostic", severity: item["severity"] as? Int ?? 1, range: range, location: location)
    }
}
struct NativeCompletion: Identifiable {
    var id: Int
    var label: String
    var detail: String
    var range: NSRange
    var insert: String
    var source: String
    var selection: NSRange
    var original:[String:Any]?=nil
    var sourceIdentity:UUID?=nil
    var selectionIdentity:UUID?=nil

    var kind: Int { original?["kind"] as? Int ?? 1 }
    var kindMark: String {
        [2:"ƒ",3:"ƒ",4:"+",5:"◇",6:"𝑥",7:"C",8:"I",9:"▦",10:"▪",13:"E",14:"K",15:"↹",21:"π"][kind] ?? "·"
    }
    var kindRole: String {
        switch kind {
        case 2,3,4: return "method"
        case 5,6,10,21: return "property"
        case 7,8,13,22,25: return "type"
        case 14: return "keyword"
        default: return "text"
        }
    }
    var displayLabel: String {
        let suffix = (original?["labelDetails"] as? [String:Any])?["detail"] as? String ?? ""
        return kindMark + " " + label + ([2,3,4].contains(kind) && !label.hasSuffix(suffix) ? suffix : "")
    }
    var displayDetail: String {
        if [2,3,4].contains(kind) && !displayLabel.contains("(") && !detail.contains("(") {
            return detail + " · Parameters unavailable"
        }
        return detail
    }

    var documentation: String? { Self.documentation(in: original) }

    static func documentation(in item: [String: Any]?) -> String? {
        let raw = item?["documentation"]
        let text = raw as? String ?? (raw as? [String: Any])?["value"] as? String
        guard let trimmed = text?.trimmingCharacters(in: .whitespacesAndNewlines), !trimmed.isEmpty else { return nil }
        return trimmed
    }

    var canResolveDocumentation: Bool {
        (original?["data"] as? [String: Any])?["hickory_can_resolve"] as? Bool == true
    }
}
func languageURI(_ path: String) -> String {
    var parts = URLComponents(); parts.scheme = "hick"; parts.host = ""; parts.path = "/" + path.trimmingCharacters(in: CharacterSet(charactersIn: "/"))
    return parts.url!.absoluteString
}
func languageOffset(_ source: String, _ position: [String: Any]) -> Int? {
    guard let line = position["line"] as? Int, let character = position["character"] as? Int, line >= 0, character >= 0 else { return nil }
    let lines = source.components(separatedBy: "\n")
    guard line < lines.count, character <= lines[line].utf16.count else { return nil }
    return lines.prefix(line).reduce(0) { $0 + $1.utf16.count + 1 } + character
}
func languagePosition(_ source: String, _ offset: Int) -> [String: Int] {
    let text = source as NSString, end = min(text.length, max(0, offset))
    var line = 0, start = 0
    for index in 0..<end where text.character(at: index) == 10 { line += 1; start = index + 1 }
    return ["line": line, "character": end - start]
}
func decodeNativeTokens(_ data: [Int], legend: [String], source: String) -> [NativeSemanticToken] {
    guard !data.isEmpty, data.count % 5 == 0 else { return [] }
    let text = source as NSString
    let units = text.length
    func ending(from start: Int) -> Int {
        let newline = text.range(of: "\n", options: .literal, range: NSRange(location: start, length: units - start))
        return newline.location == NSNotFound ? units : newline.location
    }

    var row = 0, column = 0
    var line = 0, lower = 0, upper = ending(from: 0)
    var result: [NativeSemanticToken] = []
    for index in stride(from: 0, to: data.count, by: 5) {
        let delta = data[index], start = data[index + 1], length = data[index + 2], type = data[index + 3]
        guard !Task.isCancelled, delta >= 0, start >= 0, start <= units, length > 0 else { return [] }
        let (nextRow, rowOverflow) = row.addingReportingOverflow(delta)
        let (nextColumn, columnOverflow) = (delta == 0 ? column : 0).addingReportingOverflow(start)
        guard !rowOverflow, !columnOverflow else { return [] }
        row = nextRow
        column = nextColumn
        while line < row && upper < units {
            line += 1
            lower = upper + 1
            upper = ending(from: lower)
            if line % 256 == 0, Task.isCancelled { return [] }
        }
        if upper == units, delta > line + 1 { return [] }
        let lineLength = upper - lower
        guard line == row, column <= lineLength, length <= lineLength - column,
              type >= 0, type < legend.count else { continue }
        result.append(NativeSemanticToken(range: NSRange(location: lower + column, length: length), kind: legend[type]))
    }
    return result
}
</ui:copy>

Versioned diagnostic ranges are usable only when the server version equals the native source version. The bridge also forwards unversioned diagnostics: show their messages without clickable positions, since receiving one after an edit cannot prove which source it describes. Edits clear observations immediately. Hover, signature and inlay requests run independently and retain source, selection, connection and request-generation guards.

## Own the optional socket and pending requests

The session opens only after the buffer exists. Closing or reconnecting retires its epoch, cancels background tasks and fails pending requests; an old socket cannot publish into the replacement session. The server capability announcement supplies the semantic legend. Outgoing frames stay ordered on channel 2, while other backend channels are ignored.

## Ask semantic questions without owning their presentation

The pure query vocabulary and location decoder are constructed in the shared [intelligence model](../../../intelligence.md). This adapter owns connection and buffer snapshots, not presentation or symbol normalization.

A provider can answer with locations, nested document symbols, flat workspace symbols or call-hierarchy items. Normalize those shapes to named source locations once. Outlines inherit the queried document identity; workspace symbols and calls must carry their own identity. Caller/callee reads prepare provider items before asking for incoming/outgoing calls. Bound ambiguous preparation and nesting, retain explicit limits, and do not infer absent call relationships.

Definition, usages, type and implementation are the same operation: ask a provider about a captured source position and return navigable locations. Keep the vocabulary and Location/LocationLink normalization independent of SwiftUI. Preserve unsupported URI identities for display, but admit only workspace-relative authored paths for opening. A result is information, never permission to modify a file.



Read occurrences independently of semantic colors. Each query captures the
source revision, caret identity and provider before it waits. The native
text surfaces paint the returned ranges without editing the buffer, and a
caret round trip retires the previous request even at the same UTF-16 offset.

<ui:copy id="simple-apple-language-session">
// Rebase display-only spans through the smallest UTF-16 replacement. Discard
// crossed tokens; retain the tentative classification when typing inside one token.
func rebaseNativeTokens(_ tokens: [NativeSemanticToken], from old: String, to new: String) -> [NativeSemanticToken] {
    guard !tokens.isEmpty else { return [] }
    let before = Array(old.utf16), after = Array(new.utf16)
    var prefix = 0, suffix = 0
    while prefix < min(before.count, after.count), before[prefix] == after[prefix] { prefix += 1 }
    while suffix < min(before.count, after.count) - prefix,
          before[before.count - suffix - 1] == after[after.count - suffix - 1] { suffix += 1 }
    let end = before.count - suffix, shift = after.count - before.count
    return tokens.compactMap { token in
        guard token.range.location >= 0, token.range.length > 0, NSMaxRange(token.range) <= before.count else { return nil }
        if NSMaxRange(token.range) <= prefix { return token }
        if token.range.location <= prefix, NSMaxRange(token.range) >= end,
           token.range.length + shift > 0, !after[prefix..<(after.count - suffix)].contains(10) {
            return NativeSemanticToken(range: NSRange(location: token.range.location, length: token.range.length + shift), kind: token.kind)
        }
        if token.range.location >= end {
            return NativeSemanticToken(range: NSRange(location: token.range.location + shift, length: token.range.length), kind: token.kind)
        }
        return nil
    }
}
struct NativeSourcePreparationAck:Decodable {
 let processed:Bool;let current:Bool;let parsed:Bool;let open_files:UInt64;let source_hash:String?;let source_revision:String?;let source_files_modified:Bool
}
func validateNativeSourcePreparation(_ raw:Any,source:String,requireParsed:Bool=false)throws {
 guard JSONSerialization.isValidJSONObject(raw),let bytes=try? JSONSerialization.data(withJSONObject:raw),let value=try? JSONDecoder().decode(NativeSourcePreparationAck.self,from:bytes),value.processed,value.current,!value.source_files_modified,!requireParsed||value.parsed,value.source_hash=="sha256:"+nativeSourceHash(source),let revision=value.source_revision,revision.range(of:"^[a-f0-9]{64}$",options:.regularExpression) != nil else{throw EngineError(message:"Source preparation is unsupported, superseded or incomplete. Retry language services and prepare again.")}
}
struct NativeDependencyReading: Equatable {
    let title: String
    let lines: [String]
    let definitionLine: Int?
}

@MainActor @Observable final class NativeLanguage {
    private var symbolQueryRevision=ExactSourceText("")
    var symbolQuery:String {get {symbolQueryRevision.text} set {symbolQueryRevision=ExactSourceText(newValue)}}
    var locations: [SemanticLocation] = []
    private var dependencyReading: NativeDependencyReading?
    var currentDependencyReading: NativeDependencyReading? {
        guard let buffer, exactUTF8(buffer.text, locationSource), buffer.selection == locationSelection else { return nil }
        return dependencyReading
    }
    var locationStatus = ""
    var locationSymbolQuery: String?
    private var locationSourceRevision=ExactSourceText("")
    var locationSource:String {get {locationSourceRevision.text} set {locationSourceRevision=ExactSourceText(newValue)}}
    var locationSelection = NSRange(location: 0, length: 0)
    private var navigationID = UUID()
    private var locationOpening = UUID()
    var status = "Language server connecting…"
    var tokens: [NativeSemanticToken] = []
    private(set) var occurrences: [NativeOccurrence] = []
    private var occurrenceTask: Task<Void, Never>?
    private(set) var minimapProvider: UUID?
    private var minimapReading: (revision: UUID, landmarks: [SemanticLocation])?
    var minimapLandmarks: [SemanticLocation] {
        guard minimapProvider != nil, let minimapReading,
              minimapReading.revision == buffer?.sourceEditIdentity else { return [] }
        return minimapReading.landmarks
    }
    private(set) var completionTriggers: Set<String> = []
    private var tokenSourceRevision=ExactSourceText("")
    var tokenSource:String {get {tokenSourceRevision.text} set {tokenSourceRevision=ExactSourceText(newValue)}}
    var suggestions: [NativeCompletion] = []
    var showingSuggestions = false
    var diagnostics: [NativeDiagnostic] = []
    private(set) var diagnosticMarks: [NativeDiagnosticMark] = []
    private var diagnosticPaintRevision: UUID?
    private var diagnosticSourceRevision=ExactSourceText("")
    var diagnosticSource:String {get {diagnosticSourceRevision.text} set {diagnosticSourceRevision=ExactSourceText(newValue)}}
    private(set) var versionedEmptyDiagnostics: ExactSourceText?
    var hover = ""
    var signature = ""
    var inlayHints: [String] = []
    private(set) var inlineHintProvider: UUID?
    private var inlineHintReading: (request: NativeInlineHintRequest, labels: [Int: String])?
    var visibleInlineHints: [Int: String] {
        guard let buffer, let inlineHintReading,
              inlineHintReading.request == inlineHintRequest(in: buffer) else { return [:] }
        return inlineHintReading.labels
    }
    private var inspectionSourceRevision=ExactSourceText("")
    var inspectionSource:String {get {inspectionSourceRevision.text} set {inspectionSourceRevision=ExactSourceText(newValue)}}
    var inspectionSelection = NSRange(location: 0, length: 0)
    private var diagnosticID = UUID()
    private var inspectionID = UUID()
    private var completionID = UUID()
    private weak var buffer: DocumentBuffer?
    let connection: NativeLanguageConnection
    private let ownsConnection: Bool
    private var subscription: UUID?
    private let uri: String
    // Local completion planning uses the editor path. Composer requests only
    // use the private address held by this connection.
    private let sourceURI: String
    private let ownerCurrent: @MainActor () -> Bool
    private var refreshTask: Task<Void, Never>?
    private var version = 1
    private var sent = ""
    private var legend: [String] = []
    private var epoch = UUID()
    init(engine: Engine, buffer: DocumentBuffer, connection: NativeLanguageConnection? = nil,
         ownerCurrent: @escaping @MainActor () -> Bool = { true }) {
        self.ownerCurrent = ownerCurrent
        let workspaceConnection = buffer.isAgentDraft ? nil : connection
        self.connection = workspaceConnection ?? NativeLanguageConnection(engine: engine)
        ownsConnection = workspaceConnection == nil
        self.buffer = buffer
        let sourceURI = languageURI(buffer.file.path)
        self.sourceURI = sourceURI
        uri = buffer.isAgentDraft
            ? "hick-draft:///\(UUID().uuidString.replacingOccurrences(of: "-", with: "").lowercased()).md"
            : sourceURI
    }
    func start() {
        close(); epoch = UUID(); sent = buffer?.text ?? ""; version = 1; status = "Language server connecting…"
        subscription = connection.attach(uri:uri,source:sent,version:version,
            receive:{ [weak self] in self?.receive($0) },failed:{ [weak self] in self?.failed($0) })
        changed()
    }
    func close() {
        cancelCompletion();completionNotice=""
        dependencyReading = nil
        navigationID = UUID(); locations = []; locationStatus = ""
        diagnostics = []; diagnosticSource = ""; versionedEmptyDiagnostics = nil; hover = ""; signature = ""; inlayHints = []; inspectionID = UUID()
        epoch = UUID(); refreshTask?.cancel()
        minimapProvider = nil; minimapReading = nil
        inlineHintProvider = nil; inlineHintReading = nil
        clearOccurrences()
        clearDiagnosticMarks()
        completionTriggers = []
        if let token=subscription { subscription=nil;connection.detach(token) }
        if ownsConnection { connection.close() }
    }
    private func failed(_ error: Error) {
        epoch=UUID();inspectionID=UUID();completionID=UUID();navigationID=UUID();diagnosticID=UUID()
        minimapProvider = nil; minimapReading = nil
        inlineHintProvider = nil; inlineHintReading = nil
        clearOccurrences()
        clearDiagnosticMarks()
        completionTriggers = []
        versionedEmptyDiagnostics = nil
        status = "Language services unavailable: \(error.localizedDescription). Reconnect or retry."
        dependencyReading = nil
        if !locations.isEmpty {locationStatus="Provider connection changed. Run the query again."}
    }
    private func receive(_ object: [String: Any]) {
        if object["method"] as? String == "textDocument/publishDiagnostics", let params = object["params"] as? [String: Any],
           params["uri"] as? String == uri, let buffer {
            let items = params["diagnostics"] as? [[String:Any]] ?? []
            let evidence = items.contains { ($0["data"] as? [String:Any])?["hickory"] != nil }
            if !evidence {
                guard exactUTF8(buffer.text,sent) else { return }
                if let incoming = params["version"] as? Int, incoming != version { return }
            }
            let source = buffer.text, expectedVersion = version, identity = epoch, request = UUID()
            let revision = buffer.sourceEditIdentity
            diagnosticID = request; diagnosticSource = ""; versionedEmptyDiagnostics = nil
            let versioned = params["version"] as? Int == expectedVersion && exactUTF8(sent, source)
            let versionedEmpty = (params["diagnostics"] as? [Any])?.isEmpty == true && versioned
            let publication = versioned ? params : params.filter { $0.key != "version" }
            diagnostics = items.enumerated().map { index,item in NativeDiagnostic(id:index,message:item["message"] as? String ?? "Language diagnostic",severity:item["severity"] as? Int ?? 1,range:nil) }
            Task { [weak self, weak buffer] in
                let decoded = await Task.detached { decodeNativeDiagnostics(publication,source:source,expectedVersion:expectedVersion) }.value
                guard let self, let buffer, self.epoch == identity, self.diagnosticID == request,
                      buffer.sourceEditIdentity == revision, exactUTF8(buffer.text, source),
                      evidence || exactUTF8(self.sent, source) else { return }
                self.diagnostics = decoded; self.diagnosticSource = source
                if versionedEmpty { self.versionedEmptyDiagnostics = ExactSourceText(source) }
                if (versioned && !evidence) || decoded.contains(where: { $0.range != nil }) {
                    let marks = decoded.lazy.compactMap { item in
                        item.range.flatMap { $0.length > 0 ? NativeDiagnosticMark(range: $0, severity: item.severity) : nil }
                    }
                    self.diagnosticPaintRevision = revision
                    let positioned = Array(marks.prefix(200)).sorted { $0.severity > $1.severity }
                    if positioned != self.diagnosticMarks {
                        self.diagnosticMarks = positioned
                        buffer.renderDiagnosticMarks?(positioned)
                    }
                }
            }
            return
        }
        if object["method"] as? String == "hick/serverCapabilities",
                  let params = object["params"] as? [String: Any], let caps = params["capabilities"] as? [String: Any] {
            completionTriggers = Set(((caps["completionProvider"] as? [String: Any])?["triggerCharacters"] as? [String] ?? []).filter { $0.unicodeScalars.count == 1 })
            legend = ((caps["semanticTokensProvider"] as? [String: Any])?["legend"] as? [String: Any])?["tokenTypes"] as? [String] ?? []
            if caps["documentSymbolProvider"] as? Bool == true || caps["documentSymbolProvider"] is [String: Any] {
                minimapProvider = epoch
            }
            if caps["inlayHintProvider"] as? Bool == true || caps["inlayHintProvider"] is [String: Any] {
                inlineHintProvider = epoch
            }
            status = "LSP connected; checking semantic colors…"; changed()
        }
    }
    private func request(_ method: String, _ params: [String:Any]) async throws -> Any {
        guard ownerCurrent() else { throw CancellationError() }
        guard let owner = subscription else {
            throw EngineError(message: "Language source is closed. Retry language services.")
        }
        let result = try await connection.request(method, params: params, owner: owner)
        guard ownerCurrent(), subscription == owner else { throw CancellationError() }
        return result
    }
</ui:copy>

## Apply results only to the source and selection that requested them

An empty semantic-token or completion response establishes only that the bridge answered; it does not establish whether a child server is installed. Keep these statuses descriptive and point to Language tools for the workspace setup command.

Typing rebases cached colors onto unchanged UTF-16 regions and schedules a quiet-period refresh. A single-line edit contained within one token keeps that tentative classification with a resized range; edits crossing token boundaries discard affected spans. Unchanged prefix and suffix colors stay visible. A null/error response retains that cache; an explicit empty token array can replace it after the bounded startup retries. Language-tool text and suggestions remain visible as cached results, while exact source/selection guards still control navigation and completion acceptance. Inspection replies replace each capability independently; the panel labels their contents as last received information rather than claiming that cached text describes the current cursor. Providers can start late, so semantic reads retry a bounded number of times without delaying text opening. Completion requests are debounced after synchronization, filter unsupported edit shapes and retain their exact source/selection snapshot. The native edit callback makes the final permission and revision check. No language result saves a file.

Rename and formatting first prepare the exact captured source through `hick/captureDocument`. Their custom queries carry its hash and opaque preparation revision, then return the complete action envelope to workspace review. The language adapter does not turn a provider response into edit authority: the review model validates all source proofs. Local monotonic edit identity, source address, selection, provider epoch and writable state remain fixed across both waits, so an edit followed by Undo cannot renew an earlier query. Other read/action queries retain their existing result shapes.

A selected cross-file location carries its query, provider and originating
editor snapshot into the workspace read. A newer result choice, source edit,
caret or provider change can retire it while the destination is being read.

The minimap observes document symbols after ordinary source synchronization.
It uses the display revision for admission and leaves explicit source
preparation for commands that require it.

Inlay labels depend on the mounted viewport as well as the source revision.
The editor requests the visible line span and validates provider positions
before grouping labels by row. A later source, viewport, or provider retires
the reading independently of the caret, completion, and semantic colors.

Diagnostic underlines carry the edit revision of the admitted publication.
An unbound text report can update Language Tools without displacing the
proven ranges. A source or provider change retires the underlines separately.

A source edit schedules a background refresh of an open completion list. If the author explicitly requests completion before that refresh starts, leave the newer request in charge of the list. The live Python witness changes the draft and immediately awaits completion through this path.

<ui:copy id="simple-apple-language-snapshots">
    private func sync() {
        guard let text = buffer?.text, !exactUTF8(text,sent) else { return }
        sent = text; version += 1
        if let owner=subscription {connection.change(owner:owner,source:text,version:version)}
    }
    private func clearOccurrences() {
        occurrenceTask?.cancel()
        guard !occurrences.isEmpty else { return }
        occurrences = []
        buffer?.renderOccurrences?([])
    }

    private func clearDiagnosticMarks() {
        diagnosticPaintRevision = nil
        guard !diagnosticMarks.isEmpty else { return }
        diagnosticMarks = []
        buffer?.renderDiagnosticMarks?([])
    }

    func caretChanged() {
        clearOccurrences()
        guard let buffer, buffer.selection.length == 0, buffer.multiRanges.count < 2,
              subscription != nil, !buffer.resourceDeleted else { return }
        let revision = buffer.sourceEditIdentity, selection = buffer.selectionIdentity
        let provider = epoch, caret = buffer.selection.location
        occurrenceTask = Task { [weak self, weak buffer] in
            try? await Task.sleep(for: .milliseconds(150))
            guard let self, let buffer else { return }
            @MainActor func current() -> Bool {
                !Task.isCancelled && self.epoch == provider && buffer.language === self
                    && buffer.sourceEditIdentity == revision && buffer.selectionIdentity == selection
                    && !buffer.resourceDeleted && buffer.sourceEditorState?()?.composing != true
            }
            guard current() else { return }
            let source = await completionSource(buffer.sourceRevision)
            guard current() else { return }
            sync()
            let params: [String: Any] = ["textDocument": ["uri": uri], "position": languagePosition(source, caret)]
            let result = (try? await request("textDocument/documentHighlight", params)) as? [[String: Any]] ?? []
            guard current() else { return }
            occurrences = nativeOccurrences(result, source: source)
            buffer.renderOccurrences?(occurrences)
        }
    }

    func moveOccurrence(forward: Bool) -> Bool {
        guard let buffer else { return false }
        let caret = buffer.selection.location
        let possible = occurrences.filter { !NSLocationInRange(caret, $0.range) }
        let target = forward ? possible.first(where: { $0.range.location > caret }) ?? possible.first :
            possible.last(where: { $0.range.location < caret }) ?? possible.last
        guard let target else { return false }
        return buffer.selectSourceRange?(NSRange(location: target.range.location, length: 0), buffer.text) == true
    }

    func changed() {
        if diagnosticPaintRevision != buffer?.sourceEditIdentity { clearDiagnosticMarks() }
        caretChanged()
        refreshTask?.cancel(); inspectionID = UUID(); completionID = UUID(); navigationID = UUID()
        dependencyReading = nil
        if locationStatus == "Searching…" { locationStatus = "Source or provider changed. Run the query again." }
        if let buffer {
            if buffer.sourceRevision.isRetained {
                tokens = []
                tokenSource = ""
            } else {
                tokens = rebaseNativeTokens(tokens, from: tokenSource, to: buffer.text)
                tokenSource = buffer.text
                buffer.renderLanguage?(tokens, buffer.text)
            }
        }
        let current = epoch
        #if os(iOS)
        let completionAtChange = completionID
        #endif
        refreshTask = Task { [weak self] in
            try? await Task.sleep(for: .milliseconds(300))
            guard let self, !Task.isCancelled, self.epoch == current else { return }
            if let buffer = self.buffer, buffer.sourceRevision.isRetained {
                let revision = buffer.sourceEditIdentity
                let captured = buffer.sourceRevision
                let reader = Task.detached(priority: .utility) { captured.text }
                _ = await reader.value
                guard !Task.isCancelled, self.epoch == current, self.buffer === buffer,
                      buffer.sourceEditIdentity == revision else { return }
            }
            self.sync()
            if self.showingSuggestions {
                Task { [weak self] in await self?.inspect() }
                #if os(iOS)
                Task { [weak self] in
                    guard let self, self.showingSuggestions, self.completionID == completionAtChange else { return }
                    await self.complete()
                }
                #endif
            }
            guard let source = self.buffer?.text else { return }
            for attempt in 0..<5 {
                guard !Task.isCancelled, exactUTF8(self.buffer?.text,source), self.epoch == current else { return }
                do {
                    let result = try await self.request("textDocument/semanticTokens/full", ["textDocument": ["uri": self.uri]]) as? [String: Any]
                    guard !Task.isCancelled, exactUTF8(self.buffer?.text,source), self.epoch == current else { return }
                    let data = result?["data"] as? [Int]
                    let legend = self.legend
                    let fresh: [NativeSemanticToken]
                    if let data, !data.isEmpty {
                        let job = Task.detached(priority: .utility) {
                            decodeNativeTokens(data, legend: legend, source: source)
                        }
                        fresh = await withTaskCancellationHandler(operation: { await job.value }, onCancel: { job.cancel() })
                        guard !Task.isCancelled, self.epoch == current, self.legend == legend,
                              exactUTF8(self.buffer?.text, source) else { return }
                    } else {
                        fresh = []
                    }
                    if !fresh.isEmpty || (attempt == 4 && data?.isEmpty == true) {
                        self.tokens = fresh; self.tokenSource = source
                        self.buffer?.renderLanguage?(self.tokens, source)
                    }
                    self.status = self.tokens.isEmpty ? "LSP connected; no semantic colors for this file. Open Language tools for setup or retry." : "LSP · \(self.tokens.count) semantic spans"
                    if !fresh.isEmpty || attempt == 4 { return }
                } catch { if !Task.isCancelled, self.epoch == current { self.status = "Language colors unavailable: \(error.localizedDescription)" }; return }
                try? await Task.sleep(for: .milliseconds(700))
            }
        }
    }
    func refreshMinimapLandmarks(revision: UUID, provider: UUID) async {
        guard let buffer, !buffer.isAgentDraft, buffer.language === self,
              buffer.sourceEditIdentity == revision, minimapProvider == provider else { return }
        let source = await completionSource(buffer.sourceRevision)
        guard !Task.isCancelled, buffer.sourceEditIdentity == revision, minimapProvider == provider else { return }
        sync()
        guard let result = try? await request("textDocument/documentSymbol", ["textDocument": ["uri": uri]]),
              !Task.isCancelled,
              buffer.language === self, buffer.sourceEditIdentity == revision,
              minimapProvider == provider else { return }
        let widths = source.components(separatedBy: "\n").map { $0.utf16.count }
        let landmarkKinds: Set<Int> = [2, 3, 4, 5, 6, 9, 10, 11, 12, 23]
        let landmarks = semanticLocations(result, defaultURI: uri).lazy.filter { symbol in
            symbol.uri == self.uri && symbol.name?.isEmpty == false && symbol.kind.map(landmarkKinds.contains) == true &&
            widths.indices.contains(symbol.line) && symbol.character <= widths[symbol.line]
        }
        minimapReading = (revision, Array(landmarks.prefix(200)))
    }

    func inlineHintRequest(in buffer: DocumentBuffer) -> NativeInlineHintRequest? {
        guard !buffer.isAgentDraft, let provider = inlineHintProvider,
              let first = buffer.visibleDebugLines.first?.line,
              let last = buffer.visibleDebugLines.last?.line, first <= last else { return nil }
        return NativeInlineHintRequest(revision: buffer.sourceEditIdentity, provider: provider, rows: first...last)
    }

    func readInlineHints(_ key: NativeInlineHintRequest) async {
        guard let buffer, buffer.language === self, inlineHintRequest(in: buffer) == key else { return }
        let source = await completionSource(buffer.sourceRevision)
        let lines = await Task.detached(priority: .utility) {
            source.components(separatedBy: "\n").map { $0.hasSuffix("\r") ? String($0.dropLast()) : $0 }
        }.value
        guard !Task.isCancelled, inlineHintRequest(in: buffer) == key,
              lines.indices.contains(key.rows.upperBound) else { return }
        let end = lines[key.rows.upperBound].utf16.count
        sync()
        let params: [String: Any] = ["textDocument": ["uri": uri], "range": [
            "start": ["line": key.rows.lowerBound, "character": 0],
            "end": ["line": key.rows.upperBound, "character": end],
        ]]
        guard let result = try? await request("textDocument/inlayHint", params), !Task.isCancelled,
              buffer.language === self, inlineHintRequest(in: buffer) == key else { return }
        let labels = nativeInlineHintLabels(result, lines: lines, rows: key.rows)
        inlineHintReading = (key, labels)
    }

    // Background reads depend on source and connection, never the current caret or popup.
    func readOutline(source: String) async throws -> [SemanticLocation] {
        guard let buffer, !buffer.isAgentDraft, exactUTF8(languageURI(buffer.file.path),sourceURI), exactUTF8(buffer.text,source) else { throw EngineError(message:"Source changed before analysis. Run again.") }
        sync(); let current = epoch
        let ack=try await request("hick/captureDocument",["textDocument":["uri":uri,"languageId":"hick","version":version,"text":source]])
        guard epoch==current,exactUTF8(languageURI(buffer.file.path),sourceURI),exactUTF8(buffer.text,source) else{throw EngineError(message:"Source or provider changed during preparation. Run again.")}
        try validateNativeSourcePreparation(ack,source:source,requireParsed:buffer.file.doc_id != nil)
        let result = try await request("textDocument/documentSymbol", ["textDocument":["uri":uri]])
        guard epoch == current, exactUTF8(languageURI(buffer.file.path),sourceURI), exactUTF8(buffer.text,source) else { throw EngineError(message:"Source or provider changed during analysis. Run again.") }
        return semanticLocations(result,defaultURI:uri).filter {$0.uri == uri}
    }
    func navigate(_ query: SemanticQuery) async {
        showingSuggestions = true
        guard let buffer else { return }
        sync(); let source = buffer.text, selection = buffer.selection, current = epoch, id = UUID()
        let revision = buffer.sourceEditIdentity
        func currentReadingRequest() -> Bool {
            navigationID == id && epoch == current && buffer.sourceEditIdentity == revision &&
                exactUTF8(buffer.text, source) && buffer.selection == selection
        }
        dependencyReading = nil
        navigationID = id; locations = []; locationStatus = "Searching…"
        locationSymbolQuery = query == .symbols ? symbolQuery : nil
        locationSource = source; locationSelection = selection
        var params: [String: Any] = ["textDocument": ["uri": uri], "position": languagePosition(source, selection.location)]
        if query == .references { params["context"] = ["includeDeclaration": true] }
        do {
            if query == .symbols { params = ["query": locationSymbolQuery ?? ""] }
            if query == .outline { params = ["textDocument": ["uri": uri]] }
            var result = try await request(query.method, params)
            if let followup=query.hierarchyFollowup {
                let items = result as? [[String: Any]] ?? []
                guard items.count <= 32 else { throw EngineError(message: "Too many call targets. Choose a more specific symbol.") }
                var answers: [Any] = []
                for item in items {
                    guard navigationID == id, epoch == current, exactUTF8(buffer.text,source), buffer.selection == selection else {
                        if navigationID==id,epoch==current{locationStatus="Source or cursor changed. Run the query again."};return
                    }
                    answers.append(try await request(followup, ["item": item]))
                }
                result = answers
            }
            guard navigationID == id, epoch == current, exactUTF8(buffer.text,source), buffer.selection == selection else {
                if navigationID == id, epoch == current { locationStatus = "Source or cursor changed. Run the query again." }; return
            }
            let targets = semanticLocations(result, defaultURI: query == .outline ? uri : nil)
            if query == .definition, let target = targets.first?.uri, let separator = target.firstIndex(of: ":"),
               !["file", "hick", "hick-output", "hick-project"].contains(String(target[..<separator])),
               currentReadingRequest() {
                params["targetUri"] = target
                let reading = (try? await request("hick/definitionReading", params)) as? [String: Any]
                guard currentReadingRequest() else {
                    if navigationID == id, epoch == current { locationStatus = "Source or cursor changed. Run the query again." }
                    return
                }
                if let title = reading?["title"] as? String, let content = reading?["source"] as? String {
                    let lines = content.components(separatedBy: "\n")
                    let start = (reading?["range"] as? [String: Any])?["start"] as? [String: Any]
                    let line = (start?["line"] as? Int).flatMap { lines.indices.contains($0) ? $0 : nil }
                    dependencyReading = NativeDependencyReading(title: title, lines: lines, definitionLine: line)
                    locations = Array(targets.dropFirst())
                    locationStatus = ""
                    return
                }
            }
            locations = targets
            locationStatus = locations.isEmpty ? "No results. The provider may still be indexing or may not support this query. Retry or choose another symbol." : "\(locations.count) locations\(locations.count >= 10000 ? "; narrow the query for more" : "")"
        } catch {
            if navigationID == id, epoch == current, exactUTF8(buffer.text,source), buffer.selection == selection {
                locationStatus = "\(query.label) unavailable: \(error.localizedDescription). Retry language services."
            }
        }
    }
    func open(_ location: SemanticLocation) {
        guard let buffer, exactUTF8(buffer.text,locationSource), buffer.selection == locationSelection,
              locations.contains(location), location.path != nil, locationSymbolQuery == nil || exactUTF8(locationSymbolQuery,symbolQuery) else {
            locationStatus = "Location is stale or outside authored workspace files. Run the query again."; return
        }
        let opening = UUID()
        locationOpening = opening
        if exactUTF8(location.path,buffer.file.path) {
            guard let offset = languageOffset(buffer.text, ["line": location.line, "character": location.character]),
                  buffer.selectSourceRange?(NSRange(location: offset, length: 0), buffer.text) == true else {
                locationStatus = "Location no longer fits this source. Query again."; return
            }
            let position = languagePosition(locationSource, locationSelection.location)
            buffer.rememberNavigation?(SemanticLocation(uri: uri, line: position["line"]!, character: position["character"]!), location)
            buffer.focusSource?()
        } else {
            // A cross-file result can wait on disk after the menu accepts it.
            let query = navigationID, provider = epoch, revision = buffer.sourceEditIdentity
            buffer.openSemanticLocation?(location) { [weak self, weak buffer] in
                guard let self, let buffer else { return false }
                return self.locationOpening == opening && self.navigationID == query && self.epoch == provider
                    && exactUTF8(languageURI(buffer.file.path), self.sourceURI) && buffer.sourceEditIdentity == revision
                    && exactUTF8(buffer.text, self.locationSource) && buffer.selection == self.locationSelection
                    && self.locations.contains(location)
                    && (self.locationSymbolQuery == nil || exactUTF8(self.locationSymbolQuery, self.symbolQuery))
            }
        }
        showingSuggestions = false
    }
    func inspect() async {
        showingSuggestions = true
        guard let buffer else { return }
        sync(); let source = buffer.text, selection = buffer.selection, current = epoch, id = UUID()
        inspectionID = id; inspectionSource = source; inspectionSelection = selection
        let position = languagePosition(source, selection.location)
        await withTaskGroup(of: Void.self) { group in
            for method in ["textDocument/hover", "textDocument/signatureHelp", "textDocument/inlayHint"] {
                group.addTask { @MainActor [weak self] in
                    guard let self else { return }
                    var params: [String: Any] = ["textDocument": ["uri": self.uri], "position": position]
                    if method == "textDocument/inlayHint" { params["range"] = ["start": ["line": 0, "character": 0], "end": languagePosition(source, source.utf16.count)] }
                    guard let result = try? await self.request(method, params), !(result is NSNull), self.epoch == current, self.inspectionID == id,
                          exactUTF8(self.buffer?.text,source), self.buffer?.selection == selection else { return }
                    if method == "textDocument/hover" { self.hover = nativeMarkupText((result as? [String: Any])?["contents"]) }
                    if method == "textDocument/signatureHelp" {
                        self.signature = ((result as? [String: Any])?["signatures"] as? [[String: Any]] ?? []).compactMap { $0["label"] as? String }.joined(separator: "\n")
                    }
                    if method == "textDocument/inlayHint" {
                        self.inlayHints = (result as? [[String: Any]] ?? []).prefix(200).compactMap { hint in
                            guard let pos = hint["position"] as? [String: Any], languageOffset(source, pos) != nil else { return nil }
                            let label = hint["label"] as? String ?? (hint["label"] as? [[String: Any]] ?? []).compactMap { $0["value"] as? String }.joined()
                            return "Line \((pos["line"] as? Int ?? 0) + 1): \(label)"
                        }
                    }
                }
            }
        }
    }
    func reveal(_ diagnostic: NativeDiagnostic) {
        guard let buffer, exactUTF8(buffer.text,diagnosticSource), let range = diagnostic.range else { return }
        _ = buffer.selectSourceRange?(range, diagnosticSource)
    }
    var proposalIdentity: UUID { epoch }
    func propose(_ kind: String, name: String) async throws -> Any {
        guard let buffer, !buffer.isAgentDraft, !buffer.readOnly, !buffer.resourceDeleted, !buffer.saving, exactUTF8(languageURI(buffer.file.path),sourceURI), subscription != nil else { throw EngineError(message: "Choose writable source with a connected language provider.") }
        sync(); let source = buffer.text, selection = buffer.selection, identity = epoch,revision=buffer.sourceEditIdentity,selectionRevision=buffer.selectionIdentity
        func current()->Bool {self.buffer === buffer && epoch==identity && buffer.sourceEditIdentity==revision && buffer.selectionIdentity==selectionRevision && exactUTF8(languageURI(buffer.file.path),sourceURI) && exactUTF8(buffer.text,source) && buffer.selection==selection && !buffer.readOnly && !buffer.resourceDeleted && !buffer.saving}
        var params: [String:Any] = ["textDocument":["uri":uri]]
        let method: String
        switch kind {
        case "rename": method = "hick/rename"; params["position"] = languagePosition(source,selection.location); params["newName"] = name
        case "references": method = "textDocument/references"; params["position"] = languagePosition(source,selection.location); params["context"] = ["includeDeclaration":true]
        case "format": method = "hick/formatting"; params["options"] = ["tabSize":4,"insertSpaces":!source.components(separatedBy:"\n").contains(where:{$0.hasPrefix("\t")})]
        case "fixAll": method = "textDocument/codeAction"; params["range"] = ["start":languagePosition(source,0),"end":languagePosition(source,source.utf16.count)]; params["context"] = ["diagnostics":[],"only":["source.fixAll"]]
        case "sourceActions": method = "textDocument/codeAction"; params["range"] = ["start":languagePosition(source,0),"end":languagePosition(source,source.utf16.count)]; params["context"] = ["diagnostics":[],"only":["source"]]
        case "organizeImports": method = "textDocument/codeAction"; params["range"] = ["start":languagePosition(source,0),"end":languagePosition(source,source.utf16.count)]; params["context"] = ["diagnostics":[],"only":["source.organizeImports"]]
        default: method = "textDocument/codeAction"; params["range"] = ["start":languagePosition(source,selection.location),"end":languagePosition(source,NSMaxRange(selection))]; params["context"] = ["diagnostics":[]]
        }
        if kind=="rename" || kind=="format" {
            let ack=try await request("hick/captureDocument",["textDocument":["uri":uri,"languageId":"hick","version":version,"text":source]])
            guard current() else{throw EngineError(message:"Source, selection or provider changed during preparation. Prepare again.")}
            try validateNativeSourcePreparation(ack,source:source,requireParsed:buffer.file.doc_id != nil)
            guard let captured=ack as? [String:Any],let hash=captured["source_hash"] as? String,let prepared=captured["source_revision"] as? String else{throw EngineError(message:"Source preparation proof is unavailable. Prepare again.")}
            params["expected"]=["source_hash":hash,"source_revision":prepared]
        }
        let result = try await request(method,params)
        guard current() else { throw EngineError(message: "Source, selection or provider changed. Prepare again.") }
        return result
    }
</ui:copy>

## Resolve held provider actions on apple

Resolution synchronizes the originating document and retains its exact source, selection and provider identity across the request. Eager legacy edits need no unsupported RPC. The complete resolved value returns to the change model; this language adapter never executes a command or applies source.

<ui:copy id="native-provider-action-resolution-apple">
    func resolveProposal(_ action:[String:Any]) async throws->[String:Any] {
        let data=action["data"] as? [String:Any]
        if data?["hickory_action"] as? String == nil && ((action["edit"] != nil && !(action["edit"] is NSNull)) || action["data"] == nil || action["data"] is NSNull) {return action}
        guard let buffer,!buffer.isAgentDraft,!buffer.readOnly,subscription != nil else{throw EngineError(message:"Choose writable source with a connected language provider.")}
        sync();let source=buffer.text,selection=buffer.selection,identity=epoch
        var params=action;params["textDocument"]=["uri":uri]
        let result=try await request("codeAction/resolve",params)
        guard epoch==identity,exactUTF8(buffer.text,source),buffer.selection==selection else{throw EngineError(message:"Source, selection or provider changed. Prepare actions again.")}
        guard let value=result as? [String:Any],value["title"] is String else{throw EngineError(message:"Provider did not resolve this action. Prepare actions again.")};return value
    }
</ui:copy>

Completion keeps one editor capture across the debounce and provider reply.
Success, failure and empty replies all use that same capture. A null reply
ends the waiting notice and leaves the last readable rows in place. If
another capability has already updated the shared status, keep its notice.

<ui:copy id="native-language-after-action-resolution-apple">
    @discardableResult
    func complete(fetch: (([String:Any]) async throws -> Any)? = nil,
                  atCaret: Bool = false, trigger: String? = nil) async -> [NativeCompletion]? {
        if !atCaret { showingSuggestions = true }
        guard let buffer, !buffer.readOnly else { return nil }
        func message(_ value: String) {
            if atCaret { caretCompletionMessage = value } else { status = value }
        }
        let selection = buffer.selection, connectionEpoch = epoch
        let revision = buffer.sourceEditIdentity, selectionRevision = buffer.selectionIdentity, id = UUID()
        completionID = id
        let snapshot = buffer.sourceRevision
        let source = await completionSource(snapshot)
        func current() -> Bool {
            ownerCurrent() && self.buffer === buffer && buffer.language === self && !buffer.readOnly && !buffer.resourceDeleted
                && exactUTF8(languageURI(buffer.file.path), sourceURI) && exactUTF8(buffer.text, source)
                && buffer.sourceEditIdentity == revision && buffer.selectionIdentity == selectionRevision
                && buffer.selection == selection && epoch == connectionEpoch && completionID == id
        }
        guard current(), !Task.isCancelled else { return nil }
        sync()
        let waiting = "Updating completions; showing last received results…"
        message(waiting)
        do {
            var params: [String:Any] = ["textDocument": ["uri": uri],
                "position": languagePosition(source, selection.location),
                "transform_program_versions": supportedSnippetTransformPrograms]
            if let trigger { params["context"] = ["triggerKind": 2, "triggerCharacter": trigger] }
            let result: Any
            if atCaret && fetch == nil {
                result = try await readCaretCompletion(params, source: source, current: current)
            } else {
                try await Task.sleep(for: .milliseconds(atCaret ? 65 : 350))
                guard current(), !Task.isCancelled else { return nil }
                if let fetch {
                    result = try await fetch(params)
                } else {
                    result = try await request("hick/completion", params)
                }
            }
            guard current(), !Task.isCancelled else { return nil }
            if result is NSNull {
                if atCaret {
                    message("No completions received")
                } else if status == waiting {
                    message(suggestions.isEmpty ? "No completions received. Request completions again."
                        : "Showing last received completions. Request completions again.")
                }
                return nil
            }
            let items = completionItems(result)
            let prefix=completionPrefix(source,at:selection.location)
            let typed=(source as NSString).substring(with:prefix).lowercased()
            var fresh: [NativeCompletion] = []
            for (index, item) in items.enumerated() {
                guard let label=item["label"] as? String,matchesNativeCompletion(typed, item["filterText"] as? String ?? label) else{continue}
                let range=NSRange(location:prefix.location,length:NSMaxRange(selection)-prefix.location)
                let labels = item["labelDetails"] as? [String: Any]
                let detail = [item["detail"], labels?["detail"], labels?["description"]]
                    .compactMap { $0 as? String }.filter { !$0.isEmpty }.joined(separator: " · ")
                fresh.append(NativeCompletion(id:index,label:label,detail:detail.isEmpty ? "Language server" : detail,range:range,insert:item["insertText"] as? String ?? label,source:source,selection:selection,original:item,sourceIdentity:revision,selectionIdentity:selectionRevision))
                if fresh.count >= 100 { break }
            }
            if atCaret {
                message(fresh.isEmpty ? "No completions here" : "")
                return fresh
            }
            suggestions = fresh
            message(suggestions.isEmpty ? "No supported completions at this position. Open Language tools for setup or retry." : "LSP · \(suggestions.count) completions")
            return fresh
        } catch is CancellationError {
            return nil
        } catch {
            if current(), !Task.isCancelled { message("Completion unavailable: \(error.localizedDescription)") }
            return nil
        }
    }
    private(set) var caretCompletionMessage = ""

    // An early query can race the bridge's asynchronous preparation. Reject
    // offers from the previous draft and retry once on the current one.
    private func readCaretCompletion(_ params: [String: Any], source: String,
                                     current: () -> Bool) async throws -> Any {
        var lastError: Error?
        var sourceHash: String?
        for delay in [65, 230] {
            try await Task.sleep(for: .milliseconds(delay))
            guard current() else { throw CancellationError() }
            do {
                let result = try await request("hick/completion", params)
                guard current(), !Task.isCancelled else { throw CancellationError() }
                if result is NSNull { lastError = nil; continue }
                if let first = completionItems(result).first {
                    if sourceHash == nil {
                        sourceHash = await Task.detached(priority: .userInitiated) { "sha256:" + nativeSourceHash(source) }.value
                    }
                    guard current(), !Task.isCancelled else { throw CancellationError() }
                    guard let sourceHash, completionRevision(first, hash: sourceHash) != nil else {
                        lastError = nil
                        continue
                    }
                }
                return result
            } catch is CancellationError {
                throw CancellationError()
            } catch {
                lastError = error
            }
        }
        if let lastError { throw lastError }
        return NSNull()
    }

    private func completionSource(_ snapshot: ExactSourceText) async -> String {
        guard snapshot.isRetained else { return snapshot.text }
        return await Task.detached(priority: .userInitiated) { snapshot.text }.value
    }

    func symbolDocumentation(at offset: Int) async -> String? {
        guard let buffer, !buffer.resourceDeleted else { return nil }
        let provider = epoch, revision = buffer.sourceEditIdentity, selection = buffer.selectionIdentity
        let source = await completionSource(buffer.sourceRevision)
        func current() -> Bool {
            !Task.isCancelled && epoch == provider && buffer.language === self && !buffer.resourceDeleted &&
                buffer.sourceEditIdentity == revision && buffer.selectionIdentity == selection
        }
        guard offset >= 0, offset <= source.utf16.count, current() else { return nil }
        sync()
        let params: [String: Any] = ["textDocument": ["uri": uri], "position": languagePosition(source, offset)]
        guard let hover = try? await request("textDocument/hover", params) as? [String: Any], current() else { return nil }
        let text = nativeMarkupText(hover["contents"]).trimmingCharacters(in: .whitespacesAndNewlines)
        return text.isEmpty ? nil : String(text.prefix(6000))
    }

    func caretSignature() async -> NativeParameterHint? {
        guard let buffer else { return nil }
        let epoch = self.epoch, position = buffer.selection.location
        let revision = buffer.sourceEditIdentity, selection = buffer.selectionIdentity
        let source = await completionSource(buffer.sourceRevision)
        func current() -> Bool {
            !Task.isCancelled && self.epoch == epoch && buffer.language === self
                && buffer.sourceEditIdentity == revision && buffer.selectionIdentity == selection
        }
        guard current() else { return nil }
        sync()
        let params: [String: Any] = ["textDocument": ["uri": uri], "position": languagePosition(source, position)]
        do {
            for delay in [65, 230] {
                try await Task.sleep(for: .milliseconds(delay))
                guard current() else { return nil }
                let raw = try await request("textDocument/signatureHelp", params) as? [String: Any]
                guard current() else { return nil }
                if let raw, let hint = NativeParameterHint(raw) { return hint }
            }
        } catch {}
        return nil
    }
</ui:copy>

## Accept complete apple source proposals

Retain each offered provider item and its source/selection. Resolve before planning, keep a latest acceptance identity and reject changed source, selection, provider, saving or permissions. Dismissal retires pending acceptance. Commit the complete source/import edit and resulting selection through the existing editor batch boundary; no command or save is executed. Source-local legacy suggestions retain their guarded eager path.

The popup still reads the primary caret first. If the user has two to sixteen
carets, accepting the visible item reads the other positions without moving
the native selection. Each position must return one matching offer. Resolve its
held token with the original selection and one shared variable snapshot. An
offer may first declare snippet format during resolution. Apply only a complete
group of plain edits or a complete group of validated snippets. A provider
command, stale proof or mixed group leaves the original draft intact.

<ui:copy id="native-completion-acceptance-apple">
    var completionNotice=""
    private var acceptingCompletion=UUID()
    private var completionPending=false
    func cancelCompletion() {
        acceptingCompletion=UUID()
        if completionPending{completionNotice="Completion cancelled."}
        completionPending=false
    }
    var snippetClipboardReader:(()->String?)?=nil
    private func completionItems(_ value:Any)->[[String:Any]] {
        value as? [[String:Any]] ?? (value as? [String:Any])?["items"] as? [[String:Any]] ?? []
    }
    private func completionPrefix(_ source:String,at caret:Int)->NSRange {
        let text=source as NSString,end=min(caret,text.length)
        var start=end
        while start>0,let scalar=UnicodeScalar(text.character(at:start-1)),
              CharacterSet.alphanumerics.union(CharacterSet(charactersIn:"_")).contains(scalar) {start-=1}
        return NSRange(location:start,length:end-start)
    }
    private func requestResolvedCompletion(_ item:[String:Any]) async throws -> [String:Any] {
        var params=item
        params["textDocument"]=["uri":uri]
        let result=try await request("completionItem/resolve",params)
        guard let value=result as? [String:Any],value["label"] is String else {
            throw EngineError(message:"Provider did not resolve this completion. Request again.")
        }
        return value
    }
    // Use the held item for a read-only preview. Acceptance still builds and
    // checks its own edit plan with the current editor context.
    func resolveCompletionDocumentation(_ offer: NativeCompletion) async -> String? {
        guard offer.canResolveDocumentation, let item = offer.original, let buffer,
              offer.sourceIdentity == buffer.sourceEditIdentity,
              offer.selectionIdentity == buffer.selectionIdentity, buffer.language === self,
              let resolved = try? await requestResolvedCompletion(item), !Task.isCancelled,
              exactUTF8(resolved["label"] as? String, offer.label) else { return nil }
        return NativeCompletion.documentation(in: resolved)
    }
    func resolveCompletion(_ item:[String:Any]) async throws->[String:Any] {
        if item["data"]==nil || item["data"] is NSNull{return item}
        guard let buffer,!buffer.readOnly,!buffer.saving,!buffer.resourceDeleted,subscription != nil else{throw EngineError(message:"Choose writable source with a connected language provider.")}
        sync();let source=buffer.text,selection=buffer.selection,identity=epoch,revision=buffer.sourceEditIdentity,selectionRevision=buffer.selectionIdentity,acceptance=acceptingCompletion
        func current()->Bool{self.buffer === buffer && epoch==identity && acceptingCompletion==acceptance && buffer.sourceEditIdentity==revision && buffer.selectionIdentity==selectionRevision && !buffer.readOnly && !buffer.saving && !buffer.resourceDeleted && exactUTF8(languageURI(buffer.file.path),sourceURI) && exactUTF8(buffer.text,source) && buffer.selection==selection}
        return try await resolveSnippetCompletion(item,source:source,from:selection.location,to:NSMaxRange(selection),current:current,request:{try await self.requestResolvedCompletion($0)},clipboard:snippetClipboardReader)
    }
    private func completionRevision(_ item:[String:Any],hash:String)->String? {
        guard let data=item["data"] as? [String:Any],let token=data["hickory_completion"] as? String,!token.isEmpty,
              let proof=data["hickory_context"] as? [String:Any],exactUTF8(proof["source_hash"] as? String,hash),
              let revision=proof["source_revision"] as? String,revision.utf8.count==64,
              revision.utf8.allSatisfy({(48...57).contains($0)||(97...102).contains($0)}) else{return nil}
        return revision
    }
    private func groupedCompletionFormat(_ item:[String:Any],allowsDemand:Bool=false)->Int? {
        guard item["command"]==nil || item["command"] is NSNull,
              allowsDemand || (item["data"] as? [String:Any])?["hickory_context_request"]==nil else{return nil}
        guard let raw=item["insertTextFormat"] else{return 1}
        guard let format=sourceChangeInteger(raw),(1...2).contains(format) else{return nil}
        return format
    }
    private func matchingCompletionOffer(_ choice:[String:Any],_ other:[String:Any])->Bool {
        let choiceLabel=choice["labelDetails"] as? [String:Any],otherLabel=other["labelDetails"] as? [String:Any]
        return ["label","detail","filterText"].allSatisfy {exactUTF8(choice[$0] as? String,other[$0] as? String)}
            && ["detail","description"].allSatisfy {exactUTF8(choiceLabel?[$0] as? String,otherLabel?[$0] as? String)}
            && sourceChangeInteger(choice["kind"])==sourceChangeInteger(other["kind"])
    }
    private func planCaretCompletion(_ original:[String:Any],source:String,carets:[NSRange],current:()->Bool,fetch:(([String:Any]) async throws->Any)?,resolution:(([String:Any]) async throws->[String:Any])?) async throws -> (draft:CompletionDraft,notice:String) {
        func requireCurrent()throws {
            guard current() else {throw EngineError(message:"Source, carets or provider changed. Request completions again.")}
        }
        let hash="sha256:"+nativeSourceHash(source)
        guard groupedCompletionFormat(original) != nil,let initial=completionRevision(original,hash:hash) else {
            throw EngineError(message:"Choose a current provider completion for these carets.")
        }
        let snapshot=SourceSnapshot(text:source,writable:true)
        let prefixes=carets.map {completionPrefix(source,at:$0.location)}
        let prefixTexts=prefixes.map {(source as NSString).substring(with:$0)}
        let authoredOrder=carets.sorted {$0.location<$1.location}
        let context=GroupedSnippetContext()
        var budget=SnippetTransformBudget()
        var notices:[String]=[]
        var groupFormat:Int?
        var drafts:[CompletionDraft]=[]
        var demands:[(index:Int,item:[String:Any])]=[]
        func resolve(_ item:[String:Any],at index:Int,using variables:SnippetVariableSnapshot) async throws -> SnippetCompletionReply {
            let caret=carets[index]
            guard let authoredIndex=authoredOrder.firstIndex(of:caret) else {
                throw EngineError(message:"The authored caret roster changed. Request completions again.")
            }
            return try await requestSnippetCompletion(item,source:source,from:caret.location,to:NSMaxRange(caret),current:current,
                request:{item in
                    if let resolution{return try await resolution(item)}
                    return try await self.requestResolvedCompletion(item)
                },snapshot:variables,group:(context,authoredIndex,carets.count))
        }
        func draft(_ item:[String:Any],at index:Int,needsClipboard:Bool=false)throws->CompletionDraft {
            guard let format=groupedCompletionFormat(item,allowsDemand:needsClipboard),groupFormat==nil || groupFormat==format,
                  format==2 || (item["data"] as? [String:Any])?["hickory_snippet"]==nil else {
                throw EngineError(message:"The provider did not resolve a compatible completion at every caret.")
            }
            groupFormat=format
            if item["textEdit"]==nil {
                guard carets.allSatisfy({$0.length==0}),
                      prefixTexts.allSatisfy({exactUTF8($0,prefixTexts.first)}) else {
                    throw EngineError(message:"Implicit completion needs the same typed prefix at every collapsed caret.")
                }
            }
            let notice=try snippetContextNotice(item)
            if !notice.isEmpty,!notices.contains(notice){notices.append(notice)}
            let expansion=needsClipboard ? CompletionExpansion(text:"") : try completionExpansion(item,budget:&budget)
            return try planCompletion(sourceURI,item:item,snapshot:snapshot,from:prefixes[index].location,to:NSMaxRange(carets[index]),expansion:expansion)
        }
        for (index,caret) in carets.enumerated() {
            try requireCurrent()
            let offer:[String:Any]
            if index==0 {offer=original}
            else {
                let params:[String:Any]=["textDocument":["uri":uri],"position":languagePosition(source,caret.location),
                                         "transform_program_versions":supportedSnippetTransformPrograms]
                let reply:Any
                if let fetch {reply=try await fetch(params)} else {reply=try await request("hick/completion",params)}
                try requireCurrent()
                let matches=completionItems(reply).filter {matchingCompletionOffer(original,$0)}
                guard matches.count==1 else {throw EngineError(message:"The selected completion must match one offer at every caret.")}
                offer=matches[0]
            }
            guard groupedCompletionFormat(offer) != nil,completionRevision(offer,hash:hash)==initial else {
                throw EngineError(message:"Completion offers did not share the same current authored source.")
            }
            switch try await resolve(offer,at:index,using:context.snapshot) {
            case .ready(let item):drafts.append(try draft(item,at:index))
            case .needsClipboard(let item):
                drafts.append(try draft(item,at:index,needsClipboard:true))
                demands.append((index,item))
            }
        }
        if !demands.isEmpty {
            _=try completionGroupEdits(drafts,carets:carets,snapshot:snapshot,snippet:true)
            try requireCurrent()
            var variables=context.snapshot
            variables.clipboard=captureSnippetClipboard(read:snippetClipboardReader)
            try requireCurrent()
            for demand in demands {
                let retry=try await resolve(demand.item,at:demand.index,using:variables)
                let original=drafts[demand.index]
                let resolved=try draft(retry.item,at:demand.index)
                guard exactUTF8(try completionInsertion(retry.item),try completionInsertion(demand.item)),
                      resolved.primary?.from==original.primary?.from,resolved.primary?.to==original.primary?.to,
                      resolved.additional==original.additional else {
                    throw EngineError(message:"Completion edits changed after requesting context. Request completions again.")
                }
                drafts[demand.index]=resolved
            }
        }
        return (try combineCompletionDrafts(drafts,carets:carets,snapshot:snapshot),notices.joined(separator:" · "))
    }
    @discardableResult func accept(_ completion:NativeCompletion,fetch:(([String:Any]) async throws->Any)?=nil,resolution:(([String:Any]) async throws->[String:Any])?=nil,insertAtCaret:Bool=false,punctuation:String?=nil) async->Bool {
        guard let buffer,!buffer.readOnly,!buffer.saving,!buffer.resourceDeleted,completion.sourceIdentity.map({$0==buffer.sourceEditIdentity}) ?? true,completion.selectionIdentity.map({$0==buffer.selectionIdentity}) ?? true,exactUTF8(buffer.text,completion.source),buffer.selection==completion.selection else{completionNotice="Suggestion is out of date. Request completions again.";return false}
        let carets=exactUTF8(buffer.multiSource,buffer.text) ? buffer.multiRanges : []
        let multiple=carets.count>1
        let editor=multiple ? buffer.sourceEditorState?() : nil
        if multiple {
            guard completion.original != nil,completion.sourceIdentity==buffer.sourceEditIdentity,
                  completion.selectionIdentity==buffer.selectionIdentity,!buffer.snippets.isActive,
                  validCompletionCarets(carets,primary:completion.selection,source:completion.source),
                  let editor,editor.attached,editor.editable,!editor.composing,editor.selection==completion.selection,
                  editor.selections==carets.count,exactUTF8(editor.source,completion.source) else {
                completionNotice="Choose two to sixteen current carets in writable source and finish template editing or composition before completing."
                return false
            }
        }
        guard let original=completion.original else {
            cancelCompletion()
            let accepted=buffer.snippets.active != nil ? buffer.snippets.input(source:completion.source,range:completion.range,text:completion.insert)==true:buffer.applyLanguageCompletion?(completion.range,completion.insert,completion.source,completion.selection)==true
            guard accepted else{completionNotice="Editor refused the completion. Finish composition or request again.";return false}
            completionNotice="Completion selected";showingSuggestions=false;return true
        }
        let request=UUID(),identity=epoch,revision=buffer.sourceEditIdentity,selectionRevision=buffer.selectionIdentity,snippetIntent=buffer.snippets.intent;acceptingCompletion=request;completionPending=true;completionNotice="Resolving completion…"
        defer{if acceptingCompletion==request{completionPending=false}}
        func current()->Bool {
            guard ownerCurrent(),acceptingCompletion==request,self.buffer===buffer,epoch==identity,buffer.sourceEditIdentity==revision,
                  buffer.selectionIdentity==selectionRevision,!buffer.resourceDeleted,exactUTF8(languageURI(buffer.file.path),sourceURI),
                  buffer.snippets.intent==snippetIntent,buffer.language===self,!buffer.readOnly,!buffer.saving,
                  exactUTF8(buffer.text,completion.source),buffer.selection==completion.selection else{return false}
            if multiple {
                return exactUTF8(buffer.multiSource,completion.source) && buffer.multiRanges==carets && !buffer.snippets.isActive
                    && buffer.sourceEditorState?().map {state in
                        state.identity==editor?.identity && state.attached && state.editable && !state.composing
                            && exactUTF8(state.source,completion.source) && state.selection==completion.selection && state.selections==carets.count
                    }==true
            }
            return !(exactUTF8(buffer.multiSource,buffer.text) && buffer.multiRanges.count>1)
        }
        do {
            let draft:CompletionDraft,contextNotice:String
            if multiple {
                let grouped=try await planCaretCompletion(original,source:completion.source,carets:carets,current:current,fetch:fetch,resolution:resolution)
                draft=grouped.draft;contextNotice=grouped.notice
            }else {
                let resolved=try await (resolution ?? {try await self.resolveCompletion($0)})(original)
                guard current() else{throw EngineError(message:"Source, cursor or provider changed. Request completions again.")}
                contextNotice=try snippetContextNotice(resolved)
                let initialDraft=try planCompletion(sourceURI,item:resolved,snapshot:SourceSnapshot(text:completion.source,writable:!buffer.readOnly && !buffer.saving),from:completion.range.location,to:NSMaxRange(completion.range),expansion:try completionExpansion(resolved),insertAtCaret:insertAtCaret,punctuation:punctuation)
                draft=try buffer.snippets.prepareCompletion(initialDraft)
            }
            guard current() else{throw EngineError(message:"Source, cursor or provider changed. Request completions again.")}
            guard exactUTF8(draft.path,buffer.file.path),buffer.applyCompletionDraft?(draft,completion.selection)==true else{throw EngineError(message:"Editor refused the complete completion. Finish composition or request again.")}
            completionPending=false;completionNotice=(draft.plan.patches.isEmpty ? "Completion selected":"Completion applied · draft")+(contextNotice.isEmpty ? "":" · "+contextNotice);showingSuggestions=false;return true
        }catch{if acceptingCompletion==request{completionNotice=error.localizedDescription};return false}
    }
</ui:copy>

Resume the remaining platform services after the completion acceptance boundary.

<ui:copy id="native-completion-acceptance-apple-tail">

}
</ui:copy>

## Keep one native debugger above the panes

The native client uses the engine's binary 0x03 channel, whose line numbers already refer to document source. Launch resolution sends the displayed saved bytes to the existing profile endpoint. A socket generation and session identity reject late messages. Sending a control never retries a mutation; disconnects clear live observations. A workspace-owned controller survives tab switches, and cross-file stops ask the workspace to reveal the adapter's source line. The transport starts only on an explicit launch, independently of readable text.

The gutter has already selected a file block. After validating its saved bytes, launch the matching program immediately; a sole application also needs no confirmation. Keep the picker only when discovery cannot identify that program and several applications remain. Automatic launch goes through the same fingerprint, buffer and session guards as a manual choice.

For a recorded fence the gutter identifies an immutable message and opening
line. The engine prepares a capture after checking the exact turn, message side
and hash. Keep its generated address separate from the mounted card's local
buffer identity. A versioned, idle receipt authorizes the single scoped Start.
The same breakpoint and movement code applies, with coordinates limited to that
fence. Retirement releases the prepared capture without changing the record.

The thread reader keeps a stopped generation and selected runtime thread separate from frame selection. Each list or selection request carries a fresh identity; only its matching response at the current stop can replace the floating list. Selection requests retain the existing stack until the engine confirms a new stopped observation, then admit the paired thread list. Late stops, retired lists and old failures cannot repaint a newer pause. Independent read failures leave frames, source and the editor alive. Thread names/counts are adapter reports, not verification results.

Evaluation carries the exact stop, selected thread/frame and a fresh per-expression request identity. A newer request for the same expression retires the older answer, even within one pause. New stops and frame selections clear prior values and evaluation notices. Evaluation failure remains separate from the session state, so an unsupported provider frame cannot remove the controls needed to choose another thread. Rendered frame rows carry their own snapshot identity, preventing a late click from selecting a recycled frame identifier.

Selecting a frame requests its locals through the same engine scope checks, with a separate latest request identity. Replies must match the stopped generation, thread and selected frame; switching frames retires the previous read without waiting for it. A provider refusal is separate from an observed empty variable list. A failed same-stop stack refresh keeps earlier frames readable as historical context, disables their navigation/evaluation and leaves thread selection and runtime Stop available. Only a successful fresh stack re-enables those positional actions.

An optional endpoint profile is a declared loopback attachment, separate from launching a new program. Decode its nonzero UInt16 port and object metadata, keep ordinary older profile catalogs readable, and prefer the explicitly viewed program and offer the same profile chooser for other targets. A declared default endpoint is automatic only when no viewed application matches. The host sends only the selected profile identity and catalog fingerprint; server admission owns the endpoint and arguments. Persist the external-source caveat through Started and subsequent stop readings.

<ui:copy id="simple-apple-debug-session">
struct NativeOccurrence: Equatable {
    let range: NSRange
    let write: Bool
}

func nativeOccurrences(_ reply: [[String: Any]], source: String) -> [NativeOccurrence] {
    reply.prefix(4000).compactMap { item in
        guard let range = item["range"] as? [String: Any],
              let start = range["start"] as? [String: Any], let end = range["end"] as? [String: Any],
              let from = languageOffset(source, start), let to = languageOffset(source, end), from < to else { return nil }
        return NativeOccurrence(range: NSRange(location: from, length: to - from), write: sourceChangeInteger(item["kind"]) == 3)
    }.sorted { $0.range.location < $1.range.location }
}

func matchesNativeCompletion(_ prefix: String, _ label: String) -> Bool {
    var letters = prefix.lowercased().makeIterator()
    var next = letters.next()
    for character in label.lowercased() where character == next { next = letters.next() }
    return next == nil
}

struct NativeParameterHint {
    let label: String
    let active: Range<String.Index>?

    init?(_ reply: [String: Any]) {
        guard let signatures = reply["signatures"] as? [[String: Any]], !signatures.isEmpty else { return nil }
        let index = sourceChangeInteger(reply["activeSignature"]) ?? 0
        let signature = signatures[signatures.indices.contains(index) ? index : 0]
        guard let label = signature["label"] as? String, !label.isEmpty else { return nil }
        self.label = label
        let parameter = sourceChangeInteger(signature["activeParameter"]) ?? sourceChangeInteger(reply["activeParameter"]) ?? 0
        guard let parameters = signature["parameters"] as? [[String: Any]], parameters.indices.contains(parameter) else {
            active = nil
            return
        }
        if let text = parameters[parameter]["label"] as? String, !text.isEmpty {
            let arguments = label.firstIndex(of: "(").map { label.index(after: $0) } ?? label.startIndex
            active = label.range(of: text, range: arguments..<label.endIndex)
        } else if let offsets = parameters[parameter]["label"] as? [Any], offsets.count == 2,
                  let start = sourceChangeInteger(offsets[0]), let end = sourceChangeInteger(offsets[1]),
                  start >= 0, end > start, end <= label.utf16.count {
            active = Range(NSRange(location: start, length: end - start), in: label)
        } else {
            active = nil
        }
    }
}

func nativeDebugURI(_ path:String)->String {path.hasPrefix("hick://") ? path:languageURI(path)}
struct NativeInlineHintRequest: Equatable {
    let revision: UUID
    let provider: UUID
    let rows: ClosedRange<Int>
}

func nativeInlineHintLabels(_ result: Any, lines: [String], rows: ClosedRange<Int>) -> [Int: String] {
    var labels: [Int: [(column: Int, label: String)]] = [:]
    for item in (result as? [[String: Any]] ?? []).prefix(400) {
        guard let position = item["position"] as? [String: Any],
              let line = sourceChangeInteger(position["line"]), rows.contains(line), lines.indices.contains(line),
              let column = sourceChangeInteger(position["character"]), column >= 0 else { continue }
        let text = lines[line] as NSString
        guard column <= text.length,
              column == text.length || !(0xDC00...0xDFFF).contains(text.character(at: column)) else { continue }
        let value = item["label"] as? String ??
            (item["label"] as? [[String: Any]] ?? []).compactMap { $0["value"] as? String }.joined()
        let label = String(value.prefix(120))
        guard !label.isEmpty, !label.unicodeScalars.contains(where: CharacterSet.controlCharacters.contains) else { continue }
        labels[line, default: []].append((column, label))
    }
    return labels.mapValues { values in
        let ordered = values.enumerated().sorted {
            ($0.element.column, $0.offset) < ($1.element.column, $1.offset)
        }.map(\.element.label).joined(separator: "  ")
        return String(ordered.prefix(240))
    }
}

struct DebugLine: Equatable {
    var line: Int
    var y: Double
    var height: Double
    var trailingX: CGFloat? = nil
}
enum NativeDebugAttach: Decodable {
    case endpoint(UInt16)
    case localProcess(UInt32, String)

    var port: UInt16? {
        if case .endpoint(let port) = self { return port }
        return nil
    }
    var targetLabel: String {
        switch self {
        case .endpoint(let port): return "loopback port \(port)"
        case .localProcess(let pid, let language): return "local PID \(pid) · \(language)"
        }
    }
    private enum CodingKeys: String, CodingKey { case port, arguments, pid, language }
    init(from decoder: Decoder) throws {
        let values = try decoder.container(keyedBy: CodingKeys.self)
        if values.contains(.pid) {
            let pid = try values.decode(UInt32.self, forKey: .pid)
            let language = try values.decode(String.self, forKey: .language)
            guard pid > 0, !language.isEmpty, !values.contains(.port), !values.contains(.arguments) else {
                throw DecodingError.dataCorruptedError(forKey: .pid, in: values, debugDescription: "Attach requires a local PID and language.")
            }
            self = .localProcess(pid, language)
        } else {
            let port = try values.decode(UInt16.self, forKey: .port)
            let arguments = try values.decode(ResourceJSON.self, forKey: .arguments)
            guard port > 0, !values.contains(.language), case .object = arguments else {
                throw DecodingError.dataCorruptedError(forKey: .port, in: values, debugDescription: "Attach requires a nonzero loopback port and object arguments.")
            }
            self = .endpoint(port)
        }
    }
}
struct NativeDebugProfile: Decodable, Identifiable {
    var id: String; var name: String; var program: String?; var can_debug: Bool
    var attach:NativeDebugAttach?=nil;var default_profile:Bool?=nil
    var can_run: Bool? = nil
    private enum CodingKeys:String,CodingKey{case id,name,program,can_debug,can_run,attach;case default_profile="default"}
    var exactID:Data {Data(id.utf8)}
    var actionLabel:String {attach == nil ? "Debug \(name)":"Attach \(name)"}
    var attachNotice:String? {attach.map{"Attach · \($0.targetLabel) · external source revision unverified"}}
    var runUnavailableReason:String? {attach == nil ? nil:"Use Debug to attach to an existing process."}
}
struct NativeDebugTarget: Identifiable { var path: String; var line: Int; var end: Int; var id: NativeSourceKey {NativeSourceKey("\(path):\(line)")} }
struct NativeDebugRender: Decodable {
    struct Block: Decodable { var kind: String; var path: String?; var span: [Int]? }
    var blocks: [Block]
}
struct NativeLaunchPreferences: Decodable { let run: String?; let debug: String? }
struct NativeDebugCatalog: Decodable {var profiles:[NativeDebugProfile];var fingerprint:String;var viewed:String?;var workspace:String?;var previous_profiles:NativeLaunchPreferences?;var debug_protocol:Int?;var notices:[String]?}
enum RecordedMessageSide: String {
    case user, assistant
    var bufferSuffix: String { self == .user ? "user" : "agent" }
}
struct NativeRecordedMessageSource {
    var turn: String
    var side: RecordedMessageSide
    var workspace: String?
    var workspaceID: String? = nil
    var draft = false
    var current: @MainActor () -> Bool

    @MainActor func accepts(_ buffer: DocumentBuffer) -> Bool {
        buffer.debuggerSourceReady && (draft ? buffer.isAgentDraft && !buffer.readOnly : buffer.readOnly)
    }

    func fenceBody(_ text: String, hash: String, opening: Int) -> [String: Any] {
        var body: [String: Any] = ["side": side.rawValue, "source_hash": hash, "opening_line": opening]
        if draft { body["source"] = text }
        return body
    }

    var actionRoot: String? {
        if draft { return "/api/docs/workspace/agent/draft" }
        guard (1...128).contains(turn.utf8.count), turn != ".", turn != "..",
              !turn.contains("/"), !turn.contains("\\"),
              !turn.unicodeScalars.contains(where: CharacterSet.controlCharacters.contains) else { return nil }
        return "/api/docs/workspace/agent/turns/" + turn
    }
}
private struct NativeRecordedDebugReceipt: Decodable {
    var version: Int
    var id: String
    var uri: String
    var program: String
    var source_hash: String
    var opening_line: Int
    var workspace: String
    var started: Bool
    var turn: String
    var side: String
}
private struct NativeRecordedDebugLaunch {
    var receipt: NativeRecordedDebugReceipt
    var fence: RecordedDebugFence
    var current: @MainActor () -> Bool
    var holdsCapture = true
    var draft = false
}
private struct NativeDebugID:Decodable,Equatable {var value:Int32;init(from decoder:Decoder)throws{value=try decoder.singleValueContainer().decode(Int32.self)}}
private func nativeDebugID(_ raw:Any?)->Int? {
    guard let number=raw as? NSNumber,CFGetTypeID(number) != CFBooleanGetTypeID() else{return nil}
    let value=number.doubleValue
    guard value.isFinite,value.rounded()==value,value>=Double(Int32.min),value<=Double(Int32.max) else{return nil}
    return Int(value)
}
private func nativeDebugLine(_ raw:Any?)->Int? {guard let line=nativeDebugID(raw),line>=0 else{return nil};return line}
struct NativeDebugThread:Decodable,Identifiable,Equatable {
    private var runtimeID:NativeDebugID;var name:String;var id:Int64 {Int64(runtimeID.value)}
    private enum CodingKeys:String,CodingKey {case runtimeID="id",name}
}
struct NativeDebugLocation {var path:String;var line:Int;var session:String?;var stop:UInt64?;var thread:Int64?;var frame:Int?;var snapshot:UUID;var sourceHash:String?;var sourceReference:Int64?}
private struct NativeDebugThreadPause:Decodable {
    var stop:UInt64;private var runtimeThread:NativeDebugID;var thread:Int64 {Int64(runtimeThread.value)}
    private enum CodingKeys:String,CodingKey {case stop,runtimeThread="thread"}
}
private struct NativeDebugThreadsEvent:Decodable {
    var session:String;var stop:UInt64;private var runtimeSelected:NativeDebugID;var selected:Int64 {Int64(runtimeSelected.value)};var threads:[NativeDebugThread];var request_id:String?
    private enum CodingKeys:String,CodingKey {case session,stop,runtimeSelected="selected",threads,request_id}
}
struct NativeSmartStepTarget: Identifiable, Equatable {
    let id: Int
    let label: String
    let request: String
}
private struct NativeDisassembly: Decodable {
    struct Instruction: Decodable {
        let address: String
        let instruction: String
        let bytes: String?
        let symbol: String?

        var display: String { [address, bytes, symbol, instruction].compactMap { $0 }.joined(separator: "  ") }
    }

    let instructions: [Instruction]
}

struct NativeLoadedModule: Decodable {
    let name: String
    let path: String?
    let version: String?
    let symbol_status: String?
    let symbol_file: String?

    var details: [String] { [path, version, symbol_status, symbol_file].compactMap { $0 } }
}

struct NativeModuleInventory: Decodable {
    let modules: [NativeLoadedModule]
    let snapshot: Bool
    let truncated: Bool
}

struct NativeFunctionBreakpoint: Equatable {
    let name: String
    var condition: String? = nil
    var hitCondition: String? = nil

    var wire: Any {
        if condition == nil && hitCondition == nil { return name }
        var row = ["name": name]
        row["condition"] = condition
        row["hit_condition"] = hitCondition
        return row
    }

    static func == (first: Self, second: Self) -> Bool {
        exactUTF8(first.name, second.name) && exactUTF8(first.condition, second.condition) &&
            exactUTF8(first.hitCondition, second.hitCondition)
    }

    static func decode(_ raw: Any?) -> [Self]? {
        guard let rows = raw as? [Any], rows.count <= 128 else { return nil }
        var result: [Self] = []
        for row in rows {
            if let name = row as? String {
                result.append(Self(name: name))
            } else if let fields = row as? [String: Any], let name = fields["name"] as? String {
                guard ["condition", "hit_condition"].allSatisfy({ key in
                    guard let value = fields[key] else { return true }
                    return value is String || value is NSNull
                }) else { return nil }
                result.append(Self(name: name, condition: fields["condition"] as? String,
                                   hitCondition: fields["hit_condition"] as? String))
            } else { return nil }
        }
        return result
    }
}

struct NativeExceptionDetails: Decodable {
    var id: String
    var break_mode: String
    var type_name: String?
    var message: String?
    var description: String?
    var stack_trace: String?
}
private struct NativeDebugThreadRequest {var id:String;var stop:UInt64;var thread:Int64?}
private struct NativeDebugLaunch {var id:String;var doc:String}
private struct NativeDebugEvaluation {var id:String;var stop:UInt64;var thread:Int64;var frame:Int?}
struct NativeDebugExpressionValue:Identifiable {var expression:String;var value:String;var id:Data {Data(expression.utf8)}}
struct NativeDebugValues:ExpressibleByDictionaryLiteral {
    private var entries:[Data:NativeDebugExpressionValue]=[:]
    init(){}
    init(dictionaryLiteral elements:(String,String)...){for (expression,value) in elements{self[expression]=value}}
    subscript(_ expression:String)->String? {
        get{entries[Data(expression.utf8)]?.value}
        set{let key=Data(expression.utf8);if let value=newValue{entries[key]=NativeDebugExpressionValue(expression:expression,value:value)}else{entries.removeValue(forKey:key)}}
    }
    var isEmpty:Bool {entries.isEmpty}
    var readings:[NativeDebugExpressionValue] {entries.values.sorted{$0.id.lexicographicallyPrecedes($1.id)}}
    var keys:[String] {readings.map{$0.expression}}
    @discardableResult mutating func removeValue(forKey expression:String)->String? {entries.removeValue(forKey:Data(expression.utf8))?.value}
}
private struct NativeDebugExpressionRequest {var expression:String;var request:NativeDebugEvaluation}

private struct NativeDebugValue:Decodable {
    var expression:String;var value:String;var stop:UInt64;private var runtimeThread:NativeDebugID?;private var runtimeFrame:NativeDebugID?;var thread:Int64? {runtimeThread.map{Int64($0.value)}};var frame:Int? {runtimeFrame.map{Int($0.value)}};var request_id:String?;var reference:Int64?
    private enum CodingKeys:String,CodingKey {case expression,value,stop,runtimeThread="thread",runtimeFrame="frame",request_id,reference}
}
struct NativeDebugVariableRow:Identifiable {var id:UUID;var depth:Int;var name:String;var value:String;var reference:Int64;var writableContainer:Int?=nil;var expanded=false;var pending=false;var retryable=false;var notice="";var children:[UUID]=[]}
private struct NativeDebugExpansion {var request:NativeDebugEvaluation;var node:UUID;var reference:Int64}
private struct NativeDebugSourceIdentity {var buffer:NativeDebugBufferRef;var id:UUID;var path:String;var confirmed:Bool}
private struct NativeDebugBreakpointRequest {var id:String;var source:String}
private final class NativeDebugBufferRef {weak var buffer:DocumentBuffer?;init(_ buffer:DocumentBuffer){self.buffer=buffer}}
private struct NativeDebugVariable:Decodable {var name:String;var value:String;var type_name:String?;var variables_reference:Int64?}
private struct NativeDebugFrameVariables:Decodable {
    var session:String;var stop:UInt64;private var runtimeThread:NativeDebugID?;private var runtimeFrame:NativeDebugID?;var thread:Int64? {runtimeThread.map{Int64($0.value)}};var frame:Int? {runtimeFrame.map{Int($0.value)}};var request_id:String?;var variables:[NativeDebugVariable]
    private enum CodingKeys:String,CodingKey {case session,stop,runtimeThread="thread",runtimeFrame="frame",request_id,variables}
}

</ui:copy>

## Own the workspace session before sending commands

Bind runtime source addresses to captured Buffer UUIDs, separately from current namespace spellings. Verified resource adoption revokes positional/receipt proof and advances an admission epoch; an identical-byte replacement cannot inherit the original identity. Known original identity can regain fresh frame or explicit-intent proof at its original address after guarded restoration. Unknown/unopened sources cannot learn authority after a namespace transition. Catalog exclusions remain retained informational readings through automatic launch.

Keep renderer handles out of the runtime model. It retains exact source relationships, source-reference limits and a bounded set of owned launch identities. Store a fresh launch identity before any socket send; old same-document startup replies cannot adopt a newer launch, and cleanup only names known retired launches. Typed location callbacks describe evidence without acquiring authority from newly opened disk.

<ui:copy id="native-debug-workspace-session-apple">
@MainActor @Observable final class NativeDebugger {
    var status = "idle"
    var message = ""
    private var ownerKey=NativeSourceKey("")
    var owner:String {get{ownerKey.string}set{ownerKey=NativeSourceKey(newValue)}}
    var sessionID: String?
    private(set) var threads:[NativeDebugThread]=[]
    private(set) var selectedThread:Int64?
    private(set) var threadStop:UInt64?
    private(set) var threadSnapshot=UUID()
    private(set) var threadBusy=false
    private(set) var refreshingPause=false
    private(set) var threadNotice=""
    private(set) var evaluationNotice=""
    private var variableEdit: (scope: NativeDebugEvaluation, name: String)?
    var variableEditPending: Bool { variableEdit != nil }
    private var exceptionStop = false
    private var exceptionRequest: String?
    var exceptionPending: Bool { exceptionRequest != nil }
    private(set) var exceptionDetails: NativeExceptionDetails?
    private(set) var exceptionNotice = ""
    var canReadException: Bool { canResume && exceptionStop && capabilities["exception_info"] as? Bool == true }

    private func retireExceptionRead() {
        exceptionRequest = nil
        exceptionDetails = nil
        exceptionNotice = ""
    }
    private var smartStepRequest: String?
    private(set) var smartStepPending = false
    private(set) var smartStepTargets: [NativeSmartStepTarget]?
    var canSmartStep: Bool {
        canInspectFrame && selectedFrame != nil && capabilities["step_in_targets"] as? Bool == true
    }
    private func retireSmartStep() {
        smartStepRequest = nil
        smartStepTargets = nil
        smartStepPending = false
    }
    private(set) var frameNotice=""
    private(set) var stackNotice=""
    private(set) var frameBusy=false
    private(set) var frameVariablesCurrent=false
    private var frameRequest:NativeDebugEvaluation?
    var threadPage=0
    var threadPages:Int {max(1,(threads.count+99)/100)}
    var visibleThreads:[NativeDebugThread] {Array(threads.dropFirst(min(max(0,threadPage),threadPages-1)*100).prefix(100))}
    var canReadThreads:Bool {status=="paused" && pauseIdentityKnown && latestThreadStop != nil && !threadBusy && !refreshingPause}
    var canSelectThreads:Bool {status=="paused" && pauseIdentityKnown && !threadBusy && !refreshingPause && threadStop != nil && threadStop==latestThreadStop}
    private(set) var supportsPause = false
    private var pauseRequest: String?
    var pausePending: Bool { pauseRequest != nil }
    var canPause: Bool { supportsPause && status == "running" && sessionID != nil && !pausePending }
    private(set) var supportsBreakpointMute = false
    private(set) var breakpointsMuted = false
    private var muteRequest: String?
    var breakpointMutePending: Bool { muteRequest != nil }
    var canMuteBreakpoints: Bool {
        supportsBreakpointMute && sessionID != nil && (status == "running" || status == "paused") && !breakpointMutePending
    }
    var canResume:Bool {status=="paused" && pauseIdentityKnown && !refreshingPause && threadRequest?.thread==nil}
    var stoppedObservation:UInt64? {status=="paused" && pauseIdentityKnown ? latestThreadStop:nil}
    var canInspectFrame:Bool {canResume && stackNotice.isEmpty}
    var canReadFrameLocals:Bool {canInspectFrame && latestThreadStop != nil && selectedThread != nil && selectedFrame != nil && !frameBusy}
    var canEvaluate:Bool {canInspectFrame && latestThreadStop != nil && selectedThread != nil}
    private(set) var frameSnapshot=UUID()
    private var evaluations:[Data:NativeDebugExpressionRequest]=[:]
    private var pauseIdentityKnown=false
    private var latestThreadStop:UInt64?
    private var threadRequest:NativeDebugThreadRequest?
    let adapterSources=NativeAdapterSourceModel()
    var adapterSourceBinding:NativeAdapterSourceBinding? {guard canInspectFrame,let sessionID,let stop=latestThreadStop,let thread=selectedThread,let frame=selectedFrame,let selected=frames.first(where:{nativeDebugID($0["id"])==frame}),let reference=nativeDebugID(selected["source_reference"]),reference>0 else{return nil};return NativeAdapterSourceBinding(session:sessionID,stop:stop,thread:thread,frame:frame,reference:reference)}
    var canReadAdapterSource:Bool {guard let number=capabilities["source_content"] as? NSNumber else{return false};return CFGetTypeID(number)==CFBooleanGetTypeID()&&number.boolValue&&adapterSourceBinding != nil}
    func readAdapterSource(_ inspection:UUID){if let request=adapterSources.begin(adapterSourceBinding,capability:capabilities["source_content"],inspection:inspection){send(request)}}
    var frames: [[String: Any]] = []
    var variables: [[String: Any]] = []
    var capabilities: [String: Any] = [:]
    private(set) var breakpoints: NativeSourceMap<[[String:Any]]> = [:]
    private var intentSources:[Data:String]=[:]
    private var boundSources:[Data:String]=[:]
    private var breakpointRequests:[Data:NativeDebugBreakpointRequest]=[:]
    private var breakpointBuffers:[Data:NativeDebugBufferRef]=[:]
    var breakpointNotice=""
    private var retainedBreakpointIntents:[Data:[[String:Any]]]=[:]
    func retainedBreakpointReading(_ path:String)->[String] {
        let key=Data(path.utf8)
        func render(_ mark: [String: Any], earlier: Bool) -> String {
            let raw = mark["source_hash"] as? String ?? ""
            let hash = raw.range(of: "^[0-9a-f]{64}$", options: .regularExpression) != nil
                ? String(raw.prefix(8)) : "hash unconfirmed"
            let label = earlier ? "Earlier" : "Retained"
            let line = (mark["line"] as? Int ?? 0) + 1
            let details = [("condition", " if "), ("hit_condition", " · hit "), ("log_message", " · log ")]
                .compactMap { key, prefix in (mark[key] as? String).map { prefix + $0 } }.joined()
            let disabled = mark["enabled"] as? Bool == false ? " · disabled" : ""
            return "\(label) source \(hash): line \(line)" + disabled + details
        }
        let previous=(retainedBreakpointIntents[key] ?? []).map{render($0,earlier:true)}
        let same=breakpointBuffers[key]?.buffer.map{buffer in intentOwners[key]==buffer.id&&intentSources[key].map{exactUTF8($0,buffer.text)}==true} ?? false
        let current=breakpointIntents(path).map{mark->String in var row=mark;if let source=intentSources[key],boundSources[key].map({exactUTF8($0,source)})==true,let hash=sourceHashes[key]{row["source_hash"]=hash};return render(row,earlier:!same)}
        return previous+current
    }
    private var variableNodes:[UUID:NativeDebugVariableRow]=[:]
    private var variableRoots:[UUID]=[]
    private var evaluationRoots:[Data:UUID]=[:]
    private var expansions:[String:NativeDebugExpansion]=[:]
    private var movementRequest:(id:String,stackNotice:String)?
    private(set) var pauseUnconfirmed=false
    var visibleVariableRows:[NativeDebugVariableRow] {var result:[NativeDebugVariableRow]=[];func visit(_ id:UUID){guard let node=variableNodes[id] else{return};result.append(node);if node.expanded {for child in node.children{visit(child)}}};for id in variableRoots{visit(id)};return result}
    private(set) var terminalID: String?
    var values=NativeDebugValues()
    var watches: [String] = []
    var profiles: [NativeDebugProfile] = []
    var targets: [NativeDebugTarget] = []
    private var launchAnchor: Int?
    private var terminalOutputTask: Task<Void, Never>?
    private var launchProgramKey:NativeSourceKey?
    private var launchProgram:String? {get{launchProgramKey?.string}set{launchProgramKey=newValue.map(NativeSourceKey.init)}}
    var catalog: NativeDebugCatalog?
    private struct LaunchPreferenceKey: Hashable {
        let workspace: NativeSourceKey
        let owner: NativeSourceKey
        let program: NativeSourceKey?
        let run: Bool
    }
    private var launchPreferences: [LaunchPreferenceKey: String] = [:]

    private func launchPreferenceKey(_ catalog: NativeDebugCatalog, run: Bool) -> LaunchPreferenceKey? {
        guard let workspace = catalog.workspace else { return nil }
        return LaunchPreferenceKey(workspace: NativeSourceKey(workspace), owner: NativeSourceKey(owner),
                                   program: launchProgramKey, run: run)
    }
    var commandProfiles: [NativeDebugProfile] {
        commandProfileRevision == nil ? [] : catalog?.profiles.filter {
            $0.can_run ?? ($0.attach == nil && (!$0.can_debug || ($0.program?.hasSuffix(".py") == true && $0.id != "fence-debug")))
        } ?? []
    }
    private var commandProfileRevision: UUID?
    private(set) var runningProfile = false
    var catalogNotices:[String]=[]
    private(set) var attachReading:String?
    @ObservationIgnored var sourceBuffers:(()->[DocumentBuffer])?
    private var sourceIdentities:[Data:NativeDebugSourceIdentity]=[:]
    private var intentOwners:[Data:UUID]=[:]
    private var sourceNamespace:UInt64=0
    private var launchNamespace:UInt64=0
    private var preparationNamespace:UInt64=0
    private var launchText=ExactSourceText("")
    var launchSource:String {get{launchText.text}set{launchText=ExactSourceText(newValue)}}
    private var launchBoundHash:String?
    private var sourceHashes:[Data:String]=[:]
    private var ambiguousSources=Set<Data>()
    var pausedLine: Int?
    var selectedFrame: Int?
    var offer: [String: String]?
    @ObservationIgnored var onLocation: ((NativeDebugLocation) -> Void)?
    @ObservationIgnored var onTerminal: ((String, DocumentBuffer?) -> Void)?
    @ObservationIgnored var observeRequestForTest: (([String:Any])->Void)?
    @ObservationIgnored var observeEventForTest: (([String:Any])->Void)?
    @ObservationIgnored var emitForTest: (([String: Any]) -> Void)?
    private let engine: Engine
    private weak var launchBuffer: DocumentBuffer?
    private var recordedLaunch: NativeRecordedDebugLaunch?
    private var socket: URLSessionWebSocketTask?
    private var receiver: Task<Void, Never>?
    private var sender: Task<Void, Never>?
    private var epoch = UUID()
    private var topVariables: [[String: Any]] = []
    private var stopPending = false
    private var pendingLaunch:NativeDebugLaunch?
    private var retainedProgramProfile: NativeDebugProfile?
    private var restartSession: String?
    var canRestart: Bool {
        guard sessionID != nil, status == "paused" || status == "running",
              retainedProgramProfile != nil, attachReading == nil, recordedLaunch == nil,
              let buffer = launchBuffer else { return false }
        return preparationNamespace == sourceNamespace
            && buffer.startupObservation == nil && !buffer.resourceDeleted && !buffer.dirty && !buffer.saving
            && exactUTF8(buffer.file.path, owner) && exactUTF8(buffer.text, launchSource)
    }
    private var pendingSourceTest:(plan:SourceTestDebugPlan,facts:SourceTestScan,current:()->Bool,admitted:(String)->Void,rejected:(String)->Void,outcome:(String,String,Int?)->Void)?
    private var sourceTestDeadline:Task<Void,Never>?
    private var sourceTestPreparing=false
    private var testOutcomes:[String:(String,String,Int?)->Void]=[:]
    var retainedSessionID:String?
    private var activeLaunch:NativeDebugLaunch?
    private var retiredLaunches:[NativeDebugLaunch]=[]
    var launchRequestID:String? {pendingLaunch?.id ?? activeLaunch?.id}
    private func retireLaunches() {
        pauseRequest = nil
        supportsPause = false
        resetSessionControls()
        clearSourceTestDeadline()
        for value in [pendingLaunch,activeLaunch].compactMap({$0}) where !retiredLaunches.contains(where:{$0.id==value.id}) {retiredLaunches.append(value)}
        retiredLaunches=Array(retiredLaunches.suffix(64));pendingLaunch=nil;activeLaunch=nil
    }
    // A plan read participates in the same latest-choice lifetime as ordinary profile reads,
    // without discarding the previous inactive runtime reading or guessing a launch target.
    func claimTestPreparation()->UUID? {guard !active else{return nil};epoch=UUID();profiles=[];return epoch}
    func testPreparationCurrent(_ preparation:UUID)->Bool {epoch==preparation}
    func sourceInspectionBuffer()->DocumentBuffer? {launchBuffer}
    @discardableResult func beginLaunchRequest(document: String? = nil)->String {
        retainedSessionID=nil
        launchNamespace=sourceNamespace;sourceIdentities=[:]
        for buffer in (sourceBuffers?() ?? [])+[launchBuffer].compactMap({$0})+breakpointBuffers.values.compactMap({$0.buffer}) where !buffer.resourceDeleted {let key=Data(buffer.file.path.utf8);if sourceIdentities[key]==nil{sourceIdentities[key]=NativeDebugSourceIdentity(buffer:NativeDebugBufferRef(buffer),id:buffer.id,path:buffer.file.path,confirmed:true)}}
        launchBoundHash=nil;boundSources=[:];breakpointRequests=[:];sourceHashes=[Data(owner.utf8):nativeSourceHash(launchSource)];ambiguousSources=[]
        retireLaunches();let id=UUID().uuidString;pendingLaunch=NativeDebugLaunch(id:id,doc:document ?? nativeDebugURI(owner));sessionID=nil;stopPending=false;message="";status="starting";return id
    }
    private func stopRetiredLaunch(_ event:[String:Any])->Bool {
        guard event["event"] as? String=="started",let id=event["request_id"] as? String,
              let index=retiredLaunches.firstIndex(where:{$0.id==id}),
              exactUTF8(event["doc"] as? String,retiredLaunches[index].doc),
              let session=event["session"] as? String,!session.isEmpty,session != sessionID else{return false}
        retiredLaunches.remove(at:index)
        send(["op":"stop","session":session]);return true
    }
    init(engine: Engine) { self.engine = engine }
    var active: Bool { ["starting", "running", "unconfirmed", "paused", "stopping"].contains(status) }
    var hasSessionReading:Bool {active || sessionID != nil || status=="finished" || status=="failed" || status=="unavailable" || adapterSources.reading != nil}
    func line(in path: String) -> Int? {
        guard status == "paused",stackNotice.isEmpty,let reference=selectedSourceReference,reference<=0 else { return nil }
        let frame = frames.first(where: { nativeDebugID($0["id"]) == selectedFrame }) ?? frames.first
        if let recordedLaunch {
            guard exactUTF8(path, owner), let frame else { return nil }
            return recordedFrameLine(frame, launch: recordedLaunch)
        }
        if exactUTF8(path,owner), frame?["in_document"] as? Bool == true { return nativeDebugLine(frame?["line"]) }
        if exactUTF8(frame?["source"] as? String,path) { return nativeDebugLine(frame?["source_line"]) }
        return exactUTF8(path,owner) && selectedFrame == nativeDebugID(frames.first?["id"]) ? pausedLine : nil
    }
    private func sourceReference(_ frame:[String:Any])->Int? {guard let raw=frame["source_reference"],!(raw is NSNull) else{return 0};return nativeDebugID(raw)}
    private var selectedSourceReference:Int? {guard let frame=frames.first(where:{nativeDebugID($0["id"])==selectedFrame}) else{return 0};return sourceReference(frame)}
    var sourceReferenceNotice:String {
        guard let reference=selectedSourceReference else{return "Selected frame has a malformed adapter source identity. Workspace positions are unavailable."}
        return reference>0 ? "Selected frame uses adapter-provided source reference \(reference). Workspace file text cannot establish its position.":""
    }
    private func sourceProof(_ path:String)->String? {
        let key=Data(path.utf8)
        guard let reference=selectedSourceReference,reference<=0,!ambiguousSources.contains(key) else{return nil}
        if exactUTF8(path,owner){return launchBoundHash==nativeSourceHash(launchSource) ? launchBoundHash:nil}
        guard let frame=frames.first(where:{nativeDebugID($0["id"])==selectedFrame}),exactUTF8(frame["source"] as? String,path),let hash=frame["source_hash"] as? String,hash.range(of:"^[0-9a-f]{64}$",options:.regularExpression) != nil,sourceHashes[key]==hash else{return nil}
        return hash
    }
    private func identityMatches(_ buffer:DocumentBuffer,path:String,confirmed:Bool)->Bool {guard !buffer.resourceDeleted,exactUTF8(buffer.file.path,path),let identity=sourceIdentities[Data(path.utf8)],identity.id==buffer.id,identity.buffer.buffer === buffer else{return false};return !confirmed || identity.confirmed}
    @discardableResult func admitSourceReading(_ buffer:DocumentBuffer,path:String,proof:String)->Bool {
        guard !buffer.dirty,!buffer.saving,!buffer.resourceDeleted,exactUTF8(buffer.file.path,path),sourceProof(path)==proof,nativeSourceHash(buffer.text)==proof else{return false}
        let key=Data(path.utf8)
        if let known=sourceIdentities[key] {return known.id==buffer.id && known.buffer.buffer === buffer && known.confirmed}
        guard sourceNamespace==launchNamespace else{return false}
        sourceIdentities[key]=NativeDebugSourceIdentity(buffer:NativeDebugBufferRef(buffer),id:buffer.id,path:path,confirmed:true);return true
    }
    func sourceMatches(_ buffer:DocumentBuffer)->Bool {
        guard buffer.debuggerSourceReady,identityMatches(buffer,path:buffer.file.path,confirmed:true),let proof=sourceProof(buffer.file.path) else{return false}
        if let recordedLaunch, exactUTF8(owner, buffer.file.path), !recordedLaunch.current() { return false }
        return proof==nativeSourceHash(buffer.text)
    }
    func resourceNamespaceChanged(_ routes:[ResourceEditorRoute<DocumentBuffer>]) {
        if sourceNamespace==launchNamespace {for route in routes {if let path=route.from,let buffer=route.editor,exactUTF8(buffer.file.path,path),sourceIdentities[Data(path.utf8)]==nil{sourceIdentities[Data(path.utf8)]=NativeDebugSourceIdentity(buffer:NativeDebugBufferRef(buffer),id:buffer.id,path:path,confirmed:false)}}}
        sourceNamespace &+= 1;frameSnapshot=UUID();breakpointRequests=[:];boundSources=[:]
        for key in sourceIdentities.keys {sourceIdentities[key]?.confirmed=false}
        breakpointNotice="Resource ownership changed. Captured runtime controls/history remain; source positions and breakpoint receipts need fresh original-identity proof."
    }
    private func confirmKnownSource(_ path:String,hash:String) {
        let key=Data(path.utf8);guard var identity=sourceIdentities[key],let buffer=identity.buffer.buffer,identity.id==buffer.id,buffer.debuggerSourceReady,exactUTF8(buffer.file.path,identity.path),nativeSourceHash(buffer.text)==hash else{return}
        identity.confirmed=true;sourceIdentities[key]=identity
    }
    func locationCurrent(_ location:NativeDebugLocation)->Bool {status=="paused" && stackNotice.isEmpty && location.snapshot==frameSnapshot && location.session==sessionID && location.stop==latestThreadStop && location.thread==selectedThread && location.frame==selectedFrame}
    private func sourcePath(_ path:String)->Bool {!path.isEmpty && !path.contains("\0") && path.split(separator:"/",omittingEmptySubsequences:false).allSatisfy{!$0.isEmpty && $0 != "." && $0 != ".."}}
    private func retainSourceProofs() {
        for frame in frames {
            guard let reference=sourceReference(frame),reference<=0,let path=frame["source"] as? String,sourcePath(path),let hash=frame["source_hash"] as? String,hash.range(of:"^[0-9a-f]{64}$",options:.regularExpression) != nil else{continue}
            let key=Data(path.utf8),held=exactUTF8(path,owner) ? nativeSourceHash(launchSource):sourceHashes[key]
            if let held,held != hash {sourceHashes.removeValue(forKey:key);ambiguousSources.insert(key)}
            else if !ambiguousSources.contains(key){sourceHashes[key]=hash}
        }
    }
    func sourceLocation(path:String,line:Int)->NativeDebugLocation? {
        guard status=="paused",stackNotice.isEmpty,sourcePath(path),line>=0 else{return nil}
        let proof=sourceProof(path)
        return NativeDebugLocation(path:path,line:line,session:sessionID,stop:latestThreadStop,thread:selectedThread,frame:selectedFrame,snapshot:frameSnapshot,sourceHash:proof,sourceReference:selectedSourceReference.map{Int64($0)})
    }
    private func recordedFrameLine(_ frame: [String: Any], launch: NativeRecordedDebugLaunch) -> Int? {
        guard launch.current(), frame["in_document"] as? Bool == true,
              exactUTF8(frame["source"] as? String, launch.receipt.uri),
              exactUTF8(frame["source_hash"] as? String, launch.receipt.source_hash),
              let reference = sourceReference(frame), reference <= 0,
              let line = nativeDebugLine(frame["line"]), launch.fence.contains(line) else { return nil }
        return line
    }
    private func revealLocation(path:String,line:Int) {
        guard recordedLaunch == nil else { return }
        if let location=sourceLocation(path:path,line:line){onLocation?(location)}
    }
    private func revealRecordedFrame(_ frame: [String: Any], launch: NativeRecordedDebugLaunch) {
        guard !launch.draft, let buffer = launchBuffer, sourceMatches(buffer), let line = recordedFrameLine(frame, launch: launch) else { return }
        _ = buffer.revealDebugLine?(line)
    }
    private func releaseRecordedCapture(_ id: String) {
        guard id.range(of: "^[0-9a-f]{16}$", options: .regularExpression) != nil else { return }
        let engine = self.engine
        Task {
            struct Removed: Decodable { var removed: Bool }
            let _: Removed? = try? await engine.request("DELETE", "/api/project-contexts/" + id)
        }
    }
    private func releaseOwnedRecordedCapture() {
        guard let launch = recordedLaunch, launch.holdsCapture else { return }
        recordedLaunch?.holdsCapture = false
        releaseRecordedCapture(launch.receipt.id)
    }
    private func retireRecordedCapture() {
        releaseOwnedRecordedCapture()
        recordedLaunch = nil
    }
    func retireAgentDraft(_ buffer: DocumentBuffer) {
        let path = buffer.file.path
        let key = Data(path.utf8)
        if launchBuffer === buffer || (owner == path && active && breakpointBuffers[key]?.buffer === buffer) { close() }
        guard intentOwners[key] == buffer.id else { return }
        breakpoints.removeValue(forKey: path)
        intentSources.removeValue(forKey: key)
        intentOwners.removeValue(forKey: key)
    }

    func closeRecordedFence() {
        if recordedLaunch != nil || (active && owner.hasPrefix("hick-agent-message:///")) { close() }
    }
    func prepareRecordedFence(_ buffer: DocumentBuffer, source: NativeRecordedMessageSource, fence: RecordedDebugFence) async {
        guard !active else { message = "Stop the current debugger before launching another program."; return }
        guard let workspace = source.workspace, let endpoint = source.actionRoot,
              source.current(), source.accepts(buffer),
              exactUTF8(buffer.inlineMarkup.source, buffer.text), buffer.inlineMarkup.debug.recorded[fence.opening] == fence else {
            message = "The recorded message is unavailable or changed. Open its current code fence and try Debug again."
            return
        }
        close()
        let preparation = epoch, text = buffer.text, path = buffer.file.path
        let hash = nativeSourceHash(text)
        let namespace = sourceNamespace
        owner = path
        launchBuffer = buffer
        status = "starting"
        message = source.draft ? "Preparing draft fence…" : "Preparing recorded fence…"
        do {
            let receipt: NativeRecordedDebugReceipt = try await engine.request("POST", endpoint + "/fence-debug", body: source.fenceBody(text, hash: hash, opening: fence.opening))
            let valid = receipt.version == 1 && !receipt.started && receipt.opening_line == fence.opening
                && receipt.id.range(of: "^[0-9a-f]{16}$", options: .regularExpression) != nil
                && exactUTF8(receipt.uri, "hick-project:///\(receipt.id)/message.md")
                && exactUTF8(receipt.turn, source.turn) && exactUTF8(receipt.side, source.side.rawValue)
                && exactUTF8(receipt.workspace, workspace) && exactUTF8(receipt.source_hash, hash)
            guard epoch == preparation else {
                if valid { releaseRecordedCapture(receipt.id) }
                return
            }
            guard valid else {
                fail("The engine did not confirm this recorded message and fence. No Start was sent. Refresh the conversation and try Debug again.")
                return
            }
            guard status == "starting", source.current(), sourceNamespace == namespace, exactUTF8(buffer.file.path, path),
                  exactUTF8(buffer.text, text), source.accepts(buffer) else {
                releaseRecordedCapture(receipt.id)
                fail("The recorded message or launch choice changed. No Start was sent. Open its current code fence to try Debug again.")
                return
            }
            launchSource = text
            launchProgram = receipt.program
            recordedLaunch = NativeRecordedDebugLaunch(receipt: receipt, fence: fence, current: source.current, draft: source.draft)
            breakpointBuffers[Data(path.utf8)] = NativeDebugBufferRef(buffer)
            let launch = beginLaunchRequest(document: receipt.uri)
            values = [:]; variables = []; frames = []; pausedLine = nil; offer = nil; catalogNotices = []
            openTransport()
            var request: [String: Any] = ["op": "start", "doc": receipt.uri, "request_id": launch]
            appendLaunchBreakpoints(launch, to: &request)
            send(request)
        } catch {
            guard epoch == preparation else { return }
            fail("\(error.localizedDescription) Check the workspace connection and choose Debug on the current recorded fence.")
        }
    }
    private func compatibleDebugger(_ catalog:NativeDebugCatalog)->Bool {
        guard (catalog.debug_protocol ?? 0)>=3 else{self.catalog=nil;profiles=[];status="unavailable";message="Scoped debugging is unavailable from this engine. Update/reconnect an engine with debug protocol 3 before Debug. No Start command was sent.";return false}
        return true
    }
    // A Run gesture resolves the same saved source, then hands the selected
    // profile to the terminal only if this preparation still owns that source.
    func prepare(_ buffer: DocumentBuffer, line: Int = 0, program: String? = nil,
                 chooseProfile: Bool = false, run: ((String) -> Void)? = nil) async {
        guard !runningProfile else { message = "Wait for the current Run request."; return }
        guard !active else { message = "Stop the current debugger before launching another program."; return }
        guard buffer.startupObservation == nil else { message = "Wait for this file’s workspace authority before Debug, or reopen it in Files."; return }
        guard !buffer.resourceDeleted else{message="Deleted source is retained history. Restore its proven identity or save a copy before a new launch.";return}
        guard !buffer.dirty, !buffer.saving else { message = "Save this file before launching so the program uses the displayed text."; return }
        close(); let current = epoch;preparationNamespace=sourceNamespace;catalogNotices=[]
        commandProfileRevision = (chooseProfile || run != nil) ? buffer.sourceEditIdentity : nil
        owner = buffer.file.path; launchBuffer = buffer;breakpointBuffers[Data(owner.utf8)]=NativeDebugBufferRef(buffer); launchSource = buffer.text; sourceHashes = [Data(owner.utf8):nativeSourceHash(launchSource)];ambiguousSources=[]; message = "Resolving launch targets…"; profiles = []; targets = []
        do {
            let literate = buffer.file.doc_id != nil || ["md", "markdown"].contains((owner as NSString).pathExtension.lowercased())
            let inlineTarget = inlineDebugPath(buffer.text, path: owner, line: line, launch: true, run: run != nil)
            var target = program ?? inlineTarget ?? inlineDebugPath(buffer.text, path: owner, line: line)
            if literate && target == nil {
                guard let id = buffer.file.doc_id else { message = "Refresh files to discover this document before choosing a file block to debug."; return }
                let rendered: NativeDebugRender = try await engine.request("GET", "/api/docs/" + id + "/render")
                guard epoch==current else{return}
                guard preparationNamespace==sourceNamespace,!buffer.resourceDeleted,exactUTF8(buffer.file.path,owner),exactUTF8(buffer.text,launchSource),!buffer.dirty,!buffer.saving else{message="Source identity or text changed during launch preparation. Launch from the current saved source.";return}
                targets = rendered.blocks.compactMap { block in
                    guard block.kind == "file", let path = block.path, let span = block.span, span.count == 2,
                          span[0] >= 0, span[1] >= span[0], span[1] <= launchSource.utf8.count else { return nil }
                    return NativeDebugTarget(path: path, line: launchSource.utf8.prefix(span[0]).filter { $0 == 10 }.count,
                        end: launchSource.utf8.prefix(span[1]).filter { $0 == 10 }.count)
                }
                target = targets.first(where: { $0.line <= line && line <= $0.end })?.path
                guard target != nil || chooseProfile || run != nil else { message = targets.isEmpty ? "No file blocks to debug. Add a supported file block and save this document." : "Choose the file block to debug."; return }
            }
            launchProgram = target
            launchAnchor = target != nil && inlineTarget == target ? line : nil
            var query: [String: Any] = ["uri": nativeDebugURI(owner), literate ? "expected_document" : "expected_source": launchSource]
            if let target { query["program"] = target }
            let result: NativeDebugCatalog = try await engine.request("POST", "/api/launch-profiles", body: query)
            guard epoch==current else{return}
                guard preparationNamespace==sourceNamespace,!buffer.resourceDeleted,exactUTF8(buffer.file.path,owner),exactUTF8(buffer.text,launchSource),!buffer.dirty,!buffer.saving else{message="Source identity or text changed during launch preparation. Launch from the current saved source.";return}
            catalogNotices = result.notices ?? []
            catalog = result
            if let run {
                let candidates = commandProfiles
                let applications = candidates.filter { $0.program != nil }
                let previous = result.previous_profiles?.run ?? launchPreferenceKey(result, run: true).flatMap { launchPreferences[$0] }
                let remembered = previous.flatMap { id in candidates.first { exactUTF8($0.id, id) } }
                if !chooseProfile, previous != nil, remembered == nil {
                    message = "The previous Run profile is unavailable. Choose another target."
                    return
                }
                let automatic = remembered ?? candidates.first {
                    exactUTF8($0.program, target ?? result.viewed ?? owner)
                        || ($0.id == "fence-run" && target?.hasPrefix("fence:") == true)
                } ?? candidates.first { $0.default_profile == true }
                    ?? (applications.count == 1 ? applications.first : nil)
                    ?? (candidates.count == 1 ? candidates.first : nil)
                if !chooseProfile, let automatic {
                    await runProfile(automatic, buffer: buffer, terminal: run)
                    return
                }
                message = candidates.isEmpty ? "No Run targets. Configure a launch profile in this project and try again." : "Choose a Run target."
                return
            }
            guard compatibleDebugger(result) else { return }
            profiles = result.profiles.filter(\.can_debug)
            let previous = result.previous_profiles?.debug ?? launchPreferenceKey(result, run: false).flatMap { launchPreferences[$0] }
            let remembered = previous.flatMap { id in profiles.first { exactUTF8($0.id, id) && $0.attach == nil } }
            if !chooseProfile, previous != nil, remembered == nil {
                message = "The previous Debug profile is unavailable. Choose another target."
                return
            }
            if !chooseProfile,let automatic = remembered ?? profiles.first(where: { exactUTF8($0.program,target ?? result.viewed ?? owner) }) ?? profiles.first(where:{$0.default_profile==true && $0.attach != nil}) ?? (profiles.count == 1 ? profiles.first : nil) { launch(automatic); return }
            if chooseProfile, !commandProfiles.isEmpty { message = "Choose a launch target." }
            else { message = profiles.isEmpty ? "No debug launch targets. Configure a debug profile in this project and try again." : "Choose a debug target." }
        } catch { if epoch == current { message = "\(error.localizedDescription) Save or refresh this file and try launching again." } }
    }
    func runProfile(_ profile: NativeDebugProfile, buffer: DocumentBuffer, terminal: (String) -> Void) async {
        guard !runningProfile else { return }
        guard let catalog, launchBuffer === buffer, commandProfiles.contains(where: { exactUTF8($0.id, profile.id) }),
              commandProfileRevision == buffer.sourceEditIdentity, preparationNamespace == sourceNamespace,
              exactUTF8(owner, buffer.file.path), exactUTF8(launchSource, buffer.text),
              !buffer.resourceDeleted, !buffer.dirty, !buffer.saving, !active else {
            message = "The source or launch target changed. Save and choose Launch profiles again."
            return
        }
        runningProfile = true
        defer { runningProfile = false }
        var body: [String: Any] = [
            "uri": nativeDebugURI(owner),
            "profile": ["id": profile.id, "fingerprint": catalog.fingerprint],
        ]
        let literate = buffer.file.doc_id != nil || ["md", "markdown"].contains((owner as NSString).pathExtension.lowercased())
        body[literate ? "expected_document" : "expected_source"] = launchSource
        if let launchProgram { body["program"] = launchProgram }
        let request = epoch, revision = buffer.sourceEditIdentity, header = launchAnchor
        do {
            let reply: TerminalOpened = try await engine.request("POST", "/api/launch-profiles/run", body: body)
            guard epoch == request, buffer.sourceEditIdentity == revision, !buffer.resourceDeleted else { return }
            if let key = launchPreferenceKey(catalog, run: true) { launchPreferences[key] = profile.id }
            message = ""
            terminal(reply.id)
            if literate, let header { readInlineTerminal(reply.id, buffer: buffer, line: inlineLaunchEnd(buffer.text, header: header)) }
        } catch { message = error.localizedDescription }
    }
    private func readInlineTerminal(_ id: String, buffer: DocumentBuffer, line: Int) {
        guard id.range(of: "^term-[0-9a-f]{32}$", options: .regularExpression) != nil else { return }
        struct Screen: Decodable { let session: String; let bytes: [UInt8]; let output_done: Bool? }
        terminalOutputTask?.cancel()
        let revision = buffer.sourceEditIdentity, path = buffer.file.path
        buffer.terminalOutputRevision = revision
        buffer.terminalOutput = [:]
        terminalOutputTask = Task { [weak buffer] in
            for _ in 0..<120 {
                guard !Task.isCancelled, let buffer, !buffer.resourceDeleted, buffer.sourceEditIdentity == revision, exactUTF8(buffer.file.path, path) else { return }
                do {
                    let output: Screen = try await engine.request("GET", "/api/terminals/" + id + "/output",
                        query: [URLQueryItem(name: "view", value: "screen"), URLQueryItem(name: "offset", value: "0"), URLQueryItem(name: "limit", value: "16384")])
                    guard !Task.isCancelled, !buffer.resourceDeleted, buffer.sourceEditIdentity == revision,
                          exactUTF8(buffer.file.path, path), exactUTF8(output.session, id), output.bytes.count <= 16384 else { return }
                    let text = String(decoding: output.bytes, as: UTF8.self)
                    if buffer.terminalOutput[line] != text { buffer.terminalOutput = text.isEmpty ? [:] : [line: text] }
                    if output.output_done == true { return }
                    try await Task.sleep(for: .milliseconds(500))
                } catch { return }
            }
        }
    }

    func launch(_ profile: NativeDebugProfile) {
        launch(profile, restarting: false)
    }
    private func launch(_ profile: NativeDebugProfile, restarting: Bool, functions: [NativeFunctionBreakpoint] = [], exceptionFilters: ExceptionSelection? = nil) {
        guard let catalog else{message="Resolve a current scoped launch profile before Debug. No Start command was sent.";return}
        guard compatibleDebugger(catalog) else{return}
        let selected = restarting ? retainedProgramProfile : profiles.first {
            exactUTF8($0.id, profile.id) && exactUTF8($0.program, profile.program)
        }
        guard let selected, exactUTF8(selected.id, profile.id), exactUTF8(selected.program, profile.program),
              let buffer = launchBuffer, !restarting || buffer.startupObservation == nil,
              preparationNamespace==sourceNamespace,!buffer.resourceDeleted,exactUTF8(buffer.file.path,owner),exactUTF8(buffer.text,launchSource), !buffer.dirty, !buffer.saving, !active else {
            message = "The source or launch target changed. Save and choose Debug again."; return
        }
        attachReading = selected.attachNotice
        retainedProgramProfile = selected.attach == nil ? selected : nil
        let launch=beginLaunchRequest();message = ""; profiles = []; values = [:]; variables = []; frames = []; pausedLine = nil; offer = nil
        openTransport()
        var request: [String: Any] = ["op": "start", "request_id":launch,"doc": nativeDebugURI(owner), "breakpoints": breakpoints[owner] ?? [],
            "profile": ["id": profile.id, "fingerprint": catalog.fingerprint]]
        if let launchProgram,attachReading==nil { request["program"] = launchProgram }
        if let exceptionFilters {
            request["exception_filters"] = exceptionFilters.filters.sorted()
            if !exceptionFilters.conditions.isEmpty { request["exception_filter_options"] = exceptionFilters.wireOptions }
        }
        if !functions.isEmpty { request["function_breakpoints"] = functions.map(\.wire) }
        appendLaunchBreakpoints(launch,to:&request)
        send(request)
        if selected.attach == nil, let key = launchPreferenceKey(catalog, run: false) {
            launchPreferences[key] = selected.id
        }
    }
    private func appendLaunchBreakpoints(_ launch:String,to request:inout [String:Any]) {
        let primaryKey=Data(owner.utf8)
        if intentSources[primaryKey]==nil {if breakpointIntents(owner).isEmpty{intentSources[primaryKey]=launchSource}else{breakpointNotice="Breakpoint intentions without a captured source remain unbound. Place them explicitly on current text before launch binding."}}
        if let source=intentSources[primaryKey],!exactUTF8(source,launchSource){breakpointNotice="Earlier source intentions are retained. This launch omitted stale positions; place intentions explicitly on current source."}
        request["source_hash"]=nativeSourceHash(launchSource)
        let primaryOwned=intentOwners[primaryKey]==launchBuffer?.id
        request["breakpoints"]=primaryOwned && intentSources[primaryKey].map{exactUTF8($0,launchSource)}==true ? launchBreakpointIntents(owner):[]
        if (primaryOwned || breakpointIntents(owner).isEmpty) && intentSources[primaryKey].map({exactUTF8($0,launchSource)})==true{breakpointRequests[primaryKey]=NativeDebugBreakpointRequest(id:launch,source:launchSource)}
        if recordedLaunch != nil { return }
        var sources:[String:[[String:Any]]]=[:],hashes:[String:String]=[:]
        for (path,_) in breakpoints where !exactUTF8(path,owner) {let key=Data(path.utf8);if let source=intentSources[key],let buffer=breakpointBuffers[key]?.buffer,buffer.file.generated_by != "conversation",!buffer.dirty,!buffer.saving,!buffer.resourceDeleted,exactUTF8(buffer.file.path,path),intentOwners[key]==buffer.id,exactUTF8(source,buffer.text){sources[nativeDebugURI(path)]=launchBreakpointIntents(path);hashes[nativeDebugURI(path)]=nativeSourceHash(source);breakpointRequests[key]=NativeDebugBreakpointRequest(id:launch,source:source)}}
        request["sources"]=sources;request["source_hashes"]=hashes
    }
    // The initial deadline waits for the engine to read the saved choice. One
    // matching preparation receipt enters a longer wait for actual Started.
    // A response for another ticket, edited choice or retired launch cannot
    // extend either wait or create a session.
    func launchSourceTest(_ buffer:DocumentBuffer,body:[String:Any],plan:SourceTestDebugPlan,facts:SourceTestScan,current:@escaping ()->Bool,admitted:@escaping (String)->Void,rejected:@escaping (String)->Void,outcome:@escaping (String,String,Int?)->Void={_,_,_ in}) {
        guard !active,current(),plan.available,!buffer.dirty,!buffer.saving,!buffer.resourceDeleted else{rejected("Test Debug context changed or another debugger is active. No Start was sent.");return}
        close();owner=buffer.file.path;launchBuffer=buffer;launchSource=buffer.text;preparationNamespace=sourceNamespace
        breakpointBuffers[Data(owner.utf8)]=NativeDebugBufferRef(buffer)
        let launch=beginLaunchRequest();pendingSourceTest=(plan,facts,current,admitted,rejected,outcome);catalogNotices=plan.notices
        values=[:];variables=[];frames=[];pausedLine=nil;profiles=[];offer=nil
        openTransport()
        var request:[String:Any]=["op":"start_test","request_id":launch,"doc":plan.source_uri,"source_test":body]
        appendLaunchBreakpoints(launch,to:&request);waitForSourceTest(launch,milliseconds:30_000,preparing:false);send(request)
    }
    private func clearSourceTestDeadline() {
        sourceTestDeadline?.cancel()
        sourceTestDeadline=nil
        sourceTestPreparing=false
    }
    private func waitForSourceTest(_ request:String,milliseconds:Int,preparing:Bool) {
        sourceTestDeadline?.cancel()
        sourceTestPreparing=preparing
        sourceTestDeadline=Task{[weak self] in
            do { try await Task.sleep(for:.milliseconds(milliseconds)) } catch { return }
            self?.expireSourceTestPreparation(request,preparing:preparing)
        }
    }
    func expireSourceTestPreparation(_ request:String,preparing:Bool=false) {
        guard pendingLaunch?.id==request,sourceTestPreparing==preparing,let pending=pendingSourceTest else{return}
        pendingSourceTest=nil;retireLaunches();status="failed"
        message=(preparing ? "Test Debug session was not confirmed within the preparation wait." :
            "Test Debug admission was not confirmed within 30 seconds.") + " No request was retried. A late owned session will be stopped."
        pending.rejected(message)
    }
    private func admitsSourceTest(_ event:[String:Any],_ plan:SourceTestDebugPlan,_ facts:SourceTestScan)->Bool {
        guard let raw=event["source_test"] as? [String:Any],JSONSerialization.isValidJSONObject(raw),
              let bytes=try? JSONSerialization.data(withJSONObject:raw),
              let binding=try? JSONDecoder().decode(SourceTestDebugBinding.self,from:bytes) else{return false}
        return plan.admits(binding,facts)
    }
    func retireSourceTestPreparation() {
        guard pendingSourceTest != nil else{return}
        pendingSourceTest=nil;retireLaunches();status="idle";message="Test Debug preparation closed. No replacement run was requested."
    }
    private func openTransport() {
        if emitForTest != nil{return}
        var url = URLComponents(url: engine.origin, resolvingAgainstBaseURL: false)!
        url.scheme = engine.origin.scheme == "https" ? "wss" : "ws"; url.path = "/api/ws"; url.queryItems = [URLQueryItem(name: "doc", value: "workspace")]
        let socket = engine.session.webSocketTask(with: url.url!); self.socket = socket; let current = epoch; socket.resume()
        receiver = Task { [weak self] in
            do {
                while !Task.isCancelled {
                    let frame = try await socket.receive()
                    guard let self else{return}
                    if case .data(let bytes)=frame,bytes.first==3 {
                        let json=Data(bytes.dropFirst());try validateSourceTestJSON(json)
                        if let event=try? JSONSerialization.jsonObject(with:json) as? [String:Any]{if self.epoch==current {self.receive(event)}else{_ = self.stopRetiredLaunch(event);return}}
                    }else if self.epoch != current{return}
                }
            } catch { if let self, self.epoch == current, !Task.isCancelled { self.fail("Debugger disconnected: \(error.localizedDescription). Stop or reconnect explicitly; commands were not retried.") } }
        }
    }
    private func send(_ request: [String: Any]) {
        observeRequestForTest?(request)
        if let emitForTest { emitForTest(request); return }
        guard let socket, let bytes = try? JSONSerialization.data(withJSONObject: request) else { return }
        let previous = sender, current = epoch
        sender = Task { [weak self] in
            await previous?.value
            guard !Task.isCancelled, let self, self.epoch == current else { return }
            do { try await socket.send(.data(Data([3]) + bytes)) }
            catch { if self.epoch == current { self.fail("Debugger command failed: \(error.localizedDescription). Reconnect explicitly; it was not retried.") } }
        }
    }
    private func retireTestReadings(_ notice:String){let readings=testOutcomes;testOutcomes=[:];for (session,callback) in readings{callback(session,notice,nil)}}
    private func fail(_ detail: String) { restartSession=nil;retainedProgramProfile=nil;retireRecordedCapture();retireTestReadings("debugger reading failed / process outcome unknown");let test=pendingSourceTest;pendingSourceTest=nil;test?.rejected(detail);retireLaunches();resetThreads();status = "failed"; message = detail; sessionID = nil; pausedLine = nil; variables = []; frames = []; values = [:] }
    func close() {
        restartSession = nil
        retainedProgramProfile = nil
        commandProfileRevision = nil
        launchAnchor = nil
        terminalOutputTask?.cancel()
        terminalOutputTask = nil
        retireRecordedCapture()
        retireTestReadings("debugger reading closed / process outcome unknown")
        pendingSourceTest=nil
        attachReading=nil
        retireLaunches()
        epoch = UUID(); receiver?.cancel(); sender?.cancel(); socket?.cancel(with: .normalClosure, reason: nil); socket = nil
        resetThreads();stopPending = false; sessionID = nil; status = "idle"; pausedLine = nil; frames = []; variables = []; values = [:]; profiles = []
    }
</ui:copy>

## Admit replies at their observed scope

Expression completion reads match the live session, paused frame and request.
The native single-line field asks for suggestions at the end of the draft and
uses reported local names when the adapter has no completion capability.

Exception filters and their conditions start with the engine’s reported selections. Replace them
only when the live session acknowledges the exact edit.

Disassembly follows the current stopped frame. Match the complete observation
before displaying adapter instructions, and retire the reading when the stop,
thread or frame changes.

Module and symbol observations match the live session and request. Their scope
spans the program, so movement and frame selection leave the reading intact.

Session, launch, stopped generation, thread, selected frame and latest request identities are independent guards. A duplicate or malformed ID cannot stand in for an absent identity. Admit source hashes only from the selected frame’s captured mapping; an adapter source reference always retires disk fallback. Keep read errors distinct from observed empty lists, and preserve readable historical frames without offering unsafe navigation.

<ui:copy id="native-debug-reply-admission-apple">
    // Session-bearing events from an old run cannot paint a new launch.
    func receive(_ event: [String: Any]) {
        observeEventForTest?(event)
        guard let kind = event["event"] as? String else { return }
        if kind=="test_preparing" {
            guard let launch=pendingLaunch,let test=pendingSourceTest,!sourceTestPreparing,
                  ["starting","stopping"].contains(status),test.current(),
                  exactUTF8(event["request_id"] as? String,launch.id),exactUTF8(event["doc"] as? String,launch.doc),
                  event["session"]==nil,let wait=nativeDebugID(event["wait_ms"]),(30_001...180_000).contains(wait),
                  admitsSourceTest(event,test.plan,test.facts) else{return}
            waitForSourceTest(launch.id,milliseconds:wait+5_000,preparing:true)
            if status=="starting" {message="Preparing the saved test. Waiting for the debugger session…"}
            return
        }
        if kind=="started" {
            if stopRetiredLaunch(event){return}
            guard let pending=pendingLaunch,event["request_id"] as? String==pending.id,event["doc"] as? String==pending.doc,let session=event["session"] as? String,!session.isEmpty,["starting","stopping"].contains(status) else{return}
        }else if kind=="build" || kind=="failed" && (event["session"] is NSNull || event["about"] as? String=="start") {
            guard let held=pendingLaunch ?? activeLaunch,event["request_id"] as? String==held.id else{return}
            if kind=="build" || event["session"] is NSNull {guard event["doc"] as? String==held.doc else{return}}
            else {guard event["session"] as? String==sessionID else{return}}
        }else {guard let id=event["session"] as? String,id==sessionID else{return}}
        if restartSession != nil, !["ended", "finished", "failed"].contains(kind) { return }
        if kind=="adapter_source" {Task{[weak self] in guard let self else{return};_ = await self.adapterSources.receive(event,binding:{self.adapterSourceBinding})};return}
        if kind=="failed",event["about"] as? String=="source" {if let request=event["request_id"] as? String{_ = adapterSources.refuse(request,event["message"] as? String ?? "Adapter source request refused.")};return}
        switch kind {
        case "started":
            if let recordedLaunch,
               !recordedLaunch.current() || !exactUTF8(event["source_hash"] as? String, recordedLaunch.receipt.source_hash) {
                retireLaunches()
                _ = stopRetiredLaunch(event)
                fail("The debugger did not confirm the recorded message revision. Its owned session was stopped.")
                return
            }
            if let pending=pendingSourceTest {
                guard pending.current(),admitsSourceTest(event,pending.plan,pending.facts),
                      exactUTF8(event["source_hash"] as? String,pending.plan.source_hash) else {
                    pendingSourceTest=nil;retireLaunches();_ = stopRetiredLaunch(event)
                    status="failed";message="Test Debug admission no longer matches the selected saved candidate. A Stop was sent for its owned session.";pending.rejected(message);return
                }
                clearSourceTestDeadline()
                message=""
            }
            launchBoundHash=(event["source_hash"] as? String)==nativeSourceHash(launchSource) ? event["source_hash"] as? String:nil
            if launchBoundHash==nil {message="The engine did not confirm the captured primary source hash. Runtime controls remain available; primary source positions, Jump and Run to caret are unbound."}
            pauseUnconfirmed=false;movementRequest=nil;activeLaunch=pendingLaunch;pendingLaunch=nil
            resetThreads()
            terminalID = (event["terminal_id"] as? String).flatMap {
                $0.range(of: "^term-[0-9a-f]{32}$", options: .regularExpression) == nil ? nil : $0
            }
            pauseRequest = nil
            supportsPause = event["can_pause"] as? Bool == true
            resetSessionControls()
            functionBreakpoints = NativeFunctionBreakpoint.decode(event["function_breakpoints"]) ?? []
            supportsBreakpointMute = attachReading == nil && event["can_mute_breakpoints"] as? Bool == true
            sessionID = event["session"] as? String; capabilities = event["capabilities"] as? [String: Any] ?? [:]; status = "running"
            exceptionSelection = ExceptionSelection.decode(event, filters: "exception_filters", options: "exception_filter_options")
            retainedSessionID=sessionID
            if let terminalID, !stopPending { onTerminal?(terminalID, launchBuffer) }
            if let pending=pendingSourceTest,let session=sessionID {pendingSourceTest=nil;testOutcomes[session]=pending.outcome;pending.admitted(session)}
            receiveBreakpointReceipt(event,path:owner)
            if stopPending { stopPending = false; stop() }
        case "stopped":
            guard let bytes=try? JSONSerialization.data(withJSONObject:event),let pause=try? JSONDecoder().decode(NativeDebugThreadPause.self,from:bytes) else{retireExpressionSuggestions();retireDisassembly();adapterSources.retire("Stopped identity is unavailable. Captured adapter text is historical.");clearVariableTree();pauseIdentityKnown=false;stackNotice="Stopped response has no valid integer thread/stop identity. Earlier frames are historical; refresh through a current engine.";threadNotice=stackNotice;values=[:];evaluations=[:];frameRequest=nil;frameBusy=false;frameVariablesCurrent=false;threadRequest=nil;threadBusy=false;return}
            guard status != "stopping" else{return}
            if let latestThreadStop {guard pause.stop>=latestThreadStop,!["running","unconfirmed"].contains(status) || pause.stop>latestThreadStop else{return}}
            pauseRequest = nil
            retireExpressionSuggestions()
            retireDisassembly()
            retireSmartStep()
            retireExceptionRead()
            exceptionStop = event["exception_stop"] as? Bool == true
            adapterSources.retire();pauseUnconfirmed=false;movementRequest=nil
            let previousFrames=frames,samePause=pause.stop==latestThreadStop && pause.thread==selectedThread
            pauseIdentityKnown=true;refreshingPause=false;admitThreadPause(pause);values=[:];evaluations=[:];evaluationNotice="";frameRequest=nil;frameBusy=false;frameSnapshot=UUID()
            stackNotice=(event["stack_error"] as? String).map{"Provider stack read refused: "+$0} ?? ""
            frameNotice=(event["variables_error"] as? String).map{"Provider variables read refused: "+$0} ?? ""
            status = "paused"; frames = event["frames"] as? [[String: Any]] ?? []
            let ids=frames.compactMap{nativeDebugID($0["id"])}
            if ids.count != frames.count || Set(ids).count != ids.count {frames=[];stackNotice="Provider frame identities are malformed, duplicated or outside signed int32."}
            if !stackNotice.isEmpty,samePause {frames=previousFrames;stackNotice += " Earlier frames from this stop remain readable; refresh before selecting them."}
            variables = stackNotice.isEmpty ? event["variables"] as? [[String:Any]] ?? []:[];topVariables=variables
            frameVariablesCurrent=stackNotice.isEmpty && event["variables_error"] as? String==nil && !frames.isEmpty
            if variables.isEmpty,frameNotice.isEmpty{frameNotice=stackNotice.isEmpty ? "No variables were reported for the top frame.":"Variables were not read because the current stack is unavailable."}
            pausedLine=nativeDebugLine(event["line"]);selectedFrame=nativeDebugID(event["selected_frame"]) ?? nativeDebugID(frames.first?["id"])
            if let raw=event["selected_frame"],!(raw is NSNull),nativeDebugID(raw)==nil {selectedFrame=nil;stackNotice="Provider selected-frame identity is malformed or outside signed int32.";frameVariablesCurrent=false;variables=[]}
            if stackNotice.isEmpty {
                retainSourceProofs()
                for frame in frames {if let path=frame["source"] as? String,let hash=frame["source_hash"] as? String{confirmKnownSource(path,hash:hash)}}
                if let recordedLaunch, let top = frames.first { revealRecordedFrame(top, launch: recordedLaunch) }
                else if let top = frames.first, let path = top["source"] as? String, let line = nativeDebugLine(top["source_line"]) { revealLocation(path:path,line:line) }
                else if let pausedLine { revealLocation(path:owner,line:pausedLine) }
            }
            resetVariableTree()
            for expression in watches { evaluate(expression, watch: true) }
        case "threads":receiveThreads(event)
        case "variable_set":
            guard let held = variableEdit, event["request_id"] as? String == held.scope.id,
                  scopeCurrent(held.scope),
                  let bytes = try? JSONSerialization.data(withJSONObject: event),
                  let scope = try? JSONDecoder().decode(NativeDebugThreadPause.self, from: bytes),
                  scope.stop == held.scope.stop, scope.thread == held.scope.thread,
                  nativeDebugID(event["frame"]) == held.scope.frame,
                  let variable = event["variable"] as? [String: Any],
                  exactUTF8(variable["name"] as? String, held.name) else { return }
            variableEdit = nil
        case "expression_completions":
            guard let request = expressionSuggestionRequest, scopeCurrent(request),
                  event["request_id"] as? String == request.id,
                  let bytes = try? JSONSerialization.data(withJSONObject: event),
                  let pause = try? JSONDecoder().decode(NativeDebugThreadPause.self, from: bytes),
                  pause.stop == request.stop, pause.thread == request.thread,
                  nativeDebugID(event["frame"]) == request.frame else { return }
            expressionSuggestionRequest = nil
            guard let reading = try? JSONDecoder().decode(ExpressionSuggestions.self, from: bytes),
                  reading.items.count <= 64 else {
                expressionSuggestionsNotice = "The adapter returned invalid expression suggestions."
                return
            }
            expressionSuggestions = reading.items
        case "disassembly":
            guard let request = disassemblyRequest, scopeCurrent(request),
                  event["request_id"] as? String == request.id,
                  let bytes = try? JSONSerialization.data(withJSONObject: event),
                  let pause = try? JSONDecoder().decode(NativeDebugThreadPause.self, from: bytes),
                  pause.stop == request.stop, pause.thread == request.thread,
                  nativeDebugID(event["frame"]) == request.frame else { return }
            disassemblyRequest = nil
            let rows = try? JSONDecoder().decode(NativeDisassembly.self, from: bytes)
            guard let rows, rows.instructions.count <= 48 else {
                disassemblyNotice = "The adapter returned invalid instructions."
                return
            }
            disassembly = rows.instructions.map(\.display)
        case "exception_info":
            guard canReadException, let request = exceptionRequest, event["request_id"] as? String == request,
                  let bytes = try? JSONSerialization.data(withJSONObject: event),
                  let scope = try? JSONDecoder().decode(NativeDebugThreadPause.self, from: bytes),
                  scope.stop == latestThreadStop, scope.thread == selectedThread else { return }
            retireExceptionRead()
            guard let raw = event["details"], JSONSerialization.isValidJSONObject(raw),
                  let payload = try? JSONSerialization.data(withJSONObject: raw),
                  let details = try? JSONDecoder().decode(NativeExceptionDetails.self, from: payload),
                  !details.id.isEmpty, !details.break_mode.isEmpty else {
                exceptionNotice = "The adapter returned invalid exception details."
                return
            }
            exceptionDetails = details
        case "step_targets": receiveSmartStep(event)
        case "frame_variables":receiveFrameVariables(event)
        case "children":receiveChildren(event)
        case "breakpoints":receiveBreakpointReceipt(event,path:owner)
        case "source_breakpoints":
            guard let source=event["source"] as? String,let ticket=event["request_id"] as? String,let key=breakpointRequests.first(where:{entry in entry.value.id==ticket && String(data:entry.key,encoding:.utf8).map{exactUTF8(nativeDebugURI($0),source)}==true})?.key,let path=String(data:key,encoding:.utf8) else{return}
            receiveBreakpointReceipt(event,path:path)
        case "value":
            guard status=="paused",let bytes=try? JSONSerialization.data(withJSONObject:event),let value=try? JSONDecoder().decode(NativeDebugValue.self,from:bytes),let request=evaluations[Data(value.expression.utf8)]?.request,value.request_id==request.id,value.stop==request.stop,value.stop==latestThreadStop,value.thread==request.thread,value.thread==selectedThread,value.frame==request.frame,value.frame==selectedFrame else{return}
            evaluations.removeValue(forKey:Data(value.expression.utf8));values[value.expression]=value.value
            if let reference=value.reference,reference>0,reference<=Int64(Int32.max) {let node=variableNode(["name":value.expression,"value":value.value,"variables_reference":reference],depth:0);evaluationRoots[Data(value.expression.utf8)]=node.id;variableNodes[node.id]=node;variableRoots.append(node.id)}
        case "exception_breakpoints":
            guard let request = exceptionFilterRequest, event["request_id"] as? String == request.id else { return }
            exceptionFilterRequest = nil
            if ExceptionSelection.decode(event, filters: "filters", options: "options") == request.selection {
                exceptionSelection = request.selection
            } else { exceptionFilterNotice = "The debugger did not confirm the exception filters." }
        case "modules":
            guard let request = modulesRequest, event["request_id"] as? String == request else { return }
            modulesRequest = nil
            guard let raw = event["inventory"], JSONSerialization.isValidJSONObject(raw),
                  let bytes = try? JSONSerialization.data(withJSONObject: raw),
                  let reading = try? JSONDecoder().decode(NativeModuleInventory.self, from: bytes),
                  reading.modules.count <= 512 else {
                modulesNotice = "The debugger returned an invalid module inventory."
                return
            }
            moduleInventory = reading
        case "function_breakpoints":
            guard let held = functionBreakpointRequest, event["request_id"] as? String == held.id else { return }
            functionBreakpointRequest = nil
            guard NativeFunctionBreakpoint.decode(event["names"]) == held.names else {
                message = "The debugger did not confirm the requested function breakpoints."
                return
            }
            functionBreakpoints = held.names
        case "breakpoints_muted":
            guard let request = muteRequest, event["request_id"] as? String == request,
                  let muted = event["muted"] as? Bool else { return }
            muteRequest = nil
            breakpointsMuted = muted
        case "finished", "ended":
            let restart = restartSession != nil && restartSession == sessionID ? retainedProgramProfile : nil
            let functions = functionBreakpoints
            let filters = (capabilities["exception_filters"] as? [[String: Any]])?.isEmpty == false ? exceptionSelection : nil
            restartSession = nil
            if let session=sessionID{testOutcomes.removeValue(forKey:session)?(session,kind=="finished" ? "process finished":"debugger ended / process verdict uncollected",nativeDebugID(event["exit_code"]))}
            releaseOwnedRecordedCapture()
            retireLaunches();resetThreads();status = "finished"; sessionID = nil; pausedLine = nil; variables = []; frames = []; values = [:]
            if let restart {
                epoch = UUID()
                receiver?.cancel(); receiver = nil
                sender?.cancel(); sender = nil
                socket?.cancel(with: .normalClosure, reason: nil); socket = nil
                launch(restart, restarting: true, functions: functions, exceptionFilters: filters)
            }
        case "failed":
            if event["about"] as? String == "complete_expression" {
                if let request = expressionSuggestionRequest, scopeCurrent(request),
                   event["request_id"] as? String == request.id {
                    expressionSuggestionRequest = nil
                    expressionSuggestionsNotice = event["message"] as? String ?? "Could not read expression suggestions."
                }
                return
            }
            if event["about"] as? String == "disassemble" {
                if let request = disassemblyRequest, scopeCurrent(request),
                   event["request_id"] as? String == request.id {
                    disassemblyRequest = nil
                    disassemblyNotice = event["message"] as? String ?? "Could not read disassembly."
                }
                return
            }
            if event["about"] as? String == "exception_breakpoints" {
                if let request = exceptionFilterRequest, event["request_id"] as? String == request.id {
                    exceptionFilterRequest = nil
                    exceptionFilterNotice = event["message"] as? String ?? "Could not change exception filters."
                }
                return
            }
            if event["about"] as? String == "modules" {
                if let request = modulesRequest, event["request_id"] as? String == request {
                    modulesRequest = nil
                    modulesNotice = event["message"] as? String ?? "Could not read loaded modules."
                }
                return
            }
            if event["about"] as? String == "function_breakpoints" {
                if let held = functionBreakpointRequest, event["request_id"] as? String == held.id {
                    functionBreakpointRequest = nil
                    message = event["message"] as? String ?? "The debugger refused the function breakpoints."
                }
                return
            }
            if event["about"] as? String == "mute_breakpoints" {
                if let request = muteRequest, event["request_id"] as? String == request {
                    muteRequest = nil
                    message = event["message"] as? String ?? "The debugger could not change breakpoint mute."
                }
                return
            }
            if event["about"] as? String == "pause" {
                if let request = pauseRequest, event["request_id"] as? String == request {
                    pauseRequest = nil
                    message = event["message"] as? String ?? "The adapter refused Pause."
                }
                return
            }
            if let pending=pendingSourceTest,event["request_id"] as? String==pendingLaunch?.id {pendingSourceTest=nil;pending.rejected(event["message"] as? String ?? "Test Debug admission refused.")}
            if ["breakpoints","source_breakpoints"].contains(event["about"] as? String ?? "") {guard let id=event["request_id"] as? String,let key=breakpointRequests.first(where:{$0.value.id==id})?.key else{return};breakpointRequests.removeValue(forKey:key);boundSources=[:];breakpointNotice="Breakpoint binding refused: "+(event["message"] as? String ?? "Provider could not bind current source.");return}
            if ["set_variable", "set_expression"].contains(event["about"] as? String ?? "") {
                if let held = variableEdit, event["request_id"] as? String == held.scope.id {
                    variableEdit = nil
                    message = event["message"] as? String ?? "The adapter refused the variable edit."
                }
                return
            }
            if event["about"] as? String == "exception_info" {
                if let request = exceptionRequest, event["request_id"] as? String == request {
                    retireExceptionRead()
                    exceptionNotice = event["message"] as? String ?? "The adapter refused exception details."
                }
                return
            }
            if event["about"] as? String == "smart_step", let request = smartStepRequest,
               event["request_id"] as? String == request {
                retireSmartStep()
                message = event["message"] as? String ?? "The adapter refused Smart Step Into."
                return
            }
            if ["step","jump","run_to","smart_step"].contains(event["about"] as? String ?? "") {guard status=="running",let id=event["request_id"] as? String,let request=movementRequest,id==request.id else{return};movementRequest=nil
                let retired=event["scope_retired"].map{raw->Bool in guard let number=raw as? NSNumber,CFGetTypeID(number)==CFBooleanGetTypeID() else{return true};return number.boolValue} ?? false
                if retired {retireThreadChoices();pauseIdentityKnown=false;pauseUnconfirmed=true;status="unconfirmed";pausedLine=nil;variables=[];values=[:];stackNotice="Pause not confirmed after movement. Earlier stack frames are historical; positions, evaluation and further movement are unavailable until an actual newer stop is reported.";message=(event["message"] as? String ?? "Next stop could not be observed.")+" The current session and Stop remain available."}
                else {stackNotice=request.stackNotice;status="paused";message=(event["message"] as? String ?? "Runtime movement refused.")+" The previous paused observation is retained; refresh it before another movement."};return}
            if event["about"] as? String=="children",let id=event["request_id"] as? String {guard let request=expansions.removeValue(forKey:id),scopeCurrent(request.request),var node=variableNodes[request.node] else{return};node.pending=false;node.retryable=true;node.notice="Provider expansion refused: "+(event["message"] as? String ?? "Unknown error");variableNodes[node.id]=node;return}
            if event["about"] as? String=="state",let id=event["request_id"] as? String {
                guard let request=frameRequest,request.id==id else{return}
                frameRequest=nil;frameBusy=false;frameVariablesCurrent=false;frameNotice=(event["message"] as? String ?? "Frame variables could not be read.")+" The selected stack and source are retained.";return
            }
            if event["about"] as? String=="state",refreshingPause {refreshingPause=false;threadNotice=(event["message"] as? String ?? "Paused state could not be refreshed.")+" Previous frames remain readable.";return}
            if event["about"] as? String=="eval",status=="paused" {
                guard let id=event["request_id"] as? String,let key=evaluations.first(where:{$0.value.request.id==id})?.key,let failed=evaluations.removeValue(forKey:key) else{return}
                values.removeValue(forKey:failed.expression);evaluationNotice=(event["message"] as? String ?? "Evaluation failed.")+" The current stopped frame is retained.";return
            }
            if ["threads","select_thread"].contains(event["about"] as? String ?? ""),status=="paused" {
                guard let request=threadRequest,event["request_id"] as? String==request.id else{return}
                threadRequest=nil;threadBusy=false;threadNotice=(event["message"] as? String ?? "Thread request failed.")+" Paused frames and source are retained.";return
            }
            offer = event["offer_install"] as? [String: String]
            if sessionID == nil { fail(event["message"] as? String ?? "Debug launch failed. Check the adapter installation and try again.") }
            else { message = (event["message"] as? String ?? "Debug command failed.") + " The current session is retained; inspect its state before retrying." }
        case "build": message = (event["events"] as? [[String: Any]] ?? []).compactMap { $0["data"] as? String }.joined()
        default: break
        }
    }
</ui:copy>

## Read one current inspection without replacing the editor

Recursive variables retain node identities independently of reused adapter reference numbers. Every child request names the selected stop, thread and frame, and its node lifetime; new frame/local reads retire the tree and all pending descendants. Empty children, pending reads, provider refusals and display limits stay distinct. A failed expansion leaves thread/frame controls and Stop available. Expansion is bounded to 32 levels and 10,000 displayed variables.

Read-only thread and local-variable requests retain separate tickets. New selections supersede earlier reads; a thread selection keeps the old stack until the engine confirms its new stopped observation, then admits the paired list. Counts and pages describe reported adapter data. Provider refusal changes its own notice, leaving source, the paused session and the escape route to another thread intact.

<ui:copy id="native-debug-inspection-requests-apple">
    private func scopeCurrent(_ request:NativeDebugEvaluation)->Bool {status=="paused" && request.stop==latestThreadStop && request.thread==selectedThread && request.frame==selectedFrame && canInspectFrame}
    private func clearVariableTree(){variableEdit=nil;variableNodes=[:];variableRoots=[];evaluationRoots=[:];expansions=[:]}
    private func retireExpressionRoot(_ expression:String){guard let id=evaluationRoots.removeValue(forKey:Data(expression.utf8)) else{return};func remove(_ id:UUID){if let node=variableNodes.removeValue(forKey:id){for child in node.children{remove(child)}};expansions=expansions.filter{$0.value.node != id}};remove(id);variableRoots.removeAll{$0==id}}
    private func variableNode(_ value:[String:Any],depth:Int)->NativeDebugVariableRow {NativeDebugVariableRow(id:UUID(),depth:depth,name:value["name"] as? String ?? "",value:value["value"] as? String ?? "",reference:nativeDebugID(value["variables_reference"]).map(Int64.init) ?? 0,writableContainer:nativeDebugID(value["writable_container"]).flatMap{$0>0 ? $0 : nil})}
    private func resetVariableTree(){clearVariableTree();for value in variables.prefix(10000){let node=variableNode(value,depth:0);variableNodes[node.id]=node;variableRoots.append(node.id)}}
    func editVariable(_ id: UUID, value: String) {
        guard canInspectFrame, variableEdit == nil, capabilities["set_variable"] as? Bool == true,
              let sessionID, let stop = latestThreadStop, let thread = selectedThread, let frame = selectedFrame,
              let node = visibleVariableRows.first(where: { $0.id == id }),
              let container = node.writableContainer else { return }
        guard value.utf8.count <= 16_384 else { message = "Variable edit exceeds 16 KiB."; return }
        sendValueEdit(sessionID, stop: stop, thread: thread, frame: frame, name: node.name,
            body: ["op": "set_variable", "container": container, "name": node.name, "value": value])
    }

    var canSetExpression: Bool { canInspectFrame && selectedFrame != nil && capabilities["set_expression"] as? Bool == true }

    func setExpression(_ expression: String, value: String) {
        let target = expression.trimmingCharacters(in: .whitespacesAndNewlines)
        guard canSetExpression, variableEdit == nil, !target.isEmpty,
              let sessionID, let stop = latestThreadStop, let thread = selectedThread, let frame = selectedFrame else { return }
        guard target.utf8.count <= 4096, value.utf8.count <= 16_384 else {
            message = "Use an expression up to 4 KiB and a value up to 16 KiB."
            return
        }
        sendValueEdit(sessionID, stop: stop, thread: thread, frame: frame, name: target,
            body: ["op": "set_expression", "expression": target, "value": value])
    }

    private func sendValueEdit(_ session: String, stop: UInt64, thread: Int64, frame: Int, name: String, body: [String: Any]) {
        let request = UUID().uuidString
        variableEdit = (scope: NativeDebugEvaluation(id: request, stop: stop, thread: thread, frame: frame), name: name)
        var packet = body
        packet["session"] = session
        packet["stop"] = stop
        packet["thread"] = thread
        packet["frame"] = frame
        packet["request_id"] = request
        send(packet)
    }
    func toggleVariable(_ id:UUID){guard canInspectFrame,var node=variableNodes[id],node.reference>0 else{return};if node.expanded {node.expanded=false;variableNodes[id]=node;return};node.expanded=true;variableNodes[id]=node;if !node.children.isEmpty || node.notice=="No child variables reported."{return};if node.depth>=32 || variableNodes.count>=10000 {node.notice="Expansion display limit reached (32 levels / 10,000 variables).";variableNodes[id]=node;return};readChildren(id)}
    func readChildren(_ id:UUID){guard canInspectFrame,let sessionID,let stop=latestThreadStop,let thread=selectedThread,let frame=selectedFrame,var node=variableNodes[id],node.reference>0,!node.pending,node.depth<32,variableNodes.count<10000 else{return};let ticket=UUID().uuidString;node.pending=true;node.retryable=false;node.notice="";variableNodes[id]=node;expansions[ticket]=NativeDebugExpansion(request:NativeDebugEvaluation(id:ticket,stop:stop,thread:thread,frame:frame),node:id,reference:node.reference);send(["op":"children","session":sessionID,"stop":stop,"thread":thread,"frame":frame,"reference":node.reference,"request_id":ticket])}
    private func receiveChildren(_ event:[String:Any]) {guard let ticket=event["request_id"] as? String,let request=expansions[ticket],scopeCurrent(request.request),var node=variableNodes[request.node] else{return}
        guard let bytes=try? JSONSerialization.data(withJSONObject:event),let scope=try? JSONDecoder().decode(NativeDebugFrameVariables.self,from:bytes),scope.stop==request.request.stop,scope.thread==request.request.thread,scope.frame==request.request.frame,nativeDebugID(event["reference"]).map(Int64.init)==request.reference else{expansions.removeValue(forKey:ticket);node.pending=false;node.retryable=true;node.notice="Child response did not confirm the current stopped frame/reference scope. Earlier values and controls are retained.";variableNodes[node.id]=node;return}
        expansions.removeValue(forKey:ticket);node.pending=false;node.retryable=false
        guard let children=event["variables"] as? [[String:Any]],children.count<=10000-variableNodes.count,children.allSatisfy({$0["name"] is String && $0["value"] is String && ($0["variables_reference"]==nil || nativeDebugID($0["variables_reference"]).map{$0>=0}==true)}) else{node.notice="Expansion is malformed or exceeds the 10,000-variable display limit.";variableNodes[node.id]=node;return}
        for value in children {let child=variableNode(value,depth:node.depth+1);variableNodes[child.id]=child;node.children.append(child.id)};node.notice=children.isEmpty ? "No child variables reported.":"";variableNodes[node.id]=node
    }
    private func resetThreads() {retireExpressionSuggestions();retireDisassembly();exceptionStop=false;retireExceptionRead();retireSmartStep();adapterSources.retire();
        pauseUnconfirmed=false;clearVariableTree();threads=[];threadStop=nil;selectedThread=nil;threadRequest=nil;threadBusy=false;refreshingPause=false;threadNotice="";pauseIdentityKnown=false;latestThreadStop=nil;threadSnapshot=UUID();frameSnapshot=UUID();evaluations=[:];evaluationNotice="";frameRequest=nil;frameBusy=false;frameVariablesCurrent=false;frameNotice="";stackNotice="";threadPage=0
    }
    private func retireThreadChoices() {retireExpressionSuggestions();retireDisassembly();retireExceptionRead();retireSmartStep();adapterSources.retire();
        clearVariableTree();threads=[];threadStop=nil;threadRequest=nil;threadBusy=false;refreshingPause=false;threadSnapshot=UUID();frameSnapshot=UUID();evaluations=[:];evaluationNotice="";frameRequest=nil;frameBusy=false;frameVariablesCurrent=false;frameNotice="";stackNotice="";threadPage=0
    }
    private func admitThreadPause(_ pause:NativeDebugThreadPause?) {
        guard let pause else{resetThreads();threadNotice="This stopped response has no thread observation. Update the engine before selecting threads.";return}
        let changed=latestThreadStop != pause.stop || selectedThread != pause.thread
        latestThreadStop=pause.stop;selectedThread=pause.thread
        if changed {
            adapterSources.retire();clearVariableTree();threads=[];threadStop=nil;threadSnapshot=UUID();threadPage=0;threadNotice="Read reported threads for this stopped state."
            // A confirmed selection arrives as Stopped followed by its correlated
            // Threads response. Keep only that handoff; all older reads retire.
            if var request=threadRequest,request.thread==pause.thread,pause.stop>request.stop {request.stop=pause.stop;threadRequest=request}
            else if threadRequest?.stop != pause.stop {threadRequest=nil;threadBusy=false}
        }
    }
    private func receiveThreads(_ event:[String:Any]) {
        guard status=="paused",let request=threadRequest,event["request_id"] as? String==request.id else{return}
        guard let bytes=try? JSONSerialization.data(withJSONObject:event),let result=try? JSONDecoder().decode(NativeDebugThreadsEvent.self,from:bytes),result.session==sessionID,result.stop==latestThreadStop,result.stop==request.stop,result.selected==selectedThread else{threadRequest=nil;threadBusy=false;threadNotice="The thread response no longer matches this pause. Refresh the paused state before selecting threads.";return}
        guard result.threads.count<=10000,Set(result.threads.map{$0.id}).count==result.threads.count else{threadRequest=nil;threadBusy=false;threadNotice="Thread response is duplicate or exceeds 10,000 entries. Paused frames are retained; refresh or choose a narrower debugger scope.";return}
        threads=result.threads;threadStop=result.stop;threadRequest=nil;threadBusy=false;threadSnapshot=UUID();threadPage=0
        threadNotice=threads.contains(where:{$0.id==selectedThread}) ? "\(threads.count) adapter-reported threads. Select a reported thread to request its stopped stack.":"\(threads.count) adapter-reported threads; the selected thread is not in this list. Refresh the paused state."
        if request.thread != nil {for expression in watches{evaluate(expression,watch:true)}}
    }
    private func receiveFrameVariables(_ event:[String:Any]) {
        guard status=="paused",let request=frameRequest,event["request_id"] as? String==request.id else{return}
        guard let bytes=try? JSONSerialization.data(withJSONObject:event),let value=try? JSONDecoder().decode(NativeDebugFrameVariables.self,from:bytes),value.session==sessionID,value.stop==request.stop,value.stop==latestThreadStop,value.thread==request.thread,value.thread==selectedThread,value.frame==request.frame,value.frame==selectedFrame,value.variables.count<=10000 else{frameRequest=nil;frameBusy=false;frameVariablesCurrent=false;frameNotice="Frame variables response is malformed, stale or exceeds the response limit. Current frames are retained; refresh and read again.";return}
        frameRequest=nil;frameBusy=false;frameVariablesCurrent=true
        variables=value.variables.map{item in ["name":item.name,"value":item.value,"type_name":item.type_name as Any? ?? NSNull(),"variables_reference":item.variables_reference ?? 0]};resetVariableTree()
        if selectedFrame==nativeDebugID(frames.first?["id"]) {topVariables=variables}
        frameNotice=variables.isEmpty ? "No variables were reported for this frame.":"Variables reported for the selected stopped frame."
    }
    func readFrameLocals() {
        guard canReadFrameLocals,let sessionID,let stop=latestThreadStop,let thread=selectedThread,let frame=selectedFrame else{return}
        clearVariableTree();let id=UUID().uuidString;frameRequest=NativeDebugEvaluation(id:id,stop:stop,thread:thread,frame:frame);frameBusy=true;frameVariablesCurrent=false;frameNotice="Reading selected-frame variables…"
        send(["op":"state","session":sessionID,"stop":stop,"thread":thread,"frame":frame,"request_id":id])
    }
    func refreshPausedState() {
        guard status=="paused",let sessionID,!threadBusy,!refreshingPause else{return}
        retireThreadChoices();refreshingPause=true;threadNotice="Refreshing the current paused stack…";send(["op":"state","session":sessionID])
    }
    func readThreads() {
        guard canReadThreads,let sessionID,let stop=latestThreadStop else{return}
        let id=UUID().uuidString;threadRequest=NativeDebugThreadRequest(id:id,stop:stop);threadBusy=true;threadNotice="Reading reported threads…"
        send(["op":"threads","session":sessionID,"request_id":id])
    }
    func selectThread(_ thread:Int64,snapshot:UUID) {
        guard canSelectThreads,let sessionID,let stop=threadStop,snapshot==threadSnapshot,threads.contains(where:{$0.id==thread}) else{threadNotice="Thread choices changed. Read the current stopped threads again.";return}
        guard thread != selectedThread else{return}
        retireExpressionSuggestions()
        retireDisassembly()
        variableEdit = nil
        retireExceptionRead()
        retireSmartStep()
        adapterSources.retire();let id=UUID().uuidString;threadRequest=NativeDebugThreadRequest(id:id,stop:stop,thread:thread);threadBusy=true;threadNotice="Requesting the selected thread’s stopped stack…"
        send(["op":"select_thread","session":sessionID,"thread":thread,"stop":stop,"request_id":id])
    }
</ui:copy>

## Guard explicit runtime commands and expression identity

Restart Frame sends the selected frame from the current paused stack through
the shared movement path. It starts that function again, so previously
performed side effects remain in the program.

A line breakpoint keeps its other attributes when editing one of its conditions
or its log message. Provider relocation changes the marker position and leaves
the requested source line and the full intention intact. Disabled marks stay at
that requested line and stay out of the adapter’s breakpoint set.

Breakpoint intentions retain their exact captured source independently of adapter receipts. Path-only callers retain unbound intentions; a later launch must never supply a source snapshot for earlier unknown coordinates. Buffer callers capture current text explicitly, and the model independently rechecks live editor ownership, dirty state and bytes before sends or receipts. Each live update binds a fresh ticket and source hash; a later same-line condition edit retires the earlier receipt. Edits hide positional markers and prevent sending coordinates until the user saves and explicitly updates the intention. Moved adapter positions affect only admitted display receipts, never overwrite intention coordinates. Receipts route by exact pending request and encoded URI identity, preserving literal percent signs, Unicode and query/fragment characters in physical names. The existing native String-keyed breakpoint collection cannot represent canonical-equivalent distinct paths: such aliases explicitly refuse before effects, instead of sharing intentions. Runtime movement carries the observed stop/thread plus a fresh causal ticket. A pre-effect refusal restores only that ticket’s prior stack authority. A post-effect observation failure retires pause authority while retaining readable historical frames and Stop; an old held stop cannot re-confirm it.

Breakpoint changes, stepping, stopping and evaluation remain explicit model operations. Frame rows carry their rendered snapshot. Evaluate only at a known pause and retain per-expression request identities with exact UTF-8 keys; canonically equivalent Swift strings may be different runtime expressions. Removing a watch retires only that exact expression and its pending reply. Source navigation compares captured text and never claims that runtime inputs were frozen.

A breakpoint setter receipt must cover every requested source line exactly once with a known status and an in-source moved coordinate. Matching only a hash or one row is not complete binding evidence. Retained intentions remain source readings after edits and replacement; current and earlier wishes are never projected onto changed source until a fresh saved launch and complete receipt agree.

<ui:copy id="native-debug-session-commands-apple">
    private func breakpointIntents(_ path:String)->[[String:Any]] {(breakpoints[path] ?? []).map{mark in var clean:[String:Any]=["line":mark["line"] ?? 0];for key in ["condition", "hit_condition", "log_message"] {clean[key]=mark[key] as? String};if mark["enabled"] as? Bool == false { clean["enabled"] = false };return clean}}
    private func launchBreakpointIntents(_ path: String) -> [[String: Any]] {
        let intentions = breakpointIntents(path).filter { $0["enabled"] as? Bool != false }
        guard let recordedLaunch, exactUTF8(path, owner) else { return intentions }
        return intentions.filter { nativeDebugLine($0["line"]).map(recordedLaunch.fence.contains) == true }
    }
    func sourceChanged(_ buffer:DocumentBuffer) {let key=Data(buffer.file.path.utf8);breakpointBuffers[key]=NativeDebugBufferRef(buffer);guard !(breakpoints[buffer.file.path] ?? []).isEmpty || breakpointRequests[key] != nil || boundSources[key] != nil else{return};if buffer.dirty || intentSources[key].map({!exactUTF8($0,buffer.text)})==true {breakpointRequests.removeValue(forKey:key);boundSources.removeValue(forKey:key);breakpointNotice="Breakpoint intentions belong to earlier text. Save and explicitly update them before binding new positions."}}
    func breakpointMarkers(_ buffer: DocumentBuffer) -> [[String: Any]] {
        let path = buffer.file.path, key = Data(path.utf8)
        let confirmed = identityMatches(buffer, path: path, confirmed: true)
        // A line-number click creates an editor-owned intention before launch.
        // Only a confirmed, saved runtime source can paint a relocated stop.
        guard breakpointBuffers[key]?.buffer === buffer, intentOwners[key] == buffer.id,
              buffer.debuggerSourceReady,
              let source = intentSources[key], exactUTF8(source, buffer.text) else { return [] }
        let bound = confirmed && sessionID != nil && active && boundSources[key].map { exactUTF8($0, buffer.text) } == true
        let fence = exactUTF8(path, owner) ? recordedLaunch?.fence : nil
        return (breakpoints[path] ?? []).map { mark in
            var item = mark
            let applicable = fence.map { selected in nativeDebugLine(mark["line"]).map(selected.contains) == true } ?? true
            if mark["enabled"] as? Bool == false {
                item["state"] = "disabled"
            } else if bound && applicable {
                item["line"] = item["display_line"] ?? item["line"]
            } else { item["state"] = "pending" }
            return item
        }
    }
    private func receiveBreakpointReceipt(_ event:[String:Any],path:String) {let key=Data(path.utf8);guard let request=breakpointRequests[key],event["request_id"] as? String==request.id else{return};guard event["source_hash"] as? String==nativeSourceHash(request.source),intentSources[key].map({exactUTF8($0,request.source)})==true else{breakpointRequests.removeValue(forKey:key);boundSources.removeValue(forKey:key);breakpointNotice="Breakpoint receipt did not confirm the captured intention source. Positions remain unbound.";return};if let buffer=breakpointBuffers[key]?.buffer {guard identityMatches(buffer,path:path,confirmed:false),intentOwners[key]==buffer.id,buffer.debuggerSourceReady,exactUTF8(buffer.file.path,path),exactUTF8(buffer.text,request.source) else{breakpointRequests.removeValue(forKey:key);boundSources.removeValue(forKey:key);breakpointNotice="Editor ownership/text changed before the breakpoint receipt. Positions remain unbound.";return}}
        let requestedMarks=launchBreakpointIntents(path),lines=request.source.components(separatedBy:"\n").count
        let fence = exactUTF8(path, owner) ? recordedLaunch?.fence : nil
        guard let statuses=event["breakpoints"] as? [[String:Any]],statuses.count==requestedMarks.count,statuses.count<=4096 else{breakpointNotice="Incomplete breakpoint receipt refused; intentions retained and positions unbound.";return}
        let requested=Set(requestedMarks.compactMap{nativeDebugLine($0["line"])}),reported=statuses.compactMap{nativeDebugLine($0["line"])}
        guard requested.count==requestedMarks.count,reported.count==statuses.count,Set(reported)==requested,Set(reported).count==reported.count,statuses.allSatisfy({status in
            guard let state=status["state"] as? String,["pending","bound","refused"].contains(state) else{return false}
            if let message=status["message"],!(message is NSNull),!(message is String){return false}
            guard let moved=status["moved_to"],!(moved is NSNull) else{return true};return nativeDebugLine(moved).map{$0<lines && (fence?.contains($0) ?? true)}==true
        }) else{breakpointNotice="Malformed breakpoint receipt refused; intentions retained and positions unbound.";return};var held=breakpoints[path] ?? []
        for index in held.indices {if let status=statuses.first(where:{$0["line"] as? Int==held[index]["line"] as? Int}) {held[index]["state"]=status["state"];held[index]["display_line"]=nativeDebugLine(status["moved_to"]) ?? nativeDebugLine(held[index]["line"]);held[index]["message"]=status["message"]}}
        breakpoints[path]=held;if let buffer=breakpointBuffers[key]?.buffer {confirmKnownSource(path,hash:nativeSourceHash(request.source));guard identityMatches(buffer,path:path,confirmed:true) else{return}};boundSources[key]=request.source;if !ambiguousSources.contains(key){sourceHashes[key]=nativeSourceHash(request.source)};breakpointRequests.removeValue(forKey:key);breakpointNotice="Breakpoint statuses confirmed for captured source."
    }
    private func acceptsBreakpointPath(_ path: String) -> Bool {
        // The launch owns the exact path spelling. An equivalent spelling
        // needs its own launch before addressing that debugger source.
        guard owner != path || exactUTF8(owner, path) else {
            breakpointNotice = "This path spelling is unsupported while an equivalent spelling owns the debugger source. Open the exact source path."
            return false
        }
        return true
    }
    func toggle(_ buffer:DocumentBuffer,line:Int,condition:String?=nil,hitCondition:String?=nil,logMessage:String?=nil,enabled:Bool?=nil) {
        guard acceptsBreakpointPath(buffer.file.path) else { return }
        guard line>=0,line<buffer.text.components(separatedBy:"\n").count else{breakpointNotice="Breakpoint position is outside current source.";return}
        let key=Data(buffer.file.path.utf8)
        if intentOwners[key] != buffer.id,!breakpointIntents(buffer.file.path).isEmpty {retainedBreakpointIntents[key]=Array(((retainedBreakpointIntents[key] ?? [])+breakpointIntents(buffer.file.path).map{mark in var item=mark;item["source_hash"]=intentSources[key].map(nativeSourceHash) ?? "unknown";return item}).suffix(4096));breakpoints[buffer.file.path]=[];intentSources.removeValue(forKey:key)}
        intentOwners[key]=buffer.id;breakpointBuffers[key]=NativeDebugBufferRef(buffer)
        if sourceIdentities[key]==nil,sourceNamespace==launchNamespace,let proof=exactUTF8(buffer.file.path,owner) ? launchBoundHash:sourceHashes[key] {_ = admitSourceReading(buffer,path:buffer.file.path,proof:proof)}
        toggle(buffer.file.path,line:line,condition:condition,source:buffer.text,writable:buffer.debuggerSourceReady,hitCondition:hitCondition,logMessage:logMessage,enabled:enabled)
    }
    func toggle(_ path:String,line:Int,condition:String?=nil,source:String?=nil,writable:Bool=true,hitCondition:String?=nil,logMessage:String?=nil,enabled:Bool?=nil) {
        guard acceptsBreakpointPath(path) else { return }
        guard line>=0,line<=Int(Int32.max) else{breakpointNotice="Invalid breakpoint coordinate refused; current intentions are retained.";return};let key=Data(path.utf8);let text=source
        if text==nil {var unknown:[String:Any]=["line":line,"source_hash":"unknown"];if let condition{unknown["condition"]=condition};if let hitCondition{unknown["hit_condition"]=hitCondition};if let logMessage{unknown["log_message"]=logMessage};retainedBreakpointIntents[key]=Array(((retainedBreakpointIntents[key] ?? [])+[unknown]).suffix(4096));breakpointNotice="Unbound path-only intention retained. Place it explicitly on current source; no coordinates were sent.";return}
        if let text,line>=text.components(separatedBy:"\n").count {breakpointNotice="Breakpoint position is outside the captured source. Current intentions are retained.";return}
        if let text,let buffer=breakpointBuffers[key]?.buffer,(!exactUTF8(buffer.file.path,path) || !exactUTF8(buffer.text,text)){breakpointNotice="Stale breakpoint source/ownership refused. Current intentions and editor text are retained.";return}
        if let text,!breakpointIntents(path).isEmpty,intentSources[key].map({!exactUTF8($0,text)}) ?? true {let previous=intentSources[key];retainedBreakpointIntents[key]=Array(((retainedBreakpointIntents[key] ?? [])+breakpointIntents(path).map{mark in var retained=mark;retained["source_hash"]=previous.map(nativeSourceHash) ?? "unknown";return retained}).suffix(4096));breakpoints[path]=[];breakpointNotice="Earlier source breakpoint intentions remain readable; place new intentions explicitly on current text."};if let text{intentSources[key]=text}
        let bound=boundSources[key].flatMap{saved in text.map{exactUTF8(saved,$0)}} ?? false
        let index=(breakpoints[path] ?? []).firstIndex{$0["line"] as? Int==line} ?? (bound ? (breakpoints[path] ?? []).firstIndex{$0["display_line"] as? Int==line}:nil)
        var held = breakpoints[path] ?? []
        if enabled != nil && index == nil {
            breakpointNotice = "Choose an existing breakpoint before changing whether it is enabled."
            return
        }
        if let index, condition == nil, hitCondition == nil, logMessage == nil, enabled == nil {
            held.remove(at: index)
        } else {
            var mark: [String: Any] = index.map { held[$0] } ?? ["line": line]
            for (key, value) in [("condition", condition), ("hit_condition", hitCondition), ("log_message", logMessage)] {
                if let value { mark[key] = value.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty ? nil : value }
            }
            if let enabled {
                mark["enabled"] = enabled ? nil : false
                mark["display_line"] = nil
                mark["state"] = "pending"
                mark["message"] = nil
            }
            if let index { held[index] = mark } else { held.append(mark) }
        }
        if let recordedLaunch, exactUTF8(path, owner), active, !recordedLaunch.fence.contains(line) {
            breakpoints[path] = held
            breakpointNotice = "Breakpoint retained for another fence in this message. It will bind only if you launch that fence."
            return
        }
        breakpoints[path]=held;boundSources.removeValue(forKey:key);breakpointRequests.removeValue(forKey:key)
        guard writable,let text,let sessionID,["running","paused"].contains(status) else{breakpointNotice="Breakpoint intention retained; binding requires saved source and a running compatible session.";return}
        if let buffer=breakpointBuffers[key]?.buffer {guard identityMatches(buffer,path:path,confirmed:false),intentOwners[key]==buffer.id,!buffer.dirty,!buffer.saving,exactUTF8(buffer.file.path,path),exactUTF8(buffer.text,text) else{breakpointNotice="Breakpoint intention retained, but current editor ownership/text is not the captured source. No coordinates were sent.";return}}
        guard let original=breakpointBuffers[key]?.buffer,identityMatches(original,path:path,confirmed:false),intentOwners[key]==original.id else{breakpointNotice="This source is not the captured original Buffer identity. Intention retained without runtime effects.";return}
        let captured=exactUTF8(path,owner) ? launchBoundHash:(!ambiguousSources.contains(key) ? sourceHashes[key]:nil)
        guard captured==nativeSourceHash(text) else{breakpointNotice="Breakpoint intention retained for current saved text. This session did not capture those bytes; launch current source before binding positions.";return}
        let id=UUID().uuidString;breakpointRequests[key]=NativeDebugBreakpointRequest(id:id,source:text)
        var request:[String:Any]=["op":exactUTF8(path,owner) ? "breakpoints":"source_breakpoints","session":sessionID,"breakpoints":launchBreakpointIntents(path),"source_hash":nativeSourceHash(text),"request_id":id];if !exactUTF8(path,owner){request["source"]=nativeDebugURI(path)};send(request)
    }
    struct ExpressionSuggestion: Decodable {
        let label: String
        let text: String
        let start: Int
        let length: Int
        let selection_start: Int
        let selection_length: Int

        func applying(to draft: String) -> String? {
            guard start >= 0, length >= 0, start <= draft.utf16.count,
                  length <= draft.utf16.count - start,
                  let range = Range(NSRange(location: start, length: length), in: draft) else { return nil }
            return draft.replacingCharacters(in: range, with: text)
        }
    }

    private struct ExpressionSuggestions: Decodable { let items: [ExpressionSuggestion] }
    private var expressionSuggestionRequest: NativeDebugEvaluation?
    var expressionSuggestionsPending: Bool { expressionSuggestionRequest != nil }
    private(set) var expressionSuggestionDraft: String?
    private(set) var expressionSuggestions: [ExpressionSuggestion]?
    private(set) var expressionSuggestionsNotice = ""
    var canSuggestExpressions: Bool { canEvaluate && selectedFrame != nil }

    func retireExpressionSuggestions() {
        expressionSuggestionRequest = nil
        expressionSuggestionDraft = nil
        expressionSuggestions = nil
        expressionSuggestionsNotice = ""
    }

    func suggestExpression(_ draft: String) {
        guard canSuggestExpressions, !expressionSuggestionsPending, draft.utf8.count <= 4096,
              let sessionID, let stop = latestThreadStop, let thread = selectedThread, let frame = selectedFrame else { return }
        retireExpressionSuggestions()
        expressionSuggestionDraft = draft
        if capabilities["expression_completions"] as? Bool != true {
            var seen = Set<String>()
            expressionSuggestions = variables.compactMap { $0["name"] as? String }
                .filter { !$0.isEmpty && $0.hasPrefix(draft) && seen.insert($0).inserted }
                .prefix(64).map { ExpressionSuggestion(label: $0, text: $0, start: 0, length: draft.utf16.count,
                                                       selection_start: $0.utf16.count, selection_length: 0) }
            return
        }
        let request = UUID().uuidString
        expressionSuggestionRequest = NativeDebugEvaluation(id: request, stop: stop, thread: thread, frame: frame)
        send(["op": "complete_expression", "session": sessionID, "stop": stop, "thread": thread, "frame": frame,
              "request_id": request, "text": draft, "cursor": draft.utf16.count])
    }

    private var disassemblyRequest: NativeDebugEvaluation?
    var disassemblyPending: Bool { disassemblyRequest != nil }
    private(set) var disassembly: [String]?
    private(set) var disassemblyNotice = ""
    var canReadDisassembly: Bool {
        canInspectFrame && selectedFrame != nil && capabilities["disassemble"] as? Bool == true
    }

    private func retireDisassembly() {
        disassemblyRequest = nil
        disassembly = nil
        disassemblyNotice = ""
    }

    func readDisassembly() {
        guard canReadDisassembly, !disassemblyPending, let sessionID,
              let stop = latestThreadStop, let thread = selectedThread, let frame = selectedFrame else { return }
        retireDisassembly()
        let request = UUID().uuidString
        disassemblyRequest = NativeDebugEvaluation(id: request, stop: stop, thread: thread, frame: frame)
        send(["op": "disassemble", "session": sessionID, "stop": stop, "thread": thread,
              "frame": frame, "request_id": request])
    }

    private struct ExceptionSelection: Equatable {
        var filters: Set<String>
        var conditions: [String: String]

        var wireOptions: [[String: String]] {
            conditions.keys.sorted().compactMap { id in
                conditions[id].map { ["filter_id": id, "condition": $0] }
            }
        }

        static func decode(_ event: [String: Any], filters: String, options: String) -> Self? {
            guard let ids = event[filters] as? [String], Set(ids).count == ids.count else { return nil }
            let active = Set(ids)
            let raw = event[options]
            guard let rows = (raw ?? [[String: String]]()) as? [[String: Any]] else { return nil }
            var conditions: [String: String] = [:]
            for row in rows {
                guard let id = row["filter_id"] as? String, let condition = row["condition"] as? String,
                      !active.contains(id), !condition.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty,
                      conditions.updateValue(condition, forKey: id) == nil else { return nil }
            }
            return Self(filters: active, conditions: conditions)
        }
    }

    private var exceptionSelection: ExceptionSelection?
    var activeExceptionFilters: Set<String>? { exceptionSelection?.filters }
    var exceptionConditions: [String: String] { exceptionSelection?.conditions ?? [:] }
    var supportsExceptionConditions: Bool { capabilities["exception_filter_options"] as? Bool == true }
    private var exceptionFilterRequest: (id: String, selection: ExceptionSelection)?
    var exceptionFiltersPending: Bool { exceptionFilterRequest != nil }
    private(set) var exceptionFilterNotice = ""
    var exceptionFilterChoices: [(id: String, label: String)] {
        guard activeExceptionFilters != nil, ["paused", "running"].contains(status),
              let rows = capabilities["exception_filters"] as? [[String: Any]] else { return [] }
        var seen = Set<String>()
        return rows.compactMap { row in
            guard let id = row["id"] as? String, let label = row["label"] as? String,
                  seen.insert(id).inserted else { return nil }
            return (id, label)
        }
    }

    func toggleExceptionFilter(_ id: String) {
        guard var selection = exceptionSelection, selection.conditions[id] == nil,
              exceptionFilterChoices.contains(where: { $0.id == id }) else { return }
        if selection.filters.remove(id) == nil { selection.filters.insert(id) }
        replaceExceptionSelection(selection)
    }

    func setExceptionCondition(_ id: String, condition: String) {
        guard var selection = exceptionSelection, supportsExceptionConditions, !exceptionFiltersPending,
              exceptionFilterChoices.contains(where: { $0.id == id }) else { return }
        let text = condition.trimmingCharacters(in: .whitespacesAndNewlines)
        guard text.utf8.count <= 4096 else {
            exceptionFilterNotice = "Use an exception filter condition up to 4096 bytes."
            return
        }
        selection.conditions[id] = text.isEmpty ? nil : text
        if !text.isEmpty { selection.filters.remove(id) }
        replaceExceptionSelection(selection)
    }

    private func replaceExceptionSelection(_ selection: ExceptionSelection) {
        guard let sessionID, !exceptionFiltersPending else { return }
        let request = UUID().uuidString
        exceptionFilterNotice = ""
        exceptionFilterRequest = (request, selection)
        var wire: [String: Any] = ["op": "exception_breakpoints", "session": sessionID,
                                  "request_id": request, "filters": selection.filters.sorted()]
        if !selection.conditions.isEmpty { wire["options"] = selection.wireOptions }
        send(wire)
    }

    private var modulesRequest: String?
    var modulesPending: Bool { modulesRequest != nil }
    private(set) var moduleInventory: NativeModuleInventory?
    private(set) var modulesNotice = ""
    var supportsModules: Bool {
        sessionID != nil && (status == "paused" || status == "running") &&
            capabilities["module_inventory"] as? Bool == true
    }

    func readModules() {
        guard supportsModules, !modulesPending, let sessionID else { return }
        let request = UUID().uuidString
        modulesRequest = request
        modulesNotice = ""
        send(["op": "modules", "session": sessionID, "request_id": request])
    }

    private var functionBreakpointRequest: (id: String, names: [NativeFunctionBreakpoint])?
    private(set) var functionBreakpoints: [NativeFunctionBreakpoint] = []
    var functionBreakpointsPending: Bool { functionBreakpointRequest != nil }
    var supportsFunctionBreakpoints: Bool {
        sessionID != nil && (status == "paused" || status == "running") &&
            capabilities["function_breakpoints"] as? Bool == true
    }

    func replaceFunctionBreakpoints(_ names: [NativeFunctionBreakpoint]) {
        guard supportsFunctionBreakpoints, !functionBreakpointsPending, let sessionID else { return }
        let request = UUID().uuidString
        functionBreakpointRequest = (id: request, names: names)
        send(["op": "function_breakpoints", "session": sessionID, "request_id": request, "names": names.map(\.wire)])
    }

    private func resetSessionControls() {
        exceptionSelection = nil
        exceptionFilterRequest = nil
        exceptionFilterNotice = ""
        modulesRequest = nil
        moduleInventory = nil
        modulesNotice = ""
        functionBreakpointRequest = nil
        functionBreakpoints = []
        supportsBreakpointMute = false
        breakpointsMuted = false
        muteRequest = nil
    }
    func toggleBreakpointMute() {
        guard canMuteBreakpoints, let sessionID else { return }
        let request = UUID().uuidString
        muteRequest = request
        send(["op": "mute_breakpoints", "session": sessionID, "request_id": request, "muted": !breakpointsMuted])
    }
    func pause() {
        guard canPause, let sessionID else { return }
        let request = UUID().uuidString
        pauseRequest = request
        send(["op": "pause", "session": sessionID, "request_id": request])
    }

    func readExceptionDetails() {
        guard canReadException, !exceptionPending, let sessionID,
              let stop = latestThreadStop, let thread = selectedThread else { return }
        let request = UUID().uuidString
        retireExceptionRead()
        exceptionRequest = request
        send(["op": "exception_info", "session": sessionID, "stop": stop, "thread": thread, "request_id": request])
    }

    func readSmartStep() {
        guard canSmartStep, let sessionID, let stop = latestThreadStop,
              let thread = selectedThread, let frame = selectedFrame else { return }
        let request = UUID().uuidString
        smartStepRequest = request
        smartStepTargets = nil
        smartStepPending = true
        send(["op": "smart_step", "session": sessionID, "stop": stop, "thread": thread,
              "frame": frame, "request_id": request])
    }

    private func receiveSmartStep(_ event: [String: Any]) {
        guard smartStepPending, canSmartStep, let request = smartStepRequest,
              event["request_id"] as? String == request,
              let bytes = try? JSONSerialization.data(withJSONObject: event),
              let scope = try? JSONDecoder().decode(NativeDebugThreadPause.self, from: bytes),
              scope.stop == latestThreadStop, scope.thread == selectedThread,
              nativeDebugID(event["frame"]) == selectedFrame else { return }
        let rows = event["targets"] as? [[String: Any]]
        let targets = rows.flatMap { $0.count <= 256 ? $0 : nil }?.compactMap { row -> NativeSmartStepTarget? in
            guard let id = nativeDebugID(row["id"]), let label = row["label"] as? String,
                  !label.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty else { return nil }
            return NativeSmartStepTarget(id: id, label: label, request: request)
        }
        guard let targets, targets.count == rows?.count, Set(targets.map(\.id)).count == targets.count else {
            retireSmartStep()
            message = "The adapter returned invalid Smart Step Into targets."
            return
        }
        smartStepTargets = targets
        smartStepPending = false
    }

    func chooseSmartStep(_ target: NativeSmartStepTarget) {
        guard canSmartStep, target.request == smartStepRequest, smartStepTargets?.contains(target) == true else { return }
        dispatchStep("in", selection: ["request_id": target.request, "target": target.id])
    }

    var canRestartFrame: Bool {
        canInspectFrame && selectedFrame != nil && capabilities["restart_frame"] as? Bool == true
    }

    func step(_ how: String) { dispatchStep(how) }

    private func dispatchStep(_ how: String, selection: [String: Any]? = nil) {
        guard canResume,let sessionID,stackNotice.isEmpty || how=="continue" else { return }
        if how == "drop_frame", !canRestartFrame { return }
        guard let stop=latestThreadStop,let thread=selectedThread else{return}
        let ticket=UUID().uuidString;movementRequest=(ticket,stackNotice)
        var request: [String: Any] = ["op": selection == nil ? "step" : "smart_step", "session": sessionID,
            "stop": stop, "thread": thread, "request_id": ticket]
        if let selection { request["selection"] = selection } else { request["how"] = how }
        if stackNotice.isEmpty,let selectedFrame { request["frame"] = selectedFrame }
        retireThreadChoices();status = "running"; pausedLine = nil; variables = []; values = [:]; send(request)
    }
    func canMoveToSource(_ buffer:DocumentBuffer,how:String)->Bool {canInspectFrame && sourceMatches(buffer) && exactUTF8(buffer.file.path,owner) && (capabilities[how=="jump" ? "goto_targets":"run_to"] as? Bool==true)}
    func moveToSource(_ buffer:DocumentBuffer,line:Int,how:String,force:Bool=false) {guard ["jump","run_to"].contains(how),!force || (how == "run_to" && capabilities["force_run_to"] as? Bool == true),line>=0,line<buffer.text.components(separatedBy:"\n").count,recordedLaunch?.fence.contains(line) ?? true,canMoveToSource(buffer,how:how),let sessionID,let stop=latestThreadStop,let thread=selectedThread else{message="Runtime target requires the unchanged captured primary source and a supported paused adapter.";return};let ticket=UUID().uuidString;movementRequest=(ticket,stackNotice)
        var request:[String:Any]=["op":how,"session":sessionID,"line":line,"stop":stop,"thread":thread,"request_id":ticket,"source_hash":nativeSourceHash(buffer.text)]
        if force { request["force"] = true }
        retireThreadChoices();status="running";pausedLine=nil;variables=[];values=[:];send(request)
    }
    func restart() {
        guard canRestart, let sessionID else { return }
        restartSession = sessionID
        requestStop()
    }
    func stop() {
        restartSession = nil
        requestStop()
    }
    private func requestStop() {
        pauseRequest = nil
        muteRequest = nil
        movementRequest=nil
        guard let sessionID else {
            if status == "starting" || status == "stopping" { stopPending = true; status = "stopping"; message = "Stopping as soon as the adapter acknowledges launch…" }
            return
        }
        retireThreadChoices();status = "stopping"; pausedLine = nil; variables = []; values = [:]; send(["op": "stop", "session": sessionID])
    }
    func isWatched(_ expression:String)->Bool {watches.contains{exactUTF8($0,expression)}}
    func removeWatch(_ expression:String) {retireExpressionRoot(expression);watches.removeAll{exactUTF8($0,expression)};values.removeValue(forKey:expression);evaluations.removeValue(forKey:Data(expression.utf8))}
    func evaluate(_ expression: String, watch: Bool = false) {
        guard canEvaluate,let sessionID,let stop=latestThreadStop,let thread=selectedThread,!expression.isEmpty else{return}
        if watch && !isWatched(expression) {watches.append(expression)}
        retireExpressionRoot(expression);values.removeValue(forKey:expression);evaluationNotice="";let id=UUID().uuidString;evaluations[Data(expression.utf8)]=NativeDebugExpressionRequest(expression:expression,request:NativeDebugEvaluation(id:id,stop:stop,thread:thread,frame:selectedFrame))
        var request:[String:Any]=["op":"eval","session":sessionID,"expression":expression,"context":watch ? "watch":"repl","stop":stop,"thread":thread,"request_id":id]
        if let selectedFrame {request["frame"]=selectedFrame};send(request)
    }
    func select(_ frame:[String:Any],snapshot:UUID?=nil) {
        guard status=="paused",snapshot==nil || snapshot==frameSnapshot,let id=nativeDebugID(frame["id"]),frames.contains(where:{nativeDebugID($0["id"])==id}),threadRequest?.thread==nil,!refreshingPause,stackNotice.isEmpty else{return}
        retireExpressionSuggestions()
        retireDisassembly()
        retireSmartStep()
        adapterSources.retire();clearVariableTree();selectedFrame=id;evaluations=[:];evaluationNotice="";frameRequest=nil;frameBusy=false;frameVariablesCurrent=false
        variables = selectedFrame == nativeDebugID(frames.first?["id"]) ? topVariables : []; values = [:]
        if let path=frame["source"] as? String,let hash=frame["source_hash"] as? String{confirmKnownSource(path,hash:hash)}
        else if frame["in_document"] as? Bool==true,let hash=launchBoundHash{confirmKnownSource(owner,hash:hash)}
        readFrameLocals()
        for expression in watches { evaluate(expression, watch: true) }
        if let recordedLaunch { revealRecordedFrame(frame, launch: recordedLaunch) }
        else if let path = frame["source"] as? String, let line = nativeDebugLine(frame["source_line"]) { revealLocation(path:path,line:line) }
        else if let line = nativeDebugLine(frame["line"]) { revealLocation(path:owner,line:line) }
    }
    func install() async {
        guard let offer else { return }; let current = epoch
        do {
            struct Installed: Decodable { var installed: String; var path: String }
            let _: Installed = try await engine.request("POST", "/api/install", body: ["kind": offer["kind"] ?? "dap", "language": offer["language"] ?? ""])
            if epoch == current { self.offer = nil; message = "Debugger installed. Choose Debug again to launch the current saved source." }
        } catch { if epoch == current { message = "\(error.localizedDescription) Check the adapter installation and retry." } }
    }
}
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="apps/apple-simple/Sources/Engine.swift"><ui:paste select="#simple-ff9425b170-0"/><ui:paste select="#simple-ff9425b170-1"/><ui:paste select="#simple-apple-language-transport"/><ui:paste select="#simple-apple-language-session"/><ui:paste select="#simple-apple-language-snapshots"/><ui:paste select="#native-provider-action-resolution-apple"/><ui:paste select="#native-language-after-action-resolution-apple"/><ui:paste select="#native-completion-acceptance-apple"/><ui:paste select="#native-completion-acceptance-apple-tail"/><ui:paste select="#simple-apple-debug-session"/><ui:paste select="#native-debug-workspace-session-apple"/><ui:paste select="#native-debug-reply-admission-apple"/><ui:paste select="#native-debug-inspection-requests-apple"/><ui:paste select="#native-debug-session-commands-apple"/></ui:file>

</ui:doc>
