<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/swift.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-ccb95d8bd665"></a>
## `crates/hick-plugins/src/languages/swift.rs`

<a id="f-ccb95d8bd665-PLUGIN"></a>
### `PLUGIN`

Swift packages use the saved `Package.swift` to select their directory.
SwiftPM owns build and test target discovery. Projects keeps the Build and
Test configuration pickers independent so switching one does not change the
other. Clean asks SwiftPM to delete the package’s build products. Compiler
locations use UTF-8 byte columns, which Hickory resolves against the saved
source before offering a jump from Problems.

SwiftLint provides the explicit Analyze action for a saved Swift package.
Run it in the package directory so SwiftLint resolves the project's
configuration and exclusions. Use its positioned annotations to distinguish
UTF-16 lint columns from Swift compiler byte columns.

<storycode:copy id="f-ccb95d8bd665-PLUGIN">
use super::lsp;
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "swift",
    languages: &["swift"],
    interfaces: &[
        Interface::Project {
            markers: &["Package.swift"],
        },
        Interface::ProjectMembers {
            extensions: &[],
            matches_name: |name| name == "Package.swift",
            read: |_, _, _| Ok(Vec::new()),
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |_| false,
                configurations: |_, _, _| swift_package_configurations(),
                command: Some(|_, manifest, _, selection| swift_package_command(manifest, &["build"], selection)),
                rebuild: None,
                clean: Some(|_, manifest, _, _| swift_package_clean(manifest)),
                additional_commands: &[AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Test,
                    configurations: Some(|_, _, _| swift_package_configurations()),
                    available: |_| true,
                    command: |_, manifest, _, selection| swift_package_command(manifest, &["test"], selection),
                }, AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Analyze,
                    configurations: Some(|_, _, _| Ok(Vec::new())),
                    available: |_| true,
                    command: |_, manifest, _, _| swift_package_analyze(manifest),
                }],
                diagnostics: swift_build_diagnostics,
                source_extensions: &["swift"],
            }),
            edit: None,
        },
        Interface::ProjectPackages {
            extensions: &[],
            file_names: &["Package.resolved"],
            read: |_, _| Ok(Vec::new()),
            read_restore: |_| Some(swift_resolved_pins),
            restore_command: |_, _, _| Ok(None),
            resolve_command: None,
            check_updates: None,
            update_report: None,
            shared_versions: None,
            edit: |_| None,
        },
        Interface::Syntax {
            file_names: &[],
            extensions: &[("swift", "swift", crate::routing::Highlight::Editor)],
        },
        Interface::Lsp {
            candidates: lsp::C_SWIFT,
            project_dirs: &[],
            installer: None,
        },
    ],
};

fn swift_package_configurations() -> anyhow::Result<Vec<ProjectBuildConfiguration>> {
    Ok(["Debug", "Release"].into_iter().map(|configuration| ProjectBuildConfiguration {
        configuration: configuration.into(),
        platform: "SwiftPM".into(),
        framework: None,
    }).collect())
}

fn swift_package_command(
    manifest: &Path, arguments: &[&str], selection: Option<&ProjectBuildConfiguration>,
) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let directory = manifest.parent().context("Missing Swift package directory")?;
    let path = directory.to_str().context("The Swift package path must be UTF-8")?;
    let mut argv: Vec<String> = std::iter::once("swift").chain(arguments.iter().copied())
        .chain(["--package-path", path]).map(str::to_owned).collect();
    if let Some(choice) = selection {
        argv.extend(["--configuration".into(), choice.configuration.to_ascii_lowercase()]);
    }
    Ok((directory.to_owned(), argv).into())
}

fn swift_package_clean(manifest: &Path) -> anyhow::Result<ManifestCommand> {
    let mut command = swift_package_command(manifest, &["package"], None)?;
    command.argv.push("clean".into());
    Ok(command)
}

fn swift_package_analyze(manifest: &Path) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let directory = manifest.parent().context("Missing Swift package directory")?;
    let argv = ["swiftlint", "lint", "--reporter", "github-actions-logging", "--no-cache", "--quiet"]
        .map(str::to_owned).to_vec();
    Ok((directory.to_owned(), argv).into())
}

fn swiftlint_diagnostic(row: &str) -> Option<BuildDiagnostic> {
    static ANNOTATION: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^::(warning|error) file=(.+?\.swift),line=(\d+),col=(\d+)::(.+) \(([a-z0-9_]+)\)$")
            .expect("valid SwiftLint annotation")
    });
    let record = ANNOTATION.captures(row)?;
    let (line, column) = (record[3].parse::<u32>().ok()?, record[4].parse::<u32>().ok()?);
    if line == 0 || column == 0 { return None; }
    Some(BuildDiagnostic {
        path: record[2].into(), line, column, column_unit: BuildColumnUnit::Utf16, end: None,
        severity: record[1].into(), code: record[6].into(), message: record[5].into(),
    })
}

fn swift_build_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    static ANSI: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"\x1b\[[0-?]*[ -/]*[@-~]").unwrap()
    });
    static POSITIONED: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^(.+?\.swift):(\d+):(\d+): (error|warning): (.+)$").unwrap()
    });
    let mut rows = std::collections::BTreeSet::new();
    // SwiftPM repaints progress with carriage returns before printing diagnostics.
    for line in output.split(['\r', '\n']) {
        let readable = ANSI.replace_all(line, "");
        let readable = readable.trim();
        if let Some(row) = swiftlint_diagnostic(readable) {
            rows.insert(row);
            if rows.len() == 512 { break; }
            continue;
        }
        let Some(record) = POSITIONED.captures(readable) else { continue };
        let path = &record[1];
        if !Path::new(path).is_absolute() { continue; }
        let (Ok(line), Ok(column)) = (record[2].parse::<u32>(), record[3].parse::<u32>()) else { continue };
        if line == 0 || column == 0 { continue; }
        rows.insert(BuildDiagnostic {
            path: path.into(), line, column, column_unit: BuildColumnUnit::Utf8Byte, end: None,
            severity: record[4].into(), code: String::new(), message: record[5].into(),
        });
        if rows.len() == 512 { break; }
    }
    rows.into_iter().collect()
}

#[cfg(test)]
#[test]
fn swift_project_actions_use_the_selected_package_and_configuration() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let manifest = Path::new("a package/Package.swift");
    let path = root.join(manifest);
    std::fs::create_dir(path.parent().unwrap()).unwrap();
    std::fs::write(&path, "// swift-tools-version: 6.0\n").unwrap();
    let reading = project_membership(&root, manifest).unwrap();
    assert!(reading.can_test && reading.can_build && reading.can_clean);
    let release = reading.test_configurations.as_ref().unwrap().iter().find(|choice| choice.configuration == "Release").unwrap();
    let test = |selection| project_members_build_operation(&root, manifest, &reading.manifest_hash,
        selection, ProjectBuildOperation::Test);
    let default = test(None).unwrap();
    assert_eq!(default.cwd, path.parent().unwrap());
    assert_eq!(default.argv, ["swift", "test", "--package-path", default.cwd.to_str().unwrap()]);
    assert_eq!(test(Some(release)).unwrap().argv[4..], ["--configuration", "release"]);
    let build_choice = reading.configurations.iter().find(|choice| choice.configuration == "Release").unwrap();
    let build = project_members_build(&root, manifest, &reading.manifest_hash, Some(build_choice)).unwrap();
    assert_eq!(build.argv, ["swift", "build", "--package-path", default.cwd.to_str().unwrap(), "--configuration", "release"]);
    let clean = project_members_build_operation(&root, manifest, &reading.manifest_hash,
        Some(build_choice), ProjectBuildOperation::Clean).unwrap();
    assert_eq!(clean.argv, ["swift", "package", "--package-path", default.cwd.to_str().unwrap(), "clean"]);
    assert_eq!(clean.cwd, default.cwd);
    let unoffered = ProjectBuildConfiguration { configuration: "Other".into(), ..release.clone() };
    assert!(test(Some(&unoffered)).is_err());
    std::fs::write(path, "// changed\n").unwrap();
    assert!(test(Some(release)).is_err());
}

#[cfg(test)]
#[test]
fn swift_package_analyze_uses_swiftlint_and_reads_rule_positions() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let manifest = Path::new("member/Package.swift");
    std::fs::create_dir(root.join("member")).unwrap();
    std::fs::write(root.join(manifest), "// swift-tools-version: 6.0\n").unwrap();
    let reading = project_membership(&root, manifest).unwrap();
    assert!(reading.can_analyze);
    let plan = project_members_build_operation(&root, manifest, &reading.manifest_hash, None,
        ProjectBuildOperation::Analyze).unwrap();
    assert_eq!(plan.cwd, root.join("member"));
    assert_eq!(plan.argv, ["swiftlint", "lint", "--reporter", "github-actions-logging", "--no-cache", "--quiet"]);
    let output = "::warning file=Sources/with spaces.swift,line=1,col=17::Avoid semicolons (trailing_semicolon)";
    let rows = project_build_diagnostics(manifest, output).unwrap();
    assert_eq!(rows.len(), 1);
    let row = &rows[0];
    assert_eq!((&*row.path, row.line, row.column, &*row.code),
        ("Sources/with spaces.swift", 1, 17, "trailing_semicolon"));
    assert_eq!(row.column_unit, BuildColumnUnit::Utf16);
}

#[cfg(test)]
#[test]
fn swift_project_diagnostics_keep_only_positioned_compiler_reports() {
    let file = std::env::current_dir().unwrap().join("with spaces/Example.swift");
    let error = format!("{}:1:27: error: cannot find 'missing' in scope", file.display());
    let warning = format!("{}:2:5: warning: unused variable", file.display());
    let output = format!("[3/4] Compiling Witness…\x1b[2K\r\x1b[31m{error}\x1b[0m\r\n{error}\n{warning}\nExample.swift:2:2: error: unrelated\n");
    let rows = project_build_diagnostics(Path::new("Package.swift"), &output).unwrap();
    assert_eq!(rows.len(), 2);
    assert_eq!(rows[0].path, file.to_str().unwrap());
    assert_eq!(rows[0].column, 27);
    assert_eq!(rows[0].column_unit, BuildColumnUnit::Utf8Byte);
    assert_eq!(rows[1].severity, "warning");
}
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/swift.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

### Read the dependency pins saved by SwiftPM

Package.resolved can be read directly from a SwiftPM package or Xcode
workspace. Support the original nested pins and the newer identity-based
formats. Keep the resolved revision alongside the version or branch.
The artifact contains pins without dependency edges, so the Packages
reading leaves dependency roles and relationships empty. Strip URL user
information and query strings before showing repository locations.

<storycode:copy id="swift-resolved-pins">
fn swift_resolved_pins(
    _: &Path, manifest: &Path, source: &str,
) -> anyhow::Result<Option<(std::path::PathBuf, Vec<ResolvedPackage>)>> {
    use anyhow::{Context, ensure};
    use serde_json::Value;

    let report: Value = serde_json::from_str(source.trim_start_matches('\u{feff}'))?;
    let (pins, identity_key, location_key) = match report["version"].as_u64() {
        Some(1) => (&report["object"]["pins"], "package", "repositoryURL"),
        Some(2 | 3) => (&report["pins"], "identity", "location"),
        _ => anyhow::bail!("Unsupported SwiftPM Package.resolved version"),
    };
    let pins = pins.as_array().context("Missing SwiftPM package pins")?;
    ensure!(pins.len() <= 20_000, "Too many SwiftPM package pins");
    let mut names = std::collections::HashSet::new();
    let mut packages = Vec::with_capacity(pins.len());
    for pin in pins {
        let location = pin[location_key].as_str().context("Missing SwiftPM pin location")?;
        let origin = swift_pin_location(location, pin["kind"].as_str())?;
        let legacy_identity = || {
            let path = location.split(['?', '#']).next()?;
            let base = path.trim_end_matches(['/', '\\']).rsplit(['/', '\\', ':']).next()?;
            Some(base.strip_suffix(".git").unwrap_or(base))
        };
        let identity = pin[identity_key].as_str().or_else(|| {
            (identity_key == "package").then(legacy_identity).flatten()
        }).context("Missing SwiftPM package identity")?;
        ensure!(swift_pin_text(identity, 256), "Invalid SwiftPM package identity");
        ensure!(names.insert(identity.to_ascii_lowercase()), "Duplicate SwiftPM package identity");

        let state = &pin["state"];
        let version = state["version"].as_str();
        let branch = state["branch"].as_str();
        let revision = state["revision"].as_str();
        ensure!(revision.is_none_or(|revision| swift_pin_text(revision, 256)), "Invalid SwiftPM revision");
        let resolved = match (version, branch, revision) {
            (Some(version), None, _) if semver::Version::parse(version).is_ok() && version.len() <= 256 => version.to_owned(),
            (None, Some(branch), Some(_)) if swift_pin_text(branch, 256) => format!("Branch {branch}"),
            (None, None, Some(revision)) => revision.to_owned(),
            _ => anyhow::bail!("Invalid SwiftPM pin state"),
        };
        let source = origin.into_iter().chain(revision.filter(|revision| *revision != resolved)
            .map(|revision| format!("Revision {revision}"))).collect::<Vec<_>>().join(" · ");
        packages.push(ResolvedPackage {
            direct: None, name: identity.into(), version: resolved, target: None,
            source: (!source.is_empty()).then_some(source), dependencies: None,
        });
    }
    Ok(Some((manifest.to_owned(), packages)))
}

fn swift_pin_text(text: &str, limit: usize) -> bool {
    !text.trim().is_empty() && text.len() <= limit && !text.chars().any(char::is_control)
}

fn swift_pin_location(location: &str, kind: Option<&str>) -> anyhow::Result<Option<String>> {
    use anyhow::ensure;
    if kind == Some("registry") && location.is_empty() {
        return Ok(Some("Swift package registry".into()));
    }
    ensure!(swift_pin_text(location, 4096), "Invalid SwiftPM pin location");
    if let Some(mut url) = url::Url::parse(location).ok().filter(|url| url.host_str().is_some()) {
        if (!url.username().is_empty() && url.set_username("").is_err())
            || (url.password().is_some() && url.set_password(None).is_err())
        {
            return Ok(None);
        }
        url.set_query(None);
        url.set_fragment(None);
        return Ok(Some(url.to_string()));
    }
    Ok((kind == Some("localSourceControl")).then(|| location.to_owned()))
}

#[cfg(test)]
#[test]
fn swift_packages_read_pins_without_inventing_relationships() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let path = Path::new("Package.resolved");
    for (wire, name, version) in [
        (r#"{"version":1,"object":{"pins":[{"repositoryURL":"https://example.test/legacy.git?token=secret","state":{"revision":"123abc"}}]}}"#,
            "legacy", "123abc"),
        (r#"{"version":2,"pins":[{"identity":"registry.tool","kind":"registry","location":"","state":{"version":"2.0.0"}}]}"#,
            "registry.tool", "2.0.0"),
        (r#"{"version":3,"originHash":"test","pins":[{"identity":"tool","kind":"remoteSourceControl","location":"https://person:secret@example.test/tool.git?token=secret","state":{"branch":"main","revision":"123abc"}}]}"#,
            "tool", "Branch main"),
    ] {
        std::fs::write(root.join(path), wire).unwrap();
        let reading = project_packages(&root, path).unwrap();
        assert!(!reading.can_restore && !reading.can_edit);
        let Some(PackageRestoreReading::Available { packages, .. }) = reading.restore else { panic!("Expected saved pins") };
        let [pin] = packages.as_slice() else { panic!("Expected one pin") };
        assert_eq!((&*pin.name, &*pin.version), (name, version));
        assert!(pin.direct.is_none() && pin.dependencies.is_none());
        assert!(!pin.source.as_deref().unwrap_or_default().contains("secret"));
        if name == "tool" {
            assert_eq!(pin.source.as_deref(), Some("https://example.test/tool.git · Revision 123abc"));
        }
        assert_eq!(std::fs::read_to_string(root.join(path)).unwrap(), wire);
    }
}
</storycode:copy>

<storycode:file path="crates/hick-plugins/src/languages/swift.rs"><storycode:paste select="#f-ccb95d8bd665-PLUGIN"/><storycode:paste select="#swift-resolved-pins"/></storycode:file>

</storycode:doc>
