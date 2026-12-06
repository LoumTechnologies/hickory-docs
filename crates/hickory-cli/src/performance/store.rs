use super::*;
use sha2::{Digest, Sha256};
pub(super) fn dir(root: &Path) -> Result<PathBuf> {
    let mut path = root.to_path_buf();
    for part in [".hick-cache", "profiles"] {
        path.push(part);
        if !path.exists()
            && let Err(error) = std::fs::create_dir(&path)
            && error.kind() != std::io::ErrorKind::AlreadyExists
        {
            return Err(error.into());
        }
        ensure!(
            !std::fs::symlink_metadata(&path)?.file_type().is_symlink(),
            "Profile storage cannot be a symlink"
        );
    }
    Ok(path)
}
fn path(root: &Path, id: &str) -> Result<PathBuf> {
    ensure!(
        id.len() == 32 && id.bytes().all(|b| b.is_ascii_hexdigit()),
        "Invalid profile id"
    );
    Ok(dir(root)?.join(format!("{id}.json")))
}
pub(super) fn save(root: &Path, run: &Record) -> Result<()> {
    use std::io::Write;
    let path = path(root, &run.id)?;
    let mut file = tempfile::NamedTempFile::new_in(path.parent().unwrap())?;
    file.write_all(&serde_json::to_vec(run)?)?;
    file.persist(path).map_err(|e| e.error)?;
    Ok(())
}
pub(super) fn load(root: &Path, id: &str) -> Result<Record> {
    let path = path(root, id)?;
    ensure!(
        !std::fs::symlink_metadata(&path)?.file_type().is_symlink(),
        "Profile record cannot be a symlink"
    );
    ensure!(
        std::fs::metadata(&path)?.len() <= 80 * 1024 * 1024,
        "Profile record too large"
    );
    Ok(serde_json::from_slice(&std::fs::read(path)?)?)
}
pub(super) fn source_state(root: &Path, run: &Record) -> &'static str {
    if run.identity.source_hashes.is_empty() {
        return "unknown";
    }
    if run.source_changed
        || run.identity.source_hashes.iter().any(|(path, hash)| {
            safe_path(root, path)
                .ok()
                .and_then(|p| std::fs::read(p).ok())
                .map(|b| format!("{:x}", Sha256::digest(b)))
                .as_ref()
                != Some(hash)
        })
    {
        return "historical";
    }
    "current"
}
pub(super) fn view(root: &Path, id: &str, include_raw: bool) -> Result<Value> {
    let mut record = load(root, id)?;
    if !include_raw {
        record.output = String::new();
        if let Some(report) = &mut record.report {
            report.raw = String::new();
        }
    }
    Ok(render(root, record, true))
}

fn clear_evidence(record: &mut Record) {
    record.sources.clear();
    record.mappings.clear();
    record.additional_source_paths.clear();
    record.output.clear();
    record.frame_sources.clear();
    if let Some(report) = &mut record.report {
        report.raw = String::new();
        for thread in &mut report.threads {
            thread.rows = Vec::new();
        }
    }
}

fn render(root: &Path, mut record: Record, full: bool) -> Value {
    let state = source_state(root, &record);
    if !full {
        record.identity.source_hashes.clear();
    }
    if full && let Some(report) = &mut record.report {
        for row in report.threads.iter_mut().flat_map(|thread| &mut thread.rows) {
            row.member_query = hick_profile::member_query(&row.frame.name).map(str::to_owned);
        }
    }
    record.frame_sources.clear();
    let mut value = json!(record);
    value["source_state"] = json!(state);
    value["call_tree_available"] = json!(record.report.as_ref()
        .is_some_and(|report| hick_profile::supports_call_tree(&report.format)));
    if record.status == "running" && !browser::active(root, &record.id) && !native::active(root, &record.id) {
        value["status"] = json!("interrupted");
    }
    value
}
pub(super) fn list(root: &Path) -> Result<Value> {
    const LIMIT: usize = 100;
    let mut newest = BTreeMap::new();
    let mut total = 0;
    for entry in std::fs::read_dir(dir(root)?)? {
        let path = entry?.path();
        if path.extension().and_then(|ext| ext.to_str()) == Some("json")
            && let Some(id) = path.file_stem().and_then(|stem| stem.to_str())
        {
            let mut record = load(root, id)?;
            total += 1;
            clear_evidence(&mut record);
            newest.insert((record.started_ms, id.to_owned()), record);
            if newest.len() > LIMIT {
                newest.pop_first();
            }
        }
    }
    let runs: Vec<_> = newest.into_values().rev().map(|record| render(root, record, false)).collect();
    Ok(json!({"runs":runs,"total":total,"limit":LIMIT}))
}
pub(super) fn finish(root: &Path, record: &mut Record, result: Result<()>) {
    if let Err(error) = result {
        record.status = "unavailable".into();
        record.error = Some(format!("{error:#}"));
    }
    record.source_changed = (|| -> Result<bool> {
        let mut current = snapshot(root)?;
        for path in &record.additional_source_paths {
            let digest = resolve::saved_file_digest(root, path).context("Captured profiling input unavailable")?;
            current.insert(path.clone(), digest);
        }
        Ok(current != record.identity.source_hashes)
    })().unwrap_or(true);
    if let Err(e) = save(root, record) {
        log::error!("Saving profile {}: {e}", record.id);
    }
}
