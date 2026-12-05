<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/java.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-ce848aea8da3"></a>
## `crates/hick-plugins/src/languages/java.rs`

<a id="f-ce848aea8da3-PLUGIN"></a>
### `PLUGIN`

The Maven Projects reading lists authored top-level reactor modules without
running Maven. An aggregator with pom packaging can add a saved POM through
the draft review. The planner shares the build's bounded traversal of the
saved reactor so a proposed module cannot introduce a cycle. Removal edits
the exact XML declaration even when its POM is missing. Profile modules
and neighboring comments keep their source text. The build validates the corresponding POMs recursively in the
open workspace before starting Maven. Clean runs the clean lifecycle and
Rebuild runs clean followed by the same compile phase as Build. All three
actions pass the selected POM as a separate argument, including paths with
spaces. The parser retains positioned
compiler messages and deduplicates repeated summaries. Javac columns expand
tabs, so the server resolves them back to source columns when it verifies
the saved source.

Gradle settings have a separate reader and command. The Files popover can
open existing scripts from plain top-level include calls in either settings
dialect. Settings scripts can compute the build graph and change where its
projects live. The read deliberately limits itself to literal paths and
leaves evaluation to the explicit Build, Rebuild or Clean process. Gradle
uses the selected directory's ordinary wrapper when available. A folder
with both settings dialects needs an unambiguous choice before starting
Gradle. Javac's caret provides the column that the terminal header omits.

<storycode:copy id="f-ce848aea8da3-PLUGIN">
use super::{dap, dap_install, lsp, lsp_install};
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "java",
    languages: &["java"],
    interfaces: &[
        Interface::Project {
            markers: &["pom.xml", "settings.gradle", "settings.gradle.kts", "build.gradle", "build.gradle.kts"],
        },
        Interface::ProjectMembers {
            edit: Some(ProjectMembershipEditor {
                supports: |_, source| maven_document(source).is_ok_and(|document| {
                    let project = document.root_element();
                    maven_aggregator(project) || maven_children(project, "modules").next().is_some()
                }),
                plan: edit_maven_modules,
            }),
            extensions: &[],
            matches_name: |name| name == "pom.xml",
            read: maven_modules,
            build: Some(ProjectMembershipBuild {
                requires_members: |_| false,
                configurations: |_, _| Ok(Vec::new()),
                command: |root, config, source, _| maven_project_command(root, config, source, ProjectBuildOperation::Build),
                rebuild: Some(|root, config, source, _| maven_project_command(root, config, source, ProjectBuildOperation::Rebuild)),
                clean: Some(|root, config, source, _| maven_project_command(root, config, source, ProjectBuildOperation::Clean)),
                diagnostics: maven_build_diagnostics,
                source_extensions: &["java"],
            }),
        },
        Interface::Syntax {
            file_names: &[],
            extensions: &[("java", "java", crate::routing::Highlight::Editor)],
        },
        Interface::Lsp {
            candidates: lsp::C_JAVA,
            project_dirs: &[],
            installer: Some(&lsp_install::JAVA),
        },
        Interface::Dap {
            candidates: dap::C_JAVA,
            project_dirs: &[],
            installer: Some(&dap_install::JAVA),
        },
    ],
};

pub static GRADLE_PLUGIN: Plugin = Plugin {
    id: "gradle",
    languages: &[],
    interfaces: &[
    Interface::ProjectMembers {
        edit: None,
        extensions: &[],
        matches_name: is_gradle_settings,
        read: gradle_project_members,
        build: Some(ProjectMembershipBuild {
            requires_members: |_| false,
            configurations: |_, _| Ok(Vec::new()),
            command: |_, config, _, _| gradle_project_command(config, ProjectBuildOperation::Build),
            clean: Some(|_, config, _, _| gradle_project_command(config, ProjectBuildOperation::Clean)),
            rebuild: Some(|_, config, _, _| gradle_project_command(config, ProjectBuildOperation::Rebuild)),
            diagnostics: gradle_build_diagnostics,
            source_extensions: &["java"],
        }),
    },
    ],
};

fn maven_document(source: &str) -> anyhow::Result<roxmltree::Document<'_>> {
    let document = roxmltree::Document::parse(source)?;
    anyhow::ensure!(document.root_element().has_tag_name("project"), "Expected a Maven project element");
    Ok(document)
}

fn maven_children<'doc, 'input: 'doc>(
    parent: roxmltree::Node<'doc, 'input>, tag: &'static str,
) -> impl Iterator<Item = roxmltree::Node<'doc, 'input>> {
    parent.children().filter(move |node| {
        node.has_tag_name(tag) && node.tag_name().namespace() == parent.tag_name().namespace()
    })
}

fn maven_aggregator(project: roxmltree::Node<'_, '_>) -> bool {
    maven_children(project, "packaging").next().and_then(|node| node.text()).map(str::trim) == Some("pom")
}

fn maven_module_entries<'doc, 'input: 'doc>(
    root: &Path, config: &Path, project: roxmltree::Node<'doc, 'input>,
) -> anyhow::Result<Vec<(roxmltree::Node<'doc, 'input>, String)>> {
    use anyhow::Context;
    let parent = config.parent().context("Missing Maven project directory")?.strip_prefix(root)?;
    let mut paths = Vec::new();
    for module in maven_children(project, "modules").flat_map(|group| maven_children(group, "module")) {
        anyhow::ensure!(paths.len() < 512, "Too many Maven modules");
        let entry = module.text().map(str::trim).filter(|text| !text.is_empty())
            .context("Expected a Maven module path")?.replace('\\', "/");
        let default_pom = root.join(project_member_path(parent, &format!("{entry}/pom.xml"))?);
        let candidate = default_pom.parent().context("Missing Maven module path")?;
        let file = candidate.is_file() || (!candidate.is_dir() && entry.ends_with(".xml"));
        paths.push((module, if file { entry } else { format!("{}/pom.xml", entry.trim_end_matches('/')) }));
    }
    Ok(paths)
}

fn maven_modules(root: &Path, config: &Path, source: &str) -> anyhow::Result<Vec<String>> {
    let document = maven_document(source)?;
    Ok(maven_module_entries(root, config, document.root_element())?.into_iter().map(|(_, path)| path).collect())
}

fn edit_maven_modules(
    root: &Path, config: &Path, source: &str, change: ProjectMembershipChange<'_>,
) -> anyhow::Result<String> {
    use anyhow::{Context, ensure};
    let parent = config.parent().context("Missing Maven project directory")?;
    let member = change.member();
    let text = source.trim_start_matches('\u{feff}');
    let document = maven_document(text)?;
    let project = document.root_element();
    let mut after = text.to_owned();
    match change {
        ProjectMembershipChange::Add { project_source, .. } => {
            ensure!(maven_aggregator(project), "Adding modules requires a POM with pom packaging");
            ensure!(member.ends_with(".xml"), "Choose a saved Maven POM");
            ensure!(Path::new(member) != config, "A Maven project cannot include itself");
            let visited = check_project_build_members(root, &root.join(member), project_source, maven_modules)?;
            ensure!(!visited.contains(&root.join(config)), "This module would create a Maven reactor cycle");
            let path = manifest_relative_member(parent, member);
            let path = if path == "pom.xml" { "." } else { path.strip_suffix("/pom.xml").unwrap_or(&path) };
            ensure!(path.trim() == path && !path.contains(concat!("$", "{")) && !path.chars().any(char::is_control),
                "Choose a literal Maven module path");

            let mut groups = maven_children(project, "modules");
            let group = groups.next();
            ensure!(groups.next().is_none(), "Review multiple Maven modules sections in the POM");
            let container = group.unwrap_or(project);
            let range = container.range();
            let tag = &text[range.clone()];
            let qualified = tag[1..].split(|ch: char| ch.is_whitespace() || matches!(ch, '/' | '>'))
                .next().context("Missing Maven XML element name")?;
            let prefix = qualified.split_once(':').map_or(String::new(), |(prefix, _)| format!("{prefix}:"));
            let newline = if text.contains("\r\n") { "\r\n" } else { "\n" };
            let path = escape_xml_path(path);
            let entry = format!("<{prefix}module>{path}</{prefix}module>");
            let entry = if group.is_some() { format!("  {entry}") }
                else { format!("  <{prefix}modules>{newline}    {entry}{newline}  </{prefix}modules>") };
            if tag.ends_with("/>") {
                after.replace_range(range.end - 2..range.end, &format!(">{newline}{entry}{newline}</{qualified}>"));
            } else {
                let close = range.start + tag.rfind("</").context("Missing Maven XML closing tag")?;
                let line_start = text[..close].rfind('\n').map_or(0, |index| index + 1);
                if text[line_start..close].trim().is_empty() {
                    let indent = &text[line_start..close];
                    let entry = entry.split(newline).map(|line| format!("{indent}{line}")).collect::<Vec<_>>().join(newline);
                    after.insert_str(line_start, &format!("{entry}{newline}"));
                } else {
                    after.insert_str(close, &format!("{newline}{entry}{newline}"));
                }
            }
        }
        ProjectMembershipChange::Remove { .. } => {
            let entries = maven_module_entries(root, &root.join(config), project)?;
            let mut matches = entries.into_iter().filter(|(_, path)| {
                project_member_path(parent, path).is_ok_and(|path| path == member)
            });
            let (node, _) = matches.next().context("This POM does not list the module")?;
            ensure!(matches.next().is_none(), "This POM lists the module more than once");
            after.replace_range(whole_xml_line(text, node.range()), "");
        }
    }
    Ok(format!("{}{after}", &source[..source.len() - text.len()]))
}

fn maven_project_command(root: &Path, config: &Path, source: &str, operation: ProjectBuildOperation)
    -> anyhow::Result<ManifestCommand>
{
    use anyhow::Context;
    check_project_build_members(root, config, source, maven_modules)?;
    let cwd = config.parent().context("Missing Maven project directory")?;
    let pom = config.to_str().context("The Maven project path is not UTF-8")?;
    let mut argv = ["mvn", "--batch-mode", "-Dstyle.color=never", "--file", pom].map(str::to_owned).to_vec();
    let phases: &[&str] = match operation {
        ProjectBuildOperation::Build => &["compile"],
        ProjectBuildOperation::Rebuild => &["clean", "compile"],
        ProjectBuildOperation::Clean => &["clean"],
    };
    argv.extend(phases.iter().map(|phase| (*phase).to_owned()));
    Ok((cwd.to_owned(), argv).into())
}

fn maven_build_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    static ANSI: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"\x1b\[[0-?]*[ -/]*[@-~]").unwrap()
    });
    static ROW: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^\[(ERROR|WARNING|WARN)\]\s+(.+?\.java):\[(\d+),(\d+)\]\s+(.+)$").unwrap()
    });
    let mut rows = std::collections::BTreeSet::new();
    for line in output.lines() {
        let line = ANSI.replace_all(line, "");
        let Some(record) = ROW.captures(&line) else { continue };
        let (Ok(line), Ok(column)) = (record[3].parse(), record[4].parse()) else { continue };
        rows.insert(BuildDiagnostic {
            path: record[2].into(), line, column, column_unit: BuildColumnUnit::Utf16WithTabStops,
            severity: if &record[1] == "ERROR" { "error" } else { "warning" }.into(),
            code: String::new(), message: record[5].into(),
        });
        if rows.len() == 512 { break; }
    }
    rows.into_iter().collect()
}

fn is_gradle_settings(name: &str) -> bool {
    matches!(name, "settings.gradle" | "settings.gradle.kts")
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum GradleToken<'a> {
    Word(&'a str),
    Literal(&'a str),
    Symbol(char),
    Line,
    Opaque,
}

// Tokenize only what can identify a literal top-level include call. Skip
// comments and quoted text before recognizing a name or a scope separator.
fn gradle_settings_tokens(mut text: &str) -> Vec<GradleToken<'_>> {
    let mut tokens = Vec::new();
    while let Some(first) = text.chars().next() {
        if let Some(comment) = text.strip_prefix("//") {
            text = comment.find('\n').map_or("", |end| &comment[end..]);
        } else if let Some(comment) = text.strip_prefix("/*") {
            let mut remaining = comment;
            let mut depth = 1;
            while depth != 0 && !remaining.is_empty() {
                let open = remaining.find("/*");
                let close = remaining.find("*/");
                match (open, close) {
                    (Some(open), Some(close)) if open < close => {
                        depth += 1;
                        remaining = &remaining[open + 2..];
                    }
                    (_, Some(close)) => {
                        depth -= 1;
                        remaining = &remaining[close + 2..];
                    }
                    _ => remaining = "",
                }
            }
            if text[..text.len() - remaining.len()].contains('\n') { tokens.push(GradleToken::Line); }
            text = remaining;
        } else if let Some(rest) = text.strip_prefix("$/") {
            text = rest.find("/$").map_or("", |end| &rest[end + 2..]);
            tokens.push(GradleToken::Opaque);
        } else if first == '/' && tokens.last().is_some_and(|token| {
            matches!(token, GradleToken::Symbol('=' | '~' | '(' | ',') | GradleToken::Word("return"))
        }) {
            let rest = &text[1..];
            let mut escaped = false;
            let end = rest.char_indices().find_map(|(at, ch)| {
                if escaped { escaped = false; return None; }
                escaped = ch == '\\';
                (ch == '/').then_some(at)
            });
            text = end.map_or("", |end| &rest[end + 1..]);
            tokens.push(GradleToken::Opaque);
        } else if matches!(first, '"' | '\'') {
            let triple = if first == '"' { "\"\"\"" } else { "'''" };
            if let Some(rest) = text.strip_prefix(triple) {
                text = rest.find(triple).map_or("", |end| &rest[end + triple.len()..]);
                tokens.push(GradleToken::Opaque);
                continue;
            }
            let mut escaped = false;
            let rest = &text[1..];
            let end = rest.char_indices().find_map(|(at, ch)| {
                if escaped { escaped = false; return None; }
                escaped = ch == '\\';
                (ch == first).then_some(at)
            });
            let Some(end) = end else { break };
            let value = &rest[..end];
            tokens.push(if value.contains(['\\', '$', '\n', '\r']) { GradleToken::Opaque }
                else { GradleToken::Literal(value) });
            text = &rest[end + 1..];
        } else if first.is_alphabetic() || first == '_' {
            let end = text.find(|ch: char| !ch.is_alphanumeric() && ch != '_').unwrap_or(text.len());
            tokens.push(GradleToken::Word(&text[..end]));
            text = &text[end..];
        } else {
            if first == '\n' {
                tokens.push(GradleToken::Line);
            } else if !first.is_whitespace() {
                tokens.push(GradleToken::Symbol(first));
            }
            text = &text[first.len_utf8()..];
        }
    }
    tokens
}

fn gradle_include_arguments(tokens: &[GradleToken<'_>]) -> Option<Vec<String>> {
    use GradleToken::{Line, Literal, Symbol};
    let mut tokens = tokens.iter().copied();
    let first = tokens.next()?;
    let parenthesized = first == Symbol('(');
    let mut next = if parenthesized { tokens.find(|token| *token != Line) } else { Some(first) };
    let mut paths = Vec::new();
    loop {
        match next {
            Some(Literal(path)) => {
                let path = path.strip_prefix(':').unwrap_or(path);
                if path.split(':').any(|part| part.trim() != part || matches!(part, "" | "." | "..")
                    || part.contains(['/', '\\']) || part.chars().any(char::is_control)) {
                    return None;
                }
                paths.push(path.replace(':', "/"));
            }
            Some(Symbol(')')) if parenthesized => return Some(paths),
            _ => return None,
        }
        let delimiter = if parenthesized { tokens.find(|token| *token != Line) } else { tokens.next() };
        match delimiter {
            Some(Symbol(',')) => next = tokens.find(|token| *token != Line),
            Some(Symbol(')')) if parenthesized => return Some(paths),
            Some(Line | Symbol(';')) | None if !parenthesized => return Some(paths),
            _ => return None,
        }
    }
}

fn gradle_project_members(_: &Path, settings: &Path, source: &str) -> anyhow::Result<Vec<String>> {
    use anyhow::Context;
    use GradleToken::{Line, Symbol, Word};
    let directory = settings.parent().context("Missing Gradle project directory")?;
    let tokens = gradle_settings_tokens(source.trim_start_matches('\u{feff}'));
    // A computed or remapped path is resolved only by the explicit Gradle run.
    // Guessing a default script here could open a different project.
    if tokens.iter().any(|token| matches!(token, Word("projectDir" | "buildFileName"))) {
        return Ok(Vec::new());
    }
    let mut depth = 0usize;
    let mut statement_start = true;
    let mut paths = std::collections::BTreeSet::new();
    for (index, token) in tokens.iter().enumerate() {
        if depth == 0 && statement_start && *token == Word("include")
            && let Some(includes) = gradle_include_arguments(&tokens[index + 1..])
        {
            paths.extend(includes);
            anyhow::ensure!(paths.len() <= 512, "Too many Gradle subprojects");
        }
        match token {
            Symbol('(' | '{' | '[') => depth += 1,
            Symbol(')' | '}' | ']') => depth = depth.saturating_sub(1),
            _ => {}
        }
        statement_start = matches!(token, Line | Symbol(';'));
    }
    let mut members = Vec::new();
    for path in paths {
        for script in ["build.gradle", "build.gradle.kts"] {
            let entry = format!("{path}/{script}");
            if directory.join(&entry).is_file() {
                members.push(entry);
                break;
            }
        }
    }
    Ok(members)
}

fn gradle_project_command(config: &Path, operation: ProjectBuildOperation) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let directory = config.parent().context("Missing Gradle project directory")?;
    let alternate = if config.ends_with("settings.gradle") { "settings.gradle.kts" } else { "settings.gradle" };
    anyhow::ensure!(!directory.join(alternate).exists(),
        "Both Gradle settings dialects exist in this folder; Gradle could select a different file");
    let wrapper = directory.join(if cfg!(windows) { "gradlew.bat" } else { "gradlew" });
    let runner = match std::fs::symlink_metadata(&wrapper) {
        Ok(metadata) => {
            anyhow::ensure!(metadata.is_file() && wrapper.canonicalize()? == wrapper,
                "The Gradle wrapper must be an ordinary workspace file");
            wrapper.to_str().context("The Gradle wrapper path is not UTF-8")?.to_owned()
        }
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => "gradle".into(),
        Err(error) => return Err(error.into()),
    };
    let path = directory.to_str().context("The Gradle project path is not UTF-8")?;
    let mut argv = vec![runner, "--project-dir".into(), path.into(), "--console=plain".into()];
    match operation {
        ProjectBuildOperation::Build => argv.push("build".into()),
        ProjectBuildOperation::Clean => argv.push("clean".into()),
        ProjectBuildOperation::Rebuild => argv.extend(["--rerun-tasks".into(), "build".into()]),
    }
    Ok((directory.to_owned(), argv).into())
}

fn gradle_build_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    static JAVAC: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^(.+?\.java):(\d+): (error|warning): (.+)$").unwrap()
    });
    let mut rows = std::collections::BTreeSet::new();
    for (header, caret) in output.lines().zip(output.lines().skip(2)) {
        let Some(record) = JAVAC.captures(header) else { continue };
        let indent = &header[..header.len() - header.trim_start_matches([' ', '\t']).len()];
        // The compiler header supplies the line. Only a caret beneath the
        // printed source supplies the position to attach to that line.
        let Some(prefix) = caret.strip_prefix(indent).and_then(|line| line.strip_suffix('^'))
            .filter(|prefix| prefix.chars().all(|ch| matches!(ch, ' ' | '\t'))) else { continue };
        let offset = prefix.chars().fold(0usize, |offset, ch| {
            if ch == '\t' { (offset + 8) & !7 } else { offset + 1 }
        });
        let (Ok(line), Ok(column)) = (record[2].parse(), u32::try_from(offset + 1)) else { continue };
        if line == 0 { continue; }
        rows.insert(BuildDiagnostic {
            path: record[1].trim_start().into(), line, column, column_unit: BuildColumnUnit::Utf16WithTabStops,
            severity: record[3].into(), code: String::new(), message: record[4].into(),
        });
        if rows.len() >= 512 { break; }
    }
    rows.into_iter().collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn maven_project_build_reads_reactor_and_guards_nested_poms() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let selected = Path::new("pom.xml");
        let source = r#"<project xmlns="http://maven.apache.org/POM/4.0.0">
            <modules><module>with spaces</module><module>tools/custom.xml</module></modules>
        </project>"#;
        let child = root.join("with spaces/pom.xml");
        for (file, text) in [(root.join(selected), source), (child.clone(), "<project/>"),
            (root.join("tools/custom.xml"), "<project/>")] {
            std::fs::create_dir_all(file.parent().unwrap()).unwrap();
            std::fs::write(file, text).unwrap();
        }
        assert!(!has_project_members(Path::new("build.gradle")));
        let reading = project_membership(&root, selected).unwrap();
        assert_eq!(reading.members, ["tools/custom.xml", "with spaces/pom.xml"]);
        let plan = project_members_build(&root, selected, &reading.manifest_hash, None).unwrap();
        assert_eq!(plan.cwd, root);
        assert_eq!(plan.argv, ["mvn", "--batch-mode", "-Dstyle.color=never", "--file",
            root.join(selected).to_str().unwrap(), "compile"]);
        assert!(reading.can_rebuild && reading.can_clean);
        let command = |operation| project_members_build_operation(&root, selected, &reading.manifest_hash, None, operation);
        for (operation, phases) in [
            (ProjectBuildOperation::Clean, &["clean"][..]),
            (ProjectBuildOperation::Rebuild, &["clean", "compile"][..]),
        ] {
            let action = command(operation).unwrap();
            assert_eq!(action.cwd, root);
            assert_eq!(action.argv[..5], plan.argv[..5]);
            assert_eq!(&action.argv[5..], phases);
        }
        let standalone = Path::new("with spaces/pom.xml");
        let reading = project_membership(&root, standalone).unwrap();
        assert!(reading.members.is_empty() && reading.can_build && !reading.can_edit_members);
        assert!(project_members_build(&root, standalone, &reading.manifest_hash, None).is_ok());
        std::fs::write(&child, "<project><modules><module>../../outside</module></modules></project>").unwrap();
        for operation in [ProjectBuildOperation::Build, ProjectBuildOperation::Clean, ProjectBuildOperation::Rebuild] {
            assert!(command(operation).is_err());
        }
        std::fs::write(root.join(selected), format!("{source}\n")).unwrap();
        for operation in [ProjectBuildOperation::Build, ProjectBuildOperation::Clean, ProjectBuildOperation::Rebuild] {
            assert!(command(operation).is_err());
        }
    }

    #[test]
    fn gradle_projects_reads_literal_settings_and_binds_the_selected_root() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let settings = Path::new("workspace/settings.gradle.kts");
        for (dir, script) in [
            ("app", "build.gradle.kts"), ("libs/core", "build.gradle"), ("ignored", "build.gradle"),
        ] {
            let folder = root.join("workspace").join(dir);
            std::fs::create_dir_all(&folder).unwrap();
            std::fs::write(folder.join(script), "").unwrap();
        }
        let source = concat!(
            "rootProject.name = \"fixture\"\n",
            "/* include(\":ignored\") */\n",
            "val notes = \"\"\"\ninclude(\":ignored\")\n\"\"\"\n",
            "if (false) { include(\":ignored\") }\n",
            "include(\n  \":app\", // use the local project\n  \":libs:core\",\n  \":empty\",\n)\n",
        );
        std::fs::write(root.join(settings), source).unwrap();
        let reading = project_membership(&root, settings).unwrap();
        assert_eq!(reading.members, ["workspace/app/build.gradle.kts", "workspace/libs/core/build.gradle"]);
        let directory = root.join("workspace");
        for (operation, args) in [
            (ProjectBuildOperation::Build, &["build"][..]),
            (ProjectBuildOperation::Clean, &["clean"][..]),
            (ProjectBuildOperation::Rebuild, &["--rerun-tasks", "build"][..]),
        ] {
            let plan = project_members_build_operation(&root, settings, &reading.manifest_hash, None, operation).unwrap();
            assert_eq!(plan.cwd, directory);
            assert_eq!(plan.argv[..4], ["gradle", "--project-dir", directory.to_str().unwrap(), "--console=plain"]);
            assert_eq!(&plan.argv[4..], args);
        }
        let alternate = Path::new("workspace/settings.gradle");
        std::fs::write(root.join(alternate), "include ':app', ':libs:core'\n").unwrap();
        assert_eq!(project_membership(&root, alternate).unwrap().members, reading.members);
        assert!(project_members_build(&root, settings, &reading.manifest_hash, None).is_err());
        std::fs::remove_file(root.join(alternate)).unwrap();

        let wrapper = directory.join(if cfg!(windows) { "gradlew.bat" } else { "gradlew" });
        std::fs::write(&wrapper, "").unwrap();
        let plan = project_members_build(&root, settings, &reading.manifest_hash, None).unwrap();
        assert_eq!(plan.argv[0], wrapper.to_str().unwrap());
        std::fs::write(root.join(settings), "include(\":app\")\nproject(\":app\").projectDir = file(\"ignored\")\n").unwrap();
        assert!(project_members_build(&root, settings, &reading.manifest_hash, None).is_err());
        let remapped = project_membership(&root, settings).unwrap();
        assert!(remapped.members.is_empty() && remapped.can_build);
    }

    #[test]
    fn gradle_javac_diagnostics_keep_exact_caret_columns() {
        let text = concat!(
            "/work/source/Bad.java:7: error: cannot find symbol\n",
            "    missing();\n",
            "    ^\n",
            "  /work/source/Bad.java:7: error: cannot find symbol\n",
            "      missing();\n",
            "      ^\n",
            "/work/source/Bad.java:9: warning: incomplete report\n",
        );
        let reports = project_build_diagnostics(Path::new("settings.gradle"), text).unwrap();
        assert_eq!(reports.len(), 1);
        let diagnostic = &reports[0];
        assert_eq!((&*diagnostic.path, diagnostic.line, diagnostic.column), ("/work/source/Bad.java", 7, 5));
        assert_eq!(diagnostic.column_unit, BuildColumnUnit::Utf16WithTabStops);
    }

    #[test]
    fn maven_membership_edit_preserves_xml_and_refuses_reactor_cycles() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let manifest = Path::new("reactor/pom.xml");
        let member = "tools & library/pom-build.xml";
        for directory in ["reactor", "tools & library", "keep"] {
            std::fs::create_dir(root.join(directory)).unwrap();
        }
        let source = concat!(
            "\u{feff}<m:project xmlns:m=\"http://maven.apache.org/POM/4.0.0\">\r\n",
            "  <m:packaging>pom</m:packaging>\r\n",
            "  <m:modules>\r\n",
            "    <!-- keep this note -->\r\n",
            "    <m:module>../keep</m:module>\r\n",
            "  </m:modules>\r\n",
            "  <m:profiles><m:profile><m:modules><m:module>profile</m:module></m:modules></m:profile></m:profiles>\r\n",
            "</m:project>\r\n",
        );
        std::fs::write(root.join(manifest), source).unwrap();
        std::fs::write(root.join("keep/pom.xml"), "<project/>").unwrap();
        std::fs::write(root.join(member), "<project><modules><module>../reactor</module></modules></project>").unwrap();
        let reading = project_membership(root, manifest).unwrap();
        assert!(reading.can_edit_members);
        assert_eq!(reading.members, ["keep/pom.xml"]);
        assert!(project_membership_edit(root, manifest, &reading.manifest_hash, member, ProjectMemberOperation::Add)
            .unwrap_err().to_string().contains("reactor cycle"));
        std::fs::write(root.join(member), "<project/>").unwrap();
        let (before, added) = project_membership_edit(root, manifest, &reading.manifest_hash, member,
            ProjectMemberOperation::Add).unwrap();
        assert_eq!(before, source);
        assert_eq!(added, source.replace("  </m:modules>\r\n", concat!(
            "    <m:module>../tools &amp; library/pom-build.xml</m:module>\r\n",
            "  </m:modules>\r\n",
        )));
        assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
        std::fs::write(root.join(manifest), &added).unwrap();
        assert!(project_membership_edit(root, manifest, &reading.manifest_hash, member, ProjectMemberOperation::Remove).is_err());
        let updated = project_membership(root, manifest).unwrap();
        assert_eq!(updated.members, ["keep/pom.xml", member]);
        std::fs::remove_file(root.join(member)).unwrap();
        let (_, removed) = project_membership_edit(root, manifest, &updated.manifest_hash, member,
            ProjectMemberOperation::Remove).unwrap();
        assert_eq!(removed, source);
        for ordinary in ["<project><packaging>pom</packaging></project>",
            "<project><packaging>pom</packaging><modules/></project>"] {
            std::fs::write(root.join(manifest), ordinary).unwrap();
            std::fs::write(root.join(member), "<project/>").unwrap();
            let saved = project_membership(root, manifest).unwrap();
            let (_, planned) = project_membership_edit(root, manifest, &saved.manifest_hash, member,
                ProjectMemberOperation::Add).unwrap();
            let entries = maven_modules(root, &root.join(manifest), &planned).unwrap();
            assert_eq!(entries, ["../tools & library/pom-build.xml"]);
        }
    }

    #[test]
    fn maven_project_build_parses_positioned_diagnostics_and_collapses_summaries() {
        let error = "[ERROR] /workspace/with spaces/App.java:[2,47] cannot find symbol";
        let output = format!("\x1b[31m{error}\x1b[0m\r\n{error}\n[WARNING] Src.java:[5,1] obsolete\n[ERROR]   symbol: method missing()");
        let rows = project_build_diagnostics(Path::new("pom.xml"), &output).unwrap();
        assert_eq!(rows.len(), 2);
        assert_eq!((&*rows[0].path, rows[0].line, rows[0].column, &*rows[0].message),
            ("/workspace/with spaces/App.java", 2, 47, "cannot find symbol"));
        assert_eq!(rows[0].column_unit, BuildColumnUnit::Utf16WithTabStops);
        assert_eq!(rows[1].severity, "warning");
    }
}
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/java.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-plugins/src/languages/java.rs"><storycode:paste select="#f-ce848aea8da3-PLUGIN"/></storycode:file>

</storycode:doc>
