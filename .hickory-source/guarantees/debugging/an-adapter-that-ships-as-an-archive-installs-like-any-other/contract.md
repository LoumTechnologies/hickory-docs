<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Install a supported debugger archive into its declared prefix

For: Authors debugging generated code while navigating its document source.

Install codelldb from its VSIX or another catalogue archive. The executable must be found in the declared extraction layout.

## What must happen

Catalogue archive installation selects a supported platform asset, extracts into its declared prefix and locates the declared executable. Archive layouts can include an explicit destination directory, including codelldb's extension tree. Executable metadata and bundled runtime layout are retained where supported. Existing user-installed adapters remain discoverable.

## Limits of the evidence

A catalogue entry is not a passed native-platform installation witness. Unsupported platforms fail explicitly.


Earlier wording and all later notes remain in [the preserved original](../../../support/files/docs/guarantees/debugging/an-adapter-that-ships-as-an-archive-installs-like-any-other.md.md). The paragraph ledger records their exact ranges and dispositions.

Requirement decision: Fold the codelldb archive shape into the original archive-install rule instead of keeping a second historical exception.

Implementation review: not verified. Executed checks and human judgment are recorded separately. Source and test changes stale earlier evidence.


## Implementation

<a id="output-2e9d7402a43b"></a>
## `crates/hickory-cli/src/tool_install.rs`

Related contracts: [Install a supported missing debugger and resume the requested launch](../a-missing-debugger-is-a-button/contract.md), [Install a supported debugger archive into its declared prefix](contract.md).

<a id="f-2e9d7402a43b-asset_command"></a>
### `asset_command`

Installing a tool this product drives, inside the sandbox.
Shared by `hick lsp install` and `hick dap install`, because the argument
for confining one is exactly the argument for confining the other.
## Why this is sandboxed rather than merely run
`npm install` executes arbitrary `postinstall` scripts. `uv pip install`
executes arbitrary build backends. So "install a language server for the
user" is, precisely, *download code from the internet and run it on their
machine* — the exact thing [`hickory_executor_sandbox`] exists to confine.
Running the installer unconfined in order to enable an editor feature
would be a strange trade: the document you were sent is sandboxed, and
the tool that reads it is not.
So the installer runs under the same confinement a cell gets, with two
differences that are both stated in the policy rather than assumed:
* The writable directory is the catalogue's own prefix under
`.hick-cache/`, not a cell workdir.
* The network is **granted**, because an install without it is nothing.
## Why it is never automatic
Two of this product's promises are that it never reaches the network
without being asked and never runs code you did not ask it to run.
Auto-installing on first open would break both, silently, as a side
effect of opening a file. So discovery runs first (what is already on the
machine is always preferred), `hick init` *reports* what is missing, and
this only ever happens when a person types the command.
## Why `.hick-cache/`
It is already created and git-ignored by `hick init`, so nothing here
lands in the user's repository. A tool is a build artifact of the
machine, not a fact about the project.

<storycode:copy id="f-2e9d7402a43b-asset_command">
//! Installing a tool this product drives, inside the sandbox.
//!
//! Shared by `hick lsp install` and `hick dap install`, because the argument
//! for confining one is exactly the argument for confining the other.
//!
//! ## Why this is sandboxed rather than merely run
//!
//! `npm install` executes arbitrary `postinstall` scripts. `uv pip install`
//! executes arbitrary build backends. So "install a language server for the
//! user" is, precisely, *download code from the internet and run it on their
//! machine* — the exact thing [`hickory_executor_sandbox`] exists to confine.
//! Running the installer unconfined in order to enable an editor feature
//! would be a strange trade: the document you were sent is sandboxed, and
//! the tool that reads it is not.
//!
//! So the installer runs under the same confinement a cell gets, with two
//! differences that are both stated in the policy rather than assumed:
//!
//! * The writable directory is the catalogue's own prefix under
//!   `.hick-cache/`, not a cell workdir.
//! * The network is **granted**, because an install without it is nothing.
//!
//! ## Why it is never automatic
//!
//! Two of this product's promises are that it never reaches the network
//! without being asked and never runs code you did not ask it to run.
//! Auto-installing on first open would break both, silently, as a side
//! effect of opening a file. So discovery runs first (what is already on the
//! machine is always preferred), `hick init` *reports* what is missing, and
//! this only ever happens when a person types the command.
//!
//! ## Why `.hick-cache/`
//!
//! It is already created and git-ignored by `hick init`, so nothing here
//! lands in the user's repository. A tool is a build artifact of the
//! machine, not a fact about the project.

use std::path::{Path, PathBuf};
use std::process::Command;

use anyhow::{Context, Result, bail};
use hickory_executor_sandbox::policy::{self, Profile, Sandbox};

pub use hick_plugins::{Asset, Installer};

/// The shell that fetches, verifies and unpacks this asset.
///
/// One `&&` chain on purpose: a failed checksum must stop before the
/// archive is opened, and a shell that carried on would unpack bytes
/// nobody vouched for.
fn asset_command(asset: &Asset) -> String {
    // `sha256sum` is coreutils and absent on macOS, where the same job is
    // `shasum -a 256`. Both read the same "<hex>  <path>" line, so only
    // the program name differs.
    let checker = if cfg!(target_os = "macos") {
        "shasum -a 256 -c -"
    } else {
        "sha256sum -c -"
    };
    let dest = if asset.into.is_empty() {
        "{prefix}".to_string()
    } else {
        format!("{{prefix}}/{}", asset.into)
    };
    let unpack = match asset.unpack {
        "unzip" => format!("mkdir -p {dest} && unzip -q {{prefix}}/download.archive -d {dest}"),
        _ => format!("mkdir -p {dest} && tar -xzf {{prefix}}/download.archive -C {dest}"),
    };
    format!(
        "curl -fsSL {url} -o {{prefix}}/download.archive && \
         printf '%s  %s\\n' {sha} {{prefix}}/download.archive | {checker} && \
         {unpack} && rm {{prefix}}/download.archive",
        url = asset.url,
        sha = asset.sha256,
    )
}

</storycode:copy>
<a id="f-2e9d7402a43b-asset_for"></a>
### `asset_for`

The archive for this machine, when the catalogue has one.

<storycode:copy id="f-2e9d7402a43b-asset_for">
/// The archive for this machine, when the catalogue has one.
fn asset_for(installer: &Installer) -> Option<&'static Asset> {
    installer.host_asset()
}

</storycode:copy>
<a id="f-2e9d7402a43b-Catalogue"></a>
### `Catalogue`

A named set of installers with a home of its own.

<storycode:copy id="f-2e9d7402a43b-Catalogue">
/// A named set of installers with a home of its own.
pub struct Catalogue {
    /// `language server` / `debug adapter`, for messages.
    pub what: &'static str,
    /// Where installs land, relative to the project root.
    pub prefix: &'static str,
    /// The command a person types, for the report.
    pub command: &'static str,
    pub installers: &'static [Installer],
}

</storycode:copy>
<a id="f-2e9d7402a43b-InstallPlan"></a>
### `InstallPlan`

<storycode:copy id="f-2e9d7402a43b-InstallPlan">
/// What a person is told about one language.
pub struct InstallPlan {
    pub language: String,
    pub package: String,
    pub tool: String,
    pub reason: String,
    /// None when the tool is present; otherwise why this cannot proceed.
    pub blocked: Option<String>,
}

</storycode:copy>
<a id="f-2e9d7402a43b-plans"></a>
### `plans`

Every language this catalogue can install, with whether the machine can.

<storycode:copy id="f-2e9d7402a43b-plans">
/// Every language this catalogue can install, with whether the machine can.
pub fn plans(catalogue: &Catalogue) -> Vec<InstallPlan> {
    catalogue
        .installers
        .iter()
        .map(|installer| {
            let asset = asset_for(installer);
            // An archive installer needs an unpacker as well as a fetcher,
            // and on a platform the catalogue has no archive for it needs
            // saying so — not a missing-`curl` message about a machine that
            // has curl.
            let blocked = if !installer.assets.is_empty() && asset.is_none() {
                Some(format!(
                    "{} publishes no build for {}-{}",
                    installer.package,
                    std::env::consts::OS,
                    std::env::consts::ARCH
                ))
            } else if which(installer.tool).is_none() {
                Some(format!(
                    "`{}` is not installed, and it is what fetches {}",
                    installer.tool, installer.package
                ))
            } else {
                asset.filter(|a| which(a.unpack).is_none()).map(|a| {
                    format!(
                        "`{}` is not installed, and it is what unpacks {}",
                        a.unpack, installer.package
                    )
                })
            };
            InstallPlan {
                language: installer.language.to_string(),
                package: installer.package.to_string(),
                tool: installer.tool.to_string(),
                reason: installer.reason.to_string(),
                blocked,
            }
        })
        .collect()
}

</storycode:copy>
<a id="f-2e9d7402a43b-install"></a>
### `install`

<storycode:copy id="f-2e9d7402a43b-install">
/// Install one language's tool, confined.
pub fn install(catalogue: &Catalogue, root: &Path, language: &str) -> Result<PathBuf> {
    let Some(installer) = catalogue.installers.iter().find(|i| i.language == language) else {
        let known: Vec<&str> = catalogue.installers.iter().map(|i| i.language).collect();
        bail!(
            "no {what} installer for '{language}'.\nInstallable languages: {}.\n\
             For anything else, install it however that ecosystem normally does — hick finds \
             what is already on the machine, and a tool you installed yourself is always \
             preferred over one installed here.",
            known.join(", "),
            what = catalogue.what,
        );
    };

    if !installer.assets.is_empty() && asset_for(installer).is_none() {
        bail!(
            "{package} publishes no build for {os}-{arch}, so there is nothing to install here.\n\
             Build it yourself or install it however this platform does — hick searches the \
             project and the machine before it looks here, so either works.",
            package = installer.package,
            os = std::env::consts::OS,
            arch = std::env::consts::ARCH,
        );
    }
    if let Some(asset) = asset_for(installer)
        && which(asset.unpack).is_none()
    {
        bail!(
            "`{unpack}` is not installed, and it is what unpacks {package}.\n\
             Install {unpack} and try again, or install {package} yourself — it will be found \
             and used.",
            unpack = asset.unpack,
            package = installer.package,
        );
    }
    if which(installer.tool).is_none() {
        bail!(
            "`{tool}` is not installed, and it is what fetches {package}.\n\
             Install {tool} and try again, or install {package} yourself — hick searches the \
             project and the machine before it looks here, so either works.",
            tool = installer.tool,
            package = installer.package,
        );
    }

    let sandbox = Sandbox::detect();
    if sandbox == Sandbox::None {
        bail!(
            "refusing to install a {what} without a sandbox.\n\
             {}\n\
             An install runs the package's own setup scripts, which is someone else's code \
             on your machine — the one thing this tool will not do unconfined. Installing \
             {package} yourself is always an option; it will be found and used.",
            Sandbox::missing_hint(),
            what = catalogue.what,
            package = installer.package,
        );
    }

    let prefix = root.join(catalogue.prefix);
    std::fs::create_dir_all(&prefix).with_context(|| format!("creating {}", prefix.display()))?;

    let command = match asset_for(installer) {
        Some(asset) if !installer.command.is_empty() => format!("{} && {}", asset_command(asset), installer.command),
        Some(asset) => asset_command(asset),
        None => installer.command.to_string(),
    }
    .replace(
        "{prefix}",
        &crate::scaffold::shell_quote(&prefix.to_string_lossy()),
    );

    // The network is granted here and nowhere else in this tool: an install
    // that cannot fetch is not an install.
    let Some((program, args)) =
        // An installer has no peers to hide from: it runs before any cell,
        // into a prefix of its own.
        // No project tools for an installer: it is fetching one, not using
        // one, and the prefix it writes into is already its workdir.
        policy::wrap(
            sandbox,
            &policy::Confinement {
                workdir: &prefix,
                command: &command,
                allow_network: true,
                profile: Profile::Installer,
                tmpdir: None,
                peers: &[],
                tools: &[],
            },
        )
    else {
        bail!("the sandbox could not be prepared for the install");
    };

    let output = Command::new(&program)
        .args(&args)
        .output()
        .with_context(|| format!("running the confined installer ({program})"))?;
    use std::io::Write;
    let _ = std::io::stdout().write_all(&output.stdout);
    let _ = std::io::stderr().write_all(&output.stderr);
    let status = output.status;
    if !status.success() {
        bail!(
            "installing {package} failed ({status}).\n\
             Installer output:\n{stderr}\n{stdout}\n\
             The installer ran confined to {prefix}. Check the output above for the cause, \
             then retry the install.",
            package = installer.package,
            stderr = String::from_utf8_lossy(&output.stderr).trim(),
            stdout = String::from_utf8_lossy(&output.stdout).trim(),
            prefix = prefix.display(),
        );
    }
    Ok(prefix)
}

</storycode:copy>
<a id="f-2e9d7402a43b-which"></a>
### `which`

<storycode:copy id="f-2e9d7402a43b-which">
/// First match for `name` on `PATH`.
fn which(name: &str) -> Option<PathBuf> {
    let paths = std::env::var_os("PATH")?;
    std::env::split_paths(&paths)
        .flat_map(|dir| {
            [
                dir.join(name),
                dir.join(format!("{name}.exe")),
                dir.join(format!("{name}.cmd")),
            ]
        })
        .find(|candidate| candidate.is_file())
}

</storycode:copy>
<a id="f-2e9d7402a43b-tests"></a>
### `tests`

<storycode:copy id="f-2e9d7402a43b-tests">
#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn an_install_prefix_is_one_shell_word_even_with_spaces_and_punctuation() {
        if Sandbox::detect() == Sandbox::None {
            eprintln!("SKIPPED: no sandbox available");
            return;
        }
        let catalogue = Catalogue {
            what: "test tool",
            prefix: ".hick-cache/test-installer",
            command: "test install",
            installers: &[Installer {
                language: "test",
                tool: "sh",
                package: "test-tool",
                command: "mkdir -p {prefix}/nested && printf installed > {prefix}/nested/receipt.txt",
                assets: &[],
                reason: "offline path quoting regression",
            }],
        };
        let dir = tempfile::Builder::new()
            .prefix("Hickory notes ' $() ; ")
            .tempdir()
            .unwrap();
        let prefix = install(&catalogue, dir.path(), "test").unwrap();
        assert_eq!(
            std::fs::read_to_string(prefix.join("nested/receipt.txt")).unwrap(),
            "installed"
        );
    }

    #[test]
    fn a_failed_installer_returns_its_diagnostics() {
        if Sandbox::detect() == Sandbox::None {
            eprintln!("SKIPPED: no sandbox available");
            return;
        }
        let catalogue = Catalogue {
            what: "test tool",
            prefix: ".hick-cache/test-installer",
            command: "test install",
            installers: &[Installer {
                language: "test",
                tool: "sh",
                package: "test-tool",
                command: "echo installer-stdout; echo installer-cause >&2; exit 2",
                assets: &[],
                reason: "offline failure diagnostics",
            }],
        };
        let dir = tempfile::tempdir().unwrap();
        let error = install(&catalogue, dir.path(), "test")
            .unwrap_err()
            .to_string();
        assert!(error.contains("installer-cause"), "{error}");
        assert!(error.contains("installer-stdout"), "{error}");
        assert!(error.contains("retry the install"), "{error}");
    }

    /// Every catalogue in the product, checked by the same rules.
    fn catalogues() -> Vec<&'static Catalogue> {
        vec![
            &crate::lsp_install::CATALOGUE,
            &crate::dap_install::CATALOGUE,
        ]
    }

    #[test]
    fn every_installer_writes_only_into_its_prefix() {
        // The whole safety property: the command's writes are confined to the
        // directory the sandbox made writable, so every path it names must be
        // under {prefix}. A command that wrote elsewhere would fail
        // confusingly instead of being caught here.
        for catalogue in catalogues() {
            for installer in catalogue.installers {
                // An archive installer's command is built from the asset for
                // this machine, so that is what has to be checked — and it
                // has to be checked for EVERY platform's asset, not only the
                // one this test happens to be running on.
                let commands: Vec<String> = if installer.assets.is_empty() {
                    vec![installer.command.to_string()]
                } else {
                    installer.assets.iter().map(asset_command).collect()
                };
                for command in commands {
                    assert!(
                        command.contains("{prefix}"),
                        "{} installs somewhere unconfined: {command}",
                        installer.language,
                    );
                    assert!(
                        !command.contains(" -g ") && !command.contains("--global"),
                        "{} installs globally, which the sandbox would (rightly) refuse",
                        installer.language
                    );
                }
            }
        }
    }

    #[test]
    fn every_archive_is_pinned_to_bytes_somebody_looked_at() {
        // A URL with no checksum is "download and run whatever is there
        // now", which is the one thing an installer must not be. The
        // checksum is a pin rather than a signature — upstream publishes no
        // signatures — and the honest version of that is: these are the
        // bytes somebody saw, and nothing more is claimed.
        for catalogue in catalogues() {
            for installer in catalogue.installers {
                for asset in installer.assets {
                    assert_eq!(
                        asset.sha256.len(),
                        64,
                        "{} / {}-{}: not a SHA-256",
                        installer.language,
                        asset.os,
                        asset.arch
                    );
                    assert!(
                        asset.sha256.chars().all(|c| c.is_ascii_hexdigit()),
                        "{} / {}-{}: not hex",
                        installer.language,
                        asset.os,
                        asset.arch
                    );
                    assert!(
                        asset.url.starts_with("https://"),
                        "{} fetches over something other than TLS: {}",
                        installer.language,
                        asset.url
                    );
                    assert!(
                        matches!(asset.unpack, "tar" | "unzip"),
                        "{} needs an unpacker nothing checks for: {}",
                        installer.language,
                        asset.unpack
                    );
                }
                // A half-bumped version is the mistake this catches: four
                // URLs that do not agree about which release they are would
                // install one release's binary against another's checksum.
                let versions: std::collections::BTreeSet<&str> = installer
                    .assets
                    .iter()
                    .filter_map(|a| a.url.split("/download/").nth(1))
                    .filter_map(|rest| rest.split('/').next())
                    .collect();
                assert!(
                    versions.len() <= 1,
                    "{} pins assets from more than one release: {versions:?}",
                    installer.language
                );
            }
        }
    }

    #[test]
    fn tools_live_under_the_directory_init_already_ignores() {
        // If this moves, an installed tool starts showing up in `git status`
        // — a build artifact of the machine in the user's history.
        for catalogue in catalogues() {
            assert!(
                catalogue.prefix.starts_with(".hick-cache/"),
                "{} installs outside the ignored cache",
                catalogue.what
            );
        }
    }

    #[test]
    fn an_unknown_language_names_the_ones_that_do_work() {
        let root = std::env::temp_dir();
        for catalogue in catalogues() {
            let error = install(catalogue, &root, "cobol").unwrap_err().to_string();
            assert!(error.contains("no "), "{error}");
            assert!(error.contains("python"), "{error}");
        }
    }

    #[test]
    fn a_plan_names_the_tool_that_is_missing() {
        for catalogue in catalogues() {
            for plan in plans(catalogue) {
                assert!(
                    !plan.reason.is_empty(),
                    "{} has no stated reason",
                    plan.language
                );
                if let Some(blocked) = &plan.blocked {
                    // Either the missing TOOL (the fetcher or the unpacker),
                    // or the PACKAGE — because a catalogue that publishes no
                    // build for this platform is blocked with nothing missing
                    // on the machine at all, and naming a tool there would be
                    // a lie. Found on macos-x86_64, where netcoredbg has no
                    // asset: the old assertion demanded a tool name and got
                    // the package name, correctly.
                    assert!(
                        blocked.contains(&plan.tool) || blocked.contains(&plan.package),
                        "a blocked plan for {} names neither its tool ({}) nor its package \
                         ({}): {blocked}",
                        plan.language,
                        plan.tool,
                        plan.package,
                    );
                }
            }
        }
    }
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/tool_install.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/tool_install.rs"><storycode:paste select="#f-2e9d7402a43b-asset_command"/><storycode:paste select="#f-2e9d7402a43b-asset_for"/><storycode:paste select="#f-2e9d7402a43b-Catalogue"/><storycode:paste select="#f-2e9d7402a43b-InstallPlan"/><storycode:paste select="#f-2e9d7402a43b-plans"/><storycode:paste select="#f-2e9d7402a43b-install"/><storycode:paste select="#f-2e9d7402a43b-which"/><storycode:paste select="#f-2e9d7402a43b-tests"/></storycode:file>

## Implementation review

### Implementation

- [crates/hick-dap/src/discovery.rs](../../../mechanisms/crates/hick-dap/src/discovery.rs.md#output-edc49b1ccd22)
- [crates/hick-plugins/src/dap_discovery.rs](../../../mechanisms/crates/hick-plugins/src/dap_discovery.rs.md#output-72962e7f25e2)
- [crates/hickory-cli/src/dap_install.rs](../../../mechanisms/crates/hickory-cli/src/dap_install.rs.md#output-a1687642fec0)
- [crates/hickory-cli/src/tool_install.rs](contract.md#output-2e9d7402a43b)

### Tests and fixtures

- [crates/hick-dap/tests/live_session_csharp.rs](../../../mechanisms/crates/hick-dap/tests/live_session_csharp.rs.md#output-095fece59d06)

### Evidence status

- Implementation review: not verified. Retention does not renew an implementation review.
- Executed checks: [the run record](../../../evidence/focused-checks.md) lists actual executions.
- Human judgment: stakeholder priorities confirmed; individual requirement acceptance remains unrecorded.
- Dependencies: exact cited-file hashes are in the capture and source entries. Transitive source and environment changes can also stale evidence.

</storycode:doc>
