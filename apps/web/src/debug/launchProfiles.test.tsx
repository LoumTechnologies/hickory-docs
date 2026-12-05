// Guarantee: docs/guarantees/agent/scoped-reading-surfaces-share-native-actions.md
import {act,cleanup,fireEvent,render,screen,waitFor} from "@testing-library/react";
import {afterEach,beforeEach,expect,it,vi} from "vitest";
import {request} from "../api/client";
import {showTerminalRequest} from "../lib/revealLine";
import {LaunchProfiles,launchWithProfiles,readLaunchProfileLines,withDebugProtocol,type LaunchProfile} from "./launchProfiles";
vi.mock("../api/client",()=>({request:vi.fn()}));
vi.mock("../lib/revealLine",()=>({showTerminalRequest:vi.fn()}));
const profile=(id:string,debug=true):LaunchProfile=>({id,name:id,origin:"application",program:"app.py",command:[],args:[],env:{},cwd:".",build:[],default:false,can_debug:debug});
let workspace=0;
const catalog=(profiles:LaunchProfile[],fingerprint="one")=>({debug_protocol:3,profiles,fingerprint,viewed:"library.py",workspace:`/test/${workspace}`,configuration:".hick-launch.json"});
beforeEach(()=>{workspace++;vi.clearAllMocks();});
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
it("cancels on Escape and preserves the normal source editor",async()=>{
  vi.mocked(request).mockResolvedValue(catalog([profile("a"),profile("b")]));
  render(<><div data-testid="source">source text</div><LaunchProfiles/></>);const start=vi.fn();let pending!:Promise<void>;
  act(()=>{pending=launchWithProfiles({uri:"hick:///app.py"},start);});
  const dialog=await screen.findByRole("dialog");
  fireEvent.keyDown(dialog,{key:"Escape"});await pending;
  expect(start).not.toHaveBeenCalled();expect(screen.getByTestId("source").textContent).toBe("source text");
});
it("refuses code changed while choosing and offers a useful recovery message",async()=>{
  vi.mocked(request).mockResolvedValue(catalog([profile("a")]));
  render(<LaunchProfiles/>);const start=vi.fn();let pending!:Promise<void>;
  act(()=>{pending=launchWithProfiles({uri:"hick:///app.py"},start,{isCurrent:()=>false});});
  await waitFor(()=>expect(screen.getByRole("alert").textContent).toContain("displayed code changed"));
  fireEvent.click(screen.getByRole("button",{name:"Close launch profiles"}));await pending;
  expect(start).not.toHaveBeenCalled();
});
it("explains discovery/configuration failures without starting anything",async()=>{
  vi.mocked(request).mockRejectedValue(new Error("Fix .hick-launch.json: unknown field"));
  render(<LaunchProfiles/>);const start=vi.fn();let pending!:Promise<void>;
  act(()=>{pending=launchWithProfiles({uri:"hick:///app.py"},start);});
  await waitFor(()=>expect(screen.getByRole("alert").textContent).toContain("Fix .hick-launch.json"));
  fireEvent.click(screen.getByRole("button",{name:"Close launch profiles"}));await pending;
  expect(start).not.toHaveBeenCalled();
});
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
