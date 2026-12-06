mod c;
mod cpp;
mod css;
mod dap;
mod dap_install;
mod dart;
mod dockerfile;
mod elixir;
pub(crate) mod fsharp;
mod go;
mod groovy;
mod haskell;
mod html;
mod index_install;
mod java;
mod json;
mod kotlin;
mod lsp;
mod lsp_install;
mod lua;
mod markdown;
mod nix;
pub(crate) mod php;
mod python;
mod r;
mod react;
mod ruby;
mod rust;
mod scala;
mod shellscript;
mod sql;
mod swift;
mod terraform;
mod toml;
mod typescript;
pub(crate) use json::{edit_json_string_array, JsonStringArrayEdit};
pub use typescript::{node_test_runner, relative_ecmascript_imports, strip_jsonc};
pub(crate) mod vb;
mod xml;
mod yaml;
mod zig;
static LATEX_FORMULA: crate::Plugin = crate::Plugin {
    id: "latex",
    languages: &["latex"],
    interfaces: &[crate::Interface::Formula(crate::FormulaBackend {
        language: "latex",
        aliases: &["latex", "tex"],
        file_name: "latex_backend.py",
        interpreters: &["python3", "python"],
        source: concat!("FORMULA_LANGUAGE = 'latex'\n", include_str!("python_backend.py")),
    })],
};
pub static PLUGINS: &[&crate::Plugin] = &[
    &rust::PLUGIN,
    &python::PLUGIN,
    &python::PYTEST_PROJECTS,
    &LATEX_FORMULA,
    &typescript::PLUGIN,
    &typescript::NPM_ARTIFACTS,
    &react::PLUGIN,
    &go::PLUGIN,
    &c::PLUGIN,
    &cpp::PLUGIN,
    &java::PLUGIN,
    &java::GRADLE_PLUGIN,
    &ruby::PLUGIN,
    &ruby::RUBYGEMS_ARTIFACTS,
    &php::PLUGIN,
    &kotlin::PLUGIN,
    &swift::PLUGIN,
    &scala::PLUGIN,
    &elixir::PLUGIN,
    &haskell::PLUGIN,
    &lua::PLUGIN,
    &lua::LUACHECK_PLUGIN,
    &zig::PLUGIN,
    &nix::PLUGIN,
    &json::PLUGIN,
    &yaml::PLUGIN,
    &toml::PLUGIN,
    &html::PLUGIN,
    &css::PLUGIN,
    &markdown::PLUGIN,
    &sql::PLUGIN,
    &terraform::PLUGIN,
    &dockerfile::PLUGIN,
    &shellscript::PLUGIN,
    &shellscript::BATS_PLUGIN,
    &r::PLUGIN,
    &dart::PLUGIN,
    &xml::PLUGIN,
    &groovy::PLUGIN,
    &fsharp::PLUGIN,
    &vb::PLUGIN,
    &crate::csharp::PLUGIN,
];
fn saved_syntax_paths(
    cwd: &std::path::Path,
    language: &str,
    is_source: impl Fn(&std::path::Path) -> bool,
    skip_directory: impl Fn(&std::path::Path) -> bool,
) -> anyhow::Result<Vec<String>> {
    let files = saved_source_paths(cwd, language, is_source, skip_directory)?;
    anyhow::ensure!(!files.is_empty(), "The project has no saved {language} files to check");
    Ok(files)
}

fn saved_source_paths(
    cwd: &std::path::Path,
    language: &str,
    is_source: impl Fn(&std::path::Path) -> bool,
    skip_directory: impl Fn(&std::path::Path) -> bool,
) -> anyhow::Result<Vec<String>> {
    use anyhow::Context;

    let mut directories = vec![cwd.to_owned()];
    let mut files = Vec::new();
    let mut entries = 0;
    let mut argument_bytes = 0;
    while let Some(directory) = directories.pop() {
        for entry in std::fs::read_dir(directory)? {
            let entry = entry?;
            let kind = entry.file_type()?;
            let path = entry.path();
            entries += 1;
            anyhow::ensure!(entries <= 16_384, "The {language} syntax check exceeds its project scan limit");
            if kind.is_dir() {
                if !matches!(entry.file_name().to_str(), Some(".git" | ".hick-cache" | "node_modules"))
                    && !skip_directory(&path)
                {
                    directories.push(path);
                }
            } else if kind.is_file() && is_source(&path) {
                let relative = path.strip_prefix(cwd)?.to_str()
                    .with_context(|| format!("{language} source paths must be UTF-8"))?;
                anyhow::ensure!(!relative.chars().any(char::is_control), "{language} source path contains control characters");
                let argument = format!("./{relative}");
                argument_bytes += argument.len() + 4;
                anyhow::ensure!(argument_bytes <= 24_000, "{language} source paths exceed the terminal command limit");
                files.push(argument);
            }
        }
    }
    files.sort();
    Ok(files)
}
