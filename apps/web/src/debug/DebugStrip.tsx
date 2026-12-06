import { useUiCommands, useUiRevision } from "../lib/uiActionBridge";
import { useUiReading } from "../lib/uiReading";
import type { UiOutcome } from "../lib/uiActions";
import { ObservationReading } from "./ObservationReading";
import {AdapterSourcePanel} from "./AdapterSourcePanel";
import { MoreActions } from "../components/MoreActions";
// The debugger's chrome, dissolved into the block it debugs.
//
// Controls follow the paused line in the right gutter. The editor
// carries almost everything (gutter, paused line, inline values, watches,
// inline eval); this strip is only the verbs, the stack as a combo box, and
// the words for what is happening: starting, running, finished, or why a
// session failed to start.
//
// Every control is gated on what the ADAPTER said it can do. A button that is
// present and silently does nothing is worse than one that is absent, and the
// two backwards controls are the sharp case: most adapters have exactly one.

import { DebugGutterControls, debugViewFocused } from "./DebugRail";
import type { EditorView } from "@codemirror/view";
import { PaneHeaderContent } from "../shell/PaneHeader";
import { bindingOf, formatBinding, isAction } from "../lib/keymap";
import { functionBreakpointName, type FunctionBreakpoint } from "./client";
import { useEffect, useId, useRef, useState, type ReactNode } from "react";
import type { TranscriptEvent } from "../api/types";
import { WatchingTerminal } from "../terminal/WatchingTerminal";
import type { DebugCapabilities, Frame, Step, Variable } from "./client";
import { backwardsControl } from "./client";
import type { Watch } from "./useDebugger";

/**
 * The combo box's line for one frame: who, and where it will return to.
 *
 * A frame in another file of the folder is named by that file and line —
 * it is one the app can open — and only a frame outside the folder (the
 * standard library, an installed package) is "external".
 */
export function frameLabel(frame: Frame): string {
  if (frame.in_document && frame.line !== null && frame.line !== undefined) {
    return `${frame.name} — line ${frame.line + 1}`;
  }
  const inFolder = !!frame.source && !/^([A-Za-z]:)?[\\/]/.test(frame.source);
  if (inFolder && typeof frame.source_line === "number") {
    return `${frame.name} — ${frame.source}:${frame.source_line + 1}`;
  }
  return `${frame.name} — external`;
}

/**
 * The step a function key asks for, or null when the key is not ours.
 *
 * The keys the old panel's tooltips promised and nothing bound: F5 continue,
 * F10 over, F11 in, Shift-F11 out. The caller guards WHEN these apply — only
 * while paused, never with a modifier held (Ctrl-F5 stays the browser's hard
 * reload), never on an event something else already handled.
 */
export function stepForKey(key: string, shift: boolean): Step | null {
  if (key === "F10" && !shift) return "over";
  if (key === "F11") return shift ? "out" : "in";
  return null;
}

/** Whether the function keys should act at all right now. */
export function debugKeysActive(status: DebugStripProps["status"]): boolean {
  // Only while paused: that is the only time a step means anything, and it
  // keeps F5 as the browser's own reload whenever no program is stopped.
  return status === "paused";
}

// Missing catalogue adapters are a prerequisite of Debug. Share downloads and
// resume only the request whose setup is still on screen.
const installations = new Map<string, Promise<void>>();
const setupEditors = new WeakMap<object, string>();
function setupEditorId(view?: EditorView | null) { if (!view) return null; let id = setupEditors.get(view); if (!id) { id = crypto.randomUUID(); setupEditors.set(view, id); } return id; }
function MissingTool({ offer, detail, onInstall, onReady, attempted, sourceIdentity }: {
  offer: { kind: string; language: string };
  detail: string | null;
  onInstall?: (offer: { kind: string; language: string }) => Promise<void>;
  onReady: () => void;
  attempted: Set<string>;
  sourceIdentity: () => string;
}) {
  const parent = `debugger-setup:${useId()}`;
  const [busy, setBusy] = useState(true);
  const [failed, setFailed] = useState<string | null>(null);
  const callbacks = useRef({ onInstall, onReady });
  callbacks.current = { onInstall, onReady };
  const active = useRef(false);
  const attempt = useRef(0);
  const inFlight = useRef(false);
  const currentOffer = useRef(offer); currentOffer.current = offer;
  const currentSource = useRef(sourceIdentity); currentSource.current = sourceIdentity;
  const run = async (signal?: AbortSignal): Promise<UiOutcome> => {
    if (inFlight.current || signal?.aborted) return { status: "unavailable", reason: "Debugger setup is already pending or this request was cancelled" };
    const install = callbacks.current.onInstall;
    if (!install) { setBusy(false); return { status: "unavailable", reason: "This debugger has no automatic installation handler" }; }
    const capturedSource = currentSource.current();
    const id = ++attempt.current;
    inFlight.current = true; setBusy(true); setFailed(null);
    const key = `${offer.kind}:${offer.language}`;
    let pending = installations.get(key);
    if (!pending) {
      pending = Promise.resolve().then(() => install(offer));
      installations.set(key, pending);
      const remove = () => { if (installations.get(key) === pending) installations.delete(key); };
      void pending.then(remove, remove);
    }
    try {
      await pending;
      if (!active.current || attempt.current !== id || signal?.aborted || currentSource.current() !== capturedSource) {
        const reason = "Installation may have completed, but its source/setup owner was dismissed, changed or cancelled; no debugger restart was requested";
        if (active.current && attempt.current === id) setFailed(reason);
        return { status: "unavailable", reason };
      }
      callbacks.current.onReady();
      return { status: "completed", value: { installation_completed: true, debugger_restart_requested: true, running_debuggee: "not established" } };
    } catch (cause) {
      const reason = cause instanceof Error ? cause.message : String(cause);
      if (active.current && attempt.current === id) setFailed(reason);
      return { status: "unavailable", reason };
    } finally {
      if (attempt.current === id) { inFlight.current = false; if (active.current) setBusy(false); }
    }
  };
  useEffect(() => {
    active.current = true;
    const key = `${offer.kind}:${offer.language}`;
    if (attempted.has(key) && !installations.has(key)) {
      setBusy(false);
      setFailed("The debugger is still unavailable. Retry installation to try again.");
    } else {
      attempted.add(key);
      void run();
    }
    return () => { active.current = false; attempt.current++; inFlight.current = false; };
  }, [offer.kind, offer.language]);
  const revision = useUiRevision(() => [offer.kind, offer.language, detail, currentSource.current(), busy, failed, attempt.current, active.current, inFlight.current]);
  useUiReading("debugger setup", { offer, detail, busy, error: failed, attempt: attempt.current, available: !!onInstall, scope: "Installation status; automatic restart is a request, not a running-session witness" });
  const invoke = useUiCommands(failed ? [{ key: parent, command: {
    label: `Retry ${offer.language} debugger installation`, parent, subject: parent, parameters: {}, prerequisites: ["Current failed debugger setup; existing host installer and configured execution policy apply"],
    read: () => ({ revision: revision(), enabled: active.current && !!callbacks.current.onInstall && !busy && !inFlight.current }),
    execute: async (_args, _actor, signal) => run(signal),
  } }] : []);
  const retry = () => { const captured = currentOffer.current; void invoke(parent).catch(cause => { if (active.current && currentOffer.current === captured) setFailed(cause instanceof Error ? cause.message : String(cause)); }); };
  const pretty = offer.language.charAt(0).toUpperCase() + offer.language.slice(1);
  return <span className="debug-strip__missing" role={failed ? "alert" : "status"}>
    <span data-tip={detail ?? undefined}>{busy ? `Installing ${pretty} debugger…` : failed ? `${pretty} debugger installation failed.` : `No ${pretty} debugger on this machine.`}</span>
    {failed && <><span className="debug-strip__error">{failed}</span>
      <button type="button" className="btn debug-strip__install" disabled={busy} title={busy ? "An operation is already in progress." : undefined} onClick={retry}>Retry installation</button></>}
  </span>;
}

/**
 * One control: a glyph to press, a name for a screen reader, a sentence on
 * hover. The sentence says what the button DOES rather than repeating its
 * name — "Step over" twice helps nobody.
 */
function IconButton({
  glyph,
  label,
  hint,
  disabled,
  onClick,
  className,
}: {
  glyph: string;
  label: string;
  hint: string;
  disabled?: boolean;
  onClick: () => void;
  className?: string;
}) {
  return (
    <button
      type="button"
      className={`debug-icon${className ? ` ${className}` : ""}`}
      aria-label={label}
      data-tip={disabled ? "Wait for the debugger thread selection to finish." : `${label} — ${hint}`}
      disabled={disabled}
      onClick={onClick}
    >
      <span aria-hidden="true">{glyph}</span>
    </button>
  );
}

export interface DebugStripProps {
  adapterSource?:import("./AdapterSourceReading").AdapterSourceReading;
  readAdapterSource?:(id?:number)=>void;
  readingChanged?: boolean;
  reading?: import("./observations").ObservationReading | null;
  locationActions?: ReactNode;
  editorView?: EditorView | null;
  /** Zero-based line in the displayed editor. */
  pausedLine?: number | null;
  status: "idle" | "starting" | "paused" | "running" | "unconfirmed" | "stopping" | "finished" | "failed";
  /** Which generated file this session is running. */
  program?: string | null;
  launchTarget?: string | null;
  message: string | null;
  /** A tool this machine can fetch, when that is why the session failed. */
  offerInstall?: { kind: string; language: string } | null;
  /** Install the missing adapter. The strip restarts only while still mounted. */
  onInstall?: (offer: { kind: string; language: string }) => Promise<void>;
  capabilities: DebugCapabilities | null;
  frames: Frame[];
  variables?:Variable[];
  query?: (expression: string) => Promise<string | null>;
  completeExpression?: import("./useDebugger").DebugSession["completeExpression"];
  editVariable?: (id: string, value: string) => void;
  setExpression?: (expression: string, value: string) => void;
  variableEditPending?: boolean;
  variableRoots?:import('./DebugValueTree').DebugValueNode[];
  valueNode?:(id:string)=>import('./DebugValueTree').DebugValueNode|null;
  valueHistory?:string[];valueNotice?:string|null;
  expandValue?:(id:string)=>void;collapseValue?:(id:string)=>void;closeValues?:()=>void;
  refreshState?:()=>void;positionSourceBound?:boolean;
  sourceTest?:import('../simple/TestSources').SourceTestDebugProcess|null;
  sourceTestIntent?:import('../simple/TestSources').PreparedSourceTestDebug|null;
  releaseSourceTest?:()=>void;
  launchNotices?:string[];
  breakpointNotice?:string|null;
  breakpointIntentions?:{source:string;marks:import('./client').DebugBreakpoint[];namespace:string|null;hash?:string|null;historical?:boolean}[];
  functionBreakpoints?: import("./useDebugger").FunctionBreakpointControl;
  smartStep?: import("./useDebugger").SmartStepControl;
  disassembly?: import("./useDebugger").DisassemblyControl;
  exceptionInfo?: import("./useDebugger").ExceptionControl;
  modules?: import("./useDebugger").ModuleControl;
  onRunTo?:(line:number,force?:boolean)=>void;onJumpTo?:(line:number)=>void;
  threads?:import("./client").DebugThread[];
  selectedThread?:number|null;
  threadStop?:number|null;
  threadPending?:boolean;
  threadSelecting?:boolean;
  threadMessage?:string|null;
  frameVariablesPending?:boolean;
  frameVariablesMessage?:string|null;
  stackMessage?:string|null;
  historicalFrames?:Frame[];
  observationScope?:import("./observations").ObservationScope|null;
  readThreads?():void;
  selectThread?(id:number):void;
  selectedFrame: number | null;
  watches: Watch[];
  /** The program's exit code once it finished, when the adapter said. */
  exitCode?: number | null;
  /**
   * The build that ran before there was a program to launch, when one did.
   *
   * Empty for every language whose generated file IS the program. Shown as a
   * terminal rather than summarised by a spinner: a build that fails says
   * why in its own output — MSBuild's errors, the missing package, the
   * syntax error on line 12 — and `Building…` throws all of that away and
   * replaces it with the one fact the person already knew.
   */
  buildOutput?: TranscriptEvent[];
  onSelectFrame: (id: number) => void;
  onStep: (how: Step) => void;
  /** Move the instruction pointer to the caret's line, where supported. */
  onJumpHere: () => void;
  /** Start a new session over the same file — the re-run after "finished". */
  onStart?: () => void;
  onStop: () => void;
  onRestart?: () => void;
  breakpointMute?: { muted: boolean; pending: boolean; toggle: () => void };
  onPause?: () => void;
  pausePending?: boolean;
  /** Ask the person for an expression to watch (the strip's "+ watch"). */
  onAddWatch: () => void;
  /** The adapter's exception filters that are switched on, by id. */
  exceptionFilters: string[];
  exceptionFiltersPending?: boolean;
  exceptionConditions?: import("./useDebugger").ExceptionConditions;
  exceptionFilterFailure?: string | null;
  onToggleExceptionFilter: (id: string) => void;
  onRemoveWatch: (expression: string) => void;
}

const STATUS_WORD: Record<DebugStripProps["status"], string> = {
  idle: "",
  starting: "starting…",
  running: "running…",
  unconfirmed:"unconfirmed · stop observation unavailable",
  stopping:"stopping…",
  paused: "paused",
  finished: "finished",
  failed: "failed",
};

/**
 * The status word, with the exit info a finished program earned. The session
 * behind it is already gone — reaped server-side the moment the program ended
 * — so this line and the local breakpoints are all that remains of it.
 */
export function statusWord(status: DebugStripProps["status"], exitCode?: number | null): string {
  if (status !== "finished") return STATUS_WORD[status];
  return exitCode === null || exitCode === undefined
    ? "finished"
    : `finished — exit code ${exitCode}`;
}

function DebugValueRow({node,read,expand,collapse,edit,pending}:{edit?:DebugStripProps['editVariable'];pending?:boolean;node:import('./DebugValueTree').DebugValueNode;read?:DebugStripProps['valueNode'];expand?:DebugStripProps['expandValue'];collapse?:DebugStripProps['collapseValue']}){
 const [draft, setDraft] = useState<string | null>(null);
 return <div style={{marginLeft:node.depth?8:0}} data-debug-value-node={node.id}><code>{node.name} = {node.value.slice(0,4096)}{node.type?` · ${node.type}`:''}</code>{edit && node.writableContainer && (draft === null
   ? <button type="button" disabled={pending} onClick={() => setDraft(node.value)}>Edit {node.name}</button>
   : <span>
       <input aria-label={`New value for ${node.name}`} maxLength={16384} value={draft}
         onChange={event => setDraft(event.target.value)} />
       <button type="button" disabled={pending} onClick={() => edit(node.id, draft)}>Set value</button>
       <button type="button" onClick={() => setDraft(null)}>Cancel</button>
     </span>)}{node.value.length>4096&&<small> Value abbreviated; debugger detail reading retains the reported value.</small>}{node.reference>0&&<button type="button" aria-label={`${node.expanded?'Collapse':'Expand'} value ${node.name}`} disabled={!!node.pending||!(node.expanded?collapse:expand)} title={!!node.pending ? "A read of this value is already in progress." : !(node.expanded?collapse:expand) ? "Refresh the current debugger stop to inspect this value." : undefined} onClick={()=>node.expanded?collapse?.(node.id):expand?.(node.id)}>{node.expanded?'−':'+'}</button>}{node.pending&&<p role="status">Reading children…</p>}{node.error&&<><p role="status">{node.error}</p><button type="button" onClick={()=>expand?.(node.id)}>Retry children of {node.name}</button></>}{node.expanded&&node.children?.length===0&&<p>No children reported.</p>}{node.expanded&&node.children?.map(id=>{const child=read?.(id);return child?<DebugValueRow key={id} node={child} read={read} expand={node.pending?undefined:expand} collapse={collapse} edit={edit} pending={pending}/>:null;})}</div>;
}

function LoadedModules({ model }: { model: import("./useDebugger").ModuleControl }) {
  const [requestedPage, setPage] = useState(0);
  const inventory = model.inventory;
  const count = inventory?.modules.length ?? 0;
  const lastPage = Math.max(0, Math.ceil(count / 40) - 1);
  const page = Math.min(requestedPage, lastPage);
  return <section aria-label="Loaded modules">
    <button type="button" disabled={model.pending} onClick={model.read}>
      {model.pending ? "Reading modules…" : inventory ? "Refresh loaded modules" : "Read loaded modules"}
    </button>
    {model.failure && <p role="status">{model.failure}</p>}
    {inventory && <>
      <p>{inventory.snapshot ? "Adapter module snapshot" : "Observed module events"} · {count} modules
        {inventory.truncated && " · incomplete inventory"}</p>
      <ul>{inventory.modules.slice(page * 40, page * 40 + 40).map((row, index) => (
        <li key={page * 40 + index}>
          <strong>{row.name}</strong>{row.version && ` · ${row.version}`}
          {row.symbol_status && <div>{row.symbol_status}</div>}
          {row.path && <code>{row.path}</code>}
          {row.symbol_file && <div>Symbols <code>{row.symbol_file}</code></div>}
        </li>
      ))}</ul>
      {lastPage > 0 && <>
        <button type="button" disabled={page === 0} onClick={() => setPage(page - 1)}>Previous modules</button>
        <button type="button" disabled={page === lastPage} onClick={() => setPage(page + 1)}>Next modules</button>
      </>}
    </>}
  </section>;
}

export function breakpointReadingPage(groups:NonNullable<DebugStripProps['breakpointIntentions']>,requested:number) {
 const total=groups.reduce((count,group)=>count+group.marks.length,0),page=Math.max(0,Math.min(Number.isInteger(requested)?requested:0,Math.max(0,Math.ceil(total/64)-1)));let offset=0;const rows:string[]=[];
 for(const group of groups){const first=Math.max(0,page*64-offset),last=Math.min(group.marks.length,(page+1)*64-offset);for(let index=first;index<last;index++){const mark=group.marks[index];rows.push(`${group.historical?'Earlier':'Retained'} source ${group.source} · ${group.hash?.slice(0,8)??'hash unconfirmed'} · ${group.namespace??'namespace unconfirmed'}\n  line ${mark.line+1}${mark.enabled===false?" · disabled":""}${mark.condition?` if ${mark.condition}`:''}${mark.hit_condition?` hit ${mark.hit_condition}`:''}${mark.log_message?` log ${mark.log_message}`:''}`);}offset+=group.marks.length;if(offset>=(page+1)*64)break;}
 return {total,page,rows};
}
function EvaluateExpression({ query, variables, complete }: {
  query: NonNullable<DebugStripProps["query"]>;
  variables: readonly Variable[];
  complete?: DebugStripProps["completeExpression"];
}) {
  const suggestions = useId();
  const field = useRef<HTMLInputElement>(null);
  const draftRevision = useRef(0);
  const [options, setOptions] = useState<import("./client").ExpressionCompletion[] | null>(null);
  const [suggesting, setSuggesting] = useState(false);
  const [suggestionFailure, setSuggestionFailure] = useState(false);
  const [expression, setExpression] = useState("");
  const [pending, setPending] = useState(false);
  const [reading, setReading] = useState<{ expression: string; value: string | null } | null>(null);
  const names = [...new Set(variables.map(variable => variable.name).filter(Boolean))].slice(0, 100);

  async function requestSuggestions() {
    if (!complete || !field.current || suggesting) return;
    const seen = draftRevision.current;
    const cursor = field.current.selectionStart ?? expression.length;
    setSuggesting(true);
    setOptions(null);
    setSuggestionFailure(false);
    const result = await complete(expression, cursor).catch(() => null);
    setSuggesting(false);
    if (seen !== draftRevision.current || !field.current || field.current.selectionStart !== cursor) return;
    setOptions(result);
    setSuggestionFailure(result === null);
  }

  function accept(option: import("./client").ExpressionCompletion) {
    const end = option.start + option.length;
    const selected = option.start + option.selection_start;
    const selectionEnd = selected + option.selection_length;
    if (end > expression.length || selectionEnd > option.start + option.text.length) return;
    setExpression(expression.slice(0, option.start) + option.text + expression.slice(end));
    setOptions(null);
    draftRevision.current++;
    requestAnimationFrame(() => {
      field.current?.focus();
      field.current?.setSelectionRange(selected, selectionEnd);
    });
  }

  async function evaluate() {
    const text = expression.trim();
    if (!text || pending) return;
    setPending(true);
    setOptions(null);
    setReading(null);
    try {
      setReading({ expression: text, value: await query(text) });
    } catch {
      setReading({ expression: text, value: null });
    } finally {
      setPending(false);
    }
  }

  return <details>
    <summary>Evaluate expression</summary>
    <form onSubmit={event => { event.preventDefault(); void evaluate(); }}>
      <label>Expression <input ref={field} value={expression} onChange={event => {
        draftRevision.current++;
        setExpression(event.target.value);
        setOptions(null);
        setSuggestionFailure(false);
      }} list={names.length ? suggestions : undefined} disabled={pending} maxLength={4096} /></label>
      {names.length > 0 && <datalist id={suggestions}>
        {names.map(name => <option key={name} value={name} />)}
      </datalist>}
      <button type="submit" disabled={pending || !expression.trim()}>
        {pending ? "Evaluating…" : "Evaluate"}
      </button>
      {complete && <button type="button" disabled={pending || suggesting} onClick={() => void requestSuggestions()}>
        {suggesting ? "Reading suggestions…" : "Suggest"}
      </button>}
    </form>
    {options?.length === 0 && <p role="status">No adapter suggestions.</p>}
    {suggestionFailure && <p role="status">Adapter suggestions unavailable.</p>}
    {!!options?.length && <ul aria-label="Expression suggestions">
      {options.map((option, index) => <li key={index}><button type="button" onClick={() => accept(option)}>
        {option.label}
      </button></li>)}
    </ul>}
    {reading && <p role="status" aria-label="Evaluation result"><code>{reading.expression}</code>{" · "}
      {reading.value === null ? "No value returned." : <code>{reading.value}</code>}
    </p>}
  </details>;
}

export function DebugStrip(props: DebugStripProps) {
  const attemptedInstallations = useRef(new Set<string>());
  useEffect(() => {
    if (["idle", "paused", "running", "finished"].includes(props.status)) attemptedInstallations.current.clear();
  }, [props.status]);
  const [targetLine,setTargetLine]=useState("1");
  const [functionName, setFunctionName] = useState("");
  const [expressionTarget, setExpressionTarget] = useState("");
  const [expressionValue, setExpressionValue] = useState("");
  const [functionCondition, setFunctionCondition] = useState("");
  const [functionHitCondition, setFunctionHitCondition] = useState("");
  const name = functionName.trim();
  const condition = props.capabilities?.conditional_breakpoints ? functionCondition.trim() : "";
  const hitCondition = props.capabilities?.hit_conditional_breakpoints ? functionHitCondition.trim() : "";
  const functionEntry: FunctionBreakpoint = condition || hitCondition
    ? { name, ...(condition ? { condition } : {}), ...(hitCondition ? { hit_condition: hitCondition } : {}) }
    : name;
  const editingFunction = props.functionBreakpoints?.names.some(entry => functionBreakpointName(entry) === name);
  const saveFunctionBreakpoint = () => {
    const control = props.functionBreakpoints;
    if (!control || !name) return;
    control.replace(editingFunction
      ? control.names.map(entry => functionBreakpointName(entry) === name ? functionEntry : entry)
      : [...control.names, functionEntry]);
    setFunctionName("");
    setFunctionCondition("");
    setFunctionHitCondition("");
  };
  const [breakpointPage,setBreakpointPage]=useState(0),retained=breakpointReadingPage(props.breakpointIntentions??[],breakpointPage);
  const testChoice=props.sourceTestIntent?.choice??props.sourceTest?.choice;
  const paused = props.status === "paused",selectedSourceFrame=props.frames.find(frame=>frame.id===props.selectedFrame);
  // A terminal state: the session no longer exists, and the strip's job is
  // to say how it ended and offer the way back in.
  const over = props.status === "finished" || props.status === "failed" || props.status === "idle"&&!!testChoice;
  const back = backwardsControl(props.capabilities);
  const { onStep, status } = props;
  const positionalBlock = props.threadSelecting ? "Wait for the thread selection to finish."
    : !props.positionSourceBound ? "The debugger stop no longer matches the saved source."
    : !selectedSourceFrame?.in_document ? "Select a stack frame in this document." : undefined;
  const numericLine = Number(targetLine);
  const lineBlock = positionalBlock ?? (!Number.isSafeInteger(numericLine) || numericLine < 1
    ? "Enter a positive whole line number." : undefined);
  const runBlock = !props.onRunTo ? "Running to a line is unavailable in this session." : undefined;
  const cursorBlock = runBlock ?? positionalBlock ?? (!props.editorView ? "Open the source editor and place the cursor." : undefined);
  const runToCursor = (force = false) => {
    const view = props.editorView;
    if (!view?.dom.isConnected || cursorBlock) return;
    const line = view.state.doc.lineAt(view.state.selection.main.head);
    if (force) props.onRunTo?.(line.number - 1, true);
    else props.onRunTo?.(line.number - 1);
  };

  // The keys the tooltips promise. Bound only while a step can act, so the
  // browser keeps its own F5 the rest of the time.
  useEffect(() => {
    if (!["paused", "running", "starting","unconfirmed","stopping"].includes(status)) return;
    const onKey = (event: KeyboardEvent) => {
      if (event.defaultPrevented || (props.editorView && !debugViewFocused(props.editorView))) return;
      if (isAction(event, "debug.stop")) { event.preventDefault(); props.onStop(); return; }
      if (!debugKeysActive(status)||props.threadSelecting) return;
      const how = isAction(event, "debug.continue") ? "continue"
        : isAction(event, "debug.over") ? "over" : isAction(event, "debug.in") ? "in" : isAction(event, "debug.out") ? "out" : null;
      if (!how) return;
      event.preventDefault();
      onStep(how);
    };
    window.addEventListener("keydown", onKey);
    return () => window.removeEventListener("keydown", onKey);
  }, [status, onStep, props.editorView, props.onStop,props.threadSelecting]);

  // Idle means no session and nothing to say: the script's gutter icon is the
  // way in, and chrome for a debugger nobody started is noise.
  if (props.status === "idle"&&!testChoice) return null;

  // Shown while the build is the thing happening, and kept when the start
  // failed — which is the case it exists for. Once the program is running,
  // a successful build's log is a wall of text between a person and the
  // frame they are looking at.
  const build = props.buildOutput ?? [];
  const showBuild =
    build.length > 0 && (props.status === "starting" || props.status === "failed");

  const controls = (
    <div className="debug-strip" role="toolbar" aria-label="Debugger">
      <span className={`debug-strip__dot debug-strip__dot--${props.status}`} aria-hidden="true" />
      <span className="debug-strip__status" role="status" data-tip={props.launchTarget ? `Launch target: ${props.launchTarget}` : undefined}>
        {props.program ? `${props.program} · ` : ""}
        {props.offerInstall ? "Debugger setup" : statusWord(props.status, props.exitCode)}
      </span>
      {/* The way back in, once the session is over: the server reaped it
          with the program, so the only meaningful verb left is a fresh
          start — with the breakpoints kept locally for exactly this. */}
      {over && !props.offerInstall && !testChoice && props.onStart && (
        <IconButton
          glyph="▶"
          label="Debug again"
          hint="Start a new session over the same file. Your breakpoints are kept."
          onClick={props.onStart}
        />
      )}
      {/* The stepping verbs, only while there is a program to step: after
          the end there is nothing they could act on, and a row of disabled
          buttons next to "finished" reads as a session that still exists. */}
      {props.onRestart && (status === "running" || paused) && (
        <IconButton glyph="↻" label="Restart debugger"
          hint="Stop and relaunch the selected program with its breakpoints"
          onClick={props.onRestart} />
      )}
      {props.breakpointMute && (
        <IconButton glyph={props.breakpointMute.muted ? "○" : "●"}
          label={props.breakpointMute.muted ? "Unmute breakpoints" : "Mute breakpoints"}
          hint="Temporarily suspend or restore all enabled breakpoints for this session"
          disabled={props.breakpointMute.pending} onClick={props.breakpointMute.toggle} />
      )}
      {status === "running" && props.onPause && (
        <IconButton glyph="Ⅱ" label={props.pausePending ? "Pausing" : "Pause"}
          hint="Pause the running program to inspect its stack"
          disabled={props.pausePending} onClick={props.onPause} />
      )}
      {!over && paused && (
        <IconButton
          glyph="▶"
          label="Continue"
          hint={`Run until the next breakpoint (${formatBinding(bindingOf("debug.continue"))})`}
          disabled={!paused||props.threadSelecting}
          onClick={() => props.onStep("continue")}
        />
      )}
      {!over && paused && (
        <IconButton
          glyph="↓"
          label="Step over"
          hint={`Advance without stepping into calls (${formatBinding(bindingOf("debug.over"))})`}
          disabled={!paused||props.threadSelecting}
          onClick={() => props.onStep("over")}
        />
      )}
      {!over && paused && (
        <IconButton
          glyph="⇥"
          label="Step into"
          hint={`Stop inside this call (${formatBinding(bindingOf("debug.in"))})`}
          disabled={!paused||props.threadSelecting}
          onClick={() => props.onStep("in")}
        />
      )}
      {!over && paused && (
        <IconButton
          glyph="↤"
          label="Step out"
          hint={`Stop where this function returns (${formatBinding(bindingOf("debug.out"))})`}
          disabled={!paused||props.threadSelecting}
          onClick={() => props.onStep("out")}
        />
      )}
      {/* The backwards control, whichever one this adapter has. Where it has
          neither, nothing is shown rather than something disabled with no
          explanation. */}
      {!over && paused && back && (
        <IconButton
          glyph={back.kind === "step_back" ? "◀" : back.kind === "drop_frame" ? "↺" : "⤒"}
          label={back.label}
          hint={back.hint}
          disabled={!paused||props.threadSelecting}
          onClick={() => {
            // `jump` needs a target line and is not a step; the other two are
            // the server's own verbs.
            if (back.kind === "jump") props.onJumpHere();
            else props.onStep(back.kind === "step_back" ? "back" : "drop_frame");
          }}
        />
      )}
      {/* While a session lives, this ends it; once it is over there is
          nothing left to end — the server reaped it — so the same slot
          clears the strip instead. */}
      <IconButton
        glyph={over ? "✕" : "■"}
        label={over ? "Dismiss" : "Stop"}
        hint={
          over
            ? "Clear this. The session is already over and its scratch copy is deleted."
            : "End the session. The scratch copy it ran in is deleted with it."
        }
        className="debug-strip__stop"
        onClick={over&&testChoice?props.releaseSourceTest??props.onStop:props.onStop}
      />
      {props.locationActions}
      {/* The stack, as a combo box: pick a frame, and the gutter marks, the
          paused line and the inline values follow it. */}
      <MoreActions glyph="⚙" label="Debug options" retainOnAction onOpenChange={open=>{if(!open)props.closeValues?.();}}>
      <span>{props.launchTarget ?? props.program ?? ""} · {statusWord(props.status, props.exitCode)}</span>
      {testChoice&&<section aria-label="Test debug process"><strong>{testChoice.candidateName} · {testChoice.selection.kind}</strong><p>Process-only debugger state: {props.sourceTest?.phase??props.status}. Collected test verdicts are unavailable.</p>{!['starting','running','paused','unconfirmed','stopping'].includes(props.status)&&<button type="button" onClick={props.releaseSourceTest}>Release retained test selection</button>}<p>Use Source tests to prepare a fresh Debug choice. This session does not restart as an ordinary program.</p></section>}
      {!over && <>
      {props.modules && <LoadedModules model={props.modules} />}
      {paused && props.query && props.selectedFrame !== null && !props.threadSelecting && (
        <EvaluateExpression key={JSON.stringify([props.threadStop, props.selectedThread, props.selectedFrame])}
          query={props.query} complete={props.completeExpression} variables={props.frameVariablesPending ? [] : props.variables ?? []} />
      )}
      {paused && props.setExpression && props.selectedFrame !== null && (
        <details>
          <summary>Set expression value</summary>
          <label>Target expression <input value={expressionTarget} maxLength={4096}
            onChange={event => setExpressionTarget(event.target.value)} /></label>
          <label>New value <input value={expressionValue} maxLength={16384}
            onChange={event => setExpressionValue(event.target.value)} /></label>
          <button type="button" disabled={props.threadSelecting || props.variableEditPending || !expressionTarget.trim()}
            onClick={() => props.setExpression?.(expressionTarget, expressionValue)}>Set expression value</button>
        </details>
      )}
      {paused && props.disassembly && (
        <section aria-label="Disassembly">
          <button type="button" disabled={props.threadSelecting || props.disassembly.pending}
            onClick={props.disassembly.read}>{props.disassembly.pending ? "Reading instructions…" : "Read disassembly"}</button>
          {props.disassembly.failure && <p role="status">{props.disassembly.failure}</p>}
          {props.disassembly.instructions && (
            props.disassembly.instructions.length === 0 ? <p>No instructions reported.</p> :
              <pre tabIndex={0} aria-label="Instructions" style={{ maxHeight: "min(16rem, 40vh)", overflow: "auto" }}>
                {props.disassembly.instructions.map(row =>
                [row.address, row.bytes, row.symbol, row.instruction].filter(Boolean).join("  ")).join("\n")}</pre>
          )}
        </section>
      )}
      {paused && props.exceptionInfo && (
        <section aria-label="Exception details">
          <button type="button" disabled={props.threadSelecting || props.exceptionInfo.pending}
            onClick={props.exceptionInfo.read}>{props.exceptionInfo.pending ? "Reading exception…" : "Read exception details"}</button>
          {props.exceptionInfo.failure && <p role="status">{props.exceptionInfo.failure}</p>}
          {props.exceptionInfo.details && (
            <>
              <strong>{props.exceptionInfo.details.type_name ?? props.exceptionInfo.details.id}</strong>
              <p>{props.exceptionInfo.details.message ?? props.exceptionInfo.details.description}</p>
              <p>Break mode {props.exceptionInfo.details.break_mode}</p>
              {props.exceptionInfo.details.stack_trace && <pre>{props.exceptionInfo.details.stack_trace}</pre>}
            </>
          )}
        </section>
      )}
      {props.functionBreakpoints && (
        <section aria-label="Function breakpoints">
          <label>Function name <input value={functionName} maxLength={512}
            onChange={event => setFunctionName(event.target.value)} /></label>
          {props.capabilities?.conditional_breakpoints && (
            <label>Condition <input value={functionCondition} maxLength={4096}
              onChange={event => setFunctionCondition(event.target.value)} /></label>
          )}
          {props.capabilities?.hit_conditional_breakpoints && (
            <label>Hit condition <input value={functionHitCondition} maxLength={4096}
              onChange={event => setFunctionHitCondition(event.target.value)} /></label>
          )}
          <button type="button" disabled={props.functionBreakpoints.pending || !name ||
            (!editingFunction && props.functionBreakpoints.names.length >= 128)}
            onClick={saveFunctionBreakpoint}>{editingFunction ? "Update function breakpoint" : "Add function breakpoint"}</button>
          {props.functionBreakpoints.names.map(entry => {
            const name = functionBreakpointName(entry);
            const condition = typeof entry === "string" ? undefined : entry.condition;
            const hit = typeof entry === "string" ? undefined : entry.hit_condition;
            return <div key={name}>
              <code>{name}{condition && ` if ${condition}`}{hit && ` hit ${hit}`}</code>{" "}
              <button type="button" aria-label={`Edit function breakpoint ${name}`}
                disabled={props.functionBreakpoints?.pending}
                onClick={() => { setFunctionName(name); setFunctionCondition(condition ?? ""); setFunctionHitCondition(hit ?? ""); }}>Edit</button>
              <button type="button" aria-label={`Remove function breakpoint ${name}`}
                disabled={props.functionBreakpoints?.pending}
                onClick={() => props.functionBreakpoints?.replace(props.functionBreakpoints.names.filter(item => functionBreakpointName(item) !== name))}>Remove</button>
            </div>;
          })}
        </section>
      )}
      {paused && props.smartStep && (
        <section aria-label="Smart Step Into">
          <button type="button" disabled={props.threadSelecting || props.smartStep.pending}
            onClick={props.smartStep.read}>{props.smartStep.pending ? "Reading calls…" : "Smart Step Into"}</button>
          {props.smartStep.targets?.length === 0 && <p>No calls reported for this frame.</p>}
          {props.smartStep.targets?.map(target => (
            <button type="button" key={target.id} disabled={props.threadSelecting}
              onClick={() => props.smartStep?.choose(target.id)}>{target.label}</button>
          ))}
        </section>
      )}
      {paused && props.capabilities?.force_step_over && (
        <button type="button" disabled={props.threadSelecting} onClick={() => props.onStep("force_over")}>Force step over</button>
      )}
      {paused&&props.capabilities?.source_content===true&&(selectedSourceFrame?.source_reference??0)>0&&props.readAdapterSource&&<button onClick={()=>props.readAdapterSource?.(props.selectedFrame??undefined)}>Read adapter source</button>}
      {props.adapterSource&&<AdapterSourcePanel model={props.adapterSource}/>}
      {paused&&props.frames.length>0&&<p>{(selectedSourceFrame?.source_reference??0)>0?"The adapter owns this frame source; workspace text is not its source bytes.":selectedSourceFrame?.source_hash?"Source identities come from captured mappings and are checked before navigation; they do not prove the executed runtime revision.":"Frame source identity is unbound; locations open readable text without a precise source position."}</p>}
      {paused&&props.readThreads&&<section aria-label="Debugger threads"><button type="button" disabled={props.threadStop==null||props.threadSelecting} title={props.threadStop==null ? "Pause the debugger at a current stop first." : props.threadSelecting ? "Wait for the thread selection to finish." : undefined} onClick={props.readThreads}>{props.threadPending?'Refresh thread request':'Read threads'}</button>
        <p role="status">{props.threadMessage??(props.threadPending?'Reading adapter threads…':props.threadStop==null?'Current stop identity unavailable; thread selection is not supported by this connection.':props.threads?.length?'Adapter-reported threads at this pause. A reported thread may still be running.':'No thread list requested at this pause.')}</p>
        {!!props.threads?.length&&<label>Thread <select aria-label="Debugger thread" value={props.selectedThread??''} disabled={props.threadPending||!props.selectThread} title={props.threadPending ? "A thread request is in progress." : !props.selectThread ? "The current adapter has no thread selector." : undefined} onChange={event=>props.selectThread?.(Number(event.target.value))}>{props.threads.map(thread=><option key={thread.id} value={thread.id}>{thread.name} · {thread.id}</option>)}</select></label>}
      </section>}
      {props.status==='unconfirmed'&&<button type="button" onClick={props.refreshState} disabled={!props.refreshState} title={!props.refreshState ? "The current session cannot refresh its stop." : undefined}>Read current stop</button>}
      {props.breakpointNotice&&<p role="status">{props.breakpointNotice}</p>}
      {retained.total>0&&<details><summary>Retained breakpoint intentions</summary><p>Readonly source wishes; they never authorize coordinates in changed source. Earlier history retains the latest 32 snapshot groups in memory.</p>{retained.total>64&&<div><button type="button" disabled={retained.page===0} title={retained.page===0 ? "You’re on the first page." : undefined} onClick={()=>setBreakpointPage(retained.page-1)}>Previous breakpoint intentions</button><span>{retained.page+1} / {Math.ceil(retained.total/64)}</span><button type="button" disabled={(retained.page+1)*64>=retained.total} title={(retained.page+1)*64>=retained.total ? "You’re on the last page." : undefined} onClick={()=>setBreakpointPage(retained.page+1)}>Next breakpoint intentions</button></div>}<pre aria-label="Retained breakpoint reading">{retained.rows.join('\n')}</pre></details>}
      {paused && (props.capabilities?.run_to || props.capabilities?.goto_targets) && (
        <section aria-label="Positional debugger movement">
          {props.capabilities?.run_to && (
            <button type="button" disabled={!!cursorBlock} title={cursorBlock} onClick={() => runToCursor()}>Run to cursor</button>
          )}
          {props.capabilities?.force_run_to && (
            <button type="button" disabled={!!cursorBlock} title={cursorBlock}
              onClick={() => runToCursor(true)}>Force run to cursor</button>
          )}
          <label>Target line <input aria-label="Debugger target line" type="number" min="1"
            value={targetLine} onChange={event => setTargetLine(event.target.value)} /></label>
          {props.capabilities?.run_to && (
            <button type="button" disabled={!!(runBlock ?? lineBlock)} title={runBlock ?? lineBlock}
              onClick={() => props.onRunTo?.(numericLine - 1)}>Run to line</button>
          )}
          {props.capabilities?.goto_targets && (
            <button type="button" disabled={!props.onJumpTo || !!lineBlock}
              title={!props.onJumpTo ? "Moving the instruction pointer is unavailable in this session." : lineBlock}
              onClick={() => props.onJumpTo?.(numericLine - 1)}>Move instruction pointer to line</button>
          )}
        </section>
      )}
      {!!props.launchNotices?.length&&<section aria-label="Launch source notices"><strong>Source inventory notices</strong>{props.launchNotices.map((notice,index)=><p key={index} role="status">{notice}</p>)}</section>}
      {props.stackMessage&&<p role="status">Stack read unavailable: {props.stackMessage}</p>}{props.frameVariablesMessage&&<p role="status">Frame locals unavailable: {props.frameVariablesMessage}</p>}{props.frameVariablesPending&&<p role="status">Reading selected-frame locals…</p>}
      {(!paused||!!props.stackMessage)&&!!props.historicalFrames?.length&&<details><summary>Previous reported stack · historical, not navigable</summary><pre>{props.historicalFrames.map(frameLabel).join("\n")}</pre></details>}
      {props.frames.length > 0 && (
        <select
          className="debug-strip__stack"
          disabled={!paused||props.threadSelecting} title={!paused ? "Pause the debugger first." : props.threadSelecting ? "Wait for the thread selection to finish." : undefined}
          aria-label="Call stack"
          value={props.selectedFrame ?? ""}
          onChange={(event) => props.onSelectFrame(Number(event.target.value))}
        >
          {props.frames.map((frame) => (
            <option key={frame.id} value={frame.id}>
              {frameLabel(frame)}
            </option>
          ))}
        </select>
      )}
      {paused&&!props.threadSelecting&&!props.stackMessage&&!props.frameVariablesPending&&!props.frameVariablesMessage&&props.variableRoots===undefined&&props.variables!==undefined&&(props.selectedFrame===props.frames[0]?.id||props.capabilities?.frame_locals)&&<section aria-label="Selected-frame locals"><strong>Selected-frame locals</strong>{props.variables.length?<pre>{props.variables.slice(0,512).map(variable=>{const type=variable.type_name??variable.type;return `${variable.name} = ${variable.value}${type?` · ${type}`:''}`;}).join('\n')}</pre>:<p>No variables reported for this frame.</p>}{props.variables.length>512&&<p>Showing the first 512 of {props.variables.length} reported variables.</p>}</section>}
      {props.valueNotice&&<p role="status">{props.valueNotice}</p>}
      {paused&&!props.threadSelecting&&props.variableRoots!==undefined&&<section aria-label="Selected-frame values">{props.variableRoots.length?props.variableRoots.map(node=><DebugValueRow key={node.id} node={node} read={props.valueNode} expand={props.expandValue} collapse={props.collapseValue} edit={props.editVariable} pending={props.variableEditPending}/>):<p>{props.frameVariablesPending?'Reading selected-frame locals…':props.frameVariablesMessage?'Selected-frame values unavailable.':'No values reported for this frame.'}</p>}</section>}
      {!!props.valueHistory?.length&&<details><summary>Previous values · historical</summary><pre>{props.valueHistory.join('\n')}</pre></details>}
      {paused&&props.frames.length>0&&props.selectedFrame!==props.frames[0]?.id&&!props.capabilities?.frame_locals&&<p>Local variables are not reported for this frame; use an explicit watch or expression.</p>}
      {/* The adapter's OWN exception filters. Never a list written here:
          Python offers "raised" and "uncaught", a JVM offers caught and
          uncaught, and an adapter with none draws nothing. */}
      {(props.capabilities?.exception_filters ?? []).map((filter) => {
        const on = props.exceptionFilters.includes(filter.id);
        const conditions = props.exceptionConditions;
        const activeCondition = conditions?.options.find(option => option.filter_id === filter.id)?.condition;
        const disabled = props.exceptionFiltersPending || (props.status !== "paused" && props.status !== "running");
        return (
          <div key={filter.id}>
          <button
            type="button"
            role="switch"
            aria-checked={on}
            disabled={disabled || activeCondition !== undefined}
            className={`debug-strip__exception${on ? " on" : ""}`}
            data-tip={`Stop when an exception is ${filter.label.toLowerCase()}`}
            onClick={() => props.onToggleExceptionFilter(filter.id)}
          >
            {filter.label}
          </button>
          {conditions && <details>
            <summary>{activeCondition ? "Active exception condition" : "Add exception condition"}</summary>
            <form onSubmit={event => {
              event.preventDefault();
              const condition = new FormData(event.currentTarget).get("condition");
              if (typeof condition === "string" && condition.trim()) conditions.set(filter.id, condition);
            }}>
              <label>{filter.label} condition <input name="condition" key={activeCondition ?? ""}
                defaultValue={activeCondition ?? ""} maxLength={4096} required disabled={disabled} /></label>
              <button type="submit" disabled={disabled}>Apply condition</button>
              {activeCondition && <button type="button" disabled={disabled}
                onClick={() => conditions.set(filter.id, "")}>Remove condition</button>}
            </form>
          </details>}
          </div>
        );
      })}
      {props.exceptionFilterFailure && <p role="status">{props.exceptionFilterFailure}</p>}
      <button
        type="button"
        className="debug-strip__watch-add"
        onClick={props.onAddWatch}
        data-tip="Watch an expression — its value appears at the end of the line that mentions it"
      >
        + watch
      </button>
      {/* The watched expressions, each removable here. Their VALUES live in
          the editor, faded at the end of the lines that mention them. */}
      {props.watches.map((watch) => (
        <span key={watch.expression} className="debug-strip__watch mono">
          {watch.expression} <span> · last reported </span><output aria-label={`Value of watch ${watch.expression}`} style={{whiteSpace:"pre-wrap",overflowWrap:"anywhere"}}>{watch.value??"No value reported at this stop"}</output>
          <button
            type="button"
            aria-label={`Stop watching ${watch.expression}`}
            data-tip={`Stop watching ${watch.expression}`}
            onClick={() => props.onRemoveWatch(watch.expression)}
          >
            ×
          </button>
        </span>
      ))}
      </>}
      </MoreActions>
      {/* The failure, in the one place a session's chrome is. Its own element
          rather than appended to the status word, which read as one unbroken
          sentence of two different weights.

          When the failure is a missing tool this machine can fetch, the
          button IS the message: printing "install one with `hick dap install
          python`" next to a control that does exactly that is telling
          somebody to go and do by hand what is in front of them. */}
      {props.message && !props.offerInstall && (
        <span className="debug-strip__error" role="alert" data-tip={props.message}>
          {props.message}
        </span>
      )}
      {props.offerInstall && !testChoice && props.onStart && (
        <MissingTool
          offer={props.offerInstall}
          detail={props.message}
          onInstall={props.onInstall}
          onReady={props.onStart}
          attempted={attemptedInstallations.current}
          sourceIdentity={() => JSON.stringify([props.program, props.launchTarget, props.reading?.source.revision, props.reading?.scope, setupEditorId(props.editorView), props.editorView?.state.doc.toString()])}
        />
      )}
    </div>
  );
  return <>
    {props.reading && <ObservationReading reading={props.reading} changed={props.readingChanged} historical={props.status !== "paused" || props.selectedFrame !== props.reading.scope.frame || props.observationScope!==undefined&&(!props.observationScope||(["session","run","stop","frame","invocation"] as const).some(key=>props.observationScope![key]!==props.reading!.scope[key]))} />}
    {props.editorView ? <DebugGutterControls view={props.editorView} line={props.pausedLine} program={props.program} active={!over}>{controls}</DebugGutterControls> : <PaneHeaderContent part="actions">{controls}</PaneHeaderContent>}
    {showBuild && (
      <div className="debug-build" data-testid="debug-build">
        <div className="debug-build__title">
          the build, as it ran — this is not a transcript and nothing is
          verified against it
        </div>
        <WatchingTerminal events={build} live={props.status === "starting"} />
      </div>
    )}
    </>;
}
