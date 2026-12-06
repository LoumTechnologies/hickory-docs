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
                configurations: |_, _, _| Ok(Vec::new()),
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
        Interface::ProjectPackages {
            extensions: &[],
            file_names: &["pubspec.yaml"],
            read: |_, source| dart_package_requirements(source),
            read_restore: |_| Some(dart_locked_packages),
            restore_command: |root, manifest, source| dart_pub_command(root, manifest, source, &["get"]),
            resolve_command: None,
            check_updates: Some(|root, manifest, source| dart_pub_command(root, manifest, source, &["outdated"])),
            update_report: Some(PackageUpdateReportProvider {
                command: |root, manifest, source| dart_pub_command(root, manifest, source, &["outdated", "--json"]),
                parse: read_dart_updates,
                updates_exit_code: None,
                report_on_stderr: false,
                fold_name: None,
                can_review: Some(dart_update_can_review),
                can_review_shared: None,
            }),
            shared_versions: None,
            edit: |_| Some(edit_dart_requirement),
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

### Read saved Dart and Flutter package versions

Show authored requirements while reading the lockfile independently. For a
workspace member, follow saved workspace declarations before using a shared
lock. Lockfile roles describe the workspace as a whole, so the member's
reading does not reuse those roles as if they belonged to that member.
Pub records pinned versions and source types, but stores no dependency edges
in this artifact.

Restore and update checks use the same verified workspace owner as the lock
reader. They select the Dart or Flutter launcher from the inspected pubspec.
The structured update report uses Pub's JSON mode, which already includes
transitive dependencies. An update can open draft review when a single
editable scalar in the inspected pubspec matches the reported dependency
scope. Keep mapping requirements, overrides and indirect packages readable
without offering a version replacement.

<storycode:copy id="dart-package-lock-reading">
fn dart_package_requirements(source: &str) -> anyhow::Result<Vec<ProjectPackage>> {
    use anyhow::Context;
    let saved: serde_yaml::Value = serde_yaml::from_str(source.trim_start_matches('\u{feff}'))?;
    anyhow::ensure!(saved.is_mapping(), "The pubspec must be a YAML mapping");
    let mut rows = Vec::new();
    for (group, scope) in [("dependencies", None), ("dev_dependencies", Some("Development")),
        ("dependency_overrides", Some("Override"))]
    {
        let Some(declarations) = saved.get(group).filter(|value| !value.is_null()) else { continue };
        let editable = dart_yaml_block(source.trim_start_matches('\u{feff}'), group)
            .map(|block| dart_yaml_scalars(block.body).filter_map(|(_, _, row)| {
                serde_yaml::from_str::<serde_yaml::Value>(&row[2]).ok().filter(serde_yaml::Value::is_string)?;
                row.get(1).map(|name| name.as_str())
            }).collect::<std::collections::HashSet<_>>()).unwrap_or_default();
        for (name, value) in declarations.as_mapping().context("A pubspec dependency group must be a mapping")? {
            let name = name.as_str().context("Invalid pubspec dependency name")?;
            let mut conditions = scope.into_iter().map(str::to_owned).collect::<Vec<_>>();
            let requirement = if value.is_null() || value.is_string() {
                if !editable.contains(name) || !value.is_string() { conditions.push("Manual YAML edit".into()); }
                value.as_str()
            } else {
                anyhow::ensure!(value.is_mapping(), "Invalid pubspec dependency requirement");
                if let Some(kind) = ["sdk", "path", "git", "hosted"].into_iter().find(|kind| value.get(*kind).is_some()) {
                    conditions.push(dart_package_source(kind, &value[kind]));
                } else {
                    conditions.push("Manual YAML edit".into());
                }
                value["version"].as_str()
            };
            rows.push(ProjectPackage { name: name.into(), requirement: requirement.map(str::to_owned), conditions });
        }
    }
    Ok(rows)
}

fn dart_package_source(kind: &str, description: &serde_yaml::Value) -> String {
    match kind {
        "sdk" if description.as_str() == Some("flutter") => "Flutter SDK",
        "sdk" => "SDK",
        "path" => "Local path",
        "git" => "Git",
        "hosted" => "Hosted",
        _ => return kind.to_owned(),
    }.into()
}

fn dart_pub_owner<'a>(root: &Path, manifest: &'a Path, source: &str) -> anyhow::Result<&'a Path> {
    use anyhow::Context;
    let directory = manifest.parent().context("Missing Dart package directory")?;
    let saved: serde_yaml::Value = serde_yaml::from_str(source.trim_start_matches('\u{feff}'))?;
    if saved["resolution"].as_str() == Some("workspace") {
        dart_lock_workspace(root, directory)
    } else {
        Ok(directory)
    }
}

fn dart_pub_command(root: &Path, manifest: &Path, source: &str, arguments: &[&str])
    -> anyhow::Result<Option<ManifestCommand>>
{
    let owner = dart_pub_owner(root, manifest, source)?;
    // Commands invoked through a member share the owner's generated outputs.
    // Reject redirected output paths before handing those paths to Pub.
    for path in ["pubspec.lock", ".dart_tool", ".dart_tool/package_config.json"] {
        match owner.join(path).symlink_metadata() {
            Ok(metadata) => anyhow::ensure!(!metadata.is_symlink(), "Pub cannot use a linked {path}"),
            Err(error) if error.kind() == std::io::ErrorKind::NotFound => {}
            Err(error) => return Err(error.into()),
        }
    }
    if arguments.first() == Some(&"outdated") && !owner.join("pubspec.lock").is_file() {
        return Ok(None);
    }
    let argv = [dart_project_tool(source)?, "pub"].into_iter().chain(arguments.iter().copied())
        .map(str::to_owned).collect();
    Ok(Some((owner.to_owned(), argv).into()))
}

fn read_dart_updates(_: &Path, _: &Path, bytes: &[u8]) -> anyhow::Result<Vec<PackageUpdate>> {
    #[derive(serde::Deserialize)]
    struct Version { version: String }
    #[derive(serde::Deserialize)]
    struct Row {
        package: String,
        kind: String,
        current: Option<Version>,
        latest: Option<Version>,
    }
    #[derive(serde::Deserialize)]
    struct Report { packages: Vec<Row> }

    let report: Report = serde_json::from_slice(bytes)?;
    let mut updates = Vec::new();
    for row in report.packages {
        let (Some(current), Some(latest)) = (row.current, row.latest) else { continue };
        if current.version == latest.version { continue; }
        let (scope, transitive) = match row.kind.as_str() {
            "direct" => ("Direct", false),
            "dev" => ("Development", false),
            "transitive" => ("Transitive", true),
            _ => anyhow::bail!("Unknown Pub dependency kind"),
        };
        anyhow::ensure!(!row.package.is_empty() &&
            row.package.bytes().all(|byte| byte.is_ascii_alphanumeric() || byte == b'_') &&
            semver::Version::parse(&current.version).is_ok() && semver::Version::parse(&latest.version).is_ok(),
            "Invalid Pub update report package or version");
        updates.push(PackageUpdate {
            name: row.package, resolved: current.version, latest: latest.version, target: scope.into(),
            case_sensitive_name: true, transitive, review_name: None, review_manifest: None,
        });
    }
    Ok(updates)
}

fn dart_locked_packages(
    root: &Path, manifest: &Path, source: &str,
) -> anyhow::Result<Option<(std::path::PathBuf, Vec<ResolvedPackage>)>> {
    use anyhow::Context;
    let directory = manifest.parent().context("Missing Dart package directory")?;
    let owner = dart_pub_owner(root, manifest, source)?;
    let lock = owner.join("pubspec.lock");
    match lock.symlink_metadata() {
        Ok(metadata) => anyhow::ensure!(metadata.is_file(), "pubspec.lock must be an ordinary workspace file"),
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => return Ok(None),
        Err(error) => return Err(error.into()),
    }
    let (_, text) = read_project_manifest(root, &lock)?;
    let report: serde_yaml::Value = serde_yaml::from_str(&text)?;
    let packages = report["packages"].as_mapping().context("Invalid Dart lockfile package inventory")?;
    anyhow::ensure!(packages.len() <= 20_000, "Too many Dart package pins");
    let pins = packages.iter().map(|(name, data)| {
        let name = name.as_str().context("Invalid locked Dart package name")?;
        let version = data["version"].as_str().context("Missing locked Dart package version")?;
        let kind = data["source"].as_str().context("Missing locked Dart package source")?;
        let direct = if owner == directory {
            match data["dependency"].as_str() {
                Some("direct main" | "direct dev") => Some(true),
                Some("transitive") => Some(false),
                _ => None,
            }
        } else { None };
        Ok(ResolvedPackage {
            direct, name: name.into(), version: version.into(), target: None,
            source: Some(dart_package_source(kind, &data["description"])), dependencies: None,
        })
    }).collect::<anyhow::Result<_>>()?;
    Ok(Some((lock, pins)))
}

fn dart_lock_workspace<'a>(root: &Path, directory: &'a Path) -> anyhow::Result<&'a Path> {
    let mut member = directory;
    for parent in directory.ancestors().skip(1).take_while(|path| path.starts_with(root)) {
        let pubspec = parent.join("pubspec.yaml");
        match pubspec.symlink_metadata() {
            Ok(_) => {}
            Err(error) if error.kind() == std::io::ErrorKind::NotFound => continue,
            Err(error) => return Err(error.into()),
        }
        let (_, source) = read_project_manifest(root, &pubspec)?;
        let saved: serde_yaml::Value = serde_yaml::from_str(source.trim_start_matches('\u{feff}'))?;
        let relative = member.strip_prefix(parent)?;
        let contains = saved["workspace"].as_sequence().into_iter().flatten()
            .filter_map(serde_yaml::Value::as_str).any(|entry| {
                let entry = entry.trim_start_matches("./").trim_end_matches('/');
                glob::Pattern::new(entry).is_ok_and(|pattern| pattern.matches_path_with(relative,
                    glob::MatchOptions { require_literal_separator: true, ..glob::MatchOptions::new() }))
            });
        if contains {
            if saved["resolution"].as_str() != Some("workspace") {
                return Ok(parent);
            }
            member = parent;
        }
    }
    anyhow::bail!("No enclosing pub workspace declares this member")
}

#[cfg(test)]
#[test]
fn dart_packages_read_the_saved_workspace_pins_without_assigning_member_roles() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let path = Path::new("pubspec.yaml");
    let member = Path::new("packages/app/pubspec.yaml");
    std::fs::create_dir_all(root.join(member.parent().unwrap())).unwrap();
    std::fs::write(root.join(path), "name: root\nworkspace: ['packages/*']\n").unwrap();
    std::fs::write(root.join(member), "name: app\nresolution: workspace\ndev_dependencies:\n  test: ^1.25.0\ndependencies:\n  flutter:\n    sdk: flutter\n").unwrap();
    std::fs::write(root.join("packages/app/pubspec.lock"), "unrelated").unwrap();
    let lock = "packages:\n  test:\n    dependency: direct dev\n    source: hosted\n    version: '1.25.0'\n  helper:\n    dependency: transitive\n    source: hosted\n    version: '2.0.0'\n";
    std::fs::write(root.join("pubspec.lock"), lock).unwrap();
    for manifest in [path, member] {
        let reading = project_packages(&root, manifest).unwrap();
        assert!(reading.can_restore && reading.can_check_updates && reading.can_read_updates && reading.can_edit);
        if manifest == member {
            assert_eq!(reading.packages[0].conditions, ["Flutter SDK"]);
            assert_eq!(reading.packages[1].conditions, ["Development"]);
        }
        let Some(PackageRestoreReading::Available { source, packages }) = reading.restore else {
            panic!("Expected the saved pub workspace pins");
        };
        assert_eq!(source, "pubspec.lock");
        assert_eq!(packages[0].direct, (manifest == path).then_some(true));
        assert_eq!(packages[1].direct, (manifest == path).then_some(false));
        assert!(packages[0].dependencies.is_none());
    }
    let reading = project_packages(&root, member).unwrap();
    let command = project_package_restore(&root, member, &reading.manifest_hash).unwrap();
    assert_eq!(command.cwd, root);
    assert_eq!(command.argv, ["flutter", "pub", "get"]);
    let (report, provider) = project_package_update_report(&root, member, &reading.manifest_hash).unwrap();
    assert_eq!(report.cwd, root);
    assert_eq!(report.argv, ["flutter", "pub", "outdated", "--json"]);
    let output = br#"{"packages":[{"package":"helper","kind":"transitive",
        "current":{"version":"2.0.0"},"latest":{"version":"3.0.0"}}]}"#;
    let rows = (provider.parse)(member, &root, output).unwrap();
    assert_eq!(rows[0].name, "helper");
    assert_eq!(rows[0].latest, "3.0.0");
    assert!(rows[0].transitive);
    assert_eq!(std::fs::read_to_string(root.join("pubspec.lock")).unwrap(), lock);
    std::fs::remove_file(root.join("pubspec.lock")).unwrap();
    assert!(!project_packages(&root, member).unwrap().can_read_updates);
}
</storycode:copy>

### Review an individual Pub requirement

Change only the source token for an existing scalar. Add new requirements to
the runtime block, and leave any inline comment behind when removing a row.
Parse the proposed YAML and compare it with the expected mapping change before
returning it to the shared draft preview. This rejects changes to aliases,
nonliteral blocks, or structure affected by indentation.

<storycode:copy id="dart-package-draft-review">
fn dart_update_can_review(update: &PackageUpdate, declaration: &ProjectPackage) -> bool {
    declaration.requirement.is_some() && match update.target.as_str() {
        "Direct" => declaration.conditions.is_empty(),
        "Development" => declaration.conditions == ["Development"],
        _ => false,
    }
}

struct DartYamlBlock<'a> {
    start: usize,
    header: &'a str,
    body: &'a str,
}

fn dart_yaml_block<'a>(source: &'a str, group: &str) -> Option<DartYamlBlock<'a>> {
    let mut lines = source.split_inclusive('\n').scan(0, |offset, line| {
        let start = *offset;
        *offset += line.len();
        Some((start, line))
    });
    let (start, header) = lines.find(|(_, line)| line.strip_prefix(group)
        .is_some_and(|rest| rest.starts_with(':')))?;
    let body_start = start + header.len();
    let body_end = lines.find(|(_, line)| !line.trim().is_empty() && !line.starts_with([' ', '#']))
        .map_or(source.len(), |(start, _)| start);
    Some(DartYamlBlock { start, header, body: &source[body_start..body_end] })
}

fn dart_yaml_scalars(body: &str) -> impl Iterator<Item = (usize, &str, regex_lite::Captures<'_>)> {
    static SCALAR: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r#"^[ ]+([a-zA-Z0-9_]+):[ ]+("(?:[^"\\]|\\.)*"|'(?:[^']|'')*'|[^"'#][^#]*?)[ ]*(#.*)?$"#).unwrap()
    });
    let indent = body.lines().find(|line| !line.trim().is_empty() && !line.trim_start().starts_with('#'))
        .map_or(2, |line| line.len() - line.trim_start_matches(' ').len());
    body.split_inclusive('\n').scan(0, move |offset, line| {
        let start = *offset;
        *offset += line.len();
        Some((start, line))
    }).filter_map(move |(start, line)| {
        if line.len() - line.trim_start_matches(' ').len() != indent { return None; }
        let record = SCALAR.captures(line.trim_end_matches(['\r', '\n']))?;
        if record[2].starts_with(['&', '*', '!', '|', '>', '[', '{']) { return None; }
        Some((start, line, record))
    })
}

fn edit_dart_requirement(_: &Path, _: &Path, source: &str, change: &PackageEdit) -> anyhow::Result<String> {
    use anyhow::{Context, ensure};
    use serde_yaml::Value;
    let (name, version) = match change {
        PackageEdit::Set { name, version } => (name, Some(version.as_str())),
        PackageEdit::Remove { name } => (name, None),
    };
    ensure!(!name.is_empty() && name.len() <= 255 && name.bytes().all(|byte|
        byte.is_ascii_lowercase() || byte.is_ascii_digit() || byte == b'_'), "Enter a Dart package name");
    ensure!(version.is_none_or(|version| !version.trim().is_empty() && version.len() <= 1024
        && !version.chars().any(char::is_control)), "Enter a Pub version constraint");

    let yaml = source.trim_start_matches('\u{feff}');
    let mut expected: Value = serde_yaml::from_str(yaml)?;
    ensure!(expected.is_mapping(), "The pubspec must be a YAML mapping");
    let scopes = ["dependencies", "dev_dependencies", "dependency_overrides"];
    let groups = scopes.into_iter().filter(|scope| expected[*scope].get(name.as_str()).is_some()).collect::<Vec<_>>();
    ensure!(groups.len() <= 1 && groups.first() != Some(&"dependency_overrides"),
        "Edit a single ordinary dependency, without a dependency override");
    let group = groups.first().copied().unwrap_or("dependencies");
    let newline = if yaml.contains("\r\n") { "\r\n" } else { "\n" };
    let block = dart_yaml_block(yaml, group);
    let mut revised = yaml.to_owned();
    if let Some(existing) = expected[group].get(name.as_str()) {
        ensure!(existing.is_string(), "Use the YAML editor for this dependency declaration");
        let block = block.context("Use a block mapping for package draft review")?;
        let (offset, line, record) = dart_yaml_scalars(block.body).find(|(_, _, row)| &row[1] == name)
            .context("Use a literal package requirement for draft review")?;
        let start = block.start + block.header.len() + offset;
        let token = record.get(2).unwrap();
        ensure!(serde_yaml::from_str::<Value>(token.as_str())? == *existing,
            "The literal requirement does not match the parsed pubspec");
        let entries = expected[group].as_mapping_mut().context("Invalid pubspec dependency group")?;
        if let Some(version) = version {
            let quoted = if token.as_str().starts_with('\'') {
                format!("'{}'", version.replace('\'', "''"))
            } else if token.as_str().starts_with('"')
                || serde_yaml::from_str::<Value>(version).ok() != Some(Value::String(version.into())) {
                serde_json::to_string(version)?
            } else { version.to_owned() };
            revised.replace_range(start + token.start()..start + token.end(), &quoted);
            entries.insert(Value::String(name.clone()), Value::String(version.into()));
        } else {
            let comment = record.get(3).map_or(String::new(), |comment| {
                let indent = line.len() - line.trim_start_matches(' ').len();
                format!("{}{comment}{newline}", " ".repeat(indent), comment = comment.as_str())
            });
            revised.replace_range(start..start + line.len(), &comment);
            entries.remove(Value::String(name.clone()));
            if entries.is_empty() { expected[group] = Value::Null; }
        }
    } else {
        let version = version.context("The selected dependency is absent")?;
        let quoted = serde_json::to_string(version)?;
        if let Some(block) = block {
            let tail = block.header.strip_prefix("dependencies:").unwrap();
            let tail = tail.trim_start_matches(' ');
            ensure!(tail.trim().is_empty() || tail.starts_with('#') ||
                (tail.starts_with("{}") && expected[group].as_mapping().is_some_and(|entries| entries.is_empty())),
                "Use a block mapping to add a package");
            let indent = block.body.lines().find(|line| !line.trim().is_empty() && !line.trim_start().starts_with('#'))
                .map_or(2, |line| line.len() - line.trim_start_matches(' ').len());
            let prefix = if block.header.ends_with('\n') { "" } else { newline };
            let declaration = format!("{prefix}{}{name}: {quoted}{newline}", " ".repeat(indent));
            revised.insert_str(block.start + block.header.len(), &declaration);
            if tail.starts_with("{}") {
                let start = block.start + block.header.len() - tail.len();
                revised.replace_range(start..start + 2, "");
            }
        } else {
            ensure!(expected.get(group).is_none(), "Use a literal dependencies group to add a package");
            if !revised.ends_with('\n') { revised.push_str(newline); }
            revised.push_str(&format!("dependencies:{newline}  {name}: {quoted}{newline}"));
        }
        if expected[group].is_null() { expected[group] = Value::Mapping(serde_yaml::Mapping::new()); }
        expected[group][name.as_str()] = Value::String(version.into());
    }
    ensure!(serde_yaml::from_str::<Value>(&revised)? == expected,
        "The package change would alter other pubspec data");
    Ok(format!("{}{revised}", &source[..source.len() - yaml.len()]))
}
#[cfg(test)]
#[test]
fn dart_package_review_preserves_yaml_layout_and_refuses_nonliteral_edits() {
    let path = Path::new("pubspec.yaml");
    let source = "\u{feff}name: demo\r\ndependencies:\r\n  args: '2.4.0'  # pinned\r\n  sdk_dep:\r\n    sdk: flutter\r\ndev_dependencies:\r\n  test: ^1.0.0\r\n";
    let set = |name: &str, version: &str| PackageEdit::Set { name: name.into(), version: version.into() };
    let review = |source: &str, change: &PackageEdit| edit_dart_requirement(Path::new("."), path, source, change);
    assert_eq!(review(source, &set("args", "2.7.0")).unwrap(), source.replace("2.4.0", "2.7.0"));
    let removal = PackageEdit::Remove { name: "args".into() };
    assert_eq!(review(source, &removal).unwrap(), source.replace("  args: '2.4.0'  # pinned", "  # pinned"));
    assert_eq!(review("name: demo\ndependencies: {} # keep\n", &set("args", "^2.0.0")).unwrap(),
        "name: demo\ndependencies:  # keep\n  args: \"^2.0.0\"\n");
    assert_eq!(review("name: demo\ndependencies:\n  args: 2.4.0 # keep\n", &removal).unwrap(),
        "name: demo\ndependencies:\n  # keep\n");
    assert!(review("name: demo\ndependencies:\n  args: &pin 2.4.0\n", &set("args", "2.7.0")).is_err());
    assert!(review(source, &set("sdk_dep", "1.0.0")).is_err());
    assert!(review("name: demo\ndependencies: {args: 2.4.0}\n", &set("args", "2.7.0")).is_err());
    let declarations = dart_package_requirements("name: demo\ndependencies: {args: 2.4.0}\n").unwrap();
    assert_eq!(declarations[0].conditions, ["Manual YAML edit"]);
}
</storycode:copy>

<storycode:file path="crates/hick-plugins/src/languages/dart.rs"><storycode:paste select="#f-8808bc8642f5-PLUGIN"/><storycode:paste select="#dart-package-lock-reading"/><storycode:paste select="#dart-package-draft-review"/></storycode:file>

</storycode:doc>
