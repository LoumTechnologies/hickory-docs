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
