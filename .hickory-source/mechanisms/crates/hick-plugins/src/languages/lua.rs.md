<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/lua.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-562bb8942ce4"></a>
## `crates/hick-plugins/src/languages/lua.rs`

<a id="f-562bb8942ce4-PLUGIN"></a>
### `PLUGIN`

The Lua CLI runs a saved or authored script without a project manifest.
Put the absolute script path after the interpreter option terminator so
profile arguments reach the Lua script intact.

The `.busted` project marker offers a separate syntax build. Lua loads each
saved chunk in text mode without calling it. The driver disables environment
startup hooks and exits before Lua considers its script operand. Dependency
directories and nested Busted projects stay out of the project scan.

Test runs Busted from the selected configuration's directory. The coverage
shortcut opens the same directory so Busted reads that project's default
configuration before collecting cases or running with LuaCov. The focused
planning witness checks the directory and keeps configuration evaluation out
of the Projects reading.

For source tests, Busted receives the selected file and a Lua pattern anchored
at both ends. Escape punctuation so that the qualified test name has a literal
match. Use the nearest project `.busted` directory when present.

Analyze uses the selected saved `.luacheckrc` as its project entry. The
Luacheck command runs in that directory and honors the configuration's
file filters. Its plain formatter supplies inclusive character columns,
so convert the last character to an exclusive end before Problems verifies
both positions against the source.

<storycode:copy id="f-562bb8942ce4-PLUGIN">
use super::lsp;
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "lua",
    languages: &["lua"],
    interfaces: &[
        Interface::Structure {
            languages: &["lua"],
            language: |_| "lua",
            grammar: |_| Some(tree_sitter_lua::LANGUAGE.into()),
        },
        Interface::Project {
            markers: &[".busted", ".luacheckrc"],
        },
        Interface::ProjectCoverage {
            language: |path, _| (path.file_name()?.to_str()? == ".busted").then_some("lua"),
            scope: ProjectCoverageScope::Directory,
            requires_test: true,
        },
        Interface::ProjectMembers {
            extensions: &[],
            matches_name: |name| name == ".busted",
            read: |_, _, _| Ok(Vec::new()),
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |_| false,
                configurations: |_, _, _| Ok(Vec::new()),
                command: Some(|_, manifest, _, _| lua_syntax_check(manifest)),
                rebuild: None,
                clean: None,
                additional_commands: &[AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Test,
                    configurations: None,
                    available: |_| true,
                    command: |_, manifest, _, _| busted_suite(manifest),
                }],
                diagnostics: lua_syntax_diagnostics,
                source_extensions: &["lua"],
            }),
            edit: None,
        },
        Interface::Syntax {
            file_names: &[],
            extensions: &[("lua", "lua", crate::routing::Highlight::Editor)],
        },
        Interface::ScriptRunner { extensions: &["lua"], command: script_command },
        Interface::TestRunner {
            plan: busted_command,
            detect: Some(testing::candidates::lua),
            debug: None,
            scope: testing::Scope::File,
        },
        Interface::TestCoverage(CoverageProvider::BustedLuaCov),
        Interface::Lsp {
            candidates: lsp::C_LUA,
            project_dirs: &[],
            installer: None,
        },
    ],
};

pub static LUACHECK_PLUGIN: Plugin = Plugin {
    id: "luacheck",
    languages: &[],
    interfaces: &[
        Interface::ProjectMembers {
            extensions: &[],
            matches_name: |name| name == ".luacheckrc",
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
                    command: |_, manifest, _, _| luacheck_analyze(manifest),
                }],
                diagnostics: luacheck_diagnostics,
                source_extensions: &["lua"],
            }),
            edit: None,
        },
    ],
};

const LUA_SYNTAX_DRIVER: &str = r#"
local status = 0
for _, path in ipairs(arg) do
  local chunk, message = loadfile(path, "t")
  if not chunk then
    local line, detail
    if message:sub(1, #path + 1) == path .. ":" then
      line, detail = message:sub(#path + 2):match("^(%d+): (.*)$")
    end
    detail = (detail or message):gsub("[\r\n]", " ")
    io.write("Lua syntax: ", path, "\t", line or "0", "\t", detail, "\n")
    status = 1
  end
end
os.exit(status)
"#;

fn busted_suite(manifest: &Path) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = manifest.parent().context("Missing Busted project directory")?;
    let config = manifest.to_str().context("The Busted config path must be UTF-8")?;
    let argv = ["busted", "--ignore-lua", "--config-file", config]
        .map(str::to_owned).to_vec();
    Ok((cwd.to_owned(), argv).into())
}

fn lua_syntax_check(manifest: &Path) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = manifest.parent().context("Missing Busted project directory")?;
    let files = super::saved_syntax_paths(cwd, "Lua",
        |path| path.extension().is_some_and(|extension| extension == "lua"),
        |path| matches!(path.file_name().and_then(|name| name.to_str()),
            Some("lua_modules" | ".luarocks" | "vendor"))
            || path.join(".busted").symlink_metadata().is_ok(),
    )?;
    let argv = ["lua", "-E", "-e", LUA_SYNTAX_DRIVER, "--", "-"]
        .into_iter().map(str::to_owned).chain(files).collect();
    Ok((cwd.to_owned(), argv).into())
}

fn lua_syntax_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    output.lines().filter_map(|row| {
        let mut fields = row.strip_prefix("Lua syntax: ./")?.splitn(3, '\t');
        let path = fields.next()?;
        let line = fields.next()?.parse::<u32>().ok()?;
        let message = fields.next()?;
        if !path.ends_with(".lua") || message.is_empty() { return None; }
        Some(BuildDiagnostic {
            path: path.to_owned(), line, column: 1, column_unit: BuildColumnUnit::Utf8Byte, end: None,
            severity: "error".to_owned(), code: "SyntaxError".to_owned(), message: message.to_owned(),
        })
    }).take(512).collect()
}

fn luacheck_analyze(manifest: &Path) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = manifest.parent().context("Missing Luacheck project directory")?;
    let config = manifest.to_str().context("The Luacheck config path must be UTF-8")?;
    let argv = ["luacheck", "--config", config, "--formatter", "plain",
        "--ranges", "--codes", "--no-color", "--no-cache", "."].map(str::to_owned).to_vec();
    Ok((cwd.to_owned(), argv).into())
}

fn luacheck_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    static ROW: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^(.+?\.lua):(\d+):(\d+)-(\d+): \(([EW]\d{3})\) (.+)$")
            .expect("valid Luacheck output")
    });
    output.lines().filter_map(|line| {
        let row = ROW.captures(line)?;
        let line = row[2].parse::<u32>().ok().filter(|line| *line > 0)?;
        let column = row[3].parse::<u32>().ok().filter(|column| *column > 0)?;
        let end = row[4].parse::<u32>().ok().filter(|last| *last >= column)
            .and_then(|last| last.checked_add(1))
            .map(|column| BuildDiagnosticEnd::Position { line, column });
        let code = &row[5];
        Some(BuildDiagnostic {
            path: row[1].into(), line, column, column_unit: BuildColumnUnit::UnicodeScalar, end,
            severity: if code.starts_with('E') { "error" } else { "warning" }.into(),
            code: code.into(), message: row[6].into(),
        })
    }).take(512).collect()
}

#[cfg(test)]
#[test]
fn luacheck_binds_saved_config_and_reports_inclusive_ranges() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let manifest = Path::new("package/.luacheckrc");
    std::fs::create_dir(root.join("package")).unwrap();
    std::fs::write(root.join(manifest), "include_files = {'src/**'}\n").unwrap();
    let project = project_membership(&root, manifest).unwrap();
    assert!(project.can_analyze && !project.can_build);
    let plan = project_members_build_operation(&root, manifest, &project.manifest_hash, None,
        ProjectBuildOperation::Analyze).unwrap();
    assert_eq!(plan.cwd, root.join("package"));
    assert_eq!(&plan.argv[..3], ["luacheck", "--config", root.join(manifest).to_str().unwrap()]);
    let rows = project_build_diagnostics(manifest,
        "src/with space.lua:1:33-39: (W113) accessing undefined variable 'missing'").unwrap();
    assert_eq!(rows.len(), 1);
    assert_eq!((&*rows[0].path, rows[0].line, rows[0].column, &*rows[0].code),
        ("src/with space.lua", 1, 33, "W113"));
    assert_eq!(rows[0].column_unit, BuildColumnUnit::UnicodeScalar);
    assert_eq!(rows[0].end, Some(BuildDiagnosticEnd::Position { line: 1, column: 40 }));
    std::fs::write(root.join(manifest), "-- changed").unwrap();
    assert!(project_members_build_operation(&root, manifest, &project.manifest_hash, None,
        ProjectBuildOperation::Analyze).is_err());
}

#[cfg(test)]
#[test]
fn lua_syntax_build_scopes_saved_sources_and_reports_lines() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let manifest = Path::new(".busted");
    std::fs::write(root.join(manifest), "error('configuration must not execute')").unwrap();
    for folder in ["src", "nested", "lua_modules"] {
        std::fs::create_dir(root.join(folder)).unwrap();
        std::fs::write(root.join(folder).join("path with spaces.lua"), "local x =").unwrap();
    }
    std::fs::write(root.join("nested/.busted"), "").unwrap();
    std::fs::write(root.join("-valid.lua"), "error('source must not execute')").unwrap();
    let project = project_membership(&root, manifest).unwrap();
    assert!(project.can_build);
    let nested = Path::new("nested/.busted");
    let suite = project_membership(&root, nested).unwrap();
    assert!(suite.can_test);
    assert_eq!(suite.coverage, Some(ProjectCoverageTarget {
        path: "nested".into(),
        language: "lua",
    }));
    let command = project_members_build_operation(&root, nested, &suite.manifest_hash,
        None, ProjectBuildOperation::Test).unwrap();
    assert_eq!(command.cwd, root.join("nested"));
    assert_eq!(command.argv, ["busted", "--ignore-lua", "--config-file",
        root.join(nested).to_str().unwrap()]);
    let plan = project_members_build(&root, manifest, &project.manifest_hash, None).unwrap();
    assert_eq!(&plan.argv[4..], ["--", "-", "./-valid.lua", "./src/path with spaces.lua"]);
    let rows = lua_syntax_diagnostics("Lua syntax: ./src/path with spaces.lua\t2\tunexpected symbol\nLua syntax: ./binary.lua\t0\tattempt to load a binary chunk");
    assert_eq!(rows.iter().map(|row| (row.path.as_str(), row.line)).collect::<Vec<_>>(),
        [("src/path with spaces.lua", 2), ("binary.lua", 0)]);
}

fn busted_command(
    root: &std::path::Path,
    file: &std::path::Path,
    name: &str,
) -> Result<testing::TestCommand, String> {
    let cwd = testing::nearest(root, file, ".busted").unwrap_or_else(|| root.to_path_buf());
    let mut argv = vec!["busted".into(), "--ignore-lua".into()];
    if !name.is_empty() {
        argv.extend(["--filter".into(), testing::lua_literal_pattern(name)]);
    }
    let source = file.strip_prefix(&cwd).map_err(|_| "Busted source is outside its project")?;
    argv.push(format!("./{}", source.display()));
    Ok(testing::TestCommand { title: "Busted".into(), cwd, argv })
}

fn script_command(path: &std::path::Path) -> Vec<String> {
    vec!["lua".into(), "--".into(), path.to_string_lossy().into_owned()]
}
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/lua.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-plugins/src/languages/lua.rs"><storycode:paste select="#f-562bb8942ce4-PLUGIN"/></storycode:file>

</storycode:doc>
