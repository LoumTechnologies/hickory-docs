<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/typescript.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-1d2ae9a2e366"></a>
## `crates/hick-plugins/src/languages/typescript.rs`

Related contracts: [Use the adapter’s transport and the current measured language support](../../../../../guarantees/debugging/an-adapter-that-listens-is-connected-to/contract.md).

<a id="f-1d2ae9a2e366-PLUGIN"></a>
### `PLUGIN`

Profile an explicitly declared JavaScript `main` with Node's CPU sampler.
The manifest reader accepts saved JavaScript paths within the package.
Node receives the entry and the user's arguments as separate argv values.

Offer all three Projects actions on TypeScript and JavaScript config files.
The actions share the saved-config and project-reference checks and use the
same installed compiler. Rebuild forces compilation even for up-to-date
projects. Clean asks TypeScript to remove the selected graph's outputs.

A saved `package.json` can offer Test through its declared `scripts.test`.
Run the script through the package manager so it sees the package's local
tools and runner configuration. An npm workspace member needs an explicit
path selector. A root or standalone package uses its own script.

The default Vitest or Jest suite can offer Projects coverage independently.
Check the saved dependency and accept a package without a Test script or
with a plain matching runner command. Custom arguments, chained commands,
and lifecycle hooks can change suite scope or setup, so their Test action
keeps responsibility for execution.

Analyze runs the installed ESLint from the selected package directory.
It can find a hoisted installation in an ancestor within the workspace.
ESLint owns the config and file selection. The temporary formatter emits
one independent record for each finding. A terminal replay that starts
mid-report can still read complete subsequent rows. The positioned output
provides source locations for Problems.

<storycode:copy id="f-1d2ae9a2e366-PLUGIN">
use super::{dap, dap_install, index_install, lsp, lsp_install};
use super::json::{append_jsonc_entry, edit_json_package_requirement, json_object_members, json_object_node, json_object_tree, remove_jsonc_entry};
use crate::*;
fn node_profile_entry(source: &str) -> Option<String> {
    let manifest: serde_json::Value = serde_json::from_str(source).ok()?;
    let main = manifest.get("main")?.as_str()?;
    let entry = main.strip_prefix("./").unwrap_or(main);
    let path = std::path::Path::new(entry);
    (matches!(path.extension()?.to_str()?, "js" | "cjs" | "mjs")
        && !entry.contains(['\\', '\0'])
        && path.components().all(|part| matches!(part, std::path::Component::Normal(_))))
        .then(|| entry.to_owned())
}

pub static PLUGIN: Plugin = Plugin {
    id: "typescript",
    languages: &["typescript", "javascript"],
    interfaces: &[
        Interface::Structure {
            languages: &["typescript", "javascript"],
            language: |language| {
                if language == "javascript" {
                    "javascript"
                } else {
                    "typescript"
                }
            },
            grammar: |language| {
                Some(if language == "javascript" {
                    tree_sitter_javascript::LANGUAGE.into()
                } else {
                    tree_sitter_typescript::LANGUAGE_TYPESCRIPT.into()
                })
            },
        },
        Interface::ProjectEnvironment {
            provider: || Box::new(hick_project_env::providers::node::Node),
        },
        Interface::TestCoverage(CoverageProvider::NodeTestRunner),
        Interface::Project {
            markers: &["package.json", "tsconfig.json"],
        },
        Interface::ProjectProfiling(&[ProjectProfiler {
            manifest: ProfilerManifest::FileName("package.json"),
            label: "Node.js CPU sampling",
            collector: "node-v8",
            argv: &["node", "--cpu-prof", "--cpu-prof-dir={root}/.hick-cache/profiles/{run}",
                "--cpu-prof-name=run.cpuprofile", "--"],
            version_argv: &["node", "--version"],
            export: None,
            format: "chrome-cpu",
            report_name: "run.cpuprofile",
            interrupt_collector_first: false,
            program: ProfilerProgram::SavedEntry(node_profile_entry),
            configurations: &[],
        }]),
        Interface::ProjectMembers {
            edit: Some(ProjectMembershipEditor {
                supports: |_, _| true,
                plan: edit_typescript_references,
            }),
            extensions: &[],
            matches_name: is_typescript_config,
            read: |_, _, source| typescript_references(source),
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |_| false,
                configurations: |_, _, _| Ok(Vec::new()),
                command: Some(|root, path, source, _| typescript_project_command(root, path, source, ProjectBuildOperation::Build)),
                rebuild: Some(|root, path, source, _| typescript_project_command(root, path, source, ProjectBuildOperation::Rebuild)),
                clean: Some(|root, path, source, _| typescript_project_command(root, path, source, ProjectBuildOperation::Clean)),
                additional_commands: &[],
                diagnostics: typescript_build_diagnostics,
                source_extensions: &["ts", "tsx", "mts", "cts", "js", "jsx", "mjs", "cjs"],
            }),
        },
        Interface::ProjectPackages {
            extensions: &[],
            file_names: &["package.json"],
            read: npm_declarations,
            read_restore: |_| Some(npm_locked_packages),
            restore_command: npm_restore_command,
            resolve_command: None,
            check_updates: Some(npm_check_updates),
            update_report: Some(PackageUpdateReportProvider {
                command: npm_update_report_command,
                parse: read_npm_update_report,
                updates_exit_code: Some(1),
                report_on_stderr: false,
                fold_name: None,
                can_review: Some(npm_update_can_review),
                can_review_shared: None,
            }),
            shared_versions: None,
            edit: |_| Some(edit_npm_dependency),
        },
        Interface::TypedClient {
            languages: &["typescript"],
            target: crate::typed_client::emit::Target::TypeScript,
        },
        Interface::TestRunner {
            debug: Some(test_debug_command),
            plan: test_command,
            detect: Some(crate::testing::candidates::javascript),
            scope: crate::testing::Scope::FileFilter,
        },
        Interface::Formula(FormulaBackend {
            language: "javascript",
            aliases: &["javascript", "js", "node", "mjs", "typescript", "ts"],
            file_name: "javascript_backend.mjs",
            interpreters: &["node"],
            source: include_str!("javascript_backend.mjs"),
        }),
        Interface::Syntax {
            file_names: &[],
            extensions: &[
                ("js", "javascript", crate::routing::Highlight::Editor),
                ("mjs", "javascript", crate::routing::Highlight::Editor),
                ("cjs", "javascript", crate::routing::Highlight::Editor),
                ("ts", "typescript", crate::routing::Highlight::Editor),
            ],
        },
        Interface::Lsp {
            candidates: lsp::C_TYPESCRIPT,
            project_dirs: &[],
            installer: Some(&lsp_install::TYPESCRIPT),
        },
        Interface::CodeModel {
            bin: "hick-model-typescript",
        },
        Interface::Indexer {
            bin: "scip-typescript",
            args: &["index"],
            output_flag: "--output",
            installer: Some(&index_install::TYPESCRIPT),
        },
        Interface::Dap {
            project_dirs: &[],
            candidates: dap::C_NODE,
            installer: Some(&dap_install::TYPESCRIPT),
        },
    ],
};
</storycode:copy>
<a id="f-1d2ae9a2e366-test_command"></a>
### `test_command`

A source declaration supplies a literal name filter, not a discovered concrete case. Preserve those bytes, including whitespace, while selecting the exact native file. Jest positional paths and Vitest substring paths cannot establish this file scope. Reuse the native specification adapter used by retained failed-only collection; it checks the original physical package and saved source before loading bodies, uses private caches, and refuses an unknown project/harness. No tool is installed implicitly.

Jest uses the same selection and the inspected package manifest for Debug.
The engine requests in-process execution so the selected test runs inside
the Node session that owns the source breakpoints, including breakpoints
mapped through the project's TypeScript transform.

<storycode:copy id="f-1d2ae9a2e366-test_command">
fn native_test_selection(
 root: &std::path::Path, file: &std::path::Path, name: &str,
) -> Result<(std::path::PathBuf, String, serde_json::Value), String> {
 use crate::testing::nearest;use sha2::{Digest,Sha256};
 let root=root.canonicalize().map_err(|error|error.to_string())?;let file=file.canonicalize().map_err(|error|error.to_string())?;
 if !file.starts_with(&root){return Err("Test file is outside the original workspace".into())}
 let rel=file.strip_prefix(&root).unwrap().to_string_lossy().replace('\\',"/");
 let dir=nearest(&root,&file,"package.json").ok_or_else(||format!("{rel} is not inside a package: no package.json above it"))?;
 let manifest:serde_json::Value=serde_json::from_slice(&std::fs::read(dir.join("package.json")).map_err(|error|error.to_string())?).map_err(|error|error.to_string())?;
 let providers=["vitest","jest"].into_iter().filter(|name|manifest["dependencies"].get(*name).is_some()||manifest["devDependencies"].get(*name).is_some()).collect::<Vec<_>>();if providers.len()!=1{return Err(format!("{} must declare one unambiguous Vitest or Jest package runner; no process was started",dir.join("package.json").display()))}let provider=providers[0];
 let bytes=std::fs::read(&file).map_err(|error|error.to_string())?;let hash=format!("{:x}",Sha256::digest(&bytes));
 #[cfg(unix)]let(dev,ino)={use std::os::unix::fs::MetadataExt;let metadata=std::fs::metadata(&dir).map_err(|error|error.to_string())?;(metadata.dev().to_string(),metadata.ino().to_string())};
 #[cfg(not(unix))]let(dev,ino):(String,String)={return Err("Native JavaScript source Run physical project binding is unavailable on this host".into())};
 let spec=serde_json::json!({"mode":"source","provider":provider,"project":dir,"project_dev":dev,"project_ino":ino,"file":file,"source_hash":hash,"pattern":if name.is_empty(){None}else{Some(name)}});
 Ok((dir, rel, spec))
}

pub(super) fn test_command(root:&std::path::Path,file:&std::path::Path,name:&str)->Result<crate::testing::TestCommand,String>{
 let (cwd, rel, spec) = native_test_selection(root, file, name)?;
 Ok(crate::testing::TestCommand{title:if name.is_empty(){format!("test: {rel}")}else{format!("test name filter: {name} · {rel}")},cwd,argv:vec!["node".into(),"--input-type=module".into(),"--eval".into(),crate::testing::JAVASCRIPT_TEST_DRIVER.into(),spec.to_string()]})
}

pub(super) fn test_debug_command(
 root: &std::path::Path, file: &std::path::Path, name: &str, _manifest: Option<&std::path::Path>,
) -> Result<crate::testing::TestDebugCommand, String> {
 use crate::testing::{TestDebugCommand, TestDebugPreparation};
 use sha2::{Digest, Sha256};
 if name.is_empty() {
     return Err("Choose a test name filter to debug".into());
 }
 let (cwd, rel, mut spec) = native_test_selection(root, file, name)?;
 let inspector_worker = spec["provider"] == "vitest";
 let framework = if inspector_worker { "vitest" } else { "jest" };
 let manifest = cwd.join("package.json");
 let (_, saved) = crate::read_project_manifest(root, &manifest).map_err(|error| format!("{error:#}"))?;
 spec["mode"] = serde_json::json!("debug");
 spec["manifest_hash"] = serde_json::json!(format!("{:x}", Sha256::digest(saved.as_bytes())));
 Ok(TestDebugCommand {
     title: format!("Debug {framework} test name filter: {name} · {rel}"),
     cwd,
     program: file.to_owned(),
     launch: serde_json::json!({"sourceMaps": true, "autoAttachChildProcesses": false}),
     framework,
     preparation: Some(TestDebugPreparation::NodeTestPackage { manifest, spec, inspector_worker }),
 })
}
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/typescript.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

### Read literal relative module references

The language service can use saved sibling modules for a woven source. Recognize
actual import and re-export syntax so comments, strings and computed expressions
cannot request a filesystem read. The workspace decides which literal paths it
can project.

<storycode:copy id="typescript-relative-imports">
pub fn relative_ecmascript_imports(language: &str, source: &str) -> Vec<String> {
    let grammar = match language {
        "typescript" => tree_sitter_typescript::LANGUAGE_TYPESCRIPT,
        "typescriptreact" => tree_sitter_typescript::LANGUAGE_TSX,
        "javascript" => tree_sitter_javascript::LANGUAGE,
        _ => return Vec::new(),
    };
    let mut parser = tree_sitter::Parser::new();
    if parser.set_language(&grammar.into()).is_err() {
        return Vec::new();
    }
    let Some(tree) = parser.parse(source, None) else { return Vec::new() };
    let root = tree.root_node();
    let mut cursor = root.walk();
    root.named_children(&mut cursor)
        .filter(|node| matches!(node.kind(), "import_statement" | "export_statement") && !node.has_error())
        .filter_map(|node| {
            let text = node.child_by_field_name("source")?.utf8_text(source.as_bytes()).ok()?;
            let first = *text.as_bytes().first()?;
            if text.len() < 2 || !matches!(first, b'\'' | b'"') || text.as_bytes().last() != Some(&first) {
                return None;
            }
            let specifier = &text[1..text.len() - 1];
            ((specifier.starts_with("./") || specifier.starts_with("../")) && !specifier.contains('\\'))
                .then(|| specifier.to_owned())
        })
        .take(128)
        .collect()
}
</storycode:copy>

### Inspect saved npm dependencies

Keep the authored requirement and dependency group. An ancestor lockfile must
include the selected package and agree with its saved declarations. Use the
installation path to tell apart nested copies of the same package, and follow
lookup from the package's own location. Workspace links keep the installed
identity and look up dependencies from the saved target directory. Peers of
ordinary installations start at the containing installation level so a
private child does not masquerade as a peer. All link traversal uses lockfile
entries only. The same workspace package reader
can admit this inventory independently of whether the selected package has
an available restore command. Restore requires npm project evidence and
runs from the selected package root, with installation scripts disabled.
Workspace members use Restore on their owning root manifest. Their update
check instead targets the selected package through the owning root. npm reports
the installed version, the highest version permitted by the saved requirement,
and the latest registry tag.

A TypeScript build can start at a project or a solution config. The Projects
reading exposes direct references with the compiler's directory-to-config
rule. The build checks transitive references against the open workspace,
then runs the installed compiler in build mode so TypeScript determines
order, incremental state and outputs. A configuration can build with no
references. Add validates saved configurations and refuses cycles in the
literal reference graph. The review uses JSONC ranges to add or remove an
entry without rewriting comments or unrelated settings.

The structured check asks npm for the declaring package's tree location.
Hoisted dependencies can share one installation across several manifests, so
the installation path cannot identify the owner. npm may return several rows
under one package name and uses exit status 1 for both updates and failures.
The provider accepts that status only through its report parser, which rejects
npm's JSON error envelope.

The resolved graph starts at the saved package's declarations after confirming
they match that package's lockfile entry. Mark only those initial installations
as Top-level. A nested copy of the same package name can be Transitive, even
when both copies are present in a shared workspace lockfile.

The npm audit uses the same workspace selector as the update check. Require
a matching package-lock before querying the registry. npm uses that saved
installation tree with development, optional and peer dependencies included
even when its usual install settings omit them. The audit reports advisories
in Terminal without making dependency edits.

<storycode:copy id="npm-package-reading">
const NPM_GROUPS: [(&str, Option<&str>); 4] = [
    ("dependencies", None),
    ("devDependencies", Some("Development")),
    ("peerDependencies", Some("Peer")),
    ("optionalDependencies", Some("Optional")),
];

fn is_typescript_config(name: &str) -> bool {
    matches!(name, "tsconfig.json" | "jsconfig.json")
        || (name.ends_with(".json") && (name.starts_with("tsconfig.") || name.starts_with("jsconfig.")))
}

fn typescript_references(source: &str) -> anyhow::Result<Vec<String>> {
    use anyhow::Context;
    let value: serde_json::Value = serde_json::from_str(&strip_jsonc(source.trim_start_matches('\u{feff}')))?;
    let object = value.as_object().context("Expected a TypeScript configuration object")?;
    let Some(references) = object.get("references") else { return Ok(Vec::new()) };
    let references = references.as_array().context("TypeScript references must be an array")?;
    anyhow::ensure!(references.len() <= 512, "Too many TypeScript project references");
    references.iter().map(|entry| {
        let path = entry.get("path").and_then(serde_json::Value::as_str)
            .filter(|value| !value.is_empty()).context("Expected a TypeScript project reference path")?
            .replace('\\', "/");
        Ok(if path.ends_with(".json") { path } else { format!("{}/tsconfig.json", path.trim_end_matches('/')) })
    }).collect()
}

// JSONC validation establishes the saved values. The syntax tree serves only
// as an offset map so the draft can retain comments and trailing commas.
fn edit_typescript_references(
    root: &Path, config: &Path, source: &str, change: ProjectMembershipChange<'_>,
) -> anyhow::Result<String> {
    use anyhow::{Context, ensure};
    let parent = config.parent().context("Missing TypeScript project directory")?;
    let member = change.member();
    let json = source.trim_start_matches('\u{feff}');
    typescript_references(json)?;
    let mut wrapped = format!("({json}\n)");
    let tree = json_object_tree(&wrapped)?;
    let object = json_object_node(&tree)?;
    let properties = json_object_members(object, &wrapped)?;
    let references = properties.iter().find(|(key, _)| key == "references")
        .and_then(|(_, pair)| pair.child_by_field_name("value"));
    let mut cursor = object.walk();
    let items = references.map(|array| {
        let mut cursor = array.walk();
        array.named_children(&mut cursor).filter(|node| node.kind() != "comment").collect::<Vec<_>>()
    }).unwrap_or_default();
    match change {
        ProjectMembershipChange::Add { project_source, .. } => {
            let name = Path::new(member).file_name().and_then(|name| name.to_str()).context("Missing project configuration name")?;
            let target: serde_json::Value = serde_json::from_str(&strip_jsonc(project_source.trim_start_matches('\u{feff}')))?;
            ensure!(name.ends_with(".json") && target.is_object()
                && (is_typescript_config(name) || ["compilerOptions", "extends", "files", "include", "exclude", "references"]
                    .iter().any(|key| target.get(key).is_some())),
                "Choose a saved TypeScript or JavaScript project configuration");
            ensure!(Path::new(member) != config, "A TypeScript project cannot reference itself");
            let visited = check_project_build_members(root, &root.join(member), project_source,
                |_, _, source| typescript_references(source))?;
            ensure!(!visited.contains(&root.join(config)), "This reference would create a project cycle");
            let path = manifest_relative_member(parent, member);
            let path = if path.starts_with("../") { path } else { format!("./{path}") };
            let value = format!("{{\"path\": {}}}", serde_json::to_string(&path)?);
            if let Some(array) = references {
                append_jsonc_entry(&mut wrapped, array, &items, &value);
            } else {
                let entries = object.named_children(&mut cursor).filter(|node| node.kind() != "comment").collect::<Vec<_>>();
                append_jsonc_entry(&mut wrapped, object, &entries, &format!("\"references\": [{value}]"));
            }
        }
        ProjectMembershipChange::Remove { .. } => {
            let array = references.context("The configuration has no references")?;
            let paths = typescript_references(json)?;
            ensure!(items.len() == paths.len(), "Cannot locate the exact TypeScript references");
            let (_, item) = paths.iter().zip(&items).find(|(path, _)| {
                project_member_path(parent, path).is_ok_and(|path| path == member)
            }).context("The saved configuration does not list this reference")?;
            remove_jsonc_entry(&mut wrapped, array, *item);
        }
    }
    Ok(format!("{}{}", &source[..source.len() - json.len()], &wrapped[1..wrapped.len() - 2]))
}

fn typescript_project_command(
    root: &Path, config: &Path, source: &str, operation: ProjectBuildOperation,
) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let cwd = config.parent().context("Missing TypeScript project directory")?;
    check_project_build_members(root, config, source, |_, _, source| typescript_references(source))?;
    // Use the same installed compiler for all project operations.
    let compiler = cwd.ancestors().take_while(|directory| directory.starts_with(root))
        .map(|directory| directory.join("node_modules/typescript/bin/tsc"))
        .find(|candidate| candidate.is_file());
    let mut argv = if let Some(compiler) = compiler {
        let compiler = compiler.canonicalize()?;
        anyhow::ensure!(compiler.starts_with(root), "The installed TypeScript compiler is outside the workspace");
        vec!["node".into(), compiler.to_str().context("The TypeScript compiler path is not UTF-8")?.to_owned()]
    } else {
        vec!["tsc".into()]
    };
    argv.extend(["--build", config.to_str().context("The TypeScript configuration path is not UTF-8")?, "--pretty", "false"]
        .map(str::to_owned));
    match operation {
        ProjectBuildOperation::Build => {}
        ProjectBuildOperation::Rebuild => argv.push("--force".into()),
        ProjectBuildOperation::Clean => argv.push("--clean".into()),
        ProjectBuildOperation::Publish | ProjectBuildOperation::Pack | ProjectBuildOperation::Test | ProjectBuildOperation::Analyze => anyhow::bail!("This TypeScript compiler configuration does not offer the selected action"),
    }
    Ok((cwd.to_owned(), argv).into())
}

fn typescript_build_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    static ROW: std::sync::LazyLock<regex_lite::Regex> = std::sync::LazyLock::new(|| {
        regex_lite::Regex::new(r"^(.+?)\((\d+),(\d+)\): (error|warning) (TS\d+): (.+)$").unwrap()
    });
    let mut rows = std::collections::BTreeSet::new();
    for record in output.lines().filter_map(|line| ROW.captures(line)) {
        let (Ok(line), Ok(column)) = (record[2].parse(), record[3].parse()) else { continue };
        rows.insert(BuildDiagnostic {
            path: record[1].into(), line, column, column_unit: BuildColumnUnit::Utf16, end: None,
            severity: record[4].into(), code: record[5].into(), message: record[6].into(),
        });
        if rows.len() == 512 { break; }
    }
    rows.into_iter().collect()
}

fn npm_declarations(_: &Path, source: &str) -> anyhow::Result<Vec<ProjectPackage>> {
    use anyhow::Context;
    let manifest: serde_json::Value = serde_json::from_str(source.trim_start_matches('\u{feff}'))?;
    anyhow::ensure!(manifest.is_object(), "Invalid package.json");
    let mut packages = Vec::new();
    for (key, usage) in NPM_GROUPS {
        let Some(group) = manifest.get(key) else { continue };
        for (name, value) in group.as_object().context("Invalid npm dependency group")? {
            anyhow::ensure!(packages.len() < 4096, "Too many npm declarations");
            packages.push(ProjectPackage {
                name: name.clone(),
                requirement: Some(value.as_str().context("Invalid npm requirement")?.to_owned()),
                conditions: usage.into_iter().map(str::to_owned).collect(),
            });
        }
    }
    Ok(packages)
}

// Node package manifests register test, analysis and artifact actions independently of the
// TypeScript compiler project interface.
pub static NPM_ARTIFACTS: Plugin = Plugin {
    id: "npm-artifacts",
    languages: &[],
    interfaces: &[
        Interface::ProjectCoverage {
            language: node_project_coverage_language,
            scope: ProjectCoverageScope::Directory,
            requires_test: false,
        },
        Interface::ProjectMembers {
            edit: None,
            extensions: &[],
            matches_name: |name| name == "package.json",
            read: |_, _, source| {
                serde_json::from_str::<serde_json::Map<String, serde_json::Value>>(source.trim_start_matches('\u{feff}'))?;
                Ok(Vec::new())
            },
            build: Some(ProjectMembershipBuild {
                build_available: None,
                requires_members: |_| false,
                configurations: |_, _, _| Ok(Vec::new()),
                command: None,
                rebuild: None,
                clean: None,
                additional_commands: &[AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Pack,
                    configurations: None,
                    available: npm_can_pack,
                    command: |root, manifest, source, _| npm_pack(root, manifest, source),
                }, AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Test,
                    configurations: None,
                    available: node_can_run_suite,
                    command: |root, manifest, source, _| node_test_suite(root, manifest, source),
                }, AdditionalProjectCommand {
                    operation: ProjectBuildOperation::Analyze,
                    configurations: Some(|_, _, _| Ok(vec![ProjectBuildConfiguration {
                        configuration: "Package vulnerabilities".into(), platform: "npm".into(), framework: None,
                    }])),
                    available: |_| true,
                    command: |root, manifest, source, choice| match choice {
                        Some(_) => npm_audit(root, manifest, source),
                        None => eslint_analyze(root, manifest),
                    },
                }],
                diagnostics: eslint_diagnostics,
                source_extensions: &["js", "jsx", "mjs", "cjs", "ts", "tsx", "mts", "cts"],
            }),
        },
    ],
};

// npm treats a workspace path as a selector. Use its admitted owner as cwd,
// pass the selected directory, and keep the archive in that package. A local
// Pack only archives saved files, so package lifecycle scripts stay off.
fn npm_can_pack(source: &str) -> bool {
    serde_json::from_str::<serde_json::Value>(source.trim_start_matches('\u{feff}'))
        .is_ok_and(|saved| npm_pack_filename(&saved).is_some()
            && matches!(hick_project_env::providers::node::resolve(&saved, |_| false), Ok(None | Some("npm"))))
}

fn npm_pack_filename(saved: &serde_json::Value) -> Option<String> {
    let name = saved["name"].as_str()?;
    let version = semver::Version::parse(saved["version"].as_str()?).ok()?;
    if !npm_dependency_name(name)
        || !name.bytes().all(|byte| byte.is_ascii_alphanumeric() || b"@/._-".contains(&byte)) {
        return None;
    }
    Some(format!("{}-{version}.tgz", name.trim_start_matches('@').replace('/', "-")))
}

fn npm_pack(root: &Path, manifest: &Path, source: &str) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    use hick_project_env::{Provider, providers::node};

    let directory = manifest.parent().context("Missing npm package directory")?;
    let saved: serde_json::Value = serde_json::from_str(source.trim_start_matches('\u{feff}'))?;
    let filename = npm_pack_filename(&saved).context("Pack needs a saved npm package name and version")?;
    anyhow::ensure!(matches!(node::resolve(&saved, |lock| directory.join(lock).symlink_metadata().is_ok()),
        Ok(None | Some("npm"))), "The selected package has conflicting or non-npm package manager declarations");
    match std::fs::symlink_metadata(directory.join(filename)) {
        Ok(metadata) => anyhow::ensure!(metadata.is_file() && !metadata.file_type().is_symlink(),
            "npm Pack requires an ordinary archive output path"),
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => {}
        Err(error) => return Err(error).context("Inspecting the npm package archive path"),
    }
    let owner = node::Node.detects(directory).and_then(|project| node::member_owner(&project, root));
    let destination = directory.to_str().context("The npm package directory is not UTF-8")?;
    let mut argv = ["npm", "pack", "--global=false", "--ignore-scripts", "--offline", "--dry-run=false", "--pack-destination", destination]
        .map(str::to_owned).to_vec();
    let cwd = if let Some(owner) = owner {
        anyhow::ensure!(owner.manager == "npm", "The selected workspace uses a different package manager");
        crate::read_project_manifest(root, owner.root.join("package.json").strip_prefix(root)?)?;
        argv.extend(["--workspace", destination, "--include-workspace-root=false"].map(str::to_owned));
        owner.root
    } else {
        argv.extend(["--workspaces=false", "--", "."].map(str::to_owned));
        directory.to_owned()
    };
    Ok((cwd, argv).into())
}

pub fn node_test_runner(saved: &serde_json::Value) -> Option<&'static str> {
    let mut runners = ["vitest", "jest"].into_iter().filter(|runner| {
        ["dependencies", "devDependencies"].iter().any(|section| {
            saved[*section].get(*runner).and_then(serde_json::Value::as_str)
                .is_some_and(|version| !version.trim().is_empty())
        })
    });
    let runner = runners.next()?;
    runners.next().is_none().then_some(runner)
}

fn node_project_coverage_language(path: &Path, source: Option<&str>) -> Option<&'static str> {
    if path.file_name()?.to_str()? != "package.json" {
        return None;
    }
    let saved: serde_json::Value = serde_json::from_str(source?.trim_start_matches('\u{feff}')).ok()?;
    let runner = node_test_runner(&saved)?;
    if saved.pointer("/scripts/pretest").is_some() || saved.pointer("/scripts/posttest").is_some() {
        return None;
    }
    match saved.pointer("/scripts/test") {
        None => Some("typescript"),
        Some(script) => match (runner, script.as_str()?.trim()) {
            (_, "") | ("vitest", "vitest" | "vitest run") | ("jest", "jest") => Some("typescript"),
            _ => None,
        },
    }
}

fn has_node_test_script(saved: &serde_json::Value) -> bool {
    saved.pointer("/scripts/test").and_then(serde_json::Value::as_str)
        .is_some_and(|script| !script.trim().is_empty())
}

fn node_can_run_suite(source: &str) -> bool {
    serde_json::from_str::<serde_json::Value>(source.trim_start_matches('\u{feff}'))
        .is_ok_and(|saved| has_node_test_script(&saved)
            && matches!(hick_project_env::providers::node::resolve(&saved, |_| false),
                Ok(None | Some("npm" | "pnpm" | "yarn" | "bun"))))
}

fn node_test_suite(root: &Path, manifest: &Path, source: &str) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    use hick_project_env::{Provider, providers::node};

    let directory = manifest.parent().context("Missing JavaScript package directory")?;
    let saved: serde_json::Value = serde_json::from_str(source.trim_start_matches('\u{feff}'))?;
    anyhow::ensure!(has_node_test_script(&saved), "Test needs a saved package.json test script");
    let selected = node::resolve(&saved, |lock| directory.join(lock).symlink_metadata().is_ok())
        .map_err(|_| anyhow::anyhow!("The package has conflicting package manager declarations"))?;
    let owner = node::Node.detects(directory).and_then(|project| node::member_owner(&project, root));
    if let Some(owner) = &owner {
        read_project_manifest(root, owner.root.join("package.json").strip_prefix(root)?)?;
    }
    let manager = selected.or_else(|| owner.as_ref().map(|owner| owner.manager.as_str())).unwrap_or("npm");
    let mut argv = vec![manager.to_owned()];
    let cwd = match manager {
        "npm" => {
            argv.push("--global=false".into());
            if let Some(owner) = owner {
                let target = directory.to_str().context("The npm package directory is not UTF-8")?;
                argv.extend(["--workspace", target, "--include-workspace-root=false"].map(str::to_owned));
                owner.root
            } else {
                argv.push("--workspaces=false".into());
                directory.to_owned()
            }
        }
        "pnpm" | "yarn" | "bun" => directory.to_owned(),
        _ => anyhow::bail!("The package's manager does not offer a supported Test command"),
    };
    argv.extend(["run".into(), "test".into()]);
    Ok((cwd, argv).into())
}

const ESLINT_FORMATTER: &str = r#"module.exports = function format(results) {
    const rows = [];
    for (const file of results) {
        for (const finding of file.messages) {
            const {ruleId, severity, message, line, column, endLine, endColumn} = finding;
            rows.push("ESLint: " + JSON.stringify({
                path: file.filePath, ruleId, severity, message, line, column, endLine, endColumn
            }));
        }
    }
    return rows.join("\n");
};
"#;

fn eslint_analyze(root: &Path, manifest: &Path) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;
    let directory = manifest.parent().context("Missing JavaScript package directory")?;
    let installed = directory.ancestors().take_while(|candidate| candidate.starts_with(root))
        .map(|candidate| candidate.join("node_modules/eslint/bin/eslint.js"))
        .find(|candidate| candidate.symlink_metadata().is_ok())
        .context("Install the project's ESLint dependency before running Analyze")?;
    let executable = installed.canonicalize()?;
    anyhow::ensure!(executable.starts_with(root) && executable.is_file(),
        "Analyze needs an ESLint installation inside the workspace");
    let executable = executable.to_str().context("The ESLint executable path must be UTF-8")?;
    let argv = ["node", executable, "--no-fix", "--no-cache", "."]
        .map(str::to_owned).to_vec();
    Ok(ManifestCommand {
        cwd: directory.to_owned(),
        argv,
        env: vec![("FORCE_COLOR".into(), "0".into())],
        input: Some(ManifestCommandInput {
            flag: "--format", filename: "hickory-eslint.cjs", contents: ESLINT_FORMATTER,
        }),
    })
}

fn eslint_diagnostics(output: &str) -> Vec<BuildDiagnostic> {
    #[derive(serde::Deserialize)]
    #[serde(rename_all = "camelCase")]
    struct Finding {
        path: String,
        rule_id: Option<String>,
        severity: u8,
        message: String,
        line: u32,
        column: u32,
        end_line: Option<u32>,
        end_column: Option<u32>,
    }

    output.lines().filter_map(|line| {
        let finding: Finding = serde_json::from_str(line.strip_prefix("ESLint: ")?).ok()?;
        if !Path::new(&finding.path).is_absolute() || finding.line == 0 || finding.column == 0 {
            return None;
        }
        let severity = match finding.severity {
            1 => "warning",
            2 => "error",
            _ => return None,
        };
        let end = finding.end_line.zip(finding.end_column)
            .map(|(line, column)| BuildDiagnosticEnd::Position { line, column });
        Some(BuildDiagnostic {
            path: finding.path, line: finding.line, column: finding.column,
            column_unit: BuildColumnUnit::Utf16, end, severity: severity.into(),
            code: finding.rule_id.unwrap_or_default(), message: finding.message,
        })
    }).take(512).collect()
}

fn npm_restore_command(root: &Path, manifest: &Path, source: &str)
    -> anyhow::Result<Option<ManifestCommand>>
{
    use anyhow::Context;
    use hick_project_env::{Provider, providers::node};
    let cwd = manifest.parent().context("Missing npm package directory")?;
    let saved: serde_json::Value = serde_json::from_str(source.trim_start_matches('\u{feff}'))?;
    if !matches!(node::resolve(&saved, |lock| cwd.join(lock).symlink_metadata().is_ok()), Ok(Some("npm"))) {
        return Ok(None);
    }
    if node::Node.detects(cwd).is_some_and(|project| node::is_member(&project, root)) {
        anyhow::bail!("Restore packages from the npm workspace root package.json");
    }
    for entry in ["package-lock.json", "npm-shrinkwrap.json", "node_modules"] {
        anyhow::ensure!(!cwd.join(entry).symlink_metadata().is_ok_and(|metadata| metadata.is_symlink()),
            "npm restore cannot use a linked {entry}");
    }
    let prefix = cwd.to_str().context("The npm project directory is not UTF-8")?;
    let argv = ["npm", "install", "--prefix", prefix, "--global=false", "--ignore-scripts", "--no-audit", "--no-fund"]
        .into_iter().map(str::to_owned).collect();
    Ok(Some((cwd.to_owned(), argv).into()))
}

fn npm_check_updates(root: &Path, manifest: &Path, source: &str)
    -> anyhow::Result<Option<ManifestCommand>>
{
    npm_scoped_command(root, manifest, source, "outdated")
}

fn npm_audit(root: &Path, manifest: &Path, source: &str) -> anyhow::Result<ManifestCommand> {
    use anyhow::Context;

    let mut plan = npm_scoped_command(root, manifest, source, "audit")?
        .context("The selected package does not use npm")?;
    let (lock, _) = npm_locked_packages(root, manifest, source)?
        .context("Create a matching package-lock.json before running npm audit")?;
    anyhow::ensure!(lock == plan.cwd.join("package-lock.json") &&
        !plan.cwd.join("npm-shrinkwrap.json").try_exists()?,
        "npm audit requires an unshadowed package-lock.json at the selected npm project root");
    plan.argv.extend(["--package-lock=true", "--package-lock-only", "--include=dev",
        "--include=optional", "--include=peer"].map(str::to_owned));
    Ok(plan)
}

fn npm_scoped_command(root: &Path, manifest: &Path, source: &str, subcommand: &str)
    -> anyhow::Result<Option<ManifestCommand>>
{
    use anyhow::Context;
    use hick_project_env::{Provider, providers::node};
    let directory = manifest.parent().context("Missing npm package directory")?;
    let saved: serde_json::Value = serde_json::from_str(source.trim_start_matches('\u{feff}'))?;
    let selected = match node::resolve(&saved, |lock| directory.join(lock).symlink_metadata().is_ok()) {
        Ok(manager) => manager,
        Err(()) => return Ok(None),
    };
    let owner = node::Node.detects(directory).and_then(|project| node::member_owner(&project, root));
    let (cwd, workspace) = if let Some(owner) = owner {
        if owner.manager != "npm" { return Ok(None); }
        let owning_manifest = owner.root.join("package.json");
        crate::read_project_manifest(root, owning_manifest.strip_prefix(root)?)?;
        (owner.root, Some(directory.to_str().context("The npm workspace package path is not UTF-8")?))
    } else {
        if selected != Some("npm") { return Ok(None); }
        (directory.to_owned(), None)
    };
    for folder in [&cwd, directory] {
        for entry in ["package-lock.json", "npm-shrinkwrap.json", "node_modules"] {
            anyhow::ensure!(!folder.join(entry).symlink_metadata().is_ok_and(|metadata| metadata.is_symlink()),
                "npm package checks cannot use a linked {entry}");
        }
    }
    let prefix = cwd.to_str().context("The npm project directory is not UTF-8")?;
    let mut argv = ["npm", subcommand, "--prefix", prefix, "--global=false", "--ignore-scripts"]
        .map(str::to_owned).to_vec();
    if let Some(workspace) = workspace {
        argv.extend(["--workspace", workspace, "--include-workspace-root=false"].map(str::to_owned));
    } else {
        argv.push("--workspaces=false".into());
    }
    Ok(Some((cwd, argv).into()))
}

fn npm_update_report_command(root: &Path, manifest: &Path, source: &str)
    -> anyhow::Result<Option<ManifestCommand>>
{
    Ok(npm_check_updates(root, manifest, source)?.map(|mut command| {
        // Some npm versions omit root edges under --workspaces=false.
        // Read the root and workspace rows together and filter by owner.
        if command.argv.last().is_some_and(|arg| arg == "--workspaces=false") {
            command.argv.pop();
        }
        command.argv.extend(["--json", "--long", "--all=false"].map(str::to_owned));
        command
    }))
}

fn read_npm_update_report(manifest: &Path, cwd: &Path, bytes: &[u8]) -> anyhow::Result<Vec<PackageUpdate>> {
    use anyhow::Context;
    #[derive(serde::Deserialize)]
    #[serde(rename_all = "camelCase")]
    struct Row {
        current: Option<String>,
        latest: String,
        #[serde(rename = "type")]
        dependency_group: String,
        depended_by_location: String,
    }

    #[derive(serde::Deserialize)]
    #[serde(untagged)]
    enum Entry {
        One(Row),
        Several(Vec<Row>),
    }

    let expected = manifest.parent().context("Missing npm package directory")?.strip_prefix(cwd)?;
    let wire: std::collections::BTreeMap<String, Entry> = serde_json::from_slice(bytes)
        .context("npm did not return a package update report. Check in Terminal for details")?;
    let mut updates = Vec::new();
    for (name, entry) in wire {
        // npm uses a composite key for aliases. Replacing that requirement
        // with the registry version alone would sever the alias.
        if name.contains(':') { continue; }
        let rows = match &entry {
            Entry::One(row) => std::slice::from_ref(row),
            Entry::Several(rows) => rows.as_slice(),
        };
        for row in rows {
            let location = &row.depended_by_location;
            if Path::new(location) != expected && !(expected.as_os_str().is_empty() && location == "global") {
                continue;
            }
            anyhow::ensure!(npm_dependency_name(&name) && !name.chars().any(char::is_control)
                && semver::Version::parse(&row.latest).is_ok(), "npm reported invalid package update metadata");
            updates.push(PackageUpdate {
                name: name.clone(),
                resolved: row.current.clone().unwrap_or_else(|| "Not installed".into()),
                latest: row.latest.clone(),
                target: row.dependency_group.clone(),
                case_sensitive_name: true,
                transitive: false,
                review_name: None,
                review_manifest: None,
            });
        }
    }
    Ok(updates)
}

fn npm_update_can_review(update: &PackageUpdate, declaration: &ProjectPackage) -> bool {
    NPM_GROUPS.iter().any(|(group, usage)| *group == update.target
        && declaration.conditions.iter().map(String::as_str).eq(usage.iter().copied()))
}

fn npm_locked_packages(root: &Path, manifest: &Path, source: &str)
    -> anyhow::Result<Option<(std::path::PathBuf, Vec<ResolvedPackage>)>>
{
    use anyhow::Context;
    use serde_json::Value;
    use std::io::Read;
    let folder = manifest.parent().context("Missing npm package directory")?;
    let lock = folder.ancestors().take_while(|dir| dir.starts_with(root))
        .map(|dir| dir.join("package-lock.json"))
        .find(|path| std::fs::symlink_metadata(path).err()
            .is_none_or(|error| error.kind() != std::io::ErrorKind::NotFound));
    let Some(lock) = lock else { return Ok(None) };
    anyhow::ensure!(std::fs::symlink_metadata(&lock)?.is_file() && lock.canonicalize()? == lock,
        "package-lock.json must be an ordinary workspace file");
    const LIMIT: u64 = 8 * 1024 * 1024;
    let mut bytes = Vec::new();
    std::fs::File::open(&lock)?.take(LIMIT + 1).read_to_end(&mut bytes)?;
    anyhow::ensure!(bytes.len() as u64 <= LIMIT, "package-lock.json exceeds the inspection limit");
    let report: Value = serde_json::from_slice(&bytes)?;
    anyhow::ensure!(matches!(report["lockfileVersion"].as_u64(), Some(2 | 3)),
        "npm lockfile inspection requires version 2 or 3");
    let entries = report["packages"].as_object().context("Invalid npm installation inventory")?;
    anyhow::ensure!(entries.len() <= 20_000, "Too many npm lockfile entries");
    let member = folder.strip_prefix(lock.parent().context("Missing npm lockfile directory")?)?
        .to_str().context("Invalid npm member path")?.replace('\\', "/");
    let owner = entries.get(&member).filter(|entry| entry.is_object())
        .context("The nearest package-lock.json does not include this manifest")?;
    let saved: Value = serde_json::from_str(source.trim_start_matches('\u{feff}'))?;
    for key in ["name", "version"] {
        if let (Some(saved), Some(locked)) = (saved.get(key), owner.get(key)) {
            anyhow::ensure!(saved == locked, "package-lock.json belongs to a different package");
        }
    }
    for (key, _) in NPM_GROUPS {
        let group = |value: &Value| value.as_object().is_some_and(|items| items.is_empty());
        anyhow::ensure!(saved.get(key).filter(|value| !group(value)) == owner.get(key).filter(|value| !group(value)),
            "package-lock.json dependency declarations differ from the saved manifest");
    }
    let mut pending = npm_declarations(manifest, source)?.iter()
        .filter_map(|declaration| npm_installation(entries, &member, &declaration.name))
        .collect::<std::collections::VecDeque<_>>();
    let direct_paths = pending.iter().map(|package| package.path)
        .collect::<std::collections::HashSet<_>>();
    let mut visited = std::collections::HashSet::new();
    let mut packages = Vec::new();
    let (mut output_bytes, mut edge_count) = (0, 0);
    while let Some(package) = pending.pop_front() {
        let NpmInstallation { path, folder, version } = package;
        if !visited.insert(path) { continue }
        let entry = &entries[folder];
        let (container, name) = path.rsplit_once("/node_modules/")
            .or_else(|| path.strip_prefix("node_modules/").map(|name| ("", name)))
            .context("Invalid npm installation path")?;
        output_bytes += path.len() + name.len() + version.len();
        let mut dependencies = Vec::new();
        let mut seen = std::collections::HashSet::new();
        for key in ["optionalDependencies", "dependencies", "peerDependencies"] {
            let Some(group) = entry.get(key) else { continue };
            for (dependency, value) in group.as_object().context("Invalid npm locked dependency group")? {
                if !seen.insert(dependency) { continue }
                let requirement = value.as_str().context("Invalid npm locked requirement")?;
                let lookup = if key == "peerDependencies" && folder == path { container } else { folder };
                let child = npm_installation(entries, lookup, dependency);
                if let Some(child) = child { pending.push_back(child); }
                edge_count += 1;
                output_bytes += dependency.len() + requirement.len()
                    + child.map_or(0, |child| child.path.len() + child.version.len());
                anyhow::ensure!(edge_count <= 40_000 && output_bytes <= LIMIT as usize, "npm graph exceeds the inspection limit");
                dependencies.push(ResolvedPackageDependency {
                    name: dependency.clone(), requirement: Some(requirement.to_owned()),
                    version: child.map(|child| child.version.to_owned()),
                    source: child.map(|child| child.path.to_owned()),
                });
            }
        }
        anyhow::ensure!(output_bytes <= LIMIT as usize, "npm graph exceeds the inspection limit");
        packages.push(ResolvedPackage {
            direct: Some(direct_paths.contains(path)),
            name: name.to_owned(), version: version.to_owned(), target: None,
            source: Some(path.to_owned()), dependencies: Some(dependencies),
        });
    }
    Ok(Some((lock, packages)))
}

fn npm_dependency_name(name: &str) -> bool {
    let plain = |part: &str| !part.is_empty() && part != "." && part != ".." && !part.contains(['/', '\\']);
    if name.starts_with('@') {
        name.split_once('/').is_some_and(|(scope, name)| scope.len() > 1 && plain(scope) && plain(name))
    } else { plain(name) }
}

#[derive(Clone, Copy)]
struct NpmInstallation<'a> {
    path: &'a str,
    folder: &'a str,
    version: &'a str,
}

fn npm_installation<'a>(entries: &'a serde_json::Map<String, serde_json::Value>, folder: &str, name: &str)
    -> Option<NpmInstallation<'a>>
{
    if !npm_dependency_name(name) { return None }
    for directory in Path::new(folder).ancestors() {
        if directory.file_name().is_some_and(|name| name == "node_modules") { continue }
        let candidate = directory.join("node_modules").join(name);
        if let Some((path, entry)) = entries.get_key_value(candidate.to_str()?.replace('\\', "/").as_str()) {
            // A link shadows outer installations even when its target cannot
            // be identified from this lockfile. Never follow filesystem links.
            let (folder, details) = if entry["link"].as_bool() == Some(true) {
                let target = entry["resolved"].as_str()?;
                if !npm_link_path(target) { return None }
                let details = entries.get(target)?;
                if details["link"].as_bool() == Some(true) { return None }
                (target, details)
            } else {
                (path.as_str(), entry)
            };
            return Some(NpmInstallation { path, folder, version: details["version"].as_str()? });
        }
    }
    None
}

fn npm_link_path(path: &str) -> bool {
    !path.contains(['\\', ':']) && path.split('/').all(|part| !matches!(part, "" | "." | ".."))
}
</storycode:copy>

### Prepare a localized npm manifest patch

Validate npm names and requirements here, then use the [shared JSON package
editor](json.rs.md#edit-json-package-requirements) to preserve saved formatting.
Re-read the npm declarations before returning the proposal to the guarded
draft review.

<storycode:copy id="npm-package-edit">
fn edit_npm_dependency(_: &Path, _: &Path, source: &str, change: &PackageEdit) -> anyhow::Result<String> {
    let (name, version) = match change {
        PackageEdit::Set { name, version } => (name, Some(version)),
        PackageEdit::Remove { name } => (name, None),
    };
    anyhow::ensure!(name.len() <= 214 && npm_dependency_name(name)
        && !name.chars().any(|ch| ch.is_whitespace() || ch.is_control()),
        "Enter a literal npm dependency name");
    if let Some(version) = version {
        anyhow::ensure!(!version.trim().is_empty() && version.len() <= 1024
            && !version.chars().any(char::is_control), "Enter an npm package requirement");
    }
    let groups = NPM_GROUPS.map(|(key, _)| key);
    let result = edit_json_package_requirement(source, name, version.map(String::as_str), &groups)?;
    npm_declarations(Path::new("package.json"), &result)?;
    Ok(result)
}
</storycode:copy>

The focused fixture gives a member package a direct dependency and a nested
copy of that same name. The installation path distinguishes their roles.
Changing the member requirement keeps the authored declarations visible
and invalidates the graph from the previous lockfile. The link fixture
checks that a workspace target contributes its dependencies and that a peer
uses the consumer's installation level. Invalid link targets stay unresolved.

The project graph fixture also checks that Build, Clean and Rebuild retain the
same working directory and compiler selection and refuse an obsolete root
config or a nested reference that leaves the open folder.

<storycode:copy id="npm-package-reading-tests">
#[cfg(test)]
mod npm_package_tests {
    use super::*;

    #[test]
    fn node_analysis_binds_the_package_and_hoisted_eslint() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("packages/with spaces/package.json");
        let directory = root.join(manifest.parent().unwrap());
        std::fs::create_dir_all(&directory).unwrap();
        std::fs::write(root.join(manifest), "{}").unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_analyze && !reading.can_build);
        let analyze = || project_members_build_operation(&root, manifest, &reading.manifest_hash, None, ProjectBuildOperation::Analyze);
        assert!(analyze().is_err());

        let executable = root.join("node_modules/eslint/bin/eslint.js");
        std::fs::create_dir_all(executable.parent().unwrap()).unwrap();
        std::fs::write(&executable, "").unwrap();
        let plan = analyze().unwrap();
        assert_eq!(plan.cwd, directory);
        assert_eq!(plan.argv, ["node", executable.to_str().unwrap(), "--no-fix", "--no-cache", "."]);
        let input = plan.input.unwrap();
        assert_eq!((input.flag, input.filename), ("--format", "hickory-eslint.cjs"));
        std::fs::write(root.join(manifest), "{ }").unwrap();
        assert!(analyze().is_err());
    }

    #[test]
    fn npm_audit_binds_the_locked_workspace_member() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("packages/with spaces/package.json");
        let member = root.join(manifest.parent().unwrap());
        std::fs::create_dir_all(&member).unwrap();
        std::fs::write(root.join("package.json"), r#"{"workspaces":["packages/*"]}"#).unwrap();
        std::fs::write(root.join(manifest), r#"{"name":"member","dependencies":{"example":"1.0.0"}}"#).unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        let choice = reading.analyze_configurations.as_ref().unwrap().iter()
            .find(|choice| choice.configuration == "Package vulnerabilities").unwrap();
        let plan = || project_members_build_operation(&root, manifest, &reading.manifest_hash,
            Some(choice), ProjectBuildOperation::Analyze);
        assert!(plan().is_err());
        let lock = r#"{"lockfileVersion":3,"packages":{"":{},"packages/with spaces":{"name":"member",
            "dependencies":{"example":"1.0.0"}},"node_modules/example":{"version":"1.0.0"}}}"#;
        std::fs::write(root.join("package-lock.json"), lock).unwrap();
        let result = plan().unwrap();
        assert_eq!(result.cwd, root);
        assert_eq!(result.argv, ["npm", "audit", "--prefix", root.to_str().unwrap(), "--global=false",
            "--ignore-scripts", "--workspace", member.to_str().unwrap(), "--include-workspace-root=false",
            "--package-lock=true", "--package-lock-only", "--include=dev", "--include=optional", "--include=peer"]);
        assert_eq!(std::fs::read_to_string(root.join("package-lock.json")).unwrap(), lock);
        std::fs::write(root.join("npm-shrinkwrap.json"), "{}").unwrap();
        assert!(plan().is_err());
    }

    #[test]
    fn eslint_analysis_reads_ranges_and_positioned_parser_errors() {
        let base = std::env::current_dir().unwrap();
        let first = base.join("first file.ts");
        let second = base.join("another.js");
        let rows = [
            serde_json::json!({"path":first,"line":1,"column":22,"endLine":1,"endColumn":29,
                "severity":2,"message":"Undefined name","ruleId":"@typescript-eslint/example"}),
            serde_json::json!({"path":second,"line":5,"column":3,"severity":2,
                "message":"Parsing error: Unexpected token","ruleId":null}),
            serde_json::json!({"path":"relative.ts","line":5,"column":3,"severity":1,"message":"Unbound source"}),
        ];
        let output = format!("Unrelated configuration output\nESLint: {}\nESLint: {}\nESLint: {}",
            rows[0], rows[1], rows[2]);
        let rows = project_build_diagnostics(Path::new("package.json"), &output).unwrap();
        assert_eq!(rows.len(), 2);
        assert_eq!((&*rows[0].path, rows[0].column, &*rows[0].code), (first.to_str().unwrap(), 22, "@typescript-eslint/example"));
        assert_eq!(rows[0].column_unit, BuildColumnUnit::Utf16);
        assert_eq!(rows[0].end, Some(BuildDiagnosticEnd::Position { line: 1, column: 29 }));
        assert_eq!((&*rows[1].path, &*rows[1].code), (second.to_str().unwrap(), ""));
        assert!(rows[1].end.is_none());
    }

    #[test]
    fn node_test_uses_the_saved_script_and_workspace_package() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("packages/with spaces/package.json");
        let directory = root.join(manifest.parent().unwrap());
        std::fs::create_dir_all(&directory).unwrap();
        std::fs::write(root.join("package.json"),
            r#"{"name":"root","packageManager":"npm@11.0.0","workspaces":["packages/*"]}"#).unwrap();
        let source = r#"{"name":"fixture","scripts":{"test":"node --test"}}"#;
        std::fs::write(root.join(manifest), source).unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        assert!(reading.can_test && !reading.can_build && !reading.can_pack);
        let test = |hash| project_members_build_operation(&root, manifest, hash, None, ProjectBuildOperation::Test);
        let plan = test(&reading.manifest_hash).unwrap();
        assert_eq!(plan.cwd, root);
        assert_eq!(plan.argv, ["npm", "--global=false", "--workspace", directory.to_str().unwrap(),
            "--include-workspace-root=false", "run", "test"]);
        assert!(!project_membership(&root, Path::new("package.json")).unwrap().can_test);
        std::fs::write(root.join(manifest), source.replace("node --test", " ")).unwrap();
        assert!(!project_membership(&root, manifest).unwrap().can_test);
        assert!(test(&reading.manifest_hash).is_err());
    }

    #[test]
    fn package_coverage_requires_one_runner_and_preserves_custom_test_scripts() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("nested/package.json");
        std::fs::create_dir(root.join("nested")).unwrap();
        let cases = [
            (r#"{"devDependencies":{"vitest":"3"}}"#, false, true),
            (r#"{"dependencies":{"jest":"29"},"scripts":{"test":"jest"}}"#, true, true),
            (r#"{"devDependencies":{"vitest":"3"},"scripts":{"test":"vitest run"}}"#, true, true),
            (r#"{"devDependencies":{"vitest":"3","jest":"29"}}"#, false, false),
            (r#"{"devDependencies":{"jest":"29"},"scripts":{"test":"jest --config custom.js"}}"#, true, false),
            (r#"{"devDependencies":{"vitest":"3"},"scripts":{"pretest":"node setup","test":"vitest"}}"#, true, false),
            (r#"{"scripts":{"test":"node --test"}}"#, true, false),
        ];
        for (source, test, coverage) in cases {
            std::fs::write(root.join(manifest), source).unwrap();
            let reading = project_membership(&root, manifest).unwrap();
            assert_eq!(reading.can_test, test, "{source}");
            assert_eq!(reading.coverage, coverage.then_some(ProjectCoverageTarget {
                path: "nested".into(),
                language: "typescript",
            }), "{source}");
        }
    }

    #[test]
    fn node_test_honors_package_manager_and_rejects_conflicting_locks() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("package.json");
        for manager in ["pnpm", "yarn", "bun"] {
            let source = format!(r#"{{"packageManager":"{manager}@1.0.0","scripts":{{"test":"node --test"}}}}"#);
            std::fs::write(root.join(manifest), source).unwrap();
            let reading = project_membership(&root, manifest).unwrap();
            let test = || project_members_build_operation(&root, manifest, &reading.manifest_hash, None, ProjectBuildOperation::Test);
            let plan = test().unwrap();
            assert_eq!(plan.cwd, root);
            assert_eq!(plan.argv, [manager, "run", "test"]);
            std::fs::write(root.join("package-lock.json"), "{}").unwrap();
            assert!(test().is_err());
            std::fs::remove_file(root.join("package-lock.json")).unwrap();
        }
    }

    #[test]
    fn npm_pack_offers_artifact_only_commands_for_one_saved_workspace_member() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("packages/a/package.json");
        let member = root.join("packages/a");
        std::fs::create_dir_all(&member).unwrap();
        std::fs::write(root.join("package.json"),
            r#"{"name":"root","packageManager":"npm@11.0.0","workspaces":["packages/*"]}"#).unwrap();
        let source = r#"{"name":"@fixture/a","version":"1.2.3"}"#;
        std::fs::write(root.join(manifest), source).unwrap();
        let reading = project_membership(&root, manifest).unwrap();
        assert!(!reading.can_build && reading.can_pack);
        assert!(project_members_build(&root, manifest, &reading.manifest_hash, None).is_err());
        let pack = |hash: &str| project_members_build_operation(&root, manifest, hash, None, ProjectBuildOperation::Pack);
        let plan = pack(&reading.manifest_hash).unwrap();
        assert_eq!(plan.cwd, root);
        assert_eq!(&plan.argv[6..], ["--pack-destination", member.to_str().unwrap(), "--workspace",
            member.to_str().unwrap(), "--include-workspace-root=false"]);
        std::fs::write(root.join("package.json"),
            r#"{"name":"root","packageManager":"pnpm@10.0.0","workspaces":["packages/*"]}"#).unwrap();
        std::fs::write(root.join("pnpm-workspace.yaml"), "packages: ['packages/*']\n").unwrap();
        assert!(pack(&reading.manifest_hash).is_err());
        std::fs::write(root.join(manifest), r#"{"name":"@fixture/a"}"#).unwrap();
        assert!(!project_membership(&root, manifest).unwrap().can_pack);
        assert!(pack(&reading.manifest_hash).is_err());
    }


    #[test]
    fn typescript_membership_edit_preserves_jsonc_and_refuses_cycles() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let manifest = Path::new("apps/jsconfig.json");
        let reference = "lib & tools/tsconfig.build.json";
        for folder in ["apps", "lib & tools", "keep"] {
            std::fs::create_dir(root.join(folder)).unwrap();
        }
        let source = concat!(
            "\u{feff}// keep header\r\n",
            "{\r\n",
            "  \"references\": [\r\n",
            "    {\"path\": \"../keep\"}, // keep this dependency\r\n",
            "  ],\r\n",
            "  \"compilerOptions\": {\"outDir\": \"build//keep\"},\r\n",
            "} // keep footer",
        );
        std::fs::write(root.join(manifest), source).unwrap();
        std::fs::write(root.join("keep/tsconfig.json"), "{}").unwrap();
        std::fs::write(root.join(reference), r#"{"references":[{"path":"../apps/jsconfig.json"}]}"#).unwrap();
        let read = project_membership(root, manifest).unwrap();
        assert!(read.can_edit_members);
        assert!(project_membership_edit(root, manifest, &read.manifest_hash, reference, ProjectMemberOperation::Add)
            .unwrap_err().to_string().contains("project cycle"));
        std::fs::write(root.join(reference), r#"{"compilerOptions":{"composite":true}}"#).unwrap();
        let (before, added) = project_membership_edit(root, manifest, &read.manifest_hash, reference,
            ProjectMemberOperation::Add).unwrap();
        assert_eq!(before, source);
        assert_eq!(added, source.replace("  ],", "    {\"path\": \"../lib & tools/tsconfig.build.json\"},\r\n  ],"));
        assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
        std::fs::write(root.join(manifest), &added).unwrap();
        assert!(project_membership_edit(root, manifest, &read.manifest_hash, reference, ProjectMemberOperation::Remove).is_err());
        let updated = project_membership(root, manifest).unwrap();
        assert_eq!(updated.members, ["keep/tsconfig.json", reference]);
        std::fs::remove_file(root.join(reference)).unwrap();
        let (_, removed) = project_membership_edit(root, manifest, &updated.manifest_hash, reference,
            ProjectMemberOperation::Remove).unwrap();
        assert_eq!(removed, source.replace("  ],", "    \r\n  ],"));
        assert!(root.join("keep/tsconfig.json").is_file());

        for empty in ["{}", r#"{"files":[]}"#, r#"{"references":[/* keep */]}"#] {
            std::fs::write(root.join(manifest), empty).unwrap();
            std::fs::write(root.join(reference), "{}").unwrap();
            let saved = project_membership(root, manifest).unwrap();
            let (_, after) = project_membership_edit(root, manifest, &saved.manifest_hash, reference,
                ProjectMemberOperation::Add).unwrap();
            assert_eq!(typescript_references(&after).unwrap(), [format!("../{reference}")]);
            if empty.contains("/* keep */") { assert!(after.contains("/* keep */")); }
        }
    }

    #[test]
    fn typescript_project_build_routes_named_configs_and_checks_saved_references() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let selected = Path::new("tsconfig.build.json");
        let source = r#"{
          // Paths may name a folder or a config.
          "references": [{ "path": "lib" }, { "path": "./tools/compile.json" },],
          "files": [],
        }"#;
        for (path, text) in [(selected, source), (Path::new("lib/tsconfig.json"), "{}"),
            (Path::new("tools/compile.json"), "{}")] {
            let path = root.join(path);
            std::fs::create_dir_all(path.parent().unwrap()).unwrap();
            std::fs::write(path, text).unwrap();
        }
        assert!(has_project_members(Path::new("jsconfig.json")));
        assert!(!has_project_members(Path::new("README.md")));
        let reading = project_membership(&root, selected).unwrap();
        assert_eq!(reading.members, ["lib/tsconfig.json", "tools/compile.json"]);
        let compiler = root.join("node_modules/typescript/bin/tsc");
        std::fs::create_dir_all(compiler.parent().unwrap()).unwrap();
        std::fs::write(&compiler, "").unwrap();
        let plan = project_members_build(&root, selected, &reading.manifest_hash, None).unwrap();
        assert_eq!(plan.cwd, root);
        assert_eq!(plan.argv, ["node", compiler.to_str().unwrap(), "--build",
            root.join(selected).to_str().unwrap(), "--pretty", "false"]);
        assert!(reading.can_clean && reading.can_rebuild);
        let operation = |operation| project_members_build_operation(&root, selected, &reading.manifest_hash, None, operation);
        for (action, flag) in [(ProjectBuildOperation::Clean, "--clean"), (ProjectBuildOperation::Rebuild, "--force")] {
            let selected = operation(action).unwrap();
            assert_eq!(selected.cwd, plan.cwd);
            assert_eq!(selected.argv.strip_suffix(&[flag.to_owned()]).unwrap(), plan.argv);
        }
        std::fs::write(root.join("lib/tsconfig.json"), r#"{"references":[{"path":"../../outside"}]}"#).unwrap();
        for action in [ProjectBuildOperation::Build, ProjectBuildOperation::Clean, ProjectBuildOperation::Rebuild] {
            assert!(operation(action).is_err());
        }
        std::fs::write(root.join(selected), "{}").unwrap();
        for action in [ProjectBuildOperation::Build, ProjectBuildOperation::Clean, ProjectBuildOperation::Rebuild] {
            assert!(operation(action).is_err());
        }
        assert!(project_members(&root, selected).unwrap().is_empty());
        let reading = project_membership(&root, selected).unwrap();
        assert!(reading.can_build);
        assert!(project_members_build(&root, selected, &reading.manifest_hash, None).is_ok());
    }

    #[test]
    fn typescript_project_build_parses_readable_compiler_errors() {
        let record = "with spaces/app.ts(2,18): error TS2322: Type 'number' is not assignable to type 'string'.";
        let output = format!("{record}\r\n{record}\nerror TS18003: No inputs");
        let reports = project_build_diagnostics(Path::new("tsconfig.build.json"), &output).unwrap();
        assert_eq!(reports.len(), 1);
        assert_eq!((&*reports[0].path, reports[0].line, reports[0].column, &*reports[0].code),
            ("with spaces/app.ts", 2, 18, "TS2322"));
        assert_eq!(reports[0].column_unit, BuildColumnUnit::Utf16);
    }


    #[test]
    fn npm_restore_targets_the_saved_root_and_refuses_other_managers_and_members() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("project with spaces/package.json");
        let dir = root.join(manifest.parent().unwrap());
        std::fs::create_dir_all(dir.join("modules/member")).unwrap();
        let source = r#"{"packageManager":"npm@11.0.0","workspaces":["modules/*"]}"#;
        std::fs::write(root.join(manifest), source).unwrap();
        let inventory = project_packages(&root, manifest).unwrap();
        assert!(inventory.can_restore);
        let ManifestCommand { cwd, argv, .. } = project_package_restore(&root, manifest, &inventory.manifest_hash).unwrap();
        assert_eq!(cwd, dir);
        assert_eq!(argv, ["npm", "install", "--prefix", dir.to_str().unwrap(), "--global=false",
                          "--ignore-scripts", "--no-audit", "--no-fund"]);
        assert!(!dir.join("package-lock.json").exists());
        let member = manifest.parent().unwrap().join("modules/member/package.json");
        std::fs::write(root.join(&member), r#"{"name":"member","packageManager":"npm@11.0.0"}"#).unwrap();
        assert!(!project_packages(&root, &member).unwrap().can_restore);
        std::fs::write(dir.join("pnpm-lock.yaml"), "").unwrap();
        assert!(!project_packages(&root, manifest).unwrap().can_restore);
        assert!(project_package_restore(&root, manifest, &inventory.manifest_hash).is_err());
        std::fs::remove_file(dir.join("pnpm-lock.yaml")).unwrap();
        std::fs::write(root.join(manifest), "{}").unwrap();
        assert!(project_package_restore(&root, manifest, &inventory.manifest_hash).is_err());
    }

    #[test]
    fn npm_update_check_targets_the_member_and_refuses_conflicting_manager_evidence() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path().canonicalize().unwrap();
        let manifest = Path::new("package.json");
        let member = Path::new("packages/with spaces/package.json");
        let member_path = root.join(member);
        let source = r#"{"packageManager":"npm@11.0.0","workspaces":["packages/*"]}"#;
        std::fs::create_dir_all(member_path.parent().unwrap()).unwrap();
        std::fs::write(root.join(manifest), source).unwrap();
        std::fs::write(&member_path, r#"{"name":"member"}"#).unwrap();
        let reading = project_packages(&root, member).unwrap();
        assert!(reading.can_check_updates && reading.can_read_updates);
        let (report, provider) = project_package_update_report(&root, member, &reading.manifest_hash).unwrap();
        assert_eq!(report.cwd, root);
        assert_eq!(provider.updates_exit_code, Some(1));
        assert_eq!(&report.argv[report.argv.len()-6..], ["--workspace",
            member_path.parent().unwrap().to_str().unwrap(), "--include-workspace-root=false",
            "--json", "--long", "--all=false"]);
        let command = project_package_check_updates(&root, member, &reading.manifest_hash).unwrap();
        assert_eq!(command.cwd, root);
        assert_eq!(command.argv, ["npm", "outdated", "--prefix", root.to_str().unwrap(), "--global=false",
            "--ignore-scripts", "--workspace", member_path.parent().unwrap().to_str().unwrap(),
            "--include-workspace-root=false"]);
        let root_reading = project_packages(&root, manifest).unwrap();
        let command = project_package_check_updates(&root, manifest, &root_reading.manifest_hash).unwrap();
        assert_eq!(command.argv.last().unwrap(), "--workspaces=false");
        std::fs::write(root.join("pnpm-lock.yaml"), "").unwrap();
        assert!(!project_packages(&root, member).unwrap().can_check_updates);
        assert!(project_package_check_updates(&root, member, &reading.manifest_hash).is_err());
        std::fs::remove_file(root.join("pnpm-lock.yaml")).unwrap();
        std::fs::write(member_path, r#"{"name":"changed"}"#).unwrap();
        assert!(project_package_check_updates(&root, member, &reading.manifest_hash).is_err());
    }

    #[test]
    fn npm_structured_updates_scope_hoisted_rows_and_reject_error_envelopes() {
        let cwd = Path::new("repo");
        let member = cwd.join("packages/member/package.json");
        let output = br#"{
            "shared": [
                {"current":"1.0.0","latest":"2.0.0","type":"dependencies","dependedByLocation":""},
                {"current":"1.0.0","latest":"3.0.0","type":"dependencies","dependedByLocation":"packages/member"}
            ],
            "absent": {"latest":"1.0.0","type":"dependencies","dependedByLocation":"packages/member"},
            "alias:real@^1": {"latest":"2.0.0","type":"dependencies","dependedByLocation":"packages/member"}
        }"#;
        let rows = read_npm_update_report(&member, cwd, output).unwrap();
        assert_eq!(rows.len(), 2);
        assert_eq!(rows[0].resolved, "Not installed");
        assert_eq!(rows[1].name, "shared");
        assert_eq!(rows[1].latest, "3.0.0");
        assert!(rows[1].case_sensitive_name);
        let rows = read_npm_update_report(&cwd.join("package.json"), cwd, output).unwrap();
        assert_eq!(rows.len(), 1);
        assert_eq!(rows[0].latest, "2.0.0");
        assert!(read_npm_update_report(&member, cwd, br#"{"error":{"code":"E500"}}"#).is_err());
        assert!(read_npm_update_report(&member, cwd, b"{}").unwrap().is_empty());
    }

    #[test]
    fn npm_update_reviews_follow_the_saved_declaration_scope() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let manifest = Path::new("package.json");
        let source = r#"{"packageManager":"npm@11.0.0",
            "dependencies":{"shared":"^1","already":"2.0.0"},
            "devDependencies":{"dev":"^1","shared":"^1","wrong-group":"^1"},
            "optionalDependencies":{"optional":"^1"},
            "peerDependencies":{"peer":"^1"}}"#;
        std::fs::write(root.join(manifest), source).unwrap();
        let reading = project_packages(root, manifest).unwrap();
        let (_, provider) = project_package_update_report(root, manifest, &reading.manifest_hash).unwrap();
        let output = br#"{
            "dev":{"latest":"2.0.0","type":"devDependencies","dependedByLocation":""},
            "optional":{"latest":"2.0.0","type":"optionalDependencies","dependedByLocation":""},
            "peer":{"latest":"2.0.0","type":"peerDependencies","dependedByLocation":""},
            "shared":{"latest":"2.0.0","type":"dependencies","dependedByLocation":""},
            "wrong-group":{"latest":"2.0.0","type":"dependencies","dependedByLocation":""},
            "already":{"latest":"2.0.0","type":"dependencies","dependedByLocation":""}
        }"#;
        let mut updates = read_npm_update_report(&root.join(manifest), root, output).unwrap();
        resolve_package_update_reviews(root, manifest, &reading.manifest_hash, provider, &mut updates).unwrap();
        let review_names = updates.iter().filter_map(|update| update.review_name.as_deref()).collect::<Vec<_>>();
        assert_eq!(review_names, ["dev", "optional", "peer"]);
        let (_, proposal) = project_package_edit(root, manifest, &reading.manifest_hash,
            &PackageEdit::Set { name: review_names[0].into(), version: "2.0.0".into() }).unwrap();
        assert_eq!(proposal, source.replace("\"dev\":\"^1\"", "\"dev\":\"2.0.0\""));
        std::fs::write(root.join(manifest), format!("{source}\n")).unwrap();
        assert!(resolve_package_update_reviews(root, manifest, &reading.manifest_hash, provider, &mut updates).is_err());
    }

    #[test]
    fn npm_edits_preserve_other_bytes_and_refuse_ambiguous_names() {
        let manifest = Path::new("package.json");
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let source = "{\r\n  \"scripts\": { \"test\": \"node test.js\" },\r\n  \"devDependencies\": { \"escaped\\u002dname\": \"^1\", \"other\": \"2\" }\r\n}\r\n";
        std::fs::write(root.join(manifest), source).unwrap();
        let inventory = project_packages(root, manifest).unwrap();
        assert!(inventory.can_edit);
        let set = |name: &str, version: &str| PackageEdit::Set { name: name.into(), version: version.into() };
        let (before, after) = project_package_edit(root, manifest, &inventory.manifest_hash, &set("escaped-name", "^3")).unwrap();
        assert_eq!(before, source);
        assert_eq!(after, source.replace("\"^1\"", "\"^3\""));
        let remove = PackageEdit::Remove { name: "escaped-name".into() };
        let (_, after) = project_package_edit(root, manifest, &inventory.manifest_hash, &remove).unwrap();
        assert_eq!(after, source.replace("\"escaped\\u002dname\": \"^1\", ", ""));
        let (_, after) = project_package_edit(root, manifest, &inventory.manifest_hash, &set("@scope/new", "npm:existing@^2")).unwrap();
        assert_eq!(after, source.replace(" }\r\n}", " },\r\n  \"dependencies\": {\"@scope/new\": \"npm:existing@^2\"}\r\n}"));
        assert_eq!(std::fs::read_to_string(root.join(manifest)).unwrap(), source);
        let ambiguous = r#"{"dependencies":{"same":"1"},"optionalDependencies":{"same":"2"}}"#;
        assert!(edit_npm_dependency(root, manifest, ambiguous, &set("same", "3")).is_err());
        let duplicate = r#"{"dependencies":{"a":"1","\u0061":"2"}}"#;
        assert!(edit_npm_dependency(root, manifest, duplicate, &set("a", "3")).is_err());
    }

    #[test]
    fn npm_graph_follows_saved_workspace_links_and_peer_placement() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let manifest = Path::new("package.json");
        std::fs::write(root.join(manifest), r#"{"dependencies":{"library":"*","consumer":"*"}}"#).unwrap();
        std::fs::write(root.join("package-lock.json"), r#"{"lockfileVersion":3,"packages":{
            "":{"dependencies":{"library":"*","consumer":"*"}},
            "node_modules/library":{"link":true,"resolved":"packages/library"},
            "packages/library":{"version":"1","dependencies":{"helper":"*","outside":"*"}},
            "packages/library/node_modules/helper":{"version":"2"},
            "packages/library/node_modules/outside":{"link":true,"resolved":"../private"},
            "../private":{"version":"9"},
            "node_modules/helper":{"version":"3"},
            "node_modules/consumer":{"version":"1","peerDependencies":{"helper":"3","missing":"*"}},
            "node_modules/consumer/node_modules/helper":{"version":"4"}
        }}"#).unwrap();
        let reading = project_packages(root, manifest).unwrap();
        let Some(PackageRestoreReading::Available { packages, .. }) = reading.restore else { panic!("missing graph") };
        let rows: std::collections::HashMap<_, _> = packages.iter().map(|row| (row.source.as_deref().unwrap(), row)).collect();
        let library = rows["node_modules/library"].dependencies.as_ref().unwrap();
        assert_eq!(library[0].source.as_deref(), Some("packages/library/node_modules/helper"));
        assert_eq!(library[1].version, None);
        let consumer = rows["node_modules/consumer"].dependencies.as_ref().unwrap();
        assert_eq!(consumer[0].source.as_deref(), Some("node_modules/helper"));
        assert_eq!(consumer[0].requirement.as_deref(), Some("3"));
        assert_eq!(consumer[1].version, None);
        assert_eq!(rows.len(), 4);
    }

    #[test]
    fn npm_member_packages_follow_nested_installations_and_refuse_stale_locks() {
        let fixture = tempfile::tempdir().unwrap();
        let root = fixture.path();
        let manifest = Path::new("apps/web/package.json");
        std::fs::create_dir_all(root.join(manifest.parent().unwrap())).unwrap();
        std::fs::write(root.join(manifest), r#"{"dependencies":{"parent":"^1","@scope/child":"2"},"devDependencies":{"other":"2"}}"#).unwrap();
        let lock = r#"{"lockfileVersion":3,"packages":{"":{},
            "apps/web":{"dependencies":{"parent":"^1","@scope/child":"2"},"devDependencies":{"other":"2"}},
            "node_modules/parent":{"version":"1","dependencies":{"@scope/child":"1","missing":"2"}},
            "node_modules/parent/node_modules/@scope/child":{"version":"1"},
            "node_modules/@scope/child":{"version":"2"},
            "node_modules/other":{"version":"2"}}}"#;
        std::fs::write(root.join("package-lock.json"), lock).unwrap();
        let inventory = project_packages(root, manifest).unwrap();
        assert!(!inventory.can_restore);
        assert!(inventory.can_edit);
        assert_eq!(inventory.packages.iter().find(|row| row.name == "other").unwrap().conditions, ["Development"]);
        let Some(PackageRestoreReading::Available { source, packages }) = inventory.restore else { panic!("missing npm graph") };
        assert_eq!(source, "package-lock.json");
        assert_eq!(packages.len(), 4);
        let classification = |source| packages.iter().find(|row| row.source.as_deref() == Some(source)).unwrap().direct;
        assert_eq!(classification("node_modules/parent"), Some(true));
        assert_eq!(classification("node_modules/other"), Some(true));
        assert_eq!(classification("node_modules/@scope/child"), Some(true));
        assert_eq!(classification("node_modules/parent/node_modules/@scope/child"), Some(false));
        let edges = packages.iter().find(|row| row.name == "parent").unwrap().dependencies.as_ref().unwrap();
        assert_eq!(edges[0].version.as_deref(), Some("1"));
        assert_eq!(edges[0].source.as_deref(), Some("node_modules/parent/node_modules/@scope/child"));
        assert_eq!(edges[1].version, None);
        std::fs::write(root.join(manifest), r#"{"dependencies":{"parent":"^3"}}"#).unwrap();
        let changed = project_packages(root, manifest).unwrap();
        assert_eq!(changed.packages[0].requirement.as_deref(), Some("^3"));
        assert!(matches!(changed.restore, Some(PackageRestoreReading::Unavailable { .. })));
        assert_eq!(std::fs::read_to_string(root.join("package-lock.json")).unwrap(), lock);
    }
}
</storycode:copy>

<storycode:file path="crates/hick-plugins/src/languages/typescript.rs"><storycode:paste select="#typescript-relative-imports"/><storycode:paste select="#f-1d2ae9a2e366-PLUGIN"/><storycode:paste select="#f-1d2ae9a2e366-test_command"/><storycode:paste select="#f-9905078fa456-strip_jsonc"/><storycode:paste select="#npm-package-reading"/><storycode:paste select="#npm-package-edit"/><storycode:paste select="#npm-package-reading-tests"/></storycode:file>

</storycode:doc>
