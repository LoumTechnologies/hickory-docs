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

<storycode:copy id="f-ce848aea8da3-PLUGIN">
use super::{dap, dap_install, lsp, lsp_install};
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "java",
    languages: &["java"],
    interfaces: &[
        Interface::Project {
            markers: &["pom.xml", "build.gradle", "build.gradle.kts"],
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
