<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/dart.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-8808bc8642f5"></a>
## `crates/hick-plugins/src/languages/dart.rs`

<a id="f-8808bc8642f5-PLUGIN"></a>
### `PLUGIN`

Projects Test reads the selected pubspec without launching a tool. A Flutter
SDK dependency or Flutter-specific configuration selects Flutter’s runner.
Other packages use Dart’s runner. Both receive the directory containing the
selected pubspec so their native discovery uses that package. Analyze uses the same SDK
selection and reports positioned analyzer messages through Problems.
For Flutter packages, use the Dart executable bundled with the SDK when
its location is available. Machine output preserves escaped paths and
exact columns even in narrow terminals.

<storycode:copy id="f-8808bc8642f5-PLUGIN">
use super::lsp;
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "dart",
    languages: &["dart"],
    interfaces: &[
        Interface::Project {
            markers: &["pubspec.yaml"],
        },
        Interface::ProjectMembers {
            extensions: &[],
            matches_name: |name| name == "pubspec.yaml",
            read: |_, _, source| {
                dart_project_tool(source)?;
                Ok(Vec::new())
            },
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |_| false,
                configurations: |_, _| Ok(Vec::new()),
                command: None,
                rebuild: None,
                clean: None,
                additional_commands: &[AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Test,
                    configurations: None,
                    available: |_| true,
                    command: |_, manifest, source, _| dart_package_test(manifest, source),
                }, AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Analyze,
                    configurations: None,
                    available: |_| true,
                    command: |_, manifest, source, _| dart_package_analyze(manifest, source),
                }],
                diagnostics: dart_analysis_diagnostics,
                source_extensions: &["dart"],
            }),
            edit: None,
        },
        Interface::Syntax {
            file_names: &[],
            extensions: &[("dart", "dart", crate::routing::Highlight::Editor)],
        },
        Interface::Lsp {
            candidates: lsp::C_DART,
            project_dirs: &[],
            installer: None,
        },
    ],
};

fn dart_project_tool(source: &str) -> anyhow::Result<&'static str> {
    let saved: serde_yaml::Value = serde_yaml::from_str(source.trim_start_matches('\u{feff}'))?;
    anyhow::ensure!(saved.is_mapping(), "The pubspec must be a YAML mapping");
    let flutter_sdk = ["dependencies", "dev_dependencies", "dependency_overrides"].into_iter()
        .filter_map(|group| saved[group].as_mapping())
        .flat_map(|entries| entries.values())
        .any(|dependency| dependency["sdk"].as_str() == Some("flutter"));
    Ok(if flutter_sdk || saved.get("flutter").is_some() || saved["environment"].get("flutter").is_some() {
        "flutter"
    } else {
        "dart"
    })
}

fn dart_package_test(manifest: &Path, source: &str) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let directory = manifest.parent().context("Missing Dart package directory")?;
    let tool = dart_project_tool(source)?;
    Ok((directory.to_owned(), vec![tool.to_owned(), "test".into()]).into())
}

fn dart_package_analyze(manifest: &Path, source: &str) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let directory = manifest.parent().context("Missing Dart package directory")?;
    let analyzer = if dart_project_tool(source)? == "flutter" {
        flutter_analyzer()
    } else {
        None
    };
    let executable = analyzer.map(|path| path.into_os_string().into_string())
        .transpose().map_err(|_| anyhow::anyhow!("The Flutter Dart SDK path must be UTF-8"))?
        .unwrap_or_else(|| "dart".into());
    Ok((directory.to_owned(), vec![executable, "analyze".into(), "--format=machine".into()]).into())
}

fn flutter_analyzer() -> Option<std::path::PathBuf> {
    let dart = if cfg!(windows) { "bin/cache/dart-sdk/bin/dart.exe" } else { "bin/cache/dart-sdk/bin/dart" };
    let flutter = if cfg!(windows) { "flutter.bat" } else { "flutter" };
    let configured_root = std::env::var_os("FLUTTER_ROOT").map(std::path::PathBuf::from);
    let path = std::env::var_os("PATH").unwrap_or_default();
    configured_root.into_iter().chain(std::env::split_paths(&path).filter_map(|directory| {
        let program = directory.join(flutter).canonicalize().ok()?;
        Some(program.parent()?.parent()?.to_owned())
    })).map(|root| root.join(dart)).find(|program| program.is_file())
}

fn dart_machine_fields(line: &str) -> Vec<String> {
    let mut fields = Vec::new();
    let mut field = String::new();
    let mut characters = line.chars().peekable();
    while let Some(character) = characters.next() {
        match character {
            '|' => fields.push(std::mem::take(&mut field)),
            '\\' if matches!(characters.peek(), Some('|' | '\\')) => field.extend(characters.next()),
            _ => field.push(character),
        }
    }
    fields.push(field);
    fields
}

fn dart_analysis_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    static ANSI: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"\x1b\[[0-?]*[ -/]*[@-~]").unwrap()
    });
    let mut rows = std::collections::BTreeSet::new();
    for line in output.split(['\r', '\n']) {
        let readable = ANSI.replace_all(line, "");
        if let Some(row) = dart_analysis_row(readable.trim()) {
            rows.insert(row);
            if rows.len() == 512 { break; }
        }
    }
    rows.into_iter().collect()
}

fn dart_analysis_row(row: &str) -> Option<BuildDiagnostic> {
    if !["ERROR|", "WARNING|", "INFO|"].iter().any(|prefix| row.starts_with(*prefix)) {
        return None;
    }
    let fields = dart_machine_fields(row);
    let [severity, _, code, path, line, column, length, message] = fields.as_slice() else { return None };
    let severity = match severity.as_str() {
        "ERROR" | "error" => "error",
        "WARNING" | "warning" => "warning",
        "INFO" | "info" => "info",
        _ => return None,
    };
    let (line, column) = (line.parse().ok()?, column.parse().ok()?);
    if !path.ends_with(".dart") || line == 0 || column == 0 { return None; }
    // Machine output supplies a UTF-16 length, which can extend past this line.
    let end = length.parse::<u32>().ok().filter(|length| *length > 0)
        .map(crate::BuildDiagnosticEnd::Utf16Length);
    Some(BuildDiagnostic {
        path: path.clone(), line, column, column_unit: BuildColumnUnit::Utf16, end,
        severity: severity.into(), code: code.to_ascii_lowercase(), message: message.clone(),
    })
}

#[cfg(test)]
#[test]
fn dart_project_test_selects_the_runner_from_the_saved_pubspec() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let manifest = Path::new("packages/app/pubspec.yaml");
    let path = root.join(manifest);
    std::fs::create_dir_all(path.parent().unwrap()).unwrap();
    for (source, tool) in [
        ("name: pure\ndev_dependencies: {test: any}", "dart"),
        ("name: mobile\ndev_dependencies: {flutter_test: {sdk: flutter}}", "flutter"),
        ("name: mobile\nflutter: {uses-material-design: true}", "flutter"),
        ("name: mobile\nenvironment: {flutter: '>=3.0.0'}", "flutter"),
        ("name: pure\n# flutter: {uses-material-design: true}", "dart"),
    ] {
        std::fs::write(&path, source).unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_test && reading.can_analyze && !reading.can_build);
        let plan = project_members_build_operation(&root, manifest, &reading.manifest_hash, None, ProjectBuildOperation::Test).unwrap();
        assert_eq!(plan.cwd, path.parent().unwrap());
        assert_eq!(plan.argv, [tool, "test"]);
        let analyze = project_members_build_operation(&root, manifest, &reading.manifest_hash, None, ProjectBuildOperation::Analyze).unwrap();
        assert_eq!(&analyze.argv[1..], ["analyze", "--format=machine"]);
        if tool == "dart" {
            assert_eq!(analyze.argv[0], "dart");
        }
        assert_eq!(analyze.cwd, plan.cwd);
        std::fs::write(&path, format!("{source}\n")).unwrap();
        assert!(project_members_build_operation(&root, manifest, &reading.manifest_hash, None, ProjectBuildOperation::Test).is_err());
    }
    std::fs::write(&path, "- invalid pubspec").unwrap();
    assert!(project_membership(&root, manifest).is_err());
}

#[cfg(test)]
#[test]
fn dart_analysis_reads_escaped_machine_positions() {
    let output = "ERROR|COMPILE_TIME_ERROR|UNDEFINED_IDENTIFIER|/work/lib/with\\|pipe.dart|1|34|7|Unknown \\| symbol.\r\n\x1b[33mWARNING|STATIC_WARNING|UNUSED_LOCAL_VARIABLE|lib/with spaces.dart|2|6|5|Unused variable\x1b[0m\r\n";
    let rows = project_build_diagnostics(Path::new("pubspec.yaml"), output).unwrap();
    assert_eq!(rows.len(), 2);
    assert_eq!((&*rows[0].path, rows[0].column, &*rows[0].message), ("/work/lib/with|pipe.dart", 34, "Unknown | symbol."));
    assert_eq!(rows[0].column_unit, BuildColumnUnit::Utf16);
    assert_eq!(rows[0].end, Some(crate::BuildDiagnosticEnd::Utf16Length(7)));
    assert!(dart_analysis_row("ERROR|COMPILE_TIME_ERROR|CODE|lib/app.dart|1|1|0|Point only")
        .unwrap().end.is_none());
    assert_eq!((&*rows[1].path, rows[1].line, &*rows[1].message), ("lib/with spaces.dart", 2, "Unused variable"));
}
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/dart.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-plugins/src/languages/dart.rs"><storycode:paste select="#f-8808bc8642f5-PLUGIN"/></storycode:file>

</storycode:doc>
