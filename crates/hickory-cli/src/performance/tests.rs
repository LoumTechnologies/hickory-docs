// Guarantee: docs/guarantees/execution/profiles-keep-their-measured-scope.md
use super::*;
fn req(v: Value) -> Request {
    serde_json::from_value(v).unwrap()
}
fn project() -> (tempfile::TempDir, PathBuf) {
    let t = tempfile::tempdir().unwrap();
    let root = t.path().canonicalize().unwrap();
    std::fs::write(root.join("app.py"), "def hot():\n    return 1\nhot()\n").unwrap();
    (t, root)
}
fn report(file: &str) -> String {
    json!({"elapsed_seconds":1,"functions":[{"name":"hot","file":file,"line":1,"total_calls":3,"primitive_calls":3,"self_seconds":0.1,"cumulative_seconds":0.2}]}).to_string()
}
#[tokio::test]
async fn imports_keep_unknown_identity_and_original_evidence() {
    let (_t, root) = project();
    let run = dispatch(
        &root,
        req(json!({"action":"import","path":".","format":"cprofile-json","raw":report("app.py")})),
    )
    .await
    .unwrap();
    assert_eq!(run["source_state"], "unknown");
    assert!(run["sources"].as_object().unwrap().is_empty());
    assert!(!run["report"]["raw"].as_str().unwrap().is_empty());
    assert!(
        dispatch(
            &root,
            req(json!({"action":"compare","id":run["id"],"other":run["id"]}))
        )
        .await
        .is_err()
    );
}

#[tokio::test]
async fn profile_history_limits_summaries_and_keeps_original_evidence() {
    let (_temp, root) = project();
    let mut run = fresh(&root, &root, &Request::default(), "import").unwrap();
    let raw = report("app.py");
    run.report = Some(hick_profile::parse("cprofile-json", &raw).unwrap());
    run.status = "completed".into();
    run.output = "Original collector log".into();
    for index in (0..=101).rev() {
        run.id = format!("{index:032x}");
        run.started_ms = index;
        store::save(&root, &run).unwrap();
    }
    let history = dispatch(&root, req(json!({"action":"list"}))).await.unwrap();
    let runs = history["runs"].as_array().unwrap();
    assert_eq!(history["total"], 102);
    assert_eq!(runs.len(), 100);
    for (summary, index) in runs.iter().zip((2..=101).rev()) {
        assert_eq!(summary["started_ms"], index);
        assert_eq!(summary["report"]["raw"], "");
        assert_eq!(summary["report"]["threads"][0]["rows"], json!([]));
    }
    let old = dispatch(&root, req(json!({"action":"get","id":run.id}))).await.unwrap();
    assert_eq!(old["report"]["raw"], raw);
    let details = dispatch(&root, req(json!({
        "action":"get", "id":run.id, "include_raw":false
    }))).await.unwrap();
    assert_eq!(details["report"]["raw"], "");
    assert_eq!(details["output"], "");
    assert_eq!(details["report"]["threads"], old["report"]["threads"]);
    let evidence = dispatch(&root, req(json!({"action":"evidence","id":run.id}))).await.unwrap();
    assert_eq!(evidence["raw"], raw);
    assert_eq!(evidence["output"], run.output);
}
#[tokio::test]
async fn captured_hashes_bind_to_literate_source_and_stale_edits_remain_historical() {
    let (_t, root) = project();
    std::fs::write(
        root.join("app.md"),
        "# App\n<hick:file path=\"app.py\">\ndef hot():\n    return 1\nhot()\n</hick:file>\n",
    )
    .unwrap();
    let identity = Identity {
        collector: "test".into(),
        version: "1".into(),
        configuration: "function-profile".into(),
        scope: "".into(),
        source_hashes: snapshot(&root).unwrap(),
    };
    let run=dispatch(&root,req(json!({"action":"import","path":".","format":"cprofile-json","raw":report("app.py"),"identity":identity,"labels":["manual"]}))).await.unwrap();
    assert_eq!(run["mappings"]["app.py"]["1"]["path"], "app.md");
    assert_eq!(run["mappings"]["app.py"]["1"]["line"], 3);
    assert!(
        run["sources"]["app.md"]
            .as_str()
            .unwrap()
            .contains("def hot")
    );
    let page = dispatch(
        &root,
        req(json!({"action":"locations","id":run["id"],"limit":1})),
    )
    .await
    .unwrap();
    assert_eq!(page["rows"][0]["total_calls"], 3);
    assert!(page["rows"][0]["samples"].is_null());
    std::fs::write(root.join("app.py"), "edited\n").unwrap();
    assert_eq!(
        store::view(&root, run["id"].as_str().unwrap(), true).unwrap()["source_state"],
        "historical"
    );
}
#[test]
fn browser_generated_code_requires_exact_bytes_or_verified_source_map() {
    let (_t, root) = project();
    let request = req(json!({"action":"browser-start"}));
    let mut record = fresh(&root, &root, &request, "manual-browser").unwrap();
    let raw=json!({"nodes":[{"id":1,"callFrame":{"functionName":"hot","url":format!("file://{}",root.join("app.py").display()),"lineNumber":0,"columnNumber":0,"scriptId":"1"}}],"startTime":0,"endTime":1000,"samples":[1],"timeDeltas":[1000]}).to_string();
    record.report = Some(hick_profile::parse("chrome-cpu", &raw).unwrap());
    let bad = BTreeMap::from([(
        "1".into(),
        browser::Script {
            url: format!("file://{}", root.join("app.py").display()),
            source: Some("transformed bytes".into()),
            ..Default::default()
        },
    )]);
    resolve::bind(&root, &mut record, Some(&bad)).unwrap();
    assert!(record.sources.is_empty());
    let good = BTreeMap::from([(
        "1".into(),
        browser::Script {
            url: format!("file://{}", root.join("app.py").display()),
            source: Some(std::fs::read_to_string(root.join("app.py")).unwrap()),
            ..Default::default()
        },
    )]);
    resolve::bind(&root, &mut record, Some(&good)).unwrap();
    assert!(record.sources.contains_key("app.py"));
}
#[tokio::test]
async fn before_after_comparisons_preserve_revision_changes_and_missing_rows() {
    let (_t, root) = project();
    let mut a = fresh(&root, &root, &req(json!({"action":"run"})), "native").unwrap();
    a.identity.collector = "test".into();
    a.identity.version = "1".into();
    a.identity.configuration = "same workload".into();
    a.report = Some(hick_profile::parse("cprofile-json", &report("app.py")).unwrap());
    a.status = "completed".into();
    store::save(&root, &a).unwrap();
    let mut b = a.clone();
    b.id = "a".repeat(32);
    b.identity
        .source_hashes
        .insert("app.py".into(), "different revision".into());
    b.report.as_mut().unwrap().threads[0].rows.clear();
    store::save(&root, &b).unwrap();
    let comparison = dispatch(
        &root,
        req(json!({"action":"compare","id":a.id,"other":b.id})),
    )
    .await
    .unwrap();
    assert_eq!(comparison["same_sources"], false);
    assert!(comparison["rows"][0]["right"].is_null());
    assert!(comparison["rows"][0]["self_delta"].is_null());
    b.identity.configuration = "different sampling".into();
    store::save(&root, &b).unwrap();
    assert!(
        dispatch(
            &root,
            req(json!({"action":"compare","id":a.id,"other":b.id}))
        )
        .await
        .is_err()
    );
}
#[test]
fn original_recording_rejects_replaced_paths_and_preserves_verified_bytes() {
    use std::io::Read;
    let (_temp, root) = project();
    let mut run = fresh(&root, &root, &req(json!({"action":"attach"})), "process-profile").unwrap();
    run.report = Some(hick_profile::parse("dotnet-heapstat", "Object Bytes Count Type\n4  2  Example").unwrap());
    run.status = "completed".into();
    let directory = store::dir(&root).unwrap().join(&run.id);
    std::fs::create_dir(&directory).unwrap();
    let path = directory.join("heap.gcdump");
    std::fs::write(&path, b"original recording").unwrap();
    store::save(&root, &run).unwrap();
    assert!(original_recording(&root, &run.id).is_err(), "Older records have no verified receipt");

    let receipt = store::record_artifact(&root, &run.id, "heap.gcdump").unwrap();
    run.recording = Some(receipt.clone());
    store::save(&root, &run).unwrap();
    let (metadata, mut download) = original_recording(&root, &run.id).unwrap();
    assert_eq!(metadata, receipt);
    std::fs::write(&path, b"replaced recording").unwrap();
    let mut received = Vec::new();
    download.read_to_end(&mut received).unwrap();
    assert_eq!(received, b"original recording");
    assert!(original_recording(&root, &run.id).is_err());

    #[cfg(unix)]
    {
        let alternative = root.join("matching.gcdump");
        std::fs::write(&alternative, b"original recording").unwrap();
        std::fs::remove_file(&path).unwrap();
        std::os::unix::fs::symlink(&alternative, &path).unwrap();
        assert!(original_recording(&root, &run.id).is_err());
        std::fs::remove_file(&path).unwrap();
        std::fs::remove_dir(&directory).unwrap();
        let replacement = root.join("alias");
        std::fs::create_dir(&replacement).unwrap();
        std::fs::write(replacement.join("heap.gcdump"), b"original recording").unwrap();
        std::os::unix::fs::symlink(&replacement, &directory).unwrap();
        assert!(original_recording(&root, &run.id).is_err());
    }
    run.recording.as_mut().unwrap().name = "../matching.gcdump".into();
    store::save(&root, &run).unwrap();
    assert!(original_recording(&root, &run.id).is_err());
}

#[tokio::test]
async fn heap_comparison_requires_matching_capture_identity_and_metrics() {
    let (_temp, root) = project();
    let mut a = fresh(&root, &root, &req(json!({"action":"attach"})), "process-profile").unwrap();
    a.identity.collector = "dotnet-gcdump".into();
    a.identity.version = "test".into();
    a.identity.configuration = "external process sampling (gc-heap)".into();
    a.identity.scope = "process:csharp:42:start".into();
    a.environment["process_instance"] = json!("fixture-process");
    a.report = Some(hick_profile::parse("dotnet-heapstat", "Object Bytes Count Type\n4  2  Common\n3  1  Before").unwrap());
    a.status = "completed".into();
    store::save(&root, &a).unwrap();
    let mut after = a.clone();
    after.id = "a".repeat(32);
    after.report = Some(hick_profile::parse("dotnet-heapstat", "Object Bytes Count Type\n4  7  Common\n2  1  After").unwrap());
    store::save(&root, &after).unwrap();
    let request = |action, left, right| req(json!({
        "action":action, "id":a.id, "other":"a".repeat(32), "thread":left, "right_thread":right
    }));
    let heap = dispatch(&root, request("compare-heap", 0, 0)).await.unwrap();
    assert_eq!(heap["rows"][0]["frame"]["name"], "Common");
    assert_eq!(heap["rows"][0]["self_delta"], 20.);
    assert!(heap["rows"].as_array().unwrap()[1..].iter().all(|row| row["self_delta"].is_null()));
    let mut search = request("compare-heap", 0, 0);
    search.comparison_filter = Some(" e ".into());
    search.limit = Some(1);
    let first = dispatch(&root, search).await.unwrap();
    assert_eq!(first["total"], 2);
    assert_eq!(first["next"], 1);
    assert_eq!(first["rows"][0]["frame"]["name"], "After");
    let mut search = request("compare-heap", 0, 0);
    search.comparison_filter = Some(" E ".into());
    search.offset = Some(1);
    search.limit = Some(1);
    let last = dispatch(&root, search).await.unwrap();
    assert_eq!(last["rows"][0]["frame"]["name"], "Before");
    assert!(last["next"].is_null());
    assert!(dispatch(&root, request("compare", 0, 0)).await.is_err());
    assert!(dispatch(&root, request("compare-heap", 0, 1)).await.is_err());
    for (mode, status, instance) in [
        ("process-profile", "completed", json!("another-process")),
        ("process-profile", "completed", Value::Null),
        ("import", "completed", json!("fixture-process")),
        ("process-profile", "partial", json!("fixture-process")),
    ] {
        after.mode = mode.into();
        after.status = status.into();
        after.environment["process_instance"] = instance;
        store::save(&root, &after).unwrap();
        assert!(dispatch(&root, request("compare-heap", 0, 0)).await.is_err());
    }
}

#[tokio::test]
async fn unsafe_paths_and_remote_debugger_endpoints_are_refused() {
    let (_t, root) = project();
    assert!(
        dispatch(&root, req(json!({"action":"get","id":"../outside"})))
            .await
            .is_err()
    );
    assert!(
        dispatch(&root, req(json!({"action":"inspect","path":"../"})))
            .await
            .is_err()
    );
    assert!(
        browser::connect("http://example.com:9222", None)
            .await
            .is_err()
    );
    #[cfg(unix)]
    {
        let out = tempfile::tempdir().unwrap();
        std::os::unix::fs::symlink(out.path(), root.join(".hick-cache")).unwrap();
        assert!(store::dir(&root).is_err());
    }
}
#[test]
fn native_profile_report_traversal_and_symlink_escape_are_refused_before_writes() {
    let (_t, root) = project();
    #[cfg(unix)]
    {
        let outside = tempfile::tempdir().unwrap();
        std::os::unix::fs::symlink(outside.path(), root.join("outside")).unwrap();
        let config = json!({"bad":{"argv":["not-run"],"format":"speedscope","report":"outside/new/report.json","collector":"test","version":"1"}});
        std::fs::write(root.join(".hick-profile.json"), config.to_string()).unwrap();
        let request = req(json!({"action":"run","path":".","profile":"bad"}));
        let mut run = fresh(&root, &root, &request, "native").unwrap();
        assert!(native::plan(&root, &root, &request, &mut run).is_err());
        assert!(!outside.path().join("new").exists());
    }
    std::fs::write(root.join(".hick-profile.json"),json!({"bad":{"argv":["not-run"],"format":"speedscope","report":"../outside/report.json","collector":"test","version":"1"}}).to_string()).unwrap();
    let request = req(json!({"action":"run","path":".","profile":"bad"}));
    let mut run = fresh(&root, &root, &request, "native").unwrap();
    assert!(native::plan(&root, &root, &request, &mut run).is_err());
}
#[tokio::test]
async fn profile_manifest_selects_its_own_targets() {
    let (_temp, root) = project();
    std::fs::write(root.join("First.csproj"), "<Project/>").unwrap();
    std::fs::write(root.join("Second.fsproj"), "<Project/>").unwrap();
    let folder = dispatch(&root, req(json!({"action":"inspect","path":"."}))).await.unwrap();
    assert_eq!(folder["profiles"].as_object().unwrap().len(), 2);
    let selected = dispatch(&root, req(json!({"action":"inspect","path":"Second.fsproj"}))).await.unwrap();
    let profiles = selected["profiles"].as_object().unwrap();
    assert_eq!(profiles.len(), 1);
    assert!(profiles.contains_key(".NET sampling: Second.fsproj"));
}
