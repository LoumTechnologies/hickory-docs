<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/python.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-3783720f4686"></a>
## `crates/hick-plugins/src/languages/python.rs`

<a id="f-3783720f4686-PLUGIN"></a>
### `PLUGIN`

The code-model declaration makes Python discoverable through the same PATH and
project-local model cache as other languages. Installation remains explicit;
registering the provider does not execute project code.

Python's project Build action compiles saved source to check syntax, and
the registered manifest adapter sends its line and column through the shared
Problems workflow. The focused fixture exercises scope and diagnostic decoding.

Projects Test runs pytest from the selected project's directory. Use the
same configured interpreter as Build. A selected pytest INI file is passed
explicitly so test discovery honors that file even when another config is
present.

Projects coverage for `pyproject.toml` uses the same directory and resolves
the workspace interpreter within the same boundary. The test fixture below
selects a uv workspace member and checks both advertised targets. For an
explicit INI selection, coverage uses the manifest scope so discovery and
collection can reuse the same pytest command and its `-c` argument.

Analyze runs Ruff with its project configuration. Prefer the executable
installed beside the selected Python interpreter, when present. Explicitly
disable fixes even when the project's Ruff settings enable them. Read one
JSON record at a time so Problems can retain the full diagnostic span as the
terminal fills. Ruff reports Unicode scalar columns. The engine checks both
coordinates against the saved bytes before the editor selects them.

<storycode:copy id="f-3783720f4686-PLUGIN">
use super::{dap, dap_install, index_install, lsp, lsp_install};
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "python",
    languages: &["python"],
    interfaces: &[
        Interface::SessionWrites {
            aliases: &["python", "py"],
            extract: crate::session_writes::extract_python_writes,
        },
        Interface::EditorEnvironment {
            kinds: &["pyright", "pylsp"],
            settings: editor_settings,
            root: editor_root,
        },
        Interface::Structure {
            languages: &["python"],
            language: |_| "python",
            grammar: |_| Some(tree_sitter_python::LANGUAGE.into()),
        },
        Interface::ProjectEnvironment {
            provider: || Box::new(hick_project_env::providers::uv::Uv),
        },
        Interface::Project {
            markers: &[
                "pyproject.toml",
                "pytest.ini",
                "setup.py",
                "requirements.txt",
            ],
        },
        Interface::ProjectMembers {
            extensions: &[],
            matches_name: |name| name == "pyproject.toml",
            read: |_, _, source| {
                source.trim_start_matches('\u{feff}').parse::<toml_edit::DocumentMut>()?;
                Ok(Vec::new())
            },
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |_| false,
                configurations: |_, _, _| Ok(Vec::new()),
                command: Some(|root, manifest, _, _| python_syntax_check(root, manifest)),
                rebuild: None,
                clean: None,
                additional_commands: &[AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Pack,
                    configurations: None,
                    available: python_has_build_backend,
                    command: |_, manifest, _, _| python_pack(manifest),
                }, PYTEST_SUITE, AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Analyze,
                    configurations: Some(|_, _, source| {
                        let choices = uv_manages_project(source)?.then(|| ProjectBuildConfiguration {
                            configuration: "Workspace package vulnerabilities".into(),
                            platform: "uv".into(), framework: None,
                        });
                        Ok(choices.into_iter().collect())
                    }),
                    available: |_| true,
                    command: |root, manifest, source, choice| match choice {
                        Some(_) => uv_audit(root, manifest, source),
                        None => python_analyze(root, manifest),
                    },
                }],
                diagnostics: python_project_diagnostics,
                source_extensions: &["py", "pyi"],
            }),
            edit: None,
        },
        Interface::ProjectPackages {
            extensions: &[],
            file_names: &["pyproject.toml"],
            read: pyproject_dependencies,
            read_restore: |_| Some(uv_locked_packages),
            restore_command: uv_restore_command,
            resolve_command: None,
            check_updates: Some(uv_check_updates),
            update_report: Some(PackageUpdateReportProvider {
                command: uv_update_report_command,
                parse: read_uv_update_report,
                updates_exit_code: None,
                report_on_stderr: false,
                fold_name: Some(|name| python_group_key(name).unwrap_or_else(|_| name.to_ascii_lowercase())),
                can_review: Some(|_, declaration| uv_update_can_review(declaration)),
                can_review_shared: None,
            }),
            shared_versions: None,
            edit: |_| Some(edit_pyproject_dependency),
        },
        Interface::RuntimeObservation {
            provider: "cpython-hooks-v1",
            script: include_str!("python_observer.py"),
        },
        Interface::Profiling {
            provider: "cpython-cprofile-v1",
            script: include_str!("python_observer.py"),
        },
        Interface::TypedClient {
            languages: &["python"],
            target: crate::typed_client::emit::Target::Python,
        },
        Interface::ProjectCoverage {
            language: |path, _| (path.file_name().and_then(|name| name.to_str()) == Some("pyproject.toml"))
                .then_some("python"),
            scope: ProjectCoverageScope::Directory,
            requires_test: true,
        },
        Interface::TestCoverage(CoverageProvider::PytestCov),
        Interface::TestRunner {
            debug: Some(test_debug_command),
            plan: test_command,
            detect: Some(crate::testing::candidates::python),
            scope: crate::testing::Scope::File,
        },
        Interface::Formula(FormulaBackend {
            language: "python",
            aliases: &["python", "py", "python3"],
            file_name: "python_backend.py",
            interpreters: &["python3", "python"],
            source: include_str!("python_backend.py"),
        }),
        Interface::Syntax {
            file_names: &[],
            extensions: &[("py", "python", crate::routing::Highlight::Editor)],
        },
        Interface::Lsp {
            candidates: lsp::C_PYTHON,
            project_dirs: &[],
            installer: Some(&lsp_install::PYTHON),
        },
        Interface::Dap {
            candidates: dap::C_PYTHON,
            project_dirs: &[],
            installer: Some(&dap_install::PYTHON),
        },
        Interface::CodeModel {
            bin: "hick-model-python",
        },
        Interface::Indexer {
            bin: "scip-python",
            args: &["index", "."],
            output_flag: "--output",
            installer: Some(&index_install::PYTHON),
        },
    ],
};
</storycode:copy>
<a id="f-3783720f4686-test_command"></a>
### `test_command`

<storycode:copy id="f-3783720f4686-test_command">
// pytest can own a test suite in a directory without a Python build manifest.
pub static PYTEST_PROJECTS: Plugin = Plugin {
    id: "pytest-projects",
    languages: &[],
    interfaces: &[
        Interface::ProjectCoverage {
            language: |path, _| pytest_config_name(path.file_name()?.to_str()?).then_some("python"),
            scope: ProjectCoverageScope::Manifest,
            requires_test: true,
        },
        Interface::ProjectMembers {
            extensions: &[],
            matches_name: pytest_config_name,
            read: |_, _, _| Ok(Vec::new()),
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |_| false,
                configurations: |_, _, _| Ok(Vec::new()),
                command: None,
                rebuild: None,
                clean: None,
                additional_commands: &[PYTEST_SUITE],
                diagnostics: |_| Vec::new(),
                source_extensions: &[],
            }),
            edit: None,
        },
    ],
};
fn pytest_config_name(name: &str) -> bool {
    matches!(name, "pytest.ini" | ".pytest.ini")
}
// Use the same configured interpreter as source Run and editor services so
// the syntax check recognizes the project's Python grammar. Its site and
// startup hooks remain outside the check even in a virtual environment.
// Compile saved bytes to honor Python's encoding declaration. Isolated,
// site-free startup keeps workspace modules and site hooks out of the check.
// Write one structured header per error so terminal styling, paths with
// spaces, and the interpreter's human traceback layout cannot shift fields.
const PYTHON_SYNTAX_DRIVER: &str = r#"
import json
import sys

failed = False
for path in sys.argv[1:]:
    try:
        with open(path, 'rb') as source:
            compile(source.read(), path, 'exec', dont_inherit=True)
    except SyntaxError as error:
        row = [path, error.lineno or 0, max(1, error.offset or 1), type(error).__name__, error.msg]
        print('Python syntax: ' + json.dumps(row), flush=True)
        failed = True
    except OSError as error:
        print('Could not read ' + path + ': ' + str(error), flush=True)
        failed = True
sys.exit(1 if failed else 0)
"#;

fn python_syntax_check(root: &Path, manifest: &Path) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = manifest.parent().context("Missing Python project directory")?;
    let files = super::saved_syntax_paths(cwd, "Python", python_syntax_path,
        |path| matches!(path.file_name().and_then(|name| name.to_str()),
            Some(".venv" | "venv" | ".tox" | ".nox" | "__pycache__" | ".pytest_cache" | "build" | "dist"))
            || path.join("pyvenv.cfg").is_file()
            || path.join("pyproject.toml").symlink_metadata().is_ok(),
    )?;
    let executable = project_python(root, cwd)?;
    let argv = std::iter::once(executable)
        .chain(["-I", "-S", "-c", PYTHON_SYNTAX_DRIVER].into_iter().map(str::to_owned))
        .chain(files).collect();
    Ok((cwd.to_owned(), argv).into())
}

fn project_python(root: &Path, directory: &Path) -> anyhow::Result<String> {
    match hick_project_env::python_interpreter(directory, root) {
        Some(path) => path.into_os_string().into_string()
            .map_err(|_| anyhow::anyhow!("The project Python interpreter path must be UTF-8")),
        None => Ok("python3".into()),
    }
}

fn python_analyze(root: &Path, manifest: &Path) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = manifest.parent().context("Missing Python project directory")?;
    let local = hick_project_env::python_interpreter(cwd, root).and_then(|python| {
        let executable = python.parent()?.join(if cfg!(windows) { "ruff.exe" } else { "ruff" });
        executable.is_file().then_some(executable)
    });
    let executable = local.map(|path| path.into_os_string().into_string())
        .transpose().map_err(|_| anyhow::anyhow!("The Ruff executable path must be UTF-8"))?
        .unwrap_or_else(|| "ruff".into());
    let mut argv = vec![executable];
    argv.extend(["check", "--no-fix", "--no-cache", "--output-format=json-lines", "."].map(str::to_owned));
    Ok(ManifestCommand { cwd: cwd.to_owned(), argv, env: vec![("NO_COLOR".into(), "1".into())], input: None })
}

const PYTEST_SUITE: AdditionalProjectCommand = AdditionalProjectCommand {
    operation: ProjectBuildOperation::Test,
    configurations: None,
    available: |_| true,
    command: |root, manifest, _, _| python_test_suite(root, manifest),
};

fn python_test_suite(root: &Path, manifest: &Path) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let directory = manifest.parent().context("Missing Python test project directory")?;
    let mut argv = vec![project_python(root, directory)?, "-m".into(), "pytest".into()];
    if manifest.extension().is_some_and(|extension| extension == "ini") {
        argv.extend(["-c".into(), manifest.to_str().context("The pytest config path must be UTF-8")?.into()]);
    }
    Ok((directory.to_owned(), argv).into())
}

// Pack applies only when the saved project declares which backend to run.
// Let uv build both artifacts. Keep the output folder local and leave its
// existing files and ignore rules in place.
fn python_has_build_backend(source: &str) -> bool {
    source.trim_start_matches('\u{feff}').parse::<toml_edit::DocumentMut>()
        .is_ok_and(|manifest| manifest.get("build-system").and_then(|item| item.get("build-backend"))
            .and_then(toml_edit::Item::as_str).is_some_and(|name| !name.trim().is_empty()))
}

fn python_pack(manifest: &Path) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = manifest.parent().context("Missing Python project directory")?;
    let output = cwd.join("dist");
    match std::fs::symlink_metadata(&output) {
        Ok(metadata) => anyhow::ensure!(metadata.is_dir() && !metadata.file_type().is_symlink(),
            "Python Pack requires dist to be an ordinary project directory"),
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => {}
        Err(error) => return Err(error).context("Inspecting the Python package output directory"),
    }
    let argv = ["uv", "build", "--no-python-downloads", "--no-create-gitignore", "--out-dir", "dist", "--", "."]
        .into_iter().map(str::to_owned).collect();
    Ok((cwd.to_owned(), argv).into())
}

#[cfg(test)]
#[test]
fn python_pack_requires_a_saved_backend_and_ordinary_output() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let manifest = Path::new("pyproject.toml");
    let source = "[project]\nname = \"fixture\"\n";
    std::fs::write(root.join(manifest), source).unwrap();
    let reading = project_membership(&root, manifest).unwrap();
    assert!(reading.can_build && !reading.can_pack);
    let pack = |hash: &str| project_members_build_operation(&root, manifest, hash, None, ProjectBuildOperation::Pack);
    assert!(pack(&reading.manifest_hash).is_err());

    let source = format!("{source}[build-system]\nbuild-backend = \"uv_build\"\nrequires = [\"uv_build\"]\n");
    std::fs::write(root.join(manifest), &source).unwrap();
    let changed = project_membership(&root, manifest).unwrap();
    assert!(changed.can_pack);
    assert!(pack(&reading.manifest_hash).is_err());
    let command = pack(&changed.manifest_hash).unwrap();
    assert_eq!(command.cwd, root);
    assert_eq!(command.argv, ["uv", "build", "--no-python-downloads", "--no-create-gitignore", "--out-dir", "dist", "--", "."]);

    std::fs::write(root.join("dist"), "").unwrap();
    assert!(pack(&changed.manifest_hash).is_err());
    #[cfg(unix)]
    {
        std::fs::remove_file(root.join("dist")).unwrap();
        let outside = tempfile::tempdir().unwrap();
        std::os::unix::fs::symlink(outside.path(), root.join("dist")).unwrap();
        assert!(pack(&changed.manifest_hash).is_err());
    }
}

fn python_syntax_path(path: &Path) -> bool {
    matches!(path.extension().and_then(|extension| extension.to_str()), Some("py" | "pyi"))
}

fn python_project_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    #[derive(serde::Deserialize)]
    struct Position {
        row: u32,
        column: u32,
    }

    #[derive(serde::Deserialize)]
    struct RuffDiagnostic {
        filename: String,
        code: Option<String>,
        severity: Option<String>,
        location: Position,
        end_location: Option<Position>,
        message: String,
    }

    let lint_rows = output.lines().filter_map(|line| {
        let report: RuffDiagnostic = serde_json::from_str(line).ok()?;
        let Position { row: line, column } = report.location;
        if !python_syntax_path(Path::new(&report.filename)) || line == 0 || column == 0 { return None; }
        // Older Ruff releases leave the rule code null for syntax errors
        // and omit severity altogether.
        let code = report.code.unwrap_or_else(|| "invalid-syntax".into());
        let severity = match report.severity.as_deref() {
            Some("error") => "error",
            Some("warning") => "warning",
            Some("info") => "info",
            _ if code == "invalid-syntax" => "error",
            _ => "warning",
        };
        let end = report.end_location.map(|position| BuildDiagnosticEnd::Position {
            line: position.row, column: position.column,
        });
        Some(BuildDiagnostic {
            path: report.filename, line, column, column_unit: BuildColumnUnit::UnicodeScalar, end,
            severity: severity.into(), code, message: report.message,
        })
    });
    python_syntax_diagnostics(output).into_iter().chain(lint_rows).take(512).collect()
}

fn python_syntax_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    output.lines().filter_map(|row| {
        let record = row.trim().strip_prefix("Python syntax: ")?;
        let (path, line, column, code, message) =
            serde_json::from_str::<(String, u32, u32, String, String)>(record).ok()?;
        let path = path.strip_prefix("./")?;
        if !python_syntax_path(Path::new(path)) || column == 0 { return None; }
        Some(BuildDiagnostic {
            path: path.to_owned(), line, column, column_unit: BuildColumnUnit::UnicodeScalar, end: None,
            severity: "error".to_owned(), code, message,
        })
    }).take(512).collect()
}

#[cfg(test)]
#[test]
fn python_project_analyze_uses_ruff_without_fixes_and_parses_positions() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let manifest = Path::new("pyproject.toml");
    std::fs::write(root.join(manifest), "[tool.ruff]\nfix = true\n").unwrap();
    let reading = project_membership(&root, manifest).unwrap();
    assert!(reading.can_analyze);
    let plan = project_members_build_operation(&root, manifest, &reading.manifest_hash, None, ProjectBuildOperation::Analyze).unwrap();
    assert_eq!(plan.cwd, root);
    assert_eq!(plan.argv, ["ruff", "check", "--no-fix", "--no-cache", "--output-format=json-lines", "."]);
    let rows = project_build_diagnostics(manifest, concat!(
        r#"{"filename":"with spaces.py","code":"F821","location":{"row":1,"column":19},"end_location":{"row":1,"column":26},"message":"Undefined name","severity":"error"}"#,
        "\n",
        r#"{"filename":"syntax.py","code":null,"location":{"row":2,"column":1},"end_location":{"row":2,"column":1},"message":"SyntaxError: unexpected EOF"}"#,
        "\nunrelated terminal output",
    )).unwrap();
    assert_eq!(rows.len(), 2);
    assert_eq!((&*rows[0].path, rows[0].column, &*rows[0].code), ("with spaces.py", 19, "F821"));
    assert_eq!(rows[0].column_unit, BuildColumnUnit::UnicodeScalar);
    assert_eq!(rows[0].end, Some(BuildDiagnosticEnd::Position { line: 1, column: 26 }));
    assert_eq!((&*rows[1].code, &*rows[1].severity), ("invalid-syntax", "error"));
}

#[cfg(test)]
#[test]
fn python_syntax_build_selects_the_project_and_retains_scalar_columns() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let manifest = Path::new("pyproject.toml");
    std::fs::write(root.join(manifest), "[project]\nname = \"fixture\"\n").unwrap();
    for folder in ["src", "nested", ".venv", "custom-env"] {
        std::fs::create_dir(root.join(folder)).unwrap();
        std::fs::write(root.join(folder).join("with spaces.py"), "broken (").unwrap();
    }
    std::fs::write(root.join("nested/pyproject.toml"), "").unwrap();
    std::fs::write(root.join("custom-env/pyvenv.cfg"), "").unwrap();
    std::fs::write(root.join("-stub.pyi"), "value: str").unwrap();
    let report = project_membership(&root, manifest).unwrap();
    assert!(report.can_build);
    let plan = project_members_build(&root, manifest, &report.manifest_hash, None).unwrap();
    assert_eq!(&plan.argv[..4], ["python3", "-I", "-S", "-c"]);
    assert_eq!(&plan.argv[5..], ["./-stub.pyi", "./src/with spaces.py"]);
    let rows = python_syntax_diagnostics(r#"Python syntax: ["./src/with spaces.py", 8, 12, "SyntaxError", "invalid syntax"]"#);
    assert_eq!(rows.len(), 1);
    assert_eq!((&*rows[0].path, rows[0].line, rows[0].column), ("src/with spaces.py", 8, 12));
    assert_eq!(rows[0].column_unit, BuildColumnUnit::UnicodeScalar);
}

#[cfg(test)]
#[test]
fn python_build_and_test_use_the_declared_uv_workspace_interpreter() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let member = root.join("package");
    std::fs::create_dir(&member).unwrap();
    std::fs::write(member.join("pyproject.toml"), "[project]\nname = \"member\"\n").unwrap();
    std::fs::write(member.join("module.py"), "value = 1").unwrap();
    let owner = root.join("pyproject.toml");
    std::fs::write(&owner, "[tool.uv.workspace]\nmembers = [\"package\"]\n").unwrap();
    let python = hick_project_env::providers::uv::environment(&root).join(if cfg!(windows) {
        "Scripts/python.exe"
    } else {
        "bin/python"
    });
    assert!(python.strip_prefix(&root).is_ok_and(|relative| relative.components()
        .all(|part| matches!(part, std::path::Component::Normal(_)))));
    std::fs::create_dir_all(python.parent().unwrap()).unwrap();
    std::fs::write(&python, "").unwrap();

    let manifest = Path::new("package/pyproject.toml");
    let reading = project_membership(&root, manifest).unwrap();
    let plan = project_members_build(&root, manifest, &reading.manifest_hash, None).unwrap();
    assert_eq!(plan.cwd, member);
    assert_eq!(plan.argv[0], python.to_str().unwrap());
    assert_eq!(&plan.argv[1..4], ["-I", "-S", "-c"]);
    assert_eq!(&plan.argv[5..], ["./module.py"]);
    assert!(reading.can_test);
    assert_eq!(reading.coverage, Some(ProjectCoverageTarget {
        path: "package".into(),
        language: "python",
    }));
    let test = project_members_build_operation(&root, manifest, &reading.manifest_hash, None, ProjectBuildOperation::Test).unwrap();
    assert_eq!(test.cwd, member);
    assert_eq!(test.argv, [python.to_str().unwrap(), "-m", "pytest"]);

    let ini = Path::new("package/.pytest.ini");
    std::fs::write(root.join(ini), "[pytest]\ntestpaths = checks\n").unwrap();
    let config = project_membership(&root, ini).unwrap();
    assert!(config.can_test && !config.can_build);
    assert_eq!(config.coverage, Some(ProjectCoverageTarget {
        path: "package/.pytest.ini".into(),
        language: "python",
    }));
    let test = project_members_build_operation(&root, ini, &config.manifest_hash, None, ProjectBuildOperation::Test).unwrap();
    assert_eq!(test.argv, [python.to_str().unwrap(), "-m", "pytest", "-c", root.join(ini).to_str().unwrap()]);
    std::fs::write(root.join(ini), "[pytest]\n").unwrap();
    assert!(project_members_build_operation(&root, ini, &config.manifest_hash, None, ProjectBuildOperation::Test).is_err());

    std::fs::write(&owner, "[tool.uv.workspace]\nmembers = [\"other\"]\n").unwrap();
    let plan = project_members_build(&root, manifest, &reading.manifest_hash, None).unwrap();
    assert_eq!(plan.argv[0], "python3");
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

    let dir = nearest(root, file, "pyproject.toml")
        .or_else(|| nearest(root, file, "pytest.ini"))
        .or_else(|| nearest(root, file, "setup.py"))
        .unwrap_or_else(|| root.to_path_buf());
    let rel_to_dir = file
        .strip_prefix(&dir)
        .unwrap_or(file)
        .to_string_lossy()
        .replace('\\', "/");
    let rel_to_dir = if rel_to_dir.starts_with('-') {
        format!("./{rel_to_dir}")
    } else {
        rel_to_dir
    };
    let target = if name.is_empty() {
        rel_to_dir
    } else {
        format!("{rel_to_dir}::{name}")
    };
    Ok(TestCommand {
        title,
        cwd: dir,
        argv: vec![
            hick_project_env::python_interpreter(file.parent().unwrap_or(root), root)
                .map(|p| p.to_string_lossy().into_owned())
                .unwrap_or_else(|| s("python3")),
            s("-m"),
            s("pytest"),
            target,
        ],
    })
}
</storycode:copy>
<a id="f-3783720f4686-editor_root"></a>
### `editor_root`

<storycode:copy id="f-3783720f4686-editor_root">
fn editor_root(path: &std::path::Path, base: &std::path::Path) -> std::path::PathBuf {
    hick_project_env::providers::uv::owner(path.parent().unwrap_or(base), base)
        .unwrap_or_else(|| base.to_path_buf())
}
</storycode:copy>
<a id="f-3783720f4686-editor_settings"></a>
### `editor_settings`

<storycode:copy id="f-3783720f4686-editor_settings">
fn editor_settings(kind: Option<&str>, root: &std::path::Path) -> serde_json::Value {
    use serde_json::json;
    let boundary = root
        .ancestors()
        .find(|p| p.join(".git").exists())
        .unwrap_or(root);
    let python = hick_project_env::python_interpreter(root, boundary);
    match kind {
        Some("pyright") => json!({ "python": { "pythonPath": python } }),
        Some("pylsp") => {
            json!({ "pylsp": { "plugins": { "jedi": { "environment": python.and_then(|p| p.parent()?.parent().map(std::path::Path::to_path_buf)) } } } })
        }
        _ => json!({}),
    }
}
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/python.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.


## Launch the selected pytest family through the debugger

Reuse the Run provider’s interpreter, cwd and literal node-id argument. The
[debugpy module launch](https://github.com/microsoft/debugpy/wiki/Debug-configuration-settings)
selects pytest instead of executing the test file as a script. Clear the generic
program key explicitly; retain the test file only for adapter discovery and source
mapping. Runner process exit is not a per-case test verdict.

<storycode:copy id="python-test-debug-plan">
fn test_debug_command(
    root: &std::path::Path,
    file: &std::path::Path,
    name: &str,
    _manifest: Option<&std::path::Path>,
) -> Result<crate::testing::TestDebugCommand, String> {
    let command = test_command(root, file, name)?;
    Ok(crate::testing::TestDebugCommand {
        title: format!("Debug {}", command.title),
        cwd: command.cwd,
        program: file.to_path_buf(),
        launch: serde_json::json!({"program":null,"module":"pytest","python":command.argv[0],"args":command.argv[3..]}),
        framework: "pytest",
        preparation: None,
    })
}
</storycode:copy>
### Inspect declarations in a saved Python manifest

Expose packaging-standard requirements in the Python provider. Keep the
authored distribution name, version specifier, extras, direct reference and
marker text. Distinguish build requirements, project extras and dependency
groups. Expand includes in authored order without collapsing duplicate
requirements, applying bounded traversal so a cyclic or overgrown group
cannot stall package inspection.

<storycode:copy id="python-project-packages">
fn pyproject_dependencies(_: &Path, source: &str) -> anyhow::Result<Vec<ProjectPackage>> {
    use anyhow::Context;
    let manifest: toml::Value = toml::from_str(source.trim_start_matches('\u{feff}'))?;
    let mut output = PythonDeclarations::default();
    if let Some(requirements) = manifest.get("project").and_then(|section| section.get("dependencies")) {
        output.list(requirements, None)?;
    }
    if let Some(extras) = manifest.get("project").and_then(|section| section.get("optional-dependencies")) {
        for (extra, requirements) in extras.as_table().context("Invalid Python optional dependencies")? {
            output.list(requirements, Some(&format!("Extra: {extra}")))?;
        }
    }
    if let Some(requirements) = manifest.get("build-system").and_then(|section| section.get("requires")) {
        output.list(requirements, Some("Build"))?;
    }
    if let Some(groups) = manifest.get("dependency-groups") {
        let groups = groups.as_table().context("Invalid Python dependency groups")?;
        let mut normalized = std::collections::BTreeMap::new();
        for (name, requirements) in groups {
            anyhow::ensure!(normalized.insert(python_group_key(name)?, requirements).is_none(),
                "Duplicate normalized Python dependency group: {name}");
        }
        for name in groups.keys() {
            output.group(&python_group_key(name)?, &format!("Group: {name}"), &normalized, &mut Vec::new())?;
        }
    }
    Ok(output.rows)
}

fn python_group_key(name: &str) -> anyhow::Result<String> {
    anyhow::ensure!(name.as_bytes().first().is_some_and(u8::is_ascii_alphanumeric)
        && name.as_bytes().last().is_some_and(u8::is_ascii_alphanumeric)
        && name.bytes().all(|byte| byte.is_ascii_alphanumeric() || b"-_.".contains(&byte)),
        "Invalid Python dependency group name");
    Ok(name.split(['.', '_', '-']).filter(|part| !part.is_empty())
        .collect::<Vec<_>>().join("-").to_ascii_lowercase())
}

fn python_requirement_parts(raw: &str) -> (&str, &str) {
    let end = raw.bytes().take_while(|byte| byte.is_ascii_alphanumeric() || b"-_.".contains(byte)).count();
    raw.split_at(end)
}

#[derive(Default)]
struct PythonDeclarations {
    rows: Vec<ProjectPackage>,
    bytes: usize,
    group_steps: usize,
}

impl PythonDeclarations {
    fn requirement(&mut self, raw: &str, usage: Option<&str>) -> anyhow::Result<()> {
        let raw = raw.trim();
        let (name, rest) = python_requirement_parts(raw);
        let requirement = rest.trim_start();
        anyhow::ensure!(name.as_bytes().first().is_some_and(u8::is_ascii_alphanumeric)
            && name.as_bytes().last().is_some_and(u8::is_ascii_alphanumeric)
            && (requirement.is_empty() || requirement.starts_with(['[', '(', '@', ';', '<', '>', '=', '!', '~'])),
            "Invalid Python requirement declaration");
        self.bytes += raw.len() + usage.map_or(0, str::len);
        anyhow::ensure!(self.rows.len() < 4096 && self.bytes <= 2 * 1024 * 1024,
            "Python declarations exceed the package inspection limit");
        self.rows.push(ProjectPackage {
            name: name.to_owned(),
            requirement: (!requirement.is_empty()).then(|| requirement.to_owned()),
            conditions: usage.into_iter().map(str::to_owned).collect(),
        });
        Ok(())
    }

    fn list(&mut self, requirements: &toml::Value, usage: Option<&str>) -> anyhow::Result<()> {
        use anyhow::Context;
        for item in requirements.as_array().context("Expected a Python requirement list")? {
            self.requirement(item.as_str().context("Expected a Python requirement string")?, usage)?;
        }
        Ok(())
    }

    fn group(&mut self, name: &str, usage: &str,
             groups: &std::collections::BTreeMap<String, &toml::Value>, active: &mut Vec<String>)
        -> anyhow::Result<()>
    {
        use anyhow::Context;
        self.group_steps += 1;
        anyhow::ensure!(active.len() < 64 && self.group_steps <= 16_384,
            "Python dependency group expansion exceeds the inspection limit");
        anyhow::ensure!(!active.iter().any(|group| group == name), "Cyclic Python dependency group include: {name}");
        let requirements = groups.get(name).with_context(|| format!("Unknown Python dependency group: {name}"))?
            .as_array().context("Expected a Python dependency group list")?;
        active.push(name.to_owned());
        for item in requirements {
            if let Some(raw) = item.as_str() {
                self.requirement(raw, Some(usage))?;
            } else {
                let include = item.as_table().filter(|table| table.len() == 1)
                    .and_then(|table| table.get("include-group")).and_then(toml::Value::as_str)
                    .context("Unsupported Python dependency group item")?;
                self.group(&python_group_key(include)?, usage, groups, active)?;
            }
        }
        active.pop();
        Ok(())
    }
}
</storycode:copy>

### Propose a localized Python dependency edit

The quick editor targets static project dependencies. Match the distribution
using Python's normalized name and refuse an ambiguous runtime declaration.
When changing a version, retain the original spelling, extras and environment
marker. Use the source editor to change the URL of a direct reference or
modify dynamically supplied declarations. Array punctuation is located outside comments
so removals preserve even comments next to the selected requirement.

<storycode:copy id="python-package-edit">
fn edit_pyproject_dependency(_: &Path, path: &Path, source: &str, change: &PackageEdit) -> anyhow::Result<String> {
    use anyhow::Context;
    let (name, requested) = match change {
        PackageEdit::Set { name, version } => (name, Some(python_version_input(version)?)),
        PackageEdit::Remove { name } => (name, None),
    };
    anyhow::ensure!(name.len() <= 256, "Python distribution name is too long");
    let key = python_group_key(name)?;
    let source_body = source.trim_start_matches('\u{feff}');
    let doc = toml_edit::Document::parse(source_body)?;
    let project = doc.get("project").and_then(toml_edit::Item::as_table_like)
        .context("Choose a Python manifest with a project table")?;
    anyhow::ensure!(!project.get("dynamic").and_then(toml_edit::Item::as_array)
        .is_some_and(|fields| fields.iter().any(|field| field.as_str() == Some("dependencies"))),
        "Edit the source of dynamic Python dependencies directly");
    let dependencies = project.get("dependencies").map(|item| {
        item.as_array().context("Expected a Python project dependency array")
    }).transpose()?;
    let mut spans = Vec::new();
    let mut matching = None;
    if let Some(array) = dependencies {
        for (index, item) in array.iter().enumerate() {
            let range = item.span().context("Missing Python requirement source range")?;
            spans.push(range);
            let raw = item.as_str().context("Expected a Python requirement string")?;
            if python_group_key(python_requirement_parts(raw.trim_start()).0)? == key {
                anyhow::ensure!(matching.replace((index, raw)).is_none(), "Several Python project dependencies use this name");
            }
        }
    }
    let mut after = source_body.to_owned();
    let newline = if source_body.contains("\r\n") { "\r\n" } else { "\n" };
    match (matching, requested) {
        (Some((index, raw)), Some(version)) => {
            let (spelling, rest) = python_requirement_parts(raw.trim_start());
            let extras_end = if rest.trim_start().starts_with('[') {
                rest.find(']').context("Finish the Python extras list first")? + 1
            } else { 0 };
            let (extras, rest) = rest.split_at(extras_end);
            let requirement = rest.trim_start();
            anyhow::ensure!(!requirement.starts_with('@'), "Edit this direct Python reference in source");
            let marker = requirement.find(';').map(|at| &requirement[at..]);
            let next = format!("{spelling}{extras}{version}{}", marker.map_or(String::new(), |marker| format!(" {marker}")));
            after.replace_range(spans[index].clone(), &toml::Value::String(next).to_string());
        }
        (Some((index, _)), None) => {
            let item = &spans[index];
            let start = dependencies.and_then(toml_edit::Array::span).context("Missing Python dependency array span")?;
            let next = spans.get(index + 1).map_or(start.end - 1, |range| range.start);
            let comma = python_array_comma(source_body, item.end..next)
                .or_else(|| index.checked_sub(1).and_then(|previous| python_array_comma(source_body, spans[previous].end..item.start)));
            if let Some(comma) = comma.filter(|comma| *comma >= item.end) {
                after.remove(comma);
                after.replace_range(item.clone(), "");
            } else {
                after.replace_range(item.clone(), "");
                if let Some(comma) = comma { after.remove(comma); }
            }
        }
        (None, None) => anyhow::bail!("This name has no direct Python project dependency"),
        (None, Some(version)) => {
            // An existing extra or group declaration is a separate scope.
            let known = pyproject_dependencies(path, source)?;
            anyhow::ensure!(!known.iter().any(|row| python_group_key(&row.name).is_ok_and(|candidate| candidate == key)),
                "This name is already declared in another Python dependency scope");
            let value = toml::Value::String(format!("{name}{version}")).to_string();
            if let Some(array) = dependencies {
                let location = array.span().context("Missing Python dependency array span")?;
                let close = location.end - 1;
                let close_line = source_body[..close].rfind('\n').map_or(0, |index| index + 1);
                if close_line > location.start && source_body[close_line..close].trim().is_empty() {
                    let indent = spans.first().and_then(|first| {
                        let line = source_body[..first.start].rfind('\n')? + 1;
                        let indent = &source_body[line..first.start];
                        (line > location.start && indent.trim().is_empty()).then_some(indent)
                    }).unwrap_or("  ");
                    after.insert_str(close_line, &format!("{indent}{value},{newline}"));
                    if let Some(last) = spans.last()
                        && python_array_comma(source_body, last.end..close).is_none()
                    {
                        after.insert(last.end, ',');
                    }
                } else if let Some(last) = spans.last() {
                    after.insert_str(last.end, &format!(", {value}"));
                } else {
                    after.insert_str(location.start + 1, &value);
                }
            } else {
                let start = doc.get("project").and_then(toml_edit::Item::span).context("Missing project table source range")?.start;
                anyhow::ensure!(source_body[start..].starts_with("[project]"), "Add dependencies directly to this Python project table");
                let at = source_body[start..].find('\n').map_or(source_body.len(), |offset| start + offset + 1);
                let gap = if source_body[..at].ends_with('\n') { "" } else { newline };
                after.insert_str(at, &format!("{gap}dependencies = [{value}]{newline}"));
            }
        }
    }
    pyproject_dependencies(path, &after).context("The proposed Python manifest is invalid")?;
    Ok(format!("{}{after}", &source[..source.len() - source_body.len()]))
}

fn python_array_comma(source: &str, span: std::ops::Range<usize>) -> Option<usize> {
    let mut at = span.start;
    for line in source[span].split_inclusive('\n') {
        let tokens = line.split_once('#').map_or(line, |(tokens, _)| tokens);
        if let Some(offset) = tokens.find(',') { return Some(at + offset); }
        at += line.len();
    }
    None
}

fn python_version_input(raw: &str) -> anyhow::Result<String> {
    let raw = raw.trim();
    let version = if raw.as_bytes().first().is_some_and(u8::is_ascii_digit) {
        format!("=={raw}")
    } else { raw.to_owned() };
    let operators = ["===", "~=", "==", "!=", "<=", ">=", "<", ">"];
    anyhow::ensure!(version.len() <= 1024 && version.split(',').all(|clause| {
        operators.iter().find_map(|operator| clause.trim().strip_prefix(operator))
            .map(str::trim).is_some_and(|value| !value.is_empty() && value.bytes()
                .all(|byte| byte.is_ascii_alphanumeric() || b".-_+!*".contains(&byte)))
    }), "Enter a Python version or comma-separated version specifiers");
    Ok(version)
}
</storycode:copy>

### Restore a saved uv project from its root

Reuse uv project ownership detection for the package action. The guarded
planner captures an ordinary workspace root and the inspected manifest
before starting Terminal. Run an inexact sync against the project environment
so unrelated packages are retained when compatible. Workspace members
restore from their owning root, and ordinary non-uv manifests keep the
declaration reading without a restore action.

The update check reads the locked tree. Run uv from the admitted project root
and select a member by its normalized package name. The check requires the
existing lock to stay unchanged and uses installed Python. Its terminal output
pairs the locked version with the latest version available from the configured
index.

The uv audit and update checks share the project discovery and linked-path
checks. Audit targets the whole locked workspace even when launched from a
member. The Analyze label names that scope, and uv refuses a lockfile that
would need to change before an audit.

<storycode:copy id="python-uv-package-restore">
fn uv_restore_command(root: &Path, manifest: &Path, _: &str)
    -> anyhow::Result<Option<ManifestCommand>>
{
    use anyhow::Context;
    use hick_project_env::providers::uv;
    let folder = manifest.parent().context("Missing Python project directory")?;
    anyhow::ensure!(folder.starts_with(root), "Choose a Python project inside this workspace");
    // uv also discovers parent projects above the selected Hickory folder.
    // Check that discovery boundary so a member cannot launch an outer sync.
    let boundary = folder.ancestors().last().context("Missing Python project path")?;
    if uv::owner(folder, boundary).as_deref() != Some(folder) {
        return Ok(None);
    }
    for entry in ["uv.lock", "uv.toml", ".venv"] {
        anyhow::ensure!(!folder.join(entry).symlink_metadata().is_ok_and(|metadata| metadata.is_symlink()),
            "uv restore cannot use a linked {entry}");
    }
    let project = folder.to_str().context("The uv project path is not UTF-8")?;
    let argv = ["uv", "sync", "--inexact", "--no-active", "--project", project]
        .into_iter().map(str::to_owned).collect();
    Ok(Some((folder.to_owned(), argv).into()))
}

fn uv_check_updates(root: &Path, manifest: &Path, source: &str)
    -> anyhow::Result<Option<ManifestCommand>>
{
    let Some((owner, member)) = uv_checked_project(root, manifest, source)? else { return Ok(None) };
    let project = owner.to_str().ok_or_else(|| anyhow::anyhow!("The uv project path is not UTF-8"))?;
    let mut argv = ["uv", "tree", "--locked", "--outdated", "--no-build", "--no-python-downloads",
        "--project", project].map(str::to_owned).to_vec();
    if let Some(member) = member {
        argv.extend(["--package".into(), member]);
    }
    Ok(Some((owner, argv).into()))
}

fn uv_audit(root: &Path, manifest: &Path, source: &str) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;

    let (owner, _) = uv_checked_project(root, manifest, source)?
        .context("Choose a uv-managed project with a lockfile inside this workspace")?;
    anyhow::ensure!(owner.join("uv.lock").is_file(), "Create uv.lock before running the workspace audit");
    let project = owner.to_str().context("The uv project path is not UTF-8")?;
    // uv audit operates on the workspace's universal lock, even when invoked
    // from a member. Bind it explicitly to the same owner used for updates.
    let argv = ["uv", "audit", "--locked", "--no-build", "--no-python-downloads",
        "--preview-features", "audit-command", "--project", project]
        .map(str::to_owned).to_vec();
    Ok((owner, argv).into())
}

fn uv_manages_project(source: &str) -> anyhow::Result<bool> {
    let saved: toml::Value = toml::from_str(source.trim_start_matches('\u{feff}'))?;
    Ok(uv_project_is_managed(&saved))
}

fn uv_project_is_managed(saved: &toml::Value) -> bool {
    saved.get("tool").and_then(|tool| tool.get("uv")).and_then(|uv| uv.get("managed"))
        .and_then(toml::Value::as_bool) != Some(false)
}

fn uv_checked_project(root: &Path, manifest: &Path, source: &str)
    -> anyhow::Result<Option<(std::path::PathBuf, Option<String>)>>
{
    use anyhow::Context;
    use hick_project_env::providers::uv;
    let folder = manifest.parent().context("Missing Python project directory")?;
    let boundary = folder.ancestors().last().context("Missing Python project path")?;
    let Some(owner) = uv::owner(folder, boundary).filter(|path| path.starts_with(root)) else {
        return Ok(None);
    };
    let saved: toml::Value = toml::from_str(source.trim_start_matches('\u{feff}'))?;
    if !uv_project_is_managed(&saved) {
        return Ok(None);
    }
    let member = if folder == owner {
        None
    } else {
        if uv::owner(&owner, boundary).as_ref() != Some(&owner) {
            return Ok(None);
        }
        let relative = owner.strip_prefix(root)?.join("pyproject.toml");
        crate::read_project_manifest(root, &relative)?;
        let name = saved.get("project").and_then(|project| project.get("name"))
            .and_then(toml::Value::as_str).context("The uv workspace member must name its project")?;
        Some(python_group_key(name)?)
    };
    for entry in ["uv.lock", "uv.toml"] {
        anyhow::ensure!(!owner.join(entry).symlink_metadata().is_ok_and(|metadata| metadata.is_symlink()),
            "uv package checks cannot use a linked {entry}");
    }
    Ok(Some((owner, member)))
}
</storycode:copy>

### Follow the project graph in a saved uv lockfile

Match the manifest's normalized project name and relative workspace location
to a local package in the lockfile. Walk only that package's reachable graph.
A dependency with an explicit version or source narrows the saved candidates.
Leave ambiguous links unresolved and show markers as recorded, without evaluating
them against the host. The result describes the saved universal lockfile.
Edges from the selected project mark Top-level packages across dependency
groups and extras. If a root edge has several candidates, a candidate
reachable by another route can still have an uncertain role.

<storycode:copy id="python-uv-package-graph">
fn uv_update_report_command(root: &Path, manifest: &Path, source: &str)
    -> anyhow::Result<Option<ManifestCommand>>
{
    Ok(uv_check_updates(root, manifest, source)?.map(|mut command| {
        command.argv.extend(["--format".into(), "json".into()]);
        command
    }))
}

const UV_DIRECT_UPDATE: &str = "Direct uv dependency";

fn uv_update_can_review(declaration: &ProjectPackage) -> bool {
    declaration.conditions.is_empty()
        && !declaration.requirement.as_deref().is_some_and(|requirement| requirement.contains(['@', ';']))
}

// Follow the roots reported by uv. Workspace records and other identities can
// share a name with a registry package, so names alone cannot bound the graph.
// Multiple locked variants of a direct dependency are visible but require an
// explicit source edit to choose a new requirement.
fn read_uv_update_report(manifest: &Path, cwd: &Path, bytes: &[u8]) -> anyhow::Result<Vec<PackageUpdate>> {
    use anyhow::Context;
    use std::collections::{BTreeMap, HashMap, HashSet};

    #[derive(serde::Deserialize)]
    struct Edge { id: String }
    #[derive(serde::Deserialize)]
    struct Member { path: std::path::PathBuf, id: String }
    #[derive(serde::Deserialize)]
    struct Node {
        name: Option<String>,
        version: Option<String>,
        latest_version: Option<String>,
        dependencies: Vec<Edge>,
    }
    #[derive(serde::Deserialize)]
    struct Graph {
        schema: Schema,
        workspace_root: std::path::PathBuf,
        roots: Vec<Edge>,
        inverted: bool,
        members: Vec<Member>,
        resolution: BTreeMap<String, Node>,
    }
    #[derive(serde::Deserialize)]
    struct Schema { version: String }

    let graph: Graph = serde_json::from_slice(bytes)
        .context("uv did not return a dependency graph. Check in Terminal for details")?;
    anyhow::ensure!(graph.schema.version == "preview" && !graph.inverted && graph.workspace_root == cwd,
        "uv returned an unsupported graph or a different workspace");
    let folder = manifest.parent().context("Missing Python project directory")?;
    let mut selected = graph.members.iter().filter(|member| member.path == folder);
    let owner = selected.next();
    anyhow::ensure!(selected.next().is_none(), "uv reported several projects for the selected manifest");
    let mut pending = graph.roots.iter().map(|edge| edge.id.as_str()).collect::<Vec<_>>();
    if folder != cwd {
        let owner = owner.context("uv did not report the selected workspace member")?;
        anyhow::ensure!(pending.contains(&owner.id.as_str()), "uv did not root the report at the selected project");
        pending = vec![owner.id.as_str()];
    }
    let node = |id: &str| graph.resolution.get(id).context("uv reported an unresolved graph identity");
    let mut direct = HashMap::new();
    if let Some(owner) = owner {
        for edge in &node(&owner.id)?.dependencies {
            if let Some(name) = &node(&edge.id)?.name {
                direct.entry(python_group_key(name)?).and_modify(|id| {
                    if *id != Some(edge.id.as_str()) { *id = None; }
                }).or_insert(Some(edge.id.as_str()));
            }
        }
    }
    let mut seen = HashSet::new();
    let mut updates = Vec::new();
    while let Some(id) = pending.pop() {
        if !seen.insert(id) { continue; }
        let package = node(id)?;
        pending.extend(package.dependencies.iter().map(|edge| edge.id.as_str()));
        let Some(latest) = &package.latest_version else { continue };
        let name = package.name.as_deref().context("Missing uv package name")?;
        let key = python_group_key(name)?;
        let resolved = package.version.as_deref().context("Missing locked Python package version")?;
        anyhow::ensure!(!resolved.is_empty() && latest.as_bytes().first().is_some_and(u8::is_ascii_digit)
            && latest.bytes().all(|byte| byte.is_ascii_alphanumeric() || b".+!-_".contains(&byte)),
            "uv reported an invalid update version");
        if resolved == latest { continue; }
        let transitive = direct.get(&key) != Some(&Some(id));
        let target = if transitive { "uv locked graph" } else { UV_DIRECT_UPDATE };
        updates.push(PackageUpdate {
            name: name.into(), resolved: resolved.into(), latest: latest.clone(), target: target.into(),
            case_sensitive_name: false, transitive, review_name: None, review_manifest: None,
        });
    }
    updates.sort_by(|left, right| (&left.name, &left.resolved, &left.latest, &left.target)
        .cmp(&(&right.name, &right.resolved, &right.latest, &right.target)));
    Ok(updates)
}

fn uv_locked_packages(root: &Path, manifest: &Path, source: &str)
    -> anyhow::Result<Option<(std::path::PathBuf, Vec<ResolvedPackage>)>>
{
    use anyhow::Context;
    use std::io::Read;
    let folder = manifest.parent().context("Missing Python project directory")?;
    let lock = folder.ancestors().take_while(|path| path.starts_with(root))
        .map(|path| path.join("uv.lock"))
        .find(|path| std::fs::symlink_metadata(path).err()
            .is_none_or(|error| error.kind() != std::io::ErrorKind::NotFound));
    let Some(lock) = lock else { return Ok(None) };
    anyhow::ensure!(std::fs::symlink_metadata(&lock)?.is_file() && lock.canonicalize()? == lock,
        "uv.lock must be an ordinary workspace file");
    const LOCK_LIMIT: u64 = 16 * 1024 * 1024;
    let mut text = String::new();
    std::fs::File::open(&lock)?.take(LOCK_LIMIT + 1).read_to_string(&mut text)?;
    anyhow::ensure!(text.len() as u64 <= LOCK_LIMIT, "uv.lock exceeds the inspection limit");
    let saved: toml::Value = toml::from_str(source.trim_start_matches('\u{feff}'))?;
    let project = saved.get("project").and_then(toml::Value::as_table).context("A named uv project is required")?;
    let name = python_group_key(project.get("name").and_then(toml::Value::as_str).context("Missing Python project name")?)?;
    let member = folder.strip_prefix(lock.parent().context("Missing uv lockfile directory")?)?;
    let member = if member.as_os_str().is_empty() { ".".into() } else {
        member.to_str().context("Invalid uv member path")?.replace('\\', "/")
    };
    let report: toml::Value = toml::from_str(&text)?;
    anyhow::ensure!(report.get("version").and_then(toml::Value::as_integer) == Some(1),
        "Unsupported uv.lock version");
    let entries = report.get("package").and_then(toml::Value::as_array).context("Invalid uv.lock package inventory")?;
    anyhow::ensure!(entries.len() <= 20_000, "Too many uv.lock packages");
    let mut by_name = std::collections::HashMap::<String, Vec<usize>>::new();
    let mut identities = Vec::with_capacity(entries.len());
    let mut seen = std::collections::HashSet::new();
    let mut owner = None;
    for (index, entry) in entries.iter().enumerate() {
        let package_name = python_group_key(entry.get("name").and_then(toml::Value::as_str).context("Missing locked name")?)?;
        let version = entry.get("version").and_then(toml::Value::as_str).context("Missing locked version")?;
        let source = entry.get("source").and_then(toml::Value::as_table).context("Missing locked source")?;
        let mut label = source.iter().map(|(kind, value)| format!("{kind}: {value}")).collect::<Vec<_>>().join(", ");
        if let Some(markers) = entry.get("resolution-markers").and_then(toml::Value::as_array) {
            for marker in markers { label.push_str(&format!(" · {marker}")); }
        }
        anyhow::ensure!(seen.insert((package_name.clone(), version, label.clone())), "Duplicate uv.lock identity");
        if package_name == name && ["editable", "virtual"].iter().any(|key| {
            source.get(*key).and_then(toml::Value::as_str) == Some(member.as_str())
        }) {
            anyhow::ensure!(owner.replace(index).is_none(), "Several uv.lock rows claim this project");
        }
        by_name.entry(package_name.clone()).or_default().push(index);
        identities.push((package_name, version, label));
    }
    let owner = owner.context("The nearest uv.lock does not contain this project")?;
    if let Some(version) = project.get("version").and_then(toml::Value::as_str) {
        anyhow::ensure!(version == identities[owner].1, "uv.lock belongs to a different project version");
    }
    let mut pending = std::collections::VecDeque::from([owner]);
    let mut direct = std::collections::HashSet::new();
    let mut uncertain = std::collections::HashSet::new();
    let mut visited = std::collections::HashSet::new();
    let mut packages = Vec::new();
    let (mut edge_count, mut output_bytes, mut candidates_examined) = (0usize, 0usize, 0usize);
    while let Some(index) = pending.pop_front() {
        if !visited.insert(index) { continue }
        let (name, version, source) = &identities[index];
        output_bytes += name.len() + version.len() + source.len();
        let entry = &entries[index];
        let mut dependencies = Vec::new();
        let mut collect = |edges: &toml::Value, scope: Option<String>| -> anyhow::Result<()> {
            for edge in edges.as_array().context("Invalid uv.lock dependency list")? {
                let target_name = python_group_key(edge.get("name").and_then(toml::Value::as_str).context("Missing locked dependency name")?)?;
                let mut matches = by_name.get(&target_name).into_iter().flatten().copied().filter(|candidate| {
                    candidates_examined += 1;
                    edge.get("version").is_none_or(|value| entries[*candidate].get("version") == Some(value))
                        && edge.get("source").is_none_or(|value| entries[*candidate].get("source") == Some(value))
                });
                let target = matches.next().filter(|_| matches.next().is_none());
                anyhow::ensure!(candidates_examined <= 500_000, "uv.lock dependency lookup exceeds the inspection limit");
                if let Some(target) = target {
                    pending.push_back(target);
                    if index == owner { direct.insert(target); }
                } else if index == owner {
                    uncertain.insert(target_name.clone());
                }
                let notes = scope.iter().cloned().chain(
                    edge.get("marker").and_then(toml::Value::as_str).map(str::to_owned)
                ).collect::<Vec<_>>().join(" · ");
                let resolved = target.map(|target| &identities[target]);
                edge_count += 1;
                output_bytes += target_name.len() + notes.len() + resolved.map_or(0, |(_, version, source)| version.len() + source.len());
                anyhow::ensure!(edge_count <= 40_000 && output_bytes <= 8 * 1024 * 1024,
                    "uv.lock dependency graph exceeds the inspection limit");
                dependencies.push(ResolvedPackageDependency {
                    name: target_name, requirement: (!notes.is_empty()).then_some(notes),
                    version: resolved.map(|(_, version, _)| (*version).to_owned()),
                    source: resolved.map(|(_, _, source)| source.clone()),
                });
            }
            Ok(())
        };
        if let Some(edges) = entry.get("dependencies") { collect(edges, None)?; }
        for (key, label) in [("optional-dependencies", "Extra"), ("dev-dependencies", "Group")] {
            if let Some(groups) = entry.get(key) {
                for (group, edges) in groups.as_table().context("Invalid uv.lock dependency scopes")? {
                    collect(edges, Some(format!("{label}: {group}")))?;
                }
            }
        }
        anyhow::ensure!(output_bytes <= 8 * 1024 * 1024, "uv.lock graph exceeds the inspection limit");
        let role = if index == owner { None }
            else if direct.contains(&index) { Some(true) }
            else if uncertain.contains(name) { None }
            else { Some(false) };
        packages.push(ResolvedPackage {
            direct: role,
            name: name.clone(), version: (*version).to_owned(), target: None,
            source: Some(source.clone()), dependencies: Some(dependencies),
        });
    }
    Ok(Some((lock, packages)))
}
</storycode:copy>

The focused tests exercise the same registry lookup used by Files, including
a direct reference, distinct requirement scopes and normalized includes.
A separate refusal case covers cycles, missing includes and aliases that
normalize to the same group name.

<storycode:copy id="python-project-package-tests">
#[cfg(test)]
mod pyproject_package_tests {
    use super::*;

    #[test]
    fn python_inventory_preserves_authored_scopes_and_group_includes() {
        let folder = tempfile::tempdir().unwrap();
        let manifest = Path::new("pyproject.toml");
        let source = r#"
[project]
name = "fixture"
dependencies = ["httpx[http2]>=0.27; python_version >= '3.11'", "Local_Pkg @ file:///tmp/fixture"]
[project.optional-dependencies]
cli = ["rich"]
[build-system]
requires = ["hatchling>=1"]
[dependency-groups]
Base_Tools = ["ruff>=0.7"]
dev = ["pytest", {include-group = "base-tools"}, "ruff<1"]
"#;
        std::fs::write(folder.path().join(manifest), source).unwrap();
        let inventory = project_packages(folder.path(), manifest).unwrap();
        assert_eq!(inventory.packages[0].name, "httpx");
        assert_eq!(inventory.packages[0].requirement.as_deref(), Some("[http2]>=0.27; python_version >= '3.11'"));
        assert_eq!(inventory.packages[1].name, "Local_Pkg");
        assert_eq!(inventory.packages[1].requirement.as_deref(), Some("@ file:///tmp/fixture"));
        assert_eq!(inventory.packages[2].conditions, ["Extra: cli"]);
        assert_eq!(inventory.packages[3].conditions, ["Build"]);
        let dev: Vec<_> = inventory.packages.iter().filter(|row| row.conditions == ["Group: dev"])
            .map(|row| (row.name.as_str(), row.requirement.as_deref())).collect();
        assert_eq!(dev, [("pytest", None), ("ruff", Some(">=0.7")), ("ruff", Some("<1"))]);
        assert_eq!(std::fs::read_to_string(folder.path().join(manifest)).unwrap(), source);
    }

    #[test]
    fn uv_json_updates_scope_review_to_the_selected_locked_direct_dependency() {
        let fixture = tempfile::tempdir().unwrap();
        let cwd = fixture.path().canonicalize().unwrap();
        let folder = cwd.join("selected");
        let manifest = folder.join("pyproject.toml");
        std::fs::create_dir(&folder).unwrap();
        std::fs::write(cwd.join("pyproject.toml"), "[tool.uv.workspace]\nmembers = ['selected']\n").unwrap();
        std::fs::write(cwd.join("uv.lock"), "version = 1\n").unwrap();
        std::fs::write(&manifest, "[project]\nname='selected'\ndependencies=['My_Pkg==1.0']\n").unwrap();
        let wire = serde_json::json!({
            "schema":{"version":"preview"}, "workspace_root":cwd, "inverted":false,
            "members":[{"path":folder,"id":"selected"}], "roots":[{"id":"other"},{"id":"selected"}],
            "resolution":{
                "selected":{"dependencies":[{"id":"direct"}]},
                "direct":{"name":"my-pkg","version":"1.0","latest_version":"2.0","dependencies":[{"id":"child"}]},
                "child":{"name":"child","version":"1.0","latest_version":"3.0","dependencies":[]},
                "other":{"name":"peer","version":"1.0","latest_version":"4.0","dependencies":[]}
            }
        });
        let mut updates = super::read_uv_update_report(&manifest, &cwd, &serde_json::to_vec(&wire).unwrap()).unwrap();
        let relative = Path::new("selected/pyproject.toml");
        let hash = project_packages(&cwd, relative).unwrap().manifest_hash;
        let (command, provider) = project_package_update_report(&cwd, relative, &hash).unwrap();
        assert_eq!(&command.argv[command.argv.len()-4..], ["--package", "selected", "--format", "json"]);
        resolve_package_update_reviews(&cwd, relative, &hash, provider, &mut updates).unwrap();
        assert_eq!(updates.len(), 2);
        assert_eq!(updates[0].name, "child");
        assert!(updates[0].review_name.is_none());
        assert_eq!(updates[1].review_name.as_deref(), Some("My_Pkg"));
        let (_, draft) = project_package_edit(&cwd, relative, &hash,
            &PackageEdit::Set { name: "My_Pkg".into(), version: updates[1].latest.clone() }).unwrap();
        assert!(draft.contains("My_Pkg==2.0"));
        let mut forked = wire.clone();
        forked["resolution"]["selected"]["dependencies"] = serde_json::json!([{"id":"direct"},{"id":"child"}]);
        forked["resolution"]["child"]["name"] = serde_json::json!("my-pkg");
        let mut updates = super::read_uv_update_report(&manifest, &cwd, &serde_json::to_vec(&forked).unwrap()).unwrap();
        resolve_package_update_reviews(&cwd, relative, &hash, provider, &mut updates).unwrap();
        assert!(updates.iter().all(|row| row.review_name.is_none()));
    }

    #[test]
    fn python_package_edits_keep_qualifiers_comments_and_guard_saved_bytes() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let manifest = Path::new("pyproject.toml");
        let source = "[project]\r\nname = \"demo\"\r\ndependencies = [\r\n  'Some_Pkg[cli]>=1; sys_platform == \"linux\"', # keep, trailing comment\r\n  \"other>=1\", # retain\r\n]\r\n";
        std::fs::write(root.join(manifest), source).unwrap();
        let reading = project_packages(root, manifest).unwrap();
        let update = PackageEdit::Set { name: "some-pkg".into(), version: ">=2,<3".into() };
        let (before, after) = project_package_edit(root, manifest, &reading.manifest_hash, &update).unwrap();
        assert_eq!(before, source);
        assert!(after.contains("Some_Pkg[cli]>=2,<3"));
        assert_eq!(after.split_once(", # keep").unwrap().1, source.split_once(", # keep").unwrap().1);
        let remove = PackageEdit::Remove { name: "some.pkg".into() };
        let (_, removed) = project_package_edit(root, manifest, &reading.manifest_hash, &remove).unwrap();
        assert_eq!(removed, source.replace("'Some_Pkg[cli]>=1; sys_platform == \"linux\"',", ""));
        let add = PackageEdit::Set { name: "new-package".into(), version: "2.0".into() };
        let (_, added) = project_package_edit(root, manifest, &reading.manifest_hash, &add).unwrap();
        assert!(added.contains("\"other>=1\", # retain\r\n  \"new-package==2.0\",\r\n"));
        assert_eq!(pyproject_dependencies(manifest, &added).unwrap().last().unwrap().requirement.as_deref(), Some("==2.0"));
        let empty = "[project]\nname = \"empty\"\n";
        assert!(edit_pyproject_dependency(root, manifest, empty, &add).unwrap().contains("dependencies = [\"new-package==2.0\"]"));
        assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
        let ambiguous = "[project]\nname='demo'\ndependencies=['some-pkg>=1','Some_Pkg<2']";
        assert!(edit_pyproject_dependency(root, manifest, ambiguous, &update).is_err());
        std::fs::write(root.join(manifest), empty).unwrap();
        assert!(project_package_edit(root, manifest, &reading.manifest_hash, &add).is_err());
    }

    #[test]
    fn uv_restore_is_guarded_and_uses_only_the_owning_project_root() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let folder = root.join("project with spaces");
        let manifest = Path::new("project with spaces/pyproject.toml");
        let member_dir = folder.join("members/worker");
        std::fs::create_dir_all(&member_dir).unwrap();
        let source = r#"[project]
name = "root-project"
version = "0.1.0"
[tool.uv.workspace]
members = ["members/*"]
"#;
        std::fs::write(root.join(manifest), source).unwrap();
        std::fs::write(member_dir.join("pyproject.toml"), r#"[project]
name = "worker"
version = "0.1.0"
[tool.uv]
package = false
"#).unwrap();
        let reading = project_packages(&root, manifest).unwrap();
        let hash = &reading.manifest_hash;
        assert!(reading.can_restore);
        let ManifestCommand { cwd, argv, .. } = project_package_restore(&root, manifest, hash).unwrap();
        assert_eq!(cwd, folder);
        assert_eq!(argv, ["uv", "sync", "--inexact", "--no-active", "--project", folder.to_str().unwrap()]);
        assert!(reading.can_check_updates);
        let updates = project_package_check_updates(&root, manifest, hash).unwrap();
        assert_eq!(updates.cwd, folder);
        assert_eq!(updates.argv, ["uv", "tree", "--locked", "--outdated", "--no-build", "--no-python-downloads",
            "--project", folder.to_str().unwrap()]);
        let member = manifest.parent().unwrap().join("members/worker/pyproject.toml");
        let member_reading = project_packages(&root, &member).unwrap();
        assert!(member_reading.can_check_updates && !member_reading.can_restore);
        let member_updates = project_package_check_updates(&root, &member, &member_reading.manifest_hash).unwrap();
        assert_eq!(member_updates.cwd, folder);
        assert_eq!(&member_updates.argv[8..], ["--package", "worker"]);
        assert!(!project_packages(&member_dir, Path::new("pyproject.toml")).unwrap().can_check_updates);
        assert!(!folder.join("uv.lock").exists());
        assert!(!folder.join(".venv").exists());
        assert!(!project_packages(&member_dir, Path::new("pyproject.toml")).unwrap().can_restore);
        std::fs::write(root.join(manifest), format!("{source}\n# Changed")).unwrap();
        assert!(project_package_restore(&root, manifest, hash).is_err());
        assert!(project_package_check_updates(&root, manifest, hash).is_err());
        std::fs::write(root.join(manifest), format!("{source}\n[tool.uv]\nmanaged = false\n")).unwrap();
        assert!(!project_packages(&root, manifest).unwrap().can_restore);
    }

    #[test]
    fn uv_audit_uses_the_owner_lock_for_a_workspace_member() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("members/worker/pyproject.toml");
        std::fs::create_dir_all(root.join(manifest.parent().unwrap())).unwrap();
        std::fs::write(root.join("pyproject.toml"), "[tool.uv.workspace]\nmembers = ['members/*']\n").unwrap();
        std::fs::write(root.join(manifest), "[project]\nname = 'worker'\nversion = '1.0.0'\n").unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        let choice = reading.analyze_configurations.as_ref().unwrap().iter()
            .find(|choice| choice.configuration == "Workspace package vulnerabilities").unwrap();
        let plan = || project_members_build_operation(&root, manifest, &reading.manifest_hash,
            Some(choice), ProjectBuildOperation::Analyze);
        assert!(plan().is_err());
        let lock = root.join("uv.lock");
        std::fs::write(&lock, "version = 1\n").unwrap();
        let command = plan().unwrap();
        assert_eq!(command.cwd, root);
        assert_eq!(command.argv, ["uv", "audit", "--locked", "--no-build", "--no-python-downloads",
            "--preview-features", "audit-command", "--project", root.to_str().unwrap()]);
        assert!(!root.join(".venv").exists());
        assert_eq!(std::fs::read_to_string(&lock).unwrap(), "version = 1\n");
    }

    #[test]
    fn uv_inventory_follows_workspace_identity_and_leaves_ambiguous_edges_open() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let manifest = Path::new("members/worker/pyproject.toml");
        std::fs::create_dir_all(root.join(manifest.parent().unwrap())).unwrap();
        std::fs::write(root.join(manifest), r#"[project]
name = "Worker"
version = "1.2.0"
dependencies = ["helper"]
"#).unwrap();
        let lock = r#"version = 1
revision = 5
[[package]]
name = "worker"
version = "1.2.0"
source = { editable = "members/worker" }
dependencies = [
    { name = "helper", version = "2", source = { registry = "https://example.invalid/simple" }, marker = "sys_platform == 'linux'" },
    { name = "helper", marker = "sys_platform == 'win32'" },
]
[package.dev-dependencies]
dev = [{ name = "check-tool" }]
[[package]]
name = "worker"
version = "1.2.0"
source = { virtual = "." }
[[package]]
name = "helper"
version = "2"
source = { registry = "https://example.invalid/simple" }
dependencies = [{ name = "leaf" }, { name = "helper", version = "3" }]
[[package]]
name = "leaf"
version = "1"
source = { registry = "https://example.invalid/simple" }
[[package]]
name = "check-tool"
version = "1"
source = { registry = "https://example.invalid/simple" }
[[package]]
name = "helper"
version = "3"
source = { registry = "https://example.invalid/simple" }
"#;
        std::fs::write(root.join("uv.lock"), lock).unwrap();
        let reading = project_packages(root, manifest).unwrap();
        let Some(PackageRestoreReading::Available { source, packages }) = reading.restore else { panic!("missing uv graph") };
        assert_eq!(source, "uv.lock");
        assert_eq!(packages.len(), 5);
        let role = |name, version| packages.iter().find(|row| row.name == name && row.version == version).unwrap().direct;
        assert_eq!(role("worker", "1.2.0"), None);
        assert_eq!(role("helper", "2"), Some(true));
        assert_eq!(role("helper", "3"), None);
        assert_eq!(role("leaf", "1"), Some(false));
        assert_eq!(role("check-tool", "1"), Some(true));
        let edges = packages[0].dependencies.as_ref().unwrap();
        assert_eq!(edges[0].version.as_deref(), Some("2"));
        assert_eq!(edges[0].source, packages[1].source);
        assert_eq!(edges[0].requirement.as_deref(), Some("sys_platform == 'linux'"));
        assert_eq!(edges[1].version, None);
        assert_eq!(std::fs::read_to_string(root.join("uv.lock")).unwrap(), lock);
        std::fs::write(root.join(manifest), r#"[project]
name = "Worker"
version = "9"
"#).unwrap();
        assert!(matches!(project_packages(root, manifest).unwrap().restore, Some(PackageRestoreReading::Unavailable { .. })));
    }

    #[test]
    fn python_inventory_refuses_invalid_group_graphs() {
        for source in [
            r#"[dependency-groups]
a = [{include-group = "b"}]
b = [{include-group = "a"}]"#,
            r#"[dependency-groups]
a = [{include-group = "missing"}]"#,
            r#"[dependency-groups]
a-b = []
a_b = []"#,
        ] {
            assert!(pyproject_dependencies(Path::new("pyproject.toml"), source).is_err());
        }
    }
}
</storycode:copy>
<storycode:file path="crates/hick-plugins/src/languages/python.rs"><storycode:paste select="#f-3783720f4686-PLUGIN"/><storycode:paste select="#f-3783720f4686-test_command"/><storycode:paste select="#f-3783720f4686-editor_root"/><storycode:paste select="#f-3783720f4686-editor_settings"/><storycode:paste select="#python-test-debug-plan"/><storycode:paste select="#python-project-packages"/><storycode:paste select="#python-package-edit"/><storycode:paste select="#python-uv-package-restore"/><storycode:paste select="#python-uv-package-graph"/><storycode:paste select="#python-project-package-tests"/></storycode:file>

</storycode:doc>
