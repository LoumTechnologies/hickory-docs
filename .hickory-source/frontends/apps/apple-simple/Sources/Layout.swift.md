<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Give Swift the same split and tab operations as the browser

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

The tree stores tab identities, never text views. Branches have two child identities and a clamped proportion. A temporary empty leaf supports the explicit Split command. After a successful close, move or dock, empty leaves disappear and siblings fill their rectangle; if no tabs remain, one empty root stays available.

Docking first validates a live source/target, direction and fresh node identities. Only then do we remove the tab and wrap the remaining destination in an equal split. Left/top put the new group first; right/bottom put it second. The outer twenty percent is a target, with horizontal edges owning corners. Collapse only after insertion, so a same-pane move does not destroy its destination. The root identity follows its surviving child, while editor and group identities remain stable.

Drops use a destination tab identity as an optional insertion anchor. Validate it before removing the source; compute its index afterward, so forward and backward moves use the same rule. An absent anchor appends, while a self-drop leaves selection unchanged. This only changes layout membership, never document buffers.

Resource publication remaps all open addresses simultaneously against the old tree. Swaps retain their original tab order and active source; deleted sources use an internal retained-buffer address. Reject collisions before adopting any buffer. Keep every branch, ratio and empty leaf unchanged so publication cannot collapse panes or move code.

To open a tab beside its source, follow the requested edge to the nearest split
that crosses it. Project the center of the source edge into the neighboring
branch so a subdivided neighbor resolves to the aligned leaf. If the source
has no neighbor on that edge, insert a split around its leaf and keep the
original group ID. Move an existing tab in the same transaction and retire
only its former group if it becomes empty.

<ui:copy id="simple-bcf63acd46-0">
import Foundation

func dropEdge(_ x: Double, _ y: Double) -> String? {
    guard x.isFinite, y.isFinite, (0...1).contains(x), (0...1).contains(y) else { return nil }
    return x < 0.2 ? "left" : x > 0.8 ? "right" : y < 0.2 ? "top" : y > 0.8 ? "bottom" : nil
}
struct PaneNode: Identifiable, Equatable, Codable {
    var id: String
    var tabs: [String] = []
    var active: String? = nil
    var axis: String? = nil
    var first: String? = nil
    var second: String? = nil
    var ratio: Double = 0.5
    static func ==(a:Self,b:Self)->Bool {a.id==b.id&&a.tabs.map(NativeSourceKey.init)==b.tabs.map(NativeSourceKey.init)&&a.active.map(NativeSourceKey.init)==b.active.map(NativeSourceKey.init)&&a.axis==b.axis&&a.first==b.first&&a.second==b.second&&a.ratio==b.ratio}
}
struct PaneLayout: Codable {
    var rootID = "root"
    var nodes: [String: PaneNode] = [
        "root": PaneNode(id: "root", axis: "horizontal", first: "files-group", second: "document-group", ratio: 0.22),
        "files-group": PaneNode(id: "files-group", tabs: ["files"], active: "files"),
        "document-group": PaneNode(id: "document-group")
    ]
    static func workspaceDefault() -> PaneLayout {
        var layout = PaneLayout()
        layout.nodes["files-group"]?.tabs.append(NativeUtilityTab.agentHistory.rawValue)
        return layout
    }
    func groups(_ id: String? = nil) -> [PaneNode] {
        guard let node = nodes[id ?? rootID] else { return [] }
        if let first = node.first, let second = node.second { return groups(first) + groups(second) }
        return [node]
    }
    // Resolve the complete transition against the original namespace, so swaps
    // cannot consume a destination already renamed by an earlier route.
    func remappingTabs(_ addresses: [Data:String]) throws -> PaneLayout {
        var next = self
        var used = Set<Data>()
        for group in groups() {
            var node = group
            node.tabs = group.tabs.map { NativeTabIdentity(address:addresses[Data($0.utf8)] ?? $0).address }
            guard node.tabs.allSatisfy({ used.insert(Data($0.utf8)).inserted }) else {
                throw NSError(domain:"PaneLayout",code:1,userInfo:[NSLocalizedDescriptionKey:"A destination tab already exists. Preserve editors and inspect recovery."])
            }
            node.active = group.active.map { NativeTabIdentity(address:addresses[Data($0.utf8)] ?? $0).address }
            next.nodes[group.id] = node
        }
        return next
    }
    mutating func activateSource(_ path:String,in group:String){activate(nativeSourceTab(path),in:group)}
    mutating func activateUtility(_ utility:NativeUtilityTab,in group:String){activate(utility.rawValue,in:group)}
    mutating func activate(_ address: String, in group: String) {
        let tab=NativeTabIdentity(address:address).address
        guard var node = nodes[group], node.axis == nil else { return }
        if !node.tabs.containsTab(tab) { node.tabs.append(tab) }
        node.active = tab; nodes[group] = node
    }
    // Preserve node identities when a sibling takes over the freed rectangle.
    // Sweep unreachable nodes too, so retired drop targets cannot be reused.
    private mutating func collapse(vacated: String? = nil) {
        func live(_ id: String) -> String? {
            guard let node = nodes[id] else { return nil }
            guard let first = node.first, let second = node.second else { return node.tabs.isEmpty && (vacated == nil || vacated == id) ? nil : id }
            let a = live(first), b = live(second)
            if let a, let b { nodes[id]?.first = a; nodes[id]?.second = b; return id }
            return a ?? b
        }
        if let surviving = live(rootID) { rootID = surviving }
        else { nodes[rootID] = PaneNode(id: rootID) }
        var kept: [String: PaneNode] = [:]
        func retain(_ id: String) {
            guard let node = nodes[id] else { return }
            kept[id] = node
            if let a = node.first, let b = node.second { retain(a); retain(b) }
        }
        retain(rootID); nodes = kept
    }
    mutating func remove(_ tab: String) {
        guard groups().contains(where: { $0.tabs.containsTab(tab) }) else { return }
        let keepDocument = tab != "files" && groups().contains { $0.tabs.containsTab("files") } && groups().filter { !$0.tabs.containsTab("files") }.allSatisfy { $0.tabs.allSatisfy { exactUTF8($0,tab) } }
        detach(tab); if !keepDocument { collapse() }
    }
    private mutating func detach(_ tab: String) {
        for group in groups() where group.tabs.containsTab(tab) {
            var changed = group
            changed.tabs.removeAll { exactUTF8($0,tab) }
            if exactUTF8(changed.active,tab) { changed.active = changed.tabs.last }
            nodes[group.id] = changed
        }
    }
</ui:copy>

Validate a move before removing membership. Splitting replaces the leaf position with a branch and moves its content to a new leaf; document identity is unchanged.

<ui:copy id="simple-bcf63acd46-1">
    mutating func move(_ tab: String, to target: String, before: String? = nil) {
        guard let destination = groups().first(where: { $0.id == target }),
              groups().contains(where: { $0.tabs.containsTab(tab) }),
              before == nil || destination.tabs.containsTab(before!), !exactUTF8(before,tab) else { return }
        detach(tab)
        guard var node = nodes[target] else { return }
        let index = before.flatMap { node.tabs.firstTabIndex($0) } ?? node.tabs.count
        node.tabs.insert(tab, at: index); node.active = tab; nodes[target] = node
        collapse()
    }
    @discardableResult mutating func dock(_ tab: String, to target: String, edge: String, newID: String) -> String? {
        let retained = "retained-" + newID
        guard ["left", "right", "top", "bottom"].contains(edge), !newID.isEmpty,
              nodes[newID] == nil, nodes[retained] == nil,
              groups().contains(where: { $0.id == target }), groups().contains(where: { $0.tabs.containsTab(tab) }) else { return nil }
        detach(tab)
        var old = nodes[target]!; old.id = retained; nodes[retained] = old
        nodes[newID] = PaneNode(id: newID, tabs: [tab], active: tab)
        let leading = edge == "left" || edge == "top"
        nodes[target] = PaneNode(id: target, axis: edge == "left" || edge == "right" ? "horizontal" : "vertical",
                                 first: leading ? newID : retained, second: leading ? retained : newID)
        collapse()
        return newID
    }
    @discardableResult mutating func openAdjacent(_ tab: String, to anchor: String, edge: String, newID: String) -> String? {
        guard ["left", "right", "top", "bottom"].contains(edge),
              let origin = nodes[anchor], origin.axis == nil, !origin.tabs.containsTab(tab) else { return nil }
        let axis = edge == "left" || edge == "right" ? "horizontal" : "vertical"
        let leading = edge == "left" || edge == "top"

        func atEdge(_ id: String, _ point: Double) -> String {
            guard let node = nodes[id], let first = node.first, let second = node.second else { return id }
            if node.axis == axis { return atEdge(leading ? second : first, point) }
            return point < node.ratio ? atEdge(first, point / node.ratio)
                : atEdge(second, (point - node.ratio) / (1 - node.ratio))
        }
        enum Search { case point(Double), neighbor(String) }
        func search(_ id: String) -> Search? {
            if id == anchor { return .point(0.5) }
            guard let node = nodes[id], let first = node.first, let second = node.second else { return nil }
            let fromFirst = search(first)
            let found = fromFirst ?? search(second)
            guard case let .point(point) = found else { return found }
            if node.axis != axis {
                return .point(fromFirst != nil ? point * node.ratio : node.ratio + point * (1 - node.ratio))
            }
            return (fromFirst == nil) == leading ? .neighbor(atEdge(leading ? first : second, point)) : found
        }

        guard let found = search(rootID) else { return nil }
        let previous = groups().first { $0.tabs.containsTab(tab) }
        let destination: String
        switch found {
        case .neighbor(let id):
            destination = id
            if previous?.id == id { activate(tab, in: id); return id }
        case .point:
            let splitID = "split-" + newID
            guard !newID.isEmpty, nodes[newID] == nil, nodes[splitID] == nil else { return nil }
            let parent = nodes.values.first { $0.first == anchor || $0.second == anchor }
            nodes[newID] = PaneNode(id: newID)
            nodes[splitID] = PaneNode(id: splitID, axis: axis,
                first: leading ? newID : anchor, second: leading ? anchor : newID)
            if let parent {
                if parent.first == anchor { nodes[parent.id]?.first = splitID }
                else { nodes[parent.id]?.second = splitID }
            } else { rootID = splitID }
            destination = newID
        }
        detach(tab)
        activate(tab, in: destination)
        if let previous, previous.tabs.count == 1 { collapse(vacated: previous.id) }
        return destination
    }

    mutating func split(_ group: String, axis: String, newID: String) -> String? {
        guard var old = nodes[group], old.axis == nil else { return nil }
        let retained = "retained-" + newID
        old.id = retained
        nodes[retained] = old
        nodes[newID] = PaneNode(id: newID)
        nodes[group] = PaneNode(id: group, axis: axis, first: retained, second: newID)
        return retained
    }
    mutating func resize(_ id: String, ratio: Double) {
        guard ratio.isFinite, nodes[id]?.axis != nil else { return }
        nodes[id]?.ratio = min(0.9, max(0.1, ratio))
    }
}
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="apps/apple-simple/Sources/Layout.swift"><ui:paste select="#simple-bcf63acd46-0"/><ui:paste select="#simple-bcf63acd46-1"/></ui:file>

</ui:doc>
