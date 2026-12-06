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

For source tests, Busted receives the selected file and a Lua pattern anchored
at both ends. Escape punctuation so that the qualified test name has a literal
match. Use the nearest project `.busted` directory when present.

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
