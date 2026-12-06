use hick_lang::{ProjectEntry, ProjectTree};
use hickory_cli::launch_profiles::{self, Profile, Provider};

fn tree(files: &[(&str, &str)]) -> ProjectTree {
    let mut tree = ProjectTree::default();
    for (path, text) in files {
        tree.insert(path, ProjectEntry::file(text.as_bytes()))
            .unwrap();
    }
    tree
}
// Guarantee: docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md
#[test]
fn library_discovery_selects_the_calling_application_without_running_project_code() {
    let tree = tree(&[
        ("app.py", "from library import greet\nprint(greet())\n"),
        ("library.py", "def greet():\n    return 'Hello'\n"),
    ]);
    let profiles = launch_profiles::discover(&tree).unwrap();
    assert_eq!(profiles.len(), 1);
    assert_eq!(
        launch_profiles::select(&tree, None)
            .unwrap()
            .definition
            .program
            .as_deref(),
        Some("app.py")
    );
}

#[test]
fn fsharp_scripts_get_a_run_profile_without_a_project_or_debugger() {
    let tree = tree(&[
        ("nested/our script.fsx", "printfn \"hello\""),
        ("nested/Library.fsi", "module Library"),
    ]);
    let profiles = launch_profiles::discover(&tree).unwrap();
    assert_eq!(profiles.len(), 1);
    let mut profile = profiles.into_iter().next().unwrap();
    assert_eq!(profile.definition.program.as_deref(), Some("nested/our script.fsx"));
    assert_eq!(profile.definition.cwd, "nested");
    assert!(!profile.can_debug);
    profile.definition.args = vec!["two words".into(), "".into()];
    let root = std::path::Path::new("owned workspace");
    let script = root.join("nested/our script.fsx");
    assert_eq!(profile.run_argv(root).unwrap(), ["dotnet", "fsi", "--exec", script.to_str().unwrap(), "--", "two words", ""]);
}

#[test]
fn lua_and_shell_scripts_use_their_own_runner_and_argument_boundary() {
    for (file, interpreter) in [
        ("nested/test script.LUA", "lua"),
        ("nested/test script.BASH", "bash"),
        ("nested/test script.sh", "sh"),
    ] {
        let inventory = tree(&[(file, "")]);
        let mut profile = launch_profiles::select(&inventory, Some(&format!("app:{file}"))).unwrap();
        assert_eq!(profile.definition.program.as_deref(), Some(file));
        assert_eq!(profile.definition.cwd, "nested");
        assert!(!profile.can_debug);
        profile.definition.args = vec!["--help".into(), "two words".into(), "".into()];
        let root = std::path::Path::new("fixture");
        assert_eq!(profile.run_argv(root).unwrap(), [
            interpreter, "--", root.join(file).to_str().unwrap(), "--help", "two words", "",
        ]);
    }
}

#[test]
fn java_source_discovery_offers_the_application_and_preserves_run_arguments() {
    let tree = tree(&[
        ("src/Main.java", "class Main { public static\nvoid main (String[] args) {} }"),
        ("src/Library.java", "class Library { static int value() { return 41; } }"),
    ]);
    let mut profiles = launch_profiles::discover(&tree).unwrap();
    assert_eq!(profiles.len(), 1);
    let mut profile = profiles.pop().unwrap();
    assert_eq!(profile.definition.program.as_deref(), Some("src/Main.java"));
    assert!(profile.can_debug);
    profile.definition.args = vec!["two words".into(), "".into()];
    let root = std::path::Path::new("owned workspace");
    let source = root.join("src/Main.java");
    assert_eq!(profile.run_argv(root).unwrap(), ["java", source.to_str().unwrap(), "two words", ""]);
}
// Guarantee: docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md
#[test]
fn manual_profiles_share_discovery_override_by_id_and_keep_argument_boundaries() {
    let source = r#"{"version":1,"profiles":[{"id":"app:app.py","name":"Greeting Ada","program":"app.py","args":["Ada Lovelace","$(touch no)","'quoted'"],"env":{"GREETING":"Hello"},"default":true}]}"#;
    let tree = tree(&[
        ("app.py", "print('hello')"),
        (launch_profiles::CONFIG, source),
    ]);
    let profile = launch_profiles::select(&tree, None).unwrap();
    assert_eq!(launch_profiles::discover(&tree).unwrap().len(), 1);
    assert_eq!(profile.origin, launch_profiles::CONFIG);
    assert_eq!(
        profile.run_argv(std::path::Path::new("/project")).unwrap(),
        vec![
            "python3",
            "/project/app.py",
            "Ada Lovelace",
            "$(touch no)",
            "'quoted'"
        ]
    );
    assert_eq!(profile.definition.env["GREETING"], "Hello");
}

#[test]
fn endpoint_attach_is_explicit_debug_only_and_cannot_launch_or_build() {
    let source = r#"{"version":1,"profiles":[{"id":"external","name":"External Python","attach":{"port":5678,"arguments":{"justMyCode":false}}}]}"#;
    let inventory = tree(&[(launch_profiles::CONFIG, source)]);
    let profile = launch_profiles::select(&inventory, Some("external")).unwrap();
    assert!(profile.can_debug);
    assert!(matches!(profile.definition.attach, Some(launch_profiles::AttachTarget::Endpoint(launch_profiles::AttachEndpoint { port: 5678, .. }))));
    assert!(profile.run_argv(std::path::Path::new("/unused")).unwrap_err().contains("Attach"));
    for extra in [serde_json::json!({"program":"app.py"}), serde_json::json!({"command":["echo","wrong"]}),
        serde_json::json!({"build":["echo","wrong"]}), serde_json::json!({"args":["wrong"]}),
        serde_json::json!({"env":{"A":"wrong"}}), serde_json::json!({"artifact":"app.py"}),
        serde_json::json!({"attach":{"port":0}}), serde_json::json!({"attach":{"port":5678,"host":"foreign"}}),
        serde_json::json!({"attach":{"port":5678,"arguments":[]}})] {
        let mut config: serde_json::Value = serde_json::from_str(source).unwrap();
        for (key,value) in extra.as_object().unwrap() { config["profiles"][0][key] = value.clone(); }
        let serialized = serde_json::to_string(&config).unwrap();
        let inventory = tree(&[(launch_profiles::CONFIG, &serialized), ("app.py", "print(1)")]);
        assert!(launch_profiles::discover(&inventory).is_err(), "accepted {extra}");
    }
}

#[test]
fn local_process_attach_is_explicit_and_requires_a_registered_adapter() {
    for (pid, language, accepted) in [
        (42, "csharp", true),
        (42, "fsharp", true),
        (42, "vb", true),
        (0, "csharp", false),
        (42, "python", false),
    ] {
        let config = serde_json::json!({"version":1,"profiles":[{
            "id":"local","name":"Attach to local app","attach":{"pid":pid,"language":language}
        }]}).to_string();
        let inventory = tree(&[(launch_profiles::CONFIG, &config)]);
        let selected = launch_profiles::select(&inventory, Some("local"));
        assert_eq!(selected.is_ok(), accepted, "{language} PID {pid}");
        if let Ok(profile) = selected {
            assert!(profile.can_debug);
            assert!(profile.run_argv(std::path::Path::new("/unused")).unwrap_err().contains("Attach"));
        }
    }
}
// Guarantee: docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md
#[test]
fn ambiguous_targets_require_a_choice_and_unknown_configuration_is_not_silently_ignored() {
    let mut tree = tree(&[("a.py", "print(1)"), ("b.py", "print(2)")]);
    assert!(
        launch_profiles::select(&tree, None)
            .unwrap_err()
            .contains("Choose a launch profile")
    );
    assert_eq!(
        launch_profiles::select(&tree, Some("app:b.py"))
            .unwrap()
            .definition
            .program
            .as_deref(),
        Some("b.py")
    );
    tree.insert(
        launch_profiles::CONFIG,
        ProjectEntry::file(
            br#"{"version":1,"profiles":[{"id":"x","name":"bad","program":"../outside.py"}]}"#
                .as_slice(),
        ),
    )
    .unwrap();
    assert!(
        launch_profiles::discover(&tree)
            .unwrap_err()
            .contains(launch_profiles::CONFIG)
    );
    tree.insert(
        launch_profiles::CONFIG,
        ProjectEntry::file(br#"{"version":1,"profiles":[],"unknown":true}"#.as_slice()),
    )
    .unwrap();
    assert!(
        launch_profiles::discover(&tree)
            .unwrap_err()
            .contains("unknown")
    );
}
// Guarantee: docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md
#[test]
fn manifest_scripts_and_test_definitions_become_run_only_targets() {
    let tree = tree(&[
        (
            "web/package.json",
            r#"{"scripts":{"dev":"vite","test":"vitest"}}"#,
        ),
        ("test_greeting.py", "def test_greet():\n    assert True\n"),
    ]);
    let profiles = launch_profiles::discover(&tree).unwrap();
    assert_eq!(profiles.len(), 3);
    assert!(profiles.iter().all(|p| !p.can_debug));
    assert_eq!(
        profiles
            .iter()
            .find(|p| p.definition.id == "npm:web/package.json:dev")
            .unwrap()
            .definition
            .cwd,
        "web"
    );
    assert!(profiles.iter().any(
        |p| p.definition.command == ["python3", "-m", "pytest", "test_greeting.py::test_greet"]
    ));
}
struct ExampleProvider;
impl Provider for ExampleProvider {
    fn discover(&self, _: &dyn launch_profiles::SourceInventory) -> Result<Vec<Profile>, String> {
        Ok(vec![launch_profiles::command_profile(
            "custom".into(),
            "Provider target".into(),
            vec!["tool".into(), "test".into()],
            ".".into(),
            "example provider",
        )])
    }
}
// Guarantee: docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md
#[test]
fn provider_extension_uses_the_same_validated_manual_merge() {
    let discovered =
        launch_profiles::discover_with(&ProjectTree::default(), &[&ExampleProvider]).unwrap();
    assert_eq!(discovered[0].definition.command, ["tool", "test"]);
    let configured = tree(&[(
        ".hick-launch.json",
        r#"{"version":1,"profiles":[{"id":"custom","name":"Manual target","command":["other"]}]}"#,
    )]);
    let merged = launch_profiles::discover_with(&configured, &[&ExampleProvider]).unwrap();
    assert_eq!(merged.len(), 1);
    assert_eq!(merged[0].definition.name, "Manual target");
    assert_eq!(merged[0].definition.command, ["other"]);
}
// Guarantee: docs/guarantees/debugging/launch-profiles-choose-targets-within-the-viewed-project.md
#[test]
fn launch_selection_is_frozen_to_the_listed_project() {
    let temp = tempfile::tempdir().unwrap();
    std::fs::write(temp.path().join("app.py"), "print(1)\n").unwrap();
    let registry = hickory_cli::debug_sessions::Registry::new();
    let context = registry
        .launch_context(temp.path(), "hick:///app.py", "new", None)
        .unwrap();
    let selection = hickory_cli::debug_sessions::ProfileSelection {
        id: "app:app.py".into(),
        fingerprint: context.fingerprint(),
        attach_process: None,
    };
    assert_eq!(
        context.selected(&selection).unwrap().definition.name,
        "app.py"
    );
    let transient = hickory_cli::debug_sessions::ProfileSelection {
        id: launch_profiles::TRANSIENT_ATTACH_ID.into(),
        fingerprint: context.fingerprint(),
        attach_process: Some(launch_profiles::AttachProcess {
            pid: std::num::NonZeroU32::new(12345).unwrap(),
            language: "csharp".into(),
            start_time: None,
        }),
    };
    let attach = context.selected(&transient).unwrap();
    assert!(attach.can_debug);
    assert_eq!(attach.definition.name, "Attach to PID 12345");
    assert!(attach.run_argv(temp.path()).is_err());
    assert!(context.profiles().unwrap().iter().all(|p| p.definition.id != transient.id));
    std::fs::write(temp.path().join("app.py"), "print(2)\n").unwrap();
    let changed = registry
        .launch_context(temp.path(), "hick:///app.py", "new", None)
        .unwrap();
    assert!(changed.selected(&transient).is_err());
    assert!(
        changed
            .selected(&selection)
            .unwrap_err()
            .to_string()
            .contains("project changed")
    );
}

#[tokio::test]
#[ignore = "requires a .NET 10 SDK and netcoredbg on PATH"]
async fn managed_profiles_honor_entry_stop_and_just_my_code() {
    let temp = tempfile::tempdir().unwrap();
    let root = temp.path();
    std::fs::write(root.join("Program.cs"),
        "int answer = Dependency.Helper.GetValue();\nSystem.Console.WriteLine(answer);\n").unwrap();
    std::fs::create_dir(root.join("Dependency")).unwrap();
    std::fs::write(root.join("Dependency/Library.csproj"),
        r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup><TargetFramework>net10.0</TargetFramework></PropertyGroup></Project>"#).unwrap();
    std::fs::write(root.join("Dependency/Helper.cs"), r#"
namespace Dependency;
public static class Helper {
    [System.Diagnostics.DebuggerNonUserCode]
    public static int GetValue() {
        int answer = 42;
        return answer;
    }
}
"#).unwrap();
    std::fs::write(root.join("App.csproj"), r#"<Project Sdk="Microsoft.NET.Sdk">
        <PropertyGroup><OutputType>Exe</OutputType><TargetFramework>net10.0</TargetFramework></PropertyGroup>
        <ItemGroup><Compile Remove="Dependency/**/*.cs"/><ProjectReference Include="Dependency/Library.csproj"/></ItemGroup>
        </Project>"#).unwrap();
    std::fs::write(root.join(launch_profiles::CONFIG), r#"{"version":1,"profiles":[
        {"id":"all-code","name":"Debug dependency","program":"Program.cs","artifact":"bin/Debug/net10.0/App.dll",
         "debug":{"just_my_code":false,"stop_at_entry":true}},
        {"id":"user-code","name":"Debug user code","program":"Program.cs","artifact":"bin/Debug/net10.0/App.dll",
         "debug":{"just_my_code":true,"stop_at_entry":true}}
    ]}"#).unwrap();
    let build = tokio::process::Command::new("dotnet").args(["build", "--nologo"])
        .current_dir(root).output().await.unwrap();
    assert!(build.status.success(), "{}", String::from_utf8_lossy(&build.stdout));
    let registry = hickory_cli::debug_sessions::Registry::new();
    for (profile, expect_dependency) in [("all-code", true), ("user-code", false)] {
        let context = registry.launch_context(root, "hick:///Program.cs", "new", None).unwrap();
        let selection = hickory_cli::debug_sessions::ProfileSelection {
            id: profile.into(), fingerprint: context.fingerprint(), attach_process: None,
        };
        let (id, live, statuses) = registry.start_profile(context, &selection, &[], &[], &[], None, &mut |_| {}).await.unwrap();
        assert!(statuses.is_empty());
        let stopped = live.session.wait_for_stop(std::time::Duration::from_secs(10)).await.unwrap().unwrap();
        assert_eq!(stopped.reason, "entry");
        live.session.step(hick_dap::Step::In, stopped.thread_id, None).await.unwrap();
        let stepped = live.session.wait_for_stop(std::time::Duration::from_secs(10)).await.unwrap().unwrap();
        let stack = live.session.stack(stepped.thread_id).await.unwrap();
        assert_eq!(stack[0].name.contains("Dependency.Helper.GetValue"), expect_dependency, "{profile}: {stack:?}");
        registry.reap(&id).await;
    }
}

#[cfg(unix)]
#[tokio::test]
#[ignore = "requires Node with js-debug and Python with debugpy"]
async fn script_profiles_pause_before_the_first_statement() {
    let registry = hickory_cli::debug_sessions::Registry::new();
    for (name, source) in [
        ("app.js", "require('node:fs').writeFileSync('entered', 'yes');\n"),
        ("app.py", "with open('entered', 'w') as output: output.write('yes')\n"),
    ] {
        let directory = tempfile::tempdir().unwrap();
        let root = directory.path();
        if let Some(cache) = std::env::var_os("HICKORY_TEST_ADAPTER_CACHE") {
            std::os::unix::fs::symlink(cache, root.join(".hick-cache")).unwrap();
        }
        std::fs::write(root.join(name), source).unwrap();
        let profile = serde_json::json!({"version": 1, "profiles": [{
            "id": "entry", "name": "Debug at entry", "program": name, "debug": { "stop_at_entry": true },
        }]});
        std::fs::write(root.join(launch_profiles::CONFIG), profile.to_string()).unwrap();
        let context = registry.launch_context(root, &format!("hick:///{name}"), "new", None).unwrap();
        let selection = hickory_cli::debug_sessions::ProfileSelection {
            id: "entry".into(), fingerprint: context.fingerprint(), attach_process: None,
        };
        let (id, live, statuses) = registry.start_profile(context, &selection, &[], &[], &[], None, &mut |_| {})
            .await.unwrap_or_else(|error| panic!("{name}: {error:#}"));
        assert!(statuses.is_empty(), "{name}");
        let stopped = live.session.wait_for_stop(std::time::Duration::from_secs(15)).await.unwrap()
            .unwrap_or_else(|| panic!("{name} did not stop at entry"));
        let frames = live.session.stack(stopped.thread_id).await.unwrap();
        assert!(frames.iter().any(|frame| frame.in_document && frame.line == Some(0)), "{name}: {frames:?}");
        assert!(!root.join("entered").exists(), "{name} ran before the entry stop");
        live.session.step(hick_dap::Step::Continue, stopped.thread_id, None).await.unwrap();
        let stopped_again = tokio::time::timeout(std::time::Duration::from_secs(15), live.session.wait_until_stop())
            .await.unwrap_or_else(|_| panic!("{name} did not finish")).unwrap();
        assert!(stopped_again.is_none(), "{name}");
        assert_eq!(std::fs::read_to_string(root.join("entered")).unwrap(), "yes", "{name}");
        registry.reap(&id).await;
    }
}

#[cfg(unix)]
#[tokio::test]
#[ignore = "requires Go and Delve"]
async fn go_profile_pauses_at_process_entry() {
    let directory = tempfile::tempdir().unwrap();
    let root = directory.path();
    if let Some(cache) = std::env::var_os("HICKORY_TEST_ADAPTER_CACHE") {
        std::os::unix::fs::symlink(cache, root.join(".hick-cache")).unwrap();
    }
    std::fs::write(root.join("go.mod"), "module example.com/entry\n\ngo 1.24\n").unwrap();
    std::fs::write(root.join("main.go"), r#"package main
import "os"
func main() {
    if err := os.WriteFile("entered", []byte("yes"), 0600); err != nil { panic(err) }
}
"#).unwrap();
    std::fs::write(root.join(launch_profiles::CONFIG), r#"{"version":1,"profiles":[{
        "id":"entry","name":"Debug at entry","program":"main.go","debug":{"stop_at_entry":true}
    }]}"#).unwrap();
    let registry = hickory_cli::debug_sessions::Registry::new();
    let context = registry.launch_context(root, "hick:///main.go", "new", None).unwrap();
    let selection = hickory_cli::debug_sessions::ProfileSelection {
        id: "entry".into(), fingerprint: context.fingerprint(), attach_process: None,
    };
    let (id, live, statuses) = registry.start_profile(context, &selection, &[], &[], &[], None, &mut |_| {}).await.unwrap();
    assert!(statuses.is_empty());
    let stopped = live.session.wait_for_stop(std::time::Duration::from_secs(15)).await.unwrap().unwrap();
    assert_eq!(stopped.reason, "entry");
    assert!(!root.join("entered").exists());
    live.session.step(hick_dap::Step::Continue, stopped.thread_id, None).await.unwrap();
    assert!(tokio::time::timeout(std::time::Duration::from_secs(15), live.session.wait_until_stop())
        .await.unwrap().unwrap().is_none());
    assert_eq!(std::fs::read_to_string(root.join("entered")).unwrap(), "yes");
    registry.reap(&id).await;
}

#[tokio::test]
#[ignore = "requires Python with debugpy"]
async fn python_profiles_honor_just_my_code_when_stepping_into_the_standard_library() {
    let directory = tempfile::tempdir().unwrap();
    let root = directory.path();
    std::fs::write(root.join("app.py"), "import json\nvalue = json.loads('42')\nprint(value)\n").unwrap();
    std::fs::write(root.join(launch_profiles::CONFIG), r#"{"version":1,"profiles":[
        {"id":"all-code","name":"Debug dependency","program":"app.py","debug":{"just_my_code":false,"stop_at_entry":true}},
        {"id":"user-code","name":"Debug user code","program":"app.py","debug":{"just_my_code":true,"stop_at_entry":true}}
    ]}"#).unwrap();
    let registry = hickory_cli::debug_sessions::Registry::new();
    for (profile, expect_dependency) in [("all-code", true), ("user-code", false)] {
        let context = registry.launch_context(root, "hick:///app.py", "new", None).unwrap();
        let selection = hickory_cli::debug_sessions::ProfileSelection {
            id: profile.into(), fingerprint: context.fingerprint(), attach_process: None,
        };
        let (id, live, statuses) = registry.start_profile(context, &selection, &[], &[], &[], None, &mut |_| {}).await.unwrap();
        assert!(statuses.is_empty());
        let stopped = live.session.wait_for_stop(std::time::Duration::from_secs(10)).await.unwrap().unwrap();
        assert_eq!(stopped.reason, "entry");
        live.session.step(hick_dap::Step::Over, stopped.thread_id, None).await.unwrap();
        let at_call = live.session.wait_for_stop(std::time::Duration::from_secs(10)).await.unwrap().unwrap();
        live.session.step(hick_dap::Step::In, at_call.thread_id, None).await.unwrap();
        let stepped = live.session.wait_for_stop(std::time::Duration::from_secs(10)).await.unwrap().unwrap();
        let stack = live.session.stack(stepped.thread_id).await.unwrap();
        assert_eq!(stack[0].name == "loads", expect_dependency, "{profile}: {stack:?}");
        registry.reap(&id).await;
    }
}

#[cfg(target_os = "linux")]
#[tokio::test]
async fn process_attach_refuses_stale_discovery_before_starting_an_adapter() {
    let temp = tempfile::tempdir().unwrap();
    std::fs::write(temp.path().join("app.py"), "print(1)\n").unwrap();
    let registry = hickory_cli::debug_sessions::Registry::new();
    let context = registry.launch_context(temp.path(), "hick:///app.py", "new", None).unwrap();
    let selection = hickory_cli::debug_sessions::ProfileSelection {
        id: launch_profiles::TRANSIENT_ATTACH_ID.into(),
        fingerprint: context.fingerprint(),
        attach_process: Some(launch_profiles::AttachProcess {
            pid: std::num::NonZeroU32::new(std::process::id()).unwrap(),
            language: "csharp".into(),
            start_time: Some("expired".into()),
        }),
    };
    let mut output = Vec::new();
    let result = registry.start_profile(context, &selection, &[], &[], &[], None, &mut |line| output.push(line)).await;
    assert!(matches!(result, Err(error) if error.to_string().contains("Refresh the list")));
    assert!(output.is_empty());
}
