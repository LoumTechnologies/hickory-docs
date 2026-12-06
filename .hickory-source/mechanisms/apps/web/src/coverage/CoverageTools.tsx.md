<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain apps/web/src/coverage/CoverageTools.tsx

A selected collector follows observed history transitions through a guarded body read. Summary rows never replace full report data; changed selection or reader lifetime retires an obsolete refresh.

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-3a1d89696711"></a>
## `apps/web/src/coverage/CoverageTools.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

<a id="f-3a1d89696711-CoverageTools"></a>
### `CoverageTools`

The workspace owns file navigation. Keep the report open until the host
accepts the source link, so the reader can select a different report while
a destination read is in flight.

<storycode:copy id="f-3a1d89696711-CoverageTools">
import { PerformanceTools } from "../performance/PerformanceTools";
import { createPortal } from "react-dom";
import { useCallback, useEffect, useId, useMemo, useRef, useState } from "react";
import { coverageCall } from "./client";
import { LANGUAGE_CAPABILITIES } from "../editor/generated/languages";
import type { CoverageComparison, CoverageDiscovery, CoverageRun, CoverageTestComparison } from "./types";
import {coverageSourceNavigation,coverageLanguage,type CoverageSourceNavigation,type CoverageSurfaceClient} from "./CoverageSurface";
import { selectCoverage } from "./selection";
import { useUiCommands, useUiRevision } from "../lib/uiActionBridge";
import "./coverage.css";

export function CoverageTools({ path, navigate }: { path?: string | null; navigate: CoverageSurfaceClient["navigate"] }) {
  const [open, setOpen] = useState(false);
  const client = useMemo(() => ({ ...browserSurface, navigate }), [navigate]);
  const id = `coverage:${useId()}`, revision = useUiRevision(() => [open, path]);
  const invoke = useUiCommands([{ key: id, command: { subject: id, parent: id, label: open ? "Close test and code coverage tools" : "Open test and code coverage tools", parameters: {}, prerequisites: [], read: () => ({ revision: revision(), enabled: true, value: { open, path: path ?? null } }), execute: async () => { setOpen(value => !value); return { status: "completed", value: { panel_open: !open } }; } } }]);
  return <><PerformanceTools path={path} /><button className="btn" onClick={() => { void invoke(id); }}>Tests &amp; coverage</button>{open && createPortal(<CoveragePanel initialPath={path ?? "."} client={client} close={() => setOpen(false)} />, document.body)}</>;
}
</storycode:copy>
<a id="f-3a1d89696711-CoveragePanel"></a>
### `CoveragePanel`

Inject transport, editor selection and navigation through one adapter. The
default can list and collect reports. Only an attached workspace can reveal
a source link. Closing the surface retires request authority.

<storycode:copy id="f-3a1d89696711-CoveragePanel">
const browserSurface:CoverageSurfaceClient={call:coverageCall,select:selectCoverage,navigate:()=>false};
const coverageRunners = [...new Set(Object.keys(LANGUAGE_CAPABILITIES)
  .filter(language => LANGUAGE_CAPABILITIES[language].includes("TestCoverage"))
  .map(coverageLanguage))];
const casesPerPage = 100;
const maxSelectedCases = 128;
const dotnetLanguages = ["csharp", "fsharp", "vb"];

function distinctFailure(test: CoverageRun["tests"][number] | undefined) {
  const failure = test?.failure_location;
  return test && failure && (failure.path !== test.path || failure.line !== test.line) ? failure : undefined;
}

type OutcomeFilter = "all" | "failures" | "recoveries" | "other";
function outcomeChange(change: CoverageTestComparison["changes"][number]): Exclude<OutcomeFilter,"all"> {
  if (change.other === "passed" && change.selected === "failed") return "failures";
  if (change.other === "failed" && change.selected === "passed") return "recoveries";
  return "other";
}

export function CoveragePanel({ initialPath = ".", initialLanguage="python", initialSelectedId, close, client=browserSurface, embedded=false }: { initialPath?: string;initialLanguage?:string;initialSelectedId?:string|null; close: (navigated?: boolean) => void;client?:CoverageSurfaceClient;embedded?:boolean }) {
  const coverageCall=client.call,selectCoverage=client.select,retireNavigation=client.retireNavigation;
  const live=useRef(true),ticket=useRef(0),selectedId=useRef<string|null>(null),listPending=useRef<Promise<void>|null>(null),listTicket=useRef(0);
  const current=useCallback((id:number)=>live.current&&ticket.current===id,[]);
  useEffect(()=>{live.current=true;return()=>{live.current=false;ticket.current++;listTicket.current++;listPending.current=null;};},[]);
  const closeSurface=(navigated=false)=>{ticket.current++;close(navigated);};
  const [language, setLanguage] = useState(() => {
    const detected = coverageLanguage(initialLanguage);
    // The saved manifest determines the runner even if its text is XML or JSON.
    if (/\.fsproj$/i.test(initialPath)) return "fsharp";
    if (/\.vbproj$/i.test(initialPath)) return "vb";
    if (/\.csproj$/i.test(initialPath)) return "csharp";
    return /\.sln[xf]?$/i.test(initialPath) && !dotnetLanguages.includes(detected) ? "csharp" : detected;
  });
  const [path, setPath] = useState(()=>coverageRunners.includes(language) ? initialPath : ".");
  const [runs, setRuns] = useState<CoverageRun[]>([]), [selected, setSelected] = useState<CoverageRun | null>(null);
  const [group, setGroup] = useState(""), [label, setLabel] = useState(""), [filter, setFilter] = useState("");
  const [url, setUrl] = useState("http://127.0.0.1:9222"), [page, setPage] = useState("");
  const [profile, setProfile] = useState(""), [error, setError] = useState(""), [pending, setPending] = useState(false);
  const [discovered, setDiscovered] = useState<CoverageRun["tests"]>([]), [config, setConfig] = useState<CoverageRun["metadata"] | null>(null);
  const [caseFilter, setCaseFilter] = useState("");
  const [caseStatus, setCaseStatus] = useState("");
  const [casePage, setCasePage] = useState(0);
  const [slowestFirst, setSlowestFirst] = useState(false);
  const [sourceLookup, setSourceLookup] = useState<number | null>(null);
  const [discovery,setDiscovery]=useState<CoverageDiscovery|null>(null);
  const [other, setOther] = useState(""), [metric, setMetric] = useState("line"), [comparison, setComparison] = useState<CoverageComparison | CoverageTestComparison | null>(null);
  const [differenceLimit, setDifferenceLimit] = useState(casesPerPage);
  const [outcomeFilter, setOutcomeFilter] = useState<OutcomeFilter>("all");
  const [timingLimit, setTimingLimit] = useState(casesPerPage);
  const [format, setFormat] = useState("lcov"), [report, setReport] = useState(""), [identity, setIdentity] = useState("");
  const [verdict, setVerdict] = useState("partial"), [notes, setNotes] = useState("");
  const [limit, setLimit] = useState(100);
</storycode:copy>

Deduplicate history reads so a slow list cannot accumulate interval requests. Superseded or closed reads cannot replace newer visible data. Polling is confined to this product's collector records.

<storycode:copy id="coverage-surface-list-lifecycle">
  const refresh = useCallback(():Promise<void>=>{
    if(listPending.current)return listPending.current;
    const id=++listTicket.current;
    const request=coverageCall<{runs:CoverageRun[]}>({action:"list"}).then(value=>{if(live.current&&listTicket.current===id)setRuns(value.runs);}).catch(error=>{if(live.current&&listTicket.current===id)setError(String(error));}).finally(()=>{if(listTicket.current===id)listPending.current=null;});
    listPending.current=request;return request;
  },[coverageCall]);
  useEffect(()=>{void refresh().catch(error=>{if(live.current)setError(String(error));});},[refresh]);
  // Watch only the product's own collector records; never CI or post-commit checks.
  useEffect(()=>{if(!runs.some(run=>run.status==="running"))return;const timer=setInterval(()=>{void refresh().catch(error=>{if(live.current)setError(String(error));});},2000);return()=>clearInterval(timer);},[runs,refresh]);
  const stopRequests = useRef(new Set<string>());
  const [stoppingIds,setStoppingIds] = useState<ReadonlySet<string>>(new Set());
  useEffect(() => {
    let changed = false;
    for (const run of runs) {
      if (run.status !== "running" && run.status !== "collecting") {
        changed = stopRequests.current.delete(run.id) || changed;
      }
    }
    if (changed) setStoppingIds(new Set(stopRequests.current));
  }, [runs]);
  // Stopping a background run must leave the report reader and its in-flight
  // source reveal alone. Each request is bound to the run's own identity.
  const stopRun=async(runId:string)=>{
    if (stopRequests.current.has(runId)) return;
    stopRequests.current.add(runId);
    setStoppingIds(new Set(stopRequests.current));
    try {
      await coverageCall<CoverageRun>({action:"stop",id:runId});
      if (live.current) await refresh();
    } catch(error) {
      stopRequests.current.delete(runId);
      if (live.current) {
        setStoppingIds(new Set(stopRequests.current));
        setError(String(error));
      }
    }
  };
  const inputRevision = useRef(0);
  const inputs=useRef("");inputs.current=JSON.stringify([path,language,inputRevision.current]);
  const setReplayBaseline = useCallback((run: CoverageRun) => {
    setOther(previous => run.replay?.run_id ?? (previous === run.id ? "" : previous));
    if (run.replay) setMetric("tests");
  }, []);
  const install=(run:CoverageRun)=>{setReplayBaseline(run);setComparison(null);setCasePage(0);setSelected(run);selectedId.current=run.id;selectCoverage(run);setNotes(run.notes);setConfig(run.metadata);};
</storycode:copy>

Each explicit operation receives a ticket. A newer selection or command retires older replies, without pretending that a runner already admitted by the engine was canceled. Project settings and discovery additionally retain their requested input scope. A discovery reply clears the selected run view so it cannot accidentally show old results as newly discovered cases.

<storycode:copy id="coverage-surface-operation-lifecycle">
  const act=async(action:string,extra:Record<string,unknown>={})=>{
    retireNavigation?.();
    const id=++ticket.current;setPending(true);setError("");
    try {
      const controlRun = selected?.mode === "manual" && ["checkpoint","browser-checkpoint"].includes(action)
        ? selected.parent ?? selected.id : selected?.id;
      const value=await coverageCall<CoverageRun>({action,path,language,...(group?{group}:{}),labels:label.split(",").map(value=>value.trim()).filter(Boolean),...(controlRun ? {id:controlRun} : {}),...extra});
      if(value.id) {const run=await coverageCall<CoverageRun>({action:"get",id:value.id});if(current(id))install(run);}
      if(live.current)await refresh();
    }catch(error){if(current(id))setError(String(error));}finally{if(current(id))setPending(false);}
  };
  const choose=useCallback(async(id:string)=>{
    retireNavigation?.();
    const request=++ticket.current;setPending(true);setError("");
    try {const run=await coverageCall<CoverageRun>({action:"get",id});if(current(request)){setReplayBaseline(run);setCasePage(0);setSelected(run);selectedId.current=run.id;setPath(run.manifest||run.project||".");setLanguage(coverageLanguage(run.language));setGroup(run.group??"");setConfig(run.metadata);setNotes(run.notes);selectCoverage(run);setComparison(null);}}
    catch(error){if(current(request))setError(String(error));}finally{if(current(request))setPending(false);}
  },[coverageCall,selectCoverage,retireNavigation,current,setReplayBaseline]);
  useEffect(()=>{if(initialSelectedId&&initialSelectedId!==selectedId.current)void choose(initialSelectedId);},[initialSelectedId,choose]);
  // List rows omit report bodies. Refresh the selected body only when its observed
  // status/source state transitions, and never borrow a newer user operation.
  useEffect(()=>{
    const id=selected?.id,summary=runs.find(run=>run.id===id);
    if(!id||!summary||summary.status===selected?.status&&summary.source_state===selected?.source_state)return;
    const request=ticket.current;let active=true;
    void coverageCall<CoverageRun>({action:"get",id}).then(run=>{
      if(active&&current(request)&&selectedId.current===id){setSelected(run);selectCoverage(run);}
    }).catch(error=>{if(active&&current(request)&&selectedId.current===id)setError(String(error));});
    return()=>{active=false;};
  },[runs,selected?.id,selected?.status,selected?.source_state,coverageCall,current,selectCoverage]);
  const inspect=async()=>{
    const id=++ticket.current,basis=inputs.current;setPending(true);setError("");
    try {const value=await coverageCall<{metadata:CoverageRun["metadata"]}>({action:"inspect",path,language});if(current(id)&&inputs.current===basis)setConfig(value.metadata);}
    catch(error){if(current(id))setError(String(error));}finally{if(current(id))setPending(false);}
  };
  const discover=async()=>{
    retireNavigation?.();
    const id=++ticket.current,basis=inputs.current;setPending(true);setError("");setComparison(null);
    const request = {action:"discover",path,language};
    const canEnrich = dotnetLanguages.includes(language);
    const admitted = () => current(id) && inputs.current === basis;
    try {
      const value = await coverageCall<CoverageDiscovery>(canEnrich ? {...request, source_locations:false} : request);
      if (!admitted()) return;
      setCasePage(0);setDiscovered(value.tests);setConfig(value.metadata);
      setDiscovery(value.version===1?value:null);setSelected(null);selectedId.current=null;selectCoverage(null);
      if (canEnrich && value.version === 1 && value.source_state === "current" && value.tests.length) {
        setSourceLookup(id);
        void coverageCall<CoverageDiscovery>({...request, action:"discover-source"}).then(located => {
          if (!admitted() || located.version !== 1 || located.source_state !== "current"
            || value.workspace_id !== located.workspace_id || value.project !== located.project || value.manifest !== located.manifest
            || value.language !== located.language) return;
          const hashes = Object.entries(value.source_hashes);
          if (hashes.length !== Object.keys(located.source_hashes).length
            || hashes.some(([file,hash]) => located.source_hashes[file] !== hash)) return;
          if (located.case_selection === "mtp-uid" && located.can_run_cases && located.tests.length === value.tests.length) {
            setDiscovery(located);
            setDiscovered(located.tests);
            return;
          }
          const counts = new Map<string, number>();
          for (const test of value.tests) counts.set(test.id, (counts.get(test.id) ?? 0) + 1);
          const locations = new Map<string, {path:string|null;line:number|null;count:number;consistent:boolean}>();
          for(const test of located.tests){
            const previous=locations.get(test.id);
            if(previous){
              previous.count++;
              previous.consistent = previous.consistent && previous.path===test.path && previous.line===test.line;
            }else locations.set(test.id,{path:test.path,line:test.line,count:1,consistent:true});
          }
          const tests = value.tests.map(test => {
            const location = locations.get(test.id);
            return location?.consistent && counts.get(test.id) === location.count && location.path && location.line
              ? {...test, path:location.path, line:location.line} : test;
          });
          setDiscovery({...value, tests, mappings:located.mappings});
          setDiscovered(tests);
        }).catch(() => {}).finally(() => setSourceLookup(lookup => lookup === id ? null : lookup));
      }
    }catch(error){if(current(id))setError(String(error));}finally{if(current(id))setPending(false);}
  };
  const comparisonRevision = useRef(0);
  const comparisonBasis=useRef("");
  comparisonBasis.current=JSON.stringify([selected?.id,other,metric,comparisonRevision.current]);
  const compare=async()=>{
    const id=++ticket.current,basis=comparisonBasis.current;setPending(true);setError("");setComparison(null);setOutcomeFilter("all");setDifferenceLimit(casesPerPage);setTimingLimit(casesPerPage);
    try {const value=await coverageCall<CoverageComparison | CoverageTestComparison>({action:"compare",id:selected?.id,other,metric});if(current(id)&&basis===comparisonBasis.current)setComparison(value);}
    catch(error){if(current(id))setError(String(error));}finally{if(current(id))setPending(false);}
  };
</storycode:copy>

Measurement rows, source ownership and reported results remain separate. Use the source-navigation model to distinguish a precise, hash-bound reveal from an unbound file open. The host checks the report choice and current buffer before revealing. A retired request returns false so the panel stays readable. A new report choice retires navigation immediately, including while the replacement report is still loading.

Comparison rows use the recorded path and line directly, including for opaque
branch IDs. Rows covered only by the other run resolve against that run's
mapping. Changing either report or the metric retires a reveal in flight.

<storycode:copy id="coverage-surface-source-projection">
  const supported=coverageRunners.includes(language);
  const canDiscover = coverageRunners.includes(language);
  const failed = selected?.tests.filter(test => test.status === "failed") ?? [];
  const replayStable = selected?.mode === "automated" && selected.source_changed_during_run === false;
  const goCaseSupported = (test: CoverageRun["tests"][number]) => {
    if (!selected || selected.language !== "go") return true;
    const prefix = test.id.split("::", 1)[0] + "::";
    const peers = selected.tests.filter(other => other.id.startsWith(prefix));
    return (selected.source_state === "current" || !!test.path && !!test.line) &&
      !!test.runner_name && /^[\p{L}\p{N}_]+$/u.test(test.runner_name) &&
      peers.filter(other => other.runner_name === test.runner_name).length === 1 &&
      !peers.some(other => other.runner_name?.startsWith(`${test.runner_name}/`));
  };
  const mtpCaseSupported = (test: CoverageRun["tests"][number]) =>
    selected?.identity.collector !== "mtp-codecoverage" || selected.source_state === "current" && !!test.runner_name;
  const canReplayCase = (test: CoverageRun["tests"][number]) => {
    switch (selected?.language) {
      case "ruby": return test.id.startsWith("minitest-v1:") && !!test.path && !!test.runner_name;
      case "php": return test.id.startsWith("phpunit-v1:") && !!test.path && !!test.runner_name;
      case "bats": return test.id.startsWith("bats-v1:") && !!test.path;
      case "lua": return test.id.startsWith("busted-v1:") && !!test.path && !!test.line;
      default: return goCaseSupported(test) && mtpCaseSupported(test);
    }
  };
  const canRerunGo = failed.every(goCaseSupported);
  const canRerunMtp = failed.every(mtpCaseSupported);
  const canRerun = replayStable && selected.status === "failed" && failed.length > 0 && failed.every(canReplayCase);
  const liveDiscovery = !selected && discovery?.source_state === "current" && discovery.can_run_cases
    ? discovery : null;
  const canRunOne = (test: CoverageRun["tests"][number]) => {
    if (liveDiscovery) {
      return test.status === "discovered" && liveDiscovery.tests.filter(item => item.id === test.id).length === 1;
    }
    return replayStable && ["completed", "failed"].includes(selected.status) &&
      ["passed", "failed", "skipped"].includes(test.status) &&
      selected.tests.filter(caseResult => caseResult.id === test.id).length === 1 && canReplayCase(test);
  };
  const runSelected = (selection: {case_id: string} | {case_ids: string[]}) => {
    if (liveDiscovery) {
      return act("run-discovered", {...selection, discovery_fingerprint: liveDiscovery.fingerprint,
        source_locations: liveDiscovery.case_selection === "mtp-uid" || !dotnetLanguages.includes(liveDiscovery.language)});
    }
    return act("rerun-case", selection);
  };
  const selectionScope = selected?.id ?? liveDiscovery?.fingerprint;
  const [caseSelection, setCaseSelection] = useState<{scope?: string; ids: string[]}>({ids: []});
  const selectedCaseIds = caseSelection.scope === selectionScope ? caseSelection.ids : [];
  const toggleCase = (id: string, checked: boolean) => {
    setCaseSelection(previous => {
      const ids = previous.scope === selectionScope ? previous.ids : [];
      return {scope: selectionScope, ids: checked
        ? [...new Set([...ids, id])].slice(0, maxSelectedCases)
        : ids.filter(value => value !== id)};
    });
  };
  useEffect(() => setCaseSelection({ids: []}), [selectionScope]);
  const activeId = selected?.mode === "manual" ? selected.parent ?? selected.id : selected?.id;
  const activeStatus = runs.find(run => run.id === activeId)?.status ?? selected?.status;
  const active = activeStatus === "running" || activeStatus === "collecting";
  const automatedActive = active && selected?.mode === "automated";
  const manualActive = active && selected?.mode === "manual";
  const stopping = activeId !== undefined && stoppingIds.has(activeId);
  const files = Object.entries(selected?.evidence?.report.files ?? {});
  const rows = files.flatMap(([file, data]) => Object.entries(data.lines).map(([n, count]) => ({ file, line: +n, count, countsAvailable: data.line_counts })));
  const filtered = rows.filter(row => !filter || `${row.file}:${row.line} ${row.count ? "covered" : "uncovered"}`.includes(filter));
  const visibleRuns = runs.filter(r => r.status === "running" || r.status === "collecting"
    || !label || label.split(",").some(l => [...r.labels, ...(r.evidence?.labels ?? [])].includes(l.trim())));
  const results = selected?.tests ?? discovered;
  const caseStatusCounts = new Map<string, number>();
  for (const test of results) {
    caseStatusCounts.set(test.status, (caseStatusCounts.get(test.status) ?? 0) + 1);
  }
  const visibleCaseStatus = caseStatusCounts.has(caseStatus) ? caseStatus : "";
  const caseTerms = caseFilter.toLowerCase().trim().split(/\s+/).filter(Boolean);
  const matchedCases = results.flatMap((test, index) => {
    if (visibleCaseStatus && test.status !== visibleCaseStatus) return [];
    const fields = [test.runner_name, test.id, test.path, test.status, ...test.labels];
    const matches = caseTerms.every(term => fields.some(field => field?.toLowerCase().includes(term)));
    const rowName = selected ? test.id : test.runner_name ?? test.id;
    return matches ? [{test, key: `${rowName}:${index}`}] : [];
  });
  const hasTestDurations = results.some(test => test.duration_ms != null);
  if (slowestFirst && hasTestDurations) {
    matchedCases.sort((left, right) => (right.test.duration_ms ?? -1) - (left.test.duration_ms ?? -1));
  }
  const casePageCount = Math.ceil(matchedCases.length / casesPerPage);
  const visibleCasePage = Math.min(casePage, Math.max(0, casePageCount - 1));
  const firstCaseIndex = visibleCasePage * casesPerPage;
  const shownCases = matchedCases.slice(firstCaseIndex, firstCaseIndex + casesPerPage);
  const comparedCases = comparison && "kind" in comparison
    ? new Map(selected?.tests.map(test => [test.id, test])) : null;
  const reveal = async (resolve: () => CoverageSourceNavigation | Promise<CoverageSourceNavigation>,
    stillSelected = () => true) => {
    const id = ++ticket.current;
    const admitted = () => current(id) && stillSelected();
    setPending(true);setError("");
    try {
      const location = await resolve();
      if (!admitted()) return;
      const revealed = await client.navigate(location, admitted);
      if (revealed !== false && admitted()) closeSurface(true);
    } catch (error) {
      if (admitted()) setError(String(error));
    } finally {
      if (current(id)) setPending(false);
    }
  };
  const navigate = (file: string, line: number | null) =>
    reveal(() => coverageSourceNavigation(selected, file, line, discovery));
  const outcomeDifferences = comparison && "kind" in comparison ? comparison.changes : [];
  const outcomeCounts = {failures:0,recoveries:0,other:0};
  for (const change of outcomeDifferences) outcomeCounts[outcomeChange(change)]++;
  const visibleDifferences = outcomeFilter === "all" ? outcomeDifferences
    : outcomeDifferences.filter(change => outcomeChange(change) === outcomeFilter);
  // Reuse retained-case admission for comparison actions. Cases present only
  // in the other run and preexisting failures never enter this selection.
  const newFailures = outcomeDifferences.filter(change => outcomeChange(change) === "failures");
  const canReplayNewFailure = (id: string) => {
    const test = comparedCases?.get(id);
    return test?.status === "failed" && canRunOne(test);
  };
  const canReplayNewFailures = newFailures.length > 0 && newFailures.length <= maxSelectedCases
    && newFailures.every(change => canReplayNewFailure(change.id));
  const failureLabel = selected?.language === "go" ? "diagnostic" : "failure";
  const navigateComparisonLocation = (path: string, line: number, useOther: boolean) => {
    const basis = comparisonBasis.current;
    return reveal(async () => {
      const run = useOther ? await coverageCall<CoverageRun>({action:"get", id:other}) : selected;
      if (!run || run.id !== (useOther ? other : selected?.id)) {
        throw new Error("The comparison run is unavailable.");
      }
      return coverageSourceNavigation(run, path, line);
    }, () => comparisonBasis.current === basis);
  };
  const navigateOtherCase = (caseId: string, kind: "source" | "failure" = "source") => {
    const basis = comparisonBasis.current;
    return reveal(async () => {
      const run = await coverageCall<CoverageRun>({action:"get", id:other});
      const test = run.tests.find(test => test.id === caseId);
      const location = kind === "failure" ? distinctFailure(test) : test;
      if (run.id !== other || !location?.path) throw new Error("The requested test location is unavailable in the other run.");
      return coverageSourceNavigation(run, location.path, location.line);
    }, () => comparisonBasis.current === basis);
  };
</storycode:copy>

Present project/group controls inside a floating surface. Discovery and automated runs explicitly use saved project files. Native hosts may embed the same surface without adding editor chrome.

Opening Coverage from a file in a language with no built-in collector starts
at the workspace directory. Reading project settings and importing external
reports both accept an explicit directory. Resolving either operation from a
file would require the unavailable runner. The panel names this directory
scope and points Kotlin developers to their Gradle results.

<storycode:copy id="coverage-surface-controls">
  return <div className={`coverage-backdrop${embedded?" coverage-embedded":""}`}><section className="coverage-panel" role="dialog" aria-label="Tests and code coverage" aria-modal={!embedded}>
    <header><h2>Tests &amp; code coverage</h2><button className="btn" onClick={()=>closeSurface()} aria-label="Close coverage">Close</button></header>
    <p>Coverage measures executed code. Test results and manual workflow verdicts are separate. Uninstrumented or missing data is unknown. Runner discovery may build or import the saved project; it does not inspect unsaved drafts.</p>
    {!canDiscover && <p>Use a project directory to read settings or import a coverage report. {language === "kotlin" && "For Kotlin tests, run the appropriate Gradle task and review its test report."}</p>}
    <div className="coverage-controls">
      <label>{canDiscover ? "Project or source file" : "Project directory"}<input value={path} onChange={e => {inputRevision.current++;setPath(e.target.value);setConfig(null);setGroup("");setDiscovery(null);setDiscovered([]);}} /></label>
      <label>Language<select aria-label="Language" value={language} onChange={e => {inputRevision.current++;setLanguage(e.target.value);setConfig(null);setGroup("");setDiscovery(null);setDiscovered([]);}}>{!canDiscover&&<option value={language}>{language} (collector unavailable)</option>}{coverageRunners.map(s => <option key={s} value={s}>{s}</option>)}</select></label>
      <label>Group<select aria-label="Group" value={group} onChange={e => setGroup(e.target.value)}><option value="">All project tests</option>{Object.keys(config?.groups ?? {}).map(g => <option key={g}>{g}</option>)}</select></label>
      <label>Labels / history filter (comma separated)<input value={label} onChange={e => setLabel(e.target.value)} placeholder="happy-path, boundary" /></label>
      <button className="btn" disabled={pending} title={pending ? "An operation is already in progress." : undefined} onClick={() => { void inspect(); }}>Read project groups and profiles</button>
      <button className="btn" disabled={pending||!canDiscover} title={pending ? "An operation is already in progress." : language === "bats" ? "Bats discovery reads saved test declarations without running them." : !canDiscover ? "Select a saved project with test discovery." : undefined} onClick={() => { void discover(); }}>{language === "ruby" ? "Discover saved tests" : "Discover runner cases"}</button>
      <button className="btn" disabled={pending||!supported} title={pending ? "An operation is already in progress." : !supported ? "Select a saved project with a supported coverage runner." : undefined} onClick={() => { void act("run"); }}>Run saved project with coverage</button>
      {automatedActive && activeId && <button className="btn" disabled={stopping} onClick={() => { void stopRun(activeId); }}>
        {stopping ? "Stopping test run…" : "Stop test run"}
      </button>}
      <button className="btn" disabled={pending || !canRerun} title={pending ? "An operation is already in progress." : selected?.source_changed_during_run ? "Saved source changed during the original run. Run the current tests before replaying failures." : !canRerunMtp ? "Replay requires unchanged saved source and verified Microsoft Testing Platform case identities." : !canRerunGo ? "Go reruns require unique failed cases within their packages and no subtests. Replaying after edits also needs the retained declaration links." : !canRerun ? "Select a retained run with source-bound failures." : undefined} onClick={() => { void act("rerun-failed"); }}>Rerun failed tests from selected run</button>
    </div>
</storycode:copy>

Manual collection, imported reports and workflow verdicts stay distinct from automated tests. A paste field makes report import available when a host has no browser file-picker delegate. Unknown identity never becomes zero coverage.

<storycode:copy id="coverage-surface-manual-import">
    <details><summary>Human or AI manual testing</summary>
      <p>Start an instrumented app, exercise it yourself or with an AI, then collect checkpoints. Browser counters use the start-time baseline; reloads or counter resets require a new session.</p>
      <div className="coverage-controls">
        <label>Chrome CDP URL<input value={url} onChange={e => setUrl(e.target.value)} /></label>
        <label>Page URL contains<input value={page} onChange={e => setPage(e.target.value)} placeholder="localhost:3000" /></label>
        <button className="btn" disabled={pending} title={pending ? "An operation is already in progress." : undefined} onClick={() => { void act("manual-start", { url, selector: page || undefined }); }}>Start browser coverage</button>
        <button className="btn" disabled={pending || !manualActive || selected?.argv.length !== 0} title={pending ? "An operation is already in progress." : !manualActive ? "Start coverage collection first." : selected?.argv.length !== 0 ? "Select an active browser coverage run." : undefined} onClick={() => { void act("browser-checkpoint", { url, selector: page || undefined }); }}>Capture browser checkpoint</button>
        <label>Native app profile<input value={profile} list="coverage-profiles" onChange={e => setProfile(e.target.value)} placeholder=".hick-tests.json profile" /><datalist id="coverage-profiles">{Object.keys(config?.manual ?? {}).map(p => <option key={p} value={p} />)}</datalist></label>
        <button className="btn" disabled={pending || !profile} title={pending ? "An operation is already in progress." : !profile ? "Choose an instrumented app profile." : undefined} onClick={() => { void act("manual-start", { profile }); }}>Start instrumented app</button>
        <button className="btn" disabled={pending || !manualActive || !selected?.argv.length} title={pending ? "An operation is already in progress." : !manualActive ? "Start coverage collection first." : !selected?.argv.length ? "Select an active instrumented app run." : undefined} onClick={() => { void act("checkpoint"); }}>Capture app checkpoint</button>
        <button className="btn" disabled={!manualActive || stopping} title={!manualActive ? "Start coverage collection first." : undefined} onClick={() => { if (activeId) void stopRun(activeId); }}>{stopping && manualActive ? "Stopping collection…" : "Stop collection"}</button>
      </div>
      <p>Native profiles supply collector launch, checkpoint and finish commands. Missing collector output is reported as unavailable. AI agents can use the <code>code_coverage</code> tool for the same operations.</p>
    </details>
    <details><summary>Import a standard report</summary><div className="coverage-controls">
      <label>Format<select value={format} onChange={e => setFormat(e.target.value)}>{["lcov", "coverage-py", "cobertura", "istanbul"].map(s => <option key={s}>{s}</option>)}</select></label>
      <label>Report file<input type="file" accept=".json,.xml,.info,.lcov" onChange={e => { const file = e.target.files?.[0]; if (file) void file.text().then(setReport); }} /></label>
      <label>Report contents<textarea value={report} onChange={event=>setReport(event.target.value)} /></label>
      <label>Original identity JSON (optional)<textarea value={identity} onChange={e => setIdentity(e.target.value)} placeholder="Without original source hashes this report remains unknown." /></label>
      <button className="btn" disabled={pending || !report} title={pending ? "An operation is already in progress." : !report ? "Enter a coverage report to import." : undefined} onClick={() => { try { void act("import", { format, raw: report, ...(identity ? { identity: JSON.parse(identity) as unknown } : {}) }); } catch (e) { setError(String(e)); } }}>Import report</button>
    </div></details>
    {error && <p className="error" role="alert">{error}</p>}
</storycode:copy>

The .NET panel renders the native names first and attaches later source locations only when the listing and saved hashes agree. Filtering and execution controls stay usable while locations load. A comparison row opens source from the selected run through the same hash guard as the test listing. Load the other run on demand for its own source and hashes. Retire that request if the comparison changes while it is loading. Retain run/checkpoint history, measurement denominators, branch-data limits, raw output and test failures. Cases with measured durations can be sorted across the whole filtered list, with missing durations last. The status choices report totals for the entire listing. Filter the whole listing before taking the visible page, so a case outside the current page is still searchable. Each status narrows the case text filter by exact outcome and remains a display choice. Replay still uses the full retained failure set, even if the filter hides a failure. Missing provider locations offer a file open. A changed or unversioned listing cannot advertise an exact source position.

<storycode:copy id="coverage-surface-evidence-view">
    <div className="coverage-columns"><nav aria-label="Coverage run history"><h3>Runs and checkpoints</h3><button className="btn" disabled={pending} title={pending ? "An operation is already in progress." : undefined} onClick={() => { void refresh().catch(e => setError(String(e))); }}>Refresh runs</button>
      {visibleRuns.length === 0 && <p>No recorded evidence.</p>}
      {visibleRuns.map(r => <div key={r.id}>
        <button className="coverage-run" aria-pressed={selected?.id === r.id} onClick={() => { void choose(r.id); }}>
          {new Date(r.started_ms).toLocaleString()} · {r.mode} · {r.status}<br />
          {r.source_state} · {r.evidence?.labels.join(", ") || r.labels.join(", ") || "unlabeled"}<br /><small>{r.id}</small>
        </button>
        {(r.status === "running" || r.status === "collecting") && <button className="btn" type="button"
          aria-label={`Stop ${r.mode === "manual" ? "collection" : "test run"} ${r.id.slice(0,8)}`}
          disabled={stoppingIds.has(r.id)} onClick={() => { void stopRun(r.id); }}>
          {stoppingIds.has(r.id) ? "Stopping…" : "Stop"}
        </button>}
      </div>)}
    </nav><main>
      {selected && <><h3>{selected.mode} · {selected.status} · {selected.source_state} source</h3><p>Run <code>{selected.id}</code> · {selected.identity.collector} · scope: {selected.manifest || selected.project || "."} · attribution: {selected.evidence?.attribution ?? "unavailable"}</p>
        {selected.replay && <p>
          Replayed {selected.replay.case_ids.length} {selected.replay.case_ids.length === 1 ? "case" : "cases"}.{" "}
          <button className="coverage-link" type="button" disabled={pending}
            onClick={() => { if (selected.replay) void choose(selected.replay.run_id); }}>Open original test run</button>
        </p>}
        {selected.error && <p role="alert" className="error">{selected.error}</p>}
        <button className="btn" onClick={() => {ticket.current++;setPending(false);selectedId.current=null;selectCoverage(null);}}>Clear editor coverage</button>
        <button className="btn" disabled={pending} title={pending ? "An operation is already in progress." : undefined} onClick={() => { void choose(selected.id); }}>Reload selected run</button>
        {selected.evidence ? <p><strong>{rows.filter(r => r.count > 0).length} / {rows.length} {selected.identity.collector==="go-coverprofile"?"block-start lines reached":"executable lines covered"}</strong>. {files.some(([, f]) => f.branches !== null) ? `${files.reduce((n, [, f]) => n + (f.branches?.filter(b => b.covered).length ?? 0), 0)} / ${files.reduce((n, [, f]) => n + (f.branches?.length ?? 0), 0)} identified branches covered in files with branch data.` : "Identified branch coverage unavailable; provider aggregates, if any, remain in the raw report."}</p> : <p>Coverage unavailable. This is not zero coverage.</p>}
        <div className="coverage-controls"><label>Compare with<select aria-label="Compare with" value={other} onChange={e => {comparisonRevision.current++;setOther(e.target.value);setComparison(null);}}><option value="">Choose another run</option>{selected.replay && !runs.some(run => run.id === selected.replay?.run_id) &&
          <option value={selected.replay.run_id}>{selected.replay.run_id.slice(0,8)} · Original test run</option>}{runs.filter(r => r.id !== selected.id).map(r => <option key={r.id} value={r.id}>{r.id.slice(0, 8)} · {r.source_state} · {r.evidence?.labels.join(", ") || r.labels.join(", ")}</option>)}</select></label><label>Metric<select aria-label="Metric" value={metric} onChange={e => {comparisonRevision.current++;setMetric(e.target.value);setComparison(null);}}><option value="line">Line</option><option value="branch">Identified branch</option><option value="tests">Test outcomes</option></select></label><button className="btn" disabled={pending || !other} title={pending ? "An operation is already in progress." : !other ? "Choose another run." : undefined} onClick={() => { void compare(); }}>{metric === "tests" ? "Compare test outcomes" : "Compare compatible groups"}</button></div>
        {comparison && "kind" in comparison ? <div role="status">
          <p>{comparison.changes.length} case differences, {comparison.unchanged} unchanged.
            {!!comparison.outside_selection && ` ${comparison.outside_selection} ${comparison.outside_selection === 1 ? "case" : "cases"} outside the replay selection.`}
            {!comparison.same_source && " The runs used different saved sources."}</p>
          {outcomeDifferences.length > 0 && <details open><summary>Test outcome differences</summary>
            <label>Test outcome filter<select value={outcomeFilter}
              onChange={event => { setOutcomeFilter(event.target.value as OutcomeFilter); setDifferenceLimit(casesPerPage); }}>
              <option value="all">All changes ({outcomeDifferences.length})</option>
              <option value="failures">New failures ({outcomeCounts.failures})</option>
              <option value="recoveries">Now passing ({outcomeCounts.recoveries})</option>
              <option value="other">Other changes ({outcomeCounts.other})</option>
            </select></label>
            {outcomeFilter !== "recoveries" && outcomeFilter !== "other" && newFailures.length > 1 &&
              <button className="btn" type="button" disabled={pending || !canReplayNewFailures}
                title={newFailures.length > maxSelectedCases ? `Select up to ${maxSelectedCases} cases at a time.`
                  : !canReplayNewFailures ? "At least one failure has no exact replayable identity in the selected run." : undefined}
                onClick={() => { void runSelected({case_ids:newFailures.map(change => change.id)}); }}>
                Rerun all new failures with coverage
              </button>}
            {visibleDifferences.length === 0 && <p role="status">No test outcomes match this filter.</p>}
            <ul>{visibleDifferences.slice(0, differenceLimit).map(change => {
              const test = comparedCases?.get(change.id);
              const failure = distinctFailure(test);
              return <li key={change.id}>
                <span>{change.name} · Other: {change.other ?? "unobserved"} → Selected: {change.selected ?? "unobserved"}</span>
                {test?.path && <button className="coverage-link" disabled={pending}
                  aria-label={`Open selected source for ${change.name}`}
                  onClick={() => { if (test.path) void navigate(test.path, test.line); }}>Open selected source</button>}
                {change.other_has_source && <button className="coverage-link" disabled={pending}
                  aria-label={`Open other source for ${change.name}`}
                  onClick={() => { void navigateOtherCase(change.id); }}>Open other source</button>}
                {failure && <button className="coverage-link" type="button" disabled={pending}
                  aria-label={`Open selected ${failureLabel} for ${change.name}`}
                  onClick={() => { void navigate(failure.path, failure.line); }}>Open selected {failureLabel}</button>}
                {change.other_has_failure_location && <button className="coverage-link" type="button" disabled={pending}
                  aria-label={`Open other ${failureLabel} for ${change.name}`}
                  onClick={() => { void navigateOtherCase(change.id, "failure"); }}>Open other {failureLabel}</button>}
                {outcomeChange(change) === "failures" && canReplayNewFailure(change.id) &&
                  <button className="btn" type="button" disabled={pending}
                    aria-label={`Rerun new failure ${change.name} with coverage`}
                    onClick={() => { void runSelected({case_id:change.id}); }}>Rerun with coverage</button>}
              </li>;
            })}</ul>
            {visibleDifferences.length > differenceLimit && <button className="btn"
              onClick={() => setDifferenceLimit(limit => limit + casesPerPage)}>Show more test differences</button>}
          </details>}
          {comparison.timings && comparison.timings.measured > 0 && <details>
            <summary>Timing differences ({comparison.timings.changes.length} of {comparison.timings.measured} measured passing cases)</summary>
            <ul>{comparison.timings.changes.slice(0, timingLimit).map(timing => {
              const test = comparedCases?.get(timing.id);
              const delta = timing.selected_ms - timing.other_ms;
              return <li key={timing.id}>
                <span>{timing.name} · {Math.abs(delta)} ms {delta > 0 ? "slower" : "faster"} ({timing.other_ms} → {timing.selected_ms} ms)</span>
                {test?.path && <button className="coverage-link" disabled={pending}
                  aria-label={`Open selected source for ${timing.name}`}
                  onClick={() => { if (test.path) void navigate(test.path, test.line); }}>Open selected source</button>}
              </li>;
            })}</ul>
            {comparison.timings.changes.length > timingLimit && <button className="btn"
              onClick={() => setTimingLimit(limit => limit + casesPerPage)}>Show more timing differences</button>}
          </details>}
        </div> : comparison && <div role="status"><p>{selected.source_state !== "current" || runs.find(r => r.id === other)?.source_state !== "current" ? "Historical comparison of compatible recorded sources. " : ""}{comparison.denominator} measured {metric} locations: {comparison.locations?.shared?.length ?? comparison.shared.length} shared, {comparison.locations?.left_only?.length ?? comparison.left_only.length} only selected, {comparison.locations?.right_only?.length ?? comparison.right_only.length} only other, {comparison.locations?.missed?.length ?? comparison.missed.length} missed by both.</p>{([
          ["shared", "Shared"], ["left_only", "Only selected"],
          ["right_only", "Only other"], ["missed", "Missed by both"],
        ] as const).map(([key, title]) => {
          const rows = comparison.locations?.[key];
          return <details key={key}><summary>{title} ({rows?.length ?? comparison[key].length})</summary>
            {rows ? <ul>{rows.slice(0, differenceLimit).map(location => {
              const label = `${location.path}:${location.line}${location.branch === null ? "" : ` · ${location.branch}`}`;
              return <li key={JSON.stringify(location)}><button className="coverage-link" type="button" disabled={pending}
                onClick={() => { void navigateComparisonLocation(location.path, location.line, key === "right_only"); }}>
                {label}
              </button></li>;
            })}</ul> : <pre>{comparison[key].join("\n")}</pre>}
            {rows && rows.length > differenceLimit && <button className="btn" type="button"
              onClick={() => setDifferenceLimit(limit => limit + casesPerPage)}>Show more {title.toLowerCase()} locations</button>}
          </details>;
        })}</div>}
        <label>Filter executable locations<input value={filter} onChange={e => { setFilter(e.target.value); setLimit(100); }} placeholder="file, covered, uncovered" /></label>
        <table><thead><tr><th>Source / document</th><th>Line</th><th>Count</th><th>State</th></tr></thead><tbody>{filtered.slice(0, limit).map(row => <tr key={`${row.file}:${row.line}`}><td><button className="coverage-link" onClick={() => navigate(row.file, row.line)}>{row.file}{selected.mappings[row.file]?.[row.line] ? " → document" : ""}</button></td><td>{row.line}</td><td>{row.countsAvailable ? row.count : "unavailable"}</td><td>{row.count ? "covered" : "uncovered executable"}</td></tr>)}</tbody></table>
        {filtered.length > limit && <button className="btn" onClick={() => setLimit(n => n + 100)}>Show more ({filtered.length - limit})</button>}
        <details><summary>Branches and excluded lines</summary>{files.map(([file, data]) => <div key={file}><strong>{file}</strong><p>{Object.keys(data.branch_totals).length ? <>Aggregate branches: {Object.values(data.branch_totals).reduce((n, v) => n + v[0], 0)} / {Object.values(data.branch_totals).reduce((n, v) => n + v[1], 0)} reported; individual outcome attribution unavailable.</> : "Aggregate branch coverage unavailable."}</p><p>Excluded: {data.excluded.join(", ") || "none reported"}</p>{data.branches === null ? <p>Identified branches unavailable</p> : data.branches.map(b => <div key={b.id}><button className="coverage-link" onClick={() => navigate(file, b.line)}>Line {b.line} · branch {b.id}</button>: {b.covered ? "covered" : "uncovered"} · count {b.count ?? "unavailable"}</div>)}</div>)}</details>
        <details><summary>Collector output and original report</summary><pre>{selected.output || "No runner output"}</pre><pre>{selected.evidence?.report.raw}</pre><pre>{JSON.stringify(selected.identity, null, 2)}</pre></details>
        {selected.mode === "manual" && <div className="coverage-controls"><label>Manual workflow verdict<select value={verdict} onChange={e => setVerdict(e.target.value)}>{["passed", "failed", "partial", "blocked", "untested"].map(v => <option key={v}>{v}</option>)}</select></label><label>Observation / prerequisites<textarea value={notes} onChange={e => setNotes(e.target.value)} /></label><button className="btn" disabled={pending || !!active} title={pending ? "An operation is already in progress." : !!active ? "Stop active coverage collection before recording a verdict." : undefined} onClick={() => { void act("annotate", { verdict, notes }); }}>Record manual verdict</button><p>Recorded verdict: {selected.manual_verdict ?? "none"}</p></div>}
      </>}
      <details open><summary>Test discovery and results ({results.length})</summary>
        {selectedCaseIds.length > 0 && <div className="coverage-controls">
          <button type="button" disabled={pending} onClick={() => { void runSelected({case_ids: selectedCaseIds}); }}>
            Run selected tests with coverage ({selectedCaseIds.length})
          </button>
          <button type="button" disabled={pending} onClick={() => setCaseSelection({ids: []})}>Clear selection</button>
        </div>}
        {!selected&&discovered.length>0&&<p>{discovery?`${discovery.discovery==="source"?"Saved declarations":"Runner listing"} from ${discovery.project||"."} · ${discovery.source_state} saved source. Files were not frozen.`:"Unversioned runner listing. Exact source positions unavailable."}</p>}
        {!selected && sourceLookup === ticket.current && discovered.length > 0 &&
          <p role="status">Finding test source locations…</p>}
        {results.length > 0 && <label>Filter test cases<input type="search" value={caseFilter}
          onChange={event => { setCaseFilter(event.target.value); setCasePage(0); }} placeholder="Name, path, status, or label" /></label>}
        {results.length === 0 && <p>No individual test results available.</p>}
        {(caseStatusCounts.size > 1 || visibleCaseStatus) && <label>Test status<select value={visibleCaseStatus}
          onChange={event => { setCaseStatus(event.target.value); setCasePage(0); }}>
          <option value="">All statuses ({results.length})</option>
          {[...caseStatusCounts].sort(([left], [right]) => left.localeCompare(right)).map(([status, count]) =>
            <option key={status} value={status}>{status} ({count})</option>)}
        </select></label>}
        {hasTestDurations && <label>Test order<select value={slowestFirst ? "slowest" : "runner"}
          onChange={event => { setSlowestFirst(event.target.value === "slowest"); setCasePage(0); }}>
          <option value="runner">Runner order</option>
          <option value="slowest">Slowest first</option>
        </select></label>}
        {casePageCount > 1 ? <div className="coverage-controls">
          <button className="btn" disabled={visibleCasePage === 0}
            onClick={() => setCasePage(visibleCasePage - 1)}>Previous test cases</button>
          <span role="status">Cases {firstCaseIndex + 1}–{firstCaseIndex + shownCases.length} of {matchedCases.length}
            {matchedCases.length !== results.length && ` (${results.length} total)`}</span>
          <button className="btn" disabled={visibleCasePage + 1 === casePageCount}
            onClick={() => setCasePage(visibleCasePage + 1)}>Next test cases</button>
        </div> : (caseTerms.length > 0 || visibleCaseStatus) && results.length > 0 &&
          <p role="status">{matchedCases.length === 0 ? "No test cases match." : `Showing ${matchedCases.length} of ${results.length} cases.`}</p>}
        {shownCases.map(({test,key})=>{
          const location = test.path ? coverageSourceNavigation(selected,test.path,test.line,discovery) : null;
          const failure = distinctFailure(test);
          const failurePosition = failure ? coverageSourceNavigation(selected,failure.path,failure.line) : null;
          return <details key={key}><summary>{canRunOne(test) && <input type="checkbox"
          aria-label={`Select ${test.runner_name || test.id}${test.path ? ` · ${test.path}` : ""}`}
          checked={selectedCaseIds.includes(test.id)}
          disabled={pending || selectedCaseIds.length >= maxSelectedCases && !selectedCaseIds.includes(test.id)}
          onClick={event => event.stopPropagation()}
          onChange={event => toggleCase(test.id, event.target.checked)} />}{test.status} · {test.runner_name==null?test.id:test.runner_name.trim()?test.runner_name:JSON.stringify(test.runner_name)}{test.runner_name!=null&&test.path?` · ${test.path}`:""}{test.duration_ms != null ? ` · ${test.duration_ms} ms` : ""}{test.labels.length > 0 ? ` · ${test.labels.join(", ")}` : ""}</summary>{canRunOne(test)&&<button type="button" disabled={pending} onClick={()=>{void runSelected({case_id:test.id});}}>Run this test with coverage</button>}{test.path&&<button className="coverage-link" onClick={()=>{void navigate(test.path!,test.line);}}>{location?.line?`Open source line ${location.line}`:"Open file (position unavailable)"}</button>}{failure && <button className="coverage-link" type="button" onClick={() => { void navigate(failure.path,failure.line); }}>
          {failurePosition?.line ? `Open ${selected?.language === "go" ? "test diagnostic" : "failure"} line ${failurePosition.line}`
            : selected?.language === "go" ? "Open test diagnostic file" : "Open failure file"}
        </button>}<pre>{test.output||"No failure output"}</pre></details>;})}</details>
    </main></div>
  </section></div>;
}
</storycode:copy>



### Assemble `apps/web/src/coverage/CoverageTools.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/coverage/CoverageTools.tsx"><storycode:paste select="#f-3a1d89696711-CoverageTools"/><storycode:paste select="#f-3a1d89696711-CoveragePanel"/><storycode:paste select="#coverage-surface-list-lifecycle"/><storycode:paste select="#coverage-surface-operation-lifecycle"/><storycode:paste select="#coverage-surface-source-projection"/><storycode:paste select="#coverage-surface-controls"/><storycode:paste select="#coverage-surface-manual-import"/><storycode:paste select="#coverage-surface-evidence-view"/></storycode:file>

</storycode:doc>
