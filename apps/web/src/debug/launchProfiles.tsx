import { jsonLanguage } from "@codemirror/lang-json";
import { useEffect, useMemo, useRef, useState, useSyncExternalStore } from "react";
import { createPortal } from "react-dom";
import { useUiCommands, useUiRevision } from "../lib/uiActionBridge";
import { useUiReading } from "../lib/uiReading";
import { request } from "../api/client";
import { showTerminalRequest } from "../lib/revealLine";

type ProcessTarget = { pid: number; language: string; start_time?: string };
type RunningProcess = { pid: number; name: string; start_time: string };
const transientAttachId = "transient-process-attach";
export interface LaunchSelection { id: string; fingerprint: string; name?: string; attach_process?: ProcessTarget }
export interface LaunchQuery { uri: string; project?: string; program?: string; expected_source?: string; expected_document?: string }
export interface LaunchProfile {
  attach?: {port:number;arguments:Record<string,unknown>} | {pid:number;language:string};
  browser_on_listen?: string;
  declaration?: {path:string; section:string; key:string; identity_field?:string; label:string};
  id: string; name: string; origin: string; program: string | null; command: string[];
  args: string[]; env: Record<string,string>; cwd: string; build: string[]; default: boolean; can_debug: boolean; can_run?: boolean;
}
interface Catalog { previous_profiles?: Partial<Record<LaunchMode, string | null>>; origin?: string; notices?:unknown;debug_protocol?: number; profiles: LaunchProfile[]; process_attach_languages?: string[]; process_discovery_languages?: string[]; processes?: RunningProcess[] | null; fingerprint: string; viewed: string; workspace: string; configuration: string }
/** Inventory notices are readable metadata, bounded independently of launch. */
export const launchCatalogNotices=(catalog:{notices?:unknown}):string[]=>Array.isArray(catalog.notices)?catalog.notices.filter((value):value is string=>typeof value==='string').slice(0,64).map(value=>value.slice(0,4096)):[];
export const debugProtocolNotice="This engine does not advertise debugger protocol 3. Restart or update the engine to debug safely. Run remains available.";
export const supportsDebugProtocol=(catalog:{debug_protocol?:unknown})=>typeof catalog.debug_protocol==="number"&&Number.isInteger(catalog.debug_protocol)&&catalog.debug_protocol>=3;
/** Recheck at every actual Start, including action-search callers that bypass the picker. */
export async function withDebugProtocol(query:LaunchQuery,effect:(catalog:{workspace:string;notices?:unknown})=>void|Promise<void>):Promise<void>{
  const catalog=await request<Catalog>("POST","/api/launch-profiles",query);
  if(!supportsDebugProtocol(catalog))throw new Error(debugProtocolNotice);
  await effect(catalog);
}
export type LaunchMode = "run" | "debug";
type Choice = { profile: LaunchProfile; mode: LaunchMode } | { process: ProcessTarget };
function attachLabel(attach: NonNullable<LaunchProfile["attach"]>): string {
  const target = "port" in attach ? `loopback port ${attach.port}` : `local PID ${attach.pid} · ${attach.language}`;
  return `Attach · ${target} · external source revision unverified`;
}
const canRun = (profile: LaunchProfile) => !profile.attach && (profile.can_run ?? profile.id !== "fence-debug");
const canChoose = (profile: LaunchProfile, mode: LaunchMode, catalog: Catalog) =>
  mode === "run" ? canRun(profile) : profile.can_debug && supportsDebugProtocol(catalog);
interface Picker { mode?: LaunchMode; query?: LaunchQuery; notice?: string; contextLabel?: string; catalog?: Catalog; error?: string; settle: (value: Choice | null) => void; anchor: DOMRect | null }
let picker: Picker | null = null;
const listeners = new Set<() => void>();
const emit = () => { for (const listener of listeners) listener(); };
const subscribe = (listener: () => void) => { listeners.add(listener); return () => {listeners.delete(listener);}; };
const remembered = new Map<string,string>();
const pending = new Set<string>();
function choose(anchor: DOMRect | null, catalog?: Catalog, error?: string, contextLabel?: string,
  notice?: string, mode?: LaunchMode, query?: LaunchQuery): Promise<Choice | null> {
  picker?.settle(null);
  return new Promise(resolve => {
    const current: Picker = {catalog,error,anchor,contextLabel,notice,mode,query,settle:value=>{if(picker===current){picker=null;emit();}resolve(value);}};
    picker=current;emit();
  });
}

export function isLaunchSettingsFile(path: string): boolean {
  return path === ".hick-launch.json" || /(?:^|\/)package\.json$/.test(path) || /(?:^|\/)(?:Properties|My Project)\/launchSettings\.json$/.test(path)
    || path.endsWith(".run.json");
}

/** Join engine-owned profile IDs to JSON property offsets in the exact saved text. */
export async function readLaunchProfileLines(query: LaunchQuery, path: string, source: string) {
  const catalog = await request<Catalog>("POST", "/api/launch-profiles", query);
  // Preserve UTF-16 offsets and line breaks while hiding comments from the JSON parser.
  const json = source.replace(/"(?:\\[\s\S]|[^"\\])*"|\/\/[^\r\n]*|\/\*[\s\S]*?\*\//g,
    part => part.startsWith("/") ? part.replace(/[^\r\n]/g, " ") : part);
  const root = jsonLanguage.parser.parse(json).topNode.getChild("Object");
  if (!root) return [];
  const nameOf = (node: Pick<import("@lezer/common").SyntaxNode, "from" | "to">) =>
    JSON.parse(json.slice(node.from, node.to)) as string;
  type SyntaxNode = import("@lezer/common").SyntaxNode;
  const propertyIndex = (object: SyntaxNode) => {
    const index = new Map<string, SyntaxNode[]>();
    for (const property of object.getChildren("Property")) {
      const key = property.getChild("PropertyName");
      if (!key) continue;
      const name = nameOf(key);
      const matches = index.get(name) ?? [];
      matches.push(property);
      index.set(name, matches);
    }
    return index;
  };
  const sections = propertyIndex(root);
  const indexes = new Map<string, Map<string, number | null>>();
  const rows = catalog.profiles.flatMap(profile => {
    const location = profile.declaration;
    if (location?.path !== path) return [];
    const indexKey = JSON.stringify([location.section, location.identity_field]);
    let offsets = indexes.get(indexKey);
    if (!offsets) {
      offsets = new Map();
      indexes.set(indexKey, offsets);
      const matching = sections.get(location.section);
      if (matching?.length === 1) {
        const section = matching[0];
        if (location.identity_field === undefined) {
          const object = section.getChild("Object");
          if (object) for (const [key, properties] of propertyIndex(object)) {
            if (properties.length === 1) offsets.set(key, properties[0].from);
          }
        } else {
          for (const item of section.getChild("Array")?.getChildren("Object") ?? []) {
            const fields = propertyIndex(item).get(location.identity_field);
            if (fields?.length !== 1) continue;
            const value = fields[0].getChild("String");
            if (!value) continue;
            const key = nameOf(value);
            offsets.set(key, offsets.has(key) ? null : fields[0].from);
          }
        }
      }
    }
    const at = offsets.get(location.key);
    if (at == null) return [];
    const modes = (["run", "debug"] as const).filter(mode => canChoose(profile, mode, catalog));
    return modes.map(mode => ({at, mode, id: profile.id, name: location.label, fallback: profile.name}));
  });
  const labels = new Map<string, number>();
  for (const row of rows) {
    const key = JSON.stringify([row.at, row.mode, row.name]);
    labels.set(key, (labels.get(key) ?? 0) + 1);
  }
  return rows.map(({fallback, ...row}) => labels.get(JSON.stringify([row.at, row.mode, row.name])) === 1
    ? row : {...row, name: fallback});
}

/** Both gutter buttons resolve profiles from the same source snapshot. Scope remembered choices
 * to the requested mode so Run cannot inherit an attach target. */
export async function launchWithProfiles(query: LaunchQuery, onDebug: (selection: LaunchSelection) => void,
  options: {mode?: LaunchMode; choose?: boolean; preferProgram?: boolean; isCurrent?: () => boolean; contextLabel?: string; onRun?: (id: string) => void; origin?: string; anchor?: HTMLElement; profileId?: string} = {}): Promise<void> {
  const key = JSON.stringify(query);
  if(pending.has(key))return;
  pending.add(key);
  const active = options.anchor ?? document.activeElement;
  const anchor = active instanceof HTMLElement ? active.getBoundingClientRect() : null;
  const mode = options.mode ?? "debug";
  try {
    const response = await request<Catalog>("POST","/api/launch-profiles",query);
    const catalog = options.origin === undefined ? response : {
      ...response,
      origin: options.origin,
      process_attach_languages: [],
      profiles: response.profiles.filter(profile => (profile.declaration?.path ?? profile.origin) === options.origin),
    };
    const memory = (mode: LaunchMode) => JSON.stringify([
      catalog.workspace, query.uri.replace(/hick-project:\/\/\/[^/]+\//, "captured/"),
      catalog.viewed, query.program ?? null, options.origin ?? null, mode,
    ]);
    const candidates = catalog.profiles.filter(profile => canChoose(profile, mode, catalog));
    const prior = options.origin === undefined ? catalog.previous_profiles?.[mode] : undefined;
    const last = typeof prior === "string" ? prior : remembered.get(memory(mode));
    const known = candidates.find(profile => profile.id === last && !profile.attach);
    const unavailable = !!last && !known;
    const target = query.program?.startsWith("fence:") ? catalog.viewed : query.program ?? catalog.viewed;
    const clicked = options.preferProgram || options.mode ? candidates.find(profile =>
      profile.program === target || (query.program?.startsWith("fence:") && profile.id === "fence-run")) : undefined;
    const applications = candidates.filter(profile => profile.program);
    const configured = (options.mode ? candidates : catalog.profiles).find(profile => profile.default);
    const preferred = known ?? clicked ?? configured
      ?? (mode === "run" && applications.length === 1 ? applications[0] : undefined)
      ?? (candidates.length === 1 ? candidates[0] : undefined);
    const automatic = preferred && canChoose(preferred, mode, catalog) ? preferred : undefined;
    const exact = options.profileId === undefined ? undefined : candidates.find(profile => profile.id === options.profileId);
    if (options.profileId !== undefined && !exact) throw new Error("This profile is no longer available for this action. Reopen Launch profiles.");
    const choice = exact ? {profile: exact, mode} : !options.choose && !unavailable && automatic ? { profile: automatic, mode }
      : await choose(anchor, catalog, undefined, options.contextLabel,
        unavailable ? "The previous profile is unavailable in this project version. Choose another target." : undefined,
        options.mode, query);
    if(!choice)return;
    if(options.isCurrent && !options.isCurrent())throw new Error("The displayed code changed. Open Launch profiles again after saving or reloading it.");
    if ("process" in choice) {
      if (!supportsDebugProtocol(catalog)) throw new Error(debugProtocolNotice);
      onDebug({ id: transientAttachId, fingerprint: catalog.fingerprint,
        name: `Attach to PID ${choice.process.pid}`, attach_process: choice.process });
      return;
    }
    const selection = {id:choice.profile.id,fingerprint:catalog.fingerprint};
    if (choice.mode === "debug") {
      if (!supportsDebugProtocol(catalog)) throw new Error(debugProtocolNotice);
      if (!choice.profile.attach) remembered.set(memory(choice.mode), choice.profile.id);
      onDebug({...selection,name:choice.profile.name});
    }
    else {
      const session=await request<{id:string;title:string}>("POST","/api/launch-profiles/run",{...query,profile:selection});
      if (options.isCurrent?.() === false) return;
      remembered.set(memory(choice.mode), choice.profile.id);
      options.onRun?.(session.id);
      const route = choice.profile.browser_on_listen;
      if (typeof route === "string") showTerminalRequest(session.id,session.title,{browserOnListen:route});
      else showTerminalRequest(session.id,session.title);
    }
  } catch(e) { await choose(anchor, undefined, e instanceof Error ? e.message : String(e), options.contextLabel, undefined, options.mode); }
  finally {pending.delete(key);}
}

function AttachProcessFields({ languages, discoveryLanguages, load, attach }: {
  languages: string[];
  discoveryLanguages: string[];
  load: (language: string) => Promise<RunningProcess[]>;
  attach: (process: ProcessTarget) => void;
}) {
  const [language, setLanguage] = useState(languages[0]);
  const [pidText, setPidText] = useState("");
  const [selected, setSelected] = useState<RunningProcess | null>(null);
  const [processes, setProcesses] = useState<RunningProcess[] | null>(null);
  const [loading, setLoading] = useState(false);
  const [error, setError] = useState("");
  const requestId = useRef(0);
  useEffect(() => () => { requestId.current++; }, []);
  const read = async () => {
    const current = ++requestId.current;
    setLoading(true);
    setError("");
    setSelected(null);
    setPidText("");
    setProcesses(null);
    try {
      const rows = await load(language);
      if (current === requestId.current) setProcesses(rows);
    } catch (error) {
      if (current === requestId.current) setError(error instanceof Error ? error.message : String(error));
    } finally {
      if (current === requestId.current) setLoading(false);
    }
  };
  const pid = /^\d+$/.test(pidText) ? Number(pidText) : 0;
  const valid = Number.isInteger(pid) && pid > 0 && pid <= 0xffffffff;
  const languageNames: Record<string, string> = { csharp: "C#", fsharp: "F#", vb: "Visual Basic" };
  return <form className="launch-profile-option" onSubmit={event => {
    event.preventDefault();
    if (valid) attach({ pid, language, ...(selected ? { start_time: selected.start_time } : {}) });
  }}>
    <label>Process language <select value={language} onChange={event => {
      requestId.current++;
      setLanguage(event.target.value);
      setProcesses(null);
      setSelected(null);
      setPidText("");
      setLoading(false);
      setError("");
    }}>
      {languages.map(value => <option key={value} value={value}>{languageNames[value] ?? value}</option>)}
    </select></label>
    {discoveryLanguages.includes(language) && <button type="button" disabled={loading} onClick={() => void read()}>
      {loading ? "Reading processes…" : "Find running processes"}
    </button>}
    {error && <p role="status">{error}</p>}
    {processes && (processes.length ? <label>Running process <select value={selected?.pid ?? ""} onChange={event => {
      const process = processes.find(row => row.pid === Number(event.target.value)) ?? null;
      setSelected(process);
      setPidText(process ? String(process.pid) : "");
    }}>
      <option value="">Choose process</option>
      {processes.map(process => <option key={process.pid} value={process.pid}>{process.name} · PID {process.pid}</option>)}
    </select></label> : <p role="status">No matching running processes found.</p>)}
    <label>Process ID <input inputMode="numeric" value={pidText} onChange={event => {
      setSelected(null);
      setPidText(event.target.value);
    }} /></label>
    <span className="muted">External source revision unverified</span>
    <button type="submit" disabled={!valid}>Attach to process</button>
  </form>;
}

/** Workspace overlay: filter the already resolved choices without altering their launch receipts. */
export function LaunchProfiles() {
  const state = useSyncExternalStore(subscribe,()=>picker,()=>null);
  const panel=useRef<HTMLDivElement>(null);
  const modes: LaunchMode[] = state?.mode ? [state.mode] : ["run", "debug"];
  const candidates = state?.catalog?.profiles.filter(profile => !state.mode || canChoose(profile, state.mode, state.catalog!)) ?? [];
  const [filter, setFilter] = useState<{picker: Picker | null; text: string}>({picker: null, text: ""});
  const search = useRef<HTMLInputElement>(null);
  const text = filter.picker === state ? filter.text : "";
  const tokens = text.toLowerCase().trim().split(/\s+/).filter(Boolean);
  const profiles = candidates.filter(profile => tokens.every(token => profile.name.toLowerCase().includes(token)));
  const searchable = candidates.length > 1;
  const onlyMatch = tokens.length > 0 && profiles.length === 1 ? profiles[0] : undefined;
  const languages = state?.mode !== "run" && state?.catalog && supportsDebugProtocol(state.catalog)
    ? state.catalog.process_attach_languages ?? [] : [];
  const title = state?.mode === "run" ? "Run profiles" : state?.mode === "debug" ? "Debug profiles" : "Launch profiles";
  useEffect(() => {
    if (state) (search.current ?? panel.current?.querySelector("button"))?.focus();
  }, [state]);
  useEffect(()=>()=>{picker?.settle(null);},[]);
  const capture = useMemo(() => crypto.randomUUID(), [state]);
  const revision = useUiRevision(() => capture);
  useUiReading("launch profile picker", state ? { filter: text, notice: state.notice ?? null, error: state.error ?? null,
    viewed: state.catalog?.viewed ?? null, context: state.contextLabel ?? "Latest compatible project", configuration: state.catalog?.configuration ?? null,
    profiles: profiles.map(profile => ({ id: profile.id, name: profile.name, origin: profile.origin, default: profile.default,
      displayed_command: profile.attach ? attachLabel(profile.attach) : profile.program ?? profile.command.join(" "), can_debug: profile.can_debug, can_run: canRun(profile) })),
    scope: "Displayed picker metadata only. Selecting a profile requests launch; it does not attest process startup or debugging success." } : { open: false });
  useUiCommands(state ? [
    { key: "launch-picker:close", command: { label: "Close launch profiles", parent: "launch-profiles", subject: "launch-profiles:visibility", parameters: {}, prerequisites: [],
      read: () => ({ revision: revision(), enabled: true }), execute: async () => { state.settle(null); return { status: "completed", value: { dismissal_requested: true, launched: false } }; } } },
    ...profiles.flatMap(profile => modes.map(mode => ({ key: `launch-picker:${profile.id}:${mode}`, command: {
      label: `${mode === "run" ? "Run" : "Debug"} ${profile.name}`, parent: "launch-profiles", subject: "launch-profiles:selection", parameters: {}, prerequisites: ["Launch resolves against the captured project and profile fingerprint"],
      read: () => ({ revision: revision(), enabled: canChoose(profile, mode, state.catalog!), ...(mode === "run"&&!canRun(profile)?{reason:"This profile has no Run command."}:mode === "debug"&&!supportsDebugProtocol(state.catalog!)?{reason:debugProtocolNotice}:!profile.can_debug && mode === "debug" ? { reason: "This command profile supports Run; choose an application profile to debug." } : {}) }),
      execute: async () => { if (!canChoose(profile, mode, state.catalog!)) throw new Error("This launch mode is unavailable."); state.settle({ profile, mode }); return { status: "completed" as const, value: { selection_requested: true, mode, profile: profile.id, launch_completed: false } }; },
    } }))),
  ] : []);
  if(!state)return null;
  const left=Math.max(8,Math.min((state.anchor?.right ?? window.innerWidth)-400,window.innerWidth-416));
  const top=Math.max(8,Math.min(state.anchor?.top ?? 80,window.innerHeight-300));
  return createPortal(<div className="launch-profile-backdrop" onMouseDown={e=>{if(e.target===e.currentTarget)state.settle(null);}}>
    <div ref={panel} className="launch-profile-picker" role="dialog" aria-label={title} style={{left,top}}
      onKeyDown={e=>{if(e.key==="Escape"){e.stopPropagation();state.settle(null);}}}>
      <header><strong>{title}</strong><button type="button" aria-label="Close launch profiles" onClick={()=>state.settle(null)}>×</button></header>
      {state.notice && <p role="status">{state.notice}</p>}
      {state.error && <p role="alert">{state.error}</p>}
      {state.catalog && <>
        {!!launchCatalogNotices(state.catalog).length&&<section aria-label="Launch source notices"><strong>Source inventory notices</strong>{launchCatalogNotices(state.catalog).map((notice,index)=><p key={index} role="status">{notice}</p>)}</section>}
        {state.mode !== "run" && !supportsDebugProtocol(state.catalog)&&<p role="status">{debugProtocolNotice}</p>}
        <p className="muted">For {state.catalog.viewed} · {state.contextLabel ?? "Latest compatible project"}</p>
        {searchable && <input ref={search} type="search" aria-label="Filter launch profiles"
          placeholder="Filter launch profiles" value={text} style={{width: "100%"}}
          onChange={event => setFilter({picker: state, text: event.currentTarget.value})}
          onKeyDown={event => {
            if (event.key !== "Enter" || event.nativeEvent.isComposing || !state.mode || !onlyMatch || onlyMatch.attach) return;
            event.preventDefault();
            state.settle({profile: onlyMatch, mode: state.mode});
          }}/>}
        {candidates.length > 0 && !profiles.length && <p role="status">No matching profiles.</p>}
        {!candidates.length && !languages.length && <p>No launch targets found. Check {state.catalog.origin ?? state.catalog.configuration}.</p>}
        {profiles.map(profile=><section key={profile.id} className="launch-profile-option">
          <strong>{profile.name}</strong><span className="muted">{profile.origin}{profile.default?" · default":""}</span>
          <code>{profile.attach ? attachLabel(profile.attach) : profile.program ?? profile.command.join(" ")}</code>
          <span>{modes.filter(mode => mode !== "run" || profile.id !== "fence-debug").map(mode =>
            <button key={mode} type="button" disabled={!canChoose(profile, mode, state.catalog!)}
              onClick={() => state.settle({ profile, mode })}>{mode === "run" ? "Run" : "Debug"} {profile.name}</button>)}</span>
        </section>)}
        {languages.length > 0 && <AttachProcessFields key={capture} languages={languages}
          discoveryLanguages={state.catalog.process_discovery_languages ?? []}
          load={async language => {
            const catalog = await request<Catalog>("POST", "/api/launch-profiles", { ...state.query, inspect_processes_for: language });
            if (catalog.fingerprint !== state.catalog?.fingerprint) throw new Error("The project changed. Reopen Debug profiles before attaching.");
            return catalog.processes ?? [];
          }}
          attach={process => state.settle({ process })} />}
        <p className="muted">Manual profiles: {state.catalog.configuration} in this project. A declared document must construct this file in its project.</p>
      </>}
    </div>
  </div>,document.body);
}
