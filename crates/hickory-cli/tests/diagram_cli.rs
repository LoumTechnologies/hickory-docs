//! `hick diagram`: the deterministic, AI-free way a diagram gets authored.
//!
//! Protects docs/guarantees/authoring/a-diagram-the-code-can-regenerate.md.

use std::path::Path;
use std::process::Command;

fn hick() -> Command {
    Command::new(env!("CARGO_BIN_EXE_hick"))
}

/// A two-directory fixture with one cross-directory call.
fn fixture(dir: &Path) {
    std::fs::create_dir_all(dir.join("app")).unwrap();
    std::fs::create_dir_all(dir.join("lib")).unwrap();
    std::fs::write(dir.join("lib/util.py"), "def load():\n    pass\n").unwrap();
    std::fs::write(dir.join("app/main.py"), "load()\n").unwrap();
}

#[test]
fn emits_a_scene_topology_with_no_layout() {
    let dir = tempfile::tempdir().unwrap();
    fixture(dir.path());
    let out = hick().arg("diagram").arg(dir.path()).output().unwrap();
    assert!(
        out.status.success(),
        "{}",
        String::from_utf8_lossy(&out.stderr)
    );
    let stdout = String::from_utf8(out.stdout).unwrap();
    // Nodes and the cross-directory edge; NEVER a layout — positions are the
    // person's half, and a generator that writes them destroys arrangements.
    assert!(stdout.contains("\"app\""), "{stdout}");
    assert!(stdout.contains("\"lib\""), "{stdout}");
    assert!(stdout.contains("\"edges\""), "{stdout}");
    assert!(!stdout.contains("layout"), "{stdout}");
}

#[test]
fn mermaid_output_is_the_same_downgrade_the_weave_uses() {
    let dir = tempfile::tempdir().unwrap();
    fixture(dir.path());
    let out = hick()
        .arg("diagram")
        .arg(dir.path())
        .arg("--format")
        .arg("mermaid")
        .output()
        .unwrap();
    assert!(out.status.success());
    let stdout = String::from_utf8(out.stdout).unwrap();
    assert!(stdout.starts_with("flowchart TD"), "{stdout}");
    assert!(stdout.contains("app --> lib"), "{stdout}");
}

#[test]
fn refresh_rewrites_the_fragment_and_leaves_the_layout_alone() {
    let dir = tempfile::tempdir().unwrap();
    fixture(dir.path());
    let doc = dir.path().join("arch.md");
    std::fs::write(
        &doc,
        "<hick:doc xmlns:hick=\"http://www.hickorydocs.com/1.0\" weave=\"arch.md\">\n\
         <hick:copy id=\"arch-topology\">{\"nodes\":[],\"edges\":[]}</hick:copy>\n\n\
         <hick:diagram renderer=\"graph\">\n\
         {\n  \"topology\": <hick:paste select=\"#arch-topology\" />,\n  \"layout\": {\"app\": {\"x\": 7, \"y\": 9}}\n}\n\
         </hick:diagram>\n\
         </hick:doc>\n",
    )
    .unwrap();

    let out = hick()
        .arg("diagram")
        .arg(dir.path())
        .arg("--refresh")
        .arg(&doc)
        .output()
        .unwrap();
    assert!(
        out.status.success(),
        "{}",
        String::from_utf8_lossy(&out.stderr)
    );

    let rewritten = std::fs::read_to_string(&doc).unwrap();
    // The fragment now holds the real topology…
    assert!(rewritten.contains(r#""id":"app""#), "{rewritten}");
    // …and the person's layout was not touched.
    assert!(
        rewritten.contains(r#""app": {"x": 7, "y": 9}"#),
        "{rewritten}"
    );

    // The refreshed document weaves: the derived diagram draws the new
    // nodes into its SVG.
    let weave = hick().arg("weave").arg(&doc).output().unwrap();
    assert!(
        weave.status.success(),
        "{}",
        String::from_utf8_lossy(&weave.stderr)
    );
    let woven = std::fs::read_to_string(dir.path().join("arch.md")).unwrap();
    assert!(woven.contains("![diagram](diagram-"), "{woven}");
    let name = woven
        .split("![diagram](")
        .nth(1)
        .and_then(|rest| rest.split(')').next())
        .expect("an image reference");
    let svg = std::fs::read_to_string(dir.path().join(name)).expect("the SVG exists");
    assert!(
        svg.contains(">app</text>") && svg.contains(">lib</text>"),
        "{svg}"
    );
}

#[test]
fn a_folder_with_nothing_to_draw_says_so_and_fails() {
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(dir.path().join("notes.txt"), "not source\n").unwrap();
    let out = hick().arg("diagram").arg(dir.path()).output().unwrap();
    assert!(!out.status.success());
    let stderr = String::from_utf8(out.stderr).unwrap();
    assert!(stderr.contains("nothing to draw"), "{stderr}");
}

// Guarantee: .hickory-source/guarantees/authoring/a-diagram-the-code-can-regenerate/contract.md
#[cfg(unix)]
#[test]
fn code_model_topology_requires_explicit_approval() {
    use serde_json::json;
    use std::os::unix::fs::PermissionsExt;

    let project = tempfile::tempdir().unwrap();
    let tools = tempfile::tempdir().unwrap();
    let provider = tools.path().join("hick-model-topology-test");
    std::fs::write(
        &provider,
        "#!/bin/sh\nread -r query\nexec /bin/cat \"$1/model.json\"\n",
    )
    .unwrap();
    std::fs::set_permissions(&provider, std::fs::Permissions::from_mode(0o755)).unwrap();
    let path = std::env::join_paths(std::iter::once(tools.path().to_path_buf()).chain(
        std::env::split_paths(&std::env::var_os("PATH").unwrap_or_default()),
    ))
    .unwrap();
    let doc = project.path().join("architecture.md");
    let source = r##"<h:doc xmlns:h="http://www.hickorydocs.com/1.0">
<h:copy id="approved">{"nodes":["app","data","lib"],"edges":[["app","lib"],["lib","data"]]}</h:copy>
<h:diagram renderer="code-model" verify-topology="#approved">
function codeModelQuery() { return { language: "topology-test", query: "{ scene }" }; }
function buildDiagram({ scene }) {
    return { topology: scene.implementation.graph, layout: scene.layout };
}
</h:diagram>
</h:doc>
"##;
    std::fs::write(&doc, source).unwrap();
    let check = |code| {
        let out = hick()
            .args(["test"])
            .arg(&doc)
            .env("HICKORY_EXECUTOR", "local")
            .env("PATH", &path)
            .output()
            .unwrap();
        let stderr = String::from_utf8(out.stderr).unwrap();
        assert_eq!(out.status.code(), Some(code), "{stderr}");
        stderr
    };
    let model = project.path().join("model.json");
    let set_response = |response| std::fs::write(&model, format!("{response}\n")).unwrap();
    let set_graph = |nodes: &[&str], edges: &[[&str; 2]], implementation_version| {
        set_response(json!({
            "data": {"scene": {
                "implementation": {
                    "version": implementation_version,
                    "graph": {
                        "nodes": nodes.iter().map(|id| json!({"id": id, "label": format!("{id} {implementation_version}"), "fill": "blue"})).collect::<Vec<_>>(),
                        "edges": edges.iter().map(|[from, to]| json!({"from": from, "to": to, "style": "dashed"})).collect::<Vec<_>>()
                    }
                },
                "layout": {"app": {"x": implementation_version, "y": 0}}
            }}
        }));
    };

    set_graph(
        &["app", "data", "lib"],
        &[["app", "lib"], ["lib", "data"]],
        1,
    );
    check(0);
    set_graph(
        &["lib", "data", "app"],
        &[["lib", "data"], ["app", "lib"]],
        2,
    );
    check(0);

    set_graph(
        &["app", "data", "lib"],
        &[["app", "lib"], ["lib", "data"], ["data", "app"]],
        2,
    );
    let report = check(3);
    assert!(
        report.contains(r#"Added relationship "data" -> "app""#),
        "{report}"
    );
    assert_eq!(std::fs::read_to_string(&doc).unwrap(), source);
    let candidate = report
        .lines()
        .map(str::trim)
        .find(|line| line.starts_with(r#"{"nodes":"#))
        .unwrap();
    let edited = source.replace(
        r#"{"nodes":["app","data","lib"],"edges":[["app","lib"],["lib","data"]]}"#,
        candidate,
    );
    std::fs::write(&doc, edited).unwrap();
    check(0);

    std::fs::write(&doc, source).unwrap();
    set_graph(&["app", "data", "lib"], &[["app", "lib"]], 1);
    let report = check(3);
    assert!(
        report.contains(r#"Removed relationship "lib" -> "data""#),
        "{report}"
    );
    set_graph(&["app", "lib", "extra"], &[["app", "lib"]], 1);
    let report = check(3);
    assert!(report.contains(r#"Added node "extra""#), "{report}");
    assert!(report.contains(r#"Removed node "data""#), "{report}");

    std::fs::write(
        &doc,
        source.replace(
            r##"verify-topology="#approved""##,
            r##"verify-topology="#missing""##,
        ),
    )
    .unwrap();
    let report = check(2);
    assert!(
        report.contains("No usable approved diagram topology at #missing"),
        "{report}"
    );

    std::fs::write(&doc, source).unwrap();
    set_response(json!({"errors": [{"message": "compiler unavailable"}]}));
    let report = check(2);
    assert!(report.contains("compiler unavailable"), "{report}");
    set_response(json!({"data": null}));
    let report = check(2);
    assert!(report.contains("no query data"), "{report}");

    // A live diagram without an approval opts out of headless analysis.
    std::fs::write(
        &doc,
        source.replace(r##" verify-topology="#approved""##, ""),
    )
    .unwrap();
    check(0);
}
