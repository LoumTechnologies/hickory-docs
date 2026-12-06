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
    for test in &record.tests {
        if let (Some(path), Some(line)) = (&test.path, test.line.filter(|line| *line > 0)) {
            locations.entry(path.clone()).or_default().push(line);
        }
    }
    crate::source_mapping::capture(root, &record.identity.source_hashes, &locations)
}
