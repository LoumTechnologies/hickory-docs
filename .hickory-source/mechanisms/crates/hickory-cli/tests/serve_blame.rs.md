<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/tests/serve_blame.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-39e5027e9d27"></a>
## `crates/hickory-cli/tests/serve_blame.rs`

Related contracts: [Review threads preserve the questioned target](../../../../guarantees/authoring/review-threads-preserve-the-questioned-target/contract.md), [A viewer snapshot keeps recorded results historical](../../../../guarantees/embedding/a-viewer-snapshot-keeps-recorded-results-historical/contract.md), [Authorship display accepts non-Git providers](../../../../guarantees/lineage/authorship-display-accepts-non-git-providers/contract.md), [The Blame Column Is Optional And Honest](../../../../guarantees/lineage/the-blame-column-is-optional-and-honest/contract.md).

<a id="f-39e5027e9d27-Session"></a>
### `Session`

Who last touched each line, for the editor's blame column.
Protects docs/guarantees/lineage/the-blame-column-is-optional-and-honest.md
The column is off by default, so every one of these cases is really the
same question: does turning it on ever make things worse? It must not fail
a file open, and it must not claim an author it does not have.

<storycode:copy id="f-39e5027e9d27-Session">
//! Who last touched each line, for the editor's blame column.
//!
//! Protects docs/guarantees/lineage/the-blame-column-is-optional-and-honest.md
//!
//! The column is off by default, so every one of these cases is really the
//! same question: does turning it on ever make things worse? It must not fail
//! a file open, and it must not claim an author it does not have.

use std::process::Command;

use hickory_cli::ExecutorChoice;
use hickory_cli::serve::{ServeOptions, prepare};
use serde_json::Value;

struct Session {
    base: String,
    _dir: tempfile::TempDir,
}

</storycode:copy>
<a id="f-39e5027e9d27-opening_a_csharp_file_exposes_its_debuggable_language"></a>
### `opening_a_csharp_file_exposes_its_debuggable_language`

<storycode:copy id="f-39e5027e9d27-opening_a_csharp_file_exposes_its_debuggable_language">
#[tokio::test]
async fn opening_a_csharp_file_exposes_its_debuggable_language() {
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(dir.path().join("Program.cs"), "Console.WriteLine(7);\n").unwrap();
    let session = start(dir).await;
    let (status, file) = get(&session, "/api/file?path=Program.cs").await;
    assert_eq!(status, 200, "{file}");
    assert_eq!(file["language"], "csharp");
    assert_eq!(file["content"], "Console.WriteLine(7);\n");
}

</storycode:copy>
<a id="f-39e5027e9d27-git"></a>
### `git`

<storycode:copy id="f-39e5027e9d27-git">
fn git(dir: &std::path::Path, args: &[&str]) {
    let out = Command::new("git")
        .arg("-C")
        .arg(dir)
        .args(args)
        .output()
        .expect("git runs");
    assert!(
        out.status.success(),
        "git {args:?} failed: {}",
        String::from_utf8_lossy(&out.stderr)
    );
}

</storycode:copy>
<a id="f-39e5027e9d27-start"></a>
### `start`

<storycode:copy id="f-39e5027e9d27-start">
async fn start(dir: tempfile::TempDir) -> Session {
    let root = dir.path().canonicalize().unwrap();
    let prepared = prepare(ServeOptions {
        target: root.clone(),
        port: 0,
        params: Vec::new(),
        executor: ExecutorChoice::Local,
        key_store_path: None,
        ui_settings_path: None,
    })
    .await
    .expect("session prepares");
    let listener = tokio::net::TcpListener::bind("127.0.0.1:0").await.unwrap();
    let port = listener.local_addr().unwrap().port();
    tokio::spawn(async move {
        axum::serve(listener, prepared.router).await.unwrap();
    });
    Session {
        base: format!("http://127.0.0.1:{port}"),
        _dir: dir,
    }
}

</storycode:copy>
<a id="f-39e5027e9d27-get"></a>
### `get`

<storycode:copy id="f-39e5027e9d27-get">
async fn get(session: &Session, path: &str) -> (u16, Value) {
    let resp = reqwest::Client::new()
        .get(format!("{}{path}", session.base))
        .send()
        .await
        .unwrap();
    let status = resp.status().as_u16();
    let text = resp.text().await.unwrap_or_default();
    (status, serde_json::from_str(&text).unwrap_or(Value::Null))
}

</storycode:copy>
<a id="f-39e5027e9d27-committed_repo"></a>
### `committed_repo`

A repository with one commit touching `notes.txt`.

<storycode:copy id="f-39e5027e9d27-committed_repo">
/// A repository with one commit touching `notes.txt`.
fn committed_repo() -> tempfile::TempDir {
    let dir = tempfile::tempdir().unwrap();
    git(dir.path(), &["init", "-q"]);
    git(dir.path(), &["config", "user.name", "Ada Lovelace"]);
    git(dir.path(), &["config", "user.email", "ada@example.com"]);
    std::fs::write(dir.path().join("notes.txt"), "one\ntwo\nthree\n").unwrap();
    git(dir.path(), &["add", "notes.txt"]);
    git(dir.path(), &["commit", "-q", "-m", "First three lines"]);
    dir
}

</storycode:copy>
<a id="f-39e5027e9d27-every_line_gets_its_author_from_one_blame"></a>
### `every_line_gets_its_author_from_one_blame`

<storycode:copy id="f-39e5027e9d27-every_line_gets_its_author_from_one_blame">
#[tokio::test(flavor = "multi_thread")]
async fn every_line_gets_its_author_from_one_blame() {
    let session = start(committed_repo()).await;
    let (status, body) = get(&session, "/api/blame?path=notes.txt").await;
    assert_eq!(status, 200);
    let lines = body["lines"].as_array().expect("a list of lines");
    assert_eq!(lines.len(), 3, "one entry per line: {body}");
    assert_eq!(
        lines[0]["text"], "one",
        "attribution must identify the actual saved bytes"
    );
    assert_eq!(lines[0]["line"], 1);
    assert_eq!(lines[2]["line"], 3);
    for line in lines {
        assert_eq!(line["author"], "Ada Lovelace");
        assert_eq!(line["email"], "ada@example.com");
        assert_eq!(line["summary"], "First three lines");
        assert_eq!(line["uncommitted"], false);
        assert!(
            line["commit"].as_str().unwrap().len() >= 7,
            "an abbreviated sha: {line}"
        );
        assert!(line["time"].as_i64().unwrap() > 0, "an author time");
    }
}

</storycode:copy>
<a id="f-39e5027e9d27-an_uncommitted_line_says_so_rather_than_borrowing_an_author"></a>
### `an_uncommitted_line_says_so_rather_than_borrowing_an_author`

<storycode:copy id="f-39e5027e9d27-an_uncommitted_line_says_so_rather_than_borrowing_an_author">
#[tokio::test(flavor = "multi_thread")]
async fn an_uncommitted_line_says_so_rather_than_borrowing_an_author() {
    // The working tree is the common case, not an edge case. Attributing a
    // line somebody just typed to whoever last touched the file would be a
    // lie in the direction that matters.
    let dir = committed_repo();
    std::fs::write(dir.path().join("notes.txt"), "one\ntwo\nthree\nfour\n").unwrap();
    let session = start(dir).await;

    let (_, body) = get(&session, "/api/blame?path=notes.txt").await;
    let lines = body["lines"].as_array().unwrap();
    assert_eq!(lines.len(), 4);
    assert_eq!(lines[3]["uncommitted"], true);
    assert_eq!(lines[3]["commit"], "");
    assert_eq!(lines[3]["summary"], "Not committed yet");
    // ...and the committed lines are untouched by that.
    assert_eq!(lines[0]["author"], "Ada Lovelace");
}

</storycode:copy>
<a id="f-39e5027e9d27-a_folder_that_is_not_a_repository_answers_nothing_rather_than_failing"></a>
### `a_folder_that_is_not_a_repository_answers_nothing_rather_than_failing`

<storycode:copy id="f-39e5027e9d27-a_folder_that_is_not_a_repository_answers_nothing_rather_than_failing">
#[tokio::test(flavor = "multi_thread")]
async fn a_folder_that_is_not_a_repository_answers_nothing_rather_than_failing() {
    // The column is an optional annotation. Refusing to open a file because
    // its history is unavailable would be absurd.
    let dir = tempfile::tempdir().unwrap();
    std::fs::write(dir.path().join("notes.txt"), "one\n").unwrap();
    let session = start(dir).await;

    let (status, body) = get(&session, "/api/blame?path=notes.txt").await;
    assert_eq!(status, 200);
    assert_eq!(body["lines"].as_array().unwrap().len(), 0);
}

</storycode:copy>
<a id="f-39e5027e9d27-an_untracked_file_answers_nothing"></a>
### `an_untracked_file_answers_nothing`

<storycode:copy id="f-39e5027e9d27-an_untracked_file_answers_nothing">
#[tokio::test(flavor = "multi_thread")]
async fn an_untracked_file_answers_nothing() {
    let dir = committed_repo();
    std::fs::write(dir.path().join("scratch.txt"), "new\n").unwrap();
    let session = start(dir).await;
    let (status, body) = get(&session, "/api/blame?path=scratch.txt").await;
    assert_eq!(status, 200);
    assert_eq!(body["lines"].as_array().unwrap().len(), 0);
}

</storycode:copy>
<a id="f-39e5027e9d27-a_path_outside_the_folder_is_refused"></a>
### `a_path_outside_the_folder_is_refused`

Recorded instruction inspection must honor the same workspace boundary as
the source. A session in an enclosing folder may describe identical bytes
and still be outside the reader's mounted workspace. A linked session must
not leak it into the response. Within the mount, show competing receipts as
ambiguous and retire the matches once the saved text changes.

<storycode:copy id="f-39e5027e9d27-a_path_outside_the_folder_is_refused">
#[tokio::test(flavor = "multi_thread")]
async fn a_path_outside_the_folder_is_refused() {
    let session = start(committed_repo()).await;
    for path in ["../secrets", "/etc/passwd", ""] {
        let (status, _) = get(&session, &format!("/api/blame?path={}", urlencoding(path))).await;
        assert_eq!(status, 400, "{path} must be refused");
    }
}

#[tokio::test(flavor = "multi_thread")]
#[ignore = "requires HICKORY_SPEC_COVERAGE_PYTHON pointing to a pytest-cov virtual environment"]
async fn retained_case_and_recorded_prompt_have_independent_coverage() {
    use serde_json::json;
    use sha2::{Digest, Sha256};
    let workspace = tempfile::tempdir().unwrap();
    let root = workspace.path();
    let python = std::path::PathBuf::from(std::env::var_os("HICKORY_SPEC_COVERAGE_PYTHON").unwrap()).canonicalize().unwrap();
    #[cfg(unix)]
    std::os::unix::fs::symlink(python, root.join(".venv")).unwrap();
    let write = |path: &str, text: &str| std::fs::write(root.join(path), text).unwrap();
    let hash = |text: &str| format!("{:x}", Sha256::digest(text.as_bytes()));
    let implementation = "def reading():\n    return 41\n";
    let test = "from app import reading\ndef test_reading():\n    assert reading() == 41\n";
    write("app.py", implementation);
    write("test_app.py", test);
    write("unrelated.py", "extra = 12\n");
    write("requirements.md", "Show the reading\nUnsolicited extra\n");
    write("pyproject.toml", "[tool.pytest.ini_options]\n");
    write(".hick-tests.json", r#"{"groups":{"selected":{"selectors":["test_app.py::test_reading"]}}}"#);
    std::fs::create_dir(root.join("sessions")).unwrap();
    let element = r#"<hick:user turn="assignment" goal="established">Explore what to build.</hick:user>"#;
    let fingerprints = implementation.lines().map(hickory_agent::hashline::line_fingerprint).collect::<Vec<_>>().join(" ");
    let recording = format!("<hick:session>\n{element}\n<hick:wrote file=\"app.py\" lines=\"1-2\" sha256-lines=\"{fingerprints}\"/>\n</hick:session>\n");
    write("sessions/owner.md", &recording);

    let node = |id: &str, kind: &str, path: &str, first: usize, last: usize, text: &str| json!({
        "id":id,"kind":kind,"title":id,
        "anchor":{"type":"passage","path":path,"lines":[first,last],"sha256":hash(text)}
    });
    let mut selected = node("test","test","test_app.py",2,3,"def test_reading():\n    assert reading() == 41\n");
    selected["test_case"] = json!("test_app.py::test_reading");
    let mut declaration = json!({"version":1,"nodes":[
        node("display","behavior","requirements.md",1,1,"Show the reading\n"),
        node("extra","behavior","requirements.md",2,2,"Unsolicited extra\n"),
        node("display-source","implementation","app.py",1,2,implementation),
        node("extra-source","implementation","unrelated.py",1,1,"extra = 12\n"),
        selected,
    ],"edges":[
        {"from":"display-source","to":"display","relationship":"implements","claim":"explicit","reason":"Displays a reading"},
        {"from":"extra-source","to":"extra","relationship":"implements","claim":"explicit","reason":"Adds something else"},
        {"from":"test","to":"display","relationship":"verifies","claim":"explicit","reason":"Checks the displayed result"},
    ]});
    write("specification-coverage.json", &declaration.to_string());
    let mounted = start(workspace).await;
    let root = mounted._dir.path();
    let route = "/api/specification-coverage?path=app.py";
    let client = reqwest::Client::new();
    let collector = async |body: Value| {
        let reply = client.post(format!("{}/api/tests/coverage",mounted.base)).json(&body).send().await.unwrap();
        let status = reply.status();
        let value = reply.json::<Value>().await.unwrap();
        assert!(status.is_success(), "{status} {value}");
        value
    };
    let imported = collector(json!({"action":"import","path":".","format":"lcov",
        "raw":"SF:app.py\nDA:1,1\nDA:2,1\nend_of_record\n",
        "identity":{"collector":"imported","configuration":"example","scope":".","version":"1",
            "source_hashes":{"app.py":hash(implementation)}}
    })).await;
    let (status, before) = get(&mounted, route).await;
    assert_eq!(status, 200, "{before}");
    assert_eq!(before["verification"], json!({"covered":[],"uncovered":["extra"],"unknown":["display"]}));
    assert_eq!(before["provenance"], json!({"covered":["display"],"uncovered":[],"unknown":["extra"]}));
    assert_eq!(before["provenance_evidence"][0]["passages"][0]["evidence"]["receipts"][0]["originating_goal"]["turn"], "assignment");

    let run_selected = async || {
        let run = collector(json!({"action":"run","path":".","language":"python","group":"selected"})).await;
        let id = run["id"].as_str().unwrap();
        tokio::time::timeout(std::time::Duration::from_secs(45), async {
            loop {
                let output = collector(json!({"action":"get","id":id})).await;
                if output["status"] != "running" { break output; }
                tokio::time::sleep(std::time::Duration::from_millis(200)).await;
            }
        }).await.unwrap()
    };
    let completed = run_selected().await;
    let id = completed["id"].as_str().unwrap();
    assert_eq!(completed["status"], "completed", "{completed}");
    let previous = before["freshness_token"].as_str().unwrap();
    assert_eq!(get(&mounted, &format!("{route}&since={previous}")).await.1["state"], "declared");
    let (_, after) = get(&mounted, route).await;
    let passed_token = after["freshness_token"].as_str().unwrap();
    let (_, quiet) = get(&mounted, &format!("{route}&since={passed_token}")).await;
    assert_eq!(quiet["state"], "unchanged");
    assert!(quiet.get("verification_evidence").is_none());
    assert_eq!(after["verification"], json!({"covered":["display"],"uncovered":["extra"],"unknown":[]}), "{after}");
    let proof = &after["verification_evidence"][0]["checks"][0]["receipt"];
    assert_eq!(proof["id"], id);
    assert_ne!(proof["id"], imported["id"]);
    assert_eq!(proof["compared_inputs"], json!(["app.py","requirements.md","test_app.py"]));

    std::fs::write(root.join("sessions/alternate.md"), &recording).unwrap();
    let (_, overlap) = get(&mounted, &format!("{route}&since={passed_token}")).await;
    assert_eq!(overlap["state"], "declared");
    assert_eq!(overlap["provenance"]["unknown"], json!(["display","extra"]));
    assert_eq!(overlap["provenance_evidence"][0]["passages"][0]["evidence"]["status"], "ambiguous");
    assert_eq!(overlap["verification"]["covered"], json!(["display"]));
    let changed = "def reading():\n    return 43 + 0\n";
    std::fs::write(root.join("app.py"), changed).unwrap();
    declaration["nodes"][2]["anchor"]["sha256"] = json!(hash(changed));
    std::fs::write(root.join("specification-coverage.json"), declaration.to_string()).unwrap();
    let (_, stale) = get(&mounted, route).await;
    assert_eq!(stale["verification"]["unknown"], json!(["display"]));
    assert_eq!(stale["verification_evidence"][0]["checks"][0]["status"], "stale-or-unconfirmed-run");
    assert_eq!(stale["provenance_evidence"][0]["passages"][0]["evidence"]["status"], "missing");
    let failed = run_selected().await;
    assert_eq!(failed["status"], "failed", "{failed}");
    let (_, current_failure) = get(&mounted, route).await;
    assert_eq!(current_failure["verification"]["uncovered"], json!(["display","extra"]),
        "error: {:?}, recorded cases: {:?}, changed inputs: {:?}, projected evidence: {:?}",
        failed["error"], failed["tests"], failed["source_changed_during_run"], current_failure["verification_evidence"]);
    assert_eq!(current_failure["verification_evidence"][0]["checks"][0]["status"], "failed");
    assert_eq!(current_failure["verification_evidence"][0]["checks"][0]["receipt"]["id"], failed["id"]);
}

#[tokio::test(flavor = "multi_thread")]
async fn decision_review_records_human_actions_and_invalidates_changed_consequences() {
    use futures::{SinkExt, StreamExt};
    use serde_json::json;
    use sha2::{Digest, Sha256};
    use tokio_tungstenite::tungstenite::Message;

    let workspace = tempfile::tempdir().unwrap();
    let notes = "Keep one retry deadline\nTell the reader when retries end\nShow time remaining\nUnrelated row\n";
    let path = workspace.path().join("notes.txt");
    std::fs::write(&path, notes).unwrap();
    let node = |id: &str, kind: &str, line: u32, text: &str| json!({
        "id":id, "kind":kind, "title":id,
        "anchor":{"type":"passage", "path":"notes.txt", "lines":[line,line], "sha256":format!("{:x}", Sha256::digest(text))},
    });
    let link = |from: &str, to: &str, relationship: &str| json!({
        "from":from, "to":to, "relationship":relationship, "claim":"explicit", "reason":"Fixture connection",
    });
    let manifest = json!({"version":1,"nodes":[
        node("deadline","decision",1,"Keep one retry deadline\n"),
        node("requirement","requirement",2,"Tell the reader when retries end\n"),
        node("status","behavior",3,"Show time remaining\n"),
        node("unrelated","decision",4,"Unrelated row\n"),
    ],"edges":[
        link("deadline","status","specifies"),
        link("requirement","status","specifies"),
    ]});
    let manifest_path = workspace.path().join("specification-coverage.json");
    std::fs::write(&manifest_path, manifest.to_string()).unwrap();
    let session = start(workspace).await;
    let route = "/api/specification-coverage?path=notes.txt";
    let (status, graph) = get(&session, route).await;
    assert_eq!(status, 200, "{graph}");
    let first = &graph["decisions"][0];
    assert_eq!(first["id"], "deadline");
    assert_eq!(first["affected"], json!(["deadline", "requirement", "status"]));
    let command = |current: &Value, action, request_id, revision: Option<&str>| json!({
        "expected_head":current["head"],
        "change":{
            "request_id":request_id,"decision":current["id"],"fingerprint":current["fingerprint"],
            "action":action,"rationale":"Reviewed the documented consequences.","revision":revision,
        }
    });
    let ws_url = format!("{}/api/simple-window", session.base.replacen("http", "ws", 1));
    let (mut window,_) = tokio_tungstenite::connect_async(&ws_url).await.unwrap();
    assert!(window.next().await.unwrap().unwrap().to_text().unwrap().starts_with("opened:"));
    let (mut other,_) = tokio_tungstenite::connect_async(&ws_url).await.unwrap();
    assert_eq!(other.next().await.unwrap().unwrap().to_text().unwrap(), "already-open");

    let (_, thread_list) = get(&session, "/api/reviews").await;
    let forged = reqwest::Client::new().post(format!("{}/api/reviews",session.base)).json(&json!({
        "scope":thread_list["scope"], "thread":null, "action":"comment", "body":"Self approved",
        "target":{"kind":"specification-decision", "path":"notes.txt", "quote":"Keep one retry deadline",
            "source_hash":format!("{:x}",Sha256::digest(notes)),"lines":[1,1],
            "relationship":command(first,"approve","agent-forgery-0001",None)["change"]},
    })).send().await.unwrap();
    assert_eq!(forged.status(), 400, "the legacy review route must not admit the reserved receipt kind");

    macro_rules! review {
        ($command:expr) => {{
            window.send(Message::Text(json!({"kind":"specification-decision","id":"fixture","decision":$command}).to_string().into())).await.unwrap();
            let reply = window.next().await.unwrap().unwrap();
            serde_json::from_str::<Value>(reply.to_text().unwrap()).unwrap()
        }};
    }
    let unrelated = command(&graph["decisions"][1],"approve","review-unrelated-0001",None);
    assert!(review!(unrelated)["result"]["event"].is_string());
    let approval = command(first, "approve", "review-deadline-0001", None);
    let receipt = review!(&approval);
    assert!(receipt["result"]["event"].is_string(), "{receipt}");
    assert_eq!(review!(&approval)["result"]["replayed"], true);
    let stale_head = command(first, "defer", "review-deadline-0002", None);
    assert!(review!(stale_head)["error"].is_string());

    let initial = graph["freshness_token"].as_str().unwrap();
    let (_, approved) = get(&session, &format!("{route}&since={initial}")).await;
    assert_eq!(approved["state"], "declared");
    assert_eq!(approved["human_review"]["covered"], json!(["deadline","unrelated"]));
    let current = approved["decisions"].as_array().unwrap().iter().find(|row| row["id"] == "deadline").unwrap();
    assert_eq!(current["history"].as_array().unwrap().len(), 1);
    let next = command(current, "revise", "review-deadline-0003", Some("Use two separately visible limits."));
    assert!(review!(&next)["result"]["event"].is_string());
    let (_, revised) = get(&session, route).await;
    let current = &revised["decisions"][0];
    assert_eq!(current["status"], "revision-requested");
    assert_eq!(current["history"][0]["review"]["revision"], "Use two separately visible limits.");
    assert!(review!(command(current,"approve","review-deadline-0004",None))["result"]["event"].is_string());

    let (_, after) = get(&session, route).await;
    let viewed = after["decisions"].as_array().unwrap().iter().find(|row| row["id"] == "deadline").unwrap();
    assert_eq!(std::fs::read_to_string(&path).unwrap(), notes);
    #[cfg(unix)]
    {
        let original = std::fs::metadata(&path).unwrap().permissions();
        let mut protected = original.clone();
        protected.set_readonly(true);
        std::fs::set_permissions(&path, protected).unwrap();
        assert!(review!(command(viewed,"approve","review-deadline-0005",None))["error"].is_string());
        std::fs::set_permissions(&path, original).unwrap();
    }
    std::fs::write(&path, notes.replace("when retries end", "when each retry begins")).unwrap();
    assert!(review!(command(viewed,"approve","review-deadline-0006",None))["error"].is_string());
    let (_, changed) = get(&session, route).await;
    assert_eq!(changed["human_review"]["covered"], json!(["unrelated"]));
    assert_eq!(changed["human_review"]["unknown"], json!(["deadline"]));
    let decision = &changed["decisions"][0];
    assert_eq!(decision["status"], "stale");
    assert_eq!(decision["history"].as_array().unwrap().len(), 3);
    assert!(review!(command(decision,"approve","review-deadline-0007",None))["error"].is_string());
    assert!(review!(command(decision,"request-justification","review-deadline-0008",None))["result"]["event"].is_string());
    let unrelated = changed["decisions"].as_array().unwrap().iter().find(|row| row["id"] == "unrelated").unwrap();
    assert!(review!(command(unrelated,"defer","review-unrelated-0002",None))["result"]["event"].is_string());
    let (_, deferred) = get(&session, route).await;
    let unrelated = deferred["decisions"].as_array().unwrap().iter().find(|row| row["id"] == "unrelated").unwrap();
    assert_eq!(unrelated["status"], "deferred");
    assert!(review!(command(unrelated,"reject","review-unrelated-0003",None))["result"]["event"].is_string());
    let (_, rejected) = get(&session, route).await;
    let unrelated = rejected["decisions"].as_array().unwrap().iter().find(|row| row["id"] == "unrelated").unwrap();
    assert_eq!(unrelated["status"], "rejected");
    assert_eq!(rejected["human_review"]["covered"], json!([]));
    assert_eq!(rejected["human_review"]["uncovered"], json!(["unrelated"]));
    assert_eq!(std::fs::read_to_string(&manifest_path).unwrap(), manifest.to_string());
}

#[tokio::test(flavor = "multi_thread")]
async fn coverage_distinguishes_requested_and_unsolicited_behavior_after_passage_edits() {
    use serde_json::json;
    use sha2::{Digest, Sha256};
    let workspace = tempfile::tempdir().unwrap();
    let root = workspace.path();
    std::fs::create_dir(root.join("sessions")).unwrap();
    let element = r#"<hick:user turn="goal" goal="established">Show the current reading.</hick:user>"#;
    let prefix = "<hick:session>\n";
    let prompt = json!({
        "session":"sessions/goal.md", "turn":"goal", "session_line":2,
        "start_byte":prefix.len(), "end_byte":prefix.len() + element.len(),
        "element_sha256":format!("{:x}", Sha256::digest(element)),
        "sha256":format!("{:x}", Sha256::digest("Show the current reading.")),
    });
    std::fs::write(root.join("sessions/goal.md"), format!("{prefix}{element}\n</hick:session>\n")).unwrap();
    std::fs::write(root.join("requirements.md"), "Read temperature\nShow the reading\nCompute a ranking\n").unwrap();
    std::fs::write(root.join("program.txt"), "show reading\nrank readings\n").unwrap();
    std::fs::write(root.join("generated.txt"), "show reading\n").unwrap();
    std::fs::write(root.join("check.txt"), "verifies the display\n").unwrap();
    let mounted = start(workspace).await;
    let root = mounted._dir.path();
    let route = "/api/specification-coverage?path=program.txt";
    let (status, absent) = get(&mounted, route).await;
    assert_eq!((status, &absent["state"]), (200, &json!("undeclared")));

    let node = |id: &str, kind: &str, path: &str, line: u32, text: &str| json!({
        "id":id, "kind":kind, "title":id,
        "anchor":{"type":"passage", "path":path, "lines":[line,line], "sha256":format!("{:x}", Sha256::digest(text))},
    });
    let link = |from: &str, to: &str, relationship: &str, claim: &str| json!({
        "from":from, "to":to, "relationship":relationship, "claim":claim, "reason":"Fixture declaration",
    });
    let mut declaration = json!({
        "version":1,
        "nodes":[
            {"id":"goal", "kind":"instruction", "title":"Recorded request", "anchor":{"type":"prompt", "prompt":prompt}},
            node("reading", "requirement", "requirements.md", 1, "Read temperature\n"),
            node("display", "behavior", "requirements.md", 2, "Show the reading\n"),
            node("ranking", "behavior", "requirements.md", 3, "Compute a ranking\n"),
            node("display-source", "implementation", "program.txt", 1, "show reading\n"),
            node("ranking-source", "implementation", "program.txt", 2, "rank readings\n"),
            node("display-generated", "implementation", "generated.txt", 1, "show reading\n"),
            node("display-check", "test", "check.txt", 1, "verifies the display\n"),
            {"id":"idea", "kind":"decision", "title":"Speculative idea"},
        ],
        "edges":[
            link("goal", "reading", "specifies", "explicit"),
            link("reading", "display", "specifies", "explicit"),
            link("display-source", "display", "implements", "explicit"),
            link("display-generated", "display", "implements", "explicit"),
            link("display-generated", "display-source", "derives-from", "derived"),
            link("ranking-source", "ranking", "implements", "explicit"),
            link("display-check", "display", "verifies", "explicit"),
            link("idea", "ranking", "introduces", "speculative"),
        ],
    });
    let save = |value: &Value| std::fs::write(root.join("specification-coverage.json"), value.to_string()).unwrap();
    save(&declaration);
    let undeclared = absent["freshness_token"].as_str().unwrap();
    let (status, reading) = get(&mounted, &format!("{route}&since={undeclared}")).await;
    assert_eq!(reading["state"], "declared");
    assert_eq!(status, 200, "{reading}");
    assert_eq!(reading["requirements"], json!({"covered":["reading"],"uncovered":[],"unknown":[]}));
    assert_eq!(reading["specification"], json!({"covered":["display"],"uncovered":["ranking"],"unknown":[]}));
    assert_eq!(reading["passage_sources"], json!({
        "program.txt": format!("{:x}", Sha256::digest("show reading\nrank readings\n")),
        "generated.txt": format!("{:x}", Sha256::digest("show reading\n")),
        "requirements.md": format!("{:x}", Sha256::digest("Read temperature\nShow the reading\nCompute a ranking\n")),
        "check.txt": format!("{:x}", Sha256::digest("verifies the display\n")),
    }));
    assert_eq!(reading["edges"][6]["anchor_state"], "current");
    assert_eq!(reading["edges"][7]["edge"]["claim"], "speculative");
    assert_eq!(reading["edges"][7]["anchor_state"], "unknown");

    let initial = reading["freshness_token"].as_str().unwrap();
    let probe = format!("{route}&since={initial}");
    let (status, quiet) = get(&mounted, &probe).await;
    assert_eq!(status, 200, "{quiet}");
    assert_eq!(quiet["state"], "unchanged");
    assert!(quiet.get("edges").is_none());
    std::fs::write(root.join("unrelated.txt"), "Unrelated note").unwrap();
    assert_eq!(get(&mounted, &probe).await.1["state"], "unchanged");
    let requirement = root.join("requirements.md");
    let metadata = std::fs::metadata(&requirement).unwrap();
    let modified = metadata.modified().unwrap();
    std::fs::write(&requirement, "Read dew points.\nShow the reading\nCompute a ranking\n").unwrap();
    std::fs::File::options().write(true).open(&requirement).unwrap()
        .set_times(std::fs::FileTimes::new().set_modified(modified)).unwrap();
    assert_eq!(std::fs::metadata(&requirement).unwrap().len(), metadata.len());
    let (status, refreshed) = get(&mounted, &probe).await;
    assert_eq!(status, 200, "{refreshed}");
    assert_eq!(refreshed["source_sha256"], reading["source_sha256"]);
    assert_eq!(refreshed["edges"][0]["anchor_state"], "stale");
    assert_eq!(refreshed["edges"][1]["anchor_state"], "stale");
    assert_eq!(refreshed["edges"][2]["anchor_state"], "current");
    assert_eq!(refreshed["specification"]["uncovered"], json!(["ranking"]));
    assert_eq!(refreshed["specification"]["unknown"], json!(["display"]));
    assert_eq!(refreshed["requirements"]["unknown"], json!(["reading"]));
    assert_eq!(refreshed["passage_sources"]["program.txt"], reading["source_sha256"]);
    assert_eq!(refreshed["passage_sources"]["requirements.md"],
        format!("{:x}", Sha256::digest("Read dew points.\nShow the reading\nCompute a ranking\n")));

    #[cfg(unix)]
    {
        std::fs::remove_file(root.join("sessions/goal.md")).unwrap();
        let outside = tempfile::NamedTempFile::new().unwrap();
        std::fs::write(outside.path(), format!("{prefix}{element}\n</hick:session>\n")).unwrap();
        std::os::unix::fs::symlink(outside.path(), root.join("sessions/goal.md")).unwrap();
        let (_, linked) = get(&mounted, route).await;
        let recorded = linked["nodes"].as_array().unwrap().iter().find(|item| item["node"]["id"] == "goal").unwrap();
        assert_eq!(recorded["anchor_state"], "unknown");
    }
    let copied = declaration["edges"][0].clone();
    declaration["edges"].as_array_mut().unwrap().push(copied);
    save(&declaration);
    assert_eq!(get(&mounted, route).await.0, 422);
}

#[tokio::test(flavor = "multi_thread")]
async fn coverage_confirms_saved_generated_passages_against_compiler_origins() {
    use serde_json::json;
    use sha2::{Digest, Sha256};

    let workspace = tempfile::tempdir().unwrap();
    let root = workspace.path();
    let entry = r#"<h:doc xmlns:h="http://www.hickorydocs.com/1.0"><h:project sources="parts.md layout.md"/></h:doc>"#;
    let fragments = "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n<h:copy id=\"display\">\nshow reading\n</h:copy>\n<h:copy id=\"rank\">\nrank readings\n</h:copy>\n</h:doc>\n";
    let layout = r##"<h:doc xmlns:h="http://www.hickorydocs.com/1.0"><h:file path="generated.txt"><h:paste select="#display"/></h:file></h:doc>"##;
    let original = "show reading\n";
    for (path, text) in [
        ("project.md", entry),
        ("parts.md", fragments),
        ("layout.md", layout),
        ("generated.txt", original),
    ] {
        std::fs::write(root.join(path), text).unwrap();
    }
    let passage = |id: &str, kind: &str, path: &str, line: usize, text: &str| {
        json!({
            "id":id,"title":id,"kind":kind,
            "anchor":{"type":"passage","path":path,"lines":[line,line],"sha256":format!("{:x}", Sha256::digest(text))}
        })
    };
    let link = |from: &str, to: &str, relationship: &str, claim: &str| {
        json!({
            "from":from,"to":to,"relationship":relationship,"claim":claim,"reason":"Reading fixture."
        })
    };
    let declaration = json!({
        "version":1,"project_entry":"project.md","nodes":[
            passage("behavior","behavior","parts.md",3,original),
            passage("authored","implementation","parts.md",3,original),
            passage("generated","implementation","generated.txt",1,original),
            passage("decoy","implementation","parts.md",6,"rank readings\n"),
        ],"edges":[
            link("authored","behavior","implements","explicit"),
            link("generated","authored","derives-from","derived"),
            link("generated","decoy","derives-from","derived"),
        ]
    });
    std::fs::write(
        root.join("specification-coverage.json"),
        declaration.to_string(),
    )
    .unwrap();
    let mounted = start(workspace).await;
    let route = "/api/specification-coverage?path=generated.txt";
    let (status, initial) = get(&mounted, route).await;
    assert_eq!(status, 200, "{initial}");
    assert_eq!(initial["specification"]["uncovered"], json!(["behavior"]));
    assert_eq!(
        initial["edges"][1]["compiler_link"], "confirmed",
        "{initial}"
    );
    assert_eq!(initial["edges"][1]["anchor_state"], "current");
    assert_eq!(initial["edges"][2]["compiler_link"], "unproven");
    assert_eq!(initial["edges"][2]["anchor_state"], "unknown");
    let since = initial["freshness_token"].as_str().unwrap();
    let quiet = format!("{route}&since={since}");
    assert_eq!(get(&mounted, &quiet).await.1["state"], "unchanged");

    // The authored and generated anchor bytes are identical. Changing only
    // the assembly invalidates the proof and leaves the old output on disk.
    let root = mounted._dir.path();
    std::fs::write(root.join("layout.md"), layout.replace("#display", "#rank")).unwrap();
    let (status, updated) = get(&mounted, &quiet).await;
    assert_eq!(status, 200, "{updated}");
    assert_eq!(updated["state"], "declared");
    assert_eq!(updated["source_sha256"], initial["source_sha256"]);
    assert_eq!(updated["edges"][1]["compiler_link"], "output-changed");
    assert_eq!(updated["edges"][1]["anchor_state"], "stale");
    assert_eq!(
        std::fs::read_to_string(root.join("generated.txt")).unwrap(),
        original
    );
    std::fs::write(root.join("layout.md"), layout).unwrap();
    assert_eq!(
        get(&mounted, route).await.1["edges"][1]["compiler_link"],
        "confirmed"
    );
}

#[tokio::test(flavor = "multi_thread")]
async fn instruction_trace_binds_to_saved_text_and_mount() {
    use sha2::{Digest, Sha256};
    let outer = tempfile::tempdir().unwrap();
    let workspace = tempfile::tempdir_in(outer.path()).unwrap();
    let path = workspace.path().join("notes.txt");
    let source = "Retained decision\n";
    std::fs::write(&path, source).unwrap();
    let session_root = workspace.path().join("sessions");
    std::fs::create_dir(&session_root).unwrap();
    let receipt = |file: &str| {
        let hash = hickory_agent::hashline::line_fingerprint(source.trim_end());
        format!(
            "<hick:session>\n<hick:user turn=\"b\" parent=\"a\">Continue</hick:user>\n<hick:wrote file=\"{file}\" lines=\"1\" sha256-lines=\"{hash}\"/>\n</hick:session>\n"
        )
    };
    std::fs::write(session_root.join("owned.md"), receipt("notes.txt")).unwrap();
    std::fs::write(session_root.join("origin.md"), "<hick:session>\n<hick:user turn=\"a\" goal=\"established\">Start</hick:user>\n</hick:session>\n").unwrap();
    let foreign_dir = outer.path().join("sessions");
    std::fs::create_dir(&foreign_dir).unwrap();
    let foreign = foreign_dir.join("foreign.md");
    std::fs::write(&foreign, receipt(path.to_str().unwrap())).unwrap();
    #[cfg(unix)]
    std::os::unix::fs::symlink(&foreign, session_root.join("foreign.md")).unwrap();
    let session = start(workspace).await;
    let route = "/api/blame?recorded_only=true&instruction_trace=true&path=notes.txt";
    let (status, body) = get(&session, route).await;
    assert_eq!(status, 200, "{body}");
    assert_eq!(body["authorship"]["source_hash"], format!("{:x}", Sha256::digest(source)));
    let traces = body["authorship"]["instruction_trace"].as_array().unwrap();
    assert_eq!(traces.len(), 1);
    assert_eq!(traces[0]["session"], "sessions/owned.md");
    assert_eq!(traces[0]["immediate_prompt"]["turn"], "b");
    assert_eq!(traces[0]["immediate_prompt"]["session"], "sessions/owned.md");
    assert_eq!(traces[0]["branch_prompt"]["turn"], "a");
    assert_eq!(traces[0]["branch_prompt"]["session"], "sessions/origin.md");
    assert_eq!(traces[0]["originating_goal"], traces[0]["branch_prompt"]);
    assert_eq!(traces[0]["ambiguous"], false);

    let client = reqwest::Client::new();
    let evaluate = async |body: Value| {
        let reply = client.post(format!("{}/api/goal-specificity", session.base))
            .json(&body).send().await.unwrap();
        (reply.status().as_u16(), reply.json::<Value>().await.unwrap())
    };
    let goal = &traces[0]["originating_goal"];
    let immediate = &traces[0]["immediate_prompt"];
    let (status, first) = evaluate(serde_json::json!({"prompt":goal})).await;
    assert_eq!(status, 200, "{first}");
    assert_eq!(first["specificity"], "Unknown");
    let assess = serde_json::json!({"prompt":goal,"change":{"action":"assess","evidence":{
        "authority":"choose-problem-and-solution","decision":"The request leaves both choices open.",
        "outcome":"","reference":"","criteria":"","scope":"","evaluation":""
    }}});
    let (status, saved) = evaluate(assess.clone()).await;
    assert_eq!(status, 200, "{saved}");
    assert_eq!(saved["specificity"], "Exploratory");
    assert_eq!(evaluate(serde_json::json!({"prompt":immediate})).await.1["specificity"], "Unknown");
    assert_eq!(evaluate(assess.clone()).await.0, 409);

    let original = std::fs::read_to_string(session_root.join("origin.md")).unwrap();
    let extended = original.replace("</hick:session>", "<hick:user>Later message.</hick:user>\n</hick:session>");
    std::fs::write(session_root.join("origin.md"), &extended).unwrap();
    let (status, challenged) = evaluate(serde_json::json!({"prompt":goal,"expected_head":saved["head"],
        "change":{"action":"challenge","reason":"The task brief contains an independent reference."}})).await;
    assert_eq!(status, 200, "{challenged}");
    assert_eq!(challenged["challenged"], true);
    assert_eq!(challenged["history"].as_array().unwrap().len(), 2);
    assert_eq!(std::fs::read_to_string(session_root.join("origin.md")).unwrap(), extended);
    std::fs::write(session_root.join("origin.md"), extended.replace(">Start<", ">Changed goal<")).unwrap();
    assert_eq!(evaluate(serde_json::json!({"prompt":goal})).await.0, 409);
    assert_eq!(evaluate(serde_json::json!({"prompt":goal,"expected_head":challenged["head"],
        "change":{"action":"challenge","reason":"Obsolete."}})).await.0, 409);

    std::fs::write(session_root.join("origin.md"), "<hick:session>\n<hick:user turn=\"a\" parent=\"b\">Cycle</hick:user>\n</hick:session>\n").unwrap();
    let (_, body) = get(&session, route).await;
    assert!(body["authorship"]["instruction_trace"][0]["branch_prompt"].is_null());

    std::fs::write(session_root.join("also-owned.md"), receipt("notes.txt")).unwrap();
    let (_, body) = get(&session, route).await;
    let traces = body["authorship"]["instruction_trace"].as_array().unwrap();
    assert_eq!(traces.len(), 2);
    assert!(traces.iter().all(|trace| trace["ambiguous"] == true));

    std::fs::write(path, "Changed decision\n").unwrap();
    let (_, body) = get(&session, route).await;
    assert_eq!(body["authorship"]["instruction_trace"], serde_json::json!([]));
}

</storycode:copy>
<a id="f-39e5027e9d27-urlencoding"></a>
### `urlencoding`

<storycode:copy id="f-39e5027e9d27-urlencoding">
fn urlencoding(s: &str) -> String {
    s.chars()
        .map(|c| match c {
            'a'..='z' | 'A'..='Z' | '0'..='9' | '-' | '_' | '.' | '~' => c.to_string(),
            other => format!("%{:02X}", other as u32),
        })
        .collect()
}

</storycode:copy>
<a id="f-39e5027e9d27-reviews_and_snapshots_preserve_captured_source_without_running_it"></a>
### `reviews_and_snapshots_preserve_captured_source_without_running_it`

- docs/guarantees/authoring/review-threads-preserve-the-questioned-target.md
- docs/guarantees/embedding/a-viewer-snapshot-keeps-recorded-results-historical.md

<storycode:copy id="f-39e5027e9d27-reviews_and_snapshots_preserve_captured_source_without_running_it">
// Guarantees:
// - docs/guarantees/authoring/review-threads-preserve-the-questioned-target.md
// - docs/guarantees/embedding/a-viewer-snapshot-keeps-recorded-results-historical.md
#[tokio::test(flavor = "multi_thread")]
async fn reviews_and_snapshots_preserve_captured_source_without_running_it() {
    use sha2::{Digest, Sha256};
    let dir = tempfile::tempdir().unwrap();
    let source = "# Requirement\n\n<hick:container name=\"shell\" />\n<hick:exec container=\"shell\">\nprintf should-not-run\n</hick:exec>\n";
    std::fs::write(dir.path().join("spec.md"), source).unwrap();
    let session = start(dir).await;
    let client = reqwest::Client::new();
    let (_, history) = get(&session, "/api/reviews").await;
    let target = serde_json::json!({"kind":"claim","path":"spec.md","quote":"Requirement","source_hash":format!("{:x}",Sha256::digest(source)),"lines":[1,1]});
    let response = client.post(format!("{}/api/reviews",session.base)).json(&serde_json::json!({"scope":history["scope"],"target":target,"action":"comment","body":"Does this cover retries?"})).send().await.unwrap();
    assert_eq!(response.status(), 200);
    let event: Value = response.json().await.unwrap();
    std::fs::write(
        session._dir.path().join("spec.md"),
        format!("{source}\nChanged\n"),
    )
    .unwrap();
    let (_, history) = get(&session, "/api/reviews").await;
    assert_eq!(history["targets"][0]["current_state"], "changed");
    let response=client.post(format!("{}/api/reviews",session.base)).json(&serde_json::json!({"scope":history["scope"],"thread":event["thread"],"action":"resolve","body":"Reviewed the correction"})).send().await.unwrap();
    assert_eq!(response.status(), 200);
    let response=client.post(format!("{}/api/reviews",session.base)).json(&serde_json::json!({"scope":"wrong workspace","thread":event["thread"],"action":"resolve","body":"Wrong workspace"})).send().await.unwrap();
    assert_eq!(response.status(), 409);
    let (_, history) = get(&session, "/api/reviews").await;
    assert_eq!(history["events"].as_array().unwrap().len(), 2);
    assert_eq!(history["events"][0]["target"], target);
    let (_, docs) = get(&session, "/api/projects/local/docs").await;
    let id = docs
        .as_array()
        .unwrap()
        .iter()
        .find(|doc| doc["path"] == "spec.md")
        .unwrap()["id"]
        .as_str()
        .unwrap();
    let (status, snapshot) = get(&session, &format!("/api/docs/{id}/snapshot")).await;
    assert_eq!(status, 200, "{snapshot}");
    assert_eq!(snapshot["format"], "hickory-viewer-snapshot");
    assert_eq!(snapshot["cells"][0]["status"], "unrecorded");
    assert!(
        snapshot["cells"][0]["transcript"]
            .as_array()
            .is_none_or(|events| events.is_empty())
    );
    assert!(
        snapshot["execution"]
            .as_str()
            .unwrap()
            .contains("does not execute")
    );
}

</storycode:copy>
[Read the test `conversation_roles_supply_origin_without_git` beside its requirement](../../../../guarantees/lineage/authorship-display-accepts-non-git-providers/contract.md#f-39e5027e9d27-conversation_roles_supply_origin_without_git).
[Read the test `unicode_and_mixed_roles_do_not_fabricate_a_single_origin` beside its requirement](../../../../guarantees/lineage/authorship-display-accepts-non-git-providers/contract.md#f-39e5027e9d27-unicode_and_mixed_roles_do_not_fabricate_a_single_origin).
<a id="f-39e5027e9d27-snapshots_keep_saved_notebook_output_without_running_the_cell"></a>
### `snapshots_keep_saved_notebook_output_without_running_the_cell`

<storycode:copy id="f-39e5027e9d27-snapshots_keep_saved_notebook_output_without_running_the_cell">
#[tokio::test(flavor = "multi_thread")]
async fn snapshots_keep_saved_notebook_output_without_running_the_cell() {
    let dir = tempfile::tempdir().unwrap();
    let source = "```python exec=\"true\" id=\"rich\"\nopen('must-not-exist', 'w').write('executed')\n```\n\n```output-for=\"#rich\" hash=\"saved\" input-hash=\"historical\" exit=\"0\"\nrecorded text\n\u{1e}HICKORY_DISPLAY {\"kind\":\"image\",\"mime\":\"image/svg+xml\",\"data\":\"PHN2Zz48L3N2Zz4=\"}\n```\n";
    std::fs::write(dir.path().join("rich.md"), source).unwrap();
    let session = start(dir).await;
    let (_, docs) = get(&session, "/api/projects/local/docs").await;
    let id = docs
        .as_array()
        .unwrap()
        .iter()
        .find(|doc| doc["path"] == "rich.md")
        .unwrap()["id"]
        .as_str()
        .unwrap();
    let (status, snapshot) = get(&session, &format!("/api/docs/{id}/snapshot")).await;
    assert_eq!(status, 200, "{snapshot}");
    let cell = &snapshot["cells"][0];
    assert_eq!(cell["status"], "unrecorded");
    assert!(
        cell["saved_output"]
            .as_str()
            .unwrap()
            .contains("recorded text\n\u{1e}HICKORY_DISPLAY")
    );
    assert!(cell["transcript"].is_null());
    assert!(!session._dir.path().join("must-not-exist").exists());
    assert_eq!(snapshot["source"], source);
}
</storycode:copy>

### Assemble `crates/hickory-cli/tests/serve_blame.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

The mounted fixture keeps two requirements in one document with an inline
patch and a separate implementation. It compares a failed recorded receiver
result with a historical pass, rotates the Git candidate, and removes the
selected receipt bytes. The compiler relationship remains independently
inspectable throughout.

<storycode:copy id="coverage-recorded-stage-witness">

// Guarantee: .hickory-source/guarantees/agent/specification-coverage/contract.md
#[tokio::test]
async fn recorded_stages_remain_distinct_from_patch_provenance_and_current_coverage() {
    use serde_json::json;
    use sha2::{Digest, Sha256};

    let workspace = tempfile::tempdir().unwrap();
    let root = workspace.path();
    let write = |path: &str, text: &str| std::fs::write(root.join(path), text).unwrap();
    let hash = |text: &str| format!("{:x}", Sha256::digest(text.as_bytes()));
    let source = r#"<h:doc xmlns:h="http://www.hickorydocs.com/1.0">
<h:project sources="implementation.md"/>
<h:file id="base" path="output.txt">one
</h:file>

## Export all rows
<h:patch after="base" id="export-change">
--- a/output.txt
+++ b/output.txt
@@ -1 +1 @@
-one
+three
</h:patch>

## Record the version

</h:doc>
"#;
    let separate = "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n<h:file path=\"version.txt\">v1\n</h:file>\n</h:doc>\n";
    let test = "def test_export():\n    assert True\n";
    let query = concat!(r#"{"schema_version":1,"id":"outcomes","criterion":"export-criterion","document":"project.md","deployment":"release-5","provider":"posthog","event":"install_finished"}"#, "\n");
    let unrelated_query = query.replace("outcomes", "other-outcomes").replace("project.md", "implementation.md");
    write("project.md", source);
    write("implementation.md", separate);
    write("output.txt", "three\n");
    write("version.txt", "v1\n");
    write("test_export.py", test);
    write("query.json", query);
    write("other-query.json", &unrelated_query);
    write(".gitignore", ".hick-verification-review.json\n");

    let node = |id: &str, kind: &str, path: &str, lines: [usize; 2], text: &str| {
        let covered: String = text
            .split_inclusive('\n')
            .skip(lines[0] - 1)
            .take(lines[1] - lines[0] + 1)
            .collect();
        json!({"id":id,"kind":kind,"title":id,"anchor":{
            "type":"passage","path":path,"lines":lines,"sha256":hash(&covered)
        }})
    };
    let link = |from: &str, to: &str, relationship: &str, claim: &str| json!({"from":from,"to":to,"relationship":relationship,"claim":claim,"reason":"Declared fixture association."});
    let mut verifier = node("named-test", "test", "test_export.py", [1, 2], test);
    verifier["test_case"] = json!("test_export");
    write(
        "specification-coverage.json",
        &json!({
            "version":1,"project_entry":"project.md","nodes":[
                node("export-criterion","requirement","project.md",[6,6],source),
                node("version-criterion","requirement","project.md",[15,15],source),
                node("export-behavior","behavior","project.md",[6,6],source),
                node("version-behavior","behavior","project.md",[15,15],source),
                node("inline-patch","implementation","project.md",[7,13],source),
                node("generated","implementation","output.txt",[1,1],"three\n"),
                node("separate-implementation","implementation","implementation.md",[2,3],separate),
                node("outcomes","test","query.json",[1,1],query),
                node("other-outcomes","test","other-query.json",[1,1],&unrelated_query),
                verifier,
            ],"edges":[
                link("export-criterion","export-behavior","specifies","explicit"),
                link("version-criterion","version-behavior","specifies","explicit"),
                link("inline-patch","export-behavior","implements","explicit"),
                link("generated","inline-patch","derives-from","derived"),
                link("separate-implementation","version-behavior","implements","explicit"),
                link("named-test","export-criterion","verifies","explicit"),
                link("outcomes","export-criterion","verifies","explicit"),
                link("other-outcomes","export-criterion","verifies","explicit"),
            ],
        })
        .to_string(),
    );

    git(root, &["init", "-q"]);
    git(root, &["add", "."]);
    let commit = || {
        git(
            root,
            &[
                "-c",
                "user.name=Fixture",
                "-c",
                "user.email=fixture@example.invalid",
                "commit",
                "-qm",
                "Record fixture revision",
                "--allow-empty",
            ],
        );
        let out = Command::new("git")
            .current_dir(root)
            .args(["rev-parse", "HEAD"])
            .output()
            .unwrap();
        String::from_utf8(out.stdout).unwrap().trim().to_owned()
    };
    let previous = commit();
    let head = commit();
    let version = |id: &str, revision: &str| json!({"id":id,"revision":revision});
    let actor = json!({"id":"receiver","kind":"host"});
    let policy = version("policy", "1");
    let attempt = |commit: &str, id: &str, status: &str, observed: u8| {
        let candidate = json!({"kind":"source","commit":version("fixture",commit)});
        let binding = |criterion: &str, stage: &str| {
            json!({
                "criterion":{"id":criterion,"source":{"document":"project.md","sha256":hash(source),"fragment":criterion}},
                "candidate":candidate,"stage":version(stage,"configured"), "verifier":version("named-test",&hash(test)),
                "environment":version("receiver/staging","1"), "inputs_sha256":hash("rows"),
                "scope":{"resource":"receiver/export"}
            })
        };
        let export = binding("export-criterion", "receiver-check");
        let receipt = json!({
            "schema_version":1,"id":id,"binding":export,"policy":policy,"observer":actor,"run":version(id,"1"),
            "started_unix_ms":2,"finished_unix_ms":3,"observation":{"kind":"measurement","value":observed},"artifacts":[]
        }).to_string();
        let reason = if status == "passed" {
            "satisfied"
        } else {
            "expected_value_mismatch"
        };
        let decision = json!({
            "schema_version":1,"policy":policy,"approved_by":actor,"candidate":candidate,"at_unix_ms":4,"may_advance":false,
            "stages":[
                {"binding":export,"expectation":{"kind":"equals","value":3},"status":status,"reason":reason,
                 "receipt":{"id":id,"sha256":hash(&receipt)}},
                {"binding":binding("version-criterion","version-observation"),"expectation":{"kind":"equals","value":"v1"},
                 "status":"blocked","reason":"observer_blocked"},
            ]
        });
        (decision, receipt)
    };
    let (old, old_receipt) = attempt(&previous, "old-pass", "passed", 3);
    let (selected, new_receipt) = attempt(&head, "new-failure", "failed", 2);
    let mut review = json!({"schema_version":1,"selected":selected,"history":[old],"receipts":[new_receipt,old_receipt]});
    write(".hick-verification-review.json", &review.to_string());

    let mounted = start(workspace).await;
    let root = mounted._dir.path();
    let path = root.join(".hick-verification-review.json");
    let route = "/api/specification-coverage?path=project.md";
    let (status, graph) = get(&mounted, route).await;
    assert_eq!(status, 200, "{graph}");
    assert!(graph["release_review"].is_null());
    assert_eq!(graph["release_queries"], json!([{
        "target":"export-criterion","query":"outcomes","provider":"posthog"
    }]));
    let stages = &graph["verification_review"]["stages"];
    assert_eq!(stages[0]["stage"]["status"], "failed");
    assert_eq!(stages[0]["correspondence"], "current_revision", "{stages}");
    assert_eq!(stages[0]["verifier_node"], "named-test");
    assert_eq!(stages[0]["receipt"]["observation"]["value"], 2);
    assert_eq!(stages[1]["target"], "version-criterion");
    assert_eq!(stages[1]["stage"]["status"], "blocked");
    assert!(stages[1]["verifier_node"].is_null());
    assert_eq!(stages[2]["stage"]["status"], "passed");
    assert_eq!(stages[2]["correspondence"], "historical");
    assert_eq!(graph["edges"][2]["compiler_link"], Value::Null);
    assert_eq!(graph["edges"][3]["compiler_link"], "confirmed");
    assert_eq!(graph["edges"][4]["edge"]["from"], "separate-implementation");
    assert_eq!(graph["verification"]["covered"], json!([]));

    let token = graph["freshness_token"].as_str().unwrap();
    let conditional = format!("{route}&since={token}");
    assert_eq!(get(&mounted, &conditional).await.1["state"], "unchanged");
    review["receipts"][0] = json!(format!(" {}", review["receipts"][0].as_str().unwrap()));
    std::fs::write(&path, review.to_string()).unwrap();
    let (_, changed) = get(&mounted, &conditional).await;
    assert_eq!(changed["state"], "declared");
    assert!(changed["verification_review"]["stages"][0]["receipt"].is_null());
    assert_eq!(
        changed["verification_review"]["stages"][2]["receipt"]["id"],
        "old-pass"
    );

    git(
        root,
        &[
            "-c",
            "user.name=Fixture",
            "-c",
            "user.email=fixture@example.invalid",
            "commit",
            "-qm",
            "Move candidate",
            "--allow-empty",
        ],
    );
    let (_, stale) = get(&mounted, route).await;
    assert_eq!(
        stale["verification_review"]["stages"][0]["correspondence"],
        "stale"
    );

    std::fs::write(&path, "unsupported").unwrap();
    let (status, unavailable) = get(&mounted, route).await;
    assert_eq!(status, 200);
    assert_eq!(unavailable["verification_review"]["state"], "unavailable");
    assert_eq!(unavailable["edges"][3]["compiler_link"], "confirmed");

    // Guarantee: .hickory-source/guarantees/verification/continuous-verification/release-observations.md
    let deployment = json!({"kind":"deployment","deployment":version("release-5","1"),
        "artifact_sha256":hash("deployed bytes")});
    let mut decision = review["selected"].clone();
    decision["candidate"] = deployment.clone();
    decision["stages"][0]["binding"]["candidate"] = deployment;
    decision["stages"][0]["binding"]["verifier"] = version("outcomes", &hash(query));
    decision["stages"][0]["status"] = json!("unknown");
    decision["stages"][0]["reason"] = json!("signal_only");
    decision["stages"].as_array_mut().unwrap().truncate(1);
    let mut receipt: Value = serde_json::from_str(review["receipts"][0].as_str().unwrap()).unwrap();
    receipt["binding"] = decision["stages"][0]["binding"].clone();
    receipt["observation"] = json!({"kind":"signal","value":{"count":3},"reason":"Provider aggregate"});
    let receipt = receipt.to_string();
    decision["stages"][0]["receipt"]["sha256"] = json!(hash(&receipt));
    let mut journal = json!({"schema_version":1,"readings":[{
        "target":"export-criterion","document":"project.md","query":"outcomes",
        "review":{"schema_version":1,"selected":decision,"history":[],"receipts":[receipt]},
    }]});
    let path = root.join(".hick-release-review.json");
    std::fs::write(&path, journal.to_string()).unwrap();
    let (_, active) = get(&mounted, route).await;
    assert_eq!(active["release_review"]["stages"][0]["correspondence"], "deployment");
    assert_eq!(active["release_review"]["stages"][0]["receipt"]["observation"]["value"]["count"], 3);
    assert_eq!(active["release_review"]["stages"][0]["verifier_node"], "outcomes");
    assert_eq!(active["verification"]["covered"], json!([]));

    let token = active["freshness_token"].as_str().unwrap();
    let conditional = format!("{route}&since={token}");
    let query_path = root.join("query.json");
    std::fs::write(&query_path, format!("{query}\n")).unwrap();
    let (_, changed_query) = get(&mounted, &conditional).await;
    assert_eq!(changed_query["release_queries"], json!([]));
    let stage = &changed_query["release_review"]["stages"][0];
    assert_eq!(stage["correspondence"], "stale");
    assert_eq!(stage["receipt"]["observation"]["value"]["count"], 3);
    assert!(stage["verifier_node"].is_null());

    std::fs::remove_file(&query_path).unwrap();
    let (_, missing_query) = get(&mounted, &conditional).await;
    let stage = &missing_query["release_review"]["stages"][0];
    assert_eq!(stage["correspondence"], "unknown");
    assert!(stage["verifier_node"].is_null());

    let previous = journal["readings"][0]["review"]["selected"].take();
    journal["readings"][0]["review"]["history"] = json!([previous]);
    journal["readings"][0]["notice"] = json!("Release mapping is missing or ambiguous");
    std::fs::write(&path, journal.to_string()).unwrap();
    let token = active["freshness_token"].as_str().unwrap();
    let (_, refreshed) = get(&mounted,&format!("{route}&since={token}")).await;
    assert_eq!(refreshed["release_review"]["stages"][0]["correspondence"], "historical");
    assert_eq!(refreshed["release_review"]["notices"][0]["message"], "Release mapping is missing or ambiguous");
}
</storycode:copy>

<storycode:file path="crates/hickory-cli/tests/serve_blame.rs"><storycode:paste select="#f-39e5027e9d27-Session"/><storycode:paste select="#f-39e5027e9d27-opening_a_csharp_file_exposes_its_debuggable_language"/><storycode:paste select="#f-39e5027e9d27-git"/><storycode:paste select="#f-39e5027e9d27-start"/><storycode:paste select="#f-39e5027e9d27-get"/><storycode:paste select="#f-39e5027e9d27-committed_repo"/><storycode:paste select="#f-39e5027e9d27-every_line_gets_its_author_from_one_blame"/><storycode:paste select="#f-39e5027e9d27-an_uncommitted_line_says_so_rather_than_borrowing_an_author"/><storycode:paste select="#f-39e5027e9d27-a_folder_that_is_not_a_repository_answers_nothing_rather_than_failing"/><storycode:paste select="#f-39e5027e9d27-an_untracked_file_answers_nothing"/><storycode:paste select="#f-39e5027e9d27-a_path_outside_the_folder_is_refused"/><storycode:paste select="#f-39e5027e9d27-urlencoding"/><storycode:paste select="#f-39e5027e9d27-reviews_and_snapshots_preserve_captured_source_without_running_it"/><storycode:paste select="#f-39e5027e9d27-conversation_roles_supply_origin_without_git"/><storycode:paste select="#f-39e5027e9d27-unicode_and_mixed_roles_do_not_fabricate_a_single_origin"/><storycode:paste select="#f-39e5027e9d27-snapshots_keep_saved_notebook_output_without_running_the_cell"/><storycode:paste select="#coverage-recorded-stage-witness"/></storycode:file>

</storycode:doc>
