<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-dap/tests/live_session_csharp.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-095fece59d06"></a>
## `crates/hick-dap/tests/live_session_csharp.rs`

Related contracts: [A Breakpoint That Is Not Bound Yet Is Not Refused](../../../../guarantees/debugging/a-breakpoint-that-is-not-bound-yet-is-not-refused/contract.md), [Launch the artifact built from the selected compiled project](../../../../guarantees/debugging/a-compiled-language-launches-what-a-build-produced/contract.md), [Install a supported debugger archive into its declared prefix](../../../../guarantees/debugging/an-adapter-that-ships-as-an-archive-installs-like-any-other/contract.md).

<a id="f-095fece59d06-DOC"></a>
### `DOC`

A real C# debug session, against netcoredbg, over a real document.
Protects docs/guarantees/debugging/a-compiled-language-launches-what-a-build-produced.md
This is the test the build step existed for and could not have. Its whole
reason to be is the step every other language skips: what is launched here
is **not** the file the document generated. `Program.cs` is source;
netcoredbg launches `app.dll`, and the breakpoint a person set on a
document line still has to arrive in the right frame.
Skipped loudly, and separately, for each of the two things it needs — the
.NET SDK to build and netcoredbg to debug — because "skipped" and "passed"
must never look alike.

<storycode:copy id="f-095fece59d06-DOC">
//! A real C# debug session, against netcoredbg, over a real document.
//!
//! Protects docs/guarantees/debugging/a-compiled-language-launches-what-a-build-produced.md
//!
//! This is the test the build step existed for and could not have. Its whole
//! reason to be is the step every other language skips: what is launched here
//! is **not** the file the document generated. `Program.cs` is source;
//! netcoredbg launches `app.dll`, and the breakpoint a person set on a
//! document line still has to arrive in the right frame.
//!
//! Skipped loudly, and separately, for each of the two things it needs — the
//! .NET SDK to build and netcoredbg to debug — because "skipped" and "passed"
//! must never look alike.

use std::path::Path;
use std::sync::Arc;
use std::time::Duration;

use hick_dap::{Breakpoint, Launch, Mapping, Session};

const DOC: &str = r##"<?xml version="1.0" encoding="UTF-8"?>
<hick:doc xmlns:hick="http://www.hickorydocs.com/1.0" weave="out.md">
# Pricing, in C#

Every line is quantity times unit price.

<hick:file path="app/app.csproj">
<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <OutputType>Exe</OutputType>
    <TargetFramework>net10.0</TargetFramework>
  </PropertyGroup>
</Project>
</hick:file>

<hick:file path="app/Program.cs">
class Program
{
    static decimal LineTotal(int quantity, decimal unitPrice)
    {
        decimal subtotal = quantity * unitPrice;
        subtotal += 1;
        return subtotal;
    }

    static void Main()
    {
        System.Console.WriteLine(LineTotal(3, 1.25m));
        System.Console.WriteLine(LineTotal(4, 1.25m));
        System.Console.WriteLine(LineTotal(5, 1.25m));
        System.Console.WriteLine(LineTotal(6, 1.25m));
        System.Console.WriteLine(LineTotal(7, 1.25m));
        System.Console.WriteLine(LineTotal(8, 1.25m));
        System.Console.WriteLine(LineTotal(9, 1.25m));
        try { throw new System.InvalidOperationException("pricing fixture exception"); }
        catch (System.InvalidOperationException) { System.Console.WriteLine("recovered"); }
    }
}
</hick:file>
</hick:doc>
"##;

</storycode:copy>
<a id="f-095fece59d06-SUBTOTAL_LINE"></a>
### `SUBTOTAL_LINE`

0-based document line of `        decimal subtotal = quantity * unitPrice;`.
Counted from `<?xml` as line 0. One line out is not a rounding error: the
line above is the method signature, which is a different frame.

<storycode:copy id="f-095fece59d06-SUBTOTAL_LINE">
/// 0-based document line of `        decimal subtotal = quantity * unitPrice;`.
///
/// Counted from `<?xml` as line 0. One line out is not a rounding error: the
/// line above is the method signature, which is a different frame.
const SUBTOTAL_LINE: u32 = 20;

</storycode:copy>
<a id="f-095fece59d06-borrow_this_repos_adapters"></a>
### `borrow_this_repos_adapters`

Point the scratch project at the adapter this repository installed.
A developer runs `hick dap install csharp` once, at the top of this repo;
a test project in a temp directory is nowhere near it. Without this the
test skips on the machine most likely to be running it, which is how a
suite ends up green while testing nothing — the same borrow
`live_session.rs` does for debugpy.

<storycode:copy id="f-095fece59d06-borrow_this_repos_adapters">
/// Point the scratch project at the adapter this repository installed.
///
/// A developer runs `hick dap install csharp` once, at the top of this repo;
/// a test project in a temp directory is nowhere near it. Without this the
/// test skips on the machine most likely to be running it, which is how a
/// suite ends up green while testing nothing — the same borrow
/// `live_session.rs` does for debugpy.
#[cfg(unix)]
fn borrow_this_repos_adapters(into: &Path) {
    let cache = Path::new(env!("CARGO_MANIFEST_DIR")).join("../../.hick-cache");
    if cache.join("adapters/netcoredbg/netcoredbg").exists() {
        let _ = std::os::unix::fs::symlink(cache, into.join(".hick-cache"));
    }
}

</storycode:copy>
<a id="f-095fece59d06-borrow_this_repos_adapters-2"></a>
### `borrow_this_repos_adapters`

<storycode:copy id="f-095fece59d06-borrow_this_repos_adapters-2">
#[cfg(not(unix))]
fn borrow_this_repos_adapters(_into: &Path) {}

</storycode:copy>
<a id="f-095fece59d06-have"></a>
### `have`

<storycode:copy id="f-095fece59d06-have">
fn have(program: &str) -> bool {
    std::process::Command::new(program)
        .arg("--version")
        .stdout(std::process::Stdio::null())
        .stderr(std::process::Stdio::null())
        .status()
        .map(|s| s.success())
        .unwrap_or(false)
}

</storycode:copy>
<a id="f-095fece59d06-a_breakpoint_on_a_csharp_document_line_stops_inside_the_assembly"></a>
### `a_breakpoint_on_a_csharp_document_line_stops_inside_the_assembly`

The live test also runs toward a conditional breakpoint in the Markdown document. It observes an intervening breakpoint, continues through the restored conditional target, and then runs to the target during the program’s second call. Force Step Over skips a breakpoint inside the third call and restores it before the fourth call.

The launch installs a function breakpoint on the entry method before configuration completes. The first pause witnesses that the program can stop at a named method before a line breakpoint later in the program.

A final resume clears the source breakpoints and stops at a named method through the adapter’s function breakpoint request. Inspecting the argument distinguishes that stop from the earlier calls.

The exception read comes from the real stopped adapter. A caught exception with a known type and message distinguishes it from an ordinary stopped stack or console text.

<storycode:copy id="f-095fece59d06-a_breakpoint_on_a_csharp_document_line_stops_inside_the_assembly">
#[tokio::test(flavor = "multi_thread")]
async fn a_breakpoint_on_a_csharp_document_line_stops_inside_the_assembly() {
    if !have("dotnet") {
        eprintln!("SKIPPED: no .NET SDK on this machine, so nothing can be built");
        return;
    }
    let dir = tempfile::tempdir().expect("scratch");
    let root = dir.path();
    std::fs::write(root.join("doc.md"), DOC).expect("write the document");

    let mapping = Arc::new(Mapping::for_document(Path::new("doc.md"), DOC, root).expect("mapping"));
    let files = hick_dap::weave_into(DOC, root).expect("the document weaves");
    let entry = hick_dap::entry_point(&files).expect("Program.cs is debuggable");

    // Discovery BEFORE the build, the way the real path orders it: a machine
    // with no netcoredbg should not spend a build finding that out.
    borrow_this_repos_adapters(root);
    let Some(adapter) = hick_dap::discover("csharp", root) else {
        eprintln!(
            "SKIPPED: no C# debug adapter on this machine.\n{}",
            hick_dap::how_to_get("csharp")
        );
        return;
    };
    eprintln!("using adapter {} ({})", adapter.adapter, adapter.origin);

    let mut said: Vec<String> = Vec::new();
    let program = hick_dap::build(&entry, root, root, &mut |line| {
        if let hick_dap::BuildOutput::Out(t) | hick_dap::BuildOutput::Err(t) = line {
            said.push(t);
        }
    })
    .await
    .unwrap_or_else(|e| panic!("the build failed:\n{e:#}\n{}", said.join("\n")));

    // The claim this whole change exists to make.
    assert_ne!(program, entry, "the source was launched, not the assembly");
    assert!(program.ends_with("app.dll"), "{program:?}");

    let breakpoints = vec![Breakpoint {
        line: SUBTOTAL_LINE,
        condition: None,
        hit_condition: None,
        log_message: None,
    }];
    let (session, statuses) = Session::start(
        Launch {
            function_breakpoints: vec!["Program.Main".into()],
            transport: adapter.transport,
            multi_session: adapter.multi_session,
            adapter_extra: adapter.launch_extra.clone(),
            adapter: adapter.command,
            program: program.clone(),
            cwd: program.parent().unwrap().to_path_buf(),
            extra: serde_json::json!({}),
        },
        mapping,
        &breakpoints,
    )
    .await
    .expect("the session starts");

    assert_eq!(statuses.len(), 1);
    assert_eq!(statuses[0].line, SUBTOTAL_LINE);
    // **netcoredbg does not verify at set time**, and this asserts that
    // rather than working around it. debugpy answers `setBreakpoints` with
    // `verified: true`; netcoredbg answers "The breakpoint is pending and
    // will be resolved when debugging starts" and binds it when the module
    // loads. Both then stop the program in the same place — the rest of this
    // test is the proof.
    //
    // It matters because the gutter draws an unverified breakpoint hollow,
    // which is how it says "this will not bind". Under netcoredbg every C#
    // breakpoint would wear that mark for the life of the session while
    // working perfectly. Nothing here consumes DAP's `breakpoint` EVENT, so
    // the later verification is never seen. See the guarantee's caveats.
    assert_eq!(
        statuses[0].state,
        hick_dap::BindState::Pending,
        "netcoredbg confirmed at set time — if this now happens, the promotion \
         below is dead code rather than the fix: {statuses:?}"
    );

    let entry = session.wait_for_stop(Duration::from_secs(10)).await.unwrap().expect("entry method breakpoint stopped");
    let stack = session.stack(entry.thread_id).await.unwrap();
    assert!(stack[0].name.contains("Main"), "{stack:?}");
    let modules = session.modules().await.unwrap();
    let program_module = modules.modules.iter().find(|module| module.name == "app.dll")
        .unwrap_or_else(|| panic!("app.dll was not reported: {modules:?}"));
    assert!(program_module.symbol_status.as_deref().is_some_and(|status| status.contains("loaded")),
        "{program_module:?}");
    session.set_function_breakpoints(&[]).await.unwrap();
    session.step(hick_dap::Step::Continue, entry.thread_id, None).await.unwrap();

    let stopped = session
        .wait_for_stop(Duration::from_secs(60))
        .await
        .expect("waiting works")
        .expect("the program stopped");
    assert_eq!(stopped.reason, "breakpoint");

    // The stack comes back in DOCUMENT coordinates, through the same
    // `Mapping` every other language uses — via a pdb this time, which is
    // the half no unit test could reach.
    let frames = session.stack(stopped.thread_id).await.expect("a stack");
    let top = frames.first().expect("a top frame");
    assert!(
        top.name.contains("LineTotal"),
        "stopped in the wrong frame: {top:?}"
    );
    assert_eq!(
        top.line,
        Some(SUBTOTAL_LINE),
        "the frame is not on the document line the breakpoint was set on: {top:?}"
    );

    let value = session
        .evaluate("quantity", Some(top.id), "watch")
        .await
        .expect("evaluating in the stopped frame");
    assert_eq!(value.value, "3", "argument read from the real frame");
    let locals = session.variables(top.id).await.unwrap();
    let quantity = locals.iter().find(|local| local.name == "quantity").unwrap();
    let container = quantity.writable_container.expect("adapter-reported writable local container");
    let updated = session.set_variable(container, "quantity", "9").await.unwrap();
    assert_eq!(updated.value, "9");
    assert_eq!(session.evaluate("quantity", Some(top.id), "watch").await.unwrap().value, "9");
    assert!(session.capabilities().set_expression);
    let assignment = session.set_expression(top.id, "quantity", "quantity + 2").await.unwrap();
    assert_eq!(assignment.value, "11");
    assert_eq!(session.evaluate("quantity", Some(top.id), "watch").await.unwrap().value, "11");

    // The promotion: netcoredbg sent a `breakpoint` event when the module
    // loaded, and the status the app reads has moved from pending to bound.
    // Without this the gutter draws every C# breakpoint half-filled for the
    // life of a session while the program stops on it perfectly.
    let settled = session.breakpoint_statuses();
    assert_eq!(
        settled
            .iter()
            .find(|s| s.line == SUBTOTAL_LINE)
            .map(|s| s.state),
        Some(hick_dap::BindState::Bound),
        "the breakpoint never left `pending` even though the program stopped on it: {settled:?}"
    );

    // The target already has a conditional breakpoint that cannot fire. The
    // temporary unconditional target must be cleared even when another stop wins.
    assert!(session.capabilities().conditional_breakpoints);
    let target = SUBTOTAL_LINE + 2;
    let conditional = Breakpoint {
        line: target,
        condition: Some("quantity < 0".into()),
        hit_condition: None,
        log_message: None,
    };
    let intervening = Breakpoint { line: SUBTOTAL_LINE + 1, ..breakpoints[0].clone() };
    session.set_breakpoints(&[breakpoints[0].clone(), intervening, conditional.clone()]).await.unwrap();
    session.run_to(target, stopped.thread_id).await.expect("run to the document return line");
    let stop_line = || async {
        let stop = session.wait_for_stop(Duration::from_secs(10)).await.unwrap().expect("program stopped");
        let stack = session.stack(stop.thread_id).await.unwrap();
        (stop.thread_id, stack[0].line)
    };
    let (thread, line) = stop_line().await;
    assert_eq!(line, Some(SUBTOTAL_LINE + 1), "the intervening breakpoint stops first");
    session.step(hick_dap::Step::Continue, thread, None).await.unwrap();
    let (thread, line) = stop_line().await;
    assert_eq!(line, Some(SUBTOTAL_LINE), "continuing past the conditional target reaches the second call");
    session.set_breakpoints(&[breakpoints[0].clone(), conditional]).await.unwrap();
    session.run_to(target, thread).await.unwrap();
    let (thread, line) = stop_line().await;
    assert_eq!(line, Some(target), "Run to Cursor overrides the false condition for this resume");

    let third_call = DOC.lines().position(|line| line.contains("LineTotal(5,")).unwrap() as u32;
    let at_call = Breakpoint { line: third_call, ..breakpoints[0].clone() };
    session.set_breakpoints(&[breakpoints[0].clone(), at_call]).await.unwrap();
    session.step(hick_dap::Step::Continue, thread, None).await.unwrap();
    let (thread, line) = stop_line().await;
    assert_eq!(line, Some(third_call));
    session.step(hick_dap::Step::ForceOver, thread, None).await.unwrap();
    let (thread, line) = stop_line().await;
    assert_eq!(line, Some(third_call + 1), "Force Step Over skips the breakpoint inside the third call");
    session.step(hick_dap::Step::Continue, thread, None).await.unwrap();
    let (thread, line) = stop_line().await;
    assert_eq!(line, Some(SUBTOTAL_LINE), "the same breakpoint stops the fourth call");

    let intervening = Breakpoint { line: SUBTOTAL_LINE + 1, ..breakpoints[0].clone() };
    session.set_breakpoints(&[breakpoints[0].clone(), intervening]).await.unwrap();
    session.force_run_to(target, thread).await.unwrap();
    let (thread, line) = stop_line().await;
    assert_eq!(line, Some(target), "Force Run to Cursor passes the intervening breakpoint");
    session.step(hick_dap::Step::Continue, thread, None).await.unwrap();
    let (thread, line) = stop_line().await;
    assert_eq!(line, Some(SUBTOTAL_LINE), "the original breakpoints are active again");

    assert!(session.capabilities().function_breakpoints);
    session.set_breakpoints(&[]).await.unwrap();
    session.set_function_breakpoints(&[hick_dap::session::FunctionBreakpoint::Conditional {
        name: "Program.LineTotal".into(), condition: Some("quantity == 9".into()), hit_condition: None,
    }]).await.unwrap();
    session.step(hick_dap::Step::Continue, thread, None).await.unwrap();
    let stop = session.wait_for_stop(Duration::from_secs(10)).await.unwrap().expect("function breakpoint stopped");
    let stack = session.stack(stop.thread_id).await.unwrap();
    assert!(stack[0].name.contains("LineTotal"), "{stack:?}");
    assert_eq!(session.evaluate("quantity", Some(stack[0].id), "watch").await.unwrap().value, "9");

    assert!(session.capabilities().exception_info);
    session.set_function_breakpoints(&[]).await.unwrap();
    session.set_exception_breakpoints(&["all".into()]).await.unwrap();
    session.step(hick_dap::Step::Continue, stop.thread_id, None).await.unwrap();
    let exception = session.wait_for_stop(Duration::from_secs(10)).await.unwrap().unwrap();
    assert_eq!(exception.reason, "exception");
    let details = session.exception_info(exception.thread_id).await.unwrap();
    assert!(details.id.contains("InvalidOperationException"), "{details:?}");
    assert!(details.message.as_deref().or(details.description.as_deref()).is_some_and(
        |message| message.contains("pricing fixture exception")), "{details:?}");
}
</storycode:copy>

### Assemble `crates/hick-dap/tests/live_session_csharp.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-dap/tests/live_session_csharp.rs"><storycode:paste select="#f-095fece59d06-DOC"/><storycode:paste select="#f-095fece59d06-SUBTOTAL_LINE"/><storycode:paste select="#f-095fece59d06-borrow_this_repos_adapters"/><storycode:paste select="#f-095fece59d06-borrow_this_repos_adapters-2"/><storycode:paste select="#f-095fece59d06-have"/><storycode:paste select="#f-095fece59d06-a_breakpoint_on_a_csharp_document_line_stops_inside_the_assembly"/></storycode:file>

</storycode:doc>
