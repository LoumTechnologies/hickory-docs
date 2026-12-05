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
