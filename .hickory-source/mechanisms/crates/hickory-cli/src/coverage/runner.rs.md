<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/coverage/runner.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-6da46651825b"></a>
## `crates/hickory-cli/src/coverage/runner.rs`

<a id="f-6da46651825b-Sessions"></a>
### `Sessions`

The runner opens the original working directory before admission and executes each collector stage from that held directory. Root replacement retires new stages and source mappings, but bounded in-process reservations retain the terminal process output and parsed results even when persistence refuses its original bucket.

<storycode:copy id="f-6da46651825b-Sessions">
use super::*;
use futures::{SinkExt, StreamExt};
use std::{
    collections::HashMap,
    sync::{Mutex, OnceLock},
    time::Duration,
};
use tokio::{io::AsyncReadExt, sync::oneshot};

// Reserve retained-result capacity before a process starts. Completed outcomes are
// never evicted merely because their original source directory disappeared.
struct Retained { scope: std::sync::Arc<crate::serve::resource_inputs::RootIdentity>, record:Record }
fn outcomes()->&'static Mutex<HashMap<String,Retained>> {static VALUES:OnceLock<Mutex<HashMap<String,Retained>>>=OnceLock::new();VALUES.get_or_init(||Mutex::new(HashMap::new()))}
fn reserve(root:&Path,record:&Record,scope:std::sync::Arc<crate::serve::resource_inputs::RootIdentity>)->Result<()> {
 let mut values=outcomes().lock().unwrap();ensure!(values.len()<128,"Retained collector capacity reached; restart after exporting retained results before starting another run");
 values.insert(key(root,&record.id),Retained{scope,record:record.clone()});Ok(())
}
fn retain(root:&Path,record:&Record){if let Some(value)=outcomes().lock().unwrap().get_mut(&key(root,&record.id)){value.record=record.clone();}}
pub(super) fn owns_outcome(root:&Path,scope:&crate::serve::resource_inputs::RootIdentity,id:&str)->bool{outcomes().lock().unwrap().get(&key(root,id)).is_some_and(|value|scope.same_physical_binding(&value.scope))}
pub(super) fn retained_records(root:&Path)->Vec<Record>{let prefix=format!("{}:",root.display());outcomes().lock().unwrap().iter().filter(|(key,_)|key.starts_with(&prefix)).map(|(_,value)|value.record.clone()).collect()}
pub(super) fn retained(root:&Path,id:&str)->Option<Record>{outcomes().lock().unwrap().get(&key(root,id)).map(|value|value.record.clone())}
pub(super) fn original_outcomes(root:&Path,scope:&crate::serve::resource_inputs::RootIdentity,id:Option<&str>)->Value{
 let values=outcomes().lock().unwrap();let mut records:Vec<_>=values.values().filter(|value|scope.same_physical_binding(&value.scope)&&id.is_none_or(|id|value.record.id==id)).map(|value|{let mut record=value.record.clone();record.source_changed_during_run=true;record.mappings.clear();let mut value=json!(record);value["source_state"]=json!("historical");value["storage_state"]=json!("retained-in-original-process");value["authority"]=json!("historical-unverified");value}).collect();
 records.sort_by_key(|record|std::cmp::Reverse(record["started_ms"].as_u64().unwrap_or_default()));
 if id.is_some(){records.into_iter().next().unwrap_or(json!({"error":"Original collector result is unavailable in this process"}))}else{json!({"total":records.len(),"runs":records,"limit":128,"source_state":"historical","authority":"historical-unverified","root":root})}
}
type Sessions = Mutex<HashMap<String, Option<oneshot::Sender<()>>>>;
</storycode:copy>
<a id="f-6da46651825b-sessions"></a>
### `sessions`

<storycode:copy id="f-6da46651825b-sessions">
fn sessions() -> &'static Sessions {
    static SESSIONS: OnceLock<Sessions> = OnceLock::new();
    SESSIONS.get_or_init(|| Mutex::new(HashMap::new()))
}
</storycode:copy>
<a id="f-6da46651825b-key"></a>
### `key`

<storycode:copy id="f-6da46651825b-key">
fn key(root: &Path, id: &str) -> String {
    format!("{}:{id}", root.display())
}
</storycode:copy>
<a id="f-6da46651825b-active"></a>
### `active`

<storycode:copy id="f-6da46651825b-active">
pub(super) fn active(root: &Path, id: &str) -> bool {
    sessions().lock().unwrap().contains_key(&key(root, id))
}
</storycode:copy>
<a id="f-6da46651825b-stop"></a>
### `stop`

<storycode:copy id="f-6da46651825b-stop">
pub(super) fn stop(root: &Path, id: &str) -> bool {
    sessions()
        .lock()
        .unwrap()
        .get_mut(&key(root, id))
        .and_then(Option::take)
        .is_some_and(|s| s.send(()).is_ok())
}
</storycode:copy>
<a id="f-6da46651825b-Output"></a>
### `Output`

<storycode:copy id="f-6da46651825b-Output">
pub(crate) struct Output {
    pub code: Option<i32>,
    pub stop_requested: bool,
    pub text: String,
    pub report_stdout: Option<String>,
}
</storycode:copy>
<a id="f-6da46651825b-read"></a>
### `read`

<storycode:copy id="f-6da46651825b-read">
async fn read(mut pipe: impl tokio::io::AsyncRead + Unpin, report: bool) -> Result<String> {
    let limit = if report { 32 * 1024 * 1024 } else { 2 * 1024 * 1024 };
    let mut bytes = Vec::new();
    let mut chunk = [0u8; 8192];
    let mut truncated = false;
    loop {
        let n = pipe.read(&mut chunk).await?;
        if n == 0 {
            break;
        }
        if !truncated && bytes.len() + n <= limit {
            bytes.extend_from_slice(&chunk[..n]);
        } else {
            truncated = true;
        }
    }
    if report {
        ensure!(!truncated, "Exported profile exceeds 32 MiB");
        return String::from_utf8(bytes).context("Profile exporter stdout must be UTF-8");
    }
    let mut text = String::from_utf8_lossy(&bytes).into_owned();
    if truncated {
        text.push_str("\n[output truncated at 2 MiB]\n");
    }
    Ok(text)
}
</storycode:copy>
<a id="f-6da46651825b-execute"></a>
### `execute`

Treat exporter stdout as the report and keep stderr as diagnostic output.
Apply the report's byte limit while reading, so oversized JSON fails instead
of parsing a truncated prefix and diagnostics cannot corrupt the report.

Keep the stop request separate from the exit code. A collector can handle
an interrupt, export its evidence, and exit successfully even though the
workload stopped early.

<storycode:copy id="f-6da46651825b-execute">
pub(crate) async fn execute(
    argv: &[String],
    cwd: &Path,
    stop: Option<oneshot::Receiver<()>>,
) -> Result<Output> {
    execute_held(argv,cwd,stop,None,None).await
}
pub(crate) async fn execute_collector_first(
    argv: &[String], cwd: &Path, stop: oneshot::Receiver<()>,
) -> Result<Output> {
    let mut stop = stop;
    execute_process(argv, cwd, Some(&mut stop), None, None, true, false, None).await
}

pub(super) async fn execute_held(argv:&[String],cwd:&Path,stop:Option<oneshot::Receiver<()>>,held:Option<&std::fs::File>,artifacts:Option<&Path>)->Result<Output>{
    let mut stop = stop;
    execute_process(argv, cwd, stop.as_mut(), held, artifacts, false, false, None).await
}

pub(crate) async fn execute_report_export(argv: &[String], cwd: &Path) -> Result<Output> {
    execute_report_held(argv, cwd, None, None).await
}

pub(super) async fn execute_report_held(
    argv: &[String], cwd: &Path, held: Option<&std::fs::File>, artifacts: Option<&Path>,
) -> Result<Output> {
    execute_process(argv, cwd, None, held, artifacts, false, true, None).await
}

pub(super) async fn execute_held_with_go_scope(
    argv: &[String], cwd: &Path, stop: Option<oneshot::Receiver<()>>,
    held: &std::fs::File, artifacts: Option<&Path>, scope: Option<&commands::GoCoverageScope<'_>>,
) -> Result<Output> {
    let mut stop = stop;
    execute_process(argv, cwd, stop.as_mut(), Some(held), artifacts, false, false, scope.map(|scope| scope.workfile)).await
}

async fn execute_process(
    argv: &[String], cwd: &Path, stop: Option<&mut oneshot::Receiver<()>>,
    held: Option<&std::fs::File>, artifacts: Option<&Path>, interrupt_collector_first: bool, report_stdout: bool,
    go_workfile: Option<&str>,
) -> Result<Output> {
    ensure!(!argv.is_empty(), "Empty collector command");
    let mut cmd = tokio::process::Command::new(&argv[0]);
    if let Some(workfile) = go_workfile { cmd.env("GOWORK", workfile); }
    if artifacts.is_some()&&Path::new(&argv[0]).file_name().is_some_and(|name|name=="dotnet"){cmd.env("DOTNET_CLI_UI_LANGUAGE","en-US");}
    cmd.args(&argv[1..])
        .current_dir(cwd)
        .stdin(std::process::Stdio::null())
        .stdout(std::process::Stdio::piped())
        .stderr(std::process::Stdio::piped())
        .kill_on_drop(true);
    if let Some(artifacts)=artifacts { cmd.env("HICKORY_COLLECTOR_ARTIFACTS",artifacts).env("COVERAGE_FILE",artifacts.join("coverage-data")).env("PYTHONDONTWRITEBYTECODE","1"); }
    #[cfg(unix)] {
        use std::os::fd::AsRawFd;
        cmd.process_group(0);
        if let Some(held)=held { let fd=held.as_raw_fd(); unsafe {cmd.pre_exec(move || {if libc::fchdir(fd)==0 {Ok(())}else{Err(std::io::Error::last_os_error())}});} }
    }
    #[cfg(not(unix))] ensure!(held.is_none(),"Held-directory collector execution is unavailable on this host");
    let mut child = cmd.spawn().with_context(|| {
        format!(
            "Cannot start {}. Install the project collector/toolchain",
            argv[0]
        )
    })?;
    let pid = child.id();
    let stdout = tokio::spawn(read(child.stdout.take().unwrap(), report_stdout));
    let stderr = tokio::spawn(read(child.stderr.take().unwrap(), false));
    let stopped = async {
        match stop {
            Some(receiver) => receiver.await.is_ok(),
            None => std::future::pending::<bool>().await,
        }
    };
    let (status, stop_requested) = tokio::select! {
        status=child.wait()=>(status?, false),
        requested=stopped=>{
            #[cfg(unix)]
            if let Some(pid) = pid {
                let target = if interrupt_collector_first { pid as i32 } else { -(pid as i32) };
                unsafe { libc::kill(target, libc::SIGINT); }
            }
            #[cfg(not(unix))] { let _ = interrupt_collector_first; child.start_kill()?; }
            let status = match tokio::time::timeout(Duration::from_secs(15),child.wait()).await {Ok(s)=>s?,Err(_)=>{
                #[cfg(unix)] if let Some(pid)=pid {unsafe{libc::kill(-(pid as i32),libc::SIGKILL);}}
                child.kill().await?; child.wait().await?
            }};
            #[cfg(unix)]
            if requested && let Some(pid) = pid {
                // The collector has exited. Reap remaining descendants before
                // reading its output pipes or admitting a replacement run.
                unsafe { libc::kill(-(pid as i32), libc::SIGKILL); }
            }
            (status, requested)
        },
        _=tokio::time::sleep(Duration::from_secs(3600))=>{
            #[cfg(unix)] if let Some(pid)=pid {unsafe{libc::kill(-(pid as i32),libc::SIGKILL);}}
            child.kill().await?;
            (child.wait().await?, false)
        }
    };
    // Descendant pipes must not hold the API indefinitely after the runner exits.
    let (stdout, stderr) = tokio::time::timeout(Duration::from_secs(5), async {
        Ok::<_, anyhow::Error>((stdout.await??, stderr.await??))
    })
    .await
    .context("Collector descendants retained output pipes")??;
    let (text, report_stdout) = if report_stdout {
        (stderr, Some(stdout))
    } else {
        (format!("{stdout}\n{stderr}"), None)
    };
    Ok(Output {
        code: status.code(),
        stop_requested,
        text,
        report_stdout,
    })
}
</storycode:copy>
<a id="f-6da46651825b-start"></a>
### `start`

<storycode:copy id="f-6da46651825b-start">
pub(super) fn start(
    root: PathBuf,
    project: PathBuf,
    mut record: Record,
    plan: commands::Plan,
) -> Result<()> {
    let scope=std::sync::Arc::new(crate::serve::resource_inputs::RootIdentity::bind(&root));
    scope.check(&root).map_err(anyhow::Error::msg)?;
    let held=std::fs::File::open(&project)?;
    ensure!(same_file::Handle::from_file(held.try_clone()?)?==same_file::Handle::from_path(&project)?,"Collector directory changed");
    scope.check(&root).map_err(anyhow::Error::msg)?;
    ensure!(record.workspace_id==crate::serve::resource_inputs::RootIdentity::fingerprint(&root).ok(),"Collector workspace changed before process admission");
    reserve(&root,&record,scope.clone())?;
    let (sender, stop) = oneshot::channel();
    sessions()
        .lock()
        .unwrap()
        .insert(key(&root, &record.id), Some(sender));
    tokio::spawn(async move {
        let result = collect(&root, &project, &mut record, plan, stop, &scope, &held).await;
        if let Err(e) = result {
            record.error = Some(format!("{e:#}"));
            record.status = "unavailable".into();
        }
        if scope.check(&root).is_ok() { if let Ok(saved) = store::load(&root, &record.id) {
            record.checkpoints = saved.checkpoints;
        }}
        record.source_changed_during_run = if scope.check(&root).is_err() {true} else {snapshot(&root)
            .map(|s| s != record.identity.source_hashes)
            .unwrap_or(true)};
        retain(&root,&record);
        if let Err(e) = scope.check(&root).map_err(anyhow::Error::msg).and_then(|_|store::save(&root, &record)) {
            let notice=format!("Original collector outcome is retained in this process; durable storage unavailable: {e:#}");
            record.error=Some(match record.error.take(){Some(error)=>format!("{error}\n{notice}"),None=>notice});
            retain(&root,&record);
            log::error!("Saving coverage {}: {e}", record.id);
        }
        sessions().lock().unwrap().remove(&key(&root, &record.id));
    });
    Ok(())
}

#[cfg(test)]mod retained_selection_tests{
 use super::*;
 #[test]fn visible_terminal_outcome_remains_selectable_before_durable_save_finishes(){let temp=tempfile::tempdir().unwrap();let root=temp.path().canonicalize().unwrap();std::fs::write(root.join("app.py"),"assert False\n").unwrap();let running=store::new_record(&root,&root,&Request{language:"python".into(),action:"run".into(),..Default::default()}).unwrap();store::save(&root,&running).unwrap();let scope=std::sync::Arc::new(crate::serve::resource_inputs::RootIdentity::bind(&root));reserve(&root,&running,scope).unwrap();let mut terminal=running.clone();terminal.status="failed".into();terminal.tests=serde_json::from_value(json!([{"id":"app.py::failed","status":"failed","output":"assertion failed","path":"app.py","line":1,"labels":[]}])).unwrap();retain(&root,&terminal);assert_eq!(store::load(&root,&running.id).unwrap().status,"running");assert_eq!(store::view(&root,&running.id).unwrap()["status"],"failed");let selected=store::selected(&root,&running.id).unwrap();assert_eq!(selected.status,"failed");assert_eq!(selected.tests.len(),1);assert_eq!(selected.tests[0].id,"app.py::failed");assert_eq!(selected.workspace_id,running.workspace_id);}
}
</storycode:copy>
<a id="f-6da46651825b-collect"></a>
### `collect`

A VSTest stack frame only becomes navigable when its resolved workspace path
was captured by the run. External or uncaptured frames remain in the
diagnostic output. The same mapping pass handles test and coverage locations.

<storycode:copy id="f-6da46651825b-collect">
pub(super) async fn go_test_metadata(project: &Path, held: &std::fs::File, artifacts: Option<&Path>, scope: Option<&commands::GoCoverageScope<'_>>) -> Option<String> {
    let argv = commands::go_test_files(scope);
    tokio::time::timeout(Duration::from_secs(5), execute_held_with_go_scope(&argv, project, None, held, artifacts, scope))
        .await.ok().and_then(Result::ok).filter(|output| output.code == Some(0)).map(|output| output.text)
}

// Keep the established MSTest name path when every result has a distinct
// replayable method. Otherwise, promote a full suite only after its TRX GUIDs
// agree with a current structured runner roster.
async fn resolve_mtp_suite_cases(
    root: &Path, project: &Path, scope: &crate::serve::resource_inputs::RootIdentity,
    record: &Record, documents: &[String], observed: &[TestResult],
) -> Result<Option<Vec<TestResult>>> {
    let names = observed.iter().filter_map(exact::mtp_filter_name).collect::<std::collections::BTreeSet<_>>();
    if names.len() == observed.len() {
        return Ok(None);
    }
    scope.check(root).map_err(anyhow::Error::msg)?;
    if snapshot(root)? != record.identity.source_hashes {
        return Ok(None);
    }
    let mut native = Vec::new();
    for raw in documents {
        native.extend(results::parse_mtp(raw, &record.output, &record.metadata, project, true)?);
    }
    let ids = native.iter().map(|case| case.id.as_str()).collect::<std::collections::BTreeSet<_>>();
    if ids.len() != native.len() || native.len() != observed.len() {
        return Ok(None);
    }
    let listing = discovery::inspect(root, project, &record.language, record.manifest.as_deref(), true).await?;
    scope.check(root).map_err(anyhow::Error::msg)?;
    if listing["case_selection"] != "mtp-uid" || listing["source_state"] != "current"
        || listing["workspace_id"].as_str() != record.workspace_id.as_deref()
        || serde_json::from_value::<BTreeMap<String, String>>(listing["source_hashes"].clone())? != record.identity.source_hashes
    {
        return Ok(None);
    }
    let roster = serde_json::from_value::<Vec<TestResult>>(listing["tests"].clone())?
        .into_iter().map(|case| (case.id.clone(), case)).collect::<BTreeMap<_, _>>();
    if ids.len() != roster.len() || !ids.iter().all(|id| roster.contains_key(*id)) {
        return Ok(None);
    }

    discovery::source_paths(root, project, &mut native);
    for (case, previous) in native.iter_mut().zip(observed) {
        case.labels = previous.labels.clone();
        case.failure_location = previous.failure_location.clone();
        let selected = &roster[&case.id];
        if (selected.path.is_some() && selected.line.is_some())
            || !case.path.as_ref().is_some_and(|path| record.identity.source_hashes.contains_key(path))
            || case.line.is_none()
        {
            case.path = selected.path.clone();
            case.line = selected.line;
        }
    }
    Ok(Some(native))
}

fn go_supports_fullpath(version: &str) -> bool {
    version.split_whitespace().any(|word| {
        let Some(release) = word.strip_prefix("go") else { return false; };
        let mut parts = release.split(|ch: char| !ch.is_ascii_digit());
        match (parts.next().and_then(|part| part.parse::<u32>().ok()),
               parts.next().and_then(|part| part.parse::<u32>().ok())) {
            (Some(major), Some(minor)) => (major, minor) >= (1, 21),
            _ => false,
        }
    })
}

async fn collect(
    root: &Path,
    project: &Path,
    record: &mut Record,
    mut plan: commands::Plan,
    mut stop: oneshot::Receiver<()>,
    scope:&crate::serve::resource_inputs::RootIdentity,
    held:&std::fs::File,
) -> Result<()> {
    if let Some(artifacts)=&plan.artifacts{artifacts.check()?;}
    let artifact_path=plan.artifacts.as_ref().map(|dir|dir.path());
    scope.check(root).map_err(anyhow::Error::msg)?;
    let go_native = record.manifest.as_deref().filter(|_| record.language == "go")
        .map(|manifest| validate_coverage_manifest(root, manifest, &record.identity.source_hashes)).transpose()?;
    let go_scope = go_native.as_ref().map(|(inventory, native)| {
        commands::GoCoverageScope::checked(root, project, inventory, native, &record.identity.source_hashes)
    }).transpose()?;
    if !plan.version.is_empty() {
        scope.check(root).map_err(anyhow::Error::msg)?;
        let version = execute_process(&plan.version, project,
            (record.mode == "automated").then_some(&mut stop), Some(held), artifact_path, false, false,
            go_scope.as_ref().map(|scope| scope.workfile)).await?;
        if version.stop_requested {
            record.output = version.text;
            record.status = "stopped".into();
            return Ok(());
        }
        ensure!(
            version.code == Some(0),
            "Collector version unavailable: {}",
            version.text
        );
        record.identity.version = version.text.trim().into();
        if record.identity.collector == "go-coverprofile" && go_supports_fullpath(&record.identity.version) {
            if plan.go_replay.is_empty() {
                plan.argv.insert(2, "-fullpath".into());
            } else {
                for step in &mut plan.go_replay {
                    step.argv.push("-test.fullpath".into());
                }
                plan.argv = plan.go_replay[0].argv.clone();
            }
            record.argv = plan.argv.clone();
        }
        scope.check(root).map_err(anyhow::Error::msg)?;
        store::save(root, record)?;
    }
    scope.check(root).map_err(anyhow::Error::msg)?;
    // File links are optional evidence. Metadata lookup must not hold up
    // the test runner if the package listing is unavailable.
    let go_files = if record.mode == "automated" && record.language == "go" {
        go_test_metadata(project, held, artifact_path, go_scope.as_ref()).await
    } else {
        None
    };
    scope.check(root).map_err(anyhow::Error::msg)?;
    if record.mode == "automated" {
        if stop.try_recv().is_ok() {
            record.status = "stopped".into();
            return Ok(());
        }
        ensure!(snapshot(root)? == record.identity.source_hashes,
            "Saved source changed before collector execution; refresh and retry");
    }
    if let Some(artifacts) = &plan.artifacts { artifacts.check()?; }
    let output = if plan.go_replay.is_empty() {
        execute_held_with_go_scope(&plan.argv, project, Some(stop), held, artifact_path, go_scope.as_ref()).await?
    } else {
        // Each test binary runs from the original package so relative fixtures and
        // package-local setup behave as in the first run.
        let mut combined = Output { code: Some(0), stop_requested: false, text: String::new(), report_stdout: None };
        let mut stop = stop;
        for step in &plan.go_replay {
            scope.check(root).map_err(anyhow::Error::msg)?;
            ensure!(snapshot(root)? == record.identity.source_hashes, "Saved source changed between Go package replays");
            ensure!(same_file::Handle::from_file(step.held.try_clone()?)? == same_file::Handle::from_path(&step.cwd)?,
                "Go replay package directory changed");
            if let Some(artifacts) = &plan.artifacts { artifacts.check()?; }
            if stop.try_recv().is_ok() {
                combined.stop_requested = true;
                combined.code = None;
                break;
            }
            let next = execute_process(&step.argv, &step.cwd, Some(&mut stop), Some(&step.held), artifact_path,
                false, false, go_scope.as_ref().map(|scope| scope.workfile)).await?;
            ensure!(combined.text.len().saturating_add(next.text.len()) <= 4 * 1024 * 1024,
                "Go package replay output exceeded its limit");
            combined.text.push_str(&next.text);
            if next.code != Some(0) { combined.code = next.code; }
            if next.stop_requested {
                combined.stop_requested = true;
                break;
            }
        }
        combined
    };
    record.output = output.text;
    record.exit_code = output.code;
    if record.mode == "automated" && output.stop_requested {
        // An interrupted collector may leave partial artifacts behind. Preserve
        // its terminal output without interpreting the artifacts as a complete run.
        record.status = "stopped".into();
        return Ok(());
    }
    if !plan.finish.is_empty() {
        scope.check(root).map_err(anyhow::Error::msg)?;
        let output = execute_held(&plan.finish, project, None,Some(held),artifact_path).await?;
        record.output.push_str(&output.text);
        ensure!(output.code == Some(0), "Collector export failed");
    }
    if let Some(artifacts)=&plan.artifacts{artifacts.check()?;}
    let vstest = uses_vstest_coverlet(&record.language) && record.mode == "automated";
    let mtp = record.identity.collector == "mtp-codecoverage";
    let mut trx_results = Vec::new();
    if record.mode == "automated" {
        let raw = if vstest {
            let artifacts = plan.artifacts.as_ref().context("VSTest requires private collector artifacts")?;
            trx_results = read_vstest_results(artifacts, mtp)?;
            String::new()
        } else if let Some(artifacts) = &plan.artifacts {
            artifacts.read(&plan.result, 16 * 1024 * 1024).unwrap_or_default()
        } else {
            std::fs::read_to_string(&plan.result).unwrap_or_default()
        };
        let documents = if vstest { trx_results.iter().map(String::as_str).collect() } else { vec![raw.as_str()] };
        let mut cases = Vec::new();
        for document in documents {
            let result = if mtp {
                let uid_selection = plan.expected_case_ids.as_ref()
                    .is_some_and(|ids| ids.iter().all(|id| id.starts_with("mtp-uid:")));
                results::parse_mtp(document, &record.output, &record.metadata, project, uid_selection)
            } else {
                results::parse(&record.language, document, &record.output, &record.metadata, project)
            };
            match result {
                Ok(tests) => cases.extend(tests),
                Err(error) => record.error = Some(format!("Test result import incomplete: {error:#}")),
            }
        }
        let mut tests = cases;
        discovery::source_paths(root, project, &mut tests);
        if matches!(record.identity.collector.as_str(), "jest" | "vitest") {
            results::bind_js_failure_locations(root, project, &record.identity.source_hashes, &mut tests);
        } else if record.identity.collector == "go-coverprofile" {
            results::bind_go_failure_locations(root, project, &record.identity.source_hashes, &mut tests);
        } else if vstest {
            results::bind_dotnet_failure_locations(root, project, &record.identity.source_hashes, &mut tests);
        } else if record.language == "rust" {
            results::bind_rust_failure_locations(root, project, &record.identity.source_hashes, &mut tests);
        }
        for test in &mut tests {
            test.failure_location = test.failure_location.take()
                .filter(|location| record.identity.source_hashes.contains_key(&location.path));
        }
        if uses_vstest_coverlet(&record.language) || uses_phpunit(&record.language) || uses_minitest_coverage(&record.language) {
            for test in &mut tests {
                if !test.path.as_ref().is_some_and(|path| record.identity.source_hashes.contains_key(path)) {
                    test.path = None;
                    test.line = None;
                }
            }
        }
        if uses_bats_kcov(&record.language) {
            results::bind_bats_declarations(root, &record.identity.source_hashes, &mut tests);
        }
        if let Some(metadata) = &go_files
            && scope.check(root).is_ok()
            && let Err(error) = results::bind_go_declarations(root, project, &record.identity.source_hashes, &record.output, metadata, go_scope.as_ref(), &mut tests)
        {
            tracing::debug!(%error, "Go test declaration links unavailable");
        }
        exact::qualify(&record.identity.collector,&mut tests);
        record.tests = tests;
        if let Some(expected) = &plan.expected_case_ids {
            let actual = record.tests.iter().map(|case| case.id.clone()).collect::<std::collections::BTreeSet<_>>();
            ensure!(actual.len() == record.tests.len() && actual == *expected
                && record.tests.iter().all(|case| matches!(case.status.as_str(), "passed" | "failed" | "skipped")),
                "Exact collector results differ from the selected cases; partial observed results are retained");
            // Preserve the failure location alongside the declaration. A TRX
            // test frame is a fallback when discovery could not locate it.
            for case in &mut record.tests {
                if (vstest || case.path.is_none() || case.line.is_none())
                    && let Some((path, line)) = plan.selected_declarations.get(&case.id)
                {
                    case.path = Some(path.clone());
                    case.line = Some(*line);
                }
            }
        }
        if mtp && plan.expected_case_ids.is_none() && record.error.is_none() {
            match resolve_mtp_suite_cases(root, project, scope, record, &trx_results, &record.tests).await {
                Ok(Some(native)) => record.tests = native,
                Ok(None) => {}
                Err(error) => tracing::debug!(%error, "Microsoft Testing Platform suite case identities unavailable"),
            }
        }
        if plan.exact_results {ensure!(serde_json::from_str::<Value>(&raw).ok().is_some_and(|value|value["hickory_exact_complete"]==true),"Exact failed-only collector did not complete every requested source/name group; partial observed results are retained");}
    }
    let bind_report = |raw: &str| -> Result<Evidence> {
        if scope.check(root).is_err() {
            Ok(Evidence {
                identity: record.identity.clone(), report: parse_collector_report(record, &plan.format, raw)?,
                labels: record.labels.clone(), tests: record.tests.iter().map(|test| test.id.clone()).collect(),
                attribution: "group".into(),
            })
        } else {
            let packages = if let Some(scope) = &go_scope {
                let listing = go_files.as_deref().context("Go package inventory unavailable")?;
                Some(results::GoPackageFiles::selected(listing, &scope.module_dirs)?)
            } else {
                None
            };
            evidence_with_go_packages(root, record, &plan.format, raw, "group", record.labels.clone(), packages.as_ref())
        }
    };
    record.evidence = Some(if vstest {
        ensure!(record.error.is_none(), "VSTest returned incomplete test results");
        let artifacts = plan.artifacts.as_ref().context("VSTest requires private collector artifacts")?;
        let reports = read_vstest_measurements(artifacts, &trx_results, mtp)?;
        let measured = reports.iter().map(|raw| bind_report(raw)).collect::<Result<Vec<_>>>()?;
        merge_vstest_evidence(measured)?
    } else if !plan.go_replay.is_empty() {
        let artifacts = plan.artifacts.as_ref().context("Go replay requires private profiles")?;
        let mut raw = String::from("mode: set\n");
        for step in &plan.go_replay {
            let package = artifacts.read(&step.report, 16 * 1024 * 1024)?;
            let mut rows = package.lines();
            ensure!(rows.next() == Some("mode: set"), "Go replay coverage requires set-mode profiles");
            for row in rows {
                ensure!(raw.len().saturating_add(row.len() + 1) <= 16 * 1024 * 1024,
                    "Combined Go replay coverage exceeds 16 MiB");
                raw.push_str(row);
                raw.push('\n');
            }
        }
        bind_report(&raw)?
    } else {
        let report = if uses_bats_kcov(&record.language) && record.mode == "automated" {
            // Kcov also exposes a convenience symlink for its report. Read the
            // one physical collector report through the held artifact directory.
            let paths = find_reports(&plan.report, "cobertura.xml")?;
            ensure!(paths.len() == 1, "Expected one physical Kcov report, found {}", paths.len());
            paths[0].clone()
        } else {
            plan.report.clone()
        };
        let raw = if let Some(artifacts) = &plan.artifacts {
            artifacts.read(&report, 16 * 1024 * 1024)?
        } else {
            scope.check(root).map_err(anyhow::Error::msg)?;
            let report = safe_path(root, &store::relative(root, &report))?;
            ensure!(std::fs::metadata(&report)?.len() <= 16 * 1024 * 1024, "Coverage report exceeds 16 MiB");
            std::fs::read_to_string(report)?
        };
        bind_report(&raw)?
    });
    if scope.check(root).is_ok() {record.mappings = super::mapping::capture(root, record)?;} else {record.source_changed_during_run=true;record.mappings.clear();}
    record.status = if record.mode == "manual" || (output.code == Some(0) && !record.tests.iter().any(|test| test.status == "failed")) {
        "completed"
    } else {
        "failed"
    }
    .into();
    Ok(())
}
</storycode:copy>
<a id="f-6da46651825b-find_reports"></a>
### `find_reports`

A native single-target Coverlet run can leave both its original GUID attachment and a separate TRX logger deployment copy. Classify only the copy path explicitly declared by that same held TRX result. Original attachments from different targets remain distinct even when their bytes match; no content-hash deduplication supplies target authority.

<storycode:copy id="f-6da46651825b-find_reports">
fn find_reports(dir: &Path, name: &str) -> Result<Vec<PathBuf>> {
    let mut paths = Vec::new();
    for e in std::fs::read_dir(dir)? {
        let e = e?;
        if e.file_type()?.is_dir() {
            paths.extend(find_reports(&e.path(), name)?);
        } else if e.file_type()?.is_file() && e.file_name() == name {
            paths.push(e.path());
        }
    }
    Ok(paths)
}

/// VSTest's TRX logger copies declared collector attachments under its deployment
/// directory. That is one producer-declared copy, not another target report.
fn vstest_logger_copies(root:&Path,trx:&str)->Result<std::collections::BTreeSet<PathBuf>>{
 let document=roxmltree::Document::parse(trx)?;let mut copies=std::collections::BTreeSet::new();let deployments=document.descendants().filter(|node|node.has_tag_name("Deployment")).filter_map(|node|node.attribute("runDeploymentRoot")).collect::<Vec<_>>();ensure!(deployments.len()<=1,"Unknown native TRX deployment scope");let Some(deployment)=deployments.first() else{return Ok(copies)};
 let relative=|value:&str|->Result<PathBuf>{let path=Path::new(value);ensure!(!value.is_empty()&&!path.is_absolute()&&path.components().all(|part|matches!(part,std::path::Component::Normal(_))),"Unsafe native TRX attachment path");Ok(path.to_path_buf())};let base=root.join(relative(deployment)?).join("In");
 for collector in document.descendants().filter(|node|node.has_tag_name("Collector")&&node.attribute("uri").is_some_and(|uri|{
     let uri = uri.to_ascii_lowercase();
     uri.contains("coverletcodecoverage") || uri.starts_with("datacollector://testingplatformcoveragedynamictestsessionlifetimehandler/")
 })){for attachment in collector.descendants().filter(|node|node.has_tag_name("A")){if let Some(href)=attachment.attribute("href"){let path=relative(href)?;if path.file_name().and_then(|name| name.to_str()).is_some_and(|name| {
    name.ends_with(".cobertura.xml") || name.strip_prefix("coverage.cobertura[").and_then(|tail| tail.strip_suffix("].xml"))
        .is_some_and(|digits| !digits.is_empty() && digits.bytes().all(|byte| byte.is_ascii_digit()))
 }) { copies.insert(base.join(path)); }}}}
 Ok(copies)
}
#[cfg(test)]mod csharp_copy_tests{
 use super::*;
 #[test]fn native_logger_copies_do_not_merge_distinct_target_reports(){let root=Path::new("/private-artifacts");let trx=r#"<TestRun><TestSettings><Deployment runDeploymentRoot="run"/></TestSettings><Collector uri="datacollector://microsoft/CoverletCodeCoverage/1.0"><UriAttachment><A href="machine/coverage.cobertura.xml"/></UriAttachment></Collector></TestRun>"#;let copies=vstest_logger_copies(root,trx).unwrap();let original=root.join("guid/coverage.cobertura.xml");let copy=root.join("run/In/machine/coverage.cobertura.xml");assert_eq!(copies,std::collections::BTreeSet::from([copy.clone()]));let all=vec![original.clone(),copy,root.join("another-target/coverage.cobertura.xml")];assert_eq!(all.into_iter().filter(|path|!copies.contains(path)).collect::<Vec<_>>(),vec![original,root.join("another-target/coverage.cobertura.xml")],"Equal bytes never collapse distinct original attachments");}
 #[test]fn native_attachment_metadata_cannot_escape_private_parent(){for path in ["../foreign/coverage.cobertura.xml","/foreign/coverage.cobertura.xml"]{let trx=format!(r#"<TestRun><Deployment runDeploymentRoot="run"/><Collector uri="CoverletCodeCoverage"><A href="{path}"/></Collector></TestRun>"#);assert!(vstest_logger_copies(Path::new("/private-artifacts"),&trx).is_err());}}
}
</storycode:copy>
### Bind VSTest results to the original coverage reports

The SDK passes different instrumentation options to VSTest and Microsoft
Testing Platform, but both can declare Cobertura attachments in native TRX.
Use separate native TRX files so a second test project cannot overwrite the
first project’s cases. Require their declared attachments to account for
the original physical reports and match each original to a logger copy by
its bytes. A TRX run that records zero cases and zero executions can still
emit a zero-hit report. Exclude that report from the measured denominator.
When two reports
measure the same source file, a hit in either report proves line reachability.
The instrumentation may overlap, so preserve native counters and branch
totals only where a single report measured the file.

<storycode:copy id="f-6da46651825b-find_report">
fn read_vstest_results(artifacts: &commands::PrivateArtifacts, mtp: bool) -> Result<Vec<String>> {
    artifacts.check()?;
    let mut paths = Vec::new();
    for entry in std::fs::read_dir(artifacts.path())? {
        let entry = entry?;
        let name = entry.file_name();
        if entry.file_type()?.is_file() && name.to_str().is_some_and(|name| (mtp || name.starts_with("hickory_")) && name.ends_with(".trx")) {
            paths.push(entry.path());
            ensure!(paths.len() <= 128, "Too many VSTest result files");
        }
    }
    ensure!(!paths.is_empty(), "VSTest did not produce any TRX results");
    paths.sort();
    let mut total = 0;
    paths.into_iter().map(|path| {
        let raw = artifacts.read(&path, 16 * 1024 * 1024)?;
        total += raw.len();
        ensure!(total <= 32 * 1024 * 1024, "Combined VSTest results exceed 32 MiB");
        Ok(raw)
    }).collect()
}

fn read_vstest_measurements(artifacts: &commands::PrivateArtifacts, trx_results: &[String], mtp: bool) -> Result<Vec<String>> {
    use sha2::{Digest, Sha256};
    let root = artifacts.path();
    let mut copies = std::collections::BTreeSet::new();
    // Identical XML can belong to several collectors. Account for each
    // attachment independently, even when its digest is already present.
    let mut expected = BTreeMap::new();
    let mut total = 0;
    for trx in trx_results {
        let empty = vstest_executed_no_tests(trx)?;
        let attachments = vstest_logger_copies(root, trx)?;
        if empty && attachments.is_empty() { continue; }
        ensure!(attachments.len() == 1, "Expected one declared Coverlet attachment per VSTest result");
        let copy = attachments.into_iter().next().unwrap();
        ensure!(copies.insert(copy.clone()), "VSTest declared the same attachment more than once");
        let raw = artifacts.read(&copy, 16 * 1024 * 1024)?;
        total += raw.len();
        ensure!(total <= 32 * 1024 * 1024, "Combined Coverlet reports exceed 32 MiB");
        let (remaining, measured) = expected.entry(Sha256::digest(raw.as_bytes())).or_insert((0usize, 0usize));
        *remaining += 1;
        *measured += usize::from(!empty);
    }

    let mut originals = if mtp {
        let mut reports = Vec::new();
        for entry in std::fs::read_dir(root)? {
            let entry = entry?;
            if entry.file_type()?.is_file() && entry.file_name().to_str().is_some_and(|name| name.ends_with(".cobertura.xml")) {
                reports.push(entry.path());
            }
        }
        reports
    } else {
        find_reports(root, "coverage.cobertura.xml")?
    };
    originals.retain(|path| !copies.contains(path));
    ensure!(originals.len() == copies.len(), "Native VSTest results and original Coverlet reports do not agree");
    originals.sort();
    let mut reports = Vec::new();
    for original in originals {
        let raw = artifacts.read(&original, 16 * 1024 * 1024)?;
        let (remaining, measured) = expected.get_mut(&Sha256::digest(raw.as_bytes()))
            .filter(|(remaining, _)| *remaining > 0).context("A Coverlet report has no matching VSTest attachment")?;
        *remaining -= 1;
        if *measured > 0 {
            *measured -= 1;
            reports.push(raw);
        }
    }
    Ok(reports)
}

fn vstest_executed_no_tests(trx: &str) -> Result<bool> {
    let document = roxmltree::Document::parse(trx)?;
    let mut counters = document.descendants().filter(|node|
        node.has_tag_name("Counters") && node.parent().is_some_and(|parent| parent.has_tag_name("ResultSummary")));
    let Some(summary) = counters.next() else { return Ok(false) };
    Ok(counters.next().is_none() && summary.attribute("total") == Some("0")
        && summary.attribute("executed") == Some("0")
        && !document.descendants().any(|node| node.has_tag_name("UnitTestResult")))
}

// For overlapping files a hit in any project proves line reachability.
// Repeated sources can share assembly instrumentation, so neither summed
// counters nor combined provider branch totals would be authoritative.
fn merge_vstest_evidence(measured: Vec<Evidence>) -> Result<Evidence> {
    let mut reports = measured.into_iter();
    let mut combined = reports.next().context("No measured Coverlet report")?;
    if reports.len() == 0 { return Ok(combined); }
    let mut raw = vec![std::mem::take(&mut combined.report.raw)];
    for evidence in reports {
        raw.push(evidence.report.raw);
        for (path, coverage) in evidence.report.files {
            use std::collections::btree_map::Entry;
            match combined.report.files.entry(path) {
                Entry::Vacant(entry) => { entry.insert(coverage); }
                Entry::Occupied(mut entry) => {
                    let merged = entry.get_mut();
                    for count in merged.lines.values_mut() { *count = u64::from(*count > 0); }
                    for (line, count) in coverage.lines {
                        let hit = merged.lines.entry(line).or_default();
                        *hit |= u64::from(count > 0);
                    }
                    merged.line_counts = false;
                    merged.branches = None;
                    merged.branch_totals.clear();
                    merged.excluded.retain(|line| coverage.excluded.contains(line));
                }
            }
        }
    }
    combined.report.raw = serde_json::to_string(&raw)?;
    combined.report.format = "cobertura-bundle".into();
    Ok(combined)
}

</storycode:copy>
<a id="f-6da46651825b-browser_checkpoint"></a>
### `browser_checkpoint`

Read Istanbul counters from a user's existing Chromium tab without changing
the page. The caller supplies a loopback CDP endpoint.

<storycode:copy id="f-6da46651825b-browser_checkpoint">
/// Read Istanbul counters from a user's existing Chromium tab. No page mutation.
/// The caller supplies a loopback CDP endpoint, never an arbitrary remote URL.
pub(super) async fn browser_checkpoint(endpoint: &str, selector: Option<&str>) -> Result<String> {
    let url = reqwest::Url::parse(endpoint)?;
    ensure!(
        url.scheme() == "http"
            && matches!(url.host_str(), Some("127.0.0.1" | "localhost" | "[::1]")),
        "Use a loopback Chrome CDP HTTP endpoint"
    );
    let client = reqwest::Client::builder()
        .redirect(reqwest::redirect::Policy::none())
        .timeout(Duration::from_secs(10))
        .build()?;
    let pages: Value = client
        .get(url.join("/json/list")?)
        .send()
        .await?
        .error_for_status()?
        .json()
        .await?;
    let pages: Vec<_> = pages
        .as_array()
        .context("Invalid Chrome target list")?
        .iter()
        .filter(|p| {
            p["type"] == "page"
                && selector.is_none_or(|s| p["url"].as_str().is_some_and(|u| u.contains(s)))
        })
        .collect();
    ensure!(
        pages.len() == 1,
        "Select exactly one browser page by URL; found {}",
        pages.len()
    );
    let ws = pages[0]["webSocketDebuggerUrl"]
        .as_str()
        .context("Page has no debugger socket")?;
    let ws_url = reqwest::Url::parse(ws)?;
    ensure!(
        ws_url.scheme() == "ws"
            && ws_url.host_str() == url.host_str()
            && ws_url.port_or_known_default() == url.port_or_known_default(),
        "Chrome debugger socket is not on the requested loopback endpoint"
    );
    let (mut socket, _) = tokio_tungstenite::connect_async(ws).await?;
    socket.send(tokio_tungstenite::tungstenite::Message::Text(json!({"id":1,"method":"Runtime.evaluate","params":{"expression":"globalThis.__coverage__ ? JSON.stringify(Object.fromEntries(Object.entries(globalThis.__coverage__).map(([p,c]) => [p,{...c,__hickoryTimeOrigin:performance.timeOrigin}]))) : 'null'","returnByValue":true}}).to_string())).await?;
    let raw=tokio::time::timeout(Duration::from_secs(10),async {
        while let Some(message)=socket.next().await {
            let message=message?;if !message.is_text(){continue;}
            let v:Value=serde_json::from_str(message.to_text()?)?;
            if v["id"]==1 {let raw=v["result"]["result"]["value"].as_str().context("Browser refused coverage read")?;ensure!(raw!="null","This page is not instrumented: globalThis.__coverage__ is unavailable. Configure Istanbul in the tested app");return Ok::<_,anyhow::Error>(raw.to_string());}
        }
        bail!("Chrome closed the debugger connection")
    }).await??;
    let _ = socket.close(None).await;
    Ok(raw)
}

</storycode:copy>
<a id="f-6da46651825b-browser_delta"></a>
### `browser_delta`

A session reports increments since its baseline, not code reached by an older visit.
Reload/reset or instrumentation changes invalidate the session rather than inventing hits.

<storycode:copy id="f-6da46651825b-browser_delta">
/// A session reports increments since its baseline, not code reached by an older visit.
/// Reload/reset or instrumentation changes invalidate the session rather than inventing hits.
pub(super) fn browser_delta(baseline: &str, current: &str) -> Result<String> {
    let baseline: Value = serde_json::from_str(baseline)?;
    let mut current: Value = serde_json::from_str(current)?;
    for (path, file) in current.as_object_mut().context("Invalid coverage map")? {
        if let Some(before) = baseline.get(path) {
            ensure!(
                file["__hickoryTimeOrigin"] == before["__hickoryTimeOrigin"],
                "Browser document reloaded; start a new session"
            );
            ensure!(
                file["statementMap"] == before["statementMap"]
                    && file["branchMap"] == before["branchMap"],
                "Browser instrumentation changed; start a new manual session"
            );
            for kind in ["s", "f"] {
                for (id, value) in file[kind]
                    .as_object_mut()
                    .context("Missing Istanbul counters")?
                {
                    let count = value.as_u64().context("Invalid count")?;
                    let old = before[kind][id]
                        .as_u64()
                        .context("Counter layout changed")?;
                    ensure!(
                        count >= old,
                        "Browser counters reset/reloaded; start a new manual session"
                    );
                    *value = json!(count - old);
                }
            }
            for (id, branches) in file["b"]
                .as_object_mut()
                .context("Missing branch counters")?
            {
                for (index, value) in branches
                    .as_array_mut()
                    .context("Invalid branch counters")?
                    .iter_mut()
                    .enumerate()
                {
                    let count = value.as_u64().context("Invalid branch count")?;
                    let old = before["b"][id][index]
                        .as_u64()
                        .context("Branch layout changed")?;
                    ensure!(
                        count >= old,
                        "Browser counters reset/reloaded; start a new session"
                    );
                    *value = json!(count - old);
                }
            }
        }
    }
    ensure!(
        baseline
            .as_object()
            .context("Invalid baseline")?
            .keys()
            .all(|k| current.get(k).is_some()),
        "Browser modules disappeared/reloaded; start a new session"
    );
    Ok(serde_json::to_string(&current)?)
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/coverage/runner.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/coverage/runner.rs"><storycode:paste select="#f-6da46651825b-Sessions"/><storycode:paste select="#f-6da46651825b-sessions"/><storycode:paste select="#f-6da46651825b-key"/><storycode:paste select="#f-6da46651825b-active"/><storycode:paste select="#f-6da46651825b-stop"/><storycode:paste select="#f-6da46651825b-Output"/><storycode:paste select="#f-6da46651825b-read"/><storycode:paste select="#f-6da46651825b-execute"/><storycode:paste select="#f-6da46651825b-start"/><storycode:paste select="#f-6da46651825b-collect"/><storycode:paste select="#f-6da46651825b-find_reports"/><storycode:paste select="#f-6da46651825b-find_report"/><storycode:paste select="#f-6da46651825b-browser_checkpoint"/><storycode:paste select="#f-6da46651825b-browser_delta"/></storycode:file>

</storycode:doc>
