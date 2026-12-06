<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/vb.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-6420a98a0a58"></a>
## `crates/hick-plugins/src/languages/vb.rs`

<a id="f-6420a98a0a58-PLUGIN"></a>
### `PLUGIN`

The language registers its own `*.vbproj` project discovery and reuses the CoreCLR build and debugger declarations. The launch engine keeps the selected manifest and source path through the session. The pinned Visual Basic language server loads projects in the background so slow project discovery can run independently of stdio message handling. The .NET 10 SDK project below gives loose Visual Basic blocks a Roslyn compilation inside the private analysis directory.

<storycode:copy id="f-6420a98a0a58-PLUGIN">
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "vb",
    languages: &["vb"],
    interfaces: &[
        Interface::Project { markers: &["*.vbproj"] },
        crate::csharp::managed_import_organizer(None),
        crate::csharp::managed_build("*.vbproj", "a matching .vbproj project containing the source"),
        Interface::Syntax {
            file_names: &[],
            extensions: &[("vb", "vb", crate::routing::Highlight::Editor)],
        },
        Interface::Lsp {
            candidates: &[
                LspCandidate { bin: "VbNet.LanguageServer", args: &["--stdio"] },
                LspCandidate { bin: "vbnet-ls", args: &["--stdio"] },
            ],
            project_dirs: &[".hick-cache/servers/vbnet"],
            installer: Some(&LSP_INSTALLER),
        },
        crate::csharp::MANAGED_DEBUGGER,
        crate::csharp::MANAGED_PROCESS_ATTACH,
        crate::csharp::MANAGED_PROCESS_PROFILING,
        crate::csharp::MANAGED_COVERAGE,
        crate::csharp::MANAGED_TEST_RUNNER,
        Interface::ProjectProfiling(&[
            crate::csharp::managed_profiler("vbproj"),
            crate::csharp::managed_test_profiler("vbproj"),
        ]),
    ],
};

pub(crate) const ANALYSIS_PROJECT: crate::lsp_discovery::StandaloneProject =
    crate::lsp_discovery::StandaloneProject {
        language: "vb",
        extension: "vbproj",
        file_name: "Hickory.Analysis.vbproj",
        source_extensions: &["vb"],
        render: |_| r#"<Project Sdk="Microsoft.NET.Sdk">
  <PropertyGroup>
    <TargetFramework>net10.0</TargetFramework>
    <RootNamespace></RootNamespace>
  </PropertyGroup>
</Project>
"#.into(),
    };

const LSP_INSTALLER: Installer = Installer {
    language: "vb",
    tool: "curl",
    package: "vbnet-ls",
    command: "",
    assets: &[
        Asset {
            os: "linux",
            arch: "x86_64",
            url: "https://github.com/DNAKode/vbnet-lsp/releases/download/v0.1.21/vbnet-language-server-linux-x64.tar.gz",
            sha256: "94bc9ca6d00061fc412ff468b1185384f43b3cdf9596a2484fff9a4b53064018",
            unpack: "tar",
            into: "vbnet",
        },
        Asset {
            os: "macos",
            arch: "x86_64",
            url: "https://github.com/DNAKode/vbnet-lsp/releases/download/v0.1.21/vbnet-language-server-osx-x64.tar.gz",
            sha256: "aadd073bf2a52f5df39e196cd9cfa8a1efc9698bda391ee816808f7f52b5baa9",
            unpack: "tar",
            into: "vbnet",
        },
        Asset {
            os: "macos",
            arch: "aarch64",
            url: "https://github.com/DNAKode/vbnet-lsp/releases/download/v0.1.21/vbnet-language-server-osx-arm64.tar.gz",
            sha256: "50f5d5308fbcfea42c5cf76cbbac6fc5c1366aeab1e2a15e87d59713b05f88ac",
            unpack: "tar",
            into: "vbnet",
        },
        Asset {
            os: "windows",
            arch: "x86_64",
            url: "https://github.com/DNAKode/vbnet-lsp/releases/download/v0.1.21/vbnet-language-server-win-x64.zip",
            sha256: "cfb7ce7a2f62d17422f35d5a4c822eb5b2063131d8f3089294a1f2ef08d6b5f3",
            unpack: "unzip",
            into: "vbnet",
        },
    ],
    reason: "vbnet-ls provides Visual Basic language intelligence and requires the .NET 10 SDK",
};
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/vb.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-plugins/src/languages/vb.rs"><storycode:paste select="#f-6420a98a0a58-PLUGIN"/></storycode:file>

</storycode:doc>
