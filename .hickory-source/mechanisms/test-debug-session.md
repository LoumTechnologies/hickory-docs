<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Prepare a source-test runner inside the existing debugger

For maintainers changing runtime preparation without giving a renderer command authority. The service owns saved admission; the existing registry owns adapter/session lifecycle.

## Retain immutable selected inputs

The engine carries the selected target, compiler state and checked authors across slow adapter preparation. A rendered menu does not choose a program or runner command.

A runner that prepares an existing host starts in a separate owned process group.
Accept one bounded protocol record and confirm that the PID is still in that
group before handing it to the debugger. Send the runner its acknowledgement
after debugger setup. A failed acknowledgement reaps the session. The registry
holds the helper and its protocol stream while the session is live.

For VSTest, MSBuild identifies the test assembly and SDK console for the
selected project. Build the project and the helper into separate temporary
directories. The source-side project remains the working directory so SDK
selection follows that project. Check the selected source after compilation,
then recheck saved contributors before attaching. Passing the native case
through the helper keeps adapter selection and breakpoint mapping shared
with the other test providers.

<ui:copy id="test-debug-session-inputs">
use crate::debug_sessions::{Live, Registry};
use hick_dap::{BreakpointStatus, BuildOutput, Launch, Mapping};
use std::{collections::BTreeMap, sync::Arc};

/// Saved compiler inputs and target, selected by engine admission rather than UI argv.
pub(crate) struct TestLaunch {
    pub workspace: PathBuf,
    pub workspace_id: String,
    pub runtime_manifest: Option<(String, String)>,
    pub target_framework: Option<String>,
    pub target_line: u32,
    pub target_character: u32,
    pub target_hash: String,
    pub open_sources: BTreeMap<String, String>,
    pub input: PathBuf,
    pub input_source: String,
    pub expected_sources: BTreeMap<String, String>,
    pub source_texts: BTreeMap<String, String>,
    pub construction: Option<(hick_lsp::document::HickDocumentState, PathBuf)>,
    pub target: String,
    pub language: String,
    pub filter: String,
}
</ui:copy>

## Prepare runtime inputs and recheck before the adapter starts

Plain tests run in their source-side project. Compiler outputs are materialized only in an owned scratch runtime. Keep compiler origin roots independent from the chosen observed author, use the provider module launch, and recheck every saved contributor after adapter preparation. The existing registry retains Stop, scope and cleanup authority.

A selected JVM method uses its existing Surefire or Gradle filter in a forked JVM.
Gradle receives an isolated init script for the selected Test task. Before
configuring its worker, compare the task's evaluated build file to the saved
script from admission. Settings plugins can change that association at runtime.
Forward both runner output streams during preparation so a refusal from Gradle
can reach the debugger's output. If the single-use daemon starts its own Unix
group, the engine checks its parent against the owned Gradle client before
accepting or stopping it.
The JDWP callback supplies the dynamic loopback port through a private
handoff file. The engine verifies the callback's JVM still belongs to the
owned runner group, then rechecks the saved build files and sources before
configuring breakpoints. The retained debugger owns the runner and the Java
adapter host until Stop or cleanup. The live Gradle witness also sends a
different saved script with the same task and checks that the worker never
suspends and the refusal reaches debugger output.
After attachment the runner's two stream readers keep feeding the session.
The live Maven and Gradle witnesses continue from passing and failing
methods and check the build summary and runner's process exit. A worker
can exit cleanly while the build tool reports a failed assertion.

Ruby reuses the Minitest command and preloads the debug gem before the test
script starts. The gem opens a socket in a directory owned by the engine.
Connect once, configure the source-bound breakpoints, and let the adapter
resume the suspended test after configuration. The runner retains both
output streams and its actual process exit.

A constructed JVM test is previewed from the nearest captured build file.
Select the actual Maven or Gradle runner only after materialization. Check
that the build file still matches admission, and bind the Gradle settings
and any wrapper inputs to their captured bytes. Use the physical workspace to locate
the installed Java debug tools. Inside the retained temporary runtime,
keep JDT’s data beside the generated project so the importer can see the
build. This gives Kotlin watch evaluation the imported source set while
keeping generated files, indexes and test outputs private.

For Go, compile the package into a private test binary without executing it.
Resolve the package with Go's build configuration, then inspect the compiled
symbols so an external test with the same name cannot widen the selection.
Delve launches only the verified binary and receives the existing source
mapping, including when the package came from a literate construction.

For Jest, keep test execution in the same Node process as the debugger.
The private bootstrap reads its runner from the saved package and checks the
file and case-sensitive name filter using the same native selection as Run.
Putting the bootstrap and Jest cache in the private runtime preserves the
user's project layout.

Vitest runs the selected specification in one Node fork. A private setup
file opens a loopback inspector on a dynamic port and waits for the debugger
before user setup and test bodies execute. The engine accepts the handoff
only while the reported worker belongs to its runner's process group. The
same runner lifetime delivers output and owns cleanup on Continue or Stop.

When profiling selects a target framework or configuration, use the same
MSBuild properties to resolve the assembly and to build it. Verify that the
selected framework belongs to the project's evaluated target list before
passing the resulting assembly to VSTest.

A project can use MSBuild's cross-targeting syntax with one framework. Probe
that framework specifically before trusting the test-project flag or assembly
path, and carry the same selection into the build. Projects with several
frameworks still require an explicit choice.

<ui:copy id="test-debug-session-launch">
pub(crate) async fn start_test_with_sources(
    registry: &Registry,
    launch: TestLaunch,
    sources: &[hick_dap::SourceBreakpoints],
    on_build: &mut (dyn FnMut(BuildOutput) + Send),
) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
    registry.ensure_session_namespace()?;
    require_saved_test_workspace(&launch.workspace, &launch.workspace_id)?;
    let root_identity = launch.workspace_id.clone();
    let (root, mut scratch, program) = prepare_test_target(&launch)?;
    let mapping = if let Some((state, entry)) = &launch.construction {
        Mapping::for_state(entry, state, &root)?
            .with_primary_source(&launch.input, &launch.input_source)?
    } else {
        Mapping::identity(&launch.input).with_plain_sources(
            &launch.workspace,
            launch.source_texts.iter().map(|(path, text)| (path.as_str(), text.as_bytes())),
        )
    };
    if let Some((relative, expected)) = &launch.runtime_manifest {
        let manifest = root.join(relative);
        let bytes = std::fs::read(&manifest)?;
        anyhow::ensure!(
            crate::serve::source_tests::digest(&bytes) == *expected,
            "The test project manifest changed before preparation"
        );
    }
    // Re-read materialized JVM inputs through normal provider planning.
    // Its optional manifest input is for a dry construction preview.
    let manifest = launch.construction.as_ref()
        .filter(|_| !matches!(launch.language.as_str(), "java" | "kotlin" | "ruby"))
        .and_then(|_| launch.runtime_manifest.as_ref())
        .map(|(relative, _)| root.join(relative));
    let mut plan = hick_plugins::testing::test_debug_command_with_manifest(
        &root,
        &program,
        &launch.filter,
        &launch.language,
        manifest.as_deref(),
    )
    .map_err(anyhow::Error::msg)?;
    #[cfg(unix)]
    if matches!(plan.preparation, Some(hick_plugins::testing::TestDebugPreparation::Jvm { .. })) {
        return start_jvm_test(registry, &launch, &root, scratch, plan, Arc::new(mapping), sources, on_build).await;
    }
    if matches!(plan.preparation, Some(hick_plugins::testing::TestDebugPreparation::RubyMinitest { .. })) {
        #[cfg(unix)]
        return start_ruby_test(registry, launch, &root, scratch, plan, Arc::new(mapping), sources, on_build).await;
        #[cfg(not(unix))]
        anyhow::bail!("Minitest Debug requires a Unix runtime.");
    }
    // Discover against the source-side project environment, including a
    // generated target whose host path does not exist. Language selection
    // remains based on the selected runtime target, not Markdown input.
    let host_target = launch.workspace.join(&launch.target);
    let adapter = hick_dap::adapter_for(&host_target, &launch.workspace)?;
    #[cfg(unix)]
    let mut node_runner = None;
    if let Some(hick_plugins::testing::TestDebugPreparation::NodeTestPackage { manifest, spec, inspector_worker }) = &plan.preparation {
        anyhow::ensure!(scratch.is_none(), "Node test Debug requires a saved physical project");
        let (admitted, hash) = launch.runtime_manifest.as_ref().context("Missing admitted Node package manifest")?;
        anyhow::ensure!(root.join(admitted) == *manifest && spec["manifest_hash"] == hash.as_str(),
            "The Node test package manifest changed after admission");
        let runtime = tempfile::tempdir()?;
        let entry = runtime.path().join("node-test-debug.mjs");
        std::fs::write(&entry, hick_plugins::testing::JAVASCRIPT_TEST_DRIVER)?;
        let mut spec = spec.clone();
        spec["artifacts"] = serde_json::json!(runtime.path());
        if *inspector_worker {
            #[cfg(unix)]
            {
                let record = runtime.path().join("vitest-inspector.json");
                spec["worker_record"] = serde_json::json!(record);
                let mut command = tokio::process::Command::new("node");
                command.current_dir(&plan.cwd).arg(&entry).arg(spec.to_string());
                node_runner = Some(PendingRunner::start(command, Some(&record)).await?);
            }
            #[cfg(not(unix))]
            anyhow::bail!("Vitest worker Debug requires a Unix runner");
        } else {
            plan.launch["args"] = serde_json::json!([spec.to_string()]);
        }
        plan.program = entry;
        scratch = Some(runtime);
    }
    if launch.language == "python"
        && let Some(python) = hick_project_env::python_interpreter(
            launch.input.parent().unwrap_or(&launch.workspace),
            &launch.workspace,
        )
    {
        plan.launch["python"] = serde_json::json!(python);
    }
    #[cfg(unix)]
    let dotnet_runner = if let Some(hick_plugins::testing::TestDebugPreparation::DotnetVSTest { project }) =
        &plan.preparation
    {
        if scratch.is_none() {
            scratch = Some(tempfile::tempdir()?);
        }
        on_build(BuildOutput::Note("Building the selected VSTest project".into()));
        Some(prepare_dotnet_runner(
            project, &program, launch.target_line, &launch.filter, &launch.target_hash, launch.target_framework.as_deref(),
            scratch.as_ref().unwrap().path(),
        ).await?)
    } else {
        None
    };
    if let Some(hick_plugins::testing::TestDebugPreparation::GoPackage { manifest, name }) = &plan.preparation {
        let (admitted, _) = launch.runtime_manifest.as_ref().context("Missing admitted go.mod")?;
        anyhow::ensure!(root.join(admitted) == *manifest, "The owning go.mod changed after admission");
        if scratch.is_none() {
            scratch = Some(tempfile::tempdir()?);
        }
        plan.program = prepare_go_test_binary(
            &plan.cwd, &program, manifest, name, &launch.target_hash,
            scratch.as_ref().unwrap().path(), true, on_build,
        ).await?;
    }
    let prepared_artifact =
        if let Some(hick_plugins::testing::TestDebugPreparation::RustCargo { filter }) =
            plan.preparation.take()
        {
            if scratch.is_none() {
                scratch = Some(tempfile::tempdir()?)
            }
            let target = scratch
                .as_ref()
                .unwrap()
                .path()
                .join(".hick-rust-test-target");
            std::fs::create_dir_all(&target)?;
            let selection = rust_test_source_proof::Selection::capture(
                &plan.program,
                launch.target_line,
                launch.target_character,
                &launch.target_hash,
                &filter,
                &plan.cwd,
            )?;
            let metadata_tool = rust_test_source_proof::MetadataTool::from_adapter(
                &adapter.adapter,
                &adapter.command,
            )?;
            Some(
                prepare_rust_selected_test_proven(
                    &mut plan,
                    &filter,
                    &target,
                    selection,
                    metadata_tool,
                    if launch.construction.is_none() {
                        Some((&launch.workspace, &launch.open_sources))
                    } else {
                        None
                    },
                    on_build,
                )
                .await?,
            )
        } else {
            None
        };
    // Adapter provisioning/build preparation can be slow. Recheck every
    // admitted author immediately before creating the runtime session.
    crate::serve::source_tests::check_saved_sources(
        &launch.workspace,
        &launch.expected_sources,
    )
    .map_err(|error| anyhow::anyhow!("{}", error.detail()))?;
    require_saved_test_workspace(&launch.workspace, &root_identity)?;
    if let Some((relative, expected)) = &launch.runtime_manifest {
        anyhow::ensure!(
            crate::serve::source_tests::digest(&std::fs::read(root.join(relative))?)
                == *expected,
            "The test project manifest changed during compiler preparation"
        );
    }
    if let Some(prepared) = &prepared_artifact {
        prepared.current()?
    }
    on_build(BuildOutput::Note(format!(
        "{} · {} provider · saved contributors checked; process outcome only",
        plan.title, plan.framework
    )));
    let runtime = Launch {
        function_breakpoints: Vec::new(),
        exception_filters: None,
        adapter: adapter.command,
        transport: adapter.transport,
        adapter_extra: adapter.launch_extra,
        multi_session: adapter.multi_session,
        program: plan.program,
        cwd: plan.cwd,
        extra: plan.launch,
    };
    let mapping = Arc::new(mapping);
    #[cfg(unix)]
    if let Some(runner) = dotnet_runner.or(node_runner) {
        return runner.attach(registry, runtime, mapping, sources, scratch).await;
    }
    let (session, statuses) = registry.start_runtime(runtime, mapping, &[], sources).await?;
    registry.register(session, scratch, statuses).await
}

pub(crate) fn go_test_symbol_locations(listing: &str) -> impl Iterator<Item = (&str, &Path)> {
    listing.lines().filter_map(|line| {
        let (symbol, path) = line.strip_prefix("TEXT ")?.split_once("(SB) ")?;
        Some((symbol.rsplit_once('.')?.1, Path::new(path)))
    })
}

pub(crate) async fn prepare_go_test_binary(
    cwd: &Path,
    source: &Path,
    manifest: &Path,
    name: &str,
    expected_hash: &str,
    scratch: &Path,
    debug: bool,
    on_build: &mut (dyn FnMut(BuildOutput) + Send),
) -> Result<PathBuf> {
    let source_current = || -> Result<()> {
        anyhow::ensure!(crate::serve::source_tests::digest(&std::fs::read(source)?) == expected_hash,
            "The Go test source changed during preparation");
        Ok(())
    };
    source_current()?;
    let mut list = tokio::process::Command::new("go");
    list.current_dir(cwd).args(["list", "-overlay=", "-json", "."]);
    let (metadata, _) = test_preparation_output(list).await.context("Resolving the Go test package")?;
    let package: serde_json::Value = serde_json::from_slice(&metadata)?;
    anyhow::ensure!(
        package.pointer("/Module/GoMod").and_then(serde_json::Value::as_str).map(Path::new) == Some(manifest),
        "Go resolved the test package to a different module"
    );
    let import_path = package["ImportPath"].as_str().context("Missing Go test package import path")?;
    let filename = source.file_name().and_then(|file| file.to_str()).context("Non-UTF-8 Go test filename")?;
    anyhow::ensure!(["TestGoFiles", "XTestGoFiles"].iter().any(|key| {
        package[*key].as_array().is_some_and(|files| files.iter().any(|file| file == filename))
    }), "Go excluded the selected file from this test build");

    let binary = scratch.join(if cfg!(windows) { "hick-go-test.exe" } else { "hick-go-test" });
    on_build(BuildOutput::Note("Compiling the selected Go test package".into()));
    let mut build = tokio::process::Command::new("go");
    build.current_dir(cwd).args(["test", "-c", "-overlay=", "-trimpath=false"]);
    if debug {
        build.arg("-gcflags=all=-N -l");
    }
    build.arg("-o").arg(&binary).arg(".");
    let (_, stderr) = test_preparation_output(build).await.context("Compiling the selected Go test package")?;
    for line in String::from_utf8_lossy(&stderr).lines() {
        on_build(BuildOutput::Err(line.to_owned()));
    }
    source_current()?;
    let symbol = format!(r"^(?:{}|{}_test)\.{}$", regex::escape(import_path), regex::escape(import_path), name);
    let mut objdump = tokio::process::Command::new("go");
    objdump.current_dir(cwd).args(["tool", "objdump", "-s", &symbol]).arg(&binary);
    let (listing, _) = test_preparation_output(objdump).await.context("Checking the compiled Go test identity")?;
    let listing = std::str::from_utf8(&listing)?;
    let mut declarations = go_test_symbol_locations(listing).map(|(_, path)| path);
    anyhow::ensure!(declarations.next() == Some(source) && declarations.next().is_none(),
        "The Go binary does not contain one unambiguous test at the selected source");
    Ok(binary)
}
#[cfg(unix)]
async fn start_ruby_test(
    registry: &Registry,
    launch: TestLaunch,
    root: &Path,
    scratch: Option<tempfile::TempDir>,
    plan: hick_plugins::testing::TestDebugCommand,
    mapping: Arc<Mapping>,
    breakpoints: &[hick_dap::SourceBreakpoints],
    on_build: &mut (dyn FnMut(BuildOutput) + Send),
) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
    use hick_plugins::testing::TestDebugPreparation;
    let Some(TestDebugPreparation::RubyMinitest { mut command, gemfile }) = plan.preparation else {
        anyhow::bail!("Missing Minitest debug preparation");
    };
    if let Some(gemfile) = &gemfile {
        let lock = gemfile.with_file_name("Gemfile.lock");
        for path in [gemfile, &lock] {
            let relative = path.strip_prefix(root)?.to_str().context("Non-UTF-8 Ruby dependency input")?;
            if let Some((state, _)) = &launch.construction {
                let hash = crate::serve::test_debug::captured_test_input_hash(state, relative).map_err(anyhow::Error::msg)?;
                anyhow::ensure!(crate::serve::source_tests::digest(&std::fs::read(path)?) == hash,
                    "A captured Ruby dependency input changed");
            } else {
                anyhow::ensure!(launch.expected_sources.contains_key(relative),
                    "The Ruby dependency input no longer matches admission");
            }
        }
    }
    let current = || -> Result<()> {
        require_saved_test_workspace(&launch.workspace, &launch.workspace_id)?;
        crate::serve::source_tests::check_saved_sources(&launch.workspace, &launch.expected_sources)
            .map_err(|error| anyhow::anyhow!(error.detail().to_owned()))?;
        anyhow::ensure!(crate::serve::source_tests::digest(&std::fs::read(&plan.program)?) == launch.target_hash,
            "The Ruby test source changed during preparation");
        Ok(())
    };
    current()?;
    let separator = command.argv.iter().position(|arg| arg == "--").context("Missing Ruby command separator")?;
    command.argv.insert(separator, "-rdebug/open".into());
    let mut process = tokio::process::Command::new(&command.argv[0]);
    process.args(&command.argv[1..]).current_dir(&command.cwd)
        .env("BUNDLE_FROZEN", "true");
    on_build(BuildOutput::Note("Starting the selected Minitest method with the Ruby debugger".into()));
    let runner = hick_debug::debug_sessions::prepare_ruby_runner(process).await?;
    current()?;
    let runtime = Launch {
        function_breakpoints: Vec::new(),
        exception_filters: None,
        adapter: Vec::new(),
        transport: hick_dap::Transport::Stdio,
        adapter_extra: serde_json::json!({}),
        multi_session: false,
        program: plan.program,
        cwd: command.cwd,
        extra: serde_json::json!({ "localfs": true, "nonstop": true }),
    };
    registry.attach_ruby_runner(runtime, runner, mapping, &[], breakpoints, scratch, None).await
}

#[cfg(unix)]
async fn start_jvm_test(
    registry: &Registry,
    launch: &TestLaunch,
    root: &Path,
    scratch: Option<tempfile::TempDir>,
    plan: hick_plugins::testing::TestDebugCommand,
    mapping: Arc<Mapping>,
    breakpoints: &[hick_dap::SourceBreakpoints],
    on_build: &mut (dyn FnMut(BuildOutput) + Send),
) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
    use hick_plugins::testing::{JvmTestDriver, TestDebugPreparation};
    let Some(TestDebugPreparation::Jvm { driver, command, source_root }) = plan.preparation else {
        anyhow::bail!("Missing JVM test preparation");
    };
    let (build, inputs) = match &driver {
        JvmTestDriver::Maven { pom, wrapper_inputs } => {
            (pom, wrapper_inputs.iter().flatten().cloned().collect::<Vec<_>>())
        }
        JvmTestDriver::Gradle { settings, script, .. } => {
            let mut inputs = vec![settings.clone(), script.clone()];
            if scratch.is_some() && let Some(wrapper) = command.argv.first().map(Path::new).filter(|path| path.is_absolute()) {
                inputs.push(wrapper.to_owned());
                let directory = settings.parent().context("Missing Gradle settings folder")?;
                for name in ["gradle-wrapper.properties", "gradle-wrapper.jar"] {
                    let path = directory.join("gradle/wrapper").join(name);
                    if path.symlink_metadata().is_ok() {
                        inputs.push(path);
                    }
                }
            }
            (script, inputs)
        }
    };
    if let Some((relative, _)) = &launch.runtime_manifest {
        anyhow::ensure!(root.join(relative) == *build, "The JVM build file selection changed after admission");
    }
    let mut captured_inputs = Vec::new();
    for path in inputs {
        let relative = path.strip_prefix(root)?.to_str().context("Non-UTF-8 JVM build input path")?;
        if let Some((state, _)) = &launch.construction {
            let hash = crate::serve::test_debug::captured_test_input_hash(state, relative).map_err(anyhow::Error::msg)?;
            captured_inputs.push((path, hash));
        } else {
            anyhow::ensure!(launch.expected_sources.contains_key(relative),
                "A JVM build input selection changed after admission");
        }
    }
    let current = || -> Result<()> {
        require_saved_test_workspace(&launch.workspace, &launch.workspace_id)?;
        crate::serve::source_tests::check_saved_sources(&launch.workspace, &launch.expected_sources)
            .map_err(|error| anyhow::anyhow!("{}", error.detail()))?;
        if let Some((relative, hash)) = &launch.runtime_manifest {
            anyhow::ensure!(&crate::serve::source_tests::digest(&std::fs::read(root.join(relative))?) == hash,
                "The JVM test build file changed during preparation");
        }
        for (path, hash) in &captured_inputs {
            anyhow::ensure!(&crate::serve::source_tests::digest(&std::fs::read(path)?) == hash,
                "A captured JVM build input changed during preparation");
        }
        anyhow::ensure!(crate::serve::source_tests::digest(&std::fs::read(&plan.program)?) == launch.target_hash,
            "The JVM test source changed during preparation");
        Ok(())
    };
    current()?;
    let private_workspace = scratch.as_ref().map(|runtime| {
        tempfile::Builder::new().prefix(".hick-jdtls-").tempdir_in(runtime.path())
            .map(tempfile::TempDir::keep)
    }).transpose()?;
    let prepared = hick_plugins::java_debug::prepare_attach(
        &plan.program, &plan.cwd, &launch.workspace, &source_root, private_workspace.as_deref(), on_build,
    ).await?;
    current()?;
    on_build(BuildOutput::Note(format!("Starting the selected {} test in a suspended JVM", plan.framework)));
    let (port, mut runner) = JvmTestRunner::start(command, driver, on_build).await?;
    current()?;
    runner.check_host()?;
    let runtime = Launch {
        function_breakpoints: Vec::new(),
        exception_filters: None,
        adapter: Vec::new(),
        transport: hick_dap::Transport::Attached(prepared.port),
        adapter_extra: serde_json::json!({}),
        multi_session: false,
        program: plan.program,
        cwd: plan.cwd,
        extra: serde_json::json!({}),
    };
    let output = runner.transcript.clone();
    registry.attach_java_runner(runtime, prepared, port, runner, output, mapping, breakpoints, scratch).await
}

#[cfg(unix)]
struct JvmTestRunner {
    process: Arc<std::sync::Mutex<TestProcess>>,
    pid: u32,
    host: u32,
    output: tokio::task::JoinHandle<()>,
    transcript: crate::debug_sessions::RunnerOutput,
    gradle_daemon_record: Option<PathBuf>,
    _handoff: tempfile::TempDir,
}
#[cfg(unix)]
impl Drop for JvmTestRunner {
    fn drop(&mut self) {
        self.output.abort();
        self.transcript.finish(None);
        if let Some(record) = &self.gradle_daemon_record
            && let Ok(group) = owned_gradle_group(record, self.pid)
            && group != self.pid as i32
        {
            // A single-use Gradle daemon starts a separate session. Keep
            // the client alive while verifying the daemon's parent and
            // removing its test worker group.
            unsafe { libc::kill(-group, libc::SIGKILL); }
        }
    }
}

#[cfg(unix)]
impl JvmTestRunner {
    async fn start(
        command: hick_plugins::testing::TestCommand,
        driver: hick_plugins::testing::JvmTestDriver,
        on_build: &mut (dyn FnMut(BuildOutput) + Send),
    ) -> Result<(std::num::NonZeroU16, Self)> {
        use hick_plugins::testing::JvmTestDriver;
        use std::os::unix::fs::PermissionsExt;
        use tokio::io::BufReader;
        let handoff = tempfile::tempdir()?;
        let helper = handoff.path().join("jdwp-ready");
        let helper_path = helper.to_str().context("The JVM handoff path is not UTF-8")?;
        anyhow::ensure!(helper_path.bytes().all(|byte| byte.is_ascii_alphanumeric() || b"/_-.".contains(&byte)),
            "The JVM handoff path must be a literal executable path in the temporary directory");
        // Surefire consumes its fork's raw output. The JDWP launch callback
        // receives the actual OS-assigned port without relying on Maven logs.
        std::fs::write(&helper, r#"#!/bin/sh
umask 077
printf '%s\n' "$PPID" "$@" >"$0.tmp" &&
mv "$0.tmp" "$0.record"
"#)?;
        std::fs::set_permissions(&helper, std::fs::Permissions::from_mode(0o700))?;
        let record = helper.with_extension("record");
        let agent = format!(
            "-agentlib:jdwp=transport=dt_socket,server=y,suspend=y,address=127.0.0.1:0,launch={helper_path}"
        );
        let (extra, gradle_daemon_record) = match driver {
            JvmTestDriver::Maven { .. } => (vec![format!("-Dmaven.surefire.debug={agent}")], None),
            JvmTestDriver::Gradle { task, script, .. } => {
                let daemon = handoff.path().join("gradle.pid");
                let init = write_gradle_test_debug_init(handoff.path())?;
                let options = vec![
                    "--no-daemon".into(), "--no-configuration-cache".into(),
                    "--init-script".into(), init.to_str().context("Non-UTF-8 Gradle init script path")?.into(),
                    format!("-Dhickory.testDebug.task={task}"),
                    format!("-Dhickory.testDebug.script={}", script.to_str().context("Non-UTF-8 Gradle build script path")?),
                    format!("-Dhickory.testDebug.agent={agent}"),
                    format!("-Dhickory.testDebug.daemon={}", daemon.display()),
                ];
                (options, Some(daemon))
            }
        };
        let (program, arguments) = command.argv.split_first().context("Missing JVM test command")?;
        let mut child = tokio::process::Command::new(program).args(extra).args(arguments)
            .current_dir(command.cwd)
            .stdin(std::process::Stdio::null()).stderr(std::process::Stdio::piped())
            .stdout(std::process::Stdio::piped()).kill_on_drop(true).process_group(0)
            .spawn().context("Starting the selected JVM test")?;
        let pid = child.id().context("Missing test runner process ID")?;
        let mut stdout = BufReader::new(child.stdout.take().context("Missing JVM test runner output")?);
        let mut stderr = BufReader::new(child.stderr.take().context("Missing JVM test runner error output")?);
        let process = Arc::new(std::sync::Mutex::new(TestProcess { child, pid }));
        let observed = process.clone();
        let transcript = crate::debug_sessions::RunnerOutput::default();
        let captured = transcript.clone();
        let output = tokio::spawn(async move {
            tokio::join!(
                forward_runner_output(&mut stdout, &captured, BuildOutput::Out),
                forward_runner_output(&mut stderr, &captured, BuildOutput::Err),
            );
            loop {
                let status = observed.lock().unwrap().child.try_wait();
                match status {
                    Ok(None) => tokio::time::sleep(std::time::Duration::from_millis(25)).await,
                    Ok(Some(status)) => {
                        captured.finish(status.code().map(i64::from));
                        break;
                    }
                    Err(_) => {
                        captured.finish(None);
                        break;
                    }
                }
            }
        });
        let mut runner = Self { process, pid, host: 0, output, transcript, gradle_daemon_record, _handoff: handoff };
        let (host, port) = tokio::time::timeout(std::time::Duration::from_secs(120), async {
            loop {
                for row in runner.transcript.take() { on_build(row); }
                match std::fs::read_to_string(&record) {
                    Ok(text) => return parse_jdwp_record(&text),
                    Err(error) if error.kind() == std::io::ErrorKind::NotFound => {}
                    Err(error) => return Err(error.into()),
                }
                if runner.process.lock().unwrap().child.try_wait()?.is_some() {
                    // The pipe readers can still have final diagnostics after the child exits.
                    runner.transcript.wait(std::time::Duration::from_millis(250)).await;
                    for row in runner.transcript.take() { on_build(row); }
                    anyhow::bail!("The test runner ended before starting a suspended JVM");
                }
                tokio::time::sleep(std::time::Duration::from_millis(50)).await;
            }
        }).await.context("The test runner did not start a suspended JVM in time")??;
        runner.host = host;
        runner.check_host()?;
        Ok((port, runner))
    }

    fn check_host(&mut self) -> Result<()> {
        let host = i32::try_from(self.host).context("JVM process ID is out of range")?;
        anyhow::ensure!(self.process.lock().unwrap().child.try_wait()?.is_none(), "The JVM test runner is no longer live");
        let group = match &self.gradle_daemon_record {
            Some(record) => owned_gradle_group(record, self.pid)?,
            None => i32::try_from(self.pid).context("Maven process group is out of range")?,
        };
        anyhow::ensure!(host > 0 && host != group && unsafe { libc::getpgid(host) } == group,
            "The test JVM is not a live member of the owned test process group");
        Ok(())
    }
}

#[cfg(unix)]
async fn forward_runner_output(
    stream: &mut (impl tokio::io::AsyncBufRead + Unpin),
    captured: &crate::debug_sessions::RunnerOutput,
    row: fn(String) -> BuildOutput,
) {
    use tokio::io::{AsyncBufReadExt, AsyncReadExt};
    let mut line = Vec::new();
    loop {
        line.clear();
        match (&mut *stream).take(65536).read_until(b'\n', &mut line).await {
            Ok(0) | Err(_) => break,
            _ => {
                let text = String::from_utf8_lossy(&line).trim_end_matches(['\r', '\n']).to_owned();
                captured.push(row(text));
            }
        }
    }
}

#[cfg(unix)]
fn write_gradle_test_debug_init(directory: &Path) -> Result<PathBuf> {
    let path = directory.join("test-debug.gradle");
    std::fs::write(&path, r#"
import java.nio.file.Files
import java.nio.file.StandardCopyOption

def daemon = new File(System.getProperty('hickory.testDebug.daemon')).toPath()
def temp = Files.createTempFile(daemon.parent, 'daemon-', '.tmp')
Files.writeString(temp, Long.toString(ProcessHandle.current().pid()))
Files.move(temp, daemon, StandardCopyOption.ATOMIC_MOVE)

gradle.projectsEvaluated {
    def target = gradle.rootProject.tasks.getByPath(System.getProperty('hickory.testDebug.task'))
    if (!(target instanceof org.gradle.api.tasks.testing.Test)) {
        throw new GradleException('The selected task is not a Gradle Test task')
    }
    def expectedScript = new File(System.getProperty('hickory.testDebug.script')).toPath()
    if (target.project.buildFile.toPath().toRealPath() != expectedScript) {
        throw new GradleException("The selected task's build file changed after Hickory selected it")
    }
    target.outputs.upToDateWhen { false }
    target.outputs.doNotCacheIf('Hickory Test Debug') { true }
    target.debug = false
    target.maxParallelForks = 1
    target.forkEvery = 0
    target.testLogging.showStandardStreams = true
    target.jvmArgs(System.getProperty('hickory.testDebug.agent'))
}
"#)?;
    Ok(path)
}

#[cfg(unix)]
fn owned_gradle_group(record: &Path, client: u32) -> Result<i32> {
    let daemon: i32 = std::fs::read_to_string(record)?.trim().parse()?;
    let client = i32::try_from(client)?;
    anyhow::ensure!(daemon > 1 && unsafe { libc::getpgid(daemon) } == daemon,
        "Gradle did not identify an active process group");
    if daemon != client {
        // The single-use launcher daemon may create its own Unix session.
        // Check the OS parent, not just a PID written by the init script.
        let result = std::process::Command::new("ps")
            .args(["-p", &daemon.to_string(), "-o", "ppid="]).output()?;
        let parent = std::str::from_utf8(&result.stdout)?.trim().parse::<i32>()?;
        anyhow::ensure!(result.status.success() && parent == client,
            "The Gradle daemon is not a child of the owned test runner");
    }
    Ok(daemon)
}

#[cfg(unix)]
fn parse_jdwp_record(text: &str) -> Result<(u32, std::num::NonZeroU16)> {
    let mut fields = text.lines();
    let host = fields.next().context("Missing JVM process ID")?.parse()?;
    anyhow::ensure!(fields.next() == Some("dt_socket"), "Unexpected JVM transport");
    let port = fields.next().context("Missing JVM port")?.parse()?;
    anyhow::ensure!(fields.next().is_none(), "Unexpected trailing JVM handoff data");
    Ok((host, port))
}

/// Materialize the admitted construction once. Plain tests keep their workspace source.
fn prepare_test_target(launch: &TestLaunch) -> Result<(PathBuf, Option<tempfile::TempDir>, PathBuf)> {
    let Some((state, entry)) = &launch.construction else {
        let program = launch.workspace.join(&launch.target).canonicalize()?;
        anyhow::ensure!(program.starts_with(&launch.workspace), "Test target escaped the open workspace");
        return Ok((launch.workspace.clone(), None, program));
    };
    let scratch = tempfile::tempdir()?;
    let tree = if let Some(tree) = &state.selected_project {
        tree.clone()
    } else {
        let mut tree = hick_lang::ProjectTree::default();
        for file in &state.virtual_files {
            tree.insert(&file.path, file.project_entry())
                .map_err(anyhow::Error::msg)?;
        }
        tree
    };
    let base = entry.parent().unwrap_or(&launch.workspace);
    let target = launch.workspace.join(&launch.target).strip_prefix(base)?.to_path_buf();
    anyhow::ensure!(
        tree.get(target.to_str().context("Test target is not UTF-8")?)
            .is_some_and(|entry| entry.kind == hick_lang::EntryKind::File),
        "Selected test target is absent or is not a regular constructed file"
    );
    // JDT LS declines to import a project containing its own data directory.
    // Keep the generated sources and the private JDT data as siblings.
    let root = if matches!(target.extension().and_then(|ext| ext.to_str()), Some("java" | "kt")) {
        let root = scratch.path().join("project");
        std::fs::create_dir(&root)?;
        root
    } else {
        scratch.path().to_path_buf()
    };
    hick_lsp::write_tree(&root, &tree).map_err(anyhow::Error::msg)?;
    Ok((root.clone(), Some(scratch), root.join(target)))
}

#[cfg(unix)]
pub(crate) struct PreparedVstestRun {
    pub root: PathBuf,
    pub scratch: tempfile::TempDir,
    pub profile: crate::launch_profiles::Profile,
}

/// Prepare the same VSTest source-bound case as Test Debug, without starting an adapter.
#[cfg(unix)]
pub(crate) async fn prepare_vstest_run(launch: TestLaunch) -> Result<PreparedVstestRun> {
    require_saved_test_workspace(&launch.workspace, &launch.workspace_id)?;
    let (root, scratch, program) = prepare_test_target(&launch)?;
    let manifest = launch.construction.as_ref().and_then(|_| launch.runtime_manifest.as_ref())
        .map(|(path, _)| root.join(path));
    let plan = hick_plugins::testing::test_debug_command_with_manifest(
        &root, &program, &launch.filter, &launch.language, manifest.as_deref(),
    ).map_err(anyhow::Error::msg)?;
    let Some(hick_plugins::testing::TestDebugPreparation::DotnetVSTest { project }) = &plan.preparation else {
        anyhow::bail!("No managed VSTest runner for this source test");
    };
    let scratch = match scratch { Some(directory) => directory, None => tempfile::tempdir()? };
    let mut argv = prepare_dotnet_argv(
        project, &program, launch.target_line, &launch.filter, &launch.target_hash, launch.target_framework.as_deref(), scratch.path(),
    ).await?;
    argv.push("--run".into());
    crate::serve::source_tests::check_saved_sources(&launch.workspace, &launch.expected_sources)
        .map_err(|error| anyhow::anyhow!("{}", error.detail()))?;
    require_saved_test_workspace(&launch.workspace, &launch.workspace_id)?;
    if let Some((relative, expected)) = &launch.runtime_manifest {
        anyhow::ensure!(crate::serve::source_tests::digest(&std::fs::read(root.join(relative))?) == *expected,
            "The test project manifest changed during compiler preparation");
    }
    let relative_cwd = plan.cwd.strip_prefix(&root)?.to_str().context("Test directory must be UTF-8")?;
    let profile = crate::launch_profiles::command_profile(
        format!("vstest:{}", launch.target), format!("Test {}", launch.filter), argv,
        if relative_cwd.is_empty() { "." } else { relative_cwd }.into(), "VSTest source selection",
    );
    Ok(PreparedVstestRun { root, scratch, profile })
}

fn require_saved_test_workspace(path: &Path, expected: &str) -> Result<()> {
    let actual = crate::serve::resource_inputs::RootIdentity::fingerprint(path)
        .map_err(anyhow::Error::msg)?;
    anyhow::ensure!(
        actual == expected,
        "Saved test workspace identity changed during preparation"
    );
    Ok(())
}

#[cfg(unix)]
async fn prepare_dotnet_runner(
    project: &Path,
    source: &Path,
    line: u32,
    method: &str,
    expected_hash: &str,
    framework: Option<&str>,
    scratch: &Path,
) -> Result<PendingRunner> {
    let argv = prepare_dotnet_argv(project, source, line, method, expected_hash, framework, scratch).await?;
    let mut runner = tokio::process::Command::new(&argv[0]);
    runner.args(&argv[1..]).current_dir(project.parent().context(".NET project directory unavailable")?)
        .env("DOTNET_CLI_TELEMETRY_OPTOUT", "1").env("DOTNET_NOLOGO", "1");
    PendingRunner::start(runner, None).await
}

#[cfg(unix)]
pub(crate) type VstestHelpers = BTreeMap<PathBuf, (PathBuf, same_file::Handle)>;

#[cfg(unix)]
pub(crate) async fn prepare_vstest_assembly<F>(
    project: &Path,
    scratch: &Path,
    helpers: &mut VstestHelpers,
    execute: impl Fn(Vec<String>) -> F,
) -> Result<Option<Vec<String>>>
where
    F: std::future::Future<Output = Result<String>>,
{
    prepare_vstest_assembly_for(project, scratch, helpers, VstestBuildOptions::default(), execute).await
}

#[cfg(unix)]
#[derive(Clone, Copy, Default)]
pub(crate) struct VstestBuildOptions<'a> {
    pub framework: Option<&'a str>,
    pub configuration: Option<&'a str>,
}

#[cfg(unix)]
pub(crate) async fn prepare_vstest_assembly_for<F>(
    project: &Path,
    scratch: &Path,
    helpers: &mut VstestHelpers,
    options: VstestBuildOptions<'_>,
    execute: impl Fn(Vec<String>) -> F,
) -> Result<Option<Vec<String>>>
where
    F: std::future::Future<Output = Result<String>>,
{
    let project = project.to_str().context(".NET project path must be UTF-8")?;
    let artifacts = scratch.join("vstest-project");
    let mut build_properties = Vec::new();
    if let Some(framework) = options.framework {
        build_properties.push(format!("-p:TargetFramework={framework}"));
    }
    if let Some(configuration) = options.configuration {
        build_properties.push(format!("-p:Configuration={configuration}"));
    }
    let probe = |properties: &[String]| {
        let mut argv = vec!["dotnet".into(), "msbuild".into(), project.into(), "-nologo".into(),
            format!("-p:ArtifactsPath={}", artifacts.display()),
            "-getProperty:TargetPath,TargetFramework,TargetFrameworks,Configuration,IsTestProject,MSBuildToolsPath".into(),
        ];
        argv.extend_from_slice(properties);
        argv
    };
    let parse = |output: String| -> Result<serde_json::Value> {
        serde_json::from_str(&output)
            .context("Could not read the selected .NET project's MSBuild properties")
    };
    let mut properties = parse(execute(probe(&build_properties)).await?)?;
    let mut selected_framework = options.framework.map(str::to_owned);
    if selected_framework.is_none() {
        let targets = properties["Properties"]["TargetFrameworks"].as_str().unwrap_or_default();
        let mut targets = targets.split(';').map(str::trim).filter(|target| !target.is_empty());
        if let (Some(target), None) = (targets.next(), targets.next()) {
            anyhow::ensure!(target.bytes().all(|byte| byte.is_ascii_alphanumeric() || b".-".contains(&byte)),
                "MSBuild reported an invalid VSTest target framework");
            selected_framework = Some(target.to_owned());
            build_properties.push(format!("-p:TargetFramework={target}"));
            properties = parse(execute(probe(&build_properties)).await?)?;
        }
    }
    let property = |name: &str| -> Result<&str> {
        properties["Properties"][name].as_str().with_context(|| format!("MSBuild did not report {name}"))
    };
    if !property("IsTestProject")?.eq_ignore_ascii_case("true") {
        return Ok(None);
    }
    if let Some(configuration) = options.configuration {
        anyhow::ensure!(property("Configuration")?.eq_ignore_ascii_case(configuration),
            "MSBuild did not select the requested VSTest build configuration");
    }
    let framework = property("TargetFramework")?;
    let declared_targets = property("TargetFrameworks")?;
    if let Some(selected) = selected_framework.as_deref() {
        anyhow::ensure!(options.framework.is_some()
            || declared_targets.split(';').filter(|target| !target.trim().is_empty()).count() == 1,
            "The VSTest target list changed during framework selection");
        anyhow::ensure!(framework.eq_ignore_ascii_case(selected)
            && declared_targets.split(';').any(|target| target.trim().eq_ignore_ascii_case(selected)),
            "MSBuild did not select the requested VSTest target framework");
    } else {
        anyhow::ensure!(!framework.is_empty() && declared_targets.is_empty(),
            "Choose a VSTest project with a single target or an explicit profiling target");
    }
    let assembly = PathBuf::from(property("TargetPath")?);
    anyhow::ensure!(assembly.starts_with(&artifacts), "MSBuild selected an assembly outside its scratch output");
    let console = PathBuf::from(property("MSBuildToolsPath")?).join("vstest.console.dll");
    anyhow::ensure!(console.is_file(), "The selected .NET SDK does not supply VSTest");

    let mut build = vec!["dotnet".into(), "build".into(), project.into(), "--artifacts-path".into(),
        artifacts.to_str().context("Artifact path must be UTF-8")?.into(),
        "--nologo".into(), "--disable-build-servers".into()];
    build.extend(build_properties);
    execute(build).await?;
    let assembly = assembly.canonicalize().context(".NET test assembly was not produced")?;
    anyhow::ensure!(assembly.starts_with(artifacts.canonicalize()?) && assembly.is_file(),
        "The built .NET test assembly escaped its scratch output");

    let helper = if let Some((helper, identity)) = helpers.get(&console) {
        anyhow::ensure!(std::fs::symlink_metadata(helper)?.is_file()
            && same_file::Handle::from_path(helper)? == *identity,
            "The cached VSTest helper was replaced");
        helper.clone()
    } else {
        let helper_dir = scratch.join("vstest-helper");
        let helper_output = scratch.join("vstest-helper-output");
        std::fs::create_dir(&helper_dir)?;
        let helper_project = helper_dir.join("Hickory.TestDebug.VSTest.csproj");
        std::fs::write(&helper_project, include_str!("test_debug_vstest/Hickory.TestDebug.VSTest.csproj"))?;
        std::fs::write(helper_dir.join("Program.cs"), include_str!("test_debug_vstest/Program.cs"))?;

        execute(vec!["dotnet".into(), "build".into(),
            helper_project.to_str().context("VSTest helper path must be UTF-8")?.into(),
            "--output".into(), helper_output.to_str().context("VSTest helper output must be UTF-8")?.into(),
            "--nologo".into(), "--disable-build-servers".into()]).await?;
        let helper = helper_output.join("Hickory.TestDebug.VSTest.dll");
        anyhow::ensure!(std::fs::symlink_metadata(&helper)?.is_file(), "Missing physical VSTest helper");
        helpers.insert(console.clone(), (helper.clone(), same_file::Handle::from_path(&helper)?));
        helper
    };
    let mut argv = vec!["dotnet".into(), "exec".into()];
    for path in [&helper, &console, &assembly] {
        argv.push(path.to_str().context("VSTest input path must be UTF-8")?.into());
    }
    Ok(Some(argv))
}

#[cfg(unix)]
async fn prepare_dotnet_argv(
    project: &Path,
    source: &Path,
    line: u32,
    method: &str,
    expected_hash: &str,
    framework: Option<&str>,
    scratch: &Path,
) -> Result<Vec<String>> {
    let cwd = project.parent().context(".NET project directory unavailable")?;
    let options = VstestBuildOptions { framework, configuration: None };
    let mut argv = prepare_vstest_assembly_for(project, scratch, &mut VstestHelpers::new(), options, |argv| async move {
        let mut command = tokio::process::Command::new(&argv[0]);
        command.args(&argv[1..]).current_dir(cwd)
            .env("DOTNET_CLI_TELEMETRY_OPTOUT", "1").env("DOTNET_NOLOGO", "1");
        let (stdout, _) = test_preparation_output(command).await?;
        Ok(String::from_utf8(stdout)?)
    }).await?.context("The selected project is not a VSTest project")?;
    argv.extend(vstest_source_arguments(source, line, method, expected_hash)?);
    Ok(argv)
}

#[cfg(unix)]
pub(crate) fn vstest_source_arguments(source: &Path, line: u32, method: &str, expected_hash: &str) -> Result<Vec<String>> {
    let source_bytes = std::fs::read(source)?;
    anyhow::ensure!(
        crate::serve::source_tests::digest(&source_bytes) == expected_hash,
        "The selected .NET test source changed during compilation"
    );
    let source_text = std::str::from_utf8(&source_bytes)?;
    let index = line.checked_sub(1).context("Invalid C# test line")?;
    let mut lines = source_text.lines().skip(index as usize);
    let declaration = lines.next().context("The selected .NET declaration no longer exists")?;
    anyhow::ensure!(declaration.contains(method), "The selected .NET test declaration no longer matches");
    // F# and VB can report their method's first sequence point on the next line.
    let next_line_is_in_method = lines.next().is_some_and(|text| {
        text.trim() == "{" || source.extension().is_some_and(|extension| extension == "fs" || extension == "vb")
    });
    let last = line.checked_add(u32::from(next_line_is_in_method))
        .context("Invalid .NET test source range")?;
    Ok(vec![source.to_str().context("VSTest input path must be UTF-8")?.into(),
        line.to_string(), last.to_string(), method.into()])
}

#[cfg(unix)]
struct PendingRunner {
    host: std::num::NonZeroU32,
    inspector_port: Option<std::num::NonZeroU16>,
    acknowledgement: tokio::process::ChildStdin,
    child: TestProcess,
    protocol: Option<tokio::io::BufReader<tokio::process::ChildStdout>>,
    streams: tokio::task::JoinSet<()>,
    transcript: crate::debug_sessions::RunnerOutput,
}

#[cfg(unix)]
struct RunnerLifetime {
    _tasks: tokio::task::JoinSet<()>,
    transcript: crate::debug_sessions::RunnerOutput,
}

#[cfg(unix)]
impl Drop for RunnerLifetime {
    fn drop(&mut self) {
        self.transcript.finish(None);
    }
}

#[cfg(unix)]
fn vstest_output(line: String) -> BuildOutput {
    if let Ok(row) = serde_json::from_str::<serde_json::Value>(&line)
        && row["kind"] == "finished"
        && row["executed"] == 1
        && let Some(failed) = row["failed"].as_u64()
    {
        return BuildOutput::Out(format!("VSTest · {failed} failed · 1 executed"));
    }
    BuildOutput::Out(line)
}

#[cfg(unix)]
impl PendingRunner {
    async fn start(mut command: tokio::process::Command, record_path: Option<&Path>) -> Result<Self> {
        use tokio::io::{AsyncBufReadExt, AsyncReadExt};
        command
            .stdin(std::process::Stdio::piped())
            .stdout(std::process::Stdio::piped())
            .stderr(std::process::Stdio::piped())
            .kill_on_drop(true)
            .process_group(0);
        let mut child = command.spawn().context("Could not start the test runner helper")?;
        let pid = child.id().context("Test runner helper process ID missing")?;
        let acknowledgement = child.stdin.take().context("Test runner input unavailable")?;
        let mut protocol = Some(tokio::io::BufReader::new(
            child.stdout.take().context("Test runner output unavailable")?,
        ));
        let mut errors = tokio::io::BufReader::new(
            child.stderr.take().context("Test runner error output unavailable")?,
        );
        let mut child = TestProcess { child, pid };
        let transcript = crate::debug_sessions::RunnerOutput::default();
        let captured = transcript.clone();
        let mut streams = tokio::task::JoinSet::new();
        streams.spawn(async move {
            forward_runner_output(&mut errors, &captured, BuildOutput::Err).await;
        });
        let mut record = Vec::new();
        if let Some(path) = record_path {
            let mut stdout = protocol.take().unwrap();
            let captured = transcript.clone();
            streams.spawn(async move {
                forward_runner_output(&mut stdout, &captured, BuildOutput::Out).await;
            });
            record = tokio::time::timeout(std::time::Duration::from_secs(40), async {
                loop {
                    match std::fs::File::open(path) {
                        Ok(file) => {
                            use std::io::Read;
                            let mut data = Vec::new();
                            file.take(1025).read_to_end(&mut data)?;
                            anyhow::ensure!(data.len() <= 1024, "Oversized inspector handoff");
                            return Ok(data);
                        }
                        Err(error) if error.kind() == std::io::ErrorKind::NotFound => {}
                        Err(error) => return Err(error.into()),
                    }
                    if child.child.try_wait()?.is_some() {
                        let _ = tokio::time::timeout(std::time::Duration::from_millis(250), async {
                            while streams.join_next().await.is_some() {}
                        }).await;
                        let output = transcript.take().into_iter().filter_map(|row| match row {
                            BuildOutput::Out(text) | BuildOutput::Err(text) => Some(text),
                            _ => None,
                        }).collect::<Vec<_>>().join("\n");
                        anyhow::bail!("The test runner exited before opening its worker inspector\n{output}");
                    }
                    tokio::time::sleep(std::time::Duration::from_millis(50)).await;
                }
            }).await.context("The test worker did not open its inspector in time")??;
        } else {
            let reader = protocol.as_mut().unwrap();
            tokio::time::timeout(
                std::time::Duration::from_secs(40),
                reader.take(1024).read_until(b'\n', &mut record),
            ).await.context("The test runner did not report an attachable host in time")??;
            anyhow::ensure!(record.ends_with(b"\n"), "The test runner exited or returned an oversized attach record");
        }
        #[derive(serde::Deserialize)]
        #[serde(tag = "kind", rename_all = "lowercase", deny_unknown_fields)]
        enum Record {
            Attach {
                #[serde(rename = "processId")]
                process_id: std::num::NonZeroU32,
                port: Option<std::num::NonZeroU16>,
            },
        }
        let Record::Attach { process_id, port } = serde_json::from_slice(&record)
            .context("The test runner returned an invalid attach record")?;
        anyhow::ensure!(record_path.is_some() == port.is_some(), "Unexpected inspector handoff");
        let host = i32::try_from(process_id.get()).context("Test host process ID out of range")?;
        let group = i32::try_from(pid).context("Test runner process group out of range")?;
        anyhow::ensure!(
            host != group && child.child.try_wait()?.is_none()
                && unsafe { libc::getpgid(host) } == group,
            "The test runner did not identify a live member of its own process group"
        );
        Ok(Self {
            host: process_id,
            inspector_port: port,
            acknowledgement,
            child, protocol, streams, transcript,
        })
    }

    async fn attach(
        self,
        registry: &Registry,
        launch: Launch,
        mapping: Arc<Mapping>,
        sources: &[hick_dap::SourceBreakpoints],
        scratch: Option<tempfile::TempDir>,
    ) -> Result<(String, Arc<Live>, Vec<BreakpointStatus>)> {
        use tokio::io::AsyncWriteExt;
        let Self { host, inspector_port, mut acknowledgement, mut child, protocol, mut streams, transcript } = self;
        anyhow::ensure!(
            child.child.try_wait()?.is_none()
                && unsafe { libc::getpgid(i32::try_from(host.get())?) }
                    == i32::try_from(child.pid)?,
            "The test host left its runner before debugger configuration"
        );
        if let Some(mut protocol) = protocol {
            let captured = transcript.clone();
            streams.spawn(async move {
                forward_runner_output(&mut protocol, &captured, vstest_output).await;
            });
        }
        let captured = transcript.clone();
        let mut tasks = tokio::task::JoinSet::new();
        tasks.spawn(async move {
            let (status, ()) = tokio::join!(child.child.wait(), async {
                while streams.join_next().await.is_some() {}
            });
            captured.finish(status.ok().and_then(|status| status.code()).map(i64::from));
        });
        let lifetime = RunnerLifetime { _tasks: tasks, transcript: transcript.clone() };
        let result = registry.attach_runner(launch, host, inspector_port, lifetime, Some(transcript), mapping, sources, scratch).await?;
        if inspector_port.is_none() && let Err(error) = acknowledgement.write_all(b"attached\n").await {
            registry.reap(&result.0).await;
            return Err(error).context("The runner ended before debugger acknowledgement");
        }
        Ok(result)
    }
}
</ui:copy>

## Admit compiler artifacts rather than guessing a test binary

Cargo JSON identifies each emitted test executable under a retained owned target directory. Listing names does not execute test bodies. Resolve one exact qualified name, refuse missing or ambiguous matches, and recheck compiler-tool, executable and original physical workspace identity before the existing debugger launches. The compiler test-profile flag alone is not sufficient: Cargo also marks custom `harness=false` binaries as tests. Match each emitted target to its exact ordinary package manifest and prove its built-in harness before invoking `--list`. A custom or unproven harness refuses before executing its entry point. Preparation uses the existing owned process-group drop pattern so timeouts cancel descendants. Output, time and artifact counts are bounded; failure leaves no debugger session registered.

<ui:copy id="rust-test-debug-artifact-preparation">
#[cfg(all(test, unix))]
mod owned_runner_witness {
    use super::*;

    #[tokio::test]
    #[ignore = "requires a Jest fixture and the js-debug adapter"]
    async fn live_jest_debug_stops_in_the_selected_file_and_keeps_literal_filter() {
        let workspace = PathBuf::from(std::env::var_os("HICK_JEST_DEBUG_WITNESS").unwrap()).canonicalize().unwrap();
        for (path, receipt) in [("selected.test.cjs", "selected-ran"), ("selected.test.ts", "typescript-ran")] {
            node_test_debug(&workspace, path, receipt, "jest").await;
        }
    }

    #[tokio::test]
    #[ignore = "requires a Vitest fixture and the js-debug adapter"]
    async fn live_vitest_debug_stops_in_the_selected_worker() {
        let workspace = PathBuf::from(std::env::var_os("HICK_VITEST_DEBUG_WITNESS").unwrap()).canonicalize().unwrap();
        for (path, receipt) in [("selected.test.mjs", "selected-ran"), ("selected.test.ts", "typescript-ran")] {
            node_test_debug(&workspace, path, receipt, "vitest").await;
        }
    }

    async fn node_test_debug(workspace: &Path, path: &str, receipt: &str, framework: &str) {
        use crate::serve::source_tests::{self, Request, RunInput, RunRequest, Selection};
        let document = workspace.join(path);
        let source = std::fs::read_to_string(&document).unwrap();
        let line = source.lines().position(|line| line.contains("const marker")).unwrap() as u32 + 1;
        let analysis = Request { path: path.into(), source, project_entry: None, sources: BTreeMap::new(), capture: false };
        let scan = source_tests::scan(workspace, &analysis).unwrap();
        let candidate = scan.candidates.iter().find(|case| case.name == "chosen + tax").unwrap();
        let request = RunRequest {
            version: 1, input: RunInput::Saved {}, analysis, fingerprint: scan.fingerprint,
            candidate_id: candidate.id.clone(), selection: Selection::NameFilter {},
        };
        let admission = crate::serve::test_debug::admit(workspace, &request).unwrap();
        assert!(admission.plan.available, "{:?}", admission.plan.reason);
        assert_eq!(admission.plan.framework, framework);
        assert_eq!(admission.launch.runtime_manifest.as_ref().unwrap().0, "package.json");
        let sources = [hick_dap::SourceBreakpoints {
            source: String::new(), source_hash: None, document,
            breakpoints: vec![hick_dap::Breakpoint { line, condition: None, hit_condition: None, log_message: None }],
        }];
        let registry = Arc::new(Registry::new());
        let (id, live, _) = start_test_with_sources(&registry, admission.launch, &sources, &mut |_| {}).await.unwrap();
        let stop = live.session.wait_for_stop(std::time::Duration::from_secs(20)).await.unwrap().unwrap();
        let frames = live.session.stack(stop.thread_id).await.unwrap();
        assert_eq!(frames[0].line, Some(line), "{frames:?}");
        assert!(frames[0].in_document, "{frames:?}");
        let result = continue_selected_test(&registry, workspace, &id, &live, stop).await;
        assert!(result.iter().any(|event| matches!(event, crate::serve::debug_bridge::Response::Finished { .. })),
            "{}", serde_json::to_string(&result).unwrap());
        if framework == "vitest" {
            assert!(result.iter().any(|event| matches!(event,
                crate::serve::debug_bridge::Response::Finished { exit_code: Some(0), .. })),
                "{}", serde_json::to_string(&result).unwrap());
        }
        assert!(workspace.join(receipt).is_file());
        assert!(!workspace.join("sibling-ran").exists());
        assert!(registry.is_empty().await);
    }

    #[tokio::test]
    #[ignore = "requires Go and Delve on PATH"]
    async fn live_go_debug_maps_the_selected_test_and_refuses_duplicate_symbols() {
        use crate::serve::source_tests::{self, Request, RunInput, RunRequest, Selection};
        let module = "module example.org/hickory/witness\n\ngo 1.22\n";
        let source = concat!(
            "package witness\nimport (\"os\"; \"testing\")\n",
            "func TestChosen(t *testing.T) {\n\tmarker := 42\n\tif marker != 42 { t.Fail() }\n}\n",
            "func TestChosenOther(t *testing.T) { os.WriteFile(\"sibling-ran\", nil, 0600) }\n",
        );
        for constructed in [false, true] {
            let temp = tempfile::tempdir().unwrap();
            let workspace = temp.path().canonicalize().unwrap();
            let (path, text) = if constructed {
                ("Tests.md", format!(
                    "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n<h:file path=\"go.mod\">\n{module}</h:file>\n<h:file path=\"probe_test.go\">\n{source}</h:file>\n</h:doc>\n"
                ))
            } else {
                std::fs::write(workspace.join("go.mod"), module).unwrap();
                ("probe_test.go", source.to_owned())
            };
            let document = workspace.join(path);
            std::fs::write(&document, &text).unwrap();
            let line = text.lines().position(|line| line.contains("marker :=")).unwrap() as u32 + 1;
            let analysis = Request { path: path.into(), source: text, project_entry: None, sources: BTreeMap::new(), capture: false };
            let scan = source_tests::scan(&workspace, &analysis).unwrap();
            let candidate = scan.candidates.iter().find(|case| case.name == "TestChosen").unwrap();
            let request = RunRequest {
                version: 1, input: RunInput::Saved {}, analysis, fingerprint: scan.fingerprint,
                candidate_id: candidate.id.clone(), selection: Selection::NameFilter {},
            };
            let admission = crate::serve::test_debug::admit(&workspace, &request).unwrap();
            assert!(admission.plan.available, "{:?}", admission.plan.reason);
            let sources = [hick_dap::SourceBreakpoints {
                source: String::new(), source_hash: None, document,
                breakpoints: vec![hick_dap::Breakpoint { line, condition: None, hit_condition: None, log_message: None }],
            }];
            let registry = Arc::new(Registry::new());
            let (id, live, _) = start_test_with_sources(&registry, admission.launch, &sources, &mut |_| {}).await.unwrap();
            let stop = live.session.wait_for_stop(std::time::Duration::from_secs(15)).await.unwrap().unwrap();
            let frames = live.session.stack(stop.thread_id).await.unwrap();
            assert_eq!(frames[0].line, Some(line), "{frames:?}");
            assert!(frames[0].in_document, "{frames:?}");
            let result = continue_selected_test(&registry, &workspace, &id, &live, stop).await;
            assert!(result.iter().any(|event| matches!(event, crate::serve::debug_bridge::Response::Finished { .. })));
            assert!(registry.is_empty().await);
            assert!(!workspace.join("sibling-ran").exists());
            assert!(!workspace.join("hick-go-test").exists());
            if constructed {
                assert_eq!(std::fs::read_dir(&workspace).unwrap().count(), 1);
            } else {
                std::fs::write(workspace.join("external_test.go"),
                    "package witness_test\nimport \"testing\"\nfunc TestChosen(t *testing.T) { t.Fail() }\n").unwrap();
                let admission = crate::serve::test_debug::admit(&workspace, &request).unwrap();
                let result = start_test_with_sources(&registry, admission.launch, &sources, &mut |_| {}).await;
                assert!(result.err().unwrap().to_string().contains("one unambiguous test"));
                assert!(registry.is_empty().await);
            }
        }
    }

    #[test]
    fn maven_jdwp_handoff_requires_exact_worker_coordinates() {
        let (pid, port) = parse_jdwp_record("321\ndt_socket\n54217\n").unwrap();
        assert_eq!((pid, port.get()), (321, 54217));
        assert!(parse_jdwp_record("321\ndt_socket\n0\n").is_err());
        assert!(parse_jdwp_record("321\ndt_shmem\n54217\n").is_err());
        assert!(parse_jdwp_record("321\ndt_socket\n54217\nextra\n").is_err());
    }

    #[tokio::test]
    #[ignore = "requires the Java debug adapter, Maven, and an installed JUnit fixture"]
    async fn live_maven_junit_debug_stops_at_the_saved_method() {
        let workspace = PathBuf::from(std::env::var_os("HICK_MAVEN_DEBUG_WITNESS").unwrap()).canonicalize().unwrap();
        jvm_junit_stop(&workspace, "src/test/java/witness/JavaChecks.java", "witness.JavaChecks.chosen", "maven-surefire", true).await;
        jvm_junit_stop(&workspace, "src/test/kotlin/witness/KotlinChecks.kt", "witness.KotlinChecks.chosen", "maven-surefire", true).await;
        jvm_junit_stop(&workspace, "src/test/java/witness/JavaChecks.java", "witness.JavaChecks.rejected", "maven-surefire", false).await;
    }

    #[tokio::test]
    #[ignore = "requires the Java debug adapter, Maven, and a saved Java/Kotlin JUnit fixture"]
    async fn live_maven_junit_debug_maps_a_nested_authoring_document() {
        let fixture = PathBuf::from(std::env::var_os("HICK_MAVEN_DEBUG_WITNESS").unwrap()).canonicalize().unwrap();
        let pom = std::fs::read_to_string(fixture.join("pom.xml")).unwrap();
        let inputs = format!("<h:file path=\"app/pom.xml\">\n{pom}</h:file>\n");
        jvm_debug_authored(&fixture, &inputs, "app/pom.xml", "maven-surefire").await;
    }

    #[tokio::test]
    #[ignore = "requires the Java debug adapter, Gradle on PATH, and a saved Java/Kotlin Gradle fixture"]
    async fn live_gradle_junit_debug_maps_a_nested_authoring_document() {
        let fixture = PathBuf::from(std::env::var_os("HICK_GRADLE_DEBUG_WITNESS").unwrap()).canonicalize().unwrap();
        let script = std::fs::read_to_string(fixture.join("app/build.gradle")).unwrap();
        let properties = std::fs::read_to_string(fixture.join("gradle/wrapper/gradle-wrapper.properties")).unwrap();
        let inputs = format!(concat!(
            "<h:file path=\"settings.gradle\">\nrootProject.name = 'fixture'\ninclude ':app'\n</h:file>\n",
            "<h:file path=\"gradlew\" executable=\"true\">\n#!/bin/sh\nexec gradle \"$@\"\n</h:file>\n",
            "<h:file path=\"gradle/wrapper/gradle-wrapper.properties\">\n{properties}</h:file>\n",
            "<h:file path=\"app/build.gradle\">\n{script}</h:file>\n",
        ), properties = properties, script = script);
        jvm_debug_authored(&fixture.join("app"), &inputs, "app/build.gradle", "gradle").await;
    }

    async fn jvm_debug_authored(package: &Path, inputs: &str, manifest: &str, framework: &str) {
        use crate::serve::source_tests::{self, Request, RunInput, RunRequest, Selection};
        use crate::serve::debug_bridge::Response;
        let temporary = tempfile::tempdir_in(package.parent().unwrap()).unwrap();
        let workspace = temporary.path().canonicalize().unwrap();
        let path = "guides/sample/Tests.md";
        let document = workspace.join(path);
        std::fs::create_dir_all(document.parent().unwrap()).unwrap();
        let mut text = String::from("<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n# Debug the authored JUnit tests\n");
        text.push_str(inputs);
        for file in ["src/test/java/witness/JavaChecks.java", "src/test/kotlin/witness/KotlinChecks.kt"] {
            let saved = std::fs::read_to_string(package.join(file)).unwrap();
            text.push_str(&format!("<h:file path=\"app/{file}\">\n{saved}</h:file>\n"));
        }
        text.push_str("</h:doc>\n");
        std::fs::write(&document, &text).unwrap();
        for (name, anchor) in [("witness.JavaChecks.chosen", "int marker"), ("witness.KotlinChecks.chosen", "val marker")] {
            let line = text.lines().position(|row| row.contains(anchor)).unwrap() as u32 + 1;
            let analysis = Request {
                path: path.into(), source: text.clone(), project_entry: None, sources: BTreeMap::new(), capture: false,
            };
            let scan = source_tests::scan(&workspace, &analysis).unwrap();
            let candidate = scan.candidates.iter().find(|case| case.name == name).unwrap();
            let request = RunRequest {
                version: 1, input: RunInput::Saved {}, analysis, fingerprint: scan.fingerprint,
                candidate_id: candidate.id.clone(), selection: Selection::NameFilter {},
            };
            let admission = crate::serve::test_debug::admit(&workspace, &request).unwrap();
            assert!(admission.plan.available, "{:?}", admission.plan.reason);
            assert_eq!(admission.plan.framework, framework);
            assert_eq!(admission.launch.runtime_manifest.as_ref().unwrap().0, manifest);
            assert_eq!(std::fs::read_dir(document.parent().unwrap()).unwrap().count(), 1);
            let breakpoints = [hick_dap::SourceBreakpoints {
                source: String::new(), source_hash: Some(source_tests::digest(text.as_bytes())),
                document: document.clone(),
                breakpoints: vec![hick_dap::Breakpoint { line, condition: None, hit_condition: None, log_message: None }],
            }];
            let registry = Arc::new(Registry::new());
            let (id, live, _) = start_test_with_sources(&registry, admission.launch, &breakpoints, &mut |row| eprintln!("{row:?}")).await.unwrap();
            let stop = live.session.wait_for_stop(std::time::Duration::from_secs(25)).await.unwrap().unwrap();
            let frames = live.session.stack(stop.thread_id).await.unwrap();
            assert_eq!(frames[0].line, Some(line), "{frames:?}");
            assert!(frames[0].in_document, "{frames:?}");
            let result = continue_selected_test(&registry, &workspace, &id, &live, stop).await;
            assert!(result.iter().any(|event| matches!(event, Response::Finished { exit_code: Some(0), .. })),
                "{}", serde_json::to_string(&result).unwrap());
            assert!(registry.is_empty().await);
        }
        assert_eq!(std::fs::read_dir(document.parent().unwrap()).unwrap().count(), 1);
        assert_eq!(std::fs::read_dir(&workspace).unwrap().count(), 1);
        assert_eq!(std::fs::read_to_string(document).unwrap(), text);
    }

    #[tokio::test]
    async fn gradle_daemon_group_requires_the_owned_runner_as_parent() {
        let handoff = tempfile::tempdir().unwrap();
        let record = handoff.path().join("gradle.pid");
        let mut daemon = tokio::process::Command::new("sleep").arg("20")
            .kill_on_drop(true).process_group(0).spawn().unwrap();
        let pid = daemon.id().unwrap();
        std::fs::write(&record, pid.to_string()).unwrap();
        assert_eq!(owned_gradle_group(&record, std::process::id()).unwrap(), pid as i32);
        assert!(owned_gradle_group(&record, 1).unwrap_err().to_string().contains("not a child"));
        daemon.kill().await.unwrap();
    }

    #[tokio::test]
    #[ignore = "requires the Java debug adapter, Gradle, and a saved JUnit fixture"]
    async fn live_gradle_junit_debug_stops_at_the_saved_method() {
        let workspace = PathBuf::from(std::env::var_os("HICK_GRADLE_DEBUG_WITNESS").unwrap()).canonicalize().unwrap();
        jvm_junit_stop(&workspace, "app/src/test/java/witness/JavaChecks.java", "witness.JavaChecks.chosen", "gradle", true).await;
        jvm_junit_stop(&workspace, "app/src/test/kotlin/witness/KotlinChecks.kt", "witness.KotlinChecks.chosen", "gradle", true).await;
        jvm_junit_stop(&workspace, "app/src/test/java/witness/JavaChecks.java", "witness.JavaChecks.rejected", "gradle", false).await;

        let source = workspace.join("app/src/test/java/witness/JavaChecks.java");
        let plan = hick_plugins::testing::test_debug_command(&workspace, &source, "witness.JavaChecks.chosen", "java").unwrap();
        use hick_plugins::testing::{JvmTestDriver, TestDebugPreparation};
        let Some(TestDebugPreparation::Jvm { driver: JvmTestDriver::Gradle { settings, task, .. }, command, .. }) = plan.preparation else {
            panic!("expected the selected Gradle test task");
        };
        let driver = JvmTestDriver::Gradle { settings, task, script: workspace.join("peer/build.gradle") };
        let mut diagnostics = Vec::new();
        let result = JvmTestRunner::start(command, driver, &mut |row| {
            if let BuildOutput::Err(line) = row { diagnostics.push(line); }
        }).await;
        assert!(result.is_err(), "a task from a different build script started a debug JVM");
        assert!(diagnostics.iter().any(|line| line.contains("build file changed after Hickory selected it")), "{diagnostics:?}");
    }

    async fn jvm_junit_stop(workspace: &Path, path: &str, selected: &str, framework: &str, success: bool) {
        use crate::serve::source_tests::{self, Request, RunInput, RunRequest, Selection};
        let document = workspace.join(path);
        let source = std::fs::read_to_string(&document).unwrap();
        let marker = if success { "marker =" } else { "failureMarker =" };
        let line = source.lines().position(|line| line.contains(marker)).unwrap() as u32 + 1;
        let analysis = Request {
            path: path.into(), source, project_entry: None, sources: BTreeMap::new(), capture: false,
        };
        let scan = source_tests::scan(workspace, &analysis).unwrap();
        let candidate = scan.candidates.iter().find(|case| case.name == selected).unwrap();
        let request = RunRequest {
            version: 1, input: RunInput::Saved {}, analysis, fingerprint: scan.fingerprint.clone(),
            candidate_id: candidate.id.clone(), selection: Selection::NameFilter {},
        };
        let admitted = crate::serve::test_debug::admit(workspace, &request).unwrap();
        assert!(admitted.plan.available, "{:?}", admitted.plan.reason);
        assert_eq!(admitted.plan.framework, framework);
        if framework == "gradle" {
            assert!(admitted.launch.expected_sources.contains_key("settings.gradle"));
            assert!(admitted.launch.expected_sources.contains_key("app/build.gradle"));
        }
        if framework == "maven-surefire" && workspace.join("mvnw").is_file() {
            assert!(admitted.launch.expected_sources.contains_key("mvnw"));
            assert!(admitted.launch.expected_sources.contains_key(".mvn/wrapper/maven-wrapper.properties"));
        }
        let sources = [hick_dap::SourceBreakpoints {
            source: String::new(), source_hash: None, document,
            breakpoints: vec![hick_dap::Breakpoint { line, condition: None, hit_condition: None, log_message: None }],
        }];
        let registry = Arc::new(Registry::new());
        let (id, live, _) = start_test_with_sources(&registry, admitted.launch, &sources, &mut |row| {
            eprintln!("{row:?}");
        }).await.unwrap();
        let stop = live.session.wait_for_stop(std::time::Duration::from_secs(30)).await.unwrap().unwrap();
        let frames = live.session.stack(stop.thread_id).await.unwrap();
        assert_eq!(frames[0].line, Some(line), "{frames:?}");
        assert!(frames[0].in_document, "{frames:?}");
        use crate::serve::debug_bridge::Response;
        let result = continue_selected_test(&registry, workspace, &id, &live, stop).await;
        assert!(matches!(result.as_slice(), [
            Response::RunOutput { session, events },
            Response::Finished { session: finished, exit_code: Some(code) },
        ] if session == &id && finished == &id && (*code == 0) == success && events.iter().any(|row|
            row["text"].as_str().is_some_and(|line| if success {
                line.contains("BUILD SUCCESS")
            } else {
                line.contains("BUILD FAILURE") || line.contains("BUILD FAILED")
            })
        )), "{}", serde_json::to_string(&result).unwrap());
        assert!(live.take_runner_output().is_empty(), "runner rows are delivered once");
        assert!(registry.is_empty().await);
    }

    async fn continue_selected_test(
        registry: &Arc<Registry>, workspace: &Path, id: &str, live: &Live, stop: hick_dap::Stopped,
    ) -> Vec<crate::serve::debug_bridge::Response> {
        use crate::serve::debug_bridge::{handle, Request as DebugRequest};
        *live.thread_id.lock().await = Some(stop.thread_id);
        *live.stopped.lock().await = Some(stop.clone());
        let generation = *live.stop_generation.lock().await;
        tokio::time::timeout(std::time::Duration::from_secs(30), handle(
            registry, workspace, DebugRequest::Step {
                session: id.to_owned(), how: hick_dap::Step::Continue, frame: None,
                stop: Some(generation), thread: Some(stop.thread_id),
                request_id: Some("continue-test".into()),
            },
        )).await.unwrap()
    }


    #[tokio::test]
    async fn an_attach_record_cannot_name_the_runner_itself() {
        let mut command = tokio::process::Command::new("sh");
        command.args(["-c", r#"printf '{"kind":"attach","processId":%s}\n' "$$"; read -r line"#]);
        let result = PendingRunner::start(command, None).await;
        let error = result.err().expect("self PID refused");
        assert!(error.to_string().contains("own process group"), "{error}");
    }

    #[tokio::test]
    async fn vstest_assembly_preparation_reuses_helper_only_for_same_sdk() {
        let temp = tempfile::tempdir().unwrap();
        let mut helpers = VstestHelpers::new();
        let mut calls = Vec::new();
        let helper_builds = std::cell::Cell::new(0);
        for (member, sdk_name) in [("first", "sdk-a"), ("second", "sdk-a"), ("third", "sdk-b")] {
            let sdk = temp.path().join(sdk_name);
            std::fs::create_dir_all(&sdk).unwrap();
            std::fs::write(sdk.join("vstest.console.dll"), "").unwrap();
            let scratch = temp.path().join(member);
            let assembly = scratch.join("vstest-project/Project.dll");
            std::fs::create_dir_all(assembly.parent().unwrap()).unwrap();
            std::fs::write(&assembly, "").unwrap();
            // Watch both probes and the build for a singleton cross-targeting project.
            let singleton = member == "second";
            let framework_probes = std::cell::Cell::new(0);
            let argv = prepare_vstest_assembly(Path::new("Project.csproj"), &scratch, &mut helpers, |argv| {
                let has_target = argv.iter().any(|arg| arg == "-p:TargetFramework=net10.0");
                let output = if argv[1] == "msbuild" {
                    let outer = singleton && !has_target;
                    framework_probes.set(framework_probes.get() + 1);
                    serde_json::json!({"Properties":{
                        "IsTestProject":if outer { "" } else { "true" },
                        "TargetPath":if outer { None } else { Some(&assembly) },
                        "TargetFramework":if outer { "" } else { "net10.0" },
                        "TargetFrameworks":if singleton { "net10.0;" } else { "" }, "MSBuildToolsPath":sdk
                    }}).to_string()
                } else {
                    if let Some(index) = argv.iter().position(|arg| arg == "--output") {
                        helper_builds.set(helper_builds.get() + 1);
                        let output = Path::new(&argv[index + 1]);
                        std::fs::create_dir_all(output).unwrap();
                        std::fs::write(output.join("Hickory.TestDebug.VSTest.dll"), "").unwrap();
                    } else {
                        assert_eq!(has_target, singleton);
                    }
                    String::new()
                };
                std::future::ready(Ok(output))
            }).await.unwrap().unwrap();
            assert_eq!(framework_probes.get(), if singleton { 2 } else { 1 });
            calls.push(argv[2].clone());
        }
        assert_eq!(helper_builds.get(), 2);
        assert_eq!(calls[0], calls[1]);
        assert_ne!(calls[0], calls[2]);
    }

    #[tokio::test]
    #[ignore = "requires a .NET SDK and the saved xUnit fixture"]
    async fn live_vstest_lists_source_locations_without_executing_cases() {
        let fixture = PathBuf::from(std::env::var_os("HICK_VSTEST_WITNESS_ROOT").unwrap());
        let workspace = fixture.join("fixture").canonicalize().unwrap();
        let source = workspace.join("Probe.cs");
        let code = std::fs::read(&source).unwrap();
        let digest = crate::serve::source_tests::digest(&code);
        let scratch = tempfile::tempdir().unwrap();
        let argv = prepare_dotnet_argv(
            &workspace.join("Probe.csproj"), &source, 5, "Selected", &digest, None, scratch.path(),
        ).await.unwrap();
        let output = tokio::process::Command::new(&argv[0])
            .args(&argv[1..5]).arg("--list").current_dir(&workspace).output().await.unwrap();
        let stdout = String::from_utf8_lossy(&output.stdout);
        assert!(output.status.success(), "{stdout}\n{}", String::from_utf8_lossy(&output.stderr));
        let records = stdout.lines().filter_map(|line| serde_json::from_str::<serde_json::Value>(line).ok()).collect::<Vec<_>>();
        assert!(!records.iter().any(|row| row["kind"] == "finished" || row["kind"] == "attach"));
        let listing = records.iter().find(|row| row["kind"] == "discovered").expect("structured VSTest listing");
        assert_eq!(listing["version"], 1);
        let cases = listing["cases"].as_array().unwrap();
        assert_eq!(cases.len(), 2, "{listing}");
        assert!(cases.iter().all(|case| case["path"] == source.to_str().unwrap()
            && case["line"].as_u64().is_some_and(|line| line > 0)), "{listing}");
        assert!(cases.iter().any(|case| case["id"].as_str().is_some_and(|id| id.ends_with(".Selected"))), "{listing}");
    }

    #[tokio::test]
    #[ignore = "requires a .NET SDK, a saved xUnit fixture, and netcoredbg on PATH"]
    async fn live_vstest_host_stops_on_the_admitted_source_line() {
        use crate::serve::source_tests::{self, Request, RunInput, RunRequest, Selection};
        let fixture = PathBuf::from(std::env::var_os("HICK_VSTEST_WITNESS_ROOT").unwrap());
        let workspace = fixture.join("fixture").canonicalize().unwrap();
        let source = workspace.join("Probe.cs");
        let analysis = Request {
            path: "Probe.cs".into(),
            source: std::fs::read_to_string(&source).unwrap(),
            project_entry: None,
            sources: BTreeMap::new(),
            capture: false,
        };
        let scan = source_tests::scan(&workspace, &analysis).unwrap();
        let candidate = scan.candidates.iter().find(|case| case.name == "Selected").unwrap();
        let request = RunRequest {
            version: 1,
            input: RunInput::Saved {},
            analysis,
            fingerprint: scan.fingerprint,
            candidate_id: candidate.id.clone(),
            selection: Selection::NameFilter {},
        };
        let run_admission = crate::serve::test_debug::admit(&workspace, &request).unwrap();
        let prepared = prepare_vstest_run(run_admission.launch).await.unwrap();
        let argv = prepared.profile.run_argv(&prepared.root).unwrap();
        let run_output = tokio::process::Command::new(&argv[0]).args(&argv[1..])
            .current_dir(prepared.root.join(&prepared.profile.definition.cwd))
            .output().await.unwrap();
        assert_eq!(run_output.status.code(), Some(1));
        let stdout = String::from_utf8_lossy(&run_output.stdout);
        let stderr = String::from_utf8_lossy(&run_output.stderr);
        assert!(stdout.lines().any(|line| serde_json::from_str::<serde_json::Value>(line).ok()
            .is_some_and(|row| row["kind"] == "finished" && row["executed"] == 1 && row["failed"] == 1)), "{stdout}\n{stderr}");
        assert!(stderr.contains("Assert.Equal"), "{stderr}");
        assert!(!stderr.contains("selection widened"), "{stderr}");
        drop(prepared);
        let admitted = crate::serve::test_debug::admit(&workspace, &request).unwrap();
        assert!(admitted.plan.available, "{:?}", admitted.plan.reason);
        let sources = [hick_dap::SourceBreakpoints {
            source: String::new(),
            source_hash: None,
            document: source,
            breakpoints: vec![hick_dap::Breakpoint {
                line: 7, condition: None, hit_condition: None, log_message: None,
            }],
        }];
        let registry = Arc::new(Registry::new());
        let (id, live, _) = start_test_with_sources(
            &registry, admitted.launch, &sources, &mut |_| {},
        ).await.unwrap();
        let stop = live.session.wait_for_stop(std::time::Duration::from_secs(15)).await.unwrap().unwrap();
        let frames = live.session.stack(stop.thread_id).await.unwrap();
        assert_eq!(frames[0].line, Some(7));
        assert!(frames[0].in_document);
        use crate::serve::debug_bridge::Response;
        let result = continue_selected_test(&registry, &workspace, &id, &live, stop).await;
        assert!(matches!(result.as_slice(), [
            Response::RunOutput { session, events },
            Response::Finished { session: finished, exit_code: Some(1) },
        ] if session == &id && finished == &id
            && events.iter().any(|row| row["category"] == "stderr"
                && row["text"].as_str().is_some_and(|line| line.contains("Assert.Equal")))
            && events.iter().any(|row| row["text"] == "VSTest · 1 failed · 1 executed\n")
            && events.iter().all(|row| row["text"].as_str().is_none_or(|line| !line.contains("selection widened")))
        ), "{}", serde_json::to_string(&result).unwrap());
        assert!(registry.is_empty().await);
    }
    #[tokio::test]
    #[ignore = "requires a .NET SDK, a saved xUnit fixture, and netcoredbg on PATH"]
    async fn live_vstest_host_maps_back_to_the_authoring_document() {
        use crate::serve::source_tests::{self, Request, RunInput, RunRequest, Selection};
        let fixture = PathBuf::from(std::env::var_os("HICK_VSTEST_WITNESS_ROOT").unwrap()).join("fixture");
        let root = tempfile::tempdir().unwrap();
        let project = std::fs::read_to_string(fixture.join("Probe.csproj")).unwrap();
        let tests = std::fs::read_to_string(fixture.join("Probe.cs")).unwrap();
        let text = format!(
            "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n# Debug the authored test\n<h:file path=\"app/Probe.csproj\">\n{project}</h:file>\n<h:file path=\"app/Probe.cs\">\n{tests}</h:file>\n</h:doc>\n"
        );
        let document = root.path().join("Tests.md");
        std::fs::write(&document, &text).unwrap();
        let line = text.lines().position(|line| line.contains("Assert.Equal")).unwrap() as u32;
        let analysis = Request {
            path: "Tests.md".into(),
            source: text.clone(),
            project_entry: None,
            sources: BTreeMap::new(),
            capture: false,
        };
        let scan = source_tests::scan(root.path(), &analysis).unwrap();
        let candidate = scan.candidates.iter().find(|case| case.name == "Selected").unwrap();
        let mut request = RunRequest {
            version: 1,
            input: RunInput::Saved {},
            analysis,
            fingerprint: scan.fingerprint,
            candidate_id: candidate.id.clone(),
            selection: Selection::NameFilter {},
        };
        let mut admitted = crate::serve::test_debug::admit(root.path(), &request).unwrap();
        if let Some(choices) = admitted.plan.framework_choices.take() {
            assert!(!admitted.plan.available);
            assert!(choices.values.contains(&"net10.0".into()));
            request.input = RunInput::SavedFramework { framework: "net10.0".into(), manifest_hash: choices.manifest_hash };
            admitted = crate::serve::test_debug::admit(root.path(), &request).unwrap();
            assert_eq!(admitted.binding.target_framework.as_deref(), Some("net10.0"));
        }
        assert!(admitted.plan.available, "{:?}", admitted.plan.reason);
        assert_eq!(std::fs::read_dir(root.path()).unwrap().count(), 1);
        let sources = [hick_dap::SourceBreakpoints {
            source: String::new(),
            source_hash: Some(source_tests::digest(text.as_bytes())),
            document: document.clone(),
            breakpoints: vec![hick_dap::Breakpoint {
                line, condition: None, hit_condition: None, log_message: None,
            }],
        }];
        let registry = Registry::new();
        let (id, live, _) = start_test_with_sources(
            &registry, admitted.launch, &sources, &mut |_| {},
        ).await.unwrap();
        let stop = live.session.wait_for_stop(std::time::Duration::from_secs(15)).await.unwrap().unwrap();
        let frames = live.session.stack(stop.thread_id).await.unwrap();
        assert_eq!(frames[0].line, Some(line));
        assert!(frames[0].in_document);
        registry.stop(&id).await.unwrap();
        assert_eq!(std::fs::read_to_string(document).unwrap(), text);
        assert!(!root.path().join("app").exists());
    }

    #[tokio::test]
    #[ignore = "requires .NET SDK, xUnit, and netcoredbg"]
    async fn live_vstest_debugs_fsharp_and_vb_in_the_authoring_document() {
        use crate::serve::source_tests::{self, Request, RunInput, RunRequest, Selection};
        let cases = [
            ("fs", "fsproj", r#"module Cases
open Xunit
[<Fact>]
let Selected () =
    Assert.Equal(41, 41)
[<Fact>]
let Sibling () = failwith "This test must stay unselected"
"#),
            ("vb", "vbproj", r#"Imports Xunit
Public Class Cases
    <Fact>
    Public Sub Selected()
        Assert.Equal(41, 41)
    End Sub
    <Fact>
    Public Sub Sibling()
        Throw New System.Exception("This test must stay unselected")
    End Sub
End Class
"#),
        ];
        for (source_extension, project_extension, source) in cases {
            let root = tempfile::tempdir().unwrap();
            let items = if source_extension == "fs" { r#"<Compile Include="Cases.fs"/>"# } else { "" };
            let project = format!(r#"<Project Sdk="Microsoft.NET.Sdk">
<PropertyGroup><TargetFramework>net10.0</TargetFramework><IsTestProject>true</IsTestProject></PropertyGroup>
<ItemGroup>{items}
<PackageReference Include="Microsoft.NET.Test.Sdk" Version="17.14.1"/>
<PackageReference Include="xunit" Version="2.9.3"/>
<PackageReference Include="xunit.runner.visualstudio" Version="3.1.1"/>
</ItemGroup>
</Project>
"#);
            let text = format!("<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n<h:file path=\"app/Cases.{project_extension}\">\n{project}</h:file>\n<h:file path=\"app/Cases.{source_extension}\">\n{source}</h:file>\n</h:doc>\n");
            let document = root.path().join("Tests.md");
            std::fs::write(&document, &text).unwrap();
            let line = text.lines().position(|line| line.contains("Assert.Equal")).unwrap() as u32;
            let analysis = Request {
                path: "Tests.md".into(), source: text.clone(), project_entry: None,
                sources: BTreeMap::new(), capture: false,
            };
            let scan = source_tests::scan(root.path(), &analysis).unwrap();
            let candidate = scan.candidates.iter().find(|case| case.name == "Selected").unwrap();
            let request = RunRequest {
                version: 1, input: RunInput::Saved {}, analysis, fingerprint: scan.fingerprint,
                candidate_id: candidate.id.clone(), selection: Selection::NameFilter {},
            };
            let run_admission = crate::serve::test_debug::admit(root.path(), &request).unwrap();
            let prepared = prepare_vstest_run(run_admission.launch).await.unwrap();
            let argv = prepared.profile.run_argv(&prepared.root).unwrap();
            let output = tokio::process::Command::new(&argv[0]).args(&argv[1..])
                .current_dir(prepared.root.join(&prepared.profile.definition.cwd))
                .output().await.unwrap();
            assert!(output.status.success(), "{source_extension}: {}\n{}", String::from_utf8_lossy(&output.stdout), String::from_utf8_lossy(&output.stderr));
            let stdout = String::from_utf8_lossy(&output.stdout);
            assert!(stdout.lines().any(|line| serde_json::from_str::<serde_json::Value>(line).ok()
                .is_some_and(|row| row["kind"] == "finished" && row["executed"] == 1 && row["failed"] == 0)), "{stdout}");
            drop(prepared);
            assert!(!root.path().join("app").exists());
            let admitted = crate::serve::test_debug::admit(root.path(), &request).unwrap();
            assert!(admitted.plan.available, "{:?}", admitted.plan.reason);
            let sources = [hick_dap::SourceBreakpoints {
                source: String::new(), source_hash: Some(source_tests::digest(text.as_bytes())),
                document: document.clone(), breakpoints: vec![hick_dap::Breakpoint {
                    line, condition: None, hit_condition: None, log_message: None,
                }],
            }];
            let registry = Registry::new();
            let (id, live, _) = start_test_with_sources(&registry, admitted.launch, &sources, &mut |_| {})
                .await.unwrap_or_else(|error| panic!("{source_extension}: {error:#}"));
            let stop = live.session.wait_for_stop(std::time::Duration::from_secs(15)).await.unwrap().unwrap();
            let frames = live.session.stack(stop.thread_id).await.unwrap();
            assert_eq!(frames[0].line, Some(line));
            assert!(frames[0].in_document);
            registry.stop(&id).await.unwrap();
            assert_eq!(std::fs::read_to_string(document).unwrap(), text);
        }
    }


}

#[cfg(test)]
mod saved_test_root_witness {
    use super::*;
    #[test]
    fn same_path_and_same_bytes_never_substitute_a_new_physical_root() {
        let parent = tempfile::tempdir().unwrap();
        let path = parent.path().join("project");
        std::fs::create_dir(&path).unwrap();
        std::fs::write(path.join("lib.rs"), "#[test]fn chosen(){}").unwrap();
        let original = crate::serve::resource_inputs::RootIdentity::fingerprint(&path).unwrap();
        require_saved_test_workspace(&path, &original).unwrap();
        std::fs::rename(&path, parent.path().join("old-project")).unwrap();
        std::fs::create_dir(&path).unwrap();
        std::fs::write(path.join("lib.rs"), "#[test]fn chosen(){}").unwrap();
        assert!(require_saved_test_workspace(&path, &original).is_err());
    }
}

use anyhow::{Context, Result};
use std::path::{Path, PathBuf};
#[derive(Debug, Clone, PartialEq, Eq)]
struct RustTestArtifact {
    executable: PathBuf,
    source: PathBuf,
    identity: RustExecutableIdentity,
}
#[derive(Debug, Clone, PartialEq, Eq)]
struct RustExecutableIdentity {
    len: u64,
    modified: Option<std::time::SystemTime>,
    #[cfg(unix)]
    dev: u64,
    #[cfg(unix)]
    ino: u64,
}
fn rust_executable_identity(path: &Path) -> Result<RustExecutableIdentity> {
    let metadata = std::fs::symlink_metadata(path)?;
    anyhow::ensure!(
        metadata.is_file() && !metadata.file_type().is_symlink(),
        "Rust executable must be an ordinary file"
    );
    #[cfg(unix)]
    use std::os::unix::fs::MetadataExt;
    Ok(RustExecutableIdentity {
        len: metadata.len(),
        modified: metadata.modified().ok(),
        #[cfg(unix)]
        dev: metadata.dev(),
        #[cfg(unix)]
        ino: metadata.ino(),
    })
}
fn rust_artifact_current(artifact: &RustTestArtifact) -> Result<()> {
    anyhow::ensure!(
        artifact.executable.canonicalize()? == artifact.executable
            && rust_executable_identity(&artifact.executable)? == artifact.identity,
        "Rust test artifact changed after compiler admission"
    );
    Ok(())
}
fn rust_test_artifacts(
    bytes: &[u8],
    runtime: &Path,
    target: &Path,
) -> Result<Vec<RustTestArtifact>> {
    anyhow::ensure!(
        bytes.len() <= 8 * 1024 * 1024,
        "Rust test compiler output budget exceeded"
    );
    let runtime = runtime.canonicalize()?;
    let target = target.canonicalize()?;
    let mut artifacts = Vec::new();
    for line in bytes.split(|b| *b == b'\n').filter(|line| !line.is_empty()) {
        anyhow::ensure!(
            line.len() <= 1024 * 1024,
            "Rust compiler message is too large"
        );
        let value: serde_json::Value = serde_json::from_slice(line)
            .context("Rust compiler emitted a malformed JSON message")?;
        if value.get("reason").and_then(|v| v.as_str()) != Some("compiler-artifact") {
            continue;
        }
        if value.pointer("/profile/test").and_then(|v| v.as_bool()) != Some(true) {
            continue;
        }
        let Some(path) = value.get("executable").and_then(|v| v.as_str()) else {
            continue;
        };
        let executable = Path::new(path);
        anyhow::ensure!(
            executable.is_absolute(),
            "Rust test executable is not absolute"
        );
        let metadata = std::fs::symlink_metadata(executable)?;
        anyhow::ensure!(
            metadata.is_file() && !metadata.file_type().is_symlink(),
            "Rust test artifact is not a regular owned file"
        );
        let executable = executable.canonicalize()?;
        anyhow::ensure!(
            executable.starts_with(&target),
            "Rust test executable escaped its owned build target"
        );
        let path = value
            .pointer("/target/src_path")
            .and_then(|v| v.as_str())
            .context("Rust test artifact has no target source")?;
        let source = Path::new(path).canonicalize()?;
        anyhow::ensure!(
            source.starts_with(&runtime),
            "Rust test artifact belongs to another runtime root"
        );
        let identity = rust_executable_identity(&executable)?;
        rust_builtin_harness(&value, &runtime, &source)?;
        let artifact = RustTestArtifact {
            executable,
            source,
            identity,
        };
        if !artifacts.contains(&artifact) {
            artifacts.push(artifact)
        };
        anyhow::ensure!(
            artifacts.len() <= 128,
            "Rust test target count budget exceeded"
        );
    }
    anyhow::ensure!(
        !artifacts.is_empty(),
        "Cargo produced no test executable for the saved selection"
    );
    Ok(artifacts)
}
#[cfg(test)]
fn rust_harness_names(bytes: &[u8], filter: &str) -> Result<Vec<String>> {
    anyhow::ensure!(
        bytes.len() <= 1024 * 1024,
        "Rust test listing output budget exceeded"
    );
    let text = std::str::from_utf8(bytes).context("Rust test listing was not UTF-8")?;
    let mut names = Vec::new();
    for line in text.lines() {
        if let Some(name) = line.strip_suffix(": test") {
            anyhow::ensure!(
                name.len() <= 8192 && !name.contains('\0'),
                "Malformed Rust test identity"
            );
            if name == filter
                || name
                    .strip_suffix(filter)
                    .is_some_and(|prefix| prefix.ends_with("::"))
            {
                names.push(name.to_owned())
            }
        }
    }
    anyhow::ensure!(
        names.len() <= 1,
        "The selected Rust name matches multiple tests. Choose a qualified collected identity."
    );
    Ok(names)
}
fn rust_harness_candidates(bytes: &[u8], filter: &str) -> Result<Vec<String>> {
    anyhow::ensure!(
        bytes.len() <= 1024 * 1024,
        "Rust test listing output budget exceeded"
    );
    let text = std::str::from_utf8(bytes).context("Rust test listing was not UTF-8")?;
    let mut names = Vec::new();
    for line in text.lines() {
        if let Some(name) = line.strip_suffix(": test") {
            anyhow::ensure!(
                name.len() <= 8192 && !name.contains('\0'),
                "Malformed Rust test identity"
            );
            if name == filter
                || name
                    .strip_suffix(filter)
                    .is_some_and(|prefix| prefix.ends_with("::"))
            {
                names.push(name.to_owned())
            }
        }
    }
    Ok(names)
}
#[cfg(test)]
mod rust_test_artifact_tests {
    use super::*;
    #[test]
    fn exact_qualified_listing_never_runs_or_substitutes_a_sibling() {
        assert_eq!(
            rust_harness_names(b"module::chosen: test\nmodule::other: test\n", "chosen").unwrap(),
            vec!["module::chosen"]
        );
        assert!(rust_harness_names(b"one::chosen: test\ntwo::chosen: test\n", "chosen").is_err());
        assert!(
            rust_harness_names(b"module::unchosen: test\n", "chosen")
                .unwrap()
                .is_empty()
        );
        assert_eq!(
            rust_harness_names(b"one::chosen: test\ntwo::chosen: test\n", "one::chosen").unwrap(),
            vec!["one::chosen"]
        );
    }
    #[test]
    fn compiler_artifacts_are_pinned_to_the_owned_runtime_and_target() {
        let root = tempfile::tempdir().unwrap();
        let target = tempfile::tempdir().unwrap();
        let exe = target.path().join("selected");
        std::fs::write(&exe, b"binary").unwrap();
        std::fs::write(
            root.path().join("Cargo.toml"),
            "[package]\nname=\"selected\"\nversion=\"0.1.0\"\n[lib]\npath=\"lib.rs\"\n",
        )
        .unwrap();
        let source = root.path().join("lib.rs");
        std::fs::write(&source, b"#[test]fn selected(){}").unwrap();
        let value = serde_json::json!({"reason":"compiler-artifact","profile":{"test":true},"manifest_path":root.path().join("Cargo.toml"),"executable":exe,"target":{"name":"selected","kind":["lib"],"src_path":source}});
        assert_eq!(
            rust_test_artifacts(
                &serde_json::to_vec(&value).unwrap(),
                root.path(),
                target.path()
            )
            .unwrap()
            .len(),
            1
        );
        let foreign = tempfile::tempdir().unwrap();
        assert!(
            rust_test_artifacts(
                &serde_json::to_vec(&value).unwrap(),
                foreign.path(),
                target.path()
            )
            .is_err()
        );
        assert!(
            rust_test_artifacts(
                &serde_json::to_vec(&value).unwrap(),
                root.path(),
                foreign.path()
            )
            .is_err()
        );
        std::fs::remove_file(exe).unwrap();
        assert!(
            rust_test_artifacts(
                &serde_json::to_vec(&value).unwrap(),
                root.path(),
                target.path()
            )
            .is_err()
        );
    }
    #[test]
    fn compiler_diagnostics_cannot_impersonate_a_harness() {
        let root = tempfile::tempdir().unwrap();
        let target = tempfile::tempdir().unwrap();
        for bytes in [
            b"not json".as_slice(),
            br#"{"reason":"compiler-message","executable":"/tmp/fake","profile":{"test":true}}"#
                .as_slice(),
        ] {
            assert!(rust_test_artifacts(bytes, root.path(), target.path()).is_err())
        }
        assert!(rust_harness_names(&vec![b'x'; 1024 * 1024 + 1], "chosen").is_err());
    }
}
fn rust_cargo_tool() -> Result<(PathBuf, PathBuf, RustExecutableIdentity)> {
    let path = std::env::var_os("PATH").context("Cargo is not installed on the engine PATH")?;
    for dir in std::env::split_paths(&path) {
        if !dir.is_absolute() {
            continue;
        }
        let executable = dir.join(if cfg!(windows) { "cargo.exe" } else { "cargo" });
        if executable.is_file() {
            let canonical = executable.canonicalize()?;
            let identity = rust_executable_identity(&canonical)?;
            return Ok((executable, canonical, identity));
        }
    }
    anyhow::bail!("Cargo is unavailable. Install the Rust toolchain before Debug test.")
}
fn rust_cargo_current(tool: &(PathBuf, PathBuf, RustExecutableIdentity)) -> Result<()> {
    anyhow::ensure!(
        tool.0.canonicalize()? == tool.1 && rust_executable_identity(&tool.1)? == tool.2,
        "The Cargo executable changed during Rust test preparation"
    );
    Ok(())
}
fn rust_builtin_harness(value: &serde_json::Value, runtime: &Path, source: &Path) -> Result<()> {
    let path = value
        .get("manifest_path")
        .and_then(|v| v.as_str())
        .context("Rust compiler artifact has no exact package manifest")?;
    let original = std::fs::symlink_metadata(path)?;
    anyhow::ensure!(
        original.is_file() && !original.file_type().is_symlink(),
        "Rust package manifest is not an ordinary file"
    );
    let manifest = Path::new(path).canonicalize()?;
    anyhow::ensure!(
        manifest == runtime.join("Cargo.toml").canonicalize()?,
        "Rust compiler artifact belongs to another package manifest"
    );
    let meta = std::fs::symlink_metadata(&manifest)?;
    anyhow::ensure!(
        meta.is_file() && meta.len() <= 1048576,
        "Rust package manifest is not a bounded ordinary file"
    );
    let text = std::fs::read_to_string(&manifest)?;
    let body: toml::Value = text
        .parse()
        .context("Cannot prove the built-in Rust test harness from this package manifest")?;
    let name = value
        .pointer("/target/name")
        .and_then(|v| v.as_str())
        .context("Rust test target has no name")?;
    let kinds = value
        .pointer("/target/kind")
        .and_then(|v| v.as_array())
        .context("Rust test target has no kind")?;
    anyhow::ensure!(kinds.len() == 1, "Rust test target kind is ambiguous");
    let kind = kinds[0]
        .as_str()
        .context("Malformed Rust test target kind")?;
    let package = body
        .get("package")
        .and_then(|v| v.get("name"))
        .and_then(|v| v.as_str())
        .context("Rust package identity is unavailable")?;
    let same = |path: &str| runtime.join(path).canonicalize().ok().as_deref() == Some(source);
    let default_source = |family: &str| {
        if family == "bin" {
            same(&format!("src/bin/{name}.rs"))
                || same(&format!("src/bin/{name}/main.rs"))
                || (name == package && same("src/main.rs"))
        } else {
            same(&format!("tests/{name}.rs")) || same(&format!("tests/{name}/main.rs"))
        }
    };
    let target = if matches!(kind, "lib" | "proc-macro") {
        let target = body.get("lib");
        if let Some(target) = target {
            anyhow::ensure!(target.is_table(), "Malformed Rust library target")
        };
        let expected = target
            .and_then(|v| v.get("name"))
            .and_then(|v| v.as_str())
            .map(str::to_owned)
            .unwrap_or_else(|| package.replace('-', "_"));
        anyhow::ensure!(
            name == expected
                && same(
                    target
                        .and_then(|v| v.get("path"))
                        .and_then(|v| v.as_str())
                        .unwrap_or("src/lib.rs")
                ),
            "Rust test library does not match the admitted package source"
        );
        target
    } else if matches!(kind, "bin" | "test") {
        let declared = body
            .get(kind)
            .map(|v| {
                v.as_array()
                    .context("Malformed Rust test target declarations")
            })
            .transpose()?;
        let matches = declared
            .into_iter()
            .flatten()
            .filter(|v| {
                v.get("name").and_then(|v| v.as_str()) == Some(name)
                    || v.get("path").and_then(|v| v.as_str()).is_some_and(same)
            })
            .collect::<Vec<_>>();
        anyhow::ensure!(
            matches.len() <= 1,
            "Rust test target declarations are ambiguous"
        );
        let target = matches.first().copied();
        if let Some(target) = target {
            anyhow::ensure!(
                target.is_table()
                    && target
                        .get("name")
                        .and_then(|v| v.as_str())
                        .is_none_or(|n| n == name),
                "Rust test target identity changed"
            );
            if let Some(path) = target.get("path").and_then(|v| v.as_str()) {
                anyhow::ensure!(same(path), "Rust test target source changed")
            } else {
                anyhow::ensure!(
                    default_source(kind),
                    "Rust test target has no proven default source"
                )
            }
        } else {
            let auto = if kind == "bin" {
                "autobins"
            } else {
                "autotests"
            };
            anyhow::ensure!(
                body.get("package")
                    .and_then(|v| v.get(auto))
                    .and_then(|v| v.as_bool())
                    != Some(false)
                    && default_source(kind),
                "Rust test target is not a proven built-in default"
            )
        };
        target
    } else {
        anyhow::bail!("This Rust target kind does not provide a proven built-in test harness")
    };
    anyhow::ensure!(
        target
            .and_then(|v| v.get("harness"))
            .is_none_or(|v| v.as_bool() == Some(true)),
        "Rust target uses a custom or unproven harness; Debug refused before listing or running it"
    );
    Ok(())
}
struct TestProcess {
    child: tokio::process::Child,
    pid: u32,
}
impl Drop for TestProcess {
    fn drop(&mut self) {
        #[cfg(unix)]
        unsafe {
            libc::kill(-(self.pid as i32), libc::SIGKILL);
        }
        let _ = self.child.start_kill();
    }
}
async fn test_preparation_output(
    command: tokio::process::Command,
) -> anyhow::Result<(Vec<u8>, Vec<u8>)> {
    rust_test_command_output_with_limit(command, std::time::Duration::from_secs(120)).await
}
async fn rust_test_command_output_with_limit(
    mut command: tokio::process::Command,
    limit: std::time::Duration,
) -> anyhow::Result<(Vec<u8>, Vec<u8>)> {
    use tokio::io::AsyncReadExt;
    async fn bounded<R: tokio::io::AsyncRead + Unpin>(stream: R) -> anyhow::Result<Vec<u8>> {
        let mut bytes = Vec::new();
        stream
            .take(8 * 1024 * 1024 + 1)
            .read_to_end(&mut bytes)
            .await?;
        anyhow::ensure!(
            bytes.len() <= 8 * 1024 * 1024,
            "Test preparation output budget exceeded"
        );
        Ok(bytes)
    }
    command
        .stdin(std::process::Stdio::null())
        .stdout(std::process::Stdio::piped())
        .stderr(std::process::Stdio::piped())
        .kill_on_drop(true);
    #[cfg(unix)]
    command.process_group(0);
    let mut child = command
        .spawn()
        .context("Could not start the test preparation tool")?;
    let stdout = child.stdout.take().context("Test preparation stdout unavailable")?;
    let stderr = child.stderr.take().context("Test preparation stderr unavailable")?;
    let mut running = TestProcess {
        pid: child.id().context("Test preparation process ID missing")?,
        child,
    };
    let read = async {
        let (out, err, status) = tokio::try_join!(bounded(stdout), bounded(stderr), async {
            Ok::<_, anyhow::Error>(running.child.wait().await?)
        })?;
        anyhow::ensure!(
            status.success(),
            "Test preparation failed: {}",
            String::from_utf8_lossy(&err[..err.len().min(16384)])
        );
        Ok((out, err))
    };
    tokio::time::timeout(limit, read)
        .await
        .context("Test preparation exceeded its time budget")?
}
#[cfg(test)]
async fn prepare_rust_selected_test_inner(
    plan: &mut hick_plugins::testing::TestDebugCommand,
    filter: &str,
    target: &Path,
    on_build: &mut (dyn FnMut(BuildOutput) + Send),
) -> Result<RustTestArtifact> {
    anyhow::ensure!(
        !filter.is_empty() && filter.len() <= 8192 && !filter.contains('\0'),
        "Rust test debug requires one literal saved test identity"
    );
    let runtime_path = plan.cwd.canonicalize()?;
    let runtime = same_file::Handle::from_path(&runtime_path)?;
    let manifest_before = std::fs::read(runtime_path.join("Cargo.toml"))?;
    anyhow::ensure!(
        manifest_before.len() <= 1048576,
        "Rust manifest preparation budget exceeded"
    );
    let runtime_current = || -> Result<()> {
        anyhow::ensure!(
            plan.cwd.canonicalize()? == runtime_path
                && same_file::Handle::from_path(&plan.cwd)? == runtime,
            "Rust runtime directory was replaced during preparation"
        );
        anyhow::ensure!(
            std::fs::read(runtime_path.join("Cargo.toml"))? == manifest_before,
            "Rust package manifest changed during preparation"
        );
        Ok(())
    };
    let cargo = rust_cargo_tool()?;
    rust_cargo_current(&cargo)?;
    let mut command = tokio::process::Command::new(&cargo.0);
    command
        .current_dir(&plan.cwd)
        .args(["test", "--no-run", "--message-format=json", "--target-dir"])
        .arg(target)
        .env("CARGO_INCREMENTAL", "0");
    on_build(BuildOutput::Note(
        "Preparing saved Rust test harnesses; no test bodies run during compiler discovery".into(),
    ));
    let (output, stderr) = test_preparation_output(command).await?;
    rust_cargo_current(&cargo)?;
    runtime_current()?;
    if !stderr.is_empty() {
        on_build(BuildOutput::Note(
            String::from_utf8_lossy(&stderr[..stderr.len().min(16384)]).into_owned(),
        ))
    }
    let artifacts = rust_test_artifacts(&output, &plan.cwd, target)?;
    let mut selected = None;
    for artifact in artifacts {
        runtime_current()?;
        rust_artifact_current(&artifact)?;
        let mut list = tokio::process::Command::new(&artifact.executable);
        list.current_dir(&plan.cwd)
            .args(["--list", "--format", "terse"]);
        let (names, _) = test_preparation_output(list).await?;
        rust_artifact_current(&artifact)?;
        runtime_current()?;
        for name in rust_harness_names(&names, filter)? {
            anyhow::ensure!(
                selected.is_none(),
                "The selected Rust test matches more than one compiled harness. Choose a qualified collected identity."
            );
            selected = Some((artifact.clone(), name));
        }
    }
    let (artifact, name) = selected.context(
        "The saved Rust test identity is absent from the freshly prepared compiler artifacts",
    )?;
    plan.program = artifact.executable.clone();
    plan.launch = serde_json::json!({"args":[name,"--exact","--nocapture"]});
    Ok(artifact)
}

#[cfg(test)]
async fn prepare_rust_selected_test(
    plan: &mut hick_plugins::testing::TestDebugCommand,
    filter: &str,
    target: &Path,
    on_build: &mut (dyn FnMut(BuildOutput) + Send),
) -> Result<RustTestArtifact> {
    tokio::time::timeout(
        std::time::Duration::from_secs(120),
        prepare_rust_selected_test_inner(plan, filter, target, on_build),
    )
    .await
    .context("Rust test preparation exceeded its aggregate time budget")?
}
#[cfg(test)]
mod rust_test_prepare_live {
    use super::*;
    #[tokio::test]
    async fn genuine_cargo_artifact_lists_without_bodies_and_loads_only_exact_case() {
        let root = tempfile::tempdir().unwrap();
        let target = tempfile::tempdir().unwrap();
        std::fs::create_dir(root.path().join("src")).unwrap();
        std::fs::write(
            root.path().join("Cargo.toml"),
            "[package]\nname=\"owned-debug-test\"\nversion=\"0.1.0\"\nedition=\"2024\"\n",
        )
        .unwrap();
        let source = "#[cfg(test)]mod tests{#[test]fn chosen(){std::fs::write(\"chosen-ran\",b\"ok\").unwrap();}#[test]fn sibling(){std::fs::write(\"sibling-ran\",b\"wrong\").unwrap();}}";
        std::fs::write(root.path().join("src/lib.rs"), source).unwrap();
        let mut plan = hick_plugins::testing::TestDebugCommand {
            title: "owned test fixture".into(),
            framework: "libtest",
            preparation: None,
            cwd: root.path().to_owned(),
            program: root.path().join("src/lib.rs"),
            launch: serde_json::json!({}),
        };
        let mut notes = Vec::new();
        let artifact =
            prepare_rust_selected_test(&mut plan, "chosen", target.path(), &mut |output| {
                notes.push(output)
            })
            .await
            .unwrap();
        assert_eq!(
            plan.launch["args"],
            serde_json::json!(["tests::chosen", "--exact", "--nocapture"])
        );
        assert!(!root.path().join("chosen-ran").exists());
        assert!(!root.path().join("sibling-ran").exists());
        rust_artifact_current(&artifact).unwrap();
        let mut run = tokio::process::Command::new(&plan.program);
        run.current_dir(&plan.cwd)
            .args(["tests::chosen", "--exact", "--nocapture"]);
        test_preparation_output(run).await.unwrap();
        assert_eq!(
            std::fs::read(root.path().join("chosen-ran")).unwrap(),
            b"ok"
        );
        assert!(!root.path().join("sibling-ran").exists());
        assert_eq!(
            std::fs::read_to_string(root.path().join("src/lib.rs")).unwrap(),
            source
        );
    }
}
#[cfg(test)]
mod rust_test_custom_harness_witness {
    use super::*;
    #[tokio::test]
    async fn genuine_custom_harness_is_refused_before_any_list_execution() {
        let root = tempfile::tempdir().unwrap();
        let target = tempfile::tempdir().unwrap();
        std::fs::create_dir(root.path().join("src")).unwrap();
        std::fs::write(root.path().join("Cargo.toml"),"[workspace]\n[package]\nname=\"custom-harness\"\nversion=\"0.1.0\"\nedition=\"2024\"\n[lib]\nharness=false\n").unwrap();
        std::fs::write(
            root.path().join("src/lib.rs"),
            "fn main(){std::fs::write(\"custom-main-ran\",b\"wrong\").unwrap();}",
        )
        .unwrap();
        let mut plan = hick_plugins::testing::TestDebugCommand {
            title: "owned custom fixture".into(),
            framework: "libtest",
            preparation: None,
            cwd: root.path().to_owned(),
            program: root.path().join("src/lib.rs"),
            launch: serde_json::json!({}),
        };
        let error = prepare_rust_selected_test(&mut plan, "chosen", target.path(), &mut |_| {})
            .await
            .unwrap_err();
        assert!(
            error.to_string().contains("custom or unproven harness"),
            "{error:#}"
        );
        assert!(!root.path().join("custom-main-ran").exists());
    }
    #[cfg(unix)]
    #[tokio::test]
    async fn timed_preparation_kills_its_owned_descendant_group() {
        let root = tempfile::tempdir().unwrap();
        let pidfile = root.path().join("child.pid");
        let mut command = tokio::process::Command::new("/bin/sh");
        command
            .args([
                "-c",
                "sleep 30 & echo $! > \"$1\"; wait",
                "owned-cleanup-fixture",
            ])
            .arg(&pidfile);
        assert!(
            rust_test_command_output_with_limit(command, std::time::Duration::from_millis(300))
                .await
                .is_err()
        );
        let pid: libc::pid_t = std::fs::read_to_string(pidfile)
            .unwrap()
            .trim()
            .parse()
            .unwrap();
        for _ in 0..100 {
            if unsafe { libc::kill(pid, 0) } != 0 {
                return;
            }
            tokio::time::sleep(std::time::Duration::from_millis(20)).await;
        }
        panic!("Owned Rust preparation descendant survived timeout");
    }
}

#[path = "rust_test_source_proof.rs"]
mod rust_test_source_proof;
struct PreparedRustTest {
    artifact: RustTestArtifact,
    source: rust_test_source_proof::Preparation,
}
impl PreparedRustTest {
    fn current(&self) -> Result<()> {
        rust_artifact_current(&self.artifact)?;
        self.source.current()
    }
}
async fn prepare_rust_selected_test_proven_inner(
    plan: &mut hick_plugins::testing::TestDebugCommand,
    filter: &str,
    target: &Path,
    selection: rust_test_source_proof::Selection,
    metadata_tool: rust_test_source_proof::MetadataTool,
    physical: Option<(&Path, &BTreeMap<String, String>)>,
    on_build: &mut (dyn FnMut(BuildOutput) + Send),
) -> Result<PreparedRustTest> {
    anyhow::ensure!(
        !filter.is_empty() && filter.len() <= 8192 && !filter.contains('\0'),
        "Rust test debug requires one literal saved test identity"
    );
    let runtime_path = plan.cwd.canonicalize()?;
    let runtime = same_file::Handle::from_path(&runtime_path)?;
    let manifest_before = std::fs::read(runtime_path.join("Cargo.toml"))?;
    anyhow::ensure!(
        manifest_before.len() <= 1048576,
        "Rust manifest preparation budget exceeded"
    );
    let runtime_current = || -> Result<()> {
        anyhow::ensure!(
            plan.cwd.canonicalize()? == runtime_path
                && same_file::Handle::from_path(&plan.cwd)? == runtime,
            "Rust runtime directory was replaced during preparation"
        );
        anyhow::ensure!(
            std::fs::read(runtime_path.join("Cargo.toml"))? == manifest_before,
            "Rust package manifest changed during preparation"
        );
        Ok(())
    };
    let cargo = rust_cargo_tool()?;
    rust_cargo_current(&cargo)?;
    let mut metadata = tokio::process::Command::new(&cargo.0);
    metadata
        .current_dir(&plan.cwd)
        .args(["metadata", "--no-deps", "--format-version=1"]);
    rust_held_cwd(&mut metadata, &runtime)?;
    let (reading, _) = test_preparation_output(metadata).await?;
    rust_cargo_current(&cargo)?;
    runtime_current()?;
    selection.current()?;
    let source = rust_test_source_proof::Preparation::capture(
        selection,
        &serde_json::from_slice(&reading)?,
        &runtime_path,
        physical,
    )?;
    let mut command = tokio::process::Command::new(&cargo.0);
    command
        .current_dir(&plan.cwd)
        .args(["test", "--no-run", "--message-format=json", "--target-dir"])
        .arg(target)
        .env("CARGO_INCREMENTAL", "0");
    rust_held_cwd(&mut command, &runtime)?;
    on_build(BuildOutput::Note(
        "Preparing saved Rust test harnesses; no test bodies run during compiler discovery".into(),
    ));
    let (output, stderr) = test_preparation_output(command).await?;
    rust_cargo_current(&cargo)?;
    runtime_current()?;
    if !stderr.is_empty() {
        on_build(BuildOutput::Note(
            String::from_utf8_lossy(&stderr[..stderr.len().min(16384)]).into_owned(),
        ))
    }
    source.current()?;
    let artifacts = rust_test_artifacts(&output, &plan.cwd, target)?;
    let mut selected = None;
    for artifact in artifacts {
        source.admit_artifact(&artifact)?;
        runtime_current()?;
        rust_artifact_current(&artifact)?;
        let mut list = tokio::process::Command::new(&artifact.executable);
        list.current_dir(&plan.cwd)
            .args(["--list", "--format", "terse"]);
        rust_held_cwd(&mut list, &runtime)?;
        source.current()?;
        let (names, _) = test_preparation_output(list).await?;
        source.current()?;
        rust_artifact_current(&artifact)?;
        runtime_current()?;
        if let Some(name) =
            source.listed_identity(&artifact, &rust_harness_candidates(&names, filter)?)?
        {
            anyhow::ensure!(
                selected.is_none(),
                "The selected Rust test matches more than one compiled harness. Choose a qualified collected identity."
            );
            selected = Some((artifact.clone(), name));
        }
    }
    let (artifact, name) = selected.context(
        "The saved Rust test identity is absent from the freshly prepared compiler artifacts",
    )?;
    let crate_name = rust_artifact_crate_name(&output, &artifact.executable)?;
    source
        .verify_compiled(&metadata_tool, &artifact, &name, &crate_name)
        .await?;
    source.current()?;
    runtime_current()?;
    let mut args = vec![name, "--exact".into(), "--nocapture".into()];
    if source.ignored() {
        args.push("--include-ignored".into())
    }
    plan.program = artifact.executable.clone();
    plan.launch = serde_json::json!({"args":args});
    Ok(PreparedRustTest { artifact, source })
}

async fn prepare_rust_selected_test_proven(
    plan: &mut hick_plugins::testing::TestDebugCommand,
    filter: &str,
    target: &Path,
    selection: rust_test_source_proof::Selection,
    metadata_tool: rust_test_source_proof::MetadataTool,
    physical: Option<(&Path, &BTreeMap<String, String>)>,
    on_build: &mut (dyn FnMut(BuildOutput) + Send),
) -> Result<PreparedRustTest> {
    tokio::time::timeout(
        std::time::Duration::from_secs(120),
        prepare_rust_selected_test_proven_inner(
            plan,
            filter,
            target,
            selection,
            metadata_tool,
            physical,
            on_build,
        ),
    )
    .await
    .context("Rust test preparation exceeded its aggregate time budget")?
}
fn rust_held_cwd(command: &mut tokio::process::Command, root: &same_file::Handle) -> Result<()> {
    #[cfg(unix)]
    {
        use std::os::fd::AsRawFd;
        let directory = root.as_file().try_clone()?;
        unsafe {
            command.pre_exec(move || {
                if libc::fchdir(directory.as_raw_fd()) == 0 {
                    Ok(())
                } else {
                    Err(std::io::Error::last_os_error())
                }
            });
        }
    }
    #[cfg(not(unix))]
    {
        let _ = (command, root);
        anyhow::bail!("Pinned Rust compiler working directories are unavailable on this host")
    };
    Ok(())
}
fn rust_artifact_crate_name(output: &[u8], executable: &Path) -> Result<String> {
    let mut names = std::collections::BTreeSet::new();
    for line in output.split(|v| *v == b'\n') {
        if line.is_empty() {
            continue;
        }
        let value: serde_json::Value = serde_json::from_slice(line)?;
        if value.get("reason").and_then(|v| v.as_str()) == Some("compiler-artifact")
            && value
                .get("executable")
                .and_then(|v| v.as_str())
                .and_then(|p| Path::new(p).canonicalize().ok())
                .as_deref()
                == Some(executable)
        {
            names.insert(
                value
                    .pointer("/target/name")
                    .and_then(|v| v.as_str())
                    .context("Compiled Rust target name missing")?
                    .to_owned(),
            );
        }
    }
    anyhow::ensure!(names.len() == 1, "Compiled Rust target name is ambiguous");
    Ok(names.into_iter().next().unwrap())
}
</ui:copy>

<ui:file path="crates/hickory-cli/src/test_debug_sessions.rs"><ui:paste select="#test-debug-session-inputs"/><ui:paste select="#test-debug-session-launch"/><ui:paste select="#rust-test-debug-artifact-preparation"/></ui:file>

## Hand a selected C# test host to the debugger

### Use the selected SDK test platform

Build the helper against the same SDK that supplies the VSTest console. Its protocol assemblies come from that SDK.

<ui:copy id="vstest-sdk-client-project">
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <OutputType>Exe</OutputType>
    <TargetFramework>net10.0</TargetFramework>
    <ImplicitUsings>enable</ImplicitUsings>
    <Nullable>enable</Nullable>
  </PropertyGroup>
  <ItemGroup>
    <Reference Include="Microsoft.VisualStudio.TestPlatform.ObjectModel"
               HintPath="$(MSBuildToolsPath)/Microsoft.VisualStudio.TestPlatform.ObjectModel.dll" />
    <Reference Include="Microsoft.TestPlatform.VsTestConsole.TranslationLayer"
               HintPath="$(MSBuildToolsPath)/Microsoft.TestPlatform.VsTestConsole.TranslationLayer.dll" />
    <Reference Include="Microsoft.TestPlatform.CommunicationUtilities"
               HintPath="$(MSBuildToolsPath)/Microsoft.TestPlatform.CommunicationUtilities.dll" />
    <Reference Include="Microsoft.TestPlatform.CoreUtilities"
               HintPath="$(MSBuildToolsPath)/Microsoft.TestPlatform.CoreUtilities.dll" />
    <Reference Include="Microsoft.TestPlatform.PlatformAbstractions"
               HintPath="$(MSBuildToolsPath)/Microsoft.TestPlatform.PlatformAbstractions.dll" />
    <Reference Include="Microsoft.TestPlatform.Utilities"
               HintPath="$(MSBuildToolsPath)/Microsoft.TestPlatform.Utilities.dll" />
    <Reference Include="Newtonsoft.Json" HintPath="$(MSBuildToolsPath)/Newtonsoft.Json.dll" />
  </ItemGroup>
</Project>
</ui:copy>

<ui:file path="crates/hickory-cli/src/test_debug_vstest/Hickory.TestDebug.VSTest.csproj"><ui:paste select="#vstest-sdk-client-project"/></ui:file>

### Run one case from the admitted source range

Request source locations from VSTest, then match the file, declaration range and method name.
The same adapter can emit structured native case identities and source
locations for one built assembly. Listing ends after discovery, before a
test host is asked to execute any selected cases. Missing source information
stays absent. Pass one native case to the runner. Missing and ambiguous matches refuse before test bodies execute.

<ui:copy id="vstest-exact-case">
using System.Diagnostics;
using System.Text.Json;
using Microsoft.TestPlatform.VsTestConsole.TranslationLayer;
using Microsoft.VisualStudio.TestPlatform.ObjectModel;
using Microsoft.VisualStudio.TestPlatform.ObjectModel.Client;
using Microsoft.VisualStudio.TestPlatform.ObjectModel.Client.Interfaces;
using Microsoft.VisualStudio.TestPlatform.ObjectModel.Logging;

bool listOnly = args.Length == 3 && args[2] == "--list";
bool profileOnly = (args.Length == 4 || args.Length == 5) && args[2] == "--profile";
bool runOnly = args.Length == 7 && args[6] == "--run";
bool profileSource = args.Length == 8 && args[6] == "--profile";
int firstLine = 0;
int lastLine = 0;
if (!listOnly && !profileOnly && ((args.Length != 6 && !runOnly && !profileSource)
    || !int.TryParse(args[3], out firstLine) || firstLine < 1
    || !int.TryParse(args[4], out lastLine) || lastLine < firstLine
    || string.IsNullOrWhiteSpace(args[5])))
{
    Console.Error.WriteLine("Expected VSTest path and test assembly followed by --list or a source path, line range and method name.");
    return 2;
}

string assembly = Path.GetFullPath(args[1]);
StringComparison pathComparison = OperatingSystem.IsWindows()
    ? StringComparison.OrdinalIgnoreCase : StringComparison.Ordinal;
const string settings = """
<RunSettings><RunConfiguration>
<CollectSourceInformation>true</CollectSourceInformation>
</RunConfiguration></RunSettings>
""";
var wrapper = new VsTestConsoleWrapper(Path.GetFullPath(args[0]));
Host? profiledHost = null;
try
{
    var discovery = new Discovery();
    wrapper.DiscoverTests([assembly], settings, discovery);
    if (discovery.Aborted || discovery.Overflow)
        throw new InvalidOperationException("VSTest discovery was incomplete.");

    var assemblyCases = discovery.Tests.Where(test =>
        string.Equals(test.Source, assembly, pathComparison));
    if (listOnly)
    {
        var cases = assemblyCases.Select(test =>
        {
            string? file = test.LineNumber > 0 && test.CodeFilePath is { } path && Path.IsPathFullyQualified(path)
                ? path : null;
            return new { id = test.FullyQualifiedName, name = test.DisplayName, path = file,
                line = file is null ? (int?)null : test.LineNumber };
        }).ToArray();
        Console.WriteLine(JsonSerializer.Serialize(new { kind = "discovered", version = 1, cases }));
        return 0;
    }

    if (profileOnly)
    {
        var requested = assemblyCases.Where(test => args.Length == 4
            || string.Equals(test.FullyQualifiedName, args[4], StringComparison.Ordinal)).ToArray();
        if (requested.Length == 0)
            throw new InvalidOperationException("VSTest found no tests for the profiling selection.");

        var result = new Run();
        profiledHost = new Host(Path.GetFullPath(args[3]));
        wrapper.RunTestsWithCustomTestHost(requested, settings, result, profiledHost);
        if (result.Complete is not { IsAborted: false, IsCanceled: false } completed
            || completed.TestRunStatistics is not { ExecutedTests: > 0 } profileStatistics)
            throw new InvalidOperationException("VSTest did not complete a profiled test.");
        Console.WriteLine(JsonSerializer.Serialize(new { kind = "finished", executed = profileStatistics.ExecutedTests,
            failed = profileStatistics[TestOutcome.Failed] }));
        return profileStatistics[TestOutcome.Failed] != 0 ? 1 : 0;
    }

    string source = Path.GetFullPath(args[2]);
    var selected = assemblyCases.Where(test =>
        string.Equals(test.CodeFilePath, source, pathComparison)
        && test.LineNumber >= firstLine && test.LineNumber <= lastLine
        && test.FullyQualifiedName.EndsWith("." + args[5], StringComparison.Ordinal))
        .Take(2).ToArray();
    if (selected.Length != 1)
        throw new InvalidOperationException("Expected one VSTest case at the selected source declaration.");

    var run = new Run();
    if (runOnly)
    {
        wrapper.RunTests(selected, settings, run);
    }
    else if (profileSource)
    {
        profiledHost = new Host(Path.GetFullPath(args[7]));
        wrapper.RunTestsWithCustomTestHost(selected, settings, run, profiledHost);
    }
    else
    {
        using var host = new Host();
        wrapper.RunTestsWithCustomTestHost(selected, settings, run, host);
    }
    if (run.Complete is not { IsAborted: false, IsCanceled: false } complete
        || complete.TestRunStatistics is not { ExecutedTests: 1 } statistics)
        throw new InvalidOperationException("VSTest did not complete exactly one test.");
    Console.WriteLine(JsonSerializer.Serialize(new { kind = "finished", executed = 1,
        failed = statistics[TestOutcome.Failed] }));
    return statistics[TestOutcome.Failed] != 0 ? 1 : 0;
}
catch (Exception error)
{
    Console.Error.WriteLine(error.Message);
    return 1;
}
finally
{
    try { wrapper.EndSession(); }
    finally { profiledHost?.Dispose(); }
}

</ui:copy>

### Refuse incomplete test discovery

Discovery items arrive in batches and in the last callback. Reconcile the total and reject aborted or oversized listings before selecting a case.

<ui:copy id="vstest-collect-source">
sealed class Discovery : ITestDiscoveryEventsHandler
{
    private const int MaxCases = 50_000;
    public List<TestCase> Tests { get; } = [];
    public bool Aborted { get; private set; }
    public bool Overflow { get; private set; }

    public void HandleDiscoveredTests(IEnumerable<TestCase>? tests)
    {
        foreach (var test in tests ?? [])
        {
            if (Tests.Count == MaxCases)
            {
                Overflow = true;
                break;
            }
            Tests.Add(test);
        }
    }

    public void HandleDiscoveryComplete(long total, IEnumerable<TestCase>? tests, bool aborted)
    {
        HandleDiscoveredTests(tests);
        Aborted = aborted || total != Tests.Count;
    }

    public void HandleLogMessage(TestMessageLevel level, string? message) => Console.Error.WriteLine(message);
    public void HandleRawMessage(string message) {}
}

</ui:copy>

### Wait for debugger configuration

Use the structured VSTest callback to identify the host. Hold the callback until the caller confirms configuration. For a host the helper launches directly, verify readiness against its own child PID. Keep child output off the protocol stream.

The profiling launch gives the private EventPipe address only to the test
host. VSTest's controller and discovery processes run without that address.
The collector resumes the host after the EventPipe session is ready. Close
the VSTest session before cleaning up its test host, giving the runtime a
chance to finish emitting trace metadata.

<ui:copy id="vstest-owned-host">
sealed class Host(string? diagnosticPort = null) : ITestHostLauncher2, IDisposable
{
    private Process? process;
    private bool announced;
    public bool IsDebug => diagnosticPort is null;
    public int LaunchTestHost(TestProcessStartInfo info) => LaunchTestHost(info, default);

    public int LaunchTestHost(TestProcessStartInfo info, CancellationToken cancellation)
    {
        if (process is not null)
            throw new InvalidOperationException("VSTest requested a second test host.");
        var start = new ProcessStartInfo(info.FileName ?? throw new InvalidOperationException("VSTest host executable is missing."), info.Arguments ?? "")
        {
            WorkingDirectory = info.WorkingDirectory,
            UseShellExecute = false,
            RedirectStandardOutput = true,
        };
        if (info.EnvironmentVariables is not null)
            foreach (var pair in info.EnvironmentVariables)
                start.Environment[pair.Key] = pair.Value;
        if (diagnosticPort is null)
            start.Environment["VSTEST_HOST_DEBUG"] = "1";
        else
        {
            start.Environment.Remove("VSTEST_HOST_DEBUG");
            start.Environment["DOTNET_DiagnosticPorts"] = diagnosticPort;

        }

        process = Process.Start(start) ?? throw new InvalidOperationException("Could not start the VSTest host.");
        if (diagnosticPort is not null)
        {
            Console.WriteLine(JsonSerializer.Serialize(new { kind = "profile-host", processId = process.Id }));
            _ = process.StandardOutput.BaseStream.CopyToAsync(Stream.Null);
            return process.Id;
        }
        using var budget = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
        budget.CancelAfter(TimeSpan.FromSeconds(20));
        string prefix = $"Process Id: {process.Id},";
        for (int i = 0; i < 64; i++)
        {
            string? line = process.StandardOutput.ReadLineAsync(budget.Token).AsTask().GetAwaiter().GetResult();
            if (line is null)
                break;
            if (line.StartsWith(prefix, StringComparison.Ordinal) && !process.HasExited)
            {
                Announce(process.Id, cancellation);
                _ = process.StandardOutput.BaseStream.CopyToAsync(Stream.Null);
                return process.Id;
            }
        }
        throw new InvalidOperationException("The owned VSTest host did not wait for a debugger.");
    }

    public bool AttachDebuggerToProcess(int pid) => AttachDebuggerToProcess(pid, default);

    public bool AttachDebuggerToProcess(int pid, CancellationToken cancellation)
    {
        if (diagnosticPort is not null || pid <= 0)
            return false;
        if (process is null)
            process = Process.GetProcessById(pid);
        if (process.Id != pid || process.HasExited)
            return false;
        if (!announced)
            Announce(pid, cancellation);
        return true;
    }

    private void Announce(int pid, CancellationToken cancellation)
    {
        using var budget = CancellationTokenSource.CreateLinkedTokenSource(cancellation);
        budget.CancelAfter(TimeSpan.FromSeconds(40));
        Console.WriteLine(JsonSerializer.Serialize(new { kind = "attach", processId = pid }));
        using var input = new StreamReader(Console.OpenStandardInput());
        if (input.ReadLineAsync(budget.Token).AsTask().GetAwaiter().GetResult() != "attached")
            throw new InvalidOperationException("Hickory did not acknowledge debugger attachment.");
        announced = true;
    }

    public void Dispose()
    {
        if (process is null) return;
        using (process)
        {
            try
            {
                if (diagnosticPort is not null && !process.HasExited) process.WaitForExit(3000);
                if (!process.HasExited) process.Kill(entireProcessTree: true);
            }
            catch (InvalidOperationException) {}
        }
    }
}


</ui:copy>

### Report the runner result

Collect completion from VSTest itself. Report the failed assertion and the
runner's exit in both Run and Debug. Cancellation and abort leave the
structured run incomplete. The Rust debugger drains the helper's two streams,
turns the protocol's completion row into a readable summary, and reuses the
owned-runner session transcript and process exit.

<ui:copy id="vstest-run-completion">
sealed class Run : ITestRunEventsHandler
{
    private bool reportedFailure;
    public TestRunCompleteEventArgs? Complete { get; private set; }
    public int LaunchProcessWithDebuggerAttached(TestProcessStartInfo info) => throw new NotSupportedException();
    public void HandleTestRunStatsChange(TestRunChangedEventArgs? change)
    {
        if (reportedFailure || change?.NewTestResults is null)
            return;
        foreach (var result in change.NewTestResults)
        {
            if (result.Outcome != TestOutcome.Failed)
                continue;
            reportedFailure = true;
            Console.Error.WriteLine(result.DisplayName);
            Console.Error.WriteLine(result.ErrorMessage);
            Console.Error.WriteLine(result.ErrorStackTrace);
        }
    }
    public void HandleTestRunComplete(TestRunCompleteEventArgs complete, TestRunChangedEventArgs? last,
        ICollection<AttachmentSet>? attachments, ICollection<string>? executors)
    {
        HandleTestRunStatsChange(last);
        Complete = complete;
    }
    public void HandleLogMessage(TestMessageLevel level, string? message) => Console.Error.WriteLine(message);
    public void HandleRawMessage(string message) {}
}
</ui:copy>

<ui:file path="crates/hickory-cli/src/test_debug_vstest/Program.cs"><ui:paste select="#vstest-exact-case"/><ui:paste select="#vstest-collect-source"/><ui:paste select="#vstest-owned-host"/><ui:paste select="#vstest-run-completion"/></ui:file>
</ui:doc>
