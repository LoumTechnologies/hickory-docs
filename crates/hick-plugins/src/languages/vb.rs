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
        crate::csharp::MANAGED_DEBUGGER,
        crate::csharp::MANAGED_PROCESS_ATTACH,
        crate::csharp::MANAGED_COVERAGE,
        crate::csharp::MANAGED_TEST_RUNNER,
        crate::csharp::managed_profiler("vbproj"),
    ],
};
