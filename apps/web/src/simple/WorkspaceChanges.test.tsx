import {sourceText,authoredSource} from './SourceText';
import {history,undo,redo} from '@codemirror/commands';
import {act,cleanup,fireEvent,render,screen} from '@testing-library/react';
import {afterEach,expect,it,vi} from 'vitest';
import {EditorState} from '@codemirror/state';
import {EditorView} from '@codemirror/view';
import {Buffer,Buffers} from './buffers';
import {WorkspaceChanges,applyWorkspacePlan} from './WorkspaceChanges';
import {WorkspaceChangeHistory} from './ChangePlan';
import {requestContextualAction,requestWorkspaceChange,requestWorkspaceProposal} from './WorkspaceChangeEvents';
const mocks=vi.hoisted(()=>({editor:vi.fn(),rustSelection:vi.fn(),lookup:vi.fn(),outline:vi.fn(),preparation:vi.fn(),request:vi.fn(),hasDesktop:vi.fn(),desktopDraft:vi.fn()}));
vi.mock('../api/client',()=>({api:{},request:(...args:unknown[])=>mocks.request(...args)}));
vi.mock('./Document',()=>({editorForBuffer:mocks.editor,captureRustSourceSelection:mocks.rustSelection,rustSourceCanAcceptDraft:()=>true,
 hasDesktopSource:mocks.hasDesktop,prepareDesktopReviewedDraft:mocks.desktopDraft}));
vi.mock('./WorkspaceLanguages',()=>({useWorkspaceLanguageLookup:()=>mocks.lookup,useWorkspaceOutlineReader:()=>mocks.outline,useWorkspaceSourcePreparation:()=>mocks.preparation}));
let view:EditorView|undefined;
afterEach(()=>{cleanup();view?.destroy();view=undefined;vi.clearAllMocks();mocks.rustSelection.mockReset();mocks.hasDesktop.mockReset();mocks.desktopDraft.mockReset();});
const replacement={range:{start:{line:0,character:0},end:{line:0,character:3}},newText:'new'};
function action(kind='source.fixAll.provider'){return {title:'Complete file fix',kind,data:{hickory_action:'fixture-held',hickory_sources:[{uri:'hick:///a.py',source_hash:'sha256:01d09d19c2139a46aebfb577780d123d7396e97201bc7ead210a2ebff8239dee'}]},edit:{changes:{'hick:///a.py':[replacement]}}};}
function fixture(result:unknown){
 mocks.request.mockReset();const buffers=new Buffers(()=>{}),file={path:'a.py',name:'a.py',dir:false};const buffer=new Buffer(file,'old\n','base',()=>{});buffers.values.set(file.path,buffer);
 view=new EditorView({state:EditorState.create({doc:buffer.text,selection:{anchor:2},extensions:[EditorView.updateListener.of(update=>{if(update.docChanged)buffer.edit(update.state.doc.toString());})]}),parent:document.body});mocks.editor.mockImplementation(target=>target===buffer?{view}:undefined);
 const request=vi.fn(async(method:string,params?:unknown)=>method==='codeAction/resolve'?params:result),client={request};mocks.lookup.mockReturnValue({uri:'hick:///a.py',client,ready:true});mocks.preparation.mockResolvedValue({client,uri:'hick:///a.py',expected:{source_hash:action().data.hickory_sources[0].source_hash,source_revision:'f'.repeat(64)}});
 const files=[file];render(<WorkspaceChanges buffers={buffers} files={files} current={()=>buffer} focus={()=>{}} adoptResources={()=>{throw new Error('No resource publication expected');}} history={new WorkspaceChangeHistory()}/>);
 act(()=>requestWorkspaceChange('fixAll'));return {buffer,buffers,files,request};
}
async function prepare(){fireEvent.click(screen.getByRole('button',{name:'Prepare file-wide diagnostic fixes'}));}
it('applies source-bound authored offsets and retains exact mixed bytes through native UndoRedo',()=>{
 const before='// first\r\nold\n// last\r\n',after='// first\r\nnew\r\nextra\n// last\r\n',buffers=new Buffers(()=>{}),buffer=new Buffer({path:'mixed.py',name:'mixed.py',dir:false},before,'base',()=>{});buffers.values.set(buffer.file.path,buffer);
 view=new EditorView({state:EditorState.create({doc:before,extensions:[sourceText(before),history(),EditorView.updateListener.of(update=>{if(update.docChanged)buffer.edit(authoredSource(update.state));})]}),parent:document.body});mocks.editor.mockImplementation(target=>target===buffer?{view}:undefined);const held=view,at=before.indexOf('old');
 applyWorkspacePlan(buffers,{title:'Complete authored edit',patches:[{path:buffer.file.path,before,after,edits:[{from:at,to:at+3,text:'new\r\nextra'}]}]});expect(buffer.text).toBe(after);expect(authoredSource(view.state)).toBe(after);expect(undo(view)).toBe(true);expect(buffer.text).toBe(before);expect(redo(view)).toBe(true);expect(buffer.text).toBe(after);expect(view).toBe(held);
});
it('requests the entire source family, reviews one complete action and coordinates draft Undo/Redo',async()=>{
 const {buffer,request}=fixture([action(),{title:'Unrelated quick fix',kind:'quickfix'}, {title:'Wrong prefix',kind:'source.fixAllWrong'}]);await prepare();await screen.findByRole('button',{name:'Complete file fix'});expect(screen.queryByRole('button',{name:'Unrelated quick fix'})).toBeNull();expect(screen.queryByRole('button',{name:'Wrong prefix'})).toBeNull();expect(request).toHaveBeenCalledWith('textDocument/codeAction',expect.objectContaining({range:{start:{line:0,character:0},end:{line:1,character:0}},context:{diagnostics:[],only:['source.fixAll']}}));expect(buffer.text).toBe('old\n');expect(view!.state.selection.main.head).toBe(2);
 fireEvent.click(screen.getByRole('button',{name:'Complete file fix'}));await screen.findByRole('button',{name:'Apply to source drafts'});expect(buffer.text).toBe('old\n');fireEvent.click(screen.getByRole('button',{name:'Apply to source drafts'}));expect(buffer.text).toBe('new\n');act(()=>requestWorkspaceChange('undo'));expect(buffer.text).toBe('old\n');act(()=>requestWorkspaceChange('redo'));expect(buffer.text).toBe('new\n');expect(request.mock.calls.filter(([method])=>method==='textDocument/codeAction')).toHaveLength(2); // Discovery is discarded after retained-source synchronization.
});
it.each(['missing','hash','uncovered'])('refuses provider source proof %s before applying any draft',async kind=>{
 const offered=action();if(kind==='missing')offered.data={} as typeof offered.data;if(kind==='hash')offered.data.hickory_sources[0].source_hash='sha256:'+'0'.repeat(64);
 if(kind==='uncovered')offered.edit={changes:{'hick:///other.py':[replacement]}} as unknown as typeof offered.edit;
 const {buffer,buffers,files}=fixture([offered]);if(kind==='uncovered'){const file={path:'other.py',name:'other.py',dir:false};files.push(file);buffers.values.set(file.path,new Buffer(file,'old\n','base',()=>{}));}
 await prepare();fireEvent.click(await screen.findByRole('button',{name:'Complete file fix'}));await screen.findByText(kind==='missing'?/Missing or malformed engine source proof/:kind==='hash'?/Provider source proof changed/:/Edited source lacks engine coordinate proof/);expect(screen.queryByRole('button',{name:'Apply to source drafts'})).toBeNull();expect(buffer.text).toBe('old\n');
});
it('synchronizes readonly contributor context without granting it edit permission',async()=>{
 const offered=action();offered.data.hickory_sources.push({...offered.data.hickory_sources[0],uri:'hick:///z.md'});const {buffers,files}=fixture([offered]),file={path:'z.md',name:'z.md',dir:false,generated_by:'construction.md'};files.push(file);buffers.values.set(file.path,new Buffer(file,'old\n','base',()=>{}));
 await prepare();fireEvent.click(await screen.findByRole('button',{name:'Complete file fix'}));await screen.findByRole('button',{name:'Apply to source drafts'});expect(buffers.values.get('z.md')?.readonly).toBe(true);expect(buffers.values.get('z.md')?.text).toBe('old\n');
});
it.each(['rename','format'] as const)('reviews the complete bound %s envelope and exact preparation stamp',async mode=>{
 const envelope={...action(),source_files_modified:false},value=fixture([]);value.request.mockImplementation(async(method:string)=>method==='textDocument/references'?[]:method==='hick/'+(mode==='rename'?'rename':'formatting')?envelope:[]);act(()=>requestWorkspaceChange(mode));if(mode==='rename')fireEvent.change(screen.getByRole('textbox',{name:'New symbol name'}),{target:{value:'new'}});fireEvent.click(screen.getByRole('button',{name:mode==='rename'?'Prepare rename':'Prepare formatting'}));await screen.findByRole('button',{name:'Apply to source drafts'});
 const bound=value.request.mock.calls.filter(([method])=>method.startsWith('hick/'));expect(bound).toHaveLength(2);for(const [,params]of bound)expect(params).toMatchObject({textDocument:{uri:'hick:///a.py'},expected:{source_hash:action().data.hickory_sources[0].source_hash,source_revision:'f'.repeat(64)}});expect(value.buffer.text).toBe('old\n');fireEvent.click(screen.getByRole('button',{name:'Apply to source drafts'}));expect(value.buffer.text).toBe('new\n');
});
it('reports unavailable when the provider returns no complete-file family',async()=>{fixture([action('quickfix')]);await prepare();await screen.findByText(/offers no file-wide diagnostic fixes/);expect(screen.queryByRole('button',{name:'Complete file fix'})).toBeNull();expect(screen.queryByRole('button',{name:'Apply to source drafts'})).toBeNull();});
it('retires an equal-byte edit/Undo before a held bulk list arrives',async()=>{const {buffer,request}=fixture([]);let release!:(value:unknown)=>void;request.mockImplementationOnce(()=>new Promise(resolve=>{release=resolve;}));await prepare();act(()=>{buffer.edit('later');buffer.edit('old\n');});await act(async()=>release([action()]));await screen.findByText(/Source, selection or provider changed/);expect(screen.queryByRole('button',{name:'Complete file fix'})).toBeNull();expect(buffer.text).toBe('old\n');});
it("previews and undoes only the provider's organize-imports action", async () => {
  const {buffer,request}=fixture([
    {...action("source.organizeImports.typescript"), title:"Sort and remove unused imports"},
    {...action("source.fixAll"), title:"Unrelated complete-file fix"},
  ]);
  act(() => requestWorkspaceChange("organizeImports"));
  fireEvent.click(screen.getByRole("button", {name:"Prepare import organization"}));
  const offered = await screen.findByRole("button", {name:"Sort and remove unused imports"});
  expect(screen.queryByRole("button", {name:"Unrelated complete-file fix"})).toBeNull();
  expect(request).toHaveBeenCalledWith("textDocument/codeAction", expect.objectContaining({
    range:{start:{line:0,character:0},end:{line:1,character:0}},
    context:{diagnostics:[],only:["source.organizeImports"]},
  }));
  fireEvent.click(offered);
  const apply = await screen.findByRole("button", {name:"Apply to source drafts"});
  expect(buffer.text).toBe("old\n");
  fireEvent.click(apply);
  expect(buffer.text).toBe("new\n");
  act(() => requestWorkspaceChange("undo"));
  expect(buffer.text).toBe("old\n");
});

it('refuses a resolved action that changes from complete-file fixing to a quick fix',async()=>{const original={...action(),edit:undefined,data:{hickory_action:'held'}};const {buffer,request}=fixture([original]);request.mockImplementation(async(method:string)=>method==='codeAction/resolve'?action('quickfix'):[original]);await prepare();fireEvent.click(await screen.findByRole('button',{name:'Complete file fix'}));await screen.findByText(/changed the complete file-wide action kind/);expect(screen.queryByRole('button',{name:'Apply to source drafts'})).toBeNull();expect(buffer.text).toBe('old\n');});
it.each(['undo','guard','baseline','handle','unknown'])('retains original owner authority through a held query: %s',async change=>{
 const {buffer,buffers,request}=fixture([]);const file={path:'other.py',name:'other.py',dir:false},target=new Buffer(file,'old\n','base',()=>{});buffers.values.set(file.path,target);
 // Reopen the command before preparing so this target belongs to the original roster.
 act(()=>requestWorkspaceChange('fixAll'));request.mockImplementationOnce(async()=>{if(change==='undo'){target.edit('later');target.edit('old\n');}else if(change==='guard')target.saveGuard='foreign';else if(change==='baseline')target.base='foreign';else if(change==='handle')buffers.values.set(file.path,new Buffer(file,target.text,target.hash,()=>{}));else buffers.values.set('unknown.md',new Buffer({path:'unknown.md',name:'unknown.md',dir:false},'unmodeled construction','new',()=>{}));return [action()];});await prepare();await screen.findByText(/Source, selection or provider changed/);expect(screen.queryByRole('button',{name:'Complete file fix'})).toBeNull();expect(buffer.text).toBe('old\n');
});
it('refuses a newly loaded target edited and undone before acquisition returns',async()=>{
 const {buffer,buffers,files,request}=fixture([]),file={path:'other.py',name:'other.py',dir:false};files.push(file);const original={...action(),edit:undefined,data:{hickory_action:'held'}},discovery={title:original.title,kind:original.kind,data:{...action().data,hickory_acquire:[{uri:'hick:///other.py'}]}};
 request.mockImplementation(async(method:string)=>method==='codeAction/resolve'?discovery:[original]);vi.spyOn(buffers,'open').mockImplementation(async()=>{const target=new Buffer(file,'old\n','base',()=>{});buffers.values.set(file.path,target);target.edit('later');target.edit('old\n');return target;});await prepare();fireEvent.click(await screen.findByRole('button',{name:'Complete file fix'}));await screen.findByText(/newly acquired source was edited/);expect(screen.queryByRole('button',{name:'Apply to source drafts'})).toBeNull();expect(buffer.text).toBe('old\n');
});
it('keeps reviewed drafts bound to the original equal-byte revision through approval',async()=>{const {buffer}=fixture([]);act(()=>requestWorkspaceProposal('Reviewed',action().edit,new Map([['a.py',buffer.text]])));await screen.findByRole('button',{name:'Apply to source drafts'});buffer.edit('later');buffer.edit('old\n');fireEvent.click(screen.getByRole('button',{name:'Apply to source drafts'}));await screen.findByText(/Source, selection or provider changed/);expect(buffer.text).toBe('old\n');});

it.each([true, false])("publishes every reviewed draft together after native admission %s", async accepted => {
  const { buffer, buffers } = fixture([]);
  const peer = new Buffer({ path: "b.py", name: "b.py", dir: false }, "old\n", "base", () => {});
  buffers.values.set(peer.file.path, peer);
  mocks.hasDesktop.mockImplementation(target => target === buffer);
  let reply!: (accepted: boolean) => void;
  const adopt = vi.fn();
  const bridge = { applyReviewedDraftGroup: vi.fn((_payload, done) => { reply = done; }) };
  mocks.desktopDraft.mockReturnValue({ bridge, request: { id: "native" }, adopt });
  act(() => requestWorkspaceProposal("Reviewed group", { changes: { "hick:///a.py": [replacement], "hick:///b.py": [replacement] } },
    new Map([["a.py", buffer.text], ["b.py", peer.text]])));
  const observed: string[][] = [];
  const stop = buffer.subscribe(() => observed.push([buffer.text, peer.text]));
  fireEvent.click(await screen.findByRole("button", { name: "Apply to source drafts" }));
  expect(bridge.applyReviewedDraftGroup).toHaveBeenCalledOnce();
  expect(buffer.text).toBe("old\n");
  expect(peer.text).toBe("old\n");
  peer.edit("competing retained draft");
  expect(peer.text).toBe("old\n");
  if (!accepted) act(() => buffer.editNativeDraft("native typing\n"));
  await act(async () => reply(accepted));
  expect(buffer.text).toBe(accepted ? "new\n" : "native typing\n");
  expect(peer.text).toBe(accepted ? "new\n" : "old\n");
  expect(observed).not.toContainEqual(["new\n", "old\n"]);
  expect(adopt).toHaveBeenCalledTimes(accepted ? 1 : 0);
  expect(peer.readonly).toBe(false);
  stop();
});
it('does not renew cleanup authority after an edit and equal-byte Undo',async()=>{const {buffer}=fixture([]);mocks.request.mockImplementationOnce(async()=>{buffer.edit('later');buffer.edit('old\n');return action().edit;});act(()=>requestWorkspaceChange('cleanup'));fireEvent.click(screen.getByRole('button',{name:'Prepare cleanup'}));await screen.findByText(/Source or selection changed/);expect(screen.queryByRole('button',{name:'Apply to source drafts'})).toBeNull();expect(buffer.text).toBe('old\n');});
it('follows the original editor through Save metadata and a literal utility-like source name',async()=>{const {buffer,buffers}=fixture([action()]);await prepare();fireEvent.click(await screen.findByRole('button',{name:'Complete file fix'}));fireEvent.click(await screen.findByRole('button',{name:'Apply to source drafts'}));expect(buffer.text).toBe('new\n');buffer.base=buffer.text;buffer.hash='saved';buffer.saveGuard='confirmed-save';buffer.sourceRevision++;buffers.values.delete('a.py');buffer.file={path:'files',name:'files',dir:false};buffers.values.set('files',buffer);const replacement=new Buffer({path:'a.py',name:'a.py',dir:false},'new\n','base',()=>{});buffers.values.set('a.py',replacement);act(()=>requestWorkspaceChange('undo'));expect(buffer.text).toBe('old\n');expect(buffer.base).toBe('new\n');expect(replacement.text).toBe('new\n');act(()=>requestWorkspaceChange('redo'));expect(buffer.text).toBe('new\n');
 buffers.values.set('alias.py',buffer);act(()=>requestWorkspaceChange('undo'));await screen.findByText(/history no longer owns the original source editors/);expect(buffer.text).toBe('new\n');buffers.values.delete('alias.py');const foreign=new Buffer(buffer.file,buffer.text,buffer.hash,()=>{});buffers.values.set('files',foreign);act(()=>requestWorkspaceChange('undo'));expect(foreign.text).toBe('new\n');expect(buffer.text).toBe('new\n');buffers.values.set('files',buffer);act(()=>requestWorkspaceChange('undo'));expect(buffer.text).toBe('old\n');expect(foreign.text).toBe('new\n');expect(replacement.text).toBe('new\n');});

it("keeps competing quick fixes and their preference tied to the diagnostic range", async () => {
 const preferred = {...action("quickfix"), title:"Preferred fix", isPreferred:true};
 const other = {...action("quickfix"), title:"Alternative fix"};
 const {buffer,request} = fixture([other,preferred]);
 const range = {start:{line:0,character:0},end:{line:0,character:3}};
 const diagnostic = {range,message:"Replace old",data:{providerIdentity:7}};
 let sourceCurrent = true;
 mocks.editor.mockReturnValue(undefined);
 mocks.rustSelection.mockReturnValue({from:2,to:2,head:2,current:()=>true});
 act(()=>requestContextualAction({buffer,diagnostic,range,current:()=>sourceCurrent}));
 fireEvent.click(screen.getByRole("button",{name:"Prepare provider actions"}));
 await screen.findByRole("button",{name:"Preferred fix"});
 expect(screen.getAllByRole("button").filter(button=>button.textContent?.endsWith("fix")).map(button=>button.textContent))
   .toEqual(["Alternative fix","Preferred fix"]);
 expect(screen.getByText("Preferred",{exact:true})).toBeTruthy();
 expect(request).toHaveBeenCalledWith("textDocument/codeAction",{textDocument:{uri:"hick:///a.py"},range,
   context:{diagnostics:[diagnostic],only:["quickfix"]}});
 expect(buffer.text).toBe("old\n");
 sourceCurrent = false;
 fireEvent.click(screen.getByRole("button",{name:"Alternative fix"}));
 await screen.findByText(/choices changed/);
 expect(screen.queryByRole("button",{name:"Apply to source drafts"})).toBeNull();
});
it('reviews complete source cleanup without admitting positional or malformed families',async()=>{
 const {buffer,request}=fixture([action('source.organizeImports'),{title:'Single fix',kind:'quickfix'},{title:'Wrong family',kind:'sourceWrong'}]);act(()=>requestWorkspaceChange('sourceActions'));fireEvent.click(screen.getByRole('button',{name:'Prepare source actions'}));await screen.findByRole('button',{name:'Complete file fix'});expect(screen.queryByRole('button',{name:'Single fix'})).toBeNull();expect(screen.queryByRole('button',{name:'Wrong family'})).toBeNull();expect(request).toHaveBeenCalledWith('textDocument/codeAction',expect.objectContaining({range:{start:{line:0,character:0},end:{line:1,character:0}},context:{diagnostics:[],only:['source']}}));fireEvent.click(screen.getByRole('button',{name:'Complete file fix'}));await screen.findByRole('button',{name:'Apply to source drafts'});fireEvent.click(screen.getByRole('button',{name:'Apply to source drafts'}));expect(buffer.text).toBe('new\n');act(()=>requestWorkspaceChange('undo'));expect(buffer.text).toBe('old\n');
});
it('refuses a source cleanup whose resolved action becomes a positional fix',async()=>{
 const {buffer,request}=fixture([action('source.organizeImports')]);request.mockImplementation(async(method:string,params?:unknown)=>method==='codeAction/resolve'?{...(params as object),kind:'quickfix'}:[action('source.organizeImports')]);act(()=>requestWorkspaceChange('sourceActions'));fireEvent.click(screen.getByRole('button',{name:'Prepare source actions'}));fireEvent.click(await screen.findByRole('button',{name:'Complete file fix'}));await screen.findByText(/changed the complete file-wide action kind/);expect(screen.queryByRole('button',{name:'Apply to source drafts'})).toBeNull();expect(buffer.text).toBe('old\n');
});
it('reports source cleanup unavailable without reclassifying ordinary fixes',async()=>{
 const {buffer}=fixture([{title:'Single fix',kind:'quickfix'}]);act(()=>requestWorkspaceChange('sourceActions'));fireEvent.click(screen.getByRole('button',{name:'Prepare source actions'}));await screen.findByText('No source cleanup or generation actions are available here. No edits were applied.');expect(screen.queryByRole('button',{name:'Single fix'})).toBeNull();expect(buffer.text).toBe('old\n');
});
