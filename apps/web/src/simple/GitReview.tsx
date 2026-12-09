import {useEffect,useMemo,useReducer,useRef} from 'react';
import {createPortal} from 'react-dom';
import {api, request} from '../api/client';
import {GitConflictView} from './GitConflict';
import {GitResolutionView} from './GitConflictResolutionView';
import {browserConflictModel} from './GitConflictResolutionAdapter';
import type {Buffers} from './buffers';
import type {WorkspaceChangeHistory} from './ChangePlan';
import type {ResourceEditorRoute} from './ResourceEditors';
import type {Buffer} from './buffers';
import type {GitChanges,GitDiff,GitChangeFile} from '../api/git';
export type ReviewFile=GitChangeFile&{from_outside_workspace?:boolean};
export function reviewIndexPaths(file:ReviewFile,unstage:boolean):string[]{
 const rename=(unstage?file.index:file.tree)==='R';if(rename&&(!file.from||file.from_outside_workspace))throw new Error('Open the repository root to change this complete rename. No index request was sent.');
 return [...new Set(rename?[file.from!,file.path]:[file.path])];
}
type CommitCandidate = {token: string; head_message: string | null; can_push: boolean};
type AgentChoice = {provider: string; model: string; effort: string};
type CommitRequest = {message: string; amend: boolean; expected: string; push: boolean};
type CommitResult = {sha: string; short: string; push?: {ok: boolean; error?: string} | null};
type ReviewChanges = GitChanges & {candidate?: CommitCandidate | null; repository_root?: boolean};

function conflicted(file: ReviewFile) {
  return ['DD', 'AU', 'UD', 'UA', 'DU', 'AA', 'UU'].includes(file.index + file.tree);
}

export function isStaged(file: ReviewFile) {
  return !conflicted(file) && ![' ', '?', '!'].includes(file.index);
}

export interface GitReviewReader {writeIndex?:(paths:string[],unstage:boolean)=>Promise<{ok:boolean}>;changes:()=>Promise<ReviewChanges>;diff:(path:string,staged:boolean)=>Promise<GitDiff>; commit?:(body:CommitRequest)=>Promise<CommitResult>; draft?:(body:Omit<CommitRequest,'message'|'push'>&AgentChoice)=>Promise<{message:string}>; push?:(expected:string)=>Promise<{ok:boolean}>}
export class GitReviewModel {
 files:ReviewFile[]=[];indexPending=false;needsRefresh=false;branch='';selected:string|null=null;staged=false;detail='';notice='';loading=false;page=0;
 candidate: CommitCandidate | null = null;
 needsRoot = false;
 message = '';
 amend = false;
 private ticket=0;
 get hasStaged() { return this.files.some(isStaged); }
 get canPublish() { return !this.indexPending && !this.loading && !this.needsRefresh && !!this.candidate && !this.files.some(conflicted); }
 get canCommit() { return this.canPublish && (this.amend ? this.candidate?.head_message != null : this.hasStaged); }
 setAmend(amend: boolean) {
   this.amend = amend;
   if (amend && !this.message.trim()) this.message = this.candidate?.head_message ?? '';
   this.changed();
 }

 constructor(private readonly reader:GitReviewReader,private readonly changed:()=>void=()=>{}){}
 close(){this.ticket++;this.loading=false;}
 async refresh(){const id=++this.ticket;this.loading=true;this.files=[];this.candidate=null;this.needsRoot=false;this.branch='';this.selected=null;this.detail='';this.notice='Reading saved Git state…';this.changed();
  try{const value=await this.reader.changes();if(id!==this.ticket)return;this.files=value.files;this.candidate=value.candidate??null;this.needsRoot=value.repository&&value.repository_root===false;if(!this.indexPending)this.needsRefresh=false;this.branch=value.branch??'';this.page=0;this.notice=value.repository?'Saved Git state · unsaved editor drafts are not included.':'This workspace is not a Git repository.';}
  catch(error){if(id===this.ticket)this.notice=String(error);}finally{if(id===this.ticket){this.loading=false;this.changed();}}
 }
 async select(path:string,staged:boolean){if(this.indexPending||!this.files.some(file=>file.path===path))return;const id=++this.ticket;this.selected=path;this.staged=staged;this.detail='';this.loading=true;this.notice='Reading saved diff…';this.changed();
  try{const value=await this.reader.diff(path,staged);if(id!==this.ticket)return;if(value.path!==path)throw new Error('Diff identity changed. Refresh repository changes.');this.detail=value.diff.slice(0,200000);this.notice=value.binary?'Binary change · text comparison unavailable.':value.diff.length>200000?'First 200,000 characters shown. Use Terminal to read the complete diff.':value.diff?'Captured Git diff · refresh after external changes.':'No changes on this side.';}
  catch(error){if(id===this.ticket)this.notice=String(error);}finally{if(id===this.ticket){this.loading=false;this.changed();}}
 }
 async changeIndex(path:string,unstage:boolean){
  if(this.indexPending)return;if(this.needsRefresh){this.notice='Refresh Git state before another index action.';this.changed();return;}
  const file=this.files.find(file=>file.path===path);if(!file||!this.reader.writeIndex)return;
  let paths:string[];try{paths=reviewIndexPaths(file,unstage);}catch(error){this.notice=String(error);this.changed();return;}
  const id=++this.ticket;this.indexPending=true;this.needsRefresh=true;this.loading=false;this.notice=unstage?'Unstaging saved paths…':'Staging saved paths…';this.changed();
  try{const value=await this.reader.writeIndex(paths,unstage);if(!value.ok)throw new Error('Index operation was not confirmed.');if(id!==this.ticket)return;this.indexPending=false;await this.refresh();if(this.ticket===id+1&&!this.needsRefresh)this.notice=unstage?'Saved paths unstaged. Editor drafts retained.':'Saved paths staged. Review the staged side before committing.';}
  catch(error){if(id===this.ticket)this.notice=`Index result not confirmed: ${String(error)} Refresh Git state before retrying.`;}
  finally{this.indexPending=false;this.changed();}
 }

 async draft(choice: AgentChoice) {
   if (!this.canCommit || !this.reader.draft || !this.candidate) return;
   const id = ++this.ticket;
   const original = this.message;
   this.indexPending = true;
   this.notice = 'Drafting from the saved Git patch…';
   this.changed();
   try {
     const value = await this.reader.draft({expected: this.candidate.token, amend: this.amend, ...choice});
     if (id !== this.ticket) return;
     if (this.message === original) this.message = value.message;
     this.notice = 'Review the suggested message before committing.';
   } catch (error) {
     if (id === this.ticket) this.notice = String(error);
   } finally {
     this.indexPending = false;
     this.changed();
   }
 }

 async publish(action: 'commit' | 'commit-and-push' | 'push') {
   const push = action !== 'commit';
   if (!this.canPublish || !this.candidate || (push && !this.candidate.can_push)) return;
   if (action === 'push' ? !this.reader.push || this.candidate.head_message == null :
     !this.reader.commit || !this.canCommit || !this.message.trim()) return;
   const id = ++this.ticket;
   this.indexPending = true;
   this.needsRefresh = true;
   this.notice = action === 'push' ? 'Pushing the current branch…' : 'Running Git commit and its hooks…';
   this.changed();
   try {
     let outcome: string;
     if (action === 'push') {
       if (!(await this.reader.push!(this.candidate.token)).ok) throw new Error('Push was not confirmed.');
       outcome = 'Branch pushed.';
     } else {
       const result = await this.reader.commit!({message: this.message, amend: this.amend, expected: this.candidate.token, push});
       if (!result.sha) throw new Error('Commit was not confirmed.');
       if (id !== this.ticket) return;
       this.message = '';
       this.amend = false;
       outcome = result.push?.ok ? `Committed ${result.short} and pushed.` :
         push ? `Committed ${result.short} locally. Push was not confirmed. ${result.push?.error ?? ''}` :
           `Committed ${result.short}.`;
     }
     if (id !== this.ticket) return;
     this.indexPending = false;
     await this.refresh();
     if (this.ticket === id + 1) this.notice = outcome + (this.needsRefresh ? ' Refresh Git state before another action.' : '');
   } catch (error) {
     if (id === this.ticket) this.notice = `${String(error)} Refresh Git state before retrying.`;
   } finally {
     this.indexPending = false;
     this.changed();
   }
 }

}
export function GitReviewView({visible,pane,workspace,close,acquire,buffers,history,adopt,alive,agentChoice}:{pane:HTMLElement|null;agentChoice:()=>AgentChoice;visible:boolean;workspace:string;close:()=>void;acquire:(path:string)=>Promise<Buffer>;buffers?:Buffers;history?:WorkspaceChangeHistory;adopt?:(routes:ResourceEditorRoute<Buffer>[])=>void;alive?:()=>boolean}) {
 const [,paint]=useReducer((n:number)=>n+1,0),model=useMemo(()=>new GitReviewModel({changes:()=>request('GET','/api/git/changes?commit=true'),commit:body=>request('POST','/api/git/commit',body),draft:body=>request('POST','/api/git/commit-message',body),push:expected=>request('POST','/api/git/push',{expected}),diff:(path,staged)=>api.gitDiff(path,staged),writeIndex:(paths,unstage)=>unstage?api.gitUnstage({paths}):api.gitStage({paths})},paint),[workspace]);
 const conflictCallbacks=useRef({acquire,adopt,alive});conflictCallbacks.current={acquire,adopt,alive};
 const resolution=useMemo(()=>buffers&&history&&adopt&&alive?browserConflictModel(buffers,history,path=>conflictCallbacks.current.acquire(path),routes=>conflictCallbacks.current.adopt?.(routes),()=>conflictCallbacks.current.alive?.()===true,paint):null,[buffers,history,buffers?.workspace]);
 const panel=useRef<HTMLElement>(null);
 const select=(path:string,staged:boolean)=>{if(model.selected!==path)resolution?.close();void model.select(path,staged);};
 const refresh=()=>{resolution?.close();void model.refresh();};
 const changeIndex=(path:string,unstage:boolean)=>{resolution?.close();void model.changeIndex(path,unstage);};
 useEffect(() => {
   if (!visible) return;
   if (!model.indexPending) void model.refresh();
   if (!pane) panel.current?.focus();
   return () => {
     if (!model.indexPending) model.close();
     resolution?.close();
   };
 }, [visible, pane, model, resolution]);
 if(!visible)return null;
 return createPortal(<section ref={panel} tabIndex={-1} className={pane ? "workspace-commit-pane" : "simple-workspace-problems simple-source-tests"} role={pane ? "region" : "dialog"} aria-label={pane ? "Commit" : "Repository changes"} onKeyDown={event=>{if(!pane && event.key==='Escape'){event.preventDefault();if(!model.indexPending)close();}}}>
  <header><strong>{pane ? model.branch : `Repository changes ${model.branch}`}</strong><button disabled={model.indexPending} title={model.indexPending ? "A Git index update is in progress." : undefined} onClick={refresh}>Refresh</button>{!pane && <button disabled={model.indexPending} onClick={close}>Close</button>}</header>
  <p role="status" aria-label="Repository change status">{model.notice}</p><p>Saved working tree and index. Unsaved editor drafts are not included.</p>
  <div aria-label="Changed files">{model.files.slice(model.page*20,(model.page+1)*20).map(file=><div key={file.path}>{pane ? <label>
    <input type="checkbox" aria-label={`Stage ${file.path}`} checked={isStaged(file)}
      disabled={model.indexPending || model.needsRefresh || conflicted(file)}
      onChange={event=>changeIndex(file.path,!event.currentTarget.checked)} />
    {file.from ? `${file.from} → ` : ''}{file.path}</label> : <span>{file.from ? `${file.from} → ` : ''}{file.path}</span>} <button disabled={model.indexPending} title={model.indexPending ? "A Git index update is in progress." : undefined} aria-label={`Working tree ${file.path}`} onClick={()=>select(file.path,false)}>Working tree {file.tree}</button> <button disabled={model.indexPending} title={model.indexPending ? "A Git index update is in progress." : undefined} aria-label={`Staged ${file.path}`} onClick={()=>select(file.path,true)}>Staged {file.index}</button></div>)}</div>
  <nav aria-label="Changed file pages"><button disabled={model.page===0} title={model.page===0 ? "You’re on the first page." : undefined} onClick={()=>{model.page--;paint();}}>Previous</button><span>{model.files.length} changed files · page {model.page+1}</span><button disabled={(model.page+1)*20>=model.files.length} title={(model.page+1)*20>=model.files.length ? "You’re on the last page." : undefined} onClick={()=>{model.page++;paint();}}>Next</button></nav>
  {model.needsRefresh&&!model.indexPending&&<p>Refresh Git state before another index action.</p>}
  {pane && model.needsRoot && <p>Open the repository root to review the complete index and commit.</p>}
  {pane && model.candidate && <fieldset className="simple-commit" disabled={model.indexPending}>
    <legend>Commit</legend>
    <label>Commit message
      <textarea rows={4} value={model.message} onChange={event=>{model.message=event.currentTarget.value;paint();}} />
    </label>
    <label><input type="checkbox" checked={model.amend} disabled={model.candidate.head_message == null}
      onChange={event=>model.setAmend(event.currentTarget.checked)} /> Amend last commit</label>
    <div className="simple-commit-actions">
      <button disabled={!model.canCommit} title="Send the staged patch to the selected Agent provider"
        onClick={()=>void model.draft(agentChoice())}>Draft with AI</button>
      <button disabled={!model.canCommit || !model.message.trim()} onClick={()=>void model.publish('commit')}>{model.amend ? 'Amend' : 'Commit'}</button>
      <button disabled={!model.canCommit || !model.message.trim() || !model.candidate.can_push}
        onClick={()=>void model.publish('commit-and-push')}>{model.amend ? 'Amend and Push' : 'Commit and Push'}</button>
      <button disabled={!model.canPublish || !model.candidate.can_push || model.candidate.head_message == null}
        onClick={()=>void model.publish('push')}>Push</button>
    </div>
  </fieldset>}
  {model.selected&&<><h3>{model.selected} · {model.staged?'Staged':'Working tree'}</h3><div><button disabled={model.indexPending||model.needsRefresh||![...model.files].some(file=>file.path===model.selected&&file.tree!==' ')} title={model.indexPending ? "A Git index update is in progress." : model.needsRefresh ? "Refresh repository changes after the previous Git operation." : ![...model.files].some(file=>file.path===model.selected&&file.tree!==' ') ? "The selected file has no saved changes to stage." : undefined} onClick={()=>changeIndex(model.selected!,false)}>Stage saved file</button><button disabled={model.indexPending||model.needsRefresh||!model.files.some(file=>file.path===model.selected&&![' ','?','!'].includes(file.index))} title={model.indexPending ? "A Git index update is in progress." : model.needsRefresh ? "Refresh repository changes after the previous Git operation." : !model.files.some(file=>file.path===model.selected&&![' ','?','!'].includes(file.index)) ? "The selected file has no staged changes to unstage." : undefined} onClick={()=>changeIndex(model.selected!,true)}>Unstage file</button></div><GitConflictView key={model.selected} path={model.selected} acquire={acquire} close={pane ? ()=>{} : close}/></>}
  {resolution&&(model.selected||resolution.pending)&&<GitResolutionView path={model.selected} model={resolution}/>}
  {model.selected&&<pre aria-label="Git diff" style={{maxHeight:'40vh',overflow:'auto',whiteSpace:'pre'}}>{model.detail}</pre>}
 </section>,pane ?? document.body);
}
