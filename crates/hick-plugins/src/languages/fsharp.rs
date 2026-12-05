use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "fsharp",
    languages: &["fsharp"],
    interfaces: &[
        Interface::Project { markers: &["*.fsproj"] },
        crate::csharp::managed_build("*.fsproj", "a matching .fsproj project containing the source"),
        Interface::Syntax {
            file_names: &[],
            extensions: &[
                ("fs", "fsharp", crate::routing::Highlight::Editor),
                ("fsx", "fsharp", crate::routing::Highlight::Editor),
            ],
        },
        Interface::Lsp {
            candidates: &[LspCandidate { bin: "fsautocomplete", args: &[] }],
            project_dirs: &[".hick-cache/servers/dotnet"],
            installer: Some(&LSP_INSTALLER),
        },
        crate::csharp::MANAGED_DEBUGGER,
        crate::csharp::MANAGED_PROCESS_ATTACH,
        crate::csharp::MANAGED_COVERAGE,
        crate::csharp::MANAGED_TEST_RUNNER,
        crate::csharp::managed_profiler("fsproj"),
    ],
};

// The .NET tool and writable SDK state use the same project-local layout as C#.
const LSP_INSTALLER: Installer = Installer {
    language: "fsharp",
    tool: "dotnet",
    package: "fsautocomplete",
    command: "DOTNET_CLI_HOME={prefix}/dotnet DOTNET_CLI_TELEMETRY_OPTOUT=1 NUGET_PACKAGES={prefix}/dotnet/nuget dotnet tool install --tool-path {prefix}/dotnet --version 0.86.1 fsautocomplete",
    assets: &[],
    reason: "FsAutoComplete provides F# language intelligence and requires the .NET 10 runtime",
};
