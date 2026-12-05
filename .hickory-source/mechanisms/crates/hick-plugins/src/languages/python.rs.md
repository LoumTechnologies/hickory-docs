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
        Interface::ProjectPackages {
            extensions: &[],
            file_names: &["pyproject.toml"],
            read: pyproject_dependencies,
            read_restore: |_| None,
            restore_command: |_, _, _| Ok(None),
            shared_versions: None,
            edit: None,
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

#[derive(Default)]
struct PythonDeclarations {
    rows: Vec<ProjectPackage>,
    bytes: usize,
    group_steps: usize,
}

impl PythonDeclarations {
    fn requirement(&mut self, raw: &str, usage: Option<&str>) -> anyhow::Result<()> {
        let raw = raw.trim();
        let end = raw.bytes().take_while(|byte| byte.is_ascii_alphanumeric() || b"-_.".contains(byte)).count();
        let (name, rest) = raw.split_at(end);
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
<storycode:file path="crates/hick-plugins/src/languages/python.rs"><storycode:paste select="#f-3783720f4686-PLUGIN"/><storycode:paste select="#f-3783720f4686-test_command"/><storycode:paste select="#f-3783720f4686-editor_root"/><storycode:paste select="#f-3783720f4686-editor_settings"/><storycode:paste select="#python-test-debug-plan"/><storycode:paste select="#python-project-packages"/><storycode:paste select="#python-project-package-tests"/></storycode:file>

</storycode:doc>
