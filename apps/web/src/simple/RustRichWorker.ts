import { isFileReferenceLine } from "../lib/mdLinks";
import { parseHickDoc, proseCodeFences, proseFileReferences, verbatimRanges, type InlineMark } from "../editor/hickDoc";
import type { Span } from "../../examples/rust-editor/buffer";
import { loadHickLang } from "../editor/hickLang";
import { markdownTableBlocks } from "../editor/markdownTables";
import { mathSpans, type MathSpan } from "../lib/math";

export type RustEquation = MathSpan & { kind: "equation" };
export type RustTable = { kind: "table"; from: number; to: number; contentFrom: number; markdown: boolean; attrs: Record<string, string> };
export type RustDiagram = { kind: "diagram"; from: number; to: number; contentFrom: number; contentTo: number; renderer: string };
export type RustPatch = { kind: "patch"; id: string; from: number; to: number; contentFrom: number; contentTo: number };
export type RustRichItem = RustEquation | RustTable | RustDiagram | RustPatch;
export type RustMark = { from: number; to: number; contentFrom: number; contentTo: number; style: InlineMark["kind"] | "link"; href?: string };
type RustRichItems = { items: RustRichItem[]; marks: RustMark[] };
export type RustRichEntries = {
  starts: Uint32Array<ArrayBuffer>;
  offsets: Uint32Array<ArrayBuffer>;
  bytes: Uint8Array<ArrayBuffer>;
};
export type RustRichIndex = { items: RustRichEntries; inlines: RustRichEntries; marks: RustRichEntries };
export type RustRichReply = { kind: "opening"; index: RustRichIndex }
  | { kind: "index"; index: RustRichIndex }
  | { kind: "paragraphs"; paragraphs?: Span[] };

async function proseParagraphs(source: string, excluded: [number, number][]): Promise<Span[]> {
  if (!source.includes("\n")) return [];
  const { markdownLanguage } = await import("@codemirror/lang-markdown");
  const yaml = /^(?:\uFEFF)?---[ \t]*\r?\n/.exec(source);
  if (yaml) {
    const rest = source.slice(yaml[0].length);
    const close = /^(?:---|\.\.\.)[ \t]*(?:\r?\n|$)/m.exec(rest);
    excluded.push([0, close ? yaml[0].length + close.index + close[0].length : source.length]);
  }
  excluded.sort(([a], [b]) => a - b);
  let until = 0;
  const parts: string[] = [];
  for (const [start, end] of excluded) {
    if (end <= until) continue;
    if (start > until) parts.push(source.slice(until, start));
    parts.push(source.slice(Math.max(start, until), end).replace(/[^\r\n]/g, " "));
    until = end;
  }
  const reading = until ? parts.join("") + source.slice(until) : source;
  const paragraphs: Span[] = [];
  let exclusion = 0;
  markdownLanguage.parser.parse(reading).iterate({ enter(node) {
    if (node.name !== "Paragraph" || node.node.parent?.name !== "Document") return;
    if (source.lastIndexOf("\n", node.from - 1) + 1 !== node.from) return false;
    while (excluded[exclusion]?.[1] <= node.from) exclusion++;
    if (excluded[exclusion]?.[0] < node.to) return false;
    const tail = source.indexOf("\n", node.to);
    const physicalEnd = tail === -1 ? source.length : tail - Number(source[tail - 1] === "\r");
    if (/[^ \t]/.test(source.slice(node.to, physicalEnd))) return false;
    const paragraph = source.slice(node.from, physicalEnd);
    if (!paragraph.includes("\n")) return false;
    // A multiline code span or link carries authored structure across its newline.
    let sensitive = false;
    node.node.toTree().iterate({ enter(child) {
      if (["InlineCode", "Link", "Image", "HTMLTag"].includes(child.name)
        && paragraph.slice(child.from, child.to).includes("\n")) sensitive = true;
    } });
    if (sensitive) return false;
    let first = node.from, lines = 0, last = node.from;
    for (const match of paragraph.matchAll(/([^\r\n]*)(\r?\n|$)/g)) {
      if (!match[1] && !match[2]) break;
      const start = node.from + match.index;
      const end = start + match[1].length;
      if (isFileReferenceLine(match[1])) {
        if (lines > 1) paragraphs.push({ start: first, end: last });
        first = end + match[2].length;
        lines = 0;
        continue;
      }
      if (lines === 16 || end - first > 2048) {
        if (lines > 1) paragraphs.push({ start: first, end: last });
        first = start;
        lines = 0;
      }
      last = end;
      lines++;
      const hardBreak = / {2,}$/.test(match[1]) || (/\\+$/.exec(match[1])?.[0].length ?? 0) % 2 === 1;
      if (hardBreak) {
        if (lines > 1) paragraphs.push({ start: first, end: last });
        first = end + match[2].length;
        lines = 0;
      }
    }
    if (lines > 1) paragraphs.push({ start: first, end: last });
    return false;
  } });
  return paragraphs;
}

async function read(source: string, prose: boolean): Promise<{ index: RustRichItems; excluded: [number, number][] }> {
  if (!/[@|$`*_]|:(?:math|table|diagram|patch)\b/.test(source) && !(prose && source.includes("<") && source.includes(":"))) {
    return { index: { items: [], marks: [] }, excluded: [] };
  }
  await loadHickLang();
  const structure = parseHickDoc(source);
  const skip: [number, number][] = [
    ...verbatimRanges(structure.blocks),
    ...proseCodeFences(structure, source).map(fence => [fence.from, fence.to] as [number, number]),
    ...structure.inline.filter(mark => mark.kind === "code").map(mark => [mark.openFrom, mark.closeTo] as [number, number]),
  ];
  const spans: RustRichItem[] = [];
  let offset = 0;
  function readProse(end: number) {
    if (end <= offset) return;
    for (const span of mathSpans(source.slice(offset, end))) {
      spans.push({ ...span, kind: "equation", from: offset + span.from, to: offset + span.to });
    }
  }
  for (const [start, end] of skip.sort(([a], [b]) => a - b)) {
    readProse(start);
    offset = Math.max(offset, end);
  }
  readProse(source.length);
  for (const block of structure.blocks) {
    if (block.name === "math" && block.close) {
      spans.push({ kind: "equation", from: block.from, to: block.to, display: true, source: source.slice(block.contentFrom, block.contentTo) });
    } else if (block.name === "table" && block.close) {
      spans.push({ kind: "table", from: block.from, to: block.contentTo, contentFrom: block.contentFrom, markdown: false, attrs: block.attrs });
    } else if (block.name === "diagram" && block.close) {
      spans.push({ kind: "diagram", from: block.from, to: block.to, contentFrom: block.contentFrom, contentTo: block.contentTo,
        renderer: block.attrs.renderer ?? "mermaid" });
    } else if (block.name === "patch" && block.close && block.attrs.id) {
      spans.push({ kind: "patch", id: block.attrs.id, from: block.from, to: block.to,
        contentFrom: block.contentFrom, contentTo: block.contentTo });
    }
  }
  const markdownTables = source.includes("|") ? markdownTableBlocks(structure, source) : [];
  for (const block of markdownTables) {
    spans.push({ kind: "table", from: block.from, to: block.to, contentFrom: block.from, markdown: true, attrs: block.attrs });
  }
  const items = spans.sort((a, b) => a.from - b.from);
  const references = source.includes("@") ? proseFileReferences(source, skip) : [];
  const marks: RustMark[] = references.map(({ from, to, target }) =>
    ({ from, to, contentFrom: from, contentTo: to, style: "link", href: target }));
  let reference = 0;
  let item = 0;
  let coveredUntil = 0;
  for (const mark of structure.inline) {
    while (item < items.length && items[item].from < mark.closeTo) {
      coveredUntil = Math.max(coveredUntil, items[item++].to);
    }
    while (references[reference]?.to <= mark.openFrom) reference++;
    if (coveredUntil <= mark.openFrom && !(references[reference]?.from < mark.closeTo)) {
      marks.push({ from: mark.openFrom, to: mark.closeTo, contentFrom: mark.from, contentTo: mark.to, style: mark.kind });
    }
  }
  const excluded: [number, number][] = prose ? [
    ...verbatimRanges(structure.blocks), ...structure.tags.map(tag => [tag.from, tag.to] as [number, number]),
    ...items.filter(item => item.kind !== "equation" || item.display).map(item => [item.from, item.to] as [number, number]),
  ] : [];
  marks.sort((a, b) => a.from - b.from);
  return { index: { items, marks }, excluded };
}

function completeOpening(source: string): string {
  const limit = 32_768;
  if (source.length <= limit) return "";
  const head = source.slice(0, limit);
  if (/^(?:\uFEFF)?---[ \t]*\r?\n/.test(head)) return "";
  let complete = 0;
  let start = 0;
  for (let row = 0; row < 128; row++) {
    const newline = head.indexOf("\n", start);
    if (newline < 0) break;
    if (!head.slice(start, newline).trim()) complete = newline + 1;
    start = newline + 1;
  }
  return head.slice(0, complete);
}

const worker = self as unknown as {
  addEventListener(type: "message", listener: (event: MessageEvent<{ source: string; prose: boolean }>) => void): void;
  postMessage(reply: RustRichReply, transfer?: ArrayBuffer[]): void;
};

const richEncoder = new TextEncoder();

function encodeRustEntries(entries: readonly { from: number }[]): RustRichEntries {
  const starts = new Uint32Array(entries.length);
  const offsets = new Uint32Array(entries.length + 1);
  let bytes = new Uint8Array(Math.min(entries.length * 96, 1024 * 1024));
  let used = 0;
  for (let at = 0; at < entries.length;) {
    const first = at;
    const records: string[] = [];
    let units = 0;
    while (at < entries.length && units < 128 * 1024) {
      const entry = entries[at];
      const record = JSON.stringify(entry);
      starts[at++] = entry.from;
      records.push(record);
      units += record.length + 1;
    }
    const encoded = richEncoder.encode(records.join("\n") + "\n");
    const end = used + encoded.length;
    if (end > bytes.length) {
      const grown = new Uint8Array(Math.max(end, bytes.length * 2));
      grown.set(bytes);
      bytes = grown;
    }
    bytes.set(encoded, used);
    let next = 0;
    for (let row = first; row < at; row++) {
      next = encoded.indexOf(0x0a, next) + 1;
      offsets[row + 1] = used + next;
    }
    used = end;
  }
  return { starts, offsets, bytes: bytes.subarray(0, used) };
}

function publishRustIndex(kind: "opening" | "index", reading: RustRichItems) {
  const blocks: RustRichItem[] = [], inlineEquations: RustEquation[] = [];
  for (const item of reading.items) {
    if (item.kind === "equation" && !item.display) inlineEquations.push(item);
    else blocks.push(item);
  }
  const items = encodeRustEntries(blocks);
  const inlines = encodeRustEntries(inlineEquations);
  const marks = encodeRustEntries(reading.marks);
  worker.postMessage({ kind, index: { items, inlines, marks } }, [
    items.starts.buffer, items.offsets.buffer, items.bytes.buffer,
    inlines.starts.buffer, inlines.offsets.buffer, inlines.bytes.buffer,
    marks.starts.buffer, marks.offsets.buffer, marks.bytes.buffer,
  ]);
}

worker.addEventListener("message", async ({ data }) => {
  const prefix = completeOpening(data.source);
  if (prefix) {
    const opening = await read(prefix, false).catch(() => undefined);
    if (opening && (opening.index.items.length || opening.index.marks.length)) {
      publishRustIndex("opening", opening.index);
    }
  }
  const result = await read(data.source, data.prose).catch(() => undefined);
  publishRustIndex("index", result?.index ?? { items: [], marks: [] });
  if (data.prose) {
    const paragraphs = result && await proseParagraphs(data.source, result.excluded).catch(() => undefined);
    worker.postMessage({ kind: "paragraphs", paragraphs });
  }
});
