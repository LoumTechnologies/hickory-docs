<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/csharp.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-e6a9a65f387a"></a>
## `crates/hick-plugins/src/csharp.rs`

<a id="f-e6a9a65f387a-PLUGIN"></a>
### `PLUGIN`

The C# plugin: declarations only. The host owns each protocol and process.

The Packages reader looks up the nearest workspace `Directory.Build.props`
because MSBuild reads it before defaulting its restore output directory.
Literal relative paths can refer to a sibling artifact directory. Expand
the reserved project name and the project or props directory prefix from
the files already in hand. A remaining expression needs MSBuild evaluation,
so it cannot select a graph during inspection. The path must stay inside
the workspace and the saved graph must still name the selected project as
its owner. When the SDK artifacts layout is enabled, its restore graph
lives under the intermediate output directory in that layout. Explicit
intermediate path settings still take precedence.

Projects Analyze forces a fresh analyzer-enabled compilation of the
selected .NET configuration. It uses the saved restore state and the same
workspace checks as Build. When the compiler reports an entire source span,
Problems can select the verified span. When it reports a project-relative path,
the console row’s reporting project identifies which same-named file to open.
Use the MSBuild console logger so Problems can
recover positioned messages without interpreting terminal redraws. The
Whitespace, Code style and Analyzer fixes run the SDK formatter in verification
mode with the workspace's EditorConfig rules and existing restore state.
Analyzer fixes reports diagnostics that have an applicable code fix.
Code style and Analyzer fixes include suggestions, so Problems also consumes
the SDK's positioned informational findings. These choices use the same guarded
source navigation as compiler analysis.

A solution filter's solution path is relative to the filter, but selections
are relative to the underlying solution. Resolve them against that solution
and check that each selected project appears there. At build admission walk
the selected saved project references and pass the filter itself to the SDK,
which also follows its build dependencies. A selection edit uses the
underlying solution's relative path when adding a project and the selected
array index when removing one. Review changes to the filter itself as
a source draft. Build and Test can pick a configuration from the same
underlying solution. The operation checks that the choice is still offered
before passing it to the SDK with the filter. Pack and Publish use the
same scope and leave output placement to the selected projects’ settings.
Analyze uses these build
choices and adds language-specific checks according to the selected
projects. Fantomas receives only the selected F# projects’ literal saved
source paths.

The Projects Test action uses the saved solution, solution filter or
project. A filter retains its selection with either runner and uses the
chosen solution configuration. The closest workspace `global.json` determines whether
the command uses the VSTest positional manifest or the Microsoft Testing
Platform project or solution option. The SDK resolves the tests and reports
results in the terminal. Source gutter actions keep their selected-test scope.

<storycode:copy id="f-e6a9a65f387a-PLUGIN">
//! The C# plugin: declarations only. The host owns each protocol and process.
use crate::*;

pub static PLUGIN: Plugin = Plugin {
    id: "csharp",
    languages: &["csharp"],
    interfaces: &[
        Interface::Scaffold {
            catalog: crate::scaffold::catalog,
        },
        Interface::Project {
            markers: &["*.csproj", "*.sln", "*.slnx", "*.slnf"],
        },
        Interface::ProjectMembers {
            edit: Some(ProjectMembershipEditor {
                supports: |_, _| true,
                plan: |root, path, source, change| match manifest_extension(path) {
                    "sln" => edit_sln_membership(path, source, change),
                    "slnx" => edit_slnx_membership(path, source, change),
                    "slnf" => edit_solution_filter(root, &root.join(path), source, change),
                    _ => edit_managed_project_references(root, path, source, change),
                },
            }),
            extensions: &["sln", "slnx", "slnf", "csproj", "fsproj", "vbproj"],
            matches_name: |_| false,
            read: |root, path, source| match manifest_extension(path) {
                "slnf" => solution_filter_members(root, path, source),
                extension if is_solution_extension(extension) => solution_members(extension, source),
                _ => managed_project_references(source),
            },
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |path| matches!(manifest_extension(path), "sln" | "slnx" | "slnf"),
                configurations: dotnet_membership_configurations,
                command: Some(|root, path, source, configuration| {
                    build_managed_project_command(root, path, source, configuration, ProjectBuildOperation::Build)
                }),
                rebuild: Some(|root, path, source, configuration| {
                    build_managed_project_command(root, path, source, configuration, ProjectBuildOperation::Rebuild)
                }),
                clean: Some(|root, path, source, configuration| {
                    build_managed_project_command(root, path, source, configuration, ProjectBuildOperation::Clean)
                }),
                additional_commands: &[
                    AdditionalProjectCommand {
                        operation: ProjectBuildOperation::Publish,
                        configurations: None,
                        available: |_| true,
                        command: |root, path, source, configuration| {
                            build_managed_project_command(root, path, source, configuration, ProjectBuildOperation::Publish)
                        },
                    },
                    AdditionalProjectCommand {
                        operation: ProjectBuildOperation::Pack,
                        configurations: None,
                        available: |_| true,
                        command: |root, path, source, configuration| {
                            build_managed_project_command(root, path, source, configuration, ProjectBuildOperation::Pack)
                        },
                    },
                    AdditionalProjectCommand {
                        operation: ProjectBuildOperation::Test,
                        configurations: None,
                        available: |_| true,
                        command: |root, path, source, configuration| {
                            build_managed_project_command(root, path, source, configuration, ProjectBuildOperation::Test)
                        },
                    },
                    AdditionalProjectCommand {
                        operation: ProjectBuildOperation::Analyze,
                        configurations: Some(dotnet_analyze_configurations),
                        available: |_| true,
                        command: |root, path, source, configuration| {
                            build_managed_project_command(root, path, source, configuration, ProjectBuildOperation::Analyze)
                        },
                    },
                ],
                diagnostics: solution_build_diagnostics,
                source_extensions: &["cs", "fs", "fsi", "fsx", "vb", "razor"],
            }),
        },
        Interface::ProjectCoverage {
            language: |path, _| match manifest_extension(path) {
                "sln" | "slnx" | "slnf" | "csproj" => Some("csharp"),
                "fsproj" => Some("fsharp"),
                "vbproj" => Some("vb"),
                _ => None,
            },
            scope: ProjectCoverageScope::Manifest,
            requires_test: true,
        },
        Interface::ProjectPackages {
            extensions: &["csproj", "fsproj", "vbproj"],
            file_names: &["Directory.Packages.props"],
            read: package_references,
            read_restore: |path| (!is_central_package_file(path)).then_some(restored_packages),
            restore_command: package_restore_command,
            resolve_command: None,
            check_updates: Some(package_updates_command),
            update_report: Some(PackageUpdateReportProvider {
                command: package_update_report_command,
                parse: |manifest, _, output| read_package_update_report(manifest, output),
                updates_exit_code: None,
                report_on_stderr: false,
                fold_name: None,
                can_review: None,
                can_review_shared: Some(nuget_shared_review_enabled),
            }),
            shared_versions: Some(central_package_file),
            edit: |_| Some(edit_package_reference),
        },
        managed_import_organizer(Some("CS8019")),
        managed_build("*.csproj", "a `hick:file path=\"app/app.csproj\"` block, or `hick ingest` the one `dotnet new` writes"),
        MANAGED_TEST_RUNNER,
        Interface::Structure {
            languages: &["csharp"],
            language: |_| "csharp",
            grammar: |_| Some(tree_sitter_c_sharp::LANGUAGE.into()),
        },
        Interface::TypedClient {
            languages: &["csharp"],
            target: crate::typed_client::emit::Target::CSharp,
        },
        Interface::Syntax {
            file_names: &[],
            extensions: &[("cs", "csharp", crate::routing::Highlight::Editor)],
        },
        Interface::Lsp {
            // Keep existing machine discovery preference; csharp-ls is the
            // tool the explicit installer provides. Both speak stdio LSP.
            candidates: &[
                LspCandidate {
                    bin: "omnisharp",
                    args: &["-lsp"],
                },
                LspCandidate {
                    bin: "csharp-ls",
                    args: &[],
                },
            ],
            project_dirs: &[".hick-cache/servers/dotnet"],
            installer: Some(&LSP_INSTALLER),
        },
        MANAGED_DEBUGGER,
        MANAGED_PROCESS_ATTACH,
        MANAGED_PROCESS_PROFILING,
        MANAGED_COVERAGE,
        Interface::ProjectProfiling(&[managed_profiler("csproj"), managed_test_profiler("csproj")]),
        Interface::RecordingImport(&[RecordingImporter {
            id: "dotnet-heap",
            label: "Managed .NET heap",
            format: "dotnet-heapstat",
            signature: b"\x14\0\0\0!FastSerialization.1",
            export: MANAGED_GC_EXPORT,
        }]),
        Interface::CodeModel {
            bin: "hick-model-csharp",
        },
        Interface::Runtime {
            environment: &[
                Environment {
                    name: "DOTNET_CLI_HOME",
                    value: EnvValue::StatePath("dotnet"),
                },
                Environment {
                    name: "NUGET_PACKAGES",
                    value: EnvValue::StatePath("nuget/packages"),
                },
                Environment {
                    name: "DOTNET_CLI_TELEMETRY_OPTOUT",
                    value: EnvValue::Literal("1"),
                },
                Environment {
                    name: "DOTNET_NOLOGO",
                    value: EnvValue::Literal("1"),
                },
                Environment {
                    name: "DOTNET_GENERATE_ASPNET_CERTIFICATE",
                    value: EnvValue::Literal("false"),
                },
            ],
        },
    ],
};
</storycode:copy>
<a id="f-e6a9a65f387a-LSP_INSTALLER"></a>
### `LSP_INSTALLER`

The default installer pins the .NET 10 release of csharp-ls. Version 0.29.0
requires .NET 11, which prevents tool installation on a .NET 10 SDK. A private
SDK project gives class and namespace blocks the project context the server
requires. Authored projects keep their own framework and compiler settings.

The test profile discovers declared VSTest projects from saved XML. It
reuses managed sampling but starts a listener for the host selected by the
test runner. The normal application profile still launches the built executable.

The managed sampling recipe reuses the debugger's same-user process discovery.
The process list reports start times so the caller can distinguish a reused PID
from the runtime it selected. The collector attaches to the running process
and owns only its recording.

<storycode:copy id="f-e6a9a65f387a-LSP_INSTALLER">
/// Sample managed thread stacks from the application process launched by EventPipe.
pub(crate) const fn managed_profiler(extension: &'static str) -> ProjectProfiler {
    ProjectProfiler {
        manifest: ProfilerManifest::Extension(extension),
        label: ".NET sampling",
        collector: "dotnet-trace",
        argv: &["dotnet-trace", "collect", "--format", "Speedscope", "--output",
            "{root}/.hick-cache/profiles/{run}/trace.nettrace", "--", "dotnet"],
        version_argv: &["dotnet-trace", "--version"],
        export: None,
        format: "speedscope",
        report_name: "trace.speedscope.json",
        interrupt_collector_first: true,
        configurations: &["Debug", "Release"],
        program: ProfilerProgram::Build {
            frameworks: declared_launch_frameworks,
            artifact_argument: managed_profile_artifact,
        },
    }
}

pub(crate) const fn managed_test_profiler(extension: &'static str) -> ProjectProfiler {
    ProjectProfiler {
        label: ".NET test sampling",
        argv: &["dotnet-trace", "collect", "--diagnostic-port", "{diagnostic-port}",
            "--format", "Speedscope", "--output", "{root}/.hick-cache/profiles/{run}/trace.nettrace"],
        program: ProfilerProgram::VstestHost {
            supports: declares_vstest,
            frameworks: declared_launch_frameworks,
        },
        ..managed_profiler(extension)
    }
}

fn declares_vstest(source: &str) -> bool {
    roxmltree::Document::parse(source.trim_start_matches('\u{feff}')).is_ok_and(|xml| {
        xml.descendants().any(|node| {
            node.has_tag_name("IsTestProject") && node.text().is_some_and(|value| value.trim().eq_ignore_ascii_case("true"))
                || node.has_tag_name("PackageReference") && node.attribute("Include")
                    .is_some_and(|name| name.eq_ignore_ascii_case("Microsoft.NET.Test.Sdk"))
        })
    })
}

fn managed_profile_artifact(artifact: &std::path::Path) -> anyhow::Result<String> {
    anyhow::ensure!(
        artifact.with_extension("runtimeconfig.json").is_file(),
        "The selected profiling project must build a runnable .NET application"
    );
    artifact.to_str().map(str::to_owned)
        .ok_or_else(|| anyhow::anyhow!("Profiling artifact path must be UTF-8"))
}

pub(crate) const MANAGED_COVERAGE: Interface = Interface::TestCoverage(CoverageProvider::VstestCoverlet);

pub(crate) const MANAGED_PROCESS_ATTACH: Interface = Interface::ProcessAttach {
    adapter: "netcoredbg",
    pid_argument: "processId",
    discover: MANAGED_PROCESS_DISCOVERY,
};

const MANAGED_GC_EXPORT: ProfilerExport = ProfilerExport {
    argv: &["dotnet-gcdump", "report", "{recording}"],
    artifact_extension: "gcdump",
    recording_argument: |path| path.to_str().map(str::to_owned)
        .ok_or_else(|| anyhow::anyhow!("GC dump path must be UTF-8")),
};

pub(crate) const MANAGED_PROCESS_PROFILING: Interface = Interface::ProcessProfiling {
    label: ".NET",
    discover: MANAGED_PROCESS_DISCOVERY,
    profiles: &[ProcessProfiler {
        id: "cpu",
        label: "CPU samples",
        argv: &["dotnet-trace", "collect", "--process-id", "{pid}", "--format", "Speedscope",
            "--output", "{recording}"],
        version_argv: &["dotnet-trace", "--version"],
        collector: "dotnet-trace",
        format: "speedscope",
        report_name: "trace.speedscope.json",
        recording_name: "trace.nettrace",
        capture: ProcessCapture::Streaming,
    }, ProcessProfiler {
        id: "gc-heap",
        label: "Managed heap snapshot (full GC)",
        argv: &["dotnet-gcdump", "collect", "--process-id", "{pid}", "--timeout", "30",
            "--output", "{recording}"],
        version_argv: &["dotnet-gcdump", "--version"],
        collector: "dotnet-gcdump",
        format: "dotnet-heapstat",
        report_name: "heap.txt",
        recording_name: "heap.gcdump",
        capture: ProcessCapture::Snapshot(MANAGED_GC_EXPORT),
    }],
};

#[cfg(target_os = "linux")]
const MANAGED_PROCESS_DISCOVERY: Option<ProcessDiscovery> = Some(managed_processes);
#[cfg(not(target_os = "linux"))]
const MANAGED_PROCESS_DISCOVERY: Option<ProcessDiscovery> = None;

#[cfg(target_os = "linux")]
fn managed_processes(selected: Option<std::num::NonZeroU32>) -> std::io::Result<Vec<RunningProcess>> {
    linux_processes_with_runtime(selected, "libcoreclr.so")
}

/// CoreCLR projects in C#, F#, and Visual Basic share the same adapter and installation.
pub(crate) const MANAGED_DEBUGGER: Interface = Interface::Dap {
    candidates: &[DebugCandidate {
        adapter: "netcoredbg",
        launch_keys: crate::DebugLaunchKeys {
            just_my_code: Some("justMyCode"),
            stop_at_entry: Some("stopAtEntry"),
        },
        recipe: DebugRecipe::Binary {
            bin: "netcoredbg",
            args: &["--interpreter=vscode"],
        },
        transport: Transport::Stdio,
        hosted: false,
        launch: "{}",
        multi_session: false,
    }],
    project_dirs: &[".hick-cache/adapters/netcoredbg"],
    installer: Some(&DAP_INSTALLER),
};

pub(crate) const fn managed_build(project: &'static str, needs: &'static str) -> Interface {
    Interface::Build {
        recipe: crate::build::Build::Command {
            project,
            argv: &["dotnet", "build", "--nologo", "--configuration", "Debug"],
            artifact: "bin/Debug/*/*.dll",
            needs,
        },
    }
}

/// C# and Visual Basic share Roslyn's import organization service.
pub(crate) const fn managed_import_organizer(unused_diagnostic: Option<&'static str>) -> Interface {
    Interface::ImportOrganizer {
        unused_diagnostic,
        files: &[("Organizer.csproj", ORGANIZER_PROJECT), ("Program.cs", ORGANIZER_SOURCE)],
        argv: &["dotnet", "run", "--project", "Organizer.csproj", "--no-launch-profile", "--verbosity", "quiet"],
    }
}

// Use only the selected SDK's bundled Roslyn assemblies; the helper does
// not restore application dependencies or load the user's project.
const ORGANIZER_PROJECT: &str = r#"<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <TargetFramework>net$([System.Text.RegularExpressions.Regex]::Match($([System.IO.Path]::GetFileName($(MSBuildToolsPath))), '^[0-9]+')).0</TargetFramework>
    <OutputType>Exe</OutputType>
    <ImplicitUsings>enable</ImplicitUsings>
    <NuGetAudit>false</NuGetAudit>
    <RestoreSources>$(MSBuildThisFileDirectory)</RestoreSources>
    <FormatterPath>$(MSBuildToolsPath)/DotnetTools/dotnet-format</FormatterPath>
  </PropertyGroup>
  <ItemGroup>
    <Reference Include="$(FormatterPath)/Microsoft.CodeAnalysis.dll;$(FormatterPath)/Microsoft.CodeAnalysis.CSharp.dll;$(FormatterPath)/Microsoft.CodeAnalysis.Workspaces.dll;$(FormatterPath)/Microsoft.CodeAnalysis.CSharp.Workspaces.dll;$(FormatterPath)/Microsoft.CodeAnalysis.VisualBasic.dll;$(FormatterPath)/Microsoft.CodeAnalysis.VisualBasic.Workspaces.dll;$(FormatterPath)/System.Composition.*.dll;$(FormatterPath)/Humanizer.dll"/>
  </ItemGroup>
</Project>
"#;

const ORGANIZER_SOURCE: &str = r#"
using Microsoft.CodeAnalysis;
using Microsoft.CodeAnalysis.Formatting;
using Microsoft.CodeAnalysis.CSharp.Syntax;
using Microsoft.CodeAnalysis.Text;
using System.Text.Json;
using System.Text.Json.Serialization;

var source = SourceText.From(System.Text.Encoding.UTF8.GetString(await File.ReadAllBytesAsync("input.txt")));
using var workspace = new AdhocWorkspace();
var input = JsonSerializer.Deserialize<OrganizerInput>(await File.ReadAllTextAsync("style.json"))!;
var language = Path.GetExtension(input.Path).Equals(".vb", StringComparison.OrdinalIgnoreCase)
    ? LanguageNames.VisualBasic : LanguageNames.CSharp;
var project = workspace.AddProject("Hickory", language);
var solution = project.Solution;
foreach (var config in input.Configs)
{
    solution = solution.GetProject(project.Id)!
        .AddAnalyzerConfigDocument(".editorconfig", SourceText.From(config.Text), filePath: config.Path).Project.Solution;
}
var id = DocumentId.CreateNewId(project.Id);
var document = solution.AddDocument(id, Path.GetFileName(input.Path), source, filePath: input.Path).GetDocument(id)!;
var edited = document;
if (language == LanguageNames.CSharp && input.Unused.Length > 0)
{
    var root = (await document.GetSyntaxRootAsync())!;
    // A directive can have different uses in another conditional compilation.
    // Leave conditional files and project-wide global usings to the provider.
    if (!root.DescendantTrivia().Any(trivia => trivia.GetStructure() is ConditionalDirectiveTriviaSyntax))
    {
        var spans = input.Unused.Select(range =>
            new LinePositionSpan(new LinePosition(range.Start.Line, range.Start.Character),
                new LinePosition(range.End.Line, range.End.Character)))
            .Select(span => source.Lines.GetTextSpan(span)).ToHashSet();
        var removable = root.DescendantNodes().OfType<UsingDirectiveSyntax>()
            .Where(directive => spans.Contains(directive.Span) && directive.GlobalKeyword.RawKind == 0);
        edited = document.WithSyntaxRoot(root.RemoveNodes(removable, SyntaxRemoveOptions.KeepExteriorTrivia) ?? root);
    }
}
var organized = await Formatter.OrganizeImportsAsync(edited);
var changes = await organized.GetTextChangesAsync(document);
Console.Write(JsonSerializer.Serialize(changes.Select(change =>
{
    var span = source.Lines.GetLinePositionSpan(change.Span);
    return new
    {
        range = new
        {
            start = new { line = span.Start.Line, character = span.Start.Character },
            end = new { line = span.End.Line, character = span.End.Character },
        },
        newText = change.NewText,
    };
})));

record OrganizerInput([property: JsonPropertyName("path")] string Path,
    [property: JsonPropertyName("configs")] OrganizerConfig[] Configs,
    [property: JsonPropertyName("unused")] OrganizerRange[] Unused);
record OrganizerRange([property: JsonPropertyName("start")] OrganizerPosition Start,
    [property: JsonPropertyName("end")] OrganizerPosition End);
record OrganizerPosition([property: JsonPropertyName("line")] int Line,
    [property: JsonPropertyName("character")] int Character);
record OrganizerConfig([property: JsonPropertyName("path")] string Path,
    [property: JsonPropertyName("text")] string Text);
"#;

pub(crate) const DEFINITION_READING: crate::lsp_discovery::DefinitionReading =
    crate::lsp_discovery::DefinitionReading {
        language: "csharp",
        scheme: "csharp",
        request: "csharp/metadata",
        source_field: "source",
        title_field: "symbolName",
        experimental: || serde_json::json!({"csharp": {"metadataUris": true}}),
    };

pub(crate) const ANALYSIS_PROJECT: crate::lsp_discovery::StandaloneProject =
    crate::lsp_discovery::StandaloneProject {
        language: "csharp",
        extension: "csproj",
        file_name: "Hickory.Analysis.csproj",
        source_extensions: &["cs"],
        render: |_| r#"<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <TargetFramework>net10.0</TargetFramework>
  </PropertyGroup>
</Project>
"#.into(),
    };

const LSP_INSTALLER: Installer = Installer {
    language: "csharp",
    tool: "dotnet",
    package: "csharp-ls",
    // Three environment variables, and every one of them is what makes
    // this installable at all: `dotnet tool install` writes to
    // `$HOME/.nuget/packages` and `$HOME/.dotnet` by default, and the
    // installer sandbox makes ONLY the prefix writable. Redirected, the
    // whole install — tool, package cache, CLI state — lands in one
    // directory `hick init` already ignores.
    //
    // The telemetry opt-out is not incidental either. This product says
    // nothing to anyone; a tool it spawns on the user's behalf must not
    // be the exception, and the .NET CLI phones home on first run unless
    // told not to.
    command: "DOTNET_CLI_HOME={prefix}/dotnet DOTNET_CLI_TELEMETRY_OPTOUT=1                   NUGET_PACKAGES={prefix}/dotnet/nuget                   dotnet tool install --tool-path {prefix}/dotnet --allow-roll-forward --version 0.28.0 csharp-ls",
    // Why this and not OmniSharp, which discovery has always looked for:
    // OmniSharp ships as a per-platform release archive, so installing it
    // means picking a URL and a checksum, while csharp-ls is a `dotnet
    // tool` — one command, the SDK's own package path, and the SDK is
    // already there if you are writing C#. Both are MIT; a machine that
    // has OmniSharp keeps using it, because discovery prefers it.
    //
    // Not Microsoft's own Roslyn language server: it ships inside the C#
    // extension under a licence that permits use only with Microsoft's
    // editors, which is not something to install on someone's behalf.
    assets: &[],
    reason: "a Roslyn-based C# server that installs as a dotnet tool and uses the .NET 10 SDK or newer",
};
</storycode:copy>
<a id="f-e6a9a65f387a-DAP_INSTALLER"></a>
### `DAP_INSTALLER`

<storycode:copy id="f-e6a9a65f387a-DAP_INSTALLER">
static DAP_INSTALLER: Installer = Installer {
    language: "csharp",
    tool: "curl",
    package: "netcoredbg",
    // Nothing to run: an archive install has no setup script, so the
    // command is built from the matching asset below.
    command: "",
    assets: NETCOREDBG,
    // Samsung's, MIT, and the only option. Microsoft's `vsdbg` is
    // licensed for use only with Visual Studio and VS Code, which makes
    // it unavailable to this product rather than merely unchosen.
    reason: "the only MIT-licensed .NET debugger, and the one hick's C# support was built against",
};
</storycode:copy>
<a id="f-e6a9a65f387a-NETCOREDBG"></a>
### `NETCOREDBG`

netcoredbg 3.2.0-1092, pinned per platform.
Every archive unpacks to a `netcoredbg/` directory holding the binary and
its managed DLLs, which is why discovery looks for
`.hick-cache/adapters/netcoredbg/netcoredbg` rather than a `bin/`.
The checksums were taken from the four assets on 2026-08-27 by fetching
each one. Only `linux-x86_64` has been unpacked and run; the other three
are pinned bytes nobody here has executed, and the guarantee says so.
Bumping the version means replacing all four together — a mixed set would
install one release's binary against another's checksum and fail the
verification rather than do anything dangerous, which is the failure mode
worth having.

<storycode:copy id="f-e6a9a65f387a-NETCOREDBG">
/// netcoredbg 3.2.0-1092, pinned per platform.
///
/// Every archive unpacks to a `netcoredbg/` directory holding the binary and
/// its managed DLLs, which is why discovery looks for
/// `.hick-cache/adapters/netcoredbg/netcoredbg` rather than a `bin/`.
///
/// The checksums were taken from the four assets on 2026-08-27 by fetching
/// each one. Only `linux-x86_64` has been unpacked and run; the other three
/// are pinned bytes nobody here has executed, and the guarantee says so.
/// Bumping the version means replacing all four together — a mixed set would
/// install one release's binary against another's checksum and fail the
/// verification rather than do anything dangerous, which is the failure mode
/// worth having.
const NETCOREDBG: &[Asset] = &[
    Asset {
        os: "linux",
        arch: "x86_64",
        url: "https://github.com/Samsung/netcoredbg/releases/download/3.2.0-1092/netcoredbg-linux-amd64.tar.gz",
        sha256: "080eb3b2d2152465f599d3b33d1ee6e747794e11cc0a3773ec689f5e5f2c5afa",
        unpack: "tar",
        into: "",
    },
    Asset {
        os: "linux",
        arch: "aarch64",
        url: "https://github.com/Samsung/netcoredbg/releases/download/3.2.0-1092/netcoredbg-linux-arm64.tar.gz",
        sha256: "065ff49badec8a695dbea2de6ab6a330c774a191e426a217ab8cc05250627ccb",
        unpack: "tar",
        into: "",
    },
    Asset {
        os: "macos",
        arch: "aarch64",
        url: "https://github.com/Samsung/netcoredbg/releases/download/3.2.0-1092/netcoredbg-osx-arm64.zip",
        sha256: "f4fa33b3ff874910cc184b4bb3b9c56d0abdf5c6521cee0b144d7c6e4a6e59ea",
        unpack: "unzip",
        into: "",
    },
    Asset {
        os: "windows",
        arch: "x86_64",
        url: "https://github.com/Samsung/netcoredbg/releases/download/3.2.0-1092/netcoredbg-win64.zip",
        sha256: "3c410a45fa502415203a94fcb88654af65bf8e3dac158a5527a722e7a6b9274a",
        unpack: "unzip",
        into: "",
    },
];
</storycode:copy>
<a id="f-e6a9a65f387a-test_command"></a>
### `test_command`

Select one explicit project so an adjacent solution cannot broaden the declared project scope. If several project files share the source directory, refuse ambiguity rather than guessing ownership. Name filters remain runner substring selections, not confirmed case IDs.

The package reader shows direct references declared in the project file.
An omitted version can come from central package configuration. Preserve
authored version expressions and conditions so the display stays tied to
what the selected file actually declares. Read the default NuGet assets file
separately. Its recorded project path must match the selected manifest, and
its target labels preserve framework and runtime distinctions. An unavailable
assets file leaves the declared references readable.

To prepare a package change, find a unique ordinary reference and replace
only its node or version bytes. Adding a direct reference inserts an item
group. Keep the surrounding XML, encoding marker and line endings. The
provider returns a proposal to the editor for review before it becomes a
draft or a saved file. When central version declarations exist, follow the
nearest shared file from the project row and choose its own package action.
That action edits PackageVersion instead of adding a project-local pin.

The solution reader recognizes the two on-disk .NET solution formats.
SLNX supplies project paths as XML attributes. SLN uses quoted project
records, where a display name may contain a comma. Solution folders have no
buildable project path and do not create entries in the physical member list.
The legacy membership planner inserts a project block and its solution build
mappings. Read literal configuration and platform names from the newly added
project's saved source. Match each solution axis independently, using the first
authored project value if no name matches. This lets a solution's `Release|x64`
build select a project that calls its equivalent configuration `Production`.
A removal uses the entry's GUID to find the project block and its
configuration, folder and dependency rows. It returns a draft plan without
running MSBuild. The membership tests exercise CRLF and BOM preservation,
a comma in the project name, unrelated configuration rows and stale reviews.
An explicit Build uses the saved solution inspected by the editor. Confirm
each listed project still has an ordinary file before handing the solution
path to the SDK in a terminal. Read configuration and platform pairs from
the saved solution, and check the selected pair again before turning it
into SDK properties.

Run and Debug share the search for one owning project. Debug passes a typed
VSTest preparation plan to the engine with the ordinary project path and one
selected method. The test runner resolves the native identity after building.

Standalone C#, F# and Visual Basic projects share the solution's explicit
build command and compiler reports. The Projects reading lists unconditional
literal references and literal configuration choices. The engine validates
the same references recursively against the workspace before building.
The SDK default still evaluates imports, conditions and computed properties.
For reference edits, the Projects list shows actual dependencies, so a project
with no references has an empty list and can still build. The draft planner
uses XML ranges to preserve unrelated declarations. Add walks the same saved
literal dependency graph used to guard builds so it can catch a cycle before
review. Complex removals need a direct edit to the project file.

The NuGet Analyze choices inspect direct and transitive dependencies in the
already restored graph. Package vulnerabilities uses NuGet's configured audit
sources. Deprecated packages uses package feed metadata, which can include a
suggested replacement. The SDK prints each report in the terminal. Keeping
these checks separate from restore lets users inspect the graph on disk.

F# formatting uses the installed Fantomas tool and names ordinary saved files
from literal, unconditional Compile declarations. Explicit paths keep neighboring
projects and scratch files out of the check. Fantomas reports file-level
findings, so Problems opens the affected file at its first line.

<storycode:copy id="f-e6a9a65f387a-test_command">
/// Recognize an SDK executable without evaluating MSBuild during discovery.
pub fn declares_executable(source: &str) -> bool {
    let Ok(document) = roxmltree::Document::parse(source.trim_start_matches('\u{feff}')) else {
        return false;
    };
    let project = document.root_element();
    if !project.has_tag_name("Project") { return false; }
    let Some(sdk) = project.attribute("Sdk") else { return false; };
    let mut types = project.children().filter(|node| node.has_tag_name("PropertyGroup"))
        .flat_map(|node| node.children().filter(|property| property.has_tag_name("OutputType")));
    let Some(output) = types.next() else { return sdk == "Microsoft.NET.Sdk.Web"; };
    types.next().is_none() && output.attribute("Condition").is_none()
        && output.parent().is_some_and(|group| group.attribute("Condition").is_none())
        && matches!(output.text().map(str::trim), Some("Exe" | "WinExe"))
}

/// Read the explicit unconditional framework list without evaluating a project during discovery.
pub fn declared_launch_frameworks(source: &str) -> Vec<String> {
    let Ok(xml) = roxmltree::Document::parse(source.trim_start_matches('\u{feff}')) else {
        return vec![];
    };
    let groups = xml.root_element().children().filter(|node| node.has_tag_name("PropertyGroup"));
    let mut values = groups.flat_map(|group| group.children()).filter(|node| {
        node.has_tag_name("TargetFramework") || node.has_tag_name("TargetFrameworks")
    });
    let Some(value) = values.next() else { return vec![]; };
    if values.next().is_some() || !value.has_tag_name("TargetFrameworks")
        || value.attribute("Condition").is_some()
        || value.parent().is_some_and(|node| node.attribute("Condition").is_some())
    {
        return vec![];
    }
    let mut frameworks = Vec::new();
    for framework in value.text().unwrap_or("").split(';').map(str::trim).filter(|item| !item.is_empty()) {
        if !framework.starts_with(|c: char| c.is_ascii_alphanumeric())
            || !framework.bytes().all(|c| c.is_ascii_alphanumeric() || matches!(c, b'.' | b'-' | b'_'))
        {
            return vec![];
        }
        if !frameworks.iter().any(|other: &String| other.eq_ignore_ascii_case(framework)) {
            frameworks.push(framework.to_owned());
        }
    }
    frameworks
}

fn is_central_package_file(path: &std::path::Path) -> bool {
    path.file_name().is_some_and(|name| name == "Directory.Packages.props")
}

fn central_package_file(root: &std::path::Path, project: &std::path::Path) -> Option<std::path::PathBuf> {
    if is_central_package_file(project) {
        return None;
    }
    project.parent()?.ancestors().take_while(|folder| folder.starts_with(root))
        .map(|folder| folder.join("Directory.Packages.props"))
        .find(|candidate| std::fs::symlink_metadata(candidate).is_ok())
}

// Require explicit central management before offering a cross-file review.
// Projects with an override can still open and edit the shared file directly.
fn nuget_shared_review_enabled(project: &str, shared: &str) -> bool {
    fn settings(source: &str) -> Option<(usize, bool)> {
        let xml = roxmltree::Document::parse(source.trim_start_matches('\u{feff}')).ok()?;
        let root = xml.root_element();
        let mut count = 0;
        let mut enabled = false;
        for setting in root.descendants().filter(|node| node.has_tag_name("ManagePackageVersionsCentrally")) {
            count += 1;
            enabled = setting.text().is_some_and(|text| text.trim().eq_ignore_ascii_case("true"))
                && setting.attribute("Condition").is_none()
                && setting.parent().is_some_and(|group| group.has_tag_name("PropertyGroup")
                    && group.attribute("Condition").is_none() && group.parent() == Some(root));
        }
        Some((count, enabled))
    }
    settings(project) == Some((0, false)) && settings(shared) == Some((1, true))
}

fn package_restore_command(_: &Path, path: &Path, _: &str)
    -> anyhow::Result<Option<ManifestCommand>>
{
    if is_central_package_file(path) { return Ok(None) }
    restore_with_manifest(path, &["dotnet", "restore"]).map(Some)
}

fn package_updates_command(_: &Path, path: &Path, _: &str)
    -> anyhow::Result<Option<ManifestCommand>>
{
    if is_central_package_file(path) { return Ok(None); }
    restore_with_manifest(path, &["dotnet", "package", "list", "--outdated", "--include-transitive",
        "--no-restore", "--project"]).map(Some)
}

fn package_update_report_command(root: &Path, path: &Path, source: &str)
    -> anyhow::Result<Option<ManifestCommand>>
{
    Ok(package_updates_command(root, path, source)?.map(|mut command| {
        command.argv.extend(["--format", "json", "--output-version", "1"].map(str::to_owned));
        command.env.push(("DOTNET_NOLOGO".into(), "1".into()));
        command
    }))
}

fn read_package_update_report(project: &Path, bytes: &[u8]) -> anyhow::Result<Vec<PackageUpdate>> {
    #[derive(serde::Deserialize)]
    struct Report {
        version: u32,
        projects: Vec<Project>,
    }
    #[derive(serde::Deserialize)]
    struct Project {
        path: std::path::PathBuf,
        #[serde(default)]
        frameworks: Vec<Framework>,
    }
    #[derive(serde::Deserialize)]
    #[serde(rename_all = "camelCase")]
    struct Framework {
        framework: String,
        #[serde(default)]
        top_level_packages: Vec<Package>,
        #[serde(default)]
        transitive_packages: Vec<Package>,
    }
    #[derive(serde::Deserialize)]
    #[serde(rename_all = "camelCase")]
    struct Package {
        id: String,
        resolved_version: String,
        latest_version: String,
    }
    let report: Report = serde_json::from_slice(bytes)?;
    anyhow::ensure!(report.version == 1, "Unsupported NuGet update report version");
    let [listed] = report.projects.as_slice() else {
        anyhow::bail!("Expected a NuGet update report for exactly one project");
    };
    anyhow::ensure!(listed.path == project || listed.path.is_absolute()
        && listed.path.canonicalize().is_ok_and(|reported| reported == project),
        "NuGet reported a different project");
    let mut updates = Vec::new();
    for framework in &listed.frameworks {
        let packages = framework.top_level_packages.iter().map(|package| (package, false))
            .chain(framework.transitive_packages.iter().map(|package| (package, true)));
        for (package, transitive) in packages {
            updates.push(PackageUpdate {
                name: package.id.clone(),
                resolved: package.resolved_version.clone(),
                latest: package.latest_version.clone(),
                target: if transitive { format!("{} · Transitive", framework.framework) } else { framework.framework.clone() },
                case_sensitive_name: false,
                transitive,
                review_name: None,
                review_manifest: None,
            });
        }
    }
    Ok(updates)
}

fn package_element(path: &std::path::Path) -> &'static str {
    if is_central_package_file(path) { "PackageVersion" } else { "PackageReference" }
}

fn package_references(path: &std::path::Path, source: &str) -> anyhow::Result<Vec<ProjectPackage>> {
    let xml = roxmltree::Document::parse(source.trim_start_matches('\u{feff}'))?;
    let project = xml.root_element();
    anyhow::ensure!(project.tag_name().name() == "Project", "Expected an MSBuild Project root");
    let mut packages = Vec::new();
    let mut emitted_bytes = 0usize;
    for reference in project.descendants().filter(|node| node.tag_name().name() == package_element(path)) {
        if reference.ancestors().any(|node| node.tag_name().name() == "Target") {
            continue;
        }
        let Some(name) = reference.attribute("Include").filter(|value| !value.is_empty()) else { continue };
        let conditions: Vec<_> = reference.ancestors().filter_map(|node| match node.tag_name().name() {
            "Otherwise" => Some("Otherwise".to_owned()),
            _ => node.attribute("Condition").map(str::to_owned),
        }).collect();
        let mut versions = Vec::new();
        for field in ["VersionOverride", "Version"] {
            versions.extend(reference.children().filter(|node| node.tag_name().name() == field)
                .filter_map(|node| node.text().map(|value| (value.trim(), node.attribute("Condition")))));
            versions.extend(reference.attribute(field).map(|value| (value, None)));
        }
        if versions.is_empty() {
            versions.push(("", None));
        }
        for (version, condition) in versions {
            emitted_bytes += name.len() + version.len() + conditions.iter().map(String::len).sum::<usize>()
                + condition.map_or(0, str::len);
            anyhow::ensure!(emitted_bytes <= 2_097_152 && packages.len() < 4096,
                "Package declarations exceed the inspection limit");
            let mut conditions = conditions.clone();
            conditions.extend(condition.map(str::to_owned));
            packages.push(ProjectPackage {
                name: name.into(),
                requirement: (!version.is_empty()).then(|| version.into()),
                conditions,
            });
        }
    }
    Ok(packages)
}

fn edit_package_reference(
    root: &std::path::Path,
    path: &std::path::Path,
    source: &str,
    change: &PackageEdit,
) -> anyhow::Result<String> {
    use anyhow::{Context, ensure};
    let name = match change {
        PackageEdit::Set { name, .. } | PackageEdit::Remove { name } => name,
    };
    ensure!(!name.is_empty() && name.len() <= 100 &&
        name.bytes().all(|byte| byte.is_ascii_alphanumeric() || matches!(byte, b'.' | b'-' | b'_')),
        "Enter a literal NuGet package ID");
    let text = source.strip_prefix('\u{feff}').unwrap_or(source);
    let xml = roxmltree::Document::parse(text)?;
    let project = xml.root_element();
    ensure!(project.tag_name().name() == "Project", "Expected an MSBuild Project root");
    let element = package_element(path);
    let mut matches = project.descendants().filter(|node| node.tag_name().name() == element
        && node.attribute("Include").is_some_and(|value| value.eq_ignore_ascii_case(name)));
    let reference = matches.next();
    ensure!(matches.next().is_none(), "This package has multiple declarations. Review the project file directly.");
    if let Some(node) = reference {
        ensure!(
            node.parent().is_some_and(|group| group.tag_name().name() == "ItemGroup"
                && group.parent() == Some(project) && group.attribute("Condition").is_none())
                && node.attribute("Condition").is_none(),
            "Review conditional package declarations in the project file"
        );
    }
    let (range, replacement) = match change {
        PackageEdit::Remove { .. } => {
            let node = reference.context("The project does not declare that package")?;
            (node.range(), String::new())
        }
        PackageEdit::Set { version, .. } => {
            ensure!(!version.is_empty() && version.len() <= 100
                && version.bytes().any(|byte| byte.is_ascii_digit())
                && version.bytes().all(|byte| byte.is_ascii_alphanumeric() || matches!(byte, b'.' | b'-' | b'+')),
                "Enter a literal NuGet version such as 1.2.3");
            if !is_central_package_file(path) {
                ensure!(!project.descendants().any(|node| node.tag_name().name() == "ManagePackageVersionsCentrally")
                    && central_package_file(root, path).is_none(),
                    "Review the version in central package configuration");
            }
            if let Some(node) = reference {
                ensure!(node.attribute("VersionOverride").is_none()
                    && !node.children().any(|child| matches!(child.tag_name().name(), "VersionOverride" | "Version")),
                    "Review element-based or overridden versions in the project file");
                let attribute = node.attribute_node("Version")
                    .context("Review the inherited version in the project configuration")?;
                (attribute.range_value(), version.clone())
            } else {
                let newline = if text.contains("\r\n") { "\r\n" } else { "\n" };
                let group = format!("{newline}  <ItemGroup>{newline}    <{element} Include=\"{name}\" Version=\"{version}\" />{newline}  </ItemGroup>{newline}");
                let range = project.range();
                let tag = &text[range.clone()];
                if tag.ends_with("/>") {
                    (range.end - 2..range.end, format!(">{group}</Project>"))
                } else {
                    let close = tag.rfind("</").context("Project closing tag is unavailable")? + range.start;
                    (close..close, group)
                }
            }
        }
    };
    let mut after = text.to_owned();
    after.replace_range(range, &replacement);
    roxmltree::Document::parse(&after).context("The proposed project XML is invalid")?;
    Ok(format!("{}{after}", &source[..source.len() - text.len()]))
}

fn nuget_assets_path(root: &Path, project: &Path) -> anyhow::Result<std::path::PathBuf> {
    use anyhow::{Context, ensure};
    use std::io::Read;
    let directory = project.parent().context("The project directory is unavailable")?;
    // MSBuild automatically imports the nearest Directory.Build.props.
    for ancestor in directory.ancestors().take_while(|path| path.starts_with(root)) {
        let props = ancestor.join("Directory.Build.props");
        let metadata = match std::fs::symlink_metadata(&props) {
            Ok(metadata) => metadata,
            Err(error) if error.kind() == std::io::ErrorKind::NotFound => continue,
            Err(error) => return Err(error.into()),
        };
        ensure!(metadata.is_file() && !metadata.file_type().is_symlink() && props.canonicalize()? == props,
            "NuGet restore path settings must be an ordinary workspace file");
        const LIMIT: u64 = 1024 * 1024;
        let mut source = String::new();
        std::fs::File::open(&props)?.take(LIMIT + 1).read_to_string(&mut source)?;
        ensure!(source.len() as u64 <= LIMIT, "NuGet restore path settings exceed the inspection limit");
        let document = managed_project_root(&source)?;
        let properties = document.root_element().children().filter(|node| node.has_tag_name("PropertyGroup"))
            .flat_map(|group| group.children()).filter(roxmltree::Node::is_element);
        let setting = |name: &str| -> anyhow::Result<Option<&str>> {
            let mut matching = properties.clone().filter(|node| node.tag_name().name().eq_ignore_ascii_case(name));
            let Some(property) = matching.next_back() else { return Ok(None) };
            ensure!(property.attribute("Condition").is_none()
                && property.parent().is_some_and(|group| group.attribute("Condition").is_none()),
                "NuGet restore path depends on an MSBuild condition");
            Ok(property.text().map(str::trim).filter(|value| !value.is_empty()))
        };
        for name in ["MSBuildProjectExtensionsPath", "BaseIntermediateOutputPath"] {
            if let Some(configured) = setting(name)? {
                return resolve_nuget_assets_path(root, project, directory, ancestor, configured);
            }
        }

        let flag = |name, default| match setting(name)? {
            None => Ok(default),
            Some(value) if value.eq_ignore_ascii_case("true") => Ok(true),
            Some(value) if value.eq_ignore_ascii_case("false") => Ok(false),
            _ => anyhow::bail!("NuGet restore path depends on an unevaluated {name} setting"),
        };
        let artifacts = setting("ArtifactsPath")?;
        if flag("UseArtifactsOutput", artifacts.is_some())? && flag("UseArtifactsIntermediateOutput", true)? {
            let artifacts = artifacts.unwrap_or("$(MSBuildThisFileDirectory)artifacts");
            let mut intermediate = format!("{}/obj", artifacts.trim_end_matches(['/', '\\']));
            if flag("IncludeProjectNameInArtifactsPaths", true)? {
                let name = setting("ArtifactsProjectName")?.unwrap_or("$(MSBuildProjectName)");
                ensure!(!name.contains(['/', '\\']) && !matches!(name, "." | ".."),
                    "The artifacts project name must be one directory component");
                intermediate.push('/');
                intermediate.push_str(name);
            }
            return resolve_nuget_assets_path(root, project, directory, ancestor, &intermediate);
        }
        break;
    }
    Ok(directory.join("obj/project.assets.json"))
}

fn resolve_nuget_assets_path(
    root: &Path, project: &Path, directory: &Path, props_directory: &Path, configured: &str,
) -> anyhow::Result<std::path::PathBuf> {
    use anyhow::{Context, ensure};
    use std::sync::LazyLock;
    static PROJECT_NAME: LazyLock<regex_lite::Regex> = LazyLock::new(||
        regex_lite::Regex::new(r"(?i)\$\(MSBuildProjectName\)").expect("valid reserved property pattern"));
    ensure!(!configured.is_empty() && configured.len() <= 4096, "Invalid NuGet restore path");
    let strip_anchor = |prefix: &str| configured.get(..prefix.len())
        .filter(|part| part.eq_ignore_ascii_case(prefix)).map(|_| &configured[prefix.len()..]);
    let (base, suffix) = if let Some(suffix) = strip_anchor("$(MSBuildThisFileDirectory)") {
        (props_directory, suffix.trim_start_matches(['/', '\\']))
    } else if let Some(suffix) = strip_anchor("$(MSBuildProjectDirectory)") {
        ensure!(suffix.is_empty() || suffix.starts_with(['/', '\\']),
            "Use the project directory property as a full path component");
        (directory, suffix.trim_start_matches(['/', '\\']))
    } else {
        (directory, configured)
    };
    let stem = project.file_stem().and_then(|name| name.to_str()).context("Invalid project name")?;
    let path = PROJECT_NAME.replace_all(suffix, regex_lite::NoExpand(stem));
    ensure!(!path.starts_with(['/', '\\']) && path.len() <= 4096
        && !path.chars().any(|ch| ch.is_control() || ":$%@*?;<>|\"".contains(ch)),
        "NuGet restore path must resolve within the workspace without evaluating MSBuild");
    let mut assets = base.to_owned();
    let mut descended = false;
    for segment in path.split(['/', '\\']) {
        match segment {
            "" | "." => {}
            ".." => {
                ensure!(!descended && assets != root && assets.pop(),
                    "NuGet restore path must stay within the workspace");
            }
            segment => {
                descended = true;
                assets.push(segment);
            }
        }
    }
    Ok(assets.join("project.assets.json"))
}

fn restored_packages(
    root: &std::path::Path, project: &std::path::Path, _: &str,
) -> anyhow::Result<Option<(std::path::PathBuf, Vec<ResolvedPackage>)>> {
    use std::io::Read;
    use anyhow::Context;
    let assets = nuget_assets_path(root, project)?;
    let metadata = match std::fs::symlink_metadata(&assets) {
        Ok(metadata) => metadata,
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => return Ok(None),
        Err(error) => return Err(error.into()),
    };
    anyhow::ensure!(metadata.is_file() && !metadata.file_type().is_symlink() && assets.canonicalize()? == assets,
        "Restore output must be an ordinary workspace file");
    const LIMIT: u64 = 32 * 1024 * 1024;
    let mut contents = Vec::new();
    std::fs::File::open(&assets)?.take(LIMIT + 1).read_to_end(&mut contents)?;
    anyhow::ensure!(contents.len() as u64 <= LIMIT, "Restore output exceeds the inspection limit");
    let report: serde_json::Value = serde_json::from_slice(&contents).context("Invalid NuGet restore output")?;
    let owner = report.pointer("/project/restore/projectPath").and_then(serde_json::Value::as_str)
        .map(std::path::Path::new);
    anyhow::ensure!(owner == Some(project), "Restore output belongs to a different project");
    let targets = report["targets"].as_object().context("Restore output has no target inventory")?;
    let mut packages = Vec::new();
    let mut emitted_bytes = 0;
    let mut emitted_edges = 0;
    for (target, entries) in targets {
        let framework = target.split_once('/').map_or(target.as_str(), |(framework, _)| framework);
        // A runtime-qualified target uses the base framework's root dependencies.
        // Without a matching framework record, package depth is unknown.
        let direct_names = report["project"]["frameworks"][framework].as_object().and_then(|row| {
            let Some(dependencies) = row.get("dependencies") else {
                return Some(std::collections::HashSet::new());
            };
            Some(dependencies.as_object()?.keys().map(|name| name.to_ascii_lowercase()).collect::<std::collections::HashSet<_>>())
        });
        let mut resolved_names = std::collections::HashMap::new();
        let mut resolved_rows = Vec::new();
        for (identity, details) in entries.as_object().context("Invalid restore target inventory")? {
            if details["type"].as_str() != Some("package") {
                continue;
            }
            let (name, version) = identity.split_once('/').filter(|(name, version)| {
                !name.is_empty() && !version.is_empty() && !version.contains('/')
            }).context("Invalid resolved NuGet package identity")?;
            emitted_bytes += name.len() + version.len() + target.len();
            anyhow::ensure!(packages.len() + resolved_rows.len() < 20_000 && emitted_bytes <= 8 * 1024 * 1024,
                "Resolved packages exceed the inspection limit");
            resolved_rows.push((name, version, details));
            resolved_names.entry(name.to_ascii_lowercase())
                .and_modify(|entry| *entry = None).or_insert(Some((name, version)));
        }
        for (name, version, details) in resolved_rows {
            let mut dependencies = Vec::new();
            if let Some(declared) = details.get("dependencies") {
                for (dependency, requirement) in declared.as_object().context("Invalid restored dependency list")? {
                    let requirement = requirement.as_str().context("Invalid restored dependency requirement")?;
                    let resolved = resolved_names.get(&dependency.to_ascii_lowercase()).copied().flatten();
                    let dependency_name = resolved.map_or(dependency.as_str(), |(name, _)| name);
                    let dependency_version = resolved.map(|(_, version)| version);
                    emitted_bytes += dependency_name.len() + requirement.len() + dependency_version.map_or(0, str::len);
                    emitted_edges += 1;
                    anyhow::ensure!(emitted_edges <= 100_000 && emitted_bytes <= 8 * 1024 * 1024,
                        "Resolved package dependencies exceed the inspection limit");
                    dependencies.push(crate::ResolvedPackageDependency {
                        name: dependency_name.into(), requirement: Some(requirement.into()),
                        version: dependency_version.map(str::to_owned), source: None,
                    });
                }
            }
            packages.push(ResolvedPackage {
                direct: direct_names.as_ref().map(|names| names.contains(&name.to_ascii_lowercase())),
                name: name.into(), version: version.into(), target: Some(target.into()), source: None, dependencies: Some(dependencies),
            });
        }
    }
    Ok(Some((assets, packages)))
}

fn solution_configurations(extension: &str, source: &str) -> anyhow::Result<Vec<ProjectBuildConfiguration>> {
    let mut rows = Vec::new();
    if extension == "slnx" {
        let xml = roxmltree::Document::parse(source.trim_start_matches('\u{feff}'))?;
        let section = xml.root_element().children().find(|node| node.has_tag_name("Configurations"));
        let names = |tag| -> Vec<&str> {
            section.into_iter().flat_map(|node| node.children())
                .filter(|node| node.has_tag_name(tag)).filter_map(|node| node.attribute("Name")).collect()
        };
        let mut configurations = names("BuildType");
        let mut platforms = names("Platform");
        if configurations.is_empty() { configurations.extend(["Debug", "Release"]); }
        if platforms.is_empty() { platforms.push("Any CPU"); }
        anyhow::ensure!(configurations.len().saturating_mul(platforms.len()) <= 1024,
            "The solution declares too many build configurations");
        for configuration in configurations {
            for platform in &platforms {
                rows.push(ProjectBuildConfiguration { configuration: configuration.into(), platform: (*platform).into(), framework: None });
            }
        }
    } else {
        for line in source.lines().map(str::trim)
            .skip_while(|line| !line.starts_with("GlobalSection(SolutionConfigurationPlatforms)"))
            .skip(1).take_while(|line| *line != "EndGlobalSection")
        {
            if let Some((identity, _)) = line.split_once('=')
                && let Some((configuration, platform)) = identity.trim().split_once('|')
            {
                anyhow::ensure!(rows.len() < 1024, "The solution declares too many build configurations");
                rows.push(ProjectBuildConfiguration { configuration: configuration.into(), platform: platform.into(), framework: None });
            }
        }
    }
    Ok(literal_managed_configurations(rows))
}

fn valid_managed_configuration_name(name: &str) -> bool {
    !name.is_empty() && name.len() <= 128
        && name.chars().all(|character| character.is_alphanumeric() || matches!(character, ' ' | '-' | '_' | '.'))
}

fn literal_managed_configurations(mut rows: Vec<ProjectBuildConfiguration>) -> Vec<ProjectBuildConfiguration> {
    // MSBuild interprets delimiters inside property values.
    rows.retain(|row| valid_managed_configuration_name(&row.configuration)
        && valid_managed_configuration_name(&row.platform));
    let mut known = std::collections::BTreeSet::new();
    rows.retain(|row| known.insert((row.configuration.clone(), row.platform.clone(), row.framework.clone())));
    rows
}

fn is_solution_extension(extension: &str) -> bool {
    matches!(extension, "sln" | "slnx")
}

const DOTNET_AUDIT_PLATFORM: &str = "NuGet (SDK)";
const DOTNET_AUDIT_MODES: [(&str, &str); 2] = [
    ("Package vulnerabilities", "--vulnerable"),
    ("Deprecated packages", "--deprecated"),
];
const FANTOMAS_PLATFORM: &str = "Fantomas (tool)";
const FANTOMAS_LABEL: &str = "F# formatting";
const DOTNET_FORMAT_PLATFORM: &str = "dotnet format (SDK)";
const DOTNET_FORMAT_MODES: [(&str, &str); 3] = [
    ("Whitespace", "whitespace"),
    ("Code style", "style"),
    ("Analyzer fixes", "analyzers"),
];

fn dotnet_membership_configurations(root: &Path, path: &Path, source: &str) -> anyhow::Result<Vec<ProjectBuildConfiguration>> {
    let extension = manifest_extension(path);
    if extension == "slnf" {
        let solution = read_filtered_solution(root, path, source)?;
        return solution_configurations(manifest_extension(&solution.path), &solution.source);
    }
    dotnet_build_configurations(extension, source)
}

fn dotnet_build_configurations(extension: &str, source: &str) -> anyhow::Result<Vec<ProjectBuildConfiguration>> {
    if is_solution_extension(extension) { solution_configurations(extension, source) }
    else { managed_project_configurations(extension, source) }
}

fn dotnet_analyze_configurations(root: &Path, path: &Path, source: &str) -> anyhow::Result<Vec<ProjectBuildConfiguration>> {
    let mut choices = dotnet_membership_configurations(root, path, source)?;
    let extension = manifest_extension(path);
    let members = match extension {
        "slnf" => solution_filter_members(root, path, source)?,
        extension if is_solution_extension(extension) => solution_members(extension, source)?,
        _ => Vec::new(),
    };
    let has_project = |supports: fn(&str) -> bool| {
        supports(extension) || members.iter().any(|member| supports(manifest_extension(Path::new(member))))
    };
    if has_project(|extension| matches!(extension, "csproj" | "vbproj")) {
        // Parentheses are excluded from literal MSBuild platform names, so
        // the action's SDK label cannot collide with an authored platform.
        choices.extend(DOTNET_FORMAT_MODES.map(|(label, _)| ProjectBuildConfiguration {
            configuration: label.into(), platform: DOTNET_FORMAT_PLATFORM.into(), framework: None,
        }));
    }
    if has_project(|extension| extension == "fsproj") {
        choices.push(ProjectBuildConfiguration {
            configuration: FANTOMAS_LABEL.into(), platform: FANTOMAS_PLATFORM.into(), framework: None,
        });
    }
    choices.extend(DOTNET_AUDIT_MODES.map(|(label, _)| ProjectBuildConfiguration {
        configuration: label.into(), platform: DOTNET_AUDIT_PLATFORM.into(), framework: None,
    }));
    Ok(choices)
}

fn managed_project_root(source: &str) -> anyhow::Result<roxmltree::Document<'_>> {
    let document = roxmltree::Document::parse(source.trim_start_matches('\u{feff}'))?;
    anyhow::ensure!(document.root_element().has_tag_name("Project"), "Expected an MSBuild project element");
    Ok(document)
}

fn literal_managed_properties<'a, 'input: 'a>(
    project: roxmltree::Node<'a, 'input>, tag: &str, defaults: &[&'a str],
) -> Vec<&'a str> {
    project.children().filter(|node| node.has_tag_name("PropertyGroup") && node.attribute("Condition").is_none())
        .flat_map(|group| group.children())
        .filter(|node| node.has_tag_name(tag) && node.attribute("Condition").is_none())
        .filter_map(|node| node.text()).last()
        .map(|text| text.split(';').map(str::trim).collect())
        .unwrap_or_else(|| defaults.to_vec())
}

/// Read authored launch configuration names without evaluating MSBuild.
pub fn declared_launch_configurations(source: &str) -> Vec<String> {
    declared_launch_names(source, "Configurations")
}

pub fn declared_launch_platforms(source: &str) -> Vec<String> {
    declared_launch_names(source, "Platforms")
}

fn declared_launch_names(source: &str, property: &str) -> Vec<String> {
    let Ok(document) = managed_project_root(source) else { return vec![]; };
    let mut seen = std::collections::BTreeSet::new();
    literal_managed_properties(document.root_element(), property, &[])
        .into_iter().filter(|name| valid_managed_configuration_name(name) && seen.insert(name.to_lowercase()))
        .map(str::to_owned).collect()
}

fn managed_project_configurations(_: &str, source: &str) -> anyhow::Result<Vec<ProjectBuildConfiguration>> {
    let document = managed_project_root(source)?;
    let project = document.root_element();
    let configurations = literal_managed_properties(project, "Configurations", &["Debug", "Release"]);
    let platforms = literal_managed_properties(project, "Platforms", &["AnyCPU"]);
    let frameworks = declared_launch_frameworks(source);
    anyhow::ensure!(configurations.len().saturating_mul(platforms.len())
        .saturating_mul(frameworks.len() + 1) <= 1024, "The project declares too many build combinations");
    let mut rows = Vec::new();
    for configuration in configurations {
        for platform in &platforms {
            let all = ProjectBuildConfiguration { configuration: configuration.into(), platform: (*platform).into(), framework: None };
            rows.push(all.clone());
            rows.extend(frameworks.iter().map(|framework| ProjectBuildConfiguration {
                framework: Some(framework.clone()), ..all.clone()
            }));
        }
    }
    Ok(literal_managed_configurations(rows))
}

fn managed_project_references(source: &str) -> anyhow::Result<Vec<String>> {
    let document = managed_project_root(source)?;
    let mut references = std::collections::BTreeSet::new();
    let project = document.root_element();
    let namespace = project.tag_name().namespace();
    for include in project.children()
        .filter(|node| node.has_tag_name("ItemGroup") && node.tag_name().namespace() == namespace
            && node.attribute("Condition").is_none())
        .flat_map(|group| group.children())
        .filter(|node| node.has_tag_name("ProjectReference") && node.tag_name().namespace() == namespace
            && node.attribute("Condition").is_none())
        .filter_map(|node| node.attribute("Include"))
    {
        for entry in include.split(';').map(str::trim).filter(|entry| literal_managed_reference_path(entry)) {
            references.insert(entry.to_owned());
            anyhow::ensure!(references.len() <= 512, "Too many .NET project references");
        }
    }
    Ok(references.into_iter().collect())
}

fn literal_managed_reference_path(path: &str) -> bool {
    !path.is_empty() && !path.contains("$(") && !path.contains("@(") && !path.contains(['%', '*', '?'])
}

// Reference edits use the same literal path rules as the Projects reading.
// Retain namespace prefixes and XML bytes outside the selected declaration.
fn edit_managed_project_references(
    root: &Path, manifest: &Path, source: &str, change: ProjectMembershipChange<'_>,
) -> anyhow::Result<String> {
    use anyhow::Context;
    let member = change.member();
    let parent = manifest.parent().unwrap_or_else(|| Path::new(""));
    let text = source.trim_start_matches('\u{feff}');
    let document = managed_project_root(text)?;
    let project = document.root_element();
    let namespace = project.tag_name().namespace();
    let mut matches = project.descendants().filter(|node| {
        node.has_tag_name("ProjectReference") && node.tag_name().namespace() == namespace
            && node.attribute("Include").is_some_and(|include| {
                include.split(';').map(str::trim).filter(|path| literal_managed_reference_path(path))
                    .any(|path| project_member_path(parent, path).is_ok_and(|path| path.eq_ignore_ascii_case(member)))
            })
    });
    let existing = matches.next();
    anyhow::ensure!(matches.next().is_none(), "This reference has multiple declarations. Review the project file directly.");

    let mut revised = text.to_owned();
    match change {
        ProjectMembershipChange::Add { project_source, .. } => {
            anyhow::ensure!(existing.is_none(), "The project already declares this reference");
            anyhow::ensure!(matches!(manifest_extension(Path::new(member)), "csproj" | "fsproj" | "vbproj"),
                "Choose an existing C#, F#, or Visual Basic project manifest");
            anyhow::ensure!(!manifest.to_str().is_some_and(|path| path.eq_ignore_ascii_case(member)),
                "A project cannot reference itself");
            let path = manifest_relative_member(parent, member);
            anyhow::ensure!(literal_managed_reference_path(&path) && !path.contains(';') && !path.chars().any(char::is_control),
                "The project path cannot be expressed as a single literal MSBuild reference");
            let visited = check_project_build_members(root, &root.join(member), project_source,
                |_, _, source| managed_project_references(source))?;
            anyhow::ensure!(!visited.contains(&root.join(manifest)), "This reference would create a project cycle");

            let range = project.range();
            let qualified = text[range.start + 1..].split(|ch: char| ch.is_whitespace() || matches!(ch, '/' | '>'))
                .next().context("Missing Project element name")?;
            let prefix = qualified.split_once(':').map_or(String::new(), |(prefix, _)| format!("{prefix}:"));
            let newline = if text.contains("\r\n") { "\r\n" } else { "\n" };
            let escaped = escape_xml_path(&path);
            let group = format!("  <{prefix}ItemGroup>{newline}    <{prefix}ProjectReference Include=\"{escaped}\" />{newline}  </{prefix}ItemGroup>{newline}");
            if text[range.clone()].ends_with("/>") {
                revised.replace_range(range.end - 2..range.end, &format!(">{newline}{group}</{qualified}>"));
            } else {
                let close = text[range].rfind("</").context("Missing Project closing tag")? + project.range().start;
                let line_start = text[..close].rfind('\n').map_or(0, |offset| offset + 1);
                if text[line_start..close].trim().is_empty() {
                    revised.insert_str(line_start, &group);
                } else {
                    revised.insert_str(close, &format!("{newline}{group}"));
                }
            }
        }
        ProjectMembershipChange::Remove { .. } => {
            let node = existing.context("The project does not declare this reference")?;
            anyhow::ensure!(node.parent().is_some_and(|group| {
                group.has_tag_name("ItemGroup") && group.tag_name().namespace() == namespace
                    && group.parent() == Some(project)
                    && group.attribute("Condition").is_none()
            }) && node.attribute("Condition").is_none()
                && node.attribute("Include").is_some_and(|path| !path.contains(';')),
                "Review conditional or multi-path references in the project file");
            revised.replace_range(whole_source_line(text, node.range()), "");
        }
    }
    Ok(format!("{}{revised}", &source[..source.len() - text.len()]))
}

fn build_managed_project_command(
    root: &Path, path: &Path, source: &str, configuration: Option<&ProjectBuildConfiguration>, operation: ProjectBuildOperation,
) -> anyhow::Result<ManifestCommand> {
    if !is_solution_extension(manifest_extension(path)) {
        check_project_build_members(root, path, source, |root, file, text| {
            if manifest_extension(file) == "slnf" { solution_filter_members(root, file, text) }
            else { managed_project_references(text) }
        })?;
    }
    if operation == ProjectBuildOperation::Analyze && configuration.is_some_and(|choice|
        choice.platform == FANTOMAS_PLATFORM && choice.configuration == FANTOMAS_LABEL)
    {
        return check_fsharp_formatting(root, path, source);
    }
    build_dotnet_manifest(root, path, configuration, operation)
}

// With GenerateFullPaths disabled, MSBuild reports locations relative to
// the project named after the diagnostic. A solution can contain two files
// with the same name, so resolve a project-relative origin before returning
// it to the common workspace/source verification step.
fn solution_build_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    use std::sync::LazyLock;
    static ANSI: LazyLock<regex_lite::Regex> = LazyLock::new(|| {
        regex_lite::Regex::new(r"\x1b(?:\[[0-?]*[ -/]*[@-~]|[=>])").expect("valid terminal control pattern")
    });
    static RECORD: LazyLock<regex_lite::Regex> = LazyLock::new(|| {
        regex_lite::Regex::new(
            r"^(.+)\(([0-9]+)(?:,([0-9]+)(?:,([0-9]+),([0-9]+))?)?\) *: *(error|warning|info) +([A-Z][A-Z0-9]*[0-9]|WHITESPACE) *: *(.+)$",
        ).expect("valid MSBuild compiler line pattern")
    });
    let mut seen = std::collections::BTreeSet::new();
    let mut rows = Vec::new();
    for line in output.lines().filter(|line| line.len() <= 8192) {
        let line = ANSI.replace_all(line, "");
        let finding = line.trim().strip_suffix(" needs formatting")
            .or_else(|| line.trim().strip_prefix("! ")?.strip_suffix(" needs formatting."));
        if let Some(path) = finding.filter(|path| {
            let path = Path::new(path);
            path.is_absolute() && is_fsharp_format_source(path)
        }) {
            let row = BuildDiagnostic {
                path: path.into(), line: 1, column: 1, column_unit: BuildColumnUnit::Utf16, end: None,
                severity: "info".into(), code: "Fantomas".into(),
                message: "F# file needs formatting.".into(),
            };
            if seen.insert(row.clone()) { rows.push(row); }
            if rows.len() == 512 { break; }
            continue;
        }
        let Some(record) = RECORD.captures(line.trim()) else { continue };
        let (Ok(line), Ok(column)) = (record[2].parse::<u32>(),
            record.get(3).map_or(Ok(1), |column| column.as_str().parse::<u32>())) else { continue };
        if line == 0 || column == 0 { continue; }
        let message = &record[8];
        let origin = Path::new(&record[1]);
        let reporting_dir = message.rsplit_once(" [")
            .and_then(|(_, suffix)| suffix.strip_suffix(']'))
            .map(|project| project.split_once("::TargetFramework=").map_or(project, |(path, _)| path))
            .map(Path::new)
            .filter(|project| project.is_absolute() && project.extension().and_then(|ext| ext.to_str())
                .is_some_and(|ext| ext.to_ascii_lowercase().ends_with("proj")))
            .and_then(Path::parent);
        let path = match reporting_dir.filter(|_| origin.is_relative()) {
            Some(directory) => directory.join(origin),
            None => origin.to_owned(),
        };
        let Some(path) = path.to_str() else { continue };
        let end = record.get(4).zip(record.get(5)).and_then(|(end_line, end_column)| {
            Some(crate::BuildDiagnosticEnd::Position {
                line: end_line.as_str().parse().ok()?,
                column: end_column.as_str().parse().ok()?,
            })
        });
        let row = BuildDiagnostic { path: path.into(), line, column, column_unit: BuildColumnUnit::Utf16, end,
            severity: record[6].into(), code: record[7].into(), message: message.into() };
        if seen.insert(row.clone()) {
            rows.push(row);
        }
        if rows.len() == 512 { break; }
    }
    rows
}

fn uses_microsoft_testing_platform(root: &Path, directory: &Path) -> anyhow::Result<bool> {
    for ancestor in directory.ancestors().take_while(|path| path.starts_with(root)) {
        let settings = ancestor.join("global.json");
        match std::fs::symlink_metadata(&settings) {
            Ok(_) => {
                let (_, source) = read_project_manifest(root, settings.strip_prefix(root)?)?;
                let settings: serde_json::Value =
                    serde_json::from_str(&strip_jsonc(source.trim_start_matches('\u{feff}')))
                        .map_err(|error| anyhow::anyhow!("Could not read .NET test settings in global.json: {error}"))?;
                return Ok(settings.pointer("/test/runner").and_then(|value| value.as_str())
                    .is_some_and(|runner| runner.eq_ignore_ascii_case("Microsoft.Testing.Platform")));
            }
            Err(error) if error.kind() == std::io::ErrorKind::NotFound => continue,
            Err(error) => return Err(error.into()),
        }
    }
    Ok(false)
}

fn check_fsharp_formatting(root: &Path, path: &Path, source: &str) -> anyhow::Result<ManifestCommand> {
    use anyhow::{Context, ensure};

    let cwd = path.parent().context("Missing F# project directory")?;
    let directory = cwd.strip_prefix(root)?;
    let extension = manifest_extension(path);
    let projects = if matches!(extension, "sln" | "slnx" | "slnf") {
        let members = if extension == "slnf" {
            solution_filter_members(root, path, source)?
        } else {
            solution_members(extension, source)?
        };
        members.into_iter().filter(|entry| manifest_extension(Path::new(entry)) == "fsproj")
            .map(|entry| {
                let relative = project_member_path(directory, &entry)?;
                read_project_manifest(root, Path::new(&relative))
            })
            .collect::<anyhow::Result<Vec<_>>>()?
    } else {
        vec![(path.strip_prefix(root)?.to_owned(), source.to_owned())]
    };
    let mut files = std::collections::BTreeSet::new();
    for (project, source) in projects {
        let directory = project.parent().context("Missing F# project directory")?;
        let document = managed_project_root(&source)?;
        let groups = document.root_element().children()
            .filter(|node| node.has_tag_name("ItemGroup") && node.attribute("Condition").is_none());
        for item in groups.flat_map(|group| group.children())
            .filter(|node| node.has_tag_name("Compile") && node.attribute("Condition").is_none())
        {
            let Some(entry) = item.attribute("Include").filter(|entry| !entry.is_empty() &&
                !entry.contains(['*', '?', '%', '$', '@', ';']) &&
                is_fsharp_format_source(Path::new(entry))) else { continue };
            let file = root.join(project_member_path(directory, entry)?);
            ensure!(file.is_file() && file.canonicalize()? == file,
                "F# formatting requires an ordinary saved source file in the workspace: {}", file.display());
            files.insert(file.to_str().context("The F# source path is not UTF-8")?.to_owned());
            ensure!(files.len() <= 512, "F# formatting exceeds the saved source file limit");
        }
    }
    ensure!(!files.is_empty(), "No literal F# Compile files are available for formatting");
    let argv = ["dotnet", "fantomas", "--check"].map(str::to_owned)
        .into_iter().chain(files).collect();
    Ok((cwd.to_owned(), argv).into())
}

fn is_fsharp_format_source(path: &Path) -> bool {
    matches!(manifest_extension(path), "fs" | "fsi" | "fsx")
}

fn build_dotnet_manifest(root: &Path, path: &Path, configuration: Option<&ProjectBuildConfiguration>, operation: ProjectBuildOperation) -> anyhow::Result<ManifestCommand> {
    let cwd = path.parent().ok_or_else(|| anyhow::anyhow!("Missing .NET build directory"))?.to_owned();
    if let Some(choice) = configuration.filter(|choice|
        operation == ProjectBuildOperation::Analyze && choice.platform == DOTNET_FORMAT_PLATFORM)
    {
        let subcommand = DOTNET_FORMAT_MODES.into_iter()
            .find_map(|(label, mode)| (label == choice.configuration).then_some(mode))
            .ok_or_else(|| anyhow::anyhow!("Choose a supported .NET formatting check"))?;
        let manifest = path.to_str().ok_or_else(|| anyhow::anyhow!("The .NET format manifest path is not UTF-8"))?;
        let mut argv = ["dotnet", "format", subcommand, manifest, "--verify-no-changes", "--no-restore"]
            .map(str::to_owned).to_vec();
        if matches!(subcommand, "style" | "analyzers") { argv.extend(["--severity".into(), "info".into()]); }
        return Ok((cwd, argv).into());
    }
    if let Some(choice) = configuration.filter(|choice|
        operation == ProjectBuildOperation::Analyze && choice.platform == DOTNET_AUDIT_PLATFORM)
    {
        let report = DOTNET_AUDIT_MODES.into_iter()
            .find_map(|(label, flag)| (label == choice.configuration).then_some(flag))
            .ok_or_else(|| anyhow::anyhow!("Choose a supported NuGet check"))?;
        // NuGet takes one report filter per invocation. Both modes use the
        // restored graph and avoid an implicit restore.
        return restore_with_manifest(path, &["dotnet", "package", "list", report,
            "--include-transitive", "--no-restore", "--project"]);
    }
    let mtp = operation == ProjectBuildOperation::Test && uses_microsoft_testing_platform(root, &cwd)?;
    let args: &[&str] = match operation {
        ProjectBuildOperation::Build => &["dotnet", "build", "--nologo"],
        ProjectBuildOperation::Rebuild => &["dotnet", "build", "--nologo", "--no-incremental"],
        ProjectBuildOperation::Clean => &["dotnet", "clean", "--nologo"],
        ProjectBuildOperation::Publish => &["dotnet", "publish", "--nologo"],
        ProjectBuildOperation::Pack => &["dotnet", "pack", "--nologo"],
        ProjectBuildOperation::Test if mtp => &["dotnet", "test"],
        ProjectBuildOperation::Test => &["dotnet", "test", "--nologo"],
        ProjectBuildOperation::Analyze => &[
            "dotnet", "build", "--nologo", "--no-restore", "--no-incremental",
            "-p:RunAnalyzers=true", "-p:RunAnalyzersDuringBuild=true", "-p:EnforceCodeStyleInBuild=true",
        ],
    };
    let mut argv = args.iter().map(|argument| (*argument).to_owned()).collect::<Vec<_>>();
    if let Some(choice) = configuration {
        // Property switches keep spaces in the chosen platform in one argv
        // item and avoid the dotnet -c short flag's option parsing.
        argv.push(format!("-p:Configuration={}", choice.configuration));
        argv.push(format!("-p:Platform={}", choice.platform));
        if let Some(framework) = &choice.framework {
            if operation == ProjectBuildOperation::Pack {
                // Pack runs the outer multi-target build. Narrow its framework
                // list with the MSBuild property rather than a publish CLI flag.
                argv.push(format!("-p:TargetFrameworks={framework}"));
            } else {
                argv.extend(["--framework".into(), framework.clone()]);
            }
        }
    }
    if mtp {
        let option = if matches!(manifest_extension(path), "sln" | "slnx" | "slnf") {
            "--solution"
        } else {
            "--project"
        };
        argv.push(option.into());
    }
    argv.push(path.to_str().ok_or_else(|| anyhow::anyhow!("The .NET build manifest path is not UTF-8"))?.to_owned());
    let env = if operation == ProjectBuildOperation::Analyze {
        vec![("MSBUILDTERMINALLOGGER".into(), "off".into())]
    } else {
        Vec::new()
    };
    Ok(ManifestCommand { cwd, argv, env, input: None })
}

struct SolutionFilterSelection {
    projects: Vec<String>,
    declared: std::collections::BTreeMap<String, String>,
}

struct FilteredSolution {
    path: std::path::PathBuf,
    source: String,
    projects: Vec<String>,
}

fn read_filtered_solution(root: &Path, filter: &Path, source: &str) -> anyhow::Result<FilteredSolution> {
    use anyhow::{Context, ensure};
    #[derive(serde::Deserialize)]
    struct Filter { solution: FilterDocument }
    #[derive(serde::Deserialize)]
    struct FilterDocument { path: String, projects: Vec<String> }

    let filter_directory = filter.parent().context("Missing solution filter directory")?.strip_prefix(root)?;
    let reading: Filter = serde_json::from_str(source.trim_start_matches('\u{feff}'))
        .context("Invalid .NET solution filter")?;
    ensure!(!reading.solution.path.trim().is_empty(), "A solution filter must name a solution");
    let solution = project_member_path(filter_directory, &reading.solution.path)?;
    let solution = Path::new(&solution);
    let extension = manifest_extension(solution);
    ensure!(is_solution_extension(extension), "A solution filter must name a .sln or .slnx file");
    let (path, source) = read_project_manifest(root, solution)?;
    Ok(FilteredSolution { path, source, projects: reading.solution.projects })
}

fn read_solution_filter(root: &Path, filter: &Path, source: &str) -> anyhow::Result<SolutionFilterSelection> {
    use anyhow::{Context, ensure};
    let solution = read_filtered_solution(root, filter, source)?;
    let solution_directory = solution.path.parent().context("Missing filtered solution directory")?;
    let mut declared = std::collections::BTreeMap::new();
    for member in solution_members(manifest_extension(&solution.path), &solution.source)? {
        let project = project_member_path(solution_directory, &member)?;
        ensure!(declared.insert(project, member).is_none(), "The referenced solution declares a project twice");
    }
    let projects = solution.projects.into_iter().map(|member| {
        ensure!(!member.trim().is_empty(), "A solution filter has an empty project path");
        let project = project_member_path(solution_directory, &member)?;
        ensure!(declared.contains_key(&project), "The filtered project {project} is not in its solution");
        Ok(project)
    }).collect::<anyhow::Result<_>>()?;
    Ok(SolutionFilterSelection { projects, declared })
}

fn solution_filter_members(root: &Path, filter: &Path, source: &str) -> anyhow::Result<Vec<String>> {
    use anyhow::Context;
    let directory = filter.parent().context("Missing solution filter directory")?.strip_prefix(root)?;
    let selection = read_solution_filter(root, filter, source)?;
    Ok(selection.projects.iter().map(|member| manifest_relative_member(directory, member)).collect())
}

fn edit_solution_filter(root: &Path, filter: &Path, source: &str, change: ProjectMembershipChange<'_>)
    -> anyhow::Result<String>
{
    use anyhow::Context;
    use crate::languages::{edit_json_string_array, JsonStringArrayEdit};
    let selection = read_solution_filter(root, filter, source)?;
    let edit = match change {
        ProjectMembershipChange::Add { member, .. } => JsonStringArrayEdit::Append(
            selection.declared.get(member).context("The underlying solution does not list this project")?),
        ProjectMembershipChange::Remove { member } => JsonStringArrayEdit::Remove(
            selection.projects.iter().position(|project| project == member)
                .context("The solution filter does not select this project")?),
    };
    edit_json_string_array(source, &["solution", "projects"], edit)
}

fn solution_members(extension: &str, source: &str) -> anyhow::Result<Vec<String>> {
    let source = source.trim_start_matches('\u{feff}');
    if extension == "slnx" {
        let xml = roxmltree::Document::parse(source)?;
        let solution = xml.root_element();
        anyhow::ensure!(solution.has_tag_name("Solution"), "Expected a .NET Solution root");
        return solution.descendants().filter(|node| node.has_tag_name("Project"))
            .map(|node| {
                node.attribute("Path").filter(|path| !path.is_empty()).map(str::to_owned)
                    .ok_or_else(|| anyhow::anyhow!("A solution project has no Path"))
            })
            .collect();
    }

    anyhow::ensure!(
        source.lines().find(|line| !line.trim().is_empty())
            .is_some_and(|line| line.starts_with("Microsoft Visual Studio Solution File,")),
        "Expected a Visual Studio solution header"
    );
    source.lines().filter(|line| line.trim_start().starts_with("Project("))
        .map(|line| sln_project_fields(line.trim()).map(|(path, _)| path.to_owned()))
        .filter(|result| result.as_ref().is_err() || result.as_ref().is_ok_and(|path| {
            path.rsplit_once('.').is_some_and(|(_, extension)| extension.to_ascii_lowercase().ends_with("proj"))
        }))
        .collect()
}

fn sln_project_fields(line: &str) -> anyhow::Result<(&str, &str)> {
    use anyhow::Context;
    fn quoted(text: &str) -> anyhow::Result<(&str, &str)> {
        text.trim_start().strip_prefix('"').and_then(|text| text.split_once('"'))
            .context("Malformed solution project field")
    }
    let (_, fields) = line.split_once('=').context("Malformed solution project entry")?;
    let (_, rest) = quoted(fields)?;
    let (path, rest) = quoted(rest.trim_start().strip_prefix(',').context("Missing solution project path")?)?;
    let (id, _) = quoted(rest.trim_start().strip_prefix(',').context("Missing solution project identity")?)?;
    Ok((path, id))
}

// Legacy solutions refer to project instances by GUID. Remove only the
// matching block and known GUID-indexed rows, keeping the other bytes intact.
fn edit_sln_membership(manifest: &Path, source: &str, change: ProjectMembershipChange<'_>)
    -> anyhow::Result<String>
{
    use anyhow::Context;
    use std::ops::Range;

    let member = change.member();
    let parent = manifest.parent().unwrap_or_else(|| Path::new(""));
    let mut projects = Vec::new();
    let mut project = None;
    let mut global = None;
    let mut global_end = None;
    let mut configuration_end = None;
    let mut section = "";
    let mut lines = Vec::new();
    let mut offset = 0;
    for raw in source.split_inclusive('\n') {
        let line = raw.trim();
        let span = offset..offset + raw.len();
        offset = span.end;
        if line.starts_with("Project(") {
            anyhow::ensure!(project.is_none() && global.is_none(), "Unexpected solution project block");
            let (path, id) = sln_project_fields(line)?;
            let guid = id.strip_prefix('{').and_then(|value| value.strip_suffix('}'));
            anyhow::ensure!(guid.is_some_and(|value| value.len() == 36 && value.bytes().enumerate().all(|(index, byte)| {
                if matches!(index, 8 | 13 | 18 | 23) { byte == b'-' } else { byte.is_ascii_hexdigit() }
            })), "Invalid solution project identity");
            project = Some((span.start, path, id));
        } else if line == "EndProject" {
            let (start, path, id) = project.take().context("Unexpected EndProject")?;
            projects.push((start..span.end, path, id));
        } else if line == "Global" {
            anyhow::ensure!(global.is_none() && project.is_none(), "Unexpected Global section");
            global = Some(span.start);
        } else if line == "EndGlobal" {
            anyhow::ensure!(global.is_some() && global_end.is_none() && section.is_empty(), "Unexpected EndGlobal");
            global_end = Some(span.start);
        } else if let Some((name, _)) = line.strip_prefix("GlobalSection(")
            .or_else(|| line.strip_prefix("ProjectSection(")).and_then(|tail| tail.split_once(')')) {
            anyhow::ensure!(section.is_empty(), "Overlapping solution sections");
            section = name;
        } else if matches!(line, "EndGlobalSection" | "EndProjectSection") {
            if section == "ProjectConfigurationPlatforms" && line == "EndGlobalSection" {
                anyhow::ensure!(configuration_end.replace(span.start).is_none(), "Duplicate project configuration section");
            }
            section = "";
        } else if let Some((key, value)) = line.split_once('=') {
            lines.push((span, section, key.trim(), value.trim()));
        }
    }
    let end = global_end.context("Expected EndGlobal in the solution")?;
    let start = global.context("Expected Global in the solution")?;
    anyhow::ensure!(project.is_none() && section.is_empty() && start < end, "Incomplete solution block");

    let is_member = |path: &str| path.rsplit_once('.').is_some_and(|(_, extension)| {
        extension.to_ascii_lowercase().ends_with("proj")
    });
    let matching = projects.iter().filter(|(_, path, _)| {
        is_member(path) && project_member_path(parent, path).is_ok_and(|path| path.eq_ignore_ascii_case(member))
    }).collect::<Vec<_>>();
    let mut revised = source.to_owned();
    match change {
        ProjectMembershipChange::Add { project_source, .. } => {
            use sha2::{Digest, Sha256};
            let kind = match manifest_extension(Path::new(member)) {
                "csproj" => "FAE04EC0-301F-11D3-BF4B-00C04F79EFBC",
                "fsproj" => "F2A71F9B-5D33-465A-A702-920D77279786",
                "vbproj" => "F184B08F-C81C-45F6-A57F-5ABD9991F28F",
                _ => anyhow::bail!("Choose an existing C#, F#, or Visual Basic project manifest"),
            };
            anyhow::ensure!(matching.is_empty(), "The solution already lists this project");
            let name = Path::new(member).file_stem().and_then(|stem| stem.to_str()).context("Invalid project name")?;
            anyhow::ensure!(!member.contains('"') && !member.chars().any(char::is_control),
                "This path cannot be quoted in a legacy solution");
            let path = manifest_relative_member(parent, member).replace('/', "\\");
            let digest = format!("{:X}", Sha256::digest(member));
            let id = format!("{{{}-{}-{}-{}-{}}}", &digest[..8], &digest[8..12], &digest[12..16],
                &digest[16..20], &digest[20..32]);
            anyhow::ensure!(!source.to_ascii_uppercase().contains(&id), "The generated project identity already exists");
            let newline = if source.contains("\r\n") { "\r\n" } else { "\n" };
            let mut mappings = String::new();
            let project = managed_project_root(project_source)?;
            let project = project.root_element();
            let configurations = literal_managed_properties(project, "Configurations", &["Debug", "Release"]);
            let platforms = literal_managed_properties(project, "Platforms", &["AnyCPU"]);
            for row in solution_configurations("sln", source)? {
                let identity = format!("{}|{}", row.configuration, row.platform);
                let configuration = sln_project_mapping(&configurations, &row.configuration)?;
                let platform = sln_project_mapping(&platforms, &row.platform)?;
                let platform = if platform.eq_ignore_ascii_case("AnyCPU") { "Any CPU" } else { platform };
                let target = format!("{configuration}|{platform}");
                for key in ["ActiveCfg", "Build.0"] {
                    mappings.push_str(&format!("\t\t{id}.{identity}.{key} = {target}{newline}"));
                }
            }
            if !mappings.is_empty() {
                if let Some(at) = configuration_end {
                    revised.insert_str(at, &mappings);
                } else {
                    revised.insert_str(end, &format!("\tGlobalSection(ProjectConfigurationPlatforms) = postSolution{newline}{mappings}\tEndGlobalSection{newline}"));
                }
            }
            revised.insert_str(start, &format!("Project(\"{{{kind}}}\") = \"{name}\", \"{path}\", \"{id}\"{newline}EndProject{newline}"));
        }
        ProjectMembershipChange::Remove { .. } => {
            let [(block, _, id)] = matching.as_slice() else {
                anyhow::bail!("Expected exactly one matching solution project");
            };
            anyhow::ensure!(projects.iter().filter(|(_, _, candidate)| candidate.eq_ignore_ascii_case(id)).count() == 1,
                "The solution repeats the selected project's identity");
            let mut remove: Vec<Range<usize>> = vec![block.clone()];
            for (span, section, key, value) in lines {
                if block.contains(&span.start) { continue; }
                let belongs_to_project = match section {
                    "ProjectConfigurationPlatforms" => key.split_once('.').is_some_and(|(guid, _)| guid.eq_ignore_ascii_case(id)),
                    "ProjectDependencies" | "NestedProjects" => key.eq_ignore_ascii_case(id) || value.eq_ignore_ascii_case(id),
                    "SharedMSBuildProjectFiles" => key.split('*').any(|part| part.eq_ignore_ascii_case(id)),
                    _ => false,
                };
                if belongs_to_project { remove.push(span); }
            }
            remove.sort_unstable_by_key(|span| std::cmp::Reverse(span.start));
            for span in remove { revised.replace_range(span, ""); }
        }
    }
    Ok(revised)
}

// Solution keys and project targets are independent. Follow the authored order
// when a solution configuration or platform has no matching project value.
fn sln_project_mapping<'a>(values: &[&'a str], requested: &str) -> anyhow::Result<&'a str> {
    use anyhow::Context;
    let any_cpu = |name: &str| name.eq_ignore_ascii_case("AnyCPU") || name.eq_ignore_ascii_case("Any CPU");
    let mut literal = values.iter().copied().filter(|name| valid_managed_configuration_name(name));
    let first = literal.next().context("The project needs literal build configurations and platforms for a legacy solution mapping")?;
    Ok(std::iter::once(first).chain(literal)
        .find(|name| name.eq_ignore_ascii_case(requested) || (any_cpu(name) && any_cpu(requested)))
        .unwrap_or(first))
}

// Use XML ranges so unrelated solution settings, comments and folder
// structure stay intact. BuildDependency paths belong to the solution too.
fn edit_slnx_membership(manifest: &Path, source: &str, change: ProjectMembershipChange<'_>)
    -> anyhow::Result<String>
{
    use anyhow::Context;
    let member = change.member();
    let text = source.trim_start_matches('\u{feff}');
    let xml = roxmltree::Document::parse(text)?;
    let solution = xml.root_element();
    anyhow::ensure!(solution.has_tag_name("Solution") && solution.tag_name().namespace().is_none(),
        "Expected a .NET Solution root");
    let parent = manifest.parent().unwrap_or_else(|| Path::new(""));
    let mut matching = Vec::new();
    for project in solution.descendants().filter(|node| node.has_tag_name("Project")) {
        let path = project.attribute("Path").context("A solution project has no Path")?;
        if project_member_path(parent, path)?.eq_ignore_ascii_case(member) { matching.push(project); }
    }
    let mut revised = text.to_owned();
    match change {
        ProjectMembershipChange::Add { .. } => {
            anyhow::ensure!(matching.is_empty(), "The solution already lists this project");
            anyhow::ensure!(matches!(manifest_extension(Path::new(member)), "csproj" | "fsproj" | "vbproj"),
                "Choose an existing C#, F#, or Visual Basic project manifest");
            let relative = manifest_relative_member(parent, member);
            let escaped = escape_xml_path(&relative);
            let newline = if text.contains("\r\n") { "\r\n" } else { "\n" };
            let entry = format!("  <Project Path=\"{escaped}\" />{newline}");
            let range = solution.range();
            if text[range.clone()].ends_with("/>") {
                revised.replace_range(range.end - 2..range.end, &format!(">{newline}{entry}</Solution>"));
            } else {
                let close = range.start + text[range].rfind("</Solution").context("Missing solution closing tag")?;
                let line_start = text[..close].rfind('\n').map_or(0, |index| index + 1);
                if text[line_start..close].trim().is_empty() {
                    revised.insert_str(line_start, &entry);
                } else {
                    revised.insert_str(close, &format!("{newline}{entry}"));
                }
            }
        }
        ProjectMembershipChange::Remove { .. } => {
            let [project] = matching.as_slice() else {
                anyhow::bail!("Expected exactly one matching solution project");
            };
            let mut remove = vec![project.range()];
            for edge in solution.descendants().filter(|node| node.has_tag_name("BuildDependency")) {
                if edge.ancestors().any(|ancestor| ancestor == *project) { continue; }
                let path = edge.attribute("Project").context("A build dependency has no Project path")?;
                if project_member_path(parent, path)?.eq_ignore_ascii_case(member) { remove.push(edge.range()); }
            }
            for range in &mut remove {
                *range = whole_source_line(text, range.clone());
            }
            remove.sort_by_key(|range| std::cmp::Reverse(range.start));
            anyhow::ensure!(remove.windows(2).all(|pair| pair[1].end <= pair[0].start),
                "Solution entries overlap. Review the solution source directly.");
            for range in remove { revised.replace_range(range, ""); }
        }
    }
    Ok(format!("{}{revised}", &source[..source.len() - text.len()]))
}

pub(crate) const MANAGED_TEST_RUNNER: Interface = Interface::TestRunner {
    debug: Some(test_debug_command),
    plan: test_command,
    detect: Some(crate::testing::candidates::managed),
    scope: crate::testing::Scope::Project,
};

fn test_manifest_extension(file: &std::path::Path) -> Result<&'static str, String> {
    let source = file.to_str().ok_or("Managed test source must have a UTF-8 path")?;
    crate::routing::language_id(source)
        .and_then(crate::dotnet_project_extension)
        .ok_or_else(|| "Select a C#, F#, or Visual Basic test file".into())
}

fn test_command(
    root: &std::path::Path,
    file: &std::path::Path,
    name: &str,
) -> Result<crate::testing::TestCommand, String> {
    use crate::testing::TestCommand;
    let rel = file
        .strip_prefix(root)
        .unwrap_or(file)
        .to_string_lossy()
        .replace('\\', "/");
    let name = name.trim();
    let title = if name.is_empty() {
        format!("test: {rel}")
    } else {
        format!("test: {name}")
    };
    let s = |text: &str| text.to_string();

    let (dir, project) = test_project(root, file, &rel)?;
    let mtp = uses_microsoft_testing_platform(root, &dir).map_err(|error| error.to_string())?;
    if mtp && !name.is_empty() {
        return Err("Choose a saved declaration or discover runner cases to run an exact Microsoft Testing Platform case".into());
    }
    let mut argv = vec![s("dotnet"), s("test")];
    if mtp {
        argv.push(s("--project"));
    }
    argv.push(project.to_string_lossy().into_owned());
    if !name.is_empty() {
        argv.push(s("--filter"));
        argv.push(format!("FullyQualifiedName~{name}"));
    }
    Ok(TestCommand {
        title,
        cwd: dir,
        argv,
    })
}
pub fn test_project(
    root: &std::path::Path,
    file: &std::path::Path,
    rel: &str,
) -> Result<(std::path::PathBuf, std::path::PathBuf), String> {
    let extension = test_manifest_extension(file)?;
    let dir = crate::testing::nearest_glob(root, file, &format!(".{extension}"))
        .ok_or_else(|| format!("{rel} is not inside a project: no .{extension} above it"))?;
    let mut projects = std::fs::read_dir(&dir)
        .map_err(|e| e.to_string())?
        .filter_map(Result::ok)
        .map(|entry| entry.path())
        .filter(|path| path.is_file() && path.extension().is_some_and(|ext| ext == extension))
        .collect::<Vec<_>>();
    projects.sort();
    if projects.len() != 1 {
        return Err(format!(
            "{rel} has ambiguous project ownership. Keep one .{extension} in its owning directory or choose an explicit launch profile."
        ));
    }
    Ok((dir, projects.remove(0)))
}

fn test_debug_command(
    root: &std::path::Path,
    file: &std::path::Path,
    name: &str,
    manifest: Option<&std::path::Path>,
) -> Result<crate::testing::TestDebugCommand, String> {
    use crate::testing::{TestDebugCommand, TestDebugPreparation};
    if !cfg!(unix) {
        return Err(".NET test debugging is unavailable on this host".into());
    }
    if name.is_empty() || !name.bytes().all(|byte| byte.is_ascii_alphanumeric() || byte == b'_') {
        return Err("Select one named .NET test declaration to debug".into());
    }
    let extension = test_manifest_extension(file)?;
    let (cwd, project) = if let Some(project) = manifest {
        let relative = project.strip_prefix(root).map_err(|_| "Constructed .NET project escaped its runtime root")?;
        if relative.extension().is_none_or(|candidate| candidate != extension)
            || relative.components().any(|component| !matches!(component, std::path::Component::Normal(_)))
        {
            return Err("Invalid constructed .NET test project descriptor".into());
        }
        (project.parent().unwrap().to_owned(), project.to_owned())
    } else {
        let (cwd, project) = test_project(root, file, &file.display().to_string())?;
        let canonical = project.canonicalize().map_err(|error| error.to_string())?;
        if canonical != project || !canonical.starts_with(root) {
            return Err(".NET test project is not an ordinary file inside the workspace".into());
        }
        (cwd, project)
    };
    Ok(TestDebugCommand {
        title: format!("Debug {name}"),
        cwd,
        program: file.to_path_buf(),
        launch: serde_json::json!({}),
        framework: "VSTest",
        preparation: Some(TestDebugPreparation::DotnetVSTest { project }),
    })
}

</storycode:copy>

### Assemble `crates/hick-plugins/src/csharp.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

## Prove project scope beside a solution

Planning must name the project even when a solution is adjacent. A second project makes source ownership ambiguous and must prevent a runner from starting.

<storycode:copy id="csharp-test-scope-witness">
#[cfg(test)]
mod source_scope_tests {
    #[test]
    fn package_declarations_keep_raw_versions_conditions_and_inherited_versions() {
        let fixture = tempfile::tempdir().unwrap();
        let manifest = std::path::Path::new("Demo.csproj");
        std::fs::write(fixture.path().join(manifest), r#"
<Project xmlns="http://schemas.microsoft.com/developer/msbuild/2003">
  <ItemGroup Condition="'$(TargetFramework)' == 'net10.0'">
    <PackageReference Include="Literal" Version="[1.0,2.0)" />
    <PackageReference Include="Central" />
    <PackageReference Include="Property"><Version Condition="'$(UsePin)' == 'true'">$(Pin)</Version></PackageReference>
    <PackageReference Update="NotADirectDeclaration" Version="1.2" />
  </ItemGroup>
  <Target Name="ComputePackages">
    <ItemGroup><PackageReference Include="Dynamic" /></ItemGroup>
  </Target>
</Project>"#).unwrap();
        let inventory = crate::project_packages(fixture.path(), manifest).unwrap();
        assert!(matches!(inventory.restore, Some(crate::PackageRestoreReading::Missing)));
        let packages = inventory.packages;
        assert_eq!(packages.iter().map(|item| item.name.as_str()).collect::<Vec<_>>(), ["Literal", "Central", "Property"]);
        assert_eq!(packages[0].requirement.as_deref(), Some("[1.0,2.0)"));
        assert!(packages[1].requirement.is_none());
        assert_eq!(packages[2].requirement.as_deref(), Some("$(Pin)"));
        assert!(packages[2].conditions.iter().any(|text| text.contains("UsePin")));
        assert!(packages[2].conditions.iter().any(|text| text.contains("TargetFramework")));
    }

    #[test]
    fn central_package_versions_are_an_explicit_shared_manifest_edit() {
        use crate::{PackageEdit, project_package_edit, project_packages};
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let project = std::path::Path::new("app/Tests.csproj");
        std::fs::create_dir(root.join("app")).unwrap();
        let project_text = r#"<Project><ItemGroup><PackageReference Include="Example" /></ItemGroup></Project>"#;
        std::fs::write(root.join(project), project_text).unwrap();
        let central = std::path::Path::new("Directory.Packages.props");
        let central_text = r#"<Project><ItemGroup><PackageVersion Include="Example" Version="1.2.0" /></ItemGroup></Project>"#;
        std::fs::write(root.join(central), central_text).unwrap();
        let reference = project_packages(root, project).unwrap();
        assert_eq!(reference.shared_versions.as_deref(), Some("Directory.Packages.props"));
        let edit = PackageEdit::Set { name: "example".into(), version: "2.0.0".into() };
        assert!(project_package_edit(root, project, &reference.manifest_hash, &edit).is_err());
        let inventory = project_packages(root, central).unwrap();
        assert_eq!(inventory.packages[0].requirement.as_deref(), Some("1.2.0"));
        assert!(!inventory.can_restore);
        let (before, after) = project_package_edit(root, central, &inventory.manifest_hash, &edit).unwrap();
        assert_eq!(before, central_text);
        assert_eq!(after, central_text.replace("1.2.0", "2.0.0"));
        assert_eq!(std::fs::read_to_string(root.join(project)).unwrap(), project_text);
        assert_eq!(std::fs::read_to_string(root.join(central)).unwrap(), central_text);
    }

    #[test]
    fn package_edits_preserve_other_xml_bytes_and_refuse_ambiguous_references() {
        use crate::{PackageEdit, project_package_edit, project_packages};
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let manifest = std::path::Path::new("Demo.csproj");
        let path = root.join(manifest);
        let source = "\u{feff}<Project>\r\n  <ItemGroup>\r\n    <!-- keep -->\r\n    <PackageReference Include='Example' Version='1.2.0' />\r\n  </ItemGroup>\r\n</Project>\r\n";
        std::fs::write(&path, source).unwrap();
        let hash = project_packages(root, manifest).unwrap().manifest_hash;
        let update = PackageEdit::Set { name: "example".into(), version: "2.0.0".into() };
        let (before, after) = project_package_edit(root, manifest, &hash, &update).unwrap();
        assert_eq!(before, source);
        assert_eq!(after, source.replace("1.2.0", "2.0.0"));
        let remove = PackageEdit::Remove { name: "example".into() };
        let (_, removed) = project_package_edit(root, manifest, &hash, &remove).unwrap();
        assert_eq!(removed, source.replace("<PackageReference Include='Example' Version='1.2.0' />", ""));
        let add = PackageEdit::Set { name: "New.Package".into(), version: "1.0.0".into() };
        let (_, added) = project_package_edit(root, manifest, &hash, &add).unwrap();
        assert!(added.contains("<PackageReference Include=\"New.Package\" Version=\"1.0.0\" />\r\n"));
        assert_eq!(std::fs::read_to_string(&path).unwrap(), source);
        let duplicate = source.replace("</ItemGroup>", "<PackageReference Include='Example' Version='3.0.0' /></ItemGroup>");
        std::fs::write(&path, duplicate).unwrap();
        assert!(project_package_edit(root, manifest, &hash, &update).is_err());
        let hash = project_packages(root, manifest).unwrap().manifest_hash;
        assert!(project_package_edit(root, manifest, &hash, &update).unwrap_err().to_string().contains("multiple"));
    }

    #[test]
    fn package_restore_rechecks_the_saved_manifest_and_uses_literal_arguments() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = std::path::Path::new("Spaces & punctuation.csproj");
        let project = root.join(manifest);
        std::fs::write(&project, "<Project />").unwrap();
        let reading = crate::project_packages(&root, manifest).unwrap();
        assert!(reading.can_restore);
        let crate::ManifestCommand { cwd, argv, .. } = crate::project_package_restore(&root, manifest, &reading.manifest_hash).unwrap();
        assert_eq!(cwd, root);
        assert_eq!(argv, ["dotnet", "restore", project.to_str().unwrap()]);
        assert!(reading.can_check_updates);
        let updates = crate::project_package_check_updates(&root, manifest, &reading.manifest_hash).unwrap();
        assert_eq!(updates.cwd, root);
        assert_eq!(updates.argv, ["dotnet", "package", "list", "--outdated", "--include-transitive",
            "--no-restore", "--project", project.to_str().unwrap()]);
        let central = std::path::Path::new("Directory.Packages.props");
        std::fs::write(root.join(central), "<Project />").unwrap();
        let shared = crate::project_packages(&root, central).unwrap();
        assert!(!shared.can_check_updates);
        assert!(crate::project_package_check_updates(&root, central, &shared.manifest_hash).is_err());
        std::fs::write(project, "<Project> </Project>").unwrap();
        assert!(crate::project_package_restore(&root, manifest, &reading.manifest_hash).is_err());
        assert!(crate::project_package_check_updates(&root, manifest, &reading.manifest_hash).is_err());
    }

    #[test]
    fn nuget_update_report_keeps_frameworks_and_requires_the_selected_project() {
        let project = std::path::Path::new("My App.csproj");
        let mut rows = super::read_package_update_report(project, br#"{
          "version":1, "projects":[{"path":"My App.csproj","frameworks":[
            {"framework":"net10.0","topLevelPackages":[{"id":"Fixture","resolvedVersion":"1.0","latestVersion":"2.0"}]},
            {"framework":"net9.0","transitivePackages":[{"id":"Fixture","resolvedVersion":"1.1","latestVersion":"2.0"}]}
          ]}]
        }"#).unwrap();
        assert_eq!(rows.len(), 2);
        assert_eq!((&*rows[0].name, &*rows[0].target, &*rows[0].resolved, &*rows[0].latest),
            ("Fixture", "net10.0", "1.0", "2.0"));
        assert_eq!(rows[1].target, "net9.0 · Transitive");
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        std::fs::write(root.join(project),
            "<Project><ItemGroup><PackageReference Include='fixture' Version='1.0' /></ItemGroup></Project>").unwrap();
        let hash = crate::project_packages(root, project).unwrap().manifest_hash;
        let (_, provider) = crate::project_package_update_report(root, project, &hash).unwrap();
        crate::resolve_package_update_reviews(root, project, &hash, provider, &mut rows).unwrap();
        assert_eq!(rows[0].review_name.as_deref(), Some("fixture"));
        // A matching declaration for another framework must not make this
        // framework's transitive result into a direct edit.
        assert!(rows[1].review_name.is_none());
        std::fs::write(root.join("Directory.Packages.props"), "<Project />").unwrap();
        crate::resolve_package_update_reviews(root, project, &hash, provider, &mut rows).unwrap();
        assert!(rows.iter().all(|row| row.review_name.is_none()));
        std::fs::write(root.join(project),
            "<Project><ItemGroup><PackageReference Include='fixture' /></ItemGroup></Project>").unwrap();
        std::fs::write(root.join("Directory.Packages.props"), "<Project>
            <PropertyGroup><ManagePackageVersionsCentrally>true</ManagePackageVersionsCentrally></PropertyGroup>
            <ItemGroup><PackageVersion Include='Fixture' Version='1.0' /></ItemGroup></Project>").unwrap();
        let hash = crate::project_packages(root, project).unwrap().manifest_hash;
        crate::resolve_package_update_reviews(root, project, &hash, provider, &mut rows).unwrap();
        assert_eq!(rows[0].review_name.as_deref(), Some("Fixture"));
        let shared = rows[0].review_manifest.as_ref().unwrap();
        assert_eq!(shared.path, "Directory.Packages.props");
        assert_eq!(Some(shared.clone()), crate::shared_package_review_manifest(root, project));
        assert!(rows[1].review_name.is_none());
        std::fs::write(root.join(&shared.path), "<Project />").unwrap();
        assert!(crate::project_package_edit(root, std::path::Path::new(&shared.path), &shared.manifest_hash,
            &crate::PackageEdit::Set { name: "Fixture".into(), version: "2.0".into() }).is_err());
        assert!(super::read_package_update_report(project, br#"{"version":1,"projects":[{"path":"My App.csproj"}]}"#).unwrap().is_empty());
        assert!(super::read_package_update_report(project, br#"{"version":1,"projects":[{"path":"Other.csproj"}]}"#).is_err());
    }

    #[test]
    fn saved_restore_packages_keep_framework_identity_and_require_the_correct_owner() {
        use crate::PackageRestoreReading;
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = std::path::Path::new("Tests.csproj");
        let project = root.join(manifest);
        std::fs::write(&project, r#"<Project><ItemGroup><PackageReference Include="Declared" /></ItemGroup></Project>"#).unwrap();
        std::fs::create_dir(root.join("obj")).unwrap();
        let assets = root.join("obj/project.assets.json");
        let mut report = serde_json::json!({
            "project": { "restore": { "projectPath": project }, "frameworks": {
                "net10.0": { "dependencies": { "example": { "target": "Package" } } }
            } },
            "targets": {
                "net9.0": {
                    "Example/1.0.0": { "type": "package", "dependencies": { "helper": "[1.0.0, )" }},
                    "Helper/1.0.0": { "type": "package" }
                },
                "net10.0/linux-x64": {
                    "Example/2.0.0": { "type": "package", "dependencies": { "Helper": "2.0.0", "ProjectRef": "1.0.0" }},
                    "Helper/2.0.0": { "type": "package" },
                    "ProjectRef/1.0.0": { "type": "project" }
                }
            }
        });
        std::fs::write(&assets, report.to_string()).unwrap();
        let result = crate::project_packages(&root, manifest).unwrap();
        let Some(PackageRestoreReading::Available { packages, .. }) = result.restore else { panic!("{result:?}") };
        assert_eq!(packages.len(), 4);
        let example = |target| packages.iter().find(|package|
            package.name == "Example" && package.target.as_deref() == Some(target)).unwrap();
        let older = example("net9.0").dependencies.as_ref().unwrap();
        assert_eq!((&*older[0].name, older[0].requirement.as_deref(), older[0].version.as_deref()),
            ("Helper", Some("[1.0.0, )"), Some("1.0.0")));
        assert_eq!(example("net9.0").direct, None);
        assert_eq!(example("net10.0/linux-x64").direct, Some(true));
        assert_eq!(packages.iter().find(|package| package.name == "Helper" &&
            package.target.as_deref() == Some("net10.0/linux-x64")).unwrap().direct, Some(false));
        let newer = example("net10.0/linux-x64").dependencies.as_ref().unwrap();
        assert_eq!(newer[0].version.as_deref(), Some("2.0.0"));
        assert_eq!(newer[1].name, "ProjectRef");
        assert!(newer[1].version.is_none());
        assert!(packages.iter().any(|package| package.target.as_deref() == Some("net9.0") && package.version == "1.0.0"));
        report["project"]["restore"]["projectPath"] = serde_json::json!(root.join("Other.csproj"));
        std::fs::write(assets, report.to_string()).unwrap();
        let result = crate::project_packages(&root, manifest).unwrap();
        assert_eq!(result.packages[0].name, "Declared");
        assert!(matches!(result.restore, Some(PackageRestoreReading::Unavailable { .. })));
    }

    #[test]
    fn nuget_reads_literal_workspace_restore_paths_without_evaluating_msbuild() {
        use crate::PackageRestoreReading;
        use std::path::Path;
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("lib/Lib.csproj");
        let project = root.join(manifest);
        std::fs::create_dir_all(project.parent().unwrap().join("obj")).unwrap();
        std::fs::write(&project, "<Project />").unwrap();
        let props = root.join("Directory.Build.props");
        std::fs::write(&props, "<Project><PropertyGroup><BaseIntermediateOutputPath>../artifacts/</BaseIntermediateOutputPath></PropertyGroup></Project>").unwrap();
        let assets = root.join("artifacts/project.assets.json");
        std::fs::create_dir(assets.parent().unwrap()).unwrap();
        let report = serde_json::json!({
            "project": { "restore": { "projectPath": project } },
            "targets": { "net10.0": { "Custom.Package/1.0.0": { "type": "package" } } }
        });
        std::fs::write(&assets, report.to_string()).unwrap();
        std::fs::write(project.parent().unwrap().join("obj/project.assets.json"), "old").unwrap();
        let read = || crate::project_packages(&root, manifest).unwrap().restore;
        let Some(PackageRestoreReading::Available { packages, .. }) = read() else { panic!("Missing custom restore graph"); };
        assert_eq!(packages[0].name, "Custom.Package");
        let local_props = project.parent().unwrap().join("Directory.Build.props");
        std::fs::write(&local_props, "<Project><PropertyGroup><BaseIntermediateOutputPath>missing</BaseIntermediateOutputPath><MSBuildProjectExtensionsPath>../artifacts</MSBuildProjectExtensionsPath></PropertyGroup></Project>").unwrap();
        assert!(matches!(read(), Some(PackageRestoreReading::Available { .. })));
        std::fs::write(&local_props, "<Project />").unwrap();
        assert!(matches!(read(), Some(PackageRestoreReading::Unavailable { .. })));
        std::fs::remove_file(local_props).unwrap();

        let named_assets = root.join("artifacts/Lib/project.assets.json");
        std::fs::create_dir(named_assets.parent().unwrap()).unwrap();
        std::fs::write(&named_assets, report.to_string()).unwrap();
        for value in [
            "$(MSBuildThisFileDirectory)artifacts/$(msbuildprojectname)/",
            "$(MSBuildProjectDirectory)/../artifacts/$(MSBuildProjectName)/",
        ] {
            std::fs::write(&props, format!("<Project><PropertyGroup><BaseIntermediateOutputPath>{value}</BaseIntermediateOutputPath></PropertyGroup></Project>")).unwrap();
            let Some(PackageRestoreReading::Available { source, .. }) = read() else { panic!("Missing named restore graph"); };
            assert_eq!(source, "artifacts/Lib/project.assets.json");
        }
        for value in ["../../outside/", "$(Configuration)/", "$(MSBuildThisFileDirectory)../outside/"] {
            std::fs::write(&props, format!("<Project><PropertyGroup><MSBuildProjectExtensionsPath>{value}</MSBuildProjectExtensionsPath></PropertyGroup></Project>")).unwrap();
            assert!(matches!(read(), Some(PackageRestoreReading::Unavailable { .. })));
        }
        #[cfg(unix)]
        {
            std::os::unix::fs::symlink(assets.parent().unwrap(), root.join("linked")).unwrap();
            std::fs::write(&props, "<Project><PropertyGroup><MSBuildProjectExtensionsPath>../linked/</MSBuildProjectExtensionsPath></PropertyGroup></Project>").unwrap();
            assert!(matches!(read(), Some(PackageRestoreReading::Unavailable { .. })));
        }
    }

    #[test]
    fn nuget_follows_the_sdk_artifacts_layout_and_explicit_path_precedence() {
        use std::path::Path;
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("lib/Library.csproj");
        let project = root.join(manifest);
        std::fs::create_dir(project.parent().unwrap()).unwrap();
        std::fs::write(&project, "<Project />").unwrap();
        let props = root.join("Directory.Build.props");
        for (settings, expected) in [
            ("<UseArtifactsOutput>true</UseArtifactsOutput>", "artifacts/obj/Library/project.assets.json"),
            ("<ArtifactsPath>../output</ArtifactsPath><ArtifactsProjectName>Renamed</ArtifactsProjectName>",
                "output/obj/Renamed/project.assets.json"),
            ("<UseArtifactsOutput>true</UseArtifactsOutput><IncludeProjectNameInArtifactsPaths>false</IncludeProjectNameInArtifactsPaths>",
                "artifacts/obj/project.assets.json"),
            ("<UseArtifactsOutput>true</UseArtifactsOutput><UseArtifactsIntermediateOutput>false</UseArtifactsIntermediateOutput>",
                "lib/obj/project.assets.json"),
            ("<UseArtifactsOutput>false</UseArtifactsOutput><ArtifactsPath>../output</ArtifactsPath>",
                "lib/obj/project.assets.json"),
            ("<UseArtifactsOutput>true</UseArtifactsOutput><BaseIntermediateOutputPath>../explicit</BaseIntermediateOutputPath>",
                "explicit/project.assets.json"),
        ] {
            std::fs::write(&props, format!("<Project><PropertyGroup>{settings}</PropertyGroup></Project>")).unwrap();
            let assets = root.join(expected);
            std::fs::create_dir_all(assets.parent().unwrap()).unwrap();
            let graph = serde_json::json!({
                "project": { "restore": { "projectPath": project } },
                "targets": { "net10.0": { "Stored.Package/1.0.0": { "type": "package" } } }
            });
            std::fs::write(&assets, graph.to_string()).unwrap();
            let result = crate::project_packages(&root, manifest).unwrap();
            let Some(crate::PackageRestoreReading::Available { source, packages }) = result.restore else {
                panic!("No saved graph for {settings}");
            };
            assert_eq!(source, expected);
            assert_eq!(packages[0].name, "Stored.Package");
            std::fs::remove_file(assets).unwrap();
        }
        std::fs::write(&props, "<Project><PropertyGroup><ArtifactsPath>../../outside</ArtifactsPath></PropertyGroup></Project>").unwrap();
        assert!(matches!(crate::project_packages(&root, manifest).unwrap().restore,
            Some(crate::PackageRestoreReading::Unavailable { .. })));
    }

    #[test]
    fn solution_filter_projects_preserve_the_sdk_build_scope() {
        use crate::ProjectBuildOperation;
        use std::path::Path;
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("filters/Focus.slnf");
        for directory in ["filters", "src"] { std::fs::create_dir(root.join(directory)).unwrap(); }
        std::fs::write(root.join("App.slnx"), r#"<Solution><Project Path="src/App.csproj"/><Project Path="src/Other.csproj"/></Solution>"#).unwrap();
        std::fs::write(root.join("src/App.csproj"), "<Project />").unwrap();
        let source = r#"{"solution":{"path":"../App.slnx","projects":["src\\App.csproj"]}}"#;
        std::fs::write(root.join(manifest), source).unwrap();
        let reading = crate::project_membership(&root, manifest).unwrap();
        assert_eq!(reading.members, ["src/App.csproj"]);
        assert!(reading.can_edit_members);
        assert!(reading.can_test);
        assert_eq!(reading.coverage, Some(crate::ProjectCoverageTarget {
            path: "filters/Focus.slnf".into(), language: "csharp",
        }));
        assert!(reading.can_analyze);
        assert!(reading.can_pack && reading.can_publish);
        for (operation, command) in [(ProjectBuildOperation::Build, "build"),
            (ProjectBuildOperation::Rebuild, "build"), (ProjectBuildOperation::Clean, "clean")] {
            let plan = crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
                None, operation).unwrap();
            assert_eq!(plan.argv[1], command);
            assert_eq!(plan.argv.last().unwrap(), root.join(manifest).to_str().unwrap());
        }
        let release = reading.configurations.iter().find(|choice| choice.configuration == "Release").unwrap();
        let chosen = crate::project_members_build(&root, manifest, &reading.manifest_hash, Some(release)).unwrap();
        assert_eq!(&chosen.argv[3..5], ["-p:Configuration=Release", "-p:Platform=Any CPU"]);
        for (operation, verb) in [(ProjectBuildOperation::Pack, "pack"), (ProjectBuildOperation::Publish, "publish")] {
            let plan = crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
                Some(release), operation).unwrap();
            assert_eq!(plan.argv, ["dotnet", verb, "--nologo", "-p:Configuration=Release",
                "-p:Platform=Any CPU", root.join(manifest).to_str().unwrap()]);
        }
        let invalid = crate::ProjectBuildConfiguration { configuration: "Missing".into(), ..release.clone() };
        assert!(crate::project_members_build(&root, manifest, &reading.manifest_hash, Some(&invalid)).is_err());
        let modes = reading.analyze_configurations.as_ref().unwrap();
        assert!(modes.contains(release));
        let analyzers = modes.iter().find(|choice| choice.configuration == "Analyzer fixes").unwrap();
        let plan = crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
            Some(analyzers), ProjectBuildOperation::Analyze).unwrap();
        assert_eq!(plan.argv, ["dotnet", "format", "analyzers", root.join(manifest).to_str().unwrap(),
            "--verify-no-changes", "--no-restore", "--severity", "info"]);
        let target = root.join(manifest);
        let filter_path = target.to_str().unwrap();
        let test_plan = || crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
            None, ProjectBuildOperation::Test).unwrap();
        assert_eq!(test_plan().argv, ["dotnet", "test", "--nologo", filter_path]);
        std::fs::write(root.join("global.json"), r#"{"test":{"runner":"Microsoft.Testing.Platform"}}"#).unwrap();
        assert_eq!(test_plan().argv, ["dotnet", "test", "--solution", filter_path]);
        std::fs::write(root.join("src/App.csproj"), r#"<Project><ItemGroup><ProjectReference Include="../../Outside.csproj"/></ItemGroup></Project>"#).unwrap();
        assert!(crate::project_members_build(&root, manifest, &reading.manifest_hash, None).is_err());
        for revised in [
            source.replace("../App.slnx", "../../App.slnx"),
            source.replace("App.csproj", "Absent.csproj"),
        ] {
            std::fs::write(root.join(manifest), revised).unwrap();
            assert!(crate::project_membership(&root, manifest).is_err());
        }
    }

    #[test]
    fn solution_filter_edit_preserves_the_underlying_solution_and_json_trivia() {
        use crate::ProjectMemberOperation;
        use std::path::Path;
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("filters/Focus.slnf");
        for directory in ["filters", "src"] { std::fs::create_dir(root.join(directory)).unwrap(); }
        for project in ["App", "Other", "Absent"] {
            std::fs::write(root.join(format!("src/{project}.csproj")), "<Project />").unwrap();
        }
        let solution = r#"<Solution><Project Path="src/App.csproj"/><Project Path="src/Other.csproj"/></Solution>"#;
        std::fs::write(root.join("App.slnx"), solution).unwrap();
        let source = "\u{feff}{\r\n  \"solution\": {\r\n    \"path\": \"../App.slnx\",\r\n    \"projects\": [\r\n      \"src/App.csproj\"\r\n    ]\r\n  },\r\n  \"keep\": true\r\n}\r\n";
        std::fs::write(root.join(manifest), source).unwrap();
        let reading = crate::project_membership(&root, manifest).unwrap();
        let edit = |member, operation| crate::project_membership_edit(&root, manifest, &reading.manifest_hash, member, operation);
        let (_, added) = edit("src/Other.csproj", ProjectMemberOperation::Add).unwrap();
        assert_eq!(added, source.replace("\"src/App.csproj\"\r\n", "\"src/App.csproj\",\r\n      \"src/Other.csproj\"\r\n"));
        let (_, removed) = edit("src/App.csproj", ProjectMemberOperation::Remove).unwrap();
        assert_eq!(removed, source.replace("\"src/App.csproj\"", ""));
        assert!(edit("src/Absent.csproj", ProjectMemberOperation::Add).is_err());
        assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
        assert_eq!(std::fs::read_to_string(root.join("App.slnx")).unwrap(), solution);
    }

    #[test]
    fn standalone_project_build_binds_the_declared_framework_selection() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = std::path::Path::new("App.csproj");
        let source = r#"<Project Sdk="Microsoft.NET.Sdk"><PropertyGroup>
          <TargetFrameworks>net10.0;net10.0-browser</TargetFrameworks>
        </PropertyGroup></Project>"#;
        std::fs::write(root.join(manifest), source).unwrap();
        let reading = crate::project_membership(&root, manifest).unwrap();
        let choices = reading.configurations.iter().filter(|choice| choice.configuration == "Release")
            .map(|choice| choice.framework.as_deref()).collect::<Vec<_>>();
        assert_eq!(choices, [None, Some("net10.0"), Some("net10.0-browser")]);
        let all = reading.configurations.iter().find(|choice| choice.framework.is_none()).unwrap();
        assert!(serde_json::to_value(all).unwrap().get("framework").is_none());
        let full = crate::project_members_build(&root, manifest, &reading.manifest_hash, Some(all)).unwrap();
        assert!(!full.argv.iter().any(|argument| argument == "--framework"));
        let browser = reading.configurations.iter().find(|choice| choice.framework.as_deref() == Some("net10.0-browser")).unwrap();
        let build = crate::project_members_build(&root, manifest, &reading.manifest_hash, Some(browser)).unwrap();
        assert!(build.argv.windows(2).any(|args| args == ["--framework", "net10.0-browser"]));
        assert!(!build.argv.iter().any(|argument| argument == "--no-incremental"));
        assert!(reading.can_rebuild);
        let rebuild = crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
            Some(browser), crate::ProjectBuildOperation::Rebuild).unwrap();
        assert_eq!(rebuild.argv[3], "--no-incremental");
        assert!(rebuild.argv.windows(2).any(|args| args == ["--framework", "net10.0-browser"]));
        assert!(reading.can_clean);
        let clean = crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
            Some(browser), crate::ProjectBuildOperation::Clean).unwrap();
        assert_eq!(clean.argv, ["dotnet", "clean", "--nologo", "-p:Configuration=Debug", "-p:Platform=AnyCPU",
            "--framework", "net10.0-browser", root.join(manifest).to_str().unwrap()]);
        assert!(reading.can_pack);
        let pack = crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
            Some(browser), crate::ProjectBuildOperation::Pack).unwrap();
        assert_eq!(pack.argv, ["dotnet", "pack", "--nologo", "-p:Configuration=Debug", "-p:Platform=AnyCPU",
            "-p:TargetFrameworks=net10.0-browser", root.join(manifest).to_str().unwrap()]);
        let test = crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
            Some(browser), crate::ProjectBuildOperation::Test).unwrap();
        assert_eq!(test.argv, ["dotnet", "test", "--nologo", "-p:Configuration=Debug", "-p:Platform=AnyCPU",
            "--framework", "net10.0-browser", root.join(manifest).to_str().unwrap()]);
        assert!(reading.can_analyze);
        let analyze = crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
            Some(browser), crate::ProjectBuildOperation::Analyze).unwrap();
        assert_eq!(analyze.argv, ["dotnet", "build", "--nologo", "--no-restore", "--no-incremental",
            "-p:RunAnalyzers=true", "-p:RunAnalyzersDuringBuild=true", "-p:EnforceCodeStyleInBuild=true",
            "-p:Configuration=Debug", "-p:Platform=AnyCPU", "--framework", "net10.0-browser",
            root.join(manifest).to_str().unwrap()]);
        assert_eq!(analyze.env, [("MSBUILDTERMINALLOGGER".into(), "off".into())]);
        let unoffered = crate::ProjectBuildConfiguration { framework: Some("net8.0".into()), ..browser.clone() };
        assert!(crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
            Some(&unoffered), crate::ProjectBuildOperation::Pack).is_err());
        assert!(crate::project_members_build(&root, manifest, &reading.manifest_hash, Some(&unoffered)).is_err());
        std::fs::write(root.join(manifest), source.replace(";net10.0-browser", "")).unwrap();
        assert!(crate::project_members_build(&root, manifest, &reading.manifest_hash, Some(browser)).is_err());
    }

    #[test]
    fn solution_analysis_offers_read_only_format_and_analyzer_verification() {
        use std::path::Path;

        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("App.slnx");
        std::fs::write(root.join(manifest), r#"<Solution><Project Path="App.csproj" /></Solution>"#).unwrap();
        std::fs::write(root.join("App.csproj"), "<Project />").unwrap();
        let reading = crate::project_membership(&root, manifest).unwrap();
        let choices = reading.analyze_configurations.as_ref().unwrap();
        let whitespace = choices.iter().find(|choice| choice.configuration == "Whitespace").unwrap();
        assert!(!reading.configurations.contains(whitespace));
        let plan = crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
            Some(whitespace), crate::ProjectBuildOperation::Analyze).unwrap();
        assert_eq!(plan.argv, ["dotnet", "format", "whitespace", root.join(manifest).to_str().unwrap(),
            "--verify-no-changes", "--no-restore"]);
        let code_style = choices.iter().find(|choice| choice.configuration == "Code style").unwrap();
        assert!(!reading.configurations.contains(code_style));
        let plan = crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
            Some(code_style), crate::ProjectBuildOperation::Analyze).unwrap();
        assert_eq!(plan.argv, ["dotnet", "format", "style", root.join(manifest).to_str().unwrap(),
            "--verify-no-changes", "--no-restore", "--severity", "info"]);
        let analyzers = choices.iter().find(|choice| choice.configuration == "Analyzer fixes").unwrap();
        assert!(!reading.configurations.contains(analyzers));
        let plan = crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
            Some(analyzers), crate::ProjectBuildOperation::Analyze).unwrap();
        assert_eq!(plan.argv, ["dotnet", "format", "analyzers", root.join(manifest).to_str().unwrap(),
            "--verify-no-changes", "--no-restore", "--severity", "info"]);
        let file = root.join("App.cs");
        let output = format!("\x1b[?1h\x1b={}(1,69): error WHITESPACE: Fix whitespace formatting.\n{}(1,58): info IDE0007: use 'var' instead of explicit type", file.display(), file.display());
        let reports = crate::project_build_diagnostics(manifest, &output).unwrap();
        assert_eq!((reports[0].column, &*reports[0].code), (69, "WHITESPACE"));
        assert_eq!(Path::new(&reports[0].path), file);
        assert!(reports[0].end.is_none());
        assert_eq!((reports[1].column, &*reports[1].code, &*reports[1].severity), (58, "IDE0007", "info"));
        let output = format!("{}(1,33): info CA1822: Member 'Value' does not access instance data and can be marked as static [{}]",
            file.display(), root.join("App.csproj").display());
        let reports = crate::project_build_diagnostics(manifest, &output).unwrap();
        assert_eq!((reports[0].line, reports[0].column, &*reports[0].code, &*reports[0].severity), (1, 33, "CA1822", "info"));
        assert_eq!(Path::new(&reports[0].path), file);
    }

    #[test]
    fn fantomas_checks_only_saved_fsharp_compile_files() {
        use std::path::Path;

        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let solution = Path::new("App.slnx");
        let managed = Path::new("lib/App.fsproj");
        std::fs::create_dir(root.join("lib")).unwrap();
        std::fs::write(root.join(solution), r#"<Solution><Project Path="lib/App.fsproj" /></Solution>"#).unwrap();
        std::fs::write(root.join(managed), r#"<Project><ItemGroup>
            <Compile Include="../Library File.fsi" />
            <Compile Include="App.fs" />
            <Compile Include="Other.fs" Condition="'$(Flavor)' == 'Other'" />
            <Compile Include="**/*.fs" />
        </ItemGroup></Project>"#).unwrap();
        std::fs::write(root.join("Library File.fsi"), "module App").unwrap();
        std::fs::write(root.join("lib/App.fs"), "module App").unwrap();
        std::fs::write(root.join("lib/Other.fs"), "module Other").unwrap();
        for manifest in [solution, managed] {
            let reading = crate::project_membership(&root, manifest).unwrap();
            let choice = reading.analyze_configurations.as_ref().unwrap().iter()
                .find(|choice| choice.configuration == "F# formatting").unwrap();
            let plan = crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
                Some(choice), crate::ProjectBuildOperation::Analyze).unwrap();
            assert_eq!(plan.argv, ["dotnet", "fantomas", "--check", root.join("Library File.fsi").to_str().unwrap(),
                root.join("lib/App.fs").to_str().unwrap()]);
            let output = format!("{} needs formatting\n", root.join("Library File.fsi").display());
            let rows = crate::project_build_diagnostics(manifest, &output).unwrap();
            assert_eq!(rows.len(), 1);
            assert_eq!(rows[0].path, root.join("Library File.fsi").to_str().unwrap());
            assert_eq!((rows[0].line, rows[0].code.as_str()), (1, "Fantomas"));
        }
    }

    #[test]
    fn nuget_reports_are_analyze_choices_for_saved_project_and_solution() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        for (name, source) in [
            ("Library.fsproj", "<Project />"),
            ("Libraries.slnx", r#"<Solution><Project Path="Library.fsproj" /></Solution>"#),
        ] {
            let manifest = std::path::Path::new(name);
            std::fs::write(root.join(manifest), source).unwrap();
            let reading = crate::project_membership(&root, manifest).unwrap();
            for (label, flag) in [
                ("Package vulnerabilities", "--vulnerable"),
                ("Deprecated packages", "--deprecated"),
            ] {
                let choice = reading.analyze_configurations.as_ref().unwrap().iter()
                    .find(|choice| choice.configuration == label).unwrap();
                assert!(!reading.configurations.contains(choice));
                let plan = crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
                    Some(choice), crate::ProjectBuildOperation::Analyze).unwrap();
                assert_eq!(plan.cwd, root);
                assert_eq!(plan.argv, ["dotnet", "package", "list", flag, "--include-transitive",
                    "--no-restore", "--project", root.join(manifest).to_str().unwrap()]);
            }
        }
    }

    #[test]
    fn standalone_project_build_routes_csharp_fsharp_and_visual_basic() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        for name in ["App.csproj", "Library.fsproj", "Tool.vbproj"] {
            let manifest = std::path::Path::new(name);
            std::fs::write(root.join(manifest), r#"<Project Sdk="Microsoft.NET.Sdk"/>"#).unwrap();
            let reading = crate::project_membership(&root, manifest).unwrap();
            assert!(reading.members.is_empty());
            let choice = reading.configurations.iter().find(|choice| choice.configuration == "Release").unwrap();
            assert_eq!(choice.platform, "AnyCPU");
            let command = crate::project_members_build(&root, manifest, &reading.manifest_hash, Some(choice)).unwrap();
            assert_eq!(command.argv, ["dotnet", "build", "--nologo", "-p:Configuration=Release",
                "-p:Platform=AnyCPU", root.join(manifest).to_str().unwrap()]);
            assert_eq!(crate::project_build_diagnostics(manifest,
                "Source.cs(3,4): error CS0103: Unknown name [App.csproj]").unwrap()[0].code, "CS0103");
        }
    }

    #[test]
    fn managed_project_test_binds_the_saved_manifest_and_runner() {
        use crate::{project_members_build_operation, project_membership, ProjectBuildOperation};
        use std::path::Path;
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let solution = Path::new("nested/My Workspace.slnx");
        let project = Path::new("nested/App Tests.csproj");
        std::fs::create_dir(root.join("nested")).unwrap();
        std::fs::write(root.join(solution), r#"<Solution><Project Path="App Tests.csproj"/></Solution>"#).unwrap();
        std::fs::write(root.join(project), r#"<Project><PropertyGroup><TargetFramework>net10.0</TargetFramework></PropertyGroup></Project>"#).unwrap();
        let launch = |manifest, option| {
            let reading = project_membership(&root, manifest).unwrap();
            assert!(reading.can_test);
            let configuration = reading.configurations.iter().find(|choice| choice.configuration == "Release").unwrap();
            let plan = project_members_build_operation(&root, manifest, &reading.manifest_hash,
                Some(configuration), ProjectBuildOperation::Test).unwrap();
            assert_eq!(plan.cwd, root.join("nested"));
            assert_eq!(&plan.argv[..2], ["dotnet", "test"]);
            assert!(plan.argv.iter().any(|argument| argument == "-p:Configuration=Release"));
            assert_eq!(plan.argv.last().unwrap(), root.join(manifest).to_str().unwrap());
            if let Some(flag) = option {
                assert_eq!(plan.argv[plan.argv.len() - 2], flag);
                assert!(!plan.argv.iter().any(|argument| argument == "--nologo"));
            } else {
                assert_eq!(plan.argv[2], "--nologo");
                assert!(!plan.argv.iter().any(|argument| matches!(argument.as_str(), "--solution" | "--project")));
            }
        };
        launch(solution, None);
        std::fs::write(root.join("global.json"), "{ // runner\n \"test\": { \"runner\": \"Microsoft.Testing.Platform\" } }").unwrap();
        launch(solution, Some("--solution"));
        launch(project, Some("--project"));
        std::fs::write(root.join("nested/global.json"), "{}").unwrap();
        launch(project, None);
        let reading = project_membership(&root, project).unwrap();
        std::fs::write(root.join(project), "<Project/>").unwrap();
        assert!(project_members_build_operation(&root, project, &reading.manifest_hash, None, ProjectBuildOperation::Test).is_err());
    }

    #[test]
    fn standalone_project_build_guards_literal_references_and_configurations() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = std::path::Path::new("App.csproj");
        let library = root.join("lib/Lib.fsproj");
        std::fs::create_dir(library.parent().unwrap()).unwrap();
        std::fs::write(&library, "<Project/>").unwrap();
        let source = r#"<Project>
          <PropertyGroup><Configurations>Debug;Checked;$(Extra)</Configurations><Platforms>x64;AnyCPU</Platforms></PropertyGroup>
          <PropertyGroup Condition="'$(Platform)' == 'x86'"><Configurations>Conditional</Configurations></PropertyGroup>
          <ItemGroup><ProjectReference Include="lib\Lib.fsproj"/>
            <ProjectReference Include="missing.csproj" Condition="'$(Platform)' == 'x86'"/>
            <ProjectReference Include="$(ExtraProjects)"/>
          </ItemGroup>
        </Project>"#;
        std::fs::write(root.join(manifest), source).unwrap();
        let reading = crate::project_membership(&root, manifest).unwrap();
        assert_eq!(reading.members, ["lib/Lib.fsproj"]);
        assert_eq!(reading.configurations.len(), 4);
        let choice = crate::ProjectBuildConfiguration { configuration: "Checked".into(), platform: "x64".into(), framework: None };
        assert!(crate::project_members_build(&root, manifest, &reading.manifest_hash, Some(&choice)).is_ok());
        let unoffered = crate::ProjectBuildConfiguration { configuration: "Conditional".into(), ..choice };
        assert!(crate::project_members_build(&root, manifest, &reading.manifest_hash, Some(&unoffered)).is_err());
        std::fs::write(&library, r#"<Project><ItemGroup><ProjectReference Include="../../Outside.csproj"/></ItemGroup></Project>"#).unwrap();
        assert!(crate::project_members_build(&root, manifest, &reading.manifest_hash, None).is_err());
        std::fs::write(&library, "<Project/>").unwrap();
        std::fs::write(root.join(manifest), format!("{source}\n")).unwrap();
        assert!(crate::project_members_build(&root, manifest, &reading.manifest_hash, None).is_err());
    }

    #[test]
    fn explicit_solution_build_choices_match_the_saved_format() {
        use crate::ProjectBuildConfiguration;
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = std::path::Path::new("Build.slnx");
        std::fs::write(root.join("App.csproj"), "<Project />").unwrap();
        std::fs::write(root.join(manifest), r#"<Solution><Configurations>
  <BuildType Name="Production" /><Platform Name="Any CPU" /><Platform Name="x64" />
</Configurations><Project Path="App.csproj" /></Solution>"#).unwrap();
        let reading = crate::project_membership(&root, manifest).unwrap();
        assert_eq!(reading.configurations.len(), 2);
        let choice = ProjectBuildConfiguration { configuration: "Production".into(), platform: "Any CPU".into(), framework: None };
        let command = crate::project_members_build(&root, manifest, &reading.manifest_hash, Some(&choice)).unwrap();
        assert_eq!(&command.argv[3..5], ["-p:Configuration=Production", "-p:Platform=Any CPU"]);
        let invalid = ProjectBuildConfiguration { configuration: "Debug".into(), ..choice };
        assert!(crate::project_members_build(&root, manifest, &reading.manifest_hash, Some(&invalid)).is_err());
        let legacy = super::solution_configurations("sln", r#"
GlobalSection(SolutionConfigurationPlatforms) = preSolution
  Release|Any CPU = Release|Any CPU
EndGlobalSection
"#).unwrap();
        assert_eq!(legacy, [ProjectBuildConfiguration { configuration: "Release".into(), platform: "Any CPU".into(), framework: None }]);
    }

    #[test]
    fn solution_build_diagnostics_keep_positions_and_deduplicate_summary_rows() {
        let output = "\x1b[31m/Work/With Spaces/Program.cs(8,12): error CS0103: Unknown name [App.csproj]\x1b[0m\r\n/Work/With Spaces/Program.cs(8,12): error CS0103: Unknown name [App.csproj]\n/Work/F.fs(6,1): warning FS0020: Ignored value\nerror MSB1000: No source position";
        let rows = super::solution_build_diagnostics(output);
        assert_eq!(rows.len(), 2);
        assert_eq!((rows[0].line, rows[0].column), (8, 12));
        assert_eq!(rows[0].path, "/Work/With Spaces/Program.cs");
        assert_eq!(rows[1].code, "FS0020");
    }

    #[test]
    fn solution_build_diagnostics_resolve_project_relative_ranges() {
        use std::path::Path;

        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let app = root.join("sub project/App.csproj");
        let library = root.join("library/Library.csproj");
        let output = format!(
            "Demo.cs(1,68,1,75): error CS0103: Unknown name [{}]\nDemo.cs(2): warning CS0219: Unused variable [{}::TargetFramework=net10.0]",
            app.display(), library.display(),
        );
        let rows = super::solution_build_diagnostics(&output);
        assert_eq!(rows.len(), 2);
        assert_eq!(Path::new(&rows[0].path), root.join("sub project/Demo.cs"));
        assert_eq!(Path::new(&rows[1].path), root.join("library/Demo.cs"));
        assert_eq!((rows[0].line, rows[0].column), (1, 68));
        assert_eq!(rows[0].end, Some(crate::BuildDiagnosticEnd::Position { line: 1, column: 75 }));
        assert!(rows[1].end.is_none());
        assert_eq!((rows[1].line, rows[1].column), (2, 1));
    }

    #[test]
    fn solution_build_binds_saved_solution_and_requires_saved_members() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = std::path::Path::new("Build With Spaces.slnx");
        let source = r#"<Solution><Project Path="App.csproj" /></Solution>"#;
        std::fs::write(root.join(manifest), source).unwrap();
        let reading = crate::project_membership(&root, manifest).unwrap();
        assert!(reading.can_build);
        assert!(crate::project_members_build(&root, manifest, &reading.manifest_hash, None).is_err());
        std::fs::write(root.join("App.csproj"), "<Project />").unwrap();
        let command = crate::project_members_build(&root, manifest, &reading.manifest_hash, None).unwrap();
        assert_eq!(command.cwd, root);
        assert_eq!(command.argv, ["dotnet", "build", "--nologo", root.join(manifest).to_str().unwrap()]);
        assert!(reading.can_rebuild);
        let rebuild = crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
            None, crate::ProjectBuildOperation::Rebuild).unwrap();
        assert_eq!(rebuild.argv, ["dotnet", "build", "--nologo", "--no-incremental", root.join(manifest).to_str().unwrap()]);
        assert!(reading.can_clean);
        let clean = crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
            None, crate::ProjectBuildOperation::Clean).unwrap();
        assert_eq!(clean.argv, ["dotnet", "clean", "--nologo", root.join(manifest).to_str().unwrap()]);
        assert!(reading.can_publish);
        let publish = crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
            None, crate::ProjectBuildOperation::Publish).unwrap();
        assert_eq!(publish.argv, ["dotnet", "publish", "--nologo", root.join(manifest).to_str().unwrap()]);
        std::fs::write(root.join(manifest), format!("{source}\n")).unwrap();
        assert!(crate::project_members_build(&root, manifest, &reading.manifest_hash, None).is_err());
        assert!(crate::project_members_build_operation(&root, manifest, &reading.manifest_hash,
            None, crate::ProjectBuildOperation::Publish).is_err());
    }

    #[test]
    fn managed_reference_membership_edit_preserves_xml_and_rejects_cycles() {
        use crate::{project_membership, project_membership_edit, ProjectMemberOperation};
        use std::path::Path;

        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let manifest = Path::new("app/App.csproj");
        let member = "library/More & Tools.csproj";
        std::fs::create_dir_all(root.join("app")).unwrap();
        std::fs::create_dir_all(root.join("library")).unwrap();
        let source = concat!(
            "\u{feff}<m:Project xmlns:m=\"http://schemas.microsoft.com/developer/msbuild/2003\">\r\n",
            "  <!-- keep -->\r\n",
            "  <m:ItemGroup Condition=\"false\"><m:ProjectReference Include=\"Other.csproj\" /></m:ItemGroup>\r\n",
            "</m:Project>\r\n",
        );
        std::fs::write(root.join(manifest), source).unwrap();
        std::fs::write(root.join(member),
            r#"<Project><ItemGroup><ProjectReference Include="Bridge.csproj" /></ItemGroup></Project>"#).unwrap();
        std::fs::write(root.join("library/Bridge.csproj"),
            r#"<Project><ItemGroup><ProjectReference Include="../app/App.csproj" /></ItemGroup></Project>"#).unwrap();
        let reading = project_membership(root, manifest).unwrap();
        assert!(reading.can_edit_members && reading.members.is_empty());
        assert!(project_membership_edit(root, manifest, &reading.manifest_hash, member, ProjectMemberOperation::Add)
            .unwrap_err().to_string().contains("project cycle"));

        std::fs::write(root.join(member), "<Project />").unwrap();
        let (before, added) = project_membership_edit(root, manifest, &reading.manifest_hash,
            member, ProjectMemberOperation::Add).unwrap();
        assert_eq!(before, source);
        assert_eq!(added, source.replace("</m:Project>", concat!(
            "  <m:ItemGroup>\r\n",
            "    <m:ProjectReference Include=\"../library/More &amp; Tools.csproj\" />\r\n",
            "  </m:ItemGroup>\r\n",
            "</m:Project>",
        )));
        assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
        std::fs::write(root.join(manifest), &added).unwrap();
        assert_eq!(project_membership(root, manifest).unwrap().members, [member]);
        assert!(project_membership_edit(root, manifest, &reading.manifest_hash,
            member, ProjectMemberOperation::Remove).is_err());
        std::fs::remove_file(root.join(member)).unwrap();
        let hash = project_membership(root, manifest).unwrap().manifest_hash;
        let (_, removed) = project_membership_edit(root, manifest, &hash, member, ProjectMemberOperation::Remove).unwrap();
        assert_eq!(removed, source.replace("</m:Project>", "  <m:ItemGroup>\r\n  </m:ItemGroup>\r\n</m:Project>"));
        assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), added);
    }

    #[test]
    fn sln_membership_edit_preserves_other_projects_and_solution_settings() {
        use crate::{project_membership, project_membership_edit, ProjectMemberOperation};
        use std::path::Path;

        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let solution = Path::new("solutions/App.sln");
        let member = "tools/More, Tools.fsproj";
        let old = "{2F816204-A120-43E8-A24C-C77F722D09C1}";
        let keep = "{0A7183FB-04B3-4F45-B69F-DAB9B56AB054}";
        std::fs::create_dir_all(root.join("solutions")).unwrap();
        std::fs::create_dir_all(root.join("tools")).unwrap();
        std::fs::write(root.join(member), concat!(
            "<Project><PropertyGroup><Configurations>Production;Staging</Configurations>",
            "<Platforms>arm64;x64</Platforms></PropertyGroup></Project>",
        )).unwrap();
        let source = format!(concat!(
            "\u{feff}Microsoft Visual Studio Solution File, Format Version 12.00\n",
            "# keep this comment\n",
            "Project(\"{{FAE04EC0-301F-11D3-BF4B-00C04F79EFBC}}\") = \"App\", \"App.csproj\", \"{0}\"\n",
            "\tProjectSection(ProjectDependencies) = postProject\n\t\t{1} = {1}\n\tEndProjectSection\nEndProject\n",
            "Project(\"{{FAE04EC0-301F-11D3-BF4B-00C04F79EFBC}}\") = \"Old\", \"Old.csproj\", \"{1}\"\nEndProject\n",
            "Global\n",
            "\tGlobalSection(SolutionConfigurationPlatforms) = preSolution\n\t\tRelease|x64 = Release|x64\n",
            "\t\tRelease|Any CPU = Release|Any CPU\n\tEndGlobalSection\n",
            "\tGlobalSection(ProjectConfigurationPlatforms) = postSolution\n\t\t{0}.Release|x64.Build.0 = Release|Any CPU\n",
            "\t\t{1}.Release|x64.Build.0 = Release|Any CPU\n\tEndGlobalSection\n",
            "\tGlobalSection(NestedProjects) = preSolution\n\t\t{1} = {{FOLDER}}\n\tEndGlobalSection\nEndGlobal\n",
        ), keep, old).replace('\n', "\r\n");
        std::fs::write(root.join(solution), &source).unwrap();
        let reading = project_membership(root, solution).unwrap();
        assert!(reading.can_edit_members);
        let (before, added) = project_membership_edit(root, solution, &reading.manifest_hash,
            member, ProjectMemberOperation::Add).unwrap();
        assert_eq!(before, source);
        assert!(added.contains(r#""More, Tools", "..\tools\More, Tools.fsproj""#));
        assert!(added.contains(".Release|x64.ActiveCfg = Production|x64\r\n"));
        assert!(added.contains(".Release|x64.Build.0 = Production|x64\r\n"));
        assert!(added.contains(".Release|Any CPU.ActiveCfg = Production|arm64\r\n"));
        assert!(added.starts_with('\u{feff}'));
        assert_eq!(std::fs::read_to_string(root.join(solution)).unwrap(), source);

        std::fs::write(root.join(solution), &added).unwrap();
        let old_path = "solutions/Old.csproj";
        assert!(project_membership_edit(root, solution, &reading.manifest_hash,
            old_path, ProjectMemberOperation::Remove).is_err());
        let hash = project_membership(root, solution).unwrap().manifest_hash;
        let (_, removed) = project_membership_edit(root, solution, &hash,
            old_path, ProjectMemberOperation::Remove).unwrap();
        assert!(!removed.contains(old));
        assert!(removed.contains(&format!("{keep}.Release|x64.Build.0 = Release|Any CPU\r\n")));
        assert!(removed.contains("# keep this comment\r\n"));
        assert!(removed.contains("More, Tools.fsproj"));
        assert_eq!(std::fs::read_to_string(root.join(solution)).unwrap(), added);
    }

    #[test]
    fn slnx_membership_edit_preserves_source_and_removes_incoming_build_order_edges() {
        use crate::{project_membership, project_membership_edit, ProjectMemberOperation};
        use std::path::Path;
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let solution = Path::new("solutions/App.slnx");
        let member = "library & tools/Tool.fsproj";
        std::fs::create_dir_all(root.join("solutions")).unwrap();
        std::fs::create_dir_all(root.join("library & tools")).unwrap();
        std::fs::write(root.join(member), "<Project />").unwrap();
        let original = "\u{feff}<Solution />\r\n";
        std::fs::write(root.join(solution), original).unwrap();
        let inspected = project_membership(root, solution).unwrap();
        assert!(inspected.can_edit_members);
        let (before, after) = project_membership_edit(root, solution, &inspected.manifest_hash,
            member, ProjectMemberOperation::Add).unwrap();
        assert_eq!(before, original);
        assert!(after.starts_with('\u{feff}') && after.contains("../library &amp; tools/Tool.fsproj\" />\r\n"));
        assert_eq!(std::fs::read_to_string(root.join(solution)).unwrap(), original);
        let with_edge = after.replace("</Solution>", concat!(
            "  <!-- retain -->\r\n", "  <Project Path=\"App.csproj\">\r\n",
            "    <BuildDependency Project=\"../library &amp; tools/Tool.fsproj\" />\r\n",
            "  </Project>\r\n", "</Solution>"));
        std::fs::write(root.join(solution), &with_edge).unwrap();
        assert!(project_membership_edit(root, solution, &inspected.manifest_hash, member, ProjectMemberOperation::Remove).is_err());
        let hash = project_membership(root, solution).unwrap().manifest_hash;
        let (_, after) = project_membership_edit(root, solution, &hash, member, ProjectMemberOperation::Remove).unwrap();
        assert!(after.contains("  <!-- retain -->\r\n  <Project Path=\"App.csproj\">"));
        assert!(!after.contains("Tool.fsproj"));
        assert_eq!(std::fs::read_to_string(root.join(solution)).unwrap(), with_edge);
    }

    #[test]
    fn solution_members_normalize_relative_paths_without_running_msbuild() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path();
        std::fs::create_dir(root.join("solutions")).unwrap();
        let legacy = r#"Microsoft Visual Studio Solution File, Format Version 12.00
Project("{FAKE}") = "Tests, Linux", "..\tests\Tests.csproj", "{ID}"
EndProject
Project("{FOLDER}") = "Logical folder", "Logical folder", "{ID2}"
EndProject
"#;
        let xml = r#"<Solution><Folder Name="/Tests/"><Project Path="../tests/Tests.csproj" /></Folder></Solution>"#;
        for (name, text) in [("All.sln", legacy), ("All.slnx", xml)] {
            let relative = std::path::Path::new("solutions").join(name);
            std::fs::write(root.join(&relative), text).unwrap();
            assert_eq!(crate::project_members(root, &relative).unwrap(), ["tests/Tests.csproj"]);
        }
        assert!(!root.join("tests").exists());
    }

    #[test]
    fn a_solution_member_cannot_escape_its_workspace_or_alias_a_duplicate() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path();
        let manifest = std::path::Path::new("All.slnx");
        for (text, expected) in [
            (r#"<Solution><Project Path="../escape/Bad.csproj" /></Solution>"#, "escapes"),
            (r#"<Solution><Project Path="C:\Bad.csproj" /></Solution>"#, "relative"),
            (r#"<Solution><Project Path="src/A.csproj" /><Project Path="./src/A.csproj" /></Solution>"#, "twice"),
        ] {
            std::fs::write(root.join(manifest), text).unwrap();
            assert!(crate::project_members(root, manifest).unwrap_err().to_string().contains(expected));
        }
    }

    #[test]
    fn source_test_csharp_scope_is_one_explicit_project() {
        let temp = tempfile::tempdir().unwrap();
        let root = temp.path();
        std::fs::write(root.join("a.csproj"), "<Project />").unwrap();
        std::fs::write(root.join("all.sln"), "").unwrap();
        let source = root.join("Tests.cs");
        std::fs::write(&source, "").unwrap();
        let command = super::test_command(root, &source, "").unwrap();
        assert_eq!(
            command.argv,
            vec![
                "dotnet".to_string(),
                "test".to_string(),
                root.join("a.csproj").to_string_lossy().into_owned()
            ]
        );
        std::fs::write(root.join("b.csproj"), "<Project />").unwrap();
        assert!(
            super::test_command(root, &source, "")
                .unwrap_err()
                .contains("ambiguous")
        );
    }
    #[test]
    fn source_test_managed_runner_uses_its_language_manifest() {
        for (language, source, manifest) in [
            ("fsharp", "Cases.fs", "Checks.fsproj"),
            ("vb", "Cases.vb", "Checks.vbproj"),
        ] {
            let temp = tempfile::tempdir().unwrap();
            let root = temp.path().canonicalize().unwrap();
            let project = root.join(manifest);
            std::fs::write(&project, "<Project />").unwrap();
            std::fs::write(root.join("Neighbor.csproj"), "<Project />").unwrap();
            let command = crate::testing::test_command(&root, &root.join(source), "Selected", language).unwrap();
            assert_eq!(command.argv[2], project.to_str().unwrap());
            assert_eq!(command.argv[4], "FullyQualifiedName~Selected");
        }
    }

}
</storycode:copy>

<storycode:file path="crates/hick-plugins/src/csharp.rs"><storycode:paste select="#f-e6a9a65f387a-PLUGIN"/><storycode:paste select="#f-e6a9a65f387a-LSP_INSTALLER"/><storycode:paste select="#f-e6a9a65f387a-DAP_INSTALLER"/><storycode:paste select="#f-e6a9a65f387a-NETCOREDBG"/><storycode:paste select="#f-e6a9a65f387a-test_command"/><storycode:paste select="#csharp-test-scope-witness"/></storycode:file>

</storycode:doc>
