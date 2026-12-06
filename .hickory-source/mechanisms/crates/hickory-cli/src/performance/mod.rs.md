<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/performance/mod.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-c3240f2cd787"></a>
## `crates/hickory-cli/src/performance/mod.rs`

<a id="f-c3240f2cd787-browser"></a>
### `browser`

Project profiling shared by UI and agents; existing confined Python capture stays intact.

<storycode:copy id="f-c3240f2cd787-browser">
//! Project profiling shared by UI and agents; existing confined Python capture stays intact.
mod browser;
</storycode:copy>
<a id="f-c3240f2cd787-native"></a>
### `native`

<storycode:copy id="f-c3240f2cd787-native">
mod native;
</storycode:copy>
<a id="f-c3240f2cd787-real_tests"></a>
### `real_tests`

<storycode:copy id="f-c3240f2cd787-real_tests">
#[cfg(test)]
mod real_tests;
</storycode:copy>
<a id="f-c3240f2cd787-resolve"></a>
### `resolve`

<storycode:copy id="f-c3240f2cd787-resolve">
mod resolve;
</storycode:copy>
<a id="f-c3240f2cd787-store"></a>
### `store`

<storycode:copy id="f-c3240f2cd787-store">
mod store;
</storycode:copy>
<a id="f-c3240f2cd787-tests"></a>
### `tests`

<storycode:copy id="f-c3240f2cd787-tests">
#[cfg(test)]
mod tests;
</storycode:copy>
<a id="f-c3240f2cd787-use_declaration"></a>
### `use_declaration`

<storycode:copy id="f-c3240f2cd787-use_declaration">
use crate::coverage::{safe_path, snapshot};
</storycode:copy>
<a id="f-c3240f2cd787-use_declaration-2"></a>
### `use_declaration`

<storycode:copy id="f-c3240f2cd787-use_declaration-2">
use anyhow::{Context, Result, bail, ensure};
</storycode:copy>
<a id="f-c3240f2cd787-use_declaration-3"></a>
### `use_declaration`

<storycode:copy id="f-c3240f2cd787-use_declaration-3">
use hick_profile::{Frame, Report};
</storycode:copy>
<a id="f-c3240f2cd787-use_declaration-4"></a>
### `use_declaration`

<storycode:copy id="f-c3240f2cd787-use_declaration-4">
use serde::{Deserialize, Serialize};
</storycode:copy>
<a id="f-c3240f2cd787-use_declaration-5"></a>
### `use_declaration`

<storycode:copy id="f-c3240f2cd787-use_declaration-5">
use serde_json::{Value, json};
</storycode:copy>
<a id="f-c3240f2cd787-use_declaration-6"></a>
### `use_declaration`

<storycode:copy id="f-c3240f2cd787-use_declaration-6">
use std::{
    collections::BTreeMap,
    path::{Path, PathBuf},
};

</storycode:copy>
<a id="f-c3240f2cd787-Identity"></a>
### `Identity`

<storycode:copy id="f-c3240f2cd787-Identity">
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Identity {
    pub collector: String,
    pub version: String,
    pub configuration: String,
    pub scope: String,
    pub source_hashes: BTreeMap<String, String>,
}
</storycode:copy>
<a id="f-c3240f2cd787-Record"></a>
### `Record`

<storycode:copy id="f-c3240f2cd787-Record">
#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
pub(crate) struct RecordingArtifact {
    pub(crate) name: String,
    pub(crate) bytes: u64,
    pub(crate) sha256: String,
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Record {
    pub id: String,
    pub status: String,
    pub mode: String,
    pub started_ms: u128,
    pub identity: Identity,
    pub labels: Vec<String>,
    pub report: Option<Report>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub(crate) recording: Option<RecordingArtifact>,
    pub mappings: BTreeMap<String, BTreeMap<u32, Value>>,
    pub sources: BTreeMap<String, String>,
    pub output: String,
    pub error: Option<String>,
    pub source_changed: bool,
    #[serde(default, skip_serializing_if = "Vec::is_empty")]
    pub additional_source_paths: Vec<String>,
    #[serde(default, skip_serializing_if = "BTreeMap::is_empty")]
    frame_sources: BTreeMap<String, hick_profile::CallSource>,
    pub environment: Value,
}
</storycode:copy>
<a id="f-c3240f2cd787-Request"></a>
### `Request`

<storycode:copy id="f-c3240f2cd787-Request">
#[derive(Clone, Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct ProcessTarget {
    pub language: String,
    pub pid: std::num::NonZeroU32,
    pub start_time: String,
}

#[derive(Default, Deserialize)]
pub struct Request {
    pub action: String,
    #[serde(default)]
    pub path: String,
    pub id: Option<String>,
    pub other: Option<String>,
    pub profile: Option<String>,
    #[serde(default)]
    pub arguments: Vec<String>,
    pub configuration: Option<String>,
    pub format: Option<String>,
    pub raw: Option<String>,
    pub include_raw: Option<bool>,
    pub source_test: Option<crate::serve::source_tests::RunRequest>,
    pub identity: Option<Identity>,
    #[serde(default)]
    pub labels: Vec<String>,
    pub url: Option<String>,
    pub selector: Option<String>,
    pub object_type: Option<String>,
    pub comparison_filter: Option<String>,
    pub seconds: Option<u64>,
    pub offset: Option<usize>,
    pub limit: Option<usize>,
    pub thread: Option<usize>,
    pub right_thread: Option<usize>,
    pub program: Option<String>,
    pub language: Option<String>,
    pub(super) process: Option<ProcessTarget>,
}
</storycode:copy>
<a id="f-c3240f2cd787-id"></a>
### `id`

<storycode:copy id="f-c3240f2cd787-id">
fn id(request: &Request) -> Result<&str> {
    request.id.as_deref().context("Profile run id required")
}
</storycode:copy>
<a id="f-c3240f2cd787-relative"></a>
### `relative`

<storycode:copy id="f-c3240f2cd787-relative">
fn relative(root: &Path, path: &Path) -> String {
    path.strip_prefix(root)
        .unwrap_or(path)
        .to_string_lossy()
        .replace('\\', "/")
}
</storycode:copy>
<a id="f-c3240f2cd787-project"></a>
### `project`

<storycode:copy id="f-c3240f2cd787-project">
fn project(root: &Path, request: &Request) -> Result<PathBuf> {
    let p = safe_path(
        root,
        if request.path.is_empty() {
            "."
        } else {
            &request.path
        },
    )?;
    Ok(if p.is_dir() {
        p
    } else {
        p.parent()
            .context("Project directory required")?
            .to_path_buf()
    })
}
</storycode:copy>
<a id="f-c3240f2cd787-fresh"></a>
### `fresh`

<storycode:copy id="f-c3240f2cd787-fresh">
fn fresh(root: &Path, project: &Path, request: &Request, mode: &str) -> Result<Record> {
    let mut random = [0u8; 16];
    getrandom::fill(&mut random)?;
    Ok(Record {
        id: hex::encode(random),
        status: "running".into(),
        mode: mode.into(),
        started_ms: std::time::SystemTime::now()
            .duration_since(std::time::UNIX_EPOCH)?
            .as_millis(),
        identity: Identity {
            collector: "pending".into(),
            version: "unknown".into(),
            configuration: String::new(),
            scope: relative(root, project),
            source_hashes: if matches!(mode, "process-profile" | "endpoint-profile" | "import") { BTreeMap::new() } else { snapshot(root)? },
        },
        labels: request
            .labels
            .iter()
            .cloned()
            .collect::<std::collections::BTreeSet<_>>()
            .into_iter()
            .collect(),
        report: None,
        recording: None,
        mappings: BTreeMap::new(),
        sources: BTreeMap::new(),
        output: String::new(),
        error: None,
        source_changed: false,
        additional_source_paths: Vec::new(),
        frame_sources: BTreeMap::new(),
        environment: json!({"os":std::env::consts::OS,"arch":std::env::consts::ARCH}),
    })
}
</storycode:copy>
<a id="f-c3240f2cd787-dispatch"></a>
### `dispatch`

Reading retained evidence can deserialize a recording, reconstruct its caller
paths and hash saved files. Keep those operations and imports on the blocking
pool, leaving the engine free to answer editor requests and collector stops.
Native launch preparation uses the pool too, since recording the exact
binary entry's identity may read a large archive.
The request still completes only after its result is ready or its error is known.

<storycode:copy id="f-c3240f2cd787-dispatch">
pub async fn dispatch(root: &Path, request: Request) -> Result<Value> {
    let root = root.canonicalize()?;
    match request.action.as_str() {
        "heap-paths" | "heap-retained-size" => {
            let analysis = if request.action == "heap-paths" {
                native::HeapAnalysis::Paths
            } else {
                native::HeapAnalysis::RetainedSize
            };
            native::heap_analysis(&root, id(&request)?,
                request.object_type.as_deref().context("Object type required")?, analysis).await
        }
        "capture-python" => {
            let path = safe_path(&root, &request.path)?;
            let mut record = fresh(&root, path.parent().unwrap(), &request, "confined-python")?;
            store::save(&root, &record)?;
            let result = async {
                let run = crate::observation::capture_mode(
                    &path,
                    request.program.as_deref(),
                    request.seconds.unwrap_or(10),
                    true,
                )
                .await?;
                hick_observe::LocalStore::open(path.parent().unwrap())?.save(&run)?;
                resolve::python(&root, &path, &mut record, &run)
            }
            .await;
            store::finish(&root, &mut record, result);
            store::view(&root, &record.id, request.include_raw.unwrap_or(true))
        }
        "browser-start" => {
            let project = project(&root, &request)?;
            let mut record = fresh(&root, &project, &request, "manual-browser")?;
            let connection = browser::connect(
                request.url.as_deref().context("CDP URL required")?,
                request.selector.as_deref(),
            )
            .await?;
            record.identity.collector = "V8 CPU profiler/CDP".into();
            record.identity.version = connection.version.clone();
            record.identity.configuration =
                "1000 microsecond sampling interval; one page V8 isolate; function anchors".into();
            store::save(&root, &record)?;
            browser::start(root.clone(), record.clone(), connection)?;
            store::view(&root, &record.id, request.include_raw.unwrap_or(true))
        }
        "endpoint-capture" | "endpoint-start" => {
            let project = project(&root, &request)?;
            let mut record = fresh(&root, &project, &request, "endpoint-profile")?;
            let plan = native::plan_endpoint(&request, &mut record)?;
            let background = if request.action == "endpoint-start" {
                Some(plan)
            } else {
                native::capture_endpoint(plan, &mut record).await?;
                None
            };
            tokio::task::spawn_blocking(move || {
                store::save(&root, &record)?;
                let id = record.id.clone();
                if let Some(plan) = background {
                    native::start_endpoint(root.clone(), record, plan);
                }
                store::view(&root, &id, request.include_raw.unwrap_or(true))
            }).await?
        }
        "attach" => tokio::task::spawn_blocking(move || {
            let project = project(&root, &request)?;
            let mut record = fresh(&root, &project, &request, "process-profile")?;
            let plan = native::plan_attach(&root, &request, &mut record)?;
            store::save(&root, &record)?;
            native::start(root.clone(), project, record.clone(), plan)?;
            store::view(&root, &record.id, request.include_raw.unwrap_or(true))
        }).await?,
        "run" => tokio::task::spawn_blocking(move || {
            let project = project(&root, &request)?;
            let mut record = fresh(&root, &project, &request, "native-profile")?;
            let plan = native::plan(&root, &project, &request, &mut record)?;
            store::save(&root, &record)?;
            native::start(root.clone(), project, record.clone(), plan)?;
            store::view(&root, &record.id, request.include_raw.unwrap_or(true))
        }).await?,
        "stop" => {
            let run = id(&request)?;
            ensure!(
                browser::stop(&root, run) || native::stop(&root, run),
                "Session is not active in this process"
            );
            Ok(json!({"id":run,"status":"stopping"}))
        }
        _ => tokio::task::spawn_blocking(move || dispatch_saved(&root, request)).await?,
    }
}

fn dispatch_saved(root: &Path, request: Request) -> Result<Value> {
    match request.action.as_str() {
        "attach-providers" => Ok(native::process_providers()),
        "endpoint-providers" => Ok(native::endpoint_providers()),
        "recording-import-providers" => Ok(native::recording_import_providers()),
        "attach-targets" => native::process_targets(request.language.as_deref().unwrap_or("csharp")),
        "list" => store::list(root),
        "get" => store::view(root, id(&request)?, request.include_raw.unwrap_or(true)),
        "evidence" => {
            let run = store::load(root, id(&request)?)?;
            Ok(json!({"raw": run.report.map(|report| report.raw), "output": run.output}))
        }
        "locations" => locations(root, &request),
        "call-tree" => {
            let id = id(&request)?;
            let thread = request.thread.unwrap_or(0);
            let run = store::load(root, id)?;
            let report = run.report.as_ref().context("Profile unavailable; no call paths recorded")?;
            let scope = report.threads.get(thread).context("Profile scope index unavailable")?;
            let mut tree = hick_profile::call_tree(&report.format, &report.raw, thread)?;
            resolve::bind_tree_sources(&run, scope, &mut tree);
            Ok(json!({"run": run.id, "thread": thread, "unit": scope.unit, "tree": tree}))
        }
        "inspect" => {
            let project = project(root, &request)?;
            Ok(
                json!({"profiles":native::config(root, &project, &request.path)?,"formats":["chrome-cpu","speedscope","cprofile-json","firefox","jfr-json","pprof"],"browser":"V8 CPU sampling via loopback CDP; source maps or byte-identical JavaScript required for inline anchors","python":"Existing explicit confined saved-Python provider via capture-python","native":"Project-owned argv profiles; process runs with local permissions"}),
            )
        }
        "import" => {
            let project = project(root, &request)?;
            let mut record = fresh(root, &project, &request, "import")?;
            record.identity = request.identity.unwrap_or(Identity {
                collector: "import".into(),
                version: "unknown".into(),
                configuration: "unknown".into(),
                scope: relative(root, &project),
                source_hashes: BTreeMap::new(),
            });
            let format = request.format.as_deref().context("Format required")?;
            let raw = request.raw.as_deref().context("Report required")?;
            record.report = Some(hick_profile::parse(format, raw)?);
            record.status = "completed".into();
            resolve::bind(root, &mut record, None)?;
            store::save(root, &record)?;
            store::view(root, &record.id, request.include_raw.unwrap_or(true))
        }
        "compare" | "compare-heap" => compare(root, &request),
        _ => bail!("Unknown profiling action"),
    }
}
</storycode:copy>
<a id="f-c3240f2cd787-locations"></a>
### `locations`

<storycode:copy id="f-c3240f2cd787-locations">
fn locations(root: &Path, request: &Request) -> Result<Value> {
    let record = store::load(root, id(request)?)?;
    let report = record
        .report
        .as_ref()
        .context("Profile unavailable; no costs can be inferred")?;
    let scope = request.thread.unwrap_or(0);
    let thread = report
        .threads
        .get(scope)
        .context("Profile scope index unavailable")?;
    let rows: Vec<_> = thread
        .rows
        .iter()
        .filter(|r| request.path.is_empty() || r.frame.file.as_deref() == Some(&request.path))
        .collect();
    let offset = request.offset.unwrap_or(0);
    let limit = request.limit.unwrap_or(100).clamp(1, 500);
    ensure!(offset <= rows.len(), "Offset exceeds profile rows");
    Ok(
        json!({"run":record.id,"source_state":store::source_state(root,&record),"collector":record.identity.collector,"version":record.identity.version,"scope":thread.name,"unit":thread.unit,"aggregation":thread.aggregation,"measured_weight":thread.measured_weight,"interval":[thread.interval_start,thread.interval_end],"interval_unit":thread.interval_unit,"clock":thread.clock,"labels":record.labels,"rows":rows.iter().skip(offset).take(limit).map(|r|{let mut row=json!(r);row["document"]=r.frame.file.as_ref().zip(r.frame.line).and_then(|(file,line)|record.mappings.get(file).and_then(|m|m.get(&line))).cloned().unwrap_or(Value::Null);row}).collect::<Vec<_>>(),"total":rows.len(),"next":(offset+limit<rows.len()).then_some(offset+limit),"limitations":report.limitations}),
    )
}
</storycode:copy>
<a id="f-c3240f2cd787-compare"></a>
### `compare`

Heap comparison uses two completed snapshots from the same observed process.
Its fingerprint includes the boot, PID namespace, PID and start time. The
existing workload comparison keeps requiring original source identity. Both
paths match collector, configuration and scope before calculating row changes.

An explicit right scope lets the caller compare threads whose collector labels
contain process-local IDs. Check collector configuration and metric semantics
even when the caller deliberately chooses different labels. Search by name
before ranking and paging so a matching type can be found even if it would
fall outside the first unfiltered page.

<storycode:copy id="f-c3240f2cd787-compare">
fn compare(root: &Path, request: &Request) -> Result<Value> {
    let a = store::load(root, id(request)?)?;
    let b = store::load(
        root,
        request.other.as_deref().context("Other run required")?,
    )?;
    ensure!(
        !a.source_changed && !b.source_changed,
        "Sources changed during collection"
    );
    let heap = request.action == "compare-heap";
    if heap {
        let captured_heap = |run: &Record| {
            run.mode == "process-profile" && run.status == "completed"
                && run.report.as_ref().is_some_and(|report| report.format == "dotnet-heapstat")
        };
        ensure!(captured_heap(&a) && captured_heap(&b), "Choose two completed managed heap captures");
        let instance = a.environment["process_instance"].as_str().filter(|identity| !identity.is_empty());
        ensure!(
            instance.is_some() && instance == b.environment["process_instance"].as_str(),
            "Heap comparison requires two captures of the same process instance"
        );
    } else {
        ensure!(
            !a.identity.source_hashes.is_empty() && !b.identity.source_hashes.is_empty(),
            "Original source identity required"
        );
    }
    ensure!(
        a.identity.collector == b.identity.collector
            && a.identity.version == b.identity.version
            && a.identity.configuration == b.identity.configuration
            && a.identity.scope == b.identity.scope,
        "Collector/version, configuration or measured scope differ"
    );
    ensure!(
        !["unknown", ""].contains(&a.identity.version.as_str())
            && a.identity.configuration != "unknown",
        "Collector version and instrumentation configuration must be known for comparison"
    );
    let index = request.thread.unwrap_or(0);
    let left = a
        .report
        .as_ref()
        .context("Left profile missing")?
        .threads
        .get(index)
        .context("Left scope missing")?;
    let right = b
        .report
        .as_ref()
        .context("Right profile missing")?
        .threads
        .get(request.right_thread.unwrap_or(index))
        .context("Right scope missing")?;
    ensure!(
        left.unit == right.unit
            && left.interval_unit == right.interval_unit
            && left.clock == right.clock
            && left.aggregation == right.aggregation
            && (request.right_thread.is_some() || left.name == right.name),
        "Metric or thread semantics differ"
    );
    let left_rows: BTreeMap<_, _> = left
        .rows
        .iter()
        .map(|r| {
            let mut frame = r.frame.clone();
            frame.script_id = None;
            (frame, r)
        })
        .collect();
    let right_rows: BTreeMap<_, _> = right
        .rows
        .iter()
        .map(|r| {
            let mut frame = r.frame.clone();
            frame.script_id = None;
            (frame, r)
        })
        .collect();
    let filter = request.comparison_filter.as_deref().unwrap_or("").trim();
    ensure!(filter.len() <= 4096, "Comparison search is too long");
    let filter = filter.to_lowercase();
    let keys: std::collections::BTreeSet<_> = left_rows
        .keys()
        .chain(right_rows.keys())
        .filter(|frame| filter.is_empty() || frame.name.to_lowercase().contains(&filter))
        .cloned()
        .collect();
    let mut rows:Vec<_>=keys.into_iter().map(|frame|json!({"frame":frame,"left":left_rows.get(&frame),"right":right_rows.get(&frame),"self_delta":left_rows.get(&frame).zip(right_rows.get(&frame)).map(|(l,r)|r.self_weight-l.self_weight)})).collect();
    rows.sort_by(|a, b| {
        b["self_delta"]
            .as_f64()
            .unwrap_or(0.)
            .abs()
            .total_cmp(&a["self_delta"].as_f64().unwrap_or(0.).abs())
    });
    let total = rows.len();
    let offset = request.offset.unwrap_or(0);
    let limit = request.limit.unwrap_or(100).clamp(1, 500);
    ensure!(offset <= total, "Comparison offset exceeds rows");
    let rows: Vec<_> = rows.into_iter().skip(offset).take(limit).collect();
    let (measurement, scope) = if heap {
        ("heap-snapshot", "Managed heap snapshots from the same process instance. Byte changes use the collector's estimated sizes. Types absent from either report have unavailable changes.")
    } else {
        ("workload", "Recorded workload comparison; changes in input/environment, profiler overhead and sampling noise can affect cost. A missing function is unavailable, not zero.")
    };
    Ok(json!({
        "left":a.id,"right":b.id,"left_source_state":store::source_state(root,&a),"right_source_state":store::source_state(root,&b),
        "same_sources":(!heap).then(|| a.identity.source_hashes==b.identity.source_hashes),
        "left_scope":left.name,"right_scope":right.name,"unit":left.unit,"rows":rows,"total":total,
        "next":(offset+limit<total).then_some(offset+limit),"measurement":measurement,"scope":scope
    }))
}
</storycode:copy>
<a id="f-c3240f2cd787-catalogue"></a>
### `catalogue`

<storycode:copy id="f-c3240f2cd787-catalogue">
pub(crate) use native::begin_recording_import;

pub(crate) fn original_recording(root: &Path, id: &str) -> Result<(RecordingArtifact, std::fs::File)> {
    let run = store::load(root, id)?;
    ensure!(matches!(run.status.as_str(), "completed" | "partial") && run.report.is_some(),
        "This capture has no finished recording");
    let artifact = run.recording.context("No original recording was retained for this profile")?;
    let file = store::verified_recording(root, id, &artifact)?;
    Ok((artifact, file))
}

pub fn catalogue() -> Value {
    json!({"name":"performance_profile","description":"Collect and inspect performance evidence for human/AI workflows. browser-start uses V8 CPU sampling in an existing loopback Chrome tab; drive the UI separately, then stop and inspect locations. Use endpoint-providers to list local service profiling modes, then endpoint-start with language, profile, and a loopback HTTP origin. Seconds applies to timed modes. Stop cancels an active endpoint session by run ID. Use endpoint-capture for a single request that waits for the result. Use attach-providers to list runtime providers, profile IDs, and missing tools. List local processes with attach-targets and pass a selected PID and start_time to attach. The optional profile selects a provider mode. Stop ends recording without stopping that external app. run launches a discovered project or explicit .hick-profile.json collector profile. Compare supports offset and limit, and comparison_filter matches names in either workload or heap comparison. Compare can accept a right_thread when explicitly choosing scopes with runtime-specific names. capture-python reuses the explicit confined saved-Python provider. Get accepts include_raw=false to omit large raw evidence from a run view. Use evidence to retrieve its original report and collector output. Use recording-import-providers to list binary recording modes supported by the HTTP upload endpoint. Import Chrome CPU, Speedscope, cProfile JSON, processed Firefox, JDK Flight Recorder JSON, or pprof (base64 of the original gzip profile). Inspect bounded per-scope rows, source mappings, sample weights and measured intervals. Use call-tree for caller-specific paths in V8, Speedscope, processed Firefox, JDK Flight Recorder and pprof profiles; select evidence inline in literate documents. Sampling counts are not calls; inclusive time overlaps. Compare retains before/after source identities and never infers speedups from missing samples. Use compare-heap for completed managed heap snapshots with matching process and metric identities. Use heap-paths or heap-retained-size with id and object_type to inspect recorded heap references.","inputSchema":{"type":"object","required":["action"],"properties":{"action":{"type":"string","enum":["list","get","evidence","locations","call-tree","inspect","capture-python","import","browser-start","endpoint-providers","endpoint-start","endpoint-capture","recording-import-providers","attach-providers","attach-targets","attach","run","stop","compare","compare-heap","heap-paths","heap-retained-size"]},"path":{"type":"string"},"id":{"type":"string"},"other":{"type":"string"},"profile":{"type":"string"},"language":{"type":"string"},"process":{"type":"object","required":["language","pid","start_time"],"properties":{"language":{"type":"string"},"pid":{"type":"integer","minimum":1},"start_time":{"type":"string"}}},"format":{"type":"string","enum":["chrome-cpu","speedscope","cprofile-json","firefox","jfr-json","pprof"]},"raw":{"type":"string"},"include_raw":{"type":"boolean"},"identity":{"type":"object"},"labels":{"type":"array","items":{"type":"string"}},"url":{"type":"string"},"selector":{"type":"string"},"object_type":{"type":"string"},"comparison_filter":{"type":"string"},"seconds":{"type":"integer","minimum":1,"maximum":120},"program":{"type":"string"},"thread":{"type":"integer","minimum":0},"right_thread":{"type":"integer","minimum":0},"arguments":{"type":"array","items":{"type":"string"}},"configuration":{"type":"string"},"offset":{"type":"integer","minimum":0},"limit":{"type":"integer","minimum":1,"maximum":500}}}})
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/performance/mod.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/performance/mod.rs"><storycode:paste select="#f-c3240f2cd787-browser"/><storycode:paste select="#f-c3240f2cd787-native"/><storycode:paste select="#f-c3240f2cd787-real_tests"/><storycode:paste select="#f-c3240f2cd787-resolve"/><storycode:paste select="#f-c3240f2cd787-store"/><storycode:paste select="#f-c3240f2cd787-tests"/><storycode:paste select="#f-c3240f2cd787-use_declaration"/><storycode:paste select="#f-c3240f2cd787-use_declaration-2"/><storycode:paste select="#f-c3240f2cd787-use_declaration-3"/><storycode:paste select="#f-c3240f2cd787-use_declaration-4"/><storycode:paste select="#f-c3240f2cd787-use_declaration-5"/><storycode:paste select="#f-c3240f2cd787-use_declaration-6"/><storycode:paste select="#f-c3240f2cd787-Identity"/><storycode:paste select="#f-c3240f2cd787-Record"/><storycode:paste select="#f-c3240f2cd787-Request"/><storycode:paste select="#f-c3240f2cd787-id"/><storycode:paste select="#f-c3240f2cd787-relative"/><storycode:paste select="#f-c3240f2cd787-project"/><storycode:paste select="#f-c3240f2cd787-fresh"/><storycode:paste select="#f-c3240f2cd787-dispatch"/><storycode:paste select="#f-c3240f2cd787-locations"/><storycode:paste select="#f-c3240f2cd787-compare"/><storycode:paste select="#f-c3240f2cd787-catalogue"/></storycode:file>

</storycode:doc>
