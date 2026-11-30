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
