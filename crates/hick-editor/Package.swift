// swift-tools-version: 6.0
import PackageDescription
import Foundation

let collaboration: [SwiftSetting] = ProcessInfo.processInfo.environment["HICKORY_EDITOR_COLLABORATION"] == "1"
    ? [.define("HICKORY_EDITOR_COLLABORATION")] : []

let package = Package(
    name: "HickoryRustEditor",
    platforms: [.macOS(.v14), .iOS(.v17)],
    products: [
        .library(name: "HickoryRustEditor", targets: ["HickoryRustEditor"]),
        .executable(name: "compare", targets: ["AppKitComparison"]),
        .executable(name: "rich-preview", targets: ["RichPreview"]),
    ],
    targets: [
        .systemLibrary(name: "HickEditorABI", path: "include"),
        .target(name: "HickoryRustEditor", dependencies: ["HickEditorABI"], path: "apple", swiftSettings: collaboration),
        .executableTarget(
            name: "AppKitComparison", dependencies: ["HickoryRustEditor"],
            path: "examples", exclude: ["android", "gtk", "ios", "qt", "windows", "workloads.rs", "macos-rich.swift"],
            sources: ["macos-reference.swift"],
            swiftSettings: [.define("HICKORY_RUST_HOST")] + collaboration
        ),
        .executableTarget(
            name: "RichPreview", dependencies: ["HickoryRustEditor"],
            path: "examples", exclude: ["android", "gtk", "ios", "qt", "windows", "workloads.rs", "macos-reference.swift"],
            sources: ["macos-rich.swift"]
        ),
    ]
)
