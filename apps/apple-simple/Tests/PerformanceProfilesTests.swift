import XCTest
@testable import HickorySimple

@MainActor final class PerformanceProfilesTests: XCTestCase {
    func testProfilerRequestPreservesProviderOptionsAndArgumentBoundaries() throws {
        let option = NativePerformanceOption(configurations: ["Debug", "Release"], accepts_arguments: true)
        let body = try option.launchBody(path: "App.csproj", label: ".NET sampling: App.csproj",
            configuration: "Release", arguments: "--scenario\r\nheavy {run}\n\n spaced ")
        XCTAssertEqual(body["path"] as? String, "App.csproj")
        XCTAssertEqual(body["configuration"] as? String, "Release")
        XCTAssertEqual(body["arguments"] as? [String], ["--scenario", "heavy {run}", "", " spaced "])
        XCTAssertThrowsError(try option.launchBody(path: "App.csproj", label: ".NET sampling: App.csproj",
            configuration: "Other", arguments: ""))
        let fixed = NativePerformanceOption(configurations: nil, accepts_arguments: nil)
        let fixedBody = try fixed.launchBody(path: ".", label: "project collector", configuration: nil, arguments: "ignored")
        XCTAssertNil(fixedBody["arguments"])
    }


    func testMappedHotspotPreservesEditedSource() async throws {
        let path = "Workload.md", text = "# Workload\nfunc hot() {}\n"
        let hash = nativeSourceHash(text)
        let values: [String: Any] = [
            "id": "saved", "status": "partial", "mode": "native-profile", "source_state": "current", "source_changed": false,
            "identity": ["collector": "test", "source_hashes": [path: hash]],
            "environment": ["stop_requested": true],
            "sources": [path: text], "mappings": ["app.swift": ["1": ["path": path, "line": 2]]],
        ]
        let run = try JSONDecoder().decode(RetainedPerformanceRun.self, from: JSONSerialization.data(withJSONObject: values))
        let target = try XCTUnwrap(run.target(for: .init(name: "hot", file: "app.swift", line: 1)))
        XCTAssertEqual(target, PerformanceSource(path: path, line: 2, text: text, hash: hash))

        let workspace = Workspace()
        let file = FileNode(name: path, path: path, dir: false)
        let buffer = DocumentBuffer(file: file, text: FileText(path: path, content: text, hash: hash))
        workspace.buffers[path] = buffer
        workspace.showSource(path)
        buffer.selectSourceRange = { range, source in
            guard exactUTF8(buffer.text, source) else { return false }
            buffer.selection = range
            return true
        }
        let revealed = try await workspace.revealPerformanceSource(target) { true }
        XCTAssertTrue(revealed)
        XCTAssertEqual(buffer.selection.location, "# Workload\n".utf16.count)

        buffer.text += "# Unsaved\n"
        buffer.selection = NSRange(location: 0, length: 0)
        let stale = try await workspace.revealPerformanceSource(target) { true }
        XCTAssertFalse(stale)
        let retired = try await workspace.revealPerformanceSource(target) { false }
        XCTAssertFalse(retired)
        XCTAssertTrue(workspace.currentBuffer === buffer)
        XCTAssertEqual(buffer.text, text + "# Unsaved\n")
        XCTAssertEqual(buffer.selection.location, 0)
    }
}
