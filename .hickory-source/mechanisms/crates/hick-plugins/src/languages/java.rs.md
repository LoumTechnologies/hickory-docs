<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/java.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-ce848aea8da3"></a>
## `crates/hick-plugins/src/languages/java.rs`

<a id="f-ce848aea8da3-PLUGIN"></a>
### `PLUGIN`

The Maven Projects reading lists authored top-level reactor modules without
running Maven. The build validates the corresponding POMs recursively in the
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
            edit: None,
            extensions: &[],
            matches_name: |name| name == "pom.xml",
            read: maven_project_members,
            build: Some(ProjectMembershipBuild {
                requires_members: |_| true,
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

fn maven_modules(root: &Path, config: &Path, source: &str) -> anyhow::Result<Vec<String>> {
    use anyhow::Context;
    let document = roxmltree::Document::parse(source)?;
    let project = document.root_element();
    anyhow::ensure!(project.has_tag_name("project"), "Expected a Maven project element");
    let parent = config.parent().context("Missing Maven project directory")?.strip_prefix(root)?;
    let modules = project.children().filter(|node| node.has_tag_name("modules"))
        .flat_map(|node| node.children().filter(|child| child.has_tag_name("module")));
    let mut paths = Vec::new();
    for module in modules {
        anyhow::ensure!(paths.len() < 512, "Too many Maven modules");
        let entry = module.text().map(str::trim).filter(|text| !text.is_empty())
            .context("Expected a Maven module path")?.replace('\\', "/");
        let default_pom = root.join(project_member_path(parent, &format!("{entry}/pom.xml"))?);
        let candidate = default_pom.parent().context("Missing Maven module path")?;
        let file = candidate.is_file() || (!candidate.is_dir() && entry.ends_with(".xml"));
        paths.push(if file { entry } else { format!("{}/pom.xml", entry.trim_end_matches('/')) });
    }
    Ok(paths)
}

fn maven_project_members(root: &Path, config: &Path, source: &str) -> anyhow::Result<Vec<String>> {
    use anyhow::Context;
    let mut modules = maven_modules(root, config, source)?;
    if modules.is_empty() {
        modules.push(config.file_name().and_then(|name| name.to_str())
            .context("The Maven project name is not UTF-8")?.to_owned());
    }
    Ok(modules)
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
        assert_eq!(project_members(&root, Path::new("with spaces/pom.xml")).unwrap(), ["with spaces/pom.xml"]);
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
