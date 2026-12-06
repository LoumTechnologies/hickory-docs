<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/cpp.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-8814eebf8c0c"></a>
## `crates/hick-plugins/src/languages/cpp.rs`

<a id="f-8814eebf8c0c-PLUGIN"></a>
### `PLUGIN`

C and C++ builds can run a workflow declared in the selected CMake presets
file. Build offers workflows containing configure and build steps, and uses
the first eligible workflow when no choice is selected. Let CMake resolve
the named presets so terminal output follows the project's configured tools.
Test exposes workflows that finish with a declared test step. The saved
workflow can build first, and CMake runs CTest in the build tree selected by
the configure preset. Keep Test choices separate because selecting a Build
or Pack workflow would execute a different set of steps.
Absolute compiler paths let Problems associate diagnostics with workspace
files even when the compiler's working directory is the build tree. When
Clang emits explicit byte ranges, use the unique range containing its
caret. Other ranges can describe surrounding operands and remain context.
The engine verifies the byte offsets before selecting a source span.
GCC's opt-in SARIF reports carry absolute source locations and a column
convention. Decode complete reports amid CMake's terminal output. The
shared engine verifies their coordinates in the saved source before reveal.

Analyze offers workflows whose configure preset directly sets C or C++
clang-tidy or includes GCC’s `-fanalyzer` in the C compiler flags. Read only
literal flags from the saved preset. A later `-fno-analyzer` cancels an
earlier flag. The picker stays independent of Build, Test and Pack. CMake
runs the workflow with its configured compiler, generator and output
directory, and Problems links findings to their saved source.

<storycode:copy id="f-8814eebf8c0c-PLUGIN">
use super::{dap, lsp};
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "cpp",
    languages: &["cpp"],
    interfaces: &[
        Interface::Structure {
            languages: &["cpp"],
            language: |_| "cpp",
            grammar: |_| Some(tree_sitter_cpp::LANGUAGE.into()),
        },
        Interface::ProjectMembers {
            edit: None,
            extensions: &[],
            matches_name: |name| matches!(name, "CMakePresets.json" | "CMakeUserPresets.json"),
            read: |_, _, _| Ok(vec!["CMakeLists.txt".into()]),
            build: Some(ProjectMembershipBuild {
                build_available: Some(|source| cmake_build_configurations("json", source)
                    .is_ok_and(|choices| !choices.is_empty())),
                requires_members: |_| true,
                configurations: |_, _, source| cmake_build_configurations("json", source),
                command: Some(cmake_project_build),
                rebuild: None,
                clean: None,
                additional_commands: &[AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Pack,
                    configurations: Some(|_, _, source| cmake_pack_configurations("json", source)),
                    available: |source| cmake_pack_configurations("json", source).is_ok_and(|choices| !choices.is_empty()),
                    command: cmake_project_pack,
                }, AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Test,
                    configurations: Some(|_, _, source| cmake_test_configurations("json", source)),
                    available: |source| cmake_test_configurations("json", source).is_ok_and(|choices| !choices.is_empty()),
                    command: cmake_project_test,
                }, AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Analyze,
                    configurations: Some(|_, _, source| cmake_analyze_configurations("json", source)),
                    available: |source| cmake_analyze_configurations("json", source).is_ok_and(|choices| !choices.is_empty()),
                    command: cmake_project_analyze,
                }],
                diagnostics: cmake_build_diagnostics,
                source_extensions: &["c", "C", "cc", "cpp", "cxx", "h", "hh", "hpp", "hxx", "inl", "ixx", "cppm"],
            }),
        },
        Interface::Build {
            recipe: crate::build::Build::Compile {
                compilers: &["c++", "g++", "clang++"],
                flags: &["-g", "-O0"],
            },
        },
        Interface::Syntax {
            file_names: &[],
            extensions: &[
                ("cpp", "cpp", crate::routing::Highlight::Editor),
                ("cc", "cpp", crate::routing::Highlight::Editor),
                ("cxx", "cpp", crate::routing::Highlight::Editor),
                ("h", "cpp", crate::routing::Highlight::Editor),
                ("hpp", "cpp", crate::routing::Highlight::Editor),
            ],
        },
        Interface::Lsp {
            candidates: lsp::C_C,
            project_dirs: &[],
            installer: None,
        },
        Interface::Dap {
            candidates: dap::C_NATIVE,
            project_dirs: &[],
            installer: None,
        },
    ],
};

#[derive(serde::Deserialize)]
struct CMakePresets {
    version: u32,
    #[serde(rename = "workflowPresets", default)]
    workflows: Vec<CMakeWorkflow>,
    #[serde(rename = "configurePresets", default)]
    configure: Vec<CMakeConfigurePreset>,
}

#[derive(serde::Deserialize)]
#[serde(rename_all = "camelCase")]
struct CMakeConfigurePreset {
    name: String,
    #[serde(default)]
    hidden: bool,
    #[serde(default)]
    cache_variables: serde_json::Value,
}

#[derive(serde::Deserialize)]
struct CMakeWorkflow {
    name: String,
    steps: Vec<CMakeWorkflowStep>,
}

#[derive(serde::Deserialize)]
struct CMakeWorkflowStep {
    #[serde(rename = "type")]
    kind: String,
    #[serde(default)]
    name: String,
}

fn cmake_build_configurations(_: &str, source: &str) -> anyhow::Result<Vec<ProjectBuildConfiguration>> {
    cmake_workflow_configurations(source, ProjectBuildOperation::Build)
}

fn cmake_pack_configurations(_: &str, source: &str) -> anyhow::Result<Vec<ProjectBuildConfiguration>> {
    cmake_workflow_configurations(source, ProjectBuildOperation::Pack)
}

fn cmake_test_configurations(_: &str, source: &str) -> anyhow::Result<Vec<ProjectBuildConfiguration>> {
    cmake_workflow_configurations(source, ProjectBuildOperation::Test)
}

fn cmake_analyze_configurations(_: &str, source: &str) -> anyhow::Result<Vec<ProjectBuildConfiguration>> {
    cmake_workflow_configurations(source, ProjectBuildOperation::Analyze)
}

fn cmake_cache_string<'a>(preset: &'a CMakeConfigurePreset, key: &str) -> Option<&'a str> {
    let value = &preset.cache_variables[key];
    value.as_str().or_else(|| value.get("value").and_then(serde_json::Value::as_str))
}

fn cmake_configures_analysis(preset: &CMakeConfigurePreset) -> bool {
    if preset.hidden { return false; }
    let clang_tidy = ["CMAKE_C_CLANG_TIDY", "CMAKE_CXX_CLANG_TIDY"].into_iter()
        .filter_map(|key| cmake_cache_string(preset, key))
        .any(|command| !command.split(';').next().unwrap_or_default().trim().is_empty());
    clang_tidy || cmake_cache_string(preset, "CMAKE_C_FLAGS").is_some_and(|flags| {
        // Admit literal flags only. A quoted or expanded string can contain
        // an analyzer-looking token inside an unrelated argument.
        !flags.contains(['\'', '"', '\\', '$', ';', '`'])
            && flags.split_ascii_whitespace().rev()
                .find(|flag| matches!(*flag, "-fanalyzer" | "-fno-analyzer")) == Some("-fanalyzer")
    })
}

fn cmake_workflow_configurations(source: &str, operation: ProjectBuildOperation) -> anyhow::Result<Vec<ProjectBuildConfiguration>> {
    let presets: CMakePresets = serde_json::from_str(source.trim_start_matches('\u{feff}'))?;
    let mut choices = Vec::new();
    anyhow::ensure!(presets.workflows.len() <= 512, "Too many CMake workflow presets");
    let analysis_presets: std::collections::BTreeSet<_> = presets.configure.iter()
        .filter(|preset| cmake_configures_analysis(preset)).map(|preset| preset.name.as_str()).collect();
    let mut names = std::collections::BTreeSet::new();
    for workflow in presets.workflows {
        anyhow::ensure!(names.insert(workflow.name.clone()), "Duplicate CMake workflow preset");
        let [configure, steps @ ..] = workflow.steps.as_slice() else { continue };
        if presets.version < 6 || configure.kind != "configure" || steps.is_empty() { continue; }
        let Some((last, preceding)) = steps.split_last() else { continue };
        let admitted = match operation {
            ProjectBuildOperation::Build | ProjectBuildOperation::Analyze => {
                steps.iter().all(|step| step.kind == "build")
                    && (operation == ProjectBuildOperation::Build || analysis_presets.contains(configure.name.as_str()))
            }
            ProjectBuildOperation::Pack | ProjectBuildOperation::Test => {
                last.kind == if operation == ProjectBuildOperation::Pack { "package" } else { "test" }
                    && preceding.iter().all(|step| matches!(step.kind.as_str(), "build" | "test"))
            }
            _ => false,
        };
        if !admitted { continue; }
        anyhow::ensure!(!workflow.name.is_empty() && !workflow.name.starts_with('-')
            && !workflow.name.chars().any(char::is_control), "Invalid CMake workflow name");
        choices.push(ProjectBuildConfiguration { configuration: workflow.name, platform: "Workflow".into(), framework: None });
    }
    Ok(choices)
}

fn cmake_project_build(
    _: &Path, manifest: &Path, source: &str, selection: Option<&ProjectBuildConfiguration>,
) -> anyhow::Result<ManifestCommand> {
    let configurations = cmake_build_configurations("json", source)?;
    cmake_workflow_command(manifest, selection, &configurations)
}

fn cmake_project_pack(
    _: &Path, manifest: &Path, source: &str, selection: Option<&ProjectBuildConfiguration>,
) -> anyhow::Result<ManifestCommand> {
    let configurations = cmake_pack_configurations("json", source)?;
    cmake_workflow_command(manifest, selection, &configurations)
}

fn cmake_project_test(
    _: &Path, manifest: &Path, source: &str, selection: Option<&ProjectBuildConfiguration>,
) -> anyhow::Result<ManifestCommand> {
    let configurations = cmake_test_configurations("json", source)?;
    cmake_workflow_command(manifest, selection, &configurations)
}

fn cmake_project_analyze(
    _: &Path, manifest: &Path, source: &str, selection: Option<&ProjectBuildConfiguration>,
) -> anyhow::Result<ManifestCommand> {
    let configurations = cmake_analyze_configurations("json", source)?;
    cmake_workflow_command(manifest, selection, &configurations)
}

fn cmake_workflow_command(manifest: &Path, selection: Option<&ProjectBuildConfiguration>,
    choices: &[ProjectBuildConfiguration]) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let choice = selection.or_else(|| choices.first()).context("Declare a saved CMake workflow for this action")?;
    let cwd = manifest.parent().context("Missing CMake project directory")?.to_owned();
    Ok((cwd, ["cmake", "--workflow", "--preset", &choice.configuration].map(str::to_owned).to_vec()).into())
}

fn cmake_build_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    static ANSI: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"\x1b\[[0-?]*[ -/]*[@-~]").unwrap()
    });
    static ROW: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^(.+?):(\d+):(\d+):(?:((?:\{\d+:\d+-\d+:\d+\})+):)? (fatal error|error|warning): *(.*)$").unwrap()
    });
    let mut rows = gcc_sarif_diagnostics(output);
    if rows.len() == 512 { return rows.into_iter().collect(); }
    let cleaned = ANSI.replace_all(output, "");
    let mut lines = cleaned.lines().peekable();
    while let Some(line) = lines.next() {
        let Some(record) = ROW.captures(line.trim()) else { continue };
        // Build tools can run from a different directory within the build tree.
        // Resolve only compiler paths with an explicit absolute address.
        if !Path::new(&record[1]).is_absolute() { continue; }
        let (Ok(line), Ok(column)) = (record[2].parse(), record[3].parse()) else { continue };
        let mut description = record[6].trim().to_owned();
        // At terminal width Clang can put the message and rule on subsequent
        // indented lines. The source excerpt and its caret use a pipe gutter.
        while let Some(next) = lines.peek().and_then(|line| line.strip_prefix("      ")) {
            let text = next.trim();
            let excerpt = text.split_once('|').is_some_and(|(gutter, _)|
                gutter.trim().bytes().all(|byte| byte.is_ascii_digit()));
            if text.is_empty() || excerpt || ROW.is_match(text) { break; }
            if !description.is_empty() { description.push(' '); }
            description.push_str(text);
            lines.next();
        }
        if description.is_empty() { continue; }
        let (message, code) = description.rsplit_once(" [")
            .and_then(|(message, suffix)| suffix.strip_suffix(']').map(|code| (message, code)))
            .filter(|(_, code)| code.contains('-') && code.bytes().all(|byte| byte.is_ascii_alphanumeric() || byte == b'-'))
            .unwrap_or((description.as_str(), ""));
        if line == 0 || column == 0 { continue; }
        let (line, column, column_unit, end) = if let Some(ranges) = record.get(4) {
            let (start, end) = clang_primary_range(ranges.as_str(), (line, column));
            (start.0, start.1, BuildColumnUnit::Utf8Byte, end)
        } else {
            (line, column, BuildColumnUnit::AsciiLine, None)
        };
        rows.insert(BuildDiagnostic {
            path: record[1].into(), line, column, column_unit, end,
            severity: if &record[5] == "warning" { "warning" } else { "error" }.into(),
            code: code.into(), message: message.into(),
        });
        if rows.len() == 512 { break; }
    }
    rows.into_iter().collect()
}

fn gcc_sarif_diagnostics(output: &str) -> std::collections::BTreeSet<BuildDiagnostic> {
    #[derive(serde::Deserialize)]
    struct Log {
        version: String,
        runs: Vec<Run>,
    }

    #[derive(serde::Deserialize)]
    #[serde(rename_all = "camelCase")]
    struct Run {
        column_kind: Option<String>,
        #[serde(default)]
        results: Vec<Finding>,
    }

    #[derive(serde::Deserialize)]
    #[serde(rename_all = "camelCase")]
    struct Finding {
        level: Option<String>,
        rule_id: Option<String>,
        message: Message,
        #[serde(default)]
        locations: Vec<Location>,
    }

    #[derive(serde::Deserialize)]
    struct Message {
        text: Option<String>,
    }

    #[derive(serde::Deserialize)]
    #[serde(rename_all = "camelCase")]
    struct Location {
        physical_location: Option<PhysicalLocation>,
    }

    #[derive(serde::Deserialize)]
    #[serde(rename_all = "camelCase")]
    struct PhysicalLocation {
        artifact_location: Artifact,
        region: Option<Region>,
    }

    #[derive(serde::Deserialize)]
    struct Artifact {
        uri: Option<String>,
    }

    #[derive(serde::Deserialize)]
    #[serde(rename_all = "camelCase")]
    struct Region {
        start_line: u32,
        start_column: Option<u32>,
        end_line: Option<u32>,
        end_column: Option<u32>,
    }

    let mut rows = std::collections::BTreeSet::new();
    let mut offset = 0;
    for line in output.split_inclusive('\n') {
        let candidate = &output[offset..];
        offset += line.len();
        if !line.trim_start().starts_with("{\"$schema\"") || !line.contains("sarif-schema") {
            continue;
        }
        // Read a complete compact or pretty-printed log, stopping before
        // CMake's next terminal line or the next compiler invocation.
        let Some(Ok(log)) = serde_json::Deserializer::from_str(candidate).into_iter::<Log>().next()
            else { continue };
        if log.version != "2.1.0" { continue; }
        for run in log.runs {
            let column_unit = match run.column_kind.as_deref() {
                None | Some("utf16CodeUnits") => BuildColumnUnit::Utf16,
                Some("unicodeCodePoints") => BuildColumnUnit::UnicodeScalar,
                _ => continue,
            };
            for finding in run.results {
                let severity = match finding.level.as_deref() {
                    Some("error") => "error",
                    None | Some("warning") => "warning",
                    Some("note") => "info",
                    _ => continue,
                };
                let Some(message) = finding.message.text else { continue };
                let code = finding.rule_id.unwrap_or_default();
                for location in finding.locations.into_iter().filter_map(|row| row.physical_location) {
                    let Some(region) = location.region else { continue };
                    let Some(path) = location.artifact_location.uri.as_deref().and_then(sarif_source_path)
                        else { continue };
                    let column = region.start_column.unwrap_or(1);
                    if region.start_line == 0 || column == 0 { continue; }
                    let end = region.start_column.zip(region.end_column).map(|(_, column)| {
                        BuildDiagnosticEnd::Position { line: region.end_line.unwrap_or(region.start_line), column }
                    });
                    rows.insert(BuildDiagnostic {
                        path, line: region.start_line, column, column_unit, end,
                        severity: severity.into(), code: code.clone(), message: message.clone(),
                    });
                    if rows.len() == 512 { return rows; }
                }
            }
        }
    }
    rows
}

fn sarif_source_path(path: &str) -> Option<String> {
    if Path::new(path).is_absolute() { return Some(path.to_owned()); }
    let uri = url::Url::parse(path).ok()?;
    if uri.scheme() != "file" || uri.query().is_some() || uri.fragment().is_some()
        || uri.host_str().is_some_and(|host| host != "localhost") {
        return None;
    }
    uri.to_file_path().ok()?.into_os_string().into_string().ok()
}

fn clang_primary_range(ranges: &str, caret: (u32, u32)) -> ((u32, u32), Option<BuildDiagnosticEnd>) {
    static RANGE: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"\{(\d+):(\d+)-(\d+):(\d+)\}").expect("valid Clang range")
    });
    let mut covering = RANGE.captures_iter(ranges).filter_map(|item| {
        let start = (item[1].parse::<u32>().ok()?, item[2].parse::<u32>().ok()?);
        let end = (item[3].parse::<u32>().ok()?, item[4].parse::<u32>().ok()?);
        (start.0 > 0 && start.1 > 0 && end.0 > 0 && end.1 > 0
            && start <= caret && caret < end).then_some((start, end))
    });
    if let Some((start, (line, column))) = covering.next().filter(|_| covering.next().is_none()) {
        (start, Some(BuildDiagnosticEnd::Position { line, column }))
    } else {
        (caret, None)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const PRESETS: &str = r#"{"version":6,"workflowPresets":[
      {"name":"includes tests","steps":[{"type":"configure","name":"debug"},{"type":"build","name":"debug"},{"type":"test","name":"tests"}]},
      {"name":"debug build","steps":[{"type":"configure","name":"debug"},{"type":"build","name":"debug"}]},
      {"name":"release","steps":[{"type":"configure","name":"release"},{"type":"build","name":"release"}]}
    ]}"#;

    #[test]
    fn cmake_project_build_offers_only_build_workflows_and_guards_saved_presets() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("CMakePresets.json");
        std::fs::write(root.join(manifest), PRESETS).unwrap();
        assert!(!has_project_members(Path::new("CMakeLists.txt")));
        assert!(has_project_members(Path::new("CMakeUserPresets.json")));
        let reading = project_membership(&root, manifest).unwrap();
        assert_eq!(reading.members, ["CMakeLists.txt"]);
        assert_eq!(reading.configurations.iter().map(|choice| choice.configuration.as_str()).collect::<Vec<_>>(),
            ["debug build", "release"]);
        assert!(project_members_build(&root, manifest, &reading.manifest_hash, None).is_err());
        std::fs::write(root.join("CMakeLists.txt"), "cmake_minimum_required(VERSION 3.25)\n").unwrap();
        let default = project_members_build(&root, manifest, &reading.manifest_hash, None).unwrap();
        assert_eq!(default.cwd, root);
        assert_eq!(default.argv, ["cmake", "--workflow", "--preset", "debug build"]);
        assert!(!reading.can_rebuild);
        assert!(project_members_build_operation(&root, manifest, &reading.manifest_hash,
            None, ProjectBuildOperation::Rebuild).err().unwrap().to_string().contains("does not offer Rebuild"));
        let release = project_members_build(&root, manifest, &reading.manifest_hash, reading.configurations.get(1)).unwrap();
        assert_eq!(release.argv, ["cmake", "--workflow", "--preset", "release"]);
        std::fs::write(root.join(manifest), format!("{PRESETS}\n")).unwrap();
        assert!(project_members_build(&root, manifest, &reading.manifest_hash, None).is_err());
    }

    #[test]
    fn cmake_tests_can_run_without_a_separate_build_workflow() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("CMakeUserPresets.json");
        let source = r#"{"version":6,"workflowPresets":[
            {"name":"verify","steps":[{"type":"configure","name":"c"},{"type":"build","name":"b"},{"type":"test","name":"t"}]},
            {"name":"smoke","steps":[{"type":"configure","name":"c"},{"type":"test","name":"t"}]},
            {"name":"bundle","steps":[{"type":"configure","name":"c"},{"type":"test","name":"t"},{"type":"package","name":"p"}]},
            {"name":"wrong order","steps":[{"type":"configure","name":"c"},{"type":"package","name":"p"},{"type":"test","name":"t"}]}
        ]}"#;
        std::fs::write(root.join(manifest), source).unwrap();
        std::fs::write(root.join("CMakeLists.txt"), "").unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_test && reading.can_pack && !reading.can_build);
        let choices = reading.test_configurations.as_ref().unwrap();
        assert_eq!(choices.iter().map(|choice| choice.configuration.as_str()).collect::<Vec<_>>(), ["verify", "smoke"]);
        let test = |choice| project_members_build_operation(&root, manifest, &reading.manifest_hash, choice, ProjectBuildOperation::Test);
        assert_eq!(test(None).unwrap().argv, ["cmake", "--workflow", "--preset", "verify"]);
        assert_eq!(test(choices.get(1)).unwrap().argv, ["cmake", "--workflow", "--preset", "smoke"]);
        assert!(test(reading.pack_configurations.as_ref().unwrap().first()).is_err());
        std::fs::write(root.join(manifest), format!("{source}\n")).unwrap();
        assert!(test(choices.first()).is_err());
    }

    #[test]
    fn cmake_pack_keeps_its_choices_separate_from_build() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("CMakePresets.json");
        let source = r#"{"version":6,"workflowPresets":[
            {"name":"compile","steps":[{"type":"configure","name":"c"},{"type":"build","name":"b"}]},
            {"name":"bundle","steps":[{"type":"configure","name":"c"},{"type":"build","name":"b"},{"type":"package","name":"p"}]},
            {"name":"wrong order","steps":[{"type":"configure","name":"c"},{"type":"package","name":"p"},{"type":"build","name":"b"}]}
        ]}"#;
        std::fs::write(root.join(manifest), source).unwrap();
        std::fs::write(root.join("CMakeLists.txt"), "").unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_build && reading.can_pack);
        let choices = reading.pack_configurations.as_ref().unwrap();
        assert_eq!(choices.len(), 1);
        assert_eq!(choices[0].configuration, "bundle");
        let pack = |choice| project_members_build_operation(&root, manifest, &reading.manifest_hash, choice, ProjectBuildOperation::Pack);
        assert_eq!(pack(Some(&choices[0])).unwrap().argv, ["cmake", "--workflow", "--preset", "bundle"]);
        assert!(pack(reading.configurations.first()).is_err());
        assert!(project_members_build(&root, manifest, &reading.manifest_hash, choices.first()).is_err());
        assert!(pack(None).is_ok());

        let mut only_pack: serde_json::Value = serde_json::from_str(source).unwrap();
        only_pack["workflowPresets"].as_array_mut().unwrap().remove(0);
        std::fs::write(root.join(manifest), only_pack.to_string()).unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_pack && !reading.can_build);
        assert!(project_members_build(&root, manifest, &reading.manifest_hash, None).is_err());
    }

    #[test]
    fn cmake_analysis_only_offers_workflows_that_configure_tidy() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("CMakePresets.json");
        let source = r#"{"version":6,"configurePresets":[
          {"name":"debug"},
          {"name":"disabled","cacheVariables":{"CMAKE_CXX_CLANG_TIDY":null}},
          {"name":"tidy","cacheVariables":{"CMAKE_CXX_CLANG_TIDY":{"type":"STRING","value":"clang-tidy"}}}
        ],"workflowPresets":[
          {"name":"build","steps":[{"type":"configure","name":"debug"},{"type":"build","name":"debug"}]},
          {"name":"disabled","steps":[{"type":"configure","name":"disabled"},{"type":"build","name":"disabled"}]},
          {"name":"inspect","steps":[{"type":"configure","name":"tidy"},{"type":"build","name":"tidy"}]},
          {"name":"run tests","steps":[{"type":"configure","name":"tidy"},{"type":"test","name":"tidy"}]}
        ]}"#;
        std::fs::write(root.join(manifest), source).unwrap();
        std::fs::write(root.join("CMakeLists.txt"), "").unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_analyze && reading.can_build && reading.can_test);
        let choices = reading.analyze_configurations.as_ref().unwrap();
        assert_eq!(choices.len(), 1);
        let analyze = |choice| project_members_build_operation(&root, manifest, &reading.manifest_hash,
            choice, ProjectBuildOperation::Analyze);
        assert_eq!(analyze(choices.first()).unwrap().argv, ["cmake", "--workflow", "--preset", "inspect"]);
        assert!(analyze(reading.configurations.first()).is_err());
        std::fs::write(root.join(manifest), source.replace("clang-tidy", "")).unwrap();
        assert!(!project_membership(&root, manifest).unwrap().can_analyze);
        assert!(analyze(choices.first()).is_err());
    }

    #[test]
    fn cmake_analysis_offers_only_literal_enabled_gcc_workflows() {
        let mut configuration = serde_json::json!({"version":6,"configurePresets":[],"workflowPresets":[]});
        for (name, flags, hidden) in [
            ("plain", "-Wall", false),
            ("analyzer", "-O0 -fanalyzer", false),
            ("disabled", "-fanalyzer -fno-analyzer", false),
            ("quoted", "-DNOTE=\"flag -fanalyzer here\"", false),
            ("hidden", "-fanalyzer", true),
        ] {
            configuration["configurePresets"].as_array_mut().unwrap().push(serde_json::json!({
                "name": name, "hidden": hidden,
                "cacheVariables": {"CMAKE_C_FLAGS":{"type":"STRING","value":flags}}
            }));
            configuration["workflowPresets"].as_array_mut().unwrap().push(serde_json::json!({
                "name": name, "steps":[{"type":"configure","name":name},{"type":"build","name":name}]
            }));
        }
        let choices = cmake_analyze_configurations("json", &configuration.to_string()).unwrap();
        assert_eq!(choices.iter().map(|choice| choice.configuration.as_str()).collect::<Vec<_>>(), ["analyzer"]);
    }

    #[test]
    fn cmake_build_reads_gcc_sarif_amid_terminal_lines() {
        let source = std::env::current_dir().unwrap().join("with spaces/main.cpp");
        let log = serde_json::json!({
            "$schema": "https://docs.oasis-open.org/sarif/sarif/v2.1.0/errata01/os/schemas/sarif-schema-2.1.0.json",
            "version": "2.1.0",
            "runs": [{"results": [{
                "ruleId": "-Wshadow", "level": "warning", "message": {"text": "declaration shadows a local"},
                "locations": [
                    {"physicalLocation":{"artifactLocation":{"uri":source},
                        "region":{"startLine":2,"startColumn":46,"endColumn":53}}},
                    {"physicalLocation":{"artifactLocation":{"uri":"https://example.com/main.cpp"},
                        "region":{"startLine":1,"startColumn":1}}}
                ]
            }]}]
        });
        let pretty = serde_json::to_string_pretty(&log).unwrap().replacen("{\n  ", "{", 1);
        let output = format!("Building project\n{pretty}\n{log}\nBuild completed");
        let rows = project_build_diagnostics(Path::new("CMakePresets.json"), &output).unwrap();
        assert_eq!(rows.len(), 1);
        assert_eq!(rows[0].path, source.to_str().unwrap());
        assert_eq!((rows[0].line, rows[0].column, &*rows[0].code), (2, 46, "-Wshadow"));
        assert_eq!(rows[0].column_unit, BuildColumnUnit::Utf16);
        assert_eq!(rows[0].end, Some(BuildDiagnosticEnd::Position { line: 2, column: 53 }));
    }

    #[test]
    fn cmake_build_selects_the_unique_clang_range_at_the_caret() {
        let absolute = std::env::current_dir().unwrap().join("with spaces/main.cpp");
        let output = format!(
            "{}:2:53:{{2:53-2:59}}{{2:42-2:52}}: warning: \n      string converted\n      to bool\n      [-Wstring-conversion]\n      | ^~~~~~\n{}:3:15:{{3:8-3:14}}{{3:17-3:24}}: error: invalid operands",
            absolute.display(), absolute.display(),
        );
        let rows = project_build_diagnostics(Path::new("CMakePresets.json"), &output).unwrap();
        assert_eq!(rows.len(), 2);
        assert_eq!((rows[0].column, &*rows[0].code), (53, "-Wstring-conversion"));
        assert_eq!(rows[0].message, "string converted to bool");
        assert_eq!(rows[0].column_unit, BuildColumnUnit::Utf8Byte);
        assert_eq!(rows[0].end, Some(BuildDiagnosticEnd::Position { line: 2, column: 59 }));
        assert_eq!(rows[1].column, 15);
        assert!(rows[1].end.is_none());
    }

    #[test]
    fn cmake_project_build_uses_absolute_compiler_locations() {
        let absolute = std::env::current_dir().unwrap().join("with spaces/main.cpp");
        let failure = format!("{}:1:21: error: unknown identifier", absolute.display());
        let output = format!("\x1b[31m{failure}\x1b[0m\r\n{failure}\nrelative.cpp:3:1: error: unknown\n");
        let rows = project_build_diagnostics(Path::new("CMakePresets.json"), &output).unwrap();
        assert_eq!(rows.len(), 1);
        assert_eq!((&*rows[0].path, rows[0].line, rows[0].column), (absolute.to_str().unwrap(), 1, 21));
        assert_eq!(rows[0].column_unit, BuildColumnUnit::AsciiLine);
    }
}
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/cpp.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-plugins/src/languages/cpp.rs"><storycode:paste select="#f-8814eebf8c0c-PLUGIN"/></storycode:file>

</storycode:doc>
