import Foundation

enum SemanticQuery: String, CaseIterable, Identifiable {
    case definition, references, typeDefinition, implementation, declaration, outline, symbols, callers, callees, supertypes, subtypes
    var id: String { rawValue }
    var label: String {
        switch self {
        case .definition: return "Go to definition"
        case .references: return "Find usages"
        case .typeDefinition: return "Go to type definition"
        case .implementation: return "Find implementations"
        case .declaration: return "Go to declaration"
        case .outline: return "File outline"
        case .symbols: return "Search workspace symbols"
        case .callers: return "Find callers"
        case .callees: return "Find callees"
        case .supertypes: return "Find supertypes"
        case .subtypes: return "Find subtypes"
        }
    }
    var hierarchyFollowup:String? {
        switch self {
        case .callers:return "callHierarchy/incomingCalls"
        case .callees:return "callHierarchy/outgoingCalls"
        case .supertypes:return "typeHierarchy/supertypes"
        case .subtypes:return "typeHierarchy/subtypes"
        default:return nil
        }
    }
    var method: String {
        switch self {
        case .outline: return "textDocument/documentSymbol"
        case .symbols: return "workspace/symbol"
        case .callers, .callees: return "textDocument/prepareCallHierarchy"
        case .supertypes, .subtypes: return "textDocument/prepareTypeHierarchy"
        default: return "textDocument/" + rawValue
        }
    }
}
struct SemanticLocation: Identifiable, Equatable {
    var uri: String; var line: Int; var character: Int; var name: String? = nil; var kind: Int? = nil
    var id: String { "\(uri):\(line):\(character)" }
    var path: String? {
        guard uri.hasPrefix("hick:///"), let value = URLComponents(string: uri), value.scheme == "hick", value.host?.isEmpty != false,
              value.query == nil, value.fragment == nil,
              let decoded = value.percentEncodedPath.removingPercentEncoding, decoded.hasPrefix("/") else { return nil }
        let path = String(decoded.dropFirst()), parts = path.split(separator: "/", omittingEmptySubsequences: false)
        guard !path.isEmpty, !path.contains(":"), !path.contains("\\"), !path.unicodeScalars.contains(where: { $0.value < 32 }),
              parts.allSatisfy({ !$0.isEmpty && $0 != "." && $0 != ".." }) else { return nil }
        return path
    }
    var label: String { (name.map { $0 + " · " } ?? "") + "\(path ?? uri):\(line + 1):\(character + 1)" }
}
func semanticLocations(_ result: Any, defaultURI: String? = nil) -> [SemanticLocation] {
    var seen = Set<String>(), locations: [SemanticLocation] = []
    func visit(_ value: Any, _ depth: Int) {
        guard depth <= 64, locations.count < 10000 else { return }
        if let items = value as? [Any] { for item in items { visit(item, depth + 1) }; return }
        guard let item = value as? [String: Any] else { return }
        if let call = item["from"] ?? item["to"] { visit(call, depth + 1); return }
        let target = item["location"] as? [String: Any] ?? item
        let uri = (target["uri"] ?? target["targetUri"]) as? String ?? (item["name"] is String && item["location"] == nil ? defaultURI : nil)
        if let uri, let range = (target["selectionRange"] ?? target["range"] ?? target["targetSelectionRange"] ?? target["targetRange"]) as? [String: Any],
           let start = range["start"] as? [String: Any], let line = start["line"] as? Int, line >= 0,
           let character = start["character"] as? Int, character >= 0 {
            let location = SemanticLocation(uri: uri, line: line, character: character, name: item["name"] as? String, kind: (item["kind"] as? Int).flatMap {(1...26).contains($0) ? $0:nil})
            if seen.insert(location.id).inserted { locations.append(location) }
        }
        if let children = item["children"] { visit(children, depth + 1) }
    }
    visit(result, 0); return locations
}
struct NavigationTrail {
    private(set) var entries: [SemanticLocation] = []
    private(set) var index = -1
    var canBack: Bool { index > 0 }
    var canForward: Bool { index >= 0 && index + 1 < entries.count }
    mutating func record(from: SemanticLocation?, to: SemanticLocation) {
        entries = Array(entries.prefix(index + 1))
        if let from, entries.last?.id != from.id { entries.append(from) }
        if entries.last?.id != to.id { entries.append(to) }
        entries = Array(entries.suffix(256)); index = entries.count - 1
    }
    mutating func step(_ direction: Int, current: SemanticLocation?) -> SemanticLocation? {
        let next = index + direction
        guard (direction == -1 || direction == 1), entries.indices.contains(next) else { return nil }
        if let current, entries.indices.contains(index), entries[index].uri == current.uri { entries[index] = current }
        index = next; return entries[next]
    }
}
struct WorkspaceProblem: Identifiable {
    var id: String; var path: String; var message: String; var severity: Int
    var location: SemanticLocation?; var source: String?; var current: Bool
}
func workspaceProblemNavigationOrder<T>(
    _ problems: [T], current: SemanticLocation?, direction: Int, location: (T) -> SemanticLocation?
) -> [T] {
    guard direction == -1 || direction == 1 else { return [] }
    func point(_ location: SemanticLocation) -> (String, Int, Int) {
        (location.uri, location.line, location.character)
    }
    let ascending = problems.compactMap { item in location(item).map { (item, $0) } }
        .sorted { point($0.1) < point($1.1) }
    let located = direction == 1 ? ascending : Array(ascending.reversed())
    guard let current, let start = located.firstIndex(where: {
        direction == 1 ? point($0.1) > point(current) : point($0.1) < point(current)
    }), start > 0 else { return located.map { $0.0 } }
    return (Array(located[start...]) + Array(located[..<start])).map { $0.0 }
}
func nextWorkspaceProblem(_ problems: [WorkspaceProblem], current: SemanticLocation?, direction: Int) -> WorkspaceProblem? {
    workspaceProblemNavigationOrder(problems, current: current, direction: direction) {
        $0.current ? $0.location : nil
    }.first
}
struct WorkspaceSearchHit: Identifiable {
    var path: String; var line: Int; var text: String; var column: Int; var sourceHash: String?; var generatedBy: String?
    var id: String { "\(path):\(line):\(column)" }
    var character: Int? { searchCharacter(text, byteColumn: column) }
}
struct WorkspaceSearchResult { var hits: [WorkspaceSearchHit]; var truncated: Bool }
func searchCharacter(_ line: String, byteColumn: Int) -> Int? {
    guard byteColumn >= 0 else { return nil }
    var bytes = 0, units = 0
    for scalar in line.unicodeScalars {
        if bytes == byteColumn { return units }
        bytes += String(scalar).utf8.count; units += scalar.value > 0xffff ? 2 : 1
    }
    return bytes == byteColumn ? units : nil
}
struct WorkspaceAnalysisScope { var files: [FileNode]; var generated: Int; var unclassified: Int }
func workspaceAnalysisScope(_ nodes: [FileNode]) -> WorkspaceAnalysisScope {
    var files: [FileNode] = [], seen = Set<String>(), generated = 0, unclassified = 0
    func visit(_ nodes: [FileNode]) { for file in nodes {
        if file.dir { visit(file.children ?? []); continue }
        guard seen.insert(file.path).inserted else { continue }
        if file.generated_by != nil { generated += 1 } else if let language = file.language, !language.isEmpty { files.append(file) } else { unclassified += 1 }
    } }
    visit(nodes); files.sort { $0.path < $1.path }
    return WorkspaceAnalysisScope(files:files,generated:generated,unclassified:unclassified)
}
