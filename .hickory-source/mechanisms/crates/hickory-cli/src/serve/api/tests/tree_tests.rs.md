<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/serve/api/tests/tree_tests.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-c98e0438f96c"></a>
## `crates/hickory-cli/src/serve/api/tests/tree_tests.rs`

<a id="f-c98e0438f96c-a_documents_weave_target_is_one_of_its_outputs"></a>
### `a_documents_weave_target_is_one_of_its_outputs`

<storycode:copy id="f-c98e0438f96c-a_documents_weave_target_is_one_of_its_outputs">
use super::*;

#[test]
fn a_link_can_open_an_exact_hidden_instruction_without_listing_private_paths() {
    let dir = tempfile::tempdir().unwrap();
    let root = dir.path();
    std::fs::create_dir(root.join(".instructions")).unwrap();
    std::fs::create_dir(root.join(".git")).unwrap();
    let path = ".instructions/just.md";
    std::fs::write(root.join(path), "# Local instructions").unwrap();
    std::fs::write(root.join(".git/config"), "[core]").unwrap();
    let index = crate::serve::store::DocIndex::scan(root).unwrap();
    let (tree, _) = file_tree(root, &index);
    assert!(tree.iter().all(|file| file.name != ".instructions"));
    let entry = workspace_file_entry(&index, path).unwrap();
    assert_eq!(entry.path, path);
    let file = index.absolute(&entry.doc_id.unwrap()).unwrap();
    assert_eq!(std::fs::read_to_string(file).unwrap(), "# Local instructions");
    for invalid in [".git/config", "../just.md", ".instructions", ".instructions/missing.md"] {
        assert!(workspace_file_entry(&index, invalid).is_err(), "{invalid}");
    }
    #[cfg(unix)]
    {
        std::os::unix::fs::symlink(root.join(path), root.join("alias.md")).unwrap();
        assert!(workspace_file_entry(&index, "alias.md").is_err());
    }
}

#[test]
fn file_tree_lists_hidden_project_manifests_but_not_other_dotfiles() {
    let root = tempfile::tempdir().unwrap();
    let nested = root.path().join("package");
    std::fs::create_dir(&nested).unwrap();
    std::fs::write(nested.join(".busted"), "").unwrap();
    std::fs::write(nested.join(".env"), "private").unwrap();
    let index = crate::serve::store::DocIndex::scan(root.path()).unwrap();
    let (tree, truncated) = file_tree(root.path(), &index);
    assert!(!truncated);
    let package = tree.iter().find(|node| node.path == "package").unwrap();
    let children = package.children.as_ref().unwrap();
    assert!(children.iter().any(|node| node.path == "package/.busted" && node.project_members));
    assert!(!children.iter().any(|node| node.path == "package/.env"));
}

#[test]
fn build_columns_use_utf16_only_for_valid_saved_positions() {
    use hick_plugins::BuildColumnUnit::{UnicodeScalar, UnicodeScalarWithoutTabs, Utf16, Utf8Byte};
    let source = "first\r\n😀x\r\n".as_bytes();
    assert_eq!(build_utf16_column(source, 2, 2, Utf16), None);
    assert_eq!(build_utf16_column(source, 2, 3, Utf16), Some(3));
    assert_eq!(build_utf16_column(source, 2, 4, Utf16), Some(4));
    assert_eq!(build_utf16_column(source, 2, 5, Utf16), None);
    let source_with_length = "a😀\r\nb\n".as_bytes();
    assert_eq!(build_end_for_utf16_length(source_with_length, 1, 2, 4), Some((2, 1)));
    assert_eq!(build_end_for_utf16_length(source_with_length, 1, 2, 5), Some((2, 2)));
    assert_eq!(build_end_for_utf16_length(source_with_length, 1, 2, 8), None);
    assert_eq!(build_utf16_column(source, 2, 2, UnicodeScalar), Some(3));
    assert_eq!(build_utf16_column(source, 2, 2, UnicodeScalarWithoutTabs), Some(3));
    assert_eq!(build_utf16_column(b"indent\ttarget", 1, 9, UnicodeScalarWithoutTabs), None);
    assert_eq!(build_utf16_column(source, 2, 3, UnicodeScalar), Some(4));
    assert_eq!(build_utf16_column(source, 2, 4, UnicodeScalar), None);
    assert_eq!(build_utf16_column(source, 2, 5, Utf8Byte), Some(3));
    assert_eq!(build_utf16_column(source, 2, 6, Utf8Byte), Some(4));
    assert_eq!(build_utf16_column(source, 2, 3, Utf8Byte), None);
    assert_eq!(build_utf16_column(source, 2, 7, Utf8Byte), None);
    assert_eq!(build_utf16_column(source, 4, 1, Utf8Byte), None);
    assert_eq!(build_utf16_column(source, 0, 1, UnicodeScalar), None);
    use hick_plugins::BuildColumnUnit::Utf16WithTabStops;
    let java = "class A {\n\tvoid failure() { String emoji = \"😀\"; missing(); }\n}".as_bytes();
    assert_eq!(build_utf16_column(java, 2, 47, Utf16WithTabStops), Some(40));
    assert_eq!(build_utf16_column(java, 2, 2, Utf16WithTabStops), None);
    let second_tab = "😀\tz".as_bytes();
    assert_eq!(build_utf16_column(second_tab, 1, 9, Utf16WithTabStops), Some(4));
    assert_eq!(build_utf16_column(second_tab, 1, 2, Utf16WithTabStops), None);
    use hick_plugins::BuildColumnUnit::AsciiLine;
    assert_eq!(build_utf16_column(b"ascii\r\n", 1, 5, AsciiLine), Some(5));
    assert_eq!(build_utf16_column(b"ascii", 1, 7, AsciiLine), None);
    assert_eq!(build_utf16_column(b"indent\ttarget", 1, 3, AsciiLine), None);
    assert_eq!(build_utf16_column("before😀target".as_bytes(), 1, 3, AsciiLine), None);
}

#[test]
fn build_diagnostics_follow_current_authored_lines_and_keep_generated_proof() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let generated = "<?php\necho ;\n";
    let authored = format!("<demo:doc xmlns:demo=\"http://www.hickorydocs.com/1.0\">\n<demo:file path=\"app.php\">\n{generated}</demo:file>\n</demo:doc>\n");
    std::fs::write(root.join("app.php"), generated).unwrap();
    std::fs::write(root.join("Words.md"), &authored).unwrap();
    let snapshot = build_source_snapshot(&root, &["php"]);
    let diagnostic = hick_plugins::BuildDiagnostic {
        path: "app.php".into(), line: 2, column: 4, column_unit: hick_plugins::BuildColumnUnit::Utf8Byte,
        end: Some(hick_plugins::BuildDiagnosticEnd::Position { line: 2, column: 6 }),
        severity: "error".into(), code: "Parse error".into(), message: "Invalid PHP".into(),
    };
    let report = || build_diagnostic_rows(&root, Some(&snapshot), vec![diagnostic.clone()]);
    let mapped = report();
    assert_eq!(mapped[0]["path"], "Words.md");
    assert_eq!(mapped[0]["line"], 4);
    assert_eq!(mapped[0]["column"], 1);
    assert_eq!(mapped[0]["source_hash"], snapshot["Words.md"].hash);
    assert_eq!(mapped[0]["generated_location"]["path"], "app.php");
    assert_eq!(mapped[0]["generated_location"]["column"], 4);
    assert_eq!(mapped[0]["generated_location"]["end"], json!({"line": 2, "column": 6}));
    assert!(mapped[0].get("end").is_none());

    std::fs::write(root.join("Words.md"), format!("# edit\n{authored}")).unwrap();
    let direct = report();
    assert_eq!(direct[0]["path"], "app.php");
    assert_eq!(direct[0]["source_hash"], snapshot["app.php"].hash);
    assert!(direct[0].get("generated_location").is_none());
    assert_eq!(direct[0]["end"], json!({"line": 2, "column": 6}));
    let invalid = hick_plugins::BuildDiagnostic {
        end: Some(hick_plugins::BuildDiagnosticEnd::Position { line: 2, column: 60 }), ..diagnostic.clone()
    };
    let invalid = build_diagnostic_rows(&root, Some(&snapshot), vec![invalid]);
    assert!(invalid[0].get("end").is_none());
    let with_length = hick_plugins::BuildDiagnostic {
        end: Some(hick_plugins::BuildDiagnosticEnd::Utf16Length(4)), ..diagnostic.clone()
    };
    let with_length = build_diagnostic_rows(&root, Some(&snapshot), vec![with_length]);
    assert_eq!(with_length[0]["end"], json!({"line": 3, "column": 1}));

    std::fs::write(root.join("app.php"), "<?php\necho 1;\n").unwrap();
    let stale = report();
    assert!(stale[0]["source_hash"].is_null());
    assert!(stale[0].get("end").is_none());
}

#[test]
fn project_output_replacement_cannot_overlap_compilation() {
    let mut store = BuildSources::default();
    let workspace = "workspace";
    store.remember(BuildRun {
        terminal: "build".into(), manifest: "A.csproj".into(), workspace_id: workspace.into(),
        operation: ProjectBuildOperation::Build, manifest_hash: String::new(), test_configuration: None, sources: Some(Arc::new(HashMap::new())),
    });
    assert!(store.operation_conflicts(workspace, ProjectBuildOperation::Clean, |id| id == "build"));
    assert!(!store.operation_conflicts(workspace, ProjectBuildOperation::Build, |_| true));
    assert!(!store.operation_conflicts("other", ProjectBuildOperation::Clean, |_| true));
    store.remember(BuildRun {
        terminal: "clean".into(), manifest: "B.csproj".into(), workspace_id: workspace.into(),
        operation: ProjectBuildOperation::Clean, manifest_hash: String::new(), test_configuration: None, sources: None,
    });
    assert!(store.operation_conflicts(workspace, ProjectBuildOperation::Build, |id| id == "clean"));
    assert!(!store.operation_conflicts(workspace, ProjectBuildOperation::Build, |_| false));
    assert!(store.find(&BuildDiagnosticQuery {
        terminal: "clean".into(), manifest: "B.csproj".into(), workspace_id: workspace.into(),
    }).is_none());
    assert!(store.operation_conflicts(workspace, ProjectBuildOperation::Rebuild, |id| id == "build"));
    let rebuild = BuildDiagnosticQuery {
        terminal: "rebuild".into(), manifest: "pom.xml".into(), workspace_id: workspace.into(),
    };
    store.remember(BuildRun {
        terminal: rebuild.terminal.clone(), manifest: rebuild.manifest.clone(),
        workspace_id: rebuild.workspace_id.clone(), operation: ProjectBuildOperation::Rebuild, manifest_hash: String::new(), test_configuration: None,
        sources: Some(Arc::new(HashMap::new())),
    });
    assert!(store.operation_conflicts(workspace, ProjectBuildOperation::Build, |id| id == "rebuild"));
    assert!(store.find(&rebuild).unwrap().sources.is_some());
}

#[test]
fn build_reports_require_the_recorded_terminal_manifest_and_workspace() {
    let mut store = BuildSources::default();
    let mut query = BuildDiagnosticQuery {
        terminal: "registered".into(), manifest: "Build.slnx".into(), workspace_id: "workspace".into(),
    };
    store.remember(BuildRun {
        terminal: query.terminal.clone(), manifest: query.manifest.clone(),
        workspace_id: query.workspace_id.clone(), operation: ProjectBuildOperation::Build, manifest_hash: String::new(), test_configuration: None, sources: Some(Arc::new(HashMap::new())),
    });
    assert!(store.find(&query).unwrap().sources.is_some());
    for id in 0..8 {
        store.remember(BuildRun {
            terminal: format!("registered-{id}"), manifest: query.manifest.clone(),
            workspace_id: query.workspace_id.clone(), operation: ProjectBuildOperation::Build, manifest_hash: String::new(), test_configuration: None, sources: Some(Arc::new(HashMap::new())),
        });
    }
    assert!(store.find(&query).unwrap().sources.is_none());
    query.manifest = "Different.slnx".into();
    assert!(store.find(&query).is_none());
    query.manifest = "Build.slnx".into();
    query.workspace_id = "other".into();
    assert!(store.find(&query).is_none());
    query.workspace_id = "workspace".into();
    query.terminal = "unregistered".into();
    assert!(store.find(&query).is_none());
}

#[test]
fn project_test_receipt_matches_the_saved_manifest_and_workspace() {
    let mut store = BuildSources::default();
    for (terminal, workspace, manifest, manifest_hash, operation) in [
        ("first", "open", "app/Cargo.toml", "saved", ProjectBuildOperation::Test),
        ("latest", "open", "app/Cargo.toml", "saved", ProjectBuildOperation::Test),
        ("build", "open", "app/Cargo.toml", "saved", ProjectBuildOperation::Build),
        ("other-package", "open", "peer/Cargo.toml", "saved", ProjectBuildOperation::Test),
        ("other-workspace", "closed", "app/Cargo.toml", "saved", ProjectBuildOperation::Test),
    ] {
        store.remember(BuildRun {
            terminal: terminal.into(), workspace_id: workspace.into(), manifest: manifest.into(),
            manifest_hash: manifest_hash.into(), operation, sources: None,
            test_configuration: (terminal == "latest").then(|| hick_plugins::ProjectBuildConfiguration {
                configuration: "Release".into(), platform: "Workflow".into(), framework: None,
            }),
        });
    }
    let latest = store.latest_test("open", "app/Cargo.toml", "saved").unwrap();
    assert_eq!(latest.terminal, "latest");
    assert_eq!(latest.test_configuration.as_ref().unwrap().configuration, "Release");
    assert!(store.latest_test("open", "app/Cargo.toml", "updated").is_none());
    assert!(store.latest_test("open", "missing/Cargo.toml", "saved").is_none());
}

#[test]
fn a_documents_weave_target_is_one_of_its_outputs() {
    // An explicitly declared rendering is a generated output.
    let outputs = declared_outputs(
        "cards-source.md",
        r#"<hick:doc xmlns:hick="http://www.hickorydocs.com/1.0" weave="cards.md">"#,
    );
    assert_eq!(outputs, vec!["cards.md".to_string()]);
}

</storycode:copy>
<a id="f-c98e0438f96c-every_generated_file_block_is_an_output"></a>
### `every_generated_file_block_is_an_output`

<storycode:copy id="f-c98e0438f96c-every_generated_file_block_is_an_output">
#[test]
fn every_generated_file_block_is_an_output() {
    let outputs = declared_outputs(
        "app.md",
        r#"
            <hick:file path="src/main.rs">fn main() {}</hick:file>
            <hick:file path="Cargo.toml">[package]</hick:file>
            "#,
    );
    assert_eq!(
        outputs,
        vec!["src/main.rs".to_string(), "Cargo.toml".to_string()]
    );
}

</storycode:copy>
<a id="f-c98e0438f96c-outputs_are_relative_to_the_documents_own_directory"></a>
### `outputs_are_relative_to_the_documents_own_directory`

<storycode:copy id="f-c98e0438f96c-outputs_are_relative_to_the_documents_own_directory">
#[test]
fn outputs_are_relative_to_the_documents_own_directory() {
    // A tree key is root-relative, so a document three folders down that
    // says `path="main.rs"` must not claim the root's `main.rs`.
    let outputs = declared_outputs(
        "notes/deep/app.md",
        r#"<hick:doc weave="README.md"><hick:file path="src/main.rs"/>"#,
    );
    assert_eq!(
        outputs,
        vec![
            "notes/deep/README.md".to_string(),
            "notes/deep/src/main.rs".to_string(),
        ]
    );
}

</storycode:copy>
<a id="f-c98e0438f96c-a_dot_dot_in_a_path_is_resolved_rather_than_left_in_the_key"></a>
### `a_dot_dot_in_a_path_is_resolved_rather_than_left_in_the_key`

<storycode:copy id="f-c98e0438f96c-a_dot_dot_in_a_path_is_resolved_rather_than_left_in_the_key">
#[test]
fn a_dot_dot_in_a_path_is_resolved_rather_than_left_in_the_key() {
    // `notes/deep/../out.rs` would never match the tree's `notes/out.rs`.
    let outputs = declared_outputs("notes/deep/app.md", r#"<hick:file path="../out.rs"/>"#);
    assert_eq!(outputs, vec!["notes/out.rs".to_string()]);
}

</storycode:copy>
<a id="f-c98e0438f96c-a_path_built_from_a_variable_is_not_claimed"></a>
### `a_path_built_from_a_variable_is_not_claimed`

<storycode:copy id="f-c98e0438f96c-a_path_built_from_a_variable_is_not_claimed">
#[test]
fn a_path_built_from_a_variable_is_not_claimed() {
    // The honest boundary of reading declarations instead of weaving: an
    // interpolated path is left alone rather than recorded as the literal
    // `{{name}}.rs`, which would mark a file nobody has.
    // Markdown source is not a generated output; only explicit outputs
    // are claimed.
    assert_eq!(
        declared_outputs("app.md", r#"<hick:file path="{{name}}.rs"/>"#),
        Vec::<String>::new()
    );
}

</storycode:copy>
<a id="f-c98e0438f96c-a_volume_output_directory_claims_the_files_under_it"></a>
### `a_volume_output_directory_claims_the_files_under_it`

A volume's `output=` directory claims everything under it.
This is how a document says "a program wrote these and I do not know
their names". Before it was read, the app showed a generated API
layer as ordinary source you could edit — and the next run replaced
it — while marking the hand-written domain beside it as generated.

<storycode:copy id="f-c98e0438f96c-a_volume_output_directory_claims_the_files_under_it">
/// A volume's `output=` directory claims everything under it.
///
/// This is how a document says "a program wrote these and I do not know
/// their names". Before it was read, the app showed a generated API
/// layer as ordinary source you could edit — and the next run replaced
/// it — while marking the hand-written domain beside it as generated.
#[test]
fn a_volume_output_directory_claims_the_files_under_it() {
    let declared = declared_outputs(
        "30-api.md",
        r#"<hick:volume name="apiout" output="src/Api/Generated" />"#,
    );
    assert_eq!(declared, vec!["src/Api/Generated/".to_string()]);

    let generated = HashMap::from([
        ("src/Api/Generated/".to_string(), "d1".to_string()),
        ("src/Api/".to_string(), "d0".to_string()),
    ]).into();
    // Under the directory: generated, and by the NARROWEST volume that
    // claims it.
    assert_eq!(
        generated_by(&generated, "src/Api/Generated/Endpoints.g.cs").as_deref(),
        Some("d1")
    );
    assert_eq!(
        generated_by(&generated, "src/Api/Other.cs").as_deref(),
        Some("d0")
    );
    // A prefix match is on a path BOUNDARY, never on spelling.
    // `src/ApiOther/` is not under `src/Api/`, and
    // `src/Api/GeneratedThing.cs` is under `src/Api/` but NOT under
    // `src/Api/Generated/` — so the wider volume claims it and the
    // narrower one does not.
    assert_eq!(generated_by(&generated, "src/ApiOther/x.cs"), None);
    assert_eq!(
        generated_by(&generated, "src/Api/GeneratedThing.cs").as_deref(),
        Some("d0")
    );
}

</storycode:copy>
<a id="f-c98e0438f96c-markdown_source_and_weave_none_claim_no_rendered_output"></a>
### `markdown_source_and_weave_none_claim_no_rendered_output`

Markdown source generates nothing unless it declares an output.
`weave="none"` also claims no output: the keyword is not a path.

<storycode:copy id="f-c98e0438f96c-markdown_source_and_weave_none_claim_no_rendered_output">
/// Markdown source generates nothing unless it declares an output.
/// `weave="none"` also claims no output: the keyword is not a path.
#[test]
fn markdown_source_and_weave_none_claim_no_rendered_output() {
    assert_eq!(
        declared_outputs("notes.md", "# Just prose\n"),
        Vec::<String>::new()
    );
    assert!(
        declared_outputs(
            "gen.md",
            r#"<hick:doc xmlns:hick="http://www.hickorydocs.com/1.0" weave="none">"#
        )
        .is_empty()
    );
}

</storycode:copy>
<a id="f-c98e0438f96c-marking_skips_documents_and_directories"></a>
### `marking_skips_documents_and_directories`

<storycode:copy id="f-c98e0438f96c-marking_skips_documents_and_directories">
#[test]
fn marking_skips_documents_and_directories() {
    // A `.md` file is a document, never somebody else's output, and a
    // directory is not a file at all.
    let generated = GeneratedOutputs::from(HashMap::from([
        ("cards.md".to_string(), "d1".to_string()),
        ("src".to_string(), "d1".to_string()),
        ("other.md".to_string(), "d1".to_string()),
    ]));
    let mut tree = vec![
        TreeNode {
            language: None,
            name: "cards.md".into(),
            path: "cards.md".into(),
            dir: false,
            doc_id: None,
            generated_by: None,
            diverged: None,
            project_members: false,
            project_packages: false,
            project_profile: false,
            children: None,
        },
        TreeNode {
            language: None,
            name: "other.md".into(),
            path: "other.md".into(),
            dir: false,
            doc_id: Some("d2".into()),
            generated_by: None,
            diverged: None,
            project_members: false,
            project_packages: false,
            project_profile: false,
            children: None,
        },
        TreeNode {
            language: None,
            name: "src".into(),
            path: "src".into(),
            dir: true,
            doc_id: None,
            generated_by: None,
            diverged: None,
            project_members: false,
            project_packages: false,
            project_profile: false,
            children: Some(vec![TreeNode {
                language: None,
                name: "main.rs".into(),
                path: "src/main.rs".into(),
                dir: false,
                doc_id: None,
                generated_by: None,
                diverged: None,
                project_members: false,
                project_packages: false,
                project_profile: false,
                children: None,
            }]),
        },
    ];
    mark_generated(&mut tree, &generated);
    assert_eq!(tree[0].generated_by.as_deref(), Some("d1"));
    assert_eq!(tree[1].generated_by, None, "a document is not an output");
    assert_eq!(tree[2].generated_by, None, "a directory is not a file");
    let children = tree[2].children.as_ref().unwrap();
    assert_eq!(children[0].generated_by, None, "nothing claims src/main.rs");
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/serve/api/tests/tree_tests.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

## List routing facts without parsing file contents

A known extension remains classifiable even when its contents are unreadable or syntactically invalid. Conversely, recognizable Python text under an unknown extension is still unclassified. This focused tree witness checks the real serialized metadata and directory boundaries, so the background candidate model does not depend on parsing source before it can display or load it.

<storycode:copy id="workspace-tree-routing-facts-test">
#[test]
fn workspace_tree_routing_facts_do_not_wait_for_source_parsing() {
    let root = tempfile::tempdir().unwrap();
    std::fs::create_dir(root.path().join("src")).unwrap();
    std::fs::write(root.path().join("src/binary.py"), [0xff, 0xfe]).unwrap();
    std::fs::write(root.path().join("App.fsproj"), [0xff, 0xfe]).unwrap();
    std::fs::write(
        root.path().join("src/not-python.py"),
        "this is not valid python (".as_bytes(),
    )
    .unwrap();
    std::fs::write(
        root.path().join("unclassified.mystery"),
        "def actual_python():\n    pass\n",
    )
    .unwrap();
    let index = crate::serve::store::DocIndex::scan(root.path()).unwrap();
    let (tree, truncated) = file_tree(root.path(), &index);
    assert!(!truncated);
    let serialized = serde_json::to_value(tree).unwrap();
    let nodes = serialized.as_array().unwrap();
    let directory = nodes.iter().find(|node| node["path"] == "src").unwrap();
    assert!(directory.get("language").is_none());
    let manifest = nodes.iter().find(|node| node["path"] == "App.fsproj").unwrap();
    assert_eq!(manifest["project_profile"], true);
    assert!(directory.get("project_profile").is_none());
    for path in ["src/binary.py", "src/not-python.py"] {
        let node = directory["children"]
            .as_array()
            .unwrap()
            .iter()
            .find(|node| node["path"] == path)
            .unwrap();
        assert_eq!(node["language"], "python");
    }
    assert!(
        nodes
            .iter()
            .find(|node| node["path"] == "unclassified.mystery")
            .unwrap()
            .get("language")
            .is_none()
    );
}
</storycode:copy>

## Distinguish declarations from examples

The focused reader cases use a namespace alias and single quotes, then put deceptive output and ingestion tags inside fenced prose and raw entry text. Only the real declarations may affect the output map. A separate real ingestion tag must still release its volume directory claim. The existing incomplete-source cases retain their conservative behavior.

<storycode:copy id="parsed-output-declaration-boundaries">
#[test]
fn parsed_output_claims_follow_namespace_and_literal_boundaries() {
    let source = r#"<story:doc xmlns:story='http://www.hickorydocs.com/1.0' weave='rendered.md'>
<story:file path='src/main.rs'>fn main() {}</story:file>
<story:volume name='generated' output='api' />

```xml
<story:file path='example.rs'/>
<story:ingested/>
```

<story:entry path='raw.txt' kind='file'>
<story:file path='raw-example.rs'/>
<story:ingested/>
</story:entry>
</story:doc>"#;
    hick_lang::parse(source).unwrap();
    assert_eq!(
        declared_outputs("nested/source.md", source),
        vec!["nested/rendered.md", "nested/src/main.rs", "nested/api/"]
    );
}

#[test]
fn parsed_ingestion_releases_volume_claim_without_losing_files() {
    let source = r#"<x:doc xmlns:x='http://www.hickorydocs.com/1.0' weave='none'>
<x:volume name='generated' output='api'/>
<x:ingested/>
<x:file path='api/owned.rs'>owned</x:file>
</x:doc>"#;
    hick_lang::parse(source).unwrap();
    assert_eq!(declared_outputs("source.md", source), vec!["api/owned.rs"]);
}
</storycode:copy>

<storycode:file path="crates/hickory-cli/src/serve/api/tests/tree_tests.rs"><storycode:paste select="#f-c98e0438f96c-a_documents_weave_target_is_one_of_its_outputs"/><storycode:paste select="#f-c98e0438f96c-every_generated_file_block_is_an_output"/><storycode:paste select="#f-c98e0438f96c-outputs_are_relative_to_the_documents_own_directory"/><storycode:paste select="#f-c98e0438f96c-a_dot_dot_in_a_path_is_resolved_rather_than_left_in_the_key"/><storycode:paste select="#f-c98e0438f96c-a_path_built_from_a_variable_is_not_claimed"/><storycode:paste select="#f-c98e0438f96c-a_volume_output_directory_claims_the_files_under_it"/><storycode:paste select="#f-c98e0438f96c-markdown_source_and_weave_none_claim_no_rendered_output"/><storycode:paste select="#f-c98e0438f96c-marking_skips_documents_and_directories"/><storycode:paste select="#workspace-tree-routing-facts-test"/><storycode:paste select="#parsed-output-declaration-boundaries"/></storycode:file>

</storycode:doc>
