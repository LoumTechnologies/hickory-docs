<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/fsharp.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-830b8d6cc605"></a>
## `crates/hick-plugins/src/languages/fsharp.rs`

<a id="f-830b8d6cc605-PLUGIN"></a>
### `PLUGIN`

The language registers its own `*.fsproj` project discovery and reuses the CoreCLR build and debugger declarations. The launch engine keeps the selected manifest and source path through the session.

<storycode:copy id="f-830b8d6cc605-PLUGIN">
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
        crate::csharp::MANAGED_DEBUGGER,
        crate::csharp::MANAGED_PROCESS_ATTACH,
        crate::csharp::MANAGED_COVERAGE,
        crate::csharp::MANAGED_TEST_RUNNER,
        crate::csharp::managed_profiler("fsproj"),
    ],
};
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/fsharp.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-plugins/src/languages/fsharp.rs"><storycode:paste select="#f-830b8d6cc605-PLUGIN"/></storycode:file>

</storycode:doc>
