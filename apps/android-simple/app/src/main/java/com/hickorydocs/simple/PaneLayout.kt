package com.hickorydocs.simple

sealed interface SourceTabIdentity {
 data class Utility(val name:String):SourceTabIdentity
 data class Source(val path:String):SourceTabIdentity
}
private const val SOURCE_TAB_PREFIX="\u0000source:"
fun sourceTab(path:String):String=if(path in listOf("files","agent","agent-history","terminal","debug-terminal","commit")||path.startsWith("\u0000"))SOURCE_TAB_PREFIX+path else path
fun tabIdentity(address:String):SourceTabIdentity=when {
 address.startsWith(SOURCE_TAB_PREFIX)->SourceTabIdentity.Source(address.removePrefix(SOURCE_TAB_PREFIX))
 address.startsWith("\u0000agent:")->SourceTabIdentity.Utility("agent")
 address in listOf("files","agent","agent-history","terminal","debug-terminal","commit")->SourceTabIdentity.Utility(address)
 else->SourceTabIdentity.Source(address)
}

fun dropEdge(x: Double, y: Double): String? {
    if (!x.isFinite() || !y.isFinite() || x !in 0.0..1.0 || y !in 0.0..1.0) return null
    return if (x < .2) "left" else if (x > .8) "right" else if (y < .2) "top" else if (y > .8) "bottom" else null
}
data class PaneNode(
    val id: String, val tabs: List<String> = emptyList(), val active: String? = null,
    val axis: String? = null, val first: String? = null, val second: String? = null, val ratio: Double = 0.5
)
data class PaneLayout(val rootID: String = "root", val nodes: Map<String, PaneNode> = mapOf(
    "root" to PaneNode("root", axis = "horizontal", first = "files-group", second = "document-group", ratio = 0.22),
    "files-group" to PaneNode("files-group", tabs = listOf("files"), active = "files"),
    "document-group" to PaneNode("document-group")
)) {
    companion object {
        fun workspaceDefault(): PaneLayout {
            val layout = PaneLayout()
            val sidebar = layout.nodes.getValue("files-group")
            return layout.copy(nodes = layout.nodes + (sidebar.id to sidebar.copy(tabs = sidebar.tabs + "agent-history")))
        }
    }
    fun groups(id: String = rootID): List<PaneNode> {
        val node = nodes[id] ?: return emptyList()
        return if (node.first != null && node.second != null) groups(node.first) + groups(node.second) else listOf(node)
    }
    fun activate(tab: String, group: String): PaneLayout {
        val node = nodes[group] ?: return this
        if (node.axis != null) return this
        return copy(nodes = nodes + (group to node.copy(tabs = if (tab in node.tabs) node.tabs else node.tabs + tab, active = tab)))
    }
    // Compact after insertion, never between detach and insert: the destination
    // may be the source itself. Keep the survivor's identity and ratio.
    private fun collapse(vacated: String? = null): PaneLayout {
        val kept = mutableMapOf<String, PaneNode>()
        fun live(id: String): String? {
            val node = nodes.getValue(id)
            if (node.first == null || node.second == null) {
                if (node.tabs.isEmpty() && (vacated == null || vacated == id)) return null
                kept[id] = node; return id
            }
            val a = live(node.first); val b = live(node.second)
            if (a != null && b != null) { kept[id] = node.copy(first = a, second = b); return id }
            return a ?: b
        }
        val root = live(rootID) ?: rootID.also { kept[it] = PaneNode(it) }
        return copy(rootID = root, nodes = kept)
    }
    fun remove(tab: String): PaneLayout = if (groups().any { tab in it.tabs }) detach(tab).let { removed -> if (tab != "files" && groups().any { "files" in it.tabs } && groups().filter { "files" !in it.tabs }.all { group -> group.tabs.all { it == tab } }) removed else removed.collapse() } else this
    private fun detach(tab: String): PaneLayout = copy(nodes = nodes.mapValues { (_, node) ->
        val tabs = node.tabs.filter { it != tab }
        node.copy(tabs = tabs, active = if (node.active == tab) tabs.lastOrNull() else node.active)
    })
    fun move(tab: String, target: String, before: String? = null): PaneLayout {
        val destination = groups().find { it.id == target } ?: return this
        if (groups().none { tab in it.tabs } || (before != null && before !in destination.tabs) || before == tab) return this
        val removed = detach(tab)
        val node = removed.nodes.getValue(target)
        val tabs = node.tabs.toMutableList()
        tabs.add(if (before == null) tabs.size else tabs.indexOf(before), tab)
        return removed.copy(nodes = removed.nodes + (target to node.copy(tabs = tabs, active = tab))).collapse()
    }
    fun dock(tab: String, target: String, edge: String, newID: String): PaneLayout {
        val retained = "retained-$newID"
        if (edge !in listOf("left", "right", "top", "bottom") || newID.isEmpty() || newID in nodes || retained in nodes ||
            groups().none { it.id == target } || groups().none { tab in it.tabs }) return this
        val removed = detach(tab)
        val old = removed.nodes.getValue(target)
        val leading = edge == "left" || edge == "top"
        return removed.copy(nodes = removed.nodes + mapOf(
            retained to old.copy(id = retained), newID to PaneNode(newID, tabs = listOf(tab), active = tab),
            target to PaneNode(target, axis = if (edge == "left" || edge == "right") "horizontal" else "vertical",
                first = if (leading) newID else retained, second = if (leading) retained else newID)
        )).collapse()
    }
    private sealed interface EdgeSearch {
        data class Point(val position: Double) : EdgeSearch
        data class Neighbor(val id: String) : EdgeSearch
    }

    fun openAdjacent(tab: String, anchor: String, edge: String, newID: String): Pair<PaneLayout, String>? {
        val origin = nodes[anchor] ?: return null
        if (edge !in listOf("left", "right", "top", "bottom") || origin.axis != null || tab in origin.tabs) return null
        val axis = if (edge == "left" || edge == "right") "horizontal" else "vertical"
        val leading = edge == "left" || edge == "top"

        fun atEdge(id: String, point: Double): String {
            val node = nodes.getValue(id)
            val first = node.first ?: return id
            val second = node.second ?: return id
            if (node.axis == axis) return atEdge(if (leading) second else first, point)
            return if (point < node.ratio) atEdge(first, point / node.ratio)
                else atEdge(second, (point - node.ratio) / (1 - node.ratio))
        }
        fun search(id: String): EdgeSearch? {
            if (id == anchor) return EdgeSearch.Point(0.5)
            val node = nodes.getValue(id)
            val first = node.first ?: return null
            val second = node.second ?: return null
            val fromFirst = search(first)
            val found = fromFirst ?: search(second)
            if (found !is EdgeSearch.Point) return found
            val point = found.position
            if (node.axis != axis) return EdgeSearch.Point(
                if (fromFirst != null) point * node.ratio else node.ratio + point * (1 - node.ratio)
            )
            return if ((fromFirst == null) == leading) EdgeSearch.Neighbor(atEdge(if (leading) first else second, point))
                else found
        }

        val previous = groups().firstOrNull { tab in it.tabs }
        val found = search(rootID) ?: return null
        val destination = if (found is EdgeSearch.Neighbor) found.id else newID
        if (found is EdgeSearch.Neighbor && previous?.id == destination) return activate(tab, destination) to destination
        val prepared = if (found is EdgeSearch.Neighbor) this else {
            val splitID = "split-$newID"
            if (newID.isEmpty() || newID in nodes || splitID in nodes) return null
            val parent = nodes.values.firstOrNull { it.first == anchor || it.second == anchor }
            val split = PaneNode(splitID, axis = axis, first = if (leading) newID else anchor,
                second = if (leading) anchor else newID)
            val inserted = nodes + mapOf(splitID to split, newID to PaneNode(newID))
            if (parent == null) copy(rootID = splitID, nodes = inserted)
            else {
                val updated = if (parent.first == anchor) parent.copy(first = splitID) else parent.copy(second = splitID)
                copy(nodes = inserted + (parent.id to updated))
            }
        }
        val placed = prepared.detach(tab).activate(tab, destination)
        return (if (previous?.tabs?.size == 1) placed.collapse(previous.id) else placed) to destination
    }

    fun split(group: String, axis: String, newID: String): PaneLayout {
        val node = nodes[group] ?: return this
        if (node.axis != null) return this
        val retained = "retained-$newID"
        return copy(nodes = nodes + mapOf(
            retained to node.copy(id = retained), newID to PaneNode(newID),
            group to PaneNode(group, axis = axis, first = retained, second = newID)
        ))
    }
    fun resize(id: String, ratio: Double): PaneLayout {
        val node = nodes[id] ?: return this
        if (node.axis == null || !ratio.isFinite()) return this
        return copy(nodes = nodes + (id to node.copy(ratio = ratio.coerceIn(0.1, 0.9))))
    }
}
