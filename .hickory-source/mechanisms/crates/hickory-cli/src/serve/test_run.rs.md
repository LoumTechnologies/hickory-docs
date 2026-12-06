<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/serve/test_run.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-c99ee9641f1f"></a>
## `crates/hickory-cli/src/serve/test_run.rs`

Related contracts: [A Command The App Runs On Your Behalf Is Watched In A Terminal](../../../../../guarantees/execution/a-command-the-app-runs-is-watched-in-a-terminal/contract.md), [A Test Runs From The Line It Is Written On](../../../../../guarantees/execution/a-test-runs-from-the-line-it-is-written-on/contract.md).

<a id="f-c99ee9641f1f-RunBody"></a>
### `RunBody`

Run one test, from the line it is written on.
The editor draws a run mark beside every test it can name — `#[test]`,
`it("…")`, `def test_…`, `[Fact]`, `func TestX` — and a click arrives
here as the file, the test's name and its language. What runs is that
ecosystem's own test command, in the nearest directory that owns the file
(the closest `Cargo.toml`, `package.json`, `pyproject.toml`, `.csproj` or
`go.mod`), as a **terminal session** named after the test: the output is
the test runner's own, in a terminal a person can read and scroll, and
the session says when it has finished or failed the way every other
session in the dock does.
A terminal, not a summary, for the reason the build is watched rather
than reported: a failing test says why in its own words, and "1 failed"
throws all of that away. Nothing here is recorded, verified or woven —
the transcript is the record; the terminal is the run happening.
The command comes from the manifest the walk finds. It is normalized as a
launch profile and uses the same terminal runner as optional manual profiles.

<storycode:copy id="f-c99ee9641f1f-RunBody">
//! Run one test, from the line it is written on.
//!
//! The editor draws a run mark beside every test it can name — `#[test]`,
//! `it("…")`, `def test_…`, `[Fact]`, `func TestX` — and a click arrives
//! here as the file, the test's name and its language. What runs is that
//! ecosystem's own test command, in the nearest directory that owns the file
//! (the closest `Cargo.toml`, `package.json`, `pyproject.toml`, `.csproj` or
//! `go.mod`), as a **terminal session** named after the test: the output is
//! the test runner's own, in a terminal a person can read and scroll, and
//! the session says when it has finished or failed the way every other
//! session in the dock does.
//!
//! A terminal, not a summary, for the reason the build is watched rather
//! than reported: a failing test says why in its own words, and "1 failed"
//! throws all of that away. The transcript records the process outcome.
//! Selected Go runs bind the compiled case to its saved declaration before
//! opening the terminal.
//!
//! The command comes from the manifest the walk finds. It is normalized as a
//! launch profile and uses the same terminal runner as optional manual profiles.

use std::path::Path;
#[cfg(test)]
use std::path::PathBuf;

use axum::Json;
use axum::extract::State;
use serde::Deserialize;
use serde_json::{Value, json};
use sha2::{Digest, Sha256};

use super::LocalState;
use super::api::{ApiError, ApiResult};

#[derive(Deserialize)]
pub struct RunBody {
    /// The file, relative to the open folder.
    pub path: String,
    /// The test's name as written — `fn name`, `it("name")`, `def test_x`.
    /// Empty means the provider's containing scope (file, crate, package or project).
    #[serde(default)]
    pub name: String,
    /// The language id the editor routed the file to.
    pub language: String,
    /// Optional current-buffer fingerprint; checked against saved bytes before admission.
    pub expected_source_hash: Option<String>,
    /// Optional source contributors captured by the compiler-backed candidate scan.
    #[serde(default)]
    pub expected_sources: std::collections::BTreeMap<String, String>,
}
</storycode:copy>
<a id="f-c99ee9641f1f-use_declaration"></a>
### `use_declaration`

<storycode:copy id="f-c99ee9641f1f-use_declaration">
pub use hick_plugins::testing::{TestCommand, test_command};
</storycode:copy>
<a id="f-c99ee9641f1f-run"></a>
### `run`

Keep the original workspace lease through planning and re-read every captured contributor before admission. The JavaScript provider additionally checks its exact file bytes and physical package in the managed process before native bodies load. Background editor changes do not renew a captured Run request. Terminal exit remains a process outcome, never an inferred collected verdict.

`POST /api/tests/run` — run one test (or a file's tests) in a terminal
session named after it. Answers the session, the way `POST /api/terminals`
does, so the client can show it.

<storycode:copy id="f-c99ee9641f1f-run">
/// `POST /api/tests/run` — run one test (or a file's tests) in a terminal
/// session named after it. Answers the session, the way `POST /api/terminals`
/// does, so the client can show it.
pub async fn run(
    State(state): State<LocalState>,
    Json(body): Json<RunBody>,
) -> ApiResult<Json<Value>> {
    let root_lease=state.resource_root.check(state.index.root()).map_err(ApiError::conflict)?;
    let root = state
        .index
        .root()
        .canonicalize()
        .map_err(|_| ApiError::unprocessable("Workspace is unavailable"))?;
    if body.path.is_empty()
        || Path::new(&body.path).is_absolute()
        || body.path.split('/').any(|p| p == "..")
    {
        return Err(ApiError::bad_request(format!(
            "{:?} is not a path inside the open folder",
            body.path
        )));
    }
    let file = root.join(&body.path);
    if !file.is_file() {
        return Err(ApiError::not_found(format!(
            "No saved test file at {}. Save or regenerate it before running.",
            body.path
        )));
    }
    let real_file = file
        .canonicalize()
        .map_err(|_| ApiError::unprocessable("Test source is unavailable"))?;
    if !real_file.starts_with(&root) {
        return Err(ApiError::unprocessable(
            "Test source resolves outside the open folder",
        ));
    }
    let source = std::fs::read(&real_file)
        .map_err(|_| ApiError::unprocessable("Test source is unreadable"))?;
    let source_hash = format!("{:x}", Sha256::digest(&source));
    if let Some(expected) = &body.expected_source_hash {
        if expected.len() != 64 || !expected.bytes().all(|byte| byte.is_ascii_hexdigit()) {
            return Err(ApiError::bad_request(
                "A SHA-256 source fingerprint is required",
            ));
        }
        if !source_hash.eq_ignore_ascii_case(expected) {
            return Err(ApiError::conflict(format!(
                "Saved test code {} differs from the requested source. Save source changes or regenerate constructed code, then refresh candidates and retry.",
                body.path
            )));
        }
    }
    let checked_sources = super::source_tests::check_saved_sources(&root, &body.expected_sources)?;
    let language = hick_plugins::routing::language_id(&body.language).unwrap_or(&body.language);
    let (command, scratch) = if language == "go" && !body.name.trim().is_empty() {
        let (command, scratch) = prepare_go_gutter_run(&root, &real_file, body.name.trim(), &source_hash).await?;
        (command, Some(scratch))
    } else {
        (test_command(&root, &file, &body.name, &body.language).map_err(ApiError::unprocessable)?, None)
    };
    let cwd = command
        .cwd
        .strip_prefix(&root)
        .map_err(|e| ApiError::unprocessable(e.to_string()))?
        .to_string_lossy()
        .replace('\\', "/");
    let profile = crate::launch_profiles::command_profile(
        format!("test:{}:{}", body.path, body.name),
        command.title,
        command.argv,
        if cwd.is_empty() { ".".into() } else { cwd },
        "test gutter",
    );
    if state.resource_root.check(state.index.root()).map_err(ApiError::conflict)?!=root_lease{return Err(ApiError::conflict("Original workspace changed before source-test admission; no process was started."));}
    let current=std::fs::read(&real_file).map_err(|_|ApiError::conflict("Selected test source disappeared before admission."))?;
    if format!("{:x}",Sha256::digest(&current))!=source_hash{return Err(ApiError::conflict("Selected test source changed while preparing its native runner; refresh before running."));}
    if super::source_tests::check_saved_sources(&root,&body.expected_sources)?!=checked_sources{return Err(ApiError::conflict("Source-test contributors changed before admission; refresh before running."));}
    let summary = super::launch_profiles::open_run(
        &state,
        &profile,
        &root,
        &root,
        scratch,
        Some(profile.definition.name.clone()),
    )
    .map_err(|e| ApiError::unprocessable(format!("{e:#}")))?;
    let mut reply = json!(summary);
    reply["source_hash"] = json!(source_hash);
    reply["source_checked_at_admission"] = json!(body.expected_source_hash.is_some());
    reply["source_frozen"] = json!(false);
    reply["checked_sources"] = json!(checked_sources);
    Ok(Json(reply))
}

/// A Go package can expose a test of the same name from its internal and
/// external test packages. Compile first and verify the one runnable symbol
/// against the selected saved file before opening the terminal.
async fn prepare_go_gutter_run(
    root: &Path, source: &Path, name: &str, hash: &str,
) -> ApiResult<(TestCommand, tempfile::TempDir)> {
    use hick_plugins::testing::TestDebugPreparation;
    let plan = hick_plugins::testing::test_debug_command(root, source, name, "go")
        .map_err(ApiError::unprocessable)?;
    let Some(TestDebugPreparation::GoPackage { manifest, name }) = plan.preparation else {
        return Err(ApiError::unprocessable("No Go package preparation for this test"));
    };
    let drafts = Default::default();
    let before = super::test_debug::saved_test_manifest(root, &manifest, &drafts)?;
    let scratch = tempfile::tempdir().map_err(|error| ApiError::internal(error.to_string()))?;
    let program = crate::test_debug_sessions::prepare_go_test_binary(
        &plan.cwd, source, &manifest, &name, hash, scratch.path(), false, &mut |_| {},
    ).await.map_err(|error| ApiError::unprocessable(format!("{error:#}")))?;
    if super::test_debug::saved_test_manifest(root, &manifest, &drafts)? != before {
        return Err(ApiError::conflict("Go test manifest changed during preparation. Refresh and retry."));
    }
    let executable = program.to_str().ok_or_else(|| ApiError::unprocessable("Go test binary path must be UTF-8"))?;
    let command = TestCommand {
        title: format!("test: {name}"),
        cwd: plan.cwd,
        argv: vec![executable.into(), "-test.v".into(), "-test.count=1".into(),
            "-test.run".into(), format!("^{}$", regex::escape(&name))],
    };
    Ok((command, scratch))
}

</storycode:copy>
<a id="f-c99ee9641f1f-tests"></a>
### `tests`

<storycode:copy id="f-c99ee9641f1f-tests">
#[cfg(test)]
mod tests {
    use super::*;

    #[tokio::test]
    #[ignore = "requires Go on PATH"]
    async fn live_go_gutter_run_refuses_same_named_internal_and_external_tests() {
        let directory = tempfile::tempdir().unwrap();
        let root = directory.path().canonicalize().unwrap();
        std::fs::write(root.join("go.mod"), "module example.org/selected\n\ngo 1.22\n").unwrap();
        let path = root.join("selected_test.go");
        let source = "package selected\nimport \"testing\"\nfunc TestSelected(t *testing.T) { t.Fatal(\"CHOSEN_BODY\") }\n";
        std::fs::write(&path, source).unwrap();
        let other = root.join("other_test.go");
        std::fs::write(&other, "package selected_test\nimport \"testing\"\nfunc TestSelected(t *testing.T) { t.Fatal(\"OTHER_BODY\") }\n").unwrap();
        let hash = super::super::source_tests::digest(source.as_bytes());
        let refused = prepare_go_gutter_run(&root, &path, "TestSelected", &hash).await.unwrap_err();
        assert!(refused.detail().contains("unambiguous test"), "{}", refused.detail());

        std::fs::remove_file(other).unwrap();
        let (command, _scratch) = prepare_go_gutter_run(&root, &path, "TestSelected", &hash).await.unwrap();
        let result = tokio::process::Command::new(&command.argv[0]).args(&command.argv[1..])
            .current_dir(command.cwd).output().await.unwrap();
        assert_eq!(result.status.code(), Some(1));
        assert!(String::from_utf8_lossy(&result.stdout).contains("CHOSEN_BODY"), "{result:?}");
    }

    fn project() -> (tempfile::TempDir, PathBuf) {
        let dir = tempfile::tempdir().unwrap();
        let root = dir.path().canonicalize().unwrap();
        std::fs::create_dir_all(root.join("crates/a/src")).unwrap();
        std::fs::write(
            root.join("crates/a/Cargo.toml"),
            "[package]\nname = \"a\"\n",
        )
        .unwrap();
        std::fs::write(root.join("crates/a/src/lib.rs"), "").unwrap();
        std::fs::create_dir_all(root.join("web/src")).unwrap();
        std::fs::write(
            root.join("web/package.json"),
            "{\"devDependencies\":{\"vitest\":\"3\"}}",
        )
        .unwrap();
        std::fs::write(root.join("web/src/a.test.ts"), "").unwrap();
        std::fs::write(root.join("pyproject.toml"), "[project]\n").unwrap();
        std::fs::create_dir_all(root.join("tests")).unwrap();
        std::fs::write(root.join("tests/test_x.py"), "").unwrap();
        (dir, root)
    }

    #[test]
    fn jsx_and_tsx_aliases_retain_the_focused_test_filter() {
        let (_dir, root) = project();
        for language in ["jsx", "tsx"] {
            let command =
                test_command(&root, &root.join("web/src/a.test.ts"), "focused", language).unwrap();
            let spec:Value=serde_json::from_str(command.argv.last().unwrap()).unwrap();assert_eq!(command.argv[0],"node");assert_eq!(spec["provider"],"vitest");assert_eq!(spec["file"],json!(root.join("web/src/a.test.ts").canonicalize().unwrap()));assert_eq!(spec["pattern"],"focused");
        }
    }

    #[test]
    fn a_rust_test_runs_in_its_own_crate() {
        let (_dir, root) = project();
        let cmd = test_command(&root, &root.join("crates/a/src/lib.rs"), "adds", "rust").unwrap();
        assert_eq!(cmd.cwd, root.join("crates/a"));
        assert_eq!(cmd.argv, vec!["cargo", "test", "adds"]);
        assert_eq!(cmd.title, "test: adds");
    }

    #[test]
    fn a_vitest_test_is_named_to_its_runner() {
        let (_dir, root) = project();
        let cmd = test_command(
            &root,
            &root.join("web/src/a.test.ts"),
            "renders",
            "typescript",
        )
        .unwrap();
        assert_eq!(cmd.cwd, root.join("web"));
        let spec:Value=serde_json::from_str(cmd.argv.last().unwrap()).unwrap();assert_eq!(spec["mode"],"source");assert_eq!(spec["provider"],"vitest");assert_eq!(spec["file"],json!(root.join("web/src/a.test.ts").canonicalize().unwrap()));assert_eq!(spec["pattern"],"renders");assert_eq!(spec["source_hash"],format!("{:x}",Sha256::digest(b"")));
        let spaces=test_command(&root,&root.join("web/src/a.test.ts"),"   ","typescript").unwrap();let spaces:Value=serde_json::from_str(spaces.argv.last().unwrap()).unwrap();assert_eq!(spaces["pattern"],"   ","A whitespace name filter must not silently become containing scope");
        let all=test_command(&root,&root.join("web/src/a.test.ts"),"","typescript").unwrap();let all:Value=serde_json::from_str(all.argv.last().unwrap()).unwrap();assert!(all["pattern"].is_null());
        std::fs::write(root.join("web/package.json"),r#"{"devDependencies":{"vitest":"3.2.7","jest":"29.7.0"}}"#).unwrap();assert!(test_command(&root,&root.join("web/src/a.test.ts"),"renders","typescript").unwrap_err().contains("unambiguous"));
    }

    #[test]
    fn a_python_test_is_addressed_by_file_and_name() {
        let (_dir, root) = project();
        let cmd = test_command(&root, &root.join("tests/test_x.py"), "test_it", "python").unwrap();
        assert_eq!(cmd.cwd, root);
        assert_eq!(
            cmd.argv,
            vec!["python3", "-m", "pytest", "tests/test_x.py::test_it"]
        );
        // The whole file, when no test is named.
        let all = test_command(&root, &root.join("tests/test_x.py"), "", "python").unwrap();
        assert_eq!(all.argv.last().unwrap(), "tests/test_x.py");
        assert_eq!(all.title, "test: tests/test_x.py");
    }

    #[test]
    fn a_file_with_no_manifest_above_it_is_refused_by_name() {
        let (_dir, root) = project();
        std::fs::write(root.join("stray.rs"), "").unwrap();
        let err = test_command(&root, &root.join("stray.rs"), "x", "rust").unwrap_err();
        assert!(err.contains("Cargo.toml"), "{err}");
        let err = test_command(&root, &root.join("stray.rs"), "x", "haskell").unwrap_err();
        assert!(err.contains("does not know"), "{err}");
    }
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/serve/test_run.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/serve/test_run.rs"><storycode:paste select="#f-c99ee9641f1f-RunBody"/><storycode:paste select="#f-c99ee9641f1f-use_declaration"/><storycode:paste select="#f-c99ee9641f1f-run"/><storycode:paste select="#f-c99ee9641f1f-tests"/></storycode:file>

</storycode:doc>
