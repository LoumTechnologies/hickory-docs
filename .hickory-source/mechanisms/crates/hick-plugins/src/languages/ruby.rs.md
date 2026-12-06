<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/ruby.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-17056a3abebc"></a>
## `crates/hick-plugins/src/languages/ruby.rs`

Related contracts: [Use the adapter’s transport and the current measured language support](../../../../../guarantees/debugging/an-adapter-that-listens-is-connected-to/contract.md).

<a id="f-17056a3abebc-PLUGIN"></a>
### `PLUGIN`

The Minitest provider runs the selected saved Ruby file. Re-read that file
before planning so the filter must still identify one declared method.
Minitest accepts the class-qualified name as a literal argument, which
keeps a method with the same name in another class outside the selection.

Test Debug reuses the selected command. A captured Ruby file can be previewed
before it exists on disk because the engine will materialize and recheck the
admitted source before invoking Ruby.

<storycode:copy id="f-17056a3abebc-PLUGIN">
use super::{dap, lsp};
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "ruby",
    languages: &["ruby"],
    interfaces: &[
        Interface::Structure {
            languages: &["ruby"],
            language: |_| "ruby",
            grammar: |_| Some(tree_sitter_ruby::LANGUAGE.into()),
        },
        Interface::Project {
            markers: &["Gemfile"],
        },
        Interface::Syntax {
            file_names: &[],
            extensions: &[("rb", "ruby", crate::routing::Highlight::Editor)],
        },
        Interface::Dap {
            candidates: dap::C_RUBY,
            project_dirs: &[],
            installer: None,
        },
        Interface::TestRunner {
            debug: Some(minitest_debug),
            plan: minitest_command,
            detect: Some(testing::candidates::ruby),
            scope: testing::Scope::File,
        },
        Interface::Lsp {
            candidates: lsp::C_RUBY,
            project_dirs: &[],
            installer: None,
        },
    ],
};
fn minitest_command(
    root: &std::path::Path,
    file: &std::path::Path,
    name: &str,
) -> Result<testing::TestCommand, String> {
    let (relative, source) = read_project_manifest(root, file).map_err(|error| error.to_string())?;
    let candidates = testing::candidates::ruby("ruby", &source)?;
    if !candidates.syntax_complete || candidates.candidates.is_empty() {
        return Err("Choose a saved Ruby file with explicit Minitest test methods and complete syntax.".into());
    }
    if !name.is_empty() && candidates.candidates.iter()
        .filter(|case| case.name_filter.as_deref() == Some(name)).count() != 1
    {
        return Err("Choose one unambiguous class-qualified Minitest method.".into());
    }
    let cwd = testing::nearest(root, file, "Gemfile").unwrap_or_else(|| root.to_owned());
    let mut argv = if cwd.join("Gemfile").is_file() {
        vec!["bundle".into(), "exec".into(), "ruby".into()]
    } else {
        vec!["ruby".into()]
    };
    argv.extend(["-Itest".into(), "--".into(), file.to_str().ok_or("Ruby test path is not UTF-8")?.into()]);
    if !name.is_empty() {
        argv.extend(["--name".into(), name.into()]);
    }
    let relative = relative.to_string_lossy();
    let target = if name.is_empty() { relative.as_ref() } else { name };
    Ok(testing::TestCommand { title: format!("Minitest: {target}"), cwd, argv })
}
fn minitest_debug(
    root: &std::path::Path,
    file: &std::path::Path,
    name: &str,
    captured_source: Option<&std::path::Path>,
) -> Result<testing::TestDebugCommand, String> {
    if !cfg!(unix) {
        return Err("Minitest Debug currently requires a Unix runtime.".into());
    }
    if name.is_empty() {
        return Err("Choose an exact class-qualified Minitest test method.".into());
    }
    let preparation = if let Some(source) = captured_source {
        if source != file {
            return Err("The captured Ruby source differs from the selected test file.".into());
        }
        None
    } else {
        let command = minitest_command(root, file, name)?;
        let gemfile = command.cwd.join("Gemfile");
        let gemfile = gemfile.is_file().then_some(gemfile);
        Some(testing::TestDebugPreparation::RubyMinitest { command, gemfile })
    };
    Ok(testing::TestDebugCommand {
        title: format!("Debug Minitest: {name}"),
        program: file.to_owned(),
        cwd: file.parent().unwrap_or(root).to_owned(),
        launch: serde_json::json!({}),
        framework: "minitest",
        preparation,
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn minitest_qualifies_names_and_refuses_ambiguous_methods() {
        let workspace = tempfile::tempdir().unwrap();
        let root = workspace.path().canonicalize().unwrap();
        let file = root.join("test_sample.rb");
        let selected = "class Chosen < Minitest::Test\n  def test_same; end\nend\n";
        let neighbor = "class Neighbor < Minitest::Test\n  def test_same; end\nend\n";
        std::fs::write(&file, format!("{selected}{neighbor}")).unwrap();
        let plan = minitest_command(&root, &file, "Chosen#test_same").unwrap();
        assert_eq!(&plan.argv[plan.argv.len() - 2..], ["--name", "Chosen#test_same"]);
        assert!(minitest_command(&root, &file, "test_same").is_err());
        std::fs::write(&file, format!("{selected}{neighbor}{selected}")).unwrap();
        assert!(minitest_command(&root, &file, "Chosen#test_same").is_err());
    }
}
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/ruby.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-plugins/src/languages/ruby.rs"><storycode:paste select="#f-17056a3abebc-PLUGIN"/></storycode:file>

</storycode:doc>
