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
    ],
};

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
        let mut pattern = String::from("^");
        for ch in name.chars() {
            if r".^$|()[]*+?{}\".contains(ch) {
                pattern.push('\\');
            }
            pattern.push(ch);
        }
        pattern.push('$');
        argv.extend(["--filter".into(), pattern]);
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
