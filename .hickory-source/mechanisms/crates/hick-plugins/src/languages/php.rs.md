<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/php.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-087f7a38d451"></a>
## `crates/hick-plugins/src/languages/php.rs`

<a id="f-087f7a38d451-PLUGIN"></a>
### `PLUGIN`

The direct Run provider gives standalone PHP scripts the existing launch
profile, terminal and authored-file workflow. Name the script with `-f` and
place `--` before the launch profile arguments so PHP hands flag-looking
arguments to the script.

<storycode:copy id="f-087f7a38d451-PLUGIN">
use super::lsp;
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "php",
    languages: &["php"],
    interfaces: &[
        Interface::Project {
            markers: &["composer.json"],
        },
        Interface::ProjectPackages {
            extensions: &[],
            file_names: &["composer.json"],
            read: composer_packages,
            read_restore: |_| Some(composer_installed),
            restore_command: composer_install,
            check_updates: None,
            update_report: None,
            shared_versions: None,
            edit: |_| Some(edit_composer_requirement),
        },
        Interface::Syntax {
            file_names: &[],
            extensions: &[("php", "php", crate::routing::Highlight::Editor)],
        },
        Interface::ScriptRunner { extensions: &["php"], command: script_command },
        Interface::Lsp {
            candidates: lsp::C_PHP,
            project_dirs: &[],
            installer: None,
        },
    ],
};

fn script_command(path: &std::path::Path) -> Vec<String> {
    vec!["php".into(), "-f".into(), path.to_string_lossy().into_owned(), "--".into()]
}
</storycode:copy>

### Read declarations and locate installed evidence

Keep production and development requirements separate. Read Composer's
installed inventory independently of the manifest and label only versions
that appear in it. A platform requirement or virtual dependency can have a
constraint without a resolved package in this inventory.

<storycode:copy id="composer-inventory">

#[derive(serde::Deserialize)]
struct ComposerManifest {
    #[serde(default)]
    require: std::collections::BTreeMap<String, String>,
    #[serde(default, rename = "require-dev")]
    require_dev: std::collections::BTreeMap<String, String>,
    #[serde(default)]
    config: ComposerConfig,
}

#[derive(Default, serde::Deserialize)]
struct ComposerConfig {
    #[serde(rename = "vendor-dir")]
    vendor_dir: Option<String>,
    #[serde(rename = "bin-dir")]
    bin_dir: Option<String>,
}

fn composer_packages(_: &Path, source: &str) -> anyhow::Result<Vec<ProjectPackage>> {
    let saved: ComposerManifest = serde_json::from_str(source)?;
    Ok([(saved.require, "require"), (saved.require_dev, "require-dev")]
        .into_iter().flat_map(|(items, group)| items.into_iter().map(move |(name, version)| ProjectPackage {
            name,
            requirement: Some(version),
            conditions: vec![group.to_owned()],
        })).collect())
}

#[derive(serde::Deserialize)]
struct ComposerPackage {
    name: String,
    version: String,
    #[serde(default)]
    require: std::collections::BTreeMap<String, String>,
}

fn composer_installed(
    _: &Path, manifest: &Path, source: &str,
) -> anyhow::Result<Option<(std::path::PathBuf, Vec<ResolvedPackage>)>> {
    use std::io::Read;
    let cwd = manifest.parent().ok_or_else(|| anyhow::anyhow!("Missing Composer project directory"))?;
    let saved: ComposerManifest = serde_json::from_str(source)?;
    let relative = Path::new(saved.config.vendor_dir.as_deref().unwrap_or("vendor"));
    let vendor = composer_local_path(cwd, relative)?;
    let report = composer_local_path(cwd, &vendor.strip_prefix(cwd)?.join("composer/installed.json"))?;
    match report.symlink_metadata() {
        Ok(metadata) => anyhow::ensure!(metadata.is_file(), "Composer installed inventory must be a regular file"),
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => return Ok(None),
        Err(error) => return Err(error.into()),
    }
    let mut data = Vec::new();
    std::fs::File::open(&report)?.take(8 * 1024 * 1024 + 1).read_to_end(&mut data)?;
    anyhow::ensure!(data.len() <= 8 * 1024 * 1024, "Composer installed inventory exceeds the read limit");

    #[derive(serde::Deserialize)]
    #[serde(untagged)]
    enum Inventory {
        Current { packages: Vec<ComposerPackage> },
        Legacy(Vec<ComposerPackage>),
    }
    let packages = match serde_json::from_slice(&data)? {
        Inventory::Current { packages } | Inventory::Legacy(packages) => packages,
    };
    let versions: std::collections::BTreeMap<_, _> = packages.iter()
        .map(|package| (package.name.as_str(), package.version.as_str())).collect();
    let resolved = packages.iter().map(|package| ResolvedPackage {
        name: package.name.clone(),
        version: package.version.clone(),
        target: None,
        source: None,
        dependencies: Some(package.require.iter().map(|(name, requirement)| ResolvedPackageDependency {
            name: name.clone(),
            requirement: Some(requirement.clone()),
            version: versions.get(name.as_str()).map(|version| (*version).to_owned()),
            source: None,
        }).collect()),
    }).collect();
    Ok(Some((report, resolved)))
}
</storycode:copy>

### Plan Restore from the saved project

The shared package action verifies the saved manifest hash before calling the
provider. Bind Composer to that manifest and to project-local output paths so
inherited overrides do not change the target. Reject linked output components.
The explicit Restore action can create a lockfile when the project has none.
Run without Composer scripts or plugins.

<storycode:copy id="composer-install">

fn composer_local_path(cwd: &Path, relative: &Path) -> anyhow::Result<std::path::PathBuf> {
    let mut path = cwd.to_owned();
    for component in relative.components() {
        match component {
            std::path::Component::CurDir => continue,
            std::path::Component::Normal(part) => {
                anyhow::ensure!(!part.to_string_lossy().contains('$'), "Use a literal Composer output directory");
                path.push(part);
            }
            _ => anyhow::bail!("Composer output must stay inside the project directory"),
        }
        match path.symlink_metadata() {
            Ok(metadata) => anyhow::ensure!(!metadata.is_symlink(), "Composer cannot use a linked output path"),
            Err(error) if error.kind() == std::io::ErrorKind::NotFound => {}
            Err(error) => return Err(error.into()),
        }
    }
    anyhow::ensure!(path != cwd, "Choose a Composer output path inside the project directory");
    Ok(path)
}

fn composer_install(_: &Path, manifest: &Path, source: &str) -> anyhow::Result<Option<ManifestCommand>> {
    let cwd = manifest.parent().ok_or_else(|| anyhow::anyhow!("Missing Composer project directory"))?;
    let saved: ComposerManifest = serde_json::from_str(source)?;
    let vendor = composer_local_path(cwd, Path::new(saved.config.vendor_dir.as_deref().unwrap_or("vendor")))?;
    let bin = match saved.config.bin_dir {
        Some(directory) => composer_local_path(cwd, Path::new(&directory))?,
        None => composer_local_path(cwd, &vendor.strip_prefix(cwd)?.join("bin"))?,
    };
    composer_local_path(cwd, &vendor.strip_prefix(cwd)?.join("composer"))?;
    composer_local_path(cwd, Path::new("composer.lock"))?;
    let env = [("COMPOSER", manifest), ("COMPOSER_VENDOR_DIR", vendor.as_path()), ("COMPOSER_BIN_DIR", bin.as_path())]
        .into_iter().map(|(name, path)| {
            let value = path.to_str().ok_or_else(|| anyhow::anyhow!("Composer paths must be UTF-8"))?;
            Ok((name.to_owned(), value.to_owned()))
        }).collect::<anyhow::Result<_>>()?;
    Ok(Some(ManifestCommand {
        cwd: cwd.to_owned(),
        argv: ["composer", "install", "--no-interaction", "--no-scripts", "--no-plugins"]
            .into_iter().map(str::to_owned).collect(),
        env,
    }))
}
</storycode:copy>

### Review a Composer requirement change

New requirements go in `require`. Updates and removals keep the existing
scope, including `require-dev`. Leave Composer constraint resolution to
Restore. Propose one manifest-only edit through the same guarded review as npm.

<storycode:copy id="composer-edit">

fn edit_composer_requirement(_: &Path, manifest: &Path, source: &str, change: &PackageEdit) -> anyhow::Result<String> {
    let (name, requirement) = match change {
        PackageEdit::Set { name, version } => (name, Some(version.as_str())),
        PackageEdit::Remove { name } => (name, None),
    };
    static PACKAGE_NAME: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^[a-z0-9]([_.-]?[a-z0-9]+)*/[a-z0-9](([_.]|-{1,2})?[a-z0-9]+)*$").unwrap()
    });
    static PLATFORM_NAME: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^(php(-64bit|-debug|-ipv6|-zts)?|hhvm|composer(-plugin-api|-runtime-api)?|(ext|lib)-[a-z0-9][a-z0-9_.-]*)$").unwrap()
    });
    let declarations = composer_packages(manifest, source)?;
    let canonical = name.to_ascii_lowercase();
    let legacy_exact = declarations.iter().any(|item| item.name == *name);
    anyhow::ensure!(name.len() <= 255
        && (canonical == *name || legacy_exact)
        && (PACKAGE_NAME.is_match(&canonical) || PLATFORM_NAME.is_match(&canonical)),
        "Enter a Composer package or platform requirement name");
    anyhow::ensure!(!declarations.iter().any(|item| item.name.eq_ignore_ascii_case(name) && item.name != *name),
        "Use the exact spelling of the saved Composer requirement");
    if let Some(requirement) = requirement {
        anyhow::ensure!(!requirement.trim().is_empty() && requirement.len() <= 1024
            && !requirement.chars().any(char::is_control), "Enter a Composer version constraint");
    }
    let updated = super::json::edit_json_package_requirement(source, name, requirement, &["require", "require-dev"])?;
    composer_packages(manifest, &updated)?;
    Ok(updated)
}
</storycode:copy>

### Verify saved scope and installed versions

<storycode:copy id="composer-witness">

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn composer_edits_preserve_the_original_declaration_group_and_bytes() {
        let workspace = tempfile::tempdir().unwrap();
        let root = workspace.path().canonicalize().unwrap();
        let manifest = Path::new("composer.json");
        let source = "{\r\n  \"name\": \"fixture/app\",\r\n  \"require-dev\": {\"fixture/test\": \"^2\"},\r\n  \"extra\": {\"keep\": true}\r\n}\r\n";
        std::fs::write(root.join(manifest), source).unwrap();
        let saved = project_packages(&root, manifest).unwrap();
        let propose = |change| project_package_edit(&root, manifest, &saved.manifest_hash, &change)
            .map(|(_, after)| after);
        let set = |name: &str, version: &str| PackageEdit::Set { name: name.into(), version: version.into() };
        assert_eq!(propose(set("fixture/test", "^3 || ^4")).unwrap(), source.replace("^2", "^3 || ^4"));
        assert_eq!(propose(PackageEdit::Remove { name: "fixture/test".into() }).unwrap(),
            source.replace("\"fixture/test\": \"^2\"", ""));
        assert_eq!(propose(set("ext-json", "*")).unwrap(),
            source.replace("{\"keep\": true}", "{\"keep\": true},\r\n  \"require\": {\"ext-json\": \"*\"}"));
        assert!(propose(set("bad name", "1")).is_err());
        assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
        let ambiguous = r#"{"require":{"fixture/test":"1"},"require-dev":{"fixture/test":"2"}}"#;
        assert!(edit_composer_requirement(&root, manifest, ambiguous, &set("fixture/test", "3")).is_err());
    }

    #[test]
    fn composer_manifest_uses_guarded_restore_and_reads_installed_packages() {
        let workspace = tempfile::tempdir().unwrap();
        let root = workspace.path().canonicalize().unwrap();
        let project = root.join("php project");
        let vendor = project.join("deps");
        std::fs::create_dir_all(vendor.join("composer")).unwrap();
        let manifest = Path::new("php project/composer.json");
        let source = r#"{"require":{"fixture/library":"^1"},"require-dev":{"fixture/test":"2.*"},"config":{"vendor-dir":"deps"}}"#;
        std::fs::write(root.join(manifest), source).unwrap();

        let initial = project_packages(&root, manifest).unwrap();
        assert!(matches!(initial.restore, Some(PackageRestoreReading::Missing)));
        assert_eq!(initial.packages[1].conditions, ["require-dev"]);
        let command = project_package_restore(&root, manifest, &initial.manifest_hash).unwrap();
        assert_eq!(command.cwd, project);
        assert_eq!(command.argv, ["composer", "install", "--no-interaction", "--no-scripts", "--no-plugins"]);
        assert_eq!(command.env[0].1, root.join(manifest).to_str().unwrap());
        assert_eq!(command.env[1].1, vendor.to_str().unwrap());

        let report = r#"{"packages":[{"name":"fixture/library","version":"1.2.3","require":{"php":"^8","fixture/leaf":"^3"}},{"name":"fixture/leaf","version":"3.4.5"}]}"#;
        std::fs::write(vendor.join("composer/installed.json"), report).unwrap();
        let inventory = project_packages(&root, manifest).unwrap();
        let Some(PackageRestoreReading::Available { source, packages }) = inventory.restore else { panic!("missing Composer inventory") };
        assert_eq!(source, "php project/deps/composer/installed.json");
        assert_eq!(packages[0].version, "1.2.3");
        let dependencies = packages[0].dependencies.as_ref().unwrap();
        assert_eq!(dependencies[0].version.as_deref(), Some("3.4.5"));
        assert_eq!(dependencies[1].version, None);

        std::fs::write(root.join(manifest), r#"{"config":{"vendor-dir":"../outside"}}"#).unwrap();
        assert!(project_package_restore(&root, manifest, &initial.manifest_hash).is_err());
        let unsafe_path = project_packages(&root, manifest).unwrap();
        assert!(!unsafe_path.can_restore);
        assert!(matches!(unsafe_path.restore, Some(PackageRestoreReading::Unavailable { .. })));
    }
}
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/php.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-plugins/src/languages/php.rs"><storycode:paste select="#f-087f7a38d451-PLUGIN"/><storycode:paste select="#composer-inventory"/><storycode:paste select="#composer-install"/><storycode:paste select="#composer-edit"/><storycode:paste select="#composer-witness"/></storycode:file>

</storycode:doc>
