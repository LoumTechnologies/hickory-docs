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

The Gemfile's Test action uses Bundler and pins it to the same saved Gemfile.
A local Rakefile can define the test task. Without a Rakefile, load the
conventionally named files in `test/` together so Minitest can report the
suite in one run. Keep nested Ruby projects outside that fallback scan.

Analyze loads RuboCop through the selected Gemfile and uses its project
configuration. Pass inspection options directly to the runner so executable
defaults such as `.rubocop` or `RUBOCOP_OPTS` cannot switch the action to
autocorrection. Send each finding as its own terminal record so Problems can
recover complete rows from a partial replay. The formatter converts both
Ruby columns to one-based character positions, including the exclusive end.
The shared engine verifies the span against the saved source.

The package audit reads the selected Gemfile's saved lockfile directly.
Refresh RubySec's advisory database and print the report in Terminal without
running Bundler installation or evaluating the Gemfile.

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
        Interface::ProjectCoverage {
            language: |path, _| (path.file_name().and_then(|name| name.to_str()) == Some("Gemfile")).then_some("ruby"),
            scope: ProjectCoverageScope::Directory,
            requires_test: true,
        },
        Interface::ProjectMembers {
            extensions: &[],
            matches_name: |name| name == "Gemfile",
            read: |_, _, _| Ok(Vec::new()),
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |_| false,
                configurations: |_, _, _| Ok(Vec::new()),
                command: Some(|_, manifest, _, _| ruby_syntax_check(manifest)),
                rebuild: None,
                clean: None,
                additional_commands: &[AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Test,
                    configurations: None,
                    available: |_| true,
                    command: |_, manifest, _, _| ruby_test_suite(manifest),
                }, AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Analyze,
                    configurations: Some(|_, _, _| Ok(vec![ProjectBuildConfiguration {
                        configuration: "Package vulnerabilities".into(),
                        platform: "bundler-audit".into(), framework: None,
                    }])),
                    available: |_| true,
                    command: |_, manifest, _, choice| match choice {
                        Some(_) => ruby_dependency_audit(manifest),
                        None => ruby_analyze(manifest),
                    },
                }],
                diagnostics: ruby_project_diagnostics,
                source_extensions: &["rb", "rake", "gemspec"],
            }),
            edit: None,
        },
        Interface::ProjectPackages {
            extensions: &[],
            file_names: &["Gemfile.lock"],
            read: |_, source| ruby_locked_requirements(source),
            read_restore: |_| Some(ruby_locked_packages),
            restore_command: |_, _, _| Ok(None),
            resolve_command: None,
            check_updates: None,
            update_report: None,
            shared_versions: None,
            edit: |_| None,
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
// A gemspec owns a local package command independently of the Gemfile's
// syntax build. RubyGems evaluates the selected saved specification only
// after Pack starts, and reports its filename in the terminal.
pub static RUBYGEMS_ARTIFACTS: Plugin = Plugin {
    id: "rubygems-artifacts",
    languages: &[],
    interfaces: &[
        Interface::ProjectMembers {
            extensions: &["gemspec"],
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
                    operation: ProjectBuildOperation::Pack,
                    configurations: None,
                    available: |_| true,
                    command: |_, path, _, _| gemspec_pack(path),
                }],
                diagnostics: gemspec_pack_diagnostics,
                source_extensions: &["gemspec"],
            }),
            edit: None,
        },
    ],
};

fn gemspec_pack(manifest: &Path) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let directory = manifest.parent().context("Missing gemspec directory")?;
    let file = manifest.file_name().and_then(|name| name.to_str()).context("The gemspec name must be UTF-8")?;
    // RubyGems expects the gemspec before the options. The explicit relative
    // path keeps a leading dash in its name from becoming an option.
    let argv = vec!["gem".into(), "build".into(), format!("./{file}"), "--norc".into()];
    Ok((directory.to_owned(), argv).into())
}

fn gemspec_pack_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    output.lines().filter_map(|row| {
        let reported = row.strip_prefix("Invalid gemspec in [")?;
        let (manifest, detail) = reported.split_once("]: ")?;
        let manifest = manifest.strip_prefix("./").unwrap_or(manifest);
        let (path, error) = detail.split_once(": syntax error")?;
        let (path, line) = path.rsplit_once(':')?;
        let path = path.strip_prefix("./").unwrap_or(path);
        if path != manifest || !path.ends_with(".gemspec") { return None; }
        let line = line.parse::<u32>().ok().filter(|line| *line > 0)?;
        Some(BuildDiagnostic {
            path: path.to_owned(), line, column: 1, column_unit: BuildColumnUnit::Utf8Byte, end: None,
            severity: "error".to_owned(), code: "SyntaxError".to_owned(), message: format!("syntax error{error}"),
        })
    }).take(512).collect()
}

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
    let files = super::saved_syntax_paths(cwd, "Ruby",
        |path| path.extension().is_some_and(|extension| extension == "rb"),
        |path| matches!(path.file_name().and_then(|name| name.to_str()), Some(".bundle" | "vendor"))
            || path.join("Gemfile").symlink_metadata().is_ok(),
    )?;
    let argv = ["ruby", "--disable=rubyopt,gems", "-e", RUBY_SYNTAX_DRIVER, "--"]
        .into_iter().map(str::to_owned).chain(files).collect();
    Ok((cwd.to_owned(), argv).into())
}

fn ruby_test_suite(manifest: &Path) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let directory = manifest.parent().context("Missing Ruby test project directory")?;
    let mut argv = vec!["bundle".into(), "exec".into()];
    let rakefile = ["Rakefile", "rakefile", "Rakefile.rb", "rakefile.rb"].into_iter()
        .find(|name| directory.join(name).symlink_metadata().is_ok());
    if let Some(rakefile) = rakefile {
        anyhow::ensure!(directory.join(rakefile).symlink_metadata()?.is_file(),
            "Ruby Test requires an ordinary Rakefile in the selected project");
        argv.extend(["rake", "--rakefile", rakefile, "test"].map(str::to_owned));
    } else {
        let test_directory = directory.join("test");
        let files = super::saved_syntax_paths(directory, "Ruby",
            |path| path.starts_with(&test_directory) && path.file_name().and_then(|name| name.to_str())
                .is_some_and(|name| name.ends_with("_test.rb") || (name.starts_with("test_") && name.ends_with(".rb"))),
            |path| !path.starts_with(&test_directory) || path.join("Gemfile").symlink_metadata().is_ok(),
        ).context("Ruby Test needs a Rakefile with a test task or saved test files in test/")?;
        // Minitest reads ARGV during autorun. Remove the loader's file arguments first.
        let loader = "paths = ARGV.dup; ARGV.clear; paths.each { |path| require File.expand_path(path) }";
        argv.extend(["ruby", "-Itest", "-e", loader, "--"].map(str::to_owned));
        argv.extend(files);
    }
    bundled_ruby_command(manifest, argv)
}

fn bundled_ruby_command(manifest: &Path, argv: Vec<String>) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let directory = manifest.parent().context("Missing Gemfile project directory")?;
    let gemfile = manifest.to_str().context("The Gemfile path must be UTF-8")?;
    Ok(ManifestCommand {
        cwd: directory.to_owned(),
        argv,
        env: vec![("BUNDLE_GEMFILE".into(), gemfile.into())],
        input: None,
    })
}

const RUBOCOP_ANALYZE: &str = r#"
require 'json'

class HickoryRuboCopFormatter < RuboCop::Formatter::BaseFormatter
  def file_finished(file, offenses)
    offenses.each do |offense|
      output.puts 'RuboCop: ' + JSON.generate({
        path: File.expand_path(file),
        line: offense.line,
        column: offense.real_column,
        end_line: offense.last_line,
        end_column: offense.last_column + 1,
        severity: offense.severity.name,
        code: offense.cop_name,
        message: offense.message.delete_prefix(offense.cop_name + ': ')
      })
    end
  end
end

options = { formatters: [[HickoryRuboCopFormatter]], color: false, cache: false }
runner = RuboCop::Runner.new(options, RuboCop::ConfigStore.new)
passed = runner.run([])
runner.warnings.each { |message| warn message }
runner.errors.each { |message| warn message }
exit(passed && runner.errors.empty? ? 0 : 1)
"#;

fn ruby_analyze(manifest: &Path) -> anyhow::Result<ManifestCommand> {
    let argv = ["bundle", "exec", "ruby", "-rrubocop", "-e", RUBOCOP_ANALYZE].map(str::to_owned).to_vec();
    bundled_ruby_command(manifest, argv)
}

fn ruby_dependency_audit(manifest: &Path) -> anyhow::Result<ManifestCommand> {
    use anyhow::{Context, ensure};
    let cwd = manifest.parent().context("Missing Gemfile project directory")?;
    let lock = cwd.join("Gemfile.lock");
    let metadata = lock.symlink_metadata().context("Create the selected project's Gemfile.lock before auditing")?;
    ensure!(metadata.is_file() && lock.canonicalize()? == lock,
        "Gemfile.lock must be an ordinary file beside the selected Gemfile");
    // bundler-audit joins this argument to its working directory.
    let argv = ["bundle-audit", "check", "--update", "--gemfile-lock", "Gemfile.lock"]
        .map(str::to_owned).to_vec();
    Ok((cwd.to_owned(), argv).into())
}

fn ruby_project_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    #[derive(serde::Deserialize)]
    struct Offense {
        path: String,
        line: u32,
        column: u32,
        end_line: u32,
        end_column: u32,
        severity: String,
        code: String,
        message: String,
    }

    let lint = output.lines().filter_map(|line| {
        let offense: Offense = serde_json::from_str(line.strip_prefix("RuboCop: ")?).ok()?;
        if !Path::new(&offense.path).is_absolute() || offense.line == 0 || offense.column == 0 {
            return None;
        }
        let severity = match offense.severity.as_str() {
            "fatal" | "error" => "error",
            "info" => "info",
            _ => "warning",
        };
        Some(BuildDiagnostic {
            path: offense.path, line: offense.line, column: offense.column,
            column_unit: BuildColumnUnit::UnicodeScalar,
            end: Some(BuildDiagnosticEnd::Position { line: offense.end_line, column: offense.end_column }),
            severity: severity.into(), code: offense.code, message: offense.message,
        })
    });
    ruby_syntax_diagnostics(output).into_iter().chain(lint).take(512).collect()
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
            path: path.to_owned(), line, column: 1, column_unit: BuildColumnUnit::Utf8Byte, end: None,
            severity: "error".to_owned(), code: "SyntaxError".to_owned(), message,
        })
    }).take(512).collect()
}

</storycode:copy>

The fixture verifies project admission, argument boundaries, and decoding
multiple line reports. The Minitest tests below exercise the separate Run
and Debug actions.

### Browse Bundler's saved dependency graph

Give Gemfile.lock its own Packages action. The roots in DEPENDENCIES and the
specs and edges in the source sections are all saved in one file, so browsing
needs neither Bundler nor execution of the Gemfile. A name can have several
platform variants. Retain each locked version and leave a dependency link
unresolved if the name alone cannot identify its destination.

<storycode:copy id="ruby-package-lock-reading">
fn ruby_locked_requirement(line: &str) -> anyhow::Result<(&str, Option<&str>)> {
    use anyhow::{Context, ensure};
    let text = line.trim().trim_end_matches('!');
    let (name, constraint) = match text.split_once(" (") {
        Some((name, value)) => (name, Some(value.strip_suffix(')').filter(|value| !value.is_empty())
            .context("Invalid Bundler lockfile requirement")?)),
        None => (text, None),
    };
    ensure!(!name.is_empty() && name.len() <= 256 && name.bytes().all(|byte| byte.is_ascii_alphanumeric() || b"_.-".contains(&byte)),
        "Invalid Bundler lockfile gem name");
    Ok((name, constraint))
}

fn ruby_locked_requirements(source: &str) -> anyhow::Result<Vec<ProjectPackage>> {
    use anyhow::Context;
    let mut lines = source.lines().skip_while(|line| *line != "DEPENDENCIES");
    lines.next().context("The Bundler lockfile has no DEPENDENCIES section")?;
    lines.take_while(|line| line.is_empty() || line.starts_with(' '))
        .filter(|line| !line.is_empty()).map(|line| {
            let (name, requirement) = ruby_locked_requirement(line)?;
            Ok(ProjectPackage {
                name: name.into(), requirement: requirement.map(str::to_owned),
                conditions: vec!["Saved lockfile".into()],
            })
        }).collect()
}

fn ruby_locked_packages(
    _: &Path, manifest: &Path, source: &str,
) -> anyhow::Result<Option<(std::path::PathBuf, Vec<ResolvedPackage>)>> {
    use anyhow::{Context, ensure};

    let roots = ruby_locked_requirements(source)?;
    let mut packages = Vec::<ResolvedPackage>::new();
    let mut keys = std::collections::HashSet::new();
    let (mut origin, mut in_specs) = (None, false);
    let (mut section_start, mut edge_count) = (0, 0);
    for line in source.lines().filter(|line| !line.is_empty()) {
        if !line.starts_with(' ') {
            origin = match line {
                "GEM" => Some("RubyGems"),
                "GIT" => Some("Git"),
                "PATH" => Some("Local path"),
                _ => None,
            };
            in_specs = false;
            section_start = packages.len();
        } else if let Some(origin) = origin {
            if line == "  specs:" {
                in_specs = true;
            } else if in_specs {
                let (name, requirement) = ruby_locked_requirement(line)?;
                if line.starts_with("      ") {
                    ensure!(packages.len() > section_start, "Bundler dependency has no locked parent");
                    edge_count += 1;
                    ensure!(edge_count <= 40_000, "Too many Bundler lockfile dependencies");
                    let parent = packages.last_mut().and_then(|package| package.dependencies.as_mut())
                        .context("Bundler dependency has no locked parent")?;
                    parent.push(ResolvedPackageDependency {
                        name: name.into(), requirement: requirement.map(str::to_owned),
                        version: None, source: None,
                    });
                } else if line.starts_with("    ") {
                    let version = requirement.filter(|version| version.len() <= 256)
                        .context("Missing or oversized Bundler lockfile version")?;
                    ensure!(packages.len() < 20_000, "Too many locked Bundler gems");
                    ensure!(keys.insert((name, version, origin)), "Duplicate Bundler lockfile gem identity");
                    packages.push(ResolvedPackage {
                        direct: None, name: name.into(), version: version.into(), target: None,
                        source: Some(origin.into()), dependencies: Some(Vec::new()),
                    });
                }
            }
        }
    }

    let mut by_name = std::collections::HashMap::new();
    for (index, package) in packages.iter().enumerate() {
        by_name.entry(package.name.clone()).and_modify(|index| *index = None).or_insert(Some(index));
    }
    let resolve = |name: &str| by_name.get(name).copied().flatten();
    let mut pending = roots.iter().filter_map(|root| resolve(&root.name)).collect::<Vec<_>>();
    for &index in &pending {
        packages[index].direct = Some(true);
    }
    let mut visited = std::collections::HashSet::new();
    while let Some(index) = pending.pop() {
        if !visited.insert(index) { continue; }
        let package = &mut packages[index];
        package.direct.get_or_insert(false);
        pending.extend(package.dependencies.iter().flatten().filter_map(|edge| resolve(&edge.name)));
    }

    let identities = packages.iter().map(|package| (package.version.clone(), package.source.clone())).collect::<Vec<_>>();
    for edge in packages.iter_mut().flat_map(|package| package.dependencies.iter_mut().flatten()) {
        if let Some(index) = resolve(&edge.name) {
            edge.version = Some(identities[index].0.clone());
            edge.source = identities[index].1.clone();
        }
    }
    Ok(Some((manifest.to_owned(), packages)))
}
</storycode:copy>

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
    fn gemspec_pack_binds_one_saved_specification() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path().canonicalize().unwrap();
        let nested = root.join("gems");
        std::fs::create_dir(&nested).unwrap();
        let manifest = Path::new("gems/-with spaces.gemspec");
        std::fs::write(root.join(manifest), "raise 'do not evaluate during inspection'").unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_pack && !reading.can_build);
        let pack = |hash: &str| project_members_build_operation(&root, manifest, hash, None, ProjectBuildOperation::Pack);
        let command = pack(&reading.manifest_hash).unwrap();
        assert_eq!(command.cwd, nested);
        assert_eq!(command.argv, ["gem", "build", "./-with spaces.gemspec", "--norc"]);
        std::fs::write(root.join(manifest), "changed").unwrap();
        assert!(pack(&reading.manifest_hash).is_err());
        let rows = gemspec_pack_diagnostics("Invalid gemspec in [./-with spaces.gemspec]: ./-with spaces.gemspec:2: syntax errors found");
        assert_eq!(rows.len(), 1);
        assert_eq!((&*rows[0].path, rows[0].line), ("-with spaces.gemspec", 2));
    }

    #[test]
    fn bundler_lock_graph_keeps_platform_variants_and_links_unique_dependencies() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let lock = Path::new("Gemfile.lock");
        let source = "PATH\n  remote: local\n  specs:\n    app (1.0)\n      helper (~> 2)\n      native\n\nGEM\n  remote: https://rubygems.org/\n  specs:\n    helper (2.1)\n    native (3.0-x86_64-linux)\n    native (3.0-arm64-darwin)\n\nDEPENDENCIES\n  app!\n\nBUNDLED WITH\n  4.1.1\n";
        std::fs::write(root.join(lock), source).unwrap();
        let reading = crate::project_packages(&root, lock).unwrap();
        assert_eq!(reading.packages[0].name, "app");
        assert!(!reading.can_restore && !reading.can_edit);
        let Some(crate::PackageRestoreReading::Available { source: path, packages }) = reading.restore else {
            panic!("Expected the saved Bundler graph");
        };
        assert_eq!(path, "Gemfile.lock");
        assert_eq!(packages[0].direct, Some(true));
        assert_eq!(packages[1].direct, Some(false));
        assert!(packages[2..].iter().all(|package| package.direct.is_none()));
        let edges = packages[0].dependencies.as_ref().unwrap();
        assert_eq!(edges[0].version.as_deref(), Some("2.1"));
        assert_eq!(edges[1].version, None);
        assert_eq!(std::fs::read_to_string(root.join(lock)).unwrap(), source);
    }

    #[test]
    fn ruby_dependency_audit_reads_only_the_selected_saved_lockfile() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("member with spaces/Gemfile");
        let cwd = root.join(manifest.parent().unwrap());
        std::fs::create_dir(&cwd).unwrap();
        std::fs::write(root.join(manifest), "source 'https://rubygems.org'\n").unwrap();
        std::fs::write(root.join("Gemfile.lock"), "parent lock").unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        let choice = reading.analyze_configurations.as_ref().unwrap().iter()
            .find(|choice| choice.configuration == "Package vulnerabilities").unwrap();
        let plan = || project_members_build_operation(&root, manifest, &reading.manifest_hash,
            Some(choice), ProjectBuildOperation::Analyze);
        assert!(plan().is_err());
        let lock = cwd.join("Gemfile.lock");
        std::fs::write(&lock, "member lock").unwrap();
        let command = plan().unwrap();
        assert_eq!(command.cwd, cwd);
        assert_eq!(command.argv, ["bundle-audit", "check", "--update", "--gemfile-lock", "Gemfile.lock"]);
        assert_eq!(std::fs::read_to_string(lock).unwrap(), "member lock");
    }

    #[test]
    fn ruby_analysis_bind_gemfile_and_decode_rubocop_positions() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("Gemfile");
        let gemfile = root.join(manifest);
        std::fs::write(&gemfile, "gem 'rubocop'\n").unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_analyze);
        let run = project_members_build_operation(&root, manifest, &reading.manifest_hash, None, ProjectBuildOperation::Analyze).unwrap();
        assert_eq!(run.cwd, root);
        assert_eq!(&run.argv[..5], ["bundle", "exec", "ruby", "-rrubocop", "-e"]);
        assert_eq!(run.env, [("BUNDLE_GEMFILE".into(), gemfile.to_str().unwrap().into())]);

        let source = root.join("with spaces.rb");
        let finding = serde_json::json!({
            "path": source, "line": 1, "column": 12, "end_line": 1, "end_column": 13,
            "severity": "convention", "code": "Style/Semicolon", "message": "Do not use semicolons."
        });
        let output = format!("RuboCop: truncated record\nRuboCop: {finding}\n");
        let rows = project_build_diagnostics(manifest, &output).unwrap();
        assert_eq!(rows.len(), 1);
        assert_eq!((&*rows[0].path, rows[0].column, &*rows[0].code), (source.to_str().unwrap(), 12, "Style/Semicolon"));
        assert_eq!(rows[0].column_unit, BuildColumnUnit::UnicodeScalar);
        assert_eq!(rows[0].end, Some(BuildDiagnosticEnd::Position { line: 1, column: 13 }));
    }

    #[test]
    fn ruby_test_uses_rake_or_conventional_owned_files() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("Gemfile");
        std::fs::write(root.join(manifest), "gem 'minitest'\n").unwrap();
        std::fs::create_dir_all(root.join("test/nested")).unwrap();
        for file in ["test/test_first.rb", "test/with spaces_test.rb", "test/test_helper_disabled.txt",
            "test/support.rb", "test/nested/Gemfile", "test/nested/test_neighbor.rb"] {
            std::fs::write(root.join(file), "").unwrap();
        }
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_test);
        assert_eq!(reading.coverage, Some(ProjectCoverageTarget { path: ".".into(), language: "ruby" }));
        let nested = project_membership(&root, Path::new("test/nested/Gemfile")).unwrap();
        assert_eq!(nested.coverage, Some(ProjectCoverageTarget { path: "test/nested".into(), language: "ruby" }));
        let plan = || project_members_build_operation(&root, manifest, &reading.manifest_hash, None, ProjectBuildOperation::Test);
        let fallback = plan().unwrap();
        assert_eq!(fallback.cwd, root);
        assert_eq!(&fallback.argv[..5], ["bundle", "exec", "ruby", "-Itest", "-e"]);
        assert_eq!(&fallback.argv[7..], ["./test/test_first.rb", "./test/with spaces_test.rb"]);
        assert_eq!(fallback.env, [("BUNDLE_GEMFILE".into(), root.join(manifest).to_str().unwrap().into())]);

        std::fs::write(root.join("Rakefile"), "task :test\n").unwrap();
        let rake = plan().unwrap();
        assert_eq!(rake.argv, ["bundle", "exec", "rake", "--rakefile", "Rakefile", "test"]);
        std::fs::write(root.join(manifest), "").unwrap();
        assert!(plan().is_err());
    }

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

<storycode:file path="crates/hick-plugins/src/languages/ruby.rs"><storycode:paste select="#f-17056a3abebc-PLUGIN"/><storycode:paste select="#ruby-project-syntax"/><storycode:paste select="#ruby-package-lock-reading"/><storycode:paste select="#ruby-minitest"/></storycode:file>

</storycode:doc>
