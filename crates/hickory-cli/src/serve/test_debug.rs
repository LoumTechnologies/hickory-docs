use super::{
    LocalState,
    api::{ApiError, ApiResult},
    source_tests::{self, RunRequest, Selection},
};
use axum::{Json, extract::State};
use serde::Serialize;
use std::{collections::BTreeMap, path::Path};

pub(crate) const PROTOCOL: u32 = 1;
#[derive(Debug, Clone, Serialize)]
pub struct Binding {
    pub version: u32,
    pub workspace_id: String,
    pub input_path: String,
    pub input_hash: String,
    pub analysis_fingerprint: String,
    pub candidate_id: String,
    pub candidate_name: String,
    pub selection: Selection,
    pub checked_sources: BTreeMap<String, String>,
    pub language: String,
    pub framework: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub target_framework: Option<String>,
}
#[derive(Serialize)]
pub struct Plan {
    pub version: u32,
    pub test_debug_protocol: u32,
    pub available: bool,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub reason: Option<String>,
    pub workspace_id: String,
    pub input_path: String,
    pub input_hash: String,
    pub analysis_fingerprint: String,
    pub candidate_id: String,
    pub candidate_name: String,
    pub selection: Selection,
    pub source_uri: String,
    pub source_hash: String,
    pub language: String,
    pub framework: String,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub target_framework: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub framework_choices: Option<FrameworkChoices>,
    pub name: String,
    pub notices: Vec<String>,
}
#[derive(Serialize)]
pub struct FrameworkChoices {
    pub values: Vec<String>,
    pub manifest_hash: String,
}
pub(crate) struct Admission {
    pub plan: Plan,
    pub binding: Binding,
    pub launch: crate::test_debug_sessions::TestLaunch,
}
fn constructed_test_manifest(
    root: &Path,
    target: &str,
    state: &hick_lsp::document::HickDocumentState,
    entry: &Path,
    language: &str,
) -> Result<(String, String), String> {
    let host = root.join(target);
    let relative = host.strip_prefix(entry.parent().unwrap_or(root))
        .map_err(|_| "Constructed test target escaped its compiler root")?;
    if language == "ruby" {
        let path = relative.to_str().ok_or("Constructed Ruby source is not UTF-8")?;
        return Ok((path.to_owned(), captured_test_input_hash(state, path)?));
    }
    let mut dir = relative.parent().ok_or("Constructed test target has no parent")?;
    let extension = hick_plugins::dotnet_project_extension(language);
    let name = match language {
        "rust" => "Cargo.toml".into(),
        "go" => "go.mod".into(),
        "java" | "kotlin" => "JVM build file".into(),
        _ => format!("*.{}", extension.ok_or("No constructed test manifest rule for this language")?),
    };
    let paths: Vec<&str> = if let Some(tree) = &state.selected_project {
        tree.entries().keys().map(String::as_str).collect()
    } else {
        state.virtual_files.iter().map(|file| file.path.as_str()).collect()
    };
    loop {
        let mut matches = paths.iter().copied().filter(|text| {
            let path = Path::new(text);
            path.parent() == Some(dir) && match language {
                "rust" | "go" => path.file_name().is_some_and(|candidate| candidate == name.as_str()),
                "java" | "kotlin" => matches!(path.file_name().and_then(|name| name.to_str()),
                    Some("pom.xml" | "build.gradle" | "build.gradle.kts")),
                _ => path.extension().and_then(|value| value.to_str()) == extension,
            }
        });
        if let Some(path) = matches.next() {
            if matches.next().is_some() {
                return Err(format!("Constructed test ownership is ambiguous: multiple {name} files in the owning directory"));
            }
            if matches!(Path::new(path).file_name().and_then(|name| name.to_str()), Some("build.gradle" | "build.gradle.kts")) {
                let (selected, ambiguous) = dir.ancestors().find_map(|ancestor| {
                    let mut entries = paths.iter().copied().filter(|text| {
                        let path = Path::new(text);
                        path.parent() == Some(ancestor) && matches!(path.file_name().and_then(|name| name.to_str()),
                            Some("settings.gradle" | "settings.gradle.kts"))
                    });
                    Some((entries.next()?, entries.next().is_some()))
                }).ok_or("No captured Gradle settings file owns the selected test package")?;
                if ambiguous {
                    return Err("Constructed Gradle settings are ambiguous".into());
                }
                captured_test_input_hash(state, selected)?;
            }
            return Ok((path.to_owned(), captured_test_input_hash(state, path)?));
        }
        dir = dir.parent().ok_or_else(|| format!("The constructed test has no admitted {name}"))?;
    }
}

pub(crate) fn captured_test_input_hash(
    state: &hick_lsp::document::HickDocumentState,
    path: &str,
) -> Result<String, String> {
    Ok(source_tests::digest(&captured_test_input(state, path)?))
}

fn captured_test_input<'a>(
    state: &'a hick_lsp::document::HickDocumentState,
    path: &str,
) -> Result<std::borrow::Cow<'a, [u8]>, String> {
    let bytes = if let Some(tree) = &state.selected_project {
        let file = tree.get(path).ok_or("Constructed test input disappeared")?;
        if file.kind != hick_lang::EntryKind::File {
            return Err("Constructed test input is not an ordinary file".into());
        }
        std::borrow::Cow::Borrowed(file.bytes.as_ref())
    } else {
        let source = state.virtual_files.iter().find(|file| file.path == path)
            .ok_or("Constructed test input disappeared")?;
        std::borrow::Cow::Owned(source.written_content().into_bytes())
    };
    if bytes.len() > 1_048_576 {
        return Err("Constructed test input exceeds the debug preparation budget".into());
    }
    Ok(bytes)
}

pub(super) fn saved_test_manifest(
    root: &Path,
    path: &Path,
    drafts: &BTreeMap<String, String>,
) -> ApiResult<(String, String)> {
    let relative = path.strip_prefix(root).ok().and_then(Path::to_str)
        .ok_or_else(|| ApiError::unprocessable("Test project manifest escaped its workspace"))?
        .replace('\\', "/");
    let metadata = std::fs::symlink_metadata(path)
        .map_err(|error| ApiError::unprocessable(error.to_string()))?;
    if !metadata.is_file() || metadata.len() > 1_048_576 {
        return Err(ApiError::unprocessable("Test project manifest must be a bounded ordinary file"));
    }
    let bytes = std::fs::read(path).map_err(|error| ApiError::unprocessable(error.to_string()))?;
    if bytes.len() > 1_048_576 || drafts.get(&relative).is_some_and(|draft| draft.as_bytes() != bytes) {
        return Err(ApiError::unprocessable("Save the bounded test project manifest before running the test"));
    }
    Ok((relative, source_tests::digest(&bytes)))
}

/// Read compiler facts and saved authors again; a previous plan grants no execution.
pub(crate) fn admit(root: &Path, request: &RunRequest) -> ApiResult<Admission> {
    if request.version != 1 {
        return Err(ApiError::conflict(
            "Unsupported source-test protocol. Update the app and engine together.",
        ));
    }
    let root = root
        .canonicalize()
        .map_err(|error| ApiError::unprocessable(format!("Workspace unavailable: {error}")))?;
    let mut scan = source_tests::scan_with_sources(&root, &request.analysis, None)
        .map_err(ApiError::unprocessable)?;
    let (candidate, filter) = source_tests::select_saved_candidate(&scan, request)?;
    let candidate = candidate.clone();
    let checked_sources = source_tests::check_saved_sources(&root, &scan.source_hashes)?;
    // The editor binds the receipt to the inspected contributors. Provider
    // build inputs have a separate engine preflight and never widen that receipt.
    let mut runtime_sources = checked_sources.clone();
    let source_uri = crate::launch_profiles::inventory::workspace_source_uri(&scan.input_path)
        .map_err(ApiError::bad_request)?;
    let constructed_manifest = if matches!(candidate.language.as_str(), "rust" | "go" | "java" | "kotlin" | "ruby")
        || hick_plugins::dotnet_project_extension(&candidate.language).is_some()
    {
        scan.debug_state.as_ref().map(|(state, entry)| {
            constructed_test_manifest(&root, &candidate.target.path, state, entry, &candidate.language)
        })
    } else { None };
    let preview_manifest = constructed_manifest.as_ref().and_then(|value| value.as_ref().ok())
        .zip(scan.debug_state.as_ref())
        .map(|((path, _), (_, entry))| entry.parent().unwrap_or(&root).join(path));
    let provider = if let Some(Err(reason)) = &constructed_manifest {
        Err(reason.clone())
    } else {
        hick_plugins::testing::test_debug_command_with_manifest(
            &root, &root.join(&candidate.target.path), &filter, &candidate.language,
            preview_manifest.as_deref(),
        )
    };
    let mut runtime_manifest = constructed_manifest.as_ref()
        .and_then(|result| result.as_ref().ok()).cloned();
    if scan.debug_state.is_some() && provider.as_ref().is_ok_and(|plan| {
        matches!(plan.preparation, Some(hick_plugins::testing::TestDebugPreparation::NodeTestPackage { .. }))
    }) {
        return Err(ApiError::unprocessable("This test debugger currently requires a saved physical project"));
    }
    if constructed_manifest.is_none() && let Ok(plan) = &provider {
        use hick_plugins::testing::{JvmTestDriver, TestDebugPreparation};
        let manifest = match &plan.preparation {
            Some(TestDebugPreparation::RustCargo { .. }) => Some((plan.cwd.join("Cargo.toml"), true)),
            Some(TestDebugPreparation::GoPackage { manifest, .. }) => Some((manifest.clone(), true)),
            Some(TestDebugPreparation::NodeTestPackage { manifest, .. }) => Some((manifest.clone(), true)),
            Some(TestDebugPreparation::RubyMinitest { gemfile: Some(gemfile), .. }) => {
                let lock = gemfile.with_file_name("Gemfile.lock");
                let (relative, hash) = saved_test_manifest(&root, &lock, &request.analysis.sources)?;
                runtime_sources.insert(relative, hash);
                Some((gemfile.clone(), false))
            }
            Some(TestDebugPreparation::RubyMinitest { gemfile: None, .. }) => None,
            Some(TestDebugPreparation::DotnetVSTest { project }) => Some((project.clone(), false)),
            Some(TestDebugPreparation::Jvm { driver: JvmTestDriver::Maven { pom, wrapper_inputs }, .. }) => {
                for path in wrapper_inputs.iter().flatten() {
                    let (relative, hash) = saved_test_manifest(&root, path, &request.analysis.sources)?;
                    runtime_sources.insert(relative, hash);
                }
                Some((pom.clone(), true))
            }
            Some(TestDebugPreparation::Jvm { driver: JvmTestDriver::Gradle { settings, script, .. }, .. }) => {
                for path in [settings, script] {
                    let (relative, hash) = saved_test_manifest(&root, path, &request.analysis.sources)?;
                    runtime_sources.insert(relative, hash);
                }
                None
            }
            None => None,
        };
        if let Some((path, rust)) = manifest {
            let descriptor = saved_test_manifest(&root, &path, &request.analysis.sources)?;
            if rust {
                runtime_manifest = Some(descriptor);
            } else {
                runtime_sources.insert(descriptor.0, descriptor.1);
            }
        }
    }
    // Planning reads the declarations without executing MSBuild. Bind the
    // user's follow-up selection to those exact saved or captured project bytes.
    let mut framework_choices = None;
    let mut target_framework = None;
    if let Ok(plan) = &provider
        && let Some(hick_plugins::testing::TestDebugPreparation::DotnetVSTest { project }) = &plan.preparation
    {
        let (bytes, hash) = if let Some((state, _)) = &scan.debug_state {
            let (path, hash) = runtime_manifest.as_ref()
                .ok_or_else(|| ApiError::unprocessable("Missing captured VSTest project"))?;
            (captured_test_input(state, path).map_err(ApiError::unprocessable)?, hash.clone())
        } else {
            let (path, hash) = saved_test_manifest(&root, project, &request.analysis.sources)?;
            let bytes = std::fs::read(project).map_err(|error| ApiError::unprocessable(error.to_string()))?;
            if source_tests::digest(&bytes) != hash {
                return Err(ApiError::conflict("The test project changed while reading its frameworks"));
            }
            if runtime_sources.get(&path) != Some(&hash) {
                return Err(ApiError::conflict("The test project changed during admission"));
            }
            (std::borrow::Cow::Owned(bytes), hash)
        };
        let text = std::str::from_utf8(&bytes)
            .map_err(|_| ApiError::unprocessable("The VSTest project must be UTF-8"))?;
        let values = hick_plugins::declared_dotnet_launch_frameworks(text);
        match &request.input {
            source_tests::RunInput::SavedFramework { framework, manifest_hash }
                if manifest_hash == &hash && values.contains(framework) =>
            {
                target_framework = Some(framework.clone());
            }
            source_tests::RunInput::SavedFramework { .. } => {
                return Err(ApiError::conflict("The selected framework or its test project changed. Reopen Test Debug."));
            }
            source_tests::RunInput::Saved {} if values.len() > 1 => {
                framework_choices = Some(FrameworkChoices { values, manifest_hash: hash });
            }
            source_tests::RunInput::Saved {} => {}
        }
    } else if matches!(request.input, source_tests::RunInput::SavedFramework { .. }) {
        return Err(ApiError::unprocessable("This test provider does not accept a target framework"));
    }
    let (available, framework, name, reason) = match provider {
        Ok(value) => (
            framework_choices.is_none(),
            value.framework.to_owned(),
            value.title,
            framework_choices.as_ref().map(|_| "Choose a target framework before debugging this test.".into()),
        ),
        Err(message) => (
            false,
            "unavailable".into(),
            format!("Debug {}", candidate.name),
            Some(message),
        ),
    };
    let binding = Binding {
        version: PROTOCOL,
        workspace_id: scan.workspace_id.clone(),
        input_path: scan.input_path.clone(),
        input_hash: scan.input_hash.clone(),
        analysis_fingerprint: scan.fingerprint.clone(),
        candidate_id: candidate.id.clone(),
        candidate_name: candidate.name.clone(),
        selection: request.selection,
        checked_sources,
        language: candidate.language.clone(),
        framework: framework.clone(),
        target_framework: target_framework.clone(),
    };
    let mut notices = scan.notices;
    notices.push("Saved contributors are checked at admission, not proof of every runtime dependency. Debugger exit is a process outcome, not a collected test verdict.".into());
    let plan = Plan {
        version: 1,
        test_debug_protocol: PROTOCOL,
        available,
        reason,
        workspace_id: binding.workspace_id.clone(),
        input_path: binding.input_path.clone(),
        input_hash: binding.input_hash.clone(),
        analysis_fingerprint: binding.analysis_fingerprint.clone(),
        candidate_id: binding.candidate_id.clone(),
        candidate_name: binding.candidate_name.clone(),
        selection: binding.selection,
        source_uri,
        source_hash: binding.input_hash.clone(),
        language: binding.language.clone(),
        framework,
        target_framework: target_framework.clone(),
        framework_choices,
        name,
        notices,
    };
    let launch = crate::test_debug_sessions::TestLaunch {
        workspace_id:scan.workspace_id.clone(),
        runtime_manifest,
        target_framework,
        target_line:candidate.target.line,
        target_character:candidate.target.character,
        target_hash:candidate.target.hash.clone(),
        open_sources:request.analysis.sources.clone(),
        workspace: root.clone(),
        input: root.join(&scan.input_path),
        input_source: request.analysis.source.clone(),
        expected_sources: runtime_sources,
        source_texts: scan.source_texts,
        construction: scan.debug_state.take(),
        target: candidate.target.path,
        language: candidate.language,
        filter,
    };
    Ok(Admission {
        plan,
        binding,
        launch,
    })
}
pub async fn plan(
    State(state): State<LocalState>,
    Json(request): Json<RunRequest>,
) -> ApiResult<Json<Plan>> {
    let root = state.index.root().to_path_buf();
    tokio::task::spawn_blocking(move || admit(&root, &request).map(|value| Json(value.plan)))
        .await
        .map_err(|error| {
            ApiError::internal(format!(
                "Test debug analysis failed: {error}. Refresh the source tests."
            ))
        })?
}
#[cfg(test)]
mod tests {
    use super::*;
    fn request(root: &Path, path: &str, text: &str, selection: Selection) -> RunRequest {
        std::fs::write(root.join(path), text).unwrap();
        let analysis = source_tests::Request {
            path: path.into(),
            source: text.into(),
            project_entry: None,
            sources: BTreeMap::new(),
            capture: false,
        };
        let scan = source_tests::scan(root, &analysis).unwrap();
        RunRequest {
            version: 1,
            input: source_tests::RunInput::Saved {},
            analysis,
            fingerprint: scan.fingerprint,
            candidate_id: scan.candidates[0].id.clone(),
            selection,
        }
    }
    #[test]
    #[cfg(unix)]
    fn vstest_framework_choice_is_bound_to_the_saved_project() {
        let dir = tempfile::tempdir().unwrap();
        let root = dir.path().canonicalize().unwrap();
        let manifest = root.join("Tests.csproj");
        let project = "<Project><PropertyGroup><TargetFrameworks>net8.0;net10.0</TargetFrameworks></PropertyGroup></Project>";
        std::fs::write(&manifest, project).unwrap();
        let mut intent = request(&root, "Tests.cs", "using Xunit; class Tests { [Fact] public void Selected() {} }", Selection::NameFilter {});
        let first = admit(&root, &intent).unwrap();
        assert!(!first.plan.available);
        let choices = first.plan.framework_choices.unwrap();
        assert_eq!(choices.values, ["net8.0", "net10.0"]);
        intent.input = source_tests::RunInput::SavedFramework { framework: "net10.0".into(), manifest_hash: choices.manifest_hash };
        let chosen = admit(&root, &intent).unwrap();
        assert!(chosen.plan.available);
        assert_eq!(chosen.binding.target_framework.as_deref(), Some("net10.0"));
        assert_eq!(chosen.launch.target_framework.as_deref(), Some("net10.0"));
        std::fs::write(&manifest, format!("{project}\n")).unwrap();
        assert!(admit(&root, &intent).is_err());
    }
    #[test]
    #[cfg(unix)]
    fn vstest_framework_choice_reads_the_authored_manifest_without_materializing() {
        let dir = tempfile::tempdir().unwrap();
        let text = r#"<h:doc xmlns:h="http://www.hickorydocs.com/1.0">
<h:file path="Tests.csproj">
<Project><PropertyGroup><TargetFrameworks>net8.0;net10.0</TargetFrameworks></PropertyGroup></Project>
</h:file>
<h:file path="Tests.cs">
using Xunit;
class Tests { [Fact] public void Selected() {} }
</h:file>
</h:doc>
"#;
        let mut intent = request(dir.path(), "Tests.md", text, Selection::NameFilter {});
        let first = admit(dir.path(), &intent).unwrap();
        assert!(!first.plan.available);
        let choices = first.plan.framework_choices.unwrap();
        intent.input = source_tests::RunInput::SavedFramework { framework: "net10.0".into(), manifest_hash: choices.manifest_hash };
        let chosen = admit(dir.path(), &intent).unwrap();
        assert!(chosen.plan.available);
        assert_eq!(chosen.launch.target_framework.as_deref(), Some("net10.0"));
        assert_eq!(std::fs::read_dir(dir.path()).unwrap().count(), 1);
    }
    #[test]
    fn dedicated_wire_refuses_ordinary_profile_fields_before_effects() {
        let value = serde_json::json!({"op":"start_test","doc":"hick:///test.py","request_id":"test-wire","source_hash":"a".repeat(64),"source_test":{"version":1,"input":{"kind":"saved"},"analysis":{"path":"test.py","source":"def test_x(): pass\n"},"fingerprint":"unexecuted","candidate_id":"unexecuted","selection":{"kind":"name_filter"}}});
        assert!(matches!(
            serde_json::from_value::<crate::serve::debug_bridge::Request>(value.clone()).unwrap(),
            crate::serve::debug_bridge::Request::StartTest(_)
        ));
        for name in ["program", "project", "profile"] {
            let mut combined = value.clone();
            combined[name] = serde_json::Value::Null;
            assert!(
                serde_json::from_value::<crate::serve::debug_bridge::Request>(combined).is_err(),
                "{name}"
            );
        }
    }
    #[test]
    fn plain_plan_preserves_literal_source_and_qualified_family_without_effects() {
        let directory = tempfile::tempdir().unwrap();
        let path = "test %2F λ?#.py";
        let request = request(
            directory.path(),
            path,
            "class TestChoice:\n    def test_selected(self):\n        value=41\n        assert value==41\n",
            Selection::NameFilter {},
        );
        let admitted = admit(directory.path(), &request).unwrap();
        assert!(admitted.plan.available);
        assert_eq!(admitted.launch.filter, "TestChoice::test_selected");
        assert_eq!(
            admitted.plan.source_uri,
            "hick:///test%20%252F%20%CE%BB%3F%23.py"
        );
        assert_eq!(admitted.plan.input_hash, admitted.plan.source_hash);
        assert_eq!(admitted.binding.checked_sources.len(), 1);
        assert_eq!(
            std::fs::read_dir(directory.path()).unwrap().count(),
            1,
            "Planning must not materialize or run a process"
        );
    }
    #[test]
    fn changed_saved_source_and_stale_candidate_never_prepare_a_launch() {
        let directory = tempfile::tempdir().unwrap();
        let mut request = request(
            directory.path(),
            "test.py",
            "def test_selected(): pass\n",
            Selection::NameFilter {},
        );
        std::fs::write(
            directory.path().join("test.py"),
            "def test_changed(): pass\n",
        )
        .unwrap();
        assert!(admit(directory.path(), &request).is_err());
        std::fs::write(directory.path().join("test.py"), &request.analysis.source).unwrap();
        request.candidate_id = "unobserved".into();
        assert!(admit(directory.path(), &request).is_err());
    }
    // A project file is an engine build input, not an additional source
    // contributor in the exact receipt the frontend must adopt.
    #[cfg(unix)]
    #[test]
    fn csharp_project_is_rechecked_without_widening_the_editor_receipt() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = root.join("Tests.csproj");
        std::fs::write(&manifest, "<Project />").unwrap();
        let request = request(&root, "Tests.cs", "class Tests {\n    [global::Xunit.FactAttribute]\n    public void Selected() {}\n}\n",
            Selection::NameFilter {});
        let admitted = admit(&root, &request).unwrap();
        assert!(admitted.plan.available, "{:?}", admitted.plan.reason);
        assert_eq!(admitted.binding.checked_sources.keys().map(String::as_str).collect::<Vec<_>>(),
            ["Tests.cs"]);
        assert!(admitted.launch.expected_sources.contains_key("Tests.csproj"));
        std::fs::write(&manifest, "<Project Sdk=\"changed\" />").unwrap();
        assert!(source_tests::check_saved_sources(&root, &admitted.launch.expected_sources).is_err());
    }

    #[test]
    fn missing_provider_is_an_explicit_plan_not_an_ordinary_debug_fallback() {
        let directory = tempfile::tempdir().unwrap();
        let request = request(
            directory.path(),
            "test.js",
            "test('test_selected',()=>{});\n",
            Selection::ContainingScope {},
        );
        let admitted = admit(directory.path(), &request).unwrap();
        assert!(!admitted.plan.available);
        assert!(
            admitted
                .plan
                .reason
                .as_ref()
                .unwrap()
                .contains("does not supply")
        );
        assert_eq!(std::fs::read_dir(directory.path()).unwrap().count(), 1);
    }
    #[cfg(unix)]
    #[tokio::test(flavor = "multi_thread")]
    #[ignore = "requires debugpy and pytest in HICKORY_THREAD_TEST_VENV or target/thread-debug-env"]
    async fn actual_pytest_selection_preserves_authored_input_and_excludes_sibling_through_completion()
     {
        use serde_json::{Value, json};
        use std::sync::Arc;
        async fn ask(
            registry: &Arc<crate::debug_sessions::Registry>,
            root: &Path,
            value: Value,
        ) -> Vec<Value> {
            super::super::debug_bridge::handle(
                registry,
                root,
                serde_json::from_value(value).unwrap(),
            )
            .await
            .into_iter()
            .map(|value| serde_json::to_value(value).unwrap())
            .collect()
        }
        fn event<'a>(rows: &'a [Value], kind: &str) -> &'a Value {
            rows.iter()
                .find(|row| row["event"] == kind)
                .unwrap_or_else(|| panic!("Missing {kind}: {rows:?}"))
        }
        for authored in [false, true] {
            let directory = tempfile::tempdir().unwrap();
            let root = directory.path().canonicalize().unwrap();
            std::fs::create_dir(root.join(".git")).unwrap();
            // An explicit project declaration owns interpreter selection; a loose
            // .venv directory alone does not grant project-environment authority.
            std::fs::write(root.join("pyproject.toml"), "[tool.uv]\n").unwrap();
            let venv = std::env::var_os("HICKORY_THREAD_TEST_VENV")
                .map(std::path::PathBuf::from)
                .unwrap_or_else(|| {
                    Path::new(env!("CARGO_MANIFEST_DIR")).join("../../target/thread-debug-env")
                });
            std::os::unix::fs::symlink(venv.canonicalize().unwrap(), root.join(".venv")).unwrap();
            let sentinel = root.join("sibling-ran.txt");
            let code = format!(
                "from pathlib import Path\nclass TestChoice:\n    def test_selected(self):\n        selected_value = 41\n        selected_value += 0  # source-test-breakpoint\n        assert selected_value == 41\n    def test_sibling(self):\n        Path({:?}).write_text('wrong family')\n",
                sentinel.to_str().unwrap()
            );
            let (path, source) = if authored {
                (
                    "test_doc.md",
                    format!(
                        "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n<h:file path=\"test_choice.py\">\n{code}</h:file>\n</h:doc>\n"
                    ),
                )
            } else {
                ("test_choice.py", code)
            };
            let request = request(&root, path, &source, Selection::NameFilter {});
            let admitted = admit(&root, &request).unwrap();
            assert!(admitted.plan.available);
            let line = source
                .lines()
                .position(|line| line.contains("# source-test-breakpoint"))
                .unwrap();
            let registry = Arc::new(crate::debug_sessions::Registry::with_projects(
                Default::default(),
                root.clone(),
            ));
            let rows=ask(&registry,&root,json!({"op":"start_test","doc":admitted.plan.source_uri,"request_id":"actual-test-start","source_hash":admitted.plan.source_hash,"source_test":request,"breakpoints":[{"line":line}]})).await;
            let started = event(&rows, "started");
            let stopped = event(&rows, "stopped");
            let session = started["session"].as_str().unwrap();
            assert_eq!(
                started["source_test"]["candidate_id"],
                admitted.binding.candidate_id
            );
            assert_eq!(
                started["source_test"]["checked_sources"],
                json!(admitted.binding.checked_sources)
            );
            assert_eq!(stopped["line"], line, "{stopped:?}");
            let frame = stopped["frames"][0]["id"].clone();
            let result=ask(&registry,&root,json!({"op":"eval","session":session,"expression":"selected_value","stop":stopped["stop"],"thread":stopped["thread"],"frame":frame,"request_id":"selected-value"})).await;
            assert_eq!(event(&result, "value")["value"], "41");
            let cleared=ask(&registry,&root,json!({"op":"breakpoints","session":session,"breakpoints":[],"source_hash":admitted.plan.source_hash,"request_id":"clear-test-mark"})).await;
            assert!(
                cleared.iter().all(|row| row["event"] != "failed"),
                "{cleared:?}"
            );
            let finished=ask(&registry,&root,json!({"op":"step","session":session,"how":"continue","stop":stopped["stop"],"thread":stopped["thread"],"request_id":"complete-selected-family"})).await;
            assert_eq!(event(&finished, "finished")["exit_code"], 0, "{finished:?}");
            assert!(!sentinel.exists(), "The sibling test was executed");
            assert_eq!(std::fs::read_to_string(root.join(path)).unwrap(), source);
            if authored {
                assert!(
                    !root.join("test_choice.py").exists(),
                    "Authored runtime output leaked into the workspace"
                );
            }
            assert!(registry.get(session).await.is_err());
        }
    }
}
#[cfg(test)]
mod rust_selected_test_live {
    use super::*;
    use serde_json::{Value, json};
    use std::sync::Arc;
    async fn ask(
        registry: &Arc<crate::debug_sessions::Registry>,
        root: &Path,
        request: Value,
    ) -> Vec<Value> {
        crate::serve::debug_bridge::handle(registry, root, serde_json::from_value(request).unwrap())
            .await
            .into_iter()
            .map(|row| serde_json::to_value(row).unwrap())
            .collect()
    }
    fn event<'a>(rows: &'a [Value], kind: &str) -> &'a Value {
        rows.iter()
            .find(|row| row["event"] == kind)
            .unwrap_or_else(|| panic!("Missing {kind}: {rows:?}"))
    }
    fn saved_request(root: &Path, path: &str, text: &str) -> RunRequest {
        std::fs::write(root.join(path), text).unwrap();
        let analysis = source_tests::Request {
            path: path.into(),
            source: text.into(),
            project_entry: None,
            sources: BTreeMap::new(),
            capture: false,
        };
        let scan = source_tests::scan(root, &analysis).unwrap();
        let candidate = scan
            .candidates
            .iter()
            .find(|c| c.name == "test_selected")
            .unwrap();
        RunRequest {
            version: 1,
            input: source_tests::RunInput::Saved {},
            analysis,
            fingerprint: scan.fingerprint,
            candidate_id: candidate.id.clone(),
            selection: Selection::NameFilter {},
        }
    }
    #[test]
    fn constructed_rust_plan_reads_the_compiler_manifest_without_materializing_it() {
        let dir = tempfile::tempdir().unwrap();
        let text = "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n<h:file path=\"Cargo.toml\">\n[package]\nname=\"owned\"\nversion=\"0.1.0\"\n</h:file>\n<h:file path=\"src/lib.rs\">\n#[test]fn test_selected(){}\n</h:file>\n</h:doc>\n";
        let request = saved_request(dir.path(), "cases.md", text);
        let value = admit(dir.path(), &request).unwrap();
        assert!(value.plan.available, "{:?}", value.plan.reason);
        assert_eq!(value.launch.runtime_manifest.as_ref().unwrap().0, "Cargo.toml");
        assert!(!dir.path().join("Cargo.toml").exists());
        assert!(!dir.path().join("src/lib.rs").exists());
        assert_eq!(std::fs::read_dir(dir.path()).unwrap().count(), 1);
    }
    #[test]
    fn constructed_rust_missing_manifest_stays_unavailable_without_output() {
        let dir = tempfile::tempdir().unwrap();
        let text = "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n<h:file path=\"src/lib.rs\">\n#[test]fn test_selected(){}\n</h:file>\n</h:doc>\n";
        let request = saved_request(dir.path(), "cases.md", text);
        let value = admit(dir.path(), &request).unwrap();
        assert!(!value.plan.available);
        assert!(
            value
                .plan
                .reason
                .unwrap()
                .contains("no admitted Cargo.toml")
        );
        assert_eq!(std::fs::read_dir(dir.path()).unwrap().count(), 1);
    }
    #[cfg(unix)]
    #[tokio::test(flavor = "multi_thread")]
    #[ignore = "requires installed Cargo and LLDB DAP; owned physical and compiler-author fixture"]
    async fn genuine_rust_selected_test_uses_exact_cargo_harness_and_preserves_authored_sources() {
        for authored in [false, true] {
            let directory = tempfile::tempdir().unwrap();
            let root = directory.path().canonicalize().unwrap();
            std::fs::create_dir(root.join(".git")).unwrap();
            let sibling = root.join("sibling-ran");
            let code = format!(
                "#[cfg(test)]\nmod cases {{\n #[test]\n fn test_selected() {{\n  let selected_value=41;\n  assert_eq!(selected_value,41); // owned-rust-stop\n }}\n #[test]\n fn test_sibling() {{std::fs::write({:?},b\"wrong\").unwrap();}}\n}}\n",
                sibling.to_str().unwrap()
            );
            let manifest = "[workspace]\n[package]\nname=\"owned-selected-debug\"\nversion=\"0.1.0\"\nedition=\"2024\"\n";
            let (path, text) = if authored {
                (
                    "tests.md",
                    format!(
                        "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n<h:file path=\"Cargo.toml\">\n{manifest}</h:file>\n<h:file path=\"src/lib.rs\">\n{code}</h:file>\n</h:doc>\n"
                    ),
                )
            } else {
                std::fs::write(root.join("Cargo.toml"), manifest).unwrap();
                std::fs::create_dir(root.join("src")).unwrap();
                ("src/lib.rs", code)
            };
            let request = saved_request(&root, path, &text);
            let admitted = admit(&root, &request).unwrap();
            assert!(admitted.plan.available, "{:?}", admitted.plan.reason);
            assert_eq!(admitted.plan.framework, "libtest");
            let line = text
                .lines()
                .position(|line| line.contains("owned-rust-stop"))
                .unwrap();
            let registry = Arc::new(crate::debug_sessions::Registry::with_projects(
                Default::default(),
                root.clone(),
            ));
            let rows=ask(&registry,&root,json!({"op":"start_test","doc":admitted.plan.source_uri,"source_hash":admitted.plan.source_hash,"request_id":"rust-selected","source_test":request,"breakpoints":[{"line":line}]})).await;
            let started = event(&rows, "started");
            let stopped = event(&rows, "stopped");
            assert_eq!(stopped["line"], line);
            let session = started["session"].as_str().unwrap();
            assert_eq!(
                started["source_test"]["candidate_id"],
                admitted.binding.candidate_id
            );
            assert!(!sibling.exists());
            let cleared=ask(&registry,&root,json!({"op":"breakpoints","session":session,"source_hash":admitted.plan.source_hash,"request_id":"clear-rust-mark","breakpoints":[]})).await;
            assert!(
                cleared.iter().all(|row| row["event"] != "failed"),
                "{cleared:?}"
            );
            let done=ask(&registry,&root,json!({"op":"step","session":session,"how":"continue","stop":stopped["stop"],"thread":stopped["thread"],"request_id":"finish-rust-selected"})).await;
            assert_eq!(event(&done, "finished")["exit_code"], 0);
            assert!(!sibling.exists());
            assert_eq!(std::fs::read_to_string(root.join(path)).unwrap(), text);
            if authored {
                assert!(!root.join("Cargo.toml").exists());
                assert!(!root.join("src/lib.rs").exists())
            }
            assert!(registry.get(session).await.is_err());
        }
    }
    #[cfg(unix)]
    #[tokio::test(flavor = "multi_thread")]
    #[ignore = "requires installed Cargo and LLDB DAP; exact ordinary external module and cfg-disabled sibling fixtures"]
    async fn genuine_rust_external_module_and_disabled_sibling_have_proven_source_owners() {
        for disabled in [false, true] {
            let directory = tempfile::tempdir().unwrap();
            let root = directory.path().canonicalize().unwrap();
            std::fs::create_dir(root.join(".git")).unwrap();
            std::fs::create_dir(root.join("src")).unwrap();
            std::fs::write(root.join("Cargo.toml"),"[workspace]\n[package]\nname='owned-source-proof'\nversion='0.1.0'\nedition='2024'\n").unwrap();
            let sentinel = root.join("wrong-sibling-ran");
            let code = "#[test]\nfn test_selected(){\n let selected_value=41;\n assert_eq!(selected_value,41); // owned-external-stop\n}\n";
            let declarations = if disabled {
                "#[cfg(any())]mod selected;\nmod sibling;\n"
            } else {
                "mod selected;\nmod sibling;\n"
            };
            std::fs::write(root.join("src/lib.rs"), declarations).unwrap();
            std::fs::write(
                root.join("src/sibling.rs"),
                format!(
                    "#[test]fn test_selected(){{std::fs::write({:?},b\"wrong\").unwrap();}}\n",
                    sentinel.to_str().unwrap()
                ),
            )
            .unwrap();
            let request = saved_request(&root, "src/selected.rs", code);
            let admitted = admit(&root, &request).unwrap();
            let registry = Arc::new(crate::debug_sessions::Registry::with_projects(
                Default::default(),
                root.clone(),
            ));
            let line = code
                .lines()
                .position(|line| line.contains("owned-external-stop"))
                .unwrap();
            let rows=ask(&registry,&root,json!({"op":"start_test","doc":admitted.plan.source_uri,"source_hash":admitted.plan.source_hash,"request_id":"rust-source-proof","source_test":request,"breakpoints":[{"line":line}]})).await;
            if disabled {
                assert!(!rows.iter().any(|r| r["event"] == "started"), "{rows:?}");
                assert!(rows.iter().any(|r| r["event"] == "failed"), "{rows:?}");
                assert!(
                    serde_json::to_string(&rows)
                        .unwrap()
                        .contains("no proven active module/target identity"),
                    "{rows:?}"
                );
            } else {
                let started = event(&rows, "started");
                let stopped = event(&rows, "stopped");
                assert_eq!(stopped["line"], line);
                let session = started["session"].as_str().unwrap();
                let cleared=ask(&registry,&root,json!({"op":"breakpoints","session":session,"source_hash":admitted.plan.source_hash,"request_id":"clear-external-mark","breakpoints":[]})).await;
                assert!(cleared.iter().all(|r| r["event"] != "failed"));
                let done=ask(&registry,&root,json!({"op":"step","session":session,"how":"continue","stop":stopped["stop"],"thread":stopped["thread"],"request_id":"finish-external"})).await;
                assert_eq!(event(&done, "finished")["exit_code"], 0);
            }
            assert!(!sentinel.exists());
            assert_eq!(
                std::fs::read_to_string(root.join("src/selected.rs")).unwrap(),
                code
            );
        }
    }
}
