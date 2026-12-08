import { EditorSelection, MapMode, Prec, StateEffect, StateField } from "@codemirror/state";
import { EditorView, keymap } from "@codemirror/view";
import { isolateHistory } from "@codemirror/commands";
import { readParallelSourceSnippet, readSourceSnippet } from "./SourceSnippets";
import registry from "../../../simple-contract/enter-rules.json";
export type EnterMode = "smart" | "copy" | "none";
export type EnterPlan = { from: number; to: number; text: string; caret: number };
type Profile = { id: string; names: string[]; comments: string[]; blocks: string[][]; multiline: string[]; quotes: string; open: string; close: string; middle: string; next: string; regexLiterals: boolean; after: string; literal: string; tags: boolean; voidTags: string[]; foldCase: boolean; offside: boolean };
const compiled = new Map<string, RegExp>();
function matches(profile: Profile, pattern: string, text: string): boolean {
  if (!pattern) return false;
  const key = `${profile.foldCase}:${pattern}`;
  let regex = compiled.get(key);
  if (!regex) { regex = new RegExp(pattern, profile.foldCase ? "i" : ""); compiled.set(key, regex); }
  return regex.test(text);
}
function languageName(path: string) {
  const name = path.split(/[\\/]/).pop()!.toLowerCase();
  return name.includes(".") ? name.slice(name.lastIndexOf(".") + 1) : name;
}
function profileFor(path: string): Profile | undefined {
  const ext = languageName(path);
  return (registry.profiles as Profile[]).find(profile => profile.names.includes(ext) && profile.blocks.every(pair => pair.length === 2 && pair.every(Boolean)) && profile.comments.every(Boolean) && profile.multiline.every(Boolean));
}
function outdent(prefix: string, unit: string): string {
  if (prefix.endsWith("\t")) return prefix.slice(0, -1);
  let count = 0; while (count < unit.length && prefix.endsWith(" ")) { prefix = prefix.slice(0, -1); count++; }
  return prefix;
}
export function enterMode(): EnterMode {
  try { const mode = localStorage.getItem("editor.enterIndent"); return mode === "copy" || mode === "none" ? mode : "smart"; }
  catch { return "smart"; }
}
// The scanner retains only lexical state and opening indentation, never an AST.
class EnterScanner {
  block = "";
  quoted = false;
  commented = false;
  brackets: { token: string; indent: string; line: number }[] = [];
  keywords: string[] = [];
  logical = "";
  logicalIndent = "";
  literal: string | null = null;
  singleIndent: string | null = null;
  clean(row: string, profile: Profile): string {
    let code = "", index = 0;
    this.quoted = false;
    this.commented = false;
    while (index < row.length) {
      if (this.block) {
        if (row.startsWith(this.block, index) && (index === 0 || row[index - 1] !== "\\")) { index += this.block.length; this.block = ""; }
        else index++;
        code += " "; continue;
      }
      const block = profile.blocks.find(pair => row.startsWith(pair[0], index));
      const multi = profile.multiline.find(mark => row.startsWith(mark, index));
      if (block || multi) { this.block = block ? block[1] : multi!; index += block ? block[0].length : multi!.length; code += " "; continue; }
      if (profile.comments.some(mark => row.startsWith(mark, index))) { this.commented = true; break; }
      if (profile.regexLiterals && row[index] === "/" && /(?:^|\b(?:return|throw|yield|case)|[=(:,!&|?;{}\[>])\s*$/.test(code)) {
        index++; let characterClass = false, closed = false;
        while (index < row.length) {
          const next = row[index++];
          if (next === "\\") { index++; continue; }
          if (next === "[") characterClass = true; if (next === "]") characterClass = false;
          if (next === "/" && !characterClass) { closed = true; break; }
        }
        if (!closed) { this.quoted = true; this.block = "/"; }
        code += "~"; continue;
      }
      const char = row[index++];
      if (profile.quotes.includes(char)) {
        if (char === "'" && profile.id === "rust" && !row.slice(index).includes("'")) { code += char; continue; }
        let closed = false;
        while (index < row.length) { const next = row[index++]; if (next === "\\") { index++; continue; } if (next === char) { closed = true; break; } }
        if (!closed) { this.quoted = true; this.block = char; }
        code += "~"; continue;
      }
      code += char;
    }
    return code.trim();
  }
  line(row: string, profile: Profile, line: number, unit: string): { indent: string; split: string; literal: boolean } {
    const prefix = row.match(/^[ \t]*/)![0];
    if (this.literal !== null && (!row.trim() || prefix.length > this.literal.length)) return { indent: prefix, split: "", literal: true };
    this.literal = null;
    const wasBlock = !!this.block, code = this.clean(row, profile), startDepth = this.brackets.length;
    if (wasBlock || this.block || this.quoted || !code) return { indent: prefix, split: "", literal: true };
    if (!startDepth) { this.logical = code; this.logicalIndent = prefix; }
    let base = prefix;
    if (matches(profile, profile.close, code)) base = this.keywords.pop() ?? outdent(prefix, unit);
    const middle = matches(profile, profile.middle, code);
    if (middle && !profile.offside && this.keywords.length) base = this.keywords[this.keywords.length - 1];
    if (profile.tags) {
      for (const match of code.matchAll(/<(\/?)([A-Za-z][\w:.-]*)\b[^>]*>/g)) {
        const tag = profile.foldCase ? match[2].toLowerCase() : match[2];
        if (match[1]) { if (this.brackets.at(-1)?.token === `</${tag}>`) base = this.brackets.pop()!.indent; }
        else if (!match[0].endsWith("/>") && !profile.voidTags.includes(tag)) this.brackets.push({ token: `</${tag}>`, indent: base, line });
      }
    } else for (const char of code) {
      if ("{[(".includes(char)) this.brackets.push({ token: char, indent: base, line });
      const opening = "}])".indexOf(char);
      if (opening >= 0 && this.brackets.at(-1)?.token === "{[("[opening]) base = this.brackets.pop()!.indent;
    }
    const top = this.brackets.at(-1);
    if (top) return { indent: top.line === line || base.length <= top.indent.length ? top.indent + unit : base, split: top.token.startsWith("</") ? top.token : "}])"["{[(".indexOf(top.token)], literal: false };
    if (matches(profile, profile.next, code)) {
      this.singleIndent ??= base; return { indent: base + unit, split: "", literal: false };
    }
    if (matches(profile, profile.open, code) || middle) {
      if (!middle) this.keywords.push(base);
      return { indent: base + unit, split: "", literal: false };
    }
    if (matches(profile, profile.literal, code)) { this.literal = base; return { indent: base + unit, split: "", literal: false }; }
    if (matches(profile, profile.after, this.logical)) base = outdent(this.logicalIndent, unit);
    if (this.singleIndent !== null) { base = this.singleIndent; this.singleIndent = null; }
    return { indent: base, split: "", literal: false };
  }
}
class EditingRegion {
  profile: Profile | undefined;
  scanner = new EnterScanner();
  private fence = "";
  private payloads: { name: string; profile?: Profile; scanner: EnterScanner }[] = [];
  private markdown: boolean;

  constructor(path: string, private readProfile = profileFor) {
    this.profile = readProfile(path);
    this.markdown = /\.(md|markdown)$/i.test(path);
  }

  // Fence and payload delimiters belong to the surrounding document.
  enter(row: string): boolean {
    if (!this.markdown) return false;
    const trimmed = row.trim();
    if (this.fence) {
      if (trimmed.startsWith(this.fence) && /^(`+|~+)\s*$/.test(trimmed)) {
        this.fence = "";
        this.reset();
        return true;
      }
      return false;
    }
    if (!this.payloads.length) {
      const fence = trimmed.match(/^(`{3,}|~{3,})([^ ]*)/);
      if (fence) {
        this.fence = fence[1];
        this.reset(fence[2]);
        return true;
      }
    }
    const outer = this.payloads.at(-1);
    if (outer && trimmed.startsWith("</") && trimmed.includes(`:${outer.name}>`)) {
      this.payloads.pop();
      this.profile = outer.profile;
      this.scanner = outer.scanner;
      return true;
    }
    const payload = trimmed.match(/^<[\w.-]+:(file|copy|cut|exec)\b[^>]*>/);
    if (!payload) return false;
    this.payloads.push({ name: payload[1], profile: this.profile, scanner: this.scanner });
    this.reset(payload[0].match(/\b(?:path|language|lang)\s*=\s*["']([^"']+)["']/)?.[1]);
    return true;
  }

  get isCode() { return this.fence !== "" || this.payloads.length > 0; }

  private reset(hint?: string) {
    this.profile = hint ? this.readProfile(hint) : undefined;
    this.scanner = new EnterScanner();
  }
}

// A partial or complete code region uses the editor's normal Enter gesture.
export function enterEditsSource(source: string, at: number, path: string): boolean {
  const end = source.indexOf("\n", at);
  const throughCurrentLine = end === -1 ? source.length : end;
  if (throughCurrentLine > registry.maxContext) return true;
  const region = new EditingRegion(path);
  for (const line of source.slice(0, throughCurrentLine).split("\n")) {
    if (line.length > registry.maxLine) return true;
    region.enter(line);
  }
  return region.isCode;
}

// Read a bounded prefix for pairing. An incomplete literal or comment owns
// its characters, and unsupported formats keep ordinary native typing.
function typingLanguage(source: string, at: number, end: number, path: string) {
  if (at > registry.maxContext) return;
  const lineStart = at === 0 ? 0 : source.lastIndexOf("\n", at - 1) + 1;
  const lineEnd = source.indexOf("\n", at);
  const rowEnd = lineEnd < 0 ? source.length : lineEnd;
  if (end > rowEnd || rowEnd - lineStart > registry.maxLine || /[\r\n]/.test(source.slice(at, end))) return;
  const region = new EditingRegion(path);
  for (const row of source.slice(0, lineStart).split("\n")) {
    if (row.length > registry.maxLine) return;
    if (!region.enter(row)) region.profile && region.scanner.clean(row, region.profile);
  }
  if (region.enter(source.slice(lineStart, rowEnd)) || !region.profile) return;
  region.scanner.clean(source.slice(lineStart, at), region.profile);
  if (region.scanner.block || region.scanner.quoted || region.scanner.commented) return;
  return region.profile.id === "rust" ? region.profile.quotes.replace("'", "") : region.profile.quotes;
}

// Check each affected row in a single pass. One Toggle Line Comment command
// may not cross a fence or change markup and code in the same transaction.
export function lineCommentMarker(source: string, first: number, last: number, path: string) {
  const region = new EditingRegion(path, hint => languageName(hint) === "json" ? undefined : profileFor(hint));
  if (!/\.(md|markdown)$/i.test(path)) return region.profile?.comments[0];
  const end = source.indexOf("\n", last);
  if (last > registry.maxContext || (end < 0 ? source.length : end) > registry.maxContext) return;
  const rows = source.slice(0, end < 0 ? source.length : end).split("\n");
  let marker: string | undefined, offset = 0;
  for (const raw of rows) {
    if (raw.length > registry.maxLine) return;
    const start = offset;
    offset += raw.length + 1;
    const boundary = region.enter(raw);
    if (start < first) continue;
    const candidate = region.profile?.comments[0];
    if (boundary || !candidate || marker && marker !== candidate) return;
    marker = candidate;
  }
  return marker;
}

// Return one ordinary source replacement and a caret within it. No save or format request.
export function smartEnter(source: string, from: number, to: number, path: string, unit: string, mode: EnterMode): EnterPlan {
  const start = from === 0 ? 0 : source.lastIndexOf("\n", from - 1) + 1;
  const next = source.indexOf("\n", from);
  const eol = (next >= 0 ? next > 0 && source[next - 1] === "\r" : start >= 2 && source[start - 2] === "\r") ? "\r\n" : "\n";
  const prefix = source.slice(start, from).match(/^[ \t]*/)![0];
  const fallback = (indent: string): EnterPlan => ({ from, to, text: eol + indent, caret: from + eol.length + indent.length });
  if (mode === "none") return fallback("");
  if (mode === "copy" || from > registry.maxContext || from - start > registry.maxLine) return fallback(prefix);
  const rows = source.slice(0, from).split("\n");
  const region = new EditingRegion(path);
  let result = { indent: prefix, split: "", literal: true };
  for (let line = 0; line < rows.length; line++) {
    const row = rows[line].replace(/\r$/, "");
    if (row.length > registry.maxLine) return fallback(prefix);
    if (region.enter(row)) result = { indent: prefix, split: "", literal: true };
    else if (region.profile) result = region.scanner.line(row, region.profile, line, unit);
  }
  const { profile, scanner } = region;
  if (!profile || result.literal) return fallback(prefix);
  const suffix = source.slice(to, source.indexOf("\n", to) < 0 ? source.length : source.indexOf("\n", to)).replace(/\r$/, "");
  const whitespace = suffix.match(/^[ \t]*/)![0].length;
  const top = scanner.brackets.at(-1);
  if (result.split && (profile.foldCase ? suffix.trimStart().toLowerCase() : suffix.trimStart()).startsWith(result.split) && top) {
    const openingHere = top.line === rows.length - 1;
    const text = openingHere ? eol + result.indent + eol + top.indent : eol + top.indent;
    return { from, to: to + whitespace, text, caret: from + eol.length + (openingHere ? result.indent.length : top.indent.length) };
  }
  return fallback(result.indent);
}

export type SourcePair = { open: number; close: number; opening: string; closing: string };
type SourcePairPlan = {
  change: { from: number; to: number; insert: string } | null;
  selection: { start: number; end: number };
  add?: SourcePair;
  skip?: SourcePair;
};
const openingPairs = new Map([["(", ")"], ["[", "]"], ["{", "}"]]);
const isQuote = (key: string) => key === "'" || key === '"';

function sourcePairBoundary(source: string, offset: number) {
  if (!Number.isInteger(offset) || offset < 0 || offset > source.length) return false;
  const previous = source.charCodeAt(offset - 1), next = source.charCodeAt(offset);
  return !(previous === 13 && next === 10 ||
    previous >= 0xd800 && previous <= 0xdbff && next >= 0xdc00 && next <= 0xdfff);
}

export function sourcePairProposal(source: string, path: string, from: number, to: number, typed: string | null,
  pairs: readonly SourcePair[]): SourcePairPlan | undefined {
  if (from > to || !sourcePairBoundary(source, from) || !sourcePairBoundary(source, to)) return;
  const point = (offset: number) => ({ start: offset, end: offset });
  const live = (pair: SourcePair) => source[pair.open] === pair.opening && source[pair.close] === pair.closing;
  if (typed === null) {
    const remove = from === to && pairs.find(pair => pair.open === from - 1 && pair.close === from && live(pair));
    if (remove) return { change: { from: remove.open, to: remove.close + 1, insert: "" }, selection: point(remove.open) };
    return;
  }
  const quote = isQuote(typed);
  let escapeStart = from;
  while (quote && source[escapeStart - 1] === "\\") escapeStart--;
  const skip = from === to && (from - escapeStart) % 2 === 0 &&
    pairs.find(pair => pair.close === from && pair.closing === typed && live(pair));
  if (skip) return { change: null, selection: point(from + 1), skip };
  const close = openingPairs.get(typed) ?? (quote ? typed : undefined);
  if (!close) return;
  const quotes = typingLanguage(source, from, to, path);
  if (quotes === undefined) return;
  const selected = source.slice(from, to), suffix = source[to] ?? "";
  const prefix = source.slice(Math.max(0, from - 2), from);
  if (quote && (!quotes.includes(typed) || (selected ? selected.includes(typed) : /[\p{ID_Continue}\\]$/u.test(prefix)))) return;
  if (!selected && suffix && !/[\s)\]}:,;]/.test(suffix)) return;
  return {
    change: { from, to, insert: typed + selected + close },
    selection: { start: from + 1, end: to + 1 },
    add: { open: from, close: to + 1, opening: typed, closing: close },
  };
}

type EditorPair = SourcePair & { path: string };
const addPair = StateEffect.define<EditorPair>();
const consumePair = StateEffect.define<SourcePair>();
const editorPairs = StateField.define<readonly EditorPair[]>({
  create: () => [],
  update(pairs, transaction) {
    if (!pairs.length && !transaction.effects.some(effect => effect.is(addPair))) return pairs;
    const consumed = transaction.effects.find(effect => effect.is(consumePair))?.value;
    const next = pairs.flatMap(pair => {
      if (pair === consumed) return [];
      const open = transaction.changes.mapPos(pair.open, 1, MapMode.TrackAfter);
      const close = transaction.changes.mapPos(pair.close, 1, MapMode.TrackAfter);
      return open === null || close === null ? [] : [{ ...pair, open, close }];
    });
    for (const effect of transaction.effects) {
      if (!effect.is(addPair) || !transaction.docChanged) continue;
      const pair = effect.value;
      if (pair.close < transaction.newDoc.length && transaction.newDoc.sliceString(pair.open, pair.open + 1) === pair.opening &&
          transaction.newDoc.sliceString(pair.close, pair.close + 1) === pair.closing) next.push(pair);
    }
    return next.slice(-256);
  },
});

export function sourceDelimiterPairs(path: () => string) {
  function apply(view: EditorView, typed: string | null) {
    const { state } = view;
    if (state.readOnly || !state.facet(EditorView.editable) || state.selection.ranges.length !== 1 ||
        view.compositionStarted || readSourceSnippet(view) || readParallelSourceSnippet(state)) return false;
    const { from, to, anchor, head } = state.selection.main;
    const line = state.doc.lineAt(from);
    if (from > registry.maxContext || to > line.to || line.length > registry.maxLine) return false;
    const address = path(), pairs = state.field(editorPairs).filter(pair => pair.path === address);
    if (typed === null && !pairs.length) return false;
    const plan = sourcePairProposal(state.doc.sliceString(0, line.to), address, from, to, typed, pairs);
    if (!plan) return false;
    const { start, end } = plan.selection;
    const selection = anchor > head ? EditorSelection.single(end, start) : EditorSelection.single(start, end);
    view.dispatch({
      changes: plan.change ?? undefined,
      selection,
      effects: plan.add ? addPair.of({ ...plan.add, path: address }) : plan.skip ? consumePair.of(plan.skip) : [],
      annotations: isolateHistory.of("full"),
      userEvent: plan.change ? typed === null ? "delete.backward" : "input.type" : "select",
      scrollIntoView: true,
    });
    return true;
  }

  return [
    editorPairs,
    Prec.low(EditorView.inputHandler.of((view, from, to, text, insert) => {
      if (text.length !== 1 || !isQuote(text) && !openingPairs.has(text) && !")]}".includes(text) ||
          from !== view.state.selection.main.from || to !== view.state.selection.main.to) return false;
      const input = insert();
      return input.isUserEvent("input.type") && !input.isUserEvent("input.type.compose") && apply(view, text);
    })),
    Prec.high(keymap.of([{ key: "Backspace", run: view => apply(view, null) }])),
  ];
}
