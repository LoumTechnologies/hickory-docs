<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-profile/src/lib.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-412a741fe5c5"></a>
## `crates/hick-profile/src/lib.rs`

<a id="f-412a741fe5c5-chrome"></a>
### `chrome`

Profiler evidence. Sampling weights are never call counts or per-line costs.

<storycode:copy id="f-412a741fe5c5-chrome">
//! Profiler evidence. Sampling weights are never call counts or per-line costs.
mod chrome;
</storycode:copy>
<a id="f-412a741fe5c5-firefox"></a>
### `firefox`

<storycode:copy id="f-412a741fe5c5-firefox">
mod firefox;
</storycode:copy>
<a id="f-412a741fe5c5-speedscope"></a>
### `speedscope`

<storycode:copy id="f-412a741fe5c5-speedscope">
mod speedscope;
</storycode:copy>
<a id="f-412a741fe5c5-use_declaration"></a>
### `use_declaration`

<storycode:copy id="f-412a741fe5c5-use_declaration">
use anyhow::{Context, Result, bail, ensure};
</storycode:copy>
<a id="f-412a741fe5c5-use_declaration-2"></a>
### `use_declaration`

<storycode:copy id="f-412a741fe5c5-use_declaration-2">
use serde::{Deserialize, Serialize};
</storycode:copy>
<a id="f-412a741fe5c5-use_declaration-3"></a>
### `use_declaration`

<storycode:copy id="f-412a741fe5c5-use_declaration-3">
use serde_json::Value;
</storycode:copy>
<a id="f-412a741fe5c5-use_declaration-4"></a>
### `use_declaration`

<storycode:copy id="f-412a741fe5c5-use_declaration-4">
use std::collections::{BTreeMap, BTreeSet};

</storycode:copy>
<a id="f-412a741fe5c5-Frame"></a>
### `Frame`

<storycode:copy id="f-412a741fe5c5-Frame">
#[derive(Debug, Clone, Serialize, Deserialize, PartialEq, Eq, PartialOrd, Ord)]
pub struct Frame {
    pub name: String,
    pub file: Option<String>,
    /// One-based provider location; None means no source location was supplied.
    pub line: Option<u32>,
    pub column: Option<u32>,
    #[serde(default)]
    pub script_id: Option<String>,
}
</storycode:copy>
<a id="f-412a741fe5c5-Row"></a>
### `Row`

<storycode:copy id="f-412a741fe5c5-Row">
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Row {
    pub frame: Frame,
    pub self_weight: f64,
    /// Inclusive costs overlap across functions. Never sum them as a denominator.
    pub inclusive_weight: f64,
    pub samples: Option<u64>,
    pub total_calls: Option<u64>,
    pub primitive_calls: Option<u64>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub member_query: Option<String>,
}
</storycode:copy>
<a id="f-412a741fe5c5-Thread"></a>
### `Thread`

<storycode:copy id="f-412a741fe5c5-Thread">
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Thread {
    pub name: String,
    pub unit: String,
    pub aggregation: String,
    pub interval_unit: String,
    pub clock: String,
    pub interval_start: f64,
    pub interval_end: f64,
    pub measured_weight: f64,
    pub rows: Vec<Row>,
}
</storycode:copy>
<a id="f-412a741fe5c5-Report"></a>
### `Report`

<storycode:copy id="f-412a741fe5c5-Report">
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Report {
    pub format: String,
    pub threads: Vec<Thread>,
    pub raw: String,
    pub limitations: Vec<String>,
}
</storycode:copy>
<a id="f-412a741fe5c5-parse"></a>
### `parse`

The .NET heap table's Object Bytes column is a representative per-object
size. Multiply by the displayed count before summing a type's groups. Keep
the reported counts in their own scope and keep the collector's original
summary in the raw evidence. These rows have no call paths.

For pprof, decode the compressed protobuf under a byte limit. Use the declared
metric names and units so a heap profile can show allocation and live-heap
weights independently. Reverse location and inline-frame order to recover
root-to-leaf paths. Keep a report with declared metrics and no stack records
so a quiet run can be distinguished from a failed capture. Retain the encoded
original so a caller can recover labels
and other metadata beyond the aggregate view.

The call tree is computed on demand from the original stack records, including
for reports saved before the tree existed. The same parser supplies weights
to each exact caller path. At the size or depth cap, retain the measured
inclusive weight of admitted ancestors without inventing self cost.

JDK Flight Recorder supplies execution stacks newest frame first. Reverse each
stack for caller paths and group events by Java thread ID and metric. Each
event advances the observation index. An execution observation has weight one,
while an allocation observation contributes the JVM's byte estimate. Keep
observations with missing stacks visible as unresolved so their weight stays
in the scope total. JVM descriptors distinguish
overloads. The export has line numbers but no verified workspace file identity,
so preserve method symbols for declaration search without creating source anchors.

<storycode:copy id="f-412a741fe5c5-parse">
/// Sparse, flat call paths preserve recursion and independent callers.
#[derive(Default, Serialize)]
pub struct CallTree {
    nodes: Vec<CallNode>,
    truncated: bool,
    #[serde(skip)]
    by_path: BTreeMap<(Option<usize>, Frame), usize>,
}

#[derive(Serialize)]
struct CallNode {
    parent: Option<usize>,
    name: String,
    self_weight: f64,
    inclusive_weight: f64,
    #[serde(skip_serializing_if = "Option::is_none")]
    source: Option<CallSource>,
    #[serde(skip_serializing_if = "Option::is_none")]
    member_query: Option<String>,
}

#[derive(Clone, Debug, Serialize, Deserialize)]
pub struct CallSource {
    pub path: String,
    pub line: u32,
}

impl CallTree {
    pub fn bind_sources(&mut self, mut resolve: impl FnMut(&Frame) -> Option<CallSource>) {
        for ((_, frame), &index) in &self.by_path {
            self.nodes[index].source = resolve(frame);
        }
    }

    fn add(&mut self, stack: &[Frame], weight: f64) -> Result<()> {
        const MAX_NODES: usize = 8_192;
        const MAX_DEPTH: usize = 256;
        let mut parent = None;
        for (depth, frame) in stack.iter().enumerate() {
            if depth == MAX_DEPTH {
                self.truncated = true;
                return Ok(());
            }
            let key = (parent, frame.clone());
            let index = if let Some(&index) = self.by_path.get(&key) {
                index
            } else {
                if self.nodes.len() == MAX_NODES {
                    self.truncated = true;
                    return Ok(());
                }
                let index = self.nodes.len();
                self.by_path.insert(key, index);
                self.nodes.push(CallNode {
                    parent,
                    name: frame.name.chars().take(256).collect(),
                    self_weight: 0.,
                    inclusive_weight: 0.,
                    source: None,
                    member_query: member_query(&frame.name).map(str::to_owned),
                });
                index
            };
            let node = &mut self.nodes[index];
            node.inclusive_weight += weight;
            ensure!(node.inclusive_weight.is_finite(), "Call path weight exceeds the numeric range");
            if depth + 1 == stack.len() {
                node.self_weight += weight;
            }
            parent = Some(index);
        }
        Ok(())
    }
}

/// Suggest a workspace query from a qualified symbol. This carries no location proof.
pub fn member_query(symbol: &str) -> Option<&str> {
    let name = symbol.split('(').next()?.trim();
    let member = name.rsplit(['.', ':']).next()?;
    let qualifier = name.strip_suffix(member)?;
    if !qualifier.ends_with('.') && !qualifier.ends_with("::") { return None; }
    let mut chars = member.chars();
    let first = chars.next()?;
    ((first == '_' || first.is_alphabetic()) && chars.all(|c| c == '_' || c.is_alphanumeric()))
        .then_some(member)
}

pub fn supports_call_tree(format: &str) -> bool {
    matches!(format, "chrome-cpu" | "speedscope" | "firefox" | "jfr-json" | "pprof")
}

pub fn call_tree(format: &str, raw: &str, scope: usize) -> Result<CallTree> {
    ensure!(raw.len() <= 32 * 1024 * 1024, "Profile exceeds 32 MiB");
    let mut tree = CallTree::default();
    if format == "pprof" {
        pprof::parse(raw, Some((scope, &mut tree)))?;
        return Ok(tree);
    }
    let input: Value = serde_json::from_str(raw)?;
    match format {
        "chrome-cpu" => {
            ensure!(scope == 0, "Profile scope index unavailable");
            chrome::parse(input.get("profile").unwrap_or(&input), Some(&mut tree))?;
        }
        "speedscope" => {
            let threads = speedscope::parse(&input, Some((scope, &mut tree)))?;
            ensure!(scope < threads.len(), "Profile scope index unavailable");
        }
        "firefox" => {
            let threads = firefox::parse(&input, Some((scope, &mut tree)))?;
            ensure!(scope < threads.len(), "Profile scope index unavailable");
        }
        "jfr-json" => {
            jfr(&input, Some((scope, &mut tree)))?;
        }
        _ => bail!("This report does not provide call paths"),
    }
    Ok(tree)
}

pub fn parse(format: &str, raw: &str) -> Result<Report> {
    ensure!(raw.len() <= 32 * 1024 * 1024, "Profile exceeds 32 MiB");
    if format == "pprof" {
        let threads = pprof::parse(raw, None)?;
        let mut limitations = vec![
            "Each scope is one recorded metric across all stacks. Label and thread subdivisions remain in the original pprof file".into(),
            "Weights retain the profile's aggregate measurements and sampling estimates. Call counts are unavailable".into(),
        ];
        if threads.iter().all(|scope| scope.rows.is_empty()) {
            limitations.push("This recording contains no nonzero stack measurements".into());
        }
        return Ok(Report { format: format.into(), threads, raw: raw.into(), limitations });
    }
    if format == "dotnet-heapstat" {
        return Ok(Report {
            format: format.into(),
            threads: dotnet_heapstat(raw)?,
            raw: raw.into(),
            limitations: vec![
                "Managed heap snapshot after a full GC. Each row represents a reported object type and size group.".into(),
                "Estimated bytes multiply the collector's representative object size by its count. Totals cover listed types; the original report includes the collector's heap totals.".into(),
                "This table contains no call paths or object retention paths.".into(),
            ],
        });
    }
    let value: Value = serde_json::from_str(raw)?;
    let (threads,limitations)=match format {
        "chrome-cpu" => (chrome::parse(value.get("profile").unwrap_or(&value), None)?,vec!["CPU sampling weights; call counts unavailable; native/unmapped functions retained".into()]),
        "speedscope" => (speedscope::parse(&value, None)?,vec!["Per-thread/profile weights; inclusive costs overlap; call counts unavailable".into()]),
        "firefox" => (firefox::parse(&value, None)?,vec!["Processed/symbolicated Firefox profiles; native addresses without source metadata stay unresolved".into()]),
        "jfr-json" => (jfr(&value, None)?, vec![
            "Execution stacks count once per observation. Allocation weights estimate bytes allocated, with a separate scope per thread and metric".into(),
            "Allocation estimates describe allocation pressure, not live or retained heap. Export depth can limit caller paths. JVM symbols carry no verified source locations".into(),
        ]),
        "cprofile-json" => (cprofile(&value)?,vec!["Deterministic function aggregates include instrumentation overhead; cumulative costs overlap".into()]),
        _ => bail!("Unsupported profile format: {format}"),
    };
    ensure!(!threads.is_empty(), "Profile contains no measured scopes");
    Ok(Report {
        format: format.into(),
        threads,
        raw: raw.into(),
        limitations,
    })
}
fn dotnet_heapstat(raw: &str) -> Result<Vec<Thread>> {
    fn number(input: &str) -> Result<u64> {
        let digits: String = input.chars().filter(|c|
            !matches!(c, ',' | '.' | '\'' | ' ' | '\u{a0}' | '\u{202f}' | '\u{2019}')).collect();
        ensure!(!digits.is_empty() && digits.bytes().all(|byte| byte.is_ascii_digit()), "Invalid heap statistic");
        Ok(digits.parse()?)
    }

    let mut lines = raw.lines();
    ensure!(lines.by_ref().any(|line| line.split_whitespace().eq(["Object", "Bytes", "Count", "Type"])),
        "Expected a dotnet-gcdump Object Bytes report");
    let mut types = BTreeMap::<String, (u64, u64)>::new();
    for line in lines.map(str::trim).filter(|line| !line.is_empty()) {
        let (size, rest) = line.split_once("  ").context("Missing heap object size or count")?;
        let (count, name) = rest.trim_start().split_once("  ").context("Missing heap type")?;
        let name = name.trim();
        ensure!(!name.is_empty() && name.len() <= 4096, "Invalid heap type name");
        let count = number(count)?;
        let bytes = number(size)?.checked_mul(count).context("Heap size overflow")?;
        let totals = types.entry(name.to_owned()).or_default();
        totals.0 = totals.0.checked_add(bytes).context("Heap size overflow")?;
        totals.1 = totals.1.checked_add(count).context("Heap count overflow")?;
        ensure!(types.len() <= 32_768, "Heap report has too many types");
    }
    ensure!(!types.is_empty(), "Heap report contains no types");

    let scopes = [("Estimated bytes by type", "bytes", "heapstat:bytes"),
                  ("Objects by type", "objects", "heapstat:objects")];
    Ok(scopes.into_iter().enumerate().map(|(index, (name, unit, aggregation))| {
        let mut rows: Vec<_> = types.iter().map(|(name, (bytes, objects))| {
            let weight = (if index == 0 { *bytes } else { *objects }) as f64;
            Row {
                frame: Frame { name: name.clone(), file: None, line: None, column: None, script_id: None },
                self_weight: weight,
                inclusive_weight: weight,
                samples: None,
                total_calls: None,
                primitive_calls: None,
                member_query: None,
            }
        }).collect();
        rows.sort_by(|a, b| b.self_weight.total_cmp(&a.self_weight).then(a.frame.name.cmp(&b.frame.name)));
        Thread {
            name: name.into(),
            unit: unit.into(),
            aggregation: aggregation.into(),
            interval_unit: "snapshot".into(),
            clock: "heap-snapshot".into(),
            interval_start: 0.,
            interval_end: 0.,
            measured_weight: rows.iter().map(|row| row.self_weight).sum(),
            rows,
        }
    }).collect())
}

#[test]
fn heapstat_preserves_estimated_bytes_and_object_counts_by_type() {
    let raw = "9,999  GC Heap bytes\n\
        Object Bytes     Count  Type\n\
        1,024      3  Example.Buffer  [Example.dll]\n\
        256      2  Example.Buffer  [Example.dll]\n\
        24      7  Other.Type  [Other.dll]\n";
    let report = parse("dotnet-heapstat", raw).unwrap();
    assert_eq!(report.raw, raw);
    let [bytes, objects] = report.threads.as_slice() else { panic!("expected two scopes") };
    assert_eq!(bytes.unit, "bytes");
    assert_eq!(bytes.rows[0].frame.name, "Example.Buffer  [Example.dll]");
    assert_eq!(bytes.rows[0].self_weight, 3584.);
    assert_eq!(objects.unit, "objects");
    assert_eq!(objects.measured_weight, 12.);
    assert!(bytes.rows.iter().all(|row| row.samples.is_none() && row.total_calls.is_none()));
    assert!(!supports_call_tree(&report.format));
    assert!(parse("dotnet-heapstat", "Size (Bytes) Count Type\n100  1  A").is_err());
}

mod pprof {
    use super::*;
    use base64::Engine;
    use prost::Message;
    use std::io::Read;

    // The field numbers are from google/pprof's profile.proto.
    // Omitted protobuf fields are retained in the original report.
    #[derive(Message)]
    struct Profile {
        #[prost(message, repeated, tag = "1")]
        metrics: Vec<Metric>,
        #[prost(message, repeated, tag = "2")]
        samples: Vec<Sample>,
        #[prost(message, repeated, tag = "4")]
        locations: Vec<Location>,
        #[prost(message, repeated, tag = "5")]
        functions: Vec<Function>,
        #[prost(string, repeated, tag = "6")]
        strings: Vec<String>,
        #[prost(int64, tag = "10")]
        duration_nanos: i64,
    }

    #[derive(Message)]
    struct Metric {
        #[prost(int64, tag = "1")]
        name: i64,
        #[prost(int64, tag = "2")]
        unit: i64,
    }

    #[derive(Message)]
    struct Sample {
        #[prost(uint64, repeated, tag = "1")]
        locations: Vec<u64>,
        #[prost(int64, repeated, tag = "2")]
        values: Vec<i64>,
    }

    #[derive(Message)]
    struct Location {
        #[prost(uint64, tag = "1")]
        id: u64,
        #[prost(uint64, tag = "2")]
        mapping_id: u64,
        #[prost(uint64, tag = "3")]
        address: u64,
        #[prost(message, repeated, tag = "4")]
        lines: Vec<Line>,
    }

    #[derive(Message)]
    struct Line {
        #[prost(uint64, tag = "1")]
        function_id: u64,
        #[prost(int64, tag = "2")]
        line: i64,
        #[prost(int64, tag = "3")]
        column: i64,
    }

    #[derive(Message)]
    struct Function {
        #[prost(uint64, tag = "1")]
        id: u64,
        #[prost(int64, tag = "2")]
        name: i64,
        #[prost(int64, tag = "3")]
        system_name: i64,
        #[prost(int64, tag = "4")]
        file: i64,
        #[prost(int64, tag = "5")]
        start_line: i64,
    }

    impl Profile {
        fn string(&self, index: i64) -> Result<&str> {
            usize::try_from(index).ok()
                .and_then(|index| self.strings.get(index))
                .map(String::as_str).context("Invalid pprof string index")
        }

        fn frames(&self) -> Result<BTreeMap<u64, Vec<Frame>>> {
            let mut functions = BTreeMap::new();
            for function in &self.functions {
                ensure!(function.id != 0 && functions.insert(function.id, function).is_none(),
                    "Invalid or repeated pprof function ID");
            }

            let mut frames = BTreeMap::new();
            let mut index_bytes = 0;
            for location in &self.locations {
                let mut stack = Vec::new();
                ensure!(location.lines.len() <= 256, "Too many inline frames in pprof location");
                for line in location.lines.iter().rev() {
                    let function = functions.get(&line.function_id).context("Missing pprof function")?;
                    let name = self.string(function.name)?;
                    let name = if name.is_empty() { self.string(function.system_name)? } else { name };
                    let file = self.string(function.file)?;
                    ensure!(name.len() <= 4096 && file.len() <= 4096, "pprof symbol or file path exceeds 4 KiB");
                    stack.push(Frame {
                        name: if name.is_empty() { unresolved(location) } else { name.into() },
                        file: (!file.is_empty()).then(|| file.to_owned()),
                        line: positive_position(function.start_line).or_else(|| positive_position(line.line)),
                        column: positive_position(line.column),
                        script_id: None,
                    });
                }
                if stack.is_empty() {
                    stack.push(unmapped(unresolved(location)));
                }
                index_bytes += stack.iter().map(|frame| {
                    std::mem::size_of::<Frame>() + frame.name.len() + frame.file.as_ref().map_or(0, String::len)
                }).sum::<usize>();
                ensure!(index_bytes <= 32 * 1024 * 1024, "Expanded pprof frame index exceeds 32 MiB");
                ensure!(location.id != 0 && frames.insert(location.id, stack).is_none(),
                    "Invalid or repeated pprof location ID");
            }
            Ok(frames)
        }
    }

    fn positive_position(value: i64) -> Option<u32> {
        u32::try_from(value).ok().filter(|n| *n > 0)
    }

    fn unresolved(location: &Location) -> String {
        if location.address == 0 {
            format!("Unresolved location {}", location.id)
        } else {
            format!("Address 0x{:x} (mapping {})", location.address, location.mapping_id)
        }
    }

    fn unmapped(name: String) -> Frame {
        Frame { name, file: None, line: None, column: None, script_id: None }
    }

    pub(super) fn parse(raw: &str, mut tree: Option<(usize, &mut CallTree)>) -> Result<Vec<Thread>> {
        const MAX_PROTO_BYTES: u64 = 32 * 1024 * 1024;
        let compressed = base64::engine::general_purpose::STANDARD
            .decode(raw).context("pprof payload must be base64")?;
        let mut proto = Vec::new();
        flate2::read::MultiGzDecoder::new(compressed.as_slice())
            .take(MAX_PROTO_BYTES + 1).read_to_end(&mut proto).context("Invalid gzip pprof file")?;
        ensure!(proto.len() as u64 <= MAX_PROTO_BYTES, "Expanded pprof exceeds 32 MiB");
        let profile = Profile::decode(proto.as_slice()).context("Invalid pprof protobuf")?;
        ensure!(profile.strings.first().is_some_and(String::is_empty), "Missing pprof string table");
        ensure!((1..=16).contains(&profile.metrics.len()),
            "pprof requires between 1 and 16 measured metrics");
        if let Some((scope, _)) = &tree {
            ensure!(*scope < profile.metrics.len(), "Profile scope index unavailable");
        }

        let frames = profile.frames()?;
        let mut scopes = Vec::new();
        let mut scales = Vec::new();
        let mut rows = Vec::new();
        for metric in &profile.metrics {
            let name = profile.string(metric.name)?;
            let unit_name = profile.string(metric.unit)?;
            ensure!(!name.is_empty() && !unit_name.is_empty(), "Missing pprof metric name or unit");
            let (unit_name, scale) = unit(unit_name).unwrap_or((unit_name, 1.));
            let (interval_unit, clock, interval_end) = if profile.duration_nanos > 0 {
                ("seconds", "recording-duration", profile.duration_nanos as f64 * 1e-9)
            } else {
                ("stack records", "stack-record-index", profile.samples.len() as f64)
            };
            scopes.push(Thread {
                name: name.into(),
                unit: unit_name.into(),
                aggregation: format!("pprof:{name}"),
                interval_unit: interval_unit.into(),
                clock: clock.into(),
                interval_start: 0.,
                interval_end,
                measured_weight: 0.,
                rows: Vec::new(),
            });
            scales.push(scale);
            rows.push(BTreeMap::new());
        }

        let mut total_rows = 0;
        for sample in &profile.samples {
            ensure!(sample.values.len() == scopes.len(), "Incorrect pprof sample value count");
            ensure!(sample.values.iter().all(|weight| *weight >= 0), "Signed pprof differences are unsupported");
            let mut stack = Vec::new();
            for id in sample.locations.iter().rev() {
                let location = frames.get(id).context("Missing pprof location")?;
                ensure!(stack.len() + location.len() <= 256, "pprof stack exceeds 256 frames");
                stack.extend_from_slice(location);
            }
            if stack.is_empty() {
                stack.push(unmapped("[pprof stack unavailable]".into()));
            }
            if let Some((selected, tree)) = &mut tree {
                let weight = sample.values[*selected] as f64 * scales[*selected];
                if weight > 0. {
                    tree.add(&stack, weight)?;
                    tree.truncated |= sample.locations.is_empty();
                }
            } else {
                for (index, &weight) in sample.values.iter().enumerate() {
                    let weight = weight as f64 * scales[index];
                    if weight > 0. {
                        let previous_rows = rows[index].len();
                        add(&mut rows[index], &stack, weight, false);
                        total_rows += rows[index].len() - previous_rows;
                        ensure!(total_rows <= 32_768, "pprof has too many distinct function rows");
                        scopes[index].measured_weight += weight;
                    }
                }
            }
        }
        for (scope, rows) in scopes.iter_mut().zip(rows) {
            scope.rows = rows.into_values().collect();
        }
        Ok(scopes)
    }
    #[test]
    fn pprof_retains_a_valid_recording_without_stacks() {
        use std::io::Write;
        let profile = Profile {
            metrics: vec![Metric { name: 1, unit: 2 }],
            strings: vec![String::new(), "delay".into(), "nanoseconds".into()],
            ..Profile::default()
        };
        let mut gzip = flate2::write::GzEncoder::new(Vec::new(), flate2::Compression::default());
        gzip.write_all(&profile.encode_to_vec()).unwrap();
        let raw = base64::engine::general_purpose::STANDARD.encode(gzip.finish().unwrap());
        let report = super::parse("pprof", &raw).unwrap();
        assert_eq!(report.threads[0].name, "delay");
        assert_eq!(report.threads[0].unit, "seconds");
        assert!(report.threads[0].rows.is_empty());
        assert!(report.limitations.iter().any(|note| note.contains("no nonzero stack measurements")));
        assert!(call_tree("pprof", &raw, 0).unwrap().nodes.is_empty());
    }

}

fn jfr(input: &Value, mut tree: Option<(usize, &mut CallTree)>) -> Result<Vec<Thread>> {
    let events = input["recording"]["events"].as_array().context("Missing JFR events")?;
    let mut scopes: Vec<Thread> = Vec::new();
    let mut indices = BTreeMap::new();
    let mut rows = Vec::new();

    for event in events {
        let values = &event["values"];
        let (allocation, thread, weight) = match event["type"].as_str() {
            Some("jdk.ExecutionSample") => (false, &values["sampledThread"], 1.),
            Some("jdk.ObjectAllocationSample") => (
                true,
                &values["eventThread"],
                values["weight"].as_u64().context("JFR allocation sample has invalid weight")? as f64,
            ),
            _ => continue,
        };
        let id = thread["javaThreadId"].as_u64().filter(|id| *id > 0)
            .context("JFR sample is missing a Java thread ID")?;
        let trace = &values["stackTrace"];
        let frames = trace["frames"].as_array().map(Vec::as_slice).unwrap_or_default();
        let index = *indices.entry((id, allocation)).or_insert_with(|| {
            let index = scopes.len();
            let name = thread["javaName"].as_str().filter(|name| !name.is_empty())
                .or_else(|| thread["osName"].as_str()).unwrap_or("Java thread");
            scopes.push(Thread {
                name: if allocation { format!("{name} (Java thread {id}) · allocation estimates") }
                    else { format!("{name} (Java thread {id})") },
                unit: if allocation { "bytes" } else { "samples" }.into(),
                aggregation: if allocation { "jfr-allocation-sample-weight" } else { "jfr-execution-samples" }.into(),
                interval_unit: "samples".into(),
                clock: "thread-sample-index".into(),
                interval_start: 0.,
                interval_end: 0.,
                measured_weight: 0.,
                rows: Vec::new(),
            });
            rows.push(BTreeMap::new());
            index
        });
        let mut stack = frames.iter().rev().map(|frame| {
            let method = &frame["method"];
            let class = method["type"]["name"].as_str().context("Missing JFR frame class")?;
            let name = method["name"].as_str().context("Missing JFR frame method")?;
            let descriptor = method["descriptor"].as_str().context("Missing JFR method descriptor")?;
            Ok(Frame {
                name: format!("{}.{name}{descriptor}", class.replace('/', ".")),
                file: None,
                line: None,
                column: None,
                script_id: None,
            })
        }).collect::<Result<Vec<_>>>()?;

        if stack.is_empty() {
            stack.push(Frame {
                name: "[JFR stack unavailable]".into(), file: None, line: None,
                column: None, script_id: None,
            });
        }
        add(&mut rows[index], &stack, weight, true);
        if let Some((selected, tree)) = &mut tree {
            if *selected == index {
                tree.add(&stack, weight)?;
                tree.truncated |= trace["truncated"] == true || frames.is_empty();
            }
        }
        scopes[index].measured_weight += weight;
        scopes[index].interval_end += 1.;
    }

    if let Some((selected, _)) = tree {
        ensure!(selected < scopes.len(), "Profile scope index unavailable");
    }
    for (scope, rows) in scopes.iter_mut().zip(rows) {
        scope.rows = rows.into_values().collect();
    }
    Ok(scopes)
}

#[cfg(test)]
mod call_tree_tests {
    use super::*;

    #[test]
    fn qualified_symbol_suggests_only_a_member_query() {
        assert_eq!(member_query("App.Hot(System.Int32)"), Some("Hot"));
        assert_eq!(member_query("worker::module::run"), Some("run"));
        assert_eq!(member_query("hot"), None);
        assert_eq!(member_query("file:12"), None);
        assert_eq!(member_query("App.<generated>"), None);
    }

    #[test]
    fn jfr_keeps_threads_overloads_and_metrics_separate() {
        let frame = |name: &str, descriptor: &str| serde_json::json!({
            "method": {"type": {"name": "demo/Work"}, "name": name, "descriptor": descriptor},
            "lineNumber": 12,
        });
        let sample = |id: u64, descriptor: &str, truncated: bool| serde_json::json!({
            "type": "jdk.ExecutionSample",
            "values": {
                "sampledThread": {"javaThreadId": id, "javaName": "worker"},
                "stackTrace": {"truncated": truncated, "frames": [
                    frame("run", descriptor), frame("dispatch", "()V")
                ]}
            }
        });
        let mut allocation = sample(3, "()V", false);
        allocation["type"] = "jdk.ObjectAllocationSample".into();
        allocation["values"]["eventThread"] = allocation["values"]["sampledThread"].take();
        allocation["values"]["weight"] = 4096.into();
        let mut unmapped = allocation.clone();
        unmapped["values"]["stackTrace"] = Value::Null;
        unmapped["values"]["weight"] = 256.into();
        let raw = serde_json::json!({"recording": {"events": [
            sample(3, "()V", false), sample(4, "()V", false), sample(3, "(I)V", true),
            allocation, unmapped, {"type": "jdk.NativeMethodSample"}
        ]}}).to_string();
        let report = parse("jfr-json", &raw).unwrap();
        assert_eq!(report.threads.len(), 3);
        assert_ne!(report.threads[0].name, report.threads[1].name);
        assert_eq!(report.threads[0].measured_weight, 2.);
        assert_eq!(report.threads[1].measured_weight, 1.);
        assert_eq!(report.threads[0].unit, "samples");
        assert_eq!(report.threads[0].rows.len(), 3);
        assert!(report.threads[0].rows.iter().all(|row| row.frame.line.is_none() && row.total_calls.is_none()));
        let tree = call_tree("jfr-json", &raw, 0).unwrap();
        assert!(tree.truncated);
        assert_eq!(tree.nodes[0].name, "demo.Work.dispatch()V");
        assert_eq!(tree.nodes[0].inclusive_weight, 2.);
        assert_eq!(tree.nodes[1].parent, Some(0));
        assert_eq!(tree.nodes[1].self_weight, 1.);
        assert_eq!(tree.nodes[1].member_query.as_deref(), Some("run"));
        let allocation = &report.threads[2];
        assert_eq!(allocation.unit, "bytes");
        assert_eq!(allocation.aggregation, "jfr-allocation-sample-weight");
        assert_eq!(allocation.measured_weight, 4352.);
        assert_eq!(allocation.interval_end, 2.);
        let tree = call_tree("jfr-json", &raw, 2).unwrap();
        assert!(tree.truncated);
        assert_eq!(tree.nodes[1].self_weight, 4096.);
        assert_eq!(tree.nodes[2].name, "[JFR stack unavailable]");
        assert_eq!(tree.nodes[2].self_weight, 256.);
        assert!(call_tree("jfr-json", &raw, 3).is_err());
        assert!(parse("jfr-json", r#"{"recording":{"events":[]}}"#).is_err());
    }

    #[test]
    fn v8_call_tree_keeps_caller_and_leaf_weights() {
        let report = serde_json::json!({
            "startTime": 0, "endTime": 4000000,
            "nodes": [
                {"id": 1, "callFrame": {"functionName": "caller"}, "children": [2]},
                {"id": 2, "callFrame": {"functionName": "App.Leaf()"}}
            ],
            "samples": [2, 1], "timeDeltas": [3000000, 1000000]
        }).to_string();
        let tree = call_tree("chrome-cpu", &report, 0).unwrap();
        let [caller, leaf] = tree.nodes.as_slice() else { panic!("Expected two call paths"); };
        assert_eq!((caller.parent, caller.self_weight, caller.inclusive_weight), (None, 1., 4.));
        assert_eq!((leaf.parent, leaf.self_weight, leaf.inclusive_weight), (Some(0), 3., 3.));
        assert_eq!(leaf.member_query.as_deref(), Some("Leaf"));
        assert!(leaf.source.is_none());
        assert!(!tree.truncated);
        assert!(call_tree("chrome-cpu", &report, 1).is_err());
        assert!(call_tree("cprofile-json", "{}", 0).is_err());
    }
}
</storycode:copy>
<a id="f-412a741fe5c5-finite"></a>
### `finite`

<storycode:copy id="f-412a741fe5c5-finite">
pub(crate) fn finite(value: &Value) -> Result<f64> {
    let n = value.as_f64().context("Missing numeric measurement")?;
    ensure!(
        n.is_finite() && n >= 0.,
        "Invalid negative/nonfinite measurement"
    );
    Ok(n)
}
</storycode:copy>
<a id="f-412a741fe5c5-number"></a>
### `number`

<storycode:copy id="f-412a741fe5c5-number">
pub(crate) fn number(value: &Value) -> Result<usize> {
    usize::try_from(value.as_u64().context("Invalid frame/sample index")?)
        .context("Frame index exceeds platform limits")
}
</storycode:copy>
<a id="f-412a741fe5c5-frame"></a>
### `frame`

<storycode:copy id="f-412a741fe5c5-frame">
pub(crate) fn frame(v: &Value) -> Frame {
    Frame {
        name: v["name"].as_str().unwrap_or("(anonymous)").into(),
        file: v["file"].as_str().map(str::to_string),
        line: v["line"]
            .as_u64()
            .and_then(|n| u32::try_from(n).ok())
            .filter(|n| *n > 0),
        column: v["col"].as_u64().and_then(|n| u32::try_from(n).ok()),
        script_id: None,
    }
}
</storycode:copy>
<a id="f-412a741fe5c5-add"></a>
### `add`

<storycode:copy id="f-412a741fe5c5-add">
pub(crate) fn add(rows: &mut BTreeMap<Frame, Row>, stack: &[Frame], weight: f64, sampled: bool) {
    let leaf = stack.last();
    for frame in stack.iter().collect::<BTreeSet<_>>() {
        let row = rows.entry(frame.clone()).or_insert_with(|| Row {
            frame: frame.clone(),
            self_weight: 0.,
            inclusive_weight: 0.,
            samples: sampled.then_some(0),
            total_calls: None,
            primitive_calls: None,
            member_query: None,
        });
        row.inclusive_weight += weight;
        if Some(frame) == leaf {
            row.self_weight += weight;
        }
        if let Some(count) = &mut row.samples {
            *count += 1;
        }
    }
}
</storycode:copy>
<a id="f-412a741fe5c5-unit"></a>
### `unit`

<storycode:copy id="f-412a741fe5c5-unit">
pub(crate) fn unit(raw: &str) -> Result<(&'static str, f64)> {
    Ok(match raw {
        "seconds" => ("seconds", 1.),
        "milliseconds" => ("seconds", 1e-3),
        "microseconds" => ("seconds", 1e-6),
        "nanoseconds" => ("seconds", 1e-9),
        "bytes" => ("bytes", 1.),
        "none" => ("samples", 1.),
        _ => bail!("Unsupported profile unit {raw}"),
    })
}
</storycode:copy>
<a id="f-412a741fe5c5-cprofile"></a>
### `cprofile`

<storycode:copy id="f-412a741fe5c5-cprofile">
fn cprofile(value: &Value) -> Result<Vec<Thread>> {
    let elapsed = finite(&value["elapsed_seconds"])?;
    let mut rows = Vec::new();
    for f in value["functions"]
        .as_array()
        .context("Missing cProfile functions")?
    {
        let total = f["total_calls"]
            .as_u64()
            .context("Missing total call count")?;
        let primitive = f["primitive_calls"]
            .as_u64()
            .context("Missing primitive call count")?;
        ensure!(primitive <= total, "Primitive calls exceed total calls");
        let self_weight = finite(&f["self_seconds"])?;
        let inclusive_weight = finite(&f["cumulative_seconds"])?;
        ensure!(
            self_weight <= inclusive_weight + 1e-9,
            "Self cost exceeds inclusive cost"
        );
        rows.push(Row {
            frame: frame(f),
            self_weight,
            inclusive_weight,
            samples: None,
            total_calls: Some(total),
            primitive_calls: Some(primitive),
            member_query: None,
        });
    }
    Ok(vec![Thread {
        name: value["scope"]
            .as_str()
            .unwrap_or("main-thread cProfile")
            .into(),
        unit: "seconds".into(),
        aggregation: "deterministic function aggregates".into(),
        interval_unit: "seconds".into(),
        clock: "provider-monotonic elapsed".into(),
        interval_start: 0.,
        interval_end: elapsed,
        measured_weight: rows.iter().map(|r| r.self_weight).sum(),
        rows,
    }])
}
</storycode:copy>

### Assemble `crates/hick-profile/src/lib.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-profile/src/lib.rs"><storycode:paste select="#f-412a741fe5c5-chrome"/><storycode:paste select="#f-412a741fe5c5-firefox"/><storycode:paste select="#f-412a741fe5c5-speedscope"/><storycode:paste select="#f-412a741fe5c5-use_declaration"/><storycode:paste select="#f-412a741fe5c5-use_declaration-2"/><storycode:paste select="#f-412a741fe5c5-use_declaration-3"/><storycode:paste select="#f-412a741fe5c5-use_declaration-4"/><storycode:paste select="#f-412a741fe5c5-Frame"/><storycode:paste select="#f-412a741fe5c5-Row"/><storycode:paste select="#f-412a741fe5c5-Thread"/><storycode:paste select="#f-412a741fe5c5-Report"/><storycode:paste select="#f-412a741fe5c5-parse"/><storycode:paste select="#f-412a741fe5c5-finite"/><storycode:paste select="#f-412a741fe5c5-number"/><storycode:paste select="#f-412a741fe5c5-frame"/><storycode:paste select="#f-412a741fe5c5-add"/><storycode:paste select="#f-412a741fe5c5-unit"/><storycode:paste select="#f-412a741fe5c5-cprofile"/></storycode:file>

</storycode:doc>
