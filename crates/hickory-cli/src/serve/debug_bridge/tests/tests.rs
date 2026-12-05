use super::*;
use hick_dap::Step;

// Guarantee: docs/guarantees/debugging/source-anchored-observation-reading.md
#[test]
fn agent_action_fixture_uses_opaque_handles_without_display_line_arithmetic() {
    let reading: hick_observe::reading::Reading = serde_json::from_str(include_str!(
        "../../../../../../apps/web/src/debug/fixtures/reading.json"
    ))
    .unwrap();
    let action = json!({"op":"located", "session":"debug-fixture", "location":reading.locations[0].id, "scope":reading.scope, "how":"jump"});
    assert!(action.get("line").is_none());
    let request: Request = serde_json::from_value(action).unwrap();
    match request {
        Request::Located {
            location, scope, ..
        } => {
            assert_eq!(
                reading
                    .resolve(&location, &scope, &reading.source.bytes, Some(7))
                    .unwrap(),
                1
            );
            let mut stale = scope;
            stale.stop = "old-stop".into();
            assert!(
                reading
                    .resolve(&location, &stale, &reading.source.bytes, Some(7))
                    .is_err()
            );
        }
        _ => panic!("expected located action"),
    }
}

#[tokio::test]
async fn pause_interrupts_the_active_start_wait_and_reports_an_adapter_stop() {
    use tokio::io::{AsyncBufReadExt, AsyncReadExt, AsyncWriteExt, BufReader};
    let root = tempfile::tempdir().unwrap();
    let source = "print(1)\n";
    std::fs::write(root.path().join("app.py"), source).unwrap();
    let listener = tokio::net::TcpListener::bind(("127.0.0.1", 0)).await.unwrap();
    let port = listener.local_addr().unwrap().port();
    std::fs::write(root.path().join(".hick-launch.json"), json!({"version":1,"profiles":[
        {"id":"external","name":"External","attach":{"port":port}}
    ]}).to_string()).unwrap();
    let adapter = tokio::spawn(async move {
        let (stream, _) = listener.accept().await.unwrap();
        let (read, mut write) = stream.into_split();
        let mut read = BufReader::new(read);
        loop {
            let mut length = String::new();
            if read.read_line(&mut length).await.unwrap() == 0 { break; }
            let length: usize = length.trim().strip_prefix("Content-Length: ").unwrap().parse().unwrap();
            let mut spacer = String::new();
            read.read_line(&mut spacer).await.unwrap();
            let mut payload = vec![0; length];
            read.read_exact(&mut payload).await.unwrap();
            let packet: Value = serde_json::from_slice(&payload).unwrap();
            let command = packet["command"].as_str().unwrap();
            let body = match command {
                "threads" => json!({"threads":[{"id":7,"name":"worker"}]}),
                "pause" => { assert_eq!(packet["arguments"]["threadId"], 7); json!({}) }
                "stackTrace" => json!({"stackFrames":[],"totalFrames":0}),
                _ => json!({}),
            };
            write.write_all(&hick_dap::protocol::frame(&json!({
                "seq":1,"type":"response","request_seq":packet["seq"],"success":true,"command":command,"body":body
            }))).await.unwrap();
            let event = match command {
                "attach" => Some(json!({"seq":2,"type":"event","event":"initialized"})),
                "pause" => Some(json!({"seq":3,"type":"event","event":"stopped","body":{"reason":"pause","threadId":7}})),
                _ => None,
            };
            if let Some(event) = event { write.write_all(&hick_dap::protocol::frame(&event)).await.unwrap(); }
            if command == "disconnect" { break; }
        }
    });

    let registry = Arc::new(Registry::new());
    let doc = "hick:///app.py";
    let context = registry.launch_context(root.path(), doc, "new", None).unwrap();
    let start = Request::Start {
        function_breakpoints: Vec::new(),
        exception_filters: None,
        exception_filter_options: Vec::new(),
        doc: doc.into(), request_id: Some("start-attached".into()), breakpoints: vec![],
        program: None, project: None, sources: Default::default(), source_test: None,
        source_hash: Some(super::super::source_tests::digest(source.as_bytes())), source_hashes: Default::default(),
        profile: Some(crate::debug_sessions::ProfileSelection {
            id: "external".into(), fingerprint: context.fingerprint(), attach_process: None,
        }),
    };
    let (tx, mut rx) = mpsc::unbounded_channel();
    let launch_registry = registry.clone();
    let launch_root = root.path().to_path_buf();
    let launch_tx = tx.clone();
    let waiting = tokio::spawn(async move { dispatch(&launch_registry, &launch_root, start, &launch_tx).await; });
    let receive = async |rx: &mut mpsc::UnboundedReceiver<Vec<u8>>| -> Value {
        let packet = tokio::time::timeout(Duration::from_secs(5), rx.recv()).await.unwrap().unwrap();
        serde_json::from_slice(&packet[1..]).unwrap()
    };
    let session = loop {
        let message = receive(&mut rx).await;
        assert_ne!(message["event"], "failed", "{message}");
        if message["event"] == "started" {
            assert_eq!(message["can_pause"], true);
            break message["session"].as_str().unwrap().to_owned();
        }
    };
    assert!(!waiting.is_finished(), "Start should still be waiting for a stop");
    tokio::time::timeout(Duration::from_secs(5), dispatch(&registry, root.path(),
        Request::Pause { session: session.clone(), request_id: "pause-attached".into() }, &tx))
        .await.unwrap();
    loop {
        let message = receive(&mut rx).await;
        assert_ne!(message["event"], "failed", "{message}");
        if message["event"] == "stopped" {
            assert_eq!(message["thread"], 7);
            assert_eq!(message["reason"], "pause");
            break;
        }
    }
    waiting.await.unwrap();
    registry.reap(&session).await;
    adapter.await.unwrap();
}
// Guarantee: docs/guarantees/debugging/source-anchored-observation-reading.md
#[cfg(unix)]
#[tokio::test(flavor = "multi_thread")]
async fn real_adapter_relocation_and_stale_actions_share_the_reading() {
    use hick_observe::reading::DebugAnnotation as A;
    let dir = tempfile::tempdir().unwrap();
    std::fs::create_dir(dir.path().join(".git")).unwrap();
    let cache = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../.hick-cache");
    if cache.join("adapters/python/bin/python3").exists() {
        std::os::unix::fs::symlink(cache, dir.path().join(".hick-cache")).unwrap();
    }
    if hick_dap::discover("python", dir.path()).is_none() {
        eprintln!("SKIPPED: install Python adapter with hick dap install python");
        return;
    }
    let source = "# Reading\n<hick:file path=\"main.py\">\nvalue = 1\n\n\ndef count(n):\n    return count(n - 1) if n else n\nprint(count(2))\n</hick:file>\n";
    let path = dir.path().join("demo.md");
    std::fs::write(&path, source).unwrap();
    let registry = Arc::new(Registry::new());
    let out = handle(
        &registry,
        dir.path(),
        Request::Start {
            function_breakpoints: Vec::new(),
            exception_filters: None,
            exception_filter_options: Vec::new(),
            request_id: Some("reading-start".into()),
            source_hash: Some(super::super::source_tests::digest(source.as_bytes())),
            source_hashes: Default::default(),
            source_test: None,
            doc: "hick:///demo.md".into(),
            breakpoints: vec![hick_dap::Breakpoint {
                line: 3,
                condition: None,
                hit_condition: None,
                log_message: None,
            }],
            program: Some("main.py".into()),
            project: None,
            profile: None,
            sources: Default::default(),
        },
    )
    .await;
    let (session, reading) = out
        .iter()
        .find_map(|r| match r {
            Response::Reading { session, reading } => Some((session.clone(), reading.clone())),
            _ => None,
        })
        .unwrap_or_else(|| panic!("missing reading: {out:?}"));
    let requested = reading
        .annotations
        .iter()
        .find(|a| matches!(a.payload, A::BreakpointRequested { .. }))
        .unwrap();
    let bound = reading
        .annotations
        .iter()
        .find(|a| matches!(a.payload, A::BreakpointBound { .. }))
        .unwrap();
    let paused = reading
        .annotations
        .iter()
        .find(|a| matches!(a.payload, A::Paused { .. }))
        .unwrap();
    assert_ne!(requested.location, bound.location);
    assert_eq!(bound.location, paused.location);
    assert_eq!(reading.source.bytes, source.as_bytes());
    let location = paused.location.clone().unwrap();
    let mut wrong_frame = reading.scope.clone();
    wrong_frame.frame = Some(-999);
    assert!(
        registry
            .get(&session)
            .await
            .unwrap()
            .resolve_location(&location, &wrong_frame)
            .await
            .is_err()
    );
    std::fs::write(&path, source.replace("value = 1", "value = 10")).unwrap();
    let changed = handle(
        &registry,
        dir.path(),
        Request::Located {
            session: session.clone(),
            location: location.clone(),
            scope: reading.scope.clone(),
            how: protocol::LocatedAction::Jump,
        },
    )
    .await;
    assert!(changed.iter().any(
        |r| matches!(r, Response::Failed { message, .. } if message.contains("source changed"))
    ));
    std::fs::write(&path, source).unwrap();
    let current = registry.get(&session).await.unwrap();
    let current_stop = *current.stop_generation.lock().await;
    let current_thread = *current.thread_id.lock().await;
    let current_frame = top_frame(&current).await;
    let _ = handle(
        &registry,
        dir.path(),
        Request::Step {
            session: session.clone(),
            how: hick_dap::Step::Over,
            frame: current_frame,
            stop: Some(current_stop),
            thread: current_thread,
            request_id: Some("reading-step".into()),
        },
    )
    .await;
    let stale = handle(
        &registry,
        dir.path(),
        Request::Located {
            session: session.clone(),
            location,
            scope: reading.scope,
            how: protocol::LocatedAction::RunTo,
        },
    )
    .await;
    assert!(stale.iter().any(|r| matches!(r, Response::Failed { .. })));
    registry.reap(&session).await;
}
/// A C# document whose build cannot succeed, and what the client is told.
///
/// The point is the ORDER and the SURVIVAL: the build's own output has to
/// reach the client on the failing path, before the failure, or a person
/// gets "building app.csproj failed" and none of the reasons.
#[tokio::test]
async fn a_failed_build_reaches_the_client_before_the_failure() {
    let dir = tempfile::tempdir().unwrap();
    // A document that generates C# and no project file — the refusal
    // `build` makes without running anything, so this test needs no
    // .NET SDK to be meaningful.
    std::fs::write(
        dir.path().join("a.md"),
        "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n\
             <hick:doc xmlns:hick=\"http://www.hickorydocs.com/1.0\" weave=\"o.md\">\n\
             <hick:file path=\"Program.cs\">\n\
             class Program { static void Main() {} }\n\
             </hick:file>\n\
             </hick:doc>\n",
    )
    .unwrap();

    let registry = Arc::new(Registry::new());
    let responses = handle(
        &registry,
        dir.path(),
        Request::Start {
            function_breakpoints: Vec::new(),
            exception_filters: None,
            exception_filter_options: Vec::new(),
            request_id: Some("failure-start".into()),
            source_hash: Some(super::super::source_tests::digest(
                &std::fs::read(dir.path().join("a.md")).unwrap(),
            )),
            source_hashes: Default::default(),
            source_test: None,
            doc: "hick:///a.md".into(),
            breakpoints: vec![],
            program: None,
            project: None,
            profile: None,
            sources: Default::default(),
        },
    )
    .await;

    // Discovery runs before the build, so on a machine with no
    // netcoredbg the adapter is what is missing and the build never
    // gets a chance to speak. Either way the person is told something
    // they can act on, and that is what is asserted.
    let failure = responses
        .iter()
        .find_map(|r| match r {
            Response::Failed { message, .. } => Some(message.clone()),
            _ => None,
        })
        .expect("a C# document with no project file cannot start");
    assert!(
        failure.contains("no project file") || failure.contains("no debug adapter"),
        "the failure does not say what is missing: {failure}"
    );
    // And it says how to get out of it. Which sentence that is depends on
    // which of the two things was missing, and both are checked by
    // `dap_install`'s drift test — the point here is that a person is
    // never left with only the bad news.
    assert!(
        failure.contains("hick dap install csharp")
            || failure.contains("hick ingest")
            || failure.contains("hick:file"),
        "the failure says what is wrong but not what to do: {failure}"
    );
    // Whatever the build managed to say arrives BEFORE the failure.
    if let Some(build_at) = responses
        .iter()
        .position(|r| matches!(r, Response::Build { .. }))
    {
        let failed_at = responses
            .iter()
            .position(|r| matches!(r, Response::Failed { .. }))
            .unwrap();
        assert!(build_at < failed_at, "the build arrived after the failure");
    }
}
#[test]
fn a_build_line_is_shaped_like_a_transcript_event() {
    // Not because it IS a transcript — nothing here is recorded or
    // compared — but because the client already has a terminal that
    // renders exactly this shape.
    let since = std::time::Instant::now();
    let cmd = build_event(BuildOutput::Cmd("dotnet build".into()), since);
    assert_eq!(cmd["kind"], "cmd");
    assert_eq!(cmd["data"], "dotnet build");
    let out = build_event(BuildOutput::Out("Restored app.csproj".into()), since);
    assert_eq!(out["kind"], "out");
    // Lines arrive without their newline and the terminal needs one.
    assert_eq!(out["data"], "Restored app.csproj\n");
    // A note is this app talking, not the build tool, and it is indented
    // the way the spec writes it.
    let note = build_event(BuildOutput::Note("packages restore into x".into()), since);
    assert_eq!(note["data"], "  packages restore into x\n");
    let exit = build_event(BuildOutput::Exit(1), since);
    assert_eq!(exit["kind"], "exit");
    assert_eq!(exit["code"], 1);
}
// Contract: .hickory-source/frontends/contract.md
#[test]
fn a_document_is_named_in_the_clients_scheme() {
    let folder = tempfile::tempdir().unwrap();
    let root = folder.path();
    std::fs::create_dir(root.join("docs")).unwrap();
    std::fs::write(root.join("docs/a.md"), "source").unwrap();
    assert_eq!(
        resolve(root, "hick:///docs/a.md").unwrap(),
        root.join("docs/a.md").canonicalize().unwrap()
    );
    let literal = "%2F λ?#.py";
    std::fs::write(root.join(literal), "value=1\n").unwrap();
    assert_eq!(
        resolve(root, "hick:///%252F%20%CE%BB%3F%23.py").unwrap(),
        root.join(literal).canonicalize().unwrap()
    );
    assert_eq!(
        resolve(root, literal).unwrap(),
        root.join(literal).canonicalize().unwrap()
    );
    for invalid in [
        "hick:///../outside",
        "hick:///%2e%2e/outside",
        "hick:///bad%",
        "hick:///bad%ZZ",
        "hick:///a?query",
        "hick:///a#fragment",
        "/docs/a.md",
        "file:///etc/passwd",
    ] {
        assert!(resolve(root, invalid).is_err(), "Accepted {invalid}");
    }
    #[cfg(unix)]
    {
        let outside = tempfile::NamedTempFile::new().unwrap();
        std::os::unix::fs::symlink(outside.path(), root.join("escape.py")).unwrap();
        assert!(resolve(root, "hick:///escape.py").is_err());
    }
}
#[test]
fn requests_parse_from_their_frame() {
    let mut frame = vec![CHANNEL_DEBUG];
    frame.extend_from_slice(br#"{"op":"start","doc":"hick:///a.md","breakpoints":[{"line":7}]}"#);
    let request = request_of(&frame).expect("parses");
    match request {
        Request::Start {
            doc,
            breakpoints,
            program,
            project,
            ..
        } => {
            assert!(project.is_none());
            assert_eq!(doc, "hick:///a.md");
            assert_eq!(breakpoints[0].line, 7);
            // Optional fields are absent, not zero.
            assert!(breakpoints[0].condition.is_none());
            // No program named: the session falls back to the first
            // debuggable file, which is what a one-file document wants.
            assert!(program.is_none());
        }
        other => panic!("wrong request: {other:?}"),
    }
}
#[test]
fn a_step_names_the_session_apis_own_verb() {
    let mut frame = vec![CHANNEL_DEBUG];
    frame.extend_from_slice(br#"{"op":"step","session":"dbg-0","how":"drop_frame"}"#);
    match request_of(&frame).expect("parses") {
        Request::Step { how, .. } => assert_eq!(how, Step::DropFrame),
        other => panic!("wrong request: {other:?}"),
    }
}
#[test]
fn a_response_frame_is_tagged_with_the_debug_channel() {
    let frame = frame_of(&Response::Ended {
        session: "dbg-0".into(),
    });
    assert_eq!(frame[0], CHANNEL_DEBUG);
    let value: Value = serde_json::from_slice(&frame[1..]).unwrap();
    assert_eq!(value["event"], "ended");
    assert_eq!(value["session"], "dbg-0");
}
#[test]
fn a_failure_carries_words_rather_than_a_code() {
    // The UI shows this text; a code would need a second table nobody
    // would keep in step.
    let frame = frame_of(&Response::Failed {
        scope_retired: false,
        request_id: None,
        doc: None,
        session: Some("dbg-1".into()),
        message: "that line is prose, not code".into(),
        about: Some("breakpoints".into()),
        lines: vec![4],
        offer_install: None,
    });
    let value: Value = serde_json::from_slice(&frame[1..]).unwrap();
    assert_eq!(value["event"], "failed");
    assert!(value["message"].as_str().unwrap().contains("prose"));
    // And says what it was about, so the app can show it on the
    // breakpoint rather than in a banner that outlives its cause.
    assert_eq!(value["about"], "breakpoints");
    assert_eq!(value["lines"][0], 4);
}
#[test]
fn a_failure_about_nothing_in_particular_carries_no_lines() {
    // `about`/`lines` are omitted rather than sent empty: a UI that keys
    // on their presence should not have to know two spellings of absent.
    let frame = frame_of(&Response::Failed {
        scope_retired: false,
        request_id: None,
        doc: None,
        session: None,
        message: "no such session".into(),
        about: None,
        lines: Vec::new(),
        offer_install: None,
    });
    let value: Value = serde_json::from_slice(&frame[1..]).unwrap();
    assert!(value.get("about").is_none(), "{value}");
    assert!(value.get("lines").is_none(), "{value}");
}
#[test]
fn the_channel_carries_no_way_to_edit_anything() {
    // The isolation guarantee, checked against the protocol itself: if an
    // edit verb ever appears here, this fails.
    let described = describe();
    let requests = described["requests"].as_array().unwrap();
    for request in requests {
        let name = request.as_str().unwrap();
        assert!(
            !name.contains("edit") && !name.contains("write") && !name.contains("save"),
            "the debug channel grew a way to write: {name}"
        );
    }
}
#[cfg(unix)]
#[tokio::test(flavor = "multi_thread")]
#[ignore = "requires debugpy in HICKORY_THREAD_TEST_VENV or target/thread-debug-env"]
async fn real_threads_select_current_stack_and_refuse_stale_scope_without_source_writes() {
    async fn ask(registry: &Arc<Registry>, root: &std::path::Path, value: Value) -> Vec<Value> {
        handle(registry, root, serde_json::from_value(value).unwrap())
            .await
            .into_iter()
            .map(|response| serde_json::to_value(response).unwrap())
            .collect()
    }
    fn event<'a>(rows: &'a [Value], kind: &str) -> &'a Value {
        rows.iter()
            .find(|row| row["event"] == kind)
            .unwrap_or_else(|| panic!("Missing {kind}: {rows:?}"))
    }
    let root = tempfile::tempdir().unwrap();
    std::fs::create_dir(root.path().join(".git")).unwrap();
    let venv = std::env::var_os("HICKORY_THREAD_TEST_VENV")
        .map(PathBuf::from)
        .unwrap_or_else(|| {
            std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../target/thread-debug-env")
        });
    assert!(
        venv.join("bin/python").exists(),
        "Prepare the explicit debugpy test virtualenv first"
    );
    std::os::unix::fs::symlink(
        std::fs::canonicalize(venv).unwrap(),
        root.path().join(".venv"),
    )
    .unwrap();
    let source = "import threading\nready = threading.Event()\nrelease = threading.Event()\ndef worker():\n    marker = 41\n    ready.set()\n    while not release.is_set():\n        marker += 0\n    marker += 1\nthread = threading.Thread(target=worker, name='hickory-worker')\nthread.start()\nready.wait()\nvalue = 7\nrelease.set()\nthread.join()\nprint(value)\n";
    std::fs::write(root.path().join("main.py"), source).unwrap();
    let registry = Arc::new(Registry::new());
    let breakpoint = source
        .lines()
        .position(|line| line == "release.set()")
        .unwrap();
    let started = ask(
        &registry,
        root.path(),
        json!({"op":"start","doc":"hick:///main.py","request_id":"launch-threads","source_hash":super::super::source_tests::digest(source.as_bytes()),"breakpoints":[{"line":breakpoint}]}),
    )
    .await;
    let session = event(&started, "started")["session"]
        .as_str()
        .unwrap()
        .to_owned();
    let stopped = event(&started, "stopped");
    let stop = stopped["stop"].as_u64().unwrap();
    let main = stopped["thread"].as_i64().unwrap();
    let main_frame = stopped["frames"][0]["id"].as_i64().unwrap();
    let live = registry.get(&session).await.unwrap();
    let mut delivered = false;
    let listed = handle_with(
        &registry,
        root.path(),
        serde_json::from_value(json!({"op":"threads","session":session,"request_id":"list-1"}))
            .unwrap(),
        |responses| {
            assert!(
                live.operation.try_lock().is_err(),
                "Response queueing lost the session operation guard"
            );
            assert!(!responses.is_empty());
            delivered = true;
        },
    )
    .await
    .into_iter()
    .map(|response| serde_json::to_value(response).unwrap())
    .collect::<Vec<_>>();
    assert!(delivered);
    let list = event(&listed, "threads");
    assert_eq!(list["stop"], stop);
    assert_eq!(list["selected"], main);
    assert_eq!(list["request_id"], "list-1");
    let worker = list["threads"]
        .as_array()
        .unwrap()
        .iter()
        .find(|thread| thread["name"] == "hickory-worker")
        .unwrap()["id"]
        .as_i64()
        .unwrap();
    assert_ne!(worker, main);
    for (requested, generation) in [(worker, stop - 1), (i64::MAX, stop)] {
        let refused = ask(&registry, root.path(), json!({"op":"select_thread","session":session,"thread":requested,"stop":generation,"request_id":"refused"})).await;
        assert_eq!(event(&refused, "failed")["request_id"], "refused");
        assert_eq!(
            *registry.get(&session).await.unwrap().thread_id.lock().await,
            Some(main)
        );
    }
    let selected = ask(&registry, root.path(), json!({"op":"select_thread","session":session,"thread":worker,"stop":stop,"request_id":"select-worker"})).await;
    let paused = event(&selected, "stopped");
    assert_eq!(paused["thread"], worker);
    let worker_stop = paused["stop"].as_u64().unwrap();
    assert!(worker_stop > stop);
    let worker_frame = paused["frames"]
        .as_array()
        .unwrap()
        .iter()
        .find(|frame| frame["name"] == "worker")
        .unwrap()["id"]
        .as_i64()
        .unwrap();
    assert_eq!(event(&selected, "threads")["request_id"], "select-worker");
    let locals = ask(&registry, root.path(), json!({"op":"state","session":session,"frame":worker_frame,"stop":worker_stop,"thread":worker,"request_id":"worker-locals"})).await;
    let locals = event(&locals, "frame_variables");
    assert_eq!(locals["request_id"], "worker-locals");
    assert_eq!(locals["frame"], worker_frame);
    assert_eq!(locals["thread"], worker);
    assert_eq!(locals["stop"], worker_stop);
    assert!(
        locals["variables"]
            .as_array()
            .unwrap()
            .iter()
            .any(|value| value["name"] == "marker" && value["value"] == "41")
    );
    let foreign = ask(&registry, root.path(), json!({"op":"eval","session":session,"expression":"value","frame":main_frame,"context":"watch","stop":worker_stop,"thread":worker,"request_id":"foreign-frame"})).await;
    assert_eq!(event(&foreign, "failed")["request_id"], "foreign-frame");
    let value = ask(&registry, root.path(), json!({"op":"eval","session":session,"expression":"marker","frame":worker_frame,"context":"watch","stop":worker_stop,"thread":worker,"request_id":"worker-value"})).await;
    let value = event(&value, "value");
    assert_eq!(value["value"], "41");
    assert_eq!(value["stop"], worker_stop);
    assert_eq!(value["thread"], worker);
    assert_eq!(value["frame"], worker_frame);
    assert_eq!(value["request_id"], "worker-value");
    // Contract: .hickory-source/frontends/contract.md. A reported root can
    // expand only under the frame that observed it; descendants join that scope.
    let composite=ask(&registry,root.path(),json!({"op":"eval","session":session,"expression":"{'nested': {'answer': marker}}","frame":worker_frame,"context":"watch","stop":worker_stop,"thread":worker,"request_id":"composite"})).await;
    let reference = event(&composite, "value")["reference"].as_i64().unwrap();
    assert!(reference > 0);
    let unknown=ask(&registry,root.path(),json!({"op":"children","session":session,"reference":i32::MAX,"frame":worker_frame,"stop":worker_stop,"thread":worker,"request_id":"unknown-reference"})).await;
    assert_eq!(event(&unknown, "failed")["request_id"], "unknown-reference");
    assert_eq!(event(&unknown, "failed")["scope_retired"], false);
    let expanded=ask(&registry,root.path(),json!({"op":"children","session":session,"reference":reference,"frame":worker_frame,"stop":worker_stop,"thread":worker,"request_id":"nested-root"})).await;
    let expanded = event(&expanded, "children");
    assert_eq!(expanded["frame"], worker_frame);
    let nested = expanded["variables"]
        .as_array()
        .unwrap()
        .iter()
        .find(|row| {
            row["name"]
                .as_str()
                .is_some_and(|name| name.contains("nested"))
        })
        .unwrap()["variables_reference"]
        .as_i64()
        .unwrap();
    let answer=ask(&registry,root.path(),json!({"op":"children","session":session,"reference":nested,"frame":worker_frame,"stop":worker_stop,"thread":worker,"request_id":"nested-answer"})).await;
    assert!(
        event(&answer, "children")["variables"]
            .as_array()
            .unwrap()
            .iter()
            .any(|row| row["name"]
                .as_str()
                .is_some_and(|name| name.contains("answer"))
                && row["value"] == "41")
    );
    let unscoped=ask(&registry,root.path(),json!({"op":"eval","session":session,"expression":"globals().__setitem__('forbidden_probe', True)","frame":worker_frame,"context":"repl","request_id":"unscoped-effect"})).await;
    assert_eq!(event(&unscoped, "failed")["request_id"], "unscoped-effect");
    let probe=ask(&registry,root.path(),json!({"op":"eval","session":session,"expression":"'forbidden_probe' in globals()","frame":worker_frame,"context":"watch","stop":worker_stop,"thread":worker,"request_id":"probe-absent"})).await;
    assert_eq!(event(&probe, "value")["value"], "False");
    let hash = super::super::source_tests::digest(source.as_bytes());
    let baseline = serde_json::to_value(
        registry
            .get(&session)
            .await
            .unwrap()
            .session
            .breakpoint_statuses(),
    )
    .unwrap();
    for (id, revision, line) in [
        ("wrong-source", "0".repeat(64), breakpoint as u32),
        ("outside-source", hash.clone(), u32::MAX),
    ] {
        let refused=ask(&registry,root.path(),json!({"op":"breakpoints","session":session,"source_hash":revision,"request_id":id,"breakpoints":[{"line":line}]})).await;
        assert_eq!(event(&refused, "failed")["request_id"], id);
        assert_eq!(
            serde_json::to_value(
                registry
                    .get(&session)
                    .await
                    .unwrap()
                    .session
                    .breakpoint_statuses()
            )
            .unwrap(),
            baseline
        );
    }
    std::fs::write(
        root.path().join("main.py"),
        format!("{source}# changed saved bytes\n"),
    )
    .unwrap();
    let changed=ask(&registry,root.path(),json!({"op":"breakpoints","session":session,"source_hash":hash,"request_id":"changed-saved","breakpoints":[{"line":breakpoint}]})).await;
    assert_eq!(event(&changed, "failed")["request_id"], "changed-saved");
    std::fs::write(root.path().join("main.py"), source).unwrap();
    let stale = ask(&registry, root.path(), json!({"op":"eval","session":session,"expression":"marker","frame":worker_frame,"context":"watch","stop":stop,"thread":worker,"request_id":"old-value"})).await;
    assert_eq!(event(&stale, "failed")["request_id"], "old-value");
    let selected = ask(&registry, root.path(), json!({"op":"select_thread","session":session,"thread":main,"stop":worker_stop,"request_id":"select-main"})).await;
    let main_pause = event(&selected, "stopped");
    assert_eq!(main_pause["thread"], main);
    let main_stop = main_pause["stop"].as_u64().unwrap();
    let main_frame = main_pause["frames"]
        .as_array()
        .unwrap()
        .iter()
        .find(|row| row["name"] == "<module>")
        .unwrap()["id"]
        .as_i64()
        .unwrap();
    let retired=ask(&registry,root.path(),json!({"op":"children","session":session,"reference":reference,"frame":main_frame,"stop":main_stop,"thread":main,"request_id":"retired-reference"})).await;
    assert_eq!(event(&retired, "failed")["request_id"], "retired-reference");
    let stale_move=ask(&registry,root.path(),json!({"op":"step","session":session,"how":"continue","stop":worker_stop,"thread":worker,"frame":worker_frame,"request_id":"stale-resume"})).await;
    assert_eq!(event(&stale_move, "failed")["request_id"], "stale-resume");
    let done = ask(
        &registry,
        root.path(),
        json!({"op":"step","session":session,"how":"continue","stop":main_stop,"thread":main,"frame":main_frame,"request_id":"finish-worker"}),
    )
    .await;
    assert!(
        done.iter().any(|row| row["event"] == "finished"),
        "{done:?}"
    );
    assert_eq!(
        std::fs::read_to_string(root.path().join("main.py")).unwrap(),
        source
    );
}

#[cfg(unix)]
#[tokio::test(flavor = "multi_thread")]
#[ignore = "requires debugpy in HICKORY_THREAD_TEST_VENV or target/thread-debug-env"]
async fn real_running_launch_exposes_session_for_stop_and_live_breakpoints() {
    let root = tempfile::tempdir().unwrap();
    std::fs::create_dir(root.path().join(".git")).unwrap();
    let venv = std::env::var_os("HICKORY_THREAD_TEST_VENV")
        .map(PathBuf::from)
        .unwrap_or_else(|| {
            std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../target/thread-debug-env")
        });
    std::os::unix::fs::symlink(
        std::fs::canonicalize(venv).unwrap(),
        root.path().join(".venv"),
    )
    .unwrap();
    let source = "import time\nwhile True:\n    time.sleep(0.01)\n";
    std::fs::write(root.path().join("running.py"), source).unwrap();
    let registry = Arc::new(Registry::new());
    let (tx, mut receiver) = mpsc::unbounded_channel();
    let running = {
        let registry = registry.clone();
        let path = root.path().to_path_buf();
        tokio::spawn(async move {
            dispatch(
                &registry,
                &path,
                serde_json::from_value(
                    json!({"op":"start","doc":"hick:///running.py","request_id":"launch-running","source_hash":super::super::source_tests::digest(source.as_bytes()),"breakpoints":[]}),
                )
                .unwrap(),
                &tx,
            )
            .await;
        })
    };
    let session = tokio::time::timeout(Duration::from_secs(15), async {
        loop {
            let frame = receiver
                .recv()
                .await
                .expect("Debug launch closed before reporting its session");
            let response: Value = serde_json::from_slice(&frame[1..]).unwrap();
            assert_ne!(response["event"], "failed", "{response}");
            if response["event"] == "started" {
                assert_eq!(response["request_id"], "launch-running");
                break response["session"].as_str().unwrap().to_owned();
            }
        }
    })
    .await
    .expect("A running program hid its real session until its first stop");
    let breakpoints = tokio::time::timeout(Duration::from_secs(10), handle(&registry, root.path(), serde_json::from_value(json!({"op":"breakpoints","session":session,"source_hash":super::super::source_tests::digest(source.as_bytes()),"request_id":"live-conditional","breakpoints":[{"line":2,"condition":"False"}]})).unwrap())).await.expect("Live breakpoints waited for the program to stop");
    assert!(
        breakpoints
            .iter()
            .any(|response| matches!(response, Response::Breakpoints { .. })),
        "{breakpoints:?}"
    );
    let ended = tokio::time::timeout(
        Duration::from_secs(10),
        handle(
            &registry,
            root.path(),
            serde_json::from_value(json!({"op":"stop","session":session})).unwrap(),
        ),
    )
    .await
    .expect("Stop could not interrupt the running launch");
    assert!(
        ended
            .iter()
            .any(|response| matches!(response, Response::Ended { .. })),
        "{ended:?}"
    );
    tokio::time::timeout(Duration::from_secs(10), running)
        .await
        .expect("The initial stop waiter survived adapter shutdown")
        .unwrap();
    assert!(registry.get(&session).await.is_err());
    assert_eq!(
        std::fs::read_to_string(root.path().join("running.py")).unwrap(),
        source
    );
}

#[tokio::test(flavor = "multi_thread")]
#[ignore = "requires .NET 10 SDK and netcoredbg on PATH"]
async fn real_csharp_relaunch_rebinds_the_markdown_breakpoint_after_shutdown() {
    let root = tempfile::tempdir().unwrap();
    std::fs::create_dir(root.path().join(".git")).unwrap();
    let document = r#"# Restart a C# program
<hick:file path="app/app.csproj">
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup><TargetFramework>net10.0</TargetFramework><OutputType>Exe</OutputType></PropertyGroup>
</Project>
</hick:file>

<hick:file path="app/Program.cs">
class Program
{
    static void Main()
    {
        int total = 42;
        System.Console.WriteLine(total);
    }
}
</hick:file>
"#;
    let file = root.path().join("restart.md");
    std::fs::write(&file, document).unwrap();
    let line = document.lines().position(|line| line.contains("int total")).unwrap();
    let hash = super::super::source_tests::digest(document.as_bytes());
    let registry = Arc::new(Registry::new());
    let mut previous = None;

    // The UI issues a fresh guarded Start only after the owned Stop response.
    for ticket in ["csharp-first", "csharp-restart"] {
        let request = serde_json::from_value(json!({
            "op": "start", "doc": "hick:///restart.md", "program": "app/Program.cs",
            "request_id": ticket, "source_hash": hash, "breakpoints": [{"line": line}],
        })).unwrap();
        let launch = tokio::time::timeout(Duration::from_secs(60), handle(&registry, root.path(), request))
            .await.expect("C# did not reach its Markdown breakpoint");
        let session = launch.iter().find_map(|response| match response {
            Response::Started { session, request_id, .. } if request_id.as_deref() == Some(ticket) => Some(session.clone()),
            _ => None,
        }).unwrap_or_else(|| panic!("C# launch failed: {launch:?}"));
        assert_ne!(previous.as_ref(), Some(&session));
        assert!(launch.iter().any(|response| matches!(
            response, Response::Stopped { reason, line: Some(actual), .. }
                if reason == "breakpoint" && *actual as usize == line
        )), "{launch:?}");

        for muted in [true, false] {
            let request_id = format!("{ticket}-mute-{muted}");
            let request = serde_json::from_value(json!({
                "op": "mute_breakpoints", "session": session, "muted": muted, "request_id": request_id,
            })).unwrap();
            let reply = tokio::time::timeout(Duration::from_secs(15), handle(&registry, root.path(), request))
                .await.expect("C# breakpoint mute did not finish");
            assert!(reply.iter().any(|response| matches!(
                response, Response::BreakpointsMuted { session: actual, request_id: id, muted: state }
                    if actual == &session && id == &request_id && *state == muted
            )), "{reply:?}");
            assert!(reply.iter().any(|response| matches!(
                response, Response::Breakpoints { breakpoints, .. } if breakpoints.iter().any(|mark|
                    mark.line as usize == line && (mark.message.as_deref() == Some("Breakpoints muted for this session")) == muted)
            )), "{reply:?}");
        }

        let disable = serde_json::from_value(json!({
            "op": "breakpoints", "session": session, "breakpoints": [],
            "request_id": format!("{ticket}-disable"), "source_hash": hash,
        })).unwrap();
        let updated = tokio::time::timeout(Duration::from_secs(15), handle(&registry, root.path(), disable))
            .await.expect("C# breakpoint removal did not finish");
        assert!(updated.iter().any(|response| matches!(
            response, Response::Breakpoints { request_id: Some(id), breakpoints, .. }
                if id == &format!("{ticket}-disable") && breakpoints.is_empty()
        )), "{updated:?}");

        let stop = serde_json::from_value(json!({"op": "stop", "session": session})).unwrap();
        let stopped = tokio::time::timeout(Duration::from_secs(15), handle(&registry, root.path(), stop))
            .await.expect("C# shutdown did not finish");
        assert!(stopped.iter().any(|response| matches!(response, Response::Ended { session: ended } if ended == &session)));
        assert!(registry.get(&session).await.is_err());
        previous = Some(session);
    }
    assert_eq!(std::fs::read_to_string(file).unwrap(), document);
    assert!(!root.path().join("app").exists());
}

#[cfg(unix)]
#[tokio::test(flavor = "multi_thread")]
#[ignore = "requires debugpy in HICKORY_THREAD_TEST_VENV or target/thread-debug-env"]
async fn real_captured_literal_source_round_trips_through_debugpy_without_host_writes() {
    async fn ask(registry: &Arc<Registry>, root: &std::path::Path, value: Value) -> Vec<Value> {
        tokio::time::timeout(
            Duration::from_secs(30),
            handle(registry, root, serde_json::from_value(value).unwrap()),
        )
        .await
        .expect("Captured-source debugger request did not settle")
        .into_iter()
        .map(|response| serde_json::to_value(response).unwrap())
        .collect()
    }
    fn event<'a>(rows: &'a [Value], kind: &str) -> &'a Value {
        rows.iter()
            .find(|row| row["event"] == kind)
            .unwrap_or_else(|| panic!("Missing {kind}: {rows:?}"))
    }
    fn host_entries(root: &std::path::Path) -> Vec<std::ffi::OsString> {
        let mut entries = std::fs::read_dir(root)
            .unwrap()
            .map(|entry| entry.unwrap().file_name())
            .collect::<Vec<_>>();
        entries.sort();
        entries
    }
    let host_root = tempfile::tempdir().unwrap();
    std::fs::create_dir(host_root.path().join(".git")).unwrap();
    let venv = std::env::var_os("HICKORY_THREAD_TEST_VENV")
        .map(PathBuf::from)
        .unwrap_or_else(|| {
            std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join("../../target/thread-debug-env")
        });
    assert!(
        venv.join("bin/python").exists(),
        "Prepare the explicit debugpy test virtualenv first"
    );
    let environment = std::fs::canonicalize(venv).unwrap();
    std::os::unix::fs::symlink(&environment, host_root.path().join(".venv")).unwrap();
    let baseline = host_entries(host_root.path());
    let primary = "literal %2F #.py";
    let distinct = "literal %252F #.py";
    let source = "marker = 41\nmarker += 0\nprint(marker)\n";
    let other = "raise RuntimeError('Wrong captured percent spelling executed')\n";
    let hash = super::super::source_tests::digest(source.as_bytes());
    let mut tree = hick_lang::ProjectTree::default();
    tree.insert(
        primary,
        hick_lang::ProjectEntry::file(source.as_bytes().to_vec()),
    )
    .unwrap();
    tree.insert(
        distinct,
        hick_lang::ProjectEntry::file(other.as_bytes().to_vec()),
    )
    .unwrap();
    let projects = Arc::new(hick_lsp::ProjectContexts::default());
    let capture = "a1b2c3d4e5f60718";
    projects.register(capture, tree).unwrap();
    let uri = hick_lsp::ProjectContexts::source_uri(capture, primary).unwrap();
    let other_uri = hick_lsp::ProjectContexts::source_uri(capture, distinct).unwrap();
    assert_ne!(uri, other_uri);
    assert!(uri.contains("%252F%20%23.py"), "{uri}");
    assert!(other_uri.contains("%25252F%20%23.py"), "{other_uri}");
    let (_, path, context) = projects
        .get(&tower_lsp::lsp_types::Url::parse(&uri).unwrap())
        .unwrap();
    assert_eq!(path, primary);
    assert!(!context.is_materialized());
    let registry = Arc::new(Registry::with_projects(
        projects.clone(),
        host_root.path().to_path_buf(),
    ));
    let started=ask(&registry,host_root.path(),json!({"op":"start","doc":uri,"request_id":"captured-literal-launch","source_hash":hash,"breakpoints":[{"line":1}]})).await;
    let launch = event(&started, "started");
    assert_eq!(launch["doc"], uri);
    assert_eq!(launch["request_id"], "captured-literal-launch");
    assert_eq!(launch["source_hash"], hash);
    let session = launch["session"].as_str().unwrap().to_owned();
    let stopped = event(&started, "stopped");
    let stop = stopped["stop"].as_u64().unwrap();
    let thread = stopped["thread"].as_i64().unwrap();
    let frame = stopped["frames"]
        .as_array()
        .unwrap()
        .iter()
        .find(|frame| frame["name"] == "<module>")
        .unwrap();
    assert_eq!(frame["source"], uri, "{frame}");
    assert_eq!(frame["source_hash"], hash, "{frame}");
    assert_ne!(frame["source"], other_uri);
    assert_eq!(frame["source_line"], 1);
    assert_eq!(stopped["line"], 1);
    let frame_id = frame["id"].as_i64().unwrap();
    let evaluated=ask(&registry,host_root.path(),json!({"op":"eval","session":session,"expression":"marker","context":"watch","frame":frame_id,"stop":stop,"thread":thread,"request_id":"captured-literal-value"})).await;
    let value = event(&evaluated, "value");
    assert_eq!(value["value"], "41");
    assert_eq!(value["stop"], stop);
    assert_eq!(value["thread"], thread);
    assert_eq!(value["frame"], frame_id);
    assert_eq!(value["request_id"], "captured-literal-value");
    let changed=ask(&registry,host_root.path(),json!({"op":"breakpoints","session":session,"source_hash":hash,"request_id":"captured-literal-condition","breakpoints":[{"line":1,"condition":"marker == 41"}]})).await;
    let receipt = event(&changed, "breakpoints");
    assert_eq!(receipt["request_id"], "captured-literal-condition");
    assert_eq!(receipt["source_hash"], hash);
    assert!(
        receipt["breakpoints"]
            .as_array()
            .unwrap()
            .iter()
            .any(|mark| mark["line"] == 1 && mark["state"] == "bound"),
        "{receipt}"
    );
    let ended = ask(
        &registry,
        host_root.path(),
        json!({"op":"stop","session":session}),
    )
    .await;
    assert_eq!(event(&ended, "ended")["session"], session);
    assert!(registry.get(&session).await.is_err());
    assert!(
        !context.is_materialized(),
        "Debugging must not materialize the retained comparison context"
    );
    assert_eq!(
        context.tree.get(primary).unwrap().bytes.as_ref(),
        source.as_bytes()
    );
    assert_eq!(
        context.tree.get(distinct).unwrap().bytes.as_ref(),
        other.as_bytes()
    );
    assert_eq!(host_entries(host_root.path()), baseline);
    assert_eq!(
        std::fs::read_link(host_root.path().join(".venv")).unwrap(),
        environment
    );
    assert!(!host_root.path().join(primary).exists());
    assert!(!host_root.path().join(distinct).exists());
}
#[cfg(unix)]
#[tokio::test]
async fn published_stack_keeps_churning_adapter_ids_bound_to_their_observation() {
    use hick_dap::{Launch, Mapping, Session, Transport};

    let root = tempfile::tempdir().unwrap();
    let path = root.path().join("fixture.py");
    let trace = root.path().join("dap-commands.jsonl");
    std::fs::write(&path, "marker = 41\n").unwrap();
    let adapter = r#"
import json
import sys

trace, source = sys.argv[1:]
seq, stack_reads = 0, 0
top = None

def send(**packet):
    global seq
    seq += 1
    body = json.dumps(dict(packet, seq=seq)).encode()
    sys.stdout.buffer.write(f"Content-Length: {len(body)}\r\n\r\n".encode() + body)
    sys.stdout.buffer.flush()

while line := sys.stdin.buffer.readline():
    size = int(line.split(b":", 1)[1])
    assert sys.stdin.buffer.readline() == b"\r\n"
    request = json.loads(sys.stdin.buffer.read(size))
    command = request["command"]
    args = request.get("arguments") or {}
    with open(trace, "a", encoding="utf-8") as out:
        print(json.dumps([command, args]), file=out)
    body = {}
    if command == "initialize":
        body = {"supportsStepInTargetsRequest": True, "supportsConfigurationDoneRequest": True, "supportsExceptionInfoRequest": True, "supportsSetVariable": True, "supportsSetExpression": True, "supportsModulesRequest": True}
    elif command == "modules":
        assert args == {"startModule": 0, "moduleCount": 512}, args
        body = {"modules": [{"id": "program", "name": "fixture.dll", "symbolStatus": "loaded"}], "totalModules": 513}
    elif command == "exceptionInfo":
        assert args == {"threadId": 7}, args
        body = {"exceptionId": "FixtureError", "breakMode": "always", "details": {"message": "fixture failure"}}
    elif command == "stepInTargets":
        assert args["frameId"] == top, args
        body = {"targets": [{"id": 22, "label": "chosen()"}, {"id": 23, "label": "other()"}]}
    elif command == "stepIn":
        assert args == {"threadId": 8, "targetId": 22}, args
    elif command == "stackTrace":
        stack_reads += 1
        top = 1000 + stack_reads
        body = {"stackFrames": [
            {"id": top, "name": "current", "line": 1, "source": {"path": source}},
            {"id": 0, "name": "caller", "line": 1, "source": {"sourceReference": 91}},
        ], "totalFrames": 2}
    elif command == "threads":
        body = {"threads": [{"id": 7, "name": "first"}, {"id": 8, "name": "second"}]}
    elif command == "scopes":
        assert args["frameId"] in (top, 0), args
        body = {"scopes": [{"name": "Locals", "variablesReference": 10}]}
    elif command == "setExpression":
        assert args == {"frameId": top, "expression": "marker", "value": "marker + 1"}, args
        body = {"value": "84"}
    elif command == "setVariable":
        assert args == {"variablesReference": 10, "name": "marker", "value": "83"}, args
        body = {"value": "83"}
    elif command == "variables":
        assert args["variablesReference"] in (10, 11), args
        body = {"variables": [{"name": "marker", "value": "41", "variablesReference": 11}]}
    elif command == "evaluate":
        assert args["frameId"] == top, args
        body = {"result": "41", "variablesReference": 11}
    elif command == "source":
        assert args["sourceReference"] == 91, args
        body = {"content": "adapter-owned caller", "mimeType": "text/plain"}
    elif command == "setBreakpoints":
        body = {"breakpoints": []}
    send(type="response", request_seq=request["seq"], command=command, success=True, body=body)
    if command == "launch":
        send(type="event", event="initialized")
    elif command == "configurationDone":
        send(type="event", event="stopped",
             body={"reason":"exception", "threadId":7, "allThreadsStopped":True})
    elif command == "stepIn":
        send(type="event", event="stopped",
             body={"reason":"step", "threadId":8, "allThreadsStopped":True})
    elif command == "disconnect":
        break
"#;
    let (session, _) = Session::start_with_sources(
        Launch {
            function_breakpoints: Vec::new(),
            exception_filters: None,
            adapter: vec![
                "python3".into(), "-u".into(), "-c".into(), adapter.into(),
                trace.to_string_lossy().into_owned(), path.to_string_lossy().into_owned(),
            ],
            transport: Transport::Stdio,
            multi_session: false,
            adapter_extra: json!({}),
            program: path.clone(),
            cwd: root.path().to_owned(),
            extra: json!({}),
        },
        Arc::new(Mapping::identity(&path)),
        &[],
        &[],
    )
    .await
    .unwrap();
    let registry = Arc::new(Registry::new());
    let (id, _, _) = registry.register(session, None, vec![]).await.unwrap();

    async fn event(registry: &Arc<Registry>, root: &std::path::Path, request: Value, kind: &str) -> Value {
        let responses = handle(registry, root, serde_json::from_value(request).unwrap())
            .await
            .into_iter()
            .map(|row| serde_json::to_value(row).unwrap())
            .collect::<Vec<_>>();
        responses.iter().find(|row| row["event"] == kind)
            .unwrap_or_else(|| panic!("expected {kind} in {responses:?}")).clone()
    }

    let request = |op: &str| json!({"op":op,"session":id,"request_id":op});
    let wire = || std::fs::read_to_string(&trace).unwrap();
    let stacks = || wire().lines().filter(|line| line.starts_with("[\"stackTrace\"")).count();
    let first = event(&registry, root.path(), request("state"), "stopped").await;
    let first_stop = first["stop"].as_u64().unwrap();
    assert_eq!(first["frames"][0]["id"], 1001);
    assert_eq!(first["exception_stop"], true);
    let exception = |stop, thread| json!({
        "op":"exception_info", "session":id, "stop":stop, "thread":thread, "request_id":"exception",
    });
    let detail = event(&registry, root.path(), exception(first_stop, 7), "exception_info").await;
    assert_eq!(detail["details"]["message"], "fixture failure");
    assert!(first["frames"][0]["source_reference"].is_null());
    assert_eq!(stacks(), 1);
    let modules = event(&registry, root.path(), request("modules"), "modules").await;
    assert_eq!(modules["inventory"]["snapshot"], true);
    assert_eq!(modules["inventory"]["truncated"], true);
    assert_eq!(modules["inventory"]["modules"][0]["symbol_status"], "loaded");
    assert_eq!(stacks(), 1);

    let frame_request = |op: &str, stop, frame| json!({
        "op":op,"session":id,"stop":stop,"thread":7,"frame":frame,"request_id":op,
    });
    let local = event(&registry, root.path(), frame_request("state", first_stop, 1001), "frame_variables").await;
    assert_eq!(local["variables"][0]["value"], "41");
    let mut evaluate = frame_request("eval", first_stop, 1001);
    evaluate["expression"] = json!("marker");
    let value = event(&registry, root.path(), evaluate.clone(), "value").await;
    assert_eq!(value["value"], "41");
    let mut children = frame_request("children", first_stop, 1001);
    children["reference"] = json!(11);
    event(&registry, root.path(), children.clone(), "children").await;
    let mut source = frame_request("source", first_stop, 0);
    source["reference"] = json!(91);
    let received = event(&registry, root.path(), source.clone(), "adapter_source").await;
    assert_eq!(received["content"], "adapter-owned caller");
    assert_eq!(stacks(), 1);

    let second = event(&registry, root.path(), request("state"), "stopped").await;
    let second_stop = second["stop"].as_u64().unwrap();
    assert!(second_stop > first_stop);
    assert_eq!(second["frames"][0]["id"], 1002);
    assert_eq!(second["frames"][1]["id"], 0);
    let before_refusals = wire();
    for mut stale in [evaluate.clone(), children, source.clone()] {
        event(&registry, root.path(), stale.clone(), "failed").await;
        if stale["frame"] == 1001 {
            stale["stop"] = json!(second_stop);
            event(&registry, root.path(), stale, "failed").await;
        }
    }
    assert_eq!(wire(), before_refusals);
    source["stop"] = json!(second_stop);
    event(&registry, root.path(), source, "adapter_source").await;

    let selection = json!({"op":"select_thread","session":id,"stop":second_stop,"thread":8,"request_id":"select"});
    let selected = event(&registry, root.path(), selection, "stopped").await;
    assert_eq!(selected["thread"], 8);
    assert_eq!(selected["exception_stop"], false);
    let before_exception_refusal = wire();
    event(&registry, root.path(), exception(first_stop, 7), "failed").await;
    event(&registry, root.path(), exception(selected["stop"].as_u64().unwrap(), 8), "failed").await;
    assert_eq!(wire(), before_exception_refusal);
    assert!(selected["stop"].as_u64().unwrap() > second_stop);
    assert_eq!(selected["frames"][0]["id"], 1003);
    assert_eq!(stacks(), 3);
    let smart = |request_id: &str, selection: Option<(&str, i64)>| json!({
        "op": "smart_step", "session": id, "stop": selected["stop"], "thread": 8, "frame": 1003,
        "request_id": request_id,
        "selection": selection.map(|(request_id, target)| json!({"request_id": request_id, "target": target})),
    });
    let targets = event(&registry, root.path(), smart("first-list", None), "step_targets").await;
    assert_eq!(targets["targets"][0], json!({"id":22,"label":"chosen()"}));
    event(&registry, root.path(), smart("second-list", None), "step_targets").await;
    let before = wire();
    event(&registry, root.path(), smart("stale", Some(("first-list", 22))), "failed").await;
    event(&registry, root.path(), smart("forged", Some(("second-list", 999))), "failed").await;
    assert_eq!(wire(), before, "unpublished selections never reach the adapter");
    let stepped = event(&registry, root.path(), smart("choose", Some(("second-list", 22))), "stopped").await;
    assert_eq!(stepped["reason"], "step");
    let before = wire();
    event(&registry, root.path(), smart("replayed", Some(("second-list", 22))), "failed").await;
    assert_eq!(wire(), before, "movement retires its target inventory");
    let stop = stepped["stop"].as_u64().unwrap();
    let frame = stepped["frames"][0]["id"].as_i64().unwrap();
    assert_eq!(stepped["variables"][0]["writable_container"], 10);
    let change = |stop, container, name: &str| json!({
        "op": "set_variable", "session": id, "stop": stop, "thread": 8, "frame": frame,
        "request_id": "write-value", "container": container, "name": name, "value": "83",
    });
    event(&registry, root.path(), change(stop, 11, "marker"), "failed").await;
    event(&registry, root.path(), change(stop, 10, "invented"), "failed").await;
    assert_eq!(wire(), before, "only a published container and name pair can be edited");
    let changed = event(&registry, root.path(), change(stop, 10, "marker"), "variable_set").await;
    assert_eq!(changed["variable"]["value"], "83");
    let before = wire();
    event(&registry, root.path(), change(stop, 10, "marker"), "failed").await;
    assert_eq!(wire(), before, "the refreshed pause retires its previous writable values");
    let observed = event(&registry, root.path(), request("state"), "stopped").await;
    let assignment = |stop: Value| json!({
        "op": "set_expression", "session": id, "stop": stop, "thread": 8,
        "frame": observed["frames"][0]["id"], "request_id": "assign-expression",
        "expression": "marker", "value": "marker + 1",
    });
    let before = wire();
    event(&registry, root.path(), assignment(json!(stop)), "failed").await;
    assert_eq!(wire(), before, "expression assignment requires the current observed frame");
    let assigned = event(&registry, root.path(), assignment(observed["stop"].clone()), "variable_set").await;
    assert_eq!(assigned["variable"]["value"], "84");
    assert!(registry.reap(&id).await);
}
