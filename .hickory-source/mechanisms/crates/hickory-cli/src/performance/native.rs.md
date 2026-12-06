<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/performance/native.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-7c2a7d2033c5"></a>
## `crates/hickory-cli/src/performance/native.rs`

Related contracts: [Profiles keep their measured scope](../../../../../guarantees/execution/profiles-keep-their-measured-scope/contract.md).

<a id="f-7c2a7d2033c5-Profile"></a>
### `Profile`

<storycode:copy id="f-7c2a7d2033c5-Profile">
use super::*;
use std::sync::{Mutex, OnceLock};
use tokio::sync::oneshot;
#[derive(Debug, Clone, Serialize, Deserialize)]
pub(super) struct Profile {
    pub argv: Vec<String>,
    pub format: String,
    pub report: String,
    pub collector: String,
    #[serde(default)]
    pub version: String,
    #[serde(default)]
    pub version_argv: Vec<String>,
    #[serde(default)]
    pub finish: Vec<String>,
    #[serde(skip_deserializing)]
    pub accepts_arguments: bool,
    #[serde(skip_deserializing, skip_serializing_if = "Option::is_none")]
    pub test_selector: Option<&'static str>,
    #[serde(skip_deserializing, skip_serializing_if = "Vec::is_empty")]
    pub configurations: Vec<&'static str>,
    #[serde(skip)]
    launch: Option<ProjectLaunch>,
}

#[derive(Debug, Clone)]
struct ProjectLaunch {
    language: &'static str,
    manifest: PathBuf,
    program: ProjectProgram,
    interrupt_collector_first: bool,
    export: Option<hick_plugins::ProfilerExport>,
}

#[derive(Debug, Clone)]
enum ProjectProgram {
    Build {
        framework: Option<String>,
        artifact_argument: fn(&Path) -> Result<String>,
    },
    SavedEntry(String),
    SelectedDirectory,
    VstestHost { framework: Option<String> },
}
</storycode:copy>
<a id="f-7c2a7d2033c5-Plan"></a>
### `Plan`

<storycode:copy id="f-7c2a7d2033c5-Plan">
pub(super) struct Plan {
    profile: Profile,
    report: PathBuf,
    recording: Option<PathBuf>,
    export_argv: Vec<String>,
    arguments: Vec<String>,
    configuration: Option<String>,
    source_test: Option<ProfiledSourceTest>,
    attachment: Option<ProcessTarget>,
    recording_session: Option<RecordingSession>,
}

#[derive(Debug)]
struct RecordingSession {
    stop_argv: Vec<String>,
    seconds: u64,
}
struct ProfiledSourceTest {
    workspace_id: String,
    expected: BTreeMap<String, String>,
    path: PathBuf,
    line: u32,
    hash: String,
    method: String,
}
</storycode:copy>
<a id="f-7c2a7d2033c5-Sessions"></a>
### `Sessions`

<storycode:copy id="f-7c2a7d2033c5-Sessions">
type Sessions = Mutex<BTreeMap<String, Option<oneshot::Sender<()>>>>;
</storycode:copy>
<a id="f-7c2a7d2033c5-sessions"></a>
### `sessions`

<storycode:copy id="f-7c2a7d2033c5-sessions">
fn sessions() -> &'static Sessions {
    static S: OnceLock<Sessions> = OnceLock::new();
    S.get_or_init(|| Mutex::new(BTreeMap::new()))
}
</storycode:copy>
<a id="f-7c2a7d2033c5-key"></a>
### `key`

<storycode:copy id="f-7c2a7d2033c5-key">
fn key(root: &Path, id: &str) -> String {
    format!("{}:{id}", root.display())
}
</storycode:copy>
<a id="f-7c2a7d2033c5-active"></a>
### `active`

<storycode:copy id="f-7c2a7d2033c5-active">
pub(super) fn active(root: &Path, id: &str) -> bool {
    sessions().lock().unwrap().contains_key(&key(root, id))
}
</storycode:copy>
<a id="f-7c2a7d2033c5-stop"></a>
### `stop`

<storycode:copy id="f-7c2a7d2033c5-stop">
pub(super) fn stop(root: &Path, id: &str) -> bool {
    sessions()
        .lock()
        .unwrap()
        .get_mut(&key(root, id))
        .and_then(Option::take)
        .is_some_and(|s| s.send(()).is_ok())
}
</storycode:copy>
<a id="f-7c2a7d2033c5-config"></a>
### `config`

A provider can build an executable, identify a saved entry in its manifest, or
receive the explicitly selected source file or directory. A directory recipe
keeps the selected package as the working directory even when its manifest
belongs to an ancestor. Keep the last kind out of folder
discovery so a directory of source files does not become a list of launch targets.
Resolve a saved entry inside its package during discovery and again before
launch. Keep the entry and application arguments outside collector placeholder
expansion, and include the entry in the workload identity.

Find manifests in the closest owning directory without starting the SDK. Explicit
project profiles keep their names and take precedence on collision. The build
descriptor comes from discovery and cannot be supplied by a profile file.

<storycode:copy id="f-7c2a7d2033c5-config">
pub(super) fn config(root: &Path, project: &Path, request_path: &str) -> Result<BTreeMap<String, Profile>> {
    let requested_manifest = if hick_plugins::project_profiler(Path::new(request_path)).is_some() {
        Some(safe_path(root, request_path)?)
    } else {
        None
    };
    let p = project.join(".hick-profile.json");
    let mut profiles: BTreeMap<String, Profile> = if p.exists() {
        serde_json::from_str(&std::fs::read_to_string(safe_path(
            project,
            ".hick-profile.json",
        )?)?)?
    } else {
        BTreeMap::new()
    };
    for dir in project.ancestors().take_while(|dir| dir.starts_with(root)) {
        let mut discovered = BTreeMap::new();
        for entry in std::fs::read_dir(dir)?.filter_map(std::result::Result::ok) {
            let path = entry.path();
            if requested_manifest.as_ref().is_some_and(|manifest| manifest != &path) {
                continue;
            }
            if !entry.file_type().is_ok_and(|kind| kind.is_file()) {
                continue;
            }
            let relative_manifest = relative(root, &path);
            for (language, recipe) in hick_plugins::project_profilers(&path) {
                let programs = match recipe.program {
                    hick_plugins::ProfilerProgram::Build { frameworks, artifact_argument } => {
                        let source = std::fs::read_to_string(&path).unwrap_or_default();
                        let frameworks = frameworks(&source);
                        if frameworks.is_empty() {
                            vec![ProjectProgram::Build { framework: None, artifact_argument }]
                        } else {
                            frameworks.into_iter().map(|framework| ProjectProgram::Build {
                                framework: Some(framework), artifact_argument
                            }).collect()
                        }
                    }
                    hick_plugins::ProfilerProgram::SelectedFile => {
                        if requested_manifest.is_none() { continue; }
                        let Some(file) = path.file_name().and_then(|name| name.to_str()) else { continue };
                        vec![ProjectProgram::SavedEntry(file.to_owned())]
                    }
                    hick_plugins::ProfilerProgram::VstestHost { supports, frameworks } => {
                        if !cfg!(unix) { continue; }
                        let source = std::fs::read_to_string(&path).unwrap_or_default();
                        if !supports(&source) { continue; }
                        let frameworks = frameworks(&source);
                        if frameworks.is_empty() {
                            vec![ProjectProgram::VstestHost { framework: None }]
                        } else {
                            frameworks.into_iter().map(|framework| ProjectProgram::VstestHost {
                                framework: Some(framework),
                            }).collect()
                        }
                    }
                    hick_plugins::ProfilerProgram::SelectedDirectory(supports) => {
                        if !supports(project) { continue; }
                        vec![ProjectProgram::SelectedDirectory]
                    }
                    hick_plugins::ProfilerProgram::SavedEntry(read) => {
                        let source = std::fs::read_to_string(&path).unwrap_or_default();
                        let Some(entry) = read(&source) else { continue };
                        let package = path.parent().context("Profiling package has no directory")?;
                        if resolve_saved_entry(root, package, &entry).is_err() { continue; }
                        vec![ProjectProgram::SavedEntry(entry)]
                    }
                };
                for program in programs {
                    let label = match &program {
                        ProjectProgram::Build { framework: Some(framework), .. }
                        | ProjectProgram::VstestHost { framework: Some(framework) } =>
                            format!("{}: {relative_manifest} ({framework})", recipe.label),
                        ProjectProgram::SelectedDirectory => {
                            let directory = relative(root, project);
                            format!("{}: {}", recipe.label, if directory.is_empty() { "." } else { &directory })
                        }
                        _ => format!("{}: {relative_manifest}", recipe.label),
                    };
                    discovered.insert(label, Profile {
                        argv: recipe.argv.iter().map(|arg| (*arg).into()).collect(),
                        format: recipe.format.into(),
                        report: format!(".hick-cache/profiles/{{run}}/{}", recipe.report_name),
                        collector: recipe.collector.into(),
                        version: String::new(),
                        version_argv: recipe.version_argv.iter().map(|arg| (*arg).into()).collect(),
                        finish: vec![],
                        accepts_arguments: true,
                        test_selector: matches!(program, ProjectProgram::VstestHost { .. }).then_some("vstest"),
                        configurations: recipe.configurations.to_vec(),
                        launch: Some(ProjectLaunch {
                            language,
                            manifest: path.clone(),
                            program,
                            interrupt_collector_first: recipe.interrupt_collector_first,
                            export: recipe.export,
                        }),
                    });
                }
            }
        }
        if !discovered.is_empty() {
            for (label, profile) in discovered {
                profiles.entry(label).or_insert(profile);
            }
            break;
        }
    }
    Ok(profiles)
}
</storycode:copy>
<a id="f-7c2a7d2033c5-plan"></a>
### `plan`

Only discovered recipes have a child application argument boundary. Keep its
arguments separate from collector templates and append them after the artifact.
Compare runs using the template and workload inputs. The run-specific artifact
destination belongs in launch evidence because it changes on every capture.
Running-process providers list missing tools from their version, start, stop and
export commands without invoking them. Attach resolves those commands again
before writing run state, then passes the resolved paths to the runner.

A service profile uses a registered handler path and an explicitly entered
loopback origin. The client disables proxies and redirects and bounds the
duration and size of the response. Parse the original bytes with the same
code used for native report files. A cancellable capture registers its stop
signal before returning the run ID. Stopping drops the HTTP request and saves
a cancelled record without measured costs.
When a provider exports a native recording, reserve its sibling artifact path
and pass the provider's exporter argv directly to the shared runner. Check the
workspace recording path before the exporter consumes it and parse its stdout
with the same parser used for imported data. File-producing collectors also
reuse the import parser. VSTest exposes a private socket only to the owned
test host, with separate lifetimes for the runner and collector. Use the
chosen target and configuration in the test assembly preparation and retain
both with the launch evidence. Reading a trace from the outer test command
would measure the controller.
Read artifacts under the transport limits, and
encode a binary pprof report only for its retained representation.

A test gutter choice is source evidence, so re-admit the choice against
saved bytes, verify the project owning its target, and check those bytes
again after building. A VSTest case is then resolved from its saved source
range inside the runner. A name observed by the editor cannot widen this
selection to a project-wide run.

Attaching to an external runtime requires a live same-user process identity
from the provider's discovery. Check its start time at admission and again
after version detection, immediately before launching the collector. Never
associate the external executable with saved workspace source hashes.

<storycode:copy id="f-7c2a7d2033c5-plan">
fn resolve_saved_entry(root: &Path, package: &Path, entry: &str) -> Result<PathBuf> {
    let path = safe_path(root, &relative(root, &package.join(entry)))?;
    ensure!(path.starts_with(package) && path.is_file(), "Profiling entry must be a saved file in its package");
    Ok(path)
}

fn admit_profiled_test(
    root: &Path,
    request: &Request,
    profile: &Profile,
    choice: &crate::serve::source_tests::RunRequest,
) -> Result<ProfiledSourceTest> {
    use crate::serve::{source_tests, test_debug};
    use hick_plugins::testing::{TestDebugPreparation, test_debug_command_with_manifest};

    let selected = profile.launch.as_ref().filter(|launch| matches!(launch.program, ProjectProgram::VstestHost { .. }))
        .context("Choose a VSTest sampling profile for the selected test")?;
    ensure!(request.arguments.is_empty() && matches!(choice.selection, source_tests::Selection::NameFilter {}),
        "A source-test profile accepts exactly the admitted declaration");
    let admitted = test_debug::admit(root, choice).map_err(|error| anyhow::anyhow!("{}", error.detail()))?;
    ensure!(admitted.plan.available, "{}", admitted.plan.reason.as_deref().unwrap_or("Test selection unavailable"));
    let launch = admitted.launch;
    let target = safe_path(root, &launch.target)?;
    ensure!(safe_path(root, &request.path)? == target, "The selected test belongs to a different saved file");

    let mut expected = launch.expected_sources;
    expected.insert(launch.target, launch.target_hash.clone());
    let manifest = launch.construction.as_ref().zip(launch.runtime_manifest.as_ref())
        .map(|((_, entry), (path, hash))| {
            let path = entry.parent().unwrap_or(root).join(path);
            expected.insert(relative(root, &path), hash.clone());
            path
        });
    source_tests::check_saved_sources(root, &expected).map_err(|error| anyhow::anyhow!("{}", error.detail()))?;
    let runner = test_debug_command_with_manifest(root, &target, &launch.filter, &launch.language, manifest.as_deref())
        .map_err(anyhow::Error::msg)?;
    let Some(TestDebugPreparation::DotnetVSTest { project }) = runner.preparation else {
        bail!("The selected source does not supply a VSTest test host");
    };
    ensure!(project.canonicalize()? == selected.manifest,
        "The profiler belongs to a different test project");

    Ok(ProfiledSourceTest {
        workspace_id: launch.workspace_id,
        expected,
        path: target,
        line: launch.target_line,
        hash: launch.target_hash,
        method: launch.filter,
    })
}

pub(super) fn plan(
    root: &Path,
    project: &Path,
    request: &Request,
    run: &mut Record,
) -> Result<Plan> {
    let profiles = config(root, project, &request.path)?;
    let original = profiles
        .get(
            request
                .profile
                .as_deref()
                .context("Select a project profiling profile")?,
        )
        .context("Unknown profiling profile")?;
    let source_test = request.source_test.as_ref()
        .map(|choice| admit_profiled_test(root, request, original, choice)).transpose()?;
    ensure!(
        request.arguments.is_empty() || original.launch.is_some(),
        "Application arguments require a discovered project profile"
    );
    ensure!(
        request.arguments.iter().all(|argument| !argument.contains('\0')),
        "Application arguments cannot contain a NUL character"
    );
    ensure!(
        request.configuration.as_deref().is_none_or(|configuration| original.configurations.contains(&configuration)),
        "Choose a build configuration offered by the project profile"
    );
    if original.launch.as_ref().is_some_and(|launch| matches!(launch.program, ProjectProgram::VstestHost { .. })) {
        ensure!(request.arguments.len() <= 1 && request.arguments.iter().all(|name| !name.trim().is_empty()),
            "Enter one fully qualified test name, or leave arguments empty to profile the project");
    }
    ensure!(!original.argv.is_empty(), "Empty profiling command");
    ensure!(
        ["chrome-cpu", "speedscope", "cprofile-json", "firefox", "jfr-json", "pprof"]
            .contains(&original.format.as_str()),
        "Unsupported profiling format"
    );
    run.identity.collector = original.collector.clone();
    run.identity.version = if original.version.is_empty() {
        "unknown"
    } else {
        &original.version
    }
    .into();
    run.identity.configuration = if let Some(launch) = &original.launch {
        let package = launch.manifest.parent().context("Profiling project has no directory")?;
        run.identity.scope = relative(root, if matches!(launch.program, ProjectProgram::SelectedDirectory) {
            project
        } else {
            package
        });
        if let ProjectProgram::SavedEntry(entry) = &launch.program {
            let path = resolve_saved_entry(root, package, entry)?;
            resolve::capture_saved_entry(root, run, package, &path, original.format == "chrome-cpu")?;
        }
        let mut profile = original.clone();
        profile.configurations.clear();
        profile.test_selector = None;
        let manifest = relative(root, &launch.manifest);
        let mut identity = match &launch.program {
            ProjectProgram::Build { framework, .. } => json!({
                "manifest": manifest,
                "language": launch.language,
                "framework": framework,
                "profile": profile,
                "arguments": request.arguments,
            }),
            ProjectProgram::VstestHost { framework } => json!({
                "manifest": manifest,
                "language": launch.language,
                "test_host": "vstest",
                "framework": framework,
                "profile": profile,
                "arguments": request.arguments,
            }),
            ProjectProgram::SelectedDirectory => json!({
                "manifest": manifest,
                "language": launch.language,
                "directory": run.identity.scope,
                "profile": profile,
                "arguments": request.arguments,
            }),
            ProjectProgram::SavedEntry(entry) => json!({
                "manifest": manifest,
                "language": launch.language,
                "entry": entry,
                "profile": profile,
                "arguments": request.arguments,
            }),
        };
        if let Some(configuration) = request.configuration.as_deref()
            && original.configurations.first() != Some(&configuration)
        {
            identity["configuration"] = json!(configuration);
        }
        if let Some(export) = launch.export {
            identity["export"] = json!(export.argv);
        }
        if let Some(test) = &source_test {
            identity["source_test"] = json!({"method":test.method,"path":relative(root, &test.path)});
        }
        identity.to_string()
    } else {
        serde_json::to_string(original)?
    };
    let base = |s: &str| {
        s.replace("{root}", &root.to_string_lossy())
            .replace("{project}", &project.to_string_lossy())
            .replace("{run}", &run.id)
    };
    let rel = base(&original.report);
    ensure!(
        Path::new(&rel)
            .components()
            .all(|c| matches!(c, std::path::Component::Normal(_))),
        "Report must be workspace-relative without parent traversal"
    );
    let mut ancestor = root.join(&rel);
    while !ancestor.exists() {
        ancestor = ancestor
            .parent()
            .context("No report ancestor")?
            .to_path_buf();
    }
    ensure!(
        ancestor.canonicalize()?.starts_with(root),
        "Report symlink escapes workspace"
    );
    let report = root.join(&rel);
    ensure!(
        !report.exists(),
        "Profile report already exists; use a unique {{run}} destination"
    );
    let mut recording = None;
    let mut export_argv = Vec::new();
    let mut recording_argument = None;
    if let Some(export) = original.launch.as_ref().and_then(|launch| launch.export) {
        let artifact = report.with_extension(export.artifact_extension);
        recording_argument = Some((export.recording_argument)(&artifact)?);
        ensure!(!artifact.exists(), "Profile recording already exists");
        export_argv = export.argv.iter().map(|arg|
            base(arg).replace("{recording}", &artifact.to_string_lossy())
        ).collect();
        recording = Some(artifact);
    }
    store::dir(root)?;
    std::fs::create_dir_all(report.parent().unwrap())?;
    let mut profile = original.clone();
    for argv in [
        &mut profile.argv,
        &mut profile.finish,
        &mut profile.version_argv,
    ] {
        for arg in argv {
            *arg = base(arg).replace("{report}", &report.to_string_lossy());
            if let Some(recording) = &recording_argument {
                *arg = arg.replace("{recording}", recording);
            }
        }
    }
    Ok(Plan {
        profile,
        report,
        recording,
        export_argv,
        arguments: request.arguments.clone(),
        configuration: request.configuration.clone(),
        source_test,
        attachment: None,
        recording_session: None,
    })
}
</storycode:copy>
<a id="f-7c2a7d2033c5-start"></a>
### `start`

A heap path query opens the verified original binary and searches the recorded
graph from its root. Breadth-first traversal returns a shortest discovered
path to each selected example object and bounds the amount of work. The
recorded graph reflects the collector's coverage and may omit other references.
Retained size measures a set of objects as a group. Traverse the graph again
without that set and subtract the bytes still reachable through another path.
A limit or missing size ends the calculation without a partial total.

An upload takes a named importer from the plugin registry. The host holds
the bytes in a private directory, checks the signature and runs the matching
exporter with a time limit. Once the report parses, move the original into
the run's storage and retain its fingerprint. The import carries no assumed
workspace source or live process identity.

<storycode:copy id="f-7c2a7d2033c5-start">
// Inventory only the commands in the selected recipe. Discovery is read-only and
// never probes a tool or talks to a target process.
fn process_tool_paths<'a>(
    recipe: &'a hick_plugins::ProcessProfiler,
    host: &hick_project_env::host::Host,
) -> std::collections::BTreeMap<&'a str, Option<String>> {
    let mut commands = vec![recipe.argv, recipe.version_argv];
    use hick_plugins::ProcessCapture;
    match recipe.capture {
        ProcessCapture::Streaming => {}
        ProcessCapture::Snapshot(export) => commands.push(export.argv),
        ProcessCapture::Recording(recording) => commands.extend([recording.stop_argv, recording.export.argv]),
    }
    commands.into_iter().filter_map(|argv| argv.first().copied())
        .map(|name| (name, host.executable(name).and_then(|path| path.into_os_string().into_string().ok())))
        .collect()
}

#[cfg(all(test, target_os = "linux"))]
#[test]
fn process_tool_inventory_checks_exporter_and_executable_bits() {
    use std::os::unix::fs::PermissionsExt;
    let tools = tempfile::tempdir().unwrap();
    let host = hick_project_env::host::Host {
        path: tools.path().as_os_str().to_owned(),
        ..Default::default()
    };
    let (_, _, profiles) = hick_plugins::process_profiling("java").unwrap();
    for (tool, permissions) in [("jcmd", 0o755), ("java", 0o644)] {
        let path = tools.path().join(tool);
        std::fs::write(&path, b"probe must not run this file").unwrap();
        std::fs::set_permissions(path, std::fs::Permissions::from_mode(permissions)).unwrap();
    }
    let paths = process_tool_paths(&profiles[0], &host);
    assert_eq!(paths.keys().copied().collect::<Vec<_>>(), ["java", "jcmd", "jfr"]);
    assert!(paths["jcmd"].as_ref().is_some_and(|path| Path::new(path) == tools.path().join("jcmd")));
    assert!(paths["java"].is_none());
    assert!(paths["jfr"].is_none());
}

fn process_tool_host() -> hick_project_env::host::Host {
    hick_project_env::host::Host {
        path: std::env::var_os("PATH").unwrap_or_default(),
        ..Default::default()
    }
}

fn recording_importers() -> impl Iterator<Item = &'static hick_plugins::RecordingImporter> {
    use hick_plugins::Interface;
    hick_plugins::registry().plugins().flat_map(|plugin| plugin.interfaces).filter_map(|interface| {
        match interface {
            Interface::RecordingImport(recipes) => Some(recipes.iter()),
            _ => None,
        }
    }).flatten()
}

pub(super) fn recording_import_providers() -> Value {
    let host = process_tool_host();
    let providers: Vec<_> = recording_importers().map(|recipe| {
        let tool = recipe.export.argv[0];
        json!({"id":recipe.id,"label":recipe.label,"extension":recipe.export.artifact_extension,
            "missing_tool":host.executable(tool).is_none().then_some(tool)})
    }).collect();
    json!({"providers":providers})
}

pub(crate) struct RecordingImportPlan {
    root: PathBuf,
    stage: tempfile::TempDir,
    file: PathBuf,
    recipe: &'static hick_plugins::RecordingImporter,
    command: Vec<String>,
}

pub(crate) fn begin_recording_import(root: &Path, kind: &str) -> Result<(RecordingImportPlan, std::fs::File)> {
    let recipe = recording_importers().find(|recipe| recipe.id == kind).context("Unknown recording format")?;
    let (tool, arguments) = recipe.export.argv.split_first().context("Missing recording exporter")?;
    let executable = process_tool_host().executable(tool)
        .with_context(|| format!("Add {tool} to the Hickory host PATH to import this recording"))?;
    let root = root.canonicalize()?;
    let stage = tempfile::tempdir_in(store::dir(&root)?)?;
    let file = stage.path().join(format!("recording.{}", recipe.export.artifact_extension));
    let executable = executable.to_str().context("Exporter path must be UTF-8")?.to_string();
    let input = file.to_str().context("Recording path must be UTF-8")?;
    let mut command = vec![executable];
    command.extend(arguments.iter().map(|argument| argument.replace("{recording}", input)));
    let writer = std::fs::OpenOptions::new().write(true).create_new(true).open(&file)?;
    Ok((RecordingImportPlan { root, stage, file, recipe, command }, writer))
}

impl RecordingImportPlan {
    pub(crate) async fn finish(self) -> Result<Value> {
        use tokio::io::AsyncReadExt;
        let mut input = tokio::fs::File::open(&self.file).await?;
        let mut signature = vec![0; self.recipe.signature.len()];
        input.read_exact(&mut signature).await.context("Recording is too short")?;
        ensure!(signature == self.recipe.signature, "The file does not match the selected recording format");
        drop(input);
        let output = tokio::time::timeout(std::time::Duration::from_secs(30),
            crate::coverage::execute_report_export(&self.command, self.stage.path()))
            .await.context("Recording export exceeded 30 seconds")??;
        ensure!(output.code == Some(0), "Recording export failed: {}", output.text.trim());
        let raw = output.report_stdout.context("Recording exporter did not return a report")?;
        tokio::task::spawn_blocking(move || {
            let report = hick_profile::parse(self.recipe.format, &raw)?;
            let mut record = fresh(&self.root, &self.root, &Request::default(), "import")?;
            record.identity.collector = self.recipe.label.into();
            record.identity.configuration = "imported recording".into();
            record.status = "completed".into();
            record.output = output.text;
            record.report = Some(report);
            resolve::bind(&self.root, &mut record, None)?;
            let name = self.file.file_name().and_then(|name| name.to_str()).context("Missing recording filename")?;
            let directory = store::dir(&self.root)?.join(&record.id);
            std::fs::rename(self.stage.path(), &directory)?;
            record.recording = Some(store::record_artifact(&self.root, &record.id, name)?);
            store::save(&self.root, &record)?;
            store::view(&self.root, &record.id, false)
        }).await?
    }
}

// Use the reader shipped by the locally installed collector rather than treating
// its binary serialization as a stable format shared by unrelated runtimes.
const DOTNET_HEAP_PATHS: &str = r#"
#:property PublishAot=false
#:property NuGetAudit=false
using System.Runtime.Loader;
using System.Text.Json;

const int maxNodes = 1_000_000, maxEdges = 8_000_000, maxDepth = 128, maxPaths = 8;
if (args.Length != 4) return 2;

try
{
    string assembly = Path.GetFullPath(args[0]);
    var directory = Path.GetDirectoryName(assembly)!;
    AssemblyLoadContext.Default.Resolving += (context, name) =>
    {
        var dependency = Path.Combine(directory, name.Name + ".dll");
        return File.Exists(dependency) ? context.LoadFromAssemblyPath(dependency) : null;
    };
    var dumpType = AssemblyLoadContext.Default.LoadFromAssemblyPath(assembly).GetType("GCHeapDump", true)!;
    dynamic dump = Activator.CreateInstance(dumpType, args[1])!;
    dynamic graph = dump.MemoryGraph;
    var nodeCount = checked((int)(long)graph.NodeCount);
    var root = (int)graph.RootIndex;
    if (nodeCount > maxNodes || root < 0 || root >= nodeCount)
        throw new InvalidDataException("Invalid or oversized heap graph");
    Type indexType = ((object)graph.RootIndex).GetType();
    dynamic node = graph.AllocNodeStorage();
    dynamic type = graph.AllocTypeNodeStorage();
    dynamic pathNode = graph.AllocNodeStorage();
    dynamic pathType = graph.AllocTypeNodeStorage();
    var parent = new int[nodeCount];
    Array.Fill(parent, -2);
    parent[root] = -1;
    var queue = new Queue<int>();
    queue.Enqueue(root);
    var paths = new List<string[]>();
    var seen = new HashSet<string>(StringComparer.Ordinal);
    var truncated = false;
    int edges = 0;

    string Name(dynamic storage, dynamic item)
    {
        dynamic info = item.GetType(storage);
        string name = info.Name ?? "<unknown type>";
        string? module = info.ModuleName;
        if (!string.IsNullOrEmpty(module)) name += "  [" + Path.GetFileName(module) + "]";
        if (name.Length > 4096) throw new InvalidDataException("Heap type name exceeds 4096 characters");
        return name;
    }

    // Reachability without the entire selected set accounts for shared
    // children once and preserves anything with another route from a root.
    (long bytes, long shallow, int instances) Reachable(bool exclude)
    {
        var visited = new bool[nodeCount];
        var pending = new Queue<int>();
        var matchesByType = new Dictionary<int, bool>();
        visited[root] = true;
        pending.Enqueue(root);
        long bytes = 0, shallow = 0;
        int instances = 0, scannedEdges = 0;
        while (pending.TryDequeue(out int current))
        {
            graph.GetNode((dynamic)Enum.ToObject(indexType, current), node);
            int typeIndex = (int)node.TypeIndex;
            if (!matchesByType.TryGetValue(typeIndex, out bool selected))
            {
                selected = Name(type, node) == args[2];
                matchesByType.Add(typeIndex, selected);
            }
            if (exclude && selected) continue;

            int size = node.Size;
            if (size < 0) throw new InvalidDataException("Invalid object size in the heap graph");
            bytes += size;
            if (selected)
            {
                shallow += size;
                instances++;
            }
            for (int child = (int)node.GetFirstChildIndex(); child != -1; child = (int)node.GetNextChildIndex())
            {
                if (++scannedEdges > maxEdges) throw new InvalidDataException("Retained-size search exceeded the graph limit");
                if (child < 0 || child >= nodeCount) throw new InvalidDataException("Invalid heap reference");
                if (visited[child]) continue;
                visited[child] = true;
                pending.Enqueue(child);
            }
        }
        return (bytes, shallow, instances);
    }

    if (args[3] == "retained-size")
    {
        var before = Reachable(false);
        if (before.instances == 0) throw new InvalidDataException("No instances of this type are reachable in the recorded graph");
        var after = Reachable(true);
        Console.WriteLine(JsonSerializer.Serialize(new {
            instances = before.instances,
            shallow_bytes = before.shallow,
            retained_bytes = before.bytes - after.bytes
        }));
        return 0;
    }

    while (queue.TryDequeue(out int current))
    {
        graph.GetNode((dynamic)Enum.ToObject(indexType, current), node);
        if (Name(type, node) == args[2])
        {
            var path = new List<string>();
            int cursor = current;
            for (; cursor != -1 && path.Count < maxDepth; cursor = parent[cursor])
            {
                graph.GetNode((dynamic)Enum.ToObject(indexType, cursor), pathNode);
                path.Add(Name(pathType, pathNode));
            }
            if (cursor != -1) truncated = true;
            else
            {
                path.Reverse();
                var candidate = path.ToArray();
                if (seen.Add(JsonSerializer.Serialize(candidate))) paths.Add(candidate);
                if (paths.Count >= maxPaths) { truncated = true; break; }
            }
        }
        for (int child = (int)node.GetFirstChildIndex(); child != -1; child = (int)node.GetNextChildIndex())
        {
            if (++edges > maxEdges) { truncated = true; break; }
            if (child < 0 || child >= nodeCount) throw new InvalidDataException("Invalid heap reference");
            if (parent[child] != -2) continue;
            parent[child] = current;
            queue.Enqueue(child);
        }
        if (edges > maxEdges) break;
    }

    Console.WriteLine(JsonSerializer.Serialize(new { paths, truncated, nodes = nodeCount }));
    return 0;
}
catch (Exception error)
{
    Console.Error.WriteLine(error.GetBaseException().Message);
    return 2;
}
"#;

pub(super) enum HeapAnalysis {
    Paths,
    RetainedSize,
}

pub(super) async fn heap_analysis(root: &Path, id: &str, object_type: &str, analysis: HeapAnalysis) -> Result<Value> {
    use std::time::Duration;
    ensure!(!object_type.is_empty() && object_type.len() <= 4096
        && !object_type.chars().any(char::is_control), "Invalid heap object type");
    let root = root.to_owned();
    let run_id = id.to_owned();
    let selected = object_type.to_owned();
    let stage = tokio::task::spawn_blocking(move || {
        let record = store::load(&root, &run_id)?;
        let report = record.report.context("This run has no retained profile")?;
        ensure!(report.format == "dotnet-heapstat"
            && report.threads.iter().any(|scope| scope.rows.iter().any(|row| row.frame.name == selected)),
            "Choose an object type present in a managed heap report");
        let (_, mut original) = original_recording(&root, &run_id)?;
        let stage = tempfile::tempdir()?;
        let mut input = std::fs::File::create(stage.path().join("heap.gcdump"))?;
        std::io::copy(&mut original, &mut input)?;
        std::fs::write(stage.path().join("HeapPaths.cs"), DOTNET_HEAP_PATHS)?;
        std::fs::write(stage.path().join("NuGet.Config"), "<configuration><packageSources><clear /></packageSources></configuration>")?;
        Ok::<_, anyhow::Error>(stage)
    }).await??;
    let host = process_tool_host();
    let dotnet = host.executable("dotnet").context("Install the .NET 10 SDK to read heap paths")?;
    let collector = host.executable("dotnet-gcdump").context("Install dotnet-gcdump as a .NET tool to read heap paths")?;
    let collector_path = collector.to_str().context("Collector path must be UTF-8")?.to_owned();
    let version = tokio::time::timeout(Duration::from_secs(5),
        crate::coverage::execute(&[collector_path, "--version".into()], stage.path(), None))
        .await.context("Timed out identifying dotnet-gcdump")??;
    ensure!(version.code == Some(0), "Could not identify dotnet-gcdump");
    let version = version.text.trim().split('+').next().unwrap_or_default();
    ensure!(!version.is_empty() && version.as_bytes()[0].is_ascii_digit()
        && version.bytes().all(|byte| byte.is_ascii_alphanumeric() || matches!(byte, b'.' | b'-')),
        "dotnet-gcdump returned an unsupported package version");
    let tools = collector.parent().context("Cannot locate the dotnet-gcdump tool directory")?
        .join(".store").join("dotnet-gcdump").join(version).join("dotnet-gcdump").join(version).join("tools");
    let mut assemblies: Vec<_> = std::fs::read_dir(tools)
        .context("Heap paths require the global or tool-path installation of dotnet-gcdump")?
        .filter_map(Result::ok).map(|entry| entry.path().join("any/dotnet-gcdump.dll"))
        .filter(|file| file.is_file()).collect();
    ensure!(assemblies.len() == 1, "Cannot locate an unambiguous dotnet-gcdump reader assembly");
    let assembly = assemblies.pop().unwrap().canonicalize()?;
    let argv = vec![
        dotnet.to_str().context("SDK path must be UTF-8")?.into(),
        "run".into(), "--disable-build-servers".into(), "--file".into(), "HeapPaths.cs".into(), "--".into(),
        assembly.to_str().context("Heap reader path must be UTF-8")?.into(),
        "heap.gcdump".into(), object_type.into(),
        match analysis {
            HeapAnalysis::Paths => "paths",
            HeapAnalysis::RetainedSize => "retained-size",
        }.into(),
    ];
    let result = tokio::time::timeout(Duration::from_secs(45),
        crate::coverage::execute_report_export(&argv, stage.path())).await.context("Heap analysis timed out")??;
    ensure!(result.code == Some(0), "Could not analyze the recorded heap: {}", result.text.trim());
    let raw = result.report_stdout.context("Heap reader did not return an analysis")?;
    match analysis {
        HeapAnalysis::Paths => {
            #[derive(Deserialize)]
            struct SearchResult { paths: Vec<Vec<String>>, truncated: bool }
            let report: SearchResult = serde_json::from_str(&raw).context("Invalid heap path report")?;
            Ok(json!({"run":id,"type":object_type,"paths":report.paths,"truncated":report.truncated}))
        }
        HeapAnalysis::RetainedSize => {
            #[derive(Deserialize)]
            struct RetainedSize { instances: u64, shallow_bytes: u64, retained_bytes: u64 }
            let report: RetainedSize = serde_json::from_str(&raw).context("Invalid retained-size report")?;
            ensure!(report.instances > 0 && report.retained_bytes >= report.shallow_bytes,
                "Invalid retained size for the selected type");
            Ok(json!({"run":id,"type":object_type,"instances":report.instances,
                "shallow_bytes":report.shallow_bytes,"retained_bytes":report.retained_bytes}))
        }
    }
}

pub(super) fn endpoint_providers() -> Value {
    use hick_plugins::{Interface, InterfaceKind, registry};
    let providers: Vec<_> = registry().languages(InterfaceKind::EndpointProfiling).filter_map(|language| {
        let Interface::EndpointProfiling { label, profiles } =
            registry().interface(language, InterfaceKind::EndpointProfiling)? else { return None };
        let profiles: Vec<_> = profiles.iter().map(|recipe| {
            json!({"id":recipe.id,"label":recipe.label,"timed":recipe.duration_parameter.is_some()})
        }).collect();
        Some(json!({"language":language,"label":label,"profiles":profiles}))
    }).collect();
    json!({"providers":providers})
}

fn local_profile_origin(input: &str) -> Result<reqwest::Url> {
    use reqwest::Url;
    let url = Url::parse(input).context("Use a loopback HTTP origin such as http://127.0.0.1:6060")?;
    ensure!(url.scheme() == "http"
        && matches!(url.host_str(), Some("127.0.0.1" | "[::1]"))
        && url.username().is_empty() && url.password().is_none()
        && url.path() == "/" && url.query().is_none() && url.fragment().is_none(),
        "Use a loopback HTTP origin such as http://127.0.0.1:6060");
    Ok(url)
}

pub(super) struct EndpointPlan {
    url: reqwest::Url,
    recipe: &'static hick_plugins::EndpointProfiler,
    seconds: u64,
}

pub(super) fn plan_endpoint(request: &Request, run: &mut Record) -> Result<EndpointPlan> {
    use hick_plugins::{Interface, InterfaceKind, registry};
    let language = request.language.as_deref().context("Choose a service profiler")?;
    let Some(Interface::EndpointProfiling { profiles, .. }) =
        registry().interface(language, InterfaceKind::EndpointProfiling)
    else { bail!("Service profiling is unavailable for that language"); };
    let id = request.profile.as_deref().context("Choose a service profile")?;
    let recipe = profiles.iter().find(|recipe| recipe.id == id).context("Unknown service profile")?;
    let origin = local_profile_origin(request.url.as_deref().context("Enter a loopback HTTP origin")?)?;
    let mut url = origin.clone();
    url.set_path(recipe.path);
    let seconds = if let Some(parameter) = recipe.duration_parameter {
        let seconds = request.seconds.unwrap_or(5);
        ensure!((1..=30).contains(&seconds), "Choose a capture duration from 1 to 30 seconds");
        url.query_pairs_mut().append_pair(parameter, &seconds.to_string());
        seconds
    } else {
        ensure!(request.seconds.is_none(), "This profile captures a snapshot");
        0
    };
    run.identity.collector = recipe.collector.into();
    run.identity.configuration = recipe.id.into();
    run.identity.scope = format!("endpoint:{origin}{}", recipe.path);
    run.environment["profile"] = json!(recipe.id);
    Ok(EndpointPlan { url, recipe, seconds })
}

pub(super) async fn capture_endpoint(plan: EndpointPlan, run: &mut Record) -> Result<()> {
    use std::time::Duration;
    let EndpointPlan { url, recipe, seconds } = plan;
    let mut response = reqwest::Client::builder()
        .no_proxy()
        .redirect(reqwest::redirect::Policy::none())
        .timeout(Duration::from_secs(seconds + 5))
        .build()?.get(url).send().await.context("Could not reach the local profiling handler")?;
    ensure!(response.status().is_success(), "The local profiling handler returned HTTP {}", response.status().as_u16());
    const LIMIT: usize = 24 * 1024 * 1024;
    ensure!(response.content_length().is_none_or(|size| size <= LIMIT as u64), "Service profile exceeds 24 MiB");
    let mut bytes = Vec::new();
    while let Some(chunk) = response.chunk().await? {
        ensure!(bytes.len() + chunk.len() <= LIMIT, "Service profile exceeds 24 MiB");
        bytes.extend_from_slice(&chunk);
    }
    let format = recipe.format;
    let report = tokio::task::spawn_blocking(move || parse_profile_bytes(format, bytes)).await??;
    let preferred = report.threads.iter().position(|scope| scope.aggregation == recipe.aggregation)
        .context("The profiling handler did not return the selected measurement")?;
    run.environment["preferred_scope"] = json!(preferred);
    run.report = Some(report);
    run.status = "completed".into();
    Ok(())
}

pub(super) fn process_providers() -> Value {
    let host = process_tool_host();
    let mut providers = std::collections::BTreeMap::new();
    let mut languages: Vec<_> = hick_plugins::registry()
        .languages(hick_plugins::InterfaceKind::ProcessProfiling).collect();
    languages.sort_unstable();
    for language in languages {
        if let Some((label, _, profiles)) = hick_plugins::process_profiling(language) {
            providers.entry(label).or_insert((language, profiles));
        }
    }
    json!({"providers": providers.into_iter().map(|(label, (language, profiles))| {
        let profiles: Vec<_> = profiles.iter().map(|recipe| {
            let missing_tools: Vec<_> = process_tool_paths(recipe, &host).into_iter()
                .filter_map(|(name, path)| path.is_none().then_some(name)).collect();
            json!({"id":recipe.id, "label":recipe.label, "missing_tools":missing_tools})
        }).collect();
        json!({"language":language, "label":label, "profiles":profiles})
    }).collect::<Vec<_>>()})
}

pub(super) fn process_targets(language: &str) -> Result<Value> {
    let Some((_, discover, _)) = hick_plugins::process_profiling(language) else {
        return Ok(json!({"available":false, "processes":[]}));
    };
    Ok(json!({"available":true, "processes":discover(None)?}))
}

fn check_process(target: &ProcessTarget) -> Result<hick_plugins::RunningProcess> {
    let (_, discover, _) = hick_plugins::process_profiling(&target.language)
        .context("Running-process profiling is unavailable for that language on this host")?;
    discover(Some(target.pid))?.into_iter().find(|process| {
        process.pid == target.pid && process.start_time == target.start_time
    }).context("The selected process exited or changed. Refresh the running processes.")
}

#[cfg(target_os = "linux")]
fn process_instance(process: &hick_plugins::RunningProcess) -> Option<String> {
    use sha2::{Digest, Sha256};
    let boot = std::fs::read_to_string("/proc/sys/kernel/random/boot_id").ok()?;
    let namespace = std::fs::read_link(format!("/proc/{}/ns/pid", process.pid)).ok()?;
    let boot = boot.trim();
    if boot.is_empty() { return None; }
    let identity = format!("{boot}:{namespace:?}:{}:{}", process.pid, process.start_time);
    Some(hex::encode(Sha256::digest(identity.as_bytes())))
}

pub(super) fn plan_attach(root: &Path, request: &Request, run: &mut Record) -> Result<Plan> {
    let target = request.process.as_ref().context("Choose a running process")?;
    let process = check_process(target)?;
    let (_, _, profiles) = hick_plugins::process_profiling(&target.language)
        .context("Process sampler unavailable")?;
    let recipe = match request.profile.as_deref() {
        Some(id) => profiles.iter().find(|recipe| recipe.id == id)
            .with_context(|| format!("Unknown process profile {id}"))?,
        None => &profiles[0],
    };
    let paths = process_tool_paths(recipe, &process_tool_host());
    let missing: Vec<_> = paths.iter().filter_map(|(name, path)| path.is_none().then_some(*name)).collect();
    ensure!(missing.is_empty(), "Add these profiling tools to the Hickory host PATH: {}", missing.join(", "));
    let directory = store::dir(root)?.join(&run.id);
    std::fs::create_dir(&directory)?;
    let report = directory.join(recipe.report_name);
    let trace = directory.join(recipe.recording_name);
    let pid = process.pid.to_string();
    let render = |args: &[&str], recording: &str, seconds: u64| {
        let mut args = args.iter();
        let executable = args.next().and_then(|name| paths.get(name)?.clone());
        executable.into_iter().chain(args.map(|argument| {
            argument.replace("{pid}", &pid)
                .replace("{run}", &run.id)
                .replace("{seconds}", &seconds.to_string())
                .replace("{recording}", recording)
        })).collect::<Vec<_>>()
    };
    let raw_path = trace.to_string_lossy();
    use hick_plugins::ProcessCapture;
    let (export, session) = match recipe.capture {
        ProcessCapture::Streaming => (None, None),
        ProcessCapture::Snapshot(export) => (Some(export), None),
        ProcessCapture::Recording(session) => (Some(session.export), Some(session)),
    };
    let (argv, recording, export_argv, recording_session) = if let Some(export) = export {
        let argument = (export.recording_argument)(&trace)?;
        let seconds = session.map_or(0, |session| session.seconds);
        (
            render(recipe.argv, &argument, seconds),
            Some(trace.clone()),
            render(export.argv, &raw_path, seconds),
            session.map(|session| RecordingSession {
                stop_argv: render(session.stop_argv, &argument, seconds),
                seconds,
            }),
        )
    } else {
        (render(recipe.argv, &raw_path, 0), None, Vec::new(), None)
    };
    run.identity.collector = recipe.collector.into();
    // Keep the original configuration for the default CPU mode so prior captures
    // remain comparable. Other modes have distinct measurement semantics.
    run.identity.configuration = if recipe.id == "cpu" {
        "external process sampling".into()
    } else {
        format!("external process sampling ({})", recipe.id)
    };
    run.environment["profile"] = json!(recipe.id);
    run.identity.scope = format!("process:{}:{}:{}", target.language, pid, process.start_time);
    #[cfg(target_os = "linux")]
    if let Some(instance) = process_instance(&process) {
        run.environment["process_instance"] = json!(instance);
    }
    run.environment["process"] = json!(process);
    let report_path = relative(root, &report);
    Ok(Plan {
        report,
        profile: Profile {
            argv,
            format: recipe.format.into(),
            report: report_path,
            collector: recipe.collector.into(),
            version: String::new(),
            version_argv: render(recipe.version_argv, &raw_path, 0),
            finish: Vec::new(),
            accepts_arguments: false,
            test_selector: None,
            configurations: Vec::new(),
            launch: None,
        },
        recording,
        export_argv,
        arguments: Vec::new(),
        configuration: None,
        source_test: None,
        attachment: Some(target.clone()),
        recording_session,
    })
}

pub(super) fn start(root: PathBuf, project: PathBuf, mut run: Record, plan: Plan) -> Result<()> {
    let id = run.id.clone();
    spawn_profile(root.clone(), &id, move |stop| async move {
        let result = collect(&root, &project, &mut run, plan, stop).await;
        (run, result)
    });
    Ok(())
}

pub(super) fn start_endpoint(root: PathBuf, mut run: Record, plan: EndpointPlan) {
    let id = run.id.clone();
    spawn_profile(root, &id, move |mut stop| async move {
        let result = tokio::select! {
            biased;
            _ = &mut stop => {
                run.status = "cancelled".into();
                run.environment["stop_requested"] = json!(true);
                Ok(())
            }
            result = capture_endpoint(plan, &mut run) => result,
        };
        (run, result)
    });
}

fn spawn_profile<F>(root: PathBuf, id: &str, work: impl FnOnce(oneshot::Receiver<()>) -> F)
where
    F: std::future::Future<Output = (Record, Result<()>)> + Send + 'static,
{
    let session = key(&root, id);
    let (tx, rx) = oneshot::channel();
    sessions().lock().unwrap().insert(session.clone(), Some(tx));
    let task = work(rx);
    tokio::spawn(async move {
        let (mut run, result) = task.await;
        if let Err(error) = tokio::task::spawn_blocking(move || store::finish(&root, &mut run, result)).await {
            log::error!("Could not finish profile: {error}");
        }
        sessions().lock().unwrap().remove(&session);
    });
}
</storycode:copy>
<a id="f-7c2a7d2033c5-collect"></a>
### `collect`

Preserve the exported samples after a user stop. Even if the collector
exits successfully, the record is partial because the workload ended early.
A missing export still fails through the existing unavailable path. EventPipe
needs a live application during export, so its provider interrupts the
collector before the host cleans up remaining descendants.

For an already-running process, a streaming sampler owns its collector process.
A runtime-managed recorder instead starts a named recording inside the selected
process. Recheck the process identity before sending its stop command, and give
the recording a runtime-enforced duration so it expires if the Hickory session
ends. A one-shot snapshot owns the collector and exports its artifact only
after successful collection. A cancelled snapshot supplies no measurements.
All three recipes retain their native report format and collector output.

A discovered target builds through its language recipe after an explicit start.
Launch the artifact returned by the build so the collector samples the app
process. Both discovered and explicit targets use the same report pipeline.

<storycode:copy id="f-7c2a7d2033c5-collect">
fn parse_artifact(root: &Path, report: &Path, format: &str) -> Result<hick_profile::Report> {
    use std::io::Read;
    let path = safe_path(root, &relative(root, report)).context("Collector did not produce a profile report")?;
    ensure!(path.is_file(), "Profile report must be a regular file");
    let limit = if format == "pprof" { 24 * 1024 * 1024 } else { 32 * 1024 * 1024 };
    let mut bytes = Vec::new();
    std::fs::File::open(path)?.take(limit + 1).read_to_end(&mut bytes)?;
    ensure!(bytes.len() as u64 <= limit, "Profile report exceeds {} MiB", limit / (1024 * 1024));
    parse_profile_bytes(format, bytes)
}

fn parse_profile_bytes(format: &str, bytes: Vec<u8>) -> Result<hick_profile::Report> {
    use base64::Engine;
    let raw = if format == "pprof" {
        base64::engine::general_purpose::STANDARD.encode(bytes)
    } else {
        String::from_utf8(bytes).context("Profile report must be UTF-8")?
    };
    hick_profile::parse(format, &raw)
}

#[cfg(unix)]
async fn collect_vstest(
    root: &Path,
    run: &mut Record,
    launch: &ProjectLaunch,
    cwd: &Path,
    plan: &Plan,
    stop: &mut oneshot::Receiver<()>,
) -> Result<crate::coverage::Output> {
    use crate::test_debug_sessions::{prepare_vstest_assembly_for, VstestBuildOptions, VstestHelpers};

    let ProjectProgram::VstestHost { framework } = &launch.program else {
        bail!("Expected a VSTest launch recipe");
    };
    let options = VstestBuildOptions {
        framework: framework.as_deref(),
        configuration: plan.configuration.as_deref().or_else(|| plan.profile.configurations.first().copied()),
    };

    // A private short path also fits Unix socket address limits when the
    // workspace is deeply nested.
    let socket_dir = tempfile::Builder::new().prefix("hick-trace-").tempdir()?;
    let port = socket_dir.path().join("port");
    let port = port.to_str().context("Diagnostic port path must be UTF-8")?;
    ensure!(!port.contains([',', ';']), "Diagnostic port path contains a separator");
    let scratch = plan.report.parent().context("Profile scratch directory unavailable")?;
    let mut helpers = VstestHelpers::new();
    let prepare = prepare_vstest_assembly_for(&launch.manifest, scratch, &mut helpers, options, |argv| async move {
        let output = crate::coverage::execute_report_export(&argv, cwd).await?;
        ensure!(output.code == Some(0), "VSTest preparation failed: {}", output.text.trim());
        output.report_stdout.context("VSTest preparation did not return stdout")
    });
    let mut test = tokio::select! {
        prepared = prepare => prepared?,
        _ = &mut *stop => bail!("Profiling stopped while preparing the VSTest assembly"),
    }.context("The selected project is not a supported VSTest project")?;
    if let Some(source) = &plan.source_test {
        crate::serve::source_tests::check_saved_sources(root, &source.expected)
            .map_err(|error| anyhow::anyhow!("{}", error.detail()))?;
        ensure!(crate::serve::resource_inputs::RootIdentity::fingerprint(root).map_err(anyhow::Error::msg)?
            == source.workspace_id, "Workspace changed before starting the profiled test");
        test.extend(crate::test_debug_sessions::vstest_source_arguments(
            &source.path, source.line, &source.method, &source.hash,
        )?);
        test.extend(["--profile".into(), port.into()]);
    } else {
        test.extend(["--profile".into(), port.into()]);
        test.extend(plan.arguments.iter().cloned());
    }

    let trace: Vec<_> = plan.profile.argv.iter().map(|arg| arg.replace("{diagnostic-port}", port)).collect();
    run.environment["launch"] = json!({
        "argv":trace, "test_argv":test, "cwd":cwd,
        "framework":options.framework, "configuration":options.configuration,
    });
    let (stop_trace, trace_rx) = oneshot::channel();
    let (stop_tests, tests_rx) = oneshot::channel();
    let trace = crate::coverage::execute_collector_first(&trace, cwd, trace_rx);
    let tests = crate::coverage::execute(&test, cwd, Some(tests_rx));
    tokio::pin!(trace, tests);

    let (trace, tests, stopped) = tokio::select! {
        traces = &mut trace => {
            let tests = finish_profile_process(tests.as_mut(), stop_tests, stop, traces.as_ref().is_ok_and(|trace| trace.code == Some(0))).await;
            (traces, tests, false)
        }
        outcome = &mut tests => {
            let trace = finish_profile_process(trace.as_mut(), stop_trace, stop, outcome.is_ok()).await;
            (trace, outcome, false)
        }
        _ = &mut *stop => {
            let _ = stop_tests.send(());
            let _ = stop_trace.send(());
            let (trace, tests) = tokio::join!(&mut trace, &mut tests);
            (trace, tests, true)
        }
    };
    let trace = trace?;
    let tests = tests?;
    let text = format!("{}\n{}", tests.text, trace.text);
    if trace.code != Some(0) && !stopped {
        run.output = text;
        bail!("Could not collect the VSTest host's trace");
    }
    Ok(crate::coverage::Output {
        code: tests.code,
        stop_requested: stopped || tests.stop_requested || trace.stop_requested,
        text,
        report_stdout: None,
    })
}

#[cfg(unix)]
async fn finish_profile_process(
    mut process: std::pin::Pin<&mut impl std::future::Future<Output = Result<crate::coverage::Output>>>,
    sender: oneshot::Sender<()>,
    stop: &mut oneshot::Receiver<()>,
    wait_for_exit: bool,
) -> Result<crate::coverage::Output> {
    if wait_for_exit {
        tokio::select! {
            result = process.as_mut() => return result,
            _ = tokio::time::sleep(std::time::Duration::from_secs(10)) => {},
            _ = stop => {},
        }
    }
    let _ = sender.send(());
    process.await
}

// Runtime commands operate on a uniquely named, bounded recording. The stop action checks
// the selected process again, because a PID can be reused while the recording is running.
async fn collect_recording_session(
    plan: &Plan,
    session: &RecordingSession,
    cwd: &Path,
    mut stop: oneshot::Receiver<()>,
) -> Result<crate::coverage::Output> {
    use std::time::Duration;
    let target = plan.attachment.as_ref().context("Recording process is missing")?;
    let recording = plan.recording.as_ref().context("Recording destination is missing")?;
    let command = |argv| async move {
        tokio::time::timeout(Duration::from_secs(15), crate::coverage::execute(argv, cwd, None))
            .await.context("Runtime recording command timed out")?
    };
    check_process(target)?;
    let mut output = command(&plan.profile.argv).await?;
    ensure!(output.code == Some(0) && recording.is_file(), "Could not start runtime recording: {}", output.text.trim());

    let deadline = tokio::time::Instant::now() + Duration::from_secs(session.seconds + 2);
    let mut poll = tokio::time::interval(Duration::from_millis(500));
    loop {
        tokio::select! {
            request = &mut stop => {
                if request.is_ok() {
                    output.stop_requested = true;
                    if check_process(target).is_ok() {
                        let result = command(&session.stop_argv).await?;
                        output.text.push_str(&result.text);
                        output.code = result.code;
                    }
                }
                break;
            }
            _ = poll.tick() => {
                if check_process(target).is_err() || tokio::time::Instant::now() >= deadline {
                    break;
                }
            }
        }
    }
    ensure!(std::fs::metadata(recording).is_ok_and(|metadata| metadata.len() > 0),
        "Runtime recording produced no data: {}", output.text.trim());
    Ok(output)
}

async fn collect(
    root: &Path,
    project: &Path,
    run: &mut Record,
    mut plan: Plan,
    mut stop: oneshot::Receiver<()>,
) -> Result<()> {
    if !plan.profile.version_argv.is_empty() {
        let output = tokio::select! {
            _ = &mut stop => anyhow::bail!("Profiling stopped before launch"),
            output = crate::coverage::execute(&plan.profile.version_argv, project, None) => output,
        }.with_context(|| format!("Run {} --version; ensure the collector is on PATH", plan.profile.collector))?;
        ensure!(
            output.code == Some(0),
            "Profiler version failed: {}",
            output.text
        );
        run.identity.version = output.text.trim().into();
    }
    let mut cwd = project;
    let mut saved_entry = None;
    if let Some(launch) = &plan.profile.launch {
        if !matches!(launch.program, ProjectProgram::SelectedDirectory) {
            cwd = launch.manifest.parent().context("Profiling project has no directory")?;
        }
        let argument = match &launch.program {
            ProjectProgram::SelectedDirectory | ProjectProgram::VstestHost { .. } => None,
            ProjectProgram::Build { framework, artifact_argument } => {
                let mut on_output = |_| {};
                let artifact = tokio::select! {
                    _ = &mut stop => anyhow::bail!("Profiling stopped during build"),
                    artifact = hick_plugins::build::build_selected_project_with_configuration(
                        launch.language,
                        &launch.manifest,
                        root,
                        None,
                        framework.as_deref(),
                        plan.configuration.as_deref(),
                        &mut on_output,
                    ) => artifact,
                }?;
                Some(artifact_argument(&artifact)?)
            }
            ProjectProgram::SavedEntry(entry) => {
                let path = resolve_saved_entry(root, cwd, entry)?;
                let argument = path.to_str().context("Profiling entry must be UTF-8")?.to_owned();
                saved_entry = Some(path);
                Some(argument)
            }
        };
        if let Some(argument) = argument {
            plan.profile.argv.push(argument);
        }
        if !matches!(launch.program, ProjectProgram::VstestHost { .. }) {
            plan.profile.argv.append(&mut plan.arguments);
        }
        run.environment["launch"] = json!({
            "argv": plan.profile.argv,
            "cwd": cwd,
        });
    }
    if let Some(target) = &plan.attachment {
        check_process(target)?;
        run.environment["launch"] = json!({"argv":plan.profile.argv, "cwd":cwd});
    }
    let snapshot = plan.attachment.is_some() && plan.recording.is_some() && plan.recording_session.is_none();
    let collector_first = (plan.attachment.is_some() && !snapshot) || plan.profile.launch.as_ref()
        .is_some_and(|launch| launch.interrupt_collector_first);
    let test_host = plan.profile.launch.as_ref().filter(|launch| matches!(launch.program, ProjectProgram::VstestHost { .. }));
    let output = if let Some(session) = &plan.recording_session {
        collect_recording_session(&plan, session, cwd, stop).await?
    } else if let Some(launch) = test_host {
        #[cfg(unix)]
        { collect_vstest(root, run, launch, cwd, &plan, &mut stop).await? }
        #[cfg(not(unix))]
        { let _ = launch; bail!("VSTest profiling requires Unix diagnostic sockets"); }
    } else if collector_first {
        crate::coverage::execute_collector_first(&plan.profile.argv, cwd, stop).await?
    } else {
        crate::coverage::execute(&plan.profile.argv, cwd, Some(stop)).await?
    };
    run.output = output.text;
    let code = output.code;
    run.environment["stop_requested"] = json!(output.stop_requested);
    if snapshot {
        if output.stop_requested {
            run.status = "cancelled".into();
            return Ok(());
        }
        ensure!(code == Some(0), "Process snapshot failed: {}", run.output.trim());
    }
    if !plan.profile.finish.is_empty() {
        let finish = crate::coverage::execute(&plan.profile.finish, project, None).await?;
        run.output.push_str(&finish.text);
        ensure!(finish.code == Some(0), "Profile export failed");
    }
    let format = plan.profile.format.clone();
    let report = if let Some(recording) = &plan.recording {
        let checked = safe_path(root, &relative(root, recording)).context("Collector did not produce a recording")?;
        ensure!(checked == *recording && checked.is_file(), "Invalid profiler recording path");
        let name = checked.file_name().and_then(|name| name.to_str()).context("Invalid recording filename")?;
        let receipt_root = root.to_owned();
        let receipt_id = run.id.clone();
        let name = name.to_owned();
        let artifact = tokio::task::spawn_blocking(move || store::record_artifact(&receipt_root, &receipt_id, &name)).await??;
        let export = crate::coverage::execute_report_export(&plan.export_argv, cwd).await?;
        run.output.push_str(&export.text);
        ensure!(export.code == Some(0), "Profile export failed: {}", export.text.trim());
        let raw = export.report_stdout.context("Profile exporter did not return stdout")?;
        let report = tokio::task::spawn_blocking(move || hick_profile::parse(&format, &raw)).await??;
        run.recording = Some(artifact);
        report
    } else {
        let root = root.to_owned();
        let report = plan.report;
        tokio::task::spawn_blocking(move || parse_artifact(&root, &report, &format)).await??
    };
    let mut report = report;
    if report.format == "dotnet-heapstat" && run.output.contains("default lossy buffering") {
        report.limitations.push("The collector used lossy buffering. Large heaps can have incomplete measurements.".into());
    }
    let incomplete_trace = plan.profile.collector == "dotnet-trace"
        && run.output.contains("Detected a potentially broken trace");
    if incomplete_trace {
        report.limitations.push("dotnet-trace reported incomplete stack data. Method symbols and caller paths may be missing.".into());
    }
    run.report = Some(report);
    if plan.profile.format == "chrome-cpu" && let Some(entry) = &saved_entry {
        resolve::map_saved_entry(root, run, entry);
    }
    resolve::bind(root, run, None)?;
    run.status = if code == Some(0) && !output.stop_requested && !incomplete_trace {
        "completed"
    } else {
        "partial"
    }
    .into();
    run.environment["process_exit_code"] = json!(code);
    Ok(())
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/performance/native.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/performance/native.rs"><storycode:paste select="#f-7c2a7d2033c5-Profile"/><storycode:paste select="#f-7c2a7d2033c5-Plan"/><storycode:paste select="#f-7c2a7d2033c5-Sessions"/><storycode:paste select="#f-7c2a7d2033c5-sessions"/><storycode:paste select="#f-7c2a7d2033c5-key"/><storycode:paste select="#f-7c2a7d2033c5-active"/><storycode:paste select="#f-7c2a7d2033c5-stop"/><storycode:paste select="#f-7c2a7d2033c5-config"/><storycode:paste select="#f-7c2a7d2033c5-plan"/><storycode:paste select="#f-7c2a7d2033c5-start"/><storycode:paste select="#f-7c2a7d2033c5-collect"/></storycode:file>

</storycode:doc>
