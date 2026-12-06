<storycode:doc xmlns:storycode="http://www.hickorydocs.com/1.0">
# Maintain crates/hick-plugins/src/languages/mod.rs

For: maintainers changing this mechanism and reviewing the contracts that depend on it.

This page owns the output construction and the explained fragments below. Source-comment explanations retain their original evidentiary limits; the explanation review ledger lists gaps.

<a id="output-0786fc45b7c7"></a>
## `crates/hick-plugins/src/languages/mod.rs`

<a id="f-0786fc45b7c7-c"></a>
### `c`

<storycode:copy id="f-0786fc45b7c7-c">
mod c;
</storycode:copy>
<a id="f-0786fc45b7c7-cpp"></a>
### `cpp`

<storycode:copy id="f-0786fc45b7c7-cpp">
mod cpp;
</storycode:copy>
<a id="f-0786fc45b7c7-css"></a>
### `css`

<storycode:copy id="f-0786fc45b7c7-css">
mod css;
</storycode:copy>
<a id="f-0786fc45b7c7-dap"></a>
### `dap`

<storycode:copy id="f-0786fc45b7c7-dap">
mod dap;
</storycode:copy>
<a id="f-0786fc45b7c7-dap_install"></a>
### `dap_install`

<storycode:copy id="f-0786fc45b7c7-dap_install">
mod dap_install;
</storycode:copy>
<a id="f-0786fc45b7c7-dart"></a>
### `dart`

<storycode:copy id="f-0786fc45b7c7-dart">
mod dart;
</storycode:copy>
<a id="f-0786fc45b7c7-dockerfile"></a>
### `dockerfile`

<storycode:copy id="f-0786fc45b7c7-dockerfile">
mod dockerfile;
</storycode:copy>
<a id="f-0786fc45b7c7-elixir"></a>
### `elixir`

<storycode:copy id="f-0786fc45b7c7-elixir">
mod elixir;
</storycode:copy>
<a id="f-0786fc45b7c7-fsharp"></a>
### `fsharp`

<storycode:copy id="f-0786fc45b7c7-fsharp">
pub(crate) mod fsharp;
</storycode:copy>
<a id="f-0786fc45b7c7-go"></a>
### `go`

<storycode:copy id="f-0786fc45b7c7-go">
mod go;
</storycode:copy>
<a id="f-0786fc45b7c7-groovy"></a>
### `groovy`

<storycode:copy id="f-0786fc45b7c7-groovy">
mod groovy;
</storycode:copy>
<a id="f-0786fc45b7c7-haskell"></a>
### `haskell`

<storycode:copy id="f-0786fc45b7c7-haskell">
mod haskell;
</storycode:copy>
<a id="f-0786fc45b7c7-html"></a>
### `html`

<storycode:copy id="f-0786fc45b7c7-html">
mod html;
</storycode:copy>
<a id="f-0786fc45b7c7-index_install"></a>
### `index_install`

<storycode:copy id="f-0786fc45b7c7-index_install">
mod index_install;
</storycode:copy>
<a id="f-0786fc45b7c7-java"></a>
### `java`

<storycode:copy id="f-0786fc45b7c7-java">
mod java;
</storycode:copy>
<a id="f-0786fc45b7c7-json"></a>
### `json`

<storycode:copy id="f-0786fc45b7c7-json">
mod json;
</storycode:copy>
<a id="f-0786fc45b7c7-kotlin"></a>
### `kotlin`

<storycode:copy id="f-0786fc45b7c7-kotlin">
mod kotlin;
</storycode:copy>
<a id="f-0786fc45b7c7-lsp"></a>
### `lsp`

<storycode:copy id="f-0786fc45b7c7-lsp">
mod lsp;
</storycode:copy>
<a id="f-0786fc45b7c7-lsp_install"></a>
### `lsp_install`

<storycode:copy id="f-0786fc45b7c7-lsp_install">
mod lsp_install;
</storycode:copy>
<a id="f-0786fc45b7c7-lua"></a>
### `lua`

<storycode:copy id="f-0786fc45b7c7-lua">
mod lua;
</storycode:copy>
<a id="f-0786fc45b7c7-markdown"></a>
### `markdown`

<storycode:copy id="f-0786fc45b7c7-markdown">
mod markdown;
</storycode:copy>
<a id="f-0786fc45b7c7-nix"></a>
### `nix`

<storycode:copy id="f-0786fc45b7c7-nix">
mod nix;
</storycode:copy>
<a id="f-0786fc45b7c7-php"></a>
### `php`

<storycode:copy id="f-0786fc45b7c7-php">
pub(crate) mod php;
</storycode:copy>
<a id="f-0786fc45b7c7-python"></a>
### `python`

<storycode:copy id="f-0786fc45b7c7-python">
mod python;
</storycode:copy>
<a id="f-0786fc45b7c7-r"></a>
### `r`

<storycode:copy id="f-0786fc45b7c7-r">
mod r;
</storycode:copy>
<a id="f-0786fc45b7c7-react"></a>
### `react`

<storycode:copy id="f-0786fc45b7c7-react">
mod react;
</storycode:copy>
<a id="f-0786fc45b7c7-ruby"></a>
### `ruby`

<storycode:copy id="f-0786fc45b7c7-ruby">
mod ruby;
</storycode:copy>
<a id="f-0786fc45b7c7-rust"></a>
### `rust`

<storycode:copy id="f-0786fc45b7c7-rust">
mod rust;
</storycode:copy>
<a id="f-0786fc45b7c7-scala"></a>
### `scala`

<storycode:copy id="f-0786fc45b7c7-scala">
mod scala;
</storycode:copy>
<a id="f-0786fc45b7c7-shellscript"></a>
### `shellscript`

<storycode:copy id="f-0786fc45b7c7-shellscript">
mod shellscript;
</storycode:copy>
<a id="f-0786fc45b7c7-sql"></a>
### `sql`

<storycode:copy id="f-0786fc45b7c7-sql">
mod sql;
</storycode:copy>
<a id="f-0786fc45b7c7-swift"></a>
### `swift`

<storycode:copy id="f-0786fc45b7c7-swift">
mod swift;
</storycode:copy>
<a id="f-0786fc45b7c7-terraform"></a>
### `terraform`

<storycode:copy id="f-0786fc45b7c7-terraform">
mod terraform;
</storycode:copy>
<a id="f-0786fc45b7c7-toml"></a>
### `toml`

<storycode:copy id="f-0786fc45b7c7-toml">
mod toml;
</storycode:copy>
<a id="f-0786fc45b7c7-typescript"></a>
### `typescript`

<storycode:copy id="f-0786fc45b7c7-typescript">
mod typescript;
pub use typescript::{relative_ecmascript_imports, strip_jsonc};
</storycode:copy>
<a id="f-0786fc45b7c7-vb"></a>
### `vb`

<storycode:copy id="f-0786fc45b7c7-vb">
pub(crate) mod vb;
</storycode:copy>
<a id="f-0786fc45b7c7-xml"></a>
### `xml`

<storycode:copy id="f-0786fc45b7c7-xml">
mod xml;
</storycode:copy>
<a id="f-0786fc45b7c7-yaml"></a>
### `yaml`

<storycode:copy id="f-0786fc45b7c7-yaml">
mod yaml;
</storycode:copy>
<a id="f-0786fc45b7c7-zig"></a>
### `zig`

<storycode:copy id="f-0786fc45b7c7-zig">
mod zig;
</storycode:copy>
## Register LaTeX formula evaluation

LaTeX and Python share framing and numeric values through the same script.
They have separate plugin identities and formula interfaces, so registry
ownership and language discovery can distinguish their grammars.

<storycode:copy id="latex-formula-plugin">
static LATEX_FORMULA: crate::Plugin = crate::Plugin {
    id: "latex",
    languages: &["latex"],
    interfaces: &[crate::Interface::Formula(crate::FormulaBackend {
        language: "latex",
        aliases: &["latex", "tex"],
        file_name: "latex_backend.py",
        interpreters: &["python3", "python"],
        source: concat!("FORMULA_LANGUAGE = 'latex'\n", include_str!("python_backend.py")),
    })],
};
</storycode:copy>

<a id="f-0786fc45b7c7-PLUGINS"></a>
### `PLUGINS`

Gradle registers by settings filename across JVM languages. Its build
provider can coexist with Maven's separate POM provider.

<storycode:copy id="f-0786fc45b7c7-PLUGINS">
pub static PLUGINS: &[&crate::Plugin] = &[
    &rust::PLUGIN,
    &python::PLUGIN,
    &LATEX_FORMULA,
    &typescript::PLUGIN,
    &react::PLUGIN,
    &go::PLUGIN,
    &c::PLUGIN,
    &cpp::PLUGIN,
    &java::PLUGIN,
    &java::GRADLE_PLUGIN,
    &ruby::PLUGIN,
    &php::PLUGIN,
    &kotlin::PLUGIN,
    &swift::PLUGIN,
    &scala::PLUGIN,
    &elixir::PLUGIN,
    &haskell::PLUGIN,
    &lua::PLUGIN,
    &zig::PLUGIN,
    &nix::PLUGIN,
    &json::PLUGIN,
    &yaml::PLUGIN,
    &toml::PLUGIN,
    &html::PLUGIN,
    &css::PLUGIN,
    &markdown::PLUGIN,
    &sql::PLUGIN,
    &terraform::PLUGIN,
    &dockerfile::PLUGIN,
    &shellscript::PLUGIN,
    &shellscript::BATS_PLUGIN,
    &r::PLUGIN,
    &dart::PLUGIN,
    &xml::PLUGIN,
    &groovy::PLUGIN,
    &fsharp::PLUGIN,
    &vb::PLUGIN,
    &crate::csharp::PLUGIN,
];
</storycode:copy>

### Assemble `crates/hick-plugins/src/languages/mod.rs`

The selections below preserve the original byte order. Narrative reading order does not change the output.

<storycode:file path="crates/hick-plugins/src/languages/mod.rs"><storycode:paste select="#f-0786fc45b7c7-c"/><storycode:paste select="#f-0786fc45b7c7-cpp"/><storycode:paste select="#f-0786fc45b7c7-css"/><storycode:paste select="#f-0786fc45b7c7-dap"/><storycode:paste select="#f-0786fc45b7c7-dap_install"/><storycode:paste select="#f-0786fc45b7c7-dart"/><storycode:paste select="#f-0786fc45b7c7-dockerfile"/><storycode:paste select="#f-0786fc45b7c7-elixir"/><storycode:paste select="#f-0786fc45b7c7-fsharp"/><storycode:paste select="#f-0786fc45b7c7-go"/><storycode:paste select="#f-0786fc45b7c7-groovy"/><storycode:paste select="#f-0786fc45b7c7-haskell"/><storycode:paste select="#f-0786fc45b7c7-html"/><storycode:paste select="#f-0786fc45b7c7-index_install"/><storycode:paste select="#f-0786fc45b7c7-java"/><storycode:paste select="#f-0786fc45b7c7-json"/><storycode:paste select="#f-0786fc45b7c7-kotlin"/><storycode:paste select="#f-0786fc45b7c7-lsp"/><storycode:paste select="#f-0786fc45b7c7-lsp_install"/><storycode:paste select="#f-0786fc45b7c7-lua"/><storycode:paste select="#f-0786fc45b7c7-markdown"/><storycode:paste select="#f-0786fc45b7c7-nix"/><storycode:paste select="#f-0786fc45b7c7-php"/><storycode:paste select="#f-0786fc45b7c7-python"/><storycode:paste select="#f-0786fc45b7c7-r"/><storycode:paste select="#f-0786fc45b7c7-react"/><storycode:paste select="#f-0786fc45b7c7-ruby"/><storycode:paste select="#f-0786fc45b7c7-rust"/><storycode:paste select="#f-0786fc45b7c7-scala"/><storycode:paste select="#f-0786fc45b7c7-shellscript"/><storycode:paste select="#f-0786fc45b7c7-sql"/><storycode:paste select="#f-0786fc45b7c7-swift"/><storycode:paste select="#f-0786fc45b7c7-terraform"/><storycode:paste select="#f-0786fc45b7c7-toml"/><storycode:paste select="#f-0786fc45b7c7-typescript"/><storycode:paste select="#f-0786fc45b7c7-vb"/><storycode:paste select="#f-0786fc45b7c7-xml"/><storycode:paste select="#f-0786fc45b7c7-yaml"/><storycode:paste select="#f-0786fc45b7c7-zig"/><storycode:paste select="#latex-formula-plugin"/><storycode:paste select="#f-0786fc45b7c7-PLUGINS"/></storycode:file>

</storycode:doc>
