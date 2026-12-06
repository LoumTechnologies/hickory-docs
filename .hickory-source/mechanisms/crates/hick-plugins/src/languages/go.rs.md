<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/go.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-9b16480d1289"></a>
## `crates/hick-plugins/src/languages/go.rs`

<a id="f-9b16480d1289-PLUGIN"></a>
### `PLUGIN`

The service profiles use the running application's standard Go handlers.
Retained heap and cumulative allocations select different metrics from the
pprof response. Blocking measures waiting stacks. Mutex contention measures
the stacks that held up other goroutines. The contention recipes request a
timed delta while the service's runtime records the events.

Go profiling uses the selected package's tests. Find its module through
`go.mod` and check for saved test files without invoking Go. The heap, blocking
and mutex recipes use different runtime measurements and collector identities.
Each stores its pprof report and test binary in the run's cache directory.

Projects Test uses the same checked package patterns as Build. A workfile
sets `GOWORK` to the selected saved file and passes each member as its own
pattern. Selecting a module uses its standalone context. Passing `-count=1`
runs the tests again even when Go has cached a previous successful result. The
coverage action for `go.mod` preserves that standalone module scope. For
`go.work`, coverage reuses Projects Test's explicit workfile and package
patterns. Go lists the files selected for the build so profile filenames can
be bound to the right saved sources, including members outside the workfile
directory but inside the open folder.
Default Analyze sends the same package patterns to Go vet. Formatting
runs gofmt in diff mode on saved workspace or module files. For each hunk,
Problems points to the first changed line in the original source. The existing parser
for positioned Go messages handles vet findings, with file paths resolved
from the saved manifest’s directory and UTF-8 columns verified against the
saved source.

Go's vulnerability scanner starts from a module directory. A workspace run
starts in its first saved module, selects the saved workfile explicitly, and
passes one package pattern per member. A standalone check disables workspace
discovery. Problems links reported call traces using Go's byte columns.

<storycode:copy id="f-9b16480d1289-PLUGIN">
use super::{dap, dap_install, lsp};
use crate::*;
fn has_go_tests(directory: &std::path::Path) -> bool {
    std::fs::read_dir(directory).is_ok_and(|entries| {
        entries.filter_map(std::result::Result::ok).any(|entry| {
            entry.file_type().is_ok_and(|kind| kind.is_file())
                && entry.file_name().to_str().is_some_and(|name| name.ends_with("_test.go"))
        })
    })
}

const GO_TEST_HEAP: ProjectProfiler = ProjectProfiler {
    manifest: ProfilerManifest::FileName("go.mod"),
    label: "Go test heap",
    collector: "go test heap pprof",
    argv: &["go", "test", "-count=1", "-memprofile={report}", "-o", "{report}.test", ".", "-args"],
    version_argv: &["go", "version"],
    format: "pprof",
    report_name: "heap.pprof",
    export: None,
    interrupt_collector_first: false,
    program: ProfilerProgram::SelectedDirectory(has_go_tests),
    configurations: &[],
};

pub static PLUGIN: Plugin = Plugin {
    id: "go",
    languages: &["go"],
    interfaces: &[
        Interface::TestCoverage(CoverageProvider::GoCoverprofile),
        Interface::ProjectCoverage {
            language: |path, _| matches!(path.file_name()?.to_str()?, "go.mod" | "go.work").then_some("go"),
            scope: ProjectCoverageScope::Manifest,
            requires_test: true,
        },
        Interface::EndpointProfiling {
            label: "Go pprof",
            profiles: &[
                EndpointProfiler {
                    id: "cpu",
                    label: "CPU samples",
                    collector: "Go HTTP pprof",
                    path: "/debug/pprof/profile",
                    format: "pprof",
                    aggregation: "pprof:cpu",
                    duration_parameter: Some("seconds"),
                },
                EndpointProfiler {
                    id: "heap",
                    label: "Heap snapshot",
                    collector: "Go HTTP pprof",
                    path: "/debug/pprof/heap",
                    format: "pprof",
                    aggregation: "pprof:inuse_space",
                    duration_parameter: None,
                },
                EndpointProfiler {
                    id: "allocations",
                    label: "Allocation snapshot",
                    collector: "Go HTTP pprof",
                    path: "/debug/pprof/allocs",
                    format: "pprof",
                    aggregation: "pprof:alloc_space",
                    duration_parameter: None,
                },
                EndpointProfiler {
                    id: "blocking",
                    label: "Goroutine blocking",
                    collector: "Go HTTP pprof",
                    path: "/debug/pprof/block",
                    format: "pprof",
                    aggregation: "pprof:delay",
                    duration_parameter: Some("seconds"),
                },
                EndpointProfiler {
                    id: "mutex",
                    label: "Mutex contention",
                    collector: "Go HTTP pprof",
                    path: "/debug/pprof/mutex",
                    format: "pprof",
                    aggregation: "pprof:delay",
                    duration_parameter: Some("seconds"),
                },
            ],
        },
        Interface::ProjectProfiling(&[
            GO_TEST_HEAP,
            ProjectProfiler {
                label: "Go test blocking",
                collector: "go test blocking pprof",
                argv: &["go", "test", "-count=1", "-blockprofile={report}", "-blockprofilerate=1", "-o", "{report}.test", ".", "-args"],
                report_name: "block.pprof",
                ..GO_TEST_HEAP
            },
            ProjectProfiler {
                label: "Go test mutex contention",
                collector: "go test mutex contention pprof",
                argv: &["go", "test", "-count=1", "-mutexprofile={report}", "-mutexprofilefraction=1", "-o", "{report}.test", ".", "-args"],
                report_name: "mutex.pprof",
                ..GO_TEST_HEAP
            },
        ]),
        Interface::Structure {
            languages: &["go"],
            language: |_| "go",
            grammar: |_| Some(tree_sitter_go::LANGUAGE.into()),
        },
        Interface::Project {
            markers: &["go.mod", "go.work"],
        },
        Interface::ProjectMembers {
            edit: Some(ProjectMembershipEditor {
                supports: |path, _| is_go_workspace(path),
                plan: edit_go_workspace_members,
            }),
            extensions: &[],
            matches_name: |name| matches!(name, "go.mod" | "go.work"),
            read: |_, path, source| go_project_members(path, source),
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |_| true,
                configurations: |_, _, _| Ok(Vec::new()),
                command: Some(|root, path, source, _| go_project_command(root, path, source, &["build"])),
                rebuild: Some(|root, path, source, _| go_project_command(root, path, source, &["build", "-a"])),
                clean: None,
                additional_commands: &[AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Test,
                    configurations: None,
                    available: |_| true,
                    command: |root, path, source, _| go_project_command(root, path, source, &["test", "-count=1"]),
                }, AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Analyze,
                    configurations: Some(|_, _, _| Ok(vec![
                        ProjectBuildConfiguration {
                            configuration: "Formatting".into(), platform: "gofmt".into(), framework: None,
                        },
                        ProjectBuildConfiguration {
                            configuration: "Package vulnerabilities".into(),
                            platform: "govulncheck".into(), framework: None,
                        },
                    ])),
                    available: |_| true,
                    command: |root, path, source, selection| match selection {
                        Some(choice) if choice.platform == "govulncheck" => go_vulnerability_check(root, path, source),
                        Some(_) => go_format_check(root, path, source),
                        None => go_project_command(root, path, source, &["vet"]),
                    },
                }],
                diagnostics: go_build_diagnostics,
                source_extensions: &["go"],
            }),
        },
        Interface::ProjectPackages {
            extensions: &[],
            file_names: &["go.mod", "go.work"],
            read: go_packages,
            read_restore: |_| Some(go_vendored_packages),
            restore_command: go_download,
            resolve_command: None,
            check_updates: Some(go_check_updates),
            update_report: Some(PackageUpdateReportProvider {
                command: go_update_report_command,
                parse: |manifest, _, output| read_go_update_report(manifest, output),
                updates_exit_code: None,
                report_on_stderr: false,
                fold_name: None,
                can_review: None,
                can_review_shared: None,
            }),
            shared_versions: None,
            edit: |path| (!is_go_workspace(path)).then_some(edit_go_requirement),
        },
        Interface::TypedClient {
            languages: &["go"],
            target: crate::typed_client::emit::Target::Go,
        },
        Interface::TestRunner {
            debug: Some(test_debug_command),
            plan: test_command,
            detect: Some(crate::testing::candidates::go),
            scope: crate::testing::Scope::Package,
        },
        Interface::Syntax {
            file_names: &[],
            extensions: &[("go", "go", crate::routing::Highlight::Editor)],
        },
        Interface::Lsp {
            candidates: lsp::C_GO,
            project_dirs: &[],
            installer: None,
        },
        Interface::Dap {
            candidates: dap::C_GO,
            project_dirs: &[".hick-cache/adapters/delve"],
            installer: Some(&dap_install::GO),
        },
        Interface::CodeModel {
            bin: "hick-model-go",
        },
    ],
};
</storycode:copy>
<a id="f-9b16480d1289-test_command"></a>
### `test_command`

Run and Debug both use the test package directory. Debug also returns the
owning module and the exact name for compiler verification. In a literate
workspace the manifest comes from the captured construction, where the Go
file and its module can be inspected before materialization.

<storycode:copy id="f-9b16480d1289-test_command">
fn test_command(
    root: &std::path::Path,
    file: &std::path::Path,
    name: &str,
) -> Result<crate::testing::TestCommand, String> {
    use crate::testing::{TestCommand, nearest};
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

    nearest(root, file, "go.mod")
        .ok_or_else(|| format!("{rel} is not inside a module: no go.mod above it"))?;
    let dir = file.parent().unwrap_or(root).to_path_buf();
    let mut argv = vec![s("go"), s("test"), s(".")];
    if !name.is_empty() {
        argv.push(s("-run"));
        argv.push(format!("^{name}$"));
    }
    Ok(TestCommand {
        title,
        cwd: dir,
        argv,
    })
}

fn test_debug_command(
    root: &std::path::Path,
    file: &std::path::Path,
    name: &str,
    manifest: Option<&std::path::Path>,
) -> Result<crate::testing::TestDebugCommand, String> {
    use crate::testing::{TestDebugCommand, TestDebugPreparation, nearest};
    let cwd = file.parent().filter(|directory| directory.starts_with(root))
        .ok_or("Choose a Go test source inside the workspace")?;
    if !file.file_name().and_then(|file| file.to_str()).is_some_and(|file| file.ends_with("_test.go"))
        || !crate::testing::candidates::go_test_name(name)
    {
        return Err("Choose a nameable Go test in a _test.go file".into());
    }
    let manifest = match manifest {
        Some(manifest) if manifest.file_name().is_some_and(|file| file == "go.mod")
            && manifest.parent().is_some_and(|directory| directory.starts_with(root) && cwd.starts_with(directory)) =>
            manifest.to_owned(),
        Some(_) => return Err("The admitted go.mod does not own this test package".into()),
        None => {
            let directory = nearest(root, file, "go.mod").ok_or("No go.mod owns this test package")?;
            let manifest = directory.join("go.mod");
            crate::read_project_manifest(root, &manifest).map_err(|error| format!("{error:#}"))?;
            manifest
        }
    };
    Ok(TestDebugCommand {
        title: format!("Debug Go test: {name}"),
        cwd: cwd.to_owned(),
        program: file.to_owned(),
        launch: serde_json::json!({"mode": "exec", "args": ["-test.run", format!("^{name}$"), "-test.count=1"]}),
        framework: "go-test",
        preparation: Some(TestDebugPreparation::GoPackage { manifest, name: name.to_owned() }),
    })
}
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/go.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

### Read and review saved Go module requirements

A Go module requirement can be a single directive or a line in a block.
Report indirect annotations and the replacement selected by the saved
manifest. A version-specific replacement wins over a replacement for all
versions of the same module. The reader needs only the saved manifest.

<storycode:copy id="go-package-reading">
struct GoRequirement {
    name: String,
    version: String,
    version_span: std::ops::Range<usize>,
    line_span: std::ops::Range<usize>,
    indirect: bool,
}

type GoReplacements = std::collections::HashMap<(String, Option<String>), String>;

struct GoWorkspaceMember {
    directory: String,
    line_span: std::ops::Range<usize>,
}

struct GoVersion {
    text: String,
    order: GoVersionOrder,
    span: std::ops::Range<usize>,
}

#[derive(Default)]
struct GoManifest {
    module: Option<String>,
    requirements: Vec<GoRequirement>,
    replacements: GoReplacements,
    members: Vec<GoWorkspaceMember>,
    version: Option<GoVersion>,
}

fn go_module_declarations(_: &Path, source: &str) -> anyhow::Result<Vec<ProjectPackage>> {
    let manifest = go_manifest(source)?;
    let mut bytes = 0;
    manifest.requirements.into_iter().map(|row| {
        let mut conditions = Vec::new();
        if row.indirect { conditions.push("Indirect".into()); }
        let replacement = manifest.replacements.get(&(row.name.clone(), Some(row.version.clone())))
            .or_else(|| manifest.replacements.get(&(row.name.clone(), None)));
        if let Some(replacement) = replacement { conditions.push(format!("Replace with {replacement}")); }
        bytes += row.name.len() + row.version.len() + conditions.iter().map(String::len).sum::<usize>();
        anyhow::ensure!(bytes <= 2 * 1024 * 1024, "Go module declarations exceed the inspection limit");
        Ok(ProjectPackage { name: row.name, requirement: Some(row.version), conditions })
    }).collect()
}

fn go_manifest(source: &str) -> anyhow::Result<GoManifest> {
    let manifest = go_directives(source)?;
    anyhow::ensure!(manifest.module.is_some(), "Expected a Go module declaration");
    Ok(manifest)
}

fn go_directives(source: &str) -> anyhow::Result<GoManifest> {
    use anyhow::Context;
    let mut manifest = GoManifest::default();
    let mut block = None;
    let mut lines_at = 0;
    for line in source.split_inclusive('\n') {
        let line_at = lines_at;
        lines_at += line.len();
        let body = if line_at == 0 { line.trim_start_matches('\u{feff}') } else { line };
        let at = line_at + line.len() - body.len();
        let (tokens, comment) = go_module_line(body)?;
        let Some(first) = tokens.first() else { continue };
        let head = &body[first.clone()];
        if head == ")" {
            anyhow::ensure!(block.take().is_some() && tokens.len() == 1, "Unexpected Go module block end");
            continue;
        }
        if block.is_none() && tokens.get(1).is_some_and(|token| &body[token.clone()] == "(") {
            anyhow::ensure!(tokens.len() == 2, "Invalid Go module block start");
            block = Some(head);
            continue;
        }
        let directive = block.unwrap_or(head);
        let args = if block.is_some() { &tokens[..] } else { &tokens[1..] };
        match directive {
            "module" if block.is_none() => {
                anyhow::ensure!(args.len() == 1 && manifest.module.is_none(), "Invalid Go module declaration");
                manifest.module = Some(go_module_value(&body[args[0].clone()])?);
            }
            "go" if block.is_none() => {
                anyhow::ensure!(args.len() == 1 && manifest.version.is_none(), "Invalid Go version declaration");
                let span = args[0].clone();
                let text = body[span.clone()].to_owned();
                manifest.version = Some(GoVersion {
                    order: go_version_order(&text)?, text, span: at + span.start..at + span.end,
                });
            }
            "use" => {
                anyhow::ensure!(args.len() == 1 && manifest.members.len() < 4096, "Invalid Go workspace module list");
                manifest.members.push(GoWorkspaceMember {
                    directory: go_module_value(&body[args[0].clone()])?,
                    line_span: at..lines_at,
                });
            }
            "require" => {
                anyhow::ensure!(args.len() == 2, "Invalid Go require declaration");
                anyhow::ensure!(manifest.requirements.len() < 4096, "Too many Go module requirements");
                let version = args[1].clone();
                manifest.requirements.push(GoRequirement {
                    name: go_module_value(&body[args[0].clone()])?,
                    version: go_module_value(&body[version.clone()])?,
                    version_span: at + version.start..at + version.end,
                    line_span: at..lines_at,
                    indirect: matches!(comment.split_whitespace().collect::<Vec<_>>().as_slice(),
                        ["indirect"] | ["indirect;", _, ..]),
                });
            }
            "replace" => {
                let arrow = args.iter().position(|token| &body[token.clone()] == "=>").context("Missing Go replacement arrow")?;
                anyhow::ensure!((1..=2).contains(&arrow) && (1..=2).contains(&(args.len() - arrow - 1)),
                    "Invalid Go module replacement");
                let old = go_module_value(&body[args[0].clone()])?;
                let version = (arrow == 2).then(|| go_module_value(&body[args[1].clone()])).transpose()?;
                let replacement = args[arrow + 1..].iter()
                    .map(|token| go_module_value(&body[token.clone()])).collect::<anyhow::Result<Vec<_>>>()?.join(" ");
                anyhow::ensure!(manifest.replacements.insert((old, version), replacement).is_none(),
                    "Duplicate Go module replacement");
            }
            _ => {}
        }
    }
    anyhow::ensure!(block.is_none(), "Incomplete Go manifest block");
    Ok(manifest)
}

fn go_module_line(mut line: &str) -> anyhow::Result<(Vec<std::ops::Range<usize>>, &str)> {
    let mut tokens = Vec::new();
    let mut offset = 0;
    while !line.is_empty() {
        let trimmed = line.trim_start_matches([' ', '\t', '\r', '\n']);
        offset += line.len() - trimmed.len();
        line = trimmed;
        if let Some(comment) = line.strip_prefix("//") { return Ok((tokens, comment)); }
        let Some(first) = line.as_bytes().first().copied() else { break };
        let width = match first {
            b'(' | b')' => 1,
            b'=' if line.starts_with("=>") => 2,
            b'"' | b'\x60' => {
                let mut escaped = false;
                let end = line.bytes().enumerate().skip(1).find_map(|(index, byte)| {
                    if escaped { escaped = false; return None }
                    if byte == first { return Some(index + 1) }
                    escaped = first == b'"' && byte == b'\\';
                    None
                });
                anyhow::ensure!(end.is_some(), "Unterminated quoted Go module token");
                end.unwrap()
            }
            _ => line.char_indices().skip(1).find_map(|(index, ch)| {
                (matches!(ch, '(' | ')' | ' ' | '\t' | '\r' | '\n')
                    || line[index..].starts_with("//") || line[index..].starts_with("=>")).then_some(index)
            }).unwrap_or(line.len()),
        };
        tokens.push(offset..offset + width);
        line = &line[width..];
        offset += width;
    }
    Ok((tokens, ""))
}

fn go_module_value(token: &str) -> anyhow::Result<String> {
    if token.starts_with('"') { return Ok(serde_json::from_str(token)?); }
    Ok(token.strip_prefix('\x60').and_then(|token| token.strip_suffix('\x60')).unwrap_or(token).to_owned())
}
</storycode:copy>

The edit changes one version token, removes the selected declaration line or
appends a new requirement. This preserves neighboring directives, comments and
line endings. The shared package plan rechecks the saved manifest before it
offers the draft for review.

<storycode:copy id="go-package-edit">
fn edit_go_requirement(_: &Path, path: &Path, source: &str, change: &PackageEdit) -> anyhow::Result<String> {
    use anyhow::Context;
    let manifest = go_manifest(source)?;
    let name = match change { PackageEdit::Set { name, .. } | PackageEdit::Remove { name } => name };
    anyhow::ensure!(!name.is_empty() && name.len() <= 512 && name.split('/').all(|part| {
        !part.is_empty() && !part.starts_with('.') && !part.ends_with('.')
            && part.bytes().all(|byte| byte.is_ascii_alphanumeric() || b"-._~".contains(&byte))
    }), "Enter a literal Go module path");
    let mut matches = manifest.requirements.iter().filter(|row| row.name == *name);
    let existing = matches.next();
    anyhow::ensure!(matches.next().is_none(), "Several Go requirements use this module path");
    let mut after = source.to_owned();
    match change {
        PackageEdit::Set { version, .. } => {
            anyhow::ensure!(version.len() <= 256, "Go module version is too long");
            let parsed = semver::Version::parse(version.strip_prefix('v').context("Enter a Go version starting with v")?)
                .context("Enter a Go semantic or pseudo-version")?;
            anyhow::ensure!(go_version_matches_path(name, &parsed, version), "The Go version must match the module's major-version suffix");
            if let Some(row) = existing {
                if row.version != *version { after.replace_range(row.version_span.clone(), version); }
            } else {
                let newline = if source.contains("\r\n") { "\r\n" } else { "\n" };
                if !source.ends_with('\n') { after.push_str(newline); }
                after.push_str(&format!("require {name} {version}{newline}"));
            }
        }
        PackageEdit::Remove { .. } => {
            let row = existing.context("This Go module is not declared as a requirement")?;
            after.replace_range(row.line_span.clone(), "");
        }
    }
    go_module_declarations(path, &after).context("The proposed Go manifest is invalid")?;
    Ok(after)
}
fn go_version_matches_path(name: &str, version: &semver::Version, raw: &str) -> bool {
    let tail = name.rsplit('/').next().unwrap_or(name);
    if name.starts_with("gopkg.in/") {
        let tail = tail.strip_suffix("-unstable").unwrap_or(tail);
        return tail.rsplit_once(".v").is_some_and(|(_, major)| {
            major == version.major.to_string() || (major == "1" && raw.starts_with("v0.0.0-"))
        });
    }
    if let Some(major) = tail.strip_prefix('v').filter(|major| !major.is_empty()
        && major.bytes().all(|byte| byte.is_ascii_digit() || byte == b'.'))
    {
        return version.major >= 2 && major == version.major.to_string();
    }
    version.major <= 1 || version.build.as_str() == "incompatible"
}
</storycode:copy>

### Inspect the saved Go vendor inventory

Read the adjacent vendor/modules.txt and compare its explicit requirement
and replacement records to the inspected go.mod. Show only modules whose
package paths were recorded as vendored. The local module links to those
modules through its declared requirements. The vendor inventory lacks the
dependency edges between vendored modules, so the reader leaves those
relationships unreported. A workspace inventory checks all members and
resolves replacements relative to the file that declares them. Workspace
replacements take precedence. This read uses files alone and starts no tool.

<storycode:copy id="go-vendor-package-reading">
#[derive(Default)]
struct GoVendorRow {
    explicit: bool,
    has_packages: bool,
    replacement: Option<String>,
}

fn go_vendored_packages(root: &Path, manifest: &Path, source: &str)
    -> anyhow::Result<Option<(std::path::PathBuf, Vec<ResolvedPackage>)>>
{
    use anyhow::Context;
    use std::io::Read;
    let folder = manifest.parent().context("Missing Go module directory")?;
    let vendor = folder.join("vendor/modules.txt");
    let metadata = match vendor.symlink_metadata() {
        Ok(metadata) => metadata,
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => return Ok(None),
        Err(error) => return Err(error.into()),
    };
    anyhow::ensure!(metadata.is_file() && vendor.canonicalize()? == vendor,
        "Go vendor inventory must be an ordinary file inside the module");
    const LIMIT: u64 = 8 * 1024 * 1024;
    let mut text = String::new();
    std::fs::File::open(&vendor)?.take(LIMIT + 1).read_to_string(&mut text)?;
    anyhow::ensure!(text.len() as u64 <= LIMIT, "Go vendor inventory exceeds the inspection limit");
    let workspace = is_go_workspace(manifest);
    let marked_workspace = text.lines().any(|line| line.trim_end() == "## workspace");
    anyhow::ensure!(workspace == marked_workspace, "Go vendor inventory belongs to a different module scope");
    let (manifests, workspace_replacements) = if workspace {
        let workfile = go_directives(source)?;
        let mut manifests = Vec::new();
        let mut bytes = 0u64;
        for module in go_workspace_manifests(root, folder, workfile.members.into_iter().map(|entry| entry.directory).collect())? {
            let mut content = String::new();
            std::fs::File::open(&module)?.take(2 * 1024 * 1024 + 1).read_to_string(&mut content)?;
            bytes += content.len() as u64;
            anyhow::ensure!(content.len() <= 2 * 1024 * 1024 && bytes <= LIMIT,
                "Go workspace manifests exceed the inspection limit");
            manifests.push((module, go_manifest(&content)?));
        }
        (manifests, workfile.replacements)
    } else {
        (vec![(manifest.to_path_buf(), go_manifest(source)?)], GoReplacements::new())
    };
    let mut replacements = GoReplacements::new();
    for (path, module) in &manifests {
        let directory = path.parent().context("Missing Go workspace member directory")?;
        for (id, target) in &module.replacements {
            let resolved = go_replacement_for(&workspace_replacements, id)
                .map(|target| go_vendor_replacement(folder, target))
                .unwrap_or_else(|| go_vendor_replacement(directory, target));
            anyhow::ensure!(replacements.insert(id.clone(), resolved.clone()).is_none_or(|old| old == resolved),
                "Conflicting Go workspace replacements");
        }
    }
    for (id, target) in workspace_replacements {
        replacements.insert(id, go_vendor_replacement(folder, &target));
    }
    let mut rows: std::collections::BTreeMap<(&str, Option<&str>), GoVendorRow> = std::collections::BTreeMap::new();
    let mut current = None;
    for line in text.lines() {
        if let Some(header) = line.strip_prefix("# ") {
            let (identity, replacement) = header.split_once(" => ").map_or((header, None), |(identity, target)| {
                (identity, Some(target.trim()))
            });
            let mut fields = identity.split_whitespace();
            let name = fields.next().context("Missing vendored module name")?;
            let version = fields.next();
            anyhow::ensure!(fields.next().is_none() && (version.is_some() || replacement.is_some()),
                "Invalid Go vendor module header");
            let id = (name, version);
            anyhow::ensure!(rows.len() < 20_000, "Too many Go vendor modules");
            let row = rows.entry(id).or_default();
            if let Some(replacement) = replacement {
                anyhow::ensure!(row.replacement.as_deref().is_none_or(|old| old == replacement),
                    "Conflicting Go vendor replacement");
                row.replacement = Some(replacement.to_owned());
            }
            current = Some(id);
        } else if let Some(row) = current.and_then(|id| rows.get_mut(&id)) {
            if let Some(metadata) = line.strip_prefix("## ") {
                row.explicit |= metadata.split(';').any(|tag| tag.trim() == "explicit");
            } else if !line.trim().is_empty() && !line.starts_with('#') {
                row.has_packages = true;
            }
        }
    }
    let required: std::collections::BTreeSet<_> = manifests.iter().flat_map(|(_, module)| &module.requirements)
        .map(|row| (row.name.as_str(), Some(row.version.as_str()))).collect();
    let explicit: std::collections::BTreeSet<_> = rows.iter().filter(|(_, row)| row.explicit)
        .map(|(id, _)| *id).collect();
    anyhow::ensure!(required == explicit, "Go vendor requirements differ from the saved manifest");
    for ((name, version), target) in &replacements {
        let recorded = rows.get(&(name.as_str(), version.as_deref()))
            .and_then(|row| row.replacement.as_deref()).map(|target| go_vendor_replacement(folder, target));
        anyhow::ensure!(recorded.as_ref() == Some(target), "Go vendor replacements differ from the saved manifest");
    }
    for ((name, version), row) in &rows {
        if row.replacement.is_some() || row.has_packages {
            let expected = go_replacement_for(&replacements, &(name.to_string(), version.map(str::to_owned)));
            let recorded = row.replacement.as_deref().map(|target| go_vendor_replacement(folder, target));
            anyhow::ensure!(expected == recorded.as_ref(), "Go vendor replacements differ from the saved manifest");
        }
    }
    let mut packages = Vec::new();
    for (path, module) in manifests {
        let dependencies = module.requirements.into_iter().map(|row| {
            let resolved = rows.get(&(row.name.as_str(), Some(row.version.as_str()))).filter(|row| row.has_packages);
            let source = resolved.and_then(|row| row.replacement.clone());
            let version = resolved.is_some().then(|| row.version.clone());
            ResolvedPackageDependency {
                name: row.name, requirement: Some(row.version), version, source,
            }
        }).collect();
        packages.push(ResolvedPackage {
            direct: None,
            name: module.module.context("Missing Go module name")?, version: "local".into(), target: None,
            source: Some(path.strip_prefix(root)?.to_string_lossy().replace('\\', "/")), dependencies: Some(dependencies),
        });
    }
    for ((name, version), row) in rows {
        if row.has_packages {
            packages.push(ResolvedPackage {
                direct: None,
                name: name.into(), version: version.context("Vendored module has no version")?.into(), target: None,
                source: row.replacement, dependencies: None,
            });
        }
    }
    Ok(Some((vendor, packages)))
}
fn go_replacement_for<'a>(replacements: &'a GoReplacements, id: &(String, Option<String>)) -> Option<&'a String> {
    replacements.get(id).or_else(|| replacements.get(&(id.0.clone(), None)))
}

fn go_vendor_replacement(folder: &Path, target: &str) -> String {
    use std::path::Component;
    let path = Path::new(target);
    if !(path.is_absolute() || path.starts_with(".") || path.starts_with("..")) { return target.into(); }
    let path = folder.join(path);
    let mut clean = std::path::PathBuf::new();
    for component in path.components() {
        match component {
            Component::CurDir => {}
            Component::ParentDir => { clean.pop(); }
            _ => clean.push(component.as_os_str()),
        }
    }
    clean.to_string_lossy().into_owned()
}
</storycode:copy>

### Download modules for the inspected Go manifest

The standalone module action runs Go in the module directory and passes the
inspected manifest as an explicit argument. Go rejects that flag in
workspace mode, so an inherited workspace setting cannot silently redirect
the download. Skip directories with an enclosing go.work. The module cache
and adjacent checksum file can change as part of the explicit Terminal action.

<storycode:copy id="go-package-download">
fn go_module_download(_: &Path, manifest: &Path, _: &str)
    -> anyhow::Result<Option<ManifestCommand>>
{
    use anyhow::Context;
    let cwd = manifest.parent().context("Missing Go module directory")?;
    if cwd.ancestors().any(|folder| std::fs::symlink_metadata(folder.join("go.work"))
        .is_ok())
    {
        return Ok(None);
    }
    anyhow::ensure!(!cwd.join("go.sum").symlink_metadata().is_ok_and(|metadata| metadata.is_symlink()),
        "Go module download cannot use a linked go.sum");
    let manifest = manifest.to_str().context("The Go manifest path is not UTF-8")?;
    Ok(Some((cwd.to_owned(), vec!["go".into(), "mod".into(), "download".into(), format!("-modfile={manifest}")]).into()))
}
</storycode:copy>

### Restore modules from a selected Go workspace

A saved go.work lists local workspace modules. The membership review uses the
same directive parser to locate an exact use line, including a quoted path
inside a use block. Add verifies the saved module identities and raises the
workspace's Go version if a member requires it. Remove leaves the module on
disk. The draft carries the changes to the workfile, with surrounding
comments, replacements and toolchain settings retained. Check that every used module
has a manifest inside the open folder before starting the download. Pass the
exact inspected workspace file to Go through the terminal child's environment.
The engine's environment and ordinary terminal launches keep their existing
settings. The explicit download can populate the cache and workspace checksums.

The update check pins the same workfile and reads its selected module graph.
For a selected `go.mod`, use standalone mode and pass its exact path as the
module file. The module-list update mode reports available versions through
Terminal while leaving module declarations and checksums alone.

The Projects action reads Go's authored module paths without calling the
toolchain. Build and Rebuild pin the selected workfile in `GOWORK` and
supplies package patterns for every admitted module. A standalone module
uses single-module mode. Rebuild asks Go to compile up-to-date packages again
with `-a`. Go compiler reports carry UTF-8 byte columns, which
the server converts only against the exact saved source that proves a jump.

The structured update report uses the same read-only module graph selection as
the terminal command. Go emits one JSON object per module. A replacement owns
the effective version, so it never becomes a reviewable upgrade of the original
requirement. Report names retain Go's case-sensitive module identity.

<storycode:copy id="go-workspace-package-download">
fn is_go_workspace(path: &Path) -> bool {
    path.file_name().is_some_and(|name| name == "go.work")
}

fn go_packages(path: &Path, source: &str) -> anyhow::Result<Vec<ProjectPackage>> {
    if is_go_workspace(path) { go_workspace_packages(path, source) } else { go_module_declarations(path, source) }
}

fn go_download(root: &Path, path: &Path, source: &str) -> anyhow::Result<Option<ManifestCommand>> {
    if is_go_workspace(path) { go_workspace_download(root, path, source) } else { go_module_download(root, path, source) }
}

fn go_check_updates(root: &Path, manifest: &Path, source: &str)
    -> anyhow::Result<Option<ManifestCommand>>
{
    use anyhow::Context;
    let cwd = manifest.parent().context("Missing Go manifest directory")?;
    let path = manifest.to_str().context("The Go manifest path is not UTF-8")?;
    let mut argv = vec!["go".into(), "list".into(), "-m".into(), "-u".into(), "-mod=readonly".into()];
    let workfile = if is_go_workspace(manifest) {
        let members = go_workspace_members(source)?;
        if members.is_empty() { return Ok(None); }
        let modules = go_workspace_manifests(root, cwd, members)?;
        for checksum in modules.iter().map(|path| path.with_file_name("go.sum")).chain([cwd.join("go.work.sum")]) {
            anyhow::ensure!(!checksum.symlink_metadata().is_ok_and(|metadata| metadata.is_symlink()),
                "Go update checks cannot use a linked checksum file");
        }
        path
    } else {
        anyhow::ensure!(!cwd.join("go.sum").symlink_metadata().is_ok_and(|metadata| metadata.is_symlink()),
            "Go update checks cannot use a linked go.sum");
        argv.push(format!("-modfile={path}"));
        "off"
    };
    argv.push("all".into());
    Ok(Some(ManifestCommand { cwd: cwd.to_owned(), argv, env: vec![("GOWORK".into(), workfile.into())], input: None }))
}

fn go_update_report_command(root: &Path, manifest: &Path, source: &str)
    -> anyhow::Result<Option<ManifestCommand>>
{
    Ok(go_check_updates(root, manifest, source)?.map(|mut command| {
        command.argv.insert(command.argv.len() - 1, "-json".into());
        command
    }))
}

fn read_go_update_report(manifest: &Path, bytes: &[u8]) -> anyhow::Result<Vec<PackageUpdate>> {
    #[derive(serde::Deserialize)]
    #[serde(rename_all = "PascalCase")]
    struct ModuleVersion {
        path: String,
        version: String,
    }

    #[derive(serde::Deserialize)]
    #[serde(rename_all = "PascalCase")]
    struct Module {
        path: String,
        version: Option<String>,
        update: Option<ModuleVersion>,
        replace: Option<serde_json::Value>,
        error: Option<serde_json::Value>,
        #[serde(default)]
        main: bool,
    }

    let target = if is_go_workspace(manifest) { "Go workspace" } else { "Go module" };
    let mut updates = Vec::new();
    let mut has_main_module = false;
    let rows = serde_json::Deserializer::from_slice(bytes).into_iter::<Module>();
    for row in rows {
        let module = row?;
        anyhow::ensure!(module.error.is_none(), "Go could not inspect module {}", module.path);
        has_main_module |= module.main;
        if module.main || module.replace.is_some() || matches!(module.path.as_str(), "go" | "toolchain") {
            continue;
        }
        if let (Some(resolved), Some(update)) = (module.version, module.update) {
            anyhow::ensure!(!module.path.is_empty() && module.path == update.path
                && !resolved.is_empty() && !update.version.is_empty(),
                "Go reported invalid module update metadata");
            updates.push(PackageUpdate {
                name: module.path, resolved, latest: update.version, target: target.into(),
                case_sensitive_name: true, transitive: false, review_name: None, review_manifest: None,
            });
        }
    }
    anyhow::ensure!(has_main_module, "Go did not report a main module");
    Ok(updates)
}

fn go_project_members(path: &Path, source: &str) -> anyhow::Result<Vec<String>> {
    if !is_go_workspace(path) {
        go_manifest(source)?;
        return Ok(vec!["go.mod".into()]);
    }
    go_workspace_members(source)?.into_iter().map(|member| {
        anyhow::ensure!(!member.contains(['\\', '\0', '\n', '\r']) && !member.is_empty(),
            "Invalid Go workspace module directory");
        Ok(format!("{}/go.mod", member.trim_end_matches('/')))
    }).collect()
}

fn go_project_command(root: &Path, path: &Path, source: &str, arguments: &[&str])
    -> anyhow::Result<ManifestCommand>
{
    use anyhow::Context;
    let cwd = path.parent().context("Missing Go manifest directory")?;
    let mut argv: Vec<String> = std::iter::once("go").chain(arguments.iter().copied())
        .map(str::to_owned).collect();
    let workfile = if is_go_workspace(path) {
        let members = go_workspace_members(source)?;
        go_workspace_manifests(root, cwd, members.clone())?;
        argv.extend(members.into_iter().map(|member| {
            let member = member.trim_start_matches("./").trim_end_matches('/');
            if member.is_empty() || member == "." { "./...".into() } else { format!("./{member}/...") }
        }));
        path.to_str().context("The Go workspace path is not UTF-8")?
    } else {
        argv.push("./...".into());
        "off"
    };
    Ok(ManifestCommand { cwd: cwd.to_owned(), argv, env: vec![("GOWORK".into(), workfile.into())], input: None })
}

fn go_vulnerability_check(root: &Path, manifest: &Path, source: &str) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let directory = manifest.parent().context("Missing Go manifest directory")?;
    let mut argv = vec!["govulncheck".to_owned()];
    let (cwd, workfile) = if is_go_workspace(manifest) {
        let members = go_workspace_manifests(root, directory, go_workspace_members(source)?)?;
        // govulncheck requires a go.mod in the working directory. The saved
        // workfile and absolute package patterns still cover all its members.
        let cwd = members.first().and_then(|module| module.parent()).context("The Go workspace has no modules")?;
        for member in &members {
            let pattern = member.parent().context("Missing Go module directory")?.join("...");
            argv.push(pattern.to_str().context("The Go package pattern is not UTF-8")?.to_owned());
        }
        (cwd.to_owned(), manifest.to_str().context("The Go workspace path is not UTF-8")?)
    } else {
        argv.push("./...".into());
        (directory.to_owned(), "off")
    };
    Ok(ManifestCommand {
        cwd, argv, input: None,
        env: vec![("GOWORK".into(), workfile.into()), ("GOFLAGS".into(), "-mod=readonly".into())],
    })
}

fn go_format_check(root: &Path, manifest: &Path, source: &str) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = manifest.parent().context("Missing Go manifest directory")?;
    let modules = if is_go_workspace(manifest) {
        go_workspace_manifests(root, cwd, go_workspace_members(source)?)?
    } else {
        vec![manifest.to_owned()]
    };
    let mut argv = vec!["gofmt".to_owned(), "-d".to_owned(), "--".to_owned()];
    let mut argument_bytes = 0;
    for module in modules {
        let directory = module.parent().context("Missing Go module directory")?;
        let files = super::saved_source_paths(directory, "Go",
            |path| path.extension().is_some_and(|extension| extension == "go")
                && path.file_name().and_then(|name| name.to_str()).is_some_and(|name| !name.starts_with('.')),
            |path| path.file_name().and_then(|name| name.to_str()).is_some_and(|name|
                name.starts_with('.') || name == "vendor")
                || path.join("go.mod").symlink_metadata().is_ok(),
        )?;
        for file in files {
            let path = directory.join(file.trim_start_matches("./"));
            let file = path.to_str().context("The Go source path must be UTF-8")?;
            argument_bytes += file.len() + 4;
            anyhow::ensure!(argument_bytes <= 24_000, "The Go source paths exceed the terminal command limit");
            argv.push(file.into());
        }
    }
    anyhow::ensure!(argv.len() > 3, "The selection has no saved Go source files to format-check");
    Ok((cwd.to_owned(), argv).into())
}

fn gofmt_diagnostics(output: &str) -> impl Iterator<Item = BuildDiagnostic> + '_ {
    static HUNK: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^@@ -(\d+)(?:,\d+)? \+\d+(?:,\d+)? @@").expect("valid diff hunk")
    });
    let (mut original, mut file, mut line) = (None, None, None);
    output.lines().filter_map(move |row| {
        if row.starts_with("diff ") {
            (original, file, line) = (None, None, None);
        } else if let Some(path) = row.strip_prefix("--- ").and_then(|path| path.strip_suffix(".orig")) {
            (original, file, line) = (Some(path), None, None);
        } else if let Some(path) = row.strip_prefix("+++ ") {
            file = original.take().filter(|original| *original == path
                && Path::new(path).is_absolute() && path.ends_with(".go"));
        } else if let Some(hunk) = HUNK.captures(row) {
            line = hunk[1].parse::<u32>().ok().map(|start| start.max(1));
        } else if row.starts_with(' ') {
            line = line.and_then(|number| number.checked_add(1));
        } else if row.starts_with(['-', '+']) {
            return Some(BuildDiagnostic {
                path: file?.into(), line: line.take()?, column: 1, column_unit: BuildColumnUnit::Utf16,
                end: None, severity: "info".into(), code: "gofmt".into(),
                message: "Go formatting differs from gofmt. See the diff in the terminal.".into(),
            });
        }
        None
    })
}

fn go_build_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    static ROW: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^(.+?\.go):(\d+):(\d+): (.+)$").unwrap()
    });
    static ADVISORY: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^Vulnerability #\d+: (GO-\d{4}-\d+)$").unwrap()
    });
    let mut rows = gofmt_diagnostics(output).take(512).collect::<std::collections::BTreeSet<_>>();
    if rows.len() >= 512 { return rows.into_iter().collect(); }
    let mut advisory = None;
    for line in output.lines() {
        if let Some(header) = ADVISORY.captures(line.trim()) {
            advisory = header.get(1).map(|id| id.as_str());
            continue;
        }
        let trace = advisory.and_then(|id| {
            let (number, location) = line.trim_start().strip_prefix('#')?.split_once(": ")?;
            (!number.is_empty() && number.bytes().all(|digit| digit.is_ascii_digit()))
                .then_some((location, id))
        });
        let (line, code, severity) = if let Some((location, id)) = trace {
            (location, id, "warning")
        } else {
            (line, "", "error")
        };
        let Some(record) = ROW.captures(line) else { continue };
        let (Ok(line), Ok(column)) = (record[2].parse(), record[3].parse()) else { continue };
        if line == 0 || column == 0 { continue; }
        rows.insert(BuildDiagnostic {
            path: record[1].into(), line, column, column_unit: BuildColumnUnit::Utf8Byte, end: None,
            severity: severity.into(), code: code.into(), message: record[4].into(),
        });
        if rows.len() == 512 { break; }
    }
    rows.into_iter().collect()
}

fn edit_go_workspace_members(
    root: &Path, manifest: &Path, source: &str, change: ProjectMembershipChange<'_>,
) -> anyhow::Result<String> {
    use anyhow::{Context, ensure};
    let parent = manifest.parent().context("Missing Go workspace directory")?;
    let member = change.member();
    ensure!(Path::new(member).file_name().is_some_and(|name| name == "go.mod"),
        "Choose the go.mod file for a workspace module");
    let workfile = go_directives(source)?;
    let mut after = source.to_owned();
    match change {
        ProjectMembershipChange::Add { project_source, .. } => {
            let module = go_manifest(project_source)?;
            let mut version = module.version;
            let mut module_names = std::collections::BTreeSet::from([module.module.unwrap()]);
            let existing = workfile.members.iter().map(|member| member.directory.clone()).collect();
            for path in go_workspace_manifests(root, &root.join(parent), existing)? {
                let (_, text) = crate::read_project_manifest(root, &path)?;
                let saved = go_manifest(&text)?;
                ensure!(module_names.insert(saved.module.unwrap()),
                    "The Go workspace would contain duplicate module paths");
                if let Some(candidate) = saved.version
                    && version.as_ref().is_none_or(|version| version.order < candidate.order)
                {
                    version = Some(candidate);
                }
            }
            let newline = if source.contains("\r\n") { "\r\n" } else { "\n" };
            if let Some(version) = version {
                if let Some(current) = workfile.version {
                    if current.order < version.order {
                        after.replace_range(current.span, &version.text);
                    }
                } else if go_version_order("1.18")? < version.order {
                    let start = source.len() - source.trim_start_matches('\u{feff}').len();
                    after.insert_str(start, &format!("go {}{newline}{newline}", version.text));
                }
            }
            let relative = manifest_relative_member(parent, member);
            let directory = relative.strip_suffix("go.mod").context("Missing Go module file")?.trim_end_matches('/');
            let directory = match directory {
                "" => ".".into(),
                ".." => "..".into(),
                path if path.starts_with("../") => path.to_owned(),
                path => format!("./{path}"),
            };
            ensure!(!directory.chars().any(char::is_control), "Go module paths cannot contain control characters");
            if !after.is_empty() && !after.ends_with('\n') { after.push_str(newline); }
            let path = serde_json::to_string(&directory)?;
            after.push_str(&format!("use {path}{newline}"));
        }
        ProjectMembershipChange::Remove { .. } => {
            let mut selected = workfile.members.into_iter().filter(|entry| {
                project_member_path(parent, &format!("{}/go.mod", entry.directory.trim_end_matches('/')))
                    .is_ok_and(|path| path == member)
            });
            let entry = selected.next().context("The workspace does not declare this module")?;
            ensure!(selected.next().is_none(), "The workspace lists the module more than once");
            after.replace_range(entry.line_span, "");
        }
    }
    Ok(after)
}

#[derive(PartialEq, Eq, PartialOrd, Ord)]
struct GoVersionOrder {
    major: u32,
    minor: u32,
    // A language version precedes prereleases, and final releases follow them.
    stage: u8,
    label: String,
    number: u32,
}

fn go_version_order(text: &str) -> anyhow::Result<GoVersionOrder> {
    use anyhow::Context;
    static VERSION: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^(0|[1-9][0-9]*)\.(0|[1-9][0-9]*)(?:\.(0|[1-9][0-9]*)|([a-z]+)(0|[1-9][0-9]*))?$")
            .expect("valid Go version pattern")
    });
    let fields = VERSION.captures(text).context("Expected a Go version such as 1.24.0")?;
    let major = fields[1].parse()?;
    let minor = fields[2].parse()?;
    let (stage, label, number) = if let Some(patch) = fields.get(3) {
        (2, "", patch.as_str().parse()?)
    } else if let Some(label) = fields.get(4) {
        (1, label.as_str(), fields[5].parse()?)
    } else {
        (if minor < 21 { 2 } else { 0 }, "", 0)
    };
    Ok(GoVersionOrder { major, minor, stage, label: label.into(), number })
}

fn go_workspace_members(source: &str) -> anyhow::Result<Vec<String>> {
    Ok(go_directives(source)?.members.into_iter().map(|entry| entry.directory).collect())
}

fn go_workspace_manifests(root: &Path, cwd: &Path, members: Vec<String>) -> anyhow::Result<Vec<std::path::PathBuf>> {
    use anyhow::Context;
    let mut seen = std::collections::HashSet::new();
    let mut paths = Vec::new();
    for member in members {
        let directory = cwd.join(&member).canonicalize()
            .with_context(|| format!("Go workspace module is unavailable: {member}"))?;
        let module = directory.join("go.mod");
        anyhow::ensure!(directory.starts_with(root) && module.is_file() && module.canonicalize()? == module,
            "Go workspace module must have an ordinary go.mod inside the workspace: {member}");
        anyhow::ensure!(seen.insert(module.clone()), "Duplicate Go workspace module: {member}");
        paths.push(module);
    }
    Ok(paths)
}

fn go_workspace_packages(_: &Path, source: &str) -> anyhow::Result<Vec<ProjectPackage>> {
    Ok(go_workspace_members(source)?.into_iter().map(|name| ProjectPackage {
        name, requirement: None, conditions: vec!["Workspace module".into()],
    }).collect())
}

fn go_workspace_download(root: &Path, manifest: &Path, source: &str)
    -> anyhow::Result<Option<ManifestCommand>>
{
    use anyhow::Context;
    let cwd = manifest.parent().context("Missing Go workspace directory")?;
    let members = go_workspace_members(source)?;
    if members.is_empty() { return Ok(None); }
    go_workspace_manifests(root, cwd, members)?;
    let sum = cwd.join("go.work.sum");
    anyhow::ensure!(!sum.symlink_metadata().is_ok_and(|metadata| metadata.is_symlink()),
        "Go workspace download cannot use a linked go.work.sum");
    let workfile = manifest.to_str().context("The Go workspace path is not UTF-8")?;
    Ok(Some(ManifestCommand {
        cwd: cwd.to_owned(),
        argv: ["go", "mod", "download"].into_iter().map(str::to_owned).collect(),
        env: vec![("GOWORK".into(), workfile.into())],
        input: None,
    }))
}
</storycode:copy>

The fixture combines quoted paths, a local replacement with spaces, a
version-specific replacement and a CRLF file. It checks exact proposed
bytes and verifies that both a stale hash and an ambiguous edit are refused.
The Build and Rebuild fixture checks the same workfile and package selection
for both actions, including a workspace module directory with spaces.

<storycode:copy id="go-package-tests">
#[cfg(test)]
mod go_package_tests {
    use super::*;

    #[test]
    fn go_formatting_checks_workspace_sources_and_reveals_the_changed_line() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let workfile = Path::new("go.work");
        std::fs::write(root.join(workfile), "go 1.24.0\nuse (\n ./app\n ./empty\n)\n").unwrap();
        for name in ["app", "empty", "app/vendor", "app/nested"] {
            let directory = root.join(name);
            std::fs::create_dir_all(&directory).unwrap();
            std::fs::write(directory.join("go.mod"), "module example.com/demo\ngo 1.24.0\n").unwrap();
            if name != "empty" { std::fs::write(directory.join("source file.go"), "package demo\n").unwrap(); }
        }
        let reading = project_membership(&root, workfile).unwrap();
        let choice = &reading.analyze_configurations.as_ref().unwrap()[0];
        let plan = project_members_build_operation(&root, workfile, &reading.manifest_hash,
            Some(choice), ProjectBuildOperation::Analyze).unwrap();
        let go_file = root.join("app/source file.go");
        assert_eq!(plan.argv, ["gofmt", "-d", "--", go_file.to_str().unwrap()]);
        let output = format!("diff report\n--- {0}.orig\n+++ {0}\n@@ -1,3 +1,3 @@\n package demo\n \n-func f(){{}}\n+func f() {{}}",
            go_file.display());
        let rows = project_build_diagnostics(workfile, &output).unwrap();
        assert_eq!(rows.len(), 1);
        assert_eq!((&*rows[0].path, rows[0].line, &*rows[0].code), (go_file.to_str().unwrap(), 3, "gofmt"));
    }

    #[test]
    fn govulncheck_binds_workspace_scope_and_links_positioned_calls() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let workfile = Path::new("go.work");
        let app = root.join("app with spaces");
        let peer = root.join("peer");
        for module in [&app, &peer] {
            std::fs::create_dir(module).unwrap();
            std::fs::write(module.join("go.mod"), "module example.test/member\ngo 1.24.0\n").unwrap();
        }
        std::fs::write(root.join(workfile), "go 1.24.0\nuse (\n\"./app with spaces\"\n./peer\n)\n").unwrap();
        for manifest in [workfile, Path::new("app with spaces/go.mod")] {
            let reading = project_membership(&root, manifest).unwrap();
            let choice = reading.analyze_configurations.as_ref().unwrap().iter()
                .find(|choice| choice.platform == "govulncheck").unwrap();
            let plan = project_members_build_operation(&root, manifest, &reading.manifest_hash,
                Some(choice), ProjectBuildOperation::Analyze).unwrap();
            assert_eq!(plan.cwd, app);
            if manifest == workfile {
                assert_eq!(plan.argv, ["govulncheck", app.join("...").to_str().unwrap(), peer.join("...").to_str().unwrap()]);
                assert_eq!(plan.env[0].1, root.join(workfile).to_str().unwrap());
            } else {
                assert_eq!(plan.argv, ["govulncheck", "./..."]);
                assert_eq!(plan.env[0].1, "off");
            }
            assert_eq!(plan.env[1].1, "-mod=readonly");
        }
        let output = "Vulnerability #1: GO-2021-0113\n    Example traces found:\n      #1: with spaces.go:3:28: app.main calls language.Parse\n";
        let rows = project_build_diagnostics(workfile, output).unwrap();
        assert_eq!(rows.len(), 1);
        assert_eq!((&*rows[0].path, rows[0].line, rows[0].column), ("with spaces.go", 3, 28));
        assert_eq!((&*rows[0].severity, &*rows[0].code, rows[0].column_unit), ("warning", "GO-2021-0113", BuildColumnUnit::Utf8Byte));
    }

    #[test]
    fn go_project_actions_bind_workspace_members_and_standalone_modules() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let workfile = Path::new("work/go.work");
        std::fs::create_dir(root.join("work")).unwrap();
        let work = "go 1.24.0\nuse (\n../app\n\"../other module\"\n)\n";
        std::fs::write(root.join(workfile), work).unwrap();
        for (module, name) in [("app", "app"), ("other module", "other")] {
            std::fs::create_dir(root.join(module)).unwrap();
            std::fs::write(root.join(module).join("go.mod"), format!("module example.test/{name}\ngo 1.24.0\n")).unwrap();
        }
        let reading = project_membership(&root, workfile).unwrap();
        assert_eq!(reading.members, ["app/go.mod", "other module/go.mod"]);
        let plan = project_members_build(&root, workfile, &reading.manifest_hash, None).unwrap();
        assert_eq!(plan.cwd, root.join("work"));
        assert_eq!(plan.argv, ["go", "build", "./../app/...", "./../other module/..."]);
        assert_eq!(plan.env, [("GOWORK".into(), root.join(workfile).to_str().unwrap().into())]);
        assert!(reading.can_rebuild);
        let rebuild = project_members_build_operation(&root, workfile, &reading.manifest_hash, None, ProjectBuildOperation::Rebuild).unwrap();
        assert_eq!(rebuild.argv, ["go", "build", "-a", "./../app/...", "./../other module/..."]);
        assert_eq!(rebuild.cwd, plan.cwd);
        assert_eq!(rebuild.env, plan.env);
        assert!(reading.can_test);
        let test = project_members_build_operation(&root, workfile, &reading.manifest_hash, None, ProjectBuildOperation::Test).unwrap();
        assert_eq!(test.argv, ["go", "test", "-count=1", "./../app/...", "./../other module/..."]);
        assert_eq!(test.cwd, plan.cwd);
        assert_eq!(test.env, plan.env);
        assert!(reading.can_analyze);
        let analyze = project_members_build_operation(&root, workfile, &reading.manifest_hash, None, ProjectBuildOperation::Analyze).unwrap();
        assert_eq!(analyze.argv, ["go", "vet", "./../app/...", "./../other module/..."]);
        assert_eq!(analyze.cwd, plan.cwd);
        assert_eq!(analyze.env, plan.env);

        let module = Path::new("app/go.mod");
        let reading = project_membership(&root, module).unwrap();
        assert_eq!(reading.members, ["app/go.mod"]);
        let plan = project_members_build(&root, module, &reading.manifest_hash, None).unwrap();
        assert_eq!(plan.argv, ["go", "build", "./..."]);
        assert_eq!(plan.env, [("GOWORK".into(), "off".into())]);
        let rebuild = project_members_build_operation(&root, module, &reading.manifest_hash, None, ProjectBuildOperation::Rebuild).unwrap();
        assert_eq!(rebuild.argv, ["go", "build", "-a", "./..."]);
        assert_eq!(rebuild.cwd, plan.cwd);
        assert_eq!(rebuild.env, plan.env);
        assert!(reading.can_test);
        let test = project_members_build_operation(&root, module, &reading.manifest_hash, None, ProjectBuildOperation::Test).unwrap();
        assert_eq!(test.argv, ["go", "test", "-count=1", "./..."]);
        assert_eq!(test.cwd, plan.cwd);
        assert_eq!(test.env, plan.env);
        assert!(reading.can_analyze);
        let analyze = project_members_build_operation(&root, module, &reading.manifest_hash, None, ProjectBuildOperation::Analyze).unwrap();
        assert_eq!(analyze.argv, ["go", "vet", "./..."]);
        assert_eq!(analyze.cwd, plan.cwd);
        assert_eq!(analyze.env, plan.env);

        let initial = project_membership(&root, workfile).unwrap();
        std::fs::write(root.join(workfile), format!("{work}\n")).unwrap();
        assert!(project_members_build(&root, workfile, &initial.manifest_hash, None).is_err());
        assert!(project_members_build_operation(&root, workfile, &initial.manifest_hash,
            None, ProjectBuildOperation::Rebuild).is_err());
        assert!(project_members_build_operation(&root, workfile, &initial.manifest_hash,
            None, ProjectBuildOperation::Test).is_err());
        assert!(project_members_build_operation(&root, workfile, &initial.manifest_hash,
            None, ProjectBuildOperation::Analyze).is_err());
        std::fs::write(root.join(workfile), "go 1.24.0\nuse ../../outside\n").unwrap();
        assert!(project_membership(&root, workfile).is_err());
    }

    #[test]
    fn go_workspace_membership_edit_preserves_source_and_adjusts_go_version() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let manifest = Path::new("work/go.work");
        let member = "library & helpers/go.mod";
        let source = concat!(
            "\u{feff}go 1.23.0 // minimum\r\n",
            "\r\nuse (\r\n\t../app // application\r\n)\r\n",
            "\r\nreplace example.test/replace => ../replacement",
        );
        std::fs::create_dir(root.join("work")).unwrap();
        std::fs::create_dir(root.join("app")).unwrap();
        std::fs::create_dir(root.join("library & helpers")).unwrap();
        std::fs::write(root.join(manifest), source).unwrap();
        std::fs::write(root.join("app/go.mod"), "module example.test/app\ngo 1.23.0\n").unwrap();
        std::fs::write(root.join(member), "module example.test/app\ngo 1.24.0\n").unwrap();
        let reading = project_membership(root, manifest).unwrap();
        assert!(reading.can_edit_members);
        assert!(!project_membership(root, Path::new("app/go.mod")).unwrap().can_edit_members);
        assert!(project_membership_edit(root, manifest, &reading.manifest_hash, member, ProjectMemberOperation::Add)
            .unwrap_err().to_string().contains("duplicate module paths"));
        std::fs::write(root.join(member), "module example.test/library\ngo 1.24.0\n").unwrap();
        let (before, added) = project_membership_edit(root, manifest, &reading.manifest_hash,
            member, ProjectMemberOperation::Add).unwrap();
        assert_eq!(before, source);
        assert_eq!(added, source.replace("1.23.0", "1.24.0") + "\r\nuse \"../library & helpers\"\r\n");
        assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
        std::fs::write(root.join(manifest), &added).unwrap();
        assert!(project_membership_edit(root, manifest, &reading.manifest_hash, member, ProjectMemberOperation::Remove).is_err());
        let updated = project_membership(root, manifest).unwrap();
        assert_eq!(updated.members, ["app/go.mod", member]);
        std::fs::remove_file(root.join("app/go.mod")).unwrap();
        let (_, removed) = project_membership_edit(root, manifest, &updated.manifest_hash,
            "app/go.mod", ProjectMemberOperation::Remove).unwrap();
        assert_eq!(removed, added.replace("\t../app // application\r\n", ""));
        assert!(root.join(member).is_file());
        assert!(go_version_order("1.24").unwrap() < go_version_order("1.24rc1").unwrap());
        assert!(go_version_order("1.24rc1").unwrap() < go_version_order("1.24.0").unwrap());
    }

    #[test]
    fn go_vet_reads_member_diagnostics_relative_to_the_workfile() {
        let output = "# example.test/peer\n../peer tools/with spaces.go:3:26: fmt.Printf format %d has arg of wrong type string\n";
        let rows = project_build_diagnostics(Path::new("go.work"), output).unwrap();
        assert_eq!(rows.len(), 1);
        assert_eq!((&*rows[0].path, rows[0].line, rows[0].column), ("../peer tools/with spaces.go", 3, 26));
        assert_eq!(rows[0].column_unit, BuildColumnUnit::Utf8Byte);
        assert!(rows[0].message.contains("fmt.Printf format %d"));
    }

    #[test]
    fn go_project_build_parses_byte_column_errors() {
        let message = "other module/main.go:4:24: undefined: missing";
        let output = format!("# example.test/other\r\n{message}\r\n{message}\n");
        let rows = project_build_diagnostics(Path::new("go.work"), &output).unwrap();
        assert_eq!(rows.len(), 1);
        assert_eq!(rows[0].path, "other module/main.go");
        assert_eq!((rows[0].line, rows[0].column, rows[0].column_unit), (4, 24, BuildColumnUnit::Utf8Byte));
        assert_eq!(rows[0].message, "undefined: missing");
    }


    #[test]
    fn go_vendor_inventory_links_known_requirements_and_refuses_stale_metadata() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let manifest = Path::new("go.mod");
        let vendor = root.join("vendor");
        std::fs::create_dir(&vendor).unwrap();
        let source = concat!(
            "module example.com/app\n",
            "require (\n example.com/helper v1.2.3\n example.com/unused v1.0.0\n)\n",
            "replace example.com/helper => ../helper\n",
        );
        let inventory = concat!(
            "# example.com/helper v1.2.3 => ../helper\n",
            "## explicit; go 1.24.0\n",
            "example.com/helper\n",
            "# example.com/other v1.0.0\n",
            "example.com/other/useful\n",
            "# example.com/unused v1.0.0\n",
            "## explicit\n",
            "# example.com/helper => ../helper\n",
        );
        std::fs::write(root.join(manifest), source).unwrap();
        std::fs::write(vendor.join("modules.txt"), inventory).unwrap();
        let reading = project_packages(root, manifest).unwrap();
        let Some(PackageRestoreReading::Available { source: report, packages }) = reading.restore else {
            panic!("missing Go vendor inventory")
        };
        assert_eq!(report, "vendor/modules.txt");
        let links = packages[0].dependencies.as_ref().unwrap();
        assert_eq!(packages[0].name, "example.com/app");
        assert_eq!(links[0].version.as_deref(), Some("v1.2.3"));
        assert_eq!(links[0].source, packages[1].source);
        assert_eq!(links[1].version, None);
        assert_eq!(packages[2].name, "example.com/other");
        assert!(packages[2].dependencies.is_none());
        std::fs::write(root.join(manifest), source.replace("=> ../helper", "=> ../changed")).unwrap();
        assert!(matches!(project_packages(root, manifest).unwrap().restore, Some(PackageRestoreReading::Unavailable { .. })));
        assert_eq!(std::fs::read_to_string(vendor.join("modules.txt")).unwrap(), inventory);
    }

    #[test]
    fn go_workspace_vendor_links_both_members_using_workspace_replacements() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let manifest = Path::new("go.work");
        let source = "go 1.24.0\nuse (\n ./app\n ./client\n)\nreplace example.com/helper => ./helper\n";
        std::fs::write(root.join(manifest), source).unwrap();
        for name in ["app", "client"] {
            std::fs::create_dir(root.join(name)).unwrap();
            std::fs::write(root.join(name).join("go.mod"), format!(
                "module example.com/{name}\nrequire example.com/helper v1.2.3\nreplace example.com/helper => ../old\n"
            )).unwrap();
        }
        std::fs::create_dir(root.join("vendor")).unwrap();
        std::fs::write(root.join("vendor/modules.txt"), concat!(
            "## workspace\n",
            "# example.com/helper v1.2.3 => ./helper\n",
            "## explicit; go 1.24.0\n",
            "example.com/helper\n",
            "# example.com/helper => ./helper\n",
        )).unwrap();
        let reading = project_packages(root, manifest).unwrap();
        let Some(PackageRestoreReading::Available { packages, .. }) = reading.restore else { panic!("missing workspace vendor inventory") };
        assert_eq!(packages.len(), 3);
        assert_eq!(packages[0].source.as_deref(), Some("app/go.mod"));
        assert_eq!(packages[1].source.as_deref(), Some("client/go.mod"));
        for member in &packages[..2] {
            let dependency = &member.dependencies.as_ref().unwrap()[0];
            assert_eq!(dependency.version.as_deref(), Some("v1.2.3"));
            assert_eq!(dependency.source, packages[2].source);
        }
        std::fs::write(root.join(manifest), source.replace("=> ./helper", "=> ./changed")).unwrap();
        assert!(matches!(project_packages(root, manifest).unwrap().restore, Some(PackageRestoreReading::Unavailable { .. })));
    }

    #[test]
    fn go_download_requires_the_saved_standalone_manifest() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("module with spaces/go.mod");
        let cwd = root.join(manifest.parent().unwrap());
        let source = "module example.com/demo\n\ngo 1.24.0\n\nrequire example.com/helper v1.2.3\n";
        std::fs::create_dir_all(&cwd).unwrap();
        std::fs::write(root.join(manifest), source).unwrap();
        let reading = project_packages(&root, manifest).unwrap();
        assert!(reading.can_restore);
        let ManifestCommand { cwd: folder, argv, .. } = project_package_restore(&root, manifest, &reading.manifest_hash).unwrap();
        assert_eq!(folder, cwd);
        assert_eq!(&argv[..3], ["go", "mod", "download"]);
        assert_eq!(argv[3], format!("-modfile={}", root.join(manifest).display()));
        assert!(!cwd.join("go.sum").exists());
        std::fs::write(root.join(manifest), format!("{source}\n// changed")).unwrap();
        assert!(project_package_restore(&root, manifest, &reading.manifest_hash).is_err());
        std::fs::write(root.join(manifest), source).unwrap();
        std::fs::write(root.join("go.work"), "go 1.24.0\n").unwrap();
        assert!(!project_packages(&cwd, Path::new("go.mod")).unwrap().can_restore);
        assert!(project_package_restore(&root, manifest, &reading.manifest_hash).is_err());
    }

    #[test]
    fn go_workspace_download_binds_the_inspected_file_and_rejects_external_members() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap().join("project");
        let outside = root.parent().unwrap().join("outside");
        let member = root.join("module with spaces");
        std::fs::create_dir_all(&member).unwrap();
        std::fs::create_dir_all(&outside).unwrap();
        for directory in [&member, &outside] {
            std::fs::write(directory.join("go.mod"), "module example.com/demo\n").unwrap();
        }
        let manifest = Path::new("go.work");
        let source = "go 1.24.0\nuse (\n    \"./module with spaces\"\n)\n";
        std::fs::write(root.join(manifest), source).unwrap();
        let reading = project_packages(&root, manifest).unwrap();
        assert!(reading.can_restore);
        assert!(!reading.can_edit);
        assert_eq!(reading.packages[0].name, "./module with spaces");
        let command = project_package_restore(&root, manifest, &reading.manifest_hash).unwrap();
        assert_eq!(command.cwd, root);
        assert_eq!(command.argv, ["go", "mod", "download"]);
        assert_eq!(command.env, [("GOWORK".to_owned(), root.join(manifest).to_str().unwrap().to_owned())]);
        assert!(reading.can_check_updates);
        let updates = project_package_check_updates(&root, manifest, &reading.manifest_hash).unwrap();
        assert_eq!(updates.cwd, root);
        assert_eq!(updates.argv, ["go", "list", "-m", "-u", "-mod=readonly", "all"]);
        assert_eq!(updates.env, command.env);
        assert!(reading.can_read_updates);
        let (report, _) = project_package_update_report(&root, manifest, &reading.manifest_hash).unwrap();
        assert_eq!(report.argv, ["go", "list", "-m", "-u", "-mod=readonly", "-json", "all"]);
        assert_eq!(report.env, updates.env);
        let member_manifest = Path::new("module with spaces/go.mod");
        let member_reading = project_packages(&root, member_manifest).unwrap();
        assert!(member_reading.can_check_updates && !member_reading.can_restore);
        let updates = project_package_check_updates(&root, member_manifest, &member_reading.manifest_hash).unwrap();
        assert_eq!(updates.cwd, member);
        assert_eq!(updates.argv[5], format!("-modfile={}", root.join(member_manifest).display()));
        assert_eq!(updates.env, [("GOWORK".into(), "off".into())]);
        assert!(!root.join("go.work.sum").exists());
        std::fs::write(root.join(manifest), "go 1.24.0\nuse ../outside\n").unwrap();
        let next = project_packages(&root, manifest).unwrap();
        assert!(!next.can_restore);
        assert!(project_package_restore(&root, manifest, &next.manifest_hash).is_err());
        assert!(project_package_restore(&root, manifest, &reading.manifest_hash).is_err());
        assert!(!next.can_check_updates);
        assert!(!next.can_read_updates);
        assert!(project_package_update_report(&root, manifest, &reading.manifest_hash).is_err());
        assert!(project_package_check_updates(&root, manifest, &next.manifest_hash).is_err());
        assert!(project_package_check_updates(&root, manifest, &reading.manifest_hash).is_err());
    }

    #[test]
    fn go_structured_update_report_preserves_module_identity_and_skips_replacements() {
        let output = br#"
            {"Path":"example.org/main", "Main":true}
            {"Path":"example.org/Case", "Version":"v1.0.0",
                "Update":{"Path":"example.org/Case", "Version":"v1.1.0"}}
            {"Path":"example.org/replaced", "Version":"v1.0.0", "Replace":{"Path":"../local"},
                "Update":{"Path":"example.org/replaced", "Version":"v1.1.0"}}
            {"Path":"go", "Version":"1.24.0", "Update":{"Path":"go", "Version":"1.25.0"}}
        "#;
        let report = read_go_update_report(Path::new("go.work"), output).unwrap();
        assert_eq!(report.len(), 1);
        assert_eq!(report[0].name, "example.org/Case");
        assert_eq!(report[0].resolved, "v1.0.0");
        assert_eq!(report[0].latest, "v1.1.0");
        assert_eq!(report[0].target, "Go workspace");
        assert!(report[0].case_sensitive_name);
        assert!(read_go_update_report(Path::new("go.mod"), b"").is_err());
        assert!(read_go_update_report(Path::new("go.mod"), br#"
            {"Path":"example.org/main", "Main":true}
            {"Path":"example.org/broken", "Error":{"Err":"proxy unavailable"}}
        "#).is_err());
    }

    #[test]
    fn go_packages_show_indirect_and_replacements_and_prepare_guarded_edits() {
        let folder = tempfile::tempdir().unwrap();
        let root = folder.path();
        let manifest = Path::new("go.mod");
        let source = concat!(
            "module example.com/demo\r\n",
            "go 1.24\r\n",
            "require (\r\n",
            "\t\"example.com/helper\" v1.2.3 // indirect\r\n",
            "\texample.com/other v0.9.0\r\n",
            ")\r\n",
            "replace example.com/helper => \"../local helper\"\r\n",
            "replace example.com/helper v1.2.3 => example.com/fork v1.3.0\r\n",
            "replace example.com/other => \"../local // other\"\r\n",
        );
        std::fs::write(root.join(manifest), source).unwrap();
        let reading = project_packages(root, manifest).unwrap();
        assert_eq!(reading.packages[0].name, "example.com/helper");
        assert_eq!(reading.packages[0].conditions, ["Indirect", "Replace with example.com/fork v1.3.0"]);
        assert_eq!(reading.packages[1].conditions, ["Replace with ../local // other"]);
        let set = |name: &str, version: &str| PackageEdit::Set { name: name.into(), version: version.into() };
        let update = set("example.com/helper", "v1.2.4");
        let (_, edited) = project_package_edit(root, manifest, &reading.manifest_hash, &update).unwrap();
        assert_eq!(edited, source.replacen("v1.2.3 // indirect", "v1.2.4 // indirect", 1));
        let (_, added) = project_package_edit(root, manifest, &reading.manifest_hash, &set("example.com/new", "v0.0.0-20250101000000-deadbeefdead")).unwrap();
        assert!(added.ends_with("require example.com/new v0.0.0-20250101000000-deadbeefdead\r\n"));
        assert!(edit_go_requirement(root, manifest, source, &set("example.com/new/v2", "v1.2.0")).is_err());
        assert!(edit_go_requirement(root, manifest, source, &set("example.com/new/v2", "v2.0.0")).is_ok());
        let remove = PackageEdit::Remove { name: "example.com/other".into() };
        let (_, removed) = project_package_edit(root, manifest, &reading.manifest_hash, &remove).unwrap();
        assert_eq!(removed, source.replace("\texample.com/other v0.9.0\r\n", ""));
        assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
        let duplicate = format!("{source}require example.com/helper v1.2.3\r\n");
        assert!(edit_go_requirement(root, manifest, &duplicate, &update).is_err());
        std::fs::write(root.join(manifest), duplicate).unwrap();
        assert!(project_package_edit(root, manifest, &reading.manifest_hash, &update).is_err());
    }
}
</storycode:copy>

<storycode:file path="crates/hick-plugins/src/languages/go.rs"><storycode:paste select="#f-9b16480d1289-PLUGIN"/><storycode:paste select="#f-9b16480d1289-test_command"/><storycode:paste select="#go-package-reading"/><storycode:paste select="#go-package-edit"/><storycode:paste select="#go-vendor-package-reading"/><storycode:paste select="#go-package-download"/><storycode:paste select="#go-workspace-package-download"/><storycode:paste select="#go-package-tests"/></storycode:file>

</storycode:doc>
