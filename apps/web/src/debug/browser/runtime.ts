import type { RuntimeRun, RuntimeEvent, RuntimeLocation } from "../runtimeObservations";
import type { ObservationReading, ObservationAnnotation } from "../observations";
import Interpreter from "js-interpreter";
import type { IState, IScope, INode } from "js-interpreter";
import type { DebugBreakpoint, DebugEvent, Frame, Step } from "../client";
import { compileProgram } from "./compile";
import type { LiteralFile } from "../../editor/hickLang";
import { Inspector, preview } from "./inspect";

export interface BrowserInput { sourceHash?:string;observationRevision?: string; source: string; revision: string; file: LiteralFile; }
export type BrowserEvent = DebugEvent | { event: "runtime_event"; session: string; observation: RuntimeEvent } | { event: "runtime"; session: string; run: RuntimeRun } | { event: "output"; session: string; text: string; category: "stdout" | "stderr" };
export const BROWSER_CAPABILITIES = {
  frame_locals: true,
  conditional_breakpoints: false, hit_conditional_breakpoints: false, log_points: false,
  set_variable: false, restart_frame: false, step_in_targets: false, step_back: false,
  goto_targets: false, exception_filters: [],
};
const statements = new Set(["VariableDeclaration", "ExpressionStatement", "ReturnStatement", "ThrowStatement",
  "IfStatement", "WhileStatement", "DoWhileStatement", "ForStatement", "ForInStatement", "SwitchStatement",
  "BreakStatement", "ContinueStatement", "DebuggerStatement"]);

/** Real interpreter state, not a trace or evaluator of the demonstration. */
export class BrowserRun {
  private reading: ObservationReading | null = null;
  private runtime: RuntimeRun | null = null;
  private invocations = new WeakMap<IState, string>();
  private invocationSequence = 0;
  private lastThrown: RuntimeEvent | null = null;
  private evidence = 0;
  private stopSequence = 0;
  private pauseGeneration=0;
  private issuedReferences=new Map<number,number>();
  assertScope(stop:unknown,thread:unknown,frame:unknown,optionalFrame=false){
    if(!this.paused||stop!==this.pauseGeneration||thread!==0||(!optionalFrame||frame!==undefined)&&(!Number.isInteger(frame)||!this.frameScopes.has(frame as number)))throw Error('Obsolete browser pause/thread/frame');
  }
  private issue(variables:import('../client').Variable[],frame:number){for(const value of variables)if(value.variables_reference>0)this.issuedReferences.set(value.variables_reference,frame);return variables;}
  threads(request_id:string){if(!this.paused)throw Error('Threads require a current pause');this.emit({event:'threads',session:this.session,stop:this.pauseGeneration,selected:0,request_id,threads:[{id:0,name:'Browser worker'}]});}
  private interpreter: Interpreter;
  private program: ReturnType<typeof compileProgram>;
  private inspector = new Inspector();
  private visited = new WeakSet<IState>();
  private builtins = new Set<string>();
  private executable = new Set<number>();
  private breakpoints: DebugBreakpoint[];
  private paused = false;
  private ended = false;
  private pauseRequested = false;
  private mode: Step = "continue";
  private depth = 0;
  private steps = 0;
  private outputBytes = 0;
  private frameScopes = new Map<number, IScope>();

  constructor(readonly input: BrowserInput, readonly session: string, readonly doc: string,
    breakpoints: DebugBreakpoint[], private emit: (event: BrowserEvent) => void) {
    this.program = compileProgram(input.file, input.source);
    this.breakpoints = breakpoints;
    if (input.observationRevision) this.runtime = { schema_version: 1, id: session,
      started_unix_ms: Date.now(), status: "running", pinned: false,
      sources: [{ id: "document", uri: doc, revision: input.observationRevision,
        bytes: [...new TextEncoder().encode(input.source)] }], events: [], truncated: false,
      missing_artifacts: [], detail: "Browser interpreter; receive order only; no external process streams" };
    this.interpreter = new Interpreter(this.program.code, (interpreter, global) => {
      const consoleObject = interpreter.createObjectProto(null);
      for (const category of ["log", "warn", "error", "write"]) {
        interpreter.setProperty(consoleObject, category, interpreter.createNativeFunction((...values) => {
          const text = values.map((value) => typeof value === "string" ? value : preview(value)).join(" ") + (category === "write" ? "" : "\n");
          this.outputBytes += new TextEncoder().encode(text).length;
          if (this.outputBytes > 65_536) throw new Error("Browser output limit exceeded (64 KiB)");
          this.observe({ kind: "output", stream: category === "error" ? "stderr" : "stdout",
            category, bytes: [...new TextEncoder().encode(text)] });
          this.emit({ event: "output", session, text, category: category === "error" ? "stderr" : "stdout" });
          return undefined;
        }));
      }
      interpreter.setProperty(global, "console", consoleObject);
      this.builtins = new Set(Object.keys(global.properties));
    });
    const throwException = this.interpreter.throwException;
    this.interpreter.throwException = (value, message) => {
      this.lastThrown = this.observe({ kind: "exception", type_name: typeof value,
        message: message ?? preview(value), handling: "throwing", throwing: this.location(this.interpreter.stateStack.at(-1)?.node), catching: null });
      return throwException.call(this.interpreter, value, message);
    };
    this.publishRuntime();
    // Polyfills initialize first; only then remove dynamic-code capabilities.
    for (const name of ["eval", "Function", "setTimeout", "setInterval", "clearTimeout", "clearInterval"]) delete this.interpreter.globalScope.object.properties[name];
    delete this.interpreter.FUNCTION_PROTO.properties["constructor"];
    const collect = (node: INode) => {
      if (statements.has(node.type)) { const line = this.program.lineAt(node.start); if (line !== null) this.executable.add(line); }
      for (const [key, child] of Object.entries(node)) {
        if (key === "loc") continue;
        if (Array.isArray(child)) for (const n of child) { if (n?.type) collect(n); }
        else if (child && typeof child === "object" && "type" in child) collect(child as INode);
      }
    };
    collect(this.interpreter.ast);
    this.emit({ event: "started", doc, session, can_pause:true, capabilities: BROWSER_CAPABILITIES,source_hash:input.sourceHash, breakpoints: this.bind() });
  }
  private bind() {
    return this.breakpoints.map((b) => ({ line: b.line,
      state: this.executable.has(b.line) && !b.condition && !b.hit_condition && !b.log_message ? "bound" as const : "refused" as const,
      message: !this.executable.has(b.line) ? "No executable statement on this line" : b.condition || b.hit_condition || b.log_message ? "Browser breakpoint conditions are unavailable" : undefined }));
  }
  setBreakpoints(breakpoints: DebugBreakpoint[]) { this.breakpoints = breakpoints; this.emit({ event: "breakpoints", session: this.session,source_hash:this.input.sourceHash, breakpoints: this.bind() }); }
  pause() { this.pauseRequested = true; }
  step(how: Step) {
    if (!["continue", "in", "out", "over"].includes(how)) throw new Error("This browser backend cannot reverse or restart a frame");
    this.mode = how;
    this.depth = this.calls().length;
    this.paused = false;
  }
  stop() { this.ended = true; if (this.runtime) { this.runtime.status = "cancelled"; this.publishRuntime(); } }
  private calls() { return this.interpreter.stateStack.filter((s) => s.func_?.node && s.doneExec_); }
  /** Returns true while runnable, false while paused/finished. Worker schedules batches. */
  pump(budget = 1500): boolean {
    if (this.paused || this.ended) return false;
    try {
      for (let n = 0; n < budget; n++) {
        this.lastThrown = null;
        if (++this.steps > 2_000_000) throw new Error("Browser execution limit exceeded (2 million interpreter steps)");
        const top = this.interpreter.stateStack.at(-1);
        if (top) {
          const line = this.program.lineAt(top.node.start);
          const checkpoint = statements.has(top.node.type) && !this.visited.has(top);
          if (checkpoint) this.visited.add(top);
          const depth = this.calls().length;
          const stepping = this.mode === "in" || this.mode === "over" && depth <= this.depth || this.mode === "out" && depth < this.depth;
          const breakpoint = this.breakpoints.some((b) => b.line === line && !b.condition && !b.hit_condition && !b.log_message);
          if (line !== null && (this.pauseRequested || checkpoint && (stepping || breakpoint))) {
            const reason = this.pauseRequested ? "pause" : breakpoint ? "breakpoint" : "step";
            this.pauseRequested = false;
            this.paused = true;
            this.report(reason);
            return false;
          }
        }
        if (!this.interpreter.step()) {
          this.ended = true;
          if (this.runtime) { this.runtime.status = "completed"; this.publishRuntime(); }
          this.emit({ event: "finished", session: this.session, exit_code: 0 });
          return false;
        }
      }
    } catch (e) {
      this.ended = true;
      const message = e instanceof Error ? e.message : String(e);
      const original = this.lastThrown?.observation;
      this.observe({ kind: "exception", type_name: e instanceof Error ? e.name : "unknown",
        message, handling: original?.kind === "exception" ? "unhandled" : "unknown",
        throwing: original?.kind === "exception" ? original.throwing : this.location(this.interpreter.stateStack.at(-1)?.node), catching: null });
      if (this.runtime) { this.runtime.status = "failed"; this.runtime.truncated ||= message.includes("output limit exceeded"); this.publishRuntime(); }
      this.emit({ event: "output", session: this.session, category: "stderr", text: message + "\n" });
      this.emit({ event: "failed", session: this.session, message });
      this.emit({ event: "finished", session: this.session, exit_code: 1 });
      return false;
    }
    return true;
  }
  private location(node?: INode): RuntimeLocation | null {
    if (!node) return null;
    const start = this.program.sourceByteAt(node.start);
    if (start === null) return { source: "document", block: this.input.file.path, bytes: null, precision: "block_only" };
    // Exact anchor byte, not an invented full statement range across segments.
    const bytes = new TextEncoder().encode(this.input.source);
    let end = start + 1;
    while (end < bytes.length && (bytes[end] & 0xc0) === 0x80) end++;
    return { source: "document", block: this.input.file.path, bytes: { start, end }, precision: "exact" };
  }
  private invocation(state?: IState): string {
    if (!state) return `${this.session}:program`;
    let id = this.invocations.get(state);
    if (!id) { id = `${this.session}:invocation:${++this.invocationSequence}`; this.invocations.set(state, id); }
    return id;
  }
  private publishRuntime() {
    if (this.runtime) this.emit({ event: "runtime", session: this.session, run: structuredClone(this.runtime) });
  }
  private observe(observation: RuntimeEvent["observation"]): RuntimeEvent | null {
    const run = this.runtime;
    if (!run) return null;
    if (run.events.length >= 4096) { run.truncated = true; run.detail = "Observation limit reached (4096 events); later events omitted"; return null; }
    const calls = this.calls();
    const event: RuntimeEvent = { id: `${this.session}:event:${run.events.length + 1}`, provider: "browser-interpreter",
      block: this.input.file.path, invocation: this.invocation(calls.at(-1)),
      parent_invocation: calls.length ? this.invocation(calls.at(-2)) : null,
      thread: "browser-worker", task: null, time: { domain: this.session, unit: "ms", value: performance.now() },
      emission: this.location(this.interpreter.stateStack.at(-1)?.node),
      callers: calls.slice().reverse().map(call => this.location(call.node)).filter((location): location is RuntimeLocation => location !== null), observation };
    run.events.push(event);
    this.emit({ event: "runtime_event", session: this.session, observation: structuredClone(event) });
    return event;
  }
  report(reason = "frame", selected?: number) {
    if (!this.paused) throw new Error("Frame inspection requires a paused session");
    const top = this.interpreter.stateStack.at(-1);
    if (!top) return;
    if(reason!=="frame"){this.pauseGeneration++;this.inspector.reset();this.issuedReferences.clear();}
    this.frameScopes.clear();
    const calls = this.calls().reverse();
    const frames: Frame[] = [];
    let scope = top.scope;
    let line = this.program.lineAt(top.node.start);
    for (let i = 0; i <= calls.length; i++) {
      const call = calls[i];
      const name = call ? call.func_?.node?.id?.name ?? this.program.code.slice(call.node.start, call.node.end).split("(")[0] : "<program>";
      frames.push({ id: i + 1, name, line, source:this.doc,source_hash:this.input.sourceHash??null,source_line:line, in_document: line !== null });
      this.frameScopes.set(i + 1, scope);
      if (call) { scope = call.scope; line = this.program.lineAt(call.node.start); }
    }
    const selectedScope = this.frameScopes.get(selected ?? 1) ?? top.scope;
    const variables = this.issue(this.inspector.locals(selectedScope, this.builtins),selected??1);
    this.captureReading(reason, frames, variables.map(v => [v.name, v.value]), selected ?? 1);
    this.emit({ event: "stopped", observation_scope: this.reading?.scope, session: this.session,stop:this.pauseGeneration,thread:0, reason, frames,
      selected_frame: selected ?? 1,
      variables, line: frames.find((f) => f.id === selected)?.line ?? frames[0].line });
  }
  private addAnnotation(line: number | null, frame: number | null, payload: ObservationAnnotation["payload"]) {
    const reading = this.reading;
    if (!reading) return;
    let location: string | null = null;
    if (line !== null) {
      location = `${reading.source.revision}:L${line}`;
      if (!reading.locations.some(l => l.id === location)) {
        const lines = this.input.source.split("\n");
        const start = new TextEncoder().encode(lines.slice(0, line).map(l => l + "\n").join("")).length;
        reading.locations.push({ id: location, revision: reading.source.revision, line, location: {
          source: "document", bytes: { start, end: start + new TextEncoder().encode(lines[line] ?? "").length }, precision: "exact" } });
      }
    }
    reading.annotations.push({ evidence: `${this.session}:E${this.evidence++}`, provider: "browser-interpreter", payload_schema: "hick.debug-annotation.v1",
      location, scope: { ...reading.scope, frame }, payload });
  }
  private captureReading(reason: string, frames: Frame[], values: string[][], selected: number) {
    if (!this.input.observationRevision) return; // Older direct hosts explicitly lack captured evidence.
    const previous = this.reading;
    const stop = reason === "frame" && previous ? previous.scope.stop : `${this.session}:S${++this.stopSequence}`;
    this.reading = { schema_version: 1, source: { id: "document", uri: this.doc, revision: this.input.observationRevision, bytes: [...new TextEncoder().encode(this.input.source)] },
      scope: { session: this.session, run: this.session, stop, frame: selected, invocation: null }, locations: [], annotations: [],
      unsupported: ["invocation identity", "reverse execution", "restart frame", "side-effectful evaluation"] };
    this.bind().forEach((bp, i) => {
      const breakpoint = `${this.session}:B${i}`;
      this.addAnnotation(bp.line, null, { kind: "breakpoint_requested", breakpoint, state: bp.state });
      if (bp.state === "bound") this.addAnnotation(bp.line, null, { kind: "breakpoint_bound", breakpoint });
    });
    frames.forEach((f, depth) => this.addAnnotation(f.line, f.id, { kind: "frame", name: f.name, depth }));
    // Selected caller values must never move the actual paused statement.
    this.addAnnotation(frames[0]?.line ?? null, frames[0]?.id ?? null, { kind: "paused", reason });
    this.addAnnotation(frames.find(f => f.id === selected)?.line ?? null, selected, { kind: "values", values });
    if (previous?.scope.stop === stop) {
      for (const annotation of previous.annotations.filter(a => a.payload.kind === "expression")) {
        const location = previous.locations.find(l => l.id === annotation.location);
        if (location && !this.reading.locations.some(l => l.id === location.id)) this.reading.locations.push(location);
        this.reading.annotations.push(annotation);
      }
    }
    this.emit({ event: "reading", session: this.session, reading: structuredClone(this.reading) });
  }
  evaluate(expression: string, frame?: number) {
    if (!this.paused) throw new Error("Watch expressions require a paused session");
    const scope = this.frameScopes.get(frame ?? 1);
    if (!scope) throw new Error("Unknown frame");
    const variable = this.inspector.variable(expression, this.inspector.evaluate(expression, scope));
    if (this.reading && this.reading.scope.frame === (frame ?? 1)) {
      const frameLocation = this.reading.annotations.find(a => a.payload.kind === "frame" && a.scope.frame === (frame ?? 1))?.location;
      const line = this.reading.locations.find(l => l.id === frameLocation)?.line ?? null;
      this.addAnnotation(line, frame ?? 1, { kind: "expression", expression, value: variable.value, receipt: `${this.session}:evaluation:${this.evidence}` });
      this.emit({ event: "reading", session: this.session, reading: structuredClone(this.reading) });
    }
    this.issue([variable],frame??1);
    this.emit({ event: "value",stop:this.pauseGeneration,thread:0,frame:frame??1, session: this.session, expression, value: variable.value, type: variable.type_name??variable.type ?? null, reference: variable.variables_reference });
  }
  children(reference: number,frame=1) {
    if (!this.paused) throw new Error("Values belong to a paused session");
    if(this.issuedReferences.get(reference)!==frame)throw Error('Value reference was not reported for this frame');
    this.emit({ event: "children",stop:this.pauseGeneration,thread:0,frame, session: this.session, reference, variables: this.issue(this.inspector.children(reference),frame) });
  }
}
