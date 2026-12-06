<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/lib.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-ff0c576452e2"></a>
## `crates/hick-plugins/src/lib.rs`

<a id="f-ff0c576452e2-build"></a>
### `build`

Built-in language plugins and their typed contributions. Registry inspection
never installs tools, executes application code, or grants sandbox access.
Hosts initiate execution; providers own ecosystem-specific behavior.

<storycode:copy id="f-ff0c576452e2-build">
//! Built-in language plugins and their typed contributions. Registry inspection
//! never installs tools, executes application code, or grants sandbox access.
//! Hosts initiate execution; providers own ecosystem-specific behavior.
pub mod build;
</storycode:copy>
<a id="f-ff0c576452e2-capabilities"></a>
### `capabilities`

<storycode:copy id="f-ff0c576452e2-capabilities">
pub mod capabilities;
</storycode:copy>
<a id="f-ff0c576452e2-csharp"></a>
### `csharp`

<storycode:copy id="f-ff0c576452e2-csharp">
mod csharp;
pub use csharp::{
    declared_launch_configurations as declared_dotnet_launch_configurations,
    declared_launch_frameworks as declared_dotnet_launch_frameworks,
    declared_launch_platforms as declared_dotnet_launch_platforms,
    declares_executable as declares_dotnet_executable,
};
</storycode:copy>
<a id="f-ff0c576452e2-dap_discovery"></a>
### `dap_discovery`

<storycode:copy id="f-ff0c576452e2-dap_discovery">
pub mod dap_discovery;
</storycode:copy>
<a id="f-ff0c576452e2-debug"></a>
### `debug`

<storycode:copy id="f-ff0c576452e2-debug">
mod debug;
</storycode:copy>
<a id="f-ff0c576452e2-install"></a>
### `install`

<storycode:copy id="f-ff0c576452e2-install">
mod install;
</storycode:copy>
<a id="f-ff0c576452e2-java"></a>
### `java`

<storycode:copy id="f-ff0c576452e2-java">
pub mod java;
</storycode:copy>
<a id="f-ff0c576452e2-java_debug"></a>
### `java_debug`

<storycode:copy id="f-ff0c576452e2-java_debug">
pub mod java_debug;
</storycode:copy>
<a id="f-ff0c576452e2-languages"></a>
### `languages`

<storycode:copy id="f-ff0c576452e2-languages">
mod languages;
pub use languages::{node_test_runner, relative_ecmascript_imports, strip_jsonc};
</storycode:copy>
<a id="f-ff0c576452e2-lsp_discovery"></a>
### `lsp_discovery`

<storycode:copy id="f-ff0c576452e2-lsp_discovery">
pub mod lsp_discovery;
</storycode:copy>
<a id="f-ff0c576452e2-metadata"></a>
### `metadata`

<storycode:copy id="f-ff0c576452e2-metadata">
pub mod metadata;
</storycode:copy>
<a id="f-ff0c576452e2-routing"></a>
### `routing`

<storycode:copy id="f-ff0c576452e2-routing">
pub mod routing;
</storycode:copy>
<a id="f-ff0c576452e2-scaffold"></a>
### `scaffold`

<storycode:copy id="f-ff0c576452e2-scaffold">
pub mod scaffold;
</storycode:copy>
<a id="f-ff0c576452e2-session_writes"></a>
### `session_writes`

<storycode:copy id="f-ff0c576452e2-session_writes">
pub mod session_writes;
</storycode:copy>
<a id="f-ff0c576452e2-testing"></a>
### `testing`

<storycode:copy id="f-ff0c576452e2-testing">
pub mod testing;
pub use languages::php::{composer_package_name, phpunit_project_command};
</storycode:copy>
<a id="f-ff0c576452e2-typed_client"></a>
### `typed_client`

<storycode:copy id="f-ff0c576452e2-typed_client">
pub mod typed_client;
</storycode:copy>
<a id="f-ff0c576452e2-use_declaration"></a>
### `use_declaration`

<storycode:copy id="f-ff0c576452e2-use_declaration">
pub use debug::{DebugCandidate, DebugLaunchKeys, DebugRecipe, PORT_PLACEHOLDER, Transport};
</storycode:copy>
<a id="f-ff0c576452e2-use_declaration-2"></a>
### `use_declaration`

<storycode:copy id="f-ff0c576452e2-use_declaration-2">
pub use install::{Asset, Installer};
</storycode:copy>
<a id="f-ff0c576452e2-use_declaration-3"></a>
### `use_declaration`

<storycode:copy id="f-ff0c576452e2-use_declaration-3">
use std::collections::HashSet;
</storycode:copy>
<a id="f-ff0c576452e2-use_declaration-4"></a>
### `use_declaration`

<storycode:copy id="f-ff0c576452e2-use_declaration-4">
use std::path::{Component, Path};
</storycode:copy>
<a id="f-ff0c576452e2-use_declaration-5"></a>
### `use_declaration`

<storycode:copy id="f-ff0c576452e2-use_declaration-5">
use std::sync::LazyLock;
</storycode:copy>
<a id="f-ff0c576452e2-InterfaceKind"></a>
### `InterfaceKind`

<storycode:copy id="f-ff0c576452e2-InterfaceKind">
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum InterfaceKind {
    SessionWrites,
    Project,
    ProjectMembers,
    ProjectCoverage,
    ProjectPackages,
    ImportOrganizer,
    Syntax,
    DeclarationFiles,
    ScriptRunner,
    Structure,
    Lsp,
    Dap,
    ProcessAttach,
    ProcessProfiling,
    EndpointProfiling,
    RecordingImport,
    Build,
    TestRunner,
    CodeModel,
    Formula,
    Indexer,
    TypedClient,
    Runtime,
    Scaffold,
    ProjectEnvironment,
    EditorEnvironment,
    RuntimeObservation,
    Profiling,
    TestCoverage,
    Coverage,
}
</storycode:copy>
<a id="f-ff0c576452e2-LspCandidate"></a>
### `LspCandidate`

<storycode:copy id="f-ff0c576452e2-LspCandidate">
#[derive(Debug, Clone, Copy)]
pub struct LspCandidate {
    pub bin: &'static str,
    pub args: &'static [&'static str],
}
</storycode:copy>
<a id="f-ff0c576452e2-FormulaBackend"></a>
### `FormulaBackend`

<storycode:copy id="f-ff0c576452e2-FormulaBackend">
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct FormulaBackend {
    pub language: &'static str,
    pub aliases: &'static [&'static str],
    pub file_name: &'static str,
    pub interpreters: &'static [&'static str],
    pub source: &'static str,
}
</storycode:copy>
<a id="f-ff0c576452e2-EnvValue"></a>
### `EnvValue`

<storycode:copy id="f-ff0c576452e2-EnvValue">
#[derive(Debug, Clone, Copy)]
pub enum EnvValue {
    Literal(&'static str),
    /// Relative to a host-selected state directory, never a permission grant.
    StatePath(&'static str),
}
</storycode:copy>
<a id="f-ff0c576452e2-Environment"></a>
### `Environment`

<storycode:copy id="f-ff0c576452e2-Environment">
#[derive(Debug, Clone, Copy)]
pub struct Environment {
    pub name: &'static str,
    pub value: EnvValue,
}
</storycode:copy>
<a id="f-ff0c576452e2-Interface"></a>
### `Interface`

<storycode:copy id="f-ff0c576452e2-Interface">
/// A package declaration in the supplied manifest. Versions and conditions
/// are authored text and can contain ecosystem-specific expressions.
#[derive(Debug, serde::Serialize)]
pub struct ProjectPackage {
    pub name: String,
    pub requirement: Option<String>,
    pub conditions: Vec<String>,
}

/// A dependency recorded for one resolved package in one restore target.
#[derive(Debug, serde::Serialize)]
pub struct ResolvedPackageDependency {
    pub name: String,
    pub requirement: Option<String>,
    pub version: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub source: Option<String>,
}

#[derive(Debug, serde::Serialize)]
pub struct ResolvedPackage {
    /// Whether this package is a dependency of the project itself in this restore target.
    /// Providers without root-edge evidence omit the classification.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub direct: Option<bool>,
    pub name: String,
    pub version: String,
    pub target: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub source: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub dependencies: Option<Vec<ResolvedPackageDependency>>,
}

#[derive(Debug, serde::Serialize)]
#[serde(tag = "state", rename_all = "snake_case")]
pub enum PackageRestoreReading {
    Available { source: String, packages: Vec<ResolvedPackage> },
    Missing,
    Unavailable { reason: String },
}

#[derive(Debug, serde::Serialize)]
pub struct ProjectPackageInventory {
    pub packages: Vec<ProjectPackage>,
    pub restore: Option<PackageRestoreReading>,
    pub manifest_hash: String,
    pub can_restore: bool,
    pub can_resolve: bool,
    pub can_check_updates: bool,
    pub can_read_updates: bool,
    pub can_edit: bool,
    pub shared_versions: Option<String>,
}

#[derive(Debug, serde::Deserialize)]
#[serde(tag = "kind", rename_all = "snake_case", deny_unknown_fields)]
pub enum PackageEdit {
    Set { name: String, version: String },
    Remove { name: String },
}

pub type PackageRestoreReader =
    fn(&Path, &Path, &str) -> anyhow::Result<Option<(std::path::PathBuf, Vec<ResolvedPackage>)>>;

/// A provider's argv and child-only environment for a guarded manifest action.
#[derive(PartialEq, Eq)]
pub struct ManifestCommand {
    pub cwd: std::path::PathBuf,
    pub argv: Vec<String>,
    pub env: Vec<(String, String)>,
    pub input: Option<ManifestCommandInput>,
}

/// A provider-owned input materialized outside the workspace for one terminal command.
#[derive(PartialEq, Eq)]
pub struct ManifestCommandInput {
    pub flag: &'static str,
    pub filename: &'static str,
    pub contents: &'static str,
}

impl From<(std::path::PathBuf, Vec<String>)> for ManifestCommand {
    fn from((cwd, argv): (std::path::PathBuf, Vec<String>)) -> Self {
        Self { cwd, argv, env: Vec::new(), input: None }
    }
}

pub type PackageRestoreCommand = fn(&Path, &Path, &str) -> anyhow::Result<Option<ManifestCommand>>;

#[derive(Debug, serde::Serialize)]
pub struct PackageUpdate {
    pub name: String,
    pub resolved: String,
    pub latest: String,
    pub target: String,
    /// Compare declarations using the ecosystem's package identity rules.
    pub case_sensitive_name: bool,
    /// A resolved dependency without a direct edit target in this report scope.
    #[serde(skip)]
    pub transitive: bool,
    /// The engine sets this after matching an editable declaration in the saved manifest.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub review_name: Option<String>,
    #[serde(skip_serializing_if = "Option::is_none")]
    pub review_manifest: Option<PackageReviewManifest>,
}

#[derive(Clone, Debug, PartialEq, Eq, serde::Serialize)]
pub struct PackageReviewManifest {
    pub path: String,
    pub manifest_hash: String,
}

pub type PackageUpdateParser = fn(&Path, &Path, &[u8]) -> anyhow::Result<Vec<PackageUpdate>>;

#[derive(Clone, Copy, Debug)]
pub struct PackageUpdateReportProvider {
    pub command: PackageRestoreCommand,
    pub parse: PackageUpdateParser,
    /// Some managers use a separate exit code for reports containing updates.
    pub updates_exit_code: Option<i32>,
    /// Use the status stream for package managers that print reports there.
    pub report_on_stderr: bool,
    /// Canonical key for case-insensitive package identities.
    pub fold_name: Option<fn(&str) -> String>,
    /// Interpret declaration metadata when conditions represent ecosystem-specific scopes.
    pub can_review: Option<fn(&PackageUpdate, &ProjectPackage) -> bool>,
    pub can_review_shared: Option<fn(&str, &str) -> bool>,
}
pub type PackageEditPlanner = fn(&Path, &Path, &str, &PackageEdit) -> anyhow::Result<String>;

#[derive(Debug)]
pub enum Interface {
    SessionWrites {
        aliases: &'static [&'static str],
        extract: fn(&str) -> Vec<session_writes::WriteOp>,
    },
    EditorEnvironment {
        kinds: &'static [&'static str],
        settings: fn(Option<&str>, &Path) -> serde_json::Value,
        root: fn(&Path, &Path) -> std::path::PathBuf,
    },
    Project {
        markers: &'static [&'static str],
    },
    ProjectMembers {
        extensions: &'static [&'static str],
        matches_name: fn(&str) -> bool,
        read: MembershipReader,
        build: Option<ProjectMembershipBuild>,
        edit: Option<ProjectMembershipEditor>,
    },
    ProjectCoverage {
        language: fn(&Path, Option<&str>) -> Option<&'static str>,
        scope: ProjectCoverageScope,
        requires_test: bool,
    },
    ProjectPackages {
        extensions: &'static [&'static str],
        file_names: &'static [&'static str],
        read: fn(&Path, &str) -> anyhow::Result<Vec<ProjectPackage>>,
        read_restore: fn(&Path) -> Option<PackageRestoreReader>,
        restore_command: PackageRestoreCommand,
        resolve_command: Option<PackageRestoreCommand>,
        check_updates: Option<PackageRestoreCommand>,
        update_report: Option<PackageUpdateReportProvider>,
        shared_versions: Option<fn(&Path, &Path) -> Option<std::path::PathBuf>>,
        edit: fn(&Path) -> Option<PackageEditPlanner>,
    },
    /// A scratch command that reads input.txt and prints JSON LSP text edits.
    ImportOrganizer {
        unused_diagnostic: Option<&'static str>,
        files: &'static [(&'static str, &'static str)],
        argv: &'static [&'static str],
    },
    Syntax {
        file_names: &'static [(&'static str, &'static str, routing::Highlight)],
        extensions: &'static [(&'static str, &'static str, routing::Highlight)],
    },
    /// File formats that contain declarations but no executable locations.
    DeclarationFiles { extensions: &'static [&'static str] },
    /// A directly executable file format with a Run command and no DAP launch.
    ScriptRunner {
        extensions: &'static [&'static str],
        command: fn(&Path) -> Vec<String>,
    },
    Structure {
        languages: &'static [&'static str],
        language: fn(&str) -> &'static str,
        grammar: fn(&str) -> Option<tree_sitter::Language>,
    },
    Lsp {
        candidates: &'static [LspCandidate],
        project_dirs: &'static [&'static str],
        installer: Option<&'static Installer>,
    },
    ProcessAttach {
        adapter: &'static str,
        pid_argument: &'static str,
        discover: Option<ProcessDiscovery>,
    },
    EndpointProfiling {
        label: &'static str,
        profiles: &'static [EndpointProfiler],
    },
    ProcessProfiling {
        label: &'static str,
        discover: Option<ProcessDiscovery>,
        profiles: &'static [ProcessProfiler],
    },
    Dap {
        candidates: &'static [DebugCandidate],
        project_dirs: &'static [&'static str],
        installer: Option<&'static Installer>,
    },
    Build {
        recipe: build::Build,
    },
    TestRunner {
        plan: testing::Planner,
        debug: Option<testing::DebugPlanner>,
        detect: Option<testing::candidates::Detector>,
        scope: testing::Scope,
    },
    CodeModel {
        bin: &'static str,
    },
    Formula(FormulaBackend),
    Indexer {
        bin: &'static str,
        args: &'static [&'static str],
        output_flag: &'static str,
        installer: Option<&'static Installer>,
    },
    TypedClient {
        languages: &'static [&'static str],
        target: typed_client::emit::Target,
    },
    Runtime {
        environment: &'static [Environment],
    },
    Scaffold {
        catalog: fn() -> anyhow::Result<scaffold::Catalog>,
    },
    ProjectEnvironment {
        provider: fn() -> Box<dyn hick_project_env::Provider>,
    },
    RuntimeObservation {
        provider: &'static str,
        script: &'static str,
    },
    ProjectProfiling(&'static [ProjectProfiler]),
    RecordingImport(&'static [RecordingImporter]),
    TestCoverage(CoverageProvider),
    Profiling {
        provider: &'static str,
        script: &'static str,
    },
}
</storycode:copy>
<a id="f-ff0c576452e2-impl-Interface"></a>
### `impl-Interface`

<storycode:copy id="f-ff0c576452e2-impl-Interface">
impl Interface {
    /// An ecosystem may share tooling while offering fewer features for an alias.
    pub fn supports(&self, language: &str) -> bool {
        match self {
            Self::TypedClient { languages, .. } | Self::Structure { languages, .. } => {
                languages.contains(&language)
            }
            _ => true,
        }
    }
    pub fn kind(&self) -> InterfaceKind {
        match self {
            Self::SessionWrites { .. } => InterfaceKind::SessionWrites,
            Self::Project { .. } => InterfaceKind::Project,
            Self::ProjectMembers { .. } => InterfaceKind::ProjectMembers,
            Self::ProjectCoverage { .. } => InterfaceKind::ProjectCoverage,
            Self::ProjectPackages { .. } => InterfaceKind::ProjectPackages,
            Self::ImportOrganizer { .. } => InterfaceKind::ImportOrganizer,
            Self::Syntax { .. } => InterfaceKind::Syntax,
            Self::DeclarationFiles { .. } => InterfaceKind::DeclarationFiles,
            Self::ScriptRunner { .. } => InterfaceKind::ScriptRunner,
            Self::Structure { .. } => InterfaceKind::Structure,
            Self::Lsp { .. } => InterfaceKind::Lsp,
            Self::Dap { .. } => InterfaceKind::Dap,
            Self::ProcessAttach { .. } => InterfaceKind::ProcessAttach,
            Self::ProcessProfiling { .. } => InterfaceKind::ProcessProfiling,
            Self::EndpointProfiling { .. } => InterfaceKind::EndpointProfiling,
            Self::RecordingImport(_) => InterfaceKind::RecordingImport,
            Self::Build { .. } => InterfaceKind::Build,
            Self::TestRunner { .. } => InterfaceKind::TestRunner,
            Self::CodeModel { .. } => InterfaceKind::CodeModel,
            Self::Formula(_) => InterfaceKind::Formula,
            Self::Indexer { .. } => InterfaceKind::Indexer,
            Self::TypedClient { .. } => InterfaceKind::TypedClient,
            Self::Runtime { .. } => InterfaceKind::Runtime,
            Self::Scaffold { .. } => InterfaceKind::Scaffold,
            Self::ProjectEnvironment { .. } => InterfaceKind::ProjectEnvironment,
            Self::EditorEnvironment { .. } => InterfaceKind::EditorEnvironment,
            Self::RuntimeObservation { .. } => InterfaceKind::RuntimeObservation,
            Self::Profiling { .. } | Self::ProjectProfiling(_) => InterfaceKind::Profiling,
            Self::TestCoverage(_) => InterfaceKind::TestCoverage,
        }
    }
    pub fn project_dirs(&self) -> &'static [&'static str] {
        match self {
            Self::Lsp { project_dirs, .. } | Self::Dap { project_dirs, .. } => project_dirs,
            _ => &[],
        }
    }
    pub fn installer(&self) -> Option<&'static Installer> {
        match self {
            Self::Lsp { installer, .. }
            | Self::Dap { installer, .. }
            | Self::Indexer { installer, .. } => *installer,
            _ => None,
        }
    }
}
</storycode:copy>
<a id="f-ff0c576452e2-Plugin"></a>
### `Plugin`

<storycode:copy id="f-ff0c576452e2-Plugin">
#[derive(Debug)]
pub struct Plugin {
    pub id: &'static str,
    pub languages: &'static [&'static str],
    pub interfaces: &'static [Interface],
}
</storycode:copy>
<a id="f-ff0c576452e2-Registry"></a>
### `Registry`

Immutable ownership registry. Registration order never resolves conflicts.

<storycode:copy id="f-ff0c576452e2-Registry">
/// Immutable ownership registry. Registration order never resolves conflicts.
pub struct Registry {
    plugins: &'static [&'static Plugin],
}
</storycode:copy>
<a id="f-ff0c576452e2-impl-Registry"></a>
### `impl-Registry`

<storycode:copy id="f-ff0c576452e2-impl-Registry">
impl Registry {
    pub fn new(plugins: &'static [&'static Plugin]) -> Result<Self, String> {
        let mut ids = HashSet::new();
        let mut owners = HashSet::new();
        let mut environment_names = HashSet::new();
        let mut extensions = HashSet::new();
        let mut file_names_seen = HashSet::new();
        let mut formula_aliases = HashSet::new();
        let mut session_aliases = HashSet::new();
        let mut profiler_manifests = HashSet::new();
        for plugin in plugins {
            if plugin.id.is_empty()
                || !plugin
                    .id
                    .bytes()
                    .all(|b| b.is_ascii_lowercase() || b.is_ascii_digit() || b == b'-' || b == b'_')
                || !ids.insert(plugin.id)
            {
                return Err(format!("invalid or duplicate plugin id: {}", plugin.id));
            }
            let mut kinds = HashSet::new();
            for interface in plugin.interfaces {
                if !kinds.insert(interface.kind()) {
                    return Err(format!("duplicate interface in {}", plugin.id));
                }
                for language in plugin
                    .languages
                    .iter()
                    .filter(|language| interface.supports(language))
                {
                    if language.is_empty() || !owners.insert((*language, interface.kind())) {
                        return Err(format!("duplicate or empty language/interface: {language}"));
                    }
                }
                match interface {
                    Interface::Syntax {
                        extensions: routes,
                        file_names,
                    } => {
                        for (extension, language, _) in *routes {
                            if extension.is_empty()
                                || !extension
                                    .bytes()
                                    .all(|c| c.is_ascii_lowercase() || c.is_ascii_digit())
                                || !plugin.languages.contains(language)
                                || !extensions.insert(*extension)
                            {
                                return Err(format!(
                                    "invalid or duplicate extension in {}: {extension}",
                                    plugin.id
                                ));
                            }
                        }
                        for (name, language, _) in *file_names {
                            if name.is_empty()
                                || name.contains('/')
                                || name.contains('\\')
                                || !plugin.languages.contains(language)
                                || !file_names_seen.insert(name.to_ascii_lowercase())
                            {
                                return Err(format!(
                                    "invalid or duplicate file name in {}: {name}",
                                    plugin.id
                                ));
                            }
                        }
                    }
                    Interface::SessionWrites { aliases, .. } => {
                        if aliases
                            .iter()
                            .any(|alias| alias.is_empty() || !session_aliases.insert(*alias))
                        {
                            return Err(format!("conflicting session language in {}", plugin.id));
                        }
                    }
                    Interface::Formula(backend) => {
                        if !valid_relative_path(backend.file_name)
                            || !plugin.languages.contains(&backend.language)
                            || backend
                                .aliases
                                .iter()
                                .any(|alias| !formula_aliases.insert(*alias))
                        {
                            return Err(format!(
                                "invalid or conflicting formula backend in {}",
                                plugin.id
                            ));
                        }
                    }
                    Interface::ProjectProfiling(recipes) => {
                        if recipes.is_empty() || recipes.iter().any(|recipe| !profiler_manifests.insert((recipe.manifest, recipe.label))) {
                            return Err(format!("missing or conflicting profiling selector in {}", plugin.id));
                        }
                    }
                    Interface::Project { markers } => {
                        if markers.iter().any(|marker| {
                            !valid_relative_path(marker.strip_prefix('*').unwrap_or(marker))
                        }) {
                            return Err(format!("invalid project marker in {}", plugin.id));
                        }
                    }
                    Interface::TypedClient { languages, .. }
                    | Interface::Structure { languages, .. } => {
                        if languages.is_empty()
                            || languages
                                .iter()
                                .any(|language| !plugin.languages.contains(language))
                        {
                            return Err(format!(
                                "interface language is outside plugin {}",
                                plugin.id
                            ));
                        }
                    }
                    _ => {}
                }
                for path in interface.project_dirs() {
                    if !valid_relative_path(path) {
                        return Err(format!("tool search path must stay relative: {path}"));
                    }
                }
                if let Some(installer) = interface.installer()
                    && !plugins.iter().any(|owner| {
                        owner.languages.contains(&installer.language)
                            && owner
                                .interfaces
                                .iter()
                                .filter_map(Interface::installer)
                                .any(|i| std::ptr::eq(i, installer))
                    })
                {
                    return Err(format!(
                        "installer language is outside plugin {}",
                        plugin.id
                    ));
                }
                if let Interface::Runtime { environment } = interface {
                    for setting in *environment {
                        if !valid_env_name(setting.name)
                            || !environment_names.insert(setting.name.to_ascii_uppercase())
                        {
                            return Err(format!(
                                "invalid or conflicting environment variable: {}",
                                setting.name
                            ));
                        }
                        if let EnvValue::StatePath(path) = setting.value
                            && !valid_relative_path(path)
                        {
                            return Err(format!("runtime state path must stay relative: {path}"));
                        }
                    }
                }
            }
        }
        Ok(Self { plugins })
    }
    /// Exact basenames take precedence over extension routing.
    pub fn language_id(&self, path: &str) -> Option<&'static str> {
        let name = path.rsplit(['/', '\\']).next()?.to_ascii_lowercase();
        let extension = name.rsplit('.').next()?;
        let routes = || self.plugins().flat_map(|p| p.interfaces);
        routes()
            .find_map(|i| match i {
                Interface::Syntax { file_names, .. } => file_names
                    .iter()
                    .find(|(candidate, _, _)| candidate.eq_ignore_ascii_case(&name))
                    .map(|(_, language, _)| *language),
                _ => None,
            })
            .or_else(|| {
                routes().find_map(|i| match i {
                    Interface::Syntax { extensions, .. } => extensions
                        .iter()
                        .find(|(candidate, _, _)| *candidate == extension)
                        .map(|(_, language, _)| *language),
                    _ => None,
                })
            })
    }

    pub fn plugins(&self) -> impl Iterator<Item = &'static Plugin> + '_ {
        self.plugins.iter().copied()
    }
    pub fn interface(&self, language: &str, kind: InterfaceKind) -> Option<&'static Interface> {
        self.plugins()
            .filter(|p| p.languages.contains(&language))
            .flat_map(|p| p.interfaces)
            .find(|i| i.kind() == kind && i.supports(language))
    }
    pub fn languages(&self, kind: InterfaceKind) -> impl Iterator<Item = &'static str> + '_ {
        self.plugins().flat_map(move |p| {
            p.languages.iter().copied().filter(move |language| {
                p.interfaces
                    .iter()
                    .any(|i| i.kind() == kind && i.supports(language))
            })
        })
    }
    pub fn project_dirs(&self, kind: InterfaceKind) -> impl Iterator<Item = &'static str> + '_ {
        self.plugins()
            .flat_map(|p| p.interfaces)
            .filter(move |i| i.kind() == kind)
            .flat_map(Interface::project_dirs)
            .copied()
    }
    pub fn installers(&self, kind: InterfaceKind) -> impl Iterator<Item = &'static Installer> + '_ {
        let mut seen = HashSet::new();
        self.plugins()
            .flat_map(|p| p.interfaces)
            .filter(move |i| i.kind() == kind)
            .filter_map(Interface::installer)
            .filter(move |i| seen.insert(i.language))
    }
    pub fn environment_registry(&self) -> hick_project_env::Registry {
        hick_project_env::Registry::new(
            self.plugins()
                .flat_map(|p| p.interfaces)
                .filter_map(|i| match i {
                    Interface::ProjectEnvironment { provider } => Some(provider()),
                    _ => None,
                })
                .collect(),
        )
    }
    /// Defaults for confined cells; constructing values grants no permissions.
    pub fn runtime_environment(&self, state_root: &Path) -> Vec<(&'static str, String)> {
        self.plugins()
            .flat_map(|plugin| {
                plugin.interfaces.iter().flat_map(move |interface| {
                    let settings = match interface {
                        Interface::Runtime { environment } => *environment,
                        _ => &[],
                    };
                    settings.iter().map(move |setting| {
                        let value = match setting.value {
                            EnvValue::Literal(value) => value.to_string(),
                            EnvValue::StatePath(path) => state_root
                                .join(plugin.id)
                                .join(path)
                                .to_string_lossy()
                                .into_owned(),
                        };
                        (setting.name, value)
                    })
                })
            })
            .collect()
    }
}
</storycode:copy>
<a id="f-ff0c576452e2-valid_relative_path"></a>
### `valid_relative_path`

<storycode:copy id="f-ff0c576452e2-valid_relative_path">
fn valid_relative_path(path: &str) -> bool {
    !path.is_empty()
        && !path.contains('\\')
        && !path.contains(':')
        && Path::new(path)
            .components()
            .all(|c| matches!(c, Component::Normal(_)))
}
</storycode:copy>
<a id="f-ff0c576452e2-valid_env_name"></a>
### `valid_env_name`

<storycode:copy id="f-ff0c576452e2-valid_env_name">
fn valid_env_name(name: &str) -> bool {
    let mut chars = name.chars();
    matches!(chars.next(), Some(c) if c.is_ascii_alphabetic() || c == '_')
        && chars.all(|c| c.is_ascii_alphanumeric() || c == '_')
}
</storycode:copy>
<a id="f-ff0c576452e2-registry"></a>
### `registry`

Project membership is a read-only module capability. The shared entry point
opens only the selected manifest. Each provider interprets its own format,
while Hickory normalizes workspace-relative paths and rejects escapes before
a frontend can use the list for navigation.

A language contributes one profiling interface with a list of launch recipes.
Each recipe pairs a filename or extension selector with a distinct display
label. Java offers separate CPU and allocation captures for the same program.
Reject duplicate labels for the same selector so discovery never silently
replaces one of those recipes.

<storycode:copy id="f-ff0c576452e2-registry">
fn manifest_extension(path: &Path) -> &str {
    path.extension().and_then(|value| value.to_str()).unwrap_or_default()
}

fn project_readers<T>(reader: impl FnMut(&'static Interface) -> Option<T>) -> impl Iterator<Item = T> {
    registry().plugins().flat_map(|plugin| plugin.interfaces.iter()).filter_map(reader)
}

pub fn project_profiler(path: &Path) -> Option<(&'static str, &'static ProjectProfiler)> {
    project_profilers(path).next()
}

pub fn project_profilers(path: &Path) -> impl Iterator<Item = (&'static str, &'static ProjectProfiler)> + '_ {
    let extension = manifest_extension(path);
    registry().plugins().flat_map(move |plugin| {
        plugin.interfaces.iter().filter_map(|entry| match entry {
            Interface::ProjectProfiling(recipes) => Some(*recipes),
            _ => None,
        }).flatten().filter(move |recipe| match recipe.manifest {
            ProfilerManifest::Extension(value) => extension == value,
            ProfilerManifest::FileName(value) => path.file_name().is_some_and(|name| name == value),
        }).map(move |recipe| (plugin.id, recipe))
    })
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash)]
pub enum ProfilerManifest {
    Extension(&'static str),
    FileName(&'static str),
}

#[derive(Debug, Clone, Copy)]
pub enum ProfilerProgram {
    Build {
        frameworks: fn(&str) -> Vec<String>,
        artifact_argument: fn(&Path) -> anyhow::Result<String>,
    },
    SavedEntry(fn(&str) -> Option<String>),
    /// The selected file is the program. Directory discovery does not offer it.
    SelectedFile,
    /// Run an argv recipe in a selected directory that satisfies the provider's discovery check.
    SelectedDirectory(fn(&Path) -> bool),
    VstestHost {
        supports: fn(&str) -> bool,
        frameworks: fn(&str) -> Vec<String>,
    },
}

/// Convert an explicitly supplied recording to one of the engine's profile formats.
#[derive(Debug, Clone, Copy)]
pub struct RecordingImporter {
    pub id: &'static str,
    pub label: &'static str,
    pub format: &'static str,
    pub signature: &'static [u8],
    pub export: ProfilerExport,
}

/// Convert a bounded native recording to the profile parser's input on stdout.
#[derive(Debug, Clone, Copy)]
pub struct ProfilerExport {
    pub argv: &'static [&'static str],
    pub artifact_extension: &'static str,
    /// Encode the recording path for substitution into one launch argument.
    pub recording_argument: fn(&Path) -> anyhow::Result<String>,
}

/// Describes a saved-project sampling run. The host owns process lifetime and
/// report storage while the language provider supplies its launch conventions.
#[derive(Debug, Clone, Copy)]
pub struct ProjectProfiler {
    pub manifest: ProfilerManifest,
    pub label: &'static str,
    pub collector: &'static str,
    pub argv: &'static [&'static str],
    pub version_argv: &'static [&'static str],
    pub format: &'static str,
    pub report_name: &'static str,
    pub export: Option<ProfilerExport>,
    pub interrupt_collector_first: bool,
    pub program: ProfilerProgram,
    pub configurations: &'static [&'static str],
}

fn project_member_readers(path: &Path) -> impl Iterator<Item = &'static Interface> + '_ {
    let extension = manifest_extension(path);
    let name = path.file_name().and_then(|name| name.to_str()).unwrap_or_default();
    project_readers(move |entry| match entry {
        Interface::ProjectMembers { extensions, matches_name, .. }
            if extensions.contains(&extension) || matches_name(name) => Some(entry),
        _ => None,
    })
}

fn project_package_readers(path: &Path) -> impl Iterator<Item = &'static Interface> + '_ {
    let extension = manifest_extension(path);
    let name = path.file_name().and_then(|name| name.to_str()).unwrap_or_default();
    project_readers(move |entry| match entry {
        Interface::ProjectPackages { extensions, file_names, .. }
            if extensions.contains(&extension) || file_names.contains(&name) => Some(entry),
        _ => None,
    })
}

pub fn has_project_members(path: &Path) -> bool {
    project_member_readers(path).next().is_some()
}

pub fn has_project_packages(path: &Path) -> bool {
    project_package_readers(path).next().is_some()
}

fn read_project_manifest(root: &Path, manifest: &Path) -> anyhow::Result<(std::path::PathBuf, String)> {
    use std::io::Read;
    let root = root.canonicalize()?;
    let selected = root.join(manifest);
    let canonical = selected.canonicalize()?;
    anyhow::ensure!(canonical == selected && canonical.starts_with(&root) && canonical.is_file(),
        "Choose an ordinary project manifest inside the workspace");
    let relative = canonical.strip_prefix(&root)?.to_owned();
    let mut source = String::new();
    std::fs::File::open(&canonical)?.take(2_097_153).read_to_string(&mut source)?;
    anyhow::ensure!(source.len() <= 2_097_152, "Project manifest exceeds the 2 MiB read limit");
    Ok((relative, source))
}

/// Read authored package references and existing restore output independently.
pub fn project_packages(root: &Path, manifest: &Path) -> anyhow::Result<ProjectPackageInventory> {
    let root = root.canonicalize()?;
    let (relative, source) = read_project_manifest(&root, manifest)?;
    let extension = manifest_extension(&relative);
    let mut readers = project_package_readers(&relative);
    let Some(Interface::ProjectPackages { read, read_restore, restore_command, resolve_command, check_updates, update_report, shared_versions, edit, .. }) = readers.next() else {
        anyhow::bail!("No package declaration reader for .{extension}");
    };
    anyhow::ensure!(readers.next().is_none(), "Several providers claim .{extension} package declarations");
    let path = root.join(&relative);
    let packages = read(&path, &source)?;
    let can_restore = matches!(restore_command(&root, &path, &source), Ok(Some(_)));
    // Saved output can be inspected independently of command availability.
    let restore = read_restore(&path).map(|read| match read(&root, &path, &source) {
        Ok(Some((path, packages))) => PackageRestoreReading::Available {
            source: path.strip_prefix(&root).unwrap_or(&path).to_string_lossy().replace('\\', "/"),
            packages,
        },
        Ok(None) => PackageRestoreReading::Missing,
        Err(error) => PackageRestoreReading::Unavailable { reason: error.to_string() },
    });
    use sha2::{Digest, Sha256};
    Ok(ProjectPackageInventory {
        packages,
        restore,
        manifest_hash: format!("{:x}", Sha256::digest(source.as_bytes())),
        can_restore,
        can_resolve: resolve_command.is_some_and(|plan| matches!(plan(&root, &path, &source), Ok(Some(_)))),
        can_check_updates: check_updates.is_some_and(|plan| matches!(plan(&root, &path, &source), Ok(Some(_)))),
        can_read_updates: update_report.is_some_and(|report| matches!((report.command)(&root, &path, &source), Ok(Some(_)))),
        can_edit: edit(&path).is_some(),
        shared_versions: shared_versions.and_then(|find| find(&root, &path))
            .filter(|path| path.is_file() && path.canonicalize().ok().as_ref() == Some(path))
            .and_then(|path| path.strip_prefix(&root).ok()?.to_str().map(|text| text.replace('\\', "/"))),
    })
}

/// Prepare a manifest-only proposal for a package change against saved bytes.
pub fn project_package_edit(
    root: &Path,
    manifest: &Path,
    expected_hash: &str,
    change: &PackageEdit,
) -> anyhow::Result<(String, String)> {
    use sha2::{Digest, Sha256};
    let root = root.canonicalize()?;
    let (relative, source) = read_project_manifest(&root, manifest)?;
    anyhow::ensure!(format!("{:x}", Sha256::digest(source.as_bytes())) == expected_hash,
        "The saved project changed. Reopen the package list before reviewing a change.");
    let extension = manifest_extension(&relative);
    let mut readers = project_package_readers(&relative);
    let Some(Interface::ProjectPackages { edit, .. }) = readers.next() else {
        anyhow::bail!("No package editor is available for .{extension}");
    };
    anyhow::ensure!(readers.next().is_none(), "Several providers claim .{extension} package editing");
    let path = root.join(&relative);
    let edit = edit(&path).ok_or_else(|| anyhow::anyhow!("No package editor is available for this manifest"))?;
    let after = edit(&root, &path, &source, change)?;
    anyhow::ensure!(after != source, "The package declaration already has the requested version");
    Ok((source, after))
}

/// Plan a provider-owned runtime action for the exact saved manifest that
/// the user inspected. This function has no process or filesystem effects.
pub fn project_package_restore(
    root: &Path,
    manifest: &Path,
    expected_hash: &str,
) -> anyhow::Result<ManifestCommand> {
    project_package_command(root, manifest, expected_hash, |restore, _, _| Some(restore))
}

/// Plan an explicit resolution against the same saved manifest checked for Restore.
pub fn project_package_resolve(
    root: &Path,
    manifest: &Path,
    expected_hash: &str,
) -> anyhow::Result<ManifestCommand> {
    project_package_command(root, manifest, expected_hash, |_, resolve, _| resolve)
}

pub fn project_package_check_updates(
    root: &Path,
    manifest: &Path,
    expected_hash: &str,
) -> anyhow::Result<ManifestCommand> {
    project_package_command(root, manifest, expected_hash, |_, _, check_updates| check_updates)
}

pub fn project_package_update_report(
    root: &Path, manifest: &Path, expected_hash: &str,
) -> anyhow::Result<(ManifestCommand, PackageUpdateReportProvider)> {
    let Some(Interface::ProjectPackages { update_report: Some(provider), .. }) = project_package_readers(manifest).next() else {
        anyhow::bail!("This project does not supply a structured package update report");
    };
    let command = project_package_command(root, manifest, expected_hash, |_, _, _| Some(provider.command))?;
    Ok((command, *provider))
}

/// Bind the shared version file to the update observation, when it is an ordinary workspace source.
pub fn shared_package_review_manifest(root: &Path, manifest: &Path) -> Option<PackageReviewManifest> {
    let root = root.canonicalize().ok()?;
    let Interface::ProjectPackages { shared_versions: Some(find), .. } = project_package_readers(manifest).next()? else {
        return None;
    };
    let path = find(&root, &root.join(manifest))?;
    shared_package_review_source(&root, &path).ok().map(|(target, _)| target)
}

fn shared_package_review_source(root: &Path, path: &Path) -> anyhow::Result<(PackageReviewManifest, String)> {
    use sha2::{Digest, Sha256};
    let (relative, source) = read_project_manifest(root, path.strip_prefix(root)?)?;
    let path = relative.to_str().ok_or_else(|| anyhow::anyhow!("The shared manifest path is not UTF-8"))?
        .replace('\\', "/");
    Ok((PackageReviewManifest { path, manifest_hash: format!("{:x}", Sha256::digest(source.as_bytes())) }, source))
}

/// Offer review only for a single declaration in the inspected saved file.
pub fn resolve_package_update_reviews(
    root: &Path, manifest: &Path, expected_hash: &str,
    provider: PackageUpdateReportProvider, updates: &mut [PackageUpdate],
) -> anyhow::Result<()> {
    use sha2::{Digest, Sha256};
    use std::collections::HashMap;

    let root = root.canonicalize()?;
    let (relative, source) = read_project_manifest(&root, manifest)?;
    anyhow::ensure!(format!("{:x}", Sha256::digest(source.as_bytes())) == expected_hash,
        "The saved project changed. Reopen Packages.");
    let mut readers = project_package_readers(&relative);
    let Some(Interface::ProjectPackages { read, shared_versions, edit, .. }) = readers.next() else {
        anyhow::bail!("No package declaration reader is available");
    };
    anyhow::ensure!(readers.next().is_none(), "Several providers claim this project");
    let path = root.join(&relative);
    for update in updates.iter_mut() {
        update.review_name = None;
        update.review_manifest = None;
    }
    if updates.is_empty() || edit(&path).is_none() {
        return Ok(());
    }
    let declarations = read(&path, &source)?;
    let shared_path = shared_versions.and_then(|find| find(&root, &path));
    let shared = if let Some(path) = shared_path {
        let Some(can_review) = provider.can_review_shared else { return Ok(()) };
        let Ok((target, shared_source)) = shared_package_review_source(&root, &path) else { return Ok(()) };
        if !can_review(&source, &shared_source) { return Ok(()) }
        Some((target, read(&path, &shared_source)?))
    } else {
        None
    };
    let mut exact = HashMap::new();
    let mut folded = HashMap::new();
    let fold_name = provider.fold_name.unwrap_or(str::to_ascii_lowercase);
    for declaration in &declarations {
        exact.entry(declaration.name.as_str()).and_modify(|entry| *entry = None).or_insert(Some(declaration));
        folded.entry(fold_name(&declaration.name)).and_modify(|entry| *entry = None).or_insert(Some(declaration));
    }

    let mut shared_declarations = HashMap::new();
    if let Some((_, versions)) = &shared {
        for declaration in versions {
            shared_declarations.entry(fold_name(&declaration.name))
                .and_modify(|entry| *entry = None).or_insert(Some(declaration));
        }
    }

    for update in updates {
        if update.transitive { continue; }
        let declaration = if update.case_sensitive_name {
            exact.get(update.name.as_str())
        } else {
            folded.get(&fold_name(&update.name))
        };
        if let Some(Some(declaration)) = declaration {
            let eligible = provider.can_review.map_or_else(
                || declaration.conditions.is_empty(), |allows| allows(update, declaration));
            if !eligible { continue; }
            if let Some((target, _)) = &shared {
                let Some(Some(version)) = shared_declarations.get(&fold_name(&update.name)) else { continue };
                if declaration.requirement.is_none() && version.conditions.is_empty()
                    && version.requirement.as_deref() == Some(update.resolved.as_str())
                    && update.resolved != update.latest
                {
                    update.review_name = Some(version.name.clone());
                    update.review_manifest = Some(target.clone());
                }
            } else if declaration.requirement.as_deref() != Some(update.latest.as_str()) {
                update.review_name = Some(declaration.name.clone());
            }
        }
    }
    Ok(())
}

fn project_package_command(
    root: &Path,
    manifest: &Path,
    expected_hash: &str,
    select: impl FnOnce(
        PackageRestoreCommand, Option<PackageRestoreCommand>, Option<PackageRestoreCommand>,
    ) -> Option<PackageRestoreCommand>,
) -> anyhow::Result<ManifestCommand> {
    use sha2::{Digest, Sha256};
    let root = root.canonicalize()?;
    let (relative, source) = read_project_manifest(&root, manifest)?;
    anyhow::ensure!(
        format!("{:x}", Sha256::digest(source.as_bytes())) == expected_hash,
        "The saved project changed. Reopen the package list before starting the command."
    );
    let extension = manifest_extension(&relative);
    let mut readers = project_package_readers(&relative);
    let Some(Interface::ProjectPackages { restore_command, resolve_command, check_updates, .. }) = readers.next() else {
        anyhow::bail!("No package command is available for .{extension}");
    };
    anyhow::ensure!(readers.next().is_none(), "Several providers claim .{extension} package commands");
    let path = root.join(&relative);
    let unavailable = || anyhow::anyhow!("This project does not support the selected package command");
    let plan = select(*restore_command, *resolve_command, *check_updates).ok_or_else(unavailable)?;
    let command = plan(&root, &path, &source)?.ok_or_else(unavailable)?;
    let cwd = &command.cwd;
    anyhow::ensure!(cwd.starts_with(&root) && cwd.is_dir() && cwd.canonicalize()? == *cwd && !command.argv.is_empty(),
        "Package commands must use an ordinary working directory inside the workspace");
    Ok(command)
}

fn restore_with_manifest(path: &Path, command: &[&str])
    -> anyhow::Result<ManifestCommand>
{
    let cwd = path.parent().ok_or_else(|| anyhow::anyhow!("Missing manifest directory"))?.to_owned();
    let mut argv = command.iter().map(|arg| (*arg).to_owned()).collect::<Vec<_>>();
    argv.push(path.to_str().ok_or_else(|| anyhow::anyhow!("The project path is not UTF-8"))?.to_owned());
    Ok((cwd, argv).into())
}

#[derive(Debug, Clone, PartialEq, Eq, serde::Deserialize, serde::Serialize)]
#[serde(deny_unknown_fields)]
pub struct ProjectBuildConfiguration {
    pub configuration: String,
    pub platform: String,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub framework: Option<String>,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
pub enum BuildColumnUnit {
    Utf16,
    UnicodeScalar,
    UnicodeScalarWithoutTabs,
    Utf8Byte,
    Utf16WithTabStops,
    AsciiLine,
}

#[derive(Debug, Clone, PartialEq, Eq, PartialOrd, Ord, serde::Serialize)]
pub struct BuildDiagnostic {
    pub path: String,
    pub line: u32,
    pub column: u32,
    #[serde(skip)]
    pub column_unit: BuildColumnUnit,
    /// Exclusive end in provider coordinates, resolved against saved source by the engine.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub end: Option<BuildDiagnosticEnd>,
    pub severity: String,
    pub code: String,
    pub message: String,
}

#[derive(Debug, Clone, Copy, PartialEq, Eq, PartialOrd, Ord, serde::Serialize)]
#[serde(untagged)]
pub enum BuildDiagnosticEnd {
    Position { line: u32, column: u32 },
    Utf16Length(u32),
}

#[derive(Debug, Clone, Copy, Default, PartialEq, Eq, serde::Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum ProjectBuildOperation {
    #[default]
    Build,
    Rebuild,
    Clean,
    Publish,
    Pack,
    Test,
    Analyze,
}

type BuildManifestCommand = fn(&Path, &Path, &str, Option<&ProjectBuildConfiguration>) -> anyhow::Result<ManifestCommand>;

/// Read configuration choices using the same workspace context as membership.
pub type ManifestConfigurations = fn(&Path, &Path, &str) -> anyhow::Result<Vec<ProjectBuildConfiguration>>;

#[derive(Debug, Clone, Copy)]
pub struct AdditionalProjectCommand {
    pub configurations: Option<ManifestConfigurations>,
    pub operation: ProjectBuildOperation,
    pub available: fn(&str) -> bool,
    pub command: BuildManifestCommand,
}

#[derive(Debug, Clone, Copy)]
pub struct ProjectMembershipBuild {
    pub build_available: Option<fn(&str) -> bool>,
    /// A manifest that builds itself can have zero declared dependencies.
    pub requires_members: fn(&Path) -> bool,
    /// Like membership readers, configuration providers can inspect saved
    /// companion manifests using the workspace root and absolute manifest path.
    pub configurations: ManifestConfigurations,
    /// A manifest may provide artifact commands without a compile action.
    pub command: Option<BuildManifestCommand>,
    pub rebuild: Option<BuildManifestCommand>,
    pub clean: Option<BuildManifestCommand>,
    /// Additional commands offered by the provider through the owned terminal.
    pub additional_commands: &'static [AdditionalProjectCommand],
    pub diagnostics: fn(&str) -> Vec<BuildDiagnostic>,
    pub source_extensions: &'static [&'static str],
}

impl ProjectMembershipBuild {
    fn additional_command(&self, operation: ProjectBuildOperation, source: &str) -> Option<AdditionalProjectCommand> {
        self.additional_commands.iter().copied().find(|entry| entry.operation == operation && (entry.available)(source))
    }
}

#[derive(Clone, Copy, Debug)]
pub struct ProjectMembershipEditor {
    pub supports: fn(&Path, &str) -> bool,
    pub plan: fn(&Path, &Path, &str, ProjectMembershipChange<'_>) -> anyhow::Result<String>,
}

/// An addition includes the admitted project's saved text so a provider can
/// derive settings without reopening a client-supplied path. A listed project
/// can still be removed after its file has gone away.
#[derive(Clone, Copy, Debug)]
pub enum ProjectMembershipChange<'a> {
    Add { member: &'a str, project_source: &'a str },
    Remove { member: &'a str },
}

impl<'a> ProjectMembershipChange<'a> {
    pub fn member(self) -> &'a str {
        match self {
            Self::Add { member, .. } | Self::Remove { member } => member,
        }
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq, serde::Deserialize)]
#[serde(rename_all = "snake_case")]
pub enum ProjectMemberOperation { Add, Remove }

/// An exact manifest is distinct from a directory whose runner selects tests
/// according to the language's project conventions.
#[derive(Debug, Clone, Copy)]
pub enum ProjectCoverageScope {
    Manifest,
    Directory,
}

#[derive(Debug, Clone, PartialEq, Eq, serde::Serialize)]
pub struct ProjectCoverageTarget {
    pub path: String,
    pub language: &'static str,
}

/// Resolve a coverage route with the saved manifest text when available.
/// A route that needs to inspect its configuration can decline path-only lookup.
pub fn project_coverage_target(manifest: &Path, source: Option<&str>) -> Option<ProjectCoverageTarget> {
    project_coverage_route(manifest, source, true)
}

// Projects permits a native collector to advertise coverage independently of
// the package-manager Test action. Other providers still require Test eligibility.
fn project_coverage_route(manifest: &Path, source: Option<&str>, can_test: bool) -> Option<ProjectCoverageTarget> {
    let mut providers = project_readers(|entry| match entry {
        Interface::ProjectCoverage { language, scope, requires_test } if can_test || !requires_test =>
            Some((language(manifest, source)?, *scope)),
        _ => None,
    });
    let (language, scope) = providers.next()?;
    if providers.next().is_some() || coverage_provider(language).is_none() { return None; }
    let path = match scope {
        ProjectCoverageScope::Manifest => manifest,
        ProjectCoverageScope::Directory => manifest.parent()?,
    };
    let path = path.to_str()?.replace('\\', "/");
    Some(ProjectCoverageTarget { path: if path.is_empty() { ".".into() } else { path }, language })
}

pub struct ProjectMembership {
    pub members: Vec<String>,
    pub manifest_hash: String,
    pub can_build: bool,
    pub can_rebuild: bool,
    pub can_clean: bool,
    pub can_publish: bool,
    pub can_pack: bool,
    pub can_test: bool,
    pub coverage: Option<ProjectCoverageTarget>,
    pub can_analyze: bool,
    pub analyze_configurations: Option<Vec<ProjectBuildConfiguration>>,
    pub test_configurations: Option<Vec<ProjectBuildConfiguration>>,
    pub pack_configurations: Option<Vec<ProjectBuildConfiguration>>,
    pub can_edit_members: bool,
    pub configurations: Vec<ProjectBuildConfiguration>,
}

/// Read the project entries declared in one manifest without running a tool
/// or opening any of the member paths. Returned paths are workspace-relative.
pub fn project_members(root: &Path, manifest: &Path) -> anyhow::Result<Vec<String>> {
    Ok(project_membership(root, manifest)?.members)
}

pub fn project_membership(root: &Path, manifest: &Path) -> anyhow::Result<ProjectMembership> {
    let root = root.canonicalize()?;
    let (relative, source) = read_project_manifest(&root, manifest)?;
    read_project_membership(&root, &relative, &source)
}

fn read_project_membership(root: &Path, relative: &Path, source: &str) -> anyhow::Result<ProjectMembership> {
    use sha2::{Digest, Sha256};
    let path = root.join(relative);
    let (read, build, edit) = membership_provider(relative)?;
    let parent = relative.parent().unwrap_or_else(|| Path::new(""));
    let mut normalized = std::collections::BTreeSet::new();
    for entry in read(root, &path, source)? {
        let path = project_member_path(parent, &entry)?;
        anyhow::ensure!(normalized.insert(path), "The project manifest lists a member twice");
    }
    let available_build = build.filter(|build| !normalized.is_empty() || !(build.requires_members)(relative));
    let pack = available_build.and_then(|build| build.additional_command(ProjectBuildOperation::Pack, source));
    let test = available_build.and_then(|build| build.additional_command(ProjectBuildOperation::Test, source));
    let analyze = available_build.and_then(|build| build.additional_command(ProjectBuildOperation::Analyze, source));
    Ok(ProjectMembership {
        members: normalized.into_iter().collect(),
        manifest_hash: format!("{:x}", Sha256::digest(source.as_bytes())),
        can_build: available_build.is_some_and(|build| build.command.is_some()
            && build.build_available.is_none_or(|available| available(source))),
        can_rebuild: available_build.is_some_and(|build| build.rebuild.is_some()),
        can_clean: available_build.is_some_and(|build| build.clean.is_some()),
        can_publish: available_build.is_some_and(|build| build.additional_command(ProjectBuildOperation::Publish, source).is_some()),
        can_pack: pack.is_some(),
        can_test: test.is_some(),
        coverage: project_coverage_route(relative, Some(source), test.is_some()),
        can_analyze: analyze.is_some(),
        analyze_configurations: analyze.and_then(|entry| entry.configurations)
            .map(|read| read(root, &path, source)).transpose()?,
        test_configurations: test.and_then(|entry| entry.configurations)
            .map(|read| read(root, &path, source)).transpose()?,
        pack_configurations: pack.and_then(|entry| entry.configurations)
            .map(|read| read(root, &path, source)).transpose()?,
        can_edit_members: edit.is_some_and(|edit| (edit.supports)(relative, source)),
        configurations: match build {
            Some(build) => (build.configurations)(root, &path, source)?,
            None => Vec::new(),
        },
    })
}

/// Propose a change to a saved membership list without changing any file.
pub fn project_membership_edit(
    root: &Path, manifest: &Path, expected_hash: &str, member: &str, operation: ProjectMemberOperation,
) -> anyhow::Result<(String, String)> {
    let root = root.canonicalize()?;
    let (relative, source) = read_project_manifest(&root, manifest)?;
    let reading = read_project_membership(&root, &relative, &source)?;
    anyhow::ensure!(reading.manifest_hash == expected_hash,
        "The saved project manifest changed. Reopen Projects before editing.");
    anyhow::ensure!(project_member_path(Path::new(""), member)? == member,
        "Choose a workspace-relative project path");
    let (_, _, edit) = membership_provider(&relative)?;
    let edit = edit.filter(|edit| (edit.supports)(&relative, &source))
        .ok_or_else(|| anyhow::anyhow!("This manifest does not offer project membership editing"))?;
    let mut expected = reading.members.into_iter().collect::<std::collections::BTreeSet<_>>();
    let project_source;
    let change = match operation {
        ProjectMemberOperation::Add => {
            anyhow::ensure!(expected.insert(member.to_owned()), "The manifest already lists this project");
            (_, project_source) = read_project_manifest(&root, Path::new(member))?;
            ProjectMembershipChange::Add { member, project_source: &project_source }
        }
        ProjectMemberOperation::Remove => {
            anyhow::ensure!(expected.remove(member), "This project is absent from the saved manifest");
            ProjectMembershipChange::Remove { member }
        }
    };
    let after = (edit.plan)(&root, &relative, &source, change)?;
    let actual = read_project_membership(&root, &relative, &after)?.members;
    anyhow::ensure!(actual.into_iter().eq(expected),
        "The provider changed unexpected project memberships");
    Ok((source, after))
}

fn escape_xml_path(path: &str) -> String {
    path.replace('&', "&amp;").replace('<', "&lt;").replace('>', "&gt;").replace('"', "&quot;")
}

fn whole_source_line(text: &str, range: std::ops::Range<usize>) -> std::ops::Range<usize> {
    let start = text[..range.start].rfind('\n').map_or(0, |index| index + 1);
    let end = text[range.end..].find('\n').map_or(text.len(), |index| range.end + index + 1);
    if text[start..range.start].trim().is_empty() && text[range.end..end].trim().is_empty() { start..end }
    else { range }
}

fn manifest_relative_member(parent: &Path, member: &str) -> String {
    let common = parent.iter().zip(Path::new(member).iter()).take_while(|(left, right)| left == right).count();
    let tail = member.split('/').skip(common).collect::<Vec<_>>().join("/");
    format!("{}{tail}", "../".repeat(parent.iter().count() - common))
}

fn project_member_path(parent: &Path, entry: &str) -> anyhow::Result<String> {
    let entry = entry.replace('\\', "/");
    anyhow::ensure!(!entry.starts_with('/') && !entry.contains([':', '\0']),
        "A project member must be relative to its manifest");
    let mut parts: Vec<_> = parent.iter().collect();
    for component in entry.split('/') {
        match component {
            "" | "." => {}
            ".." => {
                anyhow::ensure!(parts.pop().is_some(), "A project member escapes the workspace");
            }
            value => parts.push(std::ffi::OsStr::new(value)),
        }
    }
    anyhow::ensure!(!parts.is_empty(), "A project member cannot name the workspace itself");
    Ok(parts.into_iter().map(|part| part.to_str().ok_or_else(|| anyhow::anyhow!("Non-UTF-8 project path")))
        .collect::<anyhow::Result<Vec<_>>>()?.join("/"))
}

type MembershipReader = fn(&Path, &Path, &str) -> anyhow::Result<Vec<String>>;

fn check_project_build_members(root: &Path, config: &Path, source: &str, read: MembershipReader)
    -> anyhow::Result<std::collections::BTreeSet<std::path::PathBuf>>
{
    use anyhow::Context;
    let mut visited = std::collections::BTreeSet::from([config.to_owned()]);
    let mut pending = vec![(config.to_owned(), read(root, config, source)?)];
    let mut read_bytes = source.len();
    while let Some((config, references)) = pending.pop() {
        let parent = config.parent().context("Missing project reference directory")?;
        for reference in references {
            let path = root.join(project_member_path(parent.strip_prefix(root)?, &reference)?);
            if !visited.insert(path.clone()) { continue; }
            anyhow::ensure!(visited.len() <= 512, "Too many project build manifests");
            let (_, text) = read_project_manifest(root, &path)?;
            read_bytes += text.len();
            anyhow::ensure!(read_bytes <= 16 * 1024 * 1024, "project build manifests exceed the inspection limit");
            let references = read(root, &path, &text)?;
            pending.push((path, references));
        }
    }
    Ok(visited)
}

fn membership_provider(path: &Path)
    -> anyhow::Result<(MembershipReader, Option<ProjectMembershipBuild>, Option<ProjectMembershipEditor>)>
{
    let mut providers = project_member_readers(path);
    let Some(Interface::ProjectMembers { read, build, edit, .. }) = providers.next() else {
        anyhow::bail!("No project membership reader for {}", path.display());
    };
    anyhow::ensure!(providers.next().is_none(), "Several providers claim {} project membership", path.display());
    Ok((*read, *build, *edit))
}

pub fn project_members_build(
    root: &Path, manifest: &Path, expected_hash: &str, configuration: Option<&ProjectBuildConfiguration>,
) -> anyhow::Result<ManifestCommand> {
    project_members_build_operation(root, manifest, expected_hash, configuration, ProjectBuildOperation::Build)
}

pub fn project_members_build_operation(
    root: &Path, manifest: &Path, expected_hash: &str, configuration: Option<&ProjectBuildConfiguration>,
    operation: ProjectBuildOperation,
) -> anyhow::Result<ManifestCommand> {
    let root = root.canonicalize()?;
    let (relative, source) = read_project_manifest(&root, manifest)?;
    let inventory = read_project_membership(&root, &relative, &source)?;
    anyhow::ensure!(inventory.manifest_hash == expected_hash,
        "The saved project manifest changed. Reopen its project list before building.");
    let (_, command, _) = membership_provider(&relative)?;
    let build = command.ok_or_else(|| anyhow::anyhow!("The manifest provider does not offer project commands"))?;
    anyhow::ensure!(!inventory.members.is_empty() || !(build.requires_members)(&relative),
        "The manifest has no projects to build");
    let configurations = match operation {
        ProjectBuildOperation::Pack => inventory.pack_configurations.as_ref(),
        ProjectBuildOperation::Test => inventory.test_configurations.as_ref(),
        ProjectBuildOperation::Analyze => inventory.analyze_configurations.as_ref(),
        _ => None,
    }.unwrap_or(&inventory.configurations);
    anyhow::ensure!(configuration.is_none_or(|choice| configurations.contains(choice)),
        "The manifest does not offer the selected build configuration");
    for member in inventory.members {
        let path = root.join(&member);
        anyhow::ensure!(path.is_file() && path.canonicalize().ok().as_ref() == Some(&path),
            "The project member {member} must be an ordinary saved file in the workspace");
    }
    let plan = match operation {
        ProjectBuildOperation::Build => build.command.filter(|_| inventory.can_build)
            .ok_or_else(|| anyhow::anyhow!("The manifest provider does not offer Build"))?,
        ProjectBuildOperation::Rebuild => build.rebuild
            .ok_or_else(|| anyhow::anyhow!("The manifest provider does not offer Rebuild"))?,
        ProjectBuildOperation::Clean => build.clean
            .ok_or_else(|| anyhow::anyhow!("The manifest provider does not offer Clean"))?,
        ProjectBuildOperation::Publish | ProjectBuildOperation::Pack | ProjectBuildOperation::Test | ProjectBuildOperation::Analyze => build.additional_command(operation, &source)
            .map(|entry| entry.command)
            .ok_or_else(|| anyhow::anyhow!("The manifest provider does not offer {operation:?}"))?,
    };
    let path = root.join(relative);
    let command = plan(&root, &path, &source, configuration)?;
    anyhow::ensure!(!command.argv.is_empty() && command.cwd.starts_with(&root)
        && command.cwd.is_dir() && command.cwd.canonicalize()? == command.cwd,
        "Build must use a command and an ordinary working directory inside the workspace");
    Ok(command)
}

pub fn project_build_source_extensions(manifest: &Path) -> anyhow::Result<&'static [&'static str]> {
    let (_, build, _) = membership_provider(manifest)?;
    Ok(build.map_or(&[], |build| build.source_extensions))
}

/// Decode one admitted provider's human build output into reported locations.
pub fn project_build_diagnostics(manifest: &Path, output: &str) -> anyhow::Result<Vec<BuildDiagnostic>> {
    let (_, build, _) = membership_provider(manifest)?;
    let build = build.ok_or_else(|| anyhow::anyhow!("The manifest does not provide build diagnostics"))?;
    Ok((build.diagnostics)(output))
}

#[derive(Debug, Clone, serde::Serialize)]
pub struct RunningProcess {
    pub pid: std::num::NonZeroU32,
    pub name: String,
    pub start_time: String,
}

/// An explicit read from a fixed profiling handler on a local service.
/// The host constructs the URL, constrains the request, and owns report storage.
#[derive(Debug, Clone, Copy)]
pub struct EndpointProfiler {
    pub id: &'static str,
    pub label: &'static str,
    pub collector: &'static str,
    pub path: &'static str,
    pub format: &'static str,
    pub aggregation: &'static str,
    pub duration_parameter: Option<&'static str>,
}

pub type ProcessDiscovery = fn(Option<std::num::NonZeroU32>) -> std::io::Result<Vec<RunningProcess>>;

#[derive(Debug, Clone, Copy)]
pub struct ProcessProfiler {
    pub id: &'static str,
    pub label: &'static str,
    pub argv: &'static [&'static str],
    pub version_argv: &'static [&'static str],
    pub collector: &'static str,
    pub format: &'static str,
    pub report_name: &'static str,
    pub recording_name: &'static str,
    pub capture: ProcessCapture,
}

#[derive(Debug, Clone, Copy)]
pub enum ProcessCapture {
    Streaming,
    Recording(ProcessRecording),
    Snapshot(ProfilerExport),
}

/// A runtime-owned recording outlives the start command. A unique name scopes the stop command,
/// and the deadline bounds collection even if the Hickory session ends unexpectedly.
#[derive(Debug, Clone, Copy)]
pub struct ProcessRecording {
    pub stop_argv: &'static [&'static str],
    pub seconds: u64,
    pub export: ProfilerExport,
}

/// Inspect the local runtime mappings, without reading process arguments or environment.
#[cfg(target_os = "linux")]
fn linux_processes_with_runtime(selected: Option<std::num::NonZeroU32>, library: &str) -> std::io::Result<Vec<RunningProcess>> {
    use std::io::BufRead;
    use std::os::unix::fs::MetadataExt;
    let procfs = Path::new("/proc");
    let uid = std::fs::metadata(procfs.join("self"))?.uid();
    let read_process = |pid: std::num::NonZeroU32| -> Option<RunningProcess> {
        let directory = procfs.join(pid.to_string());
        if std::fs::metadata(&directory).ok()?.uid() != uid {
            return None;
        }
        let identity = || -> Option<String> {
            let stat = std::fs::read_to_string(directory.join("stat")).ok()?;
            let (_, fields) = stat.rsplit_once(')')?;
            fields.split_whitespace().nth(19).map(str::to_owned)
        };
        let start_time = identity()?;
        let maps = std::io::BufReader::new(std::fs::File::open(directory.join("maps")).ok()?);
        let managed = maps.lines().take(32_768).map_while(Result::ok).any(|line| {
            line.split_ascii_whitespace().last()
                .is_some_and(|path| path.rsplit('/').next() == Some(library))
        });
        let name = std::fs::read_to_string(directory.join("comm")).ok()?.trim_end().to_owned();
        (managed && identity()? == start_time).then_some(RunningProcess { pid, name, start_time })
    };
    if let Some(pid) = selected {
        return Ok(read_process(pid).into_iter().collect());
    }
    let mut processes: Vec<_> = std::fs::read_dir(procfs)?.filter_map(Result::ok)
        .filter_map(|entry| entry.file_name().to_str()?.parse().ok())
        .filter_map(read_process).take(100).collect();
    processes.sort_by_key(|process| process.pid);
    Ok(processes)
}

pub fn process_profiling(language: &str) -> Option<(&'static str, ProcessDiscovery, &'static [ProcessProfiler])> {
    match registry().interface(language, InterfaceKind::ProcessProfiling)? {
        Interface::ProcessProfiling { label, discover: Some(discover), profiles } if !profiles.is_empty() =>
            Some((label, *discover, profiles)),
        _ => None,
    }
}


#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum CoverageProvider {
    PytestCov,
    CargoLlvmCov,
    NodeTestRunner,
    VstestCoverlet,
    BustedLuaCov,
    PhpunitCobertura,
    BatsKcov,
    MinitestRubyCoverage,
    GoCoverprofile,
}

pub use csharp::test_project as dotnet_source_test_project;

pub fn dotnet_project_extension(language: &str) -> Option<&'static str> {
    match language {
        "csharp" => Some("csproj"),
        "fsharp" => Some("fsproj"),
        "vb" => Some("vbproj"),
        _ => None,
    }
}

pub fn coverage_provider(language: &str) -> Option<CoverageProvider> {
    match registry().interface(language, InterfaceKind::TestCoverage)? {
        Interface::TestCoverage(provider) => Some(*provider),
        _ => None,
    }
}

pub fn process_discovery(language: &str) -> Option<ProcessDiscovery> {
    match registry().interface(language, InterfaceKind::ProcessAttach)? {
        Interface::ProcessAttach { discover, .. } => *discover,
        _ => None,
    }
}

/// Resolve the adapter protocol for an explicitly selected external process.
pub fn process_attach(language: &str) -> Option<(&'static str, &'static str)> {
    match registry().interface(language, InterfaceKind::ProcessAttach)? {
        Interface::ProcessAttach { adapter, pid_argument, .. } => Some((adapter, pid_argument)),
        _ => None,
    }
}

pub fn registry() -> &'static Registry {
    static REGISTRY: LazyLock<Registry> = LazyLock::new(|| {
        Registry::new(languages::PLUGINS).expect("built-in plugin declarations are valid")
    });
    &REGISTRY
}
</storycode:copy>
<a id="f-ff0c576452e2-tests"></a>
### `tests`

<storycode:copy id="f-ff0c576452e2-tests">
#[cfg(test)]
#[path = "registry_tests.rs"]
mod tests;
</storycode:copy>

### Assemble `crates/hick-plugins/src/lib.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-plugins/src/lib.rs"><storycode:paste select="#f-ff0c576452e2-build"/><storycode:paste select="#f-ff0c576452e2-capabilities"/><storycode:paste select="#f-ff0c576452e2-csharp"/><storycode:paste select="#f-ff0c576452e2-dap_discovery"/><storycode:paste select="#f-ff0c576452e2-debug"/><storycode:paste select="#f-ff0c576452e2-install"/><storycode:paste select="#f-ff0c576452e2-java"/><storycode:paste select="#f-ff0c576452e2-java_debug"/><storycode:paste select="#f-ff0c576452e2-languages"/><storycode:paste select="#f-ff0c576452e2-lsp_discovery"/><storycode:paste select="#f-ff0c576452e2-metadata"/><storycode:paste select="#f-ff0c576452e2-routing"/><storycode:paste select="#f-ff0c576452e2-scaffold"/><storycode:paste select="#f-ff0c576452e2-session_writes"/><storycode:paste select="#f-ff0c576452e2-testing"/><storycode:paste select="#f-ff0c576452e2-typed_client"/><storycode:paste select="#f-ff0c576452e2-use_declaration"/><storycode:paste select="#f-ff0c576452e2-use_declaration-2"/><storycode:paste select="#f-ff0c576452e2-use_declaration-3"/><storycode:paste select="#f-ff0c576452e2-use_declaration-4"/><storycode:paste select="#f-ff0c576452e2-use_declaration-5"/><storycode:paste select="#f-ff0c576452e2-InterfaceKind"/><storycode:paste select="#f-ff0c576452e2-LspCandidate"/><storycode:paste select="#f-ff0c576452e2-FormulaBackend"/><storycode:paste select="#f-ff0c576452e2-EnvValue"/><storycode:paste select="#f-ff0c576452e2-Environment"/><storycode:paste select="#f-ff0c576452e2-Interface"/><storycode:paste select="#f-ff0c576452e2-impl-Interface"/><storycode:paste select="#f-ff0c576452e2-Plugin"/><storycode:paste select="#f-ff0c576452e2-Registry"/><storycode:paste select="#f-ff0c576452e2-impl-Registry"/><storycode:paste select="#f-ff0c576452e2-valid_relative_path"/><storycode:paste select="#f-ff0c576452e2-valid_env_name"/><storycode:paste select="#f-ff0c576452e2-registry"/><storycode:paste select="#f-ff0c576452e2-tests"/></storycode:file>

</storycode:doc>
