import { describe, expect, it } from "vitest";
import { EditorState } from "@codemirror/state";
import { CompletionContext } from "@codemirror/autocomplete";

import {
  completionSource,
  lspCompletion,
  originLabel,
  originMark,
  projectCompletion,
  wordBefore,
} from "./completion";

const contextAt = (doc: string, pos: number, explicit = false) =>
  new CompletionContext(EditorState.create({ doc }), pos, explicit);

describe("telling the two sources apart", () => {
  it("gives each origin its own mark", () => {
    // A list that mixed them silently would make the guesses look like facts.
    expect(originMark("lsp")).not.toBe(originMark("project"));
  });

  it("says what each one actually knows", () => {
    expect(originLabel("lsp")).toMatch(/in scope/i);
    expect(originLabel("project", false)).toMatch(/how often/i);
    expect(originLabel("project", true)).toMatch(/what you are writing/i);
  });

  it("does not claim semantics that did not happen", () => {
    // With no model installed the ranking is frequency, and the label says
    // frequency.
    expect(originLabel("project", false)).not.toMatch(/what you are writing/i);
  });

  it("sorts the authoritative answers first", () => {
    // When something IS in scope, burying it under a frequency count would
    // be a poor trade.
    const lsp = lspCompletion({ label: "x" });
    const project = projectCompletion({ text: "y", detail: "a.py:1", score: 9, semantic: false });
    expect((lsp.boost ?? 0) > (project.boost ?? 0)).toBe(true);
  });

  it("keeps callable parameter names visible without inserting the signature", () => {
    const method = lspCompletion({ label: "AddSingleton", kind: 2, labelDetails: { detail: "(Type serviceType)" } });
    const overload = lspCompletion({ label: "AddSingleton", kind: 2, labelDetails: { detail: "(TService instance)" } });
    expect(method.displayLabel).toBe("AddSingleton(Type serviceType)");
    expect(method.apply).toBe("AddSingleton");
    expect(method.detail).not.toBe(overload.detail);
    expect(method.type).toBe("method");
    expect(lspCompletion({label:"Count",kind:5}).type).toBe("property");
    expect(lspCompletion({label:"Unknown",kind:2}).detail).toContain("Parameters unavailable");
  });

  it("puts them in named sections", () => {
    expect(lspCompletion({ label: "x" }).section).toMatchObject({ name: "In scope", rank: 0 });
    expect(
      projectCompletion({ text: "y", detail: "", score: 1, semantic: false }).section,
    ).toMatchObject({ name: "This project", rank: 1 });
  });
});

describe("when the popup opens at all", () => {
  it("waits for a word rather than firing on every keystroke", () => {
    expect(wordBefore(contextAt("x = ", 4))).toBeNull();
  });

  it("completes from nothing when it was asked for explicitly", () => {
    // Ctrl-Space means "show me now", which is a different question.
    expect(wordBefore(contextAt("x = ", 4, true))).toEqual({from:4,text:""});
    expect(wordBefore(contextAt("x = tot", 7, true))?.text).toBe("tot");
  });

  it("finds the word the caret is inside", () => {
    const word = wordBefore(contextAt("total_uni", 9));
    expect(word).toEqual({ from: 0, text: "total_uni" });
  });
});

describe("the combined list", () => {
  const suggest = (text: string) => ({ text, detail: "a.py:1", score: 1, semantic: false });

  it("shows both sources", async () => {
    const source = completionSource({
      project: async () => [suggest("total_units"), suggest("total_revenue")],
    });
    const result = await source(contextAt("tot", 3));
    expect(result?.options.map((o) => o.label)).toEqual(["total_units", "total_revenue"]);
  });

  it("does not show one name twice when both sources have it", async () => {
    // Showing it twice would say the two disagree, when they agree.
    const source = completionSource({
      lsp: {
        client: { completion: async () => [{ label: "total_units" }] } as never,
        uri: "file:///x",
        positionAt: () => ({ line: 0, character: 0 }),
      },
      project: async () => [suggest("total_units"), suggest("total_revenue")],
    });
    const result = await source(contextAt("tot", 3));
    expect(result?.options.map((o) => o.label)).toEqual(["total_units", "total_revenue"]);
  });

  it("keeps the project's answers when the language server fails", async () => {
    // A server mid-index must not stop the project's own answers appearing.
    const source = completionSource({
      lsp: {
        client: { completion: async () => { throw new Error("not ready"); } } as never,
        uri: "file:///x",
        positionAt: () => ({ line: 0, character: 0 }),
      },
      project: async () => [suggest("total_units")],
    });
    const result = await source(contextAt("tot", 3));
    expect(result?.options.map((o) => o.label)).toEqual(["total_units"]);
  });

  it("keeps the language server's answers when the project index fails", async () => {
    const source = completionSource({
      lsp: {
        client: { completion: async () => [{ label: "typed_thing" }] } as never,
        uri: "file:///x",
        positionAt: () => ({ line: 0, character: 0 }),
      },
      project: async () => {
        throw new Error("indexing");
      },
    });
    const result = await source(contextAt("ty", 2));
    expect(result?.options.map((o) => o.label)).toEqual(["typed_thing"]);
  });

  it("answers nothing rather than an empty popup", async () => {
    const source = completionSource({ project: async () => [] });
    expect(await source(contextAt("tot", 3))).toBeNull();
  });

  it("stays open while the word is still being typed", async () => {
    const source = completionSource({ project: async () => [suggest("total_units")] });
    const result = await source(contextAt("tot", 3));
    expect("total".match(result!.validFor as RegExp)).toBeTruthy();
  });
});

describe('source-bound Unicode and provider trigger contexts',()=>{
 it('finds Unicode and combining identifiers with UTF16 source ranges',()=>{expect(wordBefore(contextAt('λ值',2,true))).toEqual({from:0,text:'λ值'});expect(wordBefore(contextAt('𐐨e\u0301',4,true))).toEqual({from:0,text:'𐐨e\u0301'});expect(wordBefore(contextAt('object.',7,true))).toEqual({from:7,text:''});expect(wordBefore(contextAt('',0,true))).toEqual({from:0,text:''});expect(wordBefore(contextAt('😀',1,true))).toBeNull();});
 it('does not return the tail of a truncated long identifier as a replacement range',()=>{expect(wordBefore(contextAt('a'.repeat(500),500,true))).toBeNull();});
 it('queries at an empty explicit cursor with standard invoked context',async()=>{const calls:unknown[][]=[];const client={completion:async(...args:unknown[])=>{calls.push(args);return[{label:'available'}]},serverCapabilities:null} as never;const result=await completionSource({lsp:{client,uri:'hick:///a.ts',positionAt:()=>({line:0,character:0})}})(contextAt('',0,true));expect(result?.from).toBe(0);expect(result?.options[0].label).toBe('available');expect(calls).toEqual([['hick:///a.ts',{line:0,character:0},{triggerKind:1}]]);});
 it('uses only the producing provider advertised trigger characters',async()=>{const calls:unknown[][]=[];const client={completion:async(...args:unknown[])=>{calls.push(args);return[{label:'member'}]},serverCapabilities:{completionProvider:{triggerCharacters:['.']}}} as never;const source=completionSource({lsp:{client,uri:'hick:///a.ts',positionAt:(offset)=>({line:0,character:offset})}});expect((await source(contextAt('obj.',4)))?.from).toBe(4);expect(calls[0]).toEqual(['hick:///a.ts',{line:0,character:4},{triggerKind:2,triggerCharacter:'.'}]);expect(await source(contextAt('obj:',4))).toBeNull();expect(calls).toHaveLength(1);});
 it('can filter after a sigil when the edit excludes it', async () => {
  const client = { serverCapabilities: { completionProvider: { triggerCharacters: ['$'] } },
   completion: async (_: string, end: { line: number; character: number }) => [
    { label: 'accent', textEdit: { newText: 'accent', range: { start: { line: 0, character: 1 }, end } } },
    { label: 'active', textEdit: { newText: 'active', range: { start: { line: 0, character: 0 }, end } } },
   ],
  } as never;
  const source = completionSource({
   lsp: { client, uri: 'hick:///style.scss', positionAt: character => ({ line: 0, character }) },
   lspItem: item => ({ label: item.label }),
  });
  expect((await source(contextAt('$', 1)))?.options.map(item => item.label)).toEqual(['accent']);
  expect((await source(contextAt('$ac', 3)))?.options.map(item => item.label)).toEqual(['accent']);
 });
 it('retains the captured trigger while capability data changes and drops retired contexts',async()=>{let release!:(items:{label:string}[])=>void;const calls:unknown[][]=[];const capabilities={completionProvider:{triggerCharacters:['.']}};const client={completion:(...args:unknown[])=>{calls.push(args);return new Promise<{label:string}[]>(resolve=>{release=resolve})},get serverCapabilities(){return capabilities}} as never;const context=contextAt('obj.',4),pending=completionSource({lsp:{client,uri:'hick:///a.ts',positionAt:()=>({line:0,character:4})}})(context);capabilities.completionProvider.triggerCharacters=[':'];Object.defineProperty(context,'aborted',{value:true});release([{label:'retired'}]);expect(await pending).toBeNull();expect(calls[0][2]).toEqual({triggerKind:2,triggerCharacter:'.'});});
});
