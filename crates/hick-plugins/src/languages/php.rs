use super::lsp;
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "php",
    languages: &["php"],
    interfaces: &[
        Interface::Project {
            markers: &["composer.json"],
        },
        Interface::Syntax {
            file_names: &[],
            extensions: &[("php", "php", crate::routing::Highlight::Editor)],
        },
        Interface::ScriptRunner { extensions: &["php"], command: script_command },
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
