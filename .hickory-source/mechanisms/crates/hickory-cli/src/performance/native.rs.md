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
    #[serde(skip_deserializing, skip_serializing_if = "Vec::is_empty")]
    pub configurations: Vec<&'static str>,
    #[serde(skip)]
    build: Option<ProjectBuild>,
}

#[derive(Debug, Clone, Serialize)]
struct ProjectBuild {
    language: &'static str,
    manifest: PathBuf,
    framework: Option<String>,
    #[serde(skip)]
    recipe: &'static hick_plugins::ProjectProfiler,
}
</storycode:copy>
<a id="f-7c2a7d2033c5-Plan"></a>
### `Plan`

<storycode:copy id="f-7c2a7d2033c5-Plan">
pub(super) struct Plan {
    profile: Profile,
    report: PathBuf,
    arguments: Vec<String>,
    configuration: Option<String>,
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
            let Some((language, recipe)) = hick_plugins::project_profiler(&path) else {
                continue;
            };
            if !entry.file_type().is_ok_and(|kind| kind.is_file()) {
                continue;
            }
            let relative_manifest = relative(root, &path);
            let frameworks = std::fs::read_to_string(&path)
                .map(|source| (recipe.frameworks)(&source))
                .unwrap_or_default();
            let frameworks = if frameworks.is_empty() {
                vec![None]
            } else {
                frameworks.into_iter().map(Some).collect()
            };
            for framework in frameworks {
                let label = match &framework {
                    Some(framework) => format!("{}: {relative_manifest} ({framework})", recipe.label),
                    None => format!("{}: {relative_manifest}", recipe.label),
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
                    configurations: recipe.configurations.to_vec(),
                    build: Some(ProjectBuild {
                        language,
                        manifest: path.clone(),
                        framework,
                        recipe,
                    }),
                });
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

<storycode:copy id="f-7c2a7d2033c5-plan">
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
    ensure!(
        request.arguments.is_empty() || original.build.is_some(),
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
    ensure!(!original.argv.is_empty(), "Empty profiling command");
    ensure!(
        ["chrome-cpu", "speedscope", "cprofile-json", "firefox"]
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
    run.identity.configuration = if let Some(build) = &original.build {
        run.identity.scope = relative(root, build.manifest.parent().context("Profiling project has no directory")?);
        let mut profile = original.clone();
        profile.configurations.clear();
        let mut identity = json!({
            "manifest": relative(root, &build.manifest),
            "language": build.language,
            "framework": build.framework,
            "profile": profile,
            "arguments": request.arguments,
        });
        if let Some(configuration) = request.configuration.as_deref()
            && build.recipe.configurations.first() != Some(&configuration)
        {
            identity["configuration"] = json!(configuration);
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
        }
    }
    Ok(Plan {
        profile,
        report,
        arguments: request.arguments.clone(),
        configuration: request.configuration.clone(),
    })
}
</storycode:copy>
<a id="f-7c2a7d2033c5-start"></a>
### `start`

<storycode:copy id="f-7c2a7d2033c5-start">
pub(super) fn start(root: PathBuf, project: PathBuf, mut run: Record, plan: Plan) -> Result<()> {
    let (tx, rx) = oneshot::channel();
    sessions()
        .lock()
        .unwrap()
        .insert(key(&root, &run.id), Some(tx));
    tokio::spawn(async move {
        let result = collect(&root, &project, &mut run, plan, rx).await;
        store::finish(&root, &mut run, result);
        sessions().lock().unwrap().remove(&key(&root, &run.id));
    });
    Ok(())
}
</storycode:copy>
<a id="f-7c2a7d2033c5-collect"></a>
### `collect`

Preserve the exported samples after a user stop. Even if the collector
exits successfully, the record is partial because the workload ended early.
A missing export still fails through the existing unavailable path. EventPipe
needs a live application during export, so its provider interrupts the
collector before the host cleans up remaining descendants.

A discovered target builds through its language recipe after an explicit start.
Launch the artifact returned by the build so the collector samples the app
process. Both discovered and explicit targets use the same report pipeline.

<storycode:copy id="f-7c2a7d2033c5-collect">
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
    if let Some(build) = &plan.profile.build {
        let mut on_output = |_| {};
        let artifact = tokio::select! {
            _ = &mut stop => anyhow::bail!("Profiling stopped during build"),
            artifact = hick_plugins::build::build_selected_project_with_configuration(
                build.language,
                &build.manifest,
                root,
                None,
                build.framework.as_deref(),
                plan.configuration.as_deref(),
                &mut on_output,
            ) => artifact,
        }?;
        plan.profile.argv.push((build.recipe.artifact_argument)(&artifact)?);
        plan.profile.argv.extend(plan.arguments);
        cwd = build.manifest.parent().context("Profiling project has no directory")?;
        run.environment["launch"] = json!({
            "argv": plan.profile.argv,
            "cwd": cwd,
        });
    }
    let collector_first = plan.profile.build.as_ref()
        .is_some_and(|build| build.recipe.interrupt_collector_first);
    let output = if collector_first {
        crate::coverage::execute_collector_first(&plan.profile.argv, cwd, stop).await?
    } else {
        crate::coverage::execute(&plan.profile.argv, cwd, Some(stop)).await?
    };
    run.output = output.text;
    let code = output.code;
    run.environment["stop_requested"] = json!(output.stop_requested);
    if !plan.profile.finish.is_empty() {
        let finish = crate::coverage::execute(&plan.profile.finish, project, None).await?;
        run.output.push_str(&finish.text);
        ensure!(finish.code == Some(0), "Profile export failed");
    }
    let path = safe_path(root, &relative(root, &plan.report))?;
    ensure!(
        std::fs::metadata(&path)?.len() <= 32 * 1024 * 1024,
        "Profile too large"
    );
    let raw = std::fs::read_to_string(path)?;
    run.report = Some(hick_profile::parse(&plan.profile.format, &raw)?);
    resolve::bind(root, run, None)?;
    run.status = if code == Some(0) && !output.stop_requested {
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
