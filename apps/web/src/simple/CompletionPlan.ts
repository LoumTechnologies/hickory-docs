import {planWorkspaceEdit,sourceChangeOffset,type ChangePlan,type SourceReplacement,type SourceSnapshot} from './ChangePlan';
import {semanticPath} from './Intelligence';
import {prepareEditorChanges} from '../editor/textInput';
import type {SnippetField} from './SnippetExpansion';
import {beginSnippet,completeSnippet,nestSnippet,type SnippetScope,type SnippetSession} from './SnippetSession';
import {beginParallelSnippet,rebaseParallelSnippet,type ParallelSnippet} from './ParallelSnippet';
import {utf16ToPosition} from '../lsp/positions';
export interface CompletionExpansion {text:string;selection?:{from:number;to:number};fields?:SnippetField[]}
export interface CompletionDraft {path:string;before:string;plan:ChangePlan;insertionFrom:number;selection:{from:number;to:number};fields:SnippetField[];continuing?:SnippetSession;primary?:SourceReplacement;additional?:SourceReplacement[]}
export interface CapturedCompletion {item:Record<string, unknown>;from:number;to:number;prefixFrom?:number;expansion?:CompletionExpansion}
export function completionInsertion(item:unknown):string {
 const value=item as Record<string,unknown>|null;if(!value||typeof value!=='object'||typeof value.label!=='string')throw new Error('Malformed completion');
 const edit=value.textEdit as Record<string,unknown>|undefined;
 if(edit!==undefined&&(!edit||typeof edit!=="object"||Array.isArray(edit)))throw new Error("Malformed completion edit");
 const text=edit?edit.newText:value.insertText??value.label;
 if(typeof text!=='string')throw new Error('Missing completion insertion text');return text;
}
const privateDraftUri = (uri:string) => /^hick-draft:\/\/\/[0-9a-f]{32}\.md$/.test(uri);
function planCompletionEdits(title:string, uri:string, path:string, snapshot:SourceSnapshot, replacements:SourceReplacement[]):ChangePlan {
  if (privateDraftUri(uri)) {
    if (replacements.length > 10000) throw new Error("Completion exceeds 10,000 replacements in the draft.");
    const edits = replacements.slice().sort((a,b) => a.from - b.from || a.to - b.to);
    if (edits.some((edit,index) => index > 0 && edit.from === edits[index - 1].from)) throw new Error("Overlapping draft completion edits.");
    const {text:before} = snapshot;
    const prepared = prepareEditorChanges(before, edits.map(edit => ({from:edit.from,to:edit.to,insert:edit.text})));
    if ("reason" in prepared) throw new Error(prepared.reason);
    return {title, patches:before === prepared.expected ? [] : [{path,before,after:prepared.expected,edits}]};
  }
  const changes = replacements.map(edit => ({
    range:{start:utf16ToPosition(snapshot.text,edit.from),end:utf16ToPosition(snapshot.text,edit.to)}, newText:edit.text,
  }));
  return planWorkspaceEdit(title,{changes:{[uri]:changes}},new Map([[path,snapshot]]),true);
}

export function planCompletion(uri:string,item:unknown,snapshot:SourceSnapshot,from:number,to:number,expansion?:CompletionExpansion,insertAtCaret=false,punctuation?:string):CompletionDraft {
 const source=snapshot.text;if(!snapshot.writable)throw new Error("Completion source is generated, read-only or saving");
 const value=item as Record<string,unknown>|null,path=privateDraftUri(uri)?uri:semanticPath(uri);if(!path||!value||typeof value!=='object')throw new Error('Unsupported completion source identity');
 if(value.command!==undefined&&value.command!==null)throw new Error('This completion requires a provider command; no edits were applied.');
 const format=value.insertTextFormat===undefined?1:value.insertTextFormat;if(format!==1&&format!==2)throw new Error('Unsupported completion insertion format');
 const rawText=completionInsertion(value);if(format===2&&!expansion)throw new Error('Snippet expansion unavailable; no edits were applied.');
 let inserted: CompletionExpansion = format === 2 ? expansion! : { text: rawText };
 const validateOffset=(text:string,offset:number)=>{if(!Number.isSafeInteger(offset)||offset<0||offset>text.length)throw new Error('Invalid completion selection');sourceChangeOffset(text,utf16ToPosition(text,offset));};
 validateOffset(source,from);validateOffset(source,to);if(from>to)throw new Error('Completion fallback runs backwards');
 const edit=value.textEdit as Record<string,unknown>|undefined;
 if(edit){if(edit.range!==undefined&&(edit.insert!==undefined||edit.replace!==undefined))throw new Error("Ambiguous completion edit");const range=(edit.range ?? (insertAtCaret ? edit.insert ?? edit.replace : edit.replace)) as {start?:unknown;end?:unknown}|undefined;if(!range)throw new Error('Missing completion range');from=sourceChangeOffset(source,range.start);to=sourceChangeOffset(source,range.end);if(from>to)throw new Error('Completion range runs backwards');}
 if (punctuation) {
  const { text, selection } = inserted;
  const beforeField = selection && selection.from >= punctuation.length &&
   text.slice(selection.from - punctuation.length, selection.from) === punctuation;
  if (!text.endsWith(punctuation) && !beforeField && !source.startsWith(punctuation, to)) {
   const end = text.length + punctuation.length;
   inserted = {
    ...inserted, text: text + punctuation,
    selection: selection?.from === text.length && selection.to === text.length ? { from: end, to: end } : selection,
    fields: inserted.fields?.map(field => field.index === 0 && field.from === text.length && field.to === text.length
     ? { ...field, from: end, to: end } : field),
   };
  }
 }
 let additions:SourceReplacement[]=[];
 if(value.additionalTextEdits!==undefined){if(!Array.isArray(value.additionalTextEdits))throw new Error('Malformed additional completion edits');
  additions=value.additionalTextEdits.map(raw=>{const edit=raw as {range?:{start?:unknown;end?:unknown};newText?:unknown}|null;if(!edit?.range||typeof edit.newText!=='string')throw new Error('Malformed additional completion edit');const change={from:sourceChangeOffset(source,edit.range.start),to:sourceChangeOffset(source,edit.range.end),text:edit.newText};if(change.from>change.to)throw new Error('Additional completion edit runs backwards');return change;});
 }
 const unique=additions.filter((edit,index)=>additions.findIndex(other=>other.from===edit.from&&other.to===edit.to&&other.text===edit.text)===index);
 // A completion names its primary edit explicitly. Imports inserted at its
 // start precede that insertion, in the provider's declared additional order.
 const prefix=unique.filter(edit=>edit.from===from&&edit.to===from).map(edit=>edit.text).join('');
 const others=unique.filter(edit=>edit.from!==from||edit.to!==from),primary={from,to,text:prefix+inserted.text};
 const plan=planCompletionEdits(`Complete ${String(value.label)}`,uri,path,snapshot,[primary,...others]);
 const delta=others.filter(edit=>edit.from<from).reduce((sum,edit)=>sum+edit.text.length-(edit.to-edit.from),0),insertionFrom=from+delta+prefix.length;
 const selected=inserted.selection??{from:inserted.text.length,to:inserted.text.length};validateOffset(inserted.text,selected.from);validateOffset(inserted.text,selected.to);if(selected.from>selected.to)throw new Error('Completion selection runs backwards');
 const fields=(inserted.fields??[]).map(field=>{validateOffset(inserted.text,field.from);validateOffset(inserted.text,field.to);if(field.from>field.to)throw new Error('Invalid snippet field');return {...field,from:insertionFrom+field.from,to:insertionFrom+field.to};});
 return {path,before:source,plan,insertionFrom,fields,primary:{from,to,text:inserted.text},additional:unique,selection:{from:insertionFrom+selected.from,to:insertionFrom+selected.to}};
}
type DesktopLinkedField = {
  from: number; to: number; index: number; id: number; parent: number;
  transform?: SnippetField["transform"]; scopeExit?: boolean;
};
type DesktopLinkedContext = {
  anchor: number; active: number; fields: DesktopLinkedField[]; scopes: SnippetScope[];
};

// The host owns the actual selection. Decode its retained field state for the
// same snippet planner used by the browser, then send the next state back
// with the replacements. The native revision and caret ticket still admit it.
function desktopLinkedFields(session: SnippetSession): DesktopLinkedField[] {
  const exits = new Set(session.scopes?.map(scope => scope.exitIndex));
  return session.fields.map(({ from, to, index, id, parent, transform }) =>
    ({ from, to, index, id: id! + 1, parent: parent == null ? 0 : parent + 1,
      ...(transform ? { transform } : {}), ...(exits.has(index) ? { scopeExit: true } : {}) }))
    .sort((left, right) => left.from - right.from);
}

export function desktopLinkedContext(raw: string, source: string, caret: number) {
  if (raw.length > 2_097_152) return;
  let value: DesktopLinkedContext;
  try { value = JSON.parse(raw); } catch { return; }
  if (!value || !Number.isSafeInteger(value.anchor) || value.anchor < 0 || value.anchor > source.length ||
      !Number.isSafeInteger(value.active) || value.active <= 0 || !Array.isArray(value.fields) ||
      value.fields.length > 4096 || value.fields.some(field => !field || typeof field !== "object") ||
      !Array.isArray(value.scopes) || value.scopes.length > 32 ||
      value.scopes.some(scope => !scope || !Array.isArray(scope.order))) return;
  const from = Math.min(value.anchor, caret), to = Math.max(value.anchor, caret);
  const fields = value.fields.map(({id, parent, from, to, index, transform}) =>
    ({id: id - 1, parent: parent ? parent - 1 : null, from, to, index, transform: transform ?? undefined, choices: []}));
  const scopes = value.scopes.map(scope => ({ ...scope, exitId: scope.exitId - 1, outerCurrent: scope.outerCurrent - 1 }));
  const base = beginSnippet(source, fields);
  const current = fields.find(field => !field.transform && field.index === value.active && field.from <= from && field.to >= to);
  if (!base || !current) return;
  const session: SnippetSession = { ...base, active: value.active, current: current.id, scopes };
  return { from, to, fieldFrom: current.from, session };
}

export function planDesktopLinkedCompletion(uri: string, path: string, item: unknown, snapshot: SourceSnapshot,
  from: number, context: NonNullable<ReturnType<typeof desktopLinkedContext>>,
  expansion: CompletionExpansion | undefined, insert: boolean) {
  const draft = planCompletion(uri, item, snapshot, from, context.to, expansion, insert);
  if (draft.path !== path || !draft.primary || draft.primary.from > context.from || draft.primary.to < context.to)
    throw Error("Completion no longer matches the linked selection.");
  const {session} = context;
  const fields = expansion?.fields ?? [];
  const input = fields.length ? nestSnippet(session, snapshot.text, draft.primary, draft.additional ?? [], fields)
    : completeSnippet(session, snapshot.text, draft.primary, draft.additional ?? []);
  if (!input) throw Error("The completion could not preserve the linked fields.");
  return {
    edits: input.edits,
    caret: input.selection.to,
    fields: desktopLinkedFields(input.session),
    linked: {
      anchor: input.selection.from,
      active: input.session.active,
      scopes: (input.session.scopes ?? []).map(scope =>
        ({ ...scope, exitId: scope.exitId + 1, outerCurrent: scope.outerCurrent + 1 })),
    },
  };
}

export function planDesktopCompletion(uri: string, path: string, item: unknown, snapshot: SourceSnapshot,
  from: number, caret: number, expansion: CompletionExpansion | undefined, insert: boolean, punctuation?: string) {
  const draft = planCompletion(uri, item, snapshot, from, caret, expansion, insert, punctuation);
  if (draft.path !== path || !draft.primary || draft.primary.from > caret || draft.primary.to < caret)
    throw Error("Completion no longer matches the caret.");
  const patch = draft.plan.patches[0];
  const after = patch?.after ?? snapshot.text;
  if (draft.fields.some(field => field.index > 0)) {
    const session = beginSnippet(after, draft.fields);
    const first = session?.fields.find(field => field.id === session.current);
    if (!session || !first) throw Error("The linked completion fields are invalid.");
    // Native validation checks both the range and the declared parent. Zero
    // represents a root, so even provider ID zero needs a nonzero wire ID.
    const fields = desktopLinkedFields(session);
    return { edits: patch?.edits ?? [], caret: first.to, typed: "", fields };
  }
  if (draft.selection.from !== draft.selection.to) throw Error("The completion selection requires a linked field.");
  const selected = draft.selection.to;
  return { edits: patch?.edits ?? [], caret: selected, typed: punctuation && after.endsWith(punctuation, selected) ? punctuation : "" };
}

function prepareCompletionGroup(uri:string,snapshot:SourceSnapshot,captures:readonly CapturedCompletion[]) {
 const first = captures[0];
 if (!first || captures.length < 2 || captures.length > 16) throw new Error("Select 2 to 16 carets for a completion group.");
 const source = snapshot.text;
 const snippets = first.item.insertTextFormat === 2;
 if (captures.some(({item}) => item.textEdit === undefined)) {
  const prefix = first.prefixFrom === undefined ? undefined : source.slice(first.prefixFrom,first.to);
  if (prefix === undefined || captures.some(({from,to,prefixFrom}) =>
   from !== to || prefixFrom === undefined || source.slice(prefixFrom,to) !== prefix)) {
   throw new Error("Implicit completion ranges require the same identifier prefix at each caret.");
  }
 }
 const drafts = captures.map(({item,from,to,prefixFrom,expansion}) => {
  if ((item.insertTextFormat === 2) !== snippets || (!snippets && item.kind === 15)) {
   throw new Error("The carets must agree on the completion format.");
  }
  const draft = planCompletion(uri,item,snapshot,prefixFrom ?? from,to,expansion);
  const primary = draft.primary!;
  if (primary.from > from || primary.to < to) throw new Error("A completion range does not cover its captured selection.");
  return {primary,additional:draft.additional!,path:draft.path,fields:expansion?.fields ?? []};
 });
 const expected = drafts[0];
 const additional = JSON.stringify(expected.additional);
 if (drafts.some(draft => (!snippets && draft.primary.text !== expected.primary.text) || JSON.stringify(draft.additional) !== additional)) {
  throw new Error("The completions disagree about their replacement or shared edits.");
 }
 const byStart = new Map(drafts.map((draft,index) => [draft.primary.from,index]));
 if (byStart.size !== drafts.length) throw new Error("Completion ranges overlap.");
 const prefixes = new Map<number,string>();
 const edits = expected.additional.filter(edit => {
  if (edit.from !== edit.to || !byStart.has(edit.from)) return true;
  prefixes.set(edit.from,(prefixes.get(edit.from) ?? "") + edit.text);
  return false;
 });
 for (const {primary} of drafts) {
  const text = (prefixes.get(primary.from) ?? "") + primary.text;
  if (edits.some(edit => edit.from === primary.from)) throw new Error("Completion ranges overlap with a shared edit.");
  edits.push({...primary,text});
 }
 edits.sort((a,b) => a.from - b.from || a.to - b.to);
 const plan = planCompletionEdits(`Complete ${first.item.label}`,uri,expected.path,snapshot,edits);
 const carets: number[] = [];
 const starts: number[] = [];
 let delta = 0;
 for (const edit of edits) {
  const index = byStart.get(edit.from);
  if (index !== undefined) {
   starts[index] = edit.from + delta + (prefixes.get(edit.from)?.length ?? 0);
   carets[index] = edit.from + delta + edit.text.length;
  }
  delta += edit.text.length - (edit.to - edit.from);
 }
 return {plan,carets,starts,drafts,snippets};
}

export function preflightSnippetGroup(uri:string,snapshot:SourceSnapshot,captures:readonly CapturedCompletion[]):void {
 // Only the provider edit roles are needed before the optional clipboard read.
 // Field expansion and final caret geometry are admitted against the full draft later.
 prepareCompletionGroup(uri,snapshot,captures.map(capture=>({...capture,expansion:{text:''}})));
}

export function planCompletionGroup(uri:string,snapshot:SourceSnapshot,captures:readonly CapturedCompletion[],primaryIndex=0): {plan:ChangePlan;carets:number[];parallel?:ParallelSnippet} {
 const {plan,carets,starts,drafts,snippets} = prepareCompletionGroup(uri,snapshot,captures);
 if (snippets) {
  const prepared = beginParallelSnippet(snapshot.text,drafts.map(({primary,fields}) => ({...primary,fields})),primaryIndex);
  const parallel = prepared && rebaseParallelSnippet(prepared.state,plan.patches[0]?.after ?? snapshot.text,starts);
  if (!parallel) throw new Error("The complete snippet group cannot retain its fields and selections.");
  return {plan,carets,parallel};
 }
 if (new Set(carets).size !== drafts.length) throw new Error("The completion would merge distinct carets.");
 return {plan,carets};
}
