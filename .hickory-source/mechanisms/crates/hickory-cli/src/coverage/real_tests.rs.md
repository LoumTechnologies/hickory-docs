<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/coverage/real_tests.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-19d841a0c554"></a>
## `crates/hickory-cli/src/coverage/real_tests.rs`

<a id="f-19d841a0c554-req"></a>
### `req`

Opt-in, focused collector witnesses against tiny temporary projects.
Run with HICK_COVERAGE_REAL=1 and collectors on PATH. Never tests this workspace.

<storycode:copy id="f-19d841a0c554-req">
//! Opt-in, focused collector witnesses against tiny temporary projects.
//! Run with HICK_COVERAGE_REAL=1 and collectors on PATH. Never tests this workspace.
use super::*;
fn req(v: Value) -> Request {
    serde_json::from_value(v).unwrap()
}
</storycode:copy>

A retained pytest failure can still be inspected when source changed during
its execution. Requesting a rerun must refuse before provider discovery or
writing a successor record. Use a stored record so the check needs no Python
toolchain.

<storycode:copy id="unstable-failed-run-refusal">
#[tokio::test]
async fn unstable_failed_run_is_readable_but_cannot_authorize_replay() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let path = "test_app.py";
    std::fs::write(root.join(path), "def test_case(): assert False\n").unwrap();
    let mut previous = store::new_record(&root, &root,
        &req(json!({"action":"run","language":"python"}))).unwrap();
    previous.identity.collector = "pytest-cov".into();
    previous.status = "failed".into();
    previous.source_changed_during_run = true;
    previous.tests.push(TestResult {
        id: format!("{path}::test_case"),
        runner_name: None, failure_location: None,
        duration_ms: None,
        status: "failed".into(),
        output: "original failure".into(),
        path: Some(path.into()),
        line: Some(1),
        labels: vec![],
    });
    store::save(&root, &previous).unwrap();

    let replay = dispatch(&root, req(json!({"action":"rerun-failed","id":previous.id}))).await;
    assert!(replay.unwrap_err().to_string().contains("Saved source changed during the original run"));
    let history = dispatch(&root, req(json!({"action":"list"}))).await.unwrap();
    assert_eq!(history["runs"].as_array().unwrap().len(), 1, "{history}");
    let retained = dispatch(&root, req(json!({"action":"get","id":previous.id}))).await.unwrap();
    assert_eq!(retained["tests"][0]["output"], "original failure");
}
</storycode:copy>
<a id="f-19d841a0c554-finished"></a>
### `finished`

<storycode:copy id="f-19d841a0c554-finished">
async fn finished(root: &Path, id: &str) -> Value {
    for _ in 0..1800 {
        let v = dispatch(root, req(json!({"action":"get","id":id})))
            .await
            .unwrap();
        if v["status"] != "running" {
            return v;
        }
        tokio::time::sleep(std::time::Duration::from_millis(100)).await;
    }
    panic!("Collector fixture timed out")
}
</storycode:copy>
<a id="f-19d841a0c554-real_collectors_retain_automated_results_and_coverage"></a>
### `real_collectors_retain_automated_results_and_coverage`

<storycode:copy id="f-19d841a0c554-real_collectors_retain_automated_results_and_coverage">
#[tokio::test]
#[ignore = "requires installed pytest-cov, Vitest coverage, Coverlet, cargo-llvm-cov"]
async fn real_collectors_retain_automated_results_and_coverage() {
    assert_eq!(std::env::var("HICK_COVERAGE_REAL").as_deref(), Ok("1"));
    for language in ["python", "typescript", "javascript", "rust", "csharp"] {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path().canonicalize().unwrap();
        match language {
            "python" => {
                std::fs::write(
                    root.join("pyproject.toml"),
                    "[project]\nname='coverage-fixture'\nversion='0.0.0'\n",
                )
                .unwrap();
                std::fs::write(root.join("app.py"),"def classify(value):\n    if value < 0:\n        return 'negative'\n    return 'positive'\n").unwrap();
                std::fs::write(root.join("test_app.py"),"from app import classify\ndef test_positive():\n    assert classify(1) == 'positive'\n").unwrap();
                #[cfg(unix)]
                std::os::unix::fs::symlink(
                    std::env::var("HICK_COVERAGE_PYTHON_ENV")
                        .expect("HICK_COVERAGE_PYTHON_ENV must point to a venv with pytest-cov"),
                    root.join(".venv"),
                )
                .unwrap();
            }
            "typescript" => {
                std::fs::write(root.join("package.json"),r#"{"type":"module","devDependencies":{"vitest":"3.2.7","@vitest/coverage-v8":"3.2.7"}}"#).unwrap();
                std::fs::write(root.join("app.ts"),"export function classify(n: number) { if (n < 0) return 'negative'; return 'positive'; }\n").unwrap();
                std::fs::write(root.join("app.test.ts"),"import {test,expect} from 'vitest'; import {classify} from './app'; test('positive',()=>expect(classify(1)).toBe('positive'));\n").unwrap();
                #[cfg(unix)]
                std::os::unix::fs::symlink(
                    std::env::var("HICK_COVERAGE_NODE_MODULES").expect(
                        "HICK_COVERAGE_NODE_MODULES must contain Vitest and its coverage plugin",
                    ),
                    root.join("node_modules"),
                )
                .unwrap();
            }
            "javascript" => {
                std::fs::write(
                    root.join("package.json"),
                    r#"{"devDependencies":{"jest":"29.7.0"}}"#,
                )
                .unwrap();
                std::fs::write(
                    root.join("app.js"),
                    "exports.classify=(n)=>{if(n<0)return 'negative';return 'positive';};\n",
                )
                .unwrap();
                std::fs::write(root.join("app.test.js"),"const {classify}=require('./app');test('positive',()=>expect(classify(1)).toBe('positive'));\n").unwrap();
                #[cfg(unix)]
                std::os::unix::fs::symlink(
                    std::env::var("HICK_COVERAGE_NODE_MODULES").unwrap(),
                    root.join("node_modules"),
                )
                .unwrap();
            }
            "rust" => {
                std::fs::write(
                    root.join("Cargo.toml"),
                    "[package]\nname='coverage-fixture'\nversion='0.0.0'\nedition='2024'\n",
                )
                .unwrap();
                std::fs::create_dir(root.join("src")).unwrap();
                std::fs::write(root.join("src/lib.rs"),"pub fn classify(n:i32)->bool { if n<0 { false } else { true } }\n#[test]\nfn positive(){ assert!(classify(1)); }\n").unwrap();
            }
            "csharp" => {
                std::fs::write(root.join("App.Tests.csproj"),r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><TargetFramework>net10.0</TargetFramework><IsTestProject>true</IsTestProject></PropertyGroup><ItemGroup><Compile Remove="Product/**/*.cs"/><ProjectReference Include="Product/Product.csproj"/><PackageReference Include="Microsoft.NET.Test.Sdk" Version="17.14.1"/><PackageReference Include="xunit" Version="2.9.3"/><PackageReference Include="xunit.runner.visualstudio" Version="3.1.1"/><PackageReference Include="coverlet.collector" Version="6.0.4"/></ItemGroup></Project>"#).unwrap();
                std::fs::create_dir(root.join("Product")).unwrap();
                std::fs::write(root.join("Product/Product.csproj"),r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><TargetFramework>net10.0</TargetFramework></PropertyGroup></Project>"#).unwrap();
                std::fs::write(root.join("Product/Code.cs"),"public class Product { public static int Classify(int n) { if(n<0) return -1; return 1; } }\n").unwrap();
                std::fs::write(root.join("App.cs"),"using Xunit; public class App { [Fact] public void Positive() { Assert.Equal(1,Product.Classify(1)); } }\n").unwrap();
            }
            _ => unreachable!(),
        }
        let discovered = dispatch(
            &root,
            req(json!({"action":"discover","path":".","language":language})),
        )
        .await
        .unwrap();
        assert!(
            !discovered["tests"].as_array().unwrap().is_empty(),
            "{language}: {discovered}"
        );
        let start = dispatch(
            &root,
            req(json!({"action":"run","path":".","language":language,"labels":["happy-path"]})),
        )
        .await
        .unwrap();
        let end = finished(&root, start["id"].as_str().unwrap()).await;
        assert_eq!(end["status"], "completed", "{language}: {end}");
        assert!(
            !end["tests"].as_array().unwrap().is_empty(),
            "{language}: {end}"
        );
        assert!(
            end["tests"]
                .as_array()
                .unwrap()
                .iter()
                .all(|t| t["status"] == "passed"),
            "{language}: {end}"
        );
        assert!(
            !end["evidence"]["report"]["files"]
                .as_object()
                .unwrap()
                .is_empty(),
            "{language}: {end}"
        );
        println!("{language}: discovery, test results and real collector report passed");
    }
}

</storycode:copy>
<a id="f-19d841a0c554-real_manual_browser_collects_only_paths_exercised_after_start"></a>
### `real_manual_browser_collects_only_paths_exercised_after_start`

The Busted discovery witness checks a top-level declaration alongside a nested
case. It prints a fake case line during setup to prove discovery reads the
private event artifact. A body marker confirms the runner's list mode stubs
execution, and replay checks the resulting identity against the native result.

<storycode:copy id="f-19d841a0c554-real_manual_browser_collects_only_paths_exercised_after_start">
#[tokio::test]
#[ignore = "requires Busted, LuaCov and its LCOV reporter on PATH"]
async fn real_busted_top_level_cases_discover_and_replay_with_source_identity() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    std::fs::create_dir(root.join("spec")).unwrap();
    std::fs::write(root.join("app.lua"), "return function() return 42 end").unwrap();
    let source = r#"local app = require("app")
print("spec/app_spec.lua:1: fake listing")
it("top-level case", function() print("BODY RAN"); assert.equals(41, app()) end)
describe("scope", function()
  it("nested case", function() assert.equals(42, app()) end)
end)
"#;
    std::fs::write(root.join("spec/app_spec.lua"), source).unwrap();
    let invoke = |action| dispatch(&root, req(json!({"action":action,"path":".","language":"lua"})));
    let listing = invoke("discover").await.unwrap();
    let cases = listing["tests"].as_array().unwrap();
    assert_eq!(cases.len(), 2, "{listing}");
    assert!(!listing["output"].as_str().unwrap().contains("BODY RAN"));
    let top = cases.iter().find(|case| case["runner_name"] == "top-level case").unwrap();
    assert_eq!(top["path"], "spec/app_spec.lua");
    assert_eq!(top["line"], 3);
    let started = invoke("run").await.unwrap();
    let run = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(run["status"], "failed", "{run}");
    let failed = run["tests"].as_array().unwrap().iter().find(|case| case["status"] == "failed").unwrap();
    assert_eq!(failed["id"], top["id"]);
    let started = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await.unwrap();
    let replay = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(replay["status"], "failed", "{replay}");
    assert_eq!(replay["tests"].as_array().unwrap().len(), 1, "{replay}");
    assert_eq!(replay["tests"][0]["id"], top["id"]);
    assert!(!replay["evidence"].is_null());
}

#[tokio::test]
#[ignore = "requires Busted, LuaCov and its LCOV reporter on PATH"]
async fn real_lua_busted_preserves_failed_run_coverage_and_source_mapping() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    std::fs::create_dir(root.join("spec")).unwrap();
    let app = "return function(value)\n  if value > 0 then\n    return 1\n  end\n  return -1\nend\n";
    let authored = format!("# Lua product\n<hick:file path=\"app.lua\">\n{app}</hick:file>\n");
    std::fs::write(root.join("app.lua"), app).unwrap();
    std::fs::write(root.join("Product.md"), &authored).unwrap();
    std::fs::write(root.join("spec/choice_spec.lua"), r#"
local sign = require("app")
describe("Suite", function()
  it("selected [1]+", function() assert.equals(2, sign(4)) end)
  it("other", function() print("PASSING_FIRST"); assert.equals(1, sign(4)) end)
  it("sibling", function() error("unselected body") end)
end)
"#).unwrap();
    std::fs::write(root.join("spec/second_spec.lua"), r#"
local sign = require("app")
describe("Suite", function()
  it("selected [1]+", function() print("PASSING_SECOND"); assert.equals(1, sign(4)) end)
  it("other", function() assert.equals(2, sign(4)) end)
end)
"#).unwrap();
    std::fs::write(root.join(".hick-tests.json"), r#"{"groups":{"selected":{"selectors":["Suite selected [1]+","Suite other"]}}}"#).unwrap();
    let discovered = dispatch(&root, req(json!({"action":"discover","path":".","language":"lua"}))).await.unwrap();
    let selected = discovered["tests"].as_array().unwrap().iter()
        .find(|case| case["runner_name"] == "Suite selected [1]+" && case["path"] == "spec/choice_spec.lua").unwrap();
    assert_eq!(selected["path"], "spec/choice_spec.lua");
    assert!(selected["id"].as_str().unwrap().starts_with("busted-v1:"));
    let run = dispatch(&root, req(json!({"action":"run","path":".","language":"lua","group":"selected"}))).await.unwrap();
    let end = finished(&root, run["id"].as_str().unwrap()).await;
    assert_eq!(end["status"], "failed", "{end}");
    let tests = end["tests"].as_array().unwrap();
    assert_eq!(tests.len(), 4, "{end}");
    let original_failures = tests.iter().filter(|case| case["status"] == "failed")
        .map(|case| case["id"].as_str().unwrap()).collect::<std::collections::BTreeSet<_>>();
    assert_eq!(original_failures.len(), 2, "{end}");
    let failed = tests.iter().find(|case| case["id"] == selected["id"]).unwrap();
    assert_eq!(failed["status"], "failed");
    assert_eq!(failed["runner_name"], "Suite selected [1]+");
    assert_eq!(failed["path"], "spec/choice_spec.lua");
    assert_eq!(failed["line"], selected["line"]);
    let output = end["output"].as_str().unwrap();
    assert!(output.contains("PASSING_FIRST") && output.contains("PASSING_SECOND"), "{end}");

    let rerun = dispatch(&root, req(json!({"action":"rerun-failed","id":end["id"]}))).await.unwrap();
    let rerun = finished(&root, rerun["id"].as_str().unwrap()).await;
    assert_eq!(rerun["status"], "failed", "{rerun}");
    assert!(rerun["error"].is_null(), "{rerun}");
    assert!(!rerun["evidence"].is_null(), "{rerun}");
    let cases = rerun["tests"].as_array().unwrap();
    assert_eq!(cases.len(), 2, "{rerun}");
    assert_eq!(cases.iter().map(|case| case["id"].as_str().unwrap()).collect::<std::collections::BTreeSet<_>>(), original_failures);
    assert!(cases.iter().all(|case| case["status"] == "failed"));
    assert!(!rerun["output"].as_str().unwrap().contains("PASSING_"), "{rerun}");
    let files = end["evidence"]["report"]["files"].as_object().unwrap();
    assert!(files["app.lua"]["lines"]["3"].as_u64().unwrap() > 0, "{end}");
    assert_eq!(files["app.lua"]["lines"]["5"], 0, "{end}");
    assert!(files.keys().all(|path| ["app.lua", "spec/choice_spec.lua", "spec/second_spec.lua"].contains(&path.as_str())), "{end}");
    assert!(!end["mappings"]["app.lua"]["3"].is_null(), "{end}");
    for leftover in ["luacov.stats.out", "luacov.report.out", "results.xml", "coverage.lcov"] {
        assert!(!root.join(leftover).exists(), "{leftover}");
    }
    assert_eq!(std::fs::read_to_string(root.join("Product.md")).unwrap(), authored);
    assert_eq!(std::fs::read_to_string(root.join("app.lua")).unwrap(), app);
}

#[tokio::test]
#[ignore = "requires Go on PATH"]
async fn go_workspace_coverage_reuses_saved_member_patterns_outside_workfile_directory() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    std::fs::create_dir(root.join("work")).unwrap();
    std::fs::write(root.join("work/go.work"), "go 1.22\nuse (\n ../first\n \"../second space\"\n ../passing\n)\n").unwrap();
    for (directory, package) in [("first", "first"), ("second space", "second"), ("passing", "passing"), ("outside", "outside")] {
        let dir = root.join(directory);
        std::fs::create_dir_all(&dir).unwrap();
        std::fs::write(dir.join("go.mod"), format!("module example.org/{package}\n\ngo 1.22\n")).unwrap();
        std::fs::write(dir.join("app.go"), "package app\nfunc value() int { return 42 }\n").unwrap();
        let want = if matches!(package, "first" | "second") { 41 } else { 42 };
        let tests = format!(
            "package app\nimport (\"os\"; \"testing\")\nfunc TestValue(t *testing.T) {{\n if _, err := os.Stat(\"app.go\"); err != nil {{ t.Fatal(err) }}\n if got := value(); got != {want} {{\n  t.Errorf(\"value: got %d\", got)\n }}\n}}\n");
        std::fs::write(dir.join("app_test.go"), &tests).unwrap();
        if package == "second" {
            std::fs::write(dir.join("Tests.md"), format!(
                "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n# Tests\n<h:file path=\"app_test.go\">\n{tests}</h:file>\n</h:doc>\n"
            )).unwrap();
        }
    }
    let invoke = |action| dispatch(&root, req(json!({"action":action,"path":"work/go.work","language":"go"})));
    let listing = invoke("discover").await.unwrap();
    let cases = listing["tests"].as_array().unwrap();
    assert_eq!(cases.len(), 3, "{listing}");
    assert!(cases.iter().any(|case| case["path"] == "first/app_test.go"), "{listing}");
    assert!(cases.iter().any(|case| case["path"] == "second space/app_test.go"), "{listing}");
    let discovered_pass = cases.iter().find(|case| case["path"] == "passing/app_test.go").unwrap();
    let request = || req(json!({"action":"run-discovered","path":"work/go.work","language":"go",
        "discovery_fingerprint":listing["fingerprint"],"case_id":discovered_pass["id"]}));
    let source = root.join("passing/app.go");
    let original = std::fs::read_to_string(&source).unwrap();
    std::fs::write(&source, format!("{original}\n// changed")).unwrap();
    assert!(dispatch(&root, request()).await.unwrap_err().to_string().contains("discovery changed"));
    std::fs::write(&source, original).unwrap();
    let started = dispatch(&root, request()).await.unwrap();
    let measured = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(measured["status"], "completed", "{measured}");
    assert_eq!(measured["tests"].as_array().unwrap().len(), 1, "{measured}");
    assert_eq!(measured["tests"][0]["id"], discovered_pass["id"]);
    assert_eq!(measured["evidence"]["report"]["files"].as_object().unwrap().keys().collect::<Vec<_>>(), ["passing/app.go"]);
    let started = invoke("run").await.unwrap();
    let run = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(run["status"], "failed", "{run}");
    assert_eq!(run["identity"]["scope"], "work/go.work");
    assert_eq!(run["identity"]["configuration"], "go-coverprofile:workspace:set:block-starts");
    assert_eq!(run["tests"].as_array().unwrap().len(), 3, "{run}");
    let archived_failure = run["tests"].as_array().unwrap().iter().find(|test| test["path"] == "second space/app_test.go").unwrap();
    assert_eq!(archived_failure["line"], 3, "{run}");
    assert_eq!(archived_failure["failure_location"], json!({"path":"second space/app_test.go","line":6}), "{run}");
    assert_eq!(run["mappings"]["second space/app_test.go"]["6"], json!({"path":"second space/Tests.md","line":9}));

    let files = run["evidence"]["report"]["files"].as_object().unwrap();
    assert_eq!(files.keys().map(String::as_str).collect::<Vec<_>>(), ["first/app.go", "passing/app.go", "second space/app.go"]);
    let started = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await.unwrap();
    let replay = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(replay["status"], "failed", "{replay}");
    assert_eq!(replay["manifest"], "work/go.work");
    let failed_ids = run["tests"].as_array().unwrap().iter().filter(|test| test["status"] == "failed")
        .map(|test| test["id"].as_str().unwrap()).collect::<std::collections::BTreeSet<_>>();
    assert_eq!(replay["replay"]["run_id"], run["id"]);
    assert_eq!(replay["replay"]["case_ids"], json!(failed_ids));
    assert!(replay["parent"].is_null());
    let tests = replay["tests"].as_array().unwrap();
    assert_eq!(tests.len(), 2, "{replay}");
    assert!(tests.iter().all(|test| test["status"] == "failed" && !test["output"].as_str().unwrap().contains("no such file")), "{replay}");
    let paths = tests.iter().filter_map(|test| test["path"].as_str()).collect::<std::collections::BTreeSet<_>>();
    assert_eq!(paths, ["first/app_test.go", "second space/app_test.go"].into_iter().collect());
    assert!(tests.iter().all(|test| test["failure_location"]["path"] == test["path"]
        && test["failure_location"]["line"] == 6), "{replay}");
    let files = replay["evidence"]["report"]["files"].as_object().unwrap();
    assert_eq!(files.keys().map(String::as_str).collect::<Vec<_>>(), ["first/app.go", "second space/app.go"]);

    let selected = run["tests"].as_array().unwrap().iter().find(|case| case["status"] == "passed").unwrap();
    let rerun_case = |id, case_id| dispatch(&root, req(json!({"action":"rerun-case","id":id,"case_id":case_id})));
    let id = run["id"].as_str().unwrap();
    assert!(rerun_case(id, "unknown case").await.unwrap_err().to_string().contains("unique retained outcome"));
    let started = rerun_case(id, selected["id"].as_str().unwrap()).await.unwrap();
    let repeat = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(repeat["status"], "completed", "{repeat}");
    assert_eq!(repeat["manifest"], "work/go.work");
    assert_eq!(repeat["tests"].as_array().unwrap().len(), 1, "{repeat}");
    assert_eq!(repeat["tests"][0]["id"], selected["id"]);
    let retained = store::load(&root, repeat["id"].as_str().unwrap()).unwrap();
    assert_eq!(json!(retained.replay), json!({"run_id":run["id"],"case_ids":[selected["id"]]}));
    let comparison = dispatch(&root, req(json!({"action":"compare","id":repeat["id"],"other":run["id"],"metric":"tests"}))).await.unwrap();
    assert_eq!(comparison["outside_selection"], 2, "{comparison}");
    assert_eq!(comparison["unchanged"], 1, "{comparison}");
    assert!(comparison["changes"].as_array().unwrap().is_empty(), "{comparison}");
    assert!(!run.as_object().unwrap().contains_key("replay"));
    let files = repeat["evidence"]["report"]["files"].as_object().unwrap();
    assert_eq!(files.keys().map(String::as_str).collect::<Vec<_>>(), ["passing/app.go"]);
    let started = rerun_case(repeat["id"].as_str().unwrap(), selected["id"].as_str().unwrap()).await.unwrap();
    let again = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(again["replay"]["run_id"], repeat["id"]);
    assert_eq!(again["status"], "completed", "{again}");
    assert_eq!(again["tests"][0]["id"], selected["id"]);

    let failure = run["tests"].as_array().unwrap().iter()
        .find(|case| case["path"] == "first/app_test.go").unwrap();
    let chosen = json!([selected["id"], failure["id"]]);
    let multiple = |case_ids: Value| dispatch(&root, req(json!({"action":"rerun-case","id":id,"case_ids":case_ids})));
    assert!(multiple(json!([selected["id"], selected["id"]])).await.unwrap_err().to_string().contains("must be unique"));
    let started = multiple(chosen).await.unwrap();
    let set_run = finished(&root, started["id"].as_str().unwrap()).await;
    let ids = set_run["tests"].as_array().unwrap().iter().filter_map(|case| case["id"].as_str())
        .collect::<std::collections::BTreeSet<_>>();
    assert_eq!(ids, [selected["id"].as_str().unwrap(), failure["id"].as_str().unwrap()].into_iter().collect());
    let files = set_run["evidence"]["report"]["files"].as_object().unwrap();
    assert_eq!(files.keys().map(String::as_str).collect::<Vec<_>>(), ["first/app.go", "passing/app.go"]);
}

#[tokio::test]
#[ignore = "requires Go on PATH"]
async fn go_module_coverage_binds_same_name_cases_and_reports_to_each_package() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    std::fs::write(root.join("go.mod"), "module example.org/module\n\ngo 1.22\n").unwrap();
    // The workspace would reject this module without the Projects GOWORK policy.
    std::fs::write(root.join("go.work"), "go 1.22\nuse ./unrelated\n").unwrap();
    for (dir, expected) in [(".", 42), ("child", 41)] {
        let folder = root.join(dir);
        std::fs::create_dir_all(&folder).unwrap();
        std::fs::write(folder.join("value.go"), "package fixture\nfunc value() int { return 42 }\n").unwrap();
        std::fs::write(folder.join("value_test.go"), format!(
            "package fixture\nimport \"testing\"\nfunc TestSame(t *testing.T) {{ if value() != {expected} {{ t.Fatal(\"unexpected value\") }} }}\n")).unwrap();
    }
    let invoke = |action| dispatch(&root, req(json!({"action":action,"path":"go.mod","language":"go"})));
    let listed = invoke("discover").await.unwrap();
    assert_eq!(listed["manifest"], "go.mod");
    let observed = |value: &Value| {
        value["tests"].as_array().unwrap().iter().map(|case|
            (case["id"].as_str().unwrap().to_owned(), case["path"].as_str().unwrap().to_owned()))
            .collect::<BTreeMap<_, _>>()
    };
    let cases = BTreeMap::from([
        ("example.org/module::TestSame::1".into(), "value_test.go".into()),
        ("example.org/module/child::TestSame::1".into(), "child/value_test.go".into()),
    ]);
    assert_eq!(observed(&listed), cases);
    let started = invoke("run").await.unwrap();
    let run = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(run["status"], "failed", "{run}");
    assert_eq!(run["identity"]["scope"], "go.mod");
    assert_eq!(observed(&run), cases);
    assert!(run["evidence"]["report"]["files"]["value.go"].is_object(), "{run}");
    assert!(run["evidence"]["report"]["files"]["child/value.go"].is_object(), "{run}");
}

#[tokio::test]
#[ignore = "requires Go on PATH"]
async fn real_go_coverage_retains_failed_outcomes_and_authored_block_starts() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    std::fs::create_dir(root.join(".hick-cache")).unwrap();
    std::fs::write(root.join("go.mod"), "module example.org/coverage\n\ngo 1.22\n").unwrap();
    let source = "package coverage\nfunc Choose(n int) int {\n if n > 0 { return 1 }\n return 0\n}\n";
    let tests = r#"package coverage
import ("os"; "testing")
func TestChosen(t *testing.T) {
    _ = os.WriteFile(".hick-cache/ran", nil, 0600)
    if Choose(1) == 1 { t.Fatal("selected failure") }
}
func TestSibling(t *testing.T) {}
"#;
    let author = format!("# Coverage example\n<hick:file path=\"app.go\">\n{source}</hick:file>\n<hick:file path=\"app_test.go\">\n{tests}</hick:file>\n");
    std::fs::write(root.join("Product.md"), &author).unwrap();
    std::fs::write(root.join("app.go"), source).unwrap();
    std::fs::write(root.join("app_test.go"), tests).unwrap();
    std::fs::write(root.join("excluded_test.go"), format!("//go:build hickory_fixture_excluded\n\n{tests}")).unwrap();

    std::fs::write(root.join(".hick-tests.json"), r#"{"groups":{"selected":{"selectors":["TestChosen"]}}}"#).unwrap();

    let listing = dispatch(&root, req(json!({"action":"discover","path":".","language":"go"}))).await.unwrap();
    assert_eq!(listing["tests"].as_array().unwrap().iter().map(|case| case["id"].as_str().unwrap()).collect::<Vec<_>>(),
        ["TestChosen", "TestSibling"]);
    assert_eq!(listing["tests"][0]["path"], "app_test.go", "{listing}");
    assert_eq!(listing["tests"][0]["line"], 3, "{listing}");
    assert_eq!(listing["mappings"]["app_test.go"]["3"]["path"], "Product.md", "{listing}");
    assert!(!root.join(".hick-cache/ran").exists(), "Native listing ran a test body");

    let started = dispatch(&root, req(json!({"action":"run","path":".","language":"go"}))).await.unwrap();
    let run = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(run["status"], "failed", "{run}");
    assert!(run["error"].is_null(), "{run}");
    let cases = run["tests"].as_array().unwrap();
    assert!(cases.iter().all(|case| case["duration_ms"].is_u64()), "{run}");
    assert_eq!(cases.iter().map(|case| (&case["runner_name"], &case["status"])).collect::<Vec<_>>(),
        [(&json!("TestChosen"), &json!("failed")), (&json!("TestSibling"), &json!("passed"))]);
    let file = &run["evidence"]["report"]["files"]["app.go"];
    assert_eq!(file["lines"]["3"], 1, "{run}");
    assert_eq!(file["lines"]["4"], 0, "{run}");
    assert_eq!(file["line_counts"], false);
    assert!(file["branches"].is_null());
    assert_eq!(run["mappings"]["app.go"]["3"]["path"], "Product.md");
    assert_eq!(cases[0]["path"], "app_test.go");
    assert_eq!(cases[0]["line"], 3);
    assert_eq!(run["mappings"]["app_test.go"]["3"]["path"], "Product.md");

    let alternate = root.join("Other.md");
    std::fs::write(&alternate, format!("# Also claims the tests\n<hick:file path=\"app_test.go\">\n{tests}</hick:file>\n")).unwrap();
    let links = crate::source_mapping::capture(&root, &snapshot(&root).unwrap(),
        &BTreeMap::from([("app_test.go".into(), vec![3])])).unwrap();
    assert!(links.get("app_test.go").is_none_or(|file| !file.contains_key(&3)), "{links:?}");
    std::fs::remove_file(alternate).unwrap();
    assert_eq!(std::fs::read_to_string(root.join("Product.md")).unwrap(), author);
    assert_eq!(std::fs::read_to_string(root.join("app.go")).unwrap(), source);

    let selected = dispatch(&root, req(json!({"action":"run","path":".","language":"go","group":"selected"}))).await.unwrap();
    let selected = finished(&root, selected["id"].as_str().unwrap()).await;
    assert!(selected["error"].is_null(), "{selected}");
    assert_eq!(selected["tests"].as_array().unwrap().len(), 1, "{selected}");
    assert_eq!(selected["tests"][0]["runner_name"], "TestChosen");

    let rerun = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await.unwrap();
    let rerun = finished(&root, rerun["id"].as_str().unwrap()).await;
    assert!(rerun["error"].is_null(), "{rerun}");
    assert_eq!(rerun["status"], "failed", "{rerun}");
    assert_eq!(rerun["tests"].as_array().unwrap().len(), 1, "{rerun}");
    assert_eq!(rerun["tests"][0]["id"], cases[0]["id"]);
    assert_eq!(rerun["evidence"]["report"]["files"]["app.go"]["lines"]["4"], 0, "{rerun}");

    let fixed = tests.replace("func TestChosen", "\nfunc TestChosen").replace("Choose(1) == 1", "Choose(1) != 1");
    std::fs::write(root.join("app_test.go"), &fixed).unwrap();
    std::fs::write(root.join("Product.md"), author.replace(tests, &fixed)).unwrap();
    let replay = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await.unwrap();
    let replay = finished(&root, replay["id"].as_str().unwrap()).await;
    assert_eq!(replay["status"], "completed", "{replay}");
    assert_eq!(replay["tests"].as_array().unwrap().len(), 1, "{replay}");
    assert_eq!(replay["tests"][0]["id"], cases[0]["id"]);
    assert_eq!(replay["tests"][0]["status"], "passed");
    assert_eq!(replay["tests"][0]["line"], 4);
    let historical = dispatch(&root, req(json!({"action":"get","id":run["id"]}))).await.unwrap();
    assert_eq!(historical["tests"][0]["status"], "failed");
    assert_eq!(historical["tests"][0]["line"], 3);

    std::fs::rename(root.join("app_test.go"), root.join("moved_test.go")).unwrap();
    let refused = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await.unwrap_err();
    assert!(refused.to_string().contains("original file"), "{refused}");
    std::fs::rename(root.join("moved_test.go"), root.join("app_test.go")).unwrap();

    std::fs::write(root.join("external_test.go"), r#"package coverage_test
import "testing"
func TestChosen(t *testing.T) { t.Fatal("duplicate name") }
"#).unwrap();
    let duplicate = dispatch(&root, req(json!({"action":"run","path":".","language":"go","group":"selected"}))).await.unwrap();
    let duplicate = finished(&root, duplicate["id"].as_str().unwrap()).await;
    assert_eq!(duplicate["tests"].as_array().unwrap().len(), 2, "{duplicate}");
    assert_ne!(duplicate["tests"][0]["id"], duplicate["tests"][1]["id"]);
    assert!(duplicate["tests"].as_array().unwrap().iter().all(|test| test["path"].is_null()));
    let refused = dispatch(&root, req(json!({"action":"rerun-failed","id":duplicate["id"]}))).await.unwrap_err();
    assert!(refused.to_string().contains("test name is ambiguous"), "{refused}");
}

#[tokio::test]
#[ignore = "requires Bats and kcov on PATH"]
async fn real_bats_kcov_retains_failed_result_and_mapped_bash_lines() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    std::fs::create_dir(root.join("spec")).unwrap();
    let app = r#"classify() {
  if [ "$1" -gt 0 ]; then
    printf '%s\n' positive
  else
    printf '%s\n' negative
  fi
}
"#;
    let authored = format!("# Bash product\n<hick:file path=\"app.bash\">\n{app}</hick:file>\n");
    std::fs::write(root.join("app.bash"), app).unwrap();
    std::fs::write(root.join("Product.md"), &authored).unwrap();
    std::fs::write(root.join("spec/choice.bats"), r#"@test "positive [branch]" {
  source "$BATS_TEST_DIRNAME/../app.bash"
  run classify 1
  [ "$output" = wrong ]
}
@test "positive b" {
  echo UNEXPECTED_BATS_SIBLING >&3
  return 1
}
"#).unwrap();
    std::fs::create_dir(root.join("other")).unwrap();
    std::fs::write(root.join("other/choice.bats"), r#"@test "positive [branch]" {
  [ 2 -eq 2 ]
}
"#).unwrap();
    std::fs::write(root.join(".hick-tests.json"), r#"{"groups":{"selected":{"selectors":["positive [branch]"]}}}"#).unwrap();
    let started = dispatch(&root, req(json!({"action":"run","path":".","language":"bats","group":"selected"}))).await.unwrap();
    let run = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(run["status"], "failed", "{run}");
    assert!(run["error"].is_null(), "{run}");
    let tests = run["tests"].as_array().unwrap();
    assert_eq!(tests.len(), 2, "{run}");
    let failure = tests.iter().find(|case| case["path"] == "spec/choice.bats").unwrap();
    let passing = tests.iter().find(|case| case["path"] == "other/choice.bats").unwrap();
    assert_ne!(failure["id"], passing["id"]);
    assert!(failure["id"].as_str().unwrap().starts_with("bats-v1:"));
    assert_eq!(failure["runner_name"], "positive [branch]");
    assert_eq!(passing["runner_name"], failure["runner_name"]);
    assert_eq!(failure["line"], 1);
    assert_eq!(passing["line"], 1);
    assert_eq!(failure["status"], "failed");
    assert_eq!(passing["status"], "passed");
    assert!(!run["output"].as_str().unwrap().contains("UNEXPECTED_BATS_SIBLING"));
    let file = &run["evidence"]["report"]["files"]["app.bash"];
    assert!(file["lines"]["3"].as_u64().unwrap() > 0, "{run}");
    assert_eq!(file["lines"]["5"], 0, "{run}");
    assert_eq!(file["line_counts"], false);
    assert_eq!(run["mappings"]["app.bash"]["3"]["path"], "Product.md");
    assert_eq!(std::fs::read_to_string(root.join("Product.md")).unwrap(), authored);
    assert_eq!(std::fs::read_to_string(root.join("app.bash")).unwrap(), app);
    assert_eq!(snapshot(&root).unwrap().len(), 5, "Collector artifacts must stay private");

    let rerun = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await.unwrap();
    let rerun = finished(&root, rerun["id"].as_str().unwrap()).await;
    assert!(rerun["error"].is_null(), "{rerun}");
    assert_eq!(rerun["tests"].as_array().unwrap().len(), 1, "{rerun}");
    assert_eq!(rerun["tests"][0]["id"], failure["id"]);
    assert!(!rerun["output"].as_str().unwrap().contains("UNEXPECTED_BATS_SIBLING"));

    // Selecting one file must exclude a same-name neighbor in the same directory.
    let selected_file = "spec/choice.bats";
    std::fs::write(root.join("spec/neighbor.bats"), r#"@test "positive [branch]" {
  echo WRONG_BATS_FILE >&3
  return 1
}
"#).unwrap();
    let listing = dispatch(&root, req(json!({"action":"discover","path":selected_file,"language":"bats"}))).await.unwrap();
    assert_eq!(listing["manifest"], selected_file);
    assert_eq!(listing["tests"].as_array().unwrap().len(), 2, "{listing}");
    assert!(listing["tests"].as_array().unwrap().iter().all(|case| case["path"] == selected_file));
    let started = dispatch(&root, req(json!({"action":"run","path":selected_file,"language":"bats"}))).await.unwrap();
    let scoped = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(scoped["identity"]["scope"], selected_file);
    assert_eq!(scoped["tests"].as_array().unwrap().len(), 2, "{scoped}");
    assert!(scoped["tests"].as_array().unwrap().iter().all(|case| case["path"] == selected_file));
    assert!(scoped["evidence"]["report"]["files"]["app.bash"].is_object(), "{scoped}");
    let started = dispatch(&root, req(json!({"action":"rerun-failed","id":scoped["id"]}))).await.unwrap();
    let scoped_replay = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(scoped_replay["manifest"], selected_file);
    assert_eq!(scoped_replay["tests"].as_array().unwrap().len(), 2, "{scoped_replay}");
    assert!(!scoped_replay["output"].as_str().unwrap().contains("WRONG_BATS_FILE"));

    let saved = std::fs::read_to_string(root.join(selected_file)).unwrap();
    let fixed = format!("\n{}", saved.replace("= wrong", "= positive")
        .replace("echo UNEXPECTED_BATS_SIBLING >&3\n  return 1", "return 0"));
    std::fs::write(root.join(selected_file), fixed).unwrap();
    let started = dispatch(&root, req(json!({"action":"rerun-failed","id":scoped["id"]}))).await.unwrap();
    let fixed_run = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(fixed_run["status"], "completed", "{fixed_run}");
    assert_eq!(fixed_run["manifest"], selected_file);
    assert_eq!(fixed_run["tests"].as_array().unwrap().len(), 2, "{fixed_run}");
    assert!(fixed_run["tests"].as_array().unwrap().iter().all(|case| case["path"] == selected_file && case["status"] == "passed"));
    let case = fixed_run["tests"].as_array().unwrap().iter()
        .find(|case| case["runner_name"] == "positive [branch]").unwrap();
    assert_eq!(case["id"], failure["id"]);
    assert_eq!(case["line"], 2);
    assert!(fixed_run["evidence"]["report"]["files"]["app.bash"].is_object(), "{fixed_run}");

    // A fresh native count must refuse a declaration that has been renamed.
    let path = root.join("spec/choice.bats");
    let moved = std::fs::read_to_string(&path).unwrap().replace("positive [branch]", "new name");
    std::fs::write(&path, moved).unwrap();
    let scoped_refusal = dispatch(&root, req(json!({"action":"rerun-failed","id":scoped["id"]}))).await.unwrap_err();
    assert!(scoped_refusal.to_string().contains("no longer has one saved declaration"), "{scoped_refusal}");
    let refused = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await.unwrap_err();
    assert!(refused.to_string().contains("does not select exactly"), "{refused}");
}

#[tokio::test]
#[ignore = "requires Chrome and istanbul-lib-instrument; exercises an actual app button"]
async fn real_manual_browser_collects_only_paths_exercised_after_start() {
    use futures::{SinkExt, StreamExt};
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let app = "function classify(n) { if (n < 0) return 'negative'; return 'positive'; } document.querySelector('#reject').onclick=()=>{ document.querySelector('#result').textContent=classify(-1); };";
    std::fs::write(root.join("app.js"), app).unwrap();
    let module = std::env::var("HICK_COVERAGE_INSTRUMENTER")
        .expect("Set HICK_COVERAGE_INSTRUMENTER to istanbul-lib-instrument's module path");
    let script = r#"const fs=require('fs');const instrumenter=require(process.argv[1]).createInstrumenter();const code=instrumenter.instrumentSync(fs.readFileSync(process.argv[2],'utf8'),process.argv[2]);fs.writeFileSync(process.argv[3],'<button id="reject">Reject invalid input</button><output id="result"></output><script>'+code+'</script>');"#;
    let output = std::process::Command::new("node")
        .args([
            "-e",
            script,
            &module,
            root.join("app.js").to_str().unwrap(),
            root.join("index.html").to_str().unwrap(),
        ])
        .output()
        .unwrap();
    assert!(
        output.status.success(),
        "{}",
        String::from_utf8_lossy(&output.stderr)
    );
    let chrome = tempfile::tempdir().unwrap();
    let mut child = tokio::process::Command::new(
        std::env::var("HICK_COVERAGE_CHROME").unwrap_or_else(|_| "google-chrome".into()),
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
    assert!(!port.is_empty(), "Chrome did not expose CDP");
    let url = format!("http://127.0.0.1:{port}");
    // Allow the page to register its event handler before taking the baseline.
    let mut started = None;
    for _ in 0..50 {
        match dispatch(&root,req(json!({"action":"manual-start","path":".","language":"typescript","url":url,"selector":"index.html","labels":["adversarial"]}))).await {Ok(v)=>{started=Some(v);break;},Err(_)=>tokio::time::sleep(std::time::Duration::from_millis(100)).await}
    }
    let start = started.expect("Instrumented browser session should start");
    let pages: Value = reqwest::get(format!("{url}/json/list"))
        .await
        .unwrap()
        .json()
        .await
        .unwrap();
    let page = pages
        .as_array()
        .unwrap()
        .iter()
        .find(|v| v["type"] == "page")
        .unwrap();
    let (mut socket, _) =
        tokio_tungstenite::connect_async(page["webSocketDebuggerUrl"].as_str().unwrap())
            .await
            .unwrap();
    socket.send(tokio_tungstenite::tungstenite::Message::Text(json!({"id":9,"method":"Runtime.evaluate","params":{"expression":"document.querySelector('#reject').click(); document.querySelector('#result').textContent","returnByValue":true}}).to_string())).await.unwrap();
    loop {
        let m = socket.next().await.unwrap().unwrap();
        if !m.is_text() {
            continue;
        }
        let v: Value = serde_json::from_str(m.to_text().unwrap()).unwrap();
        if v["id"] == 9 {
            assert_eq!(v["result"]["result"]["value"], "negative");
            break;
        }
    }
    socket.close(None).await.unwrap();
    let checkpoint=dispatch(&root,req(json!({"action":"browser-checkpoint","id":start["id"],"url":url,"selector":"index.html"}))).await.unwrap();
    let file = &checkpoint["evidence"]["report"]["files"]["app.js"];
    let branches = file["branches"].as_array().unwrap();
    assert!(branches.iter().any(|b| b["covered"] == true));
    assert!(branches.iter().any(|b| b["covered"] == false));
    assert_eq!(checkpoint["evidence"]["attribution"], "group");
    assert!(checkpoint["manual_verdict"].is_null());
    dispatch(&root, req(json!({"action":"stop","id":start["id"]})))
        .await
        .unwrap();
    child.kill().await.unwrap();
    println!(
        "Real manual app button reached the rejection branch; the alternate branch stayed uncovered"
    );
}

</storycode:copy>
<a id="f-19d841a0c554-real_manual_python_process_flushes_coverage_on_stop"></a>
### `real_manual_python_process_flushes_coverage_on_stop`

<storycode:copy id="f-19d841a0c554-real_manual_python_process_flushes_coverage_on_stop">
#[test]
fn coverage_history_keeps_live_manual_runs_with_a_full_history() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    std::fs::write(root.join("app.py"), "value = 1\n").unwrap();
    let mut active = store::new_record(&root, &root, &req(json!({"action":"manual-start","language":"python","path":"."}))).unwrap();
    active.started_ms = 0;
    active.status = "collecting".into();
    store::save(&root, &active).unwrap();
    for stamp in 1..=100 {
        let mut finished = active.clone();
        finished.id = store::fresh_id();
        finished.started_ms = stamp;
        finished.status = "completed".into();
        store::save(&root, &finished).unwrap();
    }
    let history = store::list(&root).unwrap();
    assert_eq!(history["total"], 101);
    assert_eq!(history["runs"].as_array().unwrap().len(), 100);
    assert_eq!(history["runs"][0]["id"], active.id);
    assert_eq!(history["runs"][1]["started_ms"], 100);
}

// Exercise cancellation in both the collector preflight and its test body
// without relying on a particular language toolchain or creating a report.
#[cfg(unix)]
#[tokio::test]
async fn automated_coverage_stop_retains_output_without_a_failed_verdict() {
    for during_version in [true, false] {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        std::fs::write(root.join("app.py"), "value = 1\n").unwrap();
        std::fs::create_dir(root.join(".hick-cache")).unwrap();
        let record = store::new_record(&root, &root, &req(json!({"action":"run","language":"python","path":"."}))).unwrap();
        let id = record.id.clone();
        let wait = ["sh", "-c", "trap 'echo interrupted; exit 0' INT; touch .hick-cache/ready; while :; do sleep 1; done"]
            .map(str::to_owned).to_vec();
        let artifacts = commands::PrivateArtifacts::new().unwrap();
        let plan = commands::Plan {
            go_replay: Vec::new(),
            argv: if during_version { ["sh", "-c", "touch .hick-cache/body"].map(str::to_owned).to_vec() } else { wait.clone() },
            exact_results: false,
            expected_case_ids: None,
            selected_declarations: BTreeMap::new(),
            report: artifacts.path().join("coverage"),
            result: artifacts.path().join("results"),
            artifacts: Some(artifacts),
            format: "lcov".into(),
            finish: Vec::new(),
            version: if during_version { wait } else { Vec::new() },
        };
        store::save(&root, &record).unwrap();
        runner::start(root.clone(), root.clone(), record, plan).unwrap();
        let ready = root.join(".hick-cache/ready");
        for _ in 0..200 {
            if ready.exists() { break; }
            tokio::time::sleep(std::time::Duration::from_millis(20)).await;
        }
        assert!(ready.exists());
        let reply = dispatch(&root, req(json!({"action":"stop","id":id}))).await.unwrap();
        assert_eq!(reply["status"], "stopping");
        let record = finished(&root, &id).await;
        assert_eq!(record["status"], "stopped", "{record}");
        assert!(record["error"].is_null() && record["evidence"].is_null(), "{record}");
        assert!(record["tests"].as_array().unwrap().is_empty());
        assert!(record["output"].as_str().unwrap().contains("interrupted"), "{record}");
        assert!(!root.join(".hick-cache/body").exists());
    }
}

#[tokio::test]
#[ignore = "requires pytest-cov; launches and stops a tiny instrumented app"]
async fn real_manual_python_process_flushes_coverage_on_stop() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let python = PathBuf::from(std::env::var("HICK_COVERAGE_PYTHON_ENV").unwrap())
        .join("bin/python")
        .to_string_lossy()
        .into_owned();
    std::fs::write(root.join("app.py"),"import time\nfrom pathlib import Path\ndef classify(n):\n    if n < 0:\n        return -1\n    return 1\nclassify(1)\nPath('.hick-cache/ready').write_text('ready')\nwhile True:\n    time.sleep(0.05)\n").unwrap();
    std::fs::write(root.join(".hick-tests.json"),json!({"manual":{"app":{"argv":[python,"-m","coverage","run","--branch","--data-file","{root}/.hick-cache/coverage/{run}/data","app.py"],"report":".hick-cache/coverage/{run}/manual.json","format":"coverage-py","finish":[python,"-m","coverage","json","--data-file","{root}/.hick-cache/coverage/{run}/data","-o","{report}"],"collector":"coverage.py","version":"fixture-installed"}}}).to_string()).unwrap();
    let start=dispatch(&root,req(json!({"action":"manual-start","path":".","language":"python","profile":"app","labels":["happy-path"]}))).await.unwrap();
    for _ in 0..100 {
        if root.join(".hick-cache/ready").exists() {
            break;
        }
        tokio::time::sleep(std::time::Duration::from_millis(50)).await;
    }
    assert!(
        root.join(".hick-cache/ready").exists(),
        "Instrumented app did not become ready"
    );
    dispatch(&root, req(json!({"action":"stop","id":start["id"]})))
        .await
        .unwrap();
    let end = finished(&root, start["id"].as_str().unwrap()).await;
    assert_eq!(end["status"], "completed", "{end}");
    assert_eq!(end["source_changed_during_run"], false);
    assert!(
        end["evidence"]["report"]["files"]["app.py"]["branches"]
            .as_array()
            .unwrap()
            .iter()
            .any(|b| b["covered"] == false)
    );
    assert!(end["manual_verdict"].is_null());
}

</storycode:copy>
<a id="f-19d841a0c554-real_failed_test_keeps_coverage_and_reruns_only_the_failure"></a>
### `real_failed_test_keeps_coverage_and_reruns_only_the_failure`

The default pytest project has no JUnit configuration. Its generated test's
retained result must link to the authored declaration and the replay must
capture the new line after a saved fix.

A separate pytest witness puts two configurations in the same directory,
forces one suite to fail, and checks that discovery, coverage and replay all
retain the selected INI. Changing only that INI must retire replay authority.

The Cargo witness checks that a workspace root includes both members even
when Cargo's default selection contains one. It then measures and replays a
failure from a single member manifest in the workspace working directory.

<storycode:copy id="f-19d841a0c554-real_failed_test_keeps_coverage_and_reruns_only_the_failure">
#[cfg(unix)]
#[tokio::test]
#[ignore = "requires Ruby with Minitest"]
async fn real_minitest_retains_failed_outcomes_and_authored_coverage() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    let source = "def answer(passed)\n  if passed\n    42\n  else\n    0\n  end\nend\n";
    std::fs::write(root.join("answer.rb"), source).unwrap();
    std::fs::write(root.join("Answer.md"), format!(
        "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n<h:file path=\"answer.rb\">\n{source}</h:file>\n</h:doc>\n"
    )).unwrap();
    let test_source = concat!(
        "require 'minitest/autorun'\n",
        "require_relative 'answer'\n",
        "class AnswerTest < Minitest::Test\n",
        "  def test_passed; File.write('unselected.log', 'ran'); assert_equal 42, answer(true); end\n",
        "  def test_failed; assert_equal 7, answer(true); end\n",
        "  def test_skipped; skip 'optional'; end\n",
        "end\n",
    );
    std::fs::write(root.join("answer_test.rb"), test_source).unwrap();
    std::fs::write(root.join(".hick-tests.json"), r#"{"groups":{
        "focused":{"selectors":["AnswerTest#test_failed"],"labels":["ruby-group"]},
        "missing":{"selectors":["AnswerTest#test_failed","test_passed"]}
    }}"#).unwrap();
    let missing = dispatch(&root, req(json!({"action":"run","path":".","language":"ruby","group":"missing"}))).await;
    assert!(missing.unwrap_err().to_string().contains("matches group selector test_passed"));
    let group = dispatch(&root, req(json!({"action":"run","path":".","language":"ruby","group":"focused"}))).await.unwrap();
    let group = finished(&root, group["id"].as_str().unwrap()).await;
    assert_eq!(group["group"], "focused", "{group}");
    assert!(group["labels"].as_array().unwrap().contains(&json!("ruby-group")));
    assert_eq!(group["tests"].as_array().unwrap().len(), 1, "{group}");
    assert_eq!(group["tests"][0]["runner_name"], "AnswerTest#test_failed", "{group}");
    assert_eq!(group["evidence"]["report"]["files"]["answer.rb"]["lines"]["3"], 1, "{group}");
    assert!(!root.join("unselected.log").exists());
    let started = dispatch(&root, req(json!({"action":"run","path":"answer.rb","language":"ruby"}))).await.unwrap();
    let run = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(run["status"], "failed", "{run}");
    let cases = run["tests"].as_array().unwrap();
    assert_eq!(cases.len(), 3, "{run}");
    let failed = cases.iter().find(|case| case["status"] == "failed").unwrap();
    assert_eq!(failed["runner_name"], "AnswerTest#test_failed", "{run}");
    assert_eq!(failed["path"], "answer_test.rb", "{run}");
    assert_eq!(failed["line"], 5, "{run}");
    assert!(cases.iter().any(|case| case["status"] == "passed"), "{run}");
    assert!(cases.iter().any(|case| case["status"] == "skipped"), "{run}");
    let lines = &run["evidence"]["report"]["files"]["answer.rb"]["lines"];
    assert_eq!(lines["3"], 2, "{run}");
    assert_eq!(lines["5"], 0, "{run}");
    assert_eq!(run["mappings"]["answer.rb"]["3"], json!({"path":"Answer.md","line":5}));
    std::fs::remove_file(root.join("unselected.log")).unwrap();
    std::fs::write(root.join("answer_test.rb"), format!("# moved declaration\n{test_source}")).unwrap();
    let replay = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await.unwrap();
    let replay = finished(&root, replay["id"].as_str().unwrap()).await;
    assert_eq!(replay["status"], "failed", "{replay}");
    let replay_cases = replay["tests"].as_array().unwrap();
    assert_eq!(replay_cases.len(), 1, "{replay}");
    assert_eq!(replay_cases[0]["id"], failed["id"]);
    assert_eq!(replay_cases[0]["line"], 6);
    assert_eq!(replay["evidence"]["report"]["files"]["answer.rb"]["lines"]["3"], 1);
    assert!(!root.join("unselected.log").exists());

    // The declaration still exists, but loading the file displaces its method.
    let changed = format!("{test_source}\nAnswerTest.define_method(:test_failed) {{ File.write('unexpected.log', 'ran') }}\n");
    std::fs::write(root.join("answer_test.rb"), changed).unwrap();
    let replay = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await.unwrap();
    let rejected = finished(&root, replay["id"].as_str().unwrap()).await;
    assert!(rejected["output"].as_str().unwrap().contains("could not confirm all requested methods"), "{rejected}");
    assert!(rejected["tests"].as_array().unwrap().is_empty());
    assert!(!root.join("unexpected.log").exists());
    assert!(!root.join("unselected.log").exists());

}

#[tokio::test]
#[ignore = "requires PHP with Xdebug or PCOV, and a local PHPUnit PHAR"]
async fn real_phpunit_retains_mapped_line_coverage_and_failed_outcomes() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    std::fs::create_dir_all(root.join("vendor/bin")).unwrap();
    std::fs::create_dir_all(root.join("src")).unwrap();
    std::fs::create_dir_all(root.join("tests")).unwrap();
    std::fs::copy(std::env::var("HICK_PHPUNIT_WITNESS").unwrap(), root.join("vendor/bin/phpunit")).unwrap();
    std::fs::write(root.join("composer.json"), "{}").unwrap();
    std::fs::write(root.join("phpunit.xml"), r#"<phpunit><testsuites><testsuite name="unit"><directory>tests</directory></testsuite></testsuites><source><include><directory suffix=".php">src</directory></include></source></phpunit>"#).unwrap();
    let source = "<?php\nfunction value(bool $flag): int {\n    if ($flag) {\n        return 42;\n    }\n    return 0;\n}\n";
    let authored = format!("<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n# Coverage\n<h:file path=\"src/Value.php\">\n{source}</h:file>\n</h:doc>\n");
    std::fs::write(root.join("src/Value.php"), source).unwrap();
    std::fs::write(root.join("Value.md"), &authored).unwrap();
    let tests = r#"<?php
namespace Fixture;
use PHPUnit\Framework\TestCase;
require_once __DIR__.'/../src/Value.php';
final class ValueTest extends TestCase {
    public function testPassed(): void { self::assertSame(42, \value(true)); }
    public static function values(): array { return [[42], 'chosen [+]' => [5]]; }
    #[\PHPUnit\Framework\Attributes\DataProvider('values')]
    public function testCase(int $expected): void { self::assertSame($expected, \value(true)); }
}
"#;
    std::fs::write(root.join("tests/ValueTest.php"), tests).unwrap();
    let discovery = dispatch(&root, req(json!({"action":"discover","path":".","language":"php"}))).await.unwrap();
    assert_eq!(discovery["tests"].as_array().unwrap().len(), 3, "{discovery}");
    let started = dispatch(&root, req(json!({"action":"run","path":".","language":"php"}))).await.unwrap();
    let run = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(run["status"], "failed", "{run}");
    let cases = run["tests"].as_array().unwrap();
    let failed = cases.iter().find(|case| case["status"] == "failed").unwrap();
    assert_eq!(failed["runner_name"], r#"Fixture\ValueTest::testCase with data set "chosen [+]""#, "{run}");
    assert_eq!(failed["path"], "tests/ValueTest.php", "{run}");
    assert_eq!(failed["line"], 9, "{run}");
    assert!(cases.iter().any(|case| case["status"] == "passed"), "{run}");
    let lines = &run["evidence"]["report"]["files"]["src/Value.php"]["lines"];
    assert!(lines["4"].as_u64().is_some_and(|hits| hits > 0), "{run}");
    assert_eq!(lines["6"], 0, "{run}");
    assert_eq!(run["mappings"]["src/Value.php"]["4"], json!({"path":"Value.md","line":7}));
    assert_eq!(std::fs::read_to_string(root.join("Value.md")).unwrap(), authored);
    assert!(!root.join(".phpunit.cache").exists());
    // A harmless source edit forces a fresh listing before selecting the data set.
    std::fs::write(root.join("tests/ValueTest.php"), tests.replacen("<?php", "<?php\n// saved revision", 1)).unwrap();
    let rerun = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await.unwrap();
    let rerun = finished(&root, rerun["id"].as_str().unwrap()).await;
    assert_eq!(rerun["status"], "failed", "{rerun}");
    let rerun_cases = rerun["tests"].as_array().unwrap();
    assert_eq!(rerun_cases.len(), 1, "{rerun}");
    assert_eq!(rerun_cases[0]["id"], failed["id"]);
    assert_eq!(rerun_cases[0]["line"], 10);
    assert!(!rerun["evidence"].is_null(), "{rerun}");

    // Renaming the data set makes the old native identity unavailable.
    std::fs::write(root.join("tests/ValueTest.php"), tests.replace("chosen [+]", "renamed")).unwrap();
    let missing = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await;
    assert!(missing.unwrap_err().to_string().contains("no longer"), "must refuse a removed data set");
}


#[tokio::test]
#[ignore = "requires cargo-llvm-cov and llvm-tools for the selected Cargo toolchain"]
async fn cargo_coverage_preserves_explicit_workspace_and_member_scope() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    std::fs::write(root.join("Cargo.toml"),
        "[workspace]\nresolver = '3'\nmembers = ['first', 'second']\ndefault-members = ['first']\n").unwrap();
    for (package, expected) in [("first", 42), ("second", 41)] {
        let dir = root.join(package);
        std::fs::create_dir_all(dir.join("src")).unwrap();
        std::fs::write(dir.join("Cargo.toml"),
            format!("[package]\nname = '{package}'\nversion = '0.0.0'\nedition = '2024'\n")).unwrap();
        let source = format!(
            "pub fn meaning() -> u32 {{ 42 }}\n#[test]\nfn test_{package}() {{\n    assert_eq!(meaning(), {expected});\n}}\n");
        std::fs::write(dir.join("src/lib.rs"), &source).unwrap();
        if package == "second" {
            let author = format!("<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n# Tests\n<h:file path=\"src/lib.rs\">\n{source}</h:file>\n</h:doc>\n");
            std::fs::write(dir.join("Tests.md"), author).unwrap();
        }
    }
    let run = |action, path| dispatch(&root, req(json!({"action":action,"path":path,"language":"rust"})));
    let workspace = run("discover", "Cargo.toml").await.unwrap();
    assert_eq!(workspace["manifest"], "Cargo.toml");
    assert_eq!(workspace["tests"].as_array().unwrap().len(), 2, "{workspace}");
    let manifest = "second/Cargo.toml";
    let single = run("discover", manifest).await.unwrap();
    assert_eq!(single["tests"].as_array().unwrap().len(), 1, "{single}");
    assert_eq!(single["tests"][0]["id"], "test_second");
    let queued = run("run", "Cargo.toml").await.unwrap();
    let all = finished(&root, queued["id"].as_str().unwrap()).await;
    assert_eq!(all["status"], "failed", "{all}");
    assert_eq!(all["tests"].as_array().unwrap().len(), 2, "{all}");
    assert!(all["evidence"]["report"]["files"].get("first/src/lib.rs").is_some(), "{all}");
    let failure = all["tests"].as_array().unwrap().iter().find(|test| test["id"] == "test_second").unwrap();
    assert_eq!(failure["failure_location"], json!({"path":"second/src/lib.rs","line":4}), "{failure}");
    assert_eq!(all["mappings"]["second/src/lib.rs"]["4"], json!({"path":"second/Tests.md","line":7}));
    let queued = run("run", manifest).await.unwrap();
    let selected = finished(&root, queued["id"].as_str().unwrap()).await;
    assert_eq!(selected["status"], "failed", "{selected}");
    assert_eq!(selected["identity"]["scope"], manifest);
    assert_eq!(selected["tests"].as_array().unwrap().len(), 1, "{selected}");
    let files = &selected["evidence"]["report"]["files"];
    assert!(files.get("second/src/lib.rs").is_some() && files.get("first/src/lib.rs").is_none(), "{selected}");
    let queued = dispatch(&root, req(json!({"action":"rerun-failed","id":selected["id"]}))).await.unwrap();
    let rerun = finished(&root, queued["id"].as_str().unwrap()).await;
    assert_eq!(rerun["status"], "failed", "{rerun}");
    assert_eq!(rerun["manifest"], manifest);
    assert_eq!(rerun["tests"].as_array().unwrap().len(), 1, "{rerun}");
    assert_eq!(rerun["tests"][0]["id"], "test_second");
    assert_eq!(rerun["tests"][0]["failure_location"], failure["failure_location"], "{rerun}");
    assert_eq!(rerun["mappings"]["second/src/lib.rs"]["4"], json!({"path":"second/Tests.md","line":7}));
}

#[cfg(unix)]
#[tokio::test]
#[ignore = "requires HICK_COVERAGE_PYTHON_ENV with pytest-cov"]
async fn explicit_pytest_ini_binds_discovery_coverage_and_replay() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    std::os::unix::fs::symlink(
        std::env::var("HICK_COVERAGE_PYTHON_ENV").unwrap(),
        root.join(".venv"),
    ).unwrap();
    let app = root.join("suite");
    std::fs::create_dir_all(app.join("selected")).unwrap();
    std::fs::create_dir_all(app.join("default")).unwrap();
    std::fs::write(root.join("pyproject.toml"), "[tool.uv.workspace]\nmembers = ['suite']\n").unwrap();
    std::fs::write(app.join("pyproject.toml"), "[project]\nname = 'suite'\n").unwrap();
    std::fs::write(app.join("pytest.ini"), "[pytest]\ntestpaths = default\n").unwrap();
    std::fs::write(app.join(".pytest.ini"), "[pytest]\ntestpaths = selected\n").unwrap();
    std::fs::write(app.join("value.py"), "def value():\n    return 42\n").unwrap();
    std::fs::write(app.join("selected/test_value.py"), "from value import value\ndef test_selected():\n    assert value() == 41\n").unwrap();
    std::fs::write(app.join("default/test_default.py"), "def test_default():\n    assert False\n").unwrap();
    let manifest = "suite/.pytest.ini";
    let invoke = |action| dispatch(&root, req(json!({"action":action,"path":manifest,"language":"python"})));
    let listing = invoke("discover").await.unwrap();
    assert_eq!(listing["manifest"], manifest);
    assert_eq!(listing["tests"].as_array().unwrap().len(), 1, "{listing}");
    assert_eq!(listing["tests"][0]["id"], "selected/test_value.py::test_selected");
    let started = invoke("run").await.unwrap();
    let failed = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(failed["status"], "failed", "{failed}");
    assert_eq!(failed["identity"]["scope"], manifest);
    assert_eq!(failed["tests"].as_array().unwrap().len(), 1, "{failed}");
    assert!(!failed["evidence"].is_null(), "{failed}");
    let replay = || dispatch(&root, req(json!({"action":"rerun-failed","id":failed["id"]})));
    let queued = replay().await.unwrap();
    let rerun = finished(&root, queued["id"].as_str().unwrap()).await;
    assert_eq!(rerun["manifest"], manifest);
    assert_eq!(rerun["tests"].as_array().unwrap().len(), 1, "{rerun}");
    assert_eq!(rerun["tests"][0]["id"], failed["tests"][0]["id"]);
    std::fs::write(app.join(".pytest.ini"), "[pytest]\ntestpaths = default\n").unwrap();
    assert!(replay().await.unwrap_err().to_string().contains("manifest changed"));
}

#[tokio::test]
#[ignore = "requires pytest-cov; verifies failed-run evidence and targeted reruns"]
async fn real_failed_test_keeps_coverage_and_reruns_only_the_failure() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path().canonicalize().unwrap();
    #[cfg(unix)]
    std::os::unix::fs::symlink(
        std::env::var("HICK_COVERAGE_PYTHON_ENV").unwrap(),
        root.join(".venv"),
    )
    .unwrap();
    std::fs::write(
        root.join("app.py"),
        "def classify(n):\n    if n<0:\n        return 'negative'\n    return 'positive'\n",
    )
    .unwrap();
    let tests = "from app import classify\ndef test_positive():\n    assert classify(1) == 'positive'\ndef test_rejection():\n    assert classify(-1) == 'WRONG'\n";
    let write_tests = |tests: &str| {
        std::fs::write(root.join("test_app.py"), tests).unwrap();
        let author = format!(
            "<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n# Tests\n<h:file path=\"test_app.py\">\n{tests}</h:file>\n</h:doc>\n"
        );
        std::fs::write(root.join("Tests.md"), author).unwrap();
    };
    write_tests(tests);
    let listing = dispatch(&root, req(json!({"action":"discover","path":".","language":"python"}))).await.unwrap();
    let listed = listing["tests"].as_array().unwrap().iter()
        .find(|test| test["id"] == "test_app.py::test_rejection").unwrap();
    assert_eq!(listed["line"], 4, "{listing}");
    assert_eq!(listing["mappings"]["test_app.py"]["4"], json!({"path":"Tests.md","line":7}));
    let started = dispatch(
        &root,
        req(json!({"action":"run","path":".","language":"python"})),
    )
    .await
    .unwrap();
    let failed = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(failed["status"], "failed", "{failed}");
    assert!(!failed["evidence"].is_null());
    assert_eq!(
        failed["tests"]
            .as_array()
            .unwrap()
            .iter()
            .filter(|t| t["status"] == "failed")
            .count(),
        1
    );
    let failed_case = failed["tests"].as_array().unwrap().iter()
        .find(|test| test["status"] == "failed").unwrap();
    assert_eq!(failed_case["path"], "test_app.py", "{failed_case}");
    assert_eq!(failed_case["line"], 4, "{failed_case}");
    assert_eq!(failed_case["failure_location"], json!({"path":"test_app.py","line":5}), "{failed_case}");
    assert_eq!(failed["mappings"]["test_app.py"]["5"], json!({"path":"Tests.md","line":8}));
    assert_eq!(failed["mappings"]["test_app.py"]["4"], json!({"path":"Tests.md","line":7}));
    write_tests(&tests.replace("def test_rejection", "\ndef test_rejection")
        .replace("'WRONG'", "'negative'"));
    let started = dispatch(
        &root,
        req(json!({"action":"rerun-failed","id":failed["id"]})),
    )
    .await
    .unwrap();
    let rerun = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(rerun["status"], "completed", "{rerun}");
    assert_eq!(rerun["tests"].as_array().unwrap().len(), 1);
    assert_eq!(rerun["tests"][0]["id"], "test_app.py::test_rejection");
    let comparison = dispatch(&root, req(json!({
        "action":"compare","metric":"tests","id":rerun["id"],"other":failed["id"]
    }))).await.unwrap();
    assert_eq!(comparison["same_source"], false);
    let changes = comparison["changes"].as_array().unwrap();
    assert!(changes.iter().any(|row| row["id"] == "test_app.py::test_rejection"
        && row["selected"] == "passed" && row["other"] == "failed"
        && row["other_has_failure_location"] == true), "{comparison}");
    assert_eq!(comparison["outside_selection"], 1, "{comparison}");
    assert_eq!(changes.len(), 1, "{comparison}");
    assert_eq!(rerun["tests"][0]["line"], 5, "{rerun}");
    assert_eq!(rerun["mappings"]["test_app.py"]["5"], json!({"path":"Tests.md","line":8}));
    assert_eq!(
        store::view(&root, failed["id"].as_str().unwrap()).unwrap()["source_state"],
        "historical"
    );
}
</storycode:copy>


### Retain an original collector after physical root replacement

The disposable shell collector pauses after admission. The witness renames its original workspace, puts an independent directory at the original spelling, then releases the process. Relative writes must stay in the held original directory, while reports use independent private artifacts. The original API scope still returns the terminal result as historical and refuses a new run. A second case replaces the record bucket while its source root stays unchanged: persistence refuses that replacement and the immutable in-process outcome remains readable. A separate artifact replacement witness checks that foreign reports have no import authority and foreign paths survive cleanup. The opt-in installed-pytest witness replaces the root while a genuine test waits, then checks late import bytecode and pytest cache publication: held cwd alone is insufficient because pytest captures an absolute rootdir. Automatic and discovery commands direct those caches to independent private artifacts, without claiming frozen source reads.

The F# and Visual Basic fixtures verify the named listing and structured
source response against the same saved hashes. Each discovered case lands in
the corresponding authored declaration. After execution, a failure frame
maps back to the same author document and failed-only replay keeps the native
identity.

<storycode:copy id="collector-owned-root-witness">
#[cfg(unix)]
#[tokio::test]
async fn owned_collector_retains_outcome_without_writing_replacement_roots_or_stores(){
 use std::{sync::Arc,time::Duration};
 for replace_root in [true,false] {
  let temporary=tempfile::tempdir().unwrap();let root=temporary.path().join("workspace");std::fs::create_dir(&root).unwrap();let root=root.canonicalize().unwrap();std::fs::write(root.join("app.py"),"answer=42\n").unwrap();
  let scope=Arc::new(crate::serve::resource_inputs::RootIdentity::bind(&root));
  let request=Request{action:"run".into(),path:".".into(),language:"python".into(),..Default::default()};
  let mut record=store::new_record(&root,&root,&request).unwrap();let mut plan=commands::automated(&root,&root,&mut record,&[]).unwrap();
  let ready=temporary.path().join("ready");let release=temporary.path().join("release");
  let script="touch \"$1\"; while [ ! -f \"$2\" ]; do sleep 0.02; done; mkdir -p .hick-cache; printf original > .hick-cache/collector-write; printf '%s' '{\"files\":{\"app.py\":{\"executed_lines\":[1],\"missing_lines\":[]}}}' > \"$3\"; printf '%s' '<testsuite><testcase classname=\"app\" name=\"works\" file=\"app.py\" line=\"0\"/></testsuite>' > \"$4\"";
  plan.argv=vec!["/bin/sh".into(),"-c".into(),script.into(),"owned-collector".into(),ready.display().to_string(),release.display().to_string(),plan.report.display().to_string(),plan.result.display().to_string()];plan.version.clear();
  store::save(&root,&record).unwrap();runner::start(root.clone(),root.clone(),record.clone(),plan).unwrap();
  for _ in 0..200 {if ready.exists(){break}tokio::time::sleep(Duration::from_millis(10)).await;}assert!(ready.exists());
  let moved=temporary.path().join("original");
  if replace_root {std::fs::rename(&root,&moved).unwrap();std::fs::create_dir(&root).unwrap();std::fs::write(root.join("app.py"),"answer=42\n").unwrap();}
  else {std::fs::rename(root.join(".hick-cache/coverage"),&moved).unwrap();std::fs::create_dir(root.join(".hick-cache/coverage")).unwrap();}
  std::fs::write(&release,"release").unwrap();
  for _ in 0..200 {if !runner::active(&root,&record.id){break}tokio::time::sleep(Duration::from_millis(10)).await;}assert!(!runner::active(&root,&record.id));
  let retained=runner::retained(&root,&record.id).unwrap();assert_eq!(retained.status,"completed");assert_eq!(retained.tests.len(),1);assert!(retained.evidence.is_some());
  if replace_root {assert!(runner::owns_outcome(&root,&scope,&record.id));assert!(!runner::owns_outcome(&root,&crate::serve::resource_inputs::RootIdentity::bind(&root),&record.id));assert!(!root.join(".hick-cache").exists());assert_eq!(std::fs::read_to_string(moved.join(".hick-cache/collector-write")).unwrap(),"original");let value=dispatch_scoped(&root,scope.clone(),Request{action:"get".into(),id:Some(record.id.clone()),..Default::default()}).await.unwrap();assert_eq!(value["authority"],"historical-unverified");assert_eq!(value["status"],"completed");assert!(dispatch_scoped(&root,scope,request).await.is_err());}
  else {assert_eq!(std::fs::read_dir(root.join(".hick-cache/coverage")).unwrap().count(),0);assert_eq!(store::view(&root,&record.id).unwrap()["status"],"completed");assert!(store::list(&root).unwrap()["runs"].as_array().unwrap().iter().any(|value|value["id"]==record.id&&value["status"]=="completed"));}
 }
}

#[cfg(unix)]
#[test]
fn private_artifact_replacement_retires_report_authority_and_preserves_foreign_cleanup(){
 let temporary=tempfile::tempdir().unwrap();let root=temporary.path().canonicalize().unwrap();std::fs::write(root.join("app.py"),"value=1\n").unwrap();let request=Request{action:"run".into(),path:".".into(),language:"python".into(),..Default::default()};let mut record=store::new_record(&root,&root,&request).unwrap();let plan=commands::automated(&root,&root,&mut record,&[]).unwrap();
 let artifacts=plan.artifacts.as_ref().unwrap();let path=artifacts.path().to_path_buf();let moved=root.join("original-artifacts");std::fs::rename(&path,&moved).unwrap();std::fs::create_dir(&path).unwrap();std::fs::write(path.join("foreign"),"retain").unwrap();assert!(artifacts.check().is_err());drop(plan);assert_eq!(std::fs::read_to_string(path.join("foreign")).unwrap(),"retain");std::fs::remove_dir_all(path).unwrap();
}

#[test]
fn missing_collector_history_reads_do_not_create_storage(){
 let temporary=tempfile::tempdir().unwrap();let root=temporary.path().canonicalize().unwrap();assert!(store::load(&root,&"1".repeat(32)).is_err());assert!(!root.join(".hick-cache").exists());assert_eq!(store::list(&root).unwrap()["total"],0);assert!(!root.join(".hick-cache").exists());
}

#[cfg(unix)]
#[tokio::test]
#[ignore="requires installed pytest-cov; replaces a disposable root while real pytest is running"]
async fn real_python_root_replacement_retains_outcome_without_foreign_collector_caches(){
 use std::{sync::Arc,time::Duration};
 let temporary=tempfile::tempdir().unwrap();let root=temporary.path().join("workspace");std::fs::create_dir(&root).unwrap();let root=root.canonicalize().unwrap();let ready=temporary.path().join("ready");let release=temporary.path().join("release");
 let tests=format!("from pathlib import Path\nimport time\ndef test_held_directory():\n    Path({:?}).write_text('ready')\n    while not Path({:?}).exists(): time.sleep(0.02)\n    import late\n    Path('.hick-cache/collector-relative').write_text('original')\n    assert late.value() == 42\n",ready.to_str().unwrap(),release.to_str().unwrap());
 let sources=[("late.py","def value():\n    return 42\n".to_string()),("test_app.py",tests),("pyproject.toml","[project]\nname='owned-authority'\nversion='0.0.0'\n[tool.pytest.ini_options]\njunit_family='xunit1'\n".to_string())];
 let environment=std::env::var("HICK_COVERAGE_PYTHON_ENV").expect("HICK_COVERAGE_PYTHON_ENV must point to installed pytest-cov");
 for (path,text) in &sources{std::fs::write(root.join(path),text).unwrap();}std::os::unix::fs::symlink(&environment,root.join(".venv")).unwrap();
 let scope=Arc::new(crate::serve::resource_inputs::RootIdentity::bind(&root));let started=dispatch_scoped(&root,scope.clone(),req(json!({"action":"run","path":".","language":"python"}))).await.unwrap();let id=started["id"].as_str().unwrap();
 for _ in 0..600{if ready.exists(){break}tokio::time::sleep(Duration::from_millis(20)).await;}assert!(ready.exists(),"Real pytest body never reached the admission marker");
 let moved=temporary.path().join("original");std::fs::rename(&root,&moved).unwrap();std::fs::create_dir(&root).unwrap();for (path,text) in &sources{std::fs::write(root.join(path),text).unwrap();}std::os::unix::fs::symlink(&environment,root.join(".venv")).unwrap();std::fs::write(release,"release").unwrap();
 let mut result=json!(null);for _ in 0..600{result=dispatch_scoped(&root,scope.clone(),req(json!({"action":"get","id":id}))).await.unwrap();if result["status"]!="running"{break}tokio::time::sleep(Duration::from_millis(20)).await;}
 assert_eq!(result["status"],"completed","{result}");assert_eq!(result["tests"].as_array().unwrap().len(),1);assert!(!result["evidence"].is_null());assert_eq!(result["authority"],"historical-unverified");assert_eq!(result["source_state"],"historical");for cache in [".hick-cache",".pytest_cache","__pycache__"]{assert!(!root.join(cache).exists(),"Real collector wrote foreign cache {cache}");}assert_eq!(std::fs::read_to_string(moved.join(".hick-cache/collector-relative")).unwrap(),"original");assert!(dispatch_scoped(&root,scope,req(json!({"action":"run","path":".","language":"python"}))).await.is_err());
}

#[cfg(unix)]
#[tokio::test]
#[ignore="requires .NET SDK 10.0.401, .NET 8 runtime, and pinned xUnit packages"]
async fn real_vstest_multi_target_discovery_and_named_run() {
    use crate::serve::source_tests::{self, Request as SourceRequest, RunRequest, RunInput, Selection};
    use axum::{Json, extract::State};
    let directory=tempfile::tempdir().unwrap();
    let root=directory.path().canonicalize().unwrap();
    std::fs::write(root.join("global.json"),r#"{"sdk":{"version":"10.0.401","rollForward":"disable"}}"#).unwrap();
    std::fs::write(root.join("Tests.csproj"),r#"<Project Sdk="Microsoft.NET.Sdk">
        <PropertyGroup><TargetFrameworks>net8.0;net10.0</TargetFrameworks><IsTestProject>true</IsTestProject><NuGetAudit>false</NuGetAudit></PropertyGroup>
        <ItemGroup><PackageReference Include="Microsoft.NET.Test.Sdk" Version="17.14.1"/><PackageReference Include="xunit" Version="2.9.3"/><PackageReference Include="xunit.runner.visualstudio" Version="3.1.1"/></ItemGroup>
        </Project>"#).unwrap();
    let events=root.join(".hick-cache/bodies");
    let source=r#"using Xunit;
using System.IO;
public class Suite {
    static void Record(string name) {
        var path=@"__EVENTS__";
        Directory.CreateDirectory(Path.GetDirectoryName(path)!);
        File.AppendAllText(path,name+"\n");
    }
    [Fact] public void Shared() { Record(System.Runtime.InteropServices.RuntimeInformation.FrameworkDescription); }
#if NET8_0
    [Fact] public void Changed() { Record("wrong"); }
    [Fact] public void EightOnly() { Record("wrong"); }
#else
    [Fact] public void Changed() { Record("wrong"); }
    [Fact] public void TenOnly() { Record("wrong"); }
#endif
}
"#.replace("__EVENTS__",&events.to_str().unwrap().replace('"',"\"\""));
    std::fs::write(root.join("Tests.cs"),&source).unwrap();
    std::fs::write(root.join("Tests.md"),format!("<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n<h:file path=\"Tests.cs\">\n{source}</h:file>\n</h:doc>\n")).unwrap();
    let before=snapshot(&root).unwrap();
    let listing=dispatch(&root,req(json!({"action":"discover","path":"Tests.csproj","language":"csharp","source_locations":false}))).await.unwrap();
    assert_eq!(listing["tests"].as_array().unwrap().len(),6,"{listing}");
    assert!(!events.exists());
    let locations=dispatch(&root,req(json!({"action":"discover-source","path":"Tests.csproj","language":"csharp"}))).await.unwrap();
    assert_eq!(locations["source_state"],"current","{locations}");
    assert_eq!(locations["source_hashes"],listing["source_hashes"]);
    let rows=locations["tests"].as_array().unwrap();
    assert_eq!(rows.len(),4,"{locations}");
    let shared=rows.iter().filter(|row|row["id"]=="Suite.Shared").collect::<Vec<_>>();
    assert_eq!(shared.len(),2);
    assert_eq!(shared[0]["line"],shared[1]["line"]);
    assert!(rows.iter().all(|row|row["path"]=="Tests.cs"));
    assert!(rows.iter().any(|row|row["id"]=="Suite.EightOnly"));
    assert!(rows.iter().any(|row|row["id"]=="Suite.TenOnly"));
    let line=shared[0]["line"].as_u64().unwrap();
    assert_eq!(locations["mappings"]["Tests.cs"][line.to_string()],json!({"path":"Tests.md","line":line+2}));
    assert!(!events.exists(),"Discovery executed a test body");
    let analysis=SourceRequest{path:"Tests.cs".into(),source:source.clone(),project_entry:None,sources:BTreeMap::new(),capture:false};
    let facts=source_tests::scan(&root,&analysis).unwrap();
    let candidate=facts.candidates.iter().find(|item|item.name=="Shared").unwrap();
    let mut request=RunRequest{version:1,input:RunInput::Saved{},analysis,fingerprint:facts.fingerprint,candidate_id:candidate.id.clone(),selection:Selection::NameFilter{}};
    let state=crate::serve::prepare(crate::serve::ServeOptions{target:root.clone(),port:0,params:vec![],executor:crate::ExecutorChoice::Local,key_store_path:None,ui_settings_path:None}).await.unwrap().state;
    let Json(offer)=source_tests::run(State(state.clone()),Json(request.clone())).await.unwrap();
    assert_eq!(offer["kind"],"framework_choice");
    assert!(!events.exists());
    request.input=RunInput::SavedFramework{framework:"net8.0".into(),manifest_hash:offer["plan"]["framework_choices"]["manifest_hash"].as_str().unwrap().into()};
    let Json(receipt)=source_tests::run(State(state.clone()),Json(request)).await.unwrap();
    assert_eq!(receipt["target_framework"],"net8.0");
    let id=receipt["id"].as_str().unwrap();
    let mut exit=None;
    for _ in 0..600 {
        exit=state.terminals.summaries().into_iter().find(|session|session.id==id).and_then(|session|session.exit_code);
        if exit.is_some() {break;}
        tokio::time::sleep(std::time::Duration::from_millis(100)).await;
    }
    assert_eq!(exit,Some(0),"{receipt}");
    let bodies=std::fs::read_to_string(events).unwrap();
    assert!(bodies.trim().starts_with(".NET 8."),"{bodies}");
    assert_eq!(bodies.lines().count(),1,"{bodies}");
    assert_eq!(snapshot(&root).unwrap(),before);
}

#[tokio::test]
#[ignore="requires .NET SDK10.0.401 and pinned NuGet packages/reachable restore"]
async fn real_csharp_discovery_failed_coverage_and_failed_only_rerun(){
 let temporary=tempfile::tempdir().unwrap();let root=temporary.path().canonicalize().unwrap();std::fs::create_dir(root.join("Product")).unwrap();
 std::fs::write(root.join("global.json"),r#"{"sdk":{"version":"10.0.401","rollForward":"disable"}}"#).unwrap();
 std::fs::write(root.join("App.Tests.csproj"),r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><TargetFramework>net10.0</TargetFramework><IsTestProject>true</IsTestProject><Nullable>enable</Nullable></PropertyGroup><ItemGroup><Compile Remove="Product/**/*.cs"/><ProjectReference Include="Product/Product.csproj"/><PackageReference Include="Microsoft.NET.Test.Sdk" Version="17.14.1"/><PackageReference Include="xunit" Version="2.9.3"/><PackageReference Include="xunit.runner.visualstudio" Version="3.1.1"/><PackageReference Include="coverlet.collector" Version="6.0.4"/></ItemGroup></Project>"#).unwrap();
 std::fs::write(root.join("Product/Product.csproj"),r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><TargetFramework>net10.0</TargetFramework></PropertyGroup></Project>"#).unwrap();std::fs::write(root.join("Product/Code.cs"),"public class Product {public static int Classify(int n){if(n<0)return -1;return 1;}}\n").unwrap();
 let events=root.join(".hick-cache/executions");let test=r#"using Xunit;using System.IO;public class App {static void Record(string name){var path=@"__EVENTS__";Directory.CreateDirectory(Path.GetDirectoryName(path)!);File.AppendAllText(path,name+"\n");}[Fact]public void Positive(){Record("positive");Assert.Equal(1,Product.Classify(1));}[Fact]public void Negative(){Record("negative");Assert.Equal(1,Product.Classify(-1));}}"#.replace("__EVENTS__",&events.to_str().unwrap().replace('"',"\"\""));std::fs::write(root.join("App.cs"),&test).unwrap();
 let author=format!("<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n# Tests\n<h:file path=\"App.cs\">\n{test}</h:file>\n</h:doc>\n");
 std::fs::write(root.join("Tests.md"),author).unwrap();
 let before=snapshot(&root).unwrap();
 let listing=dispatch(&root,req(json!({"action":"discover","path":".","language":"csharp"}))).await.unwrap();assert_eq!(listing["tests"].as_array().unwrap().iter().map(|test|test["id"].as_str().unwrap()).collect::<std::collections::BTreeSet<_>>(),std::collections::BTreeSet::from(["App.Positive","App.Negative"]));assert!(!events.exists(),"Discovery executed a test body");
 #[cfg(unix)]
 {
     let listed = listing["tests"].as_array().unwrap().iter().find(|test| test["id"] == "App.Negative").unwrap();
     assert_eq!(listed["path"], "App.cs", "{listing}");
     assert_eq!(listed["line"], 1, "{listing}");
     assert_eq!(listing["mappings"]["App.cs"]["1"], json!({"path":"Tests.md","line":4}), "{listing}");
 }
 let started=dispatch(&root,req(json!({"action":"run","path":".","language":"csharp"}))).await.unwrap();let failed=finished(&root,started["id"].as_str().unwrap()).await;assert_eq!(failed["status"],"failed","{failed}");assert_eq!(failed["tests"].as_array().unwrap().len(),2);assert_eq!(failed["tests"].as_array().unwrap().iter().filter(|test|test["status"]=="failed").count(),1);assert!(failed["evidence"]["report"]["files"].as_object().unwrap().contains_key("Product/Code.cs"));
 let failed_case=failed["tests"].as_array().unwrap().iter().find(|test|test["status"]=="failed").unwrap();
 assert_eq!(failed_case["path"],"App.cs","{failed_case}");
 assert_eq!(failed_case["line"],1,"{failed_case}");
 assert_eq!(failed["mappings"]["App.cs"]["1"]["path"],"Tests.md","{failed}");
 assert_eq!(failed["mappings"]["App.cs"]["1"]["line"],4,"{failed}");

 let started=dispatch(&root,req(json!({"action":"rerun-failed","id":failed["id"]}))).await.unwrap();let rerun=finished(&root,started["id"].as_str().unwrap()).await;assert_eq!(rerun["status"],"failed","{rerun}");assert_eq!(rerun["tests"].as_array().unwrap().len(),1);assert_eq!(rerun["tests"][0]["id"],"App.Negative");assert!(rerun["evidence"]["report"]["files"].as_object().unwrap().contains_key("Product/Code.cs"));let mut executions=std::fs::read_to_string(events).unwrap().lines().map(str::to_string).collect::<Vec<_>>();executions.sort();assert_eq!(executions,["negative","negative","positive"]);assert_eq!(store::list(&root).unwrap()["runs"].as_array().unwrap().len(),2);assert_eq!(snapshot(&root).unwrap(),before,"Collector changed authored fixture bytes");
 let product=root.join("Product/Code.cs");let fixed=std::fs::read_to_string(&product).unwrap().replace("return -1;","return 1;");std::fs::write(&product,fixed).unwrap();let expected=snapshot(&root).unwrap();let started=dispatch(&root,req(json!({"action":"rerun-failed","id":failed["id"]}))).await.unwrap();let fixed=finished(&root,started["id"].as_str().unwrap()).await;assert_eq!(fixed["status"],"completed","{fixed}");assert_eq!(fixed["tests"].as_array().unwrap().len(),1);assert_eq!(fixed["tests"][0]["id"],"App.Negative");assert_eq!(fixed["tests"][0]["status"],"passed");assert!(!fixed["evidence"].is_null());assert!(fixed["notes"].as_str().unwrap().contains("runner discovery"));assert_eq!(store::view(&root,failed["id"].as_str().unwrap()).unwrap()["source_state"],"historical");assert_eq!(store::list(&root).unwrap()["runs"].as_array().unwrap().len(),3);assert_eq!(snapshot(&root).unwrap(),expected);let mut executions=std::fs::read_to_string(root.join(".hick-cache/executions")).unwrap().lines().map(str::to_string).collect::<Vec<_>>();executions.sort();assert_eq!(executions,["negative","negative","negative","positive"]);
 let app=root.join("App.cs");let original=std::fs::read_to_string(&app).unwrap();let split=original.rfind('}').unwrap();let mut ambiguous=original[..split].to_string();ambiguous.push_str("[Fact]public void negative(){Record(\"unexpected-case-only\");Assert.True(true);}}");std::fs::write(&app,ambiguous).unwrap();let expected=snapshot(&root).unwrap();let error=dispatch(&root,req(json!({"action":"rerun-failed","id":failed["id"]}))).await.unwrap_err();assert!(error.to_string().contains(".NET filter"),"{error:#}");let mut executions=std::fs::read_to_string(root.join(".hick-cache/executions")).unwrap().lines().map(str::to_string).collect::<Vec<_>>();executions.sort();assert_eq!(executions,["negative","negative","negative","positive"]);assert_eq!(store::list(&root).unwrap()["runs"].as_array().unwrap().len(),3);assert_eq!(snapshot(&root).unwrap(),expected);


}

#[cfg(unix)]
#[test]
fn provider_report_cleanup_keeps_held_private_parent_and_refuses_aliased_children(){
 for replacement in ["none","directory","inside-link","outside-link","leaf-link"] {
  let temporary=tempfile::tempdir().unwrap();let root=temporary.path().canonicalize().unwrap();std::fs::write(root.join("package.json"),r#"{"devDependencies":{"vitest":"3.2.7"}}"#).unwrap();let request=Request{action:"run".into(),path:".".into(),language:"typescript".into(),..Default::default()};let mut record=store::new_record(&root,&root,&request).unwrap();let plan=commands::automated(&root,&root,&mut record,&[]).unwrap();let private=plan.artifacts.as_ref().unwrap();let held=private.path().to_path_buf();let reports=plan.report.parent().unwrap().to_path_buf();assert_ne!(reports,held);assert_eq!(plan.result.parent().unwrap(),held);assert!(plan.argv.iter().any(|arg|arg=="--coverage.clean=false"));std::fs::write(&plan.report,"original").unwrap();assert_eq!(private.read(&plan.report,1024).unwrap(),"original");
  if replacement=="none" {std::fs::remove_file(&plan.report).unwrap();std::fs::write(&plan.report,"new report").unwrap();assert_eq!(private.read(&plan.report,1024).unwrap(),"new report");drop(plan);assert!(!held.exists());continue}
  let foreign=if replacement=="outside-link"{root.join("foreign-report")}else{held.join("foreign-report")};std::fs::create_dir(&foreign).unwrap();std::fs::write(foreign.join("lcov.info"),"foreign").unwrap();
  if replacement=="leaf-link" {std::fs::remove_file(&plan.report).unwrap();std::os::unix::fs::symlink(foreign.join("lcov.info"),&plan.report).unwrap();assert!(private.read(&plan.report,1024).is_err());drop(plan);continue}
  std::fs::rename(&reports,held.join("original-report")).unwrap();if replacement=="directory"{std::fs::create_dir(&reports).unwrap();std::fs::write(reports.join("lcov.info"),"foreign").unwrap();}else{std::os::unix::fs::symlink(&foreign,&reports).unwrap();}
  assert!(private.read(&plan.report,1024).is_err());assert!(private.check().is_err());drop(plan);assert!(held.exists(),"Cleanup deleted a substituted report namespace");assert_eq!(std::fs::read_to_string(foreign.join("lcov.info")).unwrap(),"foreign");std::fs::remove_dir_all(held).unwrap();
 }
}

#[cfg(unix)]
#[tokio::test]
async fn collector_source_change_during_version_preflight_refuses_before_bodies(){
 let temp=tempfile::tempdir().unwrap();let root=temp.path().canonicalize().unwrap();std::fs::write(root.join("app.py"),"before\n").unwrap();let record=store::new_record(&root,&root,&req(json!({"action":"run","language":"python","path":"."}))).unwrap();let id=record.id.clone();let artifacts=commands::PrivateArtifacts::new().unwrap();let plan=commands::Plan{go_replay:vec![],argv:vec!["sh".into(),"-c".into(),"touch body-ran".into()],exact_results:false,expected_case_ids:None,selected_declarations:BTreeMap::new(),format:"lcov".into(),report:artifacts.path().join("coverage"),result:artifacts.path().join("results"),finish:vec![],version:vec!["sh".into(),"-c".into(),"printf changed > app.py; printf version-1".into()],artifacts:Some(artifacts)};store::save(&root,&record).unwrap();runner::start(root.clone(),root.clone(),record,plan).unwrap();let result=finished(&root,&id).await;assert_eq!(result["status"],"unavailable","{result}");assert!(result["error"].as_str().unwrap().contains("Saved source changed before collector execution"));assert_eq!(result["source_changed_during_run"],true);assert!(!root.join("body-ran").exists());assert_eq!(result["source_state"],"historical");
}

#[tokio::test]
#[ignore = "requires pinned .NET SDK/xUnit/Coverlet; checks new duplicate harness admission"]
async fn real_csharp_new_harness_ambiguity_refuses_before_any_rerun_bodies(){
 let temp=tempfile::tempdir().unwrap();let root=temp.path().canonicalize().unwrap();std::fs::write(root.join("global.json"),r#"{"sdk":{"version":"10.0.401","rollForward":"disable"}}"#).unwrap();std::fs::create_dir(root.join("Product")).unwrap();std::fs::write(root.join("Product/Product.csproj"),"<Project Sdk=\"Microsoft.NET.Sdk\"><PropertyGroup><TargetFramework>net10.0</TargetFramework></PropertyGroup></Project>").unwrap();std::fs::write(root.join("Product/Code.cs"),"public class Product {public static int Classify(int n){if(n<0)return -1;return 1;}}").unwrap();
 for name in ["A","B"]{std::fs::create_dir(root.join(name)).unwrap();let project=r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><TargetFramework>net10.0</TargetFramework><IsTestProject>true</IsTestProject></PropertyGroup><ItemGroup><ProjectReference Include="../Product/Product.csproj"/><PackageReference Include="Microsoft.NET.Test.Sdk" Version="17.14.1"/><PackageReference Include="xunit" Version="2.9.3"/><PackageReference Include="xunit.runner.visualstudio" Version="3.1.1"/><PackageReference Include="coverlet.collector" Version="6.0.4"/></ItemGroup></Project>"#;std::fs::write(root.join(name).join(format!("{name}.Tests.csproj")),project).unwrap();let events=root.join(format!(".hick-cache/{name}-events"));let source=r#"using Xunit;using System.IO;public class App {static void Record(string name){var path=@"__EVENTS__";Directory.CreateDirectory(Path.GetDirectoryName(path)!);File.AppendAllText(path,name+"\n");}[Fact]public void Positive(){Record("positive");Assert.Equal(1,Product.Classify(1));}[Fact]public void Negative(){Record("negative");Assert.Equal(1,Product.Classify(-1));}}"#.replace("__EVENTS__",&events.to_str().unwrap().replace('"',"\"\""));std::fs::write(root.join(name).join("App.cs"),source).unwrap();}
 std::fs::write(root.join("Cases.slnx"),"<Solution><Project Path=\"A/A.Tests.csproj\"/><Project Path=\"Product/Product.csproj\"/></Solution>").unwrap();#[cfg(unix)]
 {
     let listed = dispatch(&root, req(json!({"action":"discover","path":".","language":"csharp"}))).await.unwrap();
     assert_eq!(listed["tests"].as_array().unwrap().len(), 2, "{listed}");
     assert!(listed["tests"].as_array().unwrap().iter().all(|test| test["path"] == "A/App.cs"), "{listed}");
     assert!(!root.join(".hick-cache/A-events").exists());
 }
 let started=dispatch(&root,req(json!({"action":"run","path":".","language":"csharp"}))).await.unwrap();let failed=finished(&root,started["id"].as_str().unwrap()).await;assert_eq!(failed["status"],"failed","{failed}");assert!(!failed["evidence"].is_null());let before=std::fs::read(root.join(".hick-cache/A-events")).unwrap();assert!(!root.join(".hick-cache/B-events").exists());std::fs::write(root.join("Cases.slnx"),"<Solution><Project Path=\"A/A.Tests.csproj\"/><Project Path=\"B/B.Tests.csproj\"/></Solution>").unwrap();#[cfg(unix)]
 {
     let listed = dispatch(&root, req(json!({"action":"discover","path":".","language":"csharp"}))).await.unwrap();
     assert_eq!(listed["tests"].as_array().unwrap().len(), 4, "{listed}");
     assert!(listed["tests"].as_array().unwrap().iter().all(|test| test["path"].is_null()), "{listed}");
 }
 let expected=snapshot(&root).unwrap();let error=dispatch(&root,req(json!({"action":"rerun-failed","id":failed["id"]}))).await.unwrap_err();assert!(error.to_string().contains("harness"),"{error:#}");assert_eq!(std::fs::read(root.join(".hick-cache/A-events")).unwrap(),before);assert!(!root.join(".hick-cache/B-events").exists());assert_eq!(snapshot(&root).unwrap(),expected);assert_eq!(store::list(&root).unwrap()["runs"].as_array().unwrap().len(),1);assert_eq!(store::view(&root,failed["id"].as_str().unwrap()).unwrap()["source_state"],"historical");
}

#[tokio::test]
#[ignore = "requires pinned .NET SDK, xUnit, and Coverlet"]
async fn solution_filter_coverage_preserves_scope_in_discovery_collection_and_replay() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    for directory in ["Filters", "Selected", "Excluded", "Product"] {
        std::fs::create_dir(root.join(directory)).unwrap();
    }
    let project = r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><TargetFramework>net10.0</TargetFramework><NuGetAudit>false</NuGetAudit></PropertyGroup><ItemGroup><PackageReference Include="Microsoft.NET.Test.Sdk" Version="17.14.1"/><PackageReference Include="xunit" Version="2.9.3"/><PackageReference Include="xunit.runner.visualstudio" Version="3.1.1"/><PackageReference Include="coverlet.collector" Version="6.0.4"/></ItemGroup></Project>"#;
    for name in ["Selected", "Excluded"] {
        let source = if name == "Selected" {
            project.replace("</Project>", r#"<ItemGroup><ProjectReference Include="../Product/Product.csproj"/></ItemGroup></Project>"#)
        } else {
            project.to_owned()
        };
        std::fs::write(root.join(name).join(format!("{name}.csproj")), source).unwrap();
    }
    std::fs::write(root.join("Product/Product.csproj"), r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><TargetFramework>net10.0</TargetFramework><NuGetAudit>false</NuGetAudit></PropertyGroup></Project>"#).unwrap();
    std::fs::write(root.join("Product/Product.cs"), "public static class Product { public static int Value(int x) => x > 0 ? 1 : -1; }").unwrap();
    std::fs::write(root.join("Selected/Case.cs"), "using Xunit; public class Case { [Fact] public void Pass() => Assert.Equal(1, Product.Value(1)); [Fact] public void Fail() => Assert.Equal(1, Product.Value(-1)); }").unwrap();
    std::fs::write(root.join("Excluded/Case.cs"), "using Xunit; public class Case { [Fact] public void Fail() => throw new System.Exception(); }").unwrap();
    std::fs::write(root.join("All.slnx"), r#"<Solution><Project Path="Selected/Selected.csproj"/><Project Path="Excluded/Excluded.csproj"/><Project Path="Product/Product.csproj"/></Solution>"#).unwrap();
    let manifest = "Filters/Selected.slnf";
    let filter = r#"{"solution":{"path":"../All.slnx","projects":["Selected/Selected.csproj"]}}"#;
    std::fs::write(root.join(manifest), filter).unwrap();

    let listed = dispatch(&root, req(json!({"action":"discover","path":manifest,"language":"csharp","source_locations":false}))).await.unwrap();
    assert_eq!(listed["manifest"], manifest);
    assert_eq!(listed["tests"].as_array().unwrap().len(), 2, "{listed}");
    let started = dispatch(&root, req(json!({"action":"run","path":manifest,"language":"csharp"}))).await.unwrap();
    let run = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(run["status"], "failed", "{run}");
    assert_eq!(run["manifest"], manifest);
    assert_eq!(run["identity"]["scope"], manifest);
    assert!(run["evidence"]["report"]["files"].get("Product/Product.cs").is_some(), "{run}");

    let started = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await.unwrap();
    let replay = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(replay["manifest"], manifest);
    assert_eq!(replay["status"], "failed", "{replay}");
    assert_eq!(replay["tests"].as_array().unwrap().len(), 1, "{replay}");
    assert!(!root.join("Excluded/bin").exists());

    // A neighboring project makes the folder an ambiguous dotnet test
    // target. The explicit project still finds and runs its own tests.
    std::fs::write(root.join("Selected/Neighbor.csproj"), "<Project />").unwrap();
    let selected = "Selected/Selected.csproj";
    let listed = dispatch(&root, req(json!({"action":"discover","path":selected,"language":"csharp","source_locations":false}))).await.unwrap();
    assert_eq!(listed["manifest"], selected);
    assert_eq!(listed["tests"].as_array().unwrap().len(), 2, "{listed}");
    let started = dispatch(&root, req(json!({"action":"run","path":selected,"language":"csharp"}))).await.unwrap();
    let run_project = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(run_project["status"], "failed", "{run_project}");
    assert_eq!(run_project["identity"]["scope"], selected);
    assert!(run_project["evidence"]["report"]["files"].get("Product/Product.cs").is_some(), "{run_project}");
    std::fs::write(root.join(manifest), filter.replace("Selected/Selected", "Excluded/Excluded")).unwrap();
    let error = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await.unwrap_err();
    assert!(error.to_string().contains("coverage manifest changed"), "{error:#}");
    assert!(!root.join("Excluded/bin").exists());
    let solution = dispatch(&root, req(json!({"action":"discover","path":"All.slnx","language":"csharp","source_locations":false}))).await.unwrap();
    assert_eq!(solution["manifest"], "All.slnx");
    assert_eq!(solution["tests"].as_array().unwrap().len(), 3, "{solution}");
}

#[tokio::test]
#[ignore = "requires pinned .NET SDK, xUnit, and Coverlet"]
async fn solution_coverage_combines_line_reachability_across_test_projects() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let test_project = r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><TargetFramework>net10.0</TargetFramework><NuGetAudit>false</NuGetAudit></PropertyGroup><ItemGroup><ProjectReference Include="../Product/Product.csproj"/><PackageReference Include="Microsoft.NET.Test.Sdk" Version="17.14.1"/><PackageReference Include="xunit" Version="2.9.3"/><PackageReference Include="xunit.runner.visualstudio" Version="3.1.1"/><PackageReference Include="coverlet.collector" Version="6.0.4"/></ItemGroup></Project>"#;
    for (name, argument, result) in [("A", 1, 1), ("B", -1, 1)] {
        std::fs::create_dir(root.join(name)).unwrap();
        std::fs::write(root.join(name).join(format!("{name}.csproj")), test_project).unwrap();
        std::fs::write(root.join(name).join("Case.cs"),
            format!("using Xunit; public class {name}Case {{ [Fact] public void Check() => Assert.Equal({result}, Product.Value({argument})); }}")).unwrap();
    }
    std::fs::create_dir(root.join("Product")).unwrap();
    std::fs::write(root.join("Product/Product.csproj"), r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><TargetFramework>net10.0</TargetFramework><NuGetAudit>false</NuGetAudit></PropertyGroup></Project>"#).unwrap();
    std::fs::write(root.join("Product/Product.cs"),
        "public static class Product\n{\n    public static int Value(int x)\n    {\n        if (x > 0)\n            return 1;\n        return -1;\n    }\n}\n").unwrap();
    std::fs::write(root.join("All.slnx"), r#"<Solution><Project Path="A/A.csproj"/><Project Path="B/B.csproj"/><Project Path="Product/Product.csproj"/></Solution>"#).unwrap();
    let started = dispatch(&root, req(json!({"action":"run","path":"All.slnx","language":"csharp"}))).await.unwrap();
    let run = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(run["status"], "failed", "{run}");
    let names: std::collections::BTreeSet<_> = run["tests"].as_array().unwrap().iter()
        .map(|test| test["id"].as_str().unwrap()).collect();
    assert_eq!(names, std::collections::BTreeSet::from(["ACase.Check", "BCase.Check"]));
    let report = &run["evidence"]["report"];
    assert_eq!(report["format"], "cobertura-bundle");
    let raw: Vec<String> = serde_json::from_str(report["raw"].as_str().unwrap()).unwrap();
    assert_eq!(raw.len(), 2);
    let code = &report["files"]["Product/Product.cs"];
    assert_eq!(code["lines"]["6"], 1);
    assert_eq!(code["lines"]["7"], 1);
    assert_eq!(code["line_counts"], false);
    assert!(code["branches"].is_null());
    assert!(code["branch_totals"].as_object().unwrap().is_empty());
    let restarted = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await.unwrap();
    let replay = finished(&root, restarted["id"].as_str().unwrap()).await;
    assert_eq!(replay["status"], "failed", "{replay}");
    let tests = replay["tests"].as_array().unwrap();
    assert_eq!(tests.len(), 1, "{replay}");
    assert_eq!(tests[0]["id"], "BCase.Check");
    let report = &replay["evidence"]["report"];
    assert_eq!(report["format"], "cobertura");
    let code = &report["files"]["Product/Product.cs"];
    assert_eq!(code["line_counts"], true);
    assert_eq!(code["lines"]["6"], 0);
    assert_eq!(code["lines"]["7"], 1);

}

#[tokio::test]
#[ignore = "requires pinned .NET SDK, MSTest SDK, and Microsoft coverage extensions"]
async fn microsoft_testing_platform_solution_coverage_retains_native_module_results() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    std::fs::write(root.join("global.json"), r#"{"test":{"runner":"Microsoft.Testing.Platform"}}"#).unwrap();
    let test_project = r#"<Project Sdk="MSTest.Sdk/4.1.0"><PropertyGroup><TargetFramework>net10.0</TargetFramework><NuGetAudit>false</NuGetAudit></PropertyGroup><ItemGroup><ProjectReference Include="../Product/Product.csproj"/></ItemGroup></Project>"#;
    for (name, argument) in [("A", 1), ("B", -1)] {
        std::fs::create_dir(root.join(name)).unwrap();
        std::fs::write(root.join(name).join(format!("{name}.csproj")), test_project).unwrap();
        std::fs::write(root.join(name).join("Case.cs"), format!(
            "using Microsoft.VisualStudio.TestTools.UnitTesting; [TestClass] public class {name}Case {{ [TestMethod] public void {name}Check() => Assert.AreEqual(1, Product.Value({argument})); }}"
        )).unwrap();
    }
    std::fs::create_dir(root.join("Product")).unwrap();
    std::fs::write(root.join("Product/Product.csproj"), r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><TargetFramework>net10.0</TargetFramework><NuGetAudit>false</NuGetAudit></PropertyGroup></Project>"#).unwrap();
    std::fs::write(root.join("Product/Product.cs"),
        "public static class Product\n{\n    public static int Value(int x)\n    {\n        if (x > 0)\n            return 1;\n        return -1;\n    }\n}\n").unwrap();
    std::fs::write(root.join("All.slnx"), r#"<Solution><Project Path="A/A.csproj"/><Project Path="B/B.csproj"/><Project Path="Product/Product.csproj"/></Solution>"#).unwrap();
    let listed = dispatch(&root, req(json!({"action":"discover","path":"All.slnx","language":"csharp","source_locations":false}))).await.unwrap();
    let names: std::collections::BTreeSet<_> = listed["tests"].as_array().unwrap().iter()
        .map(|test| test["id"].as_str().unwrap()).collect();
    assert_eq!(names, std::collections::BTreeSet::from(["ACheck", "BCheck"]));
    let started = dispatch(&root, req(json!({"action":"run","path":"All.slnx","language":"csharp"}))).await.unwrap();
    let run = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(run["status"], "failed", "{run}");
    assert_eq!(run["identity"]["collector"], "mtp-codecoverage");
    assert_eq!(run["tests"].as_array().unwrap().len(), 2, "{run}");
    let coverage = &run["evidence"]["report"]["files"]["Product/Product.cs"];
    assert_eq!(coverage["lines"]["6"], 1, "{run}");
    assert_eq!(coverage["lines"]["7"], 1, "{run}");
    let started = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await.unwrap();
    let replay = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(replay["status"], "failed", "{replay}");
    let tests = replay["tests"].as_array().unwrap();
    assert_eq!(tests.len(), 1, "{replay}");
    assert_eq!(tests[0]["id"], "BCase.BCheck");
    assert_eq!(tests[0]["runner_name"], "BCheck");
    let coverage = &replay["evidence"]["report"]["files"]["Product/Product.cs"];
    assert_eq!(coverage["lines"]["6"], 0, "{replay}");
    assert_eq!(coverage["lines"]["7"], 1, "{replay}");
    std::fs::write(root.join("A/Changed.txt"), "Saved inputs changed").unwrap();
    let error = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await.unwrap_err();
    assert!(error.to_string().contains("requires unchanged saved source"), "{error:#}");
}

// Two classes have identically named data rows. The source action runs the
// selected method's two rows, while coverage can run a single GUID. A later
// saved change invalidates the observation before launching again.
#[tokio::test]
#[ignore = "requires .NET 10, MSTest SDK 4.5.3, and Microsoft coverage extensions"]
async fn microsoft_testing_platform_runs_discovered_guid_with_coverage() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    std::fs::write(root.join("global.json"), r#"{"test":{"runner":"Microsoft.Testing.Platform"}}"#).unwrap();
    std::fs::create_dir(root.join("Product")).unwrap();
    std::fs::write(root.join("Product/Product.csproj"), r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><TargetFramework>net10.0</TargetFramework><NuGetAudit>false</NuGetAudit></PropertyGroup></Project>"#).unwrap();
    let product = "public static class Product\n{\n    public static int Select(bool first)\n    {\n        if (first)\n            return 1;\n        throw new System.InvalidOperationException(\"unexpected input\");\n    }\n}\n";
    std::fs::write(root.join("Product/Product.cs"), product).unwrap();
    let product_author = format!("<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n# Product\n<h:file path=\"Product/Product.cs\">\n{product}</h:file>\n</h:doc>\n");
    std::fs::write(root.join("Product.md"), product_author).unwrap();
    std::fs::write(root.join("Tests.csproj"), r#"<Project Sdk="MSTest.Sdk/4.5.3"><PropertyGroup><TargetFramework>net10.0</TargetFramework><NuGetAudit>false</NuGetAudit><MicrosoftTestingExtensionsCodeCoverageVersion>18.4.1</MicrosoftTestingExtensionsCodeCoverageVersion></PropertyGroup><ItemGroup><Compile Remove="Product/**/*.cs"/><ProjectReference Include="Product/Product.csproj"/></ItemGroup></Project>"#).unwrap();
    let source = "using Microsoft.VisualStudio.TestTools.UnitTesting;\n[TestClass] public class Passing {\n[TestMethod]\n[DataRow(1)]\n[DataRow(2)]\npublic void Check(int value) => Assert.AreEqual(1, Product.Select(value > 0));\n}\n[TestClass] public class Failing {\n[TestMethod]\n[DataRow(1)]\n[DataRow(2)]\npublic void Check(int value) => Assert.AreEqual(1, Product.Select(value < 0));\n}\n";
    std::fs::write(root.join("Cases.cs"), source).unwrap();
    let authored = format!("<h:doc xmlns:h=\"http://www.hickorydocs.com/1.0\">\n# Cases\n<h:file path=\"Cases.cs\">\n{source}</h:file>\n</h:doc>\n");
    std::fs::write(root.join("Cases.md"), &authored).unwrap();
    let quick = dispatch(&root, req(json!({"action":"discover","language":"csharp","path":"Tests.csproj","source_locations":false}))).await.unwrap();
    assert_eq!(quick["can_run_cases"], false);
    assert_eq!(quick["tests"].as_array().unwrap().iter().filter(|test| test["id"] == "Check (1)").count(), 2);
    let observed = dispatch(&root, req(json!({"action":"discover-source","language":"csharp","path":"Tests.csproj"}))).await.unwrap();
    assert_eq!(observed["case_selection"], "mtp-uid", "{observed}");
    let cases = observed["tests"].as_array().unwrap();
    assert_eq!(cases.len(), 4, "{observed}");
    let passing = cases.iter().find(|test| test["line"] == 3 && test["runner_name"] == "Check (1)").unwrap();
    let failing = cases.iter().find(|test| test["line"] == 9 && test["runner_name"] == "Check (1)").unwrap();
    assert_ne!(passing["id"], failing["id"]);
    // Use the actual authored gutter selection. Its target points to the
    // method name while the MTP result points to the attribute above it.
    let analysis = serde_json::from_value(json!({"path":"Cases.md", "source":authored})).unwrap();
    let scan = crate::serve::source_tests::scan(&root, &analysis).unwrap();
    let candidate = scan.candidates.iter().find(|candidate| candidate.target.line == 6).unwrap();
    let scope = crate::serve::resource_inputs::RootIdentity::bind(&root);
    let launch = super::mtp_source_run(&root, candidate, &scope, false).await.unwrap().unwrap();
    let expected = cases.iter().filter(|test| test["line"] == 3).map(|test| {
        test["id"].as_str().unwrap().strip_prefix("mtp-uid:").unwrap()
    }).collect::<std::collections::BTreeSet<_>>();
    assert_eq!(expected.len(), 2);
    assert_eq!(launch.argv[launch.argv.len()-3], "--filter-uid");
    assert_eq!(launch.argv[launch.argv.len()-2..].iter().map(String::as_str).collect::<std::collections::BTreeSet<_>>(), expected);
    let terminal = runner::execute(&launch.argv, &launch.cwd, None).await.unwrap();
    assert_eq!(terminal.code, Some(0), "{}", terminal.text);
    assert!(terminal.text.contains("total: 2"), "{}", terminal.text);

    let full = dispatch(&root, req(json!({"action":"run","language":"csharp","path":"Tests.csproj"}))).await.unwrap();
    let full = finished(&root, full["id"].as_str().unwrap()).await;
    assert_eq!(full["status"], "failed", "{full}");
    let full_cases = full["tests"].as_array().unwrap();
    assert_eq!(full_cases.len(), 4, "{full}");
    let failed_ids = full_cases.iter().filter(|test| test["status"] == "failed")
        .map(|test| test["id"].as_str().unwrap()).collect::<std::collections::BTreeSet<_>>();
    let expected_failures = cases.iter().filter(|test| test["line"] == 9)
        .map(|test| test["id"].as_str().unwrap()).collect::<std::collections::BTreeSet<_>>();
    assert_eq!(failed_ids, expected_failures);
    assert!(failed_ids.contains(failing["id"].as_str().unwrap()));
    let archived_failure = full_cases.iter().find(|test| test["id"] == failing["id"]).unwrap();
    assert_eq!(archived_failure["path"], "Cases.cs");
    assert_eq!(archived_failure["line"], 9);
    assert_eq!(archived_failure["failure_location"], json!({"path":"Product/Product.cs","line":7}), "{archived_failure}");
    assert_eq!(full["mappings"]["Product/Product.cs"]["7"], json!({"path":"Product.md","line":10}));
    let from_history = dispatch(&root, req(json!({"action":"rerun-failed","id":full["id"]}))).await.unwrap();
    let from_history = finished(&root, from_history["id"].as_str().unwrap()).await;
    assert_eq!(from_history["status"], "failed", "{from_history}");
    assert!(from_history["tests"].as_array().unwrap().iter().all(|test| {
        test["line"] == 9 && test["path"] == "Cases.cs" && test["failure_location"] == archived_failure["failure_location"]
    }), "{from_history}");
    assert_eq!(from_history["tests"].as_array().unwrap().iter().map(|test| test["id"].as_str().unwrap())
        .collect::<std::collections::BTreeSet<_>>(), expected_failures);
    let replay_lines = &from_history["evidence"]["report"]["files"]["Product/Product.cs"]["lines"];
    assert_eq!(replay_lines["6"], 0, "{from_history}");
    assert!(replay_lines["7"].as_u64().is_some_and(|hits| hits > 0), "{from_history}");

    let request = json!({"action":"run-discovered","language":"csharp","path":"Tests.csproj",
        "discovery_fingerprint":observed["fingerprint"],"case_id":passing["id"]});
    let started = dispatch(&root, req(request.clone())).await.unwrap();
    let run = finished(&root, started["id"].as_str().unwrap()).await;
    assert_eq!(run["status"], "completed", "{run}");
    assert_eq!(run["tests"].as_array().unwrap().len(), 1, "{run}");
    assert_eq!(run["tests"][0]["id"], passing["id"]);
    assert_eq!(run["tests"][0]["path"], "Cases.cs");
    assert_eq!(run["tests"][0]["line"], 3);
    assert_eq!(run["mappings"]["Cases.cs"]["3"], json!({"path":"Cases.md","line":6}));
    let report = &run["evidence"]["report"];
    assert_eq!(report["format"], "cobertura");
    assert_eq!(report["files"]["Product/Product.cs"]["lines"]["6"], 1, "{run}");
    assert_eq!(report["files"]["Product/Product.cs"]["lines"]["7"], 0, "{run}");
    let replayed = dispatch(&root, req(json!({"action":"rerun-case","id":run["id"],"case_id":passing["id"]}))).await.unwrap();
    let replay = finished(&root, replayed["id"].as_str().unwrap()).await;
    assert_eq!(replay["status"], "completed", "{replay}");
    assert_eq!(replay["tests"].as_array().unwrap().len(), 1, "{replay}");
    assert_eq!(replay["tests"][0]["id"], passing["id"]);
    assert_eq!(replay["tests"][0]["path"], "Cases.cs");
    assert_eq!(replay["tests"][0]["line"], 3);
    assert_eq!(replay["mappings"]["Cases.cs"]["3"], json!({"path":"Cases.md","line":6}));
    assert_eq!(std::fs::read_to_string(root.join("Cases.md")).unwrap(), authored);
    std::fs::write(root.join("Cases.cs"), format!("// edited\n{source}")).unwrap();
    let error = dispatch(&root, req(request)).await.unwrap_err();
    assert!(error.to_string().contains("Saved test discovery changed"), "{error:#}");
}

#[tokio::test]
#[ignore = "requires .NET SDK, xUnit, and Coverlet"]
async fn shared_vstest_coverage_maps_fsharp_and_vb_to_literate_source() {
    let fixtures = [
        ("fsharp", "fs", "fsproj", r#"module Product
let classify value =
    if value < 0 then -1 else 1
"#, r#"module Checks
open Xunit
[<Fact>]
let Positive () = Assert.Equal(1, Product.classify 1)
[<Fact>]
let Negative () = Assert.Equal(1, Product.classify -1)
"#),
        ("vb", "vb", "vbproj", r#"Public Module Product
    Public Function Classify(value As Integer) As Integer
        If value < 0 Then Return -1
        Return 1
    End Function
End Module
"#, r#"Imports Xunit
Public Class Checks
    <Fact>
    Public Sub Positive()
        Assert.Equal(1, Product.Classify(1))
    End Sub

    <Fact>
    Public Sub Negative()
        Assert.Equal(1, Product.Classify(-1))
    End Sub
End Class
"#),
    ];
    for (language, extension, manifest, code, cases) in fixtures {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path().canonicalize().unwrap();
        std::fs::create_dir(root.join("Product")).unwrap();
        let path = format!("Product/Code.{extension}");
        let source = format!("# Product\n<hick:file path=\"{path}\">\n{code}</hick:file>\n");
        std::fs::write(root.join(&path), code).unwrap();
        std::fs::write(root.join("Product.md"), source).unwrap();
        let test_file = format!("Checks.{extension}");
        let test_author = format!("# Test cases\n<hick:file path=\"{test_file}\">\n{cases}</hick:file>\n");
        std::fs::write(root.join(&test_file), cases).unwrap();
        std::fs::write(root.join("Tests.md"), &test_author).unwrap();
        let product_items = if language == "fsharp" { r#"<Compile Include="Code.fs" />"# } else { "" };
        let test_items = if language == "fsharp" { r#"<Compile Include="Checks.fs" />"# }
            else { r#"<Compile Remove="Product/**/*.vb" />"# };
        std::fs::write(root.join(format!("Product/Product.{manifest}")), format!(
            r#"<Project Sdk="Microsoft.NET.Sdk">
                <PropertyGroup><TargetFramework>net10.0</TargetFramework><RootNamespace></RootNamespace></PropertyGroup>
                <ItemGroup>{product_items}</ItemGroup>
            </Project>"#
        )).unwrap();
        std::fs::write(root.join(format!("Checks.{manifest}")), format!(
            r#"<Project Sdk="Microsoft.NET.Sdk">
                <PropertyGroup><TargetFramework>net10.0</TargetFramework><IsTestProject>true</IsTestProject></PropertyGroup>
                <ItemGroup>{test_items}
                    <ProjectReference Include="Product/Product.{manifest}"/>
                    <PackageReference Include="Microsoft.NET.Test.Sdk" Version="17.14.1"/>
                    <PackageReference Include="xunit" Version="2.9.3"/>
                    <PackageReference Include="xunit.runner.visualstudio" Version="3.1.1"/>
                    <PackageReference Include="coverlet.collector" Version="6.0.4"/>
                </ItemGroup>
            </Project>"#
        )).unwrap();

        let discovery = dispatch(&root, req(json!({"action":"discover","path":".","language":language,"source_locations":false}))).await.unwrap();
        assert_eq!(discovery["language"], language);
        assert_eq!(discovery["tests"].as_array().unwrap().len(), 2, "{discovery}");
        #[cfg(unix)]
        {
            let locations = dispatch(&root, req(json!({
                "action":"discover-source","path":".","language":language
            }))).await.unwrap();
            assert_eq!(locations["source_state"], "current");
            assert_eq!(locations["source_hashes"], discovery["source_hashes"]);
            let rows = locations["tests"].as_array().unwrap();
            assert_eq!(rows.len(), 2, "{locations}");
            for row in rows {
                assert!(discovery["tests"].as_array().unwrap().iter().any(|listed| listed["id"] == row["id"]));
                assert_eq!(row["path"], test_file, "{row}");
                let line = row["line"].as_u64().unwrap();
                let authored = &locations["mappings"][&test_file][line.to_string()];
                assert_eq!(authored, &json!({"path":"Tests.md","line":line+2}), "{locations}");
                let name = row["id"].as_str().unwrap().rsplit('.').next().unwrap();
                let start = cases.lines().position(|text| text.contains(name)).unwrap() as u64 + 1;
                assert!((start..=start + 1).contains(&line), "{row}");
            }
        }
        let start = dispatch(&root, req(json!({"action":"run","path":".","language":language}))).await.unwrap();
        let run = finished(&root, start["id"].as_str().unwrap()).await;
        assert_eq!(run["status"], "failed", "{run}");
        let tests = run["tests"].as_array().unwrap();
        assert_eq!(tests.len(), 2, "{run}");
        let failing = tests.iter().find(|test| test["status"] == "failed").unwrap();
        assert!(failing["id"].as_str().unwrap().ends_with(".Negative"));
        assert_eq!(failing["path"], test_file, "{failing}");
        let failure_line = failing["line"].as_u64().unwrap();
        assert_eq!(run["mappings"][&test_file][failure_line.to_string()],
            json!({"path":"Tests.md","line":failure_line+2}), "{run}");
        let mappings = run["mappings"][&path].as_object().unwrap();
        assert!(mappings.values().any(|location| location["path"] == "Product.md"), "{run}");

        let start = dispatch(&root, req(json!({"action":"rerun-failed","id":run["id"]}))).await.unwrap();
        let rerun = finished(&root, start["id"].as_str().unwrap()).await;
        assert_eq!(rerun["language"], language);
        assert_eq!(rerun["tests"].as_array().unwrap().len(), 1, "{rerun}");
        assert_eq!(rerun["tests"][0]["id"], failing["id"]);
    }
}
</storycode:copy>

The opt-in `real_vstest_multi_target_discovery_and_named_run` checks the full
framework discovery and Run path with an installed .NET 8 runtime and SDK
10.0.401. The fixture contains a shared test, a conditional method with two
different declaration positions, and a method unique to each framework.
Discovery returns the six runner occurrences without executing them and
only maps positions backed by the structured listings. The selected .NET 8
Run then executes one shared body, records the actual runtime description,
and leaves the original source snapshot unchanged.

The opt-in `real_csharp_discovery_failed_coverage_and_failed_only_rerun` is the canonical replay for the genuine .NET receipt. It pins installed SDK10.0.401 and all four NuGet versions, then checks that discovery executes no bodies, a failed run still retains real product coverage, only the failed identity reruns, history keeps both records, and authored bytes remain unchanged. Run the exact ignored test with `DOTNET_CLI_TELEMETRY_OPTOUT=1 DOTNET_GENERATE_ASPNET_CERTIFICATE=false NUGET_PACKAGES="$PWD/target/collector-nuget-packages" CARGO_INCREMENTAL=0 CARGO_TARGET_DIR=target/source-edit-focus cargo test -p hickory-cli --lib coverage::real_tests::real_csharp_discovery_failed_coverage_and_failed_only_rerun -- --exact --ignored`. Package restore must be reachable or already cached; other collector installations are not implied.

### Assemble `crates/hickory-cli/src/coverage/real_tests.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/coverage/real_tests.rs"><storycode:paste select="#f-19d841a0c554-req"/><storycode:paste select="#unstable-failed-run-refusal"/><storycode:paste select="#f-19d841a0c554-finished"/><storycode:paste select="#f-19d841a0c554-real_collectors_retain_automated_results_and_coverage"/><storycode:paste select="#f-19d841a0c554-real_manual_browser_collects_only_paths_exercised_after_start"/><storycode:paste select="#f-19d841a0c554-real_manual_python_process_flushes_coverage_on_stop"/><storycode:paste select="#f-19d841a0c554-real_failed_test_keeps_coverage_and_reruns_only_the_failure"/><storycode:paste select="#collector-owned-root-witness"/></storycode:file>

</storycode:doc>
