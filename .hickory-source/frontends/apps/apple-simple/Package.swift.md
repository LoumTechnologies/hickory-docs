<ui:doc xmlns:ui="http://www.hickorydocs.com/1.0">
# Build the native comparison without changing the desktop host

For maintainers iterating on the equivalent Apple, Android and browser editor frontends.

A standalone Swift package builds the macOS app and focused model tests. The XcodeGen specification uses the same source files for iPhone and iPad. Keep build products outside the declared literate outputs.

To exercise the Rust workspace preview, build its C archive from the repository
root and opt in when building and launching the macOS SwiftPM target. The
ordinary build uses AppKit and needs no Rust archive.

```sh
cargo rustc --release --locked -p hick-editor --features ffi --lib --crate-type staticlib
HICKORY_RUST_EDITOR=1 swift run --package-path apps/apple-simple \
  --scratch-path target/apple-simple-spm -Xlinker -L"$PWD/target/release" HickorySimple
```

The preview uses the normal file tab, editable document buffer and guarded Save.
It styles parsed inline source and mounts tables and equations as their rows
enter the viewport. Measured inline equations reserve space within the prose
line. Moving the caret into an equation exposes its editable source.
Set `HICKORY_RUST_WRAP=1` when launching the preview to balance text within
each authored line. The viewport measures nearby lines as you scroll, and
continuation rows retain the source line's gutter entry. Recognized standalone
code files and fenced or literate code use a separator-aware policy and indent
continuations once source classification arrives.
The existing AppKit path serves the Agent editor. Native input, rich content and
IDE action coverage must be verified before enabling this path by default.

<ui:copy id="simple-fe680c5df3-0">
// swift-tools-version: 6.0
import PackageDescription
import Foundation

let useRustEditor = ProcessInfo.processInfo.environment["HICKORY_RUST_EDITOR"] == "1"
let roomSettings: [SwiftSetting] = useRustEditor && ProcessInfo.processInfo.environment["HICKORY_EDITOR_COLLABORATION"] == "1"
    ? [.define("HICKORY_EDITOR_COLLABORATION", .when(platforms: [.macOS]))] : []
let editorPackages: [Package.Dependency] = useRustEditor ? [.package(path: "../../crates/hick-editor")] : []
let editorDependencies: [Target.Dependency] = useRustEditor ? [
    .product(name: "HickoryRustEditor", package: "hick-editor", condition: .when(platforms: [.macOS]))
] : []

let package = Package(
    name: "HickorySimple", platforms: [.macOS(.v14), .iOS(.v17)],
    products: [.executable(name: "HickorySimple", targets: ["HickorySimple"])],
    dependencies: editorPackages,
    targets: [
        .executableTarget(name: "HickorySimple", dependencies: editorDependencies, path: "Sources", resources: [.copy("Resources")], swiftSettings: roomSettings),
        .testTarget(name: "HickorySimpleTests", dependencies: ["HickorySimple"] + editorDependencies, path: "Tests", swiftSettings: roomSettings)
    ], swiftLanguageModes: [.v5]
)
</ui:copy>

## Assemble the maintained output

Keep construction order explicit; the explanations above describe the decisions at each boundary.

<ui:file path="apps/apple-simple/Package.swift"><ui:paste select="#simple-fe680c5df3-0"/></ui:file>

</ui:doc>
