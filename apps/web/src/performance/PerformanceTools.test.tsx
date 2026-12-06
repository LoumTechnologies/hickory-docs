import { afterEach, expect, it, vi } from "vitest";
import { act, cleanup, fireEvent, render, screen, waitFor, within } from "@testing-library/react";
import { PerformancePanel, PerformanceTools } from "./PerformanceTools";
import { selectedPerformance } from "./selection";
import { openLocation } from "../lib/revealLine";
import { request, uploadProfileRecording } from "../api/client";
vi.mock("../api/client", () => ({ request: vi.fn(), uploadProfileRecording: vi.fn() }));
vi.mock("../lib/revealLine", () => ({ openLocation: vi.fn() }));
afterEach(cleanup);
const run = { id: "1".repeat(32), mode: "manual-browser", status: "completed", source_state: "historical", source_changed: false, started_ms: 1, labels: [], sources: {}, mappings: {}, identity: { collector: "V8", version: "1", scope: ".", source_hashes: {} }, report: { limitations: ["sampling"], raw: "{}", format: "chrome-cpu", threads: [{ name: "main", unit: "seconds", measured_weight: 0.2, interval_start: 0, interval_end: 0.2, aggregation: "sampled", rows: [{ frame: { name: "hot", file: null, line: null }, self_weight: 0.1, inclusive_weight: 0.2, samples: 12, total_calls: null, primitive_calls: null }] }] }, output: "" };
// Guarantee: docs/guarantees/execution/profiles-keep-their-measured-scope.md
it("keeps a newer profile selected when an older history read finishes late", async () => {
  const first = { ...run, identity: { ...run.identity, collector:"older collector" } };
  const second = { ...run, id:"2".repeat(32), identity: { ...run.identity, collector:"newer collector" } };
  let complete!: (value: typeof first) => void;
  const held = new Promise<typeof first>(resolve => { complete = resolve; });
  vi.mocked(request).mockImplementation(async (_method, _path, body) => {
    const {action,id} = body as {action:string;id?:string};
    if (action === "inspect") return {profiles:{}} as never;
    if (action === "list") return {runs:[first,second]} as never;
    return (id === first.id ? await held : second) as never;
  });
  render(<PerformancePanel close={() => {}} />);
  fireEvent.click(await screen.findByRole("button",{name:new RegExp(first.id)}));
  fireEvent.click(screen.getByRole("button",{name:new RegExp(second.id)}));
  await screen.findByText("newer collector · completed · historical source");
  await act(async () => { complete(first); await held; });
  expect(screen.queryByText("older collector · completed · historical source")).toBeNull();
  expect(selectedPerformance()?.run.id).toBe(second.id);
});
it("keeps sampled calls unavailable and unresolved native frames visible", async () => {
  vi.mocked(request).mockImplementation(async (_method, _path, body) => ((body as { action: string }).action === "list" ? { runs: [run] } : (body as { action: string }).action === "inspect" ? { profiles: {} } : run) as never);
  render(<PerformancePanel close={() => {}} />);
  fireEvent.click(await screen.findByRole("button", { name: /manual-browser · completed/ }));
  expect(await screen.findByText("V8 · completed · historical source")).toBeTruthy();
  expect((screen.getByRole("button", { name: /hot · native\/unresolved/ }) as HTMLButtonElement).disabled).toBe(true);
  expect(screen.getByText("unavailable / unavailable")).toBeTruthy();
});
it("loads original evidence only on disclosure and keeps it scoped to the selected run", async () => {
  const second = { ...run, id: "2".repeat(32) };
  let release!: (value: { raw: string; output: string }) => void;
  const oldEvidence = new Promise<{ raw: string; output: string }>(resolve => { release = resolve; });
  vi.mocked(request).mockClear();
  vi.mocked(request).mockImplementation(async (_method, _path, body) => {
    const { action, id } = body as { action: string; id?: string };
    if (action === "inspect") return { profiles: {} } as never;
    if (action === "list") return { runs: [run, second] } as never;
    if (action === "evidence") return (id === run.id ? await oldEvidence : { raw: "new evidence", output: "" }) as never;
    return (id === run.id ? run : second) as never;
  });
  const disclose = () => {
    const details = screen.getByText("Environment, source identity and original evidence").closest("details")!;
    details.open = true;
    fireEvent(details, new Event("toggle"));
  };
  render(<PerformancePanel close={() => {}} />);
  fireEvent.click(await screen.findByRole("button", { name: new RegExp(run.id) }));
  await screen.findByText("Environment, source identity and original evidence");
  expect(request).toHaveBeenCalledWith("POST", "/api/performance", { action: "get", id: run.id, include_raw: false });
  expect(request).not.toHaveBeenCalledWith("POST", "/api/performance", { action: "evidence", id: run.id });
  disclose();
  await screen.findByText("Loading original evidence…");
  fireEvent.click(screen.getByRole("button", { name: new RegExp(second.id) }));
  await waitFor(() => expect(selectedPerformance()?.run.id).toBe(second.id));
  disclose();
  await screen.findByText("new evidence");
  await act(async () => { release({ raw: "old evidence", output: "" }); await oldEvidence; });
  expect(screen.queryByText("old evidence")).toBeNull();
});
it("sends a pprof upload as reversible binary evidence", async () => {
  const recording = { ...run, report: { ...run.report, format: "pprof" } };
  vi.mocked(request).mockClear();
  vi.mocked(request).mockImplementation(async (_method, _path, body) => {
    const { action } = body as { action: string };
    if (action === "inspect") return { profiles: {} } as never;
    if (action === "list") return { runs: [] } as never;
    if (action === "evidence") return { raw: "H4sA/w==", output: "" } as never;
    return recording as never;
  });
  render(<PerformancePanel close={() => {}} />);
  fireEvent.change(screen.getByLabelText("Format"), { target: { value: "pprof" } });
  const bytes = new Uint8Array([0x1f, 0x8b, 0x00, 0xff]);
  const file = new File([bytes], "cpu.pprof");
  fireEvent.change(screen.getByLabelText("Profile file"), { target: { files: [file] } });
  fireEvent.click(screen.getByRole("button", { name: "Import profile" }));
  await waitFor(() => expect(request).toHaveBeenCalledWith("POST", "/api/performance",
    expect.objectContaining({ action: "import", format: "pprof", raw: "H4sA/w==" })));
  const disclosure = await screen.findByText("Environment, source identity and original evidence");
  const details = disclosure.closest("details")!;
  details.open = true;
  fireEvent(details, new Event("toggle"));
  const download = (await screen.findByRole("link", { name: "Download original profile" })) as HTMLAnchorElement;
  expect(download.href).toBe("data:application/gzip;base64,H4sA/w==");
});
it("profiles the chosen saved test without replacing its source selection with launch arguments", async () => {
  const selection = {
    version: 1 as const, input: { kind: "saved" as const },
    analysis: { path: "CartTests.cs", source: "saved test" },
    fingerprint: "observed", candidate_id: "cart-test",
    selection: { kind: "name_filter" as const },
  };
  const profile = ".NET test sampling: Cart.Tests.csproj";
  let current = true;
  vi.mocked(request).mockClear();
  vi.mocked(request).mockImplementation(async (_method, _path, body) => {
    const { action } = body as { action: string };
    if (action === "inspect") return { profiles: {
      [profile]: { test_selector: "vstest", accepts_arguments: true, configurations: ["Debug", "Release"] },
      ".NET sampling: Cart.Tests.csproj": { accepts_arguments: true },
    } } as never;
    if (action === "list") return { runs: [] } as never;
    return run as never;
  });
  render(<PerformancePanel close={() => {}} sourceTest={{
    name: "AppliesDiscount", path: "CartTests.cs", request: selection, current: () => current,
  }} />);
  await waitFor(() => expect((screen.getByRole("button", { name: "Run profiler profile" }) as HTMLButtonElement).disabled).toBe(false));
  expect(screen.queryByLabelText("Application arguments (one per line)")).toBeNull();
  expect(screen.queryByText(".NET sampling: Cart.Tests.csproj")).toBeNull();
  current = false;
  fireEvent.click(screen.getByRole("button", { name: "Run profiler profile" }));
  await screen.findByText("Error: The saved test selection changed. Reopen it from Source tests.");
  expect(request).not.toHaveBeenCalledWith("POST", "/api/performance", expect.objectContaining({ action: "run" }));
  current = true;
  fireEvent.change(screen.getByLabelText("Profiling build configuration"), { target: { value: "Release" } });
  fireEvent.click(screen.getByRole("button", { name: "Run profiler profile" }));
  await waitFor(() => expect(request).toHaveBeenCalledWith("POST", "/api/performance", expect.objectContaining({
    action: "run", path: "CartTests.cs", profile, configuration: "Release", arguments: [], source_test: selection,
  })));
});
it("uploads an original recording to the selected provider and opens its retained report", async () => {
  const Binary = { ...run, id: "9".repeat(32), mode: "import", source_state: "unknown" };
  const file = new File([new Uint8Array([70, 76, 82, 0, 255])], "flight.jfr");
  vi.mocked(uploadProfileRecording).mockClear();
  vi.mocked(uploadProfileRecording).mockResolvedValue(Binary as never);
  vi.mocked(request).mockImplementation(async (_method, _path, input) => {
    const { action } = input as { action: string };
    if (action === "list") return { runs: [] } as never;
    if (action === "inspect") return { profiles: {} } as never;
    if (action === "attach-providers") return { providers: [] } as never;
    if (action === "recording-import-providers") return { providers: [
      { id: "dotnet-heap", label: "Managed .NET heap", extension: "gcdump", missing_tool: "dotnet-gcdump" },
      { id: "java-allocation", label: "Java allocation samples", extension: "jfr", missing_tool: null },
    ] } as never;
    return Binary as never;
  });
  render(<PerformancePanel close={() => {}} />);
  fireEvent.click(screen.getByText("Import original recording"));
  expect(await screen.findByText(/Add dotnet-gcdump/)).toBeTruthy();
  fireEvent.change(screen.getByLabelText("Recording format"), { target: { value: "java-allocation" } });
  fireEvent.change(screen.getByLabelText("Recording file"), { target: { files: [file] } });
  fireEvent.click(screen.getByRole("button", { name: "Import recording" }));
  await waitFor(() => expect(uploadProfileRecording).toHaveBeenCalledWith("java-allocation", file));
  await waitFor(() => expect(request).toHaveBeenCalledWith("POST", "/api/performance", expect.objectContaining({
    action: "get", id: Binary.id,
  })));
});
it("offers a binary recording download from the selected run's original evidence", async () => {
  const snapshot = { ...run, recording: { name: "heap.gcdump", bytes: 200, sha256: "recorded-digest" } };
  vi.mocked(request).mockClear();
  vi.mocked(request).mockImplementation(async (_method, _path, body) => {
    const { action } = body as { action: string };
    if (action === "inspect") return { profiles: {} } as never;
    if (action === "attach-providers") return { providers: [] } as never;
    if (action === "list") return { runs: [snapshot] } as never;
    if (action === "evidence") return { raw: "Object Bytes Count Type", output: "" } as never;
    return snapshot as never;
  });
  render(<PerformancePanel close={() => {}} />);
  fireEvent.click(await screen.findByRole("button", { name: new RegExp(snapshot.id) }));
  expect(screen.queryByRole("link", { name: "Download original recording" })).toBeNull();
  fireEvent.click(await screen.findByText("Environment, source identity and original evidence"));
  const link = await screen.findByRole("link", { name: "Download original recording" });
  expect(link.getAttribute("href")).toBe(`/api/performance/${snapshot.id}/recording`);
  expect(link.getAttribute("download")).toBe("heap.gcdump");
});
it("shows managed heap rows as object types and switches between bytes and counts", async () => {
  const typeRow = { ...run.report.threads[0].rows[0], frame: { name: "Sample.Buffer [App.dll]" }, self_weight: 4096 };
  const smallRow = { ...typeRow, frame: { name: "Alpha.Tiny [App.dll]" }, self_weight: 512 };
  const heap = { ...run, source_state: "unknown", recording: { name: "heap.gcdump", bytes: 120, sha256: "receipt" }, report: { ...run.report, format: "dotnet-heapstat", threads: [
    { ...run.report.threads[0], name: "Estimated bytes by type", unit: "bytes", rows: [typeRow, smallRow] },
    { ...run.report.threads[0], name: "Objects by type", unit: "objects", rows: [{ ...typeRow, self_weight: 16 }, { ...smallRow, self_weight: 64 }] },
  ] } };
  const after = { ...heap, id: "b".repeat(32) };
  vi.mocked(request).mockClear();
  vi.mocked(request).mockImplementation(async (_method, _path, body) => {
    const { action, offset, comparison_filter } = body as { action: string; offset?: number; comparison_filter?: string };
    if (action === "inspect") return { profiles: {} } as never;
    if (action === "attach-providers") return { providers: [] } as never;
    if (action === "list") return { runs: [heap, after] } as never;
    if (action === "heap-paths") return {
      run: heap.id, type: typeRow.frame.name, paths: [["[.NET Roots]", "Sample.Buffer [App.dll]"]], truncated: false,
    } as never;
    if (action === "heap-retained-size") return {
      run: heap.id, type: typeRow.frame.name, instances: 16, shallow_bytes: 4096, retained_bytes: 8192,
    } as never;
    if (action === "compare-heap") return {
      left: heap.id, right: after.id, left_scope: "Objects by type", right_scope: "Objects by type",
      left_source_state: "unknown", right_source_state: "unknown", same_sources: null,
      total: comparison_filter ? 1 : 2,
      next: comparison_filter || offset ? null : 1,
      rows: [comparison_filter || offset
        ? { frame: smallRow.frame, left: null, right: { self_weight: 64 }, self_delta: null }
        : { frame: typeRow.frame, left: { self_weight: 16 }, right: { self_weight: 24 }, self_delta: 8 }],
      unit: "objects", scope: "Managed heap snapshots",
    } as never;
    return heap as never;
  });
  render(<PerformancePanel close={() => {}} />);
  fireEvent.click(await screen.findByRole("button", { name: new RegExp(heap.id) }));
  expect(await screen.findByRole("columnheader", { name: "Object type" })).toBeTruthy();
  expect(screen.getByRole("cell", { name: /Sample\.Buffer \[App\.dll\]/ })).toBeTruthy();
  expect(screen.queryByRole("columnheader", { name: "Stack observations" })).toBeNull();
  const typeFilter = screen.getByLabelText("Filter object types");
  fireEvent.change(typeFilter, { target: { value: " BUFFER " } });
  expect(screen.queryByRole("cell", { name: /Alpha.Tiny/ })).toBeNull();
  fireEvent.click(screen.getByRole("button", { name: "Paths to GC roots for Sample.Buffer [App.dll]" }));
  fireEvent.change(typeFilter, { target: { value: "absent" } });
  expect(screen.getByText("No matching object types.")).toBeTruthy();
  fireEvent.change(typeFilter, { target: { value: "" } });
  expect(await screen.findByText("[.NET Roots] → Sample.Buffer [App.dll]")).toBeTruthy();
  fireEvent.click(screen.getByRole("button", { name: "Hide root paths" }));
  fireEvent.click(screen.getByRole("button", { name: "Retained size for Sample.Buffer [App.dll]" }));
  expect(await screen.findByText(/8,192 retained bytes in the recorded graph/)).toBeTruthy();
  fireEvent.click(screen.getByRole("button", { name: "Hide retained size" }));
  fireEvent.change(screen.getByLabelText("Measured thread / profile scope"), { target: { value: "1" } });
  expect(screen.getByRole("cell", { name: "16" })).toBeTruthy();
  fireEvent.click(screen.getByRole("button", { name: "Object type" }));
  expect(screen.getByRole("columnheader", { name: "Object type" }).getAttribute("aria-sort")).toBe("ascending");
  expect(screen.getAllByRole("row")[1].textContent).toContain("Alpha.Tiny");
  const countHeader = screen.getByRole("button", { name: "Objects by type" });
  fireEvent.click(countHeader);
  expect(screen.getAllByRole("row")[1].textContent).toContain("Alpha.Tiny");
  fireEvent.click(countHeader);
  expect(screen.getAllByRole("row")[1].textContent).toContain("Sample.Buffer");
  fireEvent.change(screen.getByLabelText("Compare heap snapshots"), { target: { value: after.id } });
  fireEvent.change(screen.getByLabelText("Scope in second run"), { target: { value: "1" } });
  fireEvent.click(screen.getByRole("button", { name: "Compare snapshots" }));
  expect(await screen.findByRole("table", { name: "Compared object types" })).toBeTruthy();
  expect(screen.getByRole("cell", { name: /^8(?:\.0+)?$/ })).toBeTruthy();
  expect(request).toHaveBeenCalledWith("POST", "/api/performance", expect.objectContaining({
    action: "compare-heap", id: heap.id, other: after.id, thread: 1, right_thread: 1,
  }));
  const search = screen.getByLabelText("Find compared types");
  fireEvent.change(search, { target: { value: " Alpha " } });
  fireEvent.click(screen.getByRole("button", { name: "Show more comparison rows" }));
  await waitFor(() => expect(within(screen.getByRole("table", { name: "Compared object types" })).getAllByRole("row")).toHaveLength(3));
  expect(request).toHaveBeenCalledWith("POST", "/api/performance", expect.objectContaining({
    action: "compare-heap", offset: 1,
  }));
  fireEvent.click(screen.getByRole("button", { name: "Search comparison" }));
  await screen.findByText("Matches for “Alpha”");
  expect(within(screen.getByRole("table", { name: "Compared object types" })).getAllByRole("row")).toHaveLength(2);
  expect(request).toHaveBeenCalledWith("POST", "/api/performance", expect.objectContaining({
    action: "compare-heap", comparison_filter: "Alpha",
  }));
});
it("starts a timed service capture, stops its run, and can take a heap snapshot", async () => {
  let current = {
    ...run, mode: "endpoint-profile", environment: { preferred_scope: 1 },
    report: { ...run.report, threads: [run.report.threads[0], { ...run.report.threads[0], name: "inuse_space", unit: "bytes" }] },
  };
  vi.mocked(request).mockClear();
  vi.mocked(request).mockImplementation(async (_method, _path, body) => {
    const { action, profile } = body as { action: string; profile?: string };
    if (action === "inspect") return { profiles: {} } as never;
    if (action === "endpoint-providers") return { providers: [
      { language: "go", label: "Go pprof", profiles: [
        { id: "cpu", label: "CPU samples", timed: true },
        { id: "heap", label: "Heap snapshot", timed: false },
      ] },
    ] } as never;
    if (action === "list") return { runs: [current] } as never;
    if (action === "endpoint-start") current = { ...current, status: profile === "cpu" ? "running" : "completed" };
    if (action === "stop") {
      current = { ...current, status: "cancelled" };
      return { id: current.id, status: "stopping" } as never;
    }
    return current as never;
  });
  render(<PerformancePanel close={() => {}} />);
  fireEvent.click(screen.getByText("Running services"));
  const profile = await screen.findByLabelText("Go pprof profile");
  fireEvent.change(screen.getByLabelText("Local profiling address"), { target: { value: "http://127.0.0.1:6060" } });
  fireEvent.change(screen.getByLabelText("Sampling seconds"), { target: { value: "7" } });
  fireEvent.click(screen.getByRole("button", { name: "Capture service profile" }));
  await waitFor(() => expect(request).toHaveBeenCalledWith("POST", "/api/performance",
    expect.objectContaining({ action: "endpoint-start", language: "go", profile: "cpu", url: "http://127.0.0.1:6060", seconds: 7 })));
  const stop = await screen.findByRole("button", { name: "Stop service capture" }) as HTMLButtonElement;
  await waitFor(() => expect(stop.disabled).toBe(false));
  fireEvent.click(stop);
  await waitFor(() => expect(request).toHaveBeenCalledWith("POST", "/api/performance",
    expect.objectContaining({ action: "stop", id: run.id })));
  await waitFor(() => expect((profile as HTMLSelectElement).disabled).toBe(false));
  fireEvent.change(profile, { target: { value: "heap" } });
  expect(screen.queryByLabelText("Sampling seconds")).toBeNull();
  fireEvent.click(screen.getByRole("button", { name: "Capture service profile" }));
  await waitFor(() => expect(request).toHaveBeenCalledWith("POST", "/api/performance",
    expect.objectContaining({ action: "endpoint-start", profile: "heap", seconds: undefined })));
  await waitFor(() => expect((screen.getByLabelText("Measured thread / profile scope") as HTMLSelectElement).value).toBe("1"));
});
it.each([[".NET", "csharp", "cpu"], ["Java", "java", "allocation"]])(
  "attaches to the observed %s process identity and stops by run ID", async (runtime, language, profile) => {
  const running = { ...run, status: "running", mode: "process-profile" };
  let attached = false;
  let exporterMissing = profile === "allocation";
  vi.mocked(request).mockClear();
  vi.mocked(request).mockImplementation(async (_method, _path, body) => {
    const { action } = body as { action: string };
    if (action === "inspect") return { profiles: {} } as never;
    if (action === "attach-providers") return {
      providers: [
        { language: "csharp", label: ".NET", profiles: [{ id: "cpu", label: "CPU samples" }] },
        { language: "java", label: "Java", profiles: [
          { id: "cpu", label: "CPU samples" },
          { id: "allocation", label: "Allocation samples", missing_tools: exporterMissing ? ["jfr"] : [] },
        ] },
      ],
    } as never;
    if (action === "attach-targets") return {
      available: true, processes: [{ pid: 42, name: "dotnet", start_time: "recorded-start" }],
    } as never;
    if (action === "list") return { runs: attached ? [running] : [] } as never;
    if (action === "attach") attached = true;
    if (action === "stop") return { id: run.id, status: "stopping" } as never;
    return running as never;
  });
  render(<PerformancePanel close={() => {}} />);
  fireEvent.click(screen.getByText("Running processes"));
  const selector = screen.getByLabelText("Runtime");
  await screen.findByRole("option", { name: runtime });
  fireEvent.change(selector, { target: { value: language } });
  fireEvent.click(screen.getByRole("button", { name: `Find running ${runtime} processes` }));
  await waitFor(() => expect(request).toHaveBeenCalledWith("POST", "/api/performance",
    expect.objectContaining({ action: "attach-targets", language })));
  const process = await screen.findByLabelText(`Running ${runtime} process`);
  fireEvent.change(process, { target: { value: "42" } });
  const start = screen.getByRole("button", { name: "Start process recording" }) as HTMLButtonElement;
  if (profile === "allocation") {
    fireEvent.change(screen.getByLabelText("Sampling mode"), { target: { value: profile } });
    expect(screen.getByText("Add these profiling tools to the Hickory host PATH: jfr")).toBeTruthy();
    expect(start.disabled).toBe(true);
    fireEvent.click(start);
    expect(request).not.toHaveBeenCalledWith("POST", "/api/performance", expect.objectContaining({ action: "attach" }));
    exporterMissing = false;
    fireEvent.click(screen.getByRole("button", { name: "Check profiling tools again" }));
    await waitFor(() => expect(start.disabled).toBe(false));
    expect((process as HTMLSelectElement).value).toBe("42");
  }
  fireEvent.click(start);
  await waitFor(() => expect(request).toHaveBeenCalledWith("POST", "/api/performance",
    expect.objectContaining({ action: "attach", profile, process: { pid: 42, language, start_time: "recorded-start" } })));
  const stop = screen.getByRole("button", { name: "Stop process recording" }) as HTMLButtonElement;
  await waitFor(() => expect(stop.disabled).toBe(false));
  fireEvent.click(stop);
  await waitFor(() => expect(request).toHaveBeenCalledWith("POST", "/api/performance",
    expect.objectContaining({ action: "stop", id: run.id })));
});
it.each([false, true])("carries the captured author into hotspot navigation (changed=%s)", async changed => {
  const author = "# Workload\nbody\n";
  const frame = {...run.report.threads[0].rows[0].frame,file:"app.py",line:1};
  const captured = {...run, source_changed:changed, sources:{"Workload.md":author},
    identity:{...run.identity,source_hashes:{"Workload.md":"a".repeat(64)}},
    mappings:{"app.py":{1:{path:"Workload.md",line:2}}},
    report:{...run.report,threads:[{...run.report.threads[0],rows:[{...run.report.threads[0].rows[0],frame}]}]}};
  vi.mocked(openLocation).mockClear();
  vi.mocked(request).mockImplementation(async (_method, _path, body) => {
    const {action} = body as {action:string};
    return (action === "list" ? {runs:[captured]} : action === "inspect" ? {profiles:{}} : captured) as never;
  });
  render(<PerformancePanel close={() => {}} />);
  fireEvent.click(await screen.findByRole("button",{name:new RegExp(run.id)}));
  const target = await screen.findByRole("button",{name:/hot · app.py:1/}) as HTMLButtonElement;
  expect(target.disabled).toBe(changed);
  fireEvent.click(target);
  if (changed) expect(openLocation).not.toHaveBeenCalled();
  else expect(openLocation).toHaveBeenCalledWith("Workload.md",2,undefined,true,author);
});
it("starts real manual profiling through the shared endpoint", async () => {
  vi.mocked(request).mockReset(); vi.mocked(request).mockImplementation(async (_method, _path, body) => ((body as { action: string }).action === "list" ? { runs: [] } : (body as { action: string }).action === "inspect" ? { profiles: {} } : run) as never);
  render(<PerformancePanel close={() => {}} />);
  fireEvent.change(screen.getByLabelText("Page URL contains"), { target: { value: "localhost:3000" } });
  fireEvent.click(screen.getByRole("button", { name: "Start browser CPU profile" }));
  await waitFor(() => expect(request).toHaveBeenCalledWith("POST", "/api/performance", expect.objectContaining({ action: "browser-start", selector: "localhost:3000", url: "http://127.0.0.1:9222" })));
});
it("discovers a saved project profile and loads its finished report", async () => {
  const profile = ".NET sampling: App.csproj";
  const finished = { ...run, mode: "native-profile", identity: { ...run.identity, collector: "dotnet-trace" } };
  const running = { ...finished, status: "running", report: null };
  let current: typeof finished | typeof running = running;
  vi.mocked(request).mockImplementation(async (_method, _path, body) => {
    const { action, path } = body as { action: string; path?: string };
    switch (action) {
      case "inspect": return { profiles: path === "src/Program.cs" ? { [profile]: { accepts_arguments: true, configurations: ["Debug", "Release"] } } : {} } as never;
      case "list": return { runs: [current] } as never;
      default: return current as never;
    }
  });
  render(<PerformancePanel initialPath="src/Program.cs" close={() => {}} />);
  await waitFor(() => expect(document.querySelector("datalist option")?.getAttribute("value")).toBe(profile));
  fireEvent.change(screen.getByLabelText("Native collector profile"), { target: { value: profile } });
  fireEvent.change(screen.getByLabelText("Profiling build configuration"), { target: { value: "Release" } });
  fireEvent.change(screen.getByLabelText("Application arguments (one per line)"), { target: { value: "--scenario\nheavy {run}" } });
  fireEvent.click(screen.getByRole("button", { name: "Run profiler profile" }));
  expect(await screen.findByText("dotnet-trace · running · historical source")).toBeTruthy();
  expect(request).toHaveBeenCalledWith("POST", "/api/performance", expect.objectContaining({
    action: "run", path: "src/Program.cs", profile, configuration: "Release", arguments: ["--scenario", "heavy {run}"],
  }));

  fireEvent.click(screen.getByRole("button",{name:"Clear inline profiles"}));
  current = finished;
  expect(await screen.findByText("dotnet-trace · completed · historical source", {}, { timeout: 4000 })).toBeTruthy();
  expect(screen.getByRole("button", { name: /hot · native\/unresolved/ })).toBeTruthy();
  expect(selectedPerformance()).toBeNull();
  fireEvent.change(screen.getByLabelText("Project or saved file"), { target: { value: "other/Program.cs" } });
  expect(document.querySelector("datalist option")).toBeNull();
  expect((screen.getByRole("button", { name: "Run profiler profile" }) as HTMLButtonElement).disabled).toBe(true);
});
it("compares an explicitly selected second scope and keeps missing costs unavailable", async () => {
  const other = { ...run, id: "2".repeat(32), source_state: "current", report: {
    ...run.report,
    threads: [run.report.threads[0], { ...run.report.threads[0], name: "Thread (4321)" }],
  } };
  const row = run.report.threads[0].rows[0];
  vi.mocked(request).mockImplementation(async (_method, _path, body) => {
    switch ((body as { action: string }).action) {
      case "list": return { runs: [run, other] } as never;
      case "inspect": return { profiles: {} } as never;
      case "compare": return {
        left: run.id, right: other.id, left_scope: "main", right_scope: "Thread (4321)",
        left_source_state: "historical", right_source_state: "current", same_sources: false,
        unit: "seconds", scope: "Recorded workload", total: 1,
        rows: [{ frame: row.frame, left: row, right: null, self_delta: null }],
      } as never;
      default: return run as never;
    }
  });
  render(<PerformancePanel close={() => {}} />);
  fireEvent.click(await screen.findByRole("button", { name: /manual-browser · completed.*historical/ }));
  fireEvent.change(await screen.findByLabelText("Compare recorded workload"), { target: { value: other.id } });
  fireEvent.change(screen.getByLabelText("Scope in second run"), { target: { value: "1" } });
  fireEvent.click(screen.getByRole("button", { name: "Compare profile costs" }));
  expect(await screen.findByRole("table", { name: "Compared function costs" })).toBeTruthy();
  expect(screen.getAllByRole("cell", { name: "Unavailable" })).toHaveLength(2);
  expect(request).toHaveBeenCalledWith("POST", "/api/performance", expect.objectContaining({
    action: "compare", id: run.id, other: other.id, thread: 0, right_thread: 1,
  }));
});
it("opens a project file's performance panel without launching the profile", async () => {
  const path = "src/Example.csproj";
  const profile = ".NET sampling: src/Example.csproj";
  vi.mocked(request).mockClear();
  vi.mocked(request).mockImplementation(async (_method, _path, body) =>
    ((body as { action: string }).action === "inspect" ? { profiles: { [profile]: { accepts_arguments: true, configurations: ["Debug", "Release"] } } } : { runs: [] }) as never);
  render(<PerformanceTools contextual path={path} />);
  fireEvent.click(screen.getByRole("button", { name: `Profile ${path}` }));
  expect(await screen.findByRole("dialog", { name: "Performance profiles" })).toBeTruthy();
  await waitFor(() => expect((screen.getByLabelText("Native collector profile") as HTMLInputElement).value).toBe(profile));
  expect(request).toHaveBeenCalledWith("POST", "/api/performance", { action: "inspect", path });
  expect(request).not.toHaveBeenCalledWith("POST", "/api/performance", expect.objectContaining({ action: "run" }));
});
