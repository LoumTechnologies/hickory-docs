<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Read saved repository changes through existing menus

For maintainers changing workspace services independently of the editor renderer.

Review saved Git state independently of editor drafts. A small model owns list/diff requests and a monotonic intent: refreshing, changing sides or closing retires older replies. The UI only presents that state in the existing floating surface; no source, save, staging or history command runs during inspection. Keep staged and working-tree columns distinct and bound displayed diff text without presenting a truncated view as complete.

<ui:copy id="simple-git-review-browser">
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
</ui:copy>

## Change the saved index only after an explicit action

Stage and unstage use the selected saved path, never an editor draft. A rename selects both workspace-local names; an old name outside this workspace refuses before dispatch. One mutation may run at a time. Do not replay a failed or unconfirmed write: retain a refresh requirement until a successful read after the mutation settles. Closing retires presentation replies while Git retains authority over any request already sent. Re-read saved state after a confirmed operation. A newer inspection keeps its own request identity.

## Present the captured reading without moving code

Keep the diff side controls disabled while a staging request is pending. Selecting an old row would otherwise retire the request before it can refresh the index. The close action can still retire the presentation.

Keep one review model for the workspace, including while the Commit tab is
docked or closed. Portal the shared reading into the layout's Commit pane
while it is active. Repository changes still uses its floating view for
inspection and individual index actions. Refresh before using the pane again,
and let a Git write already in progress settle in the workspace model. A checkbox reflects the saved index. Checking stages saved bytes, and clearing unstages the path. The commit draft remains editable and a failed push retains the local commit receipt. Paging limits the visible file list; staged and working-tree buttons select an explicit side. Keep saved Git state visibly separate from unsaved editor drafts, preserve code focus on close and retire pending requests when the surface disappears. Diff text stays selectable and never becomes an editor mutation.

Give the repository reading its own live-region name so a saved diff or index
refusal can be distinguished from the nested conflict preview's status.
Retire the previous approval synchronously when leaving a row. Keep the
original publication status reachable even when Refresh clears the selection.

<ui:copy id="simple-git-review-browser-view">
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
</ui:copy>

<ui:file path="apps/web/src/simple/GitReview.tsx"><ui:paste select="#simple-git-review-browser"/><ui:paste select="#simple-git-review-browser-view"/></ui:file>
## Reject obsolete and foreign diff replies

Hold two diff replies and release them in reverse order. The newer path and side must remain selected; closing retires a held reply. A mismatched response identity refuses before displaying its text. These are service safety witnesses, independent of popover layout and native physical input.

<ui:copy id="simple-git-review-browser-tests">
import {it,expect,vi} from 'vitest';
import {GitReviewModel,reviewIndexPaths} from './GitReview';
import type {GitDiff} from '../api/git';
it('retains only the latest saved diff identity and retires closed work',async()=>{
 const pending:((value:GitDiff)=>void)[]=[];
 const model=new GitReviewModel({changes:async()=>({repository:true,branch:'main',files:['a.py','b.py'].map(path=>({path,index:'M',tree:'M'}))}),diff:()=>new Promise(resolve=>pending.push(resolve))});
 await model.refresh();const first=model.select('a.py',false),second=model.select('b.py',true);
 pending[1]({path:'b.py',diff:'new staged',binary:false});await second;pending[0]({path:'a.py',diff:'obsolete',binary:false});await first;
 expect(model.selected).toBe('b.py');expect(model.staged).toBe(true);expect(model.detail).toBe('new staged');
 const closed=model.select('a.py',false);model.close();pending[2]({path:'a.py',diff:'late after close',binary:false});await closed;expect(model.detail).toBe('');
 const wrong=model.select('a.py',false);pending[3]({path:'b.py',diff:'wrong source',binary:false});await wrong;expect(model.detail).toBe('');expect(model.notice).toContain('identity changed');
});

it('stages exact rename paths once and requires a fresh read after an unconfirmed write',async()=>{
 const calls:{paths:string[];unstage:boolean}[]=[];let fail=false;
 const files=[{path:'new.py',from:'old.py',index:'R',tree:'M'}];
 const model=new GitReviewModel({changes:async()=>({repository:true,files}),diff:async path=>({path,diff:'captured',binary:false}),writeIndex:async(paths,unstage)=>{calls.push({paths,unstage});if(fail)throw new Error('connection ended');return {ok:true};}});
 await model.refresh();await model.changeIndex('new.py',true);expect(calls).toEqual([{paths:['old.py','new.py'],unstage:true}]);expect(model.needsRefresh).toBe(false);
 fail=true;await model.changeIndex('new.py',false);expect(calls).toHaveLength(2);expect(model.needsRefresh).toBe(true);await model.changeIndex('new.py',false);expect(calls).toHaveLength(2);
 await model.refresh();fail=false;await model.changeIndex('new.py',false);expect(calls).toHaveLength(3);expect(model.needsRefresh).toBe(false);
 expect(()=>reviewIndexPaths({...files[0],from_outside_workspace:true},true)).toThrow('repository root');
});

it('settles staging even if the user requests the old staged side during the write',async()=>{
 let finish!:(value:{ok:boolean})=>void;
 const diff=vi.fn(async(path:string)=>({path,diff:'staged',binary:false}));
 const model=new GitReviewModel({changes:async()=>({repository:true,files:[{path:'a.py',index:'M',tree:'M'}]}),diff,writeIndex:()=>new Promise(resolve=>finish=resolve)});
 await model.refresh();
 const staging=model.changeIndex('a.py',false);
 await model.select('a.py',true);
 expect(diff).not.toHaveBeenCalled();
 finish({ok:true});
 await staging;
 expect(model.needsRefresh).toBe(false);
 await model.select('a.py',true);
 expect(model.detail).toBe('staged');
});

it('keeps the index mutation guard across close and a read while the write is pending',async()=>{
 let finish!:(value:{ok:boolean})=>void,calls=0;
 const model=new GitReviewModel({changes:async()=>({repository:true,files:[{path:'a.py',index:' ',tree:'M'}]}),diff:async path=>({path,diff:'',binary:false}),writeIndex:()=>{calls++;return new Promise(resolve=>finish=resolve);}});
 await model.refresh();const write=model.changeIndex('a.py',false);model.close();await model.refresh();expect(model.indexPending).toBe(true);expect(model.needsRefresh).toBe(true);
 await model.changeIndex('a.py',false);expect(calls).toBe(1);finish({ok:true});await write;expect(model.needsRefresh).toBe(true);expect(model.indexPending).toBe(false);await model.refresh();expect(model.needsRefresh).toBe(false);
});

it('drafts for the captured index and reports a local commit when pushing fails', async () => {
  let release!: (value: {message: string}) => void;
  const provider = {provider: 'claude-subscription', model: 'sonnet', effort: ''};
  const candidate = {token: 'candidate', head_message: 'Previous message', can_push: true};
  const draft = vi.fn(() => new Promise<{message: string}>(resolve => { release = resolve; }));
  const commit = vi.fn(async () => ({sha: 'sha', short: 'abc123', push: {ok: false, error: 'Remote refused.'}}));
  const model = new GitReviewModel({
    changes: async () => ({repository: true, candidate, files: [{path: 'code.txt', index: 'M', tree: 'M'}]}),
    diff: async path => ({path, diff: '', binary: false}), draft, commit,
  });
  await model.refresh();
  const pending = model.draft(provider);
  expect(draft).toHaveBeenCalledWith({expected: 'candidate', amend: false, ...provider});
  await model.publish('commit-and-push');
  expect(commit).not.toHaveBeenCalled();
  release({message: 'Update code'});
  await pending;
  expect(model.message).toBe('Update code');
  await model.publish('commit-and-push');
  expect(commit).toHaveBeenCalledWith({expected: 'candidate', message: 'Update code', amend: false, push: true});
  expect(model.notice).toBe('Committed abc123 locally. Push was not confirmed. Remote refused.');
  expect(model.message).toBe('');
  model.setAmend(true);
  expect(model.message).toBe('Previous message');
});
</ui:copy>

<ui:file path="apps/web/src/simple/GitReview.test.ts"><ui:paste select="#simple-git-review-browser-tests"/></ui:file>
## Review saved Git state while retaining an unsaved editor

Drive the actual View menu and engine over a temporary repository. A staged rename retains quoted and literal pathspec names; reading either diff side must not save an unsaved editor or change its identity and dimensions.

<ui:copy id="simple-git-review-browser-engine-witness">
"""Existing View menu, actual engine and temporary Git state; no source save."""
import importlib.util
import os
from pathlib import Path
import socket
import subprocess
import tempfile
ROOT=Path(__file__).resolve().parents[1]
def main():
 spec=importlib.util.spec_from_file_location("fixture",ROOT/"scripts/test-simple-browser.py");fixture=importlib.util.module_from_spec(spec);spec.loader.exec_module(fixture)
 with tempfile.TemporaryDirectory(prefix="simple-git-review-") as temporary:
  folder=Path(temporary);root=folder/"workspace";root.mkdir()
  def git(*args):return subprocess.run(["git","-C",str(root),"--literal-pathspecs",*args],check=True,capture_output=True)
  source="value = 1\n# stable\n";(root/"main.py").write_bytes(source.encode("utf-8"));old='quoted é file.py' if os.name=='nt' else 'quoted "é -> .py';new='[literal].py' if os.name=='nt' else ':(glob)*.py';(root/old).write_bytes(b"renamed = True\n")
  git("init","-q");git("add","--",".");git("-c","user.name=Fixture","-c","user.email=fixture@example.invalid","commit","-qm","base")
  (root/"removed.py").write_bytes(b"temporary\n");git("mv","--",old,new);saved="value = 2\n# stable\n";(root/"main.py").write_bytes(saved.encode("utf-8"))
  environment={**os.environ,"HICKORY_STATE_DIR":str(folder/"state")};processes=[];driver=None
  try:
   with socket.socket() as reservation:reservation.bind(("127.0.0.1",0));port=reservation.getsockname()[1]
   ui=f"http://127.0.0.1:{port}"
   engine=fixture.start([os.environ.get("HICKORY_SIMPLE_TEST_ENGINE",str(ROOT/"target/source-edit-focus/debug/examples/engine_client")),str(root),"window",ui],env=environment);processes.append(engine);backend=fixture.origin(engine)
   vite=fixture.start(["node","node_modules/vite/bin/vite.js","--config","vite.simple.config.ts","--host","127.0.0.1","--port",str(port),"--strictPort"],cwd=ROOT/"apps/web",env={**environment,"HICKORY_API_ORIGIN":backend});processes.append(vite)
   driver=fixture.BrowserDriver(fixture.origin(vite)+"/simple.html");driver.act("open",path="main.py");driver.act("remember-editor",path="main.py");size=driver.act("editor-size",path="main.py")
   driver.act("source-tests-edit",path="main.py",text="# unsaved draft\n");draft=driver.act("search-source",path="main.py");assert "unsaved draft" in draft
   caret=driver.act("caret-offset",path="main.py");text=driver.act("review-open");assert new in text and old in text and "main.py" in text,text
   (root/"removed.py").unlink();assert driver.act("review-select",path="removed.py",staged=False)=="";assert "Git diff refused" in driver.act("review-status")
   diff=driver.act("review-select",path="main.py",staged=False);assert "+value = 2" in diff and "unsaved draft" not in diff,diff
   driver.act("review-stage");staged=git("diff","--cached","--","main.py").stdout.decode();assert "+value = 2" in staged and "unsaved draft" not in staged,staged
   driver.act("review-select",path="main.py",staged=True);driver.act("review-unstage");assert git("diff","--cached","--","main.py").stdout==b"";assert (root/"main.py").read_bytes()==saved.encode("utf-8")
   diff=driver.act("review-select",path=new,staged=True);assert "+renamed = True" in diff,diff
   driver.act("review-unstage");assert git("diff","--cached","--name-only").stdout==b"";assert (root/new).read_bytes()==b"renamed = True\n";assert not (root/old).exists()
   diff=driver.act("review-select",path="main.py",staged=True);assert diff=="",diff
   driver.act("review-close");driver.act("focus-source",path="main.py");assert driver.act("caret-offset",path="main.py")==caret,{"phase":"review close","caret":driver.act("caret-offset",path="main.py")};sha=git("rev-parse","HEAD").stdout.decode().strip()
   for filtered in [False,True]:
    text=driver.act("history-open",file=filtered);assert "base" in text,text
    text=driver.act("history-read",sha=sha);assert "Immutable commit reading" in text,text;driver.act("history-file",path="main.py")
    assert driver.act("history-side",side="after")==source;assert driver.act("history-side",side="before")=="";driver.act("history-close");driver.act("focus-source",path="main.py");assert driver.act("caret-offset",path="main.py")==caret,{"phase":"history close","filtered":filtered,"caret":driver.act("caret-offset",path="main.py")}
   text=driver.act("attribution-open");assert "# stable" in text and "unsaved draft" not in text and "Uncommitted" in text,text
   driver.act("attribution-commit",line=2);text=driver.act("history-state");assert "Commit from saved attribution · main.py:2" in text and sha in text,text
   driver.act("history-file",path="main.py");assert driver.act("history-side",side="after")==source;driver.act("history-close");driver.act("focus-source",path="main.py");assert driver.act("caret-offset",path="main.py")==caret,{"phase":"attribution history close","caret":driver.act("caret-offset",path="main.py")}
   driver.act("open",path=new);text=driver.act("history-open",file=True);assert "0 reported commits" in text,text;driver.act("history-close");driver.act("open",path="main.py")
   driver.act("focus-source",path="main.py");actual_caret=driver.act("caret-offset",path="main.py");assert actual_caret==caret,{"before_caret":caret,"after_caret":actual_caret}
   driver.act("undo",path="main.py");assert driver.act("search-source",path="main.py")==saved,{"undo":driver.act("search-source",path="main.py")}
   driver.act("redo",path="main.py");assert driver.act("search-source",path="main.py")==draft,{"redo":driver.act("search-source",path="main.py")}
   assert driver.act("editor-is-retained",path="main.py");assert driver.act("editor-size",path="main.py")==size;assert driver.act("search-source",path="main.py")==draft;assert (root/"main.py").read_bytes()==saved.encode("utf-8");assert git("rev-parse","HEAD").stdout.decode().strip()==sha;assert git("diff","--cached","--name-only").stdout==b""

   remote=folder/"remote.git"
   subprocess.run(["git","init","-q","--bare",str(remote)],check=True)
   git("remote","add","origin",str(remote))
   git("config","user.name","Fixture")
   git("config","user.email","fixture@example.invalid")
   git("config","commit.gpgsign","false")
   assert driver.act("commit-open")==""
   assert driver.act("editor-is-retained",path="main.py")
   assert driver.act("search-source",path="main.py")==draft
   driver.act("commit-message",message="Keep this draft")
   driver.act("commit-close")
   assert driver.act("commit-open")=="Keep this draft"
   assert driver.act("commit-open")=="Keep this draft"
   driver.act("commit-stage",path="main.py")
   driver.act("commit-publish",message="Change saved value")
   before=git("rev-parse","HEAD").stdout
   receipt=driver.act("commit-publish",amend=True,message="Update saved value")
   after=git("rev-parse","HEAD").stdout
   assert before!=after and "and pushed" in receipt,receipt
   branch=git("symbolic-ref","HEAD").stdout.decode().strip()
   published=subprocess.check_output(["git","--git-dir",str(remote),"rev-parse",branch])
   assert published==after
   assert git("show","HEAD:main.py").stdout==saved.encode()
   assert git("status","--porcelain").stdout
   driver.act("commit-close")
   assert driver.act("editor-is-retained",path="main.py")
   assert driver.act("search-source",path="main.py")==draft
   assert driver.act("editor-size",path="main.py")==size

   print("PASS: File → Commit, checkbox staging, amend and push, existing View menu, literal renamed paths, working-tree/index diffs, saved-file stage/unstage and complete rename unstaging, immutable repository/file history, literal path filtering and full-identity saved attribution, unsaved draft retained, stable code dimensions and unchanged disk")
  finally:
   if driver:driver.close()
   for process in reversed(processes):fixture.stop(process)
if __name__=="__main__":main()
</ui:copy>

<ui:file path="scripts/test-simple-git-review-browser.py"><ui:paste select="#simple-git-review-browser-engine-witness"/></ui:file>
</ui:doc>
