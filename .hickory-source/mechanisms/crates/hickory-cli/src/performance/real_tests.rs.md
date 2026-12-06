<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/performance/real_tests.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-d7fceee591f2"></a>
## `crates/hickory-cli/src/performance/real_tests.rs`

<a id="f-d7fceee591f2-req"></a>
### `req`

Focused opt-in real provider witnesses; never profiles this repository's suite.

The Linux process witness runs a CoreCLR app outside the workspace, checks
that a stale process identity cannot start a recording, and verifies the
process remains alive after the sampling session stops.

<storycode:copy id="f-d7fceee591f2-req">
//! Focused opt-in real provider witnesses; never profiles this repository's suite.
use super::*;
use futures::{SinkExt, StreamExt};
fn req(v: Value) -> Request {
    serde_json::from_value(v).unwrap()
}
</storycode:copy>
<a id="f-d7fceee591f2-finished"></a>
### `finished`

<storycode:copy id="f-d7fceee591f2-finished">
async fn finished(root: &Path, id: &str) -> Value {
    for _ in 0..600 {
        let run = store::view(root, id, true).unwrap();
        if run["status"] != "running" {
            return run;
        }
        tokio::time::sleep(std::time::Duration::from_millis(100)).await;
    }
    panic!("Profile witness timed out")
}
</storycode:copy>
<a id="f-d7fceee591f2-browser_ui_workload_maps_samples_to_original_typescript_and_literate_source"></a>
### `browser_ui_workload_maps_samples_to_original_typescript_and_literate_source`

Run a saved Java file in a scratch workspace whose name exercises JVM filename
quoting. Then package the same program as a runnable JAR above the source-map
size limit and capture it from an ignored build directory. The two busy
threads prove that discovery, arguments, recording export
and thread selection work together. The Java witness checks method search
without a source anchor. The Chrome witness below checks verified anchors when
the runtime supplies a matching source map.

The Go witness imports the CPU recording shipped with Go's compiler tests and
asks `go test` for a fresh memory recording. It checks caller paths and symbol
weights in the selected metrics.
The retained original can still be recovered after opening the lightweight run.

The Go capture witness chooses a test inside a nested package. It checks that
the binary stays in Hickory's cache and that a retained allocation path opens
the Markdown author of the saved test file.

The contention witness captures the same test twice. The blocking profile
finds a caller waiting for a channel receive. The mutex profile finds the
caller releasing a lock that held up another goroutine. In both reports, the
measured delay maps to the saved Markdown that owns the Go source.

<storycode:copy id="f-d7fceee591f2-browser_ui_workload_maps_samples_to_original_typescript_and_literate_source">
#[tokio::test]
#[ignore = "requires Go 1.24 on PATH"]
async fn go_contention_profiles_distinguish_waiters_from_lock_holders() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    std::fs::write(root.join("go.mod"), "module example.org/locks\n\ngo 1.24\n").unwrap();
    let source = r#"package locks
import ("sync"; "testing"; "time")

//go:noinline
func releaseContended(mu *sync.Mutex) {
    time.Sleep(50 * time.Millisecond)
    mu.Unlock()
}

//go:noinline
func waitForSignal(signal <-chan struct{}) { <-signal }

func TestContention(t *testing.T) {
    var mu sync.Mutex
    started, acquired := make(chan struct{}), make(chan struct{})
    mu.Lock()
    go func() {
        close(started)
        mu.Lock()
        mu.Unlock()
        close(acquired)
    }()
    <-started
    releaseContended(&mu)
    <-acquired

    signal := make(chan struct{})
    go func() {
        time.Sleep(50 * time.Millisecond)
        close(signal)
    }()
    waitForSignal(signal)
}
"#;
    let file = "contention_test.go";
    std::fs::write(root.join(file), source).unwrap();
    std::fs::write(root.join("Contention.md"),
        format!("# Contention workload\n<hick:file path=\"{file}\">\n{source}</hick:file>\n")).unwrap();
    let discovery = dispatch(&root, req(json!({"action":"inspect","path":file}))).await.unwrap();
    assert_eq!(discovery["profiles"].as_object().unwrap().len(), 3);

    for (profile, symbol) in [
        ("Go test blocking: .", "example.org/locks.waitForSignal"),
        ("Go test mutex contention: .", "example.org/locks.releaseContended"),
    ] {
        assert_eq!(discovery["profiles"][profile]["accepts_arguments"], true);
        let running = dispatch(&root, req(json!({
            "action":"run", "path":file, "profile":profile,
            "arguments":["-test.run=^TestContention$"], "include_raw":false
        }))).await.unwrap();
        let id = running["id"].as_str().unwrap();
        let run = finished(&root, id).await;
        assert_eq!(run["status"], "completed", "{}", run["error"]);
        assert_eq!(run["source_state"], "current");
        let scopes = run["report"]["threads"].as_array().unwrap();
        assert!(scopes.iter().any(|scope| scope["name"] == "contentions" && scope["unit"] == "count"));
        let (thread, delay) = scopes.iter().enumerate().find(|(_, scope)| scope["name"] == "delay").unwrap();
        assert_eq!(delay["unit"], "seconds");
        let paths = dispatch(&root, req(json!({"action":"call-tree","id":id,"thread":thread}))).await.unwrap();
        let node = paths["tree"]["nodes"].as_array().unwrap().iter()
            .find(|node| node["name"] == symbol && node["inclusive_weight"].as_f64().unwrap() > 0.).unwrap();
        assert_eq!(node["source"]["path"], "Contention.md");
    }
}

#[tokio::test]
#[ignore = "requires Go 1.24 on PATH"]
async fn go_package_heap_capture_maps_callers_to_literate_source() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    std::fs::create_dir(root.join("pkg")).unwrap();
    std::fs::write(root.join("go.mod"), "module example.org/profile\n\ngo 1.24\n").unwrap();
    let source = r#"package workload

import "testing"

var held [][]byte

//go:noinline
func retain() {
    for i := 0; i < 64; i++ { held = append(held, make([]byte, 1<<16)) }
}

func TestSelected(t *testing.T) { retain() }
func TestUnexpected(t *testing.T) { t.Fatal("test selection was lost") }
"#;
    let file = "pkg/heap_test.go";
    std::fs::write(root.join(file), source).unwrap();
    std::fs::write(root.join("Workload.md"),
        format!("# Profile workload\n<hick:file path=\"{file}\">\n{source}</hick:file>\n")).unwrap();

    let inspect = dispatch(&root, req(json!({"action":"inspect","path":file}))).await.unwrap();
    let profile = "Go test heap: pkg";
    assert_eq!(inspect["profiles"][profile]["accepts_arguments"], true);
    let module = dispatch(&root, req(json!({"action":"inspect","path":"go.mod"}))).await.unwrap();
    assert!(module["profiles"].as_object().unwrap().is_empty());
    let started = dispatch(&root, req(json!({
        "action":"run", "path":file, "profile":profile, "include_raw":false,
        "arguments":["-test.run=^TestSelected$", "-test.memprofilerate=1"]
    }))).await.unwrap();
    let id = started["id"].as_str().unwrap();
    let run = finished(&root, id).await;
    assert_eq!(run["status"], "completed", "{run}");
    assert_eq!(run["source_state"], "current");
    assert_eq!(run["identity"]["scope"], "pkg");
    assert_eq!(run["report"]["format"], "pprof");
    assert_eq!(run["environment"]["launch"]["cwd"], root.join("pkg").to_str().unwrap());
    assert!(root.join(".hick-cache/profiles").join(id).join("heap.pprof.test").is_file());
    assert!(!root.join("pkg/workload.test").exists());

    let scopes = run["report"]["threads"].as_array().unwrap();
    let (thread, _) = scopes.iter().enumerate().find(|(_, scope)| scope["name"] == "inuse_space").unwrap();
    let paths = dispatch(&root, req(json!({"action":"call-tree","id":id,"thread":thread}))).await.unwrap();
    let allocation = paths["tree"]["nodes"].as_array().unwrap().iter()
        .find(|node| node["name"] == "example.org/profile/pkg.retain" &&
            node["self_weight"].as_f64().unwrap() > 0.).unwrap();
    assert_eq!(allocation["source"]["path"], "Workload.md");
    let line = allocation["source"]["line"].as_u64().unwrap() as usize;
    let author = run["sources"]["Workload.md"].as_str().unwrap();
    let hotspot = author.lines().nth(line - 1).unwrap();
    assert!(hotspot.contains("func retain") || hotspot.contains("held = append"), "{hotspot}");
}

#[tokio::test]
#[ignore = "requires Go 1.24 with its compiler test fixtures"]
async fn go_pprof_import_retains_cpu_and_heap_metric_call_paths() {
    use base64::Engine;
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    std::fs::write(root.join("hot_test.go"), r#"
package workload

import "testing"

var held [][]byte

//go:noinline
func retain() {
    for i := 0; i < 64; i++ { held = append(held, make([]byte, 1<<16)) }
}

func TestHot(t *testing.T) { retain() }
"#).unwrap();
    let go_root = tokio::process::Command::new("go").args(["env", "GOROOT"]).output().await.unwrap();
    assert!(go_root.status.success());
    let cpu = Path::new(std::str::from_utf8(&go_root.stdout).unwrap().trim())
        .join("src/cmd/compile/internal/test/testdata/pgo/inline/inline_hot.pprof");
    let result = tokio::process::Command::new("go")
        .current_dir(&root)
        .args(["test", "-memprofile=heap.pprof", "hot_test.go"])
        .output().await.unwrap();
    assert!(result.status.success(), "{} {}", String::from_utf8_lossy(&result.stdout),
        String::from_utf8_lossy(&result.stderr));

    for (file, metric, unit, symbol) in [
        (cpu, "cpu", "seconds", ".NS"),
        (root.join("heap.pprof"), "inuse_space", "bytes", ".retain"),
    ] {
        let raw = base64::engine::general_purpose::STANDARD.encode(std::fs::read(file).unwrap());
        let run = dispatch(&root, req(json!({
            "action":"import", "format":"pprof", "raw":raw, "include_raw":false
        }))).await.unwrap();
        assert_eq!(run["status"], "completed");
        assert_eq!(run["source_state"], "unknown");
        assert_eq!(run["report"]["raw"], "");
        let scopes = run["report"]["threads"].as_array().unwrap();
        let (thread, scope) = scopes.iter().enumerate().find(|(_, item)| item["name"] == metric).unwrap();
        assert!(scopes.len() > 1);
        assert_eq!(scope["unit"], unit);
        let tree = dispatch(&root, req(json!({
            "action":"call-tree", "id":run["id"], "thread":thread
        }))).await.unwrap();
        assert!(tree["tree"]["nodes"].as_array().unwrap().iter().any(|node| {
            node["name"].as_str().unwrap().ends_with(symbol)
                && node["parent"].is_number() && node["self_weight"].as_f64().unwrap() > 0.
                && node.get("source").is_none()
        }));
        let evidence = dispatch(&root, req(json!({"action":"evidence","id":run["id"]}))).await.unwrap();
        assert_eq!(evidence["raw"], raw);
    }
}

#[tokio::test]
#[ignore = "requires java, javac, jar and jfr from JDK 21 on PATH"]
async fn java_profiles_capture_source_and_packaged_thread_paths() {
    let temp = tempfile::Builder::new().prefix("java profile, ").tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let path = "Profile Work.java";
    std::fs::write(root.join(path), r#"
class Work {
    static volatile long sink;
    static volatile byte[] allocated;
    static void hot() {
        long end = System.nanoTime() + 2_000_000_000L;
        while (System.nanoTime() < end) {
            if ((sink++ & 2047) == 0) allocated = new byte[4096];
        }
    }
    public static void main(String[] args) throws Exception {
        Thread worker = new Thread(Work::hot, args[0]);
        worker.start();
        hot();
        worker.join();
    }
}
"#).unwrap();

    let target = root.join("target");
    let classes = target.join("classes");
    std::fs::create_dir_all(&classes).unwrap();
    assert!(std::process::Command::new("javac")
        .arg("-d").arg(&classes).arg(root.join(path)).status().unwrap().success());
    std::fs::File::create(classes.join("payload.bin")).unwrap().set_len(9 * 1024 * 1024).unwrap();
    let jar = "target/Profile Work.jar";
    assert!(std::process::Command::new("jar")
        .args(["--create", "--no-compress", "--file"])
        .arg(root.join(jar)).args(["--main-class", "Work", "-C"])
        .arg(&classes).arg(".").status().unwrap().success());

    let folder = dispatch(&root, req(json!({"action":"inspect","path":"."}))).await.unwrap();
    assert!(folder["profiles"].as_object().unwrap().is_empty());
    assert_java_profile(&root, path, "Java Flight Recorder", "samples").await;
    let archived = assert_java_profile(&root, jar, "Java Flight Recorder", "samples").await;
    assert_java_profile(&root, jar, "Java allocation sampling", "bytes").await;
    std::fs::OpenOptions::new().write(true).open(root.join(jar)).unwrap()
        .set_len(1).unwrap();
    let saved = dispatch(&root, req(json!({"action":"get","id":archived["id"]}))).await.unwrap();
    assert_eq!(saved["source_state"], "historical");
}

async fn assert_java_profile(root: &Path, path: &str, recipe: &str, unit: &str) -> Value {
    let file = dispatch(root, req(json!({"action":"inspect","path":path}))).await.unwrap();
    let profile = format!("{recipe}: {path}");
    assert!(file["profiles"].get(&profile).is_some(), "{file}");
    let running = dispatch(root, req(json!({
        "action":"run", "path":path, "profile":profile, "arguments":["my worker"]
    }))).await.unwrap();
    let id = running["id"].as_str().unwrap();
    let run = finished(root, id).await;
    assert_eq!(run["status"], "completed", "{}", run["error"]);
    assert_eq!(run["report"]["format"], "jfr-json");
    assert_eq!(run["source_state"], "current");
    assert_eq!(run["call_tree_available"], true);
    assert!(run["identity"]["source_hashes"][path].is_string());
    let scopes = run["report"]["threads"].as_array().unwrap();
    for name in ["main (", "my worker ("] {
        let (thread, scope) = scopes.iter().enumerate()
            .find(|(_, scope)| scope["name"].as_str().unwrap().starts_with(name)).unwrap();
        assert_eq!(scope["unit"], unit);
        let tree = dispatch(root, req(json!({
            "action":"call-tree", "id":id, "thread":thread
        }))).await.unwrap();
        assert!(tree["tree"]["nodes"].as_array().unwrap().iter().any(|node| {
            node["name"] == "Work.hot()V" && node["parent"].is_number()
                && node["self_weight"].as_f64().unwrap() > 0.
                && node["member_query"] == "hot" && node.get("source").is_none()
        }));
    }
    run
}

#[tokio::test]
#[ignore = "requires Chrome and Node; records a real TypeScript UI workload with an inline source map"]
async fn browser_ui_workload_maps_samples_to_original_typescript_and_literate_source() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let chrome = tempfile::tempdir().unwrap();
    let source = "function hot(n: number): number {\n    let value = 0;\n    for (let i = 0; i < n; i++) value += Math.sqrt(i);\n    return value;\n}\ndocument.querySelector('#work')!.addEventListener('click', () => {\n    const end = performance.now() + 250;\n    while (performance.now() < end) hot(10000);\n});\n";
    std::fs::write(root.join("app.ts"), source).unwrap();
    std::fs::write(
        root.join("app.md"),
        format!("# Profile fixture\n<hick:file path=\"app.ts\">\n{source}</hick:file>\n"),
    )
    .unwrap();
    let typescript = std::env::var("HICK_PROFILE_TYPESCRIPT")
        .expect("Set HICK_PROFILE_TYPESCRIPT to installed typescript module path");
    let script = "const fs=require('fs'),ts=require(process.argv[1]);const source=fs.readFileSync(process.argv[2],'utf8');fs.writeFileSync(process.argv[3],ts.transpileModule(source,{fileName:'app.ts',compilerOptions:{target:ts.ScriptTarget.ES2022,inlineSourceMap:true,inlineSources:true}}).outputText);";
    let status = std::process::Command::new("node")
        .args([
            "-e",
            script,
            &typescript,
            root.join("app.ts").to_str().unwrap(),
            root.join("app.js").to_str().unwrap(),
        ])
        .status()
        .unwrap();
    assert!(status.success());
    std::fs::write(
        root.join("index.html"),
        "<button id='work'>Run workload</button><script src='app.js'></script>",
    )
    .unwrap();
    let mut child = tokio::process::Command::new(
        std::env::var("HICK_PROFILE_CHROME").unwrap_or_else(|_| "google-chrome".into()),
    )
    .args([
        "--headless",
        "--no-sandbox",
        "--disable-gpu",
        "--remote-debugging-port=0",
        &format!("--user-data-dir={}", chrome.path().display()),
        &format!("file://{}", root.join("index.html").display()),
    ])
    .stdout(std::process::Stdio::null())
    .stderr(std::process::Stdio::null())
    .kill_on_drop(true)
    .spawn()
    .unwrap();
    let mut port = String::new();
    for _ in 0..100 {
        if let Ok(text) = std::fs::read_to_string(chrome.path().join("DevToolsActivePort")) {
            port = text.lines().next().unwrap().into();
            break;
        }
        tokio::time::sleep(std::time::Duration::from_millis(100)).await;
    }
    assert!(!port.is_empty());
    let url = format!("http://127.0.0.1:{port}");
    let start=dispatch(&root,req(json!({"action":"browser-start","path":".","url":url,"selector":"index.html","labels":["manual"]}))).await.unwrap();
    let list: Value = reqwest::get(format!("{url}/json/list"))
        .await
        .unwrap()
        .json()
        .await
        .unwrap();
    let page = list
        .as_array()
        .unwrap()
        .iter()
        .find(|p| p["type"] == "page")
        .unwrap();
    let (mut socket, _) =
        tokio_tungstenite::connect_async(page["webSocketDebuggerUrl"].as_str().unwrap())
            .await
            .unwrap();
    socket.send(tokio_tungstenite::tungstenite::Message::Text(json!({"id":1,"method":"Runtime.evaluate","params":{"expression":"document.querySelector('#work').click()","returnByValue":true}}).to_string())).await.unwrap();
    loop {
        let message = socket.next().await.unwrap().unwrap();
        if message.is_text() {
            let v: Value = serde_json::from_str(message.to_text().unwrap()).unwrap();
            if v["id"] == 1 {
                assert!(v.get("error").is_none());
                break;
            }
        }
    }
    socket.close(None).await.unwrap();
    dispatch(&root, req(json!({"action":"stop","id":start["id"]})))
        .await
        .unwrap();
    let run = finished(&root, start["id"].as_str().unwrap()).await;
    assert_eq!(run["status"], "completed", "{run}");
    let rows = run["report"]["threads"][0]["rows"].as_array().unwrap();
    let hot = rows
        .iter()
        .find(|r| r["frame"]["name"] == "hot")
        .expect("Workload hotspot must be sampled");
    assert!(hot["self_weight"].as_f64().unwrap() > 0.);
    assert_eq!(hot["frame"]["file"], "app.ts");
    assert!(hot["total_calls"].is_null());
    let line = hot["frame"]["line"].as_u64().unwrap().to_string();
    assert_eq!(run["mappings"]["app.ts"][&line]["path"], "app.md");
    let tree = dispatch(&root, req(json!({"action":"call-tree","id":run["id"],"thread":0})))
        .await
        .unwrap();
    assert!(tree["tree"]["nodes"].as_array().unwrap().iter().any(|node| {
        node["name"] == "hot"
            && node["source"]["path"] == "app.md"
            && node["source"]["line"] == run["mappings"]["app.ts"][&line]["line"]
    }));
    assert!(run.get("frame_sources").is_none());
    assert!(
        run["sources"]["app.md"]
            .as_str()
            .unwrap()
            .contains("function hot")
    );
    child.kill().await.unwrap();
    println!("Real V8 samples mapped through TypeScript source maps to the literate document");
}
</storycode:copy>
<a id="f-d7fceee591f2-confined_python_profile_reuses_existing_provider_and_captures_function_calls"></a>
### `confined_python_profile_reuses_existing_provider_and_captures_function_calls`

<storycode:copy id="f-d7fceee591f2-confined_python_profile_reuses_existing_provider_and_captures_function_calls">
#[tokio::test]
#[ignore = "requires the supported cell sandbox and CPython"]
async fn confined_python_profile_reuses_existing_provider_and_captures_function_calls() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let path = root.join("app.md");
    std::fs::write(&path,"# Profile\n<hick:file path=\"app.py\">\ndef hot():\n    return sum(range(10000))\nfor _ in range(3):\n    hot()\n</hick:file>\n").unwrap();
    let run = dispatch(
        &root,
        req(json!({"action":"capture-python","path":"app.md"})),
    )
    .await
    .unwrap();
    assert_eq!(run["status"], "completed", "{run}");
    let rows = run["report"]["threads"][0]["rows"].as_array().unwrap();
    let hot = rows.iter().find(|r| r["frame"]["name"] == "hot").unwrap();
    assert_eq!(hot["total_calls"], 3);
    assert_eq!(hot["frame"]["file"], "app.md");
    assert!(run["environment"]["runtime_run"].is_string());
}

</storycode:copy>
<a id="f-d7fceee591f2-node_collector_profile_runs_an_automated_workload_and_keeps_real_samples"></a>
### `node_collector_profile_runs_an_automated_workload_and_keeps_real_samples`

<storycode:copy id="f-d7fceee591f2-node_collector_profile_runs_an_automated_workload_and_keeps_real_samples">
#[tokio::test]
#[ignore = "requires Node; runs a tiny native collector profile and verifies exact source mapping"]
async fn node_collector_profile_runs_an_automated_workload_and_keeps_real_samples() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let source = "function hot(n) { let v=0; for(let i=0;i<n;i++) v+=Math.sqrt(i); return v; }\nconst end=Date.now()+150; while(Date.now()<end) hot(10000);\n";
    std::fs::write(root.join("app.js"), source).unwrap();
    std::fs::write(
        root.join("app.md"),
        format!("# Native profile\n<hick:file path=\"app.js\">\n{source}</hick:file>\n"),
    )
    .unwrap();
    std::fs::write(root.join(".hick-profile.json"),json!({"node-workload":{"argv":["node","--cpu-prof","--cpu-prof-dir={root}/.hick-cache/profiles/{run}","--cpu-prof-name=run.cpuprofile","app.js"],"format":"chrome-cpu","report":".hick-cache/profiles/{run}/run.cpuprofile","collector":"node-v8","version_argv":["node","--version"]}}).to_string()).unwrap();
    let start = dispatch(
        &root,
        req(json!({"action":"run","path":".","profile":"node-workload","labels":["automated"]})),
    )
    .await
    .unwrap();
    let run = finished(&root, start["id"].as_str().unwrap()).await;
    assert_eq!(run["status"], "completed", "{run}");
    assert_eq!(run["source_changed"], false);
    let hot = run["report"]["threads"][0]["rows"]
        .as_array()
        .unwrap()
        .iter()
        .find(|r| r["frame"]["name"] == "hot")
        .unwrap();
    assert_eq!(hot["frame"]["file"], "app.js");
    assert!(hot["samples"].as_u64().unwrap() > 0);
    assert!(hot["total_calls"].is_null());
    assert_eq!(run["mappings"]["app.js"]["1"]["path"], "app.md");
}

</storycode:copy>
<a id="f-d7fceee591f2-dotnet_collector_preserves_sampled_scopes_and_unresolved_symbols"></a>
### `dotnet_collector_preserves_sampled_scopes_and_unresolved_symbols`

Start from a nested source file with no profile configuration or prebuilt app.
The saved report must contain frames from the application and preserve sampling
semantics without inventing exact call counts.

The managed test witness chooses the .NET 10 target in Release, selects one
xUnit test, and checks for its hot method in the trace. A conditional branch
fails the test if MSBuild produced another target or configuration. A second test fails if test selection is lost. The VSTest receipt establishes that exactly one test ran. Match the launched
host ID to the recorded process. A complete trace contains the test's hot
method. A collector warning about damaged stacks must produce a partial report.

The service witness starts actual Go profiling handlers on an ephemeral
loopback port. The heap and allocation profiles identify a retained allocation.
The timed contention profiles distinguish the waiter and lock holder. External
service profiles preserve original bytes and leave source identity unknown. Separate HTTP fixtures check the CPU request duration,
the measured interval, and the cancelled history item when Hickory closes a
request before the service sends a response.

The Java attach witness starts a JVM that already records a baseline. It selects
the JVM through the provider and process APIs, checks that the stopped profile
contains CPU samples and sampled allocation bytes for the busy method, and
confirms that both the JVM and its
baseline recording survive. The workspace path has a space and a comma to
exercise the diagnostic command's filename handling.

<storycode:copy id="f-d7fceee591f2-dotnet_collector_preserves_sampled_scopes_and_unresolved_symbols">
#[cfg(unix)]
#[tokio::test]
#[ignore = "requires .NET 10, dotnet-trace and the xUnit/VSTest test packages"]
async fn dotnet_test_profiler_samples_the_selected_vstest_host() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let manifest = r#"
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <TargetFrameworks>net10.0;net8.0</TargetFrameworks>
    <IsTestProject>true</IsTestProject>
    <NuGetAudit>false</NuGetAudit>
  </PropertyGroup>
  <ItemGroup>
    <PackageReference Include="Microsoft.NET.Test.Sdk" Version="18.0.1" />
    <PackageReference Include="xunit" Version="2.9.3" />
    <PackageReference Include="xunit.runner.visualstudio" Version="3.1.5" />
  </ItemGroup>
</Project>
"#;
    let code = r#"
using System;
using System.Diagnostics;
using System.Runtime.CompilerServices;
using Xunit;

public class Work {
    [MethodImpl(MethodImplOptions.NoInlining)]
    static double Hot(int n) {
        double value = 0;
        for (int i = 0; i < n; i++) value += Math.Sqrt(i);
        return value;
    }

    [Fact]
    public void Selected() => RunHot();

    static void RunHot() {
#if DEBUG || !NET10_0
        throw new Exception("The selected framework or build configuration was lost");
#else
        var time = Stopwatch.StartNew();
        double value = 0;
        while (time.ElapsedMilliseconds < 1800) value += Hot(10000);
        Assert.True(value > 0);
#endif
    }

    [Fact]
    public void Unselected() { throw new Exception("Test selection was lost"); }
}
"#;
    let author = format!("# Profile a saved test\n<hick:file path=\"Work.Tests.csproj\">\n{manifest}</hick:file>\n<hick:file path=\"Work.cs\">\n{code}</hick:file>\n");
    std::fs::write(root.join("Work.Tests.csproj"), manifest).unwrap();
    std::fs::write(root.join("Work.cs"), code).unwrap();
    std::fs::write(root.join("Work.md"), &author).unwrap();
    let profile = ".NET test sampling: Work.Tests.csproj (net10.0)";
    let inspect = dispatch(&root, req(json!({"action":"inspect","path":"Work.cs"}))).await.unwrap();
    assert_eq!(inspect["profiles"][profile]["collector"], "dotnet-trace");
    assert_eq!(inspect["profiles"][profile]["configurations"], json!(["Debug", "Release"]));
    assert!(inspect["profiles"].get(".NET test sampling: Work.Tests.csproj (net8.0)").is_some());
    let analysis = crate::serve::source_tests::Request {
        path: "Work.md".into(),
        source: author,
        project_entry: None,
        sources: BTreeMap::new(),
        capture: false,
    };
    let facts = crate::serve::source_tests::scan(&root, &analysis).unwrap();
    let candidate = facts.candidates.iter().find(|test| test.name.ends_with("Selected")
        && !test.name.ends_with("Unselected")).unwrap();
    let request = json!({
        "action":"run", "path":"Work.cs", "profile":profile, "configuration":"Release", "include_raw":false,
        "source_test": {
            "version":1, "input":{"kind":"saved"}, "analysis":analysis,
            "fingerprint":facts.fingerprint, "candidate_id":candidate.id,
            "selection":{"kind":"name_filter"}
        }
    });
    let running = dispatch(&root, req(request.clone())).await.unwrap();
    let run = finished(&root, running["id"].as_str().unwrap()).await;
    assert!(matches!(run["status"].as_str(), Some("completed" | "partial")),
        "error={} output={}", run["error"], run["output"]);
    assert_eq!(run["call_tree_available"], true);
    assert_eq!(run["environment"]["launch"]["framework"], "net10.0");
    assert_eq!(run["environment"]["launch"]["configuration"], "Release");
    let identity: Value = serde_json::from_str(run["identity"]["configuration"].as_str().unwrap()).unwrap();
    assert_eq!(identity["framework"], "net10.0");
    assert_eq!(identity["configuration"], "Release");
    assert_eq!(identity["source_test"]["method"], "Selected");
    let output = run["output"].as_str().unwrap();
    let receipts: Vec<Value> = output.lines().filter_map(|line| serde_json::from_str(line).ok()).collect();
    assert!(receipts.iter().any(|record| record["kind"] == "finished" && record["executed"] == 1 && record["failed"] == 0));
    let pid = receipts.iter().find(|record| record["kind"] == "profile-host").unwrap()["processId"].as_u64().unwrap();
    let report = &run["report"];
    let scopes = report["threads"].as_array().unwrap();
    assert!(scopes.iter().any(|scope| scope["measured_weight"].as_f64().unwrap() > 0.));
    let raw: Value = serde_json::from_str(report["raw"].as_str().unwrap()).unwrap();
    assert!(raw["shared"]["frames"].as_array().unwrap().iter().any(|frame|
        frame["name"].as_str().is_some_and(|name| name.contains(&format!("({pid})")))));
    if run["status"] == "completed" {
        assert!(scopes.iter().any(|scope| scope["rows"].as_array().unwrap().iter().any(|row| {
            let name = row["frame"]["name"].as_str().unwrap();
            name.contains("Work") && name.contains("Hot") && row["inclusive_weight"].as_f64().unwrap() > 0.
        })));
    } else {
        assert!(report["limitations"].as_array().unwrap().iter().any(|note|
            note.as_str().is_some_and(|note| note.contains("incomplete stack data"))));
    }
    let changed = code.replace("Selected() =>", "Renamed() =>");
    std::fs::write(root.join("Work.cs"), changed).unwrap();
    let refused = dispatch(&root, req(request)).await.unwrap_err();
    assert!(refused.to_string().contains("changed"), "{refused}");
    assert_eq!(store::list(&root).unwrap()["total"], 1);

}

#[tokio::test]
async fn service_cpu_profile_requests_duration_and_saves_measured_interval() {
    use std::io::Write;
    use tokio::io::{AsyncBufReadExt, AsyncWriteExt};

    // A pprof protobuf with a cpu/nanoseconds sample type and a one-second duration.
    let proto = [
        0x0a, 4, 8, 1, 16, 2, 0x32, 0, 0x32, 3, b'c', b'p', b'u',
        0x32, 11, b'n', b'a', b'n', b'o', b's', b'e', b'c', b'o', b'n', b'd', b's',
        0x50, 0x80, 0x94, 0xeb, 0xdc, 3,
    ];
    let mut encoder = flate2::write::GzEncoder::new(Vec::new(), flate2::Compression::default());
    encoder.write_all(&proto).unwrap();
    let bytes = encoder.finish().unwrap();
    let listener = tokio::net::TcpListener::bind("127.0.0.1:0").await.unwrap();
    let origin = format!("http://{}", listener.local_addr().unwrap());
    let (finish_response, wait_for_release) = tokio::sync::oneshot::channel();
    let responder = tokio::spawn(async move {
        let (socket, _) = listener.accept().await.unwrap();
        let mut socket = tokio::io::BufReader::new(socket);
        let mut request = String::new();
        socket.read_line(&mut request).await.unwrap();
        assert_eq!(request, "GET /debug/pprof/profile?seconds=1 HTTP/1.1\r\n");
        wait_for_release.await.unwrap();
        let headers = format!("HTTP/1.1 200 OK\r\nContent-Length: {}\r\nConnection: close\r\n\r\n", bytes.len());
        socket.write_all(headers.as_bytes()).await.unwrap();
        socket.write_all(&bytes).await.unwrap();
    });
    let root = tempfile::tempdir().unwrap();
    let running = dispatch(root.path(), req(json!({
        "action":"endpoint-start", "language":"go", "profile":"cpu", "url":origin, "seconds":1
    }))).await.unwrap();
    let id = running["id"].as_str().unwrap();
    assert_eq!(running["status"], "running");
    assert_eq!(store::list(root.path()).unwrap()["runs"][0]["id"], id);
    finish_response.send(()).unwrap();
    responder.await.unwrap();
    let run = finished(root.path(), id).await;
    assert_eq!(run["source_changed"], false);
    assert_eq!(run["status"], "completed");
    assert_eq!(run["source_state"], "unknown");
    assert_eq!(run["report"]["threads"][0]["aggregation"], "pprof:cpu");
    assert_eq!(run["report"]["threads"][0]["unit"], "seconds");
    assert_eq!(run["report"]["threads"][0]["interval_end"], 1.0);
}

#[tokio::test]
async fn stopping_service_capture_closes_request_and_records_no_measurements() {
    use std::time::Duration;
    use tokio::io::{AsyncBufReadExt, AsyncReadExt};

    let listener = tokio::net::TcpListener::bind("127.0.0.1:0").await.unwrap();
    let origin = format!("http://{}", listener.local_addr().unwrap());
    let (entered, received) = tokio::sync::oneshot::channel();
    let responder = tokio::spawn(async move {
        let (socket, _) = listener.accept().await.unwrap();
        let mut socket = tokio::io::BufReader::new(socket);
        let mut request = String::new();
        socket.read_line(&mut request).await.unwrap();
        assert_eq!(request, "GET /debug/pprof/profile?seconds=30 HTTP/1.1\r\n");
        entered.send(()).unwrap();
        tokio::time::timeout(Duration::from_secs(5), socket.read_to_end(&mut Vec::new()))
            .await.expect("cancellation left the HTTP connection open").unwrap();
    });
    let root = tempfile::tempdir().unwrap();
    let started = dispatch(root.path(), req(json!({
        "action":"endpoint-start", "language":"go", "profile":"cpu", "url":origin, "seconds":30
    }))).await.unwrap();
    assert_eq!(started["status"], "running");
    let id = started["id"].as_str().unwrap();
    tokio::time::timeout(Duration::from_secs(5), received).await.unwrap().unwrap();

    let stop = dispatch(root.path(), req(json!({"action":"stop","id":id}))).await.unwrap();
    assert_eq!(stop["status"], "stopping");
    responder.await.unwrap();
    let run = finished(root.path(), id).await;
    assert_eq!(run["status"], "cancelled");
    assert_eq!(run["environment"]["stop_requested"], true);
    assert_eq!(run["source_changed"], false);
    assert_eq!(run["source_state"], "unknown");
    assert!(run["report"].is_null());
    assert!(run["error"].is_null());
}

#[tokio::test]
#[ignore = "requires Go; profiles a local service with genuine pprof handlers"]
async fn go_service_profiles_captures_heap_allocations_and_contention() {
    use std::time::Duration;
    use tokio::io::{AsyncBufReadExt, AsyncReadExt, AsyncWriteExt};

    let workspace = tempfile::tempdir().unwrap();
    let root = workspace.path().canonicalize().unwrap();
    let file = root.join("service.go");
    std::fs::write(&file, r#"
package main
import (
    "fmt"
    "log"
    "net"
    "net/http"
    _ "net/http/pprof"
    "runtime"
    "sync"
    "time"
)
var retained []byte
//go:noinline
func allocate() []byte { return make([]byte, 8<<20) }
//go:noinline
func hold(lock *sync.Mutex, entered chan struct{}) {
    lock.Lock()
    close(entered)
    time.Sleep(20*time.Millisecond)
    lock.Unlock()
}
//go:noinline
func waitForUnlock(lock *sync.Mutex) {
    lock.Lock()
    lock.Unlock()
}
func main() {
    runtime.SetBlockProfileRate(1)
    runtime.SetMutexProfileFraction(1)
    listener, err := net.Listen("tcp4", "127.0.0.1:0")
    if err != nil { log.Fatal(err) }
    fmt.Println("http://" + listener.Addr().String())
    http.HandleFunc("/retain", func(w http.ResponseWriter, r *http.Request) {
        retained = allocate()
        runtime.GC()
        w.WriteHeader(http.StatusNoContent)
    })
    http.HandleFunc("/contend", func(w http.ResponseWriter, r *http.Request) {
        var lock sync.Mutex
        entered := make(chan struct{})
        go hold(&lock, entered)
        <-entered
        waitForUnlock(&lock)
        w.WriteHeader(http.StatusNoContent)
    })
    log.Fatal(http.Serve(listener, nil))
}
"#).unwrap();
    let program = root.join(if cfg!(windows) { "profile-service.exe" } else { "profile-service" });
    let build = tokio::process::Command::new("go")
        .args(["build", "-o"]).arg(&program).arg(&file)
        .env("GOWORK", "off").output().await.unwrap();
    assert!(build.status.success(), "{}", String::from_utf8_lossy(&build.stderr));
    let mut service = tokio::process::Command::new(program)
        .stdout(std::process::Stdio::piped()).kill_on_drop(true).spawn().unwrap();
    let mut lines = tokio::io::BufReader::new(service.stdout.take().unwrap()).lines();
    let origin = tokio::time::timeout(Duration::from_secs(10), lines.next_line())
        .await.unwrap().unwrap().unwrap();

    let providers = dispatch(&root, req(json!({"action":"endpoint-providers"}))).await.unwrap();
    assert!(providers["providers"].as_array().unwrap().iter().any(|provider|
        provider["language"] == "go" && provider["profiles"].as_array().unwrap().len() == 5));
    for invalid in ["http://192.0.2.1:6060", "http://localhost:6060", "http://127.0.0.1:6060/file"] {
        let result = dispatch(&root, req(json!({
            "action":"endpoint-capture", "language":"go", "profile":"heap", "url":invalid
        }))).await;
        assert!(result.unwrap_err().to_string().contains("loopback HTTP origin"));
    }
    let redirect = tokio::net::TcpListener::bind("127.0.0.1:0").await.unwrap();
    let redirect_origin = format!("http://{}", redirect.local_addr().unwrap());
    let destination = format!("{origin}/debug/pprof/heap");
    let responder = tokio::spawn(async move {
        let (mut socket, _) = redirect.accept().await.unwrap();
        let mut request = [0; 1024];
        socket.read(&mut request).await.unwrap();
        socket.write_all(format!(
            "HTTP/1.1 302 Found\r\nLocation: {destination}\r\nContent-Length: 0\r\nConnection: close\r\n\r\n"
        ).as_bytes()).await.unwrap();
    });
    let redirected = dispatch(&root, req(json!({
        "action":"endpoint-capture", "language":"go", "profile":"heap", "url":redirect_origin
    }))).await.unwrap_err();
    assert!(redirected.to_string().contains("HTTP 302"));
    responder.await.unwrap();
    assert_eq!(store::list(&root).unwrap()["total"], 0);
    let client = reqwest::Client::builder().no_proxy().build().unwrap();
    let response = client.get(format!("{origin}/retain")).send().await.unwrap();
    assert_eq!(response.status().as_u16(), 204);
    for (profile, expected) in [("heap", "pprof:inuse_space"), ("allocations", "pprof:alloc_space")] {
        let run = dispatch(&root, req(json!({
            "action":"endpoint-capture", "language":"go", "profile":profile, "url":origin
        }))).await.unwrap();
        assert_eq!(run["status"], "completed");
        assert_eq!(run["source_state"], "unknown");
        assert!(run["mappings"].as_object().unwrap().is_empty());
        let report = &run["report"];
        assert!(report["raw"].as_str().is_some_and(|raw| !raw.is_empty()));
        let preferred = run["environment"]["preferred_scope"].as_u64().unwrap() as usize;
        let scope = &report["threads"][preferred];
        assert_eq!(scope["aggregation"], expected);
        assert_eq!(scope["unit"], "bytes");
        assert!(scope["rows"].as_array().unwrap().iter().any(|row|
            row["frame"]["name"] == "main.allocate" && row["inclusive_weight"].as_f64().unwrap() > 0.));
    }
    for (profile, symbol) in [("blocking", "main.waitForUnlock"), ("mutex", "main.hold")] {
        let running = dispatch(&root, req(json!({
            "action":"endpoint-start", "language":"go", "profile":profile, "url":origin, "seconds":1
        }))).await.unwrap();
        for _ in 0..8 {
            let response = client.get(format!("{origin}/contend")).send().await.unwrap();
            assert_eq!(response.status().as_u16(), 204);
            tokio::time::sleep(Duration::from_millis(55)).await;
        }
        let run = finished(&root, running["id"].as_str().unwrap()).await;
        assert_eq!(run["status"], "completed", "{}", run["error"]);
        let preferred = run["environment"]["preferred_scope"].as_u64().unwrap() as usize;
        let scope = &run["report"]["threads"][preferred];
        assert_eq!(scope["aggregation"], "pprof:delay");
        assert_eq!(scope["unit"], "seconds");
        assert_eq!(scope["clock"], "recording-duration");
        assert!(scope["interval_end"].as_f64().unwrap() >= 0.9);
        assert!(scope["rows"].as_array().unwrap().iter().any(|row|
            row["frame"]["name"] == symbol && row["inclusive_weight"].as_f64().unwrap() > 0.), "{scope}");
    }
    assert!(service.try_wait().unwrap().is_none());
    assert_eq!(store::list(&root).unwrap()["total"], 4);
}

#[cfg(target_os = "linux")]
#[tokio::test]
#[ignore = "requires JDK java, jcmd and jfr; samples a running JVM"]
async fn java_attached_profile_preserves_existing_recording() {
    use std::time::Duration;
    use tokio::io::AsyncBufReadExt;

    let workspace = tempfile::Builder::new().prefix("scope with space,").tempdir().unwrap();
    let external = tempfile::tempdir().unwrap();
    let root = workspace.path().canonicalize().unwrap();
    let source = external.path().join("External.java");
    std::fs::write(&source, r#"
class External {
    static volatile long sink;
    static volatile byte[] allocated;
    static void hot() {
        for (;;) {
            if ((sink++ & 2047) == 0) allocated = new byte[4096];
        }
    }
    public static void main(String[] args) {
        System.out.println("ready");
        hot();
    }
}
"#).unwrap();
    let mut app = tokio::process::Command::new("java")
        .arg("-XX:StartFlightRecording=name=baseline,settings=default")
        .arg(&source).stdout(std::process::Stdio::piped()).kill_on_drop(true).spawn().unwrap();
    let pid = app.id().unwrap();
    let mut stdout = tokio::io::BufReader::new(app.stdout.take().unwrap()).lines();
    tokio::time::timeout(Duration::from_secs(15), async {
        while stdout.next_line().await.unwrap().expect("JVM exited before ready") != "ready" {}
    }).await.unwrap();

    let providers = dispatch(&root, req(json!({"action":"attach-providers"}))).await.unwrap();
    let java = providers["providers"].as_array().unwrap().iter()
        .find(|provider| provider["language"] == "java").unwrap();
    assert_eq!(java["profiles"], json!([
        {"id":"cpu","label":"CPU samples","missing_tools":[]},
        {"id":"allocation","label":"Allocation samples","missing_tools":[]},
    ]));
    let targets = dispatch(&root, req(json!({"action":"attach-targets","language":"java"}))).await.unwrap();
    let target = targets["processes"].as_array().unwrap().iter().find(|process| process["pid"] == pid).unwrap();
    let (invalid, mut writer) = begin_recording_import(&root, "java-execution").unwrap();
    std::io::Write::write_all(&mut writer, b"invalid recording").unwrap();
    drop(writer);
    assert!(invalid.finish().await.unwrap_err().to_string().contains("selected recording format"));
    let selection = |profile| req(json!({"action":"attach", "profile":profile, "process":{
        "language":"java", "pid":pid, "start_time":target["start_time"]
    }}));
    assert!(dispatch(&root, selection(Some("unknown"))).await.is_err());
    assert_eq!(store::list(&root).unwrap()["total"], 0);

    let check = || async {
        let output = tokio::process::Command::new("jcmd")
            .args([pid.to_string(), "JFR.check".into()]).output().await.unwrap();
        assert!(output.status.success());
        String::from_utf8(output.stdout).unwrap()
    };
    for (profile, unit) in [(None, "samples"), (Some("allocation"), "bytes")] {
        let running = dispatch(&root, selection(profile)).await.unwrap();
        let id = running["id"].as_str().unwrap();
        let name = format!("name=hickory-{id}");
        tokio::time::timeout(Duration::from_secs(10), async {
            while !check().await.contains(&name) {
                tokio::time::sleep(Duration::from_millis(200)).await;
            }
        }).await.expect("the JVM never started Hickory's recording");
        tokio::time::sleep(Duration::from_secs(2)).await;
        dispatch(&root, req(json!({"action":"stop","id":id}))).await.unwrap();
        let run = finished(&root, id).await;
        assert_eq!(run["status"], "partial", "error={} output={}", run["error"], run["output"]);
        assert_eq!(run["source_state"], "unknown");
        assert_eq!(run["environment"]["profile"], profile.unwrap_or("cpu"));
        assert!(run["mappings"].as_object().unwrap().is_empty());
        let sampled = run["report"]["threads"].as_array().unwrap().iter().any(|thread| {
            thread["unit"] == unit && thread["rows"].as_array().unwrap().iter().any(|row| {
                row["frame"]["name"].as_str().is_some_and(|name| name.contains("External") && name.contains("hot"))
                    && row["inclusive_weight"].as_f64().unwrap() > 0.
            })
        });
        assert!(sampled, "the recording missed the app workload");
        let (artifact, file) = original_recording(&root, id).unwrap();
        assert_eq!(artifact.name, "trace.jfr");
        let signature: Vec<_> = std::io::Read::bytes(file).take(4).collect::<std::io::Result<_>>().unwrap();
        assert_eq!(signature.as_slice(), b"FLR\0");
        let kind = if profile.is_none() { "java-execution" } else { "java-allocation" };
        let (import, mut uploaded) = begin_recording_import(&root, kind).unwrap();
        std::io::copy(&mut original_recording(&root, id).unwrap().1, &mut uploaded).unwrap();
        drop(uploaded);
        let imported = import.finish().await.unwrap();
        assert_eq!(imported["report"]["threads"], run["report"]["threads"]);
        assert_eq!(imported["recording"]["sha256"], artifact.sha256);
        assert_eq!(imported["source_state"], "unknown");
        assert!(app.try_wait().unwrap().is_none());
        let active = check().await;
        assert!(active.contains("name=baseline") && !active.contains(&name), "{active}");
    }
}

#[cfg(target_os = "linux")]
#[tokio::test]
#[ignore = "requires dotnet and dotnet-trace; observes a running CoreCLR process"]
async fn dotnet_attached_profile_stops_without_terminating_the_app() {
    use tokio::io::AsyncBufReadExt;

    let workspace = tempfile::tempdir().unwrap();
    let external = tempfile::tempdir().unwrap();
    let root = workspace.path().canonicalize().unwrap();
    std::fs::write(external.path().join("External.csproj"), r#"
<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup>
  <OutputType>Exe</OutputType><TargetFramework>net10.0</TargetFramework><NuGetAudit>false</NuGetAudit>
</PropertyGroup></Project>
"#).unwrap();
    std::fs::write(external.path().join("Program.cs"), r#"
using System;
using System.Runtime.CompilerServices;
class External
{
    [MethodImpl(MethodImplOptions.NoInlining)]
    static double Hot(int count)
    {
        double sum = 0;
        for (int i = 0; i < count; i++) sum += Math.Sqrt(i);
        return sum;
    }
    static void Main()
    {
        Console.WriteLine("ready");
        double value = 0;
        while (true) { value += Hot(10000); if (value < 0) Console.WriteLine(value); }
    }
}
"#).unwrap();
    let build = tokio::process::Command::new("dotnet")
        .args(["build", "--nologo", "--disable-build-servers", "-c", "Release"])
        .current_dir(external.path()).output().await.unwrap();
    assert!(build.status.success(), "{}", String::from_utf8_lossy(&build.stdout));
    let mut app = tokio::process::Command::new("dotnet")
        .arg(external.path().join("bin/Release/net10.0/External.dll"))
        .stdout(std::process::Stdio::piped()).kill_on_drop(true).spawn().unwrap();
    let pid = app.id().unwrap();
    let mut stdout = tokio::io::BufReader::new(app.stdout.take().unwrap());
    let mut line = String::new();
    tokio::time::timeout(std::time::Duration::from_secs(15), stdout.read_line(&mut line)).await.unwrap().unwrap();
    assert_eq!(line.trim(), "ready");

    let targets = dispatch(&root, req(json!({"action":"attach-targets","language":"csharp"}))).await.unwrap();
    let target = targets["processes"].as_array().unwrap().iter().find(|process| process["pid"] == pid).unwrap();
    let selection = |start_time: &str| req(json!({
        "action":"attach", "process":{"language":"csharp","pid":pid,"start_time":start_time}
    }));
    assert!(dispatch(&root, selection("stale")).await.is_err());
    assert_eq!(store::list(&root).unwrap()["total"], 0);

    let running = dispatch(&root, selection(target["start_time"].as_str().unwrap())).await.unwrap();
    let id = running["id"].as_str().unwrap();
    assert_eq!(running["source_state"], "unknown");
    tokio::time::sleep(std::time::Duration::from_secs(3)).await;
    dispatch(&root, req(json!({"action":"stop","id":id}))).await.unwrap();
    let run = finished(&root, id).await;
    assert_eq!(run["status"], "partial", "error={} output={}", run["error"], run["output"]);
    assert_eq!(run["source_state"], "unknown");
    assert_eq!(run["environment"]["process"]["pid"], pid);
    assert!(run["identity"]["source_hashes"].as_object().unwrap().is_empty());
    assert!(run["mappings"].as_object().unwrap().is_empty());
    assert!(run["report"]["threads"].as_array().unwrap().iter().any(|scope| {
        scope["rows"].as_array().unwrap().iter().any(|row| {
            let name = row["frame"]["name"].as_str().unwrap();
            name.contains("External") && name.contains("Hot")
                && row["inclusive_weight"].as_f64().unwrap() > 0.
        })
    }), "The attached app's workload was absent from the recording: {}", run["output"]);
    assert!(app.try_wait().unwrap().is_none(), "Stopping the recording terminated its target");
}

#[cfg(target_os = "linux")]
#[tokio::test]
#[ignore = "requires .NET 10 and dotnet-gcdump; snapshots an existing .NET process"]
async fn dotnet_heap_snapshot_keeps_type_sizes_and_process_alive() {
    use std::time::Duration;
    use tokio::io::{AsyncBufReadExt, AsyncWriteExt};
    let workspace = tempfile::tempdir().unwrap();
    let root = workspace.path().canonicalize().unwrap();
    let external = tempfile::tempdir().unwrap();
    std::fs::write(external.path().join("Heap.csproj"), r#"
<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup>
  <OutputType>Exe</OutputType><TargetFramework>net10.0</TargetFramework><NuGetAudit>false</NuGetAudit>
</PropertyGroup></Project>
"#).unwrap();
    std::fs::write(external.path().join("Program.cs"), r#"
using System;
class RetainedPayload { public readonly byte[] Value = new byte[4096]; }
class RetentionProbe {
    public readonly byte[] Private = new byte[1024];
    public readonly byte[] Shared;
    public readonly byte[] Independent;
    public RetentionProbe(byte[] shared, byte[] independent) {
        Shared = shared;
        Independent = independent;
    }
}
class Program {
    static readonly byte[] Independent = new byte[131072];
    static readonly RetentionProbe[] Probes = MakeProbes();
    static RetentionProbe[] MakeProbes() {
        var shared = new byte[2048];
        return new[] { new RetentionProbe(shared, Independent), new RetentionProbe(shared, Independent) };
    }
    static readonly RetainedPayload[] Retained = new RetainedPayload[256];
    static readonly RetainedPayload[] Added = new RetainedPayload[128];
    static void Main() {
        for (int i = 0; i < Retained.Length; i++) Retained[i] = new RetainedPayload();
        if (Probes.Length != 2) throw new InvalidOperationException();
        Console.WriteLine("ready");
        Console.ReadLine();
        for (int i = 0; i < Added.Length; i++) Added[i] = new RetainedPayload();
        Console.WriteLine("grown");
        Console.ReadLine();
        GC.KeepAlive(Independent);
        GC.KeepAlive(Probes);
    }
}
"#).unwrap();
    let build = tokio::process::Command::new("dotnet")
        .args(["build", "--nologo", "--disable-build-servers", "-c", "Release"])
        .current_dir(external.path()).output().await.unwrap();
    assert!(build.status.success(), "{}", String::from_utf8_lossy(&build.stdout));
    let mut app = tokio::process::Command::new("dotnet")
        .arg(external.path().join("bin/Release/net10.0/Heap.dll"))
        .stdout(std::process::Stdio::piped()).stdin(std::process::Stdio::piped()).kill_on_drop(true).spawn().unwrap();
    let pid = app.id().unwrap();
    let mut lines = tokio::io::BufReader::new(app.stdout.take().unwrap()).lines();
    assert_eq!(tokio::time::timeout(Duration::from_secs(15), lines.next_line())
        .await.unwrap().unwrap().as_deref(), Some("ready"));

    let providers = dispatch(&root, req(json!({"action":"attach-providers"}))).await.unwrap();
    let runtime = providers["providers"].as_array().unwrap().iter().find(|item| item["language"] == "csharp").unwrap();
    let snapshot = runtime["profiles"].as_array().unwrap().iter().find(|item| item["id"] == "gc-heap").unwrap();
    assert_eq!(snapshot["missing_tools"], json!([]));
    let targets = dispatch(&root, req(json!({"action":"attach-targets","language":"csharp"}))).await.unwrap();
    let target = targets["processes"].as_array().unwrap().iter().find(|item| item["pid"] == pid).unwrap();
    let capture = || req(json!({"action":"attach","profile":"gc-heap","process":{
        "language":"csharp","pid":pid,"start_time":target["start_time"]
    }}));
    let running = dispatch(&root, capture()).await.unwrap();
    let run = finished(&root, running["id"].as_str().unwrap()).await;
    assert_eq!(run["status"], "completed", "error={} output={}", run["error"], run["output"]);
    assert_eq!(run["source_state"], "unknown");
    assert_eq!(run["call_tree_available"], false);
    assert!(run["mappings"].as_object().unwrap().is_empty());
    let report = &run["report"];
    assert_eq!(report["format"], "dotnet-heapstat");
    for (index, unit, minimum) in [(0, "bytes", 256.*24.), (1, "objects", 256.)] {
        let scope = &report["threads"][index];
        assert_eq!(scope["unit"], unit);
        assert!(scope["rows"].as_array().unwrap().iter().any(|row| {
            row["frame"]["name"].as_str().unwrap().starts_with("RetainedPayload  [")
                && row["self_weight"].as_f64().unwrap() >= minimum
                && row["samples"].is_null()
        }), "{scope}");
    }
    assert!(report["raw"].as_str().unwrap().contains("Object Bytes"));
    let (artifact, file) = original_recording(&root, run["id"].as_str().unwrap()).unwrap();
    assert_eq!(artifact.name, "heap.gcdump");
    let original = store::dir(&root).unwrap().join(run["id"].as_str().unwrap()).join(&artifact.name);
    let mut bytes = Vec::new();
    std::io::Read::read_to_end(&mut &file, &mut bytes).unwrap();
    assert_eq!(bytes, std::fs::read(original).unwrap());
    assert_eq!(bytes.len() as u64, artifact.bytes);
    let (imported, mut upload) = begin_recording_import(&root, "dotnet-heap").unwrap();
    std::io::copy(&mut bytes.as_slice(), &mut upload).unwrap();
    drop(upload);
    let imported = imported.finish().await.unwrap();
    assert_eq!(imported["status"], "completed");
    assert_eq!(imported["mode"], "import");
    assert_eq!(imported["source_state"], "unknown");
    assert!(imported["identity"]["source_hashes"].as_object().unwrap().is_empty());
    assert_eq!(imported["report"]["threads"], run["report"]["threads"]);
    let (receipt, mut restored) = original_recording(&root, imported["id"].as_str().unwrap()).unwrap();
    assert_eq!(receipt.sha256, artifact.sha256);
    let mut restored_bytes = Vec::new();
    std::io::Read::read_to_end(&mut restored, &mut restored_bytes).unwrap();
    assert_eq!(restored_bytes, bytes);
    let roots = dispatch(&root, req(json!({
        "action":"heap-paths", "id":run["id"], "object_type":"RetainedPayload  [Heap.dll]"
    }))).await.unwrap();
    assert_eq!(roots["run"], run["id"]);
    assert!(roots["paths"].as_array().unwrap().iter().any(|path| {
        let path = path.as_array().unwrap();
        path.len() >= 3 && path[0] == "[.NET Roots]"
            && path.last().unwrap() == "RetainedPayload  [Heap.dll]"
    }), "{roots}");
    assert!(dispatch(&root, req(json!({
        "action":"heap-paths","id":run["id"],"object_type":"A type absent from the snapshot"
    }))).await.is_err());
    let retention = dispatch(&root, req(json!({
        "action":"heap-retained-size","id":run["id"],"object_type":"RetentionProbe  [Heap.dll]"
    }))).await.unwrap();
    assert_eq!(retention["run"], run["id"]);
    assert_eq!(retention["instances"], 2);
    let shallow = retention["shallow_bytes"].as_u64().unwrap();
    let retained = retention["retained_bytes"].as_u64().unwrap();
    assert!(shallow > 0);
    // Two private arrays and the one shared array are retained. The much larger
    // array with an independent static root stays reachable in the second walk.
    assert!((4096..4352).contains(&(retained - shallow)), "{retention}");
    let mut input = app.stdin.take().unwrap();
    input.write_all(b"grow\n").await.unwrap();
    assert_eq!(tokio::time::timeout(Duration::from_secs(15), lines.next_line())
        .await.unwrap().unwrap().as_deref(), Some("grown"));
    let after = dispatch(&root, capture()).await.unwrap();
    let after = finished(&root, after["id"].as_str().unwrap()).await;
    assert_eq!(after["status"], "completed", "{}", after["error"]);
    for (thread, expected) in [(0, 3072.), (1, 128.)] {
        let comparison = dispatch(&root, req(json!({
            "action":"compare-heap","id":run["id"],"other":after["id"],"thread":thread
        }))).await.unwrap();
        assert_eq!(comparison["measurement"], "heap-snapshot");
        assert!(comparison["same_sources"].is_null());
        let row = comparison["rows"].as_array().unwrap().iter().find(|row|
            row["frame"]["name"].as_str().unwrap().starts_with("RetainedPayload  [")).unwrap();
        assert_eq!(row["self_delta"], expected);
    }
    assert!(app.try_wait().unwrap().is_none());
}

#[tokio::test]
#[ignore = "requires dotnet and dotnet-trace; samples a saved C# workload"]
async fn dotnet_collector_preserves_sampled_scopes_and_unresolved_symbols() {
    sample_dotnet_app("csproj", "cs", "", &["--scenario", "heavy {run}"], r#"
using System;
class App {
    [System.Runtime.CompilerServices.MethodImpl(System.Runtime.CompilerServices.MethodImplOptions.NoInlining)]
    static double Hot(int n) { double total = 0; for (int i = 0; i < n; i++) total += Math.Sqrt(i); return total; }
    static void Main(string[] args) {
        if (args.Length != 2 || args[0] != "--scenario" || args[1] != "heavy {run}") Environment.Exit(42);
        var watch = System.Diagnostics.Stopwatch.StartNew();
        double value = 0;
        while (watch.ElapsedMilliseconds < 500) value += Hot(10000);
        Console.WriteLine(value);
    }
}
"#).await;
}

#[tokio::test]
#[ignore = "requires dotnet and dotnet-trace; samples a saved F# workload"]
async fn dotnet_collector_samples_fsharp_project() {
    sample_dotnet_app("fsproj", "fs", r#"<ItemGroup><Compile Include="src/Program.fs" /></ItemGroup>"#, &[], r#"
module App
open System
let hot n =
    let mutable sum = 0.0
    for i in 0 .. n do
        sum <- sum + Math.Sqrt(float i)
    sum

[<EntryPoint>]
let main _ =
    let watch = Diagnostics.Stopwatch.StartNew()
    let mutable value = 0.0
    while watch.ElapsedMilliseconds < 500L do
        value <- value + hot 10000
    printfn "%f" value
    0
"#).await;
}

#[tokio::test]
#[ignore = "requires dotnet and dotnet-trace; samples a saved Visual Basic workload"]
async fn dotnet_collector_samples_visual_basic_project() {
    sample_dotnet_app("vbproj", "vb", "", &[], r#"
Imports System
Module App
    Function Hot(n As Integer) As Double
        Dim total As Double = 0
        For i As Integer = 0 To n
            total += Math.Sqrt(i)
        Next
        Return total
    End Function
    Sub Main()
        Dim watch = Diagnostics.Stopwatch.StartNew()
        Dim value As Double = 0
        While watch.ElapsedMilliseconds < 500
            value += Hot(10000)
        End While
        Console.WriteLine(value)
    End Sub
End Module
"#).await;
}

async fn sample_dotnet_app(project_extension: &str, source_extension: &str, project_items: &str, arguments: &[&str], source: &str) {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let manifest = format!("App.{project_extension}");
    std::fs::write(root.join(&manifest), format!(
        r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><OutputType>Exe</OutputType><TargetFramework>net10.0</TargetFramework></PropertyGroup>{project_items}</Project>"#
    )).unwrap();
    let path = format!("src/Program.{source_extension}");
    std::fs::create_dir(root.join("src")).unwrap();
    std::fs::write(root.join(&path), source).unwrap();
    let profile = format!(".NET sampling: {manifest}");
    let inspect = dispatch(&root, req(json!({"action":"inspect","path":path})))
        .await
        .unwrap();
    assert_eq!(inspect["profiles"][&profile]["collector"], "dotnet-trace");
    let configuration = (project_extension == "csproj").then_some("Release");
    let start = dispatch(
        &root,
        req(json!({"action":"run","path":path,"profile":profile,"arguments":arguments,"configuration":configuration})),
    )
    .await
    .unwrap();
    let run = finished(&root, start["id"].as_str().unwrap()).await;
    assert_eq!(run["status"], "completed", "{run}");
    let threads = run["report"]["threads"].as_array().unwrap();
    assert!(!threads.is_empty());
    assert!(
        threads
            .iter()
            .flat_map(|t| t["rows"].as_array().unwrap())
            .any(|r| r["frame"]["name"].as_str().is_some_and(|name| name.contains("App") && name.to_ascii_lowercase().contains("hot"))),
        "{run}"
    );
    assert!(
        threads
            .iter()
            .flat_map(|t| t["rows"].as_array().unwrap())
            .all(|r| r["total_calls"].is_null())
    );
    if project_extension == "csproj" {
        let argv = run["environment"]["launch"]["argv"].as_array().unwrap();
        assert!(argv.iter().any(|arg| arg.as_str().is_some_and(|arg| {
            Path::new(arg).ends_with(Path::new("bin/Release/net10.0/App.dll"))
        })), "{argv:?}");
        // An edit changes the source revision without changing how we run the workload.
        std::fs::write(root.join(&path), format!("{source}\n// subsequent revision\n")).unwrap();
        let next = dispatch(
            &root,
            req(json!({"action":"run","path":path,"profile":profile,"arguments":arguments,"configuration":configuration})),
        )
        .await
        .unwrap();
        let next = finished(&root, next["id"].as_str().unwrap()).await;
        assert_eq!(run["identity"]["configuration"], next["identity"]["configuration"]);
        assert_ne!(run["environment"]["launch"]["argv"], next["environment"]["launch"]["argv"]);
        let comparison = dispatch(
            &root,
            req(json!({"action":"compare","id":run["id"],"other":next["id"],"thread":0,"right_thread":0})),
        )
        .await
        .unwrap();
        assert_eq!(comparison["same_sources"], false);
        assert_eq!(comparison["left_source_state"], "historical");
        assert_eq!(comparison["right_source_state"], "current");
    }
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/performance/real_tests.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/performance/real_tests.rs"><storycode:paste select="#f-d7fceee591f2-req"/><storycode:paste select="#f-d7fceee591f2-finished"/><storycode:paste select="#f-d7fceee591f2-browser_ui_workload_maps_samples_to_original_typescript_and_literate_source"/><storycode:paste select="#f-d7fceee591f2-confined_python_profile_reuses_existing_provider_and_captures_function_calls"/><storycode:paste select="#f-d7fceee591f2-node_collector_profile_runs_an_automated_workload_and_keeps_real_samples"/><storycode:paste select="#f-d7fceee591f2-dotnet_collector_preserves_sampled_scopes_and_unresolved_symbols"/></storycode:file>

</storycode:doc>
