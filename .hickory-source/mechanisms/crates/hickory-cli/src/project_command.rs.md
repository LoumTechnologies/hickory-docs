<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/project_command.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-3d5623416448"></a>
## `crates/hickory-cli/src/project_command.rs`

Related contracts: [Candidate revision checks never borrow working bytes](../../../../guarantees/literate-projects/candidate-revisions-never-borrow-working-bytes/contract.md).

<a id="f-3d5623416448-ProjectArgs"></a>
### `ProjectArgs`

<storycode:copy id="f-3d5623416448-ProjectArgs">
use crate::project_revision;
use anyhow::{Context, Result, bail};
use clap::{Args, Subcommand};
use hick_lang::{EntryKind, ProjectTree, evaluate_project};
use std::{collections::BTreeMap, path::PathBuf, process::ExitCode};

#[derive(Args)]
pub struct ProjectArgs {
    #[command(subcommand)]
    pub command: ProjectCommand,
}
</storycode:copy>
<a id="f-3d5623416448-ProjectCommand"></a>
### `ProjectCommand`

`install-hook` adds the read-only staged project gate without the broader setup
performed by `hick init`. The verifier reads both sources and outputs from Git's
candidate index; a repaired working file cannot excuse a broken staged version.

`generate` remains a pure inventory operation. `materialize` records the last
published bytes and refuses to replace externally changed products. `capture`
and `edits` retain and expose those changes without assigning ownership.
`new-patch` authors an explicitly chosen concept; `accept` validates an amended,
split, or newly patched arrangement before acknowledging the capture.
`sync` is an explicit post-pull operation: it verifies the complete current disk
against current source and adopts that baseline without writing any product.

<storycode:copy id="f-3d5623416448-ProjectCommand">
#[derive(Subcommand)]
pub enum ProjectCommand {
    /// Read workspace-relative project paths declared by a language manifest.
    Members {
        /// Solution or project manifest path relative to the workspace root.
        manifest: PathBuf,
        #[arg(long, default_value = ".")]
        root: PathBuf,
    },
    /// Export frozen source, highlighting and compiler-backed read-only intelligence.
    Export(crate::project_export::ExportArgs),
    /// Install a blocking, read-only staged project check in Git's hooks directory.
    InstallHook {
        /// Entry relative to the Git root; retained locally so removal cannot bypass the gate.
        #[arg(default_value = "project.md")]
        entry: String,
        #[arg(long, default_value = ".")]
        root: PathBuf,
    },
    /// Write generated files, preserving unincorporated external edits.
    Materialize(OutputInput),
    /// Adopt an already consistent checkout without rewriting source or outputs.
    Sync(OutputInput),
    /// Capture external edits without changing their conceptual source owner.
    Capture {
        #[command(flatten)]
        input: OutputInput,
        /// Include newly created output paths not present in the baseline.
        #[arg(long = "path")]
        paths: Vec<String>,
    },
    /// List pending edits, or display the patch of a selected capture.
    Edits {
        #[command(flatten)]
        input: OutputInput,
        #[arg(long)]
        id: Option<String>,
    },
    /// Acknowledge amended/split source only if it reproduces the whole capture.
    Accept {
        #[command(flatten)]
        input: OutputInput,
        #[arg(long)]
        id: String,
    },
    /// Author a new concept patch; leave it pending until explicit acceptance.
    NewPatch {
        #[command(flatten)]
        input: OutputInput,
        #[arg(long)]
        id: String,
        #[arg(long)]
        document: String,
        #[arg(long)]
        patch_id: String,
        #[arg(long)]
        explanation: String,
    },
    /// Construct the complete source tree in memory and print its inventory.
    Generate(ProjectInput),
    /// Compare complete source inventory without executing or writing files.
    Verify(ProjectInput),
    /// Discover and verify every declared project from the exact staged index.
    VerifyIndex {
        #[arg(long, default_value = ".")]
        root: PathBuf,
        /// Write NUL-separated ordinary Markdown paths not covered by project verification.
        #[arg(long)]
        standalone_list: Option<PathBuf>,
    },
}
</storycode:copy>
<a id="f-3d5623416448-ProjectInput"></a>
### `ProjectInput`

<storycode:copy id="f-3d5623416448-ProjectInput">
#[derive(Args)]
pub struct ProjectInput {
    /// Root-relative entry Markdown, which declares its source closure.
    pub entry: String,
    #[arg(long, default_value = ".")]
    pub root: PathBuf,
    /// Freeze documents and expected outputs from this exact Git revision.
    /// Use :index for the complete stage-zero Git index.
    #[arg(long, conflicts_with = "hg_revision")]
    pub revision: Option<String>,
    #[arg(long, conflicts_with = "revision")]
    pub hg_revision: Option<String>,
}

/// Working-tree synchronization deliberately has no revision flags: captures
/// must refer to the bytes ordinary tools actually edited on disk.
#[derive(Args)]
pub struct OutputInput {
    pub entry: String,
    #[arg(long, default_value = ".")]
    pub root: PathBuf,
}
</storycode:copy>
<a id="f-3d5623416448-run"></a>
### `run`

Keep working-tree capture commands separate from immutable revision verification.
A pending edit describes a real disk baseline, so revision flags cannot silently
change its predecessor. Print capture IDs and paths by default; show a patch only
when the author selects its ID.

<storycode:copy id="f-3d5623416448-run">
pub async fn run(args: ProjectArgs) -> Result<ExitCode> {
    use hick_project_env::pending;
    let command = match args.command {
        ProjectCommand::Export(args) => return crate::project_export::run(args),
        ProjectCommand::Members { root, manifest } => {
            let members = hick_plugins::project_members(&root, &manifest)?;
            println!("{}", serde_json::to_string_pretty(&members)?);
            return Ok(ExitCode::SUCCESS);
        }
        ProjectCommand::InstallHook { root, entry } => {
            let hook = crate::init::install_project_hook(&root, &entry)?;
            println!(
                "Installed staged project verification at {}.",
                hook.display()
            );
            return Ok(ExitCode::SUCCESS);
        }
        ProjectCommand::Materialize(input) => {
            let context =
                hick_project_env::generation::GenerationContext::capture(&input.root, &input.entry)
                    .map_err(anyhow::Error::msg)?;
            let revision = context.plan().revision;
            let paths = context.publish(&revision).map_err(anyhow::Error::msg)?;
            println!(
                "Materialized {} outputs and recorded their baseline.",
                paths.len()
            );
            return Ok(ExitCode::SUCCESS);
        }
        ProjectCommand::Sync(input) => {
            pending::sync(&input.root, &input.entry).map_err(anyhow::Error::msg)?;
            println!("Synchronized the journal with exact current source/output bytes.");
            return Ok(ExitCode::SUCCESS);
        }
        ProjectCommand::Capture { input, paths } => {
            if let Some(capture) =
                pending::capture(&input.root, &input.entry, &paths).map_err(anyhow::Error::msg)?
            {
                println!("Pending {}: {}", capture.id, capture.paths.join(", "));
            } else {
                println!("No external output edits.");
            }
            return Ok(ExitCode::SUCCESS);
        }
        ProjectCommand::Edits { input, id } => {
            let captures =
                pending::status(&input.root, &input.entry).map_err(anyhow::Error::msg)?;
            if let Some(id) = id {
                let capture = captures
                    .iter()
                    .find(|c| c.id == id)
                    .context("unknown pending capture")?;
                println!(
                    "{}",
                    capture
                        .patch
                        .as_deref()
                        .or(capture.patch_error.as_deref())
                        .unwrap_or("No textual patch")
                );
            } else {
                for capture in &captures {
                    println!("{}: {}", capture.id, capture.paths.join(", "));
                }
                if captures.is_empty() {
                    println!("No pending captures.");
                }
            }
            return Ok(ExitCode::SUCCESS);
        }
        ProjectCommand::Accept { input, id } => {
            let root = input.root.canonicalize()?;
            let source = pending::sources(&root, &input.entry).map_err(anyhow::Error::msg)?;
            let parsed = hick_lang::parse(&source[&input.entry])?;
            if parsed.find_tags("project").is_empty() {
                // Legacy standalone documents still use the same complete
                // pipeline; never infer acceptance from one matching file.
                let woven = crate::run_doc(
                    &root.join(&input.entry),
                    &[],
                    crate::RunMode::Weave,
                    crate::ExecutorChoice::Local,
                )
                .await?;
                let mut generated = ProjectTree::default();
                for (path, content) in &woven.result.files {
                    let bytes = match content {
                        hick_exec::node::FileContent::Text(text) => text.as_bytes().to_vec(),
                        hick_exec::node::FileContent::Binary(binary) => binary.to_bytes()?,
                    };
                    generated
                        .insert(path, hick_lang::ProjectEntry::file(bytes))
                        .map_err(anyhow::Error::msg)?;
                }
                pending::accept_evaluated(&root, &input.entry, &id, &source, &generated)
                    .map_err(anyhow::Error::msg)?;
            } else {
                pending::accept(&root, &input.entry, &id).map_err(anyhow::Error::msg)?;
            }
            println!("Capture incorporated; prior observations archived.");
            return Ok(ExitCode::SUCCESS);
        }
        ProjectCommand::NewPatch {
            input,
            id,
            document,
            patch_id,
            explanation,
        } => {
            pending::new_patch(
                &input.root,
                &input.entry,
                &id,
                &document,
                &patch_id,
                &explanation,
            )
            .map_err(anyhow::Error::msg)?;
            println!("Authored {document}; review it, then accept the pending capture.");
            return Ok(ExitCode::SUCCESS);
        }
        other => other,
    };
    let (input, verify) = match command {
        ProjectCommand::VerifyIndex {
            root,
            standalone_list,
        } => {
            crate::project_index::verify(&root, standalone_list.as_deref())?;
            return Ok(ExitCode::SUCCESS);
        }
        ProjectCommand::Generate(a) => (a, false),
        ProjectCommand::Verify(a) => (a, true),
        _ => unreachable!("working-tree synchronization handled above"),
    };
    hick_lang::validate_project_path(&input.entry).map_err(anyhow::Error::msg)?;
    let snapshot = if let Some(revision) = &input.revision {
        Some(project_revision::git(&input.root, revision)?)
    } else if let Some(revision) = &input.hg_revision {
        Some(project_revision::mercurial(&input.root, revision)?)
    } else {
        None
    };
    let read = |path: &str| -> Result<String> {
        if let Some(tree) = &snapshot {
            let entry = tree
                .get(path)
                .with_context(|| format!("candidate revision lacks Markdown source {path}"))?;
            if entry.kind != EntryKind::File {
                bail!("Markdown source is not a regular file: {path}");
            }
            Ok(std::str::from_utf8(&entry.bytes)?.to_owned())
        } else {
            let full = input.root.join(path);
            if !std::fs::symlink_metadata(&full)?.is_file() {
                bail!("Markdown source is not a regular file: {path}");
            }
            Ok(std::fs::read_to_string(full)?)
        }
    };
    let mut sources = BTreeMap::new();
    load_closure(&input.entry, &read, &mut sources)?;
    let evaluated = evaluate_project(&input.entry, &sources, &ProjectTree::default())
        .map_err(anyhow::Error::msg)?;
    if verify {
        let expected = match snapshot {
            Some(tree) => evaluated
                .inventory
                .select(&tree)
                .map_err(anyhow::Error::msg)?,
            None => project_revision::directory(&input.root, Some(&evaluated.inventory))?,
        };
        let differences = evaluated.new.compare(&expected);
        if differences.is_empty() {
            println!(
                "Verified complete project source ({} entries); no execution or materialization.",
                evaluated.new.entries().len()
            );
            return Ok(ExitCode::SUCCESS);
        }
        for difference in differences {
            eprintln!("{:?}: {}", difference.kind, difference.path);
        }
        Ok(ExitCode::from(1))
    } else {
        for (path, entry) in evaluated.new.entries() {
            println!(
                "{:?} {} {} bytes {}",
                entry.kind,
                if entry.executable {
                    "executable"
                } else {
                    "ordinary"
                },
                entry.bytes.len(),
                path
            );
        }
        Ok(ExitCode::SUCCESS)
    }
}
</storycode:copy>
<a id="f-3d5623416448-load_closure"></a>
### `load_closure`

<storycode:copy id="f-3d5623416448-load_closure">
pub(crate) fn load_closure(
    path: &str,
    read: &impl Fn(&str) -> Result<String>,
    sources: &mut BTreeMap<String, String>,
) -> Result<()> {
    *sources =
        hick_lang::load_project_sources(path, &|name| read(name).map_err(|e| format!("{e:#}")))
            .map_err(anyhow::Error::msg)?;
    Ok(())
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/project_command.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/project_command.rs"><storycode:paste select="#f-3d5623416448-ProjectArgs"/><storycode:paste select="#f-3d5623416448-ProjectCommand"/><storycode:paste select="#f-3d5623416448-ProjectInput"/><storycode:paste select="#f-3d5623416448-run"/><storycode:paste select="#f-3d5623416448-load_closure"/></storycode:file>

</storycode:doc>
