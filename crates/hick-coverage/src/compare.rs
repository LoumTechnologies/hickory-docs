use crate::Evidence;
use anyhow::{Result, ensure};
use serde::Serialize;
use std::collections::{BTreeMap, BTreeSet};

#[derive(Debug, Default, Serialize)]
pub struct Comparison {
    pub shared: BTreeSet<String>,
    pub left_only: BTreeSet<String>,
    pub right_only: BTreeSet<String>,
    pub missed: BTreeSet<String>,
    pub denominator: usize,
    pub locations: BTreeMap<&'static str, Vec<ComparisonLocation>>,
}

#[derive(Debug, PartialEq, Eq, PartialOrd, Ord, Serialize)]
pub struct ComparisonLocation {
    pub path: String,
    pub line: u32,
    pub branch: Option<String>,
}

/// Compare only evidence with identical provenance and executable denominators.
/// Missing reports or unsupported metrics are an error, never an empty set.
pub fn compare(left: &Evidence, right: &Evidence, metric: &str) -> Result<Comparison> {
    ensure!(
        left.identity == right.identity,
        "Source, scope, collector/version or instrumentation differ"
    );
    ensure!(
        !left.identity.source_hashes.is_empty(),
        "Source revision is unknown"
    );
    ensure!(
        left.report.format == right.report.format,
        "Report semantics differ"
    );
    let locations =
        |e: &Evidence| -> Result<BTreeMap<ComparisonLocation, bool>> {
            let mut out = BTreeMap::new();
            for (path, file) in &e.report.files {
                match metric {
                    "line" => {
                        for (n, count) in &file.lines {
                            out.insert(
                                ComparisonLocation { path: path.clone(), line: *n, branch: None },
                                *count > 0,
                            );
                        }
                    }
                    "branch" => {
                        for b in file.branches.as_ref().ok_or_else(|| {
                            anyhow::anyhow!("Branch metric unavailable for {path}")
                        })? {
                            out.insert(
                                ComparisonLocation { path: path.clone(), line: b.line, branch: Some(b.id.clone()) },
                                b.covered,
                            );
                        }
                    }
                    _ => anyhow::bail!("Unsupported metric"),
                }
            }
            Ok(out)
        };
    let a = locations(left)?;
    let b = locations(right)?;
    ensure!(
        a.keys().eq(b.keys()),
        "Measured executable denominators differ"
    );
    let mut result = Comparison {
        denominator: a.len(),
        ..Default::default()
    };
    for (location, covered) in a {
        let (group, labels) = match (covered, b[&location]) {
            (true, true) => ("shared", &mut result.shared),
            (true, false) => ("left_only", &mut result.left_only),
            (false, true) => ("right_only", &mut result.right_only),
            (false, false) => ("missed", &mut result.missed),
        };
        let suffix = location.branch.clone().unwrap_or_else(|| location.line.to_string());
        labels.insert(format!("{}:{suffix}", location.path));
        result.locations.entry(group).or_default().push(location);
    }
    Ok(result)
}
