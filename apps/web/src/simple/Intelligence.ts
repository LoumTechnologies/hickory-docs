import { Text } from "@codemirror/state";
import type { InlayHint, LspDiagnostic, LspLocation, LspClient } from "../lsp/client";
import { inlayText } from "../lsp/cmLspFeatures";
import { diagnosticBoundSource } from "../lsp/diagnosticRevision";
import type { LspPosition, LspRange } from "../lsp/positions";
import { decodeSemanticTokens, tokenRange, type SemanticLegend } from "../lsp/semanticTokens";
export type SemanticLocation = LspLocation & { name?: string; kind?: number };
export const semanticQueries = [
  { kind: "definition", label: "Go to definition" },
  { kind: "references", label: "Find usages" },
  { kind: "typeDefinition", label: "Go to type definition" },
  { kind: "implementation", label: "Find implementations" },
  { kind: "declaration", label: "Go to declaration" },
  { kind: "outline", label: "File outline" },
  { kind: "symbols", label: "Search workspace symbols" },
  { kind: "callers", label: "Find callers" },
  { kind: "callees", label: "Find callees" },
  { kind: "supertypes", label: "Find supertypes" },
  { kind: "subtypes", label: "Find subtypes" },
] as const;
export type SemanticQuery = typeof semanticQueries[number]["kind"];
export function semanticPath(uri: string): string | null {
  try {
    const value = new URL(uri);
    if (!uri.startsWith("hick:///") || /[?#]/.test(uri) || value.host || value.search || value.hash) return null;
    // URL canonicalization erases dot segments; refuse them in the original URI.
    const path = decodeURIComponent(uri.slice("hick:///".length));
    if (!path || /[:\\\u0000-\u001f]/.test(path) || path.split("/").some(part => !part || part === "." || part === "..")) return null;
    return path;
  } catch { return null; }
}
export function semanticLocations(result: unknown, defaultUri?: string, qualifyNames = false): SemanticLocation[] {
  const seen = new Set<string>(), locations: SemanticLocation[] = [];
  const visit = (value: unknown, depth: number, parent?: string) => {
    if (depth > 64) throw new Error("Provider symbol nesting is too deep. Narrow the query.");
    if (Array.isArray(value)) { for (const child of value) visit(child, depth + 1, parent); return; }
    if (!value || typeof value !== "object") return;
    const item = value as Record<string, unknown>;
    if (item.from || item.to) { visit(item.from ?? item.to, depth + 1); return; }
    const container = parent ?? (typeof item.containerName === "string" ? item.containerName : undefined);
    const name = typeof item.name === "string" ? (qualifyNames && container ? `${container}.${item.name}` : item.name) : undefined;
    const target = (item.location ?? item) as Record<string, unknown>;
    const uri = target.uri ?? target.targetUri ?? (typeof item.name === "string" && !item.location ? defaultUri : undefined);
    const range = (target.selectionRange ?? target.range ?? target.targetSelectionRange ?? target.targetRange) as LspLocation["range"] | undefined;
    const position = range?.start;
    if (typeof uri === "string" && position && Number.isSafeInteger(position.line) && position.line >= 0 && Number.isSafeInteger(position.character) && position.character >= 0) {
      const key = JSON.stringify([uri, position.line, position.character]);
      if (!seen.has(key)) { seen.add(key); locations.push({ uri, range: range!, ...(name === undefined ? {} : { name }), ...(Number.isInteger(item.kind) && Number(item.kind) >= 1 && Number(item.kind) <= 26 ? { kind: Number(item.kind) } : {}) }); }
      if (locations.length > 10000) throw new Error("More than 10,000 locations. Narrow the symbol query.");
    }
    if (item.children) visit(item.children, depth + 1, name ?? parent);
  };
  visit(result, 0); return locations;
}
interface SourceOccurrence { from: number; to: number; kind: number }

export function sourcePositionReader(source: string, document = Text.of(source.split("\n"))) {
  return (point: LspPosition) => {
    if (!Number.isSafeInteger(point?.line) || point.line < 0 || point.line >= document.lines ||
        !Number.isSafeInteger(point.character) || point.character < 0) return undefined;
    const row = document.line(point.line + 1);
    const length = row.length - (point.line + 1 < document.lines && source[row.to - 1] === "\r" ? 1 : 0);
    if (point.character > length) return undefined;
    const at = row.from + point.character;
    if (/[\uD800-\uDBFF]/.test(source[at - 1] ?? "") && /[\uDC00-\uDFFF]/.test(source[at] ?? "")) return undefined;
    return at;
  };
}

export function sourceInlayViewport(source: string) {
  const document = Text.of(source.split("\n"));
  const offset = sourcePositionReader(source, document);
  const endOf = (line: number) => {
    const row = document.line(line + 1);
    return row.to - (line + 1 < document.lines && source[row.to - 1] === "\r" ? 1 : 0);
  };
  return (first: number, last: number) => {
    if (!Number.isSafeInteger(first) || !Number.isSafeInteger(last) || first < 0 || last < first || last >= document.lines) return;
    const range = { start: { line: first, character: 0 },
      end: { line: last, character: endOf(last) - document.line(last + 1).from } };
    return { range, rows(hints: InlayHint[]) {
      const labels = new Map<number, string>();
      for (const hint of hints.slice(0, 1024)) {
        const point = hint?.position;
        if (!point || point.line < first || point.line > last || offset(point) === undefined ||
            !(typeof hint.label === "string" || Array.isArray(hint.label) && hint.label.every(part => typeof part?.value === "string"))) continue;
        const label = inlayText(hint).replace(/[\p{Cc}\p{Zl}\p{Zp}]/gu, " ").trim();
        if (!label) continue;
        const previous = labels.get(point.line);
        if (previous && previous.length >= 320) continue;
        const combined = previous ? previous + "  ·  " + label : label;
        labels.set(point.line, combined.slice(0, 320).replace(/[\uD800-\uDBFF]$/, ""));
      }
      return [...labels].sort(([a], [b]) => a - b).map(([line, label]) => ({ end: endOf(line), label }));
    } };
  };
}

export type SourceDiagnosticMark = { from: number; to: number; severity: number; message: string };

export function sourceDiagnosticAt(source: string, diagnostics: LspDiagnostic[], publicationSource: string | undefined, at: number) {
  const offset = sourcePositionReader(source);
  let chosen: LspDiagnostic | undefined;
  for (const diagnostic of diagnostics.slice(0, 4096)) {
    if ((diagnosticBoundSource(diagnostic) ?? publicationSource) !== source || !diagnostic.range?.start || !diagnostic.range.end) continue;
    const from = offset(diagnostic.range.start), to = offset(diagnostic.range.end);
    if (from === undefined || to === undefined || to < from || at < from || at > to) continue;
    if (!chosen || (diagnostic.severity ?? 1) < (chosen.severity ?? 1)) chosen = diagnostic;
  }
  return chosen;
}

export function sourceDiagnosticMarks(source: string, diagnostics: LspDiagnostic[], publicationSource?: string): SourceDiagnosticMark[] {
  const current = diagnostics.slice(0, 4096).filter(diagnostic =>
    (diagnosticBoundSource(diagnostic) ?? publicationSource) === source);
  if (!current.length) return [];
  const offset = sourcePositionReader(source);
  const marks = current.flatMap(diagnostic => {
    if (typeof diagnostic.message !== "string" || !diagnostic.message.trim() || !diagnostic.range?.start || !diagnostic.range.end) return [];
    const from = offset(diagnostic.range.start), to = offset(diagnostic.range.end);
    if (from === undefined || to === undefined || to < from) return [];
    const severity = diagnostic.severity;
    return [{
      from, to, severity: typeof severity === "number" && Number.isInteger(severity) && severity >= 1 && severity <= 4 ? severity : 1,
      message: diagnostic.message.trim().slice(0, 2048).replace(/[\uD800-\uDBFF]$/, ""),
    }];
  });
  return marks.sort((a, b) => a.from - b.from || a.severity - b.severity || a.to - b.to);
}

export const semanticColorSlots = ["keyword", "string", "number", "comment", "function", "type", "property"] as const;

const semanticColor = new Map([
  ["keyword", 0], ["modifier", 0], ["string", 1], ["regexp", 1], ["number", 2], ["enumMember", 2],
  ["comment", 3], ["function", 4], ["method", 4], ["macro", 4], ["class", 5], ["struct", 5],
  ["type", 5], ["interface", 5], ["enum", 5], ["typeParameter", 5], ["namespace", 5], ["decorator", 5],
  ["property", 6], ["field", 6], ["parameter", 6],
]);

export function sourceSemanticColors(source: string, data: number[], legend: SemanticLegend): [number, number, number][] {
  if (data.length === 0 || data.length % 5 !== 0 || data.length > 1_000_000 ||
    !data.every(value => Number.isSafeInteger(value) && value >= 0 && value <= 0xffffffff)) return [];
  const offset = sourcePositionReader(source);
  const rows: [number, number, number][] = [];
  let through = 0;
  for (const token of decodeSemanticTokens(data, legend)) {
    const color = semanticColor.get(token.type) ?? (token.modifiers.includes("defaultLibrary") ? 5 : undefined);
    if (color === undefined) continue;
    const range = tokenRange(token);
    const from = offset(range.start), to = offset(range.end);
    if (from === undefined || to === undefined || from < through || to <= from) continue;
    rows.push([from, to, color]);
    through = to;
  }
  return rows;
}

export function sourceOccurrences(source: string, highlights: readonly { range: LspRange; kind?: number }[]): SourceOccurrence[] {
  if (!highlights.length) return [];
  const offset = sourcePositionReader(source);
  const ranges = new Map<string, SourceOccurrence>();
  for (const highlight of highlights) {
    const from = offset(highlight.range.start), to = offset(highlight.range.end);
    if (from === undefined || to === undefined || from >= to) continue;
    const key = `${from}:${to}`;
    const kind = highlight.kind === 3 || highlight.kind === 2 ? highlight.kind : 1;
    if ((ranges.get(key)?.kind ?? 0) < kind) ranges.set(key, { from, to, kind });
  }
  return [...ranges.values()].sort((left, right) => left.from - right.from || left.to - right.to);
}

export async function querySemanticLocations(client: LspClient, uri: string, position: { line: number; character: number }, kind: SemanticQuery, text = "", current = () => true): Promise<SemanticLocation[]> {
  const params = { textDocument: { uri }, position, ...(kind === "references" ? { context: { includeDeclaration: true } } : {}) };
  if (kind === "symbols") return semanticLocations(await client.request("workspace/symbol", { query: text }));
  if (kind === "outline") return semanticLocations(await client.request("textDocument/documentSymbol", { textDocument: { uri } }), uri);
  if (["callers","callees","supertypes","subtypes"].includes(kind)) {
    const followup=kind==="callers"?"callHierarchy/incomingCalls":kind==="callees"?"callHierarchy/outgoingCalls":`typeHierarchy/${kind}`;
    const items = await client.request(kind==="supertypes"||kind==="subtypes"?"textDocument/prepareTypeHierarchy":"textDocument/prepareCallHierarchy", params);
    if (!current() || !Array.isArray(items)) return [];
    if (items.length > 32) throw new Error("Too many hierarchy targets. Choose a more specific symbol.");
    const answers = await Promise.all(items.map(item => client.request(followup, { item })));
    return semanticLocations(answers);
  }
  return semanticLocations(await client.request(`textDocument/${kind}`, params));
}
export class NavigationTrail<T extends SemanticLocation = SemanticLocation> {
  entries: T[] = [];
  index = -1;
  get canBack() { return this.index > 0; }
  get canForward() { return this.index >= 0 && this.index + 1 < this.entries.length; }
  private same(a: SemanticLocation | undefined, b: SemanticLocation) { return !!a && a.uri === b.uri && a.range.start.line === b.range.start.line && a.range.start.character === b.range.start.character; }
  private point(value: T): T { const start = { ...value.range.start }; return { ...value, range: { start, end: { ...start } } }; }
  record(from: T | null, to: T) {
    this.entries = this.entries.slice(0, this.index + 1);
    for (const value of from ? [from, to] : [to]) {
      if (this.same(this.entries.at(-1), value)) this.entries[this.entries.length - 1] = this.point(value);
      else this.entries.push(this.point(value));
    }
    this.entries = this.entries.slice(-256); this.index = this.entries.length - 1;
  }
  prepareStep(direction: -1 | 1, departure: T | null) {
    const {entries, index} = this;
    const next = index + direction;
    if (index < 0 || next < 0 || next >= entries.length) return null;
    const current = () => this.entries === entries && this.index === index;
    return {
      location: entries[next],
      current,
      accept: () => {
        if (!current()) return false;
        this.entries = entries.slice();
        if (departure && entries[index].uri === departure.uri) this.entries[index] = this.point(departure);
        this.index = next;
        return true;
      },
    };
  }
  step(direction: -1 | 1, departure: T | null): T | null {
    const move = this.prepareStep(direction, departure);
    return move?.accept() ? move.location : null;
  }
}
export interface WorkspaceProblem {
  id: string; path: string; message: string; severity: number;
  location: SemanticLocation | null; source: string | null; current: boolean;
}
export function reportedProblems(documents: readonly { uri: string; currentSource: string; source?: string; diagnostics: readonly { sourceSnapshot?: string; message: string; severity?: number; range: LspLocation["range"] }[] }[]): WorkspaceProblem[] {
  return documents.flatMap(document => {
    if (!document.diagnostics.length) return [];
    let rows: string[] | undefined;
    return document.diagnostics.map((diagnostic, index) => {
    const path = semanticPath(document.uri) ?? document.uri, position = diagnostic.range?.start;
    const source = diagnostic.sourceSnapshot ?? document.source, current = source !== undefined && source === document.currentSource;
    if (current) rows ??= document.currentSource.split("\n");
    const located = current && !!position && Number.isInteger(position.line) && position.line >= 0 && position.line < rows!.length && Number.isInteger(position.character) && position.character >= 0 && position.character <= rows![position.line].length && semanticPath(document.uri) !== null;
    return { id: `${document.uri}:${index}`, path, message: diagnostic.message, severity: diagnostic.severity ?? 1,
      location: located ? { uri: document.uri, range: diagnostic.range } : null, source: source ?? null, current: located };
    });
  });
}
export function workspaceProblemNavigationOrder<T extends Pick<WorkspaceProblem, "current" | "location">>(
  problems: readonly T[], current: SemanticLocation | null, direction: -1 | 1,
): T[] {
  const compare = (a: SemanticLocation, b: SemanticLocation) => a.uri === b.uri ? a.range.start.line - b.range.start.line || a.range.start.character - b.range.start.character : a.uri < b.uri ? -1 : 1;
  const located = problems.filter(problem => problem.current && problem.location).sort((a, b) => compare(a.location!, b.location!));
  if (direction === -1) located.reverse();
  const start = current ? located.findIndex(problem => direction * compare(problem.location!, current) > 0) : -1;
  return start > 0 ? [...located.slice(start), ...located.slice(0, start)] : located;
}
export function nextWorkspaceProblem(problems: readonly WorkspaceProblem[], current: SemanticLocation | null, direction: -1 | 1): WorkspaceProblem | null {
  return workspaceProblemNavigationOrder(problems, current, direction)[0] ?? null;
}
export function searchCharacter(line: string, byteColumn: number): number | null {
  if (!Number.isSafeInteger(byteColumn) || byteColumn < 0) return null;
  let bytes = 0, units = 0;
  for (const scalar of line) {
    if (bytes === byteColumn) return units;
    bytes += new TextEncoder().encode(scalar).length; units += scalar.length;
  }
  return bytes === byteColumn ? units : null;
}
export function workspaceAnalysisScope(nodes: readonly import("../api/types").FileNode[]) {
  const files: import("../api/types").FileNode[] = [], seen = new Set<string>();
  let generated = 0, unclassified = 0;
  const visit = (nodes: readonly import("../api/types").FileNode[]) => { for (const file of nodes) {
    if (file.dir) { visit(file.children ?? []); continue; }
    if (seen.has(file.path)) continue; seen.add(file.path);
    if (file.generated_by) generated++; else if (file.language) files.push(file); else unclassified++;
  } };
  visit(nodes); files.sort((a,b) => a.path < b.path ? -1 : a.path > b.path ? 1 : 0);
  return { files, generated, unclassified };
}
