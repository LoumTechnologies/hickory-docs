<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/dart.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-8808bc8642f5"></a>
## `crates/hick-plugins/src/languages/dart.rs`

<a id="f-8808bc8642f5-PLUGIN"></a>
### `PLUGIN`

Projects Test reads the selected pubspec without launching a tool. A Flutter
SDK dependency or Flutter-specific configuration selects Flutter’s runner.
Other packages use Dart’s runner. Both receive the directory containing the
selected pubspec so their native discovery uses that package.

<storycode:copy id="f-8808bc8642f5-PLUGIN">
use super::lsp;
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "dart",
    languages: &["dart"],
    interfaces: &[
        Interface::Project {
            markers: &["pubspec.yaml"],
        },
        Interface::ProjectMembers {
            extensions: &[],
            matches_name: |name| name == "pubspec.yaml",
            read: |_, _, source| {
                dart_test_tool(source)?;
                Ok(Vec::new())
            },
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |_| false,
                configurations: |_, _| Ok(Vec::new()),
                command: None,
                rebuild: None,
                clean: None,
                additional_commands: &[AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Test,
                    configurations: None,
                    available: |_| true,
                    command: |_, manifest, source, _| dart_package_test(manifest, source),
                }],
                diagnostics: |_| Vec::new(),
                source_extensions: &[],
            }),
            edit: None,
        },
        Interface::Syntax {
            file_names: &[],
            extensions: &[("dart", "dart", crate::routing::Highlight::Editor)],
        },
        Interface::Lsp {
            candidates: lsp::C_DART,
            project_dirs: &[],
            installer: None,
        },
    ],
};

fn dart_test_tool(source: &str) -> anyhow::Result<&'static str> {
    let saved: serde_yaml::Value = serde_yaml::from_str(source.trim_start_matches('\u{feff}'))?;
    anyhow::ensure!(saved.is_mapping(), "The pubspec must be a YAML mapping");
    let flutter_sdk = ["dependencies", "dev_dependencies", "dependency_overrides"].into_iter()
        .filter_map(|group| saved[group].as_mapping())
        .flat_map(|entries| entries.values())
        .any(|dependency| dependency["sdk"].as_str() == Some("flutter"));
    Ok(if flutter_sdk || saved.get("flutter").is_some() || saved["environment"].get("flutter").is_some() {
        "flutter"
    } else {
        "dart"
    })
}

fn dart_package_test(manifest: &Path, source: &str) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let directory = manifest.parent().context("Missing Dart package directory")?;
    let tool = dart_test_tool(source)?;
    Ok((directory.to_owned(), vec![tool.to_owned(), "test".into()]).into())
}

#[cfg(test)]
#[test]
fn dart_project_test_selects_the_runner_from_the_saved_pubspec() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let manifest = Path::new("packages/app/pubspec.yaml");
    let path = root.join(manifest);
    std::fs::create_dir_all(path.parent().unwrap()).unwrap();
    for (source, tool) in [
        ("name: pure\ndev_dependencies: {test: any}", "dart"),
        ("name: mobile\ndev_dependencies: {flutter_test: {sdk: flutter}}", "flutter"),
        ("name: mobile\nflutter: {uses-material-design: true}", "flutter"),
        ("name: mobile\nenvironment: {flutter: '>=3.0.0'}", "flutter"),
        ("name: pure\n# flutter: {uses-material-design: true}", "dart"),
    ] {
        std::fs::write(&path, source).unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_test && !reading.can_build);
        let plan = project_members_build_operation(&root, manifest, &reading.manifest_hash, None, ProjectBuildOperation::Test).unwrap();
        assert_eq!(plan.cwd, path.parent().unwrap());
        assert_eq!(plan.argv, [tool, "test"]);
        std::fs::write(&path, format!("{source}\n")).unwrap();
        assert!(project_members_build_operation(&root, manifest, &reading.manifest_hash, None, ProjectBuildOperation::Test).is_err());
    }
    std::fs::write(&path, "- invalid pubspec").unwrap();
    assert!(project_membership(&root, manifest).is_err());
}
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/dart.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-plugins/src/languages/dart.rs"><storycode:paste select="#f-8808bc8642f5-PLUGIN"/></storycode:file>

</storycode:doc>
