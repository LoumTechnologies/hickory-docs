<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/rust.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-e752d4988cd1"></a>
## `crates/hick-plugins/src/languages/rust.rs`

<a id="f-e752d4988cd1-PLUGIN"></a>
### `PLUGIN`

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
        Interface::ProjectPackages {
            extensions: &[],
            file_names: &["Cargo.toml"],
            read: cargo_dependencies,
            read_restore: |_| Some(cargo_locked_packages),
            restore_command: |_, path, _| restore_with_manifest(path, &["cargo", "fetch", "--manifest-path"]).map(Some),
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
and the existing explicit terminal action.

For an ordinary package dependency, use the parsed TOML byte range to
change the version while retaining the key, path, features and comments.
Add a direct dependency to its table and remove only a complete named
declaration. Return the proposal through the shared draft preview.

<storycode:copy id="f-e752d4988cd1-test_command">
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
        let matches = |key| -> anyhow::Result<bool> {
            let Some(patterns) = workspace.get(key).and_then(toml::Value::as_array) else { return Ok(false) };
            for pattern in patterns {
                let pattern = pattern.as_str().context("Expected a Cargo workspace path pattern")?;
                let pattern = pattern.trim_start_matches("./").trim_end_matches('/');
                let options = glob::MatchOptions { require_literal_separator: true, ..glob::MatchOptions::new() };
                if glob::Pattern::new(pattern)?.matches_path_with(member, options) {
                    return Ok(true);
                }
            }
            Ok(false)
        };
        if !matches("exclude")? && matches("members")? {
            return Ok(directory.to_owned());
        }
        break;
    }
    Ok(local.to_owned())
}

fn cargo_locked_packages(
    root: &std::path::Path, manifest: &std::path::Path, source: &str,
) -> anyhow::Result<Option<(std::path::PathBuf, Vec<ResolvedPackage>)>> {
    use std::io::Read;
    use anyhow::Context;
    let lock = cargo_workspace_directory(root, manifest, source)?.join("Cargo.lock");
    let metadata = match std::fs::symlink_metadata(&lock) {
        Ok(metadata) => metadata,
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => return Ok(None),
        Err(error) => return Err(error.into()),
    };
    anyhow::ensure!(metadata.is_file() && lock.canonicalize()? == lock,
        "Cargo.lock must be an ordinary file beside the manifest");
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
            name: name.into(), version: version.into(), target: None, source: source.map(str::to_owned),
            dependencies: Some(dependencies),
        });
    }
    Ok(Some((lock, packages)))
}

#[cfg(test)]
mod cargo_package_tests {
    use crate::{PackageRestoreReading, project_package_restore, project_packages};
    use std::path::Path;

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
        assert_eq!(packages.len(), 5);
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

<storycode:file path="crates/hick-plugins/src/languages/rust.rs"><storycode:paste select="#f-e752d4988cd1-PLUGIN"/><storycode:paste select="#f-e752d4988cd1-test_command"/><storycode:paste select="#rust-test-debug-provider"/></storycode:file>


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
</storycode:doc>
