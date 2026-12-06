<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/rust.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-e752d4988cd1"></a>
## `crates/hick-plugins/src/languages/rust.rs`

<a id="f-e752d4988cd1-PLUGIN"></a>
### `PLUGIN`

The Projects Test action follows the selected Cargo manifest. A workspace
root runs every member, even when Build defaults to fewer members. A package
manifest keeps its own package selection. Cargo continues through the test
executables after a test failure so the terminal can show the rest of the suite.
Projects coverage keeps the same manifest, working directory and workspace
selection. The scope test below checks that both the workspace and a member
publish exact manifest targets.
Analyze shares the Test package selection and asks Clippy to lint all targets,
including tests and examples. Cargo’s short diagnostics use the same saved
source checks and Problems links as Build. The Formatting choice runs rustfmt
in check mode. Explicit package selectors cover saved workspace members even
when the workspace has default members, and avoid cargo fmt's recursive
path-dependency traversal.
The workspace audit uses the same saved lockfile as the Packages reading.
Pass the filename explicitly to suppress cargo-audit's lockfile generation,
and report the whole workspace even when the action starts from a member.

<storycode:copy id="f-e752d4988cd1-PLUGIN">
use super::{dap, dap_install, lsp};
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "rust",
    languages: &["rust"],
    interfaces: &[
        Interface::Structure {
            languages: &["rust"],
            language: |_| "rust",
            grammar: |_| Some(tree_sitter_rust::LANGUAGE.into()),
        },
        Interface::Project {
            markers: &["Cargo.toml"],
        },
        Interface::ProjectMembers {
            edit: Some(ProjectMembershipEditor {
                supports: |_, source| toml::from_str::<toml::Value>(source)
                    .is_ok_and(|manifest| manifest.get("workspace").is_some_and(toml::Value::is_table)),
                plan: edit_cargo_members,
            }),
            extensions: &[],
            matches_name: |name| name == "Cargo.toml",
            read: |_, path, source| cargo_members(path, source),
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |_| true,
                configurations: |_, _, _| Ok(Vec::new()),
                command: Some(|root, path, source, _| cargo_manifest_command(root, path, source, &["build"])),
                rebuild: None,
                clean: Some(cargo_manifest_clean),
                additional_commands: &[AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Pack,
                    configurations: None,
                    available: |source| toml::from_str::<toml::Value>(source)
                        .is_ok_and(|manifest| cargo_literal_package(&manifest).is_some()),
                    command: cargo_manifest_pack,
                }, AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Test,
                    configurations: None,
                    available: |_| true,
                    command: |root, path, source, _| cargo_workspace_command(root, path, source, &["test", "--no-fail-fast"]),
                }, AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Analyze,
                    configurations: Some(|_, _, _| Ok(vec![
                        ProjectBuildConfiguration {
                            configuration: "Formatting".into(), platform: "rustfmt".into(), framework: None,
                        },
                        ProjectBuildConfiguration {
                            configuration: "Workspace package vulnerabilities".into(),
                            platform: "cargo-audit".into(), framework: None,
                        },
                    ])),
                    available: |_| true,
                    command: |root, path, source, configuration| match configuration {
                        Some(choice) if choice.platform == "cargo-audit" => cargo_audit(root, path, source),
                        Some(_) => cargo_format_check(root, path, source),
                        None => cargo_workspace_command(root, path, source, &["clippy", "--all-targets"]),
                    },
                }],
                diagnostics: cargo_build_diagnostics,
                source_extensions: &["rs"],
            }),
        },
        Interface::ProjectPackages {
            extensions: &[],
            file_names: &["Cargo.toml"],
            read: cargo_dependencies,
            read_restore: |_| Some(cargo_locked_packages),
            restore_command: |_, path, _| restore_with_manifest(path, &["cargo", "fetch", "--manifest-path"]).map(Some),
            resolve_command: None,
            check_updates: Some(cargo_check_updates),
            update_report: Some(PackageUpdateReportProvider {
                command: cargo_update_report_command,
                parse: read_cargo_update_report,
                updates_exit_code: None,
                report_on_stderr: true,
                fold_name: None,
                can_review: Some(|_, _| false),
                can_review_shared: None,
            }),
            shared_versions: None,
            edit: |_| Some(edit_cargo_dependency),
        },
        Interface::Build {
            recipe: crate::build::Build::Command {
                project: "Cargo.toml",
                argv: &["cargo", "build"],
                artifact: "debug/*",
                needs: "a `hick:file path=\"app/Cargo.toml\"` block with a `[package]`, beside a \
                    `src/main.rs`",
            },
        },
        Interface::ProjectCoverage {
            language: |path, _| (path.file_name()?.to_str()? == "Cargo.toml").then_some("rust"),
            scope: ProjectCoverageScope::Manifest,
            requires_test: true,
        },
        Interface::TestCoverage(CoverageProvider::CargoLlvmCov),
        Interface::TestRunner {
            debug: Some(test_debug_command),
            plan: test_command,
            detect: Some(crate::testing::candidates::rust),
            scope: crate::testing::Scope::Crate,
        },
        Interface::Syntax {
            file_names: &[],
            extensions: &[("rs", "rust", crate::routing::Highlight::Editor)],
        },
        Interface::Lsp {
            candidates: lsp::C_RUST,
            project_dirs: &[],
            installer: None,
        },
        Interface::Dap {
            candidates: dap::C_NATIVE,
            project_dirs: &[],
            installer: Some(&dap_install::RUST),
        },
    ],
};
</storycode:copy>
<a id="f-e752d4988cd1-test_command"></a>
### `test_command`

Cargo declares dependency scope in TOML tables. Keep development, build,
target-specific and workspace entries in the same inventory, carrying their
scope alongside the authored requirement. Cargo.lock describes a saved
resolution. Use an admitted workspace's Cargo.lock for an explicitly
associated member. Cargo member globs and exclusions determine whether
an ancestor's lockfile is eligible. Keep the lockfile path with the result
so a workspace-wide reading names its source. Fetch uses the inspected manifest path
and the existing explicit terminal action. Checking for updates uses the same
workspace resolution as the saved lockfile reader. The Cargo dry run previews
changes for that lockfile across its workspace, even when opened from a member
manifest.

For an ordinary package dependency, use the parsed TOML byte range to
change the version while retaining the key, path, features and comments.
Add a direct dependency to its table and remove only a complete named
declaration. Return the proposal through the shared draft preview.

The Projects reading includes the manifest's authored members and a root
package when present. Expand member patterns without executing Cargo.
A membership preview edits the saved workspace arrays. Removing a package
keeps the crate on disk and excludes it from glob and path-dependency
membership. Remove its literal default selection too, since Cargo rejects
defaults that name an excluded non-member. Adding the package back clears
its exact exclusion while preserving the workspace's broader rules.
Build
then uses the shared saved-manifest guard and leaves readable short compiler
output in the terminal. Problems converts the compiler's scalar columns
against the same bytes that prove each saved location.

The workspace lockfile retains all members' packages. A package manifest
identifies its own root by local package name and version, so only that
crate's reachable dependencies can receive Top-level or Transitive labels.
A lockfile edge that does not resolve uniquely can withhold a classification.

<storycode:copy id="f-e752d4988cd1-test_command">
// Read the authored workspace membership without invoking Cargo or touching Cargo.lock.
fn cargo_members(path: &Path, source: &str) -> anyhow::Result<Vec<String>> {
    use anyhow::{Context, ensure};
    let manifest: toml::Value = toml::from_str(source)?;
    let mut rows = std::collections::BTreeSet::new();
    if manifest.get("package").is_some() { rows.insert("Cargo.toml".to_owned()); }
    let Some(workspace) = manifest.get("workspace") else { return Ok(rows.into_iter().collect()) };
    let members = cargo_workspace_patterns(workspace, "members")?;
    let excludes = cargo_workspace_patterns(workspace, "exclude")?;
    for (entry, _) in members.iter().filter(|(entry, _)| !cargo_member_pattern(entry)) {
        rows.insert(format!("{entry}/Cargo.toml"));
    }
    let globs: Vec<_> = members.iter().filter(|(entry, _)| cargo_member_pattern(entry)).collect();
    if !globs.is_empty() {
        let parent = path.parent().context("Cargo manifest has no parent")?;
        let prefixes: Vec<std::path::PathBuf> = globs.iter().map(|(entry, _)| {
            entry.split('/').take_while(|part| !cargo_member_pattern(part)).collect()
        }).collect();
        let mut directories = vec![parent.to_path_buf()];
        let mut inspected = 0;
        while let Some(directory) = directories.pop() {
            for entry in std::fs::read_dir(&directory)? {
                inspected += 1;
                ensure!(inspected <= 12_000, "Cargo workspace member search exceeds its inspection limit");
                let entry = entry?;
                if !entry.file_type()?.is_dir() || matches!(entry.file_name().to_str(), Some(".git" | "target")) { continue; }
                let path = entry.path();
                let relative = path.strip_prefix(parent)?;
                if prefixes.iter().any(|prefix| relative.starts_with(prefix) || prefix.starts_with(relative)) {
                    directories.push(path);
                }
            }
            if directory == parent { continue; }
            let relative = directory.strip_prefix(parent)?;
            if globs.iter().any(|(_, pattern)| cargo_pattern_matches(pattern, relative))
                && !excludes.iter().any(|(_, pattern)| cargo_excluded(pattern, relative)) {
                let relative = relative.to_str().context("Non-UTF-8 Cargo member directory")?;
                rows.insert(format!("{relative}/Cargo.toml"));
            }
        }
    }
    ensure!(rows.len() <= 512, "Too many Cargo workspace members");
    Ok(rows.into_iter().collect())
}

fn cargo_workspace_patterns<'a>(workspace: &'a toml::Value, key: &str) -> anyhow::Result<Vec<(&'a str, glob::Pattern)>> {
    use anyhow::{Context, ensure};
    let Some(values) = workspace.get(key) else { return Ok(Vec::new()) };
    let values = values.as_array().context("Expected Cargo workspace path patterns")?;
    ensure!(values.len() <= 512, "Too many Cargo workspace path patterns");
    values.iter().map(|value| {
        let entry = value.as_str().context("Expected a Cargo workspace path pattern")?;
        let entry = cargo_member_directory(entry);
        ensure!(!entry.is_empty() && !entry.contains(['\\', ':'])
            && Path::new(entry).components().all(|part| matches!(part, Component::Normal(_))),
            "Cargo workspace member patterns must stay in the workspace directory");
        Ok((entry, glob::Pattern::new(entry)?))
    }).collect()
}

fn cargo_member_directory(entry: &str) -> &str {
    entry.trim_start_matches("./").trim_end_matches('/')
}

fn cargo_member_pattern(entry: &str) -> bool {
    entry.contains(['*', '?', '['])
}

fn cargo_pattern_matches(pattern: &glob::Pattern, path: &Path) -> bool {
    pattern.matches_path_with(path, glob::MatchOptions {
        require_literal_separator: true, ..glob::MatchOptions::new()
    })
}

fn cargo_excluded(pattern: &glob::Pattern, path: &Path) -> bool {
    path.ancestors().any(|ancestor| !ancestor.as_os_str().is_empty() && cargo_pattern_matches(pattern, ancestor))
}

fn edit_cargo_members(
    root: &Path, manifest: &Path, source: &str, change: ProjectMembershipChange<'_>,
) -> anyhow::Result<String> {
    use anyhow::{Context, ensure};
    let parent = manifest.parent().context("Cargo manifest has no parent")?;
    let member = Path::new(change.member()).strip_prefix(parent).context("Choose a project below this Cargo workspace")?;
    ensure!(member.file_name().is_some_and(|name| name == "Cargo.toml"),
        "Choose the Cargo.toml file of a workspace member");
    let directory = member.parent().filter(|path| !path.as_os_str().is_empty())
        .context("The root package belongs to its workspace")?;
    let name = directory.to_str().context("Non-UTF-8 Cargo member path")?;
    ensure!(!cargo_member_pattern(name) && !name.contains(['\\', ':']),
        "Choose a Cargo package directory without glob characters");

    let saved: toml::Value = toml::from_str(source)?;
    let workspace = saved.get("workspace").context("This manifest has no Cargo workspace")?;
    let mut edited = source.parse::<toml_edit::DocumentMut>()?;
    let table = edited.get_mut("workspace").and_then(toml_edit::Item::as_table_like_mut)
        .context("Expected a Cargo workspace table")?;
    let remove_literal = |table: &mut dyn toml_edit::TableLike, key: &str| {
        if let Some(values) = table.get_mut(key).and_then(toml_edit::Item::as_array_mut) {
            values.retain(|value| !value.as_str().is_some_and(|entry| cargo_member_directory(entry) == name));
        }
    };

    match change {
        ProjectMembershipChange::Add { project_source, .. } => {
            validate_cargo_member_package(root, parent, directory, project_source)?;
            ensure!(!cargo_workspace_patterns(workspace, "exclude")?.iter().any(|(entry, pattern)| {
                *entry != name && cargo_excluded(pattern, directory)
            }), "This package is covered by a workspace exclusion. Review exclude in Cargo.toml.");
            remove_literal(table, "exclude");
            if !cargo_workspace_patterns(workspace, "members")?.iter()
                .any(|(_, pattern)| cargo_pattern_matches(pattern, directory))
            {
                push_cargo_member(table, "members", name)?;
            }
        }
        ProjectMembershipChange::Remove { .. } => {
            let covered_by_glob = cargo_workspace_patterns(workspace, "members")?.iter()
                .any(|(entry, pattern)| cargo_member_pattern(entry) && cargo_pattern_matches(pattern, directory));
            let defaults = cargo_workspace_patterns(workspace, "default-members")?;
            ensure!(covered_by_glob || !defaults.iter().any(|(entry, pattern)| {
                cargo_member_pattern(entry) && cargo_pattern_matches(pattern, directory)
            }), "A default-members glob selects this package. Review it in Cargo.toml.");
            remove_literal(table, "members");
            remove_literal(table, "default-members");
            // Exclude it even when there was an explicit entry: Cargo can also
            // enrol an in-tree package through another member's path dependency.
            if !cargo_workspace_patterns(workspace, "exclude")?.iter()
                .any(|(_, pattern)| cargo_excluded(pattern, directory))
            {
                push_cargo_member(table, "exclude", name)?;
            }
        }
    }
    Ok(edited.to_string())
}

fn push_cargo_member(table: &mut dyn toml_edit::TableLike, key: &str, name: &str) -> anyhow::Result<()> {
    use anyhow::Context;
    if !table.contains_key(key) {
        table.insert(key, toml_edit::value(toml_edit::Array::new()));
    }
    table.get_mut(key).and_then(toml_edit::Item::as_array_mut)
        .context("Expected a Cargo workspace path array")?.push(name);
    Ok(())
}

fn validate_cargo_member_package(root: &Path, workspace: &Path, directory: &Path, source: &str) -> anyhow::Result<()> {
    use anyhow::{Context, ensure};
    let candidate: toml::Value = toml::from_str(source)?;
    let package = candidate.get("package").and_then(toml::Value::as_table)
        .context("The selected Cargo manifest does not declare a package")?;
    ensure!(package.get("name").and_then(toml::Value::as_str).is_some() && candidate.get("workspace").is_none(),
        "Choose a package that does not own a separate Cargo workspace");
    let local = root.join(workspace).join(directory);
    if let Some(owner) = package.get("workspace") {
        let owner = owner.as_str().context("Expected a Cargo package workspace path")?;
        ensure!(local.join(owner).canonicalize()? == root.join(workspace),
            "This package belongs to a different Cargo workspace");
    } else {
        for ancestor in directory.ancestors().skip(1).take_while(|dir| !dir.as_os_str().is_empty()) {
            let manifest = workspace.join(ancestor).join("Cargo.toml");
            match std::fs::symlink_metadata(root.join(&manifest)) {
                Ok(_) => {
                    let (_, text) = crate::read_project_manifest(root, &manifest)?;
                    ensure!(toml::from_str::<toml::Value>(&text)?.get("workspace").is_none(),
                        "This package is inside a different Cargo workspace");
                }
                Err(error) if error.kind() == std::io::ErrorKind::NotFound => {}
                Err(error) => return Err(error.into()),
            }
        }
    }
    Ok(())
}

#[cfg(test)]
#[test]
fn cargo_membership_edit_matches_cargo_and_preserves_projects() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path();
    let manifest = Path::new("ws/Cargo.toml");
    let source = concat!(
        "# workspace notes\n[workspace]\n",
        "members = ['crates/*', './crates/first/'] # keep this rule\n",
        "exclude = ['crates/first']\n",
        "default-members = ['crates/first', 'crates/second']\n",
        "resolver = '3'\n",
    );
    std::fs::create_dir(root.join("ws")).unwrap();
    std::fs::write(root.join(manifest), source).unwrap();
    for name in ["first", "second"] {
        let directory = root.join("ws/crates").join(name);
        std::fs::create_dir_all(directory.join("src")).unwrap();
        std::fs::write(directory.join("Cargo.toml"), format!("[package]\nname = '{name}'\nversion = '0.1.0'\n")).unwrap();
        std::fs::write(directory.join("src/lib.rs"), "").unwrap();
    }
    let cargo_members = || {
        let output = std::process::Command::new(env!("CARGO"))
            .current_dir(root)
            .args(["metadata", "--offline", "--no-deps", "--format-version=1", "--manifest-path", "ws/Cargo.toml"])
            .output().unwrap();
        assert!(output.status.success(), "{}", String::from_utf8_lossy(&output.stderr));
        let metadata: serde_json::Value = serde_json::from_slice(&output.stdout).unwrap();
        metadata["workspace_members"].as_array().unwrap().clone()
    };
    let member = "ws/crates/first/Cargo.toml";
    let read = project_membership(root, manifest).unwrap();
    assert!(read.can_edit_members);
    assert!(!project_membership(root, Path::new(member)).unwrap().can_edit_members);
    assert_eq!(read.members.len(), 2);
    assert_eq!(cargo_members().len(), read.members.len());
    let source_of_member = std::fs::read_to_string(root.join(member)).unwrap();
    assert_eq!(cargo_workspace_directory(root, &root.join(member), &source_of_member).unwrap(), root.join("ws"));
    let (before, after) = project_membership_edit(root, manifest, &read.manifest_hash, member,
        ProjectMemberOperation::Remove).unwrap();
    assert_eq!(before, source);
    assert!(after.contains("members = ['crates/*'] # keep this rule"));
    assert!(after.contains("exclude = ['crates/first']"));
    assert!(after.contains("default-members = [ 'crates/second']"));
    assert!(after.starts_with("# workspace notes"));
    assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
    std::fs::write(root.join(manifest), after).unwrap();
    let updated = project_membership(root, manifest).unwrap();
    assert_eq!(updated.members, ["ws/crates/second/Cargo.toml"]);
    let actual = cargo_members();
    assert_eq!(actual.len(), 1);
    assert!(actual[0].as_str().unwrap().contains("/second#"));
    assert!(project_membership_edit(root, manifest, &read.manifest_hash, member,
        ProjectMemberOperation::Add).is_err());
    let (_, restored) = project_membership_edit(root, manifest, &updated.manifest_hash, member,
        ProjectMemberOperation::Add).unwrap();
    std::fs::write(root.join(manifest), restored).unwrap();
    assert_eq!(project_membership(root, manifest).unwrap().members, read.members);
    assert_eq!(cargo_members().len(), 2);
    assert!(root.join("ws/crates/first/src/lib.rs").is_file());
}

fn cargo_manifest_command(root: &Path, path: &Path, source: &str, arguments: &[&str]) -> anyhow::Result<ManifestCommand> {
    let cwd = cargo_workspace_directory(root, path, source)?;
    let path = path.to_str().ok_or_else(|| anyhow::anyhow!("The Cargo manifest path is not UTF-8"))?;
    // Keep suite output readable. Compile and Analyze need the primary spans
    // emitted in Cargo's structured diagnostic records.
    let message_format = if arguments.first() == Some(&"test") { "--message-format=short" }
        else { "--message-format=json,json-diagnostic-short" };
    let argv = std::iter::once("cargo").chain(arguments.iter().copied())
        .chain(["--manifest-path", path, message_format, "--color=never"])
        .map(str::to_owned).collect();
    Ok(ManifestCommand { cwd, argv, env: Vec::new(), input: None })
}

fn cargo_workspace_command(
    root: &Path, path: &Path, source: &str, arguments: &[&str],
) -> anyhow::Result<ManifestCommand> {
    let manifest: toml::Value = toml::from_str(source)?;
    let mut arguments = arguments.to_vec();
    if manifest.get("workspace").is_some() {
        arguments.push("--workspace");
    }
    cargo_manifest_command(root, path, source, &arguments)
}

fn cargo_audit(root: &Path, manifest: &Path, source: &str) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = cargo_workspace_directory(root, manifest, source)?;
    let lock = cargo_saved_lockfile(&cwd)?.context("Create Cargo.lock before auditing this workspace")?;
    let file = lock.to_str().context("The Cargo lockfile path is not UTF-8")?;
    // An explicit --file keeps cargo-audit on the saved lockfile even when
    // that file disappears before the command starts.
    let argv = ["cargo", "audit", "--file", file].map(str::to_owned).to_vec();
    Ok((cwd, argv).into())
}

fn cargo_format_check(root: &Path, path: &Path, source: &str) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = cargo_workspace_directory(root, path, source)?;
    let directory = path.parent().context("The Cargo manifest has no parent")?;
    let manifest_path = path.to_str().context("The Cargo manifest path is not UTF-8")?;
    let mut argv = ["cargo", "fmt", "--manifest-path", manifest_path, "--check"]
        .map(str::to_owned).to_vec();
    for member in cargo_members(path, source)? {
        let (_, member_source) = crate::read_project_manifest(root, &directory.join(member))?;
        let manifest: toml::Value = toml::from_str(&member_source)?;
        let package = cargo_literal_package(&manifest).context("A saved Cargo member does not name a literal package")?;
        argv.extend(["--package".into(), package.into()]);
    }
    Ok((cwd, argv).into())
}

// Pack takes its identity from the selected saved package. An explicit
// literal selector keeps the workspace's default-members out of the request.
// Cargo performs its normal archive verification in the package staging area.
fn cargo_manifest_pack(
    root: &Path, path: &Path, source: &str, _: Option<&ProjectBuildConfiguration>,
) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = cargo_workspace_directory(root, path, source)?;
    let manifest: toml::Value = toml::from_str(source)?;
    let package = cargo_literal_package(&manifest).context("The saved Cargo manifest does not name a literal package")?;
    let path = path.to_str().context("The Cargo manifest path is not UTF-8")?;
    let mut argv = ["cargo", "package", "--manifest-path", path, "--allow-dirty", "--color=never"]
        .map(str::to_owned).to_vec();
    argv.push(format!("--package={package}"));
    Ok((cwd, argv).into())
}

fn cargo_literal_package(manifest: &toml::Value) -> Option<&str> {
    manifest.get("package").and_then(|table| table.get("name")).and_then(toml::Value::as_str)
        .filter(|name| !name.is_empty() && !name.starts_with('-')
            && name.chars().all(|c| c.is_alphanumeric() || matches!(c, '-' | '_')))
}

#[cfg(test)]
#[test]
fn cargo_test_and_analysis_bind_workspace_and_package_scopes() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let workspace = Path::new("Cargo.toml");
    let member = Path::new("with spaces/Cargo.toml");
    let source = "[workspace]\nmembers = ['first', 'with spaces']\ndefault-members = ['first']\n";
    std::fs::write(root.join(workspace), source).unwrap();
    for (directory, name) in [("first", "primary"), ("with spaces", "peer")] {
        std::fs::create_dir(root.join(directory)).unwrap();
        std::fs::write(root.join(directory).join("Cargo.toml"), format!("[package]\nname = '{name}'\n")).unwrap();
    }

    for (manifest, flags) in [(workspace, &["--no-fail-fast", "--workspace"][..]), (member, &["--no-fail-fast"][..])] {
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_test);
        assert_eq!(reading.coverage, Some(ProjectCoverageTarget {
            path: manifest.to_str().unwrap().into(),
            language: "rust",
        }));
        let command = project_members_build_operation(&root, manifest, &reading.manifest_hash, None, ProjectBuildOperation::Test).unwrap();
        assert_eq!(command.cwd, root);
        assert_eq!(&command.argv[..2], ["cargo", "test"]);
        assert_eq!(&command.argv[2..2 + flags.len()], flags);
        assert!(command.argv.windows(2).any(|args| args == ["--manifest-path", root.join(manifest).to_str().unwrap()]));
        assert!(reading.can_analyze);
        let analyze = project_members_build_operation(&root, manifest, &reading.manifest_hash, None, ProjectBuildOperation::Analyze).unwrap();
        let mut arguments = vec!["cargo", "clippy", "--all-targets"];
        if manifest == workspace { arguments.push("--workspace"); }
        let path = root.join(manifest);
        arguments.extend(["--manifest-path", path.to_str().unwrap(), "--message-format=json,json-diagnostic-short", "--color=never"]);
        assert_eq!(analyze.argv, arguments);
        assert_eq!(analyze.cwd, root);
        let formatting = ProjectBuildConfiguration {
            configuration: "Formatting".into(), platform: "rustfmt".into(), framework: None,
        };
        let check = project_members_build_operation(&root, manifest, &reading.manifest_hash,
            Some(&formatting), ProjectBuildOperation::Analyze).unwrap();
        let mut arguments = vec!["cargo", "fmt", "--manifest-path", path.to_str().unwrap(), "--check"];
        if manifest == workspace { arguments.extend(["--package", "primary"]); }
        arguments.extend(["--package", "peer"]);
        assert_eq!(check.argv, arguments);
        assert_eq!(check.cwd, root);
    }

    let reading = project_membership(&root, workspace).unwrap();
    std::fs::remove_file(root.join(member)).unwrap();
    assert!(project_members_build_operation(&root, workspace, &reading.manifest_hash, None, ProjectBuildOperation::Test).is_err());
    assert!(project_members_build_operation(&root, workspace, &reading.manifest_hash, None, ProjectBuildOperation::Analyze).is_err());
    std::fs::write(root.join(workspace), "[workspace]\nmembers = []\n").unwrap();
    assert!(!project_membership(&root, workspace).unwrap().can_test);
}

#[cfg(test)]
#[test]
fn cargo_pack_targets_only_the_saved_workspace_package() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let workspace = Path::new("Cargo.toml");
    let member = Path::new("member/Cargo.toml");
    let source = "[package]\nname = 'example-kit'\nversion = '1.2.3'\n";
    std::fs::create_dir(root.join("member")).unwrap();
    std::fs::write(root.join(workspace), "[workspace]\nmembers = ['member']\n").unwrap();
    std::fs::write(root.join(member), source).unwrap();
    assert!(!project_membership(&root, workspace).unwrap().can_pack);
    let reading = project_membership(&root, member).unwrap();
    assert!(reading.can_pack);
    let command = project_members_build_operation(&root, member, &reading.manifest_hash, None, ProjectBuildOperation::Pack).unwrap();
    assert_eq!(command.cwd, root);
    assert_eq!(command.argv, ["cargo", "package", "--manifest-path", root.join(member).to_str().unwrap(),
        "--allow-dirty", "--color=never", "--package=example-kit"]);
    std::fs::write(root.join(member), source.replace("example-kit", "example*")).unwrap();
    assert!(!project_membership(&root, member).unwrap().can_pack);
    assert!(project_members_build_operation(&root, member, &reading.manifest_hash, None, ProjectBuildOperation::Pack).is_err());
}

fn cargo_build_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    #[derive(serde::Deserialize)]
    #[serde(tag = "reason")]
    enum CargoMessage {
        #[serde(rename = "compiler-message")]
        Compiler { message: CompilerMessage },
    }

    #[derive(serde::Deserialize)]
    struct CompilerMessage {
        level: String,
        code: Option<CompilerCode>,
        message: String,
        spans: Vec<CompilerSpan>,
    }

    #[derive(serde::Deserialize)]
    struct CompilerCode {
        code: String,
    }

    #[derive(serde::Deserialize)]
    struct CompilerSpan {
        file_name: String,
        line_start: u32,
        column_start: u32,
        line_end: u32,
        column_end: u32,
        is_primary: bool,
    }

    static SHORT: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^(.+?):(\d+):(\d+): (error|warning)(?:\[([^\]]+)\])?: (.+)$").unwrap()
    });
    let mut rows = rustfmt_diagnostics(output).take(512).collect::<std::collections::BTreeSet<_>>();
    if rows.len() == 512 { return rows.into_iter().collect(); }
    // Cargo's progress line can end with a carriage return just before a lint.
    for line in output.split(['\r', '\n']) {
        if let Ok(CargoMessage::Compiler { message }) = serde_json::from_str(line) {
            if !matches!(message.level.as_str(), "error" | "warning") { continue; }
            let code = message.code.as_ref().map_or("", |code| code.code.as_str());
            for span in message.spans.into_iter().filter(|span| span.is_primary) {
                if span.line_start == 0 || span.column_start == 0 { continue; }
                rows.insert(BuildDiagnostic {
                    path: span.file_name, line: span.line_start, column: span.column_start,
                    column_unit: BuildColumnUnit::UnicodeScalar,
                    end: Some(BuildDiagnosticEnd::Position { line: span.line_end, column: span.column_end }),
                    severity: message.level.clone(), code: code.into(), message: message.message.clone(),
                });
                if rows.len() == 512 { return rows.into_iter().collect(); }
            }
        } else if let Some(record) = SHORT.captures(line) {
            let (Ok(line), Ok(column)) = (record[2].parse(), record[3].parse()) else { continue };
            rows.insert(BuildDiagnostic {
                path: record[1].into(), line, column, column_unit: BuildColumnUnit::UnicodeScalar, end: None,
                severity: record[4].into(), code: record.get(5).map_or("", |code| code.as_str()).into(),
                message: record[6].into(),
            });
            if rows.len() == 512 { break; }
        }
    }
    rows.into_iter().collect()
}

// Rustfmt announces a hunk at the start of its context. Count unchanged
// lines to place the Problems link on the first line that differs.
fn rustfmt_diagnostics(output: &str) -> impl Iterator<Item = BuildDiagnostic> + '_ {
    let mut hunk = None;
    output.lines().filter_map(move |line| {
        if let Some(header) = line.strip_prefix("Diff in ") {
            hunk = header.strip_suffix(':').and_then(|header| header.rsplit_once(':'))
                .and_then(|(path, line)| Some((path, line.parse::<u32>().ok()?)))
                .filter(|(path, line)| Path::new(path).is_absolute() && *line > 0);
            return None;
        }
        let (path, number) = hunk?;
        if line.starts_with(' ') {
            hunk = number.checked_add(1).map(|number| (path, number));
            return None;
        }
        hunk = None;
        if !line.starts_with(['-', '+']) { return None; }
        Some(BuildDiagnostic {
            path: path.into(), line: number, column: 1, column_unit: BuildColumnUnit::Utf16,
            end: None, severity: "info".into(), code: "rustfmt".into(),
            message: "Rust formatting differs from rustfmt. See the diff in the terminal.".into(),
        })
    })
}

#[cfg(test)]
#[test]
fn cargo_formatting_points_to_the_first_changed_line() {
    let file = if cfg!(windows) { r"C:\peer tools\lib.rs" } else { "/peer tools/lib.rs" };
    let output = format!("Diff in {file}:1:\n // heading\n \n-pub fn x(){{}}\n+pub fn x() {{}}\n");
    let rows = project_build_diagnostics(Path::new("Cargo.toml"), &output).unwrap();
    assert_eq!(rows.len(), 1);
    assert_eq!((&*rows[0].path, rows[0].line, &*rows[0].code), (file, 3, "rustfmt"));
}

#[cfg(test)]
#[test]
fn cargo_analysis_diagnostics_read_lints_after_terminal_progress() {
    let output = "    Building [>      ] 1/5\rpeer tools/tests/quality.rs:2:39: warning: unneeded return statement\r\n";
    let rows = project_build_diagnostics(Path::new("Cargo.toml"), output).unwrap();
    assert_eq!(rows.len(), 1);
    assert_eq!((&*rows[0].path, rows[0].line, rows[0].column), ("peer tools/tests/quality.rs", 2, 39));
    assert_eq!(rows[0].column_unit, BuildColumnUnit::UnicodeScalar);
}

fn cargo_dependencies(_: &std::path::Path, source: &str) -> anyhow::Result<Vec<ProjectPackage>> {
    let manifest: toml::Value = toml::from_str(source)?;
    let mut packages = Vec::new();
    let mut emitted_bytes = 0;
    let mut collect = |scope: &toml::Value, target: Option<&str>, workspace: bool| -> anyhow::Result<()> {
        for (key, usage) in [
            ("dependencies", None),
            ("dev-dependencies", Some("Development")),
            ("build-dependencies", Some("Build")),
        ] {
            let Some(entries) = scope.get(key).and_then(toml::Value::as_table) else { continue };
            for (name, entry) in entries {
                let requirement = entry.as_str().or_else(|| entry.get("version").and_then(toml::Value::as_str));
                let mut conditions = Vec::new();
                conditions.extend(usage.map(str::to_owned));
                conditions.extend(target.map(str::to_owned));
                if workspace {
                    conditions.push("Workspace dependency".into());
                } else if entry.get("workspace").and_then(toml::Value::as_bool) == Some(true) {
                    conditions.push("Inherited from workspace".into());
                }
                if let Some(package) = entry.get("package").and_then(toml::Value::as_str) {
                    conditions.push(format!("Package: {package}"));
                }
                emitted_bytes += name.len() + requirement.map_or(0, str::len)
                    + conditions.iter().map(String::len).sum::<usize>();
                anyhow::ensure!(packages.len() < 4096 && emitted_bytes <= 2_097_152,
                    "Cargo dependency declarations exceed the inspection limit");
                packages.push(ProjectPackage {
                    name: name.clone(), requirement: requirement.map(str::to_owned), conditions,
                });
            }
        }
        Ok(())
    };
    collect(&manifest, None, false)?;
    if let Some(workspace) = manifest.get("workspace") {
        collect(workspace, None, true)?;
    }
    if let Some(targets) = manifest.get("target").and_then(toml::Value::as_table) {
        for (target, scope) in targets {
            collect(scope, Some(target), false)?;
        }
    }
    Ok(packages)
}

fn edit_cargo_dependency(
    _: &std::path::Path,
    path: &std::path::Path,
    source: &str,
    change: &PackageEdit,
) -> anyhow::Result<String> {
    use anyhow::{Context, ensure};
    let name = match change {
        PackageEdit::Set { name, .. } | PackageEdit::Remove { name } => name,
    };
    ensure!(!name.is_empty() && name.len() <= 128
        && name.bytes().all(|byte| byte.is_ascii_alphanumeric() || matches!(byte, b'-' | b'_')),
        "Enter a literal Cargo dependency name");
    let doc = toml_edit::Document::parse(source)?;
    ensure!(doc.get("package").is_some(), "Choose a Cargo package manifest");
    let table = doc.get("dependencies");
    let entry = table.and_then(toml_edit::Item::as_table_like)
        .and_then(|table| table.get_key_value(name));
    let (range, replacement) = match change {
        PackageEdit::Set { version, .. } => {
            ensure!(version.len() <= 128, "Cargo version requirement is too long");
            semver::VersionReq::parse(version).context("Enter a valid Cargo version requirement")?;
            let value = serde_json::to_string(version)?;
            if let Some((_, item)) = entry {
                let version = if item.as_str().is_some() { item }
                    else { item.get("version").context("Edit this inherited or unversioned dependency directly")? };
                ensure!(version.as_str().is_some(), "Expected a string version requirement");
                (version.span().context("Cargo dependency version has no source position")?, value)
            } else {
                let matches = cargo_dependencies(path, source)?.into_iter().any(|entry| entry.name == *name);
                ensure!(!matches, "This name is already declared in another Cargo dependency scope");
                let nl = if source.contains("\r\n") { "\r\n" } else { "\n" };
                let line = format!("{name} = {value}{nl}");
                if let Some(table) = table {
                    let start = table.as_table().and_then(toml_edit::Table::span)
                        .context("Add dependencies directly to this nonstandard Cargo table")?.start;
                    ensure!(source[start..].starts_with("[dependencies]"),
                        "Add dependencies directly to this nonstandard Cargo table");
                    match source[start..].find('\n') {
                        Some(offset) => (start + offset + 1..start + offset + 1, line),
                        None => (source.len()..source.len(), format!("{nl}{line}")),
                    }
                } else {
                    let gap = if source.ends_with('\n') { "" } else { nl };
                    (source.len()..source.len(), format!("{gap}{nl}[dependencies]{nl}{line}"))
                }
            }
        }
        PackageEdit::Remove { .. } => {
            let (key, item) = entry.context("The package has no direct dependency with this name")?;
            ensure!(table.and_then(toml_edit::Item::as_table).is_some() && item.is_value(),
                "Remove this dependency directly from its Cargo table");
            let start = key.span().context("Cargo dependency key has no source position")?.start;
            let end = item.span().context("Cargo dependency value has no source position")?.end;
            let line = source[..start].rfind('\n').map_or(0, |index| index + 1);
            let tail = source[end..].find('\n').map_or(source.len(), |index| end + index + 1);
            ensure!(source[line..start].trim().is_empty()
                && (source[end..tail].trim().is_empty() || source[end..tail].trim_start().starts_with('#')),
                "Remove this dependency directly from its Cargo table");
            (line..tail, String::new())
        }
    };
    let mut after = source.to_owned();
    after.replace_range(range, &replacement);
    toml_edit::Document::parse(after.as_str()).context("The proposed Cargo manifest is invalid")?;
    Ok(after)
}

fn cargo_workspace_directory(
    root: &std::path::Path,
    manifest: &std::path::Path,
    source: &str,
) -> anyhow::Result<std::path::PathBuf> {
    use anyhow::{Context, ensure};
    let local = manifest.parent().context("Cargo manifest has no parent")?;
    let doc: toml::Value = toml::from_str(source)?;
    if doc.get("workspace").is_some() {
        return Ok(local.to_owned());
    }
    let explicit = doc.get("package").and_then(|package| package.get("workspace"))
        .and_then(toml::Value::as_str);
    if let Some(relative) = explicit {
        let directory = local.join(relative).canonicalize()?;
        ensure!(directory.starts_with(root), "Cargo workspace is outside the open folder");
        let (_, workspace) = crate::read_project_manifest(root, &directory.join("Cargo.toml"))?;
        ensure!(toml::from_str::<toml::Value>(&workspace)?.get("workspace").is_some(),
            "The selected Cargo workspace has no workspace table");
        return Ok(directory);
    }

    for directory in local.ancestors().skip(1).take_while(|dir| dir.starts_with(root)) {
        let parent = directory.join("Cargo.toml");
        match std::fs::symlink_metadata(&parent) {
            Ok(_) => {}
            Err(error) if error.kind() == std::io::ErrorKind::NotFound => continue,
            Err(error) => return Err(error.into()),
        }
        let (_, text) = crate::read_project_manifest(root, &parent)?;
        let doc: toml::Value = toml::from_str(&text)?;
        let Some(workspace) = doc.get("workspace") else { continue };
        let member = local.strip_prefix(directory)?;
        let entries = cargo_workspace_patterns(workspace, "members")?;
        let explicitly_listed = entries.iter().any(|(entry, _)| {
            !cargo_member_pattern(entry) && Path::new(entry) == member
        });
        let matched_by_pattern = entries.iter().any(|(entry, pattern)| {
            cargo_member_pattern(entry) && cargo_pattern_matches(pattern, member)
        });
        let excluded = cargo_workspace_patterns(workspace, "exclude")?.iter()
            .any(|(_, pattern)| cargo_excluded(pattern, member));
        if explicitly_listed || (matched_by_pattern && !excluded) {
            return Ok(directory.to_owned());
        }
        break;
    }
    Ok(local.to_owned())
}

fn cargo_check_updates(root: &Path, manifest: &Path, source: &str) -> anyhow::Result<Option<ManifestCommand>> {
    let cwd = cargo_workspace_directory(root, manifest, source)?;
    // In the absence of a lockfile Cargo can generate one even with
    // --dry-run. --locked prevents creation without suppressing the preview.
    let mut command = restore_with_manifest(manifest, &["cargo", "update", "--dry-run", "--locked", "--manifest-path"])?;
    command.cwd = cwd;
    Ok(Some(command))
}

// Cargo previews revisions of the existing workspace lock, even when the
// request starts from a member. Inline rows are lockfile changes rather than
// suggestions to rewrite a member's dependency requirement.
fn cargo_update_report_command(root: &Path, manifest: &Path, source: &str) -> anyhow::Result<Option<ManifestCommand>> {
    let Some(mut command) = cargo_check_updates(root, manifest, source)? else { return Ok(None) };
    if cargo_saved_lockfile(&command.cwd)?.is_none() { return Ok(None); }
    command.argv.extend(["--color", "never", "--verbose"].map(str::to_owned));
    Ok(Some(command))
}

fn read_cargo_update_report(_: &Path, _: &Path, bytes: &[u8]) -> anyhow::Result<Vec<PackageUpdate>> {
    let output = std::str::from_utf8(bytes)?;
    anyhow::ensure!(output.lines().any(|line| line.trim() == "warning: not updating lockfile due to dry run"),
        "Cargo did not return a recognized lockfile preview. Check in Terminal for details");
    let mut updates = Vec::new();
    for line in output.lines().map(str::trim) {
        let Some((action, rest)) = line.split_once(' ') else { continue };
        if !matches!(action, "Updating" | "Downgrading" | "Adding" | "Removing") { continue; }
        let Some((name, change)) = rest.split_once(' ') else { continue };
        if action == "Updating" && !change.starts_with('v') {
            // Cargo also uses Updating for Git checkout and registry progress.
            continue;
        }
        anyhow::ensure!(!name.is_empty()
            && name.bytes().all(|byte| byte.is_ascii_alphanumeric() || b"-_".contains(&byte))
            && change.split_whitespace().next().and_then(|value| value.strip_prefix('v'))
                .is_some_and(|version| semver::Version::parse(version).is_ok()),
            "Cargo reported an unrecognized package change. Check in Terminal for details");
        let (resolved, latest, target) = match action {
            "Adding" => ("Not locked", change, "Cargo.lock addition"),
            "Removing" => (change, "Removed", "Cargo.lock removal"),
            _ => {
                let (from, to) = change.split_once(" -> ").filter(|(_, to)| !to.is_empty())
                    .ok_or_else(|| anyhow::anyhow!("Cargo reported an unrecognized version change. Check in Terminal for details"))?;
                (from, to, "Cargo.lock preview")
            }
        };
        updates.push(PackageUpdate {
            name: name.into(), resolved: resolved.into(), latest: latest.into(), target: target.into(),
            case_sensitive_name: true, transitive: false, review_name: None, review_manifest: None,
        });
    }
    Ok(updates)
}

fn cargo_saved_lockfile(workspace: &Path) -> anyhow::Result<Option<std::path::PathBuf>> {
    let lock = workspace.join("Cargo.lock");
    match lock.symlink_metadata() {
        Ok(metadata) => anyhow::ensure!(metadata.is_file() && lock.canonicalize()? == lock,
            "Cargo.lock must be an ordinary workspace file"),
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => return Ok(None),
        Err(error) => return Err(error.into()),
    }
    Ok(Some(lock))
}

fn cargo_locked_packages(
    root: &std::path::Path, manifest: &std::path::Path, source: &str,
) -> anyhow::Result<Option<(std::path::PathBuf, Vec<ResolvedPackage>)>> {
    use std::io::Read;
    use anyhow::Context;
    let workspace = cargo_workspace_directory(root, manifest, source)?;
    let Some(lock) = cargo_saved_lockfile(&workspace)? else { return Ok(None) };
    let mut text = String::new();
    const LIMIT: u64 = 8 * 1024 * 1024;
    std::fs::File::open(&lock)?.take(LIMIT + 1).read_to_string(&mut text)?;
    anyhow::ensure!(text.len() as u64 <= LIMIT, "Cargo.lock exceeds the inspection limit");
    let report: toml::Value = toml::from_str(&text)?;
    let Some(entries) = report.get("package") else { return Ok(Some((lock, Vec::new()))) };
    let entries = entries.as_array().context("Cargo.lock has an invalid package list")?;
    anyhow::ensure!(entries.len() <= 20_000, "Cargo.lock contains too many packages");
    // Cargo shortens dependency IDs when name or name/version is unique.
    // Retain the source on the resolved row so reverse links use the same ID.
    let mut identities = std::collections::BTreeMap::new();
    let mut by_name = std::collections::HashMap::new();
    let mut by_version = std::collections::HashMap::new();
    for entry in entries {
        let name = entry.get("name").and_then(toml::Value::as_str).context("Locked package has no name")?;
        let version = entry.get("version").and_then(toml::Value::as_str).context("Locked package has no version")?;
        let source = entry.get("source").map(|value| value.as_str().context("Invalid locked package source")).transpose()?;
        let identity = (name, version, source);
        anyhow::ensure!(identities.insert(identity, entry).is_none(), "Duplicate locked package identity");
        by_name.entry(name).and_modify(|version| *version = None).or_insert(Some(identity));
        by_version.entry((name, version)).and_modify(|version| *version = None).or_insert(Some(identity));
    }
    let mut packages = Vec::with_capacity(identities.len());
    let mut edges = 0;
    let mut output_bytes = 0;
    for (&(name, version, source), entry) in &identities {
        let mut dependencies = Vec::new();
        if let Some(declared) = entry.get("dependencies") {
            for reference in declared.as_array().context("Invalid locked dependency list")? {
                let reference = reference.as_str().context("Invalid locked dependency identity")?;
                let mut parts = reference.splitn(3, ' ');
                let dependency = parts.next().filter(|name| !name.is_empty()).context("Empty locked dependency identity")?;
                let resolved = match (parts.next(), parts.next()) {
                    (None, None) => by_name.get(dependency).copied().flatten(),
                    (Some(version), None) => by_version.get(&(dependency, version)).copied().flatten(),
                    (Some(version), Some(source)) => source.strip_prefix('(').and_then(|source| source.strip_suffix(')'))
                        .map(|source| (dependency, version, Some(source)))
                        .filter(|identity| identities.contains_key(identity)),
                    (None, Some(_)) => None,
                };
                let (version, source) = resolved.map_or((None, None), |(_, version, source)| (Some(version), source));
                edges += 1;
                output_bytes += dependency.len() + version.map_or(0, str::len) + source.map_or(0, str::len);
                anyhow::ensure!(edges <= 100_000 && output_bytes <= LIMIT as usize,
                    "Locked dependencies exceed the inspection limit");
                dependencies.push(crate::ResolvedPackageDependency {
                    name: dependency.into(), requirement: None,
                    version: version.map(str::to_owned), source: source.map(str::to_owned),
                });
            }
        }
        packages.push(ResolvedPackage {
            direct: None,
            name: name.into(), version: version.into(), target: None, source: source.map(str::to_owned),
            dependencies: Some(dependencies),
        });
    }
    if let Some((name, version)) = cargo_lock_root(root, &workspace, source) {
        let roles = cargo_lock_roles(&packages, &name, &version);
        for (package, direct) in packages.iter_mut().zip(roles) {
            package.direct = direct;
        }
    }
    Ok(Some((lock, packages)))
}

fn cargo_lock_root(root: &Path, workspace: &Path, source: &str) -> Option<(String, String)> {
    let manifest: toml::Value = toml::from_str(source).ok()?;
    let name = cargo_literal_package(&manifest)?.to_owned();
    let version = match manifest.get("package")?.get("version") {
        Some(toml::Value::String(version)) => version.clone(),
        Some(value) if value.get("workspace").and_then(toml::Value::as_bool) == Some(true) => {
            let (_, source) = read_project_manifest(root, &workspace.join("Cargo.toml")).ok()?;
            let workspace: toml::Value = toml::from_str(&source).ok()?;
            workspace.get("workspace")?.get("package")?.get("version")?.as_str()?.to_owned()
        }
        None => "0.0.0".to_owned(),
        _ => return None,
    };
    Some((name, version))
}

// Keep the workspace lockfile visible. Assign roles only to the selected
// crate's reachable dependencies, using resolved IDs rather than package names.
fn cargo_lock_roles(packages: &[ResolvedPackage], name: &str, version: &str) -> Vec<Option<bool>> {
    let mut roles = vec![None; packages.len()];
    let indexes = packages.iter().enumerate().map(|(index, package)| {
        ((package.name.as_str(), package.version.as_str(), package.source.as_deref()), index)
    }).collect::<std::collections::HashMap<_, _>>();
    let Some(&root) = indexes.get(&(name, version, None)) else { return roles };
    let edges = |index: usize| packages[index].dependencies.iter().flatten();
    let resolve = |edge: &crate::ResolvedPackageDependency| {
        indexes.get(&(edge.name.as_str(), edge.version.as_deref()?, edge.source.as_deref())).copied()
    };

    let uncertain = edges(root).filter(|edge| resolve(edge).is_none())
        .map(|edge| edge.name.as_str()).collect::<std::collections::HashSet<_>>();
    let mut pending = edges(root).filter_map(resolve).filter(|&index| index != root)
        .collect::<Vec<_>>();
    for &index in &pending {
        roles[index] = Some(true);
    }
    let mut visited = vec![false; packages.len()];
    visited[root] = true;
    while let Some(index) = pending.pop() {
        if std::mem::replace(&mut visited[index], true) { continue; }
        if roles[index].is_none() && !uncertain.contains(packages[index].name.as_str()) {
            roles[index] = Some(false);
        }
        pending.extend(edges(index).filter_map(resolve).filter(|&next| !visited[next]));
    }
    roles
}

#[cfg(test)]
mod cargo_package_tests {
    use crate::{PackageRestoreReading, project_package_restore, project_packages};
    use std::path::Path;

    #[test]
    fn cargo_project_build_routes_only_cargo_manifests_and_reads_members() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("Cargo.toml");
        let source = "[workspace]\nmembers = ['crates/*']\nexclude = ['crates/skipped']\n";
        std::fs::write(root.join(manifest), source).unwrap();
        for member in ["app", "skipped"] {
            let folder = root.join("crates").join(member);
            std::fs::create_dir_all(&folder).unwrap();
            std::fs::write(folder.join(manifest), format!("[package]\nname = '{member}'\nversion = '0.1.0'\n")).unwrap();
        }
        assert!(!super::PLUGIN.interfaces.iter().any(|interface| match interface {
            crate::Interface::ProjectMembers { matches_name, extensions, .. } =>
                matches_name("pyproject.toml") || extensions.contains(&"toml"),
            _ => false,
        }));
        let reading = crate::project_membership(&root, manifest).unwrap();
        assert_eq!(reading.members, ["crates/app/Cargo.toml"]);
        assert!(!root.join("Cargo.lock").exists());
        let command = crate::project_members_build(&root, manifest, &reading.manifest_hash, None).unwrap();
        assert_eq!(command.cwd, root);
        assert_eq!(&command.argv[4..], ["--message-format=json,json-diagnostic-short", "--color=never"]);
        let member = Path::new("crates/app/Cargo.toml");
        let reading = crate::project_membership(&root, member).unwrap();
        assert_eq!(reading.members, ["crates/app/Cargo.toml"]);
        assert_eq!(crate::project_members_build(&root, member, &reading.manifest_hash, None).unwrap().cwd, root);
        std::fs::write(root.join(manifest), "[workspace]\nmembers = ['../outside']\n").unwrap();
        assert!(crate::project_membership(&root, manifest).is_err());
    }

    #[test]
    fn cargo_update_check_uses_the_selected_manifest_and_its_workspace() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let workspace = Path::new("Cargo.toml");
        let member = Path::new("with spaces/Cargo.toml");
        let source = "[package]\nname = 'app'\nversion = '1.0.0'\n";
        std::fs::create_dir_all(root.join("with spaces/src")).unwrap();
        std::fs::write(root.join("with spaces/src/lib.rs"), "").unwrap();
        std::fs::write(root.join(workspace), "[workspace]\nmembers = ['with spaces']\nresolver = '3'\n").unwrap();
        std::fs::write(root.join(member), source).unwrap();

        for manifest in [workspace, member] {
            let reading = project_packages(&root, manifest).unwrap();
            assert!(reading.can_check_updates);
            let command = crate::project_package_check_updates(&root, manifest, &reading.manifest_hash).unwrap();
            assert_eq!(command.cwd, root);
            assert_eq!(command.argv, ["cargo", "update", "--dry-run", "--locked", "--manifest-path",
                root.join(manifest).to_str().unwrap()]);
            let output = std::process::Command::new(env!("CARGO")).args(&command.argv[1..]).arg("--offline")
                .current_dir(command.cwd).output().unwrap();
            assert!(!output.status.success() && String::from_utf8_lossy(&output.stderr).contains("--locked"));
            assert!(!root.join("Cargo.lock").exists());
        }
        let reading = project_packages(&root, member).unwrap();
        std::fs::write(root.join(member), format!("{source}# Updated after inspection\n")).unwrap();
        assert!(crate::project_package_check_updates(&root, member, &reading.manifest_hash).is_err());
        assert!(!root.join("Cargo.lock").exists());
        let reading = project_packages(&root, member).unwrap();
        assert!(!reading.can_read_updates);
        std::fs::write(root.join("Cargo.lock"), "version = 4\n").unwrap();
        assert!(project_packages(&root, member).unwrap().can_read_updates);
        let (report, provider) = crate::project_package_update_report(&root, member, &reading.manifest_hash).unwrap();
        assert_eq!(report.cwd, root);
        assert_eq!(&report.argv[report.argv.len()-3..], ["--color", "never", "--verbose"]);
        assert!(provider.report_on_stderr);
    }

    #[test]
    fn cargo_audit_from_a_member_reads_only_an_existing_workspace_lockfile() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let member = Path::new("member/Cargo.toml");
        std::fs::create_dir(root.join("member")).unwrap();
        std::fs::write(root.join("Cargo.toml"), "[workspace]\nmembers = ['member']\n").unwrap();
        std::fs::write(root.join(member), "[package]\nname = 'member'\nversion = '1.0.0'\n").unwrap();
        for manifest in [Path::new("Cargo.toml"), member] {
            let reading = crate::project_membership(&root, manifest).unwrap();
            let choice = reading.analyze_configurations.as_ref().unwrap().iter()
                .find(|choice| choice.configuration == "Workspace package vulnerabilities").unwrap();
            let plan = || crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
                Some(choice), crate::ProjectBuildOperation::Analyze);
            let lock = root.join("Cargo.lock");
            assert!(plan().is_err());
            std::fs::write(&lock, "version = 4\n").unwrap();
            let command = plan().unwrap();
            assert_eq!(command.cwd, root);
            assert_eq!(command.argv, ["cargo", "audit", "--file", lock.to_str().unwrap()]);
            assert_eq!(std::fs::read_to_string(&lock).unwrap(), "version = 4\n");
            std::fs::remove_file(lock).unwrap();
        }
    }

    #[test]
    fn cargo_inline_lockfile_preview_keeps_git_revisions_and_all_change_kinds() {
        let manifest = Path::new("Cargo.toml");
        let bytes = br#"
            Updating crates.io index
            Updating git repository `https://example.org/git`
             Locking 3 packages
            Updating git-crate v1.0.0 (https://example.org/git#11111111) -> #22222222
         Downgrading registry-crate v2.1.0 -> v2.0.0
              Adding other v1.0.0
            Removing obsolete v0.3.2
           Unchanged held v1.0.0 (available: v2.0.0)
warning: not updating lockfile due to dry run
"#;
        let rows = super::read_cargo_update_report(manifest, Path::new("."), bytes).unwrap();
        let changes = rows.iter().map(|row| (row.name.as_str(), row.resolved.as_str(), row.latest.as_str())).collect::<Vec<_>>();
        assert_eq!(changes, [
            ("git-crate", "v1.0.0 (https://example.org/git#11111111)", "#22222222"),
            ("registry-crate", "v2.1.0", "v2.0.0"),
            ("other", "Not locked", "v1.0.0"),
            ("obsolete", "v0.3.2", "Removed"),
        ]);
        assert!(super::read_cargo_update_report(manifest, Path::new("."), b"Locking 1 package").is_err());
        assert!(super::read_cargo_update_report(manifest, Path::new("."),
            b"Locking 0 packages\nwarning: not updating lockfile due to dry run\n").unwrap().is_empty());
    }

    #[test]
    fn cargo_project_build_collects_real_member_compiler_output() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("crates/app/Cargo.toml");
        std::fs::create_dir_all(root.join("crates/app/src")).unwrap();
        std::fs::write(root.join("Cargo.toml"), "[workspace]\nmembers = ['crates/*']\nresolver = '3'\n").unwrap();
        std::fs::write(root.join(manifest), "[package]\nname = 'app'\nversion = '0.1.0'\nedition = '2024'\n").unwrap();
        std::fs::write(root.join("crates/app/src/main.rs"), "fn main(){ let _ = \"😀\"; missing(); }\n").unwrap();
        let reading = crate::project_membership(&root, manifest).unwrap();
        let command = crate::project_members_build(&root, manifest, &reading.manifest_hash, None).unwrap();
        let output = std::process::Command::new(env!("CARGO")).args(&command.argv[1..]).arg("--offline")
            .current_dir(command.cwd).output().unwrap();
        assert!(!output.status.success());
        let output = String::from_utf8(output.stdout).unwrap();
        let diagnostics = crate::project_build_diagnostics(manifest, &output).unwrap();
        assert!(diagnostics.iter().any(|row| row.path == "crates/app/src/main.rs"
            && row.code == "E0425" && row.line == 1 && row.column == 25
            && row.end == Some(crate::BuildDiagnosticEnd::Position { line: 1, column: 32 })), "{output}");
    }

    #[test]
    fn cargo_project_build_parses_short_compiler_diagnostics() {
        let error = "crate/src/main.rs:1:25: error[E0425]: cannot find function";
        let output = format!("{error}\r\n{error}\nerror: could not compile demo");
        let rows = crate::project_build_diagnostics(Path::new("Cargo.toml"), &output).unwrap();
        assert_eq!(rows.len(), 1);
        let row = &rows[0];
        assert_eq!((&*row.path, row.line, row.column, &*row.code), ("crate/src/main.rs", 1, 25, "E0425"));
        assert_eq!(row.column_unit, crate::BuildColumnUnit::UnicodeScalar);
    }

    #[test]
    fn cargo_package_edits_keep_source_bytes_and_dependency_metadata() {
        use crate::{PackageEdit, project_package_edit};
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let path = Path::new("Cargo.toml");
        let source = "[package]\r\nname = \"demo\"\r\nversion = \"0.1.0\"\r\n[dependencies] # keep\r\nhelper = { path = \"helper\", version = \"1.2\" } # keep\r\n";
        std::fs::write(root.join(path), source).unwrap();
        let hash = project_packages(root, path).unwrap().manifest_hash;
        let propose = |change| project_package_edit(root, path, &hash, &change);
        let (_, after) = propose(PackageEdit::Set { name: "helper".into(), version: "^2.1".into() }).unwrap();
        assert_eq!(after, source.replace("\"1.2\"", "\"^2.1\""));
        let (_, after) = propose(PackageEdit::Set { name: "new-crate".into(), version: "1".into() }).unwrap();
        assert_eq!(after, source.replace("helper = ", "new-crate = \"1\"\r\nhelper = "));
        let (_, after) = propose(PackageEdit::Remove { name: "helper".into() }).unwrap();
        assert!(after.ends_with("[dependencies] # keep\r\n"));
        assert!(propose(PackageEdit::Set { name: "helper".into(), version: "invalid".into() }).is_err());
        assert_eq!(std::fs::read_to_string(root.join(path)).unwrap(), source);
    }

    #[test]
    fn cargo_member_reads_the_workspace_lock_and_exclusion_keeps_its_own() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        std::fs::write(root.join("Cargo.toml"),
            "[workspace]\nmembers = ['crates/*']\nexclude = ['crates/excluded']\n").unwrap();
        std::fs::write(root.join("Cargo.lock"),
            "version = 4\n[[package]]\nname = 'shared'\nversion = '1.0.0'\n").unwrap();
        for name in ["member", "excluded", "explicit"] {
            let folder = root.join("crates").join(name);
            std::fs::create_dir_all(&folder).unwrap();
            let mut manifest = format!("[package]\nname = '{name}'\nversion = '0.1.0'\n");
            if name == "explicit" {
                manifest.push_str("workspace = '../..'\n");
            }
            std::fs::write(folder.join("Cargo.toml"), manifest).unwrap();
            std::fs::write(folder.join("Cargo.lock"),
                "version = 4\n[[package]]\nname = 'local'\nversion = '2.0.0'\n").unwrap();
            let reading = project_packages(root, &Path::new("crates").join(name).join("Cargo.toml")).unwrap();
            let Some(PackageRestoreReading::Available { source, packages }) = reading.restore else {
                panic!("Expected a lockfile reading");
            };
            assert_eq!(source, if name == "excluded" { "crates/excluded/Cargo.lock" } else { "Cargo.lock" });
            assert_eq!(packages[0].name, if name == "excluded" { "local" } else { "shared" });
        }
    }

    #[test]
    fn cargo_lock_edges_resolve_only_unique_package_identities() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("Cargo.toml");
        std::fs::write(root.join(manifest), "[package]\nname = 'demo'\nversion = '0.1.0'\n").unwrap();
        std::fs::write(root.join("Cargo.lock"), r#"
version = 4
[[package]]
name = "demo"
version = "0.1.0"
dependencies = ["simple", "helper 2.0.0", "helper 1.0.0 (registry+https://example.com/index)", "helper 1.0.0"]
[[package]]
name = "simple"
version = "1.2.3"
dependencies = ["leaf", "helper 1.0.0 (git+https://example.com/helper#abc)"]
[[package]]
name = "leaf"
version = "1.0.0"
[[package]]
name = "unrelated"
version = "1.0.0"
[[package]]
name = "helper"
version = "1.0.0"
source = "registry+https://example.com/index"
[[package]]
name = "helper"
version = "1.0.0"
source = "git+https://example.com/helper#abc"
[[package]]
name = "helper"
version = "2.0.0"
"#).unwrap();
        let reading = project_packages(&root, manifest).unwrap();
        let Some(PackageRestoreReading::Available { packages, .. }) = reading.restore else {
            panic!("Expected read-only lockfile dependency relationships");
        };
        assert_eq!(packages.len(), 7);
        let role = |name, version, source| packages.iter().find(|row| row.name == name &&
            row.version == version && row.source.as_deref() == source).unwrap().direct;
        assert_eq!(role("demo", "0.1.0", None), None);
        assert_eq!(role("simple", "1.2.3", None), Some(true));
        assert_eq!(role("leaf", "1.0.0", None), Some(false));
        assert_eq!(role("unrelated", "1.0.0", None), None);
        assert_eq!(role("helper", "1.0.0", Some("registry+https://example.com/index")), Some(true));
        assert_eq!(role("helper", "1.0.0", Some("git+https://example.com/helper#abc")), None);
        let edges = packages.iter().find(|item| item.name == "demo").unwrap().dependencies.as_ref().unwrap();
        assert_eq!(edges[0].version.as_deref(), Some("1.2.3"));
        assert_eq!(edges[1].version.as_deref(), Some("2.0.0"));
        assert_eq!(edges[2].source.as_deref(), Some("registry+https://example.com/index"));
        assert_eq!(edges[2].version.as_deref(), Some("1.0.0"));
        assert!(edges[3].version.is_none(), "A version alone cannot pick between sources");
    }

    #[test]
    fn cargo_inventory_keeps_dependency_scopes_and_saved_versions() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let path = Path::new("Cargo.toml");
        std::fs::write(root.join(path), r#"
[package]
name = "demo"
version = "0.1.0"
[dependencies]
from_workspace = { workspace = true }
alias = { package = "actual", version = "1.2" }
[build-dependencies]
cc = "1"
[target.'cfg(unix)'.dev-dependencies]
libc = "0.2"
[workspace.dependencies]
from_workspace = "2"
"#).unwrap();
        std::fs::write(root.join("Cargo.lock"), r#"
version = 4
[[package]]
name = "actual"
version = "1.2.3"
"#).unwrap();
        let reading = project_packages(&root, path).unwrap();
        assert!(reading.packages.iter().any(|p| p.name == "libc"
            && p.conditions == ["Development", "cfg(unix)"]));
        assert!(reading.packages.iter().any(|p| p.name == "alias"
            && p.requirement.as_deref() == Some("1.2") && p.conditions == ["Package: actual"]));
        assert!(reading.packages.iter().any(|p| p.name == "from_workspace"
            && p.requirement.is_none() && p.conditions == ["Inherited from workspace"]));
        assert!(reading.packages.iter().any(|p| p.name == "from_workspace"
            && p.requirement.as_deref() == Some("2") && p.conditions == ["Workspace dependency"]));
        let Some(PackageRestoreReading::Available { packages, .. }) = reading.restore else {
            panic!("Expected saved lockfile versions");
        };
        assert_eq!(packages.len(), 1);
        assert_eq!(packages[0].name, "actual");
        assert_eq!(packages[0].version, "1.2.3");
        assert!(packages[0].target.is_none());
        let crate::ManifestCommand { cwd: _, argv, .. } = project_package_restore(&root, path, &reading.manifest_hash).unwrap();
        assert_eq!(argv, ["cargo", "fetch", "--manifest-path", root.join(path).to_str().unwrap()]);
    }
}

fn test_command(
    root: &std::path::Path,
    file: &std::path::Path,
    name: &str,
) -> Result<crate::testing::TestCommand, String> {
    use crate::testing::{TestCommand, nearest};
    let rel = file
        .strip_prefix(root)
        .unwrap_or(file)
        .to_string_lossy()
        .replace('\\', "/");
    let name = name.trim();
    let title = if name.is_empty() {
        format!("test: {rel}")
    } else {
        format!("test: {name}")
    };
    let s = |text: &str| text.to_string();

    let dir = nearest(root, file, "Cargo.toml")
        .ok_or_else(|| format!("{rel} is not inside a cargo package: no Cargo.toml above it"))?;
    let mut argv = vec![s("cargo"), s("test")];
    if !name.is_empty() {
        argv.push(name.to_string());
    }
    Ok(TestCommand {
        title,
        cwd: dir,
        argv,
    })
}
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/rust.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-plugins/src/languages/rust.rs"><storycode:paste select="#f-e752d4988cd1-PLUGIN"/><storycode:paste select="#f-e752d4988cd1-test_command"/><storycode:paste select="#rust-test-debug-provider"/><storycode:paste select="#cargo-clean-provider"/><storycode:paste select="#cargo-clean-witness"/></storycode:file>


The Rust test provider produces a typed compile-and-list request. It never chooses a binary by filename or executes a test body while discovering harnesses. The debugger registry resolves the emitted artifact and qualified name under its retained target ownership before launching LLDB.

<storycode:copy id="rust-test-debug-provider">
fn test_debug_command(root:&std::path::Path,file:&std::path::Path,name:&str,manifest:Option<&std::path::Path>)->Result<crate::testing::TestDebugCommand,String>{
 let command=if let Some(manifest)=manifest{let relative=manifest.strip_prefix(root).map_err(|_|"Constructed Rust manifest escaped the runtime root")?;if manifest.file_name().and_then(|n|n.to_str())!=Some("Cargo.toml")||relative.components().any(|c|!matches!(c,std::path::Component::Normal(_))){return Err("Invalid constructed Rust manifest descriptor".into())};crate::testing::TestCommand{title:format!("test: {name}"),cwd:manifest.parent().unwrap().to_owned(),argv:Vec::new()}}else{test_command(root,file,name)?};if name.is_empty(){return Err("Rust test Debug requires a saved selected test identity".into())}
 Ok(crate::testing::TestDebugCommand{title:format!("Debug {}",command.title),cwd:command.cwd,program:file.to_owned(),launch:serde_json::json!({}),framework:"libtest",preparation:Some(crate::testing::TestDebugPreparation::RustCargo{filter:name.to_owned()})})
}

#[cfg(test)]mod selected_test_debug_plan_tests{use super::*;
 #[test]fn rust_debug_plan_is_typed_and_has_no_build_effects(){let dir=tempfile::tempdir().unwrap();std::fs::write(dir.path().join("Cargo.toml"),"[package]\nname=\"selected\"\nversion=\"0.1.0\"\n").unwrap();let source=dir.path().join("lib.rs");std::fs::write(&source,"#[test]fn chosen(){}").unwrap();let plan=test_debug_command(dir.path(),&source,"chosen",None).unwrap();assert_eq!(plan.framework,"libtest");assert_eq!(plan.program,source);assert!(matches!(plan.preparation,Some(crate::testing::TestDebugPreparation::RustCargo{filter})if filter=="chosen"));assert_eq!(std::fs::read_dir(dir.path()).unwrap().count(),2);assert!(test_debug_command(dir.path(),&source,"",None).is_err());}
}
</storycode:copy>

## Remove generated Cargo artifacts from Projects

A package's Projects menu scopes Clean to that package, even when its
artifacts sit beside sibling outputs in the workspace target directory.
Opening Projects on the workspace manifest scopes Clean to workspace members.
The planner always supplies a Cargo package selector and lets Cargo resolve the
configured artifact locations. The shared operation checks the saved manifest
and serializes cleanup against other project builds in the open folder.

<storycode:copy id="cargo-clean-provider">
fn cargo_manifest_clean(
    root: &Path, path: &Path, source: &str, _: Option<&ProjectBuildConfiguration>,
) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = cargo_workspace_directory(root, path, source)?;
    let doc: toml::Value = toml::from_str(source)?;
    let scope = if doc.get("workspace").is_some() {
        "--workspace".to_owned()
    } else {
        let package = cargo_literal_package(&doc).context("The saved Cargo manifest does not name a literal package")?;
        format!("--package={package}")
    };
    let path = path.to_str().context("The Cargo manifest path is not UTF-8")?;
    let mut argv = ["cargo", "clean", "--manifest-path", path, "--color=never"].map(str::to_owned).to_vec();
    argv.push(scope);
    Ok((cwd, argv).into())
}
</storycode:copy>

Build two binaries into one target directory. Cleaning through the member
manifest must remove only its binary. Changing that manifest invalidates the
old selection; cleaning through the workspace manifest then removes the
remaining member binary.

<storycode:copy id="cargo-clean-witness">
#[cfg(test)]
#[test]
fn cargo_clean_preserves_siblings_until_workspace_clean() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let workspace = Path::new("Cargo.toml");
    let app = Path::new("app/Cargo.toml");
    std::fs::write(root.join(workspace), "[workspace]\nmembers = ['app', 'peer']\nresolver = '3'\n").unwrap();
    for name in ["app", "peer"] {
        let directory = root.join(name);
        std::fs::create_dir_all(directory.join("src")).unwrap();
        std::fs::write(directory.join("Cargo.toml"), format!("[package]\nname = '{name}'\nversion = '0.1.0'\n")).unwrap();
        std::fs::write(directory.join("src/main.rs"), "fn main() {}\n").unwrap();
    }
    let target = root.join("isolated-output");
    let run = |cwd: &Path, args: &[String]| {
        let output = std::process::Command::new(env!("CARGO")).args(args)
            .arg("--offline")
            .env("CARGO_TARGET_DIR", &target).env("CARGO_BUILD_BUILD_DIR", &target)
            .env_remove("CARGO_BUILD_TARGET").current_dir(cwd).output().unwrap();
        assert!(output.status.success(), "{}", String::from_utf8_lossy(&output.stderr));
    };
    run(&root, &["build".into(), "--workspace".into()]);
    let binary = |name| target.join("debug").join(format!("{name}{}", std::env::consts::EXE_SUFFIX));
    let clean = |manifest: &Path, hash: &str| {
        project_members_build_operation(&root, manifest, hash, None, ProjectBuildOperation::Clean)
    };
    let reading = project_membership(&root, app).unwrap();
    assert!(reading.can_clean && !reading.can_rebuild);
    assert!(binary("app").is_file() && binary("peer").is_file());
    let member = clean(app, &reading.manifest_hash).unwrap();
    assert_eq!(member.cwd, root);
    assert_eq!(member.argv.last().unwrap(), "--package=app");
    run(&member.cwd, &member.argv[1..]);
    assert!(!binary("app").exists() && binary("peer").is_file());
    let source = std::fs::read_to_string(root.join(app)).unwrap();
    std::fs::write(root.join(app), format!("{source}# Edited after inspection\n")).unwrap();
    assert!(clean(app, &reading.manifest_hash).is_err());
    let reading = project_membership(&root, workspace).unwrap();
    let workspace = clean(workspace, &reading.manifest_hash).unwrap();
    assert_eq!(workspace.argv.last().unwrap(), "--workspace");
    run(&workspace.cwd, &workspace.argv[1..]);
    assert!(!binary("peer").exists());
    assert_eq!(std::fs::read_to_string(root.join("peer/src/main.rs")).unwrap(), "fn main() {}\n");
}
</storycode:copy>
</storycode:doc>
