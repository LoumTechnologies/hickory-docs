<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/go.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-9b16480d1289"></a>
## `crates/hick-plugins/src/languages/go.rs`

<a id="f-9b16480d1289-PLUGIN"></a>
### `PLUGIN`

<storycode:copy id="f-9b16480d1289-PLUGIN">
use super::{dap, dap_install, lsp};
use crate::*;
pub static PLUGIN: Plugin = Plugin {
    id: "go",
    languages: &["go"],
    interfaces: &[
        Interface::Project {
            markers: &["go.mod", "go.work"],
        },
        Interface::ProjectPackages {
            extensions: &[],
            file_names: &["go.mod"],
            read: go_module_declarations,
            read_restore: |_| None,
            restore_command: go_module_download,
            shared_versions: None,
            edit: Some(edit_go_requirement),
        },
        Interface::TypedClient {
            languages: &["go"],
            target: crate::typed_client::emit::Target::Go,
        },
        Interface::TestRunner {
            debug: None,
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

#[derive(Default)]
struct GoManifest {
    module: bool,
    requirements: Vec<GoRequirement>,
    replacements: std::collections::HashMap<(String, Option<String>), String>,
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
                anyhow::ensure!(args.len() == 1 && !manifest.module, "Invalid Go module declaration");
                manifest.module = true;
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
    anyhow::ensure!(block.is_none() && manifest.module, "Expected a complete Go module manifest");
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

### Download modules for the inspected Go manifest

The standalone module action runs Go in the module directory and passes the
inspected manifest as an explicit argument. Go rejects that flag in
workspace mode, so an inherited workspace setting cannot silently redirect
the download. Skip directories with an enclosing go.work. The module cache
and adjacent checksum file can change as part of the explicit Terminal action.

<storycode:copy id="go-package-download">
fn go_module_download(_: &Path, manifest: &Path, _: &str)
    -> anyhow::Result<Option<(std::path::PathBuf, Vec<String>)>>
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
    Ok(Some((cwd.to_owned(), vec!["go".into(), "mod".into(), "download".into(), format!("-modfile={manifest}")])))
}
</storycode:copy>

The fixture combines quoted paths, a local replacement with spaces, a
version-specific replacement and a CRLF file. It checks exact proposed
bytes and verifies that both a stale hash and an ambiguous edit are refused.

<storycode:copy id="go-package-tests">
#[cfg(test)]
mod go_package_tests {
    use super::*;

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
        let (folder, argv) = project_package_restore(&root, manifest, &reading.manifest_hash).unwrap();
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

<storycode:file path="crates/hick-plugins/src/languages/go.rs"><storycode:paste select="#f-9b16480d1289-PLUGIN"/><storycode:paste select="#f-9b16480d1289-test_command"/><storycode:paste select="#go-package-reading"/><storycode:paste select="#go-package-edit"/><storycode:paste select="#go-package-download"/><storycode:paste select="#go-package-tests"/></storycode:file>

</storycode:doc>
