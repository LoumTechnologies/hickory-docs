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

Projects Test prefers a saved Composer test script so the package can choose
its runner and arguments. Otherwise a project that declares PHPUnit runs its
local runner with ordinary PHPUnit configuration discovery. Both paths use
the selected Composer manifest, and the local runner lookup is shared with
source-gutter testing.

Offer Projects coverage when the dependency declares PHPUnit and Projects
Test selects the PHPUnit runner directly. A Composer script can supply its
own runner or arguments, so keep its Test command without attaching a
different suite's coverage action. The target is the directory because
PHPUnit resolves its configuration relative to that working directory.
The scoped project-test witness below checks both manifest choices.

Analyze uses the same installed-tool lookup for PHPStan. It runs the saved
Composer project's PHPStan configuration and links raw diagnostics to the
start of the reported line in Problems. PHPStan's raw format gives a line
number and message for each source finding. Composer also checks the saved
lockfile for package advisories and compatibility with the current PHP
runtime. Both reports run in Terminal and work before vendor is installed.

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
        Interface::ProjectMembers {
            extensions: &[],
            matches_name: |name| name == "composer.json",
            read: |_, _, source| {
                serde_json::from_str::<ComposerManifest>(source)?;
                Ok(Vec::new())
            },
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |_| false,
                configurations: |_, _, _| Ok(Vec::new()),
                command: Some(|_, manifest, source, _| php_syntax_check(manifest, source)),
                rebuild: None,
                clean: None,
                additional_commands: &[AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Test,
                    configurations: None,
                    available: php_has_test_suite,
                    command: |_, manifest, source, _| php_test_suite(manifest, source),
                }, AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Analyze,
                    configurations: Some(|_, _, _| Ok(COMPOSER_ANALYZE_MODES.map(|(label, _)| ProjectBuildConfiguration {
                        configuration: label.into(), platform: "Composer".into(), framework: None,
                    }).into())),
                    available: |_| true,
                    command: |_, manifest, source, choice| match choice {
                        Some(choice) => composer_analyze(manifest, source, choice),
                        None => phpstan_analyze(manifest, source),
                    },
                }],
                diagnostics: php_project_diagnostics,
                source_extensions: &["php"],
            }),
            edit: None,
        },
        Interface::ProjectPackages {
            extensions: &[],
            file_names: &["composer.json"],
            read: composer_packages,
            read_restore: |_| Some(composer_installed),
            restore_command: composer_install,
            resolve_command: Some(composer_resolve),
            check_updates: Some(composer_check_updates),
            update_report: Some(PackageUpdateReportProvider {
                command: composer_update_report,
                parse: read_composer_updates,
                updates_exit_code: None,
                report_on_stderr: false,
                fold_name: None,
                can_review: Some(composer_update_can_review),
                can_review_shared: None,
            }),
            shared_versions: None,
            edit: |_| Some(edit_composer_requirement),
        },
        Interface::Syntax {
            file_names: &[],
            extensions: &[("php", "php", crate::routing::Highlight::Editor)],
        },
        Interface::ScriptRunner { extensions: &["php"], command: script_command },
        Interface::TestCoverage(CoverageProvider::PhpunitCobertura),
        Interface::ProjectCoverage {
            language: phpunit_project_coverage_language,
            scope: ProjectCoverageScope::Directory,
            requires_test: true,
        },
        Interface::TestRunner {
            plan: phpunit_command,
            detect: Some(testing::candidates::phpunit),
            debug: None,
            scope: testing::Scope::FileFilter,
        },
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

### Check saved PHP source

Use the Build lane for the Composer project's syntax check. Walk ordinary
PHP files under the selected manifest, leaving vendor output, symlinks and
nested Composer projects out of scope. Invoke PHP's lint mode with literal
arguments and no PHP configuration. Older PHP versions check one file per
invocation. Native parse and compile errors feed the saved-source diagnostics.

<storycode:copy id="php-syntax-check">

const PHP_LINT_DRIVER: &str = r#"
$files = array_slice($argv, 1);
$groups = PHP_VERSION_ID >= 80300 ? [$files] : array_chunk($files, 1);
$status = 0;
foreach ($groups as $group) {
    $child = proc_open(array_merge([PHP_BINARY, '-n', '-l'], $group),
        [0 => STDIN, 1 => STDOUT, 2 => STDERR], $pipes);
    if (!is_resource($child)) { fwrite(STDERR, "Could not start PHP lint.\n"); exit(1); }
    if (proc_close($child) !== 0) { $status = 1; }
}
exit($status);
"#;

fn php_syntax_check(manifest: &Path, source: &str) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = manifest.parent().context("Missing Composer project directory")?;
    let saved: ComposerManifest = serde_json::from_str(source)?;
    let vendor = composer_vendor_directory(cwd, &saved.config)?;
    let configured_bin = saved.config.bin_dir.as_deref()
        .map(|path| composer_local_path(cwd, Path::new(path))).transpose()?;
    let files = super::saved_syntax_paths(cwd, "PHP",
        |path| path.extension().and_then(|ext| ext.to_str()).is_some_and(|ext| ext.eq_ignore_ascii_case("php")),
        |path| path == vendor || configured_bin.as_deref() == Some(path)
            || path.file_name().is_some_and(|name| name == "vendor")
            || path.join("composer.json").symlink_metadata().is_ok(),
    )?;
    let argv = ["php", "-n", "-r", PHP_LINT_DRIVER, "--"].into_iter().map(str::to_owned)
        .chain(files).collect();
    Ok((cwd.to_owned(), argv).into())
}

fn php_syntax_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    output.lines().filter_map(|row| {
        let row = row.trim().strip_prefix("PHP ").unwrap_or(row.trim());
        let (code, details) = row.split_once(": ")?;
        if !matches!(code, "Parse error" | "Fatal error") { return None; }
        let (location, line) = details.rsplit_once(" on line ")?;
        let (message, path) = location.rsplit_once(" in ./")?;
        let line = line.parse::<u32>().ok().filter(|line| *line > 0)?;
        Some(BuildDiagnostic {
            path: path.to_owned(), line, column: 1, column_unit: BuildColumnUnit::Utf8Byte, end: None,
            severity: "error".to_owned(), code: code.to_owned(), message: message.to_owned(),
        })
    }).take(512).collect()
}
</storycode:copy>

### Run the selected PHPUnit declaration

Use the nearest saved Composer project and its local PHPUnit runner. Coverage and discovery use the same runner from the selected project. The
file argument limits PHPUnit to one source file. The anchored filter matches
one qualified method and its data sets. An empty selection is a runner
failure rather than a successful-looking test session.

<storycode:copy id="phpunit-runner">

fn php_project_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    static PHPSTAN: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^(.+?\.[pP][hH][pP]):([0-9]+): *(.+)$").unwrap()
    });
    let analysis = output.lines().filter_map(|row| {
        let record = PHPSTAN.captures(row)?;
        let path = &record[1];
        let line = record[2].parse::<u32>().ok().filter(|line| *line > 0)?;
        if !Path::new(path).is_absolute() { return None; }
        Some(BuildDiagnostic {
            path: path.into(), line, column: 1, column_unit: BuildColumnUnit::Utf8Byte, end: None,
            severity: "error".into(), code: String::new(), message: record[3].into(),
        })
    });
    php_syntax_diagnostics(output).into_iter().chain(analysis).take(512).collect()
}

fn phpstan_analyze(manifest: &Path, source: &str) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = manifest.parent().context("Missing Composer analysis project directory")?;
    let saved: ComposerManifest = serde_json::from_str(source)?;
    let executable = composer_php_runner(cwd, &saved.config, "phpstan", "PHPStan")?;
    let mut argv = vec!["php".into(), executable];
    argv.extend(["analyse", "--error-format=raw", "--no-progress", "--no-interaction"].map(str::to_owned));
    Ok((cwd.to_owned(), argv).into())
}

pub fn phpunit_project_command(cwd: &Path) -> anyhow::Result<Vec<String>> {
    let (_, source) = crate::read_project_manifest(cwd, Path::new("composer.json"))?;
    let saved: ComposerManifest = serde_json::from_str(&source)?;
    phpunit_local_runner(cwd, &saved.config)
}

fn phpunit_local_runner(cwd: &Path, config: &ComposerConfig) -> anyhow::Result<Vec<String>> {
    let runner = composer_php_runner(cwd, config, "phpunit", "PHPUnit")?;
    Ok(vec!["php".into(), runner, "--do-not-cache-result".into(), "--fail-on-empty-test-suite".into()])
}

fn composer_php_runner(cwd: &Path, config: &ComposerConfig, program: &str, title: &str) -> anyhow::Result<String> {
    use anyhow::Context;
    let vendor = composer_vendor_directory(cwd, config)?;
    let bin = composer_bin_directory(cwd, &vendor, config)?;
    let runner = bin.join(program).canonicalize()
        .with_context(|| format!("Restore the project's local {title} dependency first"))?;
    anyhow::ensure!(runner.starts_with(cwd) && runner.is_file(), "Use an ordinary {title} runner inside the project");
    Ok(runner.to_str().with_context(|| format!("{title} path must be UTF-8"))?.into())
}

fn phpunit_command(root: &Path, file: &Path, name: &str) -> Result<testing::TestCommand, String> {
    fn plan(root: &Path, file: &Path, name: &str) -> anyhow::Result<testing::TestCommand> {
        use anyhow::Context;
        let real = file.canonicalize().context("Save the PHPUnit test file before running it")?;
        anyhow::ensure!(real.starts_with(root) && real.is_file()
            && real.extension().and_then(|ext| ext.to_str()).is_some_and(|ext| ext.eq_ignore_ascii_case("php")),
            "Choose a saved PHP test file inside the workspace");
        let cwd = testing::nearest(root, &real, "composer.json").context("Open the Composer project for this test")?;
        let mut argv = phpunit_project_command(&cwd)?;
        if !name.is_empty() {
            let (class, method) = name.split_once("::").context("Choose a qualified PHPUnit test method")?;
            let identifier = testing::candidates::php_identifier;
            anyhow::ensure!(name.len() <= 4096 && class.split('\\').all(identifier) && identifier(method),
                "Choose a qualified PHPUnit test method");
            let exact = class.replace('\\', r"\\");
            argv.extend(["--filter".into(), format!(r"~\A{exact}::{method}(?: with data set .+)?\z~")]);
        }
        argv.extend(["--".into(), real.to_str().context("PHP test path must be UTF-8")?.into()]);
        Ok(testing::TestCommand { title: "PHPUnit".into(), cwd, argv })
    }
    plan(root, file, name).map_err(|error| format!("{error:#}"))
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
    scripts: serde_json::Value,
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

fn composer_declares_test_script(saved: &ComposerManifest) -> bool {
    let nonempty = |script: &serde_json::Value| script.as_str().is_some_and(|text| !text.trim().is_empty());
    let test = &saved.scripts["test"];
    nonempty(test) || test.as_array()
        .is_some_and(|scripts| !scripts.is_empty() && scripts.iter().all(nonempty))
}

fn composer_declares_phpunit(saved: &ComposerManifest) -> bool {
    saved.require_dev.contains_key("phpunit/phpunit") || saved.require.contains_key("phpunit/phpunit")
}

fn php_has_test_suite(source: &str) -> bool {
    serde_json::from_str::<ComposerManifest>(source).is_ok_and(|saved|
        composer_declares_test_script(&saved) || composer_declares_phpunit(&saved))
}

fn phpunit_project_coverage_language(path: &Path, source: Option<&str>) -> Option<&'static str> {
    if path.file_name()?.to_str()? != "composer.json" {
        return None;
    }
    let saved: ComposerManifest = serde_json::from_str(source?).ok()?;
    (composer_declares_phpunit(&saved) && !composer_declares_test_script(&saved)).then_some("php")
}

fn php_test_suite(manifest: &Path, source: &str) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = manifest.parent().context("Missing Composer test project directory")?;
    let saved: ComposerManifest = serde_json::from_str(source)?;
    if !composer_declares_test_script(&saved) {
        return Ok((cwd.to_owned(), phpunit_local_runner(cwd, &saved.config)?).into());
    }

    let vendor = composer_vendor_directory(cwd, &saved.config)?;
    let env = composer_execution_environment(manifest, cwd, &vendor, &saved.config)?;
    let argv = ["composer", "run-script", "--no-interaction", "--no-plugins", "test"]
        .map(str::to_owned).to_vec();
    Ok(ManifestCommand { cwd: cwd.to_owned(), argv, env, input: None })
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
    let vendor = composer_vendor_directory(cwd, &saved.config)?;
    let report = composer_inventory_path(cwd, &vendor)?;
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
        direct: None,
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
Restore installs from the existing lockfile or creates one when absent.
Resolve packages explicitly synchronizes the saved requirements with the
lockfile and vendor directory. Ask Composer for minimal changes and run both
actions without scripts or plugins. Composer still applies its own settings,
including automatic constraint bumping if configured.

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

fn composer_vendor_directory(cwd: &Path, config: &ComposerConfig) -> anyhow::Result<std::path::PathBuf> {
    composer_local_path(cwd, Path::new(config.vendor_dir.as_deref().unwrap_or("vendor")))
}

fn composer_inventory_path(cwd: &Path, vendor: &Path) -> anyhow::Result<std::path::PathBuf> {
    composer_local_path(cwd, &vendor.strip_prefix(cwd)?.join("composer/installed.json"))
}

fn composer_bin_directory(cwd: &Path, vendor: &Path, config: &ComposerConfig) -> anyhow::Result<std::path::PathBuf> {
    match config.bin_dir.as_deref() {
        Some(directory) => composer_local_path(cwd, Path::new(directory)),
        None => composer_local_path(cwd, &vendor.strip_prefix(cwd)?.join("bin")),
    }
}

fn composer_execution_environment(
    manifest: &Path, cwd: &Path, vendor: &Path, config: &ComposerConfig,
) -> anyhow::Result<Vec<(String, String)>> {
    let bin = composer_bin_directory(cwd, vendor, config)?;
    composer_local_path(cwd, &vendor.strip_prefix(cwd)?.join("composer"))?;
    composer_local_path(cwd, Path::new("composer.lock"))?;
    [("COMPOSER", manifest), ("COMPOSER_VENDOR_DIR", vendor), ("COMPOSER_BIN_DIR", bin.as_path())]
        .into_iter().map(|(name, path)| {
            let value = path.to_str().ok_or_else(|| anyhow::anyhow!("Composer paths must be UTF-8"))?;
            Ok((name.to_owned(), value.to_owned()))
        }).collect()
}

fn composer_command(
    manifest: &Path, source: &str, args: &[&str], needs_inventory: bool,
) -> anyhow::Result<Option<ManifestCommand>> {
    let cwd = manifest.parent().ok_or_else(|| anyhow::anyhow!("Missing Composer project directory"))?;
    let saved: ComposerManifest = serde_json::from_str(source)?;
    let vendor = composer_vendor_directory(cwd, &saved.config)?;
    if needs_inventory && !composer_inventory_path(cwd, &vendor)?.is_file() {
        return Ok(None);
    }
    let env = composer_execution_environment(manifest, cwd, &vendor, &saved.config)?;
    Ok(Some(ManifestCommand {
        cwd: cwd.to_owned(),
        argv: std::iter::once("composer").chain(args.iter().copied())
            .chain(["--no-interaction", "--no-scripts", "--no-plugins"])
            .map(str::to_owned).collect(),
        env,
        input: None,
    }))
}
</storycode:copy>

### Check Composer updates against installed packages

The inline and terminal actions use Composer's direct-dependency report
for the same saved project and vendor directory as Restore. Require an
installed inventory before enabling an update check. Present only updates
Composer reports as available, and let the shared review resolver match a
unique saved requirement by Composer's case-insensitive package identity.
Only a concrete release version can seed the requirement edit.

<storycode:copy id="composer-updates">

const COMPOSER_ANALYZE_MODES: [(&str, &[&str]); 2] = [
    ("Package vulnerabilities", &["audit", "--locked"]),
    ("PHP platform requirements", &["check-platform-reqs", "--lock"]),
];

fn composer_analyze(manifest: &Path, source: &str, choice: &ProjectBuildConfiguration) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let directory = manifest.parent().context("Missing Composer project directory")?;
    let lock = composer_local_path(directory, Path::new("composer.lock"))?;
    anyhow::ensure!(lock.is_file(), "Create the project's composer.lock before running this check");
    let args = COMPOSER_ANALYZE_MODES.iter()
        .find_map(|(label, args)| (*label == choice.configuration).then_some(*args))
        .context("Choose a supported Composer analysis")?;
    // Reading locked packages avoids requiring or changing the vendor tree.
    composer_command(manifest, source, args, false)?.context("The Composer check is unavailable")
}

fn composer_install(_: &Path, manifest: &Path, source: &str) -> anyhow::Result<Option<ManifestCommand>> {
    composer_command(manifest, source, &["install"], false)
}

fn composer_resolve(_: &Path, manifest: &Path, source: &str) -> anyhow::Result<Option<ManifestCommand>> {
    composer_command(manifest, source, &["update", "--minimal-changes"], false)
}

fn composer_check_updates(_: &Path, manifest: &Path, source: &str) -> anyhow::Result<Option<ManifestCommand>> {
    composer_command(manifest, source, &["outdated", "--direct"], true)
}

fn composer_update_report(_: &Path, manifest: &Path, source: &str) -> anyhow::Result<Option<ManifestCommand>> {
    composer_command(manifest, source, &["outdated", "--direct", "--format=json"], true)
}

fn read_composer_updates(_: &Path, _: &Path, bytes: &[u8]) -> anyhow::Result<Vec<PackageUpdate>> {
    use anyhow::Context;
    #[derive(serde::Deserialize)]
    struct Report {
        installed: Vec<Row>,
    }
    #[derive(serde::Deserialize)]
    #[serde(rename_all = "kebab-case")]
    struct Row {
        name: String,
        version: String,
        latest: String,
        latest_status: String,
        direct_dependency: bool,
    }
    let report: Report = serde_json::from_slice(bytes)
        .context("Composer did not return a package update report. Check in Terminal for details")?;
    let mut seen = std::collections::BTreeSet::new();
    let mut updates = Vec::new();
    for row in report.installed {
        if !row.direct_dependency || row.latest == row.version
            || !matches!(row.latest_status.as_str(), "update-possible" | "semver-safe-update")
        {
            continue;
        }
        let name = row.name.to_ascii_lowercase();
        anyhow::ensure!(name.len() <= 255 && composer_package_name(&name)
            && [&row.version, &row.latest].iter().all(|version| {
                !version.trim().is_empty() && version.len() <= 1024 && !version.chars().any(char::is_control)
            }), "Composer reported invalid package update metadata");
        anyhow::ensure!(seen.insert(name), "Composer reported the same dependency more than once");
        updates.push(PackageUpdate {
            name: row.name,
            resolved: row.version,
            latest: row.latest,
            target: "Direct dependency".to_owned(),
            case_sensitive_name: false,
            transitive: false,
            review_name: None,
            review_manifest: None,
        });
    }
    Ok(updates)
}

fn composer_update_can_review(update: &PackageUpdate, declaration: &ProjectPackage) -> bool {
    matches!(declaration.conditions.first().map(String::as_str), Some("require" | "require-dev"))
        && semver::Version::parse(update.latest.trim_start_matches('v')).is_ok()
}
</storycode:copy>

### Review a Composer requirement change

New requirements go in `require`. Updates and removals keep the existing
scope, including `require-dev`. Leave Composer constraint resolution to
Restore. Propose one manifest-only edit through the same guarded review as npm.

<storycode:copy id="composer-edit">

pub fn composer_package_name(name: &str) -> bool {
    static PATTERN: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^[a-z0-9]([_.-]?[a-z0-9]+)*/[a-z0-9](([_.]|-{1,2})?[a-z0-9]+)*$").unwrap()
    });
    PATTERN.is_match(name)
}

fn edit_composer_requirement(_: &Path, manifest: &Path, source: &str, change: &PackageEdit) -> anyhow::Result<String> {
    let (name, requirement) = match change {
        PackageEdit::Set { name, version } => (name, Some(version.as_str())),
        PackageEdit::Remove { name } => (name, None),
    };
    static PLATFORM_NAME: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^(php(-64bit|-debug|-ipv6|-zts)?|hhvm|composer(-plugin-api|-runtime-api)?|(ext|lib)-[a-z0-9][a-z0-9_.-]*)$").unwrap()
    });
    let declarations = composer_packages(manifest, source)?;
    let canonical = name.to_ascii_lowercase();
    let legacy_exact = declarations.iter().any(|item| item.name == *name);
    anyhow::ensure!(name.len() <= 255
        && (canonical == *name || legacy_exact)
        && (composer_package_name(&canonical) || PLATFORM_NAME.is_match(&canonical)),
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
    fn php_project_analysis_uses_the_configured_local_phpstan() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("composer.json");
        std::fs::write(root.join(manifest), r#"{"config":{"vendor-dir":"deps","bin-dir":"local bin"}}"#).unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_analyze);
        let run = || project_members_build_operation(&root, manifest, &reading.manifest_hash, None, ProjectBuildOperation::Analyze);
        assert!(run().is_err());
        let executable = root.join("local bin/phpstan");
        std::fs::create_dir_all(executable.parent().unwrap()).unwrap();
        std::fs::write(&executable, "").unwrap();
        let plan = run().unwrap();
        assert_eq!(plan.cwd, root);
        assert_eq!(plan.argv, ["php", executable.to_str().unwrap(), "analyse", "--error-format=raw", "--no-progress", "--no-interaction"]);

        let source = root.join("source with spaces.php");
        let output = format!("Note: Using configuration file phpstan.neon.\n{}:7:Function missing not found.\n", source.display());
        let rows = project_build_diagnostics(manifest, &output).unwrap();
        assert_eq!(rows.len(), 1);
        assert_eq!((&*rows[0].path, rows[0].line, rows[0].column), (source.to_str().unwrap(), 7, 1));
    }

    #[test]
    fn composer_checks_bind_the_saved_lockfile_without_a_vendor_tree() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("composer.json");
        std::fs::write(root.join(manifest), r#"{"config":{"vendor-dir":"local deps"}}"#).unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        for (label, subcommand, flag) in [
            ("Package vulnerabilities", "audit", "--locked"),
            ("PHP platform requirements", "check-platform-reqs", "--lock"),
        ] {
            let choice = reading.analyze_configurations.as_ref().unwrap().iter()
                .find(|choice| choice.configuration == label).unwrap();
            let plan = || project_members_build_operation(&root, manifest, &reading.manifest_hash,
                Some(choice), ProjectBuildOperation::Analyze);
            assert!(plan().is_err());
            let lock = root.join("composer.lock");
            std::fs::write(&lock, "{}").unwrap();
            let command = plan().unwrap();
            assert_eq!(command.cwd, root);
            assert_eq!(command.argv, ["composer", subcommand, flag, "--no-interaction", "--no-scripts", "--no-plugins"]);
            assert_eq!(command.env[0], ("COMPOSER".into(), root.join(manifest).to_str().unwrap().into()));
            assert!(!root.join("local deps").exists());
            assert_eq!(std::fs::read_to_string(&lock).unwrap(), "{}");
            std::fs::remove_file(lock).unwrap();
        }
    }

    #[test]
    fn php_project_test_prefers_scripts_and_binds_the_saved_local_runner() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("project with spaces/composer.json");
        let cwd = root.join(manifest.parent().unwrap());
        let runner = cwd.join("local bin/phpunit");
        std::fs::create_dir_all(runner.parent().unwrap()).unwrap();
        let options = r#"{"require-dev":{"phpunit/phpunit":"^12"},"config":{"vendor-dir":"deps","bin-dir":"local bin"}}"#;
        let file = root.join(manifest);
        std::fs::write(&file, options).unwrap();
        let launch = |hash: &str| project_members_build_operation(&root, manifest, hash, None, ProjectBuildOperation::Test);
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_test && launch(&reading.manifest_hash).is_err());
        assert_eq!(reading.coverage, Some(ProjectCoverageTarget {
            path: "project with spaces".into(),
            language: "php",
        }));
        assert!(project_coverage_target(manifest, None).is_none());
        std::fs::write(&runner, "<?php").unwrap();
        let phpunit = launch(&reading.manifest_hash).unwrap();
        assert_eq!(phpunit.cwd, cwd);
        assert_eq!(phpunit.argv, ["php", runner.to_str().unwrap(), "--do-not-cache-result", "--fail-on-empty-test-suite"]);

        let mut scripts: serde_json::Value = serde_json::from_str(options).unwrap();
        scripts["scripts"] = serde_json::json!({"test": ["@phpunit"]});
        std::fs::write(&file, scripts.to_string()).unwrap();
        assert!(launch(&reading.manifest_hash).is_err());
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_test);
        assert!(reading.coverage.is_none());
        let composer = launch(&reading.manifest_hash).unwrap();
        assert_eq!(composer.cwd, cwd);
        assert_eq!(composer.argv, ["composer", "run-script", "--no-interaction", "--no-plugins", "test"]);
        assert!(composer.env.contains(&("COMPOSER".into(), file.to_str().unwrap().into())));
        assert!(composer.env.contains(&("COMPOSER_BIN_DIR".into(), runner.parent().unwrap().to_str().unwrap().into())));
        std::fs::write(file, r#"{"scripts":{"test":[]}}"#).unwrap();
        assert!(!project_membership(&root, manifest).unwrap().can_test);
    }

    #[test]
    fn php_syntax_check_plans_only_the_selected_composer_project() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path().canonicalize().unwrap();
        let manifest = Path::new("composer.json");
        std::fs::write(root.join(manifest), r#"{"config":{"vendor-dir":"deps"}}"#).unwrap();
        for directory in ["deps", "nested", "src"] {
            std::fs::create_dir(root.join(directory)).unwrap();
            std::fs::write(root.join(directory).join("example.php"), "<?php").unwrap();
        }
        std::fs::write(root.join("nested/composer.json"), "{}").unwrap();
        std::fs::write(root.join("-literal.php"), "<?php").unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_build);
        let plan = project_members_build(&root, manifest, &reading.manifest_hash, None).unwrap();
        assert_eq!(&plan.argv[5..], ["./-literal.php", "./src/example.php"]);
        let errors = php_syntax_diagnostics("PHP Parse error: unexpected token in ./src/hello world.php on line 12\nErrors parsing ./src/hello world.php");
        assert_eq!(errors.len(), 1);
        assert_eq!(errors[0].path, "src/hello world.php");
        assert_eq!(errors[0].line, 12);
    }

    #[test]
    fn phpunit_plan_addresses_only_the_saved_file_and_qualified_method() {
        let workspace = tempfile::tempdir().unwrap();
        let root = workspace.path().canonicalize().unwrap();
        let project = root.join("project");
        let runner = project.join("deps/bin/phpunit");
        std::fs::create_dir_all(runner.parent().unwrap()).unwrap();
        std::fs::write(&runner, "<?php").unwrap();
        std::fs::write(project.join("composer.json"), r#"{"config":{"vendor-dir":"deps"}}"#).unwrap();
        let file = project.join("Widget Test.php");
        std::fs::write(&file, "<?php").unwrap();
        let command = testing::test_command(&root, &file, r"Sample\WidgetTest::testValue", "php").unwrap();
        assert_eq!(command.cwd, project);
        assert_eq!(command.argv[1], runner.to_str().unwrap());
        assert_eq!(command.argv[5], r"~\ASample\\WidgetTest::testValue(?: with data set .+)?\z~");
        assert_eq!(&command.argv[6..], ["--", file.to_str().unwrap()]);
        assert!(testing::test_command(&root, &file, "testValue.*", "php").is_err());
    }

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
        assert!(!initial.can_read_updates && !initial.can_check_updates);
        assert!(initial.can_resolve);
        let resolution = project_package_resolve(&root, manifest, &initial.manifest_hash).unwrap();
        assert_eq!(resolution.argv, ["composer", "update", "--minimal-changes", "--no-interaction", "--no-scripts", "--no-plugins"]);
        assert!(project_package_resolve(&root, manifest, "stale").is_err());
        assert_eq!(initial.packages[1].conditions, ["require-dev"]);
        let command = project_package_restore(&root, manifest, &initial.manifest_hash).unwrap();
        assert_eq!(command.cwd, project);
        assert_eq!(command.argv, ["composer", "install", "--no-interaction", "--no-scripts", "--no-plugins"]);
        assert_eq!(command.env[0].1, root.join(manifest).to_str().unwrap());
        assert_eq!(command.env[1].1, vendor.to_str().unwrap());

        let report = r#"{"packages":[{"name":"fixture/library","version":"1.2.3","require":{"php":"^8","fixture/leaf":"^3"}},{"name":"fixture/leaf","version":"3.4.5"}]}"#;
        std::fs::write(vendor.join("composer/installed.json"), report).unwrap();
        let inventory = project_packages(&root, manifest).unwrap();
        let (check, provider) = project_package_update_report(&root, manifest, &inventory.manifest_hash).unwrap();
        assert_eq!(check.argv, ["composer", "outdated", "--direct", "--format=json", "--no-interaction", "--no-scripts", "--no-plugins"]);
        let wire = br#"{"installed":[
            {"name":"fixture/TEST","version":"2.1.0","latest":"3.0.0","latest-status":"update-possible","direct-dependency":true},
            {"name":"fixture/library","version":"1.2.3","latest":"1.3.0","latest-status":"cooldown","direct-dependency":true},
            {"name":"fixture/leaf","version":"3.4.5","latest":"3.4.6","latest-status":"semver-safe-update","direct-dependency":false}
        ]}"#;
        let mut updates = (provider.parse)(&root.join(manifest), &project, wire).unwrap();
        resolve_package_update_reviews(&root, manifest, &inventory.manifest_hash, provider, &mut updates).unwrap();
        assert_eq!(updates.len(), 1);
        assert_eq!(updates[0].review_name.as_deref(), Some("fixture/test"));
        updates[0].latest = "dev-main".to_owned();
        resolve_package_update_reviews(&root, manifest, &inventory.manifest_hash, provider, &mut updates).unwrap();
        assert!(updates[0].review_name.is_none());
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

<storycode:file path="crates/hick-plugins/src/languages/php.rs"><storycode:paste select="#f-087f7a38d451-PLUGIN"/><storycode:paste select="#php-syntax-check"/><storycode:paste select="#phpunit-runner"/><storycode:paste select="#composer-inventory"/><storycode:paste select="#composer-install"/><storycode:paste select="#composer-updates"/><storycode:paste select="#composer-edit"/><storycode:paste select="#composer-witness"/></storycode:file>

</storycode:doc>
