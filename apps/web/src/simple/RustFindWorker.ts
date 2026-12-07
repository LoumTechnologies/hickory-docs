import type { Span } from "../../examples/rust-editor/buffer";

type Common = { source: string; pattern: string; matchCase: boolean };
export type RustRegexRequest = Common & (
  | { kind: "find"; selection: Span; backward: boolean; skipEmpty: boolean }
  | { kind: "replace"; replacement: string; selection: Span }
  | { kind: "replaceAll"; replacement: string }
  | { kind: "selectAll" }
);

export type RegexChange = { at: number; removed: string; inserted: string };
export type RustRegexResult =
  | { kind: "match"; range?: Span }
  | { kind: "replacements"; matches: number; changes: RegexChange[] }
  | { kind: "selections"; ranges: Span[] }
  | { kind: "error"; message: string }
  | { kind: "cancelled" };

function preceding(sorted: readonly number[], boundary: number) {
  let low = 0, high = sorted.length;
  while (low < high) {
    const middle = (low + high) >>> 1;
    if (sorted[middle] < boundary) low = middle + 1;
    else high = middle;
  }
  return low;
}

function logicalText(source: string) {
  const physicalCR: number[] = [], logicalBreaks: number[] = [];
  const text = source.replace(/\r\n/g, (_, offset: number) => {
    logicalBreaks.push(offset - physicalCR.length);
    physicalCR.push(offset);
    return "\n";
  });
  return {
    text,
    toSource: (offset: number) => offset + preceding(logicalBreaks, offset),
    toLogical: (offset: number) => offset - preceding(physicalCR, offset),
  };
}

type LogicalText = ReturnType<typeof logicalText>;

function next(pattern: RegExp, text: string) {
  const match = pattern.exec(text);
  if (match && !match[0]) {
    pattern.lastIndex += (text.codePointAt(pattern.lastIndex) ?? 0) > 0xffff ? 2 : 1;
  }
  return match;
}

function sourceRange(logical: LogicalText, match: RegExpExecArray): Span {
  return { start: logical.toSource(match.index), end: logical.toSource(match.index + match[0].length) };
}

function find(pattern: RegExp, logical: LogicalText, request: Extract<RustRegexRequest, {kind: "find"}>): Span | undefined {
  const { selection, backward, skipEmpty } = request;
  const origin = backward ? selection.start : selection.end;
  const excluded = (range: Span) => skipEmpty && range.start === origin && range.end === origin;
  if (!backward) {
    pattern.lastIndex = logical.toLogical(origin);
    for (let match = next(pattern, logical.text); match; match = next(pattern, logical.text)) {
      const range = sourceRange(logical, match);
      if (range.start >= origin && !excluded(range)) return range;
    }
  }
  pattern.lastIndex = 0;
  let last: Span | undefined;
  let previous: Span | undefined;
  for (let match = next(pattern, logical.text); match; match = next(pattern, logical.text)) {
    const range = sourceRange(logical, match);
    if (excluded(range)) continue;
    if (!backward) return range;
    if (range.end <= origin) previous = range;
    else if (previous) return previous;
    last = range;
  }
  return previous ?? last;
}

function expandReplacement(template: string, source: string, logical: LogicalText,
                           match: RegExpExecArray, newline: string): string {
  const capture = (indices: [number, number] | undefined) =>
    indices === undefined ? "" : source.slice(logical.toSource(indices[0]), logical.toSource(indices[1]));
  return template.replace(/\\([nrt\\])|\$([$&]|\d+|<[^>]+>)/g, (token, escape: string | undefined, group: string | undefined) => {
    if (escape) return escape === "n" ? newline : escape === "r" ? "\r" : escape === "t" ? "\t" : "\\";
    if (group === "$") return "$";
    if (group === "&") return capture(match.indices?.[0]);
    if (group?.startsWith("<")) {
      const name = group.slice(1, -1);
      return match.indices?.groups && Object.hasOwn(match.indices.groups, name) ? capture(match.indices.groups[name]) : token;
    }
    if (group) for (let length = group.length; length > 0; length--) {
      const number = Number(group.slice(0, length));
      if (number > 0 && number < match.length) return capture(match.indices?.[number]) + group.slice(length);
    }
    return token;
  });
}

function run(request: RustRegexRequest): RustRegexResult {
  let pattern: RegExp;
  try { pattern = new RegExp(request.pattern, request.matchCase ? "dgmu" : "dgimu"); }
  catch (error) { return { kind: "error", message: error instanceof Error ? error.message : "Invalid regular expression." }; }

  const { source } = request;
  const logical = logicalText(source);
  if (request.kind === "find") return { kind: "match", range: find(pattern, logical, request) };
  if (request.kind === "selectAll") {
    const ranges: Span[] = [];
    for (let match = next(pattern, logical.text); match; match = next(pattern, logical.text)) {
      if (ranges.length === 256) return { kind: "error", message: "Too many matches. Narrow your search." };
      ranges.push(sourceRange(logical, match));
    }
    return { kind: "selections", ranges };
  }

  const newline = source.charCodeAt(source.indexOf("\n") - 1) === 13 ? "\r\n" : "\n";
  const changes: RegexChange[] = [];
  let matches = 0;
  if (request.kind === "replace") pattern.lastIndex = logical.toLogical(request.selection.start);
  for (let match = next(pattern, logical.text); match; match = next(pattern, logical.text)) {
    const range = sourceRange(logical, match);
    if (request.kind === "replace" && (range.start !== request.selection.start || range.end !== request.selection.end)) break;
    matches++;
    const removed = source.slice(range.start, range.end);
    const inserted = expandReplacement(request.replacement, source, logical, match, newline);
    if (removed !== inserted) changes.push({ at: range.start, removed, inserted });
    if (request.kind === "replace") break;
  }
  return { kind: "replacements", matches, changes };
}

const worker = self as unknown as {
  addEventListener(type: "message", listener: (event: MessageEvent<RustRegexRequest>) => void): void;
  postMessage(result: RustRegexResult): void;
};
worker.addEventListener("message", event => {
  try { worker.postMessage(run(event.data)); }
  catch { worker.postMessage({ kind: "error", message: "The expression could not be evaluated." }); }
});
