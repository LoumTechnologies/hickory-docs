<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Adapt a shared coverage surface without weakening source authority

For maintainers changing workspace services independently of the editor renderer.

The engine owns runners, retained results and measurement identities. This UI adapter owns transport, editor selection and navigation. Normalize JavaScript/TypeScript aliases into their existing collector family while leaving unsupported language IDs explicit. Keep positive reported positions separate from a file open: no observed execution-source change and a valid captured hash of the actual authored owner are required before requesting an exact reveal. A host must still check that hash against its current buffer.

<ui:copy id="coverage-surface-navigation">
import type {CoverageDiscovery,CoverageRun} from "./types";
export interface CoverageSourceNavigation {path:string;line:number|null;sourceHash:string|null;sourceState:"current"|"historical"|"unknown";runId:string|null}
export interface CoverageSurfaceClient {
  call:<T>(body:Record<string,unknown>)=>Promise<T>;
  select:(run:CoverageRun|null)=>void;
  navigate:(location:CoverageSourceNavigation,current:()=>boolean)=>boolean|void|Promise<boolean|void>;
  retireNavigation?:()=>void;
}
export function coverageLanguage(language:string){return ["javascript","javascriptreact","typescriptreact","jsx","tsx"].includes(language)?"typescript":language;}
/** A reported line needs a captured owner hash and no observed execution-source change. */
export function coverageSourceNavigation(run:CoverageRun|null,path:string,line:number|null,discovery:CoverageDiscovery|null=null):CoverageSourceNavigation {
  const listing=discovery?.version===1?discovery:null;
  const mappings=run?run.mappings:listing?.mappings;
  const mapping=line===null?undefined:mappings?.[path]?.[line];
  const owner=mapping?.path??path,position=mapping?.line??line;
  const hashes=run?.identity.source_hashes??listing?.source_hashes??{};
  const stable=run?run.source_changed_during_run===false:!!listing&&listing.source_changed_during_discovery===false;
  const observed=stable?hashes[owner]??null:null;
  const hash=observed&&/^[0-9a-f]{64}$/i.test(observed)?observed.toLowerCase():null;
  const precise=!!hash&&position!==null&&Number.isInteger(position)&&position>0;
  return {path:owner,line:precise?position:null,sourceHash:hash,sourceState:run?.source_state??listing?.source_state??"unknown",runId:run?.id??null};
}
</ui:copy>

Focus the witnesses on mapped ownership, changed execution source, unversioned discovery and unbound/invalid positions. A historical whole-project record can still identify an unchanged file; this does not make its entire scope current.

<ui:copy id="coverage-surface-navigation-witness">
import {expect,it} from "vitest";
import {coverageSourceNavigation,coverageLanguage} from "./CoverageSurface";
import type {CoverageDiscovery,CoverageRun} from "./types";
function run():CoverageRun {return {id:"record",mode:"automated",status:"completed",started_ms:0,project:".",language:"python",labels:[],group:null,source_state:"historical",identity:{collector:"provider",version:"1",configuration:"config",scope:".",source_hashes:{"app.py":"a".repeat(64),"note.md":"b".repeat(64)}},argv:[],output:"",error:null,exit_code:0,tests:[],evidence:null,metadata:{groups:{},manual:{},tests:{}},source_changed_during_run:false,manual_verdict:null,notes:"",checkpoints:[],parent:null,mappings:{"app.py":{1:{path:"note.md",line:4}}}};}
it("normalizes one collector family without pretending unsupported languages have a collector",()=>{expect(coverageLanguage("typescriptreact")).toBe("typescript");expect(coverageLanguage("go")).toBe("go");});
it("binds mapped owner locations to their own captured bytes, independently of global history",()=>{
  const record=run();expect(coverageSourceNavigation(record,"app.py",1)).toMatchObject({path:"note.md",line:4,sourceHash:"b".repeat(64),sourceState:"historical"});
  delete record.identity.source_hashes["note.md"];expect(coverageSourceNavigation(record,"app.py",1)).toMatchObject({path:"note.md",line:null,sourceHash:null});
  expect(coverageSourceNavigation(record,"app.py",null).line).toBeNull();
  record.identity.source_hashes["app.py"]="malformed";expect(coverageSourceNavigation(record,"app.py",2).line).toBeNull();
  record.source_changed_during_run=true;expect(coverageSourceNavigation(record,"app.py",2).line).toBeNull();
});
it("keeps changed or unversioned runner listings readable without positional authority",()=>{
  const discovery:CoverageDiscovery={version:1,tests:[],output:"",metadata:{groups:{},manual:{},tests:{}},project:".",language:"python",discovery:"runner",source_hashes:{"test.py":"c".repeat(64)},source_state:"current",source_changed_during_discovery:false,source_frozen:false,workspace_id:"workspace",fingerprint:"listing"};
  expect(coverageSourceNavigation(null,"test.py",2,discovery)).toMatchObject({line:2,sourceHash:"c".repeat(64)});
  discovery.mappings={"test.py":{2:{path:"Tests.md",line:7}}};
  discovery.source_hashes["Tests.md"]="d".repeat(64);
  expect(coverageSourceNavigation(null,"test.py",2,discovery)).toMatchObject({path:"Tests.md",line:7,sourceHash:"d".repeat(64)});
  discovery.source_changed_during_discovery=true;expect(coverageSourceNavigation(null,"test.py",2,discovery).line).toBeNull();
  expect(coverageSourceNavigation(null,"test.py",2,{...discovery,version:2} as unknown as CoverageDiscovery).sourceState).toBe("unknown");
  expect(coverageSourceNavigation(null,"test.py",-1,{...discovery,source_changed_during_discovery:false}).line).toBeNull();
});
</ui:copy>

<ui:file path="apps/web/src/coverage/CoverageSurface.test.ts"><ui:paste select="#coverage-surface-navigation-witness"/></ui:file>
<ui:file path="apps/web/src/coverage/CoverageSurface.ts"><ui:paste select="#coverage-surface-navigation"/></ui:file>
These view witnesses inject the product's own surface adapter to control reply ordering. They prove that a newer selection or a closed surface cannot reinstall old editor coverage, that pending history reads coalesce, and that fresh discovery replaces old result rows. A host navigation refusal keeps the report readable. They do not simulate or certify a third-party test runner.

A comparison witness labels outcomes missing from one run as unobserved, even across saved revisions. A large-run witness verifies that only one page renders and that search can find cases from any page. A case filter witness checks the retained status counts and combines exact status with text. It hides all rows and checks that replay still uses the selected run ID.

The replay witness compares two historical failures. The stable original can
be replayed after a later save, while source that changed during the original
execution leaves the failure readable and the replay control disabled.

The Kotlin witness opens the shared panel from an Android unit test. Its
configuration request uses the workspace directory, and runner actions
remain disabled. The native embedding uses the same control path.

<ui:copy id="coverage-surface-lifecycle-witness">
import {cleanup,render,screen,fireEvent,waitFor,act} from "@testing-library/react";
import {afterEach,expect,it,vi} from "vitest";
import {CoveragePanel} from "./CoverageTools";
import type {CoverageSurfaceClient} from "./CoverageSurface";
import type {CoverageDiscovery,CoverageRun} from "./types";
afterEach(cleanup);
function record(id:string):CoverageRun{return {id:id.repeat(32),mode:"automated",status:"completed",started_ms:1,project:".",language:"python",group:null,labels:[],identity:{collector:"provider",version:"1",configuration:"config",scope:".",source_hashes:{"app.py":"a".repeat(64)}},source_state:"current",source_changed_during_run:false,tests:[],output:"",error:null,exit_code:0,evidence:null,metadata:{groups:{},manual:{},tests:{}},manual_verdict:null,notes:"",argv:[],checkpoints:[],parent:null,mappings:{}};}
function deferred<T>(){let resolve!:(value:T)=>void;const promise=new Promise<T>(done=>resolve=done);return {promise,resolve};}
function client(read:(body:Record<string,unknown>)=>Promise<unknown>){return {call:vi.fn(read) as CoverageSurfaceClient["call"],select:vi.fn(),navigate:vi.fn()} satisfies CoverageSurfaceClient;}
it.each([false,true])("reads directory settings without a Kotlin runner (embedded=%s)",async embedded=>{
  const metadata={groups:{},manual:{},tests:{}};
  const surface=client(async body=>body.action==="list"?{runs:[]}:{metadata});
  render(<CoveragePanel close={()=>{}} client={surface} initialLanguage="kotlin"
    initialPath="app/src/test/kotlin/Test.kt" embedded={embedded}/>);
  expect((screen.getByLabelText("Project directory") as HTMLInputElement).value).toBe(".");
  expect(screen.getByText(/run the appropriate Gradle task/)).toBeTruthy();
  for(const name of ["Discover runner cases","Run saved project with coverage"]){
    expect((screen.getByRole("button",{name}) as HTMLButtonElement).disabled).toBe(true);
  }
  fireEvent.click(screen.getByRole("button",{name:"Read project groups and profiles"}));
  await waitFor(()=>expect(surface.call).toHaveBeenCalledWith({action:"inspect",path:".",language:"kotlin"}));
});
it.each([["fsharp", "src/Checks.fs"], ["vb", "src/Checks.vb"]])(
  "discovers project coverage without replacing the viewed %s source path", async (language, path) => {
    const metadata = {groups:{}, manual:{}, tests:{}};
    const surface = client(async body => body.action === "list" ? {runs:[]} : {metadata, tests:[]});
    render(<CoveragePanel close={() => {}} client={surface} initialLanguage={language} initialPath={path}/>);
    const discover = screen.getByRole("button", {name:"Discover runner cases"}) as HTMLButtonElement;
    expect(discover.disabled).toBe(false);
    fireEvent.click(discover);
    await waitFor(() => expect(surface.call).toHaveBeenCalledWith({action:"discover", path, language, source_locations:false}));
  },
);
it.each([false, true])("opens coverage with an active solution filter (embedded=%s)", async embedded => {
  const path = "Filters/Selected.slnf";
  const metadata = {groups:{}, manual:{}, tests:{}};
  const surface = client(async body => body.action === "list" ? {runs:[]} : {metadata, tests:[]});
  render(<CoveragePanel close={() => {}} client={surface} initialLanguage="json" initialPath={path} embedded={embedded}/>);
  expect((screen.getByLabelText("Project or source file") as HTMLInputElement).value).toBe(path);
  expect((screen.getByLabelText("Language") as HTMLSelectElement).value).toBe("csharp");
  fireEvent.click(screen.getByRole("button", {name:"Discover runner cases"}));
  await waitFor(() => expect(surface.call).toHaveBeenCalledWith({
    action:"discover", path, language:"csharp", source_locations:false,
  }));
});
it.each([["Project.csproj", "csharp"], ["Project.fsproj", "fsharp"], ["Project.vbproj", "vb"], ["All.slnx", "csharp"]])(
  "opens %s with its .NET coverage runner", (path, language) => {
    const surface = client(async () => ({runs:[]}));
    render(<CoveragePanel close={() => {}} client={surface} initialLanguage="xml" initialPath={path}/>);
    expect((screen.getByLabelText("Project or source file") as HTMLInputElement).value).toBe(path);
    expect((screen.getByLabelText("Language") as HTMLSelectElement).value).toBe(language);
  },
);
it.each([false, true])("shows .NET names before source and guards the later snapshot (changed=%s)", async changed => {
  const run = record("a");
  const initial: CoverageDiscovery = {
    version:1, tests:[{id:"Suite.Case",status:"discovered",output:"",path:null,line:null,labels:[]}],
    output:"",metadata:run.metadata,project:".",language:"csharp",discovery:"runner",
    source_hashes:{"App.cs":"a".repeat(64)},source_state:"current",source_changed_during_discovery:false,
    source_frozen:false,workspace_id:"root",fingerprint:"names",
  };
  const pending = deferred<CoverageDiscovery>();
  const surface = client(async body => body.action === "list" ? {runs:[]}
    : body.source_locations === false ? initial : pending.promise);
  render(<CoveragePanel close={() => {}} client={surface} initialLanguage="csharp" />);
  fireEvent.click(screen.getByRole("button",{name:"Discover runner cases"}));
  fireEvent.click(await screen.findByText(/discovered · Suite.Case/));
  expect(screen.getByText("Finding test source locations…")).toBeTruthy();
  expect(surface.call).toHaveBeenCalledWith({action:"discover-source",path:".",language:"csharp"});
  expect((screen.getByRole("button",{name:"Run saved project with coverage"}) as HTMLButtonElement).disabled).toBe(false);
  expect(screen.queryByRole("button",{name:"Open source line 7"})).toBeNull();

  await act(async () => {
    pending.resolve({...initial, tests:[{...initial.tests[0],path:"App.cs",line:7},
        {...initial.tests[0],id:"Not.In.Original",path:"App.cs",line:8}],
      source_hashes:{"App.cs":(changed?"b":"a").repeat(64)},fingerprint:"with-source"});
    await pending.promise;
  });
  expect(screen.queryByText("Finding test source locations…")).toBeNull();
  expect(screen.queryByText(/Not.In.Original/)).toBeNull();
  expect(Boolean(screen.queryByRole("button",{name:"Open source line 7"}))).toBe(!changed);
});
it("links repeated VSTest names only when the structured target locations agree", async () => {
  const run=record("a");
  const test=(id:string)=>({id,status:"discovered",output:"",path:null,line:null,labels:[]});
  const initial:CoverageDiscovery={version:1,tests:[test("Same"),test("Same"),test("Different"),test("Different"),test("Mismatch"),test("Mismatch")],
    output:"",metadata:run.metadata,project:".",language:"csharp",discovery:"runner",source_hashes:{"App.cs":"a".repeat(64)},
    source_state:"current",source_changed_during_discovery:false,source_frozen:false,workspace_id:"root",fingerprint:"names"};
  const located={...initial,tests:[{...test("Same"),path:"App.cs",line:7},{...test("Same"),path:"App.cs",line:7},
    {...test("Different"),path:"App.cs",line:8},{...test("Different"),path:"App.cs",line:9},
    {...test("Mismatch"),path:"App.cs",line:10}]};
  const surface=client(async body=>body.action==="list"?{runs:[]}:body.action==="discover-source"?located:initial);
  render(<CoveragePanel close={()=>{}} client={surface} initialLanguage="csharp"/>);
  fireEvent.click(screen.getByRole("button",{name:"Discover runner cases"}));
  await waitFor(()=>expect(screen.queryByText("Finding test source locations…")).toBeNull());
  expect(await screen.findAllByRole("button",{name:"Open source line 7"})).toHaveLength(2);
  for(const line of [8,9,10])expect(screen.queryByRole("button",{name:`Open source line ${line}`})).toBeNull();
  expect(screen.queryByRole("button",{name:"Run this test with coverage"})).toBeNull();
});
it("enables exact MTP selection without closing an open case", async () => {
  const run = record("a");
  const initial: CoverageDiscovery = {
    version:1, tests:[{id:"Check",status:"discovered",output:"",path:null,line:null,labels:[]}],
    output:"",metadata:run.metadata,project:".",language:"csharp",discovery:"runner",
    source_hashes:{"Cases.cs":"a".repeat(64)},source_state:"current",source_changed_during_discovery:false,
    source_frozen:false,workspace_id:"root",fingerprint:"names",can_run_cases:false,
  };
  const pending = deferred<CoverageDiscovery>();
  const surface = client(async body => {
    if (body.action === "list") return {runs:[]};
    if (body.action === "discover") return initial;
    if (body.action === "discover-source") return pending.promise;
    return run;
  });
  render(<CoveragePanel close={() => {}} client={surface} initialLanguage="csharp" />);
  fireEvent.click(screen.getByRole("button",{name:"Discover runner cases"}));
  const summary = await screen.findByText(/discovered · Check/);
  const row = summary.closest("details")!;
  row.open = true;
  expect(screen.queryByRole("button",{name:"Run this test with coverage"})).toBeNull();
  const id = "mtp-uid:12a6eb8f-8a67-85ac-b61e-d8cae5c12a79";
  await act(async () => {
    pending.resolve({...initial, tests:[{...initial.tests[0],id,runner_name:"Check",path:"Cases.cs",line:3}],
      can_run_cases:true,case_selection:"mtp-uid",fingerprint:"guids"});
    await pending.promise;
  });
  expect(screen.getByText(/discovered · Check/).closest("details")).toBe(row);
  expect(row.open).toBe(true);
  fireEvent.click(screen.getByRole("button",{name:"Run this test with coverage"}));
  await waitFor(() => expect(surface.call).toHaveBeenCalledWith(expect.objectContaining({
    action:"run-discovered",case_id:id,source_locations:true,discovery_fingerprint:"guids",
  })));
});
it.each([false,true])("stops the active run or manual checkpoint owner (manual=%s)", async manual => {
  const parent = {...record("a"), mode:manual?"manual":"automated", status:manual?"collecting":"completed"};
  const selected = {...record("b"), mode:parent.mode, parent:parent.id, status:manual?"completed":"running"};
  const surface = client(async body => {
    if (body.action === "list") return {runs:[parent,selected]};
    if (body.action === "stop") return {id:body.id,status:"stopping"};
    return body.id === selected.id ? selected : parent;
  });
  render(<CoveragePanel close={() => {}} client={surface}/>);
  fireEvent.click(await screen.findByRole("button",{name:new RegExp(selected.id)}));
  if (manual) fireEvent.click(screen.getByText("Human or AI manual testing"));
  const button = await screen.findByRole("button",{name:manual?"Stop collection":"Stop test run"});
  await waitFor(() => expect((button as HTMLButtonElement).disabled).toBe(false));
  fireEvent.click(button);
  await waitFor(() => expect(surface.call).toHaveBeenCalledWith(expect.objectContaining({
    action:"stop",id:manual?parent.id:selected.id,
  })));
  const stopping = await screen.findByRole("button",{name:manual?"Stopping collection…":"Stopping test run…"});
  expect((stopping as HTMLButtonElement).disabled).toBe(true);
});
it("stops background runs independently of the selected report and history filter", async () => {
  const report = {...record("a"),labels:["viewing"]};
  const first = {...record("b"),status:"running"};
  const second = {...record("c"),status:"running"};
  const firstReply = deferred<{id:string;status:string}>();
  let summary = [report,first,second];
  const surface = client(async body => {
    if (body.action === "list") return {runs:summary};
    if (body.action === "stop" && body.id === first.id) return firstReply.promise;
    if (body.action === "stop" && body.id === second.id) {
      summary = [report,first,{...second,status:"stopped"}];
      return {id:second.id,status:"stopping"};
    }
    return report;
  });
  render(<CoveragePanel close={() => {}} client={surface}/>);
  fireEvent.click(await screen.findByRole("button",{name:new RegExp(report.id)}));
  await screen.findByText(report.id,{selector:"code"});
  fireEvent.change(screen.getByLabelText("Labels / history filter (comma separated)"),{target:{value:"viewing"}});
  const firstStop = screen.getByRole("button",{name:`Stop test run ${first.id.slice(0,8)}`}) as HTMLButtonElement;
  const secondStop = screen.getByRole("button",{name:`Stop test run ${second.id.slice(0,8)}`}) as HTMLButtonElement;
  fireEvent.click(firstStop);
  expect(firstStop.disabled).toBe(true);
  expect(secondStop.disabled).toBe(false);
  fireEvent.click(secondStop);
  await waitFor(() => expect(screen.queryByRole("button",{name:`Stop test run ${second.id.slice(0,8)}`})).toBeNull());
  expect(screen.getByText(report.id,{selector:"code"})).toBeTruthy();
  expect(surface.select).toHaveBeenCalledTimes(1);
  expect(surface.call).toHaveBeenCalledWith({action:"stop",id:first.id});
  expect(surface.call).toHaveBeenCalledWith({action:"stop",id:second.id});
  await act(async () => {
    firstReply.resolve({id:first.id,status:"stopping"});
    await firstReply.promise;
  });
  expect(firstStop.disabled).toBe(true);
});
it("a newer selected run retires an older response and editor-selection effect",async()=>{
  const first=record("a"),second=record("b"),held=deferred<CoverageRun>();
  const surface=client(async body=>body.action==="list"?{runs:[first,second]}:body.id===first.id?held.promise:second);
  render(<CoveragePanel close={()=>{}} client={surface}/>);
  fireEvent.click(await screen.findByRole("button",{name:new RegExp(first.id)}));
  fireEvent.click(screen.getByRole("button",{name:new RegExp(second.id)}));
  await waitFor(()=>expect(surface.select).toHaveBeenCalledWith(second));
  await act(async()=>{held.resolve(first);await held.promise;});
  expect(surface.select).not.toHaveBeenCalledWith(first);expect(screen.getByText(second.id,{selector:"code"})).toBeTruthy();
});
it("closing retires late selection and deduplicates pending history reads",async()=>{
  const run=record("a"),history=deferred<{runs:CoverageRun[]}>(),held=deferred<CoverageRun>();
  const surface=client(body=>body.action==="list"?history.promise:held.promise);
  const view=render(<CoveragePanel close={()=>{}} client={surface}/>);
  fireEvent.click(screen.getByRole("button",{name:"Refresh runs"}));fireEvent.click(screen.getByRole("button",{name:"Refresh runs"}));
  expect(surface.call).toHaveBeenCalledTimes(1);
  await act(async()=>{history.resolve({runs:[run]});await history.promise;});
  fireEvent.click(await screen.findByRole("button",{name:new RegExp(run.id)}));view.unmount();
  await act(async()=>{held.resolve(run);await held.promise;});expect(surface.select).not.toHaveBeenCalled();
});
it.each([false, true])("admits historical failures only from stable runs (changed=%s)", async changed => {
  const run = record("a");
  run.status = "failed";
  run.source_state = "historical";
  run.source_changed_during_run = changed;
  run.tests = [{id:"test_app.py::test_case",status:"failed",output:"original failure",path:"test_app.py",line:1,labels:[]}];
  const surface = client(async body => body.action === "list" ? {runs:[run]} : run);
  render(<CoveragePanel close={() => {}} client={surface} initialLanguage="python" />);
  fireEvent.click(await screen.findByRole("button",{name:new RegExp(run.id)}));
  await screen.findByText(/failed · test_app.py::test_case/);
  const replay = screen.getByRole("button",{name:"Rerun failed tests from selected run"}) as HTMLButtonElement;
  expect(replay.disabled).toBe(changed);
});
it.each([false,true])("reruns only new comparison failures from the selected report (stale=%s)", async stale => {
  const selected = {...record("a"),status:"failed",source_changed_during_run:stale};
  const other = record("b"), replay = {...record("c"),status:"running"};
  const row = (id:string) => ({id,status:"failed",output:"",path:"app.py",line:1,labels:[]});
  selected.tests = [row("first"),row("second"),row("existing"),row("unobserved")];
  const surface = client(async body => {
    if (body.action === "list") return {runs:[selected,other]};
    if (body.action === "compare") return {kind:"tests",same_source:true,unchanged:1,changes:[
      {id:"first",name:"First",selected:"failed",other:"passed"},
      {id:"second",name:"Second",selected:"failed",other:"passed"},
      {id:"unobserved",name:"Unobserved",selected:"failed",other:null},
    ]};
    if (body.action === "rerun-case") {
      if (body.case_id) throw Error("Exact saved case could not be revalidated");
      return replay;
    }
    return body.id === replay.id ? replay : selected;
  });
  render(<CoveragePanel close={() => {}} client={surface}/>);
  fireEvent.click(await screen.findByRole("button",{name:new RegExp(selected.id)}));
  fireEvent.change(await screen.findByLabelText("Compare with"),{target:{value:other.id}});
  fireEvent.change(screen.getByLabelText("Metric"),{target:{value:"tests"}});
  fireEvent.click(screen.getByRole("button",{name:"Compare test outcomes"}));
  const batch = await screen.findByRole("button",{name:"Rerun all new failures with coverage"}) as HTMLButtonElement;
  expect(batch.disabled).toBe(stale);
  expect(screen.queryByRole("button",{name:"Rerun new failure Unobserved with coverage"})).toBeNull();
  const first = screen.queryByRole("button",{name:"Rerun new failure First with coverage"});
  if (stale) {
    expect(first).toBeNull();
    return;
  }
  expect(first).toBeTruthy();
  fireEvent.click(first!);
  await screen.findByText(/Exact saved case could not be revalidated/);
  expect(screen.getByText(/First · Other: passed → Selected: failed/)).toBeTruthy();
  expect(surface.call).toHaveBeenCalledWith(expect.objectContaining({
    action:"rerun-case",id:selected.id,case_id:"first",
  }));
  fireEvent.click(batch);
  await screen.findByText(replay.id,{selector:"code"});
  expect(surface.call).toHaveBeenCalledWith(expect.objectContaining({
    action:"rerun-case",id:selected.id,case_ids:["first","second"],
  }));
  expect(screen.queryByText(/First · Other: passed → Selected: failed/)).toBeNull();
});
it("opens and compares the original replay report outside the recent history list", async () => {
  const original = {...record("a"),status:"failed"};
  const replay = {...record("b"),replay:{run_id:original.id,case_ids:["Suite.One","Suite.Two"]}};
  const surface = client(async body => {
    if (body.action === "list") return {runs:[replay]};
    if (body.action === "compare") return {kind:"tests",same_source:true,unchanged:1,outside_selection:23,
      changes:[{id:"Suite.Two",name:"Missing case",other:"failed",selected:null}]};
    return body.id === original.id ? original : replay;
  });
  render(<CoveragePanel close={() => {}} client={surface} initialSelectedId={replay.id} />);
  expect(await screen.findByText(/Replayed 2 cases/)).toBeTruthy();
  const baseline = screen.getByLabelText("Compare with") as HTMLSelectElement;
  expect(baseline.value).toBe(original.id);
  expect((screen.getByLabelText("Metric") as HTMLSelectElement).value).toBe("tests");
  fireEvent.click(screen.getByRole("button",{name:"Compare test outcomes"}));
  await waitFor(() => expect(surface.call).toHaveBeenCalledWith({
    action:"compare",id:replay.id,other:original.id,metric:"tests",
  }));
  await screen.findByText(/1 case differences, 1 unchanged. 23 cases outside the replay selection/);
  expect(screen.getByText(/Missing case · Other: failed → Selected: unobserved/)).toBeTruthy();
  fireEvent.click(screen.getByRole("button",{name:"Open original test run"}));
  await screen.findByText(original.id,{selector:"code"});
  expect(surface.call).toHaveBeenCalledWith({action:"get",id:original.id});
  expect((screen.getByLabelText("Compare with") as HTMLSelectElement).value).toBe("");
  expect(screen.queryByText(/Replayed 2 cases/)).toBeNull();
});
it.each([["python","failure"], ["go","test diagnostic"], ["csharp","failure"]])(
  "opens the authored %s failure separately from the test declaration", async (language, description) => {
  const run = {...record("a"),status:"failed",language};
  run.tests = [{id:"test_failure",status:"failed",output:"helper.py:2: AssertionError",
    path:"app.py",line:1,labels:[],failure_location:{path:"helper.py",line:2}}];
  run.mappings = {"helper.py":{2:{path:"Helpers.md",line:7}}};
  run.identity.source_hashes["Helpers.md"] = "b".repeat(64);
  const surface = client(async body => body.action === "list" ? {runs:[run]} : run);
  surface.navigate.mockResolvedValue(false);
  render(<CoveragePanel close={() => {}} client={surface}/>);
  fireEvent.click(await screen.findByRole("button",{name:new RegExp(run.id)}));
  fireEvent.click(await screen.findByText(/failed · test_failure/));
  fireEvent.click(screen.getByRole("button",{name:`Open ${description} line 7`}));
  await waitFor(() => expect(surface.navigate).toHaveBeenCalledWith(
    expect.objectContaining({path:"Helpers.md",line:7,sourceHash:"b".repeat(64),runId:run.id}), expect.any(Function),
  ));
  fireEvent.click(screen.getByRole("button",{name:"Open source line 1"}));
  await waitFor(() => expect(surface.navigate).toHaveBeenCalledWith(
    expect.objectContaining({path:"app.py",line:1,sourceHash:"a".repeat(64),runId:run.id}), expect.any(Function),
  ));
});
it("opens an identified branch comparison at the other run's authored source", async () => {
  const selected = record("a"), other = record("b");
  other.mappings = {"app.py":{7:{path:"Checks.md",line:12}}};
  other.identity.source_hashes["Checks.md"] = "d".repeat(64);
  const held = deferred<CoverageRun>();
  let delay = false;
  const surface = client(async body => {
    if (body.action === "list") return {runs:[selected, other]};
    if (body.action === "compare") return {
      shared:[], left_only:[], right_only:["app.py:7:-1"], missed:[], denominator:1,
      locations:{right_only:[{path:"app.py",line:7,branch:"7:-1"}]},
    };
    return body.id === other.id ? delay ? held.promise : other : selected;
  });
  surface.navigate.mockReturnValue(false);
  render(<CoveragePanel close={() => {}} client={surface} />);
  fireEvent.click(await screen.findByRole("button",{name:new RegExp(selected.id)}));
  fireEvent.change(await screen.findByLabelText("Compare with"),{target:{value:other.id}});
  fireEvent.change(screen.getByLabelText("Metric"),{target:{value:"branch"}});
  fireEvent.click(screen.getByRole("button",{name:"Compare compatible groups"}));
  fireEvent.click(await screen.findByText("Only other (1)"));
  const branch = screen.getByRole("button",{name:"app.py:7 · 7:-1"});
  fireEvent.click(branch);
  await waitFor(() => expect(surface.navigate).toHaveBeenCalledWith({
    path:"Checks.md",line:12,sourceHash:"d".repeat(64),sourceState:"current",runId:other.id,
  }, expect.any(Function)));

  await waitFor(() => expect((branch as HTMLButtonElement).disabled).toBe(false));
  delay = true;
  fireEvent.click(branch);
  fireEvent.change(screen.getByLabelText("Metric"),{target:{value:"line"}});
  await act(async () => held.resolve(other));
  expect(surface.navigate).toHaveBeenCalledTimes(1);
});
it("shows test recovery and unobserved cases across saved revisions", async () => {
  const selected = record("a"), other = record("b");
  selected.tests = [
    {id:"fixed",status:"passed",output:"",path:"app.py",line:1,labels:[]},
    {id:"regression",status:"failed",output:"",path:null,line:null,labels:[],failure_location:{path:"helper.py",line:3}},
  ];
  selected.mappings = {"app.py":{1:{path:"Tests.md",line:7}},"helper.py":{3:{path:"Helpers.md",line:9}}};
  selected.identity.source_hashes["Tests.md"] = "b".repeat(64);
  selected.identity.source_hashes["Helpers.md"] = "d".repeat(64);
  other.tests = [
    {id:"absent",status:"passed",output:"",path:"app.py",line:2,labels:[]},
    {id:"fixed",status:"failed",output:"",path:null,line:null,labels:[],failure_location:{path:"helper.py",line:3}},
  ];
  other.mappings = {"helper.py":{3:{path:"Helpers.md",line:8}}};
  other.identity.source_hashes["Helpers.md"] = "e".repeat(64);
  other.identity.source_hashes["app.py"] = "c".repeat(64);
  let delayed: Promise<CoverageRun> | undefined;
  const surface = client(async body => {
    if (body.action === "list") return {runs:[selected, other]};
    if (body.action === "compare") return {kind:"tests",same_source:false,unchanged:1,
      timings:{measured:1,changes:[{id:"timed",name:"Timed test",selected_ms:145,other_ms:25}]},changes:[
      {id:"fixed",name:"Fixed test",selected:"passed",other:"failed",other_has_failure_location:true},
      {id:"absent",name:"Other test",selected:null,other:"passed",other_has_source:true},
      {id:"regression",name:"Regression test",selected:"failed",other:"passed"},
      {id:"not-compared",name:"Previously skipped test",selected:"failed",other:"skipped"},
    ]};
    return body.id === other.id ? delayed ?? other : selected;
  });
  render(<CoveragePanel close={() => {}} client={surface} />);
  fireEvent.click(await screen.findByRole("button",{name:new RegExp(selected.id)}));
  fireEvent.change(await screen.findByLabelText("Compare with"),{target:{value:other.id}});
  fireEvent.change(screen.getByLabelText("Metric"),{target:{value:"tests"}});
  fireEvent.click(screen.getByRole("button",{name:"Compare test outcomes"}));
  expect(await screen.findByText(/The runs used different saved sources/)).toBeTruthy();
  expect(screen.getByText(/Fixed test · Other: failed → Selected: passed/)).toBeTruthy();
  fireEvent.click(screen.getByText("Timing differences (1 of 1 measured passing cases)"));
  expect(screen.getByText("Timed test · 120 ms slower (25 → 145 ms)")).toBeTruthy();
  expect(screen.getByText(/Other test · Other: passed → Selected: unobserved/)).toBeTruthy();
  const outcome = screen.getByLabelText("Test outcome filter");
  fireEvent.change(outcome,{target:{value:"failures"}});
  expect(screen.getByText(/Regression test · Other: passed → Selected: failed/)).toBeTruthy();
  expect(screen.queryByText(/Fixed test · Other:/)).toBeNull();
  expect(screen.queryByText(/Previously skipped test · Other:/)).toBeNull();
  fireEvent.change(outcome,{target:{value:"recoveries"}});
  expect(screen.getByText(/Fixed test · Other: failed → Selected: passed/)).toBeTruthy();
  expect(screen.queryByText(/Regression test · Other:/)).toBeNull();
  fireEvent.change(outcome,{target:{value:"other"}});
  expect(screen.getByText(/Other test · Other: passed → Selected: unobserved/)).toBeTruthy();
  expect(screen.getByText(/Previously skipped test · Other: skipped → Selected: failed/)).toBeTruthy();
  fireEvent.change(outcome,{target:{value:"all"}});

  expect(surface.call).toHaveBeenCalledWith({action:"compare",id:selected.id,other:other.id,metric:"tests"});
  expect(screen.queryByRole("button",{name:"Open selected source for Other test"})).toBeNull();
  surface.navigate.mockResolvedValue(false);
  fireEvent.click(screen.getByRole("button",{name:"Open selected source for Fixed test"}));
  await waitFor(() => expect(surface.navigate).toHaveBeenCalledWith(
    expect.objectContaining({path:"Tests.md",line:7,sourceHash:"b".repeat(64),runId:selected.id}),
    expect.any(Function),
  ));

  fireEvent.click(screen.getByRole("button",{name:"Open other source for Other test"}));
  await waitFor(() => expect(surface.navigate).toHaveBeenCalledWith(
    expect.objectContaining({path:"app.py",line:2,sourceHash:"c".repeat(64),runId:other.id}),
    expect.any(Function),
  ));
  fireEvent.click(screen.getByRole("button",{name:"Open selected failure for Regression test"}));
  await waitFor(() => expect(surface.navigate).toHaveBeenCalledWith(
    expect.objectContaining({path:"Helpers.md",line:9,sourceHash:"d".repeat(64),runId:selected.id}),
    expect.any(Function),
  ));
  fireEvent.click(screen.getByRole("button",{name:"Open other failure for Fixed test"}));
  await waitFor(() => expect(surface.navigate).toHaveBeenCalledWith(
    expect.objectContaining({path:"Helpers.md",line:8,sourceHash:"e".repeat(64),runId:other.id}),
    expect.any(Function),
  ));
  const held = deferred<CoverageRun>();
  delayed = held.promise;
  surface.navigate.mockClear();
  fireEvent.click(screen.getByRole("button",{name:"Open other failure for Fixed test"}));
  fireEvent.change(screen.getByLabelText("Metric"),{target:{value:"line"}});
  fireEvent.change(screen.getByLabelText("Metric"),{target:{value:"tests"}});
  await act(async () => { held.resolve(other); await held.promise; });
  expect(surface.navigate).not.toHaveBeenCalled();
});
it("pages large runs and searches across the whole case list", async () => {
  const run = record("a");
  run.tests = Array.from({length: 225}, (_, index) => ({
    id: `case_${index}`, status:"passed", output:"", path:null, line:null, labels:[],
  }));
  const surface = client(async body => body.action === "list" ? {runs:[run]} : run);
  render(<CoveragePanel close={() => {}} client={surface} />);
  fireEvent.click(await screen.findByRole("button",{name:new RegExp(run.id)}));
  await screen.findByText("Cases 1–100 of 225");
  expect(screen.getAllByText(/^passed · case_/)).toHaveLength(100);
  expect(screen.queryByText(/passed · case_224/)).toBeNull();
  fireEvent.click(screen.getByRole("button",{name:"Next test cases"}));
  expect(screen.getByText("Cases 101–200 of 225")).toBeTruthy();
  expect(screen.getAllByText(/^passed · case_/)).toHaveLength(100);
  const filter = screen.getByRole("searchbox",{name:"Filter test cases"});
  fireEvent.change(filter,{target:{value:"case_224"}});
  expect(screen.getByText(/passed · case_224/)).toBeTruthy();
  expect(screen.getByText("Showing 1 of 225 cases.")).toBeTruthy();
  fireEvent.change(filter,{target:{value:""}});
  expect(screen.getByText("Cases 1–100 of 225")).toBeTruthy();
});
it("filters cases locally while failed-only replay uses the whole selected run", async () => {
  const run = record("a");
  run.status = "failed";
  run.tests = [
    {id:"first",duration_ms:0,runner_name:"Reject input",status:"failed",output:"",path:"payments.py",line:1,labels:["smoke"]},
    {id:"other",duration_ms:145,runner_name:"Reject empty",status:"failed",output:"",path:"accounts.py",line:1,labels:[]},
    {id:"passing",runner_name:"Accept input",status:"passed",output:"",path:"payments.py",line:2,labels:["smoke"]},
  ];
  const surface = client(async body => body.action === "list" ? {runs:[run]} : run);
  render(<CoveragePanel close={() => {}} client={surface} />);
  fireEvent.click(await screen.findByRole("button",{name:new RegExp(run.id)}));
  await screen.findByText(/Reject empty/);
  const order = screen.getByLabelText("Test order");
  fireEvent.change(order,{target:{value:"slowest"}});
  expect(screen.getAllByText(/ · (Reject|Accept)/).map(node => node.textContent)).toEqual([
    "failed · Reject empty · accounts.py · 145 ms",
    "failed · Reject input · payments.py · 0 ms · smoke",
    "passed · Accept input · payments.py · smoke",
  ]);
  const filter = screen.getByRole("searchbox",{name:"Filter test cases"});
  const status = screen.getByRole("combobox",{name:"Test status"});
  expect(screen.getByRole("option",{name:"failed (2)"})).toBeTruthy();
  expect(screen.getByRole("option",{name:"passed (1)"})).toBeTruthy();
  fireEvent.change(status,{target:{value:"failed"}});
  expect(screen.queryByText(/Accept input/)).toBeNull();
  expect(screen.getByText("Showing 2 of 3 cases.")).toBeTruthy();
  fireEvent.change(filter,{target:{value:"PAYMENTS smoke"}});
  expect(screen.getByText(/Reject input/)).toBeTruthy();
  expect(screen.queryByText(/Reject empty/)).toBeNull();
  expect(screen.getByText("Showing 1 of 3 cases.")).toBeTruthy();
  fireEvent.change(filter,{target:{value:"unmatched"}});
  expect(screen.getByText("No test cases match.")).toBeTruthy();
  fireEvent.click(screen.getByRole("button",{name:"Rerun failed tests from selected run"}));
  await waitFor(() => expect(surface.call).toHaveBeenCalledWith({
    action:"rerun-failed", id:run.id, path:".", language:"python", labels:[],
  }));
});
it("new discovery replaces old result rows and routes navigation through the host guard",async()=>{
  const run=record("a");run.tests=[{id:"old_case",status:"failed",output:"old failure",path:"app.py",line:1,labels:[]}];
  const discovery:CoverageDiscovery={version:1,tests:[{id:"new_case",status:"discovered",output:"",path:"app.py",line:2,labels:[]}],output:"new_case",metadata:run.metadata,project:".",language:"python",discovery:"runner",source_hashes:{"app.py":"a".repeat(64)},source_state:"current",source_changed_during_discovery:false,source_frozen:false,workspace_id:"root",fingerprint:"listing"};
  const surface=client(async body=>body.action==="list"?{runs:[run]}:body.action==="discover"?discovery:run);surface.navigate.mockRejectedValue(new Error("Source changed. Refresh the report."));
  render(<CoveragePanel close={()=>{}} client={surface} initialLanguage="python" embedded/>);
  fireEvent.click(await screen.findByRole("button",{name:new RegExp(run.id)}));await screen.findByText(/failed · old_case/);
  fireEvent.click(screen.getByRole("button",{name:"Discover runner cases"}));await screen.findByText(/discovered · new_case/);
  expect(screen.queryByText(/failed · old_case/)).toBeNull();expect(surface.select).toHaveBeenLastCalledWith(null);
  fireEvent.click(screen.getByText(/discovered · new_case/));fireEvent.click(screen.getByRole("button",{name:"Open source line 2"}));
  await screen.findByText("Error: Source changed. Refresh the report.");
  expect(surface.navigate).toHaveBeenCalledWith(expect.objectContaining({path:"app.py",line:2,sourceHash:"a".repeat(64),runId:null}),expect.any(Function));
  expect(screen.getByRole("dialog",{name:"Tests and code coverage"})).toBeTruthy();
});

it("keeps a report open after its host retires a source reveal",async()=>{
  const run=record("a"),held=deferred<boolean>(),close=vi.fn();
  run.tests=[{id:"case",status:"passed",output:"",path:"app.py",line:2,labels:[]}];
  const surface=client(async body=>body.action==="list"?{runs:[run]}:run);
  surface.navigate.mockReturnValueOnce(held.promise).mockResolvedValueOnce(true);
  render(<CoveragePanel close={close} client={surface} embedded/>);
  fireEvent.click(await screen.findByRole("button",{name:new RegExp(run.id)}));
  fireEvent.click(await screen.findByText(/passed · case/));
  fireEvent.click(screen.getByRole("button",{name:"Open source line 2"}));
  await act(async()=>{held.resolve(false);await held.promise;});
  expect(close).not.toHaveBeenCalled();
  fireEvent.click(screen.getByRole("button",{name:"Open source line 2"}));
  await waitFor(()=>expect(close).toHaveBeenCalledTimes(1));
});
it("refreshes the selected collector body when its summary finishes without replacing a newer selection",async()=>{
  const first=record("a"),second=record("b");first.status="running";let done=false;const held=deferred<CoverageRun>();
  const surface=client(async body=>body.action==="list"?{runs:[{...first,status:done?"completed":"running"},second]}:body.id===second.id?second:done?held.promise:first);
  render(<CoveragePanel close={()=>{}} client={surface}/>);fireEvent.click(await screen.findByRole("button",{name:new RegExp(first.id)}));await waitFor(()=>expect(surface.select).toHaveBeenCalledWith(first));
  done=true;fireEvent.click(screen.getByRole("button",{name:"Refresh runs"}));await waitFor(()=>expect(surface.call).toHaveBeenCalledWith({action:"get",id:first.id}));
  fireEvent.click(screen.getByRole("button",{name:new RegExp(second.id)}));await waitFor(()=>expect(surface.select).toHaveBeenCalledWith(second));const completed={...first,status:"completed",tests:[{id:"late_case",status:"passed",output:"",path:"app.py",line:1,labels:[]}]};await act(async()=>{held.resolve(completed);await held.promise;});expect(surface.select).not.toHaveBeenCalledWith(completed);expect(screen.queryByText(/late_case/)).toBeNull();
});
it("attaches real completed result rows after the selected run leaves running state",async()=>{
 const first=record("a");first.status="running";let done=false;const completed={...first,status:"failed",tests:[{id:"real_failure",status:"failed",output:"assert 1 == 2",path:"app.py",line:2,labels:[]}]};
 const surface=client(async body=>body.action==="list"?{runs:[done?completed:first]}:done?completed:first);render(<CoveragePanel close={()=>{}} client={surface}/>);fireEvent.click(await screen.findByRole("button",{name:new RegExp(first.id)}));await waitFor(()=>expect(surface.select).toHaveBeenCalledWith(first));done=true;fireEvent.click(screen.getByRole("button",{name:"Refresh runs"}));await screen.findByText(/failed · real_failure/);expect(surface.select).toHaveBeenLastCalledWith(completed);
});
it("native test names stay readable while retained identities are source qualified",async()=>{
 const run=record("c");run.tests=[{id:"js-v1:opaque-source-qualified-case",runner_name:"cohort negative",status:"failed",output:"native failure",path:"a.test.js",line:null,labels:[]},{id:"js-v1:empty",runner_name:"",status:"failed",output:"empty-name failure",path:"b.test.js",line:null,labels:[]}];const surface=client(async body=>body.action==="list"?{runs:[run]}:run);render(<CoveragePanel close={()=>{}} client={surface}/>);fireEvent.click(await screen.findByRole("button",{name:new RegExp(run.id)}));expect(await screen.findByText(/failed · cohort negative · a.test.js/)).toBeTruthy();expect(screen.getByText(/failed · "" · b.test.js/)).toBeTruthy();expect(screen.queryByText(/js-v1:opaque-source-qualified-case/)).toBeNull();
});
</ui:copy>

<ui:file path="apps/web/src/coverage/CoverageSurfaceView.test.tsx"><ui:paste select="#coverage-surface-lifecycle-witness"/></ui:file>
</ui:doc>
