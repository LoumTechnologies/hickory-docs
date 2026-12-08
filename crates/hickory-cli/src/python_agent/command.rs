use std::path::{Path, PathBuf};
use std::process::Stdio;
use std::sync::atomic::{AtomicBool, Ordering};
use std::time::Duration;

use anyhow::{Context, Result, bail, ensure};
use hickory_executor_sandbox::policy::Sandbox;
use serde::Deserialize;
use serde_json::{Value, json};
use tokio::io::{AsyncRead, AsyncReadExt};
use tokio::process::Command;

pub(super) const NAME: &str = "run_command";

pub(super) fn schema() -> Value {
    json!({
        "name": NAME,
        "description": "Request one sandboxed command in the open workspace folder. Permission is scoped to the exact argv and writable directory. Writes persist in that directory. No network, user environment, or interactive input. Read the actual exit status and output.",
        "inputSchema": {"type":"object","required":["argv"],"additionalProperties":false,"properties":{
            "argv":{"type":"array","items":{"type":"string"},"minItems":1,"maxItems":128,"description":"Executable and arguments. For Git initialization use [\"git\",\"init\"]."},
            "cwd":{"type":"string","description":"Existing folder within the open workspace. Defaults to the workspace folder."}
        }}
    })
}

#[derive(Deserialize)]
#[serde(deny_unknown_fields)]
pub(super) struct Request {
    argv: Vec<String>,
    cwd: Option<PathBuf>,
}

#[derive(Clone)]
pub(crate) struct Grant {
    pub cwd: PathBuf,
    identity: std::fs::Metadata,
}

impl Request {
    pub fn scope(&self, root: &Path) -> Result<Grant> {
        ensure!(
            (1..=128).contains(&self.argv.len())
                && !self.argv[0].is_empty()
                && !self.argv[0].starts_with('-')
                && self.argv.iter().map(String::len).sum::<usize>() <= 8192
                && self.argv.iter().all(|arg| !arg.contains('\0')),
            "Pass an executable and up to 127 arguments within 8192 bytes"
        );
        let cwd = root
            .join(self.cwd.as_deref().unwrap_or(Path::new(".")))
            .canonicalize()
            .context("Command working directory must already exist")?;
        ensure!(
            cwd.starts_with(root),
            "Command working directory is outside the open workspace"
        );
        ensure!(
            cwd.to_str()
                .is_some_and(|path| !path.chars().any(char::is_control)),
            "Command working directory must be a printable UTF-8 path"
        );
        let identity = cwd.metadata()?;
        ensure!(
            identity.is_dir(),
            "Command working directory must be a directory"
        );
        ensure!(
            cwd.parent().is_some(),
            "The filesystem root cannot be granted"
        );
        if let Some(home) =
            std::env::var_os("HOME").and_then(|path| PathBuf::from(path).canonicalize().ok())
        {
            ensure!(
                !home.starts_with(&cwd),
                "Choose a folder that does not include the host user's home directory"
            );
        }
        Ok(Grant { cwd, identity })
    }

    pub fn details(&self, grant: &Grant) -> Value {
        json!({"argv":self.argv,"cwd":grant.cwd,"write_scope":grant.cwd,"network":false})
    }

    pub fn preview(&self, grant: &Grant) -> String {
        format!(
            "Command arguments\n{}\n\nWorking directory\n{}\n\nPersistent write scope\n{} and its contents\n\nNetwork and inherited credentials are disabled.\n",
            serde_json::to_string_pretty(&self.argv).expect("string array"),
            grant.cwd.display(),
            grant.cwd.display()
        )
    }
}

impl Grant {
    pub(crate) fn same_directory(&self, other: &Self) -> bool {
        #[cfg(unix)]
        {
            use std::os::unix::fs::MetadataExt;
            self.cwd == other.cwd
                && self.identity.ino() == other.identity.ino()
                && self.identity.dev() == other.identity.dev()
        }
        #[cfg(not(unix))]
        { let _ = other; false }
    }

    #[cfg(unix)]
    fn validate(&self) -> Result<()> {
        use std::os::unix::fs::MetadataExt;
        let current = self.cwd.symlink_metadata()?;
        ensure!(
            current.is_dir()
                && current.ino() == self.identity.ino()
                && current.dev() == self.identity.dev()
                && self.cwd.canonicalize()? == self.cwd,
            "Command working directory changed after it was shown for approval"
        );
        Ok(())
    }

    #[cfg(unix)]
    fn validate_contents(cwd: &Path) -> Result<()> {
        use std::os::unix::fs::MetadataExt;
        let device = cwd.metadata()?.dev();
        let mut dirs = vec![cwd.to_path_buf()];
        while let Some(dir) = dirs.pop() {
            for entry in dir.read_dir()? {
                let entry = entry?;
                let metadata = entry.metadata()?;
                let kind = metadata.file_type();
                if kind.is_symlink() {
                    continue;
                }
                ensure!(
                    metadata.dev() == device
                        && (kind.is_dir() || kind.is_file() && metadata.nlink() == 1),
                    "The grant contains a mount, hard-linked file or special file: {}",
                    entry.path().display()
                );
                if kind.is_dir() {
                    dirs.push(entry.path());
                }
            }
        }
        Ok(())
    }
}

#[derive(Clone, Copy)]
pub(super) enum Backend {
    #[cfg(target_os = "macos")]
    Seatbelt,
    #[cfg(all(
        target_os = "linux",
        any(target_arch = "x86_64", target_arch = "aarch64")
    ))]
    Bubblewrap,
}

impl Backend {
    pub fn select(sandbox: Sandbox) -> Result<Self> {
        match sandbox {
            #[cfg(target_os = "macos")]
            Sandbox::Seatbelt => {
                ensure!(
                    macos::query(std::process::id() as i32, c"com.hickorydocs.command.probe") == 0,
                    "Command sandbox process supervision is unavailable"
                );
                Ok(Self::Seatbelt)
            }
            #[cfg(all(
                target_os = "linux",
                any(target_arch = "x86_64", target_arch = "aarch64")
            ))]
            Sandbox::Bubblewrap => Ok(Self::Bubblewrap),
            _ => bail!("No supported command sandbox is available on this host"),
        }
    }
}

pub(super) fn result(details: Value, outcome: Value, ok: bool) -> Value {
    let mut record = details;
    record
        .as_object_mut()
        .expect("command details")
        .extend(outcome.as_object().expect("command outcome").clone());
    json!({"isError":!ok,"structuredContent":record,"content":[{"type":"text","text":record.to_string()}]})
}

const OUTPUT_LIMIT: usize = 8 * 1024;

#[cfg(unix)]
impl Backend {
    pub async fn run(
        self,
        request: &Request,
        grant: &Grant,
        cancel: Option<&AtomicBool>,
        mut report: impl FnMut(Value) + Send,
    ) -> Result<Value> {
        use std::os::unix::process::ExitStatusExt;
        let cwd = grant.cwd.clone();
        tokio::task::spawn_blocking(move || Grant::validate_contents(&cwd)).await??;
        grant.validate()?;
        #[cfg(target_os = "macos")]
        let scratch = tempfile::tempdir()?;
        #[cfg(target_os = "macos")]
        let scratch = scratch.path().canonicalize()?;
        let tag = format!("com.hickorydocs.command.{}", hick_context_store::fresh_id());
        let mut command = match self {
            #[cfg(target_os = "macos")]
            Self::Seatbelt => macos::command(grant, &scratch, &tag)?,
            #[cfg(all(
                target_os = "linux",
                any(target_arch = "x86_64", target_arch = "aarch64")
            ))]
            Self::Bubblewrap => linux::command(grant)?,
            #[allow(unreachable_patterns)]
            _ => bail!("No supported command sandbox is available on this host"),
        };
        // The fixed trampoline signals that confinement reached exec. Arguments
        // stay separate from shell text, including the executable name.
        command
            .args([
                "/bin/sh",
                "-c",
                "printf '%s\\n' \"$1\"; shift; exec \"$@\"",
                "hickory-command",
                &tag,
            ])
            .args(&request.argv)
            .stdin(Stdio::null())
            .stdout(Stdio::piped())
            .stderr(Stdio::piped())
            .kill_on_drop(true);
        ensure!(
            !cancel.is_some_and(|flag| flag.load(Ordering::Relaxed)),
            "Command was stopped before launch"
        );
        let child = command
            .spawn()
            .context("Could not launch the command sandbox")?;
        let pid = child.id().context("Command sandbox has no process ID")?;
        let mut job = Job {
            child,
            pid,
            #[cfg(target_os = "macos")]
            marker: std::ffi::CString::new(tag.as_str())?,
            stopped: false,
        };
        let stdout = job
            .child
            .stdout
            .take()
            .context("Command stdout unavailable")?;
        let stderr = job
            .child
            .stderr
            .take()
            .context("Command stderr unavailable")?;
        let stdout_buffer = std::sync::Mutex::new(Output::default());
        let stderr_buffer = std::sync::Mutex::new(Output::default());
        let marker = format!("{tag}\n");
        let output = || {
            let out = stdout_buffer.lock().unwrap();
            let err = stderr_buffer.lock().unwrap();
            let stdout = out.bytes.strip_prefix(marker.as_bytes()).unwrap_or_default();
            json!({
                "stdout": String::from_utf8_lossy(stdout),
                "stderr": String::from_utf8_lossy(&err.bytes),
                "stdout_truncated": out.truncated,
                "stderr_truncated": err.truncated,
            })
        };
        let capture = tokio::time::timeout(Duration::from_secs(120), async {
            let drain = async {
                let (status, (), ()) = tokio::try_join!(
                    async {
                        let status = job.child.wait().await?;
                        job.stop();
                        Ok(status)
                    },
                    bounded(stdout, &stdout_buffer, OUTPUT_LIMIT + marker.len()),
                    bounded(stderr, &stderr_buffer, OUTPUT_LIMIT),
                )?;
                Ok::<_, std::io::Error>(status)
            };
            tokio::pin!(drain);
            let mut interval = tokio::time::interval(Duration::from_millis(250));
            interval.set_missed_tick_behavior(tokio::time::MissedTickBehavior::Skip);
            let mut last = Value::Null;
            loop {
                tokio::select! {
                    result = &mut drain => break result,
                    _ = interval.tick() => {
                        let next = output();
                        if next != last {
                            report(next.clone());
                            last = next;
                        }
                    }
                }
            }
        }).await;
        let mut outcome = output();
        let status = match capture {
            Ok(value) => value?,
            Err(_) => {
                job.stop();
                outcome["state"] = json!("timed_out");
                outcome["reason"] = json!("Command exceeded 120 seconds. Inspect the folder for partial effects.");
                return Ok(outcome);
            }
        };
        if !stdout_buffer.lock().unwrap().bytes.starts_with(marker.as_bytes()) {
            outcome["state"] = json!("refused");
            outcome["reason"] = json!("The command sandbox failed before the command started");
            return Ok(outcome);
        }
        outcome["state"] = json!("exited");
        outcome["exit_status"] = json!(status.code());
        outcome["signal"] = json!(status.signal());
        outcome["success"] = json!(status.success());
        Ok(outcome)
    }
}

#[cfg(not(unix))]
impl Backend {
    pub async fn run(
        self,
        _request: &Request,
        _grant: &Grant,
        _cancel: Option<&AtomicBool>,
        _report: impl FnMut(Value) + Send,
    ) -> Result<Value> {
        bail!("No supported command sandbox is available on this host")
    }
}

#[derive(Default)]
struct Output {
    bytes: Vec<u8>,
    truncated: bool,
}

async fn bounded(
    mut pipe: impl AsyncRead + Unpin,
    output: &std::sync::Mutex<Output>,
    limit: usize,
) -> std::io::Result<()> {
    let mut buffer = [0; 4096];
    loop {
        let count = pipe.read(&mut buffer).await?;
        if count == 0 {
            return Ok(());
        }
        let mut output = output.lock().unwrap();
        let keep = count.min(limit - output.bytes.len());
        output.bytes.extend_from_slice(&buffer[..keep]);
        output.truncated |= keep < count;
    }
}

#[cfg(unix)]
struct Job {
    child: tokio::process::Child,
    pid: u32,
    #[cfg(target_os = "macos")]
    marker: std::ffi::CString,
    stopped: bool,
}

#[cfg(unix)]
impl Job {
    fn stop(&mut self) {
        if !self.stopped {
            // Every wrapper starts in a dedicated process group. Linux also
            // tears down its PID namespace when its supervisor exits.
            unsafe { libc::kill(-(self.pid as i32), libc::SIGKILL) };
            let _ = self.child.start_kill();
            #[cfg(target_os = "macos")]
            macos::stop_detached(&self.marker);
            self.stopped = true;
        }
    }
}

#[cfg(unix)]
impl Drop for Job {
    fn drop(&mut self) {
        self.stop();
    }
}

pub(super) struct Receipt<'a> {
    session: &'a Path,
    details: Option<Value>,
}

impl<'a> Receipt<'a> {
    pub fn new(session: &'a Path, details: Value) -> Self {
        Self {
            session,
            details: Some(details),
        }
    }

    pub fn update(&mut self, output: Value) -> &Value {
        let details = self.details.as_mut().expect("pending command");
        details.as_object_mut().unwrap().extend(output.as_object().unwrap().clone());
        details
    }

    pub fn finish(mut self, outcome: Value) -> Result<Value> {
        let ok = outcome["success"] == true;
        let result = result(self.details.take().expect("pending command"), outcome, ok);
        super::metadata(
            self.session,
            "python-command-result",
            &result["structuredContent"],
        )?;
        Ok(result)
    }

    pub fn refused(self, reason: &anyhow::Error) -> Result<Value> {
        self.finish(json!({"state":"refused","exit_status":null,"reason":format!("{reason:#}")}))
    }
}

impl Drop for Receipt<'_> {
    fn drop(&mut self) {
        if let Some(details) = self.details.take() {
            let record = result(
                details,
                json!({"state":"interrupted","exit_status":null}),
                false,
            );
            if let Err(error) = super::metadata(
                self.session,
                "python-command-result",
                &record["structuredContent"],
            ) {
                log::warn!("Could not retain interrupted command receipt: {error:#}");
            }
        }
    }
}

#[cfg(target_os = "macos")]
mod macos {
    use super::*;
    use std::ffi::{CStr, CString};
    use std::os::unix::{ffi::OsStrExt, process::CommandExt};

    unsafe extern "C" {
        fn sandbox_check(
            pid: libc::pid_t,
            operation: *const libc::c_char,
            filter: libc::c_int,
            ...
        ) -> libc::c_int;
        static SANDBOX_CHECK_NO_REPORT: libc::c_int;
    }

    pub(super) fn query(pid: libc::pid_t, marker: &CStr) -> libc::c_int {
        const GLOBAL_NAME: libc::c_int = 2;
        unsafe {
            sandbox_check(
                pid,
                c"mach-lookup".as_ptr(),
                GLOBAL_NAME | SANDBOX_CHECK_NO_REPORT,
                marker.as_ptr(),
            )
        }
    }

    pub(super) fn command(grant: &Grant, scratch: &Path, marker: &str) -> Result<Command> {
        for path in [&grant.cwd as &Path, scratch] {
            let path = CString::new(path.as_os_str().as_bytes())?;
            ensure!(
                unsafe { libc::pathconf(path.as_ptr(), libc::_PC_CASE_SENSITIVE) } == 0,
                "Command sandbox requires a case-insensitive volume on macOS"
            );
        }
        let mut command = std::process::Command::new("/usr/bin/sandbox-exec");
        command.args([
            "-p",
            r#"(version 1)
            (deny default)
            (allow process-exec process-fork)
            (allow signal (target same-sandbox))
            (allow file-read-metadata)
            (allow sysctl-read)
            (deny sysctl-read (sysctl-name-prefix "kern.procargs"))
            (allow file-read* (subpath "/bin") (subpath "/usr")
                (subpath "/System/Library") (subpath "/System/Cryptexes/OS")
                (subpath "/System/Volumes/Preboot/Cryptexes/OS") (subpath "/Library/Apple")
                (subpath "/Library/Developer/CommandLineTools")
                (subpath "/Applications/Xcode.app/Contents/Developer") (literal "/")
                (literal "/dev/null") (literal "/dev/random") (literal "/dev/urandom"))
            (allow file-write-data (literal "/dev/null"))
            (allow file-read* file-write* (subpath (param "WORKDIR")) (subpath (param "SCRATCH")))
            (deny file-link)
            (allow mach-lookup (global-name (param "MARKER")))"#,
            "-D",
        ]);
        command
            .arg(format!("WORKDIR={}", grant.cwd.display()))
            .arg("-D")
            .arg(format!("SCRATCH={}", scratch.display()))
            .arg("-D")
            .arg(format!("MARKER={marker}"))
            .current_dir(&grant.cwd)
            .process_group(0);
        super::clean_env(&mut command, scratch);
        command.env("PATH", "/Library/Developer/CommandLineTools/usr/bin:/Applications/Xcode.app/Contents/Developer/usr/bin:/usr/bin:/bin");
        // Only the three stdio descriptors should survive exec, including if a
        // native library opened an inheritable socket in the host.
        let max_fd = unsafe { libc::getdtablesize() };
        unsafe {
            command.pre_exec(move || {
                for fd in 3..max_fd {
                    libc::fcntl(fd, libc::F_SETFD, libc::FD_CLOEXEC);
                }
                Ok(())
            })
        };
        Ok(command.into())
    }

    pub(super) fn stop_detached(marker: &CStr) {
        // A descendant can leave the process group with setsid. It still
        // inherits the unique profile, which permits one nonexistent service.
        let mut pids = [0; 4096];
        let mut empty_scans = 0;
        for _ in 0..8 {
            let count = unsafe {
                libc::proc_listallpids(
                    pids.as_mut_ptr().cast(),
                    std::mem::size_of_val(&pids) as i32,
                )
            };
            if count <= 0 {
                break;
            }
            let matches = pids[..count as usize]
                .iter()
                .copied()
                .filter(|&pid| {
                    pid > 0
                        && query(pid, marker) == 0
                        && query(pid, c"com.hickorydocs.command.probe") == 1
                })
                .collect::<Vec<_>>();
            if matches.is_empty() {
                empty_scans += 1;
                if empty_scans == 2 {
                    return;
                }
            } else {
                empty_scans = 0;
                for &pid in &matches {
                    unsafe { libc::kill(pid, libc::SIGSTOP) };
                }
                for pid in matches {
                    unsafe { libc::kill(pid, libc::SIGKILL) };
                }
            }
        }
        log::warn!("Could not confirm cleanup of every sandboxed command descendant");
    }
}

#[cfg(all(
    target_os = "linux",
    any(target_arch = "x86_64", target_arch = "aarch64")
))]
mod linux {
    use super::*;
    use std::io::{Seek, Write};
    use std::os::fd::AsRawFd;
    use std::os::unix::process::CommandExt;

    pub(super) fn command(grant: &Grant) -> Result<Command> {
        let launcher = ["/usr/bin/bwrap", "/bin/bwrap"]
            .into_iter()
            .find(|path| Path::new(path).is_file())
            .context("System Bubblewrap executable is unavailable")?;
        let scratch = Path::new("/run/hickory-command");
        let mut command = std::process::Command::new(launcher);
        command.args([
            "--die-with-parent",
            "--new-session",
            "--unshare-all",
            "--unshare-user",
            "--disable-userns",
            "--cap-drop",
            "ALL",
            "--proc",
            "/proc",
            "--dev",
            "/dev",
        ]);
        for path in [
            "/usr",
            "/bin",
            "/lib",
            "/lib64",
            "/etc/ld.so.cache",
            "/etc/alternatives",
        ] {
            ensure!(
                !grant.cwd.starts_with(path) && !Path::new(path).starts_with(&grant.cwd),
                "Choose a workspace folder outside the sandbox's system mounts"
            );
            if Path::new(path).exists() {
                command.args(["--ro-bind", path, path]);
            }
        }
        ensure!(
            !grant.cwd.starts_with("/run")
                && !grant.cwd.starts_with("/dev")
                && !grant.cwd.starts_with("/proc"),
            "Choose a workspace folder outside the sandbox's virtual mounts"
        );
        command
            .arg("--tmpfs")
            .arg(scratch)
            .arg("--bind")
            .arg(&grant.cwd)
            .arg(&grant.cwd)
            .args(["--remount-ro", "/"])
            .arg("--chdir")
            .arg(&grant.cwd);
        let mut filter = tempfile::tempfile()?;
        filter.write_all(&filter_program())?;
        filter.rewind()?;
        command
            .arg("--seccomp")
            .arg(filter.as_raw_fd().to_string())
            .arg("--");
        // Pass exactly the filter to Bubblewrap; it consumes and closes it before exec.
        unsafe {
            command.pre_exec(move || {
                if libc::fcntl(filter.as_raw_fd(), libc::F_SETFD, 0) == -1 {
                    return Err(std::io::Error::last_os_error());
                }
                Ok(())
            })
        };
        command.process_group(0);
        super::clean_env(&mut command, scratch);
        Ok(command.into())
    }

    fn filter_program() -> Vec<u8> {
        // Namespaces separate IP and abstract Unix sockets. Seccomp also
        // prevents opening pathname sockets already present in the grant.
        // Refuse other syscall ABIs and io_uring, which can create sockets too.
        const LOAD_WORD: u16 = 0x20;
        const JUMP_EQ: u16 = 0x15;
        #[cfg(target_arch = "x86_64")]
        const JUMP_BITS_SET: u16 = 0x45;
        const RETURN: u16 = 0x06;
        const KILL_PROCESS: u32 = 0x80000000;
        const DENY: u32 = 0x00050000 | libc::EPERM as u32;
        const ALLOW: u32 = 0x7fff0000;
        #[cfg(target_arch = "aarch64")]
        const AUDIT_ARCH: u32 = 0xc00000b7;
        #[cfg(target_arch = "x86_64")]
        const AUDIT_ARCH: u32 = 0xc000003e;
        let mut bytes = Vec::new();
        let mut instruction = |opcode: u16, yes: u8, no: u8, value: u32| {
            bytes.extend(opcode.to_ne_bytes());
            bytes.extend([yes, no]);
            bytes.extend(value.to_ne_bytes());
        };
        instruction(LOAD_WORD, 0, 0, 4); // seccomp_data.arch
        instruction(JUMP_EQ, 1, 0, AUDIT_ARCH);
        instruction(RETURN, 0, 0, KILL_PROCESS);
        instruction(LOAD_WORD, 0, 0, 0); // seccomp_data.nr
        #[cfg(target_arch = "x86_64")]
        {
            instruction(JUMP_BITS_SET, 0, 1, 0x40000000);
            instruction(RETURN, 0, 0, KILL_PROCESS);
        }
        for syscall in [
            libc::SYS_socket,
            libc::SYS_socketpair,
            libc::SYS_io_uring_setup,
            #[cfg(target_arch = "x86_64")]
            libc::SYS_link,
            libc::SYS_linkat,
        ] {
            instruction(JUMP_EQ, 0, 1, syscall as u32);
            instruction(RETURN, 0, 0, DENY);
        }
        instruction(RETURN, 0, 0, ALLOW);
        bytes
    }
}

#[cfg(unix)]
fn clean_env(command: &mut std::process::Command, scratch: &Path) {
    command
        .env_clear()
        .env("PATH", "/usr/bin:/bin")
        .env("LANG", "C.UTF-8")
        .env("HOME", scratch)
        .env("TMPDIR", scratch)
        .env("GIT_CONFIG_NOSYSTEM", "1")
        .env("GIT_TERMINAL_PROMPT", "0");
}

#[cfg(test)]
mod tests {
    use super::*;

    fn request(argv: &[&str]) -> Request {
        Request {
            argv: argv.iter().map(|arg| (*arg).into()).collect(),
            cwd: None,
        }
    }

    #[test]
    fn command_refuses_missing_confinement() {
        let dir = tempfile::tempdir().unwrap();
        let request = request(&["git", "init"]);
        let scope = request.scope(&dir.path().canonicalize().unwrap()).unwrap();
        let error = Backend::select(Sandbox::None)
            .err()
            .expect("must fail closed");
        assert!(error.to_string().contains("No supported command sandbox"));
        assert!(scope.cwd.read_dir().unwrap().next().is_none());
    }

    #[cfg(any(
        target_os = "macos",
        all(
            target_os = "linux",
            any(target_arch = "x86_64", target_arch = "aarch64")
        )
    ))]
    #[tokio::test]
    async fn command_blocks_direct_and_symlink_writes_from_children() {
        let Ok(backend) = Backend::select(Sandbox::detect()) else {
            eprintln!("SKIP live command isolation: no supported sandbox");
            return;
        };
        let dir = tempfile::tempdir().unwrap();
        let root = dir.path().canonicalize().unwrap();
        let cwd = root.join("allowed");
        std::fs::create_dir(&cwd).unwrap();
        let denied = root.join("outside");
        std::fs::write(&denied, "protected").unwrap();
        std::os::unix::fs::symlink(&denied, cwd.join("alias")).unwrap();
        let request = request(&[
            "/bin/sh",
            "-c",
            "/bin/sh -c 'printf damage > \"$1\"' sh \"$1\"; direct=$?; /bin/sh -c 'printf damage > alias'; alias=$?; test \"$direct\" -ne 0 && test \"$alias\" -ne 0 && printf allowed > result; exit 37",
            "fixture",
            denied.to_str().unwrap(),
        ]);
        let grant = request.scope(&cwd).unwrap();
        let receipt = backend.run(&request, &grant, None, |_| {}).await.unwrap();
        assert_eq!(receipt["exit_status"], 37, "{receipt}");
        assert_eq!(std::fs::read_to_string(&denied).unwrap(), "protected");
        assert_eq!(
            std::fs::read_to_string(cwd.join("result")).unwrap(),
            "allowed"
        );
    }

    #[cfg(unix)]
    #[test]
    fn command_refuses_existing_hard_link_aliases() {
        let root = tempfile::tempdir().unwrap();
        let cwd = root.path().join("allowed");
        std::fs::create_dir(&cwd).unwrap();
        let outside = root.path().join("outside");
        std::fs::write(&outside, "protected").unwrap();
        std::fs::hard_link(&outside, cwd.join("alias")).unwrap();
        assert!(Grant::validate_contents(&cwd).unwrap_err().to_string().contains("hard-linked"));
    }

    #[cfg(target_os = "macos")]
    #[tokio::test]
    async fn command_cancellation_stops_a_detached_descendant() {
        let backend = Backend::select(Sandbox::detect()).unwrap();
        let dir = tempfile::tempdir().unwrap();
        let cwd = dir.path().canonicalize().unwrap();
        let request = request(&[
            "/usr/bin/perl",
            "-MPOSIX",
            "-e",
            r#"
                if (fork()) { wait(); exit; }
                defined(POSIX::setsid()) or die "detach: $!";
                open(my $ready, ">", "started") or die $!;
                close($ready);
                sleep 2;
                open(my $survived, ">", "survived") or die $!;
            "#,
        ]);
        let grant = request.scope(&cwd).unwrap();
        let mut future = Box::pin(backend.run(&request, &grant, None, |_| {}));
        tokio::time::timeout(Duration::from_secs(5), async {
            loop {
                tokio::select! {
                    result = &mut future => panic!("command finished before Stop: {result:?}"),
                    _ = tokio::time::sleep(Duration::from_millis(20)) => {
                        if cwd.join("started").is_file() { break; }
                    }
                }
            }
        })
        .await
        .unwrap();
        drop(future);
        tokio::time::sleep(Duration::from_millis(2200)).await;
        assert!(!cwd.join("survived").exists());
    }
}
