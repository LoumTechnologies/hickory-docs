import { completionActions, completionReading } from "./completionActions";
import unicode from "../../../simple-contract/snippet-case-map.json";
// Two kinds of suggestion, in one list, saying which is which.
//
// The two sources answer genuinely different questions, and that is the whole
// reason for showing them together and the whole reason they must be told
// apart:
//
//  - The **language server** knows what is in scope here and what its type
//    is. It is authoritative and it is narrow: it has no opinion about
//    whether this codebase calls the thing `cfg`, `config` or `settings`.
//  - The **local model** knows exactly that. It reads the project's own text
//    and ranks by how often a name is used and — when the model is installed
//    — by how close its surroundings are to what is being typed. It knows
//    nothing about types, and it can suggest something that does not exist
//    here at all.
//
// Neither subsumes the other, so neither is hidden. But a reader has to be
// able to see, without thinking about it, whether a suggestion is a fact or a
// guess — a list that mixed them silently would make the guesses look like
// facts, which is the failure worth designing against.
//
// So every entry carries its origin, the popup renders a mark for it, and the
// language server's answers sort first: when something IS authoritative,
// burying it under a frequency count would be a poor trade.

import { acceptCompletion, autocompletion, CompletionContext, selectedCompletion } from "@codemirror/autocomplete";
import type { Completion, CompletionResult, CompletionSource } from "@codemirror/autocomplete";
import { EditorState, Facet, type Extension } from "@codemirror/state";
import { EditorView } from "@codemirror/view";
import { cancelCompletionAcceptance, readCompletionAcceptance, waitCompletionAcceptance } from "./completionAcceptance";

const insertGestures = new WeakSet<EditorView>();
const punctuationGestures = new WeakMap<EditorView, string>();
const punctuationOffers = new WeakMap<Completion, { characters: string[]; current: (view: EditorView) => boolean }>();
const punctuationContinuations = new WeakSet<Completion>();

export function punctuationContinuation(completion: Completion): Completion {
  const accepted = { ...completion };
  punctuationContinuations.add(accepted);
  return accepted;
}
const pendingPunctuation = new WeakMap<EditorView, { character: string; current: () => boolean }>();

export function withCommitPunctuation(completion: Completion, characters: unknown, current: (view: EditorView) => boolean): Completion {
  if (Array.isArray(characters)) {
    const valid = characters.filter((character): character is string =>
      typeof character === "string" && /^[\p{P}\p{S}]$/u.test(character));
    if (valid.length) punctuationOffers.set(completion, { characters: valid, current });
  }
  return completion;
}

export function completionPunctuation(view: EditorView): string | undefined {
  return punctuationGestures.get(view);
}

const commitPunctuation = EditorView.inputHandler.of((view, from, to, text, insert) => {
  const { state } = view;
  if (view.composing || state.readOnly || !state.facet(EditorView.editable) ||
      state.selection.ranges.length !== 1 || !state.selection.main.empty ||
      from !== to || from !== state.selection.main.head) return false;
  const previous = pendingPunctuation.get(view);
  const selected = selectedCompletion(state);
  const offer = selected && punctuationOffers.get(selected);
  const continuingInput = previous?.current();
  if (!continuingInput && (!offer?.characters.includes(text) || !offer.current(view))) return false;
  const input = insert();
  if (!input.isUserEvent("input.type") || input.isUserEvent("input.type.compose")) return false;

  if (previous && continuingInput) {
    // More typing owns the input. Keep the held punctuation in front of it
    // and cancel the provider edit before either character reaches the draft.
    pendingPunctuation.delete(view);
    cancelCompletionAcceptance(view);
    view.dispatch(state.replaceSelection(previous.character + text), { userEvent: "input.type" });
    return true;
  }

  if (!offer) return false;
  const current = () => view.dom.isConnected && view.state.doc === state.doc &&
    view.state.selection.eq(state.selection) && !view.composing &&
    !view.state.readOnly && view.state.facet(EditorView.editable) && offer.current(view);
  const pending = { character: text, current };
  const before = readCompletionAcceptance(view)?.job;
  punctuationGestures.set(view, text);
  let started: boolean;
  try { started = acceptInsertedCompletion(view); }
  finally { punctuationGestures.delete(view); }
  if (!started) return false;

  const job = readCompletionAcceptance(view)?.job;
  const restore = () => {
    if (!current()) return;
    view.dispatch(view.state.replaceSelection(text), { userEvent: "input.type" });
  };
  if (!job || job === before) { restore(); return true; }
  pendingPunctuation.set(view, pending);
  void waitCompletionAcceptance(view, job).then(result => {
    if (pendingPunctuation.get(view) !== pending) return;
    pendingPunctuation.delete(view);
    if (!result.applied) restore();
  }, () => {
    if (pendingPunctuation.get(view) === pending) pendingPunctuation.delete(view);
  });
  return true;
});

export function acceptInsertedCompletion(view: EditorView): boolean {
 insertGestures.add(view);
 try { return acceptCompletion(view); }
 finally { insertGestures.delete(view); }
}

export function usesInsertRange(view: EditorView): boolean {
  return insertGestures.has(view);
}

/** File projections add sources to the editor’s single completion configuration. */
export const completionSources = Facet.define<CompletionSource>();
export const exclusiveCompletionSources = Facet.define<(context: CompletionContext) => CompletionResult | null>();

import type { LspClient,CompletionItem } from "./client";
import type { LspPosition } from "./positions";

/** Where a suggestion came from. */
export type CompletionOrigin = "lsp" | "project" | "template";
const completionOrigins=new WeakMap<Completion,CompletionOrigin>();
export function withCompletionOrigin<T extends Completion>(completion:T,origin:CompletionOrigin):T {completionOrigins.set(completion,origin);return completion;}

/** One suggestion from the project's own text. */
export interface ProjectSuggestion {
  text: string;
  detail: string;
  score: number;
  /** Whether the embedding model contributed. False is frequency alone —
   * still useful, still offline, and said rather than implied. */
  semantic: boolean;
}

/** The mark shown beside a suggestion. Text, not an icon font: this app ships
 * no icon set, and these read at any size and in any theme. */
export function originMark(origin: CompletionOrigin): string {
  return origin === "lsp" ? "⌁" : origin==="template" ? "↹":"◇";
}

/** What the mark means, spelled out for the hover and for screen readers. */
export function originLabel(origin: CompletionOrigin, semantic = false): string {
  if (origin === "lsp") return "from the language server — in scope here";
  if(origin==="template")return "from the current template field";
  return semantic
    ? "from this project's own text, ranked by what you are writing"
    : "from this project's own text, ranked by how often it is used";
}

/** LSP's completion-kind numbers, as names, for the popup's `type` slot. */
export const LSP_KINDS: Record<number, string> = {
  1: "text", 2: "method", 3: "function", 4: "constructor", 5: "property",
  6: "variable", 7: "class", 8: "interface", 9: "module", 10: "field",
  11: "unit", 12: "value", 13: "enum", 14: "keyword", 15: "snippet",
  16: "text", 17: "text", 18: "text", 19: "text", 20: "enum", 21: "constant",
  22: "class", 23: "interface", 24: "operator", 25: "type",
};

// Use explicit ranges from the shared Unicode snapshot rather than each
// browser's Unicode property version. Dollar remains a common identifier prefix.
const identifierClass=unicode.identifier.map(([from,to])=>`\\u{${from.toString(16)}}${from===to?'':`-\\u{${to.toString(16)}}`}`).join('');
const identifierWord=new RegExp(`[${identifierClass}\\u{24}]+`,'u');
const identifierScalar=new RegExp(`^[${identifierClass}\\u{24}]$`,'u');
/** The current Unicode identifier prefix, or the empty explicit insertion point. */
export function wordBefore(context:Pick<CompletionContext,'matchBefore'|'explicit'|'state'|'pos'>):{from:number;text:string}|null {
 if(!Number.isSafeInteger(context.pos)||context.pos<0||context.pos>context.state.doc.length)return null;
 const around=context.state.doc.sliceString(Math.max(0,context.pos-1),Math.min(context.state.doc.length,context.pos+1));
 if(around.length===2&&around.charCodeAt(0)>=0xD800&&around.charCodeAt(0)<=0xDBFF&&around.charCodeAt(1)>=0xDC00&&around.charCodeAt(1)<=0xDFFF)return null;
 const word=context.matchBefore(identifierWord);
 if(word){const line=context.state.doc.lineAt(word.from);if(word.from>line.from){const before=Array.from(context.state.doc.sliceString(Math.max(line.from,word.from-2),word.from)).at(-1);if(before&&identifierScalar.test(before))return null;}return {from:word.from,text:word.text};}
 return context.explicit?{from:context.pos,text:''}:null;
}
export function providerCompletionTrigger(client: LspClient | undefined, before: string | undefined): string | undefined {
 const provider=client?.serverCapabilities?.completionProvider;
 if(!provider||typeof provider!=='object'||!Array.isArray(provider.triggerCharacters)||provider.triggerCharacters.length>128)return undefined;
 if(!before||/^[\uD800-\uDFFF]$/u.test(before))return undefined;
 return provider.triggerCharacters.some(value=>typeof value==='string'&&Array.from(value).length===1&&value===before)?before:undefined;
}

export function sourceIdentifierPrefix(source: string, caret: number): { from: number; text: string } | null {
 let from = caret;
 while (from > 0 && caret - from < 250) {
  const scalar = Array.from(source.slice(Math.max(0, from - 2), from)).at(-1);
  if (!scalar || !identifierScalar.test(scalar)) break;
  from -= scalar.length;
 }
 return caret - from >= 250 ? null : { from, text: source.slice(from, caret) };
}
/** Turn one project suggestion into a CodeMirror completion. */
export function projectCompletion(suggestion: ProjectSuggestion): Completion {
  return completionReading({
    label: suggestion.text,
    detail: suggestion.detail,
    type: "text",
    // Below every LSP answer. When something IS authoritative, burying it
    // under a frequency count would be a poor trade.
    boost: -50,
    section: { name: "This project", rank: 1 },
    info: () => {
      const el = document.createElement("div");
      el.className = "cm-completion-info";
      el.textContent = originLabel("project", suggestion.semantic);
      return el;
    },
  }, originLabel("project", suggestion.semantic));
}

/** Turn one LSP item into a CodeMirror completion. */
export function lspCompletion(item: CompletionItem): Completion {
  const { detail, info, displayLabel } = completionPresentation(item);
  return {
    label: typeof item.filterText === "string" ? item.filterText : item.label,
    ...(displayLabel !== item.label || item.filterText !== undefined ? {displayLabel} : {}),
    apply: item.insertText ?? item.label,
    detail,
    info: info ? () => completionInfoElement(info) : undefined,
    type: item.kind ? (LSP_KINDS[item.kind] ?? "text") : "text",
    boost: 0,
    section: { name: "In scope", rank: 0 },
  };
}

function completionInfoElement(info: string): HTMLElement {
  const element = document.createElement("div");
  element.className = "cm-provider-completion-info";
  element.style.whiteSpace = "pre-wrap";
  element.textContent = info;
  return element;
}

function completionDocumentation(item: CompletionItem): string | undefined {
  const text = typeof item.documentation === "string" ? item.documentation :
    (item.documentation as { value?: unknown } | undefined)?.value;
  return typeof text === "string" && text.trim() ? text : undefined;
}

export function completionResolutionCapability(item: CompletionItem): boolean | undefined {
  const capability = (item.data as { hickory_can_resolve?: unknown } | undefined)?.hickory_can_resolve;
  return typeof capability === "boolean" ? capability : undefined;
}

function hasDeferredCompletionDocumentation(item: CompletionItem): boolean {
  return !completionDocumentation(item) && completionResolutionCapability(item) === true;
}

export async function resolveCompletionDocumentation(
  provider: LspClient, uri: string, item: CompletionItem,
): Promise<string | undefined> {
  if (!hasDeferredCompletionDocumentation(item)) return undefined;
  const reply = await provider.request("completionItem/resolve", {
    ...item, textDocument: { uri },
  }).catch(() => undefined) as CompletionItem | undefined;
  return reply?.label === item.label ? completionDocumentation(reply) : undefined;
}

export function completionKindMark(kind?: number): string {
  return ({2:"ƒ",3:"ƒ",4:"+",5:"◇",6:"𝑥",7:"C",8:"I",9:"▦",10:"▪",13:"E",14:"K",15:"↹",21:"π"} as Record<number,string>)[kind ?? 1] ?? "·";
}

export function completionPresentation(item: CompletionItem, documentation = completionDocumentation(item)) {
  const details = item.labelDetails as { detail?: unknown; description?: unknown } | undefined;
  const info = [item.detail, details?.detail, details?.description, documentation]
    .filter((value): value is string => typeof value === "string" && !!value).join("\n\n");
  const callable = item.kind === 2 || item.kind === 3 || item.kind === 4;
  const suffix = typeof details?.detail === "string" ? details.detail : "";
  const displayLabel = callable && suffix && !item.label.endsWith(suffix) ? item.label + suffix : item.label;
  const detail = [suffix, item.detail, details?.description]
    .filter(value => typeof value === "string" && value).join(" ");
  return { displayLabel, detail: callable && !displayLabel.includes("(") && !detail.includes("(")
    ? [detail, "Parameters unavailable"].filter(Boolean).join(" · ") : detail, info };
}

type CompletionOptions = {
  closeOnBlur?: boolean;
  lsp?: {
    client: LspClient;
    uri: string;
    transformPrograms?:readonly number[];
    positionAt: (offset: number, view: CompletionContext["state"]) => LspPosition | null;
    read?: (context: CompletionContext, request: () => Promise<CompletionItem[]>) => Promise<CompletionItem[]>;
  };
  project?: (prefix: string, context: string) => Promise<ProjectSuggestion[]>;
  lspItem?: (item:CompletionItem,context:CompletionContext,from:number)=>Completion;
};

export function completionSource(options: CompletionOptions): CompletionSource {
  return async (context: CompletionContext) => {
    const previous = context.state.doc.sliceString(Math.max(0, context.pos - 2), context.pos);
    const trigger = context.explicit ? undefined : providerCompletionTrigger(options.lsp?.client, Array.from(previous).at(-1));
    const word=wordBefore(context)??(trigger?{from:context.pos,text:""}:null);
    if(!word)return null;
    const triggerContext=trigger?{triggerKind:2 as const,triggerCharacter:trigger}:{triggerKind:1 as const};

    const around = context.state.doc.sliceString(
      Math.max(0, word.from - 400),
      Math.min(context.state.doc.length, word.from + 200),
    );

    const provider = options.lsp;
    const position = provider?.positionAt(context.pos, context.state);
    const read = () => {
      if (!provider || !position) return Promise.resolve([]);
      const request = () => provider.transformPrograms
        ? provider.client.completion(provider.uri, position, triggerContext, provider.transformPrograms)
        : provider.client.completion(provider.uri, position, triggerContext);
      return (provider.read ? provider.read(context, request) : request()).catch(() => []);
    };
    const [lspItems, projectItems] = await Promise.all([
      read(),
      options.project
        ? options.project(word.text, around).catch(() => [])
        : Promise.resolve([]),
    ]);

    if(context.aborted)return null;
    const seen = new Set<string>();
    const completions: Completion[] = [];
    for (const item of lspItems) {
      seen.add(item.label);
      const matches = options.lspItem
        ? providerCompletionMatches(item, word.text, position)
        : completionMatches(word.text, typeof item.filterText === "string" ? item.filterText : item.label);
      if (!matches) continue;
      const choice = options.lspItem?.(item, context, word.from) ?? lspCompletion(item);
      if (provider && hasDeferredCompletionDocumentation(item)) {
        choice.info = async () => {
          const documentation = await resolveCompletionDocumentation(provider.client, provider.uri, item);
          const { info } = completionPresentation(item, documentation);
          return info ? completionInfoElement(info) : null;
        };
      }
      completions.push(choice);
    }
    for (const suggestion of projectItems) {
      // A name the language server already offered is the same name. Showing
      // it twice would say the two sources disagree, when they agree.
      if (seen.has(suggestion.text)) continue;
      seen.add(suggestion.text);
      completions.push(projectCompletion(suggestion));
    }
    if (completions.length === 0) return null;
    if (lspItems.length && !options.project) return { from: word.from, options: completions, filter: false };
    return { from: word.from, options: completions, validFor: /^[A-Za-z0-9_]*$/ };
  };
}

export function providerCompletionMatches(item: CompletionItem, word: string, caret: LspPosition | null | undefined): boolean {
  const edit = item.textEdit as { insert?: { start: LspPosition }; range?: { start: LspPosition } } | undefined;
  const start = (edit?.insert ?? edit?.range)?.start;
  const trim = caret && start?.line === caret.line ? start.character - (caret.character - word.length) : 0;
  const prefix = Number.isSafeInteger(trim) && trim > 0 && trim <= word.length ? word.slice(trim) : word;
  return completionMatches(prefix, typeof item.filterText === "string" ? item.filterText : item.label);
}

export function completionMatches(prefix: string, label: string): boolean {
  const letters = Array.from(prefix.toLowerCase());
  let index = 0;
  for (const letter of label.toLowerCase()) {
    if (letter === letters[index]) index++;
  }
  return index === letters.length;
}

// ---------------------------------------------------------------------------
// The extension
// ---------------------------------------------------------------------------

/**
 * Autocompletion, from both sources, marked.
 *
 * `addToOptions` is where the marks are drawn: CodeMirror's own renderer has
 * a slot for a type icon and none for "who said this", and the difference
 * between an authoritative answer and a frequency guess is exactly the thing
 * a reader must be able to see without thinking about it.
 */
export function completions(options: CompletionOptions): Extension {
  const provider = completionSource({ lsp: options.lsp, lspItem: options.lspItem });
  const project = completionSource({ project: options.project });
  const exclusive: CompletionSource = context => {
    for (const source of context.state.facet(exclusiveCompletionSources)) {
      const result = source(context);
      if (result) return result;
    }
    return null;
  };
  return [
    completionActions(),
    commitPunctuation,
    EditorState.languageData.of((state, pos) => {
      const choices = exclusive(new CompletionContext(state, pos, false));
      const sources = choices ? [exclusive] :
        [...(options.lsp ? [provider] : []), ...state.facet(completionSources), ...(options.project ? [project] : [])];
      return sources.map(autocomplete => ({ autocomplete }));
    }),
    autocompletion({
    // Not while nothing has been typed: a popup that opens on its own in the
    // middle of prose is a popup people turn off.
    activateOnTyping: true,
    activateOnCompletion: completion => punctuationContinuations.has(completion),
    interactionDelay: 0,
    closeOnBlur: options.closeOnBlur ?? true,
    icons: true,
    optionClass: completion => "hick-completion-" + (completion.type ?? "text"),
    addToOptions: [
      {
        render: (completion) => {
          const origin: CompletionOrigin =
            completionOrigins.get(completion) ?? ((typeof completion.section === "object" && completion.section.name === "This project") ? "project" : "lsp");
          const mark = document.createElement("span");
          mark.className = `cm-completion-origin cm-completion-origin--${origin}`;
          mark.textContent = originMark(origin);
          // `data-tip`, never `title`: every hover hint in this app is drawn
          // by the themed layer.
          mark.dataset.tip = originLabel(origin);
          mark.setAttribute("aria-label", originLabel(origin));
          return mark;
        },
        // Before the label, where an icon would be — the origin is the first
        // thing to read, not a footnote.
        position: 15,
      },
    ],
  })];
}
