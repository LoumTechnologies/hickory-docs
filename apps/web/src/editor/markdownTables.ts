import { markdownLanguage } from "@codemirror/lang-markdown";
import { proseCodeFences, verbatimRanges, type HickBlock, type HickDocStructure } from "./hickDoc";

/** Presentation blocks only: Markdown tables never become language elements. */
export function markdownTableBlocks(structure: HickDocStructure, text: string): HickBlock[] {
  const excluded = [...verbatimRanges(structure.blocks),
    ...proseCodeFences(structure, text).map(f => [f.from, f.to]),
    ...structure.tags.map(t => [t.from, t.to])];
  // Keep offsets while removing non-prose from Markdown's view. In particular,
  // hick tags must not turn their prose children into an HTML block.
  const chars = text.split("");
  for (const [from, to] of excluded) {
    for (let i = from; i < to; i++) if (chars[i] !== "\n" && chars[i] !== "\r") chars[i] = " ";
  }
  const removed: number[] = [];
  const parserText = chars.join("").replace(/\r\n/g, (_, offset: number) => {
    removed.push(offset - removed.length);
    return "\n";
  });
  const authored = (offset: number) => {
    let low = 0, high = removed.length;
    while (low < high) {
      const mid = Math.floor((low + high) / 2);
      if (removed[mid] < offset) low = mid + 1;
      else high = mid;
    }
    return offset + low;
  };
  const result: HickBlock[] = [];
  markdownLanguage.parser.parse(parserText).iterate({
    enter(node) {
      if (node.name !== "Table" || node.node.parent?.name !== "Document") return;
      let from = authored(node.from);
      const to = authored(node.to);
      // Include only an immediately adjacent format comment in the table edit.
      const before = text.slice(0, from);
      const metadata = /(?:^|\n)(<!-- hickory-table-formats: [^\r\n]* -->\r?\n)$/.exec(before);
      if (metadata) from -= metadata[1].length;
      const attrs = { format: "markdown" };
      result.push({ name: "markdown-table", from, to, contentFrom: from, contentTo: to, attrs,
        open: { name: "markdown-table", from, to: from, attrs, closing: false, selfClosing: false, attrNames: [] } });
      return false;
    },
  });
  return result;
}
