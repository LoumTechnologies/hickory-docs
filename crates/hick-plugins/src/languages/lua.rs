use super::lsp;
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "lua",
    languages: &["lua"],
    interfaces: &[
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
        Interface::Lsp {
            candidates: lsp::C_LUA,
            project_dirs: &[],
            installer: None,
        },
    ],
};

fn busted_command(
    root: &std::path::Path,
    file: &std::path::Path,
    name: &str,
) -> Result<testing::TestCommand, String> {
    let cwd = testing::nearest(root, file, ".busted").unwrap_or_else(|| root.to_path_buf());
    let mut argv = vec!["busted".into(), "--ignore-lua".into()];
    if !name.is_empty() {
        let mut pattern = String::from("^");
        for ch in name.chars() {
            if "^$()%.[]*+-?".contains(ch) {
                pattern.push('%');
            }
            pattern.push(ch);
        }
        pattern.push('$');
        argv.extend(["--filter".into(), pattern]);
    }
    let source = file.strip_prefix(&cwd).map_err(|_| "Busted source is outside its project")?;
    argv.push(format!("./{}", source.display()));
    Ok(testing::TestCommand { title: "Busted".into(), cwd, argv })
}

fn script_command(path: &std::path::Path) -> Vec<String> {
    vec!["lua".into(), "--".into(), path.to_string_lossy().into_owned()]
}
