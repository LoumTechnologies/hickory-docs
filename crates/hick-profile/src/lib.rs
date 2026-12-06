//! Profiler evidence. Sampling weights are never call counts or per-line costs.
mod chrome;
mod firefox;
mod speedscope;
use anyhow::{Context, Result, bail, ensure};
use serde::{Deserialize, Serialize};
use serde_json::Value;
use std::collections::{BTreeMap, BTreeSet};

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
#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Report {
    pub format: String,
    pub threads: Vec<Thread>,
    pub raw: String,
    pub limitations: Vec<String>,
}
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
    matches!(format, "chrome-cpu" | "speedscope" | "firefox")
}

pub fn call_tree(format: &str, raw: &str, scope: usize) -> Result<CallTree> {
    ensure!(raw.len() <= 32 * 1024 * 1024, "Profile exceeds 32 MiB");
    let input: Value = serde_json::from_str(raw)?;
    let mut tree = CallTree::default();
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
        _ => bail!("This report does not provide call paths"),
    }
    Ok(tree)
}

pub fn parse(format: &str, raw: &str) -> Result<Report> {
    ensure!(raw.len() <= 32 * 1024 * 1024, "Profile exceeds 32 MiB");
    let value: Value = serde_json::from_str(raw)?;
    let (threads,limitations)=match format {
        "chrome-cpu" => (chrome::parse(value.get("profile").unwrap_or(&value), None)?,vec!["CPU sampling weights; call counts unavailable; native/unmapped functions retained".into()]),
        "speedscope" => (speedscope::parse(&value, None)?,vec!["Per-thread/profile weights; inclusive costs overlap; call counts unavailable".into()]),
        "firefox" => (firefox::parse(&value, None)?,vec!["Processed/symbolicated Firefox profiles; native addresses without source metadata stay unresolved".into()]),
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
pub(crate) fn finite(value: &Value) -> Result<f64> {
    let n = value.as_f64().context("Missing numeric measurement")?;
    ensure!(
        n.is_finite() && n >= 0.,
        "Invalid negative/nonfinite measurement"
    );
    Ok(n)
}
pub(crate) fn number(value: &Value) -> Result<usize> {
    usize::try_from(value.as_u64().context("Invalid frame/sample index")?)
        .context("Frame index exceeds platform limits")
}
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
