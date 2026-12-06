<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/coverage/mapping.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-9c1a7ccb215d"></a>
## `crates/hickory-cli/src/coverage/mapping.rs`

Related contracts: [Coverage retains its measured scope](../../../../../guarantees/verification/coverage-retains-its-measured-scope/contract.md).

<a id="f-9c1a7ccb215d-capture"></a>
### `capture`

Capture authored positions for measured lines and for retained test
declarations together. Discovery uses the same declaration inputs. Both require the generated and authored bytes to
match the run's saved snapshot. Competing authors leave the generated file
as the source destination.

<storycode:copy id="f-9c1a7ccb215d-capture">
use super::*;
pub(super) fn capture(
    root: &Path,
    record: &Record,
) -> Result<BTreeMap<String, BTreeMap<u32, Value>>> {
    let mut locations: BTreeMap<String, Vec<u32>> = record
        .evidence
        .as_ref()
        .map(|e| {
            e.report
                .files
                .iter()
                .map(|(path, file)| (path.clone(), file.lines.keys().copied().collect()))
                .collect()
        })
        .unwrap_or_default();
    extend_test_locations(&mut locations, &record.tests);
    crate::source_mapping::capture(root, &record.identity.source_hashes, &locations)
}

pub(super) fn extend_test_locations(
    locations: &mut BTreeMap<String, Vec<u32>>,
    tests: &[TestResult],
) {
    for test in tests {
        if let (Some(path), Some(line)) = (&test.path, test.line.filter(|line| *line > 0)) {
            locations.entry(path.clone()).or_default().push(line);
        }
        if let Some(location) = &test.failure_location {
            locations.entry(location.path.clone()).or_default().push(location.line);
        }
    }
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/coverage/mapping.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/coverage/mapping.rs"><storycode:paste select="#f-9c1a7ccb215d-capture"/></storycode:file>

</storycode:doc>
