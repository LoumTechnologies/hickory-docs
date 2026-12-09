<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Move tab identities through a binary split tree

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

Edge drops classify normalized pane coordinates using the outer twenty percent; left/right own corners, and the middle is not a split target. Docking validates the source, target and fresh IDs before removing a tab, then creates one equal split in the requested orientation. Existing buffers stay outside the layout. After a successful close, move or dock, remove empty groups and promote their surviving sibling. Keep survivor identities and split ratios, and retain one empty leaf only if every tab is closed. Explicit Split creates a temporary empty destination until the next tab operation. Collapse after insertion, so moving within one group cannot delete its destination.

Source tab addresses distinguish literal reserved filenames from utility panes. Existing ambiguous persisted utility addresses remain utilities; opening the actual source creates a separate encoded address. This boundary does not rename buffers or recreate editors.
To open a tab beside its source, follow the requested edge to the nearest split
that crosses it. Project the center of the source edge into the neighboring
branch so a subdivided neighbor resolves to the aligned leaf. If the source
has no neighbor on that edge, insert a split around its leaf and keep the
original group ID. Move an existing tab in the same transaction and retire
only its former group if it becomes empty.

A layout contains only identities and proportions. Text, selection and undo do not belong to the tree. A leaf is a tab group; a branch divides its available rectangle.

<ui:copy id="simple-f98ffc6999-0">
// Utility names are legacy layout addresses, never file identities. NUL cannot
// occur in a workspace path; encode only collisions to preserve ordinary routes.
export const isAgentTab = (tab: string) => tab === 'agent' || tab.startsWith('\0agent:');
export type SourceTabIdentity = {kind:'utility';name:'files'|'agent'|'agent-history'|'terminal'|'debug-terminal'|'commit'} | {kind:'source';key:string};
const SOURCE_TAB_PREFIX='\0source:';
export function sourceTab(key:string):string {return ['files','agent','agent-history','terminal','debug-terminal','commit'].includes(key)||key.startsWith('\0')?SOURCE_TAB_PREFIX+JSON.stringify(key):key;}
export function tabIdentity(address:string):SourceTabIdentity {
 if(address.startsWith(SOURCE_TAB_PREFIX)){try{const key:unknown=JSON.parse(address.slice(SOURCE_TAB_PREFIX.length));if(typeof key==='string'&&sourceTab(key)===address)return {kind:'source',key};}catch{} }
 if(isAgentTab(address))return {kind:'utility',name:'agent'};
 return address==='files'||address==='agent'||address==='agent-history'||address==='terminal'||address==='debug-terminal'||address==='commit'?{kind:'utility',name:address}:{kind:'source',key:address};
}
export type Edge = "left" | "right" | "top" | "bottom";
export function dropEdge(x: number, y: number): Edge | null {
  if (!Number.isFinite(x) || !Number.isFinite(y) || x < 0 || x > 1 || y < 0 || y > 1) return null;
  return x < .2 ? "left" : x > .8 ? "right" : y < .2 ? "top" : y > .8 ? "bottom" : null;
}
export type Axis = "horizontal" | "vertical";
export interface Group { id: string; tabs: string[]; active: string | null }
export type Layout = Group | { id: string; axis: Axis; ratio: number; first: Layout; second: Layout };
export const isGroup = (node: Layout): node is Group => "tabs" in node;
export const groups = (node: Layout): Group[] => isGroup(node) ? [node] : [...groups(node.first), ...groups(node.second)];
export function initialLayout(withHistory = false): Layout {
  return { id: "root", axis: "horizontal", ratio: .22,
    first: { id: "files-group", tabs: withHistory ? ["files", "agent-history"] : ["files"], active: "files" },
    second: { id: "document-group", tabs: [], active: null } };
}
export function update(node: Layout, id: string, transform: (node: Layout) => Layout): Layout {
  if (node.id === id) return transform(node);
  return isGroup(node) ? node : { ...node, first: update(node.first, id, transform), second: update(node.second, id, transform) };
}
export function activate(node: Layout, group: string, tab: string): Layout {
  return update(node, group, leaf => isGroup(leaf) ? { ...leaf, tabs: leaf.tabs.includes(tab) ? leaf.tabs : [...leaf.tabs, tab], active: tab } : leaf);
}
</ui:copy>

A drop on a tab inserts before that identity; a drop on unused strip space appends. Validate the destination and anchor before removing anything, so an obsolete drop cannot lose a tab. Resolve the insertion position after removal to avoid shifting a forward move by one. Dropping on itself is a no-op. Moving a tab removes its old membership before inserting it at the target. After the full move, empty groups disappear and their siblings expand. Split operations wrap a leaf and preserve its existing identity.

<ui:copy id="simple-f98ffc6999-1">
// Remove first, insert next, and collapse only after the complete operation.
// Otherwise a same-pane reorder could delete its own destination.
function collapse(node: Layout, vacated?: string): Layout {
  function live(tree: Layout): Layout | null {
    if (isGroup(tree)) return tree.tabs.length || (vacated !== undefined && tree.id !== vacated) ? tree : null;
    const first = live(tree.first), second = live(tree.second);
    return first && second ? { ...tree, first, second } : first ?? second;
  }
  return live(node) ?? { id: node.id, tabs: [], active: null };
}
export function remove(node: Layout, tab: string): Layout {
  return groups(node).some(group => group.tabs.includes(tab)) ? (tab !== "files" && groups(node).some(group => group.tabs.includes("files")) && groups(node).filter(group => !group.tabs.includes("files")).every(group => group.tabs.every(value => value === tab)) ? detach(node, tab) : collapse(detach(node, tab))) : node;
}
function detach(node: Layout, tab: string): Layout {
  if (!isGroup(node)) return { ...node, first: detach(node.first, tab), second: detach(node.second, tab) };
  const tabs = node.tabs.filter(value => value !== tab);
  return { ...node, tabs, active: node.active === tab ? tabs.at(-1) ?? null : node.active };
}
export function move(node: Layout, tab: string, target: string, before?: string): Layout {
  const destination = groups(node).find(group => group.id === target);
  if (!destination || !groups(node).some(group => group.tabs.includes(tab)) ||
      (before !== undefined && !destination.tabs.includes(before)) || before === tab) return node;
  return collapse(update(detach(node, tab), target, leaf => {
    if (!isGroup(leaf)) return leaf;
    const tabs = [...leaf.tabs];
    tabs.splice(before === undefined ? tabs.length : tabs.indexOf(before), 0, tab);
    return { ...leaf, tabs, active: tab };
  }));
}
export function dock(node: Layout, tab: string, target: string, edge: Edge, newId: string): Layout {
  const ids = (tree: Layout): string[] => isGroup(tree) ? [tree.id] : [tree.id, ...ids(tree.first), ...ids(tree.second)];
  const existing = ids(node);
  if (!["left", "right", "top", "bottom"].includes(edge) || !groups(node).some(group => group.id === target) ||
      !groups(node).some(group => group.tabs.includes(tab)) || !newId || existing.includes(newId) || existing.includes(`split-${newId}`)) return node;
  return collapse(update(detach(node, tab), target, retained => {
    const added: Group = { id: newId, tabs: [tab], active: tab };
    const leading = edge === "left" || edge === "top";
    return { id: `split-${newId}`, axis: edge === "left" || edge === "right" ? "horizontal" : "vertical", ratio: .5,
      first: leading ? added : retained, second: leading ? retained : added };
  }));
}
export function openAdjacent(node: Layout, tab: string, anchor: string, edge: Edge, newId: string): { layout: Layout; group: string } | undefined {
  const axis = edge === "left" || edge === "right" ? "horizontal" : "vertical";
  const leading = edge === "left" || edge === "top";
  const leaves = groups(node);
  const origin = leaves.find(group => group.id === anchor);
  if (!origin || origin.tabs.includes(tab)) return;

  function atEdge(tree: Layout, point: number): Group {
    if (isGroup(tree)) return tree;
    if (tree.axis === axis) return atEdge(leading ? tree.second : tree.first, point);
    return point < tree.ratio
      ? atEdge(tree.first, point / tree.ratio)
      : atEdge(tree.second, (point - tree.ratio) / (1 - tree.ratio));
  }
  function neighbor(tree: Layout): number | Group | undefined {
    if (isGroup(tree)) return tree.id === anchor ? .5 : undefined;
    const first = neighbor(tree.first);
    const found = first ?? neighbor(tree.second);
    if (typeof found !== "number") return found;
    if (tree.axis !== axis) return first !== undefined ? found * tree.ratio : tree.ratio + found * (1 - tree.ratio);
    if ((first === undefined) === leading) return atEdge(leading ? tree.first : tree.second, found);
    return found;
  }

  const adjacent = neighbor(node);
  const reuse = typeof adjacent === "object";
  const destination = reuse ? adjacent.id : newId;
  const previous = leaves.find(group => group.tabs.includes(tab));
  if (reuse && previous?.id === destination) return { layout: activate(node, destination, tab), group: destination };
  const splitId = "split-" + newId;
  function containsId(tree: Layout, id: string): boolean {
    return tree.id === id || !isGroup(tree) && (containsId(tree.first, id) || containsId(tree.second, id));
  }
  if (!reuse && (!newId || containsId(node, newId) || containsId(node, splitId))) return;

  const detached = previous ? detach(node, tab) : node;
  const placed = reuse ? activate(detached, destination, tab) : update(detached, anchor, retained => {
    const added: Group = { id: newId, tabs: [tab], active: tab };
    return { id: splitId, axis, ratio: .5, first: leading ? added : retained, second: leading ? retained : added };
  });
  return { layout: previous?.tabs.length === 1 ? collapse(placed, previous.id) : placed, group: destination };
}

export function split(node: Layout, id: string, axis: Axis, newId: string): Layout {
  return update(node, id, leaf => isGroup(leaf) ? { id: `split-${newId}`, axis, ratio: .5,
    first: leaf, second: { id: newId, tabs: [], active: null } } : leaf);
}
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="apps/web/src/simple/layout.ts"><ui:paste select="#simple-f98ffc6999-0"/><ui:paste select="#simple-f98ffc6999-1"/></ui:file>

</ui:doc>
