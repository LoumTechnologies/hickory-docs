<book:doc xmlns:book="http://www.hickorydocs.com/1.0">
# docs/users/performance-profiling.md

For: maintainers changing this file and reviewers tracing the related behavioral requirements.

This is preserved output from the original capture. Current requirement dispositions are in the integrated guarantee pages.


Captured SHA-256: `64dd64cdcd6c0398a9466d656cfcac72589a9b5ed0e4c8b3d3dc76ff8f210c1b`.

<book:entry path="docs/users/performance-profiling.md">
# Inspect performance hotspots in literate source

For developers already using Hickory's code-coverage view who want to measure a
local app or test workload, including interactions performed by a human or AI.

Open **Workspace tools → Performance profiles**. Collect a workload, select its
recorded run and measured scope, then click a function to open its source. When
exact generated-file mappings exist, Hickory opens the literate document and
shows an expandable hotspot beside the function. Opening the hotspot selects
that evidence for agent context. Collapsing it removes that selection.

The hotspot shows self cost, inclusive cost, stack observations and available call
counts. These are function aggregates anchored at source locations. They are not
per-line timings. Inclusive costs overlap; sampling observations are not calls.

## Profile a running .NET or Java app

Connect to a Linux Hickory engine. In the browser, open **Running processes**
in the performance panel. On Apple platforms and Android, choose **Profile
running process** in profile history. Choose **.NET** or **Java**, find the
processes, then select the app and start recording. .NET uses `dotnet-trace` on PATH. Java uses the JDK's `java`, `jcmd`
and `jfr` tools on PATH, with a 60-second Flight Recorder session. Before
starting a Java recording, select **CPU samples** or **Allocation samples**.
Allocation hotspots are weighted in sampled bytes. If the picker lists missing
tools, make them available on the Hickory host's PATH and choose
**Check profiling tools again**.

Use **Stop process recording** after exercising the app. The app keeps running,
and other JVM recordings continue independently.

For .NET memory inspection, choose **Managed heap snapshot (full GC)** with
`dotnet-gcdump` on the engine host's PATH. This capture triggers a full
garbage collection in the target and finishes after collecting the snapshot.
Inspect estimated bytes and object counts by type, or open the original
statistics table. Source identity stays unknown for an external app.

In the browser, expand **Environment, source identity and original evidence**
on a new .NET heap or Java Flight Recorder capture and choose **Download original recording** to save the
`.gcdump` or `.jfr` file. The download is checked against the recorded
size and digest.

Use **Filter object types** to find a type regardless of letter case. In the
browser, choose **Object type** or the measurement column heading to sort the
table, and choose it again to reverse the order. On Apple and Android, use
**Sort object types** in the same report.

To inspect why an object type remains live, select **Paths to GC roots** beside
the type in a heap report that has its original `.gcdump`. On Apple and
Android, open **Inspect heap type** on the row to find this action. Hickory
searches the recorded object graph and shows up to eight distinct example
paths. This requires the .NET 10 SDK and a global or tool-path installation of
`dotnet-gcdump` on the engine host's PATH.

Choose **Retained size** beside a type to measure it as a group. Shallow bytes
are the recorded sizes of those instances. Retained bytes also include
objects that become unreachable in the recorded graph when all those instances
are removed. A shared child contributes once, and an object with another
path from a root stays reachable.

For a before-and-after heap comparison, take two snapshots of the same
running process. Select the first snapshot, choose **Compare snapshots** in
the browser or **Compare with another run** in the native panel, then select
the second snapshot and the same metric. The engine checks the observed
process instance and collector version. Types missing from either snapshot
have unavailable changes. Capture a new baseline if an earlier snapshot
lacks the process identity needed for comparison. In the browser, use
**Find compared types** to search both snapshots by type name, or choose
**Show more comparison rows** to continue through the results. On Apple and
Android, enter a name in the comparison's filter field before choosing
**Compare snapshots**, then use the existing page controls.

## Profile a running Go service

In the browser, open **Running services** in the performance panel. On Apple
platforms and Android, choose **Profile running service** in profile history.
Enter the origin of the service's existing loopback pprof listener on the
Hickory engine host, such as `http://127.0.0.1:6060`.
Choose a profile for the measurement you want.

- **CPU samples** measures CPU use over 1 to 30 seconds.
- **Heap snapshot** opens on retained bytes.
- **Allocation snapshot** opens on cumulative allocated bytes.
- **Goroutine blocking** shows waiting stacks over 1 to 30 seconds. The service
  must enable sampling with `runtime.SetBlockProfileRate`.
- **Mutex contention** shows lock-holder stacks over 1 to 30 seconds. The service
  must enable sampling with `runtime.SetMutexProfileFraction`.

Hickory stores the original report with the captured stacks. Source identity stays unknown
for a separately running service. Use **Stop service capture** during a timed
capture to close the request while the service stays running. History shows the
cancelled capture without a measurements report.

## Open an original recording

In the browser performance panel, open **Import original recording**.
Select **Managed .NET heap** for a `.gcdump` or choose **Java execution samples**
or **Java allocation samples** for a `.jfr`. Select the file and click
**Import recording**. The engine host uses `dotnet-gcdump` or the JDK's `jfr`
tool to read the measurements. The uploader accepts files up to 128 MiB.

The imported capture keeps the original binary available for download.
Its source and live process identity remain unknown.

## Profile a .NET test project

On Linux and macOS, select a VSTest project and choose **.NET test sampling**.
For a project with an explicit target framework list, choose the desired
framework in the profile name. Select **Debug** or **Release** under
**Profiling build configuration**. Hickory uses the .NET SDK and `dotnet-trace` on PATH
to collect sampled stacks from the process that executes the tests. Leave
**Application arguments** empty to profile the project, or enter one fully
qualified test name such as `Checkout.Tests.CartTests.AppliesDiscount`.
From a saved .NET test declaration, open **Source tests** using its gutter
control and choose **Profile test**. Pick the build profile and start the
run. Hickory checks the saved declaration again and asks VSTest to resolve
the specific case before sampling. For an authored test, materialize the
generated files from the saved Markdown before profiling.
Open **Call tree** to follow paths from the test into the code it exercised.

## Record a Go package's test heap

Enter a package folder or one of its saved files under **Project or saved file**.
Select **Go test heap** and run the profile. Hickory runs that package's tests
using the Go toolchain and keeps the heap profile and test binary in its run
cache. To select a test, put an argument such as `-test.run=^TestCheckout$` in
**Application arguments**. After the run, choose an allocation or in-use metric
to inspect its functions and caller paths. [Go test flags](https://pkg.go.dev/cmd/go/internal/test)

For synchronization problems, select **Go test blocking** to inspect callers
that waited on channels, locks, or other synchronization primitives. Select
**Go test mutex contention** to find the lock holders that made other
goroutines wait. Both profiles offer contention counts and a **delay** scope.
Recorded delay is cumulative across goroutines. [Go runtime profiles](https://pkg.go.dev/runtime/pprof#Profile)

## Inspect Go CPU or heap profiles

Collect a pprof profile using Go's [`runtime/pprof`](https://pkg.go.dev/runtime/pprof)
package or a test run.

```sh
go test -cpuprofile cpu.pprof -memprofile heap.pprof
```

Under **Import a profile**, choose **pprof** and select the original file.
Each recorded metric has its own scope. A Go CPU profile can expose observation
counts and CPU time. A Go heap profile can expose estimated allocation and
in-use object and byte counts. Select a scope for function weights and
**Call tree**. Hickory keeps the original recording, including any labels.

## Record a saved Java program

With `java` and `jfr` from the same JDK on your PATH, enter the saved Java
entry file under **Project or saved file** and select its **Java Flight Recorder**
profile. Enter any program arguments and start the run. Hickory launches the
file in Java source-file mode and exports execution samples when the JVM exits.
You can also enter the path of a runnable JAR produced by Maven or Gradle.
Hickory launches it with `java -jar` from the JAR's containing directory, using
the JAR's declared entry point. For workloads launched via a build-tool task
or a separate classpath command, capture and import the recording below.

Choose **Java allocation sampling** to find which functions allocate memory.
The report estimates bytes allocated from sampled stacks and shows each
thread separately. It measures allocation pressure. Use a heap analysis tool
for live objects and retention.

## Inspect a Java Flight Recorder recording

Export Java execution and allocation samples with the JDK's [`jfr print` command](https://docs.oracle.com/en/java/javase/21/docs/specs/man/jfr.html).

```sh
jfr print --json --events jdk.ExecutionSample,jdk.ObjectAllocationSample --stack-depth 128 recording.jfr > profile.json
```

Under **Import a profile**, choose **jfr-json** and select `profile.json`.
Choose a Java thread and metric to inspect function weights or open **Call tree**
to follow callers. Execution scopes count observations and allocation scopes
show estimated bytes. The export can omit deeper callers, so a displayed root
may be partway down a stack. Use method names to search
workspace declarations. The recording does not establish source file identity.

## Profile a browser interaction

1. Start Chrome with a separate profile and a loopback debugging port:
   `google-chrome --remote-debugging-port=9222 --user-data-dir=/tmp/hickory-profile-chrome`.
   Open your local app in that browser.
2. In **Performance profiles**, enter the project directory and any labels, such
   as `adversarial` or `manual`. Enter `http://127.0.0.1:9222` and enough of the
   page URL to identify exactly one tab.
3. Choose **Start browser CPU profile**. Exercise the app yourself, or have an
   AI automate that same tab. Choose **Stop and collect profile**.
4. Refresh and select the completed run. Inspect the function table, then click
   a source anchor to open its literate document. Expand a hotspot to inspect
   the exact scoped evidence or include it in agent context.

Browser profiling uses V8 sampling; it does not require Istanbul instrumentation.
Its scope is one page's V8 isolate. It does not measure backend processes, workers,
GPU work, all browser threads or end-to-end workflow latency. Idle and runtime
frames remain in the report. Sampling introduces noise and overhead.

JavaScript anchors require the executed script bytes to match the saved file.
TypeScript/transformed-source anchors require a source map with matching original
source contents. Inline base64 source maps and maps on the profiled loopback HTTP
origin are supported. Missing maps, native frames and unmatched sources stay
visible as unresolved; their costs are not assigned to guessed document lines.
A page reload invalidates the session; collect another segment after navigation.
Browser sessions are capped at 15 minutes.

The built-in and external agents use the same `performance_profile` tool:

> Start a browser profile for localhost:3000 through CDP at
> http://127.0.0.1:9222. Label it manual-search. Automate the search interaction in
> that tab, stop collection, inspect the hottest functions with the locations
> action, and open their mapped literate source. Report performance evidence
> separately from whether the interaction behaved correctly.

The agent needs its own browser-automation tool to interact with the application.
`performance_profile` collects and reads the profiler evidence.

## Profile saved Python

Enter a saved `.py` file or literate document. Under **Saved Python and native
apps or test workloads**, select **Profile saved Python confined**. For a
document with multiple generated programs, enter its generated Python entry.

This reuses Hickory's existing cProfile provider and cell sandbox, with a bounded
10-second capture in this UI. It retains total/primitive calls, self seconds,
cumulative seconds, environment and the original runtime-run identity. It does
not grant unrestricted execution to the Python agent. Native and unmapped
functions remain explicit. Function times include profiling overhead.

For Python apps requiring their own project environment, use an explicit native
collector profile and an exporter producing `cprofile-json` instead.

## Profile an app or automated test workload

Put `.hick-profile.json` in the selected project directory. It maps names to
collector profiles. For example, a Node workload can use its built-in CPU profiler:

```json
{
  "node-workload": {
    "argv": ["node", "--cpu-prof", "--cpu-prof-dir={root}/.hick-cache/profiles/{run}", "--cpu-prof-name=run.cpuprofile", "app.js"],
    "format": "chrome-cpu",
    "report": ".hick-cache/profiles/{run}/run.cpuprofile",
    "collector": "node-v8",
    "version_argv": ["node", "--version"]
  }
}
```

Choose **Read project profiles**, enter `node-workload`, and choose **Run profiler
profile**. Replace the application arguments with the test runner's entry point
to profile an automated workload. Long-running apps can be exercised manually and
stopped with **Stop and collect profile**. Their collector must support flushing
on interruption or through its configured `finish` command. An incomplete export
is unavailable or partial; it is not a successful empty profile.

Each argument is passed directly, without shell expansion. `{root}` names the
workspace, `{project}` the selected project, `{run}` the unique profile-run ID,
and `{report}` the absolute report destination. Keep runtime artifacts under
`.hick-cache` and include `{run}` to separate simultaneous runs. `finish` is an
optional argument array run after the collector exits. `version_argv` observes the
installed version; a literal `version` is a project declaration. Missing versions
remain unknown and prevent compatible-cost comparisons.

Native profiles run with your normal local permissions. They do not change the
existing confined Python provider's permissions.

## Follow sampled call paths

In a V8, Speedscope, or processed Firefox report, choose a measured scope and select **Show call
tree**. Open a function to inspect its children under that caller. Self cost
belongs to that path's leaf samples or intervals. Inclusive cost includes time
in its descendants. The same function can appear under multiple callers or
repeat within a recursive path. **Open source** appears beside a node when its
recorded frame has a verified source location. An edited draft keeps its caret
when the captured source differs. Function-only aggregates remain available in
the function table.

## C#, Rust and existing profiler reports

| Workload | Collector/report route | Source availability |
| --- | --- | --- |
| C# | `dotnet-trace collect --format Speedscope` through a native profile | Frames without file/line metadata remain unresolved |
| Rust | Symbolicated processed Firefox/samply export, or a Speedscope export with source locations | Debug symbols and supplied file/line metadata are required for inline anchors |
| Python | Confined cProfile or a project exporter producing `cprofile-json` | Exact saved source and collector locations |
| TypeScript/JavaScript | Browser V8 CPU profile or a discovered Node.js CPU sampling profile | Matching JavaScript or verified source maps |

For an existing Node package, open Performance profiles from its
`package.json` row and select **Node.js CPU sampling**. Hickory uses the saved
JavaScript file declared in `main` and passes application arguments one per
line. The entry must resolve inside the package. It can be an existing built
JavaScript output. Run any required build before starting the capture.
For a saved Node entry compiled from TypeScript, include original source contents
in the map. Hickory can read an embedded map or a captured local map. The saved
JavaScript, map, and original TypeScript must match their captured evidence.
A saved entry and its local package map are captured even under an ignored
build directory such as `dist`. Other build output stays outside that capture.
When the map cannot prove a TypeScript location, the report keeps the JavaScript
frame.

For a built .NET application, a collector profile can launch:

```json
{
  "dotnet-workload": {
    "argv": ["dotnet-trace", "collect", "--format", "Speedscope", "--output", "{root}/.hick-cache/profiles/{run}/trace.nettrace", "--", "dotnet", "bin/Release/net10.0/App.dll"],
    "format": "speedscope",
    "report": ".hick-cache/profiles/{run}/trace.speedscope.json",
    "collector": "dotnet-trace",
    "version_argv": ["dotnet-trace", "--version"]
  }
}
```

Use your application's actual framework/output path. Speedscope scopes stay
separate; Hickory does not add multiple threads' inclusive durations together.
For Rust, import a processed/symbolicated export: raw addresses or unconverted
Gecko tables cannot establish source locations. Native sampling permissions and
symbol availability belong to the installed collector. Hickory does not install
collectors or alter kernel settings.

**Import a profile** accepts `chrome-cpu`, `speedscope`, `firefox` (processed) and
`cprofile-json`. To attach imported evidence to source, supply its original
`collector`, `version`, `configuration`, `scope` and `source_hashes` identity JSON.
Without it, evidence remains unknown and does not decorate current source. Source
paths must resolve within the workspace.

The `cprofile-json` format contains `elapsed_seconds`, an optional `scope`, and
`functions` with `name`, `file`, one-based `line`, `total_calls`, `primitive_calls`,
`self_seconds` and `cumulative_seconds`. Preserve the actual measured elapsed
interval; do not substitute a sum of inclusive function times.

## Compare and retain evidence

Select two runs collected with compatible versions, configuration, scope and
metric semantics. **Compare profile costs** retains both source identities and
shows self-cost differences for corresponding functions. Source revisions may
differ for before/after optimization. A missing function stays unavailable rather
than becoming a zero-cost speedup. Inputs, environment, sampling noise and profiler
overhead can affect the result. Rerun correctness independently.

Editing source removes current inline annotations while preserving the old run.
Records, source snapshots, mappings and original artifacts are retained under
`.hick-cache/profiles`. Project-owned commands use the live working tree; changes
detected during collection are flagged. The UI distinguishes historical and
unknown evidence.

Agents should use `performance_profile` with `action: "locations"`, `id`,
`thread`, `offset` and `limit` for bounded reads. `get` retrieves the full artifact.
The UI and agent service share `POST /api/performance`; expanded inline evidence
also uses the existing shared source-anchored observation/context tools.
</book:entry>

</book:doc>
