import {planWorkspaceEdit} from "./ChangePlan";
import {expect,it} from 'vitest';
import cases from '../../../simple-contract/completion-plan-cases.json';
import {desktopLinkedContext,planCompletion,planCompletionGroup,planDesktopCompletion,planDesktopLinkedCompletion,type CompletionExpansion} from './CompletionPlan';
import derived from '../../../simple-contract/snippet-derived-cases.json';
import {readSnippetTransform} from './SnippetTransform';
import {beginSnippet,editSnippet} from './SnippetSession';
import {invertChangePlan,validateChangePlan} from './ChangePlan';
it('prepares source, import order, UTF16 selection and refusal from shared completion vectors',()=>{
 for(const item of cases.cases){
  const prepare=()=>planCompletion('uri' in item?item.uri!:'hick:///a.py',item.item,{text:item.source,writable:'writable' in item?item.writable!==false:true},item.from,item.to,'expansion' in item?item.expansion as CompletionExpansion:undefined);
  if('error' in item&&item.error){expect(prepare,item.name).toThrow();continue;}
  const value=prepare();expect(value.before,item.name).toBe(item.source);expect(value.plan.patches[0]?.after??item.source,item.name).toBe('after' in item?item.after:undefined);expect(value.selection,item.name).toEqual('selection' in item?item.selection:undefined);expect(value.insertionFrom,item.name).toBe('insertionFrom' in item?item.insertionFrom:undefined);
  if('patchCount' in item)expect(value.plan.patches).toHaveLength(item.patchCount!);
  if(value.plan.patches.length){const inverse=invertChangePlan(value.plan);expect(inverse.patches[0].after).toBe(item.source);expect(validateChangePlan(inverse,new Map([['a.py',{text:value.plan.patches[0].after,writable:true}]]))).toBeNull();}
 }
});
it('preserves rebased computed programs through import edits and usable linked input',()=>{
 const transform=readSnippetTransform(derived.programs.upper),fields=[{index:1,from:0,to:3,choices:[],id:0,parent:null},{index:1,from:4,to:7,choices:[],id:1,parent:null,transform},{index:0,from:7,to:7,choices:[],id:2,parent:null}],draft=planCompletion('hick:///a.py',{label:'derived',insertTextFormat:2,insertText:'${1:foo} ${1/(.*)/${1:/upcase}/}$0',additionalTextEdits:[{range:{start:{line:0,character:0},end:{line:0,character:0}},newText:'import\n'}]},{text:'😀 old\n',writable:true},3,6,{text:'foo FOO',selection:{from:0,to:3},fields}),after=draft.plan.patches[0].after;
 expect(after).toBe('import\n😀 foo FOO\n');expect(draft.fields![1].from).toBe(14);expect(draft.fields![1].transform).toBe(transform);const session=beginSnippet(after,draft.fields!)!;expect(session).not.toBeNull();expect(editSnippet(session,after,draft.selection.from,draft.selection.to,'ßa')?.session.source).toBe('import\n😀 ßa SSA\n');
});
it('combines independently resolved identifier edits and a single shared import',()=>{
 const source='😀 va\nva\n';
 const item={label:'value',additionalTextEdits:[{range:{start:{line:0,character:0},end:{line:0,character:0}},newText:'# import\n'}]};
 const first={item,from:5,to:5,prefixFrom:3},second={item,from:8,to:8,prefixFrom:6};
 const prepare=(captures:Parameters<typeof planCompletionGroup>[2])=>planCompletionGroup('hick:///a.py',{text:source,writable:true},captures);
 const result=prepare([first,second]);
 expect(result.plan.patches[0].after).toBe('# import\n😀 value\nvalue\n');
 expect(result.plan.patches[0].edits).toHaveLength(3);
 expect(result.carets).toEqual([17,23]);
 expect(()=>prepare([first,{...second,prefixFrom:7}])).toThrow('same identifier prefix');
 expect(()=>prepare([first,{...second,item:{...item,additionalTextEdits:[]}}])).toThrow('disagree');
 expect(()=>prepare([first,first])).toThrow('overlap');
});
it('keeps fields for a source-equal snippet group without a text patch',()=>{
 const source='va\nva\n',item={label:'value',insertTextFormat:2,insertText:'${1:va}$0'};
 const expansion={text:'va',fields:[
  {index:1,from:0,to:2,choices:[],id:0,parent:null},
  {index:0,from:2,to:2,choices:[],id:1,parent:null},
 ]};
 const draft=planCompletionGroup('hick:///a.py',{text:source,writable:true},[
  {item,from:2,to:2,prefixFrom:0,expansion},{item,from:5,to:5,prefixFrom:3,expansion},
 ],1);
 expect(draft.plan.patches).toEqual([]);
 expect(draft.parallel?.source).toBe(source);
 expect(draft.parallel?.primary).toBe(1);
 expect(draft.parallel?.peers.map(peer=>[peer.from,peer.selection.from,peer.selection.to])).toEqual([[0,0,2],[3,0,2]]);
});

it('prepares native punctuation and an import as one insert-range batch', () => {
  const text = '😀\nbook.pCents\n';
  const position = (character: number) => ({ line: 1, character });
  const item = {
    label: 'priceCents',
    textEdit: { insert: { start: position(5), end: position(7) }, replace: { start: position(5), end: position(12) }, newText: 'priceCents' },
    additionalTextEdits: [{ range: { start: { line: 0, character: 0 }, end: { line: 0, character: 0 } }, newText: 'import book\n' }],
  };
  expect(planDesktopCompletion('hick:///a.py', 'a.py', item, { text, writable: true }, 8, 10, undefined, true, '.')).toEqual({
    edits: [{ from: 0, to: 0, text: 'import book\n' }, { from: 8, to: 10, text: 'priceCents.' }],
    caret: 31, typed: '.',
  });
  expect(() => planDesktopCompletion('hick:///a.py', 'different.py', item, { text, writable: true }, 8, 10, undefined, true, '.')).toThrow();
  expect(() => planDesktopCompletion('hick:///a.py', 'a.py', item, { text, writable: false }, 8, 10, undefined, true, '.')).toThrow();
});

it('keeps punctuation already in a native completion and only retriggers after the caret passes it', () => {
  const text = 'book.ch(\n';
  const snapshot = { text, writable: true };
  expect(planDesktopCompletion('hick:///a.py', 'a.py', { label: 'checkout' }, snapshot, 5, 7, undefined, true, '(')).toEqual({
    edits: [{ from: 5, to: 7, text: 'checkout' }], caret: 13, typed: '',
  });
  expect(planDesktopCompletion('hick:///a.py', 'a.py', { label: 'checkout', insertText: 'checkout(' },
    { text: 'book.ch\n', writable: true }, 5, 7, undefined, true, '(')).toEqual({
    edits: [{ from: 5, to: 7, text: 'checkout(' }], caret: 14, typed: '(',
  });
});

it('passes flat mirrors and the first editable field to the native draft', () => {
  const item = { label: 'value', insertTextFormat: 2, insertText: 'value(${1:arg}, $1)$0' };
  const source = { text: 'va\n', writable: true };
  const expansion = {
    text: 'value(arg, arg)', selection: { from: 6, to: 9 }, fields: [
      { index: 1, from: 6, to: 9, id: 0, choices: [] },
      { index: 1, from: 11, to: 14, id: 1, choices: [] },
      { index: 0, from: 15, to: 15, id: 2, choices: [] },
    ],
  };
  const result = planDesktopCompletion('hick:///a.py', 'a.py', item, source, 0, 2, expansion, true);
  expect(result).toEqual({ edits: [{ from: 0, to: 2, text: 'value(arg, arg)' }], caret: 9, typed: '', fields: [
    { from: 6, to: 9, index: 1, id: 1, parent: 0 }, { from: 11, to: 14, index: 1, id: 2, parent: 0 },
    { from: 15, to: 15, index: 0, id: 3, parent: 0 },
  ] });
  // The call already opens before the selected field. The physical key
  // accepts the fields and does not insert a second parenthesis.
  expect(planDesktopCompletion('hick:///a.py', 'a.py', item, source, 0, 2, expansion, true, '(')).toEqual(result);
});

it('relays a nested completion from the second native mirror with its own exit', () => {
  const text = 'arg / arg\n';
  const context = desktopLinkedContext(JSON.stringify({ anchor: 6, active: 1, scopes: [], fields: [
    { from: 0, to: 3, index: 1, id: 1, parent: 0 }, { from: 6, to: 9, index: 1, id: 2, parent: 0 },
    { from: 9, to: 9, index: 0, id: 3, parent: 0 },
  ] }), text, 9)!;
  const result = planDesktopLinkedCompletion('hick:///a.py', 'a.py', { label: 'pair', insertTextFormat: 2 },
    { text, writable: true }, context.from, context, { text: 'pair(left)', fields: [
      { from: 5, to: 9, index: 1, id: 0, choices: [] }, { from: 10, to: 10, index: 0, id: 1, choices: [] },
    ] }, true);
  expect(result.edits).toEqual([{ from: 0, to: 3, text: 'pair(left)' }, { from: 6, to: 9, text: 'pair(left)' }]);
  expect([result.linked.anchor, result.caret]).toEqual([18,22]);
  const [scope] = result.linked.scopes;
  expect(result.fields.find(field => field.id === scope.exitId)).toMatchObject({ from: 23, to: 23, parent: 2, scopeExit: true });
});

it("applies a private completion only to its captured draft", () => {
  const uri = "hick-draft:///0123456789abcdef0123456789abcdef.md";
  const source = {text:"book.pC",writable:true};
  const range = {start:{line:0,character:5},end:{line:0,character:7}};
  const result = planCompletion(uri,{label:"priceCents",textEdit:{range,newText:"priceCents"}},source,5,7);
  expect(result.plan.patches).toEqual([{
    path:uri,before:"book.pC",after:"book.priceCents",edits:[{from:5,to:7,text:"priceCents"}],
  }]);
  expect(() => planWorkspaceEdit("Workspace edit",{changes:{[uri]:[{range,newText:"priceCents"}]}},new Map([[uri,source]])))
    .toThrow("Unsupported source identity");
});
