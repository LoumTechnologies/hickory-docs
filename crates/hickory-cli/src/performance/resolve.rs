use super::*;
use sha2::{Digest, Sha256};
fn hash(bytes: &[u8]) -> String {
    format!("{:x}", Sha256::digest(bytes))
}
fn candidates(root: &Path, scope: &str, file: &str) -> Vec<PathBuf> {
    let path = if let Ok(url) = reqwest::Url::parse(file) {
        if url.scheme() == "file" {
            url.to_file_path().ok()
        } else if ["http", "https"].contains(&url.scheme()) {
            Some(PathBuf::from(url.path().trim_start_matches('/')))
        } else {
            None
        }
    } else {
        Some(PathBuf::from(file))
    };
    let Some(path) = path else { return vec![] };
    let list = if path.is_absolute() {
        vec![path]
    } else {
        vec![root.join(&path), root.join(scope).join(&path)]
    };
    list.into_iter()
        .filter_map(|p| p.canonicalize().ok())
        .filter(|p| p.starts_with(root))
        .collect::<std::collections::BTreeSet<_>>()
        .into_iter()
        .collect()
}
fn matched(root: &Path, identity: &Identity, file: &str, content: Option<&str>) -> Option<String> {
    let paths: Vec<_> = candidates(root, &identity.scope, file)
        .into_iter()
        .filter_map(|p| {
            let rel = relative(root, &p);
            let expected = identity.source_hashes.get(&rel)?;
            let bytes = std::fs::read(p).ok()?;
            if hash(&bytes) != *expected || content.is_some_and(|c| c.as_bytes() != bytes) {
                return None;
            }
            Some(rel)
        })
        .collect();
    (paths.len() == 1).then(|| paths[0].clone())
}
fn mapped_frame(
    root: &Path,
    identity: &Identity,
    frame: &Frame,
    map: &sourcemap::SourceMap,
    base: &reqwest::Url,
) -> Option<Frame> {
    let token = map.lookup_token(
        frame.line?.checked_sub(1)?,
        frame.column.unwrap_or(1).saturating_sub(1),
    )?;
    let source = token.get_source()?;
    let content = map.get_source_contents(token.get_src_id())?;
    let source_url = base.join(source).ok().map(|url| url.to_string());
    let path = source_url
        .as_deref()
        .and_then(|url| matched(root, identity, url, Some(content)))
        .or_else(|| matched(root, identity, source, Some(content)))?;
    let mut mapped = frame.clone();
    mapped.file = Some(path);
    mapped.line = token.get_src_line().checked_add(1);
    mapped.column = token.get_src_col().checked_add(1);
    Some(mapped)
}

fn browser_frame(
    root: &Path,
    identity: &Identity,
    frame: &Frame,
    script: &browser::Script,
) -> Option<Frame> {
    if let Some(map) = &script.map {
        let map = sourcemap::SourceMap::from_slice(&serde_json::to_vec(map).ok()?).ok()?;
        let script_url = reqwest::Url::parse(&script.url).ok()?;
        let base = match script.map_url.as_deref() {
            Some(map_url) if !map_url.starts_with("data:") => script_url.join(map_url).ok()?,
            _ => script_url,
        };
        return mapped_frame(root, identity, frame, &map, &base);
    }
    let path = matched(root, identity, &script.url, Some(script.source.as_deref()?))?;
    let mut mapped = frame.clone();
    mapped.file = Some(path);
    Some(mapped)
}
const SAVED_MAP_LIMIT: u64 = 8 * 1024 * 1024;

fn saved_bytes(root: &Path, relative_path: &str) -> Option<Vec<u8>> {
    use std::io::Read;
    let canonical = safe_path(root, relative_path).ok()?;
    if !canonical.is_file() { return None; }
    let mut bytes = Vec::new();
    std::fs::File::open(canonical).ok()?.take(SAVED_MAP_LIMIT + 1).read_to_end(&mut bytes).ok()?;
    (bytes.len() as u64 <= SAVED_MAP_LIMIT).then_some(bytes)
}

pub(super) fn saved_file_digest(root: &Path, relative_path: &str) -> Option<String> {
    let canonical = safe_path(root, relative_path).ok()?;
    if !canonical.is_file() { return None; }
    let mut file = std::fs::File::open(canonical).ok()?;
    let mut digest = Sha256::new();
    std::io::copy(&mut file, &mut digest).ok()?;
    Some(format!("{:x}", digest.finalize()))
}

fn captured_bytes(root: &Path, identity: &Identity, path: &Path) -> Option<Vec<u8>> {
    if !path.starts_with(root) { return None; }
    let relative_path = relative(root, path);
    let expected = identity.source_hashes.get(&relative_path)?;
    let bytes = saved_bytes(root, &relative_path)?;
    (hash(&bytes) == *expected).then_some(bytes)
}

fn source_map_reference(source: &str) -> Option<&str> {
    source.lines().rev()
        .find_map(|line| line.trim().strip_prefix("//# sourceMappingURL="))
        .map(str::trim)
}

fn add_snapshot_path(run: &mut Record, path: String, digest: String) -> bool {
    if let Some(existing) = run.identity.source_hashes.get(&path) {
        return *existing == digest;
    }
    run.additional_source_paths.push(path.clone());
    run.identity.source_hashes.insert(path, digest);
    true
}

pub(super) fn capture_saved_entry(
    root: &Path, run: &mut Record, package: &Path, entry: &Path, reads_source_map: bool,
) -> Result<()> {
    let relative_entry = relative(root, entry);
    let digest = saved_file_digest(root, &relative_entry).context("Cannot fingerprint the saved profiling entry")?;
    ensure!(add_snapshot_path(run, relative_entry.clone(), digest), "Saved profiling entry changed during launch preparation");
    if !reads_source_map { return Ok(()); }
    let Some(bytes) = saved_bytes(root, &relative_entry) else { return Ok(()) };
    let Some(path) = (|| {
        let reference = source_map_reference(std::str::from_utf8(&bytes).ok()?)?;
        reqwest::Url::from_file_path(entry).ok()?.join(reference).ok()?
            .to_file_path().ok()?.canonicalize().ok()
    })() else { return Ok(()) };
    if !path.starts_with(package) || path.extension().and_then(|ext| ext.to_str()) != Some("map") {
        return Ok(());
    }
    let relative_map = relative(root, &path);
    if let Some(bytes) = saved_bytes(root, &relative_map) {
        add_snapshot_path(run, relative_map, hash(&bytes));
    }
    Ok(())
}

fn saved_entry_map(root: &Path, identity: &Identity, entry: &Path) -> Option<(sourcemap::SourceMap, reqwest::Url)> {
    use base64::Engine;
    let source = String::from_utf8(captured_bytes(root, identity, entry)?).ok()?;
    let reference = source_map_reference(&source)?;
    let script_url = reqwest::Url::from_file_path(entry).ok()?;
    let (raw, base) = if reference.starts_with("data:") {
        let (metadata, encoded) = reference.split_once(',')?;
        if !metadata.ends_with(";base64") || encoded.len() as u64 > SAVED_MAP_LIMIT { return None; }
        (base64::engine::general_purpose::STANDARD.decode(encoded).ok()?, script_url)
    } else {
        let url = script_url.join(reference).ok()?;
        let path = url.to_file_path().ok()?.canonicalize().ok()?;
        (captured_bytes(root, identity, &path)?, url)
    };
    let map = sourcemap::SourceMap::from_slice(&raw).ok()?;
    Some((map, base))
}

fn frame_key(frame: &Frame) -> Option<String> {
    Some(hash(&serde_json::to_vec(frame).ok()?))
}

fn remember_frame_source(
    sources: &mut BTreeMap<String, hick_profile::CallSource>,
    recorded: &Frame,
    resolved: &Frame,
) {
    if (recorded.file == resolved.file && recorded.line == resolved.line) || sources.len() >= 20_000 {
        return;
    }
    if let (Some(key), Some(path), Some(line)) = (frame_key(recorded), &resolved.file, resolved.line) {
        sources.insert(key, hick_profile::CallSource { path: path.clone(), line });
    }
}

pub(super) fn bind_tree_sources(
    run: &Record, scope: &hick_profile::Thread, tree: &mut hick_profile::CallTree,
) {
    if run.source_changed { return; }
    let unchanged: std::collections::BTreeSet<_> = scope.rows.iter().map(|row| &row.frame).collect();
    tree.bind_sources(|frame| {
        let source = match frame_key(frame).and_then(|key| run.frame_sources.get(&key)) {
            Some(source) => source.clone(),
            None if unchanged.contains(frame) => hick_profile::CallSource {
                path: frame.file.clone()?, line: frame.line?,
            },
            None => return None,
        };
        let target = run.mappings.get(&source.path).and_then(|lines| lines.get(&source.line));
        let (path, line) = if let Some(target) = target {
            (target["path"].as_str()?, u32::try_from(target["line"].as_u64()?).ok()?)
        } else {
            (source.path.as_str(), source.line)
        };
        (line > 0 && run.sources.contains_key(path) && run.identity.source_hashes.contains_key(path))
            .then(|| hick_profile::CallSource { path: path.into(), line })
    });
}

pub(super) fn map_saved_entry(root: &Path, run: &mut Record, entry: &Path) {
    let Some((map, base)) = saved_entry_map(root, &run.identity, entry) else { return };
    let Some(report) = &mut run.report else { return };
    for row in report.threads.iter_mut().flat_map(|thread| &mut thread.rows) {
        let Some(file) = &row.frame.file else { continue };
        let paths = candidates(root, &run.identity.scope, file);
        if paths.len() == 1 && paths[0] == entry
            && let Some(frame) = mapped_frame(root, &run.identity, &row.frame, &map, &base)
        {
            remember_frame_source(&mut run.frame_sources, &row.frame, &frame);
            row.frame = frame;
        }
    }
}

pub(super) fn bind(
    root: &Path,
    run: &mut Record,
    scripts: Option<&BTreeMap<String, browser::Script>>,
) -> Result<()> {
    let mut locations = BTreeMap::<String, Vec<u32>>::new();
    if let Some(report) = &mut run.report {
        for thread in &mut report.threads {
            for row in &mut thread.rows {
                let resolved = if let Some(scripts) = scripts {
                    row.frame
                        .script_id
                        .as_ref()
                        .and_then(|id| scripts.get(id))
                        .and_then(|script| browser_frame(root, &run.identity, &row.frame, script))
                } else {
                    row.frame
                        .file
                        .as_deref()
                        .and_then(|p| matched(root, &run.identity, p, None))
                        .map(|path| {
                            let mut f = row.frame.clone();
                            f.file = Some(path);
                            f
                        })
                };
                if let Some(frame) = resolved {
                    remember_frame_source(&mut run.frame_sources, &row.frame, &frame);
                    row.frame = frame;
                }
                if let (Some(file), Some(line)) = (&row.frame.file, row.frame.line)
                    && run.identity.source_hashes.contains_key(file)
                    && matched(root, &run.identity, file, None).as_ref() == Some(file)
                {
                    locations.entry(file.clone()).or_default().push(line);
                }
            }
            thread
                .rows
                .sort_by(|a, b| b.self_weight.total_cmp(&a.self_weight));
        }
    }
    run.mappings = crate::source_mapping::capture(root, &run.identity.source_hashes, &locations)?;
    let paths: std::collections::BTreeSet<_> = locations
        .keys()
        .cloned()
        .chain(run.mappings.values().flat_map(|m| {
            m.values()
                .filter_map(|v| v["path"].as_str().map(str::to_string))
        }))
        .collect();
    for file in paths {
        let source = std::fs::read_to_string(safe_path(root, &file)?)?;
        if run.identity.source_hashes.get(&file) == Some(&hash(source.as_bytes())) {
            run.sources.insert(file, source);
        }
    }
    Ok(())
}
pub(super) fn python(
    root: &Path,
    path: &Path,
    record: &mut Record,
    run: &hick_observe::Run,
) -> Result<()> {
    if let Some(captured) = run.sources.first() {
        record
            .identity
            .source_hashes
            .insert(relative(root, path), captured.revision.clone());
    }
    let mut functions = BTreeMap::<(String, u32, String), Value>::new();
    let mut elapsed = 0f64;
    for event in &run.events {
        if let hick_observe::Observation::Profile {
            metric,
            value,
            function: Some(function),
            interval,
            ..
        } = &event.observation
        {
            elapsed = elapsed.max(interval.end.value - interval.start.value);
            let (file, line) = if let Some(location) = &event.emission {
                let source = run.sources.iter().find(|s| s.id == location.source);
                let offset = location.bytes.as_ref().map(|b| b.start);
                match (source, offset) {
                    (Some(s), Some(offset)) => (
                        relative(root, path),
                        s.bytes[..offset].iter().filter(|b| **b == b'\n').count() as u32 + 1,
                    ),
                    _ => (function.file.clone(), function.line),
                }
            } else {
                (function.file.clone(), function.line)
            };
            let key = (file.clone(), line, function.name.clone());
            let row=functions.entry(key).or_insert_with(||json!({"name":function.name,"file":file,"line":line,"total_calls":function.total_calls,"primitive_calls":function.primitive_calls,"self_seconds":0.,"cumulative_seconds":0.}));
            row[metric] = json!(value);
        }
    }
    let raw=json!({"elapsed_seconds":elapsed,"scope":"main-thread cProfile","functions":functions.into_values().collect::<Vec<_>>()}).to_string();
    record.report = Some(hick_profile::parse("cprofile-json", &raw)?);
    let detail: Value = run
        .detail
        .as_deref()
        .and_then(|s| serde_json::from_str(s).ok())
        .unwrap_or(Value::Null);
    record.identity.collector = "cpython-cprofile-v1".into();
    record.identity.version = detail["provider_version"]
        .as_str()
        .unwrap_or("unknown")
        .into();
    record.identity.configuration =
        "confined saved Python; main-thread cProfile; output hooks active".into();
    record.environment =
        json!({"runtime_run":run.id,"provider":detail,"missing_artifacts":run.missing_artifacts});
    record.status = match run.status {
        hick_observe::Status::Completed => "completed",
        _ => "partial",
    }
    .into();
    record.source_changed = snapshot(root)? != record.identity.source_hashes;
    bind(root, record, None)?;
    Ok(())
}
