import XCTest
@testable import HickorySimple

@MainActor final class PerformanceProfilesTests: XCTestCase {
    func testStopAvailableForRunningProjectServiceAndProcessReports() throws {
        func report(_ mode: String, _ status: String) throws -> RetainedPerformanceRun {
            let wire = """
            {"id":"run","mode":"\(mode)","status":"\(status)","source_state":"unknown","source_changed":false,
             "identity":{"collector":"example","source_hashes":{}},"sources":{},"mappings":{}}
            """
            return try JSONDecoder().decode(RetainedPerformanceRun.self, from: Data(wire.utf8))
        }
        XCTAssertEqual(try report("native-profile", "running").stopLabel, "Stop collection")
        XCTAssertEqual(try report("endpoint-profile", "running").stopLabel, "Stop service capture")
        XCTAssertEqual(try report("process-profile", "running").stopLabel, "Stop process recording")
        XCTAssertNil(try report("process-profile", "completed").stopLabel)
        XCTAssertNil(try report("endpoint-profile", "partial").stopLabel)
        XCTAssertNil(try report("import", "running").stopLabel)
    }

    func testProcessProfileUsesObservedProcessIdentity() throws {
        let source = """
        {"language":"java","label":"Java","profiles":[{"id":"cpu","label":"CPU samples","missing_tools":["jcmd"]},{"id":"allocation","label":"Allocation samples","missing_tools":[]}]}
        """
        let runtime = try JSONDecoder().decode(ProcessPerformanceRuntime.self, from: Data(source.utf8))
        let process = ProfileProcess(pid: 42, name: "java", start_time: "observed-start")
        XCTAssertThrowsError(try runtime.launchBody(mode: runtime.profiles[0], process: process))
        let body = try runtime.launchBody(mode: runtime.profiles[1], process: process)
        XCTAssertEqual(body["action"] as? String, "attach")
        XCTAssertEqual(body["profile"] as? String, "allocation")
        let target = try XCTUnwrap(body["process"] as? [String: Any])
        XCTAssertEqual(target["language"] as? String, "java")
        XCTAssertEqual(target["pid"] as? UInt32, 42)
        XCTAssertEqual(target["start_time"] as? String, "observed-start")
    }

    func testServiceProfileUsesProviderModeAndDuration() throws {
        let source = """
        {"language":"go","label":"Go pprof","profiles":[{"id":"mutex","label":"Mutex contention","timed":true},{"id":"heap","label":"Heap snapshot","timed":false}]}
        """
        let provider = try JSONDecoder().decode(ServicePerformanceProvider.self, from: Data(source.utf8))
        let address = "http://127.0.0.1:6060"
        let timed = ServicePerformanceOption(language: provider.language, provider: provider.label, profile: provider.profiles[0])
        let body = try timed.launchBody(address: address, seconds: 7)
        XCTAssertEqual(body["action"] as? String, "endpoint-start")
        XCTAssertEqual(body["language"] as? String, "go")
        XCTAssertEqual(body["profile"] as? String, "mutex")
        XCTAssertEqual(body["url"] as? String, address)
        XCTAssertEqual(body["seconds"] as? Int, 7)
        XCTAssertThrowsError(try timed.launchBody(address: address, seconds: 31))

        let snapshot = ServicePerformanceOption(language: provider.language, provider: provider.label, profile: provider.profiles[1])
        XCTAssertNil(try snapshot.launchBody(address: address, seconds: nil)["seconds"])
    }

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


    func testComparisonContractPreservesScopeIndicesAndMissingCosts() throws {
        let first = PerformanceScopeChoice(id: "first", index: 1, name: "first thread")
        let second = PerformanceScopeChoice(id: "second", index: 3, name: "second thread")
        let request = try PerformanceComparison.request(first: first, second: second, offset: 100)
        XCTAssertEqual(request["thread"] as? Int, 1)
        XCTAssertEqual(request["right_thread"] as? Int, 3)
        XCTAssertEqual(request["offset"] as? Int, 100)
        XCTAssertNil(request["comparison_filter"])
        let filtered = try PerformanceComparison.request(first: first, second: second, offset: 100, filter: " Heap.Buffer ")
        XCTAssertEqual(filtered["comparison_filter"] as? String, "Heap.Buffer")
        XCTAssertEqual(filtered["offset"] as? Int, 100)
        XCTAssertThrowsError(try PerformanceComparison.request(first: first, second: first, offset: 0))

        let wire = """
        {"left":"first","right":"second","left_source_state":"historical","right_source_state":"current",
         "same_sources":false,"left_scope":"first thread","right_scope":"second thread","unit":"seconds",
         "total":102,"next":null,"scope":"retained comparison",
         "rows":[{"frame":{"name":"hot"},"left":{"self_weight":1.0},"right":{"self_weight":0.5},"self_delta":-0.5},
                 {"frame":{"name":"removed"},"left":{"self_weight":0.0},"right":null,"self_delta":null}]}
        """
        let result = try JSONDecoder().decode(PerformanceComparison.self, from: Data(wire.utf8))
        XCTAssertEqual(result.same_sources, false)
        XCTAssertEqual(result.rows[0].self_delta, -0.5)
        XCTAssertEqual(result.rows[1].left?.self_weight, 0)
        XCTAssertNil(result.rows[1].right)
        XCTAssertNil(result.rows[1].self_delta)
        XCTAssertNil(result.next)
    }

    func testFilesProfileActionRequiresCurrentSavedManifest() throws {
        let workspace = Workspace()
        workspace.engine = try Engine(address: "http://127.0.0.1:1")
        let manifest = try JSONDecoder().decode(FileNode.self, from: Data("""
        {"name":"package.json","path":"package.json","dir":false,"project_packages":true,"project_profile":true}
        """.utf8))
        workspace.rootFiles = [manifest]
        let source = FileNode(name: "Workload.md", path: "Workload.md", dir: false)
        let author = DocumentBuffer(file: source, text: FileText(path: source.path, content: "# Workload", hash: "base"))
        workspace.buffers[source.path] = author
        workspace.showSource(source.path)

        XCTAssertTrue(workspace.openPerformanceProfiles(project: manifest))
        XCTAssertEqual(workspace.performanceRequest?.project, manifest.path)
        XCTAssertTrue(workspace.currentBuffer === author)
        workspace.closePerformanceProfiles()

        let editor = DocumentBuffer(file: manifest, text: FileText(path: manifest.path, content: "{}", hash: "base"))
        workspace.buffers[manifest.path] = editor
        editor.text = "{\"main\":\"other.js\"}"
        XCTAssertFalse(workspace.openPerformanceProfiles(project: manifest))
        XCTAssertNil(workspace.performanceRequest)

        workspace.rootFiles = []
        XCTAssertFalse(workspace.openPerformanceProfiles(project: manifest))
        XCTAssertNil(workspace.performanceRequest)
    }

    func testCallTreeKeepsRecursivePathsSeparate() throws {
        let wire = """
        {"truncated":false,"nodes":[
           {"parent":null,"name":"first","self_weight":0,"inclusive_weight":5},
           {"parent":0,"name":"hot","self_weight":3,"inclusive_weight":5},
           {"parent":1,"name":"hot","self_weight":2,"inclusive_weight":2,"source":{"path":"Workload.md","line":2}},
           {"parent":null,"name":"second","self_weight":0,"inclusive_weight":7},
           {"parent":3,"name":"hot","self_weight":7,"inclusive_weight":7}
        ]}
        """
        let tree = try JSONDecoder().decode(RetainedProfileCallTree.self, from: Data(wire.utf8))
        XCTAssertEqual(tree.children(of: nil), [3, 0])
        XCTAssertEqual(tree.children(of: 0), [1])
        XCTAssertEqual(tree.children(of: 1), [2])
        XCTAssertEqual(tree.children(of: 3), [4])
        XCTAssertEqual(tree.nodes[1].self_weight, 3)
        XCTAssertEqual(tree.nodes[2].self_weight, 2)
        XCTAssertEqual(tree.nodes[2].source?.path, "Workload.md")
        XCTAssertEqual(tree.nodes[2].source?.line, 2)
        XCTAssertEqual(tree.nodes[4].self_weight, 7)
    }

    func testMemberSuggestionEntersSearchAndRetiresProfile() throws {
        let workspace = Workspace()
        workspace.engine = try Engine(address: "http://127.0.0.1:1")
        XCTAssertTrue(workspace.openPerformanceProfiles())
        let request = try XCTUnwrap(workspace.performanceRequest)
        workspace.searchPerformanceMember(owner: request, name: "Hot")
        XCTAssertTrue(workspace.showEverywhere)
        XCTAssertNil(workspace.performanceRequest)
        XCTAssertEqual(workspace.profileMemberSearch?.name, "Hot")
        XCTAssertEqual(workspace.profileMemberSearch?.epoch, workspace.sourceNavigationEpoch)
        workspace.searchPerformanceMember(owner: request, name: "Old response")
        XCTAssertEqual(workspace.profileMemberSearch?.name, "Hot")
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
        XCTAssertEqual(run.target(for: PerformanceSourceAnchor(path: path, line: 2)), target)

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
