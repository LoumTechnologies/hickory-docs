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

  private reset(hint?: string) {
    this.profile = hint ? this.readProfile(hint) : undefined;
    this.scanner = new EnterScanner();
  }
}

// Read a bounded prefix for pairing. An incomplete literal or comment owns
// its characters, and unsupported formats keep ordinary native typing.
export function typingLanguage(source: string, at: number, path: string) {
  if (at > registry.maxContext) return;
  const region = new EditingRegion(path);
  const rows = source.slice(0, at).split("\n");
  for (const [index, raw] of rows.entries()) {
    const row = raw.replace(/\r$/, "");
    if (row.length > registry.maxLine) return;
    if (region.enter(row)) {
      if (index === rows.length - 1) return;
    } else if (region.profile) region.scanner.clean(row, region.profile);
  }
  if (!region.profile || region.scanner.block || region.scanner.quoted || region.scanner.commented) return;
  return { quotes: region.profile.id === "rust" ? region.profile.quotes.replace("'", "") : region.profile.quotes };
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
