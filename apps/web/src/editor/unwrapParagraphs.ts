import { markdownLanguage } from "@codemirror/lang-markdown";
import { isolateHistory } from "@codemirror/commands";
import { Transaction, type ChangeSpec, type Extension } from "@codemirror/state";
import { ViewPlugin, type EditorView, type ViewUpdate } from "@codemirror/view";
import { loadUnwrapParagraphs } from "../lib/unwrapParagraphs";
import { parseHickDoc, verbatimRanges } from "./hickDoc";
import { isFileReferenceLine } from "../lib/mdLinks";

/** Join Markdown soft breaks in prose leaves, including lists and quotes. Hickory's own
 * parser supplies the byte-preserving payload and tag boundaries. */
export function paragraphUnwrapChanges(source: string): ChangeSpec[] {
  const structure = parseHickDoc(source);
  const excluded = [
    ...verbatimRanges(structure.blocks),
    ...structure.tags.map((tag) => [tag.from, tag.to] as [number, number]),
  ];
  // YAML is data, including folded/literal scalars that look like prose.
  const frontmatter = /^(?:\uFEFF)?---[ \t]*\n/.exec(source);
  if (frontmatter) {
    const close = /^(?:---|\.\.\.)[ \t]*(?:\n|$)/m.exec(source.slice(frontmatter[0].length));
    excluded.push([0, close ? frontmatter[0].length + close.index + close[0].length : source.length]);
  }
  // Blank masked regions keep offsets stable and make container tag lines
  // paragraph boundaries, allowing prose inside <hick:doc> to be parsed.
  const chars = source.split("");
  for (const [from, to] of excluded) {
    for (let i = from; i < to; i++) if (chars[i] !== "\n") chars[i] = " ";
  }
  const changes: ChangeSpec[] = [];
  const tree = markdownLanguage.parser.parse(chars.join(""));
  const quoteMarks = new Set<number>();
  const headingUnderlines = new Set<number>();
  tree.iterate({ enter(node) {
    if (node.name === "QuoteMark") quoteMarks.add(node.from);
    if (node.name === "HeaderMark") headingUnderlines.add(source.lastIndexOf("\n", node.from));
  } });
  tree.iterate({
    enter(node) {
      if (!["Paragraph", "Task", "SetextHeading1", "SetextHeading2"].includes(node.name)) return;
      if (excluded.some(([from, to]) => from < node.to && to > node.from)) return false;
      const paragraph = source.slice(node.from, node.to);
      // Multi-line inline code, links and HTML can depend on their bytes.
      let sensitive = false;
      node.node.toTree().iterate({
        enter(child) {
          if (["InlineCode", "Link", "Image", "HTMLTag"].includes(child.name) &&
              paragraph.slice(child.from, child.to).includes("\n")) sensitive = true;
        },
      });
      if (sensitive || paragraph.includes("$$")) return false;
      const includeLines = new Set<number>();
      let lineStart = node.from;
      for (const row of paragraph.split("\n")) {
        let content = lineStart;
        while (source[content] === " " || source[content] === "\t" || quoteMarks.has(content)) content++;
        if (isFileReferenceLine(source.slice(content, lineStart + row.length))) includeLines.add(lineStart);
        lineStart += row.length + 1;
      }
      let beforeStart = node.from;
      for (const match of paragraph.matchAll(/\n[ \t]*/g)) {
        const nextStart = node.from + match.index + 1;
        const includeBoundary = includeLines.has(beforeStart) || includeLines.has(nextStart);
        beforeStart = nextStart;
        if (includeBoundary) continue;
        const before = paragraph.slice(0, match.index);
        // Two trailing spaces or an odd run of backslashes is an explicit
        // Markdown hard break, and must keep its newline.
        const slashes = /\\+$/.exec(before)?.[0].length ?? 0;
        if (/ {2,}$/.test(before) || slashes % 2 === 1 ||
            headingUnderlines.has(node.from + match.index)) continue;
        let to = node.from + match.index + match[0].length;
        // Only consume parser-confirmed quote prefixes, including nested quotes.
        while (quoteMarks.has(to)) {
          to++;
          while (source[to] === " " || source[to] === "\t") to++;
        }
        changes.push({ from: node.from + match.index, to, insert: " " });
      }
      return false;
    },
  });
  return changes;
}

/** Open/sync and paste reflow prose; typing Enter and Undo remain literal.
 * Dispatch after the update so CRDT writes and selection mapping use the
 * normal editor path, and the formatting is a separate undoable act. */
export function unwrapParagraphs({ onOpen = true }: { onOpen?: boolean } = {}): Extension {
  return ViewPlugin.fromClass(class {
    private pending = false;
    private destroyed = false;
    private activated = onOpen;
    private shouldRun = onOpen;
    constructor(private view: EditorView) { if (onOpen) this.schedule(); }
    update(update: ViewUpdate) {
      if (!update.docChanged) return;
      // A seeded Untitled introduction is clean until the person edits it.
      // Its initial CRDT sync must not count as that first edit either.
      if (!this.activated) {
        if (!update.transactions.some((tr) => tr.annotation(Transaction.userEvent) !== undefined)) return;
        this.activated = true;
      }
      this.shouldRun = update.transactions.every((tr) =>
        tr.annotation(Transaction.userEvent) === undefined ||
        tr.isUserEvent("input.paste") || tr.isUserEvent("input.drop"),
      );
      if (this.shouldRun) this.schedule();
    }
    private schedule() {
      if (this.pending) return;
      this.pending = true;
      queueMicrotask(() => {
        this.pending = false;
        if (this.destroyed || !this.shouldRun || this.view.state.readOnly || !loadUnwrapParagraphs()) return;
        const changes = paragraphUnwrapChanges(this.view.state.doc.toString());
        if (changes.length) this.view.dispatch({
          changes,
          annotations: [Transaction.userEvent.of("input.unwrap"), isolateHistory.of("full")],
        });
      });
    }
    destroy() { this.destroyed = true; }
  });
}
