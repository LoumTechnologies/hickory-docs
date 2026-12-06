use super::*;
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
fn open_recording(root: &Path, id: &str, name: &str) -> Result<std::fs::File> {
    use std::path::Component;
    ensure!(id.len() == 32 && id.bytes().all(|b| b.is_ascii_hexdigit()), "Invalid profile id");
    ensure!(!name.is_empty() && name.len() <= 128
        && matches!(Path::new(name).components().collect::<Vec<_>>().as_slice(), [Component::Normal(_)])
        && name.bytes().all(|byte| byte.is_ascii_alphanumeric() || matches!(byte, b'.' | b'-' | b'_')),
        "Invalid recording filename");
    let parts = [".hick-cache", "profiles", id, name];
    #[cfg(unix)]
    let file = {
        use std::{ffi::CString, os::fd::{AsRawFd, FromRawFd}};
        let mut parent = std::fs::File::open(root)?;
        for (index, part) in parts.iter().enumerate() {
            let part = CString::new(*part)?;
            let kind = if index + 1 == parts.len() { libc::O_NONBLOCK } else { libc::O_DIRECTORY };
            let fd = unsafe { libc::openat(parent.as_raw_fd(), part.as_ptr(),
                libc::O_RDONLY | libc::O_CLOEXEC | libc::O_NOFOLLOW | kind) };
            ensure!(fd >= 0, "Cannot open original recording: {}", std::io::Error::last_os_error());
            parent = unsafe { std::fs::File::from_raw_fd(fd) };
        }
        parent
    };
    #[cfg(not(unix))]
    let file = {
        let expected = parts.iter().fold(root.canonicalize()?, |path, part| path.join(part));
        ensure!(expected.canonicalize()? == expected, "Recording path changed");
        std::fs::File::open(expected)?
    };
    ensure!(file.metadata()?.is_file(), "Recording must be a regular file");
    Ok(file)
}

fn copy_recording(file: std::fs::File, limit: u64, mut output: impl std::io::Write) -> Result<(u64, String)> {
    use std::io::Read;
    use sha2::{Digest, Sha256};
    let mut file = file.take(limit);
    let mut count = 0;
    let mut digest = Sha256::new();
    let mut buffer = [0; 64 * 1024];
    loop {
        let length = file.read(&mut buffer)?;
        if length == 0 { break; }
        let bytes = &buffer[..length];
        count += length as u64;
        digest.update(bytes);
        output.write_all(bytes)?;
    }
    Ok((count, hex::encode(digest.finalize())))
}

pub(super) fn record_artifact(root: &Path, id: &str, name: &str) -> Result<RecordingArtifact> {
    let file = open_recording(root, id, name)?;
    let expected = file.metadata()?.len();
    let (bytes, sha256) = copy_recording(file, expected.saturating_add(1), std::io::sink())?;
    ensure!(bytes == expected && bytes > 0, "Original recording is empty or changed during capture");
    Ok(RecordingArtifact { name: name.into(), bytes, sha256 })
}

pub(super) fn verified_recording(root: &Path, id: &str, artifact: &RecordingArtifact) -> Result<std::fs::File> {
    use std::io::{Seek, SeekFrom};
    let file = open_recording(root, id, &artifact.name)?;
    ensure!(file.metadata()?.len() == artifact.bytes, "Original recording changed since capture");
    // Send an unlinked verified copy, so replacement or in-place writes during
    // the download cannot change the bytes sent to the client.
    let mut ready = tempfile::tempfile()?;
    let (bytes, sha256) = copy_recording(file, artifact.bytes.saturating_add(1), &mut ready)?;
    ensure!(bytes == artifact.bytes && sha256 == artifact.sha256, "Original recording changed since capture");
    ready.seek(SeekFrom::Start(0))?;
    Ok(ready)
}

pub(super) fn source_state(root: &Path, run: &Record) -> &'static str {
    if run.identity.source_hashes.is_empty() {
        return "unknown";
    }
    if run.source_changed
        || run.identity.source_hashes.iter().any(|(path, hash)| {
            resolve::saved_file_digest(root, path).as_ref() != Some(hash)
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
    if full && let Some(report) = &mut record.report && report.format != "dotnet-heapstat" {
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
    record.source_changed = !matches!(record.mode.as_str(), "process-profile" | "endpoint-profile") && (|| -> Result<bool> {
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
