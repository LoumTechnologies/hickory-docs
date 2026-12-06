<book:doc xmlns:book="http://www.hickorydocs.com/1.0">
# crates/hick-plugins/Cargo.toml

For: maintainers changing this file and reviewers tracing the related behavioral requirements.

The typed JavaScript Run planner hashes the exact selected saved bytes with the existing SHA-256 dependency family before dispatching its native selector. This adds a package dependency edge, not a second hashing convention.

Edit this entry to change the generated file. It has one constructor. References below are navigation candidates; they do not establish semantic test coverage.


Captured SHA-256: `c1013a4e992af5968d9a8f7a90f86e3f8f436a8e6a6d950a5a2e2c4186b23458`.

<book:entry path="crates/hick-plugins/Cargo.toml">
[package]
name = "hick-plugins"
version = "0.1.0"
edition.workspace = true
publish.workspace = true
license.workspace = true

[dependencies]
tree-sitter = "0.25"
tree-sitter-python = "0.25"
tree-sitter-rust = "0.24"
tree-sitter-java = "0.23.5"
tree-sitter-c-sharp = "0.23.5"
tree-sitter-c = "0.24.2"
tree-sitter-cpp = "0.23.4"
tree-sitter-go = "0.25.0"
tree-sitter-ruby = "0.23.1"
tree-sitter-php = "0.24.2"
tree-sitter-lua = "0.5"
tree-sitter-kotlin-ng = "1.1.0"
tree-sitter-javascript = "0.25"
tree-sitter-typescript = "0.23"
anyhow = "1"
tokio = { version = "1", features = ["process", "io-util", "rt", "macros", "time", "sync"] }
serde_json = "1"
serde_yaml = "0.9"
sha2 = "0.10"
serde = { version = "1", features = ["derive"] }
graphql-parser = "0.4"
glob = "0.3"
roxmltree = "0.20"
regex-lite = "0.1"
toml = "0.5"
toml_edit = { version = "0.25", default-features = false, features = ["parse", "display"] }
semver = "1"
url = "2"
hick-project-env = { path = "../hick-project-env" }

[dev-dependencies]
tempfile = "3"
</book:entry>

</book:doc>
