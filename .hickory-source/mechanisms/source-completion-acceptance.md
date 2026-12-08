<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Accept a complete source completion through the existing popup

For maintainers changing source completion behavior independently of popup and editor rendering.

## Observe asynchronous acceptance independently of a popup

A popup acceptance can begin a source-bound resolver job. Keep its latest identity, cancellation signal and observed outcome separate from whether the native popup is open. Read returns a copy; a superseded job cannot update the current observation. Escape or the invoking agent signal cancels pending acceptance. A waiter resolves only when the acceptance is applied or unavailable, so an agent does not treat popup acceptance as a committed edit. Saved and verified remain false for this draft-only operation.

<ui:copy id="completion-acceptance-observation">
import type {EditorView} from '@codemirror/view';
export interface CompletionAcceptance {job:string;phase:'resolving'|'applying'|'applied'|'unavailable';message:string;applied:boolean;source_changed:boolean;saved:false;verified:false}
interface PendingAcceptance {value:CompletionAcceptance;cancelled:boolean;promise:Promise<CompletionAcceptance>;update:(change:Partial<CompletionAcceptance>)=>void;cancel:(message:string)=>boolean}
const latest=new WeakMap<EditorView,PendingAcceptance>(),acceptingSignals=new WeakMap<EditorView,AbortSignal>();
export function withCompletionAcceptanceSignal<T>(view:EditorView,signal:AbortSignal,accept:()=>T):T {acceptingSignals.set(view,signal);try{return accept();}finally{acceptingSignals.delete(view);}}
export function readCompletionAcceptance(view:EditorView):CompletionAcceptance|null {const value=latest.get(view)?.value;return value?{...value}:null;}
export function waitCompletionAcceptance(view:EditorView,job:string):Promise<CompletionAcceptance> {const current=latest.get(view);return current?.value.job===job?current.promise:Promise.reject(new Error('Completion acceptance was superseded.'));}
export function cancelCompletionAcceptance(view:EditorView):boolean {return latest.get(view)?.cancel('Completion cancelled.')??false;}
export function beginCompletionAcceptance(view:EditorView,notice:(message:string)=>void=()=>{}) {
 const previous=latest.get(view);if(previous&&previous.value.phase==='resolving'){previous.cancelled=true;previous.update({phase:'unavailable',message:'Superseded by a newer completion.'});}
 const signal=acceptingSignals.get(view),value:CompletionAcceptance={job:crypto.randomUUID(),phase:'resolving',message:'Resolving completion…',applied:false,source_changed:false,saved:false,verified:false};
 let settle!:(value:CompletionAcceptance)=>void;
 const promise=new Promise<CompletionAcceptance>(resolve=>{settle=resolve;});
 const onAbort=()=>{entry.cancel('Completion cancelled.');};
 const entry:PendingAcceptance={value,cancelled:false,promise,update:change=>{Object.assign(value,change);if(value.phase==='applied'||value.phase==='unavailable'){signal?.removeEventListener('abort',onAbort);settle({...value});}},cancel:message=>{if(value.phase!=='resolving')return false;entry.cancelled=true;entry.update({phase:'unavailable',message});if(latest.get(view)===entry)notice(message);return true;}};
 latest.set(view,entry);signal?.addEventListener('abort',onAbort,{once:true});if(signal?.aborted)onAbort();
 return {job:value.job,cancelled:()=>entry.cancelled,current:()=>latest.get(view)===entry,update:(change:Partial<CompletionAcceptance>)=>{if(latest.get(view)===entry||change.phase==='applied'||change.phase==='unavailable')entry.update(change);}};
}
</ui:copy>

<ui:file path="apps/web/src/lsp/completionAcceptance.ts"><ui:paste select="#completion-acceptance-observation"/></ui:file>

## Prepare and commit one complete browser transaction

An optional source-editor adapter retains the actual native choice and query selection, resolves through its producing client and rechecks attachment, source, selection, provider, permissions, saving and composition before planning. An offered query and its pending acceptance retain the original document object and the shared editor-input intent token. Source edits, undo and cursor round trips advance that token; harmless popup/capability effects preserve it. Equal bytes or a restored cursor cannot revive an old query. The whole source/import plan passes the shared input guard and transaction preparation before one synchronous update with isolated undo. A following selection-only transaction in that same update records the final selection for CodeMirror redo; it adds no second document edit or separate undo step. Guarded no-op selection is supported; a late or replaced job cannot write source or overwrite a newer status.

For a completion at up to 16 carets, retain the main popup choice
and independently query and resolve the unique matching offer at every peer.
Check the exact source hash, revision and distinct opaque provider tokens.
The drafts planner requires disjoint primary edits and a single agreed set
of additional edits. Submit the resulting text and all carets through the
same editor transaction. Snippet offers share one clock and random capture.
Each selection receives its authored ordinal. Validate the first replies
before sharing one clipboard read with the peers whose tokens requested
it. The transaction installs one parallel field session and the editor's
history retains the full original and resulting selections.

An active template group retains its own selections and linked fields. A
separate ordinary completion waits until that template has finished.

Provider edits, snippet fields and retained source hashes use authored UTF-16 coordinates. The browser converts popup replacement offsets to authored positions once, prepares the entire raw edit with its line-ending proof, then maps only the final caret back into the display. Applied status and Undo/Redo checks compare exact authored bytes, including mixed line endings.

An editor with automatic persistence can install the prepared transactions
through its save owner. Authored changes and activation of linked fields require
a private draft before dispatch. A source-equal ordinary completion changes
only the selection and needs no change to the save mode.

Commit punctuation belongs to the same draft as the primary replacement and
its imports. The input handler offers it only for the selected provider row.
While the provider resolves that row, another typed character takes over
and keeps the punctuation as ordinary text. A failed resolution can also
restore the literal character while the original draft and caret still apply.

<ui:copy id="completion-acceptance-browser">
import {isolateHistory} from '@codemirror/commands';
import {EditorSelection,EditorState,type Transaction} from '@codemirror/state';
import {EditorView} from '@codemirror/view';
import {closeCompletion,pickedCompletion,CompletionContext,type Completion} from '@codemirror/autocomplete';
import type {CompletionItem} from '../lsp/client';
import {completionPunctuation,lspCompletion,punctuationContinuation,usesInsertRange,withCommitPunctuation,wordBefore} from '../lsp/completion';
import {beginCompletionAcceptance} from '../lsp/completionAcceptance';
import {prepareEditorChanges} from '../editor/textInput';
import {planCompletion,planCompletionGroup,preflightSnippetGroup,type CapturedCompletion,type CompletionDraft} from './CompletionPlan';
import {sourceDigest} from '../lsp/diagnosticRevision';
import {completionExpansion} from './SnippetExpansion';
import {bindSnippetVariables,captureSnippetClipboard,captureSnippetVariables,snippetContextNotice,snippetRequestsClipboard,type SnippetVariableSnapshot} from './SnippetContext';
import {sourceSnippetEffect,continueSourceSnippetCompletion,readSourceSnippet,readParallelSourceSnippet,readSourceEditorIntent,parallelCompletionSelection} from './SourceSnippets';
import {authoredSource,authoredOffset,editorOffsetIn,authoredChanges} from './SourceText';
export interface SourceCompletionAdapter {
 uri:string;resolve:(item:CompletionItem)=>Promise<CompletionItem>;current:()=>boolean;writable:()=>boolean;notice:(text:string)=>void;
 group?:{query:(offset:number,source:string)=>Promise<CompletionItem[]>;resolve:(item:CompletionItem)=>Promise<CompletionItem>};
 commit?:(view:EditorView,transactions:readonly Transaction[],requiresPrivateDraft:boolean)=>void;
}
const querySnapshots=new WeakMap<EditorState,{source:string;selection:EditorState['selection'];document:EditorState['doc'];intent:symbol|undefined}>();
export function sourceCompletion(item:CompletionItem,context:CompletionContext,adapter:SourceCompletionAdapter):Completion {
 let snapshot=querySnapshots.get(context.state);
 if(!snapshot){snapshot={source:authoredSource(context.state),selection:context.state.selection,document:context.state.doc,intent:readSourceEditorIntent(context.state)};querySnapshots.set(context.state,snapshot);}
 const {source,selection,document,intent}=snapshot,original=structuredClone(item);
 const label=typeof item.filterText==='string'?item.filterText:item.label;
 const choice: Completion = {
  ...lspCompletion(item), label, ...(label !== item.label ? { displayLabel: item.label } : {}),
  apply(view, completion, from, to) {
   closeCompletion(view);
   try {
    void acceptSourceCompletion(view, original, source, selection, authoredOffset(view.state, from), authoredOffset(view.state, to),
     { ...adapter, current: () => adapter.current() && view.state.doc === document && readSourceEditorIntent(view.state) === intent },
     completion, usesInsertRange(view), completionPunctuation(view));
   } catch (error) { adapter.notice(error instanceof Error ? error.message : String(error)); }
  },
 };
 return withCommitPunctuation(choice, item.commitCharacters, view => adapter.current() && adapter.writable() &&
  view.state.doc === document && readSourceEditorIntent(view.state) === intent);
}

function offerIdentity(item:CompletionItem) {
 const details = item.labelDetails as {detail?:unknown;description?:unknown} | undefined;
 return JSON.stringify([item.label,item.kind,item.detail,details?.detail,details?.description]);
}

function groupProof(item:CompletionItem,hash:string,revision?:string) {
 const data = item.data as {hickory_completion?:unknown;hickory_context?:{source_hash?:unknown;source_revision?:unknown}} | undefined;
 const token = data?.hickory_completion, context = data?.hickory_context;
 const currentRevision = context?.source_revision;
 if (item.command != null) throw new Error("Completion groups require provider edits without commands.");
 if (typeof token !== "string" || !token || context?.source_hash !== hash || typeof currentRevision !== "string"
   || !/^[a-f0-9]{64}$/.test(currentRevision) || (revision !== undefined && currentRevision !== revision)) {
  throw new Error("Completion proof changed across carets. Request the completions again.");
 }
 return {token,revision:currentRevision,context};
}

async function resolveCompletionGroup(state:EditorState,source:string,item:CompletionItem,adapter:SourceCompletionAdapter,valid:()=>boolean) {
 const session = adapter.group;
 if (!session || state.selection.ranges.length > 16) throw new Error("Choose 2 to 16 supported carets for a completion group.");
 const selections = state.selection.ranges.map(range => {
  const prefix = range.empty ? wordBefore(new CompletionContext(state,range.head,true)) : null;
  return {
   from:authoredOffset(state,range.from),to:authoredOffset(state,range.to),head:authoredOffset(state,range.head),
   ...(prefix ? {prefixFrom:authoredOffset(state,prefix.from)} : {}),
  };
 });
 const snapshot = captureSnippetVariables();
 const hash = await sourceDigest(source);
 const requireCurrent = () => { if (!valid()) throw new Error("Source, carets or provider changed. Request completions again."); };
 requireCurrent();
 const proof = groupProof(item,hash);
 const seen = new Set<string>();
 const captures: CapturedCompletion[] = [];
 const demands = new Map<number,CompletionItem>();
 const main = state.selection.mainIndex;
 const identity = offerIdentity(item);
 async function resolvePeer(offered:CompletionItem,index:number,values:SnippetVariableSnapshot) {
  const {from,to} = selections[index];
  const offeredProof = groupProof(offered,hash,proof.revision);
  const context = await bindSnippetVariables(source,from,to,offeredProof.context,values,{index,count:selections.length});
  requireCurrent();
  const data = offered.data as Record<string,unknown>;
  const resolved = await session!.resolve({...structuredClone(offered),data:{...data,hickory_context:context}});
  requireCurrent();
  const returned = groupProof(resolved,hash,proof.revision);
  const demand = snippetRequestsClipboard(resolved);
  if (resolved.label !== item.label || (demand
    ? resolved.insertTextFormat !== 2 || values.clipboard !== null || seen.has(returned.token)
      || Object.hasOwn(resolved.data as object,'hickory_snippet')
    : returned.token !== offeredProof.token)) {
   throw new Error("The provider returned a different completion. Request the completions again.");
  }
  if (demand) {
   seen.add(returned.token);
   demands.set(index,resolved);
  }
  return resolved;
 }
 for (const index of [main,...selections.keys()].filter((index,offset) => offset === 0 || index !== main)) {
  const selection = selections[index];
  const matching = index === main ? [item] : (await session.query(selection.head,source)).filter(candidate => offerIdentity(candidate) === identity);
  requireCurrent();
  if (matching.length !== 1) throw new Error("A caret has no unique matching completion. Choose a different completion.");
  const offer = groupProof(matching[0],hash,proof.revision);
  if (seen.has(offer.token)) throw new Error("Each caret requires its own provider completion offer.");
  seen.add(offer.token);
  const resolved = await resolvePeer(matching[0],index,snapshot);
  captures[index] = {item:resolved,...selection};
 }
 const format = captures[0].item.insertTextFormat ?? 1;
 if ((format !== 1 && format !== 2) || captures.some(({item}) => (item.insertTextFormat ?? 1) !== format)) {
  throw new Error("The carets must agree on the completion format.");
 }
 const budget = {work:0};
 for (const [index,capture] of captures.entries()) {
  if (!demands.has(index)) capture.expansion = completionExpansion(capture.item,budget);
 }
 if (demands.size) {
  preflightSnippetGroup(adapter.uri,{text:source,writable:adapter.writable()},captures);
  const clipboard = await captureSnippetClipboard();
  requireCurrent();
  const edit = (item:CompletionItem) => JSON.stringify([item.textEdit,item.insertText,item.additionalTextEdits]);
  for (const [index,pending] of demands) {
   const resolved = await resolvePeer(pending,index,{...snapshot,clipboard});
   if (resolved.insertTextFormat !== format || edit(resolved) !== edit(pending)) {
    throw new Error("The clipboard reply changed the completion edit.");
   }
   captures[index].item = resolved;
   captures[index].expansion = completionExpansion(resolved,budget);
  }
 }
 const notice = [...new Set(captures.map(({item}) => snippetContextNotice(item)).filter(Boolean))].join(' · ');
 return {...planCompletionGroup(adapter.uri,{text:source,writable:adapter.writable()},captures,main),notice};
}

export async function acceptSourceCompletion(view:EditorView,item:CompletionItem,source:string,selection:EditorState['selection'],from:number,to:number,adapter:SourceCompletionAdapter,completion?:Completion,insertAtCaret=false,punctuation?:string):Promise<void> {
 const request=beginCompletionAcceptance(view,adapter.notice),snippetContext=readSourceSnippet(view),document=view.state.doc,intent=readSourceEditorIntent(view.state);
 const parallelContext=readParallelSourceSnippet(view.state);
 let expectedAfter:string|undefined,preparedState:EditorState|undefined;
 const valid=()=>!request.cancelled()&&request.current()&&readSourceSnippet(view)===snippetContext&&readParallelSourceSnippet(view.state)===parallelContext&&view.state.doc===document&&readSourceEditorIntent(view.state)===intent&&adapter.current()&&view.dom.isConnected&&authoredSource(view.state)===source&&view.state.selection.eq(selection)&&adapter.writable()&&!view.composing&&!view.state.readOnly&&view.state.facet(EditorView.editable);
 const report=(text:string)=>{if(request.current())adapter.notice(text);};
 try {
  if(request.cancelled())return;
  if(view.composing)throw new Error('Finish composition before accepting this completion.');
  if(!valid())throw new Error('Completion is out of date or source is unavailable. Request completions again.');
  report('Resolving completion…');
  let draft:CompletionDraft|undefined,group:Awaited<ReturnType<typeof resolveCompletionGroup>>|undefined,contextNotice='';
  if (selection.ranges.length > 1) {
   if (snippetContext || parallelContext) throw new Error('Finish editing the template before accepting a completion group.');
   group = await resolveCompletionGroup(view.state,source,item,adapter,valid);
   contextNotice = group.notice;
  } else {
   const resolved=await adapter.resolve(structuredClone(item));
   if(!request.current()||request.cancelled())return;
   if(view.composing)throw new Error('Finish composition, then request completions again.');
   if(!valid())throw new Error('Source, cursor or provider changed. Request completions again.');
   contextNotice=snippetContextNotice(resolved);
   draft=continueSourceSnippetCompletion(view,planCompletion(adapter.uri,resolved,{text:source,writable:adapter.writable()},from,to,completionExpansion(resolved),insertAtCaret,punctuation));
  }
  const patch=(group?.plan ?? draft!.plan).patches[0],after=patch?.after??source,changes=(patch?.edits??[]).map(edit=>({from:edit.from,to:edit.to,insert:edit.text}));
  const input=prepareEditorChanges(source,changes);if('reason' in input)throw new Error(input.reason);
  if(!valid())throw new Error('Source, cursor or provider changed. Request completions again.');
  const raw=authoredChanges(view.state,changes),rawEffects=raw.effects?[raw.effects].flat():[];
  const linked = group?.parallel ? parallelCompletionSelection(group.parallel) : null;
  if (group?.parallel && !linked) throw new Error('The editor cannot retain every snippet selection.');
  const resultSelection = linked?.selection ?? (group
   ? EditorSelection.create(group.carets.map(caret=>EditorSelection.cursor(editorOffsetIn(after,caret))),selection.mainIndex)
   : EditorSelection.single(editorOffsetIn(after,draft!.selection.from),editorOffsetIn(after,draft!.selection.to)));
  const effect = linked?.effect ?? (draft ? sourceSnippetEffect(draft,after) : undefined);
  const transaction=view.state.update({...raw,selection:resultSelection,effects:effect?[...rawEffects,effect]:rawEffects,annotations:[isolateHistory.of('full'),...(completion?[pickedCompletion.of(punctuation ? punctuationContinuation(completion) : completion)]:[])],userEvent:'input.complete',filter:false});
  if(authoredSource(transaction.state)!==after || (group?.parallel && readParallelSourceSnippet(transaction.state)!==group.parallel))throw new Error('Editor could not prepare the complete completion. Request again.');
  // CodeMirror records the redo selection from a following selection event;
  // otherwise it maps the old caret through the replacement and loses fields.
  const retainedSelection=after!==source?transaction.state.update({selection:transaction.newSelection,userEvent:'select.complete',filter:false}):null;
  const transactions=retainedSelection?[transaction,retainedSelection]:[transaction];
  expectedAfter=after;preparedState=transactions.at(-1)!.state;request.update({phase:'applying'});
  if(adapter.commit)adapter.commit(view,transactions,after!==source||effect?.value!=null);
  else view.update(transactions);
  const applied=authoredSource(view.state)===after;
  request.update({phase:applied?'applied':'unavailable',applied,source_changed:applied&&source!==after,message:applied?'Completion applied to draft.':'Editor could not reflect the complete completion. Inspect the current draft.'});
  report(applied?((source!==after?'Completion applied · draft':'Completion selected')+(contextNotice?' · '+contextNotice:'')):'Editor could not reflect the complete completion. Inspect the current draft.');
 }catch(error){if((request.current()||expectedAfter!==undefined)&&!request.cancelled()){const applied=expectedAfter!==undefined&&authoredSource(view.state)===expectedAfter&&(expectedAfter!==source||view.state===preparedState),message=error instanceof Error?error.message:String(error);request.update({phase:'unavailable',message,applied,source_changed:applied&&source!==expectedAfter});report(message);}}
}
</ui:copy>

<ui:file path="apps/web/src/simple/SourceCompletion.ts"><ui:paste select="#completion-acceptance-browser"/></ui:file>

## Check browser intent and atomic draft application

Held resolvers keep the source readable and unchanged until complete. Apply primary/import edits with one undo, map the caret, reject source changes and composition, retire older choices and settle cancellation before a late reply.

<ui:copy id="source-completion-browser-witness">
import {expect,it} from 'vitest';
import {EditorSelection,EditorState} from '@codemirror/state';
import {EditorView} from '@codemirror/view';
import {history,undo,redo} from '@codemirror/commands';
import {acceptSourceCompletion,sourceCompletion,type SourceCompletionAdapter} from './SourceCompletion';
import {readCompletionAcceptance,waitCompletionAcceptance,cancelCompletionAcceptance,withCompletionAcceptanceSignal} from '../lsp/completionAcceptance';
import type {CompletionItem} from '../lsp/client';
import {sourceDigest} from '../lsp/diagnosticRevision';
import {CompletionContext} from '@codemirror/autocomplete';
import {sourceSnippets,dispatchSourceSnippetTransactions,applyParallelSourceSnippet,readParallelSourceSnippet,readSourceEditorIntent} from './SourceSnippets';
import {sourceText,authoredSource,editorOffsetIn} from './SourceText';
import snippetVectors from '../../../simple-contract/snippet-expansion-cases.json';
function held(){let resolve!:(value:CompletionItem)=>void;const promise=new Promise<CompletionItem>(done=>{resolve=done;});return {promise,resolve};}
function fixture(source='va\n',caret=2){const parent=document.body.appendChild(document.createElement('div'));const view=new EditorView({dispatchTransactions:dispatchSourceSnippetTransactions,state:EditorState.create({doc:source,selection:{anchor:editorOffsetIn(source,caret)},extensions:[EditorState.allowMultipleSelections.of(true),history(),sourceText(source),sourceSnippets({writable:()=>true,notice:()=>{}})]}),parent});return {view,close:()=>{view.destroy();parent.remove();}};}
const raw={label:'value',data:{hickory_completion:'held'}};
function resolved(text='value'):CompletionItem {return {...raw,textEdit:{range:{start:{line:0,character:0},end:{line:0,character:2}},newText:text},additionalTextEdits:[{range:{start:{line:0,character:0},end:{line:0,character:0}},newText:'# import\n'}]};}
it('waits for the whole resolved import edit, commits one undo and maps the caret',async()=>{
 const {view,close}=fixture(),pending=held(),notices:string[]=[];
 try{const work=acceptSourceCompletion(view,raw,'va\n',view.state.selection,0,2,{uri:'hick:///a.py',resolve:()=>pending.promise,current:()=>true,writable:()=>true,notice:value=>notices.push(value)});
  const before=readCompletionAcceptance(view)!;const finished=waitCompletionAcceptance(view,before.job);expect(before.phase).toBe('resolving');expect(view.state.doc.toString()).toBe('va\n');pending.resolve(resolved());await work;
  expect((await finished).phase).toBe('applied');expect(view.state.doc.toString()).toBe('# import\nvalue\n');expect(view.state.selection.main.head).toBe(14);expect(notices.at(-1)).toContain('draft');expect(undo(view)).toBe(true);expect(view.state.doc.toString()).toBe('va\n');expect(redo(view)).toBe(true);expect(view.state.doc.toString()).toBe('# import\nvalue\n');
 }finally{close();}
});
it('restores snippet field selection with complete imports on redo',async()=>{
 const {view,close}=fixture();try{
  const resolved=snippetVectors.cases[0].item as CompletionItem;
  await acceptSourceCompletion(view,raw,'va\n',view.state.selection,0,2,{uri:'hick:///a.py',resolve:async()=>resolved,current:()=>true,writable:()=>true,notice:()=>{}});
  expect(view.state.doc.toString()).toBe('#\n😀 + 😀\n');expect(view.state.selection.main.anchor).toBe(2);expect(view.state.selection.main.head).toBe(4);
  expect(undo(view)).toBe(true);expect(view.state.doc.toString()).toBe('va\n');expect(redo(view)).toBe(true);
  expect(view.state.doc.toString()).toBe('#\n😀 + 😀\n');expect(view.state.selection.main.anchor).toBe(2);expect(view.state.selection.main.head).toBe(4);
 }finally{close();}
});
it('accepts a source-equal completion without a fake source edit',async()=>{
 const {view,close}=fixture();try{await acceptSourceCompletion(view,raw,'va\n',view.state.selection,0,2,{uri:'hick:///a.py',resolve:async()=>({...resolved('va'),additionalTextEdits:[]}),current:()=>true,writable:()=>true,notice:()=>{}});expect(view.state.doc.toString()).toBe('va\n');expect(readCompletionAcceptance(view)).toMatchObject({phase:'applied',applied:true,source_changed:false});}finally{close();}
});
it('a newer choice owns the result and late older replies cannot overwrite it',async()=>{
 const {view,close}=fixture(),first=held(),second=held(),notices:string[]=[];let calls=0;
 const adapter:SourceCompletionAdapter={uri:'hick:///a.py',resolve:()=>++calls===1?first.promise:second.promise,current:()=>true,writable:()=>true,notice:value=>notices.push(value)};
 try{const selection=view.state.selection,a=acceptSourceCompletion(view,raw,'va\n',selection,0,2,adapter),old=waitCompletionAcceptance(view,readCompletionAcceptance(view)!.job),b=acceptSourceCompletion(view,raw,'va\n',selection,0,2,adapter);
  expect((await old).phase).toBe('unavailable');second.resolve(resolved('newer'));await b;const notice=notices.at(-1);first.resolve(resolved('older'));await a;expect(view.state.doc.toString()).toBe('# import\nnewer\n');expect(readCompletionAcceptance(view)?.phase).toBe('applied');expect(notices.at(-1)).toBe(notice);
 }finally{close();}
});
it('source edits and composition refuse both the primary and import portions',async()=>{
 const {view,close}=fixture(),pending=held();let calls=0;
 const adapter:SourceCompletionAdapter={uri:'hick:///a.py',resolve:()=>{calls++;return pending.promise;},current:()=>true,writable:()=>true,notice:()=>{}};
 try{const work=acceptSourceCompletion(view,raw,'va\n',view.state.selection,0,2,adapter);view.dispatch({changes:{from:0,insert:'# user\n'}});pending.resolve(resolved());await work;expect(view.state.doc.toString()).toBe('# user\nva\n');expect(readCompletionAcceptance(view)?.phase).toBe('unavailable');
  Object.defineProperty(view,'composing',{value:true,configurable:true});const before=view.state.doc.toString();await acceptSourceCompletion(view,raw,before,view.state.selection,0,2,adapter);expect(calls).toBe(1);expect(view.state.doc.toString()).toBe(before);
 }finally{close();}
});
it('retires a held peer completion after changing and restoring the secondary caret',async()=>{
 const source='va\nva\n',{view,close}=fixture(source),pending=held();
 try {
  const hash=await sourceDigest(source),context={source_hash:hash,source_revision:'a'.repeat(64)};
  const offer=(token:string):CompletionItem=>({label:'value',data:{hickory_completion:token,hickory_context:context}});
  const first=offer('first'),peer=offer('peer');
  const selections=(end:number)=>EditorSelection.create([EditorSelection.cursor(2),EditorSelection.cursor(end)]);
  const original=selections(5);
  view.dispatch({selection:original});
  let beginPeer!:()=>void;
  const resolvingPeer=new Promise<void>(resolve=>{beginPeer=resolve;});
  const work=acceptSourceCompletion(view,first,source,original,0,2,{
   uri:'hick:///a.py',current:()=>true,writable:()=>true,notice:()=>{},
   resolve:async()=>{throw new Error('Single-caret resolution was unexpected');},
   group:{query:async offset=>{expect(offset).toBe(5);return [peer];},resolve:async item=>{
    if((item.data as {hickory_completion:string}).hickory_completion==='first') return first;
    beginPeer();
    return pending.promise;
   }},
  });
  await resolvingPeer;
  view.dispatch({selection:selections(4)});
  view.dispatch({selection:original});
  pending.resolve(peer);
  await work;
  expect(authoredSource(view.state)).toBe(source);
  expect(view.state.selection.eq(original)).toBe(true);
  expect(readCompletionAcceptance(view)?.phase).toBe('unavailable');
  expect(undo(view)).toBe(false);
 } finally {close();}
});
it('reads the clipboard once after validating both grouped demands and shared edits',async()=>{
 const source='va\nva\n';
 const descriptor=Object.getOwnPropertyDescriptor(navigator,'clipboard');
 const phases:string[]=[];
 Object.defineProperty(navigator,'clipboard',{configurable:true,value:{readText:async()=>{phases.push('clipboard');return 'shared';}}});
 try {
  const hash=await sourceDigest(source),context={source_hash:hash,source_revision:'a'.repeat(64)};
  const offer=(token:string):CompletionItem=>({label:'value',data:{hickory_completion:token,hickory_context:context}});
  const syntax='${1:${CLIPBOARD}}$0';
  for(const conflict of [true,false]){
   const {view,close}=fixture(source);
   try {
    phases.length=0;
    const selection=EditorSelection.create([EditorSelection.cursor(2),EditorSelection.cursor(5)],1);
    view.dispatch({selection});
    await acceptSourceCompletion(view,offer('second'),source,selection,3,5,{
     uri:'hick:///a.py',current:()=>true,writable:()=>true,notice:()=>{},
     resolve:async()=>{throw new Error('Unexpected single resolution');},
     group:{query:async()=>[offer('first')],resolve:async item=>{
      const data=item.data as {hickory_completion:string;hickory_context:{selection:{from:number;to:number};carets:{index:number;count:number};clipboard:unknown}};
      const {index,count}=data.hickory_context.carets;
      expect(count).toBe(2);
      expect(data.hickory_context.selection).toEqual(index===0?{from:2,to:2}:{from:5,to:5});
      const retry=data.hickory_completion.endsWith('-retry');
      phases.push(`${retry?'retry':'first'}-${index}`);
      const text=index===0?'one':'two';
      const resultData={hickory_completion:retry?data.hickory_completion:data.hickory_completion+'-retry',hickory_context:context};
      if(retry) expect(data.hickory_context.clipboard).toEqual({available:true,text:'shared'});
      else expect(data.hickory_context.clipboard).toBeNull();
      return {
       label:item.label,insertTextFormat:2,
       textEdit:{range:{start:{line:index,character:0},end:{line:index,character:2}},newText:syntax},
       additionalTextEdits:[{range:{start:{line:0,character:0},end:{line:0,character:0}},newText:conflict&&index?'# other\n':'# import\n'}],
       data:retry?{...resultData,hickory_snippet:{version:2,syntax,text,fields:[
        {index:1,from:0,to:3,choices:[],id:0,parent:null},{index:0,from:3,to:3,choices:[],id:1,parent:null},
       ]}}:{...resultData,hickory_context_request:{version:1,variables:['CLIPBOARD']}},
      };
     }},
    });
    expect(phases).toEqual(conflict?['first-1','first-0']:['first-1','first-0','clipboard','retry-1','retry-0']);
    expect(authoredSource(view.state)).toBe(conflict?source:'# import\none\ntwo\n');
    expect(readParallelSourceSnippet(view.state)?.peers.length ?? 0).toBe(conflict?0:2);
   } finally {close();}
  }
 } finally {
  if(descriptor)Object.defineProperty(navigator,'clipboard',descriptor);
  else Reflect.deleteProperty(navigator,'clipboard');
 }
});
it('retains the active template group when an ordinary completion is chosen',async()=>{
 const source='va\nva\n',{view,close}=fixture(source);
 try {
  const ranges=[{from:0,to:2},{from:3,to:5}];
  view.dispatch({selection:EditorSelection.create(ranges.map(range=>EditorSelection.range(range.from,range.to)))});
  const fields=[
   {index:1,from:0,to:5,choices:[],id:0,parent:null},
   {index:0,from:5,to:5,choices:[],id:1,parent:null},
  ];
  expect(applyParallelSourceSnippet(view,source,ranges.map(range=>({...range,text:'value',fields})),0,readSourceEditorIntent(view.state)!,()=>true)).toBe(true);
  const parallel=readParallelSourceSnippet(view.state),draft=authoredSource(view.state),selection=view.state.selection;
  let calls=0;
  const resolve=async()=>{calls++;return resolved();};
  await acceptSourceCompletion(view,raw,draft,selection,0,5,{
   uri:'hick:///a.py',current:()=>true,writable:()=>true,notice:()=>{},resolve,
   group:{query:async()=>{calls++;return [raw];},resolve},
  });
  expect(calls).toBe(0);
  expect(authoredSource(view.state)).toBe(draft);
  expect(readParallelSourceSnippet(view.state)).toBe(parallel);
  expect(view.state.selection.eq(selection)).toBe(true);
  expect(readCompletionAcceptance(view)?.message).toContain('Finish editing the template');
 } finally {close();}
});
it('Escape cancellation and an agent abort settle observers before the late provider reply',async()=>{
 for(const agent of[false,true]){const {view,close}=fixture(),pending=held(),signal=new AbortController();try{
  const work=withCompletionAcceptanceSignal(view,signal.signal,()=>acceptSourceCompletion(view,raw,'va\n',view.state.selection,0,2,{uri:'hick:///a.py',resolve:()=>pending.promise,current:()=>true,writable:()=>true,notice:()=>{}}));
  const finished=waitCompletionAcceptance(view,readCompletionAcceptance(view)!.job);if(agent)signal.abort();else expect(cancelCompletionAcceptance(view)).toBe(true);expect((await finished).phase).toBe('unavailable');pending.resolve(resolved());await work;expect(view.state.doc.toString()).toBe('va\n');
 }finally{close();}}
});

it('an offered query cannot revive after equal-byte undo or a cursor round trip',async()=>{
 for(const sourceABA of[true,false]){const {view,close}=fixture();let calls=0;try{const item=sourceCompletion(raw,new CompletionContext(view.state,2,true),{uri:'hick:///a.py',resolve:async()=>{calls++;return resolved()},current:()=>true,writable:()=>true,notice:()=>{}});if(sourceABA){view.dispatch({changes:{from:0,to:2,insert:'xy'},selection:{anchor:2},userEvent:'input.type'});expect(undo(view)).toBe(true)}else{view.dispatch({selection:{anchor:0}});view.dispatch({selection:{anchor:2}})}expect(view.state.doc.toString()).toBe('va\n');expect(view.state.selection.main.head).toBe(2);expect(typeof item.apply).toBe('function');(item.apply as Exclude<typeof item.apply,string|undefined>)(view,item,0,2);await waitCompletionAcceptance(view,readCompletionAcceptance(view)!.job);expect(calls).toBe(0);expect(view.state.doc.toString()).toBe('va\n');expect(readCompletionAcceptance(view)?.phase).toBe('unavailable')}finally{close()}}
});
it('a pending provider cannot revive after equal-byte undo or a cursor round trip',async()=>{
 for(const sourceABA of[true,false]){const {view,close}=fixture(),pending=held();try{const work=acceptSourceCompletion(view,raw,'va\n',view.state.selection,0,2,{uri:'hick:///a.py',resolve:()=>pending.promise,current:()=>true,writable:()=>true,notice:()=>{}});if(sourceABA){view.dispatch({changes:{from:0,to:2,insert:'xy'},selection:{anchor:2},userEvent:'input.type'});expect(undo(view)).toBe(true)}else{view.dispatch({selection:{anchor:0}});view.dispatch({selection:{anchor:2}})}pending.resolve(resolved());await work;expect(view.state.doc.toString()).toBe('va\n');expect(view.state.selection.main.head).toBe(2);expect(readCompletionAcceptance(view)?.phase).toBe('unavailable')}finally{close()}}
});

it('applies complete raw CRLF edits through a normalized editor and restores exact bytes with Undo and Redo',async()=>{
 const source='head\r\nva\r\nend\n',after='# imported\r\nhead\r\nλ😀\nnext\r\nend\n',{view,close}=fixture(source,8);
 try{const item=sourceCompletion(raw,new CompletionContext(view.state,7,true),{uri:'hick:///a.py',resolve:async()=>({...raw,textEdit:{range:{start:{line:1,character:0},end:{line:1,character:2}},newText:'λ😀\nnext'},additionalTextEdits:[{range:{start:{line:0,character:0},end:{line:0,character:0}},newText:'# imported\r\n'}]}),current:()=>true,writable:()=>true,notice:()=>{}});
  (item.apply as Exclude<typeof item.apply,string|undefined>)(view,item,5,7);await waitCompletionAcceptance(view,readCompletionAcceptance(view)!.job);
  expect(readCompletionAcceptance(view)?.phase).toBe('applied');expect(authoredSource(view.state)).toBe(after);expect(view.state.doc.toString()).toBe(after.replace(/\r\n/g,'\n'));const caret=view.state.selection.main.head;
  expect(undo(view)).toBe(true);expect(authoredSource(view.state)).toBe(source);expect(view.state.selection.main.head).toBe(7);expect(redo(view)).toBe(true);expect(authoredSource(view.state)).toBe(after);expect(view.state.selection.main.head).toBe(caret);
 }finally{close()}
});
</ui:copy>

<ui:file path="apps/web/src/simple/SourceCompletion.test.ts"><ui:paste select="#source-completion-browser-witness"/></ui:file>

## Drive the real popup through the agent adapter

The agent opens and selects an actual CodeMirror popup choice. Its acceptance must remain pending while resolution is held and report completion only after the whole source/import draft is committed. No fabricated apply range or second completion query substitutes for the popup.

<ui:copy id="source-completion-agent-witness">
import {act,cleanup,render,waitFor} from '@testing-library/react';
import {expect,it} from 'vitest';
import {EditorState} from '@codemirror/state';
import {EditorView} from '@codemirror/view';
import {completionStatus,startCompletion} from '@codemirror/autocomplete';
import {history,redo,undo} from '@codemirror/commands';
import {completions} from '../lsp/completion';
import {readCompletionAcceptance} from '../lsp/completionAcceptance';
import {sourceCompletion} from './SourceCompletion';
import type {CompletionItem} from '../lsp/client';
import {UiActions} from '../lib/uiActions';
import {UiActionContext} from '../lib/uiActionBridge';
import {useEditorActions} from '../editor/uiEditorActions';
it('agent native-popup acceptance completes only after resolution and the whole draft commit',async()=>{
 const registry=new UiActions({workspace:'p',window:'w'},()=>true,async()=>{}),parent=document.body.appendChild(document.createElement('div'));
 let resolve!:(item:CompletionItem)=>void;const held=new Promise<CompletionItem>(done=>{resolve=done;});
 const item={label:'value',data:{hickory_completion:'held'}};
 const view=new EditorView({state:EditorState.create({doc:'va\n',selection:{anchor:2},extensions:completions({lsp:{client:{completion:async()=>[item]} as never,uri:'hick:///a.py',positionAt:offset=>({line:0,character:offset})},lspItem:(item,context)=>sourceCompletion(item,context,{uri:'hick:///a.py',resolve:()=>held,current:()=>true,writable:()=>true,notice:()=>{}})})}),parent});
 function Harness(){useEditorActions(view,'source');return null;}
 try{
  render(<UiActionContext.Provider value={registry}><Harness/></UiActionContext.Provider>);
  const actions=()=>registry.groups().groups.flatMap(group=>registry.observe(group).actions);let id=0;
  const run=async(label:string,args={})=>{let reply:unknown;await act(async()=>{reply=await registry.act(registry.scope,{id:'python:turn',kind:'agent'},{handle:actions().find(item=>item.label===label)!.handle,arguments:args,request_id:String(++id)});});return reply as {outcome:{value:{snapshot:string}}};};
  await waitFor(()=>expect(actions().some(item=>item.label==='Open editor completions')).toBe(true));await run('Open editor completions');await waitFor(()=>expect(completionStatus(view.state)).toBe('active'));
  const observed=await run('Observe editor completion popup'),selected=await run('Select editor completion',{snapshot:observed.outcome.value.snapshot,index:0});await new Promise(done=>setTimeout(done,90));
  let completed=false;
  const accepting=registry.act(registry.scope,{id:'python:turn',kind:'agent'},{handle:actions().find(item=>item.label==='Accept selected editor completion')!.handle,arguments:{snapshot:selected.outcome.value.snapshot},request_id:String(++id)}).then(value=>{completed=true;return value;});
  await waitFor(()=>expect(readCompletionAcceptance(view)?.phase).toBe('resolving'));expect(completed).toBe(false);expect(view.state.doc.toString()).toBe('va\n');
  let reply:unknown;await act(async()=>{resolve({...item,textEdit:{range:{start:{line:0,character:0},end:{line:0,character:2}},newText:'value'},additionalTextEdits:[{range:{start:{line:0,character:0},end:{line:0,character:0}},newText:'# import\n'}]});reply=await accepting;});
  expect(reply).toMatchObject({status:'result',outcome:{status:'completed',value:{accepted:true,source_changed:true,saved:false,verified:false,acceptance:{phase:'applied'}}}});expect(view.state.doc.toString()).toBe('# import\nvalue\n');expect(view.state.selection.main.head).toBe(14);
 }finally{cleanup();view.destroy();parent.remove();}
});

it.each(['resolved', 'continued typing', 'refused', 'caret moved'] as const)(
 'keeps provider commit punctuation with %s', async outcome => {
  const parent = document.body.appendChild(document.createElement('div'));
  const item: CompletionItem = { label: 'value', commitCharacters: ['.'] };
  let resolve!: (value: CompletionItem) => void, refuse!: (reason: Error) => void;
  const reply = new Promise<CompletionItem>((done, fail) => { resolve = done; refuse = fail; });
  const view = new EditorView({ parent, state: EditorState.create({
   doc: 'va\n', selection: { anchor: 2 }, extensions: [history(), completions({
    lsp: { client: { completion: async () => [item] } as never, uri: 'hick:///a.py',
     positionAt: offset => ({ line: 0, character: offset }) },
    lspItem: (item, context) => sourceCompletion(item, context, {
     uri: 'hick:///a.py', resolve: () => reply, current: () => true, writable: () => true, notice: () => {},
    }),
   })],
  }) });
  const type = (text: string) => {
   const caret = view.state.selection.main.head;
   return view.state.facet(EditorView.inputHandler).some(handler =>
    handler(view, caret, caret, text, () => view.state.update(view.state.replaceSelection(text), { userEvent: 'input.type' })));
  };
  try {
   startCompletion(view);
   await waitFor(() => expect(completionStatus(view.state)).toBe('active'));
   expect(type('.')).toBe(true);
   expect(view.state.doc.toString()).toBe('va\n');
   const insertion = { ...item, additionalTextEdits: [
    { range: { start: { line: 0, character: 0 }, end: { line: 0, character: 0 } }, newText: '# import\n' },
   ] };
   if (outcome === 'continued typing') {
    expect(type('x')).toBe(true);
    await act(async () => resolve(insertion));
    expect(view.state.doc.toString()).toBe('va.x\n');
   } else if (outcome === 'refused') {
    await act(async () => refuse(new Error('Provider unavailable')));
    expect(view.state.doc.toString()).toBe('va.\n');
   } else if (outcome === 'caret moved') {
    view.dispatch({ selection: { anchor: 0 } });
    await act(async () => resolve(insertion));
    expect(view.state.doc.toString()).toBe('va\n');
    expect(view.state.selection.main.head).toBe(0);
   } else {
    await act(async () => resolve(insertion));
    expect(view.state.doc.toString()).toBe('# import\nvalue.\n');
    expect(view.state.selection.main.head).toBe(15);
    expect(undo(view)).toBe(true);
    expect(view.state.doc.toString()).toBe('va\n');
    expect(redo(view)).toBe(true);
    expect(view.state.doc.toString()).toBe('# import\nvalue.\n');
    expect(view.state.selection.main.head).toBe(15);
   }
  } finally { view.destroy(); parent.remove(); }
 });
</ui:copy>

<ui:file path="apps/web/src/simple/SourceCompletion.agent.test.tsx"><ui:paste select="#source-completion-agent-witness"/></ui:file>

## Check native batching, undo and obsolete intents

The actual AppKit editor applies a compound completion with the intended caret and one undo/redo group. Independent controller witnesses hold competing replies and dismiss a pending choice; older work must not write source or replace the newer notice. These checks do not establish native popover pointer or IME acceptance.

The grouped snippet witness retains two different source selections through
resolution and supplies one clipboard refusal after both peers ask. Its two
Unicode field sets stay independently editable under linked input. A single
Undo restores the prepared selections, and Redo restores the group.
The source-equal case selects the fields and starts the same linked session.
The editor creates a text Undo entry only after actual linked typing changes
the draft.

For background reads, a null reply leaves the last rows readable. A held
error after source authority is lost leaves the newer status alone, while
a current provider failure still appears.

The mounted Rust host applies an import and a completion with one undo step.
The witness checks that CRLF and emoji survive Undo and Redo, an old editor
snapshot is refused, and a replacement inside the emoji leaves the whole
batch unapplied.

<ui:copy id="source-completion-apple-witness">
import XCTest
#if os(macOS)
import AppKit
#if canImport(HickoryRustEditor)
import HickoryRustEditor
#endif
#endif
@testable import HickorySimple
@MainActor final class CompletionAcceptanceTests:XCTestCase {
    func settle(_ condition:@escaping ()->Bool)async{let end=Date().addingTimeInterval(2);while !condition()&&Date()<end{try? await Task.sleep(for:.milliseconds(1))}}
    func edit(_ line:Int,_ from:Int,_ to:Int,_ text:String)->[String:Any]{["range":["start":["line":line,"character":from],"end":["line":line,"character":to]],"newText":text]}
    func testBackgroundCompletionKeepsRetainedRowsAndIgnoresObsoleteErrors() async throws {
        let file = FileNode(name: "a.py", path: "a.py", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: "va", hash: "base"))
        let language = NativeLanguage(engine: try Engine(address: "http://fixture.invalid"), buffer: buffer)
        buffer.language = language
        buffer.selection = NSRange(location: 2, length: 0)
        defer { language.close() }

        await language.complete(fetch: { _ in [["label": "value"]] })
        XCTAssertEqual(language.suggestions.map(\.label), ["value"])
        await language.complete(fetch: { _ in NSNull() })
        XCTAssertEqual(language.suggestions.map(\.label), ["value"])
        XCTAssertEqual(language.status, "Showing last received completions. Request completions again.")

        var held: CheckedContinuation<Any, Error>?
        let obsolete = Task {
            await language.complete(fetch: { _ in
                try await withCheckedThrowingContinuation { held = $0 }
            })
        }
        await settle { held != nil }
        let reply = try XCTUnwrap(held)
        buffer.resourceDeleted = true
        language.status = "Source is now read-only."
        reply.resume(throwing: EngineError(message: "obsolete completion transport"))
        await obsolete.value
        XCTAssertEqual(language.status, "Source is now read-only.")

        buffer.resourceDeleted = false
        await language.complete(fetch: { _ in throw EngineError(message: "fixture provider failure") })
        XCTAssertEqual(language.status, "Completion unavailable: fixture provider failure")
        XCTAssertEqual(buffer.text, "va")
        XCTAssertEqual(buffer.selection, NSRange(location: 2, length: 0))
    }

    func testActualMacEditorAcceptsImportsAndCaretInOneUndo()async throws {
        #if os(macOS)
        let source="header\nva\n",file=FileNode(name:"a.py",path:"a.py",dir:false)
        let buffer=DocumentBuffer(file:file,text:FileText(path:file.path,content:source,hash:"base")),service=NativeLanguage(engine:try Engine(address:"http://fixture.invalid"),buffer:buffer);buffer.language=service
        let editor=MacEditor(buffer),window=NSWindow(contentRect:NSRect(x:0,y:0,width:500,height:300),styleMask:[.titled],backing:.buffered,defer:false);window.contentView=editor.scroll
        defer{service.close();window.contentView=nil}
        editor.text.setSelectedRange(NSRange(location:9,length:0));buffer.selection=editor.text.selectedRange();let original:[String:Any]=["label":"value","data":["hickory_completion":"held"]]
        let item=NativeCompletion(id:1,label:"value",detail:"",range:NSRange(location:7,length:2),insert:"value",source:source,selection:buffer.selection,original:original)
        let accepted=await service.accept(item,resolution:{_ in ["label":"value","textEdit":self.edit(1,0,2,"value"),"additionalTextEdits":[self.edit(0,0,6,"longheader")]]})
        XCTAssertTrue(accepted);XCTAssertEqual(buffer.text,"longheader\nvalue\n");XCTAssertEqual(editor.text.selectedRange().location,16);XCTAssertEqual(buffer.base,source);XCTAssertEqual(buffer.hash,"base")
        buffer.saving=true;editor.text.undoManager?.undo();XCTAssertEqual(buffer.text,source);buffer.saving=false
        editor.text.undoManager?.redo();XCTAssertEqual(buffer.text,"longheader\nvalue\n");XCTAssertEqual(editor.text.selectedRange().location,16)
        buffer.text="external";editor.text.string="external";editor.text.undoManager?.undo()
        XCTAssertEqual(buffer.text,"external");XCTAssertEqual(editor.text.string,"external");XCTAssertTrue(service.completionNotice.contains("history retired"));XCTAssertFalse(editor.text.undoManager?.canUndo ?? false)
        #endif
    }
    #if os(macOS) && canImport(HickoryRustEditor)
    func testRustEditorAcceptsImportAndCompletionAsOneUndo() async throws {
        guard RustWorkspaceEditor.isEnabled else { throw XCTSkip("Enable the Rust workspace host.") }
        _ = NSApplication.shared
        let source = "😀 header\r\nva\r\n"
        let file = FileNode(name: "a.py", path: "a.py", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let service = NativeLanguage(engine: try Engine(address: "http://fixture.invalid"), buffer: buffer)
        buffer.language = service
        let host = try XCTUnwrap(RustWorkspaceEditor(buffer))
        let editor = host.surface.editor
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 500, height: 300),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host.surface.scroll
        defer { service.close(); window.contentView = nil }
        let range = (source as NSString).range(of: "va")
        let selection = NSRange(location: NSMaxRange(range), length: 0)
        XCTAssertTrue(editor.setSelection(selection))
        let base = editor.document.snapshot()
        let item = NativeCompletion(id: 1, label: "value", detail: "", range: range, insert: "value",
                                    source: source, selection: selection, original: ["label": "value"])
        let accepted = await service.accept(item, resolution: { _ in
            ["label": "value", "textEdit": self.edit(1, 0, 2, "value"),
             "additionalTextEdits": [self.edit(0, 0, 0, "import helper\r\n")]]
        })
        let after = "import helper\r\n😀 header\r\nvalue\r\n"
        let finalSelection = NSRange(location: NSMaxRange((after as NSString).range(of: "value")), length: 0)
        XCTAssertTrue(accepted, service.completionNotice)
        XCTAssertTrue(exactUTF8(buffer.text, after))
        XCTAssertEqual(editor.sourceSelection, finalSelection)
        XCTAssertEqual(buffer.base, source)
        XCTAssertEqual(buffer.hash, "base")

        let stale = [EditorReplacement(range: range.location..<NSMaxRange(range), text: "!")]
        XCTAssertFalse(editor.applyReviewedReplacements(stale, in: base, selection: finalSelection))
        let split = (after as NSString).range(of: "😀").location + 1
        let malformed = [EditorReplacement(range: 0..<0, text: "!"), EditorReplacement(range: split..<split, text: "?")]
        XCTAssertFalse(editor.applyReviewedReplacements(malformed, in: editor.document.snapshot(), selection: finalSelection))
        XCTAssertTrue(exactUTF8(buffer.text, after))
        XCTAssertEqual(editor.sourceSelection, finalSelection)
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertTrue(exactUTF8(buffer.text, source))
        XCTAssertEqual(editor.sourceSelection, selection)
        XCTAssertTrue(buffer.redoSource?() == true)
        XCTAssertTrue(exactUTF8(buffer.text, after))
        XCTAssertEqual(editor.sourceSelection, finalSelection)
    }
    #endif

    private func caretOffer(_ source:String,token:String)->[String:Any] {
        ["label":"value","kind":6,"detail":"./dep",
         "data":["hickory_completion":token,"hickory_context":[
            "source_hash":"sha256:"+nativeSourceHash(source),"source_revision":String(repeating:"a",count:64)
         ]]]
    }

    private func resolvedCaretProof(_ offer:[String:Any]) throws -> [String:Any] {
        var resolved=offer
        var data=try XCTUnwrap(offer["data"] as? [String:Any])
        let context=try XCTUnwrap(data["hickory_context"] as? [String:Any])
        data["hickory_context"]=try XCTUnwrap(context["expected"] as? [String:String])
        data.removeValue(forKey:"hickory_context_request")
        resolved["data"]=data
        return resolved
    }

    #if os(macOS) && canImport(HickoryRustEditor)
    func testRustMultiCaretCompletionAndParallelFieldsRestoreSelections() async throws {
        guard RustWorkspaceEditor.isEnabled else { throw XCTSkip("Enable the Rust workspace host.") }
        _ = NSApplication.shared
        let source = "😀\nva\nva\n"
        let file = FileNode(name: "a.py", path: "a.py", dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: file.path, content: source, hash: "base"))
        let service = NativeLanguage(engine: try Engine(address: "http://fixture.invalid"), buffer: buffer)
        buffer.language = service
        let host = try XCTUnwrap(RustWorkspaceEditor(buffer))
        let editor = host.surface.editor
        let window = NSWindow(contentRect: NSRect(x: 0, y: 0, width: 500, height: 300),
                              styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = host.surface.scroll
        window.orderFront(nil)
        defer { service.close(); window.orderOut(nil); window.contentView = nil }
        let before = [5, 8].map { NSRange(location: $0, length: 0) }
        XCTAssertTrue(buffer.selectMultiple(before, source: source))
        XCTAssertEqual(buffer.sourceEditorState?()?.selections, 2)
        await settle { buffer.multiRects.count == 1 }
        XCTAssertEqual(buffer.multiRects.count, 1)

        await service.complete(fetch: { _ in [self.caretOffer(source, token: "primary")] })
        let choice = try XCTUnwrap(service.suggestions.first)
        var peerLines: [Int] = []
        let accepted = await service.accept(choice, fetch: { params in
            let position = try XCTUnwrap(params["position"] as? [String: Int])
            peerLines.append(try XCTUnwrap(position["line"]))
            return [self.caretOffer(source, token: "peer")]
        }, resolution: { offer in
            var result = try self.resolvedCaretProof(offer)
            result["additionalTextEdits"] = [self.edit(0, 0, 0, "import x\n")]
            return result
        })
        guard accepted else { XCTFail(service.completionNotice); return }
        let completed = "import x\n😀\nvalue\nvalue\n"
        let carets = [17, 23].map { NSRange(location: $0, length: 0) }
        XCTAssertEqual(peerLines, [2])
        XCTAssertEqual(buffer.text, completed)
        XCTAssertEqual(buffer.multiRanges, carets)
        XCTAssertEqual(editor.sourceSelection, carets[0])
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertEqual(buffer.text, source)
        XCTAssertEqual(buffer.multiRanges, before)
        XCTAssertTrue(buffer.redoSource?() == true)
        XCTAssertEqual(buffer.text, completed)
        XCTAssertEqual(buffer.multiRanges, carets)

        editor.insertText("!")
        let typed = "import x\n😀\nvalue!\nvalue!\n"
        let typedCarets = [18, 25].map { NSRange(location: $0, length: 0) }
        XCTAssertEqual(buffer.text, typed)
        XCTAssertEqual(buffer.multiRanges, typedCarets)

        let fields = [
            SnippetField(index: 1, from: 0, to: 1, choices: [], id: 0),
            SnippetField(index: 1, from: 2, to: 3, choices: [], id: 1),
            SnippetField(index: 0, from: 3, to: 3, choices: [], id: 2),
        ]
        let expansions = typedCarets.map {
            ParallelSnippetExpansion(edit: NativeSourceEdit(range: $0, text: "a+a"), fields: fields)
        }
        XCTAssertTrue(buffer.snippets.applyParallel(source: typed, expansions: expansions, primary: 0,
                                                     expectedIntent: buffer.snippets.intent, admitted: { true }))
        let fieldsBefore = buffer.multiRanges
        editor.insertText("z")
        XCTAssertEqual(buffer.text, "import x\n😀\nvalue!z+z\nvalue!z+z\n")
        XCTAssertTrue(buffer.undoSource?() == true)
        XCTAssertEqual(buffer.text, "import x\n😀\nvalue!a+a\nvalue!a+a\n")
        XCTAssertEqual(buffer.multiRanges, fieldsBefore)
        XCTAssertNotNil(buffer.snippets.parallel)
        XCTAssertEqual(buffer.base, source)
    }
    #endif

    func testActualMacMultiCaretCompletionSharesImportAndRestoresEveryCaret() async throws {
        #if os(macOS)
        let source="😀\nva\nva\n",file=FileNode(name:"a.py",path:"a.py",dir:false)
        let buffer=DocumentBuffer(file:file,text:FileText(path:file.path,content:source,hash:"base"))
        let service=NativeLanguage(engine:try Engine(address:"http://fixture.invalid"),buffer:buffer)
        buffer.language=service
        let editor=MacEditor(buffer),window=NSWindow(contentRect:NSRect(x:0,y:0,width:500,height:300),styleMask:[.titled],backing:.buffered,defer:false)
        window.contentView=editor.scroll
        defer{service.close();window.contentView=nil}
        let before=[5,8].map{NSRange(location:$0,length:0)}
        XCTAssertTrue(buffer.selectMultiple(before,source:source))
        await service.complete(fetch:{_ in [self.caretOffer(source,token:"primary")]})
        let choice=try XCTUnwrap(service.suggestions.first)
        var queries:[Int]=[],tokens:[String]=[]
        let accepted=await service.accept(choice,fetch:{params in
            let position=try XCTUnwrap(params["position"] as? [String:Int])
            queries.append(try XCTUnwrap(position["line"]))
            XCTAssertEqual(position["character"],2)
            return [self.caretOffer(source,token:"peer")]
        },resolution:{offer in
            let data=try XCTUnwrap(offer["data"] as? [String:Any])
            tokens.append(try XCTUnwrap(data["hickory_completion"] as? String))
            var resolved=try self.resolvedCaretProof(offer)
            resolved["additionalTextEdits"]=[self.edit(0,0,0,"import x\n")]
            return resolved
        })
        let after="import x\n😀\nvalue\nvalue\n"
        let carets=[17,23].map{NSRange(location:$0,length:0)}
        XCTAssertTrue(accepted,service.completionNotice)
        XCTAssertEqual(queries,[2]);XCTAssertEqual(tokens,["primary","peer"])
        XCTAssertEqual(buffer.text,after);XCTAssertEqual(editor.text.string,after)
        XCTAssertEqual(buffer.multiRanges,carets);XCTAssertEqual(editor.text.selectedRange(),carets[0])
        XCTAssertEqual(buffer.base,source);XCTAssertEqual(buffer.hash,"base")
        editor.text.undoManager?.undo()
        XCTAssertEqual(buffer.text,source);XCTAssertEqual(buffer.multiRanges,before)
        XCTAssertEqual(editor.text.selectedRange(),before[0])
        editor.text.undoManager?.redo()
        XCTAssertEqual(buffer.text,after);XCTAssertEqual(buffer.multiRanges,carets)
        XCTAssertEqual(editor.text.selectedRange(),carets[0])
        #endif
    }

    func testActualMacGroupedSnippetKeepsIndependentFieldsAndOneClipboardOutcome() async throws {
        #if os(macOS)
        let source="header\nva\nvo\n",file=FileNode(name:"a.py",path:"a.py",dir:false)
        let buffer=DocumentBuffer(file:file,text:FileText(path:file.path,content:source,hash:"base"))
        let service=NativeLanguage(engine:try Engine(address:"http://fixture.invalid"),buffer:buffer)
        buffer.language=service
        let editor=MacEditor(buffer),window=NSWindow(contentRect:NSRect(x:0,y:0,width:500,height:300),styleMask:[.titled],backing:.buffered,defer:false)
        window.contentView=editor.scroll
        defer{service.close();window.contentView=nil}
        let before=[NSRange(location:7,length:2),NSRange(location:10,length:2)]
        XCTAssertTrue(buffer.selectMultiple(before,source:source))
        let syntax="${1:${TM_SELECTED_TEXT}}+$1!$0${CLIPBOARD:}"
        var reads=0,requests:[String]=[],randoms:[String]=[],clocks:[[String:Int64]]=[]
        service.snippetClipboardReader={reads+=1;return nil}
        await service.complete(fetch:{_ in [self.caretOffer(source,token:"primary")]})
        let choice=try XCTUnwrap(service.suggestions.first)
        let accepted=await service.accept(choice,fetch:{params in
            XCTAssertEqual(params["position"] as? [String:Int],["line":2,"character":0])
            return [self.caretOffer(source,token:"peer")]
        },resolution:{offer in
            let data=try XCTUnwrap(offer["data"] as? [String:Any])
            let token=try XCTUnwrap(data["hickory_completion"] as? String)
            let context=try XCTUnwrap(data["hickory_context"] as? [String:Any])
            let row=token.hasPrefix("primary") ? 0 : 1
            let original=before[row]
            XCTAssertEqual(context["selection"] as? [String:Int],["from":original.location,"to":NSMaxRange(original)])
            XCTAssertEqual(context["carets"] as? [String:Int],["index":row,"count":2])
            randoms.append(try XCTUnwrap(context["random_hex"] as? String))
            clocks.append(try XCTUnwrap(context["clock"] as? [String:Int64]))
            requests.append(token)
            var result=try self.resolvedCaretProof(offer)
            var reply=try XCTUnwrap(result["data"] as? [String:Any])
            result["insertTextFormat"]=2
            result["textEdit"]=self.edit(row+1,0,2,syntax)
            result["additionalTextEdits"]=[self.edit(0,0,0,"import x\n")]
            if !token.hasSuffix("-retry") {
                XCTAssertEqual(reads,0)
                XCTAssertTrue(context["clipboard"] is NSNull)
                reply["hickory_completion"]=token+"-retry"
                reply["hickory_context_request"]=["version":1,"variables":["CLIPBOARD"]]
            }else{
                let clipboard=try XCTUnwrap(context["clipboard"] as? [String:Any])
                XCTAssertEqual(clipboard["available"] as? Bool,false)
                XCTAssertTrue(clipboard["text"] is NSNull)
                let value=row==0 ? "😀" : "β",width=value.utf16.count,exit=2*width+2
                let fields:[[String:Any]]=[
                    ["index":1,"from":0,"to":width,"choices":[],"id":0,"parent":NSNull()],
                    ["index":1,"from":width+1,"to":2*width+1,"choices":[],"id":1,"parent":NSNull()],
                    ["index":0,"from":exit,"to":exit,"choices":[],"id":2,"parent":NSNull()],
                ]
                reply["hickory_context_unavailable"]=["CLIPBOARD"]
                reply["hickory_snippet"]=["version":1,"syntax":syntax,"text":"\(value)+\(value)!","fields":fields]
            }
            result["data"]=reply
            return result
        })
        let expanded="import x\nheader\n😀+😀!\nβ+β!\n"
        let initialFields=[NSRange(location:16,length:2),NSRange(location:23,length:1)]
        guard accepted else{XCTFail(service.completionNotice);return}
        XCTAssertTrue(service.completionNotice.contains("Clipboard unavailable"))
        XCTAssertEqual(reads,1)
        XCTAssertEqual(requests,["primary","peer","primary-retry","peer-retry"])
        XCTAssertEqual(Set(randoms).count,1);XCTAssertTrue(clocks.allSatisfy{$0==clocks.first})
        XCTAssertEqual(buffer.text,expanded);XCTAssertEqual(buffer.multiRanges,initialFields)
        XCTAssertEqual(buffer.snippets.parallel?.selections,initialFields)
        editor.text.insertText("Z",replacementRange:editor.text.selectedRange())
        let typed="import x\nheader\nZ+Z!\nZ+Z!\n"
        XCTAssertEqual(buffer.text,typed)
        XCTAssertTrue(buffer.snippets.move(1))
        XCTAssertEqual(buffer.multiRanges,[20,25].map{NSRange(location:$0,length:0)})
        let manager=try XCTUnwrap(editor.text.undoManager)
        manager.undo();XCTAssertEqual(buffer.text,expanded);XCTAssertEqual(buffer.multiRanges,initialFields)
        manager.undo();XCTAssertEqual(buffer.text,source);XCTAssertEqual(buffer.multiRanges,before);XCTAssertNil(buffer.snippets.parallel)
        manager.redo();XCTAssertEqual(buffer.text,expanded);XCTAssertEqual(buffer.multiRanges,initialFields);XCTAssertNotNil(buffer.snippets.parallel)
        manager.redo();XCTAssertEqual(buffer.text,typed);XCTAssertNotNil(buffer.snippets.parallel)
        XCTAssertEqual(buffer.base,source);XCTAssertEqual(buffer.hash,"base")
        #endif
    }

    func testActualMacSourceEqualGroupedSnippetStartsFieldsWithoutTextUndo() async throws {
        #if os(macOS)
        let source="va\nva\n",file=FileNode(name:"a.py",path:"a.py",dir:false)
        let buffer=DocumentBuffer(file:file,text:FileText(path:file.path,content:source,hash:"base"))
        let service=NativeLanguage(engine:try Engine(address:"http://fixture.invalid"),buffer:buffer)
        buffer.language=service
        let editor=MacEditor(buffer),window=NSWindow(contentRect:NSRect(x:0,y:0,width:500,height:300),styleMask:[.titled],backing:.buffered,defer:false)
        window.contentView=editor.scroll
        defer{service.close();window.contentView=nil}
        let before=[2,5].map{NSRange(location:$0,length:0)},fields=[0,3].map{NSRange(location:$0,length:2)}
        XCTAssertTrue(buffer.selectMultiple(before,source:source))
        let manager=try XCTUnwrap(editor.text.undoManager)
        manager.removeAllActions()
        await service.complete(fetch:{_ in [self.caretOffer(source,token:"primary")]})
        let choice=try XCTUnwrap(service.suggestions.first)
        let accepted=await service.accept(choice,fetch:{_ in [self.caretOffer(source,token:"peer")]},resolution:{offer in
            var reply=try self.resolvedCaretProof(offer)
            var data=try XCTUnwrap(reply["data"] as? [String:Any])
            let row=data["hickory_completion"] as? String=="primary" ? 0 : 1
            let syntax="${1:va}$0"
            let fields:[[String:Any]]=[
                ["index":1,"from":0,"to":2,"choices":[],"id":0,"parent":NSNull()],
                ["index":0,"from":2,"to":2,"choices":[],"id":1,"parent":NSNull()],
            ]
            data["hickory_snippet"]=["version":1,"syntax":syntax,"text":"va","fields":fields]
            reply["insertTextFormat"]=2;reply["textEdit"]=self.edit(row,0,2,syntax);reply["data"]=data
            return reply
        })
        guard accepted else{XCTFail(service.completionNotice);return}
        XCTAssertEqual(buffer.text,source);XCTAssertFalse(buffer.dirty);XCTAssertFalse(manager.canUndo)
        XCTAssertEqual(buffer.multiRanges,fields);XCTAssertEqual(buffer.snippets.parallel?.selections,fields)
        editor.text.insertText("edited",replacementRange:editor.text.selectedRange())
        XCTAssertEqual(buffer.text,"edited\nedited\n");XCTAssertTrue(manager.canUndo)
        manager.undo()
        XCTAssertEqual(buffer.text,source);XCTAssertEqual(buffer.multiRanges,fields)
        XCTAssertEqual(buffer.snippets.parallel?.selections,fields);XCTAssertFalse(manager.canUndo)
        #endif
    }

    func testInvalidGroupedPeerPreventsClipboardAndCommit() async throws {
        let source="//\nva\nva\n",file=FileNode(name:"a.py",path:"a.py",dir:false)
        let buffer=DocumentBuffer(file:file,text:FileText(path:file.path,content:source,hash:"base"))
        let service=NativeLanguage(engine:try Engine(address:"http://fixture.invalid"),buffer:buffer)
        buffer.language=service
        defer{service.close()}
        let before=[5,8].map{NSRange(location:$0,length:0)},editorID=UUID()
        buffer.selection=before[0];buffer.multiSource=source;buffer.multiRanges=before
        buffer.sourceEditorState={ [weak buffer] in buffer.map {
            NativeSourceEditorState(identity:editorID,source:$0.text,selection:$0.selection,composing:false,editable:true,attached:true,selections:$0.multiRanges.count)
        }}
        var reads=0,commits=0
        service.snippetClipboardReader={reads+=1;return "private clipboard"}
        buffer.applyCompletionDraft={_,_ in commits+=1;return true}
        for mixed in [true,false] {
            await service.complete(fetch:{_ in [self.caretOffer(source,token:"primary")]})
            let choice=try XCTUnwrap(service.suggestions.first)
            var requests:[String]=[]
            let accepted=await service.accept(choice,fetch:{_ in [self.caretOffer(source,token:"peer")]},resolution:{offer in
                var reply=try self.resolvedCaretProof(offer)
                var data=try XCTUnwrap(reply["data"] as? [String:Any])
                let token=try XCTUnwrap(data["hickory_completion"] as? String)
                requests.append(token)
                if token=="peer",mixed{return reply}
                data["hickory_completion"]=token+"-retry"
                data["hickory_context_request"]=["version":1,"variables":["CLIPBOARD"]]
                reply["data"]=data
                reply["insertTextFormat"]=2
                reply["textEdit"]=self.edit(token=="primary" ? 1 : 2,0,2,"$1$0${CLIPBOARD:}")
                reply["additionalTextEdits"]=[self.edit(0,0,0,token=="primary" ? "import x\n" : "import y\n")]
                return reply
            })
            XCTAssertFalse(accepted)
            XCTAssertEqual(requests,["primary","peer"])
            XCTAssertEqual(reads,0);XCTAssertEqual(commits,0)
            XCTAssertEqual(buffer.text,source);XCTAssertEqual(buffer.multiRanges,before)
        }
    }

    func testSecondaryCaretRoundTripAndAmbiguousPeerRefuseTheWholeCompletion() async throws {
        let source="va\nva\n",file=FileNode(name:"a.py",path:"a.py",dir:false)
        let buffer=DocumentBuffer(file:file,text:FileText(path:file.path,content:source,hash:"base"))
        let service=NativeLanguage(engine:try Engine(address:"http://fixture.invalid"),buffer:buffer)
        buffer.language=service
        defer{service.close()}
        let origin=[2,5].map{NSRange(location:$0,length:0)},editorID=UUID()
        buffer.selection=origin[0];buffer.multiSource=source;buffer.multiRanges=origin
        buffer.sourceEditorState={ [weak buffer] in buffer.map {
            NativeSourceEditorState(identity:editorID,source:$0.text,selection:$0.selection,composing:false,editable:true,attached:true,selections:$0.multiRanges.count)
        }}
        var commits=0
        buffer.applyCompletionDraft={_,_ in commits+=1;return true}
        for ambiguous in [true,false] {
            await service.complete(fetch:{_ in [self.caretOffer(source,token:"primary")]})
            let choice=try XCTUnwrap(service.suggestions.first)
            let accepted=await service.accept(choice,fetch:{_ in
                var offers=[self.caretOffer(source,token:"peer")]
                if ambiguous {offers.append(self.caretOffer(source,token:"competitor"))}
                return offers
            },resolution:{offer in
                if (offer["data"] as? [String:Any])?["hickory_completion"] as? String=="peer" {
                    buffer.multiRanges=[origin[0],NSRange(location:4,length:0)]
                    buffer.multiRanges=origin
                }
                return try self.resolvedCaretProof(offer)
            })
            XCTAssertFalse(accepted)
            XCTAssertEqual(buffer.text,source);XCTAssertEqual(buffer.multiRanges,origin)
            XCTAssertEqual(commits,0)
        }
    }

    func testActualMacSnippetSelectionAndImportsUndoTogether()async throws {
        #if os(macOS)
        let apps=URL(fileURLWithPath:#filePath).deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
        let vectors=try JSONSerialization.jsonObject(with:Data(contentsOf:apps.appendingPathComponent("simple-contract/snippet-expansion-cases.json"))) as! [String:Any]
        let resolved=(vectors["cases"] as! [[String:Any]])[0]["item"] as! [String:Any]
        let source="va",file=FileNode(name:"a.py",path:"a.py",dir:false),buffer=DocumentBuffer(file:FileNode(name:"a.py",path:"a.py",dir:false),text:FileText(path:"a.py",content:"va",hash:"base"))
        let service=NativeLanguage(engine:try Engine(address:"http://fixture.invalid"),buffer:buffer);buffer.language=service
        let editor=MacEditor(buffer),window=NSWindow(contentRect:NSRect(x:0,y:0,width:500,height:300),styleMask:[.titled],backing:.buffered,defer:false);window.contentView=editor.scroll
        defer{service.close();window.contentView=nil}
        editor.text.setSelectedRange(NSRange(location:2,length:0));buffer.selection=editor.text.selectedRange()
        let item=NativeCompletion(id:1,label:file.name,detail:"",range:NSRange(location:0,length:2),insert:"",source:source,selection:buffer.selection,original:resolved)
        let accepted=await service.accept(item,resolution:{_ in resolved});XCTAssertTrue(accepted)
        XCTAssertEqual(buffer.text,"#\n😀 + 😀");XCTAssertEqual(editor.text.selectedRange(),NSRange(location:2,length:2));XCTAssertEqual(buffer.base,source)
        editor.text.undoManager?.undo();XCTAssertEqual(buffer.text,source);editor.text.undoManager?.redo();XCTAssertEqual(editor.text.selectedRange(),NSRange(location:2,length:2))
        #endif
    }
    func testNewerChoiceAndDismissalRetireHeldResolutionWithoutOverwritingSource()async throws {
        let source="va\n",buffer=DocumentBuffer(file:FileNode(name:"a.py",path:"a.py",dir:false),text:FileText(path:"a.py",content:"va\n",hash:"base"))
        let service=NativeLanguage(engine:try Engine(address:"http://fixture.invalid"),buffer:buffer);buffer.language=service;buffer.selection=NSRange(location:2,length:0);defer{service.close()}
        var commits=0
        buffer.applyCompletionDraft={draft,initial in
            let edits=(draft.plan.patches.first?.edits ?? []).map{NativeSourceEdit(range:NSRange(location:$0.from,length:$0.to-$0.from),text:$0.text)},before=draft.before,selected=NSRange(location:draft.selection.from,length:draft.selection.to-draft.selection.from)
            guard exactUTF8(buffer.text,before),buffer.selection==initial else{return false};commits+=1
            let text=NSMutableString(string:before);for edit in edits.sorted(by:{$0.range.location>$1.range.location}){text.replaceCharacters(in:edit.range,with:edit.text)};buffer.text=text as String;buffer.selection=selected;return true
        }
        var held:[String:CheckedContinuation<[String:Any],Error>]=[:]
        let resolve:([String:Any]) async throws->[String:Any]={item in try await withCheckedThrowingContinuation{held[item["label"] as! String]=$0}}
        func item(_ label:String)->NativeCompletion{NativeCompletion(id:1,label:label,detail:"",range:NSRange(location:0,length:2),insert:label,source:source,selection:NSRange(location:2,length:0),original:["label":label,"data":["hickory_completion":label]])}
        func result(_ label:String)->[String:Any]{["label":label,"textEdit":edit(0,0,2,label),"additionalTextEdits":[edit(0,0,0,"# import\n")]]}
        let first=Task{await service.accept(item("old"),resolution:resolve)};await settle{held["old"] != nil}
        let second=Task{await service.accept(item("new"),resolution:resolve)};await settle{held["new"] != nil}
        try XCTUnwrap(held["new"]).resume(returning:result("new"));let secondAccepted=await second.value;XCTAssertTrue(secondAccepted);let notice=service.completionNotice
        try XCTUnwrap(held["old"]).resume(returning:result("old"));let firstAccepted=await first.value;XCTAssertFalse(firstAccepted);XCTAssertEqual(commits,1);XCTAssertEqual(buffer.text,"# import\nnew\n");XCTAssertEqual(service.completionNotice,notice)
        buffer.text=source;buffer.selection=NSRange(location:2,length:0)
        let pending=Task{await service.accept(item("dismissed"),resolution:resolve)};await settle{held["dismissed"] != nil};service.cancelCompletion()
        try XCTUnwrap(held["dismissed"]).resume(returning:result("dismissed"));let pendingAccepted=await pending.value;XCTAssertFalse(pendingAccepted);XCTAssertEqual(buffer.text,source);XCTAssertEqual(commits,1)
    }
}
</ui:copy>

<ui:file path="apps/apple-simple/Tests/CompletionAcceptanceTests.swift"><ui:paste select="#source-completion-apple-witness"/></ui:file>

## Check Compose source state and obsolete intents

The real TextFieldState batch applies primary/import edits and selection in one undo/redo operation. Held replies prove latest-choice ownership and dismissal refusal independently of rendering. Device pointer/IME acceptance remains a separate check.

The Compose witness offers independent proof tokens at two native ranges.
It checks one import, the full caret roster in both history directions, and
an unchanged draft when proofs, ranges, imports or composition disagree.

The grouped snippet case starts with lazy ordinary-looking offers. It
checks each ordinal and selection, the shared clock and random values, one
validated clipboard read, linked input, and restoration of the original
and expanded field rosters through native Undo and Redo. A mismatched
first reply leaves the clipboard unread.

<ui:copy id="source-completion-android-witness">
package com.hickorydocs.simple
import org.junit.Test
import org.junit.Assert.*
import kotlinx.coroutines.*
import org.json.JSONObject
import org.json.JSONArray
import androidx.compose.ui.text.TextRange
class CompletionAcceptanceTest {
 @OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
 @Test fun privateAgentDraftUsesProviderAndNativeHistory() = runBlocking {
    val origin = System.getenv("HICKORY_ANDROID_DRAFT_ORIGIN")
    val source = System.getenv("HICKORY_ANDROID_DRAFT_SOURCE")
    org.junit.Assume.assumeTrue("Run --android-agent-draft-snippet", origin != null && source != null)
    checkNotNull(origin)
    checkNotNull(source)
    val session = AgentSession()
    session.prompt = source
    val draft = session.draft
    val start = source.indexOf("inv")
    val originalSelection = TextRange(start + 3)
    draft.state.edit { selection = originalSelection }
    val rules = SimpleEnterRules(checkNotNull(javaClass.classLoader?.getResourceAsStream("enter-rules.json"))
        .bufferedReader().use { it.readText() })
    assertFalse(composerReturnEditsDraft(source, 0, rules))
    assertTrue(composerReturnEditsDraft(source, originalSelection.start, rules))
    assertFalse(composerReturnEditsDraft(source, source.indexOf("\u0060\u0060\u0060", start), rules))

    var ownerCurrent = true
    val language = NativeLanguage(Engine(origin), draft, this, ownerCurrent = { ownerCurrent })
    draft.language = language
    language.start()
    try {
        val offer = withTimeout(8000) {
            var result: NativeLanguageCompletion?
            do {
                language.complete(atCaret = true)
                result = language.suggestions.singleOrNull { it.label == "invoke" }
                if (result == null) delay(100)
            } while (result == null)
            result
        }
        ownerCurrent = false
        assertFalse(language.accept(offer) { error("A retired composer must not resolve an offer") })
        assertEquals(source, draft.text)
        assertEquals(originalSelection, draft.state.selection)
        ownerCurrent = true

        val applied = language.accept(offer)
        assertTrue(language.completionNotice, applied)
        val expanded = "message = print(message)"
        val inserted = source.replaceRange(start, start + 3, expanded)
        val field = TextRange(start, start + 7)
        assertEquals(inserted, draft.text)
        assertEquals(field, draft.state.selection)
        assertTrue(draft.snippets.applyInput(inserted, field.start, field.end, "book"))
        assertEquals(source.replaceRange(start, start + 3, "book = print(book)"), draft.text)
        assertTrue(draft.snippets.undoSource())
        assertEquals(inserted, draft.text)
        assertEquals(field, draft.state.selection)
        assertTrue(draft.snippets.undoSource())
        assertEquals(source, draft.text)
        assertEquals(originalSelection, draft.state.selection)
        assertTrue(draft.snippets.redoSource())
        assertEquals(inserted, draft.text)
        assertTrue(draft.snippets.move(1))
        assertEquals(TextRange(start + expanded.length), draft.state.selection)
        assertEquals("", draft.base)
    } finally {
        language.close()
        draft.language = null
    }
 }

 private fun edit(line:Int,from:Int,to:Int,text:String)=JSONObject().put("range",JSONObject().put("start",JSONObject().put("line",line).put("character",from)).put("end",JSONObject().put("line",line).put("character",to))).put("newText",text)
 @OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
 @Test fun completeImportAndCaretAreOneUndo()=runBlocking {
  val source="header\nva\n";val buffer=DocumentBuffer(FileNode("a.py","a.py",false,emptyList(),null,null),FileText(source,"base"));val service=NativeLanguage(Engine("http://127.0.0.1:1"),buffer,this);buffer.language=service;buffer.state.edit{selection=TextRange(9)}
  try{val item=NativeLanguageCompletion("value","",NativeSourceEdit(7,9,"value"),source,buffer.state.selection,JSONObject().put("label","value").put("data",JSONObject().put("hickory_completion","held")))
   assertTrue(service.accept(item){JSONObject().put("label","value").put("textEdit",edit(1,0,2,"value")).put("additionalTextEdits",JSONArray().put(edit(0,0,6,"longheader")))})
   assertEquals("longheader\nvalue\n",buffer.text);assertEquals(16,buffer.state.selection.start);assertEquals(source,buffer.base);assertEquals("base",buffer.hash)
   buffer.state.undoState.undo();assertEquals(source,buffer.text);buffer.state.undoState.redo();assertEquals("longheader\nvalue\n",buffer.text);assertEquals(16,buffer.state.selection.start)
  }finally{service.close()}
 }
 @OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
 @Test fun snippetFieldsAndImportsAreOneUndo()=runBlocking {
  val source="va";val buffer=DocumentBuffer(FileNode("a.py","a.py",false,emptyList(),null,null),FileText(source,"base"));val service=NativeLanguage(Engine("http://127.0.0.1:1"),buffer,this);buffer.language=service;buffer.state.edit{selection=TextRange(2)}
  val resolved=JSONObject(javaClass.classLoader!!.getResource("snippet-expansion-cases.json")!!.readText()).getJSONArray("cases").getJSONObject(0).getJSONObject("item")
  try{val item=NativeLanguageCompletion("snippet","",NativeSourceEdit(0,2,""),source,buffer.state.selection,resolved)
   assertTrue(service.accept(item){resolved});assertEquals("#\n😀 + 😀",buffer.text);assertEquals(TextRange(2,4),buffer.state.selection);assertEquals(source,buffer.base)
   buffer.state.undoState.undo();assertEquals(source,buffer.text);buffer.state.undoState.redo();assertEquals(TextRange(2,4),buffer.state.selection)
  }finally{service.close()}
 }
 @Test fun newerChoiceAndDismissalRetireHeldResolution()=runBlocking {
  val source="va\n";val buffer=DocumentBuffer(FileNode("a.py","a.py",false,emptyList(),null,null),FileText(source,"base"));val service=NativeLanguage(Engine("http://127.0.0.1:1"),buffer,this);buffer.language=service;buffer.state.edit{selection=TextRange(2)}
  val held=mutableMapOf<String,CompletableDeferred<JSONObject>>()
  val resolve:suspend (JSONObject)->JSONObject={item->val promise=CompletableDeferred<JSONObject>();held[item.getString("label")]=promise;promise.await()}
  fun item(label:String)=NativeLanguageCompletion(label,"",NativeSourceEdit(0,2,label),source,TextRange(2),JSONObject().put("label",label).put("data",JSONObject().put("hickory_completion",label)))
  fun result(label:String)=JSONObject().put("label",label).put("textEdit",edit(0,0,2,label)).put("additionalTextEdits",JSONArray().put(edit(0,0,0,"# import\n")))
  suspend fun settle(condition:()->Boolean){withTimeout(2000){while(!condition())yield()}}
  try{val first=async{service.accept(item("old"),resolve)};settle{held["old"]!=null};val second=async{service.accept(item("new"),resolve)};settle{held["new"]!=null}
   held.getValue("new").complete(result("new"));assertTrue(second.await());val notice=service.completionNotice;held.getValue("old").complete(result("old"));assertFalse(first.await());assertEquals("# import\nnew\n",buffer.text);assertEquals(notice,service.completionNotice)
   buffer.state.edit{replace(0,length,source);selection=TextRange(2)};val pending=async{service.accept(item("dismissed"),resolve)};settle{held["dismissed"]!=null};service.cancelCompletion();held.getValue("dismissed").complete(result("dismissed"));assertFalse(pending.await());assertEquals(source,buffer.text)
  }finally{service.close()}
 }
 private fun groupOffer(source:String,token:String)=JSONObject().put("label","value").put("kind",6).put("detail","fixture value")
  .put("data",JSONObject().put("hickory_completion",token).put("hickory_context",JSONObject()
   .put("source_hash","sha256:"+debugHash(source)).put("source_revision","a".repeat(64))))
 private fun groupItem(buffer:DocumentBuffer)=NativeLanguageCompletion("value","fixture value",NativeSourceEdit(0,2,"value"),
  buffer.text,buffer.state.selection,groupOffer(buffer.text,"primary"),buffer.sourceRevision,
  NativeCompletionGroupCapture(buffer.multiRanges,buffer.multiSelectionRevision,buffer.file,0,buffer.snippets.intent))
 private fun resolveGroupOffer(offer:JSONObject,importText:String="# import\n"):JSONObject {
  val data=offer.getJSONObject("data")
  val expected=data.getJSONObject("hickory_context").optJSONObject("expected")
  if(expected!=null)data.put("hickory_context",expected)
  return offer.put("textEdit",edit(if(offer.getJSONObject("data").getString("hickory_completion")=="primary")0 else 1,0,2,"value"))
   .put("additionalTextEdits",JSONArray().put(edit(0,0,0,importText)))
 }
 private fun roster(vararg pairs:Pair<Int,Int>)=pairs.map { (from,to)->NativeSourceEdit(from,to,"") }

 @OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
 @Test fun groupAdoptsTwoDistinctProofsAndRestoresBothCaretsWithOneHistoryStep()=runBlocking {
  val source="va\nva\n";val before=roster(0 to 2,3 to 5)
  val buffer=DocumentBuffer(FileNode("a.py","a.py",false,emptyList(),null,null),FileText(source,"base"))
  val service=NativeLanguage(Engine("http://127.0.0.1:1"),buffer,this);buffer.language=service
  val originalEditor=buffer.state;val tokens=mutableListOf<String>()
  try {
   assertTrue(buffer.selectMultiple(before,source))
   assertTrue(service.accept(groupItem(buffer),resolution={offer->
    tokens+=offer.getJSONObject("data").getString("hickory_completion")
    assertEquals(source,buffer.text)
    resolveGroupOffer(offer)
   },query={position->
    assertEquals(5,position)
    listOf(groupOffer(source,"unrelated").put("detail","another match"),groupOffer(source,"peer"))
   }))
   assertEquals(listOf("primary","peer"),tokens)
   assertEquals("# import\nvalue\nvalue\n",buffer.text)
   val after=roster(14 to 14,20 to 20)
   assertEquals(after,buffer.multiRanges);assertEquals(TextRange(14),buffer.state.selection)
   assertTrue(buffer.snippets.undoSource())
   assertEquals(source,buffer.text);assertEquals(before,buffer.multiRanges);assertEquals(TextRange(0,2),buffer.state.selection)
   assertFalse(buffer.snippets.canUndo)
   assertTrue(buffer.snippets.redoSource())
   assertEquals("# import\nvalue\nvalue\n",buffer.text);assertEquals(after,buffer.multiRanges)
   assertEquals(TextRange(14),buffer.state.selection);assertSame(originalEditor,buffer.state)
   assertEquals(source,buffer.base);assertEquals("base",buffer.hash)
  } finally { service.close() }
 }

 @Test fun groupRefusesAmbiguousReusedAndRetiredProofsAndConflictingEdits()=runBlocking {
  val source="va\nva\n";val initial=roster(0 to 2,3 to 5)
  for (failure in listOf("ambiguous","reused","roster round trip","imports","wrong range","snippet","composition","revision")) {
   val buffer=DocumentBuffer(FileNode("a.py","a.py",false,emptyList(),null,null),FileText(source,"base"))
   val service=NativeLanguage(Engine("http://127.0.0.1:1"),buffer,this);buffer.language=service
   try {
    assertTrue(buffer.selectMultiple(initial,source))
    val accepted=service.accept(groupItem(buffer),resolution={offer->
     val token=offer.getJSONObject("data").getString("hickory_completion")
     val output=resolveGroupOffer(offer,if(token=="peer"&&failure=="imports")"# different\n" else "# import\n")
     if(token=="peer"&&failure=="wrong range")output.put("textEdit",edit(1,1,2,"value"))
     if(token=="peer"&&failure=="snippet")output.put("insertTextFormat",2)
     if(token=="peer"&&failure=="composition")buffer.snippets.enteringMarkedEvent()
     output
    },query={
     val peer=groupOffer(source,if(failure=="reused")"primary" else "peer")
     if(failure=="roster round trip"){
      assertTrue(buffer.selectMultiple(roster(0 to 2,4 to 5),source))
      assertTrue(buffer.selectMultiple(initial,source))
     }
     if(failure=="revision")peer.getJSONObject("data").getJSONObject("hickory_context").put("source_revision","b".repeat(64))
     if(failure=="ambiguous")listOf(peer,groupOffer(source,"ambiguous")) else listOf(peer)
    })
    assertFalse(failure,accepted);assertEquals(failure,source,buffer.text)
    assertEquals(failure,initial,buffer.multiRanges);assertEquals(failure,TextRange(0,2),buffer.state.selection)
    assertFalse(failure,buffer.snippets.canUndo)
   } finally {
    if(buffer.snippets.inMarkedInput)buffer.snippets.leavingMarkedEvent()
    service.close()
   }
  }
 }

 private val sharedSnippetSyntax="${'$'}{1:x} + ${'$'}1 / ${'$'}CURSOR_NUMBER / ${'$'}CLIPBOARD${'$'}0"

 private fun groupSnippetReply(source:String,token:String,index:Int,clip:String?):JSONObject {
  val indent=" ".repeat(index)
  val syntax=indent+sharedSnippetSyntax
  val item=groupOffer(source,token).put("insertTextFormat",2)
   .put("textEdit",edit(index,0,2,syntax))
   .put("additionalTextEdits",JSONArray().put(edit(0,0,0,"# import\n")))
  val data=item.getJSONObject("data")
  if(clip==null){
   data.put("hickory_context_request",JSONObject().put("version",1).put("variables",JSONArray().put("CLIPBOARD")))
   return item
  }
  val expanded=indent+"x + x / ${index+1} / $clip"
  fun field(index:Int,from:Int,to:Int,id:Int)=JSONObject().put("index",index).put("from",from)
   .put("to",to).put("id",id).put("parent",JSONObject.NULL).put("choices",JSONArray())
  data.put("hickory_snippet",JSONObject().put("version",1).put("syntax",syntax)
   .put("text",expanded).put("fields",JSONArray().put(field(1,index,index+1,0)).put(field(1,index+4,index+5,1))
    .put(field(0,expanded.length,expanded.length,2))))
  return item
 }

 @OptIn(androidx.compose.foundation.ExperimentalFoundationApi::class)
 @Test fun groupedLazySnippetsShareOneContextAndClipboardWithExactNativeHistory()=runBlocking {
  val source="va\nva\n";val initial=roster(0 to 2,3 to 5)
  val buffer=DocumentBuffer(FileNode("a.py","a.py",false,emptyList(),null,null),FileText(source,"base"))
  val engine=Engine("http://127.0.0.1:1")
  var clipboardReads=0
  engine.snippetClipboardReader={clipboardReads++;"clipboard"}
  val service=NativeLanguage(engine,buffer,this);buffer.language=service
  val captured=mutableListOf<JSONObject>()
  try{
   assertTrue(buffer.selectMultiple(initial,source))
   assertTrue(service.accept(groupItem(buffer),query={ offset ->
    assertEquals(5,offset)
    assertEquals("Resolve the current offer before querying the next caret",1,captured.size)
    listOf(groupOffer(source,"peer"))
   },resolution={item->
    assertEquals(source,buffer.text)
    val data=item.getJSONObject("data");val ctx=data.getJSONObject("hickory_context")
    captured.add(ctx)
    val ordinal=ctx.getJSONObject("carets")
    val index=ordinal.getInt("index")
    val selection=ctx.getJSONObject("selection")
    assertEquals(2,ordinal.getInt("count"))
    assertEquals(initial[index].from,selection.getInt("from"));assertEquals(initial[index].to,selection.getInt("to"))
    val token=data.getString("hickory_completion")
    val expected=if(index==0)"primary" else "peer"
    if(ctx.isNull("clipboard")){
     assertEquals(0,clipboardReads);assertEquals(expected,token)
     groupSnippetReply(source,"$expected-negotiation",index,null)
    }else{
     assertEquals(1,clipboardReads);assertEquals("$expected-negotiation",token)
     assertTrue(ctx.getJSONObject("clipboard").getBoolean("available"))
     groupSnippetReply(source,token,index,ctx.getJSONObject("clipboard").getString("text"))
    }
   }))
   assertEquals(1,clipboardReads)
   assertEquals(listOf(0,1,0,1),captured.map {it.getJSONObject("carets").getInt("index")})
   assertEquals(1,captured.map {it.getJSONObject("clock").toString()}.distinct().size)
   assertEquals(1,captured.map {it.getString("random_hex")}.distinct().size)
   val draft="# import\nx + x / 1 / clipboard\n x + x / 2 / clipboard\n"
   assertEquals(draft,buffer.text)
   val next=draft.indexOf('\n',9)+1
   val active=roster(9 to 10,next+1 to next+2)
   assertEquals(active,buffer.multiRanges);assertNotNull(buffer.snippets.parallel)
   assertTrue(buffer.snippets.inputParallel("done"))
   assertEquals("# import\ndone + done / 1 / clipboard\n done + done / 2 / clipboard\n",buffer.text)
   assertTrue(buffer.snippets.undoSource());assertEquals(draft,buffer.text);assertEquals(active,buffer.multiRanges)
   assertTrue(buffer.snippets.undoSource());assertEquals(source,buffer.text);assertEquals(initial,buffer.multiRanges)
   assertNull(buffer.snippets.parallel);assertFalse(buffer.snippets.canUndo)
   assertTrue(buffer.snippets.redoSource());assertEquals(draft,buffer.text);assertEquals(active,buffer.multiRanges)
   assertNotNull(buffer.snippets.parallel);assertEquals(source,buffer.base)
  }finally{service.close()}
 }

 @Test fun groupedClipboardStaysUnreadIfAnyFirstReplyCannotEnterTheGroup()=runBlocking {
  val source="va\nva\n";val initial=roster(0 to 2,3 to 5)
  for(failure in listOf("mixed","reused","malformed","conflicting imports","overlap")){
   val buffer=DocumentBuffer(FileNode("a.py","a.py",false,emptyList(),null,null),FileText(source,"base"))
   val engine=Engine("http://127.0.0.1:1")
   var clipboardReads=0
   engine.snippetClipboardReader={clipboardReads++;"private"}
   val service=NativeLanguage(engine,buffer,this);buffer.language=service
   try{
    assertTrue(buffer.selectMultiple(initial,source))
    assertFalse(service.accept(groupItem(buffer),query={ listOf(groupOffer(source,"peer")) },resolution={item->
     val data=item.getJSONObject("data")
     val token=data.getString("hickory_completion")
     if(token=="primary")groupSnippetReply(source,"rotated",0,null).apply {
      if(failure=="overlap")put("additionalTextEdits",JSONArray().put(edit(1,0,2,"replacement")))
     }
     else when(failure){
      "mixed" -> resolveGroupOffer(groupOffer(source,token))
      "reused" -> groupSnippetReply(source,"rotated",1,null)
      "conflicting imports" -> groupSnippetReply(source,"different",1,null).put("additionalTextEdits",JSONArray().put(edit(0,0,0,"# other\n")))
      "overlap" -> groupSnippetReply(source,"different",1,null).put("additionalTextEdits",JSONArray().put(edit(1,0,2,"replacement")))
      else -> groupSnippetReply(source,"different",1,null).apply {
       getJSONObject("data").getJSONObject("hickory_context_request").put("variables",JSONArray().put("wrong"))
      }
     }
    }))
    assertEquals(failure,0,clipboardReads);assertEquals(failure,source,buffer.text)
    assertEquals(failure,initial,buffer.multiRanges);assertNull(buffer.snippets.parallel)
    assertFalse(failure,buffer.snippets.canUndo)
   } finally {service.close()}
  }
 }

 @Test fun groupedClipboardRetryMustPreserveEachProjectedEditRole()=runBlocking {
  val source="va!\nva!\n";val initial=roster(0 to 2,4 to 6)
  for(failure in listOf("syntax","range","imports")){
   val buffer=DocumentBuffer(FileNode("a.py","a.py",false,emptyList(),null,null),FileText(source,"base"))
   val engine=Engine("http://127.0.0.1:1")
   var clipboardReads=0
   engine.snippetClipboardReader={clipboardReads++;"clipboard"}
   val service=NativeLanguage(engine,buffer,this);buffer.language=service
   try{
    assertTrue(buffer.selectMultiple(initial,source))
    assertFalse(service.accept(groupItem(buffer),query={listOf(groupOffer(source,"peer"))},resolution={item->
     val data=item.getJSONObject("data");val ctx=data.getJSONObject("hickory_context")
     val index=ctx.getJSONObject("carets").getInt("index")
     val token=data.getString("hickory_completion")
     if(ctx.isNull("clipboard"))groupSnippetReply(source,"$token-rotation",index,null)
     else groupSnippetReply(source,token,index,"clipboard").apply {
      val textEdit=getJSONObject("textEdit")
      when(failure){
       "syntax" -> if(index==0){
        val syntax=textEdit.getString("newText")+"!"
        textEdit.put("newText",syntax)
        getJSONObject("data").getJSONObject("hickory_snippet").put("syntax",syntax)
       }
       "range" -> if(index==0)textEdit.getJSONObject("range").getJSONObject("end").put("character",3)
       "imports" -> put("additionalTextEdits",JSONArray().put(edit(0,0,0,"# replaced\n")))
      }
     }
    }))
    assertTrue(service.completionNotice,service.completionNotice.contains("edits changed"))
    assertEquals(failure,1,clipboardReads);assertEquals(failure,source,buffer.text)
    assertEquals(failure,initial,buffer.multiRanges);assertNull(buffer.snippets.parallel)
    assertFalse(failure,buffer.snippets.canUndo)
   }finally{service.close()}
  }
 }

 @Test fun sourceEqualGroupSelectsCaretsOrFieldsWithoutTextHistory()=runBlocking {
  val source="va\nva\n";val initial=roster(0 to 2,3 to 5)
  for(snippet in listOf(false,true)){
   val buffer=DocumentBuffer(FileNode("a.py","a.py",false,emptyList(),null,null),FileText(source,"base"))
   val service=NativeLanguage(Engine("http://127.0.0.1:1"),buffer,this);buffer.language=service
   try{
    assertTrue(buffer.selectMultiple(initial,source))
    assertTrue(service.accept(groupItem(buffer),query={listOf(groupOffer(source,"peer"))},resolution={item->
     val token=item.getJSONObject("data").getString("hickory_completion")
     val row=if(token=="primary")0 else 1
     val syntax=if(snippet)"${'$'}{1:va}${'$'}0" else "va"
     val result=groupOffer(source,token).put("textEdit",edit(row,0,2,syntax))
     if(snippet){
      fun field(index:Int,from:Int,to:Int,id:Int)=JSONObject().put("index",index).put("from",from)
       .put("to",to).put("id",id).put("parent",JSONObject.NULL).put("choices",JSONArray())
      result.put("insertTextFormat",2).getJSONObject("data").put("hickory_snippet",
       JSONObject().put("version",1).put("syntax",syntax).put("text","va")
        .put("fields",JSONArray().put(field(1,0,2,0)).put(field(0,2,2,1))))
     }
     result
    }))
    assertEquals(source,buffer.text);assertEquals("Completion selected",service.completionNotice)
    assertEquals(if(snippet)initial else roster(2 to 2,5 to 5),buffer.multiRanges)
    assertEquals(snippet,buffer.snippets.parallel!=null);assertFalse(buffer.snippets.canUndo)
    assertFalse(buffer.snippets.canRedo)
   }finally{service.close()}
  }
 }

}
</ui:copy>

<ui:file path="apps/android-simple/app/src/test/java/com/hickorydocs/simple/CompletionAcceptanceTest.kt"><ui:paste select="#source-completion-android-witness"/></ui:file>

## Resolve through the actual engine and existing popup

Run the installed basedpyright through the ordinary or runnable fenced
Markdown editor with `--fence-python` or `--runnable-fence-python`.
Add `--rust-editor` for the Rust textarea and `--browser-root` for
Main Browser. In CodeMirror, the runnable fence uses its existing
Edit source text gutter action before placing the caret. The member
witness types a period and an abbreviated
prefix, accepts with Tab, and compares exact draft and caret through
Undo and Redo. It also checks the active argument on both sides of the
comma. The saved Markdown stays byte-identical and the provider's
scratch projection never becomes a workspace file.

The AppKit modes are `--mac-fence-python` and
`--mac-runnable-fence-python`. Add `--rust-editor` for its Rust-backed
variant. They mount the editor in a window, route native key events to
the popup, and check focus, viewport, draft text, history and call hints.
The provider trace checks the translated period and prefix positions in
the private Python document. The owned workspace keeps its original
Markdown and has no generated Python file. Set
`HICKORY_MAC_ROUTED_TEST_BUNDLE` to the matching locally built XCTest
bundle to replay without rebuilding it.

On the owned Android emulator, run `--android-ordinary-fence-python`
or `--android-runnable-fence-python`. Add `rust-` after `android-` for
the Rust-backed editor. The ASCII fixture keeps each keyboard arrow
movement equal to one source offset. Both the member completion and call
stay inside the fence. The native popup frame and the real provider's
active-argument responses are checked independently.

A controlled lazy child supplies standards-expanded completions and an import edit. The browser opens the real native popup, chooses its rendered item, checks the complete draft and exact caret, then uses one ordinary undo/redo. Retained editor identity, geometry and unchanged disk distinguish the interaction from a reconstructed editor or a hidden save. This is a protocol/UI witness, not a claim about the child's language analysis.

The installed TypeScript language server mode starts with an unresolved
identifier and an unopened module that exports the matching function. Select
the module's visible completion to check that its resolved import and primary
replacement enter the draft together between one Undo and Redo. Set
`HICKORY_SIMPLE_TEST_TYPESCRIPT_PROVIDER` to the installed server entry point
and run `python3 scripts/test-source-completion-browser.py --typescript`.
Use `--typescript-group` to offer the same import independently at two
carets and check their one-step source and selection history.

Use `--swift-cpp` for SourceKit-LSP and clangd from the active Xcode toolchain.
The fixtures start with a complete member access. Type the period and a
shorter prefix, inspect the provider offers, and accept with Tab. Undo restores
the prefix. Inside `checkout`, typing the first argument moves the rendered
signature's emphasis to the second parameter. The same replay runs with
`--csharp` and the installed executable in `HICKORY_SIMPLE_TEST_CSHARP_PROVIDER`.
The C# call check moves the caret between two arguments in a complete call.
When the provider omits the active parameter at the second caret, verify that
the full signature is still visible and report the missing parameter index.
Use `--tsx` to test `<` and the component abbreviation `PB` with the installed
TypeScript provider. clangd also handles the `::` namespace access fixture.
Use `--css` and `HICKORY_SIMPLE_TEST_CSS_PROVIDER` for `:` and a CSS color
value from the VS Code CSS language server. Add `--rust-editor` to any of
these provider scenarios to test the same source in the Rust-backed textarea.
The Android fixtures also use the installed providers. Use `--android-swift`,
`--android-cpp` or `--android-csharp` for Compose and insert `rust-` after
`android-` for the retained Rust editor. The replay records the provider
executable and version, typed prefix, accepted text and exact native caret.
SwiftPM may still be indexing when SourceKit-LSP receives the first trigger.
Allow that first native popup to arrive within the host's request budget.
Swift and C++ then replace the member with a call and type its first argument
and comma. The replay checks the draft, retained closing parenthesis, caret,
focus and popup at both argument positions. Set
`HICKORY_ANDROID_TEST_ARTIFACTS` to inspect the active parameter emphasis.
Open nested Swift files from Files after Wasm loads. In that editor, type the
call opener as one key so the signature witness also checks the tracked closing
parenthesis and retained caret.

Use `--rust-python` and `HICKORY_SIMPLE_TEST_PYTHON_PROVIDER` for genuine
Python members and call hints in the bounded Rust textarea. `--rust-snippet`
uses the controlled child to check imports, linked input, field traversal,
Undo and Redo, and a reply held past a caret move.

Build the current engine with
`cargo build --locked -p hickory-cli --example engine_client`.
Then run `python3 scripts/test-source-completion-browser.py --snippet-group`
to check two ordinal expansions, one shared import, linked typing and
restored fields through the existing popup and the controlled child.

Use `--routed` or `--rust-routed` to run a language-specific completion
on every currently routed language in the two Simple Browser editors.
Use `--mac-routed` and `--mac-rust-routed` to exercise the same controlled
children through the two mounted macOS editor variants and their native
input and history callbacks. Use `--mac-installed` and `--mac-rust-installed`
to run the installed Python, Swift, JSX, C# and C++ fixtures used by UIKit.
The shared provider trace forwards JSON-RPC bytes and records the selected
method. Match each member to the child, file, trigger and typed caret before
crediting a mounted acceptance. The C# fixture builds its own .NET 10 project
before either host opens it.
Use `--mac-completion-selection` or `--mac-rust-completion-selection` for
the shared held-documentation fixture. The AppKit window checks the selected
documentation before and after the older reply and then applies the offer.
Set `HICKORY_MAC_COMPLETION_ARTIFACTS` to keep the two mounted captures.

Use `--android-routed` or `--android-rust-routed`
with the matching app installed in an owned emulator. Set
`HICKORY_ANDROID_TEST_SERIAL` and optionally `HICKORY_ANDROID_TEST_ADB`.
The replay moves the native caret, types the fixture trigger and prefix,
and reads the editor text and position from the mounted view hierarchy.
If the active input method consumes injected keys, install the
[Android editor fixture](crates/hick-editor/android-host.md) on the
owned emulator and set `HICKORY_ANDROID_TEST_KEYBOARD_FIXTURE=1`. The
runner selects its test keyboard for this process
and restores the previous input method when it exits.
Wait for the window manager to report a drawn, visible completion popup
before accepting. A provider reply can arrive while Edit is still closing
or before the editor has laid out the offer. Wait for the activity to regain
key focus after the Edit menu closes.
Each language opens a fresh activity and starts its own fixture engine.
Force-stopping one activity can leave its connection holding that engine's
exclusive window. Each subsequent case opens a separate window on a fresh
listener. Keep valid receipts when one fixture fails, and fail the run
after reporting every independent case.
Use `--android-python` or `--android-rust-python` with
`HICKORY_SIMPLE_TEST_PYTHON_PROVIDER` set to basedpyright's language-server
script. This replay checks a genuine class member and the `pC`
abbreviation through the mounted editor. It records the provider launch,
then checks the accepted text and native history. Type the first call
argument and wait for the signature popup at the next argument, with the
caret before the automatically paired closer. Set
`HICKORY_ANDROID_TEST_ARTIFACTS` to retain the frame for visual inspection.
Use `--android-tsx` or `--android-rust-tsx` with
`HICKORY_SIMPLE_TEST_TYPESCRIPT_PROVIDER` set to TypeScript Language
Server's CLI script. The adjacent TypeScript package supplies the
compiler. This fixture types `<` and completes `PB` from a declared
component.
The shipped browser root loads the Simple entry module. Use `--root-routed`
to exercise that entry at `/` with the main web server configuration.
The fixture table must agree with the generated inventory. A child
reports the language identifier it received and the prefix observed on
the wire. The browser then checks Tab acceptance, exact Undo and Redo,
editor identity and viewport. The Python driver compares saved bytes.
This test uses a controlled reply, so it cannot establish the analysis
capabilities of an installed language server. Use
`--browser-completion-selection` to verify the selected row's deferred
documentation. Add `--root-routed` for the main entry or `--rust-editor`
for the Rust-backed field. The driver sees the obsolete reply reach the
browser, and the Python harness verifies the child provider's reply order.

Use `--nested-completion` or `--assembled-completion` to send those same
gestures to authored Markdown. Add `--mac-completion-selection` or
`--mac-rust-completion-selection` to mount an AppKit editor. Use
`--android-completion-selection` or `--android-rust-completion-selection`
with the corresponding Android APK. The Android fixture uses an ASCII
heading so physical arrow keys can count the offsets from the focused
selection. Give the child provider
the projected Python row and column, and give the browser the authored
row and UTF-16 column. Writing through the primary completion must leave
the surrounding tags, the other occurrence in prose and the saved source
intact. The replay also checks that no output appears on disk. Use
`--contributor-completion` to open the separate project entry first, then
edit a copy fragment in its contributing Markdown file. Check both saved
files and preserve literal `#` and `%` in the contributor's path.
`--contributor-signature` also types a call after completion. Add the
matching AppKit or Android selection flag for a native replay.
Check both active arguments in the mounted editor and their exact projected
columns at the provider. Hold an earlier call hint while the contributor
changes. The stale provider reply reaches the workspace but cannot replace
the active argument. On Android, refresh the open hint through the existing
Edit menu and compare its visible pixels after the held reply returns.

Use `--android-completion-selection` or `--android-rust-completion-selection`
to replay deferred documentation. Physical arrow events select the held
row, then wrap to the target offer. The target documentation must expand
the popup while the earlier reply is pending. Compare the on-screen popup
pixels after the obsolete reply arrives, then accept by Tab and check native
Undo and Redo with the same source and caret assertions as the other routes.

Use `--android-occurrences` or `--android-rust-occurrences` with a
mounted Android editor and the basedpyright entry point in
`HICKORY_SIMPLE_TEST_PYTHON_PROVIDER`. Move the caret to an outer binding,
use the touch Edit menu in both directions, then repeat from the inner
binding. Compare the focused source, exact caret, saved bytes and editor
bounds with the same keyboard state. The disposable emulator uses its
hardware keyboard for positioning the initial caret in each binding.

<ui:copy id="source-completion-browser-engine-witness">
"""Exercise the completion popup through the actual engine and child providers."""
from contextlib import contextmanager
import importlib.util
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import socket
import subprocess
import sys
import tempfile
import time
import urllib.parse
import xml.etree.ElementTree as ET
ROOT=Path(__file__).resolve().parents[1]

INSTALLED_COMPLETION_LANGUAGES = ("python", "swift", "typescriptreact", "csharp", "cpp")

TYPESCRIPT_PATH = "main.ts"
TYPESCRIPT_FRAGMENT = "export const result = hickUniqueAn\n"
TYPESCRIPT_GROUP_FRAGMENT = TYPESCRIPT_FRAGMENT + "export const second = hickUniqueAn\n"
TYPESCRIPT_MODULE = "export function hickUniqueAnswer() { return 42; }\n"
TYPESCRIPT_COMPLETION = (
    'import { hickUniqueAnswer } from "./answers";\n\n'
    "export const result = hickUniqueAnswer\n"
)

def member_fixtures(root, mode, *, only=None):
    if mode == "--tsx":
        provider = Path(os.environ["HICKORY_SIMPLE_TEST_TYPESCRIPT_PROVIDER"]).resolve(strict=True)
        (root / "tsconfig.json").write_text(json.dumps({"compilerOptions": {"jsx": "preserve"}}))
        sources = {"view.tsx": "function PriceBadge() { return null; }\nexport const rendered = <PriceBadge />;\n"}
        servers = {"typescriptreact": {"command": ["node", str(provider), "--stdio"]}}
    elif mode == "--css":
        provider = Path(os.environ["HICKORY_SIMPLE_TEST_CSS_PROVIDER"]).resolve(strict=True)
        sources = {"badge.css": ".badge { color:azure; }\n"}
        servers = {"css": {"command": ["node", str(provider), "--stdio"]}}
    elif mode == "--csharp":
        provider = Path(os.environ["HICKORY_SIMPLE_TEST_CSHARP_PROVIDER"]).resolve(strict=True)
        (root / "Reader.csproj").write_text('''<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup><TargetFramework>net10.0</TargetFramework><OutputType>Exe</OutputType></PropertyGroup>
</Project>
''')
        sources = {"Program.cs": '''class Book {
    public int priceCents = 799;
    public int checkout(int amount, int currency) => currency;

    static int Main() {
        var book = new Book();
        book.checkout(11, 22);
        return book.priceCents;
    }
}
'''}
        servers = {"csharp": {"command": [str(provider)]}}
    else:
        (root / "Package.swift").write_text('''// swift-tools-version: 6.0
import PackageDescription
let package = Package(name: "Reader", targets: [.executableTarget(name: "Reader")])
''')
        (root / "compile_flags.txt").write_text("-std=c++20\n")
        sources = {"Sources/Reader/main.swift": '''struct Book {
    /// The unit price, measured in cents.
    var priceCents: Int = 799
    func checkout(amount: Int, currency: String) -> String { currency }
}
let book = Book()
let _ = book.priceCents
''', "reader.cpp": '''struct Book {
  /// The unit price, measured in cents.
  int priceCents = 799;
  int checkout(int amount, int currency) { return currency; }
};
int main() {
  Book book;
  return book.priceCents;
}
''', "scope.cpp": '''namespace Prices { constexpr int priceCents = 799; }
int main() { return Prices::priceCents; }
'''}
        if only:
            suffix = {"swift": ".swift", "cpp": ".cpp"}[only]
            sources = {path: source for path, source in sources.items() if path.endswith(suffix)}
        servers = {language: {"command": [subprocess.check_output(["xcrun", "--find", binary], text=True).strip()]}
                   for language, binary in [("swift", "sourcekit-lsp"), ("cpp", "clangd")]
                   if only is None or language == only}
    for path, source in sources.items():
        (root / path).parent.mkdir(parents=True, exist_ok=True)
        (root / path).write_bytes(source.encode())
    if "swift" in servers:
        subprocess.run(["swift", "build", "--package-path", str(root), "--scratch-path", str(root.parent / "swift-build")],
                       check=True, timeout=120)
    return sources, servers


PROVIDER_TRACE = r'''
import json, signal, subprocess, sys, time
from pathlib import Path
from threading import Lock, Thread

event_file = Path(sys.argv[1])
methods = set(sys.argv[2].split(","))
with event_file.with_suffix('.stderr.log').open('wb') as stderr:
    provider = subprocess.Popen(sys.argv[3:], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=stderr)
requests = set()
guard = Lock()

def terminate(*_):
    raise SystemExit

signal.signal(signal.SIGTERM, terminate)

def forward(source, target, outgoing):
    try:
        while True:
            headers = []
            length = None
            while line := source.readline():
                headers.append(line)
                if not line.strip():
                    break
                key, value = line.split(b':', 1)
                if key.strip().lower() == b'content-length':
                    length = int(value.strip())
            if length is None:
                return
            body = source.read(length)
            if len(body) != length:
                return
            message = json.loads(body)
            with guard:
                identifier = message.get('id')
                if outgoing and message.get('method') in methods:
                    requests.add(identifier)
                    event = 'request'
                elif not outgoing and identifier in requests and 'method' not in message:
                    requests.remove(identifier)
                    event = 'response'
                else:
                    event = None
                if event:
                    with event_file.open('a') as receipt:
                        receipt.write(json.dumps({'event': event, 'time': time.time(), 'message': message})+'\n')
            target.write(b''.join(headers)+body)
            target.flush()
    except BrokenPipeError:
        return

reader = Thread(target=forward, args=(provider.stdout, sys.stdout.buffer, False), daemon=True)
reader.start()
try:
    forward(sys.stdin.buffer, provider.stdin, True)
finally:
    provider.stdin.close()
    if provider.poll() is None:
        provider.terminate()
    try:
        provider.wait(timeout=4)
    except subprocess.TimeoutExpired:
        provider.kill()
        provider.wait()
'''

ROUTED_CASES = {
    "bats": ("smoke.bats", '@test "message" {\n  run echo ready\n}\n', "echo", ""),
    "c": ("reader.c", "struct Book { int priceCents; };\nint read_price(struct Book *book) { return book->priceCents; }\n", "priceCents", "->"),
    "cpp": ("prices.cpp", "namespace Prices { int cents = 42; }\nint price() { return Prices::cents; }\n", "cents", "::"),
    "csharp": ("Reader.cs", "Console.WriteLine(book.PriceCents);\n", "PriceCents", "."),
    "css": ("badge.css", ".badge { color:azure; }\n", "azure", ":"),
    "dart": ("reader.dart", "int readPrice(Book book) => book.priceCents;\n", "priceCents", "."),
    "dockerfile": ("Dockerfile", "FROM alpine:3\nWORKDIR /app\n", "WORKDIR", ""),
    "elixir": ("reader.ex", "defmodule Reader do\n  def first(items), do: Enum.at(items, 0)\nend\n", "at", "."),
    "fsharp": ("Reader.fs", "module Reader\nlet prices = List.map ((*) 2) [1; 2]\n", "map", "."),
    "go": ("reader.go", 'package reader\nimport "fmt"\nfunc show() { fmt.Println("ready") }\n', "Println", "."),
    "groovy": ("reader.groovy", 'def name = "Hickory"\nprintln name.toUpperCase()\n', "toUpperCase", "."),
    "haskell": ("Reader.hs", 'module Reader where\nname = take 4 "Hickory"\n', "take", ""),
    "html": ("reader.html", "<main><article>Ready</article></main>\n", "article", "<"),
    "java": ("Reader.java", 'class Reader { void run() { System.out.println("ready"); } }\n', "println", "."),
    "javascript": ("reader.js", "const names = words.map(word => word.trim());\n", "trim", "."),
    "javascriptreact": ("reader.jsx", "const view = <PriceBadge />;\n", "PriceBadge", "<"),
    "json": ("settings.json", '{"ready":true}\n', "true", ":"),
    "kotlin": ("Reader.kt", "fun readPrice(book: Book) = book.priceCents\n", "priceCents", "."),
    "less": ("reader.less", "@accent: #036;\n.badge { color: @accent; }\n", "accent", "@"),
    "lua": ("reader.lua", "local count = math.floor(4.2)\n", "floor", "."),
    "markdown": ("README.md", "# Reader\n\nSee the [guide](guide.md).\n", "guide.md", ""),
    "nix": ("reader.nix", "{ inherit (builtins) attrNames; }\n", "attrNames", ""),
    "php": ("reader.php", "<?php\nfunction readPrice($book) { return $book->priceCents; }\n", "priceCents", "->"),
    "python": ("reader.py", "book = Book()\nprice = book.priceCents\n", "priceCents", "."),
    "r": ("reader.r", "answer <- stats::median(c(3, 4, 9))\n", "median", "::"),
    "ruby": ("reader.rb", "message = words.join(', ')\n", "join", "."),
    "rust": ("reader.rs", "fn price() -> u32 { Prices::DEFAULT_CENTS }\n", "DEFAULT_CENTS", "::"),
    "scala": ("Reader.scala", "val names = items.map(_.name)\n", "name", "."),
    "scss": ("reader.scss", "$accent: #036;\n.badge { color: $accent; }\n", "accent", "$"),
    "shellscript": ("reader.sh", 'printf "%s\\n" "$HOME"\n', "HOME", "$"),
    "sql": ("reader.sql", "SELECT price_cents FROM books WHERE id = 42;\n", "WHERE", ""),
    "swift": ("Reader.swift", "let price: Int = book.priceCents\n", "priceCents", "."),
    "terraform": ("main.tf", 'variable "price" { default = 42 }\noutput "price" { value = var.price }\n', "price", "."),
    "toml": ("reader.toml", '[package]\nname = "reader"\nversion = "0.1.0"\n', "version", ""),
    "typescript": ("reader.ts", "const price: number = book.priceCents;\n", "priceCents", "."),
    "typescriptreact": ("reader.tsx", "export const view = <PriceBadge />;\n", "PriceBadge", "<"),
    "vb": ("Reader.vb", "Module Reader\n  Sub Main()\n    Console.WriteLine(42)\n  End Sub\nEnd Module\n", "WriteLine", "."),
    "xml": ("reader.xml", "<book><price>42</price></book>\n", "price", "<"),
    "yaml": ("reader.yaml", "book:\n  price_cents: 42\n  available: true\n", "available", ""),
    "zig": ("reader.zig", 'const std = @import("std");\nconst maximum = std.math.maxInt(u32);\n', "maxInt", "."),
}


def routed_fixtures(root, folder, *, languages=None):
    generated = (ROOT / "apps/web/src/editor/generated/languages.ts").read_text()
    names = generated.split("export const ROUTED_LANGUAGE_IDS:", 1)[1].split("];", 1)[0]
    routed = set(re.findall(r'"([a-z]+)"', names))
    assert set(ROUTED_CASES) == routed, (routed - ROUTED_CASES.keys(), ROUTED_CASES.keys() - routed)
    selected = os.environ.get("HICKORY_SIMPLE_TEST_ROUTED_IDS")
    requested = set(languages) if languages is not None else set(selected.split(",")) if selected else routed
    assert requested <= routed, requested - routed
    cases = {}
    for language in sorted(requested):
        path, source, label, trigger = ROUTED_CASES[language]
        before, match, _ = source.rpartition(label)
        # Closing names and repeated declarations can share the same spelling.
        if trigger and not before.endswith(trigger):
            index = source.index(trigger + label) + len(trigger)
            before, match = source[:index], label
        assert match == label and before.endswith(trigger), (language, before)
        cases[language] = {
            "path": path, "source": source, "label": label, "trigger": trigger,
            "prefix": label[:min(2, len(label) - 1)], "anchor": len(before.encode("utf-16-le")) // 2,
            "line": before.count("\n"), "character": len(before.rsplit("\n", 1)[-1].encode("utf-16-le")) // 2,
        }
        (root / path).write_bytes(source.encode())
    profiles = folder / "routes.json"
    profiles.write_text(json.dumps(cases))
    events = folder / "routes.jsonl"
    provider = ROOT / "scripts/controlled-action-provider.py"
    servers = {language: {"command": [sys.executable, str(provider), language, str(events),
                                       str(folder / "routed-release"), str(profiles)]} for language in cases}
    return cases, servers, events


def completion_selection_fixtures(root, folder):
    cases, servers, events = routed_fixtures(root, folder, languages=("python",))
    cases["python"].update({
        "alternateLabels": ["pricePerItem", "priceBeforeTax", "priceAfterTax", "priceDisplay"],
        "deferredDocumentation": {"priceBeforeTax": "Price before tax is applied.", "priceCents": "Unit price in cents."},
        "heldDocumentation": "priceBeforeTax",
    })
    (folder / "routes.json").write_text(json.dumps(cases))
    return cases, servers, events


def authored_completion_fixtures(root, folder, layout, *, ascii_only=False, call=False):
    cases, servers, events = completion_selection_fixtures(root, folder)
    case = cases["python"]
    if call:
        case["callParameters"] = {"first": "amount", "second": "currency", "typed": "11, "}
        (folder / "routes.json").write_text(json.dumps(cases))
    output = case["path"]
    body = case["source"]
    # Only the Markdown owns these bytes. The engine opens an in-memory child.
    (root / output).unlink()
    title = "Notebook" if ascii_only else "Café 🐝"
    heading = f'<h:doc xmlns:h="http://www.hickorydocs.com/1.0">\n# {title}\n\nRead about priceCents.\n\n'
    if layout == "nested":
        source = (heading + '<h:file path="outer.txt">\nOuter text.\n'
                  + f'<h:file path="{output}">\n' + body + '</h:file>\n'
                  + 'More outer text.\n</h:file>\n</h:doc>\n')
    else:
        fragment = '<h:copy id="members">' + body + '</h:copy>\n'
        product = f'<h:file path="{output}"><h:paste select="#members"/></h:file>\n</h:doc>\n'
        if layout == "contributor":
            contributor = "chapter%#.md"
            entry = (heading + f'<h:project sources="{contributor}"/>\n' + product)
            (root / "project.md").write_bytes(entry.encode())
            source = heading + fragment + '</h:doc>\n'
        else:
            source = heading + '<h:project/>\n' + fragment + product
    path = {"assembled": "project.md", "contributor": "chapter%#.md"}.get(layout, "chapter.md")
    (root / path).write_bytes(source.encode())
    line_before = source[:source.index("book." + case["label"]) + len("book.")]
    cases["python"] = {
        **case, "path": path, "source": source, "layout": layout, "projectedPath": output,
        **({"projectPath": "project.md", "projectSource": entry} if layout == "contributor" else {}),
        "anchor": len(line_before.encode("utf-16-le")) // 2,
        "line": line_before.count("\n"),
        "character": len(line_before.rsplit("\n", 1)[-1].encode("utf-16-le")) // 2,
        "projectedLine": case["line"], "projectedCharacter": case["character"],
    }
    (folder / "authored-routes.json").write_text(json.dumps(cases))
    return cases, servers, events


def completion_profiles_path(folder):
    authored = folder / "authored-routes.json"
    return authored if authored.exists() else folder / "routes.json"


def verify_documentation_reply_order(observed):
    replies = [event["documentation_returned"] for event in observed if "documentation_returned" in event]
    assert replies[:2] == ["priceCents", "priceBeforeTax"], replies
    return replies


def verify_routed_receipt(root, language, case, observed):
    opened = [event for event in observed if event.get("route_open") == language]
    offered = [event for event in observed if event.get("route_completion") == language]
    assert opened and all(event["languageId"] == language for event in opened), opened
    assert any(event["prefix"] == case["prefix"] for event in offered), offered
    if case["trigger"]:
        assert any(event["context"].get("triggerCharacter") == case["trigger"][-1]
                   for event in offered if event["context"]), offered
    assert (root / case["path"]).read_bytes() == case["source"].encode()
    if output := case.get("projectedPath"):
        reached_member = [event for event in offered if event["prefix"] == case["prefix"]]
        assert any(urllib.parse.urlsplit(event["uri"]).path.endswith("/" + output)
                   and event["position"] == {"line": case["projectedLine"],
                                             "character": case["projectedCharacter"] + len(case["prefix"])}
                   for event in reached_member), reached_member
        assert not (root / output).exists()
    if call := case.get("callParameters"):
        signatures = [row for row in observed if row.get("route_signature") == language]
        first = case["projectedCharacter"] + len("checkout(")
        for active, column in enumerate((first, first + len(call["typed"]))):
            assert any(event["activeParameter"] == active
                       and event["position"] == {"line": case["projectedLine"], "character": column}
                       and urllib.parse.urlsplit(event["uri"]).path.endswith("/" + case["projectedPath"])
                       for event in signatures), signatures
    if project := case.get("projectPath"):
        assert (root / project).read_bytes() == case["projectSource"].encode()
    return opened


def verify_agent_draft_snippet(root, draft_file, events):
    observed = [json.loads(line) for line in events.read_text().splitlines()]
    scopes = [row["uri"] for row in observed if row.get("route_root") == "python"]
    completions = [row["uri"] for row in observed if row.get("route_completion") == "python" and row["prefix"] == "inv"]
    assert len(scopes) == 1 and scopes[0].startswith("file:///"), observed
    scope = scopes[0].rstrip("/")
    assert not scope.startswith(root.as_uri().rstrip("/") + "/") and scope != root.as_uri(), observed
    assert completions and all(uri.rsplit("/", 1)[0] == scope for uri in completions), observed
    assert draft_file.read_bytes() == b"Saved document stays separate.\r\n"
    assert not list(root.rglob("*.py"))


def mac_routed_acceptance(root, folder, cases, events, origin, *, rust, installed=None):
    receipt_path = folder / "appkit.json"
    host = "Rust-backed AppKit" if rust else "AppKit"
    environment = {**os.environ, "HICKORY_RUST_EDITOR": "1" if rust else "0",
                   "HICKORY_EDITOR_COLLABORATION": "0",
                   "HICKORY_MAC_ROUTED_INSTALLED": str(int(installed is not None)),
                   "HICKORY_MAC_ROUTED_ENGINE": origin,
                   "HICKORY_MAC_ROUTED_CASES": str(completion_profiles_path(folder)),
                   "HICKORY_MAC_ROUTED_RECEIPT": str(receipt_path)}
    if not environment.get("DEVELOPER_DIR"):
        environment["DEVELOPER_DIR"] = subprocess.check_output(
            ["just", "_xcode-developer-dir"], cwd=ROOT, text=True,
        ).strip()
    options = ["--filter", "MacCaretCompletionTests/testLiveRoutedCompletions"]
    command = ["just", "_apple-simple-swift", "test"] if rust else [
        "swift", "test", "--package-path", "apps/apple-simple",
        "--scratch-path", "target/apple-simple-appkit-spm",
    ]
    if bundle := environment.get("HICKORY_MAC_ROUTED_TEST_BUNDLE"):
        command = ["xcrun", "xctest", "-XCTest", "HickorySimpleTests.MacCaretCompletionTests/testLiveRoutedCompletions"]
        options = [str(Path(bundle).resolve(strict=True))]
    completed = subprocess.run(command + options, cwd=ROOT, env=environment, timeout=420)
    if not receipt_path.exists() or (installed is None and not events.exists()):
        raise RuntimeError(f"AppKit replay exited {completed.returncode} without a mounted provider receipt.")
    receipts = json.loads(receipt_path.read_text())
    observed = [json.loads(line) for line in events.read_text().splitlines()] if installed is None else None
    failed = []
    for language, case in cases.items():
        try:
            receipt = receipts[language]
            if "error" in receipt:
                raise AssertionError(receipt["error"])
            if installed is None:
                provider = {"provider": "controlled child LSP",
                            "opened": verify_routed_receipt(root, language, case, observed)}
            else:
                provider = {"provider": check_installed_completion(root, language, case, installed[language])}
            if "heldDocumentation" in case:
                provider["documentationReplyOrder"] = verify_documentation_reply_order(observed)
            print(json.dumps({"language": language, "host": host, **provider,
                              "trigger": case["trigger"] or "Complete", **receipt}), flush=True)
        except (AssertionError, KeyError, OSError) as error:
            failed.append(language)
            print(json.dumps({"language": language, "host": host, "error": str(error)}), flush=True)
    artifacts = os.environ.get("HICKORY_MAC_COMPLETION_ARTIFACTS")
    if artifacts and any("heldDocumentation" in case for case in cases.values()):
        destination = Path(artifacts)
        destination.mkdir(parents=True, exist_ok=True)
        for image in folder.glob("completion-*.png"):
            shutil.copyfile(image, destination / image.name)
    assert completed.returncode == 0 and not failed, f"Unverified {host} completions: " + ", ".join(failed)


def routed_acceptance(driver, root, cases, events, *, rust):
    failed = []
    for language, case in cases.items():
        offset = events.stat().st_size if events.exists() else 0
        try:
            selection = "heldDocumentation" in case
            documentation_gate = {"documentationGate": str(root.parent / "routed-release")} if selection else {}
            receipt = driver.act("routed-language-completion", url=driver.url, rust=rust,
                                 detail="Controlled " + language, **documentation_gate, **case)
            with events.open() as wire:
                wire.seek(offset)
                observed = [json.loads(line) for line in wire]
            opened = verify_routed_receipt(root, language, case, observed)
            if selection:
                receipt["documentationReplyOrder"] = verify_documentation_reply_order(observed)
            print(json.dumps({"language": language, "rust": rust, "provider": "controlled child LSP",
                              "layout": case.get("layout", "plain"),
                              "entry": driver.url, "trigger": case["trigger"] or "Control+Space",
                              "opened": opened, **receipt}), flush=True)
        except (AssertionError, OSError) as error:
            failed.append(language)
            wire = ([json.loads(line) for line in events.read_text().splitlines() if line]
                    if events.exists() else [])
            print(json.dumps({"language": language, "rust": rust, "error": str(error),
                              "providerEvents": wire[-16:]}), flush=True)
    assert not failed, "Unverified routed completions: " + ", ".join(failed)


def member_acceptance(driver, root, saved, *, rust=False):
    for path, source in saved.items():
        swift = path.endswith(".swift")
        parameters = None
        if path == "view.tsx":
            label, trigger, prefix = "PriceBadge", "<", "PB"
        elif path == "scope.cpp":
            label, trigger, prefix = "priceCents", "::", "pr"
        elif path == "badge.css":
            label, trigger, prefix = "azure", ":", "az"
        else:
            label, trigger, prefix = "priceCents", ".", "pr"
            parameters = {
                "typed": "amount: 1, " if swift else "1, ",
                "first": "amount: Int" if swift else "int amount",
                "second": "currency: String" if swift else "int currency",
            }
            if path.endswith(".cs"):
                arguments = source.index("checkout(11, 22)") + len("checkout(")
                parameters["existing"] = [arguments + 1, arguments + len("11, 2")]
        receipt = driver.act("member-and-call-completion", url=driver.url, path=path,
                             label=label, trigger=trigger, prefix=prefix, callParameters=parameters, rust=rust)
        assert (root / path).read_bytes() == source.encode()
        print(json.dumps({"path": path, **receipt}))


def typescript_fixture(root, grouped):
    provider = Path(os.environ["HICKORY_SIMPLE_TEST_TYPESCRIPT_PROVIDER"]).resolve(strict=True)
    if not provider.is_file():
        raise RuntimeError("The installed TypeScript language server entry point must be a file.")
    fragment = TYPESCRIPT_GROUP_FRAGMENT if grouped else TYPESCRIPT_FRAGMENT
    saved = {TYPESCRIPT_PATH: fragment, "answers.ts": TYPESCRIPT_MODULE}
    for path, source in saved.items():
        (root / path).write_bytes(source.encode())
    (root / "tsconfig.json").write_text(json.dumps({
        "compilerOptions": {"target": "ES2022"}, "include": ["*.ts"],
    }))
    return saved, {"typescript": {"command": ["node", str(provider), "--stdio"]}}


def typescript_acceptance(driver, root, saved, size, grouped):
    def carets(source, identifier):
        return [{"from": match.end(), "to": match.end()} for match in re.finditer(rf"\b{identifier}$", source, re.MULTILINE)]

    path = TYPESCRIPT_PATH
    before = saved[path]
    after = TYPESCRIPT_COMPLETION
    if grouped:
        after = after.replace(";", "", 1) + "export const second = hickUniqueAnswer\n"
    before_carets = carets(before, "hickUniqueAn")
    after_carets = carets(after, "hickUniqueAnswer")
    primary = 1 if grouped else 0
    if grouped:
        assert driver.act("editor-selections", path=path, ranges=before_carets, primary=primary) == {
            "ranges": before_carets, "primary": primary,
        }
    assert not any("answers.ts" in label for label in driver.act("tabs"))
    deadline = time.monotonic() + 20
    while True:
        choices = driver.act("completion-open", path=path, offset=before_carets[primary]["to"], keepSelection=grouped)
        if any("hickUniqueAnswer" in choice and "./answers" in choice for choice in choices):
            break
        assert time.monotonic() < deadline, choices
    assert driver.act("search-source", path=path) == before
    notice = driver.act("completion-choose", title="hickUniqueAnswer")
    assert "Completion applied" in notice, notice
    assert driver.act("search-source", path=path) == after
    assert driver.act("editor-selections", path=path) == {"ranges": after_carets, "primary": primary}
    driver.act("undo", path=path)
    assert driver.act("search-source", path=path) == before
    assert driver.act("editor-selections", path=path) == {"ranges": before_carets, "primary": primary}
    driver.act("redo", path=path)
    assert driver.act("search-source", path=path) == after
    assert driver.act("editor-selections", path=path) == {"ranges": after_carets, "primary": primary}
    assert driver.act("editor-is-retained", path=path)
    assert driver.act("editor-size", path=path) == size
    assert not any("answers.ts" in label for label in driver.act("tabs"))
    for name, source in saved.items():
        assert (root / name).read_bytes() == source.encode()
    print("PASS: installed TypeScript provider resolved one shared import, with one Undo/Redo and unchanged saved bytes")


def grouped_snippet_acceptance(driver, root, path, source, size, events):
    original = {"ranges": [{"from": 3, "to": 3}, {"from": 13, "to": 13}], "primary": 1}
    driver.act("editor-selections", path=path, **original)
    deadline = time.monotonic() + 20
    while True:
        choices = driver.act("completion-open", path=path, keepSelection=True)
        if any("python completion" in choice for choice in choices):
            break
        assert time.monotonic() < deadline, choices
    notice = driver.act("completion-choose", title="python completion")
    assert "Completion applied" in notice, notice
    after = "1:😀 + 1:😀 = 1\n2:😀 + 2:😀 = 2\n# imported\n"
    fields = {"ranges": [{"from": 0, "to": 4}, {"from": 16, "to": 20}], "primary": 1}
    assert driver.act("source-text-state", path=path)["source"] == after
    assert driver.act("editor-selections", path=path) == fields
    driver.act("undo", path=path)
    assert driver.act("source-text-state", path=path)["source"] == source
    assert driver.act("editor-selections", path=path) == original
    driver.act("redo", path=path)
    assert driver.act("source-text-state", path=path)["source"] == after
    assert driver.act("editor-selections", path=path) == fields
    driver.act("type-source-selection", path=path, text="linked")
    assert driver.act("source-text-state", path=path)["source"] == "linked + linked = 1\nlinked + linked = 2\n# imported\n"
    assert driver.act("editor-is-retained", path=path)
    assert driver.act("editor-size", path=path) == size
    assert (root / path).read_bytes() == source.encode()
    observed = [json.loads(line) for line in events.read_text().splitlines()]
    assert sum("completion_resolved" in row for row in observed) == 2, observed
    print("PASS: grouped snippets retained both ordinal fields and mirrors through one Undo/Redo with one shared import")


def fenced_python_source(body, kind, *, heading="# Notebook 🐝"):
    attributes = ' exec="true" id="book"' if kind == "runnable" else ""
    return (
        heading + "\n\n  ```python" + attributes + "\n"
        + "".join("  " + line for line in body.splitlines(keepends=True))
        + "  ```\n\n```python\nneighbor = 1\n```\n"
    )


def installed_member_fixture(root, folder, language, *, fence=None, ascii_only=False):
    if language == "python":
        name = "basedpyright"
        server = Path(os.environ["HICKORY_SIMPLE_TEST_PYTHON_PROVIDER"]).resolve(strict=True)
        path, label, trigger, prefix = "reader.py", "priceCents", ".", "pC"
        source = (
            "class Book:\n"
            "    priceCents: int = 799\n"
            "    def checkout(self, amount: int, currency: str) -> str:\n"
            "        return currency\n"
            "\n"
            "book = Book()\n"
            "price = book.priceCents\n"
        )
        if fence:
            path = "reader.md"
            heading = "# Notebook" if ascii_only else "# Notebook 🐝"
            source = fenced_python_source(source, fence, heading=heading)
        (root / path).write_bytes(source.encode())
    elif language == "typescriptreact":
        name = "typescript-language-server"
        sources, servers = member_fixtures(root, "--tsx")
        path, label, trigger, prefix = "view.tsx", "PriceBadge", "<", "PB"
        source = sources[path]
        server = Path(servers[language]["command"][1])
        compiler = server.parent.parent.parent / "typescript"
        assert (compiler / "lib" / "tsserver.js").is_file(), compiler
        (root / "node_modules").mkdir()
        (root / "node_modules" / "typescript").symlink_to(compiler, target_is_directory=True)
    else:
        if language == "csharp":
            name, path = "csharp-ls", "Program.cs"
            sources, servers = member_fixtures(root, "--csharp")
        else:
            name, path = {"swift": ("SourceKit-LSP", "Sources/Reader/main.swift"),
                          "cpp": ("clangd", "reader.cpp")}[language]
            sources, servers = member_fixtures(root, "--swift-cpp", only=language)
        source = sources[path]
        label, trigger, prefix = "priceCents", ".", "pr"
        provider = servers[language]["command"]
        server = Path(provider[0]).resolve(strict=True)
        version_command = ["xcrun", "swift"] if language == "swift" else provider
        version = subprocess.check_output([*version_command, "--version"], text=True, timeout=10).splitlines()[0]

    if language in {"python", "typescriptreact"}:
        manifest = server.parent / "package.json"
        if not manifest.is_file():
            manifest = server.parent.parent / "package.json"
        package = json.loads(manifest.read_text())
        assert package["name"] == name, package["name"]
        version = package["version"]
        provider = ["node", str(server), "--stdio"]

    anchor = source.rindex(label)
    preceding = source[:anchor]
    case = {
        "path": path, "source": source, "label": label, "trigger": trigger, "prefix": prefix,
        "anchor": len(preceding.encode("utf-16-le")) // 2,
        "line": preceding.count("\n"), "character": len(preceding.rsplit("\n", 1)[-1].encode("utf-16-le")) // 2,
    }
    if fence:
        case.update(fence=fence, projectedLine=case["line"] - 3, projectedCharacter=case["character"] - 2)
    launch = folder / f"{language}-provider-launch"
    command = [
        sys.executable, "-c",
        "import os, sys; from pathlib import Path; "
        "Path(sys.argv[1]).write_text(sys.argv[2]); os.execvp(sys.argv[3], sys.argv[3:])",
        str(launch), str(server), *provider,
    ]
    return {language: case}, {language: {"command": command}}, launch, {
        "name": name, "version": version, "server": str(server),
    }


def traced_provider_command(folder, name, command, method='textDocument/definition'):
    bridge = folder/f'{name}-trace.py'
    bridge.write_text(PROVIDER_TRACE)
    return [sys.executable, str(bridge), str(folder/f'{name}-provider.jsonl'), method, *command]

def provider_uri_path(uri):
    address = urllib.parse.urlsplit(uri)
    assert address.scheme == 'file' and not address.netloc, uri
    return Path(urllib.parse.unquote(address.path)).resolve()

def check_installed_completion(workspace, language, case, installed):
    provider = {name: value for name, value in installed.items() if name != 'launch'}
    assert Path(installed['launch']).read_text() == provider['server'], provider
    trace = workspace.parent/f'{language}-provider.jsonl'
    source_path = (workspace/case['path']).resolve()
    requests, replies = {}, {}
    for line in trace.read_text().splitlines():
        row = json.loads(line)
        message = row['message']
        if row['event'] == 'request':
            if message['method'] != 'textDocument/completion':
                continue
            params = message['params']
            child = provider_uri_path(params['textDocument']['uri'])
            if case.get("fence"):
                if child.suffix == ".py" and child.parent.parent.name.startswith("hick-inspection-"):
                    assert not child.exists(), child
                    requests[message['id']] = params
            elif child == source_path:
                requests[message['id']] = params
        else:
            result = message.get('result')
            replies[message['id']] = result.get('items', []) if isinstance(result, dict) else result or []
    trigger, offer = None, None
    line = case.get("projectedLine", case["line"])
    character = case.get("projectedCharacter", case["character"])
    for identifier, params in requests.items():
        position = params['position']
        if position['line'] != line:
            continue
        context = params.get('context') or {}
        if position['character'] == character and context.get('triggerCharacter') == case['trigger']:
            trigger = position
        if position['character'] == character + len(case['prefix']):
            if any(item['label'].strip() == case['label'] for item in replies.get(identifier, [])):
                offer = position
    assert trigger is not None and offer is not None, (language, case, requests, trace)
    assert source_path.read_bytes() == case['source'].encode()
    if case.get("fence"):
        assert not list(workspace.glob("*.py"))
    return {**provider, 'trigger_position': trigger, 'offer_position': offer}

def installed_completion_fixtures(root, folder, languages, *, fence=None, ascii_only=False):
    cases, servers, providers = {}, {}, {}
    for language in languages:
        profile, server, launch, provider = installed_member_fixture(
            root, folder, language, fence=fence, ascii_only=ascii_only,
        )
        cases.update(profile)
        entry = server[language]
        methods = "textDocument/completion,textDocument/signatureHelp" if fence else "textDocument/completion"
        entry["command"] = traced_provider_command(folder, language, entry["command"], methods)
        servers[language] = entry
        providers[language] = {**provider, "launch": str(launch)}
    if "csharp" in languages:
        subprocess.run(["dotnet", "build", "--nologo", str(root / "Reader.csproj")],
                       check=True, cwd=root, timeout=90)
    (folder / "routes.json").write_text(json.dumps(cases))
    return cases, servers, providers


def check_installed_fence_signature(workspace, language, case, entered, active_index):
    trace = workspace.parent / f'{language}-provider.jsonl'
    position = {
        'line': case['projectedLine'],
        'character': case['projectedCharacter'] + len(entered),
    }
    matching = set()
    for line in trace.read_text().splitlines():
        row = json.loads(line)
        message = row['message']
        if row['event'] == 'request' and message['method'] == 'textDocument/signatureHelp':
            params = message['params']
            child = provider_uri_path(params['textDocument']['uri'])
            if params['position'] == position and child.parent.parent.name.startswith("hick-inspection-"):
                matching.add(message['id'])
        elif row['event'] == 'response' and message['id'] in matching:
            result = message.get('result') or {}
            signatures = result.get('signatures') or []
            if signatures:
                signature = signatures[result.get('activeSignature', 0)]
                if signature.get('activeParameter', result.get('activeParameter')) == active_index:
                    return True
    return False


def android_routed_acceptance(root, cases, events, engine_origin, *, rust, installed_provider=None,
                              occurrence_only=False, organize_case=None):
    serial = os.environ["HICKORY_ANDROID_TEST_SERIAL"]
    assert re.fullmatch(r"emulator-[0-9]+", serial), "Use an owned Android emulator."
    adb = os.environ.get("HICKORY_ANDROID_TEST_ADB", "adb")
    app = "com.hickorydocs.simple"
    dump = f"/sdcard/hickory-completion-{os.getpid()}.xml"

    def device(*args):
        return subprocess.check_output([adb, "-s", serial, *args], timeout=25)

    def shell(*args):
        return device("shell", shlex.join(args))

    def tree():
        last_failure = None
        for _ in range(3):
            try:
                if b"dumped to" in shell("uiautomator", "dump", dump):
                    return list(ET.fromstring(device("exec-out", "cat", dump)).iter("node"))
            except subprocess.TimeoutExpired as error:
                last_failure = error
            except subprocess.CalledProcessError as error:
                # A killed accessibility dump has no tree to read. Run
                # the dump again before inspecting its output file.
                if error.returncode != 137:
                    raise
                last_failure = error
            time.sleep(.2)
        raise AssertionError("Could not read the mounted Android editor") from last_failure

    def editor(nodes):
        return next((node for node in nodes if node.get("class") == "android.widget.EditText"
                     and (node.get("content-desc") == "Source editor" if rust else node.get("text"))), None)

    def bounds(node):
        return tuple(map(int, re.findall(r"[0-9]+", node.attrib["bounds"])))

    def tap(node):
        left, top, right, bottom = bounds(node)
        shell("input", "tap", str((left + right) // 2), str((top + bottom) // 2))

    def command(label):
        edit = next((node for node in tree() if node.get("text") == "Edit"), None)
        assert edit is not None, "The source workspace did not expose its Edit menu"
        tap(edit)
        for _ in range(12):
            nodes = tree()
            item = next((node for node in nodes if node.get("text") == label), None)
            if item is not None:
                tap(item)
                return
            menus = [node for node in nodes if node.get("scrollable") == "true"]
            if menus:
                left, top, right, bottom = max(map(bounds, menus), key=lambda b: (b[2] - b[0]) * (b[3] - b[1]))
                x = str((left + right) // 2)
                shell("input", "swipe", x, str((top + 3 * bottom) // 4), x, str((3 * top + bottom) // 4), "240")
        raise AssertionError(f"Edit did not expose {label}")

    def visible(source, row, column=None):
        expected = (source,) if isinstance(source, str) else source
        for _ in range(8):
            nodes = tree()
            mounted = editor(nodes)
            caret = f"Ln {row + 1}, Col {column + 1}" if column is not None else None
            if mounted is not None and mounted.get("text") in expected and (
                caret is None or any(node.get("text") == caret for node in nodes)
            ):
                return mounted
        raise AssertionError({"expected": source, "caret": caret,
                              "editor": mounted.attrib if mounted is not None else None,
                              "visible_labels": [n.get("text") or n.get("content-desc") for n in nodes
                                                 if n.get("text") or n.get("content-desc")][:24]})

    def keys(key, count=1):
        for begin in range(0, count, 16):
            shell("input", "keyevent", *([key] * min(16, count - begin)))

    def chord(key):
        shell("input", "keycombination", "KEYCODE_CTRL_LEFT", key)

    def focus_at(mounted, source, target):
        def position_in(nodes):
            return next((match for node in nodes
                         if (match := re.fullmatch(r"Ln ([0-9]+), Col ([0-9]+)", node.get("text", "")))), None)

        left, top, right, bottom = bounds(mounted)
        for y in ((top + bottom) // 2, min(top + 42, bottom - 1), min(top + 84, bottom - 1)):
            shell("input", "tap", str((left + right) // 2), str(y))
            nodes = tree()
            field = editor(nodes)
            if field is not None and field.get("focused") == "true":
                position = position_in(nodes)
                # Physical keys can use the focused editor after dismissing an
                # onscreen keyboard that covers the caret status.
                if position is None and b"mInputShown=true" in shell("dumpsys", "input_method"):
                    keys("KEYCODE_BACK")
                    nodes = tree()
                    field = editor(nodes)
                    if field is None or field.get("focused") != "true":
                        continue
                    position = position_in(nodes)
                if position is None:
                    continue
                row, column = int(position[1]) - 1, int(position[2]) - 1
                offset = sum(len(line) for line in source.splitlines(keepends=True)[:row]) + column
                delta = target - offset
                keys("KEYCODE_DPAD_LEFT" if delta < 0 else "KEYCODE_DPAD_RIGHT", abs(delta))
                return
        raise AssertionError("The source field did not report a focused caret")

    def observed():
        return [json.loads(line) for line in events.read_text().splitlines()] if events.exists() else []

    def popup_frame(expected=True, *, timeout=12, taller_than=0):
        deadline = time.monotonic() + timeout
        while time.monotonic() < deadline:
            windows = shell("dumpsys", "window", "windows").decode()
            for window in re.split(r"^  Window #", windows, flags=re.M)[1:]:
                if ("Pop-Up Window" not in window.splitlines()[0] or "package=" + app not in window
                        or not all(state in window for state in ("NOT_FOCUSABLE", "HAS_DRAWN", "isVisible=true"))):
                    continue
                frame = re.search(r" frame=\[(\d+),(\d+)\]\[(\d+),(\d+)\]", window)
                if frame:
                    bounds = tuple(map(int, frame.groups()))
                    if expected and bounds[3] - bounds[1] > taller_than:
                        return bounds
                    break
            else:
                if not expected:
                    return None
            time.sleep(.15)
        raise AssertionError("The completion popup did not " + ("open" if expected else "dismiss"))

    gate = root.parent / "routed-release"

    def await_gate(stage):
        marker = gate.with_suffix("." + stage)
        deadline = time.monotonic() + 7
        while not marker.exists() and time.monotonic() < deadline:
            time.sleep(.05)
        assert marker.exists(), (stage, observed())

    def pixels(frame):
        # API 36 screencap returns an RGBA8888 display buffer with a 16-byte header.
        from struct import unpack_from

        raw = device("exec-out", "screencap")
        width, height, format, _ = unpack_from("<4I", raw)
        left, top, right, bottom = frame
        assert format == 1 and len(raw) == 16 + 4 * width * height
        assert 0 <= left < right <= width and 0 <= top < bottom <= height
        return b"".join(raw[16 + 4 * (y * width + left):16 + 4 * (y * width + right)]
                        for y in range(top, bottom))

    def replay_selected_documentation(initial_popup):
        def save(stage):
            if folder := os.environ.get("HICKORY_ANDROID_TEST_ARTIFACTS"):
                destination = Path(folder)
                destination.mkdir(parents=True, exist_ok=True)
                variant = "rust" if rust else "compose"
                (destination / f"{variant}-completion-{stage}.png").write_bytes(device("exec-out", "screencap", "-p"))

        keys("KEYCODE_DPAD_DOWN")
        await_gate("held")
        height = initial_popup[3] - initial_popup[1]
        deadline = time.monotonic() + 3
        held = popup_frame()
        while held[3] - held[1] >= height and time.monotonic() < deadline:
            time.sleep(.05)
            held = popup_frame()
        held_height = held[3] - held[1]
        assert held_height < height, (initial_popup, held)
        keys("KEYCODE_DPAD_UP", 2)  # Wrap past the first offer to priceCents.
        await_gate("selected")
        selected = popup_frame(taller_than=held_height)
        time.sleep(.2)
        selected_pixels = pixels(selected)
        gate.touch()
        await_gate("finished")
        time.sleep(.4)
        assert popup_frame() == selected
        assert pixels(selected) == selected_pixels, "The late reply changed the selected popup."
        save("after-late-reply")
        return {"documentation_reply_order": verify_documentation_reply_order(observed()),
                "held_popup": held, "selected_popup": selected, "late_reply_left_popup_intact": True}

    def await_editor_window_focus():
        deadline = time.monotonic() + 10
        marker = app + "/" + app + ".MainActivity"
        while time.monotonic() < deadline:
            displays = shell("dumpsys", "window", "displays").decode()
            if any(marker in line for line in displays.splitlines() if "mCurrentFocus=" in line):
                return
            time.sleep(.15)
        raise AssertionError("The editor window did not regain keyboard focus")

    def await_offer(language, prefix, trigger=None, since=0):
        if installed_provider is not None:
            return  # The exact accepted text and the mounted popup prove the offer below.
        deadline = time.monotonic() + 15
        while time.monotonic() < deadline:
            if any(row.get("route_completion") == language and row["prefix"] == prefix and
                   (trigger is None or (row.get("context") or {}).get("triggerCharacter") == trigger)
                   for row in observed()[since:]):
                return
            time.sleep(.1)
        raise AssertionError({"language": language, "prefix": prefix, "trigger": trigger, "wire": observed()})

    def replay_signature(language, case, source, after):
        # Continue from the accepted member in the mounted editor. Provider
        # receipts establish the active parameter and screen pixels establish
        # whether the late reply changes the visible choice.
        at, row, column = case["anchor"], case["line"], case["character"]
        end = at + len(case["label"])
        call = case["callParameters"]
        opening = "checkout("
        second = opening + call["typed"]
        closer = ""

        def enter(value):
            shell("input", "text", value.replace(" ", "%s"))

        def await_second_argument(entered, since):
            position = {"line": case["projectedLine"], "character": case["projectedCharacter"] + len(entered)}
            deadline = time.monotonic() + 6
            while time.monotonic() < deadline:
                if any(entry.get("route_signature") == language and entry["position"] == position and
                       entry["activeParameter"] == 1 for entry in observed()[since:]):
                    return
                time.sleep(.05)
            raise AssertionError({"signature_position": position, "wire": observed()[since:]})

        def read(entered, name, *, allow_pair=False):
            caret = at + len(entered)
            draft = source[:at] + entered + ")" + source[end:]
            if allow_pair:
                expected = (draft, source[:at] + entered + source[end:])
            else:
                expected = source[:at] + entered + closer + source[end:]
            field = visible(expected, row, column + len(entered))
            assert field.get("focused") == "true" and field.get("bounds") == after.get("bounds")
            return {"source": field.get("text"), "selection": [caret, caret], "active_parameter": name,
                    "popup_bounds": popup_frame()}

        keys("KEYCODE_DEL", len(case["label"]))
        enter("checkout")
        keys("KEYCODE_ESCAPE")
        popup_frame(expected=False)
        enter("(")
        first = read(opening, call["first"], allow_pair=True)
        closer = ")" if first["source"][at + len(opening)] == ")" else ""
        enter(call["typed"])
        current = read(second, call["second"])
        offset = len(observed())
        command("Show Parameter Hints")
        await_editor_window_focus()
        await_second_argument(second, offset)
        assert read(second, call["second"]) == current

        gate.with_suffix(".signature-armed").touch()
        keys("KEYCODE_DPAD_LEFT", len(call["typed"]))
        await_gate("signature-held")
        keys("KEYCODE_DPAD_RIGHT", len(call["typed"]))
        offset = len(observed())
        enter("2")
        changed = second + "2"
        await_second_argument(changed, offset)
        frame = popup_frame()
        before_release = pixels(frame)
        gate.with_suffix(".signature").touch()
        await_gate("signature-returned")
        latest = read(changed, call["second"])
        assert latest["popup_bounds"] == frame
        assert pixels(frame) == before_release, "The obsolete argument changed the current popup."
        return {"signatures": [first, current, latest], "late_signature_left_popup_intact": True}

    def open_android_source(origin, path):
        guest_origin = origin.replace("http://127.0.0.1:", "http://10.0.2.2:", 1)
        shell("am", "force-stop", app)
        shell("am", "start", "-W", "-n", app + "/.MainActivity",
              "--es", "hickory_api_origin", guest_origin, "--es", "hickory_open_file", path)

    def replay_imports(case, origin):
        path, source = case["path"], case["source"]
        open_android_source(origin, path)
        mounted = visible(source, 0)
        hierarchy = shell("dumpsys", "activity", "top")
        assert (b"org.hickorydocs.editor.RustEditorView" in hierarchy) == rust
        tap(mounted)
        chord("KEYCODE_MOVE_END")
        suffix = "// retained dirty"
        shell("input", "text", suffix.replace(" ", "%s"))
        keys("KEYCODE_ENTER")
        draft = source + suffix + "\n"
        organized = draft.replace("import { zebra, unused, useful }", case["expected"])
        row = draft.count("\n")
        visible(draft, row, 0)
        if b"mInputShown=true" in shell("dumpsys", "input_method"):
            keys("KEYCODE_BACK")
        frame = bounds(visible(draft, row, 0))

        def control(label, *, contains=False, scroll=False):
            for _ in range(12):
                nodes = tree()
                for node in nodes:
                    text = node.get("text", "")
                    if (label in text if contains else label == text):
                        return node
                if scroll:
                    scrollable = next((item for item in nodes if item.get("scrollable") == "true"), None)
                    if scrollable is not None:
                        left, top, right, bottom = bounds(scrollable)
                        x = str((left + right) // 2)
                        shell("input", "swipe", x, str((top + 3 * bottom) // 4), x, str((3 * top + bottom) // 4), "240")
            raise AssertionError(f"The import review did not show {label!r}")

        def retained(text):
            field = visible(text, row, 0)
            assert bounds(field) == frame, (bounds(field), frame)
            assert (root / path).read_bytes() == source.encode()
            return field.get("text")

        def history(direction, expected):
            command(f"{direction} workspace change")
            control(f"Workspace {direction.lower()} applied", contains=True)
            tap(control("Close"))
            retained(expected)

        command(case["menu"])
        for attempt in range(4):
            tap(control(case["prepare"]))
            try:
                tap(control(case["title"]))
                break
            except AssertionError:
                if attempt == 3:
                    raise
        control("import { zebra, unused, useful }", contains=True)
        control(case["expected"], contains=True, scroll=True)
        if folder := os.environ.get("HICKORY_ANDROID_TEST_ARTIFACTS"):
            destination = Path(folder)
            destination.mkdir(parents=True, exist_ok=True)
            (destination / "organize-imports-preview.png").write_bytes(device("exec-out", "screencap", "-p"))
        tap(control("Apply to source drafts", scroll=True))
        control("Applied 1 source drafts", contains=True)
        tap(control("Close"))
        applied = retained(organized)
        history("Undo", draft)
        history("Redo", organized)
        print(json.dumps({"provider": "typescript-language-server 6.1.0 / typescript 6.0.3",
                          "rust": rust, "source": source, "draft": draft, "organized": organized,
                          "editor_bounds": frame, "caret_line": row + 1, "caret_column": 1,
                          "saved_bytes_preserved": True}), flush=True)
        return applied

    def replay_occurrences(case, origin):
        path, source = case["path"], case["source"]
        open_android_source(origin, path)
        mounted = visible(source, 0)
        hierarchy = shell("dumpsys", "activity", "top")
        assert (b"org.hickorydocs.editor.RustEditorView" in hierarchy) == rust
        captures = []

        def observe(offset, screenshot=None):
            leading = source[:offset]
            row, column = leading.count("\n"), len(leading.rsplit("\n", 1)[-1])
            previous = None
            # The keyboard flag and accessibility bounds come from separate
            # reads. Wait for two matching samples after the menu closes so
            # an IME transition cannot pair old bounds with new visibility.
            for _ in range(5):
                field = visible(source, row, column)
                keyboard = b"mInputShown=true" in shell("dumpsys", "input_method")
                reading = (bounds(field), keyboard)
                if field.get("focused") != "true":
                    previous = None
                elif reading == previous:
                    break
                else:
                    previous = reading
            else:
                raise AssertionError(f"The Android viewport did not settle at offset {offset}.")
            capture = {"caret": offset, "bounds": reading[0], "keyboard_open": reading[1]}
            if screenshot and (artifacts := os.environ.get("HICKORY_ANDROID_TEST_ARTIFACTS")):
                folder = Path(artifacts)
                folder.mkdir(parents=True, exist_ok=True)
                variant = "rust" if rust else "compose"
                image_path = folder / f"{variant}-occurrences-{screenshot}.png"
                image_path.write_bytes(device("exec-out", "screencap", "-p"))
                capture["screenshot"] = str(image_path)
            captures.append(capture)

        focus_at(mounted, source, 17)
        observe(17, "outer")
        command("Next Occurrence")
        observe(31)
        command("Previous Occurrence")
        observe(17)
        keys("KEYCODE_DPAD_RIGHT", 95 - 17)
        observe(95, "inner")
        command("Next Occurrence")
        observe(120)
        assert (root / path).read_bytes() == source.encode()
        for keyboard in (False, True):
            viewports = {row["bounds"] for row in captures if row["keyboard_open"] == keyboard}
            assert len(viewports) <= 1, captures
        print(json.dumps({"provider": "basedpyright", "rust": rust, "source": source, "touch_occurrences": captures}), flush=True)

    def replay_case(language, case, origin):
        source, label, trigger, prefix = (case[key] for key in ("source", "label", "trigger", "prefix"))
        at, row, column = case["anchor"], case["line"], case["character"]
        assert source.isascii()  # One native Right Arrow per fixture offset.
        start, end = at - len(trigger), at + len(label)

        open_android_source(origin, case.get("projectPath", case["path"]))
        if case.get("projectPath"):
            visible(case["projectSource"], 0)
            contributor = next((node for node in tree() if node.get("text") == case["path"]), None)
            assert contributor is not None, "The file tree did not show the separate contributor"
            tap(contributor)
        mounted = visible(source, row)
        hierarchy = shell("dumpsys", "activity", "top")
        assert (b"org.hickorydocs.editor.RustEditorView" in hierarchy) == rust
        focus_at(mounted, source, start)
        visible(source, row, column - len(trigger))
        keys("KEYCODE_FORWARD_DEL", end - start)
        visible(source[:start] + source[end:], row, column - len(trigger))
        if trigger:
            shell("input", "text", trigger)
            visible(source[:at] + source[end:], row, column)
            await_offer(language, "", trigger[-1])
            popup_frame(timeout=35 if installed_provider is not None and language == "swift" else 12)
        shell("input", "text", prefix)
        typed = source[:at] + prefix + source[end:]
        before = visible(typed, row, column + len(prefix))
        await_offer(language, prefix)
        popup = popup_frame()
        if not trigger:
            keys("KEYCODE_ESCAPE")
            popup_frame(expected=False)
            offset = len(observed())
            command("Show Completions")
            await_offer(language, prefix, since=offset)
            await_editor_window_focus()
            popup = popup_frame()
        documentation = replay_selected_documentation(popup) if "heldDocumentation" in case else {}
        key = "KEYCODE_TAB" if trigger else "KEYCODE_ENTER"
        keys(key)
        after = visible(source, row, column + len(label))
        chord("KEYCODE_Z")
        visible(typed, row, column + len(prefix))
        chord("KEYCODE_Y")
        visible(source, row, column + len(label))
        assert before.get("bounds") == after.get("bounds") and after.get("focused") == "true"
        signature = replay_signature(language, case, source, after) if "callParameters" in case else {}
        if installed_provider is None:
            provider = {"opened": verify_routed_receipt(root, language, case, observed())}
        elif case.get("fence"):
            provider = {"provider": check_installed_completion(root, language, case, installed_provider)}
        else:
            assert events.read_text() == installed_provider["server"]
            assert (root / case["path"]).read_bytes() == source.encode()
            provider = {"provider": installed_provider}
        print(json.dumps({"language": language, "rust": rust, "key": key,
                          "layout": case.get("fence") or case.get("layout", "plain"), **provider, **documentation, **signature,
                          "typed": typed, "accepted": source, "selection": [end, end],
                          "bounds": after.get("bounds"), "popup_bounds": popup}), flush=True)
        if installed_provider is not None and language == "python" and not case.get("fence"):
            call = "book.checkout(1, "
            keys("KEYCODE_DPAD_RIGHT", len(source) - end)
            shell("input", "text", call.replace(" ", "%s"))
            draft = source + call + ")"
            field = visible(draft, source.count("\n"), len(call))
            assert field.get("focused") == "true" and field.get("bounds") == after.get("bounds")
            caret = len(source) + len(call)
            frame = popup_frame()
            assert (root / case["path"]).read_bytes() == source.encode()
            receipt = {"call": call, "source": draft, "selection": [caret, caret], "signature_frame": frame}
            artifacts = os.environ.get("HICKORY_ANDROID_TEST_ARTIFACTS")
            if artifacts:
                folder = Path(artifacts)
                folder.mkdir(parents=True, exist_ok=True)
                variant = "rust" if rust else "compose"
                screenshot = folder / f"issue137-{variant}-python-signature.png"
                screenshot.write_bytes(device("exec-out", "screencap", "-p"))
                receipt["screenshot"] = str(screenshot)
            print(json.dumps(receipt), flush=True)
        if installed_provider is not None and (language in {"swift", "cpp"} or case.get("fence")):
            keys("KEYCODE_DEL", len(label))
            shell("input", "text", "checkout")
            keys("KEYCODE_ESCAPE")
            popup_frame(expected=False)
            shell("input", "text", "(")
            first_argument = "amount: 1, " if language == "swift" else "1, "
            artifacts = os.environ.get("HICKORY_ANDROID_TEST_ARTIFACTS")
            signatures = []
            for active_index, (position, arguments) in enumerate((("first", ""), ("second", first_argument))):
                if arguments:
                    shell("input", "text", arguments.replace(" ", "%s"))
                entered = "checkout(" + arguments
                draft = source[:at] + entered + ")" + source[end:]
                field = visible(draft, row, column + len(entered))
                assert field.get("focused") == "true" and field.get("bounds") == after.get("bounds")
                caret = at + len(entered)
                signature = {"source": draft, "selection": [caret, caret], "popup_bounds": popup_frame()}
                if case.get("fence"):
                    deadline = time.monotonic() + 6
                    while not check_installed_fence_signature(root, language, case, entered, active_index):
                        assert time.monotonic() < deadline, f"No provider signature at {entered!r} for {case['path']}"
                        time.sleep(.05)
                    signature["active_parameter_index"] = active_index
                if artifacts:
                    folder = Path(artifacts)
                    folder.mkdir(parents=True, exist_ok=True)
                    variant = "rust" if rust else "compose"
                    screenshot = folder / f"{variant}-{language}-signature-{position}.png"
                    screenshot.write_bytes(device("exec-out", "screencap", "-p"))
                    signature["screenshot"] = str(screenshot)
                signatures.append(signature)
            assert (root / case["path"]).read_bytes() == source.encode()
            print(json.dumps({"language": language, "rust": rust, "signatures": signatures}), flush=True)

    fixture_ime = "org.hickorydocs.editor/.fixture.FixtureKeyboard"
    previous_ime = None
    previous_soft_keyboard = None
    disable_fixture = False
    try:
        if os.environ.get("HICKORY_ANDROID_TEST_KEYBOARD_FIXTURE") == "1":
            selected = shell("settings", "get", "secure", "default_input_method").decode().strip()
            if selected != fixture_ime:
                assert "/" in selected, "The emulator needs an input method to restore after the replay"
                previous_ime = selected
                enabled = shell("ime", "list", "-s").decode().splitlines()
                disable_fixture = fixture_ime not in enabled
                shell("ime", "enable", fixture_ime)
                shell("ime", "set", fixture_ime)
                assert shell("settings", "get", "secure", "default_input_method").decode().strip() == fixture_ime
        if organize_case is not None:
            # This replay sends hardware keys. Keep the software keyboard
            # from reopening between injected keys on the owned emulator.
            previous_soft_keyboard = shell("settings", "get", "secure", "show_ime_with_hard_keyboard").decode().strip()
            shell("settings", "put", "secure", "show_ime_with_hard_keyboard", "0")
            with engine_origin() as origin:
                return replay_imports(organize_case, origin)
        failed = []
        for language, case in cases.items():
            try:
                with engine_origin() as origin:
                    if occurrence_only:
                        replay_occurrences(case, origin)
                    else:
                        replay_case(language, case, origin)
            except (AssertionError, ET.ParseError, subprocess.TimeoutExpired) as error:
                failed.append(language)
                print(json.dumps({"language": language, "rust": rust, "error": str(error)}), flush=True)
        behavior = "occurrences" if occurrence_only else "completions"
        assert not failed, f"Unverified Android {behavior}: " + ", ".join(failed)
    finally:
        try:
            shell("am", "force-stop", app)
            shell("rm", "-f", dump)
        finally:
            if previous_soft_keyboard == "null":
                shell("settings", "delete", "secure", "show_ime_with_hard_keyboard")
            elif previous_soft_keyboard is not None:
                shell("settings", "put", "secure", "show_ime_with_hard_keyboard", previous_soft_keyboard)
            if previous_ime is not None:
                shell("ime", "set", previous_ime)
                if disable_fixture:
                    shell("ime", "disable", fixture_ime)


def main():
    spec=importlib.util.spec_from_file_location("simple_fixture",ROOT/"scripts/test-simple-browser.py")
    fixture=importlib.util.module_from_spec(spec);spec.loader.exec_module(fixture)
    with tempfile.TemporaryDirectory(prefix="hickory-source-completion-") as temporary:
        folder = Path(temporary)
        root = folder / "workspace"
        root.mkdir()
        grouped = "--typescript-group" in sys.argv
        snippet_group = "--snippet-group" in sys.argv
        rust_snippet = "--rust-snippet" in sys.argv
        rust_python = "--rust-python" in sys.argv
        draft_python = "--agent-draft-python" in sys.argv
        mac_draft_snippet = "--mac-agent-draft-snippet" in sys.argv
        android_draft_snippet = "--android-agent-draft-snippet" in sys.argv
        draft_snippet = "--agent-draft-snippet" in sys.argv or mac_draft_snippet or android_draft_snippet
        fence_python = "ordinary" if draft_python else next((kind for kind, flag in (
            ("ordinary", "--fence-python"), ("runnable", "--runnable-fence-python")
        ) if flag in sys.argv), None)
        fence_rust = bool(fence_python) and "--rust-editor" in sys.argv
        root_entry = "--browser-root" in sys.argv
        contributor_call = "--contributor-signature" in sys.argv
        authored_layout = "contributor" if contributor_call else next(
            (layout for layout in ("nested", "assembled", "contributor")
             if f"--{layout}-completion" in sys.argv), None,
        )
        browser_selection = bool(authored_layout) or "--browser-completion-selection" in sys.argv
        rust_routed = "--rust-routed" in sys.argv or (browser_selection and "--rust-editor" in sys.argv)
        mac_fence = next((kind for kind, flag in (
            ("ordinary", "--mac-fence-python"), ("runnable", "--mac-runnable-fence-python")
        ) if flag in sys.argv), None)
        mac_installed = bool(mac_fence) or any(option in sys.argv for option in ("--mac-installed", "--mac-rust-installed"))
        mac_selection = any(option in sys.argv for option in ("--mac-completion-selection", "--mac-rust-completion-selection"))
        mac_rust_routed = (bool(mac_fence) and "--rust-editor" in sys.argv) or any(option in sys.argv for option in
                             ("--mac-rust-routed", "--mac-rust-installed", "--mac-rust-completion-selection"))
        mac_routed = mac_installed or mac_selection or mac_rust_routed or "--mac-routed" in sys.argv
        root_routed = "--root-routed" in sys.argv
        android_languages = {"python": "python", "tsx": "typescriptreact", "swift": "swift", "cpp": "cpp", "csharp": "csharp"}
        android_providers = {
            f"--android-{'rust-' if rust else ''}{option}": (language, rust)
            for option, language in android_languages.items() for rust in (False, True)
        }
        android_language, android_rust_provider = next(
            (provider for option, provider in android_providers.items() if option in sys.argv), (None, False)
        )
        android_fences = {
            f"--android-{'rust-' if rust else ''}{kind}-fence-python": (kind, rust)
            for kind in ("ordinary", "runnable") for rust in (False, True)
        }
        android_fence, android_rust_fence = next(
            (fixture for option, fixture in android_fences.items() if option in sys.argv), (None, False)
        )
        if android_fence:
            android_language, android_rust_provider = "python", android_rust_fence
        android_rust_selection = "--android-rust-completion-selection" in sys.argv
        android_selection = android_rust_selection or "--android-completion-selection" in sys.argv
        android_rust_occurrences = "--android-rust-occurrences" in sys.argv
        android_occurrences = android_rust_occurrences or "--android-occurrences" in sys.argv
        android_rust_routed = android_rust_provider or android_rust_selection or android_rust_occurrences or "--android-rust-routed" in sys.argv
        android_routed = bool(android_language) or android_selection or android_occurrences or android_rust_routed or "--android-routed" in sys.argv
        routed = android_routed or mac_routed or root_routed or rust_routed or browser_selection or "--routed" in sys.argv
        typescript = grouped or "--typescript" in sys.argv
        members = next((mode for mode in ("--swift-cpp", "--csharp", "--tsx", "--css") if mode in sys.argv), None)
        installed_provider = None
        mac_providers = None
        events = None
        if draft_snippet:
            source = "Example 🐝\n\n```python\ninv\n```\n\nAfter code"
            draft_file = root / "conversation/draft.md"
            draft_file.parent.mkdir()
            draft_file.write_bytes(b"Saved document stays separate.\r\n")
            routes = folder / "draft-snippet-routes.json"
            routes.write_text(json.dumps({"python": {
                "path": "0.py", "label": "invoke", "trigger": "", "line": 0, "character": 0,
                "snippet": "${1:${TM_FILENAME:message}} = print($1)$0",
            }}))
            events = folder / "draft-snippet-provider.jsonl"
            command = [sys.executable, str(ROOT / "scripts/controlled-action-provider.py"),
                       "python", str(events), str(folder / "unused-gate"), str(routes)]
            servers = {"python": {"command": command}}
        elif android_occurrences:
            path = "shadowed.py"
            source = '''def outer():
    total = 0
    total += 1
    note = "total"  # total
    def inner():
        total = 2
        return total
    return total
'''
            (root / path).write_bytes(source.encode())
            provider = Path(os.environ["HICKORY_SIMPLE_TEST_PYTHON_PROVIDER"]).resolve(strict=True)
            cases = {"python": {"source": source, "path": path}}
            servers = {"python": {"command": ["node", str(provider), "--stdio"]}}
        elif authored_layout:
            cases, servers, events = authored_completion_fixtures(root, folder, authored_layout,
                                                               ascii_only=android_routed, call=contributor_call)
        elif mac_selection or android_selection or browser_selection:
            cases, servers, events = completion_selection_fixtures(root, folder)
        elif mac_installed:
            cases, servers, mac_providers = installed_completion_fixtures(
                root, folder, ("python",) if mac_fence else INSTALLED_COMPLETION_LANGUAGES, fence=mac_fence,
            )
        elif android_fence:
            cases, servers, providers = installed_completion_fixtures(
                root, folder, ("python",), fence=android_fence, ascii_only=True,
            )
            installed_provider = providers["python"]
            events = Path(installed_provider["launch"])
        elif android_language:
            cases, servers, events, installed_provider = installed_member_fixture(root, folder, android_language)
        elif routed:
            cases, servers, events = routed_fixtures(root, folder)
        elif members:
            saved, servers = member_fixtures(root, members)
        elif typescript:
            path = TYPESCRIPT_PATH
            saved, servers = typescript_fixture(root, grouped)
        elif rust_python or fence_python:
            path = "book.md" if fence_python else "book.py"
            source = '''class Book:
    priceCents: int = 799

    def checkout(self, amount: int, currency: str) -> str:
        return currency

book = Book()
book
'''
            if fence_python:
                body = source.removesuffix("book\n") + "book.priceCents\n"
                source = fenced_python_source(body, fence_python)
            (root / path).write_bytes(source.encode())
            provider = Path(os.environ["HICKORY_SIMPLE_TEST_PYTHON_PROVIDER"]).resolve(strict=True)
            command = ["node", str(provider), "--stdio"]
            if draft_python:
                command = traced_provider_command(folder, "draft", command, "initialize,textDocument/didOpen")
            servers = {"python": {"command": command}}
        else:
            nested = "--nested" in sys.argv
            snippet = "--snippet" in sys.argv or nested or rust_snippet
            path = "grouped_snippet.py" if snippet_group else "nested.py" if nested else "snippet.py" if snippet else "a.py"
            source = "value = 1\nvalue = 2\n" if snippet_group else "value = 1\n"
            (root / path).write_text(source)
            events = folder / "events.jsonl"
            gate = folder / "release"
            command = [sys.executable, str(ROOT / "scripts/controlled-action-provider.py"), "python", str(events), str(gate)]
            servers = {"python": {"command": command}}
        (root / ".hick-lsp.json").write_text(json.dumps({"servers": servers}))
        environment={**os.environ,"HICKORY_STATE_DIR":str(folder/"state")};processes=[];driver=None

        def start_engine(*ui):
            engine_path = os.environ.get("HICKORY_SIMPLE_TEST_ENGINE", str(ROOT / "target/debug/examples/engine_client"))
            return fixture.start([engine_path, str(root), "window", *ui], env=environment)

        @contextmanager
        def android_engine_origin():
            engine = start_engine()
            try:
                yield fixture.origin(engine)
            finally:
                fixture.stop(engine)

        try:
            if android_routed:
                android_routed_acceptance(root, cases, events, android_engine_origin, rust=android_rust_routed,
                                          installed_provider=installed_provider, occurrence_only=android_occurrences)
                return
            with socket.socket() as reservation:reservation.bind(("127.0.0.1",0));port=reservation.getsockname()[1]
            ui=f"http://127.0.0.1:{port}"
            engine = start_engine(ui)
            processes.append(engine)
            backend = fixture.origin(engine)
            if android_draft_snippet:
                launcher = ROOT / "target/simple-android-gradle"
                launcher.parent.mkdir(exist_ok=True)
                if not launcher.is_file():
                    subprocess.run(["rustc", "--edition=2021", "scripts/simple-android-gradle.rs",
                                    "-o", str(launcher)], cwd=ROOT, check=True)
                env = {**os.environ, "HICKORY_ANDROID_DRAFT_ORIGIN": backend,
                       "HICKORY_ANDROID_DRAFT_SOURCE": source}
                args = [str(launcher), ":app:testDebugUnitTest", "--tests",
                        "com.hickorydocs.simple.CompletionAcceptanceTest.privateAgentDraftUsesProviderAndNativeHistory"]
                if build_dir := env.get("HICKORY_ANDROID_DRAFT_BUILD_DIR"):
                    args.append("-PeditorBuildDir=" + build_dir)
                if jni_dir := env.get("HICKORY_ANDROID_DRAFT_JNI_DIR"):
                    args.append("-PeditorJniDir=" + jni_dir)
                if "--offline" in sys.argv:
                    args.append("--offline")
                subprocess.run(args, cwd=ROOT, env=env, check=True, timeout=420)
                verify_agent_draft_snippet(root, draft_file, events)
                return
            if mac_draft_snippet:
                env = {**os.environ, "HICKORY_MAC_DRAFT_ENGINE": backend,
                       "HICKORY_MAC_DRAFT_SOURCE": source, "HICKORY_RUST_EDITOR": "0"}
                test = "MacCaretCompletionTests/testMountedAgentDraftCompletion"
                if bundle := env.get("HICKORY_MAC_DRAFT_TEST_BUNDLE"):
                    args = ["xcrun", "xctest", "-XCTest", "HickorySimpleTests." + test, bundle]
                else:
                    args = ["swift", "test", "--package-path", "apps/apple-simple",
                            "--scratch-path", "target/apple-simple-appkit-spm", "--filter", test]
                subprocess.run(args, cwd=ROOT, env=env, check=True, timeout=420)
                verify_agent_draft_snippet(root, draft_file, events)
                return
            if mac_routed:
                mac_routed_acceptance(root, folder, cases, events, backend, rust=mac_rust_routed, installed=mac_providers)
                return
            main_vite = (root_routed and not rust_routed) or (root_entry and not fence_rust)
            config = "vite.config.ts" if main_vite else "vite.simple.config.ts"
            mode = ["--mode", "test"] if main_vite else []
            vite = fixture.start(
                ["node", "node_modules/vite/bin/vite.js", "--config", config,
                 "--host", "127.0.0.1", "--port", str(port), "--strictPort", *mode],
                cwd=ROOT / "apps/web", env={**environment, "HICKORY_API_ORIGIN": backend},
            )
            processes.append(vite)
            page = "/" if root_routed or root_entry else "/simple.html"
            driver=fixture.BrowserDriver(fixture.origin(vite)+page, navigate=not (members or rust_snippet or rust_python or fence_python or routed))
            if draft_snippet:
                receipt = driver.act("agent-draft-snippet", source=source)
                verify_agent_draft_snippet(root, draft_file, events)
                print(json.dumps({"entry": driver.url, **receipt}, ensure_ascii=False))
                return
            if routed:
                routed_acceptance(driver, root, cases, events, rust=rust_routed)
                return
            if members:
                member_acceptance(driver, root, saved, rust="--rust-editor" in sys.argv)
                return
            if fence_python:
                draft_path = root / "conversation/draft.md"
                if draft_python:
                    draft_path.parent.mkdir()
                    draft_path.write_bytes(b"Saved document stays separate.\r\n")
                receipt = driver.act("member-and-call-completion", url=driver.url,
                                     path="conversation/draft.md" if draft_python else path,
                                     draftSource=source if draft_python else None,
                                     label="priceCents", trigger=".", prefix="pC", rust=fence_rust,
                                     revealSource=fence_python == "runnable" and not fence_rust,
                                     callParameters={"typed": "1, ", "first": "amount: int", "second": "currency: str"})
                assert (root / path).read_bytes() == source.encode()
                assert not list(root.glob("*.py"))
                if draft_python:
                    assert draft_path.read_bytes() == b"Saved document stays separate.\r\n"
                    trace = [json.loads(line)["message"] for line in (folder / "draft-provider.jsonl").read_text().splitlines()]
                    opened = [frame["params"]["textDocument"] for frame in trace if frame.get("method") == "textDocument/didOpen"]
                    assert any("class Book:" in item["text"] for item in opened), opened
                    assert all("Notebook" not in item["text"] for item in opened), opened
                    assert all(not provider_uri_path(item["uri"]).is_relative_to(root) for item in opened), opened
                print(json.dumps({"entry": driver.url, "kind": "composer" if draft_python else fence_python, "provider": "basedpyright", **receipt}))
                return
            if rust_snippet or rust_python:
                reading = driver.act("rust-provider-completion", url=driver.url, path=path, source=source, snippet=rust_snippet)
                assert (root / path).read_bytes() == source.encode()
                print(json.dumps(reading, ensure_ascii=False))
                return
            driver.act("open",path=path);driver.act("remember-editor",path=path);size=driver.act("editor-size",path=path);deadline=time.monotonic()+20
            if typescript:
                typescript_acceptance(driver, root, saved, size, grouped)
                return
            if snippet_group:
                grouped_snippet_acceptance(driver, root, path, source, size, events)
                return
            while True:
                options=driver.act("completion-open",path=path,offset=3)
                if any("python completion" in value for value in options):break
                assert time.monotonic()<deadline,options;time.sleep(.1)
            assert driver.act("editor-size",path=path)==size;assert driver.act("search-source",path=path)==source
            notice=driver.act("completion-choose",title="python completion");assert "Completion applied" in notice,notice
            after=("value + value = 1\n# imported\n" if nested else "😀 value + 😀 value = 1\n# imported\n" if snippet else "python_completed = 1\n# imported\n");caret=0 if snippet else 16;assert driver.act("search-source",path=path)==after,{"expected":after,"actual":driver.act("search-source",path=path)};assert driver.act("caret-offset",path=path)==caret,{"caret":driver.act("caret-offset",path=path)}
            if snippet:assert driver.act("selected-source-text",path=path)==("value" if nested else "😀 value")
            assert driver.act("editor-is-retained",path=path);assert driver.act("editor-size",path=path)==size;assert (root/path).read_text()==source
            driver.act("undo",path=path);assert driver.act("search-source",path=path)==source
            driver.act("redo",path=path);assert driver.act("search-source",path=path)==after,{"redo_source":driver.act("search-source",path=path)};assert driver.act("caret-offset",path=path)==caret,{"redo_caret":driver.act("caret-offset",path=path),"selected":driver.act("selected-source-text",path=path)};assert (root/path).read_text()==source
            initial_after=after
            if nested:
                options=driver.act("completion-open",path=path,offset=3);assert any("python completion" in value for value in options),options
                notice=driver.act("completion-choose",title="python completion");assert "Completion applied" in notice,notice
                after="value + value + value + value = 1\n# imported\n# imported\n";assert driver.act("search-source",path=path)==after;assert driver.act("selected-source-text",path=path)=="value"
                driver.act("undo",path=path);assert driver.act("search-source",path=path)==initial_after
                driver.act("redo",path=path);assert driver.act("search-source",path=path)==after;assert driver.act("selected-source-text",path=path)=="value"
            if snippet:
                assert driver.act("selected-source-text",path=path)==("value" if nested else "😀 value")
                driver.act("type-source-selection",path=path,text="renamed")
                typed="renamed + renamed + renamed + renamed = 1\n# imported\n# imported\n" if nested else "renamed + renamed = 1\n# imported\n";assert driver.act("search-source",path=path)==typed;assert driver.act("caret-offset",path=path)==7
                driver.act("undo",path=path);assert driver.act("search-source",path=path)==after
                driver.act("redo",path=path);assert driver.act("search-source",path=path)==typed;assert driver.act("caret-offset",path=path)==7
                driver.act("template-next",path=path);assert driver.act("caret-offset",path=path)==17
                if nested:driver.act("template-next",path=path);assert driver.act("caret-offset",path=path)==37
                assert driver.act("editor-is-retained",path=path);assert driver.act("editor-size",path=path)==size;assert (root/path).read_text()==source
                driver.act("undo",path=path);assert driver.act("search-source",path=path)==after
            if nested:driver.act("undo",path=path);assert driver.act("search-source",path=path)==initial_after
            driver.act("undo",path=path);assert driver.act("search-source",path=path)==source
            options=driver.act("completion-open",path=path,offset=2);assert any("python completion" in value for value in options),options
            driver.act("completion-pick",title="python completion");deadline=time.monotonic()+3
            while True:
                observed=[json.loads(line) for line in events.read_text().splitlines()]
                if any(item.get("slow_completion") for item in observed):break
                assert time.monotonic()<deadline,observed;time.sleep(.01)
            driver.act("completion-cancel",path=path);gate.write_text("release");deadline=time.monotonic()+3
            while True:
                observed=[json.loads(line) for line in events.read_text().splitlines()]
                if any("completion_released" in item for item in observed):break
                assert time.monotonic()<deadline,observed;time.sleep(.01)
            driver.act("completion-drain");assert driver.act("search-source",path=path)==source;assert driver.act("editor-is-retained",path=path);assert driver.act("editor-size",path=path)==size;assert (root/path).read_text()==source
            observed=[json.loads(line) for line in events.read_text().splitlines()];assert [item["completion_resolved"] for item in observed if "completion_resolved" in item]==(["python"]*3 if nested else ["python","python"]),observed
            print("PASS: native completion popup, actual lazy resolution, primary and import edits, "+("nested snippet mirrors, outer-scope return, imports and retained field history, " if nested else "expanded snippet, linked typing, menu traversal and retained field history, " if snippet else "precise caret, ")+"one undo/redo, Escape refusal of a held late reply, retained editor geometry and unchanged disk")
        finally:
            if driver:driver.close()
            for process in reversed(processes):fixture.stop(process)
if __name__=="__main__":main()
</ui:copy>

<ui:file path="scripts/test-source-completion-browser.py"><ui:paste select="#source-completion-browser-engine-witness"/></ui:file>

## Replay a native source draft and its selection as one operation

Cocoa's default undo records each replacement's caret independently. An import applied after the primary completion therefore placed redo's caret at the import. This platform bridge derives forward/inverse edits from the shared change plan, suppresses nested native registrations and records one source-and-selection step. Consecutive explicit actions close the previous implicit event group and replace that event frame before registering the next step. Keeping the replacement frame open preserves Cocoa’s pending end-of-event grouping; nested caller groups and undo/redo replay retain their existing ownership. A typed context hook retains optional feature state with each direction; the history mechanism has no dependency on template rendering or field types. Sparse edit records use exact UTF-8 SHA-256 revision identities rather than retaining a complete file per keystroke. Optional context is held under bounded tokens, so an evicted field context cannot prevent source undo. The native editor still checks source and write permissions before application. Replay checks exact source and current editor permissions before applying; a mismatch retires incompatible native history while retaining the current draft. Marked input can also register a transition already reflected by the native editor. Observe its exact final bytes and independently reconstruct the forward patch from the original source before accepting its inverse. This preserves earlier native history while keeping provisional marked updates out of the source undo stack. Other editing paths keep their existing history behavior. Source snapshots are retained by native undo entries rather than discarded on parser or provider attachment.

<ui:copy id="native-source-draft-history">
import Foundation
import CryptoKit

func nativeEditorCommandDraft(_ edit: NativeSourceEdit, title: String, path: String, source: String) -> ChangePlan? {
    guard validSourceEdits([edit], length: source.utf16.count) else { return nil }
    let result = (source as NSString).replacingCharacters(in: edit.range, with: edit.text)
    let replacement = SourceReplacement(from: edit.range.location, to: NSMaxRange(edit.range), text: edit.text)
    return ChangePlan(title: title, patches: [
        SourcePatch(path: path, before: source, after: result, edits: [replacement]),
    ])
}

@MainActor final class SourceDraftHistory {
    private struct ContextEntry {var cost:Int;var restore:()->Void}
    private static var contexts:[UUID:ContextEntry]=[:]
    private static var contextOrder:[UUID]=[]
    private static var contextBytes=0
    private static func hold<Context>(_ value:Context,cost:Int,restore:@escaping (Context)->Void)->UUID {
        let id=UUID(),weight=max(0,cost)
        guard weight<=32*1024*1024 else{return id}
        contexts[id]=ContextEntry(cost:weight,restore:{restore(value)});contextOrder.append(id);contextBytes+=weight
        while contextBytes>32*1024*1024 || contextOrder.count>4096 {
            let old=contextOrder.removeFirst();if let value=contexts.removeValue(forKey:old){contextBytes-=value.cost}
        }
        return id
    }
    // UIKit's bounded editor owns its own undo stack. Give each native batch
    // the same bounded context storage used by Cocoa history.
    static func onReplay<Context>(
        before: Context, after: Context, cost: (Context) -> Int,
        restore: @escaping (Context) -> Void, discard: @escaping () -> Void
    ) -> (Bool) -> Void {
        let undo = hold(before, cost: cost(before), restore: restore)
        let redo = hold(after, cost: cost(after), restore: restore)
        return { forward in
            if let entry = contexts[forward ? redo : undo] { entry.restore() }
            else { discard() }
        }
    }

    private var retirementObservers:[ObjectIdentifier:NSObjectProtocol]=[:]
    private func retire(_ manager:UndoManager) {
        guard manager.isUndoing || manager.isRedoing else{manager.removeAllActions();return}
        let key=ObjectIdentifier(manager);guard retirementObservers[key]==nil else{return}
        let event=manager.isUndoing ? NSNotification.Name.NSUndoManagerDidUndoChange : NSNotification.Name.NSUndoManagerDidRedoChange
        retirementObservers[key]=NotificationCenter.default.addObserver(forName:event,object:manager,queue:nil){[weak self,weak manager] _ in
            MainActor.assumeIsolated {
                guard let self else{return}
                if let token=self.retirementObservers.removeValue(forKey:key){NotificationCenter.default.removeObserver(token)}
                manager?.removeAllActions()
            }
        }
    }
    private struct Step {
        var before:SHA256.Digest;var after:SHA256.Digest;var edits:[NativeSourceEdit];var inverse:[NativeSourceEdit]
        var selectionBefore:NSRange;var selectionAfter:NSRange;var title:String;var contextBefore:UUID;var contextAfter:UUID
        var reversed:Step {Step(before:after,after:before,edits:inverse,inverse:edits,selectionBefore:selectionAfter,selectionAfter:selectionBefore,title:title,contextBefore:contextAfter,contextAfter:contextBefore)}
    }
    typealias Apply=([NativeSourceEdit],String,NSRange)->Bool
    private func identity(_ source:String)->SHA256.Digest{SHA256.hash(data:Data(source.utf8))}
    func commit<Context>(_ plan:ChangePlan,path:String,before:String,selectionBefore:NSRange,selectionAfter:NSRange,contextBefore:Context,contextAfter:Context,manager:UndoManager?,read:@escaping ()->String,apply:@escaping Apply,notice:@escaping (String)->Void,restoreContext:@escaping (Context)->Void,contextCost:(Context)->Int,discardContext:@escaping ()->Void,alreadyObserved:Bool=false)->Bool {
        guard plan.patches.count<=1 else{return false}
        let patch=plan.patches.first
        if let patch{guard exactUTF8(patch.path,path),exactUTF8(patch.before,before) else{return false}}
        if alreadyObserved {
            guard exactUTF8(read(),patch?.after ?? before) else{return false}
            if let patch {
                guard patch.edits.allSatisfy({$0.from>=0 && $0.to>=$0.from && $0.to<=before.utf16.count}) else{return false}
                let edits=patch.edits.map{NativeSourceEdit(range:NSRange(location:$0.from,length:$0.to-$0.from),text:$0.text)}
                guard validSourceEdits(edits,length:before.utf16.count) else{return false}
                let observed=NSMutableString(string:before)
                for edit in edits.reversed(){observed.replaceCharacters(in:edit.range,with:edit.text)}
                guard exactUTF8(observed as String,patch.after) else{return false}
            }
        } else if !exactUTF8(read(),before) {return false}
        let first=Self.hold(contextBefore,cost:contextCost(contextBefore),restore:restoreContext),last=Self.hold(contextAfter,cost:contextCost(contextAfter),restore:restoreContext)
        let step=Step(before:identity(before),after:identity(patch?.after ?? before),edits:(patch?.edits ?? []).map{NativeSourceEdit(range:NSRange(location:$0.from,length:$0.to-$0.from),text:$0.text)},inverse:(invertChangePlan(plan).patches.first?.edits ?? []).map{NativeSourceEdit(range:NSRange(location:$0.from,length:$0.to-$0.from),text:$0.text)},selectionBefore:selectionBefore,selectionAfter:selectionAfter,title:plan.title,contextBefore:first,contextAfter:last)
        if alreadyObserved {
            restoreContext(contextAfter)
        } else {
            guard perform(step,manager:manager,read:read,apply:apply,discardContext:discardContext,forwardContext:{restoreContext(contextAfter)}) else{return false}
        }
        if step.before != step.after,let manager{register(step.reversed,manager:manager,read:read,apply:apply,notice:notice,discardContext:discardContext)}
        return true
    }
    // Cocoa can undo the bytes of a replacement while selecting its full
    // extent. Record the actual selection on both sides of an editor command.
    func commitEditorCommand(_ edit: NativeSourceEdit, title: String, source: String, before: NSRange, after: NSRange,
                           buffer: DocumentBuffer, manager: UndoManager?, apply: @escaping Apply) -> Bool {
        guard let plan = nativeEditorCommandDraft(edit, title: title, path: buffer.file.path, source: source) else { return false }
        return commit(plan, path: buffer.file.path, before: source, selectionBefore: before, selectionAfter: after,
                      contextBefore: buffer.snippets.historyContext, contextAfter: nil as SourceSnippetHistoryContext?,
                      manager: manager, read: { [weak buffer] in buffer?.text ?? "" }, apply: apply,
                      notice: { [weak buffer] in buffer?.snippets.reportFailure($0) },
                      restoreContext: { [weak buffer] in buffer?.snippets.restoreHistory($0) },
                      contextCost: snippetHistoryCost, discardContext: { [weak buffer] in _ = buffer?.snippets.finish() })
    }

    private func perform(_ step:Step,manager:UndoManager?,read:()->String,apply:Apply,discardContext:()->Void,forwardContext:(()->Void)?=nil)->Bool {
        let source=read();guard identity(source)==step.before else{return false}
        manager?.disableUndoRegistration();defer{manager?.enableUndoRegistration()}
        guard apply(step.edits,source,step.selectionAfter),identity(read())==step.after else{return false}
        if let forwardContext{forwardContext()}else if let context=Self.contexts[step.contextAfter]{context.restore()}else{discardContext()}
        return true
    }
    private func register(_ step:Step,manager:UndoManager,read:@escaping ()->String,apply:@escaping Apply,notice:@escaping (String)->Void,discardContext:@escaping ()->Void) {
        let group = !manager.isUndoing && !manager.isRedoing
        // Separate consecutive explicit source actions even in one host event.
        // Leave caller-owned nested groups and undo/redo replay intact.
        if group,manager.groupsByEvent,manager.groupingLevel==1{manager.endUndoGrouping();manager.beginUndoGrouping()}
        if group{manager.beginUndoGrouping()}
        manager.registerUndo(withTarget:self){[weak manager] history in
            guard let manager else{return}
            guard history.perform(step,manager:manager,read:read,apply:apply,discardContext:discardContext) else{
                history.retire(manager);notice("Undo history retired because source or permissions changed. Current draft is retained.");return
            }
            history.register(step.reversed,manager:manager,read:read,apply:apply,notice:notice,discardContext:discardContext)
        }
        manager.setActionName(step.title)
        if group{manager.endUndoGrouping()}
    }
}
</ui:copy>

<ui:file path="apps/apple-simple/Sources/SourceDraftHistory.swift"><ui:paste select="#native-source-draft-history"/></ui:file>

An oversized optional context is refused before its value enters the history pool. Its absent token still permits ordinary source undo and discards only unavailable feature state; it must not evict valid contexts belonging to earlier edits. The focused witness supplies an over-budget cost without allocating a large payload, then replays both directions through the existing native undo manager.

<ui:copy id="native-source-draft-history-tests">
import XCTest
@testable import HickorySimple
@MainActor final class SourceDraftHistoryTests:XCTestCase {
    func testOversizedContextCannotEvictEarlierUndoState() {
        let history=SourceDraftHistory(),manager=UndoManager();manager.groupsByEvent=false
        var source="a",restored=""
        func commit(_ before:String,_ after:String,_ first:String,_ last:String)->Bool {
            let plan=ChangePlan(title:"Replace source",patches:[SourcePatch(path:"a.py",before:before,after:after,edits:[SourceReplacement(from:0,to:before.utf16.count,text:after)])])
            return history.commit(plan,path:"a.py",before:before,selectionBefore:NSRange(location:0,length:0),selectionAfter:NSRange(location:1,length:0),contextBefore:first,contextAfter:last,manager:manager,
                read:{source},apply:{edits,before,_ in let text=NSMutableString(string:before);for edit in edits.sorted(by:{$0.range.location>$1.range.location}){text.replaceCharacters(in:edit.range,with:edit.text)};source=text as String;return true},notice:{_ in XCTFail("Source undo must remain available")},restoreContext:{restored=$0},contextCost:{$0=="oversized" ? 32*1024*1024+1:64},discardContext:{restored="discarded"})
        }
        XCTAssertTrue(commit("a","b","old-a","old-b"));XCTAssertTrue(commit("b","c","oversized","oversized"))
        manager.undo();XCTAssertEqual(source,"b");XCTAssertEqual(restored,"discarded")
        manager.undo();XCTAssertEqual(source,"a");XCTAssertEqual(restored,"old-a");XCTAssertTrue(manager.canRedo)
        manager.redo();XCTAssertEqual(source,"b");XCTAssertEqual(restored,"old-b")
        manager.redo();XCTAssertEqual(source,"c");XCTAssertEqual(restored,"discarded")
    }
}
</ui:copy>

<ui:file path="apps/apple-simple/Tests/SourceDraftHistoryTests.swift"><ui:paste select="#native-source-draft-history-tests"/></ui:file>

</ui:doc>
