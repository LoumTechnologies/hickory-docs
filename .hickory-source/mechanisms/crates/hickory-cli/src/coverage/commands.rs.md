<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/coverage/commands.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-024ef726fd84"></a>
## `crates/hickory-cli/src/coverage/commands.rs`

<a id="f-024ef726fd84-Plan"></a>
### `Plan`

Failing test bodies still produce native reports: Vitest explicitly reports on failure, and cargo-llvm-cov finishes its report despite failed bodies. Its successful export exit code does not turn failed structured test results into a successful test run.

Automated report paths live in a fresh private temporary directory outside the source tree. A renamed source root therefore cannot redirect report exports. The original source directory still supplies process working text; this does not claim frozen inputs or sandbox project-owned commands.

<storycode:copy id="f-024ef726fd84-Plan">
use super::*;
/// Private output is independent of the workspace path. Cleanup refuses a
/// replacement directory, so finishing a run never deletes foreign artifacts.
#[derive(Debug)]
pub(super) struct PrivateArtifacts { directory:Option<tempfile::TempDir>, identity:same_file::Handle, children:Vec<(PathBuf,same_file::Handle)>, executables:Vec<(PathBuf,same_file::Handle)> }
impl PrivateArtifacts {
 pub(super) fn new()->Result<Self>{let directory=tempfile::Builder::new().prefix("hickory-collector-").tempdir()?;let identity=same_file::Handle::from_path(directory.path())?;Ok(Self{directory:Some(directory),identity,children:vec![],executables:vec![]})}
 pub fn path(&self)->&Path{self.directory.as_ref().unwrap().path()}
 pub fn child(&mut self,name:&str)->Result<PathBuf>{ensure!(Path::new(name).components().count()==1&&matches!(Path::new(name).components().next(),Some(std::path::Component::Normal(_))),"Invalid private collector directory");let path=self.path().join(name);std::fs::create_dir(&path)?;self.children.push((path.clone(),same_file::Handle::from_path(&path)?));Ok(path)}
 pub fn hold_executable(&mut self, path: PathBuf) -> Result<()> {
    self.check()?;
    ensure!(path.parent() == Some(self.path()) && std::fs::symlink_metadata(&path)?.is_file(),
        "Expected a physical test binary in the private collector directory");
    self.executables.push((path.clone(), same_file::Handle::from_path(&path)?));
    self.check()
 }
 pub fn check(&self)->Result<()>{for(path,expected)in std::iter::once((self.path(),&self.identity)).chain(self.children.iter().map(|(path,identity)|(path.as_path(),identity))){let metadata=std::fs::symlink_metadata(path)?;ensure!(metadata.is_dir()&&!metadata.file_type().is_symlink()&&same_file::Handle::from_path(path)?==*expected,"Private collector artifact directory changed; report authority is unavailable");}
    for (path, expected) in &self.executables {
        ensure!(std::fs::symlink_metadata(path)?.is_file() && same_file::Handle::from_path(path)? == *expected,
            "Prepared coverage test binary changed");
    }
    Ok(())
 }
 pub fn read(&self,path:&Path,limit:u64)->Result<String>{
  use std::io::Read;self.check()?;let canonical=self.path().canonicalize()?;let relative=path.strip_prefix(self.path()).or_else(|_|path.strip_prefix(&canonical))?;let parts=relative.components().map(|part|match part{std::path::Component::Normal(value)=>Ok(value),_=>bail!("Unsafe private collector report path")}).collect::<Result<Vec<_>>>()?;ensure!(!parts.is_empty(),"Collector report file required");
  #[cfg(unix)] let file={use std::{ffi::CString,os::{fd::{AsRawFd,FromRawFd},unix::ffi::OsStrExt}};let mut parent=self.identity.as_file().try_clone()?;let mut walked=PathBuf::new();for(index,part)in parts.iter().enumerate(){let name=CString::new(part.as_bytes())?;let leaf=index+1==parts.len();let flags=libc::O_RDONLY|libc::O_NOFOLLOW|libc::O_CLOEXEC|if leaf{0}else{libc::O_DIRECTORY};let descriptor=unsafe{libc::openat(parent.as_raw_fd(),name.as_ptr(),flags)};ensure!(descriptor>=0,"Cannot read original private collector artifact: {}",std::io::Error::last_os_error());let opened=unsafe{std::fs::File::from_raw_fd(descriptor)};walked.push(part);if !leaf{if let Some((_,expected))=self.children.iter().find(|(path,_)|path==&self.path().join(&walked)){ensure!(same_file::Handle::from_file(opened.try_clone()?)?==*expected,"Private collector report parent was substituted");}}parent=opened;}parent};
  #[cfg(not(unix))] let file={bail!("Held-directory collector report import is unavailable on this host");std::fs::File::open(path)?};
  ensure!(file.metadata()?.is_file()&&file.metadata()?.len()<=limit,"Collector artifact exceeds its bounded regular-file limit");let mut bytes=Vec::new();file.take(limit+1).read_to_end(&mut bytes)?;ensure!(bytes.len()as u64<=limit,"Collector artifact grew beyond its read limit");self.check()?;Ok(String::from_utf8(bytes)?)
 }
}
impl Drop for PrivateArtifacts {fn drop(&mut self){if self.check().is_err(){if let Some(directory)=self.directory.take(){let _=directory.keep();}}}}
#[derive(Debug)]
pub(super) struct GoReplayStep {
    pub argv: Vec<String>,
    pub cwd: PathBuf,
    pub held: std::fs::File,
    pub report: PathBuf,
}

#[derive(Debug)]
pub(super) struct Plan {
    pub go_replay: Vec<GoReplayStep>,
    pub argv: Vec<String>,
    pub exact_results: bool,
    pub expected_case_ids: Option<std::collections::BTreeSet<String>>,
    pub selected_declarations: BTreeMap<String, (String, u32)>,
    pub artifacts: Option<PrivateArtifacts>,
    pub format: String,
    pub report: PathBuf,
    pub result: PathBuf,
    pub finish: Vec<String>,
    pub version: Vec<String>,
}
</storycode:copy>
<a id="f-024ef726fd84-strings"></a>
### `strings`

<storycode:copy id="f-024ef726fd84-strings">
fn strings(parts: &[&str]) -> Vec<String> {
    parts.iter().map(|s| s.to_string()).collect()
}
pub(super) fn vstest_filter(selectors:&[String])->String{selectors.iter().map(|name|format!("FullyQualifiedName={name}")).collect::<Vec<_>>().join("|")}
pub(super) fn native_vitest_discovery(project:&Path)->Result<Vec<String>>{
 let project=project.canonicalize()?;
 #[cfg(unix)]let(dev,ino)={use std::os::unix::fs::MetadataExt;let metadata=std::fs::metadata(&project)?;(metadata.dev().to_string(),metadata.ino().to_string())};
 #[cfg(not(unix))]let(dev,ino):(String,String)={bail!("Native discovery physical project binding is unavailable on this host")};
 let spec=json!({"mode":"discover","provider":"vitest","project":project,"project_dev":dev,"project_ino":ino});Ok(vec!["node".into(),"--input-type=module".into(),"--eval".into(),hick_plugins::testing::JAVASCRIPT_TEST_DRIVER.into(),spec.to_string()])
}
</storycode:copy>
<a id="f-024ef726fd84-js_runner"></a>
### `js_runner`

<storycode:copy id="f-024ef726fd84-js_runner">
pub(super) fn js_runner(project: &Path) -> Result<&'static str> {
    let source = std::fs::read_to_string(project.join("package.json"))?;
    let saved: Value = serde_json::from_str(source.trim_start_matches('\u{feff}'))?;
    hick_plugins::node_test_runner(&saved)
        .context("Declare one unambiguous Vitest or Jest package runner; no collector was started")
}
</storycode:copy>
<a id="f-024ef726fd84-python"></a>
### `python`

Resolve a uv member against the workspace boundary for both discovery and
collection. Keep the local virtual environment fallback for stand-alone
coverage requests without a uv workspace owner.

<storycode:copy id="f-024ef726fd84-python">
fn python(root: &Path, project: &Path) -> String {
    hick_project_env::python_interpreter(project, root)
        .map(|p| p.to_string_lossy().into_owned())
        .or_else(|| {
            let path = project.join(if cfg!(windows) {
                ".venv/Scripts/python.exe"
            } else {
                ".venv/bin/python"
            });
            path.is_file().then(|| path.to_string_lossy().into_owned())
        })
        .unwrap_or_else(|| "python3".into())
}
</storycode:copy>
<a id="f-024ef726fd84-discovery"></a>
### `discovery`

<storycode:copy id="f-024ef726fd84-discovery">
pub(super) struct GoCoverageScope<'a> {
    pub workfile: &'a str,
    pub patterns: &'a [String],
    pub module_dirs: Vec<PathBuf>,
}

impl<'a> GoCoverageScope<'a> {
    pub(super) fn checked(
        root: &Path, project: &Path, inventory: &hick_plugins::ProjectMembership,
        native: &'a hick_plugins::ManifestCommand, hashes: &BTreeMap<String, String>,
    ) -> Result<Self> {
        ensure!(native.cwd == project, "The saved Go coverage directory changed");
        let prefix = ["go", "test", "-count=1"].map(str::to_owned);
        let patterns = native.argv.strip_prefix(prefix.as_slice())
            .filter(|patterns| !patterns.is_empty()).context("Missing saved Go package patterns")?;
        let workfile = native.env.iter().find(|(key, _)| key == "GOWORK")
            .map(|(_, value)| value.as_str()).context("Missing saved Go workspace selection")?;
        let module_dirs = inventory.members.iter().map(|member| {
            ensure!(hashes.contains_key(member), "Go module manifest is outside the saved coverage snapshot: {member}");
            Ok(root.join(member).parent().context("Missing Go module directory")?.to_owned())
        }).collect::<Result<Vec<_>>>()?;
        Ok(Self { workfile, patterns, module_dirs })
    }

    pub(super) fn apply(&self, argv: &mut Vec<String>) {
        argv.pop();
        argv.extend_from_slice(self.patterns);
    }
}

pub(super) fn go_test_files(scope: Option<&GoCoverageScope<'_>>) -> Vec<String> {
    let mut argv = strings(&["go", "list", "-find", "-overlay=", "-json=Dir,ImportPath,GoFiles,CgoFiles,TestGoFiles,XTestGoFiles", "."]);
    if let Some(scope) = scope { scope.apply(&mut argv); }
    argv
}
pub(super) fn discovery(root: &Path, project: &Path, language: &str) -> Result<Vec<String>> {
    Ok(match language {
        "python" => vec![
            python(root, project),
            "-m".into(),
            "pytest".into(),
            "--collect-only".into(),
            "-q".into(),
        ],
        "rust" => strings(&["cargo", "test", "--", "--list"]),
        "go" => strings(&["go", "test", "-overlay=", "-json", "-list", "^(Test|Example|Fuzz)", "."]),
        // Keep one project’s listing together. A concurrent no-match
        // message can otherwise interrupt another project’s case list.
        language if uses_vstest_coverlet(language) => strings(&["dotnet", "test", "--list-tests", "-m:1"]),
        language if uses_phpunit(language) => hick_plugins::phpunit_project_command(project)?,
        "typescript" | "javascript" | "tsx" | "jsx" | "typescriptreact" | "javascriptreact" => {
            let runner = js_runner(project)?;
            if runner == "vitest" {
                native_vitest_discovery(project)?
            } else {
                strings(&[
                    "npx",
                    "--no-install",
                    "jest",
                    "--runInBand",
                    "--testNamePattern=a^",
                    "--json",
                    "--passWithNoTests",
                ])
            }
        }
        _ => bail!("No coverage collector is registered for this language"),
    })
}
</storycode:copy>
<a id="f-024ef726fd84-plan"></a>
### `plan`

<storycode:copy id="f-024ef726fd84-plan">
pub(super) fn plan(
    root: &Path,
    project: &Path,
    request: &Request,
    record: &mut Record,
) -> Result<Plan> {
    if let Some(name) = &request.profile {
        ensure!(
            request.action == "manual-start",
            "Application profiles require manual-start"
        );
        let original = record
            .metadata
            .manual
            .get(name)
            .context("Unknown manual profile")?;
        let profile = manual_profile(root, project, &record.id, original)?;
        ensure!(!profile.argv.is_empty(), "Manual profile has no command");
        ensure!(
            ["lcov", "coverage-py", "cobertura", "istanbul"].contains(&profile.format.as_str()),
            "Unsupported manual report format"
        );
        let report = root.join(&profile.report);
        ensure!(
            !Path::new(&profile.report).is_absolute(),
            "Manual report must be workspace-relative"
        );
        let mut ancestor = report.parent().context("Report parent required")?;
        while !ancestor.exists() {
            ancestor = ancestor.parent().context("Invalid report directory")?;
        }
        ensure!(
            ancestor.canonicalize()?.starts_with(root),
            "Report directory escapes workspace through symlink"
        );
        ensure!(
            report.starts_with(root)
                && !Path::new(&profile.report)
                    .components()
                    .any(|p| matches!(p, std::path::Component::ParentDir)),
            "Report must be in workspace"
        );
        std::fs::create_dir_all(report.parent().unwrap())?;
        // Refuse previous evidence: every session gets fresh collector output.
        ensure!(
            !report.exists(),
            "Manual report already exists. Configure a fresh report path or move the old report before collecting"
        );
        record.identity.collector = profile.collector.clone();
        record.identity.version = profile.version.clone();
        record.identity.configuration = serde_json::to_string(original)?;
        record.argv = profile.argv.clone();
        Ok(Plan {
            go_replay: Vec::new(),
            exact_results:false,
            expected_case_ids: None,
            selected_declarations: BTreeMap::new(),
            argv: profile.argv.clone(),
            artifacts: None,
            format: profile.format.clone(),
            report,
            result: PathBuf::new(),
            finish: profile.finish.clone(),
            version: vec![],
        })
    } else {
        let selectors = record
            .group
            .as_ref()
            .and_then(|g| record.metadata.groups.get(g))
            .map(|g| g.selectors.clone())
            .unwrap_or_default();
        automated(root, project, record, &selectors)
    }
}
</storycode:copy>
<a id="f-024ef726fd84-automated"></a>
### `automated`

The private pytest report uses the xUnit format that includes its collected
file and zero-based declaration line. This lets the retained result reach
the saved test declaration even when the workspace uses pytest's defaults.
PHPUnit uses the Composer project's local runner and source configuration.
Keep its Cobertura, JUnit and analysis cache paths in the held artifact
directory. A group selector matches the qualified method and its data sets.

<storycode:copy id="f-024ef726fd84-automated">
pub(super) fn automated(
    root: &Path,
    project: &Path,
    record: &mut Record,
    selectors: &[String],
) -> Result<Plan> {
    ensure!(
        selectors
            .iter()
            .all(|s| !s.starts_with('-') && !s.is_empty()),
        "Selectors cannot be runner options"
    );
    let mut private = PrivateArtifacts::new()?;
    if uses_phpunit(&record.language) {
        return phpunit_coverage(project, record, selectors, private);
    }
    if uses_busted_luacov(&record.language) {
        return busted_luacov(root, project, record, selectors, private, None);
    }
    if uses_minitest_coverage(&record.language) {
        return minitest_coverage(root, project, record, selectors, private, None);
    }
    if uses_bats_kcov(&record.language) {
        let selected = record.manifest.clone();
        if let Some(file) = selected.as_deref() {
            let (_, native) = validate_coverage_manifest(root, file, &record.identity.source_hashes)?;
            ensure!(native.cwd == project, "The saved Bats file directory changed");
        }
        return bats_kcov(root, project, record, selectors, private, selected.as_ref().map(std::slice::from_ref));
    }
    let artifacts = private.path().to_path_buf();
    // Providers may clean their report directory; the held private parent is never theirs to replace.
    let reports=private.child("reports")?;
    let report = artifacts.join("coverage");
    let result = artifacts.join("results");
    let report_arg = report.to_string_lossy().into_owned();
    let result_arg = result.to_string_lossy().into_owned();
    let (mut argv, format, mut collector, mut version) = match record.language.as_str() {
        "go" => {
            let mut argv = strings(&["go", "test", "-json", "-overlay=", "-count=1", "-covermode=set"]);
            argv.push(format!("-coverprofile={report_arg}"));
            if !selectors.is_empty() {
                ensure!(selectors.len() <= 128 && selectors.iter().all(|name| {
                    name.len() <= 256 && name.chars().all(|ch| ch.is_alphanumeric() || ch == '_')
                }), "Go run groups require literal top-level test names");
                let names = selectors.iter().map(|name| regex::escape(name)).collect::<Vec<_>>().join("|");
                argv.extend(["-run".into(), format!("^({names})$")]);
            }
            argv.push(".".into());
            (argv, "go-coverprofile", "go-coverprofile", strings(&["go", "version"]))
        }
        "python" => (
            vec![
                python(root, project),
                "-m".into(),
                "pytest".into(),
                "--cov=./".into(),
                "--cov-branch".into(),
                "-o".into(),format!("cache_dir={}",artifacts.join("pytest-cache").display()),
                format!("--cov-report=json:{report_arg}"),
                "-o".into(), "junit_family=xunit1".into(),
                format!("--junitxml={result_arg}"),
            ],
            "coverage-py",
            "pytest-cov",
            vec![
                python(root, project),
                "-m".into(),
                "coverage".into(),
                "--version".into(),
            ],
        ),
        "rust" => (
            strings(&["cargo", "llvm-cov", "test", "--ignore-run-fail", "--lcov", "--output-path", &report_arg]),
            "lcov",
            "cargo-llvm-cov",
            strings(&["cargo", "llvm-cov", "--version"]),
        ),
        language if uses_vstest_coverlet(language) => (
            strings(&[
                "dotnet",
                "test",
                "--collect:XPlat Code Coverage",
                "--results-directory",
                &artifacts.to_string_lossy(),
                "--logger",
                "trx;LogFilePrefix=hickory",
            ]),
            "cobertura",
            "coverlet",
            strings(&["dotnet", "list", "package", "--include-transitive"]),
        ),
        "typescript" | "javascript" | "tsx" | "jsx" | "typescriptreact" | "javascriptreact" => {
            let runner = js_runner(project)?;
            let mut argv = strings(&["npx", "--no-install", runner]);
            if runner == "vitest" {
                argv.push("run".into());
            }
            argv.extend(strings(&[
                "--coverage",
                "--coverage.clean=false",
                "--coverage.reportOnFailure=true",
                "--coverage.reporter=lcov",
                "--coverage.reportsDirectory",
                &reports.to_string_lossy(),
                "--reporter=json",
                "--outputFile",
                &result_arg,
            ]));
            if runner == "jest" {
                argv = strings(&[
                    "npx",
                    "--no-install",
                    "jest",
                    "--coverage",
                    "--coverageReporters=lcov",
                    "--coverageDirectory",
                    &reports.to_string_lossy(),
                    "--json",
                    "--outputFile",
                    &result_arg,
                ]);
            }
            (
                argv,
                "lcov",
                runner,
                strings(&["npx", "--no-install", runner, "--version"]),
            )
        }
        _ => bail!("Unsupported coverage language"),
    };
    match record.language.as_str() {
        "python" => argv.extend(selectors.iter().cloned()),
        "go" => {}
        "rust" => {
            if !selectors.is_empty() {
                argv.push("--".into());
                argv.extend(selectors.iter().cloned());
                if record.group.is_none() {
                    argv.push("--exact".into());
                }
            }
        }
        language if uses_vstest_coverlet(language) => {
            if !selectors.is_empty() {
                argv.extend([
                    "--filter".into(),
                    vstest_filter(selectors),
                ]);
            }
        }
        _ => {
            if !selectors.is_empty() {
                argv.extend([
                    "-t".into(),
                    selectors
                        .iter()
                        .map(|s| format!("^(?:{})$", regex::escape(s)))
                        .collect::<Vec<_>>()
                        .join("|"),
                ]);
            }
        }
    }
    if let Some(manifest) = record.manifest.as_deref() {
        let (inventory, native) = validate_coverage_manifest(root, manifest, &record.identity.source_hashes)?;
        if record.language == "python" {
            // Reuse the project's interpreter and explicit config before adding coverage flags.
            version[0] = native.argv[0].clone();
            argv.splice(..3, native.argv);
        } else if record.language == "rust" {
            ensure!(native.cwd == project, "The saved Cargo workspace directory changed");
            let path = root.join(manifest);
            let path = path.to_str().context("Cargo manifest path must be UTF-8")?;
            // --ignore-run-fail already keeps every test executable running.
            let mut flags = strings(&["--manifest-path", path]);
            if native.argv.iter().any(|arg| arg == "--workspace") {
                flags.push("--workspace".into());
            }
            argv.splice(3..3, flags);
        } else if record.language == "go" {
            GoCoverageScope::checked(root, project, &inventory, &native, &record.identity.source_hashes)?
                .apply(&mut argv);
        } else if uses_vstest_coverlet(&record.language) {
            let path = root.join(manifest);
            let path = path.to_str().context(".NET manifest path must be UTF-8")?;
            if uses_mtp_runner(&native.argv) {
                // Let the extensions name their files per module. A fixed name
                // lets projects overwrite each other's results in a solution.
                ensure!(selectors.is_empty(), "Microsoft Testing Platform coverage requires all tests in the selected manifest");
                collector = "mtp-codecoverage";
                argv = native.argv;
                argv.extend(strings(&["--results-directory", &artifacts.to_string_lossy(),
                    "--coverage", "--coverage-output-format", "cobertura", "--report-trx"]));
            } else {
                argv.insert(2, path.to_owned());
            }
            version.insert(2, path.to_owned());
        } else {
            bail!("This collector does not support exact manifest scope");
        }
    }
    record.argv = argv.clone();
    record.identity.collector = collector.into();
    // Exclude selectors and output paths: these change the contributing group, not instrumentation.
    record.identity.configuration = if collector == "go-coverprofile" {
        match record.manifest.as_deref().and_then(|path| Path::new(path).file_name().and_then(|name| name.to_str())) {
            Some("go.work") => "go-coverprofile:workspace:set:block-starts".into(),
            Some("go.mod") => "go-coverprofile:module:set:block-starts".into(),
            _ => "go-coverprofile:package:set:block-starts".into(),
        }
    } else {
        format!("{collector}:default-project-config:branch-requested")
    };
    let report = match collector {
        "vitest" | "jest" => reports.join("lcov.info"),
        _ => report,
    };
    Ok(Plan {
        go_replay: Vec::new(),
        exact_results:false,
            expected_case_ids: None,
            selected_declarations: BTreeMap::new(),
        argv,
        artifacts: Some(private),
        format: format.into(),
        report,
        result,
        finish: vec![],
        version,
    })
}

</storycode:copy>
<a id="f-024ef726fd84-manual_profile"></a>
### Prepare LuaCov and manual collector commands

Busted's native case handler writes the qualified name and declaration trace
into a private JSON file. Assertion traces can point into a helper and are used
for failure messages. LuaCov writes its statistics and LCOV report beside the
case artifact. Build the include patterns from the saved
Lua source snapshot so dependencies outside the workspace do not enter the
coverage report. The collector imports line counts through the same bounded
LCOV reader and source mapping used by other runners.

For failed-only reruns, load only the selected source files. Match each
registration against its own file, fully qualified name and freshly discovered
line. The private result confirms every selected case appeared once. This
keeps same-named passing cases in other files out of the rerun.

Bats runs the saved `.bats` files in the selected project. The runner's formatter
report preserves each suite's full path. That report and Kcov's Bash coverage go into separate held artifact directories.
Kcov reports line reachability for the run group. It can report a failed test
alongside valid source-bound coverage.

<storycode:copy id="f-024ef726fd84-manual_profile">
pub(super) fn phpunit_filter(selectors: &[String], include_data_sets: bool) -> Result<String> {
    ensure!(!selectors.is_empty(), "Select at least one PHPUnit case");
    let filters = selectors.iter().map(|name| {
        let literal = regex::escape(name).replace('~', r"\~");
        if include_data_sets && !name.contains(" with data set ") {
            format!("{literal}(?: with data set .+)?")
        } else {
            literal
        }
    }).collect::<Vec<_>>().join("|");
    ensure!(filters.len() <= 32_768, "PHPUnit selection exceeds the native filter limit");
    Ok(format!(r"~\A(?:{filters})\z~"))
}

fn phpunit_coverage(project: &Path, record: &mut Record, selectors: &[String], private: PrivateArtifacts) -> Result<Plan> {
    let mut argv = hick_plugins::phpunit_project_command(project)?;
    let version = vec![argv[0].clone(), argv[1].clone(), "--version".into()];
    argv.splice(1..1, ["-d".into(), "xdebug.mode=coverage".into()]);
    let report = private.path().join("coverage.xml");
    let result = private.path().join("junit.xml");
    argv.extend(strings(&[
        "--coverage-cobertura", report.to_str().context("PHPUnit coverage path must be UTF-8")?,
        "--log-junit", result.to_str().context("PHPUnit results path must be UTF-8")?,
        "--cache-directory", private.path().to_str().context("PHPUnit cache path must be UTF-8")?,
    ]));
    if !selectors.is_empty() {
        argv.extend(["--filter".into(), phpunit_filter(selectors, true)?]);
    }
    record.argv = argv.clone();
    record.identity.collector = "phpunit-cobertura".into();
    record.identity.configuration = "phpunit:project-configuration:line".into();
    Ok(Plan {
        go_replay: Vec::new(),
        argv,
        exact_results: false,
        expected_case_ids: None,
        selected_declarations: BTreeMap::new(),
        artifacts: Some(private),
        format: "cobertura".into(),
        report,
        result,
        finish: vec![],
        version,
    })
}

/// Encode Lua string literals without relying on JSON-specific escape syntax.
fn lua_string(value: &str) -> String {
    use std::fmt::Write;
    let mut quoted = String::from("\"");
    for byte in value.bytes() {
        match byte {
            b' '..=b'~' if !matches!(byte, b'\\' | b'\"') => quoted.push(char::from(byte)),
            _ => write!(quoted, "\\{byte:03}").expect("writing a string cannot fail"),
        }
    }
    quoted.push('"');
    quoted
}

// Keep --list's stubbed test bodies and hooks. Install the observer when the
// runner registers its first file, after it has installed the list filter.
const BUSTED_LIST_REPORTER: &str = r#"
local busted = require 'busted'
local path = require 'pl.path'
local json = require 'dkjson'
return function(options)
  local name = require 'busted.outputHandlers.base'().getFullName
  local cases, installed = {}, false
  return { subscribe = function()
    busted.subscribe({'register', 'file'}, function()
      if not installed then
        installed = true
        busted.subscribe({'test', 'end'}, function(element, _, status)
          if not (options.suppressPending and status == 'pending') then
            local trace = element.trace or {}
            local source = trace.source
            cases[#cases + 1] = {
              name = name(element), line = trace.currentline,
              path = source and source:sub(1, 1) == '@' and path.abspath(source:sub(2)) or nil,
            }
          end
          return nil, true
        end, {priority = 1})
      end
      return nil, true
    end, {priority = 1})
    busted.subscribe({'exit'}, function()
      local file = assert(io.open(result_path, 'wb'))
      assert(file:write(json.encode({version = 1, cases = cases})))
      assert(file:close())
      return nil, true
    end)
  end }
end
"#;

pub(super) fn busted_discovery(artifacts: &PrivateArtifacts, report: &Path) -> Result<Vec<String>> {
    let handler = artifacts.path().join("busted-list.lua");
    let result_path = lua_string(report.to_str().context("Busted case list path must be UTF-8")?);
    std::fs::write(&handler, format!("local result_path = {result_path}\n{BUSTED_LIST_REPORTER}"))?;
    Ok(strings(&["busted", "--ignore-lua", "--list", "--repeat", "1", "--output",
        handler.to_str().context("Busted list handler path must be UTF-8")?]))
}

// Use Busted's native event handler. Assertion traces can point into a
// helper, so carry the declaration trace from the test element itself.
const BUSTED_REPORTER: &str = r#"
local busted = require 'busted'
local json = require 'dkjson'
return function()
  local handler = require 'busted.outputHandlers.base'()
  local path = require 'pl.path'
  local function source_path(trace)
    local source = trace and trace.source
    return source and source:sub(1, 1) == '@' and path.abspath(source:sub(2)) or nil
  end
  local admitted, invalid = {}, false
  if selection then
    local group
    busted.subscribe({'file', 'start'}, function(file) group = file; return nil, true end)
    busted.subscribe({'describe', 'start'}, function(element) group = element; return nil, true end)
    busted.subscribe({'describe', 'end'}, function(_, parent) group = parent; return nil, true end)
    busted.subscribe({'file', 'end'}, function() group = nil; return nil, true end)
    busted.subscribe({'register', 'pending'}, function() return nil, false end, {priority = 1})
    busted.subscribe({'register', 'it'}, function(name, _, trace)
      local file = source_path(trace)
      local wanted = file and selection[file]
      if not wanted or type(name) ~= 'string' then return nil, false end
      local names, parent = {name}, group
      while parent and parent.descriptor ~= 'file' do
        table.insert(names, 1, parent.name or parent.descriptor)
        parent = busted.parent(parent)
      end
      if not parent then return nil, false end
      local qualified = table.concat(names, ' ')
      local line = wanted[qualified]
      if not line then return nil, false end
      admitted[file] = admitted[file] or {}
      if admitted[file][qualified] or trace.currentline ~= line then
        invalid = true
        return nil, false
      end
      admitted[file][qualified] = true
      return nil, true
    end, {priority = 1})
  end
  busted.subscribe({'suite', 'end'}, function()
    local cases = {}
    local function record(rows, status)
      for _, row in ipairs(rows) do
        local element = row.element
        if element.descriptor == 'it' or element.descriptor == 'pending' then
          local trace = element.trace or {}
          cases[#cases + 1] = {
            name = row.name, status = status, message = row.message,
            path = source_path(trace), line = trace.currentline,
          }
        end
      end
    end
    record(handler.successes, 'passed')
    record(handler.pendings, 'skipped')
    record(handler.failures, 'failed')
    record(handler.errors, 'failed')
    local complete = false
    if selection then
      local expected, observed = 0, {}
      for _, names in pairs(selection) do
        for _ in pairs(names) do expected = expected + 1 end
      end
      complete = not invalid and #cases == expected
      for _, case in ipairs(cases) do
        local file = case.path
        local names = file and selection[file]
        if not names or names[case.name] ~= case.line then
          complete = false
        else
          observed[file] = observed[file] or {}
          if observed[file][case.name] then complete = false end
          observed[file][case.name] = true
        end
      end
    end
    local file = assert(io.open(result_path, 'wb'))
    assert(file:write(json.encode({version = 1, cases = cases, hickory_exact_complete = complete})))
    assert(file:close())
    return nil, true
  end)
  return handler
end
"#;

pub(super) type BustedSelection = BTreeMap<String, BTreeMap<String, u32>>;

pub(super) fn busted_exact(
    root: &Path,
    project: &Path,
    record: &mut Record,
    selection: &BustedSelection,
) -> Result<Plan> {
    busted_luacov(root, project, record, &[], PrivateArtifacts::new()?, Some(selection))
}

fn busted_luacov(
    root: &Path,
    project: &Path,
    record: &mut Record,
    selectors: &[String],
    private: PrivateArtifacts,
    selection: Option<&BustedSelection>,
) -> Result<Plan> {
    let report = private.path().join("coverage.lcov");
    let result = private.path().join("results.json");
    let stats = private.path().join("luacov.stats");
    let config = private.path().join("luacov.lua");
    let reporter = private.path().join("busted-reporter.lua");
    let result_arg = result.to_str().context("Busted result path must be UTF-8")?;
    let mut contents = format!("local result_path = {}\nlocal selection = ", lua_string(result_arg));
    if let Some(selection) = selection {
        use std::fmt::Write;
        contents.push_str("{\n");
        for (file, cases) in selection {
            writeln!(contents, "  [{}] = {{", lua_string(file))?;
            for (name, line) in cases {
                writeln!(contents, "    [{}] = {line},", lua_string(name))?;
            }
            contents.push_str("  },\n");
        }
        contents.push('}');
    } else {
        contents.push_str("nil");
    }
    contents.push_str(BUSTED_REPORTER);
    std::fs::write(&reporter, contents)?;
    let mut includes = std::collections::BTreeSet::new();
    for source in record.identity.source_hashes.keys().filter(|name| name.ends_with(".lua")) {
        let absolute = root.join(source);
        let mut add = |path: &Path| {
            let normalized = path.to_string_lossy().replace('\\', "/");
            if let Some(stem) = normalized.strip_suffix(".lua") {
                includes.insert(lua_string(&hick_plugins::testing::lua_literal_pattern(stem)));
            }
        };
        add(&absolute);
        if let Ok(relative) = absolute.strip_prefix(project) {
            add(relative);
            add(&Path::new(".").join(relative));
        }
    }
    ensure!(!includes.is_empty(), "LuaCov requires saved Lua sources in this workspace");
    let includes = includes.into_iter().collect::<Vec<_>>().join(", ");
    std::fs::write(&config, format!(
        "return {{ statsfile = {}, reportfile = {}, reporter = 'lcov', runreport = true, include = {{{includes}}} }}\n",
        lua_string(stats.to_str().context("LuaCov stats path must be UTF-8")?),
        lua_string(report.to_str().context("LuaCov report path must be UTF-8")?),
    ))?;
    let mut argv = strings(&[
        "busted", "--ignore-lua", "--coverage", "--coverage-config-file",
        config.to_str().context("LuaCov config path must be UTF-8")?,
        "--output", reporter.to_str().context("Busted reporter path must be UTF-8")?, "--repeat", "1",
    ]);
    for name in selectors {
        argv.extend(["--filter".into(), hick_plugins::testing::lua_literal_pattern(name)]);
    }
    if let Some(selection) = selection {
        argv.extend(selection.keys().cloned());
    }
    record.argv = argv.clone();
    record.identity.collector = "busted-luacov".into();
    record.identity.configuration = "busted-luacov:workspace-snapshot:line".into();
    Ok(Plan {
        go_replay: Vec::new(),
        argv,
        exact_results: selection.is_some(),
        expected_case_ids: None,
        selected_declarations: BTreeMap::new(),
        artifacts: Some(private),
        format: "lcov".into(),
        report,
        result,
        finish: vec![],
        version: strings(&["busted", "--version"]),
    })
}

// The saved declarations choose which test files to load. Runtime outcomes
// come from Minitest, and the same project boundary limits measured files.
// A named group resolves literal class-qualified method names to the same
// IDs used by a replay. Each selection is checked against the loaded
// Minitest roster before any test methods start. The reporter also guards
// each start.
// Ruby counts physical executable lines. Retain zeroes and omit nil entries
// (comments and other non-executable lines) when writing LCOV.
const MINITEST_COVERAGE_DRIVER: &str = r##"
require 'json'
require 'coverage'
require 'minitest'

report, results, sources_file = ARGV.shift(3)
scope = JSON.parse(File.read(sources_file))
class HickoryCoverageReporter < Minitest::AbstractReporter
  def initialize(report, results, sources, selection)
    @report, @results, @sources, @selection = report, results, sources, selection
    @cases = []
  end

  def prerecord(klass, method)
    return unless @selection
    name = "#{klass}##{method}"
    unless @selection[name] == HickoryCoverageReporter.location(klass, method)
      raise "Minitest attempted a case outside the requested selection: #{name}"
    end
  end

  def self.location(klass, method)
    path, line = klass.instance_method(method).source_location
    [File.expand_path(path), line] if path
  end

  def record(result)
    path, line = result.source_location
    status = result.skipped? ? 'skipped' : (result.passed? ? 'passed' : 'failed')
    @cases << {name: "#{result.class_name}##{result.name}", status: status, path: path,
               line: line, message: result.failures.map(&:message).join("\n"), duration_ms: result.time * 1000}
  end

  def report
    saved_sources = @sources.each_with_object({}) { |path, paths| paths[path] = true }
    File.open(@report, 'w') do |file|
      Coverage.result.each do |path, measured|
        next unless saved_sources[File.expand_path(path)]
        file.puts "SF:#{path}"
        measured.fetch(:lines).each_with_index do |count, index|
          file.puts "DA:#{index + 1},#{count}" unless count.nil?
        end
        file.puts 'end_of_record'
      end
    end
    File.write(@results, JSON.generate(version: 1, cases: @cases))
  end
end

selection = scope.fetch('selection')
Minitest.define_singleton_method(:plugin_hickory_coverage_init) do |options|
  if selection
    candidates = Hash.new { |hash, name| hash[name] = [] }
    Minitest::Runnable.runnables.each do |klass|
      klass.runnable_methods.each do |method|
        name = "#{klass}##{method}"
        next unless selection.key?(name)
        candidates[name] << HickoryCoverageReporter.location(klass, method)
      end
    end
    unless selection.all? { |name, location| candidates[name] == [location] }
      raise 'Minitest could not confirm all requested methods at their saved declarations'
    end
    options[:filter] = /\A#{Regexp.union(selection.keys)}\z/
  end
  reporter << HickoryCoverageReporter.new(report, results, scope.fetch('sources'), selection)
end
Minitest.extensions << 'hickory_coverage'
Coverage.start(lines: true)
Minitest.autorun
scope.fetch('tests').each { |path| require path }
"##;

pub(super) fn minitest_replay(
    root: &Path, project: &Path, record: &mut Record, previous: &Record,
    wanted: &std::collections::BTreeSet<String>,
) -> Result<Plan> {
    ensure!(previous.identity.collector == "minitest-ruby-coverage", "Retained run did not use Minitest coverage");
    let ids = previous.tests.iter().map(|test| &test.id).collect::<std::collections::BTreeSet<_>>();
    ensure!(ids.len() == previous.tests.len(), "Retained Minitest identities are ambiguous");
    ensure!(!wanted.is_empty() && wanted.iter().all(|id| id.starts_with("minitest-v1:")),
        "Retained failures need exact Minitest identities and saved source");
    record.notes = format!("Failed-only rerun of {}. Original Minitest evidence is retained independently.", previous.id);
    minitest_coverage(root, project, record, &[], PrivateArtifacts::new()?, Some(wanted.clone()))
}

fn minitest_coverage(
    root: &Path, project: &Path, record: &mut Record, selectors: &[String], private: PrivateArtifacts,
    mut expected_case_ids: Option<std::collections::BTreeSet<String>>,
) -> Result<Plan> {
    let mut declarations = results::discover_ruby(root, project, &record.identity.source_hashes, &record.metadata)?;
    if expected_case_ids.is_some() || !selectors.is_empty() {
        exact::qualify("minitest-ruby-coverage", &mut declarations);
    }
    if !selectors.is_empty() {
        let names = selectors.iter().map(String::as_str).collect::<std::collections::BTreeSet<_>>();
        let mut remaining = names.clone();
        let mut ids = std::collections::BTreeSet::new();
        for case in &declarations {
            if let Some(name) = case.runner_name.as_deref().filter(|name| names.contains(name)) {
                ensure!(remaining.remove(name), "More than one saved Minitest declaration matches group selector {name}");
                ids.insert(case.id.clone());
            }
        }
        if let Some(name) = remaining.first() {
            bail!("No saved Minitest declaration matches group selector {name}. Use the full class#method name.");
        }
        expected_case_ids = Some(ids);
    }
    let selection = if let Some(expected) = &expected_case_ids {
        let mut selected = BTreeMap::new();
        let mut remaining = expected.clone();
        for case in declarations.iter().filter(|case| expected.contains(&case.id)) {
            let name = case.runner_name.as_deref().context("Saved Minitest name missing")?;
            let path = safe_path(root, case.path.as_deref().context("Saved Minitest path missing")?)?;
            let line = case.line.context("Saved Minitest line missing")?;
            ensure!(remaining.remove(&case.id) && selected.insert(name, (path, line)).is_none(),
                "More than one saved declaration matches a selected Minitest case");
        }
        ensure!(remaining.is_empty(), "A selected Minitest case no longer has a matching saved declaration");
        Some(selected)
    } else {
        None
    };
    let files = declarations.iter().filter_map(|test| test.path.as_deref())
        .map(|path| safe_path(root, path)).collect::<Result<std::collections::BTreeSet<_>>>()?;
    ensure!(!files.is_empty(), "The project has no saved Minitest declarations");
    let sources = record.identity.source_hashes.keys().map(|path| root.join(path))
        .filter(|path| results::ruby_project_source(project, path))
        .filter(|path| !path.to_string_lossy().chars().any(char::is_control)).collect::<Vec<_>>();
    let driver = private.path().join("minitest-coverage.rb");
    let inputs = private.path().join("sources.json");
    let report = private.path().join("coverage.lcov");
    let result = private.path().join("minitest.json");
    std::fs::write(&driver, MINITEST_COVERAGE_DRIVER)?;
    std::fs::write(&inputs, serde_json::to_vec(&json!({"tests":files,"sources":sources,"selection":selection}))?)?;
    let mut argv = if project.join("Gemfile").is_file() {
        strings(&["bundle", "exec", "ruby"])
    } else {
        strings(&["ruby"])
    };
    let mut version = argv.clone();
    version.extend(strings(&["-rminitest", "-e", "puts \"#{RUBY_VERSION} / Minitest #{Minitest::VERSION}\""]));
    argv.extend(strings(&["-Itest", "--"]));
    for path in [&driver, &report, &result, &inputs] {
        argv.push(path.to_str().context("Minitest artifact path must be UTF-8")?.into());
    }
    record.argv = argv.clone();
    record.identity.collector = "minitest-ruby-coverage".into();
    record.identity.configuration = "minitest-ruby-coverage:workspace-snapshot:line".into();
    Ok(Plan { go_replay: Vec::new(), argv, exact_results: false, expected_case_ids, selected_declarations: BTreeMap::new(), artifacts: Some(private),
        format: "lcov".into(), report, result, finish: vec![], version })
}

pub(super) fn bats_files_exact(root: &Path, project: &Path, record: &mut Record, names: &[String], files: &[String]) -> Result<Plan> {
    bats_kcov(root, project, record, names, PrivateArtifacts::new()?, Some(files))
}

fn bats_kcov(
    root: &Path,
    project: &Path,
    record: &mut Record,
    selectors: &[String],
    mut private: PrivateArtifacts,
    exact_files: Option<&[String]>,
) -> Result<Plan> {
    let report = private.child("kcov")?;
    let results = private.child("bats")?;
    // The formatter stream preserves full suite paths, while JUnit can
    // collapse the suites to identical basenames.
    let formatter = private.path().join("bats-formatter");
    std::fs::write(&formatter, "#!/bin/sh\nexec cat\n")?;
    #[cfg(unix)]
    {
        use std::os::unix::fs::PermissionsExt;
        std::fs::set_permissions(&formatter, std::fs::Permissions::from_mode(0o700))?;
    }
    #[cfg(not(unix))]
    bail!("Bats coverage collection requires an executable shell formatter");
    let root_arg = root.to_str().context("Kcov workspace path must be UTF-8")?;
    ensure!(!root_arg.contains(','), "Kcov cannot scope coverage to a path containing commas");
    let mut files = Vec::new();
    for file in record.identity.source_hashes.keys() {
        if !is_bats_source(Path::new(file)) || exact_files.is_some_and(|scope| !scope.contains(file)) { continue; }
        let absolute = root.join(file);
        let Ok(relative) = absolute.strip_prefix(project) else { continue; };
        let current = safe_path(root, file)?;
        ensure!(current == absolute && current.is_file(), "Bats test source changed before collection");
        files.push(format!("./{}", relative.display()));
    }
    ensure!(!files.is_empty(), "No saved .bats files in this project");
    ensure!(files.len() <= 1024 && files.iter().map(|file| file.len() + 1).sum::<usize>() <= 65536,
        "Bats run exceeds the saved source scope limit. Select a smaller project directory.");
    let mut argv = strings(&[
        "kcov", "--bash-dont-parse-binary-dir", &format!("--include-path={root_arg}"),
        report.to_str().context("Kcov report path must be UTF-8")?,
        "bats", "--tap", "--report-formatter",
        formatter.to_str().context("Bats formatter path must be UTF-8")?, "--output",
        results.to_str().context("Bats report path must be UTF-8")?,
    ]);
    if !selectors.is_empty() {
        let names: Vec<_> = selectors.iter().map(String::as_str).collect();
        argv.extend(["--filter".into(), hick_plugins::testing::bats_name_pattern(&names)]);
    }
    argv.extend(files);
    record.argv = argv.clone();
    record.identity.collector = "bats-kcov".into();
    record.identity.configuration = "bats-kcov:workspace-bash-line-reachability".into();
    Ok(Plan {
        go_replay: Vec::new(),
        argv,
        exact_results: false,
        expected_case_ids: None,
        selected_declarations: BTreeMap::new(),
        artifacts: Some(private),
        format: "cobertura".into(),
        report,
        result: results.join("report.log"),
        finish: vec![],
        version: strings(&["kcov", "--version"]),
    })
}

pub(super) fn manual_profile(
    root: &Path,
    project: &Path,
    id: &str,
    original: &ManualProfile,
) -> Result<ManualProfile> {
    let mut profile = original.clone();
    let base = |text: &str| {
        text.replace("{root}", &root.to_string_lossy())
            .replace("{project}", &project.to_string_lossy())
            .replace("{run}", id)
    };
    profile.report = base(&profile.report);
    let report = root.join(&profile.report).to_string_lossy().into_owned();
    for argv in [
        &mut profile.argv,
        &mut profile.finish,
        &mut profile.checkpoint,
    ] {
        for arg in argv {
            *arg = base(arg).replace("{report}", &report);
        }
    }
    Ok(profile)
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/coverage/commands.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/coverage/commands.rs"><storycode:paste select="#f-024ef726fd84-Plan"/><storycode:paste select="#f-024ef726fd84-strings"/><storycode:paste select="#f-024ef726fd84-js_runner"/><storycode:paste select="#f-024ef726fd84-python"/><storycode:paste select="#f-024ef726fd84-discovery"/><storycode:paste select="#f-024ef726fd84-plan"/><storycode:paste select="#f-024ef726fd84-automated"/><storycode:paste select="#f-024ef726fd84-manual_profile"/></storycode:file>

</storycode:doc>
