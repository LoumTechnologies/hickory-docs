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
                ("fsi", "fsharp", crate::routing::Highlight::Editor),
                ("fsx", "fsharp", crate::routing::Highlight::Editor),
            ],
        },
        Interface::DeclarationFiles { extensions: &["fsi"] },
        Interface::ScriptRunner { extensions: &["fsx"], command: fsi_command },
        Interface::Lsp {
            candidates: &[LspCandidate { bin: "fsautocomplete", args: &[] }],
            project_dirs: &[".hick-cache/servers/dotnet"],
            installer: Some(&LSP_INSTALLER),
        },
        crate::csharp::MANAGED_DEBUGGER,
        crate::csharp::MANAGED_PROCESS_ATTACH,
        crate::csharp::MANAGED_PROCESS_PROFILING,
        crate::csharp::MANAGED_COVERAGE,
        crate::csharp::MANAGED_TEST_RUNNER,
        Interface::ProjectProfiling(&[
            crate::csharp::managed_profiler("fsproj"),
            crate::csharp::managed_test_profiler("fsproj"),
        ]),
    ],
};

fn fsi_command(path: &std::path::Path) -> Vec<String> {
    vec!["dotnet".into(), "fsi".into(), "--exec".into(), path.to_string_lossy().into_owned(), "--".into()]
}

pub(crate) const ANALYSIS_PROJECT: crate::lsp_discovery::StandaloneProject =
    crate::lsp_discovery::StandaloneProject {
        language: "fsharp",
        extension: "fsproj",
        file_name: "Hickory.Analysis.fsproj",
        source_extensions: &["fs", "fsi"],
        render: analysis_project,
    };

fn analysis_project(sources: &[&str]) -> String {
    let mut manifest = String::from(
        "<Project Sdk=\"Microsoft.NET.Sdk\">\n  <PropertyGroup>\n    <TargetFramework>net10.0</TargetFramework>\n  </PropertyGroup>\n  <ItemGroup>\n",
    );
    for source in sources {
        if source.chars().any(char::is_control) {
            continue;
        }
        manifest.push_str("    <Compile Include=\"./");
        for ch in source.chars() {
            manifest.push_str(match ch {
                '%' => "%25",
                '$' => "%24",
                '@' => "%40",
                '\'' => "%27",
                '(' => "%28",
                ')' => "%29",
                ';' => "%3B",
                '?' => "%3F",
                '*' => "%2A",
                '"' => "&quot;",
                '&' => "&amp;",
                '<' => "&lt;",
                '>' => "&gt;",
                '\\' => "/",
                other => {
                    manifest.push(other);
                    continue;
                }
            });
        }
        manifest.push_str("\" />\n");
    }
    manifest.push_str("  </ItemGroup>\n</Project>\n");
    manifest
}

// The .NET tool and writable SDK state use the same project-local layout as C#.
const LSP_INSTALLER: Installer = Installer {
    language: "fsharp",
    tool: "dotnet",
    package: "fsautocomplete",
    command: "DOTNET_CLI_HOME={prefix}/dotnet DOTNET_CLI_TELEMETRY_OPTOUT=1 NUGET_PACKAGES={prefix}/dotnet/nuget dotnet tool install --tool-path {prefix}/dotnet --version 0.86.1 fsautocomplete",
    assets: &[],
    reason: "FsAutoComplete provides F# language intelligence and requires the .NET 10 runtime",
};
