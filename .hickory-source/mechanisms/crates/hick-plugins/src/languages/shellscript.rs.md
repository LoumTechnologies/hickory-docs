<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/shellscript.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-700135e00e99"></a>
## `crates/hick-plugins/src/languages/shellscript.rs`

<a id="f-700135e00e99-PLUGIN"></a>
### `PLUGIN`

Use the host's POSIX shell for `.sh` and Bash for `.bash`. The chosen
interpreter receives the script as a file and profile arguments as separate
values. The same declaration supplies Run to each editor.

Bats files share shell highlighting and indentation. Their own provider
recognizes test declarations and sends a single workspace-relative file to
Bats with a literal, anchored name filter. Prefix the file argument with
`./` so a name beginning with a hyphen cannot become a runner option.
The file also supplies its own Projects Test and coverage actions. Use its
containing directory for both commands and retain the exact file path for
discovery and replay, even when a sibling defines the same test name.

A saved ShellCheck configuration offers Analyze for scripts in its directory.
Pass the selected configuration explicitly and stop at nested configurations
so a parent run cannot apply the wrong rules. ShellCheck's JSON1 reporter
supplies both character positions without tab expansion. The engine validates
those positions before Problems selects the span.

<storycode:copy id="f-700135e00e99-PLUGIN">
use super::lsp;
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "shellscript",
    languages: &["shellscript"],
    interfaces: &[
        Interface::SessionWrites {
            aliases: &["sh", "bash", "shell", "posix-sh", "shellscript"],
            extract: crate::session_writes::extract_shell_writes,
        },
        Interface::ProjectMembers {
            extensions: &[],
            matches_name: |name| SHELLCHECK_CONFIGS.contains(&name),
            read: |_, _, _| Ok(Vec::new()),
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |_| false,
                configurations: |_, _, _| Ok(Vec::new()),
                command: None,
                rebuild: None,
                clean: None,
                additional_commands: &[AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Analyze,
                    configurations: None,
                    available: |_| true,
                    command: |_, manifest, _, _| shellcheck_analyze(manifest),
                }],
                diagnostics: shellcheck_diagnostics,
                source_extensions: SHELLCHECK_EXTENSIONS,
            }),
            edit: None,
        },
        Interface::Syntax {
            file_names: &[],
            extensions: &[
                ("sh", "shellscript", crate::routing::Highlight::Editor),
                ("bash", "shellscript", crate::routing::Highlight::Editor),
                ("zsh", "shellscript", crate::routing::Highlight::Editor),
            ],
        },
        Interface::ScriptRunner { extensions: &["sh", "bash"], command: script_command },
        Interface::Lsp {
            candidates: lsp::C_SHELLSCRIPT,
            project_dirs: &[],
            installer: None,
        },
    ],
};

pub static BATS_PLUGIN: Plugin = Plugin {
    id: "bats",
    languages: &["bats"],
    interfaces: &[
        Interface::ProjectMembers {
            extensions: &["bats"],
            matches_name: |_| false,
            read: |_, _, _| Ok(Vec::new()),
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
                    command: |_, file, _, _| {
                        use anyhow::Context;
                        let directory = file.parent().context("Missing Bats file directory")?;
                        let plan = bats_command(directory, file, "").map_err(anyhow::Error::msg)?;
                        Ok((plan.cwd, plan.argv).into())
                    },
                }],
                diagnostics: |_| Vec::new(),
                source_extensions: &["bats"],
            }),
            edit: None,
        },
        Interface::ProjectCoverage {
            language: |path, _| path.extension()?.to_str()?.eq_ignore_ascii_case("bats").then_some("bats"),
            scope: ProjectCoverageScope::Manifest,
            requires_test: true,
        },
        Interface::Syntax {
            file_names: &[],
            extensions: &[("bats", "bats", crate::routing::Highlight::Editor)],
        },
        Interface::TestRunner {
            plan: bats_command,
            detect: Some(testing::candidates::bats),
            debug: None,
            scope: testing::Scope::File,
        },
        Interface::TestCoverage(CoverageProvider::BatsKcov),
    ],
};

const SHELLCHECK_CONFIGS: &[&str] = &[".shellcheckrc", "shellcheckrc"];
const SHELLCHECK_EXTENSIONS: &[&str] = &["sh", "bash", "dash", "ksh"];

fn shellcheck_analyze(manifest: &Path) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = manifest.parent().context("Missing ShellCheck project directory")?;
    let config = manifest.to_str().context("The ShellCheck config path must be UTF-8")?;
    let files = super::saved_syntax_paths(cwd, "shell",
        |path| path.extension().and_then(|ext| ext.to_str()).is_some_and(|ext| SHELLCHECK_EXTENSIONS.contains(&ext)),
        |directory| SHELLCHECK_CONFIGS.iter().any(|name| directory.join(name).symlink_metadata().is_ok()),
    )?;
    let argv = ["shellcheck", "--rcfile", config, "--format=json1", "--"]
        .into_iter().map(str::to_owned).chain(files).collect();
    let mut plan = ManifestCommand::from((cwd.to_owned(), argv));
    // The explicit read-only invocation controls the format and selected RC.
    plan.env.push(("SHELLCHECK_OPTS".into(), String::new()));
    Ok(plan)
}

fn shellcheck_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    #[derive(serde::Deserialize)]
    struct Report {
        comments: Vec<Finding>,
    }

    #[derive(serde::Deserialize)]
    #[serde(rename_all = "camelCase")]
    struct Finding {
        file: String,
        line: u32,
        column: u32,
        end_line: u32,
        end_column: u32,
        code: u32,
        level: String,
        message: String,
    }

    output.lines()
        .filter_map(|line| serde_json::from_str::<Report>(line).ok())
        .flat_map(|report| report.comments)
        .filter_map(|row| {
            if row.line == 0 || row.column == 0 { return None; }
            let severity = match row.level.as_str() {
                "error" => "error",
                "warning" => "warning",
                "info" | "style" => "info",
                _ => return None,
            };
            Some(BuildDiagnostic {
                path: row.file, line: row.line, column: row.column, column_unit: BuildColumnUnit::UnicodeScalar,
                end: Some(BuildDiagnosticEnd::Position { line: row.end_line, column: row.end_column }),
                severity: severity.into(), code: format!("SC{}", row.code), message: row.message,
            })
        }).take(512).collect()
}

#[cfg(test)]
#[test]
fn shellcheck_uses_selected_config_and_saved_script_scope() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let manifest = Path::new(".shellcheckrc");
    std::fs::write(root.join(manifest), "disable=SC2034\n").unwrap();
    std::fs::write(root.join("with space.sh"), "").unwrap();
    std::fs::write(root.join("unsupported.zsh"), "").unwrap();
    std::fs::create_dir(root.join("nested")).unwrap();
    std::fs::write(root.join("nested/shellcheckrc"), "").unwrap();
    std::fs::write(root.join("nested/other.sh"), "").unwrap();
    let reading = project_membership(&root, manifest).unwrap();
    assert!(reading.can_analyze && !reading.can_build);
    let plan = project_members_build_operation(&root, manifest, &reading.manifest_hash, None,
        ProjectBuildOperation::Analyze).unwrap();
    assert_eq!(plan.cwd, root);
    assert_eq!(plan.argv, ["shellcheck", "--rcfile", root.join(manifest).to_str().unwrap(),
        "--format=json1", "--", "./with space.sh"]);
    assert_eq!(plan.env, [("SHELLCHECK_OPTS".into(), String::new())]);

    let rows = project_build_diagnostics(manifest, concat!(
        "Unrelated output\n",
        r#"{"comments":[{"file":"./with space.sh","line":3,"endLine":3,"column":26,"endColumn":28,"level":"info","code":2086,"message":"Double quote to prevent globbing and word splitting.","fix":null}]}"#,
    )).unwrap();
    assert_eq!(rows.len(), 1);
    assert_eq!((&*rows[0].path, rows[0].column, &*rows[0].code), ("./with space.sh", 26, "SC2086"));
    assert_eq!(rows[0].column_unit, BuildColumnUnit::UnicodeScalar);
    assert_eq!(rows[0].end, Some(BuildDiagnosticEnd::Position { line: 3, column: 28 }));
    std::fs::write(root.join(manifest), "disable=SC2086\n").unwrap();
    assert!(project_members_build_operation(&root, manifest, &reading.manifest_hash, None,
        ProjectBuildOperation::Analyze).is_err());
}

fn bats_command(
    root: &std::path::Path,
    file: &std::path::Path,
    name: &str,
) -> Result<testing::TestCommand, String> {
    let source = file.strip_prefix(root).map_err(|_| "Bats source is outside the workspace")?;
    if !source.extension().and_then(|ext| ext.to_str()).is_some_and(|ext| ext.eq_ignore_ascii_case("bats")) {
        return Err("Select a saved .bats test file".into());
    }
    let mut argv = vec!["bats".into(), "--tap".into()];
    if !name.is_empty() {
        argv.extend(["--filter".into(), testing::bats_name_pattern(&[name])]);
    }
    argv.push(format!("./{}", source.display()));
    Ok(testing::TestCommand { title: "Bats".into(), cwd: root.to_path_buf(), argv })
}

fn script_command(path: &std::path::Path) -> Vec<String> {
    let interpreter = if path.extension().and_then(|ext| ext.to_str())
        .is_some_and(|ext| ext.eq_ignore_ascii_case("bash"))
    {
        "bash"
    } else {
        "sh"
    };
    vec![interpreter.into(), "--".into(), path.to_string_lossy().into_owned()]
}
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/shellscript.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-plugins/src/languages/shellscript.rs"><storycode:paste select="#f-700135e00e99-PLUGIN"/></storycode:file>

</storycode:doc>
