<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/debug/launchProfiles.tsx

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-1a7a9a03aa8d"></a>
## `apps/web/src/debug/launchProfiles.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Captured reading surfaces share owned native actions](../../../../../guarantees/agent/scoped-reading-surfaces-share-native-actions/contract.md), [Launch profiles choose targets within the viewed project](../../../../../guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project/contract.md).

<a id="f-1a7a9a03aa8d-LaunchSelection"></a>
### `LaunchSelection`

<storycode:copy id="f-1a7a9a03aa8d-LaunchSelection">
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
</storycode:copy>
<a id="f-1a7a9a03aa8d-LaunchQuery"></a>
### `LaunchQuery`

<storycode:copy id="f-1a7a9a03aa8d-LaunchQuery">
export interface LaunchQuery { uri: string; project?: string; program?: string; expected_source?: string; expected_document?: string }
</storycode:copy>
<a id="f-1a7a9a03aa8d-LaunchProfile"></a>
### `LaunchProfile`

An endpoint attach profile uses the existing chooser and Debug controls. Its
compact row names the loopback port and unverified external source revision.
Run is unavailable in both the visual button and the action bridge; the engine
also refuses that route before spawning anything.

<storycode:copy id="f-1a7a9a03aa8d-LaunchProfile">
export interface LaunchProfile {
  attach?: {port:number;arguments:Record<string,unknown>} | {pid:number;language:string};
  browser_on_listen?: string;
  declaration?: {path:string; section:string; key:string; identity_field?:string; label:string};
  id: string; name: string; origin: string; program: string | null; command: string[];
  args: string[]; env: Record<string,string>; cwd: string; build: string[]; default: boolean; can_debug: boolean; can_run?: boolean;
}
</storycode:copy>
<a id="f-1a7a9a03aa8d-Catalog"></a>
### `Catalog`

Startup identity correlation requires protocol 3. Read-only catalog negotiation happens before any Start effect; old engines still expose Run and readable code. The actual hook rechecks rather than trusting picker metadata.

<storycode:copy id="f-1a7a9a03aa8d-Catalog">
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
</storycode:copy>
<a id="f-1a7a9a03aa8d-Choice"></a>
### `Choice`

<storycode:copy id="f-1a7a9a03aa8d-Choice">
export type LaunchMode = "run" | "debug";
type Choice = { profile: LaunchProfile; mode: LaunchMode } | { process: ProcessTarget };
function attachLabel(attach: NonNullable<LaunchProfile["attach"]>): string {
  const target = "port" in attach ? `loopback port ${attach.port}` : `local PID ${attach.pid} · ${attach.language}`;
  return `Attach · ${target} · external source revision unverified`;
}
const canRun = (profile: LaunchProfile) => !profile.attach && (profile.can_run ?? profile.id !== "fence-debug");
const canChoose = (profile: LaunchProfile, mode: LaunchMode, catalog: Catalog) =>
  mode === "run" ? canRun(profile) : profile.can_debug && supportsDebugProtocol(catalog);
</storycode:copy>
<a id="f-1a7a9a03aa8d-Picker"></a>
### `Picker`

<storycode:copy id="f-1a7a9a03aa8d-Picker">
interface Picker { mode?: LaunchMode; query?: LaunchQuery; notice?: string; contextLabel?: string; catalog?: Catalog; error?: string; settle: (value: Choice | null) => void; anchor: DOMRect | null }
</storycode:copy>
<a id="f-1a7a9a03aa8d-picker"></a>
### `picker`

<storycode:copy id="f-1a7a9a03aa8d-picker">
let picker: Picker | null = null;
</storycode:copy>
<a id="f-1a7a9a03aa8d-listeners"></a>
### `listeners`

<storycode:copy id="f-1a7a9a03aa8d-listeners">
const listeners = new Set<() => void>();
</storycode:copy>
<a id="f-1a7a9a03aa8d-emit"></a>
### `emit`

<storycode:copy id="f-1a7a9a03aa8d-emit">
const emit = () => { for (const listener of listeners) listener(); };
</storycode:copy>
<a id="f-1a7a9a03aa8d-subscribe"></a>
### `subscribe`

<storycode:copy id="f-1a7a9a03aa8d-subscribe">
const subscribe = (listener: () => void) => { listeners.add(listener); return () => {listeners.delete(listener);}; };
</storycode:copy>
<a id="f-1a7a9a03aa8d-remembered"></a>
### `remembered`

<storycode:copy id="f-1a7a9a03aa8d-remembered">
const remembered = new Map<string,string>();
</storycode:copy>
<a id="f-1a7a9a03aa8d-pending"></a>
### `pending`

<storycode:copy id="f-1a7a9a03aa8d-pending">
const pending = new Set<string>();
</storycode:copy>
<a id="f-1a7a9a03aa8d-choose"></a>
### `choose`

<storycode:copy id="f-1a7a9a03aa8d-choose">
function choose(anchor: DOMRect | null, catalog?: Catalog, error?: string, contextLabel?: string,
  notice?: string, mode?: LaunchMode, query?: LaunchQuery): Promise<Choice | null> {
  picker?.settle(null);
  return new Promise(resolve => {
    const current: Picker = {catalog,error,anchor,contextLabel,notice,mode,query,settle:value=>{if(picker===current){picker=null;emit();}resolve(value);}};
    picker=current;emit();
  });
}

</storycode:copy>
<a id="f-1a7a9a03aa8d-launchWithProfiles"></a>
### `launchWithProfiles`

Simple UI gutter gestures identify a program. A prior profile for that same source and program takes precedence when it is still available. If it disappeared, the picker asks for a new choice before starting another target. Keep profile fingerprint and displayed-source checks before launch. A manifest gutter action scopes the overlay by its declaration path. A provider supplies a JSON section and key, or an ID field for entries in an array. The editor joins these declarations to source offsets without depending on the tool that runs them.

<storycode:copy id="f-1a7a9a03aa8d-launchWithProfiles">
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

</storycode:copy>
<a id="f-1a7a9a03aa8d-LaunchProfiles"></a>
### `LaunchProfiles`

Workspace overlay: it never inserts editor rows or creates a second debugger.

<storycode:copy id="f-1a7a9a03aa8d-LaunchProfiles">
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
</storycode:copy>

### Assemble `apps/web/src/debug/launchProfiles.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/debug/launchProfiles.tsx"><storycode:paste select="#f-1a7a9a03aa8d-LaunchSelection"/><storycode:paste select="#f-1a7a9a03aa8d-LaunchQuery"/><storycode:paste select="#f-1a7a9a03aa8d-LaunchProfile"/><storycode:paste select="#f-1a7a9a03aa8d-Catalog"/><storycode:paste select="#f-1a7a9a03aa8d-Choice"/><storycode:paste select="#f-1a7a9a03aa8d-Picker"/><storycode:paste select="#f-1a7a9a03aa8d-picker"/><storycode:paste select="#f-1a7a9a03aa8d-listeners"/><storycode:paste select="#f-1a7a9a03aa8d-emit"/><storycode:paste select="#f-1a7a9a03aa8d-subscribe"/><storycode:paste select="#f-1a7a9a03aa8d-remembered"/><storycode:paste select="#f-1a7a9a03aa8d-pending"/><storycode:paste select="#f-1a7a9a03aa8d-choose"/><storycode:paste select="#f-1a7a9a03aa8d-launchWithProfiles"/><storycode:paste select="#f-1a7a9a03aa8d-LaunchProfiles"/></storycode:file>


## Exercise this mechanism

The test module below imports this implementation directly. Keep the assertions with the mechanism they exercise; passing reconstruction alone does not show those assertions ran.

<a id="output-af7d3cd605b8"></a>
## `apps/web/src/debug/launchProfiles.test.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Captured reading surfaces share owned native actions](../../../../../guarantees/agent/scoped-reading-surfaces-share-native-actions/contract.md), [Launch profiles choose targets within the viewed project](../../../../../guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project/contract.md).

<a id="f-af7d3cd605b8-expression_statement"></a>
### `expression_statement`

<storycode:copy id="f-af7d3cd605b8-expression_statement">
// Guarantee: docs/guarantees/agent/scoped-reading-surfaces-share-native-actions.md
import {act,cleanup,fireEvent,render,screen,waitFor} from "@testing-library/react";
import {afterEach,beforeEach,expect,it,vi} from "vitest";
import {request} from "../api/client";
import {showTerminalRequest} from "../lib/revealLine";
import {LaunchProfiles,launchWithProfiles,readLaunchProfileLines,withDebugProtocol,type LaunchProfile} from "./launchProfiles";
vi.mock("../api/client",()=>({request:vi.fn()}));
</storycode:copy>
<a id="f-af7d3cd605b8-expression_statement-2"></a>
### `expression_statement`

<storycode:copy id="f-af7d3cd605b8-expression_statement-2">
vi.mock("../lib/revealLine",()=>({showTerminalRequest:vi.fn()}));
</storycode:copy>
<a id="f-af7d3cd605b8-profile"></a>
### `profile`

<storycode:copy id="f-af7d3cd605b8-profile">
const profile=(id:string,debug=true):LaunchProfile=>({id,name:id,origin:"application",program:"app.py",command:[],args:[],env:{},cwd:".",build:[],default:false,can_debug:debug});
</storycode:copy>
<a id="f-af7d3cd605b8-workspace"></a>
### `workspace`

<storycode:copy id="f-af7d3cd605b8-workspace">
let workspace=0;
</storycode:copy>
<a id="f-af7d3cd605b8-catalog"></a>
### `catalog`

<storycode:copy id="f-af7d3cd605b8-catalog">
const catalog=(profiles:LaunchProfile[],fingerprint="one")=>({debug_protocol:3,profiles,fingerprint,viewed:"library.py",workspace:`/test/${workspace}`,configuration:".hick-launch.json"});
</storycode:copy>
<a id="f-af7d3cd605b8-expression_statement-3"></a>
### `expression_statement`

<storycode:copy id="f-af7d3cd605b8-expression_statement-3">
beforeEach(()=>{workspace++;vi.clearAllMocks();});
</storycode:copy>
<a id="f-af7d3cd605b8-expression_statement-4"></a>
### `expression_statement`

<storycode:copy id="f-af7d3cd605b8-expression_statement-4">
afterEach(()=>{cleanup();});

it("refuses old-daemon direct startup without effects and leaves picker Run usable",async()=>{
 const effect=vi.fn();vi.mocked(request).mockResolvedValue({...catalog([profile("app")]),debug_protocol:undefined});
 await expect(withDebugProtocol({uri:"hick:///app.py"},effect)).rejects.toThrow("protocol 3");expect(effect).not.toHaveBeenCalled();
 render(<LaunchProfiles/>);const pending=launchWithProfiles({uri:"hick:///app.py"},effect);await screen.findByRole("button",{name:"Run app"});expect((screen.getByRole("button",{name:"Debug app"}) as HTMLButtonElement).disabled).toBe(true);
 fireEvent.click(screen.getByRole("button",{name:"Close launch profiles"}));await pending;expect(effect).not.toHaveBeenCalled();
});

it.each([
 [{port:5678,arguments:{}}, "loopback port 5678"],
 [{pid:12345,language:"csharp"}, "local PID 12345 · csharp"],
])("shows explicit attach source limits and makes attach Debug-only",async(attach,target)=>{
 const endpoint={...profile("external"),program:null,attach};
 vi.mocked(request).mockResolvedValue(catalog([endpoint]));
 render(<LaunchProfiles/>);const start=vi.fn();let pending!:Promise<void>;
 act(()=>{pending=launchWithProfiles({uri:"hick:///app.py"},start,{choose:true});});
 const button=await screen.findByRole("button",{name:"Debug external"});
 expect(screen.getByText(`Attach · ${target} · external source revision unverified`)).toBeTruthy();
 expect((screen.getByRole("button",{name:"Run external"}) as HTMLButtonElement).disabled).toBe(true);
 fireEvent.click(button);await pending;
 expect(start).toHaveBeenLastCalledWith({id:"external",fingerprint:"one",name:"external"});
 expect(request).not.toHaveBeenCalledWith("POST","/api/launch-profiles/run",expect.anything());
});
</storycode:copy>
<a id="f-af7d3cd605b8-expression_statement-5"></a>
### `expression_statement`

<storycode:copy id="f-af7d3cd605b8-expression_statement-5">
it("attaches a one-off PID through the Debug chooser", async () => {
  vi.mocked(request).mockResolvedValue({...catalog([]), process_attach_languages: ["csharp", "fsharp", "vb"]});
  render(<LaunchProfiles />);
  const start = vi.fn();
  let pending!: Promise<void>;
  act(() => { pending = launchWithProfiles({uri: "hick:///App.cs"}, start, {choose: true, mode: "debug"}); });
  const attach = await screen.findByRole("button", {name: "Attach to process"}) as HTMLButtonElement;
  expect(attach.disabled).toBe(true);
  fireEvent.change(screen.getByLabelText("Process ID"), {target: {value: "4294967296"}});
  expect(attach.disabled).toBe(true);
  fireEvent.change(screen.getByLabelText("Process language"), {target: {value: "fsharp"}});
  fireEvent.change(screen.getByLabelText("Process ID"), {target: {value: "12345"}});
  fireEvent.click(attach);
  await pending;
  expect(start).toHaveBeenCalledWith({id: "transient-process-attach", name: "Attach to PID 12345",
    fingerprint: "one", attach_process: {pid: 12345, language: "fsharp"}});
  expect(request).not.toHaveBeenCalledWith("POST", "/api/launch-profiles/run", expect.anything());
});

it("looks up running processes only on request and retains the selected start identity", async () => {
  const catalogResponse = {...catalog([]), process_attach_languages: ["csharp"], process_discovery_languages: ["csharp"]};
  vi.mocked(request).mockImplementation(async (_method, _path, body) => ({
    ...catalogResponse,
    processes: (body as {inspect_processes_for?: string}).inspect_processes_for
      ? [{pid: 4072, name: "orders", start_time: "87654321"}] : null,
  }) as never);
  render(<LaunchProfiles />);
  const start = vi.fn();
  let pending!: Promise<void>;
  act(() => { pending = launchWithProfiles({uri: "hick:///App.cs"}, start, {choose: true, mode: "debug"}); });
  const find = await screen.findByRole("button", {name: "Find running processes"});
  expect(screen.queryByLabelText("Running process")).toBeNull();
  fireEvent.click(find);
  const running = await screen.findByLabelText("Running process");
  fireEvent.change(running, {target: {value: "4072"}});
  fireEvent.click(screen.getByRole("button", {name: "Attach to process"}));
  await pending;
  expect(start).toHaveBeenCalledWith(expect.objectContaining({
    attach_process: {pid: 4072, language: "csharp", start_time: "87654321"},
  }));
});

// Guarantee: docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md
it("anchors supported launch modes to matching saved JSONC property names", async () => {
  const origin = "Properties/launchSettings.json";
  const source = '{\n // "Wrong": {} 👋\n "profiles": {\n "Local\\u0020web": {"url":"http://localhost"},\n },\n}';
  const query = {uri: `hick:///${origin}`, expected_source: source};
  vi.mocked(request).mockResolvedValue(catalog([
    {...profile("local"), origin, declaration: {path: origin, section: "profiles", key: "Local web", label: "Local web"}, can_debug: false},
    {...profile("other"), declaration: {path: "Other/Properties/launchSettings.json", section: "profiles", key: "Local web", label: "Local web"}},
    {...profile("comment"), origin, declaration: {path: origin, section: "profiles", key: "Wrong", label: "Wrong"}},
  ]));
  const rows = await readLaunchProfileLines(query, origin, source);
  expect(rows).toEqual([{at: source.indexOf('"Local'), mode: "run", id: "local", name: "Local web"}]);
  expect(request).toHaveBeenCalledWith("POST", "/api/launch-profiles", query);
});

it("joins generic launch configurations by ID and package scripts by name", async () => {
  const config = ".hick-launch.json", manifest = "web/package.json";
  const manual = '{"version":1,"profiles":[{"name":"Named run","id":"run-id"}]}';
  const scripts = '{"scripts":{"start":"node app.js"}}';
  vi.mocked(request).mockResolvedValue(catalog([
    {...profile("run-id"), origin: config, declaration: {path: config, section: "profiles", identity_field: "id", key: "run-id", label: "Named run"}},
    {...profile("npm:start", false), origin: "package script", declaration: {path: manifest, section: "scripts", key: "start", label: "start"}},
  ]));
  expect(await readLaunchProfileLines({uri: `hick:///${config}`}, config, manual)).toEqual([
    {at: manual.indexOf('"id"'), mode: "run", id: "run-id", name: "Named run"},
    {at: manual.indexOf('"id"'), mode: "debug", id: "run-id", name: "Named run"},
  ]);
  expect(await readLaunchProfileLines({uri: `hick:///${manifest}`}, manifest, scripts)).toEqual([
    {at: scripts.indexOf('"start"'), mode: "run", id: "npm:start", name: "start"},
  ]);
});

it("refuses a stale line action without launching a different profile", async () => {
  render(<LaunchProfiles />);
  vi.mocked(request).mockResolvedValue(catalog([profile("replacement")]));
  const debug = vi.fn();
  let pending!: Promise<void>;
  act(() => { pending = launchWithProfiles({uri: "hick:///launchSettings.json"}, debug,
    {profileId: "removed", mode: "debug"}); });
  expect((await screen.findByRole("alert")).textContent).toContain("This profile is no longer available");
  expect(debug).not.toHaveBeenCalled();
  fireEvent.click(screen.getByRole("button", {name: "Close launch profiles"}));
  await pending;
});

it("shows only profiles declared by the viewed settings document", async () => {
  const origin = "App/Properties/launchSettings.json";
  vi.mocked(request).mockResolvedValue(catalog([
    {...profile("wanted"), origin},
    {...profile("other"), origin: "Other/Properties/launchSettings.json"},
  ]));
  render(<LaunchProfiles />);
  const start = vi.fn();
  let pending!: Promise<void>;
  act(() => { pending = launchWithProfiles({uri: `hick:///${origin}`, expected_source: "saved"}, start, {choose: true, origin}); });
  const debug = await screen.findByRole("button", {name: "Debug wanted"});
  expect(screen.queryByRole("button", {name: "Debug other"})).toBeNull();
  fireEvent.click(debug);
  await pending;
  expect(start).toHaveBeenCalledWith({id: "wanted", fingerprint: "one", name: "wanted"});
});

it("uses the one discovered app while keeping the viewed library as the debug source",async()=>{
  vi.mocked(request).mockResolvedValue(catalog([profile("greeting")]));
  const start=vi.fn();
  await launchWithProfiles({uri:"hick-project:///a/library.py"},start);
  expect(start).toHaveBeenCalledWith({id:"greeting",fingerprint:"one",name:"greeting"});
  expect(request).toHaveBeenCalledWith("POST","/api/launch-profiles",{uri:"hick-project:///a/library.py"});
});
</storycode:copy>
<a id="f-af7d3cd605b8-expression_statement-6"></a>
### Launch the clicked source and recheck the saved revision

A Run click selects a matching program even if the project names a different
default. A choice shown while the source was current expires after an edit. The
browser witnesses check the selected profile fingerprint and terminal callback.

<storycode:copy id="f-af7d3cd605b8-expression_statement-6">
// Guarantee: docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md
it("runs the clicked source even when a different profile is the default", async () => {
  vi.mocked(request).mockImplementation(async (_method, path) => path === "/api/launch-profiles"
    ? catalog([{...profile("other"), program: "other.py", default: true}, {...profile("clicked"), can_run: true}])
    : { id: "terminal", title: "Run clicked" });
  const query = { uri: "hick:///source.md", program: "app.py", expected_document: "saved source" };
  const debug = vi.fn(), output = vi.fn();
  await launchWithProfiles(query, debug, { mode: "run", onRun: output });
  expect(request).toHaveBeenCalledWith("POST", "/api/launch-profiles/run", {
    ...query, profile: { id: "clicked", fingerprint: "one" },
  });
  expect(debug).not.toHaveBeenCalled();
  expect(output).toHaveBeenCalledWith("terminal");
  expect(showTerminalRequest).toHaveBeenCalledWith("terminal", "Run clicked");
});

it("offers only runnable profiles and rechecks the source before sending Run", async () => {
  vi.mocked(request).mockResolvedValue(catalog([
    {...profile("alpha"), program: "alpha.py", can_run: true},
    {...profile("beta"), program: "beta.py", can_run: true},
    {...profile("debug-only"), can_run: false},
  ]));
  render(<LaunchProfiles />);
  let current = true;
  const debug = vi.fn();
  let pending!: Promise<void>;
  act(() => { pending = launchWithProfiles({ uri: "hick:///library.py" }, debug, {
    mode: "run", isCurrent: () => current,
  }); });
  const run = await screen.findByRole("button", { name: "Run beta" });
  expect(screen.getByRole("dialog", { name: "Run profiles" })).toBeTruthy();
  expect(screen.queryByText("debug-only")).toBeNull();
  expect(screen.queryByRole("button", { name: "Debug beta" })).toBeNull();
  current = false;
  fireEvent.click(run);
  expect((await screen.findByRole("alert")).textContent).toContain("displayed code changed");
  fireEvent.click(screen.getByRole("button", { name: "Close launch profiles" }));
  await pending;
  expect(request).toHaveBeenCalledTimes(1);
  expect(debug).not.toHaveBeenCalled();
});

it("starts the clicked Simple UI program among several applications without a picker",async()=>{
  vi.mocked(request).mockResolvedValue(catalog([{...profile("other"),program:"other.py",default:true},profile("clicked")]));
  render(<LaunchProfiles/>); const start=vi.fn();
  await launchWithProfiles({uri:"hick:///source.md",program:"app.py"},start,{preferProgram:true});
  expect(start).toHaveBeenCalledWith({id:"clicked",fingerprint:"one",name:"clicked"});
  expect(screen.queryByRole("dialog")).toBeNull();
});
it("shows an overlay choice for ambiguous targets and remembers the profile without its old project version",async()=>{
  vi.mocked(request).mockResolvedValue(catalog([profile("a"),profile("b")]));
  render(<LaunchProfiles/>);
  const start=vi.fn();let pending!:Promise<void>;
  act(()=>{pending=launchWithProfiles({uri:"hick-project:///old/library.py"},start);});
  const button=await screen.findByRole("button",{name:"Debug b"});
  expect(screen.getByRole("dialog").closest(".cm-content")).toBeNull();
  expect(start).not.toHaveBeenCalled();
  fireEvent.click(button);await pending;
  expect(start).toHaveBeenLastCalledWith({id:"b",fingerprint:"one",name:"b"});
  vi.mocked(request).mockResolvedValue(catalog([profile("a"),profile("b")],"new-project"));
  await launchWithProfiles({uri:"hick-project:///new/library.py"},start);
  expect(start).toHaveBeenLastCalledWith({id:"b",fingerprint:"new-project",name:"b"});
});
</storycode:copy>
<a id="f-af7d3cd605b8-expression_statement-7"></a>
### `expression_statement`

<storycode:copy id="f-af7d3cd605b8-expression_statement-7">
it("reuses a chosen Run profile before an inferred application and requires a choice if it disappears", async () => {
  const query = {uri: "hick:///app.py", program: "app.py"};
  const inferred = profile("inferred");
  const explicit = {...profile("custom"), program: null, command: ["runner"]};
  let reading = catalog([inferred, explicit]);
  vi.mocked(request).mockImplementation(async (_method, path) => path === "/api/launch-profiles"
    ? reading : {id: "term1", title: "Run custom"});
  render(<LaunchProfiles />);
  const debug = vi.fn();
  let pending!: Promise<void>;
  act(() => { pending = launchWithProfiles(query, debug, {choose: true, mode: "run"}); });
  fireEvent.click(await screen.findByRole("button", {name: "Run custom"}));
  await pending;
  reading = catalog([inferred, explicit], "latest");
  await launchWithProfiles(query, debug, {mode: "run"});
  expect(request).toHaveBeenLastCalledWith("POST", "/api/launch-profiles/run", {
    ...query, profile: {id: "custom", fingerprint: "latest"},
  });
  await launchWithProfiles(query, debug, {mode: "debug"});
  expect(debug).toHaveBeenLastCalledWith({id: "inferred", fingerprint: "latest", name: "inferred"});
  reading = catalog([inferred], "removed");
  act(() => { pending = launchWithProfiles(query, debug, {mode: "run"}); });
  expect(await screen.findByText(/previous profile is unavailable/)).toBeTruthy();
  expect(request).not.toHaveBeenCalledWith("POST", "/api/launch-profiles/run", expect.objectContaining({
    profile: expect.objectContaining({fingerprint: "removed"}),
  }));
  fireEvent.click(screen.getByRole("button", {name: "Close launch profiles"}));
  await pending;
});
it("uses a saved profile from a fresh catalog on the first Run action", async () => {
  const query = {uri: "hick:///app.py", program: "app.py"};
  const explicit = {...profile("persisted"), program: null, command: ["runner"]};
  const reading = {...catalog([profile("inferred"), explicit]), previous_profiles: {run: "persisted"}};
  vi.mocked(request).mockImplementation(async (_method, path) => path === "/api/launch-profiles"
    ? reading : {id: "term1", title: "Run persisted"});
  render(<LaunchProfiles />);
  await launchWithProfiles(query, vi.fn(), {mode: "run"});
  expect(request).toHaveBeenLastCalledWith("POST", "/api/launch-profiles/run", {
    ...query, profile: {id: "persisted", fingerprint: "one"},
  });
});
it("filters a long launch list by profile name and starts a single match only on Enter", async () => {
  const checked = {...profile("checked"), name: "Service · net10.0 · Checked · Lab x64"};
  const release = {...profile("release"), name: "Service · net10.0 · Release · Lab x64"};
  vi.mocked(request).mockResolvedValue(catalog([checked, release], "current"));
  render(<LaunchProfiles />);
  const start = vi.fn();
  const query = {uri: "hick:///Service.cs"};
  let pending!: Promise<void>;
  act(() => { pending = launchWithProfiles(query, start, {choose: true, mode: "debug"}); });
  const filter = await screen.findByRole("searchbox", {name: "Filter launch profiles"});
  expect(document.activeElement).toBe(filter);
  fireEvent.change(filter, {target: {value: "lab wrong"}});
  expect(screen.getByText("No matching profiles.")).toBeTruthy();
  fireEvent.keyDown(filter, {key: "Enter"});
  expect(start).not.toHaveBeenCalled();
  fireEvent.change(filter, {target: {value: "X64 net10 CHECKED"}});
  expect(screen.getByRole("button", {name: "Debug " + checked.name})).toBeTruthy();
  expect(screen.queryByRole("button", {name: "Debug " + release.name})).toBeNull();
  expect(start).not.toHaveBeenCalled();
  fireEvent.keyDown(filter, {key: "Enter"});
  await pending;
  expect(start).toHaveBeenCalledWith({id: "checked", fingerprint: "current", name: checked.name});

  act(() => { pending = launchWithProfiles(query, start, {choose: true, mode: "debug"}); });
  expect((await screen.findByRole("searchbox") as HTMLInputElement).value).toBe("");
  fireEvent.click(screen.getByRole("button", {name: "Close launch profiles"}));
  await pending;
});
it("runs command profiles through the terminal route and does not pretend they support Debug",async()=>{
  vi.mocked(request).mockImplementation(async(_method,path)=>path==="/api/launch-profiles"?catalog([profile("tests",false)]):{id:"term1",title:"Run tests"});
  render(<LaunchProfiles/>);const start=vi.fn();let pending!:Promise<void>;
  act(()=>{pending=launchWithProfiles({uri:"hick:///test_app.py"},start,{choose:true});});
  const button=await screen.findByRole("button",{name:"Run tests"});
  expect((screen.getByRole("button",{name:"Debug tests"}) as HTMLButtonElement).disabled).toBe(true);
  fireEvent.click(button);await pending;
  expect(start).not.toHaveBeenCalled();
  expect(request).toHaveBeenCalledWith("POST","/api/launch-profiles/run",{uri:"hick:///test_app.py",profile:{id:"tests",fingerprint:"one"}});
  expect(showTerminalRequest).toHaveBeenCalledWith("term1","Run tests");
});
</storycode:copy>
<a id="f-af7d3cd605b8-expression_statement-8"></a>
### `expression_statement`

<storycode:copy id="f-af7d3cd605b8-expression_statement-8">
it("cancels on Escape and preserves the normal source editor",async()=>{
  vi.mocked(request).mockResolvedValue(catalog([profile("a"),profile("b")]));
  render(<><div data-testid="source">source text</div><LaunchProfiles/></>);const start=vi.fn();let pending!:Promise<void>;
  act(()=>{pending=launchWithProfiles({uri:"hick:///app.py"},start);});
  const dialog=await screen.findByRole("dialog");
  fireEvent.keyDown(dialog,{key:"Escape"});await pending;
  expect(start).not.toHaveBeenCalled();expect(screen.getByTestId("source").textContent).toBe("source text");
});
</storycode:copy>
<a id="f-af7d3cd605b8-expression_statement-9"></a>
### `expression_statement`

<storycode:copy id="f-af7d3cd605b8-expression_statement-9">
it("refuses code changed while choosing and offers a useful recovery message",async()=>{
  vi.mocked(request).mockResolvedValue(catalog([profile("a")]));
  render(<LaunchProfiles/>);const start=vi.fn();let pending!:Promise<void>;
  act(()=>{pending=launchWithProfiles({uri:"hick:///app.py"},start,{isCurrent:()=>false});});
  await waitFor(()=>expect(screen.getByRole("alert").textContent).toContain("displayed code changed"));
  fireEvent.click(screen.getByRole("button",{name:"Close launch profiles"}));await pending;
  expect(start).not.toHaveBeenCalled();
});
</storycode:copy>
<a id="f-af7d3cd605b8-expression_statement-10"></a>
### `expression_statement`

<storycode:copy id="f-af7d3cd605b8-expression_statement-10">
it("explains discovery/configuration failures without starting anything",async()=>{
  vi.mocked(request).mockRejectedValue(new Error("Fix .hick-launch.json: unknown field"));
  render(<LaunchProfiles/>);const start=vi.fn();let pending!:Promise<void>;
  act(()=>{pending=launchWithProfiles({uri:"hick:///app.py"},start);});
  await waitFor(()=>expect(screen.getByRole("alert").textContent).toContain("Fix .hick-launch.json"));
  fireEvent.click(screen.getByRole("button",{name:"Close launch profiles"}));await pending;
  expect(start).not.toHaveBeenCalled();
});
</storycode:copy>
<a id="f-af7d3cd605b8-expression_statement-11"></a>
### `expression_statement`

<storycode:copy id="f-af7d3cd605b8-expression_statement-11">
it("shares captured profile selection and retires it when the picker is replaced", async () => {
  const { UiActions } = await import("../lib/uiActions");
  const { UiActionContext } = await import("../lib/uiActionBridge");
  const registry = new UiActions({ workspace: "p", window: "w" }, () => true, async () => {});
  vi.mocked(request).mockResolvedValue(catalog([profile("tests", false), profile("app")]));
  render(<UiActionContext.Provider value={registry}><LaunchProfiles /></UiActionContext.Provider>);
  const start = vi.fn(); let first!: Promise<void>, second!: Promise<void>;
  await act(async () => { first = launchWithProfiles({ uri: "hick:///first.py" }, start, { choose: true }); });
  const actions = () => registry.groups().groups.flatMap(group => registry.observe(group, 64).actions);
  const handle = (label: string) => actions().find(action => action.label === label)!.handle;
  const run = async (target: string) => {
    let result: unknown;
    await act(async () => { result = await registry.act(registry.scope, { id: "acp:fixture", kind: "agent" }, { handle: target, arguments: {}, request_id: crypto.randomUUID() }); });
    return result;
  };
  expect(await run(handle("Debug tests"))).toMatchObject({ status: "disabled" });
  expect(start).not.toHaveBeenCalled();
  const stale = handle("Debug app");
  await act(async () => { second = launchWithProfiles({ uri: "hick:///second.py" }, start, { choose: true }); });
  await first;
  expect(await run(stale)).not.toMatchObject({ status: "result" });
  expect(start).not.toHaveBeenCalled();
  expect(await run(handle("Debug app"))).toMatchObject({ status: "result", outcome: { value: { selection_requested: true, launch_completed: false } } });
  await second;
  expect(start).toHaveBeenCalledExactlyOnceWith({ id: "app", fingerprint: "one", name: "app" });
  expect(actions().some(action => action.label === "Debug app")).toBe(false);
});
</storycode:copy>

### Assemble `apps/web/src/debug/launchProfiles.test.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/debug/launchProfiles.test.tsx"><storycode:paste select="#f-af7d3cd605b8-expression_statement"/><storycode:paste select="#f-af7d3cd605b8-expression_statement-2"/><storycode:paste select="#f-af7d3cd605b8-profile"/><storycode:paste select="#f-af7d3cd605b8-workspace"/><storycode:paste select="#f-af7d3cd605b8-catalog"/><storycode:paste select="#f-af7d3cd605b8-expression_statement-3"/><storycode:paste select="#f-af7d3cd605b8-expression_statement-4"/><storycode:paste select="#f-af7d3cd605b8-expression_statement-5"/><storycode:paste select="#f-af7d3cd605b8-expression_statement-6"/><storycode:paste select="#f-af7d3cd605b8-expression_statement-7"/><storycode:paste select="#f-af7d3cd605b8-expression_statement-8"/><storycode:paste select="#f-af7d3cd605b8-expression_statement-9"/><storycode:paste select="#f-af7d3cd605b8-expression_statement-10"/><storycode:paste select="#f-af7d3cd605b8-expression_statement-11"/></storycode:file>


</storycode:doc>
