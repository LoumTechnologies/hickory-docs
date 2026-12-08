<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/components/ComparisonEditor.tsx

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-2884182333a4"></a>
## `apps/web/src/components/ComparisonEditor.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Captured reading surfaces share owned native actions](../../../../../contract.md), [Patch layout exposes endpoint breakpoints](../../../../../../../literate-projects/patch-layout-breakpoints/contract.md).

<a id="f-2884182333a4-CodeEditor"></a>
### `CodeEditor`

Comparison panes keep the draft's authored bytes in the same history as
keyboard edits. CodeMirror uses normalized offsets for selection and language
commands. The owner receives the original line endings, including endings
inserted by paste. When the owner echoes an edit back, the pane can keep the
same selection and undo history because the authored text already matches.
Switching to a different source creates a fresh editor for that source.

Both comparison panes retain local folding and language-aware input. An
editable patch side may attach a private language session for its exact
draft. The bridge supplies literal code to the provider through a fenced
projection. Map the returned positions to that side before constructing an
edit and keep the source owner current through acceptance. The completion
transaction enters the same history and guarded regeneration path as typing.

<storycode:copy id="f-2884182333a4-CodeEditor">
import { ComparisonControls } from "./ComparisonControls";
import { useComparisonDraftActions } from "./useComparisonDraftActions";
import { useEditorActions } from "../editor/uiEditorActions";
import { isDebuggable } from "../debug/languages";
import { DebugLaunchRail, DebugLaunchAction } from "../debug/DebugRail";
import { RightRail } from "../editor/RightRail";
import { useEffect, useMemo, useRef, useState, type ReactNode } from "react";
import { EditorState, Compartment, Transaction } from "@codemirror/state";
import { EditorView, drawSelection, keymap, rectangularSelection } from "@codemirror/view";
import { closeCompletion } from "@codemirror/autocomplete";
import { defaultKeymap, history, historyKeymap } from "@codemirror/commands";
import { codeFolding, foldKeymap, indentOnInput } from "@codemirror/language";
import { sourceDelimiterPairs } from "../simple/SmartEnter";
import { authoredInsert, authoredOffset, authoredReplacement, authoredSource, editorOffset, sourceText } from "../simple/SourceText";
import { languageExtensions, languageFromPath } from "../editor/languages";
import { completionSource, completionSources, completions } from "../lsp/completion";
import { caretLanguageAnnotations } from "../lsp/cmLspFeatures";
import { useWorkspaceLsp } from "../lsp/useLsp";
import { utf16ToPosition, type LspPosition, type LspRange } from "../lsp/positions";
import { LspRequestError, type CompletionItem } from "../lsp/client";
import { sourceChangeOffset } from "../simple/ChangePlan";
import { sourceCompletion } from "../simple/SourceCompletion";
import { resolveSnippetCompletion } from "../simple/SnippetContext";
import { supportedSnippetTransformPrograms } from "../simple/SnippetTransform";
import { readSourceEditorIntent, sourceSnippets } from "../simple/SourceSnippets";
import { comparisonField, setComparison, type ComparisonState } from "../editor/comparison";
import { editorChrome } from "../editor/chrome";
import { canEdit, comparisonDiff, editComparison, type ComparisonModel, type ComparisonSource } from "../lib/projectComparison";
import { ComparisonTools } from "./ComparisonTools";
import { DiffView } from "./DiffView";
import { MarginActions } from "./MarginActions";

type PatchLanguageOwner = { current: () => boolean; notice: (message: string) => void };

function patchFence(source: string, language: string) {
  const delimiters = ["`", "~"].map(marker => {
    const runs = source.match(new RegExp(marker + "{3,}", "g")) ?? [];
    return marker.repeat(runs.reduce((length, run) => Math.max(length, run.length + 1), 3));
  });
  const delimiter = delimiters[0].length <= delimiters[1].length ? delimiters[0] : delimiters[1];
  const prefix = delimiter + language + "\n";
  return { prefix, text: prefix + source + (source.endsWith("\n") ? "" : "\n") + delimiter + "\n" };
}

function patchCompletionItem(item: CompletionItem): CompletionItem {
  const map = (range: LspRange) => {
    const start = patchPosition(range.start), end = patchPosition(range.end);
    return { start, end };
  };
  const edit = item.textEdit as { range?: LspRange; insert?: LspRange; replace?: LspRange } | undefined;
  const additional = item.additionalTextEdits as { range: LspRange; newText: string }[] | undefined;
  return {
    ...item,
    ...(edit && { textEdit: { ...edit, ...(edit.range && { range: map(edit.range) }),
      ...(edit.insert && { insert: map(edit.insert) }), ...(edit.replace && { replace: map(edit.replace) }) } }),
    ...(additional && { additionalTextEdits: additional.map(row => ({ ...row, range: map(row.range) })) }),
  };
}

function patchPosition(position: LspPosition): LspPosition {
  if (!Number.isSafeInteger(position?.line) || position.line < 1) {
    throw new Error("The provider edit crosses the patch source boundary.");
  }
  return { line: position.line - 1, character: position.character };
}

function usePatchLanguage(view: EditorView | null, path: string, id: string, source: string, compartment: Compartment, owner?: PatchLanguageOwner) {
  const language = owner ? languageFromPath(path) : null;
  const uri = useMemo(() => "hick-draft:///" + crypto.randomUUID().replaceAll("-", "") + ".md", [path, id]);
  const projection = useMemo(() => language ? patchFence(source, language) : null, [source, language]);
  const session = useWorkspaceLsp("", projection?.text ?? "", language ? uri : undefined);
  const admission = useRef({ owner, source });
  admission.current = { owner, source };
  useEffect(() => {
    const client = session.client;
    if (!view || !client || !session.ready || !language) return;
    let mounted = true;
    const writable = () => mounted && admission.current.owner?.current() === true &&
      !view.state.readOnly && view.state.facet(EditorView.editable);
    const notice = (message: string) => admission.current.owner?.notice(message);
    const positionAt = (at: number, state: EditorState) => {
      const text = authoredSource(state);
      if (!writable()) return null;
      const position = utf16ToPosition(text, authoredOffset(state, at));
      return { line: position.line + 1, character: position.character };
    };
    view.dispatch({ effects: compartment.reconfigure([
      ...caretLanguageAnnotations({ client, uri,
        positionAt: (at, editor) => positionAt(at, editor.state),
        offsetAt(position, editor) {
          if (!writable()) return null;
          try { return editorOffset(editor.state, sourceChangeOffset(authoredSource(editor.state), patchPosition(position))); }
          catch { return null; }
        },
      }),
      completionSources.of(completionSource({
        lsp: { client, uri, transformPrograms: supportedSnippetTransformPrograms,
          positionAt: (at, state) => authoredSource(state) === admission.current.source ? positionAt(at, state) : null,
          async read(context, request) {
            try { return await request(); }
            catch (error) {
              if (!(error instanceof LspRequestError) || error.code !== -32602 ||
                  error.message !== "Source or ownership changed. Request provider information again.") throw error;
              // Automatic regeneration can retire a provider read while this
              // comparison side keeps the exact draft. Query that draft again.
              for (const delay of [100, 250]) {
                await new Promise(resolve => setTimeout(resolve, delay));
                if (context.aborted || view.state.doc !== context.state.doc ||
                    !view.state.selection.eq(context.state.selection)) return [];
                if (writable()) return await request();
              }
              return [];
            }
          },
        },
        lspItem(item, context) {
          const state = context.state;
          const text = authoredSource(state);
          const captured = patchFence(text, language);
          const intent = readSourceEditorIntent(state);
          const current = () => writable() && view.dom.isConnected && !view.composing &&
            view.state.doc === state.doc && view.state.selection.eq(state.selection) &&
            readSourceEditorIntent(view.state) === intent && admission.current.source === text;
          return sourceCompletion(item, context, { uri, current, writable, notice,
            resolve: async original => patchCompletionItem(await resolveSnippetCompletion(original, {
              source: captured.text,
              from: captured.prefix.length + authoredOffset(state, state.selection.main.from),
              to: captured.prefix.length + authoredOffset(state, state.selection.main.to),
              current,
              request: async value => await client.request("completionItem/resolve", {
                ...value, textDocument: { uri },
              }) as CompletionItem,
            })),
          });
        },
      })),
    ]) });
    return () => {
      mounted = false;
      view.dispatch({ effects: compartment.reconfigure([]) });
    };
  }, [view, language, session.client, session.ready, uri, compartment]);
}

export function CodeEditor({ path, item, base, presentation, editable, onChange, compact, patchLanguage }: {
  path: string; item: ComparisonSource; base?: string; presentation?: ComparisonState["presentation"]; editable: boolean; onChange: (source: string, assisted?: boolean) => void; compact?: boolean; patchLanguage?: PatchLanguageOwner;
}) {
  const { id, label, text: source } = item;
  const [mounted,setMounted] = useState<EditorView|null>(null);
  const host = useRef<HTMLDivElement>(null), view = useRef<EditorView | null>(null);
  const languageOwner = useRef(patchLanguage);
  languageOwner.current = patchLanguage;
  const languageSession = useMemo(() => new Compartment(), []);
  usePatchLanguage(mounted, path, id, source, languageSession, editable ? patchLanguage : undefined);
  useEditorActions(mounted, `comparison:${item.id}:${path}`);
  useComparisonDraftActions(mounted, editable, JSON.stringify({ id: item.id, path, kind: item.kind, target: item.target, code_uri: item.codeUri }));
  const changed = useRef(onChange); changed.current = onChange;
  const access = useRef(new Compartment());
  const synchronizing = useRef(false);
  useEffect(() => {
    const language = languageFromPath(path);
    const editor = new EditorView({ parent: host.current!, state: EditorState.create({ doc: source, extensions: [
      editorChrome("code"), sourceText(source), history(), drawSelection(),
      EditorState.allowMultipleSelections.of(true), rectangularSelection(),
      codeFolding(), indentOnInput(), sourceDelimiterPairs(() => path),
      sourceSnippets({
        writable: () => languageOwner.current?.current() === true,
        notice: message => languageOwner.current?.notice(message),
      }),
      keymap.of([...defaultKeymap, ...historyKeymap, ...foldKeymap]),
      ...(language ? languageExtensions(language) : []), comparisonField, completions({ closeOnBlur: !patchLanguage }), languageSession.of([]),
      access.current.of([EditorState.readOnly.of(!editable), EditorView.editable.of(editable)]),
      EditorView.contentAttributes.of({ "aria-label": label }),
      EditorView.domEventHandlers({
        blur(_event, editor) {
          if (!languageOwner.current) return false;
          queueMicrotask(() => {
            const popup = editor.dom.querySelector(".cm-tooltip-autocomplete");
            if (editor.dom.isConnected && !editor.hasFocus && !popup?.contains(editor.root.activeElement)) {
              closeCompletion(editor);
            }
          });
          return false;
        },
        paste(event, editor) {
          const text = event.clipboardData?.getData("text/plain");
          if (!text || editor.state.readOnly || editor.composing || editor.compositionStarted) return false;
          event.preventDefault();
          editor.dispatch(authoredInsert(editor.state, text));
          return true;
        },
      }),
      EditorView.updateListener.of(update => {
        if (synchronizing.current) return;
        const text = authoredSource(update.state);
        if (text === authoredSource(update.startState)) return;
        changed.current(text, update.transactions.some(transaction =>
          transaction.isUserEvent("input.uiAgentSource") || transaction.isUserEvent("input.uiAgentRestore")));
      }),
    ] }) });
    view.current = editor; setMounted(editor);
    return () => { editor.destroy(); view.current = null; };
  }, [id, path, label, languageSession]);
  useEffect(() => {
    const editor = view.current; if (!editor) return;
    synchronizing.current = true;
    try {
      const replacement = authoredSource(editor.state) === source ? {} : {
        ...authoredReplacement(editor.state, source),
        annotations: Transaction.addToHistory.of(false),
      };
      editor.dispatch(replacement, {
        effects: [access.current.reconfigure([EditorState.readOnly.of(!editable), EditorView.editable.of(editable)]),
          setComparison.of({ base: base ?? null, editable, presentation })],
      });
    } finally { synchronizing.current = false; }
  }, [id, path, label, source, base, editable, presentation]);
  useEffect(() => {
    if (!mounted || !item.location) return;
    const line = mounted.state.doc.line(Math.min(item.location.line + 1, mounted.state.doc.lines));
    mounted.dispatch({selection:{anchor:Math.min(line.to, line.from + item.location.character)},scrollIntoView:true});
    mounted.focus();
  }, [mounted, item.location]);
  return <section className="comparison-side">{!compact && <h3>{label} · {editable ? "editable draft" : "read-only"}</h3>}<div className="comparison-code with-right-rail"><div className="editor-cm-host" ref={host} /><RightRail view={mounted} /><DebugLaunchRail view={mounted} /></div>{item.project ? <ComparisonTools path={path} source={item} view={mounted} /> : isDebuggable(languageFromPath(path), path) && item.kind === "authored" && <DebugLaunchAction view={mounted} label={`Debug ${path}`} onStart={() => {}} disabled disabledReason="Save or apply this draft before debugging its project." />}</section>;
}

</storycode:copy>
<a id="f-2884182333a4-ComparisonEditor"></a>
### `ComparisonEditor`

One N-source model; two chosen endpoints, with independent storage and evidence.

<storycode:copy id="f-2884182333a4-ComparisonEditor">
/** One N-source model; two chosen endpoints, with independent storage and evidence. */
export function ComparisonEditor({ path, model, onChange, allowFork = false, compact = false, options, patchLanguage }: {
  path: string; model: ComparisonModel; onChange?: (model: ComparisonModel, assisted?: boolean) => void; allowFork?: boolean; compact?: boolean; options?: ReactNode; patchLanguage?: PatchLanguageOwner;
}) {
  const [layout, setLayout] = useState("side-by-side");
  const old = model.sources.find(s => s.id === model.old)!, next = model.sources.find(s => s.id === model.new)!;
  const change = (side: "old" | "new", text: string, assisted?: boolean) => onChange?.(editComparison(model, side, text), assisted);
  const controls = <ComparisonControls path={path} model={model} layout={layout} setLayout={setLayout} onChange={onChange} allowFork={allowFork} compact={compact} options={options} />;
  return <section className={`comparison-editor${compact ? " comparison-editor--compact" : ""}`} aria-label={`Comparison of ${path}`}>
    {compact ? <MarginActions label="Patch options" glyph="⋯">{controls}</MarginActions> : <header className="doc-tab-toolbar">{controls}</header>}
    {layout === "patch" ? <ComparisonTools path={old.path ?? path} source={old} view={null}>{oldDebug =>
      <ComparisonTools path={next.path ?? path} source={next} view={null}>{newDebug =>
        <DiffView path={path} diff={comparisonDiff(path, old.text, next.text)} binary={false} staged={false} label="Local transition"
          gutter={(side, line) => {
            const debug = side === "old" ? oldDebug : newDebug;
            if (!debug) return null;
            const held = debug.breakpoints.find(bp => bp.line === line);
            return <button type="button" className="diff-breakpoint" aria-label={`${held ? "Remove" : "Set"} breakpoint on ${side} line ${line + 1}`}
              aria-pressed={!!held} data-tip={held?.message ?? `${side === "old" ? old.label : next.label} · line ${line + 1}`}
              onClick={() => debug.toggleBreakpoint(line)}>{held ? "●" : "○"}</button>;
          }} />
      }</ComparisonTools>
    }</ComparisonTools>
      : <div className={`comparison-panes comparison-panes--${layout}`}>
        {(layout === "side-by-side" || canEdit(model, "old")) && <CodeEditor path={old.path ?? path} item={old} compact={compact} patchLanguage={patchLanguage} base={layout === "side-by-side" ? next.text : undefined} presentation="old"
          editable={!!onChange && canEdit(model, "old")} onChange={(text, assisted) => change("old", text, assisted)} />}
        <CodeEditor path={next.path ?? path} item={next} compact={compact} patchLanguage={patchLanguage} base={old.text} presentation={layout === "side-by-side" ? "new" : "inline"}
          editable={!!onChange && canEdit(model, "new")} onChange={(text, assisted) => change("new", text, assisted)} />
      </div>}
  </section>;
}
</storycode:copy>

### Assemble `apps/web/src/components/ComparisonEditor.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/components/ComparisonEditor.tsx"><storycode:paste select="#f-2884182333a4-CodeEditor"/><storycode:paste select="#f-2884182333a4-ComparisonEditor"/></storycode:file>

</storycode:doc>
