<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Launch a comparison frontend with its local workspace engine

For maintainers iterating on the equivalent Apple and browser editor frontends.

The comparison runner is a host-side development tool. It uses the desktop engine attachment protocol; a phone still connects to this host over ADB or simulator loopback. Handle engine-daemon arguments before parsing frontend arguments so the existing self-spawning engine works. KDE and WinForms both serve the compiled editor through the loopback workspace host. Accept the original Linux launcher flag for installed KDE builds. Ctrl-C and SIGTERM cancel setup as well as the running frontend, then run teardown. The `all` mode prepares the sample once and starts four ordinary platform launchers against that folder; each attaches to the same workspace engine with its own callback origin. If a platform exits, stop its peers instead of leaving a misleading partial comparison running. Graceful child shutdown lets nested launchers clean their own process groups before a forced stop.

On macOS, label each startup phase before it waits on a tool or the engine.
The Rust build reports progress through Cargo before the launcher starts.
The macOS launcher uses the same SwiftPM and Rust archive build as the other
Apple Simple recipes, including the explicit AppKit comparison setting.

<ui:copy id="simple-3119f25e95-0">
use anyhow::{Context, Result, bail, ensure};
use hickory_cli::{ExecutorChoice, engine};
use serde_json::Value;
use std::{
    env,
    path::{Path, PathBuf},
    process::Stdio,
    time::{Duration, Instant},
};
use tokio::{
    net::TcpListener,
    process::{Child, Command},
};

#[path = "simple_dev/reload.rs"]
mod reload;
#[path = "simple_dev/linux_host.rs"]
mod workspace_host;
#[cfg(test)]
use reload::mobile_reload_command;
use reload::supervise_mobile;

fn main() -> Result<()> {
    let args: Vec<String> = env::args().skip(1).collect();
    if let Some(result) = engine::run_argv(&args) {
        return result;
    }
    if args.first().is_some_and(|arg| matches!(arg.as_str(), "--workspace-host" | "--linux-host")) {
        return tokio::runtime::Runtime::new()?.block_on(workspace_host::run(&args[1..]));
    }
    let platform = args.first().map(String::as_str).unwrap_or("browser");
    let session_child = args.get(1).is_some_and(|arg| arg == "--session-child");
    ensure!(
        (args.len() <= 1
            || (args.len() == 2 && session_child && ["ios", "android"].contains(&platform)))
            && ["browser", "apple", "ios", "android", "linux", "windows", "all"].contains(&platform),
        "Usage: just simple-dev browser|apple|ios|android|linux|windows|all"
    );
    let root = PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .join("../..")
        .canonicalize()?;
    env::set_current_dir(root)?;
    ensure!(platform != "linux" || cfg!(target_os = "linux"), "The KDE frontend builds and runs on Linux. Run just simple-dev linux on a Linux desktop.");
    ensure!(platform != "windows" || cfg!(windows), "The WinForms frontend builds and runs on Windows. Run just simple-dev windows from Git Bash on Windows.");
    if platform == "apple" {
        eprintln!("[simple-dev apple] Selecting Xcode");
    }
    if ["apple", "ios", "all"].contains(&platform) {
        configure_xcode()?;
    }
    tokio::runtime::Runtime::new()?.block_on(async {
        let mut session = Session::default();
        let result = tokio::select! {
            result = async {
                if ["ios", "android"].contains(&platform) && !session_child {
                    supervise_mobile(platform, &mut session).await
                } else {
                    launch(platform, &mut session).await
                }
            } => result,
            result = interrupted() => result,
        };
        session.cleanup().await;
        result
    })
}

fn configure_xcode() -> Result<()> {
    ensure!(cfg!(target_os = "macos"), "Apple frontends require macOS");
    if env::var_os("DEVELOPER_DIR").is_some() {
        return Ok(());
    }
    let selected = std::process::Command::new("xcode-select")
        .arg("-p")
        .output()?;
    let selected = PathBuf::from(String::from_utf8_lossy(&selected.stdout).trim());
    if selected.join("usr/bin/xcodebuild").is_file() {
        return Ok(());
    }
    let mut apps: Vec<PathBuf> = std::fs::read_dir("/Applications")?
        .filter_map(Result::ok)
        .map(|entry| entry.path())
        .filter(|path| {
            path.file_name()
                .is_some_and(|name| name.to_string_lossy().starts_with("Xcode"))
        })
        .map(|path| path.join("Contents/Developer"))
        .filter(|path| path.join("usr/bin/xcodebuild").is_file())
        .collect();
    apps.sort();
    let developer = apps
        .pop()
        .context("Install full Xcode and select it with DEVELOPER_DIR")?;
    println!("Xcode: {}", developer.display());
    // This runs on the initial thread, before constructing the async runtime.
    unsafe {
        env::set_var("DEVELOPER_DIR", developer);
    }
    Ok(())
}

async fn interrupted() -> Result<()> {
    #[cfg(unix)]
    {
        let mut term = tokio::signal::unix::signal(tokio::signal::unix::SignalKind::terminate())?;
        tokio::select! { result = tokio::signal::ctrl_c() => result?, _ = term.recv() => {} }
    }
    #[cfg(not(unix))]
    tokio::signal::ctrl_c().await?;
    Ok(())
}

</ui:copy>

## Keep the device alive while replacing app revisions

For iOS and Android, a host session selects the target once and owns only the emulator or simulator it starts. The existing shared commit supervisor runs a separate app session per revision, rebuilt from current working files and passed the pinned serial or UDID; we reuse its tested Git resolution, coalescing and failure recovery rather than adding another watcher. Cancelling a revision stops the app, removes its ADB forwarding and detaches the engine before another build/install starts. The host session remains alive through commits and failed builds, so other connected devices cannot redirect an update. Ctrl-C tears down both lifetimes. iOS currently targets the existing simulator workflow; physical iPhone signing is not added here.

The user explicitly authorizes repeated in-place mobile updates for this development command, overriding the skill’s default prohibition on repeating phone updates. `install -r` and `simctl install` retain the existing app identity and data; no uninstall, data reset or SDK wipe is part of a reload. The `all` coordinator launches each platform through `just simple-dev`, so their ordinary supervision stays inside the canonical command.

<ui:copy id="simple-mobile-reload">
use super::{Session, android_device, cmd, ios_device};
use anyhow::Result;
use std::path::PathBuf;
use tokio::process::Command;

pub(super) fn mobile_reload_command(platform: &str, target: &str) -> Command {
    let root = PathBuf::from(env!("CARGO_MANIFEST_DIR")).join("../..");
    let supervisor = root.join(if cfg!(windows) {
        "target/dev-supervisor.exe"
    } else {
        "target/dev-supervisor"
    });
    let mut command = cmd(
        supervisor,
        &[
            "cargo",
            "run",
            "--quiet",
            "--locked",
            "-p",
            "hickory-cli",
            "--example",
            "simple_dev",
            "--",
            platform,
            "--session-child",
        ],
    );
    command.env(
        if platform == "android" {
            "ANDROID_SERIAL"
        } else {
            "HICKORY_IOS_DEVICE"
        },
        target,
    );
    command
}

pub(super) async fn supervise_mobile(platform: &str, hosts: &mut Session) -> Result<()> {
    let target = if platform == "android" {
        android_device(hosts).await?.1
    } else {
        ios_device(hosts).await?
    };
    println!(
        "Watching commits: {platform} app updates stay on {target}; Ctrl-C stops the session."
    );
    // The shared supervisor rebuilds this executable and its engine on every
    // commit. Only the host owns emulator/simulator lifetime across revisions.
    hosts
        .run(&mut mobile_reload_command(platform, &target))
        .await
}
</ui:copy>


Own each subprocess before waiting on it. On cancellation kill the entire Unix process group (or Windows process tree), not just a package-manager wrapper. Explicit device cleanup runs before emulator shutdown; detach the engine client with acknowledgement so its normal last-client shutdown can run. Existing devices and ADB’s shared server are not terminated.

<ui:copy id="simple-3119f25e95-1">
#[derive(Default)]
struct Session {
    children: Vec<Child>,
    undo: Vec<Command>,
    guard: Option<engine::ClientGuard>,
}
impl Session {
    fn spawn(&mut self, command: &mut Command) -> Result<usize> {
        command.kill_on_drop(true);
        #[cfg(unix)]
        command.process_group(0);
        let child = command
            .spawn()
            .with_context(|| format!("Starting {command:?}"))?;
        self.children.push(child);
        Ok(self.children.len() - 1)
    }
    async fn run(&mut self, command: &mut Command) -> Result<()> {
        let index = self.spawn(command)?;
        let status = self.children[index].wait().await?;
        ensure!(status.success(), "Command failed ({status}): {command:?}");
        Ok(())
    }
    async fn output(&mut self, command: &mut Command) -> Result<String> {
        use tokio::io::AsyncReadExt;
        command.stdout(Stdio::piped());
        let index = self.spawn(command)?;
        let mut stdout = self.children[index].stdout.take().unwrap();
        let mut bytes = Vec::new();
        let (read, status) =
            tokio::join!(stdout.read_to_end(&mut bytes), self.children[index].wait());
        read?;
        ensure!(status?.success(), "Command failed: {command:?}");
        Ok(String::from_utf8(bytes)?)
    }
    async fn cleanup(&mut self) {
        for command in self.undo.iter_mut().rev() {
            match tokio::time::timeout(Duration::from_secs(10), command.kill_on_drop(true).status())
                .await
            {
                Ok(Ok(status)) if status.success() => {}
                result => eprintln!("Cleanup {command:?}: {result:?}"),
            }
        }
        // Child launchers have their own service groups. Give their signal
        // handlers time to clean those up before escalating to a hard kill.
        #[cfg(unix)]
        for child in self.children.iter_mut().rev() {
            if let Some(pid) = child.id() {
                unsafe {
                    libc::kill(-(pid as i32), libc::SIGTERM);
                }
            }
        }
        for child in self.children.iter_mut().rev() {
            if tokio::time::timeout(Duration::from_secs(30), child.wait())
                .await
                .is_err()
            {
                stop_group(child);
                let _ = child.wait().await;
            }
        }
        if let Some(guard) = self.guard.take() {
            match tokio::time::timeout(Duration::from_secs(10), guard.detach()).await {
                Ok(Ok(())) => {}
                result => eprintln!("Backend detach: {result:?}"),
            }
        }
    }
}
fn stop_group(child: &mut Child) {
    // A completed child has no live PID; never signal a recycled process ID.
    if let Some(pid) = child.id() {
        #[cfg(unix)]
        unsafe {
            libc::kill(-(pid as i32), libc::SIGKILL);
        }
        #[cfg(windows)]
        {
            let _ = std::process::Command::new("taskkill")
                .args(["/T", "/F", "/PID", &pid.to_string()])
                .status();
        }
        let _ = child.start_kill();
    }
}
impl Drop for Session {
    fn drop(&mut self) {
        for child in self.children.iter_mut().rev() {
            stop_group(child);
        }
    }
}
fn cmd(program: impl AsRef<std::ffi::OsStr>, args: &[&str]) -> Command {
    let mut command = Command::new(program);
    command.args(args);
    command
}

</ui:copy>

Use the prepared code-review showcase by default. The earlier demo stays at
`.dev/simple-ui/project` and can still be opened explicitly. Only a missing default workspace triggers the fixture preparation and its explicit recorded sample run; existing folders retain all edits and cached services. An explicit HICKORY_PROJECT_DIR must already exist and bypasses sample preparation. The all-platform supervisor passes its chosen folder to each child, so preparation happens once. The callback listens on an OS-assigned loopback port. Configure the browser origin before starting its proxy; strictPort prevents Vite silently moving to a disallowed origin. A native launch passes the origin as startup configuration rather than asking the user to copy a port. On macOS, wrap the built executable in a named, ad-hoc-signed app bundle so AppKit has a real application identity. Launch it through macOS Launch Services with `open -n -W` so foreground activation works as a normal app. Pass the backend origin and development host PID explicitly; the app watches that host and terminates when it exits. Supervise the waiting `open` process as an owned child; use a per-launch directory to avoid replacing a running app’s executable.

The Mac launcher must install the SwiftPM resource bundle before signing its app. Copying only the executable loses the local preview page and every relative engine/font dependency. Replace the installed resource bundle on each build so removed assets cannot survive a restart. The packaging witness checks nested assets, replacement and refusal when the build bundle is missing.

An explicit `HICKORY_OPEN_FILE` names a regular file relative to the workspace.
Keep the supplied path identity for the frontend tree and check its resolved
location before handing it to a host. The browser puts that identity in a query
parameter. macOS and iOS receive it through app startup configuration. Android
passes it as a string extra through the device shell, where quoting preserves
spaces, Unicode and punctuation as one argument.

Without an explicit file, use the workbook only for the prepared showcase.
An existing workspace may have renamed or removed its workbook, so a missing
or out-of-workspace default leaves the editor empty. The same anchor goes to
every host, and a caller's explicit file still goes through full validation.

The macOS development launcher uses `uv` to install the locked worker on a
fresh checkout and refresh it on later launches. The sandbox reads installed
packages, so it needs a refresh to see changes to the worker source. Other
launch targets refresh an existing worker from the local cache. A caller-supplied
runtime bypasses synchronization. If synchronization fails, report the error and
open the editor with the previously installed runtime when available.

Resolve the interpreter in the host checkout and preserve the virtual
environment's launcher path so Python can find its packages. Use that same
path for the startup engine and for local workspace hosts the Apple app starts
from its folder picker. This lets a newly opened workspace use the worker
without installing anything in the selected folder.

Native preview bundles depend on the same locked web packages as Vite.
Check for the actual bundler and Vite entry point, not merely the presence of
the installation directory: an empty or interrupted installation can leave
that directory behind. Refresh missing or stale dependencies before any
frontend prepares resources, so Apple and browser launches follow the same
ordering. The resource preparation script itself remains offline.

<ui:copy id="simple-3119f25e95-2">
fn project_directory(root: &Path, supplied: Option<PathBuf>) -> Result<(PathBuf, bool)> {
    if let Some(path) = supplied {
        let path = path
            .canonicalize()
            .context("HICKORY_PROJECT_DIR must be an existing folder")?;
        ensure!(
            path.is_dir(),
            "HICKORY_PROJECT_DIR must be a directory: {}",
            path.display()
        );
        return Ok((path, false));
    }
    let path = root.join(".dev/simple-ui/code-review");
    let prepare = !path.try_exists()?;
    ensure!(
        prepare || path.is_dir(),
        "Default sample workspace must be a directory: {}",
        path.display()
    );
    Ok((path, prepare))
}

fn requested_file(project: &Path, supplied: Option<std::ffi::OsString>) -> Result<Option<String>> {
    let Some(supplied) = supplied else {
        return Ok(None);
    };
    let path = supplied.into_string().map_err(|_| {
        anyhow::anyhow!(
            "HICKORY_OPEN_FILE is not UTF-8. Choose a workspace file with a UTF-8 path."
        )
    })?;
    ensure!(
        !path.contains('\\')
            && Path::new(&path)
                .components()
                .all(|part| matches!(part, std::path::Component::Normal(_)))
            && path.split('/').all(|part| !matches!(part, "" | "." | "..")),
        "HICKORY_OPEN_FILE must be a workspace-relative file path: {path:?}. Use its path from the workspace root."
    );
    let root = project.canonicalize()?;
    let target = root.join(&path).canonicalize().with_context(|| {
        format!(
            "Cannot open {path:?} in {}. Check its workspace-relative path.",
            root.display()
        )
    })?;
    ensure!(
        target.starts_with(&root) && target.is_file(),
        "Cannot open {path:?} in {}. Choose a regular file within the workspace.",
        root.display()
    );
    Ok(Some(path))
}

fn browser_page(port: u16, file: Option<&str>) -> Result<reqwest::Url> {
    let mut url = reqwest::Url::parse(&format!("http://127.0.0.1:{port}/simple.html"))?;
    if let Some(file) = file {
        url.query_pairs_mut().append_pair("path", file);
    }
    Ok(url)
}

fn initial_file(project: &Path, supplied: Option<std::ffi::OsString>, showcase: bool) -> Result<Option<String>> {
    if supplied.is_some() || !showcase {
        return requested_file(project, supplied);
    }
    Ok(requested_file(project, Some("workbook.md".into())).ok().flatten())
}

fn checkout_python(root: &Path) -> Option<PathBuf> {
    let path = root.join(if cfg!(windows) {
        "apps/agent/.venv/Scripts/python.exe"
    } else {
        "apps/agent/.venv/bin/python"
    });
    path.is_file().then_some(path)
}

async fn development_python(root: &Path, session: &mut Session, install: bool) -> Option<PathBuf> {
    if let Some(path) = env::var_os("HICKORY_AGENT_PYTHON") {
        return Some(PathBuf::from(path));
    }
    let installed = checkout_python(root);
    if !install && installed.is_none() {
        return None;
    }
    let mut sync = cmd("uv", &[
        "sync", "--project", "apps/agent", "--locked", "--no-editable",
        "--reinstall-package", "hickory-agent-worker",
    ]);
    sync.env("UV_PROJECT_ENVIRONMENT", root.join("apps/agent/.venv"));
    if !install {
        sync.arg("--offline");
    } else if installed.is_none() {
        eprintln!("[simple-dev apple] Installing the locked Python agent worker");
    }
    match session.run(&mut sync).await {
        Ok(()) => checkout_python(root),
        Err(error) => {
            if installed.is_some() {
                eprintln!("Could not refresh the Python agent. Using the installed worker. {error:#}");
            } else {
                eprintln!("Could not install the Python agent. The editor will still open. Check that uv is on PATH and rerun just simple-dev apple. {error:#}");
            }
            installed
        }
    }
}

async fn launch(platform: &str, session: &mut Session) -> Result<()> {
    let root = PathBuf::from(env!("CARGO_MANIFEST_DIR"))
        .join("../..")
        .canonicalize()?;
    env::set_current_dir(&root)?;
    let supplied_project = env::var_os("HICKORY_PROJECT_DIR").map(PathBuf::from);
    let showcase = supplied_project.is_none();
    let (project, prepare) = project_directory(&root, supplied_project)?;
    if prepare {
        if platform == "apple" {
            eprintln!("[simple-dev apple] Preparing the example workspace for first launch");
        }
        session
            .run(&mut cmd(
                "cargo",
                &["build", "--locked", "-p", "hickory-cli", "--bin", "hick"],
            ))
            .await?;
        session
            .run(&mut cmd(
                if cfg!(windows) { "python" } else { "python3" },
                &["examples/simple-ui/prepare.py", "--record"],
            ))
            .await?;
    }
    ensure!(
        project.is_dir(),
        "Workspace must be a directory: {}",
        project.display()
    );
    let file = initial_file(&project, env::var_os("HICKORY_OPEN_FILE"), showcase)?;
    let python = development_python(&root, session, cfg!(target_os = "macos") && platform == "apple").await;
    if let Some(executable) = match platform {
        "linux" => Some("target/simple-linux/app/bin/hickory-simple"),
        "windows" => Some("target/simple-windows/app/HickorySimple.exe"),
        _ => None,
    } {
        session.run(&mut cmd("just", &["simple-build", platform])).await?;
        let mut command = cmd(root.join(executable), &[]);
        if let Some(python) = &python {
            command.env("HICKORY_AGENT_PYTHON", python);
        }
        if let Some(file) = &file {
            command.args(["--file", file]);
        }
        return session.run(command.arg(project)).await;
    }
    if platform == "all" {
        println!(
            "Launching browser, macOS, iOS simulator and Android against {}",
            project.display()
        );
        session
            .run(&mut cmd(
                "swiftc",
                &[
                    "scripts/simple-window-layout.swift",
                    "-o",
                    "target/simple-window-layout",
                ],
            ))
            .await?;
        let first_platform = session.children.len();
        let mut platforms = Vec::new();
        for platform in ["browser", "apple", "ios", "android"] {
            let mut child = cmd("just", &["simple-dev", platform]);
            child.env("HICKORY_PROJECT_DIR", &project);
            if let Some(file) = &file {
                child.env("HICKORY_OPEN_FILE", file);
            }
            session.spawn(&mut child)?;
            platforms.push(platform);
        }
        session.spawn(&mut cmd(
            root.join("target/simple-window-layout"),
            &[&std::process::id().to_string()],
        ))?;
        loop {
            for (child, platform) in session
                .children
                .iter_mut()
                .skip(first_platform)
                .take(4)
                .zip(&platforms)
            {
                if let Some(status) = child.try_wait()? {
                    bail!(
                        "{platform} comparison session stopped ({status}); stopping the other sessions. Fix its reported error and rerun just simple-dev all."
                    );
                }
            }
            tokio::time::sleep(Duration::from_millis(250)).await;
        }
    }
    // Reserve an OS-assigned browser port before configuring the backend origin.
    // Vite's strictPort fails safely if another process wins the handoff race.
    let browser_port = if platform == "browser" {
        Some(TcpListener::bind("127.0.0.1:0").await?.local_addr()?.port())
    } else {
        None
    };
    let ui_origin = browser_port.map(|port| format!("http://127.0.0.1:{port}"));
    let listener = TcpListener::bind("127.0.0.1:0").await?;
    let api_origin = format!("http://{}", listener.local_addr()?);
    let mut attach = engine::Attach::new(project.clone(), ExecutorChoice::Local);
    attach.callback = Some(api_origin.clone());
    attach.callback_token = engine::window_token();
    attach.key_store_path = hickory_agent::KeyStore::desktop_path();
    attach.python_runtime_path = python.clone();
    let token = attach.callback_token.clone();
    if platform == "apple" {
        eprintln!("[simple-dev apple] Connecting to the workspace engine");
    }
    let connection = engine::connect(attach).await?;
    session.guard = Some(connection.guard());
    let router = engine::client_router(connection, None, token, ui_origin.clone());
    let server =
        tokio::spawn(async move { axum::serve(listener, router.into_make_service()).await });
    println!(
        "Workspace: {}\nBackend: {api_origin}\nStop this launch with Ctrl-C.",
        project.display()
    );
    tokio::select! {
        result = frontend(platform, &root, session, &api_origin, browser_port, file.as_deref(), python.as_deref()) => result,
        result = server => { result??; bail!("Workspace server stopped unexpectedly") },
    }
}

fn web_dependencies_need_install(web: &Path) -> Result<bool> {
    let installed = web.join("node_modules");
    Ok(!installed.join(".bin/esbuild").is_file()
        || !installed.join("vite/bin/vite.js").is_file()
        || std::fs::metadata(web.join("package-lock.json"))?.modified()?
            > std::fs::metadata(&installed)?.modified()?)
}

async fn frontend(
    platform: &str,
    root: &Path,
    session: &mut Session,
    api: &str,
    port: Option<u16>,
    file: Option<&str>,
    python: Option<&Path>,
) -> Result<()> {
    let web = root.join("apps/web");
    if web_dependencies_need_install(&web)? {
        eprintln!("[simple-dev {platform}] Installing locked web dependencies");
        session
            .run(
                cmd(if cfg!(windows) { "npm.cmd" } else { "npm" }, &["ci"])
                    .current_dir(&web),
            )
            .await
            .context("Could not install locked web dependencies for preview resources")?;
    }
    if platform == "apple" {
        eprintln!("[simple-dev apple] Preparing native preview assets");
    }
    session
        .run(&mut cmd(
            "python3",
            &["scripts/prepare-simple-resources.py"],
        ))
        .await?;
    match platform {
        "browser" => {
            let port = port.context("Browser launch requires its reserved port")?;
            let page = browser_page(port, file)?;
            println!("Browser: {page}");
            session
                .run(
                    cmd(
                        "node",
                        &[
                            "node_modules/vite/bin/vite.js",
                            "--config",
                            "vite.simple.config.ts",
                            "--host",
                            "127.0.0.1",
                            "--port",
                            &port.to_string(),
                            "--strictPort",
                            "--open",
                            page.as_str(),
                        ],
                    )
                    .current_dir(web)
                    .env("HICKORY_API_ORIGIN", api),
                )
                .await
        }
        "apple" => apple(root, session, api, file, python).await,
        "android" => android(root, session, api, file).await,
        "ios" => ios(session, api, file).await,
        _ => unreachable!(),
    }
}

// Keep the resource directory hierarchy: math.html loads scripts, styles and fonts relatively.
fn install_apple_resources(binary_dir: &Path, contents: &Path) -> Result<()> {
    let source = binary_dir.join("HickorySimple_HickorySimple.bundle");
    ensure!(
        source.is_dir(),
        "Apple preview resources missing at {}. Rebuild the Swift package.",
        source.display()
    );
    let resources = contents.join("Resources");
    std::fs::create_dir_all(&resources)?;
    let destination = resources.join("HickorySimple_HickorySimple.bundle");
    if destination.exists() {
        std::fs::remove_dir_all(&destination)?;
    }
    let status = std::process::Command::new("/bin/cp")
        .arg("-R")
        .arg(&source)
        .arg(&destination)
        .status()?;
    ensure!(
        status.success(),
        "Could not bundle Apple preview resources from {}",
        source.display()
    );
    Ok(())
}

async fn apple(
    root: &Path,
    session: &mut Session,
    api: &str,
    file: Option<&str>,
    python: Option<&Path>,
) -> Result<()> {
    ensure!(
        cfg!(target_os = "macos"),
        "The Apple frontend requires macOS and Xcode"
    );
    // Capture the UI independently at build time, before any copying or launch.
    let stamp = option_env!("HICKORY_DEV_BUILD_STAMP").map(|_| {
        hickory_cli::serve::dev_checkout_stamp(root).unwrap_or_else(|| "unknown".to_owned())
    });
    let scratch = "target/apple-simple-spm";
    let arguments = ["_apple-simple-swift", "build"];
    eprintln!("[simple-dev apple] Building the macOS app and editor");
    let started = Instant::now();
    session.run(&mut cmd("just", &arguments)).await?;
    eprintln!(
        "[simple-dev apple] Swift build finished in {:.1}s. Assembling the app bundle",
        started.elapsed().as_secs_f64()
    );
    // SwiftPM normally publishes a debug alias after a successful build.
    // Ask SwiftPM for the full path on installations that omit the alias.
    let mut binary_dir = root.join(scratch).join("debug");
    if !binary_dir.join("HickorySimple").is_file()
        || !binary_dir.join("HickorySimple_HickorySimple.bundle").is_dir()
    {
        let reported = session
            .output(cmd("just", &arguments).arg("--show-bin-path"))
            .await?;
        binary_dir = PathBuf::from(reported.trim());
    }
    let port = api.rsplit(':').next().context("Backend port missing")?;
    let bundle = root
        .join("target/simple-apple-launch")
        .join(port)
        .join("Hickory Simple.app");
    let contents = bundle.join("Contents");
    std::fs::create_dir_all(contents.join("MacOS"))?;
    let executable = contents.join("MacOS/HickorySimple");
    std::fs::copy(binary_dir.join("HickorySimple"), &executable)?;
    install_apple_resources(&binary_dir, &contents)?;
    let build_stamp = contents.join("Resources/HickoryDevBuild.txt");
    if let Some(stamp) = stamp {
        std::fs::write(build_stamp, stamp)?;
    } else if build_stamp.exists() {
        std::fs::remove_file(build_stamp)?;
    }
    std::fs::write(
        contents.join("Info.plist"),
        r#"<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleExecutable</key><string>HickorySimple</string>
<key>CFBundleIdentifier</key><string>com.hickorydocs.simple.mac</string>
<key>CFBundleName</key><string>Hickory Simple</string>
<key>CFBundleDisplayName</key><string>Hickory Simple</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleVersion</key><string>1</string>
<key>CFBundleShortVersionString</key><string>0.1.0</string>
<key>LSMinimumSystemVersion</key><string>14.0</string>
<key>LSUIElement</key><false/>
<key>NSHighResolutionCapable</key><true/>
<key>NSPrincipalClass</key><string>NSApplication</string>
<key>NSAppTransportSecurity</key><dict><key>NSAllowsLocalNetworking</key><true/></dict>
</dict></plist>
"#,
    )?;
    eprintln!("[simple-dev apple] Signing the app bundle");
    session
        .run(&mut cmd("codesign", &["--force", "--sign", "-"]).arg(&bundle))
        .await?;
    println!("Opening {}", bundle.display());
    // Execute the bundled binary directly so Session owns the native app's lifetime.
    let mut app = Command::new(&executable);
    // A new window can start its own local workspace host. That host inherits
    // the interpreter so it can attach the same worker as the startup engine.
    app.env("HICKORY_API_ORIGIN", api)
        .env("HICKORY_SIMPLE_WORKSPACE_HOST", std::env::current_exe()?)
        .env("HICKORY_SIMPLE_HOST_PID", std::process::id().to_string());
    if let Some(python) = python {
        app.env("HICKORY_AGENT_PYTHON", python);
    }
    if let Some(file) = file {
        app.env("HICKORY_OPEN_FILE", file);
    }
    session.run(&mut app).await
}
</ui:copy>

Use SDK paths configured by the developer or Android Studio. Refuse ambiguous connected devices and unauthorized targets. If no device is connected, boot the only available AVD or the explicitly named one. Install with -r to retain app data, forward only this launch’s ephemeral port with --no-rebind, and remove that forwarding on exit. A missing build dependency remains a build failure.

Classify iOS targets by their SDK device type so renaming a simulator does not break explicit UDID selection. A misleading display name must not turn an Apple Watch into an eligible iPhone target.

<ui:copy id="simple-3119f25e95-3">
fn sdk() -> Result<PathBuf> {
    let mut candidates: Vec<PathBuf> = ["ANDROID_HOME", "ANDROID_SDK_ROOT"]
        .iter()
        .filter_map(env::var_os)
        .map(PathBuf::from)
        .collect();
    if let Ok(properties) = std::fs::read_to_string("apps/android-simple/local.properties")
        && let Some(path) = properties
            .lines()
            .find_map(|line| line.strip_prefix("sdk.dir="))
    {
        candidates.push(PathBuf::from(
            path.replace("\\:", ":")
                .replace("\\\\", "\\")
                .replace("\\ ", " "),
        ));
    }
    if let Some(home) = env::var_os("HOME").map(PathBuf::from) {
        candidates.push(home.join("Library/Android/sdk"));
        candidates.push(home.join("Android/Sdk"));
    }
    if let Some(local) = env::var_os("LOCALAPPDATA") {
        candidates.push(PathBuf::from(local).join("Android/Sdk"));
    }
    candidates.into_iter().find(|path| path.join("platform-tools").is_dir()).context("Android SDK not found. Set ANDROID_HOME or open apps/android-simple in Android Studio first.")
}
fn tool(sdk: &Path, folder: &str, name: &str) -> PathBuf {
    sdk.join(folder).join(if cfg!(windows) {
        format!("{name}.exe")
    } else {
        name.into()
    })
}
fn adb(adb: &Path, serial: &str, args: &[&str]) -> Command {
    let mut command = cmd(adb, &["-s", serial]);
    command.args(args);
    command
}
fn device_serial(output: &str, requested: Option<&str>) -> Result<Option<String>> {
    let devices: Vec<_> = output
        .lines()
        .filter_map(|line| {
            let mut fields = line.split_whitespace();
            let serial = fields.next()?;
            (fields.next()? == "device").then_some(serial)
        })
        .collect();
    if let Some(serial) = requested {
        ensure!(
            devices.contains(&serial),
            "ANDROID_SERIAL={serial} is not connected and authorized"
        );
        return Ok(Some(serial.to_string()));
    }
    ensure!(
        devices.len() <= 1,
        "Several Android devices are connected. Set ANDROID_SERIAL to select one: {}",
        devices.join(", ")
    );
    Ok(devices.first().map(|value| value.to_string()))
}
async fn android_device(session: &mut Session) -> Result<(PathBuf, String)> {
    let sdk = sdk()?;
    let adb_path = tool(&sdk, "platform-tools", "adb");
    let listing = session.output(&mut cmd(&adb_path, &["devices"])).await?;
    let mut serial = device_serial(&listing, env::var("ANDROID_SERIAL").ok().as_deref())?;
    if serial.is_none() {
        ensure!(
            listing.lines().skip(1).all(|line| line.trim().is_empty()),
            "An Android device is offline or unauthorized. Unlock/authorize it or restart its emulator."
        );
        let emulator = tool(&sdk, "emulator", "emulator");
        let avds = session.output(&mut cmd(&emulator, &["-list-avds"])).await?;
        let avds: Vec<_> = avds
            .lines()
            .filter(|line| !line.trim().is_empty())
            .collect();
        let chosen = match env::var("HICKORY_ANDROID_AVD") {
            Ok(name) => {
                ensure!(avds.contains(&name.as_str()), "Unknown AVD {name}");
                name
            }
            Err(_) => {
                ensure!(
                    avds.len() == 1,
                    "Create an emulator in Android Studio Device Manager, or choose one with HICKORY_ANDROID_AVD. Available: {}",
                    avds.join(", ")
                );
                avds[0].to_string()
            }
        };
        session.spawn(&mut cmd(&emulator, &["-avd", &chosen]))?;
        for _ in 0..120 {
            tokio::time::sleep(Duration::from_secs(1)).await;
            let listing = session.output(&mut cmd(&adb_path, &["devices"])).await?;
            serial = device_serial(&listing, None)?;
            if serial.is_some() {
                break;
            }
        }
    }
    let serial = serial.context("Emulator did not become available within two minutes")?;
    let mut booted = false;
    for _ in 0..120 {
        if session
            .output(&mut adb(
                &adb_path,
                &serial,
                &["shell", "getprop", "sys.boot_completed"],
            ))
            .await?
            .trim()
            == "1"
        {
            booted = true;
            break;
        }
        tokio::time::sleep(Duration::from_secs(1)).await;
    }
    ensure!(
        booted,
        "Android device did not finish booting within two minutes"
    );
    Ok((adb_path, serial))
}

async fn android(root: &Path, session: &mut Session, api: &str, file: Option<&str>) -> Result<()> {
    let (adb_path, serial) = android_device(session).await?;
    session
        .run(&mut cmd(
            "rustc",
            &[
                "--edition=2021",
                "scripts/simple-android-gradle.rs",
                "-o",
                "target/simple-android-gradle",
            ],
        ))
        .await?;
    session
        .run(&mut cmd(
            root.join(if cfg!(windows) {
                "target/simple-android-gradle.exe"
            } else {
                "target/simple-android-gradle"
            }),
            &[":app:assembleDebug"],
        ))
        .await?;
    session
        .run(&mut adb(
            &adb_path,
            &serial,
            &["shell", "am", "force-stop", "com.hickorydocs.simple"],
        ))
        .await?;
    session
        .run(&mut adb(
            &adb_path,
            &serial,
            &[
                "install",
                "-r",
                "apps/android-simple/app/build/outputs/apk/debug/app-debug.apk",
            ],
        ))
        .await?;
    let port = api.rsplit(':').next().context("Backend port missing")?;
    let mapping = format!("tcp:{port}");
    session
        .run(&mut adb(
            &adb_path,
            &serial,
            &["reverse", "--no-rebind", &mapping, &mapping],
        ))
        .await?;
    session
        .undo
        .push(adb(&adb_path, &serial, &["reverse", "--remove", &mapping]));
    session.undo.push(adb(
        &adb_path,
        &serial,
        &["shell", "am", "force-stop", "com.hickorydocs.simple"],
    ));
    let mut app = adb(&adb_path, &serial, &[
        "shell", "am", "start", "-W", "-n", "com.hickorydocs.simple/.MainActivity",
        "--es", "hickory_api_origin", api,
    ]);
    if let Some(file) = file {
        app.args(["--es", "hickory_open_file", &hickory_cli::scaffold::shell_quote(file)]);
    }
    session.run(&mut app).await?;
    println!("Android running on {serial}. Ctrl-C stops this test app and its backend.");
    std::future::pending().await
}
</ui:copy>

For iOS prefer an already booted iPhone/iPad, accept an explicit simulator name or UDID, and refuse an ambiguous booted set. Build and install the same Xcode target as simple-build ios, then supply the backend origin through simctl’s child environment. Only shut down a simulator booted by this invocation.

Resolve the device UI from the Xcode selected by xcrun. Older releases contain Simulator.app; Xcode 27 uses DeviceHub.app under Contents/Applications. Launch the actual bundle path instead of relying on Launch Services registration. Only the legacy Simulator receives its CurrentDeviceUDID argument; SDK install/launch commands remain pinned to the selected UDID in either UI. Refuse missing device UI tools before booting a device.

<ui:copy id="simple-3119f25e95-4">
fn simulator(value: &Value, requested: Option<&str>) -> Result<(String, bool)> {
    let devices: Vec<_> = value["devices"]
        .as_object()
        .context("Missing simulator devices")?
        .values()
        .filter_map(Value::as_array)
        .flatten()
        .filter(|d| {
            let kind = d["deviceTypeIdentifier"]
                .as_str()
                .unwrap_or_else(|| d["name"].as_str().unwrap_or(""));
            d["isAvailable"] == true && (kind.contains("iPhone") || kind.contains("iPad"))
        })
        .collect();
    let selected = if let Some(id) = requested {
        devices
            .iter()
            .find(|d| d["udid"] == id || d["name"] == id)
            .copied()
            .context(
                "HICKORY_IOS_DEVICE must name an available iPhone/iPad simulator or its UDID",
            )?
    } else {
        let booted: Vec<_> = devices
            .iter()
            .filter(|d| d["state"] == "Booted")
            .copied()
            .collect();
        ensure!(
            booted.len() <= 1,
            "Several iOS simulators are booted. Set HICKORY_IOS_DEVICE to a name or UDID."
        );
        booted
            .first()
            .copied()
            .or_else(|| devices.first().copied())
            .context("Install an iOS simulator runtime in Xcode first")?
    };
    Ok((
        selected["udid"]
            .as_str()
            .context("Missing simulator UDID")?
            .into(),
        selected["state"] == "Booted",
    ))
}
fn simulator_application(simctl: &str) -> Result<PathBuf> {
    let developer = Path::new(simctl.trim())
        .ancestors()
        .nth(3)
        .context("Cannot locate the selected Xcode installation")?;
    let contents = developer
        .parent()
        .context("Missing Xcode Contents directory")?;
    [
        developer.join("Applications/Simulator.app"),
        contents.join("Applications/Simulator.app"),
        contents.join("Applications/DeviceHub.app"),
    ]
    .into_iter()
    .find(|path| path.is_dir())
    .with_context(|| {
        format!(
            "No Simulator.app or DeviceHub.app beside {}; complete Xcode's device tools setup",
            developer.display()
        )
    })
}

async fn ios_device(session: &mut Session) -> Result<String> {
    ensure!(
        cfg!(target_os = "macos"),
        "iOS simulator launch requires macOS and Xcode"
    );
    let simctl = session
        .output(&mut cmd("xcrun", &["--find", "simctl"]))
        .await?;
    let application = simulator_application(&simctl)?;
    let list = session
        .output(&mut cmd(
            "xcrun",
            &["simctl", "list", "devices", "available", "--json"],
        ))
        .await?;
    let (device, booted) = simulator(
        &serde_json::from_str(&list)?,
        env::var("HICKORY_IOS_DEVICE").ok().as_deref(),
    )?;
    if !booted {
        session
            .run(&mut cmd("xcrun", &["simctl", "boot", &device]))
            .await?;
        session
            .undo
            .push(cmd("xcrun", &["simctl", "shutdown", &device]));
    }
    session
        .run(&mut cmd("xcrun", &["simctl", "bootstatus", &device, "-b"]))
        .await?;
    let mut show = cmd("open", &["-a"]);
    show.arg(&application);
    if application
        .file_name()
        .is_some_and(|name| name == "Simulator.app")
    {
        show.args(["--args", "-CurrentDeviceUDID", &device]);
    }
    session.run(&mut show).await?;
    Ok(device)
}

async fn ios(session: &mut Session, api: &str, file: Option<&str>) -> Result<()> {
    let device = ios_device(session).await?;
    session
        .run(&mut cmd("just", &["simple-build", "ios"]))
        .await?;
    session.run(&mut cmd("xcrun", &["simctl", "install", &device, "target/apple-simple-derived/Build/Products/Debug-iphonesimulator/HickorySimpleMobile.app"])).await?;
    session.undo.push(cmd(
        "xcrun",
        &[
            "simctl",
            "terminate",
            &device,
            "com.hickorydocs.simple.mobile",
        ],
    ));
    let mut app = cmd("xcrun", &[
        "simctl", "launch", "--terminate-running-process", &device,
        "com.hickorydocs.simple.mobile",
    ]);
    app.env("SIMCTL_CHILD_HICKORY_API_ORIGIN", api);
    if let Ok(room) = env::var("HICKORY_RUST_ROOM") {
        app.env("SIMCTL_CHILD_HICKORY_RUST_ROOM", room);
    }
    if let Some(file) = file {
        app.env("SIMCTL_CHILD_HICKORY_OPEN_FILE", file);
    }
    session.run(&mut app).await?;
    println!("iOS running on {device}. Ctrl-C stops this test app and its backend.");
    std::future::pending().await
}
</ui:copy>

These focused witnesses check default workspace reuse, explicit override refusals, target selection refusals and prove cleanup kills a real owned descendant. They do not simulate an APK install or establish device UI acceptance. Run cargo test -p hickory-cli --example simple_dev to execute this scope.

The startup witness uses a nested filename with spaces, Unicode and query
punctuation. It checks the exact path survives browser URL decoding, and checks
that invalid paths fail before a frontend can request another file.
The dependency witness reproduces an empty installation directory, verifies
that a missing bundler cannot pass the readiness check, and exercises reuse
and invalidation when the lockfile changes.

<ui:copy id="simple-3119f25e95-5">
#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn web_dependencies_require_bundler_and_current_lockfile() {
        let web = tempfile::tempdir().unwrap();
        let installed = web.path().join("node_modules");
        let lock = web.path().join("package-lock.json");
        std::fs::write(&lock, "{}").unwrap();
        assert!(web_dependencies_need_install(web.path()).unwrap());
        std::fs::create_dir(&installed).unwrap();
        assert!(web_dependencies_need_install(web.path()).unwrap());
        std::fs::create_dir_all(installed.join("vite/bin")).unwrap();
        std::fs::write(installed.join("vite/bin/vite.js"), "").unwrap();
        assert!(web_dependencies_need_install(web.path()).unwrap());
        std::fs::create_dir_all(installed.join(".bin")).unwrap();
        std::fs::write(installed.join(".bin/esbuild"), "").unwrap();
        let now = std::time::SystemTime::now();
        std::fs::File::open(&lock)
            .unwrap()
            .set_modified(now - Duration::from_secs(60))
            .unwrap();
        assert!(!web_dependencies_need_install(web.path()).unwrap());
        std::fs::File::open(&lock)
            .unwrap()
            .set_modified(now + Duration::from_secs(60))
            .unwrap();
        assert!(web_dependencies_need_install(web.path()).unwrap());
    }

    #[test]
    #[cfg(target_os = "macos")]
    fn apple_launch_installs_and_refreshes_preview_resources() {
        // Contract: .hickory-source/frontends/contract.md
        let root = tempfile::tempdir().unwrap();
        let build = root.path().join("build");
        let contents = root.path().join("App.app/Contents");
        assert!(install_apple_resources(&build, &contents).is_err());
        let relative = "HickorySimple_HickorySimple.bundle/Contents/Resources/Resources";
        let source = build.join(relative);
        std::fs::create_dir_all(source.join("katex/fonts")).unwrap();
        std::fs::write(source.join("math.html"), "preview").unwrap();
        std::fs::write(source.join("katex/fonts/font.woff2"), "font").unwrap();
        install_apple_resources(&build, &contents).unwrap();
        let installed = contents.join("Resources").join(relative);
        assert_eq!(
            std::fs::read_to_string(installed.join("math.html")).unwrap(),
            "preview"
        );
        assert!(installed.join("katex/fonts/font.woff2").is_file());
        std::fs::remove_file(source.join("katex/fonts/font.woff2")).unwrap();
        std::fs::write(source.join("math.html"), "updated").unwrap();
        install_apple_resources(&build, &contents).unwrap();
        assert_eq!(
            std::fs::read_to_string(installed.join("math.html")).unwrap(),
            "updated"
        );
        assert!(!installed.join("katex/fonts/font.woff2").exists());
    }
    #[test]
    fn initial_file_prefers_the_showcase_workbook_and_respects_explicit_choices() {
        let folder = tempfile::tempdir().unwrap();
        let root = folder.path();
        assert_eq!(initial_file(root, None, true).unwrap(), None);
        std::fs::write(root.join("workbook.md"), "workbook").unwrap();
        std::fs::write(root.join("orders.py"), "pass").unwrap();
        assert_eq!(initial_file(root, None, true).unwrap().as_deref(), Some("workbook.md"));
        assert_eq!(initial_file(root, None, false).unwrap(), None);
        assert_eq!(initial_file(root, Some("orders.py".into()), true).unwrap().as_deref(), Some("orders.py"));
        assert!(initial_file(root, Some("missing.py".into()), true).is_err());
    }
    #[test]
    fn default_project_prepares_once_and_preserves_saved_edits() {
        let root = tempfile::tempdir().unwrap();
        let expected = root.path().join(".dev/simple-ui/code-review");
        assert_eq!(
            project_directory(root.path(), None).unwrap(),
            (expected.clone(), true)
        );
        std::fs::create_dir_all(&expected).unwrap();
        let edited = expected.join("orders.py");
        std::fs::write(&edited, "user edits").unwrap();
        assert_eq!(
            project_directory(root.path(), None).unwrap(),
            (expected.clone(), false)
        );
        assert_eq!(std::fs::read_to_string(&edited).unwrap(), "user edits");
        std::fs::remove_dir_all(&expected).unwrap();
        std::fs::write(&expected, "not a folder").unwrap();
        assert!(project_directory(root.path(), None).is_err());
    }
    #[test]
    fn explicit_project_bypasses_preparation_and_rejects_invalid_paths() {
        let root = tempfile::tempdir().unwrap();
        let custom = root.path().join("custom");
        std::fs::create_dir(&custom).unwrap();
        assert_eq!(
            project_directory(root.path(), Some(custom.clone())).unwrap(),
            (custom.canonicalize().unwrap(), false)
        );
        assert!(!root.path().join(".dev").exists());
        assert!(project_directory(root.path(), Some(root.path().join("missing"))).is_err());
        let file = root.path().join("file");
        std::fs::write(&file, "text").unwrap();
        assert!(project_directory(root.path(), Some(file)).is_err());
    }
    #[test]
    fn requested_file_keeps_the_exact_workspace_identity() {
        let workspace = tempfile::tempdir().unwrap();
        let root = workspace.path();
        let file = "nested/café 'draft' #+%.md";
        std::fs::create_dir(root.join("nested")).unwrap();
        std::fs::write(root.join(file), "requested text").unwrap();
        let request = requested_file(root, Some(file.into())).unwrap();
        assert_eq!(request.as_deref(), Some(file));
        let page = browser_page(4321, request.as_deref()).unwrap();
        assert_eq!(page.path(), "/simple.html");
        let mut query = page.query_pairs();
        let (key, value) = query.next().unwrap();
        assert_eq!(key, "path");
        assert_eq!(value, file);
        assert!(query.next().is_none());
        assert_eq!(requested_file(root, None).unwrap(), None);
        assert_eq!(browser_page(4321, None).unwrap().query(), None);
        for invalid in ["", "nested", "nested//file.md", "./nested/file.md", "../file.md", "/file.md", "missing.md"] {
            assert!(requested_file(root, Some(invalid.into())).is_err(), "{invalid:?}");
        }
        #[cfg(unix)]
        {
            let outside = tempfile::NamedTempFile::new().unwrap();
            std::os::unix::fs::symlink(outside.path(), root.join("outside.md")).unwrap();
            assert!(requested_file(root, Some("outside.md".into())).is_err());
        }
    }
    #[test]
    fn refuses_ambiguous_or_unauthorized_android_targets() {
        let devices = "List of devices attached\na\tdevice\nb\tdevice\nc\tunauthorized\n";
        assert!(device_serial(devices, None).is_err());
        assert_eq!(
            device_serial(devices, Some("b")).unwrap().as_deref(),
            Some("b")
        );
        assert!(device_serial(devices, Some("c")).is_err());
        assert_eq!(
            device_serial("List of devices attached\n", None).unwrap(),
            None
        );
    }
    #[test]
    fn ios_prefers_booted_target_and_honors_explicit_ipad() {
        let root = tempfile::tempdir().unwrap();
        let developer = root.path().join("Custom Xcode.app/Contents/Developer");
        let tool = developer.join("usr/bin/simctl");
        let classic = developer.join("Applications/Simulator.app");
        std::fs::create_dir_all(&classic).unwrap();
        assert_eq!(
            simulator_application(tool.to_str().unwrap()).unwrap(),
            classic
        );
        std::fs::remove_dir(&classic).unwrap();
        let hub = developer
            .parent()
            .unwrap()
            .join("Applications/DeviceHub.app");
        std::fs::create_dir_all(&hub).unwrap();
        assert_eq!(simulator_application(tool.to_str().unwrap()).unwrap(), hub);
        std::fs::remove_dir(&hub).unwrap();
        assert!(simulator_application(tool.to_str().unwrap()).is_err());
        let list = serde_json::json!({"devices":{"runtime":[
            {"name":"iPad Test","udid":"pad","state":"Shutdown","isAvailable":true},
            {"name":"iPhone Test","udid":"phone","state":"Booted","isAvailable":true},
            {"name":"iPhone Missing","udid":"gone","state":"Shutdown","isAvailable":false},
            {"name":"Reload acceptance","udid":"renamed","state":"Shutdown","isAvailable":true,"deviceTypeIdentifier":"com.apple.CoreSimulator.SimDeviceType.iPhone-18-Pro"},
            {"name":"iPhone misleading name","udid":"watch","state":"Shutdown","isAvailable":true,"deviceTypeIdentifier":"com.apple.CoreSimulator.SimDeviceType.Apple-Watch-Series-11"}
        ]}});
        assert_eq!(simulator(&list, None).unwrap(), ("phone".into(), true));
        assert_eq!(
            simulator(&list, Some("iPad Test")).unwrap(),
            ("pad".into(), false)
        );
        assert!(simulator(&list, Some("gone")).is_err());
        assert_eq!(
            simulator(&list, Some("renamed")).unwrap(),
            ("renamed".into(), false)
        );
        assert!(simulator(&list, Some("watch")).is_err());
    }
    #[test]
    fn mobile_reload_pins_target_and_rebuilds_the_native_launcher() {
        for (platform, key, target) in [
            ("android", "ANDROID_SERIAL", "emulator-5582"),
            ("ios", "HICKORY_IOS_DEVICE", "chosen-simulator-udid"),
        ] {
            let command = mobile_reload_command(platform, target);
            let command = command.as_std();
            let args: Vec<_> = command
                .get_args()
                .map(|arg| arg.to_string_lossy().into_owned())
                .collect();
            assert_eq!(
                args,
                [
                    "cargo",
                    "run",
                    "--quiet",
                    "--locked",
                    "-p",
                    "hickory-cli",
                    "--example",
                    "simple_dev",
                    "--",
                    platform,
                    "--session-child"
                ]
            );
            assert!(command.get_envs().any(|(name, value)| name == key && value == Some(std::ffi::OsStr::new(target))));
        }
        // Once selected, another connected device cannot redirect the update.
        assert_eq!(
            device_serial(
                "List of devices attached\na\tdevice\nb\tdevice\n",
                Some("a")
            )
            .unwrap()
            .as_deref(),
            Some("a")
        );
        assert!(device_serial("List of devices attached\nb\tdevice\n", Some("a")).is_err());
    }

    #[cfg(unix)]
    #[tokio::test]
    async fn mobile_reload_keeps_device_host_alive_until_final_shutdown() {
        let mut host = Session::default();
        host.spawn(&mut cmd("sleep", &["300"])).unwrap();
        let mut revision = Session::default();
        revision.spawn(&mut cmd("sleep", &["300"])).unwrap();
        revision.cleanup().await;
        assert!(revision.children[0].try_wait().unwrap().is_some());
        assert!(host.children[0].try_wait().unwrap().is_none());
        host.cleanup().await;
        assert!(host.children[0].try_wait().unwrap().is_some());
    }

    #[cfg(unix)]
    #[tokio::test]
    async fn cancellation_reaps_owned_process_and_its_descendant() {
        let temp = tempfile::tempdir().unwrap();
        let pidfile = temp.path().join("descendant");
        let mut session = Session::default();
        session
            .spawn(cmd("sh", &["-c", "sleep 300 & echo $! > \"$1\"; wait", "test"]).arg(&pidfile))
            .unwrap();
        for _ in 0..100 {
            if pidfile.exists() {
                break;
            }
            tokio::time::sleep(Duration::from_millis(10)).await;
        }
        let pid: i32 = std::fs::read_to_string(pidfile)
            .unwrap()
            .trim()
            .parse()
            .unwrap();
        session.cleanup().await;
        for _ in 0..100 {
            if unsafe { libc::kill(pid, 0) } != 0 {
                return;
            }
            tokio::time::sleep(Duration::from_millis(10)).await;
        }
        panic!("Owned descendant {pid} survived cleanup");
    }
}
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="crates/hickory-cli/examples/simple_dev.rs"><ui:paste select="#simple-3119f25e95-0"/><ui:paste select="#simple-3119f25e95-1"/><ui:paste select="#simple-3119f25e95-2"/><ui:paste select="#simple-3119f25e95-3"/><ui:paste select="#simple-3119f25e95-4"/><ui:paste select="#simple-3119f25e95-5"/></ui:file>

<ui:file path="crates/hickory-cli/examples/simple_dev/reload.rs"><ui:paste select="#simple-mobile-reload"/></ui:file>
</ui:doc>
