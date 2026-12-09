<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hickory-cli/src/agent_command.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-9a29232884e6"></a>
## `crates/hickory-cli/src/agent_command.rs`

<a id="f-9a29232884e6-AgentArgs"></a>
### `AgentArgs`

Agent CLI selection, kept apart from document commands.

<storycode:copy id="f-9a29232884e6-AgentArgs">
//! Agent CLI selection, kept apart from document commands.
use anyhow::Result;
use std::path::PathBuf;
use std::process::ExitCode;
#[derive(clap::Args)]
pub(crate) struct AgentArgs {
    /// The task prompt for the agent.
    prompt: String,
    /// A `.md` document to give the agent as context.
    #[arg(long = "doc")]
    doc: Option<PathBuf>,
    /// Project directory (sessions land in `<dir>/sessions/`; default: cwd).
    #[arg(long = "dir")]
    dir: Option<PathBuf>,
    /// Model id override (default: the provider's default model).
    #[arg(long = "model")]
    model: Option<String>,
    /// Reasoning effort, when supported by the selected provider.
    #[arg(long)]
    effort: Option<String>,
    /// Provider ID such as anthropic, openai, codex-subscription or grok-subscription.
    /// Defaults to HICKORY_LLM_PROVIDER or an available API key.
    #[arg(long = "provider")]
    provider: Option<String>,
    /// Override the Python agent runtime from Agent settings.
    #[arg(long)]
    python: Option<PathBuf>,
    /// Attach a local PNG. Repeat to attach more than one.
    #[arg(long)]
    image: Vec<PathBuf>,
    /// Maximum LLM turns before giving up.
    #[arg(long = "max-turns", default_value_t = 20)]
    max_turns: usize,
    /// Inspect the workspace and return a plan without editing or running commands.
    #[arg(long)]
    plan: bool,
}

</storycode:copy>
<a id="f-9a29232884e6-run"></a>
### `run`

The workspace terminal uses the same command validator and sandbox as the
Agent pane. Its confirmation prompt requires a live human decision, and
planning removes mutation tools before the model can request approval.

<storycode:copy id="f-9a29232884e6-run">
pub(crate) async fn run(args: AgentArgs) -> Result<ExitCode> {
    use base64::Engine;
    use hickory_agent::KeyStore;
    use hickory_cli::serve::{self, agent::{self, DocSelection}};
    let project_dir = match &args.dir {
        Some(dir) => dir.clone(),
        None => std::env::current_dir()?,
    };
    let settings_path = KeyStore::desktop_path();
    let prepared = serve::prepare(serve::ServeOptions {
        target: project_dir.clone(),
        port: 0,
        params: vec![],
        executor: hickory_cli::ExecutorChoice::Sandbox,
        ui_settings_path: settings_path.as_ref().map(|path| path.with_file_name("ui.json")),
        key_store_path: settings_path,
    }).await?;
    let python = match args.python {
        Some(path) => path,
        None => serve::python_agent::runtime(&prepared.state)?,
    };
    // With no --provider, the environment decides: HICKORY_LLM_PROVIDER,
    // else the provider whose key is present. `client_for` then reports an
    // unknown provider or a missing key by name, before anything is executed.
    // A key entered in the desktop app's Settings counts here too: the same
    // file is read, before the environment, so one machine has one answer to
    // "which key".
    let selected = args.provider.or_else(|| {
        std::env::var("HICKORY_LLM_PROVIDER").ok()
            .filter(|provider| matches!(provider.as_str(), "codex-subscription" | "grok-subscription" | "claude-subscription"))
    });
    let selection = DocSelection { provider: selected, model: args.model, effort: args.effort };
    let (llm, _, _) = agent::selected_client(&prepared.state, &selection)
        .map_err(|error| anyhow::anyhow!("{}", error.message()))?;
    anyhow::ensure!(args.image.len() <= 4, "Choose at most four image attachments");
    let mut attachments = Vec::new();
    for path in args.image {
        use std::io::Read;
        let mut bytes = Vec::new();
        std::fs::File::open(&path)?.take(393217).read_to_end(&mut bytes)?;
        anyhow::ensure!(bytes.len() <= 393216, "Image exceeds the attachment limit");
        attachments.push(serde_json::json!({
            "name": path.file_name().and_then(|name| name.to_str()).unwrap_or("capture.png"),
            "media_type":"image/png",
            "data": base64::engine::general_purpose::STANDARD.encode(bytes),
        }));
    }
    let context = serde_json::json!({"folder_open":true,"editors":{"attachments":attachments}}).to_string();
    use hickory_cli::python_agent::{Config, WorkspaceTerminalReview};
    let session = hickory_cli::python_agent::run_with_context(
        Config {
            python,
            root: project_dir,
            doc: args.doc,
            prompt: args.prompt,
            max_turns: args.max_turns,
        },
        llm.as_ref(),
        &mut WorkspaceTerminalReview::new(prepared.state, args.plan),
        context,
    )
    .await?;
    println!("{}", session.display());
    Ok(ExitCode::SUCCESS)
}
</storycode:copy>

### Assemble `crates/hickory-cli/src/agent_command.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hickory-cli/src/agent_command.rs"><storycode:paste select="#f-9a29232884e6-AgentArgs"/><storycode:paste select="#f-9a29232884e6-run"/></storycode:file>

</storycode:doc>
