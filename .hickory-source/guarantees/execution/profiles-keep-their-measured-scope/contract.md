<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Profiles keep their measured scope

For: Authors running documents on their own machine and reviewers assessing their side effects.

Given a captured or imported performance profile, function costs retain the
collector's units, measured interval, per-thread/profile scope and attribution.
Sampling observations are not calls. Inclusive costs overlap and are never summed
as independent costs. A frame's source line anchors a function; it is not a
measurement of that line's execution time. Missing samples do not prove zero cost.

The existing requirement is retained. Its original detail is below; implementation evidence has not been renewed merely by reorganizing it.

## Read the detailed requirements

- [Requirements 1](requirements/01.md)


Earlier wording and all later notes remain in [the preserved original](../../../support/files/docs/guarantees/execution/profiles-keep-their-measured-scope.md.md). The paragraph ledger records their exact ranges and dispositions.

Requirement decision: Retain the existing requirement without inferring new intent. Separate evidence history and retain follow-up paragraphs for review; no new implementation verification is claimed.

Implementation review: not verified. Executed checks and human judgment are recorded separately. Source and test changes stale earlier evidence.


## Read the retained requirement detail

- [Requirement detail](requirements/01.md)
<storycode:include file="requirements/01.md" />

## Implementation

<a id="output-9f4934c1bafd"></a>
## `apps/web/src/performance/PerformanceTools.test.tsx`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Profiles keep their measured scope](contract.md).

<a id="f-9f4934c1bafd-expression_statement"></a>
### `expression_statement`

<storycode:copy id="f-9f4934c1bafd-expression_statement">
import { afterEach, expect, it, vi } from "vitest";
import { act, cleanup, fireEvent, render, screen, waitFor, within } from "@testing-library/react";
import { PerformancePanel, PerformanceTools } from "./PerformanceTools";
import { selectedPerformance } from "./selection";
import { openLocation } from "../lib/revealLine";
import { request, uploadProfileRecording } from "../api/client";
vi.mock("../api/client", () => ({ request: vi.fn(), uploadProfileRecording: vi.fn() }));
</storycode:copy>
<a id="f-9f4934c1bafd-expression_statement-2"></a>
### `expression_statement`

<storycode:copy id="f-9f4934c1bafd-expression_statement-2">
vi.mock("../lib/revealLine", () => ({ openLocation: vi.fn() }));
</storycode:copy>
<a id="f-9f4934c1bafd-expression_statement-3"></a>
### `expression_statement`

<storycode:copy id="f-9f4934c1bafd-expression_statement-3">
afterEach(cleanup);
</storycode:copy>
<a id="f-9f4934c1bafd-run"></a>
### `run`

<storycode:copy id="f-9f4934c1bafd-run">
const run = { id: "1".repeat(32), mode: "manual-browser", status: "completed", source_state: "historical", source_changed: false, started_ms: 1, labels: [], sources: {}, mappings: {}, identity: { collector: "V8", version: "1", scope: ".", source_hashes: {} }, report: { limitations: ["sampling"], raw: "{}", format: "chrome-cpu", threads: [{ name: "main", unit: "seconds", measured_weight: 0.2, interval_start: 0, interval_end: 0.2, aggregation: "sampled", rows: [{ frame: { name: "hot", file: null, line: null }, self_weight: 0.1, inclusive_weight: 0.2, samples: 12, total_calls: null, primitive_calls: null }] }] }, output: "" };
</storycode:copy>
<a id="f-9f4934c1bafd-expression_statement-4"></a>
### `expression_statement`

Select two runs while the first evidence request is held. The ordinary details
load without raw bytes. Opening the disclosure requests only the selected run's
original evidence, and a late reply from the first run has no visible effect.

<storycode:copy id="f-9f4934c1bafd-expression_statement-4">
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
</storycode:copy>
<a id="f-9f4934c1bafd-expression_statement-5"></a>
### `expression_statement`

<storycode:copy id="f-9f4934c1bafd-expression_statement-5">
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
</storycode:copy>

<a id="project-sampling-completion"></a>
### View the result of the selected project run when it finishes

A run selected at launch should show its measured frames when the history poll
observes completion. The user can stay in the performance panel throughout.

<storycode:copy id="project-sampling-completion">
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
</storycode:copy>

<a id="explicit-profile-comparison"></a>
### Compare independently chosen scopes

The second run can have different thread names and ordering. Display missing
measurements as unavailable in the comparison table.

<storycode:copy id="explicit-profile-comparison">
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
</storycode:copy>

<a id="profile-manifest-trigger"></a>
### Open performance tools from a project file

The file action opens the panel at the chosen manifest and discovers targets
before the user explicitly starts a capture.

<storycode:copy id="profile-manifest-trigger">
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
</storycode:copy>

### Assemble `apps/web/src/performance/PerformanceTools.test.tsx`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/performance/PerformanceTools.test.tsx"><storycode:paste select="#f-9f4934c1bafd-expression_statement"/><storycode:paste select="#f-9f4934c1bafd-expression_statement-2"/><storycode:paste select="#f-9f4934c1bafd-expression_statement-3"/><storycode:paste select="#f-9f4934c1bafd-run"/><storycode:paste select="#f-9f4934c1bafd-expression_statement-4"/><storycode:paste select="#f-9f4934c1bafd-expression_statement-5"/><storycode:paste select="#project-sampling-completion"/><storycode:paste select="#explicit-profile-comparison"/><storycode:paste select="#profile-manifest-trigger"/></storycode:file>

<a id="output-da78f5045853"></a>
## `apps/web/src/performance/inline.test.ts`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Profiles keep their measured scope](contract.md).

<a id="f-da78f5045853-expression_statement"></a>
### `expression_statement`

<storycode:copy id="f-da78f5045853-expression_statement">
import { afterEach, expect, it, vi } from "vitest";
import { waitFor } from "@testing-library/react";
import { EditorState } from "@codemirror/state";
import { EditorView } from "@codemirror/view";
import { performanceInline } from "./inline";
import { selectPerformance } from "./selection";
import { selectedObservations } from "../debug/observations";
import type { PerformanceRun } from "./types";
vi.mock("../lib/reviews", () => ({ sha256: async (text: string) => text }));
</storycode:copy>
<a id="f-da78f5045853-view"></a>
### `view`

<storycode:copy id="f-da78f5045853-view">
let view: EditorView | undefined;
</storycode:copy>
<a id="f-da78f5045853-expression_statement-2"></a>
### `expression_statement`

<storycode:copy id="f-da78f5045853-expression_statement-2">
afterEach(() => { view?.destroy(); view = undefined; selectPerformance(null); document.body.replaceChildren(); });
</storycode:copy>
<a id="f-da78f5045853-expression_statement-3"></a>
### `expression_statement`

<storycode:copy id="f-da78f5045853-expression_statement-3">
// Guarantee: docs/guarantees/execution/profiles-keep-their-measured-scope.md
it("expands measured hotspots into shared agent context and clears them after edits", async () => {
  const source = "# App\nfunction hot() {}\n";
  const run = { id: "sampled-run", source_changed: false, source_state: "current", sources: { "app.md": source }, labels: ["manual"], identity: { collector: "V8", version: "1", source_hashes: { "app.md": source } }, mappings: {}, report: { limitations: ["sampling"], threads: [{ name: "main", unit: "seconds", measured_weight: 0.1, aggregation: "sampled", interval_start: 0, interval_end: 0.1, rows: [{ frame: { name: "hot", file: "app.md", line: 2 }, self_weight: 0.02, inclusive_weight: 0.1, samples: 20, total_calls: null, primitive_calls: null }] }] } } as unknown as PerformanceRun;
  const host = document.createElement("div"); document.body.append(host);
  view = new EditorView({ parent: host, state: EditorState.create({ doc: source, extensions: [performanceInline(() => "app.md")] }) }); selectPerformance(run);
  await waitFor(() => expect(host.querySelector(".performance-inline summary")?.textContent).toContain("hot"));
  expect(selectedObservations("app.md", source)).toHaveLength(0);
  const details = host.querySelector("details")!; details.open = true; details.dispatchEvent(new Event("toggle"));
  expect(selectedObservations("app.md", source)[0].reading.annotations[0].payload).toMatchObject({ row: { total_calls: null, samples: 20 }, unit: "seconds" });
  expect(host.querySelector("table")?.textContent).toContain("unavailable / unavailable");
  view.dispatch({ changes: { from: 0, to: 1, insert: "changed" } });
  await waitFor(() => expect(host.querySelector(".performance-inline")).toBeNull());
  expect(selectedObservations("app.md", source)).toHaveLength(0);
});
</storycode:copy>

### Assemble `apps/web/src/performance/inline.test.ts`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/performance/inline.test.ts"><storycode:paste select="#f-da78f5045853-expression_statement"/><storycode:paste select="#f-da78f5045853-view"/><storycode:paste select="#f-da78f5045853-expression_statement-2"/><storycode:paste select="#f-da78f5045853-expression_statement-3"/></storycode:file>

<a id="output-3ec4aa2fc9ed"></a>
## `apps/web/src/performance/inline.ts`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Profiles keep their measured scope](contract.md).

<a id="f-3ec4aa2fc9ed-setProfile"></a>
### `setProfile`

<storycode:copy id="f-3ec4aa2fc9ed-setProfile">
import { StateEffect, StateField, type Extension } from "@codemirror/state";
import { Decoration, EditorView, ViewPlugin, WidgetType, type DecorationSet, type ViewUpdate } from "@codemirror/view";
import { editorLanguageActions } from "../editor/languageActions";
import { selectObservations, type ObservationReading } from "../debug/observations";
import { sha256 } from "../lib/reviews";
import { onPerformanceSelection, selectedPerformance, profileReading } from "./selection";
import type { ProfileRow } from "./types";

const setProfile = StateEffect.define<ObservationReading | null>();
</storycode:copy>
<a id="f-3ec4aa2fc9ed-disclosure"></a>
### `disclosure`

<storycode:copy id="f-3ec4aa2fc9ed-disclosure">
const disclosure = StateEffect.define<null>();
</storycode:copy>
<a id="f-3ec4aa2fc9ed-format"></a>
### `format`

<storycode:copy id="f-3ec4aa2fc9ed-format">
const format = (n: number) => n.toLocaleString(undefined, { maximumSignificantDigits: 5 });
</storycode:copy>
<a id="f-3ec4aa2fc9ed-Hotspot"></a>
### `Hotspot`

<storycode:copy id="f-3ec4aa2fc9ed-Hotspot">
class Hotspot extends WidgetType {
  private owner = Symbol("profile-hotspot");
  private details: HTMLDetailsElement | null = null;
  constructor(readonly reading: ObservationReading) { super(); }
  open() { return this.details?.open ?? false; }
  disclose(open: boolean) { if (!this.details) return false; this.details.open = open; selectObservations(this.reading, open, this.reading.annotations.some(a => a.payload.source_state === "historical"), this.owner); return true; }
  toDOM(view: EditorView) {
    const details = document.createElement("details"); details.className = "runtime-inline performance-inline"; this.details = details;
    const summary = document.createElement("summary");
    const first = this.reading.annotations[0].payload, row = first.row as ProfileRow;
    summary.textContent = `◷ ${row.frame.name} · ${format(row.self_weight)} ${first.unit} self${this.reading.annotations.length > 1 ? ` · ${this.reading.annotations.length} functions` : ""}`;
    summary.title = "Function hotspot anchored here; this is not a measurement of this line";
    details.append(summary);
    const scope = document.createElement("p"); scope.textContent = `Run ${this.reading.scope.run} · ${first.source_state} · ${first.aggregation} · measured weight ${format(Number(first.measured_weight))} ${first.unit}. Inclusive costs overlap; samples are not calls.`; details.append(scope);
    const table = document.createElement("table"); table.setAttribute("aria-label", "Inline performance hotspots");
    const header = table.insertRow(); for (const title of ["Function", "Self", "Inclusive (overlap)", "Stack observations", "Total / primitive calls"]) { const th = document.createElement("th"); th.textContent = title; header.append(th); }
    for (const annotation of this.reading.annotations) { const payload = annotation.payload, row = payload.row as ProfileRow, tr = table.insertRow(); for (const value of [row.frame.name, `${format(row.self_weight)} ${payload.unit}`, `${format(row.inclusive_weight)} ${payload.unit}`, row.samples ?? "unavailable", `${row.total_calls ?? "unavailable"} / ${row.primitive_calls ?? "unavailable"}`]) tr.insertCell().textContent = String(value); }
    details.append(table);
    details.addEventListener("toggle", () => { if (this.details !== details || !view.dom.isConnected) return; this.disclose(details.open); view.dispatch({ effects: disclosure.of(null) }); });
    return details;
  }
  destroy() { selectObservations(this.reading, false, false, this.owner); this.details = null; }
  ignoreEvent() { return true; }
}
</storycode:copy>
<a id="f-3ec4aa2fc9ed-hotspots"></a>
### `hotspots`

<storycode:copy id="f-3ec4aa2fc9ed-hotspots">
const hotspots = StateField.define<DecorationSet>({
  create: () => Decoration.none,
  update(value, tr) {
    if (tr.docChanged) value = Decoration.none;
    for (const e of tr.effects) if (e.is(setProfile)) {
      const reading = e.value;
      value = reading ? Decoration.set(reading.locations.map(location => {
        const line = location.line + 1;
        if (line > tr.state.doc.lines) return null;
        const annotations = reading.annotations.filter(a => a.location === location.id);
        return Decoration.widget({ widget: new Hotspot({ ...reading, locations: [location], annotations }), block: true, side: 1 }).range(tr.state.doc.line(line).to);
      }).filter((range): range is NonNullable<typeof range> => range !== null), true) : Decoration.none;
    }
    return value;
  }, provide: field => EditorView.decorations.from(field),
});
</storycode:copy>
<a id="f-3ec4aa2fc9ed-widgets"></a>
### `widgets`

<storycode:copy id="f-3ec4aa2fc9ed-widgets">
function widgets(view: EditorView) { const list: Hotspot[] = []; view.state.field(hotspots).between(0, view.state.doc.length, (_a, _b, decoration) => { if (decoration.spec.widget instanceof Hotspot) list.push(decoration.spec.widget); }); return list; }
</storycode:copy>
<a id="f-3ec4aa2fc9ed-performanceInline"></a>
### `performanceInline`

<storycode:copy id="f-3ec4aa2fc9ed-performanceInline">
export function performanceInline(path: () => string | undefined, serializedSource?: () => string | undefined): Extension {
  const integer = { type: "number" as const, integer: true, minimum: 0, maximum: 100_000_000 };
  return [hotspots, ViewPlugin.fromClass(class {
    disposed = false; ticket = 0; off: () => void;
    constructor(readonly view: EditorView) { this.off = onPerformanceSelection(() => { void this.refresh(); }); queueMicrotask(() => { void this.refresh(); }); }
    update(update: ViewUpdate) { if (update.docChanged) void this.refresh(); }
    async refresh() {
      const ticket = ++this.ticket, source = this.view.state.doc, chosen = selectedPerformance(), file = path(); let reading: ObservationReading | null = null;
      await Promise.resolve();
      if (chosen && file && !chosen.run.source_changed) {
        const candidate = serializedSource?.(), serialized = candidate !== undefined && candidate.replace(/\r\n/g, "\n") === source.toString() ? candidate : source.toString();
        try { if (chosen.run.sources[file] === serialized && await sha256(serialized) === chosen.run.identity.source_hashes[file]) reading = profileReading(chosen.run, chosen.thread, file); } catch { /* No fingerprint means no current-source timing annotation. */ }
      }
      if (!this.disposed && ticket === this.ticket && this.view.state.doc === source) this.view.dispatch({ effects: setProfile.of(reading) });
    }
    destroy() { this.disposed = true; this.off(); }
  }), editorLanguageActions.of({ id: "performance-inline:read", label: "Read inline performance hotspot bytes", visible: view => widgets(view).some(w => w.open()), enabled: () => true, parameters: { index: integer, offset: integer, limit: { ...integer, minimum: 1, maximum: 8192 } }, execute: async (view, args) => {
    const widget = widgets(view)[Number(args.index)]; if (!widget?.open()) return { status: "unavailable", reason: "Expand an available performance hotspot first" };
    const bytes = new TextEncoder().encode(JSON.stringify(widget.reading)), offset = Number(args.offset), end = Math.min(bytes.length, offset + Number(args.limit));
    if (offset > bytes.length) return { status: "unavailable", reason: "Offset exceeds profile evidence" };
    return { status: "completed", value: { bytes: [...bytes.slice(offset, end)], encoding: "JSON UTF-8", total_bytes: bytes.length, next: end < bytes.length ? end : null } };
  } }), editorLanguageActions.of({ id: "performance-inline:disclose", label: "Expand or collapse inline performance hotspot", visible: view => widgets(view).length > 0, enabled: () => true, parameters: { index: integer, open: { type: "boolean" } }, execute: async (view, args) => {
    const widget = widgets(view)[Number(args.index)]; if (!widget?.disclose(Boolean(args.open))) return { status: "unavailable", reason: "Performance hotspot is unavailable" }; view.dispatch({ effects: disclosure.of(null) }); return { status: "completed", value: { open: widget.open(), context_selection_requested: true } };
  } })];
}
</storycode:copy>

### Assemble `apps/web/src/performance/inline.ts`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/performance/inline.ts"><storycode:paste select="#f-3ec4aa2fc9ed-setProfile"/><storycode:paste select="#f-3ec4aa2fc9ed-disclosure"/><storycode:paste select="#f-3ec4aa2fc9ed-format"/><storycode:paste select="#f-3ec4aa2fc9ed-Hotspot"/><storycode:paste select="#f-3ec4aa2fc9ed-hotspots"/><storycode:paste select="#f-3ec4aa2fc9ed-widgets"/><storycode:paste select="#f-3ec4aa2fc9ed-performanceInline"/></storycode:file>

<a id="output-22cf5dd7fa52"></a>
## `apps/web/src/performance/selection.test.ts`

Present and edit the shared engine state. Browser-side revisions, pending requests and local drafts affect which source and UI actions are still valid.

Related contracts: [Profiles keep their measured scope](contract.md).

<a id="f-22cf5dd7fa52-expression_statement"></a>
### `expression_statement`

<storycode:copy id="f-22cf5dd7fa52-expression_statement">
import { expect, it } from "vitest";
import { profileReading } from "./selection";
import type { PerformanceRun } from "./types";
// Guarantee: docs/guarantees/execution/profiles-keep-their-measured-scope.md
it("anchors function aggregates in literate source and retains scope, units and unknown calls", () => {
  const source = "# App\nfunction hot() {}\n";
  const run = { id: "profile", source_state: "current", sources: { "app.md": source }, identity: { collector: "V8", version: "1", source_hashes: { "app.md": "hash" } }, labels: ["manual"], mappings: { "app.ts": { 1: { path: "app.md", line: 2 } } }, report: { limitations: ["sampling"], threads: [{ name: "main", unit: "seconds", aggregation: "sampled", measured_weight: 0.1, interval_start: 0, interval_end: 0.1, rows: [{ frame: { name: "hot", file: "app.ts", line: 1 }, self_weight: 0.02, inclusive_weight: 0.1, samples: 20, total_calls: null, primitive_calls: null }] }] } } as unknown as PerformanceRun;
  const reading = profileReading(run, 0, "app.md")!;
  expect(reading.locations[0].line).toBe(1);
  expect(reading.annotations[0].payload).toMatchObject({ kind: "profile", unit: "seconds", row: { samples: 20, total_calls: null }, labels: ["manual"] });
  expect(new TextDecoder().decode(new Uint8Array(reading.source.bytes))).toBe(source);
  expect(profileReading(run, 0, "other.md")).toBeNull();
});
</storycode:copy>

### Assemble `apps/web/src/performance/selection.test.ts`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="apps/web/src/performance/selection.test.ts"><storycode:paste select="#f-22cf5dd7fa52-expression_statement"/></storycode:file>

<a id="output-0c82852f57d0"></a>
## `crates/hick-profile/tests/metrics.rs`

Related contracts: [Profiles keep their measured scope](contract.md).

<a id="f-0c82852f57d0-sampled_weights_preserve_threads_and_do_not_invent_calls"></a>
### `sampled_weights_preserve_threads_and_do_not_invent_calls`

<storycode:copy id="f-0c82852f57d0-sampled_weights_preserve_threads_and_do_not_invent_calls">
// Guarantee: docs/guarantees/execution/profiles-keep-their-measured-scope.md
use hick_profile::parse;
use serde_json::json;
#[test]
fn sampled_weights_preserve_threads_and_do_not_invent_calls() {
    let raw=json!({"shared":{"frames":[{"name":"outer","file":"app.rs","line":1},{"name":"inner","file":"app.rs","line":2}]},"profiles":[{"type":"sampled","name":"main","unit":"milliseconds","startValue":0,"endValue":5,"samples":[[0,1],[0]],"weights":[3,2]},{"type":"sampled","name":"worker","unit":"milliseconds","startValue":0,"endValue":2,"samples":[[1]],"weights":[2]}]}).to_string();
    let r = parse("speedscope", &raw).unwrap();
    assert_eq!(r.threads.len(), 2);
    let main = &r.threads[0];
    assert_eq!(main.unit, "seconds");
    assert_eq!(main.measured_weight, 0.005);
    let outer = main.rows.iter().find(|r| r.frame.name == "outer").unwrap();
    assert_eq!(outer.self_weight, 0.002);
    assert_eq!(outer.inclusive_weight, 0.005);
    assert_eq!(outer.total_calls, None);
    assert_eq!(outer.samples, Some(2));
    assert_eq!(r.raw, raw);
}
</storycode:copy>
<a id="f-0c82852f57d0-recursion_does_not_multiply_inclusive_stack_weight"></a>
### `recursion_does_not_multiply_inclusive_stack_weight`

<storycode:copy id="f-0c82852f57d0-recursion_does_not_multiply_inclusive_stack_weight">
#[test]
fn recursion_does_not_multiply_inclusive_stack_weight() {
    let raw=json!({"shared":{"frames":[{"name":"recursive"}]},"profiles":[{"type":"sampled","unit":"seconds","startValue":0,"endValue":1,"samples":[[0,0,0]],"weights":[1]}]}).to_string();
    let r = parse("speedscope", &raw).unwrap();
    let row = &r.threads[0].rows[0];
    assert_eq!(row.self_weight, 1.);
    assert_eq!(row.inclusive_weight, 1.);
    assert_eq!(row.samples, Some(1));
}
</storycode:copy>
<a id="f-0c82852f57d0-evented_profiles_keep_self_and_overlapping_inclusive_costs_separate"></a>
### `evented_profiles_keep_self_and_overlapping_inclusive_costs_separate`

<storycode:copy id="f-0c82852f57d0-evented_profiles_keep_self_and_overlapping_inclusive_costs_separate">
#[test]
fn evented_profiles_keep_self_and_overlapping_inclusive_costs_separate() {
    let raw=json!({"shared":{"frames":[{"name":"outer"},{"name":"inner"}]},"profiles":[{"type":"evented","unit":"seconds","startValue":0,"endValue":5,"events":[{"type":"O","at":0,"frame":0},{"type":"O","at":1,"frame":1},{"type":"C","at":4,"frame":1},{"type":"C","at":5,"frame":0}]}]}).to_string();
    let r = parse("speedscope", &raw).unwrap();
    let t = &r.threads[0];
    assert_eq!(t.measured_weight, 5.);
    let outer = t.rows.iter().find(|r| r.frame.name == "outer").unwrap();
    assert_eq!(outer.self_weight, 2.);
    assert_eq!(outer.inclusive_weight, 5.);
    assert_eq!(outer.samples, None);
}
</storycode:copy>
<a id="f-0c82852f57d0-v8_uses_microsecond_deltas_and_zero_based_locations"></a>
### `v8_uses_microsecond_deltas_and_zero_based_locations`

<storycode:copy id="f-0c82852f57d0-v8_uses_microsecond_deltas_and_zero_based_locations">
#[test]
fn v8_uses_microsecond_deltas_and_zero_based_locations() {
    let raw=json!({"nodes":[{"id":1,"callFrame":{"functionName":"(root)","url":"","lineNumber":-1},"children":[2]},{"id":2,"callFrame":{"functionName":"hot","url":"file:///app.ts","lineNumber":4,"columnNumber":2,"scriptId":"1"}}],"startTime":100,"endTime":3100,"samples":[2,2],"timeDeltas":[1000,2000]}).to_string();
    let r = parse("chrome-cpu", &raw).unwrap();
    let hot = r.threads[0]
        .rows
        .iter()
        .find(|r| r.frame.name == "hot")
        .unwrap();
    assert_eq!(hot.frame.line, Some(5));
    assert_eq!(hot.frame.column, Some(3));
    assert_eq!(hot.self_weight, 0.003);
    assert_eq!(hot.total_calls, None);
}
</storycode:copy>
<a id="f-0c82852f57d0-missing_v8_deltas_remain_samples_not_estimated_time"></a>
### `missing_v8_deltas_remain_samples_not_estimated_time`

<storycode:copy id="f-0c82852f57d0-missing_v8_deltas_remain_samples_not_estimated_time">
#[test]
fn missing_v8_deltas_remain_samples_not_estimated_time() {
    let r=parse("chrome-cpu",r#"{"nodes":[{"id":1,"callFrame":{"functionName":"hot"}}],"startTime":0,"endTime":100,"samples":[1]}"#).unwrap();
    assert_eq!(r.threads[0].unit, "samples");
    assert_eq!(r.threads[0].rows[0].self_weight, 1.);
}
</storycode:copy>
<a id="f-0c82852f57d0-cprofile_retains_recursion_counts_and_inclusive_times"></a>
### `cprofile_retains_recursion_counts_and_inclusive_times`

<storycode:copy id="f-0c82852f57d0-cprofile_retains_recursion_counts_and_inclusive_times">
#[test]
fn cprofile_retains_recursion_counts_and_inclusive_times() {
    let raw=json!({"elapsed_seconds":2,"functions":[{"name":"recursive","file":"app.py","line":3,"total_calls":9,"primitive_calls":1,"self_seconds":0.2,"cumulative_seconds":1.8}]}).to_string();
    let r = parse("cprofile-json", &raw).unwrap();
    let row = &r.threads[0].rows[0];
    assert_eq!(row.total_calls, Some(9));
    assert_eq!(row.primitive_calls, Some(1));
    assert_eq!(row.samples, None);
    assert_eq!(row.inclusive_weight, 1.8);
}
</storycode:copy>
<a id="f-0c82852f57d0-malformed_or_unknown_profiles_never_become_zero_cost"></a>
### `malformed_or_unknown_profiles_never_become_zero_cost`

<storycode:copy id="f-0c82852f57d0-malformed_or_unknown_profiles_never_become_zero_cost">
#[test]
fn malformed_or_unknown_profiles_never_become_zero_cost() {
    for (format, raw) in [
        ("other", "{}"),
        (
            "chrome-cpu",
            r#"{"nodes":[],"startTime":0,"endTime":1,"samples":[2],"timeDeltas":[1]}"#,
        ),
        (
            "speedscope",
            r#"{"shared":{"frames":[]},"profiles":[{"type":"sampled","unit":"seconds","startValue":0,"endValue":1,"samples":[[]]}]}"#,
        ),
        (
            "speedscope",
            r#"{"shared":{"frames":[{"name":"a"}]},"profiles":[{"type":"evented","unit":"seconds","startValue":0,"endValue":1,"events":[{"type":"C","frame":0,"at":0}]}]}"#,
        ),
    ] {
        assert!(parse(format, raw).is_err());
    }
}
</storycode:copy>
<a id="f-0c82852f57d0-processed_firefox_preserves_symbolicated_rust_locations_and_sample_units"></a>
### `processed_firefox_preserves_symbolicated_rust_locations_and_sample_units`

<storycode:copy id="f-0c82852f57d0-processed_firefox_preserves_symbolicated_rust_locations_and_sample_units">
#[test]
fn processed_firefox_preserves_symbolicated_rust_locations_and_sample_units() {
    let raw=json!({"threads":[{"name":"main","tid":7,"stringArray":["crate::hot","src/main.rs"],"funcTable":{"name":[0],"fileName":[1],"lineNumber":[12],"columnNumber":[1]},"frameTable":{"func":[0]},"stackTable":{"frame":[0],"prefix":[null]},"samples":{"stack":[0,0],"time":[1,3],"weightType":"samples","weight":[1,2]}}]}).to_string();
    let r = parse("firefox", &raw).unwrap();
    let t = &r.threads[0];
    assert_eq!(t.unit, "samples");
    assert_eq!(t.measured_weight, 3.);
    assert_eq!(t.rows[0].frame.file.as_deref(), Some("src/main.rs"));
    assert_eq!(t.rows[0].frame.line, Some(12));
    assert_eq!(t.rows[0].total_calls, None);
    let tree = hick_profile::call_tree("firefox", &raw, 0).unwrap();
    let evidence = serde_json::to_value(tree).unwrap();
    assert_eq!(evidence["nodes"][0]["self_weight"], 3.);
    assert_eq!(evidence["nodes"][0]["inclusive_weight"], 3.);
    assert!(hick_profile::call_tree("firefox", &raw, 1).is_err());
}
</storycode:copy>
<a id="f-0c82852f57d0-unconverted_firefox_profiles_are_unavailable_instead_of_zero"></a>
### `unconverted_firefox_profiles_are_unavailable_instead_of_zero`

<storycode:copy id="f-0c82852f57d0-unconverted_firefox_profiles_are_unavailable_instead_of_zero">
#[test]
fn unconverted_firefox_profiles_are_unavailable_instead_of_zero() {
    let raw = r#"{"threads":[{"samples":{}}]}"#;
    assert!(parse("firefox", raw).is_err());
    assert!(hick_profile::call_tree("firefox", raw, 0).is_err());
}
</storycode:copy>

### Assemble `crates/hick-profile/tests/metrics.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-profile/tests/metrics.rs"><storycode:paste select="#f-0c82852f57d0-sampled_weights_preserve_threads_and_do_not_invent_calls"/><storycode:paste select="#f-0c82852f57d0-recursion_does_not_multiply_inclusive_stack_weight"/><storycode:paste select="#f-0c82852f57d0-evented_profiles_keep_self_and_overlapping_inclusive_costs_separate"/><storycode:paste select="#f-0c82852f57d0-v8_uses_microsecond_deltas_and_zero_based_locations"/><storycode:paste select="#f-0c82852f57d0-missing_v8_deltas_remain_samples_not_estimated_time"/><storycode:paste select="#f-0c82852f57d0-cprofile_retains_recursion_counts_and_inclusive_times"/><storycode:paste select="#f-0c82852f57d0-malformed_or_unknown_profiles_never_become_zero_cost"/><storycode:paste select="#f-0c82852f57d0-processed_firefox_preserves_symbolicated_rust_locations_and_sample_units"/><storycode:paste select="#f-0c82852f57d0-unconverted_firefox_profiles_are_unavailable_instead_of_zero"/></storycode:file>

<a id="output-0ac04607554d"></a>
## `crates/hickory-cli/src/performance/tests.rs`

Related contracts: [Profiles keep their measured scope](contract.md).

<a id="f-0ac04607554d-req"></a>
### `req`

<storycode:copy id="f-0ac04607554d-req">
// Guarantee: docs/guarantees/execution/profiles-keep-their-measured-scope.md
use super::*;
fn req(v: Value) -> Request {
    serde_json::from_value(v).unwrap()
}
</storycode:copy>
<a id="f-0ac04607554d-project"></a>
### `project`

<storycode:copy id="f-0ac04607554d-project">
fn project() -> (tempfile::TempDir, PathBuf) {
    let t = tempfile::tempdir().unwrap();
    let root = t.path().canonicalize().unwrap();
    std::fs::write(root.join("app.py"), "def hot():\n    return 1\nhot()\n").unwrap();
    (t, root)
}
</storycode:copy>
<a id="f-0ac04607554d-report"></a>
### `report`

<storycode:copy id="f-0ac04607554d-report">
fn report(file: &str) -> String {
    json!({"elapsed_seconds":1,"functions":[{"name":"hot","file":file,"line":1,"total_calls":3,"primitive_calls":3,"self_seconds":0.1,"cumulative_seconds":0.2}]}).to_string()
}
</storycode:copy>
<a id="f-0ac04607554d-imports_keep_unknown_identity_and_original_evidence"></a>
### `imports_keep_unknown_identity_and_original_evidence`

A history summary omits original evidence. Even when an old run falls outside
the visible window, selecting its ID can still read the retained recording.

<storycode:copy id="f-0ac04607554d-imports_keep_unknown_identity_and_original_evidence">
#[tokio::test]
async fn imports_keep_unknown_identity_and_original_evidence() {
    let (_t, root) = project();
    let run = dispatch(
        &root,
        req(json!({"action":"import","path":".","format":"cprofile-json","raw":report("app.py")})),
    )
    .await
    .unwrap();
    assert_eq!(run["source_state"], "unknown");
    assert!(run["sources"].as_object().unwrap().is_empty());
    assert!(!run["report"]["raw"].as_str().unwrap().is_empty());
    assert!(
        dispatch(
            &root,
            req(json!({"action":"compare","id":run["id"],"other":run["id"]}))
        )
        .await
        .is_err()
    );
}

#[tokio::test]
async fn profile_history_limits_summaries_and_keeps_original_evidence() {
    let (_temp, root) = project();
    let mut run = fresh(&root, &root, &Request::default(), "import").unwrap();
    let raw = report("app.py");
    run.report = Some(hick_profile::parse("cprofile-json", &raw).unwrap());
    run.status = "completed".into();
    run.output = "Original collector log".into();
    for index in (0..=101).rev() {
        run.id = format!("{index:032x}");
        run.started_ms = index;
        store::save(&root, &run).unwrap();
    }
    let history = dispatch(&root, req(json!({"action":"list"}))).await.unwrap();
    let runs = history["runs"].as_array().unwrap();
    assert_eq!(history["total"], 102);
    assert_eq!(runs.len(), 100);
    for (summary, index) in runs.iter().zip((2..=101).rev()) {
        assert_eq!(summary["started_ms"], index);
        assert_eq!(summary["report"]["raw"], "");
        assert_eq!(summary["report"]["threads"][0]["rows"], json!([]));
    }
    let old = dispatch(&root, req(json!({"action":"get","id":run.id}))).await.unwrap();
    assert_eq!(old["report"]["raw"], raw);
    let details = dispatch(&root, req(json!({
        "action":"get", "id":run.id, "include_raw":false
    }))).await.unwrap();
    assert_eq!(details["report"]["raw"], "");
    assert_eq!(details["output"], "");
    assert_eq!(details["report"]["threads"], old["report"]["threads"]);
    let evidence = dispatch(&root, req(json!({"action":"evidence","id":run.id}))).await.unwrap();
    assert_eq!(evidence["raw"], raw);
    assert_eq!(evidence["output"], run.output);
}
</storycode:copy>
<a id="f-0ac04607554d-captured_hashes_bind_to_literate_source_and_stale_edits_remain_historical"></a>
### `captured_hashes_bind_to_literate_source_and_stale_edits_remain_historical`

<storycode:copy id="f-0ac04607554d-captured_hashes_bind_to_literate_source_and_stale_edits_remain_historical">
#[tokio::test]
async fn captured_hashes_bind_to_literate_source_and_stale_edits_remain_historical() {
    let (_t, root) = project();
    std::fs::write(
        root.join("app.md"),
        "# App\n<hick:file path=\"app.py\">\ndef hot():\n    return 1\nhot()\n</hick:file>\n",
    )
    .unwrap();
    let identity = Identity {
        collector: "test".into(),
        version: "1".into(),
        configuration: "function-profile".into(),
        scope: "".into(),
        source_hashes: snapshot(&root).unwrap(),
    };
    let run=dispatch(&root,req(json!({"action":"import","path":".","format":"cprofile-json","raw":report("app.py"),"identity":identity,"labels":["manual"]}))).await.unwrap();
    assert_eq!(run["mappings"]["app.py"]["1"]["path"], "app.md");
    assert_eq!(run["mappings"]["app.py"]["1"]["line"], 3);
    assert!(
        run["sources"]["app.md"]
            .as_str()
            .unwrap()
            .contains("def hot")
    );
    let page = dispatch(
        &root,
        req(json!({"action":"locations","id":run["id"],"limit":1})),
    )
    .await
    .unwrap();
    assert_eq!(page["rows"][0]["total_calls"], 3);
    assert!(page["rows"][0]["samples"].is_null());
    std::fs::write(root.join("app.py"), "edited\n").unwrap();
    assert_eq!(
        store::view(&root, run["id"].as_str().unwrap(), true).unwrap()["source_state"],
        "historical"
    );
}
</storycode:copy>
<a id="f-0ac04607554d-browser_generated_code_requires_exact_bytes_or_verified_source_map"></a>
### `browser_generated_code_requires_exact_bytes_or_verified_source_map`

<storycode:copy id="f-0ac04607554d-browser_generated_code_requires_exact_bytes_or_verified_source_map">
#[test]
fn browser_generated_code_requires_exact_bytes_or_verified_source_map() {
    let (_t, root) = project();
    let request = req(json!({"action":"browser-start"}));
    let mut record = fresh(&root, &root, &request, "manual-browser").unwrap();
    let raw=json!({"nodes":[{"id":1,"callFrame":{"functionName":"hot","url":format!("file://{}",root.join("app.py").display()),"lineNumber":0,"columnNumber":0,"scriptId":"1"}}],"startTime":0,"endTime":1000,"samples":[1],"timeDeltas":[1000]}).to_string();
    record.report = Some(hick_profile::parse("chrome-cpu", &raw).unwrap());
    let bad = BTreeMap::from([(
        "1".into(),
        browser::Script {
            url: format!("file://{}", root.join("app.py").display()),
            source: Some("transformed bytes".into()),
            ..Default::default()
        },
    )]);
    resolve::bind(&root, &mut record, Some(&bad)).unwrap();
    assert!(record.sources.is_empty());
    let good = BTreeMap::from([(
        "1".into(),
        browser::Script {
            url: format!("file://{}", root.join("app.py").display()),
            source: Some(std::fs::read_to_string(root.join("app.py")).unwrap()),
            ..Default::default()
        },
    )]);
    resolve::bind(&root, &mut record, Some(&good)).unwrap();
    assert!(record.sources.contains_key("app.py"));
}
</storycode:copy>
<a id="f-0ac04607554d-before_after_comparisons_preserve_revision_changes_and_missing_rows"></a>
### `before_after_comparisons_preserve_revision_changes_and_missing_rows`

<storycode:copy id="f-0ac04607554d-before_after_comparisons_preserve_revision_changes_and_missing_rows">
#[tokio::test]
async fn before_after_comparisons_preserve_revision_changes_and_missing_rows() {
    let (_t, root) = project();
    let mut a = fresh(&root, &root, &req(json!({"action":"run"})), "native").unwrap();
    a.identity.collector = "test".into();
    a.identity.version = "1".into();
    a.identity.configuration = "same workload".into();
    a.report = Some(hick_profile::parse("cprofile-json", &report("app.py")).unwrap());
    a.status = "completed".into();
    store::save(&root, &a).unwrap();
    let mut b = a.clone();
    b.id = "a".repeat(32);
    b.identity
        .source_hashes
        .insert("app.py".into(), "different revision".into());
    b.report.as_mut().unwrap().threads[0].rows.clear();
    store::save(&root, &b).unwrap();
    let comparison = dispatch(
        &root,
        req(json!({"action":"compare","id":a.id,"other":b.id})),
    )
    .await
    .unwrap();
    assert_eq!(comparison["same_sources"], false);
    assert!(comparison["rows"][0]["right"].is_null());
    assert!(comparison["rows"][0]["self_delta"].is_null());
    b.identity.configuration = "different sampling".into();
    store::save(&root, &b).unwrap();
    assert!(
        dispatch(
            &root,
            req(json!({"action":"compare","id":a.id,"other":b.id}))
        )
        .await
        .is_err()
    );
}
</storycode:copy>
<a id="f-0ac04607554d-unsafe_paths_and_remote_debugger_endpoints_are_refused"></a>
### `unsafe_paths_and_remote_debugger_endpoints_are_refused`

<storycode:copy id="f-0ac04607554d-unsafe_paths_and_remote_debugger_endpoints_are_refused">
#[test]
fn original_recording_rejects_replaced_paths_and_preserves_verified_bytes() {
    use std::io::Read;
    let (_temp, root) = project();
    let mut run = fresh(&root, &root, &req(json!({"action":"attach"})), "process-profile").unwrap();
    run.report = Some(hick_profile::parse("dotnet-heapstat", "Object Bytes Count Type\n4  2  Example").unwrap());
    run.status = "completed".into();
    let directory = store::dir(&root).unwrap().join(&run.id);
    std::fs::create_dir(&directory).unwrap();
    let path = directory.join("heap.gcdump");
    std::fs::write(&path, b"original recording").unwrap();
    store::save(&root, &run).unwrap();
    assert!(original_recording(&root, &run.id).is_err(), "Older records have no verified receipt");

    let receipt = store::record_artifact(&root, &run.id, "heap.gcdump").unwrap();
    run.recording = Some(receipt.clone());
    store::save(&root, &run).unwrap();
    let (metadata, mut download) = original_recording(&root, &run.id).unwrap();
    assert_eq!(metadata, receipt);
    std::fs::write(&path, b"replaced recording").unwrap();
    let mut received = Vec::new();
    download.read_to_end(&mut received).unwrap();
    assert_eq!(received, b"original recording");
    assert!(original_recording(&root, &run.id).is_err());

    #[cfg(unix)]
    {
        let alternative = root.join("matching.gcdump");
        std::fs::write(&alternative, b"original recording").unwrap();
        std::fs::remove_file(&path).unwrap();
        std::os::unix::fs::symlink(&alternative, &path).unwrap();
        assert!(original_recording(&root, &run.id).is_err());
        std::fs::remove_file(&path).unwrap();
        std::fs::remove_dir(&directory).unwrap();
        let replacement = root.join("alias");
        std::fs::create_dir(&replacement).unwrap();
        std::fs::write(replacement.join("heap.gcdump"), b"original recording").unwrap();
        std::os::unix::fs::symlink(&replacement, &directory).unwrap();
        assert!(original_recording(&root, &run.id).is_err());
    }
    run.recording.as_mut().unwrap().name = "../matching.gcdump".into();
    store::save(&root, &run).unwrap();
    assert!(original_recording(&root, &run.id).is_err());
}

#[tokio::test]
async fn heap_comparison_requires_matching_capture_identity_and_metrics() {
    let (_temp, root) = project();
    let mut a = fresh(&root, &root, &req(json!({"action":"attach"})), "process-profile").unwrap();
    a.identity.collector = "dotnet-gcdump".into();
    a.identity.version = "test".into();
    a.identity.configuration = "external process sampling (gc-heap)".into();
    a.identity.scope = "process:csharp:42:start".into();
    a.environment["process_instance"] = json!("fixture-process");
    a.report = Some(hick_profile::parse("dotnet-heapstat", "Object Bytes Count Type\n4  2  Common\n3  1  Before").unwrap());
    a.status = "completed".into();
    store::save(&root, &a).unwrap();
    let mut after = a.clone();
    after.id = "a".repeat(32);
    after.report = Some(hick_profile::parse("dotnet-heapstat", "Object Bytes Count Type\n4  7  Common\n2  1  After").unwrap());
    store::save(&root, &after).unwrap();
    let request = |action, left, right| req(json!({
        "action":action, "id":a.id, "other":"a".repeat(32), "thread":left, "right_thread":right
    }));
    let heap = dispatch(&root, request("compare-heap", 0, 0)).await.unwrap();
    assert_eq!(heap["rows"][0]["frame"]["name"], "Common");
    assert_eq!(heap["rows"][0]["self_delta"], 20.);
    assert!(heap["rows"].as_array().unwrap()[1..].iter().all(|row| row["self_delta"].is_null()));
    let mut search = request("compare-heap", 0, 0);
    search.comparison_filter = Some(" e ".into());
    search.limit = Some(1);
    let first = dispatch(&root, search).await.unwrap();
    assert_eq!(first["total"], 2);
    assert_eq!(first["next"], 1);
    assert_eq!(first["rows"][0]["frame"]["name"], "After");
    let mut search = request("compare-heap", 0, 0);
    search.comparison_filter = Some(" E ".into());
    search.offset = Some(1);
    search.limit = Some(1);
    let last = dispatch(&root, search).await.unwrap();
    assert_eq!(last["rows"][0]["frame"]["name"], "Before");
    assert!(last["next"].is_null());
    assert!(dispatch(&root, request("compare", 0, 0)).await.is_err());
    assert!(dispatch(&root, request("compare-heap", 0, 1)).await.is_err());
    for (mode, status, instance) in [
        ("process-profile", "completed", json!("another-process")),
        ("process-profile", "completed", Value::Null),
        ("import", "completed", json!("fixture-process")),
        ("process-profile", "partial", json!("fixture-process")),
    ] {
        after.mode = mode.into();
        after.status = status.into();
        after.environment["process_instance"] = instance;
        store::save(&root, &after).unwrap();
        assert!(dispatch(&root, request("compare-heap", 0, 0)).await.is_err());
    }
}

#[tokio::test]
async fn unsafe_paths_and_remote_debugger_endpoints_are_refused() {
    let (_t, root) = project();
    assert!(
        dispatch(&root, req(json!({"action":"get","id":"../outside"})))
            .await
            .is_err()
    );
    assert!(
        dispatch(&root, req(json!({"action":"inspect","path":"../"})))
            .await
            .is_err()
    );
    assert!(
        browser::connect("http://example.com:9222", None)
            .await
            .is_err()
    );
    #[cfg(unix)]
    {
        let out = tempfile::tempdir().unwrap();
        std::os::unix::fs::symlink(out.path(), root.join(".hick-cache")).unwrap();
        assert!(store::dir(&root).is_err());
    }
}
</storycode:copy>
<a id="f-0ac04607554d-native_profile_report_traversal_and_symlink_escape_are_refused_before_writes"></a>
### `native_profile_report_traversal_and_symlink_escape_are_refused_before_writes`

<storycode:copy id="f-0ac04607554d-native_profile_report_traversal_and_symlink_escape_are_refused_before_writes">
#[test]
fn native_profile_report_traversal_and_symlink_escape_are_refused_before_writes() {
    let (_t, root) = project();
    #[cfg(unix)]
    {
        let outside = tempfile::tempdir().unwrap();
        std::os::unix::fs::symlink(outside.path(), root.join("outside")).unwrap();
        let config = json!({"bad":{"argv":["not-run"],"format":"speedscope","report":"outside/new/report.json","collector":"test","version":"1"}});
        std::fs::write(root.join(".hick-profile.json"), config.to_string()).unwrap();
        let request = req(json!({"action":"run","path":".","profile":"bad"}));
        let mut run = fresh(&root, &root, &request, "native").unwrap();
        assert!(native::plan(&root, &root, &request, &mut run).is_err());
        assert!(!outside.path().join("new").exists());
    }
    std::fs::write(root.join(".hick-profile.json"),json!({"bad":{"argv":["not-run"],"format":"speedscope","report":"../outside/report.json","collector":"test","version":"1"}}).to_string()).unwrap();
    let request = req(json!({"action":"run","path":".","profile":"bad"}));
    let mut run = fresh(&root, &root, &request, "native").unwrap();
    assert!(native::plan(&root, &root, &request, &mut run).is_err());
}
</storycode:copy>

<a id="profile-selected-manifest"></a>
### Limit a manifest request to its own discovered targets

A folder may contain distinct projects with their own target frameworks.
Opening one project's profiler should not select a neighboring project.

<storycode:copy id="profile-selected-manifest">
#[tokio::test]
async fn profile_manifest_selects_its_own_targets() {
    let (_temp, root) = project();
    std::fs::write(root.join("First.csproj"), "<Project/>").unwrap();
    std::fs::write(root.join("Second.fsproj"), "<Project/>").unwrap();
    let folder = dispatch(&root, req(json!({"action":"inspect","path":"."}))).await.unwrap();
    assert_eq!(folder["profiles"].as_object().unwrap().len(), 2);
    let selected = dispatch(&root, req(json!({"action":"inspect","path":"Second.fsproj"}))).await.unwrap();
    let profiles = selected["profiles"].as_object().unwrap();
    assert_eq!(profiles.len(), 1);
    assert!(profiles.contains_key(".NET sampling: Second.fsproj"));
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/performance/tests.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/performance/tests.rs"><storycode:paste select="#f-0ac04607554d-req"/><storycode:paste select="#f-0ac04607554d-project"/><storycode:paste select="#f-0ac04607554d-report"/><storycode:paste select="#f-0ac04607554d-imports_keep_unknown_identity_and_original_evidence"/><storycode:paste select="#f-0ac04607554d-captured_hashes_bind_to_literate_source_and_stale_edits_remain_historical"/><storycode:paste select="#f-0ac04607554d-browser_generated_code_requires_exact_bytes_or_verified_source_map"/><storycode:paste select="#f-0ac04607554d-before_after_comparisons_preserve_revision_changes_and_missing_rows"/><storycode:paste select="#f-0ac04607554d-unsafe_paths_and_remote_debugger_endpoints_are_refused"/><storycode:paste select="#f-0ac04607554d-native_profile_report_traversal_and_symlink_escape_are_refused_before_writes"/><storycode:paste select="#profile-selected-manifest"/></storycode:file>

## Implementation review

### Implementation

- [apps/web/src/performance/inline.ts](contract.md#output-3ec4aa2fc9ed)
- [crates/hickory-cli/src/performance/browser.rs](../../../mechanisms/crates/hickory-cli/src/performance/browser.rs.md#output-6728a647dd45)
- [crates/hickory-cli/src/performance/native.rs](../../../mechanisms/crates/hickory-cli/src/performance/native.rs.md#output-7c2a7d2033c5)
- [crates/hickory-cli/src/performance/resolve.rs](../../../mechanisms/crates/hickory-cli/src/performance/resolve.rs.md#output-78c84925a5fb)
- [crates/hickory-cli/src/performance/tests.rs](contract.md#output-0ac04607554d)
- [crates/hickory-cli/src/source_mapping.rs](../../../mechanisms/crates/hickory-cli/src/source_mapping.rs.md#output-bb86e57f10bc)

### Tests and fixtures

- [apps/web/src/performance/PerformanceTools.test.tsx](contract.md#output-9f4934c1bafd)
- [apps/web/src/performance/inline.test.ts](contract.md#output-da78f5045853)
- [apps/web/src/performance/selection.test.ts](contract.md#output-22cf5dd7fa52)
- [crates/hick-profile/tests/metrics.rs](contract.md#output-0c82852f57d0)

### Evidence status

- Implementation review: not verified. Retention does not renew an implementation review.
- Executed checks: [the run record](../../../evidence/focused-checks.md) lists actual executions.
- Human judgment: stakeholder priorities confirmed; individual requirement acceptance remains unrecorded.
- Dependencies: exact cited-file hashes are in the capture and source entries. Transitive source and environment changes can also stale evidence.

</storycode:doc>
