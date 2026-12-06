use super::lsp;
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "swift",
    languages: &["swift"],
    interfaces: &[
        Interface::Project {
            markers: &["Package.swift"],
        },
        Interface::ProjectMembers {
            extensions: &[],
            matches_name: |name| name == "Package.swift",
            read: |_, _, _| Ok(Vec::new()),
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |_| false,
                configurations: |_, _| Ok(Vec::new()),
                command: None,
                rebuild: None,
                clean: None,
                additional_commands: &[AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Test,
                    configurations: Some(|_, _| Ok(["Debug", "Release"].into_iter()
                        .map(|configuration| ProjectBuildConfiguration {
                            configuration: configuration.into(),
                            platform: "SwiftPM".into(),
                            framework: None,
                        }).collect())),
                    available: |_| true,
                    command: |_, manifest, _, selection| swift_package_test(manifest, selection),
                }],
                diagnostics: |_| Vec::new(),
                source_extensions: &[],
            }),
            edit: None,
        },
        Interface::Syntax {
            file_names: &[],
            extensions: &[("swift", "swift", crate::routing::Highlight::Editor)],
        },
        Interface::Lsp {
            candidates: lsp::C_SWIFT,
            project_dirs: &[],
            installer: None,
        },
    ],
};

fn swift_package_test(manifest: &Path, selection: Option<&ProjectBuildConfiguration>) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let directory = manifest.parent().context("Missing Swift package directory")?;
    let path = directory.to_str().context("The Swift package path must be UTF-8")?;
    let mut argv = ["swift", "test", "--package-path", path].map(str::to_owned).to_vec();
    if let Some(choice) = selection {
        argv.extend(["--configuration".into(), choice.configuration.to_ascii_lowercase()]);
    }
    Ok((directory.to_owned(), argv).into())
}

#[cfg(test)]
#[test]
fn swift_package_test_uses_the_selected_package_and_configuration() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let manifest = Path::new("a package/Package.swift");
    let path = root.join(manifest);
    std::fs::create_dir(path.parent().unwrap()).unwrap();
    std::fs::write(&path, "// swift-tools-version: 6.0\n").unwrap();
    let reading = project_membership(&root, manifest).unwrap();
    assert!(reading.can_test && !reading.can_build);
    let release = reading.test_configurations.as_ref().unwrap().iter().find(|choice| choice.configuration == "Release").unwrap();
    let test = |selection| project_members_build_operation(&root, manifest, &reading.manifest_hash,
        selection, ProjectBuildOperation::Test);
    let default = test(None).unwrap();
    assert_eq!(default.cwd, path.parent().unwrap());
    assert_eq!(default.argv, ["swift", "test", "--package-path", default.cwd.to_str().unwrap()]);
    assert_eq!(test(Some(release)).unwrap().argv[4..], ["--configuration", "release"]);
    let unoffered = ProjectBuildConfiguration { configuration: "Other".into(), ..release.clone() };
    assert!(test(Some(&unoffered)).is_err());
    std::fs::write(path, "// changed\n").unwrap();
    assert!(test(Some(release)).is_err());
}
