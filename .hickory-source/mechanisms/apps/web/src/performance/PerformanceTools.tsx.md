<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/performance/PerformanceTools.tsx

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-1b2de125f849"></a>
## `apps/web/src/performance/PerformanceTools.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

<a id="f-1b2de125f849-profileCall"></a>
### `profileCall`

<storycode:copy id="f-1b2de125f849-profileCall">
import { createPortal } from "react-dom";
import { useCallback, useEffect, useId, useMemo, useRef, useState } from "react";
import { request, uploadProfileRecording } from "../api/client";
import type { SourceTestRunRequest } from "../api/testSources";
import { useUiCommands, useUiRevision } from "../lib/uiActionBridge";
import { openLocation } from "../lib/revealLine";
import { selectPerformance } from "./selection";
import type { PerformanceRun, ProfileFrame, ProfileRow } from "./types";
import "../coverage/coverage.css";
export const profileCall = <T,>(body: Record<string, unknown>) => request<T>("POST", "/api/performance", body);
</storycode:copy>
<a id="f-1b2de125f849-PerformanceTools"></a>
### `PerformanceTools`

Register the open and close action for both project rows and the workspace
command. Include the workspace scope in the revision so a recorded action
cannot open the panel after switching workspaces.

<storycode:copy id="f-1b2de125f849-PerformanceTools">
export function usePerformanceToggle(
  open: boolean,
  setOpen: (open: boolean) => void,
  path: string | null,
  disabled: boolean,
  scope?: string,
) {
  const id = `performance:${useId()}`;
  const revision = useUiRevision(() => [open, path, disabled, scope]);
  const invoke = useUiCommands([{ key: id, command: {
    subject: id,
    parent: id,
    label: open ? "Close performance profiles" : "Open performance profiles",
    parameters: {},
    prerequisites: [],
    read: () => ({ revision: revision(), enabled: !disabled, value: { open, path } }),
    execute: async () => {
      if (disabled) return { status: "unavailable", reason: "Performance profiles are unavailable." };
      setOpen(!open);
      return { status: "completed", value: { panel_open: !open } };
    },
  } }]);
  return () => invoke(id);
}

export function PerformanceTools({ path, contextual = false, disabled = false, searchMember }: { path?: string | null; contextual?: boolean; disabled?: boolean; searchMember?: (name: string) => void }) {
  const [open, setOpen] = useState(false);
  const toggle = usePerformanceToggle(open, setOpen, path ?? null, disabled);
  return <><button type="button" className={contextual ? undefined : "btn"} disabled={disabled} aria-haspopup="dialog"
    aria-label={contextual ? `Profile ${path}` : undefined}
    title={contextual ? (disabled ? "Save the project before profiling" : "Performance profiles") : undefined}
    onClick={() => { void toggle(); }}>{contextual ? "◷" : "Performance profiles"}</button>{open && createPortal(<PerformancePanel initialPath={path ?? "."} searchMember={searchMember} close={() => setOpen(false)} />, document.body)}</>;
}
</storycode:copy>
<a id="f-1b2de125f849-PerformancePanel"></a>
### `PerformancePanel`

Load original evidence only when the user opens its disclosure. The mounted
loader belongs to one selected run and drops replies after the disclosure
closes or another run replaces it. Read the selected import file at the point
the user submits it. This keeps a pending read from supplying stale bytes if
the user changes formats or chooses another file.

A later profile selection supersedes earlier replies, including a completion
read in flight. Closing the panel retires its requests. A completed run can
still update the panel after Clear inline profiles, while the editor keeps
its cleared state until the user selects a profile or thread again.

Inspect the current file independently from capture and history. When the path
changes, drop the old selection and ignore any late response so the offered
targets always belong to the path shown in the panel.

Function rows keep their captured source bytes through navigation. Use the
saved author bytes when a generated function maps to a document. If the
editor holds different text, the workspace can open the file without using
the recorded line. The optional call tree reads paths for the selected run
and scope, keeping its caller-specific weights separate from the function
totals. A verified node location uses the same captured-text reveal as a
function row. For a qualified symbol without usable coordinates, offer
a separate member search. It starts from the trailing identifier and lets
the workspace provider present source-current candidates for the user.

The heap table can reorder its filtered rows by type or by the selected
scope's measurement. Sort the entire filtered set before pagination, keeping
each row's actions bound to the original type identity. Comparison searches
run against both saved reports and page in their original ranking. Load more
using the submitted search even if a different query is being edited.

<storycode:copy id="f-1b2de125f849-PerformancePanel">
interface CallSource { path: string; line: number }
interface ProfileCallTree {
  run: string;
  thread: number;
  unit: string;
  tree: { nodes: { parent: number | null; name: string; self_weight: number; inclusive_weight: number; source?: CallSource; member_query?: string }[]; truncated: boolean };
}

function CallTreeReading({ value, close, openSource, searchMember }: {
  value: ProfileCallTree;
  close: () => void;
  openSource: (source: CallSource) => void;
  searchMember?: (name: string) => void;
}) {
  const [path, setPath] = useState<number[]>([]);
  const [limit, setLimit] = useState(100);
  const follow = (next: number[]) => { setPath(next); setLimit(100); };
  const nodes = value.tree.nodes;
  const parent = path.at(-1) ?? null;
  const branches = nodes.map((node, index) => ({ node, index })).filter(({ node }) => node.parent === parent)
    .sort((a, b) => b.node.inclusive_weight - a.node.inclusive_weight);
  const parents = new Set(nodes.map(node => node.parent));
  return <section aria-label="Profile call tree">
    <h4>Call tree</h4>
    <button type="button" className="btn" onClick={close}>Hide call tree</button>
    <nav aria-label="Call path">
      <button type="button" className="coverage-link" onClick={() => follow([])}>All calls</button>
      {path.map((index, depth) => <button type="button" className="coverage-link" key={index}
        onClick={() => follow(path.slice(0, depth + 1))}>{nodes[index].name}</button>)}
    </nav>
    {value.tree.truncated && <p>The call tree reached its path or depth limit. Some branches are omitted.</p>}
    {branches.length === 0 ? <p>No recorded child paths.</p> : <table aria-label="Call path costs">
      <thead><tr><th>Function</th><th>Self ({value.unit})</th><th>Inclusive ({value.unit})</th></tr></thead>
      <tbody>{branches.slice(0, limit).map(({ node, index }) => {
        const source = node.source;
        const member = !source ? node.member_query : undefined;
        return <tr key={index}>
          <td>{parents.has(index) ? <button type="button" className="coverage-link"
            onClick={() => follow([...path, index])}>{node.name}</button> : node.name}
            {source && <button type="button" className="coverage-link"
              aria-label={`Open source for ${node.name}`} onClick={() => openSource(source)}>Open source</button>}
            {member && searchMember && <button type="button" className="coverage-link"
              onClick={() => searchMember(member)}>Search workspace for {member}</button>}
          </td>
          <td>{node.self_weight.toPrecision(5)}</td><td>{node.inclusive_weight.toPrecision(5)}</td>
        </tr>;
      })}</tbody>
    </table>}
    {branches.length > limit && <button type="button" className="btn"
      onClick={() => setLimit(count => count + 100)}>Show more call paths ({branches.length - limit})</button>}
  </section>;
}

interface ProfileComparison {
  left: string;
  right: string;
  left_scope: string;
  right_scope: string;
  left_source_state: string;
  right_source_state: string;
  same_sources: boolean | null;
  unit: string;
  scope: string;
  rows: { frame: ProfileFrame; left: ProfileRow | null; right: ProfileRow | null; self_delta: number | null }[];
  total: number;
  next?: number | null;
  filter: string;
}

function profileTarget(run: PerformanceRun, frame: ProfileFrame) {
  if (!frame.file || frame.line == null || run.source_changed) return null;
  const mapping = run.mappings[frame.file]?.[frame.line];
  const path = mapping?.path ?? frame.file;
  const line = mapping?.line ?? frame.line;
  const source = run.sources[path];
  if (typeof source !== "string" || !run.identity.source_hashes[path] ||
    !Number.isInteger(line) || line < 1) return null;
  return {path,line,source,mapped:!!mapping};
}

// Extract the final identifier of recognizable qualified function names.
// Search results are workspace declarations, never coordinates from the trace.

function readProfileFile(file: File, format: string): Promise<string> {
  const binary = format === "pprof";
  const maxMiB = binary ? 24 : 32;
  if (file.size > maxMiB * 1024 * 1024) {
    return Promise.reject(new Error(`Profile file exceeds ${maxMiB} MiB`));
  }
  return new Promise((resolve, reject) => {
    const reader = new FileReader();
    reader.onerror = () => reject(reader.error ?? new Error("Cannot read profile file"));
    reader.onload = () => {
      const result = String(reader.result);
      resolve(binary ? result.slice(result.indexOf(",") + 1) : result);
    };
    if (binary) reader.readAsDataURL(file);
    else reader.readAsText(file);
  });
}

function ProfileEvidence({ run }: { run: PerformanceRun }) {
  const [open, setOpen] = useState(false);
  return <details onToggle={event => setOpen(event.currentTarget.open)}>
    <summary>Environment, source identity and original evidence</summary>
    {open && <OpenProfileEvidence run={run} />}
  </details>;
}

function OpenProfileEvidence({ run }: { run: PerformanceRun }) {
  const [result, setResult] = useState<{ raw: string | null; output: string }>();
  const [error, setError] = useState("");
  useEffect(() => {
    let current = true;
    void profileCall<{ raw: string | null; output: string }>({ action: "evidence", id: run.id })
      .then(value => { if (current) setResult(value); })
      .catch(reason => { if (current) setError(String(reason)); });
    return () => { current = false; };
  }, [run.id]);
  return <>
    <pre>{JSON.stringify({ environment: run.environment, identity: run.identity }, null, 2)}</pre>
    {run.recording && <a className="coverage-link" download={run.recording.name}
      href={`/api/performance/${encodeURIComponent(run.id)}/recording`}>Download original recording</a>}
    {error ? <p role="status">{error}</p> : result
      ? <><pre>{result.output}</pre>{run.report?.format === "pprof" && result.raw
        ? <a className="coverage-link" download="profile.pprof" href={`data:application/gzip;base64,${result.raw}`}>Download original profile</a>
        : <pre>{result.raw}</pre>}</>
      : <p role="status">Loading original evidence…</p>}
  </>;
}

interface ProcessProfile { id: string; label: string; missing_tools?: string[] }
interface ProcessProvider { language: string; label: string; profiles: ProcessProfile[] }

interface ProfilingProcess {
  pid: number;
  name: string;
  start_time: string;
}

function ProcessSampling({ busy, active, attach, stop }: {
  busy: boolean;
  active: boolean;
  attach: (language: string, process: ProfilingProcess, profile: string) => void;
  stop: () => void;
}) {
  const [providers, setProviders] = useState<ProcessProvider[]>([]);
  const [language, setLanguage] = useState("");
  const provider = providers.find(item => item.language === language);
  const runtime = provider?.label;
  const [profileChoice, setProfileChoice] = useState("");
  const profile = provider?.profiles.find(mode => mode.id === profileChoice) ?? provider?.profiles[0];
  const missingTools = profile?.missing_tools ?? [];
  const [processes, setProcesses] = useState<ProfilingProcess[]>();
  const [selected, setSelected] = useState("");
  const [loading, setLoading] = useState(false);
  const [notice, setNotice] = useState("");
  const revision = useRef(0);
  const [toolsRevision, refreshTools] = useState(0);
  const [checkingTools, setCheckingTools] = useState(true);
  const [toolsNotice, setToolsNotice] = useState("");
  useEffect(() => () => { revision.current++; }, []);

  useEffect(() => {
    let current = true;
    setCheckingTools(true);
    setToolsNotice("");
    void profileCall<{ providers: ProcessProvider[] }>({ action: "attach-providers" }).then(data => {
      if (!current) return;
      const available = data.providers ?? [];
      setProviders(available);
      setLanguage(previous => available.some(item => item.language === previous)
        ? previous : (available[0]?.language ?? ""));
      if (!available.length) setToolsNotice("Process profiling is unavailable on this host.");
    }).catch(error => { if (current) setToolsNotice(String(error)); })
      .finally(() => { if (current) setCheckingTools(false); });
    return () => { current = false; };
  }, [toolsRevision]);

  const read = async () => {
    const request = ++revision.current;
    setLoading(true);
    setSelected("");
    setProcesses(undefined);
    setNotice("");
    try {
      const data = await profileCall<{ available: boolean; processes: ProfilingProcess[] }>({
        action: "attach-targets", language,
      });
      if (request !== revision.current) return;
      if (data.available) setProcesses(data.processes);
      else setNotice(`Running ${runtime} process discovery is unavailable on this host.`);
    } catch (error) {
      if (request === revision.current) setNotice(String(error));
    } finally {
      if (request === revision.current) setLoading(false);
    }
  };
  const process = processes?.find(item => String(item.pid) === selected);
  return <details>
    <summary>Running processes</summary>
    <div className="coverage-controls">
      <label>Runtime<select value={language} disabled={busy || active || !providers.length} onChange={event => {
        revision.current++;
        setLanguage(event.target.value);
        setProfileChoice("");
        setProcesses(undefined);
        setSelected("");
        setLoading(false);
        setNotice("");
      }}>
        {!providers.length && <option value="">Choose runtime</option>}
        {providers.map(provider => <option key={provider.language} value={provider.language}>{provider.label}</option>)}
      </select></label>
      <button type="button" className="btn" disabled={loading || active || !runtime} onClick={() => void read()}>
        {loading ? `Reading ${runtime} processes…` : (runtime ? `Find running ${runtime} processes` : "Find running processes")}
      </button>
      {processes && (processes.length > 0
        ? <label>Running {runtime} process<select value={selected} disabled={active} onChange={event => setSelected(event.target.value)}>
            <option value="">Choose process</option>
            {processes.map(item => <option key={item.pid} value={item.pid}>{item.name} · PID {item.pid}</option>)}
          </select></label>
        : <p role="status">No running {runtime} processes were found for this user.</p>)}
      {provider && provider.profiles.length > 1 && <label>Sampling mode
        <select value={profile?.id} disabled={busy || active} onChange={event => setProfileChoice(event.target.value)}>
          {provider.profiles.map(mode => <option key={mode.id} value={mode.id}>{mode.label}</option>)}
        </select>
      </label>}
      <button type="button" className="btn" disabled={busy || active || !process || !profile || checkingTools || !!toolsNotice || !!missingTools.length}
        onClick={() => { if (process && profile) attach(language, process, profile.id); }}>Start process recording</button>
      <button type="button" className="btn" disabled={busy || !active} onClick={stop}>Stop process recording</button>
    </div>
    {notice && <p role="status">{notice}</p>}
    {(missingTools.length > 0 || toolsNotice) && <div>
      <p role="status">{toolsNotice || `Add these profiling tools to the Hickory host PATH: ${missingTools.join(", ")}`}</p>
      <button type="button" className="btn" disabled={checkingTools || active}
        onClick={() => refreshTools(value => value + 1)}>Check profiling tools again</button>
    </div>}
  </details>;
}

function preferredScope(run: PerformanceRun): number {
  const preferred = (run.environment as { preferred_scope?: unknown } | null)?.preferred_scope;
  return typeof preferred === "number" && Number.isInteger(preferred) && run.report?.threads[preferred] ? preferred : 0;
}

interface ServiceProfile { id: string; label: string; timed: boolean }
interface ServiceProvider { language: string; label: string; profiles: ServiceProfile[] }

function ServiceSampling({ busy, active, capture, stop }: {
  busy: boolean;
  active: boolean;
  stop: () => void;
  capture: (fields: { language: string; profile: string; url: string; seconds?: number }) => void;
}) {
  const [providers, setProviders] = useState<ServiceProvider[]>([]);
  const [language, setLanguage] = useState("");
  const [profile, setProfile] = useState("");
  const [url, setUrl] = useState("");
  const [seconds, setSeconds] = useState(5);
  const [notice, setNotice] = useState("");
  const [opened, setOpened] = useState(false);
  const provider = providers.find(item => item.language === language);
  const recipe = provider?.profiles.find(item => item.id === profile);

  useEffect(() => {
    if (!opened) return;
    let current = true;
    void profileCall<{ providers: ServiceProvider[] }>({ action: "endpoint-providers" })
      .then(data => {
        if (!current) return;
        const available = data.providers ?? [];
        setProviders(available);
        setLanguage(available[0]?.language ?? "");
        setProfile(available[0]?.profiles[0]?.id ?? "");
        if (!available.length) setNotice("Service profiles are unavailable on this host.");
      })
      .catch(error => { if (current) setNotice(String(error)); });
    return () => { current = false; };
  }, [opened]);

  return <details onToggle={event => { if (event.currentTarget.open) setOpened(true); }}>
    <summary>Running services</summary>
    <div className="coverage-controls">
      {providers.length > 1 && <label>Service runtime<select value={language} disabled={busy || active} onChange={event => {
        const next = providers.find(item => item.language === event.target.value);
        setLanguage(event.target.value);
        setProfile(next?.profiles[0]?.id ?? "");
      }}>
        {providers.map(item => <option key={item.language} value={item.language}>{item.label}</option>)}
      </select></label>}
      <label>Local profiling address<input type="url" value={url} disabled={busy || active}
        placeholder="http://127.0.0.1:6060" onChange={event => setUrl(event.target.value)} /></label>
      <label>{provider ? `${provider.label} profile` : "Service profile"}<select value={profile} disabled={busy || active || !provider}
        onChange={event => setProfile(event.target.value)}>
        {provider?.profiles.map(item => <option key={item.id} value={item.id}>{item.label}</option>)}
      </select></label>
      {recipe?.timed && <label>Sampling seconds<input type="number" min={1} max={30} value={seconds}
        disabled={busy || active} onChange={event => setSeconds(Number(event.target.value))} /></label>}
      <button type="button" className="btn"
        disabled={busy || active || !recipe || !url.trim() || (recipe.timed && (!Number.isInteger(seconds) || seconds < 1 || seconds > 30))}
        onClick={() => capture({ language, profile, url: url.trim(), seconds: recipe?.timed ? seconds : undefined })}>
        Capture service profile
      </button>
      {active && <button type="button" className="btn" disabled={busy} onClick={stop}>Stop service capture</button>}
    </div>
    {active && <p role="status">Capturing service profile…</p>}
    {notice && <p role="status">{notice}</p>}
  </details>;
}

interface RecordingImportMode { id: string; label: string; extension: string; missing_tool: string | null }

function RecordingImporter({ busy, upload }: {
  busy: boolean;
  upload: (mode: string, file: File) => void;
}) {
  const [opened, setOpened] = useState(false);
  const [modes, setModes] = useState<RecordingImportMode[]>([]);
  const [kind, setKind] = useState("");
  const [file, setFile] = useState<File | null>(null);
  const [notice, setNotice] = useState("");
  const mode = modes.find(item => item.id === kind);

  useEffect(() => {
    if (!opened) return;
    let current = true;
    void profileCall<{ providers: RecordingImportMode[] }>({ action: "recording-import-providers" })
      .then(result => {
        if (!current) return;
        const options = result.providers ?? [];
        setModes(options);
        setKind(options[0]?.id ?? "");
        if (!options.length) setNotice("Original recording import is unavailable on this host.");
      })
      .catch(error => { if (current) setNotice(String(error)); });
    return () => { current = false; };
  }, [opened]);

  return <details onToggle={event => { if (event.currentTarget.open) setOpened(true); }}>
    <summary>Import original recording</summary>
    <div className="coverage-controls">
      <label>Recording format<select value={kind} disabled={busy || !modes.length} onChange={event => {
        const next = modes.find(item => item.id === event.target.value);
        setKind(event.target.value);
        if (next?.extension !== mode?.extension) setFile(null);
      }}>
        {modes.map(item => <option key={item.id} value={item.id}>{item.label}</option>)}
      </select></label>
      <label>Recording file<input type="file" key={mode?.extension} disabled={busy || !mode}
        accept={mode ? `.${mode.extension}` : undefined} onChange={event => setFile(event.target.files?.[0] ?? null)} /></label>
      <button type="button" className="btn" disabled={busy || !mode || !file || !!mode.missing_tool}
        onClick={() => { if (mode && file) upload(mode.id, file); }}>Import recording</button>
    </div>
    {notice && <p role="status">{notice}</p>}
    {mode?.missing_tool && <p role="status">Add {mode.missing_tool} to the Hickory host PATH to import this recording.</p>}
  </details>;
}

export interface SourceTestProfileChoice {
  name: string;
  path: string;
  request: SourceTestRunRequest;
  current: () => boolean;
}

type ProfileOption = { accepts_arguments?: boolean; configurations?: string[]; test_selector?: string };

export function PerformancePanel({ initialPath = ".", close, searchMember, sourceTest }: {
  initialPath?: string;
  sourceTest?: SourceTestProfileChoice;
  close: () => void;
  searchMember?: (name: string) => void;
}) {
  const live = useRef(true);
  const operation = useRef(0);
  const historyRequest = useRef(0);
  const inlineEnabled = useRef(true);
  const wanted = useRef<string | null>(null);
  useEffect(() => {
    live.current = true;
    return () => { live.current = false; operation.current++; historyRequest.current++; };
  }, []);
  const closePanel = () => { operation.current++; wanted.current = null; close(); };
  const revealCaptured = (target: CallSource, source: string) => {
    if (!Number.isInteger(target.line) || target.line < 1 || target.line > source.split("\n").length) {
      setError("The recorded function line is outside its captured source.");
      return;
    }
    closePanel();
    openLocation(target.path, target.line, undefined, true, source);
  };
  const [path, setPath] = useState(sourceTest?.path ?? initialPath), [labels, setLabels] = useState(""), [runs, setRuns] = useState<PerformanceRun[]>([]), [selected, setSelected] = useState<PerformanceRun | null>(null), [thread, setThread] = useState(0);
  const [url, setUrl] = useState("http://127.0.0.1:9222"), [page, setPage] = useState(""), [profile, setProfile] = useState(""), [program, setProgram] = useState("");
  const [error, setError] = useState(""), [pending, setPending] = useState(false), [format, setFormat] = useState("chrome-cpu"), [importFile, setImportFile] = useState<File | null>(null), [identity, setIdentity] = useState("");
  const [filter, setFilter] = useState(""), [limit, setLimit] = useState(100), [other, setOther] = useState(""), [comparison, setComparison] = useState<ProfileComparison | null>(null);
  const [comparisonQuery, setComparisonQuery] = useState("");
  const [otherThread, setOtherThread] = useState("");
  const [callTree, setCallTree] = useState<ProfileCallTree | null>(null);
  const [heapSort, setHeapSort] = useState<{ key: "type" | "weight"; descending: boolean }>();
  const sortHeap = (key: "type" | "weight") => {
    setHeapSort(previous => ({ key, descending: previous?.key === key ? !previous.descending : key === "weight" }));
    setLimit(100);
  };
  const [heapPaths, setHeapPaths] = useState<{
    run: string; type: string; paths: string[][]; truncated: boolean;
  } | null>(null);
  const [heapRetained, setHeapRetained] = useState<{
    run: string; type: string; instances: number; shallow_bytes: number; retained_bytes: number;
  } | null>(null);
  const otherScopes = runs.find(run => run.id === other)?.report?.threads ?? [];
  const [configuration, setConfiguration] = useState("");
  const [argumentsText, setArgumentsText] = useState("");
  const [inspection, setInspection] = useState<{ path: string; profiles: Record<string, ProfileOption>; error?: string } | null>(null);
  const [inspectionRevision, refreshInspection] = useState(0);
  useEffect(() => {
    let current = true;
    void profileCall<{ profiles: Record<string, ProfileOption> }>({ action: "inspect", path }).then(result => {
      if (!current) return;
      const profiles = sourceTest
        ? Object.fromEntries(Object.entries(result.profiles).filter(([, option]) => option.test_selector === "vstest"))
        : result.profiles;
      setInspection({ path, profiles });
      const discovered = Object.keys(profiles).filter(label => profiles[label].accepts_arguments);
      if (discovered.length === 1) setProfile(previous => previous || discovered[0]);
    }).catch(error => {
      if (current) setInspection({ path, profiles: {}, error: String(error) });
    });
    return () => { current = false; };
  }, [path, inspectionRevision, sourceTest]);
  const activeInspection = inspection?.path === path ? inspection : null;
  const profileOptions = activeInspection?.profiles[profile];
  const acceptsArguments = !sourceTest && profileOptions?.accepts_arguments === true;
  const canRun = !!profile && (!sourceTest || !!profileOptions);
  const configurations = profileOptions?.configurations ?? [];
  const refresh = useCallback(async () => {
    const revision = ++historyRequest.current;
    try {
      const data = await profileCall<{ runs: PerformanceRun[] }>({ action: "list" });
      if (live.current && revision === historyRequest.current) setRuns(data.runs);
    } catch (error) {
      if (live.current && revision === historyRequest.current) setError(String(error));
    }
  }, []);
  useEffect(() => { void refresh(); }, [refresh]);
  useEffect(() => {
    if (!runs.some(run => run.status === "running")) return;
    const timer = setInterval(() => { void refresh(); }, 2000);
    return () => clearInterval(timer);
  }, [runs, refresh]);
  const perform = async (work: (current: () => boolean) => Promise<void>) => {
    const revision = ++operation.current;
    const current = () => live.current && revision === operation.current;
    setPending(true);setError("");
    try { await work(current); }
    catch (error) {
      if (current()) {
        wanted.current = selected?.id ?? null;
        setError(String(error));
      }
    }
    finally { if (current()) setPending(false); }
  };
  const load = async (id: string, current: () => boolean) => {
    const run = await profileCall<PerformanceRun>({ action:"get", id, include_raw: false });
    if (!current()) return;
    const scope = preferredScope(run);
    setSelected(run);setThread(scope);setCallTree(null);setHeapPaths(null);setHeapRetained(null);setOther("");setOtherThread("");setComparison(null);
    wanted.current = run.id;
    if (inlineEnabled.current) selectPerformance(run, scope);
  };
  const choose = (id: string) => {
    wanted.current = id;
    inlineEnabled.current = true;
    return perform(current => load(id, current));
  };
  const act = (action: string, extra: Record<string, unknown> | (() => Promise<Record<string, unknown>>) = {}) => perform(async current => {
    if (action !== "stop") {
      wanted.current = null;
      inlineEnabled.current = true;
    }
    try {
      const fields = typeof extra === "function" ? await extra() : extra;
      if (!current()) return;
      if (action === "run" && sourceTest && !sourceTest.current()) {
        throw new Error("The saved test selection changed. Reopen it from Source tests.");
      }
      const result = await profileCall<PerformanceRun>({ action, path, ...(selected ? { id: selected.id } : {}),
        labels: labels.split(",").map(label => label.trim()).filter(Boolean), include_raw: false, ...fields,
        ...(action === "run" && sourceTest ? { source_test: sourceTest.request } : {}), });
      if (current() && result.id && result.status !== "stopping") await load(result.id, current);
      if (live.current) await refresh();
    } finally {
      if (current() && wanted.current === null) wanted.current = selected?.id ?? null;
    }
  });
  const showCallTree = (id: string, scopeIndex: number) => perform(async current => {
    const result = await profileCall<ProfileCallTree>({ action: "call-tree", id, thread: scopeIndex });
    if (current() && result.run === id && result.thread === scopeIndex) setCallTree(result);
  });
  const showHeapPaths = (id: string, objectType: string) => perform(async current => {
    setHeapPaths(null);
    setHeapRetained(null);
    const result = await profileCall<NonNullable<typeof heapPaths>>({ action: "heap-paths", id, object_type: objectType });
    if (current() && result.run === id && result.type === objectType) setHeapPaths(result);
  });
  const showRetainedSize = (id: string, objectType: string) => perform(async current => {
    setHeapPaths(null);
    setHeapRetained(null);
    const result = await profileCall<NonNullable<typeof heapRetained>>({ action: "heap-retained-size", id, object_type: objectType });
    if (current() && result.run === id && result.type === objectType) setHeapRetained(result);
  });
  const compare = (id: string, filter = "", previous?: ProfileComparison) => perform(async current => {
    const result = await profileCall<Omit<ProfileComparison, "filter">>({
      action: selected?.report?.format === "dotnet-heapstat" ? "compare-heap" : "compare",
      id, other, thread, right_thread: Number(otherThread),
      ...(filter && { comparison_filter: filter }),
      ...(previous?.next != null && { offset: previous.next }),
    });
    if (!current() || result.left !== id || result.right !== other) return;
    if (previous && (previous.total !== result.total || previous.unit !== result.unit ||
        previous.left_scope !== result.left_scope || previous.right_scope !== result.right_scope)) {
      setError("The comparison changed. Run it again to refresh the results.");
      return;
    }
    setComparison({ ...result, filter, rows: previous ? [...previous.rows, ...result.rows] : result.rows });
  });
  const scope = selected?.report?.threads[thread], active = selected && (runs.find(r => r.id === selected.id)?.status ?? selected.status) === "running";
  const completedRun = active === false && selected?.status === "running" ? selected.id : null;
  useEffect(() => {
    if (pending || !completedRun || wanted.current !== completedRun) return;
    let enrolled = true;
    const current = () => enrolled && live.current && wanted.current === completedRun;
    void profileCall<PerformanceRun>({ action: "get", id: completedRun, include_raw: false }).then(run => {
      if (!current()) return;
      const scope = preferredScope(run);
      setSelected(run);
      setThread(scope);
      if (inlineEnabled.current) selectPerformance(run, scope);
    }).catch(e => { if (current()) setError(String(e)); });
    return () => { enrolled = false; };
  }, [completedRun, pending]);
  const heapTable = selected?.report?.format === "dotnet-heapstat";
  const rows = useMemo(() => {
    const query = heapTable ? filter.trim().toLowerCase() : filter;
    const filtered = scope?.rows.filter(r => heapTable
      ? r.frame.name.toLowerCase().includes(query)
      : `${r.frame.name} ${r.frame.file ?? "unresolved"}`.includes(query)) ?? [];
    if (heapTable && heapSort) {
      const direction = heapSort.descending ? -1 : 1;
      filtered.sort((a, b) => direction * (heapSort.key === "type"
        ? a.frame.name.localeCompare(b.frame.name)
        : a.self_weight - b.self_weight));
    }
    return filtered;
  }, [scope, filter, heapTable, heapSort]);
  const heapHeading = (key: "type" | "weight", label: string | undefined) => {
    const order = heapSort?.key === key ? (heapSort.descending ? "descending" : "ascending") : undefined;
    return <th scope="col" aria-sort={order}>
      <button type="button" className="coverage-link" onClick={() => sortHeap(key)}>
        {label}{order && <span aria-hidden="true">{order === "ascending" ? " ↑" : " ↓"}</span>}
      </button>
    </th>;
  };
  return <div className="coverage-backdrop"><section className="coverage-panel" role="dialog" aria-modal="true" aria-label="Performance profiles"><header><h2>Performance profiles</h2><button className="btn" onClick={closePanel}>Close</button></header>
    {sourceTest ? <p>Profile test <strong>{sourceTest.name}</strong></p>
      : <p>Measure a workload, select a scope, then inspect function hotspots inline in its literate source. Function anchors are not per-line timings. Sampling observations are not calls; inclusive costs overlap.</p>}
    <div className="coverage-controls"><label>Project or saved file<input value={path} readOnly={!!sourceTest} onChange={e => { setPath(e.target.value); setProfile(""); setArgumentsText(""); setConfiguration(""); setInspection(null); }} /></label><label>Labels<input value={labels} onChange={e => setLabels(e.target.value)} placeholder="happy-path, manual" /></label>
      <button className="btn" onClick={() => { setInspection(null); refreshInspection(revision => revision + 1); }}>Refresh project profiles</button>
    </div>
    {!sourceTest && <details open><summary>Human or AI browser profiling</summary><div className="coverage-controls"><label>Chrome CDP URL<input value={url} onChange={e => setUrl(e.target.value)} /></label><label>Page URL contains<input value={page} onChange={e => setPage(e.target.value)} /></label><button className="btn" disabled={pending} title={pending ? "An operation is already in progress." : undefined} onClick={() => { void act("browser-start", { url, selector: page || undefined }); }}>Start browser CPU profile</button><button className="btn" disabled={pending || !active} title={pending ? "An operation is already in progress." : !active ? "Start a profiling session first." : undefined} onClick={() => { void act("stop"); }}>Stop and collect profile</button></div><p>Exercise the selected browser tab yourself or with an AI. No application instrumentation is required for sampling. Inline TypeScript anchors require source maps with matching original contents; unresolved frames remain in the table.</p></details>}
    {!sourceTest && <ProcessSampling busy={pending}
      active={!!active && selected?.mode === "process-profile"}
      attach={(language, process, profile) => { void act("attach", {
        profile,
        process: { language, pid: process.pid, start_time: process.start_time },
      }); }}
      stop={() => { void act("stop"); }} />}
    {!sourceTest && <ServiceSampling busy={pending} active={!!active && selected?.mode === "endpoint-profile"}
      capture={fields => { void act("endpoint-start", fields); }} stop={() => { void act("stop"); }} />}
    <details open={sourceTest ? true : undefined}><summary>{sourceTest ? "Test sampling" : "Saved Python and native apps or test workloads"}</summary><div className="coverage-controls">{!sourceTest && <><label>Generated Python entry (optional)<input value={program} onChange={e => setProgram(e.target.value)} /></label><button className="btn" disabled={pending} title={pending ? "An operation is already in progress." : undefined} onClick={() => { void act("capture-python", { program: program || undefined, seconds: 10 }); }}>Profile saved Python confined</button></>}<label>Native collector profile<input value={profile} onChange={e => { setProfile(e.target.value); setArgumentsText(""); setConfiguration(""); }} list="performance-profiles" /><datalist id="performance-profiles">{Object.keys(activeInspection?.profiles ?? {}).map(p => <option value={p} key={p} />)}</datalist></label>{configurations.length > 0 && <label>Profiling build configuration
      <select value={configuration} onChange={e => setConfiguration(e.target.value)}>
        <option value="">Project build default</option>
        {configurations.map(option => <option key={option}>{option}</option>)}
      </select>
    </label>}{acceptsArguments && <label>Application arguments (one per line)<textarea value={argumentsText} onChange={e => setArgumentsText(e.target.value)} /></label>}<button className="btn" disabled={pending || !canRun} title={pending ? "An operation is already in progress." : !canRun ? "Choose a profiler profile." : undefined} onClick={() => { void act("run", { profile, configuration: configurations.includes(configuration) ? configuration : undefined, arguments: acceptsArguments && argumentsText ? argumentsText.split(/\r?\n/) : [] }); }}>Run profiler profile</button><button className="btn" disabled={pending || !active || selected?.mode !== "native-profile"} onClick={() => { void act("stop"); }}>Stop native collection</button></div>{!sourceTest && <p>Discovered .NET profiles build and sample the selected app using dotnet-trace on PATH. You can also define a collector in .hick-profile.json. Collectors run with local permissions. Use Stop to end collection early.</p>}{sourceTest && activeInspection && !Object.keys(activeInspection.profiles).length && !activeInspection.error && <p role="status">No compatible test sampling profile was found.</p>}{activeInspection?.error && <p className="error" role="status">{activeInspection.error}</p>}</details>
    {!sourceTest && <details><summary>Import a profile</summary><div className="coverage-controls"><label>Format<select value={format} onChange={e => setFormat(e.target.value)}>{["chrome-cpu", "speedscope", "cprofile-json", "firefox", "jfr-json", "pprof"].map(f => <option key={f}>{f}</option>)}</select></label><label>Profile file<input type="file" accept={format === "pprof" ? ".pprof,.prof,.out,.pb,.pb.gz,.gz" : ".json,.cpuprofile"} onChange={e => setImportFile(e.target.files?.[0] ?? null)} /></label><label>Original identity JSON (optional)<textarea value={identity} onChange={e => setIdentity(e.target.value)} /></label><button className="btn" disabled={pending || !importFile} title={pending ? "An operation is already in progress." : !importFile ? "Choose a profile file." : undefined} onClick={() => {
      const file = importFile;
      if (!file) return;
      void act("import", async () => ({
        format, raw: await readProfileFile(file, format),
        ...(identity ? { identity: JSON.parse(identity) as unknown } : {}),
      }));
    }}>Import profile</button></div><p>Without original source hashes the profile stays unknown and cannot decorate current source. Native/unmapped frames remain inspectable.</p></details>}
    {!sourceTest && <RecordingImporter busy={pending} upload={(kind, file) => { void perform(async current => {
      const result = await uploadProfileRecording<PerformanceRun>(kind, file);
      if (!current()) return;
      inlineEnabled.current = true;
      await load(result.id, current);
      if (live.current) await refresh();
    }); }} />}
    {error && <p className="error" role="alert">{error}</p>}
    <div className="coverage-columns"><nav aria-label="Profile run history"><h3>Profile runs</h3><button className="btn" onClick={() => { void refresh(); }}>Refresh profiles</button>{runs.filter(r => !labels || labels.split(",").some(label => r.labels.includes(label.trim()))).map(r => <button className="coverage-run" key={r.id} aria-pressed={r.id === selected?.id} onClick={() => { void choose(r.id); }}>{new Date(r.started_ms).toLocaleString()} · {r.mode} · {r.status}<br />{r.source_state} · {r.labels.join(", ")}<br /><small>{r.id}</small></button>)}</nav><main>
      {selected && <><h3>{selected.identity.collector} · {selected.status} · {selected.source_state} source</h3><p>Run {selected.id} · version {selected.identity.version} · scope {selected.identity.scope || "."}</p>{selected.error && <p className="error" role="alert">{selected.error}</p>}
        <button className="btn" onClick={() => { void choose(selected.id); }}>Reload selected profile</button><button className="btn" onClick={() => { inlineEnabled.current = false; selectPerformance(null); }}>Clear inline profiles</button>
        {selected.report ? <><label>Measured thread / profile scope<select disabled={pending} value={thread} onChange={e => { const index = +e.target.value; setThread(index); setCallTree(null); setComparison(null); inlineEnabled.current = true; selectPerformance(selected, index); setLimit(100); }}>{selected.report.threads.map((t, i) => <option value={i} key={i}>{t.name} · {t.unit}</option>)}</select></label>
          {scope && <p>Measured weight: {scope.measured_weight.toPrecision(5)} {scope.unit}{!heapTable && ` · interval ${scope.interval_start}–${scope.interval_end} ${scope.interval_unit} (${scope.clock})`} · {scope.aggregation}. {scope.rows.length === 0 ? "No function samples/aggregates; no zero-cost conclusion is supported." : ""}</p>}
          {scope && selected.call_tree_available &&
            (callTree?.run === selected.id && callTree.thread === thread
              ? <CallTreeReading key={`${selected.id}:${thread}`} value={callTree} close={() => setCallTree(null)}
                openSource={location => {
                  const source = selected.sources[location.path];
                  if (!selected.source_changed && typeof source === "string" && selected.identity.source_hashes[location.path]) {
                    revealCaptured(location, source);
                  }
                }}
                searchMember={searchMember && (name => { closePanel(); searchMember(name); })} />
              : <button type="button" className="btn" disabled={pending}
                onClick={() => { void showCallTree(selected.id, thread); }}>Show call tree</button>)}
          <label>{heapTable ? "Filter object types" : "Filter functions or source"}<input value={filter} onChange={e => { setFilter(e.target.value); setLimit(100); }} /></label>
          <table><thead><tr>{heapTable
            ? <>{heapHeading("type", "Object type")}{heapHeading("weight", scope?.name)}</>
            : <><th>Function / source anchor</th><th>Self ({scope?.unit})</th><th>Inclusive (overlap)</th><th>Stack observations</th><th>Total / primitive calls</th></>}</tr></thead><tbody>{rows.slice(0, limit).map((row, index) => {
            if (heapTable) return <tr key={row.frame.name}>
              <td>{row.frame.name}
                {selected.recording?.name.endsWith(".gcdump") && <>
                  <button type="button" className="coverage-link" disabled={pending}
                    aria-label={`Paths to GC roots for ${row.frame.name}`}
                    onClick={() => { void showHeapPaths(selected.id, row.frame.name); }}>Paths to GC roots</button>
                  <button type="button" className="coverage-link" disabled={pending}
                    aria-label={`Retained size for ${row.frame.name}`}
                    onClick={() => { void showRetainedSize(selected.id, row.frame.name); }}>Retained size</button>
                </>}
              </td><td>{row.self_weight.toLocaleString()}</td>
            </tr>;
            const target = profileTarget(selected, row.frame);
            const query = !target && searchMember ? row.member_query : undefined;
            return <tr key={index}>
              <td><button className="coverage-link" disabled={!target}
                title={!target ? "This frame has no captured source location." : undefined}
                onClick={() => {
                  if (target) revealCaptured(target, target.source);
                }}>{row.frame.name} · {row.frame.file ?? "native/unresolved"}:{row.frame.line ?? "unknown"}
                {target?.mapped ? " → document" : target ? "" : " · unresolved source"}</button>
                {query && searchMember && <button type="button" className="coverage-link"
                  onClick={() => { closePanel(); searchMember(query); }}>Search workspace for {query}</button>}
              </td>
              <td>{row.self_weight.toPrecision(5)}</td><td>{row.inclusive_weight.toPrecision(5)}</td>
              <td>{row.samples ?? "unavailable"}</td><td>{row.total_calls ?? "unavailable"} / {row.primitive_calls ?? "unavailable"}</td>
            </tr>;
          })}</tbody></table>
          {heapTable && !rows.length && !!filter.trim() && <p>No matching object types.</p>}
          {rows.length > limit && <button className="btn" onClick={() => setLimit(n => n + 100)}>Show more {heapTable ? "types" : "functions"} ({rows.length - limit})</button>}
          {heapPaths?.run === selected.id && <section aria-label="Paths to GC roots">
            <h4>{heapPaths.type}</h4>
            <button type="button" className="btn" onClick={() => setHeapPaths(null)}>Hide root paths</button>
            {heapPaths.paths.length
              ? <ol>{heapPaths.paths.map((path, index) => <li key={index} style={{ overflowWrap: "anywhere" }}>{path.join(" → ")}</li>)}</ol>
              : <p>No path to this type was found in the recorded graph.</p>}
            {heapPaths.truncated && <p>The search reached its path or traversal limit.</p>}
          </section>}
          {heapRetained?.run === selected.id && <section aria-label="Retained size">
            <h4>{heapRetained.type}</h4>
            <button type="button" className="btn" onClick={() => setHeapRetained(null)}>Hide retained size</button>
            <p>{heapRetained.instances.toLocaleString()} reachable instances · {heapRetained.shallow_bytes.toLocaleString()} shallow bytes · {heapRetained.retained_bytes.toLocaleString()} retained bytes in the recorded graph</p>
          </section>}
          <p>{selected.report.limitations.join(" · ")}</p>
        </> : <p>Profile unavailable. Missing measurement is not zero cost.</p>}
        <div className="coverage-controls"><label>{heapTable ? "Compare heap snapshots" : "Compare recorded workload"}<select disabled={pending} value={other} onChange={e => { setOther(e.target.value); setOtherThread(""); setComparison(null); }}><option value="">Choose run</option>{runs.filter(r => r.id !== selected.id && r.report?.threads.length && (!heapTable || r.report.format === "dotnet-heapstat")).map(r => <option key={r.id} value={r.id}>{r.id.slice(0, 8)} · {r.source_state} · {r.labels.join(", ")}</option>)}</select></label>{other && <label>Scope in second run<select disabled={pending} value={otherThread} onChange={e => { setOtherThread(e.target.value); setComparison(null); }}><option value="">Choose scope</option>{otherScopes.map((scope, index) => <option key={index} value={index}>{scope.name} · {scope.unit}</option>)}</select></label>}<button className="btn" disabled={pending || !other || otherThread === ""} title={pending ? "An operation is already in progress." : !other ? "Choose a second profile to compare." : otherThread === "" ? "Choose a scope in the second run." : undefined} onClick={() => { setComparisonQuery(""); void compare(selected.id); }}>{heapTable ? "Compare snapshots" : "Compare profile costs"}</button></div>{comparison && comparison.left === selected.id && comparison.right === other && (
          <details open>
            <summary>Profile comparison</summary>
            <p>{comparison.left_scope} ({comparison.left_source_state}) → {comparison.right_scope} ({comparison.right_source_state}). {heapTable ? "Same process instance." : comparison.same_sources ? "Same source revision." : "Different source revisions."}</p>
            <form onSubmit={event => {
              event.preventDefault();
              if (!pending) void compare(selected.id, comparisonQuery.trim());
            }}>
              <label>{heapTable ? "Find compared types" : "Find compared functions"}
                <input value={comparisonQuery} onChange={event => setComparisonQuery(event.target.value)} />
              </label>
              <button className="btn" disabled={pending}>Search comparison</button>
            </form>
            {comparison.filter && <p>{comparison.total ? "Matches" : "No matches"} for “{comparison.filter}”</p>}
            <table aria-label={heapTable ? "Compared object types" : "Compared function costs"}>
              <thead><tr><th>{heapTable ? "Object type" : "Function"}</th><th>{heapTable ? "First" : "First self"} ({comparison.unit})</th><th>{heapTable ? "Second" : "Second self"} ({comparison.unit})</th><th>Change ({comparison.unit})</th></tr></thead>
              <tbody>{comparison.rows.map(({ frame, left, right, self_delta }, index) => (
                <tr key={index}><td>{frame.name}{frame.file && ` · ${frame.file}:${frame.line ?? "?"}`}</td><td>{left?.self_weight.toPrecision(5) ?? "Unavailable"}</td><td>{right?.self_weight.toPrecision(5) ?? "Unavailable"}</td><td>{self_delta?.toPrecision(5) ?? "Unavailable"}</td></tr>
              ))}</tbody>
            </table>
            {comparison.total > comparison.rows.length && <p>Showing {comparison.rows.length} of {comparison.total} {heapTable ? "types" : "functions"}.</p>}
            {comparison.next != null && <button type="button" className="btn" disabled={pending}
              onClick={() => { void compare(selected.id, comparison.filter, comparison); }}>Show more comparison rows</button>}
            <p>{comparison.scope}</p>
          </details>
        )}
        <ProfileEvidence key={`${selected.id}:${selected.status}`} run={selected} />
      </>}
    </main></div>
  </section></div>;
}
</storycode:copy>

### Assemble `apps/web/src/performance/PerformanceTools.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/performance/PerformanceTools.tsx"><storycode:paste select="#f-1b2de125f849-profileCall"/><storycode:paste select="#f-1b2de125f849-PerformanceTools"/><storycode:paste select="#f-1b2de125f849-PerformancePanel"/></storycode:file>

</storycode:doc>
