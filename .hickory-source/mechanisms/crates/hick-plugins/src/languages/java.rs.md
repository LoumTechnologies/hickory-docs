<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/java.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-ce848aea8da3"></a>
## `crates/hick-plugins/src/languages/java.rs`

<a id="f-ce848aea8da3-PLUGIN"></a>
### `PLUGIN`

Java contributes a process sampler independently of its debugger. On Linux the
sampler discovers local JVMs through their mapped runtime library. It starts a
60-second Flight Recorder session and names it with Hickory's run ID, giving
the stop command one recording to address. Both process modes reuse the
exports for saved Java programs. CPU mode reads execution samples, and
allocation mode reads object allocation samples with byte weights.

The Maven Projects reading lists authored top-level reactor modules without
running Maven. An aggregator with pom packaging can add a saved POM through
the draft review. The planner shares the build's bounded traversal of the
saved reactor so a proposed module cannot introduce a cycle. Removal edits
the exact XML declaration even when its POM is missing. Profile modules
and neighboring comments keep their source text. The build validates the corresponding POMs recursively in the
open workspace before starting Maven. Clean runs the clean lifecycle and
Rebuild runs clean followed by the same compile phase as Build. Analyze runs
the Maven Checkstyle check goal when the saved POM directly configures that
plugin. It keeps the reactor and wrapper selection from Build. Maven applies
execution-level settings only when the goal names that execution. Offer the
saved `check` execution IDs as Analyze choices, keeping Maven’s ordinary
command-line configuration as the default. Never run a lifecycle phase to
reach a named analysis. The console
report gives an absolute file path, while the final Maven summary can repeat
the same finding with a path relative to a reactor module. The Projects
Test action runs the test phase across the selected reactor. The source
gutter targets its owning POM or a specific test method. Both paths use
the selected POM as a separate argument, including paths with spaces, and
share wrapper discovery. Look from the owning
POM toward the workspace root so a nested module uses the workspace's
pinned Maven distribution while keeping its own POM and working directory.
Refuse an unsafe wrapper path before execution. The parser retains positioned
compiler messages and deduplicates repeated summaries. Javac columns expand
tabs, so the server resolves them back to source columns when it verifies
the saved source.

When Gradle runs Checkstyle during Build, its Ant listener prefixes the same
positioned console findings used by Maven. Use that explicit logger prefix
to identify Gradle findings and share the source-column verification rules.
The saved source must match the run before its diagnostic can open the editor
at a verified position.

Gradle settings have a separate reader and command. Analyze asks Gradle to
identify enabled Checkstyle, PMD and Detekt tasks after the build scripts run.
The init script discovers Detekt task types through the applied plugin’s
class loader, so a project without Detekt has no dependency on it. Analyze
disables Detekt’s auto-correction before invoking its analysis tasks.
Analyzer tasks run again for fresh console findings while their compilation
dependencies keep normal incremental behavior. PMD provides a line and
rule name. Detekt reports UTF-16 columns for Kotlin source.
Opening Projects does not evaluate the Gradle build. The Files popover can
open existing scripts from plain top-level include calls in either settings
dialect. Settings scripts can compute the build graph and change where its
projects live. The read deliberately limits itself to literal paths and
leaves evaluation to the explicit project command. Test passes the unqualified
`test` selector so Gradle can run it across participating subprojects. A literal
settings file can add or remove a file-backed subproject in draft review.
Removing one include argument keeps the other arguments and comments.
A parent retained by a nested include is not a removable project.
Gradle
uses the selected directory's ordinary wrapper when available. A folder
with both settings dialects needs an unambiguous choice before starting
Gradle. Javac's caret provides the column that the terminal header omits.
Kotlin includes one-based UTF-16 coordinates and can report the source as a
file URI. Decode the URI before the shared report checks that the file is
inside the workspace and still matches the saved build source.

Java and Kotlin test runs re-read the selected source and identify its
nearest owning build file. A POM and a Gradle script in the same directory
make ownership ambiguous. Gradle selects an explicit subproject task from
saved settings. A literal nested include also creates its ancestor projects.
Use path components to recognize an ancestor so a similarly named sibling
cannot inherit a task. The focused test exercises both cases through planning.
Maven runs the owning POM non-recursively and gives
Surefire a class and method instead of broadening the run to the reactor.
Both runners pass each saved method filter as one argument.

The Java provider launches an explicitly selected source file in source-file
mode or passes an explicitly selected runnable archive to `java -jar`.
Both launchers pass file paths and application arguments as separate argv
entries and use the same recording and export settings. Flight Recorder dumps its native recording when the JVM exits.
The provider then exports execution samples with the JDK tool. The JVM interprets
the recording filename inside a comma-separated option grammar and expands PID
and timestamp tokens. Quote the path in the JVM argument while passing the raw
path as a separate argument to the exporter.

<storycode:copy id="f-ce848aea8da3-PLUGIN">
use super::{dap, dap_install, lsp, lsp_install};
use crate::*;
const FLIGHT_RECORDING_OPTION: &str =
    "-XX:StartFlightRecording=settings=profile,dumponexit=true,maxsize=16m,filename={recording}";
const JFR_EXECUTION_EXPORT: ProfilerExport = ProfilerExport {
    argv: &["jfr", "print", "--json", "--events", "jdk.ExecutionSample", "--stack-depth", "128", "{recording}"],
    artifact_extension: "jfr",
    recording_argument: |path| {
        let name = path.to_str().ok_or_else(|| anyhow::anyhow!("JFR recording path must be UTF-8"))?;
        anyhow::ensure!(!name.contains("%p") && !name.contains("%t"), "JFR recording path contains a JVM filename expansion");
        if !name.contains('\'') {
            return Ok(format!("'{name}'"));
        }
        anyhow::ensure!(!name.contains('"'), "JFR recording path contains both quote characters");
        Ok(format!("\"{name}\""))
    },
};
const JFR_ALLOCATION_EXPORT: ProfilerExport = ProfilerExport {
    argv: &["jfr", "print", "--json", "--events", "jdk.ObjectAllocationSample", "--stack-depth", "128", "{recording}"],
    ..JFR_EXECUTION_EXPORT
};
const JAVA_SOURCE_PROFILER: ProjectProfiler = ProjectProfiler {
    manifest: ProfilerManifest::Extension("java"),
    label: "Java Flight Recorder",
    collector: "JDK Flight Recorder",
    argv: &["java", FLIGHT_RECORDING_OPTION],
    version_argv: &["java", "--version"],
    format: "jfr-json",
    report_name: "jfr.json",
    export: Some(JFR_EXECUTION_EXPORT),
    interrupt_collector_first: false,
    program: ProfilerProgram::SelectedFile,
    configurations: &[],
};
#[cfg(target_os = "linux")]
const fn java_process_profile(id: &'static str, label: &'static str, export: ProfilerExport) -> ProcessProfiler {
    ProcessProfiler {
        id,
        label,
        argv: &["jcmd", "{pid}", "JFR.start", "name=hickory-{run}", "settings=profile",
            "duration={seconds}s", "maxsize=16m", "dumponexit=true", "filename={recording}"],
        version_argv: &["java", "--version"],
        collector: "JDK Flight Recorder",
        format: "jfr-json",
        report_name: "jfr.json",
        recording_name: "trace.jfr",
        capture: ProcessCapture::Recording(ProcessRecording {
            stop_argv: &["jcmd", "{pid}", "JFR.stop", "name=hickory-{run}", "filename={recording}"],
            seconds: 60,
            export: ProfilerExport {
                recording_argument: |path| {
                    anyhow::ensure!(!path.to_string_lossy().contains(['\r', '\n', '\\']),
                        "JFR process recording path contains a diagnostic command delimiter");
                    (JFR_EXECUTION_EXPORT.recording_argument)(path)
                },
                ..export
            },
        }),
    }
}

#[cfg(target_os = "linux")]
fn java_processes(selected: Option<std::num::NonZeroU32>) -> std::io::Result<Vec<RunningProcess>> {
    linux_processes_with_runtime(selected, "libjvm.so")
}

pub static PLUGIN: Plugin = Plugin {
    id: "java",
    languages: &["java"],
    interfaces: &[
        #[cfg(target_os = "linux")]
        Interface::ProcessProfiling {
            label: "Java",
            discover: Some(java_processes),
            profiles: &[
                java_process_profile("cpu", "CPU samples", JFR_EXECUTION_EXPORT),
                java_process_profile("allocation", "Allocation samples", JFR_ALLOCATION_EXPORT),
            ],
        },
        Interface::Structure {
            languages: &["java"],
            language: |_| "java",
            grammar: |_| Some(tree_sitter_java::LANGUAGE.into()),
        },
        Interface::Project {
            markers: &["pom.xml", "settings.gradle", "settings.gradle.kts", "build.gradle", "build.gradle.kts"],
        },
        Interface::ProjectMembers {
            edit: Some(ProjectMembershipEditor {
                supports: |_, source| maven_document(source).is_ok_and(|document| {
                    let project = document.root_element();
                    maven_aggregator(project) || maven_children(project, "modules").next().is_some()
                }),
                plan: edit_maven_modules,
            }),
            extensions: &[],
            matches_name: |name| name == "pom.xml",
            read: maven_modules,
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |_| false,
                configurations: |_, _, _| Ok(Vec::new()),
                command: Some(|root, config, source, _| maven_project_command(root, config, source, ProjectBuildOperation::Build)),
                rebuild: Some(|root, config, source, _| maven_project_command(root, config, source, ProjectBuildOperation::Rebuild)),
                clean: Some(|root, config, source, _| maven_project_command(root, config, source, ProjectBuildOperation::Clean)),
                additional_commands: &[AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Pack,
                    configurations: None,
                    available: |_| true,
                    command: |root, config, source, _| maven_project_command(root, config, source, ProjectBuildOperation::Pack),
                }, AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Test,
                    configurations: None,
                    available: |_| true,
                    command: |root, config, source, _| maven_project_command(root, config, source, ProjectBuildOperation::Test),
                }, AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Analyze,
                    configurations: Some(|_, _, source| maven_checkstyle_configurations("xml", source)),
                    available: maven_declares_checkstyle,
                    command: maven_checkstyle_command,
                }],
                diagnostics: maven_build_diagnostics,
                source_extensions: &["java"],
            }),
        },
        Interface::ProjectPackages {
            extensions: &[],
            file_names: &["pom.xml"],
            read: |_, source| maven_package_requirements(source),
            read_restore: |_| None,
            restore_command: |root, manifest, source| maven_package_command(root, manifest, source, &[
                "org.apache.maven.plugins:maven-dependency-plugin:resolve",
                "org.apache.maven.plugins:maven-dependency-plugin:tree",
            ]),
            resolve_command: None,
            check_updates: Some(|root, manifest, source| maven_package_command(root, manifest, source, &[
                "org.codehaus.mojo:versions-maven-plugin:display-dependency-updates",
            ])),
            update_report: Some(PackageUpdateReportProvider {
                command: maven_update_report_command,
                parse: read_maven_updates,
                updates_exit_code: None,
                report_on_stderr: false,
                fold_name: None,
                can_review: Some(maven_update_can_review),
                can_review_shared: None,
            }),
            shared_versions: None,
            edit: |_| Some(edit_maven_requirement),
        },
        Interface::RecordingImport(&[
            RecordingImporter {
                id: "java-execution",
                label: "Java execution samples",
                format: "jfr-json",
                signature: b"FLR\0",
                export: JFR_EXECUTION_EXPORT,
            },
            RecordingImporter {
                id: "java-allocation",
                label: "Java allocation samples",
                format: "jfr-json",
                signature: b"FLR\0",
                export: JFR_ALLOCATION_EXPORT,
            },
        ]),
        Interface::ProjectProfiling(&[
            JAVA_SOURCE_PROFILER,
            ProjectProfiler {
                manifest: ProfilerManifest::Extension("jar"),
                argv: &["java", FLIGHT_RECORDING_OPTION, "-jar"],
                ..JAVA_SOURCE_PROFILER
            },
            ProjectProfiler {
                label: "Java allocation sampling",
                export: Some(JFR_ALLOCATION_EXPORT),
                ..JAVA_SOURCE_PROFILER
            },
            ProjectProfiler {
                manifest: ProfilerManifest::Extension("jar"),
                label: "Java allocation sampling",
                argv: &["java", FLIGHT_RECORDING_OPTION, "-jar"],
                export: Some(JFR_ALLOCATION_EXPORT),
                ..JAVA_SOURCE_PROFILER
            },
        ]),
        JVM_TEST_RUNNER,
        Interface::Syntax {
            file_names: &[],
            extensions: &[("java", "java", crate::routing::Highlight::Editor)],
        },
        Interface::Lsp {
            candidates: lsp::C_JAVA,
            project_dirs: &[],
            installer: Some(&lsp_install::JAVA),
        },
        Interface::Dap {
            candidates: dap::C_JAVA,
            project_dirs: &[],
            installer: Some(&dap_install::JAVA),
        },
    ],
};

pub static GRADLE_PLUGIN: Plugin = Plugin {
    id: "gradle",
    languages: &[],
    interfaces: &[
        Interface::ProjectMembers {
            edit: Some(ProjectMembershipEditor {
                supports: |_, source| read_gradle_settings(source.trim_start_matches('\u{feff}')).editable,
                plan: edit_gradle_includes,
            }),
            extensions: &[],
            matches_name: is_gradle_settings,
            read: gradle_project_members,
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |_| false,
                configurations: |_, _, _| Ok(Vec::new()),
                command: Some(|_, config, _, _| gradle_project_command(config, ProjectBuildOperation::Build)),
                clean: Some(|_, config, _, _| gradle_project_command(config, ProjectBuildOperation::Clean)),
                additional_commands: &[AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Pack,
                    configurations: None,
                    available: |_| true,
                    command: |_, config, _, _| gradle_project_command(config, ProjectBuildOperation::Pack),
                }, AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Test,
                    configurations: None,
                    available: |_| true,
                    command: |_, config, _, _| gradle_project_command(config, ProjectBuildOperation::Test),
                }, AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Analyze,
                    configurations: None,
                    available: |_| true,
                    command: |_, config, _, _| gradle_project_command(config, ProjectBuildOperation::Analyze),
                }],
                rebuild: Some(|_, config, _, _| gradle_project_command(config, ProjectBuildOperation::Rebuild)),
                diagnostics: gradle_build_diagnostics,
                source_extensions: &["java", "kt", "kts"],
            }),
        },
        Interface::ProjectPackages {
            extensions: &[],
            file_names: &["libs.versions.toml"],
            read: |_, source| gradle_catalog_packages(source),
            read_restore: |_| None,
            restore_command: |_, _, _| Ok(None),
            resolve_command: None,
            check_updates: None,
            update_report: None,
            shared_versions: None,
            edit: |_| Some(edit_gradle_catalog_version),
        },
    ],
};

fn maven_document(source: &str) -> anyhow::Result<roxmltree::Document<'_>> {
    let document = roxmltree::Document::parse(source)?;
    anyhow::ensure!(document.root_element().has_tag_name("project"), "Expected a Maven project element");
    Ok(document)
}

fn maven_children<'doc, 'input: 'doc>(
    parent: roxmltree::Node<'doc, 'input>, tag: &'static str,
) -> impl Iterator<Item = roxmltree::Node<'doc, 'input>> {
    parent.children().filter(move |node| {
        node.has_tag_name(tag) && node.tag_name().namespace() == parent.tag_name().namespace()
    })
}

fn maven_aggregator(project: roxmltree::Node<'_, '_>) -> bool {
    maven_children(project, "packaging").next().and_then(|node| node.text()).map(str::trim) == Some("pom")
}

fn maven_module_entries<'doc, 'input: 'doc>(
    root: &Path, config: &Path, project: roxmltree::Node<'doc, 'input>,
) -> anyhow::Result<Vec<(roxmltree::Node<'doc, 'input>, String)>> {
    use anyhow::Context;
    let parent = config.parent().context("Missing Maven project directory")?.strip_prefix(root)?;
    let mut paths = Vec::new();
    for module in maven_children(project, "modules").flat_map(|group| maven_children(group, "module")) {
        anyhow::ensure!(paths.len() < 512, "Too many Maven modules");
        let entry = module.text().map(str::trim).filter(|text| !text.is_empty())
            .context("Expected a Maven module path")?.replace('\\', "/");
        let default_pom = root.join(project_member_path(parent, &format!("{entry}/pom.xml"))?);
        let candidate = default_pom.parent().context("Missing Maven module path")?;
        let file = candidate.is_file() || (!candidate.is_dir() && entry.ends_with(".xml"));
        paths.push((module, if file { entry } else { format!("{}/pom.xml", entry.trim_end_matches('/')) }));
    }
    Ok(paths)
}

fn maven_modules(root: &Path, config: &Path, source: &str) -> anyhow::Result<Vec<String>> {
    let document = maven_document(source)?;
    Ok(maven_module_entries(root, config, document.root_element())?.into_iter().map(|(_, path)| path).collect())
}

fn edit_maven_modules(
    root: &Path, config: &Path, source: &str, change: ProjectMembershipChange<'_>,
) -> anyhow::Result<String> {
    use anyhow::{Context, ensure};
    let parent = config.parent().context("Missing Maven project directory")?;
    let member = change.member();
    let text = source.trim_start_matches('\u{feff}');
    let document = maven_document(text)?;
    let project = document.root_element();
    let mut after = text.to_owned();
    match change {
        ProjectMembershipChange::Add { project_source, .. } => {
            ensure!(maven_aggregator(project), "Adding modules requires a POM with pom packaging");
            ensure!(member.ends_with(".xml"), "Choose a saved Maven POM");
            ensure!(Path::new(member) != config, "A Maven project cannot include itself");
            let visited = check_project_build_members(root, &root.join(member), project_source, maven_modules)?;
            ensure!(!visited.contains(&root.join(config)), "This module would create a Maven reactor cycle");
            let path = manifest_relative_member(parent, member);
            let path = if path == "pom.xml" { "." } else { path.strip_suffix("/pom.xml").unwrap_or(&path) };
            ensure!(path.trim() == path && !path.contains(concat!("$", "{")) && !path.chars().any(char::is_control),
                "Choose a literal Maven module path");

            let mut groups = maven_children(project, "modules");
            let group = groups.next();
            ensure!(groups.next().is_none(), "Review multiple Maven modules sections in the POM");
            let container = group.unwrap_or(project);
            let path = escape_xml_path(path);
            after = maven_insert_child(text, container, |prefix, newline| {
                let entry = format!("<{prefix}module>{path}</{prefix}module>");
                if group.is_some() { format!("  {entry}") }
                else { format!("  <{prefix}modules>{newline}    {entry}{newline}  </{prefix}modules>") }
            })?;
        }
        ProjectMembershipChange::Remove { .. } => {
            let entries = maven_module_entries(root, &root.join(config), project)?;
            let mut matches = entries.into_iter().filter(|(_, path)| {
                project_member_path(parent, path).is_ok_and(|path| path == member)
            });
            let (node, _) = matches.next().context("This POM does not list the module")?;
            ensure!(matches.next().is_none(), "This POM lists the module more than once");
            after.replace_range(whole_source_line(text, node.range()), "");
        }
    }
    Ok(format!("{}{after}", &source[..source.len() - text.len()]))
}

fn maven_insert_child(
    text: &str, container: roxmltree::Node<'_, '_>,
    format_child: impl FnOnce(&str, &str) -> String,
) -> anyhow::Result<String> {
    use anyhow::Context;
    let range = container.range();
    let tag = &text[range.clone()];
    let qualified = tag[1..].split(|ch: char| ch.is_whitespace() || matches!(ch, '/' | '>'))
        .next().context("Missing Maven XML element name")?;
    let prefix = qualified.split_once(':').map_or(String::new(), |(prefix, _)| format!("{prefix}:"));
    let newline = if text.contains("\r\n") { "\r\n" } else { "\n" };
    let entry = format_child(&prefix, newline);
    let mut after = text.to_owned();
    if tag.ends_with("/>") {
        after.replace_range(range.end - 2..range.end, &format!(">{newline}{entry}{newline}</{qualified}>"));
    } else {
        let close = range.start + tag.rfind("</").context("Missing Maven XML closing tag")?;
        let line_start = text[..close].rfind('\n').map_or(0, |index| index + 1);
        if text[line_start..close].trim().is_empty() {
            let indent = &text[line_start..close];
            let entry = entry.split(newline).map(|line| format!("{indent}{line}")).collect::<Vec<_>>().join(newline);
            after.insert_str(line_start, &format!("{entry}{newline}"));
        } else {
            after.insert_str(close, &format!("{newline}{entry}{newline}"));
        }
    }
    Ok(after)
}

fn maven_checkstyle_plugins<'doc, 'input: 'doc>(
    project: roxmltree::Node<'doc, 'input>,
) -> impl Iterator<Item = roxmltree::Node<'doc, 'input>> {
    maven_children(project, "build")
        .flat_map(|build| std::iter::once(build).chain(maven_children(build, "pluginManagement")))
        .flat_map(|section| maven_children(section, "plugins"))
        .flat_map(|plugins| maven_children(plugins, "plugin"))
        .filter(|plugin| {
            let artifact = maven_children(*plugin, "artifactId").next()
                .and_then(|node| node.text()).map(str::trim);
            let group = maven_children(*plugin, "groupId").next()
                .and_then(|node| node.text()).map(str::trim);
            artifact == Some("maven-checkstyle-plugin") && matches!(group, None | Some("org.apache.maven.plugins"))
        })
}

fn maven_declares_checkstyle(source: &str) -> bool {
    maven_document(source).is_ok_and(|document| maven_checkstyle_plugins(document.root_element()).next().is_some())
}

fn maven_checkstyle_configurations(_: &str, source: &str) -> anyhow::Result<Vec<ProjectBuildConfiguration>> {
    let document = maven_document(source)?;
    let executions = maven_checkstyle_plugins(document.root_element())
        .flat_map(|plugin| maven_children(plugin, "executions"))
        .flat_map(|executions| maven_children(executions, "execution"))
        .filter(|execution| {
            maven_children(*execution, "goals").flat_map(|goals| maven_children(goals, "goal"))
                .any(|goal| goal.text().is_some_and(|text| text.trim() == "check"))
        })
        .map(|execution| maven_children(execution, "id").next()
            .and_then(|id| id.text()).map_or("default", str::trim))
        .filter(|id| !id.is_empty() && *id != "default-cli"
            && id.bytes().all(|byte| byte.is_ascii_alphanumeric() || matches!(byte, b'-' | b'_' | b'.')))
        .collect::<std::collections::BTreeSet<_>>();
    Ok(executions.into_iter()
        .map(|id| ProjectBuildConfiguration {
            configuration: id.into(), platform: "Checkstyle".into(), framework: None,
        }).collect())
}

fn maven_checkstyle_command(
    root: &Path, config: &Path, source: &str, choice: Option<&ProjectBuildConfiguration>,
) -> anyhow::Result<ManifestCommand> {
    let mut plan = maven_project_command(root, config, source, ProjectBuildOperation::Analyze)?;
    if let Some(choice) = choice {
        use anyhow::Context;
        let goal = plan.argv.last_mut().context("Missing Maven Checkstyle goal")?;
        goal.push('@');
        goal.push_str(&choice.configuration);
    }
    Ok(plan)
}

fn maven_invocation(root: &Path, config: &Path, source: &str) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    check_project_build_members(root, config, source, maven_modules)?;
    let cwd = config.parent().context("Missing Maven project directory")?;
    let pom = config.to_str().context("The Maven project path is not UTF-8")?;
    let wrapper_inputs = maven_wrapper_inputs(root, cwd)?;
    let mut argv = maven_command_prefix(wrapper_inputs.as_ref())?;
    argv.extend(["--file".into(), pom.into()]);
    Ok((cwd.to_owned(), argv).into())
}

fn maven_project_command(root: &Path, config: &Path, source: &str, operation: ProjectBuildOperation)
    -> anyhow::Result<ManifestCommand>
{
    let mut command = maven_invocation(root, config, source)?;
    let phases: &[&str] = match operation {
        ProjectBuildOperation::Build => &["compile"],
        ProjectBuildOperation::Rebuild => &["clean", "compile"],
        ProjectBuildOperation::Clean => &["clean"],
        // Stop at packaging so subsequent install and deploy phases are not selected.
        ProjectBuildOperation::Pack => &["package"],
        ProjectBuildOperation::Publish => anyhow::bail!("Maven Publish is unavailable through project builds"),
        ProjectBuildOperation::Test => &["test"],
        ProjectBuildOperation::Analyze => &[
            "--fail-at-end", "-Dcheckstyle.consoleOutput=true", "org.apache.maven.plugins:maven-checkstyle-plugin:check",
        ],
    };
    command.argv.extend(phases.iter().map(|phase| (*phase).to_owned()));
    Ok(command)
}

fn checkstyle_console_diagnostic(row: &str) -> Option<BuildDiagnostic> {
    static CONSOLE: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^\[(ERROR|WARNING|WARN|INFO)\] (.+?\.java):([0-9]+)(?::([0-9]+))?: (.+) \[([a-zA-Z0-9_]+)\]$").unwrap()
    });
    let record = CONSOLE.captures(row)?;
    let path = &record[2];
    if !Path::new(path).is_absolute() { return None; }
    let line = record[3].parse::<u32>().ok().filter(|line| *line > 0)?;
    let reported_column = record.get(4).and_then(|value| value.as_str().parse::<u32>().ok());
    let column = reported_column.filter(|column| *column > 0);
    Some(BuildDiagnostic {
        path: path.into(), line, column: column.unwrap_or(1),
        column_unit: if column.is_some() { BuildColumnUnit::UnicodeScalarWithoutTabs } else { BuildColumnUnit::Utf16 }, end: None,
        severity: match &record[1] { "ERROR" => "error", "INFO" => "info", _ => "warning" }.into(),
        code: record[6].into(), message: record[5].into(),
    })
}

fn maven_build_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    static ANSI: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"\x1b\[[0-?]*[ -/]*[@-~]").unwrap()
    });
    static ROW: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^\[(ERROR|WARNING|WARN)\]\s+(.+?\.java):\[(\d+),(\d+)\]\s+(.+)$").unwrap()
    });
    let mut rows = std::collections::BTreeSet::new();
    for line in output.lines() {
        let line = ANSI.replace_all(line, "");
        if let Some(row) = checkstyle_console_diagnostic(&line) {
            rows.insert(row);
            if rows.len() == 512 { break; }
            continue;
        }
        let Some(record) = ROW.captures(&line) else { continue };
        let (Ok(line), Ok(column)) = (record[3].parse(), record[4].parse()) else { continue };
        // The Checkstyle summary can repeat console findings using a module-relative path.
        let summary = record[5].strip_prefix('(').and_then(|detail| detail.split_once(") "))
            .and_then(|(_, detail)| detail.split_once(": "));
        if summary.is_some_and(|(code, message)| rows.iter().any(|row| {
            row.code == code && row.message == message && row.line == line && row.column == column
                && Path::new(&row.path).ends_with(&record[2])
        })) { continue; }
        rows.insert(BuildDiagnostic {
            path: record[2].into(), line, column, column_unit: BuildColumnUnit::Utf16WithTabStops, end: None,
            severity: if &record[1] == "ERROR" { "error" } else { "warning" }.into(),
            code: String::new(), message: record[5].into(),
        });
        if rows.len() == 512 { break; }
    }
    rows.into_iter().collect()
}

fn is_gradle_settings(name: &str) -> bool {
    matches!(name, "settings.gradle" | "settings.gradle.kts")
}

#[derive(Clone, Copy, PartialEq, Eq)]
enum GradleToken<'a> {
    Word(&'a str),
    Literal(&'a str),
    Symbol(char),
    Line,
    Opaque,
}

// Tokenize only what can identify a literal top-level include call. Skip
// comments and quoted text before recognizing a name or a scope separator.
struct GradleLexeme<'a> {
    kind: GradleToken<'a>,
    span: std::ops::Range<usize>,
}

fn gradle_settings_tokens(source: &str) -> Vec<GradleLexeme<'_>> {
    let mut text = source;
    let mut tokens: Vec<GradleLexeme<'_>> = Vec::new();
    while let Some(first) = text.chars().next() {
        let start = source.len() - text.len();
        let prior = tokens.last().map(|token| token.kind);
        let mut push = |kind, remaining: &str| {
            tokens.push(GradleLexeme { kind, span: start..source.len() - remaining.len() });
        };
        if let Some(comment) = text.strip_prefix("//") {
            text = comment.find('\n').map_or("", |end| &comment[end..]);
        } else if let Some(comment) = text.strip_prefix("/*") {
            let mut remaining = comment;
            let mut depth = 1;
            while depth != 0 && !remaining.is_empty() {
                let open = remaining.find("/*");
                let close = remaining.find("*/");
                match (open, close) {
                    (Some(open), Some(close)) if open < close => {
                        depth += 1;
                        remaining = &remaining[open + 2..];
                    }
                    (_, Some(close)) => {
                        depth -= 1;
                        remaining = &remaining[close + 2..];
                    }
                    _ => remaining = "",
                }
            }
            if text[..text.len() - remaining.len()].contains('\n') { push(GradleToken::Line, remaining); }
            text = remaining;
        } else if let Some(rest) = text.strip_prefix("$/") {
            text = rest.find("/$").map_or("", |end| &rest[end + 2..]);
            push(GradleToken::Opaque, text);
        } else if first == '/' && prior.is_some_and(|token| {
            matches!(token, GradleToken::Symbol('=' | '~' | '(' | ',') | GradleToken::Word("return"))
        }) {
            let rest = &text[1..];
            let mut escaped = false;
            let end = rest.char_indices().find_map(|(at, ch)| {
                if escaped { escaped = false; return None; }
                escaped = ch == '\\';
                (ch == '/').then_some(at)
            });
            text = end.map_or("", |end| &rest[end + 1..]);
            push(GradleToken::Opaque, text);
        } else if matches!(first, '"' | '\'') {
            let triple = if first == '"' { "\"\"\"" } else { "'''" };
            if let Some(rest) = text.strip_prefix(triple) {
                text = rest.find(triple).map_or("", |end| &rest[end + triple.len()..]);
                push(GradleToken::Opaque, text);
                continue;
            }
            let mut escaped = false;
            let rest = &text[1..];
            let end = rest.char_indices().find_map(|(at, ch)| {
                if escaped { escaped = false; return None; }
                escaped = ch == '\\';
                (ch == first).then_some(at)
            });
            let Some(end) = end else { break };
            let value = &rest[..end];
            text = &rest[end + 1..];
            push(if value.contains(['\\', '$', '\n', '\r']) { GradleToken::Opaque }
                else { GradleToken::Literal(value) }, text);
        } else if first.is_alphabetic() || first == '_' {
            let end = text.find(|ch: char| !ch.is_alphanumeric() && ch != '_').unwrap_or(text.len());
            let word = &text[..end];
            text = &text[end..];
            push(GradleToken::Word(word), text);
        } else {
            text = &text[first.len_utf8()..];
            if first == '\n' {
                push(GradleToken::Line, text);
            } else if !first.is_whitespace() {
                push(GradleToken::Symbol(first), text);
            }
        }
    }
    tokens
}

struct GradleInclude {
    arguments: Vec<(String, usize)>,
    syntax: std::ops::Range<usize>,
}

fn gradle_project_path(path: &str) -> Option<String> {
    let path = path.strip_prefix(':').unwrap_or(path);
    (!path.split(':').any(|part| {
        part.trim() != part || part.is_empty() || part.starts_with('.') || part.ends_with('.')
            || part.contains(['/', '\\', '<', '>', '"', '?', '*', '|', '$'])
            || part.chars().any(char::is_control)
    })).then(|| path.replace(':', "/"))
}

fn gradle_include_arguments(tokens: &[GradleLexeme<'_>], start: usize) -> Option<GradleInclude> {
    use GradleToken::{Line, Literal, Symbol};
    let parenthesized = tokens.get(start + 1)?.kind == Symbol('(');
    let mut index = start + if parenthesized { 2 } else { 1 };
    let skip_lines = |index: &mut usize| {
        while tokens.get(*index).is_some_and(|token| token.kind == Line) { *index += 1; }
    };
    if parenthesized { skip_lines(&mut index); }
    let mut arguments = Vec::new();
    loop {
        match tokens.get(index)?.kind {
            Literal(path) => {
                arguments.push((gradle_project_path(path)?, index));
                index += 1;
            }
            Symbol(')') if parenthesized => break,
            _ => return None,
        }
        if parenthesized { skip_lines(&mut index); }
        match tokens.get(index).map(|token| token.kind) {
            Some(Symbol(',')) => {
                index += 1;
                skip_lines(&mut index);
            }
            Some(Symbol(')')) if parenthesized => break,
            Some(Line | Symbol(';')) | None if !parenthesized => break,
            _ => return None,
        }
    }
    if parenthesized {
        index += 1;
        if !matches!(tokens.get(index).map(|token| token.kind), Some(Line | Symbol(';')) | None) {
            return None;
        }
    }
    if tokens.get(index).is_some_and(|token| token.kind == Symbol(';')) { index += 1; }
    Some(GradleInclude { arguments, syntax: start..index })
}

struct GradleSettings<'a> {
    tokens: Vec<GradleLexeme<'a>>,
    includes: Vec<GradleInclude>,
    editable: bool,
}

fn read_gradle_settings(source: &str) -> GradleSettings<'_> {
    use GradleToken::{Line, Symbol, Word};
    let tokens = gradle_settings_tokens(source);
    // A computed or remapped path is resolved only by the explicit Gradle run.
    // Guessing a default script here could open a different project.
    if tokens.iter().any(|token| matches!(token.kind, Word("projectDir" | "buildFileName"))) {
        return GradleSettings { tokens, includes: Vec::new(), editable: false };
    }
    let mut depth = 0usize;
    let mut statement_start = true;
    let mut editable = true;
    let mut includes = Vec::new();
    for (index, token) in tokens.iter().enumerate() {
        if token.kind == Word("include") {
            if depth == 0 && statement_start
                && let Some(include) = gradle_include_arguments(&tokens, index)
            {
                includes.push(include);
            } else {
                editable = false;
            }
        }
        if matches!(token.kind, Word("includeFlat" | "includeBuild")) { editable = false; }
        match token.kind {
            Symbol('(' | '{' | '[') => depth += 1,
            Symbol(')' | '}' | ']') => depth = depth.saturating_sub(1),
            _ => {}
        }
        statement_start = matches!(token.kind, Line | Symbol(';'));
    }
    GradleSettings { tokens, includes, editable: editable && depth == 0 }
}

fn gradle_project_members(_: &Path, settings: &Path, source: &str) -> anyhow::Result<Vec<String>> {
    use anyhow::Context;
    let directory = settings.parent().context("Missing Gradle project directory")?;
    let settings = read_gradle_settings(source.trim_start_matches('\u{feff}'));
    let paths = settings.includes.iter().flat_map(|include| include.arguments.iter().map(|(path, _)| path))
        .collect::<std::collections::BTreeSet<_>>();
    anyhow::ensure!(paths.len() <= 512, "Too many Gradle subprojects");
    Ok(paths.into_iter().filter_map(|path| gradle_project_script(directory, path)).collect())
}

fn gradle_project_script(directory: &Path, path: &str) -> Option<String> {
    ["build.gradle", "build.gradle.kts"].iter().map(|script| format!("{path}/{script}"))
        .find(|entry| directory.join(entry).is_file())
}

fn edit_gradle_includes(
    root: &Path, settings: &Path, source: &str, change: ProjectMembershipChange<'_>,
) -> anyhow::Result<String> {
    use anyhow::{Context, ensure};
    let directory = settings.parent().context("Missing Gradle project directory")?;
    ensure_gradle_settings_selected(&root.join(settings))?;
    let member = Path::new(change.member()).strip_prefix(directory)
        .context("Choose a build script below this Gradle settings file")?;
    let parent = member.parent().filter(|path| !path.as_os_str().is_empty())
        .context("The root build script belongs to its settings file")?;
    let path = parent.to_str().context("Non-UTF-8 Gradle project directory")?;
    let gradle_path = path.replace('/', ":");
    ensure!(gradle_project_path(&gradle_path).as_deref() == Some(path),
        "Choose a literal Gradle project path");
    ensure!(gradle_project_script(&root.join(directory), path).as_deref().map(Path::new) == Some(member),
        "Choose the active build.gradle or build.gradle.kts for this subproject");
    let text = source.trim_start_matches('\u{feff}');
    let parsed = read_gradle_settings(text);
    ensure!(parsed.editable, "Review computed, composite or remapped projects directly in settings");
    let mut revised = text.to_owned();
    let has_descendant = parsed.includes.iter().flat_map(|include| &include.arguments).any(|(included, _)| {
        Path::new(included) != parent && Path::new(included).starts_with(parent)
    });
    ensure!(!has_descendant, "Gradle includes this parent through a nested project");
    match change {
        ProjectMembershipChange::Add { .. } => {
            let newline = if text.contains("\r\n") { "\r\n" } else { "\n" };
            if !text.is_empty() && !text.ends_with('\n') { revised.push_str(newline); }
            revised.push_str(&format!("include(\":{gradle_path}\"){newline}"));
        }
        ProjectMembershipChange::Remove { .. } => {
            let mut matches = parsed.includes.iter().flat_map(|include| {
                include.arguments.iter().filter(|(entry, _)| entry == path).map(move |(_, index)| (include, *index))
            });
            let (include, index) = matches.next().context("This settings file does not list the subproject")?;
            ensure!(matches.next().is_none(), "This settings file includes the subproject more than once");
            remove_gradle_argument(&mut revised, &parsed.tokens, include, index);
        }
    }
    Ok(format!("{}{revised}", &source[..source.len() - text.len()]))
}

fn remove_gradle_argument(
    text: &mut String, tokens: &[GradleLexeme<'_>], include: &GradleInclude, argument: usize,
) {
    use GradleToken::{Line, Symbol};
    let statement = &tokens[include.syntax.clone()];
    let mut ranges = if include.arguments.len() == 1 {
        let range = statement.first().unwrap().span.start..statement.last().unwrap().span.end;
        if text[range.clone()].contains("//") || text[range.clone()].contains("/*") {
            statement.iter().filter(|token| token.kind != Line).map(|token| token.span.clone()).collect()
        } else {
            vec![whole_source_line(text, range)]
        }
    } else {
        let comma = statement.iter().filter(|token| token.kind == Symbol(','))
            .find(|comma| comma.span.start >= tokens[argument].span.end)
            .or_else(|| statement.iter().rev().find(|token| token.kind == Symbol(',')
                && token.span.end <= tokens[argument].span.start));
        let mut ranges = vec![tokens[argument].span.clone()];
        if let Some(comma) = comma { ranges.push(comma.span.clone()); }
        ranges
    };
    ranges.sort_unstable_by_key(|range| std::cmp::Reverse(range.start));
    for range in ranges { text.replace_range(range, ""); }
}

fn ensure_gradle_settings_selected(config: &Path) -> anyhow::Result<&Path> {
    use anyhow::Context;
    let directory = config.parent().context("Missing Gradle project directory")?;
    let alternate = if config.ends_with("settings.gradle") { "settings.gradle.kts" } else { "settings.gradle" };
    anyhow::ensure!(!directory.join(alternate).exists(),
        "Both Gradle settings dialects exist in this folder; Gradle could select a different file");
    Ok(directory)
}

pub(crate) const JVM_TEST_RUNNER: Interface = Interface::TestRunner {
    debug: Some(jvm_test_debug),
    plan: jvm_test_command,
    detect: Some(crate::testing::candidates::jvm),
    scope: crate::testing::Scope::Project,
};

fn jvm_test_debug(
    root: &Path, file: &Path, name: &str, manifest: Option<&Path>,
) -> Result<crate::testing::TestDebugCommand, String> {
    plan_jvm_test_debug(root, file, name, manifest).map_err(|error| format!("{error:#}"))
}

fn plan_jvm_test_debug(root: &Path, file: &Path, name: &str, captured_build: Option<&Path>)
    -> anyhow::Result<crate::testing::TestDebugCommand>
{
    use anyhow::{Context, ensure};
    use crate::testing::JvmTestDriver;
    ensure!(cfg!(unix), "JVM test debugging currently requires a Unix runner");
    ensure!(!name.is_empty(), "Choose a JUnit method filter to debug");
    if let Some(build) = captured_build {
        let module = build.parent().filter(|parent| parent.starts_with(root))
            .context("The captured JVM build file is outside the test workspace")?;
        jvm_test_source_root(file, module)?;
        let (title, framework) = match build.file_name().and_then(|name| name.to_str()) {
            Some("pom.xml") => (format!("Debug Maven test: {name}"), "maven-surefire"),
            Some("build.gradle" | "build.gradle.kts") => (format!("Debug Gradle test: {name}"), "gradle"),
            _ => anyhow::bail!("Choose a captured Maven or Gradle build file"),
        };
        return Ok(crate::testing::TestDebugCommand {
            title, cwd: module.to_owned(), program: file.to_owned(), launch: serde_json::json!({}),
            framework, preparation: None,
        });
    }
    let (mut command, driver) = plan_jvm_test(root, file, name)?;
    let cwd = command.cwd.clone();
    let (module, title, framework) = match &driver {
        JvmTestDriver::Maven { pom, .. } => {
            command.argv.extend(["-DforkCount=1".into(), "-DreuseForks=true".into()]);
            (pom, format!("Debug Maven test: {name}"), "maven-surefire")
        }
        JvmTestDriver::Gradle { script, .. } => {
            (script, format!("Debug Gradle test: {name}"), "gradle")
        }
    };
    let module = module.parent().context("Missing JVM test project directory")?;
    let source_root = jvm_test_source_root(file, module)?;
    Ok(crate::testing::TestDebugCommand {
        title,
        cwd,
        program: file.canonicalize().context("The saved JVM test source is unavailable")?,
        launch: serde_json::json!({}),
        framework,
        preparation: Some(crate::testing::TestDebugPreparation::Jvm { driver, command, source_root }),
    })
}

fn jvm_test_source_root(file: &Path, module: &Path) -> anyhow::Result<std::path::PathBuf> {
    let source_root = module.join(match file.extension().and_then(|extension| extension.to_str()) {
        Some("java") => "src/test/java",
        Some("kt") => "src/test/kotlin",
        _ => anyhow::bail!("Choose a Java or Kotlin test file"),
    });
    anyhow::ensure!(file.starts_with(&source_root), "The test source is outside its JVM test source set");
    Ok(source_root)
}

fn jvm_test_command(root: &Path, file: &Path, name: &str) -> Result<crate::testing::TestCommand, String> {
    plan_jvm_test(root, file, name).map(|(command, _)| command).map_err(|error| format!("{error:#}"))
}

fn plan_jvm_test(root: &Path, file: &Path, name: &str)
    -> anyhow::Result<(crate::testing::TestCommand, crate::testing::JvmTestDriver)>
{
    use anyhow::{Context, ensure};
    let source_path = file.strip_prefix(root)?;
    let (_, source) = crate::read_project_manifest(root, source_path)?;
    let (language, source_set) = match file.extension().and_then(|extension| extension.to_str()) {
        Some("java") => ("java", "src/test/java"),
        Some("kt") => ("kotlin", "src/test/kotlin"),
        _ => anyhow::bail!("Choose a Java or Kotlin test file"),
    };
    if !name.is_empty() {
        let scan = crate::testing::candidates::jvm(language, &source).map_err(anyhow::Error::msg)?;
        ensure!(scan.candidates.iter().any(|item| item.name_filter.as_deref() == Some(name)),
            "The saved source does not declare this JUnit method filter");
    }

    let owner = jvm_test_owner(root, file)?;
    let directory = match &owner {
        JvmTestOwner::Maven(pom) => pom.parent().context("Missing Maven module directory")?,
        JvmTestOwner::Gradle(script) => script.parent().context("Missing Gradle project directory")?,
    };
    ensure!(file.strip_prefix(directory)?.starts_with(source_set),
        "Choose a test in the owning project's {source_set} source set");
    match owner {
        JvmTestOwner::Maven(pom) => plan_maven_test(root, pom, name),
        JvmTestOwner::Gradle(script) => plan_gradle_test(root, &script, name),
    }
}

enum JvmTestOwner {
    Maven(std::path::PathBuf),
    Gradle(std::path::PathBuf),
}

fn jvm_test_owner(root: &Path, file: &Path) -> anyhow::Result<JvmTestOwner> {
    for directory in file.ancestors().skip(1).take_while(|path| path.starts_with(root)) {
        let pom = directory.join("pom.xml");
        let has_pom = pom.symlink_metadata().is_ok();
        let gradle = ["build.gradle", "build.gradle.kts"].iter()
            .map(|name| directory.join(name)).find(|path| path.symlink_metadata().is_ok());
        match (has_pom, gradle) {
            (true, Some(_)) => anyhow::bail!("This test's module has both Maven and Gradle build files"),
            (true, None) => return Ok(JvmTestOwner::Maven(pom)),
            (false, Some(script)) => return Ok(JvmTestOwner::Gradle(script)),
            (false, None) => {}
        }
    }
    anyhow::bail!("No Maven or Gradle build file owns this test source")
}

fn maven_wrapper_inputs(root: &Path, module: &Path) -> anyhow::Result<Option<[std::path::PathBuf; 2]>> {
    let script_name = if cfg!(windows) { "mvnw.cmd" } else { "mvnw" };
    for directory in module.ancestors().take_while(|path| path.starts_with(root)) {
        let script = directory.join(script_name);
        match std::fs::symlink_metadata(&script) {
            Err(error) if error.kind() == std::io::ErrorKind::NotFound => continue,
            Err(error) => return Err(error.into()),
            Ok(_) => {}
        }
        let properties = directory.join(".mvn/wrapper/maven-wrapper.properties");
        for path in [&script, &properties] {
            use anyhow::Context;
            crate::read_project_manifest(root, path)
                .with_context(|| format!("Choose an ordinary Maven wrapper input at {}", path.display()))?;
        }
        return Ok(Some([script, properties]));
    }
    Ok(None)
}

fn maven_command_prefix(wrapper_inputs: Option<&[std::path::PathBuf; 2]>) -> anyhow::Result<Vec<String>> {
    use anyhow::Context;
    let program = match wrapper_inputs {
        Some([script, _]) => script.to_str().context("The Maven wrapper path is not UTF-8")?,
        None => "mvn",
    };
    Ok([program, "--batch-mode", "-Dstyle.color=never"].map(str::to_owned).to_vec())
}

fn plan_maven_test(root: &Path, pom: std::path::PathBuf, name: &str)
    -> anyhow::Result<(crate::testing::TestCommand, crate::testing::JvmTestDriver)>
{
    use anyhow::Context;
    let (_, source) = crate::read_project_manifest(root, &pom)?;
    maven_document(&source)?;
    let cwd = pom.parent().context("Missing Maven module directory")?.to_owned();
    let path = pom.to_str().context("The Maven POM path is not UTF-8")?;
    let wrapper_inputs = maven_wrapper_inputs(root, &cwd)?;
    let mut argv = maven_command_prefix(wrapper_inputs.as_ref())?;
    argv.extend(["--non-recursive".into(), "--file".into(), path.into(), "test".into()]);
    let title = if name.is_empty() {
        "Maven module tests".into()
    } else {
        let (class, method) = name.rsplit_once('.').context("Missing the test's JVM class or method")?;
        argv.push(format!("-Dtest={class}#{method}"));
        argv.push("-Dsurefire.failIfNoSpecifiedTests=true".into());
        format!("Maven test: {name}")
    };
    Ok((crate::testing::TestCommand { title, cwd, argv }, crate::testing::JvmTestDriver::Maven { pom, wrapper_inputs }))
}

fn plan_gradle_test(root: &Path, script: &Path, name: &str)
    -> anyhow::Result<(crate::testing::TestCommand, crate::testing::JvmTestDriver)>
{
    use anyhow::{Context, ensure};
    crate::read_project_manifest(root, script)?;
    let module = script.parent().context("Missing Gradle project directory")?;
    let settings = module.ancestors().take_while(|path| path.starts_with(root))
        .flat_map(|directory| ["settings.gradle", "settings.gradle.kts"].map(|file| directory.join(file)))
        .find(|path| path.is_file()).context("No Gradle settings file owns this test project")?;
    let directory = ensure_gradle_settings_selected(&settings)?;
    let (_, settings_source) = crate::read_project_manifest(root, &settings)?;
    let mut argv = gradle_command_prefix(directory)?;
    let task = if module == directory {
        ":test".to_owned()
    } else {
        let relative = module.strip_prefix(directory)?;
        let parsed = read_gradle_settings(settings_source.trim_start_matches('\u{feff}'));
        ensure!(parsed.editable && parsed.includes.iter().flat_map(|entry| &entry.arguments)
            .any(|(path, _)| Path::new(path).starts_with(relative)),
            "The saved Gradle settings do not identify this literal subproject");
        let path = relative.to_str().context("Non-UTF-8 Gradle project path")?;
        format!(":{}:test", path.replace('/', ":"))
    };
    argv.push(task.clone());
    if !name.is_empty() { argv.extend(["--tests".into(), name.into()]); }
    let title = if name.is_empty() { "Gradle project tests".into() } else { format!("Gradle test: {name}") };
    let command = crate::testing::TestCommand { title, cwd: directory.to_owned(), argv };
    Ok((command, crate::testing::JvmTestDriver::Gradle { settings, script: script.to_owned(), task }))
}

fn gradle_command_prefix(directory: &Path) -> anyhow::Result<Vec<String>> {
    use anyhow::Context;
    let wrapper = directory.join(if cfg!(windows) { "gradlew.bat" } else { "gradlew" });
    let runner = match std::fs::symlink_metadata(&wrapper) {
        Ok(metadata) => {
            anyhow::ensure!(metadata.is_file() && wrapper.canonicalize()? == wrapper,
                "The Gradle wrapper must be an ordinary workspace file");
            wrapper.to_str().context("The Gradle wrapper path is not UTF-8")?.to_owned()
        }
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => "gradle".into(),
        Err(error) => return Err(error.into()),
    };
    let path = directory.to_str().context("The Gradle project path is not UTF-8")?;
    Ok(vec![runner, "--project-dir".into(), path.into(), "--console=plain".into()])
}

const GRADLE_ANALYZE_INIT: &str = r#"import org.gradle.api.plugins.quality.Checkstyle
import org.gradle.api.plugins.quality.Pmd
import org.gradle.api.provider.Property

gradle.projectsEvaluated {
    def root = gradle.rootProject
    root.tasks.register('hickoryAnalyze') {
        def detektTypes = [
            'io.gitlab.arturbosch.detekt': 'io.gitlab.arturbosch.detekt.Detekt',
            'dev.detekt': 'dev.detekt.gradle.Detekt',
        ]
        def checks = root.allprojects.collectMany { project ->
            def types = [Checkstyle, Pmd]
            detektTypes.each { id, className ->
                def plugin = project.plugins.findPlugin(id)
                if (plugin != null) {
                    types.add(plugin.class.classLoader.loadClass(className))
                }
            }
            types.collectMany { type -> project.tasks.withType(type).toList() }
        }.findAll { it.enabled }
        checks.each { check ->
            if (check instanceof Checkstyle) {
                check.showViolations = true
            } else if (check instanceof Pmd) {
                check.consoleOutput = true
            } else if (check.autoCorrect instanceof Property) {
                check.autoCorrect.set(false)
            } else {
                check.autoCorrect = false
            }
            check.outputs.upToDateWhen { false }
            check.outputs.doNotCacheIf('Hickory needs fresh console findings') { true }
        }
        dependsOn(checks)
        doLast {
            if (checks.empty) {
                throw new GradleException('This Gradle build has no enabled Checkstyle, PMD or Detekt tasks.')
            }
        }
    }
}
"#;

fn gradle_project_command(config: &Path, operation: ProjectBuildOperation) -> anyhow::Result<ManifestCommand> {
    let directory = ensure_gradle_settings_selected(config)?;
    let mut argv = gradle_command_prefix(directory)?;
    match operation {
        ProjectBuildOperation::Build => argv.push("build".into()),
        ProjectBuildOperation::Clean => argv.push("clean".into()),
        ProjectBuildOperation::Pack => argv.push("assemble".into()),
        ProjectBuildOperation::Publish => anyhow::bail!("Gradle Publish is unavailable through project builds"),
        ProjectBuildOperation::Test => argv.push("test".into()),
        ProjectBuildOperation::Analyze => {
            argv.extend(["--no-configuration-cache", "--continue", ":hickoryAnalyze"].map(str::to_owned));
            let mut plan = ManifestCommand::from((directory.to_owned(), argv));
            plan.input = Some(crate::ManifestCommandInput {
                flag: "--init-script", filename: "hickory-analyze.gradle", contents: GRADLE_ANALYZE_INIT,
            });
            return Ok(plan);
        }
        ProjectBuildOperation::Rebuild => argv.extend(["--rerun-tasks".into(), "build".into()]),
    }
    Ok((directory.to_owned(), argv).into())
}

// Gradle forwards Checkstyle's Ant listener with a logger prefix. Consume that
// explicit prefix before sharing the Checkstyle parser and its column rules.
fn gradle_build_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    let mut rows = std::collections::BTreeSet::new();
    let mut carets = output.lines().skip(2);
    for header in output.lines() {
        let caret = carets.next();
        if let Some(diagnostic) = header.strip_prefix("[ant:checkstyle] ")
            .and_then(checkstyle_console_diagnostic)
            .or_else(|| gradle_pmd_diagnostic(header))
            .or_else(|| gradle_detekt_diagnostic(header))
            .or_else(|| gradle_kotlin_diagnostic(header))
            .or_else(|| gradle_javac_diagnostic(header, caret?))
        {
            rows.insert(diagnostic);
            if rows.len() >= 512 { break; }
        }
    }
    rows.into_iter().collect()
}

fn gradle_pmd_diagnostic(header: &str) -> Option<BuildDiagnostic> {
    static TEXT_ROW: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^(.+?\.java):([0-9]+):\t([a-zA-Z0-9_]+):\t(.+)$").unwrap()
    });
    let row = TEXT_ROW.captures(header)?;
    if !Path::new(&row[1]).is_absolute() { return None; }
    let line = row[2].parse::<u32>().ok().filter(|line| *line > 0)?;
    // The text renderer carries neither a column nor a severity per rule.
    Some(BuildDiagnostic {
        path: row[1].into(), line, column: 1, column_unit: BuildColumnUnit::Utf16, end: None,
        severity: "warning".into(), code: row[3].into(), message: row[4].into(),
    })
}

fn gradle_detekt_diagnostic(header: &str) -> Option<BuildDiagnostic> {
    static ROW: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^(.+?\.kts?):([0-9]+):([0-9]+)(:?)[ ](.+) \[([a-zA-Z0-9_]+)\]$").unwrap()
    });
    // Detekt 2 adds a severity prefix and drops the colon after the column.
    let (severity, header, uses_prefix) = match header.split_once(": ") {
        Some(("e", rest)) => ("error", rest, true),
        Some(("w", rest)) => ("warning", rest, true),
        Some(("i", rest)) => ("info", rest, true),
        _ => ("warning", header, false),
    };
    let row = ROW.captures(header)?;
    if !Path::new(&row[1]).is_absolute() || row[4].is_empty() != uses_prefix { return None; }
    let line = row[2].parse::<u32>().ok().filter(|line| *line > 0)?;
    let column = row[3].parse::<u32>().ok().filter(|column| *column > 0)?;
    Some(BuildDiagnostic {
        path: row[1].into(), line, column, column_unit: BuildColumnUnit::Utf16, end: None,
        severity: severity.into(), code: row[6].into(), message: row[5].into(),
    })
}

fn gradle_javac_diagnostic(header: &str, caret: &str) -> Option<BuildDiagnostic> {
    static JAVAC: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^(.+?\.java):(\d+): (error|warning): (.+)$").unwrap()
    });
    let record = JAVAC.captures(header)?;
    let indent = &header[..header.len() - header.trim_start_matches([' ', '\t']).len()];
    // The compiler header supplies the line. Only a caret beneath the
    // printed source supplies the position to attach to that line.
    let prefix = caret.strip_prefix(indent)?.strip_suffix('^')?;
    if !prefix.chars().all(|ch| matches!(ch, ' ' | '\t')) { return None; }
    let offset = prefix.chars().fold(0usize, |offset, ch| {
        if ch == '\t' { (offset + 8) & !7 } else { offset + 1 }
    });
    let line = record[2].parse().ok()?;
    if line == 0 { return None; }
    Some(BuildDiagnostic {
        path: record[1].trim_start().into(), line, column: u32::try_from(offset + 1).ok()?,
        column_unit: BuildColumnUnit::Utf16WithTabStops, end: None,
        severity: record[3].into(), code: String::new(), message: record[4].into(),
    })
}

fn gradle_kotlin_diagnostic(header: &str) -> Option<BuildDiagnostic> {
    static KOTLIN: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^([ew]):\s+(.+?\.kts?):(?:\s*\((\d+),\s*(\d+)\):|(\d+):(\d+):?)\s+(.+)$")
            .expect("valid Kotlin diagnostic pattern")
    });
    let record = KOTLIN.captures(header.trim_start())?;
    let line = record.get(3).or_else(|| record.get(5))?.as_str().parse().ok()?;
    let column = record.get(4).or_else(|| record.get(6))?.as_str().parse().ok()?;
    if line == 0 || column == 0 { return None; }

    // Kotlin emits a file URI in Gradle. Decode it before the shared build
    // report matches the path and its saved bytes against the workspace.
    let location = &record[2];
    let path = if location.starts_with("file:") {
        let uri = url::Url::parse(location).ok()?;
        if uri.host_str().is_some_and(|host| host != "localhost")
            || uri.query().is_some() || uri.fragment().is_some()
        {
            return None;
        }
        uri.to_file_path().ok()?.into_os_string().into_string().ok()?
    } else if !location.contains("://") {
        location.to_owned()
    } else {
        return None;
    };
    if path.chars().any(char::is_control) { return None; }
    Some(BuildDiagnostic {
        path, line, column, column_unit: BuildColumnUnit::Utf16, end: None,
        severity: if &record[1] == "e" { "error".into() } else { "warning".into() },
        code: String::new(), message: record[7].into(),
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn maven_project_build_reads_reactor_and_guards_nested_poms() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let selected = Path::new("pom.xml");
        let source = r#"<project xmlns="http://maven.apache.org/POM/4.0.0">
            <modules><module>with spaces</module><module>tools/custom.xml</module></modules>
        </project>"#;
        let child = root.join("with spaces/pom.xml");
        for (file, text) in [(root.join(selected), source), (child.clone(), "<project/>"),
            (root.join("tools/custom.xml"), "<project/>")] {
            std::fs::create_dir_all(file.parent().unwrap()).unwrap();
            std::fs::write(file, text).unwrap();
        }
        assert!(!has_project_members(Path::new("build.gradle")));
        let reading = project_membership(&root, selected).unwrap();
        assert_eq!(reading.members, ["tools/custom.xml", "with spaces/pom.xml"]);
        let plan = project_members_build(&root, selected, &reading.manifest_hash, None).unwrap();
        assert_eq!(plan.cwd, root);
        assert_eq!(plan.argv, ["mvn", "--batch-mode", "-Dstyle.color=never", "--file",
            root.join(selected).to_str().unwrap(), "compile"]);
        assert!(reading.can_rebuild && reading.can_clean && reading.can_pack && reading.can_test);
        let command = |operation| project_members_build_operation(&root, selected, &reading.manifest_hash, None, operation);
        for (operation, phases) in [
            (ProjectBuildOperation::Clean, &["clean"][..]),
            (ProjectBuildOperation::Rebuild, &["clean", "compile"][..]),
            (ProjectBuildOperation::Pack, &["package"][..]),
            (ProjectBuildOperation::Test, &["test"][..]),
        ] {
            let action = command(operation).unwrap();
            assert_eq!(action.cwd, root);
            assert_eq!(action.argv[..5], plan.argv[..5]);
            assert_eq!(&action.argv[5..], phases);
        }
        let standalone = Path::new("with spaces/pom.xml");
        let reading = project_membership(&root, standalone).unwrap();
        assert!(reading.members.is_empty() && reading.can_build && !reading.can_edit_members);
        assert!(project_members_build(&root, standalone, &reading.manifest_hash, None).is_ok());
        std::fs::write(&child, "<project><modules><module>../../outside</module></modules></project>").unwrap();
        for operation in [ProjectBuildOperation::Build, ProjectBuildOperation::Clean, ProjectBuildOperation::Rebuild, ProjectBuildOperation::Pack, ProjectBuildOperation::Test] {
            assert!(command(operation).is_err());
        }
        std::fs::write(root.join(selected), format!("{source}\n")).unwrap();
        for operation in [ProjectBuildOperation::Build, ProjectBuildOperation::Clean, ProjectBuildOperation::Rebuild, ProjectBuildOperation::Pack, ProjectBuildOperation::Test] {
            assert!(command(operation).is_err());
        }
    }

    #[test]
    fn maven_analysis_binds_checkstyle_to_the_saved_pom() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("pom.xml");
        let source = "<project xmlns='http://maven.apache.org/POM/4.0.0'><build><pluginManagement><plugins><plugin><artifactId>maven-checkstyle-plugin</artifactId></plugin></plugins></pluginManagement></build></project>";
        std::fs::write(root.join(manifest), source).unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_analyze);
        let plan = project_members_build_operation(&root, manifest, &reading.manifest_hash,
            None, ProjectBuildOperation::Analyze).unwrap();
        assert_eq!(plan.cwd, root);
        assert_eq!(&plan.argv[5..], ["--fail-at-end", "-Dcheckstyle.consoleOutput=true",
            "org.apache.maven.plugins:maven-checkstyle-plugin:check"]);
        std::fs::write(root.join(manifest), "<project/>").unwrap();
        assert!(!project_membership(&root, manifest).unwrap().can_analyze);

        let file = root.join("src/with spaces.java");
        let output = format!("[ERROR] {}:1:59: Missing braces. [NeedBraces]\n[ERROR] src/with spaces.java:[1,59] (blocks) NeedBraces: Missing braces.\n", file.display());
        let rows = project_build_diagnostics(manifest, &output).unwrap();
        assert_eq!(rows.len(), 1);
        assert_eq!((&*rows[0].path, rows[0].column, &*rows[0].code), (file.to_str().unwrap(), 59, "NeedBraces"));
        assert_eq!(rows[0].column_unit, BuildColumnUnit::UnicodeScalarWithoutTabs);
    }

    #[test]
    fn maven_analysis_selects_only_saved_checkstyle_executions() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("pom.xml");
        let source = r#"<project><build><plugins><plugin>
            <artifactId>maven-checkstyle-plugin</artifactId><executions>
                <execution><id>strict-rules</id><goals><goal>check</goal></goals></execution>
                <execution><id>report-only</id><goals><goal>checkstyle</goal></goals></execution>
                <execution><id>${dynamic}</id><goals><goal>check</goal></goals></execution>
            </executions></plugin></plugins></build></project>"#;
        std::fs::write(root.join(manifest), source).unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        let choices = reading.analyze_configurations.unwrap();
        let names: Vec<_> = choices.iter().map(|choice| choice.configuration.as_str()).collect();
        assert_eq!(names, ["strict-rules"]);
        let plan = project_members_build_operation(&root, manifest, &reading.manifest_hash,
            Some(&choices[0]), ProjectBuildOperation::Analyze).unwrap();
        assert_eq!(plan.argv.last().unwrap(), "org.apache.maven.plugins:maven-checkstyle-plugin:check@strict-rules");
        let forged = ProjectBuildConfiguration {
            configuration: "report-only".into(), ..choices[0].clone()
        };
        assert!(project_members_build_operation(&root, manifest, &reading.manifest_hash,
            Some(&forged), ProjectBuildOperation::Analyze).is_err());
    }

    #[test]
    fn gradle_projects_reads_literal_settings_and_binds_the_selected_root() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let settings = Path::new("workspace/settings.gradle.kts");
        for (dir, script) in [
            ("app", "build.gradle.kts"), ("libs/core", "build.gradle"), ("ignored", "build.gradle"),
        ] {
            let folder = root.join("workspace").join(dir);
            std::fs::create_dir_all(&folder).unwrap();
            std::fs::write(folder.join(script), "").unwrap();
        }
        let source = concat!(
            "rootProject.name = \"fixture\"\n",
            "/* include(\":ignored\") */\n",
            "val notes = \"\"\"\ninclude(\":ignored\")\n\"\"\"\n",
            "if (false) { include(\":ignored\") }\n",
            "include(\n  \":app\", // use the local project\n  \":libs:core\",\n  \":empty\",\n)\n",
        );
        std::fs::write(root.join(settings), source).unwrap();
        let reading = project_membership(&root, settings).unwrap();
        assert_eq!(reading.members, ["workspace/app/build.gradle.kts", "workspace/libs/core/build.gradle"]);
        assert!(reading.can_pack && reading.can_test);
        let directory = root.join("workspace");
        for (operation, args) in [
            (ProjectBuildOperation::Build, &["build"][..]),
            (ProjectBuildOperation::Clean, &["clean"][..]),
            (ProjectBuildOperation::Rebuild, &["--rerun-tasks", "build"][..]),
            (ProjectBuildOperation::Pack, &["assemble"][..]),
            (ProjectBuildOperation::Test, &["test"][..]),
        ] {
            let plan = project_members_build_operation(&root, settings, &reading.manifest_hash, None, operation).unwrap();
            assert_eq!(plan.cwd, directory);
            assert_eq!(plan.argv[..4], ["gradle", "--project-dir", directory.to_str().unwrap(), "--console=plain"]);
            assert_eq!(&plan.argv[4..], args);
        }
        let alternate = Path::new("workspace/settings.gradle");
        std::fs::write(root.join(alternate), "include ':app', ':libs:core'\n").unwrap();
        assert_eq!(project_membership(&root, alternate).unwrap().members, reading.members);
        assert!(project_members_build(&root, settings, &reading.manifest_hash, None).is_err());
        std::fs::remove_file(root.join(alternate)).unwrap();

        let wrapper = directory.join(if cfg!(windows) { "gradlew.bat" } else { "gradlew" });
        std::fs::write(&wrapper, "").unwrap();
        let plan = project_members_build_operation(&root, settings, &reading.manifest_hash, None, ProjectBuildOperation::Test).unwrap();
        assert_eq!(plan.argv[0], wrapper.to_str().unwrap());
        assert_eq!(plan.argv.last().unwrap(), "test");
        std::fs::write(root.join(settings), "include(\":app\")\nproject(\":app\").projectDir = file(\"ignored\")\n").unwrap();
        assert!(project_members_build(&root, settings, &reading.manifest_hash, None).is_err());
        let remapped = project_membership(&root, settings).unwrap();
        assert!(remapped.members.is_empty() && remapped.can_build);
    }

    #[test]
    fn gradle_membership_edit_preserves_other_arguments_and_refuses_dynamic_settings() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let settings = Path::new("workspace/settings.gradle.kts");
        let member = "workspace/tools/new tool/build.gradle.kts";
        for script in ["workspace/app/build.gradle", "workspace/tools/build.gradle", member,
            "workspace/dormant/build.gradle"] {
            let path = root.join(script);
            std::fs::create_dir_all(path.parent().unwrap()).unwrap();
            std::fs::write(path, "").unwrap();
        }
        let source = concat!(
            "\u{feff}rootProject.name = \"fixture\"\r\n",
            "include(\r\n",
            "    \":app\", // keep with app\r\n",
            "    \":tools\", // preserve comment even on removal\r\n",
            ")\r\n",
            "// another note",
        );
        std::fs::write(root.join(settings), source).unwrap();
        let reading = project_membership(root, settings).unwrap();
        assert!(reading.can_edit_members);
        let hidden = "workspace/.hidden/build.gradle";
        std::fs::create_dir(root.join("workspace/.hidden")).unwrap();
        std::fs::write(root.join(hidden), "").unwrap();
        assert!(project_membership_edit(root, settings, &reading.manifest_hash, hidden,
            ProjectMemberOperation::Add).unwrap_err().to_string().contains("literal Gradle project path"));
        let (before, added) = project_membership_edit(root, settings, &reading.manifest_hash,
            member, ProjectMemberOperation::Add).unwrap();
        assert_eq!(before, source);
        assert_eq!(added, format!("{source}\r\ninclude(\":tools:new tool\")\r\n"));
        assert_eq!(std::fs::read_to_string(root.join(settings)).unwrap(), source);
        std::fs::write(root.join(settings), &added).unwrap();
        let updated = project_membership(root, settings).unwrap();
        assert_eq!(updated.members, ["workspace/app/build.gradle", "workspace/tools/build.gradle", member]);
        assert!(project_membership_edit(root, settings, &reading.manifest_hash,
            member, ProjectMemberOperation::Remove).is_err());
        assert!(project_membership_edit(root, settings, &updated.manifest_hash,
            "workspace/tools/build.gradle", ProjectMemberOperation::Remove).unwrap_err().to_string().contains("nested project"));
        let (_, removed) = project_membership_edit(root, settings, &updated.manifest_hash,
            member, ProjectMemberOperation::Remove).unwrap();
        assert_eq!(removed, format!("{source}\r\n"));
        std::fs::write(root.join(settings), &removed).unwrap();
        let saved = project_membership(root, settings).unwrap();
        let (_, removed) = project_membership_edit(root, settings, &saved.manifest_hash,
            "workspace/tools/build.gradle", ProjectMemberOperation::Remove).unwrap();
        assert_eq!(removed, format!("{}\r\n", source.replace("\":tools\",", "")));
        assert!(root.join(member).is_file());

        for script in [r#"include(moduleName)"#, r#"includeBuild("outside")"#,
            r#"include(":app"); project(":app").projectDir = file("dormant")"#] {
            std::fs::write(root.join(settings), script).unwrap();
            let saved = project_membership(root, settings).unwrap();
            assert!(!saved.can_edit_members && saved.can_build);
        }
        let groovy = Path::new("workspace/settings.gradle");
        std::fs::remove_file(root.join(settings)).unwrap();
        std::fs::write(root.join(groovy), "include ':app', ':tools' // keep\r\n").unwrap();
        let saved = project_membership(root, groovy).unwrap();
        let (_, removed) = project_membership_edit(root, groovy, &saved.manifest_hash,
            "workspace/app/build.gradle", ProjectMemberOperation::Remove).unwrap();
        assert_eq!(removed, "include  ':tools' // keep\r\n");
    }

    #[test]
    fn gradle_analyze_plans_a_provider_owned_init_script() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let settings = Path::new("settings.gradle.kts");
        std::fs::write(root.join(settings), "rootProject.name = \"fixture\"\n").unwrap();
        let reading = project_membership(&root, settings).unwrap();
        assert!(reading.can_analyze);
        let plan = project_members_build_operation(&root, settings, &reading.manifest_hash,
            None, ProjectBuildOperation::Analyze).unwrap();
        assert_eq!(plan.cwd, root);
        assert_eq!(&plan.argv[4..], ["--no-configuration-cache", "--continue", ":hickoryAnalyze"]);
        assert_eq!(plan.input.unwrap().flag, "--init-script");
        let build = project_members_build_operation(&root, settings, &reading.manifest_hash,
            None, ProjectBuildOperation::Build).unwrap();
        assert!(build.input.is_none());
    }

    #[test]
    fn gradle_detekt_uses_absolute_source_and_utf16_columns() {
        let fixture = tempfile::tempdir().unwrap();
        let file = fixture.path().canonicalize().unwrap().join("src/with spaces.kt");
        let output = format!("{}:1:37: This expression contains a magic number. [MagicNumber]\nsrc/other.kt:1:37: Relative path. [MagicNumber]", file.display());
        let rows = project_build_diagnostics(Path::new("settings.gradle.kts"), &output).unwrap();
        assert_eq!(rows.len(), 1);
        let row = &rows[0];
        assert_eq!(row.path, file.to_str().unwrap());
        assert_eq!((row.line, row.column), (1, 37));
        assert_eq!(row.column_unit, BuildColumnUnit::Utf16);
        assert_eq!((&*row.severity, &*row.code), ("warning", "MagicNumber"));
        let version_two = format!("e: {}:1:37 This expression contains a magic number. [MagicNumber]", file.display());
        let rows = project_build_diagnostics(Path::new("settings.gradle.kts"), &version_two).unwrap();
        assert_eq!(rows.len(), 1);
        assert_eq!((&*rows[0].severity, &*rows[0].code), ("error", "MagicNumber"));
    }

    #[test]
    fn gradle_pmd_findings_link_to_the_start_of_the_reported_line() {
        let fixture = tempfile::tempdir().unwrap();
        let file = fixture.path().canonicalize().unwrap().join("src/with spaces.java");
        let output = format!("{}:2:\tUnusedPrivateMethod:\tUnused method: helper().\nsrc/other.java:2:\tRule:\tRelative path.", file.display());
        let rows = project_build_diagnostics(Path::new("settings.gradle.kts"), &output).unwrap();
        assert_eq!(rows.len(), 1);
        let row = &rows[0];
        assert_eq!(row.path, file.to_str().unwrap());
        assert_eq!((row.line, row.column), (2, 1));
        assert_eq!((&*row.severity, &*row.code, &*row.message),
            ("warning", "UnusedPrivateMethod", "Unused method: helper()."));
    }

    #[test]
    fn gradle_checkstyle_findings_use_the_ant_listener_prefix() {
        let fixture = tempfile::tempdir().unwrap();
        let file = fixture.path().canonicalize().unwrap().join("src/with spaces.java");
        let finding = format!("[ERROR] {}:1:60: Missing braces. [NeedBraces]", file.display());
        let output = format!("{finding}\n[ant:checkstyle] {finding}\n[ant:checkstyle] {finding}");
        let rows = project_build_diagnostics(Path::new("settings.gradle"), &output).unwrap();
        assert_eq!(rows.len(), 1);
        let row = &rows[0];
        assert_eq!(row.path, file.to_str().unwrap());
        assert_eq!((row.line, row.column), (1, 60));
        assert_eq!(row.column_unit, BuildColumnUnit::UnicodeScalarWithoutTabs);
        assert_eq!((&*row.severity, &*row.code), ("error", "NeedBraces"));
        assert!(project_build_diagnostics(Path::new("settings.gradle"), &finding).unwrap().is_empty());
    }

    #[test]
    fn gradle_javac_diagnostics_keep_exact_caret_columns() {
        let text = concat!(
            "/work/source/Bad.java:7: error: cannot find symbol\n",
            "    missing();\n",
            "    ^\n",
            "  /work/source/Bad.java:7: error: cannot find symbol\n",
            "      missing();\n",
            "      ^\n",
            "/work/source/Bad.java:9: warning: incomplete report\n",
        );
        let reports = project_build_diagnostics(Path::new("settings.gradle"), text).unwrap();
        assert_eq!(reports.len(), 1);
        let diagnostic = &reports[0];
        assert_eq!((&*diagnostic.path, diagnostic.line, diagnostic.column), ("/work/source/Bad.java", 7, 5));
        assert_eq!(diagnostic.column_unit, BuildColumnUnit::Utf16WithTabStops);
    }

    #[test]
    fn maven_jvm_test_runs_bind_the_nearest_pom_and_surefire_filter() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let module = root.join("reactor/app");
        let java = module.join("src/test/java/Demo.java");
        let kotlin = module.join("src/test/kotlin/Demo.kt");
        for source in [&java, &kotlin] { std::fs::create_dir_all(source.parent().unwrap()).unwrap(); }
        std::fs::write(root.join("reactor/pom.xml"), "<project><packaging>pom</packaging></project>").unwrap();
        let pom = module.join("pom.xml");
        std::fs::write(&pom, "<project/>").unwrap();
        std::fs::write(&java, "package witness; import org.junit.Test; class Demo { @Test void chosen() {} }\n").unwrap();
        std::fs::write(&kotlin, concat!(
            "package witness\nimport org.junit.Test\nclass Demo {\n",
            " @Test fun \x60chosen case\x60() {}\n}\n",
        )).unwrap();
        for (file, language, method) in [(&java, "java", "chosen"), (&kotlin, "kotlin", "chosen case")] {
            let candidate = format!("witness.Demo.{method}");
            let plan = crate::testing::test_command(&root, file, &candidate, language).unwrap();
            assert_eq!(plan.cwd, module);
            assert_eq!(&plan.argv[..7], ["mvn", "--batch-mode", "-Dstyle.color=never", "--non-recursive",
                "--file", pom.to_str().unwrap(), "test"]);
            assert_eq!(plan.argv[7..], [format!("-Dtest=witness.Demo#{method}"), "-Dsurefire.failIfNoSpecifiedTests=true".into()]);
            let scope = crate::testing::test_command(&root, file, "", language).unwrap();
            assert_eq!(scope.argv, plan.argv[..7]);
            assert!(crate::testing::test_command(&root, file, "witness.Demo.*", language).is_err());
        }
        let reactor = root.join("reactor");
        let wrapper_name = if cfg!(windows) { "mvnw.cmd" } else { "mvnw" };
        let script = reactor.join(wrapper_name);
        let properties = reactor.join(".mvn/wrapper/maven-wrapper.properties");
        std::fs::create_dir_all(properties.parent().unwrap()).unwrap();
        std::fs::write(&properties, "distributionUrl=fixture\n").unwrap();
        std::fs::write(&script, "fixture wrapper\n").unwrap();
        let build = maven_project_command(&root, &pom, "<project/>", ProjectBuildOperation::Build).unwrap();
        let run = crate::testing::test_command(&root, &java, "witness.Demo.chosen", "java").unwrap();
        let test = maven_project_command(&root, &pom, "<project/>", ProjectBuildOperation::Test).unwrap();
        assert_eq!(build.argv[0], script.to_str().unwrap());
        assert_eq!(test.argv[..5], build.argv[..5]);
        assert_eq!(&test.argv[5..], ["test"]);
        assert_eq!(run.argv[0], build.argv[0]);
        assert_eq!(run.cwd, module);
        #[cfg(unix)]
        {
            let debug = crate::testing::test_debug_command(&root, &java, "witness.Demo.chosen", "java").unwrap();
            assert!(matches!(debug.preparation, Some(crate::testing::TestDebugPreparation::Jvm {
                driver: crate::testing::JvmTestDriver::Maven { wrapper_inputs: Some(inputs), .. }, command, ..
            }) if inputs == [script.clone(), properties] && command.argv[0] == run.argv[0]));
            std::os::unix::fs::symlink(&script, module.join(wrapper_name)).unwrap();
            let error = crate::testing::test_command(&root, &java, "witness.Demo.chosen", "java").unwrap_err();
            assert!(error.contains("ordinary Maven wrapper input"), "{error}");
            std::fs::remove_file(module.join(wrapper_name)).unwrap();
        }
        std::fs::write(module.join("build.gradle"), "").unwrap();
        assert!(crate::testing::test_command(&root, &java, "witness.Demo.chosen", "java")
            .unwrap_err().contains("both Maven and Gradle"));
        std::fs::remove_file(module.join("build.gradle")).unwrap();
        std::fs::remove_file(pom).unwrap();
        assert!(crate::testing::test_command(&root, &java, "witness.Demo.chosen", "java")
            .unwrap_err().contains("owning project's src/test/java"));
    }

    #[test]
    fn gradle_jvm_test_runs_bind_a_saved_method_and_one_subproject() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let settings = root.join("settings.gradle.kts");
        std::fs::write(&settings, "include(\":services:app\")\n").unwrap();
        let module = root.join("services/app");
        std::fs::create_dir_all(module.join("src/test/java")).unwrap();
        std::fs::create_dir_all(module.join("src/test/kotlin")).unwrap();
        std::fs::write(module.join("build.gradle.kts"), "").unwrap();
        let java = module.join("src/test/java/Demo.java");
        let kotlin = module.join("src/test/kotlin/Demo.kt");
        std::fs::write(&java, concat!(
            "package witness;\nimport org.junit.Test;\n",
            "class Demo { @Test void selected() {} void unrelated() {} }\n",
        )).unwrap();
        std::fs::write(&kotlin, concat!(
            "package witness\nimport kotlin.test.Test as Check\n",
            "class Demo {\n @Check fun \x60selected case\x60() {}\n fun fake() {}\n}\n",
        )).unwrap();
        for (file, language, filter) in [
            (&java, "java", "witness.Demo.selected"),
            (&kotlin, "kotlin", "witness.Demo.selected case"),
        ] {
            let source = std::fs::read_to_string(file).unwrap();
            let scan = crate::testing::candidates::detect(language, &source).unwrap();
            assert!(scan.syntax_complete, "{scan:?}");
            assert_eq!(scan.candidates.len(), 1);
            assert_eq!(scan.candidates[0].name_filter.as_deref(), Some(filter));
            let run = crate::testing::test_command(&root, file, filter, language).unwrap();
            assert_eq!(run.cwd, root);
            assert_eq!(run.argv[4..], [":services:app:test", "--tests", filter]);
            let project = crate::testing::test_command(&root, file, "", language).unwrap();
            assert_eq!(project.argv[4..], [":services:app:test"]);
            assert!(crate::testing::test_command(&root, file, "witness.Demo.*", language).is_err());
        }
        let shadowed = "import org.junit.*; import other.Test; class Demo { @Test void unrelated() {} }";
        assert!(crate::testing::candidates::detect("java", shadowed).unwrap().candidates.is_empty());
        for (folder, task) in [("services", Some(":services:test")), ("service", None)] {
            let java = root.join(folder).join("src/test/java/Demo.java");
            std::fs::create_dir_all(java.parent().unwrap()).unwrap();
            std::fs::copy(module.join("src/test/java/Demo.java"), &java).unwrap();
            std::fs::write(root.join(folder).join("build.gradle.kts"), "").unwrap();
            let run = crate::testing::test_command(&root, &java, "witness.Demo.selected", "java");
            let debug = crate::testing::test_debug_command(&root, &java, "witness.Demo.selected", "java");
            if let Some(task) = task {
                assert_eq!(run.unwrap().argv[4], task);
                assert!(matches!(debug.unwrap().preparation, Some(crate::testing::TestDebugPreparation::Jvm {
                    driver: crate::testing::JvmTestDriver::Gradle { task: selected, .. }, ..
                }) if selected == task));
            } else {
                assert!(run.is_err());
                assert!(debug.is_err());
            }
        }
        std::fs::write(&settings, "include(appModule)\n").unwrap();
        assert!(crate::testing::test_command(&root, &java, "witness.Demo.selected", "java").is_err());
    }

    #[test]
    fn gradle_kotlin_diagnostics_resolve_local_uris_and_keep_utf16_columns() {
        let fixture = tempfile::tempdir().unwrap();
        let source = fixture.path().join("Bad path + café%.kt");
        let uri = url::Url::from_file_path(&source).unwrap();
        let log = format!(
            "w: src/Example.kt: (2, 5): An older positioned warning\n\
             e: settings.gradle.kts:3:7: Unresolved reference 'plugin'.\n\
             e: file://other.example/outside.kt:1:2 Remote location\n\
             e: file:///local/Other.kt:0:6 Invalid line\n\
             e: {uri}:1:41 Unresolved reference 'missing'."
        );
        let rows = project_build_diagnostics(Path::new("settings.gradle.kts"), &log).unwrap();
        assert_eq!(rows.len(), 3);
        let error = rows.iter().find(|row| row.path == source.to_str().unwrap()).unwrap();
        assert_eq!((error.line, error.column, &*error.severity), (1, 41, "error"));
        assert_eq!(error.column_unit, BuildColumnUnit::Utf16);
        assert!(rows.iter().any(|row| row.path == "settings.gradle.kts" && row.column == 7));
        assert!(rows.iter().any(|row| row.path == "src/Example.kt" && row.column == 5 && row.severity == "warning"));
        assert_eq!(project_build_source_extensions(Path::new("settings.gradle")).unwrap(), ["java", "kt", "kts"]);
    }

    #[test]
    fn maven_membership_edit_preserves_xml_and_refuses_reactor_cycles() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let manifest = Path::new("reactor/pom.xml");
        let member = "tools & library/pom-build.xml";
        for directory in ["reactor", "tools & library", "keep"] {
            std::fs::create_dir(root.join(directory)).unwrap();
        }
        let source = concat!(
            "\u{feff}<m:project xmlns:m=\"http://maven.apache.org/POM/4.0.0\">\r\n",
            "  <m:packaging>pom</m:packaging>\r\n",
            "  <m:modules>\r\n",
            "    <!-- keep this note -->\r\n",
            "    <m:module>../keep</m:module>\r\n",
            "  </m:modules>\r\n",
            "  <m:profiles><m:profile><m:modules><m:module>profile</m:module></m:modules></m:profile></m:profiles>\r\n",
            "</m:project>\r\n",
        );
        std::fs::write(root.join(manifest), source).unwrap();
        std::fs::write(root.join("keep/pom.xml"), "<project/>").unwrap();
        std::fs::write(root.join(member), "<project><modules><module>../reactor</module></modules></project>").unwrap();
        let reading = project_membership(root, manifest).unwrap();
        assert!(reading.can_edit_members);
        assert_eq!(reading.members, ["keep/pom.xml"]);
        assert!(project_membership_edit(root, manifest, &reading.manifest_hash, member, ProjectMemberOperation::Add)
            .unwrap_err().to_string().contains("reactor cycle"));
        std::fs::write(root.join(member), "<project/>").unwrap();
        let (before, added) = project_membership_edit(root, manifest, &reading.manifest_hash, member,
            ProjectMemberOperation::Add).unwrap();
        assert_eq!(before, source);
        assert_eq!(added, source.replace("  </m:modules>\r\n", concat!(
            "    <m:module>../tools &amp; library/pom-build.xml</m:module>\r\n",
            "  </m:modules>\r\n",
        )));
        assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
        std::fs::write(root.join(manifest), &added).unwrap();
        assert!(project_membership_edit(root, manifest, &reading.manifest_hash, member, ProjectMemberOperation::Remove).is_err());
        let updated = project_membership(root, manifest).unwrap();
        assert_eq!(updated.members, ["keep/pom.xml", member]);
        std::fs::remove_file(root.join(member)).unwrap();
        let (_, removed) = project_membership_edit(root, manifest, &updated.manifest_hash, member,
            ProjectMemberOperation::Remove).unwrap();
        assert_eq!(removed, source);
        for ordinary in ["<project><packaging>pom</packaging></project>",
            "<project><packaging>pom</packaging><modules/></project>"] {
            std::fs::write(root.join(manifest), ordinary).unwrap();
            std::fs::write(root.join(member), "<project/>").unwrap();
            let saved = project_membership(root, manifest).unwrap();
            let (_, planned) = project_membership_edit(root, manifest, &saved.manifest_hash, member,
                ProjectMemberOperation::Add).unwrap();
            let entries = maven_modules(root, &root.join(manifest), &planned).unwrap();
            assert_eq!(entries, ["../tools & library/pom-build.xml"]);
        }
    }

    #[test]
    fn maven_project_build_parses_positioned_diagnostics_and_collapses_summaries() {
        let error = "[ERROR] /workspace/with spaces/App.java:[2,47] cannot find symbol";
        let output = format!("\x1b[31m{error}\x1b[0m\r\n{error}\n[WARNING] Src.java:[5,1] obsolete\n[ERROR]   symbol: method missing()");
        let rows = project_build_diagnostics(Path::new("pom.xml"), &output).unwrap();
        assert_eq!(rows.len(), 2);
        assert_eq!((&*rows[0].path, rows[0].line, rows[0].column, &*rows[0].message),
            ("/workspace/with spaces/App.java", 2, 47, "cannot find symbol"));
        assert_eq!(rows[0].column_unit, BuildColumnUnit::Utf16WithTabStops);
        assert_eq!(rows[1].severity, "warning");
    }
}
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/java.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

### Inspect Maven requirements and resolve the selected reactor

Read dependencies declared directly in the POM and its profiles, including
dependency management entries. Keep Maven property references as authored.
Listing a profile dependency does not imply that the profile is active.
Resolve and update checks reuse the build provider's POM, wrapper and reactor
validation. Maven determines the effective dependency tree and available
updates, then prints those reports in the existing terminal.

<storycode:copy id="maven-package-reading">
fn maven_package_requirements(source: &str) -> anyhow::Result<Vec<ProjectPackage>> {
    let document = maven_document(source)?;
    Ok(maven_package_declarations(document.root_element())?.into_iter().map(|(_, package)| package).collect())
}

fn maven_package_declarations<'doc, 'input: 'doc>(
    project: roxmltree::Node<'doc, 'input>,
) -> anyhow::Result<Vec<(roxmltree::Node<'doc, 'input>, ProjectPackage)>> {
    use anyhow::Context;
    let profiles = maven_children(project, "profiles").flat_map(|profiles| maven_children(profiles, "profile"));
    let mut packages = Vec::new();
    for container in std::iter::once(project).chain(profiles) {
        let text = |element, tag| maven_children(element, tag).next().and_then(|node| node.text())
            .map(str::trim).filter(|text| !text.is_empty());
        let profile = container.has_tag_name("profile").then(|| text(container, "id").unwrap_or("(unnamed)"));
        let sections = std::iter::once((container, false))
            .chain(maven_children(container, "dependencyManagement").map(|section| (section, true)));
        for (section, managed) in sections {
            for dependency in maven_children(section, "dependencies").flat_map(|entries| maven_children(entries, "dependency")) {
                let group = text(dependency, "groupId").context("Maven dependency has no groupId")?;
                let artifact = text(dependency, "artifactId").context("Maven dependency has no artifactId")?;
                let mut conditions = Vec::new();
                if let Some(profile) = profile { conditions.push(format!("Profile {profile}")); }
                if managed { conditions.push("Dependency management".into()); }
                if let Some(scope) = text(dependency, "scope") { conditions.push(format!("Scope {scope}")); }
                if let Some(kind) = text(dependency, "type") { conditions.push(format!("Type {kind}")); }
                if let Some(classifier) = text(dependency, "classifier") {
                    conditions.push(format!("Classifier {classifier}"));
                }
                if text(dependency, "optional") == Some("true") { conditions.push("Optional".into()); }
                packages.push((dependency, ProjectPackage {
                    name: format!("{group}:{artifact}"),
                    requirement: text(dependency, "version").map(str::to_owned),
                    conditions,
                }));
            }
        }
    }
    Ok(packages)
}

fn maven_package_command(
    root: &Path, manifest: &Path, source: &str, goals: &[&str],
) -> anyhow::Result<Option<ManifestCommand>> {
    let mut command = maven_invocation(root, manifest, source)?;
    command.argv.extend(goals.iter().map(|goal| (*goal).to_owned()));
    Ok(Some(command))
}

#[cfg(test)]
#[test]
fn maven_packages_keep_authored_scopes_and_launch_read_only_reports() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let manifest = Path::new("pom.xml");
    let source = r#"<project xmlns="http://maven.apache.org/POM/4.0.0">
        <dependencies><dependency><groupId>example</groupId><artifactId>runtime</artifactId>
            <version>${runtime.version}</version><optional>true</optional></dependency></dependencies>
        <dependencyManagement><dependencies><dependency><groupId>example</groupId><artifactId>bom</artifactId>
            <version>2</version><type>pom</type><scope>import</scope></dependency></dependencies></dependencyManagement>
        <profiles><profile><id>ci</id><dependencies><dependency><groupId>example</groupId><artifactId>tests</artifactId>
            <scope>test</scope><classifier>fixture</classifier></dependency></dependencies></profile></profiles>
        <build><plugins><plugin><dependencies><dependency><groupId>plugin</groupId><artifactId>ignored</artifactId>
            </dependency></dependencies></plugin></plugins></build>
    </project>"#;
    std::fs::write(root.join(manifest), source).unwrap();
    let reading = project_packages(&root, manifest).unwrap();
    assert_eq!(reading.packages.len(), 3);
    assert_eq!(reading.packages[0].name, "example:runtime");
    assert_eq!(reading.packages[0].requirement.as_deref(), Some("${runtime.version}"));
    assert_eq!(reading.packages[0].conditions, ["Optional"]);
    assert_eq!(reading.packages[1].conditions, ["Dependency management", "Scope import", "Type pom"]);
    assert_eq!(reading.packages[2].conditions, ["Profile ci", "Scope test", "Classifier fixture"]);
    assert_eq!(reading.packages[2].requirement, None);
    let restore = project_package_restore(&root, manifest, &reading.manifest_hash).unwrap();
    assert_eq!(restore.cwd, root);
    assert_eq!(&restore.argv[3..], ["--file", root.join(manifest).to_str().unwrap(),
        "org.apache.maven.plugins:maven-dependency-plugin:resolve", "org.apache.maven.plugins:maven-dependency-plugin:tree"]);
    let check = project_package_check_updates(&root, manifest, &reading.manifest_hash).unwrap();
    assert_eq!(check.argv.last().unwrap(), "org.codehaus.mojo:versions-maven-plugin:display-dependency-updates");
    assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
}
</storycode:copy>

### Review available Maven versions inline

The inline check asks the Versions Maven Plugin for one POM, with recursion
disabled. The terminal action still covers the selected reactor. Limit the
inline report to dependencies and dependency management, and retain their
section labels. Match the plugin run and successful completion before
accepting rows so a failed or truncated log cannot look like a clean report.

<storycode:copy id="maven-package-update-report">
fn maven_update_report_command(root: &Path, manifest: &Path, source: &str)
    -> anyhow::Result<Option<ManifestCommand>>
{
    maven_package_command(root, manifest, source, &[
        "--non-recursive", "--no-transfer-progress",
        "-DprocessPluginDependencies=false", "-DprocessPluginDependenciesInPluginManagement=false",
        "-DprocessDependencyManagementTransitive=false", "-Dversions.logOutput=true",
        "-Dversions.outputLineWidth=256", "-Dversions.showNewestPerSegment=false", "-Dverbose=false",
        "org.codehaus.mojo:versions-maven-plugin:2.26.0:display-dependency-updates",
    ])
}

fn read_maven_updates(_: &Path, _: &Path, bytes: &[u8]) -> anyhow::Result<Vec<PackageUpdate>> {
    use anyhow::{Context, ensure};
    static ANSI: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"\x1b\[[0-?]*[ -/]*[@-~]").unwrap()
    });
    let output = std::str::from_utf8(bytes)?;
    let clean = ANSI.replace_all(output, "");
    let mut seen_goal = false;
    let mut complete = false;
    let mut scope = None;
    let mut wrapped = None;
    let mut updates = Vec::new();
    for line in clean.lines().filter_map(|row| row.strip_prefix("[INFO]").map(str::trim)) {
        if line.starts_with("---") && line.contains(":display-dependency-updates (default-cli) @ ") {
            ensure!(!seen_goal, "Maven reported dependency updates for more than one project");
            seen_goal = true;
            continue;
        }
        if !seen_goal { continue; }
        if line == "BUILD SUCCESS" {
            complete = true;
            break;
        }
        if let Some(section) = line.strip_prefix("The following dependencies in ")
            .and_then(|line| line.strip_suffix(" have newer versions:"))
        {
            ensure!(wrapped.is_none(), "Incomplete Maven dependency update row");
            scope = match section {
                "Dependencies" => Some("Dependencies"),
                "Dependency Management" => Some("Dependency management"),
                _ => None,
            };
            continue;
        }
        if line.is_empty() {
            ensure!(wrapped.is_none(), "Incomplete Maven dependency update row");
            scope = None;
            continue;
        }
        let Some(target) = scope else { continue };
        let (name, versions) = if let Some(name) = wrapped.take() {
            (name, line)
        } else {
            let (name, rest) = line.split_once(char::is_whitespace).context("Invalid Maven dependency update row")?;
            ensure!(maven_package_coordinate(name).is_some(), "Invalid Maven package identity");
            let rest = rest.trim_start();
            if rest == "..." {
                wrapped = Some(name);
                continue;
            }
            (name, rest.trim_start_matches('.').trim_start())
        };
        let (current, latest) = versions.split_once(" -> ").context("Missing Maven dependency version comparison")?;
        let valid_version = |version: &str| !version.is_empty() && version.len() <= 512 &&
            !version.chars().any(char::is_control);
        ensure!(valid_version(current) && valid_version(latest), "Invalid Maven version comparison");
        updates.push(PackageUpdate {
            name: name.into(), resolved: current.into(), latest: latest.into(), target: target.into(),
            case_sensitive_name: true, transitive: false, review_name: None, review_manifest: None,
        });
        ensure!(updates.len() <= 10_000, "Too many Maven package updates");
    }
    ensure!(complete && wrapped.is_none(), "Maven did not return a complete dependency update report");
    Ok(updates)
}

#[cfg(test)]
#[test]
fn maven_inline_updates_keep_scopes_and_reject_incomplete_reports() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let manifest = Path::new("pom.xml");
    std::fs::write(root.join(manifest), "<project><artifactId>app</artifactId></project>").unwrap();
    let reading = project_packages(&root, manifest).unwrap();
    let (plan, provider) = project_package_update_report(&root, manifest, &reading.manifest_hash).unwrap();
    assert!(plan.argv.iter().any(|arg| arg == "--non-recursive"));
    assert_eq!(plan.cwd, root);
    let report = br#"[INFO] --- versions:2.26.0:display-dependency-updates (default-cli) @ app ---
[INFO] The following dependencies in Dependencies have newer versions:
[INFO]   example:direct ............................. 1.0.Final -> 1.1.Final
[INFO]
[INFO] The following dependencies in Dependency Management have newer versions:
[INFO]   example:bom ...
[INFO]                                                     2.0 -> 3.0
[INFO]
[INFO] BUILD SUCCESS
"#;
    let rows = (provider.parse)(manifest, &root, report).unwrap();
    assert_eq!((&*rows[0].name, &*rows[0].resolved, &*rows[0].latest), ("example:direct", "1.0.Final", "1.1.Final"));
    assert_eq!((&*rows[1].target, &*rows[1].latest), ("Dependency management", "3.0"));
    assert!((provider.parse)(manifest, &root, b"[INFO] BUILD SUCCESS\n").is_err());
    assert!((provider.parse)(manifest, &root, &report[..report.len()-20]).is_err());
}
</storycode:copy>

### Draft a Maven dependency edit

Review a newer version only when the report identifies one matching literal
requirement in the same section. Preserve references to properties and let
Maven continue to supply inherited versions. Direct additions and removals
use the same XML body insertion and removal logic as reactor module edits.
A version replacement changes only the text of its element.

<storycode:copy id="maven-package-draft-review">
fn maven_editable_declaration(package: &ProjectPackage) -> bool {
    package.conditions.iter().all(|scope| !scope.starts_with("Profile ") && !scope.starts_with("Classifier "))
}

fn maven_package_coordinate(name: &str) -> Option<(&str, &str)> {
    let (group, artifact) = name.split_once(':')?;
    let valid = |part: &str| !part.is_empty() && part.len() <= 255 &&
        part.bytes().all(|byte| byte.is_ascii_alphanumeric() || b"_.-".contains(&byte));
    (valid(group) && valid(artifact)).then_some((group, artifact))
}

fn maven_literal_version(value: &str) -> bool {
    !value.is_empty() && value.len() <= 255 && value.bytes().all(|byte|
        byte.is_ascii_alphanumeric() || b"_.-+".contains(&byte))
}

fn maven_update_can_review(update: &PackageUpdate, declaration: &ProjectPackage) -> bool {
    let managed = declaration.conditions.iter().any(|condition| condition == "Dependency management");
    maven_editable_declaration(declaration) && declaration.requirement.as_deref() == Some(update.resolved.as_str())
        && maven_literal_version(&update.resolved) && maven_literal_version(&update.latest)
        && update.target == if managed { "Dependency management" } else { "Dependencies" }
}

fn edit_maven_requirement(_: &Path, _: &Path, source: &str, change: &PackageEdit) -> anyhow::Result<String> {
    use anyhow::{Context, ensure};
    let (name, update) = match change {
        PackageEdit::Set { name, version } => (name.as_str(), Some(version.as_str())),
        PackageEdit::Remove { name } => (name.as_str(), None),
    };
    let (group, artifact) = maven_package_coordinate(name).context("Enter a literal Maven package as groupId:artifactId")?;
    ensure!(update.is_none_or(maven_literal_version), "Enter a literal Maven version");

    let text = source.trim_start_matches('\u{feff}');
    let document = maven_document(text)?;
    let project = document.root_element();
    let mut matches = maven_package_declarations(project)?.into_iter().filter(|(_, package)| package.name == name);
    let selected = matches.next();
    ensure!(matches.next().is_none(), "The POM declares this dependency more than once");
    let after = if let Some((node, package)) = selected {
        ensure!(maven_editable_declaration(&package), "Review profile and classified dependencies in the POM");
        let mut after = text.to_owned();
        if let Some(update) = update {
            let version = package.requirement.as_deref().filter(|value| maven_literal_version(value))
                .context("Review property-managed, inherited or ranged versions in the POM")?;
            let mut elements = maven_children(node, "version");
            let element = elements.next().context("The Maven dependency has no literal version element")?;
            ensure!(elements.next().is_none(), "The Maven dependency has multiple versions");
            let range = element.range();
            let tag = &text[range.clone()];
            let start = tag.find('>').context("The version element has no opening tag")? + 1;
            let end = tag.rfind("</").filter(|end| *end >= start).context("The version element has no closing tag")?;
            let value = &tag[start..end];
            ensure!(value.trim() == version, "Review the nonliteral version element in the POM");
            let start = range.start + start + value.len() - value.trim_start().len();
            after.replace_range(start..start + version.len(), update);
        } else {
            ensure!(!node.descendants().any(|child| child.is_comment()), "Review this commented dependency in the POM");
            after.replace_range(whole_source_line(text, node.range()), "");
        }
        after
    } else {
        let update = update.context("This POM does not declare the selected dependency")?;
        let mut groups = maven_children(project, "dependencies");
        let dependencies = groups.next();
        ensure!(groups.next().is_none(), "The POM has multiple dependency sections");
        maven_insert_child(text, dependencies.unwrap_or(project), |prefix, newline| {
            let pad = if dependencies.is_some() { "  " } else { "    " };
            let entry = format!("{pad}<{prefix}dependency>{newline}{pad}  <{prefix}groupId>{group}</{prefix}groupId>{newline}{pad}  <{prefix}artifactId>{artifact}</{prefix}artifactId>{newline}{pad}  <{prefix}version>{update}</{prefix}version>{newline}{pad}</{prefix}dependency>");
            if dependencies.is_some() { entry }
            else { format!("  <{prefix}dependencies>{newline}{entry}{newline}  </{prefix}dependencies>") }
        })?
    };
    let checked = maven_package_requirements(&after)?;
    let mut matches = checked.iter().filter(|package| package.name == name);
    let correct = match (matches.next(), update) {
        (Some(package), Some(version)) => package.requirement.as_deref() == Some(version) && matches.next().is_none(),
        (None, None) => true,
        _ => false,
    };
    ensure!(correct, "The proposed dependency change did not select its intended POM entry");
    Ok(format!("{}{after}", &source[..source.len() - text.len()]))
}

#[cfg(test)]
#[test]
fn maven_package_review_keeps_literal_xml_and_refuses_shared_versions() {
    let root = Path::new(".");
    let manifest = Path::new("pom.xml");
    let pom = "\u{feff}<m:project xmlns:m=\"http://maven.apache.org/POM/4.0.0\">\r\n  <m:dependencies>\r\n    <m:dependency><m:groupId>example</m:groupId><m:artifactId>app</m:artifactId><m:version> 1.0 </m:version></m:dependency>\r\n    <!-- keep -->\r\n  </m:dependencies>\r\n</m:project>\r\n";
    let set = |name: &str, version: &str| PackageEdit::Set { name: name.into(), version: version.into() };
    let review = |source: &str, change: &PackageEdit| edit_maven_requirement(root, manifest, source, change);
    assert_eq!(review(pom, &set("example:app", "2.0.Final")).unwrap(), pom.replace(" 1.0 ", " 2.0.Final "));
    assert!(review(&pom.replace(" 1.0 ", " ${shared.version} "), &set("example:app", "2.0")).is_err());
    let added = review(pom, &set("example:added", "3.0")).unwrap();
    assert!(added.contains("<m:artifactId>added</m:artifactId>"));
    assert_eq!(review(&added, &PackageEdit::Remove { name: "example:added".into() }).unwrap(), pom);
    assert!(review(pom, &PackageEdit::Remove { name: "example:app".into() }).unwrap().contains("<!-- keep -->"));
}
</storycode:copy>

### Inspect and edit Gradle's saved catalog

Read the catalog's version, library, plugin and bundle declarations without
launching Gradle. Version references identify all library and plugin aliases
that use a shared entry. The draft editor accepts the explicit versions
entry as its target so editing one consumer cannot silently change others.
Library and plugin aliases with their own literal version can update that
value in place. A shared reference or rich constraint requires a different
edit because replacing it would discard the catalog owner's intent.

<storycode:copy id="gradle-catalog-packages">
fn gradle_catalog_entries<'a>(
    catalog: &'a toml::Value, section: &str,
) -> impl Iterator<Item = (&'a String, &'a toml::Value)> + use<'a> {
    catalog.get(section).and_then(toml::Value::as_table).into_iter().flatten()
}

fn gradle_catalog_alias(name: &str) -> String {
    name.replace(['_', '-'], ".")
}

fn gradle_catalog_references(catalog: &toml::Value) -> std::collections::BTreeMap<String, Vec<String>> {
    let mut references = std::collections::BTreeMap::<_, Vec<_>>::new();
    for section in ["libraries", "plugins"] {
        for (name, declaration) in gradle_catalog_entries(catalog, section) {
            if let Some(reference) = declaration.get("version").and_then(|entry| entry.get("ref"))
                .and_then(toml::Value::as_str)
            {
                references.entry(gradle_catalog_alias(reference)).or_default().push(format!("{section}.{name}"));
            }
        }
    }
    references
}

fn gradle_catalog_constraint(value: &toml::Value, conditions: &mut Vec<String>) -> Option<String> {
    if let Some(version) = value.as_str() { return Some(version.into()); }
    for (key, label) in [("strictly", "Strictly"), ("require", "Requires"), ("prefer", "Prefers")] {
        if let Some(version) = value.get(key).and_then(toml::Value::as_str) {
            conditions.push(format!("{label} {version}"));
        }
    }
    if let Some(rejected) = value.get("reject").and_then(toml::Value::as_array) {
        conditions.extend(rejected.iter().filter_map(toml::Value::as_str).map(|version| format!("Rejects {version}")));
    }
    if value.get("rejectAll").and_then(toml::Value::as_bool) == Some(true) {
        conditions.push("Rejects all versions".into());
    }
    None
}

fn gradle_catalog_packages(source: &str) -> anyhow::Result<Vec<ProjectPackage>> {
    let catalog: toml::Value = toml::from_str(source.trim_start_matches('\u{feff}'))?;
    let references = gradle_catalog_references(&catalog);
    let mut versions = std::collections::BTreeMap::new();
    let mut packages = Vec::new();
    for (name, version) in gradle_catalog_entries(&catalog, "versions") {
        let normalized = gradle_catalog_alias(name);
        anyhow::ensure!(versions.insert(normalized.clone(), version).is_none(), "Ambiguous Gradle version catalog alias");
        let mut conditions = references.get(&normalized).into_iter().flatten()
            .map(|consumer| format!("Used by {consumer}")).collect();
        let requirement = gradle_catalog_constraint(version, &mut conditions);
        packages.push(ProjectPackage { name: format!("versions.{name}"), requirement, conditions });
    }
    for section in ["libraries", "plugins"] {
        for (name, entry) in gradle_catalog_entries(&catalog, section) {
            let mut conditions = Vec::new();
            let requirement = if let Some(coordinate) = entry.as_str() {
                let mut parts = coordinate.splitn(3, ':');
                if let (Some(group), Some(artifact), Some(version)) = (parts.next(), parts.next(), parts.next()) {
                    conditions.push(format!("{group}:{artifact}"));
                    Some(version.into())
                } else {
                    conditions.push(coordinate.into());
                    None
                }
            } else {
                let field = |key| entry.get(key).and_then(toml::Value::as_str);
                if let Some(module) = field("module").or_else(|| field("id")) {
                    conditions.push(module.to_owned());
                } else if let (Some(group), Some(artifact)) = (field("group"), field("name")) {
                    conditions.push(format!("{group}:{artifact}"));
                }
                entry.get("version").and_then(|version| {
                    if let Some(reference) = version.get("ref").and_then(toml::Value::as_str) {
                        conditions.push(format!("Uses versions.{reference}"));
                        versions.get(&gradle_catalog_alias(reference))
                            .and_then(|version| gradle_catalog_constraint(version, &mut conditions))
                    } else {
                        gradle_catalog_constraint(version, &mut conditions)
                    }
                })
            };
            packages.push(ProjectPackage { name: format!("{section}.{name}"), requirement, conditions });
        }
    }
    for (name, members) in gradle_catalog_entries(&catalog, "bundles") {
        let conditions = members.as_array().into_iter().flatten().filter_map(toml::Value::as_str)
            .map(|member| format!("libraries.{member}")).collect();
        packages.push(ProjectPackage { name: format!("bundles.{name}"), requirement: None, conditions });
    }
    Ok(packages)
}

</storycode:copy>

To retarget an alias that already uses a shared version, replace only the
`ref` value. The package identity, other consumers and both shared
declarations stay intact. To adopt a shared version, change the local
literal into a reference table or expand a shorthand library coordinate
into a module and reference. A literal version request on a linked alias
still directs the user to the shared declaration. Rich constraints are
edited directly in TOML.

<storycode:copy id="gradle-catalog-alias-version">
fn gradle_catalog_literal_edit(
    text: &str, span: std::ops::Range<usize>, value: &str,
) -> anyhow::Result<(std::ops::Range<usize>, String)> {
    let replacement = if text[span.clone()].starts_with('\'') && !value.contains('\'') {
        format!("'{value}'")
    } else {
        serde_json::to_string(value)?
    };
    Ok((span, replacement))
}

fn gradle_catalog_alias_version_edit(
    document: &toml_edit::Document<&str>, section: &str, alias: &str, version: &str,
    shared_alias: Option<&str>,
) -> anyhow::Result<(std::ops::Range<usize>, String)> {
    use anyhow::{Context, ensure};
    let entry = document.get(section).and_then(toml_edit::Item::as_table_like)
        .and_then(|table| table.get(alias)).context("This catalog does not declare that alias")?;
    let local_version = entry.as_table_like().and_then(|table| table.get("version"));
    let reference = local_version.and_then(toml_edit::Item::as_table_like)
        .and_then(|table| table.get("ref"));
    let span = |item: &toml_edit::Item| item.span().context("The Gradle version has no source position");
    let (item, replacement) = if let (Some(shared_alias), Some(item)) = (shared_alias, reference) {
        let current = item.as_str().context("This alias has no literal shared version reference")?;
        ensure!(gradle_catalog_alias(current) != gradle_catalog_alias(shared_alias),
            "This alias already uses that shared version");
        (item, shared_alias.to_owned())
    } else if section == "libraries" && let Some(coordinate) = entry.as_str() {
        let mut parts = coordinate.split(':');
        let group = parts.next().unwrap_or_default();
        let artifact = parts.next().unwrap_or_default();
        let current = parts.next().unwrap_or_default();
        ensure!(!group.is_empty() && !artifact.is_empty() && !current.is_empty()
            && parts.next().is_none() && !current.contains("!!") && !version.contains(':'),
            "Edit this library coordinate directly in the catalog");
        let module = format!("{group}:{artifact}");
        if shared_alias.is_some() {
            let replacement = gradle_new_alias_value(section, &module, version, shared_alias)?;
            return Ok((span(entry)?, replacement));
        }
        (entry, format!("{module}:{version}"))
    } else {
        let item = local_version.context("This alias has no local version to update")?;
        if let Some(reference) = reference.and_then(toml_edit::Item::as_str) {
            anyhow::bail!("Review the shared version using versions.{reference}");
        }
        ensure!(item.as_str().is_some_and(|current| !current.contains("!!")),
            "Edit this rich version constraint directly in the catalog");
        if let Some(shared_alias) = shared_alias {
            let alias = serde_json::to_string(shared_alias)?;
            return Ok((span(item)?, format!("{{ ref = {alias} }}")));
        }
        (item, version.to_owned())
    };
    gradle_catalog_literal_edit(document.raw(), span(item)?, &replacement)
}

</storycode:copy>

A removed library can leave a bundle pointing at a missing alias, just as a
removed shared version can leave its consumers without a version. Compare
aliases using Gradle's normal form before proposing a removal. Parse the
result and compare it with the original catalog minus the selected row to
check that the span edit did not change another declaration.

<storycode:copy id="gradle-catalog-removal">
fn remove_gradle_catalog_entry(
    text: &str, document: &toml_edit::Document<&str>, section: &str, alias: &str,
) -> anyhow::Result<String> {
    use anyhow::{Context, ensure};
    let mut expected: toml::Value = toml::from_str(text)?;
    let normalized = gradle_catalog_alias(alias);
    if section == "versions" {
        if let Some(consumers) = gradle_catalog_references(&expected).get(&normalized) {
            anyhow::bail!("Remove these shared version references first: {}", consumers.join(", "));
        }
    }
    if section == "libraries" {
        let consumers: Vec<_> = gradle_catalog_entries(&expected, "bundles")
            .filter(|(_, members)| members.as_array().into_iter().flatten()
                .filter_map(toml::Value::as_str)
                .any(|member| gradle_catalog_alias(member) == normalized))
            .map(|(bundle, _)| format!("bundles.{bundle}"))
            .collect();
        ensure!(consumers.is_empty(), "Remove this library from {} first", consumers.join(", "));
    }
    let (key, item) = document.get(section).and_then(toml_edit::Item::as_table)
        .and_then(|table| table.get_key_value(alias))
        .context("Choose an entry declared directly in its catalog table")?;
    ensure!(item.as_value().is_some(), "Remove this declaration directly in the catalog");
    let start = key.span().context("The Gradle catalog key has no source position")?.start;
    let end = item.span().context("The Gradle catalog entry has no source position")?.end;
    let mut revised = text.to_owned();
    revised.replace_range(whole_source_line(text, start..end), "");
    expected.get_mut(section).and_then(toml::Value::as_table_mut)
        .and_then(|table| table.remove(alias))
        .context("The catalog no longer declares that alias")?;
    ensure!(toml::from_str::<toml::Value>(&revised)? == expected,
        "Removing this entry would change other catalog declarations");
    Ok(revised)
}

</storycode:copy>

A new library or plugin alias needs both its catalog name and its package
identity. The optional coordinate on the package ID is accepted only for
creation, so a version update can never retarget an existing alias. Insert
one declaration at the start of its section, preserving the rest of the source.
When the version field names an existing shared version, resolve its normalized
alias and write the catalog's spelling into `version.ref`. This keeps aliases
linked to future updates of the shared entry and refuses a missing target.

<storycode:copy id="gradle-catalog-upserts">
fn insert_gradle_catalog_entry(
    text: &str, table: Option<&toml_edit::Item>, section: &str, alias: &str, value: &str,
) -> anyhow::Result<(std::ops::Range<usize>, String)> {
    use anyhow::{Context, ensure};
    let normalized = gradle_catalog_alias(alias);
    ensure!(alias.len() >= 2 && alias.as_bytes()[0].is_ascii_lowercase()
        && normalized.split('.').all(|part| !part.is_empty()), "Enter a valid Gradle catalog alias");
    let alias_parts = normalized.split('.');
    ensure!(!alias_parts.clone().any(|part| matches!(part, "class" | "extensions" | "convention"))
        && (section != "libraries" || !matches!(alias_parts.clone().next(), Some("versions" | "bundles" | "plugins"))),
        "Choose an alias that Gradle does not reserve");
    let newline = if text.contains("\r\n") { "\r\n" } else { "\n" };
    let key = serde_json::to_string(alias)?;
    let line = format!("{key} = {value}{newline}");
    let Some(table) = table else {
        let gap = if text.is_empty() || text.ends_with('\n') { "" } else { newline };
        let separator = if text.is_empty() { "" } else { newline };
        return Ok((text.len()..text.len(), format!("{gap}{separator}[{section}]{newline}{line}")));
    };
    let table = table.as_table().context("Add the alias directly to its catalog table")?;
    ensure!(!table.iter().any(|(key, _)| gradle_catalog_alias(key) == normalized),
        "This catalog already declares an equivalent alias");
    let start = table.span().context("The catalog table has no source position")?.start;
    ensure!(text[start..].starts_with(&format!("[{section}]")), "Add the alias directly to its catalog table");
    Ok(match text[start..].find('\n') {
        Some(offset) => (start + offset + 1..start + offset + 1, line),
        None => (text.len()..text.len(), format!("{newline}{line}")),
    })
}

fn gradle_new_alias_value(section: &str, identity: &str, version: &str, shared_alias: Option<&str>) -> anyhow::Result<String> {
    use anyhow::{Context, ensure};
    let valid_part = |part: &str| !part.is_empty()
        && part.bytes().all(|byte| byte.is_ascii_alphanumeric() || b"_.-".contains(&byte));
    let version_field = match shared_alias {
        Some(alias) => format!("version.ref = {}", serde_json::to_string(alias)?),
        None => format!("version = {}", serde_json::to_string(version)?),
    };
    if section == "libraries" {
        let (group, artifact) = identity.split_once(':').context("Enter a library identity as group:artifact")?;
        ensure!(valid_part(group) && valid_part(artifact), "Enter a library identity as group:artifact");
        let module = serde_json::to_string(identity)?;
        Ok(format!("{{ module = {module}, {version_field} }}"))
    } else {
        ensure!(valid_part(identity) && identity.split('.').all(|part| !part.is_empty()),
            "Enter a Gradle plugin ID");
        let id = serde_json::to_string(identity)?;
        Ok(format!("{{ id = {id}, {version_field} }}"))
    }
}

fn edit_gradle_catalog_version(_: &Path, _: &Path, source: &str, change: &PackageEdit) -> anyhow::Result<String> {
    use anyhow::{Context, ensure};
    let (name, version) = match change {
        PackageEdit::Set { name, version } => (name, Some(version.as_str())),
        PackageEdit::Remove { name } => (name, None),
    };
    let (target, identity) = name.split_once('=').map_or((name.as_str(), None), |(target, identity)| (target, Some(identity)));
    let (section, alias) = target.split_once('.')
        .filter(|(section, _)| matches!(*section, "versions" | "libraries" | "plugins" | "bundles"))
        .context("Choose a catalog row using its section and alias")?;
    ensure!(!alias.is_empty() && alias.len() <= 255 && alias.bytes().all(|byte|
        byte.is_ascii_alphanumeric() || b"_.-".contains(&byte)), "Enter a literal Gradle version alias");
    ensure!(version.is_none_or(|value| !value.trim().is_empty() && value.len() <= 512 && !value.contains("!!")
        && !value.chars().any(char::is_control)), "Enter a literal Gradle version");
    let text = source.trim_start_matches('\u{feff}');
    let document = toml_edit::Document::parse(text)?;
    let prefix = &source[..source.len() - text.len()];
    let Some(version) = version else {
        ensure!(identity.is_none(), "Remove the existing alias by its section and name");
        let revised = remove_gradle_catalog_entry(text, &document, section, alias)?;
        return Ok(format!("{prefix}{revised}"));
    };
    ensure!(section != "bundles", "A bundle does not declare a version");
    let table = document.get(section);
    let entry = table.and_then(toml_edit::Item::as_table_like).and_then(|table| table.get_key_value(alias));
    let shared_alias = if matches!(section, "libraries" | "plugins") && let Some(reference) = version.strip_prefix("@versions.") {
        let normalized = gradle_catalog_alias(reference);
        let versions = document.get("versions").and_then(toml_edit::Item::as_table_like)
            .context("This catalog does not declare shared versions")?;
        let alias = versions.iter().map(|(alias, _)| alias)
            .find(|alias| gradle_catalog_alias(alias) == normalized)
            .with_context(|| format!("This catalog does not declare versions.{reference}"))?;
        Some(alias)
    } else {
        None
    };
    let (range, replacement) = if let Some(identity) = identity {
        ensure!(matches!(section, "libraries" | "plugins"), "A package identity belongs to a library or plugin alias");
        let value = gradle_new_alias_value(section, identity, version, shared_alias)?;
        insert_gradle_catalog_entry(text, table, section, alias, &value)?
    } else if section != "versions" {
        ensure!(entry.is_some(),
            "For a new alias, enter libraries.alias=group:artifact or plugins.alias=plugin.id as the package ID");
        gradle_catalog_alias_version_edit(&document, section, alias, version, shared_alias)?
    } else if let Some((_, item)) = entry {
        ensure!(item.as_str().is_some_and(|current| !current.contains("!!")), "Edit this rich version constraint in the catalog");
        let span = item.span().context("The Gradle version has no source position")?;
        gradle_catalog_literal_edit(text, span, version)?
    } else {
        insert_gradle_catalog_entry(text, table, section, alias, &serde_json::to_string(version)?)?
    };
    let mut revised = text.to_owned();
    revised.replace_range(range, &replacement);
    let rows = gradle_catalog_packages(&revised)?;
    let changed = rows.iter().find(|row| row.name == target);
    let matches_version = changed.is_some_and(|row| match shared_alias {
        Some(alias) => row.conditions.contains(&format!("Uses versions.{alias}")),
        None => row.requirement.as_deref() == Some(version),
    });
    ensure!(matches_version, "The catalog edit did not apply the selected version");
    Ok(format!("{}{revised}", &source[..source.len() - text.len()]))
}

#[cfg(test)]
#[test]
fn gradle_catalog_reads_refs_and_guards_shared_version_edits() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let manifest = Path::new("libs.versions.toml");
    let source = "[versions]\r\ncore-version = '1.0' # keep\r\nrich = { strictly = '[2,3[', prefer = '2.1' }\r\n[libraries]\r\ncore = { module = 'example:core', version.ref = 'core_version' }\r\n[plugins]\r\ntool = { id = 'example.tool', version.ref = 'core-version' }\r\n[bundles]\r\nmain = ['core']\r\n";
    std::fs::write(root.join(manifest), source).unwrap();
    let reading = project_packages(&root, manifest).unwrap();
    let row = |name| reading.packages.iter().find(|package| package.name == name).unwrap();
    assert_eq!(row("libraries.core").requirement.as_deref(), Some("1.0"));
    assert_eq!(row("versions.core-version").conditions, ["Used by libraries.core", "Used by plugins.tool"]);
    assert_eq!(row("versions.rich").conditions, ["Strictly [2,3[", "Prefers 2.1"]);
    assert_eq!(row("bundles.main").conditions, ["libraries.core"]);
    let edit = |change: &PackageEdit| project_package_edit(&root, manifest, &reading.manifest_hash, change);
    let (_, updated) = edit(&PackageEdit::Set { name: "versions.core-version".into(), version: "2.0".into() }).unwrap();
    assert_eq!(updated, source.replace("'1.0'", "'2.0'"));
    let retarget = |name: &str, version: &str| edit(&PackageEdit::Set { name: name.into(), version: version.into() });
    assert_eq!(retarget("libraries.core", "@versions.rich").unwrap().1,
        source.replace("version.ref = 'core_version'", "version.ref = 'rich'"));
    assert_eq!(retarget("plugins.tool", "@versions.rich").unwrap().1,
        source.replace("version.ref = 'core-version'", "version.ref = 'rich'"));
    assert!(retarget("libraries.core", "@versions.core-version").is_err());
    assert!(retarget("plugins.tool", "@versions.missing").is_err());
    assert!(edit(&PackageEdit::Remove { name: "versions.core-version".into() }).is_err());
    assert!(edit(&PackageEdit::Set { name: "versions.rich".into(), version: "3.0".into() }).is_err());
    let (_, added) = edit(&PackageEdit::Set { name: "versions.new".into(), version: "3.0".into() }).unwrap();
    let removed = edit_gradle_catalog_version(&root, manifest, &added, &PackageEdit::Remove { name: "versions.new".into() }).unwrap();
    assert_eq!(removed, source);
    assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
}

#[cfg(test)]
#[test]
fn gradle_catalog_reviews_a_local_version_without_replacing_the_alias() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let manifest = Path::new("libs.versions.toml");
    let source = "[versions]\nshared = '1.2'\n[libraries]\ncore = 'example:core:2.0' # keep\nlinked = { module = 'example:linked', version.ref = 'shared' }\n[plugins]\ntool = { id = 'example.tool', version = '3.0' }\nrich = { id = 'example.rich', version = { strictly = '4.0' } }\n";
    std::fs::write(root.join(manifest), source).unwrap();
    let reading = project_packages(&root, manifest).unwrap();
    let edit = |name: &str| project_package_edit(&root, manifest, &reading.manifest_hash,
        &PackageEdit::Set { name: name.into(), version: "5.0".into() });
    assert_eq!(edit("libraries.core").unwrap().1, source.replace("example:core:2.0", "example:core:5.0"));
    assert_eq!(edit("plugins.tool").unwrap().1, source.replace("'3.0'", "'5.0'"));
    assert!(edit("libraries.linked").unwrap_err().to_string().contains("versions.shared"));
    assert!(edit("plugins.rich").is_err());
    assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
}

#[cfg(test)]
#[test]
fn gradle_catalog_removal_protects_bundle_members_and_preserves_other_rows() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let manifest = Path::new("libs.versions.toml");
    let source = "[libraries]\r\ncore-api = 'example:core:1.0'\r\nextra = 'example:extra:2.0' # keep adjacent\r\n[plugins]\r\ntool = { id = 'example.tool', version = '3.0' }\r\n[bundles]\r\nmain = ['core_api']\r\n";
    std::fs::write(root.join(manifest), source).unwrap();
    let reading = project_packages(&root, manifest).unwrap();
    let remove = |name: &str| project_package_edit(&root, manifest, &reading.manifest_hash,
        &PackageEdit::Remove { name: name.into() });
    assert!(remove("libraries.core-api").unwrap_err().to_string().contains("bundles.main"));
    assert_eq!(remove("plugins.tool").unwrap().1,
        source.replace("tool = { id = 'example.tool', version = '3.0' }\r\n", ""));
    let (_, without_bundle) = remove("bundles.main").unwrap();
    let without_library = edit_gradle_catalog_version(&root, manifest, &without_bundle,
        &PackageEdit::Remove { name: "libraries.core-api".into() }).unwrap();
    assert_eq!(without_library, source.replace("main = ['core_api']\r\n", "")
        .replace("core-api = 'example:core:1.0'\r\n", ""));
    assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
}

#[cfg(test)]
#[test]
fn gradle_catalog_reviews_new_aliases_with_explicit_package_identities() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let manifest = Path::new("libs.versions.toml");
    let source = "[libraries] # keep\r\ncore-api = 'example:core:1.0'\r\n";
    std::fs::write(root.join(manifest), source).unwrap();
    let reading = project_packages(&root, manifest).unwrap();
    let add = |name: &str| project_package_edit(&root, manifest, &reading.manifest_hash,
        &PackageEdit::Set { name: name.into(), version: "2.0".into() });
    assert_eq!(add("libraries.extra=example:extra").unwrap().1,
        source.replace("[libraries] # keep\r\n", "[libraries] # keep\r\n\"extra\" = { module = \"example:extra\", version = \"2.0\" }\r\n"));
    assert_eq!(add("plugins.tool=example.tool").unwrap().1,
        format!("{source}\r\n[plugins]\r\n\"tool\" = {{ id = \"example.tool\", version = \"2.0\" }}\r\n"));
    assert!(add("libraries.core_api=example:other").is_err());
    assert!(add("libraries.versions-extra=example:extra").is_err());
    assert!(add("libraries.extra=example:extra:classifier").is_err());
    assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
}

#[cfg(test)]
#[test]
fn gradle_catalog_reviews_new_aliases_that_reference_saved_shared_versions() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let manifest = Path::new("libs.versions.toml");
    let source = "[versions]\ncore-api = '2.0'\nrich = { strictly = '[2,3[', prefer = '2.1' }\n";
    std::fs::write(root.join(manifest), source).unwrap();
    let reading = project_packages(&root, manifest).unwrap();
    let add = |name: &str, version: &str| project_package_edit(&root, manifest, &reading.manifest_hash,
        &PackageEdit::Set { name: name.into(), version: version.into() });
    let (_, library) = add("libraries.extra=example:extra", "@versions.core_api").unwrap();
    assert_eq!(library, format!("{source}\n[libraries]\n\"extra\" = {{ module = \"example:extra\", version.ref = \"core-api\" }}\n"));
    let (_, plugin) = add("plugins.tool=example.tool", "@versions.rich").unwrap();
    let rows = gradle_catalog_packages(&plugin).unwrap();
    let tool = rows.iter().find(|row| row.name == "plugins.tool").unwrap();
    assert_eq!(tool.conditions, ["example.tool", "Uses versions.rich", "Strictly [2,3[", "Prefers 2.1"]);
    assert!(add("libraries.extra=example:extra", "@versions.missing").unwrap_err()
        .to_string().contains("versions.missing"));
    assert!(edit_gradle_catalog_version(&root, manifest, &library,
        &PackageEdit::Remove { name: "versions.core-api".into() }).is_err());
    assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
}

#[cfg(test)]
#[test]
fn gradle_catalog_reviews_conversion_of_local_versions_to_shared_references() {
    let fixture = tempfile::tempdir().unwrap();
    let root = fixture.path().canonicalize().unwrap();
    let manifest = Path::new("libs.versions.toml");
    let source = "[versions]\r\nshared = '2.0'\r\n[libraries]\r\ncore = 'example:core:1.0' # keep\r\n[plugins]\r\ntool = { id = 'example.tool', version = '1.0' } # keep\r\nrich = { id = 'example.rich', version = { strictly = '1.0' } }\r\n";
    std::fs::write(root.join(manifest), source).unwrap();
    let reading = project_packages(&root, manifest).unwrap();
    let link = |name: &str| project_package_edit(&root, manifest, &reading.manifest_hash,
        &PackageEdit::Set { name: name.into(), version: "@versions.shared".into() });
    assert_eq!(link("libraries.core").unwrap().1,
        source.replace("'example:core:1.0'", "{ module = \"example:core\", version.ref = \"shared\" }"));
    assert_eq!(link("plugins.tool").unwrap().1,
        source.replace("version = '1.0'", "version = { ref = \"shared\" }"));
    assert!(link("plugins.rich").is_err());
    assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
}
</storycode:copy>

<storycode:file path="crates/hick-plugins/src/languages/java.rs"><storycode:paste select="#f-ce848aea8da3-PLUGIN"/><storycode:paste select="#maven-package-reading"/><storycode:paste select="#maven-package-update-report"/><storycode:paste select="#maven-package-draft-review"/><storycode:paste select="#gradle-catalog-packages"/><storycode:paste select="#gradle-catalog-alias-version"/><storycode:paste select="#gradle-catalog-removal"/><storycode:paste select="#gradle-catalog-upserts"/></storycode:file>

</storycode:doc>
