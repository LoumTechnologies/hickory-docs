<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/ruby.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-17056a3abebc"></a>
## `crates/hick-plugins/src/languages/ruby.rs`

Related contracts: [Use the adapter’s transport and the current measured language support](../../../../../guarantees/debugging/an-adapter-that-listens-is-connected-to/contract.md).

<a id="f-17056a3abebc-PLUGIN"></a>
### `PLUGIN`

The Gemfile makes the project syntax check discoverable. The build adapter checks
saved Ruby files with the interpreter's syntax-only mode. It never loads the
Gemfile or starts Bundler. The existing build report checks each saved location
before presenting it in Problems.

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
        Interface::ProjectMembers {
            extensions: &[],
            matches_name: |name| name == "Gemfile",
            read: |_, _, _| Ok(Vec::new()),
            build: Some(ProjectMembershipBuild {
                requires_members: |_| false,
                configurations: |_, _| Ok(Vec::new()),
                command: |_, manifest, _, _| ruby_syntax_check(manifest),
                rebuild: None,
                clean: None,
                diagnostics: ruby_syntax_diagnostics,
                source_extensions: &["rb"],
            }),
            edit: None,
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
        Interface::TestCoverage(CoverageProvider::MinitestRubyCoverage),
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
</storycode:copy>

A Ruby syntax check reports all admitted files even when the first one fails.
Pass file names as arguments and use a fixed launcher to aggregate the exit
status. Pipe each interpreter's output to the terminal through the launcher.
Ruby adds terminal styling to the diagnostic header when it writes directly
to a PTY. The scan excludes nested Gemfile projects and dependency directories.
The diagnostic reader handles the compiler's line-level error in both output
forms, including paths containing spaces.

<storycode:copy id="ruby-project-syntax">
const RUBY_SYNTAX_DRIVER: &str = r#"
require 'rbconfig'
ok = true
ARGV.each do |path|
  command = [RbConfig.ruby, '--disable=rubyopt,gems', '-c', '--', path]
  IO.popen(command, err: [:child, :out]) do |output|
    output.each_line { |line| puts line }
  end
  ok = false unless $?.success?
end
exit(ok ? 0 : 1)
"#;

fn ruby_syntax_check(manifest: &Path) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = manifest.parent().context("Missing Gemfile project directory")?;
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
            anyhow::ensure!(entries <= 16_384, "The Ruby syntax check exceeds its project scan limit");
            if kind.is_dir() {
                if matches!(entry.file_name().to_str(), Some(".git" | ".hick-cache" | ".bundle" | "vendor" | "node_modules"))
                    || path.join("Gemfile").symlink_metadata().is_ok()
                {
                    continue;
                }
                directories.push(path);
            } else if kind.is_file() && path.extension().is_some_and(|extension| extension == "rb") {
                let relative = path.strip_prefix(cwd)?.to_str().context("Ruby source paths must be UTF-8")?;
                anyhow::ensure!(!relative.chars().any(char::is_control), "Ruby source path contains control characters");
                let argument = format!("./{relative}");
                argument_bytes += argument.len() + 4;
                anyhow::ensure!(argument_bytes <= 24_000, "Ruby source paths exceed the terminal command limit");
                files.push(argument);
            }
        }
    }
    anyhow::ensure!(!files.is_empty(), "The project has no saved Ruby files to check");
    files.sort();
    let argv = ["ruby", "--disable=rubyopt,gems", "-e", RUBY_SYNTAX_DRIVER, "--"]
        .into_iter().map(str::to_owned).chain(files).collect();
    Ok((cwd.to_owned(), argv).into())
}

fn ruby_syntax_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    output.lines().filter_map(|row| {
        let row = row.trim();
        let location = row.strip_prefix("./").or_else(|| row.split_once(": ./").map(|(_, tail)| tail))?;
        let (location, detail) = location.rsplit_once(": syntax error")?;
        let (path, line) = location.rsplit_once(':')?;
        let line = line.parse::<u32>().ok().filter(|line| *line > 0)?;
        if !path.ends_with(".rb") { return None; }
        let message = format!("syntax error{}", detail.trim_end_matches(" (SyntaxError)"));
        Some(BuildDiagnostic {
            path: path.to_owned(), line, column: 1, column_unit: BuildColumnUnit::Utf8Byte,
            severity: "error".to_owned(), code: "SyntaxError".to_owned(), message,
        })
    }).take(512).collect()
}

</storycode:copy>

The fixture verifies project admission, argument boundaries, and decoding
multiple line reports. The Minitest tests below exercise the separate Run
and Debug actions.

<storycode:copy id="ruby-minitest">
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
    fn ruby_syntax_build_scopes_paths_and_reads_compiler_locations() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path().canonicalize().unwrap();
        let manifest = Path::new("Gemfile");
        std::fs::write(root.join(manifest), "raise 'Gemfile must not execute'").unwrap();
        for folder in ["src", "nested", "vendor"] {
            std::fs::create_dir(root.join(folder)).unwrap();
            std::fs::write(root.join(folder).join("with spaces.rb"), "def broken(\nend\n").unwrap();
        }
        std::fs::write(root.join("nested/Gemfile"), "").unwrap();
        std::fs::write(root.join("-valid.rb"), "raise 'source must not execute'").unwrap();
        let project = project_membership(&root, manifest).unwrap();
        assert!(project.can_build);
        let plan = project_members_build(&root, manifest, &project.manifest_hash, None).unwrap();
        assert_eq!(&plan.argv[5..], ["./-valid.rb", "./src/with spaces.rb"]);
        let rows = ruby_syntax_diagnostics(concat!(
            "/usr/bin/ruby: ./src/with spaces.rb:2: syntax error found (SyntaxError)\n",
            "> 2 | end\n",
            "./-valid.rb:7: syntax error, unexpected end-of-input\n",
        ));
        assert_eq!(rows.iter().map(|row| (row.path.as_str(), row.line)).collect::<Vec<_>>(),
            [("src/with spaces.rb", 2), ("-valid.rb", 7)]);
    }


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

<storycode:file path="crates/hick-plugins/src/languages/ruby.rs"><storycode:paste select="#f-17056a3abebc-PLUGIN"/><storycode:paste select="#ruby-project-syntax"/><storycode:paste select="#ruby-minitest"/></storycode:file>

</storycode:doc>
